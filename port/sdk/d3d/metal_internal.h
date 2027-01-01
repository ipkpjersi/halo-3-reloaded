// port/sdk/d3d: the private header of the native Metal backend (macOS, Apple Silicon). Objective-C++ with ARC
// (-fobjc-arc, every port/sdk/d3d/metal_*.mm). This header is the coordination contract between the Metal files:
//
//   metal_backend.mm    creation, caps, the backend ops, frames, the upload ring, retirement, the ops table,
//                       and the default surface / swapchain ops
//   metal_resources.mm  buffers, images and their views, samplers, the e_gpu_format map, render targets
//   metal_pipeline.mm   shader modules, Xenos layout, pipelines, pipeline libraries, pipeline cache
//   metal_commands.mm   bind groups, every cmd_* recording op except the helper passes, occlusion queries
//   metal_present.mm    the helper compute passes, cmd_blit_to_swapchain, presentation (may override the
//                       default surface / swapchain ops of metal_backend.mm)
//
// The ops table is built in metal_backend.mm: the core ops, then metal_resources_fill_ops, then metal_pipeline_,
// metal_commands_ and metal_present_fill_ops in that order (a later fill may override an earlier entry).
//
// Threading follows gpu_backend.h: one recording thread; resource creation (buffers, images, views, samplers,
// modules, pipelines) may run on prewarm workers and only touches state guarded by the locks below.
//
// Performance contract (target: an M1 MacBook Air, 7-core GPU, 8 GB unified memory, at 2560x1600).
// Every Metal file keeps to it:
//   - no MTLBuffer / MTLTexture / descriptor allocation per draw: per-frame data comes from the slot's rings
//     (metal_upload_alloc, metal_staging_alloc), which keep their chunks across frames and trim unused ones;
//   - no per-draw Objective-C churn: depth-stencil and sampler states come from caches keyed by value
//     (metal_depth_stencil_state, sampler_create), pass / pipeline descriptors are reused, and each frame runs inside
//     one autorelease pool pushed by frame_begin and popped by frame_end;
//   - frame command buffers do not retain the resources they reference (commandBufferWithDescriptor, unretained):
//     lifetimes are the seam's (destroy once the GPU is done; retire otherwise);
//   - frames_in_flight 3, paced by one MTLSharedEvent (the frame serial); waitUntilCompleted only off the hot path
//     (immediate submits outside a frame, wait_idle, destroy);
//   - image uploads inside a frame go through the staging ring into one blit encoder per frame, on a command buffer
//     committed ahead of the frame's commands (textures are hazard-tracked, so the frame's reads follow the blits);
//   - all buffers are MTLStorageModeShared (zero-copy CPU writes); textures are private.
// Timing counters (CPU record / wait / frame interval, GPU time from GPUStartTime / GPUEndTime) are kept per frame:
// get_stats reports gpu_frame_ms, metal_gpu_frame_timings the rest, and HALO3_METAL_STATS=1 logs them every 120
// frames with the frame-time distribution (avg fps, 1% low, max, frames over 20 / 33 ms, present intervals);
// HALO3_METAL_STATS_FILE=path appends one CSV line per frame (frame, cpu_ms, gpu_ms, present_interval_ms, ...).
// HALO3_METAL_COLOR_LOAD=1 / =0 forces on or off that a target whose pixels live in another image (the other view of a
// gamma target, the texture a resolve handed them to) gets them from the first draw of the pass that uses it instead of
// a helper kernel or a copy before that pass (vulkan_device.cpp ensure_pass). Enabled by default.
// HALO3_METAL_PASS_TRACE=N logs per-pass GPU timing every Nth frame on supported devices.
//
// Retirement is keyed to command buffer completion, not to the frame event: an object retired while frame S is
// recorded (or after S was submitted) is released at the first frame_begin after S's command buffer COMPLETED
// (MetalBackend::completed_serial, set by the completion handler). The frame event is signalled by the GPU before
// the command buffer completes, so releasing on it frees objects the Metal debug layer still counts as in use.
//
// Frame pacing (metal_present_pacing in metal_backend.mm): with a frame rate cap (port_vk_frame_rate) that
// divides the display's refresh, frames are presented with display sync and presentDrawable:afterMinimumDuration:
// (cap's period minus a quarter refresh), so each frame stays on screen for the same number of refreshes;
// HALO3_METAL_PACING=0 restores the plain present with displaySyncEnabled from the vsync setting.
#include <deque>
#ifndef PORT_D3D_METAL_INTERNAL_H
#define PORT_D3D_METAL_INTERNAL_H

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <Foundation/Foundation.h>
#include "gpu_backend.h"
#include <atomic>
#include <stddef.h>
#include <stdint.h>
#include <os/lock.h>
#include <vector>

