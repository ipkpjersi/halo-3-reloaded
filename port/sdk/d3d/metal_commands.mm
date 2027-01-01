// port/sdk/d3d: the native Metal backend's bind groups, recording commands and occlusion queries (metal_internal.h):
// render passes from cmd_begin_rendering, clears, copies, the Xenos draws and memexport dispatches with their
// argument buffers (metal_bind.h), memory barriers and the visibility-result occlusion queries.
//
// Performance: no Metal object is made per draw. Each draw's argument buffers are a few dozen bytes passed with
// set{Vertex,Fragment}Bytes and only when they changed; encoder state (pipeline, depth-stencil, cull, winding, fill,
// bias, stencil reference, blend color, viewport, scissor) is set only when it differs from the encoder's; textures a
// texture group references are made resident (useResources) once per group and encoder; buffers the shaders reach by
// address (vertex streams, memexport) live in one MTLResidencySet (macOS 15+) instead of per-draw useResource calls.
#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#include "metal_bind.h"
#include "metal_pass_trace.h"
#include "gpu_fastpath.h"
#include "../../shaders/xenos_spirv_abi.h"
#include <atomic>
#include <new>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#pragma clang diagnostic ignored "-Wunguarded-availability"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int g_debug_label = -1; // HALO3_METAL_LABELS (see op_cmd_end_rendering)

