#include "../core/agar.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct { uint64_t at; int cable; uint8_t b[3]; } ev;
static ev log_[200000]; static int nlog; static uint64_t now_;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x; assert(nlog < 200000); assert(f < 4096);
    log_[nlog].at = now_ + f; log_[nlog].cable = cable; memcpy(log_[nlog].b, b, 3); nlog++;
}
static agar_core c;
static void reset(void) { agar_init(&c); nlog = 0; now_ = 0; }
static void run(int blocks, int frames, double sr, double tempo, double *beat, bool playing) {
    for (int i = 0; i < blocks; i++) {
        agar_render(&c, (uint32_t)frames, sr, tempo, *beat, playing, emit, NULL);
        now_ += (uint64_t)frames;
        if (playing) *beat += frames * tempo / 60 / sr;
    }
}
static int balance(void) {  // every note on has its off
    int on[128] = {0}, bad = 0;
    for (int i = 0; i < nlog; i++) {
        if (log_[i].cable) continue;
        if (log_[i].b[0] == 0x90) on[log_[i].b[1]]++;
        else { on[log_[i].b[1]]--; if (on[log_[i].b[1]] < 0) bad++; }
    }
    for (int i = 0; i < 128; i++) bad += abs(on[i]);
    return bad;
}
static int sent; static void count_send(void *x, const uint8_t b[3]) { (void)x; assert(b[1] < 128 && b[2] < 128); sent++; }

int main(void) {
    double beat = 0;
    // keys
    reset();
    agar_key(&c.from_link, 5, true); run(1, 256, 48000, 120, &beat, false);
    assert(nlog == 1 && log_[0].b[0] == 0x90 && log_[0].b[1] == agar_note_for_key(5));
    agar_key(&c.from_link, 5, false); run(1, 256, 48000, 120, &beat, false);
    assert(nlog == 2 && log_[1].b[0] == 0x80 && balance() == 0);
    for (int k = 0; k < 112; k++) { int n = agar_note_for_key(k); assert(n >= 21 && n <= 127); }
    assert(agar_note_for_key(112) == -1 && agar_note_for_key(127) == -1 && agar_note_for_key(200) == -1);

    // free-running beat: exact spacing for one minute, across odd block sizes
    int sizes[] = {64, 256, 441, 1024, 4096};
    double tempos[] = {60, 119.97, 174, 280};
    for (int si = 0; si < 5; si++) for (int ti = 0; ti < 4; ti++) for (int host = 0; host < 2; host++) {
        reset(); beat = host ? 7.3 : 0;
        agar_key(&c.from_screen, 112, true); agar_key(&c.from_screen, 112, false);
        double sr = 44100, tempo = tempos[ti];
        run((int)(60 * sr / sizes[si]), sizes[si], sr, tempo, &beat, host);
        double want = sr * 60 / tempo / 4; uint64_t last = 0; int ons = 0; double worst = 0;
        for (int i = 0; i < nlog; i++) if (log_[i].b[0] == 0x90) {
            if (ons++) { double e = fabs((double)(log_[i].at - last) - want); if (e > worst) worst = e; }
            last = log_[i].at;
        }
        int expect = (int)((int)(60 * sr / sizes[si]) * (double)sizes[si] / sr / 60 * tempo * 4);
        if (abs(ons - expect) > 1 || worst > 1.01) { printf("beat: size %d tempo %.2f host %d: %d ons (want %d) worst %.2f\n", sizes[si], tempo, host, ons, expect, worst); return 1; }
    }
    // host transport: start, stop, jump back, loop
    reset(); beat = 0; atomic_store(&c.beat_on, 1);
    run(200, 512, 48000, 120, &beat, true); double was = beat; beat = 0; run(100, 512, 48000, 120, &beat, true);
    run(50, 512, 48000, 120, &beat, false); beat = was; run(50, 512, 48000, 120, &beat, true);
    int before = nlog; agar_key(&c.from_link, 112, true); run(100, 512, 48000, 120, &beat, true);
    (void)before; assert(balance() == 0);
    // silence stops held notes
    reset(); beat = 0; for (int k = 0; k < 40; k++) agar_key(&c.from_link, k, true);
    atomic_store(&c.beat_on, 1); run(3, 512, 48000, 120, &beat, false); agar_silence(&c, emit, NULL); assert(balance() == 0);
    // host MIDI: grid messages are eaten, others are not
    reset(); uint8_t on[3] = {0x9F, 3, 127}, off[3] = {0x8F, 3, 0}, other[3] = {0x90, 60, 100}, cmd[3] = {0xAE, 3, 65};
    assert(agar_host_midi(&c, on, 3, 0, emit, NULL) && agar_host_midi(&c, off, 3, 9, emit, NULL) && agar_host_midi(&c, cmd, 3, 0, emit, NULL));
    assert(!agar_host_midi(&c, other, 3, 0, emit, NULL) && !agar_host_midi(&c, on, 1, 0, emit, NULL) && nlog == 2 && balance() == 0);
    // random hammering
    srand(7); reset(); beat = 0; bool pl = false;
    for (int i = 0; i < 40000; i++) {
        for (int j = rand() % 4; j > 0; j--) agar_key(rand() % 2 ? &c.from_link : &c.from_screen, rand() % 140 - 6, rand() % 2);
        if (rand() % 300 == 0) pl = !pl;
        if (rand() % 500 == 0) beat = rand() % 64;
        run(1, 32 << (rand() % 7), 48000, 20 + rand() % 280, &beat, pl);
        if (nlog > 150000) { agar_silence(&c, emit, NULL); assert(balance() == 0); nlog = 0; }
    }
    agar_silence(&c, emit, NULL); assert(balance() == 0);
    // lights: first frame is all 128, then only changes; unchanged picture sends nothing
    reset(); uint8_t pic[128]; agar_picture(&c, 0, pic); sent = 0;
    assert(agar_lights(&c, pic, count_send, NULL) == 128 && sent == 129);
    sent = 0; assert(agar_lights(&c, pic, count_send, NULL) == 0 && sent == 0);
    int total = 0; for (int i = 1; i <= 300; i++) { agar_picture(&c, i / 30.0, pic); for (int k = 0; k < 128; k++) assert(pic[k] < 128); total += agar_lights(&c, pic, count_send, NULL); }
    printf("lights: %.0f of 128 keys change per frame, %.0f messages a second\n", total / 300.0, total / 10.0);
    printf("core: all checks pass\n");
    return 0;
}
