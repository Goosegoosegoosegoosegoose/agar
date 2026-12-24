// What every key does and shows. Each page is one function that either draws a key or acts on it, so the light
// and the action can't drift apart.
//
//   rows 1-4  the steps, a parameter on all tracks, or one parameter's own page
//   row 5     16 values for the chosen parameter
//   row 6     the 16 parameters: tap to compare tracks, hold for the page, tap again to go back
//   row 7     the tracks on the left, their mutes on the right
//   row 8     control keys: tap to switch, or hold while pressing something else
//
// Three modes, always on keys 11, 12 and 13 of row 8: Euclid (steps, parameters, all tracks), Biblion (the
// piano roll) and Petri (playing, theory, games). Key 2 is Help, on every page too: see help.c. The lit one is where you are.
//
// Three views take more room: all tracks at once has rows 1-7, the Keys page for playing notes and Biblion, the piano
// roll, have rows 1-6. What the roll's keys do is in roll.c.
// The rows below a view always keep their meaning.
#include "agar.h"
#include "say.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HOLD_SECONDS .34

typedef struct { const char *label; int first, second, extra; int hue; } par_info;  // extra: its page has it, the Values row doesn't
enum { P_STEPS, P_PULSES, P_DIVISION, P_CYCLES, P_REPEATS, P_TIME, P_VOICING, P_RANGE, P_VELOCITY, P_SUSTAIN, P_RANDOM, P_TIMING, P_PITCH, P_SCALE, P_CHANNEL, P_WHEN };
static const par_info PARS[16] = {
    {"Steps", AP_STEPS, -1, -1, HUE_RHYTHM}, {"Pulses", AP_PULSES, AP_ROTATE, -1, HUE_RHYTHM}, {"Division", AP_DIVISION, AP_DIRECTION, -1, HUE_RHYTHM}, {"Cycles", AP_CYCLES, -1, -1, HUE_RHYTHM},
    {"Repeats", AP_REPEATS, AP_RAMP, AP_TAIL, HUE_RHYTHM}, {"Time", AP_TIME, AP_PACE, -1, HUE_RHYTHM}, {"Voicing", AP_VOICING, AP_STYLE, AP_ORDER, HUE_NOTES}, {"Range", AP_RANGE, AP_PHRASE, AP_PHRASE_LENGTH, HUE_NOTES},
    {"Velocity", AP_VELOCITY, AP_PROBABILITY, -1, HUE_FEEL}, {"Sustain", AP_SUSTAIN, -1, AP_TIE, HUE_FEEL}, {"Random", AP_RANDOM, AP_RANDOM_VELOCITY, AP_RANDOM_SUSTAIN, HUE_FEEL}, {"Timing", AP_TIMING, AP_DELAY, AP_TIMING_SPREAD, HUE_FEEL},
    {"Pitch", AP_PITCH, -1, -1, HUE_NOTES}, {"Scale", AP_SCALE, AP_ROOT, -1, HUE_NOTES}, {"Channel", AP_CHANNEL, -1, -1, HUE_OUTPUT}, {"When", AP_ROUNDS, AP_FILL, -1, HUE_RHYTHM}};

const char *agar_key_params(int x, int *first, int *second) { *first = PARS[x].first; *second = PARS[x].second; return PARS[x].label; }
int agar_key_hue(int x) { return PARS[x].hue; }
static int second_hue(int hue) { return hue == HUE_RHYTHM ? HUE_RHYTHM_2 : hue == HUE_NOTES ? HUE_NOTES_2 : hue == HUE_FEEL ? HUE_FEEL_2 : hue; }

enum { K_PLAY, K_HELP, K_PATTERN, K_TEMP, K_MUTE, K_CLEAR, K_CTRL, K_LENGTH, K_TEMPO, K_UNDO, K_EUCLID, K_BIBLION, K_PETRI, K_PREV, K_NEXT, K_OURS };
static const char *const CONTROLS[16] = {"Play", "Help", "Pattern", "Temp", "Mute", "Clear", "Ctrl", "Length", "Tempo", "Undo", "Euclid", "Biblion", "Petri", "Prev", "Next", ""};

// ---------------------------------------------------------------- small tools

typedef struct { const char *text; char own[11]; double on; int hue; const char *under; } cell;
typedef struct {
    agar_core *c;
    agar_song *s;
    agar_track *t;
    int track, r, x;
    bool tap, clear;  // clear: put back to normal whatever this key sets
    bool did;         // the key meant something
    const agar_lesson *l;
} ctx;

static cell dark(void) { return (cell){.text = ""}; }
static cell lit(const char *text, double on, int hue) { return (cell){.text = text, .on = on, .hue = hue}; }
static cell num(int value, double on, int hue) {
    cell k = {.on = on, .hue = hue};
    snprintf(k.own, sizeof k.own, "%d", value);
    return k;
}
static const char *const MOTIONS[5] = {"Fixed", "Ramp", "Climb", "Up Down", "Climb UpDn"};
static cell val(int param, int value, double on, int hue) {
    cell k = {.on = on, .hue = hue};
    if (param == AP_STYLE) {  // too long for one line
        snprintf(k.own, sizeof k.own, "%s", MOTIONS[value % 5]);
        k.under = value < 5 ? "Poly" : "Mono";
        return k;
    }
    char full[32];
    agar_format(param, value, full, sizeof full);
    snprintf(k.own, sizeof k.own, "%.10s", full);
    return k;
}

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }

static void say(agar_song *s, const char *title, const char *detail) {
    snprintf(s->title, sizeof s->title, "%s", title);
    snprintf(s->detail, sizeof s->detail, "%s", detail);
}

// ---------------------------------------------------------------- what is chosen: one track or more, or steps of one track

static bool chosen(const agar_song *s, int track) { return track == s->cur || s->more_tracks >> track & 1; }
static bool chosen_step(const agar_song *s, int step) { return s->step >= 0 && (step == s->step || s->more_steps >> step & 1); }
static int steps_chosen(const agar_song *s) { return s->step < 0 ? 0 : 1 + __builtin_popcountll(s->more_steps); }

static void drop_steps(agar_song *s) { s->step = -1; s->more_steps = 0; }
static void drop_step(agar_song *s, int step) {
    if (!chosen_step(s, step)) return;
    if (step != s->step) { s->more_steps &= ~(1ull << step); return; }
    s->step = s->more_steps ? __builtin_ctzll(s->more_steps) : -1;
    s->more_steps &= s->more_steps - 1;
}

// "Track 1", "Tracks 1 2 3", "Track 1, step 5 only" or "Track 1, 3 steps only"
static void whom(const agar_song *s, bool per_step, char *out, size_t size) {
    int n = steps_chosen(s), at = snprintf(out, size, s->more_tracks ? "Tracks" : "Track");
    for (int i = 0; i < AGAR_TRACKS; i++) if (chosen(s, i)) at += snprintf(out + at, size - (size_t)at, " %d", i + 1);
    if (per_step && n == 1) snprintf(out + at, size - (size_t)at, ", step %d only", s->step + 1);
    if (per_step && n > 1) snprintf(out + at, size - (size_t)at, ", %d steps only", n);
}
static void say_whom(agar_song *s, bool per_step) {
    char who[48];
    whom(s, per_step, who, sizeof who);
    DETAIL(s, "%s%s", who, s->temp ? ", temporary" : "");
}

static int get(const ctx *x, int param) { return agar_get(x->t, param, x->s->step); }

static void say_value(agar_song *s, int param) {
    char v[32];
    agar_format(param, agar_get(&s->p.t[s->cur], param, s->step), v, sizeof v);
    snprintf(s->title, sizeof s->title, "%s %s", AGAR_PARAMS[param].name, v);
    static const char *const FILL[3] = {"Plays always", "Plays only in Fill", "Plays only without Fill"};
    if (param == AP_FILL) snprintf(s->title, sizeof s->title, "%s", FILL[agar_get(&s->p.t[s->cur], param, s->step)]);
    say_whom(s, AGAR_PARAMS[param].lock >= 0);
    size_t at = strlen(s->detail);
    if (s->in && agar_cycled(param) && (s->step < 0 || AGAR_PARAMS[param].lock < 0)) snprintf(s->detail + at, sizeof s->detail - at, ", round %d only", s->in);
    s->answer.param = (int8_t)param;
    snprintf(s->answer.who, sizeof s->answer.who, "%.63s", s->detail);
}
static void who(agar_song *s) { whom(s, false, s->answer.who, sizeof s->answer.who); }
static void of_track(agar_song *s, int track) { snprintf(s->answer.who, sizeof s->answer.who, "Track %d%s", track + 1, s->temp ? ", temporary" : ""); }

static int normal(const agar_song *s, int param, int track) {
    if (param > AP_SOUND && param < AP_LEVEL) return AGAR_SOUND[s->p.t[track].v[AP_SOUND]].normal[param - AP_HARMONICS];
    return param == AP_CHANNEL ? track + 1 : AGAR_PARAMS[param].normal;
}

// Gives a parameter its value on everything chosen. by: go up or down by that much instead.
static void put(agar_song *s, int param, int value, int by) {
    int home = agar_home(&s->p.t[s->cur]);
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(s, i)) continue;
        agar_track *t = &s->p.t[i];
        bool own = s->step >= 0 && AGAR_PARAMS[param].lock >= 0;
        for (int j = own ? 0 : -1; j < (own ? AGAR_STEPS : 0); j++) {
            if (own && !chosen_step(s, j)) continue;
            int v = by ? agar_get(t, param, j) + by : value;
            agar_set(t, param, j, param == AP_PULSES ? clamp(v, 0, t->v[AP_STEPS]) : v);
        }
    }
    if (param == AP_STEPS) for (int j = s->p.t[s->cur].v[AP_STEPS]; j < AGAR_STEPS; j++) drop_step(s, j);  // steps that are gone
    if (param == AP_ROOT && s->roll_low) s->roll_low = clamp(s->roll_low + agar_home(&s->p.t[s->cur]) - home, 0, 127);  // Biblion goes along, so its picture stays the same
}

// Back to normal, or a step's own value taken away.
static void unset(agar_song *s, int param) {
    int lock = AGAR_PARAMS[param].lock;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(s, i)) continue;
        agar_track *t = &s->p.t[i];
        if (lock >= 0) for (int j = 0; j < AGAR_STEPS; j++) if (s->step < 0 || chosen_step(s, j)) t->locked[agar_slot(t, j)] &= (uint16_t)~(1u << lock);
        if (s->step >= 0 && lock >= 0) continue;
        if (s->in && agar_cycled(param) && s->in <= t->v[AP_CYCLES]) {  // one round: like the others again
            t->cycle_has[s->in - 1] &= ~(1ull << param);
            if (param == AP_ROOT) agar_set(t, param, -1, s->base[i][param]); else t->v[param] = s->base[i][param];
            s->came[i][param] = s->base[i][param];
        } else agar_set(t, param, -1, normal(s, param, i));
    }
}

static void set(ctx *x, int param, int value) {
    x->did = true;
    if (x->clear) unset(x->s, param); else put(x->s, param, value, 0);
    say_value(x->s, param);
}

// The 16 steps that pages with one column per step show. Prev and Next move it.
static int window(const agar_song *s, const agar_track *t) { return clamp(s->window, 0, (t->v[AP_STEPS] - 1) / 16) * 16; }

// The value on key i of the Values row, or false if that key is empty.
static bool key_value(const ctx *x, int param, int i, int *value) {
    const agar_param *p = &AGAR_PARAMS[param];
    int n = x->t->v[AP_STEPS];
    if (i >= p->key_count) return false;
    *value = p->keys[i];
    if (param == AP_PULSES) {  // spread over the steps the track has
        if (n <= 16) return i < n;
        *value = ((i + 1) * n + 8) / 16;
    }
    if (param == AP_ROTATE) return (*value = window(x->s, x->t) + i) < n;
    return true;
}

// One row as a bar for a parameter.
static cell bar(ctx *x, int param, int hue) {
    int v;
    if (!key_value(x, param, x->x, &v)) return dark();
    int now = get(x, param);
    if (x->tap) {
        set(x, param, v == now && x->x == 0 && param == AP_PULSES ? 0 : v);
        return dark();
    }
    double on;
    if (AGAR_PARAMS[param].kind == AGAR_CHOICE || param == AP_ROTATE || param == AP_CHANNEL) on = now == v ? 1 : .27;
    else if (AGAR_PARAMS[param].kind == AGAR_TWO_SIDED) on = v == 0 ? (now == 0 ? 1 : .55) : (v > 0 ? now >= v : now <= v) ? 1 : .13;
    else on = now >= v ? 1 : .13;
    return val(param, v, on, hue);
}

// Keys for a choice that doesn't start at the left edge.
static cell pick(ctx *x, int param, int value, int hue) {
    if (x->tap) { set(x, param, value); return dark(); }
    return val(param, value, get(x, param) == value ? 1 : .27, hue);
}

static bool hit_at(const ctx *x, int step) { return agar_hit(x->t, step); }
static void flip(ctx *x, int s);
static void reset_step(agar_song *s, int track, int step);
static int playing_step(const ctx *x) { return atomic_load(&x->c->at_step[x->track]); }
static cell playhead(ctx *x, cell k, int step) {
    if (step == playing_step(x)) { k.on = 1; k.hue = 0; }
    return k;
}

static void note_name(int n, char out[6]) { snprintf(out, 6, "%s%d", AGAR_NOTE_NAMES[mod(n, 12)], (n - mod(n, 12)) / 12 - 1); }
static void note_list(const int *n, int count, char *out, size_t size) {
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < count; i++) {
        char one[6];
        note_name(n[i], one);
        int k = snprintf(out + at, size - at, "%s%s", i ? " " : "", one);
        if (k < 0 || (size_t)k >= size - at) return;
        at += (size_t)k;
    }
}

static void preview(ctx *x, const int *n, int count) {
    if (atomic_load(&x->c->running)) return;
    for (int i = 0; i < count; i++) x->c->preview[i] = n[i];
    x->c->preview_count = count;
}

// ---------------------------------------------------------------- the pages

static cell page_steps(ctx *x) {
    int n = x->r * 16 + x->x + 1, steps = x->t->v[AP_STEPS];
    if (x->tap) { set(x, AP_STEPS, n); return dark(); }
    return playhead(x, num(n, n == steps ? 1 : n < steps ? (hit_at(x, n - 1) ? 1 : .4) : .06, n == steps ? 3 : 9), n - 1);
}

static cell page_pulses(ctx *x) {
    int steps = x->t->v[AP_STEPS], pulses = x->t->v[AP_PULSES], from = window(x->s, x->t);
    if (x->r < 2) {
        int n = (from < 32 ? 0 : 32) + x->r * 16 + x->x + 1;
        if (n > steps) return dark();
        if (x->tap) { set(x, AP_PULSES, n == 1 && pulses == 1 ? 0 : n); return dark(); }
        return num(n, n <= pulses ? 1 : .2, HUE_RHYTHM);
    }
    if (x->r == 2) return bar(x, AP_ROTATE, HUE_RHYTHM_2);
    int s = from + x->x;
    if (s >= steps) return dark();
    if (x->tap) {
        x->did = true;
        if (x->clear) reset_step(x->s, x->track, s); else flip(x, s);
        return dark();
    }
    return playhead(x, num(s + 1, hit_at(x, s) ? 1 : .13, 9), s);
}

static cell page_time(ctx *x) {  // Division on the left with Direction, Time on the right, Pace below
    static const char *const WAYS[3] = {"From the first step to the last", "From the last step to the first. A note still starts and then lasts", "There and back: every second time through it runs backwards"};
    int side = x->x / 8, i = x->x % 8;
    if (x->r == 2 && x->x < 3) {
        cell k = pick(x, AP_DIRECTION, x->x, HUE_RHYTHM_2);
        if (x->x == PING_PONG && !x->tap) { snprintf(k.own, sizeof k.own, "Ping"); k.under = "pong"; }  // too long for one line
        if (x->tap) DETAIL(x->s, "%s", WAYS[x->t->v[AP_DIRECTION]]);
        return k;
    }
    if (x->r == 3) return bar(x, AP_PACE, HUE_RHYTHM_2);
    if (x->r == 2 || i >= (x->r ? 5 : 7)) return dark();
    return pick(x, side ? AP_TIME : AP_DIVISION, i + (x->r ? 7 : 0), HUE_RHYTHM);
}

// Two keys for a setting with two sides, on keys 15 and 16.
static cell either(ctx *x, int param, const char *const about[2], int hue) {
    int side = x->x - 14;
    if (side < 0) return dark();
    cell k = pick(x, param, side, hue);
    if (x->tap) DETAIL(x->s, "%s", about[x->t->v[param]]);
    return k;
}

static cell page_repeats(ctx *x) {
    static const char *const ABOUT[2] = {"Each pulse cuts off the repeats before it", "Repeats run on under the next pulses"};
    if (x->r == 0) return bar(x, AP_REPEATS, HUE_RHYTHM);
    if (x->r == 1) return bar(x, AP_RAMP, HUE_RHYTHM_2);
    if (x->r == 3) return bar(x, AP_PACE, HUE_RHYTHM_2);
    return x->x < 12 ? bar(x, AP_TIME, HUE_RHYTHM) : either(x, AP_TAIL, ABOUT, 0);
}

