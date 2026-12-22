#import "AgarLearnView.h"
#import "AgarViews.h"

static UIColor *Hue(int hue, int level) { return ScreenColor(AGAR_COLOR(hue, level), NULL); }
static UIColor *Gray(CGFloat white) { return [UIColor colorWithWhite:white alpha:1]; }

static UILabel *Words(CGFloat size, UIFontWeight weight, UIColor *color) {
    UILabel *l = [UILabel new];
    l.font = [UIFont systemFontOfSize:size weight:weight];
    l.textColor = color;
    l.numberOfLines = 0;
    return l;
}
static CGFloat HeightOf(UILabel *l, CGFloat width) { return l.text.length ? ceil([l sizeThatFits:CGSizeMake(width, CGFLOAT_MAX)].height) : 0; }

// A key one can press: a filled box with a word.
static UIButton *Key(NSString *title, id target, SEL action) {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom];
    [b setTitle:title forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:17 weight:UIFontWeightSemibold];
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.titleLabel.minimumScaleFactor = .75;
    b.layer.cornerRadius = 10;
    [b addTarget:target action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}
static void Paint(UIButton *b, int hue, int level) {
    BOOL bright;
    b.backgroundColor = ScreenColor(AGAR_COLOR(hue, level), &bright);
    [b setTitleColor:bright ? UIColor.blackColor : UIColor.whiteColor forState:UIControlStateNormal];
}

#pragma mark The part of the grid that an example uses, big enough to read

@interface AgarShape : UIView
@property (nonatomic) int top, left, rows, columns;
- (void)show:(const agar_cell *)cells;
@end

@implementation AgarShape { agar_cell _cells[LEARN_KEYS]; }

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = Gray(.07);
        self.layer.cornerRadius = 10;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
        self.accessibilityLabel = @"The example on the grid";
    }
    return self;
}

- (void)show:(const agar_cell *)cells {
    if (!memcmp(cells, _cells, sizeof _cells)) return;
    memcpy(_cells, cells, sizeof _cells);
    [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
    if (!self.rows || !self.columns) return;
    CGFloat s = MIN((self.bounds.size.width - 10) / self.columns, (self.bounds.size.height - 10) / self.rows);
    CGFloat x0 = (self.bounds.size.width - s * self.columns) / 2, y0 = (self.bounds.size.height - s * self.rows) / 2;
    for (int r = 0; r < self.rows; r++) for (int x = 0; x < self.columns; x++) {
        const agar_cell *cell = &_cells[(self.top + r) * 16 + self.left + x];
        BOOL bright, two = cell->color && cell->under[0];
        CGRect box = CGRectInset(CGRectMake(x0 + x * s, y0 + r * s, s, s), 1.5, 1.5);
        [ScreenColor(cell->color, &bright) setFill];
        [[UIBezierPath bezierPathWithRoundedRect:box cornerRadius:s * .13] fill];
        CGPoint middle = CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box));
        UIColor *ink = bright ? UIColor.blackColor : [UIColor colorWithWhite:1 alpha:cell->color ? 1 : .4];
        if (cell->label[0]) DrawText(@(cell->label), CGPointMake(middle.x, middle.y - (two ? s * .13 : 0)), s - 6, MIN(s * .38, 22), UIFontWeightSemibold, ink);
        if (two) DrawText(@(cell->under), CGPointMake(middle.x, middle.y + s * .23), s - 6, MIN(s * .3, 17), UIFontWeightMedium, ink);
        if (!cell->finger || s < 50) continue;
        CGFloat d = s * .17;
        CGPoint at = CGPointMake(CGRectGetMinX(box) + d + 1, CGRectGetMinY(box) + d + 1);
        [UIColor.whiteColor setFill];
        [[UIBezierPath bezierPathWithArcCenter:at radius:d startAngle:0 endAngle:2 * M_PI clockwise:YES] fill];
        DrawText([NSString stringWithFormat:@"%d", cell->finger], at, d * 2, d * 1.6, UIFontWeightBold, UIColor.blackColor);
    }
}
@end

#pragma mark Follow the chords: what sounds, what comes next, and the whole row

