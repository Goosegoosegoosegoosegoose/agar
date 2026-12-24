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
static const struct { const char *name, *steps; } SCALES[] = {{"Major", "0 2 4 5 7 9 11 12"}, {"Minor", "0 2 3 5 7 8 10 12"}, {"Major pentatonic", "0 2 4 7 9 12"}, {"Minor pentatonic", "0 3 5 7 10 12"}, {"Blues", "0 3 5 6 7 10 12"}, {"Harmonic minor", "0 2 3 5 7 8 11 12"}, {"Whole tone", "0 2 4 6 8 10 12"}, {"Chromatic", "0 1 2 3 4 5 6 7 8 9 10 11 12"}},
    MODES[] = {{"Lydian", "0 2 4 6 7 9 11 12"}, {"Major", "0 2 4 5 7 9 11 12"}, {"Mixolydian", "0 2 4 5 7 9 10 12"}, {"Dorian", "0 2 3 5 7 9 10 12"}, {"Minor", "0 2 3 5 7 8 10 12"}, {"Phrygian", "0 1 3 5 7 8 10 12"}, {"Locrian", "0 1 3 5 6 8 10 12"}},
    CHORDS[] = {{"Major", "0 4 7"}, {"Minor", "0 3 7"}, {"Diminished", "0 3 6"}, {"Augmented", "0 4 8"}, {"Dominant 7th", "0 4 7 10"}, {"Major 7th", "0 4 7 11"}, {"Minor 7th", "0 3 7 10"}, {"Half diminished", "0 3 6 10"}};