static cell page_voicing(ctx *x) {
    static const char *const ABOUT[2] = {"The notes run upwards", "The notes run downwards"};
    if (x->r == 0) return bar(x, AP_VOICING, HUE_NOTES);
    if (x->r == 3) return dark();
    int mono = x->r == 2, now = get(x, AP_STYLE);
    if (x->x == 6) {  // the same motion, as chords or one note at a time
        cell k = pick(x, AP_STYLE, mono * 5 + now % 5, mono ? 12 : HUE_NOTES_2);
        k.text = mono ? "Mono" : "Poly";
        k.under = "";
        return k;
    }
    if (x->x > 4) return mono ? either(x, AP_ORDER, ABOUT, 0) : dark();
    return pick(x, AP_STYLE, mono * 5 + x->x, mono ? 12 : HUE_NOTES_2);
}

static cell bars(ctx *x, int param, int hue) {  // 1 to 64 bars, on the last seven keys
    int i = x->x - 9;
    if (i < 0) return dark();
    cell k = pick(x, param, i, hue);
    if (x->tap) DETAIL(x->s, "How long the shape takes. Then it starts over");
    return k;
}

static double shape_place(ctx *x, int length) {  // where we are in the shape, or -1
    if (playing_step(x) < 0) return -1;
    double p = atomic_load(&x->c->place) / (16 * (1 << x->t->v[length]));
    return p - floor(p);
}

// The phrase over its whole length, above and below its middle.
static cell drawing(ctx *x) {
    double v = agar_phrase(x->t->v[AP_PHRASE], x->x / 16.) * (get(x, AP_RANGE) < 0 ? -1 : 1), at = shape_place(x, AP_PHRASE_LENGTH);
    if (x->tap) {
        if (x->clear) { NO(x->s, "This picture shows the shape", "Nothing to clear here"); return dark(); }
        int far = (int)lround(v * abs(get(x, AP_RANGE)));
        x->did = true;
        SAY(x->s, "This picture shows the phrase. Range is how far it goes", far ? "Part %d of 16: %+d scale steps" : "Part %d of 16: 0 scale steps", x->x + 1, far);
        return dark();
    }
    cell k = lit("", fabs(v) < .05 ? .25 : (v > 0) == (x->r == 2) ? .3 + .7 * fabs(v) : .05, HUE_NOTES);
    if (at >= 0 && (int)(at * 16) == x->x && k.on > .07) k.hue = 0;
    return k;
}

static cell page_range(ctx *x) {
    if (x->r == 0) return bar(x, AP_RANGE, HUE_NOTES);
    if (x->r == 1) return x->x < 8 ? bar(x, AP_PHRASE, HUE_NOTES_2) : bars(x, AP_PHRASE_LENGTH, 12);
    return drawing(x);
}

// Three rows, one column per step: high, middle, low.
static cell per_step(ctx *x, int param, int hue) {
    static const int VELOCITIES[3] = {127, 85, 42}, SUSTAINS[3] = {200, 100, 40};
    const int *levels = param == AP_SUSTAIN ? SUSTAINS : VELOCITIES;
    int s = window(x->s, x->t) + x->x, lock = AGAR_PARAMS[param].lock;
    if (s >= x->t->v[AP_STEPS]) return dark();
    if (x->tap) {
        char v[16];
        x->did = true;
        if (x->clear) x->t->locked[agar_slot(x->t, s)] &= (uint16_t)~(1u << lock); else agar_set(x->t, param, s, levels[x->r]);
        agar_format(param, agar_get(x->t, param, s), v, sizeof v);
        SAY(x->s, x->clear ? "Like the rest of the track again" : hit_at(x, s) ? "For this step only. Clear and a key here takes it away" : "This step has no hit yet", "Step %d %s %s", s + 1, AGAR_PARAMS[param].name, v);
        x->s->answer.param = (int8_t)param;
        x->s->answer.step = (int8_t)s;
        of_track(x->s, x->track);
        return dark();
    }
    bool own = x->t->locked[agar_slot(x->t, s)] >> lock & 1, high = agar_get(x->t, param, s) >= levels[x->r] * .8;
    cell k = num(s + 1, hit_at(x, s) ? (high ? (own ? 1 : .6) : .13) : own && high ? .27 : .06, hue);
    if (x->r != 2) k.own[0] = 0;
    return x->r == 2 ? playhead(x, k, s) : k;
}

static cell page_velocity(ctx *x) { return x->r < 3 ? per_step(x, AP_VELOCITY, HUE_FEEL) : bar(x, AP_PROBABILITY, HUE_FEEL_2); }
static void tie(agar_track *t, int step, bool on) {
    if (on) agar_set(t, AP_TIE, step, 1); else t->locked[agar_slot(t, step)] &= (uint16_t)~(1u << AL_TIE);
}
static bool resting(const ctx *x, int step) { return agar_resting(x->c, x->t, step); }
static cell page_sustain(ctx *x) {  // a column per step, and the ties below
    if (x->r < 3) return per_step(x, AP_SUSTAIN, HUE_FEEL);
    int s = window(x->s, x->t) + x->x;
    if (s >= x->t->v[AP_STEPS]) return dark();
    bool tied = agar_tied(x->t, s);
    if (x->tap) {
        x->did = true;
        tie(x->t, s, !tied && !x->clear);
        SAY(x->s, tied || x->clear ? "" : "It holds the note before it and doesn't play one itself", "Step %d %s", s + 1, tied || x->clear ? "not tied" : "tied");
        char name[16];
        snprintf(name, sizeof name, "Step %d", s + 1);
        if (tied || !x->clear) agar_tell(x->s, name, tied ? "tied" : "not tied", tied ? "not tied" : "tied");
        else ALREADY(x->s, "It has nothing to clear", "Step %d isn't tied", s + 1);
        of_track(x->s, x->track);
        return dark();
    }
    cell k = tied ? lit("Tie", resting(x, s) ? .3 : .85, 14) : num(s + 1, hit_at(x, s) ? .4 : .13, 9);
    return playhead(x, k, s);
}

static cell page_timing(ctx *x) {
    static const char *const WHICH[3] = {"Timing moves every second step", "Timing moves steps 3 and 4 of every four", "Timing moves steps 5 to 8 of every eight"};
    if (x->r == 0) return bar(x, AP_TIMING, HUE_FEEL);
    if (x->r == 1) return bar(x, AP_DELAY, HUE_FEEL_2);
    if (x->r != 3 || x->x > 2) return dark();
    cell k = pick(x, AP_TIMING_SPREAD, x->x, HUE_FEEL);
    if (x->tap) DETAIL(x->s, "%s", WHICH[x->t->v[AP_TIMING_SPREAD]]);
    return k;
}

// The circle of fifths, clockwise from the top left of a 4 by 4 square. -1 = the four chord types in the middle.
static const int RING[4][4] = {{5, 0, 7, 2}, {10, -1, -1, 9}, {3, -1, -1, 4}, {8, 1, 6, 11}};
static const char *const CHORDS[4] = {"In key", "Major", "Minor", "7th"};

static const struct { uint16_t notes; const char *name; } KINDS[] = {
    {1 | 1 << 4 | 1 << 7, "major"}, {1 | 1 << 3 | 1 << 7, "minor"}, {1 | 1 << 3 | 1 << 6, "diminished"}, {1 | 1 << 4 | 1 << 8, "augmented"},
    {1 | 1 << 4 | 1 << 7 | 1 << 10, "7th"}, {1 | 1 << 4 | 1 << 7 | 1 << 11, "major 7th"}, {1 | 1 << 3 | 1 << 7 | 1 << 10, "minor 7th"},
    {1 | 1 << 3 | 1 << 6 | 1 << 10, "half diminished"}, {1 | 1 << 3 | 1 << 6 | 1 << 9, "diminished 7th"},
    {1 | 1 << 2 | 1 << 7, "sus2"}, {1 | 1 << 5 | 1 << 7, "sus4"}, {1 | 1 << 4 | 1 << 7 | 1 << 9, "6th"}, {1 | 1 << 3 | 1 << 7 | 1 << 9, "minor 6th"}};

static const char *kind_of(const int *n, int count, int root) {  // NULL if it has no name here
    unsigned notes = 0;
    for (int i = 0; i < count; i++) notes |= 1u << mod(n[i] - root, 12);
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) if (KINDS[i].notes == notes) return KINDS[i].name;
    return NULL;
}

// Moves the keyboard to where the notes are, unless all of them can be seen.
static void find_notes(agar_song *s) {
    int n[AGAR_POOL], count = agar_pool(&s->p.t[s->cur], s->step, n), low = 127, high = 0;
    for (int i = 0; i < count; i++) { if (n[i] < low) low = n[i]; if (n[i] > high) high = n[i]; }
    int from = (s->octave + 1) * 12;
    if (low < from || high >= from + 24) s->octave = clamp(low / 12 - 1, 0, 8);
}

static void put_notes(ctx *x, const int *n, int count) {  // on everything chosen
    x->did = true;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(x->s, i)) continue;
        if (x->s->step < 0) agar_set_pool(&x->s->p.t[i], -1, n, count);
        else for (int j = 0; j < AGAR_STEPS; j++) if (chosen_step(x->s, j)) agar_set_pool(&x->s->p.t[i], j, n, count);
    }
}

static void chord(ctx *x, int root) {
    static const int SHAPES[4][4] = {{0}, {0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}};
    uint16_t scale = agar_scale(x->t);
    char list[64];
    x->did = true;
    if (!(scale >> root & 1)) { NO(x->s, "Dim roots are not in this scale", "%s is outside the scale", AGAR_NOTE_NAMES[root]); return; }
    int base = 48 + root + (root < 9 ? 12 : 0), n[4], count = 3;
    bool bent = false;
    if (!x->s->chord) {
        for (int i = 0; i < 3; i++) n[i] = agar_shift(base, i * 2, scale);
    } else {
        count = 0;
        for (int i = 0; i < 4 && SHAPES[x->s->chord][i] >= 0; i++) {
            int want = base + SHAPES[x->s->chord][i], got = agar_nearest(want, scale);
            bent |= want != got;
            if (count && n[count - 1] == got) continue;
            n[count++] = got;
        }
    }
    put_notes(x, n, count);
    find_notes(x->s);
    preview(x, n, count);
    note_list(n, count, list, sizeof list);
    const char *kind = kind_of(n, count, root);
    SAY(x->s, "", "%s %s: %s", AGAR_NOTE_NAMES[root], kind ? kind : "chord", list);
    say_whom(x->s, true);
    if (bent) strncat(x->s->detail, ", bent to fit the scale", sizeof x->s->detail - strlen(x->s->detail) - 1);
}

// Harmony moves one note of the chord at a time, so what you get depends on what came before.
static void harmony(ctx *x, int up) {
    x->did = true;
    if (x->s->step < 0 && agar_roll_harmony(x->c, up)) return;
    int n[AGAR_POOL], step = x->s->step, count = agar_pool(x->t, step, n);
    char list[64];
    uint16_t scale = agar_scale(x->t);
    int at = x->t->harmony_at % count;
    if (up < 0) at = mod(at - 1, count);
    for (int tries = 0; tries < 12; tries++) {  // over a note that is already there
        n[at] = agar_shift(n[at], up, scale);
        bool taken = false;
        for (int i = 0; i < count; i++) taken |= i != at && n[i] == n[at];
        if (!taken) break;
    }
    x->did = true;
    if (n[at] < 12 || n[at] > 120) { NO(x->s, "That is as far as it goes", "Harmony"); return; }
    put_notes(x, n, count);
    x->t->harmony_at = (uint8_t)(up > 0 ? (at + 1) % count : at);
    find_notes(x->s);
    preview(x, n, count);
    note_list(n, count, list, sizeof list);
    SAY(x->s, "One note moved one scale step", "Harmony %s: %s", up > 0 ? "up" : "down", list);
}

// Moves the notes themselves, all of them, by octaves.
static void octave(ctx *x, int up) {
    x->did = true;
    if (x->s->step < 0 && agar_roll_octave(x->c, up)) return;
    int n[AGAR_POOL], count = agar_pool(x->t, x->s->step, n);
    char list[64];
    x->did = true;
    for (int i = 0; i < count; i++) if (n[i] + up * 12 < 0 || n[i] + up * 12 > 127) { NO(x->s, "That is as far as it goes", "Octave"); return; }
    for (int i = 0; i < count; i++) n[i] += up * 12;
    put_notes(x, n, count);
    x->s->octave = clamp(x->s->octave + up, 0, 8);
    preview(x, n, count);
    note_list(n, count, list, sizeof list);
    SAY(x->s, "The notes moved an octave, and the keyboard with them", "Notes %s", list);
}

static cell piano_key(ctx *x) {  // two octaves of piano keys, black above white
    static const int WHITE[7] = {0, 2, 4, 5, 7, 9, 11}, BLACK[7] = {-1, 1, 3, -1, 6, 8, 10};
    agar_song *s = x->s;
    int pool[AGAR_POOL], count = agar_pool(x->t, s->step, pool), at = -1;
    int pc = x->r % 2 ? WHITE[x->x] : BLACK[x->x], note = (s->octave + (x->r < 2) + 1) * 12 + pc;
    if (pc < 0 || note > 127) return dark();
    bool fits = agar_scale(x->t) >> pc & 1;
    for (int i = 0; i < count; i++) if (pool[i] == note) at = i;
    char name[6], list[64];
    note_name(note, name);
    if (!x->tap) {
        cell k = lit("", at >= 0 ? 1 : fits ? .3 : 0, HUE_NOTES);
        snprintf(k.own, sizeof k.own, "%s", pc ? AGAR_NOTE_NAMES[pc] : name);
        k.text = NULL;
        if (atomic_load(&x->c->sounding[note]) >> s->cur & 1) { k.on = 1; k.hue = 0; }
        return k;
    }
    x->did = true;
    if (!fits) { NO(s, "Change it on the Scale page", "%s is outside the scale", AGAR_NOTE_NAMES[pc]); return dark(); }
    if (x->clear) {  // this one and no other
        pool[0] = note;
        count = 1;
        preview(x, &note, 1);
    } else if (at >= 0) {
        if (count == 1) { NO(s, "A track keeps at least one", "%s is the only note", name); return dark(); }
        for (int i = at; i + 1 < count; i++) pool[i] = pool[i + 1];
        count--;
    } else {
        if (count == AGAR_POOL) { NO(s, "Take one out first", "8 notes is the limit"); return dark(); }
        pool[count++] = note;
        agar_sort(pool, count);
        preview(x, &note, 1);
    }
    char before[64];
    int old[AGAR_POOL];
    note_list(old, agar_pool(x->t, s->step, old), before, sizeof before);
    put_notes(x, pool, count);
    note_list(pool, count, list, sizeof list);
    SAY(s, "", "Notes %s", list);
    say_whom(s, true);
    if (strlen(before) < sizeof s->answer.was && strlen(list) < sizeof s->answer.now) agar_tell(s, "Notes", before, list);
    return dark();
}

static cell page_pitch(ctx *x) {
    agar_song *s = x->s;
    if (x->x < 7) return piano_key(x);
    if (x->x == 7 && x->r < 2) {
        bool notes = s->latch == LATCH_CTRL;  // with Ctrl the notes move, without it only the keyboard
        if (!x->tap) return lit(notes ? (x->r ? "Notes -8" : "Notes +8") : x->r ? "Oct -" : "Oct +", .4, notes ? HUE_NOTES : HUE_NOTES_2);
        if (x->clear) { NO(s, "Clear with a note keeps only that one", "Nothing to clear here"); return dark(); }
        if (notes) { octave(x, x->r ? -1 : 1); return dark(); }
        s->octave = clamp(s->octave + (x->r ? -1 : 1), 0, 8);
        SAY(s, "The keyboard moves, the notes stay. With Ctrl the notes move", "Octaves %d and %d", s->octave, s->octave + 1);
        return dark();
    }
    if (x->x >= 9 && x->x < 13) {
        int pc = RING[x->r][x->x - 9], pool[AGAR_POOL], count = agar_pool(x->t, s->step, pool);
        if (pc < 0) {
            int type = (x->r - 1) * 2 + x->x - 10;
            if (x->tap) { s->chord = type; x->did = true; SAY(s, "Now tap a root on the ring", "Chord type: %s", CHORDS[type]); return dark(); }
            return lit(CHORDS[type], s->chord == type ? 1 : .27, HUE_NOTES_2);
        }
        if (x->tap) { chord(x, pc); return dark(); }
        bool has = false;
        for (int i = 0; i < count; i++) has |= mod(pool[i], 12) == pc;
        return lit(AGAR_NOTE_NAMES[pc], has ? 1 : agar_scale(x->t) >> pc & 1 ? .42 : 0, 12);
    }
    if (x->x == 14 && x->r < 3) {
        int v = agar_get(x->t, AP_PITCH, s->step);
        if (x->tap) {
            set(x, AP_PITCH, x->r == 1 ? 0 : v + (x->r ? -1 : 1));
            int n[AGAR_POOL], k = agar_pool(x->t, s->step, n);
            preview(x, n, k);
            return dark();
        }
        return x->r == 1 ? val(AP_PITCH, v, v ? .6 : .2, HUE_NOTES) : lit(x->r ? "Trans -" : "Trans +", .45, HUE_NOTES);
    }
    if (x->x == 15 && (x->r == 0 || x->r == 2)) {
        if (!x->tap) return lit(x->r ? "Harm -" : "Harm +", .45, HUE_NOTES_2);
        if (x->clear) NO(s, "Clear with Pitch takes you back to one note", "Nothing to clear here"); else harmony(x, x->r ? -1 : 1);
    }
    return dark();
}

