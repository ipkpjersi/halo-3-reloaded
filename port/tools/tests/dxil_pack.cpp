// Run from dxil_opaque.py. Exercise the real pack reader without game data or compressed modules.
#include "../../sdk/runtime/port_abi.h"
#include "../../shaders/shader_pack.cpp"
#include <assert.h>

// Reading the table must never decompress shader bytecode.
extern "C" int PORT_MS_ABI z_inflateInit2_(z_streamp, int, const char *, int) { abort(); }
extern "C" int PORT_MS_ABI z_inflate(z_streamp, int) { abort(); }
extern "C" int PORT_MS_ABI z_inflateEnd(z_streamp) { abort(); }

int main()
{
    struct fixture {
        s_shader_pack_file_header_v4 header;
        uint32_t extension[3];
        s_shader_pack_file_module modules[4];
        s_shader_pack_file_xenos ps;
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
            assert(shader_pack_opaque_pixel_module(&pack, 0) == expected);
            assert(shader_pack_opaque_pixel_module(&pack, 1) == 1);
            assert(shader_pack_opaque_pixel_module(&pack, SHADER_PACK_NOT_FOUND) == SHADER_PACK_NOT_FOUND);
        }
    };
    check(true); // no extension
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
}
