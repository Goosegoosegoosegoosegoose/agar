// The sequencer without hardware: rhythm, timing, notes, keys, undo, saving, and a lot of random key presses.
#include "../core/agar.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t at; int cable; uint8_t b[3]; } ev;
static ev got[400000]; static int n_got; static uint64_t now_; static uint32_t last_frame, block_frames;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x; assert(n_got < 400000); assert(f < block_frames); assert(b[1] < 128 && b[2] < 128);
    if (!cable) { assert(f >= last_frame); last_frame = f; }  // in order
    got[n_got].at = now_ + f; got[n_got].cable = cable; memcpy(got[n_got].b, b, 3); n_got++;
}
static agar_core *c;
static double beat, sr = 48000, tempo = 120; static bool host;
static void reset(void) { agar_free(c); agar_init(c); n_got = 0; now_ = 0; beat = 0; host = false; sr = 48000; tempo = 120; }
static void block(uint32_t frames) {
    last_frame = 0; block_frames = frames;
    agar_render(c, frames, sr, tempo, beat, host, emit, NULL);
    now_ += frames; if (host) beat += frames * tempo / 60 / sr;
}
static void seconds(double s) { for (uint64_t end = now_ + (uint64_t)(s * sr); now_ < end;) block(end - now_ < 256 ? (uint32_t)(end - now_) : 256); }
static int unbalanced(void) {
    static int on[16][128]; memset(on, 0, sizeof on); int bad = 0;
    for (int i = 0; i < n_got; i++) {
        if (got[i].cable || (got[i].b[0] & 0xF0) == 0xB0) continue;
        int *q = &on[got[i].b[0] & 15][got[i].b[1]];
        if ((got[i].b[0] & 0xF0) == 0x90) { if ((*q)++) bad++; } else if (--*q < 0) bad++;
    }
    for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[i][k]);
    return bad;
}
static int ons(int channel, uint64_t *at, int *note, int *vel) {
    int n = 0;
    for (int i = 0; i < n_got; i++) if (!got[i].cable && got[i].b[0] == (0x90 | channel) && got[i].at + 2 < now_) { if (at) at[n] = got[i].at; if (note) note[n] = got[i].b[1]; if (vel) vel[n] = got[i].b[2]; n++; }
    return n;
}
#define T(i) (c->song.p.t[i])
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap_(int k) { key(k, 1); block(480); key(k, 0); }
static void tap(int k) { if (k / 16 == 4 && c->song.view == AV_PAGE && agar_values_above(&c->song)) tap_(80 + c->song.par); tap_(k); }  // the Values row is on the page with the steps
static void open_par(int p) { tap(80 + p); if (c->song.view != AV_PAGE) tap(80 + p); }
static void pick(int k) { key(112 + 6, 1); tap(k); key(112 + 6, 0); }  // Ctrl and a step
static void hold(int k) { key(k, 1); seconds(.4); key(k, 0); }
enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112 };
static int sent; static void count_send(void *x, const uint8_t b[3]) { (void)x; assert(b[1] < 128 && b[2] < 128); sent++; }
static void solo(int steps, int pulses) { agar_track_reset(&T(0), 0); T(0).v[AP_STEPS] = (int16_t)steps; T(0).v[AP_PULSES] = (int16_t)pulses; }
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)

static uint64_t at[100000]; static int note[100000], vel[100000];

static void rhythm(void) {
    agar_track t;
    for (int n = 1; n <= 64; n++) for (int p = 0; p <= n; p++) {
        agar_track_reset(&t, 0); t.v[AP_STEPS] = (int16_t)n; t.v[AP_PULSES] = (int16_t)p;
        int count = 0, prev = -1, first = -1, small = 99, big = 0;
        for (int i = 0; i < n; i++) if (agar_hit(&t, i)) { count++; if (prev >= 0) { int g = i - prev; if (g < small) small = g; if (g > big) big = g; } else first = i; prev = i; }
        CHECK(count == p);
        if (p) { int g = first + n - prev; if (g < small) small = g; if (g > big) big = g; CHECK(big - small <= 1 && first == 0); }  // as even as it gets, starting on 1
        for (int r = 0; r < n; r += 5) { t.v[AP_ROTATE] = (int16_t)r; int k = 0; for (int i = 0; i < n; i++) k += agar_hit(&t, i); CHECK(k == p); if (p) CHECK(agar_hit(&t, r)); }
    }
}

// Pulses says how many generated hits there are, also after some were taken out. The others don't move.
static void taking_out(void) {
    for (int n = 3; n <= 40; n += 7) for (int p = 1; p <= n; p++) for (int r = 0; r < n; r += 3) {
        reset(); solo(n, p); T(0).v[AP_ROTATE] = (int16_t)r; bool was[64]; for (int i = 0; i < n; i++) was[i] = agar_hit(&T(0), i);
        int left = p; for (int i = 0; i < n; i += 2) if (was[i]) { tap(i); left--; CHECK(T(0).v[AP_PULSES] == left); }
        for (int i = 0; i < n; i++) CHECK(agar_hit(&T(0), i) == (was[i] && i % 2));
        for (int i = 0; i < n; i += 2) if (was[i]) tap(i);
        for (int i = 0; i < n; i++) CHECK(agar_hit(&T(0), i) == was[i]);
        CHECK(T(0).v[AP_PULSES] == p); for (int i = 0; i < 64; i++) CHECK(!T(0).hand[i]);
    }
    reset(); solo(16, 7); tap(0); CHECK(T(0).v[AP_PULSES] == 6 && !agar_hit(&T(0), 0)); tap(PAR + 1); tap(PAR + 1); tap(VAL + 6); CHECK(T(0).v[AP_PULSES] == 7 && agar_hit(&T(0), 0));  // turned up again: back
    tap(0); tap(PAR); tap(PAR); tap(VAL + 2); CHECK(T(0).v[AP_STEPS] == 12 && T(0).v[AP_PULSES] == 6 && agar_hit(&T(0), 0));  // other Steps too
    // more Pulses than Steps, from a longer track
    reset(); solo(16, 16); T(0).v[AP_STEPS] = 8; tap(3); CHECK(T(0).v[AP_PULSES] == 7); int k = 0; for (int i = 0; i < 8; i++) k += agar_hit(&T(0), i); CHECK(k == 7);
}

static void timing(void) {
    int sizes[] = {64, 256, 441, 1024, 4096}; double tempos[] = {60, 119.97, 174, 280};
    for (int si = 0; si < 5; si++) for (int ti = 0; ti < 4; ti++) for (int h = 0; h < 2; h++) for (int d = 0; d < 12; d++) {
        reset(); solo(16, 16); T(0).v[AP_DIVISION] = (int16_t)d; T(0).v[AP_LENGTH] = 8; sr = 44100; tempo = tempos[ti]; host = h; beat = h ? 7.3 : 0;
        double from = h ? 7.3 * 4 : 0, len = AGAR_DIVISIONS[d];
        if (!h) { agar_key(&c->from_screen, CTL, 1); agar_key(&c->from_screen, CTL, 0); }
        while (now_ < 30 * sr) block((uint32_t)sizes[si]);
        int n = ons(0, at, NULL, NULL); double first = ceil(from / len - 1e-6) * len, worst = 0;
        for (int i = 0; i < n; i++) worst = fmax(worst, fabs((double)at[i] - (first + i * len - from) * 15 / tempo * sr));
        int want = (int)floor((from + now_ / sr * tempo / 15 - first) / len + 1);
        if (worst > 1.01 || abs(n - want) > 1) { printf("timing: size %d tempo %.2f host %d div %d: %d notes (want %d), worst %.2f samples\n", sizes[si], tempo, h, d, n, want, worst); exit(1); }
        if (!h) { agar_key(&c->from_screen, CTL, 1); block(64); } else { host = false; block(64); }
        CHECK(!unbalanced());
    }
    // 5 steps against 4 beats, starting over every bar; then endless
    reset(); solo(5, 1); T(0).v[AP_LENGTH] = 0; host = true; seconds(4); int n = ons(0, at, NULL, NULL);
    CHECK(n == 8); for (int i = 0; i < 8; i++) CHECK(llabs((long long)at[i] - (long long)((i / 4) * 96000 + i % 4 * 5 * 6000)) <= 1);
    reset(); solo(5, 1); T(0).v[AP_LENGTH] = 8; host = true; seconds(4); n = ons(0, at, NULL, NULL);
    CHECK(n == 7); for (int i = 0; i < n; i++) CHECK(llabs((long long)at[i] - i * 30000LL) <= 1);
    // swing and delay, early ones too: nothing lost, nothing twice
    for (int tim = -7; tim <= 8; tim++) for (int del = -7; del <= 8; del += 3) for (int sp = 0; sp < 3; sp++) {
        reset(); solo(16, 16); T(0).v[AP_TIMING] = (int16_t)tim; T(0).v[AP_DELAY] = (int16_t)del; T(0).v[AP_TIMING_SPREAD] = (int16_t)sp; host = true; seconds(2); n = ons(0, at, NULL, NULL);
        CHECK(n >= 15 && n <= 17);
        for (int i = 1; i < n && i < 16; i++) CHECK(fabs((double)at[i] - (i + ((i >> sp) & 1) * tim / 24. + del / 24.) * 6000) <= 1.01);
    }
    // Delay up to a quarter note either way: nothing piles up at the start, and every step keeps its place
    for (int d = 0; d < 12; d++) for (int del = -96; del <= 96; del += 8) {
        reset(); solo(16, 16); T(0).v[AP_DIVISION] = (int16_t)d; T(0).v[AP_DELAY] = (int16_t)del; host = true; seconds(6); n = ons(0, at, NULL, NULL); double len = AGAR_DIVISIONS[d], off = del / 24.;
        for (int i = 0; i < n; i++) { double x = (double)at[i] / 6000 - off, near = round(x / len) * len; CHECK(at[i] == 0 ? x - near <= len / 2 + 1e-3 : fabs(x - near) * 6000 <= 1.01); if (i) CHECK(at[i] - at[i - 1] >= (uint64_t)(len * 6000 * .49)); }
        CHECK(n >= (int)((48 - fmax(off, 0)) / len) - 1);
    }
    // turned down while it runs: no burst either
    reset(); solo(16, 16); host = true; seconds(1); T(0).v[AP_DELAY] = -96; seconds(1); n = ons(0, at, NULL, NULL); for (int i = 1; i < n; i++) CHECK(at[i] - at[i - 1] >= 2990); CHECK(n >= 15);
    // every step can have its own Timing, whichever it is
    reset(); solo(16, 16); agar_set(&T(0), AP_TIMING, 2, 8); agar_set(&T(0), AP_TIMING, 5, -6); host = true; seconds(1.9); n = ons(0, at, NULL, NULL); for (int i = 0; i < n; i++) CHECK(fabs((double)at[i] - (i + (i == 2) / 3. - (i == 5) * .25) * 6000) <= 1.01);
    // Steps past 16 are heard without touching Length
    reset(); solo(64, 0); T(0).hand[40] = 1; host = true; seconds(9); n = ons(0, at, NULL, NULL); CHECK(n == 1 && at[0] == 40 * 6000);
    // the host jumps back, forward and stops
    reset(); solo(16, 16); host = true; seconds(1); beat = 0; seconds(1); beat = 64.1; seconds(1); host = false; seconds(1);
    CHECK(!unbalanced()); n = ons(0, at, NULL, NULL); CHECK(n >= 24 && n <= 25);
    CHECK(atomic_load(&c->at_step[0]) == -1 && !atomic_load(&c->running));
    // the Play key pauses and rejoins while the host runs
    reset(); solo(16, 16); host = true; seconds(1); tap(CTL); n_got = 0; seconds(1); CHECK(!ons(0, 0, 0, 0)); tap(CTL); seconds(1); CHECK(ons(0, at, 0, 0) >= 7);
}

