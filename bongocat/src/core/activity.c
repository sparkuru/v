#include "bongo_cat/activity.h"
#include <string.h>

void bongo_activity_advance(BongoActivity *a, uint64_t now) {
    if (now <= a->cursor_ms) return;
    if (now - a->cursor_ms >= BONGO_ACTIVITY_MS) {
        memset(a->buckets, 0, sizeof(a->buckets));
        a->keys = a->clicks = 0;
        a->cursor_ms = now;
    }
    while (a->cursor_ms < now) {
        size_t i = ++a->cursor_ms % BONGO_ACTIVITY_MS;
        a->keys -= a->buckets[i].keys;
        a->clicks -= a->buckets[i].clicks;
        a->buckets[i].keys = a->buckets[i].clicks = 0;
    }
}

void bongo_activity_input(BongoActivity *a, BongoCatInputKind kind, uint64_t now) {
    bool key = kind == BONGO_CAT_INPUT_KEY_DOWN;
    if (!key && kind != BONGO_CAT_INPUT_MOUSE_DOWN) return;
    bongo_activity_advance(a, now);
    size_t i = a->cursor_ms % BONGO_ACTIVITY_MS;
    uint16_t *bucket = key ? &a->buckets[i].keys : &a->buckets[i].clicks;
    if (*bucket < UINT16_MAX) {
        ++*bucket;
        if (key) ++a->keys;
        else ++a->clicks;
    }
    a->last_press_ms = a->cursor_ms;
}
