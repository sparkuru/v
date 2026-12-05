#include "windows_input.h"
#include "windows_keys.h"

#ifdef _WIN32
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

typedef struct WindowsInputState {
    BongoCatPlatform *platform;
    SRWLOCK platform_lock;
    HANDLE thread;
    HANDLE stop;
    HHOOK keyboard;
    HHOOK mouse;
    HWND raw_window;
    bool raw_keyboard;
    bool raw_mouse;
    BongoCatWindowsKeyboard keyboard_state;
    UINT test_drop_key_up;
    DWORD test_start_delay_ms;
} WindowsInputState;

static WindowsInputState *global_state;

static void wake_main_thread(WindowsInputState *state) {
    if (!state || !state->platform) return;
    SDL_Event wake = {0};
    wake.type = state->platform->wake_event_type;
    SDL_PushEvent(&wake);
}

static void push_event(BongoCatInputKind kind, const char *name, float value) {
    WindowsInputState *state = global_state;
    if (!state || !name) return;
    AcquireSRWLockShared(&state->platform_lock);
    BongoCatPlatform *platform = state->platform;
    if (!platform) {
        ReleaseSRWLockShared(&state->platform_lock);
        return;
    }
    BongoCatInputEvent event = {0};
    event.kind = kind;
    event.timestamp_ms = GetTickCount64();
    event.value = value;
    snprintf(event.name, sizeof(event.name), "%s", name);
    if (bongo_cat_input_push(platform->input, &event)) wake_main_thread(state);
    ReleaseSRWLockShared(&state->platform_lock);
}

static void emit_key(bool down, const char *name, void *userdata) {
    (void)userdata;
    push_event(down ? BONGO_CAT_INPUT_KEY_DOWN : BONGO_CAT_INPUT_KEY_UP,
        name, down ? 1.0f : 0.0f);
}

static void emit_mouse(bool down, const char *name, void *userdata) {
    (void)userdata;
    push_event(down ? BONGO_CAT_INPUT_MOUSE_DOWN : BONGO_CAT_INPUT_MOUSE_UP,
        name, down ? 1.0f : 0.0f);
}

static LRESULT CALLBACK keyboard_hook(int code, WPARAM message, LPARAM data) {
    WindowsInputState *state = global_state;
    const KBDLLHOOKSTRUCT *key = (const KBDLLHOOKSTRUCT *)data;
    if (code == HC_ACTION && state && key &&
        (!state->raw_keyboard || (key->flags & LLKHF_INJECTED)))
        bongo_cat_windows_keyboard_event(&state->keyboard_state, key, message,
            &state->test_drop_key_up, emit_key, NULL);
    return CallNextHookEx(NULL, code, message, data);
}

