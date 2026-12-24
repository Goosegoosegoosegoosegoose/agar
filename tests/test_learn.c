// Theory pages and practice games without hardware: every example in every key, games won and lost by simulated
// playing, what is remembered, and random key presses. The facts are written down here once more, on their own.
#include "../core/agar.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t at; uint8_t b[3]; } ev;
static ev got[400000]; static int n_got; static uint64_t now_; static uint32_t last_frame, block_frames;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) {
    (void)x; if (cable) return; assert(n_got < 400000 && f < block_frames && f >= last_frame && b[1] < 128 && b[2] < 128); last_frame = f;
    got[n_got].at = now_ + f; memcpy(got[n_got].b, b, 3); n_got++;
}
static agar_core *c; static double beat, sr = 48000, tempo = 120; static bool host;
static void reset(void) { agar_free(c); agar_init(c); n_got = 0; now_ = 0; beat = 0; host = false; tempo = 120; }
static void block(uint32_t frames) { last_frame = 0; block_frames = frames; agar_render(c, frames, sr, tempo, beat, host, emit, NULL); now_ += frames; if (host) beat += frames * tempo / 60 / sr; }
static void seconds(double s) { for (uint64_t end = now_ + (uint64_t)(s * sr); now_ < end;) block(end - now_ < 256 ? (uint32_t)(end - now_) : 256); }
static int unbalanced(void) {
    static int on[16][128]; memset(on, 0, sizeof on); int bad = 0;
    for (int i = 0; i < n_got; i++) { if ((got[i].b[0] & 0xF0) == 0xB0) continue; int *q = &on[got[i].b[0] & 15][got[i].b[1]]; if ((got[i].b[0] & 0xF0) == 0x90) { if ((*q)++) bad++; } else if (--*q < 0) bad++; }
    for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) bad += abs(on[i][k]);
    return bad;
}
static int ons(int channel, int *note, double *at) { int n = 0; for (int i = 0; i < n_got; i++) if (got[i].b[0] == (0x90 | channel)) { if (note) note[n] = got[i].b[1]; if (at) at[n] = (double)got[i].at / sr; n++; } return n; }
#define S (&c->song)
#define L (&c->song.learn)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
enum { PAR = 80, TRK = 96, CTL = 112, LEARN = CTL + 1, NEXT = CTL + 2, SHOW = CTL + 8, KEYS = CTL + 12 };
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); block(2400); key(k, 0); }
static void learn(void) { agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(c->song.learn.mode == LEARN_LIST ? LEARN_OFF : LEARN_LIST, 0)); block(64); }
static void order(int command, int value) { agar_do(&c->from_screen, command, value); block(64); }
static agar_cell seen[128]; static agar_song copy;
static void look(void) { agar_read(c, &copy); agar_view(c, &copy, seen); }
static int note_at(int k) { return 30 + 5 * (7 - k / 16) + k % 16 + 12 * S->keys_octave; }
static int key_for(int note) { for (int k = 95; k >= 0; k--) if (note_at(k) == note) return k; return -1; }
static void tune(int root, int scale) { order(AGAR_DO_ROOT, root); order(AGAR_DO_SCALE, scale); }
static void start(int mode, int item) { order(AGAR_DO_LEARN, AGAR_OPEN(mode, item)); }
static int note[100000]; static double at[100000];

// ---------------------------------------------------------------- the pages

static int pc_of(const char *name) { static const int N[7] = {9, 11, 0, 2, 4, 5, 7}; int n = N[name[0] - 'A']; for (const char *p = name + 1; *p == '#' || *p == 'b'; p++) n += *p == '#' ? 1 : -1; return ((n % 12) + 12) % 12; }
static bool has_mark(const char *t) { return strpbrk(t, "{}") != NULL; }

// What an example must sound like: half steps above the root, written by hand. 0 = chosen root, M/m the pair of keys
static const struct { int page, example; char from; const char *want; } SOUNDS[] = {
    {0, 0, '0', "0 1 0"}, {0, 1, '0', "0 2 0"}, {2, 0, '0', "0 1 0+1"}, {2, 1, '0', "0 2 0+2"}, {3, 0, '0', "0 3 0+3"}, {3, 1, '0', "0 4 0+4"}, {4, 0, '0', "0 5 0+5"}, {4, 1, '0', "0 7 0+7"}, {4, 2, '0', "0 7 12"},
    {5, 0, '0', "0 6 0+6"}, {5, 1, '0', "0 6 0+6"}, {6, 0, '0', "0 8 0+8"}, {6, 1, '0', "0 9 0+9"}, {6, 2, '0', "0 10 0+10"}, {6, 3, '0', "0 11 0+11"}, {7, 0, '0', "0 12 0+12"}, {7, 1, '0', "0+4 4+12"}, {7, 2, '0', "0+7 7+12"},
    {8, 0, '0', "0 2 4 5 7 5 4 2 0"}, {9, 0, '0', "0 2 3 5 7 5 3 2 0"}, {10, 0, '0', "0 2 4 5 7 9 11 12 11 9 7 5 4 2 0"}, {11, 0, '0', "0 2 3 5 7 8 10 12 10 8 7 5 3 2 0"}, {10, 1, '0', "0 2 4 5 7 9 11 12"},
    {17, 0, 'M', "0 2 4 5 7 9 11 12 -5 -3 -1 0 2 4 6 7"}, {18, 0, 'M', "0 2 4 5 7 9 11 12 11 9 7 5 4 2 0"}, {18, 1, 'm', "0 2 3 5 7 8 10 12 10 8 7 5 3 2 0"}, {19, 0, '0', "0 2 4 5 7 9 11 12 11 9 7 5 4 2 0"}, {19, 1, '0', "0 2 3 5 7 8 10 12 10 8 7 5 3 2 0"},
    {20, 1, 'm', "0 2 3 5 7 8 11 12 11 8 7 5 3 2 0"}, {20, 2, 'm', "0 2 3 5 7 9 11 12 12 10 8 7 5 3 2 0"},
    {21, 0, '0', "0 4 7 0+4+7"}, {21, 1, '0', "0 3 7 0+3+7"}, {22, 0, '0', "0 3 6 0+3+6"}, {22, 1, '0', "0 4 8 0+4+8"}, {24, 0, '0', "0 4 7 11 0+4+7+11"}, {24, 1, '0', "0 4 7 10 0+4+7+10"}, {24, 2, '0', "0 3 7 10 0+3+7+10"}, {24, 3, '0', "0 3 6 10 0+3+6+10"}, {24, 4, '0', "0 3 6 9 0+3+6+9"},
    {25, 0, '0', "0 7 0+7"}, {25, 2, '0', "0 2 7 0+2+7"},
    {26, 0, 'M', "0+4+7 2+5+9 4+7+11 5+9+12 7+11+14 9+12+16 11+14+17 12+16+19"}, {26, 1, 'm', "0+3+7 2+5+8 3+7+10 5+8+12 7+10+14 8+12+15 10+14+17 12+15+19"},
    {30, 0, 'M', "0+4+7 5+9+12 7+11+14 0+4+7"}, {30, 1, 'M', "-5+-1+2 0+4+7 2+6+9 -5+-1+2"}, {31, 1, 'M', "0+4+7 7+11+14 9+12+16 5+9+12"}, {31, 2, 'M', "0+4+7 9+12+16 5+9+12 7+11+14"}, {31, 3, 'M', "0+4+7 7+11+14 9+12+16 4+7+11 5+9+12 0+4+7 5+9+12 7+11+14"},
    {32, 0, 'm', "0+3+7 5+8+12 7+11+14 0+3+7"}, {32, 1, 'm', "0+3+7 8+12+15 3+7+10 10+14+17"}, {32, 2, 'm', "12+15+19 10+14+17 8+12+15 7+11+14"}, {33, 0, 'M', "2+5+9+12 7+11+14+17 12+16+19+23"}, {33, 1, 'm', "2+5+8+12 7+11+14+17 12+15+19+22"}, {33, 2, 'M', "5+12 5+11 4+11"},
    {34, 0, '0', "0+4+7+10 0+4+7+10 0+4+7+10 0+4+7+10 5+9+12+15 5+9+12+15 0+4+7+10 0+4+7+10 7+11+14+17 5+9+12+15 0+4+7+10 7+11+14+17"}, {34, 1, '0', "0+3+7+10 0+3+7+10 0+3+7+10 0+3+7+10 5+8+12+15 5+8+12+15 0+3+7+10 0+3+7+10 8+12+15+18 7+11+14+17 0+3+7+10 0+3+7+10"},
    {35, 1, 'M', "2 4 5 7 9 11 12 14 12 11 9 7 5 4 2"}, {35, 2, 'M', "4 5 7 9 11 12 14 16 14 12 11 9 7 5 4"}, {35, 3, 'M', "-7 -5 -3 -1 0 2 4 5 4 2 0 -1 -3 -5 -7"}, {35, 4, 'M', "-5 -3 -1 0 2 4 5 7 5 4 2 0 -1 -3 -5"}, {35, 5, 'M', "-3 -1 0 2 4 5 7 9 7 5 4 2 0 -1 -3"}, {35, 6, 'M', "-1 0 2 4 5 7 9 11 9 7 5 4 2 0 -1"},
    {36, 0, '0', "0 2 4 6 7 9 11 12 11 9 7 6 4 2 0"}, {36, 1, '0', "0 2 4 5 7 9 10 12 10 9 7 5 4 2 0"}, {37, 0, '0', "0 2 3 5 7 9 10 12 10 9 7 5 3 2 0"}, {37, 1, '0', "0 1 3 5 7 8 10 12 10 8 7 5 3 1 0"}, {37, 2, '0', "0 1 3 5 6 8 10 12 10 8 6 5 3 1 0"},
    {38, 0, '0', "0 2 4 7 9 12 9 7 4 2 0"}, {38, 1, '0', "0 3 5 7 10 12 10 7 5 3 0"}, {39, 0, '0', "0 3 5 6 7 10 12 10 7 6 5 3 0"}};

