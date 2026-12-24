// Runs in the iPad simulator, inside the app.
#import <AVFoundation/AVFoundation.h>
#import <CoreAudioKit/CoreAudioKit.h>
#import <CoreText/CoreText.h>
#import <QuartzCore/QuartzCore.h>
#import <XCTest/XCTest.h>
#import "AgarReader.h"
#import <PDFKit/PDFKit.h>
#import "../plugin/AgarBoard.h"
#import "../plugin/AgarAudioUnit.h"
#import "../plugin/AgarTheme.h"
#import "../plugin/AgarViewController.h"

static const AudioComponentDescription kAgar = {.componentType = 'aumi', .componentSubType = 'agar', .componentManufacturer = 'Scnc'};

@interface AgarTests : XCTestCase
@end
@implementation AgarTests

- (AgarAudioUnit *)unit {
    static dispatch_once_t once;
    AudioComponentDescription d = kAgar;
    d.componentSubType = 'agrt';
    dispatch_once(&once, ^{ [AUAudioUnit registerSubclass:AgarAudioUnit.class asComponentDescription:d name:@"Test: Agar" version:1]; });
    NSError *error = nil;
    AgarAudioUnit *unit = [[AgarAudioUnit alloc] initWithComponentDescription:d options:0 error:&error];
    XCTAssertNotNil(unit, @"%@", error);
    return unit;
}

- (void)render:(AgarAudioUnit *)unit seconds:(double)seconds {
    AVAudioPCMBuffer *buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:unit.outputBusses[0].format frameCapacity:512];
    buffer.frameLength = 512;
    AURenderBlock render = unit.renderBlock;
    static double at = 0;
    for (int i = 0; i < seconds * 48000 / 512; i++, at += 512) {
        buffer.floatChannelData[0][7] = 1;
        AudioUnitRenderActionFlags flags = 0;
        AudioTimeStamp t = {.mSampleTime = at, .mFlags = kAudioTimeStampSampleTimeValid};
        XCTAssertEqual(render(&flags, &t, 512, 0, buffer.mutableAudioBufferList, nil), noErr);
        XCTAssertEqual(buffer.floatChannelData[0][7], 0.f, @"it must be silent");
    }
}

- (void)tap:(int)key on:(AgarAudioUnit *)unit for:(double)seconds {
    agar_key(&unit.state->core.from_screen, key, true);
    [self render:unit seconds:seconds];
    agar_key(&unit.state->core.from_screen, key, false);
    [self render:unit seconds:.05];
}

- (double)loudest:(AgarAudioUnit *)unit seconds:(double)seconds {  // of what comes out, and whether both sides are there
    AVAudioPCMBuffer *buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:unit.outputBusses[0].format frameCapacity:512];
    buffer.frameLength = 512;
    AURenderBlock render = unit.renderBlock;
    static double at = 0;
    double peak[2] = {0, 0};
    for (int i = 0; i < seconds * 48000 / 512; i++, at += 512) {
        AudioUnitRenderActionFlags flags = 0;
        AudioTimeStamp t = {.mSampleTime = at, .mFlags = kAudioTimeStampSampleTimeValid};
        XCTAssertEqual(render(&flags, &t, 512, 0, buffer.mutableAudioBufferList, nil), noErr);
        for (int side = 0; side < 2; side++) for (int k = 0; k < 512; k++) peak[side] = fmax(peak[side], fabsf(buffer.floatChannelData[side][k]));
    }
    XCTAssertEqual(peak[0] > .001, peak[1] > .001);
    return peak[0];
}