// Every note the chosen track can play now, in an order that stays the same: its own, then those of its steps.
static int all_notes(const agar_track *t, int out[AGAR_POOL * (AGAR_STEPS + 1)]) {
    int count = 0;
    bool pool = true;
    for (int s = 0; s < t->v[AP_STEPS]; s++) if (agar_hit(t, s)) { pool = false; break; }
    for (int s = 0; s < t->v[AP_STEPS]; s++) pool |= agar_hit(t, s) && !agar_own(t, s);
    if (pool) count = agar_pool(t, -1, out);
    for (int s = 0; s < t->v[AP_STEPS]; s++) if (agar_hit(t, s) && agar_own(t, s)) count += agar_pool(t, s, out + count);
    return count;
}

// A scale moves only the notes that don't fit, a root moves all of them. This says how, and plays them while the music is stopped.
static void say_moved(ctx *x, const int *was, int count) {
    int now[AGAR_POOL * (AGAR_STEPS + 1)], n[AGAR_POOL], heard = 0, notes = 0, moved = 0, from = 0, to = 0;
    bool seen[128] = {false}, there[128] = {false};
    if (all_notes(x->t, now) != count) return;
    for (int i = 0; i < count; i++) {
        if (now[i] >= 0 && now[i] < 128 && !there[now[i]] && heard < AGAR_POOL) { there[now[i]] = true; n[heard++] = now[i]; }
        if (was[i] < 0 || was[i] > 127 || seen[was[i]]) continue;
        seen[was[i]] = true;
        notes++;
        if (was[i] == now[i]) continue;
        if (!moved++) { from = was[i]; to = now[i]; }
    }
    char a[6], b[6], who[48];
    if (x->r == 1) {
        whom(x->s, false, who, sizeof who);
        if (moved) { note_name(from, a); note_name(to, b); }
        if (!moved) DETAIL(x->s, "%s stay%s where %s", who, x->s->more_tracks ? "" : "s", x->s->more_tracks ? "they are" : "it is");
        else DETAIL(x->s, "%s moved %d half step%s %s: %s is now %s", who, abs(to - from), abs(to - from) > 1 ? "s" : "", to > from ? "up" : "down", a, b);
    } else if (!moved) DETAIL(x->s, notes > 1 ? "All %d notes of track %d fit, so it sounds the same" : "The %d note of track %d fits, so it sounds the same", notes, x->track + 1);
    else {
        note_name(from, a);
        note_name(to, b);
        DETAIL(x->s, "%d of %d note%s of track %d moved: %s to %s%s", moved, notes, notes > 1 ? "s" : "", x->track + 1, a, b, moved > 1 ? " and so on" : "");
    }
    preview(x, n, heard);
}

static cell scale_keys(ctx *x);
static cell page_scale(ctx *x) {
    int was[AGAR_POOL * (AGAR_STEPS + 1)], count = x->tap ? all_notes(x->t, was) : 0;
    cell k = scale_keys(x);
    if (x->tap && x->did) say_moved(x, was, count);
    return k;
}

static cell scale_keys(ctx *x) {
    if (x->r == 0) return bar(x, AP_SCALE, HUE_NOTES);
    if (x->r == 1) return bar(x, AP_ROOT, HUE_NOTES_2);
    if (x->r == 2) return x->x < AGAR_SCALES - 16 ? pick(x, AP_SCALE, 16 + x->x, HUE_NOTES) : dark();
    if (x->x > 11) return dark();
    uint16_t scale = agar_scale(x->t);
    if (!x->tap) {  // in the scale: the color it has in Petri
        const agar_degree *n = agar_find_degree(x->l, x->x);
        if (!(scale >> x->x & 1) || !n) return lit(AGAR_NOTE_NAMES[x->x], .13, HUE_NOTES);
        uint8_t color = agar_interval_color(n->shortname);
        cell k = lit(NULL, 1, color / 8);
        snprintf(k.own, sizeof k.own, "%s", n->name);
        return k;
    }
    if (x->clear) { set(x, AP_SCALE, 0); return dark(); }
    // Changing any note makes it the user scale.
    unsigned next = scale ^ 1u << x->x;
    int at = 0;
    x->did = true;
    if (!next) { x->did = false; NO(x->s, "It needs at least one note", "User scale"); return dark(); }
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(x->s, i)) continue;
        agar_track *t = &x->s->p.t[i];
        int root = t->v[AP_ROOT];
        t->user_scale = (uint16_t)((next >> root | next << (12 - root)) & 0xFFF);
        t->v[AP_SCALE] = 7;
    }
    char list[48] = "";
    for (int i = 0; i < 12; i++) if (next >> i & 1) at += snprintf(list + at, sizeof list - (size_t)at, "%s%s", at ? " " : "", AGAR_NOTE_NAMES[i]);
    SAY(x->s, "", "User scale %s %s", next >> x->x & 1 ? "with" : "without", AGAR_NOTE_NAMES[x->x]);
    DETAIL(x->s, "%s", list);
    return dark();
}

static void say_mpe(agar_song *s, bool was, bool on) {
    SAY(s, on ? "It plays through the output Agar MPE, a channel for every note" : "It plays its own channel again. The curves stay with the notes", "MPE %s", on ? "on" : "off");
    agar_tell(s, "MPE", was ? "on" : "off", on ? "on" : "off");
    who(s);
}

static cell page_channel(ctx *x) {
    int main = x->t->v[AP_CHANNEL] - 1;
    if (x->r == 0) {
        if (x->tap) { set(x, AP_CHANNEL, x->x + 1); return dark(); }
        return num(x->x + 1, x->x == main ? 1 : .2, 0);
    }
    if (x->r == 3 && x->x == 4 && x->s->pads) {  // the lights of an instrument, for all tracks
        if (!x->tap) return lit("Pads", x->s->pads > 1 ? 1 : .27, 10);
        x->did = true;
        bool lit_up = x->s->pads > 1;
        x->s->pads = x->s->pads > 1 || x->clear ? 1 : 2;
        int was = x->s->pads > 1 ? 1 : 2;
        atomic_compare_exchange_strong(&x->c->pads, &was, x->s->pads);
        SAY(x->s, x->s->pads > 1 ? "They have the colors of the track's scale, and white for what it plays" : "They have their usual lights again", "The pads of your instrument %s", x->s->pads > 1 ? "light up" : "are left alone");
        agar_tell(x->s, "Pads", lit_up ? "on" : "off", x->s->pads > 1 ? "on" : "off");
        return dark();
    }
    if (x->r == 2 || (x->r == 3 && (!x->x || x->x == 2))) {  // what it records from
        bool mpe = x->r == 3 && x->x == 2;
        int input = x->r == 2 ? x->x + 1 : 0;
        if (!x->tap) return x->r == 2 ? num(input, x->t->input == input ? 1 : .2, 1) : lit(mpe ? "MPE" : "Any in", (mpe ? x->t->mpe : !x->t->input) ? 1 : .27, mpe ? 13 : 1);
        x->did = true;
        bool on = !x->t->mpe && !x->clear, had = x->t->mpe;
        char from[24], to[24];
        if (x->t->input) snprintf(from, sizeof from, "%d", x->t->input); else snprintf(from, sizeof from, "any");
        if (input && !x->clear) snprintf(to, sizeof to, "%d", input); else snprintf(to, sizeof to, "any");
        for (int i = 0; i < AGAR_TRACKS; i++) {
            if (!chosen(x->s, i)) continue;
            if (mpe) x->s->p.t[i].mpe = on; else x->s->p.t[i].input = (uint8_t)(x->clear ? 0 : input);
        }
        if (mpe) say_mpe(x->s, had, on);
        else if (input && !x->clear) SAY(x->s, "Also while another track is shown", "Records from channel %d", input);
        else SAY(x->s, "While this track is shown", "Records from any channel");
        if (!mpe) agar_tell(x->s, "Record channel", from, to);
        who(x->s);
        return dark();
    }
    if (x->r != 1 || x->x == main) return dark();
    bool on = x->t->more_channels >> x->x & 1;
    if (x->tap) {
        x->did = true;
        for (int i = 0; i < AGAR_TRACKS; i++) {
            if (!chosen(x->s, i)) continue;
            uint16_t *more = &x->s->p.t[i].more_channels;
            *more = (uint16_t)(x->clear ? 0 : on ? *more & ~(1u << x->x) : *more | 1u << x->x);
        }
        if (x->clear) SAY(x->s, "", "Only channel %d", main + 1);
        else SAY(x->s, "The same notes on more than one channel", "Channel %d %s", x->x + 1, on ? "off" : "as well");
        char name[24];
        snprintf(name, sizeof name, "Channel %d as well:", x->x + 1);
        if (!x->clear) agar_tell(x->s, name, on ? "on" : "off", on ? "off" : "on");
        who(x->s);
        return dark();
    }
    cell k = lit("", on ? 1 : .13, 9);
    snprintf(k.own, sizeof k.own, "+%d", x->x + 1);
    k.text = NULL;
    return k;
}

// Cycles: how many rounds there are, and which one is changed. What a round has for itself is in patterns.c.
static void pick_round(agar_song *s, int round) {
    const agar_track *t = &s->p.t[s->cur];
    agar_cycle_out(s);
    if (t->v[AP_CYCLES] < 2 && round >= 0) { NO(s, "Turn Cycles up to give rounds settings of their own", "Every round is the same"); s->cycle = -1; return; }
    s->cycle = round < 0 || round >= t->v[AP_CYCLES] || round == s->cycle ? -1 : round;
    if (s->cycle < 0) SAY(s, "Every round plays the same, except for what it has for itself", "All rounds");
    else SAY(s, "Now change any setting, on any page. Tap the round again to let go", "Round %d of %d", s->cycle + 1, t->v[AP_CYCLES]);
}

static cell page_cycles(ctx *x) {
    agar_song *s = x->s;
    int rounds = x->t->v[AP_CYCLES], now = atomic_load(&x->c->at_round[x->track]);
    if (x->r == 0) {
        if (x->tap) {
            set(x, AP_CYCLES, x->x + 1);
            DETAIL(s, "%s", x->t->v[AP_CYCLES] > 1 ? "Pick a round below, then change what you like" : "Every round of the track is the same");
            return dark();
        }
        return num(x->x + 1, x->x < rounds ? 1 : .13, HUE_RHYTHM);
    }
    if (x->r == 1) {
        bool own = x->t->cycle_has[x->x] != 0;
        if (x->x >= rounds) return dark();
        if (x->tap && x->clear) {
            x->did = true;
            agar_cycle_out(s);
            for (int i = 0; i < AGAR_TRACKS; i++) if (chosen(s, i)) s->p.t[i].cycle_has[x->x] = 0;
            SAY(s, "", "Round %d is like the others again", x->x + 1);
            if (!own) ALREADY(s, "It has no settings of its own", "Round %d is like the others already", x->x + 1);
            who(s);
            return dark();
        }
        if (x->tap) { x->did = true; pick_round(s, x->x); return dark(); }
        cell k = num(x->x + 1, x->x == s->cycle ? 1 : own ? .6 : .27, x->x == s->cycle ? HUE_PICKED : own ? HUE_CHANGED : 9);
        if (own) k.under = "*";
        if (x->x == now && x->x != s->cycle) { k.on = 1; k.hue = 0; }
        return k;
    }
    if (x->r == 3 && !x->x) {
        if (x->tap) { x->did = true; pick_round(s, -1); return dark(); }
        return lit("All", s->cycle < 0 ? 1 : .27, 9);
    }
    return dark();
}

static cell page_random(ctx *x) {
    if (x->r == 0) return bar(x, AP_RANDOM, HUE_FEEL);
    if (x->r == 1) return bar(x, AP_RANDOM_VELOCITY, HUE_FEEL_2);
    if (x->r == 2) return bar(x, AP_RANDOM_SUSTAIN, HUE_FEEL);
    if (x->x < 9) {
        cell k = bar(x, AP_DRIFT, HUE_FEEL_2);
        static const char *const EVERY[9] = {"Same", "16", "12", "8", "6", "4", "3", "2", "Always"};  // rounds
        snprintf(k.own, sizeof k.own, "%s", EVERY[x->x]);
        if (x->tap) DETAIL(x->s, x->t->v[AP_DRIFT] ? "How long a step keeps what it got" : "Every round is the same");
        return k;
    }
    if (x->x != 15) return dark();
    if (!x->tap) return lit("New", .6, HUE_FEEL);
    x->did = true;
    if (x->clear) { NO(x->s, "It makes new random amounts", "Nothing to clear here"); return dark(); }
    uint32_t r = x->c->rng;  // xorshift
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    x->c->rng = r;
    for (int i = 0; i < AGAR_TRACKS; i++) if (chosen(x->s, i)) x->s->p.t[i].seed = (uint16_t)((r >> 8) + (uint32_t)i * 77);
    bool any = x->t->v[AP_RANDOM] || x->t->v[AP_RANDOM_VELOCITY] || x->t->v[AP_RANDOM_SUSTAIN];
    SAY(x->s, any ? "Undo brings the old ones back" : "Turn up one of the rows above to hear them", "New random amounts");
    who(x->s);
    return dark();
}

// When a step plays: in which rounds, and whether Fill has a say. For the whole track, or for the steps that are picked below.
static void pick_more(agar_song *s, int step);
static void say_rounds(agar_song *s) {
    int which, count;
    agar_which_round(agar_get(&s->p.t[s->cur], AP_ROUNDS, s->step), &which, &count);
    char who[48];
    whom(s, true, who, sizeof who);
    if (count < 2) DETAIL(s, "%s: in every round", who);
    else if (count == 2) DETAIL(s, "%s: silent in the other round", who);
    else DETAIL(s, "%s: silent in the other %d rounds", who, count - 1);
}
static cell page_when(ctx *x) {
    static const char *const FILLS[3] = {"Fill makes no difference", "Only while Fill is on: hold or tap the last key of row 8", "Only while Fill is off. Fill takes it out"};
    int which, count, now = get(x, AP_ROUNDS);
    agar_which_round(now, &which, &count);
    if (x->r == 0) {
        int n = x->x + 1;
        if (n > 8) return dark();
        if (x->tap) {
            set(x, AP_ROUNDS, n < 2 ? 0 : AGAR_ONE_OF(which == count || which > n ? n : which, n));  // the last one stays the last one
            say_rounds(x->s);
            return dark();
        }
        cell k = lit("All", n == count ? 1 : .27, HUE_RHYTHM);
        if (n > 1) { k.text = NULL; snprintf(k.own, sizeof k.own, "of %d", n); }
        return k;
    }
    if (x->r == 1) {
        if (count < 2 || x->x >= count) return dark();
        if (x->tap) { set(x, AP_ROUNDS, AGAR_ONE_OF(x->x + 1, count)); say_rounds(x->s); return dark(); }
        cell k = num(x->x + 1, x->x + 1 == which ? 1 : .27, HUE_RHYTHM_2);
        if (atomic_load(&x->c->running) && mod((int)agar_round(x->t, atomic_load(&x->c->place)), count) == x->x) { k.on = 1; k.hue = 0; }
        return k;
    }
    if (x->r == 2) {
        if (x->x > 2) return dark();
        cell k = pick(x, AP_FILL, x->x, HUE_RHYTHM);
        if (x->tap) DETAIL(x->s, "%s", FILLS[agar_get(x->t, AP_FILL, x->s->step)]);
        return k;
    }
    int s = window(x->s, x->t) + x->x;
    if (s >= x->t->v[AP_STEPS]) return dark();
    uint16_t *locked = &x->t->locked[agar_slot(x->t, s)], ours = 1u << AL_ROUNDS | 1u << AL_FILL;
    if (x->tap && x->clear) {
        x->did = true;
        bool had = *locked & ours;
        *locked &= (uint16_t)~ours;
        if (had) SAY(x->s, "", "Step %d plays when the rest of the track does", s + 1);
        else ALREADY(x->s, "It has no rounds and no Fill of its own", "Step %d is already normal", s + 1);
        of_track(x->s, x->track);
        return dark();
    }
    if (x->tap) {
        x->did = true;
        pick_more(x->s, s);
        if (x->s->step >= 0) DETAIL(x->s, "The rows above are for %s now. Tap to add more or let go", x->s->more_steps ? "them" : "it");
        return dark();
    }
    cell k = num(s + 1, hit_at(x, s) ? resting(x, s) ? .3 : .85 : .13, *locked & ours ? HUE_CHANGED : 9);
    if (chosen_step(x->s, s)) { k.on = 1; k.hue = 14; }
    return playhead(x, k, s);
}

static cell (*const PAGES[16])(ctx *) = {page_steps, page_pulses, page_time, page_cycles, page_repeats, page_time, page_voicing, page_range,
    page_velocity, page_sustain, page_random, page_timing, page_pitch, page_scale, page_channel, page_when};

