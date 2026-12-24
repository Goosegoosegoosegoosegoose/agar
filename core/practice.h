// For practice.c, map.c and ear.c only: what every exercise needs. Audio thread, except where it says otherwise.
#ifndef AGAR_PRACTICE_H
#define AGAR_PRACTICE_H
#include "agar.h"

enum { THEN_NOTHING, THEN_ASK, THEN_PHRASE, THEN_LISTEN, THEN_HEAR, THEN_AGAIN, THEN_GONE, THEN_LATE, THEN_SHUT, THEN_PART };

uint32_t agar_dice(agar_core *c, uint32_t sides);
int agar_choose(agar_core *c, int first, int count, unsigned allowed);  // of the memory's items: what was missed comes up most
void agar_right(agar_core *c, int item);
void agar_missed(agar_core *c, int item);
void agar_keep_memory(agar_core *c);                                    // others can read it, and the plugin saves it
void agar_later(agar_core *c, double seconds, int then);
double agar_second(agar_core *c);                                       // in 16ths
double agar_next_bar(agar_core *c);
int agar_loudness(const agar_core *c);
void agar_cue_note(agar_core *c, double at, int note, int velocity, double length, int event);  // ONLY_LIGHTS: no note
enum { ONLY_LIGHTS = -1, NEXT_CHORD = -2 };
void agar_wave(agar_core *c, int key);
void agar_shake(agar_core *c, int key);
void agar_put_cell(agar_cell *k, uint8_t color, const char *label, const char *under);  // any thread

// An answer there is: its column and row by ear, both from 0. level: the first one there that asks for it.
typedef struct { const char *name, *label, *about; uint8_t hue, level, x, y; const char *notes; } agar_choice;
enum { SET_NOTES, SET_INTERVALS, SET_SCALES, SET_MAJOR, SET_MINOR, SET_CHORDS, SET_NUMERALS, SET_MODES, SET_RHYTHMS };
const agar_choice *agar_answers(int set, bool minor, int *count);
int agar_read_steps(const char *notes, int out[16]);  // "0 4 7"

// ear.c: also what Hear, Name and Build have in common
void agar_ear_begin(agar_core *c);
void agar_ear_ask(agar_core *c);
void agar_ear_play(agar_core *c);                                       // the question, once more
void agar_ear_show(agar_core *c);                                       // tells the answer
bool agar_ear_key(agar_core *c, int key, int note);                     // true if the key is not a note
void agar_ear_words(const agar_song *s, agar_words *w);                 // any thread
void agar_ear_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);  // any thread
const char *agar_ear_item(int item, char out[32]);                      // what in the memory it is
void agar_solved(agar_core *c, double pause);                           // all of it is right. Then the next question
void agar_wrong(agar_core *c, int thing);                               // which of ear_thing it was about
void agar_part_done(agar_core *c);
void agar_tune_note(agar_tune *t, double at, int pitch, double length, int louder);
void agar_play_tune(agar_core *c, const agar_tune *t);
void agar_sound_rhythm(agar_core *c, int row);
uint16_t agar_nudge(agar_core *c, uint16_t row, int steps);             // the same rhythm with one hit a step away

// see.c
typedef struct { const char *name; uint8_t as, parts; int how; } agar_level;  // as: which answers there are. parts: how many of them
const agar_level *agar_see_levels(int mode, int subject);               // the last one has no name
void agar_see_ask(agar_core *c);
void agar_see_choose(agar_core *c, int choice);
bool agar_see_key(agar_core *c, int key, int pitch);
void agar_see_show(agar_core *c);
void agar_see_look(agar_core *c);                                       // a quick look begins
int agar_see_fields(const agar_song *s, agar_field out[AGAR_FIELDS]);
void agar_see_words(const agar_song *s, agar_words *w);
void agar_see_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);  // the question, or the keys to play
const char *agar_see_item(int item, char out[32]);
bool agar_see_shows(const agar_learn *l, int note);                     // this written note can be seen now
int agar_pitch(const agar_written *n);
enum { SEE_LOW = 1, SEE_BOTH = 2, SEE_RARE = 4, SEE_SIGN = 8, SEE_TURN = 16, SEE_RICH = 32, SEE_WIDE = 64, SEE_QUICK = 128, SEE_DOWN = 256, SEE_FAR = 512, SEE_ROOT = 1024, SEE_MINOR = 2048,
    SEE_PAIR = 4096, SEE_FIRST = 8192, SEE_THIRDS = 16384, SEE_EAR = 32768, SEE_ORDER = 65536, SEE_STAFF = 131072 };
#define SEE_TIME(tenths) ((tenths) << 20)  // so many tenths of a second for each question

bool agar_see_builds(const agar_learn *l);                              // you play its notes, or tap its steps
bool agar_has_staff(const agar_learn *l);                               // it can be switched to the staff
void agar_see_late(agar_core *c);                                       // the time is over
void agar_start_clock(agar_core *c, int how);
void agar_view_clock(const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);  // row 5
agar_name agar_usual_name(int pitch_class, bool flat);
void agar_chord_tune(agar_tune *t, double at, const agar_chord *h, double length);

// train.c
bool agar_train_open(agar_core *c, int what, int item);                 // LEARN_DAY, LEARN_PART. false: it is something else
bool agar_train_turn(agar_core *c, bool right);                         // a question is over. true: something else comes now, don't ask the next one
void agar_train_go_on(agar_core *c);                                    // to the next part
void agar_train_copy(agar_core *c);                                     // for the lights and the screen
void agar_train_seen(agar_core *c);
const agar_task *agar_task_now(const agar_core *c);                     // NULL if no day is open
void agar_open_item(agar_core *c, int mode, int item);
int agar_train_fields(const agar_song *s, const agar_memory *m, agar_field out[AGAR_FIELDS]);
void agar_train_view(const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);  // row 6 while a day or a race is on
int agar_memory_first(int mode, int subject, int *count);               // which items of the memory this exercise is about

// play.c
bool agar_in_play(const agar_learn *l);                                 // it is one of the games there
const agar_level *agar_play_levels(int subject);
void agar_play_ask(agar_core *c);
void agar_play_again(agar_core *c);
void agar_play_show(agar_core *c);
bool agar_play_key(agar_core *c, int key, int pitch);                   // true if the key is not a note
void agar_play_tick(agar_core *c);
void agar_play_shut(agar_core *c);
int agar_play_fields(const agar_song *s, agar_field out[AGAR_FIELDS]);
void agar_play_words(const agar_song *s, agar_words *w);
void agar_play_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);
// A row of boxes in the window: the chords to come, or the way round the circle.
enum { BOX_LATER, BOX_NOW, BOX_RIGHT, BOX_WRONG };
typedef struct { char name[12]; uint8_t state; } agar_box;
int agar_strip(const agar_song *s, agar_box out[AGAR_PARTS]);
#endif
