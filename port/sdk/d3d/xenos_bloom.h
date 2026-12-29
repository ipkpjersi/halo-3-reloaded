#ifndef PORT_D3D_XENOS_BLOOM_H
#define PORT_D3D_XENOS_BLOOM_H

#include "vulkan_device.h"
#include "gpu_crt.h"
#include "xenos_vertex.h"

// In the PC g_surface_group_descriptions each of aux_small (30), aux_tiny (34)
// and aux_mini (38) has four consecutive layouts. The half-size layout alone
// misses ordinary single-player views. Both backends still require the exact
// fullscreen rectangle, its shader pair and an unused destination.
static inline bool xe_bloom_target(uint32_t target)
{
    return target >= 30 && target <= 41;
}

// The first two bloom reductions also fill aux_star (26, four layouts).
// Vulkan has verified the HDR and LDR block reductions here. The caller
// still checks the paired vertex shader, module identity and full coverage.
static inline bool xe_bloom_overwrite_target(uint32_t target, bool dx12, uint64_t pixel)
{
    if (target < 26 || target > 29) return xe_bloom_target(target);
    return dx12 || pixel == 0x83ec0290ab022a49ull || pixel == 0xa945c48bb5adbdebull;
}

// Only a DrawVerticesUP rectangle matching draw_fullscreen_quad can replace
// every pixel. Check the viewport and pixel centres even on split-screen targets.
static inline bool xe_bloom_fullscreen(const s_port_vk_draw &draw, const s_port_vk_stream &v,
                                       const s_xenos_d3d_vertex_element *e, uint32_t width, uint32_t height,
                                       uint32_t write_mask = 15)
{
    if (!width || !height) return false;
    const auto &rs = draw.state;
    if (rs.color_write_enable[0] != write_mask || rs.blend_control[0] != 0x10001 || rs.alpha_test_enable ||
        rs.scissor_test_enable || rs.z_enable || rs.stencil_enable || rs.cull_mode || draw.clip_plane_enable ||
        (rs.fill_mode != 0 && rs.fill_mode != 2) || draw.viewport[0] != 0 || draw.viewport[1] != 0 ||
        draw.viewport[2] != float(width) || draw.viewport[3] != float(height) ||
        draw.pixel_center_offset != 0.5f || draw.fragment_offset[0] || draw.fragment_offset[1])
        return false;
    if (!v.data || v.key || v.big_endian || v.stride != 20 || v.offset || v.size != 60 ||
        !e || e[0].stream || e[0].offset || e[0].type != k_xenos_decltype_float2 ||
        e[0].usage != k_xenos_declusage_position || e[0].usage_index || e[0].method)
        return false;
    float pos[3][2];
    for (unsigned i = 0; i < 3; ++i)
        memcpy(pos[i], static_cast<const uint8_t *>(v.data) + v.stride * i, sizeof(pos[i]));
    const float x = float(-1.0 / width), y = float(1.0 / height);
    if (pos[0][0] != -1.f + x || pos[0][1] !=  1.f + y ||
        pos[1][0] !=  1.f + x || pos[1][1] !=  1.f + y ||
        pos[2][0] != -1.f + x || pos[2][1] != -1.f + y)
        return false;
    return true;
}

// draw_tesselated_quad uses 100 adjacent rectangles. With the half-pixel
// viewport offset the top and left edges are inclusive at pixel centres.
// Check all positions, including the shared edges. Whole-pixel cells at
// these sizes also leave room for the GS corner to snap to the same edge.
static inline bool xe_displacement_fullscreen(const s_port_vk_draw &draw, const s_port_vk_stream &v,
                                             const s_xenos_d3d_vertex_element *e, uint32_t width, uint32_t height)
{
    const auto &rs = draw.state;
    if (!width || !height || width > 4096 || height > 4096 || width % 10 || height % 10 ||
        rs.color_write_enable[0] != 7 || rs.blend_control[0] != 0x10001 || rs.alpha_test_enable ||
        rs.z_enable || rs.stencil_enable || rs.cull_mode || draw.clip_plane_enable ||
        (rs.fill_mode != 0 && rs.fill_mode != 2) || draw.viewport[0] != 0 || draw.viewport[1] != 0 ||
        draw.viewport[2] != float(width) || draw.viewport[3] != float(height) ||
        draw.pixel_center_offset != 0.5f || draw.fragment_offset[0] || draw.fragment_offset[1])
        return false;
    if (rs.scissor_test_enable && (draw.scissor[0] != 0 || draw.scissor[1] != 0 ||
                                  draw.scissor[2] != int32_t(width) || draw.scissor[3] != int32_t(height)))
        return false;
    if (!v.data || v.key || v.big_endian || v.stride != 20 || v.offset || v.size != 6000 ||
        !e || e[0].stream || e[0].offset || e[0].type != k_xenos_decltype_float2 ||
        e[0].usage != k_xenos_declusage_position || e[0].usage_index || e[0].method)
        return false;
    for (unsigned i = 0; i < 300; ++i) {
        float p[2];
        memcpy(p, static_cast<const uint8_t *>(v.data) + i * 20, sizeof(p));
        const float u = float(i / 3 % 10 + (i % 3 == 1)) * 0.1f;
        const float w = float(i / 30 + (i % 3 == 2)) * 0.1f;
        if (p[0] != u * 2.0f - 1.0f || p[1] != 1.0f - w * 2.0f)
            return false;
    }
    return true;
}

#endif