// ---- limits ----

constexpr uint32_t k_metal_frames_default = 3;           // create_info.frames_in_flight 0 (3 frames in flight)
constexpr uint32_t k_metal_frames_min = 2;               // frames_in_flight is clamped to 2..3
constexpr uint32_t k_metal_frames_max = 3;
constexpr size_t k_metal_upload_chunk = 4u << 20;        // upload ring chunk (per slot; more chunks when a frame needs)
constexpr size_t k_metal_staging_chunk = 8u << 20;       // staging ring chunk (per slot) for in-frame image uploads
constexpr uint32_t k_metal_uniform_alignment = 256;      // caps.uniform_offset_alignment
constexpr uint32_t k_metal_wait_timeout_ms = 10000;      // a frame not done after this is taken as device loss

// ---- handle tables (gpu_view, gpu_sampler) ----

// 64-bit typed handles mapped to objects: generation << 32 | (slot index + 1), so 0 is never a live handle and a
// handle whose slot was freed (and maybe reused) is refused. Insert / remove take the lock; find is lock-free (the
// chunk pointers are published once and never move; the caller must not look up a handle it is destroying).
template <class Entry> struct MetalHandleTable {
    static constexpr uint32_t k_chunk_bits = 12;
    static constexpr uint32_t k_chunk_size = 1u << k_chunk_bits;  // slots per chunk
    static constexpr uint32_t k_max_chunks = 256;                 // 1M live handles at most
    struct Slot {
        Entry entry;              // the object(s) of the handle (ARC-managed members are released on remove)
        uint32_t generation = 1;  // bumped on remove: stale handles stop matching
        uint32_t next_free = 0;   // free list link (slot index + 1; 0 ends the list)
        uint32_t live = 0;        // nonzero while a handle refers to the slot
    };
    std::atomic<Slot *> chunks[k_max_chunks] = {};  // slot storage, allocated chunk by chunk
    uint32_t used = 0;                               // slots ever handed out (high-water mark)
    uint32_t free_head = 0;                          // first free slot (index + 1; 0: none)
    uint32_t live_count = 0;                         // handles currently live
    os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;       // guards insert / remove / clear

    ~MetalHandleTable() { clear(); }

    Slot *slot(uint32_t index) const
    {
        Slot *chunk = chunks[index >> k_chunk_bits].load(std::memory_order_acquire);
        return chunk != nullptr ? &chunk[index & (k_chunk_size - 1)] : nullptr;
    }
    // A new handle for `entry`; 0 when the table is full.
    uint64_t insert(const Entry &entry)
    {
        os_unfair_lock_lock(&lock);
        uint32_t index;
        if (free_head != 0) {
            index = free_head - 1;
            free_head = slot(index)->next_free;
        } else {
            if (used >= k_chunk_size * k_max_chunks) {
                os_unfair_lock_unlock(&lock);
                return 0;
            }
            index = used++;
            if (chunks[index >> k_chunk_bits].load(std::memory_order_relaxed) == nullptr)
                chunks[index >> k_chunk_bits].store(new Slot[k_chunk_size](), std::memory_order_release);
        }
        Slot *s = slot(index);
        s->entry = entry;
        s->live = 1;
        s->next_free = 0;
        live_count++;
        const uint64_t handle = (uint64_t)s->generation << 32 | (uint64_t)(index + 1);
        os_unfair_lock_unlock(&lock);
        return handle;
    }
    // The entry of a live handle, NULL for 0 or a stale handle.
    Entry *find(uint64_t handle) const
    {
        const uint32_t index = (uint32_t)handle;
        if (index == 0 || index > k_chunk_size * k_max_chunks)
            return nullptr;
        Slot *s = slot(index - 1);
        return s != nullptr && s->live && s->generation == (uint32_t)(handle >> 32) ? &s->entry : nullptr;
    }
    // Frees a handle (its entry is reset to Entry{}); false when it was not live.
    bool remove(uint64_t handle)
    {
        os_unfair_lock_lock(&lock);
        Entry *e = find(handle);
        if (e == nullptr) {
            os_unfair_lock_unlock(&lock);
            return false;
        }
        const uint32_t index = (uint32_t)handle - 1;
        Slot *s = slot(index);
        s->entry = Entry{};
        s->live = 0;
        if (++s->generation == 0)
            s->generation = 1;
        s->next_free = free_head;
        free_head = index + 1;
        live_count--;
        os_unfair_lock_unlock(&lock);
        return true;
    }
    // Drops every slot (the backend's destruction).
    void clear()
    {
        os_unfair_lock_lock(&lock);
        for (uint32_t c = 0; c < k_max_chunks; c++) {
            Slot *chunk = chunks[c].exchange(nullptr);
            delete[] chunk;
        }
        used = free_head = live_count = 0;
        os_unfair_lock_unlock(&lock);
    }
};