static LRESULT CALLBACK raw_window_proc(HWND window, UINT message,
    WPARAM wparam, LPARAM lparam) {
    if (message == WM_INPUT && global_state) {
        RAWINPUT input = {0};
        UINT size = sizeof(input);
        UINT received = GetRawInputData((HRAWINPUT)lparam, RID_INPUT, &input,
            &size, sizeof(RAWINPUTHEADER));
        if (received != (UINT)-1 && global_state->raw_keyboard &&
            input.header.dwType == RIM_TYPEKEYBOARD)
            bongo_cat_windows_keyboard_raw_event(&global_state->keyboard_state,
                &input.data.keyboard, &global_state->test_drop_key_up,
                emit_key, NULL);
        else if (received != (UINT)-1 && global_state->raw_mouse &&
            input.header.dwType == RIM_TYPEMOUSE)
            bongo_cat_windows_mouse_raw_event(input.data.mouse.usButtonFlags,
                GetSystemMetrics(SM_SWAPBUTTON) != 0, emit_mouse, NULL);
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static bool raw_usage_registered(USHORT usage, HWND owner, bool *present) {
    UINT count = 0;
    *present = false;
    if (GetRegisteredRawInputDevices(NULL, &count, sizeof(RAWINPUTDEVICE)) ==
        (UINT)-1) return false;
    if (!count) return true;
    RAWINPUTDEVICE *devices = calloc(count, sizeof(*devices));
    if (!devices) return false;
    bool ok = GetRegisteredRawInputDevices(devices, &count, sizeof(*devices)) != (UINT)-1;
    if (ok) for (UINT i = 0; i < count; ++i)
        if (devices[i].usUsagePage == 0x01 && devices[i].usUsage == usage &&
            (!owner || devices[i].hwndTarget == owner)) *present = true;
    free(devices);
    return ok;
}

static void set_raw_mouse_mode(WindowsInputState *state, bool enabled) {
    AcquireSRWLockShared(&state->platform_lock);
    if (state->platform && state->platform->input)
        atomic_store_explicit(&state->platform->input->raw_mouse_buttons,
            enabled, memory_order_release);
    ReleaseSRWLockShared(&state->platform_lock);
}

static HWND register_raw_input(WindowsInputState *state) {
    bool keyboard_registered = true, mouse_registered = true;
    if (!raw_usage_registered(0x06, NULL, &keyboard_registered) ||
        !raw_usage_registered(0x02, NULL, &mouse_registered)) return NULL;
    const wchar_t *name = L"BongoCat.RawKeyboard";
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW type = {0};
    type.lpfnWndProc = raw_window_proc;
    type.hInstance = instance;
    type.lpszClassName = name;
    if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return NULL;
    HWND window = CreateWindowExW(0, name, L"", 0, 0, 0, 0, 0,
        HWND_MESSAGE, NULL, instance, NULL);
    if (!window) return NULL;
    RAWINPUTDEVICE keyboard = {0x01, 0x06, RIDEV_INPUTSINK, window};
    RAWINPUTDEVICE mouse = {0x01, 0x02, RIDEV_INPUTSINK, window};
    if (!keyboard_registered && !SDL_GetHintBoolean(SDL_HINT_WINDOWS_RAW_KEYBOARD, false))
        state->raw_keyboard = RegisterRawInputDevices(&keyboard, 1, sizeof(keyboard)) != FALSE;
    if (!mouse_registered)
        state->raw_mouse = RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != FALSE;
    set_raw_mouse_mode(state, state->raw_mouse);
    if (state->raw_keyboard || state->raw_mouse) return window;
    DestroyWindow(window);
    return NULL;
}

static void unregister_raw_input(HWND window) {
    if (!window) return;
    const USHORT usages[] = {0x06, 0x02};
    for (size_t i = 0; i < sizeof(usages) / sizeof(usages[0]); ++i) {
        bool owned = false;
        if (raw_usage_registered(usages[i], window, &owned) && owned) {
            RAWINPUTDEVICE remove = {0x01, usages[i], RIDEV_REMOVE, NULL};
            RegisterRawInputDevices(&remove, 1, sizeof(remove));
        }
    }
    DestroyWindow(window);
}

static const char *mouse_button(WPARAM message, DWORD mouse_data) {
    switch (message) {
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: return "Left";
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: return "Right";
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: return "Middle";
    case WM_XBUTTONDOWN: case WM_XBUTTONUP:
        return HIWORD(mouse_data) == XBUTTON1 ? "Back" : "Forward";
    default: return NULL;
    }
}

static LRESULT CALLBACK mouse_hook(int code, WPARAM message, LPARAM data) {
    WindowsInputState *state = global_state;
    if (code == HC_ACTION && state) {
        const MSLLHOOKSTRUCT *mouse = (const MSLLHOOKSTRUCT *)data;
        if (message == WM_MOUSEMOVE) {
            AcquireSRWLockShared(&state->platform_lock);
            BongoCatPlatform *platform = state->platform;
            if (platform && bongo_cat_input_mouse(platform->input,
                mouse->pt.x, mouse->pt.y)) wake_main_thread(state);
            ReleaseSRWLockShared(&state->platform_lock);
        } else {
            const char *name = mouse_button(message, mouse->mouseData);
            bool down = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN ||
                message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN;
            if (name && (!state->raw_mouse || (mouse->flags & LLMHF_INJECTED)))
                emit_mouse(down, name, NULL);
        }
    }
    return CallNextHookEx(NULL, code, message, data);
}

static void dispatch_messages(void) {
    MSG message;
    while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

static DWORD WINAPI input_thread(void *context) {
    WindowsInputState *state = context;
    if (state->test_start_delay_ms && WaitForSingleObject(state->stop,
        state->test_start_delay_ms) == WAIT_OBJECT_0) return 0;
    if (WaitForSingleObject(state->stop, 0) == WAIT_OBJECT_0) return 0;
    global_state = state;
    state->raw_window = register_raw_input(state);
    if (!state->raw_keyboard) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "Background raw keyboard input is unavailable; using the keyboard hook");
    if (!state->raw_mouse) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
        "Background raw mouse buttons are unavailable; using the mouse hook");
    state->keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard_hook, NULL, 0);
    state->mouse = SetWindowsHookExW(WH_MOUSE_LL, mouse_hook, NULL, 0);
    if ((!state->keyboard && !state->raw_keyboard) ||
        (!state->mouse && !state->raw_mouse)) SDL_LogWarn(
        SDL_LOG_CATEGORY_APPLICATION,
        "Global input hooks are unavailable; global input may be incomplete");
    SDL_Log("Windows input backends: raw keyboard=%d, raw mouse=%d",
        state->raw_keyboard, state->raw_mouse);
    ULONGLONG last_reconcile_ms = GetTickCount64();
    ULONGLONG last_registration_check_ms = last_reconcile_ms;
    for (;;) {
        DWORD wait = MsgWaitForMultipleObjects(1, &state->stop, FALSE, 25,
            QS_ALLINPUT);
        if (wait == WAIT_OBJECT_0) break;
        if (wait == WAIT_OBJECT_0 + 1) dispatch_messages();
        else if (wait == WAIT_FAILED) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                "Windows input thread wait failed");
            break;
        }
        ULONGLONG now_ms = GetTickCount64();
        if (now_ms - last_reconcile_ms >= 25) {
            bongo_cat_windows_keyboard_reconcile(&state->keyboard_state,
                now_ms, state->raw_keyboard, emit_key, NULL);
            last_reconcile_ms = now_ms;
        }
        if (state->raw_window && now_ms - last_registration_check_ms >= 1000) {
            bool owned = false;
            if (state->raw_keyboard && raw_usage_registered(0x06, state->raw_window,
                &owned) && !owned) {
                state->raw_keyboard = false;
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Raw keyboard registration changed; using the keyboard hook");
            }
            if (state->raw_mouse && raw_usage_registered(0x02, state->raw_window,
                &owned) && !owned) {
                state->raw_mouse = false;
                set_raw_mouse_mode(state, false);
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Raw mouse registration changed; using the mouse hook");
            }
            last_registration_check_ms = now_ms;
        }
    }
    if (state->keyboard) UnhookWindowsHookEx(state->keyboard);
    if (state->mouse) UnhookWindowsHookEx(state->mouse);
    unregister_raw_input(state->raw_window);
    global_state = NULL;
    return 0;
}