@interface AgarChords : UIView
- (void)show:(const agar_song *)song beats:(int)left;
@end

@implementation AgarChords {
    agar_chord _all[16];
    int _count, _now, _left;
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = UIColor.clearColor;
        self.contentMode = UIViewContentModeRedraw;
        self.isAccessibilityElement = YES;
    }
    return self;
}

- (void)show:(const agar_song *)song beats:(int)left {
    agar_chord all[16];
    memset(all, 0, sizeof all);
    agar_home_key key = agar_key_of(song, song->learn.track);
    int count = agar_read_chords(key, agar_chords_to_follow(key, song->learn.kind), all, 16);
    if (count == _count && left == _left && song->learn.now == _now && !memcmp(all, _all, sizeof all)) return;
    memcpy(_all, all, sizeof all);
    _count = count;
    _now = song->learn.now;
    _left = left;
    if (_count) self.accessibilityLabel = [NSString stringWithFormat:@"Now %s, next %s", _all[MAX(_now, 0)].name, _all[(_now + 1) % _count].name];
    [self setNeedsDisplay];
}

- (void)tiles:(const agar_chord *)c at:(CGPoint)at size:(CGFloat)s {
    static NSString *const JOBS[4] = {@"root", @"3rd", @"5th", @"7th"};
    for (int i = 0; i < c->count; i++) {
        BOOL bright;
        char name[5];
        int pc = agar_pitch_class(c->note[i]);
        agar_spell(c->note[i], name);
        CGRect box = CGRectMake(at.x + i * (s + 6), at.y, s, s);
        [ScreenColor((uint8_t)(pc ? agar_job_color(c->job[i]) : AGAR_COLOR(1, 6)), &bright) setFill];
        [[UIBezierPath bezierPathWithRoundedRect:box cornerRadius:8] fill];
        UIColor *ink = bright ? UIColor.blackColor : UIColor.whiteColor;
        DrawText(@(name), CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box) - s * .14), s - 6, s * .38, UIFontWeightBold, ink);
        DrawText(JOBS[c->job[i] & 3], CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box) + s * .26), s - 6, MAX(s * .26, 14), UIFontWeightMedium, ink);
    }
}

- (void)drawRect:(CGRect)rect {
    if (!_count) return;
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, row = MIN(h * .2, 44), top = h - row * (_count > 8 ? 3 : 1) - (_count > 8 ? 16 : 8);
    const agar_chord *now = &_all[MAX(_now, 0) % _count], *next = &_all[(_now + 1) % _count];
    CGFloat side = w * .66, tile = MIN(MIN(side * .56 / MAX(now->count, 3) - 6, top * .42), 76), big = MIN(top * .46, 70);
    DrawText(@(now->name), CGPointMake(side * .21, top * .3), side * .4, big, UIFontWeightBold, UIColor.whiteColor);
    DrawText(@(now->numeral), CGPointMake(side * .21, top * .74), side * .4, MAX(big * .42, 18), UIFontWeightMedium, Gray(.8));
    [self tiles:now at:CGPointMake(side * .43, (top - tile) / 2) size:tile];
    if (_count > 1) {
        DrawText(@"Next", CGPointMake(side + (w - side) * .5, top * .14), w - side, 18, UIFontWeightMedium, Gray(.8));
        DrawText(@(next->name), CGPointMake(side + (w - side) * .5, top * .45), w - side - 8, big * .74, UIFontWeightBold, UIColor.whiteColor);
        for (int i = 0; i < 8; i++) {  // the beats that are left
            CGFloat gap = MIN((w - side) / 9, 20);
            [(i < _left ? (_left == 1 ? UIColor.whiteColor : Hue(14, 6)) : Gray(.2)) setFill];
            [[UIBezierPath bezierPathWithArcCenter:CGPointMake(side + (w - side) * .5 + (i - 3.5) * gap, top * .84) radius:gap * .34 startAngle:0 endAngle:2 * M_PI clockwise:YES] fill];
        }
    }
    int across = _count > 8 ? 4 : _count;
    CGFloat wide = MIN(w / across, 150);
    for (int i = 0; i < _count; i++) {
        CGRect box = CGRectInset(CGRectMake(i % across * wide, top + 8 + i / across * (row + 4), wide, row), 2, 0);
        [(i == _now ? Hue(14, 6) : Gray(.2)) setFill];
        [[UIBezierPath bezierPathWithRoundedRect:box cornerRadius:7] fill];
        DrawText(@(_all[i].name), CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box)), wide - 10, 18, UIFontWeightSemibold, UIColor.whiteColor);
    }
}
@end