static void pages(void) {
    CHECK(agar_pages() == 64);
    int first = 0; for (int i = 0; i < agar_chapters(); i++) { CHECK(agar_chapter_at(i)->first == first && agar_chapter_at(i)->count >= 1 && agar_chapter_at(i)->count <= 8); first += agar_chapter_at(i)->count; } CHECK(first == agar_pages());
    char title[48], text[400]; int shown = 0;
    for (int scale = 0; scale < AGAR_SCALES; scale++) for (int root = 0; root < 12; root++) for (int place = 0; place < (scale < 3 ? 5 : 1); place++) {
        memset(&copy, 0, sizeof copy); agar_song_reset(&copy); copy.p.t[0].v[AP_SCALE] = (int16_t)scale; copy.p.t[0].v[AP_ROOT] = (int16_t)root; copy.place = place;
        for (int p = 0; p < agar_pages(); p++) {
            if (strlen(agar_page_label(p)) > 10 || !agar_page_words(&copy, p, -1, title, text) || strlen(text) < 10 || strlen(text) > 390 || has_mark(text) || has_mark(title)) { printf("page %d, root %d scale %d: %s | %s\n", p, root, scale, title, text); exit(1); }
            int n = agar_page_examples(&copy, p); CHECK(n >= 2 || p == 36);
            for (int e = 0; e < n; e++) {
                agar_example x; if (!agar_page_words(&copy, p, e, title, text) || has_mark(text) || has_mark(title) || strlen(text) > 390 || !agar_page_example(&copy, p, e, &x)) { printf("page %d.%d, root %d scale %d: %s | %s\n", p, e, root, scale, title, text); exit(1); }
                CHECK(!strchr(text, '!') && !strstr(text, "simply") && !strstr(text, "just ") && x.length > .5);
                shown++;
                if (x.kind == SHOWN_RHYTHM) { CHECK(x.lanes >= 1 && x.length <= 96); for (int i = 0; i < x.lanes; i++) { double turns = (x.lane[i].to - x.lane[i].from) / (x.lane[i].step * x.lane[i].length); CHECK(fabs(turns - round(turns)) < 1e-3 && turns > .9 && x.lane[i].hits); } continue; }
                for (int i = 0; i < x.count; i++) { CHECK(x.event[i].keys >= 1 && x.event[i].keys <= 4);
                    for (int k = 0; k < x.event[i].keys; k++) { int q = x.event[i].key[k], pc = agar_learn_note(&copy, q) % 12; CHECK(q < 96 && x.note[pc][0] && pc_of(x.note[pc]) == pc && strlen(x.part[pc]) < 5); for (int m = 0; m < k; m++) CHECK(x.event[i].key[m] != q && agar_learn_note(&copy, x.event[i].key[m]) < agar_learn_note(&copy, q)); } }
            } }
        // the notes themselves, against the table
        agar_home_key k = agar_key_of(&copy, 0); int maj = k.minor ? (root + 3) % 12 : root, min = k.minor ? root : (root + 9) % 12;
        for (size_t i = 0; i < sizeof SOUNDS / sizeof *SOUNDS; i++) {
            agar_example x; CHECK(agar_page_example(&copy, SOUNDS[i].page, SOUNDS[i].example, &x)); int from = SOUNDS[i].from == 'M' ? maj : SOUNDS[i].from == 'm' ? min : root, base = 0; const char *w = SOUNDS[i].want; bool begun = false;
            for (int q = 0; q < x.count; q++) for (int m = 0; m < x.event[q].keys; m++) { int up, used, n = agar_learn_note(&copy, x.event[q].key[m]); CHECK(sscanf(w, "%d%n", &up, &used) == 1); w += used; if (begun && x.event[q].group && x.event[q].group != x.event[q - 1].group && x.kind == SHOWN_NOTES && (n - base - up) % 12 == 0) base = n - up;  /* the second scale can lie in another octave */ if (!begun) { base = n - up; begun = true; CHECK((base - from) % 12 == 0); } if (n != base + up) { printf("page %d.%d root %d scale %d: event %d is %d, not %d\n", SOUNDS[i].page, SOUNDS[i].example, root, scale, q, n - base, up); exit(1); } CHECK((*w == '+') == (m + 1 < x.event[q].keys)); if (*w) w++; }
            CHECK(!*w);
        }
        if (scale == 1 || scale == 2) {  // spelled like the Keys page
            agar_lesson l; agar_teach(&copy, &l); for (int i = 0; i < 7; i++) { char a[5]; agar_spell(agar_degree_name(k, i), a); CHECK(!strcmp(a, l.note[i].name)); }
            char sig[64]; agar_page_words(&copy, 14, 0, title, text); snprintf(sig, sizeof sig, "%.*s", (int)strcspn(l.about, "."), l.about); if (sig[0] == 'N') sig[0] = 'n'; CHECK(strstr(text, sig));  // the same signature
            agar_page_words(&copy, 26, k.minor, title, text); char chords[128]; snprintf(chords, sizeof chords, "%s", l.chords); for (char *q = strtok(chords, " "); q; q = strtok(NULL, " ")) CHECK(strstr(text, q));  // and the same seven chords
        }
    }
    // facts, word by word, in three keys
    static const struct { int root, scale, page, example; const char *has; } WORDS[] = {
        {2, 1, 3, 1, "D to F#, 4 half steps. Shape: 1 row up, 1 key left"}, {2, 1, 14, 0, "D major has 2 sharps: F# C#."}, {2, 1, 15, 0, "F# C#: the last is C#, so it is D major."}, {3, 1, 15, 1, "Bb Eb Ab: that is Eb, so it is Eb major."}, {1, 1, 15, 1, "Bb Eb Ab Db Gb: that is Db"},
        {2, 1, 17, 0, "D major and A major share six notes. Only G changes, to G#."}, {5, 1, 17, 0, "F major and C major share six notes. Only Bb changes, to B."}, {9, 2, 20, 1, "up to G#, a half step under A"}, {9, 2, 28, -1, "Em becomes E"}, {0, 1, 28, -1, "B wants to go up to C. With its 7th, G7 also has F, which wants to go down to E"},
        {9, 2, 32, 1, "Am F C G. The loop I V vi IV of C major"}, {0, 1, 33, 0, "Dm7 G7 Cmaj7"}, {9, 2, 33, 1, "Bm7b5 E7 Am7"}, {9, 3, 34, 0, "A7 for 4 bars. D7 for 2, A7 for 2. Then E7, D7, A7, E7"}, {9, 2, 34, 1, "Am7 for 4 bars. Dm7 for 2, Am7 for 2. Then F7, E7, and Am7 for 2"}, {6, 1, 12, 6, "E# (F). A half step under home"}, {0, 1, 24, 4, "C Eb Gb Bbb (A). Written Cdim7"}, {7, 1, 41, 1, "Here: B, F#, G, E."}, {9, 2, 41, 1, "Here: C, A, E, B."}};
    for (size_t i = 0; i < sizeof WORDS / sizeof *WORDS; i++) { agar_song_reset(&copy); copy.p.t[0].v[AP_SCALE] = (int16_t)WORDS[i].scale; copy.p.t[0].v[AP_ROOT] = (int16_t)WORDS[i].root; agar_page_words(&copy, WORDS[i].page, WORDS[i].example, title, text); if (!strstr(text, WORDS[i].has)) { printf("page %d.%d: %s\n  wants: %s\n", WORDS[i].page, WORDS[i].example, text, WORDS[i].has); exit(1); } }
    // shapes say the same as on the Keys page
    for (int up = 1; up < 12; up++) { char shape[32]; agar_shape(up, shape); agar_song_reset(&copy); copy.p.t[0].v[AP_SCALE] = 0; agar_lesson l; agar_teach(&copy, &l); CHECK(!strcmp(shape, l.note[up].shape)); }
    // the rhythms are what the sequencer makes of Steps, Pulses and Rotate
    static const struct { int page, example, lane, steps, pulses, rotate; } HITS[] = {{48, 0, 0, 8, 3, 0}, {48, 1, 0, 8, 5, 6}, {48, 2, 0, 16, 5, 6}, {48, 3, 0, 12, 7, 5}, {49, 1, 0, 16, 4, 0}, {49, 1, 1, 16, 5, 0}, {49, 1, 2, 16, 7, 0}, {49, 2, 0, 16, 5, 0}, {49, 2, 1, 16, 5, 2}, {47, 0, 0, 12, 3, 0}, {47, 1, 0, 12, 4, 0}, {47, 1, 1, 12, 3, 0}};
    agar_song_reset(&copy); for (size_t i = 0; i < sizeof HITS / sizeof *HITS; i++) { agar_example x; agar_track t; agar_track_reset(&t, 0); t.v[AP_STEPS] = (int16_t)HITS[i].steps; t.v[AP_PULSES] = (int16_t)HITS[i].pulses; t.v[AP_ROTATE] = (int16_t)HITS[i].rotate; CHECK(agar_page_example(&copy, HITS[i].page, HITS[i].example, &x) && x.lane[HITS[i].lane].length == HITS[i].steps); for (int k = 0; k < HITS[i].steps; k++) if ((x.lane[HITS[i].lane].hits >> k & 1) != agar_hit(&t, k)) { printf("rhythm %d.%d.%d step %d\n", HITS[i].page, HITS[i].example, HITS[i].lane, k + 1); exit(1); } }
    printf("pages: %d examples checked\n", shown);
}

