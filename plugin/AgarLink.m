#import "AgarLink.h"
#import <CoreMIDI/CoreMIDI.h>
#import <mach/mach_time.h>

static double MsSince(uint64_t then) {
    static mach_timebase_info_data_t tb;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ mach_timebase_info(&tb); });
    return (double)(mach_absolute_time() - then) * tb.numer / tb.denom / 1e6;
}

@interface AgarLink ()
@property (atomic, readwrite, copy) NSString *gridName;
@property (atomic, readwrite, copy) NSArray<NSString *> *devices;
@property (atomic, readwrite) BOOL gridHasColor;
@property (atomic, readwrite) double replyMs;
@end

static char kOnQueue;
static _Atomic(void *) sOwner;  // the Petri that has the grid. Compared, never used
static NSString *const kPads = @"pads";

@implementation AgarLink {
    AgarState *_state;
    dispatch_queue_t _queue;
    dispatch_source_t _timer;
    MIDIClientRef _client;
    MIDIPortRef _in, _out;
    NSMutableDictionary<NSNumber *, NSNumber *> *_candidates;  // source -> destination
    MIDIEndpointRef _grid;                                     // destination, once it has answered
    uint8_t _batch[AGAR_KEYS * 3 + 16];
    int _batchLength;
    agar_song _song;  // this thread's copy
    uint64_t _pingAt, _heardAt;
    int _tick, _pingValue;
    MIDIEndpointRef _padsIn, _padsOut;  // an instrument with lights, 0 if there is none
    BOOL _padsHeard;                    // it is connected, for its answers
    agar_pads _pads;
    agar_pad_colors _want;
    agar_ring _fromPads;                // written by CoreMIDI's thread

    // Written by CoreMIDI's thread, read on _queue.
    _Atomic uint32_t _helloFrom;
    _Atomic int _hello, _pong;
    _Atomic uint64_t _pongAt;
}

- (instancetype)initWithState:(AgarState *)state {
    if ((self = [super init])) {
        _state = state;
        _queue = dispatch_queue_create("agar.link", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
        dispatch_queue_set_specific(_queue, &kOnQueue, &kOnQueue, NULL);
        _candidates = [NSMutableDictionary dictionary];
        _gridName = @"";
        _devices = @[];
    }
    return self;
}

#pragma mark Start and stop

- (void)claim { atomic_store(&sOwner, (__bridge void *)self); }
- (BOOL)owns {
    void *nobody = NULL;
    return atomic_load(&sOwner) == (__bridge void *)self || atomic_compare_exchange_strong(&sOwner, &nobody, (__bridge void *)self);
}

- (void)start {
    [self claim];
    // Made on the main thread: CoreMIDI reports plugged and unplugged devices there.
    __weak AgarLink *weakSelf = self;
    void (^open)(void) = ^{ [weakSelf open]; };
    if (NSThread.isMainThread) open(); else dispatch_async(dispatch_get_main_queue(), open);
}

- (void)open {
    if (_timer) return;
    __weak AgarLink *weakSelf = self;
    if (MIDIClientCreateWithBlock(CFSTR("Agar"), &_client, ^(const MIDINotification *n) { (void)n; }) == noErr) {
        MIDIOutputPortCreate(_client, CFSTR("Agar out"), &_out);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        MIDIInputPortCreateWithBlock(_client, CFSTR("Agar in"), &_in, ^(const MIDIPacketList *list, void *source) {
            AgarLink *me = weakSelf;
            if (!me) return;
            const MIDIPacket *p = &list->packet[0];
            for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIPacketNext(p))
                [me receive:p->data length:p->length from:(uint32_t)(uintptr_t)source];
        });
#pragma clang diagnostic pop
    }
    _timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, _queue);
    dispatch_source_set_timer(_timer, DISPATCH_TIME_NOW, NSEC_PER_SEC / 30, NSEC_PER_MSEC * 2);
    dispatch_source_set_event_handler(_timer, ^{ [weakSelf tick]; });
    dispatch_resume(_timer);
}

