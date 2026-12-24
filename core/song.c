// Tracks and parameters. How strong the shapes are is in engine.c.
#include "agar.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const AGAR_NOTE_NAMES[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const char *const DIVISION_NAMES[] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/2T", "1/4T", "1/8T", "1/16T", "1/32T"};
const double AGAR_DIVISIONS[12] = {16, 8, 4, 2, 1, .5, .25, 16. / 3, 8. / 3, 4. / 3, 2. / 3, 1. / 3};
static const char *const LENGTH_NAMES[] = {"1 bar", "2 bars", "3 bars", "4 bars", "5 bars", "6 bars", "7 bars", "8 bars", "Endless", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "16 bars"};
const double AGAR_LENGTHS[16] = {16, 32, 48, 64, 80, 96, 112, 128, INFINITY, 8, 4, 2, 1, .5, .25, 256};
static const char *const STYLE_NAMES[] = {"Poly Fixed", "Poly Ramp", "Poly Climb", "Poly Up Down", "Poly Climb Up Down", "Mono Fixed", "Mono Ramp", "Mono Climb", "Mono Up Down", "Mono Climb Up Down"};
static const char *const PHRASE_NAMES[] = {"Cad 1", "Cad 2", "Cad 3", "Cad 4", "Saw", "Tri", "Sine", "Pulse"};
static const char *const SCALE_NAMES[AGAR_SCALES] = {"Chrom", "Major", "Minor", "Penta", "Hira", "Iwato", "Tetra", "User",
    "Maj Penta", "Blues", "Harm Min", "Dorian", "Phrygian", "Lydian", "Mixolyd", "Locrian", "Mel Min", "Whole", "Dimin"};
static const char *const BAR_NAMES[] = {"1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars", "64 bars"};
static const char *const SPREAD_NAMES[] = {"x1", "x2", "x4"};
static const char *const TAIL_NAMES[] = {"Choke", "Tail"};
static const char *const DRIFT_NAMES[] = {"Same", "16 rounds", "12 rounds", "8 rounds", "6 rounds", "4 rounds", "3 rounds", "2 rounds", "Always new"};  // how long a step keeps its random amounts
static const char *const ORDER_NAMES[] = {"Up", "Down"};
static const char *const DIRECTION_NAMES[] = {"Forward", "Reverse", "Ping-pong"};
static const char *const TIE_NAMES[] = {"Off", "On"};
static const char *const FILL_NAMES[] = {"Always", "In Fill", "No Fill"};
static const char *const ROUND_NAMES[] = {"All", "1 of 2", "2 of 2", "1 of 3", "2 of 3", "3 of 3", "1 of 4", "2 of 4", "3 of 4", "4 of 4", "1 of 5", "2 of 5", "3 of 5", "4 of 5", "5 of 5", "1 of 6", "2 of 6", "3 of 6", "4 of 6", "5 of 6", "6 of 6", "1 of 7", "2 of 7", "3 of 7", "4 of 7", "5 of 7", "6 of 7", "7 of 7", "1 of 8", "2 of 8", "3 of 8", "4 of 8", "5 of 8", "6 of 8", "7 of 8", "8 of 8"};  // in the order of AGAR_ONE_OF
// Half steps above the root, one bit each. core/theory.c names the same notes; the tests compare the two.
static const uint16_t SCALES[AGAR_SCALES] = {0xFFF, 0xAB5, 0x5AD, 0x4A9, 0x18D, 0x463, 0x891, 0, 0x295, 0x4E9, 0x9AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0xAAD, 0x555, 0xB6D};
#define USER_SCALE 7

#define UPTO16 {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}
#define ONETO16 {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}
#define AROUND0 {-7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8}
#define PLAIN(id, name, lo, hi, normal, lock, unit, ...) {id, name, AGAR_PLAIN, lo, hi, normal, lock, 16, __VA_ARGS__, NULL, unit}
#define AROUND(id, name, lock) {id, name, AGAR_TWO_SIDED, -7, 8, 0, lock, 16, AROUND0, NULL, ""}
#define FAR(id, name, most, lock, ...) {id, name, AGAR_TWO_SIDED, -(most), most, 0, lock, 16, __VA_ARGS__, NULL, ""}
#define COUNT(names) (int)(sizeof names / sizeof *names)
#define CHOICE(id, name, names, normal, lock) {id, name, AGAR_CHOICE, 0, COUNT(names) - 1, normal, lock, COUNT(names) < 16 ? COUNT(names) : 16, UPTO16, names, ""}

