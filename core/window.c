// See window.h.
#include "window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The theme's colors, in the order of AgarPaint in plugin/AgarTheme.h.
enum { T_PAGE, T_PLATE, T_INK, T_SOFT, T_TITLE, T_BORDER, T_LEAF, T_CHOSEN, T_ON_CHOSEN, T_CLAY, T_SEA, T_ALARM };
#define THEME AGAR_THEME
#define WHITE 0xFFFFFFFFu
#define BLACK 0x111111FFu
#define FAINT 0x57504AFFu  // lines that matter less, on the dark plates
#define GAP 4.
#define SLOP 9.
enum { Z_NONE, Z_KEY, Z_KNOB, Z_ROOT, Z_PICK, Z_FACT, Z_SHOW, Z_COLUMN, Z_ROUND, Z_PLOT, Z_LANE, Z_CURVE, Z_HELP, Z_LOOK, Z_PART };
#define HELP_LISTS 200  // Z_HELP: a key of the picture, or which list
enum { KEY_EUCLID = 112 + 10, KEY_BIBLION = 112 + 11, KEY_PETRI = 112 + 12, ROW_PARAMETERS = 80, ROW_TRACKS = 96, ROW_CONTROL = 112 };
enum { PICK_UP, PICK_DOWN, PICK_SHORTER, PICK_LONGER, PICK_REMOVE, PICK_CURVE };
enum { CURVE_FLAT, CURVE_WIDER, CURVE_DONE };

static double limit(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }
static const agar_track *track(const agar_window *w) { return &w->song.p.t[w->song.cur]; }

typedef struct { agar_window *w; agar_picture *p; } pen;
static double day_bar(agar_window *w, pen *d);

// ---------------------------------------------------------------- colors

static uint32_t screen(uint8_t color) {  // like ScreenColor in plugin/AgarViews.m
    uint8_t rgb[3];
    uint32_t v = 0;
    agar_color_rgb(color, rgb);
    for (int i = 0; i < 3; i++) v = v << 8 | (uint32_t)lround((.12 + pow(rgb[i] / 210., .6) * .88) * 255);
    return v << 8 | 0xFF;
}
static uint32_t shade(int hue, int level) { return screen(AGAR_COLOR(hue, level)); }
static bool bright(uint32_t c) { return (c >> 24) * .3 + (c >> 16 & 255) * .59 + (c >> 8 & 255) * .11 > .47 * 255; }
static uint32_t on(uint32_t c) { return bright(c) ? BLACK : WHITE; }
static uint32_t lighter(uint32_t c, double by) {
    uint32_t v = 0;
    for (int i = 24; i > 0; i -= 8) v = v << 8 | (uint32_t)lround((c >> i & 255) + (255 - (c >> i & 255)) * by);
    return v << 8 | 0xFF;
}

// ---------------------------------------------------------------- the parameters, as on row 6

typedef struct { const char *name; int hue, count, param[2]; } column;
static const column COLUMNS[16] = {
    {"Steps", HUE_RHYTHM, 2, {AP_STEPS, AP_LENGTH}}, {"Pulses", HUE_RHYTHM, 2, {AP_PULSES, AP_ROTATE}}, {"Division", HUE_RHYTHM, 2, {AP_DIVISION, AP_DIRECTION}}, {"Cycles", HUE_RHYTHM, 1, {AP_CYCLES}},
    {"Repeats", HUE_RHYTHM, 2, {AP_REPEATS, AP_RAMP}}, {"Time", HUE_RHYTHM, 2, {AP_TIME, AP_PACE}}, {"Voicing", HUE_NOTES, 2, {AP_VOICING, AP_STYLE}}, {"Range", HUE_NOTES, 2, {AP_RANGE, AP_PHRASE}},
    {"Velocity", HUE_FEEL, 2, {AP_VELOCITY, AP_PROBABILITY}}, {"Sustain", HUE_FEEL, 1, {AP_SUSTAIN}}, {"Random", HUE_FEEL, 2, {AP_RANDOM, AP_RANDOM_VELOCITY}}, {"Timing", HUE_FEEL, 2, {AP_TIMING, AP_DELAY}},
    {"Pitch", HUE_NOTES, 1, {AP_PITCH}}, {"Scale", HUE_NOTES, 2, {AP_SCALE, AP_ROOT}}, {"Channel", HUE_OUTPUT, 1, {AP_CHANNEL}}, {"When", HUE_RHYTHM, 2, {AP_ROUNDS, AP_FILL}}};


static uint32_t hue_of(int hue) {  // clear on the dark plates. Some hues are too dark there as they are
    uint32_t c = shade(hue, 7);
    return hue == 11 ? lighter(c, .38) : hue == 12 || hue == 1 || hue == 10 ? lighter(c, .14) : c;
}

// A knob goes through a choice in the order that makes sense: short to long, easy scales first.
static const int8_t LENGTH_ORDER[16] = {14, 13, 12, 11, 10, 9, 0, 1, 2, 3, 4, 5, 6, 7, 15, 8}, TIME_ORDER[12] = {0, 1, 7, 2, 8, 3, 9, 4, 10, 5, 11, 6},
    SCALE_ORDER[AGAR_SCALES] = {1, 2, 3, 8, 9, 10, 16, 11, 12, 13, 14, 15, 17, 18, 4, 5, 6, 0, 7};
static const int8_t *order_of(int param) { return param == AP_LENGTH ? LENGTH_ORDER : param == AP_DIVISION || param == AP_TIME ? TIME_ORDER : param == AP_SCALE ? SCALE_ORDER : NULL; }
static int place_of(int param, int value) {
    const int8_t *order = order_of(param);
    for (int i = 0; order && i <= AGAR_PARAMS[param].hi; i++) if (order[i] == value) return i;
    return value;
}
static void span(const agar_window *w, int param, int *lo, int *hi) {
    *lo = AGAR_PARAMS[param].lo;
    *hi = param == AP_PULSES ? track(w)->v[AP_STEPS] : param == AP_ROTATE ? track(w)->v[AP_STEPS] - 1 : AGAR_PARAMS[param].hi;
}

// ---------------------------------------------------------------- drawing


static agar_ink *ink(pen *d, int kind, double x, double y, double w, double h, uint32_t fill) {
    static agar_ink spare;
    agar_ink *q = d->p->count == AGAR_INKS ? &spare : &d->p->ink[d->p->count++];
    memset(q, 0, sizeof *q);
    q->kind = (uint8_t)kind;
    q->x = (float)x; q->y = (float)y; q->w = (float)w; q->h = (float)h;
    q->fill = fill;
    return q;
}
static agar_ink *box(pen *d, double x, double y, double w, double h, double round, uint32_t fill) {
    agar_ink *q = ink(d, INK_BOX, x, y, w, h, fill);
    q->round = (float)round;
    return q;
}
static agar_ink *edge(agar_ink *q, double line, uint32_t color) { q->line = (float)line; q->edge = color; return q; }
static void line(pen *d, double x, double y, double to_x, double to_y, double wide, uint32_t color) { edge(ink(d, INK_LINE, x, y, to_x, to_y, 0), wide, color); }
static agar_ink *dot(pen *d, double x, double y, double r, uint32_t fill) { return box(d, x - r, y - r, 2 * r, 2 * r, r, fill); }
static agar_ink *text(pen *d, double x, double y, double w, double h, const char *words, int font, double size, uint32_t color) {  // one line, in the middle
    agar_ink *q = ink(d, INK_BOX, x, y, w, h, 0);
    snprintf(q->text, sizeof q->text, "%s", words);
    q->font = (uint8_t)font; q->size = (float)size; q->ink = color; q->align = 1; q->lines = 1;
    return q;
}
static void corner(pen *d, agar_ink *q, double x, double y) {
    if (!q->points) q->first = (int16_t)d->p->points;
    if (d->p->points == AGAR_INK_POINTS) return;
    d->p->point[d->p->points][0] = (float)x;
    d->p->point[d->p->points++][1] = (float)y;
    q->points++;
}
static void zone(pen *d, int what, int index, double x, double y, double w, double h) {
    if (d->w->zones == (int)(sizeof d->w->zone / sizeof *d->w->zone)) return;
    d->w->zone[d->w->zones++] = (agar_zone){(uint8_t)what, (int16_t)index, (float)x, (float)y, (float)w, (float)h};
}

#ifndef AGAR_LETTER
#define AGAR_LETTER .385  // how wide a letter is on average. Some more than the real .35, for words that go to the next line
#endif
static int lines_of(const char *words, double size, double w) {
    int n = (int)ceil(strlen(words) * size * AGAR_LETTER / fmax(w, 10));
    return n < 1 ? 1 : n;
}
static double column_wide(const agar_window *w) { return (w->width + GAP) / 16; }  // from one key to the next

// A key of the grid, exactly as the grid shows it.
static void key(pen *d, int k, double x, double y, double w, double h) {
    const agar_cell *cell = &d->w->cell[k];
    if (!cell->color && !cell->label[0]) return;  // nothing is on it: its place stays empty
    uint32_t c = screen(cell->color);
    double side = fmin(w, h);
    bool all = d->w->page == PAGE_TRACKS && k < ROW_CONTROL, lit = cell->calm % 8 == 7 && k >= (d->w->page == PAGE_KEYS ? ROW_TRACKS : ROW_PARAMETERS) && !all;
    agar_ink *q = box(d, x, y, w, h, fmin(9, side * .17), c);
    if (lit) edge(q, 3, THEME(T_INK));
    uint32_t words = bright(c) ? BLACK : cell->color ? WHITE : 0xB3A798FF;
    bool two = cell->under[0];
    double size = limit(side * .36, 13, 21);
    if (strlen(cell->label) > 5) size = fmin(size, 16);
    if (all && k % 16 == 0 && !cell->label[0]) { char number[4]; snprintf(number, sizeof number, "%d", k / 16 + 1); text(d, x + 2, y, w - 4, h, number, FONT_KEYS, size, words); }
    const char *space = !two && strlen(cell->label) > 7 && w < 90 && h > 26 ? strchr(cell->label, ' ') : NULL;
    if (space) {  // two short words in two lines
        char word[16];
        snprintf(word, sizeof word, "%.*s", (int)(space - cell->label), cell->label);
        text(d, x + 2, y + h * .1, w - 4, h * .42, word, FONT_KEYS, limit(side * .32, 11, 17), words);
        text(d, x + 2, y + h * .5, w - 4, h * .42, space + 1, FONT_KEYS, limit(side * .32, 11, 17), words);
    } else if (cell->label[0]) text(d, x + 2, two ? y + h * .1 : y, w - 4, two ? h * .44 : h, cell->label, FONT_KEYS, size, words);
    if (two) text(d, x + 2, y + h * .5, w - 4, h * .38, cell->under, FONT_KEYS, limit(side * .34, 12, 19), words);
    zone(d, Z_KEY, k, x - GAP / 2, y - GAP / 2, w + GAP, h + GAP);
}
static void keys(pen *d, int first, int rows, double y, double h, int gap_after) {  // rows of the grid, in this height
    double wide = column_wide(d->w), each = (h + GAP - (gap_after ? 6 : 0)) / rows;
    for (int r = 0; r < rows; r++)
        for (int x = 0; x < 16; x++) key(d, first + r * 16 + x, x * wide, y + r * each + (gap_after && r >= gap_after ? 6 : 0), wide - GAP, each - GAP);
}

static void knob(pen *d, int param, uint32_t color, uint32_t rest, uint32_t words, double x, double y, double w, double h) {
    int lo, hi, value = agar_get(track(d->w), param, d->w->song.step);
    char name[32];
    span(d->w, param, &lo, &hi);
    if (param == AP_PULSES) value = (int)limit(value, lo, hi);
    agar_format(param, value, name, sizeof name);
    int at = place_of(param, value);
    double label = limit(h * .2, 14, 19), r = fmin(w * .42, (h - label) * .47), mx = x + w / 2, my = y + label + 3 + r, far = 2.35;
    double spot = -far + 2 * far * (hi > lo ? (at - lo) / (double)(hi - lo) : 0), zero = lo < 0 ? -far + 2 * far * -lo / (hi - lo) : -far;
    text(d, x, y, w, label, param == AP_RANDOM ? "Notes" : param == AP_RANDOM_VELOCITY ? "Velocity" : AGAR_PARAMS[param].name, FONT_HAND, label, words);
    agar_ink *q = edge(ink(d, INK_ARC, mx, my, r - 3, 0, 0), fmax(4, r * .2), rest);
    q->from = (float)-far; q->to = (float)far;
    q = edge(ink(d, INK_ARC, mx, my, r - 3, 0, 0), fmax(4, r * .2), color);
    q->from = (float)fmin(zero, spot - .02); q->to = (float)fmax(zero, spot + .02);
    text(d, mx - r * .74, my - r * .4, r * 1.48, r * .8, name, FONT_BOLD, limit(r * .62, 14, 24), words);
    zone(d, Z_KNOB, param, x, y, w, h);
}

// ---------------------------------------------------------------- the pictures of the parameters, 170 wide and 165 high

