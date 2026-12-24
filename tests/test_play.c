// The games in the row Paizein, played to the end by somebody who only reads the words, sees the lights and hears the notes.
//   gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined core/*.c tests/test_play.c -lm -o /tmp/test_play && /tmp/test_play
#include "../core/practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static double now_, tempo = 120, beat;
static bool host;
typedef struct { double at; int note; } heard;
static heard got[6000];
static int count;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; if (!cable && b[0] == 0x90 && count < 6000) got[count++] = (heard){now_ + f / 48000., b[1]}; }
#define S (&c->song)
#define L (&c->song.learn)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [%s, level %d | %s | %s]\n", __LINE__, #__VA_ARGS__, agar_subject(L->kind), L->level, asks(), tells()); exit(1); } } while (0)
static const char *asks(void) { static agar_words w; agar_practice_words(S, &w); return w.ask; }
static const char *tells(void) { static agar_words w; agar_practice_words(S, &w); return w.tell; }
enum { NEXT = 114, SHOW = 120, LEVELS = 80 };
static void block(int frames) { agar_render(c, (uint32_t)frames, 48000, tempo, beat, host, emit, NULL); now_ += frames / 48000.; if (host) beat += frames * tempo / 60 / 48000; }
static void until(double t) { while (now_ < t) block(64); }
static void seconds(double t) { until(now_ + t); }
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); seconds(.03); key(k, 0); }
static void reset(int root, int scale) { agar_free(c); agar_init(c); now_ = beat = 0; count = 0; host = false; T(0).v[AP_ROOT] = (int16_t)root; T(0).v[AP_SCALE] = (int16_t)scale; for (int i = 1; i < 7; i++) T(i).v[AP_CHANNEL] = (int16_t)(i + 1); block(64); }
static agar_cell seen[128]; static agar_song copy;
static void look(void) { c->dirty = true; block(64); agar_look(c, &copy); agar_show(c, &copy, seen); }
static int mod(int a, int n) { return ((a % n) + n) % n; }
static int note_at(int k) { return 30 + 5 * (7 - k / 16) + k % 16; }
static int key_of(int pc, int rows) { for (;;) { int k = rand() % (rows * 16); if (note_at(k) % 12 == pc) return k; } }
static void start(int kind, int level) { agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_GAME, kind)); block(64); if (level > 1) tap(LEVELS + level - 1); CHECK(L->mode == LEARN_GAME && L->kind == kind && L->level == level); }
static int read_name(const char **p) { static const int UP[7] = {9, 11, 0, 2, 4, 5, 7}; if (**p < 'A' || **p > 'G') return -1; int pc = UP[*(*p)++ - 'A']; for (; **p == '#' || **p == 'b'; (*p)++) pc += **p == '#' ? 1 : -1; return mod(pc, 12); }
static void gone(void) { double end = now_ + 12; int asked = c->practice.asked; while (now_ < end && c->practice.asked == asked) block(64); CHECK(c->practice.asked == asked + 1); }  // the next question is there
static int lit(int from, int to, int color) { int n = 0; for (int k = from; k < to; k++) n += seen[k].color == color; return n; }
static void stay(int level) { if (L->level != level) { tap(LEVELS + level - 1); CHECK(L->level == level); } }

// ---------------------------------------------------------------- Catch, and Round the circle

