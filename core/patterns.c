// Patterns, the rounds of a track, and what Random does.
//
// Patterns: 16 banks of 16. The one that plays is song.p, the others are in the library, by number (a "sheet"). Nothing has
// to be saved by hand: when another one is chosen, the old one goes back to its place as it is.
//
// Cycles: a track's rounds can have settings of their own. Round 2 of 4 may play fewer pulses, say. They are kept next to
// the track's own values. While one round is chosen, its values are put into the track before a key or knob does anything
// (agar_cycle_in) and taken out again afterwards (agar_cycle_out). So nothing else has to know about it.
#include "agar.h"
#include "say.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// ---------------------------------------------------------------- rounds

// What makes up the grid of time belongs to the whole track, and so does its synth.
bool agar_cycled(int param) {
    return param != AP_STEPS && param != AP_DIVISION && param != AP_LENGTH && param != AP_CYCLES && param != AP_CHANNEL && param != AP_DRIFT && param != AP_ROUNDS && param != AP_TIE && !agar_is_sound(param);
}

void agar_as_round(agar_track *t, int round) {
    if (round < 0 || round >= t->v[AP_CYCLES]) return;
    for (int p = 0; p < AP_COUNT; p++) if (p != AP_ROOT && t->cycle_has[round] >> p & 1) t->v[p] = t->cycle[round][p];
    if (t->cycle_has[round] >> AP_ROOT & 1) agar_set(t, AP_ROOT, -1, t->cycle[round][AP_ROOT]);  // all its notes, in the key of the round
}

void agar_cycle_in(agar_song *s, int round) {
    if (s->in || round < 0) return;
    s->in = round + 1;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        memcpy(s->base[i], s->p.t[i].v, sizeof s->base[i]);
        s->p.t[i].turned = true;
        s->p.t[i].moved = 0;
        agar_as_round(&s->p.t[i], round);
        memcpy(s->came[i], s->p.t[i].v, sizeof s->came[i]);
    }
}

// The notes as they are in the other rounds. Those that were there before fit for certain, one that was added may not.
static uint8_t in_midi(int pitch) { return (uint8_t)(pitch < 0 ? pitch + 12 : pitch > 127 ? pitch - 12 : pitch); }
static void back(agar_track *t, int by) {
    for (int i = 0; i < t->note_count; i++) t->notes[i] = in_midi(t->notes[i] - by);
    for (int j = 0; j < AGAR_STEPS; j++)
        for (int i = 0; t->locked[j] >> AL_NOTES & 1 && i < t->lock_note_count[j]; i++) t->lock_notes[j][i].pitch = in_midi(t->lock_notes[j][i].pitch - by);
}

void agar_cycle_out(agar_song *s) {
    int round = s->in - 1;
    if (round < 0) return;
    s->in = 0;
    for (int i = 0; i < AGAR_TRACKS; i++) {
        agar_track *t = &s->p.t[i];
        bool there = round < s->base[i][AP_CYCLES];
        if (there && t->moved) back(t, t->moved);
        t->moved = 0;
        t->turned = false;
        for (int p = 0; p < AP_COUNT && there; p++) {
            if (!agar_cycled(p)) continue;
            if (t->v[p] != s->came[i][p]) { t->cycle_has[round] |= 1ull << p; t->cycle[round][p] = t->v[p]; }
            t->v[p] = s->base[i][p];
        }
    }
}

// ---------------------------------------------------------------- Random
// Every step has its own amount, the same in every round. With Drift, a step gets a new one every few rounds, and not all
// of them at once. It is worked out from the track's seed, so starting in the middle of a song sounds the same.

static uint32_t mix(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; return x ^ x >> 16; }

double agar_wild(const agar_track *t, int kind, int step, int64_t round) {  // -1 to 1
    static const int EVERY[9] = {0, 16, 12, 8, 6, 4, 3, 2, 1};
    int every = EVERY[t->v[AP_DRIFT]];
    uint32_t mine = mix(t->seed * 2654435761u + (uint32_t)(kind * 64 + step) * 40503u + 1);
    int64_t turn = every ? (int64_t)floor((double)(round + mine % (uint32_t)every) / every) : 0;
    return mix(mine + (uint32_t)turn * 0x9E3779B9u) / 2147483647.5 - 1;
}

