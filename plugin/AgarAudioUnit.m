#import "AgarAudioUnit.h"
#import "AgarMemory.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMIDI/CoreMIDI.h>
#import <mach/mach_time.h>

typedef struct { AgarState *state; AUEventSampleTime now; } HostOut;

static void EmitToHost(void *context, uint32_t frame, int cable, const uint8_t bytes[3]) {
    HostOut *out = context;
    int length = bytes[0] >> 4 == 0xD ? 2 : 3;  // channel pressure has two bytes
    if (out->state->midiOut) out->state->midiOut(out->now + frame, (uint8_t)cable, length, bytes);
}

// Two kinds of messages come in through the host: the grid's keys, if it is wired up there, and an instrument to record.
static void FromHost(AgarState *st, uint32_t frame, const uint8_t *b, int length) {
    if (length < 2) return;
    if (b[0] == AGAR_ST_CMD) {
        if (length < 3) return;
        if (b[1] == AGAR_CMD_HELLO) atomic_store(&st->hostHello, b[2] | 0x100);
        if (b[1] == AGAR_CMD_PING) {
            atomic_store(&st->hostPongAt, mach_absolute_time());
            atomic_store(&st->hostPong, b[2] + 1);
        }
        return;
    }
    int route = atomic_load(&st->route);
    bool old = (b[0] == AGAR_ST_OLD_KEYON || b[0] == AGAR_ST_OLD_KEYOFF) && route != AgarRouteNone && atomic_load(&st->core.old_script);
    if (b[0] >> 4 == 0xA || old) {
        // Linked directly as well? Then this press has already arrived.
        if (route != AgarRouteDirect) agar_host_midi(&st->core, b, length);
        return;
    }
    const uint8_t message[3] = {b[0], b[1], length > 2 ? b[2] : 0};  // pressure has only two bytes
    if (b[0] >= 0x80 && b[0] < 0xF0) agar_instrument(&st->core, frame, message);
}

@implementation AgarAudioUnit {
    AgarState *_state;
    AgarLink *_link;
    AgarMemory *_memory;
    AUAudioUnitBusArray *_inputs, *_outputs;
    AUAudioUnitBus *_output;
    AUMIDIOutputEventBlock _midiOut;
    AUHostMusicalContextBlock _musicalContext;
    AUHostTransportStateBlock _transportState;
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)description
                                     options:(AudioComponentInstantiationOptions)options
                                       error:(NSError **)outError {
    self = [super initWithComponentDescription:description options:options error:outError];
    if (!self) return nil;
    _state = calloc(1, sizeof *_state);
    agar_init(&_state->core);
    _memory = [[AgarMemory alloc] initWithState:_state];
    mach_timebase_info_data_t tb;
    mach_timebase_info(&tb);
    _state->usPerTick = (double)tb.numer / tb.denom / 1000;
    AVAudioFormat *format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2];
    _output = [[AUAudioUnitBus alloc] initWithFormat:format error:outError];
    if (!_output) return nil;
    _inputs = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeInput busses:@[]];
    _outputs = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses:@[ _output ]];
    self.maximumFramesToRender = 4096;
    _link = [[AgarLink alloc] initWithState:_state];
    [_link start];
    return self;
}

- (void)dealloc {
    [_link stop];
    [_memory stop];
    if (_state) { free(_state->scratch); agar_free(&_state->core); }
    free(_state);
}

- (AgarState *)state { return _state; }
- (AgarLink *)link { return _link; }
- (AUAudioUnitBusArray *)inputBusses { return _inputs; }
- (AUAudioUnitBusArray *)outputBusses { return _outputs; }
- (NSArray<NSString *> *)MIDIOutputNames { return @[ @"Agar notes", @"Agar grid lights", @"Agar MPE" ]; }
- (NSInteger)virtualMIDICableCount { return 1; }
- (MIDIProtocolID)AudioUnitMIDIProtocol { return kMIDIProtocol_1_0; }

// The song is saved with the host's session, as plain text.
- (NSDictionary<NSString *, id> *)fullState {
    NSMutableDictionary *state = [NSMutableDictionary dictionaryWithDictionary:[super fullState] ?: @{}];
    NSMutableData *text = nil;
    int length = -1;
    for (int size = 1 << 20; length < 0 && size <= 1 << 25; size <<= 1) {  // many patterns need more room
        text = [NSMutableData dataWithLength:size];
        length = agar_store(&_state->core, text.mutableBytes, size);
    }
    if (length > 0) state[@"agar"] = [text subdataWithRange:NSMakeRange(0, length)];
    return state;
}