// ---- formats (metal_resources.mm) ----

enum e_metal_format_flags : uint32_t {
    k_metal_format_exact = 1u << 0,       // the Metal format holds the e_gpu_format bit for bit
    k_metal_format_approx = 1u << 1,      // no Metal equivalent: the nearest format (logged once when used)
    k_metal_format_swap_rb = 1u << 2,     // texels are stored with R and B exchanged: views swizzle them back
    k_metal_format_expand_rgb32 = 1u << 3,// 3 x 32-bit texels stored as 4 x 32-bit (uploads expand, alpha 1)
    k_metal_format_compressed = 1u << 4,  // BC block format
    k_metal_format_depth = 1u << 5,       // has a depth aspect
    k_metal_format_stencil = 1u << 6,     // has a stencil aspect
    k_metal_format_integer = 1u << 7,     // UINT / SINT (no filtering or blending)
    k_metal_format_srgb = 1u << 8,        // sRGB encoded
    k_metal_format_float32 = 1u << 9,     // 32-bit float channels (filtering needs supports32BitFloatFiltering)
    k_metal_format_packed16 = 1u << 10,   // 16-bit packed (B5G6R5 / ABGR4 / BGR5A1): no shader writes
};

struct MetalFormatInfo {
    MTLPixelFormat pixel;       // the Metal pixel format (MTLPixelFormatInvalid for undefined)
    uint32_t flags;             // e_metal_format_flags
    uint32_t block_width;       // 4 for BC, 1 otherwise
    uint32_t block_height;
    uint32_t bytes_per_block;   // of the Metal texel / block (16 for expand_rgb32; 8 for Depth32Float_Stencil8)
    uint32_t source_bytes;      // of the e_gpu_format's texel / block as the frontend uploads it (12 for rgb32)
};

// The Metal format of every e_gpu_format (all 67; out of range: the undefined entry).
const MetalFormatInfo &metal_format_info(uint32_t gpu_format);
// metal_format_info(gpu_format).pixel.
MTLPixelFormat metal_format(uint32_t gpu_format);
// A view's channel mapping: GPU_SWIZZLE / e_gpu_swizzle (0 identity) composed with the format's swap_rb.
MTLTextureSwizzleChannels metal_swizzle(uint32_t gpu_swizzle, uint32_t format_flags);

// ---- resources (metal_resources.mm) ----

// s_gpu_buffer. Every buffer is MTLStorageModeShared (unified memory): upload / download are memcpy.
struct MetalBuffer {
    id<MTLBuffer> buffer;       // the Metal buffer
    uint32_t size;              // bytes asked for
    uint32_t usage;             // e_gpu_buffer_usage bits
    uint32_t memory_usage;      // e_gpu_memory_usage
    void *contents;             // buffer.contents (always valid: shared storage)
    uint64_t gpu_address;       // buffer.gpuAddress (Metal 3 argument buffers / caps.buffer_device_address)
    uint64_t content_serial;
};

uint64_t next_content_serial();

// One entry of the gpu_view table.
struct MetalViewEntry {
    id<MTLTexture> texture;     // what a shader binds: the image's texture or a texture view of it
    struct MetalImage *image;   // the image it views (not owned)
};

// One entry of the gpu_sampler table.
struct MetalSamplerEntry {
    id<MTLSamplerState> sampler; // created with supportArgumentBuffers = YES (sampler.gpuResourceID is valid)
    float mip_lod_bias;          // s_gpu_sampler_desc.mip_lod_bias: applied by the sampler on macOS 26+
};

