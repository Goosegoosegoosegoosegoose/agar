// Help: what every key of every page does. The window shows it, see help_page in window.c.
//
// A page is a list of blocks of keys. Rows and keys count from 1, as people do. What rows 5 to 8 do is the same on most
// pages, so it is added at the end. Every text has to fit in agar_help_item.text and be true for all keys of its block.
#include "agar.h"
#include <stdio.h>
#include <string.h>

typedef struct { uint8_t row, rows, from, to; const char *name, *text; } block;
#define END {0, 0, 0, 0, NULL, NULL}

// ---------------------------------------------------------------- the parameters, as on row 6

static const char *const PARAMS[16] = {
    "How many steps the track has, from 1 to 64. Each track can have its own length.",
    "How many notes the track plays, spread over its steps as evenly as possible.",
    "How long one step is: 1/16 is the usual one, 1/8 is half as fast. T means triplets.",
    "Gives each round of the track settings of its own, so it takes longer to repeat.",
    "Plays each note again: how many times, how fast, and getting louder or softer.",
    "How far apart the repeats are. It does something only if Repeats is above 0.",
    "Adds notes above or below the chord, and says how the track walks through them.",
    "Moves the notes up and down the scale over several bars, in a shape you choose.",
    "How hard the notes are played. Some synths get louder with it, some brighter.",
    "How long the notes last. 100% is one step. Row 4 of its page ties steps together.",
    "Changes notes, velocity and length from step to step, the same way every round.",
    "Swing, and playing the whole track early or late.",
    "Which notes the track plays, and moving them up or down.",
    "The scale the notes have to fit in, and its root. A new root moves the whole track to the new key.",
    "Which synth the track plays, and which keyboard it records from.",
    "In which rounds a step or a track plays, and whether it waits for Fill.",
};

const char *agar_param_about(int par) { return PARAMS[par & 15]; }

// ---------------------------------------------------------------- row 8, by what is written on the key

static const struct { const char *label, *text; } CONTROLS[] = {
    {"Play", "Starts and stops Petri. While AUM plays, it stops only Petri. Tap it again and Petri is back in step."},
    {"Help", "Opens this. While it is open, press any key on the grid to read about it. Hold it to look, or tap it to keep it open."},
    {"Pattern", "Opens the 256 patterns, in 16 banks. Hold it, tap a pattern and let go: you are back where you were."},
    {"Temp", "A safety net. Switch it on, change anything, and tap it again: everything snaps back. Works held down too."},
    {"Mute", "Mutes several tracks together. Tap it, tap tracks in row 7, tap it again: they change at that moment."},
    {"Clear", "Tap it, then a value, parameter, step or track: that goes back to normal. It switches itself off after one."},
    {"Ctrl", "While it is on, row 5 shows a parameter's second function, and tapped steps are picked to change together."},
    {"Copy", "Ctrl and Clear are both on. Tap a track, step, parameter or pattern, then where it goes. Tap again to end it."},
    {"Length", "Opens the page that says when the track starts over: after a number of bars, or after all its steps."},
    {"Tempo", "Opens the beat and the count before recording. The tempo itself comes from AUM."},
    {"Undo", "Takes back the last change. It goes back 50 of them. Dark: there is nothing to take back."},
    {"Euclid", "Goes to the steps, from anywhere. Tapped there, it shows all 7 tracks at once."},
    {"Petri", "Goes to the keys you can play, with the scale lit up. Tapped there or held, it opens the map: pages to read, exercises and games."},
    {"Biblion", "Goes to the piano roll. Hold it to start or stop recording. Red and blinking: it is recording."},
    {"Rec", "It is recording. Hold it to stop."},
    {"Prev", "Shows the 16 steps before these. Dark: there are none. White: the music is there now."},
    {"Next", "Shows the next 16 steps. Dark: there are none. White: the music is there now."},
    {"Fill", "Steps set to In Fill play only while this is on. Hold it as long as you want the fill, or tap it on and off."},
    {"Down", "Shows lower notes. Hold it to go on. Orange: there are notes down there."},
    {"Layout", "Goes through four pictures of the scale: one hand position, all of it, its chord notes, its root. Hold it for the scales and the root."},
    {"Oct +", "Moves the keys up an octave."}, {"Oct -", "Moves the keys down an octave."},
    {"Show me", "Lights up what this page or game is about, and plays it."},
};

