// Buttons and words in the look of AgarTheme.
#import "AgarViews.h"

NS_ASSUME_NONNULL_BEGIN
// A small view that one function draws, for example AgarDrawMeander.
@interface AgarOrnament : UIView
+ (instancetype)with:(void (^)(CGRect room))drawing;
@end

// A button in a hand-drawn box. Selected, it is filled.
@interface AgarButton : UIButton
+ (instancetype)with:(NSString *)title;
@property (nonatomic, copy) NSString *words;
@property (nonatomic) CGFloat size;  // of its letters, 14 if nothing is said
@end

// Shows a sun at night and a moon by day: what a tap brings.
@interface AgarLamp : UIButton
@end

// What was last done, and a hint under it if the view is high enough for two lines.
@interface AgarWords : UIView
- (void)say:(NSString *)title hint:(NSString *)hint;
@property (nonatomic, readonly) BOOL hintFits;  // NO: it isn't shown, because it would be too small to read
@end

// Four lines drawn around a view, a little outside it. Add it to the view it goes around.
@interface AgarEdge : UIView
- (void)around:(CGRect)box;
@end

// Text in AgarHand, thickened: it has no bold of its own.
@interface AgarBold : UILabel
@end

NS_ASSUME_NONNULL_END
