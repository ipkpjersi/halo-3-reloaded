// Halo 3 launcher (Windows): a player's saves, carried between copies of the game. Included by launcher_windows.c.
//
// A player who reinstalls, or goes from the installed game (data in %LOCALAPPDATA%\halo3) to the portable one (data
// in its own folder) or back, would start with no profile and no sign-in, and would have to know which files go
// where. So the launcher:
//   - notes each copy's data folder in %LOCALAPPDATA%\halo3online\installs.txt, most recent first. Not under Recomp
//     Launcher (RECOMPLAUNCHER=1), which allows no writes outside the game's own folders; it may still read them.
//   - fills a copy that has no saves of its own from the most recently used copy that has some, once (import.log),
//     never replacing a file this copy has;
//   - brings saves in from any folder the player picks ("Import saves": another copy, its data folder, a backup),
//     replacing files of the same name, the old ones kept in import-backup-<time>;
//   - and picks the gamertag those saves are for. The game's profile is found by the exact gamertag text (its XUID is
//     a hash of it), so a launcher left on "Player 1", or a different spelling, would open a new empty profile.
// What is copied: profiles, missing campaign containers, live_account*.json and halo3.ini without the folders
// its [paths] name, which are the other copy's. A data folder named by HALO3_DATA or --data (tests, developers) is
// neither noted nor filled by itself. Everything copied is listed in import.log in the data folder.

#include <wctype.h>

#define SAVES_COPIES_MAX 10
#define SAVES_SEARCH_DEPTH 3
#define SAVES_SEARCH_DIRS 300
#define SAVES_INI_MAX (64 * 1024)
#define PROFILE_CATALOG_MAX 12  // the game takes at most 12 created profiles (PROFILE_CREATED_MAX)

// How much a data folder holds: nothing, only the built-in Player 1's, or saves for a gamertag of the player's own.
enum { SAVES_NONE, SAVES_PLAYER_ONE, SAVES_NAMED };

typedef struct {
    wchar_t root[PATH_CAP];      // the folder with the sign-ins (live_account*.json) and launcher.ini
    wchar_t profiles[PATH_CAP];  // its profiles folder, "" for none
    wchar_t ini[PATH_CAP];       // its halo3.ini, "" for none
    int     level;               // SAVES_*
    char    tag[GAMERTAG_MAX + 1];  // the gamertag the saves are for: the one used last
    FILETIME used;               // when that one was used
    char    tags[PROFILE_LIST_MAX][GAMERTAG_MAX + 1];  // every gamertag the saves are for
    int     tag_count;
} SavesFound;

typedef struct {
    int     replace;             // the player asked: a file of the same name is replaced, the old one kept
    wchar_t backup[PATH_CAP];    // <data>\import-backup-<time>, made when the first file is replaced
    int     changed;             // files copied or replaced
    int     replaced;
    int     kept;                // files this copy already had, left as they were
    int     checkpoints;
    int     profile, signin, settings;  // what was brought in (or found already here, the same)
    FILE   *log;
} SavesCopy;

static wchar_t g_saves_note[200];  // what the start of this launcher brought in, said on the ready screen

static int builtin_gamertag(const char *tag) {
    return gamertag_ieq(tag, "Player 1") || gamertag_ieq(tag, "Player 2") || gamertag_ieq(tag, "Player 3") ||
           gamertag_ieq(tag, "Player 4");
}

// The gamertag was given by --gamertag or HALO3_PROFILE_NAME, not by the launcher's own field: left alone.
static int gamertag_given(void) {
    wchar_t env[8];
    return g_cfg.profile_from_cli || GetEnvironmentVariableW(L"HALO3_PROFILE_NAME", env, 8) ||
           GetEnvironmentVariableW(L"HALO3_GAMERTAG", env, 8);
}

// No gamertag has been chosen: the game would start as its built-in Player 1.
static int gamertag_unset(void) {
    return !gamertag_given() && (!g_cfg.profile_name[0] || gamertag_ieq(g_cfg.profile_name, "Player 1"));
}

static int same_dir(const wchar_t *a, const wchar_t *b) {
    wchar_t fa[PATH_CAP], fb[PATH_CAP];
    if (!a[0] || !b[0] || !absolute_path(fa, a) || !absolute_path(fb, b)) return 0;
    size_t la = wcslen(fa), lb = wcslen(fb);
    while (la > 3 && (fa[la - 1] == L'\\' || fa[la - 1] == L'/')) fa[--la] = 0;
    while (lb > 3 && (fb[lb - 1] == L'\\' || fb[lb - 1] == L'/')) fb[--lb] = 0;
    return _wcsicmp(fa, fb) == 0;
}

// %LOCALAPPDATA%\<name>, "" without that variable.
static int local_app_path(wchar_t out[PATH_CAP], const wchar_t *name) {
    wchar_t base[PATH_CAP];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, PATH_CAP);
    out[0] = 0;
    return n && n < PATH_CAP && join_path(out, PATH_CAP, base, name);
}