const agar_param AGAR_PARAMS[AP_COUNT] = {
    [AP_STEPS] = PLAIN("steps", "Steps", 1, 64, 16, -1, "", {4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64}),
    [AP_PULSES] = PLAIN("pulses", "Pulses", 0, 64, 0, -1, "", ONETO16),
    [AP_ROTATE] = PLAIN("rotate", "Rotate", 0, 63, 0, -1, "", UPTO16),
    [AP_DIVISION] = CHOICE("division", "Division", DIVISION_NAMES, 4, -1),
    [AP_CYCLES] = PLAIN("cycles", "Cycles", 1, 16, 1, -1, "", ONETO16),
    [AP_REPEATS] = PLAIN("repeats", "Repeats", 0, AGAR_ENDLESS, 0, AL_REPEATS, "", {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, AGAR_ENDLESS}),
    [AP_RAMP] = AROUND("ramp", "Ramp", AL_RAMP),
    [AP_TIME] = CHOICE("time", "Time", DIVISION_NAMES, 5, AL_TIME),
    [AP_PACE] = AROUND("pace", "Pace", AL_PACE),
    [AP_VOICING] = AROUND("voicing", "Voicing", AL_VOICING),
    [AP_STYLE] = CHOICE("style", "Style", STYLE_NAMES, 0, AL_STYLE),
    [AP_RANGE] = FAR("range", "Range", 15, AL_RANGE, {-14, -9, -7, -5, -3, -2, -1, 0, 1, 2, 3, 4, 5, 7, 9, 14}),
    [AP_PHRASE] = CHOICE("phrase", "Phrase", PHRASE_NAMES, 4, -1),
    [AP_VELOCITY] = PLAIN("velocity", "Velocity", 1, 127, 95, AL_VELOCITY, "", {7, 15, 23, 31, 39, 47, 55, 63, 71, 79, 87, 95, 103, 111, 119, 127}),
    [AP_PROBABILITY] = AROUND("probability", "Probability", AL_PROBABILITY),
    [AP_SUSTAIN] = PLAIN("sustain", "Sustain", 5, 400, 100, AL_SUSTAIN, "%", {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 125, 150, 200, 250, 300, 400}),
    [AP_TIMING] = AROUND("timing", "Timing", AL_TIMING),
    [AP_DELAY] = FAR("delay", "Delay", 96, -1, {-96, -48, -24, -12, -6, -3, -1, 0, 1, 3, 6, 12, 24, 48, 72, 96}),
    [AP_PITCH] = AROUND("pitch", "Transpose", AL_PITCH),
    [AP_SCALE] = CHOICE("scale", "Scale", SCALE_NAMES, 2, -1),
    [AP_ROOT] = CHOICE("root", "Root", AGAR_NOTE_NAMES, 9, -1),
    [AP_CHANNEL] = PLAIN("channel", "MIDI channel", 1, 16, 1, -1, "", ONETO16),
    [AP_RANDOM] = PLAIN("random", "Random notes", 0, 15, 0, -1, "", UPTO16),
    [AP_LENGTH] = CHOICE("length", "Length", LENGTH_NAMES, 8, -1),
    [AP_PHRASE_LENGTH] = CHOICE("phraselength", "Phrase length", BAR_NAMES, 2, -1),
    [AP_TIMING_SPREAD] = CHOICE("timingspread", "Timing spread", SPREAD_NAMES, 0, -1),
    [AP_TAIL] = CHOICE("tail", "Repeats", TAIL_NAMES, 0, -1),
    [AP_ORDER] = CHOICE("order", "Notes run", ORDER_NAMES, 0, -1),
    [AP_RANDOM_VELOCITY] = PLAIN("randomvelocity", "Random velocity", 0, 15, 0, -1, "", UPTO16),
    [AP_RANDOM_SUSTAIN] = PLAIN("randomsustain", "Random length", 0, 15, 0, -1, "", UPTO16),
    [AP_DRIFT] = CHOICE("drift", "Drift", DRIFT_NAMES, 0, -1),
    [AP_DIRECTION] = CHOICE("direction", "Direction", DIRECTION_NAMES, 0, -1),
    [AP_ROUNDS] = {"rounds", "Rounds", AGAR_CHOICE, 0, 35, 0, AL_ROUNDS, 16, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 20, 28, 31, 33, 35}, ROUND_NAMES, ""},
    [AP_FILL] = CHOICE("fill", "Fill", FILL_NAMES, 0, AL_FILL),
    [AP_TIE] = CHOICE("tie", "Tie", TIE_NAMES, 0, AL_TIE),  // only ever for single steps
    [AP_SOUND] = PLAIN("sound", "Sound", 0, AGAR_SOUNDS - 1, 0, -1, "", UPTO16),
#define SHAPE(id, name, normal) PLAIN(id, name, 0, 100, normal, -1, "%", {0, 7, 13, 20, 27, 33, 40, 47, 53, 60, 67, 73, 80, 87, 93, 100})
    [AP_HARMONICS] = SHAPE("harmonics", "Harmonics", 50), [AP_TIMBRE] = SHAPE("timbre", "Timbre", 50), [AP_MORPH] = SHAPE("morph", "Morph", 50), [AP_DECAY] = SHAPE("decay", "Decay", 50),
    [AP_HOLD] = SHAPE("hold", "Hold", 50), [AP_COLOR] = SHAPE("color", "Color", 50), [AP_BLEND] = SHAPE("blend", "Blend", 50), [AP_LEVEL] = SHAPE("level", "Level", 100),
};

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }

