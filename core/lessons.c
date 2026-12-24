// The theory pages: their words, and the keys and notes of their examples. Nothing here changes anything.
//
// Every example is written once, for any key, in a few words:
//   NOTES    "R M3 R+M3"            intervals from the root. + together, . one from the other, - down, * longer, @F# from F#
//   SCALE    "8 major, 5 minor@M6"  up and down a whole scale or five notes of it, "up" and "down" one way. @ from there
//   CHORDS   "I IV/1 V7 I'", "R:maj"  numerals, or an interval and a kind. /1 inversion, ' an octave higher
//            ~ first broken, then together. = together, then broken. 3 together, then its 3rd
//   OVER     "R:7 | 8 blues"        a chord with a scale over it
//   RHYTHM   "32& s:x...x.../e:x."  how many 16ths, & rows together or > in turn. s 16ths, e eighths, t eighth triplets,
//                                   3 sixteenth triplets, w swung 16ths. X is louder
//   SIGNS    "key", "sharps"        the sharps or flats of a key, in their order
//   CIRCLE                          once around the circle of fifths
#include "agar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int mod(int a, int n) { return ((a % n) + n) % n; }
static int below(int a, int n) { return (a - mod(a, n)) / n; }  // rounds down

// ---------------------------------------------------------------- notes and intervals

static const struct { const char *name; int up, letters; } STEPS[] = {
    {"R", 0, 0}, {"A1", 1, 0}, {"m2", 1, 1}, {"M2", 2, 1}, {"m3", 3, 2}, {"M3", 4, 2}, {"P4", 5, 3}, {"A4", 6, 3}, {"d5", 6, 4}, {"P5", 7, 4},
    {"A5", 8, 4}, {"m6", 8, 5}, {"M6", 9, 5}, {"d7", 9, 6}, {"m7", 10, 6}, {"M7", 11, 6}, {"P8", 12, 7}};
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))

static int step_called(const char *name, int length) {
    for (int i = 0; i < COUNT(STEPS); i++) if ((int)strlen(STEPS[i].name) == length && !strncmp(STEPS[i].name, name, (size_t)length)) return i;
    return -1;
}

int agar_pitch_class(agar_name n) {
    static const int NATURAL[7] = {0, 2, 4, 5, 7, 9, 11};
    return mod(NATURAL[n.letter] + n.shift, 12);
}
agar_name agar_above(agar_name n, int up, int letters) {
    agar_name to = {(int8_t)mod(n.letter + letters, 7), 0};
    to.shift = (int8_t)(mod(agar_pitch_class(n) + up - agar_pitch_class(to) + 6, 12) - 6);
    return to;
}
void agar_spell(agar_name n, char out[5]) {
    int at = 0;
    out[at++] = "CDEFGAB"[n.letter];
    for (int i = 0; i < abs(n.shift) && at < 4; i++) out[at++] = n.shift > 0 ? '#' : 'b';
    out[at] = 0;
}
static agar_name read_name(const char *name) {  // "F#"
    agar_name n = {(int8_t)(strchr("CDEFGAB", name[0]) - "CDEFGAB"), 0};
    for (const char *p = name + 1; *p == '#' || *p == 'b'; p++) n.shift = (int8_t)(n.shift + (*p == '#' ? 1 : -1));
    return n;
}

// Every interval has one shape: at most two keys to the side, as many rows up as it takes.
typedef struct { int row, col; } spot;
static spot shape(int up) { int row = below(up + 2, 5); return (spot){row, up - 5 * row}; }
static spot far(spot a, spot b) { return (spot){a.row + b.row, a.col + b.col}; }

void agar_shape(int up, char out[32]) {
    spot s = shape(up);
    int at = 0;
    out[0] = 0;
    if (s.row) at = snprintf(out, 32, "%d row%s %s%s", abs(s.row), abs(s.row) > 1 ? "s" : "", s.col ? "" : "straight ", s.row > 0 ? "up" : "down");
    if (s.col) snprintf(out + at, (size_t)(32 - at), "%s%d key%s %s", at ? ", " : "", abs(s.col), abs(s.col) > 1 ? "s" : "", s.col > 0 ? "right" : "left");
}

int agar_shape_key(int key, int up) {  // the key that far from another one, or -1 beside the grid
    spot s = shape(up);
    int row = key / 16 - s.row, col = key % 16 + s.col;
    return row < 0 || row > 5 || col < 0 || col > 15 ? -1 : row * 16 + col;
}

int agar_learn_note(const agar_song *s, int key) { return 30 + 5 * (7 - key / 16) + key % 16 + 12 * s->keys_octave; }

// ---------------------------------------------------------------- keys

static const int MAJOR_UP[7] = {0, 2, 4, 5, 7, 9, 11}, MINOR_UP[7] = {0, 2, 3, 5, 7, 8, 10};

