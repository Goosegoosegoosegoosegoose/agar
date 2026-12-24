// The plugin's window without an iPad: every key, knob and button, in every size, and a lot of random fingers.
#include "../core/window.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static agar_window w;
static agar_biblion roll;
static agar_song s;
static agar_cell cells[128];
static agar_picture p;
static double beat, now, wide, high, room[4]; static bool host;
static int on[3][16][128], notes;
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_window line %d: %s   [%s | %s] page %d, %g x %g\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail, w.page, wide, high); exit(1); } } while (0)
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; if (cable == 1) return; if (b[0] >> 4 == 9) { on[cable][b[0] & 15][b[1]]++; notes++; } if (b[0] >> 4 == 8) on[cable][b[0] & 15][b[1]]--; }
static void block(void) { for (int i = 0; i < 6; i++) { agar_render(c, 256, 48000, 120, beat, host, emit, NULL); if (host) beat += 256 / 24000.; } now += 1 / 30.; }
static void frame(void) {
    block(); memset(cells, 0, sizeof cells); agar_look(c, &s); agar_show(c, &s, cells); agar_window_show(&w, c, &s, cells, wide, high, now); agar_window_room(&w, room);
    if (w.page == PAGE_ROLL) { agar_biblion_wait(&roll, c, now); agar_biblion_show(&roll, c, &s, room[2], room[3], now); static agar_mark m[AGAR_SHAPES]; int n = agar_biblion_shapes(&roll, c, m); CHECK(n > 0 && n < AGAR_SHAPES); }
    agar_window_draw(&w, c, &p); CHECK(p.count < AGAR_INKS && p.points < AGAR_INK_POINTS && w.zones < 400);
}
static void fresh(double a, double b) { wide = a; high = b; agar_free(c); agar_init(c); memset(on, 0, sizeof on); beat = now = notes = 0; host = false; memset(&roll, 0, sizeof roll); roll.aligned = true; agar_biblion_init(&roll); agar_window_init(&w, &roll); frame(); frame(); }
static const agar_zone *find(int what, int index) { const agar_zone *z = NULL; for (int i = 0; i < w.zones; i++) if (w.zone[i].what == what && w.zone[i].index == index) z = &w.zone[i]; return z; }
enum { Z_NONE, Z_KEY, Z_KNOB, Z_ROOT, Z_PICK, Z_FACT, Z_SHOW, Z_COLUMN, Z_ROUND, Z_PLOT, Z_LANE, Z_CURVE, Z_HELP, Z_LOOK, Z_PART };
static void finger(int phase, int i, double x, double y) { agar_window_finger(&w, c, phase, i, x, y, now); }
static void touch(int what, int index, int frames) { const agar_zone *z = find(what, index); CHECK(z); double x = z->x + z->w / 2, y = z->y + z->h / 2; finger(AGAR_FINGER_DOWN, 0, x, y); while (frames--) frame(); finger(AGAR_FINGER_UP, 0, x, y); frame(); frame(); }
static void tab(int i) { agar_window_tab(&w, c, i); frame(); frame(); }
static void key(int k) { touch(Z_KEY, k, 1); }
static void facts(int which) { tab(3); touch(Z_LOOK, which, 1); }  // Look up: intervals, degrees
static const double SIZES[][2] = {{872, 519}, {582, 347}, {740, 900}, {1000, 700}, {400, 640}, {1300, 900}, {620, 300}};
#define N_SIZES 7
static const char *STORY[] = {"", "all tracks", "biblion", "petri", "intervals", "degrees", "the map", "a parameter's page", "length", "the note menu"};
static void go(int i) { switch (i) { case 0: break; case 1: tab(1); break; case 2: key(123); break; case 3: key(124); break; case 4: key(124); facts(0); break; case 5: key(124); facts(1); break; case 6: key(124); tab(1); break; case 7: touch(Z_KEY, 80 + 13, 14); break; case 8: key(119); break; default: touch(Z_KEY, 0, 14); } }

