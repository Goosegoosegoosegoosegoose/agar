// Games with levels, in rows 1 to 5:
//
//   Closest      Petri names a note or an interval. Press the nearest key that has it, and go on from there
//   Pairs        cards face down, each with a chord. Find the two that are the same
//   Tap it back  Petri plays a bar of rhythm, the next bar is yours. Its last levels: find beat 1
//   Land on it   chords go by. When one changes, your first note has to be in it
//
// Catch and Round the circle are in see.c: they are its questions, against the clock.
#include "practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define WHITE 7
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }

// ---------------------------------------------------------------- the levels

enum { NAMES = SEE_PAIR, OTHER_ROOTS = SEE_ROOT, TURNED = SEE_TURN, DARK = SEE_QUICK, SEVENTHS = SEE_RICH, DOWN = SEE_DOWN };
// as: 1 a note, 2 to 4 intervals, 5 both
static const agar_level CLOSEST[] = {{"The closest note", 1, 1, SEE_TIME(100)}, {"3rds, 4th, 5th and octave up", 2, 1, SEE_TIME(100)}, {"All twelve, up", 4, 1, SEE_TIME(90)}, {"All twelve, up or down", 4, 1, SEE_TIME(90) | DOWN}, {"Notes, quicker", 1, 1, SEE_TIME(45)}, {"Intervals, quicker", 4, 1, SEE_TIME(45) | DOWN}, {"Both, as fast as it gets", 5, 1, SEE_TIME(28) | DOWN}, {0}};
// as: which chords there are, as by ear. parts: how many pairs
static const agar_level PAIRS[] = {{"Four pairs: major, minor, dim, aug", 1, 4, 0}, {"Six pairs, sus chords too", 2, 6, 0}, {"Eight pairs, 7ths too", 4, 8, 0}, {"Six names and their sounds", 2, 6, NAMES}, {"Eight names and their sounds", 4, 8, NAMES}, {"Six pairs, each on another root", 3, 6, OTHER_ROOTS}, {"Eight pairs, each on another root", 5, 8, OTHER_ROOTS},
    {"Eight pairs, any note lowest", 7, 8, TURNED | OTHER_ROOTS}, {0}};
// as: 1 beats and halves, 2 quarters of a beat, 3 off the beat, 5 triplets, 6 five or seven, 10 to 12 find beat 1
static const agar_level TAP[] = {{"Beats and halves", 1, 1, 0}, {"Quarters of a beat too", 2, 1, 0}, {"Off the beat", 3, 1, 0}, {"Triplets", 5, 1, 0}, {"In five or seven", 6, 1, 0}, {"Off the beat, without the click", 3, 1, DARK}, {"Find beat 1: it has a low note", 10, 1, 0}, {"Find beat 1 in a groove", 11, 1, 0}, {"Find beat 1, and it starts anywhere", 12, 1, 0}, {0}};
// as: 1 any note of the chord, 2 its root, 3 its 3rd, 4 its 3rd or 7th
static const agar_level LAND[] = {{"Any note of the chord", 1, 1, 0}, {"Its root", 2, 1, 0}, {"Its 3rd", 3, 1, 0}, {"Its 3rd or 7th", 4, 1, SEVENTHS}, {"Any note, and no lights", 1, 1, DARK}, {"Its 3rd, and no lights", 3, 1, DARK}, {"Its 3rd or 7th, and no lights", 4, 1, DARK | SEVENTHS}, {0}};
static const agar_level NONE[] = {{0}};

bool agar_in_play(const agar_learn *l) { return l->mode == LEARN_GAME && (l->kind == ABOUT_INTERVALS || l->kind == ABOUT_CHORDS || l->kind == ABOUT_PROGRESSIONS || l->kind == ABOUT_RHYTHM); }
const agar_level *agar_play_levels(int subject) { return subject == ABOUT_INTERVALS ? CLOSEST : subject == ABOUT_CHORDS ? PAIRS : subject == ABOUT_RHYTHM ? TAP : subject == ABOUT_PROGRESSIONS ? LAND : NONE; }
static const agar_level *level_of(const agar_learn *l) { return &agar_play_levels(l->kind)[clamp(l->level, 1, agar_levels(l->mode, l->kind)) - 1]; }
static int root_of(const agar_song *s) { return s->p.t[s->learn.track].v[AP_ROOT]; }

// ---------------------------------------------------------------- Closest

// from_key is where you are. what: 0 a note, 1 an interval up, 2 down. pick[0]: which interval. row[0]: the pitch it has to be, 0 for any octave.
static int far_away(int a, int b) { int r = a / 16 - b / 16, x = a % 16 - b % 16; return r * r + x * x; }
static bool fits(const agar_song *s, int key) {
    const agar_learn *l = &s->learn;
    int n = agar_learn_note(s, key);
    return l->row[0] ? n == l->row[0] : mod(n, 12) == l->answer[0];
}
static int closest(const agar_song *s, int *key) {
    int least = 1000;
    for (int k = 0; k < 64; k++) if (k != s->learn.from_key && fits(s, k) && far_away(k, s->learn.from_key) < least) { least = far_away(k, s->learn.from_key); if (key) *key = k; }
    return least;
}

