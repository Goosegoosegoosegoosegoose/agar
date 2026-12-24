// The exercises by ear. The answer is worked out from the notes that sound, with tables written down here once more, and then
// given on the grid. So a wrong name, a wrong place or a wrong note in core/ear.c is found.
//   gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined core/*.c tests/test_ear.c -lm -o /tmp/test_ear && /tmp/test_ear
#include "../core/agar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static double now_, tempo = 120;
static bool host;
static double beat;
typedef struct { double at, off; int note; } heard;
static heard got[4000];
static int count;
static uint32_t frame_;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x;
    if (cable || (b[0] & 15)) return;
    double at = now_ + f / 48000.;
    if (b[0] >> 4 == 9 && count < 4000) got[count++] = (heard){at, 1e9, b[1]};
    if (b[0] >> 4 == 8) for (int i = count - 1; i >= 0; i--) if (got[i].note == b[1] && got[i].off > 1e8) { got[i].off = at; break; }
}
#define S (&c->song)
#define L (&c->song.learn)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [%s, level %d | %s | %s]\n", __LINE__, #__VA_ARGS__, agar_subject(L->kind), L->level, c->song.title, c->song.detail); exit(1); } } while (0)
enum { KEYS = 124, NEXT = 114, SHOW = 120, LEVELS = 80 };
static void block(int frames) { agar_render(c, (uint32_t)frames, 48000, tempo, beat, host, emit, NULL); now_ += frames / 48000.; if (host) beat += frames * tempo / 60 / 48000; (void)frame_; }
static void seconds(double t) { for (double end = now_ + t; now_ < end;) block(256); }
static void reset(int root, int scale) { agar_free(c); agar_init(c); now_ = beat = 0; count = 0; host = false; T(0).v[AP_ROOT] = (int16_t)root; T(0).v[AP_SCALE] = (int16_t)scale; T(0).v[AP_SUSTAIN] = 100; for (int i = 1; i < 7; i++) T(i).v[AP_CHANNEL] = (int16_t)(i + 1); block(64); }
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); seconds(.05); key(k, 0); }
static void start(int kind, int level) { agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_HEAR, kind)); block(64); if (level > 1) tap(LEVELS + level - 1); CHECK(L->mode == LEARN_HEAR && L->kind == kind && L->level == level); }
static agar_cell seen[128]; static agar_song copy;
static void look(void) { c->dirty = true; block(64); agar_look(c, &copy); agar_show(c, &copy, seen); }
static void listen(void) { int before = 0; while (L->turn == TURN_LISTEN && before++ < 6000) block(256); CHECK(L->turn != TURN_LISTEN); }
static int mod(int a, int n) { return ((a % n) + n) % n; }

static int note_at(int k) { return 30 + 5 * (7 - k / 16) + k % 16 + 12 * S->keys_octave; }
static int key_of(int pc) { for (int tries = 0; tries < 400; tries++) { int k = rand() % 80; if (note_at(k) % 12 == pc) return k; } return -1; }  // any octave will do
static int field_of(const char *name) {  // the key of that answer, one of its several
    agar_field all[AGAR_FIELDS];
    int n = agar_ear_fields(S, all);
    for (int i = 0; i < n; i++) if (!strcmp(all[i].name, name)) return all[i].key + rand() % all[i].high * 16 + rand() % all[i].wide;
    printf("no answer called \"%s\"\n", name);
    exit(1);
}

