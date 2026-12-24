// Writes what the window shows as text, for tools/window.py. Usage: window WIDTH HEIGHT SCENE < song
#include "../core/window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; (void)b; }
static agar_core *c;
static agar_window w;
static agar_biblion roll = {.aligned = true};
static agar_song song;
static double beat, now;
static bool playing = true;
static double wide, high, room[4];
static void look(void) {
    agar_cell cells[AGAR_KEYS];
    memset(cells, 0, sizeof cells);
    for (int i = 0; i < 6; i++) { agar_render(c, 256, 48000, 120, beat, playing, emit, 0); if (playing) beat += 256 / 24000.; }
    now += 1 / 30.;
    agar_look(c, &song);
    agar_show(c, &song, cells);
    agar_window_show(&w, c, &song, cells, wide, high, now);
    agar_window_room(&w, room);
    if (w.page == PAGE_ROLL) { agar_biblion_wait(&roll, c, now); agar_biblion_show(&roll, c, &song, room[2], room[3], now); }
}
static void tap(int k, int frames) { agar_key(&c->from_link, k, true); while (frames--) look(); agar_key(&c->from_link, k, false); look(); look(); }
static void say(const char *t) { for (; *t; t++) putchar(*t == '\t' || *t == '\n' ? ' ' : *t); putchar('\n'); }
int main(int argc, char **argv) {
    static char text[1 << 18];
    static agar_picture p;
    static agar_mark m[AGAR_SHAPES];
    int n = (int)fread(text, 1, sizeof text, stdin);
    if (argc < 4) return 1;
    wide = atof(argv[1]); high = atof(argv[2]);
    c = calloc(1, sizeof *c);
    agar_init(c);
    if (!agar_restore(c, text, n)) return 1;
    agar_biblion_init(&roll);
    agar_window_init(&w, &roll);
    for (int i = 0; i < 40; i++) look();
    for (char *s = strtok(argv[3], ","); s; s = strtok(NULL, ",")) {  // k12: tap a key, h12: hold it, t1: a tab, d2=5: a command, x100=200: touch the window, l100=200: hold there, r100=200: touch the roll, c0: draw a wave into the open curve
        int a = atoi(s + 1), b = strchr(s, '=') ? atoi(strchr(s, '=') + 1) : 0;
        if (*s == 'k') tap(a, 1);
        if (*s == 'h') tap(a, 15);
        if (*s == 't') agar_window_tab(&w, c, a);
        if (*s == 'd') agar_do(&c->from_screen, a, b);
        if (*s == 'p') atomic_store(&c->plays, a);  // p1: a Petri with sounds
        if (*s == 'q') { tap(AGAR_HELP_KEY, 1); if (b || a) w.help_list = a, w.help_key = b ? b - 1 : -1; }  // q0: Help, q2: with row 8, q0=5: with key 4 explained
        if (*s == 's') playing = false;
        if (*s == 'x' || *s == 'l') { agar_window_draw(&w, c, &p); agar_window_finger(&w, c, AGAR_FINGER_DOWN, 0, a, b, now); for (int i = 0; i < (*s == 'l' ? 14 : 1); i++) look(); agar_window_finger(&w, c, AGAR_FINGER_UP, 0, a, b, now); }
        if (*s == 'c') agar_window_draw(&w, c, &p);
        if (*s == 'c') for (int i = 0; i <= 60; i++) { double at = i / 60., x = w.plot[0] + at * w.plot[2], y = w.plot[1] + (a ? 1 - at * .8 : .5 - .4 * sin(at * 9) * at) * w.plot[3]; agar_window_finger(&w, c, i ? AGAR_FINGER_MOVE : AGAR_FINGER_DOWN, 0, x, y, now); if (i == 60) agar_window_finger(&w, c, AGAR_FINGER_UP, 0, x, y, now); if (i % 5 == 0) look(); }
        if (*s == 'r') { agar_biblion_finger(&roll, c, AGAR_FINGER_DOWN, 0, a, b, now); look(); agar_biblion_finger(&roll, c, AGAR_FINGER_UP, 0, a, b, now); }
        look(); look();
    }
    look();
    agar_window_draw(&w, c, &p);
    const char *names[4];
    unsigned on;
    int tabs = agar_window_tabs(&w, names, &on);
    agar_head head;
    agar_headline(c, &song, &head);
    printf("title\t"); say(head.what);
    printf("detail\t"); say(head.where);
    uint8_t rgb[2][3];
    agar_color_rgb(AGAR_COLOR(head.hue, 3), rgb[0]);
    agar_color_rgb(AGAR_COLOR(head.hue, 6), rgb[1]);
    printf("answer\t%d", head.kind);
    for (int i = 0; i < 2; i++) { unsigned v = 0; for (int k = 0; k < 3; k++) v = v << 8 | (unsigned)lround((.12 + pow(rgb[i][k] / 210., .6) * .88) * 255); printf("\t%u", v << 8 | 255); }
    putchar('\n');
    for (int i = 0; i < tabs; i++) printf("tab\t%d\t%s\n", on >> i & 1, names[i]);
    printf("room\t%d\t%g\t%g\t%g\t%g\n", w.page, room[0], room[1], room[2], room[3]);
    for (int i = 0; i < p.count; i++) {
        agar_ink *q = &p.ink[i];
        printf("ink\t%d\t%d\t%d\t%d\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%g\t%u\t%u\t%u\t%g", q->kind, q->font, q->align, q->lines, q->x, q->y, q->w, q->h, q->round, q->line, q->from, q->to, q->fill, q->edge, q->ink, q->size);
        printf("\t"); for (int k = 0; k < q->points; k++) printf("%g,%g;", p.point[q->first + k][0], p.point[q->first + k][1]);
        printf("\t"); say(q->text);
    }
    if (w.page == PAGE_ROLL) for (int i = 0, count = agar_biblion_shapes(&roll, c, m); i < count; i++) {
        printf("mark\t%g\t%g\t%g\t%g\t%g\t%g\t%u\t%u\t%u\t%g\t", m[i].x, m[i].y, m[i].w, m[i].h, m[i].round, m[i].line, m[i].fill, m[i].edge, m[i].ink, m[i].size);
        say(m[i].text);
    }
    fprintf(stderr, "%d inks, %d points, %d zones\n", p.count, p.points, w.zones);
    return 0;
}