- (void)stop {
    if (_timer) dispatch_source_cancel(_timer);
    // Waits for a tick in progress, so nothing touches the shared state afterwards.
    if (dispatch_get_specific(&kOnQueue)) [self goDark];
    else dispatch_sync(_queue, ^{ [self goDark]; });
    _timer = nil;
    void *me = (__bridge void *)self;
    atomic_compare_exchange_strong(&sOwner, &me, NULL);  // the next one that asks has it
    if (_client) MIDIClientDispose(_client);
    _client = 0;
}

- (void)goDark {
    [self padsOff];
    if (_grid) {
        const uint8_t clear[3] = {AGAR_ST_CMD, AGAR_CMD_CLEAR, 0};
        [self queue:clear];
        [self flush];
    }
    _grid = 0;
}

#pragma mark From the grid (CoreMIDI's thread)

- (void)receive:(const uint8_t *)d length:(int)length from:(uint32_t)source {
    if (source == _padsIn) {  // only what says how it is laid out. Its notes come through the host
        for (int i = 0; i + 2 < length;) {
            if (d[i] < 0x80 || d[i] >= 0xF0) { i++; continue; }
            if ((d[i] & 0xE0) == 0xC0) { i += 2; continue; }
            const uint8_t b[3] = {d[i], d[i + 1], d[i + 2]};
            if (agar_pads_answer(b)) agar_ring_push(&_fromPads, (uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2]);
            i += 3;
        }
        return;
    }
    for (int i = 0; i + 2 < length;) {
        uint8_t s = d[i];
        if (s < 0x80 || s >= 0xF0) { i++; continue; }
        if ((s & 0xE0) == 0xC0) { i += 2; continue; }  // two-byte messages
        uint8_t a = d[i + 1], b = d[i + 2];
        i += 3;
        if (s == AGAR_ST_CMD && a == AGAR_CMD_HELLO) {
            atomic_store(&_helloFrom, source);
            atomic_store(&_hello, b | 0x100);
        } else if (s == AGAR_ST_CMD && a == AGAR_CMD_PING) {
            atomic_store(&_pongAt, mach_absolute_time());
            atomic_store(&_pong, b + 1);
        } else if (atomic_load(&_state->route) == AgarRouteDirect) {
            const uint8_t message[3] = {s, a, b};
            agar_key_message(&_state->core, &_state->core.from_link, message);
        }
    }
}

#pragma mark Thirty times a second

- (void)tick {
    AgarState *st = _state;
    if (!self.owns) {  // another Petri has the grid now
        if (atomic_load(&st->route) == AgarRouteDirect) {
            atomic_store(&st->route, AgarRouteNone);
            atomic_store(&st->core.let_go, 1);
            _grid = 0;
            self.gridName = @"";
        }
        [self padsOff];
        return;
    }
    int hello = atomic_exchange(&_hello, 0);
    if (hello) {
        NSNumber *destination = _candidates[@(atomic_load(&_helloFrom))];
        if (destination) {
            _grid = destination.unsignedIntValue;
            [self linkedBy:AgarRouteDirect hello:hello & 0x7F];
            self.gridName = [self nameOf:_grid];
        }
    }
    int hostHello = atomic_exchange(&st->hostHello, 0);
    if (hostHello && atomic_load(&st->route) != AgarRouteDirect) {
        [self linkedBy:AgarRouteHost hello:hostHello & 0x7F];
        self.gridName = @"";
    }

    int pong = atomic_exchange(&_pong, 0);
    uint64_t at = atomic_load(&_pongAt);
    if (!pong && (pong = atomic_exchange(&st->hostPong, 0))) at = atomic_load(&st->hostPongAt);
    if (pong) {
        _heardAt = mach_absolute_time();
        if (pong - 1 == _pingValue) self.replyMs = MsSince(_pingAt) - MsSince(at);
    }

    int route = atomic_load(&st->route);
    if (route != AgarRouteNone && MsSince(_heardAt) > 3500) {  // unplugged
        atomic_store(&st->route, route = AgarRouteNone);
        _grid = 0;
        self.gridName = @"";
        atomic_store(&st->core.let_go, 1);  // no key stays down, no note keeps sounding
    }

    if (_tick++ % 30 == 0) {
        if (route == AgarRouteNone) {
            [self look];
        } else {
            _pingValue = (_pingValue + 1) % 128;
            _pingAt = mach_absolute_time();
            const uint8_t alive[3] = {AGAR_ST_CMD, AGAR_CMD_ALIVE, 0}, ping[3] = {AGAR_ST_CMD, AGAR_CMD_PING, (uint8_t)_pingValue};
            [self queue:alive];
            [self queue:ping];
            [self flush];
        }
    }
    if (_tick % 30 == 15) [self lookForPads];
    int pads = _padsOut ? atomic_load(&st->core.pads) : 0;
    if (pads != 2) [self padsOff];
    if (route == AgarRouteNone && pads != 2) return;
    agar_cell picture[AGAR_KEYS];
    agar_look(&st->core, &_song);
    if (route != AgarRouteNone) {
        agar_show(&st->core, &_song, picture);
        agar_lights(&st->core, picture, QueueForGrid, (__bridge void *)self);
        [self flush];
    }
    if (pads != 2) return;
    agar_view(&st->core, &_song, picture);  // pads show notes, and don't flash
    [self showPads:picture];
}