#pragma mark One example: its words and a Show me key

@interface AgarExample : UIControl
@property (nonatomic, readonly) UILabel *name, *words, *button;
- (CGFloat)heightFor:(CGFloat)width;
- (void)open:(BOOL)open playing:(BOOL)playing hue:(int)hue;
@end

@implementation AgarExample

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _name = Words(20, UIFontWeightBold, UIColor.whiteColor);
        _words = Words(18, UIFontWeightRegular, Gray(.92));
        _button = Words(17, UIFontWeightSemibold, UIColor.whiteColor);
        _button.text = @"Show me";
        _button.textAlignment = NSTextAlignmentCenter;
        _button.layer.cornerRadius = 10;
        _button.layer.masksToBounds = YES;
        for (UILabel *l in @[ _name, _words, _button ]) [self addSubview:l];
        self.backgroundColor = Gray(.17);
        self.layer.cornerRadius = 12;
        self.isAccessibilityElement = YES;
        self.accessibilityTraits = UIAccessibilityTraitButton;
    }
    return self;
}

- (CGFloat)heightFor:(CGFloat)width {
    CGFloat words = width - 24 - 116;
    return MAX(HeightOf(_name, words) + 4 + HeightOf(_words, words), 48) + 20;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, words = w - 24 - 116, y = HeightOf(_name, words);
    _name.frame = CGRectMake(12, 10, words, y);
    _words.frame = CGRectMake(12, 14 + y, words, HeightOf(_words, words));
    _button.frame = CGRectMake(w - 112, (self.bounds.size.height - 48) / 2, 100, 48);
}

- (void)open:(BOOL)open playing:(BOOL)playing hue:(int)hue {
    BOOL bright;
    self.layer.borderWidth = open ? 3 : 0;
    self.layer.borderColor = Hue(hue, 7).CGColor;
    _button.backgroundColor = ScreenColor(AGAR_COLOR(hue, playing ? 7 : 4), &bright);
    _button.textColor = bright ? UIColor.blackColor : UIColor.whiteColor;
}
@end

#pragma mark A line of the list

@interface AgarRow : UITableViewCell
@property (nonatomic, readonly) UILabel *words;
@property (nonatomic, readonly) UIView *bar;
@property (nonatomic) CGFloat indent;
@end

@implementation AgarRow

- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)name {
    if ((self = [super initWithStyle:style reuseIdentifier:name])) {
        _words = Words(18, UIFontWeightRegular, UIColor.whiteColor);
        _words.numberOfLines = 1;
        _words.adjustsFontSizeToFitWidth = YES;
        _words.minimumScaleFactor = .8;
        _bar = [UIView new];
        _bar.layer.cornerRadius = 3;
        [self.contentView addSubview:_bar];
        [self.contentView addSubview:_words];
        self.backgroundColor = UIColor.clearColor;
        self.selectionStyle = UITableViewCellSelectionStyleNone;
    }
    return self;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.contentView.bounds.size.width, h = self.contentView.bounds.size.height;
    _bar.frame = CGRectMake(0, 4, 7, h - 8);
    _words.frame = CGRectMake(16 + self.indent, 0, w - 22 - self.indent, h);
}
@end

#pragma mark The pane

enum { ROW_GAME = 1000, ROW_CHAPTER = 2000 };  // a line of the list: these plus a number, or a page

@interface AgarLearnView () <UITableViewDataSource, UITableViewDelegate>
@end