static void ask_closest(agar_core *c, const agar_level *q, int from) {
    static const uint8_t LETTERS[12] = {1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (from == NO_KEY || from > 63) from = 20 + (int)agar_dice(c, 8) + 16 * (int)agar_dice(c, 2);
    l->from_key = (uint8_t)from;
    int n = agar_learn_note(&c->song, from), pc = mod(n, 12);
    for (int tries = 0; tries < 60; tries++) {
        bool note = q->as == 1 || (q->as == 5 && agar_dice(c, 2));
        l->from = agar_usual_name(pc, agar_dice(c, 2));
        if (note) {
            int to = agar_choose(c, SEE_BUILD, 12, 0xFFF & ~(1u << pc));
            l->what = 0;
            l->row[0] = 0;
            l->answer[0] = (uint8_t)to;
            l->wanted = agar_usual_name(to, agar_dice(c, 2));
            p->ear_thing[0] = SEE_BUILD + to;
        } else {
            bool down = q->how & DOWN && agar_dice(c, 2);
            unsigned there = 0;  // what still has a key in rows 1 to 4
            for (int k = 0; k < 64; k++) { int far = (agar_learn_note(&c->song, k) - n) * (down ? -1 : 1); if (far > 0 && far < 13) there |= 1u << (far - 1); }
            there &= q->as == 2 ? 0x85C : 0xFFF;
            if (!there && tries < 30 && q->how & DOWN) continue;
            if (!there) {  // at the top: from another place then
                l->from_key = (uint8_t)(32 + 3 + agar_dice(c, 9));
                n = agar_learn_note(&c->song, l->from_key);
                pc = mod(n, 12);
                continue;
            }
            int up = agar_choose(c, SEE_BUILD + 12, 12, there) + 1;
            l->what = down ? 2 : 1;
            l->pick[0] = (uint8_t)(up - 1);
            l->row[0] = (uint16_t)(n + (down ? -up : up));
            l->answer[0] = (uint8_t)mod(l->row[0], 12);
            int letter = mod(l->from.letter + (down ? -1 : 1) * LETTERS[up - 1], 7);
            static const int BASE[7] = {0, 2, 4, 5, 7, 9, 11};
            l->wanted = (agar_name){(int8_t)letter, (int8_t)(mod(l->answer[0] - BASE[letter] + 6, 12) - 6)};
            if (abs(l->wanted.shift) > 1) { if (tries < 40) continue; l->wanted = agar_usual_name(l->answer[0], false); }
            p->ear_thing[0] = SEE_BUILD + 12 + up - 1;
        }
        if (closest(&c->song, NULL) < 1000) break;
    }
    p->ear_root = l->from_key;  // the next question starts here
    p->things = 1;
    l->count = 1;
    l->told = false;
    l->minor = 0;
    l->turn = TURN_YOURS;
    agar_start_clock(c, q->how);
}

static void closest_key(agar_core *c, int key) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR) return;
    int near = NO_KEY, least = closest(&c->song, &near);
    if (fits(&c->song, key) && key != l->from_key && far_away(key, l->from_key) <= least) {
        agar_part_done(c);
        l->from_key = (uint8_t)key;  // from here it goes on
        agar_wave(c, key);
        agar_practice_stop(c);
        agar_solved(c, .35);
        return;
    }
    l->minor = fits(&c->song, key) && key != l->from_key;  // right, but too far away
    agar_shake(c, key);
    agar_wrong(c, 0);
    l->blink = l->shown || l->minor ? (uint8_t)near : NO_KEY;
}

// ---------------------------------------------------------------- Pairs

// answer: the chord of each card. group: 1 for a card with a name
// have: found. phrase[0] and [1]: the open ones, NO_KEY for none. notes: turns taken
static int cards(const agar_learn *l) { return 2 * level_of(l)->parts; }

static void ask_pairs(agar_core *c, const agar_level *q) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int n, count = 2 * q->parts, kinds[16], found = 0;
    const agar_choice *all = agar_answers(SET_CHORDS, false, &n);
    unsigned some = 0;
    for (int i = 0; i < n; i++) if (all[i].level <= q->as) some |= 1u << i;
    if (q->as == 7) some = 0x3F0F;
    while (found < q->parts) {
        int i = agar_choose(c, SEE_NAME + 64, n, some ? some : 0xFFFF);
        some &= ~(1u << i);
        p->ear_thing[found] = SEE_NAME + 64 + i;
        kinds[found++] = i;
    }
    p->things = q->parts;
    int root = 50 + (int)agar_dice(c, 12);
    for (int i = 0; i < count; i++) {
        l->answer[i] = (uint8_t)kinds[i / 2];
        l->group[i] = q->how & NAMES && i % 2;
        p->ear_note[i] = q->how & OTHER_ROOTS ? 48 + (int)agar_dice(c, 14) : root;
        p->ear_turn[i] = q->how & TURNED ? (int)agar_dice(c, 3) : 0;
        if (i % 2 && q->how & OTHER_ROOTS && p->ear_note[i] == p->ear_note[i - 1]) p->ear_note[i] += 5;
    }
    for (int i = count - 1; i > 0; i--) {  // shuffled
        int k = (int)agar_dice(c, (uint32_t)i + 1), t;
        uint8_t a = l->answer[i], g = l->group[i];
        l->answer[i] = l->answer[k]; l->answer[k] = a;
        l->group[i] = l->group[k]; l->group[k] = g;
        t = p->ear_note[i]; p->ear_note[i] = p->ear_note[k]; p->ear_note[k] = t;
        t = p->ear_turn[i]; p->ear_turn[i] = p->ear_turn[k]; p->ear_turn[k] = t;
    }
    l->count = (uint8_t)q->parts;
    l->phrase[0] = l->phrase[1] = NO_KEY;
    l->notes = 0;
    l->told = false;
    l->turn = TURN_YOURS;
}