agar_name agar_degree_name(agar_home_key k, int i) { return agar_above(k.root, (k.minor ? MINOR_UP : MAJOR_UP)[i], i); }

int agar_accidentals(agar_home_key k) {
    int n = 0;
    for (int i = 0; i < 7; i++) n += agar_degree_name(k, i).shift;
    return n;
}

// Of the names a black key can have, the one that needs fewer sharps or flats.
agar_name agar_best_name(int pc, bool minor) {
    agar_name best = {0, 0};
    int least = 100;
    for (int letter = 0; letter < 7; letter++) for (int shift = 1; shift >= -1; shift--) {
        agar_name n = {(int8_t)letter, (int8_t)shift};
        if (agar_pitch_class(n) != pc) continue;
        int cost = abs(agar_accidentals((agar_home_key){n, minor})) * 2 + (shift < 0);
        if (cost < least) { least = cost; best = n; }
    }
    return best;
}

agar_home_key agar_key_of(const agar_song *s, int track) {
    const agar_track *t = &s->p.t[track];
    int root = t->v[AP_ROOT];
    unsigned notes = agar_scale(t);
    notes = (notes >> root | notes << (12 - root)) & 0xFFF;
    bool small = notes >> 3 & 1, big = notes >> 4 & 1;
    agar_home_key k = {{0, 0}, small ? !big : !big && notes & (1 << 1 | 1 << 8 | 1 << 10)};
    // The name the Keys page has for the root, if a key can have it.
    agar_lesson l;
    agar_teach_scale(t->v[AP_SCALE], root, agar_scale(t), 0, &l);
    k.root = read_name(l.count && !l.note[0].up ? l.note[0].name : AGAR_NOTE_NAMES[root]);
    if (abs(agar_accidentals(k)) > 6) k.root = agar_best_name(root, k.minor);
    return k;
}

agar_home_key agar_relative(agar_home_key k) {
    return k.minor ? (agar_home_key){agar_above(k.root, 3, 2), false} : (agar_home_key){agar_above(k.root, 9, 5), true};
}

void agar_key_name(agar_home_key k, char out[16]) {
    char n[5];
    agar_spell(k.root, n);
    snprintf(out, 16, "%s %s", n, k.minor ? "minor" : "major");
}

// The sharp or flat number i, in the order in which they are written.
static agar_name sign(bool sharp, int i) {
    static const char SHARPS[] = "FCGDAEB";
    return (agar_name){(int8_t)(strchr("CDEFGAB", SHARPS[sharp ? i : 6 - i]) - "CDEFGAB"), sharp ? 1 : -1};
}
static void list_signs(int n, char *out, size_t size) {  // n below 0: flats
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < abs(n) && at + 5 < size; i++) {
        char one[5];
        agar_spell(sign(n > 0, i), one);
        at += (size_t)snprintf(out + at, size - at, "%s%s", i ? " " : "", one);
    }
}

// ---------------------------------------------------------------- chords

static const struct { const char *kind, *suffix, *notes; } KINDS[] = {
    {"maj", "", "R M3 P5"}, {"min", "m", "R m3 P5"}, {"dim", "dim", "R m3 d5"}, {"aug", "aug", "R M3 A5"}, {"7", "7", "R M3 P5 m7"}, {"maj7", "maj7", "R M3 P5 M7"},
    {"m7", "m7", "R m3 P5 m7"}, {"m7b5", "m7b5", "R m3 d5 m7"}, {"dim7", "dim7", "R m3 d5 d7"}, {"5", "5", "R P5"}, {"sus4", "sus4", "R P4 P5"}, {"sus2", "sus2", "R M2 P5"}};

static bool chord_kind(agar_chord *c, const char *kind, int length) {
    static const int JOBS[7] = {JOB_ROOT, JOB_3RD, JOB_3RD, JOB_3RD, JOB_5TH, JOB_NONE, JOB_7TH};  // sus: what stands in for the 3rd
    for (int i = 0; i < COUNT(KINDS); i++) {
        if ((int)strlen(KINDS[i].kind) != length || strncmp(KINDS[i].kind, kind, (size_t)length)) continue;
        c->count = 0;
        for (const char *p = KINDS[i].notes; *p; p += *p == ' ') {
            int n = (int)strcspn(p, " "), s = step_called(p, n);
            c->from_root[c->count] = STEPS[s].up;
            c->job[c->count] = JOBS[STEPS[s].letters];
            c->note[c->count++] = agar_above(c->root, STEPS[s].up, STEPS[s].letters);
            p += n;
        }
        char root[5];
        agar_spell(c->root, root);
        snprintf(c->name, sizeof c->name, "%.4s%s", root, KINDS[i].suffix);
        return true;
    }
    return false;
}