static void repeats(void) {
    // 3 repeats at 1/32 after each of 4 pulses
    reset(); solo(16, 4); T(0).v[AP_REPEATS] = 3; T(0).v[AP_TIME] = 5; T(0).v[AP_RAMP] = -4; host = true; seconds(2);
    int n = ons(0, at, note, vel); CHECK(n == 16);
    for (int i = 0; i < 16; i++) { CHECK(llabs((long long)at[i] - (i / 4 * 24000 + i % 4 * 3000)) <= 1); CHECK(vel[i] == 95 - i % 4 * 20); }
    // choke: many repeats never pass the next pulse and never double it
    reset(); solo(16, 4); T(0).v[AP_REPEATS] = 48; T(0).v[AP_TIME] = 5; host = true; seconds(4); n = ons(0, at, NULL, NULL); CHECK(n == 64);
    for (int i = 1; i < n; i++) CHECK(llabs((long long)(at[i] - at[i - 1]) - 3000) <= 1);
    // tail: repeats of one pulse run on under the next
    reset(); solo(16, 2); T(0).v[AP_REPEATS] = 12; T(0).v[AP_TIME] = 4; T(0).v[AP_TAIL] = 1; T(0).v[AP_STYLE] = 6; T(0).notes[0] = 57; T(0).notes[1] = 60; T(0).notes[2] = 64; T(0).note_count = 3; host = true; seconds(2);
    n = ons(0, at, NULL, NULL); CHECK(n == 16 + 5);
    // pace: slower to the right, faster to the left
    for (int p = -7; p <= 8; p += 15) { reset(); solo(16, 1); T(0).v[AP_REPEATS] = 4; T(0).v[AP_TIME] = 4; T(0).v[AP_PACE] = (int16_t)p; host = true; seconds(1.9); n = ons(0, at, NULL, NULL); CHECK(n == 5);
        for (int i = 2; i < 5; i++) CHECK(p > 0 ? at[i] - at[i - 1] > at[i - 1] - at[i - 2] : at[i] - at[i - 1] < at[i - 1] - at[i - 2]); }
    // endless: with Choke it fills every gap to the next pulse, with Tail it goes on until the track stops or Clear is pressed
    reset(); solo(16, 4); T(0).v[AP_REPEATS] = AGAR_ENDLESS; host = true; seconds(4); n = ons(0, at, NULL, NULL); CHECK(n == 64);
    reset(); solo(64, 1); T(0).v[AP_REPEATS] = AGAR_ENDLESS; T(0).v[AP_TIME] = 4; T(0).v[AP_TAIL] = 1; host = true; seconds(7.9); n = ons(0, at, NULL, NULL); CHECK(n == 64); T(0).v[AP_PULSES] = 0; open_par(4); n_got = 0; seconds(1); CHECK(ons(0, 0, 0, 0) >= 7);
    tap(CTL + 5); n_got = 0; seconds(1); CHECK(!ons(0, 0, 0, 0) && strstr(c->song.detail, "have stopped")); tap(CTL + 5);
    reset(); solo(16, 16); T(0).v[AP_REPEATS] = AGAR_ENDLESS; T(0).v[AP_TAIL] = 1; host = true; seconds(20); int alive = 0; for (int i = 0; i < AGAR_ECHOES; i++) alive += c->echoes[i].active; CHECK(alive <= 9); host = false; block(64); CHECK(!unbalanced());
    // turned down while repeats run: they stop
    reset(); solo(64, 1); T(0).v[AP_REPEATS] = 48; T(0).v[AP_TIME] = 4; host = true; seconds(1); T(0).v[AP_REPEATS] = 0; seconds(.2); n_got = 0; seconds(1); CHECK(!ons(0, 0, 0, 0));
    // a note is as long as Sustain says, counted in steps, repeats too
    reset(); solo(16, 1); T(0).v[AP_REPEATS] = 2; T(0).v[AP_TIME] = 2; T(0).v[AP_SUSTAIN] = 200; host = true; seconds(1.9); CHECK(n_got >= 4); for (int i = 0; i + 1 < n_got; i += 2) CHECK(got[i].b[0] == 0x90 && got[i + 1].b[0] == 0x80 && llabs((long long)(got[i + 1].at - got[i].at) - 12000) <= 2);
    // probability: nothing at the far ends, repeats survive on the left side
    reset(); solo(16, 16); T(0).v[AP_PROBABILITY] = 8; host = true; seconds(8); CHECK(ons(0, 0, 0, 0) == 0);
    reset(); solo(16, 16); T(0).v[AP_PROBABILITY] = -7; host = true; seconds(8); CHECK(ons(0, 0, 0, 0) == 0);
    reset(); solo(16, 16); T(0).v[AP_PROBABILITY] = 4; host = true; seconds(60); n = ons(0, 0, 0, 0); CHECK(n > 150 && n < 340);
}

static void pitches(void) {
    CHECK(agar_shift(60, 1, 0xFFF) == 61);
    agar_track t; agar_track_reset(&t, 0); uint16_t s = agar_scale(&t);  // A minor
    CHECK(s == (1 << 0 | 1 << 2 | 1 << 4 | 1 << 5 | 1 << 7 | 1 << 9 | 1 << 11));
    CHECK(agar_shift(57, 2, s) == 60 && agar_shift(57, 4, s) == 64 && agar_shift(64, -4, s) == 57 && agar_shift(61, 0, s) == 62);
    for (int sc = 0; sc < AGAR_SCALES; sc++) for (int root = 0; root < 12; root++) for (int up = -7; up <= 8; up++) {
        t.v[AP_SCALE] = (int16_t)sc; t.v[AP_ROOT] = (int16_t)root; t.v[AP_PITCH] = (int16_t)up; s = agar_scale(&t); int want[8], heard[8], n = 0;
        for (int k = 48; k < 84 && n < 8; k++) if (s >> k % 12 & 1) want[n++] = k;
        agar_set_pool(&t, -1, want, n); CHECK(agar_pool(&t, -1, heard) == n); for (int i = 0; i < n; i++) CHECK(heard[i] == want[i]);  // what you press is what you hear
    }
    // every style and phrase stays in the scale
    for (int st = 0; st < 10; st++) for (int ph = 0; ph < 8; ph++) {
        reset(); solo(16, 11); T(0).v[AP_STYLE] = (int16_t)st; T(0).v[AP_PHRASE] = (int16_t)ph; T(0).v[AP_RANGE] = 9; T(0).v[AP_VOICING] = (int16_t)(st % 2 ? -5 : 6); T(0).v[AP_PHRASE_LENGTH] = 0; T(0).v[AP_REPEATS] = 2;
        T(0).v[AP_SCALE] = 3; T(0).notes[0] = 57; T(0).notes[1] = 60; T(0).notes[2] = 64; T(0).note_count = 3; host = true; seconds(4);
        int n = ons(0, at, note, NULL); CHECK(n > 40); s = agar_scale(&T(0)); int low = 127, high = 0;
        for (int i = 0; i < n; i++) { CHECK(s >> note[i] % 12 & 1); if (note[i] < low) low = note[i]; if (note[i] > high) high = note[i]; }
        CHECK(high - low >= 12); host = false; block(64); CHECK(!unbalanced());
    }
    // mono fixed walks through the notes, on through the bars; poly plays them together
    reset(); host = true; seconds(6); int n = ons(0, at, note, NULL); CHECK(n == 21); for (int i = 0; i < n; i++) CHECK(note[i] == (int[]){57, 60, 64}[i % 3]);
    reset(); T(0).v[AP_STYLE] = 0; host = true; seconds(2); CHECK(ons(0, at, note, NULL) == 21);
    // sustain 100%: over just before the next step
    reset(); solo(16, 16); host = true; seconds(2);
    for (int i = 1; i < n_got; i++) CHECK((got[i].b[0] >> 4) == (i % 2 ? 8 : 9));
    // extra channels
    reset(); solo(16, 4); T(0).more_channels = 1 << 4; host = true; seconds(2); CHECK(ons(0, 0, 0, 0) == 4 && ons(4, 0, 0, 0) == 4);
}

