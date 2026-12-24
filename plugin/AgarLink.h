#import <Foundation/Foundation.h>
#import "AgarState.h"

NS_ASSUME_NONNULL_BEGIN
// Finds the grid, keeps the connection alive and sends it pictures.
// First choice: talk to it directly over CoreMIDI, so nothing has to be wired up in the host.
// Second choice: through the host, if the grid is wired to the plugin there.
// It also lights up the pads of an instrument that can do that, see core/pads.c.
@interface AgarLink : NSObject
- (instancetype)initWithState:(AgarState *)state;
- (void)start;
- (void)stop;
// With more than one Petri in a session, only one has the grid and the pads: the newest, or the one whose window was opened last.
- (void)claim;
@property (atomic, readonly, copy) NSString *gridName;
@property (atomic, readonly, copy) NSArray<NSString *> *devices;
@property (atomic, readonly) BOOL gridHasColor;
@property (atomic, readonly) double replyMs;
@end
NS_ASSUME_NONNULL_END
