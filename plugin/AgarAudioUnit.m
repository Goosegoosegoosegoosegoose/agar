#import "AgarAudioUnit.h"
#import "AgarMemory.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMIDI/CoreMIDI.h>
#import <mach/mach_time.h>

typedef struct { AgarState *state; AUEventSampleTime now; } HostOut;
enum { CableLive = 3 };  // for the voices: an instrument that is played and not recorded

static void Sound(AgarState *st, uint32_t frame, int cable, int track, const uint8_t b[3]) {
    if (!st->voices || st->sounds == (int)(sizeof st->sound / sizeof *st->sound)) return;
    int i = st->sounds++;
    for (; i && st->sound[i - 1].frame > frame; i--) st->sound[i] = st->sound[i - 1];  // they come nearly in order
    st->sound[i].frame = frame;
    st->sound[i].cable = (uint8_t)cable;
    st->sound[i].track = (int8_t)track;
    memcpy(st->sound[i].b, b, 3);
}

static void EmitToHost(void *context, uint32_t frame, int cable, const uint8_t bytes[3]) {
    HostOut *out = context;
    int track = out->state->core.from;
    bool again = cable == AGAR_CABLE_NOTES && bytes[0] >> 4 == 9 && track >= 0 && (bytes[0] & 15) != out->state->core.song.p.t[track].v[AP_CHANNEL] - 1;  // the same note for one more synth
    if (cable != AGAR_CABLE_GRID && !again) Sound(out->state, frame, cable, track, bytes);
    int length = bytes[0] >> 4 == 0xD ? 2 : 3;  // channel pressure has two bytes
    if (out->state->midiOut) out->state->midiOut(out->now + frame, (uint8_t)cable, length, bytes);
}

// While Rec is on the core plays what an instrument plays, and records it. Otherwise it is heard here, with the chosen track's sound.
static void PlayLive(AgarState *st, uint32_t frame, const uint8_t b[3]) {
    int kind = b[0] >> 4, channel = b[0] & 15, track = st->core.song.cur;
    uint8_t *on = &st->liveNote[channel][b[1] & 127];
    if (!st->voices) return;
    if (kind == 11 && (b[1] == 101 || b[1] == 100)) st->rpn[channel] = b[1] == 101 ? b[2] << 7 | (st->rpn[channel] & 127) : (st->rpn[channel] & ~127) | b[2];
    if (kind == 11 && b[1] == 6 && !st->rpn[channel] && b[2] && b[2] <= 96) st->liveBend = b[2];  // RPN 0 is the bend range
    if (kind == 8 || (kind == 9 && !b[2])) {
        if (*on) Sound(st, frame, CableLive, *on - 1, b);
        *on = 0;
    } else if (!st->core.song.recording) {
        if (kind == 9) {
            *on = (uint8_t)(track + 1);
            voices_range(st->voices, CableLive, st->liveBend ? st->liveBend : st->core.song.p.t[track].mpe ? 48 : 2);
        }
        if (kind != 10 && kind != 12) Sound(st, frame, CableLive, track, b);
    }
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
    if (b[0] < 0x80 || b[0] >= 0xF0) return;
    if (atomic_load(&st->core.pads) == 2 && agar_pads_answer(message)) return;  // it tells the link how its pads are laid out. No music
    PlayLive(st, frame, message);
    agar_instrument(&st->core, frame, message);
}

