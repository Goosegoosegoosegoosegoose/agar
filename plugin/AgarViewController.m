#import "AgarViewController.h"
#import "AgarAudioUnit.h"

#pragma mark The grid on the screen

@interface AgarGridView : UIView
@property (nonatomic) AgarAudioUnit *unit;
@property (nonatomic) int upper;  // rows above the gap
- (void)show:(const agar_cell *)cells;
@end

@implementation AgarGridView {
    NSMapTable<UITouch *, NSNumber *> *_touches;
    agar_cell _cells[AGAR_KEYS];
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _touches = [NSMapTable weakToStrongObjectsMapTable];
        _upper = 4;
        self.multipleTouchEnabled = YES;
        self.backgroundColor = [UIColor colorWithWhite:.07 alpha:1];
        self.layer.cornerRadius = 10;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityLabel = @"The grid, 16 by 8 keys";
        self.accessibilityTraits = UIAccessibilityTraitAllowsDirectInteraction;
    }
    return self;
}

- (void)setUpper:(int)upper {
    if (upper == _upper) return;
    _upper = upper;
    [self setNeedsDisplay];
}

- (void)show:(const agar_cell *)cells {
    if (!memcmp(cells, _cells, sizeof _cells)) return;
    memcpy(_cells, cells, sizeof _cells);
    [self setNeedsDisplay];
}

// The gap sets what you work on apart from the keys that control it.
- (CGFloat)side { return MIN((self.bounds.size.width - 12) / 16, (self.bounds.size.height - 12) / 8.2); }
- (CGRect)frameOfKey:(int)k {
    CGFloat s = self.side, x0 = (self.bounds.size.width - s * 16) / 2, y0 = (self.bounds.size.height - s * 8.2) / 2;
    return CGRectMake(x0 + k % 16 * s, y0 + k / 16 * s + (k / 16 >= self.upper ? s * .2 : 0), s, s);
}

- (void)drawRect:(CGRect)rect {
    CGFloat s = self.side;
    if (s < 4) return;
    NSMutableParagraphStyle *middle = [NSMutableParagraphStyle new];
    middle.alignment = NSTextAlignmentCenter;
    for (int k = 0; k < AGAR_KEYS; k++) {
        uint8_t c[3];
        agar_color_rgb(_cells[k].color, c);
        // LEDs look brighter than the same numbers on a screen.
        CGFloat rgb[3];
        for (int i = 0; i < 3; i++) rgb[i] = .12 + pow(c[i] / 210., .6) * .88;
        [[UIColor colorWithRed:rgb[0] green:rgb[1] blue:rgb[2] alpha:1] setFill];
        CGRect key = CGRectInset([self frameOfKey:k], 1.5, 1.5);
        [[UIBezierPath bezierPathWithRoundedRect:key cornerRadius:s * .13] fill];
        if (!_cells[k].label[0]) continue;
        NSString *label = @(_cells[k].label);
        BOOL bright = rgb[0] * .3 + rgb[1] * .59 + rgb[2] * .11 > .47;
        UIColor *ink = bright ? UIColor.blackColor : [UIColor colorWithWhite:1 alpha:_cells[k].color ? .92 : .5];
        CGFloat size = MIN(s * .3, 17);
        NSDictionary *look = @{NSFontAttributeName: [UIFont systemFontOfSize:size weight:UIFontWeightSemibold], NSForegroundColorAttributeName: ink, NSParagraphStyleAttributeName: middle};
        CGFloat wide = [label sizeWithAttributes:look].width;
        if (wide > key.size.width - 4) {
            size = MAX(size * (key.size.width - 4) / wide, 6);
            look = @{NSFontAttributeName: [UIFont systemFontOfSize:size weight:UIFontWeightSemibold], NSForegroundColorAttributeName: ink, NSParagraphStyleAttributeName: middle};
        }
        CGFloat high = [label sizeWithAttributes:look].height;
        [label drawInRect:CGRectMake(key.origin.x - 4, CGRectGetMidY(key) - high / 2, key.size.width + 8, high + 2) withAttributes:look];
    }
}

