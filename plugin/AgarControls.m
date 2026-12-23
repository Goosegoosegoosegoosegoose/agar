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

@implementation AgarWords { NSString *_title, *_hint; }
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
- (void)say:(NSString *)title hint:(NSString *)hint {
    if ([title isEqualToString:_title] && [hint isEqualToString:_hint]) return;
    _title = [title copy];
    _hint = [hint copy];
    self.accessibilityLabel = [NSString stringWithFormat:@"%@. %@", title, hint];
    [self setNeedsDisplay];
}
- (BOOL)hintFits { return !self.bounds.size.height || (self.bounds.size.height >= 38 && [_hint sizeWithAttributes:@{NSFontAttributeName: AgarHand(15.5)}].width <= self.bounds.size.width - 2); }
- (void)drawRect:(CGRect)rect {
    CGRect r = CGRectInset(self.bounds, 1, 0);
    BOOL two = r.size.height >= 38;
    AgarWriteIn(CGRectMake(1, 0, r.size.width, two ? r.size.height * .46 : r.size.height), _title, 0, AgarHand(24), YES, AgarColor(AgarTitle));
    if (two && self.hintFits) AgarWriteIn(CGRectMake(1, r.size.height * .5, r.size.width, r.size.height * .46), _hint, 0, AgarHand(17), NO, AgarColor(AgarInk));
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
