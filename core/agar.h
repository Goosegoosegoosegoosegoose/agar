// Agar core: the sequencer without the iPad. Plain C, so it can be tested on any computer.
//
//   agar.c    link to the grid, colors, lock-free queues
//   song.c    tracks and parameters: names, ranges, scales, saving
//   theory.c  what there is to learn about a scale
//   engine.c  turns tracks into notes, in time with the host
//   pages.c   what every key does and shows
//   learn.h   theory pages and practice games on the Keys page: lessons.c and practice.c
//   roll.c    Biblion, the piano roll: notes drawn on a track
//   window.h  the plugin's window: what it shows and what a finger does. biblion.h is its piano roll
//   record.c  recording an instrument into Biblion, with bend, pressure and slide
//   (Rounds, Fill and Direction: agar_due and agar_step_at in song.c)
//   pads.c    colors for the pads of an instrument
//   sounds.c  the sounds a track can have. What makes them is in dsp/
//   patterns.c  16 banks of 16 patterns, the rounds of a track (Cycles), and Random
//
// Threads: keys and knobs go into queues. The audio thread empties them, changes the song and plays it.
// Everyone else reads a published copy (agar_read), so nobody waits for anybody.
//
// Link between the plugin and the grid. All of it is key pressure (Ax), because a synth that hears it by accident
// has no note to apply it to and stays silent:
//   grid -> plugin   AD key 7F / AD key 00   key down / up        (key = row*16 + column, 0-127)
//                    AE cmd val              see AGAR_CMD_*
//   plugin -> grid   AF key color            color of one key     (color = hue*8 + brightness)
//                    AE cmd val              see AGAR_CMD_*
// Version 1 of the grid script sent its keys as notes, 9F key 7F / 8F key 00. Those are still understood.
#ifndef AGAR_H
#define AGAR_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AGAR_VERSION 2  // of the link, not of the plugin
#define AGAR_KEYS 128

#define AGAR_ST_KEY 0xAD
#define AGAR_ST_OLD_KEYON 0x9F
#define AGAR_ST_OLD_KEYOFF 0x8F
#define AGAR_ST_COLOR 0xAF
#define AGAR_ST_CMD 0xAE

enum {
    AGAR_CMD_SHOW = 1,   // plugin -> grid: show every color sent since the last SHOW
    AGAR_CMD_CLEAR = 2,  // plugin -> grid: all lights off
    AGAR_CMD_HELLO = 3,  // both ways. Value from the grid: version, +64 if it has per-key color
    AGAR_CMD_PING = 4,   // plugin -> grid, sent straight back
    AGAR_CMD_ALIVE = 5,  // plugin -> grid, about once a second
};

enum { AGAR_CABLE_NOTES = 0, AGAR_CABLE_GRID = 1, AGAR_CABLE_MPE = 2 };  // MPE tracks need 15 channels for themselves

typedef void (*agar_emit)(void *ctx, uint32_t frame, int cable, const uint8_t bytes[3]);
typedef void (*agar_send)(void *ctx, const uint8_t bytes[3]);

// One writer, one reader, no locks.
#define AGAR_RING 1024
typedef struct {
    _Atomic uint32_t head, tail;
    uint32_t data[AGAR_RING];
} agar_ring;
bool agar_ring_push(agar_ring *r, uint32_t v);
bool agar_ring_pop(agar_ring *r, uint32_t *v);

#include "learn.h"

// ---------------------------------------------------------------- the song

#define AGAR_TRACKS 7  // one per row, with the bottom row left for the control keys
#define AGAR_STEPS 64
#define AGAR_POOL 8  // notes in a track
#define AGAR_SCALES 19

enum {
    AP_STEPS, AP_PULSES, AP_ROTATE, AP_DIVISION, AP_CYCLES, AP_REPEATS, AP_RAMP, AP_TIME, AP_PACE, AP_VOICING, AP_STYLE,
    AP_RANGE, AP_PHRASE, AP_VELOCITY, AP_PROBABILITY, AP_SUSTAIN, AP_TIMING, AP_DELAY, AP_PITCH,
    AP_SCALE, AP_ROOT, AP_CHANNEL, AP_RANDOM, AP_LENGTH, AP_PHRASE_LENGTH, AP_TIMING_SPREAD, AP_TAIL, AP_ORDER,
    AP_RANDOM_VELOCITY, AP_RANDOM_SUSTAIN, AP_DRIFT, AP_DIRECTION, AP_ROUNDS, AP_FILL, AP_TIE,
    AP_SOUND, AP_HARMONICS, AP_TIMBRE, AP_MORPH, AP_DECAY, AP_HOLD, AP_COLOR, AP_BLEND, AP_LEVEL,  // the page behind the Sound key, in this order
    AP_COUNT
};
enum { AGAR_PLAIN, AGAR_TWO_SIDED, AGAR_CHOICE };

typedef struct {
    const char *id, *name;       // id is used in saved sessions: never change one
    int kind, lo, hi, normal;
    int lock;                    // place in a step's locks, -1 if it can't be set per step
    int key_count;
    int16_t keys[16];            // the values on the grid's Values row
    const char *const *choices;  // names, for AGAR_CHOICE
    const char *unit;
} agar_param;
extern const agar_param AGAR_PARAMS[AP_COUNT];

