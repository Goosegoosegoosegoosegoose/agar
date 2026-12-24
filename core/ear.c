// The exercises by ear. Petri plays something and asks what it was, for each of the eight subjects. The answer is one of a
// few large fields that always have the same place, or a key to play. Every exercise has levels: a new one brings more
// answers or a harder way of asking, and comes by itself after five right ones in a row.
//
// A wrong answer is played too, and then the question again, so the two can be compared. After the second one the right
// answer shows itself.
#include "practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define RUN 5         // right in a row for the next level
#define PAUSE 1.3     // seconds to the next question
#define WHITE 7
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }

// ---------------------------------------------------------------- the answers there are

// Where it is on the grid: its column and row, both from 0, and how wide it is. All are two rows high, except for chords of a key.
typedef struct { const char *name, *label, *about; uint8_t hue, level, x, y; const char *notes; } answer;

// A column for every number, with the minor one under the major one.
static const answer INTERVALS[12] = {
    {"Minor 2nd", "m2", "1 half step", 11, 3, 1, 3, "1"}, {"Major 2nd", "M2", "2 half steps", 11, 3, 1, 0, "2"}, {"Minor 3rd", "m3", "3 half steps", 14, 2, 3, 3, "3"}, {"Major 3rd", "M3", "4 half steps", 14, 1, 3, 0, "4"},
    {"Perfect 4th", "P4", "5 half steps", 11, 2, 5, 0, "5"}, {"Tritone", "TT", "6 half steps", 1, 5, 6, 3, "6"}, {"Perfect 5th", "P5", "7 half steps", 9, 1, 7, 0, "7"}, {"Minor 6th", "m6", "8 half steps", 11, 4, 9, 3, "8"},
    {"Major 6th", "M6", "9 half steps", 11, 4, 9, 0, "9"}, {"Minor 7th", "m7", "10 half steps", 6, 5, 11, 3, "10"}, {"Major 7th", "M7", "11 half steps", 6, 5, 11, 0, "11"}, {"Octave", "P8", "12 half steps", 3, 1, 13, 0, "12"}};
// Those with a major 3rd above, those with a minor 3rd below.
static const answer SCALES[8] = {
    {"Major", "Major", "The bright one with seven notes", 3, 1, 0, 0, "0 2 4 5 7 9 11 12"}, {"Major pentatonic", "Maj Penta", "Major without its 4th and 7th", 2, 2, 4, 0, "0 2 4 7 9 12"},
    {"Whole tone", "Whole", "Only whole steps, so nothing feels like home", 5, 4, 8, 0, "0 2 4 6 8 10 12"}, {"Chromatic", "Chromatic", "All twelve notes, a half step apart", 0, 4, 12, 0, "0 1 2 3 4 5 6 7 8 9 10 11 12"},
    {"Minor", "Minor", "The dark one with seven notes", 11, 1, 0, 3, "0 2 3 5 7 8 10 12"}, {"Minor pentatonic", "Min Penta", "Minor without its 2nd and 6th", 9, 2, 4, 3, "0 3 5 7 10 12"},
    {"Blues", "Blues", "Minor pentatonic with a note squeezed in", 12, 3, 8, 3, "0 3 5 6 7 10 12"}, {"Harmonic minor", "Harm Min", "Minor with a wide step before the top", 14, 3, 12, 3, "0 2 3 5 7 8 11 12"}};
static const answer HOMES[2] = {{"Major", "Major", "Its 3rd is 4 half steps above home", 3, 1, 0, 0, ""}, {"Minor", "Minor", "Its 3rd is 3 half steps above home", 11, 1, 8, 0, ""}};
// Three notes above, four below.
static const answer CHORDS[8] = {
    {"Major", "Major", "Root, major 3rd, 5th", 3, 1, 0, 0, "0 4 7"}, {"Minor", "Minor", "Root, minor 3rd, 5th", 11, 1, 4, 0, "0 3 7"}, {"Diminished", "Dim", "Two minor 3rds on top of each other", 1, 2, 8, 0, "0 3 6"}, {"Augmented", "Aug", "Two major 3rds on top of each other", 5, 2, 12, 0, "0 4 8"},
    {"Dominant 7th", "7", "Major with a minor 7th. It wants to go on", 2, 3, 0, 3, "0 4 7 10"}, {"Major 7th", "maj7", "Major with a major 7th. Soft and bright", 14, 3, 4, 3, "0 4 7 11"},
    {"Minor 7th", "m7", "Minor with a minor 7th. Soft and dark", 9, 4, 8, 3, "0 3 7 10"}, {"Half diminished", "m7b5", "Diminished with a minor 7th", 12, 4, 12, 3, "0 3 6 10"}};
// The degrees of a key, each in its own column. Home is yellow, what leads home is green.
static const answer NUMERALS[2][7] = {
    {{"I", "I", "Home", 3, 4, 1, 0, ""}, {"ii", "ii", "It leads to V", 11, 3, 3, 0, ""}, {"iii", "iii", "Two notes of home, but dark", 14, 3, 5, 0, ""}, {"IV", "IV", "Away from home", 9, 1, 7, 0, ""}, {"V", "V", "It wants to go home", 6, 1, 9, 0, ""}, {"vi", "vi", "The minor chord next to home", 12, 2, 11, 0, ""}, {"", "", "", 0, 99, 13, 0, ""}},
    {{"i", "i", "Home", 3, 4, 1, 0, ""}, {"", "", "", 0, 99, 3, 0, ""}, {"III", "III", "The major chord with the same notes as home", 14, 3, 5, 0, ""}, {"iv", "iv", "Away from home", 9, 1, 7, 0, ""}, {"V", "V", "It wants to go home", 6, 1, 9, 0, ""}, {"VI", "VI", "Bright, a step above V", 12, 2, 11, 0, ""}, {"VII", "VII", "A whole step under home", 2, 3, 13, 0, ""}}};
