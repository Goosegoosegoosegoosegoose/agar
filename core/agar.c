// The link to the grid: queues, colors, and sending only what changed.
#include "agar.h"
#include <string.h>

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

// Queue entries: a key is key | 0x100 if down. A knob has the top bit set, a button on the screen the one below it,
// the roll on the screen the one below that (see agar_roll in roll.c).
bool agar_key(agar_ring *r, int key, bool is_down) {
    if (key < 0 || key >= AGAR_KEYS) return false;
    return agar_ring_push(r, (uint32_t)key | (is_down ? 0x100u : 0));
}

bool agar_knob(agar_ring *r, int which, int phase, int value) {
    return agar_ring_push(r, 0x80000000u | (uint32_t)(which & 1) << 16 | (uint32_t)(phase & 3) << 17 | (uint16_t)(int16_t)value);
}

bool agar_do(agar_ring *r, int command, int value) {
    return agar_ring_push(r, 0x40000000u | (uint32_t)(command & 0xFF) << 16 | (uint16_t)(int16_t)value);
}

// 0001, phase 2 bits, parameter 6 bits, then the value.
bool agar_turn(agar_ring *r, int param, int phase, int value) {
    if (param < 0 || param >= AP_COUNT) return false;
    return agar_ring_push(r, 1u << 28 | (uint32_t)(phase & 3) << 26 | (uint32_t)param << 20 | (uint16_t)(int16_t)value);
}

bool agar_key_message(agar_core *c, agar_ring *r, const uint8_t b[3]) {
    bool old = atomic_load(&c->old_script) && (b[0] == AGAR_ST_OLD_KEYON || b[0] == AGAR_ST_OLD_KEYOFF);
    if (b[0] != AGAR_ST_KEY && !old) return false;
    agar_key(r, b[1], b[0] != AGAR_ST_OLD_KEYOFF && b[2] > 0);
    return true;
}

bool agar_host_midi(agar_core *c, const uint8_t *b, int len) {
    return len >= 3 && (agar_key_message(c, &c->from_host, b) || b[0] == AGAR_ST_CMD);
}

int agar_lights(agar_core *c, const agar_cell want[AGAR_KEYS], agar_send send, void *ctx) {
    int n = 0;
    for (int k = 0; k < AGAR_KEYS; k++) {
        if (c->shown_valid && c->shown[k] == want[k].color) continue;
        uint8_t b[3] = {AGAR_ST_COLOR, (uint8_t)k, want[k].color};
        send(ctx, b);
        c->shown[k] = want[k].color;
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
