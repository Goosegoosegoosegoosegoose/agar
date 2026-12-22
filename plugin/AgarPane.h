// Something that can take the place of the grid in the window, chosen with a tab at its top right.
#import <UIKit/UIKit.h>
#import "AgarAudioUnit.h"

NS_ASSUME_NONNULL_BEGIN
@protocol AgarPane <NSObject>
@property (nonatomic, readonly) NSString *tabTitle;
@property (nonatomic, nullable) AgarAudioUnit *unit;
- (void)show:(const agar_song *)song cells:(const agar_cell *)cells;  // 30 times a second while it can be seen. cells: the grid's picture
@optional
- (int)wants:(const agar_song *)song inFront:(BOOL)front;  // always asked: 1 brings its tab to the front, -1 gives the grid back
@end
NS_ASSUME_NONNULL_END
