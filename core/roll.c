// Biblion, the piano roll: notes drawn on a track.
//
// A drawn note is a hit placed by hand plus one of that step's own notes, so everything else a track can do works on it.
// Notes that Pulses makes are shown too. Changing one of them makes its step a drawn one, with all it plays.
//
//   rows 1-6  a column per step, a row per note of the scale. Tap: draw, take away, or make a note
//             from Pulses yours. Hold a note and tap in its row:
//             it ends there. Keep holding: the note menu opens, see note.c
//   row 7     key 8 freezes, key 16 goes up    (free on the other pages)
//   row 8     key 12 opens and closes, key 16 goes down, right under Up
//
// The screen's big roll (biblion.c) changes the same notes with messages of its own, see agar_roll_do.
#include "agar.h"
#include "say.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HOLD .34    // seconds, as on the other pages
#define REPEAT .11  // a held Up or Down key goes on this fast
#define ROWS 6
enum { KEY_FREEZE = 96 + 7, KEY_UP = 96 + 15, KEY_DOWN = 112 + 15, KEY_PREV = 112 + 13, KEY_NEXT = 112 + 14 };
enum { FREE, DRAWN_NOW, WAS_THERE, TURNED };  // what a key holds. TURNED: it did more than a tap

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }
static int in_midi(int pitch) {
    while (pitch > 127) pitch -= 12;
    while (pitch < 0) pitch += 12;
    return pitch;
}


static void spell(agar_core *c, int pitch, char out[8]) {
    agar_teach(&c->song, &c->lesson);
    agar_spelled(&c->lesson, pitch, out);
}

static void hear(agar_core *c, int pitch) {
    if (atomic_load(&c->running)) return;
    c->preview[0] = pitch;
    c->preview_count = 1;
}

// ---------------------------------------------------------------- what a track plays, as the roll shows it

static bool filling(const agar_core *c) { return c && atomic_load(&c->fill); }

static void this_pass(const agar_core *c, int track, double *start, int *walk) {  // stopped: the first one
    bool running = c && atomic_load(&c->running);
    *start = running ? atomic_load(&c->pass_start[track]) : 0;
    *walk = running ? atomic_load(&c->pass_walk[track]) : 0;
}

bool agar_resting(const agar_core *c, const agar_track *t, int step) {
    return atomic_load(&c->running) && !agar_due(t, step, agar_round(t, atomic_load(&c->place)), atomic_load(&c->fill));
}

int agar_roll_notes(const agar_core *c, const agar_track *t, int track, agar_rolled out[AGAR_ROLLED]) {
    agar_heard now[AGAR_ROLLED];
    int first[AGAR_STEPS + 1], walk, n = t->v[AP_STEPS], count = 0;
    double start;
    this_pass(c, track, &start, &walk);
    int heard = agar_pass(t, start, walk, filling(c), false, now, AGAR_ROLLED);
    for (int step = 0; step < n; step++) {
        int pitch[AGAR_POOL], m = 0;
        first[step] = count;
        if (!agar_hit(t, step)) continue;
        const agar_note *own = agar_own(t, step) ? t->lock_notes[agar_slot(t, step)] : NULL;
        if (own) m = agar_pool(t, step, pitch);
        bool rests = false;
        int place = step;
        for (int h = 0; h < heard; h++) {
            if (now[h].step != step) continue;
            place = now[h].place;
            rests = now[h].rests && c && atomic_load(&c->running);
            if (!own && m < AGAR_POOL) pitch[m++] = now[h].pitch;
        }
        double len = AGAR_DIVISIONS[t->v[AP_DIVISION]], tied = agar_held(t, start + place * len, filling(c)) / len;
        for (int i = 0; i < m; i++) {
            int at = first[step], drawn_ = own ? own[i].steps : 1, steps = tied > 0 && drawn_ < 1 + tied ? (int)ceil(1 + tied - 1e-6) : drawn_, p = in_midi(pitch[i]);
            while (at < count && out[at].pitch != p) at++;
            if (at < count && out[at].steps >= steps) continue;  // two notes the scale bent into one
            if (at == count) count++;
            int velocity = clamp(agar_get(t, AP_VELOCITY, step) + (own ? own[i].louder : 0), 1, 127);
            out[at] = (agar_rolled){(uint8_t)step, (uint8_t)p, (uint8_t)clamp(steps, 1, n), (uint8_t)velocity, !own, rests, own && t->mpe ? own[i].curve : 0, (float)fmax(drawn_ * agar_get(t, AP_SUSTAIN, step) / 100., tied > 0 ? tied + fmin(drawn_ * agar_get(t, AP_SUSTAIN, step) / 100., 1) : 0), agar_changed(t, step)};
        }
    }
    first[n] = count;
    // The same note again cuts off the one before it.
    for (int i = 0; i < count; i++)
        for (int far = 1; far < out[i].steps; far++) {
            int step = (out[i].step + far) % n;
            for (int k = first[step]; k < first[step + 1]; k++)
                if (out[k].pitch == out[i].pitch) { out[i].steps = (uint8_t)far; out[i].length = fminf(out[i].length, (float)far); }
        }
    return count;
}

// The note that is seen here. Its start wins over the end of another.
static bool look(const agar_core *c, const agar_track *t, int track, int step, int pitch, agar_rolled *found) {
    agar_rolled all[AGAR_ROLLED];
    int count = agar_roll_notes(c, t, track, all), n = t->v[AP_STEPS], best = AGAR_STEPS;
    for (int i = 0; i < count; i++) {
        int far = mod(step - all[i].step, n);
        if (all[i].pitch == pitch && far < all[i].steps && far < best) { best = far; *found = all[i]; }
    }
    return best < AGAR_STEPS;
}

