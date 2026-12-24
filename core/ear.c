// The exercises by ear. Petri plays something and asks what it was, for each of the eight subjects. The answer is one of a
// few fields that always have the same place, or a key to play. Every exercise has levels: a new one brings more answers or
// a harder way of asking, and comes by itself after some right ones in a row. Two are enough until the first mistake, so
// nobody has to sit through what is too easy. After that it takes five.
//
// A wrong answer is played too, and then the question again, so the two can be compared. After the second one the right
// answer shows itself.
#include "practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define PAUSE 1.3     // seconds to the next question
#define WHITE 7
#define RANK(p, l) (p)->memory.rank[(l)->mode - LEARN_HEAR][(l)->kind]
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }

// ---------------------------------------------------------------- the answers there are

typedef agar_choice answer;

// A column for every number, with the minor one under the major one.
static const answer INTERVALS[12] = {
    {"Minor 2nd", "m2", "1 half step", 11, 2, 1, 3, "1"}, {"Major 2nd", "M2", "2 half steps", 11, 2, 1, 0, "2"}, {"Minor 3rd", "m3", "3 half steps", 14, 1, 3, 3, "3"}, {"Major 3rd", "M3", "4 half steps", 14, 1, 3, 0, "4"},
    {"Perfect 4th", "P4", "5 half steps", 11, 1, 5, 0, "5"}, {"Tritone", "TT", "6 half steps", 1, 3, 6, 3, "6"}, {"Perfect 5th", "P5", "7 half steps", 9, 1, 7, 0, "7"}, {"Minor 6th", "m6", "8 half steps", 11, 2, 9, 3, "8"},
    {"Major 6th", "M6", "9 half steps", 11, 2, 9, 0, "9"}, {"Minor 7th", "m7", "10 half steps", 6, 3, 11, 3, "10"}, {"Major 7th", "M7", "11 half steps", 6, 3, 11, 0, "11"}, {"Octave", "P8", "12 half steps", 3, 1, 13, 0, "12"}};
// A row of bright ones, a row of dark ones, a row with wide steps, and a row that has no usual home.
static const answer SCALES[16] = {
    {"Major", "Major", "The bright one with seven notes", 3, 1, 0, 0, "0 2 4 5 7 9 11 12"}, {"Major pentatonic", "Maj Penta", "Major without its 4th and 7th", 2, 1, 4, 0, "0 2 4 7 9 12"},
    {"Major blues", "Maj Blues", "Major pentatonic with a note squeezed in", 14, 3, 8, 0, "0 2 3 4 7 9 12"}, {"Harmonic major", "Harm Maj", "Major with a lowered 6th", 6, 3, 12, 0, "0 2 4 5 7 8 11 12"},
    {"Minor", "Minor", "The dark one with seven notes", 11, 1, 0, 1, "0 2 3 5 7 8 10 12"}, {"Minor pentatonic", "Min Penta", "Minor without its 2nd and 6th", 9, 1, 4, 1, "0 3 5 7 10 12"},
    {"Blues", "Blues", "Minor pentatonic with a note squeezed in", 12, 2, 8, 1, "0 3 5 6 7 10 12"}, {"Harmonic minor", "Harm Min", "Minor with a wide step before the top", 14, 2, 12, 1, "0 2 3 5 7 8 11 12"},
    {"Melodic minor", "Mel Min", "Major with a minor 3rd", 6, 3, 0, 2, "0 2 3 5 7 9 11 12"}, {"Hungarian minor", "Hungarian", "Harmonic minor with a raised 4th", 2, 4, 4, 2, "0 2 3 6 7 8 11 12"},
    {"Phrygian dominant", "Phry Dom", "A wide step right after the first one", 3, 4, 8, 2, "0 1 4 5 7 8 10 12"}, {"Double harmonic", "Dbl Harm", "Two wide steps, one low and one high", 9, 4, 12, 2, "0 1 4 5 7 8 11 12"},
    {"Whole tone", "Whole", "Only whole steps, so nothing feels like home", 5, 2, 0, 3, "0 2 4 6 8 10 12"}, {"Diminished", "Dimin", "Whole and half steps in turn", 1, 3, 4, 3, "0 2 3 5 6 8 9 11 12"},
    {"Chromatic", "Chromatic", "All twelve notes, a half step apart", 0, 2, 8, 3, "0 1 2 3 4 5 6 7 8 9 10 11 12"}, {"Hirajoshi", "Hirajoshi", "Five notes with two wide gaps", 11, 4, 12, 3, "0 2 3 7 8 12"}};
static const answer HOMES[2] = {{"Major", "Major", "Its 3rd is 4 half steps above home", 3, 1, 0, 0, ""}, {"Minor", "Minor", "Its 3rd is 3 half steps above home", 11, 1, 8, 0, ""}};
// Three notes, then what stands in for a note or is added, then the 7ths, then the rich ones.
static const answer CHORDS[16] = {
    {"Major", "Major", "Root, major 3rd, 5th", 3, 1, 0, 0, "0 4 7"}, {"Minor", "Minor", "Root, minor 3rd, 5th", 11, 1, 4, 0, "0 3 7"}, {"Diminished", "Dim", "Two minor 3rds on top of each other", 1, 1, 8, 0, "0 3 6"}, {"Augmented", "Aug", "Two major 3rds on top of each other", 5, 1, 12, 0, "0 4 8"},
    {"Sus2", "sus2", "The 2nd stands in for the 3rd. Open", 6, 2, 0, 1, "0 2 7"}, {"Sus4", "sus4", "The 4th stands in for the 3rd. It wants down", 9, 2, 4, 1, "0 5 7"}, {"Major 6th", "6", "Major with a 6th. Warm", 2, 5, 8, 1, "0 4 7 9"}, {"Minor 6th", "m6", "Minor with a major 6th. Dark and restless", 12, 5, 12, 1, "0 3 7 9"},
    {"Dominant 7th", "7", "Major with a minor 7th. It wants to go on", 2, 3, 0, 2, "0 4 7 10"}, {"Major 7th", "maj7", "Major with a major 7th. Soft and bright", 14, 3, 4, 2, "0 4 7 11"}, {"Minor 7th", "m7", "Minor with a minor 7th. Soft and dark", 9, 3, 8, 2, "0 3 7 10"}, {"Half diminished", "m7b5", "Diminished with a minor 7th", 12, 4, 12, 2, "0 3 6 10"},
    {"Diminished 7th", "dim7", "Three minor 3rds on top of each other", 1, 4, 0, 3, "0 3 6 9"}, {"Minor major 7th", "mMaj7", "Minor with a major 7th. Sharp at the top", 6, 4, 4, 3, "0 3 7 11"}, {"Dominant 9th", "9", "A dominant 7th with a 9th above", 3, 5, 8, 3, "0 4 7 10 14"}, {"Minor 9th", "m9", "A minor 7th with a 9th above", 11, 5, 12, 3, "0 3 7 10 14"}};
