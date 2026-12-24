// The exercises by eye. Name: keys light up and you say what they are. Build: Petri gives a name and you play all of it.
// Both work on a staff in the window too. They have levels like the exercises by ear, and use what ear.c has for that.
//
// Every question is made of written notes, agar_learn.note. The grid lights them, the window writes them, and Hear it plays
// them. So the three can't say different things.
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

static const agar_level NAME_[AGAR_SUBJECTS][AGAR_LEVELS + 1] = {
    {{"C D E F G A B", 1, 1, 0}, {"Higher and lower", 1, 1, SEE_FAR}, {"Sharps and flats too", 2, 1, 0}, {"Low notes", 2, 1, SEE_LOW | SEE_FAR}, {"Three in a row", 2, 3, SEE_BOTH}, {"In a key", 3, 3, SEE_SIGN | SEE_BOTH}, {"Five in a row", 3, 5, SEE_SIGN | SEE_BOTH}, {"Other clefs", 2, 3, SEE_RARE}, {"A quick look at three", 2, 3, SEE_QUICK | SEE_BOTH}, {"A quick look at five", 3, 5, SEE_QUICK | SEE_SIGN | SEE_BOTH}, {0}},
    {{"3rds, 4th, 5th and octave", 1, 1, 0}, {"2nds and 6ths too", 2, 1, 0}, {"All twelve", 3, 1, 0}, {"Low notes, up or down", 3, 1, SEE_LOW | SEE_DOWN}, {"In a key", 3, 1, SEE_SIGN | SEE_BOTH | SEE_DOWN}, {"Wider than an octave", 3, 1, SEE_WIDE}, {"Two in a row", 3, 2, SEE_DOWN}, {"Three in a row", 3, 3, SEE_DOWN | SEE_BOTH}, {"Other clefs", 3, 2, SEE_DOWN | SEE_RARE}, {"A quick look", 3, 1, SEE_QUICK | SEE_BOTH | SEE_DOWN}, {"A quick look at two", 3, 2, SEE_QUICK | SEE_BOTH | SEE_DOWN}, {0}},
    {{"Major, minor and their pentatonics", 1, 1, 0}, {"Eight to choose from", 2, 1, 0}, {"Twelve to choose from", 3, 1, 0}, {"All sixteen", 4, 1, 0}, {"Low notes", 4, 1, SEE_LOW}, {"Going down", 4, 1, SEE_DOWN | SEE_BOTH}, {"A quick look", 4, 1, SEE_QUICK | SEE_BOTH}, {0}},
    {{"Major, up to three signs", 1, 1, 0}, {"All the major keys", 2, 1, 0}, {"Minor, up to three signs", 1, 1, SEE_MINOR}, {"All the minor keys", 2, 1, SEE_MINOR}, {"Major, then the minor one with the same notes", 2, 2, SEE_PAIR | SEE_BOTH}, {"A quick look at both", 2, 2, SEE_PAIR | SEE_BOTH | SEE_QUICK}, {0}},
    {{"Major, minor, dim and aug", 1, 1, 0}, {"Sus chords too", 2, 1, 0}, {"7ths too", 3, 1, 0}, {"Rare 7ths too", 4, 1, 0}, {"All sixteen", 5, 1, SEE_BOTH}, {"Any note lowest", 7, 1, SEE_TURN}, {"Its root, then its kind", 5, 2, SEE_ROOT}, {"Root and kind, any note lowest", 7, 2, SEE_ROOT | SEE_TURN | SEE_BOTH}, {"A quick look", 5, 1, SEE_QUICK | SEE_BOTH}, {"A quick look at root and kind", 7, 2, SEE_ROOT | SEE_TURN | SEE_QUICK | SEE_BOTH}, {0}},
    {{"Three to choose from", 1, 1, 0}, {"All chords of the key", 2, 1, 0}, {"Any note lowest", 2, 1, SEE_TURN}, {"With 7ths", 2, 1, SEE_RICH | SEE_BOTH}, {"From outside the key too", 7, 1, 0}, {"Three in a row", 2, 3, SEE_TURN}, {"Four with 7ths, some from outside", 7, 4, SEE_RICH}, {"A quick look at three", 2, 3, SEE_QUICK}, {0}},
    {{"Dorian, Phrygian, Mixolydian", 1, 1, 0}, {"Lydian, major and minor too", 2, 1, 0}, {"All seven", 3, 1, 0}, {"Harmonic and melodic minor too", 4, 1, 0}, {"All fourteen", 5, 1, SEE_BOTH}, {"In a key", 3, 1, SEE_SIGN | SEE_BOTH}, {"Only the key and the first note", 3, 1, SEE_SIGN | SEE_FIRST | SEE_BOTH}, {"A quick look", 5, 1, SEE_QUICK | SEE_BOTH}, {0}},
    {{"Beats and halves", 1, 1, 0}, {"Quarters of a beat too", 2, 1, 0}, {"Off the beat", 3, 1, 0}, {"Only one hit is different", 4, 1, 0}, {"Triplets", 5, 1, 0}, {"In five or seven", 6, 1, 0}, {"In five or seven, one hit is different", 7, 1, 0}, {"A quick look", 3, 1, SEE_QUICK}, {0}}};
static const agar_level BUILD_[AGAR_SUBJECTS][AGAR_LEVELS + 1] = {
    {{"Three notes", 1, 3, 0}, {"Three, with sharps and flats", 2, 3, 0}, {"Five notes", 2, 5, SEE_BOTH}, {"Eight notes, a tune", 3, 8, SEE_SIGN}, {"Eight low notes", 3, 8, SEE_SIGN | SEE_LOW}, {"Eight from anywhere", 2, 8, SEE_BOTH | SEE_FAR}, {"Eight in other clefs", 3, 8, SEE_SIGN | SEE_RARE}, {"Sixteen notes", 3, 16, SEE_SIGN | SEE_BOTH}, {0}},
    {{"3rds, 4th, 5th and octave", 1, 1, 0}, {"All twelve, up", 3, 1, 0}, {"All twelve, up or down", 3, 1, SEE_DOWN | SEE_BOTH}, {"Two in a row", 3, 2, SEE_DOWN}, {"Three in a row", 3, 3, SEE_DOWN | SEE_BOTH}, {"Five in a row", 3, 5, SEE_DOWN}, {0}},
    {{"Major, minor and their pentatonics", 1, 1, 0}, {"Eight to know", 2, 1, 0}, {"Twelve to know", 3, 1, 0}, {"All of them", 4, 1, SEE_BOTH}, {"Going down", 4, 1, SEE_DOWN}, {"In 3rds", 3, 1, SEE_THIRDS}, {"In 3rds, all of them", 4, 1, SEE_THIRDS | SEE_BOTH}, {0}},
    {{"Major, up to three signs", 1, 1, 0}, {"All the major keys", 2, 1, 0}, {"Minor, up to three signs", 1, 1, SEE_MINOR}, {"All the minor keys", 2, 1, SEE_MINOR}, {"In the order they are written", 2, 1, SEE_ORDER | SEE_BOTH}, {0}},
    {{"Major, minor, dim and aug", 1, 1, 0}, {"Sus chords too", 2, 1, 0}, {"7ths too", 3, 1, 0}, {"Rare 7ths too", 4, 1, 0}, {"All sixteen", 5, 1, SEE_BOTH}, {"From the lowest note up", 7, 1, SEE_TURN | SEE_ORDER}, {"Two in a row", 5, 2, 0}, {"Three in a row", 5, 3, SEE_BOTH}, {0}},
    {{"One chord", 2, 1, 0}, {"Two chords", 2, 2, 0}, {"Three chords", 2, 3, 0}, {"Three with 7ths", 2, 3, SEE_RICH}, {"Some from outside the key", 7, 3, SEE_BOTH}, {"Four with 7ths", 7, 4, SEE_RICH}, {0}},
    {{"Dorian, Phrygian, Mixolydian", 1, 1, 0}, {"Lydian, major and minor too", 2, 1, 0}, {"All seven", 3, 1, 0}, {"Harmonic and melodic minor too", 4, 1, 0}, {"All fourteen", 5, 1, SEE_BOTH}, {"Going down", 5, 1, SEE_DOWN}, {"In 3rds", 5, 1, SEE_THIRDS}, {0}},
    {{"Beats and halves", 1, 1, 0}, {"Quarters of a beat too", 2, 1, 0}, {"Off the beat", 3, 1, 0}, {"Triplets", 5, 1, 0}, {"In five or seven", 6, 1, 0}, {"By ear", 1, 1, SEE_EAR}, {"By ear, quarters of a beat too", 2, 1, SEE_EAR}, {"By ear, off the beat", 3, 1, SEE_EAR}, {"By ear, triplets", 5, 1, SEE_EAR}, {"By ear, in five or seven", 6, 1, SEE_EAR}, {0}}};
