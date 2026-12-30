// Run from dxil_opaque.py. Exercise the real pack reader without game data or compressed modules.
#include "../../sdk/runtime/port_abi.h"
#include "../../shaders/shader_pack.cpp"
#include <assert.h>
#include <initializer_list>

// Reading the table must never decompress shader bytecode.
extern "C" int PORT_MS_ABI z_inflateInit2_(z_streamp, int, const char *, int) { abort(); }
extern "C" int PORT_MS_ABI z_inflate(z_streamp, int) { abort(); }
extern "C" int PORT_MS_ABI z_inflateEnd(z_streamp) { abort(); }

int main()
{
    for (unsigned fmt = 0; fmt < 64; ++fmt) {
        xe_vertex_unpack u;
        float den[4];
        xe_vertex_unpack_fill(fmt, 0, &u, den);
        const unsigned count = xe_vertex_word_count(&u);
        const unsigned expected = fmt == 35 || fmt == 38 ? 4 : fmt == 57 ? 3 :
            fmt == 26 || fmt == 32 || fmt == 34 || fmt == 37 ? 2 : (u.widths ? 1 : 0);
        assert(count == expected);
        assert(xe_vertex_fetch_bytes(&u, true) == 16);
        u.mode_flags |= count << XE_VF_DXIL_WORDS_SHIFT;
        assert(xe_vertex_fetch_bytes(&u, false) == 16);
        assert(xe_vertex_fetch_bytes(&u, true) == (count ? count * 4 : 16));
        for (unsigned remaining = 0; remaining <= 16; ++remaining) {
            const unsigned loaded = count < remaining / 4 ? count : remaining / 4;
            for (unsigned c = 0; c < 4; ++c) {
                if (((u.widths >> (8 * c)) & 255u) == 0) continue;
                unsigned word = (u.layout >> (8 * c + 5)) & 3;
                assert((word < loaded) == ((word + 1) * 4 <= remaining));
                if (((u.mode_flags >> XE_VF_MODE_SHIFT) & 3) == XE_VF_MODE_PACKED) {
                    const unsigned lane = (u.widths & 255) == 32 ? c : u.widths == 0x10101010 ? c / 2 : 0;
                    assert(word == lane);
                    const unsigned bits = (u.widths >> (8 * c)) & 255, shift = 32 - bits;
                    const unsigned bit = (u.layout >> (8 * c)) & 31;
                    for (uint32_t x : {0u, 1u, 0xffffffffu, 0x80008000u, 0xa55a5aa5u, 0x7ffffffeu}) {
                        const uint32_t high = x << (shift - bit);
                        const uint32_t field = (x >> bit) & (UINT32_MAX >> shift);
                        const uint32_t sign = 1u << (bits - 1);
                        assert((high >> shift) == field);
                        assert((int32_t(high) >> shift) == int32_t((field ^ sign) - sign));
                    }
                }
            }
        }
    }
    const unsigned heights[] = {1u, 540u, 1024u, 8192u};
    for (unsigned w = 1; w <= 8192; ++w) {
        for (unsigned h : heights) {
            uint32_t out[4] = {7, 8, 0, 0};
            xe_fetch_dxil_scales((w - 1) | ((h - 1) << 13), out);
            float factor[2];
            memcpy(factor, out + 2, sizeof(factor));
            assert(out[0] == 7 && out[1] == 8);
            const float eps = 1.5f / 1024.0f;
            for (int k = 0; k < 2; ++k) {
                const float dim = float(k ? h : w);
                assert((factor[0] > 0 ? factor[k] * eps : -factor[k]) == eps / dim);
                if (factor[0] > 0)
                    assert(factor[k] * (eps - 3.5f) == (eps - 3.5f) / dim);
            }
        }
    }
    struct fixture {
        s_shader_pack_file_header_v4 header;
        uint32_t extension[3];
        s_shader_pack_file_module modules[4];
        uint32_t row_header[2];
        s_shader_pack_dxil_rows rows;
        s_shader_pack_file_xenos ps;
        s_shader_pack_file_xenos_element elements[11];
        s_shader_pack_file_xenos_def literal;
        uint32_t strings;
    } f = {};
    auto &h = f.header.v3;
    h.magic = SHADER_PACK_MAGIC;
    h.version = SHADER_PACK_VERSION_XENOS_DXIL;
    h.header_size = sizeof(f.header);
    h.file_size = h.blob_offset = sizeof(f);
    h.abi_version = XE_ABI_VERSION;
    h.module_count = 4;
    h.module_offset = offsetof(fixture, modules);
    h.xenos_count = 1;
    h.xenos_offset = offsetof(fixture, ps);
    h.string_size = 1;
    h.string_offset = offsetof(fixture, strings);
    h.texture_offset = h.element_offset = h.def_offset = h.stream_offset = h.rect_gs_offset = h.string_offset;
    h.tess_vs_module = 1;
    f.header.root_signature_module = 2;
    f.header.module_format = SHADER_PACK_MODULE_FORMAT_DXIL;
    f.ps.stage = k_shader_pack_stage_pixel;
    f.ps.model = k_shader_pack_xenos_fragment;
    f.ps.color_outputs = 1;
    for (auto &m : f.modules) m.spirv_size = 4;
    auto check = [&](bool valid, uint32_t expected = 0) {
        s_shader_pack pack = {};
        pack.data = (uint8_t *)&f;
        pack.size = sizeof(f);
        h.table_crc32 = crc32(pack.data + h.header_size, h.blob_offset - h.header_size);
        assert(validate(&pack) == valid);
        if (valid) {
            assert(!shader_pack_module_matches(nullptr, 0, 4, 0));
            assert(shader_pack_module_matches(&pack, 0, 4, 0));
            assert(!shader_pack_module_matches(&pack, h.module_count, 4, 0));
            assert(!shader_pack_module_matches(&pack, 0, 8, 0));
            assert(!shader_pack_module_matches(&pack, 0, 4, 1));
            assert(shader_pack_opaque_pixel_module(&pack, 0) == expected);
            assert(shader_pack_opaque_pixel_module(&pack, 1) == 1);
            assert(shader_pack_opaque_pixel_module(&pack, SHADER_PACK_NOT_FOUND) == SHADER_PACK_NOT_FOUND);
            const bool have_rows = f.header.module_format == SHADER_PACK_MODULE_FORMAT_DXIL && f.row_header[0];
            assert(shader_pack_dxil_rows(&pack, 0) == (have_rows ? &f.rows : nullptr));
            assert(!shader_pack_dxil_rows(&pack, 1) && !shader_pack_dxil_rows(nullptr, 0));
        }
    };
    check(true); // no extension
    memcpy(f.row_header, "XCR1", 4);
    check(false); // count must match xenos_count
    f.row_header[1] = 1;
    f.rows.fetch[2] = 1u << 16;
    check(false);
    f.rows.fetch[2] = 1u << 15;
    check(true);
    h.xenos_offset -= 4;
    check(false);
    h.xenos_offset += 4;
    f.ps.flags = k_shader_pack_xenos_zero_alpha | (3u << 16);
    check(true);
    f.ps.flags = k_shader_pack_xenos_zero_alpha | (4u << 16);
    check(false);
    f.ps.flags = k_shader_pack_xenos_zero_alpha;
    check(false);
    f.ps.flags = k_shader_pack_xenos_snapshot_alpha | (3u << 16);
    check(false);
    f.ps.hash_hi = 0xd055afeau;
    f.ps.hash_lo = 0x7d4f0f8cu;
    check(true);
    f.ps.flags |= k_shader_pack_xenos_kills;
    check(false);
    f.ps.hash_hi = f.ps.hash_lo = 0;
    f.ps.flags = 0;
    memcpy(f.extension, "OPA1", 4);
    f.extension[1] = 1;
    f.extension[2] = 3;
    check(true, 3);
    f.ps.stage = k_shader_pack_stage_vertex;
    check(false);
    f.ps.stage = k_shader_pack_stage_pixel;
    f.ps.model = k_shader_pack_xenos_vertex;
    check(false);
    f.ps.model = k_shader_pack_xenos_fragment;
    f.ps.color_outputs = 2;
    check(false);
    f.ps.color_outputs = 1;
    f.ps.flags = k_shader_pack_xenos_kills;
    check(false);
    f.ps.flags = 0;
    f.extension[2] = SHADER_PACK_NOT_FOUND;
    check(true);
    f.extension[2] = 4;
    check(false);
    f.extension[2] = 2;
    check(false);
    f.extension[1] = 0xffffffffu;
    check(false);
    f.header.module_format = SHADER_PACK_MODULE_FORMAT_DXBC;
    check(true);

    // Older packs have no particle variant. New ones must identify the
    // correct compute program and a separate module after the helpers.
    f.header.module_format = SHADER_PACK_MODULE_FORMAT_DXIL;
    f.extension[1] = 1;
    f.extension[2] = SHADER_PACK_NOT_FOUND;
    h.element_count = f.ps.element_count = xe_particle_layout::fields;
    h.element_offset = offsetof(fixture, elements);
    f.ps.stage = k_shader_pack_stage_vertex;
    f.ps.model = k_shader_pack_xenos_compute;
    f.ps.hash_hi = uint32_t(xe_particle_layout::update_hash >> 32);
    f.ps.hash_lo = uint32_t(xe_particle_layout::update_hash);
    f.ps.flags = k_shader_pack_xenos_memexport | k_shader_pack_xenos_bounded_fetch;
    check(true);
    f.ps.flags |= k_shader_pack_xenos_particle_layout_v1 | (3u << 16);
    check(true);
    f.ps.flags ^= 1u << 16;
    check(false);
    f.ps.flags ^= 1u << 16;
    ++f.ps.hash_lo;
    check(false);
    --f.ps.hash_lo;
    h.def_count = f.ps.def_count = 1;
    h.def_offset = offsetof(fixture, literal);
    f.literal.reg = 160;
    check(false);
    f.literal.reg = 161;
    check(true);

    f.ps.model = k_shader_pack_xenos_vertex;
    f.ps.flags = k_shader_pack_xenos_mesh_layout_v1 | (3u << 16);
    check(false);
    f.ps.hash_hi = 0xa718e939;
    f.ps.hash_lo = 0x3e8cc4fd;
    check(false); // wrong element count
    f.ps.element_count = 3;
    check(true);
    f.ps.flags |= k_shader_pack_xenos_mesh_layout_no_clip;
    check(false); // the old host would pick the clip-free module even for user clip planes
    f.ps.flags &= ~k_shader_pack_xenos_mesh_layout_v1;
    check(true);
    f.ps.flags |= k_shader_pack_xenos_zero_alpha;
    check(false); // pixel capability on a vertex module
    f.ps.flags &= ~k_shader_pack_xenos_zero_alpha;
    f.ps.flags |= k_shader_pack_xenos_memexport;
    check(false);
    f.ps.flags = k_shader_pack_xenos_mesh_layout_v1 | (4u << 16);
    check(false);

    for (const auto *layout : {&xe_mesh_layout::foliage, &xe_mesh_layout::foliage_lit,
            &xe_mesh_layout::decorator, &xe_mesh_layout::decorator_lit, &xe_mesh_layout::rigid,
            &xe_mesh_layout::rigid_lit, &xe_mesh_layout::skinned, &xe_mesh_layout::skinned_lit,
            &xe_mesh_layout::rigid_depth, &xe_mesh_layout::skinned_depth}) {
        xe_vertex_fetch mesh = {};
        memcpy(mesh.element, layout->elements, layout->count * sizeof(mesh.element[0]));
        for (uint32_t s = 0; s < 2; ++s) mesh.stream[s].stride_endian = layout->stride[s];
        assert(layout->matches(mesh));
        for (uint32_t i = 0; i < layout->count; ++i) {
            auto &el = mesh.element[i];
            assert(el.stream < 2 && el.offset_bytes < layout->stride[el.stream]);
            for (auto field : {&el.stream, &el.offset_bytes, &el.format, &el.flags, &mesh.stream[el.stream].stride_endian}) {
                ++*field;
                assert(!layout->matches(mesh));
                --*field;
            }
            mesh.stream[el.stream].size_bytes = 3;
            assert(layout->matches(mesh)); // the shader retains the actual fetch bounds
        }
    }

    xe_vertex_fetch fetch = {};
    float constants[256 * 4] = {};
    using namespace xe_particle_layout;
    memcpy(fetch.element, elements, sizeof(elements));
    for (unsigned i = 0; i < 2; ++i) fetch.stream[i].stride_endian = stride_endian[i];
    for (unsigned i = 0; i < fields; ++i) memcpy(constants + (160 + 2 * i) * 4 + 2, &formats[i], 4);
    assert(matches(fetch, constants) && !matches(fetch, nullptr));
    for (unsigned i = 0; i < fields; ++i) {
        auto &e = fetch.element[i];
        for (auto ptr : {&e.stream, &e.offset_bytes, &e.format, &e.flags}) {
            ++*ptr;
            assert(!matches(fetch, constants));
            --*ptr;
        }
        const auto c = (160 + 2 * i) * 4;
        constants[c] = constants[c + 1] = constants[c + 3] = 1.0f;
        assert(matches(fetch, constants));
        constants[c + 2] = 0.0f;
        assert(!matches(fetch, constants));
        memcpy(constants + c + 2, &formats[i], 4);
    }
    for (unsigned i = 0; i < 2; ++i) {
        fetch.stream[i].size_bytes = 17;
        fetch.stream[i].address_lo = 28;
        assert(matches(fetch, constants));
        fetch.stream[i].stride_endian ^= 0x10000;
        assert(!matches(fetch, constants));
        fetch.stream[i].stride_endian ^= 0x10000;
    }
}