// The same chords with another note lowest. A row for each chord, a column for the note.
static const answer TURNS[14] = {
    {"Major, root lowest", "Maj R", "4 and 3 half steps", 3, 8, 0, 0, "0 4 7"}, {"Major, 3rd lowest", "Maj 3rd", "3 and 5 half steps", 3, 8, 4, 0, "0 3 8"}, {"Major, 5th lowest", "Maj 5th", "5 and 4 half steps", 3, 8, 8, 0, "0 5 9"},
    {"Minor, root lowest", "Min R", "3 and 4 half steps", 11, 8, 0, 1, "0 3 7"}, {"Minor, 3rd lowest", "Min 3rd", "4 and 5 half steps", 11, 8, 4, 1, "0 4 9"}, {"Minor, 5th lowest", "Min 5th", "5 and 3 half steps", 11, 8, 8, 1, "0 5 8"},
    {"Dominant 7th, root lowest", "7 R", "The 7th is on top", 2, 9, 0, 2, "0 4 7 10"}, {"Dominant 7th, 3rd lowest", "7 3rd", "The root is on top, next to the 7th", 2, 9, 4, 2, "0 3 6 8"}, {"Dominant 7th, 5th lowest", "7 5th", "7th and root in the middle", 2, 9, 8, 2, "0 3 5 9"}, {"Dominant 7th, 7th lowest", "7 7th", "7th and root at the bottom", 2, 9, 12, 2, "0 2 6 9"},
    {"Minor 7th, root lowest", "m7 R", "The 7th is on top", 9, 9, 0, 3, "0 3 7 10"}, {"Minor 7th, 3rd lowest", "m7 3rd", "It sounds like a major chord with a 6th", 9, 9, 4, 3, "0 4 7 9"}, {"Minor 7th, 5th lowest", "m7 5th", "7th and root in the middle", 9, 9, 8, 3, "0 3 5 8"}, {"Minor 7th, 7th lowest", "m7 7th", "7th and root at the bottom", 9, 9, 12, 3, "0 2 5 9"}};
// The degrees of a key, each in its own column. Home is yellow, what leads home is green. Under them the chords from outside
// the key that are heard most. notes: how it is written with its 7th
static const answer NUMERALS[2][14] = {
    {{"I", "I", "Home", 3, 3, 1, 0, "Imaj7"}, {"ii", "ii", "It leads to V", 11, 2, 3, 0, "ii7"}, {"iii", "iii", "Two notes of home, but dark", 14, 2, 5, 0, "iii7"}, {"IV", "IV", "Away from home", 9, 1, 7, 0, "IVmaj7"}, {"V", "V", "It wants to go home", 6, 1, 9, 0, "V7"}, {"vi", "vi", "The minor chord next to home", 12, 1, 11, 0, "vi7"}, {"vii\u00B0", "vii\u00B0", "V without its root", 1, 2, 13, 0, "vii\u00F8" "7"},
     {"I7", "I7", "Home, but it wants to go to IV", 3, 7, 1, 3, "I7"}, {"II7", "II7", "The V of V", 11, 7, 3, 3, "II7"}, {"III7", "III7", "The V of vi", 14, 7, 5, 3, "III7"}, {"iv", "iv", "IV, but dark. From minor", 9, 7, 7, 3, "iv7"}, {"v", "v", "V without its pull home", 6, 7, 9, 3, "v7"}, {"bVI", "bVI", "From minor. A half step above V", 12, 7, 11, 3, "bVImaj7"}, {"bVII", "bVII", "From minor. A whole step under home", 1, 7, 13, 3, "bVII7"}},
    {{"i", "i", "Home", 3, 3, 1, 0, "i7"}, {"ii\u00B0", "ii\u00B0", "It leads to V", 11, 2, 3, 0, "ii\u00F8" "7"}, {"III", "III", "The major chord with the same notes as home", 14, 2, 5, 0, "IIImaj7"}, {"iv", "iv", "Away from home", 9, 1, 7, 0, "iv7"}, {"V", "V", "It wants to go home", 6, 1, 9, 0, "V7"}, {"VI", "VI", "Bright, a step above V", 12, 1, 11, 0, "VImaj7"}, {"VII", "VII", "A whole step under home", 2, 2, 13, 0, "VII7"},
     {"I", "I", "Home, but bright", 3, 7, 1, 3, "I7"}, {"bII", "bII", "A half step above home", 11, 7, 3, 3, "bIImaj7"}, {"", "", "", 0, 99, 5, 3, ""}, {"IV", "IV", "iv, but bright", 9, 7, 7, 3, "IV7"}, {"v", "v", "V without its pull home", 6, 7, 9, 3, "v7"}, {"", "", "", 0, 99, 11, 3, ""}, {"vii\u00B0", "vii\u00B0", "V without its root", 1, 7, 13, 3, "vii\u00B0" "7"}}};
// From the brightest to the darkest. Under each one a relative that has one or two notes changed.
static const answer MODES[14] = {
    {"Lydian", "Lydian", "Major with a raised 4th", 3, 2, 1, 0, "0 2 4 6 7 9 11 12"}, {"Major", "Major", "The plain bright one", 2, 2, 3, 0, "0 2 4 5 7 9 11 12"}, {"Mixolydian", "Mixolyd", "Major with a lowered 7th", 14, 1, 5, 0, "0 2 4 5 7 9 10 12"},
    {"Dorian", "Dorian", "Minor with a raised 6th", 6, 1, 7, 0, "0 2 3 5 7 9 10 12"}, {"Minor", "Minor", "The plain dark one", 9, 2, 9, 0, "0 2 3 5 7 8 10 12"}, {"Phrygian", "Phrygian", "Minor with a lowered 2nd", 11, 1, 11, 0, "0 1 3 5 7 8 10 12"},
    {"Locrian", "Locrian", "Phrygian with a lowered 5th", 12, 3, 13, 0, "0 1 3 5 6 8 10 12"},
    {"Lydian dominant", "Lyd Dom", "Lydian with a lowered 7th", 3, 5, 1, 3, "0 2 4 6 7 9 10 12"}, {"Harmonic major", "Harm Maj", "Major with a lowered 6th", 2, 5, 3, 3, "0 2 4 5 7 8 11 12"}, {"Phrygian dominant", "Phry Dom", "Mixolydian with a lowered 2nd and 6th", 14, 4, 5, 3, "0 1 4 5 7 8 10 12"},
    {"Melodic minor", "Mel Min", "Dorian with a raised 7th", 6, 4, 7, 3, "0 2 3 5 7 9 11 12"}, {"Harmonic minor", "Harm Min", "Minor with a raised 7th", 9, 4, 9, 3, "0 2 3 5 7 8 11 12"}, {"Phrygian raised 6th", "Phry 6", "Phrygian with a raised 6th", 11, 5, 11, 3, "0 1 3 5 7 9 10 12"},
    {"Altered", "Altered", "Locrian with a lowered 4th", 12, 5, 13, 3, "0 1 3 4 6 8 10 12"}};

static const char *const LEVELS[AGAR_SUBJECTS][AGAR_LEVELS + 1] = {
    {"The 1st, 3rd and 5th note", "The whole scale", "Above or below the root", "Two notes after the root", "Three notes", "All twelve notes", "Two of all twelve", "Four notes", "Five notes, quicker", "Three of all twelve", "Six notes, quicker", "Eight notes, a whole tune"},
    {"3rds, 4th, 5th and octave", "2nds and 6ths too", "All twelve", "Up or down", "Both notes at once", "With an octave between", "Quick: up, down or at once", "Two in a row", "Two in a row, up or down", "Three in a row, up or down"},
    {"Major, minor and their pentatonics", "Eight to choose from", "Twelve to choose from", "All sixteen", "Down instead of up", "Only up, and quickly", "As a tune, not in order", "As a quick tune"},
    {"Major or minor? Chords", "Major or minor? A tune", "Where is home? Chords", "Where is home? A tune", "Where is home? A longer way", "The key changes, not far", "The key changes to any other", "The key changes twice"},
    {"Major, minor, dim and aug", "Sus chords too", "7ths too", "Rare 7ths too", "All sixteen", "All at once", "All at once, any note lowest", "Which note is lowest?", "Which note is lowest? With 7ths", "Spread wide", "Two chords in a row", "Three quick chords"},
    {"One chord after home: three to choose from", "All chords of the key", "Two chords after home", "Three chords after home", "Four chords after home", "Three chords, with 7ths", "Chords from outside the key too", "Two chords, some from outside", "Three chords, some from outside", "Four, with 7ths, some from outside"},
    {"Dorian, Phrygian, Mixolydian", "Lydian, major and minor too", "All seven", "Harmonic and melodic minor too", "All fourteen", "Without the low note", "Quick", "Two in a row"},
    {"Short ones", "Long ones", "The same number of hits", "The same rhythm, turned", "Triplets", "Only one hit is different", "In five or seven", "In five or seven, one hit is different"}};

