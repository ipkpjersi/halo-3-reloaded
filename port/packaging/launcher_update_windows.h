// The launcher's updater: looks for a newer release, downloads and checks it, and puts it in place. Included
// by launcher_windows.c. run_updater answers with
//    0  nothing to do                         10  a new version, or the repaired files, are in place
//   11  the release list could not be read    12  a newer version exists but could not be installed
//   13  a test build, which is never updated  14  cancelled before anything was replaced
//   20  (looking only) a newer version        21  (repair) the program files are intact
//   23  Halo Reloaded has taken over
// Without `report` every failure is 0, so the game starts as it is. With it, `said` hears what happens, a line
// at a time:
//   LATEST <version>          a newer release was found
//   CURRENT <version>         this copy is as new as the newest release it follows
//   BETA <version>            a manual look at the releases found a newer beta. Never a request to install it
//   BETA_UNAVAILABLE          the release is current, but the beta could not be looked up
//   NOTES <text>              what the release notes say, as plain text over several lines
//   PROGRESS <0..100> <text>  how far along it is
//   INSTALLING                files are being replaced: from here on a cancel is ignored
//   ISSUE, DAMAGE, FIXED      machine-readable causes (install_error in launcher_health_windows.h)
//
// The beta is the repository's pre-releases, tagged vX.Y.Z-beta.<n>. A copy that follows it gets the newest of
// them, or the release once that has gone past them. Other copies follow the releases only, and a copy that
// runs a beta build is moved back to the release.
//
// Tests: HALO3_UPDATE_REPO, HALO3_UPDATE_API_URL, HALO3_UPDATE_BETA_API_URL and HALO3_UPDATE_WEB_URL name other
// places to look. A release list given by HALO3_UPDATE_API_URL is the only source unless the others are set too.
#include <bcrypt.h>
#include <winhttp.h>

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

#define UPDATE_PAGE_MS   3000   // looking must not hold up the game: the whole request, name lookup included
#define UPDATE_IDLE_MS   60000  // a download may take as long as it needs, but not stand still this long
#define UPDATE_PAGE_CAP  (4u << 20)
#define UPDATE_CHUNK     65536u
#define UPDATE_URL_CAP   2048
#define UPDATE_NOTES_CAP 6000
#define UPDATE_FILE_CAP    (512u << 20)   // one file of a package, unpacked
#define UPDATE_PACKAGE_CAP (512LL << 20)  // for a release that does not say how big it is. Real ones are 20 to 30 MB

typedef struct {
    int force, report, check_only, repair, beta;
    const wchar_t *version;
    HANDLE cancel;
    void (*said)(const char *line, void *ctx);
    void *ctx;
    const char *stage;      // what a failure from here on is reported as; NULL when it already has been
    int cancelled;
    int restored;           // a repair put embedded files back
    wchar_t api_url[UPDATE_URL_CAP], web_url[UPDATE_URL_CAP], beta_url[UPDATE_URL_CAP];
} Updater;

static void update_say(const Updater *u, const char *fmt, ...) {
    char line[1024];
    if (!u->report || !u->said) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    line[sizeof(line) - 1] = 0;
    u->said(line, u->ctx);
}

static int update_cancelled(Updater *u) {
    if (u->cancel && WaitForSingleObject(u->cancel, 0) == WAIT_OBJECT_0) u->cancelled = 1;
    return u->cancelled;
}

// ---- versions ------------------------------------------------------------------------------------------

// A release "v1.2.3" (or a build made a few commits after one, "v1.2.3-4-gabc1234"), or a beta build
// "v1.2.3-<line>.<n>". `line` is the line of beta builds, "" for a release.
typedef struct {
    int number[4];
    char line[17];
    int build;
} BuildVersion;

static const char *read_number(const char *s, int *value) {
    long long n = 0;
    if (*s < '0' || *s > '9') return NULL;
    for (; *s >= '0' && *s <= '9'; ++s) {
        n = n * 10 + (*s - '0');
        if (n > 0x7FFFFFFF) return NULL;
    }
    *value = (int)n;
    return s;
}

static int parse_version(const char *s, BuildVersion *v) {
    memset(v, 0, sizeof(*v));
    if (*s == 'v') ++s;
    for (int i = 0; i < 3; ++i) {
        if (i && *s++ != '.') return 0;
        s = read_number(s, &v->number[i]);
        if (!s) return 0;
    }
    if (!*s || !strcmp(s, "-dirty")) return 1;
    if (*s++ != '-') return 0;
    if (*s >= '0' && *s <= '9') {
        s = read_number(s, &v->number[3]);
        if (!s || s[0] != '-' || s[1] != 'g') return 0;
        s += 2;
        size_t hex = strspn(s, "0123456789abcdefABCDEF");
        return hex && (!s[hex] || !strcmp(s + hex, "-dirty"));
    }
    size_t n = strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789");
    if (!n || n >= sizeof(v->line) || s[n] != '.') return 0;
    memcpy(v->line, s, n);
    s += n + 1;
    size_t digits = strspn(s, "0123456789");
    return digits && digits <= 5 && !s[digits] && read_number(s, &v->build) != NULL;
}

static int parse_version_wide(const wchar_t *text, BuildVersion *v) {
    char s[128];
    return WideCharToMultiByte(CP_UTF8, 0, text, -1, s, sizeof(s), NULL, NULL) && parse_version(s, v);
}

static int compare_numbers(const BuildVersion *a, const BuildVersion *b) {
    for (int i = 0; i < 4; ++i)
        if (a->number[i] != b->number[i]) return a->number[i] < b->number[i] ? -1 : 1;
    return 0;
}

// Whether `want` should take the place of `have`. Within one line of builds only a newer one does. Across
// lines it always does: `want` is then the newest build of what this copy follows, which is how a player
// moves on to a beta and, whatever the numbers say, back to the release.
static int version_replaces(const BuildVersion *have, const BuildVersion *want) {
    int order = compare_numbers(want, have);
    if (strcmp(have->line, want->line)) return 1;
    return order ? order > 0 : want->build > have->build;
}

// Whether `a` is further on than `b`. A release is further on than the betas that led up to it.
static int version_ahead(const BuildVersion *a, const BuildVersion *b) {
    int order = compare_numbers(a, b);
    if (order) return order > 0;
    return strcmp(a->line, b->line) ? !a->line[0] : a->build > b->build;
}

// ---- files ---------------------------------------------------------------------------------------------

typedef struct {
    BCRYPT_ALG_HANDLE algorithm;
    BCRYPT_HASH_HANDLE hash;
} Sha256;

static void sha256_close(Sha256 *h) {
    if (h->hash) BCryptDestroyHash(h->hash);
    if (h->algorithm) BCryptCloseAlgorithmProvider(h->algorithm, 0);
    memset(h, 0, sizeof(*h));
}

static int sha256_open(Sha256 *h) {
    memset(h, 0, sizeof(*h));
    if (BCryptOpenAlgorithmProvider(&h->algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) >= 0 &&
        BCryptCreateHash(h->algorithm, &h->hash, NULL, 0, NULL, 0, 0) >= 0) return 1;
    sha256_close(h);
    return 0;
}

static int sha256_add(Sha256 *h, const void *data, DWORD size) {
    return BCryptHashData(h->hash, (PUCHAR)data, size, 0) >= 0;
}

static int sha256_finish(Sha256 *h, char hex[65]) {
    unsigned char digest[32];
    int ok = BCryptFinishHash(h->hash, digest, sizeof(digest), 0) >= 0;
    for (int i = 0; ok && i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", digest[i]);
    sha256_close(h);
    return ok;
}

static int sha256_handle(HANDLE f, char hex[65]) {
    Sha256 h;
    unsigned char *chunk = malloc(UPDATE_CHUNK);
    DWORD got = 0;
    int ok = chunk && sha256_open(&h);
    if (ok) {
        while ((ok = ReadFile(f, chunk, UPDATE_CHUNK, &got, NULL)) != 0 && got)
            if (!(ok = sha256_add(&h, chunk, got))) break;
        if (ok) ok = sha256_finish(&h, hex);
        else sha256_close(&h);
    }
    free(chunk);
    return ok;
}

static int sha256_file(const wchar_t *path, char hex[65]) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = sha256_handle(f, hex);
    CloseHandle(f);
    return ok;
}

static void close_held(HANDLE *held) {
    if (*held != INVALID_HANDLE_VALUE) CloseHandle(*held);
    *held = INVALID_HANDLE_VALUE;
}

// Virus scanners open new files for a moment, and nobody else can use them until they are done.
static int held_by_another(DWORD error) {
    return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_ACCESS_DENIED;
}

// Checks a finished download. While the handle it gives is open nobody can write to the file, move it or put
// another in its place, so what is used later is what was checked here. The file on the disk is what counts, not
// what came over the wire. u->stage says what was wrong.
static HANDLE hold_checked(Updater *u, const wchar_t *path, const char *want) {
    char hash[65];
    HANDLE f;
    u->stage = "held";
    for (int tries = 0;; ++tries) {
        f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
        if (f != INVALID_HANDLE_VALUE || tries == 25 || !held_by_another(GetLastError()) || update_cancelled(u)) break;
        Sleep(200);
    }
    if (f == INVALID_HANDLE_VALUE) return f;
    u->stage = "checksum";
    if (!sha256_handle(f, hash) || strcmp(hash, want)) close_held(&f);
    return f;
}

// Renames a file or folder of the install, for up to 2 seconds if something has it open.
static int move_item(const wchar_t *from, const wchar_t *to, DWORD flags) {
    for (int tries = 0;; ++tries) {
        if (MoveFileExW(from, to, flags)) return 1;
        if (tries == 10 || !held_by_another(GetLastError())) return 0;
        Sleep(200);
    }
}

// The whole package, or NULL. From malloc.
static unsigned char *read_package(const wchar_t *path, size_t *size) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER length;
    unsigned char *data = NULL;
    if (GetFileSizeEx(f, &length) && length.QuadPart > 0 && length.QuadPart < 0x7FFFFFFF) data = malloc((size_t)length.QuadPart);
    size_t at = 0;
    while (data && at < (size_t)length.QuadPart) {
        size_t left = (size_t)length.QuadPart - at;
        DWORD got = 0;
        if (!ReadFile(f, data + at, left > (1u << 24) ? 1u << 24 : (DWORD)left, &got, NULL) || !got) {
            free(data);
            data = NULL;
        }
        at += got;
    }
    CloseHandle(f);
    *size = at;
    return data;
}

static int write_all(HANDLE f, const void *data, size_t size) {
    const char *at = data;
    while (size) {
        DWORD put = 0;
        if (!WriteFile(f, at, size > (1u << 24) ? 1u << 24 : (DWORD)size, &put, NULL) || !put) return 0;
        at += put;
        size -= put;
    }
    return 1;
}

static int write_new_file(const wchar_t *path, const void *data, size_t size) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = write_all(f, data, size);
    return CloseHandle(f) && ok;
}

