#import <Foundation/Foundation.h>
#import "AgarState.h"

NS_ASSUME_NONNULL_BEGIN
// Keeps what the games remember in the plugin's own settings, outside the song: it is about the player.
@interface AgarMemory : NSObject
- (instancetype)initWithState:(AgarState *)state;
- (void)stop;  // before the state goes away
@end
NS_ASSUME_NONNULL_END