// Style, note by note. A C E with Voicing +3 has six rungs: A3 C4 E4 A4 C5 E5.
static void styles(void) {
    static const struct { int style, voicing, down, repeats, tail; const char *want; } CASES[] = {
        {5, 0, 0, 0, 0, "57 60 64 57 60 64 57 60"}, {5, 1, 0, 0, 0, "60 64 69 60 64 69 60 64"}, {5, -1, 0, 0, 0, "52 57 60 52 57 60 52 57"}, {5, 0, 1, 0, 0, "64 60 57 64 60 57 64 60"},
        {6, 3, 0, 0, 0, "57 60 64 69 72 76 57 60"}, {6, 3, 1, 0, 0, "76 72 69 64 60 57 76 72"}, {6, -2, 0, 0, 0, "48 52 57 60 64 48 52 57"}, {6, -2, 1, 0, 0, "64 60 57 52 48 64 60 57"},
        {7, 3, 0, 0, 0, "57 64 60 69 64 72 69 76"}, {7, 0, 0, 0, 0, "57 64 60 57 64 60 57 64"}, {8, 1, 0, 0, 0, "57 60 64 69 64 60 57 60"}, {9, 2, 0, 0, 0, "57 64 60 69 64 72 64 69"},
        {0, 0, 0, 0, 0, "57,60,64 57,60,64 57,60,64"}, {0, 2, 0, 0, 0, "64,69,72 64,69,72 64,69,72"}, {0, -1, 0, 0, 0, "52,57,60 52,57,60"},
        {1, 2, 0, 0, 0, "57,60,64 60,64,69 64,69,72 57,60,64"}, {1, 2, 1, 0, 0, "64,69,72 60,64,69 57,60,64 64,69,72"}, {1, -1, 1, 0, 0, "57,60,64 52,57,60 57,60,64"}, {1, -1, 0, 0, 0, "52,57,60 57,60,64 52,57,60"},
        {2, 3, 0, 0, 0, "57,60,64 64,69,72 60,64,69 69,72,76 57,60,64"}, {3, 2, 0, 0, 0, "57,60,64 60,64,69 64,69,72 60,64,69 57,60,64"}, {4, 2, 0, 0, 0, "57,60,64 64,69,72 60,64,69 64,69,72 57,60,64 60,64,69 57,60,64"},
        {6, 0, 0, 1, 0, "57 60 64 57 60 64 57 60"},   // Choke: pulses and repeats walk together
        {6, 0, 0, 1, 1, "57 60 57 60 57 60 57 60"},   // Tail: every pulse starts it over
        {1, 1, 0, 1, 1, "57,60,64 60,64,69 57,60,64 60,64,69"}};
    for (size_t i = 0; i < sizeof CASES / sizeof *CASES; i++) {
        reset(); solo(16, 8); T(0).v[AP_STYLE] = (int16_t)CASES[i].style; T(0).v[AP_VOICING] = (int16_t)CASES[i].voicing; T(0).v[AP_ORDER] = (int16_t)CASES[i].down; T(0).v[AP_REPEATS] = (int16_t)CASES[i].repeats; T(0).v[AP_TAIL] = (int16_t)CASES[i].tail; T(0).v[AP_TIME] = 4;
        T(0).notes[0] = 57; T(0).notes[1] = 60; T(0).notes[2] = 64; T(0).note_count = 3; host = true; seconds(4); int n = ons(0, at, note, NULL); char h[2000] = "";
        for (int k = 0; k < n; k++) { int first = k; while (k + 1 < n && at[k + 1] == at[k]) k++; for (int a = first; a <= k; a++) for (int b = a + 1; b <= k; b++) if (note[b] < note[a]) { int q = note[a]; note[a] = note[b]; note[b] = q; } for (int a = first; a <= k; a++) sprintf(h + strlen(h), "%s%d", a > first ? "," : first ? " " : "", note[a]); }
        if (strncmp(h, CASES[i].want, strlen(CASES[i].want))) { printf("style %d voicing %d down %d: want %s\n got %.90s\n", CASES[i].style, CASES[i].voicing, CASES[i].down, CASES[i].want, h); exit(1); }
    }
    // a rung is never played twice in a row where notes double at the octave
    reset(); solo(16, 16); T(0).v[AP_STYLE] = 6; T(0).v[AP_VOICING] = 4; T(0).notes[0] = 57; T(0).notes[1] = 69; T(0).notes[2] = 76; T(0).note_count = 3; host = true; seconds(4); int n = ons(0, at, note, NULL); for (int i = 1; i < n; i++) CHECK(note[i] != note[i - 1]);
    // Range below 0 turns the phrase upside down; repeats follow both as time goes on
    int up[200], n2; reset(); solo(16, 16); T(0).v[AP_PHRASE_LENGTH] = 0; T(0).v[AP_RANGE] = 5; host = true; seconds(4); n = ons(0, at, note, vel); memcpy(up, note, sizeof up); 
    reset(); solo(16, 16); T(0).v[AP_PHRASE_LENGTH] = 0; T(0).v[AP_RANGE] = -5; host = true; seconds(4); n2 = ons(0, at, note, vel); CHECK(n == n2 && n >= 31);
    uint16_t in = agar_scale(&T(0)); for (int i = 0; i < n; i++) { int a = 0, b = 0; while (agar_shift(57, a, in) < up[i]) a++; while (agar_shift(57, a, in) > up[i]) a--; while (agar_shift(57, b, in) < note[i]) b++; while (agar_shift(57, b, in) > note[i]) b--; CHECK(a == -b); }
    reset(); solo(16, 1); T(0).v[AP_REPEATS] = 15; T(0).v[AP_TIME] = 4; T(0).v[AP_PHRASE_LENGTH] = 0; T(0).v[AP_RANGE] = 5; host = true; seconds(4); n = ons(0, at, note, NULL); for (int i = 0; i < n; i++) CHECK(note[i] == up[i]);
    // a step with its own of everything
    reset(); solo(16, 16); T(0).notes[0] = 57; T(0).notes[1] = 60; T(0).note_count = 2; agar_set(&T(0), AP_VOICING, 3, 2); agar_set(&T(0), AP_STYLE, 4, 5); agar_set(&T(0), AP_RANGE, 5, 7); T(0).v[AP_PHRASE] = 7; agar_set(&T(0), AP_VELOCITY, 6, 120); host = true; seconds(1.9); n = ons(0, at, note, vel);
    int k = 0; for (int st = 0; st < 15; st++) { int count = 0, low = 127; for (; k < n && at[k] == (uint64_t)st * 6000; k++) { count++; if (note[k] < low) low = note[k]; CHECK(vel[k] == (st == 6 ? 120 : 95)); } CHECK(count == (st == 4 ? 1 : 2)); if (st == 3) CHECK(low == 69); if (st == 5) CHECK(low == 45 || low == 69); if (st == 2) CHECK(low == 57); }
}

static void keys(void) {
    // tap and hold
    reset(); solo(16, 4);
    tap(PAR + 8); CHECK(c->song.view == AV_PAGE && c->song.par == 8); tap(PAR + 8); CHECK(c->song.view == AV_STEPS); hold(PAR + 8); CHECK(c->song.view == AV_MIX && c->song.par == 8); tap(PAR + 8); CHECK(c->song.view == AV_STEPS); hold(PAR + 13); CHECK(c->song.view == AV_PAGE && c->song.par == 13); tap(PAR + 13);
    open_par(12); CHECK(c->song.view == AV_PAGE && c->song.par == 12); tap(PAR + 12); CHECK(c->song.view == AV_STEPS);
    tap(PAR + 3); CHECK(c->song.par == 3 && c->song.view == AV_PAGE); tap(PAR + 3);
    // steps by hand: sticky when placed, back again when taken out
    tap(1); CHECK(agar_hit(&T(0), 1)); tap(0); CHECK(!agar_hit(&T(0), 0));
    tap(PAR + 1); tap(PAR + 1); CHECK(T(0).v[AP_PULSES] == 3); tap(VAL + 4); CHECK(T(0).v[AP_PULSES] == 5 && agar_hit(&T(0), 1) && agar_hit(&T(0), 0)); tap(1); CHECK(!T(0).hand[1]);
    tap(20); CHECK(c->song.view == AV_STEPS);  // past the end: nothing
    // two steps at once
    key(2, 1); key(3, 1); key(2, 0); key(3, 0); CHECK(agar_hit(&T(0), 2) && agar_hit(&T(0), 3) != 0);
    // undo all of it
    reset(); agar_pattern *start = malloc(sizeof *start); memcpy(start, &c->song.p, sizeof *start); tap(3); tap(PAR + 8); tap(VAL); tap(0); tap(PAR + 9); tap(VAL + 3); CHECK(c->song.undos == 4);
    while (c->song.undos) tap(CTL + 9);
    CHECK(!memcmp(start, &c->song.p, sizeof *start)); tap(CTL + 9); CHECK(!strcmp(c->song.title, "Nothing to undo")); free(start);
    // a picked step: only that one changes
    reset(); solo(16, 4); pick(4); CHECK(c->song.step == 4); tap(PAR + 8); CHECK(c->song.view == AV_STEPS); tap(VAL + 15); CHECK(agar_get(&T(0), AP_VELOCITY, 4) == 127 && T(0).v[AP_VELOCITY] == 95); tap(4); CHECK(c->song.step == -1 && agar_hit(&T(0), 4));
    key(8, 1); tap(PAR + 9); tap(VAL + 0); key(8, 0); CHECK(c->song.step == -1 && agar_get(&T(0), AP_SUSTAIN, 8) == 10 && agar_get(&T(0), AP_SUSTAIN, 0) == 100 && agar_hit(&T(0), 8));
    // its own chord
    pick(4); hold(PAR + 12); CHECK(c->song.step == 4 && c->song.view == AV_PAGE); tap(9 + 2); int own[8]; CHECK(agar_pool(&T(0), 4, own) == 3 && T(0).note_count == 1); tap(PAR + 12); tap(4); CHECK(c->song.step == -1);
    // values
    tap(VAL + 0); reset(); solo(16, 4); tap(PAR + 0); tap(PAR + 0); tap(VAL + 15); CHECK(T(0).v[AP_STEPS] == 64); tap(VAL + 1); CHECK(T(0).v[AP_STEPS] == 8);
    tap(PAR + 1); tap(PAR + 1); for (int i = 0; i < 16; i++) { tap(VAL + i); CHECK(T(0).v[AP_PULSES] == (i < 8 ? i + 1 : 8)); } tap(VAL); tap(VAL); CHECK(T(0).v[AP_PULSES] == 0);
    // second functions: switched on, or held
    tap(PAR + 8); tap(CTL + 6); tap(VAL + 0); CHECK(T(0).v[AP_PROBABILITY] == -7); tap(CTL + 6); tap(VAL + 0); CHECK(T(0).v[AP_VELOCITY] == 7);
    key(CTL + 6, 1); tap(VAL + 15); key(CTL + 6, 0); CHECK(T(0).v[AP_PROBABILITY] == 8 && c->song.latch == LATCH_NONE);
    // compare tracks: every key gives its own level. Names instead of amounts have no columns
    static const int8_t BOTH[16][2] = {{AP_STEPS, -1}, {AP_PULSES, AP_ROTATE}, {AP_DIVISION, AP_DIRECTION}, {AP_CYCLES, -1}, {AP_REPEATS, AP_RAMP}, {AP_TIME, AP_PACE}, {AP_VOICING, AP_STYLE}, {AP_RANGE, AP_PHRASE}, {AP_VELOCITY, AP_PROBABILITY}, {AP_SUSTAIN, -1}, {AP_RANDOM, AP_RANDOM_VELOCITY}, {AP_TIMING, AP_DELAY}, {AP_PITCH, -1}, {AP_SCALE, AP_ROOT}, {AP_CHANNEL, -1}, {AP_ROUNDS, AP_FILL}};
    reset(); for (int p = 0; p < 16; p++) { hold(PAR + p); if (AGAR_PARAMS[BOTH[p][0]].kind == AGAR_CHOICE || p == 14) { CHECK(c->song.view == AV_PAGE); tap(PAR + p); continue; } CHECK(c->song.view == AV_MIX);
        for (int half = 0; half < 2; half++) for (int r = 0; r < 4; r++) { int par = BOTH[p][half], k = r * 16 + half * 8 + 5; agar_song s; agar_cell v[128]; int was = par < 0 ? 0 : T(5).v[par]; tap(k); agar_read(c, &s); agar_view(c, &s, v);
            if (par < 0 || AGAR_PARAMS[par].kind == AGAR_CHOICE) { CHECK(!v[k].color && (par < 0 || T(5).v[par] == was)); continue; }
            else if (p > 1) for (int q = 0; q < 4; q++) CHECK((v[q * 16 + half * 8 + 5].color % 8 > 1) == (q >= r)); } }
    CHECK(T(5).v[AP_VELOCITY] != 95 && T(0).v[AP_VELOCITY] == 95);
    // mutes land together
    reset(); tap(CTL + 4); tap(TRK + 1); tap(TRK + 2); CHECK(!T(1).mute && c->song.staged == 6); tap(CTL + 4); CHECK(T(1).mute && T(2).mute && !c->song.staged && c->song.latch == LATCH_NONE);
    key(CTL + 4, 1); tap(TRK + 1); CHECK(T(1).mute); key(CTL + 4, 0); CHECK(!T(1).mute && T(2).mute && c->song.cur == 0);
    // or one at a time, with their own keys
    tap(TRK + 8 + 4); CHECK(T(4).mute && c->song.cur == 0); tap(TRK + 8 + 4); CHECK(!T(4).mute); tap(CTL + 4); tap(TRK + 8 + 4); CHECK(!T(4).mute && c->song.staged == 16); tap(CTL + 4); CHECK(T(4).mute); tap(TRK + 7); tap(TRK + 15); CHECK(c->song.cur == 0);
    // Temp: tapped, held, undone, and mutes that wait for it
    reset(); agar_pattern was = c->song.p; tap(CTL + 3); CHECK(c->song.temp); tap(PAR + 8); tap(VAL + 0); open_par(1); tap(3); CHECK(memcmp(&was, &c->song.p, sizeof was)); tap(CTL + 3); CHECK(!c->song.temp && !memcmp(&was, &c->song.p, sizeof was));
    tap(PAR + 1); tap(PAR + 1); key(CTL + 3, 1); tap(VAL + 9); CHECK(memcmp(&was, &c->song.p, sizeof was)); key(CTL + 3, 0); CHECK(!c->song.temp && !memcmp(&was, &c->song.p, sizeof was));
    tap(CTL + 3); tap(CTL + 4); tap(TRK + 3); tap(CTL + 4); CHECK(!T(3).mute && c->song.staged); tap(CTL + 3); CHECK(T(3).mute && !c->song.staged);
    // Clear
    reset(); open_par(12); CHECK(c->song.octave == 3); tap(48 + 1); CHECK(T(0).note_count == 4); tap(CTL + 5); tap(PAR + 12); CHECK(T(0).note_count == 1 && c->song.latch == LATCH_NONE);
    key(CTL + 5, 1); tap(PAR + 9); tap(TRK + 0); key(CTL + 5, 0); CHECK(T(0).v[AP_PULSES] == 0 && c->song.latch == LATCH_NONE); tap(CTL + 9); CHECK(T(0).v[AP_PULSES] == 7);
    // Pitch: chords on the ring, harmony forward and back, keys in and out
    reset(); open_par(12); int p[8]; tap(7);
    tap(16 + 12); CHECK(agar_pool(&T(0), -1, p) == 3 && p[0] == 57 && p[1] == 60 && p[2] == 64); CHECK(!strcmp(c->song.title, "A minor: A3 C4 E4"));
    tap(9 + 1); CHECK(!strcmp(c->song.title, "C major: C4 E4 G4")); tap(48 + 12); CHECK(strstr(c->song.title, "B diminished"));
    tap(9 + 1); tap(15); agar_pool(&T(0), -1, p); CHECK(p[0] == 62 && p[1] == 64); tap(15); tap(15); agar_pool(&T(0), -1, p); CHECK(p[0] == 62 && p[1] == 65 && p[2] == 69); tap(47); tap(47); tap(47); agar_pool(&T(0), -1, p); CHECK(p[0] == 60 && p[1] == 64 && p[2] == 67); c->song.octave = 4;
    tap(14); agar_pool(&T(0), -1, p); CHECK(p[0] == 62 && T(0).v[AP_PITCH] == 1); tap(16 + 14); CHECK(T(0).v[AP_PITCH] == 0);
    tap(33); CHECK(T(0).note_count == 3 && strstr(c->song.title, "outside")); tap(49); CHECK(T(0).note_count == 4); tap(49); CHECK(T(0).note_count == 3);
    // heard once while stopped
    seconds(1); n_got = 0; tap(50); seconds(1); int one = ons(0, 0, 0, 0); CHECK(one == 0 && !unbalanced()); tap(50); seconds(1); CHECK(ons(0, 0, 0, 0) == 1 && !unbalanced());
    // user scale
    reset(); open_par(13); tap(48 + 1); CHECK(T(0).v[AP_SCALE] == 7 && agar_scale(&T(0)) >> 1 & 1); for (int i = 0; i < 12; i++) { while (agar_scale(&T(0)) >> i & 1 && agar_scale(&T(0)) != 1 << i) tap(48 + i); }
    CHECK(__builtin_popcount(agar_scale(&T(0))) == 1); host = true; seconds(2); host = false; block(64); CHECK(!unbalanced());
    // knobs: one undo for a whole turn
    reset(); tap(PAR + 8); int u = c->song.undos; agar_knob(&c->from_screen, 0, AGAR_KNOB_START, 0); for (int i = 1; i < 100; i++) { agar_knob(&c->from_screen, 0, AGAR_KNOB_TURN, i); block(64); } agar_knob(&c->from_screen, 0, AGAR_KNOB_END, 0); agar_knob(&c->from_screen, 1, AGAR_KNOB_TURN, -3); block(64);
    CHECK(T(0).v[AP_VELOCITY] == 99 && T(0).v[AP_PROBABILITY] == -3 && c->song.undos == u + 2); tap(CTL + 9); tap(CTL + 9); CHECK(T(0).v[AP_VELOCITY] == 95);
    // through the host
    uint8_t other[3] = {0x90, 60, 100}, cmd[3] = {0xAE, 3, 65};
    for (int old = 0; old < 2; old++) {  // both versions of the grid script; notes on channel 16 are only keys for the old one
        reset(); atomic_store(&c->old_script, old); uint8_t on[3] = {old ? 0x9F : 0xAD, PAR + 8, 127}, off[3] = {old ? 0x8F : 0xAD, PAR + 8, 0}, note[3] = {0x9F, PAR + 8, 127};
        CHECK(agar_host_midi(c, on, 3) && agar_host_midi(c, off, 3) && agar_host_midi(c, cmd, 3) && !agar_host_midi(c, other, 3) && !agar_host_midi(c, on, 1)); block(64); CHECK(c->song.view == AV_PAGE && !atomic_load(&c->down[PAR + 8]));
        CHECK(agar_host_midi(c, note, 3) == old);
    }
}