// ---------------------------------------------------------------- the pages

static const block STEPS[] = {{1, 4, 1, 16, "Steps", "Tap to add a note or take it out. Hold one to change it: its velocity, pitch, timing and more. White is the step that plays, orange you placed by hand, green has settings of its own."}, END};
static const block STEPS_PAGE[] = {{1, 4, 1, 16, "How many steps", "Tap a number from 1 to 64. That is how long the track is. Bright keys are the steps that play a note."}, END};
static const block PULSES_PAGE[] = {
    {1, 2, 1, 16, "Pulses", "How many notes the track plays. Petri spreads them as evenly as it can. Many known rhythms come out, and the window names them. Tap 1 twice for none."},
    {3, 1, 1, 16, "Rotate", "Moves the whole rhythm later, by this many steps."},
    {4, 1, 1, 16, "The rhythm", "What comes out. Tap a step to add a note or take it out."}, END};
static const block TIME_PAGE[] = {
    {1, 2, 1, 7, "Division", "How long one step is. Row 1 has the straight ones, row 2 the triplets."},
    {1, 2, 9, 15, "Time", "How far apart the repeats are. You hear it only if Repeats is above 0."},
    {3, 1, 1, 3, "Direction", "Which way the track runs: forward, in reverse, or there and back."},
    {4, 1, 1, 16, "Pace", "Repeats get faster to the left and slower to the right. You hear it only if Repeats is above 0."}, END};
static const block CYCLES_PAGE[] = {
    {1, 1, 1, 16, "How many rounds", "A round is once through the track. With 4, a pattern takes four times as long to repeat."},
    {2, 1, 1, 16, "The rounds", "Tap one. What you change now, on any page, counts for that round only. Tap it again to let go."},
    {4, 1, 1, 1, "All", "What you change counts for every round again."}, END};
static const block REPEATS_PAGE[] = {
    {1, 1, 1, 16, "Repeats", "How many times each note plays again. The last key is without end."},
    {2, 1, 1, 16, "Ramp", "Repeats get softer to the left and louder to the right."},
    {3, 1, 1, 12, "Time", "How far apart the repeats are."},
    {3, 1, 15, 16, "Choke or Tail", "Choke: the next note cuts the repeats off. Tail: they run on underneath it."},
    {4, 1, 1, 16, "Pace", "Repeats get faster to the left and slower to the right."}, END};
static const block VOICING_PAGE[] = {
    {1, 1, 1, 16, "Voicing", "Adds notes from the scale: above the chord to the right of 0, below it to the left."},
    {2, 1, 1, 7, "Style, as chords", "How the track walks through its notes, playing whole chords. Fixed stays on one chord."},
    {3, 1, 1, 7, "Style, single notes", "The same ways to walk, one note at a time, like an arpeggio."},
    {3, 1, 15, 16, "Up or Down", "Which way it walks."}, END};
static const block RANGE_PAGE[] = {
    {1, 1, 1, 16, "Range", "How far the notes move along the scale. At 0 they stay, and the rest of this page does nothing."},
    {2, 1, 1, 8, "Phrase", "The shape they follow: four melodic endings, then four waves."},
    {2, 1, 10, 16, "Phrase length", "How many bars the shape takes."},
    {3, 2, 1, 16, "The shape", "Only a picture. Row 3 is above the middle, row 4 below it. White shows where the track is."}, END};
static const block VELOCITY_PAGE[] = {
    {1, 3, 1, 16, "Velocity per step", "Each column is a step. Tap row 1 for loud, row 2 for medium, row 3 for soft."},
    {4, 1, 1, 16, "Probability", "Leaves notes out by chance. To the left only whole notes, to the right single repeats too."}, END};
