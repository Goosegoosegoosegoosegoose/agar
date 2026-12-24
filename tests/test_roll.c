// Biblion, the piano roll: what is drawn is what is heard, every gesture, every setting on drawn notes, and older songs.
#include "../core/biblion.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t at; uint8_t b[3]; } ev;
static ev got[600000]; static int n_got; static uint64_t now_; static uint32_t last_frame, block_frames;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x; assert(f < block_frames && b[1] < 128 && b[2] < 128); if (cable) return;
    assert(f >= last_frame && n_got < 600000); last_frame = f; got[n_got].at = now_ + f; memcpy(got[n_got++].b, b, 3);
}
static agar_core *c;
static double beat, tempo = 120; static bool host;
#define SR 48000
#define SIXTEENTH 6000  // samples, at 120
static void reset(void) { agar_free(c); agar_init(c); n_got = 0; now_ = 0; beat = 0; host = false; tempo = 120; }
static void block(uint32_t frames) { last_frame = 0; block_frames = frames; agar_render(c, frames, SR, tempo, beat, host, emit, NULL); now_ += frames; if (host) beat += frames * tempo / 60 / SR; }
static void run(double sixteenths) { for (uint64_t end = now_ + (uint64_t)(sixteenths * SIXTEENTH); now_ < end;) block(end - now_ < 256 ? (uint32_t)(end - now_) : 256); }
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_roll line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)

enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112, UNDO = CTL + 9, CLEAR = CTL + 5, CTRL = CTL + 6, BIB = CTL + 11, DOWN = CTL + 15, PREV = CTL + 13, NEXT = CTL + 14, FREEZE = TRK + 7, UP = TRK + 15 };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); block(480); key(k, 0); }
static void open_par(int p) { tap(80 + p); if (c->song.view != AV_PAGE) tap(80 + p); }
static void hold(int k) { key(k, 1); for (int i = 0; i < 90; i++) block(256); }  // stays down
static void say(int command, int track, int step, int note, int value) { CHECK(agar_roll(&c->from_screen, command, track, step, note, value)); block(64); }

// ---------------------------------------------------------------- what came out, as notes

typedef struct { int pitch, vel; double on, off; } note;
static note out[200000]; static int n_out;
static void collect(void) {  // times in 16ths from the first sample; a note that still sounds has off = -1
    static int open[128]; for (int i = 0; i < 128; i++) open[i] = -1; n_out = 0;
    for (int i = 0; i < n_got; i++) {
        int p = got[i].b[1], kind = got[i].b[0] >> 4; double at = (double)got[i].at / SIXTEENTH; if (kind == 11) continue;
        if (kind == 9) { CHECK(open[p] < 0); open[p] = n_out; out[n_out++] = (note){p, got[i].b[2], at, -1}; } else { CHECK(open[p] >= 0); out[open[p]].off = at; open[p] = -1; }
    }
}
static int hanging(void) { static int on[16][128]; memset(on, 0, sizeof on); int bad = 0; for (int i = 0; i < n_got; i++) { int *q = &on[got[i].b[0] & 15][got[i].b[1]]; if (got[i].b[0] >> 4 == 9) { if ((*q)++) bad++; } else if (got[i].b[0] >> 4 == 8) { if (--*q < 0) bad++; } } for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[i][k]); return bad; }
#define NEAR(a, b) (fabs((a) - (b)) < 2.5 / SIXTEENTH)

// ---------------------------------------------------------------- what should come out, worked out in its own way