static void card_sound(agar_core *c, int card) {
    agar_practice *p = &c->practice;
    const agar_learn *l = &c->song.learn;
    int up[16], n, count;
    const agar_choice *all = agar_answers(SET_CHORDS, false, &count);
    agar_tune t;
    memset(&t, 0, sizeof t);
    n = agar_read_steps(all[l->answer[card]].notes, up);
    for (int i = 0; i < p->ear_turn[card]; i++) { int low = up[0] + 12; for (int k = 0; k + 1 < n; k++) up[k] = up[k + 1]; up[n - 1] = low; }
    for (int i = 0; i < n; i++) agar_tune_note(&t, .02 * i, p->ear_note[card] + up[i], 1.1, -8);
    agar_play_tune(c, &t);
    c->song.learn.turn = TURN_YOURS;
}

void agar_play_shut(agar_core *c) { c->song.learn.phrase[0] = c->song.learn.phrase[1] = NO_KEY; }

static int most_turns(const agar_learn *l) { return 2 * level_of(l)->parts + 1; }  // for a round without a mistake, more or less

static void turn_card(agar_core *c, int card) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR || l->have >> card & 1 || l->told) return;
    if (l->phrase[1] != NO_KEY) agar_play_shut(c);  // two were open
    if (l->phrase[0] == card) { agar_practice_stop(c); if (!l->group[card]) card_sound(c, card); return; }
    agar_practice_stop(c);
    if (!l->group[card]) card_sound(c, card);
    if (l->phrase[0] == NO_KEY) { l->phrase[0] = (uint8_t)card; return; }
    int first = l->phrase[0];
    l->notes++;
    if (l->answer[first] != l->answer[card] || (level_of(l)->how & NAMES && l->group[first] == l->group[card])) {
        l->phrase[1] = (uint8_t)card;
        agar_later(c, 1.5, THEN_SHUT);
        return;
    }
    l->have |= (uint16_t)(1u << first | 1u << card);
    l->phrase[0] = l->phrase[1] = NO_KEY;
    if (l->notes > most_turns(l) && !p->missed) { p->missed = true; l->streak = 0; }
    if (++l->done < l->count) return;
    if (p->missed) { p->memory.rank[LEARN_GAME - LEARN_HEAR][l->kind].slipped = 1; p->ear_run = 0; }
    agar_solved(c, 2.4);
}

int agar_play_fields(const agar_song *s, agar_field out[AGAR_FIELDS]) {
    const agar_learn *l = &s->learn;
    int n, count = cards(l), high = count == 8 ? 2 : 1;
    const agar_choice *all = agar_answers(SET_CHORDS, false, &n);
    for (int i = 0; i < count; i++) {
        agar_field *f = &out[i];
        const agar_choice *q = &all[l->answer[i] % n];
        bool found = l->have >> i & 1 || l->told, open = i == l->phrase[0] || i == l->phrase[1], says = found || (open && l->group[i]);
        memset(f, 0, sizeof *f);
        *f = (agar_field){.key = (uint8_t)(i / 4 * high * 16 + i % 4 * 4), .wide = 4, .high = (uint8_t)high, .color = found ? AGAR_COLOR(q->hue, 5) : open ? WHITE : AGAR_COLOR(14, 2), .item = (uint8_t)i};
        snprintf(f->name, sizeof f->name, "%s", says ? q->name : open ? "Listen" : "?");
        snprintf(f->label[0], sizeof f->label[0], "%s", says ? q->label : "");
    }
    return count;
}

// ---------------------------------------------------------------- Tap it back, and find beat 1

// row[0]: the rhythm. row[1]: what you tapped. now: 0 while Petri plays it, 1 when it is your turn, -1 when it is over
static bool finding(const agar_learn *l) { return l->kind == ABOUT_RHYTHM && level_of(l)->as > 9; }
static double step_long(const agar_learn *l) { return 16. / (l->row_steps ? l->row_steps : 16); }

static uint16_t some_rhythm(agar_core *c, int as, int steps) {
    static const uint8_t BEAT[7] = {1, 5, 13, 7, 15, 9, 1};
    for (;;) {
        unsigned row = 1;
        if (as == 2) { row = 0; for (int b = 0; b < 4; b++) row |= (unsigned)BEAT[agar_dice(c, 7)] << 4 * b; }
        else for (int i = 1; i < steps; i++) if (agar_dice(c, 100) < (as == 1 ? 45u : as == 5 ? 42u : 30u)) row |= 1u << i;
        int hits = __builtin_popcount(row);
        if (hits > 2 && hits < (steps == 8 ? 7 : 10) && !(as == 3 && !(row & ~0x1111u))) return (uint16_t)row;
    }
}

