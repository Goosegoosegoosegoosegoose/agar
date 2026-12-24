// The sounds of Petri: 20 voices, 8 sounds. For the plugin and for the page in the browser. One thread: the audio thread.
#ifndef AGAR_VOICES_H
#define AGAR_VOICES_H
#ifdef __cplusplus
extern "C" {
#endif
typedef struct voices voices;
voices *voices_new(float rate);
void voices_free(voices *v);
void voices_model(voices *v, int sound, int model);              // sound: a track, 0-7. model: agar_sound.model, -1 for none
void voices_set(voices *v, int sound, int setting, float value);  // setting: 0 Harmonics to 7 Level, value: 0-1
// A MIDI message. cable: 0 plain notes, 2 MPE, 3 an instrument that is played right now. sound matters only for the start of a note
void voices_midi(voices *v, int cable, int sound, int a, int b, int c);
void voices_range(voices *v, int cable, float half_steps);        // how far a bend goes: 2, 48 and 48 at first
void voices_quiet(voices *v, int sound);                          // ends the notes of this sound, of all for -1
int voices_playing(const voices *v);
void voices_render(voices *v, int from, int n);                   // makes n samples, from..from+n of voices_out. 2048 at most
float *voices_out(voices *v, int which);                          // 0 left, 1 right, 2 the part that goes to a room
#ifdef __cplusplus
}
#endif
#endif
