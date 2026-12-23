#import "AgarViews.h"

NS_ASSUME_NONNULL_BEGIN
// The theory pages and the games: a list on the left, the open one on the right. It shows what is open in the core,
// so the grid and the window are always on the same page.
@interface AgarLearnView : UIView
@property (nonatomic, nullable) AgarAudioUnit *unit;
- (void)show:(const agar_song *)song cells:(const agar_cell *)cells;  // 30 times a second while it can be seen. cells: the grid's picture
@end
NS_ASSUME_NONNULL_END
