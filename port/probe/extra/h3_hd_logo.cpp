// The main menu's Halo 3 and Bungie logos drawn sharp at any resolution (from Summer's halo-3 port, v0.10.0):
// the bitmaps ui\halox\main_menu\halo3_logo_ui and bungielogo are swapped for textures
// decoded from his own vector redraws (halo-3-menu-press.svg, bungie-halo-3-menu.svg), framed like the retail
// textures and rendered to the PNGs embedded here by port/probe/render-menu-logos.sh.
#include <xtl.h>
#include <xgraphics.h>

#include <stdlib.h>
#include <string.h>

#include "bitmaps/bitmap_data.h"
#include "bitmaps/bitmap_group_definitions.h"
#include "cache/cache_file_globals.h"
#include "cache/cache_file_header.h"
#include "cseries/cseries.h"
#include "d3d/d3dx_decode.h"
#include "interface/main_menu_scene.h"
#include "game/game_globals.h"
#include "game/game_globals_inline.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_textures_cache.h"
#include "tag_files/file_reference.h"
#include "tag_files/files.h"
#include "tag_files/files_windows.h"
#include "tag_files/tag_groups.h"

#if defined(HALO3_64BIT)

namespace {

static const unsigned char k_h3_hd_logo_png[] = {
#embed "h3_hd_logo.png"
};

static const unsigned char k_bungie_hd_logo_png[] = {
#embed "bungie_hd_logo.png"
};

struct hd_logo_slot {
    const char *tag_name;
    const unsigned char *png;
    uint32_t png_size;
    long tag_index;
    IDirect3DDevice9 *device;
    IDirect3DTexture9 *texture;
    bitmap_data bm_data;
    bool uploaded;
};

hd_logo_slot g_logo_slots[] = {
    { "ui\\halox\\main_menu\\halo3_logo_ui", k_h3_hd_logo_png, (uint32_t)sizeof(k_h3_hd_logo_png), -1, nullptr, nullptr, {}, false },
    { "ui\\halox\\main_menu\\bungielogo",    k_bungie_hd_logo_png, (uint32_t)sizeof(k_bungie_hd_logo_png), -1, nullptr, nullptr, {}, false },
};

const int k_logo_slot_count = (int)(sizeof(g_logo_slots) / sizeof(g_logo_slots[0]));

unsigned long g_logo_scanned_checksum = 0;

bool any_logo_slot_found()
{
    for (int i = 0; i < k_logo_slot_count; ++i) {
        if (g_logo_slots[i].tag_index != -1)
            return true;
    }
    return false;
}

unsigned char g_logo_lock;
struct s_logo_lock_guard {
    s_logo_lock_guard() {
        while (__atomic_test_and_set(&g_logo_lock, __ATOMIC_ACQUIRE)) {}
    }
    ~s_logo_lock_guard() {
        __atomic_clear(&g_logo_lock, __ATOMIC_RELEASE);
    }
};

bool scan_mainmenu_for_logo_tags()
{
    const auto *header = cache_files_get_header();
    if (!header || header->checksum == 0)
        return false;
    if (header->checksum == g_logo_scanned_checksum)
        return any_logo_slot_found();

    g_logo_scanned_checksum = header->checksum;
    for (int i = 0; i < k_logo_slot_count; ++i)
        g_logo_slots[i].tag_index = -1;

    // The Classic redraw would cover the Disc 2 title artwork.
    if (strcmp(header->name, "mainmenu") != 0 || port_mythic_menu_active())
        return false;

    const char *candidates[2] = { "maps\\mainmenu.map", nullptr };
    char scen_path[256] = {};
    if (tls_game_globals() && tls_game_globals()->options.scenario_path[0]) {
        csnzprintf(scen_path, sizeof(scen_path), "%s.map", tls_game_globals()->options.scenario_path);
        candidates[1] = scen_path;
    }

    s_file_reference file = {};
    unsigned long error = 0;
    bool opened = false;
    for (int c = 0; c < 2 && !opened; ++c) {
        if (!candidates[c]) continue;
        file_reference_create_from_path(&file, candidates[c], false);
        opened = file_open(&file, 1, &error);
    }
    if (!opened)
        return false;

    s_cache_file_header disk_header = {};
    unsigned long *offsets = nullptr;
    char *buffer = nullptr;
    unsigned long count = 0;
    unsigned long size = 0;
    bool ok = file_read(&file, sizeof(disk_header), true, &disk_header)
        && __builtin_bswap32(disk_header.header_signature) == k_cache_file_header_signature
        && __builtin_bswap32(disk_header.version) == k_cache_file_version;
    if (ok) {
        count = __builtin_bswap32(disk_header.tag_name_count);
        size = __builtin_bswap32(disk_header.tag_name_buffer_size);
        const unsigned long base = __builtin_bswap32(disk_header.section_address_to_offsets[0]);
        const unsigned long indices_at = base + __builtin_bswap32(disk_header.tag_name_indices_offset);
        const unsigned long names_at = base + __builtin_bswap32(disk_header.tag_name_buffer_offset);
        const unsigned long index_bytes = count * sizeof(*offsets);
        const unsigned long file_size = file_get_eof(&file);
        ok = count > 0 && count <= 0x10000 && size > 0
            && indices_at <= file_size && index_bytes <= file_size - indices_at
            && names_at <= file_size && size <= file_size - names_at;
        if (ok) {
            offsets = (unsigned long *)malloc(index_bytes);
            buffer = (char *)malloc(size);
            ok = offsets && buffer
                && file_set_position(&file, indices_at, true) && file_read(&file, index_bytes, true, offsets)
                && file_set_position(&file, names_at, true) && file_read(&file, size, true, buffer);
        }
    }
    file_close(&file);

    if (ok && global_tag_instances) {
        int found = 0;
        for (unsigned long i = 0; i < count && found < k_logo_slot_count; ++i) {
            const unsigned long off = __builtin_bswap32(offsets[i]);
            if (off >= size) continue;
            const char *name = buffer + off;
            unsigned long end = off;
            while (end < size && buffer[end] != '\0') ++end;
            if (end >= size) continue;
            for (int s = 0; s < k_logo_slot_count; ++s) {
                auto &slot = g_logo_slots[s];
                if (slot.tag_index == -1 && strcmp(name, slot.tag_name) == 0) {
                    long idx = ((long)global_tag_instances[i].salt << 16) | (long)i;
                    if (tag_try_and_get_unsafe('bitm', idx)) {
                        slot.tag_index = idx;
                        ++found;
                    }
                    break;
                }
            }
        }
    }

    free(offsets);
    free(buffer);
    return any_logo_slot_found();
}

bool ensure_logo_texture_uploaded(hd_logo_slot &slot, const bitmap_data *orig_bitmap)
{
    IDirect3DDevice9 *device = c_rasterizer::get_device();
    if (!device) return false;
    if (device != slot.device) {
        slot.device = device;
        slot.uploaded = false;
        slot.texture = nullptr;
    }
    if (slot.uploaded)
        return slot.texture != nullptr;

    s_port_image_info info = {};
    uint32_t *pixels = nullptr;
    if (!port_image_decode(slot.png, slot.png_size, &info, &pixels) || !pixels)
        return false;

    if (info.width == 0 || info.height == 0) {
        free(pixels);
        return false;
    }

    const D3DFORMAT tex_format = (!orig_bitmap || orig_bitmap->curve != 0)
        ? (D3DFORMAT)(D3DFMT_A8R8G8B8 | 0x7e00)
        : D3DFMT_A8R8G8B8;
    IDirect3DTexture9 *tex = static_cast<IDirect3DTexture9 *>(D3DDevice_CreateTexture(
        info.width, info.height, 1, 1, 0, tex_format, D3DPOOL_MANAGED, D3DRTYPE_TEXTURE));
    if (!tex) {
        free(pixels);
        return false;
    }

    bool ok = false;
    D3DLOCKED_RECT lock = {};
    tex->LockRect(0, &lock, NULL, 0);
    if (lock.pBits && lock.Pitch >= (int)(info.width * sizeof(uint32_t))) {
        uint32_t *dest = static_cast<uint32_t *>(lock.pBits);
        const unsigned int pitch = (unsigned int)lock.Pitch / sizeof(uint32_t);
        for (unsigned int y = 0; y < info.height; ++y) {
            const uint32_t *row = pixels + y * info.width;
            for (unsigned int x = 0; x < info.width; ++x)
                dest[XGAddress2DTiledOffset(x, y, pitch, sizeof(uint32_t))] = row[x];
        }
        ok = true;
    }
    tex->UnlockRect(0);
    free(pixels);

    if (!ok)
        return false;

    slot.texture = tex;
    if (orig_bitmap)
        slot.bm_data = *orig_bitmap;
    slot.bm_data.width = (short)info.width;
    slot.bm_data.height = (short)info.height;
    slot.bm_data.mipmap_count = 1;
    slot.bm_data.format = 11; // _bitmap_format_a8r8g8b8
    slot.uploaded = true;
    return true;
}

} // namespace

