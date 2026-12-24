// Patterns and banks, the rounds of a track (Cycles), Random, the count before recording, and curves drawn by hand.
#include "../core/agar.h"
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
static void block(uint32_t frames) { last_frame = 0; block_frames = frames; agar_render(c, frames, SR, tempo, beat, host, emit, NULL); now_ += frames; if (host) beat += frames * tempo / 60 / SR; assert(!c->song.in); }
static void until(double end) { while (now_ < (uint64_t)(end * SIXTEENTH)) { uint64_t left = (uint64_t)(end * SIXTEENTH) - now_; block(left < 256 ? (uint32_t)left : 256); } }
#define T(i) (c->song.p.t[i])
#define S (&c->song)
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_patterns line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112, PLAY = CTL, BANK, PATTERN, TEMP, MUTE, CLEAR, CTRL, LENGTH, TEMPO, UNDO, EUCLID, BIB, PETRI };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); key(k, 0); }
static void open_par(int p) { tap(80 + p); if (c->song.view != AV_PAGE) tap(80 + p); }
static void hold(int k) { key(k, 1); for (int i = 0; i < 80; i++) block(256); key(k, 0); }
static void reset(void) { agar_free(c); agar_init(c); n_got = 0; now_ = 0; beat = 0; host = false; for (int i = 0; i < AGAR_TRACKS; i++) { T(i).v[AP_PULSES] = 0; T(i).v[AP_SCALE] = 0; T(i).v[AP_STYLE] = 0; T(i).v[AP_SUSTAIN] = 50; T(i).note_count = 1; T(i).notes[0] = (uint8_t)(60 + i); } }
static void run(void) { host = false; for (int i = 0; i < 100; i++) block(256); host = true; now_ = 0; beat = 0; n_got = 0; }
static int ons(int ch, int note, double from, double to) { int n = 0; for (int i = 0; i < n_got; i++) n += got[i].b[0] >> 4 == 9 && (ch < 0 || (got[i].b[0] & 15) == ch) && (note < 0 || got[i].b[1] == note) && got[i].at >= from - .001 && got[i].at < to - .001; return n; }
static int hanging(void) {
    static int on[3][16][128]; memset(on, 0, sizeof on); int bad = 0;
    for (int i = 0; i < n_got; i++) { int *q = &on[got[i].cable][got[i].b[0] & 15][got[i].b[1]], k = got[i].b[0] >> 4; if (k == 9) { if ((*q)++) bad++; } else if (k == 8 && --*q < 0) bad++; }
    for (int a = 0; a < 3; a++) for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[a][i][k]);
    return bad;
}

static void changing(void) {
    reset(); T(0).v[AP_PULSES] = 16; T(1).v[AP_PULSES] = 4; T(1).v[AP_CHANNEL] = 9; T(1).v[AP_ROOT] = 2;
    tap(PATTERN); CHECK(S->view == AV_PATTERNS); tap(4); CHECK(S->sheet == 4 && S->next_sheet < 0 && !S->undos);  // stopped: at once
    CHECK(!T(0).v[AP_PULSES] && T(1).v[AP_CHANNEL] == 9 && T(1).v[AP_ROOT] == 2 && S->full[0] == 1);  // empty, on the same synths
    T(0).v[AP_PULSES] = 8; T(0).notes[0] = 72; tap(0); CHECK(S->sheet == 0 && T(0).v[AP_PULSES] == 16 && T(1).v[AP_PULSES] == 4 && S->full[0] == 0x11);
    // while it plays: exactly on the bar, whatever the block size is
    static const double WAIT[] = {0, 4, 16, 32, 64, 128};
    for (int w = 0; w < AGAR_WAIT_COUNT; w++) for (int size = 0; size < 4; size++) {
        reset(); T(0).v[AP_PULSES] = 16; tap(PATTERN); tap(3); T(0).v[AP_PULSES] = 16; T(0).notes[0] = 72; T(0).v[AP_DELAY] = 0; tap(0); tap(48 + w); CHECK(S->wait == w);
        run(); double ask = 5.3 + size * 3.1; until(ask); agar_key(&c->from_link, 3, 1); agar_key(&c->from_link, 3, 0); static const uint32_t SIZE[] = {64, 256, 1024, 4096}; while (now_ < 150 * SIXTEENTH) block(SIZE[size]);
        double at = WAIT[w] ? ceil(ask / WAIT[w]) * WAIT[w] : ceil(ask); CHECK(S->sheet == 3);
        CHECK(ons(0, 60, 0, at) == (int)at && !ons(0, 60, at, 200) && !ons(0, 72, 0, at) && ons(0, 72, at, 140) == 140 - (int)at); host = false; block(256); CHECK(!hanging());
    }
    // called off; a second one instead; a jump of the song to the start of a bar takes it along
    reset(); T(0).v[AP_PULSES] = 16; tap(PATTERN); tap(1); T(0).v[AP_PULSES] = 4; tap(0); run(); until(3); tap(1); CHECK(S->next_sheet == 1); tap(0); CHECK(S->next_sheet < 0); until(20); CHECK(S->sheet == 0);
    tap(1); tap(2); until(33); CHECK(S->sheet == 2 && agar_nothing(&S->p)); tap(1); until(40); beat = 0; block(64); CHECK(S->sheet == 1);
    // long drawn notes and endless repeats of the old one end with it
    reset(); agar_do(&c->from_screen, AGAR_DO_VIEW, AV_ROLL); block(64); agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 12, 60, 0); agar_roll(&c->from_screen, AGAR_ROLL_START, 0, 12, 60, 0); agar_roll(&c->from_screen, AGAR_ROLL_LONG, 0, 0, 0, 16); agar_roll(&c->from_screen, AGAR_ROLL_END, 0, 0, 0, 0); block(64);
    T(0).v[AP_SUSTAIN] = 100; T(1).v[AP_PULSES] = 1; T(1).v[AP_REPEATS] = AGAR_ENDLESS; T(1).v[AP_TAIL] = 1; tap(PATTERN); run(); until(2); tap(7); until(30); CHECK(S->sheet == 7 && !ons(-1, -1, 16, 40)); double end = 0; for (int i = 0; i < n_got; i++) if (got[i].b[0] >> 4 == 8) end = got[i].at; CHECK(end < 16.6 && !hanging());
    // prev and next, banks, hold Pattern and choose: back where you were
    reset(); tap(PATTERN); tap(CTL + 14); CHECK(S->sheet == 1); tap(CTL + 13); CHECK(S->sheet == 0); tap(16 + 5); CHECK(S->bank == 5); tap(2); CHECK(S->sheet == 82); tap(16 + 6); CHECK(S->bank == 6); tap(PATTERN); CHECK(S->view == AV_STEPS);
    tap(BIB); key(PATTERN, 1); CHECK(S->view == AV_PATTERNS); tap(0); key(PATTERN, 0); CHECK(S->view == AV_ROLL && S->sheet == 80);
}