static void start_tap(agar_core *c) {
    // Grooves of 16 steps, the first one is the lowest bit: low notes, notes in the middle, high ones. None is the same again
    // after half a bar, or beat 3 would be as good as beat 1
    static const uint16_t GROOVE[5][3] = {{0x0081, 0x1010, 0x5555}, {0x0481, 0x1010, 0x5555}, {0x0141, 0x1010, 0x1111}, {0x0509, 0x1010, 0x5555}, {0x0401, 0x1010, 0xDDDD}};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    const agar_level *q = level_of(l);
    agar_practice_stop(c);
    int root = 48 + root_of(&c->song), loud = agar_loudness(c);
    double start = agar_next_bar(c), step = step_long(l);
    if (start - c->clock > 8) start = c->clock + .3 * agar_second(c);
    p->from = start;
    p->taps = 0;
    p->runs = true;
    l->row[1] = 0;
    l->now = 0;
    l->turn = TURN_LISTEN;
    if (finding(l)) {
        p->beats = 16 * 6;
        const uint16_t *g = GROOVE[l->what % 5];
        for (int i = 0; i < p->beats; i++) {
            int at = mod(i + p->late, 16);  // where it is in its bar
            if (q->as == 10) {
                if (at == 0) agar_cue_note(c, start + i, root - 12, loud + 8, 3, 0);
                if (l->row[0] >> at & 1) agar_cue_note(c, start + i, root + 12, loud - 6, .8, 0);
                continue;
            }
            if (g[0] >> at & 1) agar_cue_note(c, start + i, root - 12, loud + 6, 1.5, 0);
            if (g[1] >> at & 1) { agar_cue_note(c, start + i, root + 7, loud + 2, .6, 0); agar_cue_note(c, start + i, root + 12, loud + 2, .6, 0); }
            if (g[2] >> at & 1) agar_cue_note(c, start + i, root + 24, loud - 24, .3, 0);
        }
        return;
    }
    p->beats = 32;
    for (int i = 0; i < l->row_steps; i++) if (l->row[0] >> i & 1) agar_cue_note(c, start + i * step, root + 12, loud + 10, step * .9, 0);
    for (int b = 0; b < 8; b++) if (b % 4 == 0 || (!(q->how & DARK) && (l->row_steps % 4 == 0))) agar_cue_note(c, start + b * 4, root - 12, loud - (b % 4 ? 22 : 6), 1.5, 0);  // the click
}

static void ask_tap(agar_core *c, const agar_level *q) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int steps = q->as == 1 ? 8 : q->as == 5 ? 12 : q->as == 6 ? agar_dice(c, 2) ? 10 : 14 : 16;
    uint16_t was = l->row[0];
    l->row_steps = (uint8_t)steps;
    do l->row[0] = some_rhythm(c, q->as > 9 ? 3 : q->as, steps); while (l->row[0] == was);
    l->what = (uint8_t)agar_dice(c, 5);
    p->late = q->as == 12 ? 1 + (int)agar_dice(c, 15) : 4 * (1 + (int)agar_dice(c, 3));
    p->ear_thing[0] = SEE_BUILD + 108 + clamp(q->as > 9 ? 7 : q->as - 1, 0, 7);
    p->things = 1;
    l->count = 1;
    l->told = false;
    start_tap(c);
}

static void tapped(agar_core *c, int key) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    double at = c->clock - p->from;
    l->wave = (uint8_t)key;  // it is seen
    l->wave_ms = atomic_load(&c->now_ms) | 1;
    if (!p->runs || l->turn == TURN_RIGHT || p->then) return;
    if (!finding(l)) {
        agar_cue_note(c, c->clock, 48 + root_of(&c->song) + 12, agar_loudness(c) + 6, 1, 0);
        if (at > 16 - 1.5 && p->taps < COUNT(p->tap)) p->tap[p->taps++] = at - 16;
        return;
    }
    double place = fmod(at + p->late, 16), off = place > 8 ? place - 16 : place;
    if (fabs(off) < 1.6 || (off > 0 && off / agar_second(c) < .2)) {
        agar_part_done(c);
        agar_practice_stop(c);
        l->now = -1;
        agar_solved(c, 1.2);
        return;
    }
    l->minor = (uint8_t)(1 + (int)(place / 4 + .5) % 4);  // which beat it was
    agar_wrong(c, 0);
    if (l->shown) l->told = true;  // the lights in row 5 show the beats now
}

static uint16_t as_steps(const agar_practice *p, const agar_learn *l, double late, bool *clean) {  // your taps, if they all came so much late
    unsigned row = 0;
    *clean = true;
    for (int i = 0; i < p->taps; i++) {
        int at = (int)lround((p->tap[i] - late) / step_long(l));
        if (at < 0 || at >= l->row_steps || row >> at & 1) { *clean = false; continue; }
        row |= 1u << at;
    }
    return (uint16_t)row;
}