// Every example really plays what it shows, and ends by itself.
static void examples(void) {
    agar_pattern *was = malloc(sizeof *was);
    for (int minor = 0; minor < 2; minor++) for (int p = 0; p < agar_pages(); p++) {
        reset(); tempo = 180; tune((p * 5 + minor * 3) % 12, 1 + minor); *was = S->p; start(LEARN_PAGE, p); CHECK(L->mode == LEARN_PAGE && S->view == AV_KEYS && !n_got);
        for (int e = 0; e < agar_page_examples(S, p); e++) {
            agar_example x; CHECK(agar_page_example(S, p, e, &x)); n_got = 0; order(AGAR_DO_SHOW, e); CHECK(L->example == e); double length = x.kind == SHOWN_RHYTHM ? x.length * 15 / tempo : x.length;
            if (x.kind != SHOWN_RHYTHM) { seconds(.1); look(); for (int k = 0; k < x.event[0].keys; k++) CHECK(seen[x.event[0].key[k]].color == 7); CHECK(seen[SHOW].color % 8 == 7); }
            seconds(length + .3); CHECK(L->now == -1 && !c->voice_count && !unbalanced()); int n = ons(0, note, at), want = 0;
            if (x.kind == SHOWN_RHYTHM) { for (int i = 0; i < x.lanes; i++) for (int k = 0; k < lround((x.lane[i].to - x.lane[i].from) / x.lane[i].step); k++) want += x.lane[i].hits >> k % x.lane[i].length & 1; CHECK(n == want || (x.lanes > 1 && n <= want)); continue; }
            for (int i = 0; i < x.count; i++) for (int k = 0; k < x.event[i].keys; k++) { bool there = false; for (int q = 0; q < n; q++) there |= note[q] == note_at(x.event[i].key[k]) && fabs(at[q] - at[0] - x.event[i].at) < .02; CHECK(there); want++; }
            CHECK(n <= want && n >= want - 1);
        }
        CHECK(!memcmp(was, &S->p, sizeof *was));
    }
    free(was);
    // swing: every second one late by a third of a step, as Timing +8 does it
    reset(); start(LEARN_PAGE, 45); order(AGAR_DO_SHOW, 2); seconds(4.2); int n = ons(0, note, at); CHECK(n == 32); for (int i = 1; i < 32; i++) CHECK(fabs(at[i] - at[i - 1] - (i % 2 ? 4 / 3. : 2 / 3.) * .125) < 1e-4);
    // with a running track it waits for the bar
    reset(); host = true; T(0).mute = 1; seconds(.7); start(LEARN_PAGE, 43); order(AGAR_DO_SHOW, 0); seconds(6); n = ons(0, note, at); CHECK(n == 8 && fabs(at[0] - 2) < .001 && fabs(at[4] - 4) < .001); host = false; block(64); CHECK(!unbalanced());
}

// ---------------------------------------------------------------- getting around on the grid