namespace {

constexpr uint32_t k_max_dynamic = 8;
constexpr uint32_t k_visibility_slots = 4096;        // per frame slot: one 8-byte counter per (query, render pass)
constexpr uint32_t k_record_slots = 16;              // render passes one query counts in
constexpr uint32_t k_max_group_resources = 160;      // textures a group references (128 images at most)

// A bind group (gpu_bind_group): the value of every binding of its set.
struct MetalBindGroup {
    uint32_t layout = 0;                // k_metal_bind_layout_* (0: another layout; written values are kept anyway)
    uint32_t lifetime = 0;
    uint32_t slot = 0;                  // frame slot of a frame-lifetime group
    uint32_t version = 0;               // bumped by every write (argument buffers built from it are stale)
    uint32_t resident_serial = 0;       // the encoder its resources were last made resident in, at `resident_version`
    uint32_t resident_version = 0;
    // set 0: buffer bindings
    uint64_t base[k_max_dynamic] = {};  // gpuAddress + offset
    __unsafe_unretained id<MTLBuffer> buffers[k_max_dynamic] = {};
    uint8_t dynamic_index[k_max_dynamic] = {}; // index into the bind's dynamic offsets (0xff: static)
    uint32_t dynamic_mask = 0;
    // set 1: texture / sampler resource IDs by binding
    uint64_t values[k_metal_xenos_bindings] = {};
    __unsafe_unretained id<MTLResource> resources[k_max_group_resources] = {};
    uint32_t resource_count = 0;
};

MetalBindGroup *group_of(gpu_bind_group g) { return reinterpret_cast<MetalBindGroup *>(g); }

struct OcclusionRecord {
    uint32_t count;
    uint32_t slots[k_record_slots];
};

struct OcclusionFrame {
    id<MTLBuffer> buffer;               // k_visibility_slots uint64 counters (shared)
    uint32_t slots_used = 0;
    uint64_t serial = 0;                // frame serial the records belong to
    std::vector<OcclusionRecord> records;
    uint64_t results_serial = 0;        // the frame before (results kept when the slot was reused)
    std::vector<uint64_t> results;
};

// What the open render encoder has set (compared before every set*).
struct RenderCache {
    __unsafe_unretained id<MTLRenderCommandEncoder> encoder;
    __unsafe_unretained id<MTLRenderPipelineState> pso;
    __unsafe_unretained id<MTLDepthStencilState> depth_stencil;
    int cull = -1, winding = -1, fill = -1;
    float bias = -1.0f, slope = -1.0f;
    uint32_t stencil_front = ~0u, stencil_back = ~0u;
    float blend[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
    MTLViewport viewport = { -1, -1, -1, -1, -1, -1 };
    MTLScissorRect scissor = { ~0ul, ~0ul, ~0ul, ~0ul };
    uint8_t set0[2][64];                // last set 0 bytes per stage
    uint32_t set0_size[2] = { ~0u, ~0u };
    const MetalBindGroup *set1_group[2] = {};
    uint32_t set1_version[2] = {};
    const MetalArgLayout *set1_layout[2] = {};
    __unsafe_unretained id<MTLBuffer> resident[8];
    uint32_t resident_count = 0;
    uint32_t serial = 0;
    __unsafe_unretained id<MTLBuffer> vertex_buffers[k_metal_vertex_streams];
    NSUInteger vertex_offsets[k_metal_vertex_streams] = {};
};

constexpr uint32_t k_index_range_entries = 4096;
struct IndexRangeEntry {
    uint64_t serial = 0;
    NSUInteger offset = 0;
    uint32_t count = 0;
    MetalIndexRange range = {};
};

struct ComputeCache {
    __unsafe_unretained id<MTLComputeCommandEncoder> encoder;
    __unsafe_unretained id<MTLComputePipelineState> pso;
    __unsafe_unretained id<MTLBuffer> resident[8];
    uint32_t resident_count = 0;
    uint32_t serial = 0;
};

// The draws' bound state of one bind point.
struct Bound {
    const MetalPipeline *pipeline = nullptr;
    MetalBindGroup *groups[2] = {};
    uint32_t offsets[k_max_dynamic] = {};
};

constexpr uint32_t k_utility_color_load = 3;
struct UtilityKey {
    uint32_t kind;                      // 0 clear, 1 copy, 2 copy from depth, k_utility_color_load + e_gpu_color_load
    uint32_t colors[GPU_MAX_COLOR_ATTACHMENTS];
    uint32_t mask;
    uint32_t depth, stencil;
    bool operator==(const UtilityKey &o) const { return memcmp(this, &o, sizeof(*this)) == 0; }
};
struct UtilityKeyHash {
    size_t operator()(const UtilityKey &k) const { return gpu_hash_bytes(2166136261u, &k, sizeof(k)); }
};

// The copies recorded into the open blit encoder (resources by address, not retained).
struct BlitBatch {
    static constexpr uint32_t k_max = 32;
    __unsafe_unretained id<MTLBlitCommandEncoder> encoder;
    const void *reads[k_max];
    const void *writes[k_max];
    uint32_t read_count = 0, write_count = 0;
};

} // namespace

struct MetalCommandState {
    // bind groups
    std::vector<MetalBindGroup *> free_groups;
    std::vector<MetalBindGroup *> frame_groups[GPU_FRAMES_MAX];   // recycled at the slot's next frame_begin
    std::vector<MetalBindGroup *> cached_groups;                  // k_gpu_bind_cached_textures, live
    std::vector<MetalBindGroup *> released[GPU_FRAMES_MAX];       // freed / reset, recycled at the slot's next begin
    uint32_t version = 0;
    // bound state
    Bound graphics, compute;
    MTLViewport viewport = { 0, 0, 0, 0, 0, 1 };
    int32_t scissor[4] = { 0, 0, 0, 0 };
    __unsafe_unretained id<MTLBuffer> index_buffer;
    uint32_t index_offset = 0;
    MTLIndexType index_type = MTLIndexTypeUInt16;
    RenderCache render;
    ComputeCache computing;
    bool exporting = false;
    uint32_t range_count = 0, export_batches = 0, export_barriers = 0;
    s_gpu_fp_memexport_range ranges[256];
    BlitBatch blit;
    uint32_t encoder_serial = 0;
    MTLRenderPassDescriptor *pass;
    uint32_t pass_pending = 0;          // a rendering is begun and its encoder not made yet (render_encoder)
    uint32_t color_count = 0;           // attachments of the open rendering
    uint32_t color_formats[GPU_MAX_COLOR_ATTACHMENTS] = {};
    uint32_t depth_format = 0, stencil_format = 0;   // MTLPixelFormat of the open rendering
    // ordering of GPU writes the hazard tracking does not see (buffers by address): updated after compute / blit work,
    // waited for by the next encoder this file opens
    id<MTLFence> fence;
    uint32_t fence_pending = 0;
    // occlusion
    OcclusionFrame occlusion[GPU_FRAMES_MAX];
    uint32_t occlusion_running = 0;
    // utility pipelines (clears inside a rendering, scaling / converting copies)
    id<MTLLibrary> utility;
    uint32_t utility_failed = 0;
    std::unordered_map<UtilityKey, id<MTLRenderPipelineState>, UtilityKeyHash> utility_psos;
    id<MTLDepthStencilState> clear_states[4];  // [depth write | stencil replace << 1]
    id<MTLDepthStencilState> no_depth;
    id<MTLSamplerState> point_sampler;
    // tessellated draws (Halo 3's water): the factor kernel (h3_tess_factors)
    id<MTLComputePipelineState> tess_factors;
    uint32_t tess_failed = 0, reported_tess = 0;
    uint32_t tess_draws = 0, tess_patches = 0, tess_resumed = 0; // per frame (HALO3_METAL_STATS)
    // buffers reached by address: one residency set
    id residency;                       // id<MTLResidencySet> (macOS 15+), nil when unavailable
    os_unfair_lock residency_lock = OS_UNFAIR_LOCK_INIT;
    std::unordered_set<const MetalBuffer *> resident_buffers;
    uint32_t residency_dirty = 0;
    uint32_t residency_reported = 0;
    MetalVertexInput vertex_input;
    const MetalBuffer *index_source = nullptr;
    IndexRangeEntry index_ranges[k_index_range_entries];
    // per-frame counters (HALO3_METAL_STATS logs them with the core's timings)
    uint32_t draws_fixed = 0, draws_native = 0;
    uint32_t draws = 0, draws_skipped = 0, passes = 0, passes_skipped = 0, blits = 0, dispatches = 0, clears = 0, copies = 0;
    // reports
    uint32_t reported_draw = 0, reported_memory = 0, reported_copy = 0, reported_clear = 0, reported_vertex = 0;
};

namespace {

// The resources' ops this file wraps (buffer residency); set by metal_commands_fill_ops.
void (*g_buffer_destroy)(s_gpu_backend *, s_gpu_buffer *);
void (*g_buffer_retire)(s_gpu_backend *, s_gpu_buffer *);
void (*g_buffer_device_address)(const s_gpu_backend *, const s_gpu_buffer *, uint32_t *, uint32_t *);

MetalCommandState &cstate(MetalBackend &b)
{
    if (b.command_state == nullptr) {
        MetalCommandState *c = new MetalCommandState{};
        c->pass = [MTLRenderPassDescriptor renderPassDescriptor];
        c->fence = [b.device newFence];
        for (uint32_t i = 0; i < GPU_FRAMES_MAX; i++) {
            c->occlusion[i].buffer = [b.device newBufferWithLength:k_visibility_slots * sizeof(uint64_t)
                                                           options:MTLResourceStorageModeShared];
            if (c->occlusion[i].buffer != nil)
                memset(c->occlusion[i].buffer.contents, 0, k_visibility_slots * sizeof(uint64_t));
        }
        b.command_state = c;
    }
    return *b.command_state;
}

bool report_once(uint32_t &flag) { return flag++ == 0; }

// ---- buffer residency (vertex streams and memexport buffers are read / written by address) ----

void residency_commit(MetalBackend &b, MetalCommandState &c)
{
    if (!c.residency_dirty || c.residency == nil)
        return;
    os_unfair_lock_lock(&c.residency_lock);
    c.residency_dirty = 0;
    [(id<MTLResidencySet>)c.residency commit];
    os_unfair_lock_unlock(&c.residency_lock);
}

void residency_add(MetalBackend &b, const MetalBuffer *buffer)
{
    MetalCommandState &c = cstate(b);
    os_unfair_lock_lock(&c.residency_lock);
    if (c.residency == nil && !c.residency_reported) {
        c.residency_reported = 1;
        Class descriptor_class = NSClassFromString(@"MTLResidencySetDescriptor");
        if (descriptor_class != nil && [b.device respondsToSelector:@selector(newResidencySetWithDescriptor:error:)] &&
            [b.queue respondsToSelector:@selector(addResidencySet:)]) {
            id descriptor = [descriptor_class new];
            [descriptor setValue:@"halo3 buffers by address" forKey:@"label"];
            [descriptor setValue:@(1024) forKey:@"initialCapacity"];
            NSError *error = nil;
            c.residency = [b.device newResidencySetWithDescriptor:descriptor error:&error];
            if (c.residency != nil)
                [b.queue addResidencySet:(id<MTLResidencySet>)c.residency];
            else
                metal_log_error(b, "the buffer residency set", error);
        }
        if (c.residency == nil)
            metal_log(b, "metal: no residency sets (macOS 15+): buffers read by address rely on unified memory");
    }
    if (c.residency != nil && c.resident_buffers.insert(buffer).second) {
        [(id<MTLResidencySet>)c.residency addAllocation:buffer->buffer];
        c.residency_dirty = 1;
    }
    os_unfair_lock_unlock(&c.residency_lock);
}

// true when it was in the set (now removed)
bool residency_remove(MetalBackend &b, const MetalBuffer *buffer)
{
    MetalCommandState *c = b.command_state;
    if (c == nullptr || c->residency == nil)
        return false;
    os_unfair_lock_lock(&c->residency_lock);
    const bool found = c->resident_buffers.erase(buffer) != 0;
    if (found) {
        [(id<MTLResidencySet>)c->residency removeAllocation:buffer->buffer];
        c->residency_dirty = 1;
    }
    os_unfair_lock_unlock(&c->residency_lock);
    return found;
}

void op_buffer_device_address(const s_gpu_backend *gpu, const s_gpu_buffer *buffer, uint32_t *out_lo, uint32_t *out_hi)
{
    g_buffer_device_address(gpu, buffer, out_lo, out_hi);
    if (buffer != nullptr)
        residency_add(metal(const_cast<s_gpu_backend *>(gpu)), metal_buffer(buffer));
}

void op_buffer_destroy(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    if (buffer != nullptr)
        residency_remove(metal(gpu), metal_buffer(buffer));
    g_buffer_destroy(gpu, buffer);
}

// leaves the residency set with the buffer, once the frames that may use it are done
void buffer_retired(MetalBackend &b, void *object)
{
    residency_remove(b, static_cast<MetalBuffer *>(object));
    g_buffer_destroy(&b.base, reinterpret_cast<s_gpu_buffer *>(object));
}

void op_buffer_retire(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState *c = b.command_state;
    bool resident = false;
    if (buffer != nullptr && c != nullptr && c->residency != nil) {
        os_unfair_lock_lock(&c->residency_lock);
        resident = c->resident_buffers.count(metal_buffer(buffer)) != 0;
        os_unfair_lock_unlock(&c->residency_lock);
    }
    if (resident)
        metal_retire_call(b, buffer_retired, metal_buffer(buffer));
    else
        g_buffer_retire(gpu, buffer);
}

// ---- encoders ----

void op_cmd_end_rendering(s_gpu_backend *gpu);

void fence_wait_render(MetalCommandState &c, id<MTLRenderCommandEncoder> encoder)
{
    if (c.fence_pending) {
        [encoder waitForFence:c.fence beforeStages:MTLRenderStageVertex];
        c.fence_pending = 0;
    }
}

// The frame's compute encoder (a new one waits for the fence).
id<MTLComputeCommandEncoder> compute_encoder(MetalBackend &b, MetalCommandState &c, bool exporting = false)
{
    if (b.compute_encoder != nil && c.exporting != exporting)
        metal_end_encoders(b);
    if (exporting && b.compute_encoder == nil) {
        metal_end_encoders(b);
        b.compute_encoder = [b.command_buffer computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
        if (b.compute_encoder == nil)
            return nil;
        c.exporting = true;
        c.export_batches++;
        c.computing = ComputeCache{};
    }
    id<MTLComputeCommandEncoder> encoder = metal_compute_encoder(b);
    if (encoder != nil && encoder != c.computing.encoder) {
        c.computing = ComputeCache{};
        c.computing.encoder = encoder;
        c.computing.serial = ++c.encoder_serial;
        if (c.fence_pending) {
            [encoder waitForFence:c.fence];
            c.fence_pending = 0;
        }
    }
    return encoder;
}

bool blit_listed(const BlitBatch &batch, const void *const *list, uint32_t count, const void *resource)
{
    for (uint32_t i = 0; i < count; i++)
        if (list[i] == resource)
            return true;
    return false;
}

// The frame's blit encoder for one copy from `source` to `destination` (resources; nil: none). Consecutive copies
// share one blit encoder (cmd_copy_* no longer end it), except a copy that reads or writes what an earlier copy of the
// encoder wrote, or writes what one read: that one starts a new encoder, so the order of dependent copies is the
// order of encoders, as before the batching.
id<MTLBlitCommandEncoder> blit_encoder(MetalBackend &b, MetalCommandState &c, id<MTLResource> source,
                                       id<MTLResource> destination)
{
    BlitBatch &batch = c.blit;
    const void *src = (__bridge const void *)source, *dst = (__bridge const void *)destination;
    if (b.blit_encoder != nil && b.blit_encoder == batch.encoder &&
        ((src != nullptr && blit_listed(batch, batch.writes, batch.write_count, src)) ||
         (dst != nullptr && (blit_listed(batch, batch.writes, batch.write_count, dst) ||
                             blit_listed(batch, batch.reads, batch.read_count, dst))) ||
         batch.read_count >= BlitBatch::k_max || batch.write_count >= BlitBatch::k_max))
        metal_end_encoders(b);
    const bool fresh = b.blit_encoder == nil;
    id<MTLBlitCommandEncoder> encoder = metal_blit_encoder(b);
    if (encoder == nil)
        return nil;
    if (fresh && c.fence_pending) {
        [encoder waitForFence:c.fence];
        c.fence_pending = 0;
    }
    if (fresh || encoder != batch.encoder) {
        batch = BlitBatch{};
        batch.encoder = encoder;
    }
    if (src != nullptr && !blit_listed(batch, batch.reads, batch.read_count, src))
        batch.reads[batch.read_count++] = src;
    if (dst != nullptr && !blit_listed(batch, batch.writes, batch.write_count, dst))
        batch.writes[batch.write_count++] = dst;
    if (g_debug_label > 0 && [destination conformsToProtocol:@protocol(MTLTexture)]) {
        id<MTLTexture> t = (id<MTLTexture>)destination;
        NSString *item = [NSString stringWithFormat:@"[%lux%lu f%lu]", (unsigned long)t.width, (unsigned long)t.height,
                                                    (unsigned long)t.pixelFormat];
        encoder.label = encoder.label.length < 400 ? [(encoder.label ?: @"blit ") stringByAppendingString:item]
                                                   : encoder.label;
    }
    c.blits++;
    metal_note_copy(b, destination);
    return encoder;
}

// Before a transfer: ends the rendering (begun or still to be made) but leaves an open blit encoder to the next copy.
void end_rendering_for_transfer(MetalBackend &b, MetalCommandState &c)
{
    if (b.render_encoder != nil || c.pass_pending || b.rendering)
        op_cmd_end_rendering(&b.base);
}

// After a copy into a buffer: shaders read buffers by address (no hazard tracking), so the next encoder this file
// opens waits for the fence.
void blit_done(MetalCommandState &c, id<MTLBlitCommandEncoder> encoder)
{
    [encoder updateFence:c.fence];
    c.fence_pending = 1;
}

// After a copy into a texture: textures are hazard-tracked (attachments, direct bindings, and the useResources of
// argument-buffer textures), so readers already wait for this copy, and only for it. No fence: a fence would make
// the next render pass wait at its vertex stage for every earlier blit, also those it does not read, and keep the
// tile passes' vertex work from overlapping unrelated resolve copies.
void blit_wrote_texture(MetalCommandState &) {}

// ---- bind groups ----

MetalBindGroup *group_new(MetalCommandState &c)
{
    MetalBindGroup *g;
    if (!c.free_groups.empty()) {
        g = c.free_groups.back();
        c.free_groups.pop_back();
        *g = MetalBindGroup{};
    } else {
        g = new (std::nothrow) MetalBindGroup{};
    }
    return g;
}

gpu_bind_group op_bind_group_allocate(s_gpu_backend *gpu, gpu_bind_layout layout, uint32_t lifetime)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    MetalBindGroup *g = group_new(c);
    if (g == nullptr)
        return GPU_NULL_HANDLE;
    const uintptr_t l = (uintptr_t)layout;
    g->layout = l == k_metal_bind_layout_constants || l == k_metal_bind_layout_textures ? (uint32_t)l : 0u;
    g->lifetime = lifetime;
    g->slot = b.frame_index;
    g->version = ++c.version;
    memset(g->dynamic_index, 0xff, sizeof(g->dynamic_index));
    if (lifetime == k_gpu_bind_frame || lifetime == k_gpu_bind_frame_textures)
        c.frame_groups[b.frame_index].push_back(g);
    else if (lifetime == k_gpu_bind_cached_textures)
        c.cached_groups.push_back(g);
    return (gpu_bind_group)(void *)g;
}

// A group no longer bound by the frontend: recycled once the frame recording now (that may have bound it) is next
// begun (its contents were copied into the encoders already; the delay keeps the RenderCache pointers honest).
void group_release(MetalBackend &b, MetalCommandState &c, MetalBindGroup *g)
{
    c.released[b.frame_index].push_back(g);
}

void op_bind_group_free(s_gpu_backend *gpu, gpu_bind_group group)
{
    MetalBackend &b = metal(gpu);
    MetalBindGroup *g = group_of(group);
    if (g == nullptr)
        return;
    MetalCommandState &c = cstate(b);
    if (g->lifetime == k_gpu_bind_frame || g->lifetime == k_gpu_bind_frame_textures)
        return; // recycled with its frame
    if (g->lifetime == k_gpu_bind_cached_textures) {
        for (size_t i = 0; i < c.cached_groups.size(); i++)
            if (c.cached_groups[i] == g) {
                c.cached_groups[i] = c.cached_groups.back();
                c.cached_groups.pop_back();
                break;
            }
    }
    group_release(b, c, g);
}

void op_bind_groups_reset_cached(s_gpu_backend *gpu)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    for (MetalBindGroup *g : c.cached_groups)
        group_release(b, c, g);
    c.cached_groups.clear();
}

void add_resource(MetalBindGroup &g, id<MTLResource> resource)
{
    if (resource == nil)
        return;
    for (uint32_t i = 0; i < g.resource_count; i++)
        if (g.resources[i] == resource)
            return;
    if (g.resource_count < k_max_group_resources)
        g.resources[g.resource_count++] = resource;
}

void op_bind_write_buffer(s_gpu_backend *gpu, gpu_bind_group group, uint32_t binding, uint32_t, uint32_t type,
                          s_gpu_buffer *buffer, uint32_t offset, uint32_t)
{
    MetalBindGroup *g = group_of(group);
    if (g == nullptr || binding >= k_max_dynamic)
        return;
    MetalCommandState &c = cstate(metal(gpu));
    const MetalBuffer *m = buffer != nullptr ? metal_buffer(buffer) : nullptr;
    g->base[binding] = m != nullptr ? m->gpu_address + offset : 0;
    g->buffers[binding] = m != nullptr ? m->buffer : nil;
    if (type == k_gpu_binding_uniform_buffer_dynamic)
        g->dynamic_mask |= 1u << binding;
    else
        g->dynamic_mask &= ~(1u << binding);
    // dynamic offsets come in binding order of the dynamic bindings
    uint32_t n = 0;
    for (uint32_t i = 0; i < k_max_dynamic; i++)
        g->dynamic_index[i] = (g->dynamic_mask & (1u << i)) != 0 ? (uint8_t)n++ : (uint8_t)0xff;
    g->version = ++c.version;
}

void write_value(MetalBindGroup &g, uint32_t binding, uint64_t value, id<MTLResource> resource)
{
    if (binding >= k_metal_xenos_bindings)
        return;
    g.values[binding] = value;
    add_resource(g, resource);
}

void op_bind_write_image(s_gpu_backend *gpu, gpu_bind_group group, uint32_t binding, uint32_t array_element, uint32_t,
                         gpu_view view)
{
    MetalBackend &b = metal(gpu);
    MetalBindGroup *g = group_of(group);
    if (g == nullptr)
        return;
    id<MTLTexture> texture = metal_view_texture(b, view);
    write_value(*g, binding + array_element, texture != nil ? texture.gpuResourceID._impl : 0, texture);
    g->version = ++cstate(b).version;
}

void op_bind_write_sampler(s_gpu_backend *gpu, gpu_bind_group group, uint32_t binding, uint32_t array_element,
                           gpu_sampler sampler)
{
    MetalBackend &b = metal(gpu);
    MetalBindGroup *g = group_of(group);
    if (g == nullptr)
        return;
    id<MTLSamplerState> state = metal_sampler_state(b, sampler);
    write_value(*g, binding + array_element, state != nil ? state.gpuResourceID._impl : 0, nil);
    g->version = ++cstate(b).version;
}

void op_bind_write_textures(s_gpu_backend *gpu, gpu_bind_group group, uint32_t count, const uint32_t *binding,
                            const uint64_t *handle, uint32_t first_sampler)
{
    MetalBackend &b = metal(gpu);
    MetalBindGroup *g = group_of(group);
    if (g == nullptr)
        return;
    for (uint32_t i = 0; i < count; i++) {
        if (binding[i] < first_sampler) {
            id<MTLTexture> texture = metal_view_texture(b, (gpu_view)(uintptr_t)handle[i]);
            write_value(*g, binding[i], texture != nil ? texture.gpuResourceID._impl : 0, texture);
        } else {
            id<MTLSamplerState> state = metal_sampler_state(b, (gpu_sampler)(uintptr_t)handle[i]);
            write_value(*g, binding[i], state != nil ? state.gpuResourceID._impl : 0, nil);
        }
    }
    g->version = ++cstate(b).version;
}

// ---- argument buffers ----

// Set 0 of one stage: the constant blocks' addresses (+ dynamic offsets) in the function's member order.
uint32_t build_set0(const MetalArgLayout *layout, const Bound &bound, uint8_t *out)
{
    const MetalBindGroup *g = bound.groups[0];
    if (layout == nullptr || g == nullptr || layout->bytes > 64)
        return 0;
    memset(out, 0, layout->bytes);
    for (uint32_t e : layout->entries) {
        const uint32_t id = e & 0xffffu, offset = e >> 16;
        if (id >= k_max_dynamic)
            continue;
        uint64_t address = g->base[id];
        if (address != 0 && g->dynamic_index[id] != 0xff)
            address += bound.offsets[g->dynamic_index[id]];
        memcpy(out + offset, &address, 8);
    }
    return layout->bytes;
}

uint32_t build_set1(const MetalArgLayout *layout, const MetalBindGroup *g, uint8_t *out)
{
    if (layout == nullptr || g == nullptr || layout->bytes > k_metal_max_arg_bytes)
        return 0;
    memset(out, 0, layout->bytes);
    for (uint32_t e : layout->entries) {
        const uint32_t id = e & 0xffffu, offset = e >> 16;
        if (id < k_metal_xenos_bindings)
            memcpy(out + offset, &g->values[id], 8);
    }
    return layout->bytes;
}

template <class Cache> bool buffer_resident(Cache &cache, id<MTLBuffer> buffer)
{
    for (uint32_t i = 0; i < cache.resident_count; i++)
        if (cache.resident[i] == buffer)
            return true;
    if (cache.resident_count < 8)
        cache.resident[cache.resident_count++] = buffer;
    return false;
}

void make_resident_render(MetalCommandState &c, id<MTLRenderCommandEncoder> encoder, const Bound &bound)
{
    RenderCache &rc = c.render;
    const MTLRenderStages stages = MTLRenderStageVertex | MTLRenderStageFragment;
    if (const MetalBindGroup *g = bound.groups[0])
        for (uint32_t i = 0; i < k_max_dynamic; i++)
            if (g->buffers[i] != nil && !buffer_resident(rc, g->buffers[i]))
                [encoder useResource:g->buffers[i] usage:MTLResourceUsageRead stages:stages];
    if (MetalBindGroup *g = bound.groups[1]) {
        if (g->resource_count != 0 && (g->resident_serial != rc.serial || g->resident_version != g->version)) {
            [encoder useResources:(const __strong id<MTLResource> *)(const void *)g->resources count:g->resource_count
                            usage:MTLResourceUsageRead stages:stages];
            g->resident_serial = rc.serial;
            g->resident_version = g->version;
        }
    }
}

// ---- render passes ----

// A new render encoder's cache: Metal's defaults (so setting them again is not a redundant call).
void render_cache_reset(MetalCommandState &c, id<MTLRenderCommandEncoder> encoder, uint32_t width, uint32_t height)
{
    RenderCache &rc = c.render;
    rc = RenderCache{};
    rc.encoder = encoder;
    rc.serial = ++c.encoder_serial;
    rc.cull = (int)MTLCullModeNone;
    rc.winding = (int)MTLWindingClockwise;
    rc.fill = (int)MTLTriangleFillModeFill;
    rc.bias = rc.slope = 0.0f;
    rc.stencil_front = rc.stencil_back = 0;
    memset(rc.blend, 0, sizeof(rc.blend));
    rc.viewport = MTLViewport{ 0, 0, (double)width, (double)height, 0, 1 };
    rc.scissor = MTLScissorRect{ 0, 0, width, height };
}

void occlusion_resume(MetalBackend &b, MetalCommandState &c);
void occlusion_suspend(MetalBackend &b, MetalCommandState &c);

void apply_viewport_scissor(MetalBackend &b, MetalCommandState &c, id<MTLRenderCommandEncoder> encoder, bool *empty)
{
    RenderCache &rc = c.render;
    if (memcmp(&rc.viewport, &c.viewport, sizeof(MTLViewport)) != 0) {
        [encoder setViewport:c.viewport];
        rc.viewport = c.viewport;
    }
    // Metal refuses a scissor outside the attachments
    int64_t x0 = c.scissor[0], y0 = c.scissor[1], x1 = x0 + c.scissor[2], y1 = y0 + c.scissor[3];
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > (int64_t)b.rendering_width ? (int64_t)b.rendering_width : x1;
    y1 = y1 > (int64_t)b.rendering_height ? (int64_t)b.rendering_height : y1;
    if (x1 <= x0 || y1 <= y0) {
        *empty = true;
        return;
    }
    MTLScissorRect s = { (NSUInteger)x0, (NSUInteger)y0, (NSUInteger)(x1 - x0), (NSUInteger)(y1 - y0) };
    if (memcmp(&rc.scissor, &s, sizeof(s)) != 0) {
        [encoder setScissorRect:s];
        rc.scissor = s;
    }
}

// HALO3_METAL_LABELS=1: each render encoder is labelled with its size, formats and draws ([vertex hash low 16 bits /
// fragment hash, vertex or index count, instances]) for Metal System Trace / Instruments (profiling only); blit encoders
// list their destination textures. g_debug_label is declared above blit_encoder.
static std::string g_debug_text;
// The open rendering's encoder, made from MetalCommandState::pass when the rendering has none yet; nil outside a
// rendering (also after a helper pass or copy ended it: metal_end_encoders clears MetalBackend::rendering).
id<MTLRenderCommandEncoder> render_encoder(MetalBackend &b, MetalCommandState &c)
{
    if (b.render_encoder != nil || !c.pass_pending)
        return b.render_encoder;
    c.pass_pending = 0;
    if (!b.rendering || !b.recording || b.command_buffer == nil || b.compute_encoder != nil || b.blit_encoder != nil)
        return nil;
    id<MTLRenderCommandEncoder> encoder = metal_new_render_encoder(b, c.pass, c.color_count != 0 ? "render_pass" : "depth_pass");
    if (encoder == nil) {
        metal_log(b, "metal: no render encoder (%ux%u)", b.rendering_width, b.rendering_height);
        return nil;
    }
    b.render_encoder = encoder;
    if (g_debug_label > 0) // relabelled with its draws at op_cmd_end_rendering; kept when a helper or copy ends it
        encoder.label = [NSString stringWithFormat:@"%ux%u c%u d%u (ended by a helper) %s", b.rendering_width,
                                                   b.rendering_height, c.color_formats[0], c.depth_format,
                                                   g_debug_text.substr(0, 200).c_str()];
    render_cache_reset(c, encoder, b.rendering_width, b.rendering_height);
    c.passes++;
    fence_wait_render(c, encoder);
    occlusion_resume(b, c);
    return encoder;
}

void op_cmd_end_rendering(s_gpu_backend *gpu)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (g_debug_label < 0) { const char *e = getenv("HALO3_METAL_LABELS"); g_debug_label = e != nullptr && e[0] != '0' ? 1 : 0; }
    if (b.render_encoder != nil && g_debug_label) {
        char head[96];
        snprintf(head, sizeof(head), "%ux%u c%u d%u ", b.rendering_width, b.rendering_height, c.color_formats[0], c.depth_format);
        b.render_encoder.label = [NSString stringWithUTF8String:(head + g_debug_text).c_str()];
    }
    g_debug_text.clear();
    if (b.render_encoder != nil)
        occlusion_suspend(b, c);
    if (c.pass_pending) {
        c.pass_pending = 0;
        c.passes_skipped++;
    }
    metal_end_encoders(b);
    c.render = RenderCache{};
}

