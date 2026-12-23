// Recording an instrument into Biblion: the right step, never heard twice, and with MPE the same bends, pressure and slides.
#include "../core/biblion.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double at; int cable; uint8_t b[3]; } ev;
static ev got[900000]; static int n_got; static uint64_t now_; static uint32_t last_frame, block_frames;
static agar_core *c;
static double beat, tempo = 120; static bool host;
#define SR 48000
#define SIXTEENTH 6000.
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x; assert(f < block_frames && b[0] >= 0x80 && b[1] < 128 && b[2] < 128 && n_got < 900000); if (cable == 1) return;
    assert(f >= last_frame); last_frame = f; got[n_got].at = (double)(now_ + f) / SIXTEENTH; got[n_got].cable = cable; memcpy(got[n_got++].b, b, 3);
}
static void block(uint32_t frames) { last_frame = 0; block_frames = frames; agar_render(c, frames, SR, tempo, beat, host, emit, NULL); now_ += frames; if (host) beat += frames * tempo / 60 / SR; }
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_record line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { CTL = 112, UNDO = CTL + 9, BIB = CTL + 11 };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void rec(void) { agar_do(&c->from_screen, AGAR_DO_RECORD, 0); block(64); }

// Messages from the instrument, at a place counted in 16ths since the start of the test.
static ev in[4000]; static int n_in, at_in;
static void put(double at, int a, int b, int d) { in[n_in++] = (ev){at, 0, {(uint8_t)a, (uint8_t)b, (uint8_t)d}}; }
static int by_at(const void *a, const void *b) { double x = ((const ev *)a)->at, y = ((const ev *)b)->at; return x < y ? -1 : x > y; }
static void play(int ch, int note, int vel, double on, double off) { put(on, 0x90 | ch, note, vel); put(off, 0x80 | ch, note, 0); }
static void until(double end) {
    qsort(in + at_in, (size_t)(n_in - at_in), sizeof *in, by_at);
    while (now_ < (uint64_t)(end * SIXTEENTH)) {
        uint32_t n = 256; if (end * SIXTEENTH - (double)now_ < n) n = (uint32_t)(end * SIXTEENTH - (double)now_); if (!n) break;
        for (; at_in < n_in && in[at_in].at * SIXTEENTH < (double)now_ + n; at_in++) { double f = in[at_in].at * SIXTEENTH - (double)now_; agar_instrument(c, f < 0 ? 0 : (uint32_t)f, in[at_in].b); }
        block(n);
    }
}
static void fresh(void) {  // 16 empty steps in a scale with every note, running
    agar_free(c); agar_init(c); c->song.count_in = 0; n_got = n_in = at_in = 0; now_ = 0; beat = 0; host = true; tempo = 120;
    for (int i = 0; i < AGAR_TRACKS; i++) { T(i).v[AP_PULSES] = 0; T(i).v[AP_SCALE] = 0; T(i).v[AP_SUSTAIN] = 100; T(i).v[AP_STYLE] = 0; }
    rec(); CHECK(c->song.recording); beat = (double)now_ / SIXTEENTH / 4;
}
static int ons(int cable, int ch, int note, double from, double to) { int n = 0; for (int i = 0; i < n_got; i++) n += got[i].cable == cable && got[i].b[0] >> 4 == 9 && (ch < 0 || (got[i].b[0] & 15) == ch) && (note < 0 || got[i].b[1] == note) && got[i].at >= from && got[i].at < to; return n; }
static double when(int note, double from) { for (int i = 0; i < n_got; i++) if (got[i].b[0] >> 4 == 9 && got[i].b[1] == note && got[i].at >= from) return got[i].at; return -1; }
static int drawn(int t) { int n = 0; for (int j = 0; j < 64; j++) if (T(t).locked[j] >> AL_NOTES & 1) n += T(t).lock_note_count[j]; return n; }
static agar_note *at_step(int t, int step, int pitch) { int j = agar_slot(&T(t), step); if (!agar_own(&T(t), step)) return NULL; for (int k = 0; k < T(t).lock_note_count[j]; k++) if (T(t).lock_notes[j][k].pitch == pitch) return &T(t).lock_notes[j][k]; return NULL; }
static int hanging(void) {
    static int on[3][16][128]; memset(on, 0, sizeof on); int bad = 0;
    for (int i = 0; i < n_got; i++) { int *q = &on[got[i].cable][got[i].b[0] & 15][got[i].b[1]], k = got[i].b[0] >> 4; if (k == 9) { if ((*q)++) bad++; } else if (k == 8 && --*q < 0) bad++; }
    for (int a = 0; a < 3; a++) for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[a][i][k]);
    return bad;
}