static int path_exists(const wchar_t *path) {
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

// Deletes a file, or a folder and what is in it. A link is removed, never what it leads to.
static int remove_tree(const wchar_t *path) {
    DWORD a = GetFileAttributesW(path);
    if (a == INVALID_FILE_ATTRIBUTES) return 1;
    if (a & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(path, a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(path);
    if (!(a & FILE_ATTRIBUTE_REPARSE_POINT)) {
        wchar_t *child = malloc(PATH_CAP * sizeof(*child));
        WIN32_FIND_DATAW item;
        HANDLE scan = child && join_path(child, PATH_CAP, path, L"*") ? FindFirstFileW(child, &item)
                                                                      : INVALID_HANDLE_VALUE;
        if (scan != INVALID_HANDLE_VALUE) {
            do {
                if (wcscmp(item.cFileName, L".") && wcscmp(item.cFileName, L"..") &&
                    join_path(child, PATH_CAP, path, item.cFileName))
                    remove_tree(child);
            } while (FindNextFileW(scan, &item));
            FindClose(scan);
        }
        free(child);
    }
    return RemoveDirectoryW(path);
}

// Copies the files of `from` that `to` does not have. `skip` is one file name to leave behind.
static int copy_missing(const wchar_t *from, const wchar_t *to, const wchar_t *skip) {
    CreateDirectoryW(to, NULL);
    if (!dir_exists(to)) return 0;
    wchar_t *src = malloc(2 * PATH_CAP * sizeof(*src)), *dst = src ? src + PATH_CAP : NULL;
    WIN32_FIND_DATAW item;
    HANDLE scan = src && join_path(src, PATH_CAP, from, L"*") ? FindFirstFileW(src, &item) : INVALID_HANDLE_VALUE;
    int ok = scan != INVALID_HANDLE_VALUE;
    if (ok) {
        do {
            if (!wcscmp(item.cFileName, L".") || !wcscmp(item.cFileName, L"..") ||
                (skip && !_wcsicmp(item.cFileName, skip))) continue;
            ok = join_path(src, PATH_CAP, from, item.cFileName) && join_path(dst, PATH_CAP, to, item.cFileName);
            if (!ok) break;
            if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok = file_exists(dst) || copy_missing(src, dst, NULL);
            else if (!path_exists(dst)) ok = CopyFileW(src, dst, TRUE);
        } while (ok && FindNextFileW(scan, &item));
        // Only this means that was everything. What was missed would be lost with the old folder.
        if (ok && GetLastError() != ERROR_NO_MORE_FILES) ok = 0;
        FindClose(scan);
    }
    free(src);
    return ok;
}

static int read_version_file(const wchar_t *root, wchar_t text[128], BuildVersion *v) {
    wchar_t path[PATH_CAP];
    text[0] = 0;
    if (join_path(path, PATH_CAP, root, L"VERSION")) read_small_text_file(path, text, 128);
    return text[0] && parse_version_wide(text, v);
}

// ---- downloads -----------------------------------------------------------------------------------------

// WinHTTP runs on its own threads here, so a name lookup or a stalled server can be given up on at once.
// It may still write to this until it says the request is closed, so the two are only ever freed together.
typedef struct {
    HANDLE done, closed;
    DWORD error, got;
    unsigned char chunk[UPDATE_CHUNK];
} HttpState;

typedef struct {
    HINTERNET session, connection, request;
    HttpState *state;
    HANDLE cancel;
    DWORD status;
    long long length;  // -1 when the server did not say
    wchar_t location[UPDATE_URL_CAP];
} Http;

static void CALLBACK http_event(HINTERNET handle, DWORD_PTR ctx, DWORD status, LPVOID info, DWORD size) {
    HttpState *state = (HttpState *)ctx;
    (void)handle;
    if (!state) return;
    switch (status) {
    case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
        state->error = ((WINHTTP_ASYNC_RESULT *)info)->dwError;
        SetEvent(state->done);
        break;
    case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
        state->got = size;
        SetEvent(state->done);
        break;
    case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
    case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
        SetEvent(state->done);
        break;
    case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:
        SetEvent(state->closed);
        break;
    }
}

// `started` is what the WinHTTP call returned. Waits until `deadline` for it to finish.
static int http_wait(Http *h, BOOL started, ULONGLONG deadline) {
    if (!started) return 0;
    HANDLE events[2] = { h->state->done, h->cancel };
    ULONGLONG now = GetTickCount64();
    DWORD wait = now < deadline ? (DWORD)(deadline - now) : 0;
    return WaitForMultipleObjects(h->cancel ? 2 : 1, events, FALSE, wait) == WAIT_OBJECT_0 && !h->state->error;
}

static void http_close(Http *h) {
    if (h->request) {
        WinHttpCloseHandle(h->request);
        // Not in 10 seconds: leave the state behind rather than free what WinHTTP still holds.
        if (WaitForSingleObject(h->state->closed, 10000) != WAIT_OBJECT_0) h->state = NULL;
    }
    if (h->connection) WinHttpCloseHandle(h->connection);
    if (h->session) WinHttpCloseHandle(h->session);
    if (h->state) {
        if (h->state->done) CloseHandle(h->state->done);
        if (h->state->closed) CloseHandle(h->state->closed);
        free(h->state);
    }
    memset(h, 0, sizeof(*h));
}

static int url_scheme(const wchar_t *url) {
    return !_wcsnicmp(url, L"https://", 8) ? 2 : !_wcsnicmp(url, L"http://", 7) ? 1 : 0;
}

// Asks for `url` and reads the headers of the answer. WinHTTP itself never goes on from https to http.
static int http_open(Http *h, const wchar_t *url, const wchar_t *accept, int follow, HANDLE cancel, ULONGLONG deadline) {
    memset(h, 0, sizeof(*h));
    h->cancel = cancel;
    h->length = -1;
    wchar_t host[256], path[UPDATE_URL_CAP];
    URL_COMPONENTS parts;
    ZeroMemory(&parts, sizeof(parts));
    parts.dwStructSize = sizeof(parts);
    parts.lpszHostName = host;
    parts.dwHostNameLength = 256;
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = UPDATE_URL_CAP;  // the query stays part of the path
    if (!url_scheme(url) || !WinHttpCrackUrl(url, 0, 0, &parts)) return 0;

    h->state = calloc(1, sizeof(*h->state));
    if (!h->state) return 0;
    h->state->done = CreateEventW(NULL, FALSE, FALSE, NULL);
    h->state->closed = CreateEventW(NULL, TRUE, FALSE, NULL);
    // The proxy set in Windows is used. Before Windows 8.1 only the machine-wide one can be asked for.
    h->session = WinHttpOpen(L"halo3-pc-updater", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, WINHTTP_FLAG_ASYNC);
    if (!h->session)
        h->session = WinHttpOpen(L"halo3-pc-updater", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, WINHTTP_FLAG_ASYNC);
    // GitHub wants TLS 1.2, which older Windows has but does not offer unasked.
    DWORD tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (h->session && !WinHttpSetOption(h->session, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls))) {
        tls = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(h->session, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof(tls));
    }
    if (!h->state->done || !h->state->closed || !h->session ||
        WinHttpSetStatusCallback(h->session, http_event, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES,
                                 0) == WINHTTP_INVALID_STATUS_CALLBACK) return 0;
    h->connection = WinHttpConnect(h->session, host, parts.nPort, 0);
    if (!h->connection) return 0;
    const wchar_t *types[] = { accept, NULL };
    HINTERNET request = WinHttpOpenRequest(h->connection, L"GET", path, NULL, WINHTTP_NO_REFERER, types,
                                           parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!request) return 0;
    DWORD_PTR ctx = (DWORD_PTR)h->state;
    DWORD off = WINHTTP_DISABLE_REDIRECTS;
    if (!WinHttpSetOption(request, WINHTTP_OPTION_CONTEXT_VALUE, &ctx, sizeof(ctx))) {
        WinHttpCloseHandle(request);
        return 0;
    }
    h->request = request;  // from here on it reports its own closing
    if (!follow && !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off))) return 0;

    if (!http_wait(h, WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, ctx), deadline) ||
        !http_wait(h, WinHttpReceiveResponse(request, NULL), deadline)) return 0;
    DWORD size = sizeof(h->status);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &h->status, &size, NULL)) return 0;
    wchar_t length[32];
    size = sizeof(length);
    if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, NULL, length, &size, NULL)) h->length = _wtoi64(length);
    size = sizeof(h->location);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, NULL, h->location, &size, NULL)) h->location[0] = 0;
    return 1;
}

// The next piece of the answer, in h->state->chunk. 0 when it broke off; *got is 0 at the end.
static int http_read(Http *h, DWORD *got, ULONGLONG deadline) {
    h->state->got = 0;
    int ok = http_wait(h, WinHttpReadData(h->request, h->state->chunk, UPDATE_CHUNK, NULL), deadline);
    *got = ok ? h->state->got : 0;
    return ok;
}

// One page as text, or NULL when it could not be read within `ms`. Without `follow`, *location is where it
// forwards to.
static char *get_page_within(const wchar_t *url, const wchar_t *accept, int follow, wchar_t *location, HANDLE cancel,
                             DWORD ms) {
    Http h;
    ULONGLONG deadline = GetTickCount64() + ms;
    char *text = NULL;
    size_t size = 0;
    if (location) location[0] = 0;
    int ok = http_open(&h, url, accept, follow, cancel, deadline) &&
             (location ? h.status < 400 : h.status >= 200 && h.status < 300);
    while (ok) {
        DWORD got;
        if (!http_read(&h, &got, deadline) || size + got > UPDATE_PAGE_CAP) {
            ok = 0;
            break;
        }
        char *more = realloc(text, size + got + 1);
        if (!more) {
            ok = 0;
            break;
        }
        text = more;
        memcpy(text + size, h.state->chunk, got);
        size += got;
        text[size] = 0;
        if (!got) break;
    }
    if (ok && h.length >= 0 && (unsigned long long)h.length != size) ok = 0;
    if (ok && location) wcscpy(location, h.location);
    http_close(&h);
    if (!ok) {
        free(text);
        text = NULL;
    }
    return text;
}

static char *get_page(const wchar_t *url, const wchar_t *accept, int follow, wchar_t *location) {
    return get_page_within(url, accept, follow, location, NULL, UPDATE_PAGE_MS);
}

