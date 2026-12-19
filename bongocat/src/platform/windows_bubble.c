#include "windows_bubble.h"
#include "windows_bubble_draw.h"
#include "windows_layered.h"
#include <SDL3/SDL.h>
#include <string.h>

HWND bongo_bubble_anchor(const BongoCatPlatform *platform) {
    if (!platform->window) return NULL;
    HWND source = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(platform->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (!source || !IsWindowVisible(source) || IsIconic(source)) return NULL;
    HWND proxy = bongo_cat_windows_layered_proxy(source);
    if (proxy && IsWindowVisible(proxy)) return proxy;
    return source;
}

static LRESULT CALLBACK bubble_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(window, msg, w, l);
}

static HWND create_window(HWND anchor) {
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = bubble_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"BongoCat.Bubble";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return NULL;
    return CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
        WS_EX_TRANSPARENT, wc.lpszClassName, L"BongoCat - Bubble", WS_POPUP,
        0, 0, 0, 0, anchor, NULL, wc.hInstance, NULL);
}

void bongo_bubble_destroy(BongoBubbleWindow *b) {
    if (b->hwnd) DestroyWindow(b->hwnd);
    memset(b, 0, sizeof(*b));
}

static int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static int direction(RECT pet, RECT work, SIZE size, int gap) {
    if (pet.top - work.top >= size.cy + gap) return 0;
    int right = work.right - pet.right, left = pet.left - work.left;
    if ((right > left ? right : left) >= size.cx + gap) return right >= left ? 1 : 2;
    if (work.bottom - pet.bottom >= size.cy + gap) return 3;
    // On small monitors keep the text readable even when it overlaps the pet.
    return pet.top - work.top >= work.bottom - pet.bottom ? 0 : 3;
}

static POINT position(RECT pet, RECT work, SIZE size, int tail, int gap) {
    POINT p;
    if (tail == 1 || tail == 2) {
        p.x = tail == 1 ? pet.right + gap : pet.left - gap - size.cx;
        p.y = pet.top + (pet.bottom - pet.top) / 4 - size.cy / 2;
    } else {
        p.x = (pet.left + pet.right - size.cx) / 2;
        p.y = tail == 0 ? pet.top - gap - size.cy : pet.bottom + gap;
    }
    p.x = clamp(p.x, work.left, work.right - size.cx);
    p.y = clamp(p.y, work.top, work.bottom - size.cy);
    return p;
}

static bool upload(HWND hwnd, HBITMAP bitmap, SIZE size, POINT pos) {
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) return false;
    HGDIOBJ previous = SelectObject(dc, bitmap);
    POINT origin = {0};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    bool ok = previous && UpdateLayeredWindow(hwnd, NULL, &pos, &size, dc,
        &origin, 0, &blend, ULW_ALPHA);
    if (previous) SelectObject(dc, previous);
    DeleteDC(dc);
    return ok;
}

void bongo_bubble_present(BongoBubbleWindow *b, HWND anchor, const char *text) {
    RECT pet;
    MONITORINFO monitor = {0};
    monitor.cbSize = sizeof(monitor);
    if (!anchor || !text || !*text || !GetWindowRect(anchor, &pet) ||
        !GetMonitorInfoW(MonitorFromRect(&pet, MONITOR_DEFAULTTONEAREST), &monitor)) {
        if (b->hwnd) bongo_bubble_destroy(b);
        return;
    }
    UINT dpi = GetDpiForWindow(anchor);
    if (!dpi) dpi = 96;
    RECT work = monitor.rcWork;
    int gap = MulDiv(6, dpi, 96);
    InflateRect(&work, -gap, -gap);
    SIZE available = {work.right - work.left, work.bottom - work.top};
    if (b->hwnd && GetWindow(b->hwnd, GW_OWNER) != anchor) bongo_bubble_destroy(b);
    bool changed = b->dpi != dpi || b->available.cx != available.cx ||
        b->available.cy != available.cy || strcmp(b->text, text);
    int tail = changed ? 0 : direction(pet, work, b->measured, gap);
    bool topmost = (GetWindowLongPtrW(anchor, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (changed || b->tail != tail) {
        SIZE size = {0};
        HBITMAP bitmap = bongo_bubble_bitmap(text, dpi, available.cx, available.cy, tail, &size);
        if (!bitmap) goto fail;
        if (changed) b->measured = size;
        int placement = direction(pet, work, b->measured, gap);
        if (changed && placement != tail) {
            DeleteObject(bitmap);
            tail = placement;
            bitmap = bongo_bubble_bitmap(text, dpi, available.cx, available.cy, tail, &size);
            if (!bitmap) goto fail;
        }
        if (!b->hwnd) b->hwnd = create_window(anchor);
        b->position = position(pet, work, size, tail, gap);
        bool ok = b->hwnd && upload(b->hwnd, bitmap, size, b->position);
        DeleteObject(bitmap);
        if (!ok) goto fail;
        b->size = size;
        b->available = available;
        b->dpi = dpi;
        b->tail = tail;
        SDL_strlcpy(b->text, text, sizeof(b->text));
    }
    POINT pos = position(pet, work, b->size, b->tail, gap);
    if (!IsWindowVisible(b->hwnd) || b->topmost != topmost ||
        pos.x != b->position.x || pos.y != b->position.y) {
        UINT flags = SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW;
        if (b->topmost == topmost && IsWindowVisible(b->hwnd)) flags |= SWP_NOZORDER;
        if (!SetWindowPos(b->hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
            pos.x, pos.y, 0, 0, flags)) goto fail;
        b->position = pos;
        b->topmost = topmost;
    }
    return;
fail:
    bongo_bubble_destroy(b);
}