// The halo3.ini the game reads with this launcher: the one the launch names, else %APPDATA%\Halo3\halo3.ini.
static int config_ini_path(wchar_t out[PATH_CAP]) {
    wchar_t base[PATH_CAP];
    DWORD n = GetEnvironmentVariableW(L"HALO3_CONFIG", out, PATH_CAP);
    if (n && n < PATH_CAP) return wcscmp(out, L"0") != 0;
    n = GetEnvironmentVariableW(L"APPDATA", base, PATH_CAP);
    out[0] = 0;
    return n && n < PATH_CAP && join_path(out, PATH_CAP, base, L"Halo3\\halo3.ini");
}

static int file_time(const wchar_t *path, FILETIME *out) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &a)) return 0;
    *out = a.ftLastWriteTime;
    return 1;
}

// A whole small file, NUL-terminated (free it), or NULL.
static char *read_whole_file(const wchar_t *path, size_t most, size_t *size) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;
    char *text = malloc(most + 1);
    size_t n = text ? fread(text, 1, most + 1, f) : 0;
    fclose(f);
    if (!text || n > most) {
        free(text);
        return NULL;
    }
    text[n] = 0;
    if (size) *size = n;
    return text;
}

static int files_same(const wchar_t *a, const wchar_t *b) {
    WIN32_FILE_ATTRIBUTE_DATA fa, fb;
    if (!GetFileAttributesExW(a, GetFileExInfoStandard, &fa) || !GetFileAttributesExW(b, GetFileExInfoStandard, &fb) ||
        fa.nFileSizeHigh != fb.nFileSizeHigh || fa.nFileSizeLow != fb.nFileSizeLow)
        return 0;
    FILE *x = _wfopen(a, L"rb"), *y = _wfopen(b, L"rb");
    int same = x && y;
    char bx[8192], by[8192];
    while (same) {
        size_t nx = fread(bx, 1, sizeof(bx), x), ny = fread(by, 1, sizeof(by), y);
        if (nx != ny || memcmp(bx, by, nx) != 0) same = 0;
        if (nx < sizeof(bx)) break;
    }
    if (x) fclose(x);
    if (y) fclose(y);
    return same;
}

// The gamertag a sign-in file is for ({"...","gamertag":"Name",...}), or 0.
static int account_gamertag(const wchar_t *path, char out[GAMERTAG_MAX + 1]) {
    char *text = read_whole_file(path, 16384, NULL);
    const char *p = text ? strstr(text, "\"gamertag\"") : NULL;
    int ok = 0;
    if (p) {
        p += 10;
        while (*p == ' ' || *p == ':') p++;
        if (*p == '"') {
            size_t n = 0;
            for (++p; *p && *p != '"' && n < GAMERTAG_MAX + 1; ++p) out[n++] = *p;
            if (*p == '"' && n <= GAMERTAG_MAX) {
                out[n] = 0;
                ok = gamertag_valid(out);
            }
        }
    }
    free(text);
    return ok;
}

// A sign-in file: live_account.json, live_account.<gamertag>.<hash>.json, and the extra players' .json.p2 and so on.
static int account_file_name(const wchar_t *name) {
    return _wcsnicmp(name, L"live_account", 12) == 0 && wcsstr(name, L".json") != NULL;
}

static int hex16_name(const wchar_t *name) {
    if (wcslen(name) != 16) return 0;
    for (int i = 0; i < 16; ++i)
        if (!iswxdigit(name[i])) return 0;
    return 1;
}

static void saves_consider(SavesFound *f, const char *tag, const FILETIME *used) {
    int level = builtin_gamertag(tag) ? SAVES_PLAYER_ONE : SAVES_NAMED;
    if (level > f->level) f->level = level;
    int listed = 0;
    for (int i = 0; i < f->tag_count; ++i) listed |= gamertag_ieq(f->tags[i], tag);
    if (!listed && f->tag_count < PROFILE_LIST_MAX) snprintf(f->tags[f->tag_count++], GAMERTAG_MAX + 1, "%s", tag);
    if (!f->tag[0] || CompareFileTime(used, &f->used) > 0) {
        snprintf(f->tag, sizeof(f->tag), "%s", tag);
        f->used = *used;
    }
}

// The created profiles listed in a catalog.txt: "<XUID, 16 hex> <gamertag>" lines. Returns -1 when it is not one.
static int read_catalog(const wchar_t *path, char xuids[][17], char tags[][GAMERTAG_MAX + 1], int most) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return -1;
    char line[128];
    int n = -1;
    if (fgets(line, sizeof(line), f) && strncmp(line, "H3PROFILES 1", 12) == 0) {
        n = 0;
        while (n < most && fgets(line, sizeof(line), f)) {
            trim_ascii(line);
            if (strlen(line) >= 18 && line[16] == ' ' && gamertag_valid(line + 17)) {
                memcpy(xuids[n], line, 16);
                xuids[n][16] = 0;
                snprintf(tags[n++], GAMERTAG_MAX + 1, "%s", line + 17);
            }
        }
    }
    fclose(f);
    return n;
}

