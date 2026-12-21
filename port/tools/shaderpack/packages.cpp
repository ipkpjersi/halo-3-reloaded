// The maps inside Xbox 360 marketplace packages ("LIVE", "PIRS", "CON "), read in place with the game's own package
// reader (port/sdk/kernel/stfs.c). The game unpacks a package the first time it is opened, which is after setup has
// built the shaders, so setup has to look inside the files a player dropped in.
#define TOOL_LIBRARY // shaderpack's entry point is in main.cpp
#include "shaderpack.h"
#include "../../sdk/kernel/stfs.c"

static const unsigned long HALO3_TITLE_ID = 0x4d5307e6ul;
static const unsigned long CONTENT_MARKETPLACE = 2ul;

static u32 sha_rotate(u32 v, int n) { return v << n | v >> (32 - n); }

static void sha_block(u32 state[5], const u8 *p) {
    u32 w[80];
    for (int i = 0; i < 16; i++) w[i] = (u32)p[4 * i] << 24 | (u32)p[4 * i + 1] << 16 | (u32)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 80; i++) w[i] = sha_rotate(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    u32 a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    for (int i = 0; i < 80; i++) {
        u32 f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999u
              : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1u
              : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdcu
                       : (b ^ c ^ d) + 0xca62c1d6u;
        u32 t = sha_rotate(a, 5) + f + e + w[i];
        e = d; d = c; c = sha_rotate(b, 30); b = a; a = t;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
}

// The console's SHA-1, as stfs.c calls it: always one buffer and a whole digest.
void XeCryptSha(const void *in1, unsigned int size1, const void *, unsigned int, const void *, unsigned int,
                unsigned char *out, unsigned int out_size) {
    u32 state[5] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u};
    const u8 *p = (const u8 *)in1;
    unsigned int left = size1;
    for (; left >= 64; left -= 64, p += 64) sha_block(state, p);
    u8 tail[128] = {0};
    memcpy(tail, p, left);
    tail[left] = 0x80;
    unsigned int end = left < 56 ? 64 : 128;
    u64 bits = (u64)size1 * 8;
    for (int i = 0; i < 8; i++) tail[end - 1 - i] = (u8)(bits >> (8 * i));
    for (unsigned int at = 0; at < end; at += 64) sha_block(state, tail + at);
    for (unsigned int i = 0; i < out_size && i < 20; i++) out[i] = (u8)(state[i / 4] >> (24 - 8 * (i % 4)));
}

static unsigned long package_read(void *context, unsigned long long offset, void *buffer, unsigned long size) {
    FILE *f = (FILE *)context;
#if defined(_WIN32)
    if (_fseeki64(f, (i64)offset, SEEK_SET) != 0) return PORT_ERROR_FILE_CORRUPT;
#else
    if (fseeko(f, (off_t)offset, SEEK_SET) != 0) return PORT_ERROR_FILE_CORRUPT;
#endif
    return fread(buffer, 1, size, f) == size ? PORT_ERROR_SUCCESS : PORT_ERROR_HANDLE_EOF;
}

static port_stfs g_package; // large: one at a time

// The file at `path` opened as a Halo 3 marketplace package, or null for any other file. A package that cannot be
// used is reported and left out, as the game leaves it out: it must not stop the shaders of everything else.
static FILE *package_open(Str path) {
    FILE *f = file_open(path, "rb");
    if (!f) return nullptr;
    u8 header[PORT_STFS_PEEK_SIZE];
    port_stfs_summary summary;
    if (fread(header, 1, sizeof(header), f) != sizeof(header) || port_stfs_peek(header, sizeof(header), &summary) != 0 ||
        summary.title_id != HALO3_TITLE_ID || summary.content_type != CONTENT_MARKETPLACE) {
        fclose(f);
        return nullptr;
    }
#if defined(_WIN32)
    _fseeki64(f, 0, SEEK_END);
    i64 size = _ftelli64(f);
#else
    fseeko(f, 0, SEEK_END);
    i64 size = (i64)ftello(f);
#endif
    unsigned long result = port_stfs_open(&g_package, package_read, f, size > 0 ? (unsigned long long)size : 0, 1);
    if (result == PORT_ERROR_SUCCESS) return f;
    errfln("shaderpack: %s: damaged package left out (error %d)", path, (int)result);
    fclose(f);
    return nullptr;
}

void package_list_maps(Str path, Array<Map_Source> *out) {
    FILE *f = package_open(path);
    if (!f) return;
    for (unsigned long i = 0; i < g_package.entry_count; i++) {
        const port_stfs_entry *e = &g_package.entries[i];
        Str name = str_until_nul((const u8 *)e->name, sizeof(e->name));
        if (e->directory || !str_has_suffix(name, ".map")) continue;
        Map_Source source = {};
        source.path = afmt("%s/%s", path, name);
        source.package = path;
        source.entry = (isize)i;
        source.optional = true;
        out->push(source);
    }
    fclose(f);
}

bool package_read_map(const Map_Source *source, Array<u8> *out) {
    *out = Array<u8>{};
    FILE *f = package_open(source->package);
    if (!f) return false;
    bool ok = source->entry < (isize)g_package.entry_count;
    unsigned long size = ok ? g_package.entries[source->entry].size : 0;
    out->resize((isize)size);
    for (unsigned long at = 0; ok && at < size;) {
        unsigned int done = 0;
        ok = port_stfs_read(&g_package, (unsigned long)source->entry, at, out->data + at, size - at, &done) == 0 && done > 0;
        at += done;
    }
    fclose(f);
    if (!ok) {
        errfln("shaderpack: %s: damaged, left out", source->path);
        out->free_all();
    }
    return ok;
}