// Downloads `url` to a new file. `total` is its size if known. `span` percent of the progress bar are its own,
// and `label` says what is being fetched. 0 when it failed or was cancelled; what was written is left behind.
static int download_file(Updater *u, const wchar_t *url, const wchar_t *path, long long total, long long cap,
                         int span, const char *label, char hash[65]) {
    Http h;
    Sha256 sha;
    long long done = 0;
    ULONGLONG shown = 0;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    int hashing = sha256_open(&sha);
    int ok = http_open(&h, url, L"application/octet-stream", 1, u->cancel, GetTickCount64() + UPDATE_IDLE_MS) &&
             h.status == 200 && hashing;
    if (ok && h.length > 0) total = h.length;
    if (ok && cap && h.length > cap) ok = 0;
    if (ok && label) update_say(u, "PROGRESS 0 %s", label);
    while (ok) {
        DWORD got;
        ok = http_read(&h, &got, GetTickCount64() + UPDATE_IDLE_MS);
        if (!ok || !got) break;
        done += got;
        ok = !update_cancelled(u) && (!cap || done <= cap) && write_all(file, h.state->chunk, got) && sha256_add(&sha, h.state->chunk, got);
        if (ok && label && GetTickCount64() - shown >= 200) {
            shown = GetTickCount64();
            if (total > 0) {
                int pct = (int)(span * done / total);
                update_say(u, "PROGRESS %d %s (%lld of %lld MB)", pct > span ? span : pct, label, done >> 20,
                           (total + (1 << 20) - 1) >> 20);
            } else {
                update_say(u, "PROGRESS 0 %s (%lld MB)", label, done >> 20);
            }
        }
    }
    // A connection that breaks off can look like the end of the file.
    if (ok && h.length >= 0 && done != h.length) ok = 0;
    http_close(&h);
    if (hashing) {
        if (ok) ok = sha256_finish(&sha, hash);
        else sha256_close(&sha);
    }
    if (!CloseHandle(file)) ok = 0;
    if (update_cancelled(u)) ok = 0;
    return ok;
}

// ---- release lists -------------------------------------------------------------------------------------

// A reader for the JSON GitHub sends. It walks the text in place: `at` is the next character, NULL once the
// text turned out not to be JSON.
typedef struct { const char *at; int depth; } Json;

static char json_next(Json *j) {
    if (!j->at) return 0;
    j->at += strspn(j->at, " \t\r\n");
    return *j->at;
}

static int json_take(Json *j, char c) {
    if (json_next(j) != c || !c) return 0;
    ++j->at;
    return 1;
}

static int json_hex4(const char *s, unsigned *value) {
    *value = 0;
    for (int i = 0; i < 4; ++i) {
        char c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return 0;
        *value = *value * 16 + (unsigned)d;
    }
    return 1;
}

static size_t put_utf8(char *out, unsigned c) {
    if (c < 0x80) { out[0] = (char)c; return 1; }
    if (c < 0x800) { out[0] = (char)(0xC0 | c >> 6); out[1] = (char)(0x80 | (c & 63)); return 2; }
    if (c < 0x10000) {
        out[0] = (char)(0xE0 | c >> 12); out[1] = (char)(0x80 | (c >> 6 & 63)); out[2] = (char)(0x80 | (c & 63));
        return 3;
    }
    out[0] = (char)(0xF0 | c >> 18); out[1] = (char)(0x80 | (c >> 12 & 63));
    out[2] = (char)(0x80 | (c >> 6 & 63)); out[3] = (char)(0x80 | (c & 63));
    return 4;
}

// The string at `at`, into `out` when it fits there ("" when not), and from malloc into *whole when asked.
static int json_string(Json *j, char *out, size_t cap, char **whole) {
    if (cap) out[0] = 0;
    if (!json_take(j, '"')) {
        j->at = NULL;
        return 0;
    }
    const char *end = j->at;
    while (*end && *end != '"') end += end[0] == '\\' && end[1] ? 2 : 1;
    char *text = *end ? malloc((size_t)(end - j->at) + 1) : NULL;
    size_t n = 0;
    int ok = text != NULL;
    for (const char *s = j->at; ok && s < end;) {
        if (*s != '\\') {
            text[n++] = *s++;
            continue;
        }
        static const char from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
        const char *plain = strchr(from, s[1]);
        unsigned c, low;
        if (plain) {
            text[n++] = to[plain - from];
            s += 2;
        } else if (s[1] == 'u' && json_hex4(s + 2, &c)) {
            s += 6;
            if (c >= 0xD800 && c < 0xDC00 && s[0] == '\\' && s[1] == 'u' && json_hex4(s + 2, &low) &&
                low >= 0xDC00 && low < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                s += 6;
            } else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
            if (c) n += put_utf8(text + n, c);
        } else ok = 0;
    }
    if (!ok) {
        free(text);
        j->at = NULL;
        return 0;
    }
    text[n] = 0;
    j->at = end + 1;
    if (cap && n < cap) memcpy(out, text, n + 1);
    if (whole && !*whole) *whole = text;
    else free(text);
    return 1;
}

static void json_skip(Json *j) {
    char c = json_next(j);
    if (c == '"') {
        json_string(j, NULL, 0, NULL);
    } else if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        ++j->at;
        if (++j->depth > 64) j->at = NULL;
        if (!json_take(j, close)) {
            do {
                if (c == '{') {
                    json_string(j, NULL, 0, NULL);
                    if (!json_take(j, ':')) j->at = NULL;
                }
                json_skip(j);
            } while (json_take(j, ','));
            if (!json_take(j, close)) j->at = NULL;
        }
        --j->depth;
    } else {
        size_t n = j->at ? strspn(j->at, "+-.0123456789abcdefghijklmnopqrstuvwxyzE") : 0;
        j->at = n ? j->at + n : NULL;
    }
}

// Steps through an object: 1 with the next key read, 0 at its end. `first` starts at 1.
static int json_key(Json *j, int *first, char key[32]) {
    if (*first ? !json_take(j, '{') : !json_take(j, ',')) {
        if (*first || !json_take(j, '}')) j->at = NULL;
        return 0;
    }
    if (*first && json_take(j, '}')) return 0;
    *first = 0;
    if (!json_string(j, key, 32, NULL)) return 0;
    if (!json_take(j, ':')) j->at = NULL;
    return j->at != NULL;
}

static int json_item(Json *j, int *first) {
    if (*first ? !json_take(j, '[') : !json_take(j, ',')) {
        if (*first || !json_take(j, ']')) j->at = NULL;
        return 0;
    }
    if (*first && json_take(j, ']')) return 0;
    *first = 0;
    return 1;
}

static int json_true(Json *j) {
    int yes = json_next(j) == 't';
    json_skip(j);
    return yes;
}

enum { ASSET_SETUP, ASSET_PORTABLE, ASSET_LEGACY, ASSET_COUNT };
static const char *const k_update_assets[ASSET_COUNT] = {
    "Halo3-Setup.exe", "Halo3-Windows-Portable.zip", "Halo3-Windows.zip" };

typedef struct {
    char tag[64];
    BuildVersion version;
    int draft, prerelease, from_web;
    int http;     // plain http is for a test server only: never for a release found over https
    struct { char url[UPDATE_URL_CAP], checksum[UPDATE_URL_CAP]; long long size; } asset[ASSET_COUNT];
    char *body;   // from malloc, or NULL
} Release;

static void json_asset(Json *j, Release *r) {
    char key[32], name[64] = "", url[UPDATE_URL_CAP] = "";
    long long size = 0;
    for (int first = 1; json_key(j, &first, key);) {
        if (!strcmp(key, "name") && json_next(j) == '"') json_string(j, name, sizeof(name), NULL);
        else if (!strcmp(key, "browser_download_url") && json_next(j) == '"') json_string(j, url, sizeof(url), NULL);
        else {
            if (!strcmp(key, "size") && json_next(j)) size = _strtoi64(j->at, NULL, 10);
            json_skip(j);
        }
    }
    for (int i = 0; i < ASSET_COUNT; ++i) {
        size_t n = strlen(k_update_assets[i]);
        if (strncmp(name, k_update_assets[i], n)) continue;
        if (!name[n] && !r->asset[i].url[0]) {
            strcpy(r->asset[i].url, url);
            r->asset[i].size = size;
        } else if (!strcmp(name + n, ".sha256") && !r->asset[i].checksum[0]) strcpy(r->asset[i].checksum, url);
    }
}

static void json_release(Json *j, Release *r) {
    char key[32];
    memset(r, 0, sizeof(*r));
    for (int first = 1; json_key(j, &first, key);) {
        if (!strcmp(key, "tag_name") && json_next(j) == '"') json_string(j, r->tag, sizeof(r->tag), NULL);
        else if (!strcmp(key, "body") && json_next(j) == '"') json_string(j, NULL, 0, &r->body);
        else if (!strcmp(key, "draft")) r->draft = json_true(j);
        else if (!strcmp(key, "prerelease")) r->prerelease = json_true(j);
        else if (!strcmp(key, "assets") && json_next(j) == '[')
            for (int item = 1; json_item(j, &item);) json_asset(j, r);
        else json_skip(j);
    }
}

static void free_release(Release *r) {
    free(r->body);
    memset(r, 0, sizeof(*r));
}

// The website keeps a release's files at addresses made of its tag and the file's name.
static void web_release(const Updater *u, const char *tag, Release *r) {
    char web[1024] = "";
    memset(r, 0, sizeof(*r));
    WideCharToMultiByte(CP_UTF8, 0, u->web_url, -1, web, sizeof(web), NULL, NULL);
    snprintf(r->tag, sizeof(r->tag), "%s", tag);
    r->from_web = 1;
    r->http = url_scheme(u->web_url) == 1;
    for (int i = 0; i <= ASSET_PORTABLE; ++i) {
        snprintf(r->asset[i].url, UPDATE_URL_CAP, "%s/releases/download/%s/%s", web, tag, k_update_assets[i]);
        snprintf(r->asset[i].checksum, UPDATE_URL_CAP, "%s/releases/download/%s/%s.sha256", web, tag, k_update_assets[i]);
    }
}

// The release this copy could move to, or with a repair the one it already is. GitHub's API answers one
// address only 60 times an hour, and an address can be shared (a household, a campus, a VPN). Its website
// keeps no such count, so when the API does not answer the release is read from there.
static int find_release(const Updater *u, Release *r) {
    memset(r, 0, sizeof(*r));
    char *page = get_page(u->api_url, L"application/vnd.github+json", 1, NULL);
    if (page) {
        Json j = { page, 0 };
        json_release(&j, r);
        r->http = url_scheme(u->api_url) == 1;
        if (!j.at) free_release(r);
        free(page);
    }
    if (!r->tag[0] && u->web_url[0]) {
        char tag[64] = "";
        free_release(r);
        if (u->repair) {
            WideCharToMultiByte(CP_UTF8, 0, u->version, -1, tag, sizeof(tag), NULL, NULL);
        } else {
            // "releases/latest" forwards to the release's own page, whose address ends in its tag.
            wchar_t url[UPDATE_URL_CAP], to[UPDATE_URL_CAP];
            page = format_wide(url, UPDATE_URL_CAP, L"%ls/releases/latest", u->web_url) ? get_page(url, L"text/html", 0, to) : NULL;
            const wchar_t *at = page ? wcsstr(to, L"/releases/tag/") : NULL;
            if (at) WideCharToMultiByte(CP_UTF8, 0, at + 14, -1, tag, sizeof(tag), NULL, NULL);
            free(page);
        }
        if (tag[0] && parse_version(tag, &r->version)) web_release(u, tag, r);
    }
    if (!r->tag[0] || !parse_version(r->tag, &r->version) ||
        (!u->repair && (r->version.line[0] || r->draft || r->prerelease))) {
        free_release(r);
        return 0;
    }
    return 1;
}