// s_gpu_image.
struct MetalImage {
    id<MTLTexture> texture;     // the image: type from desc (2D, 2DArray, 3D, Cube, CubeArray), all mips / layers
    s_gpu_image_desc desc;      // as created (usage 0 resolved to sampled | transfer_dst)
    MetalFormatInfo format;     // metal_format_info(desc.format)
    gpu_view view;              // image_view: own type, desc.swizzle (+ swap_rb)
    id<MTLTexture> view_texture;
    gpu_view sampled_view;      // image_sampled_view: == view, except depth images: depth aspect with RRRR swizzle
    id<MTLTexture> sampled_texture;
    gpu_view array_view;        // image_array_view: a 2D array view of a 2D image (made on first use)
    id<MTLTexture> array_texture;
    gpu_view swizzled_view;     // image_swizzled_view: the one other swizzle allowed (made on first use)
    uint32_t swizzled_swizzle;  // its GPU_SWIZZLE
    id<MTLTexture> swizzled_texture;
    uint32_t mip0_uploaded;     // nonzero once mip level 0 has been uploaded directly (not synthesized from mip 1)
};

// s_gpu_render_target.
struct MetalRenderTarget {
    MetalImage *color;          // color image (sampled, copyable, color attachment, storage with the flag)
    MetalImage *depth;          // caps.depth_stencil_format image, NULL without k_gpu_render_target_depth
    MetalBuffer *readback;      // k_gpu_memory_readback buffer, readback_row_pitch * height bytes (cmd_readback)
    uint32_t width;
    uint32_t height;
    uint32_t readback_row_pitch;// bytes per row in readback (multiple of 256)
};

// Fills the 12 ops of buffers and the image / sampler / render target ops, format_storage and
// format_blendable_filterable (strong, metal_resources.mm).
void metal_resources_fill_ops(s_gpu_backend_ops &ops);
// Lookups for the sibling files (NULL / nil for GPU_NULL_HANDLE or a stale handle).
MetalViewEntry *metal_view_entry(const struct MetalBackend &b, gpu_view view);
id<MTLTexture> metal_view_texture(const struct MetalBackend &b, gpu_view view);
MetalSamplerEntry *metal_sampler_entry(const struct MetalBackend &b, gpu_sampler sampler);
id<MTLSamplerState> metal_sampler_state(const struct MetalBackend &b, gpu_sampler sampler);
// The depth-stencil state of a graphics state's depth / stencil fields (depth_test, depth_write, depth_compare,
// stencil_test, stencil_front / _back without reference), from a cache keyed by value: no Objective-C allocation
// once a combination has been seen. Any thread. The stencil reference is dynamic (setStencilReferenceValue).
id<MTLDepthStencilState> metal_depth_stencil_state(struct MetalBackend &b, const s_gpu_graphics_state &state);
// The backend's state caches (samplers, depth-stencil), created with the backend / freed with it.
struct MetalStateCaches;
MetalStateCaches *metal_state_caches_create();
void metal_state_caches_destroy(MetalStateCaches *caches);
// The opaque objects' casts.
inline MetalBuffer *metal_buffer(s_gpu_buffer *b) { return reinterpret_cast<MetalBuffer *>(b); }
inline const MetalBuffer *metal_buffer(const s_gpu_buffer *b) { return reinterpret_cast<const MetalBuffer *>(b); }
inline MetalImage *metal_image(s_gpu_image *i) { return reinterpret_cast<MetalImage *>(i); }
inline const MetalImage *metal_image(const s_gpu_image *i) { return reinterpret_cast<const MetalImage *>(i); }
inline MetalRenderTarget *metal_render_target(s_gpu_render_target *t) { return reinterpret_cast<MetalRenderTarget *>(t); }
inline const MetalRenderTarget *metal_render_target(const s_gpu_render_target *t)
{
    return reinterpret_cast<const MetalRenderTarget *>(t);
}

// ---- frames and the backend (metal_backend.mm) ----

// Something to destroy once the command buffers that may reference it have completed (gpu_*_retire,
// pipeline_replace, overflow uploads): `serial` is the frame serial of the last command buffer that may use it.
struct MetalRetired {
    void (*destroy)(struct MetalBackend &b, void *object); // called on the recording thread at a frame_begin
    void *object;
    uint64_t serial;
};
struct MetalRetiredObject {
    id object;                  // Objective-C object kept alive until frame `serial` completed
    uint64_t serial;
};
// Per-frame timing history for the HALO3_METAL_STATS distribution and HALO3_METAL_STATS_FILE (metal_backend.mm).
struct MetalFrameHistory;

