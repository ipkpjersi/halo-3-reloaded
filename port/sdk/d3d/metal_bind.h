// port/sdk/d3d: the private header shared by metal_pipeline.mm and metal_commands.mm of the native Metal
// backend: the Xenos binding model as Metal sees it (argument buffers per stage), shader modules, pipelines, pipeline
// handles and bind groups. Objective-C++ with ARC. See metal_internal.h for the coordination contract.
//
// Binding model (ABI 5 Xenos packs translated by spirv-cross --msl-argument-buffers --msl-decoration-binding
// --msl-force-active-argument-buffer-resources, port/tools/metal/shaders.py):
//   set 0 -> `constant spvDescriptorSetBuffer0& [[buffer(0)]]`: one constant pointer per XE_BINDING_* block the shader
//            declares ([[id(binding)]]);
//   set 1 -> `constant spvDescriptorSetBuffer1& [[buffer(1)]]`: one texture / sampler per binding it declares.
// Metal lays an argument buffer out by declaration order (8 bytes per pointer, texture or sampler; the [[id(n)]] only
// names the member), so every function has its own layout: MetalArgLayout, read once per module from pipeline
// reflection. A bind group is the CPU-side value of every binding of its set (a buffer address, a texture or sampler
// gpuResourceID); at a draw each stage gets its argument buffer built from the bound groups through its own layout and
// passed by value (set*Bytes: at most 6 pointers / a few dozen resource IDs, no allocation). Vertex streams and
// memexport destinations are 64-bit buffer addresses inside the constant blocks (caps.buffer_device_address).
#ifndef PORT_D3D_METAL_BIND_H
#define PORT_D3D_METAL_BIND_H

#include "metal_internal.h"
#include "metal_vertex_fetch.h"
#include <vector>

// ---- layouts (the handles of the universal Xenos layout) ----

constexpr uint32_t k_metal_xenos_blocks = 6;            // set 0: XE_BINDING_SYSTEM .. XE_BINDING_VERTEX_FETCH
constexpr uint32_t k_metal_xenos_bindings = 320;        // set 1: images 0..127, samplers 128..319
constexpr uint32_t k_metal_xenos_images = 128;
constexpr uintptr_t k_metal_pipeline_layout_xenos = 1;  // gpu_pipeline_layout of the Xenos layout
constexpr uintptr_t k_metal_bind_layout_constants = 1;  // gpu_bind_layout of set 0
constexpr uintptr_t k_metal_bind_layout_textures = 2;   // gpu_bind_layout of set 1
constexpr uint32_t k_metal_compute_threads = 64;        // ABI 5 kernels: LocalSize 64 x 1 x 1
constexpr uint32_t k_metal_max_arg_bytes = 4096;        // set*Bytes limit

// One set's argument buffer layout of one function: member i is binding id(i) at byte offset(i).
struct MetalArgLayout {
    uint32_t count = 0;                 // members
    uint32_t bytes = 0;                 // size of the argument buffer (last member's offset + 8)
    std::vector<uint32_t> entries;      // binding | offset << 16, in declaration order
};

// A Xenos pack module (gpu_shader): the h3_module_<hash> function, its specializations and its layouts. Made once per
// module hash and kept until the backend is destroyed (pipelines point at its layouts).
struct MetalShaderModule {
    uint64_t hash = 0;
    MTLFunctionType type = MTLFunctionTypeVertex;
    // tessellation (Halo 3's water, caps.tessellation): tess_eval = a translated Tessellation_Eval module, a Metal
    // post-tessellation vertex function ([[patch(triangle, 0)]], drawn with drawPatches); tess_helper = the pack's
    // tessellation control helper (shader_pack_xenos_helper 1), which has no Metal function: the backend's own kernel
    // (metal_commands.mm h3_tess_factors) does its work and the helper vertex shader's
    uint32_t tess_eval = 0;
    uint32_t tess_helper = 0;
    id<MTLFunction> function;           // alpha_test_enable false (the only one for vertex / kernel functions)
    id<MTLFunction> alpha_function;     // fragment functions: alpha_test_enable true (made on first use)
    uint32_t layouts_known = 0;         // layouts filled (from the first pipeline's reflection)
    MetalArgLayout layouts[2];          // [set]
    // the stage interface (from the MSL source when there is one): user(locnN) outputs of a vertex function, inputs
    // of a fragment function; ~0u when unknown
    uint32_t interface_known = 0;
    uint32_t locations = ~0u;
    uint32_t writes_point_size = 0;     // vertex functions: [[point_size]] is written
    // vertex functions: variants that also write the user(locnN) of `mask` (zero) for a fragment function reading
    // more than the vertex function writes (Metal refuses such a pipeline)
    struct Variant {
        uint32_t mask;
        uint32_t point_size;
        id<MTLFunction> function;
    };
    std::vector<Variant> variants;
    struct FixedLibrary {
        uint32_t mask;
        uint32_t point_size;
        id<MTLLibrary> library;
    };
    std::vector<FixedLibrary> fixed_libraries;
    uint32_t fixed_elements = 0;
    uint32_t native_elements = 0;
};

