#ifndef BONGO_CAT_WINDOWS_PROXY_INPUT_H
#define BONGO_CAT_WINDOWS_PROXY_INPUT_H

#ifdef _WIN32
#include <windows.h>
LRESULT CALLBACK bongo_cat_windows_proxy_proc(HWND window, UINT message,
    WPARAM wparam, LPARAM lparam);
#endif

#endif