// What sounded, as an answer. Up: half steps above the lowest note, as a set.
static unsigned up_set(int from, int to) { unsigned s = 0; int low = 999; for (int i = from; i < to; i++) low = got[i].note < low ? got[i].note : low; for (int i = from; i < to; i++) s |= 1u << (got[i].note - low); return s; }
static unsigned set_of(const char *steps) { unsigned s = 0; int up, used; while (sscanf(steps, "%d%n", &up, &used) == 1) { s |= 1u << up; steps += used; } return s; }
typedef struct { const char *name, *steps; } kind_of;
static const kind_of SCALES[] = {{"Major", "0 2 4 5 7 9 11 12"}, {"Minor", "0 2 3 5 7 8 10 12"}, {"Major pentatonic", "0 2 4 7 9 12"}, {"Minor pentatonic", "0 3 5 7 10 12"}, {"Blues", "0 3 5 6 7 10 12"}, {"Major blues", "0 2 3 4 7 9 12"}, {"Harmonic minor", "0 2 3 5 7 8 11 12"}, {"Harmonic major", "0 2 4 5 7 8 11 12"},
        {"Melodic minor", "0 2 3 5 7 9 11 12"}, {"Hungarian minor", "0 2 3 6 7 8 11 12"}, {"Phrygian dominant", "0 1 4 5 7 8 10 12"}, {"Double harmonic", "0 1 4 5 7 8 11 12"}, {"Whole tone", "0 2 4 6 8 10 12"}, {"Diminished", "0 2 3 5 6 8 9 11 12"}, {"Chromatic", "0 1 2 3 4 5 6 7 8 9 10 11 12"}, {"Hirajoshi", "0 2 3 7 8 12"}, {0}},
    MODES[] = {{"Lydian", "0 2 4 6 7 9 11 12"}, {"Major", "0 2 4 5 7 9 11 12"}, {"Mixolydian", "0 2 4 5 7 9 10 12"}, {"Dorian", "0 2 3 5 7 9 10 12"}, {"Minor", "0 2 3 5 7 8 10 12"}, {"Phrygian", "0 1 3 5 7 8 10 12"}, {"Locrian", "0 1 3 5 6 8 10 12"},
        {"Lydian dominant", "0 2 4 6 7 9 10 12"}, {"Harmonic major", "0 2 4 5 7 8 11 12"}, {"Phrygian dominant", "0 1 4 5 7 8 10 12"}, {"Melodic minor", "0 2 3 5 7 9 11 12"}, {"Harmonic minor", "0 2 3 5 7 8 11 12"}, {"Phrygian raised 6th", "0 1 3 5 7 9 10 12"}, {"Altered", "0 1 3 4 6 8 10 12"}, {0}},
    CHORDS[] = {{"Major", "0 4 7"}, {"Minor", "0 3 7"}, {"Diminished", "0 3 6"}, {"Augmented", "0 4 8"}, {"Dominant 7th", "0 4 7 10"}, {"Major 7th", "0 4 7 11"}, {"Minor 7th", "0 3 7 10"}, {"Half diminished", "0 3 6 10"}, {"Diminished 7th", "0 3 6 9"}, {"Minor major 7th", "0 3 7 11"},
        {"Sus2", "0 2 7"}, {"Sus4", "0 5 7"}, {"Major 6th", "0 4 7 9"}, {"Minor 6th", "0 3 7 9"}, {"Dominant 9th", "0 2 4 7 10"}, {"Minor 9th", "0 2 3 7 10"}, {0}};