static const char *const INTERVALS[13] = {"", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th", "Octave"};
static const char *const NUMERALS[2][7] = {{"I", "ii", "iii", "IV", "V", "vi", ""}, {"i", "", "III", "iv", "V", "VI", "VII"}};
static const int UP[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};

static int moments(int from, double at[64]) { int n = 0; for (int i = from; i < count; i++) if (!n || got[i].at - at[n - 1] > .01) at[n++] = got[i].at; return n; }  // how many different times

// The keys that answer it. Uses only what was heard since the note number from.
static int answer(int from, int keys[4]) {
    static char name[32];
    int kind = L->kind, level = L->level, root = T(0).v[AP_ROOT], minor = T(0).v[AP_SCALE] == 2;
    double at[64];
    if (kind == ABOUT_NOTES) {
        CHECK(count - from == (level == 6 ? 3 : 2) && got[from].note % 12 == root);
        for (int i = from + 1; i < count; i++) { int up = got[i].note - got[from].note; CHECK(up && abs(up) <= 12 && (level > 3 || up > 0)); if (level < 5) CHECK(agar_scale(&T(0)) >> got[i].note % 12 & 1); if (level == 1) CHECK(up == 12 || up == 7 || up == 3 + !minor); keys[i - from - 1] = key_of(got[i].note % 12); }
        return count - from - 1;
    }
    if (kind == ABOUT_INTERVALS) {
        CHECK(count - from == 2); int up = got[from + 1].note - got[from].note; CHECK(moments(from, at) == (level == 7 ? 1 : 2) && abs(up) <= 12 && up); if (level < 6) CHECK(up > 0);
        keys[0] = field_of(INTERVALS[abs(up)]); return 1;
    }
    if (kind == ABOUT_SCALES) {
        unsigned s = up_set(from, count); int found = -1; for (int i = 0; i < 8; i++) if (set_of(SCALES[i].steps) == s) found = i; CHECK(found >= 0);
        int n = count - from; CHECK(n % 2); for (int i = 1; i < n; i++) CHECK(i <= n / 2 ? got[from + i].note > got[from + i - 1].note : got[from + i].note < got[from + i - 1].note);  // up, then down
        keys[0] = field_of(SCALES[found].name); return 1;
    }
    if (kind == ABOUT_CHORDS) {
        double last = got[count - 1].at; int first = count - 1; while (first > from && last - got[first - 1].at < .01) first--;  // the chord itself comes last
        unsigned s = up_set(first, count), pcs; int found = -1; CHECK(level == 5 ? first == from : first - from == count - first);
        for (int i = 0; i < 8; i++) for (int turn = 0; turn < 12; turn++) { unsigned want = set_of(CHORDS[i].steps), turned = 0; pcs = 0; for (int k = 0; k < 24; k++) if (s >> k & 1) pcs |= 1u << k % 12; for (int k = 0; k < 12; k++) if (want >> k & 1) turned |= 1u << (k + turn) % 12; if (turned == pcs && (level == 5 || !turn) && found < 0) found = i; }
        CHECK(found >= 0); keys[0] = field_of(CHORDS[found].name); return 1;
    }
    if (kind == ABOUT_PROGRESSIONS) {
        int n = moments(from, at); CHECK(n == (level < 4 ? 2 : level - 1));
        for (int i = 0; i < n; i++) { int bass = -1; for (int k = from; k < count; k++) if (fabs(got[k].at - at[i]) < .01 && (bass < 0 || got[k].note < bass)) bass = got[k].note; int up = mod(bass - root, 12), degree = -1; for (int k = 0; k < 7; k++) if (UP[minor][k] == up) degree = k; CHECK(degree >= 0 && (i || !degree)); if (i) keys[i - 1] = field_of(NUMERALS[minor][degree]);
            unsigned third = 0; for (int k = from; k < count; k++) if (fabs(got[k].at - at[i]) < .01) third |= 1u << mod(got[k].note - bass, 12); CHECK((third >> 3 & 1) != (third >> 4 & 1) && (third >> 4 & 1) == (NUMERALS[minor][degree][0] < 'a')); }  // capitals are major chords
        return n - 1;
    }
    if (kind == ABOUT_SOLOS) {
        int low = 0; for (int i = from; i < count; i++) if (got[i].note < got[from + low].note) low = i - from; int drone = got[from + low].note; unsigned s = 0; for (int i = from; i < count; i++) s |= 1u << mod(got[i].note - drone, 12); s |= 1u << 12; int found = -1;
        for (int i = 0; i < 7; i++) if (set_of(MODES[i].steps) == s) found = i; CHECK(found >= 0 && got[count - 1].note % 12 == drone % 12); keys[0] = field_of(MODES[found].name); return 1;
    }
    if (kind == ABOUT_KEYS) {
        int n = moments(from, at), home, bass = 999, last = 0; for (int i = from; i < count; i++) if (at[n - 1] - got[i].at < .01 && got[i].note < bass) bass = got[i].note;
        unsigned pcs = 0; for (int i = from; i < count; i++) pcs |= 1u << got[i].note % 12; last = got[count - 1].note;
        home = level == 1 ? bass % 12 : level == 2 ? last % 12 : level == 3 ? (bass + 5) % 12 : agar_pitch_class(L->wanted);
        bool small = pcs >> (home + 3) % 12 & 1, big = pcs >> (home + 4) % 12 & 1; CHECK(level == 3 || small != big);
        if (level > 2) { CHECK(home == agar_pitch_class(L->wanted) && last % 12 != home); keys[0] = key_of(home); return 1; }
        keys[0] = field_of(small ? "Minor" : "Major"); snprintf(name, sizeof name, "%d", home); return 1;
    }
    // A rhythm: which row has a hit wherever the high note sounds?
    int high = 0; double first = 1e9; for (int i = from; i < count; i++) if (got[i].note > high) high = got[i].note;
    for (int i = from; i < count; i++) if (got[i].note < high && got[i].at < first) first = got[i].at;  // the low note is the first beat
    int steps = level < 3 ? 8 : 16, found = -1, fit = 0; unsigned hits = 0; double step = 2. * 120 / tempo / steps;
    for (int i = from; i < count; i++) if (got[i].note == high) { double k = (got[i].at - first) / step; CHECK(fabs(k - round(k)) < .02); if (lround(k) < steps) hits |= 1u << lround(k); else CHECK(hits >> (lround(k) - steps) & 1); }
    look(); for (int r = 0; r < 4; r++) { unsigned lit = 0; int each = 16 / steps; for (int k = 0; k < steps; k++) if (seen[r * 16 + k * each].color % 8 > 1) lit |= 1u << k; if (lit == hits) { found = r; fit++; } }
    CHECK(fit == 1); keys[0] = found * 16 + rand() % 16; return 1;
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
        listen(); if (i) count = 0; else { count = 0; tap(EAR_AGAIN + rand() % 8); CHECK(L->turn == TURN_LISTEN); listen(); }  // from the start: Again gives the same question
        if (i) { tap(EAR_AGAIN); listen(); }
        int keys[4] = {0}, n = answer(0, keys), heard_ = count, first[2000]; CHECK(n == L->count); for (int k = 0; k < count && k < 2000; k++) first[k] = got[k].note;
        asked[L->answer[0]]++; other += L->answer[0] != before; before = L->answer[0];
        // Nothing gives it away: no field is brighter than another one, and no key lights up while it sounds
        count = 0; tap(EAR_AGAIN); double brightest = 0, least = 99; for (int q = 0; q < 6; q++) { seconds(.1); look(); int white = 0; for (int k = 0; k < 80; k++) { if (kind != ABOUT_NOTES && agar_ear_chooses(L) && kind != ABOUT_RHYTHM && seen[k].color) { brightest = fmax(brightest, seen[k].color % 8); least = fmin(least, seen[k].color % 8); } white += seen[k].color == 7; } if (kind != ABOUT_RHYTHM) CHECK(white == (kind == ABOUT_NOTES)); } if (brightest) CHECK(brightest == least);
        listen(); if (kind != ABOUT_RHYTHM) { CHECK(count == heard_); for (int k = 0; k < count && k < 2000; k++) CHECK(got[k].note == first[k]); }
        int streak = L->streak, thing = c->practice.ear_thing[0], wrong = c->practice.memory.item[thing].wrong;
        bool lose = i % 4 == 3;
        if (lose) {  // twice wrong: it tells
            for (int again = 0; again < 2; again++) {
                int k = 0; look(); do k = rand() % 80; while (is_right(k, keys) || (agar_ear_chooses(L) && (!seen[k].color || (kind == ABOUT_RHYTHM && k > 63)))); count = 0; tap(k); if (n > 1 && !L->done && L->turn != TURN_WRONG) CHECK(false);
                CHECK(L->turn == TURN_WRONG && !L->streak && L->shown == (again == 1) && c->practice.memory.item[thing].wrong == wrong + 1);
                look(); if (agar_ear_chooses(L)) { bool red = false; for (int q = 0; q < 5; q++) { look(); for (int x = kind == ABOUT_RHYTHM ? k / 16 * 16 : k; x <= (kind == ABOUT_RHYTHM ? k / 16 * 16 + 15 : k); x++) red |= seen[x].color == 8 + 7; block(1024); } CHECK(red); }
                double end = now_ + 14; while (now_ < end && (L->turn == TURN_WRONG ? c->practice.cue_at < c->practice.cues || c->practice.then : L->turn == TURN_LISTEN)) block(256); if (kind != ABOUT_RHYTHM && agar_ear_chooses(L)) CHECK(count > heard_ && got[count - 1].note == first[heard_ - 1]);  // yours, and then the question
                agar_words w; agar_practice_words(S, &w); if (again) CHECK(!strncmp(w.tell, "It is ", 6));
            }
            if (agar_ear_chooses(L)) { bool blink[2] = {false}; for (int q = 0; q < 20; q++) { seconds(.05); look(); int x = keys[0]; if (kind == ABOUT_RHYTHM) for (x = x / 16 * 16; seen[x].color % 8 < 2; x++) {} blink[seen[x].color == 7] = true; } CHECK(blink[0] && blink[1]); } else CHECK(L->blink != NO_KEY && L->blink < 80 && note_at(L->blink) % 12 == note_at(keys[0]) % 12);
        }
        for (int k = 0; k < n; k++) { CHECK(L->done == k); count = 0; tap(keys[k]); if (!agar_ear_chooses(L)) CHECK(count); else CHECK(!count || kind == ABOUT_RHYTHM); }  // fields make no sound of their own
        CHECK(L->turn == TURN_RIGHT && L->streak == (lose ? 0 : streak + 1)); look(); if (agar_ear_chooses(L) && kind != ABOUT_RHYTHM) CHECK(seen[keys[n - 1]].color == 7);
        agar_words w; agar_practice_words(S, &w); CHECK(!strncmp(w.tell, "Yes, ", 5) && strlen(w.tell) < 150 && strlen(w.facts) < 150);
        if (L->level != level) { CHECK(L->level == level + 1 && L->fresh && strstr(w.facts, "now")); tap(LEVELS + level - 1); CHECK(L->level == level); before = -1; }  // stay on this one
        else { tap(keys[0]); CHECK(L->turn == TURN_RIGHT); seconds(1.5); }
        CHECK(L->mode == LEARN_HEAR);
    }
    int kinds = 0; for (int i = 0; i < 16; i++) kinds += asked[i] > 0; CHECK(kinds >= 2 && other > 8);
    agar_do(&c->from_screen, AGAR_DO_LEARN, 0); block(64); seconds(3); CHECK(!c->voice_count && !memcmp(&was, &S->p, sizeof was));
}