// From the brightest to the darkest.
static const answer MODES[7] = {
    {"Lydian", "Lydian", "Major with a raised 4th", 3, 3, 1, 0, "0 2 4 6 7 9 11 12"}, {"Major", "Major", "The plain bright one", 2, 4, 3, 0, "0 2 4 5 7 9 11 12"}, {"Mixolydian", "Mixolyd", "Major with a lowered 7th", 14, 2, 5, 0, "0 2 4 5 7 9 10 12"},
    {"Dorian", "Dorian", "Minor with a raised 6th", 6, 1, 7, 0, "0 2 3 5 7 9 10 12"}, {"Minor", "Minor", "The plain dark one", 9, 4, 9, 0, "0 2 3 5 7 8 10 12"}, {"Phrygian", "Phrygian", "Minor with a lowered 2nd", 11, 1, 11, 0, "0 1 3 5 7 8 10 12"},
    {"Locrian", "Locrian", "Phrygian with a lowered 5th", 12, 5, 13, 0, "0 1 3 5 6 8 10 12"}};

static const char *const LEVELS[AGAR_SUBJECTS][8] = {
    {"The 1st, 3rd and 5th note", "The first five notes", "The whole scale", "Above or below the root", "All twelve notes", "Two notes after the root"},
    {"Major 3rd, 5th, octave", "Minor 3rd and 4th too", "2nds too", "6ths too", "7ths and the tritone too", "Downward too", "Both notes at once"},
    {"Major or minor", "The two pentatonics too", "Blues and harmonic minor too", "Whole tone and chromatic too"},
    {"Chords that come home", "A melody that comes home", "Chords that stop before home", "A melody that stops before home"},
    {"Major or minor", "Diminished and augmented too", "Major with a 7th too", "Minor with a 7th too", "Any note lowest, all at once"},
    {"One chord after home: two to choose from", "Three to choose from", "Five to choose from", "Two chords after home", "Three chords after home"},
    {"Dorian or Phrygian", "Mixolydian too", "Lydian too", "Major and minor too", "Locrian too"},
    {"Two short ones", "Four short ones", "Four long ones", "The same number of hits", "The same rhythm, turned"}};

int agar_ear_levels(int subject) {
    int n = 0;
    subject = clamp(subject, 0, AGAR_SUBJECTS - 1);
    while (n < 8 && LEVELS[subject][n]) n++;
    return n;
}
const char *agar_ear_level(int subject, int level) { return LEVELS[clamp(subject, 0, AGAR_SUBJECTS - 1)][clamp(level, 1, agar_ear_levels(subject)) - 1]; }

bool agar_ear_chooses(const agar_learn *l) { return l->mode == LEARN_HEAR && l->kind != ABOUT_NOTES && !(l->kind == ABOUT_KEYS && l->level > 2); }

static const agar_track *our_track(const agar_song *s) { return &s->p.t[s->learn.track]; }

static const answer *answers(const agar_song *s, int *count) {
    const agar_learn *l = &s->learn;
    switch (l->kind) {
        case ABOUT_INTERVALS: *count = 12; return INTERVALS;
        case ABOUT_SCALES: *count = 8; return SCALES;
        case ABOUT_KEYS: *count = l->level < 3 ? 2 : 0; return HOMES;
        case ABOUT_CHORDS: *count = 8; return CHORDS;
        case ABOUT_PROGRESSIONS: *count = 7; return NUMERALS[agar_key_of(s, l->track).minor];
        case ABOUT_SOLOS: *count = 7; return MODES;
        default: *count = 0; return HOMES;
    }
}

int agar_ear_fields(const agar_song *s, agar_field out[AGAR_FIELDS]) {
    const agar_learn *l = &s->learn;
    int n, count = 0;
    const answer *all = answers(s, &n);
    for (int i = 0; i < n; i++) {
        if (all[i].level > l->level) continue;
        agar_field *f = &out[count++];
        memset(f, 0, sizeof *f);
        int wide = l->kind == ABOUT_KEYS ? 8 : l->kind == ABOUT_SCALES || l->kind == ABOUT_CHORDS ? 4 : 2;
        *f = (agar_field){.key = (uint8_t)(all[i].y * 16 + all[i].x), .wide = (uint8_t)wide, .high = l->kind == ABOUT_PROGRESSIONS || l->kind == ABOUT_SOLOS || l->kind == ABOUT_KEYS ? 4 : 2, .color = AGAR_COLOR(all[i].hue, 5), .item = (uint8_t)i};
        snprintf(f->name, sizeof f->name, "%s", all[i].name);
        snprintf(f->label[0], sizeof f->label[0], "%s", all[i].label);
        snprintf(f->about, sizeof f->about, "%s", all[i].about);
    }
    for (int i = 0; l->kind == ABOUT_RHYTHM && i < 4 && l->row[i]; i++) {
        static const uint8_t HUES[4] = {9, 14, 2, 12};
        agar_field *f = &out[count++];
        memset(f, 0, sizeof *f);
        *f = (agar_field){.key = (uint8_t)(i * 16), .wide = 16, .high = 1, .color = AGAR_COLOR(HUES[i], 5), .item = (uint8_t)i};
    }
    return count;
}