static const char *const INTERVALS[13] = {"", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th", "Octave"};
// The chords of a key: how far above home, their notes, and those with a 7th
static const struct { const char *name; int up; const char *plain, *rich; } NUMERALS[2][14] = {
    {{"I", 0, "0 4 7", "0 4 7 11"}, {"ii", 2, "0 3 7", "0 3 7 10"}, {"iii", 4, "0 3 7", "0 3 7 10"}, {"IV", 5, "0 4 7", "0 4 7 11"}, {"V", 7, "0 4 7", "0 4 7 10"}, {"vi", 9, "0 3 7", "0 3 7 10"}, {"vii\u00B0", 11, "0 3 6", "0 3 6 10"},
     {"I7", 0, "0 4 7 10", "0 4 7 10"}, {"II7", 2, "0 4 7 10", "0 4 7 10"}, {"III7", 4, "0 4 7 10", "0 4 7 10"}, {"iv", 5, "0 3 7", "0 3 7 10"}, {"v", 7, "0 3 7", "0 3 7 10"}, {"bVI", 8, "0 4 7", "0 4 7 11"}, {"bVII", 10, "0 4 7", "0 4 7 10"}},
    {{"i", 0, "0 3 7", "0 3 7 10"}, {"ii\u00B0", 2, "0 3 6", "0 3 6 10"}, {"III", 3, "0 4 7", "0 4 7 11"}, {"iv", 5, "0 3 7", "0 3 7 10"}, {"V", 7, "0 4 7", "0 4 7 10"}, {"VI", 8, "0 4 7", "0 4 7 11"}, {"VII", 10, "0 4 7", "0 4 7 10"},
     {"I", 0, "0 4 7", "0 4 7 10"}, {"bII", 1, "0 4 7", "0 4 7 11"}, {"IV", 5, "0 4 7", "0 4 7 10"}, {"v", 7, "0 3 7", "0 3 7 10"}, {"vii\u00B0", 11, "0 3 6", "0 3 6 9"}, {"", 99, "", ""}, {"", 99, "", ""}}};

static int moments(int from, double at[256]) { int n = 0; for (int i = from; i < count; i++) if (!n || got[i].at - at[n - 1] > .01) at[n++] = got[i].at; return n; }  // how many different times
static int lowest_at(int from, double at) { int low = 999; for (int i = from; i < count; i++) if (fabs(got[i].at - at) < .01 && got[i].note < low) low = got[i].note; return low; }
static unsigned above(int from, double at, int low) { unsigned s = 0; for (int i = from; i < count; i++) if (fabs(got[i].at - at) < .01) s |= 1u << mod(got[i].note - low, 12); return s; }  // which half steps, inside an octave
static const char *which(const kind_of *list, unsigned s) { for (; list->name; list++) if (set_of(list->steps) == s) return list->name; return NULL; }

// The keys that answer it. Uses only what was heard since the note number from.
static int answer(int from, int keys[8]) {
    int kind = L->kind, level = L->level, root = T(0).v[AP_ROOT], minor = T(0).v[AP_SCALE] == 2;
    static double at[256];
    int n = moments(from, at);
    if (kind == ABOUT_NOTES) {
        static const int MANY[] = {1, 1, 1, 2, 3, 1, 2, 4, 5, 3, 6, 8};
        CHECK(count - from == MANY[level - 1] + 1 && got[from].note % 12 == root);
        for (int i = from + 1; i < count; i++) {
            int up = got[i].note - got[from].note; CHECK(abs(up) <= 14 && got[i].note != got[i - 1].note && (level > 2 || up > 0)); if (level != 6 && level != 7 && level != 10) CHECK(agar_scale(&T(0)) >> got[i].note % 12 & 1); if (level == 1) CHECK(up == 12 || up == 7 || up == 3 + !minor);
            if (MANY[level - 1] > 2 && i > from + 1) CHECK(abs(got[i].note - got[i - 1].note) <= 8);  // a tune, not a jumble
            keys[i - from - 1] = key_of(got[i].note % 12);
        }
        return count - from - 1;
    }
    if (kind == ABOUT_INTERVALS) {
        int parts = level == 10 ? 3 : level > 7 ? 2 : 1; CHECK(count - from == parts + 1 && (level == 5 ? n == 1 : level == 7 || n == parts + 1));
        for (int i = 0; i < parts; i++) { int up = got[from + i + 1].note - got[from + i].note; CHECK(up); if (level < 4 || level == 6 || level == 8) CHECK(up > 0); up = abs(up); if (level == 6) { CHECK(up > 12); up -= 12; } CHECK(up <= 12); keys[i] = field_of(INTERVALS[up]); }
        return parts;
    }
    if (kind == ABOUT_SCALES) {
        unsigned s; int heard_ = count - from;
        if (level > 6) { int low = 999, order = 0; for (int i = from; i < count; i++) low = got[i].note < low ? got[i].note : low; s = 1 << 12; for (int i = from; i < count; i++) s |= 1u << mod(got[i].note - low, 12); CHECK(mod(got[count - 1].note - low, 12) == 0); for (int i = from + 3; i < count; i++) order += got[i].note - got[i - 1].note > 0 ? 1 : -1; CHECK(abs(order) < heard_ - 3); }
        else { s = up_set(from, count); for (int i = 1; i < heard_; i++) CHECK(level == 5 || (level < 5 && i > heard_ / 2) ? got[from + i].note < got[from + i - 1].note : got[from + i].note > got[from + i - 1].note); }
        const char *name = which(SCALES, s); CHECK(name); keys[0] = field_of(name); return 1;
    }
    if (kind == ABOUT_CHORDS) {
        int parts = level == 12 ? 3 : level == 11 ? 2 : 1; if (level < 6) CHECK(2 * (n - 1) == count - from); else CHECK(n == parts);
        for (int i = 0; i < parts; i++) {
            double when = at[level < 6 ? n - 1 : i]; int low = lowest_at(from, when); unsigned s = above(from, when, low); const char *name = NULL; char full[40];
            if (level == 8 || level == 9) {
                static const char *const LOW[4] = {"root", "3rd", "5th", "7th"}; static const int ONLY[4] = {0, 1, 4, 6};
                for (int q = 0; q < 4; q++) { int up, used, k = 0; for (const char *p = CHORDS[ONLY[q]].steps; sscanf(p, "%d%n", &up, &used) == 1; p += used, k++) { unsigned want = set_of(CHORDS[ONLY[q]].steps), t = 0; for (int b = 0; b < 12; b++) if (want >> b & 1) t |= 1u << mod(b - up, 12); if (t == s) { CHECK(!name); snprintf(full, sizeof full, "%s, %s lowest", CHORDS[ONLY[q]].name, LOW[k]); name = full; } } }
            } else if (level == 7) { for (int q = 0; q < 10; q++) for (int b = 0; b < 12; b++) { unsigned want = set_of(CHORDS[q].steps), t = 0; for (int k = 0; k < 12; k++) if (want >> k & 1) t |= 1u << mod(k - b, 12); if (t == s) { CHECK(!name || name == CHORDS[q].name); name = CHORDS[q].name; } } }
            else name = which(CHORDS, s);
            CHECK(name); keys[i] = field_of(name);
        }
        return parts;
    }
    if (kind == ABOUT_PROGRESSIONS) {
        static const int MANY[] = {1, 1, 2, 3, 4, 3, 1, 2, 3, 4}; CHECK(n == MANY[level - 1] + 1);
        for (int i = 0; i < n; i++) {
            int low = lowest_at(from, at[i]), found = -1; unsigned s = above(from, at[i], low);
            for (int q = 0; q < 14; q++) if (NUMERALS[minor][q].up == mod(low - root, 12) && set_of(level == 6 || level == 10 ? NUMERALS[minor][q].rich : NUMERALS[minor][q].plain) == s) found = q;
            CHECK(found >= 0 && (i || !found)); if (level < 7) CHECK(found < 7); if (i) keys[i - 1] = field_of(NUMERALS[minor][found].name);
        }
        return n - 1;
    }
    if (kind == ABOUT_SOLOS) {
        int low = 999, drones = 0; double begin[4]; for (int i = from; i < count; i++) low = got[i].note < low ? got[i].note : low; if (level == 6) CHECK(low == got[from].note);
        for (int i = from; i < count; i++) if (level != 6 && got[i].note == low && drones < 4) begin[drones++] = got[i].at; CHECK(drones == (level == 6 ? 0 : level == 8 ? 2 : 1));
        unsigned s[2] = {1 << 12, 1 << 12}; for (int i = from; i < count; i++) s[drones == 2 && got[i].at > begin[1] - .01] |= 1u << mod(got[i].note - low, 12);
        int parts = level == 8 ? 2 : 1; for (int i = 0; i < parts; i++) { const char *name = which(MODES, s[i]); CHECK(name); keys[i] = field_of(name); }
        return parts;
    }
    if (kind == ABOUT_KEYS) {
        if (level > 5) {  // every V7 leads to a home
            int parts = 0, homes[8]; for (int i = 0; i + 1 < n; i++) { int low = lowest_at(from, at[i]); if (above(from, at[i], low) != set_of("0 4 7 10")) continue; int home = mod(low + 5, 12), next = lowest_at(from, at[i + 1]); CHECK(next % 12 == home); unsigned s = above(from, at[i + 1], next); CHECK(s == set_of("0 4 7") || s == set_of("0 3 7")); if (!parts || homes[parts - 1] != home) homes[parts++] = home; }
            CHECK(parts == (level == 8 ? 3 : 2)); for (int i = 0; i < parts; i++) keys[i] = key_of(homes[i]); return parts;
        }
        int home, bass = lowest_at(from, at[n - 1]), last = got[count - 1].note; unsigned pcs = 0; for (int i = from; i < count; i++) pcs |= 1u << got[i].note % 12;
        home = level == 1 ? bass % 12 : level == 2 ? last % 12 : level % 2 ? (bass + 5) % 12 : agar_pitch_class(L->wanted);
        bool small = pcs >> (home + 3) % 12 & 1, big = pcs >> (home + 4) % 12 & 1; CHECK(level == 3 || small != big);
        if (level > 2) { CHECK(home == agar_pitch_class(L->wanted) && last % 12 != home); keys[0] = key_of(home); return 1; }
        keys[0] = field_of(small ? "Minor" : "Major"); return 1;
    }
    // A rhythm: which row has a hit wherever the high note sounds?
    int high = 0; double first = 1e9; for (int i = from; i < count; i++) if (got[i].note > high) high = got[i].note;
    for (int i = from; i < count; i++) if (got[i].note < high && got[i].at < first) first = got[i].at;  // the low note is the first beat
    int steps = L->row_steps, found = -1, fit = 0; CHECK(steps == (level == 1 ? 8 : level == 5 ? 12 : level < 7 ? 16 : steps == 10 ? 10 : 14)); unsigned hits = 0; double step = 2. * 120 / tempo / steps;
    for (int i = from; i < count; i++) if (got[i].note == high) { double k = (got[i].at - first) / step; CHECK(fabs(k - round(k)) < .02); if (lround(k) < steps) hits |= 1u << lround(k); else CHECK(hits >> (lround(k) - steps) & 1); }
    look(); for (int r = 0; r < 4; r++) { unsigned lit = 0; int each = 16 / steps; for (int k = 0; k < steps; k++) if (seen[r * 16 + k * each].color % 8 > 1) lit |= 1u << k; if (lit == hits) { found = r; fit++; } for (int k = each * steps; k < 16; k++) CHECK(!seen[r * 16 + k].color); if (level == 6 || level == 8) CHECK(abs(__builtin_popcount(lit ^ hits)) <= 4); }
    CHECK(fit == 1); keys[0] = found * 16 + rand() % (16 / steps * steps); return 1;
}

static bool is_right(int k, const int *keys) {  // is this key as good as the one that was meant?
    if (!agar_ear_chooses(L)) return note_at(k) % 12 == note_at(keys[0]) % 12;
    agar_field all[AGAR_FIELDS]; int n = agar_ear_fields(S, all);
    for (int i = 0; i < n; i++) { bool in[2]; int q[2] = {k, keys[0]}; for (int j = 0; j < 2; j++) in[j] = q[j] / 16 >= all[i].key / 16 && q[j] / 16 < all[i].key / 16 + all[i].high && q[j] % 16 >= all[i].key % 16 && q[j] % 16 < all[i].key % 16 + all[i].wide; if (in[0] && in[1]) return true; }
    return false;
}

static void ask(int kind, int level, int root, int scale) {
    reset(root, scale); agar_pattern was = S->p; start(kind, level);
    int asked[16] = {0}, other = 0, before = -1;
    for (int i = 0; i < 26; i++) {
        listen(); if (i) count = 0; else { count = 0; tap(EAR_AGAIN + rand() % 4); CHECK(L->turn == TURN_LISTEN); listen(); }  // from the start: Again gives the same question
        if (i) { tap(EAR_AGAIN); listen(); }
        int keys[8] = {0}, n = answer(0, keys), heard_ = count, first[2000]; CHECK(n == L->count); for (int k = 0; k < count && k < 2000; k++) first[k] = got[k].note;
        asked[L->answer[0]]++; other += L->answer[0] != before; before = L->answer[0];
        // Nothing gives it away: no field is brighter than another one, and no key lights up while it sounds
        count = 0; tap(EAR_AGAIN); double brightest = 0, least = 99; for (int q = 0; q < 6; q++) { seconds(.1); look(); int white = 0; for (int k = 0; k < 80; k++) { if (kind != ABOUT_NOTES && agar_ear_chooses(L) && kind != ABOUT_RHYTHM && seen[k].color) { brightest = fmax(brightest, seen[k].color % 8); least = fmin(least, seen[k].color % 8); } white += seen[k].color == 7; } if (kind != ABOUT_RHYTHM) CHECK(white == (kind == ABOUT_NOTES)); } if (brightest) CHECK(brightest == least);
        listen(); if (kind != ABOUT_RHYTHM) { CHECK(count == heard_); for (int k = 0; k < count && k < 2000; k++) CHECK(got[k].note == first[k]); }
        int streak = L->streak, thing = c->practice.ear_thing[0], wrong = c->practice.memory.item[thing].wrong;
        bool lose = i % 4 == 3;
        if (lose) {  // twice wrong: it tells
            for (int again = 0; again < 2; again++) {
                int k = 0; look(); do k = rand() % 80; while (is_right(k, keys) || (kind == ABOUT_RHYTHM && !seen[k].color) || (agar_ear_chooses(L) && (!seen[k].color || (kind == ABOUT_RHYTHM && k > 63)))); count = 0; tap(k); if (n > 1 && !L->done && L->turn != TURN_WRONG) CHECK(false);
                CHECK(L->turn == TURN_WRONG && !L->streak && L->shown == (again == 1) && c->practice.memory.item[thing].wrong == wrong + 1);
                look(); if (agar_ear_chooses(L)) { bool red = false; for (int q = 0; q < 5; q++) { look(); for (int x = kind == ABOUT_RHYTHM ? k / 16 * 16 : k; x <= (kind == ABOUT_RHYTHM ? k / 16 * 16 + 15 : k); x++) red |= seen[x].color == 8 + 7; block(1024); } CHECK(red); }
                double end = now_ + 40; while (now_ < end && (L->turn == TURN_WRONG ? c->practice.cue_at < c->practice.cues || c->practice.then : L->turn == TURN_LISTEN)) block(256); if (kind != ABOUT_RHYTHM && agar_ear_chooses(L)) CHECK(count > heard_ && got[count - 1].note == first[heard_ - 1]);  // yours, and then the question
                agar_words w; agar_practice_words(S, &w); if (again) CHECK(!strncmp(w.tell, "It is ", 6));
            }
            if (agar_ear_chooses(L)) { bool blink[2] = {false}; for (int q = 0; q < 20; q++) { seconds(.05); look(); int x = keys[0]; if (kind == ABOUT_RHYTHM) for (x = x / 16 * 16; seen[x].color % 8 < 2; x++) {} blink[seen[x].color == 7] = true; } CHECK(blink[0] && blink[1]); } else CHECK(L->blink != NO_KEY && L->blink < 80 && note_at(L->blink) % 12 == note_at(keys[0]) % 12);
        }
        for (int k = 0; k < n; k++) { CHECK(L->done == k && (k || lose || !L->shown)); count = 0; tap(keys[k]); if (!agar_ear_chooses(L)) CHECK(count); else CHECK(!count || kind == ABOUT_RHYTHM); }  // fields make no sound of their own
        CHECK(L->turn == TURN_RIGHT && L->streak == (lose ? 0 : streak + 1)); look(); if (agar_ear_chooses(L) && kind != ABOUT_RHYTHM) CHECK(seen[keys[n - 1]].color == 7);
        agar_words w; agar_practice_words(S, &w); CHECK(!strncmp(w.tell, "Yes, ", 5) && strlen(w.tell) < 150 && strlen(w.facts) < 150);
        if (L->fresh && level < agar_levels(LEARN_HEAR, kind)) { CHECK(L->level == level && strstr(w.facts, "now")); seconds(3); CHECK(L->level == level + 1 && !L->fresh && L->turn != TURN_RIGHT); tap(LEVELS + level - 1); CHECK(L->level == level); before = -1; }  // stay on this one
        else { tap(keys[0]); CHECK(L->turn == TURN_RIGHT); seconds(L->fresh ? 3 : 1.5); }
        CHECK(L->mode == LEARN_HEAR);
    }
    int kinds = 0; for (int i = 0; i < 16; i++) kinds += asked[i] > 0; CHECK(kinds >= 2 && other > 8);
    agar_do(&c->from_screen, AGAR_DO_LEARN, 0); block(64); seconds(3); CHECK(!c->voice_count && !memcmp(&was, &S->p, sizeof was));
}

static void one_right(void) { listen(); count = 0; tap(EAR_AGAIN); listen(); int keys[8], n = answer(0, keys); for (int k = 0; k < n; k++) tap(keys[k]); CHECK(L->turn == TURN_RIGHT); }
static void levels(void) {  // two right ones in a row bring the next level. After the first mistake it takes five. All of it is remembered
    for (int kind = 0; kind < AGAR_SUBJECTS; kind++) {
        reset(9, 2); start(kind, 1); int most = agar_levels(LEARN_HEAR, kind), all = 0; CHECK(most >= 8 && most <= AGAR_LEVELS);
        for (int level = 1; level <= most; level++) {
            int wanted = 2;
            if (level > 3) { wanted = 5; if (level == 4) { one_right(); seconds(3); tap(SHOW); CHECK(L->left == 5); tap(NEXT); all = 0; } }
            for (int i = 0; i < wanted; i++) {
                CHECK(L->level == level && L->reached == level && L->left == wanted - i); agar_words w; agar_practice_words(S, &w); char want[40]; snprintf(want, sizeof want, "%d more for level %d", wanted - i, level + 1); if (level < most) CHECK(strstr(w.facts, want));
                one_right(); all++; if (i < wanted - 1) CHECK(!L->fresh); else CHECK(L->fresh); agar_practice_words(S, &w); CHECK(!strncmp(w.tell, "Yes, ", 5)); seconds(3);
            }
        }
        CHECK(L->level == most && L->reached == most + 1); agar_memory m; agar_memory_read(c, &m); CHECK(agar_progress(&m, TO_HEAR, kind) == 100 && m.rank[0][kind].best >= all && m.rank[0][kind].slipped);
        static char text[1 << 14]; int length = agar_memory_save(c, text, sizeof text); CHECK(length > 0);
        reset(9, 2); CHECK(agar_memory_load(c, text, length)); block(64); start(kind, most); CHECK(L->reached == most + 1 && L->left == 5); look(); int bright = 0; agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_LIST, 0)); look(); for (int x = 0; x < 2; x++) bright += seen[64 + kind * 2 + x].color % 8; CHECK(bright == 14);  // both keys of it are as bright as they get
    }
}