// A per-slot linear allocator over shared MTLBuffer chunks. Chunks are kept across frames (no allocation in the
// steady state); on reset, chunks the slot's previous frame did not reach and oversized chunks are released.
struct MetalRing {
    std::vector<id<MTLBuffer>> chunks;  // shared, write-combined (CPU writes only)
    size_t chunk_size = 0;              // size of a regular chunk (k_metal_upload_chunk / k_metal_staging_chunk)
    uint32_t current = 0;               // chunk being filled
    size_t cursor = 0;                  // bytes used of chunks[current]
    size_t used = 0;                    // bytes handed out since the reset (statistics)
};

// A slot can be reused before its completion handler runs. Publish the original
// serial and duration together so an old completion cannot time the new frame.
struct MetalGpuSample {
    uint32_t serial;
    float ms;
};

// One frame slot of the ring.
struct MetalFrame {
    id<MTLCommandBuffer> submitted;     // the last frame command buffer committed from this slot (nil: none)
    uint64_t serial;                    // frame serial of the slot's frame: MetalBackend::frame_event reaches it when
                                        // the GPU is done with the slot (0: nothing submitted yet)
    std::atomic<uint32_t> failed{0};    // the slot's command buffer ended in error (completion handler)
    MetalRing upload;                   // metal_upload_alloc
    MetalRing staging;                  // metal_staging_alloc (in-frame image uploads)
    std::atomic<MetalGpuSample> sample{MetalGpuSample{0, -1.0f}};
};

// Per-frame timings (CPU from clock_gettime_nsec_np(CLOCK_UPTIME_RAW), GPU from GPUStartTime / GPUEndTime).
struct s_metal_frame_timings {
    uint64_t frames;            // frames ended since creation
    uint64_t gpu_frames;        // frames the GPU finished
    float cpu_frame_ms;         // last interval between two frame_begin calls (the frame period)
    float cpu_record_ms;        // last frame_begin .. frame_end (recording, incl. the frontend's work)
    float cpu_wait_ms;          // last time frame_begin blocked on the GPU (GPU-bound when large)
    float gpu_frame_ms;         // time any command buffer of the last finished frame ran (overlaps count once)
    float avg_cpu_frame_ms;     // exponential averages (1/16) of the above
    float avg_cpu_record_ms;
    float avg_cpu_wait_ms;
    float avg_gpu_frame_ms;
    uint64_t upload_bytes;      // last frame's upload ring bytes
    uint64_t staging_bytes;     // last frame's staging ring bytes (image uploads)
    uint64_t ring_bytes;        // bytes of all ring chunks now held (memory footprint)
};

// Sibling-private state; each sibling defines its struct in its own file and owns the pointer below.
struct MetalPipelineState;  // metal_pipeline.mm
struct MetalCommandState;   // metal_commands.mm
struct MetalPresentState;   // metal_present.mm
struct MetalPassTrace;

