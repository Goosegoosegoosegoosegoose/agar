// Turns tracks into notes. Every step is worked out from the host's position, so starting in the middle, looping and
// jumping need no special care. Time is counted in 16ths.
#include "agar.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// How far a full turn goes. The manual gives no numbers for these: tune by ear.
#define PACE_PER_STEP .04      // each repeat's gap grows or shrinks by this part
#define RAMP_PER_STEP 5        // velocity change per repeat
#define ACCENT_PER_STEP 4      // velocity at the top of the groove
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
static double shoved(const agar_track *t, int step, double start) {
    bool moves = step >> t->v[AP_TIMING_SPREAD] & 1 || t->locked[agar_slot(t, step)] >> AL_TIMING & 1;
    return start + (moves ? agar_get(t, AP_TIMING, step) * TIMING_PER_STEP * AGAR_DIVISIONS[t->v[AP_DIVISION]] : 0) + t->v[AP_DELAY] * DELAY_PER_STEP;
}

typedef struct { double start, time; int64_t count; int step; } spot;

// The first step that starts after `last`.
static spot spot_after(const agar_track *t, double last) {
    double loop = AGAR_LENGTHS[t->v[AP_LENGTH]], len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int n = t->v[AP_STEPS];
    spot p;
    if (isinf(loop)) {
        p.count = (int64_t)floor(last / len + 1e-6) + 1;
        p.start = (double)p.count * len;
        p.step = (int)mod64(p.count, n);
    } else {
        int64_t per_loop = (int64_t)ceil(loop / len - 1e-6), turn = (int64_t)floor(last / loop + 1e-9);
        if (per_loop < 1) per_loop = 1;
        int64_t k = (int64_t)floor((last - (double)turn * loop) / len + 1e-6) + 1;
        if (k < 0) k = 0;
        if (k >= per_loop) { turn++; k = 0; }
        p.start = (double)turn * loop + (double)k * len;
        p.step = (int)(k % n);
        p.count = turn * per_loop + k;
    }
    p.time = shoved(t, p.step, p.start);
    return p;
}

// The next step that can still be heard. A track that runs early has steps in the past when the song starts.
static spot upcoming(const agar_track *t, double last, double pos) {
    double half = AGAR_DIVISIONS[t->v[AP_DIVISION]] / 2;
    spot p = spot_after(t, last);
    for (int i = 0; i < 64 && p.time < pos - half; i++) p = spot_after(t, p.start);
    return p;
}

static bool plays(agar_core *c, int track, const spot *p) {
    const agar_track *t = &c->song.p.t[track];
    if (t->mute || !agar_hit(t, p->step)) return false;
    int chance = agar_get(t, AP_PROBABILITY, p->step);
    return c->chance[track][mod64(p->count, 16)] >= abs(chance) / (chance > 0 ? 8.f : 7.f);
}

// ---------------------------------------------------------------- notes going out

typedef struct { agar_emit emit; void *ctx; double start, per_frame; uint32_t frames; } sink;

static void send_note(sink *o, double at, int channel, int note, int velocity) {
    double f = (at - o->start) / o->per_frame + 1e-3;
    uint32_t frame = f <= 0 ? 0 : f >= o->frames ? o->frames - 1 : (uint32_t)f;
    uint8_t b[3] = {(uint8_t)((velocity ? 0x90 : 0x80) | channel), (uint8_t)note, (uint8_t)velocity};
    o->emit(o->ctx, frame, AGAR_CABLE_NOTES, b);
}

static void voice_end(agar_core *c, sink *o, int i, double at) {
    agar_voice v = c->voices[i];
    send_note(o, at, v.channel, v.note, 0);
    c->voice_at[v.channel][v.note] = -1;
    atomic_fetch_and(&c->sounding[v.note], (uint16_t)~(1u << v.track));
    if (i != --c->voice_count) {
        c->voices[i] = c->voices[c->voice_count];
        c->voice_at[c->voices[i].channel][c->voices[i].note] = (int16_t)i;
    }
}