static void keeping(void) {  // Clear, Copy, Undo, Temp
    reset(); T(0).v[AP_PULSES] = 5; tap(PATTERN); tap(CTRL); tap(CLEAR); CHECK(S->latch == LATCH_COPY); tap(0); tap(3); tap(4); tap(CTRL); CHECK(S->full[0] == 0x18 && S->sheet == 0);
    tap(3); CHECK(T(0).v[AP_PULSES] == 5); T(0).v[AP_PULSES] = 6; tap(CLEAR); tap(4); CHECK(!(S->full[0] & 16));
    tap(UNDO); CHECK(S->full[0] >> 4 & 1); tap(4); CHECK(T(0).v[AP_PULSES] == 5); tap(CLEAR); tap(4); CHECK(agar_nothing(&S->p)); tap(UNDO); CHECK(T(0).v[AP_PULSES] == 5);
    tap(3); CHECK(T(0).v[AP_PULSES] == 6); agar_song was = *S; tap(UNDO); CHECK(!memcmp(&was.p, &S->p, sizeof was.p));  // Undo stays inside the pattern
    // Temp: what was tried goes into an empty one, or is dropped when a full one comes in
    reset(); T(0).v[AP_PULSES] = 5; tap(TEMP); T(0).v[AP_PULSES] = 9; tap(PATTERN); tap(6); CHECK(S->sheet == 6 && T(0).v[AP_PULSES] == 9 && !S->temp); tap(0); CHECK(T(0).v[AP_PULSES] == 5);
    tap(TEMP); T(0).v[AP_PULSES] = 11; tap(6); CHECK(T(0).v[AP_PULSES] == 9 && !S->temp); tap(0); CHECK(T(0).v[AP_PULSES] == 5);
}

