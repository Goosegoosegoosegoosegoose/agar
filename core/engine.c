// Turns tracks into notes. Every step is worked out from the host's position, so starting in the middle, looping and
// jumping need no special care. Time is counted in 16ths.
#include "agar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// How far a full turn goes. The manual gives no numbers for these: tune by ear.
#define PACE_PER_STEP .04      // each repeat's gap grows or shrinks by this part
#define RAMP_PER_STEP 5        // velocity change per repeat
#define TIMING_PER_STEP (1 / 24.)  // of a step, so +8 is triplet swing
#define DELAY_PER_STEP (1 / 24.)   // of a 1/16, so 96 is a quarter note
#define CHANCE_DRIFT .05       // how often a value in the chance sequence is replaced after use
#define ENDLESS_AT_ONCE 8      // a track's endless repeats that can overlap

#define JUST_BEFORE 1e-4
#define TOGETHER .02           // two notes this close count as one
#define SHORTEST .1            // for a note played by hand

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int64_t mod64(int64_t a, int64_t n) { return ((a % n) + n) % n; }

static uint32_t dice(agar_core *c) {  // xorshift
    uint32_t x = c->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return c->rng = x;
}

// Where Timing and Delay put a step that starts here.
static double shoved(const agar_track *t, int step, int place, double start) {  // place: in its pass. Swing goes by it, also backwards
    bool moves = place >> t->v[AP_TIMING_SPREAD] & 1 || t->locked[agar_slot(t, step)] >> AL_TIMING & 1;
    return start + (moves ? agar_get(t, AP_TIMING, step) * TIMING_PER_STEP * AGAR_DIVISIONS[t->v[AP_DIVISION]] : 0) + t->v[AP_DELAY] * DELAY_PER_STEP;
}

// A track the way it is in one of its rounds. Nearly always that is the track itself.
static const agar_track *in_round(agar_core *c, int track, int64_t round) {
    const agar_track *t = &c->song.p.t[track];
    int k = (int)mod64(round, t->v[AP_CYCLES]);
    if (!t->cycle_has[k] || t->v[AP_CYCLES] < 2) return t;
    agar_track *own = &c->round[track][k];
    if (c->round_at[track][k] != c->edits) {
        *own = *t;
        agar_as_round(own, k);
        c->round_at[track][k] = c->edits;
    }
    own->mute = t->mute;
    return own;
}

typedef struct { double start, time; int64_t count, round, pass; int step, place; } spot;  // the place is the step, unless the track runs backwards

// The first step that starts after `last`.
static spot spot_after(agar_core *c, int track, double last) {
    const agar_track *t = &c->song.p.t[track];  // the rounds have the same steps and lengths
    double loop = AGAR_LENGTHS[t->v[AP_LENGTH]], len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int n = t->v[AP_STEPS];
    spot p;
    if (isinf(loop)) {
        p.count = (int64_t)floor(last / len + 1e-6) + 1;
        p.start = (double)p.count * len;
        p.place = (int)mod64(p.count, n);
        p.round = p.pass = (p.count - p.place) / n;
    } else {
        int64_t per_loop = (int64_t)ceil(loop / len - 1e-6), turn = (int64_t)floor(last / loop + 1e-9);
        if (per_loop < 1) per_loop = 1;
        int64_t k = (int64_t)floor((last - (double)turn * loop) / len + 1e-6) + 1;
        if (k < 0) k = 0;
        if (k >= per_loop) { turn++; k = 0; }
        p.start = (double)turn * loop + (double)k * len;
        p.place = (int)(k % n);
        p.count = turn * per_loop + k;
        p.round = turn;
        p.pass = turn * ((per_loop + n - 1) / n) + k / n;
    }
    t = in_round(c, track, p.round);
    p.step = agar_step_at(t, p.place, p.pass);
    p.time = shoved(t, p.step, p.place, p.start);
    return p;
}

// The next step that can still be heard. A track that runs early has steps in the past when the song starts.
static spot upcoming(agar_core *c, int track, double last, double pos) {
    double half = AGAR_DIVISIONS[c->song.p.t[track].v[AP_DIVISION]] / 2;
    spot p = spot_after(c, track, last);
    for (int i = 0; i < 64 && p.time < pos - half; i++) p = spot_after(c, track, p.start);
    return p;
}

// The step whose time is nearest to this place in the song.
static spot nearest_spot(agar_core *c, int track, double pos) {
    const agar_track *t = &c->song.p.t[track];
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    spot p = spot_after(c, track, pos - t->v[AP_DELAY] * DELAY_PER_STEP - 2 * len), best = p;
    for (int i = 0; i < 4; i++) {
        p = spot_after(c, track, p.start);
        if (fabs(p.time - pos) < fabs(best.time - pos)) best = p;
    }
    return best;
}

static bool plays(agar_core *c, int track, const spot *p) {
    const agar_track *t = in_round(c, track, p->round);
    if (t->mute || !agar_hit(t, p->step) || !agar_due(t, p->step, p->round, atomic_load(&c->fill))) return false;
    int chance = agar_get(t, AP_PROBABILITY, p->step);
    return c->chance[track][mod64(p->count, 16)] >= abs(chance) / (chance > 0 ? 8.f : 7.f);
}

// ---------------------------------------------------------------- notes going out

typedef struct { agar_emit emit; void *ctx; double start, per_frame; uint32_t frames; int *from; } sink;  // from: whose message it is

static void send_midi(sink *o, double at, bool mpe, int status, int a, int b) {
    double f = (at - o->start) / o->per_frame + 1e-3;
    uint32_t frame = f <= 0 ? 0 : f >= o->frames ? o->frames - 1 : (uint32_t)f;
    o->emit(o->ctx, frame, mpe ? AGAR_CABLE_MPE : AGAR_CABLE_NOTES, (const uint8_t[3]){(uint8_t)status, (uint8_t)a, (uint8_t)b});
}
static void send_note(sink *o, double at, bool mpe, int channel, int note, int velocity) {
    send_midi(o, at, mpe, (velocity ? 0x90 : 0x80) | channel, note, velocity);
}

// Bend, pressure and slide of one note: only what changed, or all of it before the note starts.
static void send_curve(sink *o, double at, agar_voice *v, agar_point p, bool all) {
    *o->from = v->track;
    if (all || p.bend != v->sent.bend) send_midi(o, at, true, 0xE0 | v->channel, p.bend & 127, p.bend >> 7);
    if (all || p.press != v->sent.press) send_midi(o, at, true, 0xD0 | v->channel, p.press, 0);
    if (all || p.slide != v->sent.slide) send_midi(o, at, true, 0xB0 | v->channel, 74, p.slide);
    v->sent = p;
}

