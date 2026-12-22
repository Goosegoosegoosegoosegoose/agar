#import "AgarTheme.h"
#import <CoreText/CoreText.h>

#pragma mark Colors

// Text that matters has a contrast of at least 7 to 1 with the page and with a plate, the rest at least 4.5 to 1.
// Things that differ in meaning differ in hue, not only in brightness.
static const struct { int day, night; } PAINTS[AgarPaints] = {
    [AgarPage] = {0xF1E4C8, 0x17110D},   [AgarPlate] = {0xF8EEDB, 0x30231A},    [AgarInk] = {0x2B2118, 0xF5EAD4},      [AgarSoft] = {0x554030, 0xD2BE9C},
    [AgarTitle] = {0x7A2C14, 0xF4A67C},  [AgarBorder] = {0x8C3A1F, 0xC4623A},   [AgarLeaf] = {0x667330, 0x9DA85C},     [AgarChosen] = {0x17565B, 0x86CDCB},
    [AgarOnChosen] = {0xFDF7EA, 0x17110D}, [AgarClay] = {0xB0421C, 0xE07A4C},   [AgarSea] = {0x23757A, 0x5FB4B8},      [AgarAlarm] = {0x8E170B, 0xFFB04F}};

static UIColor *Hex(int c, CGFloat alpha) { return [UIColor colorWithRed:(c >> 16) / 255. green:(c >> 8 & 255) / 255. blue:(c & 255) / 255. alpha:alpha]; }

UIColor *AgarColor(AgarPaint paint) {
    return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *t) {
        return Hex(t.userInterfaceStyle == UIUserInterfaceStyleDark ? PAINTS[paint].night : PAINTS[paint].day, 1);
    }];
}

static NSString *const kNight = @"night";
BOOL AgarNight(void) { return [NSUserDefaults.standardUserDefaults boolForKey:kNight]; }
void AgarSetNight(BOOL night) { [NSUserDefaults.standardUserDefaults setBool:night forKey:kNight]; }

#pragma mark Letters

static UIFont *Letters(NSString *name, NSDictionary *more, CGFloat size) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        for (NSString *f in @[ @"Cinzel", @"PatrickHand" ]) {
            NSURL *url = [NSBundle.mainBundle URLForResource:f withExtension:@"ttf"];
            if (url) CTFontManagerRegisterFontsForURL((__bridge CFURLRef)url, kCTFontManagerScopeProcess, NULL);
        }
    });
    if (![UIFont fontWithName:name size:size]) return [UIFont systemFontOfSize:size * .87 weight:UIFontWeightSemibold];
    NSMutableDictionary *look = [NSMutableDictionary dictionaryWithDictionary:more];
    look[UIFontDescriptorNameAttribute] = name;
    return [UIFont fontWithDescriptor:[UIFontDescriptor fontDescriptorWithFontAttributes:look] size:size];
}
static UIFont *Cinzel(CGFloat size) {
    static const int weight = 'wght';  // one file holds every weight
    return Letters(@"Cinzel-Regular", @{(__bridge id)kCTFontVariationAttribute: @{@(weight): @700}}, size);
}

static NSString *const kFont = @"heading font";  // the name of its copy
static NSString *own;                            // the name the font gives itself, nil for Cinzel
static CGFloat ownScale;                         // makes its capitals as high as Cinzel's
static BOOL looked;

static NSURL *Copy(NSString *name) {
    NSURL *folder = [NSFileManager.defaultManager URLForDirectory:NSApplicationSupportDirectory inDomain:NSUserDomainMask appropriateForURL:nil create:YES error:NULL];
    return [folder URLByAppendingPathComponent:name];
}