// What one step can have for itself.
enum { AL_VELOCITY, AL_PROBABILITY, AL_SUSTAIN, AL_REPEATS, AL_RAMP, AL_TIME, AL_PACE, AL_PITCH, AL_VOICING, AL_STYLE, AL_RANGE, AL_TIMING, AL_ROUNDS, AL_FILL, AL_TIE, AL_VALUES, AL_NOTES = AL_VALUES };
#define AGAR_ENDLESS 49  // repeats without end
enum { FORWARD, REVERSE, PING_PONG };
enum { FILL_ALWAYS, FILL_ONLY, FILL_NOT };  // plays always, only while Fill is on, only while it is off
#define AGAR_ONE_OF(which, count) ((count) * ((count) - 1) / 2 + (which) - 1)  // AP_ROUNDS: round 1-count of every count, 2-8. 0 is every round

typedef struct { uint8_t pitch, steps; int8_t louder; uint8_t zero; uint16_t curve; } agar_note;  // a step's own note: how many steps it lasts, its velocity next to the step's, and its curve (0: none). zero fills a gap, so notes can be compared

typedef struct {
    uint64_t cycle_has[16];  // which parameters each round has for itself, one bit each. See patterns.c
    int16_t v[AP_COUNT];
    uint16_t user_scale;     // 12 bits, counted from the root
    uint16_t more_channels;  // bit 0 = channel 1. AP_CHANNEL always plays as well
    uint16_t seed;           // Random
    uint8_t notes[AGAR_POOL], note_count, harmony_at, mute;
    uint8_t input, mpe;      // the channel it records from, 0 = any while the track is shown. mpe: every note has its own bend, pressure and slide
    // What a step has for itself goes by its place before rotation (agar_slot), so Rotate takes all of it along.
    int8_t hand[AGAR_STEPS];  // 1 placed by hand, -1 a generated hit taken out (Pulses no longer counts it), 0 untouched
    uint16_t locked[AGAR_STEPS];  // which AL_* are set for this step alone
    int16_t lock[AGAR_STEPS][AL_VALUES];
    agar_note lock_notes[AGAR_STEPS][AGAR_POOL];
    uint8_t lock_note_count[AGAR_STEPS];
    int16_t cycle[16][AP_COUNT];
    int16_t moved;           // only while a round is in the track (turned): how far its own root has moved the notes
    bool turned;
} agar_track;

typedef struct { agar_track t[AGAR_TRACKS]; } agar_pattern;
#define AGAR_SHEETS 256  // 16 banks of 16 patterns
typedef struct { agar_pattern p[AGAR_SHEETS]; } agar_library;  // about 11 MB, but only what is used takes real memory
#define AGAR_BLINK_MS 420  // what waits, or is held, is on this long and off this long
#define AGAR_WAIT_COUNT 6
extern const double AGAR_WAIT[AGAR_WAIT_COUNT];  // how long a new pattern may have to wait, in 16ths

// How a note was bent, pressed and slid while it was held. See record.c.
#define AGAR_POINTS 96
#define AGAR_CURVES 384  // number 0 is never used
typedef struct { uint16_t at, bend; uint8_t press, slide; } agar_point;  // at: 1/48 of a 16th. Between two points it glides
typedef struct { uint8_t count; agar_point p[AGAR_POINTS]; } agar_curve;
#define AGAR_NEUTRAL ((agar_point){0, 8192, 0, 64})

enum { AV_STEPS, AV_MIX, AV_PAGE, AV_LENGTH, AV_TRACKS, AV_KEYS, AV_ROLL, AV_PATTERNS, AV_TEMPO, AV_NOTE, AV_SOUND };
enum { REACH_NOTE, REACH_BEAT, REACH_BAR, REACH_NEXT, REACH_THREE, REACH_EVERY, REACH_TRACK, REACH_COUNT, KEY_SAME = REACH_COUNT };  // how far a change in the note menu goes
enum { HUE_RHYTHM = 8, HUE_RHYTHM_2 = 6, HUE_NOTES = 12, HUE_NOTES_2 = 10, HUE_FEEL = 2, HUE_FEEL_2 = 3, HUE_OUTPUT = 0, HUE_PICKED = 14, HUE_CHANGED = 6 };  // the four groups of parameters, with a color for what else is on their pages. A picked step, and one with settings of its own
enum { LATCH_NONE, LATCH_MUTE, LATCH_CLEAR, LATCH_CTRL, LATCH_COPY };  // Ctrl and Clear together copy
enum { COPY_NOTHING, COPY_TRACK, COPY_STEP, COPY_PARAM, COPY_SHEET };
enum { LIGHTS_POSITION, LIGHTS_SCALE, LIGHTS_CHORD, LIGHTS_ROOTS, LIGHTS_COUNT };  // in the order you practice them

typedef struct {  // the note menu, see note.c
    int from;                 // the view it was opened from
    int step, pitch, index;   // the note. pitch -1: everything on the step. index: which of the step's own notes it is, once it is one
    int param, reach;
    int amount, octaves;      // what is added
    int value;                // or what all of them get,
    bool has;                 // if one was chosen
    bool armed;               // the next tap on Next bar doubles the track
    bool same;                // only the held pitch, on
    uint64_t has_it;          // these steps
} agar_note_menu;

typedef struct { uint8_t color, calm; char label[16], under[5]; } agar_cell;  // calm: the color without what flashes as an answer