int agar_levels(int mode, int subject) {
    int n = 0;
    subject = clamp(subject, 0, AGAR_SUBJECTS - 1);
    const agar_level *see = mode == LEARN_HEAR ? NULL : agar_see_levels(mode, subject);
    while (n < AGAR_LEVELS && (see ? see[n].name : LEVELS[subject][n])) n++;
    return n;
}
const char *agar_level_name(int mode, int subject, int level) {
    subject = clamp(subject, 0, AGAR_SUBJECTS - 1);
    level = clamp(level, 1, agar_levels(mode, subject)) - 1;
    return mode == LEARN_HEAR ? LEVELS[subject][level] : agar_see_levels(mode, subject)[level].name;
}

bool agar_ear_chooses(const agar_learn *l) { return l->mode == LEARN_NAME || (l->mode == LEARN_HEAR && l->kind != ABOUT_NOTES && !(l->kind == ABOUT_KEYS && l->level > 2)); }
bool agar_ear_plays(const agar_learn *l, int key) {
    if (l->mode == LEARN_NAME) return key < 48 && l->kind != ABOUT_RHYTHM;  // what it shows
    if (l->mode == LEARN_BUILD || l->mode == LEARN_SEEK) return key < 80 && l->kind != ABOUT_RHYTHM;
    if (l->mode == LEARN_GAME) return l->kind == ABOUT_PROGRESSIONS ? key < 80 : key < 64 && l->kind != ABOUT_RHYTHM && l->kind != ABOUT_CHORDS;  // row 5 is the time
    return key < 80 && !agar_ear_chooses(l);
}

const agar_choice *agar_answers(int set, bool minor, int *count) {
    switch (set) {
        case SET_INTERVALS: *count = COUNT(INTERVALS); return INTERVALS;
        case SET_SCALES: *count = COUNT(SCALES); return SCALES;
        case SET_CHORDS: *count = COUNT(CHORDS); return CHORDS;
        case SET_NUMERALS: *count = COUNT(NUMERALS[0]); return NUMERALS[minor];
        case SET_MODES: *count = COUNT(MODES); return MODES;
        default: *count = 0; return INTERVALS;
    }
}

static const agar_track *our_track(const agar_song *s) { return &s->p.t[s->learn.track]; }

static bool turned(const agar_learn *l) { return l->kind == ABOUT_CHORDS && (l->level == 8 || l->level == 9); }  // which note is lowest?

static const answer *answers(const agar_song *s, int *count) {
    const agar_learn *l = &s->learn;
    switch (l->kind) {
        case ABOUT_INTERVALS: *count = 12; return INTERVALS;
        case ABOUT_SCALES: *count = 16; return SCALES;
        case ABOUT_KEYS: *count = l->level < 3 ? 2 : 0; return HOMES;
        case ABOUT_CHORDS: *count = turned(l) ? 14 : 16; return turned(l) ? TURNS : CHORDS;
        case ABOUT_PROGRESSIONS: *count = 14; return NUMERALS[agar_key_of(s, l->track).minor];
        case ABOUT_SOLOS: *count = 14; return MODES;
        default: *count = 0; return HOMES;
    }
}

static unsigned asked_now(const agar_song *s) {  // the answers of this level, one bit each
    const agar_learn *l = &s->learn;
    int n;
    const answer *all = answers(s, &n);
    unsigned out = 0;
    for (int i = 0; i < n; i++) if (all[i].level <= l->level) out |= 1u << i;
    if (l->kind == ABOUT_PROGRESSIONS && l->level == 6) out &= 0x7F;
    if (l->kind == ABOUT_CHORDS && l->level == 7) out &= 0x3F0F;  // the others are the same notes as another chord then
    return out;
}