void agar_format(int param, int value, char *out, size_t size) {
    const agar_param *p = &AGAR_PARAMS[param];
    if (param == AP_PROBABILITY) {
        if (!value) snprintf(out, size, "All play");
        else snprintf(out, size, "%s %d%%", value > 0 ? "All" : "Pls", (int)lround((1 - abs(value) / (value > 0 ? 8. : 7.)) * 100));
    } else if (param == AP_REPEATS && value == AGAR_ENDLESS) {
        snprintf(out, size, "Endless");
    } else if (param == AP_DELAY && value) {  // note values where there is one, else parts of a 1/16
        static const struct { int is; const char *name; } NAMES[] = {{96, "1/4"}, {72, "3/16"}, {48, "1/8"}, {24, "1/16"}, {12, "1/32"}, {6, "1/64"}};
        const char *name = NULL;
        for (int i = 0; i < 6; i++) if (NAMES[i].is == abs(value)) name = NAMES[i].name;
        if (name) snprintf(out, size, "%c%s", value < 0 ? '-' : '+', name);
        else snprintf(out, size, "%+d%%", (int)lround(value * 100 / 24.));
    } else if (param == AP_SOUND) {
        snprintf(out, size, "%s", AGAR_SOUND[clamp(value, 0, AGAR_SOUNDS - 1)].name);
    } else if (p->kind == AGAR_CHOICE) {
        snprintf(out, size, "%s", p->choices[clamp(value, 0, p->hi)]);
    } else {
        snprintf(out, size, p->kind == AGAR_TWO_SIDED && value > 0 ? "+%d%s" : "%d%s", value, p->unit);
    }
}

int agar_home(const agar_track *t) { return 60 + mod(t->v[AP_ROOT] + 6, 12) - 6; }

void agar_track_reset(agar_track *t, int index) {
    memset(t, 0, sizeof *t);
    for (int i = 0; i < AP_COUNT; i++) t->v[i] = (int16_t)AGAR_PARAMS[i].normal;
    t->v[AP_CHANNEL] = (int16_t)(index + 1);
    t->user_scale = SCALES[3];
    t->seed = (uint16_t)(index * 7919 + 1);
    t->notes[0] = (uint8_t)agar_home(t);
    t->note_count = 1;
}

void agar_song_reset(agar_song *s) {
    memset(s, 0, sizeof *s);
    s->help_key = -1;
    for (int i = 0; i < AGAR_TRACKS; i++) agar_track_reset(&s->p.t[i], i);
    // Something to hear at once: a small arpeggio in A minor on track 1.
    agar_track *t = &s->p.t[0];
    t->v[AP_PULSES] = 7;
    t->v[AP_SUSTAIN] = 80;
    t->v[AP_STYLE] = 5;
    t->notes[0] = 57; t->notes[1] = 60; t->notes[2] = 64;
    t->note_count = 3;
    s->step = s->next_sheet = s->cycle = -1;
    s->wait = 2;
    s->count_in = 1;
    s->click = true;
    s->octave = 3;
    snprintf(s->title, sizeof s->title, "Track 1");
    snprintf(s->detail, sizeof s->detail, "Press play in AUM, or the Play key when AUM is stopped");
}

int agar_slot(const agar_track *t, int step) {
    int n = t->v[AP_STEPS];
    return step < n ? mod(step - t->v[AP_ROTATE], n) : step;
}

bool agar_changed(const agar_track *t, int step) { return step >= 0 && step < t->v[AP_STEPS] && t->locked[agar_slot(t, step)] & ~(1u << AL_NOTES | 1u << AL_TIE); }
bool agar_own(const agar_track *t, int step) { return step >= 0 && t->locked[agar_slot(t, step)] >> AL_NOTES & 1; }

int agar_get(const agar_track *t, int param, int step) {
    int lock = AGAR_PARAMS[param].lock, j = step < 0 || lock < 0 ? -1 : agar_slot(t, step);
    return j >= 0 && t->locked[j] >> lock & 1 ? t->lock[j][lock] : t->v[param];
}

// All notes go together, so nothing changes between them. If one of them would leave the range of MIDI, the track lands an
// octave nearer. If that is no help either, it stays, and its notes go to the nearest ones of the scale.
static bool can_go(const agar_track *t, int by) {
    for (int i = 0; i < t->note_count; i++) if (t->notes[i] + by < 0 || t->notes[i] + by > 127) return false;
    for (int j = 0; j < AGAR_STEPS; j++)
        for (int i = 0; t->locked[j] >> AL_NOTES & 1 && i < t->lock_note_count[j]; i++)
            if (t->lock_notes[j][i].pitch + by < 0 || t->lock_notes[j][i].pitch + by > 127) return false;
    return true;
}
int agar_transpose(agar_track *t, int by) {
    if (!can_go(t, by)) by += by > 0 ? -12 : 12;
    if (!by || !can_go(t, by)) return 0;
    for (int i = 0; i < t->note_count; i++) t->notes[i] = (uint8_t)(t->notes[i] + by);
    for (int j = 0; j < AGAR_STEPS; j++)
        for (int i = 0; t->locked[j] >> AL_NOTES & 1 && i < t->lock_note_count[j]; i++) t->lock_notes[j][i].pitch = (uint8_t)(t->lock_notes[j][i].pitch + by);
    return by;
}

