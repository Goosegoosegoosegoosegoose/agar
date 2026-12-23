// When a step plays: Rounds, Fill, and which way a track runs.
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
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_when line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112, PLAY = CTL, BANK, PATTERN, TEMP, MUTE, CLEAR, CTRL, LENGTH, TEMPO, UNDO, EUCLID, BIB, PETRI };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap_(int k) { key(k, 1); key(k, 0); }
static void tap(int k) { if (k / 16 == 4 && c->song.view == AV_PAGE && agar_values_above(&c->song)) tap_(80 + c->song.par); tap_(k); }  // the Values row is on the page with the steps
static void open_par(int p) { tap(80 + p); if (c->song.view != AV_PAGE) tap(80 + p); }
static void reset(void) { agar_free(c); agar_init(c); n_got = 0; now_ = 0; beat = 0; host = false; for (int i = 0; i < AGAR_TRACKS; i++) { T(i).v[AP_PULSES] = 0; T(i).v[AP_SCALE] = 0; T(i).v[AP_STYLE] = 0; T(i).v[AP_SUSTAIN] = 50; T(i).note_count = 1; T(i).notes[0] = (uint8_t)(60 + i); } }
static void run(void) { host = false; for (int i = 0; i < 100; i++) block(256); host = true; now_ = 0; beat = 0; n_got = 0; }
static int ons(int ch, int note, double from, double to) { int n = 0; for (int i = 0; i < n_got; i++) n += got[i].b[0] >> 4 == 9 && (ch < 0 || (got[i].b[0] & 15) == ch) && (note < 0 || got[i].b[1] == note) && got[i].at >= from - .001 && got[i].at < to - .001; return n; }
static int hanging(void) {
    static int on[3][16][128]; memset(on, 0, sizeof on); int bad = 0;
    for (int i = 0; i < n_got; i++) { int *q = &on[got[i].cable][got[i].b[0] & 15][got[i].b[1]], k = got[i].b[0] >> 4; if (k == 9) { if ((*q)++) bad++; } else if (k == 8 && --*q < 0) bad++; }
    for (int a = 0; a < 3; a++) for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[a][i][k]);
    return bad;
}

static uint64_t seed_ = 88172645463325252ull;
static int dice(int n) { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 7; seed_ ^= seed_ << 17; return (int)(seed_ % (uint64_t)n); }
static agar_cell seen[128]; static agar_song shot;
static void look(void) { c->dirty = true; block(64); agar_look(c, &shot); agar_view(c, &shot, seen); }