void begin_rendering(s_gpu_backend *gpu, s_gpu_image *const *colors, uint32_t color_count, s_gpu_image *depth,
                     const s_gpu_clear *clear, uint32_t overwritten_slots)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || b.command_buffer == nil)
        return;
    op_cmd_end_rendering(gpu);
    metal_end_encoders(b);
    if (color_count > GPU_MAX_COLOR_ATTACHMENTS)
        color_count = GPU_MAX_COLOR_ATTACHMENTS;
    const uint32_t flags = clear != nullptr ? clear->flags : 0u;
    uint32_t width = 0, height = 0;
    bool sized = false;
    auto cover = [&](const MetalImage *image) {
        if (!sized || image->desc.width < width)
            width = image->desc.width;
        if (!sized || image->desc.height < height)
            height = image->desc.height;
        sized = true;
    };
    MTLRenderPassDescriptor *pass = c.pass;
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        MTLRenderPassColorAttachmentDescriptor *a = pass.colorAttachments[i];
        MetalImage *image = i < color_count && colors[i] != nullptr ? metal_image(colors[i]) : nullptr;
        c.color_formats[i] = image != nullptr ? (uint32_t)image->texture.pixelFormat : 0u;
        if (image == nullptr) {
            a.texture = nil;
            continue;
        }
        cover(image);
        a.texture = image->texture;
        a.level = 0;
        a.slice = 0;
        const bool cleared = (flags & k_gpu_clear_color) != 0 && (clear->color_mask & (1u << i)) != 0;
        const bool discard = ((flags & k_gpu_discard_color) != 0 && (clear->color_mask & (1u << i)) != 0) ||
                             (overwritten_slots & (1u << i)) != 0;
        a.loadAction = cleared ? MTLLoadActionClear : discard ? MTLLoadActionDontCare : MTLLoadActionLoad;
        a.storeAction = MTLStoreActionStore;
        if (cleared)
            a.clearColor = MTLClearColorMake(clear->color[0], clear->color[1], clear->color[2], clear->color[3]);
    }
    MetalImage *d = depth != nullptr ? metal_image(depth) : nullptr;
    const bool depth_aspect = d != nullptr && (d->format.flags & k_metal_format_depth) != 0;
    const bool stencil_aspect = d != nullptr && (d->format.flags & k_metal_format_stencil) != 0;
    pass.depthAttachment.texture = depth_aspect ? d->texture : nil;
    pass.stencilAttachment.texture = stencil_aspect ? d->texture : nil;
    if (d != nullptr)
        cover(d);
    if (depth_aspect) {
        pass.depthAttachment.loadAction = (flags & k_gpu_clear_depth) ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
        pass.depthAttachment.clearDepth = clear != nullptr ? clear->depth : 1.0;
    }
    if (stencil_aspect) {
        pass.stencilAttachment.loadAction = (flags & k_gpu_clear_stencil) ? MTLLoadActionClear : MTLLoadActionLoad;
        pass.stencilAttachment.storeAction = MTLStoreActionStore;
        pass.stencilAttachment.clearStencil = clear != nullptr ? clear->stencil & 0xffu : 0u;
    }
    if (!sized) {
        metal_log(b, "metal: begin rendering without attachments");
        return;
    }
    pass.renderTargetWidth = width;
    pass.renderTargetHeight = height;
    pass.visibilityResultBuffer = c.occlusion[b.frame_index].buffer;
    c.color_count = color_count;
    c.depth_format = depth_aspect ? (uint32_t)d->texture.pixelFormat : 0u;
    c.stencil_format = stencil_aspect ? (uint32_t)d->texture.pixelFormat : 0u;
    b.rendering = 1;
    b.rendering_width = width;
    b.rendering_height = height;
    c.viewport = MTLViewport{ 0, 0, (double)width, (double)height, 0, 1 };
    c.scissor[0] = c.scissor[1] = 0;
    c.scissor[2] = (int32_t)width;
    c.scissor[3] = (int32_t)height;
    // The encoder is made by the pass's first draw or clear (render_encoder): a pass that only loads and stores its
    // attachments and draws nothing (ended by a copy, a helper pass or the next pass) costs no tile load / store of
    // full-size attachments. A pass whose load action clears is made now, as the clear is its whole effect; so is one
    // that draws its load (op_cmd_begin_rendering_with_load).
    c.pass_pending = 1;
    if (flags & (k_gpu_clear_color | k_gpu_clear_depth | k_gpu_clear_stencil))
        render_encoder(b, c);
}

void op_cmd_begin_rendering(s_gpu_backend *gpu, s_gpu_image *const *colors, uint32_t color_count, s_gpu_image *depth,
                            const s_gpu_clear *clear)
{
    begin_rendering(gpu, colors, color_count, depth, clear, 0);
}

void op_cmd_set_viewport(s_gpu_backend *gpu, float x, float y, float width, float height, float min_depth,
                         float max_depth)
{
    MetalCommandState &c = cstate(metal(gpu));
    c.viewport = MTLViewport{ x, y, width, height, min_depth, max_depth };
}

void op_cmd_set_scissor(s_gpu_backend *gpu, int32_t x, int32_t y, uint32_t width, uint32_t height)
{
    MetalCommandState &c = cstate(metal(gpu));
    c.scissor[0] = x;
    c.scissor[1] = y;
    c.scissor[2] = (int32_t)(width > 0x7fffffffu ? 0x7fffffffu : width);
    c.scissor[3] = (int32_t)(height > 0x7fffffffu ? 0x7fffffffu : height);
}

// ---- utility pipelines ----

const char k_utility_source[] = R"(
#include <metal_stdlib>
using namespace metal;
struct H3ClearParams { float4 color; float4 depth; float4 rects[16]; };
struct H3Position { float4 position [[position]]; };
constant float2 k_corners[6] = { float2(0, 0), float2(1, 0), float2(0, 1), float2(0, 1), float2(1, 0), float2(1, 1) };
vertex H3Position h3_util_clear_vs(uint vid [[vertex_id]], constant H3ClearParams &p [[buffer(0)]])
{
    float4 r = p.rects[vid / 6];
    H3Position o;
    o.position = float4(mix(r.xy, r.zw, k_corners[vid % 6]), p.depth.x, 1.0);
    return o;
}
struct H3ClearOut { float4 c0 [[color(0)]]; float4 c1 [[color(1)]]; float4 c2 [[color(2)]]; float4 c3 [[color(3)]]; };
fragment H3ClearOut h3_util_clear_fs(constant H3ClearParams &p [[buffer(0)]])
{
    H3ClearOut o;
    o.c0 = p.color; o.c1 = p.color; o.c2 = p.color; o.c3 = p.color;
    return o;
}
struct H3CopyParams { float4 source; float4 dest; };
struct H3CopyOut { float4 position [[position]]; float2 uv; };
vertex H3CopyOut h3_util_copy_vs(uint vid [[vertex_id]], constant H3CopyParams &p [[buffer(0)]])
{
    float2 c = k_corners[vid % 6];
    H3CopyOut o;
    o.position = float4(mix(p.dest.xy, p.dest.zw, c), 0.0, 1.0);
    o.uv = mix(p.source.xy, p.source.zw, c);
    return o;
}
fragment float4 h3_util_copy_fs(H3CopyOut in [[stage_in]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]])
{
    return t.sample(s, in.uv, level(0));
}
fragment float4 h3_util_copy_depth_fs(H3CopyOut in [[stage_in]], depth2d<float> t [[texture(0)]],
                                      sampler s [[sampler(0)]])
{
    return float4(t.sample(s, in.uv, level(0)));
}
)";

