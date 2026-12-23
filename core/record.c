// Recording: what an instrument (or the Petri keys) plays becomes drawn notes in Biblion, on the nearest step.
//
//   engine.c  hears the instrument, passes it on to the synth, and says when a note begins and ends
//   here      the takes: notes that are still held, or that wait until their own step has gone by. Then they are drawn
//
// With MPE on, a note also keeps its curve: how far it was bent, pressed and slid, from its start on. A curve is written
// once and never changed. Notes only know its number, so copies and Undo share it. When all numbers are taken, the ones
// that no note and no Undo needs are used again.
//
// Audio thread, except agar_curve_text and agar_curve_word, which only look, and the drawing of curves, which is the screen's.
#include "agar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TICKS 48          // per 16th, for the times in a curve
#define FIRST_GAP .04     // a curve starts with this much between two points, in 16ths. If it gets full, it doubles
#define PASSED .03        // a step has gone by when it began this long ago

#define SAY(s, detail_, ...) do { snprintf((s)->title, sizeof (s)->title, __VA_ARGS__); snprintf((s)->detail, sizeof (s)->detail, "%s", detail_); } while (0)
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
        if (c->lost_sheet >= 0 && c->lost_full) mark(&c->lost, used);
        for (int i = 0; i < AGAR_SHEETS; i++) if (c->song.full[i / 16] >> i % 16 & 1) mark(&atomic_load(&c->library)->p[i], used);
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

// ---------------------------------------------------------------- curves that are drawn by hand

static double lane_of(const agar_point *p, int lane) { return lane == 0 ? p->bend : lane == 1 ? p->press : p->slide; }
static void set_lane(agar_point *p, int lane, double v) {
    int most = lane ? 127 : 16383, x = clamp((int)lround(v), 0, most);
    if (lane == 0) p->bend = (uint16_t)x; else if (lane == 1) p->press = (uint8_t)x; else p->slide = (uint8_t)x;
}

typedef struct { agar_point p[AGAR_POINTS * 3]; int count; } sketch;
static int by_time(const void *a, const void *b) { return (int)((const agar_point *)a)->at - (int)((const agar_point *)b)->at; }

// To as many points as a curve has room for: the ones that say least go first. How little that is is measured against all
// the points there were, so a round shape stays round.
static void boil_down(sketch *s, agar_curve *q) {
    int kept[AGAR_POINTS * 3], n = s->count;
    for (int i = 0; i < n; i++) kept[i] = i;
    while (n > 2) {
        int least = -1;
        double small = 1e9;
        for (int i = 1; i + 1 < n; i++) {
            const agar_point *a = &s->p[kept[i - 1]], *b = &s->p[kept[i + 1]];
            double off = 0;
            for (int k = kept[i - 1] + 1; k < kept[i + 1] && off < small; k++) {
                const agar_point *m = &s->p[k];
                double part = (double)(m->at - a->at) / (b->at - a->at);
                for (int lane = 0; lane < 3; lane++) off = fmax(off, fabs(lane_of(a, lane) + part * (lane_of(b, lane) - lane_of(a, lane)) - lane_of(m, lane)) / (lane ? 1 : 40));
            }
            if (off < small) { small = off; least = i; }
        }
        if (small > .03 && n <= AGAR_POINTS) break;
        memmove(&kept[least], &kept[least + 1], (size_t)(--n - least) * sizeof *kept);
    }
    q->count = (uint8_t)n;
    for (int i = 0; i < n; i++) q->p[i] = s->p[kept[i]];
}

void agar_curve_draw(agar_curve *q, int lane, double from, double to, const float *values, int count) {
    int a = clamp((int)lround(from * TICKS), 0, 65000), b = clamp((int)lround(to * TICKS), 0, 65000), last = 0;
    if (count < 1 || b < a) return;
    if (count > AGAR_POINTS) count = AGAR_POINTS;
    sketch s = {.count = 0};
#define PUT(when) do { agar_point x_ = agar_curve_at(q, (when) / (double)TICKS); x_.at = (uint16_t)(when); s.p[s.count++] = x_; } while (0)
    PUT(0);
    for (int i = 0; i < q->count; i++) if (q->p[i].at && (q->p[i].at < a || q->p[i].at > b)) s.p[s.count++] = q->p[i];
    if (a > 1) PUT(a - 1);
    PUT(b);
    PUT(b + 1);
    for (int i = 0; i < count; i++) PUT(a + (count > 1 ? (int)lround((double)(b - a) * i / (count - 1)) : 0));
#undef PUT
    qsort(s.p, (size_t)s.count, sizeof *s.p, by_time);
    for (int i = 0; i < s.count; i++) {
        int at = s.p[i].at;
        if (at >= a && at <= b) {
            double x = b > a ? (double)(at - a) / (b - a) * (count - 1) : 0;
            int k = clamp((int)x, 0, count - 1), next = k + 1 < count ? k + 1 : k;
            set_lane(&s.p[i], lane, values[k] + (x - k) * (values[next] - values[k]));
        }
        if (last && s.p[last - 1].at == at) s.p[last - 1] = s.p[i]; else s.p[last++] = s.p[i];
    }
    s.count = last;
    boil_down(&s, q);
}

