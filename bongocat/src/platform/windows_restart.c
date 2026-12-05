#include "windows_restart.h"

#ifdef _WIN32
#include <errno.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define RESTART_PARENT L"--bongocat-restart-parent="
#define DATA_ROOT L"--data-root="
#define WINDOWS_COMMAND_LIMIT 32767

static wchar_t *append_quoted(wchar_t *out, const wchar_t *value) {
    *out++ = L'"';
    size_t slashes = 0;
    for (; *value; ++value) {
        if (*value == L'\\') { ++slashes; continue; }
        size_t count = *value == L'"' ? slashes * 2 + 1 : slashes;
        while (count--) *out++ = L'\\';
        *out++ = *value;
        slashes = 0;
    }
    while (slashes > 0) { --slashes; *out++ = L'\\'; *out++ = L'\\'; }
    *out++ = L'"';
    *out = 0;
    return out;
}

static wchar_t *append_argument(wchar_t *out, wchar_t *start,
    const wchar_t *value) {
    if (out != start) *out++ = L' ';
    return append_quoted(out, value);
}

wchar_t *bongo_cat_windows_restart_arguments(int argc, wchar_t *const *argv,
    const wchar_t *data_root, DWORD process_id) {
    if (argc < 1 || !argv || !process_id) return NULL;
    size_t capacity = 128;
    for (int i = 1; i < argc; ++i) {
        if (!argv[i] || wcsncmp(argv[i], RESTART_PARENT,
            wcslen(RESTART_PARENT)) == 0) continue;
        size_t length = wcslen(argv[i]);
        if (length > (WINDOWS_COMMAND_LIMIT - 4) / 2 ||
            capacity > WINDOWS_COMMAND_LIMIT - length * 2 - 4)
            return NULL;
        capacity += length * 2 + 4;
    }
    size_t root_length = data_root ? wcslen(data_root) : 0;
    if (root_length > (WINDOWS_COMMAND_LIMIT - 32) / 2 ||
        capacity > WINDOWS_COMMAND_LIMIT - root_length * 2 - 32) return NULL;
    capacity += root_length * 2 + 32;
    wchar_t *parameters = calloc(capacity, sizeof(*parameters));
    if (!parameters) return NULL;
    wchar_t *out = parameters;
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && wcsncmp(argv[i], RESTART_PARENT,
            wcslen(RESTART_PARENT)) != 0)
            out = append_argument(out, parameters, argv[i]);
    }
    if (root_length) {
        size_t length = wcslen(DATA_ROOT) + root_length + 1;
        wchar_t *root = calloc(length, sizeof(*root));
        if (!root) { free(parameters); return NULL; }
        swprintf(root, length, L"%ls%ls", DATA_ROOT, data_root);
        out = append_argument(out, parameters, root);
        free(root);
    }
    wchar_t parent[64];
    swprintf(parent, sizeof(parent) / sizeof(parent[0]), L"%ls%lu",
        RESTART_PARENT, (unsigned long)process_id);
    append_argument(out, parameters, parent);
    return parameters;
}

bool bongo_cat_windows_is_elevated(void) {
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION elevation = {0};
    DWORD received = 0;
    bool elevated = GetTokenInformation(token, TokenElevation, &elevation,
        sizeof(elevation), &received) && elevation.TokenIsElevated;
    CloseHandle(token);
    return elevated;
}

static wchar_t *wide_utf8(const char *text) {
    if (!text) return NULL;
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    wchar_t *value = length > 0 ? calloc((size_t)length, sizeof(*value)) : NULL;
    if (value && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        text, -1, value, length)) { free(value); return NULL; }
    return value;
}

static void show_restart_error(HWND owner, DWORD failure) {
    if (failure == ERROR_CANCELLED) return;
    wchar_t message[512] = L"Cannot restart BongoCat as administrator.";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, failure, 0, message, (DWORD)(sizeof(message) / sizeof(message[0])), NULL);
    MessageBoxW(owner, message, L"BongoCat", MB_OK | MB_ICONERROR);
}

bool bongo_cat_windows_restart_elevated(HWND owner, const char *data_root) {
    wchar_t *executable = calloc(WINDOWS_COMMAND_LIMIT, sizeof(*executable));
    wchar_t *directory = calloc(WINDOWS_COMMAND_LIMIT, sizeof(*directory));
    wchar_t *root = wide_utf8(data_root);
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wchar_t *parameters = NULL;
    DWORD failure = ERROR_NOT_ENOUGH_MEMORY;
    bool launched = false;
    if (!executable || !directory || !root || !argv) goto done;
    DWORD executable_length = GetModuleFileNameW(NULL, executable, WINDOWS_COMMAND_LIMIT);
    DWORD directory_length = GetCurrentDirectoryW(WINDOWS_COMMAND_LIMIT, directory);
    if (!executable_length || executable_length >= WINDOWS_COMMAND_LIMIT ||
        !directory_length || directory_length >= WINDOWS_COMMAND_LIMIT) {
        failure = GetLastError();
        goto done;
    }
    parameters = bongo_cat_windows_restart_arguments(argc, argv, root, GetCurrentProcessId());
    if (!parameters) goto done;
    SHELLEXECUTEINFOW request = {0};
    request.cbSize = sizeof(request);
    request.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    request.hwnd = owner;
    request.lpVerb = L"runas";
    request.lpFile = executable;
    request.lpParameters = parameters;
    request.lpDirectory = directory;
    request.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&request)) failure = GetLastError();
    else if (request.hProcess) {
        CloseHandle(request.hProcess);
        launched = true;
    } else failure = ERROR_INVALID_HANDLE;
done:
    if (argv) LocalFree(argv);
    free(parameters);
    free(root);
    free(directory);
    free(executable);
    if (!launched) show_restart_error(owner, failure);
    return launched;
}

bool bongo_cat_windows_wait_for_process(DWORD process_id) {
    if (!process_id || process_id == GetCurrentProcessId()) return false;
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, process_id);
    if (!process) return GetLastError() == ERROR_INVALID_PARAMETER;
    DWORD result = WaitForSingleObject(process, 30000);
    CloseHandle(process);
    return result == WAIT_OBJECT_0;
}

bool bongo_cat_windows_restart_wait(void) {
    if (!wcsstr(GetCommandLineW(), RESTART_PARENT)) return true;
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;
    bool ready = true;
    for (int i = argc - 1; i > 0; --i) {
        if (wcsncmp(argv[i], RESTART_PARENT, wcslen(RESTART_PARENT)) != 0) continue;
        wchar_t *end = NULL;
        errno = 0;
        unsigned long process_id = wcstoul(argv[i] + wcslen(RESTART_PARENT), &end, 10);
        ready = errno != ERANGE && end && !*end &&
            bongo_cat_windows_wait_for_process((DWORD)process_id);
        break;
    }
    LocalFree(argv);
    if (!ready) MessageBoxW(NULL, L"Could not wait for the previous BongoCat to close.",
        L"BongoCat", MB_OK | MB_ICONERROR);
    return ready;
}
#endif