// Makes a font file known and measures it. NO if it can't be used for headings.
static BOOL Open(NSURL *file, NSString **name, CGFloat *scale) {
    NSArray *fonts = CFBridgingRelease(CTFontManagerCreateFontDescriptorsFromURL((__bridge CFURLRef)file));
    if (!fonts.count) return NO;
    CTFontRef font = CTFontCreateWithFontDescriptor((__bridge CTFontDescriptorRef)fonts.firstObject, 100, NULL);
    const UniChar letters[] = {'H', 'P', 'e', 't', 'r', 'i', 'a', 'z', '1'};
    CGGlyph glyphs[9];
    BOOL all = CTFontGetGlyphsForCharacters(font, letters, glyphs, 9);
    CGFloat high = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationHorizontal, glyphs, NULL, 1).size.height;
    *name = CFBridgingRelease(CTFontCopyPostScriptName(font));
    CFRelease(font);
    if (!all || high < 20) return NO;
    *scale = Cinzel(100).capHeight / high;
    CTFontManagerRegisterFontsForURL((__bridge CFURLRef)file, kCTFontManagerScopeProcess, NULL);  // it may be known already, that is fine
    return [UIFont fontWithName:*name size:20] != nil;
}

void AgarReadFont(void) {
    NSString *copy = [NSUserDefaults.standardUserDefaults stringForKey:kFont], *name = nil;
    looked = YES;
    own = copy && Open(Copy(copy), &name, &ownScale) ? name : nil;
}

NSString *AgarOwnFont(void) {
    if (!looked) AgarReadFont();
    return own;
}

NSString *AgarUseFont(NSURL *file) {
    NSUserDefaults *kept = NSUserDefaults.standardUserDefaults;
    NSString *before = [kept stringForKey:kFont], *copy = nil;
    if (file) {
        NSString *name = nil;
        CGFloat scale;
        copy = [NSString stringWithFormat:@"heading-%@.%@", NSUUID.UUID.UUIDString, file.pathExtension.length ? file.pathExtension : @"ttf"];
        if (![NSFileManager.defaultManager copyItemAtURL:file toURL:Copy(copy) error:NULL]) return @"The file could not be read. The font stays as it was.";
        if (!Open(Copy(copy), &name, &scale)) {
            [NSFileManager.defaultManager removeItemAtURL:Copy(copy) error:NULL];
            return @"This file does not work as a heading font. The font stays as it was.";
        }
    }
    if (before) {
        CTFontManagerUnregisterFontsForURL((__bridge CFURLRef)Copy(before), kCTFontManagerScopeProcess, NULL);
        [NSFileManager.defaultManager removeItemAtURL:Copy(before) error:NULL];
    }
    [kept setObject:copy forKey:kFont];
    AgarReadFont();
    return nil;
}

UIFont *AgarGreek(CGFloat size) {
    NSString *name = AgarOwnFont();
    return name ? Letters(name, @{UIFontDescriptorCascadeListAttribute: @[ Cinzel(size).fontDescriptor ]}, size * ownScale) : Cinzel(size);  // Cinzel steps in for letters it lacks
}
UIFont *AgarHeading(NSString *text, CGFloat size) {
    NSString *const small = @"(^|[ :])([iv]+[^ ,a-z]*|[A-G][b#][a-z0-9]*|[mM][2-7])([ ,:]|$)";  // ii, v7, Bb, m3
    return [text rangeOfString:small options:NSRegularExpressionSearch].location == NSNotFound ? AgarGreek(size) : AgarHand(size * 1.12);
}
UIFont *AgarHand(CGFloat size) { return Letters(@"PatrickHand-Regular", @{}, size); }

static NSDictionary *Look(UIFont *font, BOOL strong, UIColor *ink) {
    return @{NSFontAttributeName: font, NSForegroundColorAttributeName: ink, NSStrokeWidthAttributeName: strong ? @(-3.5) : @0};
}

void AgarWriteIn(CGRect room, NSString *text, CGFloat align, UIFont *font, BOOL strong, UIColor *ink) {
    CGFloat wide = [text sizeWithAttributes:Look(font, strong, ink)].width;
    if (wide > room.size.width) {
        font = [font fontWithSize:font.pointSize * room.size.width / wide];
        wide = [text sizeWithAttributes:Look(font, strong, ink)].width;
    }
    CGFloat line = CGRectGetMidY(room) + font.capHeight * .48;  // the letters are in the middle, not their font's box
    [text drawAtPoint:CGPointMake(room.origin.x + (room.size.width - wide) * align, line - font.ascender) withAttributes:Look(font, strong, ink)];
}