static const block SUSTAIN_PAGE[] = {
    {1, 3, 1, 16, "Length per step", "Each column is a step. Tap row 1 for long, row 2 for one step, row 3 for short."},
    {4, 1, 1, 16, "Ties", "Tap a step to tie it to the one before: it doesn't play, it holds the note that sounds."}, END};
static const block RANDOM_PAGE[] = {
    {1, 1, 1, 16, "Notes", "How far each step may move along the scale. 0 is not at all."},
    {2, 1, 1, 16, "Velocity", "How much the velocity changes from step to step."},
    {3, 1, 1, 16, "Length", "How much the length changes from step to step."},
    {4, 1, 1, 9, "Drift", "How many rounds a step keeps its amount. Same: for good. Always: a new one every round."},
    {4, 1, 16, 16, "New", "Draws new amounts for all steps. Undo brings the old ones back."}, END};
static const block TIMING_PAGE[] = {
    {1, 1, 1, 16, "Timing", "Moves every second step. To the right it swings, to the left those steps come early."},
    {2, 1, 1, 16, "Delay", "Moves the whole track earlier or later."},
    {4, 1, 1, 3, "Which steps", "x1 moves every second step, x2 every second pair, x4 every second group of four."}, END};
static const block PITCH_PAGE[] = {
    {1, 4, 1, 7, "Notes", "Two octaves of piano keys. Tap to add a note or take it out. Dark ones are not in the scale."},
    {1, 2, 8, 8, "Oct + and Oct -", "Move this keyboard. With Ctrl on, they move the notes."},
    {1, 4, 10, 13, "Circle of fifths", "Tap a root around the edge for its chord. The four in the middle say which kind."},
    {1, 3, 15, 15, "Transpose", "Moves all notes up or down the scale. The key between goes back to 0."},
    {1, 3, 16, 16, "Harmony", "Moves one note of the chord by one scale step, another one each time."}, END};
static const block SCALE_PAGE[] = {
    {1, 1, 1, 16, "Scale", "Tap a scale. Only notes that aren't in it move, to the nearest one that is. If all of them fit already, it sounds the same."},
    {2, 1, 1, 12, "Root", "The note the scale starts on. The whole track moves to the new key. The same root always gives the same notes again."},
    {3, 1, 1, 3, "More scales", "Three more, the same way."},
    {4, 1, 1, 12, "Your own", "The 12 notes. Those in the scale have the colors they have in Petri: yellow root, pink 3rd, light blue 5th, green 7th. Tap one to add it or take it out, and it is your own scale, User."}, END};
static const block CHANNEL_PAGE[] = {
    {1, 1, 1, 16, "MIDI channel", "Which synth the track plays: the one that listens to this channel."},
    {2, 1, 1, 16, "Extra channels", "Tap to play the same notes on more synths."},
    {3, 1, 1, 16, "Records from", "The channel of the keyboard this track records, even while you look at another track."},
    {4, 1, 1, 1, "Any in", "Records from every channel, while this track is shown."},
    {4, 1, 3, 3, "MPE", "Every note gets bend, pressure and slide of its own. It plays through the output Agar MPE."},
    {4, 1, 5, 5, "Pads", "Lights up the pads of an instrument, if it is connected and has lights: the track's scale in the colors of Petri, and white for what it plays. Dark: there is none."}, END};
static const block WHEN_PAGE[] = {
    {1, 1, 1, 8, "Rounds", "Of 4 means: play once every four rounds. All is every round."},
    {2, 1, 1, 8, "Which one", "In which of those rounds it plays. White is the round right now."},
    {3, 1, 1, 3, "Fill", "Always plays anyway. In Fill plays only while Fill is on, No Fill only while it is off."},
    {4, 1, 1, 16, "For which steps", "Tap steps first, and the rows above are for them. With none picked, they are for the whole track."}, END};
static const block *const PAGES[16] = {STEPS_PAGE, PULSES_PAGE, TIME_PAGE, CYCLES_PAGE, REPEATS_PAGE, TIME_PAGE, VOICING_PAGE, RANGE_PAGE,
    VELOCITY_PAGE, SUSTAIN_PAGE, RANDOM_PAGE, TIMING_PAGE, PITCH_PAGE, SCALE_PAGE, CHANNEL_PAGE, WHEN_PAGE};