static void say_length(agar_song *s) {
    say_value(s, AP_LENGTH);
    DETAIL(s, isinf(AGAR_LENGTHS[s->p.t[s->cur].v[AP_LENGTH]]) ? "All its steps play before it starts over" : "Then it starts over, wherever it is");
}

static cell page_length(ctx *x) {
    if (x->r) return dark();
    if (x->tap) { set(x, AP_LENGTH, x->x); say_length(x->s); return dark(); }
    return val(AP_LENGTH, x->x, x->t->v[AP_LENGTH] == x->x ? 1 : .27, HUE_RHYTHM);
}

// The patterns of one bank on top, then the banks, and at the bottom when a new one comes in.
static cell view_patterns(ctx *x) {
    static const char *const WHEN[AGAR_WAIT_COUNT] = {"Now", "Beat", "1 bar", "2 bars", "4 bars", "8 bars"};
    agar_song *s = x->s;
    if (x->r == 0) {
        int sheet = s->bank * 16 + x->x;
        if (x->tap) { x->did = true; agar_sheet_press(x->c, sheet); return dark(); }
        bool full = agar_sheet_full(s, sheet);
        cell k = num(x->x + 1, sheet == s->sheet ? 1 : full ? .5 : .13, sheet == s->sheet ? 3 : 9);
        if (sheet == s->next_sheet) { k.hue = 3; k.on = atomic_load(&x->c->now_ms) / AGAR_BLINK_MS % 2 ? 1 : .13; }
        if (s->latch == LATCH_COPY && s->copy == COPY_SHEET && s->copy_what == sheet) k.hue = 14;
        return k;
    }
    if (x->r == 1) {
        if (x->tap) {
            if (x->clear) { NO(s, "Tap a pattern in the row above", "Clear takes one pattern at a time"); return dark(); }
            s->bank = x->x;
            SAY(s, "Its patterns are in the row above", "Bank %d", x->x + 1);
            return dark();
        }
        cell k = num(x->x + 1, x->x == s->bank ? 1 : s->full[x->x] || x->x == s->sheet / 16 ? .42 : .13, 15);
        k.under = x->x == s->sheet / 16 ? "now" : "";
        return k;
    }
    if (x->r == 2 || x->x >= AGAR_WAIT_COUNT) return dark();
    if (x->tap) {
        int was = s->wait;
        s->wait = x->clear ? 2 : x->x;
        x->did = true;
        SAY(s, "When a pattern you tap comes in, while the music plays", "Change: %s", s->wait ? WHEN[s->wait] : "at once");
        agar_tell(s, "Pattern change", WHEN[was], WHEN[s->wait]);
        return dark();
    }
    return lit(WHEN[x->x], x->x == s->wait ? 1 : .27, 2);
}

// The beat, how recording counts in, and whether that can be heard.
static cell view_tempo(ctx *x) {
    static const char *const BARS[5] = {"Off", "1 bar", "2 bars", "3 bars", "4 bars"};
    agar_song *s = x->s;
    if (x->r == 0) {
        double at = atomic_load(&x->c->place);
        bool on = atomic_load(&x->c->running), here = on && (int)(at - floor(at / 16) * 16) == x->x;
        if (x->tap) { say(s, "The beat of the song. A bar has four", "This row shows where the music is"); return dark(); }
        return num(x->x / 4 + 1, here ? 1 : x->x % 4 ? .05 : .4, here ? 0 : x->x ? 9 : 3);
    }
    if (x->r == 1 && x->x < 5) {
        if (x->tap) {
            int was = s->count_in;
            s->count_in = x->clear ? 1 : x->x;
            x->did = true;
            SAY(s, s->count_in ? "Rec counts first, then it records" : "Rec records at once", "Count-in: %s", s->count_in ? BARS[s->count_in] : "off");
            agar_tell(s, "Count-in", BARS[was], BARS[s->count_in]);
            return dark();
        }
        return lit(BARS[x->x], x->x == s->count_in ? 1 : .27, 1);
    }
    if (x->r == 2 && x->x < 2) {
        if (x->tap) {
            bool was = s->click;
            s->click = x->clear || !x->x;
            x->did = true;
            SAY(s, s->click ? "The synth of the track you record plays it" : "The beats that are left still show on the Rec key", "Count-in %s", s->click ? "can be heard" : "is silent");
            agar_tell(s, "Count-in sound", was ? "Click" : "Silent", s->click ? "Click" : "Silent");
            return dark();
        }
        return lit(x->x ? "Silent" : "Click", s->click == !x->x ? 1 : .27, 4);
    }
    return dark();
}

// The sounds, and one of a sound's settings on row 5. Every sound comes with settings of its own.
static void say_sound(agar_song *s) {
    int sound = s->p.t[s->cur].v[AP_SOUND];
    char who[48];
    whom(s, false, who, sizeof who);
    SAY(s, !sound && s->plays == AGAR_PLAYS_ALL ? "The one that goes with its MIDI channel" : AGAR_SOUND[sound].about, "%s: %s", who, agar_sound_name(s->plays, sound));
}
static void say_shape(agar_song *s) {
    const agar_track *t = &s->p.t[s->cur];
    int sound = t->v[AP_SOUND], param = AP_HARMONICS + s->shape, value = t->v[param];
    const char *is = agar_shape_here(sound, s->shape) ? agar_shape_words(sound, s->shape) : "This sound has no use for it";
    bool chord = !s->shape && is && !strcmp(is, "chord");
    SAY(s, "", "%s %d%%", AGAR_PARAMS[param].name, value);
    DETAIL(s, "%s: %s%s%s", agar_sound_name(s->plays, sound), is ? is : "", chord ? ", " : "", chord ? agar_chord_name(value) : "");
}
static void hear_sound(ctx *x) {  // one note, so that you hear what you choose
    int n[AGAR_POOL], sound = x->t->v[AP_SOUND];
    if (!x->s->plays) return;  // it would be another synth that plays it
    agar_pool(x->t, -1, n);
    if (!strcmp(AGAR_SOUND[sound].name, "Machine") || !strcmp(AGAR_SOUND[sound].name, "Drums")) n[0] = 36;
    preview(x, n, 1);
}
static void choose_sound(ctx *x, int sound) {  // the same one again: its settings as they were
    const agar_track was = *x->t;
    for (int i = 0; i < AGAR_TRACKS; i++) if (chosen(x->s, i)) agar_set_sound(&x->s->p.t[i], sound);
    x->did = true;
    if (!agar_shape_here(sound, x->s->shape)) x->s->shape = 0;
    say_sound(x->s);
    if (was.v[AP_SOUND] != sound || !memcmp(&was, x->t, sizeof was)) x->s->answer.param = AP_SOUND;
    else snprintf(x->s->answer.name, sizeof x->s->answer.name, "%s has the settings it came with", agar_sound_name(x->s->plays, sound));
    who(x->s);
    hear_sound(x);
}
static cell view_sound(ctx *x) {
    agar_song *s = x->s;
    int now = x->t->v[AP_SOUND];
    if (x->r < 2) {
        int sound = x->r * 16 + x->x;
        if (!agar_sound_here(s->plays, sound)) return dark();
        if (x->tap) { choose_sound(x, x->clear ? 0 : sound); return dark(); }
        return lit(agar_sound_name(s->plays, sound), sound == now ? 1 : .27, AGAR_SOUND[sound].hue);
    }
    if (x->r == 2) {
        if (x->x >= AGAR_SETTINGS || !agar_shape_here(now, x->x)) return dark();
        if (x->tap) {
            s->shape = x->x;
            if (x->clear) { unset(s, AP_HARMONICS + x->x); hear_sound(x); s->answer.param = (int8_t)(AP_HARMONICS + x->x); who(s); }
            x->did = true;
            say_shape(s);
            return dark();
        }
        return lit(AGAR_PARAMS[AP_HARMONICS + x->x].name, x->x == s->shape ? 1 : .42, 13);
    }
    if (x->r != 4 || !agar_shape_here(now, s->shape)) return dark();
    cell k = bar(x, AP_HARMONICS + s->shape, 13);
    if (x->tap) { say_shape(s); hear_sound(x); }
    return k;
}
static int next_sound(const agar_song *s, int by) {
    int sound = s->p.t[s->cur].v[AP_SOUND];
    do sound = mod(sound + by, AGAR_SOUNDS); while (!agar_sound_here(s->plays, sound));
    return sound;
}

// One parameter on all tracks: a column per track, two levels per row. The second function has the right half.
static int key_index(int param, int value) {
    const agar_param *p = &AGAR_PARAMS[param];
    int n = 0;
    for (int i = 0; i < p->key_count; i++) if (p->keys[i] <= value) n = i + 1;
    return n;
}
static cell view_mix(ctx *x) {
    int param = x->x < 8 ? PARS[x->s->par].first : PARS[x->s->par].second, track = x->x % 8;
    if (param < 0 || track >= AGAR_TRACKS || AGAR_PARAMS[param].kind == AGAR_CHOICE) return dark();
    int n = AGAR_PARAMS[param].key_count, hue = PARS[x->s->par].hue;
    if (x->x > 7) hue = second_hue(hue);
    agar_track *t = &x->s->p.t[track];
    int lowest = param == AP_PULSES ? 0 : AGAR_PARAMS[param].keys[0], full = (4 - x->r) * 2;
    int level = !lowest && !t->v[param] && AGAR_PARAMS[param].kind == AGAR_PLAIN ? 0 : (key_index(param, t->v[param]) * 8 + n - 1) / n;
    if (x->tap) {
        int v;
        x->did = true;
        if (x->clear) {
            v = normal(x->s, param, track);
            if (AGAR_PARAMS[param].lock >= 0) for (int j = 0; j < AGAR_STEPS; j++) t->locked[j] &= (uint16_t)~(1u << AGAR_PARAMS[param].lock);
        } else {
            int want = level == full ? full - 1 : full;
            v = AGAR_PARAMS[param].keys[clamp(want * n / 8 - 1, 0, n - 1)];
            if (level == 1 && x->r == 3 && t->v[param] != lowest) v = lowest;
            if (param == AP_PULSES) v = clamp(v, 0, t->v[AP_STEPS]);
        }
        char text[32];
        agar_set(t, param, -1, v);
        agar_format(param, t->v[param], text, sizeof text);
        SAY(x->s, "", "%s %s", AGAR_PARAMS[param].name, text);
        DETAIL(x->s, "Track %d%s", track + 1, x->s->temp ? ", temporary" : "");
        x->s->answer.param = (int8_t)param;
        x->s->answer.track = (int8_t)track;
        of_track(x->s, track);
        return dark();
    }
    cell k = level >= full ? lit("", 1, hue) : level == full - 1 ? lit("", .45, hue) : lit("", .1, hue);
    if (x->r == 3) { cell w = val(param, t->v[param], k.on, k.hue); k = w; }
    return k;
}

static void say_steps(agar_song *s) {
    int n = steps_chosen(s);
    if (!n) SAY(s, "Changes apply to every step", "Whole track %d", s->cur + 1);
    else if (n == 1) SAY(s, "Tap a parameter, then a value. Tap the step again to let go", "Step %d picked", s->step + 1);
    else SAY(s, "Tap a parameter, then a value. Tap one of them to let go", "%d steps picked", n);
}

static void pick_step(agar_song *s, int step) {  // this one alone, or nothing if it was picked
    bool was = chosen_step(s, step);
    drop_steps(s);
    s->more_tracks = 0;
    if (!was) s->step = step;
    say_steps(s);
}

static void pick_more(agar_song *s, int step) {  // in or out, next to the others
    s->more_tracks = 0;
    if (chosen_step(s, step)) drop_step(s, step);
    else if (s->step < 0) s->step = step;
    else s->more_steps |= 1ull << step;
    say_steps(s);
}

static bool step_held(agar_core *c, int but) {  // a picked step that is still held down, besides this one
    for (int k = 0; k < AGAR_STEPS; k++) if (k != but && chosen_step(&c->song, k) && atomic_load(&c->down[k])) return true;
    return false;
}

static void flip(ctx *x, int s) {  // adds or takes out a hit
    agar_track *t = x->t;
    bool hit = hit_at(x, s);
    int j = agar_slot(t, s), was = t->hand[j];
    char name[16];
    snprintf(name, sizeof name, "Step %d", s + 1);
    of_track(x->s, x->track);
    if (agar_tied(t, s)) {  // it plays again
        tie(t, s, false);
        if (!agar_hit(t, s)) { if (was < 0) t->v[AP_PULSES]++; t->hand[j] = 0; if (!agar_hit(t, s)) t->hand[j] = 1; }
        SAY(x->s, "", "Track %d, step %d on, not tied", x->track + 1, s + 1);
        agar_tell(x->s, name, "tied", "on");
        return;
    }
    t->hand[j] = 0;  // back to what Pulses made, or by hand if that isn't it
    if (was < 0) t->v[AP_PULSES]++;
    else if (agar_hit(t, s) == hit) {
        t->hand[j] = hit ? -1 : 1;
        if (hit) t->v[AP_PULSES] = (int16_t)(clamp(t->v[AP_PULSES], 1, t->v[AP_STEPS]) - 1);  // Pulses counts it no longer. When Pulses changes, it can come back
    }
    SAY(x->s, !hit && t->hand[j] ? "Placed by hand, so it stays when Pulses changes" : "", "Track %d, step %d %s", x->track + 1, s + 1, hit ? "off" : "on");
    agar_tell(x->s, name, hit ? "on" : "off", hit ? "off" : "on");
}

static bool heard(const agar_track *t, int step) {  // Length can start the track over before it gets there
    int from, to;
    agar_unheard(t, &from, &to);
    return step < from || step >= to;
}

static cell step_key(ctx *x, int s) {
    if (s >= x->t->v[AP_STEPS]) return dark();
    bool hit = hit_at(x, s);
    cell k = lit(x->t->locked[agar_slot(x->t, s)] ? "*" : "", hit ? .35 + .65 * agar_get(x->t, AP_VELOCITY, s) / 127 : .13, hit && agar_changed(x->t, s) ? HUE_CHANGED : x->t->hand[agar_slot(x->t, s)] > 0 ? 2 : 9);
    if (agar_tied(x->t, s)) k = lit("Tie", resting(x, s) ? .2 : .4, 14);
    if (hit && resting(x, s)) k.on = .27;
    if (!heard(x->t, s)) k.on = hit ? .27 : .06;
    return k;
}

static cell view_steps(ctx *x) {
    int s = x->r * 16 + x->x;
    if (s >= x->t->v[AP_STEPS]) return dark();
    if (x->tap) {
        x->did = true;
        if (x->clear) reset_step(x->s, x->track, s);
        else if (x->s->latch == LATCH_CTRL || step_held(x->c, s)) pick_more(x->s, s);
        else if (x->s->step >= 0) pick_step(x->s, s);
        else flip(x, s);
        return dark();
    }
    cell k = step_key(x, s);
    if (chosen_step(x->s, s)) { k.on = 1; k.hue = 14; }
    return playhead(x, k, s);
}

static void stage(agar_song *s, int track) {  // a mute that waits
    s->staged ^= (uint16_t)(1u << track);
    WAITS(s, UNTIL_MUTES, s->temp ? "They change together when Temp ends" : "They change together when you tap Mute again or let go", "Track %d%s", track + 1,
        s->staged >> track & 1 ? (s->p.t[track].mute ? " will come back" : " will drop out") : " stays as it is");
    if (!s->staged) s->answer.told = AGAR_CHANGED;  // nothing waits any more
}

static bool blink(agar_core *c) { return atomic_load(&c->now_ms) / AGAR_BLINK_MS % 2; }

static void go_to(agar_song *s, int track) {  // this track alone
    s->cur = track;
    s->more_tracks = 0;
    drop_steps(s);
}

// All tracks at once, a row each.
static cell view_tracks(ctx *x) {
    if (x->r >= AGAR_TRACKS) return dark();
    x->track = x->r;
    x->t = &x->s->p.t[x->r];
    int s = clamp(x->s->window, 0, 3) * 16 + x->x;
    if (x->tap) {
        x->did = true;
        if (x->s->latch == LATCH_MUTE) { stage(x->s, x->r); return dark(); }
        if (x->clear) { if (s < x->t->v[AP_STEPS]) reset_step(x->s, x->r, s); else x->did = false; return dark(); }
        go_to(x->s, x->r);
        if (s < x->t->v[AP_STEPS]) flip(x, s);
        else NO(x->s, "Steps makes it longer", "Track %d has %d steps", x->r + 1, x->t->v[AP_STEPS]);
        return dark();
    }
    if (s >= x->t->v[AP_STEPS]) return dark();
    cell k = step_key(x, s);
    if (x->r == x->s->cur && k.on < .2) k.on = .27;
    if (x->t->mute) { k.hue = 0; k.on = hit_at(x, s) ? .45 : .1; }
    if (x->s->staged >> x->r & 1 && blink(x->c)) { k.hue = x->t->mute ? 6 : 1; k.on = fmax(k.on, .42); }
    return playhead(x, k, s);
}

// Notes laid out in fourths: a half step per column, a fourth per row, F#1 at the bottom left if all eight rows were
// notes. The two lowest rows are for the tracks and the control keys. The other six start on E2 A2 D3 G3 C4 F4.
static int pointed(const agar_song *s, bool root);
static int key_note(const agar_song *s, int key) { return 30 + 5 * (7 - key / 16) + key % 16 + 12 * s->keys_octave; }