bool bongo_cat_windows_input_start(BongoCatPlatform *platform) {
    if (!platform || SDL_getenv("BONGO_CAT_TEST_HOOK_FAILURE")) return false;
    WindowsInputState *state = calloc(1, sizeof(*state));
    if (!state) return false;
    InitializeSRWLock(&state->platform_lock);
    state->platform = platform;
    const char *drop_key_up = SDL_getenv("BONGO_CAT_TEST_DROP_KEY_UP");
    if (drop_key_up) state->test_drop_key_up =
        (UINT)strtoul(drop_key_up, NULL, 10);
    const char *start_delay = SDL_getenv("BONGO_CAT_TEST_HOOK_DELAY_MS");
    if (start_delay) {
        unsigned long delay = strtoul(start_delay, NULL, 10);
        state->test_start_delay_ms = delay > 10000 ? 10000 : (DWORD)delay;
    }
    state->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    state->thread = state->stop ?
        CreateThread(NULL, 0, input_thread, state, 0, NULL) : NULL;
    if (!state->stop || !state->thread) {
        if (state->thread) CloseHandle(state->thread);
        if (state->stop) CloseHandle(state->stop);
        free(state);
        return false;
    }
    platform->native = state;
    return true;
}

void bongo_cat_windows_input_stop(BongoCatPlatform *platform) {
    WindowsInputState *state = platform ? platform->native : NULL;
    if (!state) return;
    AcquireSRWLockExclusive(&state->platform_lock);
    if (state->platform && state->platform->input)
        atomic_store_explicit(&state->platform->input->raw_mouse_buttons,
            false, memory_order_release);
    state->platform = NULL;
    ReleaseSRWLockExclusive(&state->platform_lock);
    SetEvent(state->stop);
    if (WaitForSingleObject(state->thread, 3000) != WAIT_OBJECT_0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
            "Windows input thread did not stop; its state will remain isolated until exit");
        platform->native = NULL;
        return;
    }
    CloseHandle(state->thread);
    CloseHandle(state->stop);
    free(state);
    platform->native = NULL;
}
#endif