// Every step plays a pitch of its own, so what is heard says which step it was. Worked out here again, the slow way.
static void against_the_rules(void) {
    int checked = 0;
    for (int go = 0; go < 500; go++) {
        reset(); agar_track *t = &T(0); int n = 1 + dice(go % 5 ? 20 : 64), way = dice(3), fill = dice(2), length = dice(2) ? 8 : dice(16), division = dice(12);
        double len = AGAR_DIVISIONS[division], loop = AGAR_LENGTHS[length]; bool hit[64] = {0}, tied[64] = {0}; int which[64], of[64], only[64];
        t->v[AP_STEPS] = (int16_t)n; t->v[AP_DIRECTION] = (int16_t)way; t->v[AP_LENGTH] = (int16_t)length; t->v[AP_DIVISION] = (int16_t)division; t->v[AP_SUSTAIN] = 10; t->v[AP_ROTATE] = (int16_t)dice(n); t->v[AP_TIMING] = (int16_t)(dice(2) ? dice(7) : 0);
        if (dice(4) == 0) { t->v[AP_CYCLES] = 2; t->cycle_has[1] = 1ull << AP_DIRECTION; t->cycle[1][AP_DIRECTION] = REVERSE; }
        for (int i = 0; i < n; i++) {
            of[i] = 1; which[i] = 1; only[i] = 0; tied[i] = dice(4) == 0; if (!(hit[i] = dice(3) > 0) && !tied[i]) continue; int j = agar_slot(t, i), p = 30 + i; t->hand[j] = 1; agar_set_pool(t, i, &p, 1);
            if (dice(2)) { of[i] = 1 + dice(8); which[i] = 1 + dice(of[i]); if (of[i] > 1) agar_set(t, AP_ROUNDS, i, AGAR_ONE_OF(which[i], of[i])); }
            if (dice(3) == 0) agar_set(t, AP_FILL, i, only[i] = dice(3));
            if (tied[i]) { hit[i] = false; agar_set(t, AP_TIE, i, 1); }
        }
        c->edits++; atomic_store(&c->fill, fill); run(); double span = fmin(260, fmax(24, len * n * 5)); until(span);
        int per = isinf(loop) ? 0 : (int)ceil(loop / len - 1e-6), at_ = 0; if (!isinf(loop) && per < 1) per = 1;
        static double when[20000], off[20000]; static int pitch[20000]; int want = 0, last = -1; double grid = 0; (void)grid;
        for (long k = 0; want < 19000; k++) {
            long turn = per ? k / per : k / n, in = per ? k % per : k % n, pass = per ? turn * ((per + n - 1) / n) + in / n : turn; int place = (int)(in % n);
            double at = per ? (double)turn * loop + (double)in * len : (double)k * len; if (at > span + len) break;
            int go_ = t->v[AP_CYCLES] > 1 && turn % 2 ? REVERSE : way, step = go_ == REVERSE || (go_ == PING_PONG && pass % 2) ? n - 1 - place : place;
            if (place & 1) at += t->v[AP_TIMING] / 24. * len;
            bool due = turn % of[step] == which[step] - 1 && !(only[step] == 1 && !fill) && !(only[step] == 2 && fill);
            double raw = per ? (double)turn * loop + (double)in * len : (double)k * len;
            if (tied[step] && due) { if (last >= 0) off[last] += raw - grid; grid = raw; continue; }  // it holds whatever sounds
            last = -1;
            if (!hit[step] || turn % of[step] != which[step] - 1 || (only[step] == 1 && !fill) || (only[step] == 2 && fill)) continue;
            if (at < span - .01) { when[want] = at; off[want] = at + .1 * len; grid = raw; last = want; pitch[want++] = 30 + step; }
        }
        for (int i = 0; i < n_got; i++) { if (got[i].b[0] != 0x90) continue; if (got[i].at > span - .01) continue; CHECK(at_ < want && got[i].b[1] == pitch[at_] && fabs(got[i].at - when[at_]) < .002); at_++; }
        CHECK(at_ == want);
        for (int i = 0, k = 0; i < want; i++) {  // and how long each one lasts
            if (off[i] > span - len) continue;
            for (int j = i + 1; j < want && when[j] < off[i]; j++) if (pitch[j] == pitch[i]) off[i] = when[j];
            while (got[k].at < when[i] - .002 || got[k].b[0] != 0x90 || got[k].b[1] != pitch[i]) k++;
            int e = k + 1; while (e < n_got && (got[e].b[0] != 0x80 || got[e].b[1] != pitch[i])) e++;
            CHECK(e < n_got && fabs(got[e].at - off[i]) < .02);
        }
        checked += want; host = false; run(); CHECK(!hanging());
    }
    printf("when: %d notes where they belong\n", checked);
}

