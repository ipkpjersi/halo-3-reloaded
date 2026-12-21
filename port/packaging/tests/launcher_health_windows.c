// Driver for test_update_channels.py. Run only inside the synthetic install.
// Exercise the real Win32 resources, worker, updater and support report.
#include "../launcher_windows.c"
#include <assert.h>

int main(void) {
    assert(init_defaults() && g_cfg.portable_mode);
    assert(GetEnvironmentVariableW(L"HALO3_UPDATE_API_URL", NULL, 0));
    assert(GetEnvironmentVariableW(L"HALO3_UPDATE_BETA_API_URL", NULL, 0));
    InitializeCriticalSection(&g_ui.lock);
    assert(!version_matches_launcher(g_cfg.local_version));
    assert(follows_beta()); // no VERSION or channel preference
    health_start();
    assert(health.data_writable && health.interrupted);
    begin_repair(REPAIR_SCAN);
    update_install_proc(NULL);
    MSG result;
    assert(PeekMessageW(&result, NULL, WM_APP_UPDATED, WM_APP_UPDATED, PM_REMOVE));
    assert(result.wParam == 10);
    health_programs_done((int)result.wParam);
    assert(version_matches_launcher(health.version));
    assert(health.feed_code == 20 && !wcscmp(g_ui.update_version, L"v0.21.0-beta.24"));
    wchar_t report[2048];
    health_report(report);
    assert(wcsstr(report, L"Restored version and updater offline"));
    assert(wcsstr(report, L"v0.21.0-beta.24 available"));
    assert(wcsstr(report, L"Backups left in place"));
    assert(!wcsstr(report, g_cfg.here_dir) && !wcsstr(report, g_cfg.data_dir));

    // An unavailable feed must not turn a verified install into a failed
    // repair, retain a stale offer, or prevent the next game-data scan.
    wchar_t missing[256], prefs[PATH_CAP];
    assert(GetEnvironmentVariableW(L"TEST_MISSING_FEED", missing, 256));
    assert(SetEnvironmentVariableW(L"HALO3_UPDATE_BETA_API_URL", missing));
    assert(join_path(prefs, PATH_CAP, g_cfg.data_dir, L"launcher.ini"));
    assert(write_small_text_file(prefs, L"channel=beta"));
    HANDLE held = CreateFileW(prefs, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    assert(held != INVALID_HANDLE_VALUE);
    health_start();
    assert(!health.data_writable);
    CloseHandle(held);
    ZeroMemory(&install_result, sizeof(install_result));
    update_install_proc(NULL);
    assert(PeekMessageW(&result, NULL, WM_APP_UPDATED, WM_APP_UPDATED, PM_REMOVE));
    assert(result.wParam == 21);
    health_programs_done((int)result.wParam);
    assert(health.feed_code == 11 && !g_ui.update_version[0]);
    health_report(report);
    assert(wcsstr(report, L"Beta feed unavailable") && wcsstr(report, L"Verified"));
    DeleteCriticalSection(&g_ui.lock);
    return 0;
}