// Petri with sounds: an instrument. It begins with the song of the other one, plays its tracks and what is played on a keyboard.
- (void)testSounds {
    AgarAudioUnit *other = [self unit];
    NSError *error = nil;
    XCTAssertTrue([other allocateRenderResourcesAndReturnError:&error], @"%@", error);
    agar_do(&other.state->core.from_screen, AGAR_DO_ROOT, 4);
    agar_turn(&other.state->core.from_screen, AP_STEPS, AGAR_KNOB_TURN, 13);
    [self render:other seconds:.05];
    XCTAssertNotNil(other.fullState[@"agar"]);
    [NSThread sleepForTimeInterval:1];
    [other deallocateRenderResources];

    AudioComponentDescription d = {.componentType = kAudioUnitType_MusicDevice, .componentSubType = 'agst', .componentManufacturer = 'Scnc'};
    [AUAudioUnit registerSubclass:AgarAudioUnit.class asComponentDescription:d name:@"Test: Petri with sounds" version:1];
    AgarAudioUnit *unit = [[AgarAudioUnit alloc] initWithComponentDescription:d options:0 error:&error];
    XCTAssertNotNil(unit, @"%@", error);
    __block int notes = 0;
    unit.MIDIOutputEventBlock = ^OSStatus(AUEventSampleTime t, uint8_t cable, NSInteger length, const uint8_t *b) { if (cable != 1 && b[0] >> 4 == 9) notes++; return noErr; };
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    XCTAssertLessThan([self loudest:unit seconds:.2], .001, @"it is stopped");
    agar_song *song = &unit.state->core.song;
    XCTAssertEqual(song->plays, AGAR_PLAYS_MODELS);
    XCTAssertEqual(song->p.t[0].v[AP_ROOT], 4);
    XCTAssertEqual(song->p.t[0].v[AP_STEPS], 13);
    for (int i = 0; i < AGAR_TRACKS; i++) XCTAssertTrue(AGAR_SOUND[song->p.t[i].v[AP_SOUND]].model >= 0);
    agar_key(&unit.state->core.from_screen, 112, true);
    XCTAssertGreaterThan([self loudest:unit seconds:.1], .02);
    agar_key(&unit.state->core.from_screen, 112, false);
    double loud = [self loudest:unit seconds:2];
    AVAudioPCMBuffer *buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:unit.outputBusses[0].format frameCapacity:512];
    buffer.frameLength = 512;
    AURenderBlock render = unit.renderBlock;
    double begun = CACurrentMediaTime();
    for (int i = 0; i < 10 * 48000 / 512; i++) {
        AudioUnitRenderActionFlags flags = 0;
        AudioTimeStamp t = {.mSampleTime = 1e7 + i * 512, .mFlags = kAudioTimeStampSampleTimeValid};
        render(&flags, &t, 512, 0, buffer.mutableAudioBufferList, nil);
    }
    double took = CACurrentMediaTime() - begun;
    NSLog(@"TEST SPEED: 10 seconds of music in %.2f seconds, %d voices at the end", took, voices_playing(unit.state->voices));
    XCTAssertLessThan(took, 5);
    XCTAssertGreaterThan(loud, .02);
    XCTAssertLessThan(loud, 1.5);
    XCTAssertGreaterThan(notes, 5, @"a synth gets the notes as well");
    agar_key(&unit.state->core.from_screen, 112, true);
    agar_key(&unit.state->core.from_screen, 112, false);
    [self loudest:unit seconds:4];
    XCTAssertLessThan([self loudest:unit seconds:.2], .001, @"nothing hangs");
    // every sound, chosen with the Sound key and heard at once
    [self loudest:unit seconds:.05];
    agar_key(&unit.state->core.from_screen, 103, true); agar_key(&unit.state->core.from_screen, 103, false);
    for (int i = 1; i < AGAR_BROWSER_SOUNDS; i++) {
        agar_key(&unit.state->core.from_screen, i, true); agar_key(&unit.state->core.from_screen, i, false);
        XCTAssertGreaterThan([self loudest:unit seconds:.5], .005, @"%s", AGAR_SOUND[i].name);
        XCTAssertEqual(song->p.t[song->cur].v[AP_SOUND], i);
    }
    // a keyboard
    agar_key(&unit.state->core.from_screen, 1, true); agar_key(&unit.state->core.from_screen, 1, false);
    [self loudest:unit seconds:4];
    const uint8_t on[3] = {0x93, 60, 100}, off[3] = {0x83, 60, 0};
    unit.scheduleMIDIEventBlock(AUEventSampleTimeImmediate, 0, 3, on);
    XCTAssertGreaterThan([self loudest:unit seconds:1], .02);
    XCTAssertGreaterThan([self loudest:unit seconds:.2], .01, @"it is held");
    unit.scheduleMIDIEventBlock(AUEventSampleTimeImmediate, 0, 3, off);
    [self loudest:unit seconds:4];
    XCTAssertLessThan([self loudest:unit seconds:.2], .001);
    // the window
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    AgarSetNight(NO);
    UIWindow *window = [self windowOf:CGSizeMake(1100, 700) with:controller];
    [self loudest:unit seconds:.05];
    [self picture:window named:@"window_sound"];
    XCTAssertEqual(song->view, AV_SOUND);
    // its own state is its own
    NSDictionary *state = unit.fullState;
    agar_key(&unit.state->core.from_screen, 5, true); agar_key(&unit.state->core.from_screen, 5, false);
    [self loudest:unit seconds:.05];
    XCTAssertEqual(song->p.t[song->cur].v[AP_SOUND], 5);
    unit.fullState = state;
    [self loudest:unit seconds:.05];
    XCTAssertEqual(song->p.t[song->cur].v[AP_SOUND], 1);
    [unit deallocateRenderResources];
}

