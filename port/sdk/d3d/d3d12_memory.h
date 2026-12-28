#ifndef PORT_D3D_D3D12_MEMORY_H
#define PORT_D3D_D3D12_MEMORY_H

// One bit per 64 KiB placement unit in a 4 MiB heap. Allow two full 1K
// BC3/BC5 mip chains to share a page. Larger textures stay committed.
namespace d3d12_pages {
constexpr uint32_t unit = 65536u, bytes = 64u * unit;
constexpr uint32_t max_slots = 32;

inline uint32_t slots(uint64_t size, uint64_t alignment)
{
    if (!size || size > max_slots * unit || alignment != unit) return 0;
    return (uint32_t)((size + unit - 1) / unit);
}

inline uint64_t find(uint64_t occupied, uint32_t count)
{
    if (!count || count > max_slots) return 0;
    uint64_t possible = ~occupied;
    for (uint32_t i = 1; i < count && possible; ++i)
        possible &= ~occupied >> i;
    return possible ? ((1ull << count) - 1) << __builtin_ctzll(possible) : 0;
}
}

// Local-segment budget supplied by DXGI. No explicit eviction of live resources.
// Protect the working set by shedding retired buffers before competing with it.
struct s_d3d12_memory_budget {
    uint64_t budget, usage;
    bool pressure;

    void sample(uint64_t total, uint64_t used)
    {
        budget = total;
        usage = used;
        // Hysteresis avoids churning the pool when the desktop changes the allowance.
        if (budget && usage >= budget - budget / 10u)
            pressure = true;
        else if (budget && usage <= budget - budget / 5u)
            pressure = false;
    }

    uint32_t pool_limit() const
    {
        if (pressure) return 0;
        if (!budget) return 16u << 20;
        const uint64_t limit = budget / 32u;
        return limit < (64u << 20) ? (uint32_t)limit : 64u << 20;
    }

    bool fits_rings(uint32_t bytes, uint32_t frames) const
    {
        // Reserve room for all frame slots, the game textures and the driver's allocations.
        const uint64_t all = (uint64_t)bytes * frames;
        const uint64_t limit = budget - budget / 5u;
        return !pressure && frames && bytes && all <= budget / 8u && usage <= limit && all <= limit - usage;
    }
};

// Account for the minimum placement footprint of a committed buffer, including sub-64 KiB allocations.
static inline uint32_t d3d12_pool_cost(uint32_t bytes)
{
    return (bytes + 65535u) & ~65535u;
}

#endif
