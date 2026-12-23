// Which lit keys do nothing, and which dark ones do something, on every page. Dark is meant to say: not usable now.
//   gcc -std=gnu11 -O2 -w core/*.c tools/usable.c -lm -o /tmp/usable && /tmp/usable
#include "../core/agar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; (void)b; }
static agar_core *c, *kept;
static agar_song s;
static agar_cell k[128];
static void run(double t) { for (int i = 0; i < t * 48000 / 256; i++) agar_render(c, 256, 48000, 120, 0, false, emit, 0); }
static void press(int key, int hold) { agar_key(&c->from_link, key, 1); run(hold ? .4 : .006); agar_key(&c->from_link, key, 0); run(.006); }
static void quiet(agar_song *q) { memset(q->title, 0, sizeof q->title); memset(q->detail, 0, sizeof q->detail); q->undos = 0; }
static void page(const char *name) {
    static agar_song a, b;
    c->dirty = true; run(.01); agar_look(c, &s); agar_view(c, &s, k);
    int hues = 0, lit = 0; unsigned h = 0, up = 0;
    for (int i = 0; i < 128; i++) if (k[i].color) { lit++; h |= 1u << k[i].color / 8; if (i < 112) up |= 1u << k[i].color / 8; }
    printf("%-14s lit %3d, colors %2d, without row 8 %2d.", name, lit, __builtin_popcount(h), __builtin_popcount(up));
    memcpy(kept, c, sizeof *c);
    for (int key = 0; key < 128; key++) {
        bool did = false;
        for (int hold = 0; hold < 2 && !did; hold++) {
            memcpy(c, kept, sizeof *c); a = c->song; quiet(&a);
            int was = atomic_load(&c->running), fill = atomic_load(&c->fill);
            agar_key(&c->from_link, key, 1); run(.006); did |= c->live_note[key] >= 0; agar_key(&c->from_link, key, 0); run(.006);
            if (hold) { memcpy(c, kept, sizeof *c); press(key, 1); }
            b = c->song; quiet(&b);
            did |= memcmp(&a, &b, sizeof a) || was != atomic_load(&c->running) || fill != atomic_load(&c->fill);
        }
        if (did != !!k[key].color) printf("  %s%d.%d %s", did ? "DARK " : "", key / 16 + 1, key % 16 + 1, k[key].label);
    }
    memcpy(c, kept, sizeof *c);
    puts("");
}
int main(void) {
    static const char *P[16] = {"Steps","Pulses","Division","Cycles","Repeats","Time","Voicing","Range","Velocity","Sustain","Random","Timing","Pitch","Scale","Channel","When"};
    c = malloc(sizeof *c); kept = malloc(sizeof *c); agar_init(c); run(.1);
    page("Euclid");
    for (int i = 0; i < 16; i++) { press(80 + i, 1); page(P[i]); }
    press(122, 0); press(80 + 8, 0); page("Mix"); press(122, 0); press(122, 0); page("All tracks"); press(123, 0); page("Biblion"); press(124, 0); page("Keys"); press(114, 0); page("Patterns"); press(120, 0); page("Tempo"); press(119, 0); page("Length");
    press(122, 0); press(118, 0); press(0, 0); press(118, 0); page("Step picked"); press(0, 0); press(0, 1); page("Note menu");
    return 0;
}