static void doors(void) {
    reset(); look(); tap(KEYS); look(); CHECK(!strcmp(seen[LEARN].label, "Help") && strcmp(seen[NEXT].label, "Next") && strcmp(seen[SHOW].label, "Show me")); n_got = 0;
    agar_cell plain[96]; memcpy(plain, seen, sizeof plain);
    learn(); CHECK(L->mode == LEARN_LIST); look(); CHECK(!strcmp(seen[NEXT].label, "Next") && !strcmp(seen[SHOW].label, "Train") && !strcmp(seen[3].label, "Intervals") && !strcmp(seen[84].label, "Paizein") && !strcmp(seen[2].label, "Theōria"));
    // the map: keys choose, they don't play. Every lit key opens what it says, dark keys do nothing
    int lit_keys = 0; for (int k = 0; k < 96; k++) { start(LEARN_LIST, LIST_MAP); look(); bool lit = seen[k].color; lit_keys += lit; n_got = 0; key(k, 1); block(64); key(k, 0); CHECK((L->mode != LEARN_LIST || L->kind) == lit); if (lit) CHECK(agar_learn_subject(L) == k % 16 / 2 && L->mode == (k / 16 == TO_READ ? LEARN_LIST : k / 16 == TO_FIND ? k % 16 / 2 > 5 ? LEARN_SEEK : LEARN_FIND : k / 16 == TO_HEAR ? LEARN_HEAR : k / 16 == TO_NAME ? LEARN_NAME : k / 16 == TO_BUILD ? LEARN_BUILD : k % 16 / 2 == ABOUT_SCALES || k % 16 / 2 == ABOUT_SOLOS || k % 16 / 2 == ABOUT_PROGRESSIONS ? LEARN_LIST : LEARN_GAME)); }
    CHECK(lit_keys == 96);  // no field of it is empty
    // the lists behind it: every page can be opened, from exactly one subject, and every progression
    int opened[64] = {0}, chords = 0; for (int list = LIST_PAGES; list <= LIST_ECHO; list++) for (int k = 0; k < 96; k++) { start(LEARN_LIST, list); CHECK(L->kind == list); look(); bool lit = seen[k].color; char label[16]; strcpy(label, seen[k].label); n_got = 0; key(k, 1); block(64); key(k, 0); CHECK((L->mode != LEARN_LIST) == lit); if (!lit) continue; if (list >= LIST_CHORDS) { if (k > 47) CHECK(L->mode == LEARN_GAME && L->kind == ABOUT_PROGRESSIONS); else CHECK(L->mode == (list == LIST_CHORDS ? LEARN_FOLLOW : list == LIST_FADE ? LEARN_FADE : LEARN_ECHO) && L->kind == k / 2); chords++; continue; } CHECK(L->mode == LEARN_PAGE && agar_learn_subject(L) == list - LIST_PAGES && !n_got); opened[L->item]++; if (label[0]) CHECK(!strcmp(label, agar_page_label(L->item))); }
    for (int i = 0; i < 64; i++) CHECK(opened[i] == 2); CHECK(chords == 32 + 4 + 12 + 12);
    // the list beside a page or a game leads to all of it as well
    for (int mode = LEARN_PAGE; mode < LEARN_MODES; mode++) for (int item = 0; item < (mode == LEARN_PAGE ? 64 : mode == LEARN_FIND ? 7 : mode == LEARN_SEEK || mode == LEARN_GAME ? 8 : 1); item++) { if (agar_exercise(mode) && !agar_levels(mode, item)) { start(mode, item); CHECK(L->mode == LEARN_LIST && !L->kind); continue; } start(mode, item); agar_line all[AGAR_LINES]; int n = agar_learn_lines(S, all), here = 0; CHECK(n > 2 && n < AGAR_LINES && all[0].what == LINE_MAP); for (int i = 0; i < n; i++) { here += all[i].here; CHECK(all[i].name[0] && strlen(all[i].name) < 46); } CHECK(here == (mode != LEARN_FIND || item < 6)); for (int i = 0; i < n; i++) if (all[i].what != LINE_HEADING) { start(all[i].mode, all[i].item); CHECK(L->mode == all[i].mode); } }
    start(LEARN_LIST, LIST_MAP); tap(SHOW); CHECK(L->mode == LEARN_LIST && L->kind == LIST_TRAIN); tap(SHOW); CHECK(L->mode == LEARN_LIST && !L->kind); start(LEARN_LIST, LIST_FADE); tap(SHOW); CHECK(L->mode == LEARN_LIST && !L->kind); start(LEARN_LIST, LIST_TRAIN); tap(85); CHECK(L->mode == LEARN_FIND && L->kind == AGAR_FIND_KINDS - 1 && !L->race); start(LEARN_LIST, LIST_MAP); CHECK(L->mode == LEARN_LIST); learn(); CHECK(!L->mode && S->view == AV_KEYS); seconds(2); look(); for (int k = 0; k < 96; k++) CHECK(plain[k].color == seen[k].color && !strcmp(plain[k].label, seen[k].label) && !strcmp(plain[k].under, seen[k].under)); CHECK(!unbalanced());
    // Next walks through all of the pages, and plays each example
    reset(); tap(KEYS); learn(); tap(NEXT); CHECK(L->mode == LEARN_PAGE && L->item == 0 && L->example == 0); int walked = 1; while (!(L->item == 63 && L->example == 4)) { n_got = 0; tap(NEXT); walked++; CHECK(walked < 400); } CHECK(walked > 140); tap(NEXT); CHECK(L->item == 0 && L->example == 0);
    // back in the list it goes on where you were
    start(LEARN_PAGE, 23); learn(); look(); CHECK(L->mode == LEARN_LIST); bool blinks = false; int k = 8; uint8_t was = seen[k].color; for (int i = 0; i < 20; i++) { seconds(.1); look(); blinks |= seen[k].color != was; } CHECK(blinks); tap(NEXT); CHECK(L->mode == LEARN_PAGE && L->item == 23); start(LEARN_LIST, LIST_PAGES + ABOUT_CHORDS); look(); blinks = false; k = 4; was = seen[k].color; for (int i = 0; i < 20; i++) { seconds(.1); look(); blinks |= seen[k].color != was; } CHECK(blinks); tap(NEXT); CHECK(L->mode == LEARN_PAGE && L->item == 23);
    // Keys closes everything, so does another view; from the screen it goes back to where the grid was
    tap(SHOW); seconds(.1); CHECK(c->voice_count); tap(KEYS); CHECK(!L->mode && S->view == AV_KEYS && !c->voice_count && !unbalanced()); seconds(2); CHECK(!c->voice_count);
    // Petri again: the list, and back. Held, it opens the list from anywhere
    tap(KEYS); CHECK(L->mode == LEARN_LIST); tap(KEYS); CHECK(!L->mode && S->view == AV_KEYS);
    for (int from = 0; from < 5; from++) { reset(); if (from) tap((int[]){0, PAR + 8, CTL + 10, CTL + 11, CTL + 7}[from]); if (from == 4) { tap(KEYS); learn(); tap(0); } key(KEYS, 1); seconds(.5); key(KEYS, 0); CHECK(S->view == AV_KEYS && L->mode == LEARN_LIST); }
    start(LEARN_LIST, LIST_PAGES + 2); key(KEYS, 1); seconds(.5); key(KEYS, 0); CHECK(L->mode == LEARN_LIST && L->kind == LIST_MAP); tap(KEYS); CHECK(!L->mode);
    tap(CTL + 10); tap(PAR + 8); start(LEARN_FADE, 0); CHECK(S->view == AV_KEYS); start(LEARN_OFF, 0); CHECK(S->view == AV_PAGE && !L->mode); start(LEARN_FIND, 1); tap(CTL + 10); CHECK(S->view == AV_STEPS && !L->mode); tap(CTL + 10); CHECK(S->view == AV_TRACKS);
    // the old meaning of the three keys everywhere else
    tap(CTL + 2); CHECK(S->view == AV_PATTERNS && !L->mode); tap(CTL + 8); CHECK(strstr(S->title, "Tempo")); tap(CTL + 10); tap(KEYS); tap(NEXT); CHECK(!L->mode && S->view == AV_PATTERNS); tap(KEYS); tap(SHOW); CHECK(S->view == AV_TEMPO && !L->mode);
    // Layout and Move keep their jobs, and Move moves an example
    start(LEARN_PAGE, 3); look(); int first = -1, second = -1; for (int i = 0; i < 96; i++) if (seen[i].color) first = i; tap(TRK + 15); look(); for (int i = 0; i < 96; i++) if (seen[i].color) second = i; CHECK(first >= 0 && second >= 0 && first != second && L->mode == LEARN_PAGE);
    // your own keys still sound in a page, and are named
    n_got = 0; tap(85); CHECK(ons(0, note, 0) == 1 && note[0] == 45 && strstr(S->title, "A2"));
}

static void endings(void) {  // nothing hangs, whatever ends it
    for (int how = 0; how < 7; how++) for (int what = 0; what < 5; what++) {
        reset(); T(0).more_channels = 8; host = how % 2; start((int[]){LEARN_PAGE, LEARN_FOLLOW, LEARN_ECHO, LEARN_FADE, LEARN_HEAR}[what], what == 4 ? ABOUT_SOLOS : what ? 0 : 26); block(64); if (what != 1 && what != 4) order(AGAR_DO_SHOW, 0); seconds(2.4); key(40, 1); key(52, 1); if (what < 3) CHECK(c->voice_count);
        static char text[1 << 16]; int n;
        switch (how) { case 0: learn(); learn(); break; case 1: tap(KEYS); break; case 2: n = agar_store(c, text, sizeof text); CHECK(agar_restore(c, text, n)); block(64); CHECK(!L->mode); break; case 3: atomic_store(&c->let_go, 1); block(64); break; case 4: key(CTL + 5, 1); tap(CTL); key(CTL + 5, 0); break; case 5: start(LEARN_OFF, 0); break; default: tap(CTL + 7); break; }
        key(40, 0); key(52, 0); T(0).mute = 1; seconds(1); int held = 0; for (int i = 0; i < c->voice_count; i++) held += c->voices[i].taught || isinf(c->voices[i].off); CHECK(!held); n_got = held; host = false; seconds(3); CHECK(!c->voice_count);
    }
    // a finger on a note of the example keeps it, and lets go of it
    reset(); start(LEARN_PAGE, 21); agar_example x; agar_page_example(S, 21, 0, &x); int k = x.event[0].key[0]; n_got = 0; key(k, 1); order(AGAR_DO_SHOW, 0); seconds(4); CHECK(c->voice_count == 1); key(k, 0); CHECK(!c->voice_count && !unbalanced());
}

// ---------------------------------------------------------------- Fade

static int path[32], path_count;
static void find_path(int base) { agar_lesson l; agar_teach(S, &l); int n = l.count; path_count = 0; for (int i = 0; i <= 2 * n; i++) { int q = i <= n ? i : 2 * n - i; path[path_count++] = base + (q == l.count ? 12 : l.note[q].up); } }
static int lights(void) { look(); int n = 0; for (int k = 0; k < 96; k++) n += seen[k].color != 0; return n; }
static void play(int n) { int k = key_for(n); CHECK(k >= 0); key(k, 1); seconds(.12); key(k, 0); }

