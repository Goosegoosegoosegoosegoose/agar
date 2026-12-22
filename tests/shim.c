#include "../core/agar.h"
#include <stdlib.h>
static int notes;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)b; if (!cable) notes++; }
void *shim_new(void) { agar_core *c = malloc(sizeof *c); agar_init(c); return c; }
void shim_picture(agar_core *c, double t, uint8_t *o) { agar_picture(c, t, o); }
void shim_lights(agar_core *c, double t, agar_send s) { uint8_t p[128]; agar_picture(c, t, p); agar_lights(c, p, s, 0); }
void shim_key(agar_core *c, int k, int d) { agar_key(&c->from_link, k, d); }
int shim_render(agar_core *c) { notes = 0; agar_render(c, 512, 48000, 120, 0, false, emit, 0); return notes; }
