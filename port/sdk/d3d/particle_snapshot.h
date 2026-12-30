#pragma once

#include <stdint.h>

// DX11 receives [export slot, first word, end word, write] for one dispatch.
// Keep a single copy with the original byte offsets. Missing or inconsistent
// fetch bounds always leave the caller's full stream range untouched.
inline bool particle_snapshot_range(const uint32_t (*ranges)[4], uint32_t count, uint32_t slot,
                                    uint32_t &begin, uint32_t &end)
{
    uint32_t first = end, last = begin;
    for (uint32_t i = 0; i < count; ++i) {
        const auto &r = ranges[i];
        if (r[0] != slot || r[3] > 1) return false;
        if (r[3]) continue;
        if (r[1] >= r[2] || r[1] < begin / 4u || r[2] > end / 4u) return false;
        if (r[1] * 4u < first) first = r[1] * 4u;
        if (r[2] * 4u > last) last = r[2] * 4u;
    }
    if (first >= last) return false;
    begin = first;
    end = last;
    return true;
}
