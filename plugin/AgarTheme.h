// The look of Petri: ancient Greek and drawn by hand. Colors, letters and ornaments, all as plain functions.
//
// Two versions: Papyrus, and Night for the stage (black pottery). Every color knows both and follows the window by
// itself, through overrideUserInterfaceStyle. A view that uses these colors in its labels and in drawRect needs no code
// for the switch.
//
// Letters: AgarGreek is Cinzel, for fixed words such as names, tabs and buttons. It has no small letters, so notes,
// chords and intervals must never be in it: Bb, m3 and ii would read BB, M3 and II. AgarHand is Patrick Hand, for the rest.
// It is small for its size: 15 of it reads like 13 of the iPad's own.
//
// The keys of the grid keep their own colors (ScreenColor) and the iPad's own letters.
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(int, AgarPaint) {
    AgarPage,      // papyrus. Black glaze at night
    AgarPlate,     // a button, a box
    AgarInk,       // text and outlines
    AgarSoft,      // text that matters less
    AgarTitle,     // the red of fired clay, for titles
    AgarBorder,    // meanders and frames
    AgarLeaf,      // laurels
    AgarChosen,    // what is switched on
    AgarOnChosen,  // and the text on it
    AgarClay,      // the first slider
    AgarSea,       // the second
    AgarAlarm,     // something is wrong
    AgarPaints
};
UIColor *AgarColor(AgarPaint paint);
UIColor *AgarPaper(void);  // the page with its fibers, for a backgroundColor

BOOL AgarNight(void);  // what the user chose, kept for next time
void AgarSetNight(BOOL night);

UIFont *AgarGreek(CGFloat size);
UIFont *AgarHand(CGFloat size);
void AgarWrite(NSString *text, CGPoint middle, CGFloat width, CGFloat size, BOOL strong, UIColor *ink);  // like DrawText, in AgarHand
NSAttributedString *AgarStrong(NSString *text, CGFloat size, UIColor *ink);  // AgarHand has no bold: this thickens it

// Ornaments fill the room they get. They go around things, never behind text or keys. Call them from drawRect.
void AgarDrawMeander(CGRect room);               // a band of Greek keys, lying or standing
void AgarDrawLaurel(CGRect room, BOOL toLeft);   // a sprig that rises away from its stem's end
void AgarDrawMascot(CGRect room);                // the pterodactyl in its Petri dish
void AgarDrawLamp(CGRect room, BOOL sun);        // the sun or the moon
void AgarDrawBox(CGRect room, UIColor *fill, UIColor *line);
void AgarDrawLine(CGPoint from, CGPoint to, CGFloat width, UIColor *line);
void AgarDrawRing(CGPoint middle, CGFloat radius, CGFloat width, UIColor *line);
void AgarDrawBlob(CGPoint middle, CGFloat radius, UIColor *fill, UIColor *line);  // a slider's thumb: something that grows in a dish

NS_ASSUME_NONNULL_END