int agar_ear_fields(const agar_song *s, agar_field out[AGAR_FIELDS]) {
    const agar_learn *l = &s->learn;
    if (l->mode == LEARN_GAME) return l->kind == ABOUT_CHORDS ? agar_play_fields(s, out) : 0;
    if (l->mode != LEARN_HEAR && l->kind != ABOUT_RHYTHM) return l->mode == LEARN_NAME ? agar_see_fields(s, out) : 0;
    if (l->mode == LEARN_BUILD || l->mode == LEARN_SEEK) return 0;
    int n, count = 0;
    const answer *all = answers(s, &n);
    unsigned asked = asked_now(s);
    for (int i = 0; i < n; i++) {
        if (!(asked >> i & 1)) continue;
        agar_field *f = &out[count++];
        memset(f, 0, sizeof *f);
        int wide = l->kind == ABOUT_KEYS ? 8 : l->kind == ABOUT_SCALES || l->kind == ABOUT_CHORDS ? 4 : 2;
        int high = l->kind == ABOUT_KEYS ? 4 : l->kind == ABOUT_SCALES || l->kind == ABOUT_CHORDS ? 1 : l->kind == ABOUT_INTERVALS || all[i].y ? 2 : 3;
        *f = (agar_field){.key = (uint8_t)(all[i].y * 16 + all[i].x), .wide = (uint8_t)wide, .high = (uint8_t)high, .color = AGAR_COLOR(all[i].hue, 5), .item = (uint8_t)i};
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

void agar_tune_note(agar_tune *t, double at, int pitch, double length, int louder) {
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
int agar_read_steps(const char *notes, int out[16]) {
    int n = 0;
    for (char *end; *notes && n < 16; notes = end) { out[n] = (int)strtol(notes, &end, 10); if (end == notes) break; n++; }
    return n;
}

#define read agar_read_steps

void agar_chord_tune(agar_tune *t, double at, const agar_chord *h, double length) {  // F3 to E4, so the chords move in small steps
    int root = agar_pitch_class(h->root);
    agar_tune_note(t, at, 36 + root + (root < 4 ? 12 : 0), length, -10);
    for (int i = 0; i < h->count; i++) agar_tune_note(t, at, 53 + mod(agar_pitch_class(h->note[i]) - 5, 12), length, -22);
}
static double play_chords(agar_tune *t, double at, agar_home_key k, const char *numerals, double each) {
    agar_chord all[8];
    int n = agar_read_chords(k, numerals, all, 8);
    for (int i = 0; i < n; i++, at += each) agar_chord_tune(t, at, &all[i], each * .94);
    return at;
}

// Every note of a scale with n notes, its root on top too, but not in order. It ends on the root.
static int shuffle(int way, int n, int8_t out[32]) {
    int k = 0;
    if (n > 9) way = 1;  // the others would take too long
    if (way == 0) { for (int i = 0; i + 2 < n; i++) { out[k++] = (int8_t)i; out[k++] = (int8_t)(i + 2); } }               // up in 3rds
    else if (way == 1) { for (int i = 0; i < n; i++) out[k++] = (int8_t)(n / 2 + (i % 2 ? (i + 1) / 2 : -(i / 2))); for (int i = 0; i < k; i++) if (out[i] >= n) out[i] = (int8_t)(n - 1); }  // out from the middle
    else for (int i = n - 1; i > 1; i--) { out[k++] = (int8_t)i; out[k++] = (int8_t)(i - 2); if (i > 2) out[k++] = (int8_t)(i - 1); }  // down, around every note
    if (out[k - 1]) out[k++] = 0;
    return k;
}

// One part of the question as it would sound with this answer. alone: without what came before.
static double play_part(agar_core *c, agar_tune *t, double at, int part, int choice, bool alone) {
    agar_practice *p = &c->practice;
    const agar_learn *l = &c->song.learn;
    int up[16], n, count, from = p->ear_note[part], way = p->ear_turn[part], level = l->level;
    const answer *list = answers(&c->song, &count);
    if (l->kind != ABOUT_NOTES && (choice < 0 || choice >= count)) return at;
    switch (l->kind) {
        case ABOUT_NOTES: {
            double each = level == 9 || level > 10 ? .42 : l->count > 2 ? .6 : .75;
            if (!part) { agar_tune_note(t, at, p->ear_root, each * .94, 0); at += each; }
            agar_tune_note(t, at, from, each * .94, 0);
            return at + each;
        }
        case ABOUT_INTERVALS: {
            bool once = p->ear_way == 2;
            int to = from + way * (choice + 1 + (level == 6 ? 12 : 0));
            double each = once ? level == 7 ? .55 : 1.5 : level == 7 ? .24 : l->count > 1 ? .7 : .8;
            if (!part || alone) { agar_tune_note(t, at, from, each * .94, 0); if (!once) at += each; }
            agar_tune_note(t, at, to, each * (l->count > 1 ? .94 : 1.1), 0);
            return at + each * 1.1;
        }
        case ABOUT_SCALES: {
            n = read(list[choice].notes, up);
            double each = level == 6 ? .11 : level == 8 ? .15 : level == 7 ? .25 : n > 9 ? .17 : .23, begin = at;
            if (level > 6) {
                int8_t order[32];
                int k = shuffle(p->ear_way, n, order);
                for (int i = 0; i < k; i++, at += each) agar_tune_note(t, at, p->ear_root + up[order[i]], i + 1 == k ? .8 : each * .95, 0);
                at += .8;
                agar_tune_note(t, begin, p->ear_root - 12, at - begin, -12);
                return at;
            }
            int first = level == 5 ? n - 1 : 0, last = level == 6 ? n : 2 * n - 1;
            for (int i = first; i < last; i++, at += each) agar_tune_note(t, at, p->ear_root + up[i < n ? i : 2 * n - 2 - i], i == last - 1 ? .7 : each * .95, i == first ? 8 : 0);
            return at + .5;
        }
        case ABOUT_CHORDS: {
            n = read(list[choice].notes, up);
            for (int i = 0; i < way; i++) { int low = up[0] + 12; for (int k = 0; k + 1 < n; k++) up[k] = up[k + 1]; up[n - 1] = low; }  // the lowest note goes on top
            if (level == 10) for (int i = 1; i < n; i += 2) up[i] += 12;
            if (level < 6) for (int i = 0; i < n; i++, at += .24) agar_tune_note(t, at, from + up[i], .23, 0);
            double each = level == 12 ? .5 : level == 11 ? 1.1 : 1.3;
            for (int i = 0; i < n; i++) agar_tune_note(t, at, from + up[i], each, -8);
            return at + each + .1;
        }
        case ABOUT_SOLOS: {  // a phrase with all of its notes over a low root
            static const int8_t PHRASE[5][16] = {{0, 1, 2, 3, 4, 5, 6, 7, 6, 4, 2, 1, 0, -1}, {0, 2, 4, 3, 5, 6, 4, 3, 2, 1, 0, -1}, {0, 4, 5, 6, 7, 5, 3, 2, 1, 0, -1}, {0, 1, 0, 6, 5, 4, 3, 2, 3, 1, 0, -1}, {0, 2, 1, 3, 2, 4, 3, 5, 6, 7, 6, 0, -1}};
            read(list[choice].notes, up);
            double each = level == 7 ? .14 : .27, begin = at;
            for (const int8_t *q = PHRASE[way % 5]; *q >= 0; q++, at += each) agar_tune_note(t, at, from + up[*q], q[1] < 0 ? 1 : each * .96, 0);
            at += .75;
            if (level != 6) agar_tune_note(t, begin, from - 12, at - begin, -12);
            return at + .1;
        }
        default: return at;
    }
}

static double play_progression(agar_core *c, agar_tune *t, double at, int choice, bool all) {  // home, and what comes after it. Without all: up to this choice
    const agar_learn *l = &c->song.learn;
    agar_home_key k = agar_key_of(&c->song, l->track);
    int count;
    const answer *list = answers(&c->song, &count);
    bool rich = l->level == 6 || l->level == 10;
    at = play_chords(t, at, k, rich ? list[0].notes : list[0].name, 1);
    for (int i = 0; i < l->count && (all || i <= l->done); i++) {
        const answer *q = &list[clamp(!all && i == l->done ? choice : l->answer[i], 0, count - 1)];
        at = play_chords(t, at, k, rich ? q->notes : q->name, 1);
    }
    return at;
}

// Major or minor, and where is home? Chords or a tune, in a key of its own.
static double play_home(agar_core *c, agar_tune *t, double at, bool minor) {
    static const char *const CHORDS_HOME[2][4] = {{"I IV V I", "vi IV V I", "I ii V I", "IV V vi IV V I"}, {"i iv V i", "VI iv V i", "i VI V i", "iv VII III VI V i"}};
    static const char *const NOT_HOME[2][4] = {{"IV V7", "ii V7", "IV ii V7", "vi ii V7"}, {"iv V7", "VI V7", "iv VI V7", "VI iv V7"}};
    static const char *const LONG_WAY[2][4] = {{"IV iii ii IV V", "vi iii IV ii V7", "ii IV vi V", "iii vi ii V7"}, {"iv VII III VI V", "VI III iv ii\u00B0 V7", "III VII iv V", "VII VI iv V7"}};
    // The first key, and how the next one is reached
    static const char *const STAY[2][3] = {{"I IV V7 I", "I vi V7 I", "I ii V7 I"}, {"i iv V7 i", "i VI V7 i", "i ii\u00B0 V7 i"}}, *const GO[2][3] = {{"V7 I IV V7 I", "ii V7 I", "IV V7 I"}, {"V7 i iv V7 i", "ii\u00B0 V7 i", "iv V7 i"}};
    static const int8_t HOME[4][16] = {{4, 2, 0, 1, 2, 3, 1, 0, 99}, {0, 1, 2, 4, 5, 4, 2, 1, 0, 99}, {2, 3, 4, 5, 4, 2, 1, 0, 99}, {4, 5, 4, 3, 2, 4, 1, 0, 99}};
    static const int8_t AWAY[4][16] = {{0, 2, 4, 5, 3, 2, 1, 99}, {4, 5, 4, 3, 2, 3, 1, 99}, {2, 1, 0, 2, 4, 3, 1, -1, 99}, {4, 3, 2, 0, 5, 4, 3, 1, 99}};
    static const int8_t UP[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
    agar_practice *p = &c->practice;
    const agar_learn *l = &c->song.learn;
    int level = l->level, way = p->ear_way % 4;
    agar_home_key k = {agar_best_name(mod(p->ear_root, 12), minor), minor};
    if (level > 5) {
        for (int i = 0; i < l->count; i++) {
            bool dark = l->minor >> i & 1;
            at = play_chords(t, at, (agar_home_key){agar_best_name(l->answer[i], dark), dark}, (i ? GO : STAY)[dark][p->ear_turn[i] % 3], .68);
        }
        return at + .4;
    }
    if (level == 5) return play_chords(t, at, k, LONG_WAY[minor][way], .75);
    if (level % 2) return play_chords(t, at, k, (level == 1 ? CHORDS_HOME : NOT_HOME)[minor][way], .85);
    for (const int8_t *q = (level == 2 ? HOME : AWAY)[way]; *q < 99; q++, at += .34) agar_tune_note(t, at, p->ear_root + (*q < 0 ? -1 : UP[minor][*q]), q[1] == 99 ? .9 : .33, 0);
    return at + .6;
}

static void question(agar_core *c, agar_tune *t) {
    memset(t, 0, sizeof *t);
    const agar_learn *l = &c->song.learn;
    double at = 0;
    if (l->kind == ABOUT_KEYS) at = play_home(c, t, 0, c->practice.ear_minor);
    else if (l->kind == ABOUT_PROGRESSIONS) at = play_progression(c, t, 0, 0, true);
    else for (int i = 0; i < l->count; i++) at = play_part(c, t, at, i, l->answer[i], false);
    if (at > t->length) t->length = at;
}

void agar_play_tune(agar_core *c, const agar_tune *t) {
    double second = agar_second(c), start = c->clock + .06 * second;
    for (int i = 0; i < t->count; i++) agar_cue_note(c, start + t->note[i].at * second, t->note[i].note, agar_loudness(c) + t->note[i].velocity - 64, t->note[i].length * second, 0);
    agar_cue_note(c, start + t->length * second, ONLY_LIGHTS, 1, 0, -1);
    c->song.learn.turn = TURN_LISTEN;
}

void agar_sound_rhythm(agar_core *c, int which) {  // two bars. The low note is the first beat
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
    const agar_learn *l = &c->song.learn;
    if (agar_in_play(l)) { agar_play_again(c); return; }
    if (l->kind == ABOUT_RHYTHM) agar_sound_rhythm(c, agar_see_builds(l) ? 0 : l->answer[0]); else agar_play_tune(c, &c->practice.heard);
}

// ---------------------------------------------------------------- asking

static uint16_t spread(int hits, int steps, int turn) {  // as Pulses and Rotate do it
    unsigned out = 0;
    for (int i = 0; i < steps; i++) if (i * hits % steps < hits) out |= 1u << (i + turn) % steps;
    return (uint16_t)out;
}
uint16_t agar_nudge(agar_core *c, uint16_t row, int steps) {  // one hit, but not the first one, goes to the step beside it
    for (int tries = 0; tries < 100; tries++) {
        int from = 1 + (int)agar_dice(c, (uint32_t)steps - 1), to = from + (agar_dice(c, 2) ? 1 : -1);
        if (!(row >> from & 1) || to < 1 || to >= steps || row >> to & 1) continue;
        return (uint16_t)((row & ~(1u << from)) | 1u << to);
    }
    return row;
}

static void ask_rhythm(agar_core *c) {
    // Five hits in 16 steps: old rhythms of West Africa, Cuba and Brazil
    static const uint16_t FIVE[6] = {0x1449, 0x1489, 0x2449, 0x4449, 0x1451, 0x0C49};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int level = l->level, odd = agar_dice(c, 2) ? 10 : 14, hits, wide;
    l->row_steps = (uint8_t)(level == 1 ? 8 : level == 5 ? 12 : level > 6 ? odd : 16);
    wide = l->row_steps;
    memset(l->row, 0, sizeof l->row);
    while (!l->row[3]) {  // some have no three neighbors: then it starts with another one
        hits = 3 + (int)agar_dice(c, 5);
        if (level == 4 && hits % 2 == 0) hits++;  // 4 would be the same again after four steps
        uint16_t first = agar_dice(c, 2) || wide != 16 ? spread(hits, wide, 0) : FIVE[agar_dice(c, 6)];
        memset(l->row, 0, sizeof l->row);
        for (int i = 0; i < 4 && (!i || l->row[i - 1]); i++) for (int tries = 0; tries < 200; tries++) {
            uint16_t q;
            if (level == 3) q = agar_dice(c, 3) ? FIVE[agar_dice(c, 6)] : spread(5, 16, 0);
            else if (level == 4) q = spread(hits, 16, (int)agar_dice(c, 16));
            else if (level == 6 || level == 8) q = i ? agar_nudge(c, first, wide) : first;
            else q = spread(2 + (int)agar_dice(c, (uint32_t)(wide == 8 ? 6 : wide > 12 ? 9 : 7)), wide, level > 4 ? (int)agar_dice(c, 3) : 0);
            bool other = true;
            for (int k = 0; k < i; k++) other &= l->row[k] != q;
            if (!other) continue;
            l->row[i] = q;
            break;
        }
    }
    for (int i = 3; i > 0; i--) { int k = (int)agar_dice(c, (uint32_t)i + 1); uint16_t q = l->row[i]; l->row[i] = l->row[k]; l->row[k] = q; }  // the one they come from isn't always on top
    l->answer[0] = (uint8_t)agar_dice(c, 4);
    p->ear_thing[0] = EAR_RHYTHM + clamp(level - 1, 0, 7);
}

static bool all_twelve(const agar_learn *l) { return l->level == 6 || l->level == 7 || l->level == 10; }
static unsigned notes_asked(const agar_song *s, const agar_lesson *t) {  // half steps above the root, from 1 to 12, one bit each
    const agar_learn *l = &s->learn;
    unsigned out = 0;
    if (all_twelve(l)) return 0x1FFE;
    for (int i = 1; i <= t->count; i++)
        if (l->level > 1 || i == 2 || i == 4 || i == t->count) out |= 1u << (i == t->count ? 12 : t->note[i].up);
    return out;
}

static void ask_note(agar_core *c) {
    static const uint8_t MANY[AGAR_LEVELS] = {1, 1, 1, 2, 3, 1, 2, 4, 5, 3, 6, 8};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    agar_teach(&c->song, &c->lesson);
    int root = our_track(&c->song)->v[AP_ROOT], ladder[40], rungs = 0;
    unsigned allowed = notes_asked(&c->song, &c->lesson);
    p->ear_root = 48 + root + 12 * clamp(c->song.keys_octave, -1, 2);
    l->count = MANY[clamp(l->level, 1, AGAR_LEVELS) - 1];
    for (int up = -8; up <= 14; up++) if ((allowed | 1) >> mod(up, 12) & 1) ladder[rungs++] = up;  // where a tune can go
    int before = 0;
    for (int i = 0; i < l->count; i++) {
        int up;
        if (l->count < 3) {
            up = agar_choose(c, EAR_NOTE, 12, (allowed >> 1) & 0xFFF & ~(before ? 1u << (mod(before - 1, 12)) : 0)) + 1;
            if (l->level > 2 && agar_dice(c, 2)) up -= up == 12 ? 24 : 12;
        } else {  // mostly steps, now and then a leap
            int at = 0, leap = agar_dice(c, 4) ? 1 + (int)agar_dice(c, 2) : 3 + (int)agar_dice(c, 2);
            while (at + 1 < rungs && ladder[at] < before) at++;
            if (agar_dice(c, 2)) leap = -leap;
            if (at + leap < 0 || at + leap >= rungs) leap = -leap;
            up = ladder[clamp(at + leap, 0, rungs - 1)];
        }
        p->ear_note[i] = p->ear_root + up;
        l->answer[i] = (uint8_t)mod(root + up, 12);
        p->ear_thing[i] = EAR_NOTE + mod(up - 1, 12);
        before = up;
    }
    l->from_key = NO_KEY;
    for (int k = 0; k < 80; k++) if (agar_learn_note(&c->song, k) == p->ear_root) l->from_key = (uint8_t)k;
    if (l->from_key == NO_KEY) for (int k = 0; k < 80; k++) if (mod(agar_learn_note(&c->song, k), 12) == root) l->from_key = (uint8_t)k;
}

static void ask_home(agar_core *c) {
    // How far the next key is, in half steps, and whether it is a minor one. First from a major key, then from a minor one
    static const int8_t NEAR[2][4][2] = {{{7, 0}, {5, 0}, {9, 1}, {4, 1}}, {{7, 1}, {5, 1}, {3, 0}, {10, 0}}};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int level = l->level;
    p->ear_way = (int)agar_dice(c, 4);
    p->ear_minor = agar_dice(c, 2);
    l->minor = p->ear_minor;
    l->count = level < 6 ? 1 : level == 8 ? 3 : 2;
    l->answer[0] = (uint8_t)(level < 3 ? p->ear_minor : mod(p->ear_root, 12));
    l->wanted = agar_best_name(mod(p->ear_root, 12), p->ear_minor);
    p->ear_thing[0] = EAR_KEY + (level > 5 ? 4 : level > 2 ? 2 : 0) + p->ear_minor;
    p->ear_turn[0] = (int)agar_dice(c, 3);
    for (int i = 1; i < l->count; i++) {
        bool dark = l->minor >> (i - 1) & 1;
        const int8_t *way = NEAR[dark][agar_dice(c, 4)];
        int far = level == 6 ? way[0] : 1 + (int)agar_dice(c, 11);
        dark = level == 6 ? way[1] != 0 : agar_dice(c, 2) != 0;
        l->answer[i] = (uint8_t)mod(l->answer[i - 1] + far, 12);
        l->minor |= (uint8_t)(dark << i);
        p->ear_thing[i] = EAR_KEY + 4 + dark;
        p->ear_turn[i] = (int)agar_dice(c, 3);
    }
}

// What usually follows a chord of the key, so that a longer way sounds like music. One bit for each degree.
static const uint8_t FOLLOWS[2][7] = {{0x3E, 0x10, 0x28, 0x53, 0x25, 0x1A, 0x21}, {0x78, 0x10, 0x28, 0x51, 0x21, 0x5E, 0x24}};

static void ask_by_ear(agar_core *c) {
    static const int THINGS[AGAR_SUBJECTS] = {EAR_NOTE, EAR_INTERVAL, EAR_SCALE, EAR_KEY, EAR_CHORD, EAR_NUMERAL, EAR_MODE, EAR_RHYTHM};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    uint8_t was = l->answer[0];
    int was_root = p->ear_root, level = l->level;
    if (l->kind == ABOUT_NOTES) ask_note(c);
    else if (l->kind == ABOUT_RHYTHM) ask_rhythm(c);
    else for (int again = 0; again < 5; again++) {  // hardly ever the same one twice
        p->ear_root = 50 + (int)agar_dice(c, 12);
        p->ear_way = 0;
        if (l->kind == ABOUT_KEYS) { ask_home(c); break; }
        int n, thing = THINGS[l->kind] + (turned(l) ? COUNT(CHORDS) : 0);
        unsigned allowed = asked_now(&c->song);
        answers(&c->song, &n);
        if (l->kind == ABOUT_INTERVALS) { l->count = level < 8 ? 1 : level < 10 ? 2 : 3; p->ear_way = level == 5 || (level == 7 && !agar_dice(c, 3)) ? 2 : 0; }
        if (l->kind == ABOUT_SCALES) p->ear_way = (int)agar_dice(c, 3);
        if (l->kind == ABOUT_CHORDS && level > 10) l->count = (uint8_t)(level - 9);
        if (l->kind == ABOUT_SOLOS && level == 8) l->count = 2;
        if (l->kind == ABOUT_PROGRESSIONS) l->count = (uint8_t[]){1, 1, 2, 3, 4, 3, 1, 2, 3, 4}[clamp(level, 1, 10) - 1];
        int at = p->ear_root;
        for (int i = 0; i < l->count; i++) {
            unsigned but = i ? 1u << l->answer[i - 1] : l->kind == ABOUT_PROGRESSIONS ? 1u : 0, now = allowed & ~but;  // nothing comes twice in a row
            if (l->kind == ABOUT_PROGRESSIONS && i && l->answer[i - 1] < 7 && agar_dice(c, 4)) {
                unsigned likely = FOLLOWS[agar_key_of(&c->song, l->track).minor][l->answer[i - 1]];
                if (level > 7) likely |= 0x3F80;
                if (now & likely) now &= likely;
            }
            l->answer[i] = (uint8_t)agar_choose(c, thing, n, now);
            p->ear_thing[i] = thing + l->answer[i];
            p->ear_note[i] = at;
            p->ear_turn[i] = 0;
            if (l->kind == ABOUT_INTERVALS) {
                bool down = level == 4 || (level == 7 && p->ear_way != 2) || level > 8 ? agar_dice(c, 2) : false;
                int far = l->answer[i] + 1;
                if (level > 8 && at + far > 84) down = true;
                if (level > 8 && at - far < 43) down = false;
                if (!i && down && level < 8) p->ear_note[i] = at += far;  // the root is the lower one
                p->ear_turn[i] = down ? -1 : 1;
                at += down ? -far : far;
            }
            if (l->kind == ABOUT_CHORDS) { if (level == 7 || level > 10) p->ear_turn[i] = level > 10 ? 0 : (int)agar_dice(c, 3); at = 50 + (int)agar_dice(c, 12); }
            if (l->kind == ABOUT_SOLOS) p->ear_turn[i] = (int)agar_dice(c, 5);
        }
        if (l->answer[0] != was || __builtin_popcount(allowed) < 3 || p->ear_root != was_root) break;
    }
    p->things = l->count;
    if (l->kind != ABOUT_RHYTHM) question(c, &p->heard);
    agar_ear_play(c);
}

void agar_ear_ask(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->fresh) l->level = RANK(p, l).level;
    l->fresh = l->shown = false;
    l->blink = l->from_key = l->picked = NO_KEY;
    l->done = 0;
    l->count = 1;
    p->tries = 0;
    p->missed = false;
    l->busy = atomic_load(&c->running);
    if (l->mode == LEARN_HEAR) ask_by_ear(c); else if (agar_in_play(l)) agar_play_ask(c); else agar_see_ask(c);
    p->asked++;
    l->runs = p->memory.item[p->ear_thing[0]].run;
}

static int run_wanted(const agar_practice *p, const agar_learn *l) {  // so many right ones in a row open the next level
    static const uint8_t GAME[AGAR_SUBJECTS][2] = {{4, 8}, {4, 8}, {2, 5}, {1, 2}, {1, 2}, {1, 2}, {2, 5}, {2, 4}};  // a whole round of some games is one of them
    bool slipped = RANK(p, l).slipped;
    return l->mode == LEARN_GAME ? GAME[l->kind][slipped] : slipped ? 5 : 2;
}

void agar_ear_begin(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int most = agar_levels(l->mode, l->kind);
    l->reached = (uint8_t)clamp(RANK(p, l).reached, 1, most + 1);
    const agar_task *task = agar_task_now(c);  // a day has its own level
    l->level = (uint8_t)clamp(task && task->level ? task->level : RANK(p, l).level, 1, most);
    l->best = RANK(p, l).best;
    p->ear_run = 0;
    l->left = (uint8_t)run_wanted(p, l);
    p->ear_track = l->track;
    l->staff = p->memory.staff || (task && task->staff);
    p->asked = 0;
    for (int i = 0; i < AGAR_TRACKS && !agar_sings(&c->song.p.t[p->ear_track]); i++) p->ear_track = i;
    if (!agar_sings(&c->song.p.t[p->ear_track])) p->ear_track = l->track;
    agar_ear_ask(c);
}

// ---------------------------------------------------------------- answering

void agar_solved(agar_core *c, double pause) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int most = agar_levels(l->mode, l->kind);
    l->turn = TURN_RIGHT;
    l->picked = NO_KEY;
    l->blink = NO_KEY;
    l->fresh = false;
    if (!p->missed) {
        l->streak++;
        p->ear_run++;
        if (l->streak > RANK(p, l).best) RANK(p, l).best = l->streak;
        l->best = RANK(p, l).best;
        for (int i = 0; i < p->things; i++) agar_right(c, p->ear_thing[i]);
        if (p->ear_run >= run_wanted(p, l)) {
            p->ear_run = 0;
            if (l->level + 1 > l->reached) {
                l->reached = RANK(p, l).reached = (uint8_t)(l->level + 1);
                l->fresh = !l->day;  // a day stays on its level
                if (l->level < most) RANK(p, l).level = (uint8_t)(l->level + 1);  // it begins with the next question
                agar_keep_memory(c);
            }
        }
    }
    l->left = (uint8_t)(run_wanted(p, l) - p->ear_run);
    agar_later(c, l->fresh ? fmax(pause, 2.8) : pause, THEN_HEAR);
}

void agar_wrong(agar_core *c, int thing) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    l->turn = TURN_WRONG;
    l->streak = 0;
    p->ear_run = 0;
    RANK(p, l).slipped = 1;
    l->left = (uint8_t)run_wanted(p, l);
    if (!p->missed) agar_missed(c, p->ear_thing[clamp(thing, 0, p->things - 1)]);
    p->missed = true;
    if (++p->tries > 1) l->shown = true;
}
void agar_part_done(agar_core *c) {  // the next part is a question of its own
    agar_learn *l = &c->song.learn;
    c->practice.tries = 0;
    l->shown = false;
    l->picked = l->blink = NO_KEY;
    l->turn = TURN_YOURS;
    l->done++;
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
    if (agar_in_play(l)) { agar_play_show(c); return; }
    if (l->mode != LEARN_HEAR) { agar_see_show(c); return; }
    c->practice.tries = 1;
    agar_wrong(c, l->done);
    l->picked = NO_KEY;
    show_key(c, l->from_key);
}

static void choose(agar_core *c, int choice) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR) return;
    agar_practice_stop(c);
    if (choice == l->answer[l->done]) {
        agar_part_done(c);
        if (l->done == l->count) agar_solved(c, PAUSE);
        return;
    }
    l->picked = (uint8_t)choice;
    l->picked_ms = atomic_load(&c->now_ms) | 1;
    agar_wrong(c, l->done);
    if (l->kind == ABOUT_RHYTHM) { agar_sound_rhythm(c, choice); l->turn = TURN_WRONG; agar_later(c, 38 / agar_second(c), THEN_AGAIN); return; }
    agar_tune t;  // yours, and then the question once more
    memset(&t, 0, sizeof t);
    double at = l->kind == ABOUT_KEYS ? play_home(c, &t, .1, choice) : l->kind == ABOUT_PROGRESSIONS ? play_progression(c, &t, .1, choice, false) : play_part(c, &t, .1, l->done, choice, true);
    at += .45;
    for (int i = 0; i < p->heard.count; i++) agar_tune_note(&t, at + p->heard.note[i].at, p->heard.note[i].note, p->heard.note[i].length, p->heard.note[i].velocity - 64);
    t.length = at + p->heard.length;
    agar_play_tune(c, &t);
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
        l->fresh = false;
        p->asked = 0;
        l->level = RANK(p, l).level = (uint8_t)level;
        p->ear_run = 0;
        agar_keep_memory(c);
        agar_practice_stop(c);
        agar_ear_ask(c);
    }
    agar_practice_say(c);
    agar_tell(&c->song, "Level", was, now);
    snprintf(c->song.answer.who, sizeof c->song.answer.who, "%s", agar_level_name(l->mode, l->kind, level));
}