typedef struct { int step, pitch, steps, louder; } want;
static want list[512]; static int n_list;
static int by_time(const void *a, const void *b) { const note *x = a, *y = b; return !NEAR(x->on, y->on) ? (x->on < y->on ? -1 : 1) : x->pitch != y->pitch ? x->pitch - y->pitch : x->vel - y->vel; }
static void expect(int line, double len, int steps, double loop, double sustain, double from, double to) {  // the list, over and over, in [from, to)
    static note w[200000]; int n = 0;
    for (long k = 0; k < 100000; k++) {
        long step; double at;  // the kth step that is played
        if (isinf(loop)) { step = k % steps; at = (double)k * len; } else { long per = (long)ceil(loop / len - 1e-6); step = k % per % steps; at = (double)(k / per) * loop + (double)(k % per) * len; }
        if (at >= to) break;
        for (int i = 0; i < n_list; i++) if (list[i].step == step) w[n++] = (note){list[i].pitch, 95 + list[i].louder, at, at + list[i].steps * len * sustain};
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (w[j].pitch == w[i].pitch && w[j].on > w[i].on - 1e-9 && w[j].on < w[i].off) w[i].off = w[j].on;  // struck again
    qsort(w, (size_t)n, sizeof *w, by_time); collect(); qsort(out, (size_t)n_out, sizeof *out, by_time);
    int a = 0, b = 0;
    for (; a < n; a++) {
        if (w[a].on < from - 1e-6 || w[a].on >= to - .01) continue;
        while (b < n_out && out[b].on < from - .01) b++;
        bool same = b < n_out && NEAR(w[a].on, out[b].on) && w[a].pitch == out[b].pitch && w[a].vel == out[b].vel && (w[a].off > to - .05 ? out[b].off < 0 || out[b].off > to - .05 : NEAR(w[a].off, out[b].off));
        if (!same) { printf("line %d, note %d: want %d vel %d at %.3f to %.3f, got %d vel %d at %.3f to %.3f (len %g, %d steps, loop %g, sustain %g)\n", line, a, w[a].pitch, w[a].vel, w[a].on, w[a].off, b < n_out ? out[b].pitch : -1, b < n_out ? out[b].vel : 0, b < n_out ? out[b].on : 0, b < n_out ? out[b].off : 0, len, steps, loop, sustain); exit(1); }
        b++;
    }
    while (b < n_out && out[b].on >= to - .01) b++;
    if (b != n_out) { printf("line %d: %d notes too many, the first is %d at %.3f\n", line, n_out - b, out[b].pitch, out[b].on); exit(1); }
}
#define EXPECT(...) expect(__LINE__, __VA_ARGS__)

static int find(int step, int pitch) { for (int i = 0; i < n_list; i++) if (list[i].step == step && list[i].pitch == pitch) return i; return -1; }
static void draw(int track, int step, int pitch, int steps, int louder) {  // on the screen, and in our own list
    CHECK(find(step, pitch) < 0); list[n_list++] = (want){step, pitch, steps, louder};
    say(AGAR_ROLL_TAP, track, step, pitch, 0);
    if (steps == 1 && !louder) return;
    say(AGAR_ROLL_START, track, step, pitch, 0); if (steps > 1) say(AGAR_ROLL_LONG, track, 0, 0, steps); say(AGAR_ROLL_END, track, 0, 0, 0);
    if (louder) { say(AGAR_ROLL_START, track, step, pitch, 0); say(AGAR_ROLL_LOUD, track, 0, 0, agar_get(&T(track), AP_VELOCITY, -1) + louder); say(AGAR_ROLL_END, track, 0, 0, 0); }
}
static void empty(int steps) { agar_track_reset(&T(0), 0); T(0).v[AP_STEPS] = (int16_t)steps; T(0).v[AP_SCALE] = 1; T(0).v[AP_ROOT] = 0; n_list = 0; }  // C major
static int white(int i) { static const int W[7] = {0, 2, 4, 5, 7, 9, 11}; return 36 + i / 7 * 12 + W[i % 7]; }
static void doodle(int notes) {  // anything, anywhere. No note runs into the next start of its own pitch in the data; the engine has to deal with that
    int n = T(0).v[AP_STEPS]; n_list = 0;
    for (int i = 0; i < notes; i++) {
        int step = rand() % n, pitch = white(rand() % 21), steps = rand() % 3 ? 1 : 1 + rand() % n, there = 0;
        for (int k = 0; k < n_list; k++) there += (list[k].step == step) + 9 * (list[k].pitch == pitch && ((step - list[k].step + n) % n < list[k].steps));
        if (there > 7) continue;  // the chord is full, or a longer note is there already
        draw(0, step, pitch, steps, rand() % 4 ? 0 : rand() % 60 - 30);
    }
}
static void start(void) { host = false; run(8); n_got = 0; now_ = 0; beat = 0; host = true; }  // from the beginning, after the sounds of drawing
static void quiet(void) { host = false; run(1); CHECK(!hanging()); }

// Drawn is heard: timing, pitch, length and loudness, for every division, odd lengths, rotations and loops.
static void heard(void) {
    srand(5);
    for (int round = 0; round < 260; round++) {
        reset(); int steps = 1 + rand() % (round % 3 ? 16 : 64); empty(steps); T(0).v[AP_DIVISION] = (int16_t)(round % 12); T(0).v[AP_ROTATE] = (int16_t)(rand() % 2 ? rand() % 64 : 0);
        double len = AGAR_DIVISIONS[round % 12], loop = INFINITY, sustain = 1; if (rand() % 3 == 0) { int l = rand() % 16; T(0).v[AP_LENGTH] = (int16_t)l; loop = AGAR_LENGTHS[l]; } if (rand() % 3 == 0) { static const int S[4] = {25, 50, 150, 300}; int q = S[rand() % 4]; T(0).v[AP_SUSTAIN] = (int16_t)q; sustain = q / 100.; }
        doodle(1 + rand() % 24); run(4); start(); double span = fmin(fmax(steps * len * 2.5, 20), 260); run(span); EXPECT(len, steps, loop, sustain, 0, span); quiet();
    }
    // chords with different lengths, held over the end of the track
    reset(); empty(16); draw(0, 0, 48, 16, 0); draw(0, 0, 60, 4, 0); draw(0, 0, 64, 2, 0); draw(0, 14, 67, 6, 0); draw(0, 15, 72, 1, 0); run(4); start(); run(40); EXPECT(1, 16, INFINITY, 1, 0, 40); quiet();
    // 5 steps against 7 against 16
    for (int n = 5; n <= 16; n += n == 5 ? 2 : 9) { reset(); empty(n); draw(0, n - 1, 60, 3, 0); draw(0, 1, 64, n, 0); run(4); start(); run(100); EXPECT(1, n, INFINITY, 1, 0, 100); quiet(); }
    // starting and jumping in the middle
    reset(); empty(16); draw(0, 2, 60, 5, 0); draw(0, 9, 64, 1, 0); run(4); start(); beat = 1.75; run(20); collect(); CHECK(n_out == 3 && out[0].pitch == 64 && NEAR(out[0].on, 2) && NEAR(out[1].on, 11)); beat = 16.5; run(8); collect(); CHECK(!hanging() || out[n_out - 1].off < 0); quiet();
}

// Rotate takes notes, lengths and everything else a step has along, to every position.
static void rotated(void) {
    for (int n = 5; n <= 16; n += 11) for (int r = 0; r < n; r++) {
        reset(); empty(n); draw(0, 0, 60, 3, 0); draw(0, 0, 67, 2, 5); draw(0, 3, 64, 1, 0); draw(0, n - 1, 72, 4, -20); agar_set(&T(0), AP_REPEATS, 3, 1); agar_set(&T(0), AP_VOICING, 3, 1);
        T(0).v[AP_ROTATE] = (int16_t)r; CHECK(agar_hit(&T(0), r) && agar_hit(&T(0), (3 + r) % n) && agar_get(&T(0), AP_REPEATS, (3 + r) % n) == 1 && agar_get(&T(0), AP_REPEATS, r) == 0); agar_set(&T(0), AP_REPEATS, (3 + r) % n, 0); agar_set(&T(0), AP_VOICING, (3 + r) % n, 0);
        for (int i = 0; i < n_list; i++) list[i].step = (list[i].step + r) % n;
        run(4); start(); run(3 * n); EXPECT(1, n, INFINITY, 1, 0, 3 * n); quiet();
        // drawn while it is turned: right where you tap
        say(AGAR_ROLL_TAP, 0, 1, 48, 0); CHECK(agar_hit(&T(0), 1)); T(0).v[AP_ROTATE] = 0; CHECK(agar_hit(&T(0), (1 - r + n) % n)); int p[8]; CHECK(agar_pool(&T(0), (1 - r + n) % n, p) >= 1);
    }
    // the steps' own settings on a track that Pulses plays
    reset(); agar_track_reset(&T(0), 0); T(0).v[AP_PULSES] = 4; agar_set(&T(0), AP_VELOCITY, 4, 20); T(0).v[AP_ROTATE] = 3; start(); run(16); collect(); CHECK(n_out == 4); for (int i = 0; i < 4; i++) CHECK(NEAR(out[i].on, 3 + 4 * i) && out[i].vel == (i == 1 ? 20 : 95));
}

// ---------------------------------------------------------------- the grid

static agar_cell seen[128];
static void look(void) { static agar_song s; c->dirty = true; block(64); agar_read(c, &s); agar_view(c, &s, seen); }
static int hue(int k) { return seen[k].color ? seen[k].color / 8 : -1; }
static int row_of(int pitch) { look(); char name[8]; agar_lesson l; agar_teach(&c->song, &l); agar_spelled(&l, pitch, name); for (int r = 0; r < 6; r++) if (!strcmp(seen[r * 16].label, name)) return r * 16; return -1; }
static bool has(int track, int step, int pitch, int steps) {
    agar_track *t = &T(track); int p[8], n = agar_own(t, step) && agar_hit(t, step) ? agar_pool(t, step, p) : 0;
    for (int i = 0; i < n; i++) if (p[i] == pitch) return t->lock_notes[agar_slot(t, step)][i].steps == steps && t->hand[agar_slot(t, step)] == 1;
    return false;
}
static int hits(int track) { int n = 0; for (int i = 0; i < T(track).v[AP_STEPS]; i++) n += agar_hit(&T(track), i); return n; }
static int undos(void) { return c->song.undos; }

static void gestures(void) {
    // open where the notes are, close again; other pages keep their keys
    reset(); empty(16); T(0).notes[0] = 67; tap(BIB); CHECK(c->song.view == AV_ROLL); int g = row_of(67); CHECK(g >= 0 && agar_view_rows(&c->song) == 6); look(); CHECK(!strcmp(seen[BIB].label, "Biblion") && seen[BIB].color % 8 == 7 && !strcmp(seen[UP].label, "Up") && !strcmp(seen[TRK].label, "1") && !strcmp(seen[TRK + 8].label, "Mute 1"));
    tap(BIB); CHECK(c->song.view == AV_ROLL); tap(CTL + 10); CHECK(c->song.view == AV_STEPS); look(); CHECK(!seen[UP].color && !strcmp(seen[FREEZE].label, "Sound") && !strcmp(seen[DOWN].label, "Fill")); tap(CTL + 12); CHECK(c->song.view == AV_KEYS); tap(BIB); CHECK(c->song.view == AV_ROLL);
    // tap: heard while stopped, a hit by hand, one Undo. Tap again: gone
    run(8); n_got = 0; int u = undos(); tap(g + 4); CHECK(has(0, 4, 67, 1) && undos() == u + 1); run(8); collect(); CHECK(n_out == 1 && out[0].pitch == 67 && !hanging()); look(); CHECK(hue(g + 4) == 2 && hue(g + 5) != 2);
    tap(g + 4); CHECK(!hits(0) && undos() == u + 2); tap(UNDO); CHECK(has(0, 4, 67, 1)); tap(UNDO); CHECK(!hits(0) && undos() == u);
    host = true; run(3); n_got = 0; tap(g + 1); CHECK(!n_got && has(0, 1, 67, 1)); host = false; run(1); tap(g + 1);  // not twice while it plays
    // hold and tap further right: the length, start and tail in different colors. All of it is one Undo
    reset(); empty(16); T(0).notes[0] = 67; tap(BIB); g = row_of(67); key(g + 2, 1); tap(g + 6); CHECK(has(0, 2, 67, 5)); tap(g + 9); CHECK(has(0, 2, 67, 8)); key(g + 2, 0); CHECK(has(0, 2, 67, 8) && undos() == 1); look(); CHECK(hue(g + 2) == 2); for (int i = 3; i < 10; i++) CHECK(hue(g + i) == 14); CHECK(hue(g + 10) != 14); tap(UNDO); CHECK(!hits(0));
    // the end it has already: one less, down to a single step. A key to the left: over the end of the track
    key(g + 2, 1); tap(g + 3); CHECK(has(0, 2, 67, 2)); tap(g + 3); CHECK(has(0, 2, 67, 1)); tap(g + 1); CHECK(has(0, 2, 67, 16)); key(g + 2, 0); look(); CHECK(hue(g + 1) == 14 && hue(g + 15) == 14);
    // the end of a long note is part of it: tap it and all of it goes
    tap(g + 9); CHECK(!hits(0));
    // a chord with three fingers, and one end for all of it
    int top = row_of(c->song.roll_low) - 80, a = top + 80, b = top + 48; key(a, 1); key(b, 1); key(g + 0, 1); if (g != b && g != a) CHECK(hits(0) == 1 && T(0).lock_note_count[0] == 3); tap(a + 3); for (int i = 0; i < T(0).lock_note_count[0]; i++) CHECK(T(0).lock_notes[0][i].steps == 4); key(a, 0); key(b, 0); key(g, 0); CHECK(undos() >= 1); tap(a); tap(b); tap(g); CHECK(!hits(0));
    // a quick tap takes away, holding opens the note menu. A change while it is held: letting go closes it
    tap(g + 5); u = undos(); hold(g + 5); CHECK(c->song.view == AV_NOTE && !strncmp(c->song.title, "G4 on step 6", 12) && undos() == u); tap(PAR + 8); tap(64 + 3); CHECK(T(0).lock_notes[5][0].louder == 31 - 95); tap(64 + 15); key(g + 5, 0); CHECK(c->song.view == AV_ROLL && has(0, 5, 67, 1) && undos() == u + 1); run(4); start(); run(16); collect(); CHECK(n_out == 1 && out[0].vel == 127); quiet(); tap(UNDO); CHECK(T(0).lock_notes[5][0].louder == 0); hold(g + 5); key(g + 5, 0); CHECK(c->song.view == AV_NOTE && has(0, 5, 67, 1)); tap(BIB); CHECK(c->song.view == AV_ROLL);
    // the step's velocity moves all of it, and the difference stays
    hold(g + 5); tap(PAR + 8); tap(64 + 9); key(g + 5, 0); T(0).v[AP_VELOCITY] = 60; run(4); start(); run(16); collect(); CHECK(n_out == 1 && out[0].vel == 60 + 79 - 95); quiet();

    // up and down: a tap is a row, holding goes on, and it stops at both ends
    reset(); empty(16); tap(BIB); int low = c->song.roll_low; tap(UP); CHECK(c->song.roll_low == agar_shift(low, 1, agar_scale(&T(0)))); tap(DOWN); CHECK(c->song.roll_low == low); key(UP, 1); run(8); key(UP, 0); CHECK(c->song.roll_low > low + 4); for (int i = 0; i < 80; i++) tap(UP); look(); for (int r = 0; r < 6; r++) CHECK(seen[r * 16].label[0]); for (int i = 0; i < 90; i++) tap(DOWN); look(); for (int r = 0; r < 6; r++) CHECK(seen[r * 16].label[0]); CHECK(!undos());
    // orange: there are notes that way
    reset(); empty(16); draw(0, 0, 60, 1, 0); draw(0, 1, 60, 1, 0); draw(0, 1, 88, 1, 0); tap(BIB); look(); CHECK(hue(UP) == 2 && hue(DOWN) != 2); for (int i = 0; i < 20; i++) tap(UP); look(); CHECK(hue(DOWN) == 2); tap(TRK + 1); tap(TRK); look(); CHECK(hue(UP) == 2 && hue(DOWN) != 2);
    // longer tracks: Prev and Next, and a note that ends on another page
    reset(); empty(40); draw(0, 35, 84, 1, 0); draw(0, 3, 60, 1, 0); tap(BIB); int r60 = row_of(60); CHECK(r60 >= 0); tap(NEXT); CHECK(c->song.window == 1); tap(NEXT); CHECK(row_of(84) >= 0); look(); CHECK(hue(row_of(84) + 3) == 2 && !seen[8].color); tap(8); CHECK(strstr(c->song.title, "40 steps")); tap(PREV); tap(PREV); CHECK(row_of(60) >= 0); r60 = row_of(60); u = undos(); key(r60 + 3, 1); tap(NEXT); CHECK(row_of(60) == r60); tap(r60 + 4); key(r60 + 3, 0); CHECK(has(0, 3, 60, 18)); tap(UNDO); CHECK(has(0, 3, 60, 1));
    // the scale decides about the rows: chromatic has every half step
    reset(); empty(16); T(0).v[AP_SCALE] = 0; tap(BIB); int from = c->song.roll_low; for (int r = 0; r < 6; r++) { tap(r * 16 + r); CHECK(has(0, r, from + 5 - r, 1)); }
}

// Notes that Pulses makes: shown, taken out, added to, and frozen.
static void made(void) {
    // one at a time: what is shown is what this pass plays
    reset(); tap(BIB); look(); static const int A[7][2] = {{0, 57}, {3, 60}, {5, 64}, {7, 57}, {10, 60}, {12, 64}, {14, 57}}; for (int i = 0; i < 7; i++) CHECK(hue(row_of(A[i][1]) + A[i][0]) == 9);
    start(); run(1); for (int pass = 0; pass < 5; pass++) { agar_rolled r[AGAR_ROLLED]; int n = agar_roll_notes(c, &T(0), 0, r); CHECK(n == 7); n_got = 0; run(14.5); for (int i = 1; i < 7; i++) CHECK(r[i].made && got[2 * i - 2].b[0] == 0x90 && got[2 * i - 2].b[1] == r[i].pitch); run(1.5); } quiet();
    // tapped: it is yours and sounds the same. Tapped again: it goes, the others stay, and Pulses can bring it back
    reset(); tap(BIB); int before_ = undos(); tap(row_of(60) + 3); CHECK(has(0, 3, 60, 1) && T(0).lock_note_count[3] == 1 && hits(0) == 7 && T(0).v[AP_PULSES] == 7 && undos() == before_ + 1 && strstr(c->song.title, "yours")); look(); CHECK(hue(row_of(60) + 3) == 2); tap(row_of(60) + 3); CHECK(!agar_hit(&T(0), 3) && hits(0) == 6 && T(0).v[AP_PULSES] == 6); T(0).v[AP_PULSES] = 6; agar_set(&T(0), AP_PULSES, -1, 7); CHECK(agar_hit(&T(0), 3));
    // another note at the same step: this one alone if Style plays one at a time, with the chord if it plays chords
    tap(row_of(62) + 3); CHECK(has(0, 3, 62, 1) && T(0).lock_note_count[3] == 1 && hits(0) == 7 && T(0).v[AP_PULSES] == 7); agar_set(&T(0), AP_PULSES, -1, 0); CHECK(hits(0) == 1 && agar_hit(&T(0), 3));
    reset(); T(0).v[AP_STYLE] = 0; tap(BIB); tap(row_of(62) + 3); CHECK(T(0).lock_note_count[3] == 4); tap(row_of(60) + 0); CHECK(T(0).lock_note_count[0] == 3); tap(row_of(60) + 0); CHECK(T(0).lock_note_count[0] == 2 && has(0, 0, 57, 1) && has(0, 0, 64, 1)); tap(row_of(57)); tap(row_of(64)); CHECK(!agar_hit(&T(0), 0) && hits(0) == 6);
    // with Voicing: tap the one you see, and that one goes
    reset(); T(0).v[AP_STYLE] = 0; T(0).v[AP_VOICING] = 1; tap(BIB); tap(row_of(69) + 5); int p[8]; CHECK(agar_pool(&T(0), 5, p) == 3 && p[0] == 57); say(AGAR_ROLL_TAP, 0, 5, 57, 0); CHECK(agar_pool(&T(0), 5, p) == 2 && p[0] == 60 && p[1] == 64);
    // a step of a longer track, made long
    reset(); T(0).v[AP_STYLE] = 0; tap(BIB); key(row_of(57) + 0, 1); tap(row_of(57) + 2); key(row_of(57), 0); CHECK(has(0, 0, 57, 3) && has(0, 0, 60, 1));
    // the hint, when Mono plays a drawn chord note by note
    reset(); tap(BIB); tap(row_of(62) + 1); tap(row_of(59) + 1); CHECK(strstr(c->song.detail, "Mono"));
}

static void freezing(void) {
    srand(8); int full = 0, chords = 0;
    for (int round = 0; round < 700; round++) {
        reset(); agar_track_reset(&T(0), 0); agar_track *t = &T(0); int n = 1 + rand() % 24; t->v[AP_STEPS] = (int16_t)n; t->v[AP_PULSES] = (int16_t)(1 + rand() % n); t->v[AP_ROTATE] = (int16_t)(rand() % n); t->v[AP_SCALE] = (int16_t)(rand() % 7); t->note_count = (uint8_t)(1 + rand() % 4); for (int i = 0; i < t->note_count; i++) t->notes[i] = (uint8_t)agar_shift(50, i * 2 + rand() % 2, agar_scale(t));
        t->v[AP_STYLE] = (int16_t)(rand() % 10); t->v[AP_VOICING] = (int16_t)(rand() % 3 ? 0 : rand() % 8 - 4); t->v[AP_RANGE] = (int16_t)(rand() % 3 ? 0 : rand() % 12 - 6); t->v[AP_PHRASE] = (int16_t)(rand() % 8); t->v[AP_PHRASE_LENGTH] = (int16_t)(rand() % 3); t->v[AP_PITCH] = (int16_t)(rand() % 5 - 2); t->v[AP_ORDER] = rand() % 2; t->v[AP_SUSTAIN] = (int16_t)(50 + rand() % 100); t->v[AP_RANDOM] = (int16_t)(t->v[AP_RANGE] ? 0 : rand() % 6); t->v[AP_RANDOM_VELOCITY] = (int16_t)(rand() % 9); t->v[AP_TIMING] = (int16_t)(rand() % 5);
        if (rand() % 3 == 0) { t->v[AP_REPEATS] = (int16_t)(1 + rand() % 3); t->v[AP_RAMP] = -2; t->v[AP_TAIL] = rand() % 2; } if (rand() % 2) agar_set(t, AP_STYLE, rand() % n, rand() % 10); if (rand() % 2) agar_set(t, AP_VOICING, rand() % n, 2); if (rand() % 3 == 0) { t->hand[rand() % n] = 1; }
        double pass = n; int passes = rand() % 3; agar_track before = *t;  // freeze during this pass, and compare it with the one before freezing
        start(); run(passes * pass + .5); uint64_t mark = (uint64_t)(passes * pass * SIXTEENTH); run(pass - .75); collect(); static note was[20000]; int m = 0; for (int i = 0; i < n_out; i++) if (out[i].on * SIXTEENTH >= mark - 2.) was[m++] = out[i]; qsort(was, (size_t)m, sizeof *was, by_time);
        reset(); T(0) = before; start(); run(passes * pass + .02); say(AGAR_ROLL_FREEZE, 0, 0, 0, 0); CHECK(!T(0).v[AP_PULSES]); bool walks = T(0).v[AP_STYLE] || T(0).v[AP_VOICING] || T(0).v[AP_RANGE]; walks ? chords++ : full++;
        for (int j = 0; j < n; j++) if (agar_hit(&T(0), j)) CHECK(T(0).hand[agar_slot(&T(0), j)] == 1 && agar_own(&T(0), j)); CHECK(hits(0) > 0);
        run(pass - .3); collect(); qsort(out, (size_t)n_out, sizeof *out, by_time); int k = 0; for (int i = 0; i < n_out && k < m; i++) { if (out[i].on * SIXTEENTH < mark - 2.) continue; if (!(NEAR(out[i].on, was[k].on) && out[i].pitch == was[k].pitch && out[i].vel == was[k].vel)) { printf("freeze round %d note %d: %d at %.3f vel %d was %d at %.3f vel %d\n", round, k, out[i].pitch, out[i].on, out[i].vel, was[k].pitch, was[k].on, was[k].vel); exit(1); } k++; } CHECK(k == m || walks);
        host = false; run(1); CHECK(!hanging());
    }
    CHECK(full > 200 && chords > 50);
    // the key on the grid: one Undo, and nothing to do the second time
    reset(); tap(BIB); tap(FREEZE); CHECK(!T(0).v[AP_PULSES] && hits(0) == 7 && T(0).v[AP_STYLE] == 0 && undos() == 1); look(); CHECK(hue(row_of(60) + 3) == 2 && !seen[FREEZE].color); tap(FREEZE); CHECK(undos() == 1 && strstr(c->song.title, "Nothing to freeze")); tap(UNDO); CHECK(T(0).v[AP_PULSES] == 7 && T(0).v[AP_STYLE] == 5);
}

// ---------------------------------------------------------------- everything else a track can do, on drawn notes

static double off_at(double on, int pitch) { for (int i = 0; i < n_out; i++) if (NEAR(out[i].on, on) && out[i].pitch == pitch) return out[i].off; return -2; }
static void melody(void) { reset(); empty(16); draw(0, 0, 60, 4, 0); draw(0, 0, 64, 2, 0); draw(0, 0, 67, 1, 0); draw(0, 8, 65, 1, 0); draw(0, 12, 72, 8, 0); run(4); }
static void play(double sixteenths) { start(); run(sixteenths); collect(); }

static void meanings(void) {
#define DO(param, value) melody(); T(0).v[param] = (int16_t)(value); play(15.9)
    // Voicing: the lowest note of the chord goes up an octave, and keeps its length. A single note goes up too
    DO(AP_VOICING, 1); CHECK(n_out == 5 && NEAR(off_at(0, 72), 4) && NEAR(off_at(0, 64), 2) && NEAR(off_at(8, 77), 9)); quiet();
    // Style: one at a time through the chord; a single note stays itself. Climbing through the voicings as well
    DO(AP_STYLE, 6); CHECK(n_out == 3 && out[0].pitch == 60 && out[1].pitch == 65 && NEAR(out[0].off, 4)); quiet();
    melody(); T(0).v[AP_STYLE] = 6; T(0).v[AP_REPEATS] = 2; T(0).v[AP_TIME] = 4; play(8); CHECK(n_out == 3 && out[0].pitch == 60 && out[1].pitch == 64 && out[2].pitch == 67); quiet();  // an arpeggio through the drawn chord
    // Range and Phrase move what is drawn along the scale
    melody(); T(0).v[AP_RANGE] = 2; T(0).v[AP_PHRASE] = 7; T(0).v[AP_PHRASE_LENGTH] = 2; play(15.9); CHECK(NEAR(off_at(0, 64), 4) && NEAR(off_at(0, 67), 2) && NEAR(off_at(8, 62), 9)); quiet();
    // Repeats play the note again, with Ramp and Pace. Those of a long note end where it ends
    melody(); T(0).v[AP_REPEATS] = 2; T(0).v[AP_TIME] = 4; T(0).v[AP_RAMP] = -4; play(8); collect(); CHECK(n_out == 9); { int c60 = 0; for (int i = 0; i < n_out; i++) { if (out[i].pitch == 60) { CHECK(NEAR(out[i].on, c60) && out[i].vel == 95 - 20 * c60); if (++c60 == 3) CHECK(NEAR(out[i].off, 4)); } if (out[i].pitch == 67 && out[i].on > 1.5) CHECK(NEAR(out[i].off, 3)); } CHECK(c60 == 3); } quiet();
    melody(); T(0).v[AP_REPEATS] = 3; T(0).v[AP_TIME] = 4; T(0).v[AP_PACE] = 8; play(8); { double at[9]; int k = 0; for (int i = 0; i < n_out; i++) if (out[i].pitch == 60) at[k++] = out[i].on; CHECK(k == 4 && at[3] - at[2] > at[2] - at[1] && at[2] - at[1] > at[1] - at[0]); } quiet();
    // a note's own velocity
    melody(); say(AGAR_ROLL_START, 0, 0, 64, 0); say(AGAR_ROLL_LOUD, 0, 0, 0, 80); say(AGAR_ROLL_END, 0, 0, 0, 0); play(15.9); for (int i = 0; i < n_out; i++) CHECK(out[i].vel == (out[i].pitch == 64 ? 80 : 95)); quiet();
    // Timing and Delay move the start; the length stays
    melody(); say(AGAR_ROLL_TAP, 0, 5, 62, 0); say(AGAR_ROLL_START, 0, 5, 62, 0); say(AGAR_ROLL_LONG, 0, 0, 0, 3); say(AGAR_ROLL_END, 0, 0, 0, 0); T(0).v[AP_TIMING] = 8; T(0).v[AP_DELAY] = 12; play(15.9); CHECK(NEAR(off_at(.5, 60), 4.5) && NEAR(off_at(5 + 1 / 3. + .5, 62), 8 + 1 / 3. + .5)); quiet();
    // Probability leaves out the whole step, chord and all
    melody(); T(0).v[AP_PROBABILITY] = 4; play(3000); { int all = 0, one = 0; for (int i = 0; i < n_out; i++) { all += out[i].pitch == 60; one += out[i].pitch == 64; } CHECK(all == one && all > 40 && all < 150); } quiet(); DO(AP_PROBABILITY, 8); CHECK(!n_out); quiet();
    // Sustain: a part of the drawn length. A step's own Sustain too
    melody(); T(0).v[AP_SUSTAIN] = 50; agar_set(&T(0), AP_SUSTAIN, 12, 100); play(24); CHECK(NEAR(off_at(0, 60), 2) && NEAR(off_at(0, 64), 1) && NEAR(off_at(12, 72), 20)); quiet();
    // Transpose moves everything drawn, on the roll as well, and it can be changed there
    DO(AP_PITCH, 2); CHECK(NEAR(off_at(0, 64), 4) && NEAR(off_at(0, 71), 1) && NEAR(off_at(8, 69), 9)); quiet(); say(AGAR_ROLL_TAP, 0, 3, 74, 0); say(AGAR_ROLL_TAP, 0, 0, 71, 0); play(15.9); CHECK(NEAR(off_at(3, 74), 4) && off_at(0, 71) < -1 && NEAR(off_at(0, 64), 4)); quiet();
    // Division: the drawing in another tempo. Length: it starts over
    DO(AP_DIVISION, 3); CHECK(n_out == 3 && NEAR(off_at(0, 60), 8)); quiet(); melody(); T(0).v[AP_LENGTH] = 9; play(15.9); CHECK(n_out == 6 && NEAR(off_at(8, 60), 12)); quiet();
    // Steps cuts off the end, and gives it back
    melody(); T(0).v[AP_STEPS] = 12; play(24); CHECK(n_out == 8); quiet(); T(0).v[AP_STEPS] = 16; play(15.9); CHECK(n_out == 5); quiet();
    // Pulses play along between them, with the track's own notes; a change of Pulses leaves the drawing alone
    melody(); agar_set(&T(0), AP_PULSES, -1, 4); play(15.9); CHECK(n_out == 6 && off_at(4, 57) > 0); quiet(); agar_set(&T(0), AP_PULSES, -1, 0); play(15.9); CHECK(n_out == 5); quiet();
    // a scale that lacks a drawn note bends it, and brings it back
    DO(AP_SCALE, 3); { uint16_t s = agar_scale(&T(0)); for (int i = 0; i < n_out; i++) CHECK(s >> out[i].pitch % 12 & 1); } quiet(); T(0).v[AP_SCALE] = 1; play(15.9); CHECK(NEAR(off_at(0, 64), 2)); quiet();
    // two channels
    melody(); T(0).more_channels = 1 << 6; start(); run(15.9); int two = 0; for (int i = 0; i < n_got; i++) two += got[i].b[0] == 0x96; CHECK(two == 5); quiet();

    // Harmony: one of the different notes at a time, everywhere it is drawn; down again the same way back
    melody(); say(AGAR_ROLL_TAP, 0, 4, 60, 0); agar_pattern *was = malloc(sizeof *was); memcpy(was, &c->song.p, sizeof *was); open_par(12); key(PAR + 12, 0); tap(15); CHECK(has(0, 0, 62, 4) && has(0, 4, 62, 1) && has(0, 0, 64, 2) && !strcmp(c->song.title, "Harmony up: C4 is now D4")); tap(15); CHECK(has(0, 0, 64, 2) && has(0, 0, 69, 1) && has(0, 8, 65, 1));  // no room beside E4, so G4 moves
    T(0) = was->t[0]; say(AGAR_ROLL_TAP, 0, 8, 65, 0); was->t[0] = T(0); for (int i = 0; i < 9; i++) tap(15); CHECK(memcmp(was->t[0].lock_notes, T(0).lock_notes, sizeof T(0).lock_notes)); for (int i = 0; i < 9; i++) tap(32 + 15); CHECK(!memcmp(was->t[0].lock_notes, T(0).lock_notes, sizeof T(0).lock_notes) && T(0).notes[0] == was->t[0].notes[0]); free(was);
    // the track's own notes don't change a drawing, and it says so
    { agar_track before = T(0); tap(48 + 1); CHECK(strstr(c->song.detail, "all drawn") && !memcmp(before.lock_notes, T(0).lock_notes, sizeof before.lock_notes)); tap(14); CHECK(!strstr(c->song.detail, "all drawn")); tap(16 + 14); T(0).v[AP_PULSES] = 3; tap(48 + 1); CHECK(!strstr(c->song.detail, "all drawn")); T(0) = before; }
    // by octaves
    tap(CTRL); tap(7); CHECK(has(0, 0, 72, 4) && has(0, 12, 84, 8)); tap(23); tap(CTRL); CHECK(has(0, 0, 60, 4)); tap(PAR + 12);

    // one step alone: its chord changes on the Pitch page and keeps its length
    melody(); key(112 + 6, 1); tap(0); key(112 + 6, 0); CHECK(c->song.step == 0); open_par(12); key(PAR + 12, 0); tap(9 + 1); { int p[8]; CHECK(agar_pool(&T(0), 0, p) == 3 && T(0).lock_notes[0][0].steps == 4 && T(0).lock_notes[0][2].steps == 1); } tap(PAR + 12); tap(0);

    // Temp, mutes, Clear, Copy
    melody(); agar_track mine = T(0); tap(BIB); tap(CTL + 3); int r = row_of(60); tap(r + 5); key(r, 1); tap(r + 9); key(r, 0); CHECK(memcmp(&mine, &T(0), sizeof mine)); tap(CTL + 3); CHECK(!memcmp(&mine, &T(0), sizeof mine)); key(CTL + 3, 1); tap(r + 6); CHECK(agar_hit(&T(0), 6)); key(CTL + 3, 0); CHECK(!memcmp(&mine, &T(0), sizeof mine));
    tap(CLEAR); tap(r + 0); CHECK(!agar_hit(&T(0), 0) && agar_hit(&T(0), 8) && c->song.latch == LATCH_NONE); tap(UNDO); CHECK(!memcmp(&mine, &T(0), sizeof mine)); T(0).v[AP_PULSES] = 2; tap(CLEAR); tap(BIB); CHECK(hits(0) == 2 && agar_hit(&T(0), 0) && !agar_own(&T(0), 0) && c->song.view == AV_ROLL); tap(UNDO); CHECK(has(0, 0, 60, 4));
    tap(CTRL); tap(CLEAR); tap(0); tap(3); CHECK(has(0, 3, 60, 4) && has(0, 3, 64, 2)); tap(CLEAR); tap(CTRL); tap(CLEAR); tap(TRK); tap(TRK + 1); CHECK(has(1, 0, 60, 4) && has(1, 12, 72, 8) && has(1, 3, 60, 4)); tap(CTRL); CHECK(c->song.latch == LATCH_NONE);
    tap(TRK + 8); CHECK(T(0).mute); play(15.9); CHECK(n_out == 5 + 3); for (int i = 0; i < n_got; i++) CHECK((got[i].b[0] & 15) == 1); quiet(); tap(TRK + 8); CHECK(!T(0).mute);
}

// A long note that sounds while something changes doesn't outlive its drawing.
static void endings(void) {
#define DRONE() reset(); empty(64); T(0).v[AP_DIVISION] = 2; draw(0, 0, 48, 64, 0); draw(0, 8, 60, 1, 0); run(4); start(); run(9); collect(); CHECK(n_out == 1 && out[0].off < 0)
#define OVER() run(.5); collect(); CHECK(n_out == 1 && out[0].off > 0)
    DRONE(); say(AGAR_ROLL_TAP, 0, 20, 48, 0); OVER(); quiet();                                            // taken away, by its end
    DRONE(); tap(UNDO); tap(UNDO); tap(UNDO); OVER(); quiet();
    DRONE(); tap(TRK + 8); OVER(); quiet();                                                              // muted
    DRONE(); say(AGAR_ROLL_START, 0, 0, 48, 0); say(AGAR_ROLL_LONG, 0, 0, 0, 2); OVER(); say(AGAR_ROLL_LONG, 0, 0, 0, 60); say(AGAR_ROLL_END, 0, 0, 0, 0); quiet();
    DRONE(); say(AGAR_ROLL_START, 0, 0, 48, 0); say(AGAR_ROLL_MOVE, 0, 0, 50, 0); OVER(); say(AGAR_ROLL_END, 0, 0, 0, 0); quiet();
    DRONE(); T(0).v[AP_DIVISION] = 6; run(8); collect(); CHECK(fabs(out[0].off - 16) < .02); quiet();         // 64 beats are 16 sixteenths now
    DRONE(); beat = 40; OVER(); quiet();                                                                 // the host goes somewhere else
    DRONE(); tap(CLEAR); tap(TRK); OVER(); quiet();
    DRONE(); tap(CTL + 3); say(AGAR_ROLL_TAP, 0, 0, 48, 0); OVER(); tap(CTL + 3); quiet();
    DRONE(); static char text[1 << 18]; int n = agar_store(c, text, sizeof text); CHECK(agar_restore(c, text, n)); OVER(); quiet();
    DRONE(); T(0).v[AP_ROTATE] = 5; run(4); collect(); CHECK(out[0].off < 0); quiet();                      // turned: it goes on
    DRONE(); T(0).v[AP_SUSTAIN] = 5; run(4); collect(); CHECK(fabs(out[0].off - 12.8) < .02); quiet();
}

// ---------------------------------------------------------------- the messages from the screen

static void messages(void) {
    // a drag is one Undo, and leaves what it passes over alone
    reset(); empty(16); draw(0, 2, 60, 3, 0); draw(0, 4, 62, 2, 0); agar_set(&T(0), AP_REPEATS, 2, 2); agar_track was = T(0); int u = undos();
    say(AGAR_ROLL_START, 0, 3, 60, 0); say(AGAR_ROLL_MOVE, 0, 3, 62, 0); say(AGAR_ROLL_MOVE, 0, 4, 62, 0); say(AGAR_ROLL_MOVE, 0, 5, 64, 0); CHECK(has(0, 5, 64, 3) && !agar_hit(&T(0), 2) && has(0, 4, 62, 2) && agar_get(&T(0), AP_REPEATS, 5) == 2 && agar_get(&T(0), AP_REPEATS, 2) == 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(undos() == u + 1); tap(UNDO); CHECK(!memcmp(&was, &T(0), sizeof was));
    // back where it started, or given up: nothing happened
    say(AGAR_ROLL_START, 0, 2, 60, 0); say(AGAR_ROLL_MOVE, 0, 9, 72, 0); say(AGAR_ROLL_MOVE, 0, 2, 60, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(undos() == u && !memcmp(&was, &T(0), sizeof was)); say(AGAR_ROLL_START, 0, 2, 60, 0); say(AGAR_ROLL_MOVE, 0, 9, 72, 0); say(AGAR_ROLL_CANCEL, 0, 0, 0, 0); CHECK(undos() == u && !memcmp(&was, &T(0), sizeof was));
    // onto another step's notes: it joins them. Out of a chord: the others stay
    say(AGAR_ROLL_START, 0, 2, 60, 0); say(AGAR_ROLL_MOVE, 0, 4, 60, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(has(0, 4, 60, 3) && has(0, 4, 62, 2) && hits(0) == 1); say(AGAR_ROLL_START, 0, 4, 62, 0); say(AGAR_ROLL_MOVE, 0, 7, 65, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(has(0, 4, 60, 3) && has(0, 7, 65, 2) && hits(0) == 2);
    // a note on top of another in the same chord takes its place
    draw(0, 7, 69, 1, 0); say(AGAR_ROLL_START, 0, 7, 69, 0); say(AGAR_ROLL_MOVE, 0, 7, 65, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(T(0).lock_note_count[7] == 1 && has(0, 7, 65, 1));
    // one that Pulses made: moved, it is drawn, and the others stay with Pulses
    reset(); say(AGAR_ROLL_START, 0, 3, 60, 0); CHECK(strstr(c->song.detail, "Pulses")); say(AGAR_ROLL_MOVE, 0, 4, 62, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(has(0, 4, 62, 1) && !agar_hit(&T(0), 3) && hits(0) == 7 && T(0).v[AP_PULSES] == 6); tap(UNDO); CHECK(T(0).v[AP_PULSES] == 7 && agar_hit(&T(0), 3));
    // changes from the grid end the drag; mutes survive it
    reset(); empty(16); draw(0, 2, 60, 1, 0); say(AGAR_ROLL_START, 0, 2, 60, 0); say(AGAR_ROLL_MOVE, 0, 5, 60, 0); tap(TRK + 8); CHECK(T(0).mute && has(0, 5, 60, 1)); say(AGAR_ROLL_MOVE, 0, 9, 60, 0); CHECK(has(0, 5, 60, 1)); say(AGAR_ROLL_END, 0, 0, 0, 0); tap(UNDO); CHECK(!T(0).mute && has(0, 5, 60, 1)); tap(UNDO); CHECK(has(0, 2, 60, 1));
    // limits: eight notes, the ends of the keyboard, steps there aren't, nothing where nothing is
    reset(); empty(8); for (int i = 0; i < 8; i++) say(AGAR_ROLL_TAP, 0, 1, white(i), 0); CHECK(T(0).lock_note_count[1] == 8); say(AGAR_ROLL_TAP, 0, 1, white(9), 0); CHECK(T(0).lock_note_count[1] == 8 && strstr(c->song.title, "limit")); say(AGAR_ROLL_TAP, 0, 9, 60, 0); CHECK(hits(0) == 1); say(AGAR_ROLL_START, 0, 5, 60, 0); say(AGAR_ROLL_MOVE, 0, 6, 60, 0); say(AGAR_ROLL_END, 0, 0, 0, 0); CHECK(hits(0) == 1);
    T(0).v[AP_PITCH] = 8; say(AGAR_ROLL_TAP, 0, 3, 2, 0); CHECK(!agar_hit(&T(0), 3)); T(0).v[AP_PITCH] = -7; say(AGAR_ROLL_TAP, 0, 3, 127, 0); CHECK(!agar_hit(&T(0), 3)); CHECK(!agar_roll(&c->from_screen, AGAR_ROLL_TAP, 7, 0, 0, 0) && !agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 64, 0, 0) && !agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 0, 128, 0));
    // to listen: also while it plays
    reset(); run(4); n_got = 0; say(AGAR_ROLL_HEAR, 0, 0, 62, 0); run(8); collect(); CHECK(n_out == 1 && out[0].pitch == 62 && !hanging() && !undos());
}

// ---------------------------------------------------------------- the screen, from the finger to the note

static agar_biblion big; static double wide, high, seconds_;
static agar_mark shapes[AGAR_SHAPES]; static int n_shapes;
static void frame(void) { static agar_song s; c->dirty = true; block(64); block(64); seconds_ += 1 / 30.; agar_read(c, &s); agar_biblion_wait(&big, c, seconds_); agar_biblion_show(&big, c, &s, wide, high, seconds_); n_shapes = agar_biblion_shapes(&big, c, shapes); CHECK(n_shapes > 0 && n_shapes <= AGAR_SHAPES); }
static void finger(int phase, int i, double x, double y) { agar_biblion_finger(&big, c, phase, i, x, y, seconds_); frame(); }
static void touch(double x, double y) { finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_UP, 0, x, y); frame(); }
static void pull(double x, double y, double dx, double dy, int wait) { finger(AGAR_FINGER_DOWN, 0, x, y); for (int i = 0; i < wait; i++) frame(); for (int i = 1; i <= 10; i++) finger(AGAR_FINGER_MOVE, 0, x + dx * i / 10, y + dy * i / 10); finger(AGAR_FINGER_UP, 0, x + dx, y + dy); frame(); }
static void carry(double x, double y, double dx, double dy) { finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x, y - 12); for (int i = 1; i <= 10; i++) finger(AGAR_FINGER_MOVE, 0, x + dx * i / 10, y + dy * i / 10); finger(AGAR_FINGER_UP, 0, x + dx, y + dy); frame(); }  // up a little first, then anywhere
static void push(const char *name) { for (int i = 0; i < n_shapes; i++) if (!strcmp(shapes[i].text, name) && shapes[i].y < 10) { CHECK(shapes[i].x >= 0 && shapes[i].x + shapes[i].w <= wide + .5); touch(shapes[i].x + shapes[i].w / 2, shapes[i].y + shapes[i].h / 2); return; } printf("no button %s\n", name); exit(1); }
static void open_big(double w, double h) { reset(); empty(16); wide = w; high = h; agar_biblion_init(&big); frame(); frame(); }
#define AT(step, pitch) double x, y; CHECK(agar_biblion_place(&big, step, pitch, &x, &y))

static void screen(void) {
    static const double SIZES[5][2] = {{872, 470}, {572, 300}, {420, 540}, {1100, 760}, {380, 260}};
    for (int z = 0; z < 5; z++) {
        // every cell that can be seen: a tap draws that note and no other, another tap takes it away
        double w = SIZES[z][0], h = SIZES[z][1]; open_big(w, h); int cells = 0, rows = 0;
        for (int i = 0; i < 21; i++) for (int step = 0; step < 16; step += step == 0 ? 1 : 7) { double x, y; if (!agar_biblion_place(&big, step, white(i), &x, &y) || y > h - 12) continue; cells++; rows += !step; touch(x, y); CHECK(has(0, step, white(i), 1) && hits(0) == 1); touch(x, y); CHECK(!hits(0)); }
        CHECK(cells >= 12 && rows >= (h > 400 ? 14 : 6)); CHECK(z != 0 || rows >= 14);  // two octaves in the usual window
        for (int i = 0; i < n_shapes; i++) CHECK(!shapes[i].text[0] || shapes[i].size >= 13);
        // sizes: the whole width for 16 steps, or as many as a finger can tell apart
        CHECK(big.step >= 26 && big.row >= 24);
        // drag the end of a note, both ways; a short one to the right. One Undo each
        open_big(w, h); int p = 60, q = h < 300 ? 62 : 64; { AT(2, p); touch(x, y); CHECK(has(0, 2, p, 1)); int u = undos(); pull(x, y, 3 * big.step, 0, 0); CHECK(has(0, 2, p, 4) && undos() == u + 1); double end = x + 3.4 * big.step; pull(end, y, -2 * big.step, 0, 0); CHECK(has(0, 2, p, 2) && undos() == u + 2); pull(x + 1.6 * big.step, y, 1 * big.step, 3, 0); CHECK(has(0, 2, p, 3)); tap(UNDO); tap(UNDO); tap(UNDO); frame(); CHECK(has(0, 2, p, 1)); }
        // up and down: another note. Once it moves: anywhere. Held: the note menu
        { AT(2, p); double X, Y; CHECK(agar_biblion_place(&big, 5, q, &X, &Y)); int u = undos(); pull(x, y, 0, Y - y, 0); CHECK(has(0, 2, q, 1) && undos() == u + 1); carry(x, Y, X - x, y - Y); CHECK(has(0, 5, p, 1) && hits(0) == 1 && undos() == u + 2); agar_do(&c->from_screen, AGAR_DO_VIEW, AV_ROLL); frame(); pull(X, y, 0, 0, 14); CHECK(c->song.view == AV_NOTE && c->song.note.step == 5 && c->song.note.pitch == p && has(0, 5, p, 1) && undos() == u + 2); agar_do(&c->from_screen, AGAR_DO_VIEW, AV_STEPS); frame(); pull(X, y, -big.step * 5, 0, 0); CHECK(has(0, 0, p, 1)); }
        // the piano: heard, and not drawn
        { AT(0, q); (void)x; run(8); n_got = 0; touch(20, y); run(8); collect(); CHECK(n_out == 1 && out[0].pitch == q && hits(0) == 1); }
        // scrolling and zooming change nothing in the song
        agar_track was = T(0); int u = undos(); double y0 = big.y; pull(w - 60, h - 20, 0, -120, 0); CHECK(big.y > y0 + 40); for (int i = 0; i < 90; i++) frame(); CHECK(big.speed_x == 0 && big.speed_y == 0); double st = big.step, ro = big.row, mx = w / 2, my = h * .7, under = (big.x + mx - 54) / big.step;
        finger(AGAR_FINGER_DOWN, 0, mx - 60, my - 40); finger(AGAR_FINGER_DOWN, 1, mx + 60, my + 40); for (int i = 1; i <= 6; i++) { finger(AGAR_FINGER_MOVE, 0, mx - 60 - i * 5, my - 40 - i * 4); finger(AGAR_FINGER_MOVE, 1, mx + 60 + i * 5, my + 40 + i * 4); } finger(AGAR_FINGER_UP, 0, mx, my); finger(AGAR_FINGER_UP, 1, mx, my); CHECK(big.step > st * 1.3 && big.row > ro * 1.2 && big.mode == 0); CHECK(fabs((big.x + mx - 54) / big.step - under) < .6); CHECK(!memcmp(&was, &T(0), sizeof was) && undos() == u);
        if (w > 640) { st = big.step; push("-"); CHECK(big.step < st); push("+"); CHECK(fabs(big.step - st) < .01); }
        // a second finger while a note is dragged: zoom, and the note is where it was
        open_big(w, h); { AT(4, p); touch(x, y); was = T(0); u = undos(); finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x + 80, y); CHECK(memcmp(&was, &T(0), sizeof was)); finger(AGAR_FINGER_DOWN, 1, x + 120, y + 60); CHECK(!memcmp(&was, &T(0), sizeof was)); finger(AGAR_FINGER_UP, 0, x, y); finger(AGAR_FINGER_UP, 1, x, y); CHECK(undos() == u && !memcmp(&was, &T(0), sizeof was)); }
        // cancelled by the system
        { open_big(w, h); AT(4, p); touch(x, y); was = T(0); finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x + 90, y); finger(AGAR_FINGER_CANCEL, 0, x + 90, y); CHECK(!memcmp(&was, &T(0), sizeof was)); finger(AGAR_FINGER_DOWN, 0, x, y - 60); finger(AGAR_FINGER_CANCEL, 0, x, y - 60); CHECK(!memcmp(&was, &T(0), sizeof was)); }
        // velocity, note by note, also in a chord. A tap says it, and takes nothing away
        open_big(w, h); { AT(3, p); double X, Y; CHECK(agar_biblion_place(&big, 3, q, &X, &Y)); touch(x, y); touch(X, Y); push("Velocity"); CHECK(big.loud); touch(x, y); CHECK(hits(0) == 1 && T(0).lock_note_count[3] == 2 && strstr(c->song.title, "velocity 95")); u = undos(); pull(X, Y, 0, 50, 0); CHECK(T(0).lock_notes[3][1].louder == -40 && T(0).lock_notes[3][0].louder == 0 && undos() == u + 1); pull(x, y, 0, -400, 0); CHECK(T(0).lock_notes[3][0].louder == 32); push("Velocity"); CHECK(!big.loud); }
        // the buttons, and what they do to the grid's song
        push("3"); CHECK(c->song.cur == 2); push("1"); CHECK(c->song.cur == 0); push("Undo"); CHECK(T(0).lock_notes[3][0].louder == 0); T(0).v[AP_PULSES] = 4; frame(); push("Freeze"); CHECK(!T(0).v[AP_PULSES] && hits(0) == 5); push("Clear"); CHECK(!hits(0)); push("Undo"); push("Undo"); CHECK(T(0).v[AP_PULSES] == 4 && hits(0) == 5);
        // notes that Pulses made: tapped away, dragged into drawn ones
        reset(); agar_biblion_init(&big); frame(); frame(); { AT(3, 60); carry(x, y, big.step, 0); CHECK(has(0, 4, 60, 1) && !agar_hit(&T(0), 3)); CHECK(agar_biblion_place(&big, 0, 57, &x, &y)); touch(x, y); CHECK(has(0, 0, 57, 1)); touch(x, y); CHECK(!agar_hit(&T(0), 0)); }
    }
    // the picture: every note at its place, as long as it is drawn, orange if it is drawn and hollow if Pulses made it
    uint8_t rgb[3]; uint32_t color[2] = {0, 0}; for (int k = 0; k < 2; k++) { agar_color_rgb(AGAR_COLOR(k ? 9 : 2, 7), rgb); for (int i = 0; i < 3; i++) color[k] = color[k] << 8 | (uint32_t)lround((.12 + pow(rgb[i] / 210., .6) * .88) * 255); color[k] = color[k] << 8 | 255; }
    srand(12); for (int round = 0; round < 40; round++) {
        open_big(400 + rand() % 700, 250 + rand() % 500); T(0).v[AP_STEPS] = (int16_t)(1 + rand() % 64); T(0).v[AP_PULSES] = (int16_t)(rand() % 5); doodle(20); if (round % 2) start(), run(3 + rand() % 9); frame(); frame(); int seen_ = 0;
        for (int i = 0; i < big.count; i++) { const agar_rolled *q = &big.notes[i]; double x, y; if (!agar_biblion_place(&big, q->step, q->pitch, &x, &y)) continue; bool there = false; double end = fmin(q->steps, T(0).v[AP_STEPS] - q->step) * big.step; for (int k = 0; k < n_shapes; k++) there |= shapes[k].edge == color[q->made] && fabs(shapes[k].x - (x - big.step / 2 + 1)) < .01 && fabs(shapes[k].w - (end - 2)) < .02 && shapes[k].y < y && shapes[k].y + shapes[k].h > y; CHECK(there); seen_++; }
        CHECK(seen_ || !big.count || big.count < 21); double top, bottom, head = agar_biblion_playhead(&big, c, &top, &bottom); if (round % 2 == 0) CHECK(head < 0); else { double at = atomic_load(&c->place); at -= floor(at / T(0).v[AP_STEPS]) * T(0).v[AP_STEPS]; double want_x = 54 + at * big.step - big.x; CHECK(want_x > wide ? head < 0 : fabs(head - want_x) < .01 && bottom > top); }
        if (round % 2) quiet();
    }
    // a long track: it scrolls sideways, a dragged note takes the roll along, and one drawn over the end of the track shows at both ends
    open_big(572, 300); T(0).v[AP_STEPS] = 64; frame(); { AT(1, 60); touch(x, y); finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x, y - 12); finger(AGAR_FINGER_MOVE, 0, 568, y); for (int i = 0; i < 90; i++) frame(); CHECK(big.x > 300); finger(AGAR_FINGER_UP, 0, 568, y); CHECK(!has(0, 1, 60, 1) && hits(0) == 1); }
    open_big(872, 470); draw(0, 14, 60, 5, 0); frame(); { AT(1, 60); touch(x, y); CHECK(!hits(0)); }  // its end, at the start of the track
    // turned round, or another track: it finds its size and the notes again
    open_big(872, 470); say(AGAR_ROLL_TAP, 0, 2, 96, 0); agar_biblion_init(&big); frame(); { AT(2, 96); (void)x; (void)y; } wide = 420; high = 700; frame(); CHECK(big.step == 26 && big.row >= 24); push("2"); frame(); { AT(0, 57); (void)x; (void)y; }
}