typedef struct { pen *d; double x, y, k; } easel;
static void e_box(easel *e, double x, double y, double w, double h, uint32_t fill, uint32_t rim, double wide) { edge(box(e->d, e->x + x * e->k, e->y + y * e->k, w * e->k, h * e->k, 2 * e->k, fill), rim ? wide * e->k : 0, rim); }
static void e_dot(easel *e, double x, double y, double r, uint32_t fill, uint32_t rim, double wide) { edge(dot(e->d, e->x + x * e->k, e->y + y * e->k, r * e->k, fill), rim ? wide * e->k : 0, rim); }
static void e_line(easel *e, double x, double y, double to_x, double to_y, double wide, uint32_t c) { line(e->d, e->x + x * e->k, e->y + y * e->k, e->x + to_x * e->k, e->y + to_y * e->k, wide * e->k, c); }
static uint32_t dim(uint32_t c, double by) { return (c & 0xFFFFFF00) | (uint32_t)lround(255 * by); }

static void picture(pen *d, int which, double x, double y, double w, double h) {
    const agar_window *win = d->w;
    const agar_track *t = track(win);
    double k = fmin(w / 180, h / 172);
    easel me = {d, x + (w - 160 * k) / 2, y + (h - 165 * k) / 2 - 8 * k, k}, *e = &me;
    uint32_t c = hue_of(COLUMNS[which].hue);
    int n = t->v[AP_STEPS], now = win->now, step = win->song.step;
#define V(param) agar_get(t, param, step)
    if (which == 0) {  // a square for every step
        int across = n > 32 ? 8 : n > 16 ? 8 : 4, down = n > 32 ? 8 : 4;
        double s = 134. / fmax(across, down * (across == 8 && down == 4 ? 1 : 1)), size = s * .82;
        for (int i = 0; i < across * down; i++) {
            bool there = i < n, hit = there && agar_hit(t, i);
            e_box(e, 13 + i % across * s, 26 + i / across * s + (across == 8 && down == 4 ? 33 : 0), size, size, i == now ? WHITE : hit ? c : there ? FAINT : 0, there ? c : FAINT, 1.6);
        }
    } else if (which == 1) {  // the hits on a wheel: the shape between them is the rhythm
        e_dot(e, 80, 95, 66, 0, FAINT, 3);
        agar_ink *q = edge(ink(d, INK_SHAPE, 0, 0, 0, 0, dim(c, .32)), 2.5 * k, c);
        for (int i = 0; i < n; i++) if (agar_hit(t, i)) corner(d, q, e->x + (80 + 66 * sin(i * 2 * M_PI / n)) * k, e->y + (95 - 66 * cos(i * 2 * M_PI / n)) * k);
        e_dot(e, 80, 95, 12, 0, c, 2.5);
        double r = limit(150. / n, 3, 9);
        for (int i = 0; i < n; i++) e_dot(e, 80 + 66 * sin(i * 2 * M_PI / n), 95 - 66 * cos(i * 2 * M_PI / n), i == now ? r + 2.5 : agar_hit(t, i) ? r : r * .65, i == now ? WHITE : agar_hit(t, i) ? c : 0x1E1A17FF, c, 2);
    } else if (which == 2) {  // a temple: a column for every step of half a bar
        int m = (int)limit(round(8 / AGAR_DIVISIONS[t->v[AP_DIVISION]]), 1, 24);
        double each = 124. / m, thick = fmin(each * .5, 20);
        agar_ink *q = edge(ink(d, INK_SHAPE, 0, 0, 0, 0, 0), 3 * k, c);
        corner(d, q, e->x + 12 * k, e->y + 52 * k); corner(d, q, e->x + 80 * k, e->y + 18 * k); corner(d, q, e->x + 148 * k, e->y + 52 * k);
        e_box(e, 12, 52, 136, 8, c, 0, 0);
        e_box(e, 12, 164, 136, 8, c, 0, 0);
        for (int i = 0; i < m; i++) {
            double left = 18 + each * (i + .5) - thick / 2;
            e_box(e, left, 66, thick, 92, dim(c, i ? .75 : 1), 0, 0);
            if (m < 13) { e_box(e, left - 3, 60, thick + 6, 6, c, 0, 0); e_box(e, left - 3, 158, thick + 6, 6, c, 0, 0); }
        }
    } else if (which == 4) {
        int m = (int)fmin(V(AP_REPEATS), 23);
        double each = 134. / (m + 1);
        for (int i = 0; i <= m; i++) {
            double high = limit(70 + V(AP_RAMP) * i * 5, 6, 140);
            e_box(e, 13 + i * each, 165 - high, fmin(each * .84, 26), high, dim(c, i ? .6 : 1), 0, 0);
        }
        e_line(e, 8, 168, 152, 168, 3, c);
    } else if (which == 5) {
        double at = 14, gap = limit(AGAR_DIVISIONS[V(AP_TIME)] * 13, 4, 140);
        for (int i = 0; i < 26 && at < 152; i++) {
            e_line(e, at, 40 + fmin(i, 20) * 2, at, 150 - fmin(i, 20) * 2, i ? 3 : 6, dim(c, limit(1 - i * .05, .3, 1)));
            at += gap;
            gap = fmax(gap * (1 + V(AP_PACE) * .04), 3);
        }
        e_line(e, 8, 160, 152, 160, 3, FAINT);
    } else if (which == 6) {
        int voicing = V(AP_VOICING), style = V(AP_STYLE) % 5;
        for (int i = 0; i < 3; i++) e_line(e, 8, 60 + i * 38, 152, 60 + i * 38, 2, FAINT);
        for (int i = 0; i < 4; i++) {
            double high = 142 - i * 24 - (i < abs(voicing) ? voicing * 5. : 0);
            e_dot(e, V(AP_STYLE) < 5 ? 80 + (style ? (i - 1.5) * 8 : 0) : 26 + (style == 2 ? (int[]){0, 2, 1, 3}[i] : i) * 36, limit(high, 26, 172), 12, dim(c, .6 + i * .13), 0, 0);
        }
    } else if (which == 7) {
        double amount = V(AP_RANGE) / 15.;
        amount = (amount < 0 ? -1 : 1) * sqrt(fabs(amount));  // small amounts can be seen too
        e_line(e, 8, 95, 152, 95, 2.5, FAINT);
        for (int i = 0; i < 40; i++) e_line(e, 10 + i * 3.5, 95 - 64 * amount * agar_phrase(t->v[AP_PHRASE], i / 40.), 13.5 + i * 3.5, 95 - 64 * amount * agar_phrase(t->v[AP_PHRASE], fmin((i + 1) / 40., .9999)), 5, c);
    } else if (which == 8) {  // the steps that can be seen on top
        int from = (int)limit(win->song.window, 0, (n - 1) / 16) * 16;
        for (int i = from; i < from + 16 && i < n; i++) {
            double high = agar_get(t, AP_VELOCITY, i) / 127. * 140;
            for (int q = 0; q < win->count; q++) if (win->notes[q].step == i) high = win->notes[q].velocity / 127. * 140;
            for (int q = 0; q < win->heards; q++) if (win->heard[q].step == i && !win->heard[q].done) high = win->heard[q].velocity / 127. * 140;  // with Random
            e_box(e, 11 + (i - from) * 8.7, 168 - high, 6.5, high, i == now ? WHITE : agar_hit(t, i) ? c : FAINT, 0, 0);
        }
        e_line(e, 8, 170, 152, 170, 3, c);
    } else if (which == 9) {
        for (int i = 0; i < 4; i++) {
            e_line(e, 14 + i * 34, 28, 14 + i * 34, 168, 2, FAINT);
            e_box(e, 14 + i * 34, 40 + i * 30, fmin(34. * V(AP_SUSTAIN) / 100 - 2, 150 - i * 34), 16, dim(c, .88), 0, 0);
        }
    } else if (which == 11) {
        for (int i = 0; i < 8; i++) {
            double at = 22 + i % 4 * 36, high = 62 + i / 4 * 68;
            e_line(e, at, high - 24, at, high + 24, 2.5, FAINT);
            e_dot(e, at + (i % 2 ? V(AP_TIMING) * 1.8 : 0) + limit(t->v[AP_DELAY] / 6., -14, 14), high, 9, dim(c, i % 2 ? 1 : .6), 0, 0);
        }
    } else if (which == 12) {  // a lyre with a string for every note of the scale. The ones the track plays are lit
        agar_lesson l;
        int pool[AGAR_POOL], m = agar_pool(t, step, pool);
        agar_teach(&win->song, &l);
        for (int side = 0; side < 2; side++) {
            static const double ARM[8][2] = {{34, 150}, {18, 124}, {11, 98}, {13, 74}, {20, 54}, {30, 36}, {40, 24}, {40, 24}};
            for (int i = 0; i < 6; i++) e_line(e, side ? 160 - ARM[i][0] : ARM[i][0], ARM[i][1], side ? 160 - ARM[i + 1][0] : ARM[i + 1][0], ARM[i + 1][1], 6, c);
        }
        e_line(e, 26, 46, 134, 46, 5, c);
        agar_ink *q = ink(d, INK_SHAPE, 0, 0, 0, 0, c);
        for (int i = 0; i <= 12; i++) corner(d, q, e->x + (34 + 92 * i / 12.) * k, e->y + (150 - 6 * sin(M_PI * i / 12)) * k);
        for (int i = 12; i >= 0; i--) corner(d, q, e->x + (34 + 92 * i / 12.) * k, e->y + (150 + 22 * sin(M_PI * i / 12)) * k);
        for (int i = 0; i < l.count; i++) {
            double at = 80 + (i - (l.count - 1) / 2.) * fmin(10, 78. / l.count);
            bool plays = false;
            for (int q2 = 0; q2 < m; q2++) plays |= mod(pool[q2], 12) == l.note[i].pc;
            e_line(e, at, 48, at, 146, plays ? 4.5 : 2, plays ? c : FAINT);
        }
    } else if (which == 13) {  // the circle of fifths: tap a note to make it the root
        agar_lesson l;
        agar_teach(&win->song, &l);
        e_dot(e, 80, 95, 62, 0, FAINT, 2);
        for (int i = 0; i < 12; i++) {
            int pc = i * 7 % 12;
            const agar_degree *note = agar_find_degree(&l, pc);
            double at = 80 + 62 * sin(i * M_PI / 6), high = 95 - 62 * cos(i * M_PI / 6);
            uint32_t fill = note ? screen(agar_interval_color(note->shortname)) : 0x1E1A17FF;
            e_dot(e, at, high, 15, fill, note && !note->up ? WHITE : FAINT, note && !note->up ? 3.5 : 1.6);
            text(d, e->x + (at - 14) * k, e->y + (high - 10) * k, 28 * k, 20 * k, note ? note->name : AGAR_NOTE_NAMES[pc], FONT_KEYS, fmax(13, 13.5 * k), note ? on(fill) : 0xB3A798FF);
            zone(d, Z_ROOT, pc, e->x + (at - 16) * k, e->y + (high - 16) * k, 32 * k, 32 * k);
        }
    } else if (which == 14) {
        for (int i = 0; i < 16; i++) {
            bool also = t->more_channels >> i & 1, main = i + 1 == t->v[AP_CHANNEL];
            e_dot(e, 20 + i % 4 * 40, 34 + i / 4 * 40, main ? 17 : 13, main ? c : also ? dim(c, .45) : 0, c, main ? 0 : 2);
        }
    } else if (which == 3) {  // a stone for every round. The one that plays is white, one with settings of its own is orange
        int rounds = t->v[AP_CYCLES], across = rounds > 9 ? 4 : rounds > 4 ? 3 : rounds > 1 ? 2 : 1, down = (rounds + across - 1) / across, live = win->round;
        double each = 136. / (across > down ? across : down), left = 80 - each * across / 2, top = 96 - each * down / 2;
        for (int i = 0; i < rounds; i++) {
            double cx = left + (i % across + .5) * each, cy = top + (i / across + .5) * each, r = fmin(each * .42, 34);
            bool own = t->cycle_has[i] != 0, chosen = i == win->song.cycle;
            uint32_t fill = i == live ? WHITE : own ? shade(2, 7) : dim(c, .45);
            char number[4];
            snprintf(number, sizeof number, "%d", i + 1);
            e_dot(e, cx, cy, r, fill, chosen ? WHITE : c, chosen ? 5 : 2);
            text(d, e->x + (cx - r) * k, e->y + (cy - r) * k, 2 * r * k, 2 * r * k, number, FONT_KEYS, fmax(13, r * .8 * k), i == live || own ? BLACK : WHITE);
            zone(d, Z_ROUND, i, e->x + (cx - each / 2) * k, e->y + (cy - each / 2) * k, each * k, each * k);
        }
    } else if (which == 15) {  // a torch for every round it goes by. The burning one plays
        int one, count;
        agar_which_round(V(AP_ROUNDS), &one, &count);
        int across = count > 4 ? 4 : count, down = count > 4 ? 2 : 1, only = V(AP_FILL), live = win->round < 0 ? -1 : (int)(((win->turn % count) + count) % count);
        for (int i = 0; i < count; i++) {
            int row = i / 4, in_row = row ? count - 4 : across;
            double mx = 80 + (i % 4 - (in_row - 1) / 2.) * (across > 1 ? 37 : 0), size = down > 1 ? .5 : across > 2 ? .72 : 1, foot = down > 1 ? 90 + row * 78 : 166;
            bool burns = i == one - 1 && (!only || win->fill == (only == FILL_ONLY));
            uint32_t wood = i == live ? WHITE : dim(c, .6), fire = burns ? shade(2, 7) : 0;
            agar_ink *q = edge(ink(d, INK_SHAPE, 0, 0, 0, 0, wood), 0, 0);  // the handle
            corner(d, q, e->x + (mx - 11 * size) * k, e->y + (foot - 72 * size) * k); corner(d, q, e->x + (mx + 11 * size) * k, e->y + (foot - 72 * size) * k); corner(d, q, e->x + mx * k, e->y + foot * k);
            e_box(e, mx - 16 * size, foot - 82 * size, 32 * size, 9 * size, wood, 0, 0);
            q = edge(ink(d, INK_SHAPE, 0, 0, 0, 0, fire), 2.4 * k, i == one - 1 ? shade(2, 7) : FAINT);  // the flame
            static const double FLAME[8][2] = {{-8, 0}, {-15, -16}, {-10, -30}, {-3, -38}, {1, -54}, {11, -34}, {15, -17}, {8, 0}};
            if (i == one - 1) for (int f = 0; f < 8; f++) corner(d, q, e->x + (mx + FLAME[f][0] * size) * k, e->y + (foot - 84 * size + FLAME[f][1] * size) * k);
        }
    } else {  // how far each step is thrown: up and down the notes, the size of a stone its velocity
        int from = (int)limit(win->song.window, 0, (n - 1) / 16) * 16;
        int64_t turn = win->turn;
        e_line(e, 8, 95, 152, 95, 2.5, FAINT);
        for (int i = from; i < from + 16 && i < n; i++) {
            double far = agar_wild(t, 0, i, turn) * V(AP_RANDOM) / 15, loud = agar_wild(t, 1, i, turn) * V(AP_RANDOM_VELOCITY) / 15, at = 14 + (i - from) * 8.8;
            far = (far < 0 ? -1 : 1) * sqrt(fabs(far));
            e_line(e, at, 95, at, 95 - 62 * far, 2, dim(c, .5));
            e_dot(e, at, 95 - 62 * far, 5 + 3.4 * loud, i == now ? WHITE : agar_hit(t, i) ? c : 0x1E1A17FF, c, 1.6);
        }
    }
#undef V
}