static char text[1 << 22], text2[1 << 22];
static void saving(void) {
    reset(); srand(4); tap(PATTERN);
    for (int k = 0; k < 40; k++) {
        T(k % 7).v[AP_PULSES] = (int16_t)(1 + k % 16); T(2).v[AP_CYCLES] = 5; T(2).cycle_has[3] |= 1ull << AP_PULSES | 1ull << AP_PITCH; T(2).cycle[3][AP_PULSES] = (int16_t)(k % 9); T(2).cycle[3][AP_PITCH] = -3;
        T(4).seed = (uint16_t)(k * 999); T(4).v[AP_DRIFT] = 3; T(4).v[AP_RANDOM] = 7; T(0).mpe = 1; T(0).hand[k % 16] = 1; T(0).locked[k % 16] |= 1u << AL_NOTES; T(0).lock_note_count[k % 16] = 1; T(0).lock_notes[k % 16][0] = (agar_note){.pitch = 60, .steps = 2, .curve = (uint16_t)(k + 1)};
        c->curves[k + 1].count = 2; c->curves[k + 1].p[0] = (agar_point){0, 9000, 1, 2}; c->curves[k + 1].p[1] = (agar_point){90, (uint16_t)(8000 + k), 3, 4}; c->edits++;
        tap(16 + rand() % 16); tap(rand() % 16);
    }
    S->count_in = 2; S->click = false; S->wait = 4; c->dirty = true; block(64); int before = S->sheet, full = 0; for (int i = 0; i < 16; i++) full += __builtin_popcount(S->full[i]); CHECK(full > 25);
    static agar_library was; for (int i = 0; i < AGAR_SHEETS; i++) if (S->full[i / 16] >> i % 16 & 1) was.p[i] = c->library->p[i];
    agar_song s = *S; int n = agar_store(c, text, sizeof text); CHECK(n > 0 && !agar_store(c, text2, 100) == 0);
    reset(); CHECK(agar_restore(c, text, n)); CHECK(agar_store(c, text2, sizeof text2) == n && !memcmp(text, text2, (size_t)n)); block(64);
    CHECK(S->sheet == before && S->count_in == 2 && !S->click && S->wait == 4 && !memcmp(S->p.t[2].cycle_has, s.p.t[2].cycle_has, 128) && T(2).cycle[3][AP_PITCH] == s.p.t[2].cycle[3][AP_PITCH]);
    int same = 0; for (int i = 0; i < AGAR_SHEETS; i++) if (i != before && S->full[i / 16] >> i % 16 & 1) { const agar_track *a = &was.p[i].t[0], *b = &c->library->p[i].t[0]; for (int j = 0; j < 64; j++) CHECK(a->lock_note_count[j] == b->lock_note_count[j] && !memcmp(a->lock_notes[j], b->lock_notes[j], a->lock_note_count[j] * sizeof(agar_note))); CHECK(was.p[i].t[4].seed == b[4].seed); same++; }
    CHECK(same >= full - 1); CHECK(agar_store(c, text2, sizeof text2) == n && !memcmp(text, text2, (size_t)n));
    for (int i = 0; i < 3; i++) { CHECK(agar_restore(c, text, n)); if (i) block(64); }  // again and again, picked up or not
    CHECK(c->curves[5].count == 2);
    for (int cut = 0; cut < n; cut += 997) { agar_song q; static agar_library l; agar_curve *cv = malloc(AGAR_CURVES * sizeof *cv); agar_load_all(&q, cv, &l, text, cut); free(cv); }  // a damaged file does no harm
    const char *old = "agar 4\ncurrent 1 lights 0\ntrack 0 pulses 3 notes 1 60\nend\n"; CHECK(agar_restore(c, old, (int)strlen(old))); block(64); CHECK(T(0).v[AP_PULSES] == 3 && !S->sheet && S->next_sheet == -1 && S->wait == 2 && S->count_in == 1 && !S->full[0] && S->cycle == -1);
}