// ---------------------------------------------------------------- songs

static void songs(void) {
    static char text[1 << 18], again[1 << 18]; agar_song *s = calloc(1, sizeof *s), *o = calloc(1, sizeof *o);
    srand(4); for (int i = 0; i < 40; i++) {
        reset(); empty(1 + rand() % 64); T(0).v[AP_ROTATE] = (int16_t)(rand() % 64); doodle(60); int n = agar_store(c, text, sizeof text); CHECK(n > 0 && !strncmp(text, "agar 4\n", 7)); CHECK(agar_load(s, text, n)); int m = agar_save(s, again, sizeof again); CHECK(m == n && !memcmp(text, again, (size_t)n));
        CHECK(agar_restore(c, text, n)); start(); run(20); int steps = T(0).v[AP_STEPS]; EXPECT(1, steps, INFINITY, 1, 0, 20); quiet();
    }
    // versions 2 and 3: what a step had for itself stays where it was heard, whatever Rotate says
    for (int v = 2; v <= 3; v++) for (int r = 0; r < 16; r++) {
        int n = sprintf(text, "agar %d\ncurrent 0\ntrack 0 pulses 4 rotate %d length %d userscale 0 harmonyat 0 notes 1 57\nstep 4 velocity 30 notes 2 60 64\nstep 9 hand 1 sustain 200\nstep 5 timing 4\nend\n", v, r, v == 2 ? 0 : 8);
        CHECK(agar_load(s, text, n)); const agar_track *t = &s->p.t[0]; int p[8]; for (int i = 0; i < 16; i++) { CHECK(agar_get(t, AP_VELOCITY, i) == (i == 4 ? 30 : 95) && agar_get(t, AP_SUSTAIN, i) == (i == 9 ? 200 : 100) && agar_get(t, AP_TIMING, i) == (i == 5 ? 4 : 0) && agar_own(t, i) == (i == 4) && agar_hit(t, i) == ((i - r + 16) % 4 == 0 || (i - r + 16) % 16 == 9)); } CHECK(agar_pool(t, 4, p) == 2 && p[0] == 60 && p[1] == 64 && t->lock_notes[agar_slot(t, 4)][1].steps == 1);
        int m = agar_save(s, again, sizeof again); CHECK(m > 0 && agar_load(o, again, m)); CHECK(!memcmp(o->p.t[0].locked, t->locked, sizeof t->locked) && agar_get(&o->p.t[0], AP_VELOCITY, 4) == 30);
    }
    // damaged lengths and velocities
    const char *odd = "agar 4\ntrack 0 notes 1 60\nstep 3 hand 1 long 9 900 -4 louder 3 500 -500 0 notes 2 60 64 long 1 0 louder 2 500 -500\nstep 5 long 2 3 4\nend\n"; CHECK(agar_load(s, odd, (int)strlen(odd))); CHECK(s->p.t[0].lock_notes[3][0].steps == 1 && s->p.t[0].lock_notes[3][0].louder == 126 && s->p.t[0].lock_notes[3][1].louder == -126 && !agar_own(&s->p.t[0], 5));
    free(s); free(o);
}

