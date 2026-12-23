// Recording: what an instrument (or the Petri keys) plays becomes drawn notes in Biblion, on the nearest step.
//
//   engine.c  hears the instrument, passes it on to the synth, and says when a note begins and ends
//   here      the takes: notes that are still held, or that wait until their own step has gone by. Then they are drawn
//
// With MPE on, a note also keeps its curve: how far it was bent, pressed and slid, from its start on. A curve is written
// once and never changed. Notes only know its number, so copies and Undo share it. When all numbers are taken, the ones
// that no note and no Undo needs are used again.
//
// Audio thread, except agar_curves_put and agar_curve_word, which only look.
#include "agar.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TICKS 48          // per 16th, for the times in a curve
#define FIRST_GAP .04     // a curve starts with this much between two points, in 16ths. If it gets full, it doubles
#define PASSED .03        // a step has gone by when it began this long ago

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

// ---------------------------------------------------------------- curves

static bool same(const agar_point *a, const agar_point *b) { return a->bend == b->bend && a->press == b->press && a->slide == b->slide; }

agar_point agar_curve_at(const agar_curve *q, double x) {  // x: 16ths since the note began
    double at = x * TICKS;
    int i = 0;
    if (!q->count) return AGAR_NEUTRAL;
    while (i + 1 < q->count && q->p[i + 1].at <= at) i++;
    agar_point a = q->p[i];
    if (i + 1 == q->count || at <= a.at) return a;
    const agar_point *b = &q->p[i + 1];
    double part = (at - a.at) / (b->at - a.at);
    a.bend = (uint16_t)lround(a.bend + part * (b->bend - a.bend));
    a.press = (uint8_t)lround(a.press + part * (b->press - a.press));
    a.slide = (uint8_t)lround(a.slide + part * (b->slide - a.slide));
    return a;
}

static void thin(agar_curve *q) {  // every other point goes. The first and the last stay
    int n = 1;
    for (int i = 2; i < q->count - 1; i += 2) q->p[n++] = q->p[i];
    q->p[n++] = q->p[q->count - 1];
    q->count = (uint8_t)n;
}

static void add(agar_take *k, agar_point p, double x) {
    agar_curve *q = &k->curve;
    double at = x * TICKS;
    p.at = (uint16_t)(at < 0 ? 0 : at > 65535 ? 65535 : at);
    if (!q->count) { p.at = 0; q->p[q->count++] = p; return; }
    if (same(&p, &q->p[q->count - 1])) return;
    if (p.at < q->p[q->count - 1].at + (k->gap * TICKS < 1 ? 1 : k->gap * TICKS)) return;  // too soon. It is looked at again in the next block
    if (q->count > AGAR_POINTS - 2) { thin(q); k->gap *= 2; }
    // It stood still until just now, so it must not glide here from long ago.
    double gap = k->gap * TICKS < 1 ? 1 : k->gap * TICKS;
    agar_point still = q->p[q->count - 1];
    if (p.at > still.at + 3 * gap) { still.at = (uint16_t)(p.at - gap); q->p[q->count++] = still; }
    q->p[q->count++] = p;
}

static void mark(const agar_pattern *p, uint8_t used[AGAR_CURVES]) {
    for (int i = 0; i < AGAR_TRACKS; i++)
        for (int j = 0; j < AGAR_STEPS; j++)
            for (int k = 0; k < p->t[i].lock_note_count[j]; k++) used[p->t[i].lock_notes[j][k].curve % AGAR_CURVES] = 1;
}

static int keep_curve(agar_core *c, const agar_curve *q) {  // its number, or 0 if there is no room
    if (q->count < 1 || (q->count == 1 && same(&q->p[0], &AGAR_NEUTRAL))) return 0;
    for (int again = 0; again < 2; again++) {
        for (int i = 1; i < AGAR_CURVES; i++)
            if (!c->curves[i].count) { c->curves[i] = *q; return i; }
        if (again) break;
        uint8_t used[AGAR_CURVES] = {0};
        mark(&c->song.p, used);
        mark(&c->before, used);
        mark(&c->original, used);
        for (int i = 1; i <= c->song.undos; i++) mark(&c->history[(c->history_at + AGAR_UNDO - i) % AGAR_UNDO], used);
        for (int i = 0; i < c->voice_count; i++) used[c->voices[i].curve % AGAR_CURVES] = 1;
        atomic_fetch_add(&c->curves_freed, 1);
        for (int i = 1; i < AGAR_CURVES; i++) if (!used[i]) c->curves[i].count = 0;
        atomic_fetch_add(&c->curves_freed, 1);
    }
    return 0;
}

// Saved as one word per point: 4 digits time, 4 bend, 2 pressure, 2 slide.
int agar_curve_text(const agar_curve *q, int id, char *out, int size) {
    int at = snprintf(out, (size_t)size, "curve %d %d", id, q->count);
    for (int i = 0; i < q->count && at < size; i++) at += snprintf(out + at, (size_t)(size - at), " %04x%04x%02x%02x", q->p[i].at, q->p[i].bend, q->p[i].press, q->p[i].slide);
    if (at < size) at += snprintf(out + at, (size_t)(size - at), "\n");
    return at < size ? at : -1;
}