static void voice_end(agar_core *c, sink *o, int i, double at) {
    agar_voice v = c->voices[i];
    c->from = v.track;
    send_note(o, at, v.mpe, v.channel, v.note, 0);
    c->voice_at[v.mpe][v.channel][v.note] = -1;
    if (v.mpe) c->member_at[v.channel] = at;
    atomic_fetch_and(&c->sounding[v.note], (uint16_t)~(1u << v.track));
    if (i != --c->voice_count) {
        c->voices[i] = c->voices[c->voice_count];
        c->voice_at[c->voices[i].mpe][c->voices[i].channel][c->voices[i].note] = (int16_t)i;
    }
}

// A channel of its own for a note on an MPE track. The same note of the same track again gets the one it had.
static int member(agar_core *c, sink *o, int track, int note, double at) {
    bool busy[16] = {false};
    int best = 0, first = -1;
    for (int i = 0; i < c->voice_count; i++) {
        const agar_voice *v = &c->voices[i];
        if (!v->mpe) continue;
        if (v->track == track && v->note == note && !isinf(v->off)) return v->channel;
        busy[v->channel] = true;
        if (first < 0 || v->off < c->voices[first].off || (v->off == c->voices[first].off && v->on < c->voices[first].on)) first = i;
    }
    for (int ch = 1; ch < 16; ch++) if (!busy[ch] && (!best || c->member_at[ch] < c->member_at[best])) best = ch;
    if (best) return best;
    best = c->voices[first].channel;  // 15 notes sound already: the one that ends first makes room
    voice_end(c, o, first, at);
    return best;
}

// like: the long note of a step this comes from, its curve, whether it is MPE. NULL for a plain note.
static void voice_start(agar_core *c, sink *o, int track, int channel, int note, int velocity, double at, double length, const agar_voice *like) {
    agar_voice v = like ? *like : (agar_voice){.slot = -1};
    int i = c->voice_at[v.mpe][channel][note];
    if (i >= 0) {
        if (isinf(c->voices[i].off)) length = INFINITY;  // a finger is still on it
        if (at - c->voices[i].on < TOGETHER) {  // the same note twice at once: play it once
            if (v.holder) c->voices[i].holder = v.holder;
            if (at + length > c->voices[i].off) { c->voices[i].off = at + length; c->voices[i].slot = v.slot; c->voices[i].drawn = v.drawn; c->voices[i].began = v.began; }
            return;
        }
        voice_end(c, o, i, at);
    }
    if (c->voice_count == AGAR_VOICES) {
        int first = 0;
        for (int k = 1; k < c->voice_count; k++) if (c->voices[k].off < c->voices[first].off) first = k;
        voice_end(c, o, first, at);
    }
    // Ends a hair early, so a note is always over before the next one starts.
    double off = at + fmax(length - JUST_BEFORE, JUST_BEFORE);
    c->voice_at[v.mpe][channel][note] = (int16_t)c->voice_count;
    v.channel = (uint8_t)channel; v.note = (uint8_t)note; v.track = (uint8_t)track; v.on = at; v.off = off;
    if (v.mpe) send_curve(o, at, &v, v.holder ? v.sent : v.curve ? agar_curve_at(&c->curves[v.curve], 0) : AGAR_NEUTRAL, true);
    c->voices[c->voice_count++] = v;
    atomic_fetch_or(&c->sounding[note], (uint16_t)(1u << track));
    atomic_fetch_add(&c->notes, 1);
    c->from = track;
    send_note(o, at, v.mpe, channel, note, velocity);
}

static void track_note(agar_core *c, sink *o, int track, int note, int velocity, double at, double length, const agar_voice *like) {
    const agar_track *t = &c->song.p.t[track];
    while (note > 127) note -= 12;
    while (note < 0) note += 12;
    if (t->mpe) {
        agar_voice v = like ? *like : (agar_voice){.slot = -1};
        v.mpe = 1;
        voice_start(c, o, track, member(c, o, track, note, at), note, clamp(velocity, 1, 127), at, length, &v);
        return;
    }
    unsigned channels = t->more_channels | 1u << (t->v[AP_CHANNEL] - 1);
    for (int ch = 0; ch < 16; ch++)
        if (channels >> ch & 1) voice_start(c, o, track, ch, note, clamp(velocity, 1, 127), at, length, like);
}

// Notes on MPE tracks move along their curves.
static void follow_curves(agar_core *c, sink *o) {
    for (int i = 0; i < c->voice_count; i++) {
        agar_voice *v = &c->voices[i];
        if (v->mpe && v->curve && !v->holder && v->on < c->clock) send_curve(o, c->clock, v, agar_curve_at(&c->curves[v->curve], c->clock - v->on), false);
    }
}

static void all_off(agar_core *c, sink *o, bool fingers_too) {
    for (int i = c->voice_count - 1; i >= 0; i--)
        if (fingers_too || !isinf(c->voices[i].off)) voice_end(c, o, i, o->start);
    for (int i = 0; i < AGAR_ECHOES; i++) c->echoes[i].active = false;
}

// Notes from a theory page or a game. They go the way of all live notes, but can be ended on their own.
static void play_taught(agar_core *c, sink *o, const agar_cue *q, double at) {
    track_note(c, o, q->track, q->note, q->velocity, at, q->length, NULL);
    for (int i = 0; i < c->voice_count; i++) if (c->voices[i].on == at && c->voices[i].note == q->note && c->voices[i].track == q->track) c->voices[i].taught = true;
}
static void end_taught(agar_core *c, sink *o) {
    for (int i = c->voice_count - 1; i >= 0; i--) if (c->voices[i].taught && !isinf(c->voices[i].off)) voice_end(c, o, i, c->clock);
    c->practice.hush = false;
}

// Live notes, from the Petri keys or an instrument: a note lasts as long as its key is down. key: a key of the grid, or
// AGAR_KEYS + the instrument's finger.
static void let_go(agar_core *c, sink *o, int key, double at) {
    int note = c->live_note[key];
    if (note < 0) return;
    unsigned channels = c->live_channels[key];
    c->live_note[key] = -1;
    agar_rec_end(c, key, at);
    if (!channels) {
        for (int i = c->voice_count - 1; i >= 0; i--) {
            if (c->voices[i].holder != key + 1) continue;
            if (at - c->voices[i].on < SHORTEST) { c->voices[i].off = c->voices[i].on + SHORTEST; c->voices[i].holder = 0; }
            else voice_end(c, o, i, at);
        }
        return;
    }
    for (int k = 0; k < AGAR_HANDS; k++) if (c->live_note[k] == note) channels &= ~(unsigned)c->live_channels[k];  // held somewhere else too
    for (int ch = 0; ch < 16; ch++) {
        int i = c->voice_at[0][ch][note];
        if (!(channels >> ch & 1) || i < 0 || !isinf(c->voices[i].off)) continue;
        if (at - c->voices[i].on < SHORTEST) c->voices[i].off = c->voices[i].on + SHORTEST;  // pressed and let go in one block
        else voice_end(c, o, i, at);
    }
}