// The window shows what the grid shows: a key that is lit there or has a name is here too, and a dark one leaves its place empty.
static void same_as_grid(const char *page) {
    int from = w.page == PAGE_COLUMNS ? 64 : w.page == PAGE_GRID || w.page == PAGE_TRACKS || w.page == PAGE_KEYS || w.page == PAGE_MAP ? 0 : 96;
    for (int k = from; k < 128; k++) if (!!find(Z_KEY, k) != (cells[k].color || cells[k].label[0])) { printf("%s: row %d key %d \"%s\" is not as on the grid\n", page, k / 16 + 1, k % 16 + 1, cells[k].label); CHECK(false); }
    if (w.page == PAGE_COLUMNS) for (int k = 0; k < 64; k++) CHECK(!!find(Z_KEY, k) == (k < T(c->song.cur).v[AP_STEPS]));
    if (w.page == PAGE_GRID) for (int k = 0; k < p.count; k++) CHECK(p.ink[k].kind != INK_ARC || c->song.view == AV_PAGE || c->song.view == AV_MIX);  // no knobs but those of the open page
}
static void every_page(void) {  // each parameter's page and its columns, the other pages, long tracks and picked steps, in every size
    for (int z = 0; z < N_SIZES; z++) {
        for (int i = 0; i < 16; i++) { fresh(SIZES[z][0], SIZES[z][1]); T(0).v[AP_CYCLES] = 3; key(80 + i); CHECK(w.page == PAGE_GRID && c->song.view == AV_PAGE && c->song.par == i); same_as_grid("a parameter"); for (int q = 0; q < w.zones; q++) CHECK(w.zone[q].what != Z_KNOB); key(80 + i); CHECK(w.page == PAGE_COLUMNS && c->song.par == i); same_as_grid("the steps"); touch(Z_KEY, 80 + i, 14); CHECK(w.page == PAGE_GRID); same_as_grid("all tracks"); }
        static const int OTHER[] = {114, 119, 120}; for (int i = 0; i < 3; i++) { fresh(SIZES[z][0], SIZES[z][1]); key(OTHER[i]); CHECK(w.page == PAGE_GRID); same_as_grid("another page"); for (int k = 64; k < 80; k++) CHECK(!cells[k].color); }
        for (int n = 1; n <= 64; n += 9) { fresh(SIZES[z][0], SIZES[z][1]); T(0).v[AP_STEPS] = (int16_t)n; c->dirty = true; frame(); same_as_grid("a long track"); key(118); touch(Z_KEY, n - 1, 1); CHECK(c->song.step == n - 1); same_as_grid("a picked step"); key(80 + 8); same_as_grid("its velocity"); }
    }
}

// The grid's keys that a page shows are where the grid has them, can all be pressed, and nothing sticks out.
static void places(void) {
    static const int WANT[10] = {PAGE_COLUMNS, PAGE_TRACKS, PAGE_ROLL, PAGE_KEYS, PAGE_FACTS, PAGE_FACTS, PAGE_MAP, PAGE_GRID, PAGE_GRID, PAGE_GRID};
    for (int z = 0; z < N_SIZES; z++) for (int i = 0; i < 10; i++) {
        fresh(SIZES[z][0], SIZES[z][1]); go(i); if (w.page != WANT[i]) { printf("page %s\n", STORY[i]); CHECK(false); }
        double each = (wide + 4) / 16; int shown = 0;
        for (int k = 0; k < 128; k++) { const agar_zone *q = find(Z_KEY, k); if (!q) continue; shown++; CHECK(fabs(q->x + 2 - k % 16 * each) < .6 && fabs(q->w - each) < .6 && q->y >= -2.1 && q->y + q->h <= high + 2.1); if (k > 15) { const agar_zone *above = find(Z_KEY, k - 16); if (above) CHECK(q->y >= above->y + above->h - .1); } }
        CHECK(shown > 16); same_as_grid(STORY[i]);
        for (int q = 0; q < p.count; q++) { const agar_ink *k = &p.ink[q]; if (k->kind == INK_LINE) { CHECK(fmin(k->x, k->w) > -4 && fmax(k->x, k->w) < wide + 4 && fmin(k->y, k->h) > -4 && fmax(k->y, k->h) < high + 4); continue; } double r = k->kind == INK_ARC ? k->w : 0; if (k->kind == INK_SHAPE) continue; CHECK(k->x - r > -4 && k->y - r > -4 && k->x + k->w < wide + 4 && k->y + (r ? r : k->h) < high + 4 && !isnan(k->x + k->y + k->w + k->h)); if (k->text[0]) CHECK(k->w > 5 && k->h > 5 && k->size > 9); }
        CHECK(room[2] > 0 && room[3] > high * .4 && room[1] + room[3] < high);
    }
}