bool agar_ear_key(agar_core *c, int key, int pitch) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (key >= EAR_AGAIN && key < EAR_AGAIN + 2 && agar_has_staff(l)) {  // Staff
        l->staff = p->memory.staff = !l->staff;
        agar_keep_memory(c);
        agar_practice_say(c);
        agar_tell(&c->song, "Staff", l->staff ? "off" : "on", l->staff ? "on" : "off");
        return true;
    }
    if (key >= EAR_AGAIN && l->mode == LEARN_GAME) { if (agar_in_play(l)) agar_play_again(c); else { p->asked = 0; agar_practice_stop(c); agar_ear_ask(c); } agar_practice_say(c); return true; }
    if (key >= EAR_AGAIN) { if (l->turn != TURN_RIGHT && (!p->then || p->then == THEN_GONE)) { l->gone = false; agar_ear_play(c); if (l->mode == LEARN_NAME) agar_see_look(c); agar_practice_say(c); } return true; }
    if (key >= 80 && l->day) { agar_train_open(c, LEARN_PART, key - 80); return true; }
    if (key >= 80) { if (key - 80 < agar_levels(l->mode, l->kind)) set_level(c, key - 79); return true; }
    if (agar_in_play(l)) return agar_play_key(c, key, pitch);
    if (agar_see_builds(l)) return key < 80 ? agar_see_key(c, key, pitch) : true;
    if (l->mode == LEARN_NAME && agar_ear_plays(l, key)) return false;
    if (agar_ear_chooses(l)) {
        agar_field all[AGAR_FIELDS];
        int n = agar_ear_fields(&c->song, all);
        for (int i = 0; i < n; i++) {
            if (key / 16 < all[i].key / 16 || key / 16 >= all[i].key / 16 + all[i].high || key % 16 < all[i].key % 16 || key % 16 >= all[i].key % 16 + all[i].wide) continue;
            if (l->mode == LEARN_NAME) agar_see_choose(c, all[i].item); else choose(c, all[i].item);
            agar_practice_say(c);
            break;
        }
        return true;
    }
    if (l->turn == TURN_RIGHT || p->then) return false;  // it was answered. The key plays anyway
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    if (mod(pitch, 12) == l->answer[l->done]) {
        agar_part_done(c);
        if (l->done == l->count) { agar_wave(c, key); agar_solved(c, PAUSE); }
    } else {
        agar_shake(c, key);
        agar_wrong(c, l->done);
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

static void words_by_ear(const agar_song *s, agar_words *w) {
    static const char *const ASK[AGAR_SUBJECTS] = {"Which note was that?", "Which interval?", "Which scale?", "Major or minor?", "Which chord?", "Which chord?", "Which mode?", "Which rhythm?"};
    const agar_learn *l = &s->learn;
    int n;
    const answer *all = answers(s, &n);
    char one[24], key[16];
    bool keys = !agar_ear_chooses(l);
    snprintf(w->ask, sizeof w->ask, "%s", ASK[l->kind % AGAR_SUBJECTS]);
    static const char *const NUMBER[9] = {"", "one", "two", "three", "four", "five", "six", "seven", "eight"}, *const MANY[AGAR_SUBJECTS] = {"notes", "intervals", "scales", "homes", "chords", "chords", "modes", "rhythms"};
    if (l->count > 1) snprintf(w->ask, sizeof w->ask, "Which %s %s?", NUMBER[l->count % 9], MANY[l->kind % AGAR_SUBJECTS]);
    if (l->kind == ABOUT_KEYS && keys) snprintf(w->ask, sizeof w->ask, l->count > 1 ? "Where are the %s homes?" : "Where is home?", NUMBER[l->count % 9]);
    if (turned(l)) snprintf(w->ask, sizeof w->ask, "Which note is lowest?");
#define TELL(...) snprintf(w->tell, sizeof w->tell, __VA_ARGS__)
    const answer *right = !keys && l->kind != ABOUT_RHYTHM ? &all[l->answer[l->turn == TURN_RIGHT ? l->count - 1 : l->done % 4] % (n ? n : 1)] : NULL;
    if (l->turn == TURN_RIGHT) {
        char list[120] = "";
        for (int i = 0; i < l->count; i++) {  // all of it, if there was more than one
            char part[40];
            if (l->kind == ABOUT_NOTES) name_note(s, l->answer[i], one), snprintf(part, sizeof part, l->count > 1 ? "%.*s" : "%.*s%s", l->count > 1 ? (int)strcspn(one, ",") : 0, one, one);
            else if (l->kind == ABOUT_KEYS) agar_key_name(l->count > 1 ? (agar_home_key){agar_best_name(l->answer[i], l->minor >> i & 1), l->minor >> i & 1} : (agar_home_key){l->wanted, l->minor & 1}, part);
            else snprintf(part, sizeof part, "%s", l->kind == ABOUT_RHYTHM ? "" : all[l->answer[i] % (n ? n : 1)].name);
            snprintf(list + strlen(list), sizeof list - strlen(list), "%s%s", i ? ", " : "", part);
        }
        if (l->kind == ABOUT_NOTES || l->kind == ABOUT_KEYS) TELL("Yes, %s", list);
        else if (l->kind == ABOUT_RHYTHM) TELL("Yes, row %d", l->answer[0] + 1);
        else if (l->count > 1) TELL("Yes, %s", list);
        else TELL("Yes, %s. %s", right->name, right->about);
    } else if (l->shown) {
        if (l->kind == ABOUT_RHYTHM) TELL("It is row %d. Follow its lights while you listen", l->answer[0] + 1);
        else if (l->kind == ABOUT_NOTES) { name_note(s, l->answer[l->done], one); TELL("It is %s. That key blinks", one); }
        else if (keys) { agar_spell(l->count > 1 ? agar_best_name(l->answer[l->done], l->minor >> l->done & 1) : l->wanted, key); TELL("It is %s. That key blinks", key); }
        else TELL("It is %s, the one that blinks. %s", right->name, right->about);
    } else if (l->turn == TURN_WRONG && !keys && l->kind != ABOUT_RHYTHM && l->picked < n) TELL("First %s, which you chose. Then the question again", all[l->picked].name);
    else if (l->turn == TURN_WRONG) TELL(l->kind == ABOUT_RHYTHM ? "First the row you chose. Then the question again" : "Not that one. Listen again");
    else if (l->done) TELL("Right so far. %d more", l->count - l->done);
    else if (l->kind == ABOUT_NOTES) TELL("First the root, which is white. Then press what came after it");
    else if (l->kind == ABOUT_KEYS && l->count > 1) TELL("It starts in one key and ends in another. Press the home of each, in order");
    else if (l->kind == ABOUT_KEYS) TELL(keys ? "It stops before the end. Press the note where it would come to rest" : "Does it feel bright or dark?");
    else if (l->kind == ABOUT_PROGRESSIONS) TELL("The first chord is home, %s. Then press what came after it", all[0].name);
    else if (l->kind == ABOUT_RHYTHM) TELL("It plays twice. The low note is where it starts");
    else TELL("%s", l->turn == TURN_LISTEN ? "Listen" : "Take your time. Again plays it once more");
    if (l->busy && !l->done && !l->shown && l->turn != TURN_RIGHT && l->turn != TURN_WRONG) snprintf(w->tell + strlen(w->tell), sizeof w->tell - strlen(w->tell), ". Stop the music with Play to hear it better");
}

void agar_ear_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    int most = agar_levels(l->mode, l->kind);
    if (l->mode == LEARN_HEAR) words_by_ear(s, w); else if (agar_in_play(l)) agar_play_words(s, w); else agar_see_words(s, w);
    if (l->turn == TURN_RIGHT && l->fresh) { snprintf(w->facts, sizeof w->facts, l->level < most ? "Level %d now: %s" : "That was the last level", l->level + 1, agar_level_name(l->mode, l->kind, l->level + 1)); return; }
    if (l->day) {
        char part[96];
        agar_day_line(l, part);
        snprintf(w->facts, sizeof w->facts, "%s. Level %d: %s", part, l->level, agar_level_name(l->mode, l->kind, l->level));
        return;
    }
    int at = snprintf(w->facts, sizeof w->facts, "Level %d of %d: %s. ", l->level, most, agar_level_name(l->mode, l->kind, l->level));
    if (l->level < most && l->level == l->reached) snprintf(w->facts + at, sizeof w->facts - (size_t)at, "%d more for level %d", l->left, l->level + 1);
    else snprintf(w->facts + at, sizeof w->facts - (size_t)at, "In a row: %d", l->streak);
}