// now: what the finger does, for an instrument on an MPE track. NULL otherwise.
static void hold_note(agar_core *c, sink *o, int key, int track, int note, int velocity, double at, const agar_point *now) {
    const agar_track *t = &c->song.p.t[track];
    unsigned channels = t->mpe ? 0 : t->more_channels | 1u << (t->v[AP_CHANNEL] - 1);
    let_go(c, o, key, at);
    if (t->mpe) {
        agar_voice v = {.slot = -1, .mpe = 1, .holder = (uint8_t)(key + 1), .sent = now ? *now : AGAR_NEUTRAL};
        voice_start(c, o, track, member(c, o, track, note, at), note, velocity, at, INFINITY, &v);
    }
    c->live_note[key] = (int8_t)note;
    c->live_channels[key] = (uint16_t)channels;
    for (int ch = 0; ch < 16; ch++) if (channels >> ch & 1) voice_start(c, o, track, ch, note, velocity, at, INFINITY, NULL);
    if (!c->song.recording || !atomic_load(&c->running) || !c->rec_ready) return;
    double pos = c->rec_pos + at - c->clock;
    if (pos < c->count_until - AGAR_DIVISIONS[t->v[AP_DIVISION]] / 2) return;  // still counting. A little early is meant for the first step
    spot p = nearest_spot(c, track, pos);
    double round_ = t->v[AP_STEPS] * AGAR_DIVISIONS[t->v[AP_DIVISION]];
    agar_rec_note(c, key, track, note, velocity, now, at, p.step, at + p.time - pos, (long)floor(p.start / round_ + 1e-6), (int)mod64(p.round, t->v[AP_CYCLES]));
}

static void play_live(agar_core *c, sink *o) {
    int key = abs(c->live) - 1, track = c->song.cur;
    bool on = c->live > 0;
    c->live = 0;
    let_go(c, o, key, c->clock);
    if (on) hold_note(c, o, key, track, c->live_new, agar_get(&c->song.p.t[track], AP_VELOCITY, -1), c->clock, NULL);
}

// ---------------------------------------------------------------- the instrument, while Rec is on

void agar_instrument(agar_core *c, uint32_t frame, const uint8_t b[3]) {
    int kind = b[0] >> 4;
    if (kind < 8 || kind == 15 || c->rec.in_count >= AGAR_IN - (kind > 9 ? 256 : 0)) return;  // notes always find room
    if (c->rec.in_count && frame < c->rec.in[c->rec.in_count - 1].frame) frame = c->rec.in[c->rec.in_count - 1].frame;  // in order
    c->rec.in[c->rec.in_count].frame = frame;
    memcpy(c->rec.in[c->rec.in_count++].b, (const uint8_t[3]){b[0], b[1] & 127, b[2] & 127}, 3);
}

static void finger_up(agar_core *c, sink *o, int i, double at) {
    c->rec.finger[i].down = false;
    let_go(c, o, AGAR_KEYS + i, at);
}

static void hear_instrument(agar_core *c, sink *o, const uint8_t b[3], double at) {
    agar_rec *r = &c->rec;
    int kind = b[0] >> 4, ch = b[0] & 15, track = agar_rec_track(c, ch);
    agar_point *now = &r->now[ch];
    bool shape = true;  // bend, pressure or slide
    if (kind == 14) now->bend = (uint16_t)(b[2] << 7 | b[1]);  // remembered with Rec off too, so the first note is right
    else if (kind == 13) now->press = b[1];
    else if (kind == 11 && b[1] == 74) now->slide = b[2];
    else shape = false;
    if (kind == 8 || (kind == 9 && !b[2])) {
        for (int i = 0; i < AGAR_FINGERS; i++) if (r->finger[i].down && r->finger[i].channel == ch && r->finger[i].note == b[1]) finger_up(c, o, i, at);
        return;
    }
    if (!c->song.recording) return;
    if (kind == 9) {
        int i = 0;
        for (int k = 0; k < AGAR_FINGERS; k++) if (r->finger[k].down && r->finger[k].channel == ch && r->finger[k].note == b[1]) finger_up(c, o, k, at);
        if (track < 0) return;
        while (i < AGAR_FINGERS && r->finger[i].down) i++;
        if (i == AGAR_FINGERS) return;
        r->finger[i].down = true; r->finger[i].channel = (uint8_t)ch; r->finger[i].note = b[1]; r->finger[i].track = (uint8_t)track;
        int note = agar_nearest(b[1], agar_scale(&c->song.p.t[track]));
        while (note > 127) note -= 12;
        while (note < 0) note += 12;
        hold_note(c, o, AGAR_KEYS + i, track, note, b[2], at, c->song.p.t[track].mpe ? now : NULL);
        return;
    }
    bool held = false;
    for (int i = 0; shape && i < AGAR_FINGERS; i++) {
        if (!r->finger[i].down || r->finger[i].channel != ch || c->live_channels[AGAR_KEYS + i]) continue;
        held = true;
        for (int v = 0; v < c->voice_count; v++) if (c->voices[v].holder == AGAR_KEYS + i + 1) send_curve(o, at, &c->voices[v], *now, false);
    }
    if (held || track < 0 || kind == 10 || kind == 12) return;
    // Everything else, like a pedal, goes to the synth but isn't recorded.
    const agar_track *t = &c->song.p.t[track];
    if (t->mpe && shape && ch) return;  // a finger that isn't down
    unsigned channels = t->mpe ? 1 : t->more_channels | 1u << (t->v[AP_CHANNEL] - 1);
    r->touched[t->mpe] |= channels;
    for (int k = 0; k < 16; k++) if (channels >> k & 1) send_midi(o, at, t->mpe, kind << 4 | k, b[1], b[2]);
}

static void hush_instrument(agar_core *c, sink *o) {
    agar_rec *r = &c->rec;
    for (int i = 0; i < AGAR_FINGERS; i++) if (r->finger[i].down) finger_up(c, o, i, c->clock);
    agar_rec_end_all(c, c->clock);
    for (int mpe = 0; mpe < 2; mpe++)
        for (int ch = 0; ch < 16; ch++) {  // no bend and no pedal may stay behind
            if (!(r->touched[mpe] >> ch & 1)) continue;
            send_midi(o, c->clock, mpe, 0xE0 | ch, 0, 64);
            send_midi(o, c->clock, mpe, 0xD0 | ch, 0, 0);
            send_midi(o, c->clock, mpe, 0xB0 | ch, 64, 0);
        }
    memset(r->touched, 0, sizeof r->touched);
    r->hush = false;
}

// ---------------------------------------------------------------- one pulse and its repeats

typedef struct { int pitch, velocity, from; double length; } sound;

