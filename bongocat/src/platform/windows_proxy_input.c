#include "windows_proxy_input.h"
#include "windows_capture.h"

#ifdef _WIN32
#include <windowsx.h>

LRESULT CALLBACK bongo_cat_windows_proxy_proc(HWND window, UINT message,
    WPARAM wparam, LPARAM lparam) {
    if (bongo_cat_windows_capture_handle_message(window, message, wparam)) return 0;
    HWND source = GetWindow(window, GW_OWNER);
    switch (message) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
        if (source) {
            SetForegroundWindow(source);
            SetFocus(source);
        }
        SetCapture(window);
        /* fall through */
    case WM_MOUSEMOVE: case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
    case WM_XBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDBLCLK: case WM_XBUTTONDBLCLK: {
        POINT point = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        if (source && ClientToScreen(window, &point) && ScreenToClient(source, &point)) {
            LPARAM position = MAKELPARAM(point.x, point.y);
            if (message != WM_MOUSEMOVE)
                SendMessageW(source, WM_MOUSEMOVE, wparam, position);
            SendMessageW(source, message, wparam, position);
        }
        if ((message == WM_LBUTTONUP || message == WM_RBUTTONUP ||
            message == WM_MBUTTONUP || message == WM_XBUTTONUP) &&
            !(wparam & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 |
                MK_XBUTTON2)) && GetCapture() == window) ReleaseCapture();
        return 0;
    }
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        if (source) SendMessageW(source, message, wparam, lparam);
        return 0;
    default:
        return DefWindowProcW(window, message, wparam, lparam);
    }
}
#endif
