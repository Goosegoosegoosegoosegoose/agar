#import "AgarViewController.h"
#import "AgarAudioUnit.h"

#pragma mark The grid on the screen

@interface AgarGridView : UIView
@property (nonatomic) AgarAudioUnit *unit;
@end

@implementation AgarGridView {
    NSMapTable<UITouch *, NSNumber *> *_touches;
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _touches = [NSMapTable weakToStrongObjectsMapTable];
        self.multipleTouchEnabled = YES;
        self.backgroundColor = [UIColor colorWithWhite:.07 alpha:1];
        self.layer.cornerRadius = 10;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityLabel = @"The grid. Bottom left key turns the beat on and off.";
    }
    return self;
}

- (CGFloat)side { return MIN((self.bounds.size.width - 12) / 16, (self.bounds.size.height - 12) / 8); }

- (void)drawRect:(CGRect)rect {
    if (!self.unit) return;
    uint8_t picture[AGAR_KEYS];
    agar_picture(&self.unit.state->core, CACurrentMediaTime(), picture);
    CGFloat s = self.side, x0 = (self.bounds.size.width - s * 16) / 2, y0 = (self.bounds.size.height - s * 8) / 2;
    for (int k = 0; k < AGAR_KEYS; k++) {
        uint8_t c[3];
        agar_color_rgb(picture[k], c);
        // LEDs look brighter than the same numbers on a screen.
        [[UIColor colorWithRed:.12 + pow(c[0] / 210., .6) * .88 green:.12 + pow(c[1] / 210., .6) * .88 blue:.12 + pow(c[2] / 210., .6) * .88 alpha:1] setFill];
        [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(x0 + k % 16 * s + 2, y0 + k / 16 * s + 2, s - 4, s - 4) cornerRadius:s * .14] fill];
    }
}

- (int)keyAt:(CGPoint)p {
    CGFloat s = self.side;
    int x = (int)floor((p.x - (self.bounds.size.width - s * 16) / 2) / s), y = (int)floor((p.y - (self.bounds.size.height - s * 8) / 2) / s);
    return x < 0 || x > 15 || y < 0 || y > 7 ? -1 : y * 16 + x;
}

- (void)press:(int)key down:(BOOL)down {
    if (key >= 0 && self.unit) agar_key(&self.unit.state->core.from_screen, key, down);
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        int key = [self keyAt:[t locationInView:self]];
        [_touches setObject:@(key) forKey:t];
        [self press:key down:YES];
    }
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        int was = [[_touches objectForKey:t] intValue], key = [self keyAt:[t locationInView:self]];
        if (key == was || was / 16 == 7) continue;
        [self press:was down:NO];
        if (key / 16 == 7) key = -1;  // sliding never hits the bottom row by accident
        [self press:key down:YES];
        [_touches setObject:@(key) forKey:t];
    }
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        [self press:[[_touches objectForKey:t] intValue] down:NO];
        [_touches removeObjectForKey:t];
    }
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touchesEnded:touches withEvent:event]; }
@end

#pragma mark The plugin's window

@implementation AgarViewController {
    AgarAudioUnit *_unit;
    AgarGridView *_grid;
    UILabel *_link, *_numbers, *_devices;
    NSTimer *_timer;
    int _tick;
}

- (AUAudioUnit *)createAudioUnitWithComponentDescription:(AudioComponentDescription)description error:(NSError **)error {
    AgarAudioUnit *unit = [[AgarAudioUnit alloc] initWithComponentDescription:description options:0 error:error];
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_unit = unit;
        if (self.isViewLoaded) [self connect];
    });
    return unit;
}

- (UILabel *)label:(CGFloat)size weight:(UIFontWeight)weight color:(UIColor *)color {
    UILabel *l = [UILabel new];
    l.font = [UIFont monospacedDigitSystemFontOfSize:size weight:weight];
    l.textColor = color;
    l.numberOfLines = 0;
    return l;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.preferredContentSize = CGSizeMake(720, 520);
    self.view.backgroundColor = [UIColor colorWithRed:.11 green:.13 blue:.13 alpha:1];
    UIColor *quiet = [UIColor colorWithWhite:.75 alpha:1];
    _link = [self label:20 weight:UIFontWeightBold color:UIColor.whiteColor];
    _numbers = [self label:15 weight:UIFontWeightRegular color:UIColor.whiteColor];
    _devices = [self label:13 weight:UIFontWeightRegular color:quiet];
    UILabel *help = [self label:14 weight:UIFontWeightRegular color:quiet];
    help.text = @"Bottom row: the first key starts and stops the beat, the second changes the lights. Every key above plays a note.";
    _grid = [AgarGridView new];
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[ _link, _numbers, _grid, help, _devices ]];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 10;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:stack];
    [_grid setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    [_grid setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [stack.topAnchor constraintEqualToAnchor:safe.topAnchor constant:14],
        [stack.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-14],
        [stack.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
        [stack.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
    ]];
    if (_unit) [self connect];
}

- (void)connect {
    _grid.unit = _unit;
    [self refresh];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [_timer invalidate];
    __weak AgarViewController *me = self;
    _timer = [NSTimer scheduledTimerWithTimeInterval:1. / 20 repeats:YES block:^(NSTimer *t) { [me refresh]; }];
}

- (void)viewDidDisappear:(BOOL)animated {
    [super viewDidDisappear:animated];
    [_timer invalidate];
    _timer = nil;
}

- (void)refresh {
    if (!_unit) { _link.text = @"Starting"; return; }
    [_grid setNeedsDisplay];
    if (_tick++ % 5) return;
    AgarState *st = _unit.state;
    AgarLink *link = _unit.link;
    int route = atomic_load(&st->route);
    if (route == AgarRouteNone) {
        _link.text = @"Looking for the grid";
        _link.textColor = [UIColor colorWithRed:1 green:.7 blue:.35 alpha:1];
    } else {
        _link.text = [NSString stringWithFormat:@"Grid connected %@, %@", route == AgarRouteDirect ? @"directly" : @"through the host",
                                                link.gridHasColor ? @"in full color" : @"brightness only (needs the RGB firmware)"];
        _link.textColor = [UIColor colorWithRed:.45 green:.95 blue:.65 alpha:1];
    }
    _numbers.text = [NSString stringWithFormat:@"Grid reply %@     Tempo %.1f, %@     Notes %u     Beats %u     Longest audio pause %.0f ms",
                                               route == AgarRouteNone ? @"none" : [NSString stringWithFormat:@"%.1f ms", link.replyMs],
                                               atomic_load(&st->core.tempo_x100) / 100., atomic_load(&st->core.host_playing) ? @"host playing" : @"host stopped",
                                               atomic_load(&st->core.notes), atomic_load(&st->core.beats), atomic_load(&st->longestGapUs) / 1000.];
    NSArray<NSString *> *devices = link.devices;
    _devices.text = [@"MIDI devices this iPad sees: " stringByAppendingString:devices.count ? [devices componentsJoinedByString:@", "] : @"none"];
}

@end