static int wanted(int pc[16], bool *order) {
    const char *t = asks(); int n = 0; *order = !strstr(t, " and ");
    if (L->kind == ABOUT_NOTES) { if (L->staff) { static const int UP[7] = {0, 2, 4, 5, 7, 9, 11}; for (int i = 0; i < L->written; i++) pc[n++] = mod(UP[L->note[i].name.letter] + L->note[i].name.shift, 12); return n; } while (*t) { if (!strncmp(t, "and ", 4)) t += 4; pc[n++] = read_name(&t); CHECK(pc[n - 1] >= 0); if (*t == ' ') t++; } return n; }
    int step = strstr(t, "4ths") || strstr(t, "flat") ? 5 : 7;
    if (strstr(t, "each key adds")) { for (int i = 0; i < 6; i++) pc[n++] = mod((step == 7 ? 6 : 10) + step * i, 12); return n; }
    const char *q = strstr(t, " from ") + 6; int from = read_name(&q);
    if (strstr(t, "minors")) { for (int i = 0; i < 8; i++) pc[n++] = mod(from + 9 + step * i, 12); return n; }
    CHECK(sscanf(tells(), "%d notes", &n) == 1); for (int i = 0; i < n; i++) pc[i] = mod(from + step * (i + 1), 12); return n;
}
static void play_all(const int *pc, int n, bool order) { for (int i = 0; i < n; i++) { int at = order ? i : n - 1 - i; int done = L->done; count = 0; tap(key_of(pc[at], 4)); CHECK(count && L->done == done + 1); } CHECK(L->turn == TURN_RIGHT); }
static int against_the_clock(void) {
    int asked = 0; static const int KINDS[2] = {ABOUT_NOTES, ABOUT_KEYS};
    for (int k = 0; k < 2; k++) for (int level = 1; level <= agar_levels(LEARN_GAME, KINDS[k]); level++) {
        reset(rand() % 12, 1); agar_pattern was = S->p; start(KINDS[k], level); int pc[16]; bool order;
        look(); CHECK(!L->limit && lit(64, 80, AGAR_COLOR(6, 5)) == 16); seconds(25); CHECK(L->turn == TURN_YOURS && c->practice.asked == 1);  // no hurry with the first one
        for (int i = 0; i < 8; i++) {
            int n = wanted(pc, &order), streak = L->streak; CHECK(n == L->count); asked++; CHECK((L->limit > 0) == (c->practice.asked > 1)); if (L->limit) { look(); CHECK(lit(64, 80, AGAR_COLOR(6, 5)) > 12); }
            if (i == 5 && !L->limit) { play_all(pc, n, order); gone(); n = wanted(pc, &order); CHECK(L->limit); }
            if (i == 5) {  // too slow: it shows the key, and goes on
                double from = now_; look(); while (now_ < from + L->limit / 1000. * .8) block(256); look(); int left = lit(64, 80, AGAR_COLOR(1, 5)); CHECK(left > 1 && left < 5 && L->turn == TURN_YOURS); until(from + L->limit / 1000. + .1); CHECK(L->turn == TURN_WRONG && strstr(tells(), "Too late") && !L->streak && L->blink < 64 && note_at(L->blink) % 12 == pc[order ? 0 : 0]); look(); CHECK(lit(64, 80, AGAR_COLOR(0, 1)) == 16); gone(); stay(level); CHECK(L->turn == TURN_YOURS); continue;
            }
            if (i == 3) { int bad; do bad = rand() % 12; while (bad == pc[0] || bad == pc[n - 1]); tap(key_of(bad, 4)); CHECK(L->turn == TURN_WRONG && !L->streak); streak = -1; }
            play_all(pc, n, order); CHECK(L->streak == streak + 1); gone(); stay(level);
        }
        agar_do(&c->from_screen, AGAR_DO_LEARN, 0); block(64); seconds(2); CHECK(!c->voice_count && !memcmp(&was, &S->p, sizeof was));
    }
    return asked;
}

// ---------------------------------------------------------------- Closest