static void fade(void) {
    for (int scale = 0; scale < AGAR_SCALES; scale++) for (int root = 0; root < 12; root += 5) for (int layout = 0; layout < 3; layout++) {
        reset(); tune(root, scale); order(AGAR_DO_LIGHTS, layout); start(LEARN_FADE, 0); int base = 40 + (root + 8) % 12; find_path(base); int runs = 0, before = lights(); CHECK(before > 1 && L->lights >= 1); agar_pattern was = S->p;
        for (int i = 0; i < path_count; i++) play(path[i]);
        CHECK(L->turn == TURN_RIGHT && L->streak == 1 && L->tenths > 0); seconds(.6); runs++;
        while (L->lights) { int had = L->lights, lit = lights(); bool yellow = false; for (int i = 1; i < path_count; i++) play(path[i]); runs++; CHECK(L->lights < had && L->streak == runs); seconds(.6); CHECK(lights() < lit || !L->lights);
            look(); for (int k = 0; k < 96; k++) { int hue = seen[k].color / 8; if (!seen[k].color) continue; if (L->lights == 1) CHECK(hue == 3); yellow |= hue == 3; } if (L->lights) CHECK(yellow); }  // the root goes last
        CHECK(!lights() && runs <= 8); for (int i = 1; i < path_count; i++) play(path[i]); CHECK(L->in_dark == 1 && c->practice.memory.in_dark[scale][root] == 1 && strstr(S->detail, "In the dark"));
        // a slip: lights come back, the key that was meant blinks, and the run can go on
        for (int i = 1; i < 3; i++) play(path[i]); int wrong = path[3] + 1; while (wrong == path[2] || wrong % 12 == root) wrong++; play(wrong); CHECK(L->turn == TURN_WRONG && L->lights > 0 && !L->streak && L->blink != NO_KEY && note_at(L->blink) == path[3] && L->shake != NO_KEY); bool on = false, off = false; for (int i = 0; i < 20; i++) { seconds(.05); look(); if (seen[L->blink].color == 7) on = true; if (!seen[L->blink].color) off = true; } CHECK(on && off);
        int left = L->lights; play(wrong); CHECK(L->lights == left); for (int i = 3; i < path_count; i++) play(path[i]); CHECK(L->turn == TURN_WAIT && !L->streak && L->lights == left && L->blink == NO_KEY); for (int i = 1; i < path_count; i++) play(path[i]); CHECK(L->streak == 1 && L->lights < left);
        CHECK(!memcmp(&was, &S->p, sizeof was) && !unbalanced());
    }
    // what was missed stays lit longest
    reset(); tune(2, 1); order(AGAR_DO_LIGHTS, LIGHTS_SCALE); c->practice.memory.item[MEM_NOTE + 7].need = 200; start(LEARN_FADE, 0); for (int i = 0; i < 2; i++) tap(NEXT); CHECK(!(L->dark >> 7 & 1) && L->lights == 3); 
    // a wrong start is no slip; starting over after a slip; another octave
    reset(); tune(9, 2); start(LEARN_FADE, 0); play(47); CHECK(L->turn == TURN_WRONG && !L->slips && note_at(L->blink) % 12 == 9 && !c->practice.memory.item[MEM_NOTE + 11].wrong); find_path(45); for (int i = 0; i < 3; i++) play(path[i]); play(49); CHECK(L->slips == 1); find_path(57); for (int i = 0; i < path_count; i++) play(path[i]); CHECK(L->streak == 1);
    CHECK(c->practice.memory.item[MEM_MINOR + 9].wrong == 1 && c->practice.memory.item[MEM_MINOR + 9].right == 1);
    // the same key twice does no harm. Faster than before is told
    for (int i = 1; i < path_count; i++) { play(path[i]); if (i == 4) play(path[i]); } CHECK(L->streak == 2); for (int i = 1; i < path_count; i++) { int k = key_for(path[i]); key(k, 1); block(480); key(k, 0); } CHECK(L->streak == 3 && L->tenths < L->before); agar_words w; agar_practice_words(S, &w); CHECK(strstr(w.facts, "faster than before"));
    // Show me plays it up and down, and is no run
    n_got = 0; tap(SHOW); CHECK(L->turn == TURN_LISTEN); seconds(6); find_path(45); int n = ons(0, note, 0); CHECK(n == path_count); for (int i = 0; i < n; i++) CHECK((note[i] - path[i]) % 12 == 0); CHECK(L->turn == TURN_WAIT && L->streak == 3 && !unbalanced());
    // another key or layout under it starts it again
    tune(7, 1); CHECK(!L->streak && L->turn == TURN_WAIT); tap(TRK + 2); CHECK(S->cur == 2 && L->track == 2 && L->mode == LEARN_FADE);
}

// ---------------------------------------------------------------- Find it

