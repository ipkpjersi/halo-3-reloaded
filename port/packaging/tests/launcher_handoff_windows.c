// Headless driver for test_windows_handoff.py. The same executable stands in
// for the short-lived importer and the Halo Reloaded window it opens.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>

// TEST_TAMPER: the downloaded launcher is changed on the disk, before the first look at the finished file.
static HANDLE test_create(const wchar_t *path, DWORD access, DWORD share, SECURITY_ATTRIBUTES *sa, DWORD how, DWORD flags,
                          HANDLE like) {
    static int done;
    if (!done && how == OPEN_EXISTING && getenv("TEST_TAMPER") && wcsstr(path, L"\\HaloReloaded-")) {
        DWORD put;
        done = 1;
        HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE || !WriteFile(f, "MZ?", 3, &put, NULL)) exit(98);
        CloseHandle(f);
    }
    return CreateFileW(path, access, share, sa, how, flags, like);
}
#define CreateFileW test_create

#include "../launcher_windows.c"

int main(int argc, char **argv) {
    const wchar_t *closed = _wgetenv(L"TEST_STANDALONE_CLOSED");
    const wchar_t *confirmed = _wgetenv(L"TEST_HANDOFF_CONFIRMED");
    if (!closed || !confirmed) return 1;

    if (argc == 3 && !strcmp(argv[1], "--check-package")) {
        // A running program can normally be renamed. This one was checked, and must stay what it is until it is used.
        wchar_t self[PATH_CAP], away[PATH_CAP];
        if (!GetModuleFileNameW(NULL, self, PATH_CAP) || !format_wide(away, PATH_CAP, L"%ls.away", self)) return 1;
        return MoveFileExW(self, away, 0) || strcmp(argv[2], "1.5.0");
    }
    if (argc == 4 && !strcmp(argv[1], "--upgrade-from") && !strcmp(argv[2], "halo3")) {
        if (getenv("TEST_REJECT")) return 1;
        wchar_t self[PATH_CAP], cmd[] = L"HaloReloaded.exe --upgraded";
        if (!GetModuleFileNameW(NULL, self, PATH_CAP)) return 1;
        STARTUPINFOW si = {0};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi;
        if (!CreateProcessW(self, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return 1;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--upgraded")) {
        // The new window stays open until the old launcher requests WM_CLOSE.
        // Bound the wait so even a regressed launcher can finish the test.
        HANDLE done = OpenEventW(SYNCHRONIZE, FALSE, closed);
        HANDLE ack = OpenEventW(EVENT_MODIFY_STATE, FALSE, confirmed);
        if (WaitForSingleObject(done, 4000) != WAIT_OBJECT_0) return 1;
        return SetEvent(ack) ? 0 : 1;
    }
    if (argc != 1 || !init_defaults() || !g_cfg.portable_mode) return 1;
    if (!join_path(reloaded_app_dir, PATH_CAP, g_cfg.here_dir, L"Programs\\Halo Reloaded\\launcher")) return 1;
    // Not installed yet: it is downloaded from the test's server.
    if (_wgetenv(L"TEST_DOWNLOAD") && (!format_wide(reloaded_url, UPDATE_URL_CAP, L"%ls", _wgetenv(L"TEST_DOWNLOAD")) ||
        !join_path(reloaded_app_dir, PATH_CAP, g_cfg.here_dir, L"not installed"))) return 1;
    HANDLE done = CreateEventW(NULL, TRUE, FALSE, closed);
    HANDLE ack = CreateEventW(NULL, TRUE, FALSE, confirmed);
    if (!done || !ack) return 1;
    InitializeCriticalSection(&g_ui.lock);
    g_ui.busy = g_ui.upgrade_reloaded = g_ui.launch_after_ui = 1;
    if (getenv("TEST_CANCEL")) {
        g_ui.update_cancel = CreateEventW(NULL, TRUE, TRUE, NULL);
    }
    update_install_proc(NULL);
    MSG result;
    if (!PeekMessageW(&result, NULL, WM_APP_UPDATED, WM_APP_UPDATED, PM_REMOVE)) return 1;
    int code = (int)result.wParam, progress = g_ui.progress_pct;
    setup_wnd_proc(NULL, result.message, result.wParam, result.lParam);
    int close = PeekMessageW(&result, NULL, WM_CLOSE, WM_CLOSE, PM_REMOVE);
    if (close) SetEvent(done);
    int handoff = close && WaitForSingleObject(ack, 4000) == WAIT_OBJECT_0;
    printf("exit=%d progress=%d close=%d handoff=%d error=%d\n", code, progress, close, handoff, g_ui.has_error);
    CloseHandle(ack);
    CloseHandle(done);
    DeleteCriticalSection(&g_ui.lock);
    return g_ui.busy || g_ui.upgrade_reloaded || (close && g_ui.launch_after_ui);
}