// A new root takes the whole track to the new key. How far goes by agar_home, not by the shortest way: so a root always
// gives the same notes, whatever roots were tried in between.
static void new_root(agar_track *t, int root) {
    int from = agar_home(t);
    t->v[AP_ROOT] = (int16_t)root;
    int by = agar_transpose(t, agar_home(t) - from);
    if (t->turned) t->moved = (int16_t)(t->moved + by);
}

void agar_set(agar_track *t, int param, int step, int value) {
    const agar_param *p = &AGAR_PARAMS[param];
    value = clamp(value, p->lo, p->hi);
    if (param == AP_PULSES || param == AP_STEPS)  // generated hits that were taken out come back
        for (int i = 0; i < AGAR_STEPS; i++) if (t->hand[i] < 0) t->hand[i] = 0;
    if (step >= 0 && p->lock >= 0) {
        int j = agar_slot(t, step);
        t->locked[j] |= (uint16_t)(1u << p->lock);
        t->lock[j][p->lock] = (int16_t)value;
    } else if (param == AP_ROOT) {
        new_root(t, value);
    } else {
        t->v[param] = (int16_t)value;
    }
}

static int taken_out(const agar_track *t) {
    int n = 0;
    for (int i = 0; i < t->v[AP_STEPS]; i++) n += t->hand[i] < 0;
    return n;
}

bool agar_tied(const agar_track *t, int step) {
    if (step < 0 || step >= t->v[AP_STEPS]) return false;
    int j = agar_slot(t, step);
    return t->locked[j] >> AL_TIE & 1 && t->lock[j][AL_TIE];
}

bool agar_hit(const agar_track *t, int step) { return agar_struck(t, step) && !agar_tied(t, step); }

bool agar_struck(const agar_track *t, int step) {
    int n = t->v[AP_STEPS];
    if (step < 0 || step >= n) return false;
    int j = agar_slot(t, step);
    if (t->hand[j]) return t->hand[j] > 0;
    int q = clamp(t->v[AP_PULSES] + taken_out(t), 0, n);  // the others stay where they are when one is taken out
    return q > 0 && j * q % n < q;                        // spread as evenly as possible
}

// ---------------------------------------------------------------- which way it runs, and which rounds a step plays in

void agar_which_round(int value, int *which, int *count) {
    *count = 1;
    while (*count < 8 && AGAR_ONE_OF(1, *count + 1) <= value) ++*count;
    *which = *count < 2 ? 1 : value - AGAR_ONE_OF(1, *count) + 1;
}

bool agar_backwards(const agar_track *t, int64_t pass) { return t->v[AP_DIRECTION] == REVERSE || (t->v[AP_DIRECTION] == PING_PONG && pass & 1); }

int agar_step_at(const agar_track *t, int place, int64_t pass) { return agar_backwards(t, pass) ? t->v[AP_STEPS] - 1 - place : place; }

static int places(const agar_track *t) {  // how many steps there is time for before Length starts the track over
    double n = AGAR_LENGTHS[t->v[AP_LENGTH]] / AGAR_DIVISIONS[t->v[AP_DIVISION]];
    return n > 1e6 ? 0 : (int)fmax(ceil(n - 1e-6), 1);  // 0: no end
}

// A long Length has room for several passes. They are counted on, so Ping-pong turns round in the next one as well.
int64_t agar_pass_number(const agar_track *t, double start) {
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]], loop = AGAR_LENGTHS[t->v[AP_LENGTH]];
    int n = t->v[AP_STEPS], room = places(t);
    if (!room) return (int64_t)floor(start / (n * len) + 1e-6);
    double turn = floor(start / loop + 1e-9);
    return (int64_t)turn * ((room + n - 1) / n) + (int64_t)floor((start - turn * loop) / len + 1e-6) / n;
}

bool agar_due(const agar_track *t, int step, int64_t round, bool fill) {
    int rounds = agar_get(t, AP_ROUNDS, step), only = agar_get(t, AP_FILL, step), which, count;
    if (only && fill != (only == FILL_ONLY)) return false;
    if (!rounds) return true;
    agar_which_round(rounds, &which, &count);
    return ((round % count) + count) % count == which - 1;
}

double agar_held(const agar_track *t, double start, bool fill) {
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]], loop = AGAR_LENGTHS[t->v[AP_LENGTH]], at = start;
    for (int i = 0; i < 2 * t->v[AP_STEPS]; i++) {  // there and back with Ping-pong
        double next = at + len, turn = isinf(loop) ? 0 : floor(at / loop + 1e-6) * loop;
        if (!isinf(loop) && next > turn + loop - 1e-6) next = turn = turn + loop;  // Length starts the track over
        int place = (int)((int64_t)floor((next - turn) / len + 1e-6) % t->v[AP_STEPS]);
        if (isinf(loop)) place = (int)((((int64_t)floor(next / len + 1e-6)) % t->v[AP_STEPS] + t->v[AP_STEPS]) % t->v[AP_STEPS]);
        int step = agar_step_at(t, place, agar_pass_number(t, next));
        if (!agar_tied(t, step) || !agar_due(t, step, agar_round(t, next), fill)) break;
        at = next;
    }
    return at - start;
}