// The map, its lists and every level of every exercise, on the keys and on the staff, in every size: the same fields as on the grid, their words in one piece.
static void maps(void) {
    for (int z = 0; z < N_SIZES; z++) for (int i = 0; i < 13 + 7 * 8 * 12 + 6; i++) {
        int which = (i - 13) / 96, mode = i < 13 ? LEARN_LIST : which == 7 ? LEARN_PAGE : which > 4 ? LEARN_GAME + which - 5 : which ? LEARN_NAME + (which - 1) / 2 : LEARN_HEAR, item = i < 13 ? i : which == 7 ? 58 + (i - 13) % 96 : (i - 13) / 12 % 8, level = i < 13 || which == 7 ? 0 : (i - 13) % 12; bool staff = which == 2 || which == 4, leveled = i >= 13 && which < 7; if (leveled && level >= agar_levels(mode, item)) continue;
        fresh(SIZES[z][0], SIZES[z][1]); T(0).v[AP_ROOT] = (int16_t)(i % 12); T(0).v[AP_SCALE] = (int16_t)(1 + i % 2); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(mode, item)); frame(); if (leveled && level) { agar_key(&c->from_screen, 80 + level, 1); frame(); agar_key(&c->from_screen, 80 + level, 0); } if (staff) { agar_key(&c->from_screen, EAR_AGAIN, 1); frame(); agar_key(&c->from_screen, EAR_AGAIN, 0); frame(); CHECK(c->song.learn.staff); } for (int q = 0; q < 24; q++) frame(); CHECK(w.page == PAGE_MAP); if (leveled) CHECK(c->song.learn.level == level + 1); else CHECK(c->song.learn.mode == mode); CHECK(p.count < AGAR_INKS && p.points < AGAR_INK_POINTS && w.zones < 400);
        for (int q = 0; q < p.points; q++) CHECK(p.point[q][0] > -2 && p.point[q][0] < wide + 2 && p.point[q][1] > -2 && p.point[q][1] < high + 2); if (staff && item != ABOUT_RHYTHM) CHECK(p.points > 90);  // a clef at least
        double each = (wide + 4) / 16; for (int k = 0; k < 128; k++) { const agar_zone *q = find(Z_KEY, k); if (q) CHECK(fabs(q->x + 2 - k % 16 * each) < .6 && fabs(q->w - each) < .6 && q->y >= -2.1 && q->y + q->h <= high + 2.1 && q->h > 14); if (k > 15 && q) { const agar_zone *above = find(Z_KEY, k - 16); if (above) CHECK(q->y >= above->y + above->h - .1); } }
        same_as_grid("the map"); for (int q = 0; q < p.count; q++) { const agar_ink *k = &p.ink[q]; if (k->text[0]) CHECK(k->w > 5 && k->h > 5 && k->size > 9 && k->x > -4 && k->y > -4 && k->x + k->w < wide + 4 && k->y + k->h < high + 4); }
        for (int q = 0; q < w.fields; q++) { bool there = i >= 13 && item == ABOUT_RHYTHM; char all[80] = ""; for (int j = 0; j < p.count && !there; j++) { there = !strcmp(p.ink[j].text, w.field[q].name); if (j && p.ink[j].text[0]) { snprintf(all, sizeof all, "%s %s", p.ink[j - 1].text, p.ink[j].text); there |= !strcmp(all, w.field[q].name); } } CHECK(there); }
    }
}

