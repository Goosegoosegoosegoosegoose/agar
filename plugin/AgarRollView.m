#import "AgarRollView.h"
#import "../core/biblion.h"
#import "AgarControls.h"
#import "AgarTheme.h"
#import "AgarViews.h"

@implementation AgarRollView {
    agar_biblion *_big;
    agar_song *_song;
    agar_mark *_shapes, *_next;
    int _count;
    __weak UITouch *_fingers[2];
    UIView *_playhead;
    AgarEdge *_edge;
    CADisplayLink *_gliding;
}
@synthesize unit = _unit;

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _big = malloc(sizeof *_big);
        _song = calloc(1, sizeof *_song);
        _shapes = calloc(AGAR_SHAPES, sizeof *_shapes);
        _next = calloc(AGAR_SHAPES, sizeof *_next);
        agar_biblion_init(_big);
        self.multipleTouchEnabled = YES;
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityLabel = @"Biblion, the piano roll";
        self.accessibilityTraits = UIAccessibilityTraitAllowsDirectInteraction;
        _playhead = [UIView new];
        _playhead.backgroundColor = UIColor.whiteColor;
        _playhead.userInteractionEnabled = NO;
        _playhead.hidden = YES;
        [self addSubview:_playhead];
        _edge = [AgarEdge new];
        [self addSubview:_edge];
    }
    return self;
}

- (void)dealloc {
    free(_big);
    free(_song);
    free(_shapes);
    free(_next);
}

- (NSString *)tabTitle { return @"Biblion"; }

- (void)setUnit:(AgarAudioUnit *)unit {
    _unit = unit;
    agar_biblion_init(_big);
}

#pragma mark Showing

- (void)show:(const agar_song *)song cells:(const agar_cell *)cells { [self show:song]; }

- (void)show:(const agar_song *)song {
    if (!self.unit) return;
    agar_core *core = &self.unit.state->core;
    double now = CACurrentMediaTime();
    agar_biblion_wait(_big, core, now);
    agar_biblion_show(_big, core, song, self.bounds.size.width, self.bounds.size.height, now);
    int count = agar_biblion_shapes(_big, core, _next);
    if (count != _count || memcmp(_next, _shapes, (size_t)count * sizeof *_next)) {
        agar_mark *old = _shapes;
        _shapes = _next;
        _next = old;
        _count = count;
        if (count) [_edge around:CGRectMake(_shapes[0].x, _shapes[0].y, _shapes[0].w, _shapes[0].h)];
        [self setNeedsDisplay];
    }
    double top = 0, bottom = 0, x = agar_biblion_playhead(_big, core, &top, &bottom);
    _playhead.hidden = x < 0;
    if (x >= 0) _playhead.frame = CGRectMake(x - 1.5, top, 3, bottom - top);
    [self glide:_big->mode == 0 && (_big->speed_x != 0 || _big->speed_y != 0)];
}

- (void)refresh {
    if (!self.unit) return;
    agar_read(&self.unit.state->core, _song);
    [self show:_song];
}

- (void)glide:(BOOL)on {  // smoother than 30 times a second while it scrolls on
    if (on == (_gliding != nil)) return;
    [_gliding invalidate];
    _gliding = nil;
    if (!on) return;
    _gliding = [CADisplayLink displayLinkWithTarget:self selector:@selector(refresh)];
    [_gliding addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)willMoveToWindow:(UIWindow *)window {
    [super willMoveToWindow:window];
    if (!window) [self glide:NO];
}

static UIColor *Paint(uint32_t c) {
    return [UIColor colorWithRed:(c >> 24) / 255. green:(c >> 16 & 255) / 255. blue:(c >> 8 & 255) / 255. alpha:(c & 255) / 255.];
}

- (void)drawRect:(CGRect)rect {
    for (int i = 0; i < _count; i++) {
        const agar_mark *s = &_shapes[i];
        CGRect box = CGRectMake(s->x, s->y, s->w, s->h);
        if (!CGRectIntersectsRect(box, rect)) continue;
        if (s->button) {
            NSString *text = @(s->text);
            BOOL sign = s->text[1] == 0;  // - and +
            AgarDrawBox(box, text.hash, AgarColor(s->button == 2 ? AgarChosen : AgarPlate), AgarColor(AgarInk));
            AgarWriteIn(CGRectInset(box, 7, 0), text, .5, sign ? AgarHand(26) : AgarGreek(16), sign || AgarOwnFont(), AgarColor(s->button == 2 ? AgarOnChosen : AgarInk));
            continue;
        }
        if (s->round > 0 || s->line > 0) {
            UIBezierPath *path = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(box, s->line / 2, s->line / 2) cornerRadius:s->round];
            if (s->fill & 255) { [Paint(s->fill) setFill]; [path fill]; }
            if (s->line > 0) { path.lineWidth = s->line; [Paint(s->edge) setStroke]; [path stroke]; }
        } else if (s->fill & 255) {
            [Paint(s->fill) setFill];
            UIRectFillUsingBlendMode(box, kCGBlendModeNormal);
        }
        if (s->text[0]) DrawText(@(s->text), CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box)), s->w - 3, s->size, UIFontWeightSemibold, Paint(s->ink));
    }
}

- (CGPoint)placeOfStep:(int)step pitch:(int)pitch {
    double x = 0, y = 0;
    agar_biblion_place(_big, step, pitch, &x, &y);
    return CGPointMake(x, y);
}

#pragma mark Touching

- (void)finger:(int)finger phase:(int)phase at:(CGPoint)place {
    if (!self.unit) return;
    if (phase == AGAR_FINGER_DOWN) [self refresh];  // it has to land on what is there now
    agar_biblion_finger(_big, &self.unit.state->core, phase, finger, place.x, place.y, CACurrentMediaTime());
    [self refresh];
}

- (void)touches:(NSSet<UITouch *> *)touches phase:(int)phase {
    for (UITouch *t in touches) {
        int finger = -1;
        for (int i = 1; i >= 0; i--) if (phase == AGAR_FINGER_DOWN ? _fingers[i] == nil : _fingers[i] == t) finger = i;
        if (finger < 0) continue;  // a third one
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
