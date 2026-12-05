#include "windows_frame_crop.h"

#include <stddef.h>

static int minimum(int a, int b) { return a < b ? a : b; }
static int maximum(int a, int b) { return a > b ? a : b; }

bool bongo_cat_frame_crop_update(BongoCatFrameCrop *crop,
    const unsigned char *bgra, int width, int height) {
    if (!crop || !bgra || width <= 0 || height <= 0) return false;
    if (crop->width != width || crop->height != height)
        *crop = (BongoCatFrameCrop){.width = width, .height = height};
    int left = width, bottom = height, right = 0, top = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (bgra[((size_t)y * (size_t)width + (size_t)x) * 4 + 3] <= 8)
                continue;
            left = minimum(left, x); right = maximum(right, x + 1);
            bottom = minimum(bottom, y); top = maximum(top, y + 1);
        }
    }
    if (left == width) return crop->valid;
    int pad_x = maximum(8, (right - left + 7) / 8);
    int pad_y = maximum(8, (top - bottom + 7) / 8);
    left = maximum(0, left - pad_x); right = minimum(width, right + pad_x);
    bottom = maximum(0, bottom - pad_y); top = minimum(height, top + pad_y);
    if (crop->valid) {
        left = minimum(left, crop->left); right = maximum(right, crop->right);
        bottom = minimum(bottom, crop->bottom); top = maximum(top, crop->top);
    }
    crop->left = left; crop->right = right;
    crop->bottom = bottom; crop->top = top;
    crop->valid = true;
    return true;
}