static void judge_tap(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    p->runs = false;
    l->now = -1;
    if (!p->taps) { l->turn = TURN_WAIT; return; }  // nobody is there. Again starts it once more
    int best = 1000;
    bool right = false;
    for (int ms = -40; ms <= 160 && !right; ms += 20) {  // fingers, cables and speakers all take some time
        bool clean;
        uint16_t row = as_steps(p, l, ms / 1000. * agar_second(c), &clean);
        int off = __builtin_popcount(row ^ l->row[0]) + !clean;
        if (off < best) { best = off; l->row[1] = row; }
        right = !off;
    }
    if (right) { agar_part_done(c); agar_solved(c, 1.2); return; }
    agar_wrong(c, 0);
    agar_later(c, 2.4, THEN_AGAIN);
}

// ---------------------------------------------------------------- Land on it

static int chords_of(const agar_song *s, agar_chord out[AGAR_PARTS]) {  // all of them, one bar each
    const agar_learn *l = &s->learn;
    agar_home_key k = agar_key_of(s, l->track);
    int n = 0, count;
    const agar_choice *all = agar_answers(SET_NUMERALS, k.minor, &count);
    for (int i = 0; i < l->picks; i++) {
        const char *name = level_of(l)->how & SEVENTHS ? all[l->pick[i] % count].notes : all[l->pick[i] % count].name;
        n += agar_read_chords(k, name, &out[n], 1);
    }
    return n;
}
static bool lands(const agar_song *s, const agar_chord *h, int note) {
    int as = level_of(&s->learn)->as;
    for (int i = 0; i < h->count; i++) {
        if (agar_pitch_class(h->note[i]) != mod(note, 12)) continue;
        if (as == 1 || (as == 2 && h->job[i] == JOB_ROOT) || (as >= 3 && h->job[i] == JOB_3RD) || (as == 4 && h->job[i] == JOB_7TH)) return true;
    }
    return false;
}

static void start_land(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    agar_chord all[AGAR_PARTS];
    agar_practice_stop(c);
    int n = chords_of(&c->song, all);
    double second = agar_second(c), start = agar_next_bar(c);
    l->have = l->down = 0;
    l->now = -1;
    p->taps = 0;
    p->bar = second * 1.4 > 16 ? 32 : 16;  // at least one and a half seconds for each
    if (!atomic_load(&c->running)) start += 8;  // half a bar to get ready
    p->from = start;
    p->beats = (int)(n * p->bar);
    p->runs = true;
    l->turn = TURN_YOURS;
    for (int i = 0; i < n; i++) {
        agar_tune t;
        memset(&t, 0, sizeof t);
        agar_chord_tune(&t, 0, &all[i], 1);
        for (int k = 0; k < t.count; k++) agar_cue_note(c, start + i * p->bar, t.note[k].note, agar_loudness(c) + t.note[k].velocity - 74, p->bar * .94, -1);
    }
}

static void ask_land(agar_core *c, const agar_level *q) {
    // Eight bars, by degree: 0 is home
    static const uint8_t WAY[2][8][8] = {{{0, 3, 4, 0, 0, 3, 4, 0}, {0, 5, 3, 4, 0, 5, 3, 4}, {0, 4, 5, 3, 0, 4, 5, 3}, {1, 4, 0, 5, 1, 4, 0, 0}, {5, 3, 0, 4, 5, 3, 0, 4}, {0, 2, 3, 4, 5, 1, 4, 0}, {0, 3, 1, 4, 2, 5, 1, 4}, {3, 4, 2, 5, 3, 1, 4, 0}},
        {{0, 3, 4, 0, 0, 3, 4, 0}, {0, 5, 2, 6, 0, 5, 2, 6}, {0, 6, 5, 4, 0, 6, 5, 4}, {1, 4, 0, 0, 1, 4, 0, 0}, {0, 3, 6, 2, 5, 1, 4, 0}, {0, 5, 3, 4, 0, 5, 3, 4}, {5, 6, 0, 0, 5, 6, 0, 0}, {0, 2, 5, 6, 0, 3, 4, 0}}};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int was = l->what, minor = agar_key_of(&c->song, l->track).minor;
    do l->what = (uint8_t)(1 + agar_dice(c, 8)); while (l->what == was);
    l->picks = 8;
    p->things = 0;
    for (int i = 0; i < 8; i++) {
        l->pick[i] = WAY[minor][l->what - 1][i];
        bool new = true;
        for (int k = 0; k < p->things; k++) new &= p->ear_thing[k] != SEE_BUILD + 80 + l->pick[i];
        if (new) p->ear_thing[p->things++] = SEE_BUILD + 80 + l->pick[i];
    }
    l->count = 8;
    l->told = false;
    (void)q;
    start_land(c);
}

static void land_key(agar_core *c, int key, int note) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (!p->runs || l->turn == TURN_RIGHT || p->then) return;
    p->taps++;
    double at = c->clock - p->from, early = fmin(2.5, .25 * agar_second(c)), late = fmax(5, .55 * agar_second(c));
    int i = (int)floor((at + early) / p->bar);
    if (i < 0 || i >= l->picks || at - i * p->bar > late || (l->have | l->down) >> i & 1) return;  // between the changes you are free
    agar_chord all[AGAR_PARTS];
    chords_of(&c->song, all);
    if (lands(&c->song, &all[i], note)) { l->have |= (uint16_t)(1u << i); agar_wave(c, key); }
    else { l->down |= (uint16_t)(1u << i); agar_shake(c, key); }
}