// The backend object (s_gpu_backend * is a MetalBackend *).
struct MetalBackend {
    s_gpu_backend base;                 // first: the seam's object (ops, caps, hot-state pointers)
    // device
    id<MTLDevice> device;               // MTLCreateSystemDefaultDevice (Metal 3, unified memory, AB tier 2)
    id<MTLCommandQueue> queue;          // the one queue: frames and immediate submits
    gpu_log_function log;              // create_info.log (NULL: port_write_error)
    void *log_context;
    uint32_t float32_filtering;         // device.supports32BitFloatFiltering
    // frames
    uint32_t frame_count;               // caps.frames_in_flight (default 3)
    uint32_t frame_index;               // the slot being / last recorded (base.frame_index_ptr)
    uint64_t frame_serial;              // frames begun since creation (first frame: 1)
    uint32_t recording;                 // between frame_begin and frame_end
    MetalFrame frames[GPU_FRAMES_MAX];  // the ring
    id<MTLSharedEvent> frame_event;     // signalled with a frame's serial at the end of its command buffer
    MTLSharedEventListener *event_listener; // for waits where waitUntilSignaledValue is missing (macOS 13)
    std::atomic<uint64_t> completed_serial{0}; // highest frame serial whose command buffer completed (handler)
    std::deque<MetalRetired> retire_calls;     // in nondecreasing serial order (recording thread)
    std::deque<MetalRetiredObject> retire_objects;
    MTLCommandBufferDescriptor *command_buffer_descriptor; // retainedReferences NO (reused for every frame)
    void *autorelease_pool;             // objc_autoreleasePoolPush of the frame being recorded
    id<MTLCommandBuffer> command_buffer;// the frame being recorded (nil outside a frame)
    id<MTLCommandBuffer> scene, scene_uploads; // submitted before waiting on the compositor
    bool early_submit = false;
    id<MTLCommandBuffer> upload_command_buffer; // the frame's uploads, committed before command_buffer (lazily made)
    id<MTLBlitCommandEncoder> upload_encoder;   // its one blit encoder (metal_upload_blit_encoder)
    // encoders of command_buffer: at most one open (metal_end_encoders closes it)
    id<MTLRenderCommandEncoder> render_encoder;   // opened by cmd_begin_rendering
    id<MTLComputeCommandEncoder> compute_encoder; // metal_compute_encoder
    id<MTLBlitCommandEncoder> blit_encoder;       // metal_blit_encoder
    uint32_t rendering;                 // inside cmd_begin_rendering .. end (base.rendering_ptr; metal_commands.mm sets it)
    uint32_t rendering_width;           // the rendering's size (base.rendering_width_ptr)
    uint32_t rendering_height;
    // handle tables
    MetalHandleTable<MetalViewEntry> views;       // gpu_view
    MetalHandleTable<MetalSamplerEntry> samplers; // gpu_sampler
    MetalStateCaches *state_caches;     // sampler / depth-stencil states by value (metal_resources.mm)
    std::atomic<uint32_t> view_epoch{1};// bumped whenever views die (image destroy / retire): gpu_view_epoch
    // counters
    s_gpu_stats stats;                  // gpu_get_stats (gpu_frame_ms filled from the ring)
    s_metal_frame_timings timings;      // metal_gpu_frame_timings (gpu fields written by completion handlers)
    uint64_t frame_begun_ns;            // CPU time of the last frame_begin (after its wait)
    uint64_t previous_begin_ns;         // CPU time of the frame_begin before it
    uint64_t pipeline_wait_ns = 0;     // recording thread only, reset at frame begin
    uint32_t stats_log;                 // HALO3_METAL_STATS: log the timings every 120 frames
    uint32_t pass_trace_period;
    MetalPassTrace *pass_trace;
    MetalFrameHistory *history;         // frame-time distribution / CSV (HALO3_METAL_STATS, _STATS_FILE; else NULL)
    std::atomic<uint32_t> pipelines_created{0}; // gpu_pipelines_created (metal_pipeline.mm increments)
    uint32_t occlusion_active;          // an occlusion query is open (metal_commands.mm sets it)
    gpu_checkpoint_describe_function checkpoint_describe; // gpu_set_checkpoint_describe (no Metal checkpoints)
    void *checkpoint_context;
    uint32_t formats_reported[(k_gpu_format_count + 31) / 32]; // approx formats already logged (bit per format)
    // presentation (default surface / swapchain ops in metal_backend.mm; metal_present.mm may replace them)
    CAMetalLayer *layer;                // gpu_surface_create (window_system metal: the native window is the layer)
    id<CAMetalDrawable> drawable;       // swapchain_acquire's drawable of the frame
    uint32_t drawable_presented;        // presentDrawable already scheduled on the frame's command buffer
    uint32_t vsync;                     // swapchain_create's vsync
    uint32_t pacing;                    // HALO3_METAL_PACING (default 1): pace presents to the frame rate cap
    uint32_t display_hz;                // the display's refresh rate (swapchain_create; 60 when unknown)
    uint32_t paced_rate;                // the cap the layer is set up for (0: unpaced; recomputed per present)
    int32_t display_sync;               // layer.displaySyncEnabled as last set (-1 unknown)
    double present_min_duration;        // afterMinimumDuration of the presents (0: plain presentDrawable)
    uint32_t render_width;              // swapchain_create's size (the image the blit presents)
    uint32_t render_height;
    uint32_t drawable_fit;              // 1: drawableSize ~ the render size at the window's aspect (default);
                                        // 0 (HALO3_METAL_DRAWABLE=window): the window's backing pixels
    uint32_t drawable_fitted;           // drawableSize is set for drawable_revision
    unsigned long drawable_revision;    // port_window_extent revision the drawableSize was decided for
    // shader library: Xenos modules are h3_module_<hash64> functions (metal_pipeline.mm loads it from the setup MSL archive)
    id<MTLLibrary> library;
    NSMutableDictionary<NSNumber *, id<MTLFunction>> *functions; // module hash -> function (functions_lock)
    os_unfair_lock functions_lock = OS_UNFAIR_LOCK_INIT;
    // sibling-private state (created and destroyed by the sibling; NULL until then)
    MetalPipelineState *pipeline_state;
    MetalCommandState *command_state;
    MetalPresentState *present_state;
};

