#pragma once

#include "xenos_spirv_abi.h"
#include "../data/data_crt.h"

// Version 1 DXIL vertex declarations. A hash predicts a useful compilation
// target only. Every draw must also match the actual patched declaration.
// Keep the order and values stable for hosts reading earlier packs.
namespace xe_mesh_layout {
struct declaration {
    uint32_t count;
    uint32_t stride[2];
    xe_vertex_element elements[10];

    bool matches(const xe_vertex_fetch &fetch) const
    {
        return fetch.stream[0].stride_endian == stride[0] &&
               (!stride[1] || fetch.stream[1].stride_endian == stride[1]) &&
               memcmp(fetch.element, elements, count * sizeof(*elements)) == 0;
    }
};

constexpr xe_vertex_element position = {0, 0, 26, 0x06880008}, uv = {0, 8, 25, 0x0b080008};
constexpr xe_vertex_element normal = {0, 12, 17, 0x0a880009}, tangent = {0, 16, 17, 0x0a880009},
                            binormal = {0, 20, 17, 0x0a880009};
constexpr xe_vertex_element indices = {0, 24, 6, 0x0688000a}, weights = {0, 28, 6, 0x06880008};
constexpr xe_vertex_element lighting(uint32_t offset) { return {1, offset, 6, 0x06880009}; }

constexpr declaration foliage = {3, {24, 0}, {position, uv, normal}};
constexpr declaration foliage_lit = {8, {24, 20}, {position, uv, normal,
    lighting(0), lighting(4), lighting(8), lighting(12), lighting(16)}};
constexpr declaration decorator = {6, {16, 16}, {
    {0, 0, 26, 0x0688000a}, {0, 8, 6, 0x06880009}, {0, 12, 6, 0x06880008},
    {1, 0, 26, 0x06880008}, {1, 8, 25, 0x0b080008}, {1, 12, 17, 0x0a880009},
}};
constexpr declaration decorator_lit = {5, {16, 16}, {
    decorator.elements[0], decorator.elements[1], decorator.elements[2], decorator.elements[3], decorator.elements[4],
}};
constexpr declaration rigid = {5, {24, 0}, {position, uv, normal, tangent, binormal}};
constexpr declaration rigid_lit = {10, {24, 20}, {position, uv, normal, tangent, binormal,
    lighting(0), lighting(4), lighting(8), lighting(12), lighting(16)}};
constexpr declaration skinned = {7, {32, 0}, {position, uv, normal, tangent, binormal, indices, weights}};
constexpr declaration skinned_lit = {8, {32, 4}, {position, uv, normal, tangent, binormal, indices, weights, lighting(0)}};
constexpr declaration rigid_depth = {2, {24, 0}, {position, uv}};
constexpr declaration skinned_depth = {4, {32, 0}, {position, uv, indices, weights}};

inline const declaration *lookup(uint64_t hash)
{
    switch (hash) {
    case 0xa718e9393e8cc4fdull: return &foliage;
    case 0x662f333010d45801ull: return &foliage_lit;
    case 0x10429241c4c2f4c0ull: return &decorator;
    case 0x027bac9f3f978755ull: return &decorator_lit;
    case 0xd23698cc413411e7ull: return &rigid;
    case 0xdfddff4e8f3d9d40ull: return &rigid_lit;
    case 0xc6ed19715b5e566aull: return &skinned;
    case 0x9aa8de50a1760112ull: return &skinned_lit;
    case 0xdff38412ed849183ull: return &rigid_depth;
    case 0xa50c999ec17c2ea8ull: return &skinned_depth;
    default: return nullptr;
    }
}
} // namespace xe_mesh_layout