static void rounds(void) {
    reset(); T(0).v[AP_PULSES] = 16; open_par(3); CHECK(S->view == AV_PAGE && S->par == 3); tap(3); CHECK(T(0).v[AP_CYCLES] == 4); tap(16 + 1); CHECK(S->cycle == 1);
    open_par(1); tap(3); CHECK(T(0).v[AP_PULSES] == 16 && T(0).cycle_has[1] == 1ull << AP_PULSES && T(0).cycle[1][AP_PULSES] == 4);  // only round 2
    static agar_song shown; agar_look(c, &shown); CHECK(shown.p.t[0].v[AP_PULSES] == 4); CHECK(strstr(S->detail, "round 2 only"));
    tap(UNDO); CHECK(!T(0).cycle_has[1] && T(0).v[AP_PULSES] == 16); tap(3);
    run(); until(130); for (int r = 0; r < 8; r++) CHECK(ons(0, -1, r * 16, r * 16 + 16) == (r % 4 == 1 ? 4 : 16)); CHECK(S->cycle == 1);
    // steps longer than the bar, and Length: rounds go by what the track does
    host = false; block(64); T(0).v[AP_STEPS] = 5; T(0).v[AP_PULSES] = 5; T(0).cycle[1][AP_PULSES] = 1; c->edits++; run(); until(41); for (int r = 0; r < 8; r++) CHECK(ons(0, -1, r * 5, r * 5 + 5) == (r % 4 == 1 ? 1 : 5));
    host = false; block(64); T(0).v[AP_LENGTH] = 10; c->edits++; run(); until(40); for (int r = 0; r < 9; r++) CHECK(ons(0, -1, r * 4, r * 4 + 4) == (r % 4 == 1 ? 1 : 4));
    // a knob; Clear takes the value away again; letting go; fewer rounds
    host = false; block(64); agar_turn(&c->from_screen, AP_VELOCITY, AGAR_KNOB_TURN, 40); block(64); CHECK(T(0).cycle[1][AP_VELOCITY] == 40 && T(0).v[AP_VELOCITY] == 95); tap(CLEAR); tap(PAR + 8); CHECK(!(T(0).cycle_has[1] >> AP_VELOCITY & 1) && T(0).v[AP_VELOCITY] == 95);
    open_par(3); tap(CLEAR); tap(17); CHECK(!T(0).cycle_has[1]); tap(48); CHECK(S->cycle < 0); tap(17); tap(0); CHECK(S->cycle < 0 && T(0).v[AP_CYCLES] == 1);
    // Rotate in one round: what is drawn there lands on the step that is seen
    reset(); T(0).v[AP_PULSES] = 4; T(0).v[AP_CYCLES] = 2; agar_do(&c->from_screen, AGAR_DO_ROUND, 1); block(64); agar_turn(&c->from_screen, AP_ROTATE, AGAR_KNOB_TURN, 1); agar_do(&c->from_screen, AGAR_DO_HIT, 7); block(64);
    agar_look(c, &shown); CHECK(agar_hit(&shown.p.t[0], 7) && agar_hit(&shown.p.t[0], 1) && !agar_hit(&shown.p.t[0], 0) && agar_hit(&T(0), 6) && agar_hit(&T(0), 0)); agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 7, 61, 0); block(64); agar_look(c, &shown); CHECK(agar_own(&shown.p.t[0], 7) && agar_own(&T(0), 6));
    run(); until(33); CHECK(ons(0, 61, 6, 7) == 1 && ons(0, 61, 23, 24) == 1 && ons(0, -1, 0, 32) == 12);
    // cleared, copied and undone tracks take their rounds along
    host = false; block(64); CHECK(S->cycle == 1); agar_track was = T(0); tap(CTRL); tap(CLEAR); tap(TRK); tap(TRK + 3); tap(CTRL); CHECK(!memcmp(T(3).cycle_has, was.cycle_has, sizeof was.cycle_has) && T(3).v[AP_ROTATE] == 0 && !memcmp(&was, &T(0), sizeof was)); tap(CLEAR); tap(TRK); CHECK(!T(0).cycle_has[1] && T(0).v[AP_CYCLES] == 1); tap(UNDO); CHECK(!memcmp(&was, &T(0), sizeof was));
}

static void randomly(void) {
    reset(); T(0).v[AP_PULSES] = 16; T(0).v[AP_SCALE] = 1; open_par(10); CHECK(S->par == 10 && S->view == AV_PAGE); tap(8); tap(16 + 10); tap(32 + 6); CHECK(T(0).v[AP_RANDOM] == 8 && T(0).v[AP_RANDOM_VELOCITY] == 10 && T(0).v[AP_RANDOM_SUSTAIN] == 6);
    run(); until(64.5); int n[4][16], v[4][16]; for (int r = 0; r < 4; r++) for (int i = 0; i < 16; i++) for (int k = 0; k < n_got; k++) if (got[k].b[0] >> 4 == 9 && fabs(got[k].at - r * 16 - i) < .001) { n[r][i] = got[k].b[1]; v[r][i] = got[k].b[2]; }
    int kinds = 0; for (int i = 0; i < 16; i++) { for (int r = 1; r < 4; r++) CHECK(n[r][i] == n[0][i] && v[r][i] == v[0][i]); kinds += n[0][i] != n[0][0]; CHECK(0xAB5 >> (n[0][i] + 3) % 12 & 1); CHECK(abs(n[0][i] - 60) <= 12); } CHECK(kinds > 5);  // A major
    agar_rolled list[AGAR_ROLLED]; int m = agar_roll_notes(c, &T(0), 0, list); CHECK(m == 16); for (int i = 0; i < 16; i++) CHECK(list[i].pitch == n[0][i]);  // it is what is shown
    host = false; block(64); agar_track was = T(0); tap(63); CHECK(T(0).seed != was.seed); m = agar_roll_notes(c, &T(0), 0, list); int other = 0; for (int i = 0; i < 16; i++) other += list[i].pitch != n[0][i]; CHECK(other > 4); tap(UNDO); CHECK(T(0).seed == was.seed);
    agar_roll(&c->from_screen, AGAR_ROLL_FREEZE, 0, 0, 0, 0); block(64); CHECK(!T(0).v[AP_RANDOM] && !T(0).v[AP_PULSES]); run(); until(16); for (int i = 0; i < 16; i++) CHECK(ons(0, n[0][i], i, i + 1) == 1);
    // Drift: a few steps change each round, and the same place in the song always sounds the same
    for (int d = 1; d <= 8; d++) { agar_track_reset(&T(0), 0); T(0).v[AP_DRIFT] = (int16_t)d; int changed = 0; for (int r = 0; r < 200; r++) for (int i = 0; i < 16; i++) { double x = agar_wild(&T(0), 0, i, r); CHECK(x >= -1 && x <= 1 && x == agar_wild(&T(0), 0, i, r)); changed += x != agar_wild(&T(0), 0, i, r + 1); } static const int EVERY[] = {0, 16, 12, 8, 6, 4, 3, 2, 1}; CHECK(abs(changed - 3200 / EVERY[d]) < 40); }
}