static void plain(void) {
    fresh();
    play(0, 60, 100, 1.2, 1.9); play(0, 64, 50, 3.7, 6.6); play(0, 67, 80, 7.8, 7.9); play(0, 71, 90, 15.7, 16.4);  // late, early and long, early and over before its step, over the end
    until(16); CHECK(when(60, 0) > 1.19 && when(60, 0) < 1.21);  // heard at once, on the track's own channel
    until(17);
    CHECK(at_step(0, 1, 60) && at_step(0, 4, 64) && at_step(0, 8, 67) && at_step(0, 0, 71) && drawn(0) == 4);
    CHECK(at_step(0, 1, 60)->steps == 1 && at_step(0, 4, 64)->steps == 3 && agar_get(&T(0), AP_VELOCITY, 4) + at_step(0, 4, 64)->louder == 50);
    for (int n = 60; n < 72; n++) CHECK(ons(0, 0, n, 0, 16.9) == (n == 60 || n == 64 || n == 67 || n == 71));  // once each: nothing is played twice
    until(48); CHECK(fabs(when(60, 16.5) - 17) < .001 && fabs(when(64, 16.5) - 20) < .001 && fabs(when(67, 16.5) - 24) < .001 && fabs(when(71, 16.5) - 32) < .001);
    CHECK(ons(0, -1, -1, 16.5, 32.5) == 4); rec(); until(50); CHECK(!c->song.recording && !hanging());
    // Rec off: nothing comes in
    play(0, 90, 100, 51, 52); until(60); CHECK(!ons(0, -1, 90, 0, 60));
    // one Undo per round of the track
    key(UNDO, 1); key(UNDO, 0); CHECK(drawn(0) == 3 && !at_step(0, 0, 71)); key(UNDO, 1); key(UNDO, 0); CHECK(!drawn(0));
}

static void rhythms(void) {  // every note lands on the step it is nearest to, whatever the track's timing is
    for (int i = 0; i < 400; i++) {
        fresh(); agar_track *t = &T(0);
        t->v[AP_DIVISION] = (int16_t)(rand() % 5 + 2); if (rand() % 3 == 0) t->v[AP_DIVISION] = (int16_t)(8 + rand() % 3); t->v[AP_STEPS] = (int16_t)(1 + rand() % 20); t->v[AP_ROTATE] = (int16_t)(rand() % t->v[AP_STEPS]);
        t->v[AP_LENGTH] = (int16_t)(rand() % 2 ? 8 : 0); t->v[AP_TIMING] = (int16_t)(rand() % 3 ? 0 : 8); t->v[AP_DELAY] = (int16_t)(rand() % 3 ? 0 : rand() % 20 - 10);
        double on = 16 + rand() % 1600 / 100., len = AGAR_DIVISIONS[t->v[AP_DIVISION]], round_ = isinf(AGAR_LENGTHS[t->v[AP_LENGTH]]) ? len * t->v[AP_STEPS] : 16; play(0, 60, 100, on, on + .3); until(on + 3 * round_ + 40);
        int music = n_got; host = false; block(64); CHECK(drawn(0) == 1 && !hanging()); n_got = music; double next = when(60, on + .02), best = 1e9; int more = 0;
        for (int k = 0; k < n_got; k++) if (got[k].b[0] >> 4 == 9 && got[k].at > on + .01) { more++; double d = fmod(got[k].at - on + 1000 * round_ + round_ / 2, round_) - round_ / 2; if (fabs(d) < fabs(best)) best = d; }
        CHECK(more > 0 && next > on + .01); CHECK(fabs(best) <= len * (t->v[AP_TIMING] ? .7 : .51) + .01); if (!t->v[AP_TIMING] && !t->v[AP_DELAY]) CHECK(next - on > .29 || next - on > round_ / 2 - len);
    }
}