// What the last thing that was done has led to: one of four answers, the same on the grid, in the window and in the browser.
enum { AGAR_NO_ANSWER, AGAR_CHANGED, AGAR_ALREADY, AGAR_CANT, AGAR_WAITS };
enum { UNTIL_MUTES, UNTIL_SHEET, UNTIL_COPIED, UNTIL_ARMED };  // what ends a wait
typedef struct {
    uint8_t kind, hue, until;
    uint32_t at, number;               // by core.now_ms. How many answers there were
    char what[96], where[128];         // "Velocity 87 -> 95", with a real arrow. "Track 5"
    char calm[48], below[128];         // the title when there is no answer to show
    // Only while something is being done, from here on: hints for answer.c.
    uint8_t told, tint;                // the action knows which answer it is, and its color
    int8_t param, step, track, reset;  // it set this parameter, of this step (-1: what is chosen), of this track. reset: everything on this parameter's page
    char name[48], was[24], now[24];   // or it says itself what changed
    char who[64];                      // "Track 5, step 3 only"
} agar_answer;

typedef struct agar_song {
    agar_pattern p;
    int view, par, cur, step, window, latch, octave, chord;  // step -1 = the whole track
    uint64_t more_steps;                                     // chosen together with step
    uint16_t more_tracks;                                    // chosen together with cur
    int copy, copy_track, copy_what;                         // COPY_*, and the step or parameter
    int keys_octave;                                         // the Keys page, 0 = F#1 at the bottom left
    int point;                                               // an interval that is being shown there: its number + 1
    int lights, place;                                       // its layout (LIGHTS_*), and which hand position it shows
    int roll_low;                                            // the roll's lowest row, as a pitch
    agar_note_menu note;
    bool help;                                               // Help is open: keys are explained, not played
    int help_key, help_asked;                                // the last one, -1 for none. Counts them
    uint16_t staged;                                         // mutes that wait for the Mute key
    bool temp, recording;
    int undos;
    int sheet, next_sheet, bank;                             // the pattern that plays, the one that waits (-1: none), and the bank the page shows
    uint16_t full[16];                                       // which patterns hold something, a bank each. The one that plays: agar_sheet_full
    int wait;                                                // when a new pattern comes in, see AGAR_WAIT
    int count_in, count;                                     // bars counted before recording, and the beats that are left right now
    bool click;                                              // the count can be heard
    int cycle;                                               // the round that is being changed, -1 for all
    int in;                                                  // its values are in the tracks right now: its number + 1. Only while a key or knob is at work
    int16_t base[AGAR_TRACKS][AP_COUNT], came[AGAR_TRACKS][AP_COUNT];
    agar_learn learn;                                        // the theory page or game that is open. Not saved
    int plays;                                               // AGAR_PLAYS_*: what the host of this Petri can play. Not saved
    int pads;                                                // like agar_core.pads, for the Channel page
    int shape, sound_from;                                   // the Sound page: which setting row 5 has, and the view it was opened from
    char title[48], detail[128];                             // what was said last
    agar_answer answer;
} agar_song;

// Sounds, see sounds.c. A setting (shape) counts from Harmonics: AP_HARMONICS + shape.
enum { AGAR_PLAYS_NOTHING, AGAR_PLAYS_MODELS, AGAR_PLAYS_ALL };  // a plugin that only sends notes, one that has a sound, the page in the browser
typedef struct { const char *name; int model; const char *words[3]; int8_t normal[7]; int hue; const char *about; } agar_sound;  // model: -1 if it isn't one of dsp/. words: what Harmonics, Timbre and Morph are here
#define AGAR_SOUNDS 32
#define AGAR_BROWSER_SOUNDS 23  // from here on only the browser has them
#define AGAR_SETTINGS 8
extern const agar_sound AGAR_SOUND[AGAR_SOUNDS];
bool agar_sound_here(int plays, int sound);
const char *agar_sound_name(int plays, int sound);
bool agar_shape_here(int sound, int shape);
const char *agar_shape_words(int sound, int shape);
const char *agar_chord_name(int value);
void agar_set_sound(agar_track *t, int sound);
void agar_keep_sound(agar_track *to, const agar_track *from);
bool agar_is_sound(int param);
bool agar_sings(const agar_track *t);  // it has one clear pitch for every note: no drums, and none that plays a whole chord
void agar_first_sounds(agar_pattern *p);

