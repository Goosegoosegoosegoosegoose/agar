// The note menu: hold a note on the steps or in Biblion, on the grid or in the window.
//
//   rows 1-4  the whole track. The held note is white, the others a change goes to are pink. Tap another note to go to it
//   row 5     values. For one note its own value, for more of them how much to add
//   row 6     what to change, on the keys these parameters always have. Ctrl shows the second function
//   row 7     how far the change goes: this note, its beat, its bar, on to the end of the next bar or the next three, the
//             same place in every bar, the whole track. Key 8: only notes of the same pitch. The mutes stay
//   row 8     Play, Temp, Clear, Ctrl, Undo, Fill and the modes. The one that is lit closes it
//
// A change is always worked out again from how the track was, so it can spread and be pulled back.
#include "agar.h"
#include "say.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ADD, SAME, PITCH, LENGTH };  // add an amount, give all the same value, move along the scale, last this many steps

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int in_midi(int pitch) { while (pitch > 127) pitch -= 12; while (pitch < 0) pitch += 12; return pitch; }

static int kind_of(const agar_note_menu *m) {
    return m->param == AP_PITCH ? PITCH : m->param == AP_SUSTAIN && m->pitch >= 0 ? LENGTH : m->param == AP_VELOCITY || m->param == AP_TIMING ? ADD : SAME;
}
static bool changes(const agar_note_menu *m) { return kind_of(m) == PITCH ? m->octaves || m->amount : kind_of(m) == ADD ? m->amount != 0 : m->has; }
// Is it about one note of the step? Everything but velocity, pitch and length belongs to the step.
static bool single(const agar_note_menu *m) { return m->pitch >= 0 && m->index >= 0 && m->reach == REACH_NOTE && (m->param == AP_VELOCITY || kind_of(m) >= PITCH); }

static int bar_steps(const agar_track *t) {  // 16 where a bar has no whole number of steps
    double n = 16 / AGAR_DIVISIONS[t->v[AP_DIVISION]];
    return n < 1 ? 1 : fabs(n - round(n)) > .01 ? 16 : (int)round(n);
}

static int beat_steps(const agar_track *t) { int bar = bar_steps(t); return bar >= 4 ? bar / 4 : 1; }

static bool next_bar(const agar_track *t, int step) { int bar = bar_steps(t); return (step / bar + 1) * bar < t->v[AP_STEPS]; }

static bool reached(const agar_track *t, const agar_note_menu *m, int step) {
    int bar = bar_steps(t);
    if (step >= t->v[AP_STEPS]) return false;
    if (m->reach == REACH_NOTE) return step == m->step;
    if (m->same && !(m->has_it >> step & 1)) return false;
    if (m->reach == REACH_BEAT) return step / beat_steps(t) == m->step / beat_steps(t);
    if (m->reach == REACH_EVERY) return step % bar == m->step % bar;
    if (m->reach == REACH_THREE) return step >= m->step && step < (m->step / bar + 4) * bar;
    if (m->reach == REACH_BAR) return step / bar == m->step / bar;
    if (m->reach == REACH_NEXT) return step >= m->step && step < (m->step / bar + 2) * bar;
    return true;
}

static int now(const agar_track *t, const agar_note_menu *m) {  // the value the held note has
    int v = agar_get(t, m->param, m->step), j = agar_slot(t, m->step);
    bool own = m->pitch >= 0 && m->index >= 0 && agar_own(t, m->step) && m->index < t->lock_note_count[j];
    if (kind_of(m) == LENGTH) return own ? t->lock_notes[j][m->index].steps : 1;
    return m->param == AP_VELOCITY && own ? clamp(v + t->lock_notes[j][m->index].louder, 1, 127) : v;
}

// ---------------------------------------------------------------- the change

static void back_to(agar_track *t, const agar_track *was) {  // Mute and the rounds have a life of their own
    agar_track is;
    memcpy(&is, t, sizeof is);
    memcpy(t, was, sizeof *t);
    t->mute = is.mute;
    memcpy(t->cycle_has, is.cycle_has, sizeof t->cycle_has);
    memcpy(t->cycle, is.cycle, sizeof t->cycle);
}

