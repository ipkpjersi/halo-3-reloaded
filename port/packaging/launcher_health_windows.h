// Windows maintenance report. Only fixed labels, build tags, counts and result
// codes leave this layer. Never copy user paths, profile names or subprocess output.
static struct {
    int available, data_writable, auto_off, other_copy, uninstaller, interrupted;
    int checked, feed_code, beta;
    wchar_t version[128], programs[256], feed[256], files[128];
    ULONGLONG free_mb;
    int space_known;
    UpdateFound found;
} health;
static wchar_t last_update_failure[256];

static const wchar_t *install_error(int code, const InstallResult *result) {
    if (code == 14) return L"Cancelled before installation.";
    if (code == 15) return L"Updater or version mismatch. Choose Repair game files.";
    if (!strcmp(result->issue, "write"))
        return L"Cannot write to the install folder. Check permissions and free space.";
    if (!strcmp(result->issue, "busy")) return L"Another update or repair is running. Close other launchers and retry.";
    if (!strcmp(result->issue, "rollback")) return L"Restore incomplete. Keep the update backups and run Repair game files.";
    if (!strcmp(result->issue, "held")) return L"Windows would not open the download. Antivirus may be checking it. Try again later.";
    if (!strcmp(result->issue, "checksum")) return L"Download failed verification. Try again later.";
    if (!strcmp(result->issue, "package")) return L"The release is missing a Windows package or checksum.";
    if (!strcmp(result->issue, "download")) return L"Download failed. Check the connection and free disk space.";
    if (!strcmp(result->issue, "unpack")) return L"Could not unpack the release. Check disk space and folder permissions.";
    if (!strcmp(result->issue, "replace")) return L"Could not replace files. Close the game and other launchers.";
    if (!strcmp(result->issue, "installer")) return L"Windows Setup did not complete. Check installer restrictions.";
    if (!strcmp(result->issue, "verify")) return L"The release failed file verification. No update applied.";
    if (!strcmp(result->issue, "version")) return L"Version mismatch. Run Repair game files before updating.";
    if (!strcmp(result->issue, "beta")) return L"Could not verify the Beta feed. Try Check for update later.";
    if (code == 11) return L"Could not reach the release or download its files. Check your connection.";
    if (code == 13) return L"This build has no supported release tag.";
    if (code != 12) return L"The updater stopped unexpectedly. Try again.";
    return L"Could not install program files. Close the game and other launchers, then retry.";
}

static int health_write_probe(const wchar_t *dir) {
    wchar_t path[PATH_CAP];
    if (!format_wide(path, PATH_CAP, L"%ls\\.halo3-test-%lu-%lu.tmp", dir, GetCurrentProcessId(), GetTickCount()))
        return 0;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD written;
    int ok = WriteFile(f, "1", 1, &written, NULL) && written == 1;
    CloseHandle(f);
    return ok;
}

static void health_start(void) {
    ZeroMemory(&health, sizeof(health));
    health.available = 1;
    health.beta = follows_beta();
    if (!embedded_version(health.version)) wcscpy(health.version, L"unversioned");
    wcscpy(health.files, L"Not checked");
    wcscpy(health.programs, externally_managed() ? L"Managed externally" : L"No built-in repair");
    wcscpy(health.feed, L"Not checked");
    wchar_t path[PATH_CAP], off[2];
    health.auto_off = g_cfg.do_update < 0 || (g_cfg.do_update == 0 &&
        GetEnvironmentVariableW(L"HALO3_NO_UPDATE", off, 2) == 1 && off[0] == L'1');
    health.uninstaller = join_path(path, PATH_CAP, g_cfg.here_dir, L"Uninstall.exe") && file_exists(path);
    DWORD bytes = sizeof(path);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Halo3PCPort",
                     L"InstallLocation", RRF_RT_REG_SZ, NULL, path, &bytes) == ERROR_SUCCESS && path[0])
        health.other_copy = _wcsicmp(path, g_cfg.here_dir) != 0;
    WIN32_FIND_DATAW item;
    if (join_path(path, PATH_CAP, g_cfg.here_dir, L".halo3-update-*")) {
        HANDLE scan = FindFirstFileW(path, &item);
        if (scan != INVALID_HANDLE_VALUE) {
            do {
                if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) health.interrupted = 1;
            } while (!health.interrupted && FindNextFileW(scan, &item));
            FindClose(scan);
        }
    }
    ULARGE_INTEGER space;
    health.space_known = GetDiskFreeSpaceExW(g_cfg.here_dir, &space, NULL, NULL);
    if (health.space_known) health.free_mb = space.QuadPart / (1024 * 1024);
    ensure_dir_recursive(g_cfg.data_dir);
    health.data_writable = health_write_probe(g_cfg.data_dir);
    // Saving the channel replaces launcher.ini. Check whether Windows would
    // allow that rename, without writing to the player's existing settings.
    if (!join_path(path, PATH_CAP, g_cfg.data_dir, L"launcher.ini")) health.data_writable = 0;
    else if (file_exists(path)) {
        HANDLE prefs = CreateFileW(path, DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, 0, NULL);
        if (prefs == INVALID_HANDLE_VALUE) health.data_writable = 0;
        else CloseHandle(prefs);
        if (GetFileAttributesW(path) & FILE_ATTRIBUTE_READONLY) health.data_writable = 0;
    }
}