void agar_track_reset(agar_track *t, int index);
void agar_song_reset(agar_song *s);
int agar_slot(const agar_track *t, int step);  // where this step's own things are kept
bool agar_changed(const agar_track *t, int step);  // does it have settings of its own? Notes and ties don't count
bool agar_own(const agar_track *t, int step);  // does it have notes of its own?
int agar_get(const agar_track *t, int param, int step);  // step -1 = the track's own value
void agar_set(agar_track *t, int param, int step, int value);
bool agar_hit(const agar_track *t, int step);
int agar_home(const agar_track *t);  // the root nearest to middle C
int agar_transpose(agar_track *t, int by);  // every note of the track, all by the same amount. Returns how far they went
int agar_pool(const agar_track *t, int step, int out[AGAR_POOL]);  // the notes, transposed and in the scale
void agar_set_pool(agar_track *t, int step, const int *heard, int count);
uint16_t agar_scale(const agar_track *t);              // pitch classes, bit 0 = C
int agar_nearest(int note, uint16_t scale);
void agar_sort(int *notes, int count);
int agar_shift(int note, int scale_steps, uint16_t scale);
void agar_format(int param, int value, char *out, size_t size);
extern const char *const AGAR_NOTE_NAMES[12];
extern const double AGAR_DIVISIONS[12], AGAR_LENGTHS[16];  // in 16ths
void agar_which_round(int value, int *which, int *count);  // the other way round
bool agar_backwards(const agar_track *t, int64_t pass);  // does this pass through its steps run from the last to the first?
int agar_step_at(const agar_track *t, int place, int64_t pass);  // the step that comes at this place of a pass
int64_t agar_pass_number(const agar_track *t, double start);  // which pass this place in the song is in
bool agar_tied(const agar_track *t, int step);  // it doesn't strike, it holds the note before it. agar_hit is false there
bool agar_struck(const agar_track *t, int step);  // a hit, or it would be one without its tie
double agar_held(const agar_track *t, double start, bool fill);  // how much longer ties hold what the step at this place in the song plays, in 16ths
bool agar_due(const agar_track *t, int step, int64_t round, bool fill);  // do Rounds and Fill let it play?
void agar_unheard(const agar_track *t, int *from, int *to);  // the steps that Length never gets to
double agar_phrase(int shape, double x);  // x 0-1 over the whole length, result -1 to 1
int agar_save(const agar_song *s, char *out, int size);     // returns the length, or -1 if it doesn't fit
bool agar_load(agar_song *s, const char *text, int length);  // leaves s alone if it isn't a saved song
// The same with the curves of its notes. agar_save and agar_load leave them out.
// And with all the other patterns.
int agar_save_all(const agar_song *s, const agar_curve *curves, const agar_library *others, char *out, int size);
bool agar_load_all(agar_song *s, agar_curve *curves, agar_library *others, const char *text, int length);

// ---------------------------------------------------------------- learning

typedef struct {
    uint8_t pc, up, step;  // pitch class, half steps above the root, half steps to the next note
    char name[5];          // spelled the way this scale spells it
    const char *shortname, *longname, *about, *shape;
} agar_degree;
typedef struct {
    int count;
    agar_degree note[12];
    char title[32], about[96], chords[128];
    int8_t finger[AGAR_KEYS];  // the hand position on the Keys page: -1 not in it, 1-4 the finger, 0 in it without one
    int8_t order[AGAR_KEYS];   // and which note of the scale that is, counted from 0
} agar_lesson;
void agar_teach(const agar_song *s, agar_lesson *out);  // the chosen track's scale
void agar_teach_scale(int scale, int root, unsigned notes, int place, agar_lesson *out);  // any scale. notes: pitch classes, for scales without a list
uint8_t agar_interval_color(const char *shortname);  // a note's color says its place above the root: "M3", "P5". NULL is dark
const agar_degree *agar_find_degree(const agar_lesson *l, int pc);  // NULL if it isn't in the scale
const char *agar_scale_name(int scale);
void agar_interval(int half_steps, const char **name, const char **about);
void agar_spelled(const agar_lesson *l, int note, char out[8]);
typedef struct {
    const char *shortname, *name;
    int up, letters;                                   // half steps, and letters of the alphabet, from the root
    const char *number, *about, *sound, *job, *shape, *turned;
} agar_fact;
#define AGAR_INTERVALS 15
extern const agar_fact AGAR_FACTS[AGAR_INTERVALS];     // every interval up to the octave
void agar_spell_fact(const agar_lesson *l, int fact, char out[8]);  // the note that far above the root

// ---------------------------------------------------------------- the running sequencer

#define AGAR_VOICES 256
#define AGAR_ECHOES 96
#define AGAR_UNDO 50

typedef struct {
    uint8_t channel, note, track, drawn;
    int64_t round;          // of its track, when its pulse began
    int8_t slot;            // a long note of this step's own, drawn as this pitch. -1: anything else
    double on, off, began;  // began: its pulse
    float tied;             // how much longer ties hold it
    bool taught;             // from a theory page or a game
    // On an MPE track only:
    uint8_t mpe, holder;     // holder: live key + 1 that holds it, 0 for none
    uint16_t curve;
    agar_point sent;
} agar_voice;
typedef struct {  // a pulse and the repeats it still has to play
    bool active;
    uint8_t track, step;
    int done;               // repeats so far
    int64_t round;
    int64_t at;             // where in the track's chance sequence it started
    double start;           // its place in the song, in 16ths: Phrase goes by it
    double tied;            // how much longer ties hold it
    double began, next, gap;
} agar_echo;

// Recording. Audio thread only.
#define AGAR_FINGERS 16                       // notes held on the instrument
#define AGAR_HANDS (AGAR_KEYS + AGAR_FINGERS)  // they are live keys too, after the grid's
#define AGAR_TAKES 40
#define AGAR_IN 1024
typedef struct {  // a note that is being recorded
    bool used, held;
    uint8_t key, track, step, pitch, velocity;
    double on, off, due, gap;  // due: when its step begins. By the clock
    long pass;
    int round;                 // of the track, counted from 0 up to Cycles
    const agar_point *from;    // what its finger does now, NULL if there is no MPE
    agar_curve curve;
} agar_take;
typedef struct {
    agar_take take[AGAR_TAKES];
    struct { bool down; uint8_t channel, note, track; } finger[AGAR_FINGERS];
    agar_point now[17];                      // what each input channel does. The last one never moves
    struct { uint32_t frame; uint8_t b[3]; } in[AGAR_IN];
    int in_count;
    uint32_t touched[2];                     // output channels that got bend or pedal, without and with MPE
    bool hush;                               // let go of everything the instrument holds
    uint32_t undo_at;
    long undo_pass;
    int undo_track;
} agar_rec;

