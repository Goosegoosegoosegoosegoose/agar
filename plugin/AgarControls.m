#import "AgarControls.h"
#import "AgarTheme.h"

@implementation AgarOrnament { void (^_drawing)(CGRect); }
+ (instancetype)with:(void (^)(CGRect))drawing {
    AgarOrnament *o = [self new];
    o->_drawing = drawing;
    o.backgroundColor = UIColor.clearColor;
    o.contentMode = UIViewContentModeRedraw;
    o.userInteractionEnabled = NO;
    return o;
}
- (void)drawRect:(CGRect)rect { _drawing(self.bounds); }
@end

#pragma mark Buttons

@implementation AgarButton
+ (instancetype)with:(NSString *)title {
    AgarButton *b = [self new];
    b.contentMode = UIViewContentModeRedraw;
    b.size = 14;
    b.words = title;
    return b;
}
- (void)setWords:(NSString *)words {
    _words = [words copy];
    self.accessibilityLabel = words;
    [self setNeedsDisplay];
}
- (CGSize)intrinsicContentSize { return CGSizeMake(ceil([_words sizeWithAttributes:@{NSFontAttributeName: AgarHeading(_words, _size)}].width) + 26, 34); }
- (void)setSelected:(BOOL)selected {
    if (selected == self.selected) return;
    [super setSelected:selected];
    [self setNeedsDisplay];
}
- (void)setHighlighted:(BOOL)highlighted {
    [super setHighlighted:highlighted];
    [self setNeedsDisplay];
}
- (void)drawRect:(CGRect)rect {
    AgarDrawBox(self.bounds, _words.hash, AgarColor(self.selected ? AgarChosen : AgarPlate), AgarColor(self.highlighted ? AgarBorder : AgarInk));
    UIFont *font = AgarHeading(_words, _size);
    AgarWriteIn(CGRectInset(self.bounds, 8, 0), _words, .5, font, AgarOwnFont() || [font.familyName isEqualToString:AgarHand(10).familyName], AgarColor(self.selected ? AgarOnChosen : AgarInk));
}
@end

@implementation AgarLamp
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.contentMode = UIViewContentModeRedraw;
        self.accessibilityLabel = @"Papyrus or Night colors";
    }
    return self;
}
- (CGSize)intrinsicContentSize { return CGSizeMake(44, 40); }
- (void)drawRect:(CGRect)rect { AgarDrawLamp(CGRectInset(self.bounds, 6, 4), self.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark); }
@end

#pragma mark Words

// Which answer it is, for eyes that don't tell colors apart too.
static void DrawSign(int kind, CGPoint at, CGFloat r, UIColor *ink) {
    UIBezierPath *p = [UIBezierPath bezierPath];
    void (^line)(CGFloat, CGFloat, CGFloat, CGFloat) = ^(CGFloat x, CGFloat y, CGFloat x2, CGFloat y2) {
        [p moveToPoint:CGPointMake(at.x + x * r, at.y + y * r)];
        [p addLineToPoint:CGPointMake(at.x + x2 * r, at.y + y2 * r)];
    };
    p.lineWidth = r * .32;
    p.lineCapStyle = kCGLineCapRound;
    p.lineJoinStyle = kCGLineJoinRound;
    if (kind == AGAR_CHANGED) { line(-1, 0, 1, 0); line(.35, -.65, 1, 0); line(1, 0, .35, .65); }
    if (kind == AGAR_ALREADY) { line(-.8, -.4, .8, -.4); line(-.8, .4, .8, .4); }
    if (kind == AGAR_CANT) { line(-.7, -.7, .7, .7); line(-.7, .7, .7, -.7); }
    if (kind == AGAR_WAITS) {
        p.lineWidth = r * .24;
        line(0, -.55, 0, 0);
        line(0, 0, .4, .25);
        [p moveToPoint:CGPointMake(at.x + r, at.y)];
        [p addArcWithCenter:at radius:r startAngle:0 endAngle:2 * M_PI clockwise:YES];
    }
    [ink setStroke];
    [p stroke];
}

