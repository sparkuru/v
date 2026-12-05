#ifndef BONGO_CAT_WINDOWS_RESTART_H
#define BONGO_CAT_WINDOWS_RESTART_H

#ifdef _WIN32
#include <stdbool.h>
#include <windows.h>

bool bongo_cat_windows_is_elevated(void);
bool bongo_cat_windows_restart_elevated(HWND owner, const char *data_root);
bool bongo_cat_windows_restart_wait(void);
bool bongo_cat_windows_wait_for_process(DWORD process_id);
wchar_t *bongo_cat_windows_restart_arguments(int argc, wchar_t *const *argv,
    const wchar_t *data_root, DWORD process_id);
#endif

#endif
