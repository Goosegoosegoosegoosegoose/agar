// Learning: theory pages with examples, exercises and games. All of it uses rows 1-6 of the Keys page.
//
//   map.c        the map they are on: eight subjects across, six things to do with them down. And how far you are
//   lessons.c    what the pages say, and which keys and notes their examples are. Only looks things up: any thread
//   practice.c   what is open now: plays the examples, runs the games, remembers what you miss. Audio thread
//   ear.c        the exercises by ear, for all eight subjects. And the levels of every exercise
//   play.c       the games with levels: Closest, Pairs, Tap it back, Land on it
//   see.c        the exercises by eye: what is this called, and play all of it. On the keys, or on a staff in the window
//   train.c      what to practice: Today, five courses, races. It opens one thing after the other from the map
//
// On the grid, while the Keys page is open:
//   Petri, held      opens the map, from anywhere. Tapped, it closes everything
//   key 3, Next      the next example, question, phrase or chords
//   key 9            Show me plays it. On the map it is Train, and there it is Map
//
// agar.h includes this file, so it can't use anything from there.
#ifndef AGAR_LEARN_H
#define AGAR_LEARN_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct agar_song;
struct agar_core;
struct agar_memory;

#define LEARN_KEYS 96  // rows 1-6
#define NO_KEY 255
#define AGAR_LANES 5
#define AGAR_LEVELS 12  // of an exercise, at most: keys 1-12 of row 6
#define AGAR_PARTS 16   // of a question, at most

enum { LEARN_OFF, LEARN_LIST, LEARN_PAGE, LEARN_FADE, LEARN_FIND, LEARN_ECHO, LEARN_FOLLOW, LEARN_HEAR, LEARN_NAME, LEARN_BUILD, LEARN_GAME, LEARN_SEEK, LEARN_MODES };
#define AGAR_GAMES 9  // the last nine
#define AGAR_KINDS 16      // which chords there are to follow
#define AGAR_WAYS 6        // to play Fade, and Echo
#define AGAR_FIND_KINDS 7  // the first six subjects, and everything

// The map. A subject has the same two columns in every row, and its own color.
enum { ABOUT_NOTES, ABOUT_INTERVALS, ABOUT_SCALES, ABOUT_KEYS, ABOUT_CHORDS, ABOUT_PROGRESSIONS, ABOUT_SOLOS, ABOUT_RHYTHM, AGAR_SUBJECTS, ABOUT_EVERYTHING = AGAR_SUBJECTS };
enum { TO_READ, TO_FIND, TO_NAME, TO_BUILD, TO_HEAR, TO_PLAY, AGAR_THINGS };
enum { LIST_MAP, LIST_PAGES, LIST_CHORDS = LIST_PAGES + AGAR_SUBJECTS, LIST_FADE, LIST_ECHO, LIST_TRAIN };  // what LEARN_LIST shows: its kind. LIST_PAGES + a subject: its pages

enum { TURN_WAIT, TURN_LISTEN, TURN_YOURS, TURN_RIGHT, TURN_WRONG };
enum { ASK_NOTE, ASK_EVERY, ASK_INTERVAL, ASK_CHORD, ASK_NUMERAL, ASK_SIGNATURE, ASK_RELATIVE, ASK_NAME, ASK_DEGREE };

typedef struct { int8_t letter, shift; } agar_name;  // C D E F G A B = 0-6, sharps up, flats down
typedef struct { agar_name name; int8_t octave; uint8_t part; } agar_written;  // a note as it is written, 4 is the octave from middle C. Which part of the question it is, or GIVEN
#define AGAR_WRITTEN 18
// What else can be opened, besides the modes. DAY: of a course, course * 16 + day, or AGAR_TODAY. RACE: which questions. PART: of the day that is open
enum { LEARN_DAY = 32, LEARN_RACE, LEARN_PART };
#define AGAR_COURSES 5
#define AGAR_DAYS 16
#define AGAR_TODAY (AGAR_COURSES * AGAR_DAYS)
#define AGAR_TASKS 8          // parts of a day, at most
#define AGAR_RACE_MS 60000
typedef struct { uint8_t mode, item, level, goal, staff; } agar_task;  // goal: so many questions. level 0: it has none
enum { RACE_OFF, RACE_WAITS, RACE_ON, RACE_OVER };
#define GIVEN 255
enum { CLEF_G, CLEF_F, CLEF_ALTO, CLEF_TENOR };

