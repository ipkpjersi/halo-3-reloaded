// Standalone CPU checks for model strip boundaries and DX11 read snapshots.
#include "../../sdk/d3d/particle_strips.h"
#include "../../sdk/d3d/particle_snapshot.h"
#include <cassert>

static void check_strips(uint32_t width)
{
    using namespace particle_strips;
    uint32_t indices[(1024 + 1) * max_strips];
    const uint32_t end = index_count(max_strips * width, width);
    indices[end] = 7;
    fill(indices, width);
    assert(indices[end] == 7);
    const uint32_t base = 8191 * width;
    for (uint32_t n = 2; n <= max_strips; ++n) {
        assert(valid(base, n * width, width));
        uint32_t strip = 0, vertex = 0, triangles = 0;
        for (uint32_t i = 0; i < index_count(n * width, width); ++i) {
            if (indices[i] == UINT32_MAX) {
                assert(vertex == width);
                ++strip;
                vertex = 0;
            } else {
                assert(base + indices[i] == base + strip * width + vertex);
                if (vertex >= 2) ++triangles;
                ++vertex;
            }
        }
        assert(vertex == width && strip + 1 == n && triangles == n * (width - 2));
    }
}

int main()
{
    check_strips(3);
    check_strips(4);
    check_strips(85); // Assembly model, odd length, including the two short rows
    check_strips(1024);
    using particle_strips::valid;
    assert(!valid(0, 0, 0) && !valid(0, 4, 2) && !valid(0, 85, 85));
    assert(!valid(0, 85 * 17, 85) && !valid(0, 171, 85) && !valid(0, 2050, 1025));
    assert(!valid(UINT32_MAX, 170, 85));

    uint32_t ranges[][4] = {{0, 60, 66, 0}, {0, 0, 64, 1}, {0, 32, 40, 0}};
    uint32_t begin = 0, end = 1024;
    assert(particle_snapshot_range(ranges, 3, 0, begin, end));
    assert(begin == 128 && end == 264); // include all reads and the trailing fetch
    begin = 0;
    end = 256;
    assert(!particle_snapshot_range(ranges, 3, 0, begin, end));
    assert(!particle_snapshot_range(ranges + 1, 1, 0, begin, end));
    assert(!particle_snapshot_range(ranges, 0, 0, begin, end));
    ranges[0][2] = 64;
    ranges[2][0] = 1;
    assert(!particle_snapshot_range(ranges, 3, 0, begin, end));
    assert(begin == 0 && end == 256);
}
