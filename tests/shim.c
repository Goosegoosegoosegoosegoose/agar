// A few plain functions, so Python can drive the core.
#include "../core/agar.h"
#include <stdlib.h>
static agar_song song;
static int notes;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; if (!cable && b[0] >> 4 == 9) notes++; }
void *shim_new(void) { agar_core *c = malloc(sizeof *c); agar_init(c); return c; }
void shim_view(agar_core *c, uint8_t *color, char *label) {
    agar_cell v[AGAR_KEYS];
    agar_read(c, &song);
    agar_view(c, &song, v);
    for (int k = 0; k < AGAR_KEYS; k++) { color[k] = v[k].color; for (int i = 0; i < 11; i++) label[k * 11 + i] = v[k].label[i]; }
}
int shim_cells(agar_core *c, agar_cell *v) {  // returns how many rows the open view has
    agar_read(c, &song);
    agar_view(c, &song, v);
    return agar_view_rows(&song);
}
void shim_do(agar_core *c, int command, int value) { agar_do(&c->from_screen, command, value); }
void shim_lights(agar_core *c, agar_send s) { agar_cell v[AGAR_KEYS]; agar_read(c, &song); agar_view(c, &song, v); agar_lights(c, v, s, 0); }
void shim_key(agar_core *c, int k, int d) { agar_key(&c->from_link, k, d); }
int shim_message(agar_core *c, const uint8_t *b) { return agar_key_message(c, &c->from_link, b); }
void shim_forget(agar_core *c) { agar_lights_forget(c); }
int shim_render(agar_core *c, double seconds, double *beat, int playing) {
    notes = 0;
    for (int i = 0; i < seconds * 48000 / 256; i++) { agar_render(c, 256, 48000, 120, *beat, playing, emit, 0); if (playing) *beat += 256 / 24000.; }
    return notes;
}
const char *shim_title(void) { return song.title; }
const char *shim_detail(void) { return song.detail; }
int shim_load(agar_core *c, const char *text, int n) { return agar_restore(c, text, n); }
void shim_host(agar_core *c, int plays, int pads) { atomic_store(&c->plays, plays); atomic_store(&c->pads, pads); }
