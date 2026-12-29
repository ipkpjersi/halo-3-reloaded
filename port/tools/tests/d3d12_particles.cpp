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
    assert(b.refresh(512).first == 0 && b.refresh(512).end == 512);
    b.writes[b.count++] = a.write;
    assert(b.refresh(512).first == 128 && b.refresh(512).end == 256);
    assert(!b.independent(a));
    assert(!b.independent({{252, 272}, {272, 288}})); // reads an earlier write
    assert(!b.independent({{264, 280}, {200, 216}})); // writes an earlier write
    assert(b.independent({{256, 400}, {256, 384}}));  // earlier reads use the snapshot
    assert(b.independent({{0, 128}, {0, 128}}));
    assert(!b.independent({{0, 136}, {0, 128}}));     // fetch spills into next row
    b.writes[b.count++] = {384, 512};
    assert(b.refresh(512).first == 128 && b.refresh(512).end == 512);
    assert(b.refresh(384).first == 0 && b.refresh(384).end == 384);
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

    // Compare arbitrary row orders and overlaps with a fresh snapshot for
    // each dispatch, including reads outside the last dependency's extent.
    unsigned char pool[512] = {}, snapshot[512] = {};
    b.count = 0;
    uint32_t seed = 43;
    auto next = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
    for (int n = 0; n < 20000; ++n) {
        const uint32_t r = next() % 480, w = next() % 480;
        const access row_access = {{r, r + 1 + next() % 32}, {w, w + 1 + next() % 32}};
        if (!b.independent(row_access)) {
            const auto dirty = b.refresh(512);
            for (uint32_t i = dirty.first; i < dirty.end; ++i) snapshot[i] = pool[i];
            b.count = 0;
        }
        for (uint32_t i = r; i < row_access.read.end; ++i) assert(pool[i] == snapshot[i]);
        for (uint32_t i = w; i < row_access.write.end; ++i) ++pool[i];
        b.writes[b.count++] = row_access.write;
    }
}
