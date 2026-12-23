// The note menu: what it changes, how far, and how it opens and closes.
#include "../core/agar.h"
#include "../core/window.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c; static int notes_on, last_note;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; if (b[0] >> 4 == 9 && b[2]) { notes_on++; last_note = b[1]; } }
static double beat; static bool host;
static void block(uint32_t n) { agar_render(c, n, 48000, 120, beat, host, emit, NULL); if (host) beat += n * 2 / 48000.; assert(!c->song.in); }
#define S (&c->song)
#define M (c->song.note)
#define T (c->song.p.t[c->song.cur])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_note line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112, PLAY = CTL, BANK, PATTERN, TEMP, MUTE, CLEAR, CTRL, LENGTH_, TEMPO, UNDO, EUCLID, BIB, PETRI, PREV, NEXT, FILL };
enum { NOTE = TRK, BEAT, BAR, NEXTBAR, THREE, EVERY, TRACK, SAME, VEL = PAR + 8, SUS = PAR + 9, TIMING = PAR + 11, PIT = PAR + 12, VOICE = PAR + 6 };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap_(int k) { key(k, 1); key(k, 0); }
static void tap(int k) { if (k / 16 == 4 && c->song.view == AV_PAGE && agar_values_above(&c->song)) tap_(80 + c->song.par); tap_(k); }  // the Values row is on the page with the steps
static void open_par(int p) { tap(80 + p); if (c->song.view != AV_PAGE) tap(80 + p); }
static void rest(void) { for (int i = 0; i < 80; i++) block(256); }
static void hold(int k) { key(k, 1); rest(); key(k, 0); }
static agar_cell seen[128]; static agar_song shot;
static void look(void) { c->dirty = true; block(64); agar_look(c, &shot); agar_view(c, &shot, seen); }
static int hue(int k) { return seen[k].color / 8; }
static int lev(int k) { return seen[k].color % 8; }
static int vel(int s) { return agar_get(&T, AP_VELOCITY, s); }
static int note(int s) { int n[8]; return agar_pool(&T, s, n) ? n[0] : -1; }
static void reset(int steps, int pulses) { host = false; beat = 0; agar_free(c); agar_init(c); for (int i = 0; i < AGAR_TRACKS; i++) { agar_track *t = &S->p.t[i]; t->v[AP_PULSES] = 0; t->v[AP_STYLE] = 0; t->note_count = 1; t->notes[0] = 60; t->v[AP_ROOT] = 0; t->v[AP_SCALE] = 1; } T.v[AP_STEPS] = (int16_t)steps; T.v[AP_PULSES] = (int16_t)pulses; }
static int row_of(int pitch) { int p = S->roll_low; for (int r = 5; r >= 0; r--) { if (p == pitch) return r * 16; p = agar_shift(p, 1, agar_scale(&T)); } return -1; }

