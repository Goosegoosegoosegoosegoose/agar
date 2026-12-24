#import "AgarMemory.h"

static NSString *const kKey = @"learn";

@implementation AgarMemory {
    AgarState *_state;
    dispatch_queue_t _queue;
    dispatch_source_t _timer;
    uint32_t _saved;
}

- (instancetype)initWithState:(AgarState *)state {
    if ((self = [super init])) {
        _state = state;
        NSString *text = [NSUserDefaults.standardUserDefaults stringForKey:kKey];
        NSData *bytes = [text dataUsingEncoding:NSUTF8StringEncoding];
        if (bytes.length) agar_memory_load(&state->core, bytes.bytes, (int)bytes.length);
        agar_today(&state->core, Today());
        _saved = agar_memory_changes(&state->core) + (bytes.length ? 1 : 0);  // taking it over counts as a change
        _queue = dispatch_queue_create("agar.memory", DISPATCH_QUEUE_SERIAL);
        _timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, _queue);
        dispatch_source_set_timer(_timer, dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), 2 * NSEC_PER_SEC, NSEC_PER_SEC / 2);
        __weak AgarMemory *me = self;
        dispatch_source_set_event_handler(_timer, ^{ [me save]; });
        dispatch_resume(_timer);
    }
    return self;
}

// Which day it is here, counted from 1970: Train makes a new plan every day.
static int Today(void) {
    NSDate *now = NSDate.date;
    return (int)floor((now.timeIntervalSince1970 + [NSTimeZone.localTimeZone secondsFromGMTForDate:now]) / 86400);
}

- (void)save {
    agar_today(&_state->core, Today());
    uint32_t changes = agar_memory_changes(&_state->core);
    if (changes == _saved) return;
    char text[AGAR_MEMORY_TEXT];
    int length = agar_memory_save(&_state->core, text, sizeof text);
    if (length <= 0) return;
    _saved = changes;
    [NSUserDefaults.standardUserDefaults setObject:[[NSString alloc] initWithBytes:text length:(NSUInteger)length encoding:NSUTF8StringEncoding] forKey:kKey];
}

- (void)stop {
    dispatch_source_cancel(_timer);
    dispatch_sync(_queue, ^{ [self save]; });  // waits for a save in progress
}
@end
