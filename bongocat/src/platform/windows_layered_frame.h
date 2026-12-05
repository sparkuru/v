#ifndef BONGO_CAT_WINDOWS_LAYERED_FRAME_H
#define BONGO_CAT_WINDOWS_LAYERED_FRAME_H

#ifdef _WIN32
#include "windows_frame_crop.h"
#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

typedef struct BongoCatWindowsLayered {
    HDC memory_dc;
    HBITMAP bitmap;
    HGDIOBJ original_bitmap;
    unsigned char *pixels, *readback, *scaled;
    size_t readback_capacity, scaled_capacity;
    BongoCatFrameCrop crop;
    HWND proxy;
    int width, height, source_width, source_height;
    bool active, has_frame, forced;
    bool source_transparent, visible, topmost;
} BongoCatWindowsLayered;

void bongo_cat_windows_layered_release_bitmap(BongoCatWindowsLayered *value);
bool bongo_cat_windows_layered_read_frame(BongoCatWindowsLayered *value,
    int width, int height, int display_width, int display_height);
#endif

#endif
