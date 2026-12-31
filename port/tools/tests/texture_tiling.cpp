// Compare tiled conversion with the same blocks in linear order.
// clang++ -std=c++17 -O2 -DHALO3_64BIT port/tools/tests/texture_tiling.cpp port/data/texture_convert.cpp
#include "../../data/texture_convert.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(bool ok)
{
    if (!ok) std::abort();
}

static void compare(uint32_t format, uint32_t width, uint32_t levels)
{
    const s_xenos_texture_desc linear = {format, k_xenos_dimension_2d, width, 67, 1, levels, levels > 1};
    s_xenos_texture_desc tiled = linear;
    tiled.d3d_format |= 1u << 8;
    s_xenos_texture_layout a, b;
    s_pc_texture_info info;
    uint32_t na, nb, ma, mb;
    check(xenos_texture_get_layout(&linear, &a));
    check(xenos_texture_get_layout(&tiled, &b));
    check(xenos_texture_get_source_extent(&linear, &na, &ma));
    check(xenos_texture_get_source_extent(&tiled, &nb, &mb));
    check(xenos_texture_get_pc_info(&linear, &info));
    std::vector<uint8_t> src(na + ma), tiles(nb + mb), expected(info.total_size), actual(info.total_size + 2, 0xa5);
    const uint32_t bytes = a.bytes_per_block;
    uint32_t log_bytes = 0;
    while ((1u << log_bytes) < bytes) ++log_bytes;
    uint32_t seed = 1;
    for (uint32_t level = 0; level < levels; ++level) {
        const auto &la = a.levels[level], &lb = b.levels[level];
        for (uint32_t y = 0; y * a.block_height < info.level[level].height; ++y) {
            for (uint32_t x = 0; x * a.block_width < info.level[level].width; ++x) {
                const uint32_t off_a = (level ? na : 0) + la.offset + (y + la.packed_y_blocks) * la.row_pitch_bytes +
                                       (x + la.packed_x_blocks) * bytes;
                const uint32_t off_b = (level ? nb : 0) + lb.offset + xenos_tiled_offset_2d(
                    x + lb.packed_x_blocks, y + lb.packed_y_blocks, lb.row_pitch_bytes / bytes, log_bytes);
                for (uint32_t i = 0; i < bytes; ++i) {
                    seed = seed * 1664525u + 1013904223u;
                    tiles.at(off_b + i) = src.at(off_a + i) = seed >> 24;
                }
            }
        }
    }
    const auto size = expected.size();
    check(xenos_texture_convert(&linear, src.data(), na, src.data() + na, ma, expected.data(), size, &info));
    auto convert = [&](size_t base, size_t mip, size_t out) {
        return xenos_texture_convert(&tiled, tiles.data(), base, tiles.data() + nb, mip, actual.data() + 1, out, &info);
    };
    check(convert(nb, mb, size));
    check(std::equal(expected.begin(), expected.end(), actual.begin() + 1));
    check(!convert(nb - 1, mb, size));
    if (mb) check(!convert(nb, mb - 1, size));
    check(!convert(nb, mb, size - 1));
    check(actual.front() == 0xa5 && actual.back() == 0xa5);
}

int main()
{
    constexpr uint32_t bias_xy = (2u << 9) | (2u << 11);
    for (uint32_t format : {2u, 3u, 4u, 6u, 15u, 18u, 20u, 49u, 49u | bias_xy, 60u, 60u | bias_xy})
        for (uint32_t endian = 0; endian < 4; ++endian) {
            for (uint32_t width : {16u, 32u, 65u, 127u})
                compare(format | (endian << 6), width, 1);
            compare(format | (endian << 6), 128, 7);
        }
    std::puts("Texture tiling, byte order, clipped blocks, packed mips and bounds passed");
}
