#pragma once

#include <stdint.h>

struct s_gpu_backend;
extern "C" void d3d12_gpu_dispatch_particles(s_gpu_backend *gpu);

// The particle update kernel reads from a separate, immutable snapshot. A new
// row must see all earlier writes it reads and cannot race an earlier writer.
// Earlier reads never conflict with a later write to the original buffer.
namespace dx12_particles {
struct span {
    uint32_t first, end;

    bool overlaps(span other) const { return first < other.end && other.first < end; }
};

struct access {
    span read, write;

    // Collapse the fields within one row conservatively, including the extra
    // dwords a vertex fetch can read across a row boundary.
    static access from_ranges(const uint32_t (*ranges)[4], uint32_t count, uint32_t size)
    {
        access result = {};
        if (!ranges || count > 64) return {};
        for (uint32_t i = 0; i < count; ++i) {
            const auto &r = ranges[i];
            if (r[0] || r[1] >= r[2] || r[2] > size || r[3] > 1) return {};
            span &s = r[3] ? result.write : result.read;
            if (!s.end || r[1] < s.first) s.first = r[1];
            if (r[2] > s.end) s.end = r[2];
        }
        return result;
    }

    bool valid() const { return read.end && write.end; }
};

struct batch {
    span writes[256];
    uint32_t count;

    // The last refresh made the whole snapshot current. Between refreshes
    // only these writes can have made it stale. Include any gaps so one
    // CopyBufferRegion restores the invariant for arbitrary later reads.
    span refresh(uint32_t size) const
    {
        if (!count || count > sizeof(writes) / sizeof(writes[0])) return {0, size};
        span dirty = {size, 0};
        for (uint32_t i = 0; i < count; ++i) {
            if (writes[i].first >= writes[i].end || writes[i].end > size) return {0, size};
            if (writes[i].first < dirty.first) dirty.first = writes[i].first;
            if (writes[i].end > dirty.end) dirty.end = writes[i].end;
        }
        return dirty;
    }

    bool independent(access next) const
    {
        if (!next.valid() || count >= sizeof(writes) / sizeof(writes[0])) return false;
        for (uint32_t i = 0; i < count; ++i)
            if (writes[i].overlaps(next.read) || writes[i].overlaps(next.write))
                return false;
        return true;
    }
};
} // namespace dx12_particles
