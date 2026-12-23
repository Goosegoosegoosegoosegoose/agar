#import "AgarReader.h"
#import "AgarControls.h"
#import "AgarTheme.h"
#import <PDFKit/PDFKit.h>

@implementation AgarReader {
    PDFView *_pages;
    UILabel *_name, *_say;
    AgarButton *_again, *_size;
    UIActivityIndicatorView *_busy;
    NSURLSessionDataTask *_task;
}

+ (NSURL *)address { return [NSURL URLWithString:@"https://archive.bridgesmathart.org/2005/bridges2005-47.pdf"]; }

+ (NSURL *)place {
    NSURL *folder = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    return [folder URLByAppendingPathComponent:@"rhythm-paper.pdf"];
}

+ (NSString *)keep:(NSData *)data {
    if (data.length < 1000 || memcmp(data.bytes, "%PDF", 4)) return @"The archive sent something else than the paper. Try again later.";
    NSURL *place = self.place;
    [NSFileManager.defaultManager createDirectoryAtURL:place.URLByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
    return [data writeToURL:place options:NSDataWritingAtomic error:nil] ? nil : @"There is no room on this iPad to keep the paper.";
}

- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.backgroundColor = AgarColor(AgarPage);
        _name = [UILabel new];
        _name.numberOfLines = 2;
        _name.adjustsFontSizeToFitWidth = YES;
        _name.minimumScaleFactor = .6;
        _name.font = AgarHand(19);
        _name.textColor = AgarColor(AgarTitle);
        _name.text = @"The Euclidean Algorithm Generates Traditional Musical Rhythms\nGodfried Toussaint, 2005. From archive.bridgesmathart.org";
        _say = [UILabel new];
        _say.numberOfLines = 0;
        _say.textAlignment = NSTextAlignmentCenter;
        _say.font = AgarHand(22);
        _say.textColor = AgarColor(AgarInk);
        _busy = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge];
        _pages = [PDFView new];
        _pages.autoScales = YES;
        _pages.displayMode = kPDFDisplaySinglePageContinuous;
        _pages.backgroundColor = AgarColor(AgarPlate);
        _pages.layer.cornerRadius = 8;
        _pages.clipsToBounds = YES;
        _again = [AgarButton with:@"Try again"];
        [_again addTarget:self action:@selector(open) forControlEvents:UIControlEventTouchUpInside];
        _size = [AgarButton with:@"Larger"];
        [_size addTarget:self action:@selector(resize) forControlEvents:UIControlEventTouchUpInside];
        for (UIView *v in @[ _name, _pages, _say, _busy, _again, _size ]) [self addSubview:v];
        _again.hidden = YES;
        _pages.hidden = YES;
    }
    return self;
}

- (void)resize {
    self.large = !self.large;
    if (self.resized) self.resized();
}
- (void)setLarge:(BOOL)large {
    _large = large;
    _size.words = large ? @"Smaller" : @"Larger";
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height, top = 48;
    _size.frame = CGRectMake(w - 104, 2, 102, 40);
    _name.frame = CGRectMake(2, 0, w - 114, 44);
    CGRect old = _pages.frame, now = CGRectMake(0, top, w, MAX(h - top, 0));
    _pages.frame = now;
    if (old.size.width != now.size.width) _pages.autoScales = YES;  // as wide as the room again
    _say.frame = CGRectMake(20, top + (h - top) * .3, w - 40, 90);
    _busy.center = CGPointMake(w / 2, top + (h - top) * .3 + 116);
    _again.frame = CGRectMake((w - 150) / 2, top + (h - top) * .3 + 96, 150, 46);
}

- (void)say:(NSString *)words again:(BOOL)again {
    _say.text = words;
    _again.hidden = !again;
    _pages.hidden = YES;
    if (again) [_busy stopAnimating]; else [_busy startAnimating];
}

- (BOOL)show {
    if (_pages.document) return YES;
    PDFDocument *paper = [[PDFDocument alloc] initWithURL:AgarReader.place];
    if (!paper.pageCount) return NO;
    _pages.document = paper;
    _pages.autoScales = YES;
    _pages.hidden = NO;
    _say.text = @"";
    _again.hidden = YES;
    [_busy stopAnimating];
    return YES;
}

- (void)open {
    if ([self show] || _task) return;
    [self say:@"Getting the paper from its archive" again:NO];
    __weak AgarReader *me = self;
    NSURLRequest *ask = [NSURLRequest requestWithURL:AgarReader.address cachePolicy:NSURLRequestUseProtocolCachePolicy timeoutInterval:30];
    _task = [NSURLSession.sharedSession dataTaskWithRequest:ask completionHandler:^(NSData *data, NSURLResponse *answer, NSError *error) {
        NSString *wrong = error ? @"The first time, the paper comes from the internet. Connect this iPad and try again." : [AgarReader keep:data];
        dispatch_async(dispatch_get_main_queue(), ^{ [me arrived:wrong]; });
    }];
    [_task resume];
}

- (void)arrived:(NSString *)wrong {
    _task = nil;
    if (wrong) [self say:wrong again:YES];
    else if (![self show]) [self say:@"This copy of the paper can't be read." again:YES];
}
@end