// ---------------------------------------------------------------- Euclid

static void strip(pen *d, int from, double y, double h) {  // 16 steps with their notes, higher ones higher up
    agar_window *w = d->w;
    const agar_track *t = track(w);
    int n = t->v[AP_STEPS], low = 128, high = -1;
    double wide = column_wide(w), tall = limit(h * .27, 14, 24);
    agar_lesson l;
    agar_teach(&w->song, &l);
    for (int i = 0; i < w->count; i++) { low = w->notes[i].pitch < low ? w->notes[i].pitch : low; high = w->notes[i].pitch > high ? w->notes[i].pitch : high; }
    for (int i = 0; i < 16; i++) {
        int step = from + i;
        bool there = step < n, mine = there && agar_hit(t, step) && agar_own(t, step), hit = there && agar_hit(t, step);
        agar_ink *q = box(d, i * wide, y, wide - GAP, h, 9, step == w->now ? shade(0, 7) : there && agar_tied(t, step) ? shade(14, agar_due(t, step, w->turn, w->fill) || w->now < 0 ? 2 : 1) : hit ? shade(agar_changed(t, step) ? HUE_CHANGED : mine ? 2 : 9, agar_due(t, step, w->turn, w->fill) || w->now < 0 ? 3 : 1) : there ? shade(9, 0) : 0x1E1A17FF);
        if (there && step < 64 && w->cell[step].color != w->cell[step].calm) q->fill = dim(screen(w->cell[step].color), .6);  // it answers, like the key on the grid
        if (there && (step == w->song.step || w->song.more_steps >> step & 1)) edge(q, 3, WHITE);
        if (there) zone(d, Z_KEY, step, i * wide - GAP / 2, y - GAP / 2, wide, h + GAP);  // the grid's own key
        if (there && !hit) { char number[4]; snprintf(number, sizeof number, agar_tied(t, step) ? "Tie" : "%d", step + 1); text(d, i * wide, y + h - 21, wide - GAP, 18, number, FONT_HAND, 15, step == w->now ? BLACK : 0x8FB4BCFF); }
    }
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < w->count; i++) {
            const agar_rolled *q = &w->notes[i];
            if (q->step < from || q->step >= from + 16) continue;
            double x = (q->step - from) * wide + 4, top = y + 4 + (h - 8 - tall) * (high - low < 7 ? .5 + ((high + low) / 2. - q->pitch) / 14 : (high - q->pitch) / (double)(high - low));
            double long_ = fmin(q->steps, 16 - (q->step - from)) * wide - 12, first = wide - 12;
            char name[8];
            bool now = q->step == w->now;
            if (!pass) { if (q->steps > 1) box(d, x, top, long_, tall, 6, shade(14, 5)); continue; }
            uint32_t c = shade(q->changed ? HUE_CHANGED : q->made ? 9 : 2, q->rests ? 3 : 7);  // dark: silent this time
            edge(box(d, x, top, first, tall, 6, q->made ? 0x0A1E22FF : c), 2.5, now ? 0x0B6170FF : c);
            agar_spelled(&l, q->pitch, name);
            if (first < 34) name[strcspn(name, "-0123456789")] = 0;
            text(d, x + 2, top, first - 4, tall, name, FONT_BOLD, fmin(tall * .84, 18), q->made ? q->rests ? 0x8FB4BCFF : WHITE : on(c));
        }
}

// ---------------------------------------------------------------- the rows of the open page, with their names, and the panel below

static void sheet_picture(pen *d, double x, double y, double w, double h) {  // the pattern: a row for each track, 16 steps
    double each = fmin(w / 16, h / AGAR_TRACKS);
    x += (w - each * 16) / 2; y += (h - each * AGAR_TRACKS) / 2;
    for (int i = 0; i < AGAR_TRACKS; i++) for (int k = 0; k < 16; k++) {
        const agar_track *t = &d->w->song.p.t[i];
        bool there = k < t->v[AP_STEPS];
        if (there) box(d, x + k * each + .5, y + i * each + .5, each - 1.5, each - 1.5, 2, agar_hit(t, k) ? shade(t->mute ? 0 : 9, t->mute ? 3 : 7) : 0x2E3A3CFF);
    }
}