static int has_windows_package(const Release *r) {
    for (int i = 0; i <= ASSET_PORTABLE; ++i)
        if (r->asset[i].url[0] && r->asset[i].checksum[0]) return 1;
    return 0;
}

// The newest beta build that has the Windows files: 1 with it in *best, 0 when there is none, and -1 when
// neither the API nor the website's feed of releases could be read.
static int find_beta(const Updater *u, Release *best) {
    memset(best, 0, sizeof(*best));
    char *page = u->beta_url[0] ? get_page(u->beta_url, L"application/vnd.github+json", 1, NULL) : NULL;
    if (page) {
        Json j = { page, 0 };
        Release *r = malloc(sizeof(*r));
        if (!r) j.at = NULL;
        for (int first = 1; r && json_item(&j, &first);) {
            json_release(&j, r);
            if (!r->draft && r->prerelease && parse_version(r->tag, &r->version) && !strcmp(r->version.line, "beta") &&
                has_windows_package(r) && (!best->tag[0] || version_ahead(&r->version, &best->version))) {
                free_release(best);
                *best = *r;
                best->http = url_scheme(u->beta_url) == 1;
            } else free_release(r);
        }
        free(r);
        free(page);
        if (j.at) return best->tag[0] != 0;
        free_release(best);
    }
    wchar_t url[UPDATE_URL_CAP];
    page = u->web_url[0] && format_wide(url, UPDATE_URL_CAP, L"%ls/releases.atom", u->web_url) ?
        get_page(url, L"application/atom+xml", 0, NULL) : NULL;
    if (!page) return -1;
    BuildVersion v, newest = {{0}, "", 0};
    char tag[64], found[64] = "";
    for (const char *at = page; (at = strstr(at, "/releases/tag/")) != NULL;) {
        at += 14;
        size_t n = strcspn(at, "\"");
        if (at[n] != '"' || n >= sizeof(tag)) continue;
        memcpy(tag, at, n);
        tag[n] = 0;
        if (parse_version(tag, &v) && !strcmp(v.line, "beta") && (!found[0] || version_ahead(&v, &newest))) {
            strcpy(found, tag);
            newest = v;
        }
    }
    int whole = strstr(page, "<feed") && strstr(page, "</feed>");
    free(page);
    if (!found[0]) return whole ? 0 : -1;
    web_release(u, found, best);
    best->version = newest;
    return 1;
}

// ---- release notes -------------------------------------------------------------------------------------

static wchar_t *wide_text(const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *wide = n > 0 ? malloc((size_t)n * sizeof(*wide)) : NULL;
    if (wide) MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, n);
    return wide;
}

static int is_blank(wchar_t c) { return c == L' ' || c == L'\t'; }

static void trim_text(wchar_t *s) {
    size_t n = wcslen(s), skip = 0;
    while (n && iswspace(s[n - 1])) s[--n] = 0;
    while (iswspace(s[skip])) ++skip;
    wmemmove(s, s + skip, n - skip + 1);
}

// Turns &lt; and its like into the characters they stand for, in place.
static void decode_entities(wchar_t *s) {
    static const struct { const wchar_t *name; wchar_t c; } known[] = {
        { L"lt;", L'<' }, { L"gt;", L'>' }, { L"amp;", L'&' }, { L"quot;", L'"' }, { L"apos;", L'\'' },
        { L"nbsp;", 0xA0 }, { L"hellip;", 0x2026 }, { L"ndash;", 0x2013 }, { L"mdash;", 0x2014 }, { L"bull;", 0x2022 },
        { L"lsquo;", 0x2018 }, { L"rsquo;", 0x2019 }, { L"ldquo;", 0x201C }, { L"rdquo;", 0x201D }, { L"times;", 0xD7 } };
    wchar_t *out = s;
    while (*s) {
        if (*s == L'&') {
            wchar_t *end = NULL;
            unsigned long c = 0;
            if (s[1] == L'#') {
                int hex = s[2] == L'x' || s[2] == L'X';
                if (iswalnum(s[hex ? 3 : 2])) c = wcstoul(s + (hex ? 3 : 2), &end, hex ? 16 : 10);
                if (end && *end == L';') ++end;
                else end = NULL;
            } else {
                for (size_t i = 0; !end && i < sizeof(known) / sizeof(*known); ++i) {
                    size_t n = wcslen(known[i].name);
                    if (!wcsncmp(s + 1, known[i].name, n)) {
                        c = known[i].c;
                        end = s + 1 + n;
                    }
                }
            }
            if (end && c && c < 0x110000) {
                if (c < 0x10000) *out++ = (wchar_t)c;
                else {
                    *out++ = (wchar_t)(0xD800 + ((c - 0x10000) >> 10));
                    *out++ = (wchar_t)(0xDC00 + ((c - 0x10000) & 0x3FF));
                }
                s = end;
                continue;
            }
        }
        *out++ = *s++;
    }
    *out = 0;
}

// The website gives notes as HTML: its marks become the line breaks and bullets Markdown would have had.
static char *web_notes(const Updater *u, const char *tag) {
    wchar_t url[UPDATE_URL_CAP];
    char *page = format_wide(url, UPDATE_URL_CAP, L"%ls/releases.atom", u->web_url) ?
        get_page(url, L"application/atom+xml", 0, NULL) : NULL;
    char mark[96], *result = NULL;
    snprintf(mark, sizeof(mark), "/releases/tag/%s\"", tag);
    char *entry = page, *end = NULL;
    while (entry && (entry = strstr(entry, "<entry>")) && (end = strstr(entry, "</entry>"))) {
        *end = 0;
        if (strstr(entry, mark)) break;
        entry = end + 1;
    }
    char *content = entry && end ? strstr(entry, "<content") : NULL, *stop = content ? strstr(content, "</content>") : NULL;
    content = stop ? strchr(content, '>') : NULL;
    if (content && content < stop) {
        *stop = 0;
        wchar_t *html = wide_text(content + 1);
        // One "<li>" becomes three characters, and nothing grows by more.
        wchar_t *text = html ? malloc((wcslen(html) + 1) * sizeof(*text)) : NULL;
        size_t n = 0;
        if (text) {
            decode_entities(html);
            int space = 0;
            for (const wchar_t *s = html; *s;) {
                const wchar_t *close = *s == L'<' && s[1] != L'>' ? wcschr(s, L'>') : NULL;
                if (close) {
                    static const wchar_t *const opens[] = { L"p", L"h1", L"h2", L"h3", L"h4", L"h5", L"h6", L"blockquote", L"tr" };
                    static const wchar_t *const closes[] = { L"/p>", L"/ul>", L"/ol>", L"/pre>", L"/blockquote>", L"/table>" };
                    int gap = 0;
                    for (size_t i = 0; i < sizeof(opens) / sizeof(*opens); ++i) gap |= !_wcsnicmp(s + 1, opens[i], wcslen(opens[i]));
                    for (size_t i = 0; i < sizeof(closes) / sizeof(*closes); ++i) gap |= !_wcsnicmp(s + 1, closes[i], wcslen(closes[i]));
                    if (!_wcsnicmp(s + 1, L"br>", 3) || !_wcsnicmp(s + 1, L"br/>", 4) || !_wcsnicmp(s + 1, L"br />", 5) ||
                        !_wcsnicmp(s + 1, L"br >", 4)) text[n++] = L'\n';
                    else if (!_wcsnicmp(s + 1, L"li", 2)) {
                        text[n++] = L'\n';
                        text[n++] = 0x2022;
                        text[n++] = L' ';
                    } else if (gap) {
                        text[n++] = L'\n';
                        text[n++] = L'\n';
                    }
                    space = 0;
                    s = close + 1;
                } else if (iswspace(*s) || *s == 0xA0) {
                    if (!space) text[n++] = L' ';
                    space = 1;
                    ++s;
                } else {
                    text[n++] = *s++;
                    space = 0;
                }
            }
            text[n] = 0;
            decode_entities(text);
            size_t out = 0;
            for (size_t i = 0; text[i]; ++i)
                if (!is_blank(text[i]) || (out && text[out - 1] != L'\n')) text[out++] = text[i];
            text[out] = 0;
            int bytes = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
            result = bytes > 0 ? malloc((size_t)bytes) : NULL;
            if (result) WideCharToMultiByte(CP_UTF8, 0, text, -1, result, bytes, NULL, NULL);
        }
        free(text);
        free(html);
    }
    free(page);
    return result;
}

// Release notes are written in Markdown. The launcher shows plain text, so the marks are taken out.
static wchar_t *plain_notes(const char *markdown) {
    wchar_t *s = wide_text(markdown);
    if (!s) return NULL;
    size_t n = 0;
    // Carriage returns, comments, tags and pictures go; a link leaves its words.
    for (size_t i = 0; s[i]; ++i) if (s[i] != L'\r') s[n++] = s[i];
    s[n] = 0;
    n = 0;
    for (wchar_t *at = s; *at;) {
        wchar_t *end = !wcsncmp(at, L"<!--", 4) ? wcsstr(at + 4, L"-->") : NULL;
        if (end) at = end + 3;
        else s[n++] = *at++;
    }
    s[n] = 0;
    n = 0;
    for (wchar_t *at = s; *at;) {
        size_t tag = *at == L'<' ? wcscspn(at + 1, L">\n") : 0;
        if (tag && at[1 + tag] == L'>') at += tag + 2;
        else s[n++] = *at++;
    }
    s[n] = 0;
    for (int links = 0; links < 2; ++links) {
        n = 0;
        for (wchar_t *at = s; *at;) {
            wchar_t *open = links ? at : *at == L'!' ? at + 1 : NULL, *close, *end;
            if (open && *open == L'[' && (close = wcschr(open, L']')) != NULL && close[1] == L'(' &&
                (!links || close > open + 1) && (end = wcschr(close, L')')) != NULL) {
                if (links) {
                    wmemmove(s + n, open + 1, (size_t)(close - open - 1));
                    n += (size_t)(close - open - 1);
                }
                at = end + 1;
            } else s[n++] = *at++;
        }
        s[n] = 0;
    }
    // Line by line: headings and rules lose their marks, list items get a bullet.
    wchar_t *out = malloc((wcslen(s) + 1) * sizeof(*out));
    if (!out) {
        free(s);
        return NULL;
    }
    n = 0;
    for (wchar_t *line = s; ; ) {
        size_t len = wcscspn(line, L"\n");
        int last = !line[len], marks = 0, rule = 1;
        wchar_t *next = line + len + 1, *at = line;
        line[len] = 0;
        while (is_blank(*at)) ++at;
        size_t hashes = wcsspn(at, L"#");
        if (hashes) {
            at += hashes > 6 ? 6 : hashes;
            while (is_blank(*at)) ++at;
            line = at;
        }
        for (wchar_t *c = line; *c; ++c) {
            if (*c == L'-' || *c == L'*' || *c == L'_') ++marks;
            else if (!is_blank(*c)) rule = 0;
        }
        if (rule && marks >= 3) line += wcslen(line);
        size_t start = n;
        while (is_blank(*line)) out[n++] = *line++;
        if ((*line == L'-' || *line == L'*' || *line == L'+') && is_blank(line[1])) {
            out[n++] = 0x2022;
            out[n++] = L' ';
            ++line;
            while (is_blank(*line)) ++line;
        }
        for (; *line; ++line) {
            if ((line[0] == L'*' && line[1] == L'*') || (line[0] == L'_' && line[1] == L'_')) ++line;
            else if (*line != L'`' && !(*line >= 0xD800 && *line <= 0xDFFF) && !(*line >= 0x2600 && *line <= 0x27BF) &&
                     *line != 0xFE0F && *line != 0x200D) out[n++] = *line;
        }
        while (n > start && is_blank(out[n - 1])) --n;
        if (last) break;
        if (n < 2 || out[n - 1] != L'\n' || out[n - 2] != L'\n') out[n++] = L'\n';
        line = next;
    }
    out[n] = 0;
    free(s);
    trim_text(out);
    // The launcher puts its own "What's new" heading above the notes.
    static const wchar_t *const headings[] = { L"What's new", L"What\u2019s new", L"Whats new", L"What's changed",
        L"What\u2019s changed", L"Whats changed", L"Release notes", L"Changelog" };
    for (size_t i = 0; i < sizeof(headings) / sizeof(*headings); ++i) {
        size_t len = wcslen(headings[i]);
        if (_wcsnicmp(out, headings[i], len)) continue;
        while (is_blank(out[len])) ++len;
        if (out[len] == L':') ++len;
        while (is_blank(out[len])) ++len;
        if (out[len] && out[len] != L'\n') continue;
        wmemmove(out, out + len, wcslen(out + len) + 1);
        trim_text(out);
        break;
    }
    if (wcslen(out) > UPDATE_NOTES_CAP) {
        wchar_t *more = realloc(out, (UPDATE_NOTES_CAP + 8) * sizeof(*out));
        if (more) out = more;
        out[UPDATE_NOTES_CAP] = 0;
        n = UPDATE_NOTES_CAP;
        while (n && iswspace(out[n - 1])) out[--n] = 0;
        if (more) wcscat(out, L"\n...");
    }
    return out;
}