// What the screen says a pass plays is what is heard, also with Style, which counts only what plays.
static void seen_is_heard(void) {
    for (int go = 0; go < 160; go++) {
        reset(); agar_track *t = &T(0); int n = 4 + dice(13); t->v[AP_STEPS] = (int16_t)n; t->v[AP_PULSES] = (int16_t)(1 + dice(n)); t->v[AP_DIRECTION] = (int16_t)dice(3); t->v[AP_STYLE] = (int16_t)dice(10); t->v[AP_VOICING] = (int16_t)dice(5); t->v[AP_SUSTAIN] = 20;
        t->note_count = 3; t->notes[0] = 50; t->notes[1] = 54; t->notes[2] = 57; for (int i = 0; i < n; i++) if (dice(3) == 0) agar_set(t, AP_ROUNDS, i, dice(36)); else if (dice(4) == 0) agar_set(t, AP_FILL, i, 1 + dice(2));
        c->edits++; if (dice(2)) tap(CTL + 15); bool fill = atomic_load(&c->fill); run(); CHECK(atomic_load(&c->fill) == fill);
        for (int pass = 0; pass < 6; pass++) {
            until(pass * n + .02); agar_heard h[AGAR_ROLLED]; int from = n_got; while (from && got[from - 1].at >= pass * n - .001) from--;
            int count = agar_pass(t, atomic_load(&c->pass_start[0]), atomic_load(&c->pass_walk[0]), fill, false, h, AGAR_ROLLED), at = from; until((pass + 1) * n - .02);
            for (int i = 0; i < count; i++) { if (h[i].rests) continue; bool found = false; for (int k = at; k < n_got && got[k].at < pass * n + h[i].at + .01; k++) found |= got[k].b[0] == 0x90 && got[k].b[1] == h[i].pitch && fabs(got[k].at - pass * n - h[i].at) < .002; CHECK(found); }
        }
    }
}

static void the_fill_key(void) {
    enum { FILL = CTL + 15 };
    reset(); T(0).v[AP_PULSES] = 16; T(0).v[AP_FILL] = FILL_ONLY; T(1).v[AP_PULSES] = 16; T(1).v[AP_FILL] = FILL_NOT; c->edits++; run(); until(8); CHECK(!ons(0, -1, 0, 9) && ons(1, -1, 0, 8) == 8);
    until(8.5); key(FILL, 1); CHECK(atomic_load(&c->fill)); look(); CHECK(!strcmp(seen[FILL].label, "Fill") && seen[FILL].color % 8 == 7); until(14.5); key(FILL, 0); CHECK(!atomic_load(&c->fill)); until(20); CHECK(ons(0, -1, 0, 20) == 6 && ons(0, -1, 9, 15) == 6 && ons(1, -1, 9, 15) == 0 && ons(1, -1, 15, 20) == 5);
    until(20.5); tap(FILL); CHECK(atomic_load(&c->fill)); until(26); CHECK(ons(0, -1, 21, 26) == 5); tap(FILL); CHECK(!atomic_load(&c->fill)); until(30.5); CHECK(!ons(0, -1, 27, 30.5));
    CHECK(!S->undos);
    // held in Euclid, let go in Biblion, where the key is Down
    key(FILL, 1); until(34); tap(BIB); CHECK(S->view == AV_ROLL && atomic_load(&c->fill)); key(FILL, 0); CHECK(!atomic_load(&c->fill)); int low = S->roll_low; tap(FILL); CHECK(!atomic_load(&c->fill) && S->roll_low < low); tap(PETRI); int l = S->lights; tap(FILL); CHECK(!atomic_load(&c->fill) && S->lights != l);
    // on every page of Euclid, all tracks included; a grid that is unplugged lets go
    tap(EUCLID); tap(EUCLID); CHECK(S->view == AV_TRACKS); tap(FILL); CHECK(atomic_load(&c->fill) && S->view == AV_TRACKS); tap(FILL); CHECK(!atomic_load(&c->fill)); key(FILL, 1); until(now_ / SIXTEENTH + 4); atomic_store(&c->let_go, 1); block(64); CHECK(!atomic_load(&c->fill));
    reset(); tap(FILL); CHECK(strstr(S->detail, "When")); tap(FILL); host = false; until(50); CHECK(!hanging());
}

