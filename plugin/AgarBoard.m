#import "AgarBoard.h"
#import "AgarRollView.h"
#import "AgarTheme.h"

@implementation AgarBoard {
    agar_window *_window;
    agar_picture *_shown, *_next;
    AgarRollView *_roll;
    __weak UITouch *_fingers[AGAR_WINDOW_FINGERS];
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _window = calloc(1, sizeof *_window);
        _shown = calloc(1, sizeof *_shown);
        _next = calloc(1, sizeof *_next);
        _roll = [AgarRollView new];
        _roll.hidden = YES;
        agar_window_init(_window, _roll.big);
        [self addSubview:_roll];
        self.multipleTouchEnabled = YES;
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = NO;
        self.accessibilityTraits = UIAccessibilityTraitAllowsDirectInteraction;
        self.accessibilityLabel = @"Petri's keys and pages";
    }
    return self;
}

- (void)dealloc {
    free(_window);
    free(_shown);
    free(_next);
}

- (UIView *)roll { return _roll; }
- (agar_window *)window_ { return _window; }

- (void)setUnit:(AgarAudioUnit *)unit {
    _unit = unit;
    _roll.unit = unit;
}

- (void)setLessons:(UIView *)lessons {
    _lessons = lessons;
    lessons.hidden = YES;
    [self addSubview:lessons];
}

- (void)show:(const agar_song *)song cells:(const agar_cell *)cells {
    if (!self.unit) return;
    agar_core *core = &self.unit.state->core;
    double room[4];
    agar_window_show(_window, core, song, cells, self.bounds.size.width, self.bounds.size.height, CACurrentMediaTime());
    agar_window_room(_window, room);
    BOOL roll = _window->page == PAGE_ROLL, lessons = _window->page == PAGE_LEARN;
    if (_roll.hidden == roll) _roll.hidden = !roll;
    if (_lessons.hidden == lessons) _lessons.hidden = !lessons;
    UIView *over = roll ? _roll : lessons ? _lessons : nil;
    CGRect place = CGRectMake(room[0], room[1], room[2], room[3]);
    if (over && !CGRectEqualToRect(over.frame, place)) over.frame = place;
    if (roll) [_roll show:song];
    _next->count = _next->points = 0;
    agar_window_draw(_window, core, _next);
    if (_next->count == _shown->count && _next->points == _shown->points && !memcmp(_next->ink, _shown->ink, (size_t)_next->count * sizeof *_next->ink)
        && !memcmp(_next->point, _shown->point, (size_t)_next->points * sizeof *_next->point)) return;
    agar_picture *old = _shown;
    _shown = _next;
    _next = old;
    [self setNeedsDisplay];
}

#pragma mark Drawing

static UIColor *Paint(uint32_t c) {
    if (!(c & 255)) return AgarColor((AgarPaint)((c >> 8) - 1));
    return [UIColor colorWithRed:(c >> 24) / 255. green:(c >> 16 & 255) / 255. blue:(c >> 8 & 255) / 255. alpha:(c & 255) / 255.];
}

static void Write(const agar_ink *q) {
    CGRect room = CGRectMake(q->x, q->y, q->w, q->h);
    NSString *text = @(q->text);
    UIColor *ink = Paint(q->ink);
    if (q->font == FONT_KEYS) { DrawText(text, CGPointMake(CGRectGetMidX(room), CGRectGetMidY(room)), room.size.width, q->size, UIFontWeightSemibold, ink); return; }
    if (q->lines) {
        BOOL greek = q->font == FONT_GREEK;
        AgarWriteIn(room, text, q->align / 2., greek ? AgarGreek(q->size) : AgarHand(q->size), greek ? AgarOwnFont() != nil : q->font == FONT_BOLD, ink);
        return;
    }
    NSMutableParagraphStyle *lines = [NSMutableParagraphStyle new];
    lines.lineHeightMultiple = .84;
    lines.alignment = q->align ? NSTextAlignmentCenter : NSTextAlignmentLeft;
    NSDictionary *look = @{NSFontAttributeName: AgarHand(q->size), NSForegroundColorAttributeName: ink, NSParagraphStyleAttributeName: lines};
    CGFloat high = [text boundingRectWithSize:CGSizeMake(room.size.width, 1000) options:NSStringDrawingUsesLineFragmentOrigin attributes:look context:nil].size.height;
    [text drawInRect:CGRectMake(room.origin.x, room.origin.y + MAX(0, (room.size.height - high) / 2), room.size.width, MAX(room.size.height, high)) withAttributes:look];
}