// Every knob reaches both ends and everything between, and one turn is one Undo.
static void knobs(void) {
    for (int par = 0; par < 16; par++) {
        fresh(872, 519); if (par == 15) continue; key(80 + par); key(80 + par); CHECK(w.page == PAGE_COLUMNS && c->song.par == par); static const int8_t OF[16][2] = {{AP_STEPS, AP_LENGTH}, {AP_PULSES, AP_ROTATE}, {AP_DIVISION, -1}, {AP_CYCLES, -1}, {AP_REPEATS, AP_RAMP}, {AP_TIME, AP_PACE}, {AP_VOICING, AP_STYLE}, {AP_RANGE, AP_PHRASE}, {AP_VELOCITY, AP_PROBABILITY}, {AP_SUSTAIN, -1}, {AP_RANDOM, AP_RANDOM_VELOCITY}, {AP_TIMING, AP_DELAY}, {AP_PITCH, -1}, {AP_SCALE, AP_ROOT}, {AP_CHANNEL, -1}, {-1, -1}};
        for (int half = 0; half < 2; half++) {
            int k = OF[par][half]; if (k < 0) continue; const agar_zone *z = find(Z_KNOB, k); CHECK(z && z->w > 44 && z->h > 44); double x = z->x + z->w / 2, y = z->y + z->h / 2; int u = c->song.undos, was = T(0).v[k]; bool seen[600] = {false}; int hi = k == AP_PULSES ? 16 : k == AP_ROTATE ? 15 : AGAR_PARAMS[k].hi, lo = AGAR_PARAMS[k].lo;
            finger(AGAR_FINGER_DOWN, 0, x, y); frame(); CHECK(T(0).v[k] == was);
            for (int q = 0; q <= 700; q++) { finger(AGAR_FINGER_MOVE, 0, x, y - (350 - abs(q - 350)) * 1. ); if (q % 2 == 0) block(); seen[T(0).v[k] + 100] = true; }
            for (int q = 0; q <= 350; q++) { finger(AGAR_FINGER_MOVE, 0, x - q, y); if (q % 2 == 0) block(); seen[T(0).v[k] + 100] = true; } finger(AGAR_FINGER_UP, 0, x, y); frame();
            int missed = 0; for (int v = lo; v <= hi; v++) missed += !seen[v + 100]; if (hi < 256 - 100) CHECK(missed <= (hi - lo > 60 ? (hi - lo) / 4 : 0)); if (T(0).v[k] != was) CHECK(c->song.undos == u + 1); CHECK(!c->knob_open); while (c->song.undos > u) key(121); CHECK(T(0).v[k] == was);
        }
    }
    // one at a time, and a lost finger ends it
    fresh(872, 519); const agar_zone *a = find(Z_KNOB, AP_STEPS), *b = find(Z_KNOB, AP_LENGTH); double ax = a->x + 30, ay = a->y + 40, bx = b->x + 30, by = b->y + 40; finger(AGAR_FINGER_DOWN, 0, ax, ay); finger(AGAR_FINGER_DOWN, 1, bx, by); finger(AGAR_FINGER_MOVE, 1, bx, by - 90); frame(); CHECK(T(0).v[AP_LENGTH] == 8); finger(AGAR_FINGER_UP, 1, bx, by); finger(AGAR_FINGER_MOVE, 0, ax + 50, ay); finger(AGAR_FINGER_CANCEL, 0, ax, ay); frame(); CHECK(T(0).v[AP_STEPS] > 16 && !c->knob_open && c->song.undos == 1);
}