void agar_unheard(const agar_track *t, int *from, int *to) {
    int n = t->v[AP_STEPS], room = places(t), way = t->v[AP_DIRECTION];
    if (!room || room > n) room = n;
    *from = way == REVERSE ? 0 : room;
    *to = way == FORWARD ? n : n - room;
    if (*to < *from) *to = *from;
}

uint16_t agar_scale(const agar_track *t) {
    unsigned s = t->v[AP_SCALE] == USER_SCALE ? t->user_scale : SCALES[t->v[AP_SCALE]];
    int r = t->v[AP_ROOT];
    s = (s << r | s >> (12 - r)) & 0xFFF;
    return (uint16_t)(s ? s : 0xFFF);
}

static bool in_scale(int n, uint16_t s) { return s >> mod(n, 12) & 1; }

int agar_nearest(int n, uint16_t s) {
    for (int d = 0; d < 12; d++) {
        if (in_scale(n + d, s)) return n + d;
        if (in_scale(n - d, s)) return n - d;
    }
    return n;
}

void agar_sort(int *n, int count) {
    for (int i = 1; i < count; i++)
        for (int j = i; j > 0 && n[j] < n[j - 1]; j--) { int x = n[j]; n[j] = n[j - 1]; n[j - 1] = x; }
}

int agar_shift(int n, int d, uint16_t s) {
    n = agar_nearest(n, s);
    int u = d < 0 ? -1 : 1;
    for (int i = abs(d); i > 0; i--) do n += u; while (!in_scale(n, s));
    return n;
}

int agar_pool(const agar_track *t, int step, int out[AGAR_POOL]) {
    int j = agar_own(t, step) ? agar_slot(t, step) : -1;
    int n = j >= 0 ? t->lock_note_count[j] : t->note_count, up = agar_get(t, AP_PITCH, step);
    uint16_t s = agar_scale(t);
    for (int i = 0; i < n; i++) out[i] = agar_shift(j >= 0 ? t->lock_notes[j][i].pitch : t->notes[i], up, s);
    return n;
}

// The length and loudness of a step's new note. The notes that stay keep theirs. A chord that changes note by note
// keeps them in order, and a note that is added gets as long as the longest one.
static agar_note alike(const agar_note *old, int was, int count, int i, int pitch) {
    agar_note like = {.steps = 1};
    if (was == count) like = old[i];
    else for (int k = 0; k < was; k++) {
        if (old[k].pitch == pitch) { like = old[k]; break; }
        if (old[k].steps > like.steps) like.steps = old[k].steps;
    }
    like.pitch = (uint8_t)pitch;
    return like;
}

void agar_set_pool(agar_track *t, int step, const int *heard, int count) {
    int up = agar_get(t, AP_PITCH, step);
    uint16_t s = agar_scale(t);
    int j = step >= 0 ? agar_slot(t, step) : -1, was = agar_own(t, step) ? t->lock_note_count[j] : 0;
    agar_note old[AGAR_POOL];
    if (j >= 0) memcpy(old, t->lock_notes[j], sizeof old);
    if (count > AGAR_POOL) count = AGAR_POOL;
    for (int i = 0; i < count; i++) {
        int n = agar_shift(heard[i], -up, s);
        while (n > 127) n -= 12;
        while (n < 0) n += 12;
        if (j >= 0) t->lock_notes[j][i] = alike(old, was, count, i, n);
        else t->notes[i] = (uint8_t)n;
    }
    if (j >= 0) {
        t->locked[j] |= 1u << AL_NOTES;
        t->lock_note_count[j] = (uint8_t)count;
    } else {
        t->note_count = (uint8_t)count;
        t->harmony_at = 0;
    }
}

// Cadences 1-4, measured from the drawings in the manual: one level per quarter. Then four waves, drawn as four repeats.
static double wave(int shape, double x) {
    double y = fmod(x * 4, 1);
    switch (shape) {
        case 4: return 2 * y - 1;
        case 5: return y < .5 ? 4 * y - 1 : 3 - 4 * y;
        case 6: return sin(2 * 3.14159265358979 * y);
        default: return y < .5 ? 1 : -1;
    }
}
double agar_phrase(int shape, double x) {
    static const double CADENCE[4][4] = {{0, .46, 1, 1}, {0, 0, .41, .85}, {0, .49, -.98, -.24}, {0, .17, -1, -.71}};
    return shape < 4 ? CADENCE[shape][(int)(x * 4) & 3] : wave(shape, x);
}

// ---------------------------------------------------------------- saving
// Words, one track or step per line. Anything at its normal value is left out, and unknown words are skipped,
// so older and newer versions can read each other's sessions.