typedef struct {  // what is open, for the lights and the screen. It travels with the song, but isn't saved with it
    uint8_t mode, item, kind;       // LEARN_*. item: which page. kind: which sort of question or chords
    uint8_t back, track;            // the view to go back to. The track it plays on
    uint8_t example, turn;
    int8_t now;                     // the note or chord of the example that sounds, -1 for none
    uint32_t now_ms, wave_ms, shake_ms;
    uint8_t wave, shake, blink;     // keys or NO_KEY. A wave means right. A shaking key was wrong, a blinking one was meant
    uint16_t streak, best;

    uint16_t dark;                  // Fade: which notes have gone out, one bit per pitch class
    uint8_t lights, slips, in_dark; // how many are still lit, slips in this run, clean runs in the dark
    uint8_t back_on;                // lights came back
    uint16_t tenths, before;        // seconds times ten: the last clean run, and the fastest before it

    uint8_t ask, what, from_key;    // Find it: ASK_*, what about it, the key it counts from
    uint8_t minor;                  // the key or chord in the question
    agar_name from, wanted;
    uint32_t found[3];              // keys, one bit each
    uint8_t found_count, every;
    uint8_t runs, misses;           // of this very question: right in a row, and missed before

    uint8_t phrase[12], count, done;  // Echo: its keys. By ear: how many answers there are, and how many were given
    uint16_t known;                 // which of them are lit

    uint16_t notes, fits, last_notes, last_fits;  // Follow the chords: this time round, and the one before
    uint8_t line;                   // the key of the line Agar plays over them
    uint32_t line_ms;

    uint8_t level, reached;         // Hear, Name, Build: both from 1. reached: the highest one so far
    uint8_t left;                   // so many more in a row for the next level
    uint8_t answer[AGAR_PARTS], picked;      // choices, counted from 0. picked: the last wrong one
    uint32_t picked_ms;
    bool shown, fresh, busy;        // it told the answer. This level is a new one. The tracks are playing too
    uint8_t row_steps;              // rhythms to choose from
    uint16_t row[4];

    bool staff, gone, told;         // Name, Build: on a staff in the window. A quick look is over. Show me was pressed: all of it can be seen
    uint8_t clef, written, picks;   // CLEF_*, how many notes, and how many of these things there are:
    int8_t signature;               // sharps, or flats below 0
    agar_written note[AGAR_WRITTEN];
    uint8_t pick[AGAR_PARTS], group[AGAR_PARTS];  // which interval, scale, chord. Build: notes of the same group come in any order
    uint16_t down, have;            // one bit each: this interval goes down. Build: this note was played. Games: missed, and got
    uint32_t from_ms; uint16_t limit;  // a game against the clock: when it began, and how long it lasts in ms. 0: no hurry

    uint8_t day, tasks, task, turns;  // Train. day: 0 for none, or 1 + what LEARN_DAY opened. task: the part that is open. turns: its questions that are over
    uint8_t over, between;            // which parts are over, one bit each. between: this one just ended, or RACE_* of a race that is over
    uint16_t right, asked;            // of the whole day
    agar_task plan[AGAR_TASKS];
    uint8_t race;                     // RACE_*
    uint16_t score, race_best;
} agar_learn;

// ---------------------------------------------------------------- the pages (lessons.c)

typedef struct { const char *name; uint8_t hue; int first, count; } agar_chapter;  // hue: its color on the grid and in the list
int agar_chapters(void);
const agar_chapter *agar_chapter_at(int i);
int agar_pages(void);
const char *agar_page_title(int page);
const char *agar_page_label(int page);  // at most 10 letters
int agar_page_chapter(int page);
int agar_page_examples(const struct agar_song *s, int page);
#define AGAR_WRITTEN_CHAPTER 9  // about notes and the staff: core/window.c draws these pages, not the host
#define AGAR_PAPER 50  // this page is the rhythm paper itself: the window shows it instead of our words
// The words, in the chosen key. Example -1 is the page itself. False if there is no such thing.
bool agar_page_words(const struct agar_song *s, int page, int example, char title[48], char text[400]);