static void euclid(void) {
    fresh(872, 519); int u = c->song.undos; touch(Z_KEY, 1, 1); CHECK(agar_hit(&T(0), 1) && c->song.undos == u + 1); touch(Z_KEY, 1, 1); CHECK(!agar_hit(&T(0), 1));
    // held: the note menu. From there Biblion opens with that step's note picked, and the note itself hasn't changed
    touch(Z_KEY, 3, 14); CHECK(w.page == PAGE_GRID && s.view == AV_NOTE && s.note.step == 3); key(123); CHECK(w.page == PAGE_ROLL && agar_hit(&T(0), 3) && !agar_own(&T(0), 3) && roll.pick == 3); frame(); CHECK(find(Z_PICK, 0));
    touch(Z_PICK, 0, 1); CHECK(agar_own(&T(0), 3) && T(0).lock_notes[3][0].pitch == 62 && roll.pick_pitch == 62); touch(Z_PICK, 0, 1); CHECK(T(0).lock_notes[3][0].pitch == 64); touch(Z_PICK, 1, 1); CHECK(T(0).lock_notes[3][0].pitch == 62); touch(Z_PICK, 3, 1); touch(Z_PICK, 3, 1); CHECK(T(0).lock_notes[3][0].steps == 3); touch(Z_PICK, 2, 1); CHECK(T(0).lock_notes[3][0].steps == 2);
    touch(Z_PICK, 4, 1); CHECK(!agar_hit(&T(0), 3) && roll.pick == -1); for (int k = 0; k < w.zones; k++) CHECK(w.zone[k].what != Z_PICK && w.zone[k].what != Z_KNOB); key(96 + 7); CHECK(!T(0).v[AP_PULSES] && agar_roll_all_drawn(&T(0)));
    // on the roll: a hollow note becomes yours, then is picked, then goes
    fresh(872, 519); key(123); double nx, ny; CHECK(agar_biblion_place(&roll, 3, 60, &nx, &ny)); CHECK(fabs(nx - 3.5 * room[2] / 16) < .5);
    #define ROLL(phase) agar_biblion_finger(&roll, c, phase, 0, nx, ny, now)
    ROLL(AGAR_FINGER_DOWN); ROLL(AGAR_FINGER_UP); frame(); frame(); CHECK(agar_own(&T(0), 3) && agar_hit(&T(0), 3) && roll.pick == 3); ROLL(AGAR_FINGER_DOWN); ROLL(AGAR_FINGER_UP); frame(); frame(); CHECK(!agar_hit(&T(0), 3)); ROLL(AGAR_FINGER_DOWN); ROLL(AGAR_FINGER_UP); frame(); frame(); CHECK(agar_own(&T(0), 3) && roll.pick == 3);
    roll.pick = -1; ROLL(AGAR_FINGER_DOWN); ROLL(AGAR_FINGER_UP); frame(); frame(); CHECK(agar_own(&T(0), 3) && roll.pick == 3);  // yours: the first tap only picks it
    // it shows what the grid shows: Up, Down and Next move it
    key(111); CHECK(agar_biblion_place(&roll, 0, 62, &nx, &ny) && ny > 0); double before = ny; key(127); agar_biblion_place(&roll, 0, 62, &nx, &ny); CHECK(fabs(ny - before + room[3] / 6) < 1 || fabs(before - ny - room[3] / 6) < 1); T(0).v[AP_STEPS] = 32; c->dirty = true; frame(); key(126); CHECK(c->song.window == 1 && agar_biblion_place(&roll, 16, 60, &nx, &ny) && fabs(nx - .5 * room[2] / 16) < .5);
    // the buttons
    const char *names[4]; unsigned lit; CHECK(agar_window_tabs(&w, names, &lit) == 4 && lit == 1); tab(1); agar_window_tabs(&w, names, &lit); CHECK(lit == 2 && roll.loud); tab(0); tab(2); agar_window_tabs(&w, names, &lit); CHECK(lit == 5 && c->song.recording); tab(2); tab(3); agar_window_tabs(&w, names, &lit); CHECK(lit == 9 && T(0).mpe); tab(3); CHECK(!T(0).mpe);
    key(122); CHECK(agar_window_tabs(&w, names, &lit) == 3 && lit == 1); tab(2); CHECK(w.page == PAGE_GRID && c->song.view == AV_PATTERNS); tab(1); CHECK(w.page == PAGE_TRACKS); tab(0); CHECK(w.page == PAGE_COLUMNS);
    // the circle, and the panel: it opens the page of what it shows
    key(80 + 13); touch(Z_ROOT, 2, 1); CHECK(T(0).v[AP_ROOT] == 2); key(80 + 13); CHECK(w.page == PAGE_COLUMNS); const agar_zone *q = find(Z_COLUMN, 13); CHECK(q); finger(AGAR_FINGER_DOWN, 0, q->x + q->w * .6, q->y + q->h - 6); finger(AGAR_FINGER_UP, 0, q->x + q->w * .6, q->y + q->h - 6); frame(); frame(); CHECK(c->song.par == 13 && c->song.view == AV_PAGE);
}