// An instrument that the host sends in: heard at once with Rec on, with MPE through the third output.
- (void)testRecord {
    AgarAudioUnit *unit = [self unit];
    __block int plain = 0, shaped = 0, pressure = 0;
    unit.MIDIOutputEventBlock = ^OSStatus(AUEventSampleTime t, uint8_t cable, NSInteger length, const uint8_t *b) {
        if (cable == 0 && b[0] >> 4 == 9) plain++;
        if (cable == 2 && b[0] >> 4 == 9) shaped++;
        if (cable == 2 && b[0] >> 4 == 13) { pressure++; XCTAssertEqual(length, 2); }
        return noErr;
    };
    NSError *error = nil;
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    AUScheduleMIDIEventBlock send = unit.scheduleMIDIEventBlock;
    XCTAssertNotNil(send);
    const uint8_t on[3] = {0x91, 60, 100}, off[3] = {0x81, 60, 0}, press[2] = {0xD1, 50};
    send(AUEventSampleTimeImmediate, 0, 3, on);
    [self render:unit seconds:.05];
    XCTAssertEqual(plain, 0, @"Rec is off");
    send(AUEventSampleTimeImmediate, 0, 3, off);
    agar_do(&unit.state->core.from_screen, AGAR_DO_RECORD, 0);
    [self render:unit seconds:.05];
    send(AUEventSampleTimeImmediate, 0, 3, on);
    [self render:unit seconds:.05];
    XCTAssertEqual(plain, 1);
    send(AUEventSampleTimeImmediate, 0, 3, off);
    agar_do(&unit.state->core.from_screen, AGAR_DO_MPE, 0);
    [self render:unit seconds:.05];
    send(AUEventSampleTimeImmediate, 0, 3, on);
    [self render:unit seconds:.05];
    int before = pressure;
    send(AUEventSampleTimeImmediate, 0, 2, press);
    [self render:unit seconds:.05];
    XCTAssertEqual(shaped, 1);
    XCTAssertEqual(pressure, before + 1);
    [unit deallocateRenderResources];
}

// The code itself: it plays when its Play key is pressed, follows the host, and the host can save and reopen its song.
- (void)testRender {
    AgarAudioUnit *unit = [self unit];
    XCTAssertEqual(unit.MIDIOutputNames.count, 3u);
    NSMutableArray<NSNumber *> *notes = [NSMutableArray array];
    __block int balance = 0;
    unit.MIDIOutputEventBlock = ^OSStatus(AUEventSampleTime t, uint8_t cable, NSInteger length, const uint8_t *b) {
        if (cable == 0 && b[0] >> 4 == 9) { [notes addObject:@(b[1])]; balance++; }
        if (cable == 0 && b[0] >> 4 == 8) balance--;
        return noErr;
    };
    __block double beat = 0;
    __block BOOL playing = NO;
    unit.musicalContextBlock = ^BOOL(double *tempo, double *a, NSInteger *b, double *position, NSInteger *c, double *d) {
        if (tempo) *tempo = 120;
        if (position) { *position = beat; if (playing) beat += 512 * 2. / 48000; }
        return YES;
    };
    unit.transportStateBlock = ^BOOL(AUHostTransportStateFlags *flags, double *a, double *b, double *c) {
        if (flags) *flags = playing ? AUHostTransportStateMoving : 0;
        return YES;
    };
    NSError *error = nil;
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    [self render:unit seconds:.5];
    XCTAssertEqual(notes.count, 0u);
    [self tap:112 on:unit for:.05];
    [self render:unit seconds:1.98];
    XCTAssertEqual(notes.count, 8u, @"%@", notes);  // 7 in the first bar, 1 in the next
    [self tap:112 on:unit for:.05];
    XCTAssertEqual(balance, 0);
    [notes removeAllObjects];
    playing = YES;
    [self render:unit seconds:1.98];
    XCTAssertEqual(notes.count, 7u, @"%@", notes);
    playing = NO;
    [self render:unit seconds:.1];
    XCTAssertEqual(balance, 0);

    [self tap:3 on:unit for:.05];
    NSDictionary *saved = unit.fullState;
    XCTAssertTrue([saved[@"agar"] isKindOfClass:NSData.class]);
    AgarAudioUnit *other = [self unit];
    XCTAssertNotEqualObjects(other.fullState[@"agar"], saved[@"agar"]);
    other.fullState = saved;
    XCTAssertEqualObjects(other.fullState[@"agar"], saved[@"agar"]);
    [unit deallocateRenderResources];
}