@implementation AgarLearnView {
    agar_song _song;
    agar_learn _built;       // what the right side was made for
    int _builtKey;
    CGSize _builtSize;
    BOOL _brought;           // our tab came to the front by itself
    uint8_t _wasOpen;

    UITableView *_list;
    NSMutableArray<NSNumber *> *_rows;
    int _chapter;            // the one that is unfolded, -1 for none
    UIButton *_all;          // back to the list, where it has no room of its own
    UIScrollView *_right;
    UIView *_head;           // title and picture. They stay in sight while the examples scroll, if there is room
    UILabel *_title, *_key, *_text;
    AgarShape *_shape;
    AgarSteps *_steps;
    AgarCircle *_circle;
    AgarChords *_chords;
    NSMutableArray<AgarExample *> *_examples;
    NSMutableArray<UIButton *> *_kinds;
    UIButton *_onward, *_show, *_next, *_close;
    UILabel *_ask, *_tell, *_facts, *_weak;
}

@synthesize unit = _unit;
- (NSString *)tabTitle { return @"Learn"; }

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        _chapter = -1;
        _built.mode = 255;
        _rows = [NSMutableArray array];
        _examples = [NSMutableArray array];
        _kinds = [NSMutableArray array];
        _list = [[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
        _list.dataSource = self;
        _list.delegate = self;
        _list.rowHeight = 46;
        _list.separatorStyle = UITableViewCellSeparatorStyleNone;
        _list.backgroundColor = UIColor.clearColor;
        _right = [UIScrollView new];
        _head = [UIView new];
        _title = Words(27, UIFontWeightBold, UIColor.whiteColor);
        _key = Words(18, UIFontWeightSemibold, Gray(.85));
        _text = Words(20, UIFontWeightRegular, UIColor.whiteColor);
        _shape = [AgarShape new];
        _steps = [AgarSteps new];
        _circle = [AgarCircle new];
        _chords = [AgarChords new];
        _ask = Words(44, UIFontWeightBold, UIColor.whiteColor);
        _tell = Words(23, UIFontWeightMedium, UIColor.whiteColor);
        _facts = Words(19, UIFontWeightRegular, Gray(.88));
        _weak = Words(18, UIFontWeightRegular, Gray(.88));
        _all = Key(@"All pages and games", self, @selector(back));
        _onward = Key(@"", self, @selector(onward));
        _show = Key(@"Show me", self, @selector(showMe));
        _next = Key(@"Next", self, @selector(goOn));
        _close = Key(@"Close", self, @selector(back));
        for (UIButton *b in @[ _all, _close ]) Paint(b, 0, 2);
        for (UIButton *b in @[ _onward, _show, _next ]) Paint(b, 9, 4);
        for (UIView *v in @[ _title, _key, _shape, _steps ]) [_head addSubview:v];
        for (UIView *v in @[ _head, _text, _circle, _chords, _ask, _tell, _facts, _weak, _onward, _show, _next, _close ]) [_right addSubview:v];
        for (UIView *v in @[ _list, _right, _all ]) [self addSubview:v];
        [self listRows];
    }
    return self;
}

- (void)setUnit:(AgarAudioUnit *)unit {
    _unit = unit;
    _circle.unit = unit;
}

#pragma mark What the keys do

- (void)send:(int)command value:(int)value {
    _brought = NO;  // someone is working here, so the tab stays
    if (_unit) agar_do(&_unit.state->core.from_screen, command, value);
}
- (void)open:(int)mode item:(int)item { [self send:AGAR_DO_LEARN value:AGAR_OPEN(mode, item)]; }
- (void)back { [self open:LEARN_OFF item:0]; }
- (void)showMe { [self send:AGAR_DO_SHOW value:-1]; }
- (void)goOn { [self send:AGAR_DO_NEXT value:0]; }
- (void)onward { [self open:LEARN_PAGE item:(int)_onward.tag]; }
- (void)example:(AgarExample *)e { [self send:AGAR_DO_SHOW value:(int)e.tag]; }
- (void)kind:(UIButton *)b { [self open:_song.learn.mode item:(int)b.tag]; }

#pragma mark The list

- (void)listRows {
    [_rows removeAllObjects];
    for (int i = 0; i < AGAR_GAMES; i++) [_rows addObject:@(ROW_GAME + i)];
    for (int i = 0; i < agar_chapters(); i++) {
        const agar_chapter *c = agar_chapter_at(i);
        [_rows addObject:@(ROW_CHAPTER + i)];
        for (int p = 0; i == _chapter && p < c->count; p++) [_rows addObject:@(c->first + p)];
    }
    [_list reloadData];
}