- (void)setFullState:(NSDictionary<NSString *, id> *)state {
    [super setFullState:state];
    NSData *text = state[@"agar"];
    if ([text isKindOfClass:NSData.class] && text.length <= 1 << 25) agar_restore(&_state->core, text.bytes, (int)text.length);
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError {
    if (![super allocateRenderResourcesAndReturnError:outError]) return NO;
    _midiOut = self.MIDIOutputEventBlock;
    _musicalContext = self.musicalContextBlock;
    _transportState = self.transportStateBlock;
    _state->midiOut = _midiOut;
    _state->musicalContext = _musicalContext;
    _state->transportState = _transportState;
    _state->sampleRate = _output.format.sampleRate;
    free(_state->scratch);
    _state->scratchFrames = self.maximumFramesToRender;
    _state->scratch = calloc(_state->scratchFrames, sizeof(float));
    _state->lastBlockAt = 0;
    return YES;
}

- (void)deallocateRenderResources {
    _state->midiOut = nil;
    _state->musicalContext = nil;
    _state->transportState = nil;
    _midiOut = nil;
    _musicalContext = nil;
    _transportState = nil;
    [super deallocateRenderResources];
}

- (AUInternalRenderBlock)internalRenderBlock {
    AgarState *st = _state;
    return ^AUAudioUnitStatus(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *timestamp, AVAudioFrameCount frames,
                              NSInteger bus, AudioBufferList *output, const AURenderEvent *events, AURenderPullInputBlock pull) {
        (void)bus; (void)pull;
        // No sound of its own.
        for (UInt32 i = 0; i < output->mNumberBuffers; i++) {
            AudioBuffer *b = &output->mBuffers[i];
            if (!b->mData && frames <= st->scratchFrames) {
                b->mData = st->scratch;
                b->mDataByteSize = frames * sizeof(float);
            }
            if (b->mData) memset(b->mData, 0, b->mDataByteSize);
        }
        *flags |= kAudioUnitRenderAction_OutputIsSilence;

        uint64_t at = mach_absolute_time();
        if (st->lastBlockAt) {
            uint32_t us = (uint32_t)((double)(at - st->lastBlockAt) * st->usPerTick);
            if (us > atomic_load(&st->longestGapUs)) atomic_store(&st->longestGapUs, us);
        }
        st->lastBlockAt = at;

        HostOut out = {st, (AUEventSampleTime)timestamp->mSampleTime};
        for (const AURenderEvent *e = events; e; e = e->head.next) {
            AUEventSampleTime ahead = e->head.eventSampleTime - out.now;  // "at once" is far in the past
            uint32_t frame = ahead <= 0 ? 0 : ahead >= frames ? frames - 1 : (uint32_t)ahead;
            if (e->head.eventType == AURenderEventMIDI) {
                FromHost(st, frame, e->MIDI.data, e->MIDI.length);
            } else if (e->head.eventType == AURenderEventMIDIEventList) {
                const MIDIEventPacket *p = &e->MIDIEventsList.eventList.packet[0];
                for (UInt32 i = 0; i < e->MIDIEventsList.eventList.numPackets; i++, p = MIDIEventPacketNext(p))
                    for (UInt32 w = 0; w < p->wordCount; w++) {
                        UInt32 word = p->words[w];
                        if (word >> 28 != 2) continue;  // MIDI 1.0 channel messages
                        const uint8_t b[3] = {(uint8_t)(word >> 16), (uint8_t)(word >> 8 & 0x7F), (uint8_t)(word & 0x7F)};
                        FromHost(st, frame, b, 3);
                    }
            }
        }

        double tempo = 120, beat = 0;
        BOOL playing = NO;
        if (st->musicalContext) st->musicalContext(&tempo, NULL, NULL, &beat, NULL, NULL);
        if (st->transportState) {
            AUHostTransportStateFlags transport = 0;
            if (st->transportState(&transport, NULL, NULL, NULL)) playing = (transport & AUHostTransportStateMoving) != 0;
        }
        agar_render(&st->core, frames, st->sampleRate, tempo, beat, playing, EmitToHost, &out);
        return noErr;
    };
}

@end
