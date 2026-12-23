// Biblion on the screen: the same roll as on the grid. Where everything is, what a finger does and what to draw,
// without the iPad. plugin/AgarRollView.m only draws the shapes and passes on the touches. One thread: the screen's.
#ifndef AGAR_BIBLION_H
#define AGAR_BIBLION_H
#include "agar.h"

typedef struct {
    float x, y, w, h, round, line;  // line: how thick the edge is, 0 for none
    uint32_t fill, edge, ink;       // 0xRRGGBBAA
    float size;                     // of the text, in points, in the middle of the shape
    char text[12];
    uint8_t button;                 // a button that is no key of the grid: 1, or 2 when it is on. The view gives it its look
} agar_mark;
#define AGAR_SHAPES 2600

typedef struct {
    agar_song song;
    double width, height;                 // of the view, in points
    double step, row;                     // how wide a step is, how high a row of the scale. Rows between them are thin
    double x, y;                          // scrolled by this much
    bool own_size;                        // the user has zoomed
    bool loud;                            // Velocity is on: notes are dragged up and down
    int track;                            // the one that was shown last
    bool aligned;                         // no buttons, no piano: only keys, right above the grid's. Set it before agar_biblion_init
    int shown;                            // the part the grid showed last
    int pick, pick_pitch;                 // the note that is picked, by its step. -1 for none
    float top[129];                       // where the row of each pitch begins, counted from the highest
    agar_rolled notes[AGAR_ROLLED];
    int count;

    int mode, fingers, button;
    double at_x[2], at_y[2];              // the fingers now,
    double from_x, from_y, from_time;     // where the first one came down,
    double old_x, old_y, old_step, old_row, spread_x, spread_y;  // and how things were then
    bool lifted, by_end;
    agar_rolled note;                     // the one it is on
    int sent;                             // the last value sent, to send only changes
    double speed_x, speed_y, moved_time, last_time;  // scrolling on after the finger is gone
} agar_biblion;

enum { AGAR_FINGER_DOWN, AGAR_FINGER_MOVE, AGAR_FINGER_UP, AGAR_FINGER_CANCEL };

void agar_biblion_init(agar_biblion *b);
void agar_biblion_show(agar_biblion *b, const agar_core *c, const agar_song *song, double width, double height, double time);  // about 30 times a second
void agar_biblion_finger(agar_biblion *b, agar_core *c, int phase, int finger, double x, double y, double time);  // finger 0 or 1
void agar_biblion_wait(agar_biblion *b, agar_core *c, double time);  // about 30 times a second, also while no finger moves
int agar_biblion_shapes(const agar_biblion *b, const agar_core *c, agar_mark out[AGAR_SHAPES]);
double agar_biblion_playhead(const agar_biblion *b, const agar_core *c, double *top, double *bottom);  // its x, or -1. Apart, so nothing else is drawn again for it
bool agar_biblion_place(const agar_biblion *b, int step, int pitch, double *x, double *y);  // the middle of a cell. False if it can't be seen
#endif
