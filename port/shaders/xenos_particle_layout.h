#pragma once

#include "xenos_spirv_abi.h"
#include "../data/data_crt.h"

// Contract for the optional DXIL particle update variant. Changing any
// value baked into the shader also requires a new variant flag. The host
// checks the live declaration and format constants before every dispatch.
namespace xe_particle_layout {
constexpr uint64_t update_hash = 0x9b47717aa6a9df19ull;
constexpr uint32_t fields = 11;
constexpr uint32_t stride_endian[] = {0x00020050, 0x00010050};
constexpr xe_vertex_element elements[fields] = {
    {0,  0, 38, 0x0688000b}, {1, 16, 32, 0x0688000b}, {1, 40, 26, 0x06880008},
    {1, 48, 32, 0x0688000b}, {1, 56, 31, 0x0b08000b}, {1, 60, 25, 0x0b080008},
    {1, 24, 26, 0x06880008}, {1, 32, 26, 0x06880008}, {0, 64,  7, 0x0a880009},
    {0, 68,  6, 0x060a0008}, {0, 72,  6, 0x060a0008},
};
// Export order differs from fetch order. The other components of c160,
// c162, ... c180 (addresses, offsets and counts) are still dynamic.
constexpr uint32_t formats[fields] = {
    0x4b072602, 0x4b072001, 0x4b001a01, 0x4b001a01, 0x4b001a01, 0x4b072001,
    0x4b071f01, 0x4b001901, 0x4b010702, 0x4b080602, 0x4b080602,
};

inline bool matches(const xe_vertex_fetch &fetch, const float *constants)
{
    if (!constants || fetch.stream[0].stride_endian != stride_endian[0] ||
        fetch.stream[1].stride_endian != stride_endian[1] ||
        memcmp(fetch.element, elements, sizeof(elements)) != 0)
        return false;
    for (uint32_t i = 0; i < fields; ++i) {
        uint32_t z;
        memcpy(&z, constants + (160 + 2 * i) * 4 + 2, sizeof(z));
        if (z != formats[i]) return false;
    }
    return true;
}
} // namespace xe_particle_layout
