#import <AudioToolbox/AudioToolbox.h>
#import "AgarLink.h"

NS_ASSUME_NONNULL_BEGIN
@interface AgarAudioUnit : AUAudioUnit
@property (nonatomic, readonly) AgarState *state;
@property (nonatomic, readonly) AgarLink *link;
@end
NS_ASSUME_NONNULL_END