// Pictures for a look by eye, in the folder AGAR_PICTURES.
// A window like AUM's: any size, and clear of the iPad's status bar.
- (UIWindow *)windowOf:(CGSize)size with:(UIViewController *)controller {
    UIWindowScene *scene = nil;
    for (int i = 0; i < 40 && !scene; i++) {
        scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
        if (!scene) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
    }
    XCTAssertNotNil(scene);
    UIWindow *window = [[UIWindow alloc] initWithWindowScene:scene];
    window.frame = CGRectMake(40, 80, size.width, size.height);
    window.rootViewController = controller;
    window.hidden = NO;
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.2]];
    UIEdgeInsets edge = controller.view.safeAreaInsets;  // room for the iPad's status bar and home line. A plugin in AUM has none
    controller.additionalSafeAreaInsets = UIEdgeInsetsMake(-edge.top, -edge.left, -edge.bottom, -edge.right);
    NSLog(@"SAFE AREA was %@, is %@", NSStringFromUIEdgeInsets(edge), NSStringFromUIEdgeInsets(controller.view.safeAreaInsets));
    return window;
}

- (void)picture:(UIWindow *)window named:(NSString *)name {
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.4]];
    UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
    format.scale = 2;
    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:window.bounds.size format:format];
    NSData *image = [renderer PNGDataWithActions:^(UIGraphicsImageRendererContext *context) { [window drawViewHierarchyInRect:window.bounds afterScreenUpdates:YES]; }];
    XCTAssertGreaterThan(image.length, 40000u, @"the picture %@ is empty", name);
    NSString *folder = NSProcessInfo.processInfo.environment[@"AGAR_PICTURES"];
    if (!folder) return;
    NSString *file = [folder stringByAppendingFormat:@"/%@.png", name];
    XCTAssertTrue([image writeToFile:file atomically:YES]);
}

- (AgarAudioUnit *)unitPlayingSong {
    AgarAudioUnit *unit = [self unit];
    NSData *song = [NSData dataWithContentsOfFile:[@(__FILE__).stringByDeletingLastPathComponent stringByAppendingPathComponent:@"song.txt"]];
    XCTAssertTrue(agar_restore(&unit.state->core, song.bytes, (int)song.length));
    NSError *error = nil;
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    [self tap:112 on:unit for:.05];
    [self render:unit seconds:.6];
    return unit;
}