static bool drawn(const agar_track *t, int j) { return j < t->v[AP_STEPS] && t->hand[j] > 0 && t->locked[j] >> AL_NOTES & 1; }  // j: a slot
static bool any_drawn(const agar_track *t) {
    for (int j = 0; j < AGAR_STEPS; j++) if (drawn(t, j)) return true;
    return false;
}

bool agar_roll_all_drawn(const agar_track *t) {
    bool any = false;
    for (int step = 0; step < t->v[AP_STEPS]; step++) {
        if (agar_hit(t, step) && !agar_own(t, step)) return false;
        any |= agar_hit(t, step);
    }
    return any;
}

// ---------------------------------------------------------------- changing it

static void stay(agar_track *t, int j) {  // a hit by hand, whatever Pulses does
    if (t->hand[j] < 0) t->v[AP_PULSES]++;  // Pulses counts this place again, so the other hits don't move
    t->hand[j] = 1;
    t->locked[j] &= (uint16_t)~(1u << AL_TIE);  // it plays now, so it holds nothing
}

static void silence(agar_track *t, int step) {
    int j = agar_slot(t, step);
    t->locked[j] &= (uint16_t)~(1u << AL_NOTES);
    t->lock_note_count[j] = 0;
    if (t->hand[j] < 0) return;
    t->hand[j] = 0;
    if (!agar_hit(t, step)) return;
    t->hand[j] = -1;
    t->v[AP_PULSES] = (int16_t)(clamp(t->v[AP_PULSES], 1, t->v[AP_STEPS]) - 1);
}

// A length was set by hand: ties don't make the note longer than that.
static void untie(agar_track *t, int step, int steps) {
    int n = t->v[AP_STEPS], way = t->v[AP_DIRECTION] == REVERSE ? n - 1 : 1;
    for (int i = 1, at = (step + way) % n; i < n && agar_tied(t, at); i++, at = (at + way) % n)
        if (i >= steps) t->locked[agar_slot(t, at)] &= (uint16_t)~(1u << AL_TIE);
}

static bool mono(const agar_track *t, int step) { return agar_get(t, AP_STYLE, step) >= 5; }

// What the step keeps so that this pitch is heard, or -1: Transpose would have to leave the keyboard.
static int kept(const agar_track *t, int step, int pitch) {
    uint16_t scale = agar_scale(t);
    int up = agar_get(t, AP_PITCH, step), n = agar_shift(pitch, -up, scale);
    return n >= 0 && n <= 127 && agar_shift(n, up, scale) == pitch ? n : -1;
}

static int own_note(const agar_track *t, int step, int pitch) {  // which of the step's own notes is heard as this, or -1
    int n[AGAR_POOL], count = agar_own(t, step) ? agar_pool(t, step, n) : 0;
    for (int i = 0; i < count; i++) if (in_midi(n[i]) == pitch) return i;
    return -1;
}

static void take_over(agar_track *t, int step, int only) {  // the track's notes become the step's own. only: this one, or -1 for all
    int j = agar_slot(t, step), n = 0;
    for (int i = 0; i < t->note_count; i++) if (only < 0 || i == only) t->lock_notes[j][n++] = (agar_note){.pitch = t->notes[i], .steps = 1};
    t->lock_note_count[j] = (uint8_t)n;
    t->locked[j] |= 1u << AL_NOTES;
    stay(t, j);
}

// Makes the note that is seen at this step a drawn one. Returns which of the step's notes it is, or -1. It is kept the
// way Voicing and Range find it, so it sounds the same.
static int grab(const agar_core *c, agar_track *t, int track, int step, int pitch) {
    if (!agar_hit(t, step)) return -1;
    if (agar_own(t, step)) {
        int i = own_note(t, step, pitch);
        if (i >= 0) stay(t, agar_slot(t, step));
        return i;
    }
    agar_heard now[AGAR_ROLLED];
    double start;
    int walk;
    this_pass(c, track, &start, &walk);
    int count = agar_pass(t, start, walk, filling(c), false, now, AGAR_ROLLED);
    for (int i = 0; i < count; i++) {
        if (now[i].step != step || now[i].pitch != pitch) continue;
        bool alone = mono(t, step);
        take_over(t, step, alone ? now[i].from : -1);
        return alone ? 0 : now[i].from;
    }
    return -1;
}

int agar_roll_grab(const agar_core *c, agar_track *t, int track, int step, int pitch) { return grab(c, t, track, step, pitch); }
void agar_roll_own(agar_track *t, int step) { take_over(t, step, -1); }
void agar_roll_untie(agar_track *t, int step, int steps) { untie(t, step, steps); }

void agar_roll_same(const agar_core *c, const agar_track *t, int track, int step, int pitch, uint8_t which[AGAR_STEPS]) {
    agar_heard now[AGAR_ROLLED];
    double start;
    int walk, n = t->v[AP_STEPS];
    bool want[128] = {false};
    this_pass(c, track, &start, &walk);
    int count = agar_pass(t, start, walk, filling(c), false, now, AGAR_ROLLED);
    if (pitch >= 0) want[pitch] = true;
    for (int go = pitch >= 0; go < 2; go++)  // first what is wanted, then who has it
        for (int i = 0; i < n; i++) {
            int own[AGAR_POOL], many = agar_own(t, i) && agar_hit(t, i) ? agar_pool(t, i, own) : 0;
            if (go) which[i] = 0; else if (i != step) continue;
            for (int k = 0; k < many; k++) if (go) which[i] |= (uint8_t)(want[in_midi(own[k])] << k); else want[in_midi(own[k])] = true;
            for (int k = 0; !many && k < count; k++) if (now[k].step == i) { if (go) which[i] |= (uint8_t)(want[in_midi(now[k].pitch)] << now[k].from); else want[in_midi(now[k].pitch)] = true; }
        }
}