static void begin(agar_core *c) {  // from here on changes start from what the track is now
    agar_note_menu *m = &c->song.note;
    const agar_track *t = &c->song.p.t[c->song.cur];
    memcpy(&c->note.was, t, sizeof *t);
    memcpy(&c->note.taken, t, sizeof *t);
    memcpy(&c->note.made, t, sizeof *t);
    m->amount = m->octaves = m->value = 0;
    m->has = m->armed = false;
    m->index = -1;
    agar_roll_same(c, t, c->song.cur, m->step, m->pitch, c->note.which);
    m->has_it = 0;
    for (int i = 0; i < t->v[AP_STEPS]; i++) if (c->note.which[i]) m->has_it |= 1ull << i;
    c->note.heard = m->pitch;
    if (m->pitch < 0) return;
    m->index = agar_roll_grab(c, &c->note.taken, c->song.cur, m->step, m->pitch);
    if (m->index < 0) m->pitch = -1;  // it isn't heard like that any more: the whole step then
}

static void look_again(agar_core *c) {  // Undo or a recording changed the track
    agar_note_state *k = &c->note;
    const agar_track *t = &c->song.p.t[c->song.cur];
    k->made.mute = t->mute;
    memcpy(k->made.cycle_has, t->cycle_has, sizeof t->cycle_has);
    memcpy(k->made.cycle, t->cycle, sizeof t->cycle);
    if (memcmp(&k->made, t, sizeof *t)) begin(c);
}

static int octave_steps(const agar_track *t) { return __builtin_popcount(agar_scale(t) & 0xFFF); }

static bool move_note(const agar_track *t, uint8_t *pitch, int up, const agar_note_menu *m) {  // up: what Transpose adds afterwards
    uint16_t scale = agar_scale(t);
    int to = (m->amount ? agar_shift(*pitch, m->amount, scale) : *pitch) + 12 * m->octaves, heard = agar_shift(to, up, scale);
    if (to < 0 || to > 127 || heard < 0 || heard > 127) return false;
    *pitch = (uint8_t)to;
    return true;
}

// A step that plays the track's notes goes on doing that as long as Transpose can do it.
static bool move_step(agar_track *t, int step, const agar_note_menu *m) {
    int j = agar_slot(t, step), up = agar_get(t, AP_PITCH, step), to = up + m->amount + m->octaves * octave_steps(t);
    if (!agar_own(t, step) && to >= AGAR_PARAMS[AP_PITCH].lo && to <= AGAR_PARAMS[AP_PITCH].hi) {
        for (int i = 0; i < t->note_count; i++) { int heard = agar_shift(t->notes[i], to, agar_scale(t)); if (heard < 0 || heard > 127) return false; }
        agar_set(t, AP_PITCH, step, to);
        return true;
    }
    if (!agar_own(t, step)) agar_roll_own(t, step);
    for (int i = 0; i < t->lock_note_count[j]; i++) if (!move_note(t, &t->lock_notes[j][i].pitch, up, m)) return false;
    return true;
}

// Only the notes of the held pitch. What belongs to the step, like Timing, goes to every step that has it.
static bool change_same(agar_track *t, const agar_note_menu *m, const uint8_t which[AGAR_STEPS]) {
    for (int step = 0; step < t->v[AP_STEPS]; step++) {
        if (!agar_hit(t, step) || !reached(t, m, step)) continue;
        uint8_t these = agar_roll_take(t, step, which[step]);
        int j = agar_slot(t, step), up = agar_get(t, AP_PITCH, step), loud = agar_get(t, AP_VELOCITY, step);
        for (int i = 0; i < t->lock_note_count[j]; i++) {
            agar_note *q = &t->lock_notes[j][i];
            if (!(these >> i & 1)) continue;
            if (kind_of(m) == PITCH && !move_note(t, &q->pitch, up, m)) return false;
            if (kind_of(m) == ADD) q->louder = (int8_t)clamp(clamp(loud + q->louder + m->amount, 1, 127) - loud, -126, 126);
            if (kind_of(m) == LENGTH) q->steps = (uint8_t)clamp(m->value, 1, t->v[AP_STEPS]);
        }
        if (kind_of(m) == LENGTH) agar_roll_untie(t, step, m->value);
    }
    return true;
}