static int first_zero(unsigned row) { int i = 0; while (row >> i & 1) i++; return i; }
static void judge_land(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    p->runs = false;
    l->now = -1;
    if (!p->taps) { l->turn = TURN_WAIT; return; }  // nobody is there
    int got = __builtin_popcount(l->have);
    if (got == l->picks) { l->done = (uint8_t)(l->count - 1); agar_part_done(c); agar_solved(c, 1.5); return; }
    agar_wrong(c, clamp(first_zero(l->have), 0, p->things - 1));
    l->shown = false;
    agar_later(c, 3, THEN_AGAIN);
}

// ---------------------------------------------------------------- all of them

void agar_play_ask(agar_core *c) {
    agar_learn *l = &c->song.learn;
    const agar_level *q = level_of(l);
    l->have = l->down = l->notes = 0;
    l->limit = 0;
    l->signature = 0;
    l->written = l->picks = 0;
    l->staff = l->gone = false;
    l->minor = 0;
    switch (l->kind) {
        case ABOUT_INTERVALS: ask_closest(c, q, c->practice.asked ? c->practice.ear_root : NO_KEY); break;
        case ABOUT_CHORDS: ask_pairs(c, q); break;
        case ABOUT_RHYTHM: ask_tap(c, q); break;
        default: ask_land(c, q); break;
    }
}

void agar_play_again(agar_core *c) {
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT) return;
    if (l->kind == ABOUT_RHYTHM) { l->shown = l->told; start_tap(c); }
    else if (l->kind == ABOUT_PROGRESSIONS) start_land(c);
    else { c->practice.asked = 0; agar_practice_stop(c); agar_ear_ask(c); }
}

void agar_play_show(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int near = NO_KEY;
    p->tries = 1;
    if (l->turn != TURN_WRONG) agar_wrong(c, 0);
    l->shown = l->told = true;
    if (l->kind == ABOUT_INTERVALS) { closest(&c->song, &near); l->blink = (uint8_t)near; if (p->then == THEN_LATE) p->then = THEN_NOTHING; }
    if (l->kind == ABOUT_CHORDS) agar_later(c, 5, THEN_HEAR);
}

bool agar_play_key(agar_core *c, int key, int pitch) {
    agar_learn *l = &c->song.learn;
    if (l->kind == ABOUT_CHORDS) {
        agar_field all[AGAR_FIELDS];
        int n = agar_play_fields(&c->song, all);
        for (int i = 0; i < n; i++) if (key / 16 >= all[i].key / 16 && key / 16 < all[i].key / 16 + all[i].high && key % 16 / 4 == all[i].key % 16 / 4) { turn_card(c, i); agar_practice_say(c); break; }
        return true;
    }
    if (l->kind == ABOUT_RHYTHM) { if (key < 64) { tapped(c, key); agar_practice_say(c); } return true; }
    if (!agar_ear_plays(l, key)) return true;
    if (l->kind == ABOUT_INTERVALS) { closest_key(c, key); if (l->turn == TURN_RIGHT) c->practice.ear_root = key; } else land_key(c, key, pitch);
    agar_practice_say(c);
    return false;
}

void agar_play_tick(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (!p->runs || !agar_in_play(l)) return;
    double at = c->clock - p->from;
    int was = l->now;
    if (l->kind == ABOUT_PROGRESSIONS) {
        l->now = (int8_t)(at < 0 ? -1 : at >= p->beats ? l->picks - 1 : (int)(at / p->bar));
        if (l->now != was) { l->now_ms = atomic_load(&c->now_ms) | 1; c->dirty = true; }
        atomic_store(&p->beats_left, at < 0 ? clamp((int)ceil(-at / 4), 1, 9) : clamp((int)ceil((p->bar - fmod(at, p->bar)) / 4 - 1e-6), 1, 9));
        for (int i = 0; i < l->picks; i++) if (at - i * p->bar > fmax(5, .55 * agar_second(c)) && !((l->have | l->down) >> i & 1) && p->taps) l->down |= (uint16_t)(1u << i);
        if (at >= p->beats) judge_land(c);
        if (l->now != was || !p->runs) agar_practice_say(c);
        return;
    }
    atomic_store(&p->column[0], (uint8_t)(at < 0 ? NO_KEY : (int)(fmod(finding(l) ? at + p->late : at, 16) / step_long(l) + 1e-6)));
    if (finding(l)) {
        if (at > p->beats) { p->runs = false; l->now = -1; if (l->turn != TURN_RIGHT) l->turn = TURN_WAIT; agar_practice_say(c); }
        else if (l->turn == TURN_LISTEN) { l->turn = TURN_YOURS; agar_practice_say(c); }
        return;
    }
    l->now = at < 16 ? 0 : 1;
    if (l->now != was) { l->turn = l->now ? TURN_YOURS : TURN_LISTEN; agar_practice_say(c); }
    if (at > p->beats + .17 * agar_second(c)) { judge_tap(c); agar_practice_say(c); }
}

// ---------------------------------------------------------------- words

#define ASK(...) snprintf(w->ask, sizeof w->ask, __VA_ARGS__)
#define TELL(...) snprintf(w->tell, sizeof w->tell, __VA_ARGS__)