- (NSInteger)tableView:(UITableView *)list numberOfRowsInSection:(NSInteger)section { return (NSInteger)_rows.count; }

- (UITableViewCell *)tableView:(UITableView *)list cellForRowAtIndexPath:(NSIndexPath *)path {
    AgarRow *cell = (AgarRow *)[list dequeueReusableCellWithIdentifier:@"row"] ?: [[AgarRow alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"row"];
    int row = _rows[(NSUInteger)path.row].intValue;
    const agar_learn *l = &_song.learn;
    BOOL game = row >= ROW_GAME && row < ROW_CHAPTER, chapter = row >= ROW_CHAPTER;
    BOOL here = game ? l->mode == LEARN_FADE + row - ROW_GAME : !chapter && l->mode == LEARN_PAGE && l->item == row;
    int hue = game ? agar_game_hue(LEARN_FADE + row - ROW_GAME) : agar_chapter_at(chapter ? row - ROW_CHAPTER : agar_page_chapter(row))->hue;
    NSString *text = game ? @(agar_game_name(LEARN_FADE + row - ROW_GAME)) : chapter ? @(agar_chapter_at(row - ROW_CHAPTER)->name) : @(agar_page_title(row));
    cell.words.text = chapter ? [text stringByAppendingString:row - ROW_CHAPTER == _chapter ? @"  \u25BE" : @"  \u25B8"] : text;
    cell.words.font = [UIFont systemFontOfSize:18 weight:game || chapter ? UIFontWeightSemibold : UIFontWeightRegular];
    cell.indent = game || chapter ? 0 : 14;
    cell.bar.backgroundColor = Hue(hue, game ? 7 : 5);
    cell.contentView.backgroundColor = here ? Gray(.34) : game ? Gray(.2) : UIColor.clearColor;
    cell.contentView.layer.cornerRadius = 8;
    [cell setNeedsLayout];
    return cell;
}

- (void)tableView:(UITableView *)list didSelectRowAtIndexPath:(NSIndexPath *)path {
    int row = _rows[(NSUInteger)path.row].intValue;
    if (row >= ROW_CHAPTER) {
        _chapter = _chapter == row - ROW_CHAPTER ? -1 : row - ROW_CHAPTER;
        [self listRows];
    } else if (row >= ROW_GAME) {
        int mode = LEARN_FADE + row - ROW_GAME;
        [self open:mode item:mode == LEARN_FIND ? 4 : mode == LEARN_FOLLOW ? 2 : 0];
    } else {
        [self open:LEARN_PAGE item:row];
    }
}

#pragma mark The right side

- (BOOL)opened { return _song.learn.mode > LEARN_LIST; }

// Which part of the grid the example needs, so that it doesn't jump while it plays.
- (void)crop {
    agar_example x;
    int top = 5, left = 15, bottom = 0, right = 0;
    if (!agar_page_example(&_song, _song.learn.item, _song.learn.example, &x)) return;
    if (x.kind == SHOWN_RHYTHM) {
        for (int i = 0; i < x.lanes; i++) right = MAX(right, x.lane[i].length - 1);
        top = x.lanes == 1 ? 2 : x.lanes < 4 && x.lanes == 2 ? 1 : 0;
        bottom = x.lanes == 1 ? 2 : x.lanes < 4 ? 2 * x.lanes - (x.lanes == 2 ? 1 : 2) : x.lanes - 1;
        left = 0;
    } else {
        for (int i = 0; i < x.count; i++) for (int k = 0; k < x.event[i].keys; k++) {
            int r = x.event[i].key[k] / 16, c = x.event[i].key[k] % 16;
            top = MIN(top, r);
            bottom = MAX(bottom, r);
            left = MIN(left, c);
            right = MAX(right, c);
        }
        while (right - left < 7) { if (left > 0) left--; if (right < 15 && right - left < 7) right++; }
        while (bottom - top < 2) { if (top > 0) top--; else bottom++; }
    }
    _shape.top = top;
    _shape.left = left;
    _shape.rows = bottom - top + 1;
    _shape.columns = right - left + 1;
    [_shape setNeedsDisplay];
}

- (void)rebuild {
    const agar_learn *l = &_song.learn;
    char title[48], text[400], kind[40];
    BOOL page = l->mode == LEARN_PAGE, samePage = page && _built.mode == LEARN_PAGE && _built.item == l->item;
    for (UIView *v in _examples) [v removeFromSuperview];
    for (UIView *v in _kinds) [v removeFromSuperview];
    [_examples removeAllObjects];
    [_kinds removeAllObjects];
    if (page) {
        agar_page_words(&_song, l->item, -1, title, text);
        _title.text = @(title);
        _text.text = @(text);
        for (int i = 0; i < agar_page_examples(&_song, l->item); i++) {
            AgarExample *e = [AgarExample new];
            agar_page_words(&_song, l->item, i, title, text);
            e.name.text = @(title);
            e.words.text = @(text);
            e.accessibilityLabel = [NSString stringWithFormat:@"%s. %s Show me", title, text];
            e.tag = i;
            [e addTarget:self action:@selector(example:) forControlEvents:UIControlEventTouchUpInside];
            [_examples addObject:e];
            [_right addSubview:e];
        }
        int next = (l->item + 1) % agar_pages();
        _onward.tag = next;
        [_onward setTitle:[NSString stringWithFormat:@"Next page: %s", agar_page_title(next)] forState:UIControlStateNormal];
        if (_chapter != agar_page_chapter(l->item)) _chapter = agar_page_chapter(l->item);
        [self crop];
    } else if (self.opened) {
        _title.text = @(agar_game_name(l->mode));
        _text.text = @(agar_game_about(l->mode));
        for (int i = 0; i < (l->mode == LEARN_FIND ? 5 : l->mode == LEARN_FOLLOW ? AGAR_KINDS : 0); i++) {
            UIButton *b = Key(@(agar_kind_name(&_song, l->mode, i, kind)), self, @selector(kind:));
            b.tag = i;
            Paint(b, i == l->kind ? agar_game_hue(l->mode) : 0, i == l->kind ? 6 : 2);
            [_kinds addObject:b];
            [_right addSubview:b];
        }
    } else {
        _title.text = @"Learn";
        _text.text = @"Pick a game or a page. On the grid: Keys, then Learn. Everything follows the key of the track you are on. Tap the circle for another one.";
    }
    [self listRows];
    if (!samePage) _right.contentOffset = CGPointZero;
}

- (void)findInList {
    const agar_learn *l = &_song.learn;
    NSUInteger here = [_rows indexOfObject:@(l->mode == LEARN_PAGE ? l->item : self.opened ? ROW_GAME + l->mode - LEARN_FADE : -1)];
    if (here == NSNotFound) return;
    [_list layoutIfNeeded];
    [_list scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:(NSInteger)here inSection:0] atScrollPosition:UITableViewScrollPositionNone animated:NO];
}