static void change_steps(agar_track *t, const agar_note_menu *m) {
    int lock = AGAR_PARAMS[m->param].lock, kind = kind_of(m);
    if (m->reach == REACH_TRACK && !m->same && kind != LENGTH) {  // the track's own value, so hits that come later have it too
        t->v[m->param] = (int16_t)clamp(kind == ADD ? t->v[m->param] + m->amount : m->value, AGAR_PARAMS[m->param].lo, AGAR_PARAMS[m->param].hi);
        for (int j = 0; j < AGAR_STEPS; j++) {
            if (!(t->locked[j] >> lock & 1)) continue;
            if (kind == ADD) t->lock[j][lock] = (int16_t)clamp(t->lock[j][lock] + m->amount, AGAR_PARAMS[m->param].lo, AGAR_PARAMS[m->param].hi);
            else t->locked[j] &= (uint16_t)~(1u << lock);
        }
        return;
    }
    for (int step = 0; step < t->v[AP_STEPS]; step++) {
        if (!agar_hit(t, step) || !reached(t, m, step)) continue;
        if (kind != LENGTH) { agar_set(t, m->param, step, kind == ADD ? agar_get(t, m->param, step) + m->amount : m->value); continue; }
        if (!agar_own(t, step)) agar_roll_own(t, step);
        int j = agar_slot(t, step);
        for (int i = 0; i < t->lock_note_count[j]; i++) t->lock_notes[j][i].steps = (uint8_t)clamp(m->value, 1, t->v[AP_STEPS]);
        agar_roll_untie(t, step, m->value);
    }
}

static bool move_all(agar_track *t, const agar_note_menu *m) {
    if (m->reach != REACH_TRACK) {
        for (int step = 0; step < t->v[AP_STEPS]; step++) if (agar_hit(t, step) && reached(t, m, step) && !move_step(t, step, m)) return false;
        return true;
    }
    for (int i = 0; i < t->note_count; i++) if (!move_note(t, &t->notes[i], t->v[AP_PITCH], m)) return false;
    for (int step = 0; step < t->v[AP_STEPS]; step++)
        for (int i = 0, j = agar_slot(t, step); agar_own(t, step) && i < t->lock_note_count[j]; i++)
            if (!move_note(t, &t->lock_notes[j][i].pitch, agar_get(t, AP_PITCH, step), m)) return false;
    return true;
}

static bool apply(agar_core *c) {
    agar_note_menu *m = &c->song.note;
    agar_track *t = &c->song.p.t[c->song.cur];
    bool one = single(m), fine = true;
    back_to(t, one && changes(m) ? &c->note.taken : &c->note.was);
    if (changes(m) && one) {
        agar_note *q = &t->lock_notes[agar_slot(t, m->step)][m->index];
        int up = agar_get(t, AP_PITCH, m->step);
        if (kind_of(m) == ADD) q->louder = (int8_t)clamp(clamp(now(t, m) + m->amount, 1, 127) - agar_get(t, AP_VELOCITY, m->step), -126, 126);
        else if (kind_of(m) == PITCH) fine = move_note(t, &q->pitch, up, m);
        else { q->steps = (uint8_t)clamp(m->value, 1, t->v[AP_STEPS]); agar_roll_untie(t, m->step, q->steps); }
    } else if (changes(m)) {
        bool notes = m->param == AP_VELOCITY || kind_of(m) >= PITCH;
        if (m->same && m->reach != REACH_NOTE && notes) fine = change_same(t, m, c->note.which);
        else if (kind_of(m) == PITCH) fine = move_all(t, m); else change_steps(t, m);
    }
    if (m->pitch >= 0) m->pitch = kind_of(m) == PITCH ? in_midi((m->amount ? agar_shift(c->note.heard, m->amount, agar_scale(t)) : c->note.heard) + 12 * m->octaves) : c->note.heard;
    memcpy(&c->note.made, t, sizeof *t);
    return fine;
}

