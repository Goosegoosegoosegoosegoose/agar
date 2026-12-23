// What a scale is made of: how its notes are spelled, their intervals, the steps between them, its key signature and
// chords, and where one hand can play it on the Keys page.
#include "agar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int up, letter; const char *shortname, *name, *about, *shape; } interval;  // up = half steps
enum { R, m2, M2, m3, M3, P4, A4, d5, P5, A5, m6, M6, m7, M7, END = -1 };
static const interval INTERVALS[] = {
    [R] = {0, 0, "R", "root", "Home. The scale is named after it", ""},
    [m2] = {1, 1, "m2", "minor 2nd", "The smallest step there is. Tense", "1 key right"},
    [M2] = {2, 1, "M2", "major 2nd", "A whole step, like most scale steps", "2 keys right"},
    [m3] = {3, 2, "m3", "minor 3rd", "It makes a scale or chord minor", "1 row up, 2 keys left"},
    [M3] = {4, 2, "M3", "major 3rd", "It makes a scale or chord major", "1 row up, 1 key left"},
    [P4] = {5, 3, "P4", "perfect 4th", "Open and steady. One step back on the circle", "1 row straight up"},
    [A4] = {6, 3, "A4", "augmented 4th", "Half an octave, the tritone. Restless", "1 row up, 1 key right"},
    [d5] = {6, 4, "d5", "diminished 5th", "Half an octave, the tritone. Restless", "1 row up, 1 key right"},
    [P5] = {7, 4, "P5", "perfect 5th", "The root's best partner. One step forward on the circle", "1 row up, 2 keys right"},
    [A5] = {8, 4, "A5", "augmented 5th", "A perfect 5th stretched by a half step", "2 rows up, 2 keys left"},
    [m6] = {8, 5, "m6", "minor 6th", "Dark. A major 3rd turned upside down", "2 rows up, 2 keys left"},
    [M6] = {9, 5, "M6", "major 6th", "Warm. A minor 3rd turned upside down", "2 rows up, 1 key left"},
    [m7] = {10, 6, "m7", "minor 7th", "Bluesy. It makes a chord want to move on", "2 rows straight up"},
    [M7] = {11, 6, "M7", "major 7th", "A half step under the root, and pulls up to it", "2 rows up, 1 key right"},
};

enum { CHROMATIC, MAJOR, MINOR, PENTA, HIRA, IWATO, TETRA, USER, MAJOR_PENTA, BLUES, HARMONIC, DORIAN, PHRYGIAN, LYDIAN, MIXOLYDIAN, LOCRIAN, MELODIC, WHOLE, DIMINISHED };
static const struct { const char *name; int8_t notes[9]; } SCALES[AGAR_SCALES] = {
    [CHROMATIC] = {"chromatic", {END}},
    [MAJOR] = {"major", {R, M2, M3, P4, P5, M6, M7, END}},
    [MINOR] = {"minor", {R, M2, m3, P4, P5, m6, m7, END}},
    [PENTA] = {"minor pentatonic", {R, m3, P4, P5, m7, END}},
    [HIRA] = {"hirajoshi", {R, M2, m3, P5, m6, END}},
    [IWATO] = {"iwato", {R, m2, P4, d5, m7, END}},
    [TETRA] = {"tetra", {R, M3, P5, M7, END}},
    [USER] = {"user scale", {END}},
    [MAJOR_PENTA] = {"major pentatonic", {R, M2, M3, P5, M6, END}},
    [BLUES] = {"blues", {R, m3, P4, d5, P5, m7, END}},
    [HARMONIC] = {"harmonic minor", {R, M2, m3, P4, P5, m6, M7, END}},
    [DORIAN] = {"Dorian", {R, M2, m3, P4, P5, M6, m7, END}},
    [PHRYGIAN] = {"Phrygian", {R, m2, m3, P4, P5, m6, m7, END}},
    [LYDIAN] = {"Lydian", {R, M2, M3, A4, P5, M6, M7, END}},
    [MIXOLYDIAN] = {"Mixolydian", {R, M2, M3, P4, P5, M6, m7, END}},
    [LOCRIAN] = {"Locrian", {R, m2, m3, P4, d5, m6, m7, END}},
    [MELODIC] = {"melodic minor", {R, M2, m3, P4, P5, M6, M7, END}},
    [WHOLE] = {"whole tone", {R, M2, M3, A4, A5, m7, END}},
    [DIMINISHED] = {"diminished", {R, M2, m3, P4, d5, m6, M6, M7, END}},
};

