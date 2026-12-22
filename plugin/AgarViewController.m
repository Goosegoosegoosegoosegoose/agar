#import "AgarViewController.h"
#import "AgarControls.h"
#import "AgarLearnView.h"
#import "AgarPane.h"
#import "AgarRollView.h"
#import "AgarTheme.h"
#import "AgarViews.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#pragma mark The plugin's window

// The scales, in the order it makes sense to learn them.
static const int kScales[AGAR_SCALES] = {1, 2, 3, 8, 9, 10, 16, 11, 12, 13, 14, 15, 17, 18, 4, 5, 6, 0, 7};

// What else the window can show. Each one is a tab.
static NSArray<UIView<AgarPane> *> *Panes(void) {
    return @[ [AgarRollView new], [AgarLearnView new] ];
}

static void Hide(UIView *view, BOOL hidden) {
    if (view.hidden != hidden) view.hidden = hidden;
}

static void Repaint(UIView *view) {
    [view setNeedsDisplay];
    [view setNeedsLayout];
    for (UIView *v in view.subviews) Repaint(v);
}

@interface AgarViewController () <UIPickerViewDataSource, UIPickerViewDelegate, UIDocumentPickerDelegate>
@end

@implementation AgarViewController {
    AgarAudioUnit *_unit;
    AgarGridView *_grid;
    AgarTablet *_tablet;
    AgarKnob *_first, *_second;
    AgarWords *_words;
    AgarOrnament *_frieze, *_mascot, *_picture;
    UIView *_name;
    UILabel *_status, *_chords;
    AgarCircle *_circle;
    AgarSteps *_steps;
    UIPickerView *_scales;
    AgarTabs *_layouts;
    AgarButton *_move;
    UIStackView *_side, *_learn, *_knobs, *_middle, *_all;
    AgarTabs *_tabs;
    NSArray<UIView<AgarPane> *> *_panes;
    agar_lesson _lesson;
    int _shownScale;
    CFTimeInterval _pickedAt;
    NSTimer *_timer;
    agar_song _song;
    int _tick;
    BOOL _small, _tall;  // the window's shape
    BOOL _alarm;
    NSLayoutConstraint *_top, *_left, *_right, *_bottom, *_header, *_knobHeight, *_sideWidth, *_tabletHeight;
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

- (UILabel *)label:(CGFloat)size color:(UIColor *)color {
    UILabel *l = [UILabel new];
    l.font = AgarHand(size);
    l.textColor = color;
    l.adjustsFontSizeToFitWidth = YES;
    l.minimumScaleFactor = .6;
    return l;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.preferredContentSize = CGSizeMake(900, 620);
    self.view.backgroundColor = AgarPaper();
    [self dress];
    _frieze = [AgarOrnament with:^(CGRect r) { AgarDrawFrieze(r); }];
    _mascot = [AgarOrnament with:^(CGRect r) { AgarDrawMascot(r); }];
    _picture = [AgarOrnament with:^(CGRect r) { AgarDrawVignette(r); }];
    _name = [UIView new];  // over the word Petri in the frieze
    _name.isAccessibilityElement = YES;
    _name.accessibilityLabel = @"Petri. Hold to choose a heading font";
    [_name addGestureRecognizer:[[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(holdName:)]];
    _words = [AgarWords new];
    _status = [self label:15 color:AgarColor(AgarSoft)];
    _grid = [AgarGridView new];
    _tablet = [[AgarTablet alloc] initWithGrid:_grid];
    _first = [AgarKnob new];
    _second = [AgarKnob new];
    _first.which = 0;
    _second.which = 1;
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
    _side.spacing = 4;
    _steps = [AgarSteps new];
    _layouts = [[AgarTabs alloc] initWithItems:@[ @"Five notes", @"One position", @"Full scale", @"C and root", @"Usual layout" ]];
    [_layouts addTarget:self action:@selector(pickLayout) forControlEvents:UIControlEventValueChanged];
    _move = [AgarButton with:@"Move the hand"];
    [_move addTarget:self action:@selector(moveHand) forControlEvents:UIControlEventTouchUpInside];
    [_move setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [_move setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *choose = [[UIStackView alloc] initWithArrangedSubviews:@[ _layouts, _move ]];
    choose.spacing = 12;
    _chords = [self label:17 color:AgarColor(AgarInk)];
    _chords.textAlignment = NSTextAlignmentCenter;
    _learn = [[UIStackView alloc] initWithArrangedSubviews:@[ _steps, _chords, choose ]];
    _learn.axis = UILayoutConstraintAxisVertical;
    _learn.spacing = 4;
    _side.hidden = _learn.hidden = YES;

    _middle = [[UIStackView alloc] initWithArrangedSubviews:@[ _tablet, _side ]];
    _middle.spacing = 12;
    _panes = Panes();
    _tabs = [[AgarTabs alloc] initWithItems:[@[ @"Grid" ] arrayByAddingObjectsFromArray:[_panes valueForKey:@"tabTitle"]]];
    _tabs.selectedSegmentIndex = 0;
    _tabs.hidden = !_panes.count;
    [_tabs addTarget:self action:@selector(refresh) forControlEvents:UIControlEventValueChanged];
    AgarLamp *lamp = [AgarLamp new];
    [lamp addTarget:self action:@selector(light) forControlEvents:UIControlEventTouchUpInside];
    for (UIView *v in @[ _tabs, lamp ]) [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [_words setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *top = [[UIStackView alloc] initWithArrangedSubviews:@[ _mascot, _words, _tabs, lamp ]];
    top.spacing = 8;
    _all = [[UIStackView alloc] initWithArrangedSubviews:@[ top, _middle, _knobs, _picture, _learn, _status ]];
    for (UIView<AgarPane> *pane in _panes) {
        pane.hidden = YES;
        [pane setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
        [pane setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
        [_all insertArrangedSubview:pane atIndex:_all.arrangedSubviews.count - 1];
    }
    _all.axis = UILayoutConstraintAxisVertical;
    for (UIView *v in @[ _frieze, _all, _name ]) {
        v.translatesAutoresizingMaskIntoConstraints = NO;
        [self.view addSubview:v];
    }
    for (UIView *v in @[ _steps, _chords, _status ]) [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    for (UIView *v in @[ _tablet, _picture, _scales ]) {
        [v setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
        [v setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    }
    [_steps setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    _sideWidth = [_side.widthAnchor constraintEqualToAnchor:_middle.widthAnchor multiplier:.25];
    NSLayoutConstraint *round = [_circle.heightAnchor constraintEqualToAnchor:_circle.widthAnchor];
    _sideWidth.priority = 990;
    round.priority = 700;
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    _top = [_all.topAnchor constraintEqualToAnchor:safe.topAnchor];
    _bottom = [_all.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor];
    _left = [_all.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor];
    _right = [_all.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor];
    _header = [top.heightAnchor constraintEqualToConstant:43.5];
    _knobHeight = [_knobs.heightAnchor constraintEqualToConstant:54];
    _tabletHeight = [_tablet.heightAnchor constraintEqualToAnchor:_tablet.widthAnchor multiplier:8.2 / 16 constant:56];
    _tabletHeight.priority = 900;
    [NSLayoutConstraint activateConstraints:@[
        _top, _bottom, _left, _right, _header, _knobHeight, _sideWidth, round, [_circle.heightAnchor constraintLessThanOrEqualToAnchor:_circle.widthAnchor],
        [_mascot.widthAnchor constraintEqualToConstant:52],
        [_name.topAnchor constraintEqualToAnchor:safe.topAnchor], [_name.centerXAnchor constraintEqualToAnchor:_frieze.centerXAnchor],
        [_name.widthAnchor constraintEqualToConstant:150], [_name.heightAnchor constraintEqualToConstant:26],
        [_frieze.topAnchor constraintEqualToAnchor:safe.topAnchor constant:2], [_frieze.heightAnchor constraintEqualToConstant:13],
        [_frieze.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:8], [_frieze.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-8],
    ]];
    [self arrange];
    if (_unit) [self connect];
}

- (void)viewWillLayoutSubviews {
    [super viewWillLayoutSubviews];
    [self arrange];
}

// Three shapes of window. In the usual one the grid has the size and place it had before there were ornaments.
// A small one gives the grid all the width it can: everything else moves into single rows, ornaments go.
// An upright one puts what stood beside the grid below it.
- (void)arrange {
    CGSize room = UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets).size;
    _small = room.width > 0 && room.width < 700 && room.height < 700;
    _tall = !_small && room.height > room.width;
    _top.constant = _small ? 5 : 18;
    _header.constant = _small ? 32 : 43.5;
    _left.constant = _small ? 9 : 14;
    _right.constant = -_left.constant;
    _bottom.constant = _small ? -3 : -9;
    _knobHeight.constant = _small ? 34 : 54;
    _all.spacing = _small ? 7 : 9;
    [_all setCustomSpacing:_small ? 8 : 4 afterView:_all.arrangedSubviews.firstObject];
    [_all setCustomSpacing:_small ? 1 : 7 afterView:_knobs];
    [_all setCustomSpacing:_small ? 3 : 8 afterView:_learn];
    _middle.axis = _tall ? UILayoutConstraintAxisVertical : UILayoutConstraintAxisHorizontal;
    _side.axis = _tall ? UILayoutConstraintAxisHorizontal : UILayoutConstraintAxisVertical;
    _side.distribution = _tall ? UIStackViewDistributionFillEqually : UIStackViewDistributionFill;
    if (_sideWidth.active == _tall) _sideWidth.active = !_tall;
    if (_tabletHeight.active != _tall) _tabletHeight.active = _tall;
    Hide(_frieze, _small);
    Hide(_name, _small);
    Hide(_mascot, room.width < (_panes.count ? 700 : 480));  // the tabs need its room
    Hide(_steps, _small);
    Hide(_chords, _small);
    Hide(_move, _small);  // the grid has a Move key as well
}

- (void)dress { self.overrideUserInterfaceStyle = AgarNight() ? UIUserInterfaceStyleDark : UIUserInterfaceStyleLight; }
- (void)light {
    AgarSetNight(!AgarNight());
    [self dress];
}

#pragma mark A heading font of the user's own

- (void)holdName:(UILongPressGestureRecognizer *)hold {
    if (hold.state != UIGestureRecognizerStateBegan || self.presentedViewController) return;
    NSString *name = AgarOwnFont();
    if (!name) { [self chooseFont]; return; }
    UIAlertController *ask = [UIAlertController alertControllerWithTitle:@"Heading font" message:name preferredStyle:UIAlertControllerStyleAlert];
    [ask addAction:[UIAlertAction actionWithTitle:@"Choose another font" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a) { [self chooseFont]; }]];
    [ask addAction:[UIAlertAction actionWithTitle:@"Back to Cinzel" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a) { [self useFont:nil]; }]];
    [ask addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:ask animated:YES completion:nil];
}

- (void)chooseFont {
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeFont ] asCopy:YES];
    picker.delegate = self;
    [self presentViewController:picker animated:YES completion:nil];
}
- (void)documentPicker:(UIDocumentPickerViewController *)picker didPickDocumentsAtURLs:(NSArray<NSURL *> *)files { if (files.firstObject) [self useFont:files.firstObject]; }

- (void)useFont:(NSURL *)file {
    NSString *wrong = AgarUseFont(file);
    if (wrong) {
        UIAlertController *say = [UIAlertController alertControllerWithTitle:@"Heading font" message:wrong preferredStyle:UIAlertControllerStyleAlert];
        [say addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
        [self presentViewController:say animated:YES completion:nil];
        return;
    }
    for (AgarKnob *knob in @[ _first, _second ]) [knob setNeedsDisplay];
    [_frieze setNeedsDisplay];
    for (AgarTabs *tabs in @[ _tabs, _layouts ]) [tabs refont];
    [_move invalidateIntrinsicContentSize];
    [_move setNeedsDisplay];
    for (UIView *pane in _panes) Repaint(pane);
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
    UILabel *l = [view isKindOfClass:UILabel.class] ? (UILabel *)view : [self label:20 color:AgarColor(AgarInk)];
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

- (void)showLesson {
    BOOL keys = _song.view == AV_KEYS;
    Hide(_side, !keys || _small);
    Hide(_learn, !keys);
    Hide(_knobs, keys);
    Hide(_picture, keys || !_tall);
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
    if (!_unit) { [_words say:@"Starting" hint:@""]; return; }
    AgarState *st = _unit.state;
    agar_cell cells[AGAR_KEYS];
    memset(cells, 0, sizeof cells);
    agar_read(&st->core, &_song);
    agar_view(&st->core, &_song, cells);
    [_words say:@(_song.title) hint:@(_song.detail)];
    BOOL below = _song.detail[0] && !_words.hintFits;  // the hint has no room under the title: it takes the last line
    if (below && !_alarm) SetText(_status, @(_song.detail));
    for (NSInteger i = 0; i < (NSInteger)_panes.count; i++) {
        UIView<AgarPane> *pane = _panes[(NSUInteger)i];
        int wants = [pane respondsToSelector:@selector(wants:inFront:)] ? [pane wants:&_song inFront:_tabs.selectedSegmentIndex == i + 1] : 0;
        if (wants) _tabs.selectedSegmentIndex = wants > 0 ? i + 1 : 0;
    }
    NSInteger open = _tabs.selectedSegmentIndex - 1;
    for (NSInteger i = 0; i < (NSInteger)_panes.count; i++) Hide(_panes[(NSUInteger)i], i != open);
    Hide(_middle, open >= 0);
    if (open >= 0) {
        for (UIView *v in @[ _knobs, _learn, _picture ]) Hide(v, YES);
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
    NSString *version = [NSBundle bundleForClass:AgarViewController.class].infoDictionary[@"CFBundleShortVersionString"], *text;
    if (route == AgarRouteNone) {
        NSArray<NSString *> *devices = link.devices;
        text = [NSString stringWithFormat:@"Petri %@.  Looking for the grid. MIDI devices this iPad sees: %@", version, devices.count ? [devices componentsJoinedByString:@", "] : @"none"];
    } else {
        text = [NSString stringWithFormat:@"Petri %@.  Grid connected%@%@, reply %.1f ms.  Tempo %.1f, host %@.  Longest audio pause %.0f ms", version, route == AgarRouteDirect ? @"" : @" through the host",
                                          link.gridHasColor ? @"" : @", brightness only (needs the RGB firmware)", link.replyMs, atomic_load(&st->core.tempo_x100) / 100.,
                                          atomic_load(&st->core.host_playing) ? @"playing" : @"stopped", atomic_load(&st->longestGapUs) / 1000.];
    }
    if (!below || route == AgarRouteNone) SetText(_status, text);
    if (_alarm != (route == AgarRouteNone)) _status.textColor = AgarColor((_alarm = route == AgarRouteNone) ? AgarAlarm : AgarSoft);
}

@end
