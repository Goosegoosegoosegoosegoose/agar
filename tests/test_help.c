// Help: every key that is lit on any page is explained, and the page fits in every window. And what the Scale page says and plays.
#include "../core/window.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c; static agar_window w; static agar_biblion roll; static agar_song s; static agar_cell cells[AGAR_KEYS]; static agar_picture p;
static double wide = 872, high = 519, now; static int notes;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; notes += b[0] >> 4 == 9 && b[2]; }
static void run(double t) { for (int i = 0; i < t * 48000 / 256 + 1; i++) agar_render(c, 256, 48000, 120, 0, false, emit, NULL); }
#define S (&c->song)
#define T(i) (c->song.p.t[i])
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("test_help line %d: %s   [%s | %s]\n", __LINE__, #__VA_ARGS__, c->song.title, c->song.detail); exit(1); } } while (0)
static void frame(void) { run(.01); now += 1 / 30.; memset(cells, 0, sizeof cells); agar_look(c, &s); agar_view(c, &s, cells); agar_window_show(&w, c, &s, cells, wide, high, now); agar_window_draw(&w, c, &p); }
static void tap(int k) { agar_key(&c->from_link, k, 1); run(.01); agar_key(&c->from_link, k, 0); run(.01); }
static void hold(int k) { agar_key(&c->from_link, k, 1); run(.45); agar_key(&c->from_link, k, 0); run(.01); }
static void reset(void) { agar_free(c); agar_init(c); memset(&roll, 0, sizeof roll); roll.aligned = true; agar_biblion_init(&roll); agar_window_init(&w, &roll); run(.05); }
enum { PAR = 80, TRK = 96, CTL = 112, CLEAR = 117, CTRL = 118, UNDO = 121, EUCLID = 122, PETRI = 124, HELP = 113, BIB = 123 };
static void touch(int index) { const agar_zone *z = NULL; for (int i = 0; i < w.zones; i++) if (w.zone[i].index == index) z = &w.zone[i]; CHECK(z); double x = z->x + z->w / 2, y = z->y + z->h / 2; agar_window_finger(&w, c, AGAR_FINGER_DOWN, 0, x, y, now); frame(); agar_window_finger(&w, c, AGAR_FINGER_UP, 0, x, y, now); frame(); }

static double smallest = 99;
static void explained(const char *page) {
    static const double SIZES[][2] = {{872, 519}, {740, 900}, {1000, 700}, {400, 640}, {1300, 900}, {640, 400}};
    agar_help_item list[AGAR_HELP]; char title[40];
    frame(); int count = agar_help(&s, list, title); CHECK(count >= 1 && count < AGAR_HELP && title[0]);
    int covered[128] = {0}; for (int i = 0; i < count; i++) { CHECK(list[i].name[0] && list[i].text[0] && strlen(list[i].text) < sizeof list[i].text - 1 && list[i].row >= 1 && list[i].row + list[i].rows <= 8 && list[i].from >= 1 && list[i].to <= 16 && list[i].from <= list[i].to); for (int r = 0; r < list[i].rows; r++) for (int x = list[i].from; x <= list[i].to; x++) covered[(list[i].row - 1 + r) * 16 + x - 1]++; }
    for (int k = 0; k < 112; k++) { if (covered[k] > 1 || (cells[k].color && !covered[k])) { printf("%s: row %d key %d \"%s\" is in %d blocks\n", page, k / 16 + 1, k % 16 + 1, cells[k].label, covered[k]); exit(1); } }
    for (int k = 0; k < 128; k++) { agar_help_item q; agar_help_key(&s, cells, k, &q); if (!q.name[0] || !q.text[0] || (cells[k].color && !strcmp(q.name, "Free key"))) { printf("%s: nothing about row %d key %d \"%s\"\n", page, k / 16 + 1, k % 16 + 1, cells[k].label); exit(1); } }
    agar_key(&c->from_screen, AGAR_HELP_KEY, true); agar_key(&c->from_screen, AGAR_HELP_KEY, false); frame();
    for (int z = 0; z < 6; z++) for (int l = 0; l < 3; l++) {
        wide = SIZES[z][0]; high = SIZES[z][1]; w.help_list = l; w.help_key = -1; frame(); CHECK(w.page == PAGE_HELP && p.count < AGAR_INKS);
        for (int i = 0; i < p.count; i++) { const agar_ink *q = &p.ink[i]; if (q->x < -3 || q->x + q->w > wide + 3 || q->y < -3 || q->y + q->h > high + 5) { printf("%s, %g x %g, list %d: \"%s\" sticks out: %g %g %g %g\n", page, wide, high, l, q->text, q->x, q->y, q->w, q->h); exit(1); } if (q->text[0] && z < 3 && q->size < smallest) smallest = q->size; }
    }
    wide = 872; high = 519; w.help_list = 0; agar_key(&c->from_screen, AGAR_HELP_KEY, true); agar_key(&c->from_screen, AGAR_HELP_KEY, false); frame(); frame(); CHECK(!s.help && w.page != PAGE_HELP);
}

int main(void) {
    static const char *const P[16] = {"Steps", "Pulses", "Division", "Cycles", "Repeats", "Time", "Voicing", "Range", "Velocity", "Sustain", "Random", "Timing", "Pitch", "Scale", "Channel", "When"};
    c = calloc(1, sizeof *c); agar_init(c);
    reset(); explained("Euclid");
    for (int i = 0; i < 16; i++) { reset(); T(0).v[AP_CYCLES] = 4; hold(PAR + i); CHECK(S->view == AV_PAGE); explained(P[i]); tap(PAR + i); tap(PAR + i); if (S->view == AV_MIX) explained(P[i]); }
    reset(); tap(EUCLID); explained("All tracks"); tap(BIB); explained("Biblion"); tap(PETRI); explained("Keys"); hold(PETRI); explained("Learn"); tap(3); explained("A theory page"); tap(PETRI); tap(EUCLID); tap(114); explained("Patterns"); tap(120); explained("Tempo"); tap(119); explained("Length");
    reset(); hold(0); CHECK(S->view == AV_NOTE); explained("The note menu"); reset(); tap(CTRL); tap(0); explained("A picked step"); tap(CLEAR); explained("Copy");
    for (int g = 0; g < 4; g++) { reset(); tap(PETRI); tap(PETRI); tap(64 + g * 4 + 1); CHECK(S->learn.mode > LEARN_PAGE); explained("A game"); }
    // the button: held as long as it is held, tapped until the next tap. The page below goes on, keys can be read about
    reset(); hold(PAR + 13); frame(); agar_key(&c->from_screen, AGAR_HELP_KEY, true); frame(); CHECK(w.page == PAGE_HELP); for (int i = 0; i < 40; i++) frame(); agar_key(&c->from_screen, AGAR_HELP_KEY, false); frame(); frame(); CHECK(w.page == PAGE_GRID);
    agar_key(&c->from_screen, AGAR_HELP_KEY, true); frame(); agar_key(&c->from_screen, AGAR_HELP_KEY, false); frame(); frame(); CHECK(w.page == PAGE_HELP); int scale = T(0).v[AP_SCALE]; touch(1); CHECK(w.help_key == 1 && T(0).v[AP_SCALE] == scale); bool said = false; for (int i = 0; i < p.count; i++) said |= !strcmp(p.ink[i].text, "Scale: Major"); CHECK(said); touch(202); CHECK(w.help_list == 2); touch(5); CHECK(w.help_list == 0 && w.help_key == 5); 
    // a key of the grid is explained and does nothing, held or tapped. The iPad's tabs still change the page
    int undos = S->undos; tap(3); frame(); CHECK(w.help_key == 3 && T(0).v[AP_SCALE] == scale && !strcmp(S->title, "Scale: Penta")); hold(PAR + 1); hold(16 + 2); tap(EUCLID); frame(); CHECK(S->view == AV_PAGE && S->par == 13 && S->undos == undos && w.help_key == EUCLID && !strcmp(S->title, "Euclid")); tap(112); CHECK(atomic_load(&c->running)); tap(112); agar_window_tab(&w, c, 1); frame(); CHECK(S->view == AV_TRACKS && w.page == PAGE_HELP); tap(HELP); frame(); CHECK(!S->help && w.page == PAGE_TRACKS); tap(EUCLID); CHECK(S->view == AV_STEPS);
    agar_key(&c->from_link, HELP, 1); run(.01); CHECK(S->help); tap(0); CHECK(S->help_key == 0); run(.4); agar_key(&c->from_link, HELP, 0); run(.01); CHECK(!S->help); int hits = T(0).v[AP_PULSES]; CHECK(hits == T(0).v[AP_PULSES]);
    // the key is yellow on every page
    int all[] = {EUCLID, 114, 120, 119, PETRI, BIB, PAR + 3}; for (int i = 0; i < 7; i++) { tap(all[i]); frame(); CHECK(cells[HELP].color == AGAR_COLOR(3, 7) && !strcmp(cells[HELP].label, "Help")); }
    // the Scale page says what moved, and plays it while the music is stopped
    reset(); T(0).note_count = 3; T(0).notes[0] = 57; T(0).notes[1] = 60; T(0).notes[2] = 64; T(0).v[AP_PULSES] = 4; T(0).v[AP_VOICING] = T(0).v[AP_STYLE] = 0; hold(PAR + 13); notes = 0; tap(1); run(.1); CHECK(!strcmp(S->title, "Scale Major") && !strcmp(S->detail, "1 of 3 notes of track 1 moved: C4 to C#4") && notes == 3); tap(2); tap(11); CHECK(!strcmp(S->detail, "All 3 notes of track 1 fit, so it sounds the same")); frame(); for (int i = 64; i < 80; i++) CHECK(!cells[i].color); notes = 0; tap(64 + 1); CHECK(T(0).v[AP_SCALE] == 11 && !notes);
    T(0).note_count = 1; tap(5); CHECK(strstr(S->detail, "The 1 note of track 1 fits")); tap(48 + 1); CHECK(T(0).v[AP_SCALE] == 7);
    printf("help: all checks pass. The smallest letters in a window of 740 or more: %.1f\n", smallest); agar_free(c); free(c); return 0;
}