static void petri(void) {
    fresh(872, 519); key(124); const char *names[4]; unsigned lit; CHECK(agar_window_tabs(&w, names, &lit) == 4 && lit == 1);
    // chords: several fingers at once
    int chord[3] = {80 + 5, 80 + 8, 64 + 7}; notes = 0; for (int i = 0; i < 3; i++) { const agar_zone *z = find(Z_KEY, chord[i]); finger(AGAR_FINGER_DOWN, i, z->x + 9, z->y + 9); } frame(); CHECK(notes == 3 && c->voice_count == 3); for (int i = 0; i < 3; i++) finger(AGAR_FINGER_UP, i, 0, 0); frame(); CHECK(!c->voice_count);
    // every interval and degree says something, and can be shown on the keys
    for (int page = 1; page < 3; page++) for (int scale = 0; scale < AGAR_SCALES; scale++) { fresh(872, 519); T(0).v[AP_SCALE] = (int16_t)scale; if (scale == 7) T(0).user_scale = 0x891; T(0).v[AP_ROOT] = (int16_t)(scale % 12); c->dirty = true; key(124); facts(page - 1); for (int i = 0; i < (page == 1 ? AGAR_INTERVALS : 7); i++) { if (!find(Z_FACT, i)) { CHECK(page == 2); continue; } touch(Z_FACT, i, 1); CHECK((page == 1 ? w.interval : w.degree) == i); int shows = -1; for (int k = 0; k < w.zones; k++) if (w.zone[k].what == Z_SHOW) shows = w.zone[k].index; CHECK(shows >= 0); if (page == 1) CHECK(shows == i); touch(Z_SHOW, shows, 1); CHECK(w.page == PAGE_KEYS && c->song.point == shows + 1); tab(3); CHECK(!c->song.point && w.page == PAGE_FACTS); } }
    // Learn: opened on the grid it comes to the front, the keys can still be reached, and closing it gives them back
    fresh(872, 519); touch(Z_KEY, 124, 14); CHECK(w.page == PAGE_MAP && c->song.learn.mode == LEARN_LIST); tab(0); CHECK(w.page == PAGE_KEYS && !c->song.learn.mode); tab(1); CHECK(w.page == PAGE_MAP); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_FIND, 1)); frame(); frame(); CHECK(w.page == PAGE_LEARN); tab(0); CHECK(w.page == PAGE_KEYS && c->song.learn.mode == LEARN_FIND); tab(1); CHECK(w.page == PAGE_LEARN); agar_do(&c->from_screen, AGAR_DO_LEARN, 0); frame(); frame(); CHECK(w.page == PAGE_KEYS || w.page == PAGE_COLUMNS);
}

// Train: its tab, a day with every sort of part, a race, and how it went. In every size.
static void train(void) {
    const char *names[4]; unsigned lit;
    fresh(872, 519); key(124); agar_window_tabs(&w, names, &lit); CHECK(!strcmp(names[1], "Map") && !strcmp(names[2], "Train") && !strcmp(names[3], "Look up"));
    tab(2); agar_window_tabs(&w, names, &lit); CHECK(lit == 4 && w.page == PAGE_MAP && c->song.learn.kind == LIST_TRAIN); tab(1); agar_window_tabs(&w, names, &lit); CHECK(lit == 2 && !c->song.learn.kind); tab(3); agar_window_tabs(&w, names, &lit); CHECK(lit == 8 && w.page == PAGE_FACTS && !c->song.learn.mode); touch(Z_LOOK, 1, 1); CHECK(w.petri == PETRI_DEGREES); tab(0); tab(3); CHECK(w.petri == PETRI_DEGREES);  // it comes back to what it showed
    tab(2); touch(Z_KEY, 16, 1); CHECK(c->song.learn.day == 17 && w.page == PAGE_MAP); agar_window_tabs(&w, names, &lit); CHECK(lit == 4); tab(0); CHECK(w.page == PAGE_KEYS && c->song.learn.day == 17); tab(2); CHECK(w.page == PAGE_MAP && c->song.learn.day == 17); tab(1); CHECK(!c->song.learn.day && !c->song.learn.kind && c->song.learn.mode == LEARN_LIST);  // the day is closed when the map opens
    for (int z = 0; z < N_SIZES; z++) for (int day = 0; day < 81; day += 1 + rand() % 3) {
        fresh(SIZES[z][0], SIZES[z][1]); agar_today(c, 20000); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_DAY, day)); frame(); int parts = c->song.learn.tasks; CHECK(parts > 3);
        for (int i = 0; i < parts; i++) {
            agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PART, i)); frame(); frame(); frame(); const agar_learn *l = &c->song.learn; CHECK(l->task == i && l->day == day + 1); CHECK(p.count < AGAR_INKS && w.zones < 400);
            bool own = agar_exercise(l->mode), bar = !own; int zones = 0, said = 0; for (int q = 0; q < w.zones; q++) zones += w.zone[q].what == Z_PART; for (int q = 0; q < p.count; q++) said += strstr(p.ink[q].text, l->race ? "60 seconds: 0 right" : "Part ") != NULL;
            CHECK(said); CHECK(zones == (bar && !l->race ? parts : 0)); if (own) same_as_grid("a part"); if (w.page == PAGE_LEARN) CHECK(room[1] > 30 && room[3] > high * .4 && room[1] + room[3] < high * .9);
            for (int q = 0; q < p.count; q++) { const agar_ink *k = &p.ink[q]; if (k->text[0]) CHECK(k->w > 5 && k->h > 5 && k->size > 9 && k->x > -4 && k->y > -4 && k->x + k->w < wide + 4 && k->y + k->h < high + 4); }
            if (bar && !l->race) { int to = (i + 2) % parts; touch(Z_PART, to, 1); CHECK(c->song.learn.task == to); }
        }
        for (int i = 0; i < 400 && c->song.learn.day; i++) agar_do(&c->from_screen, c->song.learn.race == RACE_OFF ? AGAR_DO_NEXT : AGAR_DO_LEARN, c->song.learn.race ? AGAR_OPEN(LEARN_PART, 0) : 0), frame(); if (c->song.learn.day) continue;  // a race can't be skipped so quickly
        frame(); bool said = false; for (int q = 0; q < p.count; q++) said |= strstr(p.ink[q].text, " is done. ") != NULL; CHECK(said && c->song.learn.kind == LIST_TRAIN); same_as_grid("Train");
    }
    fresh(872, 519); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_RACE, 0)); frame(); frame(); CHECK(w.page == PAGE_LEARN && room[1] > 30); tab(2); CHECK(!c->song.learn.race && c->song.learn.kind == LIST_TRAIN);
    tab(1); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_FIND, 0)); frame(); frame(); CHECK(room[1] == 0);  // no bar without a day
}