// Against the clock: Catch, and Round the circle. as, for the circle: 1 to 3 the keys, 4 what each one adds, 5 the minor ones.
static const agar_level CATCH[] = {{"C D E F G A B", 1, 1, SEE_TIME(60)}, {"Sharps and flats too", 2, 1, SEE_TIME(60)}, {"Quicker", 2, 1, SEE_TIME(40)}, {"Two at once", 2, 2, SEE_TIME(70) | SEE_PAIR}, {"Written on a staff", 1, 1, SEE_TIME(60) | SEE_STAFF}, {"Quicker still", 2, 1, SEE_TIME(25)}, {"Three in this order", 2, 3, SEE_TIME(70)},
    {"On a staff, sharps and flats too", 2, 1, SEE_TIME(45) | SEE_STAFF | SEE_BOTH}, {"Two at once, quicker", 2, 2, SEE_TIME(40) | SEE_PAIR}, {"Five in this order", 2, 5, SEE_TIME(75)}, {"As fast as it gets", 2, 1, SEE_TIME(16)}, {0}},
    CIRCLE[] = {{"Four steps in 5ths", 1, 4, SEE_TIME(160)}, {"Four steps in 4ths", 1, 4, SEE_TIME(160) | SEE_DOWN}, {"Eight steps in 5ths", 2, 8, SEE_TIME(240)}, {"Eight steps in 4ths", 2, 8, SEE_TIME(240) | SEE_DOWN}, {"All the way round in 5ths", 3, 12, SEE_TIME(320)}, {"All the way round in 4ths", 3, 12, SEE_TIME(320) | SEE_DOWN},
    {"The sharp each key adds", 4, 6, SEE_TIME(240)}, {"The flat each key adds", 4, 6, SEE_TIME(240) | SEE_DOWN}, {"The minor keys beside them", 5, 8, SEE_TIME(300) | SEE_BOTH}, {"All the way round, quicker", 3, 12, SEE_TIME(170) | SEE_BOTH}, {0}};
// Praxis for Solos and Rhythm.
static const agar_level SOLO[] = {{"The note that makes a mode", 1, 1, 0}, {"The blue note", 2, 1, 0}, {"Which major key has these notes?", 3, 1, 0}, {"3rd and 7th of a chord", 4, 1, 0}, {"The note to avoid over a chord", 5, 1, 0}, {"A half step into the chord", 6, 1, 0}, {"The 3rds of ii V I", 7, 1, 0}, {"The 3rds and 7ths of ii V I", 8, 1, 0}, {0}},
    PLACE[] = {{"Beats and halves", 1, 1, 0}, {"Quarters of a beat too", 2, 1, 0}, {"Just before and after a beat", 3, 1, 0}, {"Triplets", 4, 1, 0}, {"The same place in every beat", 5, 1, 0}, {"Every 3rd step, every 5th step", 6, 1, 0}, {0}}, NOTHING[] = {{0}};
const agar_level *agar_see_levels(int mode, int subject) {
    subject = clamp(subject, 0, AGAR_SUBJECTS - 1);
    if (mode == LEARN_SEEK) return subject == ABOUT_SOLOS ? SOLO : subject == ABOUT_RHYTHM ? PLACE : NOTHING;
    if (mode == LEARN_GAME) return subject == ABOUT_NOTES ? CATCH : subject == ABOUT_KEYS ? CIRCLE : agar_play_levels(subject);
    return (mode == LEARN_BUILD ? BUILD_ : NAME_)[subject];
}
bool agar_see_builds(const agar_learn *l) { return l->mode == LEARN_BUILD || l->mode == LEARN_SEEK || (l->mode == LEARN_GAME && !agar_in_play(l)); }
bool agar_has_staff(const agar_learn *l) { return l->mode == LEARN_NAME || l->mode == LEARN_BUILD || (l->mode == LEARN_SEEK && l->kind == ABOUT_SOLOS); }
static const agar_level *level_of(const agar_learn *l) { return &agar_see_levels(l->mode, l->kind)[clamp(l->level, 1, agar_levels(l->mode, l->kind)) - 1]; }

// ---------------------------------------------------------------- what is remembered about it

static const uint8_t FIRST_ITEM[SET_RHYTHMS + 1] = {0, 12, 24, 40, 52, 64, 80, 94, 108};
static int item_of(const agar_learn *l, int set, int i) { return (l->mode != LEARN_NAME ? SEE_BUILD : SEE_NAME) + FIRST_ITEM[set] + i; }

int agar_memory_first(int mode, int subject, int *count) {
    static const uint8_t SET[AGAR_SUBJECTS + 1] = {0, 12, 24, 40, 64, 80, 94, 108, 116}, EAR[AGAR_SUBJECTS + 1] = {0, 12, 24, 40, 46, 76, 90, 104, 112};
    static const struct { uint8_t first, count; } FIND[AGAR_SUBJECTS] = {{MEM_NOTE, 12}, {MEM_INTERVAL, 11}, {MEM_NAME, 7}, {MEM_MAJOR, 24}, {0, 0}, {MEM_NUMERAL, 7}, {0, 0}, {0, 0}};
    subject = clamp(subject, 0, AGAR_SUBJECTS - 1);
    *count = 0;
    if (mode == LEARN_FIND) { *count = FIND[subject].count; return FIND[subject].first; }
    if (!agar_exercise(mode)) return 0;
    const uint8_t *of = mode == LEARN_HEAR ? EAR : SET;
    *count = of[subject + 1] - of[subject];
    return (mode == LEARN_HEAR ? EAR_NOTE : mode == LEARN_NAME ? SEE_NAME : SEE_BUILD) + of[subject];
}

const char *agar_see_item(int item, char out[32]) {
    bool build = item >= SEE_BUILD;
    int i = item - (build ? SEE_BUILD : SEE_NAME), set = SET_RHYTHMS, n;
    char name[24], root[5];
    while (set && i < FIRST_ITEM[set]) set--;
    i -= FIRST_ITEM[set];
    const agar_choice *all = agar_answers(set, false, &n);
    if (set == SET_NOTES) snprintf(name, sizeof name, "%s", AGAR_NOTE_NAMES[i]);
    else if (set == SET_MAJOR || set == SET_MINOR) { agar_spell(agar_best_name(i, set == SET_MINOR), root); snprintf(name, sizeof name, "%s %s", root, set == SET_MINOR ? "minor" : "major"); }
    else snprintf(name, sizeof name, "%.20s", set == SET_RHYTHMS || i >= n ? "rhythms" : all[i].name);
    const char *kind = set == SET_CHORDS ? " chord" : set == SET_SCALES && (i == 0 || i == 4) ? " scale" : "";  // there is more than one kind of minor
    snprintf(out, 32, "%s%s to %s", name, kind, build ? "build" : "name");
    return out;
}

// ---------------------------------------------------------------- how it is written

static const int BASE[7] = {0, 2, 4, 5, 7, 9, 11};
// How many letters each half step is up, where it isn't one letter for each note.
static const uint8_t INTERVAL_LETTERS[12] = {1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7};
static const char *const SCALE_LETTERS[16] = {"", "0 1 2 4 5 7", "0 1 2 2 4 5 7", "", "", "0 2 3 4 6 7", "0 2 3 4 4 6 7", "", "", "", "", "", "0 1 2 3 4 6 7", "0 1 2 3 4 5 5 6 7", "0 0 1 1 2 3 3 4 4 5 5 6 7", "0 1 2 4 5 7"},
    *const CHORD_LETTERS[16] = {"", "", "", "", "0 1 4", "0 3 4", "0 2 4 5", "0 2 4 5", "", "", "", "", "", "", "", ""}, *const CHORD_SIGN[16] = {"", "m", "dim", "aug", "sus2", "sus4", "6", "m6", "7", "maj7", "m7", "m7b5", "dim7", "mMaj7", "9", "m9"};

int agar_pitch(const agar_written *n) { return 12 * (n->octave + 1) + BASE[n->name.letter] + n->name.shift; }
static agar_written written(agar_name n, int pitch, int part) { return (agar_written){n, (int8_t)((pitch - n.shift - BASE[n.letter]) / 12 - 1), (uint8_t)part}; }

static agar_name up_from(agar_name n, int half, int letters) {  // both can go down
    int letter = n.letter + letters, pc = agar_pitch_class(n) + half, to = mod(letter, 7);
    return (agar_name){(int8_t)to, (int8_t)(mod(pc - BASE[to] + 6, 12) - 6)};
}
static bool plain(agar_name n) {  // no double sharps, no E#, B#, Cb, Fb
    return abs(n.shift) < 2 && !(n.shift == 1 && (n.letter == 2 || n.letter == 6)) && !(n.shift == -1 && (n.letter == 0 || n.letter == 3));
}

typedef struct { int n, up[16], letter[16]; } steps;
static steps read_steps(int set, int i) {
    steps s = {0};
    int count;
    const agar_choice *all = agar_answers(set, false, &count);
    const char *letters = set == SET_SCALES ? SCALE_LETTERS[i] : set == SET_CHORDS ? CHORD_LETTERS[i] : "";
    s.n = agar_read_steps(all[i].notes, s.up);
    if (agar_read_steps(letters, s.letter)) return s;
    for (int k = 0; k < s.n; k++) s.letter[k] = set == SET_CHORDS ? 2 * k : k;
    return s;
}

static agar_name any_name(agar_core *c) {  // the 17 usual ones
    for (;;) { agar_name n = {(int8_t)agar_dice(c, 7), (int8_t)((int)agar_dice(c, 3) - 1)}; if (plain(n)) return n; }
}
static agar_name root_for(agar_core *c, const steps *s) {  // one that all of it can be written from without odd names, if there is one
    agar_name best = {0, 0};
    int least = 1000;
    for (int tries = 0; tries < 60; tries++) {
        agar_name root = any_name(c);
        int cost = 0;
        for (int k = 0; k < s->n; k++) { agar_name n = up_from(root, s->up[k], s->letter[k]); cost += abs(n.shift) > 1 ? 100 : !plain(n) ? 6 : 0; }
        if (cost < least) { least = cost; best = root; }
        if (cost < 1 + tries / 8) break;
    }
    return best;
}
static agar_home_key any_key(agar_core *c, int most, int minor) {  // at most so many sharps or flats. minor below 0: either
    for (;;) {
        bool dark = minor < 0 ? agar_dice(c, 2) != 0 : minor != 0;
        agar_home_key k = {agar_best_name((int)agar_dice(c, 12), dark), dark};
        if (abs(agar_accidentals(k)) <= most) return k;
    }
}