static void the_pages(void) {
    reset(); T(0).v[AP_PULSES] = 16; open_par(15); CHECK(S->view == AV_PAGE && S->par == 15); look(); CHECK(!strcmp(seen[0].label, "All") && seen[0].color % 8 == 7 && !strcmp(seen[3].label, "of 4") && !seen[16].color && !strcmp(seen[33].label, "In Fill") && !strcmp(seen[PAR + 15].label, "When"));
    tap(3); CHECK(T(0).v[AP_ROUNDS] == AGAR_ONE_OF(4, 4) && strstr(S->title, "4 of 4")); tap(7); CHECK(T(0).v[AP_ROUNDS] == 35); tap(16 + 1); CHECK(T(0).v[AP_ROUNDS] == AGAR_ONE_OF(2, 8)); tap(2); CHECK(T(0).v[AP_ROUNDS] == AGAR_ONE_OF(2, 3)); look(); CHECK(seen[17].color % 8 == 7 && seen[18].color && !seen[19].color); tap(0); CHECK(!T(0).v[AP_ROUNDS]);
    // steps alone
    tap(48 + 4); tap(48 + 12); CHECK(S->step == 4 && S->more_steps == 1ull << 12); tap(1); tap(32 + 1); for (int i = 0; i < 16; i++) CHECK(agar_get(&T(0), AP_ROUNDS, i) == (i == 4 || i == 12 ? 2 : 0) && agar_get(&T(0), AP_FILL, i) == (i == 4 || i == 12)); CHECK(!T(0).v[AP_ROUNDS] && !T(0).v[AP_FILL]);
    tap(48 + 4); tap(48 + 12); CHECK(S->step < 0); look(); CHECK(seen[48 + 4].color / 8 == HUE_CHANGED && seen[48 + 5].color / 8 == 9);
    static char text[200000], again[200000]; int n = agar_store(c, text, sizeof text); CHECK(n > 0 && strstr(text, " rounds 2") && strstr(text, " fill 1")); CHECK(agar_restore(c, text, n)); block(64); CHECK(agar_get(&T(0), AP_ROUNDS, 12) == 2 && agar_store(c, again, sizeof again) == n && !memcmp(text, again, (size_t)n));
    open_par(15); tap(CLEAR); tap(48 + 4); CHECK(!agar_get(&T(0), AP_ROUNDS, 4) && !agar_get(&T(0), AP_FILL, 4) && agar_get(&T(0), AP_ROUNDS, 12) == 2 && S->latch == LATCH_NONE); tap(UNDO); CHECK(agar_get(&T(0), AP_ROUNDS, 4) == 2); tap(CLEAR); tap(PAR + 15); CHECK(!agar_get(&T(0), AP_ROUNDS, 12) && !agar_get(&T(0), AP_FILL, 12));
    // the whole row of values, and every value there is
    for (int v = 0, x, y; v < 36; v++) { char is[16], want[16] = "All"; agar_which_round(v, &x, &y); agar_format(AP_ROUNDS, v, is, sizeof is); if (v) snprintf(want, sizeof want, "%d of %d", x, y); CHECK(!strcmp(is, want) && x >= 1 && x <= y && y <= 8 && (!v || AGAR_ONE_OF(x, y) == v)); }
    look(); CHECK(!seen[VAL].color); tap_(VAL + 3); CHECK(!T(0).v[AP_ROUNDS] && !strcmp(S->title, "Nothing here")); tap(PAR + 15); tap(PAR + 15); for (int i = 0; i < 16; i++) { tap(VAL + i); CHECK(T(0).v[AP_ROUNDS] == AGAR_PARAMS[AP_ROUNDS].keys[i]); } T(0).v[AP_ROUNDS] = 0;
    // direction, on the pages of Division and Time
    open_par(2); tap(33); CHECK(T(0).v[AP_DIRECTION] == REVERSE); look(); CHECK(seen[33].color % 8 == 7 && !strcmp(seen[34].label, "Ping") && !strcmp(seen[34].under, "pong") && !seen[35].color); open_par(5); tap(34); CHECK(T(0).v[AP_DIRECTION] == PING_PONG); tap(CLEAR); tap(PAR + 2); CHECK(!T(0).v[AP_DIRECTION]);
    // one round backwards, with Cycles
    T(0).v[AP_CYCLES] = 4; agar_do(&c->from_screen, AGAR_DO_ROUND, 3); block(64); tap(33); CHECK(!T(0).v[AP_DIRECTION] && T(0).cycle[3][AP_DIRECTION] == REVERSE);
    for (int i = 0; i < 16; i++) { int p = 40 + i; agar_set_pool(&T(0), i, &p, 1); } c->edits++; run(); until(80); for (int i = 0; i < 80; i++) CHECK(ons(0, i / 16 == 3 ? 55 - i % 16 : 40 + i % 16, i, i + 1) == 1);
    until(52.5); host = false; until(90);
}