// Where Style is after k notes, between 0 and last.
static int motion(int style, uint32_t k, int last) {
    if (last < 1) return 0;
    int climb = last < 3 ? last + 1 : 2 * (last - 1);  // two ahead, one back: 0 2 1 3 2 4 up to the last
#define CLIMB(i) ((int)(last > 1 && (i) % 2 ? (i) / 2 + 2 : last > 1 ? (i) / 2 : (i)))
    switch (style % 5) {
        case 2: { uint32_t i = k % (uint32_t)climb; return CLIMB(i); }
        case 3: { int i = (int)(k % (uint32_t)(2 * last)); return i <= last ? i : 2 * last - i; }
        case 4: {  // the climb, then its mirror image, without playing an end twice
            int skip = CLIMB(climb - 1) == last && last > 0, i = (int)(k % (uint32_t)(2 * climb - 2 * skip));
            return i < climb ? CLIMB(i) : last - CLIMB(i - climb + skip);
        }
        default: return (int)(k % (uint32_t)(last + 1));
    }
#undef CLIMB
}

// What a track plays the kth time, from low to high. Voicing: the lowest note goes up an octave, or the highest comes
// down, again and again. Style walks from the first voicing to the last, with whole chords or with one note at a time.
// Pitches are counted in eighths here: the rest says which of the step's notes it is.
static int voiced(const agar_track *t, int step, uint32_t k, int out[AGAR_POOL]) {
    int n[AGAR_POOL], ladder[AGAR_POOL + 16], rungs = 0;
    int count = agar_pool(t, step, n), voicing = agar_get(t, AP_VOICING, step), style = agar_get(t, AP_STYLE, step), far = abs(voicing);
    bool fixed = style % 5 == 0, mono = style >= 5, down = t->v[AP_ORDER];
    for (int i = 0; i < count; i++) n[i] = n[i] * AGAR_POOL + i;
    agar_sort(n, count);
    for (int i = 0; i < count; i++) ladder[rungs++] = n[i];
    int turns = fixed || mono ? far : motion(style, k, far);
    if (!fixed && !mono && down != (voicing < 0)) turns = far - turns;
    for (int i = 0; i < turns; i++) {
        int at = voicing > 0 ? 0 : count - 1;
        n[at] += (voicing > 0 ? 12 : -12) * AGAR_POOL;
        ladder[rungs++] = n[at];
        agar_sort(n, count);
    }
    if (!mono) { memcpy(out, n, sizeof n); return count; }
    const int *from = fixed ? n : ladder;
    if (fixed) rungs = count; else agar_sort(ladder, rungs);
    int notes[AGAR_POOL + 16], m = 0;
    for (int i = 0; i < rungs; i++) if (!m || from[i] >> 3 != notes[m - 1] >> 3) notes[m++] = from[i];
    int at = motion(fixed ? 1 : style, k, m - 1);
    out[0] = notes[down ? m - 1 - at : at];
    return 1;
}

// Random length: from a quarter to four times as long, at the most.
double agar_random_length(const agar_track *t, int step, int64_t round) { return t->v[AP_RANDOM_SUSTAIN] ? pow(2, agar_wild(t, 2, step, round) * t->v[AP_RANDOM_SUSTAIN] / 7.5) : 1; }

// Ties hold a note over the steps after it. In the last one it lasts as long as it does in its own.
static double lasting(const agar_track *t, double one, int steps, double tied) { return fmax(one * steps, tied > 0 ? tied + fmin(one * steps, AGAR_DIVISIONS[t->v[AP_DIVISION]]) : 0); }

// What a pulse plays (done = 0) or one of its repeats. k: how often the track has played, for Style. x: the place in the
// song, for Phrase. since: the time since the pulse.
static int sounds(const agar_track *t, int step, int64_t round, int done, uint32_t k, double x, double since, double tied, sound out[AGAR_POOL]) {
    int n[AGAR_POOL], count = voiced(t, step, k, n);
    x += 1e-6;  // a note on the edge between two parts of a shape belongs to the new one, however x was rounded
    double phrase = x / (16 * (1 << t->v[AP_PHRASE_LENGTH]));
    int move = (int)lround(agar_get(t, AP_RANGE, step) * agar_phrase(t->v[AP_PHRASE], phrase - floor(phrase)));
    int louder = t->v[AP_RANDOM_VELOCITY] ? (int)lround(agar_wild(t, 1, step, round) * t->v[AP_RANDOM_VELOCITY] * 5) : 0;
    if (t->v[AP_RANDOM]) move += (int)lround(agar_wild(t, 0, step, round) * (t->v[AP_RANDOM] + .9) / 2);
    double one = agar_get(t, AP_SUSTAIN, step) / 100. * AGAR_DIVISIONS[t->v[AP_DIVISION]] * agar_random_length(t, step, round);
    const agar_note *own = agar_own(t, step) ? t->lock_notes[agar_slot(t, step)] : NULL;
    for (int i = 0; i < count; i++) {
        int from = n[i] & (AGAR_POOL - 1), pitch = n[i] >> 3;
        agar_note as = own ? own[from] : (agar_note){.steps = 1};
        if (move) pitch = agar_shift(pitch, move, agar_scale(t));
        while (pitch > 127) pitch -= 12;
        while (pitch < 0) pitch += 12;
        out[i].pitch = pitch;
        out[i].from = from;
        out[i].velocity = clamp(agar_get(t, AP_VELOCITY, step) + as.louder + louder, 1, 127) + agar_get(t, AP_RAMP, step) * RAMP_PER_STEP * done;
        out[i].length = fmax(lasting(t, one, as.steps, tied) - since, one);  // the repeats of a long note end where it ends
    }
    return count;
}

static double next_gap(const agar_track *t, int step, double gap) { return fmin(fmax(.1, gap * (1 + agar_get(t, AP_PACE, step) * PACE_PER_STEP)), 256); }

static void echo_play(agar_core *c, sink *o, agar_echo *e) {
    const agar_track *t = in_round(c, e->track, e->round);
    int step = e->step, repeats = agar_get(t, AP_REPEATS, step), chance = agar_get(t, AP_PROBABILITY, step);
    if (e->done > repeats && repeats != AGAR_ENDLESS) { e->active = false; return; }  // turned down since then
    if (!e->done || chance <= 0 || c->chance[e->track][mod64(e->at + e->done * 3, 16)] >= chance / 8.f) {
        // With Choke, pulses and repeats go through Style together. With Tail, every pulse starts it over.
        sound n[AGAR_POOL];
        int slot = agar_slot(t, step), count = sounds(t, step, e->round, e->done, t->v[AP_TAIL] ? (uint32_t)e->done : c->walk[e->track]++, e->start + e->next - e->began, e->next - e->began, e->tied, n);
        for (int i = 0; i < count; i++) {
            const agar_note *q = &t->lock_notes[slot][n[i].from];
            bool own = agar_own(t, step), lasts = own && (q->steps > 1 || e->tied > 0);
            track_note(c, o, e->track, n[i].pitch, n[i].velocity, e->next, n[i].length, own || e->tied > 0 ? &(agar_voice){.slot = (int8_t)(lasts ? slot : -1), .drawn = q->pitch, .began = e->began, .tied = (float)e->tied, .round = e->round, .curve = own && t->mpe ? q->curve : 0} : NULL);
        }
    }
    if (++e->done > repeats && repeats != AGAR_ENDLESS) { e->active = false; return; }
    e->next += e->gap;
    e->gap = next_gap(t, step, e->gap);
}