@implementation AgarWords { NSString *_title, *_hint; int _kind, _hue; }
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _title = _hint = @"";
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitUpdatesFrequently;
    }
    return self;
}
- (void)say:(NSString *)title hint:(NSString *)hint answer:(int)kind hue:(int)hue {
    if ([title isEqualToString:_title] && [hint isEqualToString:_hint] && kind == _kind && hue == _hue) return;
    _title = [title copy];
    _hint = [hint copy];
    _kind = kind;
    _hue = hue;
    self.accessibilityLabel = [NSString stringWithFormat:@"%@. %@", [title stringByReplacingOccurrencesOfString:@" \u2192 " withString:@" to "], hint];
    [self setNeedsDisplay];
}
- (CGFloat)from { return !_kind ? 1 : self.bounds.size.height >= 38 ? 42 : 32; }  // a card has its sign before the words
- (CGFloat)room { return self.bounds.size.width - self.from - (_kind ? 8 : 1); }
- (BOOL)hintFits { return !self.bounds.size.height || (self.bounds.size.height >= 38 && [_hint sizeWithAttributes:@{NSFontAttributeName: AgarHand(15.5)}].width <= self.room); }
- (void)drawRect:(CGRect)rect {
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, x = self.from, room = self.room;
    BOOL two = h >= 38, hint = two && _hint.length && self.hintFits, lit = _kind == AGAR_CHANGED || _kind == AGAR_WAITS, bright = NO;
    if (!_kind) {
        AgarWriteIn(CGRectMake(x, 0, room, two ? h * .46 : h), _title, 0, AgarHand(24), YES, AgarColor(AgarTitle));
        if (hint) AgarWriteIn(CGRectMake(x, h * .5, room, h * .46), _hint, 0, AgarHand(17), NO, AgarColor(AgarInk));
        return;
    }
    CGFloat rim = _kind == AGAR_CANT ? 3 : 2;
    UIBezierPath *card = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(CGRectMake(0, 0, w, h), rim / 2, rim / 2) cornerRadius:9];
    [lit ? ScreenColor(AGAR_COLOR(_hue, 3), &bright) : AgarColor(AgarPlate) setFill];
    [card fill];
    card.lineWidth = rim;
    [lit ? ScreenColor(AGAR_COLOR(_hue, 6), NULL) : AgarColor(_kind == AGAR_CANT ? AgarAlarm : AgarBorder) setStroke];
    [card stroke];
    UIColor *ink = lit ? bright ? UIColor.blackColor : UIColor.whiteColor : AgarColor(AgarInk);
    DrawSign(_kind, CGPointMake(x / 2 + 1, h / 2), two ? 11 : 9, _kind == AGAR_CANT ? AgarColor(AgarAlarm) : ink);
    AgarWriteIn(CGRectMake(x, hint ? 3 : 0, room, hint ? h * .46 : h), _title, 0, AgarHand(two ? 22 : 21), YES, ink);
    if (hint) AgarWriteIn(CGRectMake(x, h * .5, room, h * .42), _hint, 0, AgarHand(16), NO, ink);
}
@end

#pragma mark Lines and letters

@implementation AgarEdge { NSArray<AgarOrnament *> *_lines; }  // above, below, left, right
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        NSMutableArray *lines = [NSMutableArray array];
        for (int i = 0; i < 4; i++) {
            [lines addObject:[AgarOrnament with:^(CGRect r) {
                CGPoint a = CGPointMake(CGRectGetMinX(r) + 2, CGRectGetMinY(r) + 2), b = i < 2 ? CGPointMake(CGRectGetMaxX(r) - 2, a.y) : CGPointMake(a.x, CGRectGetMaxY(r) - 2);
                AgarDrawLine(a, b, 2.4, AgarColor(AgarInk));
            }]];
            [self addSubview:lines[(NSUInteger)i]];
        }
        _lines = lines;
        self.userInteractionEnabled = NO;
    }
    return self;
}
- (void)around:(CGRect)box {
    const CGFloat off = 5, past = 5;  // they run a little past the corners
    CGFloat x = box.origin.x - off, y = box.origin.y - off, wide = box.size.width + 2 * off, high = box.size.height + 2 * off;
    _lines[0].frame = CGRectMake(x - past, y, wide + 2 * past, 4);
    _lines[1].frame = CGRectMake(x - past, y + high - 4, wide + 2 * past, 4);
    _lines[2].frame = CGRectMake(x, y - past, 4, high + 2 * past);
    _lines[3].frame = CGRectMake(x + wide - 4, y - past, 4, high + 2 * past);
}
@end

@implementation AgarBold
- (void)drawTextInRect:(CGRect)rect {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextSetLineWidth(c, self.font.pointSize * .035);
    CGContextSetLineJoin(c, kCGLineJoinRound);
    CGContextSetTextDrawingMode(c, kCGTextFillStroke);
    [self.textColor setStroke];
    [super drawTextInRect:rect];
}
@end