uint8_t agar_roll_take(agar_track *t, int step, uint8_t which) {
    if (!which || agar_own(t, step)) return which;
    bool alone = mono(t, step);
    take_over(t, step, alone ? __builtin_ctz(which) : -1);
    return alone ? 1 : which;
}

static void drop(agar_track *t, int step, int i) {
    int j = agar_slot(t, step), n = --t->lock_note_count[j];
    agar_note *q = t->lock_notes[j];
    memmove(q + i, q + i + 1, (size_t)(n - i) * sizeof *q);
    if (!n) silence(t, step);
}

// A tap on a note that is there. One that Pulses made becomes yours, one that is yours goes.
static void take_away(const agar_core *c, agar_track *t, int track, int step, int pitch);
static void tapped(agar_core *c, agar_track *t, int track, const agar_rolled *there) {
    char name[8];
    spell(c, there->pitch, name);
    if (there->made && grab(c, t, track, there->step, there->pitch) >= 0) {
        SAY(&c->song, "It stays when Pulses changes. Tap it again to take it away", "%s on step %d is yours now", name, there->step + 1);
        return;
    }
    take_away(c, t, track, there->step, there->pitch);
    SAY(&c->song, "", "%s off step %d", name, there->step + 1);
    DETAIL(&c->song, "Track %d", track + 1);
}

static void take_away(const agar_core *c, agar_track *t, int track, int step, int pitch) {
    if (!agar_own(t, step) && mono(t, step)) { silence(t, step); return; }
    int i = grab(c, t, track, step, pitch);
    if (i >= 0) drop(t, step, i);
    while ((i = own_note(t, step, pitch)) >= 0) drop(t, step, i);  // more than one if the scale bent them together
}

// False, with the reason on the screen, if it can't be done. A step that plays the track's notes keeps them and gets this
// one as well. If Style plays one at a time, it gets this one instead.
static bool draw(agar_song *s, agar_track *t, int step, int pitch, agar_note as) {
    int j = agar_slot(t, step), keep = kept(t, step, pitch);
    bool own = agar_own(t, step), fresh = !agar_hit(t, step) || (!own && mono(t, step));
    if (keep < 0) { NO(s, "Transpose moves it off the keyboard", "That is as far as it goes"); return false; }
    if (!fresh && (own ? t->lock_note_count[j] : t->note_count) == AGAR_POOL) { NO(s, "Take one out first", "8 notes is the limit"); return false; }
    if (fresh) t->lock_note_count[j] = 0;
    else if (!own) take_over(t, step, -1);
    t->locked[j] |= 1u << AL_NOTES;
    stay(t, j);
    int i = own_note(t, step, pitch);
    if (i < 0) i = t->lock_note_count[j]++;
    as.pitch = (uint8_t)keep;
    t->lock_notes[j][i] = as;
    return true;
}

// Why what you hear may differ from what you drew.
static const char *but(const agar_track *t, int step) {
    if (t->mute) return "The track is muted";
    int from, to;
    agar_unheard(t, &from, &to);
    if (step >= from && step < to) return "Length starts the track over before it gets there";
    if (t->lock_note_count[agar_slot(t, step)] > 1 && mono(t, step)) return "Style is Mono: it plays them one at a time";
    if (agar_get(t, AP_VOICING, step) || agar_get(t, AP_RANGE, step)) return "Voicing and Range move what you hear";
    if (t->v[AP_RANDOM]) return "Random moves what you hear";
    if (agar_get(t, AP_FILL, step)) return agar_get(t, AP_FILL, step) == FILL_ONLY ? "This step plays only while Fill is on" : "This step plays only while Fill is off";
    if (agar_get(t, AP_ROUNDS, step)) return "This step plays only in some rounds. See When";
    return "";
}

static void say_length(agar_core *c, const agar_track *t, int step, int pitch, int steps) {
    char name[8];
    spell(c, pitch, name);
    SAY(&c->song, but(t, step), "%s: %d step%s long", name, steps, steps > 1 ? "s" : "");
    agar_rolled old;
    if (look(c, &c->was.p.t[t - c->song.p.t], (int)(t - c->song.p.t), step, pitch, &old)) {
        char was[24], now[24];
        snprintf(was, sizeof was, "%d step%s", old.steps, old.steps > 1 ? "s" : "");
        snprintf(now, sizeof now, "%d step%s", steps, steps > 1 ? "s" : "");
        agar_tell(&c->song, name, was, now);
    }
    if (agar_get(t, AP_SUSTAIN, step) != 100) DETAIL(&c->song, "Sustain plays %d%% of that", agar_get(t, AP_SUSTAIN, step));
}

static void set_loud(agar_track *t, int step, int i, int velocity) {
    t->lock_notes[agar_slot(t, step)][i].louder = (int8_t)clamp(velocity - agar_get(t, AP_VELOCITY, step), -126, 126);
}

// A recorded note. It is always one of the scale's.
void agar_roll_record(agar_core *c, int track, int step, int pitch, int steps, int velocity, int curve) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[track];
    char name[8];
    if (!draw(s, t, step, agar_nearest(pitch, agar_scale(t)), (agar_note){.steps = (uint8_t)steps, .curve = (uint16_t)curve})) return;
    int i = own_note(t, step, agar_nearest(pitch, agar_scale(t)));
    if (i >= 0) set_loud(t, step, i, velocity);
    spell(c, pitch, name);
    SAY(s, but(t, step), "Recorded %s on step %d", name, step + 1);
}

