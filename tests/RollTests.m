// Biblion in the iPad simulator: it opens, touches change the song, and pictures in several window sizes.
#import <XCTest/XCTest.h>
#import "../core/biblion.h"
#import "../plugin/AgarAudioUnit.h"
#import "../plugin/AgarBoard.h"
#import "../plugin/AgarRollView.h"
#import "../plugin/AgarViewController.h"

static void Quiet(void *context, uint32_t frame, int cable, const uint8_t bytes[3]) {}

@interface RollTests : XCTestCase
@end
@implementation RollTests {
    AgarAudioUnit *_unit;
    UIWindow *_window;
    AgarRollView *_roll;
    double _beat;
}

- (void)render:(double)seconds playing:(BOOL)playing {
    for (int i = 0; i < seconds * 48000 / 256; i++) {
        agar_render(&_unit.state->core, 256, 48000, 120, _beat, playing, Quiet, NULL);
        if (playing) _beat += 256 / 24000.;
    }
}
- (void)wait:(double)seconds { [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]]; }
- (void)finger:(int)phase at:(CGPoint)p { [_roll finger:0 phase:phase at:p]; [self render:.02 playing:NO]; }

- (void)picture:(NSString *)name {
    UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
    format.scale = 1.5;
    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:_window.bounds.size format:format];
    UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) { [self->_window drawViewHierarchyInRect:self->_window.bounds afterScreenUpdates:YES]; }];
    XCTAssertGreaterThan(UIImagePNGRepresentation(image).length, 20000u, @"the picture is empty");
    NSString *folder = NSProcessInfo.processInfo.environment[@"AGAR_PICTURES"];
    if (!folder) return;
    NSString *file = [folder stringByAppendingFormat:@"/%@.png", name];
    XCTAssertTrue([UIImagePNGRepresentation(image) writeToFile:file atomically:YES]);
}

- (void)testBiblion {
    AudioComponentDescription d = {.componentType = 'aumi', .componentSubType = 'agrr', .componentManufacturer = 'Scnc'};
    [AUAudioUnit registerSubclass:AgarAudioUnit.class asComponentDescription:d name:@"Test: Biblion" version:1];
    NSError *error = nil;
    _unit = [[AgarAudioUnit alloc] initWithComponentDescription:d options:0 error:&error];
    XCTAssertNotNil(_unit, @"%@", error);
    const char *song = "agar 4\ncurrent 1\ntrack 0 pulses 5 style 5 notes 3 48 55 60\ntrack 1 scale 1 root 2 steps 32 pulses 2 rotate 6 notes 2 66 69\n"
        "step 26 hand 1 notes 3 62 66 69 long 3 8 8 6\nstep 30 hand 1 notes 1 74\nstep 2 hand 1 notes 3 64 67 71 long 3 4 8 2 louder 3 -40 0 25\nstep 8 hand 1 notes 1 74 long 1 6\nend\n";
    XCTAssertTrue(agar_restore(&_unit.state->core, song, (int)strlen(song)));
    [self render:.1 playing:NO];
    AgarViewController *controller = [AgarViewController new];
    [controller setValue:_unit forKey:@"unit"];
    UIWindowScene *scene = nil;
    for (int i = 0; i < 40 && !scene; i++) {
        scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
        if (!scene) [self wait:.25];
    }
    XCTAssertNotNil(scene);
    _window = [[UIWindow alloc] initWithWindowScene:scene];
    _window.frame = CGRectMake(0, 0, 900, 620);
    _window.rootViewController = controller;
    _window.hidden = NO;
    AgarBoard *board = [controller valueForKey:@"board"];
    _roll = (AgarRollView *)board.roll;
    agar_do(&_unit.state->core.from_screen, AGAR_DO_VIEW, AV_ROLL);
    [self render:.02 playing:NO];
    [self wait:.4];
    for (int i = 0; i < 40 && _roll.hidden; i++) [self wait:.25];  // some of the Macs it runs on are slow
    XCTAssertFalse(_roll.hidden);
    XCTAssertGreaterThan(_roll.bounds.size.height, 250);
    [self picture:@"roll0"];

    // a tap draws a note, a drag to the right makes it longer, one Undo takes the drag back
    agar_song *now = calloc(1, sizeof *now);
    double x = [_roll placeOfStep:3 pitch:71].x, y = [_roll placeOfStep:3 pitch:71].y, step = [_roll placeOfStep:4 pitch:71].x - x;
    XCTAssertTrue(CGRectContainsPoint(CGRectInset(_roll.bounds, 4, 4), CGPointMake(x, y)), @"%g %g in %@", x, y, NSStringFromCGRect(_roll.bounds));
    [self finger:AGAR_FINGER_DOWN at:CGPointMake(x, y)];
    [self finger:AGAR_FINGER_UP at:CGPointMake(x, y)];
    agar_read(&_unit.state->core, now);
    int slot = agar_slot(&now->p.t[1], 3);
    XCTAssertTrue(agar_hit(&now->p.t[1], 3) && now->p.t[1].lock_notes[slot][0].pitch == 71);
    [self finger:AGAR_FINGER_DOWN at:CGPointMake(x, y)];
    for (int i = 1; i <= 8; i++) [self finger:AGAR_FINGER_MOVE at:CGPointMake(x + i * step / 4, y)];
    [self finger:AGAR_FINGER_UP at:CGPointMake(x + 2 * step, y)];
    agar_read(&_unit.state->core, now);
    XCTAssertEqual(now->p.t[1].lock_notes[slot][0].steps, 3);
    int undos = now->undos;
    agar_key(&_unit.state->core.from_screen, 121, true);
    agar_key(&_unit.state->core.from_screen, 121, false);
    [self render:.02 playing:NO];
    agar_read(&_unit.state->core, now);
    XCTAssertEqual(now->p.t[1].lock_notes[slot][0].steps, 1);
    XCTAssertEqual(now->undos, undos - 1);
    free(now);

    // while it plays, small, upright, and the grid's own page
    _beat = 0;
    [self render:.9 playing:YES];
    [self wait:.3];
    [self picture:@"roll1"];
    _window.frame = CGRectMake(0, 0, 600, 420);
    [self wait:.4];
    [self picture:@"roll2"];
    _window.frame = CGRectMake(0, 0, 480, 760);
    [self wait:.4];
    [self picture:@"roll3"];
    _window.frame = CGRectMake(0, 0, 900, 620);
    agar_do(&_unit.state->core.from_screen, AGAR_DO_VIEW, AV_STEPS);
    agar_do(&_unit.state->core.from_screen, AGAR_DO_NOTE, 26);  // the note menu, and from there the second 16 steps
    [self render:.02 playing:YES];
    [self wait:.4];
    [self picture:@"menu"];
    agar_key(&_unit.state->core.from_screen, 123, true);
    agar_key(&_unit.state->core.from_screen, 123, false);
    [self render:.02 playing:YES];
    [self wait:.4];
    [self picture:@"roll4"];
    _window.hidden = YES;
}
@end
