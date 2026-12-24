#import "AgarViewController.h"
#import "AgarBoard.h"
#import "AgarControls.h"
#import "AgarLearnView.h"
#import "AgarTheme.h"
#import "AgarViews.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#pragma mark The plugin's window

// A title with what was last done, up to four buttons for the open mode, and the board: core/window.c.

static void Hide(UIView *view, BOOL hidden) {
    if (view.hidden != hidden) view.hidden = hidden;
}

static void Repaint(UIView *view) {
    [view setNeedsDisplay];
    [view setNeedsLayout];
    for (UIView *v in view.subviews) Repaint(v);
}

@interface AgarViewController () <UIDocumentPickerDelegate>
@end

@implementation AgarViewController {
    AgarAudioUnit *_unit;
    AgarBoard *_board;
    AgarLearnView *_lessons;
    AgarWords *_words;
    AgarOrnament *_frieze, *_mascot;
    UIView *_name;
    UILabel *_status;
    NSArray<AgarButton *> *_tabs;
    UIStackView *_all;
    NSTimer *_timer;
    agar_song _song;
    int _tick;
    AgarButton *_help;
    BOOL _small;  // the window's shape
    BOOL _alarm;
    NSLayoutConstraint *_top, *_left, *_right, *_bottom, *_header;
    NSMutableArray<NSLayoutConstraint *> *_tabWidths;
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
    _name = [UIView new];  // over the word Petri in the frieze
    _name.isAccessibilityElement = YES;
    _name.accessibilityLabel = @"Petri. Hold to choose a heading font";
    [_name addGestureRecognizer:[[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(holdName:)]];
    _words = [AgarWords new];
    _status = [self label:15 color:AgarColor(AgarSoft)];
    _board = [AgarBoard new];
    _lessons = [AgarLearnView new];
    _board.lessons = _lessons;

    NSMutableArray<AgarButton *> *tabs = [NSMutableArray array];
    _tabWidths = [NSMutableArray array];
    for (NSInteger i = 0; i < 4; i++) {
        AgarButton *b = [AgarButton with:@""];
        b.tag = i;
        [b addTarget:self action:@selector(pickTab:) forControlEvents:UIControlEventTouchUpInside];
        [_tabWidths addObject:[b.widthAnchor constraintEqualToConstant:104]];
        [tabs addObject:b];
    }
    _tabs = tabs;
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:tabs];
    row.spacing = 4;
    AgarLamp *lamp = [AgarLamp new];
    [lamp addTarget:self action:@selector(light) forControlEvents:UIControlEventTouchUpInside];
    _help = [AgarButton with:@"?"];
    _help.size = 22;
    _help.accessibilityLabel = @"Help. Hold it to look, or tap it to keep it open";
    [_help addTarget:self action:@selector(helpDown) forControlEvents:UIControlEventTouchDown];
    [_help addTarget:self action:@selector(helpUp) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel];
    [_help.widthAnchor constraintEqualToConstant:44].active = YES;
    for (UIView *v in @[ row, _help, lamp ]) [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [_words setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *top = [[UIStackView alloc] initWithArrangedSubviews:@[ _mascot, _words, row, _help, lamp ]];
    top.spacing = 8;
    _all = [[UIStackView alloc] initWithArrangedSubviews:@[ top, _board, _status ]];
    _all.axis = UILayoutConstraintAxisVertical;
    for (UIView *v in @[ _frieze, _all, _name ]) {
        v.translatesAutoresizingMaskIntoConstraints = NO;
        [self.view addSubview:v];
    }
    [_status setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    [_status setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisVertical];
    [_board setContentHuggingPriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    [_board setContentCompressionResistancePriority:UILayoutPriorityFittingSizeLevel forAxis:UILayoutConstraintAxisVertical];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    _top = [_all.topAnchor constraintEqualToAnchor:safe.topAnchor];
    _bottom = [_all.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor];
    _left = [_all.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor];
    _right = [_all.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor];
    _header = [top.heightAnchor constraintEqualToConstant:43.5];
    [NSLayoutConstraint activateConstraints:_tabWidths];
    [NSLayoutConstraint activateConstraints:@[
        _top, _bottom, _left, _right, _header, [_mascot.widthAnchor constraintEqualToConstant:52],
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

// A small window gives the keys all the room it can: the ornaments go.
- (void)arrange {
    CGSize room = UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets).size;
    _small = room.width > 0 && room.width < 700 && room.height < 700;
    _top.constant = _small ? 5 : 18;
    _header.constant = _small ? 32 : 43.5;
    _left.constant = _small ? 9 : 14;
    _right.constant = -_left.constant;
    _bottom.constant = _small ? -2 : -5;
    CGFloat wide = room.width < 560 ? 62 : room.width < 800 ? 78 : 104;
    for (NSLayoutConstraint *c in _tabWidths) if (c.constant != wide) c.constant = wide;
    [_all setCustomSpacing:_small ? 6 : 4 afterView:_all.arrangedSubviews.firstObject];
    [_all setCustomSpacing:_small ? 1 : 4 afterView:_board];
    Hide(_frieze, _small);
    Hide(_name, _small);
    Hide(_mascot, room.width < 800);  // the buttons need its room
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
    [_frieze setNeedsDisplay];
    Repaint(_board);
    for (AgarButton *b in _tabs) [b setNeedsDisplay];
}

- (void)connect {
    _board.unit = _lessons.unit = _unit;
    if (self.view.window) [_unit.link claim];
    _tick = 0;
    [self refresh];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [_unit.link claim];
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

- (void)pickTab:(AgarButton *)tab {
    if (_unit) agar_window_tab(_board.window_, &_unit.state->core, (int)tab.tag);
    [self refresh];
}

- (void)helpDown { if (_unit) agar_key(&_unit.state->core.from_screen, AGAR_HELP_KEY, true); [self refresh]; }
- (void)helpUp { if (_unit) agar_key(&_unit.state->core.from_screen, AGAR_HELP_KEY, false); [self refresh]; }

- (void)refresh {
    if (!_unit) { [_words say:@"Starting" hint:@"" answer:AGAR_NO_ANSWER hue:0]; return; }
    AgarState *st = _unit.state;
    agar_cell cells[AGAR_KEYS];
    memset(cells, 0, sizeof cells);
    agar_look(&st->core, &_song);
    agar_show(&st->core, &_song, cells);
    agar_head head;
    agar_headline(&st->core, &_song, &head);
    [_words say:@(head.what) hint:@(head.where) answer:head.kind hue:head.hue];
    BOOL below = head.where[0] && !_words.hintFits;  // the hint has no room under the title: it takes the last line
    if (below && !_alarm) SetText(_status, @(head.where));
    [_board show:&_song cells:cells];
    if (!_lessons.hidden) [_lessons show:&_song cells:cells];
    const char *names[4];
    unsigned lit = 0;
    int count = agar_window_tabs(_board.window_, names, &lit);
    for (AgarButton *b in _tabs) {
        Hide(b, b.tag >= count);
        if (b.tag >= count) continue;
        if (![b.words isEqualToString:@(names[b.tag])]) b.words = @(names[b.tag]);
        b.selected = lit >> b.tag & 1;
    }
    if (_help.selected != _song.help) _help.selected = _song.help;
    if (_tick++ % 10) return;

    AgarLink *link = _unit.link;
    int route = atomic_load(&st->route);
    NSString *version = [NSBundle bundleForClass:AgarViewController.class].infoDictionary[@"CFBundleShortVersionString"], *text;
    if (route == AgarRouteNone) {
        NSArray<NSString *> *devices = link.devices;
        text = [NSString stringWithFormat:@"Petri %@.  Looking for the grid. MIDI devices this iPad sees: %@", version, devices.count ? [devices componentsJoinedByString:@", "] : @"none"];
    } else {
        double pause = atomic_load(&st->longestGapUs) / 1000.;
        text = [NSString stringWithFormat:@"Petri %@.  Grid connected%@.  Tempo %.0f%@%@", version, link.gridHasColor ? @"" : @", brightness only (needs the RGB firmware)", atomic_load(&st->core.tempo_x100) / 100.,
                                          link.replyMs > 30 ? [NSString stringWithFormat:@".  The grid answers slowly: %.0f ms", link.replyMs] : @"", pause > 40 ? [NSString stringWithFormat:@".  Longest audio pause %.0f ms", pause] : @""];
    }
    if (!below || route == AgarRouteNone) SetText(_status, text);
    if (_alarm != (route == AgarRouteNone)) _status.textColor = AgarColor((_alarm = route == AgarRouteNone) ? AgarAlarm : AgarSoft);
}

@end
