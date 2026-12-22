#include "agar.h"
#include <math.h>
#include <string.h>

static const int PENTA[5] = {0, 3, 5, 7, 10};
static const int BASE_NOTE = 33;  // A1
static const int BEAT_NOTES[8] = {57, 60, 64, 67, 69, 67, 64, 60};

bool agar_ring_push(agar_ring *r, uint32_t v) {
    uint32_t h = atomic_load_explicit(&r->head, memory_order_relaxed);
    uint32_t t = atomic_load_explicit(&r->tail, memory_order_acquire);
    if (h - t >= AGAR_RING) return false;
    r->data[h % AGAR_RING] = v;
    atomic_store_explicit(&r->head, h + 1, memory_order_release);
    return true;
}

bool agar_ring_pop(agar_ring *r, uint32_t *v) {
    uint32_t t = atomic_load_explicit(&r->tail, memory_order_relaxed);
    uint32_t h = atomic_load_explicit(&r->head, memory_order_acquire);
    if (h == t) return false;
    *v = r->data[t % AGAR_RING];
    atomic_store_explicit(&r->tail, t + 1, memory_order_release);
    return true;
}

void agar_init(agar_core *c) {
    memset(c, 0, sizeof *c);
    for (int i = 0; i < AGAR_KEYS; i++) c->held_note[i] = -1;
    for (int i = 0; i < 32; i++) c->ringing[i].note = -1;
    c->last_step = INT64_MIN;
    atomic_store(&c->step, -1);
    atomic_store(&c->tempo_x100, 12000);
}

int agar_note_for_key(int key) {
    int x = key % 16, y = key / 16;
    if (key < 0 || key >= AGAR_KEYS || y == 7) return -1;
    int degree = x + (6 - y) * 3;
    return BASE_NOTE + 12 * (degree / 5) + PENTA[degree % 5];
}

bool agar_key(agar_ring *r, int key, bool is_down) {
    if (key < 0 || key >= AGAR_KEYS) return false;
    return agar_ring_push(r, (uint32_t)key | (is_down ? 0x100u : 0));
}

static void note(agar_emit emit, void *ctx, uint32_t frame, int n, int vel) {
    uint8_t b[3] = {(uint8_t)(vel ? 0x90 : 0x80), (uint8_t)n, (uint8_t)vel};
    emit(ctx, frame, AGAR_CABLE_NOTES, b);
}

static void press(agar_core *c, int key, bool is_down, uint32_t frame, agar_emit emit, void *ctx) {
    atomic_store(&c->down[key], is_down ? 1 : 0);
    if (key / 16 == 7) {
        if (!is_down) return;
        if (key % 16 == 0) atomic_store(&c->beat_on, !atomic_load(&c->beat_on));
        if (key % 16 == 1) atomic_store(&c->lights_mode, (atomic_load(&c->lights_mode) + 1) % 3);
        return;
    }
    if (c->held_note[key] >= 0) {  // let go, or pressed twice from two places
        note(emit, ctx, frame, c->held_note[key], 0);
        c->held_note[key] = -1;
    }
    if (is_down) {
        c->held_note[key] = agar_note_for_key(key);
        note(emit, ctx, frame, c->held_note[key], 100);
        atomic_fetch_add(&c->notes, 1);
    }
}

bool agar_host_midi(agar_core *c, const uint8_t *b, int len, uint32_t frame, agar_emit emit, void *ctx) {
    if (len < 3) return false;
    if (b[0] == AGAR_ST_KEYON || b[0] == AGAR_ST_KEYOFF) {
        if (b[1] < AGAR_KEYS) press(c, b[1], b[0] == AGAR_ST_KEYON && b[2] > 0, frame, emit, ctx);
        return true;
    }
    return b[0] == AGAR_ST_CMD;
}

void agar_silence(agar_core *c, agar_emit emit, void *ctx) {
    for (int i = 0; i < AGAR_KEYS; i++)
        if (c->held_note[i] >= 0) { note(emit, ctx, 0, c->held_note[i], 0); c->held_note[i] = -1; }
    for (int i = 0; i < 32; i++)
        if (c->ringing[i].note >= 0) { note(emit, ctx, 0, c->ringing[i].note, 0); c->ringing[i].note = -1; }
}

