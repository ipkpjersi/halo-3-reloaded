// Marketplace map packs and the shader packs. A player drops packages into the DLC folder at any time, and the shaders
// of the maps inside them are only in packs built since. shaders/packages.txt names the packages the current Vulkan
// pack was built with, tied to that pack's fingerprint: a pack another tool publishes in its place never matches.
// Halo Reloaded prepares the game without the player's DLC folder, so --play rebuilds rather than asking for setup.
#include "../sdk/kernel/stfs.h"

#define PACKAGES_TITLE 0x4d5307e6ul
#define PACKAGES_CONTENT_TYPE 2ul
#define PACKAGES_STAMP SETUP_TEXT("packages.txt")

typedef struct {
    unsigned count;
    uint64_t sum; // independent of the order the folder is listed in
} PackageSet;

static uint64_t package_hash(uint64_t h, const void *bytes, size_t size) {
    for (size_t i = 0; i < size; ++i) h = (h ^ ((const unsigned char *)bytes)[i]) * UINT64_C(1099511628211);
    return h;
}

static uint32_t package_be32(const unsigned char *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// The console's own folder for downloaded content, beside the drop-in DLC folder.
static int marketplace_root(setup_char *path) {
    return join_path(path, PATH_CAP, g_cfg.data_dir, SETUP_TEXT("content/0000000000000000/4D5307E6/00000002"));
}

// A Halo 3 marketplace package, by its header: the content id and the hash that covers everything in it.
static void packages_add_file(PackageSet *set, const setup_char *path) {
    FILE *f = setup_open(path, SETUP_TEXT("rb"));
    if (!f) return;
    unsigned char h[PORT_STFS_PEEK_SIZE];
    int ok = fread(h, 1, sizeof(h), f) == sizeof(h);
    fclose(f);
    if (!ok || (memcmp(h, "LIVE", 4) && memcmp(h, "PIRS", 4) && memcmp(h, "CON ", 4)) ||
        package_be32(h + 0x344) != PACKAGES_CONTENT_TYPE || package_be32(h + 0x360) != PACKAGES_TITLE) return;
    set->sum += package_hash(package_hash(UINT64_C(14695981039346656037), h + 0x32c, 20), h + 0x381, 20);
    set->count++;
}

// A map of a package a player unpacked into a folder of its own.
static void packages_add_map(PackageSet *set, const setup_char *name, uint64_t size) {
    size_t n = setup_len(name);
    if (n <= 4 || setup_cmp(name + n - 4, SETUP_TEXT(".map"))) return;
    set->sum += package_hash(package_hash(UINT64_C(14695981039346656037), name, n * sizeof(*name)), &size, sizeof(size));
    set->count++;
}

static void packages_scan(PackageSet *set, const setup_char *root, int depth) {
    setup_char path[PATH_CAP];
#ifdef _WIN32
    WIN32_FIND_DATAW e;
    if (!join_path(path, PATH_CAP, root, L"*")) return;
    HANDLE find = FindFirstFileW(path, &e);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const setup_char *name = e.cFileName;
        int directory = (e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        uint64_t size = (uint64_t)e.nFileSizeHigh << 32 | e.nFileSizeLow;
#else
    DIR *find = opendir(root);
    if (!find) return;
    for (struct dirent *e; (e = readdir(find)) != NULL;) {
        const setup_char *name = e->d_name;
        struct stat st;
        if (!join_path(path, PATH_CAP, root, name) || stat(path, &st) != 0) continue;
        int directory = S_ISDIR(st.st_mode);
        uint64_t size = (uint64_t)st.st_size;
#endif
        // Disc 2's maps have their own stamp (dlc.txt).
        if (name[0] == '.' || (directory && (depth || !setup_cmp(name, SETUP_TEXT("odst_mythic"))))) continue;
        if (!join_path(path, PATH_CAP, root, name)) continue;
        if (directory) packages_scan(set, path, depth + 1);
        else if (depth) packages_add_map(set, name, size);
        else packages_add_file(set, path);
#ifdef _WIN32
    } while (FindNextFileW(find, &e));
    FindClose(find);
#else
    }
    closedir(find);
#endif
}

// What packages.txt says of a pack built now, "" when the player has no packages. `hashes`: the staged fingerprints
// of a pack about to be published, or null for the current one's.
static void packages_stamp(setup_char out[64], const setup_char *dlc_root, const setup_char *hashes) {
    setup_char path[PATH_CAP];
    PackageSet set = {0};
    uint64_t pack[2] = {0};
    out[0] = 0;
    packages_scan(&set, dlc_root, 0);
    if (marketplace_root(path) && setup_cmp(path, dlc_root)) packages_scan(&set, path, 0);
    if (!set.count) return;
    if (hashes || join_path(path, PATH_CAP, g_cfg.data_dir, SETUP_TEXT("setup.hashes"))) {
        FILE *f = setup_open(hashes ? hashes : path, SETUP_TEXT("rb"));
        if (f) {
            if (fread(pack, sizeof(pack), 1, f) != 1) pack[1] = 0;
            fclose(f);
        }
    }
#ifdef _WIN32
    format_wide(out, 64, L"%u|%016llx|%016llx", set.count, (unsigned long long)set.sum, (unsigned long long)pack[1]);
#else
    snprintf(out, 64, "%u|%016llx|%016llx", set.count, (unsigned long long)set.sum, (unsigned long long)pack[1]);
#endif
}

static int packages_root(setup_char root[PATH_CAP]) {
#ifdef _WIN32
    return resolve_dlc_root(root);
#else
    const char *chosen = getenv("HALO3_DLC");
    if (!chosen || !chosen[0]) return join_path(root, PATH_CAP, g_cfg.data_dir, "dlc");
    if (strlen(chosen) >= PATH_CAP) return 0;
    strcpy(root, chosen);
    return 1;
#endif
}

// Whether the shaders of every package the game will list are in the managed pack. Taking a package away leaves
// shaders nothing uses, which is no reason to make a player wait.
static int packages_current(void) {
    setup_char root[PATH_CAP], path[PATH_CAP], dir[PATH_CAP], want[64], have[64];
    if (g_cfg.custom_shader_pack || !packages_root(root)) return 1;
    packages_stamp(want, root, NULL);
    if (!want[0]) return 1;
    parent_dir(g_cfg.shader_pack, dir, PATH_CAP);
    if (!join_path(path, PATH_CAP, dir, PACKAGES_STAMP)) return 1;
    read_small_text_file(path, have, 64);
    return !setup_cmp(want, have);
}

// packages.txt for the pack being published with `hashes`. Nothing is written without packages: an earlier stamp no
// longer matches the new pack.
static int packages_stage(SetupFile files[], size_t *count, const setup_char *pack_dir, const setup_char *dlc_root,
    const setup_char *hashes) {
    setup_char text[64];
    packages_stamp(text, dlc_root, hashes);
    if (!text[0]) return 1;
    SetupFile *stamp = &files[(*count)++];
    return prepare_setup_file(stamp, pack_dir, PACKAGES_STAMP) && write_small_text_file(stamp->tmp, text);
}