// ---------------------------------------------------------------- asking

static const uint8_t LOWEST[4] = {59, 41, 52, 48};  // where a question starts, for each clef

static void choose_clef(agar_core *c, int how) {
    c->song.learn.clef = (uint8_t)(how & SEE_LOW ? CLEF_F : how & SEE_RARE ? CLEF_ALTO + agar_dice(c, 2) : how & SEE_BOTH ? agar_dice(c, 2) : CLEF_G);
}
static int above(int lowest, int pc) { return lowest + mod(pc - lowest, 12); }
static void put(agar_learn *l, agar_name n, int pitch, int part) { if (l->written < AGAR_WRITTEN) l->note[l->written++] = written(n, pitch, part); }
static void want(agar_learn *l, int answer, int group) {
    if (l->count == AGAR_PARTS) return;
    l->answer[l->count] = (uint8_t)answer;
    l->group[l->count++] = (uint8_t)group;
}
static int pick(agar_core *c, int set, int n, unsigned allowed, int part) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int i = agar_choose(c, item_of(l, set, 0), n, allowed);
    l->pick[part] = (uint8_t)i;
    l->picks = (uint8_t)(part + 1);
    p->ear_thing[part] = item_of(l, set, i);
    p->things = part + 1;
    return i;
}
static unsigned allowed(int set, bool minor, int as) {  // the levels by ear bring the same answers in the same order
    int n;
    unsigned out = 0;
    const agar_choice *all = agar_answers(set, minor, &n);
    for (int i = 0; i < n; i++) if (all[i].level <= as) out |= 1u << i;
    if (set == SET_CHORDS && as == 7) out &= 0x3F0F;  // with any note lowest, the others are the same notes as another chord
    return out;
}

static void ask_notes(agar_core *c, const agar_level *q) {
    agar_learn *l = &c->song.learn;
    int lowest = LOWEST[l->clef] - (q->how & SEE_FAR ? 5 : 0), highest = LOWEST[l->clef] + (q->how & SEE_FAR ? 26 : 20), before = 0;
    agar_home_key k = {{0, 0}, false};
    unsigned pcs = 0;
    if (q->how & SEE_SIGN) { k = any_key(c, 5, -1); l->signature = (int8_t)agar_accidentals(k); l->from = k.root; l->minor = k.minor; }
    for (int i = 0; i < 7; i++) pcs |= 1u << agar_pitch_class(agar_degree_name(k, i));
    if (q->as == 2) pcs = 0xFFF;
    for (int i = 0; i < q->parts; i++) {
        int pc, pitch;
        agar_name n = {0, 0};
        for (int tries = 0;; tries++) {
            pc = pick(c, SET_NOTES, 12, pcs, i);
            pitch = above(lowest, pc);
            while (pitch + 12 <= highest && agar_dice(c, 2)) pitch += 12;
            if (!i || tries > 40 || (pitch != before && abs(pitch - before) < (q->as == 3 && q->parts > 3 ? 6 : 15))) break;
        }
        for (int d = 0; d < 7; d++) if (q->how & SEE_SIGN && agar_pitch_class(agar_degree_name(k, d)) == pc) n = agar_degree_name(k, d);
        if (!(q->how & SEE_SIGN)) do n = any_name(c); while (agar_pitch_class(n) != pc);
        put(l, n, pitch, i);
        want(l, pc, q->how & SEE_PAIR ? 0 : i);
        before = pitch;
    }
}

static void ask_intervals(agar_core *c, const agar_level *q) {
    agar_learn *l = &c->song.learn;
    unsigned all = allowed(SET_INTERVALS, false, q->as);
    agar_home_key k = any_key(c, 5, -1);
    bool in_key = q->how & SEE_SIGN;
    int far = q->how & SEE_WIDE ? 12 : 0, low = LOWEST[l->clef] - 3, high = LOWEST[l->clef] + 24;
    if (in_key) l->signature = (int8_t)agar_accidentals(k);
    for (int tries = 0; tries < 400; tries++) {  // a way that can be written without odd names, and stays near the staff
        agar_name n = in_key ? agar_degree_name(k, (int)agar_dice(c, 7)) : any_name(c);
        int pitch = above(far ? 55 : LOWEST[l->clef] + (q->how & SEE_DOWN ? 4 : 0), agar_pitch_class(n));
        bool fine = true;
        l->written = l->down = l->count = 0;
        put(l, n, pitch, l->mode == LEARN_BUILD ? GIVEN : 0);
        for (int i = 0; i < q->parts && fine; i++) {
            int up = pick(c, SET_INTERVALS, 12, all, i) + 1;
            bool down = q->how & SEE_DOWN && agar_dice(c, 2);
            int letters = up == 6 && agar_dice(c, 2) ? 4 : INTERVAL_LETTERS[up - 1];
            agar_name to = up_from(n, down ? -up : up, down ? -letters : letters);
            pitch += down ? -up : up + far;
            fine = plain(to) && pitch >= low && pitch <= (far ? 80 : high);
            if (in_key) { bool there = false; for (int d = 0; d < 7; d++) there |= agar_degree_name(k, d).letter == to.letter && agar_degree_name(k, d).shift == to.shift; fine &= there; }
            if (i && up - 1 == l->pick[i - 1] && down != (l->down >> (i - 1) & 1)) fine = false;  // back to where it came from
            if (down) l->down |= (uint16_t)(1u << i);
            put(l, to, pitch, l->mode == LEARN_BUILD ? i : i + 1);
            want(l, l->mode == LEARN_BUILD ? mod(pitch, 12) : up - 1, i);
            n = to;
        }
        if (fine) break;
    }
    l->from = l->note[0].name;
}

static void ask_scale(agar_core *c, const agar_level *q, int set) {
    static const uint8_t DEGREE[7] = {3, 0, 4, 1, 5, 2, 6};  // Lydian is the major scale from its 4th note
    agar_learn *l = &c->song.learn;
    bool build = l->mode == LEARN_BUILD;
    unsigned all = allowed(set, false, q->as);
    if (build && set == SET_SCALES) all &= ~(1u << 14);  // chromatic: every key
    int i = pick(c, set, set == SET_SCALES ? 16 : 14, all, 0), order[AGAR_PARTS], n = 0;
    steps s = read_steps(set, i);
    agar_name root = root_for(c, &s);
    if (q->how & SEE_SIGN) {
        agar_home_key k = any_key(c, 5, 0);
        l->signature = (int8_t)agar_accidentals(k);
        root = agar_degree_name(k, DEGREE[i % 7]);
    }
    int pitch = above(LOWEST[l->clef], agar_pitch_class(root));
    if (q->how & SEE_THIRDS) for (int k = 0; k + 2 < s.n && n < AGAR_PARTS - 1; k++) { order[n++] = k; order[n++] = k + 2; }
    else for (int k = 0; k < s.n; k++) order[n++] = q->how & SEE_DOWN ? s.n - 1 - k : k;
    for (int k = 0; k < n; k++) {
        agar_name name = up_from(root, s.up[order[k]], s.letter[order[k]]);
        put(l, name, pitch + s.up[order[k]], build ? k : 0);
        if (build) want(l, agar_pitch_class(name), k);
    }
    if (!build) want(l, i, 0);
    l->from = root;
}

static void ask_key(agar_core *c, const agar_level *q) {
    agar_learn *l = &c->song.learn;
    bool build = l->mode == LEARN_BUILD, minor = q->how & SEE_MINOR || (q->how & SEE_ORDER && agar_dice(c, 2));
    unsigned some = 0;
    for (int pc = 0; pc < 12; pc++) { int signs = abs(agar_accidentals((agar_home_key){agar_best_name(pc, minor), minor})); if (signs <= (q->as == 1 ? 3 : 7) && (signs || !build)) some |= 1u << pc; }
    int pc = pick(c, minor ? SET_MINOR : SET_MAJOR, 12, some, 0);
    agar_home_key k = {agar_best_name(pc, minor), minor};
    l->from = k.root;
    l->minor = minor;
    if (build) {  // in the order they are written: from F# or from Bb in 5ths
        int signs = agar_accidentals(k), low = LOWEST[l->clef] + (signs > 0 ? 6 : 1);
        for (int i = 0; i < abs(signs); i++) {
            agar_name n = {(int8_t)mod(signs > 0 ? 3 + 4 * i : 6 + 3 * i, 7), signs > 0 ? 1 : -1};
            put(l, n, above(low, agar_pitch_class(n)), i);
            want(l, agar_pitch_class(n), q->how & SEE_ORDER ? i : 0);
        }
        return;
    }
    l->signature = (int8_t)agar_accidentals(k);
    int low = 55;  // the lit keys start anywhere, so that the lowest one doesn't tell
    for (int i = 0; i < 12; i++) for (int d = 0; d < 7; d++) if (agar_pitch_class(agar_degree_name(k, d)) == mod(low + i, 12)) put(l, agar_degree_name(k, d), low + i, 0);
    want(l, pc, 0);
    if (q->how & SEE_PAIR) { int other = agar_pitch_class(agar_relative(k).root); want(l, other, 1); c->practice.ear_thing[c->practice.things++] = item_of(l, SET_MINOR, other); }
}