- (void)drawRect:(CGRect)rect {
    for (int i = 0; i < _shown->count; i++) {
        const agar_ink *q = &_shown->ink[i];
        UIBezierPath *path = nil;
        if (q->kind == INK_PAPER) {
            AgarDrawBox(CGRectMake(q->x, q->y, q->w, q->h), (NSUInteger)i, Paint(q->fill), Paint(q->edge));
        } else if (q->kind == INK_BOX && (q->fill || q->line > 0)) {
            path = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(CGRectMake(q->x, q->y, q->w, q->h), q->line / 2, q->line / 2) cornerRadius:MIN(q->round, MIN(q->w, q->h) / 2 - q->line / 2)];
        } else if (q->kind == INK_LINE) {
            path = [UIBezierPath bezierPath];
            [path moveToPoint:CGPointMake(q->x, q->y)];
            [path addLineToPoint:CGPointMake(q->w, q->h)];
        } else if (q->kind == INK_ARC) {
            path = [UIBezierPath bezierPathWithArcCenter:CGPointMake(q->x, q->y) radius:MAX(q->w, 1) startAngle:q->from - M_PI_2 endAngle:q->to - M_PI_2 clockwise:YES];
        } else if (q->kind == INK_SHAPE && q->points > 1) {
            path = [UIBezierPath bezierPath];
            for (int k = 0; k < q->points; k++) {
                CGPoint p = CGPointMake(_shown->point[q->first + k][0], _shown->point[q->first + k][1]);
                if (k) [path addLineToPoint:p]; else [path moveToPoint:p];
            }
            [path closePath];
        }
        if (path && q->fill) { [Paint(q->fill) setFill]; [path fill]; }
        if (path && q->line > 0 && q->edge) {
            path.lineWidth = q->line;
            path.lineCapStyle = kCGLineCapRound;
            path.lineJoinStyle = kCGLineJoinRound;
            [Paint(q->edge) setStroke];
            [path stroke];
        }
        if (q->text[0]) Write(q);
    }
}

#pragma mark Touching

- (void)finger:(int)finger phase:(int)phase at:(CGPoint)p {
    if (self.unit) agar_window_finger(_window, &self.unit.state->core, phase, finger, p.x, p.y, CACurrentMediaTime());
}

- (void)touches:(NSSet<UITouch *> *)touches phase:(int)phase {
    for (UITouch *t in touches) {
        int finger = -1;
        for (int i = AGAR_WINDOW_FINGERS - 1; i >= 0; i--) if (phase == AGAR_FINGER_DOWN ? _fingers[i] == nil : _fingers[i] == t) finger = i;
        if (finger < 0) continue;
        if (phase == AGAR_FINGER_DOWN) _fingers[finger] = t;
        [self finger:finger phase:phase at:[t locationInView:self]];
        if (phase == AGAR_FINGER_UP || phase == AGAR_FINGER_CANCEL) _fingers[finger] = nil;
    }
}
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touches:touches phase:AGAR_FINGER_DOWN]; }
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touches:touches phase:AGAR_FINGER_MOVE]; }
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touches:touches phase:AGAR_FINGER_UP]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { [self touches:touches phase:AGAR_FINGER_CANCEL]; }
@end