static int bend_at(int ch, double at) { int v = 8192; for (int i = 0; i < n_got && got[i].at <= at; i++) if (got[i].cable == 2 && got[i].b[0] == (0xE0 | ch)) v = got[i].b[2] << 7 | got[i].b[1]; return v; }
static int value_at(int ch, int kind, double at) { int v = -1; for (int i = 0; i < n_got && got[i].at <= at; i++) if (got[i].cable == 2 && got[i].b[0] == (kind << 4 | ch)) { if (kind == 13) v = got[i].b[1]; else if (got[i].b[1] == 74) v = got[i].b[2]; } return v; }
static int channel_of(int note, double from) { for (int i = 0; i < n_got; i++) if (got[i].cable == 2 && got[i].b[0] >> 4 == 9 && got[i].b[1] == note && got[i].at >= from) return got[i].b[0] & 15; return -1; }
static double curve(int voice, double x) { return voice == 0 ? 8192 + 2500 * sin(x * 3.1) : voice == 1 ? 8192 + 900 * x : 8192; }  // vibrato, a slow glide, still
static int press(int voice, double x) { return voice == 2 ? (int)(20 + 25 * x) : (int)(60 + 50 * sin(x)); }
static int slide(int voice, double x) { return voice == 1 ? 64 : (int)(90 - 15 * x); }