static void twice(agar_song *s, agar_track *t, bool in_song) {  // the same again behind it
    int n = t->v[AP_STEPS], out = 0;
    for (int j = 0; j < n; j++) out += t->hand[j] < 0;
#define DOUBLE(p) (int16_t)(2 * clamp(p, 0, n - out))
    for (int j = 0; j < n; j++) {
        t->hand[n + j] = t->hand[j];
        t->locked[n + j] = t->locked[j];
        t->lock_note_count[n + j] = t->lock_note_count[j];
        memcpy(t->lock[n + j], t->lock[j], sizeof t->lock[j]);
        memcpy(t->lock_notes[n + j], t->lock_notes[j], sizeof t->lock_notes[j]);
    }
    t->v[AP_STEPS] = (int16_t)(2 * n);
    t->v[AP_PULSES] = DOUBLE(t->v[AP_PULSES]);
    if (!in_song) return;
    for (int i = 0; i < 16; i++) if (t->cycle_has[i] >> AP_PULSES & 1) t->cycle[i][AP_PULSES] = DOUBLE(t->cycle[i][AP_PULSES]);
    if (s->in) { s->base[s->cur][AP_PULSES] = DOUBLE(s->base[s->cur][AP_PULSES]); s->came[s->cur][AP_PULSES] = t->v[AP_PULSES]; }
#undef DOUBLE
}

// ---------------------------------------------------------------- saying it

static void name_of(agar_core *c, int pitch, char out[8]) {
    agar_teach(&c->song, &c->lesson);
    agar_spelled(&c->lesson, pitch, out);
}

static void value_now(const agar_core *c, char *value, size_t size) {  // of what is chosen in row 6, as far as it goes now
    const agar_track *t = &c->song.p.t[c->song.cur];
    const agar_note_menu *m = &c->song.note;
    int kind = kind_of(m);
    value[0] = 0;
    if (kind == PITCH) {
        if (m->octaves) snprintf(value, size, "%+d octave%s", m->octaves, abs(m->octaves) > 1 ? "s" : "");
        if (m->amount) snprintf(value + strlen(value), size - strlen(value), "%s%+d step%s", m->octaves ? ", " : "", m->amount, abs(m->amount) > 1 ? "s" : "");
        if (!m->octaves && !m->amount) snprintf(value, size, "as it was");
    } else if (kind == LENGTH) {
        int long_ = m->reach == REACH_NOTE ? now(t, m) : m->value;
        if (m->reach == REACH_NOTE || m->has) snprintf(value, size, "%d step%s", long_, long_ > 1 ? "s" : "");
    } else if (kind == ADD && m->reach != REACH_NOTE) {
        if (m->amount) snprintf(value, size, "%+d", m->amount); else snprintf(value, size, "as it was");
    } else if (m->reach == REACH_NOTE || m->has) {
        agar_format(m->param, m->reach == REACH_NOTE ? now(t, m) : m->value, value, size);
    }
}
static const char *name_now(const agar_note_menu *m) { return kind_of(m) == PITCH ? "Pitch" : kind_of(m) == LENGTH ? "Length" : AGAR_PARAMS[m->param].name; }

static void say_now(agar_core *c) {
    agar_song *s = &c->song;
    const agar_track *t = &s->p.t[s->cur];
    agar_note_menu *m = &s->note;
    static const char *const FAR[REACH_COUNT] = {"", "This beat", "This bar", "To the end of the next bar", "The next three bars too", "Here in every bar", "The whole track"};
    char value[32], who[64], note[8];
    int count = 0;
    for (int step = 0; step < t->v[AP_STEPS]; step++) count += agar_hit(t, step) && reached(t, m, step);
    value_now(c, value, sizeof value);
    if (m->reach == REACH_NOTE && single(m)) { name_of(c, m->pitch, note); snprintf(who, sizeof who, "%s on step %d only", note, m->step + 1); }
    else if (m->reach == REACH_NOTE) snprintf(who, sizeof who, "Step %d only", m->step + 1);
    else if (m->reach == REACH_TRACK && !m->same) snprintf(who, sizeof who, "All of track %d", s->cur + 1);
    else snprintf(who, sizeof who, "%s, %d %s%s", FAR[m->reach], count, m->same ? "with this pitch" : count > 1 ? "steps with notes" : "step with notes", "");
    SAY(s, "", "%s %s", name_now(m), value);
    DETAIL(s, "%s%s", who, m->reach == REACH_NOTE ? "" : changes(m) ? ". Tap Note to pull it back" : ". Now tap a value");
}

