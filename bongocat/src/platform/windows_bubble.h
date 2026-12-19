#ifndef BONGO_CAT_WINDOWS_BUBBLE_H
#define BONGO_CAT_WINDOWS_BUBBLE_H
#include "bongo_cat/platform.h"
#include <windows.h>

typedef struct BongoBubbleWindow {
    HWND hwnd;
    char text[481];
    SIZE size, measured, available;
    POINT position;
    UINT dpi;
    int tail;
    bool topmost;
} BongoBubbleWindow;

HWND bongo_bubble_anchor(const BongoCatPlatform *platform);
void bongo_bubble_present(BongoBubbleWindow *bubble, HWND anchor, const char *text);
void bongo_bubble_destroy(BongoBubbleWindow *bubble);
#endif