// Every color is the note's place above the root (agar_interval_color). With Ctrl: the plain notes, white like the
// white keys of a piano.
static cell view_keys(ctx *x) {
    int key = x->r * 16 + x->x, n = key_note(x->s, key), pc = mod(n, 12), lights = x->s->lights;
    if (x->tap || n < 0 || n > 127) return dark();
    const agar_degree *d = agar_find_degree(x->l, pc);
    int order = x->l->order[key];  // in the hand position, or -1
    cell k = dark();
    if (!x->s->learn.mode && atomic_load(&x->c->sounding[n]) >> x->track & 1) {
        k = lit("", 1, 0);
    } else if (x->s->latch == LATCH_CTRL) {
        if (0xAB5 >> pc & 1) k = lit("", .5, 0);
    } else if (d && (lights == LIGHTS_POSITION ? order >= 0 : lights == LIGHTS_CHORD ? !d->up || strchr("357", d->shortname[1]) : lights == LIGHTS_ROOTS ? !d->up : true)) {
        uint8_t color = agar_interval_color(d->shortname);
        k = lit("", (color & 7) / 7., color >> 3);
    }
    k.text = NULL;
    if (pc) snprintf(k.own, sizeof k.own, "%s", d ? d->name : AGAR_NOTE_NAMES[pc]);
    else if (d && d->name[1]) snprintf(k.own, sizeof k.own, "%s", d->name);  // B#
    else snprintf(k.own, sizeof k.own, "C%d", n / 12 - 1);
    k.under = d ? d->shortname : "";
    if (!x->s->point) return k;
    int fact = x->s->point - 1;
    if (key != pointed(x->s, true) && key != pointed(x->s, false)) { k.on = 0; return k; }
    k = lit("", key == pointed(x->s, true) ? .85 : 1, key == pointed(x->s, true) ? 3 : 0);
    k.text = NULL;
    agar_spell_fact(x->l, key == pointed(x->s, true) ? 0 : fact, k.own);
    k.under = key == pointed(x->s, true) ? "R" : AGAR_FACTS[fact].shortname;
    return k;
}

static const char *const LAYOUTS[LIGHTS_COUNT] = {"One position", "Full scale", "Chord notes", "Root only"};
static void say_layout(agar_song *s, const agar_lesson *l) {
    static const char *const HINTS[LIGHTS_COUNT] = {"One octave under one hand. Move puts it somewhere else", "Root yellow, 3rd pink, 5th light blue, 7th green. The rest dark blue",
        "Find the notes between them yourself", "Play the same shape from the root alone"};
    SAY(s, HINTS[s->lights], "%s, %s", LAYOUTS[s->lights], l->title);
}

// What the fingers on the Keys page are holding: a note and its place in the scale, an interval, or a chord.
static void say_keys(agar_core *c, int note) {
    agar_song *s = &c->song;
    agar_lesson l;
    agar_teach(s, &l);
    int n[AGAR_POOL] = {note}, count = 1;
    for (int k = 0; k < AGAR_KEYS && count < AGAR_POOL; k++) {
        bool there = c->live_note[k] < 0;
        for (int i = 0; i < count; i++) there |= n[i] == c->live_note[k];
        if (!there) n[count++] = c->live_note[k];
    }
    agar_sort(n, count);
    char list[72] = "", one[8];
    for (int i = 0; i < count; i++) {
        agar_spelled(&l, n[i], one);
        size_t at = strlen(list);
        snprintf(list + at, sizeof list - at, "%s%s", i ? " " : "", one);
    }
    const agar_degree *d = agar_find_degree(&l, mod(note, 12));
    if (count == 1 && !d) {
        SAY(s, "", "%s is not in %s", list, l.title);
    } else if (count == 1 && !d->up) {
        SAY(s, d->about, "%s is the root", list);
    } else if (count == 1) {
        SAY(s, "", "%s: %s of %s", list, d->longname, l.note[0].up ? AGAR_NOTE_NAMES[mod(note - d->up, 12)] : l.note[0].name);
        DETAIL(s, "%d half step%s. %s. From the root: %s", d->up, d->up > 1 ? "s" : "", d->about, d->shape);
    } else if (count == 2) {
        const char *name, *about;
        agar_interval(n[1] - n[0], &name, &about);
        SAY(s, "", "%s: %s", list, name);
        DETAIL(s, "%d half step%s. %s", n[1] - n[0], n[1] - n[0] > 1 ? "s" : "", about);
    } else {
        for (int i = 0; i < count; i++) {  // the lowest note is the likeliest root
            const char *kind = kind_of(n, count, n[i]);
            const agar_degree *root = agar_find_degree(&l, n[i] % 12), *bass = agar_find_degree(&l, n[0] % 12);
            if (!kind) continue;
            SAY(s, "", "%s %s: %s", root ? root->name : AGAR_NOTE_NAMES[n[i] % 12], kind, list);
            if (i) DETAIL(s, "With %s in the bass", bass ? bass->name : AGAR_NOTE_NAMES[n[0] % 12]);
            return;
        }
        SAY(s, "", "%s", list);
    }
}

static cell view_roll(ctx *x) {  // agar_roll_view draws it
    int step = window(x->s, x->t) + x->x;
    if (!x->tap) return dark();
    x->did = true;
    if (!x->clear) agar_roll_press(x->c, x->r, x->x);
    else if (step < x->t->v[AP_STEPS]) reset_step(x->s, x->track, step);
    return dark();
}

static cell top(ctx *x) {
    switch (x->s->view) {
        case AV_ROLL: return view_roll(x);
        case AV_PAGE: return PAGES[x->s->par](x);
        case AV_LENGTH: return page_length(x);
        case AV_MIX: return view_mix(x);
        case AV_TRACKS: return view_tracks(x);
        case AV_KEYS: return view_keys(x);
        case AV_PATTERNS: return view_patterns(x);
        case AV_TEMPO: return view_tempo(x);
        case AV_NOTE: return dark();  // see note.c
        case AV_SOUND: return view_sound(x);
        default: return view_steps(x);
    }
}

// ---------------------------------------------------------------- keys

static ctx context(agar_core *c, agar_song *s, int key, bool tap) {
    return (ctx){.c = c, .s = s, .t = &s->p.t[s->cur], .track = s->cur, .r = key / 16, .x = key % 16, .tap = tap};
}

int agar_view_rows(const agar_song *s) { return s->view == AV_TRACKS ? 7 : s->view == AV_KEYS || s->view == AV_ROLL || s->view == AV_NOTE ? 6 : s->view == AV_SOUND ? 5 : 4; }

static void home(agar_song *s) {
    s->view = AV_STEPS;
    if (s->step >= 0) say_steps(s);
    else SAY(s, "Tap to add or remove a hit, hold a step to change it alone", "Steps, track %d", s->cur + 1);
}

static void apply_mutes(agar_song *s) {
    char off[24] = "", on[24] = "";
    if (!s->staged) return;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!(s->staged >> i & 1)) continue;
        char *list = (s->p.t[i].mute ^= 1) ? off : on;
        size_t at = strlen(list);
        snprintf(list + at, sizeof off - at, " %d", i + 1);
    }
    SAY(s, "", "%s%s%s%s%s", off[0] ? "Muted:" : "", off, off[0] && on[0] ? ". " : "", on[0] ? "Plays again:" : "", on);
    s->staged = 0;
}

// ---------------------------------------------------------------- Clear and Copy

static void reset_step(agar_song *s, int track, int step) {
    agar_track *t = &s->p.t[track];
    int j = agar_slot(t, step);
    of_track(s, track);
    if (!t->hand[j] && !t->locked[j]) { ALREADY(s, "Nothing was placed or set by hand here", "Step %d is already normal", step + 1); return; }
    if (t->hand[j] < 0) t->v[AP_PULSES]++;  // a generated hit comes back
    t->hand[j] = 0;
    t->locked[j] = 0;
    SAY(s, "What you placed or set by hand is gone", "Track %d, step %d reset", track + 1, step + 1);
    snprintf(s->answer.name, sizeof s->answer.name, "Step %d is back to normal", step + 1);
}

// Everything on a parameter's page, back to normal.
static void reset_param(agar_song *s, int par) {
    const int all[4] = {PARS[par].first, PARS[par].second, PARS[par].extra, par == P_RANDOM ? AP_DRIFT : -1};
    if (s->step >= 0 && AGAR_PARAMS[all[0]].lock < 0) { NO(s, "Let go of the step first", "%s belong%s to the whole track", PARS[par].label, agar_many(PARS[par].label) ? "" : "s"); return; }
    for (int i = 0; i < 4; i++) if (all[i] >= 0 && (s->step < 0 || AGAR_PARAMS[all[i]].lock >= 0)) unset(s, all[i]);
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(s, i)) continue;
        agar_track *t = &s->p.t[i];
        if (par == P_PITCH) {
            for (int j = 0; j < AGAR_STEPS; j++) if (s->step < 0 || chosen_step(s, j)) t->locked[agar_slot(t, j)] &= (uint16_t)~(1u << AL_NOTES);
            if (s->step < 0) { t->notes[0] = (uint8_t)agar_home(t); t->note_count = 1; t->harmony_at = 0; }
        }
        if (s->step >= 0) continue;
        if (par == P_CYCLES) memset(t->cycle_has, 0, sizeof t->cycle_has);
        if (par == P_PULSES) memset(t->hand, 0, sizeof t->hand);
        if (par == P_CHANNEL) t->more_channels = t->input = t->mpe = 0;
    }
    SAY(s, "", "%s reset", PARS[par].label);
    say_whom(s, true);
    s->answer.reset = (int8_t)(par + 1);
    snprintf(s->answer.who, sizeof s->answer.who, "%.63s", s->detail);
}

static void say_mute(agar_song *s, int track, bool was, bool now) {
    char name[16];
    snprintf(name, sizeof name, "Track %d", track + 1);
    agar_tell(s, name, was ? "muted" : "plays", now ? "muted" : "plays");
    s->answer.tint = 1;
}

static bool clear_key(agar_song *s, int r, int x) {  // on the parameter row and the track row
    int track = x % 8;
    if (r == 6 && x == 7) {
        for (int i = 0; i < AGAR_TRACKS; i++) if (chosen(s, i)) agar_set_sound(&s->p.t[i], 0);
        say_sound(s);
        s->answer.param = AP_SOUND;
        who(s);
        return true;
    }
    if (r == 6 && track >= AGAR_TRACKS) return false;
    if (r == 6 && x > 7) {
        bool was = s->p.t[track].mute;
        s->p.t[track].mute = 0;
        SAY(s, "", "Track %d plays", track + 1);
        if (was) say_mute(s, track, true, false); else ALREADY(s, "Clear on a mute lets the track play again", "Track %d isn't muted", track + 1);
    } else if (r == 6) {
        agar_cycle_out(s);
        agar_track was = s->p.t[track];
        agar_track_reset(&s->p.t[track], track);
        agar_keep_sound(&s->p.t[track], &was);
        if (track == s->cur) drop_steps(s);
        SAY(s, "Undo brings it back", "Track %d cleared", track + 1);
    } else {
        if (PARS[x].first < 0) return false;
        reset_param(s, x);
    }
    return true;
}

static void copy_step(agar_track *to, int b, const agar_track *from, int a) {
    bool hit = agar_struck(from, a);
    int j = agar_slot(to, b), i = agar_slot(from, a);
    if (to->hand[j] < 0) { to->hand[j] = 0; to->v[AP_PULSES]++; }
    if (agar_struck(to, b) != hit) {
        if (hit) to->hand[j] = 1;
        else if (to->hand[j] > 0) to->hand[j] = 0;
        if (agar_struck(to, b) != hit) { to->hand[j] = -1; to->v[AP_PULSES]--; }
    }
    to->locked[j] = from->locked[i];
    memcpy(to->lock[j], from->lock[i], sizeof to->lock[j]);
    memcpy(to->lock_notes[j], from->lock_notes[i], sizeof to->lock_notes[j]);
    to->lock_note_count[j] = from->lock_note_count[i];
}

static void copy_param(agar_track *to, const agar_track *from, int par) {
    const int all[4] = {PARS[par].first, PARS[par].second, PARS[par].extra, par == P_RANDOM ? AP_DRIFT : -1};
    for (int i = 0; i < 4; i++) {
        if (all[i] < 0) continue;
        int lock = AGAR_PARAMS[all[i]].lock;
        if (all[i] == AP_ROOT) agar_set(to, AP_ROOT, -1, from->v[AP_ROOT]); else to->v[all[i]] = from->v[all[i]];
        if (lock >= 0) for (int j = 0; j < AGAR_STEPS; j++) {
            int a = agar_slot(from, j), b = agar_slot(to, j);
            to->locked[b] = (uint16_t)((to->locked[b] & ~(1u << lock)) | (from->locked[a] & 1u << lock));
            to->lock[b][lock] = from->lock[a][lock];
        }
    }
    if (par == P_PULSES) memcpy(to->hand, from->hand, sizeof to->hand);
    if (par == P_CHANNEL) { to->more_channels = from->more_channels; to->input = from->input; to->mpe = from->mpe; }
    if (par == P_SCALE) to->user_scale = from->user_scale;
    if (par == P_RANDOM) to->seed = from->seed;
    if (par == P_CYCLES) { memcpy(to->cycle_has, from->cycle_has, sizeof to->cycle_has); memcpy(to->cycle, from->cycle, sizeof to->cycle); }
    if (par != P_PITCH) return;
    memcpy(to->notes, from->notes, sizeof to->notes);
    to->note_count = from->note_count;
    to->harmony_at = from->harmony_at;
    for (int j = 0; j < AGAR_STEPS; j++) {
        int a = agar_slot(from, j), b = agar_slot(to, j);
        to->locked[b] = (uint16_t)((to->locked[b] & ~(1u << AL_NOTES)) | (from->locked[a] & 1u << AL_NOTES));
        memcpy(to->lock_notes[b], from->lock_notes[a], sizeof to->lock_notes[b]);
        to->lock_note_count[b] = from->lock_note_count[a];
    }
}

// First what, then where to, as often as you like.
static void copy_key(agar_song *s, int r, int x) {
    int track = x % 8, step = -1;
    agar_cycle_out(s);  // whole tracks and settings, with all their rounds
    if (r < agar_view_rows(s)) {
        if (s->view != AV_STEPS && s->view != AV_TRACKS && s->view != AV_ROLL) { NO(s, "Tap a parameter or a track. Steps on the page Euclid opens", "This can't be copied by itself"); return; }
        track = s->view == AV_TRACKS ? r : s->cur;
        step = s->view == AV_TRACKS ? clamp(s->window, 0, 3) * 16 + x : s->view == AV_ROLL ? window(s, &s->p.t[track]) + x : r * 16 + x;
        if (track >= AGAR_TRACKS || step >= s->p.t[track].v[AP_STEPS]) return;
        if (s->copy != COPY_STEP) {
            s->copy = COPY_STEP;
            s->copy_track = track;
            s->copy_what = step;
            WAITS(s, UNTIL_COPIED, "Now tap the steps it goes to", "Step %d copied", step + 1);
        } else if (s->copy_what < s->p.t[s->copy_track].v[AP_STEPS]) {
            copy_step(&s->p.t[track], step, &s->p.t[s->copy_track], s->copy_what);
            SAY(s, "", "Track %d, step %d is now like step %d", track + 1, step + 1, s->copy_what + 1);
        }
    } else if (r < 6) {
        int par = r == 5 ? x : s->par;
        if (PARS[par].first < 0) return;
        s->copy = COPY_PARAM;
        s->copy_track = s->cur;
        s->copy_what = par;
        WAITS(s, UNTIL_COPIED, "Now tap the tracks it goes to", "%s of track %d copied", PARS[par].label, s->cur + 1);
    } else if (r == 6 && track < AGAR_TRACKS) {
        agar_track *to = &s->p.t[track], *from = &s->p.t[s->copy_track];
        if (s->copy == COPY_PARAM) {
            copy_param(to, from, s->copy_what);
            SAY(s, "", "Track %d has the %s of track %d", track + 1, PARS[s->copy_what].label, s->copy_track + 1);
        } else if (s->copy == COPY_TRACK && to == from) {
            WAITS(s, UNTIL_COPIED, "Now tap the tracks it goes to", "Track %d copied", track + 1);
        } else if (s->copy == COPY_TRACK) {
            agar_track was = *to;
            *to = *from;
            to->mute = was.mute;  // it stays on its own synth
            to->v[AP_CHANNEL] = was.v[AP_CHANNEL];
            to->more_channels = was.more_channels;
            to->input = was.input;
            to->mpe = was.mpe;
            agar_keep_sound(to, &was);
            if (track == s->cur) drop_steps(s);
            SAY(s, "", "Track %d now plays what track %d plays", track + 1, s->copy_track + 1);
            DETAIL(s, "Still on channel %d", to->v[AP_CHANNEL]);
        } else {
            s->copy = COPY_TRACK;
            s->copy_track = track;
            WAITS(s, UNTIL_COPIED, "Now tap the tracks it goes to", "Track %d copied", track + 1);
        }
    }
}

