#include "windows_layered.h"
#include "windows_capture.h"
#include "windows_layered_frame.h"
#include "windows_proxy_input.h"

#ifdef _WIN32
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_properties.h>
#include <dwmapi.h>
#include <stdlib.h>
#include <windows.h>
static const wchar_t proxy_class[] = L"BongoCat.LayeredPresenter";
static const wchar_t proxy_property[] = L"BongoCat.LayeredProxy";

static HWND native_window(BongoCatPlatform *platform) {
    return platform && platform->window ? (HWND)SDL_GetPointerProperty(
        SDL_GetWindowProperties(platform->window),
        SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL) : NULL;
}

void *bongo_cat_windows_layered_create(void) {
    BongoCatWindowsLayered *value = calloc(1, sizeof(*value));
    if (!value) return NULL;
    value->memory_dc = CreateCompatibleDC(NULL);
    if (value->memory_dc) return value;
    free(value);
    return NULL;
}

static void restore_source(BongoCatPlatform *platform) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    HWND source = native_window(platform);
    if (!value || !source || !value->source_transparent) return;
    LONG_PTR style = GetWindowLongPtrW(source, GWL_EXSTYLE);
    SetWindowLongPtrW(source, GWL_EXSTYLE,
        style & ~(WS_EX_LAYERED | WS_EX_TRANSPARENT));
    SetWindowPos(source, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE |
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    MARGINS margins = {-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(source, &margins);
    value->source_transparent = false;
    SDL_SetWindowOpacity(platform->window, platform->window_opacity);
}

void bongo_cat_windows_layered_destroy(BongoCatPlatform *platform) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    if (!value) return;
    HWND source = native_window(platform);
    restore_source(platform);
    if (source) RemovePropW(source, proxy_property);
    if (value->proxy) DestroyWindow(value->proxy);
    bongo_cat_windows_layered_release_bitmap(value);
    free(value->readback);
    free(value->scaled);
    if (value->memory_dc) DeleteDC(value->memory_dc);
    free(value);
    platform->presenter = NULL;
}

static bool register_proxy_class(void) {
    WNDCLASSEXW existing = {.cbSize = sizeof(existing)};
    HINSTANCE instance = GetModuleHandleW(NULL);
    if (GetClassInfoExW(instance, proxy_class, &existing)) return true;
    WNDCLASSEXW type = {0};
    type.cbSize = sizeof(type);
    type.lpfnWndProc = bongo_cat_windows_proxy_proc;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    type.lpszClassName = proxy_class;
    return RegisterClassExW(&type) != 0;
}

static bool ensure_proxy(BongoCatPlatform *platform) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    HWND source = native_window(platform);
    if (!value || !source) return false;
    if (value->proxy) return true;
    if (!register_proxy_class()) return false;
    DWORD style = bongo_cat_windows_capture_proxy_style(value->topmost);
    value->proxy = CreateWindowExW(style, proxy_class, L"BongoCat - Capture", WS_POPUP,
        0, 0, 1, 1, source, NULL, GetModuleHandleW(NULL), NULL);
    if (!value->proxy) return false;
    HICON large = (HICON)SendMessageW(source, WM_GETICON, ICON_BIG, 0);
    HICON small_icon = (HICON)SendMessageW(source, WM_GETICON, ICON_SMALL, 0);
    if (large) SendMessageW(value->proxy, WM_SETICON, ICON_BIG, (LPARAM)large);
    if (small_icon)
        SendMessageW(value->proxy, WM_SETICON, ICON_SMALL, (LPARAM)small_icon);
    SetPropW(source, proxy_property, value->proxy);
    return true;
}

static bool update_proxy(BongoCatPlatform *platform,
    BongoCatWindowsLayered *value) {
    HWND source_window = native_window(platform);
    RECT bounds;
    if (!source_window || !value || !value->proxy || !value->bitmap ||
        !GetWindowRect(source_window, &bounds))
        return SDL_SetError("Cannot locate the Windows layered window");
    POINT destination = {bounds.left + value->crop.left,
        bounds.top + value->crop.height - value->crop.top};
    POINT source = {0, 0};
    SIZE size = {value->width, value->height};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0,
        (BYTE)(platform->window_opacity * 255.0f + 0.5f), AC_SRC_ALPHA};
    HDC screen = GetDC(NULL);
    bool presented = screen && UpdateLayeredWindow(value->proxy, screen,
        &destination, &size, value->memory_dc, &source, 0, &blend,
        ULW_ALPHA) != FALSE;
    DWORD failure = presented ? ERROR_SUCCESS : GetLastError();
    if (screen) ReleaseDC(NULL, screen);
    if (!presented) return SDL_SetError(
        "UpdateLayeredWindow failed (%lu)", (unsigned long)failure);
    return true;
}

