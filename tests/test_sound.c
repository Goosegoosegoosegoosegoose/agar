// The Sound key: choosing a sound, its settings, and what is kept of it.
#include "../core/window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static struct { int from; uint8_t b[3]; } got[20000]; static int n_got;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; if (cable == AGAR_CABLE_GRID || n_got == 20000) return; got[n_got].from = c->from; memcpy(got[n_got++].b, b, 3); }
static double beat; static bool host;
static void block(uint32_t n) { agar_render(c, n, 48000, 120, beat, host, emit, NULL); if (host) beat += n * 2. / 48000; }
#define S (&c->song)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_sound line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { VAL = 64, PAR = 80, TRK = 96, SOUND = 103, CTL = 112, CLEAR = CTL + 5, CTRL, UNDO = CTL + 9, EUCLID, BIB, PETRI, PREV, NEXT };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); key(k, 0); }
static void reset(int plays) { agar_free(c); agar_init(c); atomic_store(&c->plays, plays); n_got = 0; beat = 0; host = false; block(64); block(64); }
static agar_cell seen[128]; static agar_song shot;
static void look(void) { c->dirty = true; block(64); agar_look(c, &shot); agar_view(c, &shot, seen); }
static int ons(void) { int n = 0; for (int i = 0; i < n_got; i++) n += got[i].b[0] >> 4 == 9 && got[i].b[2]; return n; }
static bool as_new(int t, int sound) { for (int i = 0; i < 7; i++) if (T(t).v[AP_HARMONICS + i] != AGAR_SOUND[sound].normal[i]) return false; return T(t).v[AP_SOUND] == sound; }

// A small instrument with lights: it takes colors, and answers when it is asked for a setting.
static struct { int cc[128], color[8][26], setting[400], sent; } toy; static agar_pads pads;
static void to_toy(void *x, const uint8_t b[3]) {
    (void)x; CHECK(b[0] == 0xB0 && b[1] < 128 && b[2] < 128); toy.cc[b[1]] = b[2]; toy.sent++;
    if (b[1] == 22) toy.color[toy.cc[21]][toy.cc[20]] = b[2];
    if (b[1] != 38 || toy.cc[99] != 2 || toy.cc[98] != 43) return;  // NRPN 299
    int k = toy.cc[6] << 7 | b[2], v = toy.setting[k]; CHECK(k < 280); if (v < 0) return;
    const uint8_t answer[6][2] = {{99, (uint8_t)(k >> 7)}, {98, (uint8_t)(k & 127)}, {6, (uint8_t)(v >> 7)}, {38, (uint8_t)(v & 127)}, {101, 127}, {100, 127}};
    for (int i = 0; i < 6; i++) { const uint8_t m[3] = {0xB0, answer[i][0], answer[i][1]}; CHECK(agar_pads_answer(m)); agar_pads_heard(&pads, m, 1); }
}
static int pads_wrong(int shift, int columns) {  // pads without the color of their note, in fourths from F#1
    static agar_pad_colors want; look(); agar_pads_want(c, &shot, seen, &want); int bad = 0;
    for (int r = 0; r < 8; r++) for (int k = 1; k <= columns; k++) { int n = 30 + 5 * r + k - 1 + shift; bad += toy.color[r][k] != (n >= 0 && n < 128 ? want.note[n] : 7); }
    return bad;
}
static void frames(int n, bool always) { static agar_pad_colors want; for (int i = 0; i < n; i++) { look(); agar_pads_want(c, &shot, seen, &want); if (i % 8 == 0) agar_pads_ask(&pads, 2 + i, always, to_toy, NULL); agar_pads_paint(&pads, &want, to_toy, NULL); } }
static void lights(void) {
    static const int KEYS[] = {200, 201, 202, 227, 253, 246, 247, 0, 19, 36, 37, 38, 100, 119, 136, 137, 138, 272}, IS[] = {0, 0, 12, 5, 28, 0, 0, 0, 48, 5, 7, 7, 0, 48, 5, 7, 7, 200};
    // the Pads key is on the Channel page, once there is such an instrument
    reset(0); tap(PAR + 14); if (S->view != AV_PAGE) tap(PAR + 14); look(); CHECK(!seen[52].color); tap(52); CHECK(!S->pads); atomic_store(&c->pads, 1); look(); CHECK(!strcmp(seen[52].label, "Pads") && seen[52].color % 8 < 4); tap(52); block(64); CHECK(atomic_load(&c->pads) == 2 && S->pads == 2); look(); CHECK(seen[52].color % 8 == 7); tap(52); block(64); CHECK(atomic_load(&c->pads) == 1 && S->pads == 1); tap(EUCLID);
    for (int model = 128; model <= 200; model += 72) {
        int columns = model == 128 ? 16 : 25; memset(&toy, 0, sizeof toy); for (int i = 0; i < 400; i++) toy.setting[i] = -1; for (int i = 0; i < 18; i++) toy.setting[KEYS[i]] = IS[i]; toy.setting[272] = model;
        agar_pads_start(&pads); frames(30, false); CHECK(pads.columns == columns && !pads_wrong(0, columns));
        int before = toy.sent; frames(60, false); CHECK(toy.sent - before < 60 * 6);  // it only repeats itself now and then
        toy.setting[36] = 6; frames(60, false); CHECK(pads_wrong(0, columns) == 0); frames(120, true); CHECK(!pads_wrong(12, columns)); toy.setting[37] = 4; frames(120, true); CHECK(!pads_wrong(9, columns)); toy.setting[36] = 5; toy.setting[37] = 7; frames(120, true); CHECK(!pads_wrong(0, columns));
        CHECK(!agar_pads_apart(&pads)); toy.setting[0] = 1; toy.setting[19] = 24; frames(120, true); CHECK(agar_pads_apart(&pads) && agar_pads_bend(&pads) == 24);
        // a hand position is shown where the grid has it, a track that plays is white
        tap(PETRI); if (S->lights != LIGHTS_POSITION) CHECK(false); frames(20, false); look(); int lit = 0; for (int k = 0; k < 96; k++) { int there = toy.color[7 - k / 16][k % 16 + 1]; CHECK((there == 7) == !(seen[k].color & 7)); lit += there != 7; } CHECK(lit > 4 && lit < 20); tap(EUCLID);
        atomic_fetch_or(&c->sounding[45], 1); frames(5, false); CHECK(toy.color[3][1] == 8 && toy.color[2][6] == 8); atomic_fetch_and(&c->sounding[45], 0); frames(5, false); CHECK(!pads_wrong(0, columns));
        agar_pads_stop(&pads, to_toy, NULL); for (int r = 0; r < 8; r++) for (int k = 1; k <= columns; k++) CHECK(!toy.color[r][k]); before = toy.sent; frames(20, true); CHECK(toy.sent == before);
    }
}