static agar_cell seen[128];
static void look(void) { static agar_song s; agar_read(c, &s); agar_view(c, &s, seen); }
static void press(int k) { key(k, 1); block(1200); }
static void let(int k) { key(k, 0); }

static void all_tracks(void) {
    reset(); tap(CTL + 10); CHECK(c->song.view == AV_TRACKS); look(); CHECK(!strcmp(seen[CTL + 10].label, "Euclid") && !strcmp(seen[CTL + 11].label, "Biblion") && !strcmp(seen[CTL + 12].label, "Petri"));
    for (int t = 0; t < AGAR_TRACKS; t++) for (int i = 0; i < 16; i++) CHECK((seen[t * 16 + i].color % 8 > 2) == agar_hit(&T(t), i));
    for (int t = 0; t < AGAR_TRACKS; t++) for (int i = 0; i < 16; i += 5) { bool was = agar_hit(&T(t), i); tap(t * 16 + i); CHECK(agar_hit(&T(t), i) != was && c->song.cur == t && c->song.view == AV_TRACKS); }
    int left = c->song.undos; CHECK(left == AGAR_TRACKS * 4); while (c->song.undos) tap(CTL + 9); CHECK(!agar_hit(&T(3), 0) && agar_hit(&T(0), 0));
    // rows of the other views mean steps here
    tap(PAR + 2); CHECK(agar_hit(&T(5), 2) && c->song.view == AV_TRACKS && c->song.par == 0); tap(TRK + 9); CHECK(agar_hit(&T(6), 9) && !T(1).mute);
    // hold: that track. Its step stays as it was
    hold(3 * 16 + 4); CHECK(c->song.view == AV_STEPS && c->song.cur == 3 && !agar_hit(&T(3), 4) && c->song.step == -1);
    // in and out again; a step held while the view changes does nothing in the new one
    tap(CTL + 10); tap(CTL + 10); CHECK(c->song.view == AV_STEPS); press(5); tap(CTL + 10); let(5); CHECK(!agar_hit(&T(3), 5) && !agar_hit(&T(0), 6) && c->song.view == AV_TRACKS);
    // two at once in different rows
    press(16 + 1); press(32 + 1); let(16 + 1); let(32 + 1); CHECK(agar_hit(&T(1), 1) && agar_hit(&T(2), 1));
    // two held at once: the first one wins, the second doesn't act on the page that opens
    key(5, 1); key(72, 1); seconds(.5); key(72, 0); key(5, 0); CHECK(c->song.view == AV_STEPS && c->song.cur == 0 && c->song.step == -1); tap(CTL + 10);
    // longer tracks: Next shows the following 16
    T(2).v[AP_STEPS] = 40; tap(CTL + 14); tap(32 + 3); CHECK(agar_hit(&T(2), 19)); tap(16 + 3); CHECK(c->song.cur == 1 && !agar_hit(&T(1), 3)); tap(CTL + 13);
    // Clear, mutes and Temp work here too
    tap(CTL + 5); tap(16 + 1); CHECK(!agar_hit(&T(1), 1)); key(CTL + 4, 1); tap(4 * 16 + 7); tap(5 * 16); CHECK(c->song.staged == 48 && !agar_hit(&T(4), 7)); key(CTL + 4, 0); CHECK(T(4).mute && T(5).mute);
    agar_pattern *was = malloc(sizeof *was); memcpy(was, &c->song.p, sizeof *was); key(CTL + 3, 1); tap(7); tap(24); key(CTL + 3, 0); CHECK(!memcmp(was, &c->song.p, sizeof *was)); free(was);
    // the playhead runs in every row
    host = true; seconds(.4); look(); for (int t = 0; t < 4; t++) CHECK(seen[t * 16 + 3].color == 7);
    host = false; block(64);
}

