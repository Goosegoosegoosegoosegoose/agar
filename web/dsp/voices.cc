// Many voices of a synthesizer that has one: notes go in, sound comes out. A sound is one of the models of plaits/dsp/voice.h
// with seven settings. There are 17 sounds: one for each MIDI channel, and one for the MPE tracks.
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include "plaits/dsp/voice.h"
#include "plaits/dsp/speech/lpc_speech_synth_words.h"

#ifdef __wasm__
#define API(type, name) extern "C" __attribute__((export_name(#name))) type name
#else
#define API(type, name) extern "C" type name
#endif
namespace plaits { extern const LPCSpeechSynthWordBankData word_banks_[LPC_SPEECH_SYNTH_NUM_WORD_BANKS] = {}; }  // no recorded words: speech_harmonics below keeps away from them

enum { VOICES = 20, BLOCK = plaits::kBlockSize, SOUNDS = 17, CHANNELS = 48 };
enum { HARMONICS, TIMBRE, MORPH, DECAY, HOLD, COLOR, BLEND, LEVEL, SETTINGS };
enum { STRINGS = 6, CHIP = 7, SPEECH = 15, KICK = 21, SNARE = 22, HAT = 23, KIT = 24 };  // KIT: drums on their usual keys
static const float RATE = 48000.f, IN_TUNE = 12.f * -.0038427f;  // the models are tuned for 47872.34 samples a second

struct Sound { int model; float set[SETTINGS]; };
struct Channel { float bend, press, slide; bool pedal; };  // 0-15 plain notes, 16-31 MPE, 32-47 played live with a channel per note
struct Player {
  plaits::Voice voice; plaits::Patch patch; plaits::Modulations with;
  char memory[16384];
  int channel, sound, key, model;  // key: the note that ends it
  float note, velocity, gain;
  bool on, held, waits;  // waits for the pedal
  int age, quiet;
};
static Player* players;
static Sound sounds[SOUNDS];
static Channel channels[CHANNELS];
static float step, at, line[3][BLOCK + 4], out[3][1024];  // left, right, the part for the room. at: where the next sample is read

// How loud a model is, and how much of it goes to the room, so that they all fit beside each other
static const float TRIM[25] = {0.8f, 0.28f, 1, 1, 1, 0.29f, 0.38f, 1.13f, 0.47f, 0.39f, 0.37f, 0.77f, 0.45f, 0.8f, 0.62f, 0.99f, 0.26f, 0.82f, 0.7f, 2.26f, 0.58f, 1.15f, 0.9f, 0.92f, 1};
static const float ROOM[25] = {.4f, .4f, 0, 0, 0, .5f, .6f, .3f, .4f, .4f, .5f, .4f, .5f, .5f, .5f, .4f, .6f, .4f, .6f, .6f, .6f, .05f, .2f, .15f, .15f};

static int most(int model) { return model == 14 || model == 18 || (model >= 20 && model <= SNARE) ? 6 : 10; }  // voices of one sound at a time: some models are a lot of work

API(void, voices_open)(float rate) {
  if (!players) players = new Player[VOICES]();
  for (int i = 0; i < VOICES; i++) { stmlib::BufferAllocator a(players[i].memory, sizeof players[i].memory); players[i].voice.Init(&a); players[i].on = false; }
  for (int i = 0; i < CHANNELS; i++) channels[i] = {0, 0, .5f, false};
  step = RATE / rate; at = BLOCK + 2;
}
API(void, voices_set)(int sound, int which, float value) { if (sound >= 0 && sound < SOUNDS && which >= 0 && which < SETTINGS) sounds[sound].set[which] = value; }
API(void, voices_model)(int sound, int model) { sounds[sound].model = model; }
API(int, voices_playing)(void) { int n = 0; for (int i = 0; i < VOICES; i++) n += players[i].on; return n; }

