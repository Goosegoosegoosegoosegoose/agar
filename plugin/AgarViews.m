#import "AgarViews.h"

// LEDs look brighter than the same numbers on a screen.
UIColor *ScreenColor(uint8_t color, BOOL *bright) {
    uint8_t c[3];
    CGFloat rgb[3];
    agar_color_rgb(color, c);
    for (int i = 0; i < 3; i++) rgb[i] = .12 + pow(c[i] / 210., .6) * .88;
    if (bright) *bright = rgb[0] * .3 + rgb[1] * .59 + rgb[2] * .11 > .47;
    return [UIColor colorWithRed:rgb[0] green:rgb[1] blue:rgb[2] alpha:1];
}

// The color of a note on the Keys page: C red, the root yellow, naturals blue, sharps and flats green.
uint8_t NoteColor(const agar_degree *d) {
    if (!d) return 0;
    BOOL natural = 0xAB5 >> d->pc & 1;
    return !d->pc ? AGAR_COLOR(1, 6) : !d->up ? AGAR_COLOR(3, 6) : AGAR_COLOR(natural ? 11 : 6, 5);
}

// One line of text around a point, made smaller if it has to be.
void DrawText(NSString *text, CGPoint middle, CGFloat width, CGFloat size, UIFontWeight weight, UIColor *ink) {
    NSDictionary *look = @{NSFontAttributeName: [UIFont systemFontOfSize:size weight:weight], NSForegroundColorAttributeName: ink};
    CGSize box = [text sizeWithAttributes:look];
    if (box.width > width) {
        look = @{NSFontAttributeName: [UIFont systemFontOfSize:MAX(size * width / box.width, 6) weight:weight], NSForegroundColorAttributeName: ink};
        box = [text sizeWithAttributes:look];
    }
    [text drawAtPoint:CGPointMake(middle.x - box.width / 2, middle.y - box.height / 2) withAttributes:look];
}

void SetText(UILabel *label, NSString *text) {
    if (![label.text isEqualToString:text]) label.text = text;
}

#pragma mark The grid on the screen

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
    for (int k = 0; k < AGAR_KEYS; k++) {
        const agar_cell *cell = &_cells[k];
        BOOL bright;
        CGRect key = CGRectInset([self frameOfKey:k], 1.5, 1.5);
        [ScreenColor(cell->color, &bright) setFill];
        [[UIBezierPath bezierPathWithRoundedRect:key cornerRadius:s * .13] fill];
        UIColor *ink = bright ? UIColor.blackColor : [UIColor colorWithWhite:1 alpha:cell->color ? .95 : .55];
        CGPoint middle = CGPointMake(CGRectGetMidX(key) + (cell->finger ? s * .09 : 0), CGRectGetMidY(key));  // next to the finger number
        BOOL two = cell->under[0] != 0;
        if (cell->label[0]) DrawText(@(cell->label), CGPointMake(middle.x, middle.y - (two ? s * .1 : 0)), key.size.width - (cell->finger ? s * .3 : 4), MIN(s * .3, 20), UIFontWeightSemibold, ink);
        if (two) DrawText(@(cell->under), CGPointMake(middle.x, middle.y + s * .22), key.size.width - 4, MIN(s * .23, 16), UIFontWeightRegular, ink);
        if (cell->finger) {
            CGFloat r = MIN(s * .17, 13);
            CGPoint at = CGPointMake(CGRectGetMinX(key) + r + 1, CGRectGetMinY(key) + r + 1);
            [UIColor.whiteColor setFill];
            [[UIBezierPath bezierPathWithArcCenter:at radius:r startAngle:0 endAngle:2 * M_PI clockwise:YES] fill];
            DrawText([NSString stringWithFormat:@"%d", cell->finger], at, r * 2, r * 1.5, UIFontWeightBold, UIColor.blackColor);
        }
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

#pragma mark Learning: the circle of fifths

@implementation AgarCircle { agar_lesson _lesson; }

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityLabel = @"Circle of fifths. Tap a note to make it the root";
    }
    return self;
}

- (void)show:(const agar_lesson *)lesson {
    if (!memcmp(lesson, &_lesson, sizeof _lesson)) return;
    _lesson = *lesson;
    self.accessibilityValue = @(_lesson.title);
    [self setNeedsDisplay];
}

- (CGFloat)size { return MIN(self.bounds.size.width, self.bounds.size.height); }
- (CGPoint)place:(int)i {
    CGFloat r = self.size * .42, a = i * M_PI / 6;
    return CGPointMake(CGRectGetMidX(self.bounds) + r * sin(a), CGRectGetMidY(self.bounds) - r * cos(a));
}