static const block LENGTH[] = {{1, 1, 1, 16, "Length", "When the track starts over: after a number of bars or a part of one. Endless: when all its steps have played."}, END};
static const block TRACKS[] = {{1, 7, 1, 16, "All tracks", "A row for each track. Tap to add a note or take it out. Hold a key to open its track. White is what plays now, gray tracks are muted."}, END};
static const block KEYS[] = {{1, 6, 1, 16, "Keys to play", "They play the chosen track's synth. One key right is a half step, one row up is a fourth. Yellow is the root, pink the 3rd, light blue the 5th, green the 7th. Dark ones play too."},
    {7, 1, 16, 16, "Move", "Puts the hand position somewhere else. It does something in the layout One position."}, END};
static const block MAP[] = {{1, 1, 1, 16, "Theōria", "Short pages with examples to play. Every color is a subject, with the same two keys in every row: notes, intervals, scales, keys, chords, progressions, solos, rhythm. They get brighter as you get better."},
    {2, 1, 1, 16, "Praxis", "Petri asks for a note, you press it."}, {3, 1, 1, 16, "Onomazein", "To name. Keys light up, or notes on a staff, and you say what they are."}, {4, 1, 1, 16, "Synthesis", "Putting together. Petri gives a name, and you play all of its notes."}, {5, 1, 1, 16, "Akroāsthai", "To listen. Petri plays something, you say what it was."}, {6, 1, 1, 16, "Paizein", "To play. Games in time with the music, or against the clock."}, END};
static const block PAGES_LIST[] = {{1, 3, 1, 16, "Pages", "Two keys for each page of this subject. Bright ones you have read. For the map hold Petri."}, END};
static const block CHORDS_LIST[] = {{1, 2, 1, 16, "Follow the chords", "Two keys for each progression. The window shows their chords."},
    {4, 1, 1, 4, "Land on it", "Another game with chords: your first note has to fit when they change."}, END};
#define LEVEL {6, 1, 1, 12, "Level", "Yellow is the level you are on. Two right answers in a row open the next one, until your first mistake. Then it takes five. Tap any level to go there."}
static const block HEAR[] = {{1, 5, 1, 16, "Your answer", "Each field is one answer, and it always has the same place. For notes and for home you play the answer, in any octave."},
    LEVEL,
    {6, 1, 13, 16, "Again", "Plays the question once more, as often as you like."}, END};
static const block NAME_IT[] = {{1, 3, 1, 16, "The question", "The keys that are lit, as one hand would play them. Yellow is the root, or the note to count from. You can play them."},
    {4, 2, 1, 16, "Your answer", "Each field is one answer, and it always has the same place."},
    LEVEL,
    {6, 1, 13, 14, "Staff", "Changes between lit keys and notes on a staff. The window shows the staff."},
    {6, 1, 15, 16, "Hear it", "Plays what this is about, as often as you like."}, END};
static const block NAME_ROW[] = {{1, 4, 1, 16, "Your answer", "Four rhythms, one in each row. The window has the one to look for. Tap anywhere in its row."},
    {5, 1, 1, 16, "The beats", "Where each beat begins."},
    LEVEL,
    {6, 1, 13, 14, "Staff", "Changes between lit keys and notes on a staff. The window shows the staff."},
    {6, 1, 15, 16, "Hear it", "Plays what this is about, as often as you like."}, END};
static const block BUILD_IT[] = {{1, 5, 1, 16, "Keys to play", "Play its notes here, in any octave. What is right stays lit. After two wrong ones the right key blinks."},
    LEVEL,
    {6, 1, 13, 14, "Staff", "Changes between lit keys and notes on a staff. The window shows the staff."},
    {6, 1, 15, 16, "Hear it", "Plays what this is about, as often as you like."}, END};
