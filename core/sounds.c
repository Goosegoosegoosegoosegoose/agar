// The sounds a track can have: the models of dsp/, and the instruments that only the page in the browser has.
// A saved song knows them by their place in this list, so it only grows at its end.
#include "agar.h"
#include <stdio.h>
#include <string.h>

const agar_sound AGAR_SOUND[AGAR_SOUNDS] = {
    {"MIDI", -1, {0}, {50, 50, 50, 50, 50, 50, 50}, 0, "Only MIDI, for a synth of your own."},
    {"Filter", 0, {"resonance", "brightness", "wave"}, {30, 50, 25, 50, 50, 30, 0}, 10, "A wave with a sub under it, through a filter."},
    {"Phase", 1, {"formant", "amount", "slant"}, {30, 40, 50, 50, 40, 30, 0}, 10, "A sine that is pulled out of shape."},
    {"Twin", 8, {"distance", "square", "saw"}, {52, 50, 50, 50, 50, 30, 0}, 10, "Two waves next to each other, as far apart as you like."},
    {"Fold", 9, {"wave", "folds", "slant"}, {30, 35, 50, 50, 40, 30, 0}, 10, "A wave that is folded over and over."},
    {"FM", 10, {"ratio", "amount", "feedback"}, {47, 35, 50, 55, 20, 40, 0}, 10, "One sine shakes the pitch of another: bells, pianos, metal."},
    {"Formant", 11, {"spread", "formant", "shape"}, {40, 40, 40, 50, 50, 30, 0}, 10, "Short grains that sound like a vowel or an old sync lead."},
    {"Additive", 12, {"peaks", "place", "shape"}, {20, 15, 40, 55, 40, 40, 0}, 10, "Pure overtones, added up like the stops of an organ."},
    {"Wavetable", 13, {"bank", "row", "column"}, {10, 30, 40, 50, 50, 40, 0}, 10, "A map of waves to walk through."},
    {"Terrain", 5, {"terrain", "size", "place"}, {30, 40, 50, 50, 50, 30, 0}, 10, "A path in circles over a hilly landscape. The heights are the wave."},
    {"Chords", 14, {"chord", "inversion", "wave"}, {12, 30, 40, 60, 50, 40, 0}, 9, "Every note is a whole chord."},
    {"Ensemble", 6, {"chord", "brightness", "wave"}, {0, 50, 50, 65, 100, 50, 0}, 9, "Soft strings from an old string machine, in stereo."},
    {"Chip", 7, {"chord", "inversion", "pulse"}, {12, 10, 50, 35, 40, 80, 0}, 9, "The square waves of an old game."},
    {"Vowels", 15, {"voice", "size", "vowel"}, {30, 50, 30, 45, 90, 50, 0}, 9, "A voice that sings a vowel."},
    {"String", 19, {"stiffness", "brightness", "ringing"}, {30, 50, 60, 50, 0, 50, 0}, 5, "A plucked string."},
    {"Bar", 20, {"material", "brightness", "ringing"}, {30, 40, 60, 50, 0, 50, 0}, 5, "Something you strike: wood, glass, metal."},
    {"Swarm", 16, {"spread", "density", "grains"}, {20, 60, 70, 60, 90, 50, 0}, 7, "A cloud of small saws around the note."},
    {"Noise", 17, {"kind", "clock", "resonance"}, {50, 50, 85, 50, 30, 40, 0}, 7, "Noise through a filter that follows the note."},
    {"Particles", 18, {"spread", "density", "filter"}, {30, 50, 30, 60, 60, 50, 0}, 7, "Drops and crackles."},
    {"Kick", 21, {"punch", "brightness", "length"}, {30, 40, 45, 50, 0, 50, 0}, 2, "A bass drum. Play it low."},
    {"Snare", 22, {"noise", "tone", "length"}, {50, 50, 40, 50, 0, 50, 0}, 2, "A snare drum, tuned to the note."},
    {"Hat", 23, {"metal or noise", "brightness", "length"}, {40, 60, 30, 50, 0, 50, 0}, 2, "A hi-hat, tuned to the note."},
    {"Machine", 24, {"character", "brightness", "length"}, {50, 50, 50, 50, 0, 50, 0}, 2, "A drum kit on the usual keys: 36 kick, 38 snare, 42 and 46 hi-hats."},
#define PLAIN {50, 50, 50, 50, 50, 50, 50}
    {"Lyre", -1, {0}, PLAIN, 14, "A plucked string with a soft end."}, {"Bass", -1, {0}, PLAIN, 14, "A round bass."}, {"Bells", -1, {0}, PLAIN, 14, "Bells with a long end."}, {"Pad", -1, {0}, PLAIN, 14, "A wide pad that comes in slowly."},
    {"Keys", -1, {0}, PLAIN, 14, "An electric piano."}, {"Organ", -1, {0}, PLAIN, 14, "An organ with six pipes a note."}, {"Reed", -1, {0}, PLAIN, 14, "A reed with a little vibrato."}, {"Drums", -1, {0}, PLAIN, 14, "A drum kit on the usual keys."},
    {"Off", -1, {0}, PLAIN, 0, "No sound."}};

