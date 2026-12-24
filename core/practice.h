// For practice.c, map.c and ear.c only: what every exercise needs. Audio thread, except where it says otherwise.
#ifndef AGAR_PRACTICE_H
#define AGAR_PRACTICE_H
#include "agar.h"

enum { THEN_NOTHING, THEN_ASK, THEN_PHRASE, THEN_LISTEN, THEN_HEAR, THEN_AGAIN };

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

// ear.c
void agar_ear_begin(agar_core *c);
void agar_ear_ask(agar_core *c);
void agar_ear_play(agar_core *c);                                       // the question, once more
void agar_ear_show(agar_core *c);                                       // tells the answer
bool agar_ear_key(agar_core *c, int key, int note);                     // true if the key is not a note
void agar_ear_words(const agar_song *s, agar_words *w);                 // any thread
void agar_ear_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]);  // any thread
const char *agar_ear_item(int item, char out[32]);                      // what in the memory it is
#endif