static void mashing(void) {
    for (int round = 0; round < 14; round++) {
        const double *z = SIZES[rand() % N_SIZES]; fresh(z[0], z[1]); bool down[10] = {false}; double x[10] = {0}, y[10] = {0};
        for (int i = 0; i < 4000; i++) {
            int f = rand() % 10; if (!down[f]) { if (rand() % 2 && w.zones) { const agar_zone *q = &w.zone[rand() % w.zones]; x[f] = q->x + q->w / 2; y[f] = q->y + q->h / 2; } else { x[f] = rand() % 1400 - 50; y[f] = rand() % 1000 - 50; } finger(AGAR_FINGER_DOWN, f, x[f], y[f]); down[f] = true; }
            else if (rand() % 3) { x[f] += rand() % 60 - 30; y[f] += rand() % 60 - 30; finger(AGAR_FINGER_MOVE, f, x[f], y[f]); } else { finger(rand() % 9 ? AGAR_FINGER_UP : AGAR_FINGER_CANCEL, f, x[f], y[f]); down[f] = false; }
            if (rand() % 40 == 0) agar_window_tab(&w, c, rand() % 4); if (rand() % 60 == 0) { int k = rand() % 128; agar_key(&c->from_link, k, true); agar_key(&c->from_link, k, false); } if (rand() % 200 == 0) host = !host;
            if (w.page == PAGE_ROLL && rand() % 2) agar_biblion_finger(&roll, c, rand() % 4, rand() % 2, rand() % 900, rand() % 400, now);
            if (rand() % 150 == 0) { z = SIZES[rand() % N_SIZES]; wide = z[0]; high = z[1]; } if (rand() % 3 == 0) frame();
        }
        for (int f = 0; f < 10; f++) if (down[f]) finger(AGAR_FINGER_UP, f, 0, 0); agar_biblion_finger(&roll, c, AGAR_FINGER_CANCEL, 0, 0, 0, now); frame(); frame(); for (int k = 0; k < 128; k++) CHECK(!atomic_load(&c->down[k]));
        CHECK(!c->knob_open || c->roll.one);
    }
}