// The picture on the grid against the notes, for random drawings on random pages.
static void picture(void) {
    srand(9); for (int round = 0; round < 60; round++) {
        reset(); int n = 1 + rand() % 64; empty(n); T(0).v[AP_ROTATE] = (int16_t)(rand() % n); doodle(rand() % 40); tap(BIB); for (int i = rand() % 4; i > 0; i--) tap(NEXT); for (int i = rand() % 12; i > 0; i--) tap(rand() % 2 ? UP : DOWN); look();
        int from = c->song.window * 16, low = c->song.roll_low; if (from > (n - 1) / 16 * 16) from = (n - 1) / 16 * 16;
        for (int k = 0; k < 96; k++) {
            int step = from + k % 16, pitch = agar_shift(low, 5 - k / 16, agar_scale(&T(0))), want_hue = -2;
            if (step >= n) { CHECK(!seen[k].color); continue; }
            for (int i = 0; i < n_list; i++) if (list[i].pitch == pitch) { int far = (step - list[i].step + n) % n; if (!far) want_hue = 2; else if (far < list[i].steps && want_hue != 2) { want_hue = 14; for (int j = 0; j < n_list; j++) if (j != i && list[j].pitch == pitch && (list[j].step - list[i].step + n) % n <= far && (list[j].step - list[i].step + n) % n && (step - list[j].step + n) % n >= list[j].steps) { want_hue = -2; } } }
            bool cut = false; if (want_hue == -2) for (int i = 0; i < n_list; i++) for (int j = 0; j < n_list; j++) { int a = (list[j].step - list[i].step + n) % n; if (i != j && list[i].pitch == pitch && list[j].pitch == pitch && a && a < list[i].steps) cut = true; }
            if (want_hue == 2) CHECK(hue(k) == 2); else if (want_hue == 14) CHECK(hue(k) == 14); else if (!cut) CHECK(hue(k) == (pitch % 12 == T(0).v[AP_ROOT] ? 3 : 11));
        }
    }
    // told apart by more than brightness: no two meanings share a color. The playhead is white, and notes keep their color under it
    for (int root = 0; root < 12; root++) { reset(); agar_track_reset(&T(0), 0); T(0).v[AP_SCALE] = 1; T(0).v[AP_ROOT] = (int16_t)root; int p = 60 + root; say(AGAR_ROLL_TAP, 0, 4, p, 0); say(AGAR_ROLL_START, 0, 4, p, 0); say(AGAR_ROLL_LONG, 0, 0, 0, 3); say(AGAR_ROLL_END, 0, 0, 0, 0); tap(BIB); int r = row_of(p), bg = hue(r); CHECK(bg == 3 && hue(r + 4) == 2 && hue(r + 5) == 14 && bg != 2 && bg != 14); start(); run(4.5); look(); CHECK(hue(r + 4) == 2); for (int q = 0; q < 6; q++) if (q * 16 != r) CHECK(hue(q * 16 + 4) == 0); quiet(); }
}