- (int)keyAt:(CGPoint)p {
    for (int k = 0; k < AGAR_KEYS; k++) if (CGRectContainsPoint([self frameOfKey:k], p)) return k;
    return -1;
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
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    for (UITouch *t in touches) {
        NSNumber *key = [_touches objectForKey:t];
        if (key) [self press:key.intValue down:NO];
        [_touches removeObjectForKey:t];
    }
}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touchesEnded:touches withEvent:event]; }
@end

#pragma mark One knob: every value, not only the 16 on the grid

@interface AgarKnob : UIView
@property (nonatomic) AgarAudioUnit *unit;
@property (nonatomic) int which;
- (void)show:(const agar_song *)song;
@end

@implementation AgarKnob {
    UILabel *_name, *_value;
    UISlider *_slider;
    int _sent;
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _name = [UILabel new];
        _value = [UILabel new];
        _slider = [UISlider new];
        for (UILabel *l in @[ _name, _value ]) {
            l.font = [UIFont monospacedDigitSystemFontOfSize:16 weight:UIFontWeightSemibold];
            l.textColor = UIColor.whiteColor;
        }
        [_value setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [_value setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [_slider addTarget:self action:@selector(start) forControlEvents:UIControlEventTouchDown];
        [_slider addTarget:self action:@selector(turn) forControlEvents:UIControlEventValueChanged];
        [_slider addTarget:self action:@selector(end) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel];
        UIStackView *words = [[UIStackView alloc] initWithArrangedSubviews:@[ _name, _value ]];
        UIStackView *all = [[UIStackView alloc] initWithArrangedSubviews:@[ words, _slider ]];
        all.axis = UILayoutConstraintAxisVertical;
        all.translatesAutoresizingMaskIntoConstraints = NO;
        [self addSubview:all];
        [NSLayoutConstraint activateConstraints:@[
            [all.topAnchor constraintEqualToAnchor:self.topAnchor], [all.bottomAnchor constraintEqualToAnchor:self.bottomAnchor],
            [all.leadingAnchor constraintEqualToAnchor:self.leadingAnchor], [all.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
        ]];
    }
    return self;
}

- (void)send:(int)phase value:(int)value {
    if (self.unit) agar_knob(&self.unit.state->core.from_screen, self.which, phase, value);
}
- (void)start { _sent = INT_MIN; [self send:AGAR_KNOB_START value:0]; }
- (void)turn {
    int value = (int)lroundf(_slider.value);
    if (value != _sent) [self send:AGAR_KNOB_TURN value:_sent = value];
}
- (void)end { [self send:AGAR_KNOB_END value:0]; }

- (void)show:(const agar_song *)song {
    int param = agar_knob_param(song, self.which);
    self.alpha = param < 0 ? 0 : 1;
    self.userInteractionEnabled = param >= 0;
    if (param < 0) return;
    int low, high, value;
    char text[32];
    agar_knob_range(song, self.which, &low, &high, &value);
    agar_format(param, value, text, sizeof text);
    _name.text = @(AGAR_PARAMS[param].name);
    _value.text = @(text);
    _slider.accessibilityLabel = _name.text;
    _slider.accessibilityValue = _value.text;
    if (_slider.isTracking) return;
    _slider.minimumValue = low;
    _slider.maximumValue = MAX(high, low + 1);
    _slider.value = value;
}
@end

#pragma mark The plugin's window

@implementation AgarViewController {
    AgarAudioUnit *_unit;
    AgarGridView *_grid;
    AgarKnob *_first, *_second;
    UILabel *_title, *_detail, *_status;
    NSTimer *_timer;
    agar_song _song;
    int _tick;
}

- (AUAudioUnit *)createAudioUnitWithComponentDescription:(AudioComponentDescription)description error:(NSError **)error {
    AgarAudioUnit *unit = [[AgarAudioUnit alloc] initWithComponentDescription:description options:0 error:error];
    dispatch_async(dispatch_get_main_queue(), ^{ [self setUnit:unit]; });
    return unit;
}

- (void)setUnit:(AgarAudioUnit *)unit {
    _unit = unit;
    if (self.isViewLoaded) [self connect];
}

- (UILabel *)label:(CGFloat)size weight:(UIFontWeight)weight color:(UIColor *)color {
    UILabel *l = [UILabel new];
    l.font = [UIFont monospacedDigitSystemFontOfSize:size weight:weight];
    l.textColor = color;
    l.adjustsFontSizeToFitWidth = YES;
    l.minimumScaleFactor = .6;
    return l;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.preferredContentSize = CGSizeMake(900, 620);
    self.view.backgroundColor = [UIColor colorWithRed:.11 green:.13 blue:.13 alpha:1];
    UIColor *quiet = [UIColor colorWithWhite:.78 alpha:1];
    _title = [self label:22 weight:UIFontWeightBold color:UIColor.whiteColor];
    _detail = [self label:15 weight:UIFontWeightRegular color:quiet];
    _status = [self label:13 weight:UIFontWeightRegular color:quiet];
    _status.numberOfLines = 2;
    _grid = [AgarGridView new];
    _first = [AgarKnob new];
    _second = [AgarKnob new];
    _second.which = 1;
    UIStackView *words = [[UIStackView alloc] initWithArrangedSubviews:@[ _title, _detail ]];
    words.axis = UILayoutConstraintAxisVertical;
    words.spacing = 1;
    UIStackView *knobs = [[UIStackView alloc] initWithArrangedSubviews:@[ _first, _second ]];
    knobs.distribution = UIStackViewDistributionFillEqually;
    knobs.spacing = 28;
    UIStackView *all = [[UIStackView alloc] initWithArrangedSubviews:@[ words, _grid, knobs, _status ]];
    all.axis = UILayoutConstraintAxisVertical;
    all.spacing = 10;
    all.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:all];
    [_grid setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    [_grid setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    for (UIView *v in @[ words, knobs, _status ]) [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [all.topAnchor constraintEqualToAnchor:safe.topAnchor constant:10],
        [all.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-10],
        [all.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:14],
        [all.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-14],
    ]];
    if (_unit) [self connect];
}

- (void)connect {
    _grid.unit = _first.unit = _second.unit = _unit;
    _tick = 0;
    [self refresh];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [_timer invalidate];
    __weak AgarViewController *me = self;
    _timer = [NSTimer timerWithTimeInterval:1. / 30 repeats:YES block:^(NSTimer *t) { [me refresh]; }];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)viewDidDisappear:(BOOL)animated {
    [super viewDidDisappear:animated];
    [_timer invalidate];
    _timer = nil;
}

static void SetText(UILabel *label, NSString *text) {
    if (![label.text isEqualToString:text]) label.text = text;
}

- (void)refresh {
    if (!_unit) { _title.text = @"Starting"; return; }
    AgarState *st = _unit.state;
    agar_cell cells[AGAR_KEYS];
    memset(cells, 0, sizeof cells);
    agar_read(&st->core, &_song);
    agar_view(&st->core, &_song, cells);
    _grid.upper = _song.view == AV_TRACKS || _song.view == AV_KEYS ? 7 : 4;
    [_grid show:cells];
    SetText(_title, @(_song.title));
    SetText(_detail, _song.detail[0] ? @(_song.detail) : @" ");
    [_first show:&_song];
    [_second show:&_song];
    if (_tick++ % 10) return;

    AgarLink *link = _unit.link;
    int route = atomic_load(&st->route);
    NSString *grid;
    if (route == AgarRouteNone) {
        NSArray<NSString *> *devices = link.devices;
        grid = [@"Looking for the grid. MIDI devices this iPad sees: " stringByAppendingString:devices.count ? [devices componentsJoinedByString:@", "] : @"none"];
    } else {
        grid = [NSString stringWithFormat:@"Grid connected%@%@%@, reply %.1f ms", route == AgarRouteDirect ? @"" : @" through the host",
                                          link.gridHasColor ? @"" : @", brightness only (needs the RGB firmware)",
                                          atomic_load(&st->core.old_script) ? @", older grid script (a new one is ready)" : @"", link.replyMs];
    }
    SetText(_status, [NSString stringWithFormat:@"%@.  Tempo %.1f, host %@.  Longest audio pause %.0f ms", grid, atomic_load(&st->core.tempo_x100) / 100.,
                                                atomic_load(&st->core.host_playing) ? @"playing" : @"stopped", atomic_load(&st->longestGapUs) / 1000.]);
    _status.textColor = route == AgarRouteNone ? [UIColor colorWithRed:1 green:.7 blue:.35 alpha:1] : [UIColor colorWithWhite:.78 alpha:1];
}

@end