#pragma mark An instrument whose pads have lights

- (void)lookForPads {
    MIDIEndpointRef in = 0, out = 0;
    for (ItemCount i = 0; i < MIDIGetNumberOfDestinations() && !out; i++) if ([self isPads:MIDIGetDestination(i)]) out = MIDIGetDestination(i);
    for (ItemCount i = 0; i < MIDIGetNumberOfSources() && !in; i++) if ([self isPads:MIDIGetSource(i)]) in = MIDIGetSource(i);
    if (out == _padsOut && in == _padsIn) return;
    if (_padsHeard) MIDIPortDisconnectSource(_in, _padsIn);
    _padsHeard = NO;
    _pads.shows = false;  // another one, or it was unplugged and has forgotten everything
    _padsIn = in;
    _padsOut = out;
    atomic_store(&_state->core.pads, !out ? 0 : [NSUserDefaults.standardUserDefaults boolForKey:kPads] ? 2 : 1);
}

- (BOOL)isPads:(MIDIEndpointRef)end {
    NSString *all = [NSString stringWithFormat:@"%@ %@", [self nameOf:end], [self text:kMIDIPropertyModel of:end]].lowercaseString;
    return [all containsString:@"linnstrument"];
}

static void AppendPad(void *data, const uint8_t bytes[3]) { [(__bridge NSMutableData *)data appendBytes:bytes length:3]; }

- (void)padsOff {
    if (!_pads.shows) return;
    NSMutableData *data = [NSMutableData data];
    agar_pads_stop(&_pads, AppendPad, (__bridge void *)data);
    if (_padsOut) [self send:data.bytes length:(int)data.length to:_padsOut];
    if (_padsHeard) MIDIPortDisconnectSource(_in, _padsIn);
    _padsHeard = NO;
    if (_padsOut && atomic_load(&_state->core.pads) == 1) [NSUserDefaults.standardUserDefaults setBool:NO forKey:kPads];
}