static void spreading(void) {
    // one step, its bar, on to the end of the next, all of it, and back. All of that is one Undo
    reset(64, 16); T.v[AP_VELOCITY] = 90; agar_set(&T, AP_VELOCITY, 20, 120); agar_pattern *was = malloc(sizeof *was); int u = S->undos;
    hold(20); CHECK(S->view == AV_NOTE && M.step == 20 && M.reach == REACH_NOTE && S->undos == u && S->step < 0); memcpy(was, &S->p, sizeof *was);
    tap(VEL); tap(VAL + 13); CHECK(vel(20) == 111 && vel(24) == 90 && !strcmp(S->title, "Velocity 111") && !strcmp(S->detail, "Step 21 only"));
    tap(BAR); CHECK(vel(16) == 81 && vel(20) == 111 && vel(28) == 81 && vel(12) == 90 && vel(32) == 90 && T.v[AP_VELOCITY] == 90);
    tap(NEXTBAR); CHECK(vel(16) == 90 && vel(20) == 111 && vel(24) == 81 && vel(44) == 81 && vel(48) == 90);
    tap(TRACK); CHECK(T.v[AP_VELOCITY] == 81 && vel(0) == 81 && vel(20) == 111 && !(T.locked[0] >> AL_VELOCITY & 1));
    tap(VAL + 9); CHECK(T.v[AP_VELOCITY] == 106 && vel(20) == 127 && !strcmp(S->title, "Velocity +16")); tap(VAL + 15); CHECK(T.v[AP_VELOCITY] == 127 && vel(20) == 127); tap(VAL + 6); CHECK(T.v[AP_VELOCITY] == 82 && vel(20) == 112);  // nothing is lost at the top
    tap(VAL + 7); CHECK(!memcmp(was, &S->p, sizeof *was)); tap(VAL + 9); tap(NOTE); CHECK(vel(20) == 127 && vel(24) == 90); CHECK(S->undos == u + 1); tap(UNDO); CHECK(!memcmp(was, &S->p, sizeof *was) && S->view == AV_NOTE && S->undos == u);
    // what comes after Undo starts again from there
    tap(BAR); CHECK(!memcmp(was, &S->p, sizeof *was)); tap(VAL + 6); CHECK(vel(20) == 112 && vel(16) == 82); tap(EUCLID); CHECK(S->view == AV_STEPS); tap(UNDO); CHECK(!memcmp(was, &S->p, sizeof *was));
    // the reach first, then the value; another setting keeps the reach and starts from here
    hold(4); tap(BAR); CHECK(!memcmp(was, &S->p, sizeof *was)); tap(TIMING); tap(VAL + 9); tap(VOICE); tap(VAL + 9); for (int s = 0; s < 64; s++) if (agar_hit(&T, s)) CHECK(agar_get(&T, AP_TIMING, s) == (s < 16 ? 2 : 0) && agar_get(&T, AP_VOICING, s) == (s < 16 ? 2 : 0));
    tap(TRACK); CHECK(T.v[AP_VOICING] == 2 && agar_get(&T, AP_VOICING, 40) == 2 && agar_get(&T, AP_TIMING, 40) == 0); tap(NOTE); CHECK(agar_get(&T, AP_VOICING, 4) == 2 && agar_get(&T, AP_VOICING, 0) == 0 && !T.v[AP_VOICING]); tap(EUCLID); tap(UNDO); CHECK(!memcmp(was, &S->p, sizeof *was));
    // Ctrl: the second function
    hold(4); tap(VEL); tap(CTRL); look(); CHECK(!strcmp(seen[VEL].label, "Probability") || !strncmp(seen[VEL].label, "Probabilit", 10)); tap(VAL + 3); tap(CTRL); CHECK(agar_get(&T, AP_PROBABILITY, 4) == -4 && vel(4) == 90 && S->latch == LATCH_NONE);
    // Clear: like the rest of the track again
    tap(VEL); tap(VAL + 15); tap(CLEAR); tap(VEL); CHECK(vel(4) == 90 && !(T.locked[4] >> AL_VELOCITY & 1) && S->latch == LATCH_NONE && agar_get(&T, AP_PROBABILITY, 4) == -4);
    // a parameter that belongs to the track can't be chosen
    tap(PAR + 1); CHECK(M.param == AP_VELOCITY && strstr(S->title, "whole track")); look(); CHECK(!seen[PAR + 1].color && !seen[PAR + 13].color && seen[PAR + 6].color);
    free(was);
}