static const block BUILD_ROW[] = {{1, 5, 1, 16, "The steps", "A column for each step of the bar. Tap the ones that belong to the rhythm. The brighter ones are where a beat begins."},
    LEVEL,
    {6, 1, 13, 14, "Staff", "Changes between lit keys and notes on a staff. The window shows the staff."},
    {6, 1, 15, 16, "Hear it", "Plays what this is about, as often as you like."}, END};
static const block CLOCK_GAME[] = {{1, 4, 1, 16, "Keys to play", "Press the note the window asks for, in any octave. In Closest: the key that is nearest to the yellow one."},
    {5, 1, 1, 16, "The time", "The lights go out while the time runs. The first question has no hurry."},
    LEVEL,
    {6, 1, 13, 16, "Again", "Starts this round once more."}, END};
static const block PAIRS_GAME[] = {{1, 4, 1, 16, "The cards", "Four keys in a row are a card. Tap one to hear its chord, then find the other one that is the same. Found pairs stay open."},
    LEVEL,
    {6, 1, 13, 16, "Again", "Starts this round once more."}, END};
static const block TAP_GAME[] = {{1, 4, 1, 16, "Where you tap", "Any of these keys. Petri plays one bar, and the next one is yours. In the last levels: tap when beat 1 comes."},
    {5, 1, 1, 16, "The bar", "Blue while Petri plays, green when it is your turn. White is where the music is."},
    LEVEL,
    {6, 1, 13, 16, "Again", "Starts this round once more."}, END};
static const block LAND_GAME[] = {{1, 5, 1, 16, "Keys to play", "When the chord changes, your first note has to be one of the bright ones. Between the changes you can play anything. White ones blink a beat ahead of the next chord."},
    LEVEL,
    {6, 1, 13, 16, "Again", "Starts this round once more."}, END};
static const block SEEK_IT[] = {{1, 5, 1, 16, "Keys to play", "Play the note the window asks for, in any octave. After two wrong ones the right key blinks."},
    LEVEL,
    {6, 1, 13, 14, "Staff", "Changes between lit keys and notes on a staff. The window shows the staff."},
    {6, 1, 15, 16, "Hear it", "Plays what this is about, as often as you like."}, END};
static const block SEEK_ROW[] = {{1, 5, 1, 16, "The steps", "A column for each step of the bar. Tap the places the window asks for. The brighter ones are where a beat begins."},
    LEVEL,
    {6, 1, 13, 16, "Hear it", "Plays the bar with these places in it. The low note is the first step."}, END};
static const block TRAIN_LIST[] = {
    {1, 1, 1, 16, "First steps", "A course with a key for each day, and each day has four or five parts. The brighter key is the next day, the ones in full color are done. You can take any day."},
    {2, 1, 1, 16, "Ear", "A course about listening: notes, intervals, chords, tunes."}, {3, 1, 1, 16, "Reading", "A course with written notes. The window has the staff."},
    {4, 1, 1, 16, "Harmony", "A course about keys and chords."}, {5, 1, 1, 16, "Solos", "A course about modes, blue notes, chord notes and time."},
    {6, 1, 1, 4, "Today", "Eight parts, about ten minutes: what you missed, what you began, something new and a game."},
    {6, 1, 5, 6, "Mixed", "All the questions of the row Praxis, mixed. What you miss comes back more often."},
    {6, 1, 7, 16, "Races", "How many can you get right in 60 seconds? Notes, intervals, chords, keys, or all of them."}, END};
static const block RACE[] = {{1, 5, 1, 16, "Keys to play", "Press what the window asks for, in any octave. The time starts with your first key. Only what is right at once counts."},
    {6, 1, 1, 16, "The time", "A light goes out every four seconds. When the race is over, any of these keys starts another one."}, END};
