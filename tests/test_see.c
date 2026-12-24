// The exercises by eye, Name and Build. Every question is solved here from what can be seen: the keys that are lit, the
// written notes, or the words. With tables written down once more, so a wrong name, place or spelling in core/see.c is found.
//   gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined core/*.c tests/test_see.c -lm -o /tmp/test_see && /tmp/test_see
#include "../core/practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static double now_;
static int played[8000], count;
static double when[8000];
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; if (!cable && b[0] == 0x90 && count < 8000) { when[count] = now_ + f / 48000.; played[count++] = b[1]; } }
#define S (&c->song)
#define L (&c->song.learn)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [%s %s, level %d%s | %s | %s]\n", __LINE__, #__VA_ARGS__, L->mode == LEARN_NAME ? "Name" : L->mode == LEARN_BUILD ? "Build" : "Praxis", agar_subject(L->kind), L->level, L->staff ? ", staff" : "", c->song.title, c->song.detail); exit(1); } } while (0)
enum { NEXT = 114, SHOW = 120, LEVELS = 80, STAFF = 92, HEAR = 94 };
static void block(int frames) { agar_render(c, (uint32_t)frames, 48000, 120, 0, false, emit, NULL); now_ += frames / 48000.; }
static void seconds(double t) { for (double end = now_ + t; now_ < end;) block(256); }
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); seconds(.03); key(k, 0); }
static void reset(void) { agar_free(c); agar_init(c); now_ = 0; count = 0; T(0).v[AP_ROOT] = (int16_t)(rand() % 12); T(0).v[AP_SCALE] = (int16_t)(1 + rand() % 2); for (int i = 1; i < 7; i++) T(i).v[AP_CHANNEL] = (int16_t)(i + 1); block(64); }
static const char *asks(void) { static agar_words w; agar_practice_words(S, &w); return w.ask; }  // the big words of the window
static const char *tells(void) { static agar_words w; agar_practice_words(S, &w); return w.tell; }
static agar_cell seen[128]; static agar_song copy;
static void look(void) { c->dirty = true; block(64); agar_look(c, &copy); agar_show(c, &copy, seen); }
static int mod(int a, int n) { return ((a % n) + n) % n; }
static int note_at(int k) { return 30 + 5 * (7 - k / 16) + k % 16; }
static int key_of(int pc) { for (;;) { int k = rand() % 80; if (note_at(k) % 12 == pc) return k; } }
static void start(int mode, int kind, int level, bool staff) {
    agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(mode, kind)); block(64); if (level > 1) tap(LEVELS + level - 1); if (L->staff != staff) tap(STAFF);
    CHECK(L->mode == mode && L->kind == kind && L->level == level && L->staff == staff);
}

// ---------------------------------------------------------------- what everything is made of, once more

typedef struct { const char *name, *steps; } made_of;
static const made_of SCALES[] = {{"Major", "0 2 4 5 7 9 11"}, {"Minor", "0 2 3 5 7 8 10"}, {"Major pentatonic", "0 2 4 7 9"}, {"Minor pentatonic", "0 3 5 7 10"}, {"Blues", "0 3 5 6 7 10"}, {"Major blues", "0 2 3 4 7 9"}, {"Harmonic minor", "0 2 3 5 7 8 11"}, {"Harmonic major", "0 2 4 5 7 8 11"},
        {"Melodic minor", "0 2 3 5 7 9 11"}, {"Hungarian minor", "0 2 3 6 7 8 11"}, {"Phrygian dominant", "0 1 4 5 7 8 10"}, {"Double harmonic", "0 1 4 5 7 8 11"}, {"Whole tone", "0 2 4 6 8 10"}, {"Diminished", "0 2 3 5 6 8 9 11"}, {"Chromatic", "0 1 2 3 4 5 6 7 8 9 10 11"}, {"Hirajoshi", "0 2 3 7 8"}, {0}},
    MODES[] = {{"Lydian", "0 2 4 6 7 9 11"}, {"Major", "0 2 4 5 7 9 11"}, {"Mixolydian", "0 2 4 5 7 9 10"}, {"Dorian", "0 2 3 5 7 9 10"}, {"Minor", "0 2 3 5 7 8 10"}, {"Phrygian", "0 1 3 5 7 8 10"}, {"Locrian", "0 1 3 5 6 8 10"},
        {"Lydian dominant", "0 2 4 6 7 9 10"}, {"Harmonic major", "0 2 4 5 7 8 11"}, {"Phrygian dominant", "0 1 4 5 7 8 10"}, {"Melodic minor", "0 2 3 5 7 9 11"}, {"Harmonic minor", "0 2 3 5 7 8 11"}, {"Phrygian raised 6th", "0 1 3 5 7 9 10"}, {"Altered", "0 1 3 4 6 8 10"}, {0}},
    CHORDS[] = {{"Major", "0 4 7"}, {"Minor", "0 3 7"}, {"Diminished", "0 3 6"}, {"Augmented", "0 4 8"}, {"Dominant 7th", "0 4 7 10"}, {"Major 7th", "0 4 7 11"}, {"Minor 7th", "0 3 7 10"}, {"Half diminished", "0 3 6 10"}, {"Diminished 7th", "0 3 6 9"}, {"Minor major 7th", "0 3 7 11"},
        {"Sus2", "0 2 7"}, {"Sus4", "0 5 7"}, {"Major 6th", "0 4 7 9"}, {"Minor 6th", "0 3 7 9"}, {"Dominant 9th", "0 4 7 10 2"}, {"Minor 9th", "0 3 7 10 2"}, {0}},
    SIGNS[] = {{"", "0 4 7"}, {"m", "0 3 7"}, {"dim", "0 3 6"}, {"aug", "0 4 8"}, {"7", "0 4 7 10"}, {"maj7", "0 4 7 11"}, {"m7", "0 3 7 10"}, {"m7b5", "0 3 6 10"}, {"dim7", "0 3 6 9"}, {"mMaj7", "0 3 7 11"}, {"sus2", "0 2 7"}, {"sus4", "0 5 7"}, {"6", "0 4 7 9"}, {"m6", "0 3 7 9"}, {"9", "0 4 7 10 2"}, {"m9", "0 3 7 10 2"}, {" major", "0 4 7"}, {0}};