bool utility_ready(MetalBackend &b, MetalCommandState &c)
{
    if (c.utility != nil)
        return true;
    if (c.utility_failed)
        return false;
    NSError *error = nil;
    MTLCompileOptions *options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion3_0;
    c.utility = [b.device newLibraryWithSource:@(k_utility_source) options:options error:&error];
    if (c.utility == nil) {
        c.utility_failed = 1;
        metal_log_error(b, "the utility shaders", error);
        return false;
    }
    for (uint32_t i = 0; i < 4; i++) {
        MTLDepthStencilDescriptor *d = [MTLDepthStencilDescriptor new];
        d.depthCompareFunction = MTLCompareFunctionAlways;
        d.depthWriteEnabled = (i & 1) != 0;
        if (i & 2) {
            MTLStencilDescriptor *s = [MTLStencilDescriptor new];
            s.stencilCompareFunction = MTLCompareFunctionAlways;
            s.depthStencilPassOperation = MTLStencilOperationReplace;
            s.stencilFailureOperation = MTLStencilOperationReplace;
            s.depthFailureOperation = MTLStencilOperationReplace;
            s.readMask = s.writeMask = 0xff;
            d.frontFaceStencil = s;
            d.backFaceStencil = s;
        }
        c.clear_states[i] = [b.device newDepthStencilStateWithDescriptor:d];
    }
    c.no_depth = c.clear_states[0];
    MTLSamplerDescriptor *sd = [MTLSamplerDescriptor new];
    sd.minFilter = sd.magFilter = MTLSamplerMinMagFilterNearest;
    sd.sAddressMode = sd.tAddressMode = MTLSamplerAddressModeClampToEdge;
    c.point_sampler = [b.device newSamplerStateWithDescriptor:sd];
    return true;
}

void set_utility_functions(MetalBackend &b, MetalCommandState &c, uint32_t kind, MTLRenderPipelineDescriptor *d)
{
    if (kind >= k_utility_color_load) {
        const MetalColorLoadFunctions load = metal_color_load_functions(b, kind - k_utility_color_load);
        d.vertexFunction = load.vertex;
        d.fragmentFunction = load.fragment;
        d.label = load.fragment.name;
        return;
    }
    d.vertexFunction = [c.utility newFunctionWithName:kind == 0 ? @"h3_util_clear_vs" : @"h3_util_copy_vs"];
    d.fragmentFunction = [c.utility newFunctionWithName:kind == 0   ? @"h3_util_clear_fs"
                                                        : kind == 1 ? @"h3_util_copy_fs"
                                                                    : @"h3_util_copy_depth_fs"];
}

id<MTLRenderPipelineState> utility_pso(MetalBackend &b, MetalCommandState &c, const UtilityKey &key)
{
    auto found = c.utility_psos.find(key);
    if (found != c.utility_psos.end())
        return found->second;
    if (!utility_ready(b, c))
        return nil;
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    set_utility_functions(b, c, key.kind, d);
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        d.colorAttachments[i].pixelFormat = (MTLPixelFormat)key.colors[i];
        d.colorAttachments[i].writeMask = (key.mask & (1u << i)) ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
    }
    d.depthAttachmentPixelFormat = (MTLPixelFormat)key.depth;
    d.stencilAttachmentPixelFormat = (MTLPixelFormat)key.stencil;
    NSError *error = nil;
    id<MTLRenderPipelineState> pso = [b.device newRenderPipelineStateWithDescriptor:d error:&error];
    if (pso == nil)
        metal_log_error(b, "a utility pipeline", error);
    c.utility_psos.emplace(key, pso);
    return pso;
}

bool integer_pixel_format(uint32_t pixel)
{
    switch ((MTLPixelFormat)pixel) {
    case MTLPixelFormatRGBA8Uint: case MTLPixelFormatRGBA8Sint: case MTLPixelFormatRGB10A2Uint:
    case MTLPixelFormatRG16Uint: case MTLPixelFormatRG16Sint: case MTLPixelFormatRGBA16Uint:
    case MTLPixelFormatRGBA16Sint: case MTLPixelFormatR32Uint: case MTLPixelFormatR32Sint:
    case MTLPixelFormatRG32Uint: case MTLPixelFormatRG32Sint: case MTLPixelFormatRGBA32Uint:
    case MTLPixelFormatRGBA32Sint:
        return true;
    default:
        return false;
    }
}

// Inside a rendering: quads over the rectangles (x0, y0, x1, y1 in pixels; NULL: all) writing the clear values.
void op_cmd_clear_attachments(s_gpu_backend *gpu, const s_gpu_clear *clear, const int32_t *rects, uint32_t rect_count)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    id<MTLRenderCommandEncoder> encoder = render_encoder(b, c);
    if (encoder == nil || clear == nullptr)
        return;
    UtilityKey key = {};
    uint32_t mask = 0;
    if (clear->flags & k_gpu_clear_color)
        for (uint32_t i = 0; i < c.color_count; i++)
            if ((clear->color_mask & (1u << i)) != 0 && c.color_formats[i] != 0) {
                if (integer_pixel_format(c.color_formats[i])) {
                    if (report_once(c.reported_clear))
                        metal_log(b, "metal: clears of integer attachments inside a rendering are skipped");
                    continue;
                }
                mask |= 1u << i;
            }
    const bool depth = (clear->flags & k_gpu_clear_depth) != 0 && c.depth_format != 0;
    const bool stencil = (clear->flags & k_gpu_clear_stencil) != 0 && c.stencil_format != 0;
    if (mask == 0 && !depth && !stencil)
        return;
    key.kind = 0;
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++)
        key.colors[i] = integer_pixel_format(c.color_formats[i]) ? 0u : c.color_formats[i];
    key.mask = mask;
    key.depth = c.depth_format;
    key.stencil = c.stencil_format;
    id<MTLRenderPipelineState> pso = utility_pso(b, c, key);
    if (pso == nil)
        return;
    struct { float color[4]; float depth[4]; float rects[16][4]; } params = {};
    memcpy(params.color, clear->color, sizeof(params.color));
    params.depth[0] = clear->depth;
    const float w = (float)b.rendering_width, h = (float)b.rendering_height;
    uint32_t n = 0;
    auto flush = [&]() {
        if (n == 0)
            return;
        [encoder setVertexBytes:&params length:sizeof(params) atIndex:0];
        [encoder setFragmentBytes:&params length:sizeof(params) atIndex:0];
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 * n];
        n = 0;
    };
    // set what differs from the encoder's state, and leave the cache saying what is set
    RenderCache &rc = c.render;
    if (rc.encoder != encoder)
        render_cache_reset(c, encoder, b.rendering_width, b.rendering_height);
    [encoder setRenderPipelineState:pso];
    rc.pso = pso;
    id<MTLDepthStencilState> ds = c.clear_states[(depth ? 1 : 0) | (stencil ? 2 : 0)];
    if (rc.depth_stencil != ds) {
        [encoder setDepthStencilState:ds];
        rc.depth_stencil = ds;
    }
    const uint32_t reference = clear->stencil & 0xffu;
    if (stencil && (rc.stencil_front != reference || rc.stencil_back != reference)) {
        [encoder setStencilReferenceValue:reference];
        rc.stencil_front = rc.stencil_back = reference;
    }
    if (rc.cull != (int)MTLCullModeNone) {
        [encoder setCullMode:MTLCullModeNone];
        rc.cull = (int)MTLCullModeNone;
    }
    if (rc.fill != (int)MTLTriangleFillModeFill) {
        [encoder setTriangleFillMode:MTLTriangleFillModeFill];
        rc.fill = (int)MTLTriangleFillModeFill;
    }
    if (rc.bias != 0.0f || rc.slope != 0.0f) {
        [encoder setDepthBias:0 slopeScale:0 clamp:0];
        rc.bias = rc.slope = 0.0f;
    }
    const MTLViewport full = { 0, 0, w, h, 0, 1 };
    if (memcmp(&rc.viewport, &full, sizeof(full)) != 0) {
        [encoder setViewport:full];
        rc.viewport = full;
    }
    const MTLScissorRect all = { 0, 0, b.rendering_width, b.rendering_height };
    if (memcmp(&rc.scissor, &all, sizeof(all)) != 0) {
        [encoder setScissorRect:all];
        rc.scissor = all;
    }
    const uint32_t count = rects != nullptr && rect_count != 0 ? rect_count : 1;
    for (uint32_t i = 0; i < count; i++) {
        float x0 = 0, y0 = 0, x1 = w, y1 = h;
        if (rects != nullptr && rect_count != 0) {
            x0 = (float)(rects[4 * i] < 0 ? 0 : rects[4 * i]);
            y0 = (float)(rects[4 * i + 1] < 0 ? 0 : rects[4 * i + 1]);
            x1 = (float)rects[4 * i + 2] > w ? w : (float)rects[4 * i + 2];
            y1 = (float)rects[4 * i + 3] > h ? h : (float)rects[4 * i + 3];
            if (x1 <= x0 || y1 <= y0)
                continue;
        }
        float *r = params.rects[n++];
        r[0] = x0 / w * 2.0f - 1.0f;
        r[1] = 1.0f - y0 / h * 2.0f;
        r[2] = x1 / w * 2.0f - 1.0f;
        r[3] = 1.0f - y1 / h * 2.0f;
        if (n == 16)
            flush();
    }
    flush();
    // the clear's bytes replaced the draws' argument buffers at index 0
    rc.set0_size[0] = rc.set0_size[1] = ~0u;
}

// A draw of the source rectangle into the destination's (scaling, converting formats): a render pass of its own.
bool copy_draw(MetalBackend &b, MetalCommandState &c, MetalImage *source, int32_t sx, int32_t sy, uint32_t w,
               uint32_t h, id<MTLTexture> destination, uint32_t level, uint32_t layer, int32_t dx, int32_t dy,
               uint32_t dw, uint32_t dh)
{
    if (source->texture.textureType != MTLTextureType2D || integer_pixel_format((uint32_t)destination.pixelFormat) ||
        (destination.usage & MTLTextureUsageRenderTarget) == 0)
        return false;
    UtilityKey key = {};
    key.kind = (source->format.flags & k_metal_format_depth) != 0 ? 2u : 1u;
    key.colors[0] = (uint32_t)destination.pixelFormat;
    key.mask = 1;
    id<MTLRenderPipelineState> pso = utility_pso(b, c, key);
    if (pso == nil)
        return false;
    op_cmd_end_rendering(&b.base);
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = destination;
    pass.colorAttachments[0].level = level;
    pass.colorAttachments[0].slice = layer;
    pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> encoder = metal_new_render_encoder(b, pass, "copy_draw");
    if (encoder == nil)
        return false;
    if (g_debug_label > 0)
        encoder.label = [NSString stringWithFormat:@"copy draw %ux%u -> %ux%u f%u -> f%u", w, h, dw, dh,
                                                   (unsigned)source->texture.pixelFormat,
                                                   (unsigned)destination.pixelFormat];
    fence_wait_render(c, encoder);
    const double lw = (double)(destination.width >> level ? destination.width >> level : 1);
    const double lh = (double)(destination.height >> level ? destination.height >> level : 1);
    const float tw = (float)source->texture.width, th = (float)source->texture.height;
    struct { float source[4]; float dest[4]; } params = {
        { sx / tw, sy / th, (sx + (float)w) / tw, (sy + (float)h) / th },
        { (float)(dx / lw * 2.0 - 1.0), (float)(1.0 - dy / lh * 2.0), (float)((dx + dw) / lw * 2.0 - 1.0),
          (float)(1.0 - (dy + dh) / lh * 2.0) },
    };
    [encoder setRenderPipelineState:pso];
    [encoder setViewport:MTLViewport{ 0, 0, lw, lh, 0, 1 }];
    [encoder setVertexBytes:&params length:sizeof(params) atIndex:0];
    // h3_util_copy_depth_fs (key.kind == 2) declares depth2d<float>, which requires the unswizzled depth texture.
    id<MTLTexture> tex = key.kind == 2u ? source->texture
                                        : (source->sampled_texture != nil ? source->sampled_texture : source->texture);
    [encoder setFragmentTexture:tex atIndex:0];
    [encoder setFragmentSamplerState:c.point_sampler atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
    metal_note_shader_work(b, 0);
    [encoder endEncoding];
    return true;
}

bool keeps_every_bit_when_drawn(uint32_t gpu_format)
{
    switch (gpu_format) {
    case k_gpu_format_r8g8b8a8_unorm:
    case k_gpu_format_b8g8r8a8_unorm:
    case k_gpu_format_a2b10g10r10_unorm:
    case k_gpu_format_r16g16b16a16_unorm:
        return true;
    default:
        return false;
    }
}

bool can_load_from(const MetalImage &source, const MetalImage &target, uint32_t mode)
{
    const s_gpu_image_desc &from = source.desc, &to = target.desc;
    return keeps_every_bit_when_drawn(from.format) && keeps_every_bit_when_drawn(to.format) &&
           (mode != k_gpu_color_load_copy || from.format == to.format) && from.width == to.width &&
           from.height == to.height && source.texture.textureType == MTLTextureType2D && from.mip_levels == 1 &&
           from.swizzle == 0 && (source.texture.usage & MTLTextureUsageShaderRead) != 0;
}

bool pass_covers(s_gpu_image *const *colors, uint32_t color_count, const MetalImage *depth, const MetalImage &target)
{
    const auto covers = [&](const MetalImage *attachment) {
        return attachment == nullptr ||
               (attachment->desc.width >= target.desc.width && attachment->desc.height >= target.desc.height);
    };
    for (uint32_t i = 0; i < color_count; i++)
        if (!covers(metal_image(colors[i])))
            return false;
    return covers(depth);
}

bool attaches(s_gpu_image *const *colors, uint32_t color_count, const s_gpu_image *image)
{
    for (uint32_t i = 0; i < color_count; i++)
        if (colors[i] == image)
            return true;
    return false;
}

UtilityKey color_load_key(s_gpu_image *const *colors, uint32_t color_count, const MetalImage *depth,
                          const s_gpu_color_load &load)
{
    UtilityKey key = {};
    key.kind = k_utility_color_load + load.mode;
    key.mask = 1u << load.slot;
    for (uint32_t i = 0; i < color_count; i++)
        key.colors[i] = colors[i] != nullptr ? (uint32_t)metal_image(colors[i])->texture.pixelFormat : 0u;
    if (depth != nullptr && (depth->format.flags & k_metal_format_depth) != 0)
        key.depth = (uint32_t)depth->texture.pixelFormat;
    if (depth != nullptr && (depth->format.flags & k_metal_format_stencil) != 0)
        key.stencil = (uint32_t)depth->texture.pixelFormat;
    return key;
}

uint32_t op_loads_color_inside_pass(s_gpu_backend *gpu, s_gpu_image *const *colors, uint32_t color_count,
                                    s_gpu_image *depth, const s_gpu_color_load *load)
{
    MetalBackend &b = metal(gpu);
    if (!load || !load->source || load->mode > k_gpu_color_load_pwl_encode || load->source == depth ||
        b.occlusion_active || color_count > GPU_MAX_COLOR_ATTACHMENTS || load->slot >= color_count ||
        colors[load->slot] == nullptr || attaches(colors, color_count, load->source))
        return 0;
    const MetalImage &target = *metal_image(colors[load->slot]);
    if (!can_load_from(*metal_image(load->source), target, load->mode) ||
        !pass_covers(colors, color_count, metal_image(depth), target))
        return 0;
    return utility_pso(b, cstate(b), color_load_key(colors, color_count, metal_image(depth), *load)) != nil;
}

void draw_color_load(MetalBackend &b, MetalCommandState &c, id<MTLRenderPipelineState> pso, id<MTLTexture> source,
                     id<MTLTexture> target)
{
    id<MTLRenderCommandEncoder> encoder = render_encoder(b, c);
    if (encoder == nil || pso == nil)
        return;
    [encoder setRenderPipelineState:pso];
    c.render.pso = pso;
    [encoder setDepthStencilState:c.no_depth];
    c.render.depth_stencil = c.no_depth;
    [encoder setFragmentTexture:source atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    metal_note_helper(b, pso.label.UTF8String, source, target);
}

void op_cmd_begin_rendering_with_load(s_gpu_backend *gpu, s_gpu_image *const *colors, uint32_t color_count,
                                      s_gpu_image *depth, const s_gpu_clear *clear, const s_gpu_color_load *load)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    begin_rendering(gpu, colors, color_count, depth, clear, 1u << load->slot);
    const UtilityKey key = color_load_key(colors, color_count, metal_image(depth), *load);
    draw_color_load(b, c, utility_pso(b, c, key), metal_image(load->source)->texture,
                    metal_image(colors[load->slot])->texture);
}

// ---- copies ----

void op_cmd_copy_image(s_gpu_backend *gpu, s_gpu_image *source_handle, int32_t sx, int32_t sy, uint32_t width,
                       uint32_t height, s_gpu_image *destination_handle, uint32_t level, uint32_t layer, int32_t dx,
                       int32_t dy, uint32_t dst_width, uint32_t dst_height)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || source_handle == nullptr || destination_handle == nullptr || width == 0 || height == 0)
        return;
    MetalImage *source = metal_image(source_handle), *destination = metal_image(destination_handle);
    const uint32_t dw = dst_width != 0 ? dst_width : width, dh = dst_height != 0 ? dst_height : height;
    const uint32_t mip_w = destination->desc.width >> level ? destination->desc.width >> level : 1;
    const uint32_t mip_h = destination->desc.height >> level ? destination->desc.height >> level : 1;
    const bool in_bounds = sx >= 0 && sy >= 0 && (uint64_t)sx + width <= source->desc.width &&
                           (uint64_t)sy + height <= source->desc.height && dx >= 0 && dy >= 0 &&
                           (uint64_t)dx + dw <= mip_w && (uint64_t)dy + dh <= mip_h;
    if (source->texture.pixelFormat == destination->texture.pixelFormat && dw == width && dh == height && in_bounds) {
        end_rendering_for_transfer(b, c);
        id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, source->texture, destination->texture);
        if (blit == nil)
            return;
        [blit copyFromTexture:source->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(sx, sy, 0)
                   sourceSize:MTLSizeMake(width, height, 1) toTexture:destination->texture destinationSlice:layer
             destinationLevel:level destinationOrigin:MTLOriginMake(dx, dy, 0)];
        blit_wrote_texture(c);
        return;
    }
    if (copy_draw(b, c, source, sx, sy, width, height, destination->texture, level, layer, dx, dy, dw, dh))
        return;
    // the destination cannot be drawn into: draw into a scratch target and copy that
    if (!integer_pixel_format((uint32_t)destination->texture.pixelFormat) &&
        (destination->format.flags & (k_metal_format_depth | k_metal_format_compressed)) == 0) {
        MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:destination->texture.pixelFormat
                                                                                     width:dw height:dh mipmapped:NO];
        d.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        d.storageMode = MTLStorageModePrivate;
        id<MTLTexture> scratch = [b.device newTextureWithDescriptor:d];
        if (scratch != nil && copy_draw(b, c, source, sx, sy, width, height, scratch, 0, 0, 0, 0, dw, dh)) {
            metal_retire_object(b, scratch);
            id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, scratch, destination->texture);
            [blit copyFromTexture:scratch sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
                       sourceSize:MTLSizeMake(dw, dh, 1) toTexture:destination->texture destinationSlice:layer
                 destinationLevel:level destinationOrigin:MTLOriginMake(dx, dy, 0)];
            blit_wrote_texture(c);
            return;
        }
    }
    if (report_once(c.reported_copy))
        metal_log(b, "metal: a converting copy from %s to %s is not supported (skipped)",
                  gpu_format_name(source->desc.format), gpu_format_name(destination->desc.format));
}