static void end_temp(agar_core *c) {
    agar_cycle_out(&c->song);
    memcpy(&c->song.p, &c->original, sizeof c->original);
    c->song.temp = false;
    bool changed = memcmp(&c->raw, &c->original, sizeof c->raw);
    if (changed) DONE(&c->song, "Undo brings the change back, if you want to keep it", "Back to where you were");
    else SAY(&c->song, "Nothing was changed while it was on", "Temp off");
    apply_mutes(&c->song);  // mutes that waited for this moment
}

static void end_latch(agar_song *s) {
    if (s->latch == LATCH_MUTE && !s->temp) apply_mutes(s);
    else if (s->latch == LATCH_MUTE && s->staged) say(s, "Mutes wait", "They land when Temp ends");
    s->latch = LATCH_NONE;
    s->copy = COPY_NOTHING;
}

static void undo(agar_core *c) {
    agar_song *s = &c->song;
    agar_cycle_out(s);
    if (agar_sheet_undo(c)) return;
    if (!s->undos) { NO(s, "You are where this pattern was opened", "Nothing to undo"); return; }
    c->history_at = (c->history_at + AGAR_UNDO - 1) % AGAR_UNDO;
    memcpy(&s->p, &c->history[c->history_at], sizeof s->p);
    s->undos--;
    c->changes++;
    for (int j = s->p.t[s->cur].v[AP_STEPS]; j < AGAR_STEPS; j++) drop_step(s, j);
    SAY(s, "", "Undone");
    if (s->undos) DETAIL(s, "%d more to go", s->undos); else DETAIL(s, "Nothing more to undo");
    agar_undone(c, c->history_at);
}

void agar_keep(agar_core *c) {
    int in = c->song.in;
    agar_cycle_out(&c->song);
    memcpy(&c->before, &c->song.p, sizeof c->before);
    if (in) agar_cycle_in(&c->song, in - 1);
}

void agar_remember(agar_core *c) {  // after a change: keep how it was
    int in = c->song.in;
    agar_cycle_out(&c->song);
    bool same = !memcmp(&c->before, &c->song.p, sizeof c->before);
    if (in) agar_cycle_in(&c->song, in - 1);
    if (same) return;
    memcpy(&c->history[c->history_at], &c->before, sizeof c->before);
    c->history_at = (c->history_at + 1) % AGAR_UNDO;
    if (c->song.undos < AGAR_UNDO) c->song.undos++;
    c->changes++;
}

// The keys that change what other keys do: Mute, Clear and Ctrl. Ctrl and Clear together copy.
static void say_latch(agar_song *s, int x, bool copy) {
    static const char *const HINTS[5] = {"", "Tap tracks. They change together when you tap Mute again or let go", "Tap a parameter, a value, a track or a step to reset it",
        "The Values row shows the second function. Steps: tap several to change them together", "Tap a track, a step or a parameter. Then tap where it goes"};
    const char *hint = HINTS[s->latch];
    if (s->latch == LATCH_CTRL && s->view == AV_KEYS) hint = "The plain notes, without the scale: sharps and flats are dark";
    if (s->latch == LATCH_CTRL && s->view == AV_PAGE && s->par == P_PITCH) hint = "Harmony on the Values row. The Oct keys move the notes";
    if (s->view == AV_NOTE) hint = s->latch == LATCH_CLEAR ? "Tap a setting: these notes are like the rest of the track again" : "The second function of every setting, like Probability for Velocity";
    SAY(s, hint, "%s on", copy ? "Copy" : CONTROLS[x]);
}
static void switch_latch(agar_core *c, int x) {
    agar_song *s = &c->song;
    int latch = x == K_MUTE ? LATCH_MUTE : x == K_CLEAR ? LATCH_CLEAR : LATCH_CTRL;
    bool copy = s->view != AV_NOTE && ((s->latch == LATCH_CTRL && latch == LATCH_CLEAR) || (s->latch == LATCH_CLEAR && latch == LATCH_CTRL));
    if (s->latch == latch || (s->latch == LATCH_COPY && latch != LATCH_MUTE)) {
        const char *name = s->latch == LATCH_COPY ? "Copy" : CONTROLS[x];
        bool lands = s->staged;
        end_latch(s);
        if (!lands) SAY(s, "", "%s off", name);
        return;
    }
    end_latch(s);
    s->latch = copy ? LATCH_COPY : latch;
    c->opened[112 + x] = 1;
    say_latch(s, x, copy);
    if (latch != LATCH_CLEAR || copy || s->par != P_REPEATS || (s->view != AV_PAGE && s->view != AV_MIX)) return;
    for (int i = 0; i < AGAR_ECHOES; i++) if (s->view == AV_MIX || chosen(s, c->echoes[i].track)) c->echoes[i].active = false;
    {
        char hint[96];
        snprintf(hint, sizeof hint, "%s", s->detail);
        DETAIL(s, "Repeats that were running have stopped. %s", hint);
    }
}

static void open_patterns(agar_core *c) {
    agar_song *s = &c->song;
    c->back = s->view;
    s->view = AV_PATTERNS;
    s->bank = s->sheet / 16;
    drop_steps(s);
    s->more_tracks = 0;
    SAY(s, "Tap one to change to it. What you do in a pattern stays in it", "Pattern %d, bank %d", s->sheet % 16 + 1, s->sheet / 16 + 1);
}

static void open_list(agar_core *c) { agar_practice_do(c, AGAR_DO_LEARN, AGAR_OPEN(LEARN_LIST, 0)); }

static void switch_sound(agar_core *c) {  // the Sound key: there, and back to where you were
    agar_song *s = &c->song;
    if (s->view == AV_SOUND) {
        s->view = s->sound_from;
        if (s->view == AV_STEPS) home(s);
        else if (s->view == AV_KEYS) { agar_teach(s, &c->lesson); say_layout(s, &c->lesson); }
        else SAY(s, "", "Track %d", s->cur + 1);
        return;
    }
    if (s->view == AV_KEYS) agar_practice_loaded(c);  // a game is over
    s->sound_from = s->view == AV_KEYS || s->view == AV_PAGE || s->view == AV_MIX || s->view == AV_LENGTH ? s->view : AV_STEPS;
    s->view = AV_SOUND;
    drop_steps(s);
    say_sound(s);
    if (!s->plays) DETAIL(s, "This Petri only sends notes. In AUM, Petri with sounds is an instrument and plays these");
}

static void change_layout(agar_core *c, bool move) {  // on the Keys page
    agar_song *s = &c->song;
    if (s->latch == LATCH_CTRL) s->latch = LATCH_NONE;  // or the change couldn't be seen
    if (move) s->place = (s->place + 1) % 1000;
    else s->lights = (s->lights + 1) % LIGHTS_COUNT;
    agar_teach(s, &c->lesson);
    say_layout(s, &c->lesson);
    if (move && s->lights > LIGHTS_POSITION) NO(s, "Only the layout One position has a place to move", "Move does nothing here");
}

static void switch_fill(agar_core *c, bool on) {  // tap it, or hold it as long as it is meant to last
    agar_song *s = &c->song;
    bool any = false;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        any |= s->p.t[i].v[AP_FILL] != 0;
        for (int j = 0; j < s->p.t[i].v[AP_STEPS]; j++) any |= s->p.t[i].locked[j] >> AL_FILL & 1 && s->p.t[i].lock[j][AL_FILL];
        for (int j = 0; j < s->p.t[i].v[AP_CYCLES]; j++) any |= s->p.t[i].cycle_has[j] >> AP_FILL & 1 && s->p.t[i].cycle[j][AP_FILL];
    }
    atomic_store(&c->fill, on);
    for (int i = 0; i < AGAR_TRACKS; i++) c->pass_known[i] = false;  // other steps play now, so Style gets to other places
    c->opened[112 + K_OURS] = on;
    SAY(s, !any ? "No step waits for it yet. The When key says which ones do" : on ? "Steps set to In Fill play, those set to No Fill don't" : "", "Fill %s", on ? "on" : "off");
}

static void say_tracks(agar_song *s) { SAY(s, "Tap to add or remove a hit, hold a key to open its track", "All %d tracks", AGAR_TRACKS); }
static void say_tempo(agar_core *c) { SAY(&c->song, "Petri follows AUM, so set the tempo there. Below: the count before recording", "Tempo %d", (int)(atomic_load(&c->tempo_x100) / 100)); }

static void control(agar_core *c, int x) {
    agar_song *s = &c->song;
    int key = 112 + x;
    c->opened[key] = 0;
    if (s->view == AV_NOTE) {
        if (x == K_PATTERN || x == K_MUTE || x == K_LENGTH || x == K_TEMPO || x == K_PREV || x == K_NEXT) return;
        if (x == K_EUCLID || x == K_PETRI || x == K_BIBLION) s->latch = LATCH_NONE;
        if (x == (s->note.from == AV_ROLL ? K_BIBLION : K_EUCLID)) { agar_note_close(c); if (s->view == AV_STEPS) home(s); return; }
    }
    if (s->latch == LATCH_CLEAR && (x == K_PLAY || x == K_LENGTH || x == K_BIBLION)) {
        if (x == K_BIBLION) {
            agar_roll_wipe(c, s->cur);
        } else if (x == K_PLAY) {
            c->panic = true;
            say(s, "All notes off", "For a synth that got stuck on a note");
        } else {
            unset(s, AP_LENGTH);
            say_length(s);
        }
        if (!atomic_load(&c->down[112 + K_CLEAR])) end_latch(s);
        return;
    }
    if (s->view == AV_KEYS && agar_practice_control(c, x)) return;  // Learn, Next, Show me
    switch (x) {
        case K_PLAY: {
            bool on = !atomic_load(&c->running), host = atomic_load(&c->host_playing);
            atomic_store(&c->running, on);
            say(s, on ? "Playing" : "Stopped", host ? (on ? "In step with AUM" : "AUM is still running") : on ? "On its own, at AUM's tempo" : "");
            break;
        }
        case K_TEMP:
            if (s->temp) { end_temp(c); break; }
            agar_cycle_out(s);
            memcpy(&c->original, &s->p, sizeof s->p);
            s->temp = true;
            c->opened[key] = 1;
            say(s, "Temp on", "Change anything. Tap Temp again, or let go, to snap back");
            break;
        case K_MUTE: case K_CLEAR: case K_CTRL: switch_latch(c, x); break;
        case K_LENGTH:
            if (s->view == AV_LENGTH) { home(s); break; }
            s->view = AV_LENGTH;
            say_length(s);
            break;
        case K_TEMPO:
            if (s->view == AV_TEMPO) { home(s); break; }
            if (s->view == AV_KEYS) agar_practice_loaded(c);
            s->view = AV_TEMPO;
            say_tempo(c);
            break;
        case K_PATTERN:
            if (s->view == AV_PATTERNS) { home(s); break; }
            if (s->view == AV_KEYS) agar_practice_loaded(c);
            open_patterns(c);
            c->opened[key] = 1;
            break;
        case K_UNDO: undo(c); break;
        case K_EUCLID:  // from anywhere to the steps, and from there to all tracks and back
            if (s->view != AV_STEPS) { home(s); break; }
            s->view = AV_TRACKS;
            go_to(s, s->cur);
            say_tracks(s);
            break;
        case K_PETRI:  // the keys, and from there to the list of theory and games and back
            if (s->view == AV_KEYS && !s->learn.mode) { open_list(c); break; }
            agar_practice_loaded(c);
            s->view = AV_KEYS;
            go_to(s, s->cur);
            agar_teach(s, &c->lesson);
            say_layout(s, &c->lesson);
            break;
        case K_BIBLION:
            if (s->view != AV_ROLL) {
                if (s->step >= 0) s->window = s->step / 16;  // a picked step: that is what you want to see
                if (s->view == AV_NOTE) s->window = s->note.step / 16;
                s->view = AV_ROLL;
                go_to(s, s->cur);
            }
            agar_roll_open(c);
            break;
        case K_OURS:
            if (s->view == AV_ROLL) agar_roll_rows(c, -1);
            else if (s->view == AV_KEYS) change_layout(c, false);
            else switch_fill(c, !atomic_load(&c->fill));
            break;
        case K_PREV: case K_NEXT: {
            int by = x == K_NEXT ? 1 : -1, last = 0;
            if (s->view == AV_SOUND) { ctx y = context(c, s, 0, true); choose_sound(&y, next_sound(s, by)); break; }
            if (s->view == AV_PATTERNS) { agar_sheet_press(c, s->bank * 16 + mod((s->next_sheet >= 0 ? s->next_sheet : s->sheet) + by, 16)); break; }
            if (s->view == AV_KEYS) {
                int was = s->keys_octave;
                s->keys_octave = clamp(s->keys_octave + by, -2, 3);
                char low[6], high[6];
                note_name(key_note(s, 80), low);
                note_name(key_note(s, 15), high);
                SAY(s, "", "Keys from %s to %s", low, high);
                if (s->keys_octave) DETAIL(s, "%d octave%s %s than usual", abs(s->keys_octave), abs(s->keys_octave) > 1 ? "s" : "", s->keys_octave > 0 ? "higher" : "lower");
                if (was == s->keys_octave) NO(s, "There are no more octaves that way", "That is as far as it goes");
                break;
            }
            for (int i = 0; i < AGAR_TRACKS; i++) if (i == s->cur || s->view == AV_TRACKS) last = clamp((s->p.t[i].v[AP_STEPS] - 1) / 16, last, 3);
            int was = clamp(s->window, 0, last);
            s->window = clamp(was + by, 0, last);
            SAY(s, last ? "On the pages with one column per step" : "Tracks with more than 16 steps have more pages", "Steps %d to %d", s->window * 16 + 1, s->window * 16 + 16);
            if (was == s->window) { if (last) NO(s, by > 0 ? "The track ends here" : "The track begins here", "Steps %d to %d", s->window * 16 + 1, s->window * 16 + 16); else NO(s, "Tracks with more than 16 steps have more pages", "There is only one page"); }
            if (s->view == AV_ROLL) agar_roll_find(s, false);
            break;
        }
    }
}

static void choose_track(agar_song *s, int track) {
    go_to(s, track);
    if (s->view == AV_PAGE && s->par == P_PITCH) find_notes(s);
    if (s->view == AV_ROLL) agar_roll_find(s, true);
    if (s->view == AV_SOUND) { say_sound(s); return; }
    const agar_track *t = &s->p.t[track];
    char scale[16], root[16];
    agar_format(AP_SCALE, t->v[AP_SCALE], scale, sizeof scale);
    agar_format(AP_ROOT, t->v[AP_ROOT], root, sizeof root);
    SAY(s, "", "Track %d", track + 1);
    DETAIL(s, "%s%d pulses over %d steps, %s %s, channel %d", t->mute ? "Muted. " : "", t->v[AP_PULSES], t->v[AP_STEPS], root, scale, t->v[AP_CHANNEL]);
}

static void track_row(agar_core *c, int x) {  // tracks on the left, their mutes on the right
    agar_song *s = &c->song;
    int track = x % 8;
    if (x == 7 && s->view != AV_ROLL && s->latch != LATCH_MUTE) { switch_sound(c); return; }
    if (s->view == AV_ROLL && x == 7) agar_roll_freeze(c, s->cur);
    if (s->view == AV_ROLL && x == 15) agar_roll_rows(c, 1);
    if (s->view == AV_KEYS && x == 15 && s->latch != LATCH_MUTE) change_layout(c, true);
    if (track >= AGAR_TRACKS) return;
    if (s->latch == LATCH_MUTE) { stage(s, track); return; }
    if (x > 7) {
        s->p.t[track].mute ^= 1;
        SAY(s, s->temp ? "Until Temp ends" : "", "Track %d %s", track + 1, s->p.t[track].mute ? "muted" : "plays again");
        say_mute(s, track, !s->p.t[track].mute, s->p.t[track].mute);
        return;
    }
    bool held = false;
    for (int i = 0; i < AGAR_TRACKS; i++) held |= i != track && chosen(s, i) && atomic_load(&c->down[96 + i]);
    if (!held || track == s->cur || s->view == AV_KEYS) { choose_track(s, track); return; }
    drop_steps(s);
    s->more_tracks ^= (uint16_t)(1u << track);
    whom(s, false, s->title, sizeof s->title);
    DETAIL(s, "%s", s->more_tracks ? "Changes go to all of them. Tap one track alone to end it" : "");
}

// A parameter's own page has all of its values on row 1, so the Values row would only say it again. Three pages show a column per
// step or a keyboard there instead.
bool agar_values_above(const agar_song *s) {
    return (s->view == AV_PAGE && s->par != P_VELOCITY && s->par != P_SUSTAIN && s->par != P_PITCH) || s->view == AV_LENGTH || s->view == AV_PATTERNS || s->view == AV_TEMPO;
}

static bool not_for_steps(const agar_song *s, int par) { return s->step >= 0 && PARS[par].first >= 0 && AGAR_PARAMS[PARS[par].first].lock < 0; }  // a picked step can't have that for itself
static bool refused(agar_song *s, int par) {
    if (!not_for_steps(s, par)) return false;
    NO(s, "Let go of the step first", "%s belong%s to the whole track", PARS[par].label, agar_many(PARS[par].label) ? "" : "s");
    return true;
}