// A long note keeps to its drawing while it sounds: it ends when it is taken away, made shorter or muted.
static void follow(agar_core *c) {
    for (int i = 0; i < c->voice_count; i++) {
        agar_voice *v = &c->voices[i];
        if (isinf(v->off)) continue;
        if (v->slot < 0 && v->tied > 0 && c->song.p.t[v->track].mute) v->off = fmin(v->off, c->clock);
        if (v->slot < 0) continue;
        const agar_track *t = in_round(c, v->track, v->round);
        int n = t->v[AP_STEPS], step = v->slot < n ? (v->slot + t->v[AP_ROTATE]) % n : v->slot, steps = 0;
        if (!t->mute && agar_hit(t, step) && agar_own(t, step))
            for (int k = 0; k < t->lock_note_count[v->slot]; k++) if (t->lock_notes[v->slot][k].pitch == v->drawn) steps = t->lock_notes[v->slot][k].steps;
        double one = agar_get(t, AP_SUSTAIN, step) / 100. * AGAR_DIVISIONS[t->v[AP_DIVISION]] * agar_random_length(t, step, v->round);
        v->off = steps ? fmax(v->began + lasting(t, one, steps, v->tied), v->on + one) - JUST_BEFORE : fmin(v->off, c->clock);
    }
}

// What one pass through a track's steps plays, if Probability leaves nothing out.
int agar_pass(const agar_track *t, double start, int walk, bool fill, bool repeats, agar_heard *out, int max) {
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int n = t->v[AP_STEPS], count = 0;
    bool tail = t->v[AP_TAIL];
    int64_t round = agar_round(t, start), pass = agar_pass_number(t, start);
    for (int place = 0; place < n; place++) {
        int step = agar_step_at(t, place, pass);
        if (!agar_hit(t, step)) continue;
        double at = shoved(t, step, place, place * len), next = INFINITY, gap = AGAR_DIVISIONS[agar_get(t, AP_TIME, step)], since = 0;
        bool rests = !agar_due(t, step, round, fill);
        double tied = agar_held(t, start + place * len, fill);
        for (int i = 1; i <= n && isinf(next); i++) {
            int then = agar_step_at(t, (place + i) % n, pass + (place + i) / n);
            if (agar_hit(t, then) && agar_due(t, then, round + (place + i) / n, fill)) next = shoved(t, then, (place + i) % n, (place + i) * len);
        }
        if (isinf(next)) next = (place + n) * len;  // nothing in the next pass: far enough, or endless repeats would never end here
        int times = rests ? 0 : agar_get(t, AP_REPEATS, step);
        for (int done = 0; done <= times || times == AGAR_ENDLESS; done++) {
            if (done && (tail ? since >= n * len : at + since > next - TOGETHER)) break;  // cut off by the next pulse
            sound now[AGAR_POOL];
            int k = tail ? done : rests ? walk : walk++, m = 0;
            if ((!done || repeats) && count < max) m = sounds(t, step, round, done, k < 0 ? 0 : (uint32_t)k, start + place * len + since, since, tied, now);
            for (int i = 0; i < m && count < max; i++)
                out[count++] = (agar_heard){(uint8_t)step, (uint8_t)(done < 255 ? done : 255), (uint8_t)now[i].from, (uint8_t)now[i].pitch, (uint8_t)clamp(now[i].velocity, 1, 127), k, (float)(at + since), (float)now[i].length, (uint8_t)place, rests};
            since += gap;
            gap = next_gap(t, step, gap);
        }
    }
    return count;
}

// The roll shows what this pass plays, so it has to know where Style was when the pass began.
static void new_pass(agar_core *c, int track, const spot *p) {
    const agar_track *t = in_round(c, track, p->round);
    agar_heard h[AGAR_STEPS * AGAR_POOL];
    double start = p->start - p->place * AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int before = 0, count = p->place ? agar_pass(t, start, 0, atomic_load(&c->fill), false, h, AGAR_STEPS * AGAR_POOL) : 0;
    for (int i = count - 1; i >= 0; i--) if (h[i].place >= p->place) before = h[i].k;
    atomic_store(&c->pass_start[track], start);
    atomic_store(&c->pass_walk[track], (int)c->walk[track] - before);
    c->pass_known[track] = p->place != 0;
}

// agar_held, for what is really coming: the next round can have settings of its own.
static double held(agar_core *c, int track, const spot *p) {
    spot q = *p;
    double until = p->start;
    for (int i = 0; i < 2 * c->song.p.t[track].v[AP_STEPS]; i++) {  // there and back with Ping-pong
        q = spot_after(c, track, q.start);
        const agar_track *t = in_round(c, track, q.round);
        if (!agar_tied(t, q.step) || !agar_due(t, q.step, q.round, atomic_load(&c->fill))) break;
        until = q.start;
    }
    return until - p->start;
}

static void pulse(agar_core *c, sink *o, int track, const spot *p, double at) {
    const agar_track *t = in_round(c, track, p->round);
    agar_echo *e = NULL, *oldest = NULL;
    int endless = 0;
    for (int i = 0; i < AGAR_ECHOES; i++) {
        agar_echo *q = &c->echoes[i];
        if (q->active && q->track == track) {
            if (!t->v[AP_TAIL]) q->active = false;  // choke
            else if (agar_get(in_round(c, track, q->round), AP_REPEATS, q->step) == AGAR_ENDLESS) { endless++; if (!oldest || q->began < oldest->began) oldest = q; }
        }
        if (!q->active) { if (!e || e->active) e = q; }
        else if (!e || (e->active && q->next < e->next)) e = q;
    }
    if (endless >= ENDLESS_AT_ONCE) e = oldest;
    *e = (agar_echo){.active = true, .track = (uint8_t)track, .step = (uint8_t)p->step, .round = p->round, .at = p->count, .start = p->start, .tied = held(c, track, p), .began = at, .next = at,
                     .gap = AGAR_DIVISIONS[agar_get(t, AP_TIME, p->step)]};
    echo_play(c, o, e);
    atomic_store(&c->hit_ms[track], atomic_load(&c->now_ms) | 1);
}