static void turn(int n, int up[16], agar_name name[16], int times) {  // the lowest note goes on top
    for (; times > 0; times--) {
        int low = up[0] + 12;
        agar_name first = name[0];
        for (int k = 0; k + 1 < n; k++) { up[k] = up[k + 1]; name[k] = name[k + 1]; }
        up[n - 1] = low;
        name[n - 1] = first;
    }
}

static void put_chord(agar_core *c, const agar_level *q, int n, int up[16], agar_name name[16], int root, int part) {
    agar_learn *l = &c->song.learn;
    int times = q->how & SEE_TURN ? (int)agar_dice(c, (uint32_t)n) : 0;
    turn(n, up, name, times);
    if (!part) l->what = (uint8_t)times;
    int shift = above(LOWEST[l->clef] - 2, mod(root + up[0], 12)) - (root + up[0]);
    for (int k = 0; k < n; k++) {
        put(l, name[k], root + up[k] + shift, part);
        if (l->mode == LEARN_BUILD) want(l, agar_pitch_class(name[k]), q->how & SEE_ORDER ? k : part);
    }
}

static void ask_chords(agar_core *c, const agar_level *q) {
    agar_learn *l = &c->song.learn;
    int parts = l->mode == LEARN_BUILD ? q->parts : 1;
    for (int part = 0; part < parts; part++) {
        int i = pick(c, SET_CHORDS, 16, allowed(SET_CHORDS, false, q->as) & ~(part ? 1u << l->pick[part - 1] : 0), part);
        steps s = read_steps(SET_CHORDS, i);
        agar_name root = root_for(c, &s), name[16];
        for (int k = 0; k < s.n; k++) name[k] = up_from(root, s.up[k], s.letter[k]);
        put_chord(c, q, s.n, s.up, name, 60 + agar_pitch_class(root), part);
        if (!part) l->from = root;
        else if (part == 1) l->wanted = root;
        l->phrase[part] = (uint8_t)(root.letter * 3 + root.shift + 1);  // the roots, for the words
        if (l->mode == LEARN_BUILD) continue;
        if (q->how & SEE_ROOT) want(l, agar_pitch_class(root), 0);
        want(l, i, 1);
    }
}

static void ask_progression(agar_core *c, const agar_level *q) {
    agar_learn *l = &c->song.learn;
    agar_home_key k = any_key(c, 4, -1);
    int n;
    const agar_choice *all = agar_answers(SET_NUMERALS, k.minor, &n);
    l->from = k.root;
    l->minor = k.minor;
    l->signature = (int8_t)agar_accidentals(k);
    for (int part = 0; part < q->parts; part++) {
        unsigned some = allowed(SET_NUMERALS, k.minor, q->as) & ~(part ? 1u << l->pick[part - 1] : 0);
        if (q->as == 2 || q->as == 7) some |= 1;  // home, which a progression by ear always starts with
        if (part) some &= ~(1u << l->pick[part - 1]);
        int i = pick(c, SET_NUMERALS, n, some, part), up[16] = {0};
        agar_chord h;
        agar_name name[16];
        if (agar_read_chords(k, q->how & SEE_RICH ? all[i].notes : all[i].name, &h, 1) != 1) continue;
        for (int x = 0; x < h.count; x++) { up[x] = h.from_root[x]; name[x] = h.note[x]; }
        put_chord(c, q, h.count, up, name, 60 + agar_pitch_class(h.root), part);
        if (l->mode == LEARN_NAME) want(l, i, part);
    }
}

static uint16_t some_rhythm(agar_core *c, int as, int steps) {  // it always starts with a hit
    static const uint8_t BEAT[8] = {1, 5, 13, 7, 15, 9, 3, 1};  // of four 16ths, the first one is the lowest bit
    for (;;) {
        unsigned row = 1;
        if (as == 2) { row = 0; for (int b = 0; b < 4; b++) row |= (unsigned)BEAT[agar_dice(c, 8)] << 4 * b; }
        else for (int i = 1; i < steps; i++) if (agar_dice(c, 100) < (as == 1 ? 55u : as == 5 ? 50u : 38u)) row |= 1u << i;
        int hits = __builtin_popcount(row);
        if (hits > 2 && hits < steps && hits <= (steps == 12 ? 8 : 10)) return (uint16_t)row;  // more than that can't be counted at a glance
    }
}
static void ask_rhythm(agar_core *c, const agar_level *q) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int as = q->as, steps = as == 1 ? 8 : as == 5 ? 12 : as > 5 ? agar_dice(c, 2) ? 10 : 14 : 16;
    l->row_steps = (uint8_t)steps;
    memset(l->row, 0, sizeof l->row);
    p->ear_thing[0] = item_of(l, SET_RHYTHMS, as - 1);
    p->things = 1;
    if (l->mode == LEARN_BUILD) {
        l->row[0] = some_rhythm(c, as, steps);
        for (int i = 0; i < steps; i++) if (l->row[0] >> i & 1) want(l, i, 0);
        return;
    }
    while (!l->row[3]) for (int i = 0; i < 4 && (!i || l->row[i - 1]); i++) {  // some have no three neighbors: then it starts with another one
        l->row[i] = 0;
        for (int tries = 0; tries < 200 && !l->row[i]; tries++) {
            uint16_t row = i && (as == 4 || as == 7) ? agar_nudge(c, l->row[0], steps) : some_rhythm(c, as, steps);
            bool other = true;
            for (int k = 0; k < i; k++) other &= l->row[k] != row;
            if (other) l->row[i] = row;
        }
    }
    int at = (int)agar_dice(c, 4);  // the one they come from isn't always on top
    uint16_t first = l->row[0]; l->row[0] = l->row[at]; l->row[at] = first;
    want(l, (int)agar_dice(c, 4), 0);
}

agar_name agar_usual_name(int pc, bool flat) {
    if (0xAB5 >> pc & 1) flat = false;
    for (int letter = 0; letter < 7; letter++) for (int shift = 0; shift < 2; shift++) { agar_name n = {(int8_t)letter, (int8_t)(flat ? -shift : shift)}; if (agar_pitch_class(n) == pc && plain(n)) return n; }
    return (agar_name){0, 0};
}

static void ask_circle(agar_core *c, const agar_level *q) {  // the first one is given
    agar_learn *l = &c->song.learn;
    bool down = q->how & SEE_DOWN || (q->how & SEE_BOTH && agar_dice(c, 2));
    int pc = q->as == 1 && c->practice.asked < 2 ? 0 : (int)agar_dice(c, 12), low = LOWEST[CLEF_G];
    if (q->as == 4) pc = 0;
    pick(c, SET_MAJOR, 12, 1u << pc, 0);
    l->down = down;
    l->clef = CLEF_G;
    l->what = (uint8_t)q->as;
    l->from = agar_best_name(pc, false);
    if (q->as == 4) {
        for (int i = 0; i < q->parts; i++) { agar_name n = {(int8_t)mod(down ? 6 + 3 * i : 3 + 4 * i, 7), down ? -1 : 1}; put(l, n, above(low, agar_pitch_class(n)), i); want(l, agar_pitch_class(n), i); }
        return;
    }
    if (q->as != 5) put(l, l->from, above(low, pc), GIVEN);
    for (int i = 0; i < q->parts; i++) {
        int at = mod(pc + (down ? 5 : 7) * (i + (q->as != 5)), 12);
        agar_name n = q->as == 5 ? agar_relative((agar_home_key){agar_best_name(at, false), false}).root : agar_best_name(at, false);
        put(l, n, above(low, agar_pitch_class(n)), i);
        want(l, agar_pitch_class(n), i);
    }
}

// One question about solos, by kinds: see SOLO. what is which of them, pick[0] the mode or chord.
static const struct { uint8_t mode, like; int8_t note; } MAKES[6] = {{0, 1, 3}, {2, 1, 6}, {3, 4, 5}, {5, 4, 1}, {6, 5, 4}, {12, 5, 5}};  // the mode, the one it is compared with, and its own note, counted from 0
static const uint8_t AVOID[3][3] = {{0, 9, 5}, {7, 8, 5}, {9, 10, 8}};  // I, V and vi: how far above the key, which chord, and the note a half step above one of its own
static void one_note(agar_learn *l, agar_name n, int part) { put(l, n, above(LOWEST[CLEF_G], agar_pitch_class(n)), l->count); want(l, agar_pitch_class(n), part); }

