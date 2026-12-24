// Words for the person: a title and a line below it. What becomes of them is in answer.c.
#ifndef AGAR_SAY_H
#define AGAR_SAY_H
#include "agar.h"
#include <stdio.h>
#define SAY(s, detail_, ...) do { snprintf((s)->title, sizeof (s)->title, __VA_ARGS__); snprintf((s)->detail, sizeof (s)->detail, "%s", detail_); } while (0)
#define DETAIL(s, ...) snprintf((s)->detail, sizeof (s)->detail, __VA_ARGS__)
// The same, and which of the four answers it is. Without one of these answer.c finds out by itself.
#define DONE(s, detail_, ...) do { SAY(s, detail_, __VA_ARGS__); (s)->answer.told = AGAR_CHANGED; } while (0)     // something changed that isn't in the pattern
#define ALREADY(s, detail_, ...) do { SAY(s, detail_, __VA_ARGS__); (s)->answer.told = AGAR_ALREADY; } while (0)  // it was like that before
#define NO(s, detail_, ...) do { SAY(s, detail_, __VA_ARGS__); (s)->answer.told = AGAR_CANT; } while (0)          // what is in the way, and what to do
#define WAITS(s, for_, detail_, ...) do { SAY(s, detail_, __VA_ARGS__); (s)->answer.told = AGAR_WAITS; (s)->answer.until = for_; } while (0)
#endif