const char *agar_ear_item(int item, char out[32]) {
    if (item >= SEE_NAME) return agar_see_item(item, out);
    const answer *q = item < EAR_NOTE ? NULL : item < EAR_INTERVAL ? &INTERVALS[item - EAR_NOTE] : item < EAR_SCALE ? &INTERVALS[item - EAR_INTERVAL] : item < EAR_KEY ? &SCALES[item - EAR_SCALE]
        : item < EAR_CHORD ? &HOMES[(item - EAR_KEY) % 2] : item < EAR_CHORD + COUNT(CHORDS) ? &CHORDS[item - EAR_CHORD] : item < EAR_NUMERAL ? &TURNS[item - EAR_CHORD - COUNT(CHORDS)]
        : item < EAR_MODE ? &NUMERALS[0][item - EAR_NUMERAL] : item < EAR_RHYTHM ? &MODES[item - EAR_MODE] : NULL;
    if (q) snprintf(out, 32, "%.22s by ear", q->name); else snprintf(out, 32, "rhythms by ear");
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
    if (agar_in_play(l)) agar_play_view(c, s, now, out);
    else if (l->mode != LEARN_HEAR) agar_see_view(c, s, now, out);
    else if (l->kind == ABOUT_NOTES) {  // what it may have been is lit in the colors of the scale, and the root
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
    int n = keys || l->mode == LEARN_GAME ? 0 : agar_ear_fields(s, all);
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
        for (int x = 0; x < (l->row_steps ? l->row_steps : 16) * each; x++) {
            bool hit = l->row[i] >> x / each & 1;
            agar_put_cell(&out[i * 16 + x], shows && column == x / each ? WHITE : hit ? color : AGAR_COLOR(f->color / 8, 1), "", "");
        }
    }
    if (l->kind == ABOUT_RHYTHM && (l->mode == LEARN_HEAR || l->mode == LEARN_NAME)) {
        int steps = l->row_steps ? l->row_steps : 16, each = 16 / steps, beat = steps % 4 ? 2 : steps / 4, column = atomic_load(&c->practice.column[0]);
        for (int x = 0; x < each * steps; x++) agar_put_cell(&out[64 + x], column == x / each ? WHITE : x / each % beat ? 0 : AGAR_COLOR(0, 2), "", "");
    }
    // The bottom row: the levels, or the parts of the day, and once more.
    if (l->day) agar_train_view(s, now, out);
    for (int i = 1; !l->day && i <= agar_levels(l->mode, l->kind); i++) {
        char number[4];
        snprintf(number, sizeof number, "%d", i % 100);
        agar_put_cell(&out[79 + i], i == l->level ? AGAR_COLOR(3, 7) : AGAR_COLOR(3, i <= l->reached ? 3 : 1), number, "");
    }
    bool see = agar_has_staff(l);
    for (int k = EAR_AGAIN; k < LEARN_KEYS; k++) agar_put_cell(&out[k], AGAR_COLOR(9, l->turn == TURN_LISTEN ? 7 : 4), k == EAR_AGAIN + 2 && see ? "Hear it" : k == EAR_AGAIN && !see ? l->mode == LEARN_SEEK ? "Hear it" : "Again" : "", "");
    for (int k = EAR_AGAIN; see && k < EAR_AGAIN + 2; k++) agar_put_cell(&out[k], AGAR_COLOR(6, l->staff ? 7 : 2), k == EAR_AGAIN ? "Staff" : "", "");
}