// ---------------------------------------------------------------- what is played

static void note(agar_tune *t, double at, int pitch, double length, int louder) {
    if (t->count == COUNT(t->note)) return;
    while (pitch < 24) pitch += 12;
    while (pitch > 108) pitch -= 12;
    t->note[t->count].at = (float)at;
    t->note[t->count].length = (float)length;
    t->note[t->count].note = (int16_t)pitch;
    t->note[t->count].velocity = (uint8_t)clamp(64 + louder, 0, 127);  // around the track's own
    t->note[t->count++].event = 0;
    if (at + length > t->length) t->length = at + length;
}
static int read(const char *notes, int out[16]) {  // "0 4 7"
    int n = 0;
    for (char *end; *notes && n < 16; notes = end) { out[n] = (int)strtol(notes, &end, 10); if (end == notes) break; n++; }
    return n;
}

static void play_chord(agar_tune *t, double at, const agar_chord *h, double length) {  // F3 to E4, so the chords move in small steps
    int root = agar_pitch_class(h->root);
    note(t, at, 36 + root + (root < 4 ? 12 : 0), length, -10);
    for (int i = 0; i < h->count; i++) note(t, at, 53 + mod(agar_pitch_class(h->note[i]) - 5, 12), length, -22);
}
static double play_chords(agar_tune *t, double at, agar_home_key k, const char *numerals, double each) {
    agar_chord all[8];
    int n = agar_read_chords(k, numerals, all, 8);
    for (int i = 0; i < n; i++, at += each) play_chord(t, at, &all[i], each * .94);
    return at;
}

// The question as it would sound with this answer. For chords of a key: the first one after home that wasn't found yet.
static double play_answer(agar_core *c, agar_tune *t, double at, int choice, bool all) {
    agar_practice *p = &c->practice;
    const agar_learn *l = &c->song.learn;
    int up[16], n, count;
    const answer *list = answers(&c->song, &count);
    if (l->kind != ABOUT_NOTES && (choice < 0 || choice >= count)) return at;
    switch (l->kind) {
        case ABOUT_NOTES: {
            note(t, at, p->ear_root, .7, 0);
            at += .75;
            for (int i = 0; i < l->count; i++, at += .75) note(t, at, p->ear_note[i], .7, 0);
            return at;
        }
        case ABOUT_INTERVALS: {
            int far = choice + 1, first = p->ear_way == 1 ? p->ear_root + far : p->ear_root, second = p->ear_way == 1 ? p->ear_root : p->ear_root + far;
            note(t, at, first, p->ear_way == 2 ? 1.5 : .75, 0);
            if (p->ear_way != 2) at += .8;
            note(t, at, second, p->ear_way == 2 ? 1.5 : .9, 0);
            return at + (p->ear_way == 2 ? 1.6 : 1);
        }
        case ABOUT_SCALES: {
            n = read(list[choice].notes, up);
            double each = n > 9 ? .17 : .23;
            for (int i = 0; i < 2 * n - 1; i++, at += each) note(t, at, p->ear_root + up[i < n ? i : 2 * n - 2 - i], i == 2 * n - 2 ? .7 : each * .95, i ? 0 : 8);
            return at + .5;
        }
        case ABOUT_CHORDS: {
            n = read(list[choice].notes, up);
            for (int i = 0; i < p->ear_way; i++) { int low = up[0] + 12; for (int k = 0; k + 1 < n; k++) up[k] = up[k + 1]; up[n - 1] = low; }  // the lowest note goes on top
            if (l->level < 5) for (int i = 0; i < n; i++, at += .24) note(t, at, p->ear_root + up[i], .23, 0);
            for (int i = 0; i < n; i++) note(t, at, p->ear_root + up[i], 1.3, -8);
            return at + 1.4;
        }
        case ABOUT_PROGRESSIONS: {
            agar_home_key k = agar_key_of(&c->song, l->track);
            at = play_chords(t, at, k, list[0].name, 1);
            for (int i = 0; i < l->count && (all || i <= l->done); i++) at = play_chords(t, at, k, list[!all && i == l->done ? choice : l->answer[i]].name, 1);
            return at;
        }
        case ABOUT_SOLOS: {  // a phrase with all of its notes over a low root
            static const int8_t PHRASE[3][14] = {{0, 1, 2, 3, 4, 5, 6, 7, 6, 4, 2, 1, 0, -1}, {0, 2, 4, 3, 5, 6, 4, 3, 2, 1, 0, -1}, {0, 4, 5, 6, 7, 5, 3, 2, 1, 0, -1}};
            read(list[choice].notes, up);
            const int8_t *way = PHRASE[p->ear_way % 3];
            double from = at;
            for (; *way >= 0; way++, at += .27) note(t, at, p->ear_root + up[*way], way[1] < 0 ? 1 : .26, 0);
            at += .75;
            note(t, from, p->ear_root - 12, at - from, -12);
            return at + .1;
        }
        default: return at;
    }
}

