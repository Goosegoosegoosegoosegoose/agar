// The lights of an instrument with 8 rows of pads: every pad has the color its note has in the track's scale.
//
// Messages on any channel: CC 20 says which column (from 1 at the left), 21 which row (from 0 at the bottom), 22 the color.
// Color 0 is the pad's own light again. What a pad plays depends on the instrument's settings, so they are read from it:
// a setting is an NRPN, and NRPN 299 with its number asks for it. Settings of the right split are 100 higher.
#include "agar.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { PAD_DARK = 7, PAD_WHITE = 8, UNKNOWN = 255, WIDE = 25 };
enum { CHANNEL_PER_NOTE = 0, BEND = 19, OCTAVE = 36, TRANSPOSE = 37, TRANSPOSED_LIGHTS = 38, SPLIT = 200, SIDE = 201, SPLIT_AT = 202, ROWS_APART = 227, LEFT_HANDED = 246, PRESET = 247, ROWS_CUSTOM = 253, GUITAR = 263, MODEL = 272, ASK = 299 };
static const int16_t ASKED[] = {SPLIT, SIDE, SPLIT_AT, ROWS_APART, ROWS_CUSTOM, LEFT_HANDED, PRESET, CHANNEL_PER_NOTE, BEND, OCTAVE, TRANSPOSE, TRANSPOSED_LIGHTS, 100, 100 + BEND, 100 + OCTAVE, 100 + TRANSPOSE, 100 + TRANSPOSED_LIGHTS, MODEL};
#define MANY (int)(sizeof ASKED / sizeof *ASKED)

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

static void cc(agar_send send, void *ctx, int which, int value) { send(ctx, (const uint8_t[3]){0xB0, (uint8_t)which, (uint8_t)value}); }
static void nrpn(agar_send send, void *ctx, int which, int value) {
    cc(send, ctx, 99, which >> 7); cc(send, ctx, 98, which & 127); cc(send, ctx, 6, value >> 7); cc(send, ctx, 38, value & 127);
    cc(send, ctx, 101, 127); cc(send, ctx, 100, 127);
}

void agar_pads_start(agar_pads *p) {
    memset(p, 0, sizeof *p);
    p->set[SPLIT_AT] = 12; p->set[ROWS_APART] = 5; p->set[ROWS_CUSTOM] = 28; p->set[MODEL] = 200;
    for (int side = 0; side <= 100; side += 100) { p->set[side + BEND] = 48; p->set[side + OCTAVE] = 5; p->set[side + TRANSPOSE] = p->set[side + TRANSPOSED_LIGHTS] = 7; }
    for (int i = 0; i < 8; i++) p->set[GUITAR + i] = -1;
    memset(p->now, UNKNOWN, sizeof p->now);
    p->columns = WIDE;
    p->shows = true;
    p->touched = -9;
}

void agar_pads_stop(agar_pads *p, agar_send send, void *ctx) {  // a pattern of lights that was made on the instrument is opened anew
    if (!p->shows) return;
    p->shows = false;
    for (int r = 0; r < 8; r++) {
        cc(send, ctx, 21, r);
        for (int k = p->columns; k; k--) { cc(send, ctx, 20, k); cc(send, ctx, 22, 0); }
    }
    if (p->set[PRESET] > 8) nrpn(send, ctx, PRESET, p->set[PRESET]);
}

// About four times a second. At first it asks for everything. always: and then again and again, but never while it is played,
// so that it follows when the layout is changed there. Not if the answers could reach someone who takes them for something else.
void agar_pads_ask(agar_pads *p, double now, bool always, agar_send send, void *ctx) {
    if (!p->shows || now - p->touched < .5) return;
    if (p->asked < MANY) {
        for (int i = 0; i < 6 && p->asked < MANY; i++) nrpn(send, ctx, ASK, ASKED[p->asked++]);
    } else if (always) {
        for (int i = 0; i < 3; i++) nrpn(send, ctx, ASK, ASKED[(p->turns * 3 + i) % (MANY - 1)]);
    }
    if (p->set[ROWS_APART] == 13 && p->set[GUITAR] < 0) for (int r = 0; r < 8; r++) nrpn(send, ctx, ASK, GUITAR + r);
    if (++p->turns % 2) memset(p->now + p->turns / 2 % 8 * WIDE, UNKNOWN, WIDE);  // a row again: it may have shown its settings meanwhile
}

bool agar_pads_answer(const uint8_t b[3]) { return b[0] >> 4 == 11 && (b[1] == 6 || b[1] == 38 || (b[1] >= 96 && b[1] <= 101)); }  // part of one? Then it isn't music
void agar_pads_heard(agar_pads *p, const uint8_t b[3], double now) {
    int v = b[2];
    if (b[0] >> 4 == 9 || b[0] >> 4 == 8) p->touched = now;
    if (!agar_pads_answer(b)) return;
    if (b[1] == 99) { p->which = v << 7; p->value = -1; }
    else if (b[1] == 98) p->which = (p->which & ~127) | v;
    else if (b[1] == 101 || b[1] == 100) p->which = -1;
    else if (b[1] == 6) p->value = v << 7;
    else if (b[1] == 38 && p->which >= 0 && p->which < AGAR_PAD_SETTINGS && p->value >= 0) {
        int is = p->value | v, was = p->set[p->which];
        p->set[p->which] = (int16_t)is;
        if (p->which == MODEL) p->columns = is == 128 ? 16 : WIDE;
        if (is != was && p->which < GUITAR && p->asked == MANY) p->asked = 0;  // one changed, so others may have too
    }
}