static int mod(int a, int n) { return ((a % n) + n) % n; }

const char *agar_scale_name(int scale) { return SCALES[scale < 0 || scale >= AGAR_SCALES ? USER : scale].name; }

void agar_interval(int half_steps, const char **name, const char **about) {
    static const int BY[12] = {R, m2, M2, m3, M3, P4, d5, P5, m6, M6, m7, M7};
    const interval *i = &INTERVALS[BY[half_steps % 12]];
    *name = half_steps % 12 == 0 ? "octave" : half_steps % 12 == 6 ? "tritone" : i->name;
    *about = half_steps % 12 == 0 ? "The same note again, higher" : half_steps % 12 == 6 ? "Three whole steps, half an octave. Restless" : i->about;
}

// Every letter once: the root's letter decides the others. Of two possible spellings, the one with fewer sharps or flats.
static void spell(agar_lesson *l, int root, const int *kinds) {
    static const int NATURAL[7] = {0, 2, 4, 5, 7, 9, 11};
    int best = 1 << 20, first = 0;
    for (int a = 0; a < 7; a++) {
        int off = mod(root - NATURAL[a] + 6, 12) - 6;
        if (off < -1 || off > 1) continue;
        int cost = abs(off) * 5 - (off > 0);
        for (int i = 0; i < l->count; i++) cost += 10 * abs(mod(root + INTERVALS[kinds[i]].up - NATURAL[(a + INTERVALS[kinds[i]].letter) % 7] + 6, 12) - 6);
        if (cost < best) { best = cost; first = a; }
    }
    for (int i = 0; i < l->count; i++) {
        int a = (first + INTERVALS[kinds[i]].letter) % 7, off = mod(l->note[i].pc - NATURAL[a] + 6, 12) - 6, at = 0;
        l->note[i].name[at++] = "CDEFGAB"[a];
        for (int k = 0; k < abs(off) && at < 4; k++) l->note[i].name[at++] = off > 0 ? '#' : 'b';
        l->note[i].name[at] = 0;
    }
}

static const char *name_at(const agar_lesson *l, int i) { return l->note[i % l->count].name; }

// "2 sharps: F# C#", in the order they are added.
static void signature(const agar_lesson *l, char *out, size_t size) {
    int sharps = 0, flats = 0;
    char list[32] = "";
    for (int i = 0; i < l->count; i++) { sharps += strchr(l->note[i].name, '#') != NULL; flats += strchr(l->note[i].name + 1, 'b') != NULL; }
    if (!sharps && !flats) { snprintf(out, size, "No sharps or flats"); return; }
    const char *order = sharps ? "FCGDAEB" : "BEADGCF";
    for (; *order; order++)
        for (int i = 0; i < l->count; i++)
            if (l->note[i].name[0] == *order && l->note[i].name[1]) { strcat(list, " "); strcat(list, l->note[i].name); }
    int n = sharps ? sharps : flats;
    snprintf(out, size, "%d %s%s:%s", n, sharps ? "sharp" : "flat", n > 1 ? "s" : "", list);
}