bool agar_roll_curve(agar_core *c, int track, int step, int pitch, int curve) {  // for the note that is seen there
    agar_track *t = &c->song.p.t[track];
    agar_rolled there;
    if (step >= t->v[AP_STEPS] || !look(c, t, track, step, pitch, &there)) return false;
    int i = grab(c, t, track, there.step, pitch);
    if (i >= 0) t->lock_notes[agar_slot(t, there.step)][i].curve = (uint16_t)curve;
    return i >= 0;
}

// ---------------------------------------------------------------- the whole track

// Everything it plays now becomes drawn notes, and it sounds the same. Voicing, Style and Range go into the notes. If the
// repeats walk on through them, that can't be drawn: then the chords are drawn, and those three stay as they are.
static void freeze(const agar_core *c, agar_track *t, int track) {
    agar_heard now[AGAR_ROLLED];
    agar_track to = *t;
    double start;
    int walk, n = t->v[AP_STEPS];
    bool walks = false;
    this_pass(c, track, &start, &walk);
    int count = agar_pass(t, start, walk, filling(c), false, now, AGAR_ROLLED);
    for (int step = 0; step < n; step++) {
        if (!agar_hit(t, step) || !agar_get(t, AP_REPEATS, step)) continue;
        int notes = agar_own(t, step) ? t->lock_note_count[agar_slot(t, step)] : t->note_count;
        walks |= agar_get(t, AP_RANGE, step) || (agar_get(t, AP_STYLE, step) && (notes > 1 || agar_get(t, AP_VOICING, step)));
    }
    for (int step = 0; step < n; step++) {
        if (!agar_hit(t, step)) continue;
        int j = agar_slot(t, step);
        stay(&to, j);
        if (!agar_own(t, step)) take_over(&to, step, -1);
        if (walks) continue;
        agar_note was[AGAR_POOL];
        memcpy(was, to.lock_notes[j], sizeof was);
        to.lock_note_count[j] = 0;
        for (int i = 0; i < count; i++) {
            if (now[i].step != step || to.lock_note_count[j] == AGAR_POOL) continue;
            int keep = kept(t, step, now[i].pitch), k = 0;
            agar_note as = was[now[i].from];
            as.pitch = (uint8_t)(keep < 0 ? in_midi(agar_shift(now[i].pitch, -agar_get(t, AP_PITCH, step), agar_scale(t))) : keep);
            while (k < to.lock_note_count[j] && to.lock_notes[j][k].pitch != as.pitch) k++;
            if (k == to.lock_note_count[j]) to.lock_notes[j][to.lock_note_count[j]++] = as;
        }
    }
    for (int j = 0; j < AGAR_STEPS; j++) {
        if (to.hand[j] < 0) to.hand[j] = 0;
        if (!walks) to.locked[j] &= (uint16_t)~(1u << AL_VOICING | 1u << AL_STYLE | 1u << AL_RANGE);
    }
    to.v[AP_PULSES] = 0;
    if (!walks) to.v[AP_VOICING] = to.v[AP_STYLE] = to.v[AP_RANGE] = to.v[AP_RANDOM] = 0;
    *t = to;
}

void agar_roll_freeze(agar_core *c, int track) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[track], was = *t;
    bool any = false;
    for (int step = 0; step < t->v[AP_STEPS]; step++)
        any |= agar_hit(t, step) && (!drawn(t, agar_slot(t, step)) || agar_get(t, AP_VOICING, step) || agar_get(t, AP_STYLE, step) || agar_get(t, AP_RANGE, step) || t->v[AP_RANDOM]);
    if (any) freeze(c, t, track);
    if (!memcmp(&was, t, sizeof was)) { NO(s, "It turns what Pulses plays into notes you can change", "Nothing to freeze on track %d", track + 1); return; }
    bool moves = t->v[AP_VOICING] || t->v[AP_STYLE] || t->v[AP_RANGE];
    SAY(s, moves ? "It sounds the same. Voicing, Style and Range still move the notes" : "It sounds the same, and you can change every note. Undo brings Pulses back", "Track %d frozen", track + 1);
}

void agar_roll_wipe(agar_core *c, int track) {  // hits from Pulses that were under a drawn note come back
    agar_track *t = &c->song.p.t[track];
    if (!any_drawn(t)) { NO(&c->song, "Only drawn notes can be wiped", "Track %d has no drawn notes", track + 1); return; }
    for (int j = 0; j < AGAR_STEPS; j++) {
        if (t->hand[j] <= 0 || !(t->locked[j] >> AL_NOTES & 1)) continue;
        t->hand[j] = 0;
        t->locked[j] &= (uint16_t)~(1u << AL_NOTES);
        t->lock_note_count[j] = 0;
    }
    SAY(&c->song, "Undo brings them back", "Drawn notes of track %d removed", track + 1);
}

static bool chosen(const agar_song *s, int track) { return track == s->cur || s->more_tracks >> track & 1; }