// What a folder of saves holds (f->root and f->profiles set): f->level, and the gamertag used last.
static void saves_look(SavesFound *f) {
    f->level = SAVES_NONE;
    f->tag[0] = 0;
    f->tag_count = 0;
    ZeroMemory(&f->used, sizeof(f->used));
    wchar_t path[PATH_CAP], pattern[PATH_CAP];
    char xuids[PROFILE_LIST_MAX][17], tags[PROFILE_LIST_MAX][GAMERTAG_MAX + 1];
    int listed = 0;
    if (f->profiles[0]) {
        // A created profile is used when its settings are written; one never played still names the player.
        join_path(path, PATH_CAP, f->profiles, L"catalog.txt");
        listed = read_catalog(path, xuids, tags, PROFILE_LIST_MAX);
        for (int i = 0; i < listed; ++i) {
            FILETIME used = {0, 0};
            wchar_t name[64];
            if (format_wide(name, 64, L"%hs\\profile_settings.bin", xuids[i]) &&
                join_path(path, PATH_CAP, f->profiles, name))
                file_time(path, &used);
            saves_consider(f, tags[i], &used);
        }
        // Folders the catalog does not list: the built-in Player 1's (E000000000000001), or another's under a name
        // the launch gave it.
        WIN32_FIND_DATAW fd;
        HANDLE h = join_path(pattern, PATH_CAP, f->profiles, L"*") ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !hex16_name(fd.cFileName)) continue;
                char hex[17];
                WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, hex, sizeof(hex), NULL, NULL);
                int known = 0;
                for (int i = 0; i < listed; ++i) known |= _stricmp(xuids[i], hex) == 0;
                if (known) continue;
                if (_stricmp(hex, "E000000000000001") == 0) {
                    FILETIME used = fd.ftLastWriteTime;
                    join_path(path, PATH_CAP, f->profiles, L"E000000000000001\\profile_settings.bin");
                    file_time(path, &used);
                    saves_consider(f, "Player 1", &used);
                } else if (f->level < SAVES_PLAYER_ONE) {
                    f->level = SAVES_PLAYER_ONE;
                }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    WIN32_FIND_DATAW fd;
    HANDLE h = join_path(pattern, PATH_CAP, f->root, L"live_account*") ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !account_file_name(fd.cFileName)) continue;
            char tag[GAMERTAG_MAX + 1];
            if (join_path(path, PATH_CAP, f->root, fd.cFileName) && account_gamertag(path, tag))
                saves_consider(f, tag, &fd.ftLastWriteTime);
            else if (f->level < SAVES_PLAYER_ONE)
                f->level = SAVES_PLAYER_ONE;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // The gamertag the copy's launcher was last set to, when its saves are for it, is the one it was used with.
    char *prefs = join_path(path, PATH_CAP, f->root, L"launcher.ini") ? read_whole_file(path, 65536, NULL) : NULL;
    const char *line = prefs ? (strncmp(prefs, "profile=", 8) == 0 ? prefs : strstr(prefs, "\nprofile=")) : NULL;
    if (line) {
        char tag[64];
        line += line[0] == '\n' ? 9 : 8;
        size_t n = strcspn(line, "\r\n");
        snprintf(tag, sizeof(tag), "%.*s", (int)(n < 63 ? n : 63), line);
        for (int i = 0; i < f->tag_count; ++i)
            if (!builtin_gamertag(tag) && gamertag_ieq(f->tags[i], tag)) snprintf(f->tag, sizeof(f->tag), "%s", f->tags[i]);
    }
    free(prefs);
}

// A data folder of a copy of the game, as a source of saves, with its halo3.ini: in the folder (portable copies,
// Recomp Launcher), or for the installed game's (%LOCALAPPDATA%\halo3) %APPDATA%\Halo3\halo3.ini.
static void saves_look_data_dir(SavesFound *f, const wchar_t *dir) {
    wcsncpy(f->root, dir, PATH_CAP - 1);
    f->root[PATH_CAP - 1] = 0;
    join_path(f->profiles, PATH_CAP, dir, L"profiles");
    if (!dir_exists(f->profiles)) f->profiles[0] = 0;
    join_path(f->ini, PATH_CAP, dir, L"halo3.ini");
    wchar_t installed[PATH_CAP], base[PATH_CAP];
    if (!file_exists(f->ini)) {
        f->ini[0] = 0;
        DWORD n = GetEnvironmentVariableW(L"APPDATA", base, PATH_CAP);
        if (local_app_path(installed, L"halo3") && same_dir(dir, installed) && n && n < PATH_CAP &&
            join_path(f->ini, PATH_CAP, base, L"Halo3\\halo3.ini") && !file_exists(f->ini))
            f->ini[0] = 0;
    }
    saves_look(f);
}