void AgarWrite(NSString *text, CGPoint middle, CGFloat width, CGFloat size, BOOL strong, UIColor *ink) {
    AgarWriteIn(CGRectMake(middle.x - width / 2, middle.y, width, 0), text, .5, AgarHand(size), strong, ink);
}

#pragma mark A pen with a hand behind it

// Looks random but is the same every time, so nothing trembles when it is drawn again.
static CGFloat Chance(uint32_t n) {  // 0 to 1
    n = (n ^ 61) ^ (n >> 16);
    n *= 9;
    n ^= n >> 4;
    n *= 0x27D4EB2D;
    return (n >> 15 & 0xFFFF) / 65535.;
}
static CGFloat Drift(uint32_t seed, CGFloat x) {  // -1 to 1, wandering slowly along x
    int i = (int)floor(x);
    CGFloat f = x - i, k = f * f * (3 - 2 * f);
    return (Chance(seed * 7919 + (uint32_t)i) * (1 - k) + Chance(seed * 7919 + (uint32_t)i + 1) * k) * 2 - 1;
}
static CGPoint Shaken(CGPoint p, CGFloat at, CGFloat shake, uint32_t seed) {
    return CGPointMake(p.x + shake * (Drift(seed, at / 23) + .3 * Drift(seed + 1, at / 6)), p.y + shake * (Drift(seed + 2, at / 23) + .3 * Drift(seed + 3, at / 6)));
}

// One stroke through some points. It wavers, swells and thins, and is lighter where it starts and ends.
static void Ink(const CGPoint *p, int n, CGFloat width, CGFloat shake, uint32_t seed) {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGFloat total = 0, at = 0;
    for (int i = 1; i < n; i++) total += hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
    CGPoint from = Shaken(p[0], 0, shake, seed);
    CGContextSaveGState(c);
    CGContextSetLineCap(c, kCGLineCapRound);
    for (int i = 1; i < n; i++) {
        CGFloat dx = p[i].x - p[i - 1].x, dy = p[i].y - p[i - 1].y, length = hypot(dx, dy);
        int parts = MAX((int)ceil(length / 4), 1);
        for (int k = 1; k <= parts; k++) {
            at += length / parts;
            CGPoint to = Shaken(CGPointMake(p[i - 1].x + dx * k / parts, p[i - 1].y + dy * k / parts), at, shake, seed);
            CGFloat end = MIN(1, .6 + MIN(at, total - at) / (4 * width));
            CGContextSetLineWidth(c, width * end * (1 + .22 * Drift(seed + 4, at / 15)));
            CGContextMoveToPoint(c, from.x, from.y);
            CGContextAddLineToPoint(c, to.x, to.y);
            CGContextStrokePath(c);
            from = to;
        }
    }
    CGContextRestoreGState(c);
}

static void Fill(const CGPoint *p, int n) {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextMoveToPoint(c, p[0].x, p[0].y);
    for (int i = 1; i < n; i++) CGContextAddLineToPoint(c, p[i].x, p[i].y);
    CGContextClosePath(c);
    CGContextFillPath(c);
}

void AgarDrawLine(CGPoint from, CGPoint to, CGFloat width, UIColor *line) {
    CGPoint p[2] = {from, to};
    [line setStroke];
    Ink(p, 2, width, .9, (uint32_t)(from.x * 3 + from.y * 7 + to.x + 11));
}

void AgarDrawRing(CGPoint middle, CGFloat radius, CGFloat width, UIColor *line) {
    CGPoint p[52];
    for (int i = 0; i < 52; i++) {  // a little more than once around, and not quite back to where it began
        CGFloat a = i * M_PI / 24 - 2, r = radius * (1 + .012 * (i / 51. - .5));
        p[i] = CGPointMake(middle.x + r * cos(a), middle.y + r * sin(a));
    }
    [line setStroke];
    Ink(p, 52, width, MIN(radius * .03, 1), (uint32_t)(radius * 5));
}