static void ask_solo(agar_core *c, const agar_level *q) {
    static const uint8_t SEVENTHS[4] = {8, 9, 10, 11};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    l->what = (uint8_t)q->as;
    l->clef = CLEF_G;
    p->things = 1;
    p->ear_thing[0] = item_of(l, SET_MODES, 0);
    if (q->as == 1) {
        int i = (int)agar_dice(c, 5 + (l->level < l->reached));
        steps s = read_steps(SET_MODES, MAKES[i].mode);
        l->pick[0] = (uint8_t)i;
        l->from = root_for(c, &s);
        p->ear_thing[0] = item_of(l, SET_MODES, MAKES[i].mode);
        one_note(l, up_from(l->from, s.up[MAKES[i].note], s.letter[MAKES[i].note]), 0);
    } else if (q->as == 2) {
        steps s = {.n = 3, .up = {0, 3, 6}, .letter = {0, 2, 4}};
        l->pick[0] = (uint8_t)agar_dice(c, 2);  // of minor or of major
        l->from = root_for(c, &s);
        p->ear_thing[0] = item_of(l, SET_SCALES, l->pick[0] ? 2 : 6);
        one_note(l, l->pick[0] ? up_from(l->from, 3, 2) : up_from(l->from, 6, 4), 0);
    } else if (q->as == 3) {
        static const uint8_t DEGREE[7] = {3, 0, 4, 1, 5, 2, 6};
        int i = pick(c, SET_MODES, 14, 0x7D, 0);
        agar_home_key k = any_key(c, 6, 0);
        l->from = agar_degree_name(k, DEGREE[i]);
        one_note(l, k.root, 0);
    } else if (q->as == 4 || q->as == 6) {
        int i = SEVENTHS[agar_dice(c, 4)], which = q->as == 4 ? 1 : (int)agar_dice(c, 3);
        steps s = read_steps(SET_CHORDS, i);
        l->pick[0] = (uint8_t)i;
        l->pick[1] = (uint8_t)which;
        l->from = root_for(c, &s);
        p->ear_thing[0] = item_of(l, SET_CHORDS, i);
        agar_name n = up_from(l->from, s.up[which], s.letter[which]);
        if (q->as == 4) { one_note(l, n, 0); one_note(l, up_from(l->from, s.up[3], s.letter[3]), 0); return; }
        agar_name under = up_from(n, -1, -1);
        one_note(l, plain(under) ? under : agar_usual_name(agar_pitch_class(under), n.shift < 0), 0);
    } else if (q->as == 5) {
        const uint8_t *a = AVOID[l->pick[0] = (uint8_t)agar_dice(c, 3)];
        agar_home_key k = any_key(c, 5, 0);
        agar_name root = agar_above(k.root, a[0], a[0] == 0 ? 0 : a[0] == 7 ? 4 : 5);
        l->from = root;
        l->wanted = k.root;
        p->ear_thing[0] = item_of(l, SET_CHORDS, a[1]);
        one_note(l, up_from(root, a[2], a[2] == 5 ? 3 : 5), 0);
    } else {
        agar_home_key k = any_key(c, 4, -1);
        agar_chord h[3];
        l->from = k.root;
        l->minor = k.minor;
        agar_read_chords(k, k.minor ? "ii\u00F8" "7 V7 i7" : "ii7 V7 Imaj7", h, 3);
        p->ear_thing[0] = item_of(l, SET_NUMERALS, 1);
        for (int i = 0; i < 3; i++) { one_note(l, h[i].note[1], i); if (q->as == 8) one_note(l, h[i].note[3], i); }
    }
}

// A place in the bar. what is the kind, pick[0] and pick[1] say which.
static void ask_place(agar_core *c, const agar_level *q) {
    static const uint8_t EVERY[5] = {3, 5, 6, 7, 3};
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    int steps = q->as == 1 ? 8 : q->as == 4 ? 12 : 16, was = l->row[0];
    unsigned row = 0;
    for (int tries = 0; tries < 20; tries++) {
        int a = (int)agar_dice(c, 5), b = 1 + (int)agar_dice(c, 4);
        row = 0;
        if (q->as == 1 || q->as == 2 || q->as == 4) { a = 1 + (int)agar_dice(c, (uint32_t)steps - 1); row = 1u << a; }
        else if (q->as == 3) { a %= 2; row = 1u << mod((b - 1) * 4 + (a ? 1 : -1), 16); }
        else if (q->as == 5) row = a < 3 ? 0x2222u << a : a == 3 ? 0x1010 : 0x0101;
        else { b = 1 + (int)agar_dice(c, a == 4 ? 3 : 2); for (int i = b - 1; i < 16; i += EVERY[a]) row |= 1u << i; }
        l->pick[0] = (uint8_t)a;
        l->pick[1] = (uint8_t)b;
        if ((int)row != was) break;
    }
    l->what = (uint8_t)q->as;
    l->row_steps = (uint8_t)steps;
    memset(l->row, 0, sizeof l->row);
    l->row[0] = (uint16_t)row;
    p->ear_thing[0] = item_of(l, SET_RHYTHMS, q->as - 1);
    p->things = 1;
    for (int i = 0; i < steps; i++) if (row >> i & 1) want(l, i, 0);
}

void agar_start_clock(agar_core *c, int how) {
    agar_learn *l = &c->song.learn;
    int tenths = how >> 20;
    l->from_ms = atomic_load(&c->now_ms) | 1;
    l->limit = (uint16_t)(c->practice.asked ? tenths * 100 : 0);
    if (l->limit) agar_later(c, tenths / 10., THEN_LATE);
}
void agar_view_clock(const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {  // a light for every 16th of the time that is left
    const agar_learn *l = &s->learn;
    int gone = (int)(now - l->from_ms);
    double left = l->limit ? 16 - 16. * (gone < 0 ? 0 : gone) / l->limit : 16;
    bool over = l->turn == TURN_RIGHT || l->told || l->shown;
    for (int x = 0; x < 16; x++) agar_put_cell(&out[64 + x], over || x >= left ? AGAR_COLOR(0, 1) : AGAR_COLOR(l->limit && left < 5 ? 1 : 6, 5), "", "");
}
void agar_see_late(agar_core *c) {
    agar_learn *l = &c->song.learn;
    c->practice.tries = 1;
    agar_wrong(c, agar_in_play(l) ? 0 : l->group[0]);
    l->told = true;
    if (agar_in_play(l)) agar_play_show(c); else agar_see_show(c);
    agar_later(c, 2.2, THEN_HEAR);
}

static bool together(int kind) { return kind == ABOUT_CHORDS || kind == ABOUT_PROGRESSIONS; }

static void make_sound(agar_core *c) {  // as it is written
    agar_learn *l = &c->song.learn;
    agar_tune *t = &c->practice.heard;
    double at = 0, each = l->kind == ABOUT_SCALES || l->kind == ABOUT_SOLOS || l->kind == ABOUT_KEYS ? .22 : l->written > 9 ? .3 : .5;
    memset(t, 0, sizeof *t);
    for (int i = 0; i < l->written; i++) {
        bool next = i + 1 == l->written || !together(l->kind) || l->note[i + 1].part != l->note[i].part;
        agar_tune_note(t, at, agar_pitch(&l->note[i]), together(l->kind) ? 1 : each * .95, together(l->kind) ? -10 : 0);
        if (next) at += together(l->kind) ? 1.05 : each;
    }
    if (at > t->length) t->length = at;
}

void agar_see_look(agar_core *c) {
    const agar_learn *l = &c->song.learn;
    const agar_level *q = level_of(l);
    if (q->how & SEE_QUICK && !l->shown && l->turn != TURN_RIGHT) agar_later(c, 1.2 + .8 * q->parts, THEN_GONE);
}

void agar_see_ask(agar_core *c) {
    agar_learn *l = &c->song.learn;
    const agar_level *q = level_of(l);
    l->written = l->count = l->picks = 0;
    l->signature = 0;
    l->down = l->have = 0;
    l->gone = l->told = false;
    l->turn = TURN_YOURS;
    l->minor = 0;
    c->practice.things = 0;
    choose_clef(c, q->how);
    switch (l->kind) {
        case ABOUT_NOTES: ask_notes(c, q); break;
        case ABOUT_INTERVALS: ask_intervals(c, q); break;
        case ABOUT_SCALES: ask_scale(c, q, SET_SCALES); break;
        case ABOUT_KEYS: if (l->mode == LEARN_GAME) ask_circle(c, q); else ask_key(c, q); break;
        case ABOUT_CHORDS: ask_chords(c, q); break;
        case ABOUT_PROGRESSIONS: ask_progression(c, q); break;
        case ABOUT_SOLOS: if (l->mode == LEARN_SEEK) ask_solo(c, q); else ask_scale(c, q, SET_MODES); break;
        default: if (l->mode == LEARN_SEEK) ask_place(c, q); else ask_rhythm(c, q); break;
    }
    if (l->kind != ABOUT_RHYTHM) make_sound(c);
    if (q->how & SEE_EAR) agar_ear_play(c);
    agar_see_look(c);
    if (l->mode == LEARN_GAME) l->staff = q->how & SEE_STAFF;
    if (l->mode == LEARN_SEEK && l->kind == ABOUT_RHYTHM) l->staff = false;
    agar_start_clock(c, q->how);
}

// ---------------------------------------------------------------- answering

static int set_now(const agar_learn *l) {  // what the answers are now
    const agar_level *q = level_of(l);
    int part = l->done < l->count ? l->done : l->count - 1;
    switch (l->kind) {
        case ABOUT_NOTES: return SET_NOTES;
        case ABOUT_INTERVALS: return SET_INTERVALS;
        case ABOUT_SCALES: return SET_SCALES;
        case ABOUT_KEYS: return q->how & SEE_MINOR || (q->how & SEE_PAIR && part) ? SET_MINOR : SET_MAJOR;
        case ABOUT_CHORDS: return q->how & SEE_ROOT && !part ? SET_NOTES : SET_CHORDS;
        case ABOUT_PROGRESSIONS: return SET_NUMERALS;
        case ABOUT_SOLOS: return SET_MODES;
        default: return SET_RHYTHMS;
    }
}

static void finish(agar_core *c) {  // and then it sounds, so that the ear learns with the eye
    agar_learn *l = &c->song.learn;
    bool sounds = l->mode != LEARN_GAME && (l->mode == LEARN_NAME || together(l->kind) || l->kind == ABOUT_RHYTHM);
    double length = l->kind == ABOUT_RHYTHM ? 16 / agar_second(c) : c->practice.heard.length;
    agar_practice_stop(c);
    if (sounds) agar_ear_play(c);
    l->gone = false;
    agar_solved(c, sounds ? clamp((int)(length * 10) + 5, 13, 60) / 10. : l->mode == LEARN_GAME ? l->kind == ABOUT_NOTES ? .4 : 1.6 : 1.3);
}

void agar_see_choose(agar_core *c, int choice) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR) return;
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    if (choice == l->answer[l->done]) {
        agar_part_done(c);
        if (l->done == l->count) finish(c);
        return;
    }
    l->picked = (uint8_t)choice;
    l->picked_ms = atomic_load(&c->now_ms) | 1;
    agar_wrong(c, l->done);
    if (l->shown) l->gone = false;
}