// What is going on in the roll. Audio thread only.
typedef struct {
    struct { uint8_t state, track, step, pitch; } key[AGAR_KEYS];  // the note a grid key holds
    bool one;                                // everything until the keys are let go is one Undo
    bool open;                               // a finger on the screen has a note,
    uint8_t track, step, pitch;              // this one,
    agar_track was;                          // and this is what the track looked like before
    double scrolled_at;
} agar_roll_state;

// What the note menu works with. Audio thread only.
typedef struct {
    agar_track was, taken, made;  // the track before the change, that with the held note as one of the step's own, and what the last change made of it
    int heard;                    // the held note before the change
    uint8_t which[AGAR_STEPS];    // on every step the notes with the held pitch, one bit each
    int key;                      // the key that opened it and is still held. -1: a finger on the screen, -2: none
    bool touched;                 // something was changed since then
    bool marked;                  // this visit has an Undo already,
    uint32_t mark;                // and it is still the last one: core.changes was this then
} agar_note_state;

typedef struct agar_core {
    // Queues in, one per thread that presses keys. from_host belongs to the audio thread itself.
    agar_ring from_link, from_screen, from_host;
    // Bytes for the grid when it is reached through the host instead of directly.
    agar_ring to_grid;

    // Readable from any thread.
    _Atomic uint32_t tempo_x100, notes, blocks, now_ms;
    _Atomic int host_playing, running;
    _Atomic int at_step[AGAR_TRACKS];        // -1 when stopped
    _Atomic uint32_t hit_ms[AGAR_TRACKS];
    _Atomic int at_round[AGAR_TRACKS];       // counted from 0 up to Cycles
    _Atomic uint16_t sounding[128];          // per note, one bit per track
    _Atomic uint8_t down[AGAR_KEYS];
    _Atomic int old_script;                  // the grid runs version 1 of its script
    _Atomic int pads;                        // an instrument with lights: 0 none, 1 there, 2 lit up. The host sets 0 and 1, the Pads key 2
    _Atomic int plays;                       // AGAR_PLAYS_*. The host sets it once
    _Atomic int fill;                        // the Fill key is down, or was tapped
    _Atomic int backwards[AGAR_TRACKS];      // this pass runs from the last step to the first
    _Atomic int let_go;                      // set it to release every key, for a grid that was unplugged
    _Atomic double place;                    // song position in 16ths
    _Atomic double pass_start[AGAR_TRACKS];  // where each track's pass through its steps began,
    _Atomic int pass_walk[AGAR_TRACKS];      // and where Style was then
    _Atomic uint32_t published_seq;
    agar_song published;
    _Atomic int incoming_state;              // 0 empty, 1 ready, 2 in use
    agar_song incoming;

    // Audio thread only.
    agar_song song;
    agar_pattern before, original;           // for Undo, for Temp
    agar_pattern history[AGAR_UNDO];
    agar_lesson lesson;                      // scratch
    int history_at;
    double clock;                            // 16ths since the start, never jumps
    double now;                              // seconds
    double free_pos, expected, last[AGAR_TRACKS];
    bool was_playing, dirty, knob_open;
    agar_voice voices[AGAR_VOICES];
    int voice_count;
    int16_t voice_at[2][16][128];            // the second half for MPE tracks
    double member_at[16];                    // when each MPE channel was used last
    agar_echo echoes[AGAR_ECHOES];
    float chance[AGAR_TRACKS][16];
    uint32_t walk[AGAR_TRACKS];              // how many times a track has played: Style goes by it
    bool pass_known[AGAR_TRACKS];            // pass_walk is exact: a pulse of this pass has been played
    bool panic;                              // end every note there is
    int slid;                                // what AGAR_DO_SHAPE set last,
    uint32_t slid_at;                        // and `changes` then
    int from;                                // the track of the message that is being sent, for hosts with a sound of their own. -1: all
    uint32_t rng;
    double down_at[AGAR_KEYS];
    bool help_was;                           // Help was open before its key went down
    int back;                                // the view before the patterns were opened
    uint8_t pending[AGAR_KEYS], opened[AGAR_KEYS], used[AGAR_KEYS];
    agar_roll_state roll;
    agar_note_state note;
    int preview[AGAR_POOL], preview_count;   // notes to play once, because a key asked for it
    int live, live_new;                      // the Keys page: key + 1 pressed with this note, -(key + 1) let go, 0 nothing
    int8_t live_note[AGAR_HANDS];            // the note each key holds, -1 for none
    uint16_t live_channels[AGAR_HANDS];      // 0 if it plays an MPE track
    agar_rec rec;
    double rec_pos;                          // the place in the song at `clock`,
    bool rec_ready;                          // if it is moving
    agar_curve curves[AGAR_CURVES], incoming_curves[AGAR_CURVES];
    _Atomic uint32_t curves_freed;           // odd while old curves are cleared away
    _Atomic(agar_library *) library, incoming_library;  // the patterns that don't play right now. Written like the curves
    agar_pattern lost;                       // one that was cleared or written over,
    int lost_sheet;                          // its place, -1 for none,
    bool lost_full;
    uint32_t lost_at;                        // and `changes` then
    bool sheet_asked;
    double sheet_at;                         // where in the song the next pattern comes in
    bool count_asked, counting;
    double count_until, click_at;            // recording begins there. The next beat that is counted
    agar_track round[AGAR_TRACKS][16];       // each track as it is in each of its rounds, worked out when it is needed
    uint32_t round_at[AGAR_TRACKS][16];      // from the song as it was at this number of
    uint32_t edits;                          // messages that may have changed it
    _Atomic int curve_state;                 // a curve that was drawn on the screen: 0 empty, 1 ready
    agar_curve curve_new;
    int curve_track, curve_step, curve_pitch;
    uint32_t changes;                        // counts what Undo can take back, and Undo itself

    // Answers, see answer.c.
    uint32_t pulses[AGAR_KEYS][3];     // the last three times a key flashed: more than that in a second it may not
    _Atomic uint32_t touched_ms[AGAR_KEYS], flash_ms[AGAR_KEYS];  // when a key was pressed, when it began to flash,
    _Atomic uint16_t flash[AGAR_KEYS];       // and how: FLASH_* << 8 | the color it had
    agar_song was, is;                       // before the action and after it, as they are shown
    agar_pattern raw;                        // and as it was kept
    agar_cell was_cells[AGAR_KEYS], is_cells[AGAR_KEYS];
    char said[2][128];                       // title and detail when we last looked
    int acted;                               // the key that did something, or should have. -1: none
    uint32_t was_changes;
    uint8_t on_view;                         // the page these keys belong to
    bool in_run;                             // a knob is held, or a note on the screen
    struct { char name[48], was[24], now[24], who[64]; uint8_t hue; bool there; } label[AGAR_UNDO];  // what each step of Undo takes back

    // Lights thread only.
    uint8_t shown[AGAR_KEYS];
    bool shown_valid;

    agar_practice practice;                  // see learn.h
} agar_core;