int64_t agar_round(const agar_track *t, double start) {  // which round of the track this place in the song is in
    double loop = AGAR_LENGTHS[t->v[AP_LENGTH]];
    if (isinf(loop)) loop = t->v[AP_STEPS] * AGAR_DIVISIONS[t->v[AP_DIVISION]];
    return (int64_t)floor(start / loop + 1e-6);
}

// ---------------------------------------------------------------- patterns

static void fresh(agar_pattern *p) {  // empty, but on the same synths and in the same key
    for (int i = 0; i < AGAR_TRACKS; i++) {
        agar_track *t = &p->t[i], was = *t;
        agar_track_reset(t, i);
        t->v[AP_CHANNEL] = was.v[AP_CHANNEL];
        t->v[AP_SCALE] = was.v[AP_SCALE];
        t->v[AP_ROOT] = was.v[AP_ROOT];
        t->user_scale = was.user_scale;
        t->more_channels = was.more_channels;
        t->input = was.input;
        t->mpe = was.mpe;
        agar_keep_sound(t, &was);
        t->notes[0] = (uint8_t)agar_home(t);
    }
}

bool agar_nothing(const agar_pattern *p) {  // nothing in it that would be missed
    for (int i = 0; i < AGAR_TRACKS; i++) {
        const agar_track *t = &p->t[i];
        if (t->v[AP_PULSES] || t->note_count > 1) return false;
        for (int j = 0; j < AGAR_STEPS; j++) if (t->hand[j] > 0 || t->locked[j]) return false;
        for (int k = 0; k < 16; k++) if (t->cycle_has[k]) return false;
        for (int k = 0; k < AP_COUNT; k++) if (k != AP_CHANNEL && k != AP_SCALE && k != AP_ROOT && !agar_is_sound(k) && t->v[k] != AGAR_PARAMS[k].normal) return false;
    }
    return true;
}

static bool full(const agar_song *s, int sheet) { return s->full[sheet / 16] >> sheet % 16 & 1; }
bool agar_sheet_full(const agar_song *s, int sheet) { return sheet == s->sheet ? !agar_nothing(&s->p) : full(s, sheet); }

static void keep(agar_core *c, int sheet, const agar_pattern *p) {  // NULL: nothing
    agar_song *s = &c->song;
    if (p && !agar_nothing(p)) {
        atomic_fetch_add(&c->curves_freed, 1);  // someone may be saving the song right now
        memcpy(&atomic_load(&c->library)->p[sheet], p, sizeof *p);
        atomic_fetch_add(&c->curves_freed, 1);
        s->full[sheet / 16] |= (uint16_t)(1u << sheet % 16);
    } else {
        s->full[sheet / 16] &= (uint16_t)~(1u << sheet % 16);
    }
}

static void name(int sheet, char out[24]) {
    if (sheet / 16) snprintf(out, 24, "pattern %d, bank %d", sheet % 16 + 1, sheet / 16 + 1);
    else snprintf(out, 24, "pattern %d", sheet + 1);
}

static void arrive(agar_core *c, int sheet) {  // the song is this pattern now: what belonged to the old one is over
    agar_song *s = &c->song;
    s->sheet = sheet;
    s->next_sheet = -1;
    s->bank = sheet / 16;
    s->undos = 0;
    s->temp = false;
    s->staged = 0;
    s->step = s->cycle = -1;
    s->more_steps = 0;
    s->more_tracks = 0;
    if (s->copy != COPY_SHEET) s->copy = COPY_NOTHING;
    c->history_at = 0;
    c->changes++;
    c->edits++;
    c->knob_open = false;
    memset(&c->roll, 0, sizeof c->roll);
    memcpy(&c->before, &s->p, sizeof s->p);
    c->dirty = true;
}

void agar_sheet_go(agar_core *c) {  // the engine calls it when the time has come
    agar_song *s = &c->song;
    int to = s->next_sheet;
    char what[24], from[24];
    if (to < 0) return;
    name(s->sheet, from);
    agar_cycle_out(s);
    agar_rec_flush(c);
    keep(c, s->sheet, s->temp ? &c->original : &s->p);
    if (full(s, to)) memcpy(&s->p, &atomic_load(&c->library)->p[to], sizeof s->p);
    else fresh(&s->p);
    arrive(c, to);
    name(to, what);
    SAY(s, full(s, to) ? "" : "It is empty, with the same channels, sounds and scale", "Playing %s", what);
    from[0] = 'P';
    agar_tell(s, "", from, what);
}