// Run on the repair worker, after the program files are known good. A feed
// outage must never block map verification or trigger an install/channel change.
static void health_check_feed(const wchar_t *version) {
    ui_set_status(0, 0, NULL, L"Checking the selected update channel...");
    health.checked = 1;
    UpdateFound *found = &health.found;
    int code = run_updater(1, 1, 1, 0, version, NULL, update_check_said, found);
    if ((!code && !found->current[0]) || (code == 20 && !found->version[0])) code = 15;
    health.feed_code = code;
    if (code == 20) format_wide(health.feed, 256, L"%ls available. Choose Update available to install.", found->version);
    else if (found->beta_failed) wcscpy(health.feed, L"Beta feed unavailable or incomplete. Channel unchanged.");
    else if (code) {
        InstallResult check = {0};
        format_wide(health.feed, 256, L"%ls (code %d)", install_error(code, &check), code);
    } else if (found->beta[0]) format_wide(health.feed, 256, L"Release %ls. Choose Beta for %ls.", found->current, found->beta);
    else format_wide(health.feed, 256, L"Latest %ls%ls", found->current,
                     found->beta_unavailable ? L". Beta preview unavailable" : L"");
}

static void health_programs_done(int code) {
    const InstallResult *r = &install_result;
    const wchar_t *status = code == 21 ? L"Verified" :
        code != 10 ? install_error(code, r) :
        r->fixed_version && r->fixed_updater ? L"Restored version and updater offline" :
        r->fixed_version ? L"Restored version offline" :
        r->fixed_updater ? L"Restored updater offline" : L"Restored and verified from release";
    format_wide(health.programs, 256, L"%ls (code %d)%ls%ls", status, code,
                r->damage ? L"\r\nProblem detected: " : L"", r->damage ? r->damage : L"");
    if (health.checked) {
        g_ui.update_version[0] = 0;
        free(g_ui.update_notes);
        g_ui.update_notes = NULL;
        if (health.feed_code == 20) {
            wcscpy(g_ui.update_version, health.found.version);
            g_ui.update_notes = health.found.notes;
        } else free(health.found.notes);
        health.found.notes = NULL;
    }
}

static void health_report(wchar_t report[2048]) {
    wchar_t space[64] = L"unknown";
    if (health.space_known) format_wide(space, 64, L"%llu MB", health.free_mb);
    format_wide(report, 2048,
        L"Halo 3 Reloaded / Windows / %ls\r\n"
        L"Install: %ls. Free space: %ls\r\n"
        L"Launcher settings: %ls\r\n"
        L"Program files: %ls\r\n"
        L"Updates (%ls): %ls\r\n"
        L"Game data: %ls%ls%ls%ls%ls%ls",
        health.version, g_cfg.portable_mode ? L"Portable" : health.uninstaller ? L"Installer" : L"Folder",
        space, health.data_writable ? L"Writable" : L"Check data folder permissions or read-only launcher.ini",
        health.programs, health.beta ? L"Beta" : L"Release", health.feed, health.files,
        last_update_failure,
        health.auto_off ? L"\r\nAutomatic checks disabled for this launch." : L"",
        health.other_copy ? L"\r\nWindows lists another install location. Check which shortcut you use." : L"",
        g_cfg.portable_mode && health.uninstaller ? L"\r\nBoth portable and installer markers present. Check the install folder." : L"",
        health.interrupted ? L"\r\nPrevious update folder found. Backups left in place." : L"");
}

static void health_show(HWND hwnd) {
    wchar_t report[2048];
    health_report(report);
    if (MessageBoxW(hwnd, report, L"Repair report - Copy to clipboard?", MB_YESNO | MB_ICONINFORMATION) != IDYES) return;
    size_t bytes = (wcslen(report) + 1) * sizeof(*report);
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
    void *ptr = data ? GlobalLock(data) : NULL;
    if (ptr) {
        memcpy(ptr, report, bytes);
        GlobalUnlock(data);
        if (OpenClipboard(hwnd)) {
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data)) data = NULL;
            CloseClipboard();
        }
    }
    if (data) GlobalFree(data);
    if (data || !ptr) MessageBoxW(hwnd, L"Could not copy the report. Try again.", L"Repair report", MB_ICONWARNING);
}