inline MetalBackend &metal(s_gpu_backend *gpu) { return *reinterpret_cast<MetalBackend *>(gpu); }
inline const MetalBackend &metal(const s_gpu_backend *gpu) { return *reinterpret_cast<const MetalBackend *>(gpu); }

// Logs one line ("metal: " is not added; end without '\n', it is appended) through create_info.log.
void metal_log(const MetalBackend &b, const char *format, ...) __attribute__((format(printf, 2, 3)));
// Logs an NSError's description after `what` (no-op for nil).
void metal_log_error(const MetalBackend &b, const char *what, NSError *error);
// Logs once per format that k_metal_format_approx stands in for it.
void metal_report_format(MetalBackend &b, uint32_t gpu_format);

// The command buffer of the frame being recorded; nil outside frame_begin .. frame_end.
id<MTLCommandBuffer> metal_current_command_buffer(MetalBackend &b);
// Ends whichever encoder is open (render / compute / blit) and clears rendering. metal_commands.mm's cmd_end_rendering may call it.
void metal_end_encoders(MetalBackend &b);
// The frame's blit / compute encoder, opening it (and ending any other) when needed; nil outside a frame.
id<MTLBlitCommandEncoder> metal_blit_encoder(MetalBackend &b);
id<MTLComputeCommandEncoder> metal_compute_encoder(MetalBackend &b);

// A one-off command buffer: `record` encodes into it, it is committed and waited for (stats.immediate_submits).
gpu_result metal_submit_immediate(MetalBackend &b, void (^record)(id<MTLCommandBuffer> commands));
// Waits for the work last committed from a slot (k_gpu_device_lost when it failed).
gpu_result metal_wait_slot(MetalBackend &b, uint32_t slot);

// Ring allocations: CPU-written bytes the frame's commands read, valid until the slot is next begun.
struct MetalUploadAllocation {
    id<MTLBuffer> buffer;       // a chunk of the slot's ring (shared, write-combined: do not read it on the CPU)
    size_t offset;              // byte offset in buffer
    void *cpu;                  // buffer.contents + offset
    uint64_t gpu_address;       // buffer.gpuAddress + offset
};
// `size` bytes aligned to `alignment` (power of two, 0: 256) from the recording slot's upload ring (argument
// buffers, helper pass parameters, small per-draw data); false outside a frame or when out of memory.
bool metal_upload_alloc(MetalBackend &b, size_t size, size_t alignment, MetalUploadAllocation *out);
// The same from the slot's staging ring (image upload sources for metal_upload_blit_encoder).
bool metal_staging_alloc(MetalBackend &b, size_t size, size_t alignment, MetalUploadAllocation *out);
// The frame's one upload blit encoder, on a command buffer committed before the frame's commands (so blits from the
// staging ring land before any of the frame's draws); nil outside a frame. Counts stats.deferred_uploads.
id<MTLBlitCommandEncoder> metal_upload_blit_encoder(MetalBackend &b);
// CPU clock for the timings (ns).
uint64_t metal_now_ns();
// The timings of a Metal backend (0 for another backend). C linkage for the frontend / tools.
extern "C" int metal_gpu_frame_timings(const s_gpu_backend *gpu, s_metal_frame_timings *out);

// Retirement: destroyed / released at the first frame_begin after every command buffer committed so far (and the
// frame being recorded) has completed - never while the GPU may still use it, no CPU wait.
void metal_retire_call(MetalBackend &b, void (*destroy)(MetalBackend &b, void *object), void *object);
void metal_retire_object(MetalBackend &b, id object);

// Presentation (metal_backend.mm): schedules b.drawable on `commands` with the pacing below (once per frame).
void metal_schedule_present(MetalBackend &b, id<MTLCommandBuffer> commands);
// Re-reads the display refresh and the pacing mode, sets layer.displaySyncEnabled (swapchain_create).
void metal_present_pacing_configure(MetalBackend &b);
// metal_present.mm: sets layer.drawableSize for the render size and the window now (no-op while neither changed;
// the window's resize handler resets drawableSize to its backing pixels). swapchain_create and _acquire call it.
void metal_present_fit_drawable(MetalBackend &b);