// Ties on their row of the Sustain page, on notes from Pulses and on drawn ones.
static void ties(void) {
    enum { SUSTAIN = PAR + 9 };
    reset(); T(0).v[AP_PULSES] = 4; open_par(9); tap(48 + 1); tap(48 + 2); look(); CHECK(!strcmp(seen[49].label, "Tie") && seen[49].color / 8 == 14 && strstr(S->title, "tied"));
    tap(48 + 4); CHECK(agar_tied(&T(0), 4) && !agar_hit(&T(0), 4) && T(0).v[AP_PULSES] == 4); T(0).v[AP_SUSTAIN] = 50; run(); until(32); CHECK(ons(0, 60, 0, 32) == 6 && ons(0, 60, 4, 5) == 0);
    double off = 0; for (int i = 0; i < n_got && !off; i++) if (got[i].b[0] == 0x80) off = got[i].at; CHECK(fabs(off - 2.5) < .02);  // steps 1, 2 and 3, which lasts as long as its own
    agar_rolled n[AGAR_ROLLED]; host = false; until(40); int count = agar_roll_notes(c, &T(0), 0, n); CHECK(count == 3 && n[0].steps == 3 && fabs(n[0].length - 2.5) < .01 && n[1].step == 8);
    // copied, turned, saved, undone
    static char text[200000]; int size = agar_store(c, text, sizeof text); CHECK(strstr(text, " tie 1")); CHECK(agar_restore(c, text, size)); block(64); CHECK(agar_tied(&T(0), 1) && agar_tied(&T(0), 4) && !agar_tied(&T(0), 3));
    T(0).v[AP_ROTATE] = 3; CHECK(agar_tied(&T(0), 4) && agar_tied(&T(0), 7) && !agar_tied(&T(0), 1)); T(0).v[AP_ROTATE] = 0;
    // a tap on the steps lets it play again, with or without a hit from Pulses
    tap(EUCLID); if (S->view != AV_STEPS) tap(EUCLID); CHECK(S->view == AV_STEPS); tap(4); CHECK(agar_hit(&T(0), 4) && !T(0).hand[4]); tap(1); CHECK(agar_hit(&T(0), 1) && T(0).hand[1] == 1 && T(0).v[AP_PULSES] == 4); tap(UNDO); CHECK(agar_tied(&T(0), 1));
    tap(CLEAR); tap(SUSTAIN); for (int i = 0; i < 16; i++) CHECK(!agar_tied(&T(0), i));
    // over the end of the track, and backwards: the step before is the one that comes before in time
    for (int way = 0; way < 2; way++) {
        reset(); T(0).v[AP_DIRECTION] = (int16_t)way; T(0).v[AP_SUSTAIN] = 100; int from = way ? 0 : 15; T(0).hand[from] = 1; agar_set(&T(0), AP_TIE, way ? 15 : 0, 1); agar_set(&T(0), AP_TIE, way ? 14 : 1, 1); c->edits++; run(); until(40); off = 0; for (int i = 0; i < n_got && !off; i++) if (got[i].b[0] == 0x80) off = got[i].at; CHECK(fabs(off - 18) < .02);
    }
    // a drawn note, and a length that is set by hand
    reset(); tap(BIB); agar_roll(&c->from_screen, AGAR_ROLL_TAP, 0, 4, 60, 0); block(64); for (int i = 5; i < 8; i++) agar_set(&T(0), AP_TIE, i, 1); T(0).v[AP_SUSTAIN] = 100; run(); until(16); off = 0; for (int i = 0; i < n_got && !off; i++) if (got[i].b[0] == 0x80) off = got[i].at; CHECK(fabs(off - 8) < .02);
    // Mute ends it at once
    reset(); T(0).hand[0] = 1; for (int i = 1; i < 16; i++) agar_set(&T(0), AP_TIE, i, 1); c->edits++; run(); until(4); CHECK(hanging()); T(0).mute = 1; until(4.2); CHECK(!hanging());
}