// A box with four corners that are not quite alike, gone over twice, each time from another corner.
void AgarDrawBox(CGRect room, NSUInteger hand, UIColor *fill, UIColor *line) {
    CGRect b = CGRectInset(room, 2.4, 2.4);
    uint32_t seed = (uint32_t)(hand % 9973) * 11 + (uint32_t)room.size.width;
    CGFloat most = MIN(b.size.width, b.size.height) / 2;
    CGPoint p[24], around[27];
    for (int i = 0; i < 24; i++) {
        int corner = i / 6;
        CGFloat r = MIN(most, 7 + 7 * Chance(seed + (uint32_t)corner)), a = (corner - 1) * M_PI / 2 + (i % 6) * M_PI / 10;
        CGPoint m = CGPointMake(corner < 2 ? CGRectGetMaxX(b) - r : CGRectGetMinX(b) + r, corner % 3 ? CGRectGetMaxY(b) - r : CGRectGetMinY(b) + r);
        p[i] = CGPointMake(m.x + r * cos(a), m.y + r * sin(a));
    }
    [fill setFill];
    Fill(p, 24);
    [line setStroke];
    for (int pass = 0; pass < 2; pass++) {
        int from = (int)(Chance(seed + 20 + (uint32_t)pass) * 24);
        for (int i = 0; i < 27; i++) around[i] = p[(from + i) % 24];
        Ink(around, pass ? 19 : 25, pass ? 1 : 2, pass ? 1.2 : .8, seed + 9 + (uint32_t)pass);
    }
}

void AgarDrawBlob(CGPoint middle, CGFloat radius, UIColor *fill, UIColor *line) {
    CGPoint p[34];
    [line setStroke];
    for (int i = 0; i < 9; i++) {
        CGFloat a = i * M_PI / 4.5 + .3 * Chance((uint32_t)i), far = radius * (1.22 + .16 * Chance((uint32_t)i + 40));
        CGPoint hair[2] = {{middle.x + radius * .8 * cos(a), middle.y + radius * .8 * sin(a)}, {middle.x + far * cos(a + .12), middle.y + far * sin(a + .12)}};
        Ink(hair, 2, 1.6, .2, (uint32_t)i + 3);
    }
    for (int i = 0; i < 34; i++) {
        CGFloat a = i * M_PI / 16, r = radius * (1 + .05 * sin(a * 3 + 1) + .03 * sin(a * 5));
        p[i] = CGPointMake(middle.x + r * cos(a), middle.y + r * sin(a));
    }
    [fill setFill];
    Fill(p, 32);
    Ink(p, 34, 2.2, .4, 5);
    CGPoint eye[2] = {{middle.x - radius * .3, middle.y - radius * .25}, {middle.x - radius * .15, middle.y - radius * .3}};
    [AgarColor(AgarOnChosen) setStroke];
    Ink(eye, 2, radius * .28, 0, 1);
}

#pragma mark Meanders, laurels, the lamp

// A row of Greek keys between two lines, each one drawn by itself.
void AgarDrawMeander(CGRect room) {
    static const CGPoint KEY[] = {{0, 1.4}, {0, -1.4}, {3, -1.4}, {3, .6}, {1, .6}, {1, -.4}, {2, -.4}};
    BOOL standing = room.size.height > room.size.width;
    CGFloat length = MAX(room.size.width, room.size.height), half = MIN(room.size.width, room.size.height) / 2 - 1, u = half / 2, width = MIN(1 + half * .06, 2);
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, CGRectGetMidX(room), CGRectGetMidY(room));
    if (standing) CGContextRotateCTM(c, M_PI / 2);
    [AgarColor(AgarBorder) setStroke];
    for (int side = -1; side < 2; side += 2) {
        CGPoint line[2] = {{-length / 2 + 1, side * half}, {length / 2 - 1, side * half}};
        Ink(line, 2, width, .5, 20 + (uint32_t)(side + 1));
    }
    int count = (int)((length - u) / (4 * u));
    for (int i = 0; i < count; i++) {
        CGPoint p[7];
        for (int k = 0; k < 7; k++) p[k] = CGPointMake((i - count / 2.) * 4 * u + u * (KEY[k].x + .5), u * KEY[k].y);
        Ink(p, 7, width, u * .13, 100 + (uint32_t)i * 5);
    }
    CGContextRestoreGState(c);
}