- (void)drawRect:(CGRect)rect {
    CGFloat size = self.size, r = size * .078;
    if (size < 40 || !_lesson.count) return;
    UIColor *quiet = [UIColor colorWithWhite:.75 alpha:1];
    for (int i = 0; i < 12; i++) {  // the notes of the scale in their colors: most scales are neighbors here
        int pc = i * 7 % 12;
        const agar_degree *d = agar_find_degree(&_lesson, pc);
        BOOL bright;
        CGPoint at = [self place:i];
        [ScreenColor(NoteColor(d), &bright) setFill];
        UIBezierPath *dot = [UIBezierPath bezierPathWithArcCenter:at radius:r startAngle:0 endAngle:2 * M_PI clockwise:YES];
        [dot fill];
        if (d && !d->up) {
            [UIColor.whiteColor setStroke];
            dot.lineWidth = 2;
            [dot stroke];
        }
        DrawText(d ? @(d->name) : @(AGAR_NOTE_NAMES[pc]), at, r * 1.8, r * .95, UIFontWeightSemibold, bright ? UIColor.blackColor : [UIColor colorWithWhite:1 alpha:d ? .95 : .7]);
    }
    CGPoint middle = CGPointMake(CGRectGetMidX(self.bounds), CGRectGetMidY(self.bounds));
    DrawText(@(_lesson.title), CGPointMake(middle.x, middle.y - size * .13), size * .62, size * .085, UIFontWeightBold, UIColor.whiteColor);
    NSMutableParagraphStyle *lines = [NSMutableParagraphStyle new];
    lines.alignment = NSTextAlignmentCenter;
    [@(_lesson.about) drawInRect:CGRectMake(middle.x - size * .29, middle.y - size * .07, size * .58, size * .26)
                  withAttributes:@{NSFontAttributeName: [UIFont systemFontOfSize:MAX(size * .055, 9)], NSForegroundColorAttributeName: quiet, NSParagraphStyleAttributeName: lines}];
    CGFloat side = size * .06, edge = MAX(size * .05, 9);
    DrawText(@"4ths \u21BA", CGPointMake(middle.x - size / 2 + side + edge * .9, middle.y - size / 2 + edge * .7), size * .2, edge, UIFontWeightRegular, quiet);
    DrawText(@"5ths \u21BB", CGPointMake(middle.x + size / 2 - side - edge * .9, middle.y - size / 2 + edge * .7), size * .2, edge, UIFontWeightRegular, quiet);
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    CGPoint p = [touches.anyObject locationInView:self];
    for (int i = 0; i < 12; i++) {
        CGPoint at = [self place:i];
        if (hypot(p.x - at.x, p.y - at.y) < self.size * .105 && self.unit) agar_do(&self.unit.state->core.from_screen, AGAR_DO_ROOT, i * 7 % 12);
    }
}
@end

#pragma mark Learning: the notes of the scale and the steps between them

@implementation AgarSteps { agar_lesson _lesson; }

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
    }
    return self;
}

- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, 50); }

- (void)show:(const agar_lesson *)lesson {
    if (!memcmp(lesson, &_lesson, sizeof _lesson)) return;
    _lesson = *lesson;
    NSMutableString *spoken = [NSMutableString string];
    for (int i = 0; i < _lesson.count; i++) [spoken appendFormat:@"%s, %s. ", _lesson.note[i].name, _lesson.note[i].longname];
    self.accessibilityLabel = spoken;
    [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
    int n = _lesson.count;
    if (!n) return;
    CGFloat gap = MIN(self.bounds.size.width / (n + 1), 110), high = self.bounds.size.height, wide = MIN(gap * .56, 58), x = (self.bounds.size.width - gap * (n + 1)) / 2 + gap / 2;
    for (int i = 0; i <= n; i++, x += gap) {
        const agar_degree *d = &_lesson.note[i % n];
        BOOL bright;
        CGRect box = CGRectMake(x - wide / 2, 1, wide, high - 2);
        [ScreenColor(NoteColor(d), &bright) setFill];
        [[UIBezierPath bezierPathWithRoundedRect:box cornerRadius:7] fill];
        UIColor *ink = bright ? UIColor.blackColor : UIColor.whiteColor;
        DrawText(@(d->name), CGPointMake(x, high * .34), wide - 4, 19, UIFontWeightSemibold, ink);
        DrawText(@(d->shortname), CGPointMake(x, high * .74), wide - 4, 14, UIFontWeightRegular, ink);
        if (i == n) break;
        NSString *step = d->step == 1 ? @"H" : d->step == 2 ? @"W" : d->step == 3 ? @"W+H" : [NSString stringWithFormat:@"%d", d->step];
        DrawText(step, CGPointMake(x + gap / 2, high / 2), gap - wide - 2, 15, UIFontWeightSemibold, [UIColor colorWithWhite:.85 alpha:1]);
    }
}
@end
