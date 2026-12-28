// Run from dxil_opaque.py. No Windows SDK, game files or GPU required.
#include <assert.h>
#include <stdint.h>
#include "../../sdk/d3d/d3d12_memory.h"

int main()
{
    const uint32_t mib = 1u << 20;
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