static bool make_source_transparent(BongoCatPlatform *platform) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    HWND source = native_window(platform);
    if (!value || !source) return false;
    if (value->source_transparent) return true;
    LONG_PTR style = GetWindowLongPtrW(source, GWL_EXSTYLE);
    SetWindowLongPtrW(source, GWL_EXSTYLE,
        style | WS_EX_LAYERED | WS_EX_TRANSPARENT);
    if (!SetLayeredWindowAttributes(source, 0, 0, LWA_ALPHA)) {
        SetWindowLongPtrW(source, GWL_EXSTYLE, style);
        return false;
    }
    SetWindowPos(source, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE |
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    value->source_transparent = true;
    return true;
}

bool bongo_cat_windows_layered_set_click_through(
    BongoCatPlatform *platform, bool enabled) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    if (!value) return false;
    if (!value->active) {
        if (!ensure_proxy(platform)) return false;
        value->active = true;
        value->has_frame = false;
        ShowWindow(value->proxy, SW_HIDE);
    }
    value->forced = enabled;
    LONG_PTR style = GetWindowLongPtrW(value->proxy, GWL_EXSTYLE);
    LONG_PTR next = enabled ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT;
    if (next == style) return true;
    SetWindowLongPtrW(value->proxy, GWL_EXSTYLE, next);
    SetWindowPos(value->proxy, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE |
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return true;
}

void bongo_cat_windows_layered_set_always_on_top(
    BongoCatPlatform *platform, bool enabled) {
    BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    if (!value) return;
    value->topmost = enabled;
    if (!value->proxy) return;
    SetWindowPos(value->proxy, enabled ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

HWND bongo_cat_windows_layered_proxy(HWND source) {
    return source ? (HWND)GetPropW(source, proxy_property) : NULL;
}

bool bongo_cat_platform_set_opacity(BongoCatPlatform *platform, float opacity) {
    if (!platform || !platform->window) return false;
    BongoCatWindowsLayered *value = platform->presenter;
    platform->window_opacity = SDL_clamp(opacity, 0.0f, 1.0f);
    if (value && value->active)
        return !value->has_frame || update_proxy(platform, value);
    return SDL_SetWindowOpacity(platform->window, platform->window_opacity);
}

float bongo_cat_platform_get_opacity(const BongoCatPlatform *platform) {
    return platform ? platform->window_opacity : 1.0f;
}

bool bongo_cat_platform_frame_alpha(const BongoCatPlatform *platform,
    int width, int height, int x, int y, uint8_t *alpha) {
    const BongoCatWindowsLayered *value = platform ? platform->presenter : NULL;
    const unsigned char *pixels = value ? value->readback : NULL;
    if (!value || !value->active || !value->has_frame || !pixels ||
        value->source_width != width || value->source_height != height || !alpha ||
        x < 0 || y < 0 || x >= width || y >= height) return false;
    *alpha = pixels[((size_t)y * (size_t)width + (size_t)x) * 4 + 3];
    return true;
}

void bongo_cat_platform_set_visible(BongoCatPlatform *platform, bool visible) {
    if (!platform || !platform->window) return;
    BongoCatWindowsLayered *value = platform->presenter;
    if (value) value->visible = visible;
    if (!visible && value && value->proxy) ShowWindow(value->proxy, SW_HIDE);
    visible ? SDL_ShowWindow(platform->window) : SDL_HideWindow(platform->window);
    if (visible) bongo_cat_windows_capture_configure(native_window(platform));
}

bool bongo_cat_platform_present(BongoCatPlatform *platform, int width, int height) {
    if (!platform || !platform->window) return false;
    BongoCatWindowsLayered *value = platform->presenter;
    if (!value || !value->active) return SDL_GL_SwapWindow(platform->window);
    HWND source = native_window(platform);
    if (!source || !value->visible || !IsWindowVisible(source) || IsIconic(source)) {
        if (value->proxy) ShowWindow(value->proxy, SW_HIDE);
        return source != NULL;
    }
    RECT bounds;
    if (!GetWindowRect(source, &bounds)) return false;
    int display_width = bounds.right - bounds.left,
        display_height = bounds.bottom - bounds.top;
    if (!ensure_proxy(platform) || width <= 0 || height <= 0 ||
        display_width <= 0 || display_height <= 0 ||
        !bongo_cat_windows_layered_read_frame(value, width, height,
            display_width, display_height)) {
        value->has_frame = false;
        return SDL_SetError("Cannot allocate the Windows layered frame");
    }
    if (!update_proxy(platform, value)) { value->has_frame = false; return false; }
    value->has_frame = true;
    if (!make_source_transparent(platform))
        return SDL_SetError("Cannot suppress the OpenGL source window");
    bool was_visible = IsWindowVisible(value->proxy) != FALSE;
    ShowWindow(value->proxy, SW_SHOWNOACTIVATE);
    if (!was_visible) bongo_cat_windows_capture_configure(value->proxy);
    return true;
}
#endif