// ==== functions the sibling files provide (declared here, defined there) ====

// metal_pipeline.mm. Fills: pack_shader_module, pack_xenos_module (overrides the core's library lookup),
// pack_release, pack_graphics_pipeline, pack_compute_pipeline, xenos_layout, graphics_pipeline_create_stages,
// compute_pipeline_create_handle, pipeline_adopt, pipeline_destroy, pipeline_bind_layout, pipeline_vertex_streams,
// pipeline_library_vertex_input / _pre_rasterization / _fragment_shader / _fragment_output / _destroy,
// pipeline_link, pipeline_link_handle, pipeline_replace, graphics_state_static_key; optionally get_pipeline_cache
// (core default: an empty blob). Loads MetalBackend::library when the game path needs it. Increments
// MetalBackend::pipelines_created.
void metal_pipeline_fill_ops(s_gpu_backend_ops &ops);
void metal_pipeline_shutdown(MetalBackend &b);               // free pipeline_state (destroy)
// Shader library provider: the function of Xenos module `hash` (h3_module_<hash64>), specialized by `constants`
// (nil for none). The backend compiles the MSL source archive on demand and caches the functions.
id<MTLFunction> metal_shader_function(MetalBackend &b, uint64_t hash, MTLFunctionConstantValues *constants);
// The prebuilt-metallib fallback (core, metal_backend.mm): MetalBackend::library if set, else the first of
// $HALO3_METALLIB and halo3.metallib beside the executable that loads (remembered; nil when none).
id<MTLLibrary> metal_fallback_library(MetalBackend &b);

// metal_commands.mm. Fills: bind_group_allocate, bind_group_free, bind_groups_reset_cached,
// bind_write_buffer, bind_write_image, bind_write_sampler, bind_write_textures, cmd_begin_rendering,
// cmd_end_rendering, cmd_clear_attachments, cmd_copy_image, cmd_copy_depth, cmd_copy_rects, cmd_set_viewport,
// cmd_set_scissor, cmd_bind_pipeline, cmd_bind_group, cmd_bind_group_pair, cmd_bind_vertex_buffer,
// cmd_bind_index_buffer, cmd_xenos_bind_memory, cmd_draw, cmd_draw_indexed, cmd_dispatch, cmd_memory_barrier,
// cmd_copy_buffer, cmd_copy_buffer_to_image, cmd_copy_image_to_buffer, cmd_readback, cmd_checkpoint,
// occlusion_begin, occlusion_end, occlusion_result. Owns MetalBackend::render_encoder, rendering*, occlusion_active.
void metal_commands_fill_ops(s_gpu_backend_ops &ops);
void metal_commands_frame_begin(MetalBackend &b, uint32_t slot); // after the slot's wait + retire,
                                                                 // before its command buffer is made (pools, queries)
void metal_commands_finish_exports(MetalBackend &b);
void metal_commands_finish_scene(MetalBackend &b);
void metal_commands_frame_end(MetalBackend &b, uint32_t slot);   // before encoders end and commit
void metal_commands_shutdown(MetalBackend &b);               // free command_state (destroy)
// For metal_present.mm's helper compute passes: ends any open / pending render pass via cmd_end_rendering,
// returns the frame's compute encoder (waiting on any pending memexport fence), and invalidates the cached
// Xenos compute PSO so the next cmd_dispatch rebinds its pipeline.
id<MTLComputeCommandEncoder> metal_commands_helper_compute_encoder(MetalBackend &b);

// metal_present.mm. Fills: cmd_reinterpret_7e3, cmd_convert_pwl, cmd_downscale_image, cmd_pack_depth_stencil,
// cmd_apply_display_gamma, cmd_scale_image_rect, cmd_blit_to_swapchain; may override surface_create,
// surface_destroy, swapchain_create, swapchain_destroy, swapchain_acquire, swapchain_present.
void metal_present_fill_ops(s_gpu_backend_ops &ops);
void metal_present_shutdown(MetalBackend &b);                // free present_state (destroy)
struct MetalColorLoadFunctions {
    id<MTLFunction> vertex, fragment;
};
MetalColorLoadFunctions metal_color_load_functions(MetalBackend &b, uint32_t mode);

#endif // PORT_D3D_METAL_INTERNAL_H