static void set_aside(agar_core *c, int sheet) {  // one Undo brings back a pattern that isn't playing
    c->lost_sheet = sheet;
    c->lost_full = full(&c->song, sheet);
    c->lost_at = c->changes;
    if (c->lost_full) memcpy(&c->lost, &atomic_load(&c->library)->p[sheet], sizeof c->lost);
}

bool agar_sheet_undo(agar_core *c) {
    char what[24];
    if (!agar_sheet_undoes(c)) return false;
    keep(c, c->lost_sheet, c->lost_full ? &c->lost : NULL);
    name(c->lost_sheet, what);
    DONE(&c->song, "", "Undone, %s", what);
    c->lost_sheet = -1;
    c->dirty = true;
    return true;
}
bool agar_sheet_undoes(const agar_core *c) { return c->lost_sheet >= 0 && c->lost_at == c->changes; }

static const char *const WAITS[AGAR_WAIT_COUNT] = {"at once", "on the next beat", "on the next bar", "in 2 bars at most", "in 4 bars at most", "in 8 bars at most"};
const double AGAR_WAIT[AGAR_WAIT_COUNT] = {0, 4, 16, 32, 64, 128};

void agar_sheet_press(agar_core *c, int sheet) {  // a pattern's key: go there, or Clear or Copy it
    agar_song *s = &c->song;
    char what[24], from[24];
    name(sheet, what);
    agar_cycle_out(s);
    if (s->latch == LATCH_CLEAR) {
        if (!agar_sheet_full(s, sheet)) { NO(s, "Only a pattern that holds something can be cleared or copied", "Nothing in %s", what); return; }
        if (sheet == s->sheet) { fresh(&s->p); s->step = s->cycle = -1; s->more_steps = 0; }
        else { set_aside(c, sheet); keep(c, sheet, NULL); }
        DONE(s, "Undo brings it back", "Cleared %s", what);
        return;
    }
    if (s->latch == LATCH_COPY) {
        if (s->copy != COPY_SHEET) {
            if (!agar_sheet_full(s, sheet)) { NO(s, "Only a pattern that holds something can be cleared or copied", "Nothing in %s", what); return; }
            s->copy = COPY_SHEET;
            s->copy_what = sheet;
            WAITS(s, UNTIL_COPIED, "Now tap the patterns it goes to", "Copied %s", what);
            return;
        }
        if (sheet == s->copy_what || !agar_sheet_full(s, s->copy_what)) return;
        const agar_pattern *p = s->copy_what == s->sheet ? &s->p : &atomic_load(&c->library)->p[s->copy_what];
        if (sheet == s->sheet) { memcpy(&s->p, p, sizeof s->p); s->step = s->cycle = -1; s->more_steps = 0; }
        else { set_aside(c, sheet); keep(c, sheet, p); }
        name(s->copy_what, from);
        DONE(s, "Undo takes it back", "Copied %s to %s", from, what);
        return;
    }
    if (sheet == s->sheet) {
        bool waited = s->next_sheet >= 0;
        s->next_sheet = -1;
        SAY(s, waited ? "The change is called off" : "Changes stay in it by themselves", "Playing %s", what);
        return;
    }
    if (s->temp && !full(s, sheet)) {  // what was tried out becomes a pattern of its own, without a gap
        int was = s->sheet;
        keep(c, was, &c->original);
        arrive(c, sheet);
        name(was, from);
        DONE(s, "", "Your changes are %s now", what);
        DETAIL(s, "%s is as it was before Temp", from);
        s->detail[0] = (char)(s->detail[0] & ~0x20);
        return;
    }
    s->next_sheet = sheet;
    c->sheet_asked = true;
    WAITS(s, UNTIL_SHEET, "Tap the pattern that plays now to stay", "Next: %s", what);
    if (atomic_load(&c->running)) DETAIL(s, "It comes %s", WAITS[s->wait]);
}