static void say_notes(const Updater *u, const Release *r) {
    char *body = r->from_web ? web_notes(u, r->tag) : NULL;
    wchar_t *notes = body || r->body ? plain_notes(body ? body : r->body) : NULL;
    int bytes = notes && notes[0] ? WideCharToMultiByte(CP_UTF8, 0, notes, -1, NULL, 0, NULL, NULL) : 0;
    char *line = bytes > 0 ? malloc((size_t)bytes + 6) : NULL;
    if (line && u->report && u->said) {
        memcpy(line, "NOTES ", 6);
        WideCharToMultiByte(CP_UTF8, 0, notes, -1, line + 6, bytes, NULL, NULL);
        u->said(line, u->ctx);
    }
    free(line);
    free(notes);
    free(body);
}

// ---- the downloaded package ----------------------------------------------------------------------------

typedef struct {
    const unsigned char *in, *end;
    unsigned char *out;
    size_t at, cap;
    unsigned bits, count;
    int bad;
} Inflate;

typedef struct { unsigned short count[16], symbol[288]; } Huffman;

static unsigned inflate_bits(Inflate *z, unsigned need) {
    while (z->count < need) {
        if (z->in == z->end) {
            z->bad = 1;
            return 0;
        }
        z->bits |= (unsigned)*z->in++ << z->count;
        z->count += 8;
    }
    unsigned value = z->bits & ((1u << need) - 1);
    z->bits >>= need;
    z->count -= need;
    return value;
}

static int inflate_symbol(Inflate *z, const Huffman *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        code |= (int)inflate_bits(z, 1);
        int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    z->bad = 1;
    return -1;
}

static int inflate_table(Huffman *h, const unsigned char *lengths, int n) {
    unsigned short offsets[16];
    int left = 1;
    memset(h, 0, sizeof(*h));
    for (int i = 0; i < n; ++i) ++h->count[lengths[i]];
    h->count[0] = 0;
    offsets[1] = 0;
    for (int len = 1; len < 16; ++len) {
        left = left * 2 - h->count[len];
        if (left < 0) return 0;
        if (len < 15) offsets[len + 1] = (unsigned short)(offsets[len] + h->count[len]);
    }
    for (int i = 0; i < n; ++i)
        if (lengths[i]) h->symbol[offsets[lengths[i]]++] = (unsigned short)i;
    return 1;
}