enum { SHOWN_NOTES, SHOWN_CHORDS, SHOWN_RHYTHM };
enum { JOB_ROOT, JOB_3RD, JOB_5TH, JOB_7TH, JOB_NONE };
#define AGAR_EVENTS 32
typedef struct {
    uint8_t keys, key[4], job[4];
    uint8_t group;          // events of one group are lit together
    float at, length;       // in seconds, or in 16ths for a rhythm
    char name[10], numeral[8];  // of a chord
} agar_event;
typedef struct {  // one row of a rhythm
    uint16_t hits, loud;
    uint8_t length;         // steps before it starts over
    float step, from, to;   // in 16ths
} agar_lane;
typedef struct {
    int kind;               // SHOWN_*
    int root;               // pitch class of the root, which is yellow
    int count;
    agar_event event[AGAR_EVENTS];
    char note[12][5], part[12][5];  // per pitch class: how it is spelled, its interval from the root
    int lanes;
    agar_lane lane[AGAR_LANES];
    bool swing;
    int scale;              // -1 if it isn't a scale
    float length;           // of all of it
} agar_example;
bool agar_page_example(const struct agar_song *s, int page, int example, agar_example *out);

typedef struct { agar_name root; bool minor; } agar_home_key;
agar_home_key agar_key_of(const struct agar_song *s, int track);  // the major or minor key nearest to a track's scale
agar_home_key agar_relative(agar_home_key k);
int agar_pitch_class(agar_name n);
agar_name agar_above(agar_name n, int half_steps, int letters);
void agar_spell(agar_name n, char out[5]);
void agar_key_name(agar_home_key k, char out[16]);  // "D major"
int agar_accidentals(agar_home_key k);              // sharps, or flats below 0
void agar_shape(int half_steps, char out[32]);      // "1 row up, 2 keys right"
int agar_shape_key(int key, int half_steps);        // the key there, or -1 if it is beside the grid
agar_name agar_best_name(int pitch_class, bool minor);  // of a key, with the fewest sharps or flats
agar_name agar_degree_name(agar_home_key k, int i);     // its notes, counted from 0
int agar_learn_note(const struct agar_song *s, int key);

// One chord by its numeral, such as "ii7". up: half steps from the key's root to the chord's.
typedef struct { int up, count, inversion; agar_name root, note[4]; int from_root[4], job[4]; char name[10], numeral[8]; } agar_chord;
int agar_read_chords(agar_home_key k, const char *numerals, agar_chord *out, int most);
const char *agar_chords_to_follow(agar_home_key k, int kind);  // numerals, one or two bars each
bool agar_twelve_bars(agar_home_key k, int kind);

// ---------------------------------------------------------------- the map (map.c), any thread

typedef struct {                    // keys that belong together: a place on the map, a page, an answer
    uint8_t key, wide, high;        // the first one, and how many
    uint8_t color, mode, item;      // what a tap opens. LEARN_OFF: it is something else
    char name[40], about[48];       // in the window
    char label[2][16];              // on the first two keys
} agar_field;
#define AGAR_FIELDS 96
int agar_list_fields(const struct agar_song *s, const struct agar_memory *m, agar_field out[AGAR_FIELDS]);  // of LEARN_LIST
const char *agar_subject(int subject);
int agar_subject_hue(int subject);
const char *agar_thing(int thing, const char **about);
bool agar_on_map(int thing, int subject, int *mode, int *item, const char **name);  // false: not built
int agar_learn_subject(const agar_learn *l);  // of what is open, ABOUT_EVERYTHING if it is about all of them
int agar_learn_hue(const agar_learn *l);
int agar_progress(const struct agar_memory *m, int thing, int subject);  // 0 to 100

// The list next to an open page or game: what else there is on its subject.
enum { LINE_HEADING, LINE_MAP, LINE_THING, LINE_PAGE };
typedef struct { char name[48]; uint8_t what, hue, mode, item; bool here; } agar_line;
#define AGAR_LINES 28
int agar_learn_lines(const struct agar_song *s, agar_line out[AGAR_LINES]);

// ---------------------------------------------------------------- by ear and by eye (ear.c, see.c)

#define EAR_AGAIN 92  // the keys from here on play it once more. The levels are left of them, in the same row
static inline bool agar_exercise(int mode) { return mode >= LEARN_HEAR && mode <= LEARN_SEEK; }  // has levels, and its answers and keys are worked out in ear.c and see.c
int agar_levels(int mode, int subject);
const char *agar_level_name(int mode, int subject, int level);  // what it asks, counted from 1
bool agar_ear_chooses(const agar_learn *l);                  // the answer is one of a few. Otherwise it is a key to play
bool agar_ear_plays(const agar_learn *l, int key);           // this key is a note
int agar_ear_fields(const struct agar_song *s, agar_field out[AGAR_FIELDS]);  // the answers, their item counts from 0. Rhythms have a row each