static void describe(agar_lesson *l, int scale) {
    char sig[48];
    const char *root = name_at(l, 0);
    signature(l, sig, sizeof sig);
#define SAY(...) snprintf(l->about, sizeof l->about, __VA_ARGS__)
    switch (scale) {
        case MAJOR: SAY("%s. Same notes as %s minor", sig, name_at(l, 5)); break;
        case MINOR: SAY("%s. Same notes as %s major", sig, name_at(l, 2)); break;
        case DORIAN: SAY("%s. Same notes as %s major", sig, name_at(l, 6)); break;
        case PHRYGIAN: SAY("%s. Same notes as %s major", sig, name_at(l, 5)); break;
        case LYDIAN: SAY("%s. Same notes as %s major", sig, name_at(l, 4)); break;
        case MIXOLYDIAN: SAY("%s. Same notes as %s major", sig, name_at(l, 3)); break;
        case LOCRIAN: SAY("%s. Same notes as %s major", sig, name_at(l, 1)); break;
        case HARMONIC: SAY("%s minor with its 7th raised to %s", root, name_at(l, 6)); break;
        case MELODIC: SAY("%s minor with its 6th and 7th raised to %s and %s", root, name_at(l, 5), name_at(l, 6)); break;
        case PENTA: SAY("%s minor without its 2nd and 6th", root); break;
        case MAJOR_PENTA: SAY("%s major without its 4th and 7th", root); break;
        case BLUES: SAY("%s minor pentatonic plus %s, the blue note", root, name_at(l, 3)); break;
        case HIRA: case IWATO: SAY("A five-note scale from Japan"); break;
        case TETRA: SAY("The four notes of a %s major 7th chord", root); break;
        case WHOLE: SAY("Only whole steps, so any of its notes can feel like the root"); break;
        case DIMINISHED: SAY("Whole and half steps take turns"); break;
        case CHROMATIC: SAY("All 12 notes, a half step apart"); break;
        default: SAY("Your own. Change its notes on the Scale page"); break;
    }
#undef SAY
}