static int far_away(int a, int b) { int r = a / 16 - b / 16, x = a % 16 - b % 16; return r * r + x * x; }
static int closest(void) {
    static const char *const NAME[13] = {"", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th", "Octave"};
    int asked = 0, corrected = 0;
    for (int level = 1; level <= agar_levels(LEARN_GAME, ABOUT_INTERVALS); level++) {
        reset(0, 1); start(ABOUT_INTERVALS, level); int stood = -1;
        for (int i = 0; i < 30; i++) {
            int from = -1; for (int tries = 0; tries < 9 && from < 0; tries++) { look(); for (int k = 0; k < 64; k++) if (seen[k].color == AGAR_COLOR(3, 7)) { CHECK(from < 0); from = k; } if (from < 0) seconds(.08); } CHECK(from >= 0);  // a wave can hide it for a moment
            if (stood >= 0 && from != stood) CHECK(level < 4 && note_at(stood) + (level == 2 ? 3 : 1) > 80);  // only at the top it begins in another place
            const char *t = asks(); bool good[64] = {false}; int best = 1000, near = -1, far = -1, streak = L->streak;
            if (!strncmp(t, "The closest ", 12)) { t += 12; int pc = read_name(&t); for (int k = 0; k < 64; k++) good[k] = k != from && note_at(k) % 12 == pc; }
            else { int up = 0; for (int u = 1; u < 13; u++) if (!strncmp(t, NAME[u], strlen(NAME[u]))) up = u; CHECK(up); if (strstr(t, " down")) up = -up; if (level < 4) CHECK(up > 0); for (int k = 0; k < 64; k++) good[k] = note_at(k) == note_at(from) + up; }
            for (int k = 0; k < 64; k++) if (good[k] && far_away(k, from) < best) best = far_away(k, from), near = k; CHECK(near >= 0); for (int k = 0; k < 64; k++) if (good[k] && far_away(k, from) > best) far = k;
            asked++; bool miss = i % 5 == 4;
            if (miss && far >= 0) { tap(far); CHECK(L->turn == TURN_WRONG && strstr(tells(), "closer") && far_away(L->blink, from) == best); corrected++; } else if (miss) { int k; do k = rand() % 64; while (good[k] || k == from); tap(k); CHECK(L->turn == TURN_WRONG); }
            count = 0; tap(near); CHECK(L->turn == TURN_RIGHT && count && L->streak == (miss ? 0 : streak + 1)); stood = near; int was = L->level; gone(); if (L->level != was) stood = near; if (L->level != level) { stay(level); stood = -1; }
        }
    }
    CHECK(corrected > 10); return asked;
}

// ---------------------------------------------------------------- Pairs, by memory

static const struct { const char *name, *steps; } CHORDS[16] = {{"Major", "0 4 7"}, {"Minor", "0 3 7"}, {"Diminished", "0 3 6"}, {"Augmented", "0 4 8"}, {"Dominant 7th", "0 4 7 10"}, {"Major 7th", "0 4 7 11"}, {"Minor 7th", "0 3 7 10"}, {"Half diminished", "0 3 6 10"}, {"Diminished 7th", "0 3 6 9"}, {"Minor major 7th", "0 3 7 11"},
    {"Sus2", "0 2 7"}, {"Sus4", "0 5 7"}, {"Major 6th", "0 4 7 9"}, {"Minor 6th", "0 3 7 9"}, {"Dominant 9th", "0 2 4 7 10"}, {"Minor 9th", "0 2 3 7 10"}};
static unsigned set_of(const char *steps) { unsigned s = 0; int up, used; while (sscanf(steps, "%d%n", &up, &used) == 1) { s |= 1u << up; steps += used; } return s; }
static int turn_over(int card, bool turned) {  // which chord it is
    agar_field all[AGAR_FIELDS]; int n = agar_ear_fields(S, all); CHECK(card < n); count = 0; tap(all[card].key + rand() % 4 + rand() % all[card].high * 16); seconds(.2); agar_ear_fields(S, all);
    for (int q = 0; q < 16; q++) if (!strcmp(all[card].name, CHORDS[q].name) && !count) return q;
    CHECK(count >= 3); int low = 999; for (int i = 0; i < count; i++) low = got[i].note < low ? got[i].note : low; unsigned s = 0; for (int i = 0; i < count; i++) s |= 1u << mod(got[i].note - low, 12);
    for (int q = 0; q < (turned ? 10 : 16); q++) for (int by = 0; by < (turned ? 12 : 1); by++) { unsigned want = set_of(CHORDS[q].steps), t = 0; for (int k = 0; k < 12; k++) if (want >> k & 1) t |= 1u << mod(k - by, 12); if (t == s) return q; }
    CHECK(!"a chord"); return -1;
}
static int pairs(void) {
    int rounds = 0;
    for (int level = 1; level <= agar_levels(LEARN_GAME, ABOUT_CHORDS); level++) {
        reset(0, 1); start(ABOUT_CHORDS, level); static const int PAIRS[] = {4, 6, 8, 6, 8, 6, 8, 8};
        for (int i = 0; i < 6; i++) {
            agar_field all[AGAR_FIELDS]; int n = agar_ear_fields(S, all), known[16], left = n / 2, streak = L->streak, turns = 0, at = 0; bool found[16] = {false}, clumsy = i == 4; CHECK(n == 2 * PAIRS[level - 1] && L->count == n / 2); memset(known, -1, sizeof known);
            look(); for (int k = 0; k < 80; k++) CHECK(seen[k].color < 128 && (!seen[k].color || seen[k].color / 8 == 14)); for (int q = 0; q < n; q++) CHECK(!strcmp(all[q].name, "?"));  // nothing shows before
            for (int waste = 0; clumsy && waste < 3 * n && L->done < L->count - 2; waste++) { turn_over(rand() % n, level == 8); seconds(rand() % 2); if (!L->done) continue; }
            if (clumsy) { seconds(2); for (int q = 0; q < n; q++) found[q] = L->have >> q & 1; left = L->count - L->done; if (L->phrase[0] != NO_KEY) { int other = 0; while (found[other] || other == L->phrase[0]) other++; turn_over(other, level == 8); seconds(2); for (int q = 0; q < n; q++) found[q] = L->have >> q & 1; left = L->count - L->done; } }
            while (left) {
                int a = -1, b = -1; for (int x = 0; x < n; x++) for (int y = 0; y < x; y++) if (known[x] >= 0 && known[x] == known[y] && !found[x] && !found[y]) a = x, b = y;
                turns++;
                if (a >= 0) { turn_over(a, level == 8); turn_over(b, level == 8); CHECK(L->have >> a & 1 && L->have >> b & 1); found[a] = found[b] = true; left--; continue; }
                while (at < n && (known[at] >= 0 || found[at])) at++; CHECK(at < n); int first = at; known[first] = turn_over(first, level == 8); int mate = -1; for (int x = 0; x < n; x++) if (x != first && known[x] == known[first] && !found[x]) mate = x;
                if (mate < 0) { while (at < n && (known[at] >= 0 || found[at])) at++; if (at < n) { mate = at; known[mate] = turn_over(mate, level == 8); } else CHECK(false); } else turn_over(mate, level == 8);
                if (known[mate] == known[first]) { CHECK(L->have >> first & 1); found[first] = found[mate] = true; left--; } else { CHECK(!(L->have >> first & 1) && strstr(tells(), "Not the same")); if (rand() % 2) { seconds(2); CHECK(L->phrase[0] == NO_KEY); } }
            }
            CHECK(L->turn == TURN_RIGHT && L->done == L->count); if (!clumsy) CHECK(L->notes == turns && turns <= n + 1 && L->streak == streak + 1); else CHECK(L->streak == (L->notes > 2 * PAIRS[level - 1] + 1 ? 0 : streak + 1)); rounds++; look(); gone(); stay(level);
        }
    }
    reset(0, 1); start(ABOUT_CHORDS, 1); tap(SHOW); agar_field all[AGAR_FIELDS]; agar_ear_fields(S, all); CHECK(strcmp(all[0].name, "?") && L->told); gone(); agar_ear_fields(S, all); CHECK(!strcmp(all[0].name, "?") && !L->told);
    return rounds;
}

// ---------------------------------------------------------------- Tap it back, and find beat 1

static double each_step(void) { return 2. * 120 / tempo / L->row_steps; }
static int rhythms(void) {
    int bars = 0;
    for (int level = 1; level <= agar_levels(LEARN_GAME, ABOUT_RHYTHM); level++) for (int fast = 0; fast < 2; fast++) {
        reset(3, 1); tempo = fast ? 132 : 88; host = fast; T(0).mute = 1; start(ABOUT_RHYTHM, level);
        for (int i = 0; i < 7; i++) {
            int streak = L->streak, beats = level > 6;
            if (beats) {
                double from = now_ + (c->practice.from - c->clock) * 60 / tempo / 4, bar = 240 / tempo, one = from + (16 - c->practice.late) * bar / 16; while (one < now_ + .1) one += bar; look(); CHECK(L->turn == TURN_YOURS || L->turn == TURN_LISTEN);
                for (int k = 0; k < 6; k++) { seconds(.1); look(); CHECK(lit(64, 80, 7) == 0 && lit(64, 80, AGAR_COLOR(0, 1)) == 16); }  // row 5 doesn't tell
                while (one < now_ + .1) one += bar;
                if (i == 3) { until(one + bar / 2 + .02); tap(rand() % 64); CHECK(L->turn == TURN_WRONG && strstr(tells(), "beat 3") && !L->told); streak = -1; one += bar; until(one + bar * .25); tap(3); CHECK(L->told && strstr(tells(), "beat 2")); bool white = false; for (int k = 0; k < 40; k++) { seconds(.05); look(); white |= seen[64].color == 7; } CHECK(white); while (one < now_ + .05) one += bar; }
                until(one + (i % 3) * .03); tap(rand() % 64); CHECK(L->turn == TURN_RIGHT); bars++;
            } else {
                for (int again = 0; again < (i == 3 ? 2 : 1); again++) {
                    // Petri's bar: the high notes. Then the same one bar later, by fingers that are a little late and not quite even
                    double end = now_ + 9; while (L->now != 0 && now_ < end) block(64); count = 0; int from = 0; while (L->now == 0 && now_ < end) block(64); CHECK(L->now == 1 && L->turn == TURN_YOURS && !strcmp(asks(), "Your turn"));
                    double yours = now_ + (c->practice.from + 16 - c->clock) * 60 / tempo / 4, bar = 240 / tempo, at[16]; int hits = 0, high = 0; for (int k = from; k < count; k++) high = got[k].note > high ? got[k].note : high; for (int k = from; k < count; k++) if (got[k].note == high && hits < 16) at[hits++] = got[k].at + bar; CHECK(hits > 2);
                    (void)yours; bool lose = i == 3 && !again; double late = .02 + .02 * (i % 4), uneven = fmin(.02, each_step() * .12);
                    for (int k = lose; k < hits; k++) { until(at[k] + late + uneven * (rand() % 3 - 1)); key(rand() % 64, 1); key(5, 0); for (int q = 0; q < 64; q++) if (atomic_load(&c->down[q])) key(q, 0); }
                    until(yours + bar + .4); if (lose) { CHECK(L->turn == TURN_WRONG && !L->streak); look(); int blue = 0, yes = 0; for (int x = 0; x < 16; x++) blue += seen[x].color == AGAR_COLOR(9, 6), yes += seen[48 + x].color == AGAR_COLOR(6, 6); CHECK(blue == hits * (16 / L->row_steps) && yes <= blue); streak = -1; } else CHECK(L->turn == TURN_RIGHT);
                    bars++;
                }
            }
            CHECK(L->streak == streak + 1); gone(); stay(level);
        }
        // nobody there: it waits, and Again starts it
        if (level < 7) { seconds(9); CHECK(L->turn == TURN_WAIT && c->practice.cue_at == c->practice.cues); tap(92); seconds(.2); CHECK(c->practice.runs); }
    }
    tempo = 120; return bars;
}

// ---------------------------------------------------------------- Land on it

static int target(const char *chord, int level) {
    static const struct { const char *sign, *steps; } SIGNS[] = {{"maj7", "0 4 7 11"}, {"m7b5", "0 3 6 10"}, {"m7", "0 3 7 10"}, {"dim7", "0 3 6 9"}, {"dim", "0 3 6"}, {"m", "0 3 7"}, {"7", "0 4 7 10"}, {"", "0 4 7"}};
    int root = read_name(&chord), up[4], n = 0, used; const char *steps = NULL; CHECK(root >= 0); for (int i = 0; i < 8 && !steps; i++) if (!strcmp(chord, SIGNS[i].sign)) steps = SIGNS[i].steps; CHECK(steps);
    for (; sscanf(steps, "%d%n", &up[n], &used) == 1; steps += used) n++;
    int as = (int[]){1, 2, 3, 4, 1, 3, 4}[level - 1], which = as == 1 ? rand() % n : as == 2 ? 0 : as == 3 ? 1 : rand() % 2 ? 3 : 1; if (as == 4) CHECK(n == 4); return mod(root + up[which], 12);
}
static int landings(void) {
    int chords = 0;
    for (int level = 1; level <= agar_levels(LEARN_GAME, ABOUT_PROGRESSIONS); level++) for (int way = 0; way < 2; way++) {
        reset(rand() % 12, 1 + way); tempo = way ? 100 : 140; host = way; T(0).mute = 1; start(ABOUT_PROGRESSIONS, level);
        for (int i = 0; i < 4; i++) {
            agar_box box[AGAR_PARTS]; int n = agar_strip(S, box), streak = L->streak; CHECK(n == 8); bool lose = i == 2; double at0 = now_ + (c->practice.from - c->clock) * 60 / tempo / 4, bar = c->practice.bar * 60 / tempo / 4; CHECK(bar > 1.2);
            for (int k = 0; k < n; k++) {
                until(at0 + k * bar - (k % 3 == 2 ? .1 : -.1)); int pc = target(box[k].name, level); if (lose && k == 4) pc = mod(target(box[k].name, 2) + 1, 12); count = 0; tap(key_of(pc, 5)); CHECK(count);
                CHECK((L->have >> k & 1) == !(lose && k == 4) && (L->down >> k & 1) == (lose && k == 4)); agar_strip(S, box); CHECK(box[k].state == (lose && k == 4 ? BOX_WRONG : BOX_RIGHT)); chords++;
                until(at0 + (k + .6) * bar); uint16_t have = L->have; tap(rand() % 80); tap(rand() % 80); CHECK(L->have == have); look(); int shown = 0; for (int q = 0; q < 80; q++) shown += seen[q].color > 7; CHECK((level > 4) == !shown); CHECK(!strcmp(asks(), box[k].name));
            }
            until(at0 + n * bar + .1); if (lose) { CHECK(L->turn == TURN_WRONG && strstr(tells(), "7 of 8") && !L->streak); double end = now_ + 6; while (!c->practice.runs && now_ < end) block(64); CHECK(c->practice.runs && !L->have && !L->down); at0 = now_ + (c->practice.from - c->clock) * 60 / tempo / 4; for (int k = 0; k < n; k++) { until(at0 + k * bar + .05); tap(key_of(target(box[k].name, level), 5)); } until(at0 + n * bar + .1); CHECK(L->turn == TURN_RIGHT && L->streak == 0); }
            else CHECK(L->turn == TURN_RIGHT && L->streak == streak + 1);
            gone(); stay(level);
        }
        seconds(9 * 2.8 + 3); CHECK(L->turn == TURN_WAIT); tap(94); CHECK(c->practice.runs);
    }
    tempo = 120; host = false; return chords;
}

int main(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 3);
    c = calloc(1, sizeof *c); agar_init(c);
    int a = against_the_clock(), b = closest(), p = pairs(), r = rhythms(), l = landings();
    printf("play: all checks pass. %d questions against the clock, %d nearest keys, %d rounds of pairs, %d bars tapped, %d chords landed on\n", a, b, p, r, l);
    agar_free(c); free(c);
    return 0;
}