static void counting(void) {
    // on our own: a bar of clicks, then the song starts at its beginning
    reset(); T(0).v[AP_PULSES] = 4; T(0).notes[0] = 50; hold(BIB); CHECK(S->recording && S->count_in == 1); now_ = 0; n_got = 0; agar_key(&c->from_link, PLAY, 1); agar_key(&c->from_link, PLAY, 0); until(5); CHECK(S->count == 3 && strstr(S->title, "3")); agar_cell v[128]; agar_song s; agar_look(c, &s); agar_view(c, &s, v); CHECK(!strcmp(v[BIB].label, "3"));
    until(8); const uint8_t early[3] = {0x90, 66, 100}, off[3] = {0x80, 66, 0}, meant[3] = {0x90, 67, 100}, off2[3] = {0x80, 67, 0}; agar_instrument(c, 0, early); block(256); agar_instrument(c, 0, off); block(256); until(15.7); agar_instrument(c, 0, meant); block(256); until(16.4); agar_instrument(c, 0, off2); block(256); until(20);
    CHECK(ons(0, 50, 0, 16) == 0 && ons(0, 50, 16, 17) == 1 && ons(0, -1, 0, 15.5) == 5 && ons(0, 81, 0, 1) == 1 && ons(0, 69, 4, 5) == 1 && !S->count);  // 4 clicks and the note that was played too early to count
    until(20); int drawn = 0; for (int j = 0; j < 16; j++) drawn += T(0).locked[j] >> AL_NOTES & 1 ? T(0).lock_note_count[j] : 0; CHECK(drawn == 2 && agar_own(&T(0), 0)); tap(PLAY); block(64); tap(PLAY); block(64); CHECK(c->counting); tap(PLAY); block(64); CHECK(!c->counting && !S->count && !hanging());
    // while AUM plays: from the bar on, and the music goes on meanwhile
    static const int BARS[] = {0, 1, 2, 4}; for (int b = 0; b < 4; b++) for (double at = 1; at < 40; at += 7.3) { reset(); T(0).v[AP_PULSES] = 4; S->count_in = BARS[b]; S->click = false; run(); until(at); agar_do(&c->from_screen, AGAR_DO_RECORD, 0); block(64); double from = c->count_until; if (!BARS[b]) { CHECK(from < 0); continue; } CHECK(fmod(from, 16) == 0 && from - at >= BARS[b] * 16 - 4.1 && from - at <= BARS[b] * 16 + 12.1); until(from - 1); CHECK(S->count == 1); until(from + .1); CHECK(!S->count && strstr(S->title, "Recording,")); CHECK(ons(-1, -1, 0, from) == from / 4); }
    // the page
    reset(); tap(TEMPO); CHECK(S->view == AV_TEMPO); tap(16 + 2); CHECK(S->count_in == 2); tap(33); CHECK(!S->click); tap(32); CHECK(S->click); tap(TEMPO); CHECK(S->view == AV_STEPS);
}

