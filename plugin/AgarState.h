// What the audio thread, the grid link and the screen share. Plain memory, no Objective-C objects owned here.
#import <AudioToolbox/AudioToolbox.h>
#import "../core/agar.h"
#import "../dsp/voices.h"

typedef NS_ENUM(int, AgarRoute) { AgarRouteNone = 0, AgarRouteDirect = 1, AgarRouteHost = 2 };

typedef struct {
    agar_core core;
    _Atomic int route;            // AgarRoute: how the grid is reached right now
    _Atomic int hostHello;        // a hello from the grid that came in through the host (0 = none)
    _Atomic int hostPong;         // value + 1 of the last ping answer through the host
    _Atomic uint64_t hostPongAt;
    _Atomic uint32_t longestGapUs;  // longest wait between two audio blocks

    // Audio thread only. The blocks are owned by AgarAudioUnit.
    __unsafe_unretained AUMIDIOutputEventBlock midiOut;
    __unsafe_unretained AUHostMusicalContextBlock musicalContext;
    __unsafe_unretained AUHostTransportStateBlock transportState;
    double sampleRate;
    float *scratch;
    uint32_t scratchFrames;
    uint64_t lastBlockAt;
    double usPerTick;             // mach time to microseconds

    // Only in the plugin that has a sound of its own. Audio thread, too.
    voices *voices;
    int16_t told[AGAR_TRACKS][AGAR_SETTINGS + 1];  // the sounds as the voices know them
    struct { uint32_t frame; uint8_t cable, b[3]; int8_t track; } sound[4096];
    int sounds;
    uint8_t liveNote[16][128];    // played right now on an instrument: its track + 1
    int rpn[16];                  // which setting each of its channels is about to send
    float liveBend;               // how far its bends go, once it has said so. 0: it hasn't
} AgarState;