int main(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 11);
    c = calloc(1, sizeof *c);
    agar_init(c);
    int asked = 0;
    for (int kind = 0; kind < AGAR_SUBJECTS; kind++) for (int level = 1; level <= agar_levels(LEARN_HEAR, kind); level++) for (int i = 0; i < 2; i++) { tempo = i ? 90 : 120; ask(kind, level, rand() % 12, 1 + i); asked += 26; }
    tempo = 120;
    levels();
    // Show me tells it and counts as a miss, Next brings another one, and the level is a setting like any other: with a card
    reset(0, 1); start(ABOUT_INTERVALS, 1); listen(); int thing = c->practice.ear_thing[0]; tap(SHOW); CHECK(L->shown && L->turn == TURN_WRONG && c->practice.memory.item[thing].wrong == 1); tap(NEXT); CHECK(!L->shown && L->turn == TURN_LISTEN);
    tap(LEVELS + 2); agar_head h; block(64); agar_headline(c, S, &h); CHECK(h.kind == AGAR_CHANGED && !strcmp(h.what, "Level 1 \xE2\x86\x92 3")); tap(LEVELS + 2); agar_headline(c, S, &h); CHECK(h.kind == AGAR_ALREADY && strstr(h.what, "already 3"));
    seconds(1); tap(LEVELS + 10); block(64); agar_headline(c, S, &h); CHECK(h.kind == AGAR_CANT);  // there are 10 levels, this would be the 11th
    // While the music plays it says so, and the pads of an instrument don't show the answer
    host = true; tap(NEXT); listen(); agar_words w; agar_practice_words(S, &w); CHECK(strstr(w.tell, "Stop the music")); host = false; block(64);
    agar_pad_colors a, b; static agar_cell plain[128]; tap(NEXT); listen(); agar_look(c, &copy); agar_view(c, &copy, plain); agar_pads_want(c, &copy, plain, &a); tap(EAR_AGAIN); seconds(.3); CHECK(c->voice_count); agar_look(c, &copy); agar_view(c, &copy, plain); agar_pads_want(c, &copy, plain, &b); CHECK(!b.exact && !memcmp(a.note, b.note, sizeof a.note));
    // With drums on the chosen track it plays on one that has a pitch, in the key of the chosen one
    reset(2, 1); T(0).v[AP_CHANNEL] = 10; T(1).v[AP_CHANNEL] = 10; T(2).v[AP_CHANNEL] = 1; start(ABOUT_NOTES, 1); CHECK(c->practice.ear_track == 2); listen(); CHECK(count == 2 && got[0].note % 12 == 2);
    for (int i = 0; i < 7; i++) T(i).v[AP_CHANNEL] = 10; start(ABOUT_NOTES, 1); CHECK(c->practice.ear_track == 0);
    printf("ear: all checks pass. %d questions answered by listening\n", asked);
    agar_free(c); free(c);
    return 0;
}