// Unpacks deflated data (RFC 1951) into exactly `size` bytes.
static int inflate_all(const unsigned char *in, size_t in_size, unsigned char *out, size_t size) {
    static const unsigned short lbase[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83,
        99, 115, 131, 163, 195, 227, 258 };
    static const unsigned char lextra[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const unsigned short dbase[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
        1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const unsigned char order[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    Inflate z = { in, in + in_size, out, 0, size, 0, 0, 0 };
    Huffman lit, dist;
    unsigned last;
    do {
        last = inflate_bits(&z, 1);
        unsigned type = inflate_bits(&z, 2);
        if (type == 0) {
            z.bits = z.count = 0;
            if (z.end - z.in < 4) return 0;
            size_t n = (size_t)(z.in[0] | z.in[1] << 8);
            if ((n ^ 0xFFFF) != (size_t)(z.in[2] | z.in[3] << 8)) return 0;
            z.in += 4;
            if ((size_t)(z.end - z.in) < n || z.cap - z.at < n) return 0;
            memcpy(z.out + z.at, z.in, n);
            z.in += n;
            z.at += n;
            continue;
        }
        unsigned char lengths[320];
        int nlit = 288, ndist = 30;
        if (type == 1) {
            for (int i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            memset(lengths + 288, 5, 30);
        } else if (type == 2) {
            nlit = (int)inflate_bits(&z, 5) + 257;
            ndist = (int)inflate_bits(&z, 5) + 1;
            int ncode = (int)inflate_bits(&z, 4) + 4;
            if (nlit > 286 || ndist > 30) return 0;
            memset(lengths, 0, 19);
            for (int i = 0; i < ncode; ++i) lengths[order[i]] = (unsigned char)inflate_bits(&z, 3);
            if (z.bad || !inflate_table(&lit, lengths, 19)) return 0;
            for (int i = 0; i < nlit + ndist;) {
                int symbol = inflate_symbol(&z, &lit), repeat = 1;
                unsigned char value = 0;
                if (z.bad) return 0;
                if (symbol < 16) value = (unsigned char)symbol;
                else if (symbol == 16) {
                    if (!i) return 0;
                    value = lengths[i - 1];
                    repeat = 3 + (int)inflate_bits(&z, 2);
                } else repeat = symbol == 17 ? 3 + (int)inflate_bits(&z, 3) : 11 + (int)inflate_bits(&z, 7);
                if (i + repeat > nlit + ndist) return 0;
                while (repeat--) lengths[i++] = value;
            }
        } else return 0;
        if (z.bad || !inflate_table(&lit, lengths, nlit) || !inflate_table(&dist, lengths + nlit, ndist)) return 0;
        for (;;) {
            int symbol = inflate_symbol(&z, &lit);
            if (z.bad) return 0;
            if (symbol < 256) {
                if (z.at == z.cap) return 0;
                z.out[z.at++] = (unsigned char)symbol;
                continue;
            }
            if (symbol == 256) break;
            symbol -= 257;
            if (symbol >= 29) return 0;
            size_t len = lbase[symbol] + inflate_bits(&z, lextra[symbol]);
            int d = inflate_symbol(&z, &dist);
            if (z.bad || d < 0 || d >= 30) return 0;
            size_t back = dbase[d] + inflate_bits(&z, d < 4 ? 0 : (unsigned)(d - 2) / 2);
            if (z.bad || back > z.at || z.cap - z.at < len) return 0;
            for (; len; --len, ++z.at) z.out[z.at] = z.out[z.at - back];
        }
    } while (!last && !z.bad);
    return !z.bad && z.at == z.cap;
}

static unsigned crc32_of(const unsigned char *data, size_t size) {
    static unsigned table[256];
    if (!table[1]) {
        for (unsigned i = 256; i-- > 0;) {
            unsigned c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    }
    unsigned crc = ~0u;
    while (size--) crc = table[(crc ^ *data++) & 255] ^ (crc >> 8);
    return ~crc;
}

static unsigned zip16(const unsigned char *p) { return (unsigned)(p[0] | p[1] << 8); }
static unsigned zip32(const unsigned char *p) { return zip16(p) | zip16(p + 2) << 16; }

// The only things an update replaces. VERSION goes last: it says the rest is there. The portable.txt in the zip
// is for new copies: it keeps a copy's data beside it, so an update that added or lost it would seem to start the
// player over, with a new profile and default settings.
static const wchar_t *const k_program_items[] = { L"Halo3.exe", L"bin", L"SHADER_ABI", L"BUILD_MANIFEST.txt",
    L"recomplauncher.json", L"Uninstall.exe", L"VERSION" };
enum { PROGRAM_ITEMS = sizeof(k_program_items) / sizeof(*k_program_items) };

// Whether a file in the package is one of those, at a path that stays inside the folder.
static int program_path(const char *name) {
    static const char *const files[] = { "Halo3.exe", "SHADER_ABI", "BUILD_MANIFEST.txt", "recomplauncher.json", "VERSION" };
    for (size_t i = 0; i < sizeof(files) / sizeof(*files); ++i) if (!strcmp(name, files[i])) return 1;
    if (strncmp(name, "bin/", 4)) return 0;
    for (const char *part = name + 4;;) {
        size_t n = strcspn(part, "/");
        if (!n || part[n - 1] == '.' || part[n - 1] == ' ' || part[0] == ' ') return 0;
        for (size_t i = 0; i < n; ++i)
            if ((unsigned char)part[i] < 32 || strchr("\\:*?\"<>|", part[i])) return 0;
        if (!part[n]) return 1;
        part += n + 1;
    }
}

// Unpacks the program files of the zip into `to`.
static int unpack_zip(Updater *u, const wchar_t *zip, const wchar_t *to) {
    size_t size = 0;
    unsigned char *data = read_package(zip, &size);
    if (!data) return 0;
    size_t tail = size >= 22 ? size - 22 : 0;
    int ok = size >= 22;
    while (ok && zip32(data + tail) != 0x06054B50) {
        if (!tail || size - tail > 22 + 65535) ok = 0;
        else --tail;
    }
    unsigned entries = ok ? zip16(data + tail + 10) : 0;
    size_t at = ok ? zip32(data + tail + 16) : 0;
    unsigned long long room = 16ull * size + (64u << 20);  // real packages unpack to about 2.5 times their size
    for (unsigned i = 0; ok && i < entries; ++i) {
        ok = !update_cancelled(u) && at <= size && size - at >= 46 && zip32(data + at) == 0x02014B50;
        if (!ok) break;
        const unsigned char *e = data + at;
        unsigned flags = zip16(e + 8), method = zip16(e + 10), crc = zip32(e + 16), name_size = zip16(e + 28);
        size_t packed = zip32(e + 20), full = zip32(e + 24), local = zip32(e + 42);
        size_t next = 46 + (size_t)name_size + zip16(e + 30) + zip16(e + 32);
        ok = size - at >= next && name_size < 1024;
        if (!ok) break;
        char text[1024], *name = text;
        memcpy(text, e + 46, name_size);
        text[name_size] = 0;
        at += next;
        // Older packages keep everything in one folder.
        static const char *const wraps[] = { "Halo3-Windows-Portable/", "Halo3-Windows/" };
        for (int w = 0; w < 2; ++w) if (!strncmp(name, wraps[w], strlen(wraps[w]))) name += strlen(wraps[w]);
        size_t shown = strlen(name);
        if (!shown || name[shown - 1] == '/') continue;  // a folder
        if (!program_path(name)) {
            if (strncmp(name, "bin/", 4)) continue;      // not ours to install
            ok = 0;
            break;
        }
        ok = !(flags & 1) && (method == 0 || method == 8) && local <= size && size - local >= 30 &&
             zip32(data + local) == 0x04034B50;
        if (!ok) break;
        size_t body = local + 30 + zip16(data + local + 26) + zip16(data + local + 28);
        ok = body <= size && size - body >= packed && full <= UPDATE_FILE_CAP && full <= room && (method || packed == full);
        room -= ok ? full : 0;
        unsigned char *file = ok ? malloc(full + 1) : NULL;
        ok = file != NULL;
        if (ok) {
            if (method) ok = inflate_all(data + body, packed, file, full);
            else memcpy(file, data + body, full);
        }
        wchar_t relative[1024], path[PATH_CAP];
        ok = ok && crc32_of(file, full) == crc && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, relative, 1024);
        for (wchar_t *c = relative; ok && *c; ++c) if (*c == L'/') *c = L'\\';
        ok = ok && join_path(path, PATH_CAP, to, relative);
        if (ok) {
            wchar_t *slash = wcsrchr(path, L'\\');
            *slash = 0;
            ensure_dir_recursive(path);
            *slash = L'\\';
            ok = write_new_file(path, file, full);
        }
        free(file);
    }
    free(data);
    return ok;
}

// ---- checking the program files ------------------------------------------------------------------------

typedef struct { wchar_t path[PATH_CAP]; const void *data; size_t size; const char *kind; char hash[65]; } ProgramFix;

// Puts exact bytes at `path`, which may already hold something else.
static int restore_file(const ProgramFix *fix) {
    wchar_t temp[PATH_CAP];
    char hash[65];
    if (!format_wide(temp, PATH_CAP, L"%ls.%lx%llx.tmp", fix->path, GetCurrentProcessId(), GetTickCount64())) return 0;
    int ok = write_new_file(temp, fix->data, fix->size) && MoveFileExW(temp, fix->path, MOVEFILE_REPLACE_EXISTING) &&
             sha256_file(fix->path, hash) && !strcmp(hash, fix->hash);
    DeleteFileW(temp);
    return ok;
}

// Whether the program files in `root` are the ones its manifest names. With `recover`, a damaged VERSION or
// bin\update.ps1 is put back from this launcher, once every other file proved to be right.
static int check_program_files(Updater *u, const wchar_t *root, int recover) {
    static const char *const needed[] = { "Halo3.exe", "VERSION", "SHADER_ABI", "bin/halo3.exe", "bin/update.ps1",
        "bin/xiso.exe", "bin/xex2pe.exe", "bin/shaderpack.exe", "bin/extract-odst-dlc.exe" };
    enum { NEEDED = sizeof(needed) / sizeof(*needed), FILES = 512 };
    const char *problem = "manifest";
    wchar_t path[PATH_CAP], wide[1024];
    char version[130];
    size_t size = 0;
    int ok = 0, count = 0, fixes = 0, ended = 0;
    ProgramFix *fix = calloc(2, sizeof(*fix));
    const char **seen = calloc(FILES, sizeof(*seen));
    char *manifest = fix && seen && join_path(path, PATH_CAP, root, L"bin\\files.sha256") ? read_whole_file(path, 1 << 20, &size) : NULL;
    if (!manifest || strlen(manifest) != size) goto done;
    for (char *line = manifest, *next; line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        size_t n = strlen(line);
        if (n && line[n - 1] == '\r') line[--n] = 0;
        if (!n && !next) break;
        problem = "manifest";
        if (ended) goto done;
        if (!strcmp(line, "END")) {
            ended = 1;
            continue;
        }
        char *name = line + 66;
        if (n < 67 || strspn(line, "0123456789abcdef") != 64 || line[64] != ' ' || line[65] != ' ' || count == FILES ||
            strstr(name, "..") || !program_path(name)) goto done;
        line[64] = 0;
        for (int i = 0; i < count; ++i) if (!_stricmp(seen[i], name)) goto done;
        seen[count++] = name;
        problem = !strcmp(name, "Halo3.exe") ? "launcher" : !strcmp(name, "VERSION") ? "version" :
                  !strcmp(name, "bin/update.ps1") ? "updater" : !strcmp(name, "bin/halo3.exe") ? "game" : "tools";
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, wide, 1024)) goto done;
        for (wchar_t *c = wide; *c; ++c) if (*c == L'/') *c = L'\\';
        if (!join_path(path, PATH_CAP, root, wide)) goto done;
        char hash[65];
        if (sha256_file(path, hash) && !strcmp(hash, line)) {
            wchar_t installed[128];
            BuildVersion v;
            if (recover && !strcmp(name, "VERSION") &&
                (!read_version_file(root, installed, &v) || wcscmp(installed, u->version))) goto done;
            continue;
        }
        // The running launcher has both. Only the exact bytes this copy's manifest names are put back.
        if (!recover || (strcmp(name, "VERSION") && strcmp(name, "bin/update.ps1")) || fixes == 2) goto done;
        ProgramFix *f = &fix[fixes++];
        if (!strcmp(name, "VERSION")) {
            int bytes = WideCharToMultiByte(CP_UTF8, 0, u->version, -1, version, 128, NULL, NULL);
            if (!bytes) goto done;
            version[bytes - 1] = '\n';
            f->data = version;
            f->size = (size_t)bytes;
        } else {
            DWORD bytes = 0;
            f->data = repair_resource(102, &bytes);
            f->size = bytes;
            if (!f->data) goto done;
        }
        Sha256 h;
        if (!sha256_open(&h)) goto done;
        if (!sha256_add(&h, f->data, (DWORD)f->size)) {
            sha256_close(&h);
            goto done;
        }
        if (!sha256_finish(&h, hash) || strcmp(hash, line)) goto done;
        wcscpy(f->path, path);
        strcpy(f->hash, hash);
        f->kind = problem;
    }
    problem = "manifest";
    if (!ended) goto done;
    for (int i = 0; i < NEEDED; ++i) {
        int found = 0;
        for (int k = 0; k < count && !found; ++k) found = !strcmp(seen[k], needed[i]);
        if (!found) goto done;
    }
    problem = "write";
    for (int i = 0; i < fixes; ++i) {
        if (!restore_file(&fix[i])) goto done;
        update_say(u, "FIXED %s", fix[i].kind);
        u->restored = 1;
    }
    ok = 1;
done:
    if (!ok) update_say(u, recover ? "DAMAGE %s" : "ISSUE verify", problem);
    free(manifest);
    free(seen);
    free(fix);
    return ok;
}

// ---- moving to Halo Reloaded ---------------------------------------------------------------------------

static wchar_t reloaded_app_dir[PATH_CAP];  // %LOCALAPPDATA%\Programs\Halo Reloaded\launcher; tests set another
static wchar_t reloaded_url[UPDATE_URL_CAP] =  // tests set another
    L"https://github.com/madebyjordan/halo-reloaded-launcher/releases/download/halo-reloaded/HaloReloaded-Setup.exe";

static int launcher_version_ok(const char *text, char version[24]) {
    int part;
    BuildVersion v = {{0}, "", 0}, oldest = {{1, 1, 0, 0}, "", 0};
    const char *s = text;
    for (int i = 0; i < 3; ++i) {
        const char *digits = s;
        if (i && *s++ != '.') return 0;
        digits = s;
        s = read_number(s, &part);
        if (!s || s - digits > 5 || (*digits == '0' && s - digits > 1)) return 0;
        v.number[i] = part;
    }
    if (compare_numbers(&v, &oldest) < 0) return 0;
    memcpy(version, text, (size_t)(s - text));
    version[s - text] = 0;
    return (int)(s - text);
}

// Runs Halo Reloaded on a short errand and waits for its answer. It is told where this copy keeps its data.
// `held` keeps a downloaded copy as it was checked, and is let go once that copy runs.
static int reloaded_errand(const wchar_t *exe, const wchar_t *arguments, HANDLE *held) {
    wchar_t cmd[CMD_CAP], dir[PATH_CAP], data[PATH_CAP];
    if (!format_wide(cmd, CMD_CAP, L"\"%ls\" %ls", exe, arguments) || !format_wide(dir, PATH_CAP, L"%ls", exe)) return 0;
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (slash) *slash = 0;
    DWORD had = GetEnvironmentVariableW(L"HALO3_DATA", data, PATH_CAP);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    SetEnvironmentVariableW(L"HALO3_DATA", g_cfg.data_dir);
    BOOL started = CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi);
    SetEnvironmentVariableW(L"HALO3_DATA", had && had < PATH_CAP ? data : NULL);
    if (!started) return 0;
    if (held) close_held(held);
    DWORD code = 1;
    int ok = WaitForSingleObject(pi.hProcess, 90000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && !code;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return ok;
}

// Downloads Halo Reloaded to `path`. Its little ".update" file says which version, how big and which bytes.
static HANDLE download_reloaded(Updater *u, const wchar_t *path, char version[24]) {
    wchar_t pointer[UPDATE_URL_CAP];
    char label[64], hash[65], want[65];
    int size, n;
    format_wide(pointer, UPDATE_URL_CAP, L"%ls.update", reloaded_url);
    char *text = get_page_within(pointer, L"*/*", 1, NULL, u->cancel, 20000);
    int ok = text && strlen(text) <= 256 && (n = launcher_version_ok(text, version)) != 0 && text[n] == ' ' && text[n + 1] != '0';
    if (ok) {
        const char *rest = read_number(text + n + 1, &size);
        ok = rest && size > 0 && size <= (160 << 20) && *rest == ' ' && strspn(rest + 1, "0123456789abcdef") == 64 &&
             !rest[65 + strspn(rest + 65, "\r\n")];
        if (ok) {
            memcpy(want, rest + 1, 64);
            want[64] = 0;
        }
    }
    free(text);
    if (!ok || update_cancelled(u)) return INVALID_HANDLE_VALUE;
    update_say(u, "LATEST %s", version);
    snprintf(label, sizeof(label), "Downloading Halo Reloaded %s", version);
    if (!download_file(u, reloaded_url, path, size, size, 92, label, hash) || strcmp(hash, want)) return INVALID_HANDLE_VALUE;
    return hold_checked(u, path, want);
}

static int upgrade_to_reloaded(Updater *u) {
    wchar_t path[PATH_CAP], entry[PATH_CAP], bundle[PATH_CAP], temp[PATH_CAP] = L"", folder[PATH_CAP], arguments[PATH_CAP + 64];
    char version[24];
    if (!reloaded_app_dir[0]) {
        if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, folder)) ||
            !join_path(reloaded_app_dir, PATH_CAP, folder, L"Programs\\Halo Reloaded\\launcher")) return 12;
    }
    if (!join_path(entry, PATH_CAP, g_cfg.here_dir, L"Halo3.exe") || !file_exists(entry)) return 12;
    size_t n = 0;
    char *marker = join_path(path, PATH_CAP, reloaded_app_dir, L".halo-reloaded") ? read_whole_file(path, 127, NULL) : NULL;
    char *receipt = join_path(path, PATH_CAP, reloaded_app_dir, L".launcher-version") ? read_whole_file(path, 63, &n) : NULL;
    while (receipt && n && strchr(" \t\r\n", receipt[n - 1])) receipt[--n] = 0;
    int installed = join_path(bundle, PATH_CAP, reloaded_app_dir, L"HaloReloaded.exe") && file_exists(bundle) && marker &&
        !strcmp(marker, "Halo Reloaded launcher 1") && receipt && n && launcher_version_ok(receipt, version) == (int)n;
    free(marker);
    free(receipt);
    int ok = 1;
    HANDLE held = INVALID_HANDLE_VALUE;
    if (!installed) {
        DWORD len = GetTempPathW(PATH_CAP, folder);
        ok = len && len < PATH_CAP && format_wide(temp, PATH_CAP, L"%lsHaloReloaded-%lx%llx.exe", folder,
                                                  GetCurrentProcessId(), GetTickCount64());
        if (ok) wcscpy(bundle, temp);
        if (ok) held = download_reloaded(u, bundle, version);
        ok = held != INVALID_HANDLE_VALUE && !update_cancelled(u) &&
             format_wide(arguments, PATH_CAP, L"--check-package %hs", version) && reloaded_errand(bundle, arguments, NULL);
    }
    if (ok && !update_cancelled(u)) {
        update_say(u, "INSTALLING");
        update_say(u, "PROGRESS 96 Linking existing games and profiles");
        ok = format_wide(arguments, PATH_CAP + 64, L"--upgrade-from halo3 \"%ls\"", entry) && reloaded_errand(bundle, arguments, &held);
    }
    close_held(&held);
    if (temp[0]) DeleteFileW(temp);
    return u->cancelled ? 14 : ok ? 23 : 12;
}