// What it says about scales, against what any theory book says.
static void theory(void) {
    static const char *const NAMES[] = {  // scale, root, notes, about
        "1 0 C D E F G A B|No sharps or flats. Same notes as A minor", "1 7 G A B C D E F#|1 sharp: F#. Same notes as E minor", "1 2 D E F# G A B C#|2 sharps: F# C#. Same notes as B minor",
        "1 9 A B C# D E F# G#|3 sharps: F# C# G#. Same notes as F# minor", "1 4 E F# G# A B C# D#|4 sharps: F# C# G# D#. Same notes as C# minor", "1 11 B C# D# E F# G# A#|5 sharps: F# C# G# D# A#. Same notes as G# minor",
        "1 6 F# G# A# B C# D# E#|6 sharps: F# C# G# D# A# E#. Same notes as D# minor", "1 1 Db Eb F Gb Ab Bb C|5 flats: Bb Eb Ab Db Gb. Same notes as Bb minor", "1 8 Ab Bb C Db Eb F G|4 flats: Bb Eb Ab Db. Same notes as F minor",
        "1 3 Eb F G Ab Bb C D|3 flats: Bb Eb Ab. Same notes as C minor", "1 10 Bb C D Eb F G A|2 flats: Bb Eb. Same notes as G minor", "1 5 F G A Bb C D E|1 flat: Bb. Same notes as D minor",
        "2 9 A B C D E F G|No sharps or flats. Same notes as C major", "2 4 E F# G A B C D|1 sharp: F#. Same notes as G major", "2 0 C D Eb F G Ab Bb|3 flats: Bb Eb Ab. Same notes as Eb major", "2 1 C# D# E F# G# A B|4 sharps: F# C# G# D#. Same notes as E major",
        "11 2 D E F G A B C|No sharps or flats. Same notes as C major", "12 4 E F G A B C D|No sharps or flats. Same notes as C major", "13 5 F G A B C D E|No sharps or flats. Same notes as C major", "14 7 G A B C D E F|No sharps or flats. Same notes as C major", "15 11 B C D E F G A|No sharps or flats. Same notes as C major",
        "10 9 A B C D E F G#|A minor with its 7th raised to G#", "16 9 A B C D E F# G#|A minor with its 6th and 7th raised to F# and G#", "3 9 A C D E G|A minor without its 2nd and 6th", "8 0 C D E G A|C major without its 4th and 7th",
        "9 9 A C D Eb E G|A minor pentatonic plus Eb, the blue note", "17 0 C D E F# G# Bb|Only whole steps", "18 0 C D Eb F Gb Ab A B|Whole and half", "4 0 C D Eb G Ab|A five-note", "5 0 C Db F Gb Bb|A five-note", "6 0 C E G B|The four notes of a C major 7th chord", "0 0 C C# D Eb E F F# G Ab A Bb B|All 12"};
    agar_lesson l; agar_song *s = calloc(1, sizeof *s); agar_song_reset(s); agar_track *t = &s->p.t[0];
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) {
        int sc, root, at = 0; sscanf(NAMES[i], "%d %d%n", &sc, &root, &at); t->v[AP_SCALE] = (int16_t)sc; t->v[AP_ROOT] = (int16_t)root; agar_teach(s, &l); char got_[64] = "";
        for (int k = 0; k < l.count; k++) { strcat(got_, " "); strcat(got_, l.note[k].name); }
        const char *bar = strchr(NAMES[i], '|'); if (strncmp(got_, NAMES[i] + at, (size_t)(bar - NAMES[i] - at)) || (size_t)(bar - NAMES[i] - at) != strlen(got_) || strncmp(l.about, bar + 1, strlen(bar + 1))) { printf("theory: %s\n got %s | %s\n", NAMES[i], got_, l.about); exit(1); }
    }
    static const char *const CHORDS[] = {"1 0 I C    ii Dm    iii Em    IV F    V G    vi Am    vii\u00B0 Bdim", "2 9 i Am    ii\u00B0 Bdim    III C    iv Dm    v Em    VI F    VII G", "10 9 i Am    ii\u00B0 Bdim    III+ Caug    iv Dm    V E    VI F    vii\u00B0 G#dim", "1 6 I F#    ii G#m    iii A#m    IV B    V C#    vi D#m    vii\u00B0 E#dim", "3 0 "};
    for (size_t i = 0; i < sizeof CHORDS / sizeof *CHORDS; i++) { int sc, root, at; sscanf(CHORDS[i], "%d %d%n", &sc, &root, &at); t->v[AP_SCALE] = (int16_t)sc; t->v[AP_ROOT] = (int16_t)root; agar_teach(s, &l); if (strcmp(l.chords, CHORDS[i] + at + 1)) { printf("chords: %s\n got %s\n", CHORDS[i], l.chords); exit(1); } }
    for (int sc = 0; sc < AGAR_SCALES; sc++) for (int root = 0; root < 12; root++) for (int place = 0; place < 9; place++) {
        t->v[AP_SCALE] = (int16_t)sc; t->v[AP_ROOT] = (int16_t)root; s->place = place; agar_teach(s, &l);
        unsigned notes = 0, letters = 0; int sum = 0; for (int k = 0; k < l.count; k++) { notes |= 1u << l.note[k].pc; letters |= 1u << (l.note[k].name[0] - 'A'); sum += l.note[k].step; CHECK(l.note[k].pc == (root + l.note[k].up) % 12 && strlen(l.note[k].name) < 4); }
        CHECK(notes == agar_scale(t) && sum == 12); if (l.count == 7) CHECK(letters == 0x7F);  // the same notes as the sequencer, every letter once
        // the shape text really leads from the root to the note
        for (int k = 1; k < l.count; k++) { int up = 0, n, d = 0; const char *q = l.note[k].shape; if (sscanf(q, "%d row%n", &n, &d) == 1 && d) { up += 5 * n; q = strchr(q, ','); if (q) q++; } if (q && sscanf(q, "%d key", &n) == 1) up += strstr(q, "left") ? -n : n; CHECK(up == l.note[k].up); }
        // the hand: a whole octave, one finger per key and row, in the scale, low to high
        int keys_ = 0, low = 999, high = 0; for (int k = 0; k < 96; k++) if (l.finger[k] >= 0) { int n = 30 + 5 * (7 - k / 16) + k % 16; keys_++; CHECK(notes >> n % 12 & 1); if (n < low) low = n; if (n > high) high = n; for (int m = k - k % 16; m < k; m++) if (l.finger[m] > 0 && l.finger[k] > 0) CHECK(l.finger[m] < l.finger[k]); if (sc) CHECK(l.finger[k] >= 1 && l.finger[k] <= 4); }
        CHECK(keys_ == l.count + 1 && high - low == 12 && low % 12 == root);
    }
    // the fingerings in the manual
    static const char *const HANDS[] = {"1 2 24 124 134", "2 2 134 134 13", "3 2 14 13 13", "8 2 24 14 14", "9 2 14 123 13", "11 2 24 124 124", "16 2 24 124 134"};
    s->place = 0; for (size_t i = 0; i < sizeof HANDS / sizeof *HANDS; i++) { int sc, root, at; sscanf(HANDS[i], "%d %d%n", &sc, &root, &at); t->v[AP_SCALE] = (int16_t)sc; t->v[AP_ROOT] = (int16_t)root; agar_teach(s, &l); char h[32] = ""; for (int r = 5; r >= 0; r--) { int any = 0; for (int x = 0; x < 16; x++) if (l.finger[r * 16 + x] > 0) { if (!any++) strcat(h, " "); char f[2] = {(char)('0' + l.finger[r * 16 + x]), 0}; strcat(h, f); } } if (strcmp(h, HANDS[i] + at)) { printf("hand: %s got%s\n", HANDS[i], h); exit(1); } }
    // the first five notes, as every method has them: W W H W and W H W W
    for (int minor = 0; minor < 2; minor++) { t->v[AP_SCALE] = (int16_t)(1 + minor); t->v[AP_ROOT] = 7; agar_teach(s, &l); int up = 0; for (int i = 0; i < 5; i++) { CHECK(l.note[i].up == up); up += l.note[i].step; int keys_ = 0; for (int k = 0; k < 96; k++) if (l.order[k] == i) { keys_++; CHECK((30 + 5 * (7 - k / 16) + k % 16) % 12 == (7 + l.note[i].up) % 12); } CHECK(keys_ == 1); } CHECK(l.note[minor ? 1 : 2].step == 1 && up == 9 - minor); }
    // the user's own scale, and its odd ends
    t->v[AP_SCALE] = 7; for (int m = 1; m < 4096; m += 7) { t->user_scale = (uint16_t)m; t->v[AP_ROOT] = (int16_t)(m % 12); agar_teach(s, &l); unsigned notes = 0; for (int k = 0; k < l.count; k++) notes |= 1u << l.note[k].pc; CHECK(notes == agar_scale(t)); }
    free(s);
}