static void more(void) {
    // Scale and Root without leaving the keys
    fresh(872, 519); key(124); CHECK(w.page == PAGE_KEYS); const agar_zone *z = find(Z_KNOB, AP_ROOT); CHECK(z && find(Z_KNOB, AP_SCALE)); int was = T(0).v[AP_ROOT]; double x = z->x + 30, y = z->y + 40; finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x, y - 40); frame(); finger(AGAR_FINGER_UP, 0, x, y - 40); frame(); CHECK(T(0).v[AP_ROOT] != was && w.page == PAGE_KEYS && c->song.undos == 1);
    touch(Z_KEY, 127, 14); CHECK(c->song.view == AV_PAGE && c->song.par == 13 && c->song.lights == 0); key(124); CHECK(w.page == PAGE_KEYS); key(127); CHECK(c->song.lights == 1);
    // a round, on its picture
    fresh(872, 519); key(83); T(0).v[AP_CYCLES] = 4; c->dirty = true; frame(); touch(Z_ROUND, 2, 1); CHECK(c->song.cycle == 2); z = find(Z_KNOB, AP_REPEATS); CHECK(!z); key(81); key(81); z = find(Z_KNOB, AP_PULSES); x = z->x + 30; y = z->y + 40; finger(AGAR_FINGER_DOWN, 0, x, y); finger(AGAR_FINGER_MOVE, 0, x, y - 60); frame(); finger(AGAR_FINGER_UP, 0, x, y - 60); frame(); CHECK(T(0).v[AP_PULSES] == 7 && T(0).cycle[2][AP_PULSES] > 7 && s.p.t[0].v[AP_PULSES] == T(0).cycle[2][AP_PULSES]);
    // a curve drawn with a finger, in every size of the window
    for (int i = 0; i < N_SIZES; i++) for (int lane = 0; lane < 3; lane++) {
        fresh(SIZES[i][0], SIZES[i][1]); T(0).mpe = 1; T(0).v[AP_SUSTAIN] = 100; touch(Z_KEY, 3, 14); key(123); CHECK(roll.pick == 3); touch(Z_PICK, 5, 1); CHECK(w.page == PAGE_CURVE && !c->song.undos); touch(Z_LANE, lane, 1); CHECK(w.lane == lane);
        z = find(Z_PLOT, 0); CHECK(z && z->w > 300 && z->h > 90); double l = z->x + 9, r = z->x + z->w - 9, top = z->y + 9, low = z->y + z->h - 9; finger(AGAR_FINGER_DOWN, 0, l, low); for (int k = 1; k <= 30; k++) { finger(AGAR_FINGER_MOVE, 0, l + (r - l) * k / 30, low + (top - low) * k / 30); if (k % 5 == 0) frame(); } finger(AGAR_FINGER_UP, 0, r, top); frame(); frame();
        CHECK(agar_own(&T(0), 3) && T(0).lock_notes[3][0].curve && c->song.undos == 1); const agar_curve *q = &c->curves[T(0).lock_notes[3][0].curve]; double half = w.plot_long / 2; agar_point a = agar_curve_at(q, 0), b = agar_curve_at(q, half), e = agar_curve_at(q, w.plot_long);
        double v[3] = {lane == 0 ? a.bend : lane == 1 ? a.press : a.slide, lane == 0 ? b.bend : lane == 1 ? b.press : b.slide, lane == 0 ? e.bend : lane == 1 ? e.press : e.slide}, all = lane ? 127 : 8192 / 12.; CHECK(fabs(v[2] - v[0] - all) < all * .06 && fabs(v[1] - (v[0] + v[2]) / 2) < all * .08);
        for (int k = 0; k < 30; k++) frame(); CHECK(w.curve && !w.ours); touch(Z_CURVE, 0, 1); q = &c->curves[T(0).lock_notes[3][0].curve]; CHECK(!T(0).lock_notes[3][0].curve); touch(Z_CURVE, 2, 1); CHECK(w.page == PAGE_ROLL); (void)q;
        key(121); CHECK(T(0).lock_notes[3][0].curve); key(121); CHECK(!agar_own(&T(0), 3));
    }
}

int main(void) {
    c = calloc(1, sizeof *c); srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 3);
    places(); maps(); every_page(); knobs(); euclid(); petri(); train(); more(); mashing();
    printf("window: all checks pass. A picture is %d KB\n", (int)sizeof p / 1024); agar_free(c); free(c); return 0;
}
