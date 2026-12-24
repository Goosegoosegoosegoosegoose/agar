// The plugin's window below its title: three modes on the grid's own rows and columns. Where everything is, what it looks
// like and what a finger does, without the iPad. plugin/AgarBoard.m only draws the list and passes on the touches.
//
//   Euclid    a strip of the 16 steps with their notes, four parameters with a picture and knobs each, rows 6, 7 and 8
//             or all tracks, rows 1-7 as on the grid. A parameter that is held shows its page, all 8 rows as on the grid
//   Biblion   the roll (core/biblion.c, a view of its own) on rows 1-6, with Euclid's knobs and the picked note below
//             On an MPE track the picked note's bend, pressure and slide can be drawn anew on a page of their own
//   Petri     rows 1-6 as on the grid with the scale below. Or the map of theory and games, Train, and Look up: every interval, every degree
//
// The bottom rows are the grid's own keys, in its colors. One thread: the screen's.
#ifndef AGAR_WINDOW_H
#define AGAR_WINDOW_H
#include "biblion.h"

enum { INK_BOX, INK_LINE, INK_ARC, INK_SHAPE, INK_PAPER };  // PAPER: a box drawn by hand
enum { FONT_KEYS, FONT_HAND, FONT_BOLD, FONT_GREEK };  // the iPad's own, Patrick Hand, the same but thicker, Cinzel
// A color is 0xRRGGBBAA. If AA is 0 it is one of the theme's: AGAR_THEME(AgarInk). 0 is nothing.
#define AGAR_THEME(paint) ((uint32_t)((paint) + 1) << 8)
typedef struct {
    uint8_t kind, font, align, lines;    // align: 0 left, 1 middle, 2 right. lines: 1 shrinks to fit, 0 breaks the text into lines
    float x, y, w, h;                    // LINE: from x, y to w, h. ARC: its middle, its radius in w
    float round, line, from, to;         // from, to: of an ARC, clockwise from the top
    uint32_t fill, edge, ink;
    float size;
    int16_t first, points;               // of a SHAPE
    char text[260];
} agar_ink;
#define AGAR_INKS 1000
#define AGAR_INK_POINTS 3200
typedef struct { int count, points; agar_ink ink[AGAR_INKS]; float point[AGAR_INK_POINTS][2]; } agar_picture;

enum { PETRI_KEYS, PETRI_INTERVALS, PETRI_DEGREES, PETRI_LEARN };  // INTERVALS, DEGREES: the tab Look up. LEARN: Map and Train, and what is opened from there
enum { PAGE_COLUMNS, PAGE_GRID, PAGE_TRACKS, PAGE_ROLL, PAGE_KEYS, PAGE_FACTS, PAGE_LEARN, PAGE_CURVE, PAGE_HELP, PAGE_MAP };  // LEARN: a page or a game, the host shows it. MAP: the map, its lists and the exercises by ear
#define AGAR_WINDOW_FINGERS 10
typedef struct { uint8_t what; int16_t index; float x, y, w, h; } agar_zone;
typedef struct {
    agar_song song;
    agar_cell cell[AGAR_KEYS];
    double width, height, time;
    int page, petri, look, interval, degree;  // look: which of the two Look up shows
    int help_list;                        // it lists 0 this page, 1 rows 5 to 7, 2 row 8
    int help_key, help_asked;             // the key that is explained, -1: none. The song's count when we last looked
    uint8_t lesson;                       // what was open on the grid when we last looked
    agar_field field[AGAR_FIELDS];        // of the map, or the answers to choose from
    int fields;
    char weak[120];                       // what is missed most
    int next_day[AGAR_COURSES], in_a_row; // Train: the first day of each course that isn't done, and days without a break
    agar_rolled notes[AGAR_ROLLED];
    int count, now, round;                // the step and the round of the track that play now
    bool fill;                            // the Fill key is on
    int64_t turn;                         // how many rounds there were before
    agar_heard heard[AGAR_ROLLED];        // what this round plays, with Random
    int heards;
    agar_zone zone[400];
    int zones;
    struct { uint8_t what; int16_t index; double x, y, from_x, from_y, time; int was, sent; } finger[AGAR_WINDOW_FINGERS];
    agar_biblion *roll;
    bool curve;                           // the curve of the picked note is open:
    int lane, zoom, curve_track;          // 0 bend, 1 pressure, 2 slide. How far the bend reaches: 0 a little, 2 all the way
    agar_curve drawn;                     // as it is on the screen
    bool ours, waits;                     // it was changed here. It still has to be sent
    uint16_t was;                         // the note's curve before that,
    double sent_at;
    double plot[4], plot_long;            // where it is drawn, and how long the note is, in 16ths
} agar_window;

void agar_window_init(agar_window *w, agar_biblion *roll);
void agar_window_show(agar_window *w, agar_core *c, const agar_song *song, const agar_cell *cells, double width, double height, double time);
void agar_window_finger(agar_window *w, agar_core *c, int phase, int finger, double x, double y, double time);  // finger 0-9
void agar_window_draw(agar_window *w, const agar_core *c, agar_picture *out);
void agar_window_room(const agar_window *w, double out[4]);  // x, y, width, height for the roll or the lessons
// The buttons at the top right. Returns how many. on: which are lit, one bit each.
int agar_window_tabs(const agar_window *w, const char *names[4], unsigned *on);
void agar_window_tab(agar_window *w, agar_core *c, int tab);
#endif