static void pitches(void) {
    // octaves and scale steps, on a step that plays the track's note: as long as Transpose can do it, it goes on following the track
    reset(32, 8); hold(4); tap(PIT); CHECK(!strcmp(S->title, "Pitch as it was")); notes_on = 0; tap(VAL + 3); CHECK(note(4) == 72 && note(0) == 60 && !agar_own(&T, 4) && notes_on == 1 && last_note == 72 && !strcmp(S->title, "Pitch +1 octave"));
    tap(VAL + 9); CHECK(note(4) == 69 && !strcmp(S->title, "Pitch +1 octave, -2 steps")); tap(VAL + 4); CHECK(note(4) == 81 && agar_own(&T, 4)); tap(VAL + 11); CHECK(note(4) == 84); tap(BAR); CHECK(note(0) == 84 && note(12) == 84 && note(16) == 60);
    tap(TRACK); CHECK(T.notes[0] == 84 && note(28) == 84 && !agar_own(&T, 4)); tap(VAL + 2); CHECK(T.notes[0] == 60 && note(4) == 60 && !T.locked[4]);
    // the end of the keyboard: nothing moves
    tap(EUCLID); T.notes[0] = 120; hold(4); tap(PIT); tap(VAL + 4); CHECK(note(4) == 120 && strstr(S->title, "as far as it goes") && !M.octaves); tap(VAL + 1); CHECK(note(4) == 108);
    // a chord moves as a chord, own notes keep their length
    reset(16, 0); T.hand[2] = 1; T.locked[2] = 1u << AL_NOTES; T.lock_note_count[2] = 3; int p[3] = {60, 64, 67}; for (int i = 0; i < 3; i++) T.lock_notes[2][i] = (agar_note){.pitch = (uint8_t)p[i], .steps = 3};
    hold(2); tap(PIT); tap(VAL + 12); int n[8]; CHECK(agar_pool(&T, 2, n) == 3 && n[0] == 62 && n[1] == 65 && n[2] == 69 && T.lock_notes[2][1].steps == 3); tap(EUCLID);
    // one of them in Biblion: that one alone, and in a bar all of it
    tap(BIB); int g = row_of(65); CHECK(g >= 0); hold(g + 2); CHECK(S->view == AV_NOTE && !strcmp(S->title, "F4 on step 3")); CHECK(M.pitch == 65); tap(VEL); tap(VAL + 15); CHECK(T.lock_notes[2][1].louder == 32 && !T.lock_notes[2][0].louder && vel(2) == 95); tap(PIT); tap(VAL + 3); CHECK(agar_pool(&T, 2, n) == 3 && n[0] == 62 && n[1] == 77 && n[2] == 69 && M.pitch == 77 && strstr(S->detail, "F5 on step 3 only"));
    tap(BAR); CHECK(agar_pool(&T, 2, n) == 3 && n[0] == 74 && n[1] == 77 && n[2] == 81); tap(NOTE); CHECK(agar_pool(&T, 2, n) == 3 && n[0] == 62 && n[1] == 77);
    // its length, up to the whole track
    tap(SUS); look(); CHECK(!strcmp(seen[SUS].label, "Length") && lev(VAL + 2) > 4 && lev(VAL + 3) < 3); tap(VAL + 6); CHECK(T.lock_notes[2][1].steps == 7 && T.lock_notes[2][0].steps == 3 && !strcmp(S->title, "Length 7 steps")); tap(TIMING); tap(VAL + 5); CHECK(agar_get(&T, AP_TIMING, 2) == -2); tap(BIB); CHECK(S->view == AV_ROLL);
}

static void bars(void) {
    // a track of one bar: Next bar is dark, the second tap plays the steps twice
    reset(16, 5); T.v[AP_ROTATE] = 3; T.v[AP_CYCLES] = 2; T.cycle_has[1] = 1ull << AP_PULSES; T.cycle[1][AP_PULSES] = 7; int s = 0; while (!agar_hit(&T, s)) s++; int off = s + 1; while (!agar_hit(&T, off)) off++; tap(off); T.hand[agar_slot(&T, (s + 1) % 16)] = 1; agar_set(&T, AP_SUSTAIN, s, 40); agar_set(&T, AP_TIE, (s + 2) % 16, 1);
    bool hit[16]; for (int i = 0; i < 16; i++) hit[i] = agar_hit(&T, i); int u = S->undos; hold(s); look(); CHECK(lev(NEXTBAR) == 1 && lev(BAR) > 1); tap(NEXTBAR); CHECK(T.v[AP_STEPS] == 16 && M.reach == REACH_NOTE && !strcmp(S->title, "Track 1 has one bar")); tap(VEL); tap(NEXTBAR); CHECK(T.v[AP_STEPS] == 16);  // something else in between: asked again
    tap(VAL + 14); tap(NEXTBAR); tap(NEXTBAR); CHECK(T.v[AP_STEPS] == 32 && M.reach == REACH_NEXT && T.cycle[1][AP_PULSES] == 14 && !strcmp(S->title, "Track 1 has 32 steps now")); for (int i = 0; i < 32; i++) { CHECK(agar_hit(&T, i) == hit[i % 16] && agar_tied(&T, i) == agar_tied(&T, i % 16)); if (hit[i % 16]) CHECK(vel(i) == (i < s ? 95 : 119)); } CHECK(agar_get(&T, AP_SUSTAIN, s + 16) == 40);
    tap(NOTE); CHECK(T.v[AP_STEPS] == 32 && vel(s) == 119 && vel(s + 16) == 95); look(); CHECK(lev(NEXTBAR) > 1); CHECK(S->undos == u + 1); tap(UNDO); CHECK(T.v[AP_STEPS] == 16 && vel(s) == 95 && T.cycle[1][AP_PULSES] == 7);
    // the last bar of a longer one. Bars go by Division
    reset(32, 8); hold(20); tap(NEXTBAR); tap(NEXTBAR); CHECK(T.v[AP_STEPS] == 32 && !strcmp(S->title, "No next bar")); tap(EUCLID);
    T.v[AP_DIVISION] = 2; for (int d = 0; d < 12; d++) if (AGAR_DIVISIONS[d] == 2) T.v[AP_DIVISION] = (int16_t)d;  // 1/8: 8 steps
    hold(4); tap(BAR); tap(VEL); tap(VAL + 15); CHECK(vel(0) == 127 && vel(4) == 127 && vel(8) == 95); tap(NEXTBAR); CHECK(vel(0) == 95 && vel(12) == 127 && vel(16) == 95);
    // in one round: the track's own value of that round, and it can still be pulled back
    reset(16, 4); T.v[AP_CYCLES] = 2; S->cycle = 1; hold(4); tap(VEL); tap(TRACK); tap(VAL + 9); tap(VAL + 9); CHECK(T.v[AP_VELOCITY] == 95 && T.cycle_has[1] >> AP_VELOCITY & 1 && T.cycle[1][AP_VELOCITY] == 111); tap(VAL + 10); CHECK(T.cycle[1][AP_VELOCITY] == 119); tap(VAL + 7); CHECK(T.cycle[1][AP_VELOCITY] == 95 && T.v[AP_VELOCITY] == 95);
}