// Major or minor, and where is home? Chords or a melody, in a key of its own.
static double play_home(agar_core *c, agar_tune *t, double at, bool minor) {
    static const char *const CHORDS_HOME[2][3] = {{"I IV V I", "vi IV V I", "I ii V I"}, {"i iv V i", "VI iv V i", "i VI V i"}}, *const NOT_HOME[2][3] = {{"IV V7", "ii V7", "IV ii V7"}, {"iv V7", "VI V7", "iv VI V7"}};
    static const int8_t HOME[3][12] = {{4, 2, 0, 1, 2, 3, 1, 0, 99}, {0, 1, 2, 4, 5, 4, 2, 1, 0, 99}, {2, 3, 4, 5, 4, 2, 1, 0, 99}}, AWAY[3][12] = {{0, 2, 4, 5, 3, 2, 1, 99}, {4, 5, 4, 3, 2, 3, 1, 99}, {2, 1, 0, 2, 4, 3, 1, -1, 99}};
    static const int8_t UP[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
    agar_practice *p = &c->practice;
    int level = c->song.learn.level, way = p->ear_way % 3;
    agar_home_key k = {agar_best_name(mod(p->ear_root, 12), minor), minor};
    if (level % 2) return play_chords(t, at, k, (level == 1 ? CHORDS_HOME : NOT_HOME)[minor][way], .85);
    for (const int8_t *q = (level == 2 ? HOME : AWAY)[way]; *q < 99; q++, at += .34) note(t, at, p->ear_root + (*q < 0 ? -1 : UP[minor][*q]), q[1] == 99 ? .9 : .33, 0);
    return at + .6;
}

static void question(agar_core *c, agar_tune *t) {
    memset(t, 0, sizeof *t);
    const agar_learn *l = &c->song.learn;
    double at = l->kind == ABOUT_KEYS ? play_home(c, t, 0, c->practice.ear_minor) : play_answer(c, t, 0, l->answer[0], true);
    if (at > t->length) t->length = at;
}

static void sound(agar_core *c, const agar_tune *t) {
    double second = agar_second(c), start = c->clock + .06 * second;
    for (int i = 0; i < t->count; i++) agar_cue_note(c, start + t->note[i].at * second, t->note[i].note, agar_loudness(c) + t->note[i].velocity - 64, t->note[i].length * second, 0);
    agar_cue_note(c, start + t->length * second, ONLY_LIGHTS, 1, 0, -1);
    c->song.learn.turn = TURN_LISTEN;
}

static void sound_rhythm(agar_core *c, int which) {  // two bars. The low note is the first beat
    agar_practice *p = &c->practice;
    const agar_learn *l = &c->song.learn;
    int steps = l->row_steps, root = 48 + our_track(&c->song)->v[AP_ROOT];
    double start = agar_next_bar(c), step = 16. / steps;
    if (start - c->clock > 8) start = c->clock + .06 * agar_second(c);  // too long to wait
    p->lanes = 1;
    p->lane[0] = (agar_lane){.hits = l->row[which], .length = (uint8_t)steps, .step = (float)step, .from = 0, .to = 32};
    p->rhythm_from = start;
    for (int i = 0; i < 2 * steps; i++) {
        if (i % steps == 0) agar_cue_note(c, start + i * step, root - 12, agar_loudness(c) - 6, 3, 0);
        if (l->row[which] >> i % steps & 1) agar_cue_note(c, start + i * step, root + 12, agar_loudness(c) + 10, step * .9, 0);
    }
    agar_cue_note(c, start + 32, ONLY_LIGHTS, 1, 0, -1);
    c->song.learn.turn = TURN_LISTEN;
}

void agar_ear_play(agar_core *c) {
    agar_practice_stop(c);
    if (c->song.learn.kind == ABOUT_RHYTHM) sound_rhythm(c, c->song.learn.answer[0]); else sound(c, &c->practice.heard);
}

// ---------------------------------------------------------------- asking

static uint16_t spread(int hits, int steps, int turn) {  // as Pulses and Rotate do it
    unsigned out = 0;
    for (int i = 0; i < steps; i++) if (i * hits % steps < hits) out |= 1u << (i + turn) % steps;
    return (uint16_t)out;
}

static void ask_rhythm(agar_core *c) {
    // Five hits in 16 steps: old rhythms of West Africa, Cuba and Brazil
    static const uint16_t FIVE[6] = {0x1449, 0x1489, 0x2449, 0x4449, 0x1451, 0x0C49};
    static const int8_t SHORT[5] = {2, 3, 4, 5, 6}, LONG_[6] = {3, 4, 5, 6, 7, 9};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int rows = l->level == 1 ? 2 : 4, hits = (int[]){3, 5, 7}[agar_dice(c, 3)];
    l->row_steps = l->level < 3 ? 8 : 16;
    memset(l->row, 0, sizeof l->row);
    for (int i = 0; i < rows; i++) for (int tries = 0; tries < 200; tries++) {
        uint16_t q = l->level < 3 ? spread(SHORT[agar_dice(c, 5)], 8, 0) : l->level == 3 ? spread(LONG_[agar_dice(c, 6)], 16, 0) : l->level == 4 ? FIVE[agar_dice(c, 6)] : spread(hits, 16, (int)agar_dice(c, 16));
        bool other = true;
        for (int k = 0; k < i; k++) other &= l->row[k] != q;
        if (!other) continue;
        l->row[i] = q;
        break;
    }
    l->answer[0] = (uint8_t)agar_dice(c, (uint32_t)rows);
    p->ear_thing[0] = EAR_RHYTHM + l->level - 1;
}

static unsigned notes_asked(const agar_song *s, const agar_lesson *t) {  // half steps above the root, from 1 to 12, one bit each
    const agar_learn *l = &s->learn;
    unsigned out = 0;
    if (l->level > 4) return 0x1FFE;
    for (int i = 1; i <= t->count; i++)
        if (l->level > 2 || (l->level == 1 ? i == 2 || i == 4 || i == t->count : i < 5)) out |= 1u << (i == t->count ? 12 : t->note[i].up);
    return out;
}

static void ask_note(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    agar_teach(&c->song, &c->lesson);
    int root = our_track(&c->song)->v[AP_ROOT];
    unsigned allowed = notes_asked(&c->song, &c->lesson);
    p->ear_root = 48 + root + 12 * clamp(c->song.keys_octave, -1, 2);
    l->count = l->level == 6 ? 2 : 1;
    int before = 0;
    for (int i = 0; i < l->count; i++) {
        int up = agar_choose(c, EAR_NOTE, 12, (allowed >> 1) & 0xFFF & ~(i ? 1u << (before - 1) : 0)) + 1;
        p->ear_thing[i] = EAR_NOTE + up - 1;
        p->ear_note[i] = p->ear_root + up - (l->level > 3 && agar_dice(c, 2) ? up == 12 ? 24 : 12 : 0);
        l->answer[i] = (uint8_t)mod(root + up, 12);
        before = up;
    }
    l->from_key = NO_KEY;
    for (int k = 0; k < 80; k++) if (agar_learn_note(&c->song, k) == p->ear_root) l->from_key = (uint8_t)k;
    if (l->from_key == NO_KEY) for (int k = 0; k < 80; k++) if (mod(agar_learn_note(&c->song, k), 12) == root) l->from_key = (uint8_t)k;
}

void agar_ear_ask(agar_core *c) {
    static const int THINGS[AGAR_SUBJECTS] = {EAR_NOTE, EAR_INTERVAL, EAR_SCALE, EAR_KEY, EAR_CHORD, EAR_NUMERAL, EAR_MODE, EAR_RHYTHM};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    uint8_t was = l->answer[0];
    int was_root = p->ear_root;
    l->blink = l->from_key = l->picked = NO_KEY;
    l->shown = false;
    l->done = 0;
    l->count = 1;
    p->tries = 0;
    p->missed = false;
    if (l->kind == ABOUT_NOTES) ask_note(c);
    else if (l->kind == ABOUT_RHYTHM) ask_rhythm(c);
    else for (int again = 0; again < 5; again++) {  // hardly ever the same one twice
        p->ear_root = 50 + (int)agar_dice(c, 12);
        p->ear_way = 0;
        if (l->kind == ABOUT_KEYS) {
            p->ear_way = (int)agar_dice(c, 3);
            p->ear_minor = agar_dice(c, 2);
            l->answer[0] = (uint8_t)(l->level < 3 ? p->ear_minor : mod(p->ear_root, 12));
            p->ear_thing[0] = EAR_KEY + (l->level > 2 ? 2 : 0) + p->ear_minor;
            l->wanted = agar_best_name(mod(p->ear_root, 12), p->ear_minor);
            l->minor = p->ear_minor;
            break;
        }
        int n;
        const answer *all = answers(&c->song, &n);
        unsigned allowed = 0;
        for (int i = 0; i < n; i++) if (all[i].level <= l->level) allowed |= 1u << i;
        if (l->kind == ABOUT_INTERVALS) p->ear_way = l->level < 6 ? 0 : l->level == 6 ? (int)agar_dice(c, 2) : 2;
        if (l->kind == ABOUT_CHORDS && l->level == 5) p->ear_way = (int)agar_dice(c, 3);
        if (l->kind == ABOUT_SOLOS) p->ear_way = (int)agar_dice(c, 3);
        if (l->kind == ABOUT_PROGRESSIONS && l->level > 3) l->count = (uint8_t)(l->level - 2);
        for (int i = 0; i < l->count; i++) {
            unsigned but = i ? 1u << l->answer[i - 1] : l->kind == ABOUT_PROGRESSIONS ? 1u : 0;  // a chord never comes twice in a row
            l->answer[i] = (uint8_t)agar_choose(c, THINGS[l->kind], n, allowed & ~but);
            p->ear_thing[i] = THINGS[l->kind] + l->answer[i];
        }
        if (l->answer[0] != was || __builtin_popcount(allowed) < 3 || p->ear_root != was_root) break;
    }
    l->busy = atomic_load(&c->running);
    if (l->kind != ABOUT_RHYTHM) question(c, &p->heard);
    l->runs = p->memory.item[p->ear_thing[0]].run;
    agar_ear_play(c);
}

void agar_ear_begin(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int most = agar_ear_levels(l->kind);
    l->reached = (uint8_t)clamp(p->memory.ear[l->kind].reached, 1, most + 1);
    l->level = (uint8_t)clamp(p->memory.ear[l->kind].level, 1, most);
    l->best = p->memory.ear[l->kind].best;
    p->ear_run = 0;
    p->ear_track = l->track;
    for (int i = 0; i < AGAR_TRACKS && !agar_sings(&c->song.p.t[p->ear_track]); i++) p->ear_track = i;
    if (!agar_sings(&c->song.p.t[p->ear_track])) p->ear_track = l->track;
    agar_ear_ask(c);
}

// ---------------------------------------------------------------- answering

static void solved(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int most = agar_ear_levels(l->kind);
    l->turn = TURN_RIGHT;
    l->picked = NO_KEY;
    l->blink = NO_KEY;
    l->fresh = false;
    if (!p->missed) {
        l->streak++;
        p->ear_run++;
        if (l->streak > p->memory.ear[l->kind].best) p->memory.ear[l->kind].best = l->streak;
        l->best = p->memory.ear[l->kind].best;
        for (int i = 0; i < l->count; i++) agar_right(c, p->ear_thing[i]);
        if (p->ear_run >= RUN) {
            p->ear_run = 0;
            if (l->level + 1 > l->reached) { l->reached = p->memory.ear[l->kind].reached = (uint8_t)(l->level + 1); l->fresh = true; agar_keep_memory(c); }
            if (l->fresh && l->level < most) { l->level++; p->memory.ear[l->kind].level = l->level; }
        }
    }
    agar_later(c, l->fresh ? 2.8 : PAUSE, THEN_HEAR);
}

static void wrong(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    l->turn = TURN_WRONG;
    l->streak = 0;
    p->ear_run = 0;
    if (!p->missed) agar_missed(c, p->ear_thing[l->done]);
    p->missed = true;
    if (++p->tries > 1) l->shown = true;
}

static void show_key(agar_core *c, int from) {  // the key that is meant
    agar_learn *l = &c->song.learn;
    int least = 1000;
    l->blink = NO_KEY;
    if (from == NO_KEY) from = 40;
    for (int k = 0; l->shown && !agar_ear_chooses(l) && k < 80; k++) {
        int away = abs(k / 16 - from / 16) * 2 + abs(k % 16 - from % 16);
        if (mod(agar_learn_note(&c->song, k), 12) != l->answer[l->done] || away >= least) continue;
        least = away;
        l->blink = (uint8_t)k;
    }
}

void agar_ear_show(agar_core *c) {
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT) return;
    c->practice.tries = 1;
    wrong(c);
    l->picked = NO_KEY;
    show_key(c, l->from_key);
}