// Harmony on a track with drawn notes. Its notes are all the different ones it plays, in the order they first appear. One
// of them moves a scale step at a time, everywhere it is drawn.
bool agar_roll_harmony(agar_core *c, int up) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    uint8_t list[128];
    bool in[128] = {false}, pool = false;
    int n[AGAR_POOL], count = 0;
    if (!any_drawn(t)) return false;
    for (int step = 0; step < t->v[AP_STEPS]; step++) pool |= agar_hit(t, step) && !agar_own(t, step);
    for (int j = pool ? -1 : 0; j < t->v[AP_STEPS]; j++) {
        if (j >= 0 && !drawn(t, j)) continue;
        int m = agar_pool(t, j < 0 ? -1 : (j + t->v[AP_ROTATE]) % t->v[AP_STEPS], n);
        for (int i = 0; i < m; i++) if (!in[in_midi(n[i])]) { in[in_midi(n[i])] = true; list[count++] = (uint8_t)in_midi(n[i]); }
    }
    int first = up > 0 ? t->harmony_at : t->harmony_at - 1, at = 0, from = 0, to = 0;
    for (int i = 0; i < count && !to; i++) {  // the next one with a free step beside it, so no two become the same
        at = mod(first + i * up, count);
        from = list[at];
        to = agar_shift(from, up, agar_scale(t));
        if (to < 12 || to > 120 || in[to]) to = 0;
    }
    if (!to) { NO(s, "That is as far as it goes", "Harmony"); return true; }
    for (int i = 0; i < AGAR_TRACKS; i++) {
        if (!chosen(s, i)) continue;
        agar_track *q = &s->p.t[i];
        for (int step = pool ? -1 : 0; step < q->v[AP_STEPS]; step++) {
            if (step >= 0 && !drawn(q, agar_slot(q, step))) continue;
            int m = agar_pool(q, step, n), keep = kept(q, step, to);
            for (int k = 0; k < m && keep >= 0; k++) {
                if (in_midi(n[k]) != from) continue;
                if (step < 0) q->notes[k] = (uint8_t)keep; else q->lock_notes[agar_slot(q, step)][k].pitch = (uint8_t)keep;
            }
        }
        q->harmony_at = (uint8_t)(up > 0 ? (at + 1) % count : at);
    }
    char a[8], b[8];
    spell(c, from, a);
    spell(c, to, b);
    hear(c, to);
    SAY(s, "One note moved one scale step, everywhere it is drawn", "Harmony %s: %s is now %s", up > 0 ? "up" : "down", a, b);
    return true;
}

bool agar_roll_octave(agar_core *c, int up) {
    agar_song *s = &c->song;
    if (!any_drawn(&s->p.t[s->cur])) return false;
    for (int go = 0; go < 2; go++)  // first look whether all of them can
        for (int i = 0; i < AGAR_TRACKS; i++) {
            if (!chosen(s, i)) continue;
            agar_track *t = &s->p.t[i];
            for (int j = -1; j < AGAR_STEPS; j++) {
                if (j >= 0 && !drawn(t, j)) continue;
                for (int k = 0; k < (j < 0 ? t->note_count : t->lock_note_count[j]); k++) {
                    uint8_t *pitch = j < 0 ? &t->notes[k] : &t->lock_notes[j][k].pitch;
                    int to = *pitch + 12 * up;
                    if (to < 0 || to > 127) { NO(s, "That is as far as it goes", "Octave"); return true; }
                    if (go) *pitch = (uint8_t)to;
                }
            }
        }
    s->octave = clamp(s->octave + up, 0, 8);
    SAY(s, "Drawn notes too", "All notes %s an octave", up > 0 ? "up" : "down");
    return true;
}

// ---------------------------------------------------------------- the page on the grid

static int window(const agar_song *s) { return clamp(s->window, 0, (s->p.t[s->cur].v[AP_STEPS] - 1) / 16) * 16; }
static int row_pitch(const agar_song *s, int row) {  // row 0 is the highest. -1: above the last note there is
    uint16_t scale = agar_scale(&s->p.t[s->cur]);
    int pitch = agar_shift(agar_nearest(clamp(s->roll_low, 0, 127), scale), ROWS - 1 - row, scale);
    return pitch > 127 ? -1 : pitch;
}

// Goes to where the notes of these 16 steps are, or the track's, or the ones Pulses would play. all: unless every one of
// them can be seen already, otherwise only if none can.
void agar_roll_find(agar_song *s, bool all) {
    const agar_track *t = &s->p.t[s->cur];
    agar_rolled list[AGAR_ROLLED];
    uint16_t scale = agar_scale(t);
    int count = agar_roll_notes(NULL, t, s->cur, list), from = window(s), have[128] = {0}, total = 0, sum = 0;
    for (int here = 1; here >= 0 && !total; here--) {
        for (int i = 0; i < count; i++) if (!here || (list[i].step >= from && list[i].step < from + 16)) { have[list[i].pitch]++; total++; sum += list[i].pitch; }
        if (!total && !all) return;
    }
    if (!total) {
        int n[AGAR_POOL], m = agar_pool(t, -1, n);
        for (int i = 0; i < m; i++) { have[in_midi(n[i])]++; total++; sum += in_midi(n[i]); }
    }
    int best = -1, most = -1, off = 0, seen = 0, low = row_pitch(s, ROWS - 1), high = row_pitch(s, 0);
    for (int p = low < 0 ? 0 : low; p <= (high < 0 ? 127 : high); p++) seen += have[p];
    if (s->roll_low && (all ? seen == total : seen > 0)) return;
    for (int p = agar_shift(0, 1, scale); p < 128; p = agar_shift(p, 1, scale)) {
        int top = agar_shift(p, ROWS - 1, scale), notes = 0;
        if (top > 127) break;
        for (int k = p; k <= top; k++) notes += have[k];
        int away = abs((p + top) * total - 2 * sum);  // as near to the middle as it gets
        if (notes > most || (notes == most && away < off)) { best = p; most = notes; off = away; }
    }
    if (best > 0) s->roll_low = best;
}