void agar_init(agar_core *c);  // before it is used again: agar_free
void agar_free(agar_core *c);  // only what agar_init made, not c itself

// Audio thread. beat is the host's position in quarter notes.
void agar_render(agar_core *c, uint32_t frames, double sample_rate, double tempo, double beat, bool playing,
                 agar_emit emit, void *ctx);
// Audio thread: a message that came in through the host. Returns true if it was a grid message.
bool agar_host_midi(agar_core *c, const uint8_t *b, int len);
// Audio thread, before agar_render: a message from an instrument, at this frame of the block.
void agar_instrument(agar_core *c, uint32_t frame, const uint8_t b[3]);
// Audio thread: stop everything that sounds.
void agar_silence(agar_core *c, agar_emit emit, void *ctx);

// Any thread. What one pass through a track's steps plays, if Probability leaves nothing out. Returns how many notes.
typedef struct {
    uint8_t step, done, from, pitch, velocity;  // done: which repeat, 0 = the pulse. from: which of the step's notes
    int k;                                      // how often the track had played
    float at, length;                           // in 16ths. at is counted from the start of the pass
    uint8_t place;                              // of the step in this pass: another one if it runs backwards
    bool rests;                                 // Rounds or Fill keep it silent this time
} agar_heard;
int agar_pass(const agar_track *t, double start, int walk, bool fill, bool repeats, agar_heard *out, int max);

// Any one thread per queue.
bool agar_key(agar_ring *r, int key, bool is_down);
bool agar_key_message(agar_core *c, agar_ring *r, const uint8_t b[3]);  // false if it isn't a key press from the grid
enum { AGAR_KNOB_TURN, AGAR_KNOB_START, AGAR_KNOB_END };
bool agar_knob(agar_ring *r, int which, int phase, int value);
enum { AGAR_DO_LIGHTS, AGAR_DO_MOVE, AGAR_DO_ROOT, AGAR_DO_SCALE, AGAR_DO_RECORD = 100, AGAR_DO_MPE,
    AGAR_DO_HIT,    // value: a step of the chosen track. Adds a hit or takes it out
    AGAR_DO_NOTE,   // value: a step. It is held: opens the note menu, and an empty step gets a hit first
    AGAR_DO_VIEW,   // value: AV_STEPS, AV_TRACKS, AV_KEYS or AV_ROLL
    AGAR_DO_ROUND,  // value: the round of the chosen track that is changed from now on, -1 for all
    AGAR_DO_POINT,  // value: a number in AGAR_FACTS. Shows that interval on the Petri keys, until the next key
    AGAR_DO_LET_GO, // the finger that opened the note menu is gone
    AGAR_DO_SOUND,  // value: track << 8 | sound. Chooses it with its own settings
    AGAR_DO_SHAPE,  // value: track << 10 | setting << 7 | 0-100. As long as it is the same setting, one Undo takes all of it back
};  // buttons that only the screen has
bool agar_do(agar_ring *r, int command, int value);
bool agar_turn(agar_ring *r, int param, int phase, int value);  // any parameter, for the knobs on the screen. phase: AGAR_KNOB_*

