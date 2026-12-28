#pragma once

// Optional extra timestamp range in the same retired heap as the pass pairs.
// Each alias contributes markers on either side of the transition flush and
// after CopyBufferRegion. The last two markers bracket the final state flush.
namespace dx12_timing {
enum { query_base = 2 + 2 * PORT_PROFILE_PASSES,
       query_limit = (3 * XE_D3D12_MEMEXPORT_BUFFERS + 2) * PORT_PROFILE_PASSES };
struct job {
    uint32_t start, copies;
    uint64_t bytes;
    bool fallback;
};
struct trace {
    uint32_t count;
    job jobs[PORT_PROFILE_PASSES];
    bool by_shader;
    uint32_t digests[PORT_PROFILE_PASSES][4];
};
struct costs {
    uint64_t setup, to_copy, copy, ready, run, bytes;
    uint32_t calls, copies;
};

inline bool accumulate(costs &c, const job &j, const uint64_t *times, uint32_t count,
                       uint64_t first, uint64_t last)
{
    if (j.copies > XE_D3D12_MEMEXPORT_BUFFERS || j.start > count ||
        count - j.start < j.copies * 3 + 2 || first > last) return false;
    const uint64_t *t = times + j.start;
    uint64_t previous = first;
    for (uint32_t i = 0; i < j.copies * 3 + 2; ++i) {
        if (t[i] < previous || t[i] > last) return false;
        previous = t[i];
    }
    previous = first;
    for (uint32_t i = 0; i < j.copies; ++i, t += 3) {
        c.setup += t[0] - previous;
        c.to_copy += t[1] - t[0];
        c.copy += t[2] - t[1];
        previous = t[2];
    }
    c.setup += t[0] - previous;
    c.ready += t[1] - t[0];
    c.run += last - t[1];
    c.bytes += j.bytes;
    c.copies += j.copies;
    ++c.calls;
    return true;
}

// Replace the selected 1x1x1 dispatch spans with non-overlapping totals.
// Round once per category. Width, height and format on these diagnostic
// rows carry job count, copy count and mean bytes per copy respectively.
inline bool summarize(port_profile_pass *passes, uint32_t &n, const trace &detail,
                      const uint64_t *stamps, double tick_us)
{
    static const char *const labels[3][5] = {
        {"plain_setup", "plain_to_copy", "plain_copy", "plain_ready", "plain_run"},
        {"range_setup", "range_to_copy", "range_copy", "range_ready", "range_run"},
        {"fallback_setup", "fallback_to_copy", "fallback_copy", "fallback_ready", "fallback_run"}
    };
    // Use a bounded per-submission table, with no allocation on the render thread.
    // Ordinary dispatch timing keeps its original three categories and format.
    struct bucket { uint32_t id[4]; costs totals[3]; };
    bucket modules[16] = {};
    uint32_t module_count = detail.by_shader ? 0u : 1u;
    uint32_t kept = 0, used = 0;
    if (detail.count > query_limit || n > PORT_PROFILE_PASSES) return false;
    for (uint32_t i = 0; i < n; ++i) {
        const port_profile_pass &p = passes[i];
        if (p.width != 1 || p.height != 1 || p.format != 1 || !p.kind || strcmp(p.kind, "dispatch")) {
            passes[kept++] = p;
            continue;
        }
        const job &j = detail.jobs[i];
        uint32_t slot = 0;
        if (detail.by_shader) {
            const auto &id = detail.digests[i];
            if (!(id[0] | id[1] | id[2] | id[3])) return false;
            while (slot < module_count && memcmp(modules[slot].id, id, sizeof(id))) ++slot;
            if (slot == module_count) {
                if (module_count == sizeof(modules)/sizeof(modules[0])) return false;
                memcpy(modules[module_count++].id, id, sizeof(id));
            }
        }
        costs &c = modules[slot].totals[j.fallback ? 2 : j.copies ? 1 : 0];
        if (used != j.start || !accumulate(c, j, stamps + query_base, detail.count,
                                          stamps[2 + 2 * i], stamps[3 + 2 * i])) return false;
        used += 3 * j.copies + 2;
    }
    if (used != detail.count) return false;
    for (uint32_t block = 0; block < module_count * 3; ++block) {
        const uint32_t i = block % 3;
        const bucket &module = modules[block / 3];
        const costs &c = module.totals[i];
        if (!c.calls) continue;
        if (kept + 5 + (detail.by_shader ? 1u : 0u) > PORT_PROFILE_PASSES) return false;
        if (detail.by_shader) {
            // Zero-duration metadata for exactly the following five phase rows.
            const auto &id = module.id;
            passes[kept++] = {"dx12_cs_id", id[0], id[1], id[2], id[3], 0};
        }
        const uint64_t parts[] = {c.setup, c.to_copy, c.copy, c.ready, c.run};
        const uint32_t bytes = c.copies ? (uint32_t)((c.bytes + c.copies / 2) / c.copies) : 0;
        for (uint32_t k = 0; k < 5; ++k) {
            const double elapsed = (double)parts[k] * tick_us;
            if (elapsed > 4294967295.0) return false;
            passes[kept++] = {labels[i][k], c.calls, c.copies, bytes, 0, (uint32_t)(elapsed + 0.5)};
        }
    }
    n = kept;
    return true;
}
} // namespace dx12_timing