// ---------------------------------------------------------------- Train (train.c), any thread

const char *agar_course(int course, const char **about);
int agar_course_hue(int course);
const char *agar_day(int course, int day, agar_task out[AGAR_TASKS], int *count);  // its name, and what is in it
int agar_next_day(const struct agar_memory *m, int course);                        // the first one that isn't done, AGAR_DAYS if all are
void agar_task_name(const agar_task *t, char out[48]);
void agar_day_name(const agar_learn *l, char out[64]);                             // of the one that is open: "Ear, day 3"
void agar_day_line(const agar_learn *l, char out[96]);                             // "Part 2 of 6, question 3 of 9"
bool agar_training(const agar_learn *l);                                           // it belongs to the page Train
bool agar_no_note(const agar_learn *l, int key);                                   // this key of rows 1 to 6 answers or opens something
void agar_today(struct agar_core *c, int date);                                    // the day it is, counted from 1970: the plugin and the page say it

// ---------------------------------------------------------------- what is remembered

// What Agar keeps count of. The order is used in the saved text: only add at the end. EAR_*: the same things by ear, SEE_*: by eye.
enum { MEM_INTERVAL = 0, MEM_NOTE = 12, MEM_MAJOR = 24, MEM_MINOR = 36, MEM_NAME = 48, MEM_NUMERAL = 55,
    EAR_NOTE = 62, EAR_INTERVAL = 74, EAR_SCALE = 86, EAR_KEY = 102, EAR_CHORD = 108, EAR_NUMERAL = 138, EAR_MODE = 152, EAR_RHYTHM = 166,
    SEE_NAME = 174, SEE_BUILD = 290, MEM_ITEMS = 406 };  // SEE_*: 12 notes, 12 intervals, 16 scales, 24 keys, 16 chords, 14 numerals, 14 modes, 8 kinds of rhythm
#define MEM_SCALES 32
typedef struct { uint8_t level, reached, slipped; uint16_t best; } agar_rank;  // reached: one more than there are if the last one is done too. slipped: there was a mistake
typedef struct agar_memory {
    struct { uint8_t need, right, wrong, run; } item[MEM_ITEMS];  // need: how much it wants practice, 0-255
    uint16_t fastest[MEM_SCALES][12];                             // Fade, by scale and root, in tenths of a second
    uint8_t in_dark[MEM_SCALES][12];                              // most clean runs in a row in the dark
    uint16_t find_best, echo_best, follow_best;
    uint8_t last_page;
    uint32_t read[2];                                             // the pages that were opened, one bit each
    agar_rank rank[LEARN_SEEK - LEARN_HEAR + 1][AGAR_SUBJECTS];  // Hear, Name, Build, games, Seek
    bool staff;                                                   // Name and Build use the staff
    // Train. Days are counted from 1970, 0 is unknown.
    uint16_t date;                                                // the day it is now. Not saved
    uint16_t days[AGAR_COURSES];                                  // which days are done, one bit each
    struct { uint8_t day, over; } at;                             // the day that was open last, as in agar_learn, and which of its parts are over
    struct { uint16_t date; uint8_t count, over; agar_task task[AGAR_TASKS]; } today;
    uint16_t race[AGAR_FIND_KINDS];                               // the most right ones in a minute
    uint16_t last_date, in_a_row;                                 // when a part was done last, and how many days without a break
    uint16_t seen[LEARN_MODES][AGAR_SUBJECTS];                    // when it was practiced last
} agar_memory;

// Any thread. A small text block, for the plugin to keep outside the song.
#define AGAR_MEMORY_TEXT 32768  // room for all of it
int agar_memory_save(struct agar_core *c, char *out, int size);  // its length, or -1 if it doesn't fit
bool agar_memory_load(struct agar_core *c, const char *text, int length);
uint32_t agar_memory_changes(struct agar_core *c);               // goes up when there is something new to keep
void agar_memory_read(struct agar_core *c, agar_memory *out);
bool agar_memory_weak(const agar_memory *m, char *out, size_t size);  // "P4, Eb, F minor". False if there is nothing to tell