static const char *const INTERVALS[13] = {"", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th", "Octave"}, *const SHORT[13] = {"", "m2", "M2", "m3", "M3", "P4", "TT", "P5", "m6", "M6", "m7", "M7", "P8"};
// Chords of a key by their numerals: how far above home, and what they are
static const struct { const char *name; int up; const char *sign; } NUMERALS[2][34] = {
    {{"I", 0, ""}, {"ii", 2, "m"}, {"iii", 4, "m"}, {"IV", 5, ""}, {"V", 7, ""}, {"vi", 9, "m"}, {"vii\u00B0", 11, "dim"}, {"Imaj7", 0, "maj7"}, {"ii7", 2, "m7"}, {"iii7", 4, "m7"}, {"IVmaj7", 5, "maj7"}, {"V7", 7, "7"}, {"vi7", 9, "m7"}, {"vii\u00F8" "7", 11, "m7b5"},
     {"I7", 0, "7"}, {"II7", 2, "7"}, {"III7", 4, "7"}, {"iv", 5, "m"}, {"v", 7, "m"}, {"bVI", 8, ""}, {"bVII", 10, ""}, {"iv7", 5, "m7"}, {"v7", 7, "m7"}, {"bVImaj7", 8, "maj7"}, {"bVII7", 10, "7"}, {0}},
    {{"i", 0, "m"}, {"ii\u00B0", 2, "dim"}, {"III", 3, ""}, {"iv", 5, "m"}, {"V", 7, ""}, {"VI", 8, ""}, {"VII", 10, ""}, {"i7", 0, "m7"}, {"ii\u00F8" "7", 2, "m7b5"}, {"IIImaj7", 3, "maj7"}, {"iv7", 5, "m7"}, {"V7", 7, "7"}, {"VImaj7", 8, "maj7"}, {"VII7", 10, "7"},
     {"I", 0, ""}, {"bII", 1, ""}, {"IV", 5, ""}, {"v", 7, "m"}, {"vii\u00B0", 11, "dim"}, {"I7", 0, "7"}, {"bIImaj7", 1, "maj7"}, {"IV7", 5, "7"}, {"v7", 7, "m7"}, {"vii\u00B0" "7", 11, "dim7"}, {0}}};
static int list(const char *steps, int out[16]) { int n = 0, used; for (; sscanf(steps, "%d%n", &out[n], &used) == 1; steps += used) n++; return n; }
static unsigned set_of(const char *steps) { int up[16], n = list(steps, up); unsigned s = 0; for (int i = 0; i < n; i++) s |= 1u << up[i]; return s; }
static const char *which(const made_of *all, unsigned s) { for (; all->name; all++) if (set_of(all->steps) == s) return all->name; return NULL; }
static const char *steps_of(const made_of *all, const char *name) { for (; all->name; all++) if (!strcasecmp(all->name, name)) return all->steps; printf("no \"%s\"\n", name); exit(1); }
static unsigned turned(unsigned pcs, int root) { unsigned s = 0; for (int i = 0; i < 12; i++) if (pcs >> i & 1) s |= 1u << mod(i - root, 12); return s; }
static int read_name(const char **p) {  // "Bb"
    static const int UP[7] = {9, 11, 0, 2, 4, 5, 7};
    if (**p < 'A' || **p > 'G') return -1;
    int pc = UP[*(*p)++ - 'A'];
    for (; **p == '#' || **p == 'b'; (*p)++) pc += **p == '#' ? 1 : -1;
    return mod(pc, 12);
}
static int written_pc(const agar_written *n) { static const int UP[7] = {0, 2, 4, 5, 7, 9, 11}; return mod(UP[n->name.letter] + n->name.shift, 12); }
static int written_pitch(const agar_written *n) { static const int UP[7] = {0, 2, 4, 5, 7, 9, 11}; return 12 * (n->octave + 1) + UP[n->name.letter] + n->name.shift; }

// ---------------------------------------------------------------- Name

static int field_of(const char *name) {  // a key of that answer
    agar_field all[AGAR_FIELDS];
    int n = agar_ear_fields(S, all);
    for (int i = 0; i < n; i++) if (!strcmp(all[i].name, name)) return all[i].key + rand() % all[i].wide;
    printf("no answer called \"%s\" for: %s, level %d\n", name, c->song.title, L->level);
    exit(1);
}
static int name_field(int pc, const char *tail) {  // a note, or a key
    static const char *const A[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, *const B[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    agar_field all[AGAR_FIELDS];
    int n = agar_ear_fields(S, all);
    char one[12], two[12], both[12];
    snprintf(one, sizeof one, "%s%s", A[pc], tail); snprintf(two, sizeof two, "%s%s", B[pc], tail); snprintf(both, sizeof both, "%s %s", A[pc], B[pc]);
    for (int i = 0; i < n; i++) if (!strcmp(all[i].name, one) || !strcmp(all[i].name, two) || !strcmp(all[i].name, both)) return all[i].key + rand() % all[i].wide;
    printf("no name for %d%s: %s, level %d\n", pc, tail, c->song.title, L->level);
    exit(1);
}
static unsigned count_bits(const char *p, int steps) {  // "1, 2&, 3 la"
    unsigned row = 0;
    int beat, used;
    while (sscanf(p, "%d%n", &beat, &used) == 1) {
        p += used;
        int sub = 0;
        if (steps == 12) { if (!strncmp(p, "la", 2)) sub = 1, p += 2; else if (!strncmp(p, "li", 2)) sub = 2, p += 2; row |= 1u << ((beat - 1) * 3 + sub); }
        else { if (*p == 'e') sub = 1, p++; else if (*p == '&') sub = 2, p++; else if (*p == 'a') sub = 3, p++; row |= steps == 8 ? 1u << ((beat - 1) * 2 + sub / 2) : 1u << ((beat - 1) * 4 + sub); }
        if (*p == ',') p += 2;
    }
    return row;
}
static unsigned lit_row(int r, int steps) { unsigned s = 0; for (int k = 0; k < steps; k++) if (seen[r * 16 + k * (16 / steps)].color % 8 > 1) s |= 1u << k; return s; }

static int solve_name(int part) {  // the key of the answer to this part
    int white[16], n = 0, yellow = -1, home = -1, kind = L->kind, minor = strstr(asks(), "minor") != NULL;
    look();
    if (kind == ABOUT_RHYTHM) {
        const char *p = strstr(asks(), "row is "); CHECK(p); unsigned want = L->staff ? L->row[L->answer[0]] : count_bits(p + 7, L->row_steps); int found = -1;
        for (int r = 0; r < 4; r++) if (lit_row(r, L->row_steps) == want) { CHECK(found < 0); found = r; } CHECK(found >= 0);
        return found * 16 + rand() % (16 / L->row_steps * L->row_steps);
    }
    if (!L->staff) {  // the keys that are lit, from low to high
        for (int p = 0; p < 26; p++) for (int k = 0; k < 48; k++) if (note_at(k) == note_at(32) + p) { if (seen[k].color == 7) white[n++] = note_at(k); if (seen[k].color == AGAR_COLOR(3, 7)) { if (yellow < 0) yellow = note_at(k); white[n++] = note_at(k); } if (seen[k].color == AGAR_COLOR(3, 3)) home = note_at(k) % 12; }
    } else {
        int from = 0, to = L->written, last = part < L->count ? part : L->count - 1;
        if (kind == ABOUT_NOTES) from = last, to = last + 1;
        if (kind == ABOUT_INTERVALS) from = last, to = last + 2;
        if (kind == ABOUT_PROGRESSIONS) { for (from = 0; L->note[from].part != last; from++) {} for (to = from; to < L->written && L->note[to].part == last; to++) {} }
        const char *p = strstr(asks(), " of "); if (p) { p += 4; home = read_name(&p); }
        for (int i = from; i < to; i++) { CHECK(agar_see_shows(L, i) || (strstr(tells(), "Only its first") && i)); white[n++] = written_pitch(&L->note[i]); }
        yellow = white[0];
    }
    CHECK(n > 0);
    unsigned pcs = 0; int low = 999; for (int i = 0; i < n; i++) { pcs |= 1u << white[i] % 12; low = white[i] < low ? white[i] : low; }
    switch (kind) {
        case ABOUT_NOTES: CHECK(n == 1); return name_field(white[0] % 12, "");
        case ABOUT_INTERVALS: { CHECK(n == 2 && yellow >= 0); int up = abs(white[0] - white[1]); if (up > 12) up -= 12; CHECK(up > 0); return field_of(INTERVALS[up]); }
        case ABOUT_SCALES: { CHECK(yellow >= 0); const char *q = which(SCALES, turned(pcs, yellow % 12)); CHECK(q); return field_of(q); }
        case ABOUT_SOLOS: { CHECK(yellow >= 0); const char *q = which(MODES, turned(pcs, yellow % 12)); CHECK(q); return field_of(q); }
        case ABOUT_KEYS: { if (part) minor = 1; int root = -1; for (int i = 0; i < 12; i++) if (turned(pcs, i) == set_of(minor ? "0 2 3 5 7 8 10" : "0 2 4 5 7 9 11")) root = i; CHECK(root >= 0 && n == 7 && strstr(asks(), minor ? "minor" : "major")); return name_field(root, minor ? "m" : ""); }
        case ABOUT_CHORDS: {
            bool names = strstr(asks(), "root") != NULL; const char *found = which(CHORDS, turned(pcs, low % 12)); int root = low % 12;
            if (L->level == 6 || L->level == 8 || L->level == 10) { found = NULL; for (int i = 0; i < 12; i++) { const char *q = which(CHORDS, turned(pcs, i)); if (!q || strstr(q, "6th") || strstr(q, "Sus") || strstr(q, "9th")) continue; if (pcs >> i & 1 && (!found || i == L->answer[0])) { found = q; root = i; } } }
            CHECK(found); return names ? name_field(root, "") : field_of(found);
        }
        default: {
            CHECK(home >= 0);
            for (int i = 0; NUMERALS[minor][i].name; i++) { int at = mod(home + NUMERALS[minor][i].up, 12); if (turned(pcs, at) != set_of(steps_of(SIGNS, NUMERALS[minor][i].sign))) continue; bool turn = L->level == 3 || L->level == 6; if (!turn && low % 12 != at) continue;
                agar_field all[AGAR_FIELDS]; int m = agar_ear_fields(S, all), count_; const agar_choice *q = agar_answers(SET_NUMERALS, minor, &count_); for (int k = 0; k < m; k++) if (!strcmp(all[k].name, NUMERALS[minor][i].name) || (L->level == 4 || L->level == 7 ? !strcmp(q[all[k].item].notes, NUMERALS[minor][i].name) : 0)) return all[k].key + rand() % 2; }
            CHECK(!"a chord of the key"); return 0;
        }
    }
}

static int odd, names;
static void spelling(void) {  // written as it should be, and near the staff
    static const int MIDDLE[4] = {34, 22, 28, 26};
    for (int i = 0; i < L->written; i++) { const agar_written *n = &L->note[i]; CHECK(written_pitch(n) == agar_pitch(n)); int h = n->octave * 7 + n->name.letter - MIDDLE[L->clef]; if (L->kind != ABOUT_KEYS) CHECK(abs(h) <= 12); names++; odd += abs(n->name.shift) > 1; CHECK(abs(n->name.shift) < 3); }
    if (L->mode == LEARN_NAME && L->kind == ABOUT_INTERVALS) for (int i = 0; i < L->count; i++) {
        const agar_written *a = &L->note[i], *b = &L->note[i + 1]; int letters = abs(b->octave * 7 + b->name.letter - a->octave * 7 - a->name.letter) % 7, up = L->answer[i] + 1; static const int WANT[13] = {0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6, 0}; CHECK(letters == WANT[up] || (up == 6 && letters == 4));
    }
    if (L->mode == LEARN_NAME && (L->kind == ABOUT_SOLOS || (L->kind == ABOUT_SCALES && L->written == 8))) for (int i = 1; i < 8; i++) CHECK(mod((L->note[i].name.letter - L->note[i - 1].name.letter) * (agar_pitch(&L->note[1]) > agar_pitch(&L->note[0]) ? 1 : -1), 7) == 1);  // a letter for every note
    if (L->kind == ABOUT_CHORDS && (L->pick[0] < 4 || L->pick[0] > 7)) for (int i = 1; i < L->written && L->note[i].part == L->note[0].part; i++) { int step = mod(L->note[i].name.letter - L->note[i - 1].name.letter, 7); CHECK(step >= 1 && step <= 3); }  // in 3rds, or closer or wider where the root is on top
}

// ---------------------------------------------------------------- Build

typedef struct { int n, pc[24], group[24]; bool rhythm; } plan;
static void add(plan *p, int pc, int group) { p->pc[p->n] = pc; p->group[p->n++] = group; }
static int in(const char *steps, int i) { int up[16]; int n = list(steps, up); CHECK(i < n); return up[i]; }
static plan seek_plan(void) {  // Praxis for Solos and Rhythm, from the words
    plan p = {0};
    const char *t = asks(), *q;
    char sign[32] = "", what[32] = "", name[40];
    int a, b;
    if (L->kind == ABOUT_RHYTHM) {
        unsigned row = 0; p.rhythm = true;
        if (sscanf(t, "One step %31s beat %d", what, &a) == 2) row = 1u << mod((a - 1) * 4 + (strcmp(what, "after") ? -1 : 1), 16);
        else if (sscanf(t, "Every %d%*2s step, from step %d", &a, &b) == 2) for (int i = b - 1; i < 16; i += a) row |= 1u << i;
        else if (!strncmp(t, "Every ", 6)) row = t[6] == 'e' ? 0x2222 : t[6] == '&' ? 0x4444 : 0x8888;
        else if (sscanf(t, "Beats %d and %d", &a, &b) == 2) row = 1u << (a - 1) * 4 | 1u << (b - 1) * 4;
        else { CHECK(!strncmp(t, "Find ", 5)); row = count_bits(t + 5, L->row_steps); }
        for (int i = 0; i < L->row_steps; i++) if (row >> i & 1) add(&p, i, 0);
        return p;
    }
    if ((q = strstr(t, " makes "))) { static const struct { const char *name; int up; } OWN[] = {{"Lydian", 6}, {"Mixolydian", 10}, {"Dorian", 9}, {"Phrygian", 1}, {"Locrian", 6}, {"Phrygian raised 6th", 9}}; q += 7; int root = read_name(&q); snprintf(name, sizeof name, "%.*s", (int)strlen(q + 1) - 1, q + 1); for (int i = 0; i < 6; i++) if (!strcmp(OWN[i].name, name)) add(&p, mod(root + OWN[i].up, 12), 0); }
    else if ((q = strstr(t, "blue note of "))) { q += 13; int root = read_name(&q); add(&p, mod(root + (strstr(q, "major") ? 3 : 6), 12), 0); }
    else if ((q = strstr(t, "major key has "))) { static const struct { const char *name; int down; } OF[] = {{"Lydian", 5}, {"Mixolydian", 7}, {"Dorian", 2}, {"Minor", 9}, {"Phrygian", 4}, {"Locrian", 11}}; q += 14; int root = read_name(&q); snprintf(name, sizeof name, "%.*s", (int)strlen(q + 1) - 1, q + 1); for (int i = 0; i < 6; i++) if (!strcmp(OF[i].name, name)) add(&p, mod(root - OF[i].down, 12), 0); }
    else if (strstr(t, "ii V ")) { q = strstr(t, " in ") + 4; int home = read_name(&q), minor = strstr(q, "minor") != NULL; const char *const S3[2][3] = {{"0 3 7 10", "0 4 7 10", "0 4 7 11"}, {"0 3 6 10", "0 4 7 10", "0 3 7 10"}}; const int AT[3] = {2, 7, 0}; for (int i = 0; i < 3; i++) { add(&p, mod(home + AT[i] + in(S3[minor][i], 1), 12), i); if (strstr(t, "7ths")) add(&p, mod(home + AT[i] + in(S3[minor][i], 3), 12), i); } }
    else if ((q = strstr(t, "3rd and 7th of "))) { q += 15; int root = read_name(&q); add(&p, mod(root + in(steps_of(SIGNS, q), 1), 12), 0); add(&p, mod(root + in(steps_of(SIGNS, q), 3), 12), 0); }
    else if ((q = strstr(t, "avoid over "))) { q += 11; int root = read_name(&q); add(&p, mod(root + (!strcmp(q, "m7") ? 8 : 5), 12), 0); const char *k = strstr(tells(), "In ") + 3; int home = read_name(&k); CHECK(mod(root - home, 12) == (!strcmp(q, "maj7") ? 0 : !strcmp(q, "7") ? 7 : 9)); }
    else if (sscanf(t, "A half step under the %31s of %31s", what, sign) == 2) { q = sign; int root = read_name(&q); add(&p, mod(root + in(steps_of(SIGNS, q), !strcmp(what, "root") ? 0 : !strcmp(what, "3rd") ? 1 : 2) - 1, 12), 0); }
    CHECK(p.n); return p;
}

static plan read_plan(void) {  // from the words, or the notes if it says so
    plan p = {0};
    const char *t = asks();
    int n, up[16], used;
    char name[64], tail[64];
    if (L->mode == LEARN_SEEK) return seek_plan();
    switch (L->kind) {
        case ABOUT_NOTES:
            if (L->staff) { CHECK(!strcmp(t, "Play what is written")); for (int i = 0; i < L->written; i++) add(&p, written_pc(&L->note[i]), i); return p; }
            for (t += 5; *t; t += *t == ' ') add(&p, read_name(&t), p.n);
            return p;
        case ABOUT_INTERVALS: {
            const char *from = strstr(t, " from ");
            int way = strstr(t, " down from ") ? -1 : 1, at;
            if (from) { t = from + 6; at = read_name(&t); snprintf(name, sizeof name, "%.*s", (int)(from - asks()) - (way < 0 ? 5 : 3), asks()); for (int i = 1; i < 13; i++) if (!strcmp(INTERVALS[i], name)) add(&p, mod(at + way * i, 12), 0); CHECK(p.n == 1); return p; }
            CHECK(!strncmp(t, "From ", 5)); t += 5; at = read_name(&t); CHECK(*t == ':');
            while (sscanf(t + 2, "%63s %63[^,]%n", name, tail, &used) == 2) { t += used; if (*t == ',') t--; int i = 1; while (i < 13 && strcmp(SHORT[i], tail)) i++; CHECK(i < 13); at = mod(at + (strcmp(name, "up") ? -i : i), 12); add(&p, at, p.n); if (t[2] != ',') break; t += 2; }
            return p;
        }
        case ABOUT_SCALES: case ABOUT_SOLOS: {
            int root = read_name(&t); CHECK(root >= 0 && *t == ' ');
            n = list(steps_of(L->kind == ABOUT_SCALES ? SCALES : MODES, t + 1), up); up[n++] = 12;
            if (strstr(tells(), "In 3rds")) for (int i = 0; i + 2 < n; i++) { add(&p, mod(root + up[i], 12), p.n); add(&p, mod(root + up[i + 2], 12), p.n); }
            else for (int i = 0; i < n; i++) add(&p, mod(root + up[strstr(tells(), "down to") ? n - 1 - i : i], 12), i);
            return p;
        }
        case ABOUT_KEYS: {
            bool order = strstr(tells(), "In the order"), sharps = strstr(t, "sharp"), minor = strstr(t, "minor"); t = strstr(t, " of ") + 4; int root = read_name(&t); if (minor) root = (root + 3) % 12;
            int signs = 0; for (int i = 0; i < 12; i++) if (mod((sharps ? 7 : 5) * i, 12) == root) signs = i;
            for (int i = 0; i < signs; i++) add(&p, sharps ? mod(6 + 7 * i, 12) : mod(10 + 5 * i, 12), order ? i : 0);
            CHECK(p.n && p.n < 8 && (p.n > 1) == (strstr(asks(), "sharps") || strstr(asks(), "flats"))); return p;
        }
        case ABOUT_CHORDS: {
            const char *low = strstr(t, " lowest");
            for (int g = 0;; g++) {
                int root = read_name(&t); CHECK(root >= 0); snprintf(name, sizeof name, "%.*s", (int)strcspn(t, ","), t); t += strcspn(t, ",");
                n = list(steps_of(SIGNS, name), up);
                if (low) { static const char *const LOW[4] = {", root", ", 3rd", ", 5th", ", 7th"}; int from = -1; for (int i = 0; i < 4; i++) if (!strncmp(t, LOW[i], strlen(LOW[i]))) from = i; CHECK(from >= 0 && from < n); for (int i = 0; i < n; i++) add(&p, mod(root + up[(from + i) % n], 12), i); return p; }
                for (int i = 0; i < n; i++) add(&p, mod(root + up[i], 12), g);
                if (*t != ',') return p; t += 2;
            }
        }
        case ABOUT_PROGRESSIONS: {
            const char *in = strstr(t, " in ") + 4; bool minor = strstr(in, "minor"); int home = read_name(&in);
            for (int g = 0; sscanf(t, "%63s%n", name, &used) == 1 && strcmp(name, "in"); g++, t += used) { int k = 0; while (NUMERALS[minor][k].name && strcmp(NUMERALS[minor][k].name, name)) k++; CHECK(NUMERALS[minor][k].name); n = list(steps_of(SIGNS, NUMERALS[minor][k].sign), up); for (int i = 0; i < n; i++) add(&p, mod(home + NUMERALS[minor][k].up + up[i], 12), g); }
            return p;
        }
        default: {
            unsigned row; p.rhythm = true;
            if (strstr(t, "hear")) {  // by ear: from what sounds
                count = 0; tap(HEAR); seconds(5); int high = 0; double first = 1e9, step = 2. / L->row_steps; for (int i = 0; i < count; i++) if (played[i] > high) high = played[i]; for (int i = 0; i < count; i++) if (played[i] < high && when[i] < first) first = when[i];
                row = 0; for (int i = 0; i < count; i++) if (played[i] == high && lround((when[i] - first) / step) < L->row_steps) row |= 1u << lround((when[i] - first) / step);
            } else row = L->staff ? L->row[0] : count_bits(t + 4, L->row_steps);
            for (int i = 0; i < L->row_steps; i++) if (row >> i & 1) add(&p, i, 0);
            return p;
        }
    }
}
static int press_for(const plan *p, int what) { return p->rhythm ? rand() % 5 * 16 + what * (16 / L->row_steps) + rand() % (16 / L->row_steps) : key_of(what); }

static void build_one(bool lose) {
    plan p = read_plan(); bool have[24] = {0}; int left = p.n, missed = -1;
    CHECK(p.n == L->count && p.n <= AGAR_PARTS); spelling();
    if (lose) {  // twice wrong: a right one blinks
        for (int again = 0; again < 2; again++) {
            int bad; do bad = p.rhythm ? rand() % L->row_steps : rand() % 12; while (({ bool in = false; for (int i = 0; i < p.n; i++) in |= p.group[i] == 0 && p.pc[i] == bad; in; }));
            if (p.rhythm && p.n == L->row_steps) return;
            int thing = c->practice.ear_thing[0], was = c->practice.memory.item[thing].wrong; tap(press_for(&p, bad)); CHECK(L->turn == TURN_WRONG && !L->streak && L->done == 0 && L->shown == (again == 1)); if (!again) CHECK(c->practice.memory.item[thing].wrong == was + 1);
        }
        CHECK(L->blink != NO_KEY); missed = L->blink; bool good = false; for (int i = 0; i < p.n; i++) good |= p.group[i] == 0 && (p.rhythm ? missed % 16 / (16 / L->row_steps) : note_at(missed) % 12) == p.pc[i]; CHECK(good);
        bool blink[2] = {false}; for (int q = 0; q < 12; q++) { seconds(.05); look(); blink[seen[missed].color == 7] = true; } CHECK(blink[0] && blink[1]);
    }
    while (left) {
        int g = 99, pick; for (int i = 0; i < p.n; i++) if (!have[i] && p.group[i] < g) g = p.group[i];
        do pick = rand() % p.n; while (have[pick] || p.group[pick] != g);
        // What wasn't found yet can't be seen, on the staff or on the keys
        look(); for (int i = 0; i < L->written; i++) { int at = i - (L->note[0].part == GIVEN); if (at >= 0 && L->kind != ABOUT_NOTES) CHECK(agar_see_shows(L, i) == (bool)(L->have >> at & 1)); }
        if (!p.rhythm && !lose) for (int k = 0; k < 80; k++) { int pc = note_at(k) % 12; bool found = L->kind == ABOUT_INTERVALS && pc == written_pc(&L->note[0]); for (int i = 0; i < p.n; i++) found |= have[i] && p.pc[i] == pc; if (seen[k].color > 7) CHECK(found); }
        int done = L->done; count = 0; tap(press_for(&p, p.pc[pick])); if (!p.rhythm) CHECK(count > 0);  // it sounds
        CHECK(L->done == done + 1 && L->turn != TURN_WRONG); have[pick] = true; left--;
        if (left && !(rand() % 3)) { bool more = false; for (int i = 0; i < p.n; i++) more |= !have[i] && p.group[i] == g; if (more) { tap(press_for(&p, p.pc[pick])); CHECK(L->done == done + 1 && L->turn != TURN_WRONG); } }  // the same one again does no harm
    }
    CHECK(L->turn == TURN_RIGHT);
}

static void name_one(bool lose) {
    for (int part = 0; part < L->count; part++) {
        CHECK(L->done == part); int k = solve_name(part); if (!part) spelling();
        if (lose && !part) for (int again = 0; again < 2; again++) {
            agar_field all[AGAR_FIELDS]; int n = agar_ear_fields(S, all), bad; do bad = rand() % n; while (all[bad].key <= k && k < all[bad].key + all[bad].wide);
            tap(all[bad].key); CHECK(L->turn == TURN_WRONG && L->shown == (again == 1) && !L->streak); look(); agar_words w; agar_practice_words(S, &w); CHECK(!strncmp(w.tell, again ? "It is " : "Not ", again ? 6 : 4));
            if (again) { bool blink[2] = {false}; int x = k; if (L->kind == ABOUT_RHYTHM) for (x = k / 16 * 16; seen[x].color % 8 < 2; x++) {} for (int q = 0; q < 20; q++) { seconds(.05); look(); blink[seen[x].color == 7] = true; } CHECK(blink[0] && blink[1]); }
        }
        tap(k);
    }
    CHECK(L->turn == TURN_RIGHT);
}

static void ask(int mode, int kind, int level, bool staff, int times) {
    reset(); agar_pattern was = S->p; start(mode, kind, level, staff); int answers[128] = {0}, kinds = 0;
    for (int i = 0; i < times; i++) {
        bool lose = i % 4 == 3; int streak = L->streak; agar_words w; agar_practice_words(S, &w); CHECK(strlen(w.ask) < 63 && strlen(w.tell) < 150 && strlen(w.facts) < 150);
        if (!strstr(asks(), "hear")) { count = 0; tap(HEAR); seconds(.3); CHECK(count > 0 && (L->turn == TURN_LISTEN || L->written < 3)); }  // it can be heard any time
        answers[c->practice.ear_thing[0] % 128]++;
        if (mode == LEARN_NAME) name_one(lose); else build_one(lose);
        CHECK(L->streak == (lose ? 0 : streak + 1)); agar_practice_words(S, &w); CHECK(!strncmp(w.tell, "Yes", 3));
        double end = now_ + 9; while (now_ < end && L->turn == TURN_RIGHT) block(256); CHECK(L->turn != TURN_RIGHT); if (L->level != level) tap(LEVELS + level - 1);
    }
    for (int i = 0; i < 128; i++) kinds += answers[i] > 0; if (kind != ABOUT_RHYTHM && mode != LEARN_SEEK) CHECK(kinds > 1);
    agar_do(&c->from_screen, AGAR_DO_LEARN, 0); block(64); seconds(3); CHECK(!c->voice_count && !memcmp(&was, &S->p, sizeof was));
}

int main(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 5);
    c = calloc(1, sizeof *c); agar_init(c);
    int asked = 0;
    for (int mode = LEARN_NAME; mode <= LEARN_SEEK; mode++) if (mode != LEARN_GAME) for (int kind = 0; kind < AGAR_SUBJECTS; kind++) for (int level = 1; level <= agar_levels(mode, kind); level++) for (int staff = 0; staff < (mode == LEARN_SEEK && kind == ABOUT_RHYTHM ? 1 : 2); staff++) { ask(mode, kind, level, staff, 14); asked += 14; }
    CHECK(odd * 100 < names);  // double sharps and flats are rare
    // A quick look: the question goes dark, Hear it brings it back, and a wrong answer that is told shows it too
    reset(); start(LEARN_NAME, ABOUT_CHORDS, 9, false); int lit = 0; look(); for (int k = 0; k < 48; k++) lit += seen[k].color % 8 > 3; CHECK(lit > 2 && !L->gone); seconds(2.3); lit = 0; look(); for (int k = 0; k < 48; k++) lit += seen[k].color % 8 > 3; CHECK(L->gone && !lit && strstr(tells(), "gone"));
    tap(HEAR); look(); for (int k = 0; k < 48; k++) lit += seen[k].color % 8 > 3; CHECK(lit > 2 && !L->gone); seconds(3); CHECK(L->gone); tap(SHOW); CHECK(L->shown && !L->gone); seconds(3); CHECK(!L->gone);
    // Show me leads through all of it, one blinking key after the other
    for (int kind = 0; kind < AGAR_SUBJECTS; kind++) { reset(); start(LEARN_BUILD, kind, 4, false); tap(SHOW); int n = 0; while (L->turn != TURN_RIGHT && n++ < 20) { CHECK(L->told && L->blink != NO_KEY); tap(L->blink); } CHECK(L->turn == TURN_RIGHT && n == L->count && !L->streak); }
    // The staff and the levels are remembered
    static char text[1 << 14]; start(LEARN_NAME, ABOUT_NOTES, 1, true); for (int i = 0; i < 2; i++) { name_one(false); seconds(4); } CHECK(L->level == 2 && L->reached == 2); int length = agar_memory_save(c, text, sizeof text); CHECK(length > 0); reset(); CHECK(agar_memory_load(c, text, length)); block(64); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_NAME, ABOUT_NOTES)); block(64); CHECK(L->staff && L->level == 2 && L->reached == 2 && L->left == 2);
    printf("see: all checks pass. %d questions solved by looking. %d of %d names have a double sharp or flat\n", asked, odd, names);
    agar_free(c); free(c);
    return 0;
}