static void invert(agar_chord *c, int times) {  // the lowest note goes on top
    c->inversion = times;
    for (; times > 0; times--) {
        int up = c->from_root[0] + 12, job = c->job[0];
        agar_name n = c->note[0];
        for (int i = 0; i + 1 < c->count; i++) { c->from_root[i] = c->from_root[i + 1]; c->job[i] = c->job[i + 1]; c->note[i] = c->note[i + 1]; }
        c->from_root[c->count - 1] = up;
        c->job[c->count - 1] = job;
        c->note[c->count - 1] = n;
    }
}

// "ii7" or "V/1" or "I'", in a key. Capitals are major chords, small letters minor ones.
static const char *read_numeral(agar_home_key k, const char *p, agar_chord *c) {
    static const char *const BIG[7] = {"I", "II", "III", "IV", "V", "VI", "VII"}, *const SMALL[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    const char *from = p;
    bool flat = *p == 'b';  // bVII: a half step lower than in the key's own major or minor
    p += flat;
    int length = (int)strspn(p, "IViv"), at = -1, inversion = 0;
    bool small = *p == 'i' || *p == 'v';
    for (int i = 0; i < 7; i++) if ((int)strlen(BIG[i]) == length && !strncmp((small ? SMALL : BIG)[i], p, (size_t)length)) at = i;
    if (at < 0) return NULL;
    p += length;
    memset(c, 0, sizeof *c);
    const char *kind = small ? "min" : "maj";
    if (!strncmp(p, "\u00B0" "7", 3)) { kind = "dim7"; p += 3; }
    else if (!strncmp(p, "\u00B0", 2)) { kind = "dim"; p += 2; }
    else if (!strncmp(p, "\u00F8" "7", 3)) { kind = "m7b5"; p += 3; }
    else if (!strncmp(p, "maj7", 4)) { kind = "maj7"; p += 4; }
    else if (*p == '7') { kind = small ? "m7" : "7"; p++; }
    snprintf(c->numeral, sizeof c->numeral, "%.*s", (int)(p - from), from);
    c->up = (k.minor ? MINOR_UP : MAJOR_UP)[at];
    if (k.minor && at == 6 && small) c->up = 11;  // vii° stands on the raised 7th
    if (flat) c->up--;
    c->root = agar_above(k.root, c->up, at);
    chord_kind(c, kind, (int)strlen(kind));
    if (*p == '/') { inversion = p[1] - '0'; p += 2; }
    invert(c, inversion);
    if (inversion) c->up -= c->up + c->from_root[0] > 6 ? 12 : 0;  // near the home chord
    if (*p == '\'') { c->up += 12; p++; }
    return *p == ' ' || !*p ? p : NULL;
}

int agar_read_chords(agar_home_key k, const char *p, agar_chord *out, int most) {
    int n = 0;
    while (*p && n < most) {
        p = read_numeral(k, p, &out[n]);
        if (!p) return 0;
        n++;
        while (*p == ' ') p++;
    }
    return n;
}

static const char *const FOLLOW[2][AGAR_KINDS] = {
    {"I", "I IV", "I IV V I", "I V vi IV", "I vi IV V", "ii7 V7 Imaj7 Imaj7", "I V vi iii IV I IV V", "I7 I7 I7 I7 IV7 IV7 I7 I7 V7 IV7 I7 V7",
     "vi IV I V", "I bVII IV I", "I ii IV V", "Imaj7 vi7 ii7 V7", "I III7 vi IV", "I IV iv I", "ii7 V7 iii7 vi7 ii7 V7 Imaj7 Imaj7", "Imaj7 IVmaj7 vii\u00F8" "7 iii7 vi7 ii7 V7 Imaj7"},
    {"i", "i iv", "i iv V i", "i VI III VII", "i VII VI V", "ii\u00F8" "7 V7 i7 i7", "i7 i7 i7 i7 iv7 iv7 i7 i7 VI7 V7 i7 i7", "I7 I7 I7 I7 IV7 IV7 I7 I7 V7 IV7 I7 V7",
     "VI VII i i", "i IV i IV", "i bII i bII", "i7 VImaj7 ii\u00F8" "7 V7", "i III VII IV", "i v VI iv", "i7 iv7 VII7 IIImaj7 VImaj7 ii\u00F8" "7 V7 i7", "i VII VI VII"}};
const char *agar_chords_to_follow(agar_home_key k, int kind) { return FOLLOW[k.minor][kind % AGAR_KINDS]; }
bool agar_twelve_bars(agar_home_key k, int kind) { return kind == 7 || (k.minor && kind == 6); }

// ---------------------------------------------------------------- the pages

enum { NOTES, SCALE, CHORDS, OVER, RHYTHM, SIGNS, CIRCLE };
enum { HERE, MAJ, MIN, NEXT, DARK };  // from the chosen root, the major or the minor key with these notes, a 5th above that, the chosen root in minor

typedef struct { const char *name, *text; uint8_t kind, from; const char *what; } part;
typedef struct { const char *label, *title, *text; part major[8], minor[8]; const char *minor_text; } page;

#include "lesson_pages.h"

int agar_chapters(void) { return COUNT(CHAPTERS); }
const agar_chapter *agar_chapter_at(int i) { return &CHAPTERS[mod(i, COUNT(CHAPTERS))]; }
int agar_pages(void) { return COUNT(PAGES); }
static const page *page_at(int i) { return &PAGES[mod(i, COUNT(PAGES))]; }
const char *agar_page_title(int i) { return page_at(i)->title; }
const char *agar_page_label(int i) { return page_at(i)->label; }
int agar_page_chapter(int i) {
    i = mod(i, COUNT(PAGES));
    for (int c = 0; c < COUNT(CHAPTERS); c++) if (i >= CHAPTERS[c].first && i < CHAPTERS[c].first + CHAPTERS[c].count) return c;
    return 0;
}

static const part *part_at(const agar_song *s, int page, int example) {
    const part *all = page_at(page)->major;
    if (page_at(page)->minor[0].name && agar_key_of(s, s->cur).minor) all = page_at(page)->minor;
    return example >= 0 && example < 8 && all[example].name ? &all[example] : NULL;
}
int agar_page_examples(const agar_song *s, int page) {
    int n = 0;
    while (part_at(s, page, n)) n++;
    return n;
}

// ---------------------------------------------------------------- from words to keys

typedef struct { int up, letters; spot at; } tone;  // from the root of the example
typedef struct {
    agar_home_key key, maj, min;     // the chosen one, and the pair that shares its notes
    agar_home_key home;              // the example's own
    bool fixed;                      // its root has been given a name already
    agar_example *x;
    tone tone[AGAR_EVENTS][4];
    agar_chord chord[AGAR_EVENTS];   // count 0 if the event isn't one
    bool on_grid;                    // the keys are known already
    float at;
} builder;

static agar_event *add(builder *b, float length) {
    agar_example *x = b->x;
    if (x->count == AGAR_EVENTS) return NULL;
    agar_event *e = &x->event[x->count++];
    memset(e, 0, sizeof *e);
    e->at = b->at;
    e->length = length;
    b->at += length;
    return e;
}
static void add_tone(builder *b, agar_event *e, tone t, int job) {
    if (!e || e->keys == 4) return;
    e->job[e->keys] = (uint8_t)job;
    b->tone[e - b->x->event][e->keys++] = t;
}

static bool read_tone(const char **p, tone *t) {  // "P5.m2", "-M2"
    *t = (tone){0, 0, {0, 0}};
    for (;;) {
        int sign_ = **p == '-' ? -1 : 1;
        if (sign_ < 0) (*p)++;
        int n = (int)strcspn(*p, " .+*,|/:"), i = step_called(*p, n);
        if (i < 0) return false;
        t->up += sign_ * STEPS[i].up;
        t->letters += sign_ * STEPS[i].letters;
        t->at = far(t->at, shape(sign_ * STEPS[i].up));
        *p += n;
        if (**p != '.') return true;
        (*p)++;
    }
}

static bool build_notes(builder *b, const char *p) {
    if (*p == '@') {
        b->home.root = read_name(p + 1);
        b->fixed = true;
        p += strcspn(p, " ") + 1;
    }
    while (*p) {
        agar_event *e = add(b, .42f);
        tone t;
        for (;; p++) {
            if (!e || !read_tone(&p, &t)) return false;
            add_tone(b, e, t, JOB_NONE);
            if (*p != '+') break;
            e->length = 1;
        }
        if (*p == '*') { e->length += .6f; p++; }
        b->at = e->at + e->length;
        while (*p == ' ') p++;
    }
    return true;
}

static int scale_called(const char *name, int length) {
    for (int i = 0; i < AGAR_SCALES; i++) if ((int)strlen(agar_scale_name(i)) == length && !strncmp(agar_scale_name(i), name, (size_t)length)) return i;
    return -1;
}

// Where the hand plays a scale comes from the Keys page.
static bool build_scale(builder *b, const char *p, int place, int group) {
    agar_example *x = b->x;
    for (; *p; group++) {
        bool five = *p == '5', up = five || *p == '8' || !strncmp(p, "up", 2), down = five || *p == '8' || !strncmp(p, "down", 4);
        p += strcspn(p, " ") + 1;
        int length = (int)strcspn(p, "@,"), scale = scale_called(p, length), order[16];
        tone from = {0, 0, {0, 0}};
        if (scale < 0) return false;
        p += length;
        if (*p == '@') { p++; if (!read_tone(&p, &from)) return false; }
        while (*p == ',' || *p == ' ') p++;
        agar_lesson l;
        agar_teach_scale(scale, mod(agar_pitch_class(b->home.root) + from.up, 12), 0xFFF, place, &l);
        for (int k = 0; k < LEARN_KEYS; k++) if (l.order[k] >= 0) order[l.order[k]] = k;
        int last = five ? 4 : l.count;
        for (int i = up ? 0 : last; up || i >= 0;) {
            agar_event *e = add(b, .32f);
            if (!e) return false;
            int s = i < l.count ? step_called(l.note[i].shortname, 2 - (l.note[i].shortname[1] == 0)) : COUNT(STEPS) - 1;
            tone t = {from.up + STEPS[s].up, from.letters + STEPS[s].letters, {0, 0}};
            add_tone(b, e, t, JOB_NONE);
            e->key[0] = (uint8_t)order[i];
            e->group = (uint8_t)group;
            if (up && i == last) { up = false; if (!down) break; }
            i += up ? 1 : -1;
        }
        x->event[x->count - 1].length = .9f;
        b->at += .7f;
        if (!group) { x->scale = scale; if (from.up) x->root = mod(agar_pitch_class(b->home.root) + from.up, 12); }
    }
    b->on_grid = true;
    return true;
}

static bool build_chords(builder *b, const char *p) {
    char how = strchr("~=3", *p) ? *p++ : 0;
    for (int group = 0; *p && *p != '|'; group++) {
        agar_chord c;
        spot from = {0, 0};
        int letters = 0;
        if (*p == 'I' || *p == 'i' || *p == 'V' || *p == 'v') {
            p = read_numeral(b->home, p, &c);
            if (!p) return false;
            for (int i = 0; i < 7; i++) if (agar_above(b->home.root, 0, i).letter == c.root.letter) letters = i;
            from = shape(c.up);
        } else {  // an interval and a kind of chord
            tone t;
            if (!read_tone(&p, &t) || *p++ != ':') return false;
            memset(&c, 0, sizeof c);
            c.up = t.up;
            c.root = agar_above(b->home.root, t.up, t.letters);
            letters = t.letters;
            from = t.at;
            int n = (int)strcspn(p, " /|");
            if (!chord_kind(&c, p, n)) return false;
            p += n;
            if (*p == '/') { invert(&c, p[1] - '0'); p += 2; }
        }
        int broken = how == '~' || how == '=' ? c.count : how == '3' ? 1 : 0;
        for (int i = how == '~' ? 0 : -1; i <= broken; i++) {
            bool whole = i < 0 || (how == '~' && i == broken);
            if (!whole && i >= broken) break;
            agar_event *e = add(b, how == '~' && !whole ? .42f : how ? .5f : 1);
            if (!e) return false;
            for (int k = 0; k < c.count; k++) {
                if (!whole && (how == '3' ? c.job[k] != JOB_3RD : k != i)) continue;
                tone t = {c.up + c.from_root[k], letters, far(from, shape(c.from_root[k]))};
                t.letters += mod(c.note[k].letter - c.root.letter, 7);
                add_tone(b, e, t, c.job[k]);
            }
            e->group = (uint8_t)group;
            b->chord[b->x->count - 1] = c;
            if (whole && how) {
                if (how == '~') { e->length = 1.4f; b->at += .98f; }
                else e->length = .5f + .5f * broken + (how == '3' ? .6f : 0);
            }
            if (!whole && how == '3') { e->length = 1.1f; b->at += .6f; }
        }
        while (*p == ' ') p++;
    }
    return true;
}

static bool build_rhythm(builder *b, const char *p) {
    agar_example *x = b->x;
    float total = (float)strtol(p, (char **)&p, 10), at = 0;
    bool turns = *p++ == '>';
    x->kind = SHOWN_RHYTHM;
    while (*p == ' ') p++;
    while (*p) {
        static const struct { char unit; float step; } UNITS[] = {{'s', 1}, {'w', 1}, {'e', 2}, {'t', 4 / 3.f}, {'3', 2 / 3.f}};
        if (x->lanes == AGAR_LANES || p[1] != ':') return false;
        agar_lane *l = &x->lane[x->lanes++];
        memset(l, 0, sizeof *l);
        for (int i = 0; i < COUNT(UNITS); i++) if (UNITS[i].unit == *p) l->step = UNITS[i].step;
        x->swing |= *p == 'w';
        for (p += 2; *p && *p != '/'; p++) {
            if (*p == ' ') continue;
            if (l->length == 16 || !strchr("xX.", *p)) return false;
            if (*p != '.') l->hits |= (uint16_t)(1u << l->length);
            if (*p == 'X') l->loud |= (uint16_t)(1u << l->length);
            l->length++;
        }
        l->from = at;
        l->to = at + total;
        if (turns) at += total;
        if (*p) p++;
        while (*p == ' ') p++;
        if (!(l->step > 0) || !l->length) return false;
    }
    x->length = turns ? at : total;
    return x->lanes > 0;
}

// Sharps climb: up and right, then straight down. Flats are the same way back.
static tone sign_tone(bool sharp, int i) {
    int pairs = sharp ? (i + 1) / 2 : -(i / 2), up = pairs * 2 + i % 2 * 5, letters = pairs + i % 2 * 3;
    return (tone){up, letters, {i % 2, pairs * 2}};
}

static agar_home_key signed_key(const builder *b, bool sharp) {  // the chosen key if it can show it, or an everyday one
    int n = agar_accidentals(b->maj);
    if (sharp ? n > 0 : n < -1) return b->maj;
    return (agar_home_key){sharp ? (agar_name){5, 0} : (agar_name){2, -1}, false};  // A, Eb
}

static bool build_signs(builder *b, const char *what) {
    bool all = !strncmp(what, "all", 3), sharp = strstr(what, "sharps") != NULL;
    int n = 7;
    agar_home_key k = b->key;
    if (!strcmp(what, "key")) {
        n = agar_accidentals(k);
        if (!n) return build_scale(b, k.minor ? "8 minor" : "8 major", 0, 0);
        sharp = n > 0;
        n = abs(n);
    } else if (!all) {
        k = signed_key(b, sharp);
        n = abs(agar_accidentals(k));
    }
    if (what[0] != 'k') b->x->root = all ? -1 : agar_pitch_class(k.root);
    b->home.root = sign(sharp, 0);
    b->fixed = true;
    bool no_more = what[0] == 'k' || all;
    for (int i = 0; i < n; i++) add_tone(b, add(b, no_more && i == n - 1 ? 1 : .5f), sign_tone(sharp, i), JOB_NONE);
    if (no_more) return true;
    tone key = sign_tone(sharp, sharp ? n - 1 : n - 2);
    if (sharp) { key.up++; key.letters++; key.at.col++; }
    add_tone(b, add(b, 1.2f), key, JOB_NONE);
    return true;
}

static bool build_circle(builder *b) {  // up a 5th, down a 4th, twelve times
    b->home = b->maj;
    b->fixed = true;
    for (int i = 0; i <= 12; i++) {
        int side = (i + 1) / 2 * 2;
        agar_name n = agar_best_name(mod(agar_pitch_class(b->home.root) + i * 7, 12), false);
        tone t = {side + i % 2 * 5, n.letter - b->home.root.letter, {i % 2, side}};
        add_tone(b, add(b, i == 12 ? 1 : .42f), t, JOB_NONE);
    }
    return true;
}

// The root's name, so that the example is easy to read: as in the key if the key has all of its notes, or else
// with as few sharps and flats as possible.
static void name_root(builder *b) {
    const agar_example *x = b->x;
    unsigned scale = 0;
    int pc = agar_pitch_class(b->home.root), least = 1000;
    agar_name chosen = b->home.root;
    bool inside = true;
    for (int i = 0; i < 7; i++) scale |= 1u << agar_pitch_class(agar_degree_name(b->key, i));
    for (int i = 0; i < x->count; i++) for (int k = 0; k < x->event[i].keys; k++) inside &= scale >> mod(pc + b->tone[i][k].up, 12) & 1;
    if (inside) return;
    for (int letter = 0; letter < 7; letter++) for (int shift = 1; shift >= -1; shift--) {
        agar_name n = {(int8_t)letter, (int8_t)shift};
        if (agar_pitch_class(n) != pc || (shift && strchr(shift > 0 ? "EB" : "CF", "CDEFGAB"[letter]))) continue;
        int cost = abs(shift) * 4 - (n.letter == chosen.letter);
        for (int i = 0; i < x->count; i++) for (int k = 0; k < x->event[i].keys; k++) cost += 4 * abs(agar_above(n, b->tone[i][k].up, b->tone[i][k].letters).shift);
        if (cost < least) { least = cost; b->home.root = n; }
    }
}

static void put_names(builder *b) {
    agar_example *x = b->x;
    for (int i = 0; i < x->count; i++) {
        agar_event *e = &x->event[i];
        for (int k = 0; k < e->keys; k++) {
            tone t = b->tone[i][k];
            agar_name n = agar_above(b->home.root, t.up, t.letters);
            int pc = agar_pitch_class(n);
            agar_spell(n, x->note[pc]);
            for (int exact = 1; exact >= 0; exact--) for (int s = 0; s < COUNT(STEPS) - 1; s++)
                if (STEPS[s].up == mod(t.up, 12) && (!exact || STEPS[s].letters == mod(t.letters, 7)) && !x->part[pc][0]) snprintf(x->part[pc], sizeof x->part[pc], "%s", STEPS[s].name);
        }
        const agar_chord *c = &b->chord[i];
        if (!c->count) continue;
        agar_chord again = *c;  // with the name the root has now
        if (!b->fixed) again.root = agar_above(b->home.root, c->up, mod(c->root.letter - b->key.root.letter, 7));
        char root[5];
        agar_spell(again.root, root);
        const char *suffix = c->name + 1;
        while (*suffix == '#' || *suffix == 'b') suffix++;
        snprintf(e->name, sizeof e->name, "%.4s%.5s", root, suffix);
        snprintf(e->numeral, sizeof e->numeral, "%s", c->numeral);
    }
}

// The nearest place to the middle where all of it fits. Move goes on to the next nearest.
static bool put_on_grid(builder *b, int place) {
    agar_example *x = b->x;
    int low = 0, high = 0, left = 0, right = 0, spots[LEARN_KEYS], away[LEARN_KEYS], n = 0;
    for (int i = 0; i < x->count; i++) for (int k = 0; k < x->event[i].keys; k++) {
        spot s = b->tone[i][k].at;
        if (s.row < low) low = s.row;
        if (s.row > high) high = s.row;
        if (s.col < left) left = s.col;
        if (s.col > right) right = s.col;
    }
    for (int key = 0; key < LEARN_KEYS; key++) {
        int row = key / 16, col = key % 16, pc = mod(30 + 5 * (7 - row) + col, 12);
        if (pc != agar_pitch_class(b->home.root) || row - high < 0 || row - low > 5 || col + left < 0 || col + right > 15) continue;
        int far_ = abs(2 * col + left + right - 14) + 3 * abs(row - 3 - (high > 2)), i = n++;
        for (; i > 0 && away[i - 1] > far_; i--) { away[i] = away[i - 1]; spots[i] = spots[i - 1]; }
        away[i] = far_;
        spots[i] = key;
    }
    if (!n) return false;
    int from = spots[place % n];
    for (int i = 0; i < x->count; i++) for (int k = 0; k < x->event[i].keys; k++)
        x->event[i].key[k] = (uint8_t)(from - 16 * b->tone[i][k].at.row + b->tone[i][k].at.col);
    return true;
}

static void begin(builder *b, const agar_song *s, int from, agar_example *x) {
    memset(b, 0, sizeof *b);
    memset(x, 0, sizeof *x);
    b->x = x;
    b->key = agar_key_of(s, s->cur);
    b->maj = b->key.minor ? agar_relative(b->key) : b->key;
    b->min = b->key.minor ? b->key : agar_relative(b->key);
    b->home = b->key;
    if (from == MAJ) b->home = b->maj;
    if (from == MIN) b->home = b->min;
    if (from == NEXT) b->home = (agar_home_key){agar_best_name(mod(agar_pitch_class(b->maj.root) + 7, 12), false), false};
    if (from == HERE) b->home.minor = false;  // numerals count from the chosen root as in major
    if (from == DARK) { b->home.minor = true; if (abs(agar_accidentals(b->home)) > 6) b->home.root = agar_best_name(agar_pitch_class(b->home.root), true); }
    b->fixed = from != HERE;
    x->root = agar_pitch_class(b->home.root);
    x->scale = -1;
}

static bool build(builder *b, const agar_song *s, const part *p, agar_example *x) {
    begin(b, s, p->from, x);
    bool fine = false;
    x->kind = SHOWN_NOTES;
    switch (p->kind) {
        case NOTES: fine = build_notes(b, p->what); if (b->fixed && p->what[0] == '@') x->root = agar_pitch_class(b->key.root); break;
        case SCALE: fine = build_scale(b, p->what, s->place, 0); break;
        case CHORDS: x->kind = SHOWN_CHORDS; fine = build_chords(b, p->what); break;
        case OVER: {
            fine = build_chords(b, p->what);
            int chord = x->count;
            if (!fine || !put_on_grid(b, s->place)) return false;
            float from = b->at;
            fine = build_scale(b, strchr(p->what, '|') + 2, s->place, 1);
            for (int i = 0; i < chord; i++) x->event[i].length = b->at - from;
            break;
        }
        case RHYTHM: return build_rhythm(b, p->what);
        case SIGNS: fine = build_signs(b, p->what); break;
        default: fine = build_circle(b); break;
    }
    if (!fine || !x->count) return false;
    if (!b->fixed) name_root(b);
    put_names(b);
    if (p->kind == SIGNS || p->kind == CIRCLE || p->what[0] == '@') memset(x->part, 0, sizeof x->part);  // not about one root
    if (!b->on_grid && !put_on_grid(b, s->place)) return false;
    x->length = b->at;
    return true;
}

bool agar_page_example(const agar_song *s, int page, int example, agar_example *out) {
    const part *p = part_at(s, page, example);
    builder b;
    return p && build(&b, s, p, out);
}

// ---------------------------------------------------------------- the words

typedef struct { char *out; int size, at; } writer;
static void put(writer *w, const char *text) {
    int n = snprintf(w->out + w->at, (size_t)(w->size - w->at), "%s", text);
    w->at = w->at + n < w->size ? w->at + n : w->size - 1;
}
static void put_spelled(writer *w, agar_name n) {  // odd names come with the everyday one
    char a[5], b[12];
    agar_spell(n, a);
    bool odd = abs(n.shift) > 1 || (n.shift > 0 && strchr("EB", a[0])) || (n.shift < 0 && strchr("CF", a[0]));
    snprintf(b, sizeof b, odd ? "%s (%s)" : "%s", a, AGAR_NOTE_NAMES[agar_pitch_class(n)]);
    put(w, b);
}

static bool fill(writer *w, const builder *b, const char *word, int length) {
    char name[24], list[48];
    agar_home_key sharp = signed_key(b, true), flat = signed_key(b, false);
    snprintf(name, sizeof name, "%.*s", length, word);
    if (name[0] == '=') {
        int i = step_called(name + 1, (int)strlen(name + 1));
        if (i < 0) return false;
        agar_shape(STEPS[i].up, list);
        put(w, list);
        return true;
    }
    int step = step_called(name, (int)strlen(name));
    if (step >= 0) { put_spelled(w, agar_above(b->home.root, STEPS[step].up, STEPS[step].letters)); return true; }
    const agar_home_key *k = !strncmp(name, "maj", 3) ? &b->maj : !strncmp(name, "min", 3) ? &b->min : !strncmp(name, "own", 3) ? &b->home : NULL;
    if (k && name[3] == ':') {
        agar_chord c;
        const char *end = read_numeral(*k, name + 4, &c);
        if (!end) return false;
        put(w, c.name);
        return true;
    }
    if (k && name[3] >= '1' && name[3] <= '7') { put_spelled(w, agar_degree_name(*k, name[3] - '1')); return true; }
    if (k && !name[3]) { agar_key_name(*k, list); put(w, list); return true; }
    if (!strcmp(name, "key")) { agar_key_name(b->key, list); put(w, list); return true; }
    if (!strcmp(name, "next")) {
        agar_key_name((agar_home_key){agar_best_name(mod(agar_pitch_class(b->maj.root) + 7, 12), false), false}, list);
        put(w, list);
        return true;
    }
    if (!strcmp(name, "sig")) {
        int n = agar_accidentals(b->key);
        if (!n) { put(w, "no sharps or flats"); return true; }
        char few[24];
        snprintf(few, sizeof few, "%d %s%s: ", abs(n), n > 0 ? "sharp" : "flat", abs(n) > 1 ? "s" : "");
        put(w, few);
        list_signs(n, list, sizeof list);
        put(w, list);
        return true;
    }
    if (!strcmp(name, "s.list") || !strcmp(name, "f.list")) { list_signs(agar_accidentals(name[0] == 's' ? sharp : flat), list, sizeof list); put(w, list); return true; }
    if (!strcmp(name, "s.last")) { put_spelled(w, sign(true, agar_accidentals(sharp) - 1)); return true; }
    if (!strcmp(name, "s.key") || !strcmp(name, "f.key")) { agar_key_name(name[0] == 's' ? sharp : flat, list); put(w, list); return true; }
    if (!strcmp(name, "f.pick")) { put_spelled(w, sign(false, -agar_accidentals(flat) - 2)); return true; }
    return false;
}

static bool write_out(writer *w, const builder *b, const char *text) {
    bool fine = true;
    w->out[0] = 0;
    while (*text) {
        if (*text == '{') {
            int n = (int)strcspn(text, "}");
            fine &= fill(w, b, text + 1, n - 1);
            text += n + 1;
            continue;
        }
        char one[2] = {*text++, 0};
        put(w, one);
    }
    return fine;
}

bool agar_page_words(const agar_song *s, int page, int example, char title[48], char text[400]) {
    builder b;
    agar_example x;
    writer name = {title, 48, 0}, w = {text, 400, 0};
    if (example < 0) {
        begin(&b, s, HERE, &x);
        title[0] = 0;
        put(&name, page_at(page)->title);
        return write_out(&w, &b, page_at(page)->minor_text && b.key.minor ? page_at(page)->minor_text : page_at(page)->text);
    }
    const part *p = part_at(s, page, example);
    title[0] = text[0] = 0;
    if (!p) return false;
    bool fine = p->kind == RHYTHM ? (begin(&b, s, p->from, &x), true) : build(&b, s, p, &x);
    if (p->kind == SIGNS || p->kind == CIRCLE || (p->kind == NOTES && p->what[0] == '@')) begin(&b, s, p->from, &x);
    fine &= write_out(&name, &b, p->name) && write_out(&w, &b, p->text);
    if (p->from == HERE && p->kind != RHYTHM && (b.home.root.letter != b.key.root.letter) && strstr(p->text, "{R}")) {
        char here[5], usual[5], more[48];
        agar_spell(b.home.root, here);
        agar_spell(b.key.root, usual);
        snprintf(more, sizeof more, " %s is another name for %s.", here, usual);
        put(&w, more);
    }
    return fine;
}