// The scale: its notes with their distance from the root, the steps between them, and the chord on each.
static void scale_notes(pen *d, double x, double y, double w, double h) {
    agar_lesson l;
    agar_teach(&d->w->song, &l);
    if (!l.count) return;
    int n = l.count + 1, pool[AGAR_POOL], many = agar_pool(track(d->w), d->w->song.step, pool);
    bool chords = l.count == 7 && h > 62;
    double foot = chords ? limit(h * .2, 16, 24) : 0, each = w / n, side = fmin(h - foot - 2, fmin(each * .74, 66)), top = y + (h - foot - side) / 2;
    static const char *const BIG[7] = {"I", "II", "III", "IV", "V", "VI", "VII"}, *const SMALL[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    for (int i = 0; i < n; i++) {
        const agar_degree *q = &l.note[i % l.count];
        uint32_t c = screen(agar_interval_color(q->shortname));
        double left = x + i * each;
        bool plays = false;
        for (int k = 0; k < many; k++) plays |= mod(pool[k], 12) == q->pc;
        edge(box(d, left, top, side, side, 8, c), plays ? 3 : 0, WHITE);  // a white edge: the track plays it
        text(d, left + 2, top + side * .07, side - 4, side * .5, q->name, FONT_BOLD, side * .42, on(c));
        text(d, left + 2, top + side * .55, side - 4, side * .38, i == l.count && !l.note[0].up ? "P8" : q->shortname, FONT_BOLD, fmax(side * .32, 12), on(c));
        if (i + 1 < n && each - side > 9) text(d, left + side, top, each - side, side, q->step == 1 ? "H" : q->step == 2 ? "W" : q->step == 3 ? "W+H" : "..", FONT_HAND, limit(side * .3, 12, 19), 0xD8CFC0FF);
        if (!chords) continue;
        int a = mod(l.note[(i + 2) % 7].up - q->up, 12), b = mod(l.note[(i + 4) % 7].up - q->up, 12);
        char chord[16];
        snprintf(chord, sizeof chord, "%s%s", (a == 3 ? SMALL : BIG)[i % 7], a == 3 && b == 6 ? "\u00B0" : a == 4 && b == 8 ? "+" : "");
        text(d, left, top + side + 2, side, foot, chord, FONT_HAND, foot * .86, 0xF5EAD4FF);
    }
}

// All the room that is left is for the one thing the page is about: its picture, what it is set to, and what it does.
static void panel(pen *d, double y, double h, bool turning) {
    agar_window *w = d->w;
    int view = w->song.view, par = w->song.par;
    bool alone = w->song.step >= 0 && view == AV_STEPS && COLUMNS[par].param[0] != AP_PITCH && AGAR_PARAMS[COLUMNS[par].param[0]].lock < 0;  // a picked step can't have this one
    bool one = !alone && (view == AV_STEPS || view == AV_MIX || view == AV_PAGE), scale = (view == AV_PAGE || view == AV_STEPS) && par == 13;
    int hue = one ? COLUMNS[par].hue : view == AV_PATTERNS ? 15 : view == AV_SOUND ? 13 : HUE_RHYTHM;
    double wide = w->width, x = 14, in = h - 12;
    char title[96], about[260];
    if (h < 44) return;
    agar_about(&w->song, title, about);
    edge(box(d, 1.5, y + 1.5, wide - 3, h - 3, 12, shade(hue, 0)), 3, shade(hue, 4));
    if (one) zone(d, Z_COLUMN, par, 0, y, wide, h);
    if (wide > 540 && h > 84 && (one || view == AV_PATTERNS || view == AV_LENGTH)) {
        double side = fmin(in * 1.04, wide * (scale ? .3 : .24));
        if (view == AV_PATTERNS) { side = fmin(in * 1.8, wide * .34); sheet_picture(d, x, y + 10, side, h - 20); }
        else picture(d, one ? par : 0, x - 4, y + 6, side, in);
        x += side + 14;
    }
    double right = wide - 16;
    if (turning && one) {  // its knobs: every value there is, and the second function
        const column *c = &COLUMNS[par];
        double each = limit(h * .8, 66, 118), high = fmin(in, each * 1.16);
        for (int i = 0; i < c->count && right - x > each + 200; i++) { right -= each; knob(d, c->param[c->count - 1 - i], hue_of(c->hue), FAINT, 0xF5EAD4FF, right, y + (h - high) / 2, each, high); }
        right -= 10;
    }
    if (view == AV_SOUND) {  // every setting of the sound
        int sound = track(w)->v[AP_SOUND], many = 0;
        for (int i = 0; i < AGAR_SETTINGS; i++) many += agar_shape_here(sound, i);
        double each = limit(fmin((wide - 30) * .66 / (many ? many : 1), h * .8), 0, 112), high = fmin(in, each * 1.16);
        for (int i = AGAR_SETTINGS - 1; i >= 0 && each > 58; i--) {
            if (!agar_shape_here(sound, i)) continue;
            right -= each;
            knob(d, AP_HARMONICS + i, hue_of(13), FAINT, 0xF5EAD4FF, right, y + (h - high) / 2, each, high);
        }
        right -= 10;
    }
    double room = right - x, big = limit(h * .17, 17, 30), small = limit(h * .125, 14, 21), notes = scale ? limit(h - 24 - big * 1.3 - small * 1.4, 0, 112) : 0;
    if (scale && (notes < 36 || room < 300)) notes = 0;
    while (small > 12 && big * 1.3 + lines_of(about, small, room) * small * 1.22 > in - 6 - notes) small -= .5;
    double words = lines_of(about, small, room) * small * 1.22, all = big * 1.3 + 2 + words + (notes ? notes + 8 : 0);
    bool both = all <= in + 2;
    double top = y + (both ? (h - all) / 2 : (h - big * 1.3) / 2);
    text(d, x, top, room, big * 1.3, title, FONT_BOLD, big, 0xFDF7EAFF)->align = 0;
    if (!both) return;
    agar_ink *q = text(d, x, top + big * 1.3 + 2, room, words, about, FONT_HAND, small, 0xE6DAC4FF);
    q->align = 0; q->lines = 0;
    if (notes) scale_notes(d, x, top + big * 1.3 + 10 + words, room, notes);
}

// Rows 1 to 5 of the grid, those that have something on them, each block of keys with its name above it. Returns where they end.
static double named_rows(pen *d, double room, double least) {
    agar_window *w = d->w;
    agar_help_item list[AGAR_HELP];
    char title[40], values[64];
    int items = agar_help(&w->song, list, title), shown = 0, heads = 0, first, second;
    bool steps = w->song.view == AV_STEPS, has[5] = {false}, named[5] = {false};
    int bars = (track(w)->v[AP_STEPS] - 1) / 16 + 1;
    for (int r = 0; r < 5; r++) {
        for (int x = 0; x < 16; x++) has[r] |= w->cell[r * 16 + x].calm || w->cell[r * 16 + x].label[0];
        if (steps && r < 4) has[r] = r < bars;
        for (int i = 0; i < items && has[r]; i++) named[r] |= list[i].row == r + 1 && (!steps || r == 4);
        shown += has[r];
        heads += named[r];
    }
    if (!shown) return 0;
    double head = w->height < 420 ? 15 : 19, each = (room - least - heads * head) / shown, most = steps ? fmax(130, w->height * .22) : fmax(46, column_wide(w) * (shown < 4 ? 1 : .8));
    each = fmax(each, fmin(30, (room - heads * head) / shown));  // keys that can be hit come before the panel
    each = fmin(each, most);
    double low = steps && has[4] ? fmin(each, fmax(46, column_wide(w) * .8)) : each;  // under the steps, the values are no higher than on the other pages
    if (steps && has[4]) each = fmin((room - least - heads * head - low) / bars, most);
    agar_key_params(w->song.par, &first, &second);
    int now = w->song.latch == LATCH_CTRL && second >= 0 && w->song.view != AV_NOTE ? second : first;
    if (w->song.view != AV_NOTE && w->song.step >= 0) snprintf(values, sizeof values, "%s of %s", AGAR_PARAMS[now].name, w->song.more_steps & (w->song.more_steps - 1) ? "the picked steps" : "the picked step");
    else if (w->song.view == AV_MIX) snprintf(values, sizeof values, "%s of track %d", AGAR_PARAMS[now].name, w->song.cur + 1);
    else snprintf(values, sizeof values, "%s", AGAR_PARAMS[now].name);
    if (w->song.view == AV_SOUND) {
        const char *is = agar_shape_words(track(w)->v[AP_SOUND], w->song.shape);
        snprintf(values, sizeof values, "%s: %s", AGAR_PARAMS[AP_HARMONICS + w->song.shape].name, is && !strcmp(is, "chord") ? agar_chord_name(track(w)->v[AP_HARMONICS]) : is ? is : "");
    }
    double y = 0;
    for (int r = 0; r < 5; r++) {
        if (!has[r]) continue;
        if (named[r]) {
            for (int i = 0; i < items; i++) {
                if (list[i].row != r + 1) continue;
                double left = (list[i].from - 1) * column_wide(w), wide = (list[i].to - list[i].from + 1) * column_wide(w) - GAP;
                const char *name = list[i].common || (w->song.view == AV_SOUND && r == 4) ? values : list[i].name;
                if (strlen(name) * head * .4 > wide * 1.15) continue;  // no room for its name. Its keys have theirs
                text(d, left + 2, y, wide - 2, head, name, FONT_BOLD, head * .84, THEME(T_TITLE))->align = 0;
            }
            y += head;
        }
        if (steps && r < 4) strip(d, r * 16, y, each - GAP);
        else keys(d, r * 16, 1, y, low - GAP, 0);
        y += steps && r < 4 ? each : low;
    }
    return y;
}

// ---------------------------------------------------------------- the strip of the scale, and the facts

static void scale_strip(pen *d, double y, double h) {
    agar_lesson l;
    agar_teach(&d->w->song, &l);
    int n = l.count + 1;
    double wide = fmin(fmax(d->w->width * .095, 62), 92);  // Scale and Root are here as well, or you would have to leave the keys for them
    knob(d, AP_SCALE, hue_of(HUE_NOTES), 0x8A7A68FF, THEME(T_INK), 0, y, wide - 4, h);
    knob(d, AP_ROOT, hue_of(HUE_NOTES), 0x8A7A68FF, THEME(T_INK), wide, y, wide - 4, h);
    double left = 2 * wide + 4, each = (d->w->width - left) / n, side = fmin(h - 4, fmin(each * .66, 76));
    for (int i = 0; i < n && l.count; i++) {
        const agar_degree *q = &l.note[i % l.count];
        uint32_t c = screen(agar_interval_color(q->shortname));
        double x = left + i * each + (each - side) / 2;
        box(d, x, y + (h - side) / 2, side, side, 9, c);
        text(d, x + 2, y + (h - side) / 2 + side * .08, side - 4, side * .48, q->name, FONT_BOLD, side * .42, on(c));
        text(d, x + 2, y + (h - side) / 2 + side * .54, side - 4, side * .38, i == l.count && !l.note[0].up ? "P8" : q->shortname, FONT_BOLD, fmax(side * .32, 13), on(c));
        if (i + 1 < n && each - side > 9) text(d, x + side, y, each - side, h, q->step == 1 ? "H" : q->step == 2 ? "W" : q->step == 3 ? "W+H" : "..", FONT_HAND, limit(h * .26, 14, 21), THEME(T_INK));
    }
}

static const char *const DEGREES[7][3] = {
    {"Tonic", "Home. Everything comes back here.", "Rest"}, {"Supertonic", "One step above home. Its chord likes to go to the dominant.", "Moving"},
    {"Mediant", "Halfway from home to the dominant. It decides major or minor.", "Color"}, {"Subdominant", "As far below home as the dominant is above it. It leads away from home.", "Moving"},
    {"Dominant", "The strongest partner of home, and it pulls back to it.", "Tension"}, {"Submediant", "In major, home of the relative minor.", "Color"}, {"Leading tone", "A half step under home. It pulls up.", "Tension"}};

static void fact_line(pen *d, double x, double *y, double w, double each, const char *name, const char *is) {
    line(d, x, *y, x + w, *y, 1.4, THEME(T_BORDER));
    text(d, x, *y + 1, fmin(w * .24, 96), each - 2, name, FONT_HAND, limit(each * .66, 14, 19), THEME(T_SOFT))->align = 0;
    text(d, x + fmin(w * .24, 96) + 6, *y + 1, w - fmin(w * .24, 96) - 6, each - 2, is, FONT_HAND, limit(each * .68, 14, 20), THEME(T_INK))->align = 0;
    *y += each;
}

static int fact_of(const agar_degree *n) {  // its number in AGAR_FACTS
    for (int i = 0; i < AGAR_INTERVALS; i++) if (!strcmp(AGAR_FACTS[i].shortname, n->shortname)) return i;
    for (int i = 0; i < AGAR_INTERVALS; i++) if (AGAR_FACTS[i].up == n->up) return i;
    return 0;
}

static void lower(pen *d, int inks, int points, int zones, double by) {  // everything that was drawn since, further down
    for (int i = inks; i < d->p->count; i++) { d->p->ink[i].y += (float)by; if (d->p->ink[i].kind == INK_LINE) d->p->ink[i].h += (float)by; }
    for (int i = points; i < d->p->points; i++) d->p->point[i][1] += (float)by;
    for (int i = zones; i < d->w->zones; i++) d->w->zone[i].y += (float)by;
}

static double look_switch(pen *d) {  // Look up: intervals or degrees
    agar_window *w = d->w;
    double high = limit(w->height * .062, 28, 44), wide = limit(w->width * .24, 100, 190);
    for (int i = 0; i < 2; i++) {
        bool on_ = (w->petri == PETRI_DEGREES) == i;
        edge(ink(d, INK_PAPER, 1 + i * (wide + 6), 1, wide, high - 2, THEME(on_ ? T_CHOSEN : T_PLATE)), 2, THEME(T_INK));
        text(d, 5 + i * (wide + 6), 1, wide - 8, high - 2, i ? "Degrees" : "Intervals", FONT_GREEK, limit(high * .44, 14, 19), THEME(on_ ? T_ON_CHOSEN : T_INK));
        zone(d, Z_LOOK, i, i * (wide + 6), 0, wide + 6, high + 3);
    }
    return high + 6;
}

static void facts(pen *d, double h) {
    agar_window *w = d->w;
    bool degrees = w->petri == PETRI_DEGREES;
    agar_lesson l;
    agar_teach(&w->song, &l);
    int count = degrees ? l.count == 7 ? 7 : 0 : AGAR_INTERVALS, across = degrees ? 2 : 3, down = degrees ? 4 : 5, now = degrees ? w->degree : w->interval;
    double left = count ? w->width * .48 : 0, each = (left + 6) / across, high = (h + 6) / down;
    char line_[120], root[8], name[16];
    agar_spell_fact(&l, 0, root);
    for (int i = 0; i < count; i++) {
        const agar_degree *n = degrees ? &l.note[i] : NULL;
        for (int k = 0; !degrees && k < l.count; k++) if (!strcmp(l.note[k].shortname, AGAR_FACTS[i].shortname)) n = &l.note[k];
        if (!degrees && i == AGAR_INTERVALS - 1 && l.count && !l.note[0].up) n = &l.note[0];
        uint32_t c = n ? screen(agar_interval_color(n->shortname)) : 0x1E1A17FF, words = n ? on(c) : 0xD8CFC0FF;
        double x = i % across * each, y = i / across * high;
        edge(box(d, x + 2, y + 2, each - 10, high - 10, 11, c), i == now ? 4 : 2, i == now ? THEME(T_TITLE) : THEME(T_INK));
        if (degrees) snprintf(line_, sizeof line_, "%d  %s", i + 1, n->name); else { agar_spell_fact(&l, i, name); snprintf(line_, sizeof line_, "%s   %s", AGAR_FACTS[i].shortname, name); }
        text(d, x + 8, y + high * .06, each - 22, high * .46, line_, FONT_BOLD, limit(high * .36, 16, 28), words);
        text(d, x + 6, y + high * .46, each - 18, high * .32, degrees ? i == 6 && !strcmp(n->shortname, "m7") ? "Subtonic" : DEGREES[i][0] : AGAR_FACTS[i].name, FONT_HAND, limit(high * .26, 14, 20), words);
        zone(d, Z_FACT, i, x, y, each, high);
    }
    double x = left + (count ? 10 : 0) + 2, wide = w->width - x - 2, y = 10, tall = limit(h * .13, 34, 50), row = limit(fmin(h * .083, (h - tall - 24) / 9.35), 14, 34);
    edge(ink(d, INK_PAPER, x, 1, wide, h - 2, THEME(T_PLATE)), 2, THEME(T_INK));
    x += 14; wide -= 28;
#define TITLE(words) do { text(d, x, y, wide, row * 1.25, words, FONT_BOLD, limit(h * .085, 20, 34), THEME(T_TITLE))->align = 0; y += row * 1.3; } while (0)
#define ABOUT(words) do { agar_ink *q = text(d, x, y, wide, row * 1.9, words, FONT_HAND, limit(h * .057, 15, 22), THEME(T_INK)); q->align = 0; q->lines = 0; y += row * 2; } while (0)
    if (!count) {
        TITLE("No degrees here");
        snprintf(line_, sizeof line_, "Degrees need a scale with seven notes. %s has %d. Choose another one in Euclid, under Scale.", l.title, l.count);
        ABOUT(line_);
        return;
    }
    if (!degrees) {
        const agar_fact *f = &AGAR_FACTS[now];
        agar_spell_fact(&l, now, name);
        snprintf(line_, sizeof line_, "%s   %s", f->shortname, f->name);
        TITLE(line_);
        ABOUT(f->about);
        char from[16];
        snprintf(from, sizeof from, "From %s", root);
        snprintf(line_, sizeof line_, "%s to %s, %d half step%s", root, name, f->up, f->up == 1 ? "" : "s");
        fact_line(d, x, &y, wide, row, from, line_);
        fact_line(d, x, &y, wide, row, "Degree", f->number);
        fact_line(d, x, &y, wide, row, "On the grid", f->shape);
        fact_line(d, x, &y, wide, row, "Sound", f->sound);
        fact_line(d, x, &y, wide, row, "Job", f->job);
        fact_line(d, x, &y, wide, row, "Turned over", f->turned);
    } else {
        static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"}, *const SMALL[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
        const agar_degree *n = &l.note[now], *third = &l.note[(now + 2) % 7], *fifth = &l.note[(now + 4) % 7];
        int a = mod(third->up - n->up, 12), b = mod(fifth->up - n->up, 12);
        bool sub = now == 6 && !strcmp(n->shortname, "m7");
        const char *kind = a == 4 ? b == 8 ? "augmented" : b == 6 ? "major, flat 5th" : "major" : a == 3 ? b == 6 ? "diminished" : "minor" : "neither major nor minor";
        snprintf(line_, sizeof line_, "%d   %s", now + 1, sub ? "Subtonic" : DEGREES[now][0]);
        TITLE(line_);
        ABOUT(sub ? "A whole step under home, so it pulls less than a leading tone." : DEGREES[now][1]);
        snprintf(line_, sizeof line_, "%s, the %s of %s", n->name, now ? n->longname : "root", root);
        fact_line(d, x, &y, wide, row, "Note", line_);
        snprintf(line_, sizeof line_, "%s%s   %s %s", (a == 3 ? SMALL : ROMAN)[now], a == 3 && b == 6 ? "o" : a == 4 && b == 8 ? "+" : "", n->name, kind);
        fact_line(d, x, &y, wide, row, "Chord", line_);
        snprintf(line_, sizeof line_, "%s  %s  %s", n->name, third->name, fifth->name);
        fact_line(d, x, &y, wide, row, "Its notes", line_);
        fact_line(d, x, &y, wide, row, "Feels like", sub ? "Moving" : DEGREES[now][2]);
    }
    ink(d, INK_PAPER, x, h - tall - 9, wide, tall, THEME(T_CHOSEN))->edge = THEME(T_INK);
    text(d, x + 8, h - tall - 9, wide - 16, tall, "Show me on the keys", FONT_GREEK, limit(tall * .38, 14, 19), THEME(T_ON_CHOSEN));
    zone(d, Z_SHOW, degrees ? fact_of(&l.note[now]) : now, x, h - tall - 9, wide, tall);
}

// ---------------------------------------------------------------- below the roll

static const agar_rolled *picked(const agar_window *w) {
    for (int i = 0; w->roll && i < w->count; i++) if (w->notes[i].step == w->roll->pick && w->notes[i].pitch == w->roll->pick_pitch) return &w->notes[i];
    return NULL;
}

static void below_roll(pen *d, double y, double h) {  // the picked note and what can be done with it, or what the colors mean
    agar_window *w = d->w;
    static const char *const NAMES[6] = {"Higher", "Lower", "Shorter", "Longer", "Remove", "Curve"};
    const agar_rolled *q = picked(w);
    double wide = w->width - 2;
    char words[160], name[8];
    int made = 0, count = q ? track(w)->mpe ? 6 : 5 : 0;
    for (int i = 0; i < w->count; i++) made += w->notes[i].made;
    if (q) {
        agar_lesson l;
        agar_teach(&w->song, &l);
        const agar_degree *n = agar_find_degree(&l, q->pitch % 12);
        agar_spelled(&l, q->pitch, name);
        snprintf(words, sizeof words, "Step %d: %s%s%s, velocity %d. %s", q->step + 1, name, n ? ", " : "", n ? n->shortname : "", q->velocity, q->made ? "From Euclid" : "Yours");
    } else if (made) {
        snprintf(words, sizeof words, "Orange notes are yours, light blue ones come from Euclid. Tap a light blue one and it is yours.");
    } else {
        snprintf(words, sizeof words, "%s", w->count ? "All of these notes are yours." : "Tap a key to draw a note.");
    }
    edge(ink(d, INK_PAPER, 1, y + 1, wide, h - 2, THEME(T_PLATE)), 2, THEME(T_INK));
    double button = fmin(count ? wide * (wide < 560 ? .7 : .62) / count : 0, 104), left = wide - 8 - count * button, tall = limit(h - 14, 24, 48), size = limit(h * .34, 14, 20);
    while (size > 11 && lines_of(words, size, left - 20) * size * 1.2 > h - 8) size -= .5;
    double high = lines_of(words, size, left - 20) * size * 1.2;
    agar_ink *t = text(d, 14, y + (h - high) / 2, left - 20, high, words, FONT_HAND, size, THEME(T_INK));
    t->align = 0; t->lines = 0;
    for (int i = 0; i < count; i++) {
        double at = left + i * button;
        edge(ink(d, INK_PAPER, at, y + (h - tall) / 2, button - 6, tall, THEME(T_PAGE)), 2, THEME(T_INK));
        text(d, at + 4, y + (h - tall) / 2, button - 14, tall, NAMES[i], FONT_HAND, limit(tall * .44, 13, 19), THEME(T_INK));
        zone(d, Z_PICK, i, at - 1, y, button, h);
    }
}

// ---------------------------------------------------------------- the curve of one note

static const struct { const char *name, *about; int hue; } LANES[3] = {{"Bend", "Up and down around the note", 9}, {"Pressure", "How hard the finger presses", 1}, {"Slide", "Where the finger is on the key", 6}};
static const double REACH[3] = {8192 / 24., 8192 / 4., 8192};  // of the bend: 2, 12 and 48 half steps on a synth that is set the usual way
static const char *const REACHES[3] = {"2", "12", "48"};

static double lane_share(const agar_window *w, int lane, const agar_point *p) {  // 0 at the bottom, 1 on top
    if (lane) return (lane == 1 ? p->press : p->slide) / 127.;
    return limit(.5 + (p->bend - 8192) / REACH[w->zoom] / 2, 0, 1);
}
static float lane_value(const agar_window *w, double share) {
    share = limit(share, 0, 1);
    return (float)(w->lane ? share * 127 : limit(8192 + (share - .5) * 2 * REACH[w->zoom], 0, 16383));
}

static const agar_curve *curve_now(const agar_window *w, const agar_core *c) {
    static const agar_curve none = {0};
    const agar_rolled *q = picked(w);
    return w->ours ? &w->drawn : q && q->curve ? &c->curves[q->curve] : &none;
}

static void curve_plot(pen *d, const agar_core *c, double h) {
    agar_window *w = d->w;
    const agar_rolled *q = picked(w);
    double chip = limit(h * .13, 34, 50), x = 1.5, y = chip + 8, wide = w->width - 3, high = h - y - 1.5;
    if (!q) return;
    double len = AGAR_DIVISIONS[track(w)->v[AP_DIVISION]], each = fmin((w->width + 6) / 3, 190);
    for (int i = 0; i < 3; i++) {
        uint32_t color = shade(LANES[i].hue, i == w->lane ? 7 : 3);
        edge(box(d, i * each, 0, each - 6, chip, 9, color), i == w->lane ? 3 : 0, THEME(T_INK));
        text(d, i * each + 6, 0, each - 18, chip, LANES[i].name, FONT_BOLD, limit(chip * .48, 15, 22), on(color));
        zone(d, Z_LANE, i, i * each, 0, each, chip + 6);
    }
    if (w->width - 3 * each > 190) text(d, 3 * each + 6, 0, w->width - 3 * each - 6, chip, LANES[w->lane].about, FONT_HAND, 18, THEME(T_INK))->align = 0;
    box(d, x, y, wide, high, 10, 0x141818FF);
    w->plot[0] = x + 8; w->plot[1] = y + 8; w->plot[2] = wide - 16; w->plot[3] = high - 16;
    w->plot_long = fmax(q->length * len, .25);
    zone(d, Z_PLOT, 0, x, y, wide, high);
    double left = w->plot[0], top = w->plot[1], right = left + w->plot[2], bottom = top + w->plot[3];
    for (int i = 0; i * len <= w->plot_long + 1e-6; i++) {
        double at = left + i * len / w->plot_long * w->plot[2];
        line(d, at, top, at, bottom, i % 4 ? 1 : 2, 0x57504AFF);
    }
    for (int i = 0; i <= 4; i++) line(d, left, top + i * w->plot[3] / 4, right, top + i * w->plot[3] / 4, !w->lane && i == 2 ? 2.5 : 1, !w->lane && i == 2 ? 0xB3A798FF : 0x3A3531FF);
    const agar_curve *is = curve_now(w, c);
    int points = is->count > AGAR_POINTS ? AGAR_POINTS : is->count;
    for (int pass = 0; pass < 2; pass++) for (int lane = 0; lane < 3; lane++) {
        if ((lane == w->lane) != pass) continue;
        uint32_t color = pass ? hue_of(LANES[lane].hue) : dim(hue_of(LANES[lane].hue), .35);
        agar_point last = agar_curve_at(is, 0);
        double from_x = left, from_y = bottom - lane_share(w, lane, &last) * w->plot[3];
        for (int i = 1; i <= points; i++) {  // and on to the end of the note
            bool end = i == points || is->p[i].at / 48. > w->plot_long;
            agar_point p = end ? agar_curve_at(is, w->plot_long) : is->p[i];
            double to_x = end ? right : left + is->p[i].at / 48. / w->plot_long * w->plot[2], to_y = bottom - lane_share(w, lane, &p) * w->plot[3];
            line(d, from_x, from_y, to_x, to_y, pass ? 5 : 2.5, color);
            from_x = to_x; from_y = to_y;
            if (end) break;
        }
        if (!points) line(d, left, from_y, right, from_y, pass ? 5 : 2.5, color);
    }
    char far[24];
    if (!w->lane) { snprintf(far, sizeof far, "+%s", REACHES[w->zoom]); text(d, right - 48, top, 44, 22, far, FONT_KEYS, 15, 0xF5EAD4FF)->align = 2; snprintf(far, sizeof far, "-%s", REACHES[w->zoom]); text(d, right - 48, bottom - 22, 44, 22, far, FONT_KEYS, 15, 0xF5EAD4FF)->align = 2; }
}

static void below_curve(pen *d, double y, double h) {
    static const char *const NAMES[3] = {"Flat", "Bend further", "Back to the notes"};
    agar_window *w = d->w;
    const agar_rolled *q = picked(w);
    char words[120] = "", name[8];
    if (q) {
        agar_lesson l;
        agar_teach(&w->song, &l);
        agar_spelled(&l, q->pitch, name);
        snprintf(words, sizeof words, "Step %d: %s. Draw with a finger. Undo takes it back", q->step + 1, name);
    }
    edge(ink(d, INK_PAPER, 0, y + 1, w->width - 2, h - 2, THEME(T_PLATE)), 2, THEME(T_INK));
    text(d, 12, y + 2, w->width - 26, h * .4, words, FONT_HAND, limit(h * .19, 15, 21), THEME(T_INK))->align = 0;
    double button = (w->width - 22 + 6) / 3, tall = limit(h * .5, 30, 50);
    for (int i = 0; i < 3; i++) {
        double left = 10 + i * button;
        if (i == CURVE_WIDER && w->lane) continue;  // only a bend can reach further
        edge(ink(d, INK_PAPER, left, y + h - tall - 6, button - 6, tall, THEME(T_PAGE)), 2, THEME(T_INK));
        text(d, left + 4, y + h - tall - 6, button - 14, tall, i == CURVE_WIDER && w->zoom == 2 ? "Bend less" : NAMES[i], FONT_HAND, limit(tall * .42, 14, 19), THEME(T_INK));
        zone(d, Z_CURVE, i, left, y + h - tall - 8, button, tall + 8);
    }
}

static void open_curve(agar_window *w, const agar_core *c) {
    const agar_rolled *q = picked(w);
    if (!q) return;
    w->curve = true;
    w->ours = w->waits = false;
    w->curve_track = w->song.cur;
    const agar_curve *is = curve_now(w, c);
    int far = 0;
    for (int i = 0; i < is->count && i < AGAR_POINTS; i++) far = abs(is->p[i].bend - 8192) > far ? abs(is->p[i].bend - 8192) : far;
    w->zoom = far > REACH[1] ? 2 : far > REACH[0] ? 1 : 0;
}

static void change_curve(agar_window *w, const agar_core *c) {  // from here on it is the one on the screen that counts
    const agar_rolled *q = picked(w);
    if (w->ours) return;
    w->drawn = *curve_now(w, c);
    if (w->drawn.count > AGAR_POINTS) w->drawn.count = 0;
    w->was = q ? q->curve : 0;
    w->ours = true;
}
static void send_curve(agar_window *w, agar_core *c) {
    const agar_rolled *q = picked(w);
    if (!w->waits || !q) return;
    if (!agar_curve_send(c, w->song.cur, q->step, q->pitch, &w->drawn)) return;  // the one before is still on its way
    w->waits = false;
    w->sent_at = w->time;
}

// ---------------------------------------------------------------- Help
// A small picture of the grid as it is right now, with a number on every block of keys, and a list that says what they do.
// Tap a key in the picture to read about that one.

static double entry_high(const agar_help_item *q, double size, double w) { return size * 1.2 + lines_of(q->text, size, w - 26) * size * 1.2 + 5; }

static void entry(pen *d, const agar_help_item *q, const char *number, double x, double y, double w, double size) {
    double tall = lines_of(q->text, size, w - 26) * size * 1.2;
    if (number[0]) { dot(d, x + 10, y + size * .62, 10, THEME(T_TITLE)); text(d, x, y + size * .62 - 10, 20, 20, number, FONT_BOLD, 14, 0xFDF7EAFF); }
    text(d, x + 26, y, w - 26, size * 1.25, q->name, FONT_BOLD, size * 1.08, THEME(T_TITLE))->align = 0;
    agar_ink *t = text(d, x + 26, y + size * 1.2, w - 26, tall, q->text, FONT_HAND, size, THEME(T_INK));
    t->align = 0; t->lines = 0;
}

// ---------------------------------------------------------------- the map, its lists, and what is asked by ear

static agar_ink *words(pen *d, double x, double y, double w, double h, const char *what, int font, double size, uint32_t color) {  // from the left
    agar_ink *q = text(d, x, y, w, h, what, font, size, color);
    q->align = 0;
    return q;
}

#include "staff.h"

// Keys that belong together are one field here. Every key of it still is that key.
static void field(pen *d, const agar_field *f, double y, double each) {
    const agar_window *w = d->w;
    const agar_cell *cell = &w->cell[f->key];
    double wide = column_wide(w), x = f->key % 16 * wide, across = f->wide * wide - GAP, high = f->high * each - GAP;
    uint32_t c = screen(cell->color), ink = bright(c) ? BLACK : WHITE;
    bool two = f->about[0] && high > 44;
    box(d, x, y, across, high, 9, c);
    double size = limit(high * (two ? .27 : .4), 12, 23), below = limit(high * .19, 11, 17);
    char name[2][40] = {"", ""};  // in one row, or in two that are about as long
    int length = (int)strlen(f->name), cut = 0;
    if (length * size * AGAR_LETTER * 1.1 > across - 8 && high > 38) for (int i = 1; i < length; i++) if (f->name[i] == ' ' && abs(2 * i - length) < abs(2 * cut - length)) cut = i;
    snprintf(name[0], sizeof name[0], "%.*s", cut ? cut : length, f->name);
    if (cut) snprintf(name[1], sizeof name[1], "%s", f->name + cut + 1);
    double mid = (cut ? 2 : 1) * size * 1.12, all = mid + (two ? below * 1.3 * lines_of(f->about, below, across - 8) : 0);
    if (two && all > high - 4) { two = false; all = mid; }
    for (int i = 0; i <= !!cut; i++) text(d, x + 4, y + (high - all) / 2 + i * size * 1.12, across - 8, size * 1.12, name[i], FONT_BOLD, size, ink);
    if (two) text(d, x + 4, y + (high - all) / 2 + mid, across - 8, all - mid, f->about, FONT_HAND, below, ink)->lines = lines_of(f->about, below, across - 8) == 1;
    for (int r = 0; r < f->high; r++) for (int k = 0; k < f->wide; k++) zone(d, Z_KEY, f->key + r * 16 + k, x + k * wide - GAP / 2, y + r * each - GAP / 2, wide, each);
}

static void map_page(pen *d, double room) {
    agar_window *w = d->w;
    const agar_learn *l = &w->song.learn;
    double wide = column_wide(w), head = limit(room * .037, 14, 21), size = head * .86, y = 0;
    if (l->kind) {  // the pages of a subject, or the chords to follow
        int rows = 0, row = -1;
        for (int i = 0; i < w->fields; i++) if (w->field[i].key / 16 != row) { row = w->field[i].key / 16; rows++; }
        double each = fmin((room - rows * head) / fmax(rows, 1), 150);
        row = -1;
        for (int i = 0; i < w->fields; i++) {
            const agar_field *f = &w->field[i];
            if (f->key / 16 != row) {
                if (row >= 0) y += each;
                row = f->key / 16;
                words(d, 2, y, w->width - 4, head, f->mode == LEARN_PAGE ? agar_chapter_at(agar_page_chapter(f->item))->name : f->mode == LEARN_GAME ? "Land on it: your first note has to fit when the chord changes" : f->mode == LEARN_FOLLOW ? row ? "More of them" : "Follow the chords: play over them, the lights show their notes" : f->mode == LEARN_FADE ? "How to play the scale" : "What the phrases are made of", FONT_BOLD, size, THEME(T_TITLE));
                y += head;
            }
            field(d, f, y, each);
        }
        return;
    }
    int built = 0;
    for (int t = 0; t < AGAR_THINGS; t++) for (int i = 0; i < w->fields; i++) if (w->field[i].key / 16 == t) { built++; break; }
    double weak = w->weak[0] && room > 420 ? head * 1.5 : 0, each = fmin((room - (AGAR_THINGS + 1) * head - weak) / built, 92);
    for (int s = 0; s < AGAR_SUBJECTS; s++) text(d, s * 2 * wide, y, 2 * wide - GAP, head, agar_subject(s), FONT_BOLD, size, THEME(T_INK));
    y += head;
    for (int t = 0; t < AGAR_THINGS; t++) {
        const char *about, *name = agar_thing(t, &about);
        bool any = false;
        char line[96];
        for (int i = 0; i < w->fields; i++) any |= w->field[i].key / 16 == t;
        words(d, 2, y, wide * 2 - 6, head, name, FONT_BOLD, size, THEME(T_TITLE));
        snprintf(line, sizeof line, "%s%s", about, any ? "" : ". Not built yet");
        words(d, limit(strlen(name) * size * .55 + 12, 46, 80), y, w->width - 90, head, line, FONT_HAND, size * .94, THEME(T_SOFT));
        y += head;
        for (int i = 0; i < w->fields; i++) if (w->field[i].key / 16 == t) field(d, &w->field[i], y, each);
        if (any) y += each;
    }
    if (weak > 0) {
        char line[200];
        snprintf(line, sizeof line, "You miss these most, so they come up more often: %s", w->weak);
        words(d, 2, y + head * .4, w->width - 4, head, line, FONT_HAND, size, THEME(T_SOFT));
    }
}

// The chords to come, or the way round the circle.
static void box_row(pen *d, const agar_box *all, int count, double y, double high) {
    double each = (d->w->width + GAP) / count;
    for (int i = 0; i < count; i++) {
        const agar_box *q = &all[i];
        uint32_t fill = q->state == BOX_RIGHT ? shade(6, 6) : q->state == BOX_WRONG ? shade(1, 6) : q->state == BOX_NOW ? shade(3, 7) : shade(0, 1);
        box(d, i * each, y, each - GAP, high, 8, fill);
        text(d, i * each + 2, y, each - GAP - 4, high, q->name, FONT_BOLD, limit(high * .5, 13, 24), on(fill));
    }
}

static void ear_page(pen *d, double room) {
    agar_window *w = d->w;
    const agar_learn *l = &w->song.learn;
    agar_words say;
    agar_practice_words(&w->song, &say);
    double big = limit(room * .085, 21, 46), size = limit(room * .043, 14, 24), head = limit(room * .037, 14, 21), y = 0, bottom = limit(room * .13, 30, 60);
    words(d, 2, y, w->width - 4, big * 1.15, say.ask, FONT_BOLD, big, THEME(T_INK));
    y += big * 1.2;
    int rows = lines_of(say.tell, size, w->width - 4), most = room > 380 ? 2 : 1;
    agar_ink *q = words(d, 2, y, w->width - 4, size * 1.2 * most, say.tell, FONT_HAND, size, THEME(T_INK));
    q->lines = rows == 1 || most == 1;
    y += size * 1.2 * most + 6;
    double space = room - y - head - bottom - 4, each = fmin((space + GAP) / 5, 74);
    bool rhythm = l->kind == ABOUT_RHYTHM, hear = l->mode == LEARN_HEAR, name = l->mode == LEARN_NAME && !rhythm;
    if (name) {  // the question on top, as keys or on a staff, and the answers in two rows
        double below = fmin((space + GAP) / 4.4, 74), high = space - 2 * below - 6;
        if (l->staff) staff(d, l, 0, y, w->width, fmin(high, 330)); else keys(d, 0, 3, y, fmin(high, each * 3 + 40) - GAP, 0);
        double at = y + (l->staff ? fmin(high, 330) : fmin(high, each * 3 + 40)) + 8;
        for (int i = 0; i < w->fields; i++) field(d, &w->field[i], at + (w->field[i].key / 16 - 3) * below, below);
    } else if (((hear && agar_ear_chooses(l)) || (l->mode == LEARN_GAME && l->kind == ABOUT_CHORDS)) && !rhythm) for (int i = 0; i < w->fields; i++) field(d, &w->field[i], y + w->field[i].key / 16 * each, each);
    else {
        agar_box box_[AGAR_PARTS];
        int boxes = agar_strip(&w->song, box_);
        double high = !hear && l->staff ? limit(space * .42, 60, 240) : boxes ? limit(space * .16, 30, 60) : 0;
        if (!hear && l->staff) staff(d, l, 0, y, w->width, high - 8);
        else if (boxes) box_row(d, box_, boxes, y, high - 8);
        each = fmin((space - high + GAP) / 5, 74);
        keys(d, 0, 5, y + high, each * 5 - GAP, 0);
    }
    y = room - bottom - head;
    words(d, 2, y, w->width - 4, head, say.facts, FONT_BOLD, head * .86, THEME(T_TITLE));
    y += head;
    for (int k = 80; k < EAR_AGAIN; k++) key(d, k, k % 16 * column_wide(w), y, column_wide(w) - GAP, bottom - GAP);
    bool switches = agar_has_staff(l);
    agar_field again = {.key = (uint8_t)(switches ? EAR_AGAIN + 2 : EAR_AGAIN), .wide = (uint8_t)(switches ? 2 : 4), .high = 1}, written_ = {.key = EAR_AGAIN, .wide = 2, .high = 1, .name = "Staff"};
    snprintf(again.name, sizeof again.name, switches || l->mode == LEARN_SEEK ? "Hear it" : "Again");
    field(d, &again, y, bottom);
    if (switches) field(d, &written_, y, bottom);
}

// Train: a row for each course, a key for each day. Row 6 has Today, Mixed and the races.
static void train_page(pen *d, double room) {
    agar_window *w = d->w;
    double head = limit(room * .043, 14, 22), size = head * .86, each = fmin((room - 7 * head) / 6, 92), y = 0;
    char line_[160];
    agar_words say;
    agar_practice_words(&w->song, &say);
    if (w->song.learn.between) snprintf(line_, sizeof line_, "%s. %s", say.ask, say.tell);  // how the day went
    else if (w->in_a_row > 1) snprintf(line_, sizeof line_, "%d days in a row. Each day takes five to ten minutes", w->in_a_row);
    else snprintf(line_, sizeof line_, "Each day takes five to ten minutes. The bright key is the next one, but nothing is locked");
    words(d, 2, y, w->width - 4, head, line_, w->song.learn.between ? FONT_BOLD : FONT_HAND, size, THEME(w->song.learn.between ? T_TITLE : T_SOFT));
    y += head;
    for (int r = 0; r < 6; r++) {
        const char *about, *name = r < AGAR_COURSES ? agar_course(r, &about) : "Today";
        double wide = limit(strlen(name) * size * .55 + 14, 40, 130);
        if (r == AGAR_COURSES) snprintf(line_, sizeof line_, "Made from what you miss. Next to it: everything mixed, and races of 60 seconds");
        else if (w->next_day[r] == AGAR_DAYS) snprintf(line_, sizeof line_, "All 16 days are done");
        else snprintf(line_, sizeof line_, "Day %d: %s%s%s", w->next_day[r] + 1, agar_day(r, w->next_day[r], NULL, NULL), w->next_day[r] ? "" : ". ", w->next_day[r] ? "" : about);
        words(d, 2, y, wide, head, name, FONT_BOLD, size, THEME(T_TITLE));
        words(d, wide + 2, y, w->width - wide - 4, head, line_, FONT_HAND, size * .94, THEME(T_SOFT));
        y += head;
        for (int i = 0; i < w->fields; i++) {
            agar_field f = w->field[i];
            if (f.key / 16 != r) continue;
            if (r < AGAR_COURSES) f.about[0] = 0;
            field(d, &f, y, each);
        }
        y += each;
    }
}

// On top of a page or a game that has all six rows for itself: how far the day is, or how much time a race has left.
static double day_bar(agar_window *w, pen *d) {  // without a pen only how high it is
    const agar_learn *l = &w->song.learn;
    double head = limit(w->height * .034, 14, 20), high = limit(w->height * .042, 18, 28), y = head;
    if ((!l->day && !l->race) || l->mode == LEARN_LIST || agar_exercise(l->mode) || (w->page != PAGE_LEARN && w->page != PAGE_MAP)) return 0;
    if (!d) return head + high + 6;
    char name[64], line_[96], all[170];
    agar_day_name(l, name);
    agar_day_line(l, line_);
    snprintf(all, sizeof all, "%s%s%s", name, name[0] ? ". " : "", line_);
    words(d, 2, 0, w->width - 4, head, all, FONT_BOLD, head * .86, THEME(T_TITLE));
    int count = l->race ? 16 : l->tasks;
    double each = l->race ? column_wide(w) : fmin((w->width + GAP) / count, 110);
    for (int i = 0; i < count; i++) {
        uint32_t fill = l->race ? screen(w->cell[80 + i].color) : l->over >> i & 1 ? shade(6, 5) : i == l->task ? shade(3, 7) : shade(0, 2);
        box(d, i * each, y, each - GAP, high, 6, fill);
        if (l->race) continue;
        snprintf(name, sizeof name, "%d", i + 1);
        text(d, i * each, y, each - GAP, high, name, FONT_BOLD, high * .66, on(fill));
        zone(d, Z_PART, i, i * each, 0, each, y + high + 4);
    }
    return y + high + 6;
}

static void help_page(pen *d) {
    agar_window *w = d->w;
    agar_help_item list[AGAR_HELP + 1], one;
    char title[40], number[4], heading[64];
    int count = agar_help(&w->song, list, title), chosen = w->help_key;
    bool wide = w->width >= 620 && w->width > w->height * .95;
    double left = wide ? w->width * .44 : w->width, each = left / 16, high = wide ? fmin(each, w->height * .062) : fmin(each * .8, w->height * .042), map = high * 8 + 6;
    static const char *const THERE[] = {[PAGE_COLUMNS] = "In this window: drag a knob up or to the right. The strip on top has the 16 steps.", [PAGE_ROLL] = "In this window: drag a note to move it, and its end for its length."};
    const char *there = w->song.view == AV_STEPS || w->song.view == AV_MIX ? THERE[PAGE_COLUMNS] : w->song.view == AV_ROLL ? THERE[PAGE_ROLL] : "";
    for (int k = 0; k < AGAR_KEYS; k++) {  // the picture
        double x = k % 16 * each, y = k / 16 * high + (k >= 112 ? 6 : 0);
        agar_ink *q = box(d, x + 1, y + 1, each - 2, high - 2, 3, screen(w->cell[k].color));
        if (k == chosen) edge(q, 3, THEME(T_ALARM));
        zone(d, Z_HELP, k, x, y, each, high);
    }
    for (int i = 0; i < count; i++) {
        double x = (list[i].from - 1) * each, y = (list[i].row - 1) * high;
        edge(box(d, x, y, (list[i].to - list[i].from + 1) * each, list[i].rows * high, 4, 0), 2, THEME(T_TITLE));
    }
    edge(box(d, 0, 7 * high + 6, left, high, 4, 0), 2, THEME(T_TITLE));
    for (int i = 0; i <= count; i++) {  // the numbers last, on top of everything
        bool last = i == count;
        double wide_ = last ? left : (list[i].to - list[i].from + 1) * each, x = last ? 0 : (list[i].from - 1) * each, y = last ? 7 * high + 6 : (list[i].row - 1) * high, tall = last ? high : list[i].rows * high, r = fmin(10, high * .42);
        dot(d, x + wide_ / 2, y + tall / 2, r + 1.5, 0xFDF7EAFF);
        dot(d, x + wide_ / 2, y + tall / 2, r, THEME(T_TITLE));
        snprintf(number, sizeof number, "%d", i + 1);
        text(d, x + wide_ / 2 - r, y + tall / 2 - r, 2 * r, 2 * r, number, FONT_BOLD, r * 1.4, 0xFDF7EAFF);
    }
    bool many_keys = w->help_list == 2;  // the list of row 8 needs the room below the picture as well
    double y = map + 8, room = wide ? w->height - y - 2 : limit(w->height * .17, 74, 120);  // about one key
    if (!many_keys) edge(ink(d, INK_PAPER, 1, y, left - (wide ? 6 : 2), room, THEME(T_PLATE)), 2, THEME(T_INK));
    if (chosen >= 0) agar_help_key(&w->song, w->cell, chosen, &one);
    else {
        memset(&one, 0, sizeof one);
        snprintf(one.name, sizeof one.name, "Tap a key in the picture");
        snprintf(one.text, sizeof one.text, "Or press one on the grid. It says here what that key does. Dark keys do nothing right now. %s", there);
    }
    double in = left - 40, size = wide ? 21 : 17;
    while (size > 12 && size * 1.3 + lines_of(one.text, size, in) * size * 1.2 > room - 18) size -= .5;
    if (!many_keys) {
        text(d, 16, y + 8, in, size * 1.3, one.name, FONT_BOLD, size * 1.1, THEME(T_TITLE))->align = 0;
        agar_ink *t = text(d, 16, y + 10 + size * 1.3, in, lines_of(one.text, size, in) * size * 1.2, one.text, FONT_HAND, size, THEME(T_INK));
        t->align = 0; t->lines = 0;
    }

    double x = wide ? left + 10 : 2, across = w->width - x - 2, top = wide ? 0 : many_keys ? y : y + room + 8, button = wide ? 34 : 28;  // the list
    static const char *const LISTS[3] = {"This page", "Rows 5-7", "Row 8"};
    bool commons = false;
    for (int i = 0; i < count; i++) commons |= list[i].common;
    if (w->help_list == 1 && !commons) w->help_list = 0;
    snprintf(heading, sizeof heading, "%s", w->help_list ? "On most pages" : title);
    double tab = wide ? 86 : 78, tabs = 3 * (tab + 4);
    text(d, x, top, across - tabs - 4, button, heading, FONT_GREEK, wide ? 20 : 16, THEME(T_TITLE))->align = 0;
    for (int i = 0; i < 3; i++) {
        double at = x + across - tabs + i * (tab + 4);
        bool on_ = w->help_list == i;
        if (i == 1 && !commons) continue;
        edge(ink(d, INK_PAPER, at, top, tab, button, THEME(on_ ? T_CHOSEN : T_PLATE)), 2, THEME(T_INK));
        text(d, at + 4, top, tab - 8, button, LISTS[i], FONT_GREEK, 14, THEME(on_ ? T_ON_CHOSEN : T_INK));
        zone(d, Z_HELP, HELP_LISTS + i, at, top, tab, button);
    }
    top += button + 6;
    double space = w->height - top - 2;
    if (w->help_list < 2) {
        int shown[AGAR_HELP + 1], many = 0;
        for (int i = 0; i < count; i++) if (list[i].common == (w->help_list == 1)) {
            char where[32], name[40];
            agar_help_where(&list[i], where);
            snprintf(name, sizeof name, "%s", list[i].name);
            snprintf(list[i].name, sizeof list[i].name, "%.30s: %.30s", where, name);
            shown[many++] = i;
        }
        double all = 1e9;
        for (size = 21; size > 9 && all > space; size -= .5) { all = 0; for (int i = 0; i < many; i++) all += entry_high(&list[shown[i]], size - .5, across); }
        double more = limit((space - all) / fmax(many, 1), 0, 16);
        for (int i = 0; i < many; i++) { snprintf(number, sizeof number, "%d", shown[i] + 1); entry(d, &list[shown[i]], number, x, top, across, size); top += entry_high(&list[shown[i]], size, across) + more; }
        return;
    }
    agar_help_item keys_[16];
    int n = 0;
    for (int k = 112; k < 128; k++) {
        const char *label = w->cell[k].label;
        if (!label[0]) continue;
        memset(&keys_[n], 0, sizeof keys_[n]);
        snprintf(keys_[n].name, sizeof keys_[n].name, "%s", label);
        snprintf(keys_[n].text, sizeof keys_[n].text, "%s", agar_help_control(label, w->song.view));
        keys_[n++].from = (uint8_t)(k - 111);
    }
    int columns = wide ? 3 : 2, upto[4] = {0};
    double at_x[3], wides[3], tops[3], rooms[3], half = (across - 10) / 2;
    for (int i = 0; i < columns; i++) {
        int right_ = i - wide;
        at_x[i] = right_ < 0 ? 0 : x + right_ * (half + 10);
        wides[i] = right_ < 0 ? left - 6 : half;
        tops[i] = right_ < 0 ? y : top;
        rooms[i] = w->height - tops[i] - 2;
    }
    for (size = 20; size > 9; size -= .5) {  // the largest letters with which all of them find a place
        int i = 0;
        for (int k = 0; k < columns; k++) {
            for (double used = 0; i < n && (used += entry_high(&keys_[i], size, wides[k])) <= rooms[k]; i++) {}
            upto[k + 1] = i;
        }
        if (i == n) break;
    }
    upto[columns] = n;
    for (int k = 0; k < columns; k++) {
        double used = 0, at = tops[k];
        for (int i = upto[k]; i < upto[k + 1]; i++) used += entry_high(&keys_[i], size, wides[k]);
        for (int i = upto[k]; i < upto[k + 1]; i++) {
            snprintf(number, sizeof number, "%d", keys_[i].from);
            entry(d, &keys_[i], number, at_x[k], at, wides[k], size);
            at += entry_high(&keys_[i], size, wides[k]) + limit((rooms[k] - used) / fmax(upto[k + 1] - upto[k], 1), 0, 8);
        }
    }
}

// ---------------------------------------------------------------- where the parts are

typedef struct { double main, below, below_high, parameters, tracks, control, key, row, name; } parts;

// Rows 6 to 8 are the same on most pages, so they are low. In the note menu 6 and 7 are part of the page, with names.
static parts lay_out(const agar_window *w) {
    double h = w->height, k8 = limit(h * .082, 28, 60), k7 = limit(h * .073, 25, 54);
    parts p = {.control = h - k8, .key = k8, .row = k7, .name = w->page == PAGE_GRID && w->song.view == AV_NOTE ? h < 420 ? 15 : 19 : 0};
    p.tracks = p.control - GAP - k7;
    double room = p.tracks - 9;
    p.main = w->page == PAGE_TRACKS ? p.control - 9 : w->page == PAGE_LEARN || w->page == PAGE_MAP ? room : w->page == PAGE_ROLL ? room * .85 : w->page == PAGE_CURVE ? room * .77 : room * .8;
    p.below = p.main + 8;
    p.below_high = room - p.below;
    p.parameters = p.tracks - GAP - p.name - k7;
    return p;
}

void agar_window_room(const agar_window *w, double out[4]) {
    out[0] = out[1] = 0;
    out[2] = w->width + (w->page == PAGE_ROLL ? GAP : 0);  // the roll's keys have half a gap on every side
    out[3] = lay_out(w).main;
    if (w->page == PAGE_ROLL) out[0] = out[1] = -GAP / 2;
    if (w->page == PAGE_LEARN) { out[1] = day_bar((agar_window *)w, NULL); out[3] -= out[1]; }  // it is drawn above the lesson
}

void agar_window_draw(agar_window *w, const agar_core *c, agar_picture *out) {
    pen me = {w, out}, *d = &me;
    parts p = lay_out(w);
    double k7 = p.row;
    out->count = out->points = w->zones = 0;
    if (w->width < 100 || w->height < 100) return;
    if (w->page == PAGE_HELP) { help_page(d); return; }
    if (w->page == PAGE_TRACKS) keys(d, 0, 7, 0, p.main, 0);
    if (w->page == PAGE_COLUMNS || w->page == PAGE_GRID) {  // the open page of the grid, and what it is about
        double room = p.parameters - p.name - 8, least = room < 190 ? 0 : limit(room * (w->song.view == AV_PAGE && w->song.par == 13 ? .42 : .3), 62, 250), used = named_rows(d, room, least);
        panel(d, used + 2, room - used - 2, w->page == PAGE_COLUMNS);
        keys(d, ROW_PARAMETERS, 1, p.parameters, k7, 0);
        if (p.name > 0) for (int r = 5; r < 7; r++) {
            agar_help_item list[AGAR_HELP];
            char title[40];
            int items = agar_help(&w->song, list, title);
            for (int i = 0; i < items; i++) if (list[i].row == r + 1 && list[i].to > list[i].from) text(d, (list[i].from - 1) * column_wide(w) + 2, (r == 5 ? p.parameters : p.tracks) - p.name, (list[i].to - list[i].from + 1) * column_wide(w) - 8, p.name, list[i].name, FONT_BOLD, p.name * .84, THEME(T_TITLE))->align = 0;
        }
    }
    if (w->page == PAGE_KEYS) keys(d, 0, 6, 0, p.main, 0);
    if (w->page == PAGE_FACTS) {
        double top = look_switch(d);
        int inks = out->count, points = out->points, zones = w->zones;
        facts(d, p.main - top);
        lower(d, inks, points, zones, top);
    }
    if (w->page == PAGE_MAP && w->song.learn.mode == LEARN_LIST) { if (w->song.learn.kind == LIST_TRAIN) train_page(d, p.main); else map_page(d, p.main); }
    if (w->page == PAGE_MAP && agar_exercise(w->song.learn.mode)) ear_page(d, p.main);
    double bar = day_bar(w, NULL);
    if (bar > 0) day_bar(w, d);
    if (w->page == PAGE_MAP && w->song.learn.mode == LEARN_PAGE) {
        int inks = out->count, points = out->points, zones = w->zones;
        note_page(d, p.main - bar);
        lower(d, inks, points, zones, bar);
    }
    if (w->page == PAGE_KEYS || w->page == PAGE_FACTS) scale_strip(d, p.below, p.below_high);
    if (w->page == PAGE_ROLL) below_roll(d, p.below, p.below_high);
    if (w->page == PAGE_CURVE) { curve_plot(d, c, p.main); below_curve(d, p.below, p.below_high); }
    if (w->page != PAGE_TRACKS) keys(d, ROW_TRACKS, 1, p.tracks, k7, 0);
    keys(d, ROW_CONTROL, 1, p.control, p.key, 0);
}

// ---------------------------------------------------------------- showing

void agar_window_init(agar_window *w, agar_biblion *roll) {
    memset(w, 0, sizeof *w);
    w->roll = roll;
    w->interval = 4;
    w->help_key = -1;
}

void agar_window_show(agar_window *w, agar_core *c, const agar_song *song, const agar_cell *cells, double width, double height, double time) {
    bool points = song->point && song->point != w->song.point, from_menu = w->song.view == AV_NOTE && song->view == AV_ROLL;
    memcpy(&w->song, song, sizeof w->song);
    memcpy(w->cell, cells, sizeof w->cell);
    w->width = width;
    w->height = height;
    w->time = time;
    w->now = atomic_load(&c->at_step[song->cur]);
    w->count = agar_roll_notes(c, track(w), song->cur, w->notes);
    if (from_menu && w->roll) {  // from the note menu to Biblion: its note is picked there
        int step = song->note.step;
        w->roll->pick = -1;
        for (int k = w->count - 1; k >= 0; k--) if (w->notes[k].step == step && (song->note.pitch < 0 || w->notes[k].pitch == song->note.pitch)) { w->roll->pick = step; w->roll->pick_pitch = w->notes[k].pitch; w->roll->track = song->cur; }
    }
    bool runs = atomic_load(&c->running);
    double pass = runs ? atomic_load(&c->pass_start[song->cur]) : 0;
    w->round = atomic_load(&c->at_round[song->cur]);
    w->turn = agar_round(track(w), pass);
    w->fill = atomic_load(&c->fill);
    w->heards = agar_pass(track(w), pass, runs ? atomic_load(&c->pass_walk[song->cur]) : 0, atomic_load(&c->fill), false, w->heard, AGAR_ROLLED);
    if (song->learn.mode && !w->lesson) w->petri = PETRI_LEARN;  // opened on the grid: here too
    if (!song->learn.mode && w->petri == PETRI_LEARN) w->petri = PETRI_KEYS;
    if (points) w->petri = PETRI_KEYS;
    w->lesson = song->learn.mode;
    bool ours = song->learn.mode == LEARN_LIST || agar_exercise(song->learn.mode) || (song->learn.mode == LEARN_PAGE && agar_page_chapter(song->learn.item) == AGAR_WRITTEN_CHAPTER);  // drawn here, not by the host
    if (song->view == AV_KEYS && w->petri == PETRI_LEARN && ours) {
        agar_memory m;
        agar_memory_read(c, &m);
        w->fields = song->learn.mode == LEARN_LIST ? agar_list_fields(song, &m, w->field) : agar_ear_fields(song, w->field);
        if (!agar_memory_weak(&m, w->weak, sizeof w->weak)) w->weak[0] = 0;
        for (int k = 0; k < AGAR_COURSES; k++) w->next_day[k] = agar_next_day(&m, k);
        w->in_a_row = m.date && m.date <= m.last_date + 1 ? m.in_a_row : 0;
    }
    if (song->view == AV_KEYS) w->page = w->petri == PETRI_LEARN ? ours ? PAGE_MAP : PAGE_LEARN : w->petri == PETRI_KEYS ? PAGE_KEYS : PAGE_FACTS;
    else if (song->view == AV_PATTERNS || song->view == AV_TEMPO || song->view == AV_NOTE) w->page = PAGE_GRID;
    else w->page = song->view == AV_ROLL ? w->curve ? PAGE_CURVE : PAGE_ROLL : song->view == AV_TRACKS ? PAGE_TRACKS : song->view == AV_STEPS ? PAGE_COLUMNS : PAGE_GRID;
    if (song->help_asked != w->help_asked) {  // Help was opened, or a key of the grid was pressed in it
        if (song->help_key < 0) w->help_list = 0; else if (w->help_list == 2) w->help_list = 0;
        w->help_asked = song->help_asked;
        w->help_key = song->help_key;
    }
    if (song->help) { w->page = PAGE_HELP; return; }
    if (w->curve) {
        const agar_rolled *q = picked(w);
        if (song->view != AV_ROLL || song->cur != w->curve_track || !track(w)->mpe || (!q && !w->ours)) { w->curve = false; if (w->page == PAGE_CURVE) w->page = PAGE_ROLL; }
        send_curve(w, c);
        bool busy = false;
        for (int i = 0; i < AGAR_WINDOW_FINGERS; i++) busy |= w->finger[i].what == Z_PLOT;
        if (w->ours && !w->waits && !busy && ((q && q->curve != w->was) || time - w->sent_at > .6)) w->ours = false;  // it has arrived
    }
}

int agar_window_tabs(const agar_window *w, const char *names[4], unsigned *lit) {
    static const char *const EUCLID[3] = {"One track", "All tracks", "Patterns"}, *const BIBLION[4] = {"Notes", "Velocity", "Rec", "MPE"}, *const PETRI[4] = {"Keys", "Map", "Train", "Look up"};
    int view = w->song.view == AV_NOTE ? w->song.note.from : w->song.view, count = view == AV_ROLL || view == AV_KEYS ? 4 : 3;
    for (int i = 0; i < count; i++) names[i] = view == AV_ROLL ? BIBLION[i] : view == AV_KEYS ? PETRI[i] : EUCLID[i];
    *lit = view == AV_KEYS ? w->petri == PETRI_KEYS ? 1 : w->petri == PETRI_LEARN ? agar_training(&w->song.learn) ? 4 : 2 : 8 : view == AV_ROLL ? 0 : view == AV_TRACKS ? 2 : view == AV_PATTERNS ? 4 : view == AV_TEMPO ? 0 : 1;
    if (view == AV_ROLL) *lit = (w->roll && w->roll->loud ? 2u : 1u) | (w->song.recording ? 4u : 0) | (track(w)->mpe ? 8u : 0);
    return count;
}

void agar_window_tab(agar_window *w, agar_core *c, int tab) {
    agar_ring *r = &c->from_screen;
    bool menu = w->song.view == AV_NOTE && w->song.note.from == AV_ROLL;
    if (menu && tab != 2) agar_do(r, AGAR_DO_VIEW, AV_ROLL);
    if (w->song.view == AV_ROLL || menu) {
        if (tab < 2 && w->roll) { w->roll->loud = tab == 1; w->curve = false; }
        if (tab == 2) agar_do(r, AGAR_DO_RECORD, 0);
        if (tab == 3) agar_do(r, AGAR_DO_MPE, 0);
    } else if (w->song.view == AV_KEYS) {
        const agar_learn *l = &w->song.learn;
        bool learn = tab == 1 || tab == 2, same = l->mode && agar_training(l) == (tab == 2);  // what is open belongs to this tab
        if (learn && (!same || w->petri == PETRI_LEARN)) agar_do(r, AGAR_DO_LEARN, AGAR_OPEN(LEARN_LIST, tab == 2 ? LIST_TRAIN : LIST_MAP));
        if (!learn && l->mode == LEARN_LIST) agar_do(r, AGAR_DO_LEARN, AGAR_OPEN(LEARN_OFF, 0));
        w->petri = learn ? PETRI_LEARN : tab ? PETRI_INTERVALS + w->look : PETRI_KEYS;  // a page or a game stays open, so its keys can be played here
        if (tab && w->song.point) agar_do(r, AGAR_DO_VIEW, AV_KEYS);
    } else {
        agar_do(r, AGAR_DO_VIEW, tab == 2 ? AV_PATTERNS : tab ? AV_TRACKS : AV_STEPS);
    }
}

// ---------------------------------------------------------------- fingers

static void change_picked(agar_window *w, agar_core *c, int what) {
    agar_ring *r = &c->from_screen;
    int cur = w->song.cur, n = track(w)->v[AP_STEPS];
    if (what == PICK_CURVE) { open_curve(w, c); return; }
    const agar_rolled *q = picked(w);
    if (!q) return;
    int pitch = q->pitch;
    if (what == PICK_REMOVE && !q->made) { agar_roll(r, AGAR_ROLL_TAP, cur, q->step, pitch, 0); w->roll->pick = -1; return; }
    if (what == PICK_REMOVE) { agar_roll(r, AGAR_ROLL_TAP, cur, q->step, pitch, 0); agar_roll(r, AGAR_ROLL_TAP, cur, q->step, pitch, 0); w->roll->pick = -1; return; }
    agar_roll(r, AGAR_ROLL_START, cur, q->step, pitch, 0);
    if (what == PICK_UP || what == PICK_DOWN) {
        pitch = agar_shift(pitch, what == PICK_UP ? 1 : -1, agar_scale(track(w)));
        if (pitch >= 0 && pitch < 128) { agar_roll(r, AGAR_ROLL_MOVE, cur, q->step, pitch, 0); w->roll->pick_pitch = pitch; }
    } else {
        agar_roll(r, AGAR_ROLL_LONG, cur, 0, 0, (int)limit(q->steps + (what == PICK_LONGER ? 1 : -1), 1, n));
    }
    agar_roll(r, AGAR_ROLL_END, cur, 0, 0, 0);
}

static void draw_curve(agar_window *w, const agar_core *c, int i, double x, double y) {  // from where the finger was to where it is
    if (w->plot[2] < 1 || w->plot[3] < 1 || !w->curve) return;
    change_curve(w, c);
    double a = limit((w->finger[i].x - w->plot[0]) / w->plot[2], 0, 1), b = limit((x - w->plot[0]) / w->plot[2], 0, 1);
    float values[2] = {lane_value(w, 1 - (w->finger[i].y - w->plot[1]) / w->plot[3]), lane_value(w, 1 - (y - w->plot[1]) / w->plot[3])};
    if (b < a) { double swap = a; a = b; b = swap; float v = values[0]; values[0] = values[1]; values[1] = v; }
    if (b - a < .004) { a = fmax(0, a - .004); b = fmin(1, b + .004); values[0] = values[1]; }
    double last = w->drawn.count ? w->drawn.p[w->drawn.count - 1].at / 48. : 0;
    agar_curve_draw(&w->drawn, w->lane, a * w->plot_long, b < 1 ? b * w->plot_long : fmax(w->plot_long, last), values, 2);
}

static void turn(agar_window *w, agar_core *c, int i) {
    int param = w->finger[i].index, lo, hi;
    span(w, param, &lo, &hi);
    double way = w->finger[i].x - w->finger[i].from_x - (w->finger[i].y - w->finger[i].from_y), far = limit((hi - lo) * 9., 130, 330);  // up or to the right
    int at = (int)lround(limit(w->finger[i].was + way / far * (hi - lo), lo, hi));
    if (at == w->finger[i].sent) return;
    w->finger[i].sent = at;
    agar_turn(&c->from_screen, param, AGAR_KNOB_TURN, order_of(param) ? order_of(param)[at] : at);
}

void agar_window_finger(agar_window *w, agar_core *c, int phase, int i, double x, double y, double time) {
    agar_ring *r = &c->from_screen;
    if (i < 0 || i >= AGAR_WINDOW_FINGERS) return;
    if (phase == AGAR_FINGER_DOWN) {
        const agar_zone *z = NULL;
        for (int k = 0; k < w->zones; k++) if (x >= w->zone[k].x && x < w->zone[k].x + w->zone[k].w && y >= w->zone[k].y && y < w->zone[k].y + w->zone[k].h) z = &w->zone[k];  // the last one is on top
        memset(&w->finger[i], 0, sizeof w->finger[i]);
        if (!z) return;
        w->finger[i].what = z->what; w->finger[i].index = z->index;
        w->finger[i].x = w->finger[i].from_x = x; w->finger[i].y = w->finger[i].from_y = y; w->finger[i].time = time;
        if (z->what == Z_KEY) agar_key(r, z->index, true);
        if (z->what == Z_PLOT) {
            for (int k = 0; k < AGAR_WINDOW_FINGERS; k++) if (k != i && w->finger[k].what == Z_PLOT) { w->finger[i].what = Z_NONE; return; }
            draw_curve(w, c, i, x, y);
        }
        if (z->what != Z_KNOB) return;
        for (int k = 0; k < AGAR_WINDOW_FINGERS; k++) if (k != i && w->finger[k].what == Z_KNOB) { w->finger[i].what = Z_NONE; return; }  // one at a time: one gesture is one Undo
        w->finger[i].was = w->finger[i].sent = place_of(z->index, agar_get(track(w), z->index, w->song.step));
        agar_turn(r, z->index, AGAR_KNOB_START, 0);
        return;
    }
    int what = w->finger[i].what, index = w->finger[i].index;
    if (what == Z_PLOT && phase == AGAR_FINGER_MOVE) draw_curve(w, c, i, x, y);
    w->finger[i].x = x; w->finger[i].y = y;
    if (phase == AGAR_FINGER_MOVE) {
        if (what == Z_KNOB) turn(w, c, i);
        else if (what != Z_KEY && what != Z_PLOT && hypot(x - w->finger[i].from_x, y - w->finger[i].from_y) > SLOP * 2) w->finger[i].what = Z_NONE;
        return;
    }
    w->finger[i].what = Z_NONE;
    if (what == Z_KEY) agar_key(r, index, false);
    if (what == Z_KNOB) agar_turn(r, index, AGAR_KNOB_END, 0);
    if (what == Z_PLOT && w->ours) { if (phase == AGAR_FINGER_CANCEL) w->ours = false; else { w->waits = true; send_curve(w, c); } }
    if (phase == AGAR_FINGER_CANCEL) return;
    if (what == Z_ROOT) agar_do(r, AGAR_DO_ROOT, index);
    if (what == Z_COLUMN && w->song.view == AV_STEPS && index == w->song.par && w->song.step < 0) {  // the panel: that parameter's page
        agar_key(r, ROW_PARAMETERS + index, true); agar_key(r, ROW_PARAMETERS + index, false); }
    if (what == Z_PICK) change_picked(w, c, index);
    if (what == Z_FACT && w->petri == PETRI_DEGREES && index < 7) w->degree = index;  // the page may have changed under the finger
    if (what == Z_FACT && w->petri == PETRI_INTERVALS) w->interval = index;
    if (what == Z_LOOK) w->petri = PETRI_INTERVALS + (w->look = index);
    if (what == Z_PART) agar_do(r, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PART, index));
    if (what == Z_ROUND) agar_do(r, AGAR_DO_ROUND, index);
    if (what == Z_LANE) w->lane = index;
    if (what == Z_HELP && index >= HELP_LISTS) w->help_list = index - HELP_LISTS;
    if (what == Z_HELP && index < HELP_LISTS) { w->help_key = w->help_key == index ? -1 : index; if (w->help_list == 2) w->help_list = 0; }
    if (what == Z_CURVE && index == CURVE_DONE) w->curve = false;
    if (what == Z_CURVE && index == CURVE_WIDER) w->zoom = w->zoom == 2 ? 0 : w->zoom + 1;
    if (what == Z_CURVE && index == CURVE_FLAT && w->curve) { change_curve(w, c); agar_curve_flat(&w->drawn, w->lane); w->waits = true; send_curve(w, c); }
    if (what == Z_SHOW) agar_do(r, AGAR_DO_POINT, index);
}