- (void)testWindow {
    AgarAudioUnit *unit = [self unitPlayingSong];
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    AgarSetNight(NO);
    UIWindow *window = [self windowOf:CGSizeMake(900, 620) with:controller];
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Cinzel");
    XCTAssertEqualObjects(AgarHand(20).familyName, @"Patrick Hand");
    AgarBoard *board = [controller valueForKey:@"board"];
    // Euclid, a parameter's page, all tracks, Petri with a chord, the full scale in D major, an interval, every interval, Train
    static const int KEYS[] = {0, 80 + 13, 112 + 10, 112 + 12, 112 + 15, 0, 0, 0}, PAGES[] = {PAGE_COLUMNS, PAGE_GRID, PAGE_TRACKS, PAGE_KEYS, PAGE_KEYS, PAGE_KEYS, PAGE_FACTS, PAGE_MAP};
    for (int i = 0; i < 8; i++) {
        agar_ring *screen = &unit.state->core.from_screen;
        if (KEYS[i]) [self tap:KEYS[i] on:unit for:i == 1 ? .5 : .05];
        if (i == 2) agar_do(screen, AGAR_DO_VIEW, AV_TRACKS);
        if (i == 3) for (NSNumber *key in @[ @85, @88, @92 ]) agar_key(screen, key.intValue, true);  // A C E
        if (i == 4) {
            for (NSNumber *key in @[ @85, @88, @92 ]) agar_key(screen, key.intValue, false);
            agar_do(screen, AGAR_DO_ROOT, 2);
            agar_do(screen, AGAR_DO_SCALE, 1);
            agar_do(screen, AGAR_DO_LIGHTS, LIGHTS_SCALE);
            [self tap:112 on:unit for:.05];
        }
        if (i == 5) agar_do(screen, AGAR_DO_POINT, 8);
        if (i > 5) [controller performSelector:NSSelectorFromString(@"pickTab:") withObject:[controller valueForKey:@"tabs"][i == 6 ? 3 : 2]];
        [self render:unit seconds:.05];
        NSString *name = [NSString stringWithFormat:@"window%d", i];
        [self picture:window named:name];
        XCTAssertEqual(board.window_->page, PAGES[i], @"%@", name);
        [controller performSelector:NSSelectorFromString(@"light")];  // the lamp, while the window is open
        if (i % 3 == 0) [self picture:window named:[name stringByAppendingString:@"_night"]];
        [controller performSelector:NSSelectorFromString(@"light")];
        if (i) continue;
        CGRect place = [board convertRect:board.bounds toView:nil];  // the columns lie where the grid's are, and nothing takes their room
        XCTAssertEqualWithAccuracy(place.origin.x, 14, 1);
        XCTAssertEqualWithAccuracy(place.origin.y, 65.5, 1.5);
        XCTAssertEqualWithAccuracy(place.size.width, 872, 1);
        XCTAssertGreaterThan(place.size.height, 510);
        // a finger on the second step, then a knob
        agar_song *now = calloc(1, sizeof *now);
        [board finger:0 phase:AGAR_FINGER_DOWN at:CGPointMake(80, 30)];
        [board finger:0 phase:AGAR_FINGER_UP at:CGPointMake(80, 30)];
        [self render:unit seconds:.05];
        agar_read(&unit.state->core, now);
        XCTAssertEqual(now->undos, 1);
        [self tap:112 + 9 on:unit for:.05];
        free(now);
    }
    // Help, held on the ? button and tapped
    [self tap:112 + 10 on:unit for:.05];
    [self tap:80 + 13 on:unit for:.5];
    [controller performSelector:NSSelectorFromString(@"helpDown")];
    [self render:unit seconds:.6];
    [controller performSelector:NSSelectorFromString(@"refresh")];
    XCTAssertEqual(board.window_->page, PAGE_HELP);
    [self picture:window named:@"help"];
    [controller performSelector:NSSelectorFromString(@"helpUp")];
    [self render:unit seconds:.05];
    [controller performSelector:NSSelectorFromString(@"refresh")];
    XCTAssertEqual(board.window_->page, PAGE_GRID);
    [self tap:113 on:unit for:.05];
    [self tap:112 + 2 on:unit for:.05];
    [controller performSelector:NSSelectorFromString(@"refresh")];
    XCTAssertEqual(board.window_->page, PAGE_HELP);
    XCTAssertEqual(board.window_->help_key, 114);
    [self tap:113 on:unit for:.05];
    window.hidden = YES;
    [unit deallocateRenderResources];
}

// The patterns, a page of the grid, and the curve of a note on an MPE track.
- (void)testPatterns {
    AgarAudioUnit *unit = [self unitPlayingSong];
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    UIWindow *window = [self windowOf:CGSizeMake(900, 620) with:controller];
    AgarBoard *board = [controller valueForKey:@"board"];
    [self tap:112 + 2 on:unit for:.05];
    [self picture:window named:@"window8"];
    XCTAssertEqual(board.window_->page, PAGE_GRID);
    int track = unit.state->core.song.cur;
    [self tap:112 + 11 on:unit for:.05];
    agar_do(&unit.state->core.from_screen, AGAR_DO_MPE, 0);
    agar_roll(&unit.state->core.from_screen, AGAR_ROLL_TAP, track, 2, 64, 0);
    [self render:unit seconds:.3];
    agar_curve curve = {0};
    float up[3] = {8192, 8900, 8300};
    agar_curve_draw(&curve, 0, 0, 1, up, 3);
    agar_window *w = board.window_;
    XCTAssertTrue(agar_curve_send(&unit.state->core, track, 2, 64, &curve));
    [self render:unit seconds:.05];
    w->roll->pick = 2; w->roll->pick_pitch = 64; w->roll->track = track;
    w->curve = true; w->curve_track = track; w->zoom = 0;
    [self picture:window named:@"window9"];
    window.hidden = YES;
    [unit deallocateRenderResources];
}