// One below the other. Texts first, so that nothing is cut off in any window.
- (void)place {
    const agar_learn *l = &_song.learn;
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, y = 0;
    BOOL wide = w >= 560, open = self.opened, page = l->mode == LEARN_PAGE, game = open && !page;
    CGFloat list = wide ? MAX(190, MIN(w * .3, 265)) : w;
    if (w < 60 || h < 60) return;
    _list.hidden = !wide && open;
    _all.hidden = wide || !open;
    _right.hidden = !wide && !open;
    _list.frame = CGRectMake(0, 0, list, h);
    _all.frame = CGRectMake(0, 0, w, 44);
    _right.frame = wide ? CGRectMake(list + 16, 0, w - list - 16, h) : CGRectMake(0, 52, w, h - 52);
    w = _right.frame.size.width - 2;
    h = _right.frame.size.height;

    for (UIView *v in @[ _shape, _onward ]) v.hidden = !page;
    for (UIView *v in @[ _ask, _tell, _facts ]) v.hidden = !game;
    _show.hidden = _next.hidden = _close.hidden = !game;
    _chords.hidden = l->mode != LEARN_FOLLOW;
    _circle.hidden = page ? agar_page_chapter(l->item) != 2 : open && l->mode != LEARN_FADE;
    _steps.hidden = YES;
    _title.font = [UIFont systemFontOfSize:game ? 20 : 27 weight:UIFontWeightBold];
    _title.textColor = game ? Hue(agar_game_hue(l->mode), 7) : UIColor.whiteColor;

    CGFloat key = MIN(ceil([_key sizeThatFits:CGSizeMake(w, 40)].width) + 2, w * .4), high = HeightOf(_title, w - key - 10);
    _title.frame = CGRectMake(0, 0, w - key - 10, high);
    _key.frame = CGRectMake(w - key, 0, key, MIN(high, 34));
    y = high + 8;

    if (page) {
        agar_example x;
        CGFloat most = MIN(h * (h < 400 ? .5 : .38), 60. * _shape.rows + 10), side = MIN((w - 10) / _shape.columns, (most - 10) / _shape.rows);
        _shape.frame = CGRectMake(0, y, w, MAX(side, 26) * _shape.rows + 10);
        y += _shape.frame.size.height + 8;
        if (agar_page_example(&_song, l->item, l->example, &x) && x.scale >= 0) {
            agar_lesson t;
            memset(&t, 0, sizeof t);
            agar_teach_scale(x.scale, x.root, 0xFFF, 0, &t);
            for (int i = 0; i < t.count; i++) if (x.note[t.note[i].pc][0]) snprintf(t.note[i].name, sizeof t.note[i].name, "%s", x.note[t.note[i].pc]);
            [_steps show:&t];
            _steps.hidden = NO;
            _steps.frame = CGRectMake(0, y, w, 50);
            y += 58;
        }
    }
    BOOL stays = page && h - y > 200;
    UIView *home = stays ? self : _right;
    if (_head.superview != home) [home addSubview:_head];
    _head.frame = CGRectMake(stays ? _right.frame.origin.x : 0, stays ? _right.frame.origin.y : 0, w, y);
    _head.hidden = _right.hidden;
    if (stays) {
        _right.frame = CGRectMake(_right.frame.origin.x, _right.frame.origin.y + y, _right.frame.size.width, h - y);
        h -= y;
        y = 0;
    }

    if (page) {
        high = HeightOf(_text, w);
        _text.frame = CGRectMake(0, y, w, high);
        y += high + 10;
        for (AgarExample *e in _examples) {
            high = [e heightFor:w];
            e.frame = CGRectMake(0, y, w, high);
            y += high + 8;
        }
        _onward.frame = CGRectMake(0, y + 4, w, 50);
        y += 62;
        if (!_circle.hidden) { _circle.frame = CGRectMake((w - MIN(w, 300)) / 2, y + 4, MIN(w, 300), MIN(w, 300)); y += MIN(w, 300) + 12; }
    } else if (game) {
        CGFloat ask = MIN(MAX(w * .075, 28), 46);
        _ask.font = [UIFont systemFontOfSize:ask weight:UIFontWeightBold];
        if (l->mode == LEARN_FOLLOW) {
            _ask.hidden = YES;
            high = MIN(MAX(h * .5, 180), 330);
            _chords.frame = CGRectMake(0, y, w, high);
            y += high + 10;
        } else {
            high = HeightOf(_ask, w);
            _ask.frame = CGRectMake(0, y, w, high);
            y += high + 6;
        }
        high = MAX(HeightOf(_tell, w), l->mode == LEARN_FOLLOW ? 0 : 56);  // room for two lines, so the keys below stay put
        _tell.frame = CGRectMake(0, y, w, high);
        y += high + 6;
        high = HeightOf(_facts, w);
        _facts.frame = CGRectMake(0, y, w, high);
        y += high + 12;
        CGFloat third = (w - 16) / 3;
        _show.frame = CGRectMake(0, y, third, 50);
        _next.frame = CGRectMake(third + 8, y, third, 50);
        _close.frame = CGRectMake(2 * (third + 8), y, third, 50);
        y += 62;
        int across = l->mode == LEARN_FOLLOW ? (w > 520 ? 4 : 2) : w > 480 ? 5 : 3, i = 0;
        CGFloat each = (w + 8) / across;
        for (UIButton *b in _kinds) {
            b.frame = CGRectMake(i % across * each, y + i / across * 52, each - 8, 44);
            i++;
        }
        if (_kinds.count) y += ((_kinds.count - 1) / (NSUInteger)across + 1) * 52 + 4;
    }
    if (!page) {
        high = HeightOf(_text, w);
        _text.frame = CGRectMake(0, y, w, high);
        y += high + 12;
    }
    _weak.hidden = page || !_weak.text.length;
    if (!_weak.hidden) {
        high = HeightOf(_weak, w);
        _weak.frame = CGRectMake(0, y, w, high);
        y += high + 12;
    }
    if (!page && !_circle.hidden) {
        CGFloat round = MIN(MIN(w, 340), MAX(h - y - 4, 240));
        _circle.frame = CGRectMake((w - round) / 2, y, round, round);
        y += round + 8;
    }
    _right.contentSize = CGSizeMake(w, y);
}

