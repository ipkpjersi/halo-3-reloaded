#ifndef PORT_D3D_VULKAN_SPIRV_11_H
#define PORT_D3D_VULKAN_SPIRV_11_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Convert the ABI 7 generator's unoptimized output and the built-in DXC modules
// to Vulkan 1.1's SPIR-V 1.3. Input and output are distinct, equally sized buffers.
// This is specific to Reloaded shaders, not a general SPIR-V translator.
static inline bool vulkan_spirv_11(const uint32_t *src, size_t bytes, uint32_t *dst, size_t *out_bytes)
{
    enum {
        extension = 10, entry_point = 15, capability = 17, variable = 59,
        branch = 249, kill = 252, demote = 5380, demote_capability = 5379,
        input = 1, output = 3
    };
    const size_t words = bytes / sizeof(uint32_t);
    if (words < 5 || bytes % 4 || src[0] != 0x07230203 || !src[3] || src[3] > 0x400000 ||
        src[1] < 0x00010000 || src[1] > 0x00010600)
        return false;

    // Entry points precede the variable declarations. Check every instruction
    // boundary before rewriting and bound the ID table independently of file size.
    const uint32_t bound = src[3];
    uint8_t *io = (uint8_t *)calloc(bound, 1);
    if (!io)
        return false;
    bool ok = true;
    for (size_t i = 5; i < words;) {
        const uint32_t n = src[i] >> 16;
        if (!n || n > words - i) {
            ok = false;
            break;
        }
        if ((src[i] & 0xffff) == variable) {
            if (n < 4 || src[i + 2] >= bound) {
                ok = false;
                break;
            }
            io[src[i + 2]] = src[i + 3] == input || src[i + 3] == output;
        }
        i += n;
    }

    memcpy(dst, src, 5 * sizeof(*src));
    dst[1] = 0x00010300;
    size_t used = 5;
    for (size_t i = 5; ok && i < words;) {
        const uint32_t *w = src + i;
        const uint32_t n = w[0] >> 16, op = w[0] & 0xffff;
        i += n;
        if (op == entry_point) {
            // Before SPIR-V 1.4 only Input and Output belong in this list.
            uint32_t j = 3;
            while (j < n && w[j] >> 24)
                ++j;
            if (j == n || n < 4) {
                ok = false;
                break;
            }
            const size_t start = used;
            ++j;
            memcpy(dst + used, w, j * sizeof(*w));
            used += j;
            for (; j < n; ++j) {
                if (w[j] >= bound) {
                    ok = false;
                    break;
                }
                if (io[w[j]])
                    dst[used++] = w[j];
            }
            dst[start] = ((uint32_t)(used - start) << 16) | entry_point;
        } else if (op == extension) {
            static const char name[] = "SPV_EXT_demote_to_helper_invocation";
            if ((n - 1) * sizeof(*w) < sizeof(name) || memcmp(w + 1, name, sizeof(name)) != 0)
                ok = false;
        } else if (op == capability && n == 2 && w[1] == demote_capability) {
            continue;
        } else if (op == demote) {
            // The translator emits a conditional discard block ending in a
            // branch to its merge. OpKill itself terminates the block.
            if (n != 1 || words - i < 2 || src[i] != ((2u << 16) | branch)) {
                ok = false;
                break;
            }
            dst[used++] = (1u << 16) | kill;
            i += 2;
        } else {
            memcpy(dst + used, w, n * sizeof(*w));
            used += n;
        }
    }
    free(io);
    *out_bytes = used * sizeof(*dst);
    return ok;
}

#endif