static void choose(agar_core *c, int choice) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR) return;
    agar_practice_stop(c);
    if (choice == l->answer[l->done]) {
        l->picked = NO_KEY;
        l->turn = TURN_YOURS;
        if (++l->done == l->count) solved(c);
        return;
    }
    l->picked = (uint8_t)choice;
    l->picked_ms = atomic_load(&c->now_ms) | 1;
    wrong(c);
    if (l->kind == ABOUT_RHYTHM) { sound_rhythm(c, choice); l->turn = TURN_WRONG; agar_later(c, 38 / agar_second(c), THEN_AGAIN); return; }
    agar_tune t;  // yours, and then the question once more
    memset(&t, 0, sizeof t);
    double at = l->kind == ABOUT_KEYS ? play_home(c, &t, .1, choice) : play_answer(c, &t, .1, choice, false);
    at += .45;
    for (int i = 0; i < p->heard.count; i++) note(&t, at + p->heard.note[i].at, p->heard.note[i].note, p->heard.note[i].length, p->heard.note[i].velocity - 64);
    t.length = at + p->heard.length;
    sound(c, &t);
    l->turn = TURN_WRONG;
}

static void set_level(agar_core *c, int level) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    char was[4], now[4];
    snprintf(was, sizeof was, "%d", l->level % 100);
    snprintf(now, sizeof now, "%d", level % 100);
    bool other = level != l->level;
    if (other) {
        l->level = p->memory.ear[l->kind].level = (uint8_t)level;
        p->ear_run = 0;
        agar_keep_memory(c);
        agar_practice_stop(c);
        agar_ear_ask(c);
    }
    agar_practice_say(c);
    agar_tell(&c->song, "Level", was, now);
    snprintf(c->song.answer.who, sizeof c->song.answer.who, "%s", agar_ear_level(l->kind, level));
}