void op_cmd_copy_depth(s_gpu_backend *gpu, s_gpu_image *source_handle, int32_t sx, int32_t sy, uint32_t width,
                       uint32_t height, s_gpu_image *destination_handle, int32_t dx, int32_t dy)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || source_handle == nullptr || destination_handle == nullptr || width == 0 || height == 0)
        return;
    MetalImage *source = metal_image(source_handle), *destination = metal_image(destination_handle);
    if (source->texture.pixelFormat != destination->texture.pixelFormat) {
        metal_log(b, "metal: cmd_copy_depth needs two depth images of one format (%u, %u)", source->desc.format,
                  destination->desc.format);
        return;
    }
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, source->texture, destination->texture);
    if (blit == nil)
        return;
    // depth and stencil (Depth32Float_Stencil8 copies both where both images have them)
    [blit copyFromTexture:source->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(sx, sy, 0)
               sourceSize:MTLSizeMake(width, height, 1) toTexture:destination->texture destinationSlice:0
         destinationLevel:0 destinationOrigin:MTLOriginMake(dx, dy, 0)];
    blit_wrote_texture(c);
}

void op_cmd_copy_rects(s_gpu_backend *gpu, s_gpu_image *source_handle, s_gpu_image *destination_handle,
                       const s_gpu_copy_rect *rects, uint32_t count)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || source_handle == nullptr || destination_handle == nullptr || source_handle == destination_handle ||
        count == 0)
        return;
    MetalImage *source = metal_image(source_handle), *destination = metal_image(destination_handle);
    if (source->texture.pixelFormat != destination->texture.pixelFormat) {
        metal_log(b, "metal: cmd_copy_rects needs two images of one format (%u, %u)", source->desc.format,
                  destination->desc.format);
        return;
    }
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = nil;
    for (uint32_t i = 0; i < count; i++) {
        const s_gpu_copy_rect &r = rects[i];
        int64_t sx = r.source_x, sy = r.source_y, dx = r.destination_x, dy = r.destination_y;
        int64_t w = r.width, h = r.height;
        // clipped to both images
        if (sx < 0) { dx -= sx; w += sx; sx = 0; }
        if (sy < 0) { dy -= sy; h += sy; sy = 0; }
        if (dx < 0) { sx -= dx; w += dx; dx = 0; }
        if (dy < 0) { sy -= dy; h += dy; dy = 0; }
        if (sx + w > (int64_t)source->desc.width) w = (int64_t)source->desc.width - sx;
        if (sy + h > (int64_t)source->desc.height) h = (int64_t)source->desc.height - sy;
        if (dx + w > (int64_t)destination->desc.width) w = (int64_t)destination->desc.width - dx;
        if (dy + h > (int64_t)destination->desc.height) h = (int64_t)destination->desc.height - dy;
        if (w <= 0 || h <= 0)
            continue;
        if (blit == nil && (blit = blit_encoder(b, c, source->texture, destination->texture)) == nil)
            return;
        [blit copyFromTexture:source->texture sourceSlice:0 sourceLevel:0
                 sourceOrigin:MTLOriginMake((NSUInteger)sx, (NSUInteger)sy, 0)
                   sourceSize:MTLSizeMake((NSUInteger)w, (NSUInteger)h, 1) toTexture:destination->texture
             destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake((NSUInteger)dx, (NSUInteger)dy, 0)];
    }
    if (blit != nil)
        blit_wrote_texture(c);
}

void op_cmd_copy_buffer(s_gpu_backend *gpu, s_gpu_buffer *source, uint32_t source_offset, s_gpu_buffer *destination,
                        uint32_t destination_offset, uint32_t size)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || source == nullptr || destination == nullptr || size == 0)
        return;
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, metal_buffer(source)->buffer, metal_buffer(destination)->buffer);
    if (blit == nil)
        return;
    [blit copyFromBuffer:metal_buffer(source)->buffer sourceOffset:source_offset
                toBuffer:metal_buffer(destination)->buffer destinationOffset:destination_offset size:size];
    // The copy is only recorded. CPU inspection cannot prove a vertex range from these bytes.
    metal_buffer(destination)->content_serial = 0;
    blit_done(c, blit);
}

void op_cmd_copy_buffer_to_image(s_gpu_backend *gpu, s_gpu_buffer *buffer, uint32_t offset, uint32_t row_length,
                                 s_gpu_image *image_handle, uint32_t width, uint32_t height, uint32_t x, uint32_t y)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || buffer == nullptr || image_handle == nullptr || width == 0 || height == 0)
        return;
    MetalImage *image = metal_image(image_handle);
    const MetalFormatInfo &f = image->format;
    const uint32_t texels = row_length != 0 ? row_length : width;
    const uint32_t row = (texels + f.block_width - 1) / f.block_width * f.bytes_per_block;
    const uint32_t rows = (height + f.block_height - 1) / f.block_height;
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, metal_buffer(buffer)->buffer, image->texture);
    if (blit == nil)
        return;
    [blit copyFromBuffer:metal_buffer(buffer)->buffer sourceOffset:offset sourceBytesPerRow:row
         sourceBytesPerImage:row * rows sourceSize:MTLSizeMake(width, height, 1) toTexture:image->texture
            destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(x, y, 0)];
    blit_wrote_texture(c);
}

void op_cmd_copy_image_to_buffer(s_gpu_backend *gpu, s_gpu_image *image_handle, uint32_t level, uint32_t layer, int32_t x,
                                 int32_t y, uint32_t width, uint32_t height, s_gpu_buffer *buffer, uint32_t offset)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (!b.recording || image_handle == nullptr || buffer == nullptr || width == 0 || height == 0)
        return;
    MetalImage *image = metal_image(image_handle);
    const MetalFormatInfo &f = image->format;
    const bool depth = (f.flags & k_metal_format_depth) != 0;
    const uint32_t bytes = depth ? 4u : f.bytes_per_block;
    const uint32_t row = (width + f.block_width - 1) / f.block_width * bytes;
    const uint32_t rows = (height + f.block_height - 1) / f.block_height;
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, image->texture, metal_buffer(buffer)->buffer);
    if (blit == nil)
        return;
    [blit copyFromTexture:image->texture sourceSlice:layer sourceLevel:level sourceOrigin:MTLOriginMake(x, y, 0)
               sourceSize:MTLSizeMake(width, height, 1) toBuffer:metal_buffer(buffer)->buffer
        destinationOffset:offset destinationBytesPerRow:row destinationBytesPerImage:row * rows
                  options:depth ? MTLBlitOptionDepthFromDepthStencil : MTLBlitOptionNone];
    metal_buffer(buffer)->content_serial = 0;
    blit_done(c, blit);
}

void op_cmd_readback(s_gpu_backend *gpu, s_gpu_render_target *handle)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    MetalRenderTarget *target = metal_render_target(handle);
    if (!b.recording || target == nullptr)
        return;
    end_rendering_for_transfer(b, c);
    id<MTLBlitCommandEncoder> blit = blit_encoder(b, c, target->color->texture, target->readback->buffer);
    if (blit == nil)
        return;
    [blit copyFromTexture:target->color->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(target->width, target->height, 1) toBuffer:target->readback->buffer
        destinationOffset:0 destinationBytesPerRow:target->readback_row_pitch
  destinationBytesPerImage:target->readback_row_pitch * target->height];
    blit_done(c, blit);
}

// Inside a compute encoder: a barrier between its dispatches. Between encoders the fence (blit / compute work) and
// the hazard tracking of textures and directly bound buffers order the work.
void op_cmd_memory_barrier(s_gpu_backend *gpu)
{
    MetalBackend &b = metal(gpu);
    if (b.compute_encoder != nil)
        [b.compute_encoder memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];
}

void op_cmd_checkpoint(s_gpu_backend *, const void *) {} // caps.checkpoints 0

// ---- binding and drawing ----

void op_cmd_bind_pipeline(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, const s_gpu_graphics_state *)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    const MetalPipeline *p = metal_pipeline(pipeline);
    if (p == nullptr)
        return;
    Bound &bound = p->bind_point == k_gpu_bind_compute ? c.compute : c.graphics;
    if (bound.pipeline == p)
        b.stats.pipelines_skipped++;
    else
        b.stats.pipelines++;
    bound.pipeline = p; // state: the pipeline's own (whole pipelines keyed on the full state)
    c.vertex_input.fetch = nullptr;
}

void op_cmd_xenos_vertex_input(s_gpu_backend *gpu, const xe_vertex_fetch *fetch, uint32_t generation,
                               s_gpu_buffer *const *streams)
{
    MetalVertexInput &input = cstate(metal(gpu)).vertex_input;
    input.fetch = fetch;
    input.generation = generation;
    input.vertex_end = 0;
    memcpy(input.streams, streams, sizeof(input.streams));
}