// ---- copying ----

static void saves_log(SavesCopy *c, const wchar_t *fmt, ...) {
    if (!c->log) return;
    wchar_t text[PATH_CAP * 2 + 128];
    char utf8[sizeof(text) * 2];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(text, sizeof(text) / sizeof(text[0]), fmt, ap);
    va_end(ap);
    text[sizeof(text) / sizeof(text[0]) - 1] = 0;
    if (WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), NULL, NULL)) fprintf(c->log, "%s\r\n", utf8);
}

// Where a replaced file is kept: the same place under <data>\import-backup-<time>.
static int saves_backup_path(SavesCopy *c, const wchar_t *rel, wchar_t out[PATH_CAP]) {
    if (!c->backup[0]) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t name[64];
        // A second import in the same second gets a folder of its own.
        for (int n = 1; n < 100; ++n) {
            format_wide(name, 64, n == 1 ? L"import-backup-%04u%02u%02u-%02u%02u%02u" :
                                           L"import-backup-%04u%02u%02u-%02u%02u%02u-%d",
                        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, n);
            if (!join_path(c->backup, PATH_CAP, g_cfg.data_dir, name)) return 0;
            if (!dir_exists(c->backup)) break;
        }
    }
    wchar_t parent[PATH_CAP];
    if (!join_path(out, PATH_CAP, c->backup, rel)) return 0;
    parent_dir(out, parent, PATH_CAP);
    ensure_dir_recursive(parent);
    return 1;
}

// Moves a file the import replaces out of the way. Returns 0 when it could not be moved (it is then not replaced).
static int saves_set_aside(SavesCopy *c, const wchar_t *path, const wchar_t *rel) {
    wchar_t kept[PATH_CAP];
    if (!saves_backup_path(c, rel, kept) || !MoveFileExW(path, kept, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        saves_log(c, L"  could not replace %ls", rel);
        return 0;
    }
    c->replaced++;
    return 1;
}

// One file: `rel` is its name in the data folder, for the log. Returns 1 when this copy has it now.
static int saves_copy_file(SavesCopy *c, const wchar_t *src, const wchar_t *dst, const wchar_t *rel) {
    if (file_exists(dst)) {
        if (files_same(src, dst)) return 1;
        if (!c->replace) {
            c->kept++;
            saves_log(c, L"  kept this copy's own %ls", rel);
            return 0;
        }
        if (!saves_set_aside(c, dst, rel)) return 0;
        saves_log(c, L"  replaced %ls", rel);
    }
    wchar_t parent[PATH_CAP];
    parent_dir(dst, parent, PATH_CAP);
    ensure_dir_recursive(parent);
    if (!CopyFileW(src, dst, TRUE)) {
        saves_log(c, L"  could not copy %ls (Windows error %lu)", rel, GetLastError());
        return 0;
    }
    c->changed++;
    saves_log(c, L"  copied %ls", rel);
    return 1;
}

// A folder of the profiles, without its catalog.txt (merged on its own: saves_merge_catalog).
static int saves_copy_tree(SavesCopy *c, const wchar_t *src, const wchar_t *dst, const wchar_t *rel, int depth) {
    wchar_t pattern[PATH_CAP];
    WIN32_FIND_DATAW fd;
    int got = 0;
    HANDLE h = join_path(pattern, PATH_CAP, src, L"*") ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (depth == 0 && _wcsicmp(fd.cFileName, L"catalog.txt") == 0) continue;
        wchar_t s[PATH_CAP], d[PATH_CAP], r[PATH_CAP];
        if (!join_path(s, PATH_CAP, src, fd.cFileName) || !join_path(d, PATH_CAP, dst, fd.cFileName) ||
            !join_path(r, PATH_CAP, rel, fd.cFileName))
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 4) got |= saves_copy_tree(c, s, d, r, depth + 1);
        } else {
            got |= saves_copy_file(c, s, d, r);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return got;
}