bool agar_ear_key(agar_core *c, int key, int pitch) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (key >= EAR_AGAIN) { if (l->turn != TURN_RIGHT && !p->then) { agar_ear_play(c); agar_practice_say(c); } return true; }
    if (key >= 80) { if (key - 80 < agar_ear_levels(l->kind)) set_level(c, key - 79); return true; }
    if (agar_ear_chooses(l)) {
        agar_field all[AGAR_FIELDS];
        int n = agar_ear_fields(&c->song, all);
        for (int i = 0; i < n; i++) {
            if (key / 16 < all[i].key / 16 || key / 16 >= all[i].key / 16 + all[i].high || key % 16 < all[i].key % 16 || key % 16 >= all[i].key % 16 + all[i].wide) continue;
            choose(c, all[i].item);
            agar_practice_say(c);
            break;
        }
        return true;
    }
    if (l->turn == TURN_RIGHT || p->then) return false;  // it was answered. The key plays anyway
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    if (mod(pitch, 12) == l->answer[l->done]) {
        l->blink = NO_KEY;
        l->turn = TURN_YOURS;
        if (++l->done == l->count) { agar_wave(c, key); solved(c); } else show_key(c, key);
    } else {
        agar_shake(c, key);
        wrong(c);
        show_key(c, key);
        agar_later(c, .8, THEN_AGAIN);
    }
    agar_practice_say(c);
    return false;
}