static const block WAYS_LIST[] = {{1, 1, 1, 12, "Ways to play it", "Two keys for each. The window says what they are."}, END};
static const block LESSON[] = {{1, 6, 1, 16, "Keys to play", "The lit ones are what this page is about. All of them play. The arrows in the window go to the next page."}, END};
static const block GAME[] = {{1, 6, 1, 16, "The game", "Play your answer here. The line at the top says what to do. Keys that are lit in a color help you."}, END};
static const block ROLL[] = {{1, 6, 1, 16, "Notes", "A column for each step, a row for each note of the scale. Tap to draw a note or take it away. Hold one to change it. Orange is yours, light blue comes from Pulses, pink is how long it lasts."},
    {7, 1, 8, 8, "Freeze", "Turns everything Pulses plays into notes of your own."},
    {7, 1, 16, 16, "Up", "Shows higher notes. Hold it to go on. Orange: there are notes up there."}, END};
static const block PATTERNS[] = {
    {1, 1, 1, 16, "Patterns", "Tap one to change to it. Bright ones hold something. Everything you do in a pattern stays in it."},
    {2, 1, 1, 16, "Banks", "16 banks with 16 patterns each."},
    {4, 1, 1, 6, "When it comes in", "Now, on the next beat, or after 1 to 8 bars."}, END};
static const block TEMPO[] = {
    {1, 1, 1, 16, "The beat", "Only a picture: where the music is in its bar."},
    {2, 1, 1, 5, "Count-in", "How many bars it counts before it records."},
    {3, 1, 1, 2, "Click or Silent", "Whether you hear the count. The synth of the track plays it."}, END};
static const block NOTE[] = {
    {1, 4, 1, 16, "The track", "All its steps. White is the note you held, pink ones change with it. Tap another note to go to it."},
    {5, 1, 1, 16, "Values", "For one note its own value. For more notes how much to add, and 0 leaves them as they were."},
    {6, 1, 1, 16, "What to change", "Tap one, then a value above. Dark ones belong to the whole track. Ctrl shows the second functions."},
    {7, 1, 1, 7, "How far it goes", "This note, its beat, its bar, on to the end of the next bar or the next three, the same place in every bar, or the whole track."},
    {7, 1, 8, 8, "Same pitch", "Changes only notes that are as high as the one you held."}, END};

static const block SOUND[] = {
    {1, 2, 1, 16, "Sounds", "Tap one: the track plays it from now on, and you hear a note. The same one again brings back the settings it came with."},
    {3, 1, 1, 8, "Settings", "Tap one, then a value in row 5. The first three mean something else for every sound, and the window says what."},
    {5, 1, 1, 16, "Value", "How much of it, from 0 to 100%."}, END};

static const char *const TITLES[16] = {"Steps", "Pulses", "Division", "Cycles", "Repeats", "Time", "Voicing", "Range", "Velocity", "Sustain", "Random", "Timing", "Pitch", "Scale", "Channel", "When"};

static const block *blocks_of(const agar_song *s, const char **title) {
    switch (s->view) {
        case AV_PAGE: *title = TITLES[s->par]; return PAGES[s->par];
        case AV_LENGTH: *title = "Length"; return LENGTH;
        case AV_TRACKS: *title = "All tracks"; return TRACKS;
        case AV_ROLL: *title = "Biblion"; return ROLL;
        case AV_PATTERNS: *title = "Patterns"; return PATTERNS;
        case AV_TEMPO: *title = "Tempo"; return TEMPO;
        case AV_NOTE: *title = "The note menu"; return NOTE;
        case AV_SOUND: *title = "Sound"; return SOUND;
        case AV_KEYS: *title = s->learn.race ? "A race" : s->learn.mode == LEARN_LIST ? s->learn.kind == LIST_TRAIN ? "Train" : s->learn.kind ? agar_subject(agar_learn_subject(&s->learn)) : "The map" : s->learn.mode == LEARN_PAGE ? "A theory page" : s->learn.mode ? agar_game_name(s->learn.mode) : "Petri";
            if (s->learn.mode == LEARN_NAME) return s->learn.kind == ABOUT_RHYTHM ? NAME_ROW : NAME_IT;
            if (s->learn.mode == LEARN_BUILD) return s->learn.kind == ABOUT_RHYTHM ? BUILD_ROW : BUILD_IT;
            if (s->learn.mode == LEARN_SEEK) return s->learn.kind == ABOUT_RHYTHM ? SEEK_ROW : SEEK_IT;
            if (s->learn.mode == LEARN_GAME) return s->learn.kind == ABOUT_CHORDS ? PAIRS_GAME : s->learn.kind == ABOUT_RHYTHM ? TAP_GAME : s->learn.kind == ABOUT_PROGRESSIONS ? LAND_GAME : CLOCK_GAME;
            if (s->learn.race) return RACE;
            if (s->learn.mode == LEARN_LIST && s->learn.kind == LIST_TRAIN) return TRAIN_LIST;
            if (s->learn.mode == LEARN_LIST && s->learn.kind > LIST_CHORDS) return WAYS_LIST;
            return s->learn.mode == LEARN_HEAR ? HEAR : s->learn.mode == LEARN_LIST ? s->learn.kind == LIST_CHORDS ? CHORDS_LIST : s->learn.kind ? PAGES_LIST : MAP : s->learn.mode == LEARN_PAGE ? LESSON : s->learn.mode ? GAME : KEYS;
        default: *title = "Euclid, the steps"; return STEPS;
    }
}

