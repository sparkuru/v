#include "../src/platform/windows_restart.h"

#ifdef _WIN32
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failed;

#define CHECK(value) do { \
    if (!(value)) { fprintf(stderr, "Check failed at line %d\n", __LINE__); ++failed; } \
} while (0)

static void check_arguments(void) {
    wchar_t *original[] = {L"app.exe", L"--session=C:\\path with spaces\\",
        L"quotes \"and\" slashes\\", L"", L"--bongocat-restart-parent=17"};
    const wchar_t *root = L"C:\\Users\\test user\\数据\\";
    wchar_t *parameters = bongo_cat_windows_restart_arguments(5, original, root, 42);
    CHECK(parameters != NULL);
    if (!parameters) return;
    size_t length = wcslen(parameters) + 20;
    wchar_t *command = calloc(length, sizeof(*command));
    CHECK(command != NULL);
    if (!command) { free(parameters); return; }
    swprintf(command, length, L"\"app.exe\" %ls", parameters);
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(command, &argc);
    CHECK(argv != NULL);
    CHECK(argc == 6);
    if (argv && argc == 6) {
        CHECK(wcscmp(argv[1], original[1]) == 0);
        CHECK(wcscmp(argv[2], original[2]) == 0);
        CHECK(wcscmp(argv[3], original[3]) == 0);
        CHECK(wcscmp(argv[4], L"--data-root=C:\\Users\\test user\\数据\\") == 0);
        CHECK(wcscmp(argv[5], L"--bongocat-restart-parent=42") == 0);
    }
    if (argv) LocalFree(argv);
    free(command);
    free(parameters);
}

static bool launch(const wchar_t *exe, const wchar_t *arguments,
    PROCESS_INFORMATION *process) {
    wchar_t command[4096];
    if (swprintf(command, sizeof(command) / sizeof(command[0]),
        L"\"%ls\" %ls", exe, arguments) < 0) return false;
    STARTUPINFOW startup = {0};
    startup.cb = sizeof(startup);
    return CreateProcessW(exe, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
        NULL, NULL, &startup, process) != FALSE;
}

static void close_child(PROCESS_INFORMATION *process) {
    if (process->hThread) CloseHandle(process->hThread);
    if (process->hProcess) CloseHandle(process->hProcess);
}

static void check_handoff(void) {
    wchar_t exe[4096], release_name[128], ready_name[128], args[512];
    DWORD length = GetModuleFileNameW(NULL, exe, sizeof(exe) / sizeof(exe[0]));
    CHECK(length > 0 && length < sizeof(exe) / sizeof(exe[0]));
    if (!length || length >= sizeof(exe) / sizeof(exe[0])) return;
    swprintf(release_name, 128, L"Local\\BongoCat.RestartTest.Release.%lu",
        (unsigned long)GetCurrentProcessId());
    swprintf(ready_name, 128, L"Local\\BongoCat.RestartTest.Ready.%lu",
        (unsigned long)GetCurrentProcessId());
    HANDLE release = CreateEventW(NULL, TRUE, FALSE, release_name);
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, ready_name);
    CHECK(release && ready);
    PROCESS_INFORMATION parent = {0}, waiter = {0};
    if (!release || !ready) goto done;
    swprintf(args, 512, L"--hold %ls", release_name);
    CHECK(launch(exe, args, &parent));
    if (!parent.hProcess) goto done;
    swprintf(args, 512, L"--wait %lu %ls", (unsigned long)parent.dwProcessId, ready_name);
    CHECK(launch(exe, args, &waiter));
    if (!waiter.hProcess) goto done;
    CHECK(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(waiter.hProcess, 200) == WAIT_TIMEOUT);
    SetEvent(release);
    CHECK(WaitForSingleObject(parent.hProcess, 5000) == WAIT_OBJECT_0);
    CHECK(WaitForSingleObject(waiter.hProcess, 5000) == WAIT_OBJECT_0);
    DWORD exit_code = 1;
    CHECK(GetExitCodeProcess(waiter.hProcess, &exit_code) && exit_code == 0);
done:
    if (release) SetEvent(release);
    close_child(&waiter);
    close_child(&parent);
    if (ready) CloseHandle(ready);
    if (release) CloseHandle(release);
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--hold") == 0) {
        wchar_t name[128];
        MultiByteToWideChar(CP_UTF8, 0, argv[2], -1, name, 128);
        HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, name);
        if (!event) return 1;
        DWORD result = WaitForSingleObject(event, 10000);
        CloseHandle(event);
        return result == WAIT_OBJECT_0 ? 0 : 1;
    }
    if (argc == 4 && strcmp(argv[1], "--wait") == 0) {
        wchar_t name[128];
        MultiByteToWideChar(CP_UTF8, 0, argv[3], -1, name, 128);
        HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
        if (!event) return 1;
        SetEvent(event);
        CloseHandle(event);
        return bongo_cat_windows_wait_for_process((DWORD)strtoul(argv[2], NULL, 10)) ? 0 : 1;
    }
    CHECK(!bongo_cat_windows_wait_for_process(0));
    CHECK(!bongo_cat_windows_wait_for_process(GetCurrentProcessId()));
    check_arguments();
    check_handoff();
    return failed ? 1 : 0;
}
#endif