struct Hit { int key, model; float note, harmonics, timbre, morph, gain; };  // the kit: which model, tuned to what
static const Hit KEYS[] = {
  {35, KICK, 31, .2f, .35f, .68f, 1.2f}, {36, KICK, 33, .35f, .45f, .58f, 1.2f}, {37, SNARE, 74, .15f, .7f, .05f, .8f}, {38, SNARE, 54, .55f, .5f, .4f, .9f}, {40, SNARE, 58, .7f, .6f, .35f, .9f},
  {39, 17, 78, .5f, .75f, .35f, .5f}, {42, HAT, 90, .4f, .6f, .15f, .7f}, {44, HAT, 88, .5f, .5f, .22f, .65f}, {46, HAT, 90, .4f, .6f, .62f, .45f}, {49, HAT, 84, .75f, .4f, .9f, .4f}, {57, HAT, 80, .75f, .45f, .9f, .4f},
  {51, HAT, 96, .15f, .7f, .8f, .3f}, {59, HAT, 92, .2f, .7f, .8f, .3f}, {53, HAT, 76, .05f, .5f, .7f, .3f}, {54, HAT, 100, .8f, .8f, .2f, .6f}, {69, HAT, 104, .9f, .8f, .1f, .7f}, {70, HAT, 108, .9f, .9f, .08f, .7f}, {56, 20, 79, .35f, .6f, .2f, .7f}};
static const Hit TOM = {0, KICK, 0, .3f, .4f, .5f, .9f};
static const Hit& hit(int key) { for (const Hit& h : KEYS) if (h.key == key) return h; return TOM; }

static void let_go(Player& p) { p.held = p.waits = false; }
API(void, voices_off)(int channel, int key) {
  Player* first = 0;
  for (int i = 0; i < VOICES; i++) { Player& p = players[i]; if (p.on && p.held && !p.waits && p.channel == channel && p.key == key && (!first || p.age > first->age)) first = &p; }
  if (first) { if (channels[channel].pedal) first->waits = true; else let_go(*first); }
}
API(void, voices_on)(int channel, int sound, int key, int velocity) {
  const Sound& s = sounds[sound];
  int model = s.model;
  float note = key;
  if (model == KIT) {
    const Hit& h = hit(key);
    model = h.model; note = &h == &TOM ? 38 + (key - 41) * 1.6f : h.note;
  }
  if (model < 0 || model > HAT) return;
  Player* best = 0; float worst = 1e9f; int used = 0;
  for (int i = 0; i < VOICES; i++) used += players[i].on && players[i].sound == sound;
  for (int i = 0; i < VOICES; i++) {
    Player& p = players[i];
    if (used >= most(model) && !(p.on && p.sound == sound)) continue;  // it takes one of its own
    if (p.on && p.sound == sound && p.channel == channel && p.key == key) { best = &p; break; }  // the same key again: the same string
    const float use = !p.on ? (p.voice.active_engine() == model ? -2 : -1) : (p.held ? 1e6f : 1e3f) - p.age * 1e-3f;
    if (use < worst) worst = use, best = &p;
  }
  if (s.model == KIT && (key == 42 || key == 44)) for (int i = 0; i < VOICES; i++) if (players[i].on && players[i].sound == sound && players[i].key == 46) players[i].on = false;  // a closed hat ends an open one
  Player& p = *best;
  p.channel = channel; p.sound = sound; p.key = key; p.model = model; p.note = note; p.velocity = velocity / 127.f;
  p.on = p.held = true; p.waits = false; p.age = p.quiet = 0;
  p.patch = {};
  p.patch.engine = model;
  p.gain = s.model == KIT ? hit(key).gain : 1;
}
API(void, voices_bend)(int channel, float half_steps) { channels[channel].bend = half_steps; }
API(void, voices_press)(int channel, float v) { channels[channel].press = v; }
API(void, voices_slide)(int channel, float v) { channels[channel].slide = v; }
API(void, voices_pedal)(int channel, int down) {
  channels[channel].pedal = down;
  if (!down) for (int i = 0; i < VOICES; i++) if (players[i].on && players[i].waits && players[i].channel == channel) let_go(players[i]);
}
API(void, voices_quiet)(int sound) { for (int i = 0; i < VOICES; i++) if (sound < 0 || players[i].sound == sound) { if (players[i].on && !players[i].held) players[i].on = false; let_go(players[i]); } }