static void curves(void) {
    srand(8);
    for (int i = 0; i < 3000; i++) {
        agar_curve q = {0}; int n = rand() % 96; double end = 1 + rand() % 40; int at = 0;
        for (int k = 0; k < n; k++) { q.p[k] = (agar_point){(uint16_t)at, (uint16_t)(rand() % 16384), (uint8_t)(rand() % 128), (uint8_t)(rand() % 128)}; at += 1 + rand() % 30; } q.count = (uint8_t)n;
        agar_curve was = q; int lane = rand() % 3, count = 1 + rand() % 60; double a = end * (rand() % 80) / 100, b = a + end * (rand() % 20) / 100; float v[60]; for (int k = 0; k < count; k++) v[k] = (float)(rand() % (lane ? 128 : 16384)); if (i % 2) for (int k = 0; k < count; k++) v[k] = (float)(lane ? 20 + k : 4000 + k * 50);
        agar_curve_draw(&q, lane, a, b, v, count); CHECK(q.count >= 1 && q.count <= AGAR_POINTS && q.p[0].at == 0); for (int k = 1; k < q.count; k++) CHECK(q.p[k].at > q.p[k - 1].at);
        if (n < 30 && count < 25) { double x = b + 1; agar_point p = agar_curve_at(&q, x), o = agar_curve_at(&was, x); CHECK(abs(p.bend - o.bend) < 60 && abs(p.press - o.press) < 3 && abs(p.slide - o.slide) < 3); if (lane) { p = agar_curve_at(&q, (a + b) / 2); o = agar_curve_at(&was, (a + b) / 2); if (b - a > .3 && i % 2 && n < 2) CHECK(abs(p.bend - o.bend) < 60); } if (i % 2 && b - a > 1) { p = agar_curve_at(&q, (a + b) / 2); double want = (v[0] + v[count - 1]) / 2.; CHECK(fabs((lane == 0 ? p.bend : lane == 1 ? p.press : p.slide) - want) < (lane ? 3 : 90)); } }
        agar_curve_flat(&q, lane); for (int k = 0; k < q.count; k++) CHECK(lane == 0 ? q.p[k].bend == 8192 : lane == 1 ? !q.p[k].press : q.p[k].slide == 64);
    }
    // sent to a note: played, undone, and made yours if Pulses had made it
    reset(); T(0).v[AP_PULSES] = 1; T(0).v[AP_SUSTAIN] = 400; T(0).mpe = 1; agar_curve q = {0}; float up[2] = {8192, 12000}; agar_curve_draw(&q, 0, 0, 3, up, 2); CHECK(agar_curve_send(c, 0, 0, 60, &q) && !agar_curve_send(c, 0, 0, 60, &q)); block(64); CHECK(agar_own(&T(0), 0) && T(0).lock_notes[0][0].curve && S->undos == 1);
    run(); until(5); int bend = 0; for (int i = 0; i < n_got; i++) if (got[i].cable == 2 && got[i].b[0] >> 4 == 14 && got[i].at < 2.98) { int b = got[i].b[2] << 7 | got[i].b[1]; CHECK(b >= bend); bend = b; } CHECK(abs(bend - 12000) < 120);
    host = false; block(64); tap(UNDO); CHECK(!agar_own(&T(0), 0)); CHECK(agar_curve_send(c, 0, 5, 60, &q)); block(64); CHECK(!agar_own(&T(0), 5) && !S->undos);  // no note there
}

static void anything(void) {  // every key at any moment
    for (int seed = 0; seed < 12; seed++) {
        srand((unsigned)(seed + (getenv("SEED") ? atoi(getenv("SEED")) * 100 : 0))); reset(); static bool down[128]; memset(down, 0, sizeof down);
        for (int i = 0; i < 6000; i++) {
            int k = rand() % 128; if (rand() % 4 == 0) k = (int[]){PATTERN, BANK, PAR + 3, PAR + 10, TEMPO, TEMP, UNDO, BIB, CLEAR, CTRL}[rand() % 10]; down[k] = !down[k]; agar_key(&c->from_link, k, down[k]);
            if (rand() % 20 == 0) agar_turn(&c->from_screen, rand() % AP_COUNT, rand() % 3, rand() % 40); if (rand() % 30 == 0) agar_do(&c->from_screen, AGAR_DO_RECORD, 0); if (rand() % 20 == 0) agar_do(&c->from_screen, AGAR_DO_ROUND, rand() % 6 - 1);
            if (rand() % 6 == 0) agar_roll(&c->from_screen, rand() % 10, rand() % 7, rand() % 16, 50 + rand() % 24, rand() % 20); if (rand() % 25 == 0) { agar_curve q = {0}; float v[2] = {3, 99}; agar_curve_draw(&q, 1, 0, 2, v, 2); agar_curve_send(c, rand() % 7, rand() % 16, 60, &q); }
            if (rand() % 3 == 0) { const uint8_t m[3] = {(uint8_t)(rand() % 2 ? 0x90 : 0x80), (uint8_t)(50 + rand() % 20), (uint8_t)(1 + rand() % 126)}; agar_instrument(c, 0, m); }
            if (rand() % 200 == 0) host = !host; if (rand() % 300 == 0) beat = rand() % 64; block((uint32_t)(1 + rand() % 2000));
            CHECK(S->sheet >= 0 && S->sheet < 256 && S->cycle < T(S->cur).v[AP_CYCLES] && S->view <= AV_SOUND);
            for (int t = 0; t < AGAR_TRACKS; t++) for (int p = 0; p < AP_COUNT; p++) CHECK(T(t).v[p] >= AGAR_PARAMS[p].lo && T(t).v[p] <= AGAR_PARAMS[p].hi);
            if (i % 40 == 0) { static agar_song s; agar_cell v[128]; agar_look(c, &s); agar_view(c, &s, v); for (int q = 0; q < 128; q++) CHECK(v[q].color < 128 && strlen(v[q].label) < 11); }
            if (i % 1500 == 1499) { int n = agar_store(c, text, sizeof text); CHECK(n > 0 && agar_restore(c, text, n)); int m = agar_store(c, text2, sizeof text2); CHECK(m == n && !memcmp(text, text2, (size_t)n)); memset(down, 0, sizeof down); for (int q = 0; q < 128; q++) agar_key(&c->from_link, q, 0); block(256); }
            if (n_got > 800000) n_got = 0;
        }
    }
}

