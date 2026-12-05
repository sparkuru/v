#ifndef BONGO_CAT_WINDOWS_FRAME_CROP_H
#define BONGO_CAT_WINDOWS_FRAME_CROP_H

#include <stdbool.h>

typedef struct BongoCatFrameCrop {
    int width, height;
    int left, bottom, right, top;
    bool valid;
} BongoCatFrameCrop;

bool bongo_cat_frame_crop_update(BongoCatFrameCrop *crop,
    const unsigned char *bgra, int width, int height);

#endif
