#ifndef PORT_D3D_DECORATOR_STRIPS_H
#define PORT_D3D_DECORATOR_STRIPS_H

#include <stdint.h>

// The decorator vertex programs split the input ID into the instance number
// and a vertex within that instance's mesh variant. Keep the ID in the same
// instance and compare the complete vertex in every variant. The stream of
// triangles, including all degenerate joins and their winding, stays intact.
namespace decorator_strips {
constexpr uint32_t max_width = 256;
constexpr uint32_t max_vertices = 65536;

inline bool known_shader(uint32_t lo, uint32_t hi)
{
    switch (uint64_t(hi) << 32 | lo) {
    case 0x027bac9f3f978755ull: // shaded
    case 0x097b63b4b6cd8595ull: // sun
    case 0x10429241c4c2f4c0ull: // default
    case 0x58e22649264df015ull: // no wind
    case 0x78421b06fea83acaull: // static
    case 0xd5875c92e6235b52ull: // wavy
        return true;
    default:
        return false;
    }
}

struct pattern {
    uint32_t index[max_width];
    uint32_t repeats;

    bool build(const uint8_t *mesh, uint32_t bytes, uint32_t stride, uint32_t width)
    {
        repeats = 0;
        if (!mesh || stride != 16 || width < 3 || width > max_width ||
            !bytes || bytes % (width * stride) || bytes / (width * stride) > 256)
            return false;
        for (uint32_t i = 0; i < width; ++i) {
            index[i] = i;
            // Limit comparisons to the recent vertices a post-transform cache can reuse.
            const uint32_t first = i > 16 ? i - 16 : 0;
            for (uint32_t j = first; j < i; ++j) {
                if (index[j] != j)
                    continue;
                uint32_t base = 0;
                while (base < bytes && !__builtin_memcmp(mesh + base + i * stride, mesh + base + j * stride, 16))
                    base += width * stride;
                if (base == bytes) {
                    index[i] = j;
                    ++repeats;
                    break;
                }
            }
        }
        return repeats != 0;
    }

    void write(uint32_t *out, uint32_t width, uint32_t count) const
    {
        for (uint32_t base = 0; base < count; base += width)
            for (uint32_t i = 0; i < width; ++i)
                out[base + i] = base + index[i];
    }
};
}

#endif