// A new root takes the whole track to the new key: everything it plays, by the same amount.
static int home(int root) { return (root + 6) % 12 - 6; }
static void busy(int scale) {  // notes in and out of the scale, chords, a melody, notes and settings of single steps, repeats
    reset(); agar_track *t = &T(0); t->v[AP_SCALE] = (int16_t)scale; t->user_scale = 0x4A9; t->v[AP_PULSES] = 7; t->v[AP_VOICING] = (int16_t)(rand() % 9 - 4); t->v[AP_STYLE] = (int16_t)(rand() % 10); t->v[AP_RANGE] = (int16_t)(rand() % 9 - 4); t->v[AP_PHRASE] = (int16_t)(rand() % 8); t->v[AP_PITCH] = (int16_t)(rand() % 7 - 3);
    t->note_count = 4; for (int i = 0; i < 4; i++) t->notes[i] = (uint8_t)(50 + i * 5 + rand() % 5); t->v[AP_RANDOM] = (int16_t)(rand() % 4); t->locked[agar_slot(t, 0)] |= 1u << AL_REPEATS; t->lock[agar_slot(t, 0)][AL_REPEATS] = 2;
    for (int i = 0; i < 3; i++) { int step = rand() % 16, at[2] = {55 + rand() % 12, 68 + rand() % 7}; agar_set_pool(t, step, at, 2); }
}
static ev first[4000];
static int listen(int k) { run(); until(k); host = false; block(256); CHECK(!hanging() && n_got < 4000); return n_got; }
static void same_but(const ev *was, int n, int by) { CHECK(n_got == n); for (int i = 0; i < n; i++) if (got[i].b[0] >> 4 == 9 || got[i].b[0] >> 4 == 8) CHECK(got[i].b[1] == was[i].b[1] + by && got[i].b[2] == was[i].b[2] && fabs(got[i].at - was[i].at) < .01 && got[i].b[0] == was[i].b[0]); }
static void new_key(void) {
    for (int scale = 0; scale < AGAR_SCALES; scale++) for (int root = 0; root < 12; root++) {
        busy(scale); agar_track start; int n = listen(32); memcpy(first, got, sizeof *got * (size_t)n); CHECK(ons(0, -1, 0, 32) > 10); memcpy(&start, &T(0), sizeof start);
        open_par(13); tap(16 + root); CHECK(T(0).v[AP_ROOT] == root); int by = home(root) - home(9); listen(32); same_but(first, n, by);
        if (by) CHECK(strstr(S->detail, by > 0 ? " up: " : " down: ") && strstr(S->detail, "Track 1 moved ")); else CHECK(strstr(S->detail, "stays where it is"));
        if (root != 9) { tap(UNDO); CHECK(!memcmp(&start, &T(0), sizeof start)); tap(16 + root); }
        for (int k = 0; k < 9; k++) tap(16 + rand() % 12);  // through other keys and back: the same notes again
        tap(16 + 9); CHECK(!memcmp(&start, &T(0), sizeof start));
    }
    // several tracks together, each from its own key. Mode and drawn notes stay
    reset(); T(0).v[AP_ROOT] = 0; T(1).v[AP_ROOT] = 7; T(0).notes[0] = 60; T(1).notes[0] = 55; T(2).notes[0] = 57; key(TRK, 1); tap(TRK + 1); key(TRK, 0); open_par(13); tap(16 + 2); CHECK(T(0).notes[0] == 62 && T(1).notes[0] == 62 && T(2).notes[0] == 57 && T(1).v[AP_ROOT] == 2 && T(2).v[AP_ROOT] == 9); CHECK(strstr(S->detail, "Tracks 1 2"));
    // the circle and the knobs of the window, copying the Scale page, Clear
    reset(); T(0).notes[0] = 57; agar_do(&c->from_screen, AGAR_DO_ROOT, 0); block(64); CHECK(T(0).v[AP_ROOT] == 0 && T(0).notes[0] == 60); agar_turn(&c->from_screen, AP_ROOT, AGAR_KNOB_START, 0); for (int v = 0; v < 12; v++) agar_turn(&c->from_screen, AP_ROOT, AGAR_KNOB_TURN, v); agar_turn(&c->from_screen, AP_ROOT, AGAR_KNOB_TURN, 4); agar_turn(&c->from_screen, AP_ROOT, AGAR_KNOB_END, 0); block(64); CHECK(T(0).v[AP_ROOT] == 4 && T(0).notes[0] == 64);
    open_par(13); tap(CLEAR); tap(PAR + 13); CHECK(T(0).v[AP_ROOT] == 9 && T(0).notes[0] == 57);
    // a round with a root of its own plays in that key, the others stay, and looking at it changes nothing
    for (int seed = 0; seed < 40; seed++) {
        busy(rand() % 3 + 1); T(0).v[AP_CYCLES] = 2; T(0).v[AP_RANGE] = 0; T(0).v[AP_RANDOM] = 0; T(0).v[AP_STYLE] = 0; if (seed % 4 == 1) T(0).notes[3] = 126; if (seed % 4 == 2) T(0).notes[0] = 1; agar_track start; int root = rand() % 12, n = listen(32); memcpy(first, got, sizeof *got * (size_t)n); memcpy(&start, &T(0), sizeof start);
        open_par(3); tap(16 + 1); CHECK(S->cycle == 1); tap(PAR + 13); tap(16 + root); int by = home(root) - home(9); CHECK(T(0).v[AP_ROOT] == 9 && !memcmp(T(0).notes, start.notes, sizeof start.notes) && !memcmp(T(0).lock_notes, start.lock_notes, sizeof start.lock_notes) && (!by || T(0).cycle[1][AP_ROOT] == root));
        for (int k = 0; k < 6; k++) { tap(rand() % 2 ? PAR + 12 : PAR + 13); block(256); } CHECK(!memcmp(T(0).notes, start.notes, sizeof start.notes) && !memcmp(T(0).lock_notes, start.lock_notes, sizeof start.lock_notes) && !T(0).moved && !T(0).turned);
        if (seed % 4 == 0) { listen(32); CHECK(n_got == n); int k = 0; for (int i = 0; i < n; i++) if (got[i].b[0] >> 4 == 9) { k++; CHECK(got[i].b[1] == first[i].b[1] + (got[i].at < 15.9 ? 0 : by)); } CHECK(k > 6); }
        // a note added while the round is chosen is in the key of the round there, and in the track's in the others
        if (seed % 4 == 3) { S->cycle = 1; agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 3, 60, 0); block(64); }
    }
    // long drawn notes: whole in a round with a root of its own, and a new root while one sounds leaves nothing hanging
    reset(); T(0).v[AP_CYCLES] = 2; T(0).v[AP_PULSES] = 0; T(0).cycle_has[1] = 1ull << AP_ROOT; T(0).cycle[1][AP_ROOT] = 0;
    { int j = agar_slot(&T(0), 2); T(0).locked[j] |= 1u << AL_NOTES; T(0).lock_note_count[j] = 1; T(0).lock_notes[j][0] = (agar_note){.pitch = 57, .steps = 10}; T(0).hand[j] = 1; }
    listen(32); CHECK(n_got == 4 && got[0].b[1] == 57 && fabs(got[1].at - got[0].at - 5) < .1 && got[2].b[1] == 60 && fabs(got[3].at - got[2].at - 5) < .1);
    run(); until(5); agar_do(&c->from_screen, AGAR_DO_ROOT, 0); until(16.5); CHECK(!hanging() && n_got == 2 && got[1].b[1] == 57 && got[1].at < 5.2); until(20); CHECK(got[2].b[1] == 60); host = false; block(256); CHECK(!hanging());
    // a saved song opens as it was
    static char text_[60000]; busy(1); T(0).v[AP_ROOT] = 4; int size = agar_save(S, text_, sizeof text_); CHECK(size > 0); static agar_song again; agar_song_reset(&again); CHECK(agar_load(&again, text_, size)); CHECK(!memcmp(&again.p.t[0].notes, T(0).notes, 4) && again.p.t[0].v[AP_ROOT] == 4);
    // at the ends of MIDI: together an octave nearer, or everything stays
    reset(); T(0).note_count = 2; T(0).notes[0] = 60; T(0).notes[1] = 125; agar_set(&T(0), AP_ROOT, -1, 4); CHECK(T(0).notes[0] == 55 && T(0).notes[1] == 120); reset(); T(0).note_count = 2; T(0).notes[0] = 1; T(0).notes[1] = 126; agar_set(&T(0), AP_ROOT, -1, 4); CHECK(T(0).notes[0] == 1 && T(0).notes[1] == 126);
    // Biblion shows the same picture, in the new key
    reset(); T(0).v[AP_SCALE] = 1; T(0).v[AP_ROOT] = 0; T(0).v[AP_PULSES] = 5; T(0).notes[0] = 64; tap(BIB); static agar_cell a[128], b[128]; agar_view(c, S, a); agar_do(&c->from_screen, AGAR_DO_ROOT, 5); block(64); key(BIB, 1); key(BIB, 0); if (S->view != AV_ROLL) tap(BIB); agar_view(c, S, b); for (int k = 0; k < 96; k++) CHECK(a[k].color == b[k].color);
}

int main(void) {
    c = calloc(1, sizeof *c);
    new_key(); changing(); keeping(); saving(); rounds(); randomly(); counting(); curves(); anything();
    printf("patterns: all checks pass. A pattern is %d bytes, the core %d KB\n", (int)sizeof(agar_pattern), (int)(sizeof *c / 1024)); agar_free(c); free(c); return 0;
}
