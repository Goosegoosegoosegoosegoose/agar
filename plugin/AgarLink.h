#import <Foundation/Foundation.h>
#import "AgarState.h"

NS_ASSUME_NONNULL_BEGIN
// Finds the grid, keeps the connection alive and sends it pictures.
// First choice: talk to it directly over CoreMIDI, so nothing has to be wired up in the host.
// Second choice: through the host, if the grid is wired to the plugin there.
@interface AgarLink : NSObject
- (instancetype)initWithState:(AgarState *)state;
- (void)start;
- (void)stop;
@property (atomic, readonly, copy) NSString *gridName;
@property (atomic, readonly, copy) NSArray<NSString *> *devices;
@property (atomic, readonly) BOOL gridHasColor;
@property (atomic, readonly) double replyMs;
@end
NS_ASSUME_NONNULL_END