static void levels(void) {  // five right ones in a row bring the next level, and it is remembered
    for (int kind = 0; kind < AGAR_SUBJECTS; kind++) {
        reset(9, 2); start(kind, 1); int most = agar_ear_levels(kind); CHECK(most >= 4 && most <= 7);
        for (int level = 1; level <= most; level++) for (int i = 0; i < 5; i++) {
            CHECK(L->level == level && L->reached == level); listen(); count = 0; tap(EAR_AGAIN); listen(); int keys[4], n = answer(0, keys); for (int k = 0; k < n; k++) tap(keys[k]); CHECK(L->turn == TURN_RIGHT); if (i < 4) CHECK(!L->fresh); else CHECK(L->fresh); seconds(3);
        }
        agar_words w; agar_practice_words(S, &w); CHECK(L->level == most && L->reached == most + 1); agar_memory m; agar_memory_read(c, &m); CHECK(agar_progress(&m, TO_HEAR, kind) == 100 && m.ear[kind].best >= 5 * most);
        static char text[1 << 14]; int length = agar_memory_save(c, text, sizeof text); CHECK(length > 0);
        reset(9, 2); CHECK(agar_memory_load(c, text, length)); block(64); start(kind, most); CHECK(L->reached == most + 1); look(); int bright = 0; agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_LIST, 0)); look(); for (int x = 0; x < 2; x++) bright += seen[64 + kind * 2 + x].color % 8; CHECK(bright == 14);  // both keys of it are as bright as they get
    }
}