static void closest_words(const agar_learn *l, agar_words *w) {
    char from[5], to[5], low[24];
    int n;
    const agar_choice *all = agar_answers(SET_INTERVALS, false, &n);
    agar_spell(l->from, from);
    agar_spell(l->wanted, to);
    if (l->what) {
        snprintf(low, sizeof low, "%s", all[l->pick[0] % n].name);
        ASK("%s %s", low, l->what == 2 ? "down" : "up");
        TELL("From the yellow key, %s. The nearest key that has it", from);
    } else { ASK("The closest %s", to); TELL("The nearest one to the yellow key, up or down"); }
    if (l->turn == TURN_RIGHT) TELL("Yes, %s. Go on from there", to);
    else if (l->told && l->turn == TURN_WRONG) TELL("%s blinks", to);
    else if (l->turn == TURN_WRONG && l->minor) TELL("Right note, but another key is closer. It blinks");
    else if (l->turn == TURN_WRONG) TELL("%s", l->shown ? "That one blinks" : "Not that one. Try again");
    else if (!l->limit) snprintf(w->tell + strlen(w->tell), sizeof w->tell - strlen(w->tell), ". Take your time with the first one");
}

static void pairs_words(const agar_learn *l, agar_words *w) {
    int n;
    const agar_choice *all = agar_answers(SET_CHORDS, false, &n);
    bool names = level_of(l)->how & NAMES;
    ASK(names ? "Which name goes with which sound?" : "Which two are the same?");
    if (l->turn == TURN_RIGHT) TELL("Yes, all of them. %d turns", l->notes);
    else if (l->told) TELL("There they are. The next round comes in a moment");
    else if (l->phrase[1] != NO_KEY) TELL("Not the same. Turn %d", l->notes);
    else if (l->phrase[0] != NO_KEY) TELL(l->group[l->phrase[0]] ? "%s. Now find its sound" : "Now the other one%s", l->group[l->phrase[0]] ? all[l->answer[l->phrase[0]] % n].name : names ? ": its name" : "");
    else if (l->done) TELL("%d found, %d to go. Turn %d", l->done, l->count - l->done, l->notes);
    else TELL("Tap a card to turn it over. Done in %d turns or fewer counts as clean", most_turns(l));
}

static void tap_words(const agar_learn *l, agar_words *w) {
    if (finding(l)) {
        ASK("Where is beat 1?");
        if (l->turn == TURN_RIGHT) TELL("Yes, that was beat 1");
        else if (l->turn == TURN_WAIT) TELL("Again starts it once more");
        else if (l->turn == TURN_WRONG) TELL(l->told ? "That was beat %d. Row 5 shows the beats now, white is beat 1" : "That was beat %d. Listen on, and try again", l->minor);
        else TELL("Tap anywhere, just when it comes");
        return;
    }
    if (l->turn == TURN_RIGHT) { ASK("That was it"); TELL("Yes, every one"); }
    else if (l->turn == TURN_WRONG) { ASK("Not quite"); TELL("Rows 1 and 2 are the rhythm, rows 3 and 4 what you tapped. It comes again"); }
    else if (l->turn == TURN_WAIT) { ASK("Tap it back"); TELL("Again starts it once more. Then tap on any key"); }
    else if (l->now > 0) { ASK("Your turn"); TELL("Tap it back on any key, in time"); }
    else { ASK("Listen"); TELL("The next bar is yours"); }
}

static void land_words(const agar_song *s, agar_words *w) {
    static const char *const WHAT[5] = {"", "any of its notes", "its root", "its 3rd", "its 3rd or 7th"};
    const agar_learn *l = &s->learn;
    agar_chord all[AGAR_PARTS];
    char key[16];
    int n = chords_of(s, all);
    agar_key_name(agar_key_of(s, l->track), key);
    if (l->now >= 0 && l->now < n) ASK("%s", all[l->now].name); else ASK("Land on it, in %s", key);
    if (l->turn == TURN_RIGHT) TELL("Yes, all %d of them", l->picks);
    else if (l->turn == TURN_WRONG) TELL("%d of %d. The same chords once more", __builtin_popcount(l->have), l->picks);
    else if (l->turn == TURN_WAIT) TELL("Again starts it. Play %s when each chord comes", WHAT[level_of(l)->as % 5]);
    else TELL("When a chord comes, play %s first. Between them you are free", WHAT[level_of(l)->as % 5]);
}

void agar_play_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    if (l->kind == ABOUT_INTERVALS) closest_words(l, w);
    else if (l->kind == ABOUT_CHORDS) pairs_words(l, w);
    else if (l->kind == ABOUT_RHYTHM) tap_words(l, w);
    else land_words(s, w);
}

int agar_strip(const agar_song *s, agar_box out[AGAR_PARTS]) {
    const agar_learn *l = &s->learn;
    int n = 0;
    if (l->mode != LEARN_GAME) return 0;
    if (l->kind == ABOUT_PROGRESSIONS) {
        agar_chord all[AGAR_PARTS];
        n = chords_of(s, all);
        for (int i = 0; i < n; i++) {
            snprintf(out[i].name, sizeof out[i].name, "%s", all[i].name);
            out[i].state = l->have >> i & 1 ? BOX_RIGHT : l->down >> i & 1 ? BOX_WRONG : i == l->now ? BOX_NOW : BOX_LATER;
        }
    }
    if (l->kind == ABOUT_KEYS) for (int i = 0; i < l->written && n < AGAR_PARTS; i++) {
        bool given = l->note[i].part == GIVEN;
        int at = i - (l->note[0].part == GIVEN);
        bool got = given || (at >= 0 && l->have >> at & 1);
        if (got || l->told) agar_spell(l->note[i].name, out[n].name); else snprintf(out[n].name, sizeof out[n].name, "?");
        out[n++].state = given ? BOX_NOW : got ? BOX_RIGHT : BOX_LATER;
    }
    return n;
}