// ---------------------------------------------------------------- opening and closing

void agar_note_open(agar_core *c, int step, int pitch, int key) {  // pitch -1: everything on the step. key: the one that is held, or -1
    agar_song *s = &c->song;
    const agar_track *t = &s->p.t[s->cur];
    bool mine = !s->in;
    if (step < 0 || step >= t->v[AP_STEPS] || !agar_hit(t, step)) return;
    if (mine) agar_cycle_in(s, s->cycle);
    if (s->view != AV_NOTE) {
        int first, second;
        agar_key_params(s->par, &first, &second);
        s->note.from = s->view == AV_ROLL ? AV_ROLL : AV_STEPS;
        s->note.param = first >= 0 && AGAR_PARAMS[first].lock >= 0 ? first : AP_VELOCITY;
        c->note.marked = false;
        c->note.key = key;
        c->note.touched = false;
    }
    s->view = AV_NOTE;
    s->latch = LATCH_NONE;
    s->copy = COPY_NOTHING;
    s->step = -1;
    s->more_steps = 0;
    s->more_tracks = 0;
    s->note.step = step;
    s->note.pitch = pitch;
    s->note.reach = REACH_NOTE;
    s->note.same = false;
    begin(c);
    char note[8] = "";
    if (s->note.pitch >= 0) name_of(c, s->note.pitch, note);
    SAY(s, "Pick what to change, then a value. Row 7 says how far it goes", s->note.pitch >= 0 ? "%s on step %d" : "%sStep %d", note, step + 1);
    if (mine) agar_cycle_out(s);
    c->dirty = true;
}

void agar_note_close(agar_core *c) {
    agar_song *s = &c->song;
    if (s->view != AV_NOTE) return;
    s->view = s->note.from;
    s->latch = LATCH_NONE;
    if (s->view == AV_ROLL) agar_roll_find(s, false);
    c->dirty = true;
}

void agar_note_let_go(agar_core *c, int key) {  // something was changed while the note was held: that was all
    if (c->song.view == AV_NOTE && c->note.key == key && c->note.touched) agar_note_close(c);
    if (c->note.key == key) c->note.key = -2;
}

void agar_note_tick(agar_core *c) {  // the note can be gone: Undo, another pattern
    const agar_song *s = &c->song;
    if (s->view == AV_NOTE && !agar_hit(&s->p.t[s->cur], s->note.step)) agar_note_close(c);
}

// ---------------------------------------------------------------- the keys

static bool value_at(const agar_track *t, const agar_note_menu *m, int param, int x, int *value) {  // what a key of row 5 stands for
    agar_note_menu q = *m;
    q.param = param;
    const agar_param *p = &AGAR_PARAMS[param];
    int kind = kind_of(&q);
    if (kind == PITCH) { *value = x < 5 ? x - 2 : x - 11; return x < 5 || x > 6; }
    if (kind == LENGTH) { *value = x + 1; return x < t->v[AP_STEPS]; }
    if (kind == ADD && m->reach != REACH_NOTE) { *value = (x - 7) * (param == AP_VELOCITY ? 8 : 1); return true; }
    if (x >= p->key_count) return false;
    *value = p->keys[x];
    return true;
}

static void choose(agar_core *c, int param) {
    look_again(c);
    if (c->song.note.param == param) return;
    c->song.note.param = param;
    begin(c);
}