// ---------------------------------------------------------------- what is running (practice.c)

#define AGAR_CUES 160
typedef struct { int count; double length; struct { float at, length; int16_t note; uint8_t velocity; int8_t event; } note[96]; } agar_tune;  // in seconds
typedef struct { double at; float length; int16_t note; uint8_t velocity, track; int8_t event; } agar_cue;  // note below 0: only the lights change

typedef struct {
    agar_memory memory;                  // audio thread
    agar_memory kept, brought;           // the copy others read, and one that is being opened
    _Atomic uint32_t kept_seq, changes;
    _Atomic int bringing;
    _Atomic int beats_left;              // until the next chord
    _Atomic uint8_t column[AGAR_LANES];  // where each row of a rhythm is, NO_KEY for nowhere

    // Audio thread only.
    agar_cue cue[AGAR_CUES];             // notes to come, in order
    int cues, cue_at;
    bool hush;                           // end every note of ours
    double after; int then;              // something to do at this time
    uint32_t rng;
    agar_lane lane[AGAR_LANES];
    int lanes;
    double rhythm_from;
    int basis[7];                        // the scale and layout a game was started with
    // Fade
    uint8_t drop[12]; int drops, stage;      // the notes in the order they go out
    int at, base; double began, pressed;
    uint8_t path[128]; int steps; uint16_t way_best;  // the way through the scale. The fastest one since it was opened
    // Find it
    int thing; bool missed;              // what in the memory the question is about
    // Echo
    int shift, tries, wins;
    float length[12];                    // of each note
    // Follow the chords
    double change_at;
    int line, last_line; bool landed;
    // By ear and by eye
    int things;                          // how many of ear_thing there are
    int asked;                           // questions since it was opened. The first one has no hurry
    // The games in time
    bool runs; double from, bar; int beats, taps; double tap[40];  // where the music of this game began, how long it is, in 16ths, and when you tapped
    int late;                            // Find the beat: how far into the bar it began
    agar_tune heard;                     // the question, to play it again
    int ear_root, ear_way, ear_run, ear_thing[AGAR_PARTS];  // where it starts, how it is played, right in a row, what in the memory it is about
    int ear_note[AGAR_PARTS], ear_turn[AGAR_PARTS]; bool ear_minor;  // of each part: its note, and which way it goes
    int ear_track;                       // it plays there: the chosen track may have a drum kit
    // Train
    struct { uint8_t day, tasks, task, turns, over; uint16_t right, asked; agar_task plan[AGAR_TASKS]; bool steps; } day;  // as in agar_learn. steps: it opens its next part right now
    _Atomic int date;                    // what the plugin or the page said
} agar_practice;

// Buttons on the screen, next to AGAR_DO_*.
enum { AGAR_DO_LEARN = 32, AGAR_DO_SHOW, AGAR_DO_NEXT };  // LEARN: AGAR_OPEN(mode, item), 0 closes. SHOW: which example, -1 for the same
#define AGAR_OPEN(mode, item) ((mode) << 8 | (item))

typedef struct { char ask[64], tell[160], facts[160]; } agar_words;
void agar_practice_words(const struct agar_song *s, agar_words *out);  // any thread
const char *agar_game_name(int mode);
const char *agar_game_about(int mode);
int agar_game_hue(int mode);
int agar_kinds(int mode);  // how many ways of this game the window offers to choose from
const char *agar_kind_name(const struct agar_song *s, int mode, int kind, char out[40]);
int agar_job_color(int job);  // the same colors as in a scale, for the root, 3rd, 5th and 7th of a chord

// Hooks for engine.c and pages.c, audio thread.
bool agar_practice_key(struct agar_core *c, int key, int note);  // true if the key is not a note now
bool agar_practice_control(struct agar_core *c, int x);          // false if the key means nothing to us
bool agar_practice_do(struct agar_core *c, int command, int value);
void agar_practice_tick(struct agar_core *c);
void agar_practice_loaded(struct agar_core *c);                  // another song was opened
void agar_practice_say(struct agar_core *c);                     // its words, again
void agar_practice_stop(struct agar_core *c);                    // nothing of ours sounds any more
double agar_practice_next(struct agar_core *c);                  // when something is due, or INFINITY
bool agar_practice_cue(struct agar_core *c, double at, agar_cue *out);
#endif
