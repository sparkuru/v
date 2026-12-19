#ifndef BONGO_CAT_ACTIVITY_H
#define BONGO_CAT_ACTIVITY_H

#include "bongo_cat/input.h"

/* Main thread only. Store counts, never input names, positions or event times.
 * The platform has already reduced held keys to press/release edges. */
#define BONGO_ACTIVITY_MS 5000u
typedef struct BongoActivity {
    struct { uint16_t keys, clicks; } buckets[BONGO_ACTIVITY_MS];
    uint32_t keys, clicks;
    uint64_t cursor_ms, last_press_ms;
} BongoActivity;

void bongo_activity_advance(BongoActivity *activity, uint64_t now_ms);
void bongo_activity_input(BongoActivity *activity, BongoCatInputKind kind, uint64_t now_ms);
#endif