static void change(agar_core *c, int x) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    agar_note_menu *m = &s->note, old = *m;
    int value;
    char was[32], is[32];
    if (!value_at(t, m, m->param, x, &value)) return;
    c->note.touched = true;
    value_now(c, was, sizeof was);
    if (kind_of(m) == PITCH && x < 5) m->octaves = value;
    else if (kind_of(m) == ADD && m->reach == REACH_NOTE) m->amount = value - now(single(m) ? &c->note.taken : &c->note.was, m);
    else if (kind_of(m) <= PITCH && kind_of(m) != SAME) m->amount = value;
    else { m->value = value; m->has = true; }
    if (!apply(c)) {
        *m = old;
        apply(c);
        NO(s, "One of the notes would leave the keyboard", "That is as far as it goes");
        return;
    }
    if (kind_of(m) == PITCH) {
        int n[AGAR_POOL], count = agar_pool(t, m->step, n);
        if (!atomic_load(&c->running)) {
            c->preview_count = single(m) ? 1 : count;
            for (int i = 0; i < c->preview_count; i++) c->preview[i] = single(m) ? m->pitch : in_midi(n[i]);
        }
    }
    say_now(c);
    value_now(c, is, sizeof is);
    agar_tell(s, name_now(m), was, is);
}

static void unset(agar_core *c, int param) {  // back to what the track has, or for the whole track back to normal
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    agar_note_menu *m = &s->note;
    int lock = AGAR_PARAMS[param].lock;
    char was[32], is[32];
    choose(c, param);
    value_now(c, was, sizeof was);
    c->note.touched = true;
    if (m->reach == REACH_TRACK && !m->same) t->v[param] = AGAR_PARAMS[param].normal;
    for (int step = 0; step < t->v[AP_STEPS]; step++) {
        if (!reached(t, m, step)) continue;
        int j = agar_slot(t, step);
        bool one = single(m) && param != AP_PITCH;
        if (!one) t->locked[j] &= (uint16_t)~(1u << lock);
        for (int i = 0; i < t->lock_note_count[j] && agar_own(t, step); i++) {
            if (one ? i != m->index : m->same && m->reach != REACH_NOTE && !(c->note.which[step] >> i & 1)) continue;
            if (param == AP_VELOCITY) t->lock_notes[j][i].louder = 0;
            if (kind_of(m) == LENGTH) t->lock_notes[j][i].steps = 1;
        }
    }
    begin(c);
    say_now(c);
    value_now(c, is, sizeof is);
    if (is[0] && was[0]) agar_tell(s, name_now(m), was, is);
    DETAIL(s, m->reach == REACH_TRACK && !m->same ? "Back to normal, on all of track %d" : "Like the rest of track %d again", s->cur + 1);
}

static void only_same(agar_core *c) {
    agar_song *s = &c->song;
    agar_note_menu *m = &s->note, old = *m;
    m->same = !m->same;
    if (changes(m)) c->note.touched = true;
    if (!apply(c)) {
        *m = old;
        apply(c);
        NO(s, "One of the notes would leave the keyboard", "It can't go that far");
        return;
    }
    say_now(c);
    if (m->reach == REACH_NOTE) SAY(s, m->same ? "Now tap how far it goes" : "", m->same ? "Only notes of the same pitch" : "Every pitch");
}

static void stretch(agar_core *c, int reach) {
    agar_song *s = &c->song;
    agar_track *t = &s->p.t[s->cur];
    agar_note_menu *m = &s->note, old = *m;
    int n = t->v[AP_STEPS];
    if ((reach == REACH_EVERY || reach == REACH_THREE) && n <= bar_steps(t)) { NO(s, "Tap Next bar twice to make another one", "Track %d has one bar", s->cur + 1); return; }
    if ((reach == REACH_NEXT || reach == REACH_THREE) && !next_bar(t, m->step)) {
        if (n > bar_steps(t)) { NO(s, "This is the last bar of the track", "No next bar"); return; }
        if (!m->armed) { m->armed = true; WAITS(s, UNTIL_ARMED, "Tap again to play its steps twice, so there is one", "Track %d has one bar", s->cur + 1); return; }
        twice(s, t, true);
        twice(s, &c->note.was, false);
        twice(s, &c->note.taken, false);
        for (int i = 0; i < n; i++) if ((c->note.which[n + i] = c->note.which[i])) m->has_it |= 1ull << (n + i);
    }
    m->reach = reach;
    if (changes(m)) c->note.touched = true;
    if (!apply(c)) {
        *m = old;
        apply(c);
        NO(s, "One of the notes would leave the keyboard", "It can't go that far");
        return;
    }
    m->armed = false;
    say_now(c);
    int from, to;
    agar_unheard(t, &from, &to);
    if (n != t->v[AP_STEPS]) SAY(s, from < to ? "Length starts the track over before it gets there" : "The same steps twice. Undo takes it back", "Track %d has %d steps now", s->cur + 1, t->v[AP_STEPS]);
}