// The roll on the screen, in its own messages. A gesture is a START on a note, any number of changes, and an END: one Undo
// takes all of it back. Steps and notes are the ones you see. MOVE says where the note starts now.
enum { AGAR_ROLL_TAP, AGAR_ROLL_START, AGAR_ROLL_MOVE, AGAR_ROLL_LONG, AGAR_ROLL_LOUD, AGAR_ROLL_END, AGAR_ROLL_CANCEL, AGAR_ROLL_HEAR, AGAR_ROLL_FREEZE, AGAR_ROLL_WIPE,
    AGAR_ROLL_MENU };  // the note is held: opens the note menu
bool agar_roll(agar_ring *r, int command, int track, int step, int note, int value);

// Any thread. What the roll shows of a track.
typedef struct {
    uint8_t step, pitch, steps, velocity;
    bool made;     // by Pulses, not drawn
    bool rests;    // Rounds or Fill keep it silent this time
    uint16_t curve;  // 0: none
    float length;  // how long it sounds, in steps
    bool changed;  // its step has settings of its own
} agar_rolled;
#define AGAR_ROLLED (AGAR_STEPS * AGAR_POOL)
bool agar_resting(const agar_core *c, const agar_track *t, int step);  // while it runs: silent in this round, because of Rounds or Fill
int agar_roll_notes(const agar_core *c, const agar_track *t, int track, agar_rolled out[AGAR_ROLLED]);

// Any thread.
void agar_read(agar_core *c, agar_song *out);
void agar_look(agar_core *c, agar_song *out);  // to show it: if one round is being changed, with that round's values
// Any one thread: a new curve for the note that is seen there. False if the last one hasn't been taken yet.
bool agar_curve_send(agar_core *c, int track, int step, int pitch, const agar_curve *curve);
// One lane of a curve drawn anew between two places (in 16ths): value(x) for each. lane: 0 bend, 1 pressure, 2 slide
void agar_curve_draw(agar_curve *q, int lane, double from, double to, const float *values, int count);
void agar_curve_flat(agar_curve *q, int lane);
int agar_store(agar_core *c, char *out, int size);
bool agar_restore(agar_core *c, const char *text, int length);
bool agar_restore_sounding(agar_core *c, const char *text, int length);  // and every track without a sound gets one

void agar_view(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]);
// The same with the answers on top: a key flashes when it is touched, when it changes and when it can't do anything.
void agar_show(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]);
// The words at the top. kind is AGAR_NO_ANSWER for a plain title; anything else is a card in a color of its own.
typedef struct { int kind, hue; char what[96], where[128]; } agar_head;
void agar_headline(agar_core *c, const agar_song *s, agar_head *out);
int agar_view_rows(const agar_song *s);              // how many rows the open view takes, from the top
bool agar_values_above(const agar_song *s);           // the Values row is dark: the open page has no use for it
int agar_knob_param(const agar_song *s, int which);  // -1 if this parameter has no second function
void agar_knob_range(const agar_song *s, int which, int *lo, int *hi, int *value);

// Lights thread: only what changed since last time.
int agar_lights(agar_core *c, const agar_cell want[AGAR_KEYS], agar_send send, void *ctx);
void agar_lights_forget(agar_core *c);

void agar_color_rgb(uint8_t color, uint8_t rgb[3]);
#define AGAR_COLOR(hue, level) ((uint8_t)((hue) * 8 + (level)))  // hue 0 = white, 1-15 round the wheel; level 0-7

// An instrument whose pads have lights, see pads.c. One thread at a time.
#define AGAR_PAD_SETTINGS 280
typedef struct {
    bool shows;
    int columns;                         // 16 or 25
    int16_t set[AGAR_PAD_SETTINGS];      // its settings, by their NRPN
    uint8_t now[200];                    // what its pads show
    int asked, turns, which, value;
    double touched;                      // when it was played last, in seconds
} agar_pads;
typedef struct { uint8_t note[128], key[96]; bool exact; int corner; } agar_pad_colors;
void agar_pads_start(agar_pads *p);
void agar_pads_stop(agar_pads *p, agar_send send, void *ctx);
void agar_pads_ask(agar_pads *p, double now, bool always, agar_send send, void *ctx);
bool agar_pads_answer(const uint8_t b[3]);
void agar_pads_heard(agar_pads *p, const uint8_t b[3], double now);
void agar_pads_want(agar_core *c, const agar_song *s, const agar_cell cells[AGAR_KEYS], agar_pad_colors *out);
void agar_pads_paint(agar_pads *p, const agar_pad_colors *want, agar_send send, void *ctx);
bool agar_pads_apart(const agar_pads *p);  // every note comes on a channel of its own,
int agar_pads_bend(const agar_pads *p);    // and bends this far

// What the keys of a page do, for the window's Help. row and from count from 1.
typedef struct { uint8_t row, rows, from, to; char name[64], text[260]; bool common; } agar_help_item;  // common: the same on most pages
#define AGAR_HELP 16
#define AGAR_HELP_KEY 113  // the Help key, on every page
void agar_help_where(const agar_help_item *q, char out[32]);  // "Row 3, keys 1 to 3"
int agar_help(const agar_song *s, agar_help_item out[AGAR_HELP], char title[40]);  // the blocks of keys on rows 1-7. Returns how many
const char *agar_help_control(const char *label, int view);
const char *agar_param_about(int par);  // one of row 6, in a sentence or two
void agar_about(const agar_song *s, char title[96], char text[260]);  // what the open page is set to, and what it does. about.c
bool agar_rhythm(const agar_track *t, char *out, size_t size);  // the name of a known rhythm. False if it isn't one
void agar_help_key(const agar_song *s, const agar_cell cells[AGAR_KEYS], int key, agar_help_item *out);