// ---------------------------------------------------------------- words

static void name_note(const agar_song *s, int pc, char out[24]) {  // "E, the major 3rd"
    agar_lesson t;
    agar_teach(s, &t);
    const agar_degree *d = agar_find_degree(&t, pc);
    int up = mod(pc - our_track(s)->v[AP_ROOT], 12);
    char low[16];
    snprintf(low, sizeof low, "%s", up ? INTERVALS[up - 1].name : "Root");
    low[0] = (char)(low[0] | 0x20);  // in the middle of a sentence
    snprintf(out, 24, "%s, the %s", d ? d->name : AGAR_NOTE_NAMES[pc], low);
}

void agar_ear_words(const agar_song *s, agar_words *w) {
    static const char *const ASK[AGAR_SUBJECTS] = {"Which note was that?", "Which interval?", "Which scale?", "Major or minor?", "Which chord?", "Which chord?", "Which mode?", "Which rhythm?"};
    const agar_learn *l = &s->learn;
    int n, most = agar_ear_levels(l->kind);
    const answer *all = answers(s, &n);
    char one[24], key[16];
    bool keys = !agar_ear_chooses(l);
    snprintf(w->ask, sizeof w->ask, "%s", ASK[l->kind % AGAR_SUBJECTS]);
    if (l->kind == ABOUT_NOTES && l->count > 1) snprintf(w->ask, sizeof w->ask, "Which two notes?");
    if (l->kind == ABOUT_KEYS && keys) snprintf(w->ask, sizeof w->ask, "Where is home?");
    if (l->kind == ABOUT_PROGRESSIONS && l->count > 1) snprintf(w->ask, sizeof w->ask, "Which %s chords?", l->count > 2 ? "three" : "two");
#define TELL(...) snprintf(w->tell, sizeof w->tell, __VA_ARGS__)
    const answer *right = !keys && l->kind != ABOUT_RHYTHM ? &all[l->answer[l->turn == TURN_RIGHT ? l->count - 1 : l->done % 4] % (n ? n : 1)] : NULL;
    if (l->turn == TURN_RIGHT) {
        if (l->kind == ABOUT_NOTES) { name_note(s, l->answer[l->count - 1], one); TELL("Yes, %s", one); }
        else if (l->kind == ABOUT_KEYS) { agar_key_name((agar_home_key){l->wanted, l->minor}, key); TELL("Yes, %s", key); }
        else if (l->kind == ABOUT_RHYTHM) TELL("Yes, row %d", l->answer[0] + 1);
        else if (l->kind == ABOUT_PROGRESSIONS && l->count > 1) { char list[24] = ""; for (int i = 0; i < l->count; i++) snprintf(list + strlen(list), sizeof list - strlen(list), " %s", all[l->answer[i]].name); TELL("Yes, %s%s", all[0].name, list); }
        else TELL("Yes, %s. %s", right->name, right->about);
    } else if (l->shown) {
        if (l->kind == ABOUT_RHYTHM) TELL("It is row %d. Follow its lights while you listen", l->answer[0] + 1);
        else if (l->kind == ABOUT_NOTES) { name_note(s, l->answer[l->done], one); TELL("It is %s. That key blinks", one); }
        else if (keys) { agar_spell(l->wanted, key); TELL("It is %s. That key blinks", key); }
        else TELL("It is %s, the one that blinks. %s", right->name, right->about);
    } else if (l->turn == TURN_WRONG && !keys && l->kind != ABOUT_RHYTHM && l->picked < n) TELL("First %s, which you chose. Then the question again", all[l->picked].name);
    else if (l->turn == TURN_WRONG) TELL(l->kind == ABOUT_RHYTHM ? "First the row you chose. Then the question again" : "Not that one. Listen again");
    else if (l->done) TELL("Right so far. %d more", l->count - l->done);
    else if (l->kind == ABOUT_NOTES) TELL("First the root, which is white. Then press what came after it");
    else if (l->kind == ABOUT_KEYS) TELL(keys ? "It stops before the end. Press the note where it would come to rest" : "Does it feel bright or dark?");
    else if (l->kind == ABOUT_PROGRESSIONS) TELL("The first chord is home, %s. Then press what came after it", all[0].name);
    else if (l->kind == ABOUT_RHYTHM) TELL("It plays twice. The low note is where it starts");
    else TELL("%s", l->turn == TURN_LISTEN ? "Listen" : "Take your time. Again plays it once more");
    if (l->busy && !l->done && !l->shown && l->turn != TURN_RIGHT && l->turn != TURN_WRONG) snprintf(w->tell + strlen(w->tell), sizeof w->tell - strlen(w->tell), ". Stop the music with Play to hear it better");
    if (l->turn == TURN_RIGHT && l->fresh) snprintf(w->facts, sizeof w->facts, l->level < most || l->reached <= most ? "Level %d now: %s" : "That was the last level", l->level, agar_ear_level(l->kind, l->level));
    else snprintf(w->facts, sizeof w->facts, "Level %d of %d: %s. In a row: %d", l->level, most, agar_ear_level(l->kind, l->level), l->streak);
}