void agar_curve_flat(agar_curve *q, int lane) {
    sketch s = {.count = q->count};
    agar_point none = AGAR_NEUTRAL;
    memcpy(s.p, q->p, q->count * sizeof *s.p);
    if (!s.count) s.p[s.count++] = none;
    for (int i = 0; i < s.count; i++) set_lane(&s.p[i], lane, lane_of(&none, lane));
    boil_down(&s, q);
    if (q->count == 2 && same(&q->p[0], &q->p[1])) q->count = 1;
}

bool agar_curve_send(agar_core *c, int track, int step, int pitch, const agar_curve *curve) {
    if (atomic_load(&c->curve_state) || track < 0 || track >= AGAR_TRACKS) return false;
    c->curve_new = *curve;
    c->curve_track = track; c->curve_step = step; c->curve_pitch = pitch;
    atomic_store(&c->curve_state, 1);
    return true;
}

static void take_curve(agar_core *c) {
    if (atomic_load(&c->curve_state) != 1 || c->roll.open) return;
    bool alone = !c->knob_open;
    if (alone) agar_keep(c);
    agar_cycle_in(&c->song, c->song.cycle);
    if (agar_roll_curve(c, c->curve_track, c->curve_step, c->curve_pitch, keep_curve(c, &c->curve_new))) SAY(&c->song, "Undo brings the old one back", "New curve on step %d", c->curve_step + 1);
    agar_cycle_out(&c->song);
    if (alone) agar_remember(c);
    c->dirty = true;
    atomic_store(&c->curve_state, 0);
}

// ---------------------------------------------------------------- takes

int agar_rec_track(const agar_core *c, int channel) {  // where this input channel goes, or -1
    const agar_song *s = &c->song;
    for (int i = 0; i < AGAR_TRACKS; i++) if (s->p.t[i].input == channel + 1) return i;
    return s->p.t[s->cur].input ? -1 : s->cur;
}

void agar_rec_note(agar_core *c, int key, int track, int pitch, int velocity, const agar_point *now, double at, int step, double due, long pass, int round) {
    agar_take *k = NULL;
    agar_rec_end(c, key, at);
    for (int i = 0; i < AGAR_TAKES && !k; i++) if (!c->rec.take[i].used) k = &c->rec.take[i];
    if (!k) return;
    *k = (agar_take){.used = true, .held = true, .key = (uint8_t)key, .track = (uint8_t)track, .step = (uint8_t)step, .pitch = (uint8_t)pitch,
                     .velocity = (uint8_t)velocity, .on = at, .due = due, .pass = pass, .round = round, .gap = FIRST_GAP, .from = now};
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
    if (alone && !goes_on) agar_keep(c);
    agar_cycle_in(s, k->round);  // the round it was played in may have been turned
    agar_roll_record(c, k->track, k->step, k->pitch, steps, k->velocity, curve);
    agar_cycle_out(s);
    c->edits++;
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
    take_curve(c);
    for (int i = 0; i < AGAR_TAKES; i++) {
        agar_take *k = &c->rec.take[i];
        if (!k->used) continue;
        if (k->held) { if (k->from) add(k, *k->from, c->clock - k->on); }
        else if ((c->clock > k->due + PASSED || !atomic_load(&c->running)) && !c->roll.open) write_down(c, k);
    }
}

void agar_rec_flush(agar_core *c) {  // the pattern is about to change: what was played belongs to the old one
    agar_rec_end_all(c, c->clock);
    for (int i = 0; i < AGAR_TAKES; i++) if (c->rec.take[i].used) write_down(c, &c->rec.take[i]);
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
    c->count_asked = true;
    snprintf(s->title, sizeof s->title, "Rec on, track %d", s->cur + 1);
    snprintf(s->detail, sizeof s->detail, "%s%s", atomic_load(&c->running) ? "Play your instrument or the Petri keys" : "Press Play, then play your instrument or the Petri keys",
             t->mpe ? ". Bend, pressure and slide are kept" : "");
    if (s->count_in && !atomic_load(&c->running)) snprintf(s->detail, sizeof s->detail, "Press Play. After %d bar%s it records your instrument and the Petri keys", s->count_in, s->count_in > 1 ? "s" : "");
}