int main(void) {
    c = calloc(1, sizeof *c); agar_init(c);
    // the list: names that fit on a key, settings in range, and every model once
    int models = 0; for (int i = 0; i < AGAR_SOUNDS; i++) { const agar_sound *q = &AGAR_SOUND[i]; CHECK(strlen(q->name) < 11 && q->about[0]); for (int k = 0; k < 7; k++) CHECK(q->normal[k] >= 0 && q->normal[k] <= 100); if (q->model >= 0) { CHECK(!(models >> q->model & 1) && i < AGAR_BROWSER_SOUNDS && q->words[2]); models |= 1 << q->model; } } CHECK(models == 0x1FFFFE3);
    for (int plays = 0; plays < 3; plays++) {
        reset(plays); look(); CHECK(!strcmp(seen[SOUND].label, "Sound") && seen[SOUND].color); tap(SOUND); CHECK(S->view == AV_SOUND && S->plays == plays && (strstr(S->detail, "only sends notes") != NULL) == !plays);
        look(); int there = 0; for (int k = 0; k < 32; k++) there += seen[k].color != 0; CHECK(there == (plays == 2 ? 32 : 23) && seen[0].color % 8 == 7 && !strcmp(seen[0].label, plays == 2 ? "Usual" : "MIDI") && seen[SOUND].color % 8 == 7);
        // every one of them: chosen with its own settings, one Undo, heard only if this Petri has a sound
        for (int k = 0; k < 32; k++) { int u = S->undos, was = T(0).v[AP_SOUND]; n_got = 0; tap(k); if (!agar_sound_here(plays, k)) { CHECK(T(0).v[AP_SOUND] == was); continue; } CHECK(as_new(0, k) && S->undos == u + (k != was) - (u == AGAR_UNDO)); for (int i = 0; i < 40; i++) block(512); CHECK(ons() == (plays > 0));
            look(); int shapes = 0; for (int i = 0; i < 16; i++) shapes += seen[32 + i].color != 0; CHECK(shapes == (k == 31 ? 0 : AGAR_SOUND[k].model < 0 ? 1 : AGAR_SOUND[k].model > 18 ? 5 : 8)); }
        tap(TRK + 2); CHECK(S->cur == 2 && S->view == AV_SOUND && T(2).v[AP_SOUND] == 0 && !strncmp(S->title, "Track 3", 7)); tap(1); CHECK(as_new(2, 1));
        // the settings, their values, back to how they were
        tap(32 + 1); CHECK(S->shape == 1 && strstr(S->detail, "brightness")); tap(VAL + 15); CHECK(T(2).v[AP_TIMBRE] == 100 && !strcmp(S->title, "Timbre 100%")); look(); CHECK(seen[VAL].color && seen[VAL + 15].color % 8 == 7); tap(VAL); CHECK(!T(2).v[AP_TIMBRE]); tap(CLEAR); tap(32 + 1); CHECK(as_new(2, 1)); tap(VAL + 9); tap(CLEAR); tap(VAL + 3); CHECK(as_new(2, 1)); tap(VAL + 9); tap(1); CHECK(as_new(2, 1)); tap(VAL + 9); tap(CLEAR); tap(SOUND); CHECK(!T(2).v[AP_SOUND] && S->view == AV_SOUND);
        tap(10); tap(32); tap(VAL + 4); CHECK(strstr(S->detail, "chord, minor")); tap(20); CHECK(as_new(2, 20)); tap(32 + 4); CHECK(S->shape != 4);
        // Prev and Next go through what is there, round and round
        for (int k = 0, n = plays == 2 ? 32 : 23, first = T(2).v[AP_SOUND]; k < n; k++) { tap(NEXT); CHECK(T(2).v[AP_SOUND] == (first + k + 1) % n); } tap(PREV); CHECK(as_new(2, 19));
        // several tracks
        key(TRK + 2, 1); tap(TRK + 4); key(TRK + 2, 0); tap(5); CHECK(as_new(2, 5) && as_new(4, 5) && !T(3).v[AP_SOUND]); tap(TRK + 2);
        // there and back
        tap(SOUND); CHECK(S->view == AV_STEPS); tap(PETRI); tap(SOUND); CHECK(S->view == AV_SOUND); look(); CHECK(seen[PETRI].color % 8 == 7 && seen[EUCLID].color % 8 != 7); tap(SOUND); CHECK(S->view == AV_KEYS); tap(SOUND); tap(EUCLID); CHECK(S->view == AV_STEPS); tap(PAR + 13); if (S->view != AV_PAGE) tap(PAR + 13); CHECK(S->view == AV_PAGE); tap(SOUND); tap(SOUND); CHECK(S->view == AV_PAGE && S->par == 13); tap(SOUND); tap(PAR + 8); CHECK(S->view == AV_PAGE && S->par == 8); tap(BIB); look(); CHECK(strcmp(seen[SOUND].label, "Sound")); tap(SOUND); CHECK(S->view == AV_ROLL); tap(EUCLID);
        // a game ends
        tap(PETRI); tap(PETRI); tap(64); CHECK(S->learn.mode > LEARN_PAGE); tap(SOUND); CHECK(S->view == AV_SOUND && !S->learn.mode); tap(SOUND); CHECK(S->view == AV_KEYS); tap(EUCLID);
    }
    // it stays with the track: Clear, Copy, another pattern, saving
    reset(1); T(0).v[AP_PULSES] = 4; tap(SOUND); tap(14); tap(32 + 2); tap(VAL + 15); tap(TRK + 1); tap(3); tap(SOUND); tap(CLEAR); tap(TRK); CHECK(T(0).v[AP_SOUND] == 14 && T(0).v[AP_MORPH] == 100 && !T(0).v[AP_PULSES]); tap(UNDO);
    tap(CTRL); tap(CLEAR); tap(TRK); tap(TRK + 1); tap(CLEAR); CHECK(as_new(1, 3) && T(1).v[AP_PULSES] == 4); CHECK(T(0).v[AP_SOUND] == 14);
    static char text[1 << 20]; int n = agar_store(c, text, sizeof text); CHECK(n > 0 && strstr(text, " sound 14 ") && strstr(text, " morph 100 ")); agar_core *old = c; (void)old;
    tap(CTL + 2); tap(3); CHECK(S->sheet == 3 && T(0).v[AP_SOUND] == 14 && T(0).v[AP_MORPH] == 100 && agar_nothing(&S->p)); tap(0); CHECK(S->sheet == 0 && !(S->full[0] >> 3 & 1));
    reset(1); CHECK(agar_restore(c, text, n)); block(64); block(64); CHECK(T(0).v[AP_SOUND] == 14 && T(0).v[AP_MORPH] == 100 && as_new(1, 3) && S->plays == 1);
    // layouts of older songs: 0 was five notes, 1 to 4 are what they were
    for (int i = 0; i < 5; i++) { char song[64]; int m = snprintf(song, sizeof song, "agar 4\ncurrent 0 lights %d\nend\n", i); CHECK(agar_restore(c, song, m)); block(64); CHECK(S->lights == (i ? i - 1 : 0)); m = agar_store(c, text, sizeof text); char want[16]; snprintf(want, sizeof want, "lights %d\n", i ? i : 1); CHECK(m > 0 && strstr(text, want)); }
    // every message says whose it is, also on one channel, with MPE, and for the Petri keys
    reset(1); for (int i = 0; i < 4; i++) { T(i).v[AP_PULSES] = 4 + i; T(i).v[AP_CHANNEL] = 1; T(i).v[AP_SCALE] = 0; T(i).note_count = 1; T(i).notes[0] = (uint8_t)(50 + 5 * i); T(i).mpe = i == 3; } n_got = 0; host = true; for (int i = 0; i < 2000; i++) block(256); host = false; for (int i = 0; i < 100; i++) block(256);
    int notes = 0; for (int i = 0; i < n_got; i++) if (got[i].b[0] >> 4 == 9 || got[i].b[0] >> 4 == 8) { notes++; CHECK(got[i].from == (got[i].b[1] - 50) / 5); } else CHECK(got[i].from == 3 || got[i].b[0] >> 4 == 11); CHECK(notes > 200);
    tap(PETRI); tap(TRK + 5); n_got = 0; key(40, 1); key(40, 0); block(512); CHECK(ons() == 1 && got[0].from == 5);
    // the window: every setting has a knob, and turning one is one Undo
    static agar_window w; static agar_biblion roll; static agar_picture p; agar_biblion_init(&roll); agar_window_init(&w, &roll); tap(SOUND); tap(4);
    for (int size = 0; size < 4; size++) { static const double WIDE[4] = {1180, 820, 600, 380}, HIGH[4] = {700, 1000, 380, 640}; look(); agar_window_show(&w, c, &shot, seen, WIDE[size], HIGH[size], 1); agar_window_draw(&w, c, &p); CHECK(w.page == PAGE_GRID && p.count < AGAR_INKS); int knobs = 0; for (int i = 0; i < w.zones; i++) knobs += w.zone[i].what == 2; bool about = false; for (int i = 0; i < p.count; i++) { const agar_ink *q = &p.ink[i]; about |= !strcmp(q->text, "Track 6: Fold"); if (q->kind == INK_BOX) CHECK(q->x > -3 && q->x + q->w < WIDE[size] + 3 && q->y > -3 && q->y + q->h < HIGH[size] + 3); } printf("%4.0f x %4.0f: %d knobs%s\n", WIDE[size], HIGH[size], knobs, about ? "" : ", no title"); if (!size) CHECK(knobs == 8 && about); }
    look(); agar_window_show(&w, c, &shot, seen, 1180, 700, 1); agar_window_draw(&w, c, &p); int u = S->undos, was = T(5).v[AP_MORPH]; const agar_zone *z = NULL; for (int i = 0; i < w.zones; i++) if (w.zone[i].what == 2 && w.zone[i].index == AP_MORPH) z = &w.zone[i]; CHECK(z); double x = z->x + 10, y = z->y + 10; agar_window_finger(&w, c, AGAR_FINGER_DOWN, 0, x, y, 1); block(64); for (int i = 1; i < 9; i++) { agar_window_finger(&w, c, AGAR_FINGER_MOVE, 0, x, y - i * 10, 1 + i * .01); block(64); } agar_window_finger(&w, c, AGAR_FINGER_UP, 0, x, y - 80, 1.1); block(64); CHECK(T(5).v[AP_MORPH] > was + 10 && S->undos == u + 1 && S->shape == 2); tap(UNDO); CHECK(T(5).v[AP_MORPH] == was);
    lights();
    puts("sound: all checks pass"); agar_free(c); free(c); return 0;
}