static int first_missing(const agar_learn *l) {
    for (int i = 0; i < l->count; i++) if (!(l->have >> i & 1)) return i;
    return 0;
}
static void show_key(agar_core *c, int from) {  // one of the keys that are missing
    agar_learn *l = &c->song.learn;
    int least = 1000, want_ = l->answer[first_missing(l)];
    l->blink = NO_KEY;
    if (!l->shown || l->done == l->count) return;
    if (from == NO_KEY || from > 79) from = 40;
    if (l->kind == ABOUT_RHYTHM) { l->blink = (uint8_t)(from / 16 * 16 + want_ * (16 / l->row_steps)); return; }
    for (int k = 0; k < 80; k++) {
        int away = abs(k / 16 - from / 16) * 2 + abs(k % 16 - from % 16);
        if (!agar_ear_plays(l, k) || mod(agar_learn_note(&c->song, k), 12) != want_ || away >= least) continue;
        least = away;
        l->blink = (uint8_t)k;
    }
}

bool agar_see_key(agar_core *c, int key, int pitch) {  // Build: a key that belongs to it, or one that doesn't
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    bool rhythm = l->kind == ABOUT_RHYTHM;
    int each = rhythm ? 16 / (l->row_steps ? l->row_steps : 16) : 1, what = rhythm ? key % 16 / each : mod(pitch, 12), group = l->group[first_missing(l)], hit = -1;
    bool again = false;
    if (!rhythm && !agar_ear_plays(l, key)) return true;
    if (l->turn == TURN_RIGHT || p->then == THEN_HEAR || !l->count) return rhythm;
    if (rhythm && what >= l->row_steps) return true;
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    for (int i = l->count - 1; i >= 0; i--) {
        if (l->group[i] != group || l->answer[i] != what) continue;
        if (l->have >> i & 1) again = true; else hit = i;
    }
    if (hit < 0 && again) return rhythm;  // that one is there already
    if (hit < 0) {
        agar_shake(c, key);
        agar_wrong(c, l->group[first_missing(l)]);
        show_key(c, key);
        agar_practice_say(c);
        return rhythm;
    }
    bool told = l->told;
    l->have |= (uint16_t)(1u << hit);
    agar_part_done(c);
    l->shown = told;
    if (l->done == l->count) { if (!rhythm) agar_wave(c, key); finish(c); } else show_key(c, key);
    agar_practice_say(c);
    return rhythm;
}

void agar_see_show(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (p->then == THEN_GONE) p->then = THEN_NOTHING;
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    p->tries = 1;
    agar_wrong(c, agar_see_builds(l) ? l->group[first_missing(l)] : l->done);
    l->picked = NO_KEY;
    l->gone = false;
    l->told = agar_see_builds(l);
    if (l->told) show_key(c, NO_KEY);
}

// ---------------------------------------------------------------- the answers

static void piano(int pc, int *x, int *row) {  // white keys below, black ones between them above
    static const uint8_t AT[12] = {1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13};
    *x = AT[pc];
    *row = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10 ? 3 : 4;
}

int agar_see_fields(const agar_song *s, agar_field out[AGAR_FIELDS]) {
    const agar_learn *l = &s->learn;
    const agar_level *q = level_of(l);
    int set = set_now(l), n, count = 0;
    const agar_choice *all = agar_answers(set, l->minor & 1, &n);
    unsigned asked = set == SET_NUMERALS ? allowed(set, l->minor & 1, q->as) | (q->as == 2 || q->as == 7) : set == SET_NOTES || set == SET_MAJOR || set == SET_MINOR ? 0xFFF : allowed(set, false, q->as);
    if (set == SET_NOTES && q->as == 1 && l->kind == ABOUT_NOTES) asked = 0xAB5;
    if (set == SET_MAJOR || set == SET_MINOR) for (int pc = 0; pc < 12; pc++) if (q->as == 1 && abs(agar_accidentals((agar_home_key){agar_best_name(pc, set == SET_MINOR), set == SET_MINOR})) > 3) asked &= ~(1u << pc);
    bool names = set == SET_NOTES || set == SET_MAJOR || set == SET_MINOR;
    for (int i = 0; i < (names ? 12 : n); i++) {
        if (!(asked >> i & 1)) continue;
        agar_field *f = &out[count++];
        int x, row;
        memset(f, 0, sizeof *f);
        if (names) {
            static const uint8_t HUES[12] = {3, 3, 2, 2, 5, 9, 9, 11, 11, 14, 14, 12};
            char one[5], two[5] = "";
            piano(i, &x, &row);
            agar_spell(set == SET_NOTES ? agar_best_name(i, false) : agar_best_name(i, set == SET_MINOR), one);
            if (set == SET_NOTES && row == 3) snprintf(one, sizeof one, "%s", (const char *[]){"C#", "D#", "F#", "G#", "A#"}[(x - 2) / 2 - (x > 6)]), snprintf(two, sizeof two, "%s", (const char *[]){"Db", "Eb", "Gb", "Ab", "Bb"}[(x - 2) / 2 - (x > 6)]);
            *f = (agar_field){.key = (uint8_t)(row * 16 + x), .wide = 2, .high = 1, .color = AGAR_COLOR(HUES[i], row == 3 ? 3 : 5), .item = (uint8_t)i};
            snprintf(f->name, sizeof f->name, "%s%s%s%s", one, set == SET_MINOR ? "m" : "", two[0] ? " " : "", two);
            snprintf(f->label[0], sizeof f->label[0], "%s%s", one, set == SET_MINOR ? "m" : "");
            continue;
        }
        bool wide = set == SET_SCALES || set == SET_CHORDS;
        x = wide ? i % 8 * 2 : all[i].x;
        row = wide ? 3 + i / 8 : all[i].y ? 4 : 3;
        *f = (agar_field){.key = (uint8_t)(row * 16 + x), .wide = 2, .high = 1, .color = AGAR_COLOR(all[i].hue, 5), .item = (uint8_t)i};
        snprintf(f->name, sizeof f->name, "%s", all[i].name);
        snprintf(f->label[0], sizeof f->label[0], "%s", all[i].label);
        snprintf(f->about, sizeof f->about, "%s", all[i].about);
    }
    return count;
}

// ---------------------------------------------------------------- words

static void answer_name(const agar_learn *l, int part, char out[40]) {
    int set, n;
    agar_learn at = *l;
    char one[5];
    at.done = (uint8_t)part;
    set = set_now(&at);
    const agar_choice *all = agar_answers(set, l->minor & 1, &n);
    if (set == SET_NOTES) { agar_spell(l->kind == ABOUT_NOTES ? l->note[part].name : l->from, out); return; }
    if (set == SET_MAJOR || set == SET_MINOR) { agar_spell(agar_best_name(l->answer[part], set == SET_MINOR), one); snprintf(out, 40, "%s %s", one, set == SET_MINOR ? "minor" : "major"); return; }
    if (set == SET_RHYTHMS) { snprintf(out, 40, "row %d", l->answer[part] + 1); return; }
    snprintf(out, 40, "%s", all[l->answer[part] % n].name);
}

static void count_words(uint16_t row, int steps, char *out, size_t size) {  // "1 2& 4", as musicians count
    static const char *const SUB[4] = {"", "e", "&", "a"}, *const THREE[3] = {"", "la", "li"};
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < steps && at + 8 < size; i++) {
        if (!(row >> i & 1)) continue;
        if (steps == 12) at += (size_t)snprintf(out + at, size - at, "%s%d%s", at ? ", " : "", i / 3 + 1, THREE[i % 3]);
        else at += (size_t)snprintf(out + at, size - at, "%s%d%s", at ? ", " : "", (steps == 8 ? i / 2 : i / 4) + 1, SUB[steps == 8 ? i % 2 * 2 : i % 4]);
    }
}

static const char *first_low(const char *name, char out[40]) {  // for the middle of a sentence
    snprintf(out, 40, "%s", name);
    if (out[0] >= 'A' && out[0] <= 'Z') out[0] = (char)(out[0] | 0x20);
    return out;
}