void agar_note_press(agar_core *c, int key) {  // rows 1-6 and the left half of row 7
    agar_song *s = &c->song;
    const agar_track *t = &s->p.t[s->cur];
    agar_note_menu *m = &s->note;
    int row = key / 16, x = key % 16, first = -1, second = -1;
    bool clear = s->latch == LATCH_CLEAR, other = s->latch == LATCH_CTRL;
    look_again(c);
    if (key != 96 + REACH_NEXT) m->armed = false;
    if (row < 4) {
        int step = key;
        if (step >= t->v[AP_STEPS]) return;
        for (int i = 0; i < t->v[AP_STEPS] && agar_tied(t, step); i++) step = (step + t->v[AP_STEPS] - 1) % t->v[AP_STEPS];
        if (!agar_hit(t, step)) { NO(s, "Tap a lit one to go to it", "No note on step %d", key + 1); return; }
        agar_note_open(c, step, -1, -1);
        return;
    }
    if (row == 6) {
        if (clear) return;
        if (x == KEY_SAME) only_same(c); else if (x < REACH_COUNT) stretch(c, x);
        return;
    }
    if (row == 5) {
        agar_key_params(x, &first, &second);
        if (first < 0) return;
        if (other && second >= 0 && AGAR_PARAMS[second].lock >= 0) first = second;
        if (AGAR_PARAMS[first].lock < 0) { NO(s, "It is on its own page, outside this menu", "%s belong%s to the whole track", AGAR_PARAMS[first].name, agar_many(AGAR_PARAMS[first].name) ? "" : "s"); return; }
        s->par = x;
    } else {
        first = m->param;
        agar_key_params(s->par, &x, &second);
        if (other && x == m->param && second >= 0 && AGAR_PARAMS[second].lock >= 0) first = second;
        x = key % 16;
    }
    if (clear) {
        unset(c, first);
        if (!atomic_load(&c->down[112 + 5])) s->latch = LATCH_NONE;
        return;
    }
    choose(c, first);
    if (row == 4) change(c, x); else say_now(c);
}

// ---------------------------------------------------------------- the picture

static void paint(agar_cell *k, int hue, double on, const char *label, const char *under) {
    int level = (int)lround(on * 7);
    k->color = (uint8_t)(on <= 0 ? 0 : AGAR_COLOR(hue, clamp(level, 1, 7)));
    snprintf(k->label, sizeof k->label, "%s", label);
    snprintf(k->under, sizeof k->under, "%s", under);
}

static void brief(const agar_track *t, const agar_note_menu *m, int step, char out[5]) {  // a step's value, in four letters
    char full[32];
    out[0] = 0;
    if (kind_of(m) == PITCH) {
        int n[AGAR_POOL], count = agar_pool(t, step, n);
        if (count) snprintf(out, 5, "%s%d", AGAR_NOTE_NAMES[in_midi(n[0]) % 12], in_midi(n[0]) / 12 - 1);
        return;
    }
    if (kind_of(m) == LENGTH) { snprintf(out, 5, "%d", agar_own(t, step) ? t->lock_notes[agar_slot(t, step)][0].steps : 1); return; }
    int v = agar_get(t, m->param, step);
    if (AGAR_PARAMS[m->param].kind == AGAR_TWO_SIDED) snprintf(full, sizeof full, v ? "%+d" : "0", v);
    else if (AGAR_PARAMS[m->param].kind == AGAR_PLAIN) snprintf(full, sizeof full, "%d", v);
    else return;
    snprintf(out, 5, "%.4s", full);
}