// ---------------------------------------------------------------- one block of audio

static void publish(agar_core *c) {
    agar_answer_sync(c);
    atomic_fetch_add(&c->published_seq, 1);
    memcpy(&c->published, &c->song, sizeof c->song);
    atomic_fetch_add(&c->published_seq, 1);
    c->dirty = false;
}

void agar_init(agar_core *c) {
    memset(c, 0, sizeof *c);
    atomic_store(&c->library, calloc(1, sizeof(agar_library)));  // zeros take no memory until something is written
    atomic_store(&c->incoming_library, NULL);
    c->lost_sheet = -1;
    c->edits = 1;
    c->count_until = -INFINITY;
    agar_song_reset(&c->song);
    atomic_store(&c->tempo_x100, 12000);
    for (int i = 0; i < AGAR_TRACKS; i++) atomic_store(&c->at_step[i], -1);
    memset(c->voice_at, -1, sizeof c->voice_at);
    for (int i = 0; i < 17; i++) c->rec.now[i] = AGAR_NEUTRAL;
    memset(c->live_note, -1, sizeof c->live_note);
    c->rng = 0x9E3779B9u;
    for (int i = 0; i < AGAR_TRACKS; i++) for (int k = 0; k < 16; k++) c->chance[i][k] = (float)(dice(c) >> 8) / 16777216.f;
    publish(c);
}

void agar_free(agar_core *c) {
    free(atomic_exchange(&c->library, NULL));
    free(atomic_exchange(&c->incoming_library, NULL));
}

static int phase_of(uint32_t v) {  // a knob or a note that is held is one change, from its start to its end
    static const int KNOB[4] = {ANSWER_ON, ANSWER_START, ANSWER_END, ANSWER_ON};
    if (v >> 31) return KNOB[v >> 17 & 3];
    if (v >> 30) return (v >> 16 & 0xFF) == AGAR_DO_SHAPE ? ANSWER_SLIDE : ANSWER_WHOLE;
    if (v >> 29) { int command = v >> 25 & 15; return command == AGAR_ROLL_START ? ANSWER_START : command == AGAR_ROLL_MOVE || command == AGAR_ROLL_LONG || command == AGAR_ROLL_LOUD ? ANSWER_ON : command == AGAR_ROLL_END || command == AGAR_ROLL_CANCEL ? ANSWER_END : ANSWER_WHOLE; }
    return v >> 28 ? KNOB[v >> 26 & 3] : ANSWER_WHOLE;
}

static void take(agar_core *c, sink *o, uint32_t v) {
    int phase = phase_of(v);
    if (phase == ANSWER_ON && !c->in_run) phase = ANSWER_WHOLE;
    agar_answer_before(c, phase);
    agar_cycle_in(&c->song, c->song.cycle);
    if (v >> 31) agar_pages_knob(c, v >> 16 & 1, v >> 17 & 3, (int16_t)(v & 0xFFFF));
    else if (v >> 30) agar_pages_do(c, v >> 16 & 0xFF, (int16_t)(v & 0xFFFF));
    else if (v >> 29) agar_roll_do(c, v);
    else if (v >> 28) agar_pages_turn(c, v >> 20 & 63, v >> 26 & 3, (int16_t)(v & 0xFFFF));
    else agar_pages_key(c, v & 0x7F, v & 0x100);
    agar_cycle_out(&c->song);
    if (c->song.cycle >= c->song.p.t[c->song.cur].v[AP_CYCLES]) c->song.cycle = -1;  // another track, or fewer rounds
    agar_answer_after(c, phase);
    c->edits++;
    if (c->live) play_live(c, o);
}

// ---------------------------------------------------------------- counting in

static void start_count(agar_core *c, double pos) {
    int bars = c->song.count_in;
    c->count_asked = false;
    c->counting = bars > 0;
    c->song.count = 0;
    c->count_until = !bars ? -INFINITY : pos < 0 ? 0 : ceil((pos + 16 * bars - 4) / 16 - 1e-6) * 16;  // on a bar, and never much less than asked for
    c->click_at = ceil(pos / 4 - 1e-6) * 4;
}

static void count_beat(agar_core *c, sink *o, double at) {
    agar_song *s = &c->song;
    const agar_track *t = &s->p.t[s->cur];
    s->count = (int)lround((c->count_until - c->click_at) / 4);
    c->dirty = true;
    if (s->count <= 0) {
        s->count = 0;
        c->counting = false;
        snprintf(s->title, sizeof s->title, "Recording, track %d", s->cur + 1);
        snprintf(s->detail, sizeof s->detail, "%s", "Undo takes back one round of the track at a time");
        return;
    }
    snprintf(s->title, sizeof s->title, "Recording in %d", s->count);
    snprintf(s->detail, sizeof s->detail, "%s", "The Tempo key says how long it counts");
    if (s->click) track_note(c, o, s->cur, agar_home(t) + (s->count % 4 ? 12 : 24), s->count % 4 ? 75 : 110, at, .5, NULL);
    c->click_at += 4;
}