#define ASK(...) snprintf(w->ask, sizeof w->ask, __VA_ARGS__)
#define TELL(...) snprintf(w->tell, sizeof w->tell, __VA_ARGS__)
static void game_words(const agar_learn *l, const agar_level *q, const char *root, agar_words *w) {  // Catch, and Round the circle
    const char *way = l->down ? "4ths" : "5ths";
    if (l->kind == ABOUT_NOTES) {
        size_t at = 0;
        if (l->staff) ASK("Catch the written note");
        else for (int i = 0; i < l->written; i++) { char one[5]; agar_spell(l->note[i].name, one); at += (size_t)snprintf(w->ask + at, sizeof w->ask - at, "%s%s", i ? q->how & SEE_PAIR ? " and " : " " : "", one); }
        TELL("%s", l->limit ? "Before the lights in row 5 are out" : "Take your time with the first one. Then row 5 shows how long you have");
        return;
    }
    if (l->what == 4) { ASK("The %s that each key adds", l->down ? "flat" : "sharp"); TELL("%s", l->down ? "F major has one. Bb major adds one more, and so on in 4ths" : "G major has one. D major adds one more, and so on in 5ths"); }
    else if (l->what == 5) { ASK("The relative minors, in %s from %s major", way, root); TELL("Play the home of the minor key beside each major one"); }
    else { ASK("In %s from %s", way, root); TELL("%d notes. Each is %s from the one before", l->count, l->down ? "a 4th up, one row straight up," : "a 5th up, 1 row up and 2 keys right,"); }
}
static void seek_words(const agar_learn *l, const char *root, agar_words *w) {
    static const char *const JOB[3] = {"root", "3rd", "5th"}, *const NTH[8] = {"", "", "", "3rd", "", "5th", "6th", "7th"};
    static const uint8_t EVERY[5] = {3, 5, 6, 7, 3};
    int n, a = l->pick[0], b = l->pick[1];
    char key[16], place[24];
    const agar_choice *modes = agar_answers(SET_MODES, false, &n);
    if (l->kind == ABOUT_RHYTHM) {
        count_words(l->row[0], l->row_steps, place, sizeof place);
        if (l->what == 3) ASK("One step %s beat %d", a ? "after" : "before", b);
        else if (l->what == 5) ASK("%s", (const char *[]){"Every e", "Every &", "Every a", "Beats 2 and 4", "Beats 1 and 3"}[a % 5]);
        else if (l->what == 6) ASK("Every %s step, from step %d", NTH[EVERY[a % 5]], b);
        else ASK("Find %s", place);
        TELL("%s", l->what == 4 ? "Three steps in every beat: 1, 1la, 1li" : l->what == 1 ? "Two steps in every beat: 1, 1&" : "Four steps in every beat: 1, 1e, 1&, 1a");
        return;
    }
    switch (l->what) {
        case 1: ASK("Which note makes %s %s?", root, modes[MAKES[a % 6].mode].name); TELL("The one that isn't in %s %s", root, MAKES[a % 6].like == 1 ? "major" : MAKES[a % 6].like == 4 ? "minor" : "Phrygian"); break;
        case 2: ASK("The blue note of %s %s", root, a ? "major" : "minor"); TELL("%s", a ? "Between the 2nd and the 3rd" : "Between the 4th and the 5th"); break;
        case 3: ASK("Which major key has %s %s?", root, modes[a % n].name); TELL("Play its home. %s has the same seven notes", modes[a % n].name); break;
        case 4: ASK("The 3rd and 7th of %s%s", root, CHORD_SIGN[a % 16]); TELL("They tell what kind of chord it is. In any order"); break;
        case 5: agar_key_name((agar_home_key){l->wanted, false}, key); ASK("The note to avoid over %s%s", root, CHORD_SIGN[AVOID[a % 3][1]]); TELL("In %s. It is a half step above a note of the chord", key); break;
        case 6: ASK("A half step under the %s of %s%s", JOB[b % 3], root, CHORD_SIGN[a % 16]); TELL("It leads right into the chord"); break;
        default: agar_key_name((agar_home_key){l->from, l->minor & 1}, key); ASK("The %s of ii V %s in %s", l->what == 7 ? "3rds" : "3rds and 7ths", l->minor & 1 ? "i" : "I", key); TELL("%s", l->what == 7 ? "One for each chord, in order" : "Two for each chord, one chord after the other"); break;
    }
}

static void build_words(const agar_song *s, agar_words *w) {
    static const char *const LOW[5] = {"root", "3rd", "5th", "7th", "9th"};
    const agar_learn *l = &s->learn;
    const agar_level *q = level_of(l);
    char root[5], low[40], key[16];
    int n;
    agar_spell(l->from, root);
    if (l->mode == LEARN_BUILD) switch (l->kind) {
        case ABOUT_NOTES: {
            if (l->staff) { ASK("Play what is written"); TELL("From left to right. Any octave will do"); break; }
            size_t at = 0;
            for (int i = 0; i < l->written; i++) { char one[5]; agar_spell(l->note[i].name, one); at += (size_t)snprintf(w->ask + at, sizeof w->ask - at, "%s%s", i ? " " : "Play ", one); }
            TELL("In this order. Any octave will do");
            break;
        }
        case ABOUT_INTERVALS: {
            const agar_choice *all = agar_answers(SET_INTERVALS, false, &n);
            if (l->picks == 1) { ASK("%s %s from %s", all[l->pick[0]].name, l->down & 1 ? "down" : "up", root); TELL("Play the note you get to. %s", all[l->pick[0]].about); break; }
            size_t at = (size_t)ASK("From %s: ", root);
            for (int i = 0; i < l->picks; i++) at += (size_t)snprintf(w->ask + at, sizeof w->ask - at, "%s%s %s", i ? ", " : "", l->down >> i & 1 ? "down" : "up", all[l->pick[i]].label);
            TELL("Play every note you get to, one after the other");
            break;
        }
        case ABOUT_SCALES: case ABOUT_SOLOS: {
            const agar_choice *q2 = &agar_answers(l->kind == ABOUT_SCALES ? SET_SCALES : SET_MODES, false, &n)[l->pick[0]];
            ASK("%s %s", root, l->kind == ABOUT_SCALES ? first_low(q2->name, low) : q2->name);
            TELL("%s. %s", q->how & SEE_THIRDS ? "In 3rds: 1 3, 2 4, 3 5, up to the root" : q->how & SEE_DOWN ? "From the root down to the root" : "From the root up to the root", q2->about);
            break;
        }
        case ABOUT_KEYS:
            agar_key_name((agar_home_key){l->from, l->minor & 1}, key);
            ASK("The %s of %s", l->note[0].name.shift > 0 ? l->count > 1 ? "sharps" : "sharp" : l->count > 1 ? "flats" : "flat", key);
            TELL("%s", q->how & SEE_ORDER ? "In the order they are written" : "In any order and any octave");
            break;
        case ABOUT_CHORDS: {
            size_t at = 0;
            const agar_choice *all = agar_answers(SET_CHORDS, false, &n);
            for (int i = 0; i < l->picks; i++) { char one[5]; agar_spell((agar_name){(int8_t)(l->phrase[i] / 3), (int8_t)(l->phrase[i] % 3 - 1)}, one); at += (size_t)snprintf(w->ask + at, sizeof w->ask - at, "%s%s%s", i ? ", " : "", one, l->picks == 1 && !l->pick[i] ? " major" : CHORD_SIGN[l->pick[i]]); }
            if (q->how & SEE_ORDER) { snprintf(w->ask + at, sizeof w->ask - at, ", %s lowest", l->what && l->pick[0] >= 6 && l->pick[0] < 8 && l->what == 3 ? "6th" : LOW[l->what % 5]); TELL("From the lowest note up. %s", all[l->pick[0]].about); }
            else if (l->picks > 1) TELL("One chord after the other. The notes of each in any order");
            else TELL("%s: %s. In any order", all[l->pick[0]].name, first_low(all[l->pick[0]].about, low));
            break;
        }
        case ABOUT_PROGRESSIONS: {
            size_t at = 0;
            const agar_choice *all = agar_answers(SET_NUMERALS, l->minor & 1, &n);
            for (int i = 0; i < l->picks; i++) at += (size_t)snprintf(w->ask + at, sizeof w->ask - at, "%s ", q->how & SEE_RICH ? all[l->pick[i]].notes : all[l->pick[i]].name);
            agar_key_name((agar_home_key){l->from, l->minor & 1}, key);
            snprintf(w->ask + at, sizeof w->ask - at, "in %s", key);
            TELL(l->picks > 1 ? "One chord after the other. The notes of each in any order" : "Play its notes, in any order");
            break;
        }
        default: {
            char all[72];
            count_words(l->row[0], l->row_steps, all, sizeof all);
            if (q->how & SEE_EAR) { ASK("Which steps did you hear?"); TELL("Tap them, a column for each. The low note is the first one. Hear it plays it again"); }
            else if (l->staff) { ASK("Tap this rhythm"); TELL("A column for every step, in any order"); }
            else { ASK("Tap %.50s", all); TELL("A column for every step, in any order"); }
            break;
        }
    }
    if (l->mode == LEARN_GAME) game_words(l, q, root, w);
    if (l->mode == LEARN_SEEK) seek_words(l, root, w);
    if (l->turn == TURN_RIGHT && l->mode == LEARN_SEEK && l->kind == ABOUT_SOLOS) {
        size_t at = (size_t)TELL("Yes, ");
        for (int i = 0; i < l->written; i++) { char one[5]; agar_spell(l->note[i].name, one); at += (size_t)snprintf(w->tell + at, sizeof w->tell - at, "%s%s", i ? ", " : "", one); }
    } else if (l->turn == TURN_RIGHT) TELL("Yes. %s", l->kind == ABOUT_INTERVALS || l->kind == ABOUT_NOTES ? "All of them" : "That is all of it");
    else if (l->told && l->mode == LEARN_GAME) TELL("Too late. It blinks now, and then comes the next one");
    else if (l->told || l->shown) TELL("The next one blinks");
    else if (l->turn == TURN_WRONG) TELL("Not that one. Try again");
    else if (l->done && (l->mode != LEARN_GAME || l->kind == ABOUT_KEYS)) TELL("Right so far. %d more", l->count - l->done);
}