// The other copy's created profiles are added to the end of this copy's list; none of this copy's are taken out,
// so the list is never replaced.
static int saves_merge_catalog(SavesCopy *c, const wchar_t *src_profiles) {
    wchar_t src[PATH_CAP], dst[PATH_CAP], tmp[PATH_CAP];
    char sx[PROFILE_LIST_MAX][17], st[PROFILE_LIST_MAX][GAMERTAG_MAX + 1];
    char dx[PROFILE_LIST_MAX][17], dt[PROFILE_LIST_MAX][GAMERTAG_MAX + 1];
    if (!join_path(src, PATH_CAP, src_profiles, L"catalog.txt") ||
        !join_path(dst, PATH_CAP, g_cfg.data_dir, L"profiles\\catalog.txt"))
        return 0;
    int sn = read_catalog(src, sx, st, PROFILE_LIST_MAX);
    if (sn <= 0) return 0;
    int dn = read_catalog(dst, dx, dt, PROFILE_LIST_MAX);
    if (dn < 0 && file_exists(dst)) {
        // A list the game cannot read either: kept aside when asked, else left alone.
        if (!c->replace || !saves_set_aside(c, dst, L"profiles\\catalog.txt")) return 0;
    }
    if (dn < 0) dn = 0;
    int added = 0, have = 1;
    for (int i = 0; i < sn; ++i) {
        int there = 0;
        for (int j = 0; j < dn; ++j) there |= _stricmp(dx[j], sx[i]) == 0 || gamertag_ieq(dt[j], st[i]);
        if (there) continue;
        if (dn >= PROFILE_CATALOG_MAX) {
            saves_log(c, L"  no room for profile %hs in this copy's list (12 at most)", st[i]);
            have = 0;
            continue;
        }
        memcpy(dx[dn], sx[i], 17);
        snprintf(dt[dn++], GAMERTAG_MAX + 1, "%s", st[i]);
        added++;
    }
    if (!added) return have;
    ensure_dir_recursive(g_cfg.data_dir);
    if (!format_wide(tmp, PATH_CAP, L"%ls.%lu.tmp", dst, GetCurrentProcessId())) return 0;
    FILE *f = _wfopen(tmp, L"wb");
    int ok = f && fprintf(f, "H3PROFILES 1\n") > 0;
    for (int i = 0; ok && i < dn; ++i) ok = fprintf(f, "%s %s\n", dx[i], dt[i]) > 0;
    if (f && fclose(f) != 0) ok = 0;
    if (!ok || !MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp);
        saves_log(c, L"  could not write profiles\\catalog.txt");
        return 0;
    }
    c->changed++;
    saves_log(c, L"  added %d profile(s) to profiles\\catalog.txt", added);
    return 1;
}

// halo3.ini as the other copy has it, but with nothing in [paths]: those name the other copy's folders. Each
// key stays, empty, which the game reads as "find it yourself".
static char *ini_without_paths(const char *text, size_t size, size_t *out_size) {
    char *out = malloc(size + 1);
    if (!out) return NULL;
    size_t o = 0;
    int in_paths = 0;
    for (size_t at = 0; at < size;) {
        size_t end = at;
        while (end < size && text[end] != '\n') end++;
        size_t len = end - at, i = 0;
        const char *line = text + at;
        while (i < len && (line[i] == ' ' || line[i] == '\t')) i++;
        size_t keep = len;
        if (i < len && line[i] == '[') {
            const char *close = memchr(line + i, ']', len - i);
            in_paths = close && close - (line + i + 1) == 5 && _strnicmp(line + i + 1, "paths", 5) == 0;
        } else if (in_paths && i < len && line[i] != ';' && line[i] != '#') {
            const char *eq = memchr(line, '=', len);
            if (eq) keep = (size_t)(eq - line) + 1;
        }
        memcpy(out + o, line, keep);
        o += keep;
        if (keep < len && line[len - 1] == '\r') out[o++] = '\r';
        if (end < size) out[o++] = '\n';
        at = end + 1;
    }
    out[o] = 0;
    *out_size = o;
    return out;
}

static int saves_copy_ini(SavesCopy *c, const wchar_t *src) {
    wchar_t dst[PATH_CAP], tmp[PATH_CAP], parent[PATH_CAP];
    if (!src[0] || !config_ini_path(dst) || same_dir(src, dst)) return 0;
    size_t size = 0, new_size = 0, old_size = 0;
    char *text = read_whole_file(src, SAVES_INI_MAX, &size);
    char *clean = text ? ini_without_paths(text, size, &new_size) : NULL;
    free(text);
    if (!clean) return 0;
    int got = 0;
    if (file_exists(dst)) {
        char *old = read_whole_file(dst, SAVES_INI_MAX, &old_size);
        int same = old && old_size == new_size && memcmp(old, clean, new_size) == 0;
        free(old);
        if (same) {
            free(clean);
            return 1;
        }
        if (!c->replace) {
            c->kept++;
            saves_log(c, L"  kept this copy's own halo3.ini");
            free(clean);
            return 0;
        }
        if (!saves_set_aside(c, dst, L"halo3.ini")) {
            free(clean);
            return 0;
        }
    }
    parent_dir(dst, parent, PATH_CAP);
    ensure_dir_recursive(parent);
    if (format_wide(tmp, PATH_CAP, L"%ls.%lu.tmp", dst, GetCurrentProcessId())) {
        FILE *f = _wfopen(tmp, L"wb");
        int ok = f && fwrite(clean, 1, new_size, f) == new_size;
        if (f && fclose(f) != 0) ok = 0;
        got = ok && MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING);
        if (!got) DeleteFileW(tmp);
    }
    if (got) c->changed++;
    saves_log(c, got ? L"  copied halo3.ini to %ls (without its [paths])" : L"  could not write %ls", dst);
    free(clean);
    return got;
}