void agar_render(agar_core *c, uint32_t frames, double sr, double tempo, double beat, bool playing,
                 agar_emit emit, void *ctx) {
    if (sr <= 0) sr = 48000;
    if (!(tempo > 0)) tempo = 120;
    atomic_fetch_add(&c->blocks, 1);
    atomic_store(&c->tempo_x100, (uint32_t)(tempo * 100 + .5));
    atomic_store(&c->host_playing, playing);

    // Notes from the beat that end in this block. Before new ones, so a repeated note isn't cut short.
    for (int i = 0; i < 32; i++) {
        if (c->ringing[i].note < 0) continue;
        if (c->ringing[i].left < frames) {
            double at = c->ringing[i].left < 0 ? 0 : c->ringing[i].left;
            note(emit, ctx, (uint32_t)at, c->ringing[i].note, 0);
            c->ringing[i].note = -1;
        } else {
            c->ringing[i].left -= frames;
        }
    }

    uint32_t v;
    while (agar_ring_pop(&c->from_link, &v)) press(c, v & 0x7F, v & 0x100, 0, emit, ctx);
    while (agar_ring_pop(&c->from_screen, &v)) press(c, v & 0x7F, v & 0x100, 0, emit, ctx);

    double per_frame = tempo * 4 / 60 / sr;  // 16ths
    double pos = playing ? beat * 4 : c->free_pos;
    double end = pos + frames * per_frame;
    if (playing != c->was_playing || (c->last_step != INT64_MIN && fabs(pos - (double)c->last_step) > 4))
        c->last_step = INT64_MIN;  // started, stopped or jumped
    c->was_playing = playing;
    bool on = atomic_load(&c->beat_on);
    for (int64_t s = (int64_t)ceil(pos - 1e-6); (double)s < end - 1e-6; s++) {
        if (c->last_step != INT64_MIN && s <= c->last_step) continue;
        c->last_step = s;
        int step = (int)(((s % 16) + 16) % 16);
        atomic_store(&c->step, on ? step : -1);
        if (!on) continue;
        double at = ((double)s - pos) / per_frame;
        uint32_t frame = at < 0 ? 0 : (uint32_t)at;
        if (frame >= frames) frame = frames - 1;
        for (int i = 0; i < 32; i++) {
            if (c->ringing[i].note >= 0) continue;
            int n = BEAT_NOTES[step % 8];
            note(emit, ctx, frame, n, step % 4 == 0 ? 110 : 80);
            double off = at + .5 / per_frame;
            if (off < frames) {
                note(emit, ctx, (uint32_t)off, n, 0);
            } else {
                c->ringing[i].note = n;
                c->ringing[i].left = off - frames;
            }
            atomic_fetch_add(&c->beats, 1);
            break;
        }
    }
    if (!on) atomic_store(&c->step, -1);
    c->free_pos = playing ? end : fmod(end, 1 << 20);
    if (!playing && c->free_pos < pos) c->last_step = INT64_MIN;

    // Lights that travel through the host: a few per block, so no block gets crowded.
    for (int i = 0; i < 48 && agar_ring_pop(&c->to_grid, &v); i++) {
        uint8_t b[3] = {(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
        emit(ctx, 0, AGAR_CABLE_GRID, b);
    }
}

void agar_picture(agar_core *c, double t, uint8_t out[AGAR_KEYS]) {
    int mode = atomic_load(&c->lights_mode), step = atomic_load(&c->step);
    bool on = atomic_load(&c->beat_on);
    for (int k = 0; k < AGAR_KEYS; k++) {
        int x = k % 16, y = k / 16;
        uint8_t v = 0;
        if (y < 7) {
            if (mode == 0) {  // moving rainbow
                int hue = 1 + (int)fmod(x + y * .7 + t * 4, 15);
                double w = .5 + .5 * sin(x * .5 - y * .6 + t * 2);
                v = AGAR_COLOR(hue, 1 + (int)(w * 3.99));
            } else if (mode == 1) {  // every color at once: hue across, brightness down
                v = AGAR_COLOR(x, 7 - y);
            }
            if (atomic_load(&c->down[k])) v = AGAR_COLOR(0, 7);
        } else if (x == 0) {
            v = AGAR_COLOR(6, on ? 7 : 2);
        } else if (x == 1) {
            v = AGAR_COLOR(12, 3 + mode * 2);
        } else {
            v = on && step == x ? AGAR_COLOR(2, 7) : on ? AGAR_COLOR(9, x % 4 ? 1 : 3) : AGAR_COLOR(9, 1);
        }
        out[k] = v;
    }
}

int agar_lights(agar_core *c, const uint8_t want[AGAR_KEYS], agar_send send, void *ctx) {
    int n = 0;
    for (int k = 0; k < AGAR_KEYS; k++) {
        if (c->shown_valid && c->shown[k] == want[k]) continue;
        uint8_t b[3] = {AGAR_ST_COLOR, (uint8_t)k, want[k]};
        send(ctx, b);
        c->shown[k] = want[k];
        n++;
    }
    c->shown_valid = true;
    if (n) {
        uint8_t b[3] = {AGAR_ST_CMD, AGAR_CMD_SHOW, (uint8_t)(n > 127 ? 127 : n)};
        send(ctx, b);
    }
    return n;
}

void agar_lights_forget(agar_core *c) { c->shown_valid = false; }

// The same table is built in grid/agar.lua. tests/test_link.py checks that the two agree.
void agar_color_rgb(uint8_t color, uint8_t rgb[3]) {
    static const int LEVEL[8] = {6, 12, 22, 36, 58, 90, 140, 210};
    int hue = color / 8, v = LEVEL[color % 8];
    if (color == 0) { rgb[0] = rgb[1] = rgb[2] = 0; return; }
    if (hue == 0) { rgb[0] = rgb[1] = rgb[2] = (uint8_t)(v * 2 / 3); return; }
    int h = (hue - 1) * 24, sector = h / 60, f = h % 60, up = v * f / 60, down = v - up;
    int r = 0, g = 0, b = 0;
    switch (sector) {
        case 0: r = v; g = up; break;
        case 1: r = down; g = v; break;
        case 2: g = v; b = up; break;
        case 3: g = down; b = v; break;
        case 4: r = up; b = v; break;
        default: r = v; b = down; break;
    }
    rgb[0] = (uint8_t)r; rgb[1] = (uint8_t)g; rgb[2] = (uint8_t)b;
}