// ---- installing ----------------------------------------------------------------------------------------

// Beside the game from the moment files are replaced until they are all in place, or all back. VERSION alone does
// not tell: Setup writes it before the bin folder.
#define UPDATE_MARK L".halo3-update.unfinished"

// Whether an update stopped halfway, be it at a power cut. The mark can also be left by one that was as good as
// done, or be out of date after a new install over it, so the files have the last word.
static int update_unfinished(void) {
    wchar_t path[PATH_CAP];
    if (externally_managed() || !join_path(path, PATH_CAP, g_cfg.here_dir, UPDATE_MARK) || !path_exists(path)) return 0;
    Updater *quiet = calloc(1, sizeof(*quiet));
    int whole = quiet && check_program_files(quiet, g_cfg.here_dir, 0);
    free(quiet);
    return !whole;
}

// Why the game must not be started from the files as they are now, or NULL.
static const wchar_t *update_blocks_start(void) {
    wchar_t path[PATH_CAP];
    if (externally_managed()) return NULL;
    if (!join_path(path, PATH_CAP, g_cfg.here_dir, L".halo3-update.lock")) return NULL;
    HANDLE lock = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);  // left by a crash or a power cut: nobody holds it
    else if (GetLastError() == ERROR_SHARING_VIOLATION)
        return L"Another launcher is updating Halo 3. Try again when it has finished.";
    if (update_unfinished())
        return reloaded_play ? L"An update stopped halfway. Open Halo Reloaded to repair Halo 3."
                             : L"An update stopped halfway. Open Halo 3 again and choose Repair game files.";
    return NULL;
}

// One update or repair at a time. The file goes away with the handle.
static HANDLE open_update_lock(Updater *u) {
    wchar_t path[PATH_CAP];
    HANDLE lock = INVALID_HANDLE_VALUE;
    DWORD error = ERROR_BAD_PATHNAME;
    if (join_path(path, PATH_CAP, g_cfg.here_dir, L".halo3-update.lock")) {
        lock = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        error = GetLastError();
    }
    if (lock == INVALID_HANDLE_VALUE)
        update_say(u, error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION ? "ISSUE busy" : "ISSUE write");
    return lock;
}

// Which package this copy takes, or -1 when the release lacks it or its checksum. Installed and portable copies
// each stay what they are.
static int pick_package(const Updater *u, const Release *r) {
    wchar_t path[PATH_CAP];
    int asset = -1;
    if (!u->repair && join_path(path, PATH_CAP, g_cfg.here_dir, L"Uninstall.exe") && file_exists(path) && r->asset[ASSET_SETUP].url[0])
        asset = ASSET_SETUP;
    for (int i = ASSET_PORTABLE; asset < 0 && i <= ASSET_LEGACY; ++i) if (r->asset[i].url[0]) asset = i;
    return asset >= 0 && r->asset[asset].checksum[0] ? asset : -1;
}

static int asset_allowed(const Release *r, const char *url, wchar_t wide[UPDATE_URL_CAP]) {
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, url, -1, wide, UPDATE_URL_CAP)) return 0;
    int scheme = url_scheme(wide);
    return scheme == 2 || (scheme == 1 && r->http);
}

// Windows Setup, which shows nothing of its own with /S. It wants /D last and without quotes.
static int run_setup(const wchar_t *setup, HANDLE *held) {
    wchar_t cmd[CMD_CAP];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!format_wide(cmd, CMD_CAP, L"\"%ls\" /S /D=%ls", setup, g_cfg.here_dir) ||
        !CreateProcessW(setup, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    close_held(held);
    DWORD code = 1;
    int ok = WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code) && !code;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return ok;
}

// Puts the launcher `fresh` at `path` and keeps the one that is there as `old`. Windows lets a running program be
// renamed but not deleted. The old one gets its second name first and the new one then takes its place in one step,
// so that a power cut at any moment finds a launcher. Where that is refused, two renames do it.
static int swap_launcher(const wchar_t *path, const wchar_t *fresh, const wchar_t *old, const wchar_t *spare) {
    if (CreateHardLinkW(old, path, NULL)) {
        if (MoveFileExW(fresh, path, MOVEFILE_REPLACE_EXISTING)) return 1;
        if (!DeleteFileW(old)) return move_item(path, spare, 0) && move_item(fresh, path, 0);
    }
    return move_item(path, old, 0) && move_item(fresh, path, 0);
}