static void gestures(void) {
    fresh(); T(0).mpe = 1; static const int NOTE[3] = {60, 64, 67};
    for (int v = 0; v < 3; v++) {
        double on = 1 + v * .01; put(on - .002, 0xE1 + v, (int)curve(v, 0) & 127, (int)curve(v, 0) >> 7); put(on - .002, 0xD1 + v, press(v, 0), 0); put(on - .002, 0xB1 + v, 74, slide(v, 0)); play(1 + v, NOTE[v], 70 + v, on, on + 3.9);
        for (double x = .03; x < 3.88; x += .04) { int b = (int)curve(v, x); put(on + x, 0xE1 + v, b & 127, b >> 7); put(on + x + .001, 0xD1 + v, press(v, x), 0); put(on + x + .002, 0xB1 + v, 74, slide(v, x)); }
    }
    until(33); CHECK(drawn(0) == 3 && !ons(0, -1, -1, 0, 99) && ons(2, -1, -1, 0, 16) == 3 && ons(2, -1, -1, 16, 32) == 3 && !hanging());
    double worst = 0; int worst_press = 0;
    for (int pass = 0; pass < 2; pass++) {
        int seen = 0;
        for (int v = 0; v < 3; v++) {
            double start = when(NOTE[v], pass * 16); int ch = channel_of(NOTE[v], pass * 16); CHECK(ch > 0 && !(seen >> ch & 1)); seen |= 1 << ch;  // each its own channel
            for (double x = .1; x < 3.8; x += .05) { double off = fabs(bend_at(ch, start + x) - curve(v, x)); int p = abs(value_at(ch, 13, start + x) - press(v, x)); if (off > worst) worst = off; if (p > worst_press) worst_press = p; CHECK(abs(value_at(ch, 11, start + x) - slide(v, x)) < 6); }
        }
    }
    printf("MPE: played back within %.0f of 16384 in bend and %d of 127 in pressure\n", worst, worst_press); CHECK(worst < 600 && worst_press < 9);
    // the shape is there before the note starts
    for (int i = 0; i < n_got; i++) if (got[i].cable == 2 && got[i].b[0] >> 4 == 9) CHECK(i > 2 && got[i - 1].b[0] >> 4 == 11 && got[i - 2].b[0] >> 4 == 13 && got[i - 3].b[0] >> 4 == 14);
    // it is saved, and opens the same
    static char text[1 << 20], again[1 << 20]; int n = agar_store(c, text, sizeof text); CHECK(n > 0 && strstr(text, " mpe 1") && strstr(text, "\ncurve ")); int id = at_step(0, 1, 60)->curve; agar_curve was = c->curves[id];
    CHECK(agar_restore(c, text, n)); block(64); CHECK(at_step(0, 1, 60)->curve == id && !memcmp(&was, &c->curves[id], 1) && !memcmp(was.p, c->curves[id].p, was.count * sizeof *was.p) && T(0).mpe && !c->song.recording);
    CHECK(agar_store(c, again, sizeof again) == n && !memcmp(text, again, (size_t)n)); for (int i = 0; i < 300; i++) { memcpy(again, text, (size_t)n); for (int k = 0; k < 20; k++) again[rand() % n] = (char)(rand() % 256); agar_restore(c, again, rand() % n); block(256); }
    agar_restore(c, text, n); block(64);
    // MPE off: the same notes on the track's channel, without curves
    agar_do(&c->from_screen, AGAR_DO_MPE, 0); block(64); int from = n_got; until(70); for (int i = from; i < n_got; i++) CHECK(!got[i].cable || got[i].b[0] >> 4 == 8); CHECK(ons(0, 0, 60, 34, 70) >= 2 && at_step(0, 1, 60)->curve == id);
    // a note that is moved keeps its curve
    agar_roll(&c->from_screen, AGAR_ROLL_START, 0, 1, 60, 0); agar_roll(&c->from_screen, AGAR_ROLL_MOVE, 0, 9, 62, 0); agar_roll(&c->from_screen, AGAR_ROLL_END, 0, 0, 0, 0); block(64); CHECK(at_step(0, 9, 62) && at_step(0, 9, 62)->curve == id);
}

static void vibrato(void) {  // a note of a whole bar keeps a vibrato of 5 Hz
    fresh(); T(0).mpe = 1; play(1, 60, 100, 1, 15); for (double x = 0; x < 14; x += .05) { int b = (int)(8192 + 170 * sin(x * 3.927)); put(1 + x, 0xE1, b & 127, b >> 7); }
    until(33); double worst = 0; int ch = channel_of(60, 16); for (double x = .2; x < 13.5; x += .05) { double off = fabs(bend_at(ch, 17 + x) - (8192 + 170 * sin(x * 3.927))); if (off > worst) worst = off; }
    printf("a vibrato of one half step, held for a bar: within %.2f half steps\n", worst / 8192 * 48); CHECK(worst < 60);
}

