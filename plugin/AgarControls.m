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

#pragma mark Buttons and tabs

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

@implementation AgarTabs { UIStackView *_row; }
- (instancetype)initWithItems:(NSArray<NSString *> *)items {
    if ((self = [super initWithFrame:CGRectZero])) {
        _row = [UIStackView new];
        _row.distribution = UIStackViewDistributionFillEqually;
        _row.spacing = 4;
        _selectedSegmentIndex = -1;
        for (NSString *title in items) {
            AgarButton *b = [AgarButton with:title];
            [b addTarget:self action:@selector(pick:) forControlEvents:UIControlEventTouchUpInside];
            [_row addArrangedSubview:b];
        }
        [self addSubview:_row];
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    _row.frame = self.bounds;
}
- (CGSize)intrinsicContentSize {
    CGFloat wide = 0;
    for (UIView *b in _row.arrangedSubviews) wide = MAX(wide, b.intrinsicContentSize.width);
    return CGSizeMake((wide + _row.spacing) * _row.arrangedSubviews.count - _row.spacing, 34);
}
- (void)setSelectedSegmentIndex:(NSInteger)index {
    _selectedSegmentIndex = index;
    [_row.arrangedSubviews enumerateObjectsUsingBlock:^(UIView *b, NSUInteger i, BOOL *stop) { ((AgarButton *)b).selected = (NSInteger)i == index; }];
}
- (void)refont {
    for (UIView *b in _row.arrangedSubviews) {
        [b invalidateIntrinsicContentSize];
        [b setNeedsDisplay];
    }
    [self invalidateIntrinsicContentSize];
}
- (void)pick:(AgarButton *)button {
    self.selectedSegmentIndex = (NSInteger)[_row.arrangedSubviews indexOfObject:button];
    [self sendActionsForControlEvents:UIControlEventValueChanged];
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

#pragma mark A slider

@implementation AgarSlider { CGFloat _from; float _was; }
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _maximumValue = 1;
        _color = AgarColor(AgarClay);
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitAdjustable;
    }
    return self;
}
- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, 34); }
- (void)setValue:(float)value {
    value = MIN(MAX(value, _minimumValue), _maximumValue);
    if (value == _value) return;
    _value = value;
    [self setNeedsDisplay];
}
- (void)setMinimumValue:(float)low {
    if (low == _minimumValue) return;
    _minimumValue = low;
    [self setNeedsDisplay];
}
- (void)setMaximumValue:(float)high {
    if (high == _maximumValue) return;
    _maximumValue = high;
    [self setNeedsDisplay];
}
static const CGFloat kThumb = 17;  // room for half a thumb at both ends
- (CGFloat)place:(float)value {
    float all = _maximumValue - _minimumValue;
    return kThumb + (self.bounds.size.width - 2 * kThumb) * (all > 0 ? (value - _minimumValue) / all : 0);
}
- (void)drawRect:(CGRect)rect {
    CGFloat y = CGRectGetMidY(self.bounds), zero = [self place:MIN(MAX(0, _minimumValue), _maximumValue)], at = [self place:_value];
    if (_minimumValue >= 0) zero = 4;
    AgarDrawLine(CGPointMake(4, y), CGPointMake(self.bounds.size.width - 4, y), 2, AgarColor(AgarSoft));
    for (int i = 0; i < 2; i++) {
        CGFloat x = i ? self.bounds.size.width - 4 : 4;
        AgarDrawLine(CGPointMake(x, y - 5), CGPointMake(x, y + 5), 2, AgarColor(AgarSoft));
    }
    if (_minimumValue < 0) AgarDrawLine(CGPointMake(zero, y - 8), CGPointMake(zero, y + 8), 2, AgarColor(AgarSoft));
    if (fabs(at - zero) > 1) AgarDrawLine(CGPointMake(zero, y), CGPointMake(at, y), 6, _color);
    AgarDrawBlob(CGPointMake(at, y), 12, _color, AgarColor(AgarInk));
}
- (BOOL)beginTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event {
    _from = [touch locationInView:self].x;
    _was = _value;
    return YES;
}
- (BOOL)continueTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event {
    CGFloat way = MAX(self.bounds.size.width - 2 * kThumb, 1);
    self.value = _was + (float)(([touch locationInView:self].x - _from) / way) * (_maximumValue - _minimumValue);
    [self sendActionsForControlEvents:UIControlEventValueChanged];
    return YES;
}
- (void)step:(float)by {
    [self sendActionsForControlEvents:UIControlEventTouchDown];
    self.value += by;
    [self sendActionsForControlEvents:UIControlEventValueChanged];
    [self sendActionsForControlEvents:UIControlEventTouchUpInside];
}
- (void)accessibilityIncrement { [self step:1]; }
- (void)accessibilityDecrement { [self step:-1]; }
@end

#pragma mark Around the grid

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

@implementation AgarTablet {
    UIView *_grid;
    AgarEdge *_edge;
    NSArray<AgarOrnament *> *_bands;  // above, below, left, right
}
- (instancetype)initWithGrid:(UIView *)grid {
    if ((self = [super initWithFrame:CGRectZero])) {
        _grid = grid;
        NSMutableArray *bands = [NSMutableArray array];
        for (int i = 0; i < 4; i++) {
            [bands addObject:[AgarOrnament with:^(CGRect r) { AgarDrawMeander(r); }]];
            [self addSubview:bands[(NSUInteger)i]];
        }
        _bands = bands;
        _edge = [AgarEdge new];
        [self addSubview:_edge];
        [self addSubview:grid];
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, side = MIN((w - 12) / 16, (h - 12) / 8.2);
    CGFloat wide = side * 16 + 12, high = side * 8.2 + 12, x = (w - wide) / 2, y = (h - high) / 2;  // the keys stay where they would be without a frame
    _grid.frame = CGRectMake(x, y, wide, high);
    const CGFloat off = 5;  // of the edge
    [_edge around:_grid.frame];
    CGFloat lying = MIN(y - off - 6, 15), standing = MIN(x - off - 6, 15);
    _bands[0].hidden = _bands[1].hidden = lying < 10;
    _bands[2].hidden = _bands[3].hidden = standing < 10;
    _bands[0].frame = CGRectMake(x, (y - off - lying) / 2, wide, lying);
    _bands[1].frame = CGRectMake(x, h - (y - off + lying) / 2, wide, lying);
    _bands[2].frame = CGRectMake((x - off - standing) / 2, y, standing, high);
    _bands[3].frame = CGRectMake(w - (x - off + standing) / 2, y, standing, high);
}
@end