void agar_note_view(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]) {
    static const char *const REACH[8] = {"Note", "Beat", "Bar", "Next bar", "Next 3", "Every bar", "Track", "Same pitch"};
    const agar_track *t = &s->p.t[s->cur];
    const agar_note_menu *m = &s->note;
    int playing = atomic_load(&c->at_step[s->cur]), first, second, hue = 0, param = m->param;
    bool other = s->latch == LATCH_CTRL, on_off = atomic_load(&c->now_ms) / AGAR_BLINK_MS % 2;
    for (int step = 0; step < 64; step++) {
        char number[8], value[5] = "";
        snprintf(number, sizeof number, "%d", step + 1);
        if (step >= t->v[AP_STEPS]) { paint(&out[step], 0, 0, "", ""); continue; }
        bool hit = agar_hit(t, step), held = step == m->step;
        if (hit) brief(t, m, step, value);
        if (held && kind_of(m) != PITCH && m->pitch >= 0) snprintf(value, sizeof value, "%d", now(t, m));
        if (held) paint(&out[step], 0, 1, number, value);
        else if (step == playing) paint(&out[step], 0, .45, number, value);
        else if (hit && reached(t, m, step)) paint(&out[step], 14, .85, number, value);
        else paint(&out[step], hit && agar_changed(t, step) ? HUE_CHANGED : 9, hit ? .42 : .13, number, value);
    }
    for (int x = 0; x < 16; x++) {
        const char *label = agar_key_params(x, &first, &second);
        int color = agar_key_hue(x), shown = other && second >= 0 && AGAR_PARAMS[second].lock >= 0 ? second : first;
        bool can = shown >= 0 && AGAR_PARAMS[shown].lock >= 0, is = first == m->param || (second >= 0 && second == m->param);
        if (is) hue = color;
        if (is && other && shown == second) param = second;
        paint(&out[80 + x], color, !can ? 0 : is ? 1 : .4, can ? shown == second ? AGAR_PARAMS[shown].name : label : "", "");
        if (can && shown == AP_SUSTAIN && m->pitch >= 0) snprintf(out[80 + x].label, sizeof out[80 + x].label, "Length");
        if (x < 8) {
            bool there = x == REACH_NEXT || x == REACH_THREE ? next_bar(t, m->step) : x != REACH_EVERY || t->v[AP_STEPS] > bar_steps(t), can_be = x == REACH_NEXT && t->v[AP_STEPS] <= bar_steps(t);
            paint(&out[96 + x], x == KEY_SAME ? HUE_NOTES : 14, (x == KEY_SAME ? m->same : x == m->reach) ? 1 : there ? .35 : m->armed && on_off && can_be ? .5 : can_be ? .13 : 0, there || can_be || x == m->reach ? REACH[x] : "", "");
        }
    }
    for (int x = 0; x < 16; x++) {
        agar_note_menu q = *m;
        q.param = param;
        int v, kind = kind_of(&q), is = now(t, &q), two = AGAR_PARAMS[param].kind == AGAR_TWO_SIDED;
        char label[32] = "";
        double on;
        if (!value_at(t, m, param, x, &v)) { paint(&out[64 + x], 0, 0, "", ""); continue; }
        if (kind == PITCH) {
            on = v == (x < 5 ? m->octaves : m->amount) ? 1 : .27;
            snprintf(label, sizeof label, v ? "%+d" : "0", v);
            paint(&out[64 + x], x < 5 ? HUE_NOTES_2 : hue, on, label, x < 5 ? "oct" : "step");
            continue;
        }
        if (kind == ADD && m->reach != REACH_NOTE) {
            snprintf(label, sizeof label, v ? "%+d" : "0", v);
            on = !v ? 1 : (v > 0 ? m->amount >= v : m->amount <= v) ? 1 : .13;
        } else {
            bool known = m->reach == REACH_NOTE || m->has;  // more notes can have different values
            if (m->reach != REACH_NOTE) is = m->value;
            if (kind == LENGTH) snprintf(label, sizeof label, "%d", v); else agar_format(param, v, label, sizeof label);
            if (AGAR_PARAMS[param].kind == AGAR_CHOICE) on = known && is == v ? 1 : .27;
            else on = !known ? .27 : two ? (!v ? (is ? .55 : 1) : (v > 0 ? is >= v : is <= v) ? 1 : .13) : is >= v || !x ? 1 : .13;
        }
        paint(&out[64 + x], hue, on > .9 ? .85 : on, label, kind == LENGTH && !x ? "step" : "");
    }
}