static void routes(void) {
    fresh(); T(3).input = 5; T(4).input = 6; T(4).mpe = 1;  // two instruments at once, each on its own track
    play(0, 60, 100, 1, 2); play(4, 50, 100, 1, 2); play(5, 72, 100, 2, 3); until(20); CHECK(drawn(0) == 1 && drawn(3) == 1 && drawn(4) == 1 && at_step(3, 1, 50) && at_step(4, 2, 72) && ons(0, 3, 50, 0, 4) == 1 && ons(2, -1, 72, 0, 4) == 1);
    c->song.cur = 3; play(0, 61, 100, 21, 22); until(40); CHECK(drawn(3) == 1);  // track 3 only listens to channel 5
    // a pedal and a bend go through, and don't stay behind
    fresh(); put(1, 0xB0, 64, 127); put(1, 0xE0, 0, 100); until(4); int through = 0; for (int i = 0; i < n_got; i++) through += got[i].b[0] == 0xB0 || got[i].b[0] == 0xE0; CHECK(through == 2); rec(); CHECK(got[n_got - 1].b[0] == 0xB0 && got[n_got - 1].b[1] == 64 && !got[n_got - 1].b[2]);
    // notes outside the scale go to the nearest one, and you hear that
    fresh(); T(0).v[AP_SCALE] = 1; T(0).v[AP_ROOT] = 0; play(0, 61, 100, 1, 2); until(20); CHECK(drawn(0) == 1 && !ons(0, -1, 61, 0, 20) && ons(0, -1, -1, 0, 16) == 1);
    // stopped: heard, not drawn. Stopping under a finger draws what there was
    fresh(); play(0, 60, 100, 1, 6); until(3); host = false; until(8); CHECK(drawn(0) == 1 && at_step(0, 1, 60)->steps == 2 && !hanging()); play(0, 65, 100, 9, 10); until(12); CHECK(drawn(0) == 1 && ons(0, -1, 65, 0, 12) == 1 && !hanging());
    // Rec off, or another track shown, under a finger
    fresh(); play(0, 60, 100, 1, 6); until(3); rec(); until(8); CHECK(drawn(0) == 1 && !hanging()); fresh(); play(0, 60, 100, 1, 6); until(3); key(96 + 2, 1); key(96 + 2, 0); until(8); CHECK(drawn(0) == 1 && !drawn(2) && !hanging());
    // the Petri keys are an instrument too. In a game they aren't
    fresh(); key(CTL + 12, 1); key(CTL + 12, 0); until(17.1); key(40, 1); until(19); key(40, 0); until(24); CHECK(drawn(0) == 1 && !hanging());
    // holding Biblion switches it, on the grid
    fresh(); rec(); key(BIB, 1); CHECK(!c->song.recording); until(4); CHECK(c->song.recording && c->song.view == AV_ROLL); key(BIB, 0); static agar_song s; agar_cell seen[128]; c->dirty = true; block(64); agar_read(c, &s); agar_view(c, &s, seen); CHECK(!strcmp(seen[BIB].label, "Rec") && seen[BIB].color / 8 == 1);
    // held for longer than the track
    fresh(); play(0, 60, 100, 1, 50); until(55); CHECK(drawn(0) == 1 && at_step(0, 1, 60)->steps == 16 && !hanging());
    // the Channel page
    fresh(); key(80 + 14, 1); until(4); key(80 + 14, 0); CHECK(c->song.view == AV_PAGE); key(32 + 4, 1); key(32 + 4, 0); CHECK(T(0).input == 5); key(48, 1); key(48, 0); CHECK(!T(0).input); key(50, 1); key(50, 0); CHECK(T(0).mpe); key(UNDO, 1); key(UNDO, 0); CHECK(!T(0).mpe);
}

static void full(void) {  // more curves than there is room for: old ones that nobody needs make room
    fresh(); T(0).mpe = 1; T(0).v[AP_STEPS] = 4; double at = 1; int first = 0;
    for (int i = 0; i < 900; i++) { n_in = at_in = 0; put(at, 0xE1, i % 127, 70); play(1, 40 + i % 5, 100, at, at + .5); at += 1; until(at); n_got = 0; agar_note *q = at_step(0, 1, 40); if (q) first |= q->curve; }
    int used = 0; for (int i = 1; i < AGAR_CURVES; i++) used += c->curves[i].count > 0; CHECK(first && used < AGAR_CURVES);
    n_in = at_in = 0; put(at, 0xE1, 5, 99); play(1, 80, 100, at, at + .5); until(at + 3); bool ok = false; for (int s = 0; s < 4; s++) { agar_note *q = at_step(0, s, 80); if (q) ok = q->curve && c->curves[q->curve].p[0].bend == (99 << 7 | 5); } CHECK(ok || drawn(0) >= 20);
    static char text[1 << 20]; CHECK(agar_store(c, text, sizeof text) > 0);
    // the biggest song there can be fits in what the plugin sets aside
    for (int i = 1; i < AGAR_CURVES; i++) { c->curves[i].count = AGAR_POINTS; for (int k = 0; k < AGAR_POINTS; k++) c->curves[i].p[k] = (agar_point){(uint16_t)(k * 9), 16383, 127, 127}; }
    for (int i = 0; i < AGAR_TRACKS; i++) { T(i).mpe = 1; for (int j = 0; j < 64; j++) { T(i).hand[j] = 1; T(i).locked[j] = 0xFFFF >> (15 - AL_NOTES); T(i).lock_note_count[j] = 8; for (int l = 0; l < AL_VALUES; l++) T(i).lock[j][l] = 100; for (int k = 0; k < 8; k++) T(i).lock_notes[j][k] = (agar_note){.pitch = (uint8_t)(100 + k), .steps = 64, .louder = -100, .curve = (uint16_t)(1 + (i * 512 + j * 8 + k) % (AGAR_CURVES - 1))}; } }
    c->dirty = true; block(64); int n = agar_store(c, text, sizeof text); printf("the biggest song: %d KB\n", n / 1024); CHECK(n > 0 && agar_restore(c, text, n));
}