// The same window, small and upright: first the steps, then the Keys page.
- (void)testSizes {
    NSDictionary<NSString *, NSValue *> *sizes = @{@"window_small": @(CGSizeMake(600, 420)), @"window_upright": @(CGSizeMake(768, 1000))};
    for (NSString *name in sizes) {
        AgarAudioUnit *unit = [self unitPlayingSong];
        AgarViewController *controller = [AgarViewController new];
        [controller setValue:unit forKey:@"unit"];
        UIWindow *window = [self windowOf:sizes[name].CGSizeValue with:controller];
        [self tap:80 + 8 on:unit for:.05];
        [self picture:window named:name];
        [self tap:112 + 12 on:unit for:.05];
        [self picture:window named:[name stringByAppendingString:@"_keys"]];
        window.hidden = YES;
        [unit deallocateRenderResources];
    }
}

// A heading font of the user's own. Patrick Hand under another name plays that part.
- (void)testOwnFont {
    NSURL *folder = [NSURL fileURLWithPath:NSTemporaryDirectory()], *font = [folder URLByAppendingPathComponent:@"mine.ttf"], *broken = [folder URLByAppendingPathComponent:@"broken.ttf"];
    [NSFileManager.defaultManager removeItemAtURL:font error:NULL];
    XCTAssertTrue([NSFileManager.defaultManager copyItemAtURL:[NSBundle.mainBundle URLForResource:@"PatrickHand" withExtension:@"ttf"] toURL:font error:NULL]);
    XCTAssertTrue([[@"not a font" dataUsingEncoding:NSUTF8StringEncoding] writeToURL:broken atomically:YES]);
    XCTAssertNil(AgarUseFont(nil));
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Cinzel");
    CGFloat high = AgarGreek(20).capHeight;

    XCTAssertNotNil(AgarUseFont(broken));  // nothing changes, and it says so
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Cinzel");
    XCTAssertNil(AgarUseFont(font));
    [NSFileManager.defaultManager removeItemAtURL:font error:NULL];  // it has its own copy
    AgarReadFont();                                                 // as after a restart
    XCTAssertEqualObjects(AgarOwnFont(), @"PatrickHand-Regular");
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Patrick Hand");
    XCTAssertEqualWithAccuracy(AgarGreek(20).capHeight, high, .4);
    NSString *delta = @"\u0394";  // Patrick Hand lacks it, Cinzel has it
    UIFont *other = CFBridgingRelease(CTFontCreateForString((__bridge CTFontRef)AgarGreek(20), (__bridge CFStringRef)delta, CFRangeMake(0, 1)));
    XCTAssertEqualObjects(other.familyName, @"Cinzel");
    XCTAssertNotNil(AgarUseFont(broken));
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Patrick Hand");

    AgarAudioUnit *unit = [self unitPlayingSong];
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    UIWindow *window = [self windowOf:CGSizeMake(900, 620) with:controller];
    [self tap:112 + 12 on:unit for:.05];
    [self picture:window named:@"window_ownfont"];
    window.hidden = YES;
    [unit deallocateRenderResources];

    XCTAssertNil(AgarUseFont(nil));
    AgarReadFont();
    XCTAssertNil(AgarOwnFont());
    XCTAssertEqualObjects(AgarGreek(20).familyName, @"Cinzel");
}

