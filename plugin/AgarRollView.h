// Biblion, the piano roll in the window. What it shows and what a touch does is in core/biblion.c.
#import <UIKit/UIKit.h>
#import "../core/biblion.h"
#import "AgarAudioUnit.h"

NS_ASSUME_NONNULL_BEGIN
@interface AgarRollView : UIView
@property (nonatomic, nullable) AgarAudioUnit *unit;
@property (nonatomic, readonly) agar_biblion *big;
- (void)show:(const agar_song *)song;  // 30 times a second while it can be seen
- (void)finger:(int)finger phase:(int)phase at:(CGPoint)place;  // finger 0 or 1, phase AGAR_FINGER_*
- (CGPoint)placeOfStep:(int)step pitch:(int)pitch;             // the middle of a cell
@end
NS_ASSUME_NONNULL_END
