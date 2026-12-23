// Runs the launcher's real updater on a test install and prints what it says (see windows_updater.py). The same
// program stands in for Halo3-Setup.exe: "/S /D=<folder>" copies the folder "setup-files" beside the install.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdlib.h>
#include <wchar.h>

static int env_number(const char *name) {
    const char *value = getenv(name);
    return value ? atoi(value) : 0;
}

// TEST_DIE_AT_MOVE=n stands in for a power cut: the program is gone just before its nth rename.
// TEST_FAIL_MOVE=n makes only that one fail.
// TEST_FAIL_FROM_MOVE=n makes that one and all later ones fail, those that would undo the update included.
static BOOL test_move(const wchar_t *from, const wchar_t *to, DWORD flags) {
    static int count;
    ++count;
    if (count == env_number("TEST_DIE_AT_MOVE")) TerminateProcess(GetCurrentProcess(), 77);
    if (count == env_number("TEST_FAIL_MOVE") ||
        (env_number("TEST_FAIL_FROM_MOVE") && count >= env_number("TEST_FAIL_FROM_MOVE"))) {
        SetLastError(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    return MoveFileExW(from, to, flags);
}

// TEST_FAIL_SCAN=<file>: reading a folder breaks off where that file would have come.
static BOOL test_find_next(HANDLE scan, WIN32_FIND_DATAW *item) {
    const wchar_t *name = _wgetenv(L"TEST_FAIL_SCAN");
    BOOL more = FindNextFileW(scan, item);
    if (!more || !name || wcscmp(name, item->cFileName)) return more;
    SetLastError(ERROR_READ_FAULT);
    return FALSE;
}
#define MoveFileExW test_move
#define FindNextFileW test_find_next

#include "../launcher_windows.c"
#include <fcntl.h>
#include <io.h>

static HANDLE cancel;
static char cancel_at[64], tamper_at[64];

// Changes one byte of the downloaded package where it lies.
static void tamper(void) {
    wchar_t path[PATH_CAP];
    WIN32_FIND_DATAW item;
    join_path(path, PATH_CAP, g_cfg.here_dir, L".halo3-update-*");
    HANDLE scan = FindFirstFileW(path, &item);
    if (scan == INVALID_HANDLE_VALUE) exit(98);
    FindClose(scan);
    format_wide(path, PATH_CAP, L"%ls\\%ls\\Halo3-Windows.zip", g_cfg.here_dir, item.cFileName);
    FILE *f = _wfopen(path, L"r+b");
    if (!f) exit(97);
    fputc('?', f);
    fclose(f);
}

static void print_line(const char *line, void *ctx) {
    (void)ctx;
    puts(line);
    fflush(stdout);
    if (cancel_at[0] && !strncmp(line, cancel_at, strlen(cancel_at))) SetEvent(cancel);
    if (tamper_at[0] && !strncmp(line, tamper_at, strlen(tamper_at))) tamper();
}

// "-Unpack <zip> <folder> <cancelled>": only that step.
static int unpack_only(wchar_t **argv) {
    Updater u = {0};
    u.cancel = _wtoi(argv[4]) ? CreateEventW(NULL, TRUE, TRUE, NULL) : NULL;
    return !unpack_zip(&u, argv[2], argv[3]);
}

// "-Hold <file> <sha256> <other file>": 0 when the file is right and cannot be changed or swapped until let go.
// 5 when it could not be opened.
static int hold_only(wchar_t **argv) {
    char want[65] = "";
    WideCharToMultiByte(CP_UTF8, 0, argv[3], -1, want, sizeof(want), NULL, NULL);
    Updater u = {0};
    HANDLE held = hold_checked(&u, argv[2], want);
    if (held == INVALID_HANDLE_VALUE) return !strcmp(u.stage, "held") ? 5 : 1;
    HANDLE f = CreateFileW(argv[2], GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) return 2;
    if (DeleteFileW(argv[2]) || MoveFileExW(argv[4], argv[2], MOVEFILE_REPLACE_EXISTING)) return 3;
    close_held(&held);
    return MoveFileExW(argv[4], argv[2], MOVEFILE_REPLACE_EXISTING) ? 0 : 4;
}

static int stand_in_setup(void) {
    const wchar_t *to = wcsstr(GetCommandLineW(), L" /S /D=");
    wchar_t from[PATH_CAP], cmd[PATH_CAP * 2 + 64];
    if (!to || !format_wide(from, PATH_CAP, L"%ls\\..\\setup-files", to + 7) || !dir_exists(from)) return 1;
    // Setup replaces what is there.
    return !format_wide(cmd, PATH_CAP * 2 + 64, L"xcopy /E /Y /I /Q \"%ls\" \"%ls\" >nul", from, to + 7) || _wsystem(cmd);
}

int main(void) {
    int argc = 0, force = 0, report = 0, check_only = 0, repair = 0, blocked_only = 0;
    const wchar_t *version = L"";
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    _setmode(_fileno(stdout), _O_BINARY);
    if (argc > 1 && !wcscmp(argv[1], L"/S")) return stand_in_setup();
    if (argc == 5 && !wcscmp(argv[1], L"-Unpack")) return unpack_only(argv);
    if (argc == 5 && !wcscmp(argv[1], L"-Hold")) return hold_only(argv);
    g_cfg.channel = CHANNEL_RELEASE;
    for (int i = 1; i < argc; ++i) {
        const wchar_t *a = argv[i], *value = i + 1 < argc ? argv[i + 1] : L"";
        if (!wcscmp(a, L"-Force")) force = 1;
        else if (!wcscmp(a, L"-Report")) report = 1;
        else if (!wcscmp(a, L"-CheckOnly")) check_only = 1;
        else if (!wcscmp(a, L"-Repair")) repair = 1;
        else if (!wcscmp(a, L"-Blocked")) blocked_only = 1;
        else {
            if (!wcscmp(a, L"-InstallDir")) wcscpy(g_cfg.here_dir, value);
            else if (!wcscmp(a, L"-CurrentVersion")) version = value;
            else if (!wcscmp(a, L"-Channel")) g_cfg.channel = wcscmp(value, L"beta") ? CHANNEL_RELEASE : CHANNEL_BETA;
            else if (!wcscmp(a, L"-CancelAt")) {
                cancel = CreateEventW(NULL, TRUE, FALSE, NULL);
                snprintf(cancel_at, sizeof(cancel_at), "%ls", value);
            } else if (!wcscmp(a, L"-TamperAt")) snprintf(tamper_at, sizeof(tamper_at), "%ls", value);
            else return 99;
            ++i;
        }
    }
    join_path(g_cfg.bin_dir, PATH_CAP, g_cfg.here_dir, L"bin");
    if (blocked_only) {  // what every start of the game asks first
        const wchar_t *why = update_blocks_start();
        if (why) printf("BLOCKED %ls\n", why);
        return why != NULL;
    }
    int code = run_updater(force, report, check_only, repair, version, cancel, print_line, NULL);
    if (update_blocks_start()) printf("BLOCKED %ls\n", update_blocks_start());
    return code;
}