static void Leaf(CGPoint at, CGFloat angle, CGFloat length) {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, at.x, at.y);
    CGContextRotateCTM(c, angle);
    CGContextMoveToPoint(c, 0, 0);
    CGContextAddCurveToPoint(c, length * .25, -length * .3, length * .7, -length * .26, length, 0);
    CGContextAddCurveToPoint(c, length * .7, length * .2, length * .25, length * .26, 0, 0);
    CGContextFillPath(c);
    CGContextRestoreGState(c);
}

void AgarDrawLaurel(CGRect room, BOOL toLeft) {
    CGContextRef c = UIGraphicsGetCurrentContext();
    CGFloat high = room.size.height, wide = room.size.width, leaf = MIN(high * .46, wide * .2);
    int pairs = MAX((int)(wide / (leaf * .78)) - 1, 2);
    CGPoint stem[12];
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, toLeft ? CGRectGetMaxX(room) : CGRectGetMinX(room), CGRectGetMinY(room));
    if (toLeft) CGContextScaleCTM(c, -1, 1);
    for (int i = 0; i < 12; i++) {
        CGFloat t = i / 11.;
        stem[i] = CGPointMake(2 + (wide - leaf - 3) * t, high * (.8 - .52 * t * t));
    }
    [AgarColor(AgarLeaf) set];
    Ink(stem, 12, 1.5, .4, 31);
    for (int i = 0; i <= pairs; i++) {
        CGFloat t = .16 + .84 * i / pairs, slope = atan2(-1.04 * t * high, wide - leaf);
        CGPoint at = CGPointMake(2 + (wide - leaf - 3) * t, high * (.8 - .52 * t * t));
        CGFloat size = leaf * (.88 + .24 * Chance((uint32_t)i + 60));
        if (i == pairs) Leaf(at, slope, size);
        Leaf(at, slope - .8 - .2 * Chance((uint32_t)i + 70), size * .92);
        Leaf(at, slope + .75 + .2 * Chance((uint32_t)i + 80), size * .92);
    }
    CGContextRestoreGState(c);
}

// The name between two laurels, in the middle of a meander.
void AgarDrawFrieze(CGRect room) {
    CGFloat h = room.size.height, name = h * 4.1, leaf = h * 2.3, gap = h * .35, middle = CGRectGetMidX(room), side = middle - room.origin.x - name / 2 - leaf - 2 * gap;
    AgarWriteIn(CGRectMake(middle - name / 2, room.origin.y, name, h), @"Petri", .5, AgarGreek(h * 1.18), AgarOwnFont() != nil, AgarColor(AgarTitle));
    AgarDrawLaurel(CGRectMake(middle - name / 2 - leaf, room.origin.y, leaf, h), YES);
    AgarDrawLaurel(CGRectMake(middle + name / 2, room.origin.y, leaf, h), NO);
    if (side < 40) return;
    AgarDrawMeander(CGRectMake(room.origin.x, room.origin.y, side, h));
    AgarDrawMeander(CGRectMake(CGRectGetMaxX(room) - side, room.origin.y, side, h));
}

void AgarDrawLamp(CGRect room, BOOL sun) {
    CGPoint m = CGPointMake(CGRectGetMidX(room), CGRectGetMidY(room));
    CGFloat r = MIN(room.size.width, room.size.height) / 2 - 1;
    CGPoint p[42];
    [AgarColor(AgarInk) setStroke];
    if (sun) {
        for (int i = 0; i < 26; i++) p[i] = CGPointMake(m.x + r * .5 * cos(i * M_PI / 12), m.y + r * .5 * sin(i * M_PI / 12));
        [Hex(0xE8B23A, 1) setFill];
        Fill(p, 24);
        Ink(p, 26, 1.8, .4, 3);
        for (int i = 0; i < 10; i++) {
            CGFloat a = i * M_PI / 5 - 1.5 + .1 * Chance((uint32_t)i), far = i % 2 ? .86 : 1;
            CGPoint ray[2] = {{m.x + r * .7 * cos(a), m.y + r * .7 * sin(a)}, {m.x + r * far * cos(a + .06), m.y + r * far * sin(a + .06)}};
            Ink(ray, 2, 2, 0, (uint32_t)i + 8);
        }
    } else {
        for (int i = 0; i < 20; i++) {  // out along the back, home along the inside
            CGFloat a = .35 + i * 4.24 / 19, b = a * .72 + .69;
            p[i] = CGPointMake(m.x - r * .1 + r * .88 * cos(a), m.y + r * .88 * sin(a));
            p[39 - i] = CGPointMake(m.x + r * .27 + r * .62 * cos(b), m.y - r * .16 + r * .62 * sin(b));
        }
        p[0] = p[39] = CGPointMake(m.x + r * .74, m.y + r * .34);
        p[19] = p[20] = CGPointMake(m.x + r * .02, m.y - r * .86);
        p[40] = p[0];
        p[41] = p[1];
        [Hex(0xF3E3B4, 1) setFill];
        Fill(p, 40);
        Ink(p, 42, 1.8, .2, 4);
    }
}