// ---------------------------------------------------------------- putting it together

static agar_help_item *add(agar_help_item *out, int *count, int row, int rows, int from, int to, const char *name, const char *text) {
    agar_help_item *q = &out[(*count)++];
    *q = (agar_help_item){.row = (uint8_t)row, .rows = (uint8_t)rows, .from = (uint8_t)from, .to = (uint8_t)to};
    snprintf(q->name, sizeof q->name, "%s", name);
    snprintf(q->text, sizeof q->text, "%s", text);
    return q;
}

void agar_help_where(const agar_help_item *q, char out[32]) {
    int at = q->rows > 1 ? snprintf(out, 32, "Rows %d to %d", q->row, q->row + q->rows - 1) : snprintf(out, 32, "Row %d", q->row);
    if (q->from == q->to) snprintf(out + at, 32 - (size_t)at, ", key %d", q->from);
    else if (q->from > 1 || q->to < 16) snprintf(out + at, 32 - (size_t)at, ", keys %d to %d", q->from, q->to);
}

int agar_help(const agar_song *s, agar_help_item out[AGAR_HELP], char title[40]) {
    const char *name = "";
    const block *b = blocks_of(s, &name);
    int count = 0, first, second;
    agar_key_params(s->par, &first, &second);
    snprintf(title, 40, "%s", name);
    if (s->view == AV_MIX) {  // a parameter on all tracks
        for (int side = 0; side < 2; side++) {
            int p = side ? second : first;
            if (p < 0) continue;
            if (AGAR_PARAMS[p].kind != AGAR_CHOICE) add(out, &count, 1, 4, side ? 9 : 1, side ? 15 : 7, AGAR_PARAMS[p].name, "A column for each track. Tap higher for more and lower for less.");
        }
        snprintf(title, 40, "%s, on all tracks", TITLES[s->par]);
    } else for (; b->row; b++) add(out, &count, b->row, b->rows, b->from, b->to, b->name, b->text);
    if (s->view == AV_KEYS && s->learn.day) for (int i = 0; i < count; i++) if (!strcmp(out[i].name, "Level")) {  // a day has its parts there
        snprintf(out[i].name, sizeof out[i].name, "Parts of the day");
        snprintf(out[i].text, sizeof out[i].text, "Yellow is the part you are in, green ones are done. Tap one to go there. The next one opens by itself.");
    }
    if (s->view == AV_NOTE) {
        add(out, &count, 7, 1, 9, 15, "Mutes", "One for each track. Tap to silence it, tap again to bring it back.");
        return count;
    }
    if (s->view != AV_KEYS && s->view != AV_ROLL && s->view != AV_TRACKS) {
        char text[200];
        snprintf(text, sizeof text, "16 values for %s. Tap one to set it on the chosen track.", TITLES[s->par]);
        if (!agar_values_above(s) && s->view != AV_SOUND) add(out, &count, 5, 1, 1, 16, "Values", text)->common = true;
        add(out, &count, 6, 1, 1, 16, "Parameters", "Tap one to open its page. Tap it again to go back to the steps. Hold it to see it on all tracks. Teal is rhythm, violet notes, orange feel, gray output.")->common = true;
    }
    if (s->view == AV_KEYS && s->learn.mode) add(out, &count, 7, 1, 16, 16, "Move", "Puts the hand position somewhere else, for when you go back to the keys.");
    if (s->view == AV_TRACKS) return count;
    if (s->view != AV_ROLL) add(out, &count, 7, 1, 8, 8, "Sound", s->view == AV_SOUND ? "Goes back to where you were." : "Opens the sounds: which one the track plays, and how it is set.")->common = true;
    add(out, &count, 7, 1, 1, 7, "Tracks", "Tap one to work on it. Hold one and tap others to change them together. Orange is the chosen one, gray is muted.")->common = true;
    add(out, &count, 7, 1, 9, 15, "Mutes", "One for each track. Tap to silence it, tap again to bring it back.")->common = true;
    return count;
}