static void further(void) {
    // a beat, three more bars, the same place in every bar, and what is dark
    reset(64, 64); T.v[AP_VELOCITY] = 60; hold(21); tap(VEL); tap(BEAT); tap(VAL + 9); for (int s = 0; s < 64; s++) CHECK(vel(s) == (s / 4 == 5 ? 76 : 60)); CHECK(strstr(S->detail, "This beat, 4 steps"));
    tap(EVERY); for (int s = 0; s < 64; s++) CHECK(vel(s) == (s % 16 == 5 ? 76 : 60)); tap(THREE); for (int s = 0; s < 64; s++) CHECK(vel(s) == (s >= 21 ? 76 : 60)); tap(NOTE); for (int s = 0; s < 64; s++) CHECK(vel(s) == (s == 21 ? 76 : 60)); CHECK(S->undos == 1);
    tap(3); tap(THREE); tap(VAL + 8); for (int s = 0; s < 64; s++) CHECK(vel(s) == (s == 21 ? 84 : s >= 3 ? 68 : 60)); tap(60); look(); CHECK(!seen[NEXTBAR].color && !seen[THREE].color && lev(EVERY) == 2); tap(THREE); CHECK(M.reach == REACH_NOTE && strstr(S->title, "No next bar"));
    reset(16, 4); hold(4); look(); CHECK(lev(NEXTBAR) == 1 && !seen[THREE].color && !seen[EVERY].color); tap(EVERY); tap(THREE); CHECK(M.reach == REACH_NOTE && T.v[AP_STEPS] == 16); tap(NEXTBAR); tap(NEXTBAR); CHECK(T.v[AP_STEPS] == 32); tap(EVERY); CHECK(M.reach == REACH_EVERY);
    // a beat of eighths has two steps
    for (int d = 0; d < 12; d++) if (AGAR_DIVISIONS[d] == 2) T.v[AP_DIVISION] = (int16_t)d; T.v[AP_PULSES] = 32; tap(4); tap(VEL); tap(BEAT); tap(VAL + 9); CHECK(vel(4) == 111 && vel(5) == 111 && vel(6) == 95 && vel(3) == 95); tap(EUCLID);
    // only the same pitch: drawn chords, one note of each. Timing goes to the steps that have it
    reset(32, 0); static const int C[4][3] = {{60, 64, 67}, {62, 65, 69}, {60, 65, 69}, {55, 60, 64}}; for (int i = 0; i < 4; i++) { int s = i * 8; T.hand[s] = 1; T.locked[s] = 1u << AL_NOTES; T.lock_note_count[s] = 3; for (int k = 0; k < 3; k++) T.lock_notes[s][k] = (agar_note){.pitch = (uint8_t)C[i][k], .steps = 1}; }
    tap(BIB); S->roll_low = 60; int g = row_of(60); CHECK(g >= 0); hold(g); CHECK(M.pitch == 60); tap(SAME); CHECK(M.same && S->undos == 0); tap(TRACK); look(); CHECK(hue(16) == 14 && hue(24) == 14 && hue(8) == 9); tap(PIT); tap(VAL + 1); CHECK(T.lock_notes[0][0].pitch == 48 && T.lock_notes[16][0].pitch == 48 && T.lock_notes[24][1].pitch == 48 && T.lock_notes[8][0].pitch == 62 && T.lock_notes[24][0].pitch == 55 && T.lock_notes[0][1].pitch == 64);
    look(); CHECK(hue(16) == 14 && hue(8) == 9); tap(BAR); CHECK(T.lock_notes[0][0].pitch == 48 && T.lock_notes[16][0].pitch == 60); tap(SAME); CHECK(T.lock_notes[0][1].pitch == 52 && T.lock_notes[8][0].pitch == 50); tap(SAME); CHECK(T.lock_notes[0][1].pitch == 64 && T.lock_notes[8][0].pitch == 62); tap(TRACK);
    tap(VEL); tap(VAL + 11); CHECK(T.lock_notes[0][0].louder == 32 && T.lock_notes[16][0].louder == 32 && T.lock_notes[24][1].louder == 32 && !T.lock_notes[24][0].louder && T.v[AP_VELOCITY] == 95); tap(SUS); tap(VAL + 2); CHECK(T.lock_notes[24][1].steps == 3 && T.lock_notes[24][0].steps == 1); tap(TIMING); tap(VAL + 9); CHECK(agar_get(&T, AP_TIMING, 0) == 2 && agar_get(&T, AP_TIMING, 24) == 2 && agar_get(&T, AP_TIMING, 8) == 0 && !T.v[AP_TIMING]); CHECK(S->undos == 1); tap(UNDO); CHECK(T.lock_notes[0][0].pitch == 60 && !T.lock_notes[0][0].louder); tap(BIB);
    // notes that Pulses makes, one at a time: those that play it now become drawn
    reset(16, 16); T.v[AP_STYLE] = 5; T.v[AP_STYLE] = 6; T.note_count = 3; T.notes[1] = 64; T.notes[2] = 67; hold(0); tap(SAME); tap(TRACK); tap(PIT); tap(VAL + 3); int own = 0; for (int s = 0; s < 16; s++) if (agar_own(&T, s)) { own++; CHECK(T.lock_note_count[s] == 1 && T.lock_notes[s][0].pitch == 72 && s % 3 == 0); } CHECK(own == 6); tap(NOTE); own = 0; for (int s = 0; s < 16; s++) own += agar_own(&T, s); CHECK(own <= 1);
}

