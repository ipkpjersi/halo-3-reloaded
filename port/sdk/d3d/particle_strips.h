#pragma once

#if __has_include(<stdint.h>)
#include <stdint.h>
#else
// The macOS guest compiler disables the standard headers for Xbox SDK units.
typedef __UINT32_TYPE__ uint32_t;
#endif

namespace particle_strips {
// Private unindexed draw packet. Keep the vertex range intact through both
// command recorders. The otherwise unused base vertex holds the strip length.
constexpr uint32_t packet = 0x10000;
constexpr uint32_t max_strips = 16;

inline bool valid(uint32_t start, uint32_t count, uint32_t width)
{
    return width >= 3 && width <= 1024 && count >= width * 2 && count <= width * max_strips &&
           count % width == 0 && start <= 0x7fffffffu - count;
}

inline uint32_t index_count(uint32_t vertices, uint32_t width)
{
    return vertices + vertices / width - 1;
}

// A prefix covers any partial row. Restart resets winding even for odd
// strip lengths and never rasterizes a triangle between two particles.
inline void fill(uint32_t *out, uint32_t width)
{
    uint32_t vertex = 0;
    for (uint32_t strip = 0; strip < max_strips; ++strip) {
        if (strip) *out++ = 0xffffffffu;
        for (uint32_t i = 0; i < width; ++i)
            *out++ = vertex++;
    }
}
} // namespace particle_strips
