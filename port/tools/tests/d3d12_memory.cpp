// Run from dxil_opaque.py. No Windows SDK, game files or GPU required.
#include <assert.h>
#include <stdint.h>
#include "../../sdk/d3d/d3d12_memory.h"

int main()
{
    const uint32_t mib = 1u << 20;
    using namespace d3d12_pages;
    assert(!slots(0, unit) && !slots(UINT64_MAX, unit) && !slots(1, 4096));
    assert(slots(1, unit) == 1 && slots(unit + 4, unit) == 2);
    assert(slots(mib, unit) == 16 && slots(mib + 1, unit) == 17);
    assert(slots(2 * mib, unit) == 32 && !slots(2 * mib + 1, unit));
    assert(!find(0, 0) && !find(0, 33) && !find(UINT64_MAX, 1));
    assert(!find(0x5555555555555555ull, 2));
    for (uint32_t count = 1; count <= max_slots; ++count) {
        for (uint32_t pos = 0; pos + count <= 64; ++pos) {
            const uint64_t expected = ((1ull << count) - 1) << pos;
            assert(find(~expected, count) == expected);
            assert(!find(~expected, count + 1));
        }
    }
    uint64_t live = 0;
    for (uint32_t i = 0; i < 64; ++i) {
        const uint64_t mask = find(live, 1);
        assert(mask != 0 && !(live & mask));
        live |= mask;
    }
    assert(live == UINT64_MAX && find(live & ~(7ull << 61), 3) == (7ull << 61));
    s_d3d12_memory_budget memory = {};
    assert(memory.pool_limit() == 16 * mib && !memory.fits_rings(1, 1));
    assert(d3d12_pool_cost(256) == 65536 && d3d12_pool_cost(65536) == 65536);
    assert(d3d12_pool_cost(65537) == 131072 && d3d12_pool_cost(4 * mib) == 4 * mib);

    memory.sample(512 * mib, 0);
    assert(memory.pool_limit() == 16 * mib);
    assert(memory.fits_rings(32 * mib, 2));
    assert(!memory.fits_rings(32 * mib + 1, 2));
    assert(!memory.fits_rings(0, 2) && !memory.fits_rings(32 * mib, 0));
    assert(!memory.fits_rings(2048u * mib, 2));

    memory.sample(1000 * mib, 700 * mib);
    assert(memory.fits_rings(50 * mib, 2));
    assert(!memory.fits_rings(50 * mib + 1, 2));
    memory.sample(1000 * mib, 900 * mib - 1);
    assert(!memory.pressure);
    memory.sample(1000 * mib, 900 * mib);
    assert(memory.pressure && !memory.pool_limit());
    memory.sample(1000 * mib, 800 * mib + 1);
    assert(memory.pressure && !memory.pool_limit());
    memory.sample(0, 0); // Query temporarily unavailable under pressure.
    assert(memory.pressure && !memory.pool_limit());
    memory.sample(1000 * mib, 800 * mib);
    assert(!memory.pressure && memory.pool_limit() && !memory.fits_rings(1, 1));

    memory.sample(4096ull * mib, 5120ull * mib);
    assert(!memory.pool_limit() && !memory.fits_rings(1, 1));
    memory.sample(4096ull * mib, 2048ull * mib);
    assert(memory.pool_limit() == 64 * mib && memory.fits_rings(128 * mib, 3));
}