void agar_roll_open(agar_core *c) {
    agar_song *s = &c->song;
    agar_roll_find(s, true);
    SAY(s, "Tap to draw a note or take it away. Hold a note to change it", "Biblion, track %d", s->cur + 1);
}

void agar_roll_rows(agar_core *c, int by) {
    agar_song *s = &c->song;
    uint16_t scale = agar_scale(&s->p.t[s->cur]);
    int low = agar_shift(row_pitch(s, ROWS - 1), by, scale), high = agar_shift(low, ROWS - 1, scale);
    char a[8], b[8];
    c->roll.scrolled_at = c->now;
    if (low < 1 || high > 127) { NO(s, "There are no more notes that way", "That is as far as it goes"); return; }
    s->roll_low = low;
    spell(c, low, a);
    spell(c, high, b);
    SAY(s, "Hold the key to go on", "Rows %s to %s", a, b);
}

// Several notes can be held at once: then all of them get the same end.
static bool held(const agar_core *c, int k) { return c->roll.key[k].state && c->roll.key[k].track == c->song.cur; }

static bool end_held(agar_core *c, int step, int pitch) {
    agar_track *t = &c->song.p.t[c->song.cur];
    int n = t->v[AP_STEPS];
    bool same_row = false;
    for (int k = 0; k < AGAR_KEYS; k++) same_row |= held(c, k) && c->roll.key[k].pitch == pitch && c->roll.key[k].step != step;
    if (!same_row) return false;
    for (int k = 0; k < AGAR_KEYS; k++) {
        if (!held(c, k)) continue;
        int from = c->roll.key[k].step, i = grab(c, t, c->song.cur, from, c->roll.key[k].pitch), notes[AGAR_POOL];
        if (i < 0) continue;
        agar_note *q = &t->lock_notes[agar_slot(t, from)][i];
        int steps = mod(step - from, n) + 1;  // a key to the left: over the end of the track and on
        if (q->steps == steps && steps > 1) steps--;  // the end it has already: one less
        q->steps = (uint8_t)steps;
        untie(t, from, steps);
        agar_pool(t, from, notes);
        c->roll.key[k].pitch = (uint8_t)in_midi(notes[i]);
        c->roll.key[k].state = TURNED;
        if (c->roll.key[k].pitch == pitch) say_length(c, t, from, pitch, steps);
    }
    return true;
}

void agar_roll_press(agar_core *c, int row, int x) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    int step = window(s) + x, pitch = row_pitch(s, row);
    agar_rolled there;
    char name[8];
    if (pitch < 0) return;
    if (step >= t->v[AP_STEPS]) { NO(s, "Steps makes it longer", "Track %d has %d steps", s->cur + 1, t->v[AP_STEPS]); return; }
    if (end_held(c, step, pitch)) return;
    bool found = look(c, t, s->cur, step, pitch, &there);
    if (!found) {
        if (!draw(s, t, step, pitch, (agar_note){.steps = 1})) return;
        spell(c, pitch, name);
        SAY(s, but(t, step), "%s on step %d", name, step + 1);
        hear(c, pitch);
    }
    else c->acted = -1;  // the answer comes when it is let go
    c->roll.key[row * 16 + x].state = found ? WAS_THERE : DRAWN_NOW;
    c->roll.key[row * 16 + x].track = (uint8_t)s->cur;
    c->roll.key[row * 16 + x].step = found ? there.step : (uint8_t)step;
    c->roll.key[row * 16 + x].pitch = (uint8_t)pitch;
    if (!c->knob_open) c->knob_open = c->roll.one = true;
}

static void close_undo(agar_core *c) {
    bool busy = c->roll.open;
    for (int k = 0; k < AGAR_KEYS; k++) busy |= c->roll.key[k].state != FREE;
    if (busy || !c->roll.one) return;
    c->roll.one = c->knob_open = false;
}

void agar_roll_release(agar_core *c, int key) {
    agar_song *s = &c->song;
    int state = c->roll.key[key].state, step = c->roll.key[key].step, pitch = c->roll.key[key].pitch, track = c->roll.key[key].track;
    if (!state) return;
    c->roll.key[key].state = FREE;
    agar_rolled there;
    if (state == WAS_THERE && s->view == AV_ROLL && s->cur == track && c->now - c->down_at[key] < HOLD && look(c, &s->p.t[track], track, step, pitch, &there)) {
        tapped(c, &s->p.t[track], track, &there);
    }
    close_undo(c);
}

bool agar_roll_other(agar_core *c, int key) {
    bool page = c->song.view == AV_ROLL, moves = page && (key == KEY_UP || key == KEY_DOWN || key == KEY_PREV || key == KEY_NEXT);
    if (page && key < ROWS * 16 && !c->roll.open) return false;
    for (int k = 0; k < AGAR_KEYS; k++) if (c->roll.key[k].state) c->roll.key[k].state = TURNED;
    if (moves && !c->roll.open) return false;  // a note can end on another page
    c->roll.open = false;
    if (!c->roll.one) return false;
    c->roll.one = c->knob_open = false;
    return true;
}

