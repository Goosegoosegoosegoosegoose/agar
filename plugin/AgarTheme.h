// The look of Petri: ancient Greek and drawn by hand. Colors, letters and ornaments, all as plain functions.
//
// Two versions: Papyrus, and Night for the stage (black pottery). Every color knows both and follows the window by
// itself, through overrideUserInterfaceStyle. A view that uses these colors in its labels and in drawRect needs no code
// for the switch.
//
// Letters: AgarGreek is Cinzel, or a heading font of the user's own, for fixed words such as names, tabs and buttons. It has no small letters, so notes,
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

UIFont *AgarHeading(NSString *text, CGFloat size);  // AgarGreek, or AgarHand if the text has notes or chord numbers in it

// The user's own heading font. It stays on their iPad, in this plugin's own folder; none comes with Petri.
NSString *_Nullable AgarUseFont(NSURL *_Nullable file);  // copies it and uses it from now on, NULL goes back to Cinzel. Returns what went wrong, in plain words
NSString *_Nullable AgarOwnFont(void);                   // its name. Cinzel is bold and it may not be: write it strong
void AgarReadFont(void);                                 // finds it again, as after a restart. AgarGreek does this by itself

// One line of text, made smaller if it has to be. strong thickens AgarHand, which has no bold of its own.
void AgarWrite(NSString *text, CGPoint middle, CGFloat width, CGFloat size, BOOL strong, UIColor *ink);  // like DrawText, in AgarHand
void AgarWriteIn(CGRect room, NSString *text, CGFloat align, UIFont *font, BOOL strong, UIColor *ink);   // align: 0 left, .5 middle, 1 right

// Ornaments fill the room they get. They go around things, never behind text or keys. Call them from drawRect.
void AgarDrawMeander(CGRect room);               // a band of Greek keys, lying or standing
void AgarDrawFrieze(CGRect room);                // the name and laurels in the middle of one
void AgarDrawLaurel(CGRect room, BOOL toLeft);   // a sprig that rises away from its stem's end
void AgarDrawMascot(CGRect room);                // the pterodactyl in its Petri dish
void AgarDrawVignette(CGRect room);              // the mascot between laurels, for empty room
void AgarDrawLamp(CGRect room, BOOL sun);        // the sun or the moon
void AgarDrawBox(CGRect room, NSUInteger hand, UIColor *fill, UIColor *line);  // hand: any number, so that no two boxes are alike
void AgarDrawLine(CGPoint from, CGPoint to, CGFloat width, UIColor *line);
void AgarDrawRing(CGPoint middle, CGFloat radius, CGFloat width, UIColor *line);
void AgarDrawBlob(CGPoint middle, CGFloat radius, UIColor *fill, UIColor *line);  // a slider's thumb: something that grows in a dish

NS_ASSUME_NONNULL_END
