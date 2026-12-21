// Runs the launcher's real updater on a test install and prints what it says (see windows_updater.py). The same
// program stands in for Halo3-Setup.exe: "/S /D=<folder>" copies the folder "setup-files" beside the install.
#include "../launcher_windows.c"
#include <fcntl.h>
#include <io.h>

static HANDLE cancel_on_progress;

static void print_line(const char *line, void *ctx) {
    (void)ctx;
    puts(line);
    fflush(stdout);
    if (cancel_on_progress && !strncmp(line, "PROGRESS ", 9)) SetEvent(cancel_on_progress);
}

static int stand_in_setup(void) {
    const wchar_t *to = wcsstr(GetCommandLineW(), L" /S /D=");
    wchar_t from[PATH_CAP], cmd[PATH_CAP * 2 + 64];
    if (!to || !format_wide(from, PATH_CAP, L"%ls\\..\\setup-files", to + 7) || !dir_exists(from)) return 1;
    // Setup replaces what is there.
    return !format_wide(cmd, PATH_CAP * 2 + 64, L"xcopy /E /Y /I /Q \"%ls\" \"%ls\" >nul", from, to + 7) || _wsystem(cmd);
}

int main(void) {
    int argc = 0, force = 0, report = 0, check_only = 0, repair = 0;
    const wchar_t *version = L"";
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    _setmode(_fileno(stdout), _O_BINARY);
    if (argc > 1 && !wcscmp(argv[1], L"/S")) return stand_in_setup();
    g_cfg.channel = CHANNEL_RELEASE;
    HANDLE cancel = NULL;
    for (int i = 1; i < argc; ++i) {
        const wchar_t *a = argv[i], *value = i + 1 < argc ? argv[i + 1] : L"";
        if (!wcscmp(a, L"-Force")) force = 1;
        else if (!wcscmp(a, L"-Report")) report = 1;
        else if (!wcscmp(a, L"-CheckOnly")) check_only = 1;
        else if (!wcscmp(a, L"-Repair")) repair = 1;
        else if (!wcscmp(a, L"-CancelOnProgress")) cancel = cancel_on_progress = CreateEventW(NULL, TRUE, FALSE, NULL);
        else {
            if (!wcscmp(a, L"-InstallDir")) wcscpy(g_cfg.here_dir, value);
            else if (!wcscmp(a, L"-CurrentVersion")) version = value;
            else if (!wcscmp(a, L"-Channel")) g_cfg.channel = wcscmp(value, L"beta") ? CHANNEL_RELEASE : CHANNEL_BETA;
            else return 99;
            ++i;
        }
    }
    join_path(g_cfg.bin_dir, PATH_CAP, g_cfg.here_dir, L"bin");
    return run_updater(force, report, check_only, repair, version, cancel, print_line, NULL);
}