- (void)layoutSubviews {
    [super layoutSubviews];
    [self place];
}

- (void)show:(const agar_song *)song cells:(const agar_cell *)cells {
    BOOL first = _built.mode == 255;
    _song = *song;
    const agar_learn *l = &_song.learn;
    agar_lesson lesson;
    memset(&lesson, 0, sizeof lesson);
    agar_teach(&_song, &lesson);
    [_circle show:&lesson];
    agar_home_key key = agar_key_of(&_song, l->mode == LEARN_FOLLOW ? l->track : _song.cur);
    int tune = agar_pitch_class(key.root) * 64 + _song.p.t[_song.cur].v[AP_SCALE] * 2 + key.minor;
    BOOL other = first || l->mode != _built.mode || l->item != _built.item || l->kind != _built.kind || tune != _builtKey;
    BOOL turned = other || l->example != _built.example || _song.place != _builtSize.width || _song.keys_octave != _builtSize.height;
    if (other) [self rebuild];
    else if (turned && l->mode == LEARN_PAGE) [self crop];
    _built = *l;
    _builtKey = tune;
    _builtSize = CGSizeMake(_song.place, _song.keys_octave);
    SetText(_key, @(lesson.title));

    if (l->mode > LEARN_PAGE) {
        agar_words w;
        agar_practice_words(&_song, &w);
        BOOL same = [_ask.text isEqualToString:@(w.ask)] && [_tell.text isEqualToString:@(w.tell)] && [_facts.text isEqualToString:@(w.facts)];
        SetText(_ask, @(w.ask));
        SetText(_tell, @(w.tell));
        SetText(_facts, @(w.facts));
        if (!same) turned = YES;
        if (_unit) [_chords show:&_song beats:atomic_load(&_unit.state->core.practice.beats_left)];
    }
    if (turned && _unit) {  // what comes back most
        agar_memory memory;
        char weak[120];
        agar_memory_read(&_unit.state->core, &memory);
        SetText(_weak, agar_memory_weak(&memory, weak, sizeof weak) ? [NSString stringWithFormat:@"You miss these most, so they come up more often: %s", weak] : @"");
    }
    if (turned) [self place];
    if (other) [self findInList];
    [_shape show:cells];
    int hue = l->mode == LEARN_PAGE ? agar_chapter_at(agar_page_chapter(l->item))->hue : 9;
    for (AgarExample *e in _examples) [e open:e.tag == l->example playing:e.tag == l->example && l->now >= 0 hue:hue];
    if (l->mode == LEARN_PAGE && l->example != 0 && turned && (NSUInteger)l->example < _examples.count)
        [_right scrollRectToVisible:CGRectInset(_examples[l->example].frame, 0, -8) animated:!first];
}

// Opened on the grid: show it, so the question can be read. Closed there: give the window back.
- (int)wants:(const agar_song *)song inFront:(BOOL)front {
    uint8_t mode = song->learn.mode, was = _wasOpen;
    _wasOpen = mode;
    if (mode && !was && !front) { _brought = YES; return 1; }
    if (mode || !was || !_brought) return 0;
    _brought = NO;
    return -1;
}
@end