static void marks(void) {
    // a step with settings of its own is green, in Euclid, in the menu and in Biblion. Clear takes it away
    reset(16, 4); agar_set(&T, AP_SUSTAIN, 4, 50); agar_set(&T, AP_SUSTAIN, 5, 50); look(); CHECK(hue(4) == HUE_CHANGED && hue(0) == 9 && hue(5) == 9); tap(4); look(); CHECK(hue(4) == 9); tap(4); look(); CHECK(hue(4) == HUE_CHANGED); hold(0); look(); CHECK(hue(4) == HUE_CHANGED && hue(8) == 9); tap(EUCLID); tap(BIB); S->roll_low = 60; look(); CHECK(hue(row_of(60) + 4) == HUE_CHANGED && hue(row_of(60)) == 9); tap(CLEAR); tap(row_of(60) + 4); look(); CHECK(hue(row_of(60) + 4) == 9); tap(EUCLID); look(); CHECK(hue(4) == 9);
    // a picked step: what can't be its own is dark, and says so
    tap(CTRL); tap(4); tap(CTRL); look(); for (int p = 0; p < 16; p++) { int a, b; agar_key_params(p, &a, &b); CHECK(!!seen[PAR + p].color == (AGAR_PARAMS[a].lock >= 0)); } int was = S->par; tap(PAR + 1); CHECK(S->par == was && strstr(S->title, "whole track")); open_par(13); CHECK(S->view == AV_STEPS); tap(VEL); tap(VAL + 15); CHECK(vel(4) == 127 && vel(0) == 95); tap(4); tap(PAR + 1); CHECK(S->par == 1); tap(PAR + 1); tap(CTRL); tap(4); tap(CTRL); look(); CHECK(!seen[VAL].color); int p = T.v[AP_PULSES]; tap(VAL + 9); CHECK(T.v[AP_PULSES] == p);
    // Prev and Next: dark at the ends, and white if the music is on a page that way
    reset(64, 64); look(); CHECK(!seen[PREV].color && seen[NEXT].color && !seen[UNDO].color && !strcmp(seen[NEXT].under, "1/4")); tap(NEXT); look(); CHECK(seen[PREV].color && seen[NEXT].color && !strcmp(seen[NEXT].under, "2/4")); tap(NEXT); tap(NEXT); look(); CHECK(seen[PREV].color && !seen[NEXT].color);
    host = true; tap(PREV); tap(PREV); int left = 0, right = 0, none = 0; for (int i = 0; i < 1400; i++) { block(256); if (i % 20) continue; look(); int at = atomic_load(&c->at_step[0]) / 16; CHECK((hue(PREV) == 0 && seen[PREV].color) == (at < 1) && (hue(NEXT) == 0 && seen[NEXT].color) == (at > 1)); left += at < 1; right += at > 1; none += at == 1; } CHECK(left && right && none);
}