#include "launcher_checkpoint_import.h"

// Copies the saves `from` into this copy's data folder (see the top), and writes what was done to import.log.
static void saves_bring_in(SavesCopy *c, const SavesFound *from, const wchar_t *why) {
    wchar_t log_path[PATH_CAP], here[PATH_CAP], pattern[PATH_CAP];
    ensure_dir_recursive(g_cfg.data_dir);
    if (join_path(log_path, PATH_CAP, g_cfg.data_dir, L"import.log")) c->log = _wfopen(log_path, L"ab");
    SYSTEMTIME t;
    GetLocalTime(&t);
    saves_log(c, L"%04u-%02u-%02u %02u:%02u:%02u %ls %ls", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, why,
              from->root);

    if (from->profiles[0] && join_path(here, PATH_CAP, g_cfg.data_dir, L"profiles")) {
        c->profile |= saves_copy_tree(c, from->profiles, here, L"profiles", 0);
        c->profile |= saves_merge_catalog(c, from->profiles);
        if (c->profile) saves_copy_checkpoints(c, from->root, g_cfg.data_dir);
    }
    WIN32_FIND_DATAW fd;
    HANDLE h = join_path(pattern, PATH_CAP, from->root, L"live_account*") ? FindFirstFileW(pattern, &fd)
                                                                          : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            wchar_t src[PATH_CAP], dst[PATH_CAP];
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !account_file_name(fd.cFileName) ||
                !join_path(src, PATH_CAP, from->root, fd.cFileName) ||
                !join_path(dst, PATH_CAP, g_cfg.data_dir, fd.cFileName))
                continue;
            c->signin |= saves_copy_file(c, src, dst, fd.cFileName);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    c->settings = saves_copy_ini(c, from->ini);
    if (c->backup[0]) saves_log(c, L"  replaced files are kept in %ls", c->backup);
    if (c->log) fclose(c->log);
    c->log = NULL;
}

// The launcher's gamertag becomes `tag` (and is saved), unless the launch gave one.
static void saves_take_gamertag(const char *tag) {
    if (!tag[0] || gamertag_given()) return;
    snprintf(g_cfg.profile_name, sizeof(g_cfg.profile_name), "%s", tag);
    save_launcher_prefs();
    load_launcher_prefs();  // the profile list, with the profiles just brought in
}

// "your profile, sign-in and settings"
static void saves_what(const SavesCopy *c, wchar_t *out, size_t cap) {
    const wchar_t *parts[3];
    int n = 0;
    if (c->profile) parts[n++] = c->checkpoints ? L"profile with checkpoints" : L"profile";
    if (c->signin) parts[n++] = L"sign-in";
    if (c->settings) parts[n++] = L"settings";
    if (n == 0) format_wide(out, cap, L"your saves");
    else if (n == 1) format_wide(out, cap, L"your %ls", parts[0]);
    else if (n == 2) format_wide(out, cap, L"your %ls and %ls", parts[0], parts[1]);
    else format_wide(out, cap, L"your %ls, %ls and %ls", parts[0], parts[1], parts[2]);
}

// ---- the copies of the game on this PC ----

static wchar_t g_copies[SAVES_COPIES_MAX][PATH_CAP];

static int read_copies(void) {
    wchar_t path[PATH_CAP];
    int n = 0;
    char *text = local_app_path(path, L"halo3online\\installs.txt") ? read_whole_file(path, 65536, NULL) : NULL;
    for (char *line = text, *next; line && *line && n < SAVES_COPIES_MAX; line = next) {
        next = line + strcspn(line, "\r\n");
        if (*next) *next++ = 0;
        while (*next == '\r' || *next == '\n') next++;
        if (line[0] && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line, -1, g_copies[n], PATH_CAP)) n++;
    }
    free(text);
    return n;
}

// This copy's data folder goes first in installs.txt; folders that are gone are dropped.
static void note_this_copy(void) {
    wchar_t managed[2], dir[PATH_CAP], path[PATH_CAP], tmp[PATH_CAP];
    if (GetEnvironmentVariableW(L"RECOMPLAUNCHER", managed, 2) == 1 && managed[0] == L'1') return;
    if (!local_app_path(dir, L"halo3online") || !join_path(path, PATH_CAP, dir, L"installs.txt") ||
        !format_wide(tmp, PATH_CAP, L"%ls.%lu.tmp", path, GetCurrentProcessId()))
        return;
    int n = read_copies();
    ensure_dir_recursive(dir);
    FILE *f = _wfopen(tmp, L"wb");
    if (!f) return;
    char utf8[PATH_CAP * 4];
    int ok = WideCharToMultiByte(CP_UTF8, 0, g_cfg.data_dir, -1, utf8, sizeof(utf8), NULL, NULL) &&
             fprintf(f, "%s\n", utf8) > 0;
    for (int i = 0, kept = 1; ok && i < n && kept < SAVES_COPIES_MAX; ++i) {
        int dup = same_dir(g_copies[i], g_cfg.data_dir);
        for (int j = 0; j < i; ++j) dup |= same_dir(g_copies[i], g_copies[j]);
        if (dup || !dir_exists(g_copies[i])) continue;
        ok = WideCharToMultiByte(CP_UTF8, 0, g_copies[i], -1, utf8, sizeof(utf8), NULL, NULL) &&
             fprintf(f, "%s\n", utf8) > 0;
        kept++;
    }
    if (fclose(f) != 0) ok = 0;
    if (!ok || !MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp);
}

