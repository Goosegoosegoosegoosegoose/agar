// Runs in the iPad simulator, inside the app.
#import <AVFoundation/AVFoundation.h>
#import <CoreAudioKit/CoreAudioKit.h>
#import <CoreText/CoreText.h>
#import <XCTest/XCTest.h>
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

// The code itself: it plays when its Play key is pressed, follows the host, and the host can save and reopen its song.
- (void)testRender {
    AgarAudioUnit *unit = [self unit];
    XCTAssertEqual(unit.MIDIOutputNames.count, 2u);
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
    if (folder) XCTAssertTrue([image writeToFile:[folder stringByAppendingFormat:@"/%@.png", name] atomically:YES]);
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
    NSArray *pages = @[ @0, @(80 + 12), @(112 + 10), @(112 + 11), @(112 + 13) ];
    for (NSNumber *page in pages) {
        if (page.intValue) [self tap:page.intValue on:unit for:.5];
        if (page.intValue == 112 + 11) for (NSNumber *key in @[ @85, @88, @92 ]) agar_key(&unit.state->core.from_screen, key.intValue, true);  // A C E
        if (page == pages.lastObject) {  // the full scale, in D major
            for (NSNumber *key in @[ @85, @88, @92 ]) agar_key(&unit.state->core.from_screen, key.intValue, false);
            agar_do(&unit.state->core.from_screen, AGAR_DO_ROOT, 2);
            agar_do(&unit.state->core.from_screen, AGAR_DO_SCALE, 1);
            agar_do(&unit.state->core.from_screen, AGAR_DO_LIGHTS, LIGHTS_SCALE);
            [self tap:112 on:unit for:.05];
        }
        [self render:unit seconds:.05];
        NSString *name = [NSString stringWithFormat:@"window%lu", (unsigned long)[pages indexOfObject:page]];
        [self picture:window named:name];
        [controller performSelector:NSSelectorFromString(@"light")];  // the lamp, while the window is open
        [self picture:window named:[name stringByAppendingString:@"_night"]];
        [controller performSelector:NSSelectorFromString(@"light")];
        if (page.intValue) continue;
        UIView *grid = [controller valueForKey:@"grid"];  // ornaments must not cost the grid its size or its place
        CGRect place = [grid convertRect:grid.bounds toView:nil];
        XCTAssertEqualWithAccuracy(place.origin.x, 14, 1);
        XCTAssertEqualWithAccuracy(place.origin.y, 66.6, 1.5);
        XCTAssertEqualWithAccuracy(place.size.width, 872, 1);
        XCTAssertEqualWithAccuracy(place.size.height, 452.8, 1.5);
    }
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
        [self tap:112 + 11 on:unit for:.05];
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
    [self tap:112 + 11 on:unit for:.05];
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

// The installed plugin: found and opened from outside, the way a host does it.
- (void)testInstalledPlugin {
    NSArray *found = @[];
    for (int i = 0; i < 60 && !found.count; i++) {
        found = [AVAudioUnitComponentManager.sharedAudioUnitComponentManager componentsMatchingDescription:kAgar];
        if (!found.count) [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.5]];
    }
    XCTAssertEqual(found.count, 1u, @"iPadOS does not list the plugin");
    if (!found.count) return;
    XCTestExpectation *opened = [self expectationWithDescription:@"opened"], *window = [self expectationWithDescription:@"window"];
    __block AUAudioUnit *plugin = nil;
    [AUAudioUnit instantiateWithComponentDescription:kAgar options:kAudioComponentInstantiation_LoadOutOfProcess completionHandler:^(AUAudioUnit *unit, NSError *error) {
        XCTAssertNotNil(unit, @"%@", error);
        XCTAssertEqual(unit.MIDIOutputNames.count, 2u);
        plugin = unit;
        [opened fulfill];
        [unit requestViewControllerWithCompletionHandler:^(AUViewControllerBase *controller) {
            XCTAssertNotNil(controller);
            [window fulfill];
        }];
    }];
    [self waitForExpectations:@[ opened, window ] timeout:60];
    NSError *error = nil;
    XCTAssertTrue([plugin allocateRenderResourcesAndReturnError:&error], @"%@", error);
    [plugin deallocateRenderResources];
}
@end