void agar_render(agar_core *c, uint32_t frames, double sr, double tempo, double beat, bool playing,
                 agar_emit emit, void *ctx) {
    if (!frames) return;
    if (!(sr > 0)) sr = 48000;
    if (!(tempo > 0) || tempo > 2000) tempo = 120;
    if (!isfinite(beat)) { beat = 0; playing = false; }
    double per_frame = tempo * 4 / 60 / sr;
    sink o = {emit, ctx, c->clock, per_frame, frames, &c->from};
    c->from = -1;
    int has = atomic_load(&c->plays), pads = atomic_load(&c->pads);
    if (c->song.plays != has || c->song.pads != pads) { c->song.plays = has; c->song.pads = pads; c->dirty = true; }
    atomic_fetch_add(&c->blocks, 1);
    atomic_store(&c->tempo_x100, (uint32_t)(tempo * 100 + .5));
    atomic_store(&c->host_playing, playing);
    atomic_store(&c->now_ms, (uint32_t)(c->now * 1000));

    // A song that is being opened.
    int ready = 1;
    if (atomic_compare_exchange_strong(&c->incoming_state, &ready, 2)) {
        all_off(c, &o, true);
        hush_instrument(c, &o);
        memset(c->rec.take, 0, sizeof c->rec.take);
        memcpy(&c->song, &c->incoming, sizeof c->song);
        atomic_fetch_add(&c->curves_freed, 1);
        memcpy(c->curves, c->incoming_curves, sizeof c->curves);
        atomic_store(&c->incoming_library, atomic_exchange(&c->library, atomic_load(&c->incoming_library)));  // the old one is freed by the next agar_restore
        atomic_fetch_add(&c->curves_freed, 1);
        atomic_store(&c->incoming_state, 0);
        atomic_store(&c->fill, 0);
        memset(c->live_note, -1, sizeof c->live_note);
        agar_pages_loaded(c);
    }

    // The host's play button starts and stops us. The Play key can do the same without it.
    bool was_running = atomic_load(&c->running);
    c->rec_ready = was_running && !(playing != c->was_playing);  // a key pressed right now: by last block's place in the song
    c->rec_pos = playing ? beat * 4 : c->free_pos;
    if (playing != c->was_playing) atomic_store(&c->running, playing);
    uint32_t v;
    while (agar_ring_pop(&c->from_link, &v)) take(c, &o, v);
    while (agar_ring_pop(&c->from_screen, &v)) take(c, &o, v);
    while (agar_ring_pop(&c->from_host, &v)) take(c, &o, v);
    if (atomic_exchange(&c->let_go, 0)) {
        for (uint32_t k = 0; k < AGAR_KEYS; k++) if (atomic_load(&c->down[k])) take(c, &o, k);
        agar_practice_stop(c);
    }
    agar_pages_tick(c);
    if (c->song.cycle >= c->song.p.t[c->song.cur].v[AP_CYCLES]) c->song.cycle = -1;  // a key that was held chose another track
    if (c->practice.hush) end_taught(c, &o);
    bool running = atomic_load(&c->running);

    double pos = playing ? beat * 4 : c->free_pos;
    if (running && !was_running && !playing) pos = c->song.recording ? -16. * c->song.count_in : 0;  // on our own there is room to count
    c->rec_pos = pos;
    c->rec_ready = running;
    if (c->rec.hush) hush_instrument(c, &o);
    double pos_end = pos + frames * per_frame, clock_end = c->clock + frames * per_frame;
    bool jumped = false;
    if (was_running && !running) { all_off(c, &o, false); agar_rec_end_all(c, c->clock); }
    if (running && (!was_running || playing != c->was_playing || fabs(pos - c->expected) > .5)) {  // started or jumped
        for (int i = 0; i < AGAR_ECHOES; i++) c->echoes[i].active = false;
        for (int i = 0; i < AGAR_TRACKS; i++) { c->last[i] = (playing ? pos : fmax(pos, 0)) - JUST_BEFORE; c->walk[i] = 0; }
        for (int i = 0; i < c->voice_count; i++) {  // a long note belongs to the place we left
            agar_voice *v = &c->voices[i];
            if ((v->slot < 0 && !(v->tied > 0)) || isinf(v->off)) continue;
            v->off = c->clock;
            v->slot = -1;
        }
        agar_rec_end_all(c, c->clock);  // what was held is drawn as long as it was until now
        jumped = true;
    }
    if (c->panic) {  // every note, on every channel, also ones we never started
        all_off(c, &o, true);
        for (int ch = 0; ch < 16; ch++) emit(ctx, 0, AGAR_CABLE_NOTES, (const uint8_t[3]){(uint8_t)(0xB0 | ch), 123, 0});
        for (int ch = 0; ch < 16; ch++) emit(ctx, 0, AGAR_CABLE_MPE, (const uint8_t[3]){(uint8_t)(0xB0 | ch), 123, 0});
        c->panic = false;
    }
    c->was_playing = playing;
    c->expected = pos_end;
    c->free_pos = pos_end;

    for (int i = 0; i < AGAR_ECHOES; i++)
        if (c->echoes[i].active && c->song.p.t[c->echoes[i].track].mute) c->echoes[i].active = false;
    agar_rec_tick(c);

    if (!running || !c->song.recording) {
        if (c->counting) c->dirty = true;
        c->counting = false;
        c->song.count = 0;
        c->count_until = -INFINITY;
    } else if (c->count_asked || !was_running || (jumped && c->counting)) start_count(c, pos);

    double sheet_at = INFINITY;  // when the next pattern comes in
    if (c->song.next_sheet >= 0) {
        double wait = AGAR_WAIT[c->song.wait];
        if (c->sheet_asked) c->sheet_at = wait ? (floor(pos / wait + 1e-6) + 1) * wait : pos;
        else if (jumped && wait) c->sheet_at = ceil(pos / wait - 1e-6) * wait;
        c->sheet_asked = false;
        if (!running || !wait || c->sheet_at <= pos + 1e-6) {
            agar_answer_before(c, ANSWER_WHOLE);
            agar_sheet_go(c);
            agar_answer_after(c, ANSWER_WHOLE);
            for (int i = 0; i < AGAR_ECHOES; i++) c->echoes[i].active = false;
            for (int i = 0; i < AGAR_TRACKS; i++) c->pass_known[i] = false;
            jumped = running;  // where each track is now has to be found again
        } else sheet_at = c->sheet_at - JUST_BEFORE;
    }
    follow(c);
    follow_curves(c, &o);

    if (c->preview_count) {  // a key on the Pitch page, while nothing plays
        bool has[128] = {false};
        for (int i = 0; i < c->preview_count; i++) {
            int n = c->preview[i];
            while (n > 127) n -= 12;
            while (n < 0) n += 12;
            if (!has[n]) track_note(c, &o, c->song.cur, n, 95, c->clock, .4 * tempo / 15, NULL);  // two of them can end up the same
            has[n] = true;
        }
        c->preview_count = 0;
    }

    // Everything that happens in this block, in order: endings first, then pulses, then repeats.
    spot next[AGAR_TRACKS];
    for (int i = 0; running && i < AGAR_TRACKS; i++) next[i] = upcoming(c, i, c->last[i], pos);
    for (int i = 0; jumped && i < AGAR_TRACKS; i++) new_pass(c, i, &next[i]);
    int heard = 0;
    double earliest = c->clock;  // nothing of a new pattern sounds before it is there
    for (int guard = 0; guard < 4096; guard++) {
        double best = clock_end;
        int kind = 0, which = 0;
        for (int i = 0; i < c->voice_count; i++)
            if (c->voices[i].off < best) { best = c->voices[i].off; kind = 1; which = i; }
        if (c->clock + (sheet_at - pos) < best) { best = fmax(c->clock + (sheet_at - pos), c->clock); kind = 6; }
        if (c->counting && c->clock + (c->click_at - pos) < best) { best = fmax(c->clock + (c->click_at - pos), c->clock); kind = 7; }
        for (int i = 0; running && i < AGAR_TRACKS; i++) {
            double at = fmax(earliest, c->clock + (next[i].time - pos));
            if (at < best) { best = at; kind = 2; which = i; }
        }
        for (int i = 0; i < AGAR_ECHOES; i++)
            if (c->echoes[i].active && c->echoes[i].next < best) { best = c->echoes[i].next; kind = 3; which = i; }
        if (heard < c->rec.in_count && c->clock + c->rec.in[heard].frame * per_frame < best) { best = c->clock + c->rec.in[heard].frame * per_frame; kind = 5; }
        if (agar_practice_next(c) < best) { best = fmax(agar_practice_next(c), c->clock); kind = 4; }
        if (!kind) break;
        if (kind == 5) {
            hear_instrument(c, &o, c->rec.in[heard++].b, best);
        } else if (kind == 4) {
            agar_cue q;
            while (agar_practice_cue(c, best, &q)) play_taught(c, &o, &q, best);
        } else if (kind == 7) {
            count_beat(c, &o, best);
        } else if (kind == 6) {
            agar_answer_before(c, ANSWER_WHOLE);
            agar_sheet_go(c);
            agar_answer_after(c, ANSWER_WHOLE);
            for (int i = 0; i < AGAR_ECHOES; i++) c->echoes[i].active = false;
            for (int i = 0; i < c->voice_count; i++) {  // a long drawn note belongs to the old pattern
                agar_voice *v = &c->voices[i];
                if ((v->slot < 0 && !(v->tied > 0)) || isinf(v->off)) continue;
                v->off = best;
                v->slot = -1;
            }
            for (int i = 0; i < AGAR_TRACKS; i++) {
                c->walk[i] = 0;
                c->last[i] = sheet_at;
                next[i] = upcoming(c, i, sheet_at, sheet_at);
                new_pass(c, i, &next[i]);
            }
            earliest = best;
            sheet_at = INFINITY;
        } else if (kind == 1) {
            voice_end(c, &o, which, best);
        } else if (kind == 2) {
            spot *p = &next[which];
            bool hit = plays(c, which, p);
            if (!p->place || (hit && !c->pass_known[which])) new_pass(c, which, p);
            if (hit) pulse(c, &o, which, p, best);
            earliest = best;  // steps with a Timing of their own can come so early that they would overtake this one
            float *used = &c->chance[which][mod64(p->count, 16)];
            if (dice(c) % 1000 < CHANCE_DRIFT * 1000) *used = (float)(dice(c) >> 8) / 16777216.f;
            c->last[which] = p->start;
            *p = spot_after(c, which, p->start);
        } else {
            agar_echo *e = &c->echoes[which];
            // A repeat that lands on the next pulse gives way to it.
            const spot *p = &next[e->track];
            if (running && !in_round(c, e->track, p->round)->v[AP_TAIL] && fabs(c->clock + (p->time - pos) - best) < TOGETHER && plays(c, e->track, p)) e->active = false;
            else echo_play(c, &o, e);
        }
    }

    while (heard < c->rec.in_count) hear_instrument(c, &o, c->rec.in[heard++].b, clock_end);
    c->rec.in_count = 0;

    for (int i = 0; i < AGAR_TRACKS; i++) {
        int step = -1, round = -1;
        if (running && (playing || pos_end >= 0)) {  // the step we are in now: the one before the next
            const agar_track *t = in_round(c, i, agar_round(&c->song.p.t[i], pos_end));
            double loop = AGAR_LENGTHS[t->v[AP_LENGTH]], x = pos_end;
            int64_t pass = agar_pass_number(t, pos_end);
            if (!isinf(loop)) x -= floor(x / loop) * loop;
            step = agar_step_at(t, (int)mod64((int64_t)floor(x / AGAR_DIVISIONS[t->v[AP_DIVISION]] + 1e-9), t->v[AP_STEPS]), pass);
            round = (int)mod64(agar_round(t, pos_end), t->v[AP_CYCLES]);
            atomic_store(&c->backwards[i], agar_backwards(t, pass));
        }
        atomic_store(&c->at_step[i], step);
        atomic_store(&c->at_round[i], round);
    }
    atomic_store(&c->place, pos_end);
    c->clock = clock_end;
    c->now += frames / sr;
    if (c->dirty) publish(c);

    // Lights that travel through the host: a few per block, so no block gets crowded.
    for (int i = 0; i < 48 && agar_ring_pop(&c->to_grid, &v); i++) {
        uint8_t b[3] = {(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
        emit(ctx, 0, AGAR_CABLE_GRID, b);
    }
}

void agar_silence(agar_core *c, agar_emit emit, void *ctx) {
    sink o = {emit, ctx, c->clock, 1, 1, &c->from};
    c->from = -1;
    all_off(c, &o, true);
}

// ---------------------------------------------------------------- for the other threads

void agar_read(agar_core *c, agar_song *out) {
    for (;;) {
        uint32_t a = atomic_load(&c->published_seq);
        if (a & 1) continue;
        memcpy(out, &c->published, sizeof *out);
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load(&c->published_seq) == a) return;
    }
}

void agar_look(agar_core *c, agar_song *out) {
    agar_read(c, out);
    for (int i = 0; out->cycle >= 0 && i < AGAR_TRACKS; i++) agar_as_round(&out->p.t[i], out->cycle);
}

int agar_store(agar_core *c, char *out, int size) {
    agar_song *s = malloc(sizeof *s);
    if (!s) return -1;
    int n = -1;
    for (int again = 0; again < 100; again++) {  // until no curves were cleared away meanwhile
        bool waits = atomic_load(&c->incoming_state) == 1;  // opened, but not played yet
        uint32_t before = atomic_load(&c->curves_freed);
        if (waits) memcpy(s, &c->incoming, sizeof *s); else agar_read(c, s);
        n = agar_save_all(s, waits ? c->incoming_curves : c->curves, atomic_load(waits ? &c->incoming_library : &c->library), out, size);
        if (waits || (!(before & 1) && atomic_load(&c->curves_freed) == before)) break;
    }
    free(s);
    return n;
}

static bool restore(agar_core *c, const char *text, int length, bool sounds) {
    agar_song *s = calloc(1, sizeof *s);
    if (!s) return false;
    agar_curve *curves = calloc(AGAR_CURVES, sizeof *curves);
    agar_library *others = calloc(1, sizeof *others);
    bool ok = curves && others && agar_load_all(s, curves, others, text, length);
    for (int k = -1; ok && sounds && k < AGAR_SHEETS; k++) if (k < 0 || s->full[k / 16] >> k % 16 & 1) agar_first_sounds(k < 0 ? &s->p : &others->p[k]);
    if (ok) {
        // Take it back if it hasn't been picked up, wait if it is being copied right now.
        int was = 1;
        while (!atomic_compare_exchange_weak(&c->incoming_state, &was, 3) && was != 0) was = 1;
        memcpy(&c->incoming, s, sizeof *s);
        memcpy(c->incoming_curves, curves, sizeof c->incoming_curves);
        free(atomic_exchange(&c->incoming_library, others));
        others = NULL;
        atomic_store(&c->incoming_state, 1);
    }
    free(others);
    free(curves);
    free(s);
    return ok;
}
bool agar_restore(agar_core *c, const char *text, int length) { return restore(c, text, length, false); }
bool agar_restore_sounding(agar_core *c, const char *text, int length) { return restore(c, text, length, true); }