void agar_see_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    const agar_level *q = level_of(l);
    char one[40], key[16], list[128] = "";
    if (agar_see_builds(l)) { build_words(s, w); return; }
    int set = set_now(l), n;
    const agar_choice *all = agar_answers(set, l->minor & 1, &n);
    const char *where = l->staff ? "It is written below" : "It is lit";
    agar_key_name((agar_home_key){l->from, l->minor & 1}, key);
    switch (l->kind) {
        case ABOUT_NOTES: ASK(l->count > 1 ? "Which notes?" : "Which note is this?"); TELL("%s", l->count > 1 ? l->staff ? "Name them from left to right" : "Name the white one, then the next" : where); break;
        case ABOUT_INTERVALS: ASK(l->count > 1 ? "Which intervals?" : "Which interval is this?"); if (l->staff) TELL("%s", l->count > 1 ? "Name them from left to right" : where); else TELL("From the yellow key to the white one"); break;
        case ABOUT_SCALES: ASK("Which scale is this?"); if (l->staff) TELL("%s", where); else TELL("Its root is yellow"); break;
        case ABOUT_KEYS: ASK("Which %s key?", set == SET_MINOR ? "minor" : "major"); TELL("%s", l->staff ? "The signs next to the clef tell" : "These are its seven notes"); if (q->how & SEE_PAIR && l->done) TELL("Now the minor key with the same notes"); break;
        case ABOUT_CHORDS: ASK(set == SET_NOTES ? "Which note is its root?" : "Which chord is this?"); if (l->staff || q->how & (SEE_TURN | SEE_ROOT)) TELL("%s", q->how & SEE_TURN ? "Any of its notes can be the lowest" : where); else TELL("Its root is yellow"); break;
        case ABOUT_PROGRESSIONS: ASK("Which chord%s of %s?", l->count > 1 ? "s" : "", key); if (l->staff) TELL("%s", l->count > 1 ? "Name them from left to right" : where); else TELL("White is the chord, yellow is home"); break;
        case ABOUT_SOLOS: ASK("Which mode is this?"); if (l->staff) TELL("%s", q->how & SEE_FIRST ? "Only its first note is written. The key tells the others" : where); else TELL("Its root is yellow"); break;
        default: {
            char count[72];
            count_words(l->row[l->answer[0] % 4], l->row_steps, count, sizeof count);
            if (l->staff) ASK("Which row is this?"); else ASK("Which row is %.49s?", count);
            TELL("Four rows, and one of them is right");
            break;
        }
    }
    for (int i = 0; i < l->count; i++) { answer_name(l, i, one); snprintf(list + strlen(list), sizeof list - strlen(list), "%s%s", i ? ", " : "", one); }
    if (l->turn == TURN_RIGHT) {
        char root[5];
        agar_spell(l->from, root);
        if (l->kind == ABOUT_CHORDS) TELL("Yes, %s %s", root, first_low(agar_answers(SET_CHORDS, false, &n)[l->pick[0]].name, one));
        else if (l->kind == ABOUT_SCALES || l->kind == ABOUT_SOLOS) TELL("Yes, %s %s", root, l->kind == ABOUT_SCALES ? first_low(list, one) : list);
        else if (l->kind == ABOUT_INTERVALS && l->count == 1) TELL("Yes, %s%s", list, q->how & SEE_WIDE ? " and an octave" : "");
        else TELL("Yes, %s", list);
    } else if (l->shown) {
        answer_name(l, l->done, one);
        if (n && l->answer[l->done] < n) TELL("It is %s, the one that blinks. %s", one, all[l->answer[l->done]].about); else TELL("It is %s, the one that blinks", one);
    } else if (l->turn == TURN_WRONG) {
        if (n && l->picked < n) TELL("Not %s: %s. Look again", all[l->picked].name, first_low(all[l->picked].about, one)); else TELL("Not that one. Look again");
    } else if (l->gone) TELL("It is gone. What was it? Hear it shows it once more");
    else if (l->done && l->kind != ABOUT_KEYS && l->kind != ABOUT_CHORDS) TELL("Right so far. %d more", l->count - l->done);
}

// ---------------------------------------------------------------- lights

bool agar_see_shows(const agar_learn *l, int i) {
    const agar_level *q = level_of(l);
    int part = l->note[i].part;
    if (l->gone) return false;
    if (l->mode == LEARN_NAME) return !(q->how & SEE_FIRST) || !i || l->turn == TURN_RIGHT;
    if (part == GIVEN || (l->kind == ABOUT_NOTES && l->staff) || l->told || l->turn == TURN_RIGHT) return true;
    int at = i - (l->note[0].part == GIVEN);  // Build: the notes are in the order of the answers
    return at < l->count && l->have >> at & 1;
}

static bool now_asked(const agar_learn *l, int i) {  // Name: this note belongs to the part that is asked for now
    int part = l->done < l->count ? l->done : l->count - 1;
    if (l->kind == ABOUT_INTERVALS) return i == part || i == part + 1;
    return l->kind == ABOUT_NOTES || l->kind == ABOUT_PROGRESSIONS ? l->note[i].part == part : true;
}

static void view_question(const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {  // on rows 1 to 3, like one hand would play it
    const agar_learn *l = &s->learn;
    const agar_level *q = level_of(l);
    int base = agar_learn_note(s, 32), least = 1000, most = -1000, hand = -1;
    for (int k = 0; k < 48; k++) agar_put_cell(&out[k], l->staff ? 0 : AGAR_COLOR(0, 1), "", "");  // on the staff: the window shows it there
    if (l->staff || l->gone) return;
    for (int i = 0; i < l->written; i++) if (now_asked(l, i)) { int p = agar_pitch(&l->note[i]); least = p < least ? p : least; most = p > most ? p : most; }
    if (most < 0) return;
    int shift = above(base, mod(least, 12)) - least;
    if (l->kind == ABOUT_NOTES) while (most + shift + 12 <= base + 25 && most + shift + 12 <= most) shift += 12;
    bool open = l->turn == TURN_RIGHT || l->shown, rooted = l->kind == ABOUT_INTERVALS || l->kind == ABOUT_SCALES || l->kind == ABOUT_SOLOS || (l->kind == ABOUT_CHORDS && (open || !(q->how & (SEE_TURN | SEE_ROOT))));
    if (l->kind == ABOUT_PROGRESSIONS) for (int k = 0; k < 48; k++) if (mod(agar_learn_note(s, k), 12) == agar_pitch_class(l->from)) out[k].color = AGAR_COLOR(3, 3);  // home
    for (int i = 0; i < l->written; i++) {
        if (!now_asked(l, i)) continue;
        int p = agar_pitch(&l->note[i]) + shift - base, best = -1, away = 1000;
        for (int r = 0; r < 3; r++) {
            int x = p - 5 * r, far = hand < 0 ? abs(x - 5) + 3 * r : abs(x - hand - 1) * 3 + r;
            if (x < 0 || x > 15 || far >= away) continue;
            away = far;
            best = (2 - r) * 16 + x;
        }
        if (best < 0) continue;
        if (hand < 0) hand = best % 16;
        bool root = rooted && (l->kind == ABOUT_INTERVALS ? i == (l->done < l->count ? l->done : l->count - 1) : mod(agar_pitch(&l->note[i]) - agar_pitch_class(l->from), 12) == 0);
        char name[5] = "";
        if (open) agar_spell(l->note[i].name, name);
        agar_put_cell(&out[best], root ? AGAR_COLOR(3, 7) : WHITE, name, "");
    }
    (void)now;
}

void agar_see_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    if (l->mode == LEARN_NAME) {
        if (l->kind == ABOUT_RHYTHM) return;
        view_question(s, now, out);
        for (int k = 0; k < 48; k++) if (atomic_load(&c->down[k])) out[k].color = WHITE;
        return;
    }
    if (l->kind == ABOUT_RHYTHM) {
        int steps = l->row_steps ? l->row_steps : 16, each = 16 / steps, beat = steps % 4 && steps != 12 ? 2 : steps / 4, column = atomic_load(&c->practice.column[0]);
        for (int k = 0; k < 80; k++) {
            int x = k % 16 / each;
            bool here = x < steps && l->row[0] >> x & 1 && l->turn == TURN_RIGHT;
            for (int i = 0; i < l->count; i++) here |= l->answer[i] == x && l->have >> i & 1;
            agar_put_cell(&out[k], x >= steps ? 0 : here ? column == x ? WHITE : AGAR_COLOR(9, 6) : AGAR_COLOR(9, x % beat ? 1 : 2), "", "");
        }
        return;
    }
    // Every key can be played. What you have found is lit in all octaves, in the colors of its distance from the root.
    static const char *const SHORT[12] = {"R", "m2", "M2", "m3", "M3", "P4", "d5", "P5", "m6", "M6", "m7", "M7"};
    bool rooted = l->kind == ABOUT_SCALES || l->kind == ABOUT_SOLOS || (l->kind == ABOUT_CHORDS && l->picks == 1);
    if (l->mode == LEARN_GAME) agar_view_clock(s, now, out);
    for (int k = 0; k < (l->mode == LEARN_GAME ? 64 : 80); k++) {
        int pc = mod(agar_learn_note(s, k), 12), at = -1;
        agar_put_cell(&out[k], AGAR_COLOR(0, 1), "", "");
        for (int i = 0; i < l->written; i++) if (agar_pitch_class(l->note[i].name) == pc && (l->note[i].part == GIVEN || l->have >> (i - (l->note[0].part == GIVEN)) & 1)) at = i;
        if (at < 0) continue;
        if (together(l->kind) && l->picks > 1 && l->turn != TURN_RIGHT && l->note[at].part != l->group[first_missing(l)]) continue;  // only the chord you are building
        char name[5];
        const char *step = SHORT[mod(pc - agar_pitch_class(l->from), 12)];
        agar_spell(l->note[at].name, name);
        agar_put_cell(&out[k], rooted ? agar_interval_color(step) : l->note[at].part == GIVEN ? AGAR_COLOR(3, 6) : AGAR_COLOR(9, 5), name, rooted ? step : "");
    }
}