void bind_group(MetalBackend &b, Bound &bound, uint32_t set, gpu_bind_group group, uint32_t offset_count,
                const uint32_t *offsets)
{
    if (set >= 2)
        return;
    MetalBindGroup *g = group_of(group);
    if (bound.groups[set] == g && (set != 0 || offset_count == 0 ||
                                   memcmp(bound.offsets, offsets, offset_count * sizeof(uint32_t)) == 0)) {
        b.stats.sets_skipped++;
        return;
    }
    b.stats.sets++;
    bound.groups[set] = g;
    if (set == 0) {
        const uint32_t n = offset_count < k_max_dynamic ? offset_count : k_max_dynamic;
        if (n != 0)
            memcpy(bound.offsets, offsets, n * sizeof(uint32_t));
    }
}

Bound &bound_of(MetalCommandState &c, const s_gpu_pipeline *pipeline)
{
    const MetalPipeline *p = metal_pipeline(pipeline);
    return p != nullptr && p->bind_point == k_gpu_bind_compute ? c.compute : c.graphics;
}

void op_cmd_bind_group(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, uint32_t set, gpu_bind_group group,
                       uint32_t offset_count, const uint32_t *offsets)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    bind_group(b, bound_of(c, pipeline), set, group, offset_count, offsets);
}

void op_cmd_bind_group_pair(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, gpu_bind_group group0,
                            uint32_t offset_count0, const uint32_t *offsets0, gpu_bind_group group1)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    Bound &bound = bound_of(c, pipeline);
    bind_group(b, bound, 0, group0, offset_count0, offsets0);
    bind_group(b, bound, 1, group1, 0, nullptr);
}

// Version 2 pack vertex input: no such pipelines on Metal (Xenos shaders fetch their own vertices).
void op_cmd_bind_vertex_buffer(s_gpu_backend *gpu, uint32_t, const s_gpu_buffer *, uint32_t, uint32_t)
{
    MetalBackend &b = metal(gpu);
    if (report_once(cstate(b).reported_vertex))
        metal_log(b, "metal: cmd_bind_vertex_buffer ignored (Xenos shaders fetch by address)");
}

void op_cmd_bind_index_buffer(s_gpu_backend *gpu, const s_gpu_buffer *buffer, uint32_t offset, uint32_t index_type)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    id<MTLBuffer> m = buffer != nullptr ? metal_buffer(buffer)->buffer : nil;
    c.index_source = buffer != nullptr ? metal_buffer(buffer) : nullptr;
    const MTLIndexType type = index_type == k_gpu_index_uint32 ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
    if (c.index_buffer == m && c.index_offset == offset && c.index_type == type) {
        b.stats.index_buffers_skipped++;
        return;
    }
    b.stats.index_buffers++;
    c.index_buffer = m;
    c.index_offset = offset;
    c.index_type = type;
}

// caps.buffer_device_address 1: never called with device addresses (gpu_backend.h).
void op_cmd_xenos_bind_memory(s_gpu_backend *gpu, const s_gpu_pipeline *, s_gpu_buffer *const *, s_gpu_buffer *const *)
{
    MetalBackend &b = metal(gpu);
    if (report_once(cstate(b).reported_memory))
        metal_log(b, "metal: memory views bound for Xenos shaders that read by address (ignored)");
}

bool vertex_buffer_offset(const MetalVertexInput &input, uint32_t stream, NSUInteger *offset)
{
    if (input.streams[stream] == nullptr)
        return false;
    const MetalBuffer &buffer = *metal_buffer(input.streams[stream]);
    const xe_vertex_stream &source = input.fetch->stream[stream];
    const uint64_t address = (uint64_t)source.address_hi << 32 | source.address_lo;
    if (address < buffer.gpu_address || source.size_bytes > buffer.buffer.length ||
        address - buffer.gpu_address > buffer.buffer.length - source.size_bytes)
        return false;
    *offset = (NSUInteger)(address - buffer.gpu_address);
    return true;
}

bool bind_vertex_streams(RenderCache &rc, id<MTLRenderCommandEncoder> encoder, const MetalVertexInput &input,
                         uint32_t streams)
{
    NSUInteger offsets[k_metal_vertex_streams];
    for (uint32_t s = 0; s < k_metal_vertex_streams; s++)
        if ((streams & (1u << s)) != 0 && !vertex_buffer_offset(input, s, &offsets[s]))
            return false;
    for (uint32_t s = 0; s < k_metal_vertex_streams; s++) {
        if ((streams & (1u << s)) == 0)
            continue;
        id<MTLBuffer> buffer = metal_buffer(input.streams[s])->buffer;
        if (rc.vertex_buffers[s] != buffer)
            [encoder setVertexBuffer:buffer offset:offsets[s] atIndex:k_metal_vertex_buffer_base + s];
        else if (rc.vertex_offsets[s] != offsets[s])
            [encoder setVertexBufferOffset:offsets[s] atIndex:k_metal_vertex_buffer_base + s];
        rc.vertex_buffers[s] = buffer;
        rc.vertex_offsets[s] = offsets[s];
    }
    return true;
}

id<MTLRenderPipelineState> draw_pipeline_state(MetalBackend &b, MetalCommandState &c,
                                               id<MTLRenderCommandEncoder> encoder, const MetalPipeline &pipeline)
{
    const MetalFixedPipeline fixed = metal_fixed_pipeline(b, pipeline, c.vertex_input);
    if (fixed.render == nil || !bind_vertex_streams(c.render, encoder, c.vertex_input, fixed.native_streams))
        return pipeline.render;
    uint32_t &draws = fixed.native_streams != 0 ? c.draws_native : c.draws_fixed;
    draws++;
    return fixed.render;
}

// Everything a draw needs set on the render encoder; false when it must be skipped.
bool prepare_draw(MetalBackend &b, MetalCommandState &c, id<MTLRenderCommandEncoder> encoder)
{
    const MetalPipeline *p = c.graphics.pipeline;
    if (p == nullptr || p->render == nil) {
        if (report_once(c.reported_draw))
            metal_log(b, "metal: a draw without a graphics pipeline (skipped)");
        return false;
    }
    // pairs with the release fence the async pipeline worker issues after filling in a skipped pipeline's state
    std::atomic_thread_fence(std::memory_order_acquire);
    RenderCache &rc = c.render;
    if (rc.encoder != encoder) // an encoder this file did not open (cmd_begin_rendering makes them all)
        render_cache_reset(c, encoder, b.rendering_width, b.rendering_height);
    bool empty = false;
    apply_viewport_scissor(b, c, encoder, &empty);
    if (empty)
        return false;
    id<MTLRenderPipelineState> render = draw_pipeline_state(b, c, encoder, *p);
    if (rc.pso != render) {
        [encoder setRenderPipelineState:render];
        rc.pso = render;
    }
    if (rc.depth_stencil != p->depth_stencil && p->depth_stencil != nil) {
        [encoder setDepthStencilState:p->depth_stencil];
        rc.depth_stencil = p->depth_stencil;
    }
    if (rc.cull != (int)p->cull) {
        [encoder setCullMode:p->cull];
        rc.cull = (int)p->cull;
    }
    if (rc.winding != (int)p->winding) {
        [encoder setFrontFacingWinding:p->winding];
        rc.winding = (int)p->winding;
    }
    if (rc.fill != (int)p->fill) {
        [encoder setTriangleFillMode:p->fill];
        rc.fill = (int)p->fill;
    }
    if (rc.bias != p->depth_bias || rc.slope != p->depth_slope) {
        [encoder setDepthBias:p->depth_bias slopeScale:p->depth_slope clamp:0.0f];
        rc.bias = p->depth_bias;
        rc.slope = p->depth_slope;
    }
    if (rc.stencil_front != p->stencil_front || rc.stencil_back != p->stencil_back) {
        [encoder setStencilFrontReferenceValue:p->stencil_front backReferenceValue:p->stencil_back];
        rc.stencil_front = p->stencil_front;
        rc.stencil_back = p->stencil_back;
    }
    if (memcmp(rc.blend, p->blend_constants, sizeof(rc.blend)) != 0) {
        [encoder setBlendColorRed:p->blend_constants[0] green:p->blend_constants[1] blue:p->blend_constants[2]
                            alpha:p->blend_constants[3]];
        memcpy(rc.blend, p->blend_constants, sizeof(rc.blend));
    }
    // argument buffers, per stage
    uint8_t bytes0[64];
    alignas(8) uint8_t bytes1[k_metal_max_arg_bytes];
    for (uint32_t stage = 0; stage < 2; stage++) {
        const uint32_t n0 = build_set0(p->layouts[stage][0], c.graphics, bytes0);
        if (n0 != 0 && (rc.set0_size[stage] != n0 || memcmp(rc.set0[stage], bytes0, n0) != 0)) {
            if (stage == 0)
                [encoder setVertexBytes:bytes0 length:n0 atIndex:0];
            else
                [encoder setFragmentBytes:bytes0 length:n0 atIndex:0];
            memcpy(rc.set0[stage], bytes0, n0);
            rc.set0_size[stage] = n0;
        }
        const MetalArgLayout *l1 = p->layouts[stage][1];
        const MetalBindGroup *g1 = c.graphics.groups[1];
        if (l1 != nullptr && g1 != nullptr &&
            (rc.set1_group[stage] != g1 || rc.set1_version[stage] != g1->version || rc.set1_layout[stage] != l1)) {
            const uint32_t n1 = build_set1(l1, g1, bytes1);
            if (n1 != 0) {
                if (stage == 0)
                    [encoder setVertexBytes:bytes1 length:n1 atIndex:1];
                else
                    [encoder setFragmentBytes:bytes1 length:n1 atIndex:1];
            }
            rc.set1_group[stage] = g1;
            rc.set1_version[stage] = g1->version;
            rc.set1_layout[stage] = l1;
        }
    }
    make_resident_render(c, encoder, c.graphics);
    return true;
}

// ---- tessellated draws (Halo 3's water) ----
//
// The frontend draws the Xenos adaptive triangle patches as Vulkan would (vulkan_device.cpp xenos_draw_tessellated):
// the factor buffer (three float edge factors a patch, in the guest byte order XeSystem.tessellation.z names) bound
// as 32-bit indices, 3 a patch, behind the helper VS (factor + 1, clamped to XeSystem.tessellation.xy) and TCS (guest
// edge 0 is v0 -> v1, 1 is v1 -> v2, 2 is v2 -> v0; outer 0 = guest edge 1, outer 1 = edge 2, outer 2 = edge 0;
// inner = the least edge) (port/tools/xenos_spirv/helpers.odin). Metal's tessellator reads its factors from a buffer:
// this kernel does both helpers' work into MTLTriangleTessellationFactorsHalf records, then drawPatches runs the
// translated TES as the post-tessellation vertex function ([[patch_id]] + XeSystem.vertex.x is the guest patch).
const char k_tess_source[] = R"(
#include <metal_stdlib>
using namespace metal;
struct H3TessFactors { half edge[3]; half inside; }; // MTLTriangleTessellationFactorsHalf
static uint h3_swap(uint w, uint endian)
{
    const uint s8in16 = ((w & 0x00ff00ffu) << 8) | ((w >> 8) & 0x00ff00ffu);
    return endian == 1u ? s8in16 : endian == 2u ? (s8in16 << 16) | (s8in16 >> 16)
         : endian == 3u ? (w << 16) | (w >> 16) : w;
}
// NClamp(factor + 1, min, max): a NaN factor takes the minimum
static float h3_level(uint bits, float4 tess)
{
    const float f = as_type<float>(bits) + 1.0f;
    return isnan(f) ? tess.x : min(max(f, tess.x), tess.y);
}
kernel void h3_tess_factors(device const uint *factors [[buffer(0)]], device const float4 *tess [[buffer(1)]],
                            device H3TessFactors *out [[buffer(2)]], constant uint &patches [[buffer(3)]],
                            uint i [[thread_position_in_grid]])
{
    if (i >= patches)
        return;
    const float4 t = tess[0];
    const uint endian = as_type<uint>(t.z);
    const float e0 = h3_level(h3_swap(factors[3 * i + 0], endian), t);
    const float e1 = h3_level(h3_swap(factors[3 * i + 1], endian), t);
    const float e2 = h3_level(h3_swap(factors[3 * i + 2], endian), t);
    H3TessFactors f;
    f.edge[0] = half(e1);
    f.edge[1] = half(e2);
    f.edge[2] = half(e0);
    f.inside = half(min(min(e0, e1), e2));
    out[i] = f;
}
)";

id<MTLComputePipelineState> tess_pipeline(MetalBackend &b, MetalCommandState &c)
{
    if (c.tess_factors != nil || c.tess_failed)
        return c.tess_factors;
    MTLCompileOptions *options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion3_0;
    options.fastMathEnabled = NO; // NaN factors (NClamp)
    NSError *error = nil;
    id<MTLLibrary> library = [b.device newLibraryWithSource:@(k_tess_source) options:options error:&error];
    id<MTLFunction> function = [library newFunctionWithName:@"h3_tess_factors"];
    if (function != nil)
        c.tess_factors = [b.device newComputePipelineStateWithFunction:function error:&error];
    if (c.tess_factors == nil) {
        c.tess_failed = 1;
        metal_log_error(b, "the tessellation factor kernel", error);
    }
    return c.tess_factors;
}