static void doors(void) {
    // held and changed: letting go closes it. Held only: it stays, and its mode's key closes it
    reset(16, 4); tap(VEL); tap(EUCLID); if (S->view != AV_STEPS) tap(EUCLID); key(4, 1); rest(); CHECK(S->view == AV_NOTE); tap(VEL); key(4, 0); CHECK(S->view == AV_NOTE); tap(EUCLID); key(4, 1); rest(); tap(VEL); tap(VAL + 15); CHECK(S->view == AV_NOTE); key(4, 0); CHECK(S->view == AV_STEPS && vel(4) == 127 && S->undos);
    // quick: a value without waiting. A parameter of the whole track is still that
    key(8, 1); tap(VAL + 1); key(8, 0); CHECK(S->view == AV_STEPS && vel(8) == 15 && agar_hit(&T, 8)); key(8, 1); tap(PAR + 1); key(8, 0); CHECK(S->view == AV_PAGE && S->par == 1); tap(EUCLID);
    // two steps at once are picked together, as before
    key(1, 1); key(2, 1); rest(); CHECK(S->view == AV_STEPS && S->step == 1 && S->more_steps == 4); key(1, 0); key(2, 0); tap(2); 
    // an empty step gets a hit first; a tied one belongs to the note before it
    if (S->step >= 0) tap(S->step);
    reset(16, 4); int u = S->undos; hold(6); CHECK(agar_hit(&T, 6) && M.step == 6 && S->undos == u + 1); tap(EUCLID); agar_set(&T, AP_TIE, 7, 1); hold(7); CHECK(M.step == 6 && !agar_hit(&T, 7)); tap(12); CHECK(M.step == 12); tap(13); CHECK(M.step == 12 && !strcmp(S->title, "No note on step 14"));
    // the colors: held white, reached pink, others blue
    look(); CHECK(hue(12) == 0 && lev(12) == 7 && hue(8) == 9 && lev(8) == 3 && lev(9) == 1 && !seen[16].color); tap(BAR); look(); CHECK(hue(12) == 0 && hue(8) == 14 && lev(9) == 1 && hue(BAR) == 14 && lev(BAR) == 7);
    for (int k = CTL; k < 128; k++) CHECK(!!seen[k].color == !(k == PATTERN || k == MUTE || k == LENGTH_ || k == TEMPO || k == PREV || k == NEXT)); CHECK(lev(EUCLID) == 7 && lev(BIB) == 3); tap(TEMPO); tap(PATTERN); CHECK(S->view == AV_NOTE);
    // the mutes stay, and are an Undo of their own
    tap(TRK + 8); CHECK(T.mute && S->view == AV_NOTE); tap(VEL); tap(VAL + 9); CHECK(T.mute && vel(8) == 111); u = S->undos; tap(TRK + 8); tap(VAL + 10); CHECK(!T.mute && vel(8) == 119 && S->undos == u + 2);
    // Biblion from here shows the same step, Petri its keys
    tap(BIB); CHECK(S->view == AV_ROLL); tap(EUCLID); hold(4); tap(PETRI); CHECK(S->view == AV_KEYS); tap(EUCLID); T.v[AP_STEPS] = 40; hold(35); tap(BIB); CHECK(S->view == AV_ROLL && S->window == 2);
    // the note is gone: it closes
    reset(16, 0); tap(BIB); int g = row_of(60); if (g < 0) { S->roll_low = 60; g = row_of(60); } CHECK(g >= 0); key(g + 3, 1); rest(); CHECK(S->view == AV_NOTE && M.step == 3 && agar_hit(&T, 3)); key(g + 3, 0); look(); CHECK(lev(BIB) == 7 && lev(EUCLID) == 3); tap(UNDO); CHECK(S->view == AV_ROLL && !agar_hit(&T, 3));
    // three notes of one step held together: all of it. On different steps: a length, no menu
    key(2, 1); key(16 + 2, 1); rest(); CHECK(S->view == AV_NOTE && M.pitch == -1 && M.step == 2); key(2, 0); key(18, 0); tap(BIB); key(32 + 5, 1); key(48 + 7, 1); rest(); CHECK(S->view == AV_ROLL); key(37, 0); key(55, 0);
    // a length by the old gesture, while it is held
    key(32 + 9, 1); tap(32 + 12); rest(); CHECK(S->view == AV_ROLL && T.lock_notes[9][0].steps == 4); key(41, 0);
    // a finger on the screen
    reset(16, 4); agar_do(&c->from_screen, AGAR_DO_NOTE, 4); block(64); CHECK(S->view == AV_NOTE); agar_do(&c->from_screen, AGAR_DO_LET_GO, 0); block(64); CHECK(S->view == AV_NOTE); tap(EUCLID); agar_do(&c->from_screen, AGAR_DO_NOTE, 4); block(64); tap(VEL); tap(VAL); agar_do(&c->from_screen, AGAR_DO_LET_GO, 0); block(64); CHECK(S->view == AV_STEPS && vel(4) == 7);
    // Temp takes it back as well
    agar_pattern *was = malloc(sizeof *was); memcpy(was, &S->p, sizeof *was); hold(8); tap(TEMP); tap(PIT); tap(VAL + 4); tap(TRACK); tap(TEMP); CHECK(!memcmp(was, &S->p, sizeof *was)); free(was);
}