bool port_h3_hd_logo_get_texture(long tag_index, long index, const bitmap_data *orig_bitmap,
    c_rasterizer_texture_ref *out_element, const bitmap_data **out_entry, __int64 *out_datum)
{
    if (index != 0 || tag_index == -1)
        return false;
    // Fast path, no locks: this runs on every bitmap lookup (thousands per
    // frame, several threads). Once the current map is scanned, any tag that
    // is not one of the two logo tags is rejected here.
    if (const auto *header = cache_files_get_header()) {
        const unsigned long scanned = __atomic_load_n(&g_logo_scanned_checksum, __ATOMIC_ACQUIRE);
        if (header->checksum != 0 && header->checksum == scanned) {
            bool candidate = false;
            for (int s = 0; s < k_logo_slot_count; ++s) {
                if (__atomic_load_n(&g_logo_slots[s].tag_index, __ATOMIC_RELAXED) == tag_index)
                    candidate = true;
            }
            if (!candidate)
                return false;
        }
    }
    s_logo_lock_guard guard;
    if (!scan_mainmenu_for_logo_tags())
        return false;
    for (int s = 0; s < k_logo_slot_count; ++s) {
        auto &slot = g_logo_slots[s];
        if (tag_index == slot.tag_index) {
            if (!ensure_logo_texture_uploaded(slot, orig_bitmap))
                return false;
            if (out_datum) *out_datum = 0;
            *out_entry = &slot.bm_data;
            *out_element = c_rasterizer_texture_ref((D3DBaseTexture *)slot.texture);
            return true;
        }
    }
    return false;
}

#endif
