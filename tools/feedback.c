// What you see when something happens: every key on every page, tapped, held, and after Clear, Ctrl, Copy and Mute. And every knob.
// One line each: what it did, whether the pressed key and other keys changed their light, and what the window says.
//   gcc -std=gnu11 -O2 -w core/*.c tools/feedback.c -lm -o /tmp/feedback && /tmp/feedback < tests/song.txt > /tmp/feedback.tsv
#include "../core/window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; (void)b; }
static agar_core *c, *kept;
static agar_window w, w_kept;
static agar_biblion roll = {.aligned = true};
typedef struct { agar_song s; agar_head h; int flashes, red, address; agar_cell k[AGAR_KEYS], k2[AGAR_KEYS]; int running, fill, live, rec; agar_picture p; } look_;
static look_ a, b, d;
static void run(double t) { for (int i = 0; i < t * 48000 / 256; i++) agar_render(c, 256, 48000, 120, 0, false, emit, 0); }
static void look(look_ *l) {
    memset(l, 0, sizeof *l);
    uint32_t ms = atomic_load(&c->now_ms);
    atomic_store(&c->now_ms, 440);  // the same moment of every blinking light
    c->dirty = true;
    l->s = c->song;
    agar_look(c, &l->s);
    l->s = c->song;
    agar_view(c, &l->s, l->k);
    atomic_store(&c->now_ms, 660); agar_view(c, &l->s, l->k2); atomic_store(&c->now_ms, 440);  // blinking lights, the other half
    memcpy(&w, &w_kept, sizeof w);
    agar_window_show(&w, c, &l->s, l->k, 1000, 600, 1);
    agar_window_draw(&w, c, &l->p);
    atomic_store(&c->now_ms, ms);
    agar_headline(c, &l->s, &l->h);
    for (int i = 0; i < AGAR_KEYS; i++) { uint32_t at = atomic_load(&c->flash_ms[i]); if (at && ms - at < 460) { int f = atomic_load(&c->flash[i]) >> 8; l->flashes += f == 1; l->red += f == 2; l->address += f == 3; } }
    l->running = atomic_load(&c->running); l->fill = atomic_load(&c->fill); l->rec = c->song.recording;
}
static void tap(int key, double t) { agar_key(&c->from_link, key, 1); run(t); agar_key(&c->from_link, key, 0); run(.02); }
static const char *kind(const look_ *x, const look_ *y, bool sang) {
    const agar_song *p = &x->s, *q = &y->s;
    if (memcmp(&p->p, &q->p, sizeof p->p) || p->sheet != q->sheet || memcmp(p->full, q->full, sizeof p->full)) return "change";
    if (p->view != q->view || (q->view == AV_PAGE && p->par != q->par) || p->learn.mode != q->learn.mode || p->learn.item != q->learn.item || p->help != q->help) return "go";
    if (x->running != y->running || x->fill != y->fill || x->rec != y->rec) return "play";
    if (p->cur != q->cur || p->step != q->step || p->more_steps != q->more_steps || p->more_tracks != q->more_tracks) return "choose";
    if ((p->latch != q->latch && p->latch != LATCH_CLEAR) || p->temp != q->temp || p->copy != q->copy || p->staged != q->staged) return "mode";
    agar_song m = *p, n = *q;
    memset(m.title, 0, sizeof m.title); memset(m.detail, 0, sizeof m.detail); memset(n.title, 0, sizeof n.title); memset(n.detail, 0, sizeof n.detail);
    m.undos = n.undos = 0; m.latch = n.latch;
    m.help_asked = n.help_asked = m.help_key = n.help_key = 0;
    if (memcmp(&m, &n, sizeof m)) return "setting";
    return sang ? "sing" : "nothing";
}
static int inks(const look_ *x, const look_ *y) {
    int n = abs(x->p.count - y->p.count);
    for (int i = 0; i < x->p.count && i < y->p.count; i++) n += !!memcmp(&x->p.ink[i], &y->p.ink[i], sizeof(agar_ink));
    return n;
}
static bool other(const look_ *x, const look_ *y, int i) { return x->k[i].color != y->k[i].color || x->k2[i].color != y->k2[i].color; }
static void line(const char *page, const char *how, int key, bool sang, bool down) {
    int others = 0;
    for (int i = 0; i < 128; i++) others += i != key && i != 121 && other(&a, &b, i);  // Undo lights up after every change
    bool own = key >= 0 && other(&a, &b, key), words = strcmp(a.s.title, b.s.title) || strcmp(a.s.detail, b.s.detail);
    printf("%s\t%s\t%d\t%s\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\t%s\n", page, how, key, key < 0 ? "" : a.k[key].label, key < 0 ? 0 : a.k[key].color, kind(&a, &b, sang), own, others, words, down, inks(&a, &b), b.s.answer.number == a.s.answer.number ? b.h.kind ? 9 : 0 : b.h.kind, b.flashes, b.red, b.address, b.h.what, b.h.where);
}
static void page(const char *name) {
    static const char *const HOW[] = {"tap", "hold", "clear", "ctrl", "copy", "mute", "again"};
    run(.05);
    memcpy(&w_kept, &w, sizeof w);
    static agar_core *start;
    if (!start) start = malloc(sizeof *start);
    memcpy(start, c, sizeof *c);
    for (int key = 0; key < 128; key++) for (int how = 0; how < 7; how++) {
        memcpy(c, start, sizeof *c);
        if (key == 112 + 5 && how == 2) continue;
        if (how == 2 || how == 4) tap(112 + 5, .006);
        if (how == 3 || how == 4) tap(112 + 6, .006);
        if (how == 5) tap(112 + 4, .006);
        if (how == 6) tap(key, .006);
        run(.6);
        if (how > 4 && !(how == 6 ? key < 80 : key / 16 == 6)) continue;
        look(&a);
        agar_key(&c->from_link, key, 1); run(.006);
        bool sang = c->live_note[key] >= 0;
        look(&d);
        int down = 0;
        for (int i = 0; i < 128; i++) down |= other(&a, &d, i);
        down |= 2 * !!(strcmp(a.s.title, d.s.title) || strcmp(a.s.detail, d.s.detail));
        run(how == 1 ? .4 : .02);
        agar_key(&c->from_link, key, 0); run(.02);
        look(&b);
        line(name, HOW[how], key, sang, down);
    }
    memcpy(c, start, sizeof *c);
}
int main(void) {
    static const char *P[16] = {"Steps","Pulses","Division","Cycles","Repeats","Time","Voicing","Range","Velocity","Sustain","Random","Timing","Pitch","Scale","Channel","When"};
    static char text[1 << 18];
    int n = (int)fread(text, 1, sizeof text, stdin);
    c = malloc(sizeof *c); kept = malloc(sizeof *c); agar_init(c);
    atomic_store(&c->plays, 1); atomic_store(&c->pads, 1);
    agar_restore(c, text, n);
    agar_biblion_init(&roll); agar_window_init(&w, &roll); memcpy(&w_kept, &w, sizeof w);
    atomic_store(&c->running, 0); run(.2);
    memcpy(kept, c, sizeof *c);
#define BACK() (memcpy(c, kept, sizeof *c), run(.02))
    page("Euclid");
    for (int i = 0; i < 16; i++) { BACK(); tap(80 + i, .006); page(P[i]); }
    for (int i = 0; i < 16; i++) { BACK(); tap(80 + i, .5); if (c->song.view != AV_MIX) continue; char q[32]; snprintf(q, 32, "%s, all", P[i]); page(q); }
    BACK(); tap(122, .006); page("All tracks");
    BACK(); tap(123, .006); page("Biblion");
    BACK(); tap(124, .006); page("Petri");
    BACK(); tap(124, .5); page("Learn");
    BACK(); tap(114, .006); page("Patterns");
    BACK(); tap(120, .006); page("Tempo");
    BACK(); tap(119, .006); page("Length");
    BACK(); tap(103, .006); page("Sound");
    BACK(); tap(118, .006); tap(0, .006); tap(118, .006); page("Step picked");
    BACK(); tap(0, .5); page("Note menu");
    BACK(); tap(113, .006); page("Help");
    // Every knob, one step further
    for (int k = 0; k < AP_COUNT; k++) {
        BACK(); look(&a);
        int now = agar_get(&c->song.p.t[c->song.cur], k, -1), to = now < AGAR_PARAMS[k].hi ? now + 1 : now - 1;
        agar_turn(&c->from_screen, k, AGAR_KNOB_START, 0); agar_turn(&c->from_screen, k, AGAR_KNOB_TURN, to); agar_turn(&c->from_screen, k, AGAR_KNOB_END, 0); run(.02); look(&b);
        char q[48]; snprintf(q, sizeof q, "Knob %s", AGAR_PARAMS[k].name);
        line(q, "turn", -1, false, 0);
    }
    // Things that happen away from the page you see, or later
#define SCENE(name, before, what) do { BACK(); before; run(.6); look(&a); what; run(.05); look(&b); line(name, "scene", -1, false, 0); } while (0)
    SCENE("Undo a velocity, on the Scale page", (tap(88, .006), tap(64 + 3, .006), tap(88, .006), tap(93, .006)), tap(121, .006));
    SCENE("Undo a velocity, on its page", (tap(88, .006), tap(64 + 3, .006)), tap(121, .006));
    SCENE("Undo a mute of track 2", tap(105, .006), tap(121, .006));
    SCENE("Undo a cleared track 2, track 5 shown", (tap(117, .006), tap(97, .006)), tap(121, .006));
    SCENE("Clear track 2, track 5 shown", tap(117, .006), tap(97, .006));
    SCENE("Copy track 5 to 2: the first tap", (tap(118, .006), tap(117, .006)), tap(100, .006));
    SCENE("Copy track 5 to 2: the second tap", (tap(118, .006), tap(117, .006), tap(100, .006)), tap(97, .006));
    SCENE("Copy Scale to track 2: the second tap", (tap(118, .006), tap(117, .006), tap(93, .006)), tap(97, .006));
    SCENE("Velocity on tracks 5 and 2 together", (agar_key(&c->from_link, 100, 1), run(.01), tap(97, .006), agar_key(&c->from_link, 100, 0), run(.01)), tap(64 + 3, .006));
    SCENE("Temp ends", (tap(115, .006), tap(64 + 3, .006)), tap(115, .006));
    SCENE("Mutes that waited land", (tap(116, .006), tap(96, .006), tap(97, .006)), tap(116, .006));
    SCENE("A pattern is asked for, while it plays", (tap(112, .006), run(.3), tap(114, .006)), tap(2, .006));
    SCENE("The pattern comes in", (tap(112, .006), run(.3), tap(114, .006), tap(2, .006)), run(2.5));
    SCENE("The same, on the Euclid page", (tap(112, .006), run(.3), tap(114, .006), tap(2, .006), tap(122, .006)), run(2.5));
    SCENE("Recording starts", 0, tap(123, .5));
    SCENE("Layout", tap(124, .006), tap(127, .006));
    SCENE("Move in One position", tap(124, .006), tap(111, .006));
    SCENE("Fill", 0, tap(127, .006));
    SCENE("Screen: a sound from the list", 0, agar_do(&c->from_screen, AGAR_DO_SOUND, 4 << 8 | 9));
    SCENE("Screen: a sound's setting", 0, agar_do(&c->from_screen, AGAR_DO_SHAPE, 4 << 10 | 1 << 7 | 90));
    SCENE("Screen: MPE on", tap(123, .006), agar_do(&c->from_screen, AGAR_DO_MPE, 0));
    SCENE("Screen: Scale knob in Petri", tap(124, .006), agar_do(&c->from_screen, AGAR_DO_SCALE, 1));
    SCENE("Screen: Root knob in Petri", tap(124, .006), agar_do(&c->from_screen, AGAR_DO_ROOT, 2));
    SCENE("Screen: a round", (tap(83, .006), tap(3, .006)), agar_do(&c->from_screen, AGAR_DO_ROUND, 1));
    SCENE("Screen: Freeze", tap(123, .006), agar_roll(&c->from_screen, AGAR_ROLL_FREEZE, 4, 0, 0, 0));
    SCENE("Screen: Wipe", (tap(123, .006), agar_roll(&c->from_screen, AGAR_ROLL_FREEZE, 4, 0, 0, 0), run(.05)), agar_roll(&c->from_screen, AGAR_ROLL_WIPE, 4, 0, 0, 0));
    return 0;
}