static void fingers(void) {
    reset(); c->song.lights = LIGHTS_SCALE; tap(CTL + 12); CHECK(c->song.view == AV_KEYS); look(); n_got = 0;
    for (int k = 0; k < 96; k++) {  // fourths: 30 + 5 per row from the bottom + the column
        int row = 7 - k / 16, want = 30 + row * 5 + k % 16; key(k, 1); CHECK(got[n_got - 1].b[0] == 0x90 && got[n_got - 1].b[1] == want && got[n_got - 1].b[2] == 95); block(500); key(k, 0); CHECK(got[n_got - 1].b[0] == 0x80 && got[n_got - 1].b[1] == want);
        static const int A_MINOR[12] = {14, 0, 11, 0, 9, 11, 0, 6, 0, 3, 0, 11}; CHECK(seen[k].color / 8 == A_MINOR[want % 12] && !seen[k].color == !A_MINOR[want % 12]);
    }
    CHECK(n_got == 192 && !unbalanced() && !c->song.undos);
    // the same note in two places: it lasts until both are let go, and lights up in both
    n_got = 0; press(80 + 6); look(); CHECK(seen[80 + 6].color == 7 && seen[64 + 1].color == 7 && seen[64 + 2].color != 7); press(64 + 1); let(80 + 6); CHECK(c->voice_count == 1); let(64 + 1); CHECK(c->voice_count == 0 && !unbalanced());
    // names: one note, an interval, chords in any order
    press(80 + 5); CHECK(!strcmp(c->song.title, "A2 is the root")); press(80 + 8); CHECK(!strcmp(c->song.title, "A2 C3: minor 3rd") && !strcmp(c->song.detail, "3 half steps. It makes a scale or chord minor")); press(80 + 12); CHECK(!strcmp(c->song.title, "A minor: A2 C3 E3")); let(80 + 5); let(80 + 8); let(80 + 12);
    press(80 + 12); press(64 + 10); press(64 + 15); CHECK(!strcmp(c->song.title, "C major: E3 G3 C4") && !strcmp(c->song.detail, "With E in the bass")); let(80 + 12); let(64 + 10); let(64 + 15); press(80 + 2); CHECK(!strcmp(c->song.title, "F#2 is not in A minor")); let(80 + 2);
    // octaves, also while a key is down; the pitch of a held note never changes
    n_got = 0; press(80); tap(CTL + 14); CHECK(c->song.keys_octave == 1 && c->song.window == 0 && !strcmp(c->song.title, "Keys from E3 to Ab6")); let(80); CHECK(!unbalanced()); press(80); CHECK(got[n_got - 1].b[1] == 52); let(80); for (int i = 0; i < 9; i++) tap(CTL + 14); CHECK(c->song.keys_octave == 3); press(15); CHECK(got[n_got - 1].b[1] == 116); let(15); for (int i = 0; i < 9; i++) tap(CTL + 13); press(80); CHECK(got[n_got - 1].b[1] == 16); let(80); tap(CTL + 14); tap(CTL + 14); CHECK(c->song.keys_octave == 0 && !unbalanced());
    // what one key says, in a key with sharps
    T(0).v[AP_SCALE] = 1; T(0).v[AP_ROOT] = 2; press(64 + 4); CHECK(!strcmp(c->song.title, "C#3: major 7th of D") && !strcmp(c->song.detail, "11 half steps. A half step under the root, and pulls up to it. From the root: 2 rows up, 1 key right")); let(64 + 4); press(64 + 3); CHECK(!strcmp(c->song.title, "C3 is not in D major") && !c->song.detail[0]); let(64 + 3); T(0).v[AP_SCALE] = 2; T(0).v[AP_ROOT] = 9;
    // the four layouts, for every scale and root: one key steps through them, and every light means what it says
    CHECK(c->song.lights == LIGHTS_SCALE); tap(CTL + 15); CHECK(c->song.lights == LIGHTS_CHORD); tap(CTL + 15); CHECK(c->song.lights == LIGHTS_ROOTS); tap(CTL + 15); CHECK(c->song.lights == LIGHTS_FIVE); tap(CTL + 15); CHECK(c->song.lights == LIGHTS_POSITION); tap(CTL + 15); CHECK(c->song.lights == LIGHTS_SCALE); { int at = c->song.place; tap(TRK + 15); CHECK(c->song.place == at + 1); c->song.place = at; }
    for (int li = 0; li < LIGHTS_COUNT; li++) for (int sc = 0; sc < AGAR_SCALES; sc++) for (int root = 0; root < 12; root++) {
        agar_do(&c->from_screen, AGAR_DO_LIGHTS, li); agar_do(&c->from_screen, AGAR_DO_SCALE, sc); agar_do(&c->from_screen, AGAR_DO_ROOT, root); if (root % 5 == 4) agar_do(&c->from_screen, AGAR_DO_MOVE, 0); block(64); look(); agar_lesson l; agar_teach(&c->song, &l); uint16_t in = agar_scale(&T(0)); int shown = 0;
        CHECK(c->song.lights == li && T(0).v[AP_SCALE] == sc && T(0).v[AP_ROOT] == root);
        for (int k = 0; k < 96; k++) { int pc = (30 + (7 - k / 16) * 5 + k % 16) % 12, hue = seen[k].color / 8; bool on = seen[k].color, member = in >> pc & 1;
            const agar_degree *d = agar_find_degree(&l, pc); int job = !member ? 0 : !d->up ? 1 : d->shortname[1] - '0';  // the interval's number, whatever its kind
            bool five = l.order[k] >= 0 && l.order[k] < 5, want = member && (li == LIGHTS_SCALE || (li == LIGHTS_ROOTS && pc == root) || (li == LIGHTS_CHORD && job % 2) || (li == LIGHTS_POSITION && l.finger[k] >= 0) || (li == LIGHTS_FIVE && five)); CHECK(on == want); if (on) CHECK(hue == (job == 1 ? 3 : job == 3 ? 14 : job == 5 ? 9 : job == 7 ? 6 : 11)); shown += on && li <= LIGHTS_POSITION;
            CHECK(!!seen[k].under[0] == member); }
        CHECK(li > LIGHTS_POSITION || shown >= 1);
    }
    while (c->song.undos) tap(CTL + 9); T(0).v[AP_SCALE] = 2; T(0).v[AP_ROOT] = 9; c->song.lights = LIGHTS_SCALE; c->song.place = 0; seconds(1); n_got = 0;
    // the track row stays: it picks the synth, also while a key is down, and its mutes work
    n_got = 0; press(20); tap(TRK + 2); CHECK(c->song.cur == 2 && c->song.view == AV_KEYS && c->voice_count == 1); let(20); CHECK(c->voice_count == 0 && !unbalanced()); press(20); CHECK(got[n_got - 1].b[0] == 0x92); let(20); tap(TRK + 8 + 2); CHECK(T(2).mute); press(20); CHECK(c->voice_count == 1); let(20); tap(TRK + 8 + 2); CHECK(!T(2).mute && !unbalanced());
    look(); CHECK(seen[TRK + 2].color / 8 == 2 && !strcmp(seen[TRK + 3].label, "4") && !strcmp(seen[TRK + 8].label, "Mute 1")); key(CTL + 5, 1); tap(TRK + 1); key(CTL + 5, 0); CHECK(!strcmp(c->song.title, "Track 2 cleared") || c->song.latch == LATCH_NONE); tap(TRK); CHECK(c->song.cur == 0);
    // Ctrl shows the plain notes, whatever the scale: the naturals white, nothing else
    for (int sc = 1; sc < 3; sc++) { T(0).v[AP_SCALE] = (int16_t)sc; T(0).v[AP_ROOT] = 2; key(CTL + 6, 1); look(); for (int k = 0; k < 96; k++) { int pc = (30 + (7 - k / 16) * 5 + k % 16) % 12; CHECK((0xAB5 >> pc & 1) == !!seen[k].color && seen[k].color < 8); } tap(84); key(CTL + 6, 0); CHECK(c->song.latch == LATCH_NONE); }
    // over a running track: stopping the host leaves the finger's note alone
    reset(); tap(CTL + 12); host = true; seconds(1); press(80 + 5); seconds(3); host = false; block(256); CHECK(c->voice_count == 1); seconds(1); CHECK(c->voice_count == 1); let(80 + 5); CHECK(c->voice_count == 0 && !unbalanced());
    // the track plays the very note that is held: it comes again, and stays until the finger goes
    reset(); solo(16, 4); T(0).notes[0] = 45; tap(CTL + 12); press(80 + 5); host = true; seconds(1.9); CHECK(ons(0, 0, 0, 0) == 5 && c->voice_count == 1); let(80 + 5); CHECK(c->voice_count == 0); host = false; block(64); CHECK(!unbalanced());
    // leaving the page with a key down, extra channels, a very short tap, a grid that is unplugged
    reset(); T(0).more_channels = 4; tap(CTL + 12); press(40); tap(CTL + 10); CHECK(c->song.view == AV_STEPS && c->voice_count == 2); let(40); CHECK(c->voice_count == 0 && !unbalanced() && c->song.cur == 0); tap(CTL + 12);
    n_got = 0; agar_key(&c->from_link, 40, 1); agar_key(&c->from_link, 40, 0); block(256); CHECK(c->voice_count == 2); block(256); block(256); CHECK(c->voice_count == 0 && !unbalanced() && got[2].at - got[0].at > 400);
    press(40); press(50); key(CTL + 3, 1); atomic_store(&c->let_go, 1); block(256); CHECK(c->voice_count == 0 && !unbalanced()); for (int k = 0; k < 128; k++) CHECK(!atomic_load(&c->down[k])); let(40); CHECK(!unbalanced());
    // opening a song with a key down
    press(40); static char text[1 << 16]; int n = agar_store(c, text, sizeof text); CHECK(agar_restore(c, text, n)); block(64); let(40); CHECK(c->voice_count == 0 && !unbalanced());
}