#pragma mark The page

UIColor *AgarPaper(void) {
    UIImage *(^tile)(BOOL) = ^UIImage *(BOOL night) {
        CGFloat side = 220;
        UIGraphicsImageRenderer *r = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(side, side)];
        return [r imageWithActions:^(UIGraphicsImageRendererContext *context) {
            CGContextRef c = context.CGContext;
            [Hex(night ? PAINTS[AgarPage].night : PAINTS[AgarPage].day, 1) setFill];
            CGContextFillRect(c, CGRectMake(0, 0, side, side));
            CGContextSetLineCap(c, kCGLineCapRound);
            for (uint32_t i = 0; i < 70; i++) {  // fibers so faint that text on them reads the same
                CGFloat x = Chance(i * 5) * side, y = Chance(i * 5 + 1) * side, length = 8 + 30 * Chance(i * 5 + 2), rise = length * .3 * (Chance(i * 5 + 3) - .5);
                [Hex(night ? 0x8A5A3C : 0x8C6B40, .02 + .05 * Chance(i * 5 + 4)) setStroke];
                CGContextSetLineWidth(c, .5 + .8 * Chance(i + 900));
                for (int k = 0; k < 9; k++) {  // around the edges, so the tiles join
                    CGFloat ox = (k % 3 - 1) * side, oy = (k / 3 - 1) * side;
                    CGContextMoveToPoint(c, x + ox, y + oy);
                    CGContextAddLineToPoint(c, x + ox + length, y + oy + rise);
                }
                CGContextStrokePath(c);
            }
        }];
    };
    UIColor *day = [UIColor colorWithPatternImage:tile(NO)], *night = [UIColor colorWithPatternImage:tile(YES)];
    return [UIColor colorWithDynamicProvider:^UIColor *(UITraitCollection *t) { return t.userInterfaceStyle == UIUserInterfaceStyleDark ? night : day; }];
}

#pragma mark The mascot

// Its outlines, as letters of an SVG path: M move, L line, C curve, Z back to the start, E an ellipse (middle, radii).
typedef struct { const char *path; int fill; CGFloat line; } shape;
static const shape MASCOT[] = {
    {"M70 338 L73 368 C110 400 290 400 327 368 L330 338 Z", 0xDDE7EB, 5}, {"E200 338 130 30", 0xFAFCFD, 5}, {"E200 340 112 22", 0xEEF4F2, 3},
    {"M196 215 L108 150 L22 180 C72 200 122 236 184 274 Z", 0x6E9A84, 5}, {"M228 222 L312 206 L392 244 C344 252 290 268 238 286 Z", 0x6E9A84, 5},
    {"M175 250 C170 205 200 186 222 200 C246 216 246 282 214 306 C190 322 177 292 175 250 Z", 0x86B099, 5}, {"M207 206 C213 176 228 160 240 150 L253 159 C241 171 231 191 229 213 Z", 0x86B099, 5},
    {"M238 134 L168 100 L248 126 Z", 0xD9744A, 5}, {"M232 140 C245 122 270 124 281 136 L342 150 L283 157 C270 167 245 167 234 157 Z", 0x86B099, 5},
    {"M282 147 L338 151", -1, 3}, {"M194 302 L186 334 L176 340", -1, 4}, {"M186 334 L190 342", -1, 4}, {"M216 304 L222 334 L214 342", -1, 4}, {"M222 334 L232 340", -1, 4},
    {"M108 150 C104 142 98 142 96 146", -1, 3}, {"M108 150 C110 141 106 136 102 138", -1, 3}, {"M312 206 C318 198 324 199 325 203", -1, 3}, {"M312 206 C312 197 317 194 320 196", -1, 3},
    {"M211 238 L211 290", -1, 2.5}, {"M197 246 C203 252 219 252 225 246", -1, 2.5}, {"M198 262 C204 268 218 268 224 262", -1, 2.5}, {"M200 278 C205 283 217 283 222 278", -1, 2.5},
    {"E150 340 12 7", 0xFF71CE, 2}, {"E238 336 11 5", 0x01CDFE, 2}, {"E200 347 13 6.5", 0x05FFA1, 2}, {"E262 345 8 4", 0xB967FF, 2}, {"E122 343 6 3.5", 0xFFFB96, 2}, {"E180 331 7 3.5", 0xFF71CE, 2}, {"E262 140 3 3", 0x2A2620, 3}};

