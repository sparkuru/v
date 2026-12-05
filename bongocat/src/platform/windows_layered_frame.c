#include "windows_layered_frame.h"

#ifdef _WIN32
#include <SDL3/SDL_opengl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stb_image_resize2.h>

void bongo_cat_windows_layered_release_bitmap(BongoCatWindowsLayered *value) {
    if (!value || !value->bitmap) return;
    SelectObject(value->memory_dc, value->original_bitmap);
    DeleteObject(value->bitmap);
    value->bitmap = NULL;
    value->original_bitmap = NULL;
    value->pixels = NULL;
    value->width = value->height = 0;
}

static bool resize_bitmap(BongoCatWindowsLayered *value, int width, int height) {
    if (value->bitmap && value->width == width && value->height == height) return true;
    bongo_cat_windows_layered_release_bitmap(value);
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *pixels = NULL;
    value->bitmap = CreateDIBSection(value->memory_dc, &info,
        DIB_RGB_COLORS, &pixels, NULL, 0);
    if (!value->bitmap || !pixels) {
        if (value->bitmap) DeleteObject(value->bitmap);
        value->bitmap = NULL;
        return false;
    }
    value->original_bitmap = SelectObject(value->memory_dc, value->bitmap);
    value->pixels = pixels;
    value->width = width; value->height = height;
    return true;
}

static bool ensure_buffer(unsigned char **buffer, size_t *capacity,
    int width, int height) {
    if (width <= 0 || height <= 0 ||
        (size_t)height > SIZE_MAX / 4 / (size_t)width) return false;
    size_t bytes = (size_t)width * (size_t)height * 4;
    if (*capacity >= bytes) return true;
    unsigned char *next = realloc(*buffer, bytes);
    if (!next) return false;
    *buffer = next; *capacity = bytes;
    return true;
}

bool bongo_cat_windows_layered_read_frame(BongoCatWindowsLayered *value,
    int width, int height, int display_width, int display_height) {
    if (!value || !ensure_buffer(&value->readback, &value->readback_capacity,
        width, height)) return false;
    value->source_width = width; value->source_height = height;
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, value->readback);
    const unsigned char *frame = value->readback;
    if (width != display_width || height != display_height) {
        if (!ensure_buffer(&value->scaled, &value->scaled_capacity,
            display_width, display_height) ||
            !stbir_resize_uint8_linear(value->readback, width, height, width * 4,
                value->scaled, display_width, display_height, display_width * 4,
                STBIR_BGRA_PM)) return false;
        frame = value->scaled;
    }
    if (!bongo_cat_frame_crop_update(&value->crop, frame, display_width, display_height)) {
        value->crop.left = value->crop.bottom = 0;
        value->crop.right = display_width; value->crop.top = display_height;
    }
    int crop_width = value->crop.right - value->crop.left;
    int crop_height = value->crop.top - value->crop.bottom;
    if (!resize_bitmap(value, crop_width, crop_height)) return false;
    for (int y = 0; y < crop_height; ++y) {
        size_t source = ((size_t)(y + value->crop.bottom) * display_width +
            value->crop.left) * 4;
        memcpy(value->pixels + (size_t)y * crop_width * 4, frame + source,
            (size_t)crop_width * 4);
    }
    return true;
}
#endif