typedef struct { char *out; int size, at; bool full; } writer;
static void put(writer *w, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void put(writer *w, const char *format, ...) {
    if (w->full) return;
    va_list a;
    va_start(a, format);
    int n = vsnprintf(w->out + w->at, (size_t)(w->size - w->at), format, a);
    va_end(a);
    if (n < 0 || n >= w->size - w->at) w->full = true;
    else w->at += n;
}

static void put_notes(writer *w, const agar_note *q, int n, const agar_curve *curves) {  // lengths and velocities only if there is something to tell
    bool lasts = false, louder = false;
    put(w, " notes %d", n);
    for (int k = 0; k < n; k++) { put(w, " %d", q[k].pitch); lasts |= q[k].steps > 1; louder |= q[k].louder != 0; }
    if (lasts) { put(w, " long %d", n); for (int k = 0; k < n; k++) put(w, " %d", q[k].steps); }
    if (louder) { put(w, " louder %d", n); for (int k = 0; k < n; k++) put(w, " %d", q[k].louder); }
    bool bent = false;
    for (int k = 0; k < n; k++) bent |= curves && q[k].curve;
    if (bent) { put(w, " curves %d", n); for (int k = 0; k < n; k++) put(w, " %d", q[k].curve); }
}

static void put_pattern(writer *w, const agar_pattern *p, const agar_curve *curves, bool used[AGAR_CURVES]) {
    for (int i = 0; i < AGAR_TRACKS; i++) {
        const agar_track *t = &p->t[i];
        put(w, "track %d", i);
        for (int k = 0; k < AP_COUNT; k++)
            if (t->v[k] != (k == AP_CHANNEL ? i + 1 : AGAR_PARAMS[k].normal)) put(w, " %s %d", AGAR_PARAMS[k].id, t->v[k]);
        if (t->mute) put(w, " mute 1");
        if (t->more_channels) put(w, " morechannels %d", t->more_channels);
        if (t->input) put(w, " input %d", t->input);
        if (t->mpe) put(w, " mpe 1");
        if (t->seed != (uint16_t)(i * 7919 + 1)) put(w, " seed %d", t->seed);
        put(w, " userscale %d harmonyat %d notes %d", t->user_scale, t->harmony_at, t->note_count);
        for (int k = 0; k < t->note_count; k++) put(w, " %d", t->notes[k]);
        for (int j = 0; j < 16; j++) {  // each value is one word, so a version that doesn't know rounds skips it
            if (!t->cycle_has[j]) continue;
            put(w, "\nround %d", j);
            for (int k = 0; k < AP_COUNT; k++) if (t->cycle_has[j] >> k & 1) put(w, " %s=%d", AGAR_PARAMS[k].id, t->cycle[j][k]);
        }
        put(w, "\n");
        for (int j = 0; j < AGAR_STEPS; j++) {
            if (!t->hand[j] && !t->locked[j]) continue;
            put(w, "step %d", j);
            if (t->hand[j]) put(w, " hand %d", t->hand[j]);
            for (int k = 0; k < AP_COUNT; k++) {
                int l = AGAR_PARAMS[k].lock;
                if (l >= 0 && t->locked[j] >> l & 1) put(w, " %s %d", AGAR_PARAMS[k].id, t->lock[j][l]);
            }
            if (t->locked[j] >> AL_NOTES & 1) {
                put_notes(w, t->lock_notes[j], t->lock_note_count[j], curves);
                for (int k = 0; k < t->lock_note_count[j]; k++) used[t->lock_notes[j][k].curve % AGAR_CURVES] = true;
            }
            put(w, "\n");
        }
    }
}

int agar_save(const agar_song *s, char *out, int size) { return agar_save_all(s, NULL, NULL, out, size); }
int agar_save_all(const agar_song *s, const agar_curve *curves, const agar_library *others, char *out, int size) {
    bool used[AGAR_CURVES] = {false};
    writer w = {out, size, 0, size < 1};
    put(&w, "agar 4\ncurrent %d lights %d", s->cur, s->lights + 1);
    if (s->sheet) put(&w, " sheet %d", s->sheet);
    if (s->wait != 2) put(&w, " wait %d", s->wait);
    if (s->count_in != 1) put(&w, " countin %d", s->count_in);
    if (!s->click) put(&w, " click 0");
    put(&w, "\n");
    put_pattern(&w, &s->p, curves, used);
    for (int k = 0; others && k < AGAR_SHEETS; k++) {  // all the curves come before the first end, where every version finds them
        if (k == s->sheet || !(s->full[k / 16] >> k % 16 & 1)) continue;
        for (int i = 0; i < AGAR_TRACKS; i++) for (int j = 0; j < AGAR_STEPS; j++)
            for (int n = 0; others->p[k].t[i].locked[j] >> AL_NOTES & 1 && n < others->p[k].t[i].lock_note_count[j] && n < AGAR_POOL; n++) used[others->p[k].t[i].lock_notes[j][n].curve % AGAR_CURVES] = true;
    }
    for (int i = 1; curves && i < AGAR_CURVES; i++) {
        if (!used[i] || !curves[i].count || w.full) continue;
        int n = agar_curve_text(&curves[i], i, w.out + w.at, w.size - w.at);
        if (n < 0) w.full = true; else w.at += n;
    }
    put(&w, "end\n");
    for (int k = 0; others && k < AGAR_SHEETS; k++) {  // older versions stop reading before this
        if (k == s->sheet || !(s->full[k / 16] >> k % 16 & 1)) continue;
        put(&w, "pattern %d\n", k);
        put_pattern(&w, &others->p[k], curves, used);
        put(&w, "end\n");
    }
    return w.full ? -1 : w.at;
}

typedef struct { const char *at, *end; } reader;
static bool word(reader *r, char out[24]) {
    while (r->at < r->end && (*r->at == ' ' || *r->at == '\n' || *r->at == '\r')) r->at++;
    int n = 0;
    while (r->at < r->end && *r->at != ' ' && *r->at != '\n' && *r->at != '\r') {
        if (n < 23) out[n++] = *r->at;
        r->at++;
    }
    out[n] = 0;
    return n > 0;
}
static int number(reader *r) {
    char w[24];
    return word(r, w) ? clamp((int)strtol(w, NULL, 10), -100000, 100000) : 0;
}
static int read_notes(reader *r, uint8_t *notes) {
    int n = clamp(number(r), 0, AGAR_POOL);
    for (int i = 0; i < n; i++) notes[i] = (uint8_t)clamp(number(r), 0, 127);
    return n;
}

static void read_own(reader *r, const char *what, agar_track *t, int step) {  // one step's notes, then how long and how loud they are
    agar_note *q = t->lock_notes[step];
    if (!strcmp(what, "notes")) {
        uint8_t pitch[AGAR_POOL];
        int n = read_notes(r, pitch);
        for (int i = 0; i < n; i++) q[i] = (agar_note){.pitch = pitch[i], .steps = 1};
        t->lock_note_count[step] = (uint8_t)n;
        t->locked[step] |= 1u << AL_NOTES;
        return;
    }
    for (int i = 0, n = clamp(number(r), 0, AGAR_POOL); i < n; i++) {
        int v = number(r);
        if (!strcmp(what, "long")) q[i].steps = (uint8_t)clamp(v, 1, AGAR_STEPS);
        else if (!strcmp(what, "curves")) q[i].curve = (uint16_t)clamp(v, 0, AGAR_CURVES - 1);
        else q[i].louder = (int8_t)clamp(v, -126, 126);
    }
}

// Before version 4 Rotate moved the hits, but not what a step had for itself. Everything stays where it was heard.
static void by_slot(agar_track *t) {
    const agar_track was = *t;
    for (int i = 0; i < AGAR_STEPS; i++) {
        int j = agar_slot(t, i);
        t->locked[j] = was.locked[i];
        memcpy(t->lock[j], was.lock[i], sizeof t->lock[j]);
        memcpy(t->lock_notes[j], was.lock_notes[i], sizeof t->lock_notes[j]);
        t->lock_note_count[j] = was.lock_note_count[i];
    }
}

static void read_round(reader *r, agar_track *t) {  // what one round has for itself: words like pulses=5
    int k = clamp(number(r), 0, 15);
    for (;;) {
        reader before = *r;
        char w[24], *is;
        if (!word(r, w)) return;
        if (!(is = strchr(w, '='))) { *r = before; return; }
        *is = 0;
        for (int p = 0; p < AP_COUNT; p++) {
            if (strcmp(w, AGAR_PARAMS[p].id) || !agar_cycled(p)) continue;
            t->cycle[k][p] = (int16_t)clamp((int)strtol(is + 1, NULL, 10), AGAR_PARAMS[p].lo, AGAR_PARAMS[p].hi);
            t->cycle_has[k] |= 1ull << p;
        }
    }
}

// Up to the word "end". s: gets what belongs to the whole song, NULL for a pattern that isn't playing.
static void read_pattern(reader *r, agar_pattern *p, agar_song *s, agar_curve *curves, int version) {
    char w[24];
    for (int i = 0; i < AGAR_TRACKS; i++) {
        agar_track_reset(&p->t[i], i);
        if (version < 3) p->t[i].v[AP_LENGTH] = 0;  // 1 bar was the normal length
    }
    agar_track *t = &p->t[0], spare;  // tracks we don't have are read, but not kept
    int step = -1;
    while (word(r, w) && strcmp(w, "end")) {
        if (s && !strcmp(w, "current")) { s->cur = clamp(number(r), 0, AGAR_TRACKS - 1); continue; }
        if (s && !strcmp(w, "lights")) { s->lights = clamp(number(r) - 1, 0, LIGHTS_COUNT - 1); continue; }  // 0 was a layout of its own once: five notes
        if (s && !strcmp(w, "sheet")) { s->sheet = clamp(number(r), 0, AGAR_SHEETS - 1); s->bank = s->sheet / 16; continue; }
        if (s && !strcmp(w, "wait")) { s->wait = clamp(number(r), 0, AGAR_WAIT_COUNT - 1); continue; }
        if (s && !strcmp(w, "countin")) { s->count_in = clamp(number(r), 0, 4); continue; }
        if (s && !strcmp(w, "click")) { s->click = number(r) != 0; continue; }
        if (!strcmp(w, "track")) {
            int i = number(r);
            t = i >= 0 && i < AGAR_TRACKS ? &p->t[i] : &spare;
            if (t == &spare) agar_track_reset(t, 0);
            step = -1;
            continue;
        }
        if (!strcmp(w, "step")) { step = clamp(number(r), 0, AGAR_STEPS - 1); continue; }
        if (!strcmp(w, "round")) { read_round(r, t); continue; }
        if (!strcmp(w, "hand") && step >= 0) { t->hand[step] = (int8_t)clamp(number(r), -1, 1); continue; }
        if (!strcmp(w, "mute")) { t->mute = number(r) != 0; continue; }
        if (!strcmp(w, "morechannels")) { t->more_channels = (uint16_t)number(r); continue; }
        if (!strcmp(w, "input")) { t->input = (uint8_t)clamp(number(r), 0, 16); continue; }
        if (!strcmp(w, "mpe")) { t->mpe = number(r) != 0; continue; }
        if (!strcmp(w, "seed")) { t->seed = (uint16_t)number(r); continue; }
        if (!strcmp(w, "curve")) {
            int id = number(r), n = clamp(number(r), 0, AGAR_POINTS);
            agar_curve none, *q = s && curves && id > 0 && id < AGAR_CURVES ? &curves[id] : &none;
            q->count = 0;
            for (int i = 0; i < n && word(r, w); i++) agar_curve_word(q, w);
            continue;
        }
        if (!strcmp(w, "userscale")) { t->user_scale = (uint16_t)(number(r) & 0xFFF); continue; }
        if (!strcmp(w, "harmonyat")) { t->harmony_at = (uint8_t)clamp(number(r), 0, 127); continue; }
        if (!strcmp(w, "notes") && step < 0) { t->note_count = (uint8_t)read_notes(r, t->notes); continue; }
        if (step >= 0 && (!strcmp(w, "notes") || !strcmp(w, "long") || !strcmp(w, "louder") || !strcmp(w, "curves"))) { read_own(r, w, t, step); continue; }
        for (int k = 0; k < AP_COUNT; k++) {
            if (strcmp(w, AGAR_PARAMS[k].id)) continue;
            int v = clamp(number(r), AGAR_PARAMS[k].lo, AGAR_PARAMS[k].hi);
            if (step < 0) t->v[k] = (int16_t)v;
            else if (AGAR_PARAMS[k].lock >= 0) { t->lock[step][AGAR_PARAMS[k].lock] = (int16_t)v; t->locked[step] |= (uint16_t)(1u << AGAR_PARAMS[k].lock); }
            break;
        }
    }
    for (int i = 0; i < AGAR_TRACKS; i++) {  // a track always has a note
        agar_track *q = &p->t[i];
        if (!q->note_count) { q->notes[0] = (uint8_t)agar_home(q); q->note_count = 1; }
        if (version < 3) {  // Pulses counted hits that were taken out, Delay went by the step, Length cut every track at a bar
            double len = AGAR_DIVISIONS[q->v[AP_DIVISION]];
            q->v[AP_PULSES] = (int16_t)clamp(q->v[AP_PULSES] - taken_out(q), 0, AGAR_STEPS);
            q->v[AP_DELAY] = (int16_t)clamp((int)lround(q->v[AP_DELAY] * .05 * len * 24), -96, 96);
            if (!q->v[AP_LENGTH] && q->v[AP_STEPS] * len == 16) q->v[AP_LENGTH] = 8;
        }
        for (int j = 0; j < AGAR_STEPS; j++) if (!q->lock_note_count[j]) q->locked[j] &= (uint16_t)~(1u << AL_NOTES);
        for (int j = 0; j < AGAR_STEPS; j++) for (int k = 0; k < AGAR_POOL; k++) {  // a number without a curve
            uint16_t *id = &q->lock_notes[j][k].curve;
            if (!curves || !curves[*id].count) *id = 0;
        }
        if (version < 4) by_slot(q);
    }
}

bool agar_load(agar_song *s, const char *text, int length) { return agar_load_all(s, NULL, NULL, text, length); }
bool agar_load_all(agar_song *s, agar_curve *curves, agar_library *others, const char *text, int length) {
    reader r = {text, text + length};
    char w[24];
    if (!word(&r, w) || strcmp(w, "agar")) return false;
    int version = number(&r);
    if (version < 2) return false;
    agar_song_reset(s);
    if (curves) memset(curves, 0, AGAR_CURVES * sizeof *curves);
    read_pattern(&r, &s->p, s, curves, version);
    while (others && word(&r, w)) {  // the patterns that don't play
        if (strcmp(w, "pattern")) continue;
        int k = number(&r);
        if (k < 0 || k >= AGAR_SHEETS) continue;
        read_pattern(&r, &others->p[k], NULL, curves, version);
        if (k != s->sheet && !agar_nothing(&others->p[k])) s->full[k / 16] |= (uint16_t)(1u << k % 16);
    }
    s->title[0] = s->detail[0] = 0;
    snprintf(s->title, sizeof s->title, "Track %d", s->cur + 1);
    return true;
}
