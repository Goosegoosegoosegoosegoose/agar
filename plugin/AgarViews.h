// The parts of the window that are drawn by hand, and small helpers for drawing more of them.
#import <UIKit/UIKit.h>
#import "AgarAudioUnit.h"

NS_ASSUME_NONNULL_BEGIN
UIColor *ScreenColor(uint8_t color, BOOL *_Nullable bright);  // a grid color, and whether black text reads well on it
uint8_t NoteColor(const agar_degree *_Nullable note);         // its color on the Keys page
void DrawText(NSString *text, CGPoint middle, CGFloat width, CGFloat size, UIFontWeight weight, UIColor *ink);
void SetText(UILabel *label, NSString *text);                 // only if it changed

// The circle of fifths with a scale in it. Tap a note to make it the root.
@interface AgarCircle : UIView
@property (nonatomic) AgarAudioUnit *unit;
- (void)show:(const agar_lesson *)lesson;
@end

// The notes of a scale in a row, with the steps between them.
@interface AgarSteps : UIView
- (void)show:(const agar_lesson *)lesson;
@end
NS_ASSUME_NONNULL_END