// At start: a copy with no saves of its own is filled from another copy, once; the copy is noted; and a launcher
// still on "Player 1" takes the gamertag of the saves this copy has, the one used last.
static void saves_at_start(void) {
    static SavesFound here, other, best;
    wchar_t log_path[PATH_CAP], installed[PATH_CAP];
    saves_look_data_dir(&here, g_cfg.data_dir);
    if (!g_cfg.data_chosen && join_path(log_path, PATH_CAP, g_cfg.data_dir, L"import.log") && !file_exists(log_path) &&
        here.level < SAVES_NAMED) {
        int n = read_copies();
        if (local_app_path(installed, L"halo3") && n < SAVES_COPIES_MAX) wcscpy(g_copies[n++], installed);
        best.level = SAVES_NONE;
        for (int i = 0; i < n; ++i) {
            if (same_dir(g_copies[i], g_cfg.data_dir) || !dir_exists(g_copies[i])) continue;
            saves_look_data_dir(&other, g_copies[i]);
            if (other.level > best.level) best = other;
        }
        if (best.level > here.level) {
            SavesCopy copy;
            ZeroMemory(&copy, sizeof(copy));
            saves_bring_in(&copy, &best, L"brought in from the other copy at");
            if (copy.changed) {
                wchar_t what[64];
                saves_what(&copy, what, 64);
                format_wide(g_saves_note, 200, L"Brought in %ls from your other copy of Halo 3.", what);
                if (gamertag_unset() && !builtin_gamertag(best.tag)) saves_take_gamertag(best.tag);
                saves_look_data_dir(&here, g_cfg.data_dir);
            }
        }
    }
    if (!g_cfg.data_chosen) note_this_copy();
    if (gamertag_unset() && here.tag[0] && !builtin_gamertag(here.tag)) saves_take_gamertag(here.tag);
}

// ---- "Import saves" ----

// Folders not worth looking in for saves: the game's own big ones, and Windows'.
static int saves_skip_dir(const WIN32_FIND_DATAW *fd) {
    static const wchar_t *const skip[] = { L"maps", L"bin", L"disc", L"dlc", L"shaders", L"content", L"cache0",
        L"cache1", L"bink", L"fonts", L"bot_logs", L"bot_maps", L"bot_training", L"launcher-dlc", L"Windows",
        L"Program Files", L"Program Files (x86)", L"$Recycle.Bin", L"node_modules", L".git" };
    if (fd->dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM)) return 1;
    if (wcscmp(fd->cFileName, L".") == 0 || wcscmp(fd->cFileName, L"..") == 0) return 1;
    if (_wcsnicmp(fd->cFileName, L"import-backup-", 14) == 0) return 1;
    for (size_t i = 0; i < sizeof(skip) / sizeof(skip[0]); ++i)
        if (_wcsicmp(fd->cFileName, skip[i]) == 0) return 1;
    return 0;
}

// The saves in a folder: one with a profiles folder or sign-ins in it, or a profiles folder itself.
static void saves_look_folder(SavesFound *f, const wchar_t *dir) {
    wchar_t catalog[PATH_CAP];
    const wchar_t *name = wcsrchr(dir, L'\\');
    join_path(catalog, PATH_CAP, dir, L"catalog.txt");
    if (file_exists(catalog) || (name && _wcsicmp(name + 1, L"profiles") == 0)) {
        // The profiles folder was chosen: the sign-ins and settings are beside it, if anywhere.
        wcscpy(f->profiles, dir);
        parent_dir(dir, f->root, PATH_CAP);
        join_path(f->ini, PATH_CAP, f->root, L"halo3.ini");
        if (!file_exists(f->ini)) f->ini[0] = 0;
        saves_look(f);
        return;
    }
    saves_look_data_dir(f, dir);
}

