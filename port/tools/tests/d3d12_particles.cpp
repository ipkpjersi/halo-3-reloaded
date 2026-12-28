// Standalone CPU test for the DX12 particle snapshot dependency checks.
#include "../../sdk/d3d/d3d12_particles.h"
#include <cassert>

int main()
{
    using dx12_particles::access;
    using dx12_particles::batch;
    const uint32_t row[][4] = {{0, 128, 264, 0}, {0, 240, 256, 1}, {0, 128, 232, 1}};
    const auto a = access::from_ranges(row, 3, 512);
    assert(a.valid() && a.write.first == 128 && a.write.end == 256);
    assert(a.read.first == 128 && a.read.end == 264);
    batch b = {};
    b.writes[b.count++] = a.write;
    assert(!b.independent(a));
    assert(!b.independent({{252, 272}, {272, 288}})); // reads an earlier write
    assert(!b.independent({{264, 280}, {200, 216}})); // writes an earlier write
    assert(b.independent({{256, 400}, {256, 384}}));  // earlier reads use the snapshot
    assert(b.independent({{0, 128}, {0, 128}}));
    assert(!b.independent({{0, 136}, {0, 128}}));     // fetch spills into next row
    b.writes[b.count++] = {384, 512};
    assert(!b.independent(a));                         // check every earlier row
    assert(b.independent({{256, 384}, {256, 384}}));

    assert(!access::from_ranges(nullptr, 0, 512).valid());
    assert(!access::from_ranges(row, 1, 512).valid());
    assert(!access::from_ranges(row, 3, 256).valid());
    assert(!access::from_ranges(row, 65, 512).valid());
    uint32_t invalid[][4] = {{0, 0, 64, 0}, {1, 0, 64, 1}};
    assert(!access::from_ranges(invalid, 2, 512).valid());
    invalid[1][0] = 0;
    invalid[1][1] = 64;
    assert(!access::from_ranges(invalid, 2, 512).valid());
    b.count = sizeof(b.writes) / sizeof(b.writes[0]);
    assert(!b.independent({{256, 384}, {256, 384}}));
}