static int Outline(const char *s, CGPoint p[96]) {  // the points along a path
    int n = 0;
    while (*s && n < 80) {
        char what = *s++;
        CGFloat v[6];
        int want = what == 'C' ? 6 : what == 'E' ? 4 : what == 'Z' ? 0 : 2;
        for (int i = 0; i < want; i++) v[i] = strtod(s, (char **)&s);
        while (*s == ' ') s++;
        if (what == 'E') for (int i = 0; i < 50; i++) p[n++] = CGPointMake(v[0] + v[2] * cos(i * M_PI / 24 - 2), v[1] + v[3] * sin(i * M_PI / 24 - 2));
        else if (what == 'C') for (int i = 1; i <= 12; i++) {
            CGFloat t = i / 12., q = 1 - t;
            CGPoint a = p[n - i];
            p[n] = CGPointMake(q * q * q * a.x + 3 * q * q * t * v[0] + 3 * q * t * t * v[2] + t * t * t * v[4], q * q * q * a.y + 3 * q * q * t * v[1] + 3 * q * t * t * v[3] + t * t * t * v[5]);
            n++;
        }
        else p[n++] = what == 'Z' ? p[0] : CGPointMake(v[0], v[1]);
    }
    return n;
}

void AgarDrawMascot(CGRect room) {
    CGFloat k = MIN(room.size.width / 384, room.size.height / 304), x = CGRectGetMidX(room) - 207 * k, y = CGRectGetMidY(room) - 247 * k;
    BOOL night = UITraitCollection.currentTraitCollection.userInterfaceStyle == UIUserInterfaceStyleDark;
    for (int pass = night ? 0 : 1; pass < 2; pass++)  // at night a light edge first, or its dark outline would be lost
        for (size_t i = 0; i < sizeof MASCOT / sizeof *MASCOT; i++) {
            const shape *s = &MASCOT[i];
            CGPoint p[96];
            int n = Outline(s->path, p);
            for (int j = 0; j < n; j++) p[j] = CGPointMake(x + p[j].x * k, y + p[j].y * k);
            CGFloat line = MAX(s->line * k, MIN(s->line * .3, 1.3));
            if (pass && s->fill >= 0) { [Hex(s->fill, 1) setFill]; Fill(p, n); }
            [Hex(pass ? 0x2A2620 : 0xF5EAD4, 1) setStroke];
            Ink(p, n, pass ? line : line + MAX(5 * k, 1.8), MIN(2.4 * k, 1.2), (uint32_t)i * 6);
        }
}

// For empty room: the mascot, not too large, between two laurels.
void AgarDrawVignette(CGRect room) {
    CGFloat h = MIN(MIN(room.size.height - 16, 280), room.size.width / 2.2), wide = h * 1.26, leaf = MIN(h * .62, (room.size.width - wide) / 2);
    CGPoint m = CGPointMake(CGRectGetMidX(room), CGRectGetMidY(room));
    if (h < 40) return;
    AgarDrawMascot(CGRectMake(m.x - wide / 2, m.y - h / 2, wide, h));
    CGFloat y = m.y + h * .5 - leaf * .42;
    AgarDrawLaurel(CGRectMake(m.x - wide * .4 - leaf, y, leaf, leaf * .38), YES);
    AgarDrawLaurel(CGRectMake(m.x + wide * .36, y, leaf, leaf * .38), NO);
}