// The app's own screen, by day and with the iPad set to dark.
- (void)testAppScreen {
    UIWindow *window = nil;
    for (int i = 0; i < 40 && !window; i++) {
        for (UIWindow *w in ((UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject).windows)
            if ([w.rootViewController isKindOfClass:NSClassFromString(@"HomeViewController")]) window = w;
        if (!window) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
    }
    XCTAssertNotNil(window);
    window.overrideUserInterfaceStyle = UIUserInterfaceStyleLight;
    [self picture:window named:@"window_app"];
    window.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
    [self picture:window named:@"window_app_night"];
    window.overrideUserInterfaceStyle = UIUserInterfaceStyleUnspecified;
}

// The Learn tab, in AUM's usual window, a small one and an upright one.
- (void)testLearnWindow {
    AgarAudioUnit *unit = [self unit];
    NSError *error = nil;
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    UIWindowScene *scene = nil;
    for (int i = 0; i < 40 && !scene; i++) {
        scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
        if (!scene) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];
    }
    XCTAssertNotNil(scene);
    UIWindow *window = [[UIWindow alloc] initWithWindowScene:scene];
    window.frame = CGRectMake(0, 0, 900, 620);
    window.rootViewController = controller;
    window.hidden = NO;
    [self render:unit seconds:.1];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.3]];
    AgarBoard *board = [controller valueForKey:@"board"];
    XCTAssertEqual(board.window_->page, PAGE_COLUMNS);
    static const struct { int mode, item, width, height; double wait; } SHOTS[] = {{LEARN_PAGE, 3, 900, 620, .2}, {LEARN_FIND, 1, 900, 620, .3}, {LEARN_FOLLOW, 3, 900, 620, 1.5},
        {LEARN_FADE, 0, 600, 420, .2}, {LEARN_PAGE, 10, 600, 420, .2}, {LEARN_PAGE, 24, 744, 1000, .3}, {LEARN_FOLLOW, 7, 420, 700, 1.5}};
    for (int i = 0; i < (int)(sizeof SHOTS / sizeof *SHOTS); i++) {
        window.frame = CGRectMake(0, 0, SHOTS[i].width, SHOTS[i].height);
        agar_do(&unit.state->core.from_screen, AGAR_DO_LEARN, AGAR_OPEN(SHOTS[i].mode, SHOTS[i].item));
        [self render:unit seconds:.05];
        if (SHOTS[i].mode == LEARN_PAGE) agar_do(&unit.state->core.from_screen, AGAR_DO_SHOW, 0);
        [self render:unit seconds:SHOTS[i].wait];
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.4]];
        for (int k = 0; k < 40 && board.window_->page != PAGE_LEARN; k++) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.25]];  // some of the Macs it runs on are slow
        XCTAssertEqual(board.window_->page, PAGE_LEARN, @"opened on the grid, it comes to the front");
        XCTAssertFalse(board.lessons.hidden);
        UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
        format.scale = 1.5;
        UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:window.bounds.size format:format];
        UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) { [window drawViewHierarchyInRect:window.bounds afterScreenUpdates:YES]; }];
        NSString *folder = NSProcessInfo.processInfo.environment[@"AGAR_PICTURES"];
        if (folder) [UIImagePNGRepresentation(image) writeToFile:[folder stringByAppendingFormat:@"/zlearn%d.png", i] atomically:YES];
    }
    agar_do(&unit.state->core.from_screen, AGAR_DO_LEARN, 0);
    [self render:unit seconds:.05];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.3]];
    XCTAssertEqual(board.window_->page, PAGE_COLUMNS, @"closed again: back to where the grid was");
    window.hidden = YES;
    [unit deallocateRenderResources];
}

// The rhythm paper: what isn't a PDF isn't kept, what is one can be read without the internet. A page of our own plays the part.
- (void)testReader {
    [NSFileManager.defaultManager removeItemAtURL:AgarReader.place error:NULL];
    XCTAssertNotNil([AgarReader keep:nil]);
    XCTAssertNotNil([AgarReader keep:[NSMutableData dataWithLength:5000]]);
    XCTAssertFalse([NSFileManager.defaultManager fileExistsAtPath:AgarReader.place.path]);
    CGRect sheet = CGRectMake(0, 0, 612, 792);
    NSData *own = [[[UIGraphicsPDFRenderer alloc] initWithBounds:sheet format:[UIGraphicsPDFRendererFormat new]] PDFDataWithActions:^(UIGraphicsPDFRendererContext *context) {
        for (int i = 0; i < 3; i++) {
            [context beginPage];
            for (int k = 0; k < 30; k++) [@"A page that stands in for the paper in the tests." drawAtPoint:CGPointMake(70, 80 + k * 21) withAttributes:@{NSFontAttributeName: [UIFont systemFontOfSize:15]}];
        }
    }];
    XCTAssertNil([AgarReader keep:own]);
    AgarAudioUnit *unit = [self unitPlayingSong];
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:unit forKey:@"unit"];
    UIWindow *window = [self windowOf:CGSizeMake(900, 620) with:controller];
    AgarBoard *board = [controller valueForKey:@"board"];
    agar_do(&unit.state->core.from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PAGE, AGAR_PAPER));
    [self render:unit seconds:.05];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.5]];
    [self picture:window named:@"zpaper0"];
    AgarReader *reader = [board.lessons valueForKey:@"reader"];
    XCTAssertFalse(reader.hidden);
    XCTAssertEqual(((PDFView *)[reader valueForKey:@"pages"]).document.pageCount, 3);
    CGFloat narrow = reader.frame.size.width;
    [reader performSelector:NSSelectorFromString(@"resize")];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.4]];
    XCTAssertGreaterThan(reader.frame.size.width, narrow + 100);
    [self picture:window named:@"zpaper1"];
    agar_do(&unit.state->core.from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PAGE, AGAR_PAPER + 2));  // the page after it is an ordinary one again
    [self render:unit seconds:.05];
    agar_do(&unit.state->core.from_screen, AGAR_DO_SHOW, 0);
    [self render:unit seconds:.3];
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.4]];
    XCTAssertTrue(reader.hidden);
    [self picture:window named:@"zpaper2"];
    window.hidden = YES;
    [unit deallocateRenderResources];
    [NSFileManager.defaultManager removeItemAtURL:AgarReader.place error:NULL];
}

