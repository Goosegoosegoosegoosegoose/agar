#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN
// The paper that Euclid's Pulses come from, to read inside the plugin. It isn't part of Petri: the first time it comes from
// the archive that publishes it, then this iPad keeps its own copy, so it can be read without the internet.
@interface AgarReader : UIView
@property (nonatomic) BOOL large;                       // it covers the list as well
@property (nonatomic, copy, nullable) void (^resized)(void);
- (void)open;                                           // gets the paper if it isn't here yet
+ (NSURL *)address;
+ (NSURL *)place;                                       // where the copy is kept
+ (nullable NSString *)keep:(nullable NSData *)data;    // NULL if it was a PDF and could be saved, or what was wrong
@end
NS_ASSUME_NONNULL_END