void agar_curve_word(agar_curve *q, const char *word) {
    unsigned at, bend, press, slide;
    if (q->count >= AGAR_POINTS || strlen(word) != 12 || sscanf(word, "%4x%4x%2x%2x", &at, &bend, &press, &slide) != 4) return;
    if (bend > 16383 || press > 127 || slide > 127 || (q->count ? at <= q->p[q->count - 1].at : at != 0)) return;
    q->p[q->count++] = (agar_point){(uint16_t)at, (uint16_t)bend, (uint8_t)press, (uint8_t)slide};
}

// ---------------------------------------------------------------- takes

int agar_rec_track(const agar_core *c, int channel) {  // where this input channel goes, or -1
    const agar_song *s = &c->song;
    for (int i = 0; i < AGAR_TRACKS; i++) if (s->p.t[i].input == channel + 1) return i;
    return s->p.t[s->cur].input ? -1 : s->cur;
}

void agar_rec_note(agar_core *c, int key, int track, int pitch, int velocity, const agar_point *now, double at, int step, double due, long pass) {
    agar_take *k = NULL;
    agar_rec_end(c, key, at);
    for (int i = 0; i < AGAR_TAKES && !k; i++) if (!c->rec.take[i].used) k = &c->rec.take[i];
    if (!k) return;
    *k = (agar_take){.used = true, .held = true, .key = (uint8_t)key, .track = (uint8_t)track, .step = (uint8_t)step, .pitch = (uint8_t)pitch,
                     .velocity = (uint8_t)velocity, .on = at, .due = due, .pass = pass, .gap = FIRST_GAP, .from = now};
    if (now) add(k, *now, 0);
}

void agar_rec_end(agar_core *c, int key, double at) {
    for (int i = 0; i < AGAR_TAKES; i++) {
        agar_take *k = &c->rec.take[i];
        if (!k->used || !k->held || k->key != key) continue;
        k->held = false;
        k->off = at;
    }
}

void agar_rec_end_all(agar_core *c, double at) {
    for (int i = 0; i < AGAR_TAKES; i++) if (c->rec.take[i].held) { c->rec.take[i].held = false; c->rec.take[i].off = at; }
}

static void write_down(agar_core *c, agar_take *k) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[k->track];
    k->used = false;
    if (k->step >= t->v[AP_STEPS]) return;  // the track got shorter
    int steps = clamp((int)lround((k->off - k->on) / AGAR_DIVISIONS[t->v[AP_DIVISION]]), 1, t->v[AP_STEPS]);
    int curve = t->mpe && k->from ? keep_curve(c, &k->curve) : 0;
    // One Undo takes back one pass of the track, unless something else was changed in between.
    bool alone = !c->knob_open, goes_on = alone && s->undos && c->rec.undo_at == c->changes && c->rec.undo_pass == k->pass && c->rec.undo_track == k->track;
    if (alone && !goes_on) memcpy(&c->before, &s->p, sizeof s->p);
    agar_roll_record(c, k->track, k->step, k->pitch, steps, k->velocity, curve);
    c->dirty = true;
    if (!alone || goes_on) return;
    agar_remember(c);
    c->rec.undo_at = c->changes;
    c->rec.undo_pass = k->pass;
    c->rec.undo_track = k->track;
}

// Once per block, before anything is played. A note is drawn when it has ended and its step has gone by: drawn earlier, it
// would be heard twice.
void agar_rec_tick(agar_core *c) {
    for (int i = 0; i < AGAR_TAKES; i++) {
        agar_take *k = &c->rec.take[i];
        if (!k->used) continue;
        if (k->held) { if (k->from) add(k, *k->from, c->clock - k->on); }
        else if ((c->clock > k->due + PASSED || !atomic_load(&c->running)) && !c->roll.open) write_down(c, k);
    }
}

void agar_rec_switch(agar_core *c) {
    agar_song *s = &c->song;
    bool on = !s->recording;
    s->recording = on;
    if (!on) {
        c->rec.hush = true;  // the engine lets go of the instrument
        snprintf(s->title, sizeof s->title, "Rec off");
        snprintf(s->detail, sizeof s->detail, "Undo takes back one round of the track at a time");
        return;
    }
    const agar_track *t = &s->p.t[s->cur];
    c->rec.undo_at = 0;
    snprintf(s->title, sizeof s->title, "Rec on, track %d", s->cur + 1);
    snprintf(s->detail, sizeof s->detail, "%s%s", atomic_load(&c->running) ? "Play your instrument or the Petri keys" : "Press Play, then play your instrument or the Petri keys",
             t->mpe ? ". Bend, pressure and slide are kept" : "");
}