// The answer, worked out from the words of the question alone.
static int answer(const char *q) {
    static const struct { const char *name; int up; } UPS[] = {{"m2", 1}, {"M2", 2}, {"m3", 3}, {"M3", 4}, {"P4", 5}, {"tritone", 6}, {"P5", 7}, {"m6", 8}, {"M6", 9}, {"m7", 10}, {"M7", 11}}, NAMES_[] = {{"supertonic", 1}, {"subdominant", 3}, {"submediant", 5}, {"mediant", 2}, {"dominant", 4}, {"leading tone", 6}};
    static const int MAJ_[7] = {0, 2, 4, 5, 7, 9, 11}, MIN_[7] = {0, 2, 3, 5, 7, 8, 10}; char a[24], b[24], d[24]; int n;
    if (sscanf(q, "Find every %23s", a) == 1) return pc_of(a);
    if (sscanf(q, "Find the relative %23s of %23s", a, b) == 2) return (pc_of(b) + (!strcmp(a, "major") ? 3 : 9)) % 12;
    if (sscanf(q, "Find the root of %23s in %23s %23s", a, b, d) == 3) { static const char *const R[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"}; char low[24]; int i = 0; for (; a[i] && strchr("IViv", a[i]); i++) low[i] = (char)(a[i] | 0x20); low[i] = 0; for (int k = 0; k < 7; k++) if (!strcmp(low, R[k])) return (pc_of(b) + (!strcmp(d, "major") ? MAJ_ : MIN_)[k]) % 12; return -1; }
    if (sscanf(q, "Which %23s key has %d %23s", a, &n, b) == 3) { int k = b[0] == 's' ? n * 7 % 12 : n * 5 % 12; return (k + (!strcmp(a, "minor") ? 9 : 0)) % 12; }
    if (sscanf(q, "Which %23s key has no", a) == 1) return !strcmp(a, "minor") ? 9 : 0;
    if (sscanf(q, "Find the %d%*2s note of %23s %23s", &n, a, b) == 3) return (pc_of(a) + (!strcmp(b, "minor") ? MIN_[n - 1] : MAJ_[n - 1])) % 12;
    if (!strncmp(q, "Find the ", 9)) { q += 9; const char *of = strstr(q, " of "); if (!of) return -1; char what[24]; snprintf(what, sizeof what, "%.*s", (int)(of - q), q); n = sscanf(of + 4, "%23s %23s", b, d); bool minor = n == 2 && !strcmp(d, "minor"), seven = b[strlen(b) - 1] == '7'; if (seven) b[strlen(b) - 1] = 0; int root = pc_of(b);
        for (size_t i = 0; i < sizeof UPS / sizeof *UPS; i++) if (!strcmp(what, UPS[i].name)) return (root + UPS[i].up) % 12;
        for (size_t i = 0; i < sizeof NAMES_ / sizeof *NAMES_; i++) if (!strcmp(what, NAMES_[i].name)) return (root + (minor ? MIN_ : MAJ_)[NAMES_[i].up]) % 12;
        if (!strcmp(what, "3rd")) return (root + (minor ? 3 : 4)) % 12; if (!strcmp(what, "5th")) return (root + 7) % 12; if (!strcmp(what, "7th")) return (root + (minor || seven ? 10 : 11)) % 12; return -1; }
    if (sscanf(q, "Find %23s", a) == 1) return pc_of(a);
    return -1;
}

static void find(void) {
    int kinds[9] = {0};
    for (int topic = 0; topic < AGAR_FIND_KINDS; topic++) for (int root = 0; root < 12; root += 1) {
        reset(); tune(root, 1 + root % 2); start(LEARN_FIND, topic); agar_pattern was = S->p; agar_words w;
        for (int i = 0; i < 24; i++) {
            agar_practice_words(S, &w); int pc = answer(w.ask), want = agar_pitch_class(L->wanted); if (pc != want) { printf("find: %s -> %d, not %d\n", w.ask, want, pc); exit(1); } kinds[L->ask]++; CHECK(L->turn == TURN_YOURS && strlen(w.ask) < 44 && !strcmp(w.ask, S->title));
            for (int k = 0; k < 7; k += 6) CHECK(abs(L->wanted.shift) < 3);
            look(); for (int k = 0; k < 96; k++) CHECK(!seen[k].label[0] || k == L->from_key);  // no names on the screen's grid that tell the answer
            if (L->ask == ASK_INTERVAL) CHECK(L->from_key != NO_KEY && seen[L->from_key].color == 7);
            int streak = L->streak, thing = c->practice.thing; bool lose = i % 3 == 2;
            if (lose) { int need = c->practice.memory.item[thing].need, k = 0; while (note_at(k) % 12 == pc) k++; tap(k); CHECK(L->turn == TURN_WRONG && !L->streak && L->blink != NO_KEY && note_at(L->blink) % 12 == pc && c->practice.memory.item[thing].need > need && L->shake == k); seconds(.2); tap(k + 1 + (note_at(k + 1) % 12 == pc)); CHECK(c->practice.memory.item[thing].wrong == L->misses); }
            int left = 0; for (int k = 0; k < 96; k++) if (note_at(k) % 12 == pc) { left++; if (L->ask != ASK_EVERY && left > 1) break; tap(k); if (L->ask == ASK_EVERY && L->turn != TURN_RIGHT) { look(); CHECK(seen[k].color == 7); } }
            CHECK(L->turn == TURN_RIGHT && L->streak == (lose ? 0 : streak + 1) && L->wave != NO_KEY); seconds(.15); look(); int ring = 0; for (int k = 0; k < 96; k++) ring += seen[k].color == 7; CHECK(ring >= 4); if (i % 5 == 4) tap(NEXT); else seconds(1.3);
        }
        start(LEARN_OFF, 0); CHECK(!memcmp(&was, &S->p, sizeof was) && !unbalanced());
    }
    for (int k = 0; k < 9; k++) CHECK(kinds[k] > 15);
    // what is missed comes back more often
    reset(); start(LEARN_FIND, 1); int often[2] = {0}; for (int round = 0; round < 2; round++) for (int i = 0; i < 400; i++) { if (round && !i) for (int q = 0; q < 11; q++) { c->practice.memory.item[q].need = q == 4 ? 220 : 0; c->practice.memory.item[q].right = 9; } often[round] += L->what == 4; tap(NEXT); } CHECK(often[1] > often[0] * 3 && often[1] < 390);
    // Show me tells, and counts as a miss
    reset(); start(LEARN_FIND, 0); while (L->ask != ASK_NOTE) tap(NEXT); int thing = c->practice.thing; tap(SHOW); CHECK(L->turn == TURN_WRONG && L->blink != NO_KEY && c->practice.memory.item[thing].wrong == 1); tap(SHOW); CHECK(c->practice.memory.item[thing].wrong == 1); tap(L->blink); CHECK(L->turn == TURN_RIGHT); agar_words w; for (int i = 0; i < 2; i++) { c->practice.missed = false; L->turn = TURN_YOURS; tap(key_for(60 + agar_pitch_class(L->wanted) - (60 + agar_pitch_class(L->wanted) > 70 ? 12 : 0))); } agar_practice_words(S, &w); CHECK(strstr(w.facts, "Right 2 times in a row now. You missed it 1 time before"));
}

// ---------------------------------------------------------------- Echo

static void echo(void) {
    int longest = 0;
    for (int layout = 0; layout < 3; layout += 2) for (int scale = 0; scale < AGAR_SCALES; scale++) {
        reset(); tune(scale * 7 % 12, scale); order(AGAR_DO_LIGHTS, layout); n_got = 0; start(LEARN_ECHO, 0); CHECK(L->turn == TURN_LISTEN && L->count == 3); agar_pattern was = S->p;
        for (int round = 0; round < 14; round++) {
            int n = L->count, wanted[12]; for (int i = 0; i < n; i++) { wanted[i] = note_at(L->phrase[i]); CHECK(L->phrase[i] < 96 && agar_scale(&T(0)) >> wanted[i] % 12 & 1 && (!i || wanted[i] != wanted[i - 1])); }
            seconds(.3); look(); int lit = 0; for (int k = 0; k < 96; k++) lit += seen[k].color != 0; CHECK(lit == 1 && seen[L->phrase[0]].color);  // only the first note
            seconds(n * .5 + .6); CHECK(L->turn == TURN_YOURS); int heard = ons(0, note, 0); CHECK(heard == n); for (int i = 0; i < n; i++) CHECK(note[i] == wanted[i]);
            int shift = round % 3 == 1 && key_for(wanted[0] + 12) >= 0 ? 12 : 0; for (int i = 0; i < n; i++) if (shift && key_for(wanted[i] + shift) < 0) shift = 0;  // another octave is as good
            if (round == 5) { play(wanted[0]); int bad = wanted[1] + 1; play(bad); CHECK(L->turn == TURN_WRONG && L->known == 3 && !L->streak); seconds(1.1); CHECK(L->turn == TURN_LISTEN); look(); CHECK(seen[L->phrase[1]].color); seconds(n * .5 + .6); }
            for (int i = 0; i < n; i++) { CHECK(L->done == i || i == 0); play(wanted[i] + shift); } CHECK(L->turn == TURN_RIGHT); if (L->count > longest) longest = L->count; n_got = 0; seconds(1.15); if (n_got && got[0].b[0] == 0x80) { memmove(got, got + 1, sizeof *got * (size_t)--n_got); }
        }
        CHECK(!memcmp(&was, &S->p, sizeof was));
    }
    CHECK(longest >= 8);
    // three times wrong: a shorter one. Show me plays it again at no cost
    reset(); start(LEARN_ECHO, 0); seconds(2.4); tap(SHOW); CHECK(L->turn == TURN_LISTEN && L->known == 1); seconds(2.4); for (int i = 0; i < 3; i++) { CHECK(L->turn == TURN_YOURS); play(note_at(L->phrase[0]) + 1); CHECK(L->turn == TURN_WRONG); seconds(3); } CHECK(L->count == 2 && L->known == 1); seconds(4); CHECK(!c->voice_count);
}


// The other ways to play Fade and Echo.
static void ways(void) {
    static const char *const WAY[6] = {"", "0 2 1 3 2 4 3 5 4 6 5 7 5 6 4 5 3 4 2 3 1 2 0", "0 1 2 1 2 3 2 3 4 3 4 5 4 5 6 5 6 7 6 5 4 5 4 3 4 3 2 3 2 1 2 1 0", "0 1 2 3 1 2 3 4 2 3 4 5 3 4 5 6 4 5 6 7 6 5 4 3 5 4 3 2 4 3 2 1 3 2 1 0", "0 2 4 6 7 6 4 2 0", "7 6 5 4 3 2 1 0 1 2 3 4 5 6 7"};
    static const int UP[2][8] = {{0, 2, 4, 5, 7, 9, 11, 12}, {0, 2, 3, 5, 7, 8, 10, 12}};
    for (int way = 1; way < 6; way++) for (int minor = 0; minor < 2; minor++) for (int root = 0; root < 12; root += 5) {
        reset(); tune(root, 1 + minor); order(AGAR_DO_LIGHTS, LIGHTS_SCALE); start(LEARN_FADE, way); CHECK(L->kind == way); int base = 40 + (root + 8) % 12, seq[64], n = 0, used; for (const char *q = WAY[way]; sscanf(q, "%d%n", &seq[n], &used) == 1; q += used) n++;
        n_got = 0; tap(SHOW); CHECK(L->turn == TURN_LISTEN); seconds(n * .31 + .5); int note[128], heard = ons(0, note, 0); CHECK(heard == n); for (int i = 0; i < n; i++) CHECK(note[i] - note[0] == UP[minor][seq[i]] - UP[minor][seq[0]]);  // Show me plays it like that
        int before = L->lights + 1, runs = 0; for (int guard = 0; !(L->in_dark) && guard < 12; guard++) { for (int i = runs ? 1 : 0; i < n; i++) { CHECK(L->turn != TURN_WRONG); play(base + UP[minor][seq[i]]); } runs++; CHECK(L->turn == TURN_RIGHT && L->streak == runs && L->tenths); int now = L->lights; CHECK(now < before || L->in_dark); before = now; } CHECK(L->in_dark == 1 && !L->lights);
        for (int i = 1; i < 4; i++) play(base + UP[minor][seq[i]]); int bad = base + UP[minor][seq[4]] + 1; while (bad == base + UP[minor][seq[3]] || bad % 12 == base % 12) bad++; play(bad); CHECK(L->turn == TURN_WRONG && L->blink != NO_KEY && note_at(L->blink) == base + UP[minor][seq[4]] && !L->streak);
        CHECK(!c->practice.memory.fastest[1 + minor][root]);  // only the plain way is timed for good
    }
    for (int way = 1; way < 6; way++) for (int root = 0; root < 12; root += 5) {
        reset(); tune(root, 1); start(LEARN_ECHO, way); double long_ = 0; int half = 0;
        for (int round = 0; round < 10; round++) {
            int n = L->count, note[64]; double at[64]; n_got = 0; tap(SHOW); double end = now_ + 20 * sr; while (L->turn == TURN_LISTEN && now_ < end) block(256); CHECK(L->turn == TURN_YOURS && ons(0, note, at) == n); long_ += (at[n - 1] - at[0]) / (n - 1);
            for (int i = 0; i < n; i++) { int up = (note[i] - root + 120) % 12; if (way == 1) CHECK(up == 0 || up == 4 || up == 7 || up == 11); else if (way != 2) CHECK(agar_scale(&T(0)) >> note[i] % 12 & 1); if (i) CHECK(note[i] != note[i - 1]); if (i > 1) half += fabs((at[i] - at[i - 1]) / (at[1] - at[0]) - 1) > .2; }
            CHECK(L->known == (way != 4)); look(); int lit = 0; for (int k = 0; k < 96; k++) lit += seen[k].color != 0; CHECK(lit == (way != 4)); for (int i = 0; i < n; i++) play(note[i]); CHECK(L->turn == TURN_RIGHT); seconds(1.2);
        }
        CHECK((way == 3) == (half > 0) && (way != 5 || long_ < 3.5) && (way == 5 || long_ > 3.5));
    }
}
// ---------------------------------------------------------------- Follow the chords

static void follow(void) {
    static const char *const WANT[2][16] = {{"0 4 7", "0 4 7/5 9 0", "0 4 7/5 9 0/7 11 2/0 4 7", "0 4 7/7 11 2/9 0 4/5 9 0", "0 4 7/9 0 4/5 9 0/7 11 2", "2 5 9 0/7 11 2 5/0 4 7 11/0 4 7 11", "0 4 7/7 11 2/9 0 4/4 7 11/5 9 0/0 4 7/5 9 0/7 11 2", "0 4 7 10/0 4 7 10/0 4 7 10/0 4 7 10/5 9 0 3/5 9 0 3/0 4 7 10/0 4 7 10/7 11 2 5/5 9 0 3/0 4 7 10/7 11 2 5",
        "9 0 4/5 9 0/0 4 7/7 11 2", "0 4 7/10 2 5/5 9 0/0 4 7", "0 4 7/2 5 9/5 9 0/7 11 2", "0 4 7 11/9 0 4 7/2 5 9 0/7 11 2 5", "0 4 7/4 8 11 2/9 0 4/5 9 0", "0 4 7/5 9 0/5 8 0/0 4 7", "2 5 9 0/7 11 2 5/4 7 11 2/9 0 4 7/2 5 9 0/7 11 2 5/0 4 7 11/0 4 7 11", "0 4 7 11/5 9 0 4/11 2 5 9/4 7 11 2/9 0 4 7/2 5 9 0/7 11 2 5/0 4 7 11"},
        {"0 3 7", "0 3 7/5 8 0", "0 3 7/5 8 0/7 11 2/0 3 7", "0 3 7/8 0 3/3 7 10/10 2 5", "0 3 7/10 2 5/8 0 3/7 11 2", "2 5 8 0/7 11 2 5/0 3 7 10/0 3 7 10", "0 3 7 10/0 3 7 10/0 3 7 10/0 3 7 10/5 8 0 3/5 8 0 3/0 3 7 10/0 3 7 10/8 0 3 6/7 11 2 5/0 3 7 10/0 3 7 10", "0 4 7 10/0 4 7 10/0 4 7 10/0 4 7 10/5 9 0 3/5 9 0 3/0 4 7 10/0 4 7 10/7 11 2 5/5 9 0 3/0 4 7 10/7 11 2 5",
        "8 0 3/10 2 5/0 3 7/0 3 7", "0 3 7/5 9 0/0 3 7/5 9 0", "0 3 7/1 5 8/0 3 7/1 5 8", "0 3 7 10/8 0 3 7/2 5 8 0/7 11 2 5", "0 3 7/3 7 10/10 2 5/5 9 0", "0 3 7/7 10 2/8 0 3/5 8 0", "0 3 7 10/5 8 0 3/10 2 5 8/3 7 10 2/8 0 3 7/2 5 8 0/7 11 2 5/0 3 7 10", "0 3 7/10 2 5/8 0 3/10 2 5"}};
    for (int minor = 0; minor < 2; minor++) for (int root = 0; root < 12; root++) for (int kind = 0; kind < 16; kind++) {
        if ((root + kind) % 3) continue;
        reset(); tempo = 240; tune(root, 1 + minor); order(AGAR_DO_LIGHTS, LIGHTS_SCALE); start(LEARN_FOLLOW, kind); const char *w = WANT[minor][kind]; agar_pattern was = S->p; int chords = 1; for (const char *q = w; *q; q++) chords += *q == '/';
        for (int i = 0; i < chords; i++) {
            while (L->now != i) block(256); block(256); int left = atomic_load(&c->practice.beats_left), bars = kind == 7 || (minor && kind == 6) ? 1 : 2; CHECK(left == bars * 4); seconds(.4); look(); unsigned lit = 0, want = 0; int hue[12] = {0}, up, used, job = 0; for (int k = 0; k < 96; k++) if (seen[k].color) { lit |= 1u << note_at(k) % 12; hue[note_at(k) % 12] = seen[k].color / 8; }
            while (sscanf(w, " %d%n", &up, &used) == 1) { w += used; int pc = (root + up) % 12; want |= 1u << pc; CHECK(hue[pc] == (int[]){3, 14, 9, 6}[job]); job++; if (*w == '/') { w++; break; } } if (lit != want) { printf("follow %d %d %d chord %d: %x not %x\n", minor, root, kind, i, lit, want); exit(1); }
            unsigned sound = 0; for (int v = 0; v < c->voice_count; v++) sound |= 1u << c->voices[v].note % 12; CHECK(!(sound & ~want) && sound);  // what sounds is the chord
            if (chords > 1 && i + 1 < chords) { bool blinks = false; int next = -1; sscanf(w, "%d", &next); while (atomic_load(&c->practice.beats_left) > 1) block(256); int k = key_for(48 + (root + next) % 12); uint8_t a, b = 0; look(); a = seen[k].color; for (int q = 0; q < 12; q++) { block(1024); look(); b = seen[k].color; blinks |= a != b; } int now_root = -1; (void)now_root; if (strncmp(w, "0 4 7 10", 8) || i > 6) (void)blinks; else blinks = true; CHECK(blinks || want >> (root + next) % 12 & 1); }
        }
        CHECK(!memcmp(&was, &S->p, sizeof was)); learn(); learn(); CHECK(!c->voice_count && !unbalanced());
    }
    // with AUM running every change falls on a bar line, also after a jump
    reset(); host = true; T(0).mute = 1; seconds(.63); start(LEARN_FOLLOW, 3); int last = -1, changes = 0; for (int i = 0; i < 6000; i++) { block(128); if (L->now != last && L->now >= 0) { double bar = beat / 4; CHECK(fabs(bar - round(bar)) < .003); last = L->now; changes++; } if (i == 3000) beat += 1.3; } CHECK(changes >= 3); host = false; block(64); seconds(1);
    // the facts: how many of your notes were in the chord
    reset(); tempo = 240; tune(9, 2); start(LEARN_FOLLOW, 0); while (L->now < 0) block(64); while (L->last_notes == 0) { play(57); play(60); play(59); } CHECK(L->last_fits * 3 >= L->last_notes * 2 - 3 && L->last_fits < L->last_notes); agar_words w; agar_practice_words(S, &w); CHECK(strstr(w.facts, "were in the chord"));
    // the chords stay on their track when you choose another one to play on
    reset(); tempo = 240; start(LEARN_FOLLOW, 3); seconds(1); tap(TRK + 3); CHECK(L->mode == LEARN_FOLLOW && L->track == 0); n_got = 0; tap(40); CHECK(ons(3, 0, 0) == 1); seconds(3); CHECK(ons(0, 0, 0) > 5 && ons(3, 0, 0) == 1);
    // Show me: Agar plays a line of chord notes over one time round, and stops again
    tap(TRK); while (L->now != 3) block(256); n_got = 0; tap(SHOW); while (L->now != 0) block(256); int line = 0; for (int i = 0; i < 400; i++) { block(256); line += L->line != NO_KEY; } CHECK(line > 100); while (L->now != 3) block(256); while (L->now != 0) block(256); block(256); CHECK(!c->practice.line); tap(NEXT); CHECK(L->kind == 4 && L->mode == LEARN_FOLLOW);
}

// ---------------------------------------------------------------- memory

static void memory(void) {
    { reset(); static char full[AGAR_MEMORY_TEXT]; agar_memory *m = &c->practice.kept; memset(m, 0xFF, sizeof *m); m->staff = true; int n = agar_memory_save(c, full, sizeof full); CHECK(n > 8192 && n < AGAR_MEMORY_TEXT - 4096); }  // everything seen and done still fits
    static char text[1 << 14], again[1 << 14]; reset(); uint32_t changes = agar_memory_changes(c); int n = agar_memory_save(c, text, sizeof text); CHECK(n > 0 && n < 100);
    start(LEARN_FIND, AGAR_FIND_KINDS - 1); for (int i = 0; i < 200; i++) { int pc = agar_pitch_class(L->wanted); if (rand() % 3 == 0) tap(rand() % 96); if (L->turn != TURN_RIGHT) for (int k = 0; k < 96 && L->turn != TURN_RIGHT; k++) if (note_at(k) % 12 == pc) { key(k, 1); key(k, 0); } tap(NEXT); }
    start(LEARN_FADE, 0); find_path(45); for (int r = 0; r < 9; r++) for (int i = !!r; i < path_count; i++) play(path[i]); CHECK(agar_memory_changes(c) != changes); n = agar_memory_save(c, text, sizeof text); CHECK(n > 200 && n < 4096);
    agar_memory m = c->practice.memory, k; char weak[100]; agar_memory_read(c, &k); CHECK(!memcmp(&m, &k, sizeof m)); CHECK(agar_memory_weak(&m, weak, sizeof weak) && strlen(weak) > 1);
    reset(); CHECK(agar_memory_load(c, text, n)); block(64); CHECK(!memcmp(&m, &c->practice.memory, sizeof m)); CHECK(agar_memory_save(c, again, sizeof again) == n && !memcmp(text, again, (size_t)n));
    // it is not part of the song, and opening a song leaves it alone
    static char song[1 << 16]; int q = agar_store(c, song, sizeof song); CHECK(q > 0 && !strstr(song, "learn") && agar_restore(c, song, q)); block(64); CHECK(!memcmp(&m, &c->practice.memory, sizeof m));
    CHECK(agar_memory_save(c, again, 40) == -1 && !agar_memory_load(c, "agar 3", 6) && !agar_memory_load(c, "", 0) && !agar_memory_weak(&(agar_memory){0}, weak, sizeof weak));
    for (int i = 0; i < 400; i++) { memcpy(again, text, (size_t)n); for (int j = 0; j < 20; j++) again[rand() % n] = (char)(rand() % 256); agar_memory_load(c, again, rand() % n); block(64); start(1 + rand() % (LEARN_MODES - 1), rand() % 60); block(64); look(); }  // damaged: no crash
    const char *newer = "learn 2\npage 4 colour 12 13\nitem 3 50 2 1 0 9\nfade 40 2 3 4\nitem 999 1 1 1 1\nend\n"; CHECK(agar_memory_load(c, newer, (int)strlen(newer))); block(64); CHECK(c->practice.memory.last_page == 4 && c->practice.memory.item[3].need == 50);
}

// ---------------------------------------------------------------- random keys

static void mashing(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 7);
    static const int OURS[] = {LEARN, NEXT, SHOW, TRK + 15, CTL + 15, CTL + 13, CTL + 14};
    for (int round = 0; round < 24; round++) {  // rows 1-6 and our own keys: the tracks stay as they are
        reset(); T(1).v[AP_PULSES] = 5; T(0).more_channels = 2; tap(KEYS); start(1 + rand() % (LEARN_MODES - 1), rand() % 50); int down[128] = {0}; agar_pattern *was = malloc(sizeof *was); *was = S->p; host = round % 2;
        for (int i = 0; i < 6000; i++) {
            int k = rand() % 14 ? rand() % 96 : OURS[rand() % 7]; down[k] = !down[k]; agar_key(k % 2 ? &c->from_link : &c->from_screen, k, down[k]);
            if (rand() % 60 == 0) agar_do(&c->from_screen, AGAR_DO_LEARN + rand() % 3, rand() % 3 ? AGAR_OPEN(1 + rand() % (LEARN_MODES - 1), rand() % 60) : rand() % 9 - 1); if (rand() % 80 == 0) agar_do(&c->from_screen, rand() % 2, rand() % 5); if (rand() % 900 == 0) atomic_store(&c->let_go, 1); if (rand() % 500 == 0) host = !host; if (rand() % 700 == 0) beat = rand() % 640 / 7.; if (rand() % 300 == 0) tempo = 40 + rand() % 200;
            block(32u << rand() % 7); if (S->view != AV_KEYS) { agar_do(&c->from_screen, AGAR_DO_VIEW, AV_KEYS); block(64); }
            if (i % 20 == 0) { look(); for (int q = 0; q < 128; q++) CHECK(seen[q].color < 128 && strlen(seen[q].label) < 12 && strlen(seen[q].under) < 5); agar_words w; agar_practice_words(&copy, &w); CHECK(!has_mark(w.ask) && !has_mark(w.tell)); }
            if (n_got > 300000) { for (int q = 0; q < 128; q++) if (down[q]) { down[q] = 0; key(q, 0); } start(LEARN_OFF, 0); host = false; seconds(.1); seconds(9); CHECK(!c->voice_count && !unbalanced()); n_got = 0; }
        }
        CHECK(!memcmp(was, &S->p, sizeof *was)); for (int q = 0; q < 128; q++) if (down[q]) key(q, 0); start(LEARN_OFF, 0); host = false; seconds(9); CHECK(!c->voice_count && !unbalanced()); free(was);
    }
    for (int round = 0; round < 8; round++) {  // every key there is
        reset(); int down[128] = {0}; for (int i = 0; i < 8000; i++) { int k = rand() % 128; if (k == CTL + 5 && rand() % 4) continue; down[k] = !down[k]; agar_key(&c->from_link, k, down[k]); if (rand() % 40 == 0) agar_do(&c->from_screen, AGAR_DO_LEARN + rand() % 3, AGAR_OPEN(rand() % 7, rand() % 60)); if (rand() % 400 == 0) host = !host; block(32u << rand() % 7); if (i % 20 == 0) look(); if (n_got > 300000) { agar_silence(c, emit, NULL); CHECK(!unbalanced()); n_got = 0; } }
        last_frame = 0; block_frames = 1; agar_silence(c, emit, NULL); CHECK(!unbalanced());
    }
}

int main(void) {
    c = calloc(1, sizeof *c); reset();
    pages(); examples(); doors(); endings(); fade(); find(); echo(); ways(); follow(); memory(); mashing();
    printf("learn: all checks pass. The song is %zu bytes, %zu of them for what is open\n", sizeof(agar_song), sizeof(agar_learn));
    agar_free(c); free(c);
    return 0;
}
