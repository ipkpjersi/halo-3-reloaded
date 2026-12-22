// Included by launcher_saves_windows.h. Only publish a complete personal
// container. Never merge checkpoints, replace a local campaign or copy
// console.txt, Forge files, sign-ins or arbitrary files from content.
static int checkpoint_directory(const wchar_t *path, int create) {
    if (create && !CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}

static int checkpoint_regular_file(const wchar_t *path, DWORD size) {
    WIN32_FILE_ATTRIBUTE_DATA info;
    return GetFileAttributesExW(path, GetFileExInfoStandard, &info) &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
           info.nFileSizeHigh == 0 && info.nFileSizeLow == size;
}

// The game's 0xf998-byte header is also the beginning of its state file.
static int checkpoint_pair_matches(const wchar_t *header, const wchar_t *state) {
    FILE *h = _wfopen(header, L"rb"), *s = _wfopen(state, L"rb");
    unsigned char a[4096], b[4096];
    int ok = h && s;
    for (size_t left = 0xf998; ok && left;) {
        size_t n = left < sizeof(a) ? left : sizeof(a);
        ok = fread(a, 1, n, h) == n && fread(b, 1, n, s) == n && !memcmp(a, b, n);
        left -= n;
    }
    if (h) fclose(h);
    if (s) fclose(s);
    return ok;
}

// Same H3CH catalogue record as port_read_header in kernel/content.c.
static int checkpoint_metadata_matches(const wchar_t *path, const wchar_t *id, const wchar_t *name) {
    unsigned char bytes[336];
    FILE *f = _wfopen(path, L"rb");
    if (!f) return 0;
    size_t n = fread(bytes, 1, sizeof(bytes), f);
    fclose(f);
    if (n != sizeof(bytes) || memcmp(bytes, "H3CH\1\0\0\0", 8)) return 0;
    uint64_t owner;
    uint32_t title, type, checksum, hash = 0x811c9dc5u;
    memcpy(&checksum, bytes + 8, 4);
    memcpy(&owner, bytes + 12, 8);
    memcpy(&title, bytes + 20, 4);
    memcpy(&type, bytes + 24, 4);
    for (size_t i = 12; i < n; ++i) hash = (hash ^ bytes[i]) * 0x01000193u;
    if (hash != checksum || owner != wcstoull(id, NULL, 16) || title != 0x4d5307e6 || type != 1) return 0;
    size_t length = wcslen(name);
    for (size_t i = 0; i < length; ++i)
        if (towlower(name[i]) != towlower(bytes[28 + i])) return 0;
    return bytes[28 + length] == 0;
}

static int checkpoint_copy_container(const wchar_t *src, const wchar_t *dst, const wchar_t *title,
                                     const wchar_t *id, const wchar_t *name) {
    static const wchar_t *const names[] = {
        L"gamestate.hdr", L"mmiof.bmf", L"gamestate_2p.hdr", L"mmiof_2p.bmf",
        L"gamestate_3p.hdr", L"mmiof_3p.bmf", L"gamestate_4p.hdr", L"mmiof_4p.bmf"
    };
    wchar_t dir[PATH_CAP], final[PATH_CAP], meta[PATH_CAP], published[PATH_CAP], stage[PATH_CAP];
    wchar_t sidecar[64], temp[64], a[PATH_CAP], b[PATH_CAP], h[PATH_CAP], s[PATH_CAP];
    format_wide(sidecar, 64, L"%ls.header", name);
    format_wide(temp, 64, L"checkpoint-import-%lu-%lu", GetCurrentProcessId(), GetTickCount());
    if (!join_path(dir, PATH_CAP, src, name) || !checkpoint_directory(dir, 0) ||
        !join_path(final, PATH_CAP, dst, name) || !join_path(meta, PATH_CAP, src, sidecar) ||
        !checkpoint_regular_file(meta, 336) || !checkpoint_metadata_matches(meta, id, name) ||
        !join_path(published, PATH_CAP, dst, sidecar) ||
        !join_path(stage, PATH_CAP, title, temp) || !CreateDirectoryW(stage, NULL))
        return 0;

    int pairs = 0;
    for (int i = 0; i < 8; i += 2) {
        if (!join_path(a, PATH_CAP, dir, names[i]) || !join_path(b, PATH_CAP, dir, names[i + 1])) goto failed;
        if (!file_exists(a) && !file_exists(b)) continue;
        if (!checkpoint_regular_file(a, 0xf998) || !checkpoint_regular_file(b, 0x7e0000) ||
            !join_path(h, PATH_CAP, stage, names[i]) || !join_path(s, PATH_CAP, stage, names[i + 1]) ||
            !CopyFileW(a, h, TRUE) || !CopyFileW(b, s, TRUE) || !checkpoint_pair_matches(h, s))
            goto failed;
        ++pairs;
    }
    if (!pairs || !CopyFileW(meta, published, TRUE)) goto failed;
    if (MoveFileW(stage, final)) return pairs;
    DeleteFileW(published);
failed:
    for (int i = 0; i < 8; ++i)
        if (join_path(a, PATH_CAP, stage, names[i])) DeleteFileW(a);
    RemoveDirectoryW(stage);
    return 0;
}

static void saves_copy_checkpoints(SavesCopy *c, const wchar_t *from, const wchar_t *to) {
    wchar_t source[PATH_CAP], dest[PATH_CAP], pattern[PATH_CAP];
    if (!join_path(source, PATH_CAP, from, L"content") || !checkpoint_directory(source, 0) ||
        !join_path(dest, PATH_CAP, to, L"content") || !checkpoint_directory(dest, 1) ||
        !join_path(pattern, PATH_CAP, source, L"*")) return;
    WIN32_FIND_DATAW entry;
    HANDLE owners = FindFirstFileW(pattern, &entry);
    if (owners == INVALID_HANDLE_VALUE) return;
    do {
        wchar_t owner[PATH_CAP], title[PATH_CAP], src[PATH_CAP], dst[PATH_CAP];
        const wchar_t *id = entry.cFileName;
        if (wcslen(id) != 16 || wcsspn(id, L"0123456789abcdefABCDEF") != 16 ||
            !wcscmp(id, L"0000000000000000") ||
            !join_path(owner, PATH_CAP, source, id) || !checkpoint_directory(owner, 0) ||
            !join_path(title, PATH_CAP, owner, L"4D5307E6") || !checkpoint_directory(title, 0) ||
            !join_path(src, PATH_CAP, title, L"00000001") || !checkpoint_directory(src, 0) ||
            !join_path(pattern, PATH_CAP, src, L"personal*")) continue;
        WIN32_FIND_DATAW item;
        HANDLE items = FindFirstFileW(pattern, &item);
        if (items == INVALID_HANDLE_VALUE) continue;
        do {
            const wchar_t *name = item.cFileName;
            size_t n = wcslen(name);
            if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n < 25 || n > 32 ||
                _wcsnicmp(name, L"personal", 8) || wcsspn(name + 8, L"0123456789abcdefABCDEF") != n - 8) continue;
            if (!join_path(owner, PATH_CAP, dest, id) || !checkpoint_directory(owner, 1) ||
                !join_path(title, PATH_CAP, owner, L"4D5307E6") || !checkpoint_directory(title, 1) ||
                !join_path(dst, PATH_CAP, title, L"00000001") || !checkpoint_directory(dst, 1) ||
                !join_path(pattern, PATH_CAP, dst, L"personal*")) break;
            WIN32_FIND_DATAW existing;
            HANDLE found = FindFirstFileW(pattern, &existing);
            if (found != INVALID_HANDLE_VALUE) {
                FindClose(found);
                saves_log(c, L"  kept this profile's existing campaign checkpoints");
                break;
            }
            if (GetLastError() != ERROR_FILE_NOT_FOUND) break;
            int pairs = checkpoint_copy_container(src, dst, title, id, name);
            if (pairs) {
                c->changed += 2 * pairs + 1;
                c->checkpoints += pairs;
                saves_log(c, L"  copied %d campaign checkpoint(s) and their catalogue header", pairs);
                break;
            }
            saves_log(c, L"  skipped incomplete or unreadable campaign checkpoint set");
        } while (FindNextFileW(items, &item));
        FindClose(items);
    } while (FindNextFileW(owners, &entry));
    FindClose(owners);
}