// The paper itself, from its archive. Only looked at, never shown or kept. Skipped if the archive can't be reached.
- (void)testPaperIsThere {
    XCTestExpectation *done = [self expectationWithDescription:@"answer"];
    __block NSData *paper = nil;
    __block NSError *wrong = nil;
    [[NSURLSession.sharedSession dataTaskWithURL:AgarReader.address completionHandler:^(NSData *data, NSURLResponse *answer, NSError *error) { paper = data; wrong = error; [done fulfill]; }] resume];
    [self waitForExpectations:@[ done ] timeout:70];
    if (wrong) XCTSkip(@"no answer from the archive: %@", wrong.localizedDescription);
    PDFDocument *document = [[PDFDocument alloc] initWithData:paper];
    NSLog(@"PAPER %lu bytes, %lu pages", (unsigned long)paper.length, (unsigned long)document.pageCount);
    XCTAssertGreaterThan(document.pageCount, 5);
}

// What the games remember is there again for the next plugin.
- (void)testMemory {
    [NSUserDefaults.standardUserDefaults setObject:@"learn 1\npage 7 find 5\nitem 4 90 1 2 0\nend\n" forKey:@"learn"];
    @autoreleasepool {
        AgarAudioUnit *unit = [self unit];
        NSError *error = nil;
        XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
        [self render:unit seconds:.05];
        agar_memory memory;
        agar_memory_read(&unit.state->core, &memory);
        XCTAssertEqual(memory.last_page, 7);
        XCTAssertEqual(memory.item[4].need, 90);
        agar_do(&unit.state->core.from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN_PAGE, 11));
        [self render:unit seconds:.05];
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:4]];
        XCTAssertTrue([[NSUserDefaults.standardUserDefaults stringForKey:@"learn"] containsString:@"page 12 find 5"]);
        [unit deallocateRenderResources];
    }
    [NSUserDefaults.standardUserDefaults removeObjectForKey:@"learn"];
}

// The installed plugin: found and opened from outside, the way a host does it.
- (void)testInstalledPlugin {
    AudioComponentDescription sounding = {.componentType = kAudioUnitType_MusicDevice, .componentSubType = 'agas', .componentManufacturer = 'Scnc'};
    NSArray *found = @[];
    for (int i = 0; i < 60 && !found.count; i++) {
        found = [AVAudioUnitComponentManager.sharedAudioUnitComponentManager componentsMatchingDescription:kAgar];
        if (!found.count) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.5]];
    }
    XCTAssertEqual(found.count, 1u, @"iPadOS does not list the plugin");
    if (!found.count) return;
    XCTAssertEqual([AVAudioUnitComponentManager.sharedAudioUnitComponentManager componentsMatchingDescription:sounding].count, 1u, @"nor the one with sounds");
    XCTestExpectation *opened = [self expectationWithDescription:@"opened"], *window = [self expectationWithDescription:@"window"];
    __block AUAudioUnit *plugin = nil;
    [AUAudioUnit instantiateWithComponentDescription:kAgar options:kAudioComponentInstantiation_LoadOutOfProcess completionHandler:^(AUAudioUnit *unit, NSError *error) {
        XCTAssertNotNil(unit, @"%@", error);
        XCTAssertEqual(unit.MIDIOutputNames.count, 3u);
        plugin = unit;
        [opened fulfill];
        [unit requestViewControllerWithCompletionHandler:^(AUViewControllerBase *controller) {
            XCTAssertNotNil(controller);
            [window fulfill];
        }];
    }];
    [self waitForExpectations:@[ opened, window ] timeout:240];
    NSError *error = nil;
    XCTAssertTrue([plugin allocateRenderResourcesAndReturnError:&error], @"%@", error);
    [plugin deallocateRenderResources];
}
@end