// ---------------------------------------------------------------- between the files

enum { ANSWER_WHOLE, ANSWER_START, ANSWER_ON, ANSWER_END, ANSWER_SLIDE };  // of a knob that is held: its start, a turn, its end. SLIDE: a turn without the other two
void agar_answer_before(agar_core *c, int phase);
void agar_answer_after(agar_core *c, int phase);
void agar_answer_touch(agar_core *c, int key);
void agar_answer_forget(agar_core *c);  // another song
void agar_answer_sync(agar_core *c);  // words that nobody asked for become the title
void agar_tell(agar_song *s, const char *name, const char *was, const char *now);  // "Step 3", "off", "on"
void agar_undone(agar_core *c, int entry);
void agar_calm(agar_core *c);  // says what is open
uint16_t agar_keys_of(const agar_track *a, const agar_track *b);  // the keys of row 6 whose parameters differ, one bit each
int agar_param_key(int param);  // 0-127, or -1
const char *agar_page_label_of(int par);
bool agar_many(const char *name);  // "Steps are", "Time is"
void agar_pages_key(agar_core *c, int key, bool is_down);
void agar_pages_knob(agar_core *c, int which, int phase, int value);
void agar_pages_do(agar_core *c, int command, int value);
void agar_pages_turn(agar_core *c, int param, int phase, int value);
void agar_pages_tick(agar_core *c);
void agar_pages_loaded(agar_core *c);
void agar_practice_view(agar_core *c, const agar_song *s, const agar_lesson *l, agar_cell out[AGAR_KEYS]);  // the rest is in learn.h
void agar_remember(agar_core *c);  // after a change to the song: one more step for Undo

void agar_roll_open(agar_core *c);  // the page opens, or another track or other steps come into view
void agar_roll_find(agar_song *s, bool all);
void agar_roll_press(agar_core *c, int row, int x);
void agar_roll_release(agar_core *c, int key);
bool agar_roll_other(agar_core *c, int key);  // another key goes down. True if that ends an open Undo
void agar_roll_tick(agar_core *c);
void agar_roll_rows(agar_core *c, int by);
void agar_roll_freeze(agar_core *c, int track);
void agar_roll_wipe(agar_core *c, int track);
bool agar_roll_all_drawn(const agar_track *t);  // it has hits, and none of them plays the track's own notes
bool agar_roll_harmony(agar_core *c, int up);  // false if the track has no drawn notes
bool agar_roll_octave(agar_core *c, int up);
void agar_roll_record(agar_core *c, int track, int step, int pitch, int steps, int velocity, int curve);
void agar_roll_do(agar_core *c, uint32_t v);
void agar_roll_view(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]);

int agar_roll_grab(const agar_core *c, agar_track *t, int track, int step, int pitch);  // makes the note that is heard there one of the step's own. Which one, or -1
void agar_roll_same(const agar_core *c, const agar_track *t, int track, int step, int pitch, uint8_t which[AGAR_STEPS]);  // which notes of every step have the pitch of this one, or -1: any of this step's
uint8_t agar_roll_take(agar_track *t, int step, uint8_t which);  // makes them the step's own. Returns which they are now
void agar_roll_own(agar_track *t, int step);  // the track's notes become the step's own
void agar_roll_untie(agar_track *t, int step, int steps);

void agar_note_open(agar_core *c, int step, int pitch, int key);
void agar_note_close(agar_core *c);
void agar_note_let_go(agar_core *c, int key);
void agar_note_press(agar_core *c, int key);
void agar_note_tick(agar_core *c);
void agar_note_view(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]);
const char *agar_key_params(int x, int *first, int *second);  // of a key on the parameter row: its name and what it sets, -1 for nothing
int agar_key_hue(int x);

void agar_keep(agar_core *c);  // before a change: agar_remember compares with this
bool agar_cycled(int param);
void agar_as_round(agar_track *t, int round);
void agar_cycle_in(agar_song *s, int round);
void agar_cycle_out(agar_song *s);
double agar_wild(const agar_track *t, int kind, int step, int64_t round);
int64_t agar_round(const agar_track *t, double start);
bool agar_nothing(const agar_pattern *p);
bool agar_sheet_full(const agar_song *s, int sheet);
void agar_sheet_press(agar_core *c, int sheet);
void agar_sheet_go(agar_core *c);
bool agar_sheet_undo(agar_core *c);
bool agar_sheet_undoes(const agar_core *c);
double agar_random_length(const agar_track *t, int step, int64_t round);
bool agar_roll_curve(agar_core *c, int track, int step, int pitch, int curve);

void agar_rec_flush(agar_core *c);
void agar_rec_switch(agar_core *c);
void agar_rec_tick(agar_core *c);
int agar_rec_track(const agar_core *c, int channel);
void agar_rec_note(agar_core *c, int key, int track, int pitch, int velocity, const agar_point *now, double at, int step, double due, long pass, int round);
void agar_rec_end(agar_core *c, int key, double at);
void agar_rec_end_all(agar_core *c, double at);
agar_point agar_curve_at(const agar_curve *q, double x);
int agar_curve_text(const agar_curve *q, int id, char *out, int size);
void agar_curve_word(agar_curve *q, const char *word);
#endif