struct PsoJob;

// s_gpu_pipeline.
struct MetalPipeline {
    uint32_t bind_point = k_gpu_bind_graphics;
    uint32_t xenos = 1;                 // the Xenos layout (the only one Metal makes)
    id<MTLRenderPipelineState> render;
    id<MTLComputePipelineState> compute;
    id<MTLDepthStencilState> depth_stencil;
    MTLPrimitiveType primitive = MTLPrimitiveTypeTriangle;
    MTLCullMode cull = MTLCullModeNone;
    MTLWinding winding = MTLWindingClockwise;
    MTLTriangleFillMode fill = MTLTriangleFillModeFill;
    float depth_bias = 0.0f, depth_slope = 0.0f;
    uint32_t stencil_front = 0, stencil_back = 0; // references
    float blend_constants[4] = {};
    uint32_t point_list = 0;
    uint32_t tessellated = 0;           // a post-tessellation vertex function: cmd_draw_indexed draws patches (the
                                        // index buffer holds the guest's three float factors a patch)
    // argument layouts: [0] vertex (or kernel) function, [1] fragment function; [set]; NULL: none
    const MetalArgLayout *layouts[2][2] = {};
    uint32_t threads = k_metal_compute_threads;
    uint64_t hashes[2] = {};            // vertex (or kernel) / fragment module hash (diagnostics)
    const PsoJob *job = nullptr;
};

struct MetalVertexInput {
    const xe_vertex_fetch *fetch = nullptr;
    uint32_t generation = 0;
    uint32_t vertex_end = 0;
    const s_gpu_buffer *streams[k_metal_vertex_streams] = {};
};

struct MetalFixedPipeline {
    id<MTLRenderPipelineState> render;
    uint32_t native_streams = 0;
};

inline uint32_t metal_mixed_hash(uint64_t a, uint64_t b)
{
    return (uint32_t)(((a * 2654435761ull ^ b) * 11400714819323198485ull) >> 32);
}

bool metal_has_native_elements(const MetalPipeline &pipeline);

MetalFixedPipeline metal_fixed_pipeline(MetalBackend &b, const MetalPipeline &pipeline, const MetalVertexInput &input);

// gpu_pipeline_handle: a compute pipeline not yet adopted (pipeline libraries are not supported: caps).
struct MetalPipelineHandle {
    id<MTLComputePipelineState> compute;
    const MetalArgLayout *layouts[2] = {};
};

inline MetalPipeline *metal_pipeline(s_gpu_pipeline *p) { return reinterpret_cast<MetalPipeline *>(p); }
inline const MetalPipeline *metal_pipeline(const s_gpu_pipeline *p) { return reinterpret_cast<const MetalPipeline *>(p); }

// The depth-stencil state, cull / winding / fill / bias / stencil reference / blend constants of a graphics state
// (metal_pipeline.mm): what a pipeline carries and cmd_bind_pipeline sets on the encoder.
void metal_pipeline_dynamic_state(MetalBackend &b, const s_gpu_graphics_state &state, MetalPipeline &out);

// The MSL source of Xenos module `hash` (h3_module_<016llx>) from the MSL source archive (HALO3_METAL_MSL_ARCHIVE,
// <data>/shaders/halo3_xenos.msl.pack) or a source directory (HALO3_METAL_MSL_DIR, <data>/shaders/msl,
// <data>/shaders/msl-cache/msl1); nil when there is none. Any thread.
NSString *metal_shader_source_for_hash(MetalBackend &b, uint64_t hash);

// Compiles every module of the MSL source archive on a background queue (HALO3_METAL_PREWARM=1 starts it when the
// Xenos layout is made; setup / the launcher may call it). Returns how many were queued.
uint32_t metal_prewarm_all_modules(MetalBackend &b);

#endif // PORT_D3D_METAL_BIND_H