// Recording and Freeze put things where they are heard, also backwards.
static void backwards(void) {
    reset(); T(0).v[AP_DIRECTION] = REVERSE; run(); until(3.5); CHECK(atomic_load(&c->at_step[0]) == 12 && atomic_load(&c->backwards[0]));
    S->count_in = 0; agar_do(&c->from_screen, AGAR_DO_RECORD, 0); until(5.02); agar_instrument(c, 0, (const uint8_t[3]){0x90, 62, 100}); until(5.5); agar_instrument(c, 0, (const uint8_t[3]){0x80, 62, 0}); until(16); int p[8]; CHECK(agar_own(&T(0), 10) && agar_pool(&T(0), 10, p) == 1 && p[0] == 62); agar_do(&c->from_screen, AGAR_DO_RECORD, 0); n_got = 0; until(32); CHECK(ons(0, 62, 21, 22) == 1);
    for (int way = 0; way < 3; way++) {
        reset(); T(0).v[AP_PULSES] = 7; T(0).v[AP_DIRECTION] = (int16_t)way; T(0).note_count = 3; T(0).notes[1] = 64; T(0).notes[2] = 67; T(0).v[AP_STYLE] = 6; agar_set(&T(0), AP_ROUNDS, 0, 1); run(); until(16.5);
        double at[64]; int n = 0, pitch[64]; for (int i = 0; i < n_got; i++) if (got[i].b[0] == 0x90 && got[i].at < 15.9 && n < 64) { at[n] = got[i].at; pitch[n++] = got[i].b[1]; } CHECK(n == 7);
        host = false; until(20); tap(BIB); tap(TRK + 7); CHECK(!T(0).v[AP_PULSES]); run(); until(16.5); for (int i = 0; i < n; i++) CHECK(ons(0, pitch[i], at[i], at[i] + .01) == 1); CHECK(ons(0, -1, 0, 15.9) == 7);
    }
}

// The only step repeats without end and doesn't come back in the next round.
static void endless(void) {
    for (int tail = 0; tail < 2; tail++) { reset(); T(0).hand[0] = 1; T(0).v[AP_TAIL] = (int16_t)tail; T(0).v[AP_REPEATS] = AGAR_ENDLESS; agar_set(&T(0), AP_ROUNDS, 0, 1); c->edits++; agar_heard h[AGAR_ROLLED]; CHECK(agar_pass(&T(0), 0, 0, false, true, h, AGAR_ROLLED) > 20); run(); until(60); look(); host = false; until(120); CHECK(!hanging()); }
}

int main(void) {
    c = calloc(1, sizeof *c);
    endless(); against_the_rules(); seen_is_heard(); the_fill_key(); the_pages(); ties(); backwards();
    printf("when: all checks pass\n");
    agar_free(c); free(c);
    return 0;
}