// Downloads `r` beside the game, checks it, and swaps it in. Whatever goes wrong, the old files go back.
static int install_release(Updater *u, const Release *r) {
    const wchar_t *here = g_cfg.here_dir;
    wchar_t dir[PATH_CAP], stage[PATH_CAP], backup[PATH_CAP], package[PATH_CAP], path[PATH_CAP], other[PATH_CAP];
    wchar_t url[UPDATE_URL_CAP], text[128];
    char hash[65], want[65] = "", *sum = NULL;
    BuildVersion have, now;
    int moved[PROGRAM_ITEMS] = {0}, placed[PROGRAM_ITEMS] = {0};
    int asset = pick_package(u, r), need_manifest = 0, verify = 0, stuck = 0, begun = 0, result = 12;
    HANDLE held = INVALID_HANDLE_VALUE;

    if (asset < 0) {
        update_say(u, "ISSUE package");
        return 12;
    }
    if (!u->repair) {
        if (!read_version_file(here, text, &have)) {
            update_say(u, "ISSUE version");
            return 12;
        }
        if (!version_replaces(&have, &r->version)) return 0;  // another launcher got there first
        // Going forward must not silently lose the file manifest. Going back to an older release may.
        need_manifest = version_ahead(&r->version, &have) && join_path(path, PATH_CAP, here, L"bin\\files.sha256") && file_exists(path);
    }

    // Beside the game, so that putting files in place is a rename on the same disk.
    u->stage = "write";
    if (!format_wide(dir, PATH_CAP, L"%ls\\.halo3-update-%lx%llx", here, GetCurrentProcessId(), GetTickCount64()) ||
        !join_path(stage, PATH_CAP, dir, L"stage") || !join_path(backup, PATH_CAP, dir, L"backup") ||
        !join_path(package, PATH_CAP, dir, asset == ASSET_SETUP ? L"Halo3-Setup.exe" : L"Halo3-Windows.zip") ||
        !CreateDirectoryW(dir, NULL)) {
        update_say(u, "ISSUE write");
        return 12;
    }
    if (!CreateDirectoryW(stage, NULL) || !CreateDirectoryW(backup, NULL)) goto failed;

    u->stage = "download";
    if (!join_path(path, PATH_CAP, dir, L"checksum") || !asset_allowed(r, r->asset[asset].checksum, url) ||
        !download_file(u, url, path, 0, 4096, 0, NULL, hash)) goto failed;
    sum = read_whole_file(path, 4096, NULL);
    const char *digest = sum ? sum + strspn(sum, " \t\r\n") : "";
    size_t rest = strcspn(digest, " \t\r\n");
    if (rest != 64 || strspn(digest, "0123456789abcdefABCDEF") != 64 ||
        digest[64 + strcspn(digest + 64, "\r\n") + strspn(digest + 64 + strcspn(digest + 64, "\r\n"), " \t\r\n")]) {
        u->stage = "checksum";
        goto failed;
    }
    memcpy(want, digest, 64);
    _strlwr(want);
    long long size = r->asset[asset].size;
    if (!asset_allowed(r, r->asset[asset].url, url) ||
        !download_file(u, url, package, size, size > 0 && size < UPDATE_PACKAGE_CAP ? size : UPDATE_PACKAGE_CAP, 88,
                       "Downloading", hash)) goto failed;
    update_say(u, "PROGRESS 90 Checking the download");
    u->stage = "checksum";
    if (strcmp(hash, want) || (held = hold_checked(u, package, want)) == INVALID_HANDLE_VALUE) goto failed;

    u->stage = "unpack";
    if (asset != ASSET_SETUP) {
        update_say(u, "PROGRESS 92 Unpacking");
        if (!unpack_zip(u, package, stage) || !join_path(path, PATH_CAP, stage, L"Halo3.exe") || !file_exists(path) ||
            !join_path(path, PATH_CAP, stage, L"bin\\halo3.exe") || !file_exists(path)) goto failed;
        // The package must be the build that was announced, or a later one of the same line.
        if (!read_version_file(stage, text, &now) || strcmp(now.line, r->version.line) || version_replaces(&now, &r->version) ||
            (u->repair && wcscmp(text, u->version))) {
            u->stage = "version";
            goto failed;
        }
        // Older releases have no manifest. It is checked whenever there is one, and a repair insists on it.
        verify = u->repair || need_manifest || (join_path(path, PATH_CAP, stage, L"bin\\files.sha256") && file_exists(path));
        if (verify && !check_program_files(u, stage, 0)) {
            u->stage = NULL;
            goto failed;
        }
    }
    // Files the new version does not bring stay, but an old manifest must never stand in for a new one.
    if (!join_path(path, PATH_CAP, here, L"bin") || !join_path(other, PATH_CAP, stage, L"bin") ||
        (dir_exists(path) && !copy_missing(path, other, L"files.sha256"))) goto failed;
    // Setup cannot write over the launcher that is running, but it can write over a copy of it. The copy, and that
    // of the uninstaller, are there for the player if Setup never gets that far.
    static const wchar_t *const spare[] = { L"Halo3.exe", L"Uninstall.exe" };
    for (int i = 0; asset == ASSET_SETUP && i < 2; ++i)
        if (!join_path(path, PATH_CAP, here, spare[i]) || !join_path(other, PATH_CAP, stage, spare[i]) ||
            (file_exists(path) && !CopyFileW(path, other, TRUE))) goto failed;
    // The last moment the update can be cancelled: after this, files are replaced.
    if (update_cancelled(u)) goto failed;
    u->cancel = NULL;

    u->stage = "replace";
    update_say(u, "INSTALLING");
    update_say(u, "PROGRESS 96 Installing");
    // The old launcher may be the one that is running, so it stays until next time.
    wchar_t old[PATH_CAP];
    if (!join_path(old, PATH_CAP, here, L"Halo3.exe.old") || (file_exists(old) && !remove_tree(old))) goto failed;
    if (!join_path(path, PATH_CAP, here, UPDATE_MARK)) goto failed;
    if (!path_exists(path)) {
        if (!write_new_file(path, "", 0)) goto failed;
        begun = 1;
    }
    // The launcher goes first: whatever interrupts the rest, there is one here to repair it.
    wchar_t spare_launcher[PATH_CAP];
    if (!join_path(path, PATH_CAP, here, k_program_items[0]) || !join_path(other, PATH_CAP, stage, k_program_items[0]) ||
        !join_path(spare_launcher, PATH_CAP, backup, k_program_items[0])) goto failed;
    placed[0] = 1;
    if (path_exists(path)) {
        int swapped = swap_launcher(path, other, old, spare_launcher);
        moved[0] = path_exists(old);
        placed[0] = swapped || moved[0];
        if (!swapped) goto failed;
    } else if (path_exists(other) && !move_item(other, path, 0)) goto failed;
    for (int i = 1; i < PROGRAM_ITEMS; ++i) {
        int coming = join_path(other, PATH_CAP, stage, k_program_items[i]) && path_exists(other);
        // Setup writes everything itself, and everything it writes has to be able to go back.
        if (!coming && asset != ASSET_SETUP) continue;
        if (!join_path(path, PATH_CAP, here, k_program_items[i])) goto failed;
        if (path_exists(path)) {
            if (!join_path(other, PATH_CAP, backup, k_program_items[i]) || !move_item(path, other, 0)) goto failed;
            moved[i] = 1;
        }
        placed[i] = 1;
    }
    for (int i = 1; i < PROGRAM_ITEMS; ++i) {
        if (!join_path(other, PATH_CAP, stage, k_program_items[i]) || !path_exists(other)) continue;
        if (!join_path(path, PATH_CAP, here, k_program_items[i]) || !move_item(other, path, 0)) goto failed;
    }
    if (asset == ASSET_SETUP) {
        u->stage = "installer";
        if (!run_setup(package, &held) || !read_version_file(here, text, &now) || strcmp(now.line, r->version.line) ||
            version_replaces(&now, &r->version) || !join_path(path, PATH_CAP, here, L"Halo3.exe") || !file_exists(path) ||
            !join_path(path, PATH_CAP, here, L"bin\\halo3.exe") || !file_exists(path)) goto failed;
        verify = need_manifest || (join_path(path, PATH_CAP, here, L"bin\\files.sha256") && file_exists(path));
    }
    u->stage = "verify";
    if (verify && !check_program_files(u, here, 0)) goto failed;
    result = 10;
    goto done;

failed:
    if (update_cancelled(u)) result = 14;
    else if (u->stage) update_say(u, "ISSUE %s", u->stage);
    for (int i = 0; i < PROGRAM_ITEMS; ++i) {
        if (!placed[i] && !moved[i]) continue;
        // The old launcher takes the new one's place in one step, so that one of them is always there.
        int swap = !i && moved[0];
        int back = join_path(path, PATH_CAP, here, k_program_items[i]) && (swap || remove_tree(path));
        if (moved[i]) back = back && join_path(other, PATH_CAP, backup, k_program_items[i]) &&
                             move_item(i ? other : old, path, swap ? MOVEFILE_REPLACE_EXISTING : 0);
        if (!back) stuck = 1;
    }
    if (stuck) {
        update_say(u, "ISSUE rollback");
        result = 12;
    } else if (begun && join_path(path, PATH_CAP, here, UPDATE_MARK)) DeleteFileW(path);  // as it was before
done:
    free(sum);
    close_held(&held);
    if (!stuck) remove_tree(dir);  // otherwise the backups in it are all there is
    return result;
}

// Looks for the release and, unless only looking, installs it.
static int update_worker(Updater *u, HANDLE *lock) {
    BuildVersion have;
    Release release, beta;
    int code = 11;
    if (u->repair) {
        const wchar_t *s = u->version;
        if (!parse_version_wide(s, &have) || have.number[3] || (have.line[0] && strcmp(have.line, "beta")) || wcsstr(s, L"-dirty") ||
            wcsstr(s, L"-g")) return 13;
        *lock = open_update_lock(u);
        if (*lock == INVALID_HANDLE_VALUE) return 12;
        if (check_program_files(u, g_cfg.here_dir, 1)) return u->restored ? 10 : 21;
        update_say(u, "PROGRESS 0 Restoring damaged program files");
    } else if (!parse_version_wide(u->version, &have)) return 13;

    memset(&beta, 0, sizeof(beta));
    int found = find_release(u, &release);
    // When the betas cannot be read nothing is done, or a copy on a beta build would be taken back to the release.
    if (u->beta && !u->repair) {
        int listed = find_beta(u, &beta);
        if (listed < 0 || (!listed && !strcmp(have.line, "beta") && (!found || !version_ahead(&release.version, &have)))) {
            update_say(u, "ISSUE beta");
            goto done;
        }
        if (listed && (!found || version_ahead(&beta.version, &release.version))) {
            free_release(&release);
            release = beta;
            memset(&beta, 0, sizeof(beta));
            found = 1;
        }
    }
    if (!found) {
        update_say(u, "ISSUE feed");
        goto done;
    }
    if (u->repair) {
        wchar_t tag[64];
        if (!MultiByteToWideChar(CP_UTF8, 0, release.tag, -1, tag, 64) || wcscmp(tag, u->version)) goto done;
    } else if (!version_replaces(&have, &release.version)) {
        update_say(u, "CURRENT %s", release.tag);
        // Asked for by hand, a newer beta is mentioned. Only choosing Beta ever installs one.
        if (u->report && u->force && u->check_only && !u->beta) {
            int listed = find_beta(u, &beta);
            if (listed < 0) update_say(u, "BETA_UNAVAILABLE");
            else if (listed && version_ahead(&beta.version, &have)) update_say(u, "BETA %s", beta.tag);
        }
        code = 0;
        goto done;
    }
    update_say(u, "LATEST %s", release.tag);
    if (u->check_only) {
        code = 12;
        if (pick_package(u, &release) < 0) update_say(u, "ISSUE package");
        else {
            say_notes(u, &release);
            code = 20;
        }
        goto done;
    }
    if (*lock == INVALID_HANDLE_VALUE) *lock = open_update_lock(u);
    code = *lock == INVALID_HANDLE_VALUE ? 12 : install_release(u, &release);
done:
    free_release(&release);
    free_release(&beta);
    return code;
}

// The place named by an environment variable, else `usual` with the repository's name in it.
static void update_place(wchar_t out[UPDATE_URL_CAP], const wchar_t *name, const wchar_t *usual, const wchar_t *repo,
                         const wchar_t *tag) {
    DWORD n = GetEnvironmentVariableW(name, out, UPDATE_URL_CAP);
    if ((!n || n >= UPDATE_URL_CAP) && (!usual || !format_wide(out, UPDATE_URL_CAP, usual, repo, tag))) out[0] = 0;
    n = (DWORD)wcslen(out);
    while (n && out[n - 1] == L'/') out[--n] = 0;
    if (!url_scheme(out)) out[0] = 0;
}

static int run_updater(int force, int report, int check_only, int repair, const wchar_t *version, HANDLE cancel,
                       void (*said)(const char *line, void *ctx), void *ctx) {
    if (externally_managed()) return 0;
    if (!repair && !version_matches_launcher(version)) return report ? 15 : 0;
    if (!repair && !updates_itself()) return report ? 11 : 0;
    Updater *u = calloc(1, sizeof(*u));
    if (!u) return report ? 11 : 0;
    u->force = force;
    u->report = report;
    u->check_only = check_only;
    u->repair = repair;
    u->beta = follows_beta();
    u->version = version;
    u->cancel = cancel;
    u->said = said;
    u->ctx = ctx;
    int code;
    if (report && !check_only && !repair && g_ui.upgrade_reloaded) {
        code = upgrade_to_reloaded(u);
    } else {
        wchar_t repo[128];
        DWORD n = GetEnvironmentVariableW(L"HALO3_UPDATE_REPO", repo, 128);
        if (!n || n >= 128) wcscpy(repo, L"madebyjordan/halo-3-reloaded");
        int own = GetEnvironmentVariableW(L"HALO3_UPDATE_API_URL", NULL, 0) > 1;
        update_place(u->api_url, L"HALO3_UPDATE_API_URL", repair ? L"https://api.github.com/repos/%ls/releases/tags/%ls"
                                                                 : L"https://api.github.com/repos/%ls/releases/latest", repo, version);
        update_place(u->web_url, L"HALO3_UPDATE_WEB_URL", own ? NULL : L"https://github.com/%ls", repo, NULL);
        update_place(u->beta_url, L"HALO3_UPDATE_BETA_API_URL",
                     own ? NULL : L"https://api.github.com/repos/%ls/releases?per_page=20", repo, NULL);
        HANDLE lock = INVALID_HANDLE_VALUE;
        code = u->api_url[0] ? update_worker(u, &lock) : 11;
        wchar_t mark[PATH_CAP];
        if ((code == 10 || code == 21) && join_path(mark, PATH_CAP, g_cfg.here_dir, UPDATE_MARK)) DeleteFileW(mark);
        if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    }
    if (!report && code >= 11 && code <= 14) code = 0;
    free(u);
    return code;
}
