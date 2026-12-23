#import "AgarViews.h"
#import "AgarControls.h"
#import "AgarTheme.h"

// LEDs look brighter than the same numbers on a screen.
UIColor *ScreenColor(uint8_t color, BOOL *bright) {
    uint8_t c[3];
    CGFloat rgb[3];
    agar_color_rgb(color, c);
    for (int i = 0; i < 3; i++) rgb[i] = .12 + pow(c[i] / 210., .6) * .88;
    if (bright) *bright = rgb[0] * .3 + rgb[1] * .59 + rgb[2] * .11 > .47;
    return [UIColor colorWithRed:rgb[0] green:rgb[1] blue:rgb[2] alpha:1];
}

// The color of a note on the Keys page: its place above the root.
uint8_t NoteColor(const agar_degree *d) {
    return d ? agar_interval_color(d->shortname) : 0;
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
    CGFloat r = self.size * .4, a = i * M_PI / 6;
    return CGPointMake(CGRectGetMidX(self.bounds) + r * sin(a), CGRectGetMidY(self.bounds) - r * cos(a));
}

- (void)drawRect:(CGRect)rect {
    CGFloat size = self.size, r = size * .076;
    if (size < 40 || !_lesson.count) return;
    CGPoint middle = CGPointMake(CGRectGetMidX(self.bounds), CGRectGetMidY(self.bounds));
    AgarDrawRing(middle, size * .4, 1.6, AgarColor(AgarBorder));
    for (int i = 0; i < 12; i++) {  // the notes of the scale in their colors: most scales are neighbors here
        int pc = i * 7 % 12;
        const agar_degree *d = agar_find_degree(&_lesson, pc);
        BOOL bright, root = d && !d->up;
        CGPoint at = [self place:i];
        [ScreenColor(NoteColor(d), &bright) setFill];
        [[UIBezierPath bezierPathWithArcCenter:at radius:r startAngle:0 endAngle:2 * M_PI clockwise:YES] fill];
        AgarDrawRing(at, r + (root ? 1 : 0), root ? 3 : 1.4, AgarColor(AgarInk));
        AgarWrite(d ? @(d->name) : @(AGAR_NOTE_NAMES[pc]), at, r * 1.7, r * 1.15, YES, bright ? UIColor.blackColor : [UIColor colorWithWhite:d ? 1 : .82 alpha:1]);
    }
    AgarWrite(@(_lesson.title), CGPointMake(middle.x, middle.y - size * .1), size * .6, MAX(size * .09, 15), YES, AgarColor(AgarTitle));
    NSMutableParagraphStyle *lines = [NSMutableParagraphStyle new];
    lines.alignment = NSTextAlignmentCenter;
    lines.lineHeightMultiple = .84;
    [@(_lesson.about) drawInRect:CGRectMake(middle.x - size * .29, middle.y - size * .05, size * .58, size * .34)
                  withAttributes:@{NSFontAttributeName: AgarHand(MAX(size * .069, 14)), NSForegroundColorAttributeName: AgarColor(AgarInk), NSParagraphStyleAttributeName: lines}];
    CGFloat edge = MAX(size * .065, 13);
    AgarWriteIn(CGRectMake(middle.x - size / 2 + 1, middle.y - size / 2, size * .25, edge * 1.3), @"4ths \u21BA", 0, AgarHand(edge), NO, AgarColor(AgarInk));
    AgarWriteIn(CGRectMake(middle.x + size * .25 - 2, middle.y - size / 2, size * .25, edge * 1.3), @"5ths \u21BB", 1, AgarHand(edge), NO, AgarColor(AgarInk));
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
        AgarWrite(@(d->name), CGPointMake(x, high * .33), wide - 4, 23, YES, ink);
        AgarWrite(@(d->shortname), CGPointMake(x, high * .74), wide - 4, 17, NO, ink);
        if (i == n) break;
        NSString *step = d->step == 1 ? @"H" : d->step == 2 ? @"W" : d->step == 3 ? @"W+H" : [NSString stringWithFormat:@"%d", d->step];
        AgarWrite(step, CGPointMake(x + gap / 2, high / 2), gap - wide - 6, 19, YES, AgarColor(AgarInk));
    }
}
@end