int main(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 11);
    c = calloc(1, sizeof *c);
    agar_init(c);
    int asked = 0;
    for (int kind = 0; kind < AGAR_SUBJECTS; kind++) for (int level = 1; level <= agar_ear_levels(kind); level++) for (int i = 0; i < 2; i++) { tempo = i ? 90 : 120; ask(kind, level, rand() % 12, 1 + i); asked += 26; }
    tempo = 120;
    levels();
    // Show me tells it and counts as a miss, Next brings another one, and the level is a setting like any other: with a card
    reset(0, 1); start(ABOUT_INTERVALS, 1); listen(); int thing = c->practice.ear_thing[0]; tap(SHOW); CHECK(L->shown && L->turn == TURN_WRONG && c->practice.memory.item[thing].wrong == 1); tap(NEXT); CHECK(!L->shown && L->turn == TURN_LISTEN);
    tap(LEVELS + 2); agar_head h; block(64); agar_headline(c, S, &h); CHECK(h.kind == AGAR_CHANGED && !strcmp(h.what, "Level 1 \xE2\x86\x92 3")); tap(LEVELS + 2); agar_headline(c, S, &h); CHECK(h.kind == AGAR_ALREADY && strstr(h.what, "already 3"));
    seconds(1); tap(86 + 1); block(64); agar_headline(c, S, &h); CHECK(h.kind == AGAR_CANT);  // there are 7 levels, this would be the 8th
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