static void abuse(void) {
    for (int round = 0; round < 25; round++) {
        fresh(); int down[128] = {0}; static char text[1 << 20];
        for (int i = 0; i < 6000; i++) {
            for (int k = rand() % 4; k > 0; k--) { static const int KIND[8] = {9, 9, 8, 14, 13, 11, 11, 10}; uint8_t b[3] = {(uint8_t)(KIND[rand() % 8] << 4 | rand() % 16), (uint8_t)(rand() % 3 ? 40 + rand() % 20 : rand() % 128), (uint8_t)(rand() % 128)}; if (b[0] >> 4 == 11 && rand() % 2) b[1] = 74; agar_instrument(c, (uint32_t)(rand() % 200), b); }
            if (rand() % 6 == 0) { int k = rand() % 128; down[k] = !down[k]; agar_key(&c->from_link, k, down[k]); }
            if (rand() % 90 == 0) agar_do(&c->from_screen, rand() % 2 ? AGAR_DO_RECORD : AGAR_DO_MPE, 0); if (rand() % 40 == 0) agar_roll(&c->from_screen, rand() % 10, rand() % 7, rand() % 64, rand() % 128, rand() % 200);
            if (rand() % 300 == 0) host = !host; if (rand() % 300 == 0) beat = rand() % 64; if (rand() % 1500 == 0) { int n = agar_store(c, text, sizeof text); CHECK(n > 0); if (rand() % 3 == 0) agar_restore(c, text, n); }
            if (rand() % 200 == 0) { agar_track *t = &T(rand() % 7); t->mpe = (uint8_t)(rand() % 2); t->input = (uint8_t)(rand() % 17); t->v[AP_CHANNEL] = (int16_t)(1 + rand() % 16); }
            block(1 + (uint32_t)(rand() % 700)); CHECK(c->voice_count <= AGAR_VOICES);
            for (int t = 0; t < 7; t++) for (int j = 0; j < 64; j++) for (int k = 0; k < T(t).lock_note_count[j]; k++) { int id = T(t).lock_notes[j][k].curve; CHECK(!id || c->curves[id].count); }
        }
        for (int k = 0; k < 128; k++) if (down[k]) key(k, 0);
        if (c->song.recording) rec();
        host = false; block(64); if (atomic_load(&c->running)) { key(CTL, 1); key(CTL, 0); }
        for (int i = 0; i < 400; i++) block(512);
        if (c->song.learn.mode <= LEARN_PAGE && !atomic_load(&c->running)) { CHECK(!c->voice_count); CHECK(!hanging()); }
    }
}

int main(void) {
    c = calloc(1, sizeof *c); srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 5);
    plain(); rhythms(); gestures(); vibrato(); routes(); full(); abuse();
    printf("record: all checks pass\n"); agar_free(c); free(c); return 0;
}