const char *agar_help_control(const char *label, int view) {  // a key of row 8. "" if there is nothing on it
    if (view == AV_SOUND && (!strcmp(label, "Next") || !strcmp(label, "Prev"))) return label[0] == 'N' ? "The next sound of the list." : "The sound before this one in the list.";
    if (!strcmp(label, "Train")) return "Today's practice, five courses and the races.";
    if (!strcmp(label, "Map")) return "Goes to the map: every subject, and all there is to do with it.";
    if (view == AV_KEYS && !strcmp(label, "Next")) return "Goes on to the next page, or the next question.";
    for (size_t i = 0; i < sizeof CONTROLS / sizeof *CONTROLS; i++) if (!strcmp(CONTROLS[i].label, label)) return CONTROLS[i].text;
    return label[0] >= '1' && label[0] <= '9' ? "It counts before it records. Hold it to stop." : "";
}

// One key: what is written on it, and what it does.
void agar_help_key(const agar_song *s, const agar_cell cells[AGAR_KEYS], int key, agar_help_item *out) {
    agar_help_item list[AGAR_HELP];
    char page[40];
    const agar_cell *k = &cells[key];
    int row = key / 16 + 1, x = key % 16 + 1, count = agar_help(s, list, page);
    *out = (agar_help_item){.row = (uint8_t)row, .rows = 1, .from = (uint8_t)x, .to = (uint8_t)x};
    if (row == 8) {
        snprintf(out->name, sizeof out->name, "%s", k->label[0] ? k->label : "Free key");
        snprintf(out->text, sizeof out->text, "%s", k->label[0] ? agar_help_control(k->label, s->view) : s->view == AV_NOTE ? "Not used while the note menu is open." : "Nothing is on it here.");
        return;
    }
    if (row == 6 && s->view != AV_KEYS && s->view != AV_ROLL && s->view != AV_TRACKS) {
        snprintf(out->name, sizeof out->name, "%s", TITLES[x - 1]);
        snprintf(out->text, sizeof out->text, "%s%s", PARAMS[x - 1], k->color ? "" : " Dark: a single step can't have that for itself.");
        return;
    }
    for (int i = 0; i < count; i++) {
        const agar_help_item *q = &list[i];
        if (row < q->row || row >= q->row + q->rows || x < q->from || x > q->to) continue;
        bool named = k->label[0] && strcmp(k->label, q->name) && k->label[0] != '*';
        snprintf(out->name, sizeof out->name, named ? "%s: %s" : "%s%s", named ? q->name : "", named ? k->label : q->name);
        bool plays = s->view == AV_KEYS && row < 7;
        snprintf(out->text, sizeof out->text, "%s%s", q->text, k->color || plays ? "" : " This one is dark: it does nothing right now.");
        return;
    }
    snprintf(out->name, sizeof out->name, "Free key");
    snprintf(out->text, sizeof out->text, "%s", row == 5 && agar_values_above(s) ? "This row has values on the page with the steps. This page has no use for it." : "Nothing is on it here.");
}