void agar_roll_tick(agar_core *c) {
    agar_song *s = &c->song;
    if (s->view != AV_ROLL) return;
    for (int k = KEY_UP; k <= KEY_DOWN; k += KEY_DOWN - KEY_UP)
        if (atomic_load(&c->down[k]) && c->now - c->down_at[k] >= HOLD && c->now - c->roll.scrolled_at >= REPEAT) { agar_roll_rows(c, k == KEY_UP ? 1 : -1); c->dirty = true; }
    int first = -1;
    for (int k = 0; k < ROWS * 16; k++) if (held(c, k) && c->roll.key[k].state != TURNED && c->now - c->down_at[k] >= HOLD && first < 0) first = k;
    if (first < 0) return;
    int step = c->roll.key[first].step, pitch = c->roll.key[first].pitch;
    agar_rolled there;
    for (int k = 0; k < ROWS * 16; k++) {  // several notes of one step: all of it. Of several steps: a length is being set
        if (!held(c, k) || k == first) continue;
        if (c->roll.key[k].step != step || c->roll.key[k].state == TURNED) { c->roll.key[first].state = TURNED; return; }
        pitch = -1;
    }
    if (!look(c, &s->p.t[s->cur], s->cur, step, c->roll.key[first].pitch, &there)) return;
    for (int k = 0; k < AGAR_KEYS; k++) c->roll.key[k].state = FREE;
    if (c->roll.one) { c->roll.one = c->knob_open = false; agar_remember(c); }  // it was drawn by the same press
    agar_note_open(c, step, pitch, first);
}

// The colors: the root's rows are yellow, the others dark blue. What you
// drew is orange, like a hit placed by hand, and pink as long as it lasts. What Pulses made is light blue, like its hits.
// They keep their color under the white playhead.
static void paint(agar_cell *k, int hue, int level, const char *label) {
    *k = (agar_cell){.color = (uint8_t)(level < 0 ? 0 : AGAR_COLOR(hue, level))};
    snprintf(k->label, sizeof k->label, "%s", label);
}

void agar_roll_view(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]) {
    const agar_track *t = &s->p.t[s->cur];
    agar_rolled list[AGAR_ROLLED];
    agar_lesson lesson;
    int count = agar_roll_notes(c, t, s->cur, list), from = window(s), n = t->v[AP_STEPS], now = atomic_load(&c->at_step[s->cur]);
    int cut, cut_to;  // the steps that are never heard
    agar_unheard(t, &cut, &cut_to);
    bool above = false, below = false, made = t->v[AP_VOICING] || t->v[AP_STYLE] || t->v[AP_RANGE] || t->v[AP_RANDOM];
    agar_teach(s, &lesson);
    for (int key = 0; key < ROWS * 16; key++) {
        int step = from + key % 16, pitch = row_pitch(s, key / 16);
        const agar_degree *d = pitch < 0 ? NULL : agar_find_degree(&lesson, pitch % 12);
        char name[8] = "";
        if (pitch >= 0 && !(key % 16)) agar_spelled(&lesson, pitch, name);
        if (!d || step >= n) { paint(&out[key], 0, -1, ""); continue; }
        bool sounds = step == now && atomic_load(&c->sounding[pitch]) >> s->cur & 1;
        if (step == now) paint(&out[key], 0, sounds ? 7 : 4, name);
        else if (step >= cut && step < cut_to) paint(&out[key], 0, -1, name);
        else paint(&out[key], d->up ? 11 : 3, d->up ? 1 : 2, name);
        if (name[0]) snprintf(out[key].under, sizeof out[key].under, "%s", d->shortname);
    }
    int low = row_pitch(s, ROWS - 1), high = row_pitch(s, 0);
    for (int start = 0; start < 2; start++)  // starts last, on top of what still sounds
        for (int i = 0; i < count; i++) {
            const agar_rolled *q = &list[i];
            made |= q->made;
            above |= high >= 0 && q->pitch > high;
            below |= q->pitch < low;
            for (int row = 0; row < ROWS; row++) {
                if (row_pitch(s, row) != q->pitch) continue;
                for (int far = start ? 0 : 1; far < (start ? 1 : q->steps); far++) {
                    int step = (q->step + far) % n;
                    char name[8] = "";
                    if (step < from || step >= from + 16) continue;
                    if (start) agar_spelled(&lesson, q->pitch, name);
                    paint(&out[row * 16 + step - from], start ? (q->changed ? HUE_CHANGED : q->made ? 9 : 2) : 14, step >= cut && step < cut_to ? 3 : q->rests ? (start ? 3 : 1) : start ? 7 : 5, name);
                }
            }
        }
    paint(&out[KEY_FREEZE], 13, made && count ? 3 : -1, made && count ? "Freeze" : "");
    paint(&out[KEY_UP], above ? 2 : 5, above ? 6 : 3, "Up");  // orange: there are notes that way
    paint(&out[KEY_DOWN], below ? 2 : 5, below ? 6 : 3, "Down");
}

// ---------------------------------------------------------------- the big roll on the screen

// 001 and then, from high to low: command 4 bits, track 3, step 6, note 7, value 9.
bool agar_roll(agar_ring *r, int command, int track, int step, int note, int value) {
    if (track < 0 || track >= AGAR_TRACKS || step < 0 || step >= AGAR_STEPS || note < 0 || note > 127) return false;
    return agar_ring_push(r, 1u << 29 | (uint32_t)(command & 15) << 25 | (uint32_t)track << 22 | (uint32_t)step << 16 | (uint32_t)note << 9 | (uint32_t)(value & 511));
}

static int rows_between(int from, int to, uint16_t scale) {
    int rows = 0;
    while (from < to) { from = agar_shift(from, 1, scale); rows++; }
    while (from > to) { from = agar_shift(from, -1, scale); rows--; }
    return rows;
}

// Every change of a gesture starts again from how the track was, so a note that is dragged over others leaves them alone.
static agar_track *again(agar_core *c) {
    agar_track *t = &c->song.p.t[c->roll.track];
    uint8_t mute = t->mute;
    *t = c->roll.was;
    t->mute = mute;
    return t;
}

