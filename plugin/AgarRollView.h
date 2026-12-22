// Biblion, the big piano roll, as a tab in the window. What it shows and what a touch does is in core/biblion.c.
#import "AgarPane.h"

NS_ASSUME_NONNULL_BEGIN
@interface AgarRollView : UIView <AgarPane>
- (void)finger:(int)finger phase:(int)phase at:(CGPoint)place;  // finger 0 or 1, phase AGAR_FINGER_*
- (CGPoint)placeOfStep:(int)step pitch:(int)pitch;             // the middle of a cell
@end
NS_ASSUME_NONNULL_END