static void open_page(agar_song *s, int par);
static void say_page(agar_song *s);
static void say_mix(agar_song *s);
static void tap(agar_core *c, int key) {
    agar_song *s = &c->song;
    c->acted = key;
    ctx x = context(c, s, key, true);
    if (x.r == 7) { control(c, x.x); return; }
    if (s->view == AV_NOTE) { if (x.r == 6 && x.x > 7) track_row(c, x.x); else agar_note_press(c, key); return; }
    if (s->latch == LATCH_COPY) {
        int value;
        if (s->view == AV_SOUND && x.r < 5) { NO(s, "Tap a parameter or a track", "This can't be copied by itself"); return; }
        if (s->view == AV_PATTERNS && x.r < 4) { if (!x.r) top(&x); return; }
        if (x.r != 4 || x.r < agar_view_rows(s) || key_value(&x, PARS[s->par].first, x.x, &value)) copy_key(s, x.r, x.x);
        return;
    }
    if (s->latch == LATCH_CLEAR) {
        x.clear = true;
        if (x.r < agar_view_rows(s)) top(&x);
        else if (x.r == 4) { if (PARS[s->par].first >= 0 && !agar_values_above(s)) bar(&x, PARS[s->par].first, 0); }
        else x.did = clear_key(s, x.r, x.x);
        if (x.did && !atomic_load(&c->down[112 + K_CLEAR])) s->latch = LATCH_NONE;
        return;
    }
    if (x.r < agar_view_rows(s)) {
        top(&x);
        if (s->view == AV_PAGE && s->par == P_PITCH && s->step < 0 && x.x < 13 && x.x != 7 && agar_roll_all_drawn(x.t)) DETAIL(s, "These notes are for Pulses, and this track is all drawn. Pick a step with Ctrl, or use Biblion");
    } else if (x.r == 4) {
        const par_info *p = &PARS[s->par];
        bool second = s->latch == LATCH_CTRL;
        if (agar_values_above(s)) { NO(s, "This row is for the page with the steps", "Nothing here"); return; }
        if (p->first < 0 || refused(s, s->par)) return;
        if (second && s->par == P_PITCH) { if (x.x % 15 == 0) harmony(&x, x.x ? 1 : -1); }
        else bar(&x, second && p->second >= 0 ? p->second : p->first, 0);
    } else if (x.r == 5) {
        const par_info *p = &PARS[x.x];
        if (p->first < 0) { NO(s, "Nothing is behind it", "Free key"); return; }
        if (refused(s, x.x)) return;
        bool same = s->par == x.x;
        s->par = x.x;
        if (s->step >= 0 && s->view == AV_STEPS) { say_value(s, p->first); s->answer.param = -1; return; }  // it only shows the value
        if (same && (s->view == AV_MIX || s->view == AV_PAGE)) { home(s); return; }
        open_page(s, x.x);
    } else {
        track_row(c, x.x);
    }
}

static bool amounts(int par) { return AGAR_PARAMS[PARS[par].first].kind != AGAR_CHOICE && par != P_CHANNEL; }  // more or less, not one of several names

static void open_page(agar_song *s, int par) {
    s->par = par;
    s->view = AV_PAGE;
    if (par == P_PITCH) find_notes(s);
    say_page(s);
}
static void say_page(agar_song *s) {
    int par = s->par;
    SAY(s, "", "%s page, ", PARS[par].label);
    size_t at = strlen(s->title);
    whom(s, true, s->title + at, sizeof s->title - at);
    s->title[at] = (char)(s->title[at] | 0x20);  // "Track" in the middle of a sentence
    DETAIL(s, "Tap %s again to go back%s", PARS[par].label, s->step < 0 && amounts(par) ? ". Hold it for all tracks" : "");
}

static void open_mix(agar_song *s, int par) {  // one parameter on all tracks
    s->par = par;
    s->view = AV_MIX;
    say_mix(s);
}
static void say_mix(agar_song *s) {
    const par_info *p = &PARS[s->par];
    bool two = p->second >= 0 && AGAR_PARAMS[p->second].kind != AGAR_CHOICE;
    SAY(s, "", "%s on all tracks", AGAR_PARAMS[p->first].name);
    if (two) SAY(s, "", "%s left, %s right", AGAR_PARAMS[p->first].name, AGAR_PARAMS[p->second].name);
    DETAIL(s, "A column per track. Tap %s again to go back", p->label);
}

static bool holdable(const agar_song *s, int key) {
    int r = key / 16;
    if (key == 112 + K_OURS && s->view == AV_KEYS && !s->learn.mode) return true;
    if (key == 112 + K_PETRI || key == 112 + K_BIBLION) return s->latch != LATCH_CLEAR && s->latch != LATCH_COPY;
    if (r == 7 || s->view == AV_KEYS || s->view == AV_ROLL || s->view == AV_NOTE || s->latch == LATCH_CLEAR || s->latch == LATCH_COPY) return false;
    if (s->view == AV_TRACKS) return r < AGAR_TRACKS && s->latch != LATCH_MUTE;
    return (r < 4 && s->view == AV_STEPS && s->latch != LATCH_CTRL && key < s->p.t[s->cur].v[AP_STEPS]) || (r == 5 && PARS[key % 16].first >= 0 && !not_for_steps(s, key % 16));
}

// The note menu for a step. An empty one gets a hit first, a tied one belongs to the note before it.
static void hold_step(agar_core *c, int step, int key) {
    agar_song *s = &c->song;
    ctx x = context(c, s, step, true);
    int n = x.t->v[AP_STEPS];
    if (step < 0 || step >= n) return;
    for (int i = 0; i < n && agar_tied(x.t, step); i++) step = (step + n - 1) % n;
    if (!agar_hit(x.t, step)) flip(&x, step);
    s->answer.told = AGAR_NO_ANSWER;  // the menu opens, that is what counts
    s->answer.name[0] = 0;
    agar_note_open(c, step, -1, key);
}

static bool several(agar_core *c, int step) {  // is another step held as well?
    for (int k = 0; k < AGAR_STEPS; k++) if (k != step && c->pending[k]) return true;
    return step_held(c, step);
}

static void hold(agar_core *c, int key) {
    agar_song *s = &c->song;
    if (!holdable(s, key)) return;  // something else happened since it was pressed
    if (key == 112 + K_PETRI) { if (s->learn.mode != LEARN_LIST || s->learn.kind) open_list(c); return; }
    if (key == 112 + K_BIBLION) { agar_rec_switch(c); return; }
    if (key == 112 + K_OURS) {  // Layout: its tap has changed the layout already
        s->lights = (s->lights + LIGHTS_COUNT - 1) % LIGHTS_COUNT;
        open_page(s, P_SCALE);
        DETAIL(s, "Tap Petri to go back to the keys");
        return;
    }
    if (s->view == AV_TRACKS) { choose_track(s, key / 16); s->view = AV_STEPS; return; }
    if (key / 16 == 5) { if (s->step < 0 && amounts(key % 16)) open_mix(s, key % 16); else open_page(s, key % 16); return; }
    if (!several(c, key)) hold_step(c, key, key);
    else if (!step_held(c, key)) pick_step(s, key);
    else if (!chosen_step(s, key)) pick_more(s, key);  // steps held together are picked together
}

static bool is_choice(const agar_song *s, int key) {  // on the Keys page: it plays no note, it answers or opens something
    const agar_learn *l = &s->learn;
    return l->mode == LEARN_LIST || (l->mode == LEARN_HEAR && (key / 16 == 5 || agar_ear_chooses(l)));
}

// Help: held as long as its key is held, or tapped until the next tap. The other keys are explained in the window then.
static bool help(agar_core *c, int key, bool is_down) {
    agar_song *s = &c->song;
    if (is_down && (s->view != AV_KEYS || key / 16 > 5 || is_choice(s, key) || s->help)) agar_answer_touch(c, key);  // keys that play are white anyway
    if (key == AGAR_HELP_KEY) {
        c->dirty = true;
        if (is_down == !!atomic_load(&c->down[key])) return true;
        atomic_store(&c->down[key], is_down);
        if (is_down) {
            c->help_was = s->help;
            c->down_at[key] = c->now;
            s->help = true;
            memset(c->pending, 0, sizeof c->pending);
            s->help_key = -1;
            s->help_asked++;
            SAY(s, "Press any key: the window says what it does. Help again closes it", "Help");
        } else if (c->help_was || c->now - c->down_at[key] > HOLD_SECONDS) {
            s->help = false;
            say(s, "Help is closed", "The keys work again");
        }
        return true;
    }
    if (!s->help || !is_down || key == 112 + K_PLAY) return false;
    agar_cell cells[AGAR_KEYS];
    agar_help_item is;
    memset(cells, 0, sizeof cells);
    agar_view(c, s, cells);
    agar_help_key(s, cells, key, &is);
    s->help_key = key;
    s->help_asked++;
    SAY(s, "Help again closes this, and the keys work again", "%.47s", is.name);
    c->dirty = true;
    return true;  // it isn't down for anything else, so letting go of it does nothing either
}

void agar_pages_key(agar_core *c, int key, bool is_down) {
    agar_song *s = &c->song;
    if (help(c, key, is_down)) return;
    int r = key / 16, x = key % 16, view = s->view;
    c->dirty = true;
    if (!is_down && !atomic_load(&c->down[key])) return;
    atomic_store(&c->down[key], is_down);
    if (is_down) s->point = 0;
    if (is_down && agar_roll_other(c, key)) agar_remember(c);
    // Everything on one visit to the note menu is one Undo, unless something else came in between.
    bool menu = s->view == AV_NOTE && r < 7 && (r < 6 || x < 8), goes_on = menu && !c->knob_open && c->note.marked && c->note.mark == c->changes;
    uint32_t before = c->changes;
    if (goes_on) c->knob_open = true;
    if (!c->knob_open) agar_keep(c);
    if (is_down) {
        c->down_at[key] = c->now;
        c->used[key] = 0;
        for (int k = 112 + K_PATTERN; k <= 112 + K_CTRL; k++) if (k != key && atomic_load(&c->down[k])) c->used[k] = 1;
        if (r >= agar_view_rows(s) && r < 7)  // steps held down, then something else pressed: those steps are meant, no need to wait
            for (int k = 0; k < AGAR_STEPS; k++) {
                int par = r == 5 ? x : s->par;
                if (c->pending[k] && r < 6 && s->view == AV_STEPS && (several(c, k) || (PARS[par].first >= 0 && AGAR_PARAMS[PARS[par].first].lock >= 0))) hold(c, k);
                c->pending[k] = 0;
                if (r < 6 && atomic_load(&c->down[k])) c->used[k] = 1;
            }
        c->pending[key] = holdable(s, key);
        bool waits = c->pending[key] && r < 7 && (view == AV_TRACKS || r < 4);  // letting go decides between tap and hold
        if (view == AV_KEYS && r < agar_view_rows(s)) {
            int note = key_note(s, key);
            if (is_choice(s, key)) c->acted = key;
            if (agar_practice_key(c, key, note)) {}  // a choice from its list
            else if (note >= 0 && note < 128) { c->live = key + 1; c->live_new = note; if (s->learn.mode <= LEARN_PAGE) say_keys(c, note); }
        } else if (!waits) {
            tap(c, key);
            if (s->view != view) {
                bool mine = c->pending[key];
                memset(c->pending, 0, sizeof c->pending);
                c->pending[key] = mine;
            }
        }
    } else {
        bool waited = c->pending[key];
        c->pending[key] = 0;
        if (c->live_note[key] >= 0) c->live = -(key + 1);
        agar_roll_release(c, key);
        agar_note_let_go(c, key);
        if (waited && r < 7 && (view == AV_TRACKS || (view == AV_STEPS && r < 4))) tap(c, key);
        if (r < 4 && c->used[key]) { if (step_held(c, key)) drop_step(s, key); else drop_steps(s); }
        if (key == 112 + K_OURS && c->opened[key] && atomic_load(&c->fill) && c->now - c->down_at[key] > HOLD_SECONDS) switch_fill(c, false);
        if (r == 7 && c->opened[key] && c->used[key]) {  // held while something else was pressed: letting go ends it
            if (x == K_TEMP && s->temp) end_temp(c);
            if (x == K_PATTERN && s->view == AV_PATTERNS && c->back != AV_KEYS) s->view = c->back;
            if ((x == K_MUTE && s->latch == LATCH_MUTE) || (x == K_CLEAR && s->latch == LATCH_CLEAR) || (x == K_CTRL && s->latch == LATCH_CTRL)) end_latch(s);
            if ((x == K_CLEAR || x == K_CTRL) && s->latch == LATCH_COPY && s->copy) end_latch(s);
        }
    }
    if (goes_on) c->knob_open = false;
    else if (key != 112 + K_UNDO && !c->knob_open) agar_remember(c);
    if (s->view == AV_NOTE && r < 7 && (r < 6 || x < 8) && c->changes != before) { c->note.marked = true; c->note.mark = c->changes; }
    agar_note_tick(c);
}

static int pointed(const agar_song *s, bool root) {  // the key of the root, or of the note that is shown above it
    int first = mod(s->p.t[s->cur].v[AP_ROOT] - (30 + 5 * 3) - 2, 12) + 2, up = AGAR_FACTS[s->point - 1].up, rows = up < 3 ? 0 : up < 8 ? 1 : 2;
    return 4 * 16 + first + (root ? 0 : up - 21 * rows);  // a row up is a fourth, 5 half steps
}

static bool screen_only(agar_core *c, int command, int value) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    if (command == AGAR_DO_HIT) {
        if (value < 0 || value >= t->v[AP_STEPS]) return true;
        ctx x = context(c, s, value % 16, true);
        if (!c->knob_open) agar_keep(c);
        flip(&x, value);
        if (!c->knob_open) agar_remember(c);
        return true;
    }
    if (command == AGAR_DO_NOTE) {
        if (s->view != AV_STEPS) return true;
        if (!c->knob_open) agar_keep(c);
        hold_step(c, value, -1);
        if (!c->knob_open) agar_remember(c);
        return true;
    }
    if (command == AGAR_DO_LET_GO) { agar_note_let_go(c, -1); return true; }
    if (command == AGAR_DO_VIEW) {
        s->point = 0;
        if (s->view == value && !(value == AV_KEYS && s->learn.mode)) return true;
        if (s->view == AV_KEYS || value == AV_KEYS) agar_practice_loaded(c);
        s->latch = LATCH_NONE;
        if (value == AV_PATTERNS) { open_patterns(c); return true; }
        s->view = value == AV_TRACKS || value == AV_KEYS || value == AV_ROLL ? value : AV_STEPS;
        if (s->view != AV_STEPS) go_to(s, s->cur);
        if (s->view == AV_ROLL) agar_roll_open(c);
        else if (s->view == AV_TRACKS) say_tracks(s);
        else if (s->view == AV_STEPS) home(s);
        else { agar_teach(s, &c->lesson); say_layout(s, &c->lesson); }
        return true;
    }
    if (command == AGAR_DO_ROUND) { pick_round(s, value); return true; }
    if (command == AGAR_DO_SOUND || command == AGAR_DO_SHAPE) {
        bool shape = command == AGAR_DO_SHAPE, goes_on = shape && c->slid == value >> 7 && c->slid_at == c->changes;
        int i = value >> (shape ? 10 : 8), v = value & (shape ? 127 : 255);
        if (i < 0 || i >= AGAR_TRACKS || (!shape && !agar_sound_here(s->plays, v))) return true;
        if (!c->knob_open && !goes_on) agar_keep(c);
        if (shape) agar_set(&s->p.t[i], AP_HARMONICS + (value >> 7 & 7), -1, v); else agar_set_sound(&s->p.t[i], v);
        s->answer.param = (int8_t)(shape ? AP_HARMONICS + (value >> 7 & 7) : AP_SOUND);
        s->answer.track = (int8_t)i;
        of_track(s, i);
        SAY(s, shape ? agar_sound_name(s->plays, s->p.t[i].v[AP_SOUND]) : AGAR_SOUND[v].about, "Track %d: %s", i + 1, agar_sound_name(s->plays, s->p.t[i].v[AP_SOUND]));
        if (!c->knob_open && !goes_on) agar_remember(c);
        c->slid = shape ? value >> 7 : -1;
        c->slid_at = c->changes;
        return true;
    }
    if (command != AGAR_DO_POINT) return false;
    if (value < 0 || value >= AGAR_INTERVALS) return true;
    agar_practice_loaded(c);
    s->latch = LATCH_NONE;
    s->view = AV_KEYS;
    s->point = value + 1;
    agar_teach(s, &c->lesson);
    char root[8], top[8];
    agar_spell_fact(&c->lesson, 0, root);
    agar_spell_fact(&c->lesson, value, top);
    SAY(s, "", "%s to %s: %s", root, top, AGAR_FACTS[value].name);
    DETAIL(s, "%s. The next key shows the scale again", AGAR_FACTS[value].shape);
    if (!atomic_load(&c->running)) {
        c->preview[0] = key_note(s, pointed(s, true));
        c->preview[1] = key_note(s, pointed(s, false));
        c->preview_count = c->preview[0] >= 0 && c->preview[1] < 128 ? value ? 2 : 1 : 0;
    }
    return true;
}