static void move(agar_core *c, agar_track *t, int to_step, int to_pitch) {
    int step = c->roll.step, i = grab(c, t, c->roll.track, step, c->roll.pitch), notes[AGAR_POOL];
    uint16_t scale = agar_scale(t);
    if (i < 0) return;
    int a = agar_slot(t, step), b = agar_slot(t, to_step), up = rows_between(agar_nearest(c->roll.pitch, scale), agar_nearest(to_pitch, scale), scale);
    agar_note q = t->lock_notes[a][i];
    agar_pool(t, step, notes);
    int pitch = agar_shift(in_midi(notes[i]), up, scale);
    if (pitch < 0 || pitch > 127) { again(c); return; }
    bool whole = to_step != step && t->lock_note_count[a] == 1 && !agar_hit(t, to_step);
    if (whole) {  // the step's only note: everything the step has goes along
        t->locked[b] = t->locked[a];
        memcpy(t->lock[b], t->lock[a], sizeof t->lock[b]);
        t->locked[a] = 0;
    }
    drop(t, step, i);
    if (!draw(&c->song, t, to_step, pitch, q)) { again(c); return; }
    char name[8];
    spell(c, pitch, name);
    SAY(&c->song, but(t, to_step), "%s on step %d", name, to_step + 1);
    char was[24], now[24], from[8];
    spell(c, c->roll.pitch, from);
    snprintf(was, sizeof was, "%s on step %d", from, c->roll.step + 1);
    snprintf(now, sizeof now, "%s on step %d", name, to_step + 1);
    agar_tell(&c->song, "", was, now);
}

void agar_roll_do(agar_core *c, uint32_t v) {
    int command = v >> 25 & 15, track = v >> 22 & 7, step = v >> 16 & 63, pitch = v >> 9 & 127, value = v & 511;
    agar_song *s = &c->song;
    if (track >= AGAR_TRACKS) return;
    agar_track *t = &s->p.t[track];
    agar_rolled there;
    char name[8];
    c->dirty = true;
    if (command == AGAR_ROLL_HEAR) { c->preview[0] = pitch; c->preview_count = 1; return; }
    if (command == AGAR_ROLL_TAP || command == AGAR_ROLL_FREEZE || command == AGAR_ROLL_WIPE) {
        bool alone = !c->knob_open;
        if (alone) agar_keep(c);
        if (command == AGAR_ROLL_FREEZE) agar_roll_freeze(c, track);
        else if (command == AGAR_ROLL_WIPE) agar_roll_wipe(c, track);
        else if (step < t->v[AP_STEPS]) {
            bool found = look(c, t, track, step, pitch, &there);
            spell(c, pitch, name);
            if (found) tapped(c, t, track, &there);
            else if (draw(s, t, step, pitch, (agar_note){.steps = 1})) {
                SAY(s, but(t, step), "%s on step %d", name, step + 1);
                hear(c, pitch);
            }
        }
        if (alone) agar_remember(c);
        return;
    }
    if (command == AGAR_ROLL_MENU) {
        if (s->view == AV_ROLL && track == s->cur && !c->knob_open && step < t->v[AP_STEPS] && look(c, t, track, step, pitch, &there)) agar_note_open(c, there.step, there.pitch, -1);
        return;
    }
    if (command == AGAR_ROLL_START) {
        if (c->roll.open || step >= t->v[AP_STEPS] || !look(c, t, track, step, pitch, &there)) return;
        if (!c->knob_open) {
            agar_keep(c);
            c->knob_open = c->roll.one = true;
        }
        c->roll.open = true;
        c->roll.track = (uint8_t)track;
        c->roll.step = there.step;
        c->roll.pitch = there.pitch;
        c->roll.was = *t;
        spell(c, pitch, name);
        SAY(s, there.made ? "Pulses made it. Change it, and it is yours" : "", "%s, step %d, velocity %d", name, there.step + 1, there.velocity);
        return;
    }
    if (!c->roll.open) return;
    if (command == AGAR_ROLL_MOVE && step < s->p.t[c->roll.track].v[AP_STEPS]) {
        t = again(c);
        if (step == c->roll.step && pitch == c->roll.pitch) return;
        move(c, t, step, pitch);
        hear(c, pitch);
    } else if (command == AGAR_ROLL_LONG || command == AGAR_ROLL_LOUD) {
        t = again(c);
        int i = grab(c, t, c->roll.track, c->roll.step, c->roll.pitch);
        if (i < 0) return;
        value = clamp(value, 1, command == AGAR_ROLL_LONG ? t->v[AP_STEPS] : 127);
        if (command == AGAR_ROLL_LOUD) {
            set_loud(t, c->roll.step, i, value);
            spell(c, c->roll.pitch, name);
            SAY(s, "For this note only", "%s velocity %d", name, value);
            agar_rolled old;
            if (look(c, &c->was.p.t[c->roll.track], c->roll.track, c->roll.step, c->roll.pitch, &old)) {
                char was[8], now[8], what[24];
                snprintf(was, sizeof was, "%d", old.velocity);
                snprintf(now, sizeof now, "%d", value);
                snprintf(what, sizeof what, "%s velocity", name);
                agar_tell(s, what, was, now);
            }
        } else {
            t->lock_notes[agar_slot(t, c->roll.step)][i].steps = (uint8_t)value;
            untie(t, c->roll.step, value);
            say_length(c, t, c->roll.step, c->roll.pitch, value);
        }
    } else if (command == AGAR_ROLL_END || command == AGAR_ROLL_CANCEL) {
        if (command == AGAR_ROLL_CANCEL) again(c);
        c->roll.open = false;
        close_undo(c);
        if (!c->knob_open) agar_remember(c);
    }
}