- (void)showPads:(const agar_cell *)picture {
    NSMutableData *data = [NSMutableData data];
    uint32_t v;
    double now = MsSince(0) / 1000;
    if (!_pads.shows) {
        agar_pads_start(&_pads);
        while (agar_ring_pop(&_fromPads, &v)) {}
        if (_padsIn) _padsHeard = MIDIPortConnectSource(_in, _padsIn, (void *)(uintptr_t)_padsIn) == noErr;
        [NSUserDefaults.standardUserDefaults setBool:YES forKey:kPads];
    }
    while (agar_ring_pop(&_fromPads, &v)) {
        const uint8_t b[3] = {(uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
        agar_pads_heard(&_pads, b, now);
    }
    // It asks once, when the lights go on. Its answers go to everything the instrument is connected to in the host, and a synth
    // could take them for settings of its own.
    if (_tick % 8 == 0) agar_pads_ask(&_pads, now, false, AppendPad, (__bridge void *)data);
    agar_pads_want(&_state->core, &_song, picture, &_want);
    agar_pads_paint(&_pads, &_want, AppendPad, (__bridge void *)data);
    if (data.length) [self send:data.bytes length:(int)data.length to:_padsOut];
}

- (void)linkedBy:(AgarRoute)route hello:(int)hello {
    self.gridHasColor = (hello & 64) != 0;
    atomic_store(&_state->core.old_script, (hello & 63) < 2);
    _heardAt = mach_absolute_time();
    atomic_store(&_state->route, route);
    agar_lights_forget(&_state->core);
}

- (void)look {
    const uint8_t hello[3] = {AGAR_ST_CMD, AGAR_CMD_HELLO, AGAR_VERSION};
    // Through the host, in case it is wired up there.
    agar_ring_push(&_state->core.to_grid, (uint32_t)hello[0] << 16 | (uint32_t)hello[1] << 8 | hello[2]);

    NSMutableArray<NSString *> *names = [NSMutableArray array];
    [_candidates removeAllObjects];
    ItemCount n = MIDIGetNumberOfSources();
    for (ItemCount i = 0; i < n; i++) {
        MIDIEndpointRef source = MIDIGetSource(i);
        NSString *name = [self nameOf:source];
        [names addObject:name];
        NSString *all = [NSString stringWithFormat:@"%@ %@ %@", name, [self text:kMIDIPropertyManufacturer of:source],
                                                   [self text:kMIDIPropertyModel of:source]].lowercaseString;
        if (![all containsString:@"iii"] && ![all containsString:@"monome"] && ![all containsString:@"freepoet"]) continue;
        MIDIEntityRef entity = 0;
        if (MIDIEndpointGetEntity(source, &entity) != noErr || MIDIEntityGetNumberOfDestinations(entity) == 0) continue;
        MIDIEndpointRef destination = MIDIEntityGetDestination(entity, 0);
        _candidates[@(source)] = @(destination);
        MIDIPortDisconnectSource(_in, source);  // never connected twice
        MIDIPortConnectSource(_in, source, (void *)(uintptr_t)source);
        [self send:hello length:3 to:destination];
    }
    self.devices = names;
}

- (NSString *)text:(CFStringRef)key of:(MIDIObjectRef)object {
    CFStringRef value = NULL;
    if (MIDIObjectGetStringProperty(object, key, &value) != noErr || !value) return @"";
    return CFBridgingRelease(value);
}

- (NSString *)nameOf:(MIDIObjectRef)object {
    NSString *name = [self text:kMIDIPropertyDisplayName of:object];
    return name.length ? name : [self text:kMIDIPropertyName of:object];
}

#pragma mark To the grid

static void QueueForGrid(void *me, const uint8_t bytes[3]) { [(__bridge AgarLink *)me queue:bytes]; }

- (void)queue:(const uint8_t *)bytes {
    if (atomic_load(&_state->route) == AgarRouteHost) {
        agar_ring_push(&_state->core.to_grid, (uint32_t)bytes[0] << 16 | (uint32_t)bytes[1] << 8 | bytes[2]);
        return;
    }
    if (_batchLength + 3 > (int)sizeof _batch) [self flush];
    memcpy(_batch + _batchLength, bytes, 3);
    _batchLength += 3;
}

- (void)flush {
    if (_batchLength && _grid) [self send:_batch length:_batchLength to:_grid];
    _batchLength = 0;
}

- (void)send:(const uint8_t *)bytes length:(int)length to:(MIDIEndpointRef)destination {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    for (int i = 0; i < length; i += 192) {
        Byte buffer[512];
        MIDIPacketList *list = (MIDIPacketList *)buffer;
        MIDIPacket *p = MIDIPacketListInit(list);
        p = MIDIPacketListAdd(list, sizeof buffer, p, 0, (ByteCount)MIN(192, length - i), bytes + i);
        if (p) MIDISend(_out, destination, list);
    }
#pragma clang diagnostic pop
}

@end
