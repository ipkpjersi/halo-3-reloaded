#pragma once

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <stdint.h>

#include "../../shaders/xenos_spirv_abi.h"

constexpr uint32_t k_metal_vertex_elements = 32;
constexpr uint32_t k_metal_vertex_streams = 16;
constexpr uint32_t k_metal_vertex_buffer_base = 2;

struct MetalFixedVertexSource {
    NSString *source;
    uint32_t elements = 0;
    uint32_t native_elements = 0;
};

struct MetalVertexElementLayout {
    xe_vertex_element element;
    uint32_t stride_endian;
};

struct MetalVertexLayout {
    uint32_t elements;
    uint32_t native;
    MetalVertexElementLayout element[k_metal_vertex_elements];
};

bool metal_valid_vertex_layout(const MetalVertexLayout &layout);

struct MetalIndexRange {
    uint32_t first;
    uint32_t last;
    bool has_restart;
};

MetalFixedVertexSource metal_fixed_vertex_source(NSString *generic_source, NSString *function_name);

MetalVertexLayout metal_vertex_layout(const xe_vertex_fetch &fetch, uint32_t elements);

MetalIndexRange metal_index_range(const uint32_t *indices, uint32_t count);

uint32_t metal_vertex_end(const MetalIndexRange &range, int32_t vertex_offset, bool is_strip);

uint32_t metal_native_elements(const MetalVertexLayout &layout, const xe_vertex_fetch &fetch, uint32_t candidates,
                               uint32_t vertex_end);

MTLFunctionConstantValues *metal_vertex_layout_constants(const MetalVertexLayout &layout);

MTLVertexDescriptor *metal_vertex_descriptor(const MetalVertexLayout &layout);
