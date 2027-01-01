#include "metal_vertex_fetch.h"
#include "metal_vertex_rewrite.h"

using namespace metal_vertex_rewrite;
static_assert(k_max_elements == k_metal_vertex_elements);

namespace {

constexpr uint32_t k_exact_float_integers = 1u << 24;
constexpr uint32_t k_restart_index = 0xffffffffu;
uint32_t format_words(const xe_vertex_unpack &unpack)
{
    uint32_t words = 0;
    for (uint32_t c = 0; c < 4; c++) {
        const uint32_t width = (unpack.widths >> (8 * c)) & 0xffu, word = (unpack.layout >> (8 * c + 5)) & 7u;
        if (width != 0 && word + 1 > words)
            words = word + 1;
    }
    return words;
}

bool selects_missing_component(const xe_vertex_element &element, const xe_vertex_unpack &unpack)
{
    const bool has_swizzle = (element.flags & XE_VF_HAS_SWIZZLE) != 0;
    for (uint32_t c = 0; c < 4; c++) {
        const uint32_t source = has_swizzle ? (element.flags >> (XE_VF_SWIZZLE_SHIFT + 3 * c)) & 7u : c;
        if (source < 4 && ((unpack.widths >> (8 * source)) & 0xffu) == 0)
            return true;
    }
    return false;
}

uint32_t element_words(const xe_vertex_element &element)
{
    xe_vertex_unpack unpack;
    float denominator[4];
    xe_vertex_unpack_fill(element.format, element.flags, &unpack, denominator);
    return format_words(unpack);
}

bool is_native_element(const MetalVertexElementLayout &e, const xe_vertex_stream &stream, uint32_t vertex_end)
{
    const uint32_t bytes = 4 * element_words(e.element), stride = e.stride_endian & 0xffffu;
    const uint32_t offset = e.element.offset_bytes;
    if (bytes == 0 || bytes > 16 || stride == 0 || ((stride | offset | stream.address_lo) & 3u) != 0 || (uint64_t)offset + bytes > stride || stride > 2048)
        return false;
    return (uint64_t)(vertex_end - 1) * stride + offset + bytes <= stream.size_bytes;
}

} // namespace

MetalFixedVertexSource metal_fixed_vertex_source(NSString *generic_source, NSString *function_name)
{
    if (!generic_source || !function_name)
        return {};
    auto fixed = rewrite(generic_source.UTF8String, function_name.UTF8String);
    if (fixed.source.empty())
        return {};
    return {@(fixed.source.c_str()), fixed.elements, fixed.native_elements};
}

MetalVertexLayout metal_vertex_layout(const xe_vertex_fetch &fetch, uint32_t elements)
{
    MetalVertexLayout layout = {};
    layout.elements = elements;
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++)
        if ((elements & (1u << k)) != 0)
            layout.element[k] = {fetch.element[k], fetch.stream[fetch.element[k].stream & 15u].stride_endian};
    return layout;
}

bool metal_valid_vertex_layout(const MetalVertexLayout &layout)
{
    if (!layout.elements || (layout.native & ~layout.elements))
        return false;
    uint32_t strides[k_metal_vertex_streams] = {};
    for (uint32_t k = 0; k < k_metal_vertex_elements; ++k) {
        if (!(layout.native & (1u << k)))
            continue;
        const auto &e = layout.element[k];
        const uint32_t stream = e.element.stream & 15u, stride = e.stride_endian & 0xffffu;
        const uint32_t words = element_words(e.element);
        if (k >= 31 || !words || words > 4 || !stride || stride > 2048 ||
            ((stride | e.element.offset_bytes) & 3u) || (uint64_t)e.element.offset_bytes + words * 4 > stride ||
            (strides[stream] && strides[stream] != stride))
            return false;
        strides[stream] = stride;
    }
    return true;
}

MetalIndexRange metal_index_range(const uint32_t *indices, uint32_t count)
{
    uint32_t first = k_restart_index, last = 0, restarts = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t index = indices[i], is_restart = index == k_restart_index;
        const uint32_t counted = is_restart ? 0u : index;
        first = index < first ? index : first;
        last = counted > last ? counted : last;
        restarts |= is_restart;
    }
    return {first, last, restarts != 0};
}

uint32_t metal_vertex_end(const MetalIndexRange &range, int32_t vertex_offset, bool is_strip)
{
    const int64_t first = (int64_t)range.first + vertex_offset, end = (int64_t)range.last + vertex_offset + 1;
    const bool is_proven = range.first != k_restart_index && first >= 0 && end <= UINT32_MAX &&
                           (is_strip || !range.has_restart);
    return is_proven ? (uint32_t)end : 0;
}

uint32_t metal_native_elements(const MetalVertexLayout &layout, const xe_vertex_fetch &fetch, uint32_t candidates,
                               uint32_t vertex_end)
{
    if (vertex_end == 0 || vertex_end > k_exact_float_integers)
        return 0;
    uint32_t native = 0;
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++) {
        const MetalVertexElementLayout &e = layout.element[k];
        if (k < 31 && (candidates & (1u << k)) != 0 && is_native_element(e, fetch.stream[e.element.stream & 15u], vertex_end))
            native |= 1u << k;
    }
    return native;
}

MTLFunctionConstantValues *metal_vertex_layout_constants(const MetalVertexLayout &layout)
{
    MTLFunctionConstantValues *values = [MTLFunctionConstantValues new];
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++) {
        if ((layout.elements & (1u << k)) == 0)
            continue;
        const MetalVertexElementLayout &e = layout.element[k];
        xe_vertex_unpack unpack;
        float denominator[4];
        xe_vertex_unpack_fill(e.element.format, e.element.flags, &unpack, denominator);
        const bool native = (layout.native & (1u << k)) != 0, gaps = selects_missing_component(e.element, unpack);
        [values setConstantValue:&e.element type:MTLDataTypeUInt4 atIndex:constant_index(k, k_constant_element)];
        [values setConstantValue:&unpack type:MTLDataTypeUInt4 atIndex:constant_index(k, k_constant_unpack)];
        [values setConstantValue:denominator type:MTLDataTypeFloat4 atIndex:constant_index(k, k_constant_denominator)];
        [values setConstantValue:&e.stride_endian type:MTLDataTypeUInt atIndex:constant_index(k, k_constant_stride)];
        [values setConstantValue:&native type:MTLDataTypeBool atIndex:constant_index(k, k_constant_native)];
        [values setConstantValue:&gaps type:MTLDataTypeBool atIndex:constant_index(k, k_constant_gaps)];
    }
    return values;
}

MTLVertexDescriptor *metal_vertex_descriptor(const MetalVertexLayout &layout)
{
    if (layout.native == 0)
        return nil;
    static const MTLVertexFormat formats[] = {MTLVertexFormatInvalid, MTLVertexFormatUInt, MTLVertexFormatUInt2,
                                              MTLVertexFormatUInt3, MTLVertexFormatUInt4};
    MTLVertexDescriptor *descriptor = [MTLVertexDescriptor vertexDescriptor];
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++) {
        if ((layout.native & (1u << k)) == 0)
            continue;
        const MetalVertexElementLayout &e = layout.element[k];
        const uint32_t buffer = k_metal_vertex_buffer_base + (e.element.stream & 15u);
        descriptor.attributes[k].format = formats[element_words(e.element)];
        descriptor.attributes[k].offset = e.element.offset_bytes;
        descriptor.attributes[k].bufferIndex = buffer;
        descriptor.layouts[buffer].stride = e.stride_endian & 0xffffu;
    }
    return descriptor;
}