bool agar_sound_here(int plays, int sound) { return sound >= 0 && sound < (plays == AGAR_PLAYS_ALL ? AGAR_SOUNDS : AGAR_BROWSER_SOUNDS); }
const char *agar_sound_name(int plays, int sound) { return !sound && plays == AGAR_PLAYS_ALL ? "Usual" : AGAR_SOUND[sound].name; }
bool agar_shape_here(int sound, int shape) {  // drums, strings and bars end by themselves
    int model = AGAR_SOUND[sound].model;
    return shape == AP_LEVEL - AP_HARMONICS ? sound != AGAR_SOUNDS - 1 : model >= 0 && (model < 19 || shape < 3 || shape == AP_BLEND - AP_HARMONICS);
}
const char *agar_shape_words(int sound, int shape) {
    static const char *const REST[5] = {"how slowly it fades", "how much stays while a note is held", "dark or bright at the end", "mixes in its second sound", "how loud the track is"};
    return shape < 3 ? AGAR_SOUND[sound].words[shape] : REST[shape - 3];
}
const char *agar_chord_name(int value) {  // what Harmonics means where it chooses a chord
    static const char *const CHORDS[11] = {"octave", "fifth", "fourth", "minor", "minor 7", "minor 9", "minor 11", "6/9", "major 9", "major 7", "major"};
    int i = (int)(value * .01 * 1.02 * 11);
    return CHORDS[i > 10 ? 10 : i];
}
void agar_set_sound(agar_track *t, int sound) {  // and its settings, as they begin
    t->v[AP_SOUND] = (int16_t)sound;
    for (int i = 0; i < 7; i++) t->v[AP_HARMONICS + i] = AGAR_SOUND[sound].normal[i];
}
void agar_keep_sound(agar_track *to, const agar_track *from) { for (int p = AP_SOUND; p <= AP_LEVEL; p++) to->v[p] = from->v[p]; }
bool agar_sings(const agar_track *t) {
    int sound = t->v[AP_SOUND], model = AGAR_SOUND[sound].model;
    bool drums = model > 20 || !strcmp(AGAR_SOUND[sound].name, "Drums"), chord = model == 6 || model == 7 || model == 14;
    return !drums && !chord && model != 18 && sound != AGAR_SOUNDS - 1 && (sound || t->v[AP_CHANNEL] != 10);  // channel 10 is for drums, as everywhere
}
bool agar_is_sound(int param) { return param >= AP_SOUND && param <= AP_LEVEL; }
void agar_first_sounds(agar_pattern *p) {  // for a song that only had synths until now. Channel 10 is for drums, as everywhere
    static const uint8_t FIRST[AGAR_TRACKS] = {14, 1, 5, 22, 11, 15, 13};
    for (int i = 0; i < AGAR_TRACKS; i++) if (!p->t[i].v[AP_SOUND]) agar_set_sound(&p->t[i], p->t[i].v[AP_CHANNEL] == 10 ? 22 : FIRST[i]);
}
