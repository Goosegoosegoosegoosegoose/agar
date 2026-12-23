// Everything below the window's title. What it shows and what a touch does is in core/window.c; this only draws it.
#import "AgarViews.h"
#import "../core/window.h"

NS_ASSUME_NONNULL_BEGIN
@interface AgarBoard : UIView
@property (nonatomic, nullable) AgarAudioUnit *unit;
@property (nonatomic, readonly) UIView *roll;   // Biblion, on top of the board while it is open
@property (nonatomic) UIView *lessons;          // the theory pages and games, the same way
@property (nonatomic, readonly) agar_window *window_;
- (void)show:(const agar_song *)song cells:(const agar_cell *)cells;  // 30 times a second
- (void)finger:(int)finger phase:(int)phase at:(CGPoint)place;
@end
NS_ASSUME_NONNULL_END