const char *agar_ear_item(int item, char out[32]) {
    const answer *q = item < EAR_NOTE ? NULL : item < EAR_INTERVAL ? &INTERVALS[item - EAR_NOTE] : item < EAR_SCALE ? &INTERVALS[item - EAR_INTERVAL] : item < EAR_KEY ? &SCALES[item - EAR_SCALE]
        : item < EAR_CHORD ? &HOMES[(item - EAR_KEY) % 2] : item < EAR_NUMERAL ? &CHORDS[item - EAR_CHORD] : item < EAR_MODE ? &NUMERALS[0][item - EAR_NUMERAL] : item < EAR_RHYTHM ? &MODES[item - EAR_MODE] : NULL;
    if (q) snprintf(out, 32, "%s by ear", q->name[0] ? q->name : "VII"); else snprintf(out, 32, "rhythms by ear");
    return out;
}

// ---------------------------------------------------------------- lights

static void fill(agar_cell out[LEARN_KEYS], const agar_field *f, uint8_t color) {
    for (int r = 0; r < f->high; r++) for (int x = 0; x < f->wide; x++) agar_put_cell(&out[f->key + r * 16 + x], color, r || x ? "" : f->label[0], "");
}

void agar_ear_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    bool keys = !agar_ear_chooses(l), on_off = now / 340 % 2;
    for (int k = 0; k < LEARN_KEYS; k++) agar_put_cell(&out[k], keys && k < 80 ? AGAR_COLOR(0, 1) : 0, "", "");
    if (l->kind == ABOUT_NOTES) {  // what it may have been is lit in the colors of the scale, and the root
        agar_lesson t;
        agar_teach(s, &t);
        unsigned asked = notes_asked(s, &t) | 1;
        for (int k = 0; k < 80; k++) {
            int up = mod(agar_learn_note(s, k) - our_track(s)->v[AP_ROOT], 12);
            const agar_degree *d = agar_find_degree(&t, mod(agar_learn_note(s, k), 12));
            if (asked >> up & 1) agar_put_cell(&out[k], d ? agar_interval_color(d->shortname) : AGAR_COLOR(0, 2), d ? d->name : AGAR_NOTE_NAMES[mod(agar_learn_note(s, k), 12)], d ? d->shortname : "");
            else out[k].color = 0;
        }
        if (l->from_key != NO_KEY) out[l->from_key].color = WHITE;
    }
    agar_field all[AGAR_FIELDS];
    int n = keys ? 0 : agar_ear_fields(s, all);
    for (int i = 0; i < n; i++) {
        const agar_field *f = &all[i];
        bool right = f->item == l->answer[l->turn == TURN_RIGHT ? l->count - 1 : l->done % 4], picked = f->item == l->picked;
        uint8_t color = f->color;
        uint32_t since = now - l->picked_ms;
        if (l->turn == TURN_RIGHT) color = right ? WHITE : (uint8_t)(color / 8 * 8 + 1);
        else if (l->shown && right) color = on_off ? WHITE : (uint8_t)(color / 8 * 8 + 3);
        else if (picked) color = since < 160 || (since > 320 && since < 480) ? AGAR_COLOR(1, 7) : since < 320 ? 0 : (uint8_t)(color / 8 * 8 + 1);  // it says no as everywhere: red twice
        if (l->kind != ABOUT_RHYTHM) { fill(out, f, color); continue; }
        int each = 16 / (l->row_steps ? l->row_steps : 16), column = atomic_load(&c->practice.column[0]);
        bool shows = l->turn == TURN_RIGHT || (l->shown && right) || picked;  // where the music is, once it is no secret
        for (int x = 0; x < 16; x++) {
            bool hit = l->row[i] >> x / each & 1;
            agar_put_cell(&out[i * 16 + x], shows && column == x / each ? WHITE : hit ? color : AGAR_COLOR(f->color / 8, 1), "", "");
        }
    }
    if (l->kind == ABOUT_RHYTHM) {
        int each = 16 / (l->row_steps ? l->row_steps : 16), column = atomic_load(&c->practice.column[0]);
        for (int x = 0; x < 16; x++) agar_put_cell(&out[64 + x], column == x / each ? WHITE : x / each % (l->row_steps / 4 ? l->row_steps / 4 : 1) ? 0 : AGAR_COLOR(0, 2), "", "");
    }
    // The bottom row: the levels, and once more.
    for (int i = 1; i <= agar_ear_levels(l->kind); i++) {
        char number[4];
        snprintf(number, sizeof number, "%d", i % 10);
        agar_put_cell(&out[79 + i], i == l->level ? AGAR_COLOR(3, 7) : AGAR_COLOR(3, i <= l->reached ? 3 : 1), number, "");
    }
    for (int k = EAR_AGAIN; k < LEARN_KEYS; k++) agar_put_cell(&out[k], AGAR_COLOR(9, l->turn == TURN_LISTEN ? 7 : 4), k == EAR_AGAIN ? "Again" : "", "");
}