// Converts `patches` patches of guest factors (the bound index buffer from byte `input_offset`) into Metal's factor
// records at `out`, on a compute encoder ahead of the render encoder that draws them. The rendering stays open: an
// encoder already recording is ended (its attachments stored) and the next one loads them; the water's draw usually
// follows its factor pass's memexport dispatch, so no encoder is open yet and this costs no extra pass. The render
// encoder waits for the fence the kernel updates (the ring chunk is untracked).
bool tess_convert_factors(MetalBackend &b, MetalCommandState &c, uint32_t patches, NSUInteger input_offset,
                          MetalUploadAllocation *out)
{
    id<MTLComputePipelineState> pso = tess_pipeline(b, c);
    const MetalBindGroup *g = c.graphics.groups[0];
    if (pso == nil || g == nullptr || g->buffers[XE_BINDING_SYSTEM] == nil || g->base[XE_BINDING_SYSTEM] == 0)
        return false;
    id<MTLBuffer> system = g->buffers[XE_BINDING_SYSTEM];
    uint64_t address = g->base[XE_BINDING_SYSTEM];
    if (g->dynamic_index[XE_BINDING_SYSTEM] != 0xff)
        address += c.graphics.offsets[g->dynamic_index[XE_BINDING_SYSTEM]];
    if (address < system.gpuAddress || address - system.gpuAddress + sizeof(xe_system) > system.length)
        return false;
    const NSUInteger system_offset = (NSUInteger)(address - system.gpuAddress) + offsetof(xe_system, tessellation);
    if (!metal_upload_alloc(b, (size_t)patches * 8u, 256, out))
        return false;
    const uint32_t width = b.rendering_width, height = b.rendering_height;
    if (b.render_encoder != nil) {
        c.tess_resumed++;
        occlusion_suspend(b, c);
        [b.render_encoder endEncoding];
        b.render_encoder = nil;
        c.render = RenderCache{};
        MTLRenderPassDescriptor *pass = c.pass; // resumed: what the ended encoder drew is loaded back
        for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++)
            if (pass.colorAttachments[i].texture != nil)
                pass.colorAttachments[i].loadAction = MTLLoadActionLoad;
        if (pass.depthAttachment.texture != nil)
            pass.depthAttachment.loadAction = MTLLoadActionLoad;
        if (pass.stencilAttachment.texture != nil)
            pass.stencilAttachment.loadAction = MTLLoadActionLoad;
    }
    c.pass_pending = 0;
    id<MTLComputeCommandEncoder> encoder = compute_encoder(b, c); // ends the other encoders (and b.rendering)
    if (encoder != nil) {
        // earlier dispatches of this encoder (the factor pass's memexport) wrote the factors by address
        [encoder memoryBarrierWithScope:MTLBarrierScopeBuffers];
        [encoder setComputePipelineState:pso];
        c.computing.pso = pso;
        [encoder setBuffer:c.index_buffer offset:input_offset atIndex:0];
        [encoder setBuffer:system offset:system_offset atIndex:1];
        [encoder setBuffer:out->buffer offset:out->offset atIndex:2];
        [encoder setBytes:&patches length:sizeof(patches) atIndex:3];
        [encoder dispatchThreadgroups:MTLSizeMake((patches + 63u) / 64u, 1, 1) threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];
        [encoder updateFence:c.fence];
        c.fence_pending = 1;
        c.dispatches++;
        metal_note_shader_work(b, 0);
    }
    metal_end_encoders(b);
    c.computing = ComputeCache{};
    // the rendering goes on: its next encoder is made from the pass (render_encoder)
    b.rendering = 1;
    b.rendering_width = width;
    b.rendering_height = height;
    c.pass_pending = 1;
    return encoder != nil;
}

// cmd_draw_indexed of a tessellated pipeline: index_count / 3 patches from the bound 32-bit "index" (factor) buffer.
void draw_patches(MetalBackend &b, MetalCommandState &c, uint32_t index_count, uint32_t instance_count,
                  uint32_t first_index, uint32_t first_instance)
{
    const uint32_t patches = index_count / 3u;
    const MetalPipeline *p = c.graphics.pipeline;
    MetalUploadAllocation factors = {};
    const bool open = b.render_encoder != nil || c.pass_pending;
    if (patches == 0 || c.index_type != MTLIndexTypeUInt32 || p == nullptr || p->render == nil || !open || !b.rendering ||
        !tess_convert_factors(b, c, patches, c.index_offset + (NSUInteger)first_index * 4u, &factors)) {
        if (report_once(c.reported_tess))
            metal_log(b, "metal: a tessellated draw without its pipeline, factors or rendering (skipped)");
        c.draws_skipped++;
        return;
    }
    id<MTLRenderCommandEncoder> encoder = render_encoder(b, c);
    if (encoder == nil || !prepare_draw(b, c, encoder)) {
        c.draws_skipped++;
        return;
    }
    c.draws++;
    metal_note_shader_work(b, p->hashes[1]);
    c.tess_draws++;
    c.tess_patches += patches;
    if (g_debug_label > 0 && g_debug_text.size() < 2000) {
        char t[80]; snprintf(t, sizeof(t), "[%llx/%llx p%u i%u]", (unsigned long long)p->hashes[0] & 0xffff,
                             (unsigned long long)p->hashes[1], patches, instance_count);
        g_debug_text += t;
    }
    [encoder setTessellationFactorBuffer:factors.buffer offset:factors.offset instanceStride:0];
    [encoder drawPatches:0 patchStart:0 patchCount:patches patchIndexBuffer:nil patchIndexBufferOffset:0
           instanceCount:instance_count baseInstance:first_instance];
}

bool needs_vertex_end(const MetalCommandState &c)
{
    const MetalPipeline *pipeline = c.graphics.pipeline;
    if (c.vertex_input.fetch == nullptr || pipeline == nullptr || pipeline->render == nil)
        return false;
    std::atomic_thread_fence(std::memory_order_acquire);
    return metal_has_native_elements(*pipeline);
}

MetalIndexRange index_range(MetalCommandState &c, NSUInteger offset, uint32_t count)
{
    const MetalBuffer &buffer = *c.index_source;
    const uint32_t *indices = (const uint32_t *)((const uint8_t *)buffer.contents + offset);
    if (buffer.memory_usage != k_gpu_memory_gpu)
        return metal_index_range(indices, count);
    IndexRangeEntry &entry =
        c.index_ranges[metal_mixed_hash(buffer.content_serial, offset ^ (uint64_t)count << 32) % k_index_range_entries];
    if (entry.serial != buffer.content_serial || entry.offset != offset || entry.count != count)
        entry = {buffer.content_serial, offset, count, metal_index_range(indices, count)};
    return entry.range;
}

uint32_t indexed_vertex_end(MetalCommandState &c, uint32_t count, uint32_t first_index, int32_t vertex_offset)
{
    const NSUInteger offset = c.index_offset + (NSUInteger)first_index * sizeof(uint32_t);
    // A GPU export may still be writing this memory. Use the bounded shader for those indices.
    if (!c.index_source || !c.index_source->contents || !c.index_source->content_serial ||
        (c.index_source->memory_usage == k_gpu_memory_gpu && (c.index_source->usage & k_gpu_buffer_storage)) ||
        offset % sizeof(uint32_t) != 0 ||
        c.index_type != MTLIndexTypeUInt32 || offset + (NSUInteger)count * sizeof(uint32_t) > c.index_buffer.length)
        return 0;
    const MTLPrimitiveType primitive = c.graphics.pipeline->primitive;
    const bool is_strip = primitive == MTLPrimitiveTypeTriangleStrip || primitive == MTLPrimitiveTypeLineStrip;
    return metal_vertex_end(index_range(c, offset, count), vertex_offset, is_strip);
}

void op_cmd_draw(s_gpu_backend *gpu, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex,
                 uint32_t first_instance)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (c.graphics.pipeline != nullptr && c.graphics.pipeline->tessellated) {
        c.draws_skipped++; // patches come from a factor (index) buffer: cmd_draw_indexed
        return;
    }
    if (needs_vertex_end(c) && first_vertex <= UINT32_MAX - vertex_count)
        c.vertex_input.vertex_end = first_vertex + vertex_count;
    id<MTLRenderCommandEncoder> encoder = vertex_count != 0 && instance_count != 0 ? render_encoder(b, c) : nil;
    if (encoder == nil || vertex_count == 0 || instance_count == 0 || !prepare_draw(b, c, encoder)) {
        c.draws_skipped++;
        return;
    }
    c.draws++;
    metal_note_shader_work(b, c.graphics.pipeline->hashes[1]);
    if (g_debug_label > 0 && g_debug_text.size() < 2000) {
        char t[80]; snprintf(t, sizeof(t), "[%llx/%llx n%u i%u]", (unsigned long long)c.graphics.pipeline->hashes[0] & 0xffff,
                             (unsigned long long)c.graphics.pipeline->hashes[1], vertex_count, instance_count);
        g_debug_text += t;
    }
    [encoder drawPrimitives:c.graphics.pipeline->primitive vertexStart:first_vertex vertexCount:vertex_count
              instanceCount:instance_count baseInstance:first_instance];
}

void op_cmd_draw_indexed(s_gpu_backend *gpu, uint32_t index_count, uint32_t instance_count, uint32_t first_index,
                         int32_t vertex_offset, uint32_t first_instance)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    if (c.graphics.pipeline != nullptr && c.graphics.pipeline->tessellated) {
        if (index_count != 0 && instance_count != 0 && c.index_buffer != nil)
            draw_patches(b, c, index_count, instance_count, first_index, first_instance);
        return;
    }
    if (needs_vertex_end(c) && c.index_buffer != nil)
        c.vertex_input.vertex_end = indexed_vertex_end(c, index_count, first_index, vertex_offset);
    id<MTLRenderCommandEncoder> encoder =
        index_count != 0 && instance_count != 0 && c.index_buffer != nil ? render_encoder(b, c) : nil;
    if (encoder == nil || index_count == 0 || instance_count == 0 || c.index_buffer == nil ||
        !prepare_draw(b, c, encoder)) {
        c.draws_skipped++;
        return;
    }
    c.draws++;
    metal_note_shader_work(b, c.graphics.pipeline->hashes[1]);
    const uint32_t size = c.index_type == MTLIndexTypeUInt32 ? 4u : 2u;
    if (g_debug_label > 0 && g_debug_text.size() < 2000) {
        char t[80]; snprintf(t, sizeof(t), "[%llx/%llx x%u i%u]", (unsigned long long)c.graphics.pipeline->hashes[0] & 0xffff,
                             (unsigned long long)c.graphics.pipeline->hashes[1], index_count, instance_count);
        g_debug_text += t;
    }
    [encoder drawIndexedPrimitives:c.graphics.pipeline->primitive indexCount:index_count indexType:c.index_type
                       indexBuffer:c.index_buffer indexBufferOffset:c.index_offset + (NSUInteger)first_index * size
                     instanceCount:instance_count baseVertex:vertex_offset baseInstance:first_instance];
}

void dispatch_groups(s_gpu_backend *gpu, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z,
                     const s_gpu_fp_memexport_range *ranges, uint32_t count)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    const MetalPipeline *p = c.compute.pipeline;
    if (!b.recording || p == nullptr || p->compute == nil || groups_x == 0 || groups_y == 0 || groups_z == 0)
        return;
    if (b.render_encoder != nil || c.pass_pending)
        op_cmd_end_rendering(gpu);
    const bool exporting = ranges && count && count <= 256;
    id<MTLComputeCommandEncoder> encoder = compute_encoder(b, c, exporting);
    if (encoder == nil)
        return;
    if (exporting) {
        // Reuse the frontend's proven export and vertex-fetch byte ranges. The same particle
        // buffer holds many independent systems. Only overlapping reads/writes need a barrier.
        bool hazard = c.range_count + count > 256;
        for (uint32_t i = 0; i < count && !hazard; ++i) {
            const auto &r = ranges[i];
            for (uint32_t j = 0; j < c.range_count; ++j) {
                const auto &pending = c.ranges[j];
                if ((r.write || pending.write) && r.base < pending.end && pending.base < r.end) {
                    hazard = true;
                    break;
                }
            }
        }
        if (hazard) {
            [encoder memoryBarrierWithScope:MTLBarrierScopeBuffers];
            c.range_count = 0;
            c.export_barriers++;
        }
        memcpy(c.ranges + c.range_count, ranges, sizeof(*ranges) * count);
        c.range_count += count;
    }
    ComputeCache &cc = c.computing;
    if (cc.pso != p->compute) {
        [encoder setComputePipelineState:p->compute];
        cc.pso = p->compute;
    }
    uint8_t bytes0[64];
    alignas(8) uint8_t bytes1[k_metal_max_arg_bytes];
    if (const uint32_t n0 = build_set0(p->layouts[0][0], c.compute, bytes0))
        [encoder setBytes:bytes0 length:n0 atIndex:0];
    if (const uint32_t n1 = build_set1(p->layouts[0][1], c.compute.groups[1], bytes1))
        [encoder setBytes:bytes1 length:n1 atIndex:1];
    if (const MetalBindGroup *g = c.compute.groups[0])
        for (uint32_t i = 0; i < k_max_dynamic; i++)
            if (g->buffers[i] != nil && !buffer_resident(cc, g->buffers[i]))
                [encoder useResource:g->buffers[i] usage:MTLResourceUsageRead];
    if (MetalBindGroup *g = c.compute.groups[1])
        if (g->resource_count != 0 && (g->resident_serial != cc.serial || g->resident_version != g->version)) {
            [encoder useResources:(const __strong id<MTLResource> *)(const void *)g->resources count:g->resource_count
                            usage:MTLResourceUsageRead];
            g->resident_serial = cc.serial;
            g->resident_version = g->version;
        }
    c.dispatches++;
    metal_note_shader_work(b, p->hashes[0]);
    [encoder dispatchThreadgroups:MTLSizeMake(groups_x, groups_y, groups_z)
            threadsPerThreadgroup:MTLSizeMake(p->threads, 1, 1)];
    // An export batch publishes one fence when the encoder closes.
    if (!exporting) {
        [encoder updateFence:c.fence];
        c.fence_pending = 1;
    }
}

void op_cmd_dispatch(s_gpu_backend *gpu, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z)
{
    dispatch_groups(gpu, groups_x, groups_y, groups_z, nullptr, 0);
}

// ---- occlusion queries (visibility results) ----

void occlusion_resume(MetalBackend &b, MetalCommandState &c)
{
    OcclusionFrame &f = c.occlusion[b.frame_index];
    if (b.occlusion_active == 0 || c.occlusion_running || b.render_encoder == nil || f.buffer == nil)
        return;
    OcclusionRecord &record = f.records[b.occlusion_active - 1u];
    if (f.slots_used >= k_visibility_slots || record.count >= k_record_slots)
        return; // the rest of its draws go uncounted
    const uint32_t slot = f.slots_used++;
    record.slots[record.count++] = slot;
    [b.render_encoder setVisibilityResultMode:MTLVisibilityResultModeCounting offset:slot * sizeof(uint64_t)];
    c.occlusion_running = 1;
}

