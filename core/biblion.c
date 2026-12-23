// The big roll on the screen. From top to bottom: buttons, step numbers, rows with a piano on the left. See biblion.h.
//
//   tap                      draw a note, or take one away
//   drag a note's end        its length. A short note: drag it to the right
//   drag a note              move it. A short one: up, down or left first, then anywhere
//   hold a note              the note menu, see note.c
//   Velocity is on           drag a note up or down
//   drag anywhere else       scroll. Two fingers: zoom
#include "biblion.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOP 8          // points a finger may move and still be a tap
#define LIFT .35        // seconds until the note menu opens
#define THIN .3         // a row that isn't in the scale, next to one that is
#define SMALLEST 13     // no text below this
enum { IDLE, ON_EMPTY, ON_NOTE, ON_KEYS, ON_NUMBERS, ON_BUTTON, SCROLLING, STRETCHING, MOVING, LOUDER, PINCHING, OVER, IN_MENU };
enum { B_TRACK, B_VELOCITY = AGAR_TRACKS, B_RECORD, B_FREEZE, B_CLEAR, B_UNDO, B_MPE, B_SMALLER, B_BIGGER, BUTTONS };

static double limit(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
static const agar_track *track(const agar_biblion *b) { return &b->song.p.t[b->song.cur]; }
// In the window it lies on the grid's own columns: 6 rows of 16, nothing around them.
#define PIANO (b->aligned ? 0. : 54.)    // width of the keys on the left
#define NUMBERS (b->aligned ? 0. : 20.)  // height of the step numbers
static double bar(const agar_biblion *b) { return b->aligned ? 0 : b->height < 380 ? 38 : 46; }  // height of the buttons
static double rows_from(const agar_biblion *b) { return bar(b) + NUMBERS; }
static double rows_high(const agar_biblion *b) { return fmax(b->height - rows_from(b), 1); }
static double steps_wide(const agar_biblion *b) { return fmax(b->width - PIANO, 1); }

// ---------------------------------------------------------------- where things are

static bool fits(const agar_biblion *b, int pitch) { return agar_scale(track(b)) >> pitch % 12 & 1; }

static void lay_out(agar_biblion *b) {
    int n = track(b)->v[AP_STEPS];
    b->top[0] = 0;
    for (int i = 0; i < 128; i++) b->top[i + 1] = (float)(b->top[i] + (fits(b, 127 - i) ? b->row : b->aligned ? 0 : b->row * THIN));
    b->x = limit(b->x, 0, fmax(0, n * b->step - steps_wide(b)));
    b->y = limit(b->y, 0, fmax(0, b->top[128] - rows_high(b)));
}
static double pitch_y(const agar_biblion *b, int pitch) { return rows_from(b) + b->top[127 - pitch] - b->y; }
static double pitch_h(const agar_biblion *b, int pitch) { return b->top[128 - pitch] - b->top[127 - pitch]; }
static double step_x(const agar_biblion *b, double step) { return PIANO + step * b->step - b->x; }

static int pitch_at(const agar_biblion *b, double y) {  // always one that is in the scale
    int best = -1;
    double off = 1e9;
    for (int p = 0; p < 128; p++) {
        if (!fits(b, p)) continue;
        double from = pitch_y(b, p), away = y < from ? from - y : fmax(0, y - from - pitch_h(b, p));
        if (away < off) { off = away; best = p; }
    }
    return best;
}

static void usual_size(agar_biblion *b) {  // 16 steps, or all if there are fewer, and rows a finger can hit
    if (b->aligned) { b->step = b->width / 16; b->row = b->height / 6; return; }
    int n = track(b)->v[AP_STEPS];
    b->step = limit(steps_wide(b) / (n < 16 ? n : 16), 26, 110);
    b->row = limit(rows_high(b) / 17, 24, 32);
}

static void find_notes(agar_biblion *b) {  // to the middle of what there is
    double sum = 0;
    int m = b->count, own[AGAR_POOL];
    for (int i = 0; i < b->count; i++) sum += b->notes[i].pitch;
    if (!m) { m = agar_pool(track(b), -1, own); for (int i = 0; i < m; i++) sum += own[i]; }
    int middle = (int)limit(sum / (m ? m : 1), 0, 127);
    b->x = 0;
    b->y = b->top[127 - middle] - rows_high(b) / 2;
    lay_out(b);
}

bool agar_biblion_place(const agar_biblion *b, int step, int pitch, double *x, double *y) {
    *x = step_x(b, step + .5);
    *y = pitch_y(b, pitch) + pitch_h(b, pitch) / 2;
    return *x > PIANO && *x < b->width && *y > rows_from(b) && *y < b->height;
}

static bool button(const agar_biblion *b, int i, double *x, double *w) {  // false if there is no room for it
    static const double WIDE[BUTTONS] = {34, 34, 34, 34, 34, 34, 34, 78, 50, 68, 56, 56, 50, 36, 36};
    bool zoom = b->width >= 640;
    int n = zoom ? BUTTONS : B_MPE;
    double all = 0, at = 0;
    for (int k = 0; k < n; k++) all += WIDE[k] + (k == B_VELOCITY - 1 ? 12 : 4);
    double by = limit(b->width / all, .3, 1.3);
    for (int k = 0; k < i; k++) at += (WIDE[k] + (k == B_VELOCITY - 1 ? 12 : 4)) * by;
    *x = at;
    *w = WIDE[i] * by;
    return i < n;
}

// ---------------------------------------------------------------- showing the song

void agar_biblion_init(agar_biblion *b) {
    bool aligned = b->aligned;
    memset(b, 0, sizeof *b);
    b->aligned = aligned;
    b->track = b->pick = -1;
}

static void scroll_on(agar_biblion *b, double dt) {
    double keep = exp(-dt * 3.2);
    b->x += b->speed_x * dt;
    b->y += b->speed_y * dt;
    b->speed_x *= keep;
    b->speed_y *= keep;
    if (hypot(b->speed_x, b->speed_y) < 12) b->speed_x = b->speed_y = 0;
}

void agar_biblion_show(agar_biblion *b, const agar_core *c, const agar_song *song, double width, double height, double time) {
    double dt = limit(time - b->last_time, 0, .1);
    int middle = b->step ? pitch_at(b, rows_from(b) + rows_high(b) / 2) : 60;
    bool turned = width != b->width || height != b->height, other = song->cur != b->track, longer = song->p.t[song->cur].v[AP_STEPS] != b->song.p.t[b->song.cur].v[AP_STEPS];
    b->last_time = time;
    memcpy(&b->song, song, sizeof b->song);
    b->width = width;
    b->height = height;
    if (width < 1 || height < 1) return;
    if (!b->step || ((turned || other || longer) && !b->own_size)) usual_size(b);
    if (b->mode == IDLE) scroll_on(b, dt);
    lay_out(b);
    if (turned) { b->y = b->top[127 - middle] - rows_high(b) / 2; lay_out(b); }  // the same notes in the middle
    b->count = agar_roll_notes(c, track(b), song->cur, b->notes);
    if (other) { b->track = song->cur; b->speed_x = b->speed_y = 0; b->pick = -1; find_notes(b); }
    if (!b->aligned) return;
    int here = song->window * 128 + song->roll_low;  // what the grid shows. When that moves, so does this
    if (here != b->shown || other || turned) {
        b->shown = here;
        b->speed_x = b->speed_y = 0;
        b->x = limit(song->window, 0, (track(b)->v[AP_STEPS] - 1) / 16) * 16 * b->step;
        b->y = b->top[127 - (int)limit(agar_shift(agar_nearest((int)limit(song->roll_low, 0, 127), agar_scale(track(b))), 5, agar_scale(track(b))), 0, 127)];
        lay_out(b);
    }
}

// ---------------------------------------------------------------- fingers

static void send(agar_biblion *b, agar_core *c, int command, int step, int pitch, int value) {
    agar_roll(&c->from_screen, command, b->song.cur, step, pitch, value);
}
static void press(agar_core *c, int key) {  // a key of the grid
    agar_key(&c->from_screen, key, true);
    agar_key(&c->from_screen, key, false);
}

// The note under a finger. Its start wins over the end of another. beyond: a little to the right of its end counts too.
static bool note_at(const agar_biblion *b, double x, double y, double beyond, agar_rolled *found) {
    int n = track(b)->v[AP_STEPS], pitch = pitch_at(b, y);
    double best = 1e9;
    for (int i = 0; i < b->count; i++) {
        const agar_rolled *q = &b->notes[i];
        if (q->pitch != pitch) continue;
        for (int round = 0; round < 2; round++) {  // over the end of the track it goes on at the start
            double left = step_x(b, q->step - round * n), right = left + q->steps * b->step, over = x < left ? 1e9 : x >= right ? 1e6 + x - right : x - left;
            if (x >= left && x < right + beyond && over < best) { best = over; *found = *q; }
        }
    }
    return best < 1e9;
}

static double right_end(const agar_biblion *b, const agar_rolled *q, double x) {  // of the part the finger is on
    double right = step_x(b, q->step + q->steps);
    return x < step_x(b, q->step) ? right - track(b)->v[AP_STEPS] * b->step : right;
}

static void zoom(agar_biblion *b, double by_x, double by_y, double x, double y) {  // what is under x, y stays there
    double step = limit(b->step * by_x, b->aligned ? b->width / fmax(track(b)->v[AP_STEPS], 16) : 14, 160), row = limit(b->row * by_y, 14, fmax(48, rows_high(b) / 6)), old_x = b->x + x - PIANO, old_y = b->y + y - rows_from(b);
    b->x = old_x * step / b->step - (x - PIANO);
    b->y = old_y * row / b->row - (y - rows_from(b));
    b->step = step;
    b->row = row;
    b->own_size = true;
    lay_out(b);
}

static void push_button(agar_biblion *b, agar_core *c, int i) {
    if (i < B_VELOCITY) press(c, 96 + i);
    else if (i == B_VELOCITY) b->loud = !b->loud;
    else if (i == B_RECORD) agar_do(&c->from_screen, AGAR_DO_RECORD, 0);
    else if (i == B_MPE) agar_do(&c->from_screen, AGAR_DO_MPE, 0);
    else if (i == B_FREEZE) send(b, c, AGAR_ROLL_FREEZE, 0, 0, 0);
    else if (i == B_CLEAR) send(b, c, AGAR_ROLL_WIPE, 0, 0, 0);
    else if (i == B_UNDO) press(c, 112 + 9);
    else zoom(b, i == B_BIGGER ? 1.25 : .8, i == B_BIGGER ? 1.25 : .8, PIANO + steps_wide(b) / 2, rows_from(b) + rows_high(b) / 2);
}

static void down(agar_biblion *b, agar_core *c, double x, double y, double time) {
    b->from_x = b->at_x[0] = x; b->from_y = b->at_y[0] = y; b->from_time = b->moved_time = time;
    b->old_x = b->x; b->old_y = b->y;
    b->lifted = b->by_end = false;
    b->sent = -1;
    b->speed_x = b->speed_y = 0;
    if (y < bar(b)) {
        b->mode = OVER;
        for (int i = 0; i < BUTTONS; i++) {
            double left, wide;
            if (button(b, i, &left, &wide) && x >= left - 2 && x < left + wide + 2) { b->mode = ON_BUTTON; b->button = i; }
        }
    } else if (x < PIANO && y >= rows_from(b)) {
        b->mode = ON_KEYS;
        send(b, c, AGAR_ROLL_HEAR, 0, pitch_at(b, y), 0);
    } else if (y < rows_from(b)) {
        b->mode = ON_NUMBERS;
    } else if (note_at(b, x, y, b->loud ? 0 : 14, &b->note)) {
        double right = right_end(b, &b->note, x), wide = b->note.steps * b->step;
        b->mode = ON_NOTE;
        b->by_end = x > right - fmin(wide / 2, 26);
    } else {
        b->mode = ON_EMPTY;
    }
}

// A drag on a note has begun, or it was held long enough: from here on it is one gesture.
static void begin(agar_biblion *b, agar_core *c, int mode) {
    if (!b->lifted) send(b, c, AGAR_ROLL_START, b->note.step, b->note.pitch, 0);
    b->pick = b->note.step; b->pick_pitch = b->note.pitch;
    b->lifted = true;
    b->mode = mode;
}

static void drag_note(agar_biblion *b, agar_core *c) {
    double dx = b->at_x[0] - b->from_x + b->x - b->old_x, dy = b->at_y[0] - b->from_y + b->y - b->old_y;
    int n = track(b)->v[AP_STEPS], step = 0, pitch = 0, value = 0;
    if (b->mode == STRETCHING) value = (int)limit(round(b->note.steps + dx / b->step), 1, n);
    if (b->mode == LOUDER) value = (int)limit(round(b->note.velocity - dy * .8), 1, 127);
    if (b->mode == MOVING) {
        step = (int)limit(round(b->note.step + dx / b->step), 0, n - 1);
        pitch = pitch_at(b, b->top[127 - b->note.pitch] + pitch_h(b, b->note.pitch) / 2 + rows_from(b) - b->old_y + b->at_y[0] - b->from_y);
        value = step * 128 + pitch;
    }
    if (value == b->sent) return;
    b->sent = value;
    if (b->mode == MOVING) { b->pick = step; b->pick_pitch = pitch; }
    send(b, c, b->mode == MOVING ? AGAR_ROLL_MOVE : b->mode == STRETCHING ? AGAR_ROLL_LONG : AGAR_ROLL_LOUD, step, pitch, b->mode == MOVING ? 0 : value);
}

static void one_finger(agar_biblion *b, agar_core *c, double time) {
    double dx = b->at_x[0] - b->from_x, dy = b->at_y[0] - b->from_y;
    bool far = hypot(dx, dy) > SLOP, sideways = fabs(dx) > fabs(dy);
    if (b->mode == ON_NOTE && far) {
        if (b->loud) begin(b, c, LOUDER);
        else if (!b->lifted && sideways && (b->by_end || (b->note.steps == 1 && dx > 0))) begin(b, c, STRETCHING);
        else begin(b, c, MOVING);
        b->sent = b->mode == STRETCHING ? b->note.steps : b->mode == LOUDER ? b->note.velocity : b->note.step * 128 + b->note.pitch;
    }
    if ((b->mode == ON_EMPTY || b->mode == ON_KEYS || b->mode == ON_NUMBERS) && far) b->mode = SCROLLING;
    if (b->mode == SCROLLING) {
        double x = b->x, y = b->y, dt = fmax(time - b->moved_time, 1 / 240.);
        b->x = b->old_x - (b->from_x >= PIANO ? dx : 0);
        b->y = b->old_y - (b->from_y >= rows_from(b) ? dy : 0);
        lay_out(b);
        b->speed_x += ((b->x - x) / dt - b->speed_x) * .4;
        b->speed_y += ((b->y - y) / dt - b->speed_y) * .4;
        b->moved_time = time;
    }
    if (b->mode == STRETCHING || b->mode == MOVING || b->mode == LOUDER) drag_note(b, c);
}

static void two_fingers(agar_biblion *b) {
    double wide = fabs(b->at_x[0] - b->at_x[1]), high = fabs(b->at_y[0] - b->at_y[1]), mx = (b->at_x[0] + b->at_x[1]) / 2, my = (b->at_y[0] + b->at_y[1]) / 2;
    bool across = b->spread_x > b->spread_y * .6, along = b->spread_y > b->spread_x * .6;  // in one direction, or both
    b->x -= mx - b->from_x;
    b->y -= my - b->from_y;
    b->from_x = mx; b->from_y = my;
    zoom(b, across ? b->old_step * wide / b->spread_x / b->step : 1, along ? b->old_row * high / b->spread_y / b->row : 1, mx, my);
}

void agar_biblion_finger(agar_biblion *b, agar_core *c, int phase, int finger, double x, double y, double time) {
    if (finger < 0 || finger > 1 || b->width < 1) return;
    b->at_x[finger] = x; b->at_y[finger] = y;
    if (phase == AGAR_FINGER_DOWN) {
        b->fingers |= 1 << finger;
        if (b->fingers != 3) { down(b, c, x, y, time); return; }
        if (b->lifted) send(b, c, AGAR_ROLL_CANCEL, 0, 0, 0);  // a second finger means zoom, not this note
        b->lifted = false;
        b->mode = PINCHING;
        b->from_x = (b->at_x[0] + b->at_x[1]) / 2; b->from_y = (b->at_y[0] + b->at_y[1]) / 2;
        b->spread_x = fmax(fabs(b->at_x[0] - b->at_x[1]), 20); b->spread_y = fmax(fabs(b->at_y[0] - b->at_y[1]), 20);
        b->old_step = b->step; b->old_row = b->row;
        return;
    }
    if (!(b->fingers >> finger & 1)) return;
    if (phase == AGAR_FINGER_MOVE) {
        if (b->mode == PINCHING) two_fingers(b); else if (!finger || b->fingers != 3) { b->at_x[0] = x; b->at_y[0] = y; one_finger(b, c, time); }
        return;
    }
    b->fingers &= ~(1 << finger);
    if (b->mode == PINCHING) b->mode = OVER;
    if (b->mode == IN_MENU) { agar_do(&c->from_screen, AGAR_DO_LET_GO, 0); b->mode = IDLE; b->lifted = false; return; }
    if (b->mode == OVER) { if (!b->fingers) b->mode = IDLE; return; }
    bool tapped = phase == AGAR_FINGER_UP;
    if (b->lifted) send(b, c, tapped ? AGAR_ROLL_END : AGAR_ROLL_CANCEL, 0, 0, 0);
    else if (tapped && b->mode == ON_NOTE && !b->loud) {
        bool picked = b->pick == b->note.step && b->pick_pitch == b->note.pitch;
        b->pick = b->note.step; b->pick_pitch = b->note.pitch;
        if (b->aligned && !b->note.made && !picked) { send(b, c, AGAR_ROLL_START, b->note.step, b->note.pitch, 0); send(b, c, AGAR_ROLL_END, 0, 0, 0); }  // yours: picked first, the next tap takes it away
        else { send(b, c, AGAR_ROLL_TAP, b->note.step, b->note.pitch, 0); if (!b->note.made) b->pick = -1; }
    }
    else if (tapped && b->mode == ON_NOTE) { send(b, c, AGAR_ROLL_START, b->note.step, b->note.pitch, 0); send(b, c, AGAR_ROLL_END, 0, 0, 0); }  // says its velocity
    else if (tapped && b->mode == ON_EMPTY) {
        int step = (int)floor((x - PIANO + b->x) / b->step);
        if (step >= 0 && step < track(b)->v[AP_STEPS]) { b->pick = step; b->pick_pitch = pitch_at(b, y); send(b, c, AGAR_ROLL_TAP, step, pitch_at(b, y), 0); }
    } else if (tapped && b->mode == ON_BUTTON) {
        double left, wide;
        if (button(b, b->button, &left, &wide) && x >= left - 12 && x < left + wide + 12 && y < bar(b) + 12) push_button(b, c, b->button);
    }
    if (b->mode != SCROLLING || time - b->moved_time > .08) b->speed_x = b->speed_y = 0;
    b->lifted = false;
    b->mode = IDLE;
}

void agar_biblion_wait(agar_biblion *b, agar_core *c, double time) {
    if (b->mode == ON_NOTE && !b->lifted && b->fingers == 1 && time - b->from_time >= LIFT) { send(b, c, AGAR_ROLL_MENU, b->note.step, b->note.pitch, 0); b->mode = IN_MENU; }
    if (b->mode != MOVING && b->mode != STRETCHING) return;
    double near = 12, x = b->at_x[0], y = b->at_y[0], old_x = b->x, old_y = b->y;  // at the edge the roll comes along
    if (x > b->width - near) b->x += 9;
    if (x < PIANO + near && b->mode == MOVING) b->x -= 9;
    if (b->mode == MOVING && y > b->height - near) b->y += 7;
    if (b->mode == MOVING && y < rows_from(b) + near) b->y -= 7;
    lay_out(b);
    if (b->x != old_x || b->y != old_y) drag_note(b, c);
}

// ---------------------------------------------------------------- the picture
// The colors are the grid's: rows as on the Keys page, drawn notes orange and pink, what Pulses made light blue,
// velocity red. What Pulses made is hollow as well.

typedef struct { agar_mark *out; int count; } picture;

static uint32_t grid_color(int hue, int level) {  // like ScreenColor in plugin/AgarViews.m
    uint8_t rgb[3];
    uint32_t v = 0;
    agar_color_rgb(AGAR_COLOR(hue, level), rgb);
    for (int i = 0; i < 3; i++) v = v << 8 | (uint32_t)lround((.12 + pow(rgb[i] / 210., .6) * .88) * 255);
    return v << 8 | 0xFF;
}

static agar_mark *box(picture *p, double x, double y, double w, double h, uint32_t fill) {
    static agar_mark spare;
    if (p->count == AGAR_SHAPES) return &spare;
    p->out[p->count] = (agar_mark){.x = (float)x, .y = (float)y, .w = (float)w, .h = (float)h, .fill = fill};
    return &p->out[p->count++];
}
static void words(agar_mark *s, const char *text, double size, uint32_t ink) {
    snprintf(s->text, sizeof s->text, "%s", text);
    s->size = (float)size;
    s->ink = ink;
}

static int hue_of(const agar_biblion *b, int pitch) {
    return pitch % 12 == track(b)->v[AP_ROOT] ? 3 : 11;
}

static void draw_rows(const agar_biblion *b, picture *p) {
    double end = fmin(step_x(b, track(b)->v[AP_STEPS]), b->width), len = AGAR_DIVISIONS[track(b)->v[AP_DIVISION]];
    for (int pitch = 127; pitch >= 0; pitch--) {
        double y = pitch_y(b, pitch), h = pitch_h(b, pitch);
        int hue = hue_of(b, pitch);
        if (y + h <= rows_from(b) || y >= b->height || !fits(b, pitch)) continue;
        if (!b->aligned) { box(p, PIANO, y + .5, end - PIANO, h - 1, grid_color(hue, hue == 1 || hue == 3 ? 2 : 1)); continue; }
        for (int step = 0; step < track(b)->v[AP_STEPS]; step++) {  // keys, like the grid's
            double x = step_x(b, step);
            if (x + b->step > 0 && x < b->width) box(p, x + 2, y + 2, b->step - 4, h - 4, grid_color(hue, hue == 3 ? step % 4 ? 1 : 2 : step % 4 ? 1 : 2))->round = (float)fmin(8, b->step / 5);
        }
    }
    if (b->aligned) return;
    for (int step = 0; step <= track(b)->v[AP_STEPS]; step++) {
        double x = step_x(b, step);
        if (x < PIANO - 1 || x > b->width) continue;
        box(p, x - .5, rows_from(b), 1, rows_high(b), 0x000000A0);
    }
    for (double at = 0; at < track(b)->v[AP_STEPS] * len + 1e-6; at += 4) {  // beats, and bars thicker
        double x = step_x(b, at / len);
        bool whole = fmod(at + 1e-6, 16) < 1e-3;
        if (x >= PIANO - 1 && x <= b->width) box(p, x - (whole ? 1.5 : .5), rows_from(b), whole ? 3 : 1, rows_high(b), whole ? 0xFFFFFFB0 : 0xFFFFFF60);
    }
}

static void draw_others(const agar_biblion *b, const agar_core *c, picture *p) {  // the other tracks, at the same place in the song
    const agar_track *mine = track(b);
    double len = AGAR_DIVISIONS[mine->v[AP_DIVISION]], from = atomic_load(&c->running) ? atomic_load(&c->pass_start[b->song.cur]) : 0, to = from + mine->v[AP_STEPS] * len;
    agar_rolled list[AGAR_ROLLED];
    for (int i = 0; i < AGAR_TRACKS; i++) {
        const agar_track *t = &b->song.p.t[i];
        bool back = atomic_load(&c->backwards[b->song.cur]) && atomic_load(&c->running);
        double each = AGAR_DIVISIONS[t->v[AP_DIVISION]], loop = AGAR_LENGTHS[t->v[AP_LENGTH]];
        if (i == b->song.cur || t->mute) continue;
        int count = agar_roll_notes(c, t, i, list), n = t->v[AP_STEPS];
        long per = isinf(loop) ? 0 : (long)ceil(loop / each - 1e-6), k = per ? (long)floor(from / loop + 1e-9) * per : (long)floor(from / each + 1e-9);
        for (long end = k + 4000; count && k < end && p->count < AGAR_SHAPES / 2; k++) {
            double at = per ? (double)(k / per) * loop + (double)(k % per) * each : (double)k * each, x = step_x(b, (at - from) / len);
            int step = agar_step_at(t, (int)((per ? k % per : k) % n), agar_pass_number(t, at));
            if (at >= to || (!back && x > b->width)) break;
            for (int q = 0; q < count; q++) {
                double y = pitch_y(b, list[q].pitch), h = pitch_h(b, list[q].pitch), w = fmax(list[q].length, .2) * each / len * b->step;
                if (back) x = step_x(b, mine->v[AP_STEPS] - (at - from) / len) - w;  // my track runs from right to left
                if (list[q].step != step || list[q].rests || h < 1 || x + w < PIANO || y + h < rows_from(b) || y > b->height) continue;
                box(p, fmax(x, PIANO), y + h * .5 - 2.5, w - fmax(PIANO - x, 0) - 1, 5, 0xFFFFFF70)->round = 2;
            }
        }
    }
}

static void draw_note(const agar_biblion *b, const agar_core *c, picture *p, const agar_rolled *q, const agar_lesson *lesson, int now) {
    int n = track(b)->v[AP_STEPS];
    double y = pitch_y(b, q->pitch) + 1, h = pitch_h(b, q->pitch) - 2, wide = q->steps * b->step, heard = q->length * b->step;
    bool sounds = now >= 0 && ((atomic_load(&c->backwards[b->song.cur]) ? q->step - now : now - q->step) + n) % n < q->steps && atomic_load(&c->sounding[q->pitch]) >> b->song.cur & 1;
    uint32_t color = grid_color(q->changed ? HUE_CHANGED : q->made ? 9 : 2, q->rests ? 3 : 7);  // dark: silent this time, because of Rounds or Fill
    char text[8];
    if (y + h < rows_from(b) || y > b->height) return;
    if (b->loud) snprintf(text, sizeof text, "%d", q->velocity); else agar_spelled(lesson, q->pitch, text);
    if (!b->loud && b->step < 34) text[strcspn(text, "-0123456789")] = 0;  // the piano says which octave
    for (int round = 0; round < 2; round++) {  // over the end of the track it goes on at the start
        double x = step_x(b, q->step - round * n) + 1, end = fmin(x + wide - 2, step_x(b, n) - 1), first = fmin(b->step, wide) - 2;
        if (round && q->step + fmax(q->steps, q->length) <= n) break;
        if (heard > wide + 1) {  // Sustain makes it longer than it is drawn
            double to = fmin(x + heard - 2, step_x(b, n) - 1);
            if (to > end) box(p, end - 3, y + h * .4, to - end + 3, h * .2, color);
        }
        if (end < PIANO || x > b->width) continue;
        agar_mark *s = box(p, x, y, end - x, h, b->loud || q->made ? 0x101616FF : grid_color(14, q->rests ? 1 : 5));
        s->round = 5; s->line = 2.5f; s->edge = color;
        if (b->loud) {
            if (!round) box(p, x + 3, y + 3, (first - 6) * q->velocity / 127, h - 6, grid_color(HUE_FEEL, 6))->round = 3;
        } else if (!q->made && !round) {
            box(p, x, y, first, h, color)->round = 5;
        }
        if (heard < wide - 1 && !q->made && !b->loud) box(p, fmax(x, x + heard - 2), y, fmax(end - fmax(x, x + heard - 2), 0), h, 0x101616A0)->round = 5;  // Sustain makes it shorter
        if (sounds) { s = box(p, x, y, round ? end - x : first, h, 0xFFFFFFFF); s->round = 5; }
        if (q->curve && !round && !b->loud) {  // how it was bent, as a dotted line. The furthest bend fills the row
            const agar_curve *is = &c->curves[q->curve];
            double len = AGAR_DIVISIONS[track(b)->v[AP_DIVISION]], most = 8192 / 96., from = q->steps > 1 ? x + first + 3 : x + 3;
            for (int i = 0; i < is->count && i < AGAR_POINTS; i++) most = fmax(most, abs(is->p[i].bend - 8192));
            for (double at = from; at < end - 4 && p->count < AGAR_SHAPES - 600; at += 5)
                box(p, at, y + h * (q->steps > 1 ? .5 : .16) - 1.7 - (agar_curve_at(is, (at - x) / b->step * len).bend - 8192) / most * h * (q->steps > 1 ? .36 : .1), 3.4, 3.4, 0x000000FF)->round = 1.7f;
        }
        if (b->aligned && b->pick == q->step && b->pick_pitch == q->pitch) { s = box(p, x - 1, y - 1, end - x + 2, h + 2, 0); s->round = 6; s->line = 3; s->edge = 0xFFFFFFFF; }
        if (!round && h >= SMALLEST + 1 && first >= 22) {
            s = box(p, x, y, first, h, 0);
            words(s, text, limit(h * .62, SMALLEST, 18), sounds || (!q->made && !b->loud && !q->rests) ? 0x000000FF : 0xFFFFFFFF);
        }
    }
}

// What is heard and can't be seen in the notes: drawn notes that Voicing, Style or Range move, as hollow ones behind the
// others, and repeats, as ticks at the lower edge of their row.
static void draw_heard(const agar_biblion *b, const agar_core *c, picture *p, bool repeats) {
    const agar_track *t = track(b);
    agar_heard list[AGAR_ROLLED];
    double len = AGAR_DIVISIONS[t->v[AP_DIVISION]];
    bool running = atomic_load(&c->running);
    int count = agar_pass(t, running ? atomic_load(&c->pass_start[b->song.cur]) : 0, running ? atomic_load(&c->pass_walk[b->song.cur]) : 0, atomic_load(&c->fill), true, list, AGAR_ROLLED);
    for (int i = 0; i < count; i++) {
        bool seen = (list[i].done > 0) != repeats, own = agar_own(t, list[i].step);
        for (int k = 0; k < b->count && !repeats && !seen; k++) seen = b->notes[k].step == list[i].step && b->notes[k].pitch == list[i].pitch;
        bool back = agar_backwards(t, running ? agar_pass_number(t, atomic_load(&c->pass_start[b->song.cur])) : 0);
        if (list[i].rests && running) continue;
        double x = step_x(b, list[i].done ? (back ? t->v[AP_STEPS] - list[i].at / len : list[i].at / len) : list[i].step), y = pitch_y(b, list[i].pitch), h = pitch_h(b, list[i].pitch);
        if (seen || x < PIANO - 6 || x > b->width || y + h < rows_from(b) || y > b->height) continue;
        agar_mark *s = repeats ? box(p, x, y + h - 7, 5, 6, 0xFFFFFFFF) : box(p, x + 1, y + h * .2, limit(list[i].length / len * b->step - 2, 5, b->step - 2), h * .6, 0x101616C0);
        s->round = repeats ? 1 : 3; s->line = repeats ? 1 : 1.5f; s->edge = repeats ? 0x000000FF : grid_color(own ? 2 : 9, 7);
    }
}

static void draw_numbers(const agar_biblion *b, picture *p) {
    int n = track(b)->v[AP_STEPS], every = 1;
    double beat = 4 / AGAR_DIVISIONS[track(b)->v[AP_DIVISION]];
    if (beat >= 2 && beat == floor(beat)) every = (int)beat;
    while (every * b->step < 30) every *= 2;
    box(p, 0, bar(b), b->width, NUMBERS, 0x1C2121FF);
    for (int step = 0; step < n; step += every) {
        char text[8];
        double x = step_x(b, step);
        if (x < PIANO - 1 || x > b->width - 20) continue;
        snprintf(text, sizeof text, "%d", step + 1);
        words(box(p, x, bar(b), 28, NUMBERS, 0), text, 14, 0xFFFFFFFF);
    }
}

static void draw_names(const agar_biblion *b, picture *p, const agar_lesson *lesson) {  // on the first key of each row, if no note is there
    for (int pitch = 127; pitch >= 0; pitch--) {
        double y = pitch_y(b, pitch), h = pitch_h(b, pitch), w = fmin(b->step, 60) - 4;
        if (h < 20 || y + h / 2 < 0 || y + h / 2 > b->height || w < 24) continue;
        bool covered = false;
        for (int i = 0; i < b->count; i++) {
            double x = step_x(b, b->notes[i].step), n = track(b)->v[AP_STEPS] * b->step;
            covered |= b->notes[i].pitch == pitch && ((x < w && x + b->notes[i].steps * b->step > 2) || (x - n < w && x - n + b->notes[i].steps * b->step > 2));
        }
        const agar_degree *d = agar_find_degree(lesson, pitch % 12);
        char name[8];
        if (covered || !d) continue;
        agar_spelled(lesson, pitch, name);
        words(box(p, 2, y + h * .08, w, h * .46, 0), name, limit(h * .34, SMALLEST, 19), 0xFFFFFFFF);
        words(box(p, 2, y + h * .5, w, h * .4, 0), d->shortname, limit(h * .32, SMALLEST, 18), 0xFFFFFFFF);
    }
}

static void draw_piano(const agar_biblion *b, const agar_core *c, picture *p, const agar_lesson *lesson) {
    box(p, 0, rows_from(b), PIANO, rows_high(b), 0x1C2121FF);
    for (int pitch = 127; pitch >= 0; pitch--) {
        double y = pitch_y(b, pitch), h = pitch_h(b, pitch);
        if (y + h <= rows_from(b) || y >= b->height) continue;
        bool white = 0xAB5 >> pitch % 12 & 1, sounds = atomic_load(&c->sounding[pitch]) >> b->song.cur & 1;
        agar_mark *s = box(p, 0, y + .5, PIANO - 9, h - 1, sounds ? grid_color(2, 7) : white ? 0xE9E6DEFF : 0x050708FF);
        s->round = 2;
        if (!fits(b, pitch)) { s->w = PIANO - (white ? 9 : 22); continue; }
        if (h >= SMALLEST + 1) {
            char name[8];
            agar_spelled(lesson, pitch, name);
            words(s, name, limit(h * .62, SMALLEST, 17), white || sounds ? 0x000000FF : 0xFFFFFFFF);
        }
        box(p, PIANO - 8, y + .5, 7, h - 1, grid_color(hue_of(b, pitch), 6));
    }
    box(p, 0, bar(b), PIANO, NUMBERS, 0x1C2121FF);  // over the numbers, and over a key that sticks out
}

static void draw_buttons(const agar_biblion *b, picture *p) {
    static const char *const NAMES[BUTTONS] = {"1", "2", "3", "4", "5", "6", "7", "Velocity", "Rec", "Freeze", "Clear", "Undo", "MPE", "-", "+"};
    static const int HUES[BUTTONS] = {9, 9, 9, 9, 9, 9, 9, 1, 1, 13, 2, 10, 13, 5, 5};
    for (int i = 0; i < BUTTONS; i++) {
        double x, w;
        if (!button(b, i, &x, &w)) break;
        const agar_track *t = &b->song.p.t[i < AGAR_TRACKS ? i : 0];
        int hue = HUES[i], level = 3;
        bool on = i == b->song.cur || (i == B_VELOCITY && b->loud) || (i == B_RECORD && b->song.recording) || (i == B_MPE && track(b)->mpe);
        if (i < AGAR_TRACKS && on) hue = 2;
        if (i < AGAR_TRACKS && t->mute) hue = 0;
        if (on) level = t->mute && i < AGAR_TRACKS ? 5 : 7;
        if (i == B_UNDO && !b->song.undos) level = 1;
        agar_mark *s = box(p, x, 1, w, bar(b) - 10, grid_color(hue, level));
        s->round = 7;
        s->button = i < AGAR_TRACKS ? 0 : on ? 2 : 1;
        words(s, NAMES[i], i >= B_SMALLER ? 22 : 15, on && (hue || t->mute) && i != B_VELOCITY && i != B_RECORD ? 0x000000FF : 0xFFFFFFFF);
    }
}

int agar_biblion_shapes(const agar_biblion *b, const agar_core *c, agar_mark out[AGAR_SHAPES]) {
    picture p = {out, 0};
    const agar_track *t = track(b);
    agar_lesson lesson;
    if (b->width < 1 || b->height < 1 || !b->step) return 0;
    agar_teach(&b->song, &lesson);
    int cut, cut_to;
    agar_unheard(t, &cut, &cut_to);
    int now = atomic_load(&c->at_step[b->song.cur]);
    box(&p, 0, bar(b), b->width, b->height - bar(b), b->aligned ? 0 : 0x141818FF);  // the first shape: the dark plate. The buttons stand above it, on the page
    draw_rows(b, &p);
    draw_others(b, c, &p);
    draw_heard(b, c, &p, false);
    for (int i = 0; i < b->count; i++) if (b->notes[i].made) draw_note(b, c, &p, &b->notes[i], &lesson, now);
    for (int i = 0; i < b->count; i++) if (!b->notes[i].made) draw_note(b, c, &p, &b->notes[i], &lesson, now);
    draw_heard(b, c, &p, true);
    if (cut < cut_to) {  // never heard: Length starts the track over before
        double x = fmax(step_x(b, cut), PIANO), end = fmin(step_x(b, cut_to), b->width);
        if (end > x) box(&p, x, rows_from(b), end - x, rows_high(b), 0x141818B8);
    }
    if (b->aligned) { draw_names(b, &p, &lesson); return p.count; }
    if (b->song.view == AV_ROLL) {  // what the grid shows
        int from = (int)limit(b->song.window, 0, (t->v[AP_STEPS] - 1) / 16) * 16, low = agar_nearest((int)limit(b->song.roll_low, 0, 127), agar_scale(t)), high = agar_shift(low, 5, agar_scale(t));
        if (low >= 0 && high < 128) {
            double x = step_x(b, from), y = pitch_y(b, high);
            agar_mark *s = box(&p, x, y, step_x(b, fmin(from + 16, t->v[AP_STEPS])) - x, pitch_y(b, low) + pitch_h(b, low) - y, 0);
            s->round = 6; s->line = 2.5f; s->edge = grid_color(13, 7);
        }
    }
    draw_numbers(b, &p);
    draw_piano(b, c, &p, &lesson);
    draw_buttons(b, &p);
    return p.count;
}

double agar_biblion_playhead(const agar_biblion *b, const agar_core *c, double *top, double *bottom) {
    const agar_track *t = track(b);
    double loop = AGAR_LENGTHS[t->v[AP_LENGTH]], at = atomic_load(&c->place);
    if (atomic_load(&c->at_step[b->song.cur]) < 0 || b->width < 1) return -1;
    if (!isinf(loop)) at -= floor(at / loop) * loop;
    at /= AGAR_DIVISIONS[t->v[AP_DIVISION]];
    at -= floor(at / t->v[AP_STEPS]) * t->v[AP_STEPS];
    double x = step_x(b, atomic_load(&c->backwards[b->song.cur]) ? t->v[AP_STEPS] - at : at);
    *top = rows_from(b);
    *bottom = b->height;
    return x < PIANO || x > b->width ? -1 : x;
}
