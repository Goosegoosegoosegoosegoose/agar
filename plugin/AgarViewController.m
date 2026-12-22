#import "AgarViewController.h"
#import "AgarLearnView.h"
#import "AgarPane.h"
#import "AgarViews.h"

#pragma mark The plugin's window

// The scales, in the order it makes sense to learn them.
static const int kScales[AGAR_SCALES] = {1, 2, 3, 8, 9, 10, 16, 11, 12, 13, 14, 15, 17, 18, 4, 5, 6, 0, 7};

// What else the window can show. Each one is a tab.
static NSArray<UIView<AgarPane> *> *Panes(void) {
    return @[ [AgarLearnView new] ];
}

@interface AgarViewController () <UIPickerViewDataSource, UIPickerViewDelegate>
@end

@implementation AgarViewController {
    AgarAudioUnit *_unit;
    AgarGridView *_grid;
    AgarKnob *_first, *_second;
    UILabel *_title, *_detail, *_status, *_chords;
    AgarCircle *_circle;
    AgarSteps *_steps;
    UIPickerView *_scales;
    UISegmentedControl *_layouts;
    UIStackView *_side, *_learn, *_knobs, *_middle;
    UISegmentedControl *_tabs;
    NSArray<UIView<AgarPane> *> *_panes;
    agar_lesson _lesson;
    int _shownScale;
    CFTimeInterval _pickedAt;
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
    self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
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
    _knobs = [[UIStackView alloc] initWithArrangedSubviews:@[ _first, _second ]];
    _knobs.distribution = UIStackViewDistributionFillEqually;
    _knobs.spacing = 28;

    // What only the Keys page shows: the circle and the scales on the right, the scale itself below.
    _circle = [AgarCircle new];
    _scales = [UIPickerView new];
    _scales.dataSource = self;
    _scales.delegate = self;
    _scales.accessibilityLabel = @"Scale";
    _shownScale = -1;
    _side = [[UIStackView alloc] initWithArrangedSubviews:@[ _circle, _scales ]];
    _side.axis = UILayoutConstraintAxisVertical;
    _side.spacing = 4;
    _steps = [AgarSteps new];
    _layouts = [[UISegmentedControl alloc] initWithItems:@[ @"Five notes", @"One position", @"Full scale", @"C and root", @"Usual layout" ]];
    [_layouts addTarget:self action:@selector(pickLayout) forControlEvents:UIControlEventValueChanged];
    UIButton *move = [UIButton buttonWithType:UIButtonTypeSystem];
    [move setTitle:@"Move the hand" forState:UIControlStateNormal];
    move.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightSemibold];
    [move addTarget:self action:@selector(moveHand) forControlEvents:UIControlEventTouchUpInside];
    [move setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *choose = [[UIStackView alloc] initWithArrangedSubviews:@[ _layouts, move ]];
    choose.spacing = 16;
    _chords = [self label:15 weight:UIFontWeightRegular color:UIColor.whiteColor];
    _chords.textAlignment = NSTextAlignmentCenter;
    _learn = [[UIStackView alloc] initWithArrangedSubviews:@[ _steps, _chords, choose ]];
    _learn.axis = UILayoutConstraintAxisVertical;
    _learn.spacing = 8;
    _side.hidden = _learn.hidden = YES;

    _middle = [[UIStackView alloc] initWithArrangedSubviews:@[ _grid, _side ]];
    _middle.spacing = 12;
    _panes = Panes();
    _tabs = [[UISegmentedControl alloc] initWithItems:[@[ @"Grid" ] arrayByAddingObjectsFromArray:[_panes valueForKey:@"tabTitle"]]];
    _tabs.selectedSegmentIndex = 0;
    _tabs.hidden = !_panes.count;
    [_tabs addTarget:self action:@selector(refresh) forControlEvents:UIControlEventValueChanged];
    [_tabs setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *top = [[UIStackView alloc] initWithArrangedSubviews:@[ words, _tabs ]];
    top.alignment = UIStackViewAlignmentCenter;
    top.spacing = 12;
    UIStackView *all = [[UIStackView alloc] initWithArrangedSubviews:@[ top, _middle, _knobs, _learn, _status ]];
    for (UIView<AgarPane> *pane in _panes) {
        pane.hidden = YES;
        [pane setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
        [pane setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
        [all insertArrangedSubview:pane atIndex:all.arrangedSubviews.count - 1];
    }
    all.axis = UILayoutConstraintAxisVertical;
    all.spacing = 10;
    all.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:all];
    [_grid setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    [_grid setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    for (UIView *v in @[ words, top, _knobs, _learn, _steps, _chords, _status ]) [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    [_steps setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    [_scales setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    [_scales setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    NSLayoutConstraint *width = [_side.widthAnchor constraintEqualToAnchor:_middle.widthAnchor multiplier:.25], *round = [_circle.heightAnchor constraintEqualToAnchor:_circle.widthAnchor];
    width.priority = 990;
    round.priority = 700;
    [NSLayoutConstraint activateConstraints:@[ width, round, [_circle.heightAnchor constraintLessThanOrEqualToAnchor:_circle.widthAnchor] ]];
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
    _grid.unit = _first.unit = _second.unit = _circle.unit = _unit;
    for (UIView<AgarPane> *pane in _panes) pane.unit = _unit;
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

#pragma mark The learning part

- (void)pickLayout { if (_unit) agar_do(&_unit.state->core.from_screen, AGAR_DO_LIGHTS, (int)_layouts.selectedSegmentIndex); }
- (void)moveHand { if (_unit) agar_do(&_unit.state->core.from_screen, AGAR_DO_MOVE, 0); }

- (NSInteger)numberOfComponentsInPickerView:(UIPickerView *)picker { return 1; }
- (NSInteger)pickerView:(UIPickerView *)picker numberOfRowsInComponent:(NSInteger)component { return AGAR_SCALES; }
- (CGFloat)pickerView:(UIPickerView *)picker rowHeightForComponent:(NSInteger)component { return 28; }
- (UIView *)pickerView:(UIPickerView *)picker viewForRow:(NSInteger)row forComponent:(NSInteger)component reusingView:(UIView *)view {
    UILabel *l = [view isKindOfClass:UILabel.class] ? (UILabel *)view : [self label:17 weight:UIFontWeightMedium color:UIColor.whiteColor];
    NSString *name = @(agar_scale_name(kScales[row]));
    l.text = [[name substringToIndex:1].uppercaseString stringByAppendingString:[name substringFromIndex:1]];
    l.textAlignment = NSTextAlignmentCenter;
    return l;
}
- (void)pickerView:(UIPickerView *)picker didSelectRow:(NSInteger)row inComponent:(NSInteger)component {
    _shownScale = kScales[row];
    _pickedAt = CACurrentMediaTime();
    if (_unit) agar_do(&_unit.state->core.from_screen, AGAR_DO_SCALE, _shownScale);
}

static void Hide(UIView *view, BOOL hidden) {
    if (view.hidden != hidden) view.hidden = hidden;
}

- (void)showLesson {
    BOOL keys = _song.view == AV_KEYS;
    Hide(_side, !keys);
    Hide(_learn, !keys);
    Hide(_knobs, keys);
    if (!keys) return;
    memset(&_lesson, 0, sizeof _lesson);
    agar_teach(&_song, &_lesson);
    [_circle show:&_lesson];
    [_steps show:&_lesson];
    SetText(_chords, _lesson.chords[0] ? @(_lesson.chords) : @" ");
    if (_layouts.selectedSegmentIndex != _song.lights && !_layouts.isTracking) _layouts.selectedSegmentIndex = _song.lights;
    int scale = _song.p.t[_song.cur].v[AP_SCALE];
    if (scale == _shownScale || CACurrentMediaTime() - _pickedAt < .6) return;  // the wheel leads for a moment after a pick
    _shownScale = scale;
    for (int i = 0; i < AGAR_SCALES; i++) if (kScales[i] == scale) [_scales selectRow:i inComponent:0 animated:NO];
}

- (void)refresh {
    if (!_unit) { _title.text = @"Starting"; return; }
    AgarState *st = _unit.state;
    agar_cell cells[AGAR_KEYS];
    memset(cells, 0, sizeof cells);
    agar_read(&st->core, &_song);
    agar_view(&st->core, &_song, cells);
    SetText(_title, @(_song.title));
    SetText(_detail, _song.detail[0] ? @(_song.detail) : @" ");
    for (NSInteger i = 0; i < (NSInteger)_panes.count; i++) {
        UIView<AgarPane> *pane = _panes[(NSUInteger)i];
        int wants = [pane respondsToSelector:@selector(wants:inFront:)] ? [pane wants:&_song inFront:_tabs.selectedSegmentIndex == i + 1] : 0;
        if (wants) _tabs.selectedSegmentIndex = wants > 0 ? i + 1 : 0;
    }
    NSInteger open = _tabs.selectedSegmentIndex - 1;
    for (NSInteger i = 0; i < (NSInteger)_panes.count; i++) Hide(_panes[(NSUInteger)i], i != open);
    Hide(_middle, open >= 0);
    if (open >= 0) {
        Hide(_knobs, YES);
        Hide(_learn, YES);
        [_panes[(NSUInteger)open] show:&_song cells:cells];
    } else {
        _grid.upper = agar_view_rows(&_song);
        [_grid show:cells];
        [_first show:&_song];
        [_second show:&_song];
        [self showLesson];
    }
    if (_tick++ % 10) return;

    AgarLink *link = _unit.link;
    int route = atomic_load(&st->route);
    NSString *grid;
    if (route == AgarRouteNone) {
        NSArray<NSString *> *devices = link.devices;
        grid = [@"Looking for the grid. MIDI devices this iPad sees: " stringByAppendingString:devices.count ? [devices componentsJoinedByString:@", "] : @"none"];
    } else {
        grid = [NSString stringWithFormat:@"Grid connected%@%@, reply %.1f ms", route == AgarRouteDirect ? @"" : @" through the host",
                                          link.gridHasColor ? @"" : @", brightness only (needs the RGB firmware)", link.replyMs];
    }
    NSString *version = [NSBundle bundleForClass:AgarViewController.class].infoDictionary[@"CFBundleShortVersionString"];
    SetText(_status, [NSString stringWithFormat:@"Agar %@.  %@.  Tempo %.1f, host %@.  Longest audio pause %.0f ms", version, grid, atomic_load(&st->core.tempo_x100) / 100.,
                                                atomic_load(&st->core.host_playing) ? @"playing" : @"stopped", atomic_load(&st->longestGapUs) / 1000.]);
    _status.textColor = route == AgarRouteNone ? [UIColor colorWithRed:1 green:.7 blue:.35 alpha:1] : [UIColor colorWithWhite:.78 alpha:1];
}

@end