// Looks through `folder` and the folders in it, a few levels down, for saves: the folder with the most (a gamertag
// of the player's own before Player 1's alone), nearest the top. This copy's own data folder is not one.
static int saves_find(const wchar_t *folder, SavesFound *best) {
    wchar_t (*queue)[PATH_CAP] = malloc(sizeof(*queue) * SAVES_SEARCH_DIRS);
    unsigned char *depth = malloc(SAVES_SEARCH_DIRS);
    static SavesFound f;
    int head = 0, tail = 0;
    best->level = SAVES_NONE;
    if (!queue || !depth || !absolute_path(queue[tail], folder)) goto done;
    depth[tail++] = 0;
    while (head < tail) {
        const wchar_t *dir = queue[head];
        int d = depth[head++];
        if (!same_dir(dir, g_cfg.data_dir)) {
            ZeroMemory(&f, sizeof(f));
            saves_look_folder(&f, dir);
            if (f.level > best->level) *best = f;
            if (best->level == SAVES_NAMED) break;
        }
        if (d >= SAVES_SEARCH_DEPTH) continue;
        wchar_t pattern[PATH_CAP];
        WIN32_FIND_DATAW fd;
        HANDLE h = join_path(pattern, PATH_CAP, dir, L"*") ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || saves_skip_dir(&fd) || tail >= SAVES_SEARCH_DIRS) continue;
            if (join_path(queue[tail], PATH_CAP, dir, fd.cFileName)) depth[tail++] = (unsigned char)(d + 1);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // The installed game's folder (Halo3.exe, no portable.txt) keeps its saves in %LOCALAPPDATA%\halo3.
    if (best->level == SAVES_NONE) {
        wchar_t exe[PATH_CAP], portable[PATH_CAP], installed[PATH_CAP];
        if (join_path(exe, PATH_CAP, folder, L"Halo3.exe") && file_exists(exe) &&
            join_path(portable, PATH_CAP, folder, L"portable.txt") && !file_exists(portable) &&
            local_app_path(installed, L"halo3") && dir_exists(installed) && !same_dir(installed, g_cfg.data_dir))
            saves_look_data_dir(best, installed);
    }
done:
    free(queue);
    free(depth);
    return best->level != SAVES_NONE;
}

// "Import saves" with the folder the player chose. Says what happened in `out`; returns 1 when anything came in.
static int saves_import(const wchar_t *folder, wchar_t *out, size_t cap) {
    static SavesFound from;
    ZeroMemory(&from, sizeof(from));
    if (same_dir(folder, g_cfg.data_dir)) {
        format_wide(out, cap, L"That is this copy’s own data folder. Choose another copy of the game, or your backup.");
        return 0;
    }
    if (!saves_find(folder, &from)) {
        format_wide(out, cap, L"No profile or sign-in was found in that folder. Choose the game’s folder, its data "
                              L"folder, or your backup.");
        return 0;
    }
    SavesCopy copy;
    ZeroMemory(&copy, sizeof(copy));
    copy.replace = 1;
    saves_bring_in(&copy, &from, L"imported from");
    wchar_t what[64];
    saves_what(&copy, what, 64);
    // The gamertag is the imported saves': the game finds the profile by its exact spelling.
    if (from.tag[0] && !builtin_gamertag(from.tag)) saves_take_gamertag(from.tag);
    else load_launcher_prefs();
    if (!copy.changed && !copy.replaced)
        format_wide(out, cap, copy.profile || copy.signin ? L"This copy already has those saves." :
                              L"Nothing could be brought in from that folder. import.log in the data folder says why.");
    else if (copy.replaced)
        format_wide(out, cap, L"Brought in %ls. Files it replaced are kept in the data folder, in %ls.", what,
                    wcsrchr(copy.backup, L'\\') ? wcsrchr(copy.backup, L'\\') + 1 : copy.backup);
    else
        format_wide(out, cap, L"Brought in %ls.", what);
    return copy.changed || copy.replaced;
}

// ---- the spelling of a gamertag ----

static int spelling_in_accounts(const wchar_t *dir, char *tag) {
    wchar_t pattern[PATH_CAP], path[PATH_CAP];
    WIN32_FIND_DATAW fd;
    int found = 0;
    HANDLE h = join_path(pattern, PATH_CAP, dir, L"live_account*") ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char saved[GAMERTAG_MAX + 1];
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && account_file_name(fd.cFileName) &&
            join_path(path, PATH_CAP, dir, fd.cFileName) && account_gamertag(path, saved) && gamertag_ieq(saved, tag)) {
            strcpy(tag, saved);
            found = 1;
        }
    } while (!found && FindNextFileW(h, &fd));
    FindClose(h);
    return found;
}

// A gamertag typed with other capitals than a profile or sign-in on this PC has is that one's: the game would
// otherwise make a new, empty profile for the new spelling.
static void saved_gamertag_spelling(char *tag) {
    for (int i = 0; i < g_cfg.profile_count; ++i) {
        if (gamertag_ieq(g_cfg.profiles[i], tag)) {
            strcpy(tag, g_cfg.profiles[i]);
            return;
        }
    }
    wchar_t shared[PATH_CAP];
    DWORD n = GetEnvironmentVariableW(L"HALO_ONLINE_ACCOUNTS", shared, PATH_CAP);
    if (spelling_in_accounts(g_cfg.data_dir, tag)) return;
    if ((n && n < PATH_CAP) || local_app_path(shared, L"halo3online\\accounts")) spelling_in_accounts(shared, tag);
}