// ---------------------------------------------------------------- random everything: nothing hangs, nothing breaks

static void sane(void) {
    for (int i = 0; i < AGAR_TRACKS; i++) for (int j = 0; j < AGAR_STEPS; j++) {
        const agar_track *t = &T(i); bool own = t->locked[j] >> AL_NOTES & 1; CHECK(!own || (t->lock_note_count[j] >= 1 && t->lock_note_count[j] <= 8)); CHECK(t->hand[j] >= -1 && t->hand[j] <= 1);
        for (int k = 0; own && k < t->lock_note_count[j]; k++) { CHECK(t->lock_notes[j][k].pitch < 128 && t->lock_notes[j][k].steps >= 1 && t->lock_notes[j][k].steps <= 64); }
        CHECK(t->v[AP_PULSES] >= 0 && t->v[AP_PULSES] <= 64);
    }
}
static void mashing(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 21); static agar_song s; static char text[1 << 18];
    for (int round = 0; round < 10; round++) {
        reset(); int down[128] = {0}; tap(BIB); wide = 600; high = 400; agar_biblion_init(&big);
        for (int i = 0; i < 9000; i++) {
            for (int j = rand() % 3; j > 0; j--) { int k = rand() % 3 ? rand() % 96 : rand() % 128; if ((k == CTL + 12 || k == CTL + 10 || k == BIB || k == CLEAR) && rand() % 5) continue; down[k] = !down[k]; agar_key(k % 2 ? &c->from_link : &c->from_screen, k, down[k]); }
            if (rand() % 3 == 0) agar_roll(&c->from_screen, rand() % 12, rand() % 3 ? c->song.cur : rand() % 7, rand() % 64, rand() % 2 ? 40 + rand() % 48 : rand() % 128, rand() % 512);
            if (rand() % 2) { int f = rand() % 5 ? 0 : 1; if (rand() % 80 == 0) { wide = 300 + rand() % 800; high = 200 + rand() % 600; } agar_biblion_finger(&big, c, rand() % 4 ? rand() % 3 : 1, f, rand() % (int)wide, rand() % (int)high, seconds_); seconds_ += rand() % 30 / 200.; } if (rand() % 3 == 0) frame();
            if (rand() % 60 == 0) agar_knob(&c->from_screen, rand() % 2, rand() % 3, rand() % 700 - 100);
            if (rand() % 90 == 0) agar_do(&c->from_screen, rand() % 5, rand() % 40 - 8);
            if (rand() % 300 == 0) host = !host;
            if (rand() % 500 == 0) beat = rand() % 640 / 7. - 4;
            if (rand() % 300 == 0) tempo = 20 + rand() % 280;
            if (rand() % 900 == 0) atomic_store(&c->let_go, 1);
            block(32u << rand() % 7);
            if (i % 40 == 0) { sane(); agar_read(c, &s); agar_view(c, &s, seen); for (int k = 0; k < 128; k++) CHECK(seen[k].color < 128 && strlen(seen[k].label) < 12); }
            if (i % 1000 == 0) { int n = agar_store(c, text, sizeof text); CHECK(n > 0); if (rand() % 4 == 0) CHECK(agar_restore(c, text, n)); }
            if (n_got > 500000) { last_frame = 0; block_frames = 1; agar_silence(c, emit, NULL); CHECK(!hanging()); n_got = 0; }
        }
        // everything let go and stopped: silence, by itself
        for (int f = 0; f < 2; f++) agar_biblion_finger(&big, c, AGAR_FINGER_CANCEL, f, 0, 0, seconds_);
        for (int k = 0; k < 128; k++) if (down[k] || atomic_load(&c->down[k])) key(k, 0);
        if (c->song.help) tap(AGAR_HELP_KEY);
        agar_do(&c->from_screen, AGAR_DO_VIEW, AV_STEPS);  // a game in Learn plays on by itself
        host = true; block(64); host = false; for (int i = 0; i < 400; i++) block(256);
        if (atomic_load(&c->running)) tap(CTL); for (int i = 0; i < 400; i++) block(256); CHECK(!hanging() && !c->voice_count);
        CHECK(!c->roll.one || c->roll.open);
    }
}

int main(void) {
    c = calloc(1, sizeof *c);
    heard(); rotated(); gestures(); made(); freezing(); meanings(); endings(); messages(); screen(); songs(); picture(); mashing();
    printf("roll: all checks pass\n");
    agar_free(c); free(c);
    return 0;
}