// ---------------------------------------------------------------- lights

static void view_tap(agar_core *c, const agar_learn *l, uint32_t now, agar_cell out[LEARN_KEYS]) {
    int column = atomic_load(&c->practice.column[0]), steps = l->row_steps ? l->row_steps : 16, each = 16 / steps;
    bool over = !finding(l) && (l->turn == TURN_WRONG || l->turn == TURN_RIGHT), flash = l->wave != NO_KEY && now - l->wave_ms < 140;
    for (int k = 0; k < 64; k++) {
        int x = k % 16 / each;
        uint8_t color = flash ? AGAR_COLOR(9, 5) : AGAR_COLOR(9, 1);
        if (over) {  // the rhythm above, yours below
            bool meant = l->row[0] >> x & 1, yours = l->row[1] >> x & 1;
            color = x >= steps ? 0 : k < 32 ? meant ? AGAR_COLOR(9, 6) : AGAR_COLOR(9, 1) : yours ? meant ? AGAR_COLOR(6, 6) : AGAR_COLOR(1, 6) : AGAR_COLOR(0, 1);
        }
        agar_put_cell(&out[k], atomic_load(&c->down[k]) ? WHITE : color, "", "");
    }
    for (int x = 0; x < 16; x++) {  // where the bar is. Not when that is the question
        int at = x / each;
        bool secret = finding(l) && !l->told && l->turn != TURN_RIGHT, beat = steps == 12 ? at % 3 == 0 : steps % 4 ? at % 2 == 0 : at % (steps / 4) == 0;
        uint8_t color = at >= steps || secret ? AGAR_COLOR(0, 1) : column == at ? finding(l) && at ? AGAR_COLOR(9, 6) : WHITE : l->now > 0 ? AGAR_COLOR(6, beat ? 4 : 1) : AGAR_COLOR(9, beat ? 4 : 1);
        agar_put_cell(&out[64 + x], color, "", "");
    }
}

static void view_land(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    static const char *const SHORT[4] = {"R", "3rd", "5th", "7th"};
    const agar_learn *l = &s->learn;
    agar_chord all[AGAR_PARTS];
    int n = chords_of(s, all), left = atomic_load(&c->practice.beats_left), at = clamp(l->now, 0, n ? n - 1 : 0);
    bool dark = level_of(l)->how & DARK && l->turn != TURN_WAIT && l->turn != TURN_WRONG;
    const agar_chord *h = &all[at], *next = left < 2 && l->now >= 0 && at + 1 < n ? &all[at + 1] : NULL;
    for (int k = 0; k < 80; k++) {
        int note = agar_learn_note(s, k);
        agar_put_cell(&out[k], AGAR_COLOR(0, 1), "", "");
        if (dark || !n) continue;
        for (int i = 0; i < h->count; i++) {
            if (agar_pitch_class(h->note[i]) != mod(note, 12)) continue;
            char name[5];
            bool wanted = lands(s, h, note);  // the ones to land on are bright
            agar_spell(h->note[i], name);
            agar_put_cell(&out[k], wanted ? (uint8_t)agar_job_color(h->job[i]) : AGAR_COLOR(agar_job_color(h->job[i]) / 8, 1), name, SHORT[h->job[i] & 3]);
        }
        if (next && now / 170 % 2 && lands(s, next, note)) out[k].color = WHITE;  // and those of the next one blink a beat ahead
    }
}

void agar_play_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    if (l->kind == ABOUT_RHYTHM) { view_tap(c, l, now, out); return; }
    if (l->kind == ABOUT_PROGRESSIONS) { view_land(c, s, now, out); return; }
    if (l->kind == ABOUT_INTERVALS) {
        char name[5];
        for (int k = 0; k < 64; k++) agar_put_cell(&out[k], AGAR_COLOR(0, 1), "", "");
        agar_view_clock(s, now, out);
        agar_spell(l->turn == TURN_RIGHT ? l->wanted : l->from, name);
        if (l->from_key < 64) agar_put_cell(&out[l->from_key], AGAR_COLOR(3, 7), name, "");
        return;
    }
    agar_field all[AGAR_FIELDS];
    int n = agar_play_fields(s, all);
    for (int k = 0; k < 80; k++) agar_put_cell(&out[k], 0, "", "");
    for (int i = 0; i < n; i++) for (int r = 0; r < all[i].high; r++) for (int x = 0; x < 4; x++) {
        // dark lines between the cards, where they would run into each other
        bool gap = x == 3 && all[i].color % 8 < 3;
        agar_put_cell(&out[all[i].key + r * 16 + x], gap ? (uint8_t)(all[i].color - 1) : all[i].color, r || x ? "" : all[i].label[0], "");
    }
}