// drawing: the long note of a step this comes from, or NULL.
static void voice_start(agar_core *c, sink *o, int track, int channel, int note, int velocity, double at, double length, const agar_voice *drawing) {
    agar_voice v = drawing ? *drawing : (agar_voice){.slot = -1};
    int i = c->voice_at[channel][note];
    if (i >= 0) {
        if (isinf(c->voices[i].off)) length = INFINITY;  // a finger is still on it
        if (at - c->voices[i].on < TOGETHER) {  // the same note twice at once: play it once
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
    c->voice_at[channel][note] = (int16_t)c->voice_count;
    v.channel = (uint8_t)channel; v.note = (uint8_t)note; v.track = (uint8_t)track; v.on = at; v.off = off;
    c->voices[c->voice_count++] = v;
    atomic_fetch_or(&c->sounding[note], (uint16_t)(1u << track));
    atomic_fetch_add(&c->notes, 1);
    send_note(o, at, channel, note, velocity);
}

static void track_note(agar_core *c, sink *o, int track, int note, int velocity, double at, double length, const agar_voice *drawing) {
    const agar_track *t = &c->song.p.t[track];
    while (note > 127) note -= 12;
    while (note < 0) note += 12;
    unsigned channels = t->more_channels | 1u << (t->v[AP_CHANNEL] - 1);
    for (int ch = 0; ch < 16; ch++)
        if (channels >> ch & 1) voice_start(c, o, track, ch, note, clamp(velocity, 1, 127), at, length, drawing);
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

// The Keys page: a note lasts as long as its key is down.
static void let_go(agar_core *c, sink *o, int key) {
    int note = c->live_note[key];
    if (note < 0) return;
    unsigned channels = c->live_channels[key];
    c->live_note[key] = -1;
    for (int k = 0; k < AGAR_KEYS; k++) if (c->live_note[k] == note) channels &= ~(unsigned)c->live_channels[k];  // held somewhere else too
    for (int ch = 0; ch < 16; ch++) {
        int i = c->voice_at[ch][note];
        if (!(channels >> ch & 1) || i < 0 || !isinf(c->voices[i].off)) continue;
        if (c->clock - c->voices[i].on < SHORTEST) c->voices[i].off = c->voices[i].on + SHORTEST;  // pressed and let go in one block
        else voice_end(c, o, i, c->clock);
    }
}

static void play_live(agar_core *c, sink *o) {
    int key = abs(c->live) - 1, track = c->song.cur;
    bool on = c->live > 0;
    c->live = 0;
    let_go(c, o, key);
    if (!on) return;
    const agar_track *t = &c->song.p.t[track];
    unsigned channels = t->more_channels | 1u << (t->v[AP_CHANNEL] - 1);
    c->live_note[key] = (int8_t)c->live_new;
    c->live_channels[key] = (uint16_t)channels;
    for (int ch = 0; ch < 16; ch++)
        if (channels >> ch & 1) voice_start(c, o, track, ch, c->live_new, agar_get(t, AP_VELOCITY, -1), c->clock, INFINITY, NULL);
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

// What a pulse plays (done = 0) or one of its repeats. k: how often the track has played, for Style. x: the place in the
// song, for Phrase and Groove. since: the time since the pulse.
static int sounds(const agar_track *t, int step, int done, uint32_t k, double x, double since, sound out[AGAR_POOL]) {
    int n[AGAR_POOL], count = voiced(t, step, k, n);
    x += 1e-6;  // a note on the edge between two parts of a shape belongs to the new one, however x was rounded
    double phrase = x / (16 * (1 << t->v[AP_PHRASE_LENGTH])), groove = x / (16 * (1 << t->v[AP_GROOVE_LENGTH]));
    int move = (int)lround(agar_get(t, AP_RANGE, step) * agar_phrase(t->v[AP_PHRASE], phrase - floor(phrase)));
    double accent = agar_get(t, AP_ACCENT, step) * ACCENT_PER_STEP * agar_groove(t->v[AP_GROOVE], groove - floor(groove));
    double one = agar_get(t, AP_SUSTAIN, step) / 100. * AGAR_DIVISIONS[t->v[AP_DIVISION]];
    const agar_note *own = agar_own(t, step) ? t->lock_notes[agar_slot(t, step)] : NULL;
    for (int i = 0; i < count; i++) {
        int from = n[i] & (AGAR_POOL - 1), pitch = n[i] >> 3;
        agar_note as = own ? own[from] : (agar_note){.steps = 1};
        if (move) pitch = agar_shift(pitch, move, agar_scale(t));
        while (pitch > 127) pitch -= 12;
        while (pitch < 0) pitch += 12;
        out[i].pitch = pitch;
        out[i].from = from;
        out[i].velocity = clamp(agar_get(t, AP_VELOCITY, step) + as.louder + (int)lround(accent), 1, 127) + agar_get(t, AP_RAMP, step) * RAMP_PER_STEP * done;
        out[i].length = fmax(one * as.steps - since, one);  // the repeats of a long note end where it ends
    }
    return count;
}

static double next_gap(const agar_track *t, int step, double gap) { return fmin(fmax(.1, gap * (1 + agar_get(t, AP_PACE, step) * PACE_PER_STEP)), 256); }

static void echo_play(agar_core *c, sink *o, agar_echo *e) {
    const agar_track *t = &c->song.p.t[e->track];
    int step = e->step, repeats = agar_get(t, AP_REPEATS, step), chance = agar_get(t, AP_PROBABILITY, step);
    if (e->done > repeats && repeats != AGAR_ENDLESS) { e->active = false; return; }  // turned down since then
    if (!e->done || chance <= 0 || c->chance[e->track][mod64(e->at + e->done * 3, 16)] >= chance / 8.f) {
        // With Choke, pulses and repeats go through Style together. With Tail, every pulse starts it over.
        sound n[AGAR_POOL];
        int slot = agar_slot(t, step), count = sounds(t, step, e->done, t->v[AP_TAIL] ? (uint32_t)e->done : c->walk[e->track]++, e->start + e->next - e->began, e->next - e->began, n);
        for (int i = 0; i < count; i++) {
            const agar_note *q = &t->lock_notes[slot][n[i].from];
            bool lasts = agar_own(t, step) && q->steps > 1;
            track_note(c, o, e->track, n[i].pitch, n[i].velocity, e->next, n[i].length, lasts ? &(agar_voice){.slot = (int8_t)slot, .drawn = q->pitch, .began = e->began} : NULL);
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
        if (v->slot < 0 || isinf(v->off)) continue;
        const agar_track *t = &c->song.p.t[v->track];
        int n = t->v[AP_STEPS], step = v->slot < n ? (v->slot + t->v[AP_ROTATE]) % n : v->slot, steps = 0;
        if (!t->mute && agar_hit(t, step) && agar_own(t, step))
            for (int k = 0; k < t->lock_note_count[v->slot]; k++) if (t->lock_notes[v->slot][k].pitch == v->drawn) steps = t->lock_notes[v->slot][k].steps;
        double one = agar_get(t, AP_SUSTAIN, step) / 100. * AGAR_DIVISIONS[t->v[AP_DIVISION]];
        v->off = steps ? fmax(v->began + one * steps, v->on + one) - JUST_BEFORE : fmin(v->off, c->clock);
    }
}

// What one pass through a track's steps plays, if Probability leaves nothing out.
int agar_pass(const agar_track *t, double start, int walk, bool repeats, agar_heard *out, int max) {
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int n = t->v[AP_STEPS], count = 0;
    bool tail = t->v[AP_TAIL];
    for (int step = 0; step < n; step++) {
        if (!agar_hit(t, step)) continue;
        double at = shoved(t, step, step * len), next = INFINITY, gap = AGAR_DIVISIONS[agar_get(t, AP_TIME, step)], since = 0;
        for (int i = 1; i <= n && isinf(next); i++) if (agar_hit(t, (step + i) % n)) next = shoved(t, (step + i) % n, (step + i) * len);
        int times = agar_get(t, AP_REPEATS, step);
        for (int done = 0; done <= times || times == AGAR_ENDLESS; done++) {
            if (done && (tail ? since >= n * len : at + since > next - TOGETHER)) break;  // cut off by the next pulse
            sound now[AGAR_POOL];
            int k = tail ? done : walk++, m = 0;
            if ((!done || repeats) && count < max) m = sounds(t, step, done, k < 0 ? 0 : (uint32_t)k, start + step * len + since, since, now);
            for (int i = 0; i < m && count < max; i++)
                out[count++] = (agar_heard){(uint8_t)step, (uint8_t)(done < 255 ? done : 255), (uint8_t)now[i].from, (uint8_t)now[i].pitch, (uint8_t)clamp(now[i].velocity, 1, 127), k, (float)(at + since), (float)now[i].length};
            since += gap;
            gap = next_gap(t, step, gap);
        }
    }
    return count;
}

// The roll shows what this pass plays, so it has to know where Style was when the pass began.
static void new_pass(agar_core *c, int track, const spot *p) {
    const agar_track *t = &c->song.p.t[track];
    agar_heard h[AGAR_STEPS * AGAR_POOL];
    double start = p->start - p->step * AGAR_DIVISIONS[t->v[AP_DIVISION]];
    int before = 0, count = p->step ? agar_pass(t, start, 0, false, h, AGAR_STEPS * AGAR_POOL) : 0;
    for (int i = count - 1; i >= 0; i--) if (h[i].step >= p->step) before = h[i].k;
    atomic_store(&c->pass_start[track], start);
    atomic_store(&c->pass_walk[track], (int)c->walk[track] - before);
    c->pass_known[track] = p->step != 0;
}

static void pulse(agar_core *c, sink *o, int track, const spot *p, double at) {
    const agar_track *t = &c->song.p.t[track];
    agar_echo *e = NULL, *oldest = NULL;
    int endless = 0;
    for (int i = 0; i < AGAR_ECHOES; i++) {
        agar_echo *q = &c->echoes[i];
        if (q->active && q->track == track) {
            if (!t->v[AP_TAIL]) q->active = false;  // choke
            else if (agar_get(t, AP_REPEATS, q->step) == AGAR_ENDLESS) { endless++; if (!oldest || q->began < oldest->began) oldest = q; }
        }
        if (!q->active) { if (!e || e->active) e = q; }
        else if (!e || (e->active && q->next < e->next)) e = q;
    }
    if (endless >= ENDLESS_AT_ONCE) e = oldest;
    *e = (agar_echo){.active = true, .track = (uint8_t)track, .step = (uint8_t)p->step, .at = p->count, .start = p->start, .began = at, .next = at,
                     .gap = AGAR_DIVISIONS[agar_get(t, AP_TIME, p->step)]};
    echo_play(c, o, e);
    atomic_store(&c->hit_ms[track], atomic_load(&c->now_ms) | 1);
}

// ---------------------------------------------------------------- one block of audio

static void publish(agar_core *c) {
    atomic_fetch_add(&c->published_seq, 1);
    memcpy(&c->published, &c->song, sizeof c->song);
    atomic_fetch_add(&c->published_seq, 1);
    c->dirty = false;
}

void agar_init(agar_core *c) {
    memset(c, 0, sizeof *c);
    agar_song_reset(&c->song);
    atomic_store(&c->tempo_x100, 12000);
    for (int i = 0; i < AGAR_TRACKS; i++) atomic_store(&c->at_step[i], -1);
    for (int ch = 0; ch < 16; ch++) for (int n = 0; n < 128; n++) c->voice_at[ch][n] = -1;
    memset(c->live_note, -1, sizeof c->live_note);
    c->rng = 0x9E3779B9u;
    for (int i = 0; i < AGAR_TRACKS; i++) for (int k = 0; k < 16; k++) c->chance[i][k] = (float)(dice(c) >> 8) / 16777216.f;
    publish(c);
}

static void take(agar_core *c, sink *o, uint32_t v) {
    if (v >> 31) agar_pages_knob(c, v >> 16 & 1, v >> 17 & 3, (int16_t)(v & 0xFFFF));
    else if (v >> 30) agar_pages_do(c, v >> 16 & 0xFF, (int16_t)(v & 0xFFFF));
    else if (v >> 29) agar_roll_do(c, v);
    else agar_pages_key(c, v & 0x7F, v & 0x100);
    if (c->live) play_live(c, o);
}

void agar_render(agar_core *c, uint32_t frames, double sr, double tempo, double beat, bool playing,
                 agar_emit emit, void *ctx) {
    if (!frames) return;
    if (!(sr > 0)) sr = 48000;
    if (!(tempo > 0) || tempo > 2000) tempo = 120;
    if (!isfinite(beat)) { beat = 0; playing = false; }
    double per_frame = tempo * 4 / 60 / sr;
    sink o = {emit, ctx, c->clock, per_frame, frames};
    atomic_fetch_add(&c->blocks, 1);
    atomic_store(&c->tempo_x100, (uint32_t)(tempo * 100 + .5));
    atomic_store(&c->host_playing, playing);
    atomic_store(&c->now_ms, (uint32_t)(c->now * 1000));

    // A song that is being opened.
    int ready = 1;
    if (atomic_compare_exchange_strong(&c->incoming_state, &ready, 2)) {
        memcpy(&c->song, &c->incoming, sizeof c->song);
        atomic_store(&c->incoming_state, 0);
        all_off(c, &o, true);
        memset(c->live_note, -1, sizeof c->live_note);
        agar_pages_loaded(c);
    }

    // The host's play button starts and stops us. The Play key can do the same without it.
    bool was_running = atomic_load(&c->running);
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
    if (c->practice.hush) end_taught(c, &o);
    bool running = atomic_load(&c->running);

    double pos = playing ? beat * 4 : c->free_pos;
    if (running && !was_running && !playing) pos = 0;
    double pos_end = pos + frames * per_frame, clock_end = c->clock + frames * per_frame;
    bool jumped = false;
    if (was_running && !running) all_off(c, &o, false);
    if (running && (!was_running || playing != c->was_playing || fabs(pos - c->expected) > .5)) {  // started or jumped
        for (int i = 0; i < AGAR_ECHOES; i++) c->echoes[i].active = false;
        for (int i = 0; i < AGAR_TRACKS; i++) { c->last[i] = pos - JUST_BEFORE; c->walk[i] = 0; }
        for (int i = 0; i < c->voice_count; i++) {  // a long note belongs to the place we left
            agar_voice *v = &c->voices[i];
            if (v->slot < 0 || isinf(v->off)) continue;
            v->off = c->clock;
            v->slot = -1;
        }
        jumped = true;
    }
    if (c->panic) {  // every note, on every channel, also ones we never started
        all_off(c, &o, true);
        for (int ch = 0; ch < 16; ch++) emit(ctx, 0, AGAR_CABLE_NOTES, (const uint8_t[3]){(uint8_t)(0xB0 | ch), 123, 0});
        c->panic = false;
    }
    c->was_playing = playing;
    c->expected = pos_end;
    c->free_pos = pos_end;

    for (int i = 0; i < AGAR_ECHOES; i++)
        if (c->echoes[i].active && c->song.p.t[c->echoes[i].track].mute) c->echoes[i].active = false;
    follow(c);

    if (c->preview_count) {  // a key on the Pitch page, while nothing plays
        for (int i = 0; i < c->preview_count; i++) track_note(c, &o, c->song.cur, c->preview[i], 95, c->clock, .4 * tempo / 15, NULL);
        c->preview_count = 0;
    }

    // Everything that happens in this block, in order: endings first, then pulses, then repeats.
    spot next[AGAR_TRACKS];
    for (int i = 0; running && i < AGAR_TRACKS; i++) next[i] = upcoming(&c->song.p.t[i], c->last[i], pos);
    for (int i = 0; jumped && i < AGAR_TRACKS; i++) new_pass(c, i, &next[i]);
    for (int guard = 0; guard < 4096; guard++) {
        double best = clock_end;
        int kind = 0, which = 0;
        for (int i = 0; i < c->voice_count; i++)
            if (c->voices[i].off < best) { best = c->voices[i].off; kind = 1; which = i; }
        for (int i = 0; running && i < AGAR_TRACKS; i++) {
            double at = fmax(c->clock, c->clock + (next[i].time - pos));
            if (at < best) { best = at; kind = 2; which = i; }
        }
        for (int i = 0; i < AGAR_ECHOES; i++)
            if (c->echoes[i].active && c->echoes[i].next < best) { best = c->echoes[i].next; kind = 3; which = i; }
        if (agar_practice_next(c) < best) { best = fmax(agar_practice_next(c), c->clock); kind = 4; }
        if (!kind) break;
        if (kind == 4) {
            agar_cue q;
            while (agar_practice_cue(c, best, &q)) play_taught(c, &o, &q, best);
        } else if (kind == 1) {
            voice_end(c, &o, which, best);
        } else if (kind == 2) {
            spot *p = &next[which];
            bool hit = plays(c, which, p);
            if (!p->step || (hit && !c->pass_known[which])) new_pass(c, which, p);
            if (hit) pulse(c, &o, which, p, best);
            float *used = &c->chance[which][mod64(p->count, 16)];
            if (dice(c) % 1000 < CHANCE_DRIFT * 1000) *used = (float)(dice(c) >> 8) / 16777216.f;
            c->last[which] = p->start;
            *p = spot_after(&c->song.p.t[which], p->start);
        } else {
            agar_echo *e = &c->echoes[which];
            // A repeat that lands on the next pulse gives way to it.
            const spot *p = &next[e->track];
            if (running && !c->song.p.t[e->track].v[AP_TAIL] && fabs(c->clock + (p->time - pos) - best) < TOGETHER && plays(c, e->track, p)) e->active = false;
            else echo_play(c, &o, e);
        }
    }

    for (int i = 0; i < AGAR_TRACKS; i++) {
        int step = -1;
        if (running) {  // the step we are in now: the one before the next
            const agar_track *t = &c->song.p.t[i];
            double loop = AGAR_LENGTHS[t->v[AP_LENGTH]], x = pos_end;
            if (!isinf(loop)) x -= floor(x / loop) * loop;
            step = (int)mod64((int64_t)floor(x / AGAR_DIVISIONS[t->v[AP_DIVISION]] + 1e-9), t->v[AP_STEPS]);
        }
        atomic_store(&c->at_step[i], step);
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
    sink o = {emit, ctx, c->clock, 1, 1};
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

int agar_store(agar_core *c, char *out, int size) {
    agar_song *s = malloc(sizeof *s);
    if (!s) return -1;
    if (atomic_load(&c->incoming_state) == 1) memcpy(s, &c->incoming, sizeof *s);  // opened, but not played yet
    else agar_read(c, s);
    int n = agar_save(s, out, size);
    free(s);
    return n;
}

bool agar_restore(agar_core *c, const char *text, int length) {
    agar_song *s = calloc(1, sizeof *s);
    if (!s) return false;
    bool ok = agar_load(s, text, length);
    if (ok) {
        // Take it back if it hasn't been picked up, wait if it is being copied right now.
        int was = 1;
        while (!atomic_compare_exchange_weak(&c->incoming_state, &was, 3) && was != 0) was = 1;
        memcpy(&c->incoming, s, sizeof *s);
        atomic_store(&c->incoming_state, 1);
    }
    free(s);
    return ok;
}