static int pad_note(const agar_pads *p, int column, int row) {  // what this pad plays
    const int16_t *s = p->set;
    int wide = p->columns;
    bool right = s[SPLIT] && column >= s[SPLIT_AT];
    int side = right || (!s[SPLIT] && s[SIDE]) ? 100 : 0, by = s[ROWS_APART], from = 30;
    static const int STRINGS[8] = {30, 35, 40, 45, 50, 55, 59, 64};
    if (by == 127) by = 0;
    else if (by == 13) { from = s[GUITAR + row] >= 0 ? s[GUITAR + row] : STRINGS[row]; by = 0; }
    else if (by == 0) {  // no note twice
        by = right ? wide + 1 - s[SPLIT_AT] : s[SPLIT] ? s[SPLIT_AT] - 1 : wide;
        if (right) from -= s[SPLIT_AT] - 1;
    } else {
        if (by == 12) by = s[ROWS_CUSTOM] == 33 ? -17 : s[ROWS_CUSTOM] - 16;
        if (by == -17) { by = -5; from = row < 2 ? 64 : 65; } else if (by >= 12) from = 18; else if (by <= -12) from = 18 - 7 * by; else if (by < 0) from = 65;
    }
    return from + row * by + (s[LEFT_HANDED] ? wide - column : column - 1) - s[side + TRANSPOSED_LIGHTS] + s[side + TRANSPOSE] + (s[side + OCTAVE] - 5) * 12;
}

static uint8_t pad_color(uint8_t color) {  // it has 11 colors with numbers of its own
    static const uint8_t HUES[16] = {PAD_WHITE, 1, 9, 2, 2, 10, 3, 3, 4, 4, 5, 5, 6, 6, 11, 11};
    return color & 7 ? HUES[color >> 3 & 15] : PAD_DARK;
}

// A color for each of the 128 notes: the scale of the chosen track, and white for what it plays. Then one for each key of
// rows 1-6 of the grid, for pages that show certain keys: a hand position, an interval, an example, a game.
void agar_pads_want(agar_core *c, const agar_song *s, const agar_cell cells[AGAR_KEYS], agar_pad_colors *out) {
    agar_lesson l;
    const agar_learn *q = &s->learn;
    bool keys = s->view == AV_KEYS, playing = keys && q->mode > LEARN_LIST;
    out->exact = keys && (playing || s->point || s->latch == LATCH_CTRL || s->lights == LIGHTS_POSITION);
    memset(&l, 0, sizeof l);
    agar_teach(s, &l);
    if (playing && q->mode == LEARN_PAGE) {  // the examples of rhythm are no notes
        agar_example x;
        if (!agar_page_example(s, q->item, q->example, &x) || x.kind == SHOWN_RHYTHM) out->exact = false;
    }
    if (keys && (q->mode == LEARN_LIST || agar_exercise(q->mode))) out->exact = false;  // fields to choose from are no notes
    for (int n = 0; n < 128; n++) {
        const agar_degree *d = agar_find_degree(&l, n % 12);
        bool shown = d && (!d->up || !keys || s->lights < LIGHTS_CHORD || (s->lights == LIGHTS_CHORD && strchr("357", d->shortname[1])));
        out->note[n] = !playing && atomic_load(&c->sounding[n]) >> s->cur & 1 ? PAD_WHITE : shown ? pad_color(agar_interval_color(d->shortname)) : PAD_DARK;
    }
    for (int k = 0; k < 96; k++) out->key[k] = pad_color(cells[k].color);
    out->corner = agar_learn_note(s, 112);
}

// Only what changed, and at most 50 pads at a time. An exact page is copied as a picture if the pads are tuned like the grid,
// and otherwise its notes are lit wherever they are.
void agar_pads_paint(agar_pads *p, const agar_pad_colors *want, agar_send send, void *ctx) {
    if (!p->shows) return;
    const int16_t *s = p->set;
    bool like = s[ROWS_APART] == 5 && !s[LEFT_HANDED] && (!s[SPLIT] || (s[OCTAVE] == s[100 + OCTAVE] && s[TRANSPOSE] == s[100 + TRANSPOSE] && s[TRANSPOSED_LIGHTS] == s[100 + TRANSPOSED_LIGHTS]));
    int by = pad_note(p, 1, 0) - want->corner, up = (int)floor(by / 6. + .5), over = by - 5 * up, sent = 0, at = -1;
    uint8_t some[128];
    memset(some, PAD_DARK, sizeof some);
    if (want->exact && !like) for (int k = 95; k >= 0; k--) {
        int n = want->corner + 5 * (7 - k / 16) + k % 16;
        if (want->key[k] != PAD_DARK && n >= 0 && n < 128) some[n] = want->key[k];
    }
    for (int r = 0; r < 8 && sent < 50; r++) for (int k = p->columns; k; k--) {
        int n = pad_note(p, k, r), y = 7 - r - up, x = k - 1 + over;
        bool there = n >= 0 && n < 128;
        uint8_t color = want->exact && like ? (y >= 0 && y < 6 && x >= 0 && x < 16 ? want->key[y * 16 + x] : PAD_DARK) : !there ? PAD_DARK : want->exact ? some[n] : want->note[n];
        uint8_t *now = &p->now[r * WIDE + k - 1];
        if (*now == color) continue;
        *now = color;
        if (at != r) cc(send, ctx, 21, at = r);
        cc(send, ctx, 20, k);
        cc(send, ctx, 22, color);
        sent++;
    }
}
int agar_pads_bend(const agar_pads *p) { return clamp(p->set[BEND], 1, 96); }  // in half steps
bool agar_pads_apart(const agar_pads *p) { return p->shows && p->set[CHANNEL_PER_NOTE] == 1; }