void agar_pages_do(agar_core *c, int command, int value) {  // buttons on the screen
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    c->dirty = true;
    if (screen_only(c, command, value)) return;
    if (agar_practice_do(c, command, value)) return;
    if (command == AGAR_DO_RECORD) { agar_rec_switch(c); return; }
    if (command == AGAR_DO_MPE) {
        if (!c->knob_open) agar_keep(c);
        t->mpe = !t->mpe;
        say_mpe(s, !t->mpe, t->mpe);
        if (!c->knob_open) agar_remember(c);
        return;
    }
    if (command == AGAR_DO_LIGHTS) s->lights = clamp(value, 0, LIGHTS_COUNT - 1);
    if (command == AGAR_DO_MOVE) s->place = (s->place + 1) % 1000;
    if (s->latch == LATCH_CTRL && s->view == AV_KEYS) s->latch = LATCH_NONE;
    if (command == AGAR_DO_ROOT || command == AGAR_DO_SCALE) {
        if (!c->knob_open) agar_keep(c);
        put(s, command == AGAR_DO_ROOT ? AP_ROOT : AP_SCALE, value, 0);
        if (!c->knob_open) agar_remember(c);
    }
    agar_teach(s, &c->lesson);
    say_layout(s, &c->lesson);
    if (command == AGAR_DO_ROOT || command == AGAR_DO_SCALE) {
        SAY(s, c->lesson.about, "%s", c->lesson.title);
        s->answer.param = command == AGAR_DO_ROOT ? AP_ROOT : AP_SCALE;
        who(s);
    }
}

void agar_pages_tick(agar_core *c) {
    for (int k = 0; k < AGAR_KEYS; k++) {
        if (!c->pending[k] || c->now - c->down_at[k] < HOLD_SECONDS) continue;
        int view = c->song.view;
        c->pending[k] = 0;
        c->dirty = true;
        if (!c->in_run) agar_answer_before(c, ANSWER_WHOLE);
        if (!c->knob_open) agar_keep(c);
        c->acted = k;
        hold(c, k);
        if (!c->knob_open) agar_remember(c);
        if (!c->in_run) agar_answer_after(c, ANSWER_WHOLE);
        if (c->song.view != view) memset(c->pending, 0, sizeof c->pending);  // the other keys mean something else now
    }
    agar_practice_tick(c);
    agar_roll_tick(c);
    agar_note_tick(c);
}

void agar_pages_loaded(agar_core *c) {
    memset(c->pending, 0, sizeof c->pending);
    memset(c->opened, 0, sizeof c->opened);
    memset(&c->roll, 0, sizeof c->roll);
    c->history_at = 0;
    c->knob_open = false;
    c->edits++;
    c->lost_sheet = -1;
    c->sheet_asked = c->count_asked = c->counting = false;
    atomic_store(&c->curve_state, 0);
    agar_practice_loaded(c);
    agar_answer_forget(c);
    c->dirty = true;
}

// ---------------------------------------------------------------- for answer.c

static const int ALSO[][2] = {{AP_DRIFT, P_RANDOM}, {AP_RANDOM_SUSTAIN, P_RANDOM}, {AP_TIMING_SPREAD, P_TIMING}, {AP_PHRASE_LENGTH, P_RANGE}, {AP_TIE, P_SUSTAIN}, {AP_ORDER, P_VOICING}, {AP_TAIL, P_REPEATS}};
int agar_param_key(int param) {
    for (int i = 0; i < 16; i++) if (PARS[i].first == param || PARS[i].second == param) return 80 + i;
    for (size_t i = 0; i < sizeof ALSO / sizeof *ALSO; i++) if (ALSO[i][0] == param) return 80 + ALSO[i][1];
    return param == AP_LENGTH ? 119 : agar_is_sound(param) ? 103 : -1;
}
const char *agar_page_label_of(int par) { return PARS[par].label; }

uint16_t agar_keys_of(const agar_track *a, const agar_track *b) {
    uint16_t out = 0;
    for (int p = 0; p < AP_COUNT; p++) {
        int lock = AGAR_PARAMS[p].lock, key = agar_param_key(p);
        bool other = a->v[p] != b->v[p];
        for (int j = 0; lock >= 0 && lock < AL_VALUES && j < AGAR_STEPS && !other; j++) other = (a->locked[j] ^ b->locked[j]) >> lock & 1 || (b->locked[j] >> lock & 1 && a->lock[j][lock] != b->lock[j][lock]);
        if (other && key >= 80 && key < 96) out |= (uint16_t)(1u << (key - 80));
    }
    if (memcmp(a->hand, b->hand, sizeof a->hand)) out |= 1u << P_PULSES;
    if (a->user_scale != b->user_scale) out |= 1u << P_SCALE;
    if (a->more_channels != b->more_channels || a->input != b->input || a->mpe != b->mpe) out |= 1u << P_CHANNEL;
    if (a->seed != b->seed) out |= 1u << P_RANDOM;
    if (memcmp(a->cycle_has, b->cycle_has, sizeof a->cycle_has)) out |= 1u << P_CYCLES;
    if (out >> P_SCALE & 1) out &= (uint16_t)~(1u << P_PITCH);  // the notes went along
    else if (memcmp(a->notes, b->notes, sizeof a->notes) || a->note_count != b->note_count) out |= 1u << P_PITCH;
    return out;
}

void agar_calm(agar_core *c) {  // what is open, for the title
    agar_song *s = &c->song;
    char what[48];
    if (s->help) { SAY(s, "Press any key: the window says what it does. Help again closes it", "Help"); return; }
    if (s->latch == LATCH_COPY || s->latch == LATCH_CLEAR || s->latch == LATCH_MUTE || (s->latch == LATCH_CTRL && s->view != AV_KEYS)) {
        static const int KEYS[5] = {0, K_MUTE, K_CLEAR, K_CTRL, K_CLEAR};
        say_latch(s, KEYS[s->latch], s->latch == LATCH_COPY);
        return;
    }
    switch (s->view) {
        case AV_KEYS: if (s->learn.mode) agar_practice_say(c); else { agar_teach(s, &c->lesson); say_layout(s, &c->lesson); } break;
        case AV_ROLL: SAY(s, "Tap to draw a note or take it away. Hold a note to change it", "%s, track %d", s->recording ? "Recording in Biblion" : "Biblion", s->cur + 1); break;
        case AV_PAGE: say_page(s); break;
        case AV_MIX: say_mix(s); break;
        case AV_TRACKS: say_tracks(s); break;
        case AV_LENGTH: SAY(s, "When the track starts over. Tap Length again to go back", "Length, track %d", s->cur + 1); break;
        case AV_PATTERNS: SAY(s, "Tap one to change to it. What you do in a pattern stays in it", "Pattern %d, bank %d", s->sheet % 16 + 1, s->sheet / 16 + 1); break;
        case AV_TEMPO: say_tempo(c); break;
        case AV_SOUND: say_sound(s); break;
        case AV_NOTE: SAY(s, "Pick what to change, then a value. Row 7 says how far it goes", "Step %d", s->note.step + 1); break;
        default:
            whom(s, false, what, sizeof what);
            if (s->step >= 0) say_steps(s);
            else SAY(s, "Tap to add or remove a hit, hold a step to change it alone", "Steps, %c%s", 't', what + 1);
    }
    if (s->temp) DETAIL(s, "Temp is on: tap it again and all of this goes back");
}

// ---------------------------------------------------------------- the two knobs on the screen

int agar_knob_param(const agar_song *s, int which) { return which ? PARS[s->par].second : PARS[s->par].first; }

void agar_knob_range(const agar_song *s, int which, int *lo, int *hi, int *value) {
    int k = agar_knob_param(s, which);
    const agar_track *t = &s->p.t[s->cur];
    *lo = AGAR_PARAMS[k].lo;
    *hi = k == AP_PULSES ? t->v[AP_STEPS] : k == AP_ROTATE ? t->v[AP_STEPS] - 1 : AGAR_PARAMS[k].hi;
    *value = clamp(agar_get(t, k, s->step), *lo, *hi);
}

void agar_pages_knob(agar_core *c, int which, int phase, int value) {
    agar_song *s = &c->song;
    int k = agar_knob_param(s, which);
    c->dirty = true;
    if (phase == AGAR_KNOB_START) {
        if (!c->knob_open) agar_keep(c);
        c->knob_open = true;
    } else if (phase == AGAR_KNOB_END) {
        if (c->knob_open) { c->knob_open = false; agar_remember(c); }
    } else if (k >= 0) {
        bool alone = !c->knob_open;
        if (alone) agar_keep(c);
        // It moves everything chosen by the same amount. The Values row makes them all equal.
        int by = value - agar_get(&s->p.t[s->cur], k, s->step);
        if (by) put(s, k, 0, by);
        say_value(s, k);
        if (alone) agar_remember(c);
    }
}

void agar_pages_turn(agar_core *c, int param, int phase, int value) {  // a knob of any parameter
    agar_song *s = &c->song;
    if (param >= AP_COUNT || (phase == AGAR_KNOB_END) > c->knob_open) return;
    if (phase == AGAR_KNOB_TURN) {
        bool alone = !c->knob_open;
        if (alone) agar_keep(c);
        int by = value - agar_get(&s->p.t[s->cur], param, s->step);
        if (by) put(s, param, 0, by);
        say_value(s, param);
        c->dirty = true;
        if (alone) agar_remember(c);
        return;
    }
    if (phase == AGAR_KNOB_START && param >= AP_HARMONICS && param <= AP_LEVEL) s->shape = param - AP_HARMONICS;
    for (int i = 0; i < 16 && phase == AGAR_KNOB_START && (s->view == AV_STEPS || s->view == AV_MIX); i++)
        if (PARS[i].first == param || PARS[i].second == param) s->par = i;
    agar_pages_knob(c, 0, phase, value);
}

// ---------------------------------------------------------------- the picture

void agar_view(agar_core *c, const agar_song *song, agar_cell out[AGAR_KEYS]) {
    agar_song *s = (agar_song *)(uintptr_t)song;  // drawing changes nothing
    uint32_t now = atomic_load(&c->now_ms);
    bool on_off = blink(c), running = atomic_load(&c->running);
    agar_lesson lesson;
    if (s->view == AV_KEYS || (s->view == AV_PAGE && s->par == P_SCALE)) agar_teach(s, &lesson);
    for (int key = 0; key < AGAR_KEYS; key++) {
        ctx x = context(c, s, key, false);
        x.l = &lesson;
        const par_info *p = &PARS[s->par];
        cell k = dark();
        char under_[5];
        if (x.r < agar_view_rows(s)) {
            k = top(&x);
        } else if (x.r == 4) {
            if (s->latch == LATCH_CTRL && s->par == P_PITCH) k = x.x % 15 ? dark() : lit(x.x ? "Harm +" : "Harm -", .45, HUE_NOTES_2);
            else k = bar(&x, s->latch == LATCH_CTRL && p->second >= 0 ? p->second : p->first, s->latch == LATCH_CTRL && p->second >= 0 ? second_hue(p->hue) : p->hue);
            if (k.on > .9) k.on = .85;
            if (not_for_steps(s, s->par) || agar_values_above(s)) k = dark();
        } else if (x.r == 5) {
            k = lit(PARS[x.x].label, PARS[x.x].first < 0 || not_for_steps(s, x.x) ? 0 : x.x == s->par && s->view != AV_SOUND && !(s->step >= 0 && on_off) ? 1 : .4, PARS[x.x].hue);
            if (x.x == P_CYCLES && s->cycle >= 0) { k = lit(NULL, on_off ? 1 : .27, 14); snprintf(k.own, sizeof k.own, "Round %d", s->cycle + 1); }
        } else if (x.r == 6) {
            int i = x.x % 8;
            if (i < AGAR_TRACKS) {
                const agar_track *t = &s->p.t[i];
                if (x.x < 8) {
                    uint32_t hit = atomic_load(&c->hit_ms[i]);
                    bool flash = running && hit && now - hit < 90, empty = !t->v[AP_PULSES];
                    for (int j = 0; empty && j < AGAR_STEPS; j++) empty = t->hand[j] <= 0;
                    bool also = chosen(s, i) && i != s->cur;
                    k = num(i + 1, i == s->cur ? 1 : also ? .6 : empty ? .13 : flash ? .9 : .42, i == s->cur || also ? 2 : 9);
                    if (t->mute) { k.hue = 0; k.on = chosen(s, i) ? .6 : .3; }
                } else {
                    k = lit(NULL, t->mute ? 1 : .13, 1);
                    snprintf(k.own, sizeof k.own, "Mute %d", i + 1);
                }
                if (s->staged >> i & 1 && on_off) { k.hue = t->mute ? 6 : 1; k.on = t->mute ? 1 : .7; }
            }
            if (x.x == 7) k = lit("Sound", s->view == AV_SOUND ? 1 : .42, 11);
            if (s->view == AV_KEYS && x.x == 15) k = lit("Move", s->lights > LIGHTS_POSITION ? 0 : .42, 13);
        } else {
            static const int HUES[16] = {6, 3, 15, 14, 1, 2, 4, 3, 7, 10, 8, 13, 11, 5, 5, 13};
            const char *name = CONTROLS[x.x];
            bool on = false, white = false;
            double rest = .27;
            char where[5] = "";
            switch (x.x) {
                case K_PLAY: on = running; break;
                case K_TEMP: on = s->temp; break;
                case K_MUTE: on = s->latch == LATCH_MUTE || (s->staged && on_off); break;
                case K_CLEAR: on = s->latch == LATCH_CLEAR || s->latch == LATCH_COPY; if (s->latch == LATCH_COPY) name = "Copy"; break;
                case K_CTRL: on = s->latch == LATCH_CTRL || s->latch == LATCH_COPY; if (s->latch == LATCH_COPY) name = "Copy"; break;
                case K_LENGTH: on = s->view == AV_LENGTH; break;
                case K_UNDO: rest = s->undos || agar_sheet_undoes(c) ? .6 : 0; break;
                case K_HELP: on = true; white = s->help && on_off; break;
                case K_PATTERN: on = s->view == AV_PATTERNS; rest = s->next_sheet >= 0 && on_off ? .8 : .42; break;
                case K_TEMPO: on = s->view == AV_TEMPO; rest = .42; break;
                case K_EUCLID: on = !(s->view == AV_SOUND && s->sound_from == AV_KEYS) && s->view != AV_KEYS && s->view != AV_ROLL && s->view != AV_PATTERNS && s->view != AV_TEMPO && !(s->view == AV_NOTE && s->note.from == AV_ROLL); rest = .42; break;
                case K_PETRI: on = s->view == AV_KEYS || (s->view == AV_SOUND && s->sound_from == AV_KEYS); rest = .42; break;
                case K_BIBLION: on = s->view == AV_ROLL || (s->view == AV_NOTE && s->note.from == AV_ROLL); rest = .42; if (s->recording) { name = "Rec"; on = on_off; if (s->count) { static const char *const LEFT[17] = {"", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"}; name = LEFT[clamp(s->count, 0, 16)]; on = true; } } break;
                case K_OURS:
                    rest = .42;
                    name = s->view == AV_KEYS ? "Layout" : "Fill";
                    on = s->view != AV_KEYS && s->view != AV_ROLL && atomic_load(&c->fill);
                    break;
                case K_PREV: case K_NEXT: {
                    bool keys = s->view == AV_KEYS, up = x.x == K_NEXT;
                    if (s->view == AV_PATTERNS || s->view == AV_SOUND) { rest = .42; break; }
                    int last = 0;
                    for (int i = 0; i < AGAR_TRACKS; i++) if (i == s->cur || s->view == AV_TRACKS) last = clamp((s->p.t[i].v[AP_STEPS] - 1) / 16, last, 3);
                    int at = keys ? s->keys_octave : clamp(s->window, 0, last);
                    rest = (up ? at < (keys ? 3 : last) : at > (keys ? -2 : 0)) ? .42 : 0;
                    if (keys) { name = up ? "Oct +" : "Oct -"; break; }
                    int plays = atomic_load(&c->at_step[s->cur]) / 16;
                    white = running && (up ? plays > at : plays < at);  // the music is on a page that way
                    if (last) snprintf(where, sizeof where, "%d/%d", at + 1, last + 1);
                    break;
                }
                default: rest = 0; break;
            }
            if (s->view == AV_NOTE && (x.x == K_PATTERN || x.x == K_MUTE || x.x == K_LENGTH || x.x == K_TEMPO || x.x == K_PREV || x.x == K_NEXT)) { name = ""; on = white = false; rest = 0; where[0] = 0; }
            k = lit(name, on ? 1 : rest, x.x == K_BIBLION && s->recording ? 1 : x.x == K_OURS && s->view != AV_KEYS ? 2 : HUES[x.x]);
            if (white) { k.hue = 0; k.on = x.x == K_HELP ? 1 : .85; }
            if (where[0]) { snprintf(under_, sizeof under_, "%s", where); k.under = under_; }
        }
        int level = (int)lround(k.on * 7);
        out[key].color = k.on <= 0 ? 0 : AGAR_COLOR(k.hue, clamp(k.hue ? level : level < 1 ? 1 : level, 0, 7));
        snprintf(out[key].label, sizeof out[key].label, "%s", k.text ? k.text : k.own);
        snprintf(out[key].under, sizeof out[key].under, "%s", k.under ? k.under : "");
    }
    if (s->view == AV_KEYS) agar_practice_view(c, s, &lesson, out);
    if (s->view == AV_ROLL) agar_roll_view(c, s, out);
    if (s->view == AV_NOTE) agar_note_view(c, s, out);
}