// Several tracks or steps at once, copying, and everything Clear can do.
static void together(void) {
    // hold a track, tap others: values and pages go to all of them
    reset(); key(TRK, 1); tap(TRK + 2); tap(TRK + 4); key(TRK, 0); CHECK(c->song.cur == 0 && c->song.more_tracks == 20 && !strcmp(c->song.title, "Tracks 1 3 5")); look(); CHECK(seen[TRK].color == 23 && seen[TRK + 2].color / 8 == 2 && seen[TRK + 4].color / 8 == 2 && seen[TRK + 1].color / 8 != 2);
    tap(PAR + 2); tap(VAL + 3); for (int i = 0; i < 7; i++) CHECK(T(i).v[AP_DIVISION] == (i % 2 || i > 4 ? 4 : 3)); CHECK(!strcmp(c->song.detail, "Tracks 1 3 5")); int u = c->song.undos; tap(CTL + 9); CHECK(T(0).v[AP_DIVISION] == 4 && T(2).v[AP_DIVISION] == 4 && c->song.undos == u - 1); tap(VAL + 3);
    // even when the first one already has that value
    T(2).v[AP_DIVISION] = 6; tap(VAL + 3); CHECK(T(2).v[AP_DIVISION] == 3);
    open_par(13); CHECK(!strcmp(c->song.title, "Scale page, tracks 1 3 5")); tap(1); tap(16 + 7); CHECK(T(0).v[AP_ROOT] == 7 && T(2).v[AP_ROOT] == 7 && T(4).v[AP_SCALE] == 1 && T(1).v[AP_SCALE] == 2 && T(1).v[AP_ROOT] == 9); tap(48 + 6); CHECK(T(4).v[AP_SCALE] == 7 && agar_scale(&T(4)) == agar_scale(&T(0)) && T(3).v[AP_SCALE] == 2);
    open_par(12); tap(CTL + 9); tap(8 + 3); CHECK(T(0).note_count == 3 && T(2).note_count == 3 && T(4).note_count == 3 && T(1).note_count == 1); open_par(14); tap(16 + 9); CHECK(T(0).more_channels == 512 && T(4).more_channels == 512 && !T(1).more_channels); tap(8); CHECK(T(0).v[AP_CHANNEL] == 9 && T(2).v[AP_CHANNEL] == 9);
    open_par(4); tap(32 + 15); CHECK(T(4).v[AP_TAIL] == 1 && !T(3).v[AP_TAIL]); open_par(6); tap(32 + 15); tap(32 + 6); CHECK(T(4).v[AP_ORDER] == 1 && T(4).v[AP_STYLE] == 5 && T(1).v[AP_STYLE] == 0); open_par(7); tap(16 + 15); CHECK(T(2).v[AP_PHRASE_LENGTH] == 6); open_par(11); tap(48 + 1); CHECK(T(2).v[AP_TIMING_SPREAD] == 1); tap(CTL + 7); tap(3); CHECK(T(2).v[AP_LENGTH] == 3 && T(1).v[AP_LENGTH] == 8);
    // the slider moves them all by the same amount
    T(2).v[AP_VELOCITY] = 60; tap(PAR + 8); agar_knob(&c->from_screen, 0, AGAR_KNOB_TURN, 105); block(64); CHECK(T(0).v[AP_VELOCITY] == 105 && T(2).v[AP_VELOCITY] == 70 && T(4).v[AP_VELOCITY] == 105 && T(1).v[AP_VELOCITY] == 95);
    // Clear, and out again; a hit goes to the first track alone
    tap(CTL + 5); tap(PAR + 8); CHECK(T(0).v[AP_VELOCITY] == 95 && T(2).v[AP_VELOCITY] == 95); tap(PAR + 8); tap(PAR + 8); if (c->song.view != AV_STEPS) tap(PAR + 8); CHECK(c->song.view == AV_STEPS); tap(1); CHECK(agar_hit(&T(0), 1) && !agar_hit(&T(2), 1)); tap(TRK + 2); CHECK(c->song.cur == 2 && !c->song.more_tracks);
    key(TRK + 2, 1); tap(TRK + 3); tap(TRK + 3); key(TRK + 2, 0); CHECK(!c->song.more_tracks && c->song.cur == 2);

    // several steps: Ctrl and tap, or hold them together
    reset(); solo(16, 4); tap(CTL + 6); tap(0); tap(4); tap(8); CHECK(c->song.step == 0 && c->song.more_steps == (1 << 4 | 1 << 8) && !strcmp(c->song.title, "3 steps picked") && agar_hit(&T(0), 0)); tap(4); CHECK(c->song.more_steps == 1 << 8); tap(CTL + 6); look(); CHECK(seen[0].color == 14 * 8 + 7 && seen[8].color == 14 * 8 + 7 && seen[4].color / 8 != 14);
    tap(PAR + 8); tap(VAL + 15); CHECK(agar_get(&T(0), AP_VELOCITY, 0) == 127 && agar_get(&T(0), AP_VELOCITY, 8) == 127 && agar_get(&T(0), AP_VELOCITY, 4) == 95 && !strcmp(c->song.detail, "Track 1, 2 steps only")); hold(PAR + 12); tap(16 + 12); int own[8]; CHECK(agar_pool(&T(0), 8, own) == 3 && agar_pool(&T(0), 0, own) == 3 && T(0).note_count == 1); tap(PAR + 12); CHECK(c->song.view == AV_STEPS && c->song.step == 0);
    tap(CTL + 5); tap(PAR + 8); CHECK(agar_get(&T(0), AP_VELOCITY, 0) == 95 && agar_get(&T(0), AP_VELOCITY, 8) == 95 && T(0).locked[8]); tap(8); CHECK(c->song.step == -1 && !c->song.more_steps); tap(8); CHECK(!agar_hit(&T(0), 8)); tap(8);
    key(1, 1); key(5, 1); key(9, 1); tap(PAR + 9); tap(VAL + 3); for (int i = 0; i < 16; i++) CHECK(agar_get(&T(0), AP_SUSTAIN, i) == (i == 1 || i == 5 || i == 9 ? 40 : 100)); key(5, 0); CHECK(c->song.step == 1 && c->song.more_steps == 1 << 9); key(1, 0); CHECK(c->song.step == 9 && !c->song.more_steps); key(9, 0); CHECK(c->song.step == -1 && !agar_hit(&T(0), 1) && !agar_hit(&T(0), 9));
    key(2, 1); key(3, 1); seconds(.5); CHECK(c->song.step == 2 && c->song.more_steps == 8); key(2, 0); key(3, 0); CHECK(c->song.step == 2 && c->song.more_steps == 8); tap(3); CHECK(c->song.step == -1);
    // a track that gets shorter lets go of steps it no longer has
    T(0).v[AP_STEPS] = 32; pick(20); agar_turn(&c->from_screen, AP_STEPS, AGAR_KNOB_TURN, 16); block(64); CHECK(T(0).v[AP_STEPS] == 16 && c->song.step == -1);
    // things a step can't have for itself stay as they are
    pick(4); tap(CTL + 5); tap(PAR + 1); CHECK(T(0).v[AP_PULSES] == 4 && !strcmp(c->song.title, "Pulses belongs to the whole track")); tap(4);

    // Copy: a track, onto as many as you like. It stays on its own channel, and muted if it was
    reset(); solo(12, 5); T(0).v[AP_RANGE] = 6; agar_set(&T(0), AP_SUSTAIN, 3, 40); T(3).mute = 1; tap(CTL + 6); tap(CTL + 5); CHECK(c->song.latch == LATCH_COPY); look(); CHECK(!strcmp(seen[CTL + 5].label, "Copy") && seen[CTL + 5].color % 8 == 7 && seen[CTL + 6].color % 8 == 7);
    tap(TRK); tap(TRK + 1); tap(TRK + 3); CHECK(T(1).v[AP_STEPS] == 12 && T(3).v[AP_RANGE] == 6 && agar_get(&T(3), AP_SUSTAIN, 3) == 40 && T(1).v[AP_CHANNEL] == 2 && T(3).v[AP_CHANNEL] == 4 && T(3).mute && !T(1).mute && T(2).v[AP_STEPS] == 16); tap(CTL + 5); CHECK(c->song.latch == LATCH_NONE && !c->song.copy);
    // one parameter, with everything on its page; held keys, and letting go ends it
    T(0).v[AP_PHRASE] = 5; T(0).v[AP_PHRASE_LENGTH] = 4; key(CTL + 6, 1); key(CTL + 5, 1); tap(PAR + 7); tap(TRK + 5); tap(TRK + 6); key(CTL + 5, 0); key(CTL + 6, 0); CHECK(T(5).v[AP_RANGE] == 6 && T(5).v[AP_PHRASE] == 5 && T(6).v[AP_PHRASE_LENGTH] == 4 && T(6).v[AP_STEPS] == 16 && c->song.latch == LATCH_NONE && !c->song.copy);
    // a step, hit or no hit, on this track or another one
    reset(); solo(16, 4); agar_set(&T(0), AP_REPEATS, 4, 3); tap(CTL + 5); tap(CTL + 6); CHECK(c->song.latch == LATCH_COPY); tap(4); tap(5); tap(8); CHECK(agar_hit(&T(0), 5) && agar_get(&T(0), AP_REPEATS, 5) == 3 && agar_get(&T(0), AP_REPEATS, 8) == 3 && T(0).v[AP_PULSES] == 4); tap(CTL + 6); tap(CTL + 6); tap(CTL + 5); tap(1); tap(0); tap(5); CHECK(!agar_hit(&T(0), 0) && !agar_hit(&T(0), 5) && T(0).v[AP_PULSES] == 3 && !T(0).locked[5] && agar_hit(&T(0), 4) && agar_hit(&T(0), 8) && agar_hit(&T(0), 12)); tap(CTL + 5);
    tap(CTL + 10); tap(CTL + 6); tap(CTL + 5); tap(4); tap(2 * 16 + 7); CHECK(agar_hit(&T(2), 7) && agar_get(&T(2), AP_REPEATS, 7) == 3); tap(CTL + 6); tap(CTL + 10);
    // every combination of hit and no hit, on every rotation
    for (int rot = 0; rot < 16; rot++) for (int a = 0; a < 16; a++) for (int b = 0; b < 16; b++) { solo(16, 7); T(0).v[AP_ROTATE] = (int16_t)rot; T(0).hand[3] = 1; if (a != b) { bool was[16], hit = agar_hit(&T(0), a); for (int i = 0; i < 16; i++) was[i] = agar_hit(&T(0), i); c->song.latch = LATCH_COPY; c->song.copy = COPY_NOTHING; tap(a); tap(b); for (int i = 0; i < 16; i++) CHECK(agar_hit(&T(0), i) == (i == b ? hit : was[i])); } }
    c->song.latch = LATCH_NONE; c->song.copy = COPY_NOTHING;

    // Clear. A value: that function alone. The parameter: its whole page
    reset(); T(0).v[AP_PROBABILITY] = 3; T(0).v[AP_VELOCITY] = 20; tap(PAR + 8); tap(CTL + 5); tap(VAL + 2); CHECK(T(0).v[AP_VELOCITY] == 95 && T(0).v[AP_PROBABILITY] == 3 && c->song.latch == LATCH_NONE); tap(CTL + 5); tap(PAR + 8); CHECK(T(0).v[AP_PROBABILITY] == 0);
    // one track in the comparison, one step on the Velocity page
    hold(PAR + 8); T(4).v[AP_PROBABILITY] = 5; T(4).v[AP_VELOCITY] = 5; tap(CTL + 5); tap(32 + 8 + 4); CHECK(T(4).v[AP_PROBABILITY] == 0 && T(4).v[AP_VELOCITY] == 5); open_par(8); tap(3); tap(4); CHECK(T(0).locked[3] && T(0).locked[4]); tap(CTL + 5); tap(16 + 3); CHECK(!T(0).locked[3] && T(0).locked[4]);
    // notes: only this one; back to the root
    open_par(12); tap(CTL + 5); tap(48 + 5); int p[8]; CHECK(agar_pool(&T(0), -1, p) == 1 && p[0] == 57); T(0).v[AP_ROOT] = 2; tap(CTL + 5); tap(PAR + 12); CHECK(T(0).note_count == 1 && T(0).notes[0] == 62);
    // with Ctrl the notes move by octaves, and the keyboard with them
    T(0).v[AP_ROOT] = 9; tap(9 + 1); agar_pool(&T(0), -1, p); int low = p[0], oct = c->song.octave; tap(CTL + 6); look(); CHECK(!strcmp(seen[7].label, "Notes +8")); tap(7); agar_pool(&T(0), -1, p); CHECK(p[0] == low + 12 && p[2] == low + 19 && c->song.octave == oct + 1); tap(23); tap(23); agar_pool(&T(0), -1, p); CHECK(p[0] == low - 12); tap(CTL + 6); tap(7); agar_pool(&T(0), -1, p); CHECK(p[0] == low - 12);
    // Length, a mute, all notes off
    T(0).v[AP_LENGTH] = 2; tap(CTL + 5); tap(CTL + 7); CHECK(T(0).v[AP_LENGTH] == 8 && c->song.view == AV_PAGE); T(3).mute = 1; tap(CTL + 5); tap(TRK + 8 + 3); CHECK(!T(3).mute);
    reset(); tap(CTL + 12); press(20); n_got = 0; tap(CTL + 5); tap(CTL); CHECK(c->voice_count == 0 && !atomic_load(&c->running)); int off = 0; for (int i = 0; i < n_got; i++) off += !got[i].cable && (got[i].b[0] & 0xF0) == 0xB0 && got[i].b[1] == 123; CHECK(off == 16 && got[0].b[0] == 0x80); let(20); CHECK(c->voice_count == 0);
    // what Temp did isn't lost: one Undo brings it back
    reset(); tap(CTL + 3); tap(PAR + 8); tap(VAL + 15); agar_pattern *temp = malloc(sizeof *temp); memcpy(temp, &c->song.p, sizeof *temp); tap(CTL + 3); CHECK(T(0).v[AP_VELOCITY] == 95); tap(CTL + 9); CHECK(!c->song.temp && !memcmp(temp, &c->song.p, sizeof *temp)); free(temp);

    // Prev and Next: only as far as there are steps, and they turn Rotate and Pulses over too
    reset(); solo(64, 0); open_par(1); look(); CHECK(!strcmp(seen[0].label, "1") && !strcmp(seen[32].label, "0") && !strcmp(seen[48].label, "1")); tap(CTL + 13); CHECK(c->song.window == 0); for (int i = 0; i < 5; i++) tap(CTL + 14); CHECK(c->song.window == 3); look(); CHECK(!strcmp(seen[0].label, "33") && !strcmp(seen[32].label, "48") && !strcmp(seen[48].label, "49")); tap(31); CHECK(T(0).v[AP_PULSES] == 64); tap(32 + 15); CHECK(T(0).v[AP_ROTATE] == 63); tap(48); CHECK(!agar_hit(&T(0), 48) && T(0).v[AP_PULSES] == 63);
    tap(TRK + 1); look(); CHECK(!strcmp(seen[0].label, "1") && !strcmp(seen[48].label, "1")); tap(CTL + 14); CHECK(c->song.window == 0);
    // steps that Length cuts off are dim, and really silent
    reset(); solo(32, 32); T(0).v[AP_LENGTH] = 0; block(64); c->dirty = true; block(64); look(); for (int i = 0; i < 32; i++) CHECK((seen[i].color % 8 > 3) == (i < 16));
    // the Pulses page is a step sequencer too
    reset(); solo(16, 4); open_par(1); tap(48 + 2); CHECK(agar_hit(&T(0), 2)); tap(48); CHECK(!agar_hit(&T(0), 0)); tap(CTL + 5); tap(48); CHECK(agar_hit(&T(0), 0));
    // a song from the version before: Pulses counted hits that were taken out, 1 bar was the normal Length, Delay went by the step
    const char *old = "agar 2\ncurrent 0\ntrack 0 pulses 7 delay 4 range 9 notes 1 57\nstep 0 hand -1\ntrack 1 steps 32 pulses 5 notes 1 60\ntrack 2 steps 8 division 3 pulses 3 notes 1 60\ntrack 3 length 3 notes 1 60\nend\n"; agar_song *o = calloc(1, sizeof *o); CHECK(agar_load(o, old, (int)strlen(old)));
    int hits = 0; for (int i = 0; i < 16; i++) hits += agar_hit(&o->p.t[0], i); CHECK(hits == 6 && !agar_hit(&o->p.t[0], 0) && o->p.t[0].v[AP_PULSES] == 6 && o->p.t[0].v[AP_DELAY] == 5 && o->p.t[0].v[AP_RANGE] == 9 && o->p.t[0].v[AP_LENGTH] == 8 && o->p.t[1].v[AP_LENGTH] == 0 && o->p.t[2].v[AP_LENGTH] == 8 && o->p.t[3].v[AP_LENGTH] == 3 && o->p.t[4].v[AP_LENGTH] == 8); free(o);
}

