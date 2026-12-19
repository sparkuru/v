#ifndef BONGO_CAT_WINDOWS_BUBBLE_DRAW_H
#define BONGO_CAT_WINDOWS_BUBBLE_DRAW_H
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pixel bounds include the tail (0 down, 1 left, 2 right, 3 up).
 * Top-down premultiplied BGRA. The caller owns the returned bitmap. */
HBITMAP bongo_bubble_bitmap(const char *utf8, UINT dpi, int max_width,
    int max_height, int tail, SIZE *size);

#ifdef __cplusplus
}
#endif
#endif
#endif