// The sounds the tracks have now, then everything that was played in this block, each at its place.
static void RenderVoices(AgarState *st, uint32_t frames, AudioBufferList *output) {
    voices *v = st->voices;
    frames = MIN(frames, 4096);
    for (int i = 0; i < AGAR_TRACKS; i++) {
        const int16_t *now = &st->core.song.p.t[i].v[AP_SOUND];
        if (!memcmp(now, st->told[i], sizeof st->told[i])) continue;
        if (now[0] != st->told[i][0]) { voices_quiet(v, i); voices_model(v, i, AGAR_SOUND[now[0]].model); }
        for (int k = 0; k < AGAR_SETTINGS; k++) voices_set(v, i, k, now[k + 1] / 100.f);
        memcpy(st->told[i], now, sizeof st->told[i]);
    }
    uint32_t at = 0;
    for (int i = 0; i < st->sounds; i++) {
        uint32_t to = MIN(st->sound[i].frame, frames);
        if (to > at) { voices_render(v, (int)at, (int)(to - at)); at = to; }
        voices_midi(v, st->sound[i].cable, st->sound[i].track, st->sound[i].b[0], st->sound[i].b[1], st->sound[i].b[2]);
    }
    if (at < frames) voices_render(v, (int)at, (int)(frames - at));
    st->sounds = 0;
    for (UInt32 i = 0; i < output->mNumberBuffers; i++) if (output->mBuffers[i].mData) memcpy(output->mBuffers[i].mData, voices_out(v, i & 1), frames * sizeof(float));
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
    BOOL _sounds;  // the plugin that is an instrument itself
}

- (instancetype)initWithComponentDescription:(AudioComponentDescription)description
                                     options:(AudioComponentInstantiationOptions)options
                                       error:(NSError **)outError {
    self = [super initWithComponentDescription:description options:options error:outError];
    if (!self) return nil;
    _state = calloc(1, sizeof *_state);
    agar_init(&_state->core);
    _memory = [[AgarMemory alloc] initWithState:_state];
    _sounds = description.componentType == kAudioUnitType_MusicDevice;
    if (_sounds) {
        atomic_store(&_state->core.plays, AGAR_PLAYS_MODELS);
        [self takeLastSong];
    }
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
    if (_state) { free(_state->scratch); if (_state->voices) voices_free(_state->voices); agar_free(&_state->core); }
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
    if (length > 0) {
        NSData *song = [text subdataWithRange:NSMakeRange(0, length)];
        state[@"agar"] = song;
        [self keepSong:song];
    }
    return state;
}

- (void)setFullState:(NSDictionary<NSString *, id> *)state {
    [super setFullState:state];
    NSData *text = state[@"agar"];
    if ([text isKindOfClass:NSData.class] && text.length <= 1 << 25 && agar_restore(&_state->core, text.bytes, (int)text.length)) [self keepSong:text];
}

// A new Petri with sounds begins with the song of the Petri that was saved or opened last, so nothing has to be made again
// when one takes the place of the other.
+ (NSURL *)lastSong {
    NSURL *place = [NSFileManager.defaultManager URLForDirectory:NSApplicationSupportDirectory inDomain:NSUserDomainMask appropriateForURL:nil create:YES error:nil];
    return [place URLByAppendingPathComponent:@"last song.txt"];
}
- (void)keepSong:(NSData *)song {
    NSURL *file = AgarAudioUnit.lastSong;
    if (file) dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{ [song writeToURL:file atomically:YES]; });
}
- (void)takeLastSong {
    NSURL *file = AgarAudioUnit.lastSong;
    NSData *song = file ? [NSData dataWithContentsOfURL:file] : nil;
    if (song.length && song.length <= 1 << 25 && agar_restore_sounding(&_state->core, song.bytes, (int)song.length)) return;
    static char text[1 << 16];  // the song a new Petri has, with sounds
    @synchronized (AgarAudioUnit.class) {
        int length = agar_store(&_state->core, text, sizeof text);
        if (length > 0) agar_restore_sounding(&_state->core, text, length);
    }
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
    if (_sounds) {
        if (_state->voices) voices_free(_state->voices);
        _state->voices = voices_new((float)_state->sampleRate);
        memset(_state->told, 255, sizeof _state->told);  // told nothing yet
        memset(_state->liveNote, 0, sizeof _state->liveNote);
        _state->sounds = 0;
    }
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
        // Silence, unless this is the one with sounds.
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
        if (!st->voices) return noErr;
        RenderVoices(st, frames, output);
        if (voices_playing(st->voices)) *flags &= ~kAudioUnitRenderAction_OutputIsSilence;
        return noErr;
    };
}

@end