// Finding your way around makes no sound. While stopped, only the Pitch, Scale, Keys and Biblion pages play notes.
static void silence(void) {
    srand(3); reset(); int down[128] = {0};
    for (int i = 0; i < 60000; i++) {
        int k = rand() % 128;
        if (k == CTL || k == CTL + 12 || k == CTL + 11) continue;  // Play, Keys, Biblion
        if (c->song.view == AV_PAGE && (c->song.par == 12 || c->song.par == 13) && !down[k] && k < 64) continue;  // the Pitch and Scale pages' notes
        if (c->song.latch == LATCH_CTRL && c->song.par == 12 && k >= VAL && k < PAR) continue;  // Harmony
        if ((c->song.view == AV_NOTE ? c->song.note.param == AP_PITCH : c->song.view == AV_STEPS && c->song.par == 12) && !down[k] && k >= VAL && k < PAR) continue;  // the note menu lets you hear a new pitch
        down[k] = !down[k]; agar_key(&c->from_link, k, down[k]); block(64u << rand() % 6);
    }
    CHECK(n_got == 0);
}

// What only the window sends: hits, any knob, opening a page, and pointing at an interval.
static void from_the_window(void) {
#define DO(command, value) do { agar_do(&c->from_screen, command, value); block(64); } while (0)
    reset(); solo(16, 4); int u = c->song.undos; DO(AGAR_DO_HIT, 1); CHECK(agar_hit(&T(0), 1) && c->song.undos == u + 1); DO(AGAR_DO_HIT, 1); CHECK(!agar_hit(&T(0), 1)); DO(AGAR_DO_HIT, 16); DO(AGAR_DO_HIT, -1); CHECK(c->song.undos == u + 2);
    // a knob: one gesture is one Undo, and its parameter is the one that is chosen
    for (int p = 0; p < AP_COUNT; p++) { reset(); if (p == AP_CYCLES || p == AP_RANDOM) continue; int was = T(0).v[p], to = was == AGAR_PARAMS[p].hi ? was - 1 : was + 1; u = c->song.undos; agar_turn(&c->from_screen, p, AGAR_KNOB_START, 0); block(64); for (int i = 0; i < 3; i++) { agar_turn(&c->from_screen, p, AGAR_KNOB_TURN, i == 1 ? was : to); block(64); } agar_turn(&c->from_screen, p, AGAR_KNOB_END, 0); block(64); CHECK(T(0).v[p] == to && c->song.undos == u + 1 && !c->knob_open); tap(CTL + 9); CHECK(T(0).v[p] == was); }
    // it turns a step's own value if a step is picked
    reset(); solo(16, 4); pick(4); agar_turn(&c->from_screen, AP_VELOCITY, AGAR_KNOB_TURN, 33); block(64); CHECK(agar_get(&T(0), AP_VELOCITY, 4) == 33 && T(0).v[AP_VELOCITY] == 95);
    // pages
    reset(); T(0).v[AP_STEPS] = 40; DO(AGAR_DO_NOTE, 35); CHECK(c->song.view == AV_NOTE && c->song.note.step == 35 && agar_hit(&T(0), 35)); tap(CTL + 11); CHECK(c->song.view == AV_ROLL && c->song.window == 2); DO(AGAR_DO_VIEW, AV_TRACKS); CHECK(c->song.view == AV_TRACKS); DO(AGAR_DO_VIEW, AV_KEYS); CHECK(c->song.view == AV_KEYS); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PAGE, 2)); block(64); CHECK(c->song.learn.mode == LEARN_PAGE); DO(AGAR_DO_VIEW, AV_STEPS); CHECK(c->song.view == AV_STEPS && !c->song.learn.mode);
    // an interval on the keys: exactly two keys, the right distance apart, named, heard, and gone with the next key
    for (int root = 0; root < 12; root++) for (int f = 0; f < AGAR_INTERVALS; f++) {
        reset(); T(0).v[AP_ROOT] = (int16_t)root; T(0).v[AP_SCALE] = 1; n_got = 0; DO(AGAR_DO_POINT, f); look(); int lit = 0, low = -1, high = -1; for (int k = 0; k < 96; k++) if (seen[k].color) { lit++; int n = 30 + 5 * (7 - k / 16) + k % 16; if (low < 0 || n < low) low = n; if (n > high) high = n; }
        CHECK(lit == (f ? 2 : 1) && high - low == AGAR_FACTS[f].up && low % 12 == root && n_got == (f ? 2 : 1)); tap(CTL + 15); look(); lit = 0; for (int k = 0; k < 96; k++) lit += seen[k].color > 0; CHECK(lit > 2);
        char name[8], want[8]; agar_lesson l; agar_teach(&c->song, &l); agar_spell_fact(&l, f, name); const agar_degree *d = agar_find_degree(&l, (root + AGAR_FACTS[f].up) % 12); snprintf(want, 8, "%s", d ? d->name : name); if (d && !strcmp(d->shortname, AGAR_FACTS[f].shortname)) CHECK(!strcmp(name, want));
    }
}

static void tidy(agar_pattern *p) {  // what a step's locks hold when they are off doesn't matter
    for (int i = 0; i < AGAR_TRACKS; i++) { agar_track *t = &p->t[i]; for (int k = t->note_count; k < 8; k++) t->notes[k] = 0; for (int r = 0; r < 16; r++) for (int p2 = 0; p2 < AP_COUNT; p2++) if (!(t->cycle_has[r] >> p2 & 1)) t->cycle[r][p2] = 0; for (int s = 0; s < 64; s++) { for (int l = 0; l < AL_VALUES; l++) if (!(t->locked[s] >> l & 1)) t->lock[s][l] = 0;
        if (!(t->locked[s] >> AL_NOTES & 1)) t->lock_note_count[s] = 0;
        for (int k = t->lock_note_count[s]; k < 8; k++) t->lock_notes[s][k] = (agar_note){0}; } }
}
static char text[400000], text2[400000];
static int biggest;
static void saving(void) {
    int n = agar_store(c, text, sizeof text); CHECK(n > 0); if (n > biggest) biggest = n;
    agar_song *s = calloc(1, sizeof *s); agar_library *l = calloc(1, sizeof *l); CHECK(agar_load_all(s, NULL, l, text, n)); int m = agar_save_all(s, NULL, l, text2, sizeof text2); free(l); CHECK(m == n && !memcmp(text, text2, (size_t)n));
    agar_pattern *a = malloc(sizeof *a), *b = malloc(sizeof *b); memcpy(a, &c->song.p, sizeof *a); memcpy(b, &s->p, sizeof *b); tidy(a); tidy(b); CHECK(!memcmp(a, b, sizeof *a)); free(a); free(b);
    for (int i = 0; i < 20; i++) { memcpy(text2, text, (size_t)n); for (int k = 0; k < 30; k++) text2[rand() % n] = (char)(rand() % 256); agar_load(s, text2, rand() % n); }  // damaged: no crash
    free(s);
}

static void mashing(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 11);
    for (int round = 0; round < 12; round++) {
        reset(); int down[128] = {0};
        for (int i = 0; i < 12000; i++) {
            for (int j = rand() % 3; j > 0; j--) { int k = rand() % 128; if (k == CTL + 5 && rand() % 4) continue; down[k] = !down[k]; agar_key(k % 2 ? &c->from_link : &c->from_screen, k, down[k]); }
            if (rand() % 150 == 0) agar_do(&c->from_screen, rand() % 5, rand() % 40 - 8);
            if (rand() % 200 == 0) agar_knob(&c->from_screen, rand() % 2, rand() % 3, rand() % 700 - 100);
            if (rand() % 400 == 0) host = !host;
            if (rand() % 600 == 0) beat = rand() % 640 / 7. - 4;
            if (rand() % 300 == 0) tempo = 20 + rand() % 280;
            block(32u << rand() % 7);
            for (int t = 0; t < AGAR_TRACKS; t++) { agar_track *q = &T(t); CHECK(q->note_count >= 1 && q->note_count <= 8); for (int p = 0; p < AP_COUNT; p++) CHECK(q->v[p] >= AGAR_PARAMS[p].lo && q->v[p] <= AGAR_PARAMS[p].hi); }
            if (i % 50 == 0) { agar_cell v[128]; static agar_song s; agar_read(c, &s); agar_view(c, &s, v); for (int k = 0; k < 128; k++) CHECK(v[k].color < 128 && strlen(v[k].label) < 11);
                for (int w = 0; w < 2; w++) if (agar_knob_param(&s, w) >= 0) { int lo, hi, x; agar_knob_range(&s, w, &lo, &hi, &x); CHECK(lo <= x && x <= hi); } }
            if (i % 1500 == 0) saving();
            if (n_got > 300000) { agar_silence(c, emit, NULL); CHECK(!unbalanced()); n_got = 0; }
        }
        saving(); last_frame = 0; block_frames = 1; agar_silence(c, emit, NULL); CHECK(!unbalanced());
    }
    // opening a saved song while playing
    reset(); host = true; seconds(1); solo(7, 3); c->song.p.t[4].v[AP_TIMING] = 1; c->dirty = true; block(64); int n = agar_store(c, text, sizeof text); reset(); host = true; seconds(1.03);
    // a song from the first version, which had 16 tracks: the ones we have, and nothing of the others
    const char *old = "agar 2\ncurrent 12\ntrack 6 pulses 5 notes 1 50\ntrack 9 pulses 9 notes 1 70\nstep 3 hand 1\ntrack 15 steps 32\nend\n"; agar_song *o = calloc(1, sizeof *o); CHECK(agar_load(o, old, (int)strlen(old)) && o->cur == 6 && o->p.t[6].v[AP_PULSES] == 5 && o->p.t[6].v[AP_STEPS] == 16 && !o->p.t[6].hand[3]); free(o);
    CHECK(agar_restore(c, text, n)); CHECK(agar_store(c, text2, sizeof text2) == n && !memcmp(text, text2, (size_t)n)); block(64); CHECK(T(0).v[AP_STEPS] == 7 && !unbalanced()); CHECK(!agar_restore(c, "rubbish", 7) && !agar_restore(c, "", 0));
}

int main(void) {
    c = calloc(1, sizeof *c);
    rhythm(); taking_out(); timing(); repeats(); pitches(); styles(); theory(); keys(); all_tracks(); together(); fingers(); silence(); from_the_window(); mashing();
    // lights: the first picture is all 128 keys, then only changes; an unchanged picture sends nothing
    reset(); agar_cell v[128]; static agar_song s; agar_read(c, &s); agar_view(c, &s, v); sent = 0;
    CHECK(agar_lights(c, v, count_send, NULL) == 128 && sent == 129); sent = 0; CHECK(agar_lights(c, v, count_send, NULL) == 0 && sent == 0);
    host = true; int total = 0; for (int i = 0; i < 300; i++) { for (int k = 0; k < 6; k++) block(256); agar_read(c, &s); agar_view(c, &s, v); total += agar_lights(c, v, count_send, NULL); }
    printf("lights while playing: %.1f keys change per picture. Biggest saved song %d bytes\n", total / 300.0, biggest);
    printf("core: all checks pass\n");
    agar_free(c); free(c);
    return 0;
}
