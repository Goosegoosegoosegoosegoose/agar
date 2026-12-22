// Agar core: everything that doesn't need an iPad. Plain C, so it can be tested on any computer.
//
// Link between the plugin and the grid (three-byte MIDI messages, harmless if they reach a synth):
//   grid -> plugin   9F key 7F / 8F key 00   key down / up        (channel 16, key = row*16 + column, 0-127)
//                    AE cmd val              see AGAR_CMD_*       (channel 15)
//   plugin -> grid   AF key color            color of one key     (color = hue*8 + brightness)
//                    AE cmd val              see AGAR_CMD_*
#ifndef AGAR_H
#define AGAR_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define AGAR_VERSION 1
#define AGAR_KEYS 128

#define AGAR_ST_KEYON 0x9F
#define AGAR_ST_KEYOFF 0x8F
#define AGAR_ST_COLOR 0xAF
#define AGAR_ST_CMD 0xAE

enum {
    AGAR_CMD_SHOW = 1,   // plugin -> grid: show every color sent since the last SHOW
    AGAR_CMD_CLEAR = 2,  // plugin -> grid: all lights off
    AGAR_CMD_HELLO = 3,  // both ways. Value from the grid: version, +64 if it has per-key color
    AGAR_CMD_PING = 4,   // plugin -> grid, sent straight back
    AGAR_CMD_ALIVE = 5,  // plugin -> grid, about once a second
};

enum { AGAR_CABLE_NOTES = 0, AGAR_CABLE_GRID = 1 };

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

typedef struct {
    // Key presses, one ring per thread that can press keys.
    agar_ring from_link, from_screen;
    // Bytes for the grid when it is reached through the host instead of directly.
    agar_ring to_grid;

    // Shared with the lights and the screen.
    _Atomic uint8_t down[AGAR_KEYS];
    _Atomic int beat_on, lights_mode, step;
    _Atomic uint32_t notes, beats, blocks;
    _Atomic uint32_t tempo_x100;
    _Atomic int host_playing;

    // Audio thread only.
    int held_note[AGAR_KEYS];
    struct { int note; double left; } ringing[32];
    double free_pos;     // 16ths, when the host is stopped
    int64_t last_step;
    bool was_playing;

    // Lights thread only.
    uint8_t shown[AGAR_KEYS];
    bool shown_valid;
} agar_core;

void agar_init(agar_core *c);

// Audio thread. beat is the host's position in quarter notes.
void agar_render(agar_core *c, uint32_t frames, double sample_rate, double tempo, double beat, bool playing,
                 agar_emit emit, void *ctx);
// Audio thread: a message that came in through the host. Returns true if it was a grid message.
bool agar_host_midi(agar_core *c, const uint8_t *b, int len, uint32_t frame, agar_emit emit, void *ctx);
// Audio thread: stop everything that sounds.
void agar_silence(agar_core *c, agar_emit emit, void *ctx);

// Any one thread per ring.
bool agar_key(agar_ring *r, int key, bool is_down);

// Lights thread: the picture for time t (seconds), then only the changes since last time.
void agar_picture(agar_core *c, double t, uint8_t out[AGAR_KEYS]);
int agar_lights(agar_core *c, const uint8_t want[AGAR_KEYS], agar_send send, void *ctx);
void agar_lights_forget(agar_core *c);

int agar_note_for_key(int key);  // -1 for the bottom row
void agar_color_rgb(uint8_t color, uint8_t rgb[3]);
#define AGAR_COLOR(hue, level) ((uint8_t)((hue) * 8 + (level)))  // hue 0 = white, 1-15 round the wheel; level 0-7
#endif
