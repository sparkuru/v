#include "test.h"
#include "../src/platform/windows_bubble_draw.h"
#include <string>

int bongo_cat_test_failures = 0;

static SIZE check_bitmap(const char *text, UINT dpi, int tail, int width, int height) {
    SIZE size{};
    HBITMAP image = bongo_bubble_bitmap(text, dpi, width, height, tail, &size);
    CHECK(image != nullptr);
    if (!image) return size;
    CHECK(size.cx > 0 && size.cx <= width && size.cy > 0 && size.cy <= height);
    BITMAP info{};
    CHECK(GetObjectW(image, sizeof(info), &info) == sizeof(info));
    CHECK(info.bmBits && info.bmBitsPixel == 32);
    if (info.bmBits) {
        const BYTE *pixel = static_cast<const BYTE *>(info.bmBits);
        CHECK(pixel[3] == 0);
        int ink = 0, paper = 0, edge = 0;
        for (int i = 0; i < size.cx * size.cy; ++i, pixel += 4) {
            BYTE alpha = pixel[3];
            CHECK(pixel[0] <= alpha && pixel[1] <= alpha && pixel[2] <= alpha);
            if (alpha > 0 && alpha < 255) ++edge;
            if (alpha == 255 && pixel[1] < 100) ++ink;
            if (alpha == 255 && pixel[1] > 230) ++paper;
        }
        CHECK(ink > 50 && paper > ink && edge > 20);
    }
    DeleteObject(image);
    return size;
}

int main() {
    std::string message;
    for (int i = 0; i < 20; ++i) message += "中文换行测试";
    SIZE previous{};
    for (UINT dpi : {120u, 144u}) {
        SIZE brief = check_bitmap("你好！🌈", dpi, 0, 800, 600);
        CHECK(brief.cx > previous.cx && brief.cy > previous.cy);
        previous = brief;
        for (int tail = 0; tail < 4; ++tail) {
            SIZE wrapped = check_bitmap(message.c_str(), dpi, tail, 380, 230);
            CHECK(wrapped.cy > brief.cy);
        }
    }
    return bongo_cat_test_failures != 0;
}