static float inside(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void block(void) {  // the next 12 samples of everybody
  for (int k = 0; k < 3; k++) { for (int i = 0; i < 4; i++) line[k][i] = line[k][BLOCK + i]; for (int i = 4; i < BLOCK + 4; i++) line[k][i] = 0; }
  for (int n = 0; n < VOICES; n++) {
    Player& p = players[n];
    if (!p.on) continue;
    const Sound& s = sounds[p.sound]; const Channel& c = channels[p.channel]; const bool kit = s.model == KIT;
    const bool pulse = p.age < 40;  // 10 ms, long enough for the trigger to arrive
    plaits::Patch& a = p.patch; plaits::Modulations& m = p.with;
    a.note = p.note + c.bend + IN_TUNE;
    if (kit) {  // here the settings move all drums a little
      const Hit& h = hit(p.key);
      a.harmonics = inside(h.harmonics + (s.set[HARMONICS] - .5f) * .8f); a.timbre = inside(h.timbre + (s.set[TIMBRE] - .5f) * .8f); a.morph = inside(h.morph + (s.set[MORPH] - .5f) * .8f);
    } else {
      a.harmonics = s.set[HARMONICS] * (p.model == SPEECH ? .333f : 1); a.timbre = inside(s.set[TIMBRE] + (c.slide - .5f) * .8f + c.press * .15f); a.morph = s.set[MORPH];
    }
    a.decay = kit ? .3f : s.set[DECAY]; a.lpg_colour = s.set[COLOR];
    m = {};
    m.timbre_patched = true;  // the chip model would add an envelope of its own
    m.trigger_patched = p.model != CHIP;  // and an arpeggio
    m.level_patched = true;
    m.trigger = pulse ? 1.f : 0.f;
    const float hold = p.held && !kit ? s.set[HOLD] : 0, press = p.held ? c.press : 0;
    m.level = pulse ? p.velocity : fmaxf(p.velocity * hold, press);
    m.level *= m.level;  // it is pressed flat inside
    plaits::Voice::Frame f[BLOCK];
    p.voice.Render(a, m, f, BLOCK);
    p.age++;
    const float g = s.set[LEVEL] * (.35f + .65f * p.velocity) * TRIM[p.model] * p.gain / 32768.f, room = ROOM[p.model] * g, other = s.set[BLEND];
    int peak = 0;
    for (int i = 0; i < BLOCK; i++) {
      const float x = f[i].out, y = f[i].aux, left = x + (y - x) * other, right = p.model == STRINGS ? y + (x - y) * other : left;
      line[0][i + 4] += left * g; line[1][i + 4] += right * g; line[2][i + 4] += (left + right) * .5f * room;
      const int l = abs(f[i].out) + abs(f[i].aux); if (l > peak) peak = l;
    }
    if (peak > 24 || pulse) p.quiet = 0; else if (++p.quiet > 400 && (!p.held || hold < .02f || p.model > 18)) p.on = false;  // 0.1 s of silence
  }
}
API(float*, voices_out)(int k) { return out[k]; }
API(void, voices_render)(int from, int n) {  // samples from..from+n of out, at the rate of the player
  for (int i = from; i < from + n; i++) {
    while (at >= BLOCK + 2) { block(); at -= BLOCK; }
    const int j = (int)at; const float t = at - j;  // j is 2 to BLOCK + 1
    for (int k = 0; k < 3; k++) {
      const float* l = line[k] + j; const float a = l[-1], b = l[0], c = l[1], d = l[2];
      out[k][i] = b + .5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
    }
    at += step;
  }
}