// A chord on every note, stacking thirds from the scale.
static void chords(agar_lesson *l) {
    static const char *const BIG[7] = {"I", "II", "III", "IV", "V", "VI", "VII"}, *const SMALL[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    size_t at = 0;
    l->chords[0] = 0;
    if (l->count != 7) return;
    for (int i = 0; i < 7; i++) {
        int third = mod(l->note[(i + 2) % 7].up - l->note[i].up, 12), fifth = mod(l->note[(i + 4) % 7].up - l->note[i].up, 12);
        const char *number = third == 4 ? BIG[i] : SMALL[i], *mark = "", *kind = "";
        if (third == 4 && fifth == 8) { mark = "+"; kind = "aug"; }
        else if (third == 3 && fifth == 6) { mark = "\u00B0"; kind = "dim"; }
        else if (third == 3 && fifth == 7) kind = "m";
        else if (third != 4 || fifth != 7) continue;
        int n = snprintf(l->chords + at, sizeof l->chords - at, "%s%s%s %s%s", at ? "    " : "", number, mark, name_at(l, i), kind);
        if (n < 0 || (size_t)n >= sizeof l->chords - at) return;
        at += (size_t)n;
    }
}

// ---------------------------------------------------------------- one hand position
// Four fingers, one column each, over three rows from a root up to the next one. The index finger may reach one column
// back and the little finger one further, if the scale leaves no other way.

typedef struct { int row, col, finger; } seat;
typedef struct { int up[13], count, side, best; seat now[13], found[13]; } hunt;

static void seats(hunt *h, int i, int cost) {
    if (cost >= h->best) return;
    if (i == h->count) { h->best = cost; memcpy(h->found, h->now, sizeof h->now); return; }
    for (int row = i ? h->now[i - 1].row : 0; row < 3; row++) {
        int col = h->up[i] - 5 * row, finger = col - h->side + 1, extra = 0;
        if (finger == 0) { finger = 1; extra = 2; }
        if (finger == 5) { finger = 4; extra = 3; }
        if (finger < 1 || finger > 4) continue;
        if (i && h->now[i - 1].row == row && h->now[i - 1].finger >= finger) continue;  // a finger plays one key per row
        h->now[i] = (seat){row, col, finger};
        seats(h, i + 1, cost + extra);
    }
}

static void place_hand(agar_lesson *l, int root, int place) {
    hunt h = {.count = l->count + 1, .best = 1000};
    for (int i = 0; i < l->count; i++) h.up[i] = l->note[i].up;
    h.up[l->count] = 12;
    for (h.side = -1; h.side <= 0; h.side++) seats(&h, 0, 0);
    bool fingers = h.best < 1000;
    if (!fingers)  // too many notes for one hand: show where they are, without numbers
        for (int i = 0; i < h.count; i++) h.found[i] = (seat){h.up[i] < 12 ? h.up[i] / 5 : 2, h.up[i] < 12 ? h.up[i] % 5 : 2, 0};

    int spots[32], count = 0, middle = 0, nearest = 1000;
    for (int row = 5; row >= 2; row--)  // from low to high
        for (int col = 0; col < 16; col++) {
            if ((30 + 5 * (7 - row) + col) % 12 != root) continue;
            bool fits = true;
            for (int i = 0; i < h.count; i++) fits &= col + h.found[i].col >= 0 && col + h.found[i].col < 16;
            if (!fits || count == 32) continue;
            int away = abs(col - 6) + (5 - row) * 3;
            if (away < nearest) { nearest = away; middle = count; }
            spots[count++] = row * 16 + col;
        }
    if (!count) return;
    int from = spots[(middle + place) % count];
    for (int i = 0; i < h.count; i++) {
        int key = from - 16 * h.found[i].row + h.found[i].col;
        l->finger[key] = (int8_t)h.found[i].finger;
        l->order[key] = (int8_t)i;
    }
}

void agar_teach(const agar_song *s, agar_lesson *l) {
    const agar_track *t = &s->p.t[s->cur];
    agar_teach_scale(t->v[AP_SCALE], t->v[AP_ROOT], agar_scale(t), s->place, l);
}

void agar_teach_scale(int scale, int root, unsigned notes, int place, agar_lesson *l) {
    int kinds[12];
    memset(l, 0, sizeof *l);
    memset(l->finger, -1, sizeof l->finger);
    memset(l->order, -1, sizeof l->order);
    if (SCALES[scale].notes[0] != END) {
        while (SCALES[scale].notes[l->count] != END) { kinds[l->count] = SCALES[scale].notes[l->count]; l->count++; }
    } else {  // chromatic or the user's own: named by distance alone
        static const int BY[12] = {R, m2, M2, m3, M3, P4, d5, P5, m6, M6, m7, M7};
        notes = (notes >> root | notes << (12 - root)) & 0xFFF;
        for (int up = 0; up < 12; up++) if (notes >> up & 1) kinds[l->count++] = up == 6 && !(notes >> 5 & 1) ? A4 : BY[up];
    }
    for (int i = 0; i < l->count; i++) {
        const interval *k = &INTERVALS[kinds[i]];
        l->note[i] = (agar_degree){.pc = (uint8_t)((root + k->up) % 12), .up = (uint8_t)k->up, .shortname = k->shortname, .longname = k->name, .about = k->about, .shape = k->shape};
        snprintf(l->note[i].name, sizeof l->note[i].name, "%s", AGAR_NOTE_NAMES[l->note[i].pc]);
    }
    for (int i = 0; i < l->count; i++) l->note[i].step = (uint8_t)((i + 1 < l->count ? l->note[i + 1].up : l->note[0].up + 12) - l->note[i].up);
    if (scale != CHROMATIC && l->note[0].up == 0) spell(l, root, kinds);
    snprintf(l->title, sizeof l->title, "%s %s", l->note[0].up ? AGAR_NOTE_NAMES[root] : l->note[0].name, agar_scale_name(scale));
    describe(l, scale);
    chords(l);
    place_hand(l, root, place);
}

// One color, one meaning, on every page that shows notes: how far the note is above the root. The notes that carry the
// sound of a scale or chord are bright and far apart in hue. The notes between them share a quiet blue.
uint8_t agar_interval_color(const char *shortname) {
    if (!shortname || !shortname[0]) return 0;
    if (shortname[0] == 'R') return AGAR_COLOR(3, 6);  // yellow
    switch (shortname[1]) {
        case '3': return AGAR_COLOR(14, 6);            // pink
        case '5': return AGAR_COLOR(9, 6);             // light blue
        case '7': return AGAR_COLOR(6, 6);             // green
        default: return AGAR_COLOR(11, 4);             // 2nd, 4th, 6th
    }
}

const agar_degree *agar_find_degree(const agar_lesson *l, int pc) {
    for (int i = 0; i < l->count; i++) if (l->note[i].pc == pc) return &l->note[i];
    return NULL;
}

// A note's name the way the scale spells it, with its octave.
void agar_spelled(const agar_lesson *l, int note, char out[8]) {
    static const int NATURAL[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    const agar_degree *d = agar_find_degree(l, note % 12);
    const char *name = d ? d->name : AGAR_NOTE_NAMES[note % 12];
    int off = 0;
    for (const char *p = name + 1; *p; p++) off += *p == '#' ? 1 : -1;
    snprintf(out, 8, "%s%d", name, (note - off - NATURAL[name[0] - 'A']) / 12 - 1);
}

// ---------------------------------------------------------------- every interval, for the window's page

const agar_fact AGAR_FACTS[AGAR_INTERVALS] = {
    {"R", "Root", 0, 0, "1", "The note everything is measured from.", "One note, at rest.", "Home. It names the scale and the chord.", "Where you are", "Octave"},
    {"m2", "Minor 2nd", 1, 1, "b2", "The smallest step there is, one half step.", "Two notes that rub. Tense.", "Leans into its neighbor.", "1 key right", "Major 7th"},
    {"M2", "Major 2nd", 2, 1, "2", "A whole step, two half steps.", "Open, on its way.", "The usual step of a scale.", "2 keys right", "Minor 7th"},
    {"m3", "Minor 3rd", 3, 2, "b3", "Three half steps.", "Dark and soft.", "Makes a scale or a chord minor.", "1 row up, 2 keys left", "Major 6th"},
    {"M3", "Major 3rd", 4, 2, "3", "Four half steps.", "Bright and sweet.", "Makes a scale or a chord major.", "1 row up, 1 key left", "Minor 6th"},
    {"P4", "Perfect 4th", 5, 3, "4", "Five half steps. Major and minor share it.", "Open, a little unsettled.", "One step back on the circle of fifths.", "1 row straight up", "Perfect 5th"},
    {"A4", "Augmented 4th", 6, 3, "#4", "Six half steps, counted as four letters. The tritone.", "Restless.", "The bright note of Lydian.", "1 row up, 1 key right", "Diminished 5th"},
    {"d5", "Diminished 5th", 6, 4, "b5", "The same six half steps, counted as five letters.", "Restless.", "The blue note, and the 5th of a diminished chord.", "1 row up, 1 key right", "Augmented 4th"},
    {"P5", "Perfect 5th", 7, 4, "5", "Seven half steps. Major and minor share it.", "Empty and strong.", "The frame of most chords. One step forward on the circle.", "1 row up, 2 keys right", "Perfect 4th"},
    {"A5", "Augmented 5th", 8, 4, "#5", "Eight half steps, counted as five letters.", "Stretched, floating.", "The 5th of an augmented chord.", "2 rows up, 2 keys left", "Diminished 4th"},
    {"m6", "Minor 6th", 8, 5, "b6", "The same eight half steps, counted as six letters.", "Dark, reaching.", "In minor it leans down on the 5th.", "2 rows up, 2 keys left", "Major 3rd"},
    {"M6", "Major 6th", 9, 5, "6", "Nine half steps.", "Warm and open.", "The top note of major pentatonic.", "2 rows up, 1 key left", "Minor 3rd"},
    {"m7", "Minor 7th", 10, 6, "b7", "Ten half steps, a whole step under the octave.", "Bluesy, unfinished.", "Makes a chord want to move on.", "2 rows straight up", "Major 2nd"},
    {"M7", "Major 7th", 11, 6, "7", "Eleven half steps, a half step under the octave.", "Sharp, almost there.", "The leading tone. It pulls up to the root.", "2 rows up, 1 key right", "Minor 2nd"},
    {"P8", "Octave", 12, 7, "8", "Twelve half steps. The same letter again.", "One note, twice.", "The root again, higher.", "2 rows up, 2 keys right", "Root"},
};

void agar_spell_fact(const agar_lesson *l, int fact, char out[8]) {
    static const int NATURAL[7] = {0, 2, 4, 5, 7, 9, 11};
    int root = 0, letter;
    if (l->count) root = mod(l->note[0].pc - l->note[0].up, 12);
    letter = ((l->count && !l->note[0].up ? l->note[0].name : AGAR_NOTE_NAMES[root])[0] - 'C' + 7) % 7;
    letter = (letter + AGAR_FACTS[fact].letters) % 7;
    int off = mod(root + AGAR_FACTS[fact].up - NATURAL[letter] + 6, 12) - 6;
    int at = snprintf(out, 8, "%c", "CDEFGAB"[letter]);
    for (int i = 0; i < (off < 0 ? -off : off) && at < 7; i++) at += snprintf(out + at, (size_t)(8 - at), off > 0 ? "#" : "b");
}