void occlusion_suspend(MetalBackend &b, MetalCommandState &c)
{
    if (!c.occlusion_running)
        return;
    if (b.render_encoder != nil)
        [b.render_encoder setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
    c.occlusion_running = 0;
}

int op_occlusion_begin(s_gpu_backend *gpu, uint32_t *out_serial, uint32_t *out_record)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    OcclusionFrame &f = c.occlusion[b.frame_index];
    if (!b.recording || f.buffer == nil || f.records.size() >= k_visibility_slots)
        return 0;
    occlusion_suspend(b, c);
    b.occlusion_active = 0;
    f.records.push_back(OcclusionRecord{});
    b.occlusion_active = (uint32_t)f.records.size();
    occlusion_resume(b, c);
    *out_serial = (uint32_t)f.serial;
    *out_record = b.occlusion_active - 1u;
    return 1;
}

void op_occlusion_end(s_gpu_backend *gpu)
{
    MetalBackend &b = metal(gpu);
    occlusion_suspend(b, cstate(b));
    b.occlusion_active = 0;
}

uint64_t record_samples(const OcclusionFrame &f, const OcclusionRecord &r)
{
    const uint64_t *counters = (const uint64_t *)f.buffer.contents;
    uint64_t total = 0;
    for (uint32_t i = 0; i < r.count; i++)
        total += counters[r.slots[i]];
    return total;
}

int op_occlusion_result(s_gpu_backend *gpu, uint32_t serial, uint32_t record, uint64_t *out_samples)
{
    MetalBackend &b = metal(gpu);
    MetalCommandState &c = cstate(b);
    *out_samples = 0;
    for (uint32_t i = 0; i < b.frame_count; i++) {
        const OcclusionFrame &f = c.occlusion[i];
        if ((uint32_t)f.results_serial == serial && (uint32_t)f.serial != serial)
            return record < f.results.size() ? (*out_samples = f.results[record], 1) : 1;
        if ((uint32_t)f.serial != serial)
            continue;
        if ((b.recording && i == b.frame_index) || b.frame_event.signaledValue < f.serial)
            return 0;
        if (record < f.records.size())
            *out_samples = record_samples(f, f.records[record]);
        return 1;
    }
    return 1; // older than every frame slot
}

} // namespace

// ---- frames ----

void metal_commands_frame_begin(MetalBackend &b, uint32_t slot)
{
    MetalCommandState &c = cstate(b);
    // bind groups of the slot's previous frame, and those freed while it was recorded
    for (MetalBindGroup *g : c.frame_groups[slot])
        c.free_groups.push_back(g);
    c.frame_groups[slot].clear();
    for (MetalBindGroup *g : c.released[slot])
        c.free_groups.push_back(g);
    c.released[slot].clear();
    // occlusion: keep the previous frame's results, start over
    OcclusionFrame &f = c.occlusion[slot];
    if (f.serial != 0 && f.buffer != nil) {
        f.results.resize(f.records.size());
        for (size_t i = 0; i < f.records.size(); i++)
            f.results[i] = record_samples(f, f.records[i]);
        f.results_serial = f.serial;
        memset(f.buffer.contents, 0, (size_t)f.slots_used * sizeof(uint64_t));
    }
    f.records.clear();
    f.slots_used = 0;
    f.serial = b.frame_serial + 1; // the frame about to begin (frame_begin assigns it after this hook)
    c.occlusion_running = 0;
    b.occlusion_active = 0;
    c.render = RenderCache{};
    c.computing = ComputeCache{};
    c.blit = BlitBatch{};
    c.pass_pending = 0;
    // a new command buffer: groups are bound again (frame groups are recycled now); pipelines stay chosen
    c.graphics.groups[0] = c.graphics.groups[1] = nullptr;
    c.compute.groups[0] = c.compute.groups[1] = nullptr;
    c.index_buffer = nil;
    c.index_source = nullptr;
    c.vertex_input.fetch = nullptr;
    c.fence_pending = 0;
    residency_commit(b, c);
}

// HALO3_METAL_CAPTURE_FRAME=N: the drawable of frame N written as a PPM (HALO3_METAL_CAPTURE_PATH, default
// /tmp/halo3_frame_<N>.ppm) once the GPU is done: a screenshot without screen-recording rights (debugging).
static void capture_frame(MetalBackend &b, MetalCommandState &c)
{
    const char *frame = getenv("HALO3_METAL_CAPTURE_FRAME");
    if (frame == nullptr || b.drawable == nil || b.command_buffer == nil)
        return;
    const unsigned long long target = strtoull(frame, nullptr, 10);
    bool wanted = false;
    for (const char *p = frame; p != nullptr && *p != '\0'; p = strchr(p, ',')) {
        if (*p == ',')
            p++;
        if (strtoull(p, nullptr, 10) == b.timings.frames + 1)
            wanted = true;
    }
    (void)target;
    if (!wanted)
        return;
    id<MTLTexture> texture = b.drawable.texture;
    if (texture.pixelFormat != MTLPixelFormatBGRA8Unorm)
        return;
    const uint32_t width = (uint32_t)texture.width, height = (uint32_t)texture.height, pitch = width * 4;
    id<MTLBuffer> buffer = [b.device newBufferWithLength:(size_t)pitch * height options:MTLResourceStorageModeShared];
    if (buffer == nil)
        return;
    op_cmd_end_rendering(&b.base);
    id<MTLBlitCommandEncoder> blit = metal_blit_encoder(b);
    [blit copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(width, height, 1) toBuffer:buffer destinationOffset:0
   destinationBytesPerRow:pitch destinationBytesPerImage:(NSUInteger)pitch * height];
    metal_end_encoders(b);
    char path[512];
    const char *dir = getenv("HALO3_METAL_CAPTURE_PATH");
    snprintf(path, sizeof(path), "%s/halo3_frame_%llu.ppm", dir != nullptr ? dir : "/tmp",
             (unsigned long long)b.timings.frames + 1);
    std::string out = path;
    MetalBackend *backend = &b;
    [b.command_buffer addCompletedHandler:^(id<MTLCommandBuffer>) {
        gpu_write_ppm(out.c_str(), buffer.contents, width, height, pitch, k_gpu_format_b8g8r8a8_unorm);
        metal_log(*backend, "metal: captured %s", out.c_str());
    }];
    (void)c;
}

extern "C" void metal_dispatch_memexport(s_gpu_backend *gpu, uint32_t groups,
                                          const s_gpu_fp_memexport_range *ranges, uint32_t count)
{
    if (!count || count > 256) {
        // Unknown spans are isolated from both neighbours.
        metal_end_encoders(metal(gpu));
        op_cmd_dispatch(gpu, groups, 1, 1);
        metal_end_encoders(metal(gpu));
        return;
    }
    dispatch_groups(gpu, groups, 1, 1, ranges, count);
}

void metal_commands_finish_exports(MetalBackend &b)
{
    if (b.command_state == nullptr)
        return;
    MetalCommandState &c = cstate(b);
    if (c.exporting) {
        [b.compute_encoder updateFence:c.fence];
        c.fence_pending = 1;
        c.range_count = 0;
        c.exporting = false;
        c.computing = ComputeCache{};
    }
}

// End the scene before an optional second command buffer for scanout and readbacks.
// Buffers read through GPU addresses must be resident by the first commit.
void metal_commands_finish_scene(MetalBackend &b)
{
    MetalCommandState &c = cstate(b);
    op_cmd_end_rendering(&b.base);
    c.computing = ComputeCache{};
    c.blit = BlitBatch{};
    residency_commit(b, c);
}

void metal_commands_frame_end(MetalBackend &b, uint32_t)
{
    MetalCommandState &c = cstate(b);
    if (b.stats_log && (b.timings.frames + 1) % 120 == 0)
        metal_log(b, "metal: frame %llu: %u passes (%u empty skipped), %u draws (%u skipped), %u dispatches, %u copies, "
                  "%u pipelines made", (unsigned long long)b.timings.frames + 1, c.passes, c.passes_skipped, c.draws,
                  c.draws_skipped, c.dispatches, c.blits,
                  b.pipelines_created.load());
    if (b.stats_log && (b.timings.frames + 1) % 120 == 0 && c.tess_draws != 0)
        metal_log(b, "metal: frame %llu: %u tessellated draws, %u patches, %u passes resumed for their factors",
                  (unsigned long long)b.timings.frames + 1, c.tess_draws, c.tess_patches, c.tess_resumed);
    if (b.stats_log && (b.timings.frames + 1) % 120 == 0)
        metal_log(b, "metal: frame %llu: vertex fetch: %u native draws, %u fixed, %u generic",
                  (unsigned long long)b.timings.frames + 1, c.draws_native, c.draws_fixed,
                  c.draws - c.draws_native - c.draws_fixed);
    c.draws_native = c.draws_fixed = 0;
    if (b.stats_log && (b.timings.frames + 1) % 120 == 0)
        metal_log(b, "metal: %u export batches, %u intra-batch barriers", c.export_batches, c.export_barriers);
    c.export_batches = c.export_barriers = 0;
    c.passes = c.passes_skipped = c.draws = c.draws_skipped = c.dispatches = c.blits = 0;
    c.tess_draws = c.tess_patches = c.tess_resumed = 0;
    capture_frame(b, c);
    c.pass_pending = 0; // a rendering left open without draws: nothing to encode
    if (b.render_encoder != nil)
        occlusion_suspend(b, c);
    b.occlusion_active = 0;
    residency_commit(b, c);
}

id<MTLComputeCommandEncoder> metal_commands_helper_compute_encoder(MetalBackend &b)
{
    MetalCommandState &c = cstate(b);
    end_rendering_for_transfer(b, c);
    id<MTLComputeCommandEncoder> encoder = compute_encoder(b, c);
    if (encoder != nil)
        c.computing.pso = nil; // helper passes bind their own pipeline; force cmd_dispatch to rebind
    return encoder;
}

void metal_commands_shutdown(MetalBackend &b)
{
    MetalCommandState *c = b.command_state;
    if (c == nullptr)
        return;
    std::unordered_set<MetalBindGroup *> all;
    for (MetalBindGroup *g : c->free_groups) all.insert(g);
    for (MetalBindGroup *g : c->cached_groups) all.insert(g);
    for (uint32_t i = 0; i < GPU_FRAMES_MAX; i++) {
        for (MetalBindGroup *g : c->frame_groups[i]) all.insert(g);
        for (MetalBindGroup *g : c->released[i]) all.insert(g);
    }
    for (MetalBindGroup *g : all)
        delete g;
    if (c->residency != nil)
        [b.queue removeResidencySet:(id<MTLResidencySet>)c->residency];
    b.command_state = nullptr;
    delete c;
}

void metal_commands_fill_ops(s_gpu_backend_ops &o)
{
    o.bind_group_allocate = op_bind_group_allocate;
    o.bind_group_free = op_bind_group_free;
    o.bind_groups_reset_cached = op_bind_groups_reset_cached;
    o.bind_write_buffer = op_bind_write_buffer;
    o.bind_write_image = op_bind_write_image;
    o.bind_write_sampler = op_bind_write_sampler;
    o.bind_write_textures = op_bind_write_textures;
    o.cmd_begin_rendering = op_cmd_begin_rendering;
    o.cmd_end_rendering = op_cmd_end_rendering;
    o.cmd_clear_attachments = op_cmd_clear_attachments;
    o.cmd_copy_image = op_cmd_copy_image;
    o.cmd_copy_depth = op_cmd_copy_depth;
    o.cmd_copy_rects = op_cmd_copy_rects;
    o.cmd_set_viewport = op_cmd_set_viewport;
    o.cmd_set_scissor = op_cmd_set_scissor;
    o.cmd_bind_pipeline = op_cmd_bind_pipeline;
    o.cmd_bind_group = op_cmd_bind_group;
    o.cmd_bind_group_pair = op_cmd_bind_group_pair;
    o.cmd_bind_vertex_buffer = op_cmd_bind_vertex_buffer;
    o.cmd_bind_index_buffer = op_cmd_bind_index_buffer;
    o.cmd_xenos_bind_memory = op_cmd_xenos_bind_memory;
    o.cmd_xenos_vertex_input = op_cmd_xenos_vertex_input;
    o.cmd_draw = op_cmd_draw;
    o.loads_color_inside_pass = op_loads_color_inside_pass;
    o.cmd_begin_rendering_with_load = op_cmd_begin_rendering_with_load;
    o.cmd_draw_indexed = op_cmd_draw_indexed;
    o.cmd_dispatch = op_cmd_dispatch;
    o.cmd_memory_barrier = op_cmd_memory_barrier;
    o.cmd_copy_buffer = op_cmd_copy_buffer;
    o.cmd_copy_buffer_to_image = op_cmd_copy_buffer_to_image;
    o.cmd_copy_image_to_buffer = op_cmd_copy_image_to_buffer;
    o.cmd_readback = op_cmd_readback;
    o.cmd_checkpoint = op_cmd_checkpoint;
    o.occlusion_begin = op_occlusion_begin;
    o.occlusion_end = op_occlusion_end;
    o.occlusion_result = op_occlusion_result;
    // buffers the Xenos shaders reach by address join one residency set (wrapping metal_resources.mm's ops)
    g_buffer_destroy = o.buffer_destroy;
    g_buffer_retire = o.buffer_retire;
    g_buffer_device_address = o.buffer_device_address;
    if (g_buffer_destroy != nullptr && g_buffer_retire != nullptr && g_buffer_device_address != nullptr) {
        o.buffer_destroy = op_buffer_destroy;
        o.buffer_retire = op_buffer_retire;
        o.buffer_device_address = op_buffer_device_address;
    }
}