// Any keys at all, while it plays: the picture can always be drawn, one visit undoes, and a change pulled back is gone.
static void anything(void) {
    srand(7);
    for (int go = 0; go < 60; go++) {
        reset(1 + rand() % 64, rand() % 20); T.v[AP_DIVISION] = (int16_t)(rand() % 12); T.v[AP_SCALE] = (int16_t)(rand() % 19); T.v[AP_CYCLES] = (int16_t)(1 + rand() % 3); T.v[AP_STYLE] = (int16_t)(rand() % 10); T.v[AP_VOICING] = (int16_t)(rand() % 5); T.note_count = 3; T.notes[1] = 64; T.notes[2] = 67; T.v[AP_ROTATE] = (int16_t)(rand() % T.v[AP_STEPS]); host = rand() % 2; if (rand() % 3 == 0) S->cycle = 0;
        for (int i = 0; i < 150; i++) {
            if (S->view != AV_NOTE) { if (rand() % 3 == 0) tap(BIB); else { tap(EUCLID); if (S->view != AV_STEPS) tap(EUCLID); } if (S->step >= 0) { tap(S->step); } int k = rand() % (S->view == AV_ROLL ? 96 : T.v[AP_STEPS]); hold(k); }
            int k = rand() % 5 < 3 ? VAL + rand() % 16 : rand() % 3 ? TRK + rand() % 9 : rand() % 128; if (k == PLAY || k == BANK || k == BIB || k == PETRI) continue; if (rand() % 4) tap(k); else hold(k); if (i % 5 == 0) look(); if (rand() % 30 == 0) tap(UNDO);
            for (int j = 0; j < AGAR_STEPS; j++) for (int q = 0; q < T.lock_note_count[j]; q++) CHECK(T.lock_notes[j][q].pitch < 128 && T.lock_notes[j][q].steps >= 1 && T.lock_note_count[j] <= 8);
            if (S->view == AV_NOTE) CHECK(agar_hit(&T, M.step) && M.step < T.v[AP_STEPS]);
        }
        if (S->help) tap(BANK); while (S->undos) tap(UNDO); CHECK(!strcmp(S->title, "Undone"));
    }
}

int main(void) {
    c = calloc(1, sizeof *c); agar_init(c);
    spreading(); pitches(); bars(); further(); marks(); doors(); anything();
    printf("note menu: all checks pass\n"); agar_free(c); free(c); return 0;
}
