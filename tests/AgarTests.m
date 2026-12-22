// Runs in the iPad simulator, inside the app.
#import <AVFoundation/AVFoundation.h>
#import <CoreAudioKit/CoreAudioKit.h>
#import <XCTest/XCTest.h>
#import "../plugin/AgarAudioUnit.h"

static const AudioComponentDescription kAgar = {.componentType = 'aumi', .componentSubType = 'agar', .componentManufacturer = 'Scnc'};

@interface AgarTests : XCTestCase
@end
@implementation AgarTests

// The code itself: allocate, render, play a key, hear it come out on the notes cable.
- (void)testRender {
    AudioComponentDescription d = kAgar;
    d.componentSubType = 'agrt';
    [AUAudioUnit registerSubclass:AgarAudioUnit.class asComponentDescription:d name:@"Test: Agar" version:1];
    NSError *error = nil;
    AgarAudioUnit *unit = [[AgarAudioUnit alloc] initWithComponentDescription:d options:0 error:&error];
    XCTAssertNotNil(unit, @"%@", error);
    XCTAssertEqual(unit.MIDIOutputNames.count, 2u);
    NSMutableArray<NSString *> *sent = [NSMutableArray array];
    unit.MIDIOutputEventBlock = ^OSStatus(AUEventSampleTime t, uint8_t cable, NSInteger length, const uint8_t *b) {
        [sent addObject:[NSString stringWithFormat:@"%d:%02X %02X", cable, b[0], b[1]]];
        return noErr;
    };
    XCTAssertTrue([unit allocateRenderResourcesAndReturnError:&error], @"%@", error);
    AVAudioPCMBuffer *buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:unit.outputBusses[0].format frameCapacity:512];
    buffer.frameLength = 512;
    buffer.floatChannelData[0][7] = 1;
    AURenderBlock render = unit.renderBlock;
    for (int i = 0; i < 20; i++) {
        if (i == 3) agar_key(&unit.state->core.from_screen, 5, true);
        if (i == 9) agar_key(&unit.state->core.from_screen, 5, false);
        AudioUnitRenderActionFlags flags = 0;
        AudioTimeStamp t = {.mSampleTime = i * 512, .mFlags = kAudioTimeStampSampleTimeValid};
        XCTAssertEqual(render(&flags, &t, 512, 0, buffer.mutableAudioBufferList, nil), noErr);
    }
    XCTAssertEqual(buffer.floatChannelData[0][7], 0.f, @"it must be silent");
    NSString *on = [NSString stringWithFormat:@"0:90 %02X", agar_note_for_key(5)], *off = [NSString stringWithFormat:@"0:80 %02X", agar_note_for_key(5)];
    XCTAssertTrue([sent containsObject:on] && [sent containsObject:off], @"%@", sent);
    [unit deallocateRenderResources];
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
