// port/sdk/d3d: the native Metal backend's resources (metal_internal.h): the e_gpu_format map, buffers, images and
// their views, samplers, offscreen render targets, format_storage / format_blendable_filterable.
#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#include <objc/message.h>
#include "metal_internal.h"
#include <new>
#include <stdlib.h>
#include <float.h>
#include <string.h>
#include <unordered_map>
#include <vector>

// ---- formats ----

namespace {

constexpr uint32_t E = k_metal_format_exact, A = k_metal_format_approx, SW = k_metal_format_swap_rb,
                   X3 = k_metal_format_expand_rgb32, C = k_metal_format_compressed, D = k_metal_format_depth,
                   S = k_metal_format_stencil, I = k_metal_format_integer, SR = k_metal_format_srgb,
                   F32 = k_metal_format_float32, P16 = k_metal_format_packed16;

#define PLAIN(pixel, flags, bytes) { MTLPixelFormat##pixel, (flags), 1, 1, (bytes), (bytes) }
#define BLOCK(pixel, flags, bytes) { MTLPixelFormat##pixel, (flags) | C, 4, 4, (bytes), (bytes) }

// One entry per e_gpu_format, in its order. Formats Metal lacks:
//   *_uscaled / *_sscaled      no scaled texture formats: the UINT / SINT format (approx; vertex input converts)
//   b8g8r8a8_snorm/uint/sint   no BGRA variants: the RGBA format with R and B exchanged by the views' swizzle
//   a2b10g10r10_snorm / _sint  no signed 10:10:10:2: RGB10A2Unorm / RGB10A2Uint (approx: negative values lost)
//   r32g32b32_*                no 96-bit texels: RGBA32 with uploads expanded (alpha 1)
//   b4g4r4a4 / b5g6r5 pack16   Metal's ABGR4Unorm / B5G6R5Unorm hold R and B the other way round: views swap them
//   d24_unorm_s8_uint          Apple GPUs have no Depth24Unorm_Stencil8: Depth32Float_Stencil8 (approx)
const MetalFormatInfo k_formats[] = {
    { MTLPixelFormatInvalid, 0, 1, 1, 0, 0 },
    // r8g8b8a8: unorm snorm uscaled sscaled uint sint srgb
    PLAIN(RGBA8Unorm, E, 4), PLAIN(RGBA8Snorm, E, 4), PLAIN(RGBA8Uint, A | I, 4), PLAIN(RGBA8Sint, A | I, 4),
    PLAIN(RGBA8Uint, E | I, 4), PLAIN(RGBA8Sint, E | I, 4), PLAIN(RGBA8Unorm_sRGB, E | SR, 4),
    // b8g8r8a8
    PLAIN(BGRA8Unorm, E, 4), PLAIN(RGBA8Snorm, SW, 4), PLAIN(RGBA8Uint, SW | A | I, 4),
    PLAIN(RGBA8Sint, SW | A | I, 4), PLAIN(RGBA8Uint, SW | I, 4), PLAIN(RGBA8Sint, SW | I, 4),
    PLAIN(BGRA8Unorm_sRGB, E | SR, 4),
    // a2b10g10r10 (R in bits 0-9, as Metal's RGB10A2)
    PLAIN(RGB10A2Unorm, E, 4), PLAIN(RGB10A2Unorm, A, 4), PLAIN(RGB10A2Uint, A | I, 4),
    PLAIN(RGB10A2Uint, A | I, 4), PLAIN(RGB10A2Uint, E | I, 4), PLAIN(RGB10A2Uint, A | I, 4),
    // r16g16: unorm snorm uscaled sscaled uint sint sfloat
    PLAIN(RG16Unorm, E, 4), PLAIN(RG16Snorm, E, 4), PLAIN(RG16Uint, A | I, 4), PLAIN(RG16Sint, A | I, 4),
    PLAIN(RG16Uint, E | I, 4), PLAIN(RG16Sint, E | I, 4), PLAIN(RG16Float, E, 4),
    // r16g16b16a16
    PLAIN(RGBA16Unorm, E, 8), PLAIN(RGBA16Snorm, E, 8), PLAIN(RGBA16Uint, A | I, 8), PLAIN(RGBA16Sint, A | I, 8),
    PLAIN(RGBA16Uint, E | I, 8), PLAIN(RGBA16Sint, E | I, 8), PLAIN(RGBA16Float, E, 8),
    // r32, r32g32
    PLAIN(R32Uint, E | I, 4), PLAIN(R32Sint, E | I, 4), PLAIN(R32Float, E | F32, 4),
    PLAIN(RG32Uint, E | I, 8), PLAIN(RG32Sint, E | I, 8), PLAIN(RG32Float, E | F32, 8),
    // r32g32b32: stored as RGBA32
    { MTLPixelFormatRGBA32Uint, X3 | I, 1, 1, 16, 12 }, { MTLPixelFormatRGBA32Sint, X3 | I, 1, 1, 16, 12 },
    { MTLPixelFormatRGBA32Float, X3 | F32, 1, 1, 16, 12 },
    // r32g32b32a32
    PLAIN(RGBA32Uint, E | I, 16), PLAIN(RGBA32Sint, E | I, 16), PLAIN(RGBA32Float, E | F32, 16),
    // r8, r8g8, r16
    PLAIN(R8Unorm, E, 1), PLAIN(R8Snorm, E, 1), PLAIN(RG8Unorm, E, 2), PLAIN(RG8Snorm, E, 2),
    PLAIN(R16Unorm, E, 2), PLAIN(R16Snorm, E, 2), PLAIN(R16Float, E, 2),
    // packed 16-bit
    PLAIN(ABGR4Unorm, SW | P16, 2), PLAIN(B5G6R5Unorm, SW | P16, 2), PLAIN(BGR5A1Unorm, E | P16, 2),
    // BC1-5
    BLOCK(BC1_RGBA, E, 8), BLOCK(BC1_RGBA_sRGB, E | SR, 8), BLOCK(BC2_RGBA, E, 16), BLOCK(BC2_RGBA_sRGB, E | SR, 16),
    BLOCK(BC3_RGBA, E, 16), BLOCK(BC3_RGBA_sRGB, E | SR, 16), BLOCK(BC4_RUnorm, E, 8), BLOCK(BC5_RGUnorm, E, 16),
    BLOCK(BC5_RGSnorm, E, 16),
    // depth / stencil
    { MTLPixelFormatDepth32Float_Stencil8, A | D | S, 1, 1, 8, 4 },
    { MTLPixelFormatDepth32Float_Stencil8, E | D | S, 1, 1, 8, 8 },
};
static_assert(sizeof(k_formats) / sizeof(k_formats[0]) == k_gpu_format_count, "a Metal format per e_gpu_format");

#undef PLAIN
#undef BLOCK

} // namespace

const MetalFormatInfo &metal_format_info(uint32_t gpu_format)
{
    return k_formats[gpu_format < k_gpu_format_count ? gpu_format : 0];
}

MTLPixelFormat metal_format(uint32_t gpu_format) { return metal_format_info(gpu_format).pixel; }

MTLTextureSwizzleChannels metal_swizzle(uint32_t gpu_swizzle, uint32_t format_flags)
{
    MTLTextureSwizzle out[4];
    for (uint32_t c = 0; c < 4; c++) {
        const uint32_t s = (gpu_swizzle >> (8u * c)) & 0xffu;
        if (s == k_gpu_swizzle_zero) {
            out[c] = MTLTextureSwizzleZero;
            continue;
        }
        if (s == k_gpu_swizzle_one) {
            out[c] = MTLTextureSwizzleOne;
            continue;
        }
        uint32_t channel = s >= k_gpu_swizzle_r && s <= k_gpu_swizzle_a ? s - k_gpu_swizzle_r : c; // logical
        if ((format_flags & k_metal_format_swap_rb) != 0 && (channel == 0 || channel == 2))
            channel = 2 - channel; // where the texture stores it
        out[c] = (MTLTextureSwizzle)(MTLTextureSwizzleRed + channel);
    }
    return MTLTextureSwizzleChannelsMake(out[0], out[1], out[2], out[3]);
}

static bool swizzle_identity(MTLTextureSwizzleChannels s)
{
    return s.red == MTLTextureSwizzleRed && s.green == MTLTextureSwizzleGreen && s.blue == MTLTextureSwizzleBlue &&
           s.alpha == MTLTextureSwizzleAlpha;
}

// ---- state caches (by value: no Objective-C allocation once a combination has been seen) ----

namespace {

// Depth / stencil fields of s_gpu_graphics_state, normalized (an off test makes its other fields irrelevant).
struct DepthStencilKey {
    uint32_t depth_compare, depth_write, stencil_test;
    uint32_t front[6], back[6]; // fail, depth_fail, pass, compare, read mask, write mask
};

template <class Key> struct BytesHash {
    size_t operator()(const Key &k) const { return gpu_hash_bytes(2166136261u, &k, sizeof(k)); }
};
template <class Key> struct BytesEqual {
    bool operator()(const Key &a, const Key &b) const { return memcmp(&a, &b, sizeof(a)) == 0; }
};

} // namespace

struct MetalStateCaches {
    os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    // normalized s_gpu_sampler_desc matching the effective MTLSamplerDescriptor: 4-byte fields, no padding
    std::unordered_map<s_gpu_sampler_desc, id<MTLSamplerState>, BytesHash<s_gpu_sampler_desc>,
                       BytesEqual<s_gpu_sampler_desc>> samplers;
    std::unordered_map<DepthStencilKey, id<MTLDepthStencilState>, BytesHash<DepthStencilKey>,
                       BytesEqual<DepthStencilKey>> depth_stencil;
    DepthStencilKey last_key = {};          // the last depth-stencil lookup (draws repeat the same state)
    id<MTLDepthStencilState> last_state;
};

// ---- texture audit (HALO3_METAL_TEXTURE_AUDIT=1) ----
//
// Logs every image_create (size, mips, requested e_gpu_format -> MTLPixelFormat, usage asked / given, storage, bytes)
// and every new sampler state, and every 5 s a summary: live texture count and bytes, mip-less sampled textures
// larger than 512 px, format stand-ins (approx / expanded / R-B swapped), textures with ShaderWrite /
// PixelFormatView usage (both keep Apple GPUs from compressing them losslessly) and image upload bytes per frame.
// Diagnostics only: off, it costs one predictable branch per image / sampler creation and upload.

namespace {

struct AuditImage {
    size_t bytes;
    uint32_t attachment, mipless_large, stand_in, shader_write, format_view;
};

struct TextureAudit {
    os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    std::unordered_map<const MetalImage *, AuditImage> images;
    MetalBackend *backend = nullptr;       // summaries go to its log (cleared when it is destroyed)
    dispatch_source_t timer = nil;
    uint64_t images_created = 0, sampler_handles = 0, sampler_states = 0;
    uint64_t upload_calls = 0, upload_bytes = 0;
    uint64_t last_frames = 0, last_upload_bytes = 0, last_upload_calls = 0;
};

bool audit_enabled()
{
    static const bool enabled = [] {
        const char *v = getenv("HALO3_METAL_TEXTURE_AUDIT");
        return v != nullptr && v[0] != '\0' && v[0] != '0';
    }();
    return enabled;
}

TextureAudit &audit()
{
    static TextureAudit *state = new TextureAudit{};
    return *state;
}

void audit_summary_locked(TextureAudit &a)
{
    if (a.backend == nullptr)
        return;
    size_t bytes = 0, attachment_bytes = 0;
    uint32_t attachments = 0, mipless = 0, stand_ins = 0, writes = 0, views = 0;
    for (const auto &entry : a.images) {
        const AuditImage &i = entry.second;
        bytes += i.bytes;
        attachments += i.attachment;
        attachment_bytes += i.attachment ? i.bytes : 0;
        mipless += i.mipless_large;
        stand_ins += i.stand_in;
        writes += i.shader_write;
        views += i.format_view;
    }
    const uint64_t frames = a.backend->timings.frames;
    const uint64_t frame_delta = frames > a.last_frames ? frames - a.last_frames : 0;
    const uint64_t upload_delta = a.upload_bytes - a.last_upload_bytes;
    const uint64_t call_delta = a.upload_calls - a.last_upload_calls;
    metal_log(*a.backend,
              "metal audit: frame %llu: %zu textures %.1f MB (%u attachments %.1f MB) | %u mip-less sampled > 512 px | "
              "%u format stand-ins | %u ShaderWrite | %u PixelFormatView | uploads %.1f KB/frame (%.1f calls/frame) | "
              "%llu images made, %llu sampler handles, %llu sampler states",
              (unsigned long long)frames, a.images.size(), bytes / 1048576.0, attachments, attachment_bytes / 1048576.0,
              mipless, stand_ins, writes, views,
              frame_delta ? upload_delta / 1024.0 / frame_delta : 0.0, frame_delta ? (double)call_delta / frame_delta : 0.0,
              (unsigned long long)a.images_created, (unsigned long long)a.sampler_handles,
              (unsigned long long)a.sampler_states);
    a.last_frames = frames;
    a.last_upload_bytes = a.upload_bytes;
    a.last_upload_calls = a.upload_calls;
}

void audit_start(MetalBackend &b, TextureAudit &a) // lock held
{
    if (a.backend != nullptr)
        return;
    a.backend = &b;
    a.timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0));
    dispatch_source_set_timer(a.timer, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), 5 * NSEC_PER_SEC,
                              NSEC_PER_SEC / 10);
    dispatch_source_set_event_handler(a.timer, ^{
        TextureAudit &s = audit();
        os_unfair_lock_lock(&s.lock);
        audit_summary_locked(s);
        os_unfair_lock_unlock(&s.lock);
    });
    dispatch_resume(a.timer);
}

const char *storage_name(MTLStorageMode mode)
{
    switch (mode) {
    case MTLStorageModeShared: return "shared";
    case MTLStorageModeManaged: return "managed";
    case MTLStorageModePrivate: return "private";
    case MTLStorageModeMemoryless: return "memoryless";
    default: return "?";
    }
}

void audit_image_created(MetalBackend &b, const MetalImage &image)
{
    if (!audit_enabled())
        return;
    id<MTLTexture> t = image.texture;
    const s_gpu_image_desc &d = image.desc;
    AuditImage entry = {};
    entry.bytes = t.allocatedSize;
    entry.attachment = (t.usage & MTLTextureUsageRenderTarget) != 0;
    entry.mipless_large = !entry.attachment && (d.usage & k_gpu_image_sampled) != 0 && d.mip_levels <= 1 &&
                          (d.width > 512 || d.height > 512);
    entry.stand_in = (image.format.flags & (k_metal_format_approx | k_metal_format_expand_rgb32 |
                                            k_metal_format_swap_rb)) != 0;
    entry.shader_write = (t.usage & MTLTextureUsageShaderWrite) != 0;
    entry.format_view = (t.usage & MTLTextureUsagePixelFormatView) != 0;
    TextureAudit &a = audit();
    os_unfair_lock_lock(&a.lock);
    audit_start(b, a);
    a.images[&image] = entry;
    a.images_created++;
    os_unfair_lock_unlock(&a.lock);
    metal_log(b,
              "metal audit: image %ux%ux%u type %lu mips %u layers %u %s -> MTLPixelFormat %lu (flags %x) usage %x -> "
              "MTL %lx %s swizzle %08x %zu KB%s%s",
              d.width, d.height, d.depth, (unsigned long)t.textureType, d.mip_levels, d.array_layers,
              gpu_format_name(d.format), (unsigned long)t.pixelFormat, image.format.flags, d.usage,
              (unsigned long)t.usage, storage_name(t.storageMode), d.swizzle, entry.bytes / 1024,
              entry.mipless_large ? " MIPLESS" : "", entry.stand_in ? " STAND-IN" : "");
}

void audit_image_deleted(const MetalImage *image)
{
    if (!audit_enabled() || image == nullptr)
        return;
    TextureAudit &a = audit();
    os_unfair_lock_lock(&a.lock);
    a.images.erase(image);
    os_unfair_lock_unlock(&a.lock);
}

void audit_upload(uint64_t bytes)
{
    if (!audit_enabled())
        return;
    TextureAudit &a = audit();
    os_unfair_lock_lock(&a.lock);
    a.upload_calls++;
    a.upload_bytes += bytes;
    os_unfair_lock_unlock(&a.lock);
}

void audit_sampler(MetalBackend &b, const s_gpu_sampler_desc &d, MTLSamplerDescriptor *made, float effective_bias)
{
    if (!audit_enabled())
        return;
    TextureAudit &a = audit();
    os_unfair_lock_lock(&a.lock);
    audit_start(b, a);
    a.sampler_handles++;
    a.sampler_states += made != nil;
    os_unfair_lock_unlock(&a.lock);
    if (made != nil)
        metal_log(b,
                  "metal audit: sampler mag %u min %u mip %u -> %lu addr %u/%u/%u aniso %.1f -> %lu lod %.2f..%.2f -> "
                  "%.2f..%.2f bias %.2f -> %.2f compare %u/%u border %u",
                  d.mag_filter, d.min_filter, d.mipmap_mode, (unsigned long)made.mipFilter, d.address_u, d.address_v,
                  d.address_w, d.max_anisotropy, (unsigned long)made.maxAnisotropy, d.min_lod, d.max_lod,
                  made.lodMinClamp, made.lodMaxClamp, d.mip_lod_bias, effective_bias, d.compare_enable, d.compare_op,
                  d.border_color);
}

} // namespace

MetalStateCaches *metal_state_caches_create() { return new (std::nothrow) MetalStateCaches{}; }

void metal_state_caches_destroy(MetalStateCaches *caches)
{
    if (audit_enabled()) { // the backend is going: last summary, then no more
        TextureAudit &a = audit();
        os_unfair_lock_lock(&a.lock);
        audit_summary_locked(a);
        if (a.timer != nil)
            dispatch_source_cancel(a.timer);
        a.timer = nil;
        a.backend = nullptr;
        a.images.clear();
        os_unfair_lock_unlock(&a.lock);
    }
    delete caches;
}

static void stencil_face(const s_gpu_stencil_face &in, uint32_t out[6])
{
    out[0] = in.fail_op <= 7 ? in.fail_op : 0;
    out[1] = in.depth_fail_op <= 7 ? in.depth_fail_op : 0;
    out[2] = in.pass_op <= 7 ? in.pass_op : 0;
    out[3] = in.compare_op <= 7 ? in.compare_op : 7;
    out[4] = in.compare_mask & 0xffu;
    out[5] = in.write_mask & 0xffu;
}

static MTLStencilDescriptor *stencil_descriptor(const uint32_t face[6])
{
    // e_gpu_stencil_op / e_gpu_compare_op and MTLStencilOperation / MTLCompareFunction share their orders
    MTLStencilDescriptor *d = [MTLStencilDescriptor new];
    d.stencilFailureOperation = (MTLStencilOperation)face[0];
    d.depthFailureOperation = (MTLStencilOperation)face[1];
    d.depthStencilPassOperation = (MTLStencilOperation)face[2];
    d.stencilCompareFunction = (MTLCompareFunction)face[3];
    d.readMask = face[4];
    d.writeMask = face[5];
    return d;
}

id<MTLDepthStencilState> metal_depth_stencil_state(MetalBackend &b, const s_gpu_graphics_state &s)
{
    DepthStencilKey key = {};
    key.depth_compare = s.depth_test ? (s.depth_compare <= 7 ? s.depth_compare : 7) : (uint32_t)k_gpu_compare_always;
    key.depth_write = s.depth_test && s.depth_write ? 1u : 0u;
    if (s.stencil_test) {
        key.stencil_test = 1;
        stencil_face(s.stencil_front, key.front);
        stencil_face(s.stencil_back, key.back);
    }
    MetalStateCaches &caches = *b.state_caches;
    os_unfair_lock_lock(&caches.lock);
    if (caches.last_state != nil && memcmp(&key, &caches.last_key, sizeof(key)) == 0) {
        id<MTLDepthStencilState> hit = caches.last_state;
        os_unfair_lock_unlock(&caches.lock);
        return hit;
    }
    auto found = caches.depth_stencil.find(key);
    id<MTLDepthStencilState> state = found != caches.depth_stencil.end() ? found->second : nil;
    if (state == nil) {
        MTLDepthStencilDescriptor *d = [MTLDepthStencilDescriptor new];
        d.depthCompareFunction = (MTLCompareFunction)key.depth_compare;
        d.depthWriteEnabled = key.depth_write != 0;
        if (key.stencil_test) {
            d.frontFaceStencil = stencil_descriptor(key.front);
            d.backFaceStencil = stencil_descriptor(key.back);
        }
        state = [b.device newDepthStencilStateWithDescriptor:d];
        if (state != nil)
            caches.depth_stencil.emplace(key, state);
    }
    if (state != nil) {
        caches.last_key = key;
        caches.last_state = state;
    }
    os_unfair_lock_unlock(&caches.lock);
    return state;
}

// ---- handle lookups ----

MetalViewEntry *metal_view_entry(const MetalBackend &b, gpu_view view) { return b.views.find((uint64_t)(uintptr_t)view); }

id<MTLTexture> metal_view_texture(const MetalBackend &b, gpu_view view)
{
    MetalViewEntry *e = metal_view_entry(b, view);
    return e != nullptr ? e->texture : nil;
}

MetalSamplerEntry *metal_sampler_entry(const MetalBackend &b, gpu_sampler sampler)
{
    return b.samplers.find((uint64_t)(uintptr_t)sampler);
}

id<MTLSamplerState> metal_sampler_state(const MetalBackend &b, gpu_sampler sampler)
{
    MetalSamplerEntry *e = metal_sampler_entry(b, sampler);
    return e != nullptr ? e->sampler : nil;
}

uint64_t next_content_serial()
{
    static std::atomic<uint64_t> s_serial{0};
    return s_serial.fetch_add(1, std::memory_order_relaxed) + 1;
}

namespace {

gpu_view view_handle(uint64_t handle) { return (gpu_view)(uintptr_t)handle; }
uint64_t handle_bits(gpu_view view) { return (uint64_t)(uintptr_t)view; }

gpu_view add_view(MetalBackend &b, id<MTLTexture> texture, MetalImage *image)
{
    if (texture == nil)
        return GPU_NULL_HANDLE;
    return view_handle(b.views.insert(MetalViewEntry{texture, image}));
}

// ---- buffers ----

s_gpu_buffer *op_buffer_create(s_gpu_backend *gpu, uint32_t size, uint32_t usage, uint32_t memory_usage)
{
    MetalBackend &b = metal(gpu);
    // unified memory: one storage mode for all; the CPU reads readback buffers, so no write-combining
    id<MTLBuffer> buffer = [b.device newBufferWithLength:size != 0 ? size : 4 options:MTLResourceStorageModeShared];
    if (buffer == nil) {
        metal_log(b, "metal: a %u-byte buffer could not be made", size);
        return nullptr;
    }
    MetalBuffer *out = new (std::nothrow) MetalBuffer{};
    if (out == nullptr)
        return nullptr;
    out->buffer = buffer;
    out->size = size;
    out->usage = usage;
    out->memory_usage = memory_usage;
    out->contents = buffer.contents;
    if (@available(macOS 13.0, *))
        out->gpu_address = buffer.gpuAddress;
    else {
        delete out;
        return nullptr;
    }
    out->content_serial = next_content_serial();
    __atomic_fetch_add(&b.stats.memory_allocations, 1u, __ATOMIC_RELAXED);
    return reinterpret_cast<s_gpu_buffer *>(out);
}

void buffer_delete(MetalBackend &, void *object) { delete static_cast<MetalBuffer *>(object); }

void op_buffer_destroy(s_gpu_backend *, s_gpu_buffer *buffer) { delete metal_buffer(buffer); }

void op_buffer_retire(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    if (buffer != nullptr)
        metal_retire_call(metal(gpu), buffer_delete, metal_buffer(buffer));
}

// The persistent mapping of upload / readback buffers (gpu-memory buffers report none, as the seam says).
void *op_buffer_mapped(const s_gpu_backend *, const s_gpu_buffer *buffer)
{
    const MetalBuffer *b = metal_buffer(buffer);
    return b != nullptr && b->memory_usage != k_gpu_memory_gpu ? b->contents : nullptr;
}

void op_buffer_invalidate(s_gpu_backend *, s_gpu_buffer *) {} // shared storage is coherent

gpu_result transfer(s_gpu_backend *gpu, s_gpu_buffer *buffer, uint32_t offset, void *data, uint32_t size, bool upload)
{
    MetalBuffer *b = metal_buffer(buffer);
    if (b == nullptr || offset > b->buffer.length || size > b->buffer.length - offset) {
        metal_log(metal(gpu), "metal: buffer %s out of range (%u + %u)", upload ? "upload" : "download", offset, size);
        return k_gpu_error;
    }
    uint8_t *mapped = (uint8_t *)b->contents + offset;
    if (upload) {
        memcpy(mapped, data, size);
        if (b->content_serial || (offset == 0 && size == b->size))
            b->content_serial = next_content_serial();
    } else
        memcpy(data, mapped, size);
    return k_gpu_ok;
}

gpu_result op_buffer_download(s_gpu_backend *gpu, s_gpu_buffer *buffer, uint32_t offset, void *data, uint32_t size)
{
    return transfer(gpu, buffer, offset, data, size, false);
}

gpu_result op_buffer_upload(s_gpu_backend *gpu, s_gpu_buffer *buffer, uint32_t offset, const void *data, uint32_t size)
{
    return transfer(gpu, buffer, offset, const_cast<void *>(data), size, true);
}

void op_buffer_device_address(const s_gpu_backend *, const s_gpu_buffer *buffer, uint32_t *out_lo, uint32_t *out_hi)
{
    const uint64_t address = buffer != nullptr ? metal_buffer(buffer)->gpu_address : 0;
    *out_lo = (uint32_t)address;
    *out_hi = (uint32_t)(address >> 32);
}

// ---- images ----

NSRange all_slices(id<MTLTexture> texture)
{
    const NSUInteger faces = texture.textureType == MTLTextureTypeCube || texture.textureType == MTLTextureTypeCubeArray
                                 ? 6 : 1;
    return NSMakeRange(0, texture.arrayLength * faces);
}

id<MTLTexture> make_view(MetalImage &image, MTLTextureType type, NSRange slices, MTLTextureSwizzleChannels swizzle)
{
    id<MTLTexture> t = image.texture;
    if (type == t.textureType && swizzle_identity(swizzle) && slices.location == 0 &&
        slices.length == all_slices(t).length)
        return t;
    return [t newTextureViewWithPixelFormat:t.pixelFormat textureType:type
                                     levels:NSMakeRange(0, t.mipmapLevelCount) slices:slices swizzle:swizzle];
}

void image_delete(MetalBackend &b, MetalImage *image)
{
    if (image == nullptr)
        return;
    const gpu_view views[] = { image->view, image->sampled_view, image->array_view, image->swizzled_view };
    for (gpu_view v : views)
        if (v != GPU_NULL_HANDLE)
            b.views.remove(handle_bits(v)); // repeats (sampled == view) are refused harmlessly
    audit_image_deleted(image);
    delete image;
}

void image_delete_retired(MetalBackend &b, void *object) { image_delete(b, static_cast<MetalImage *>(object)); }

MetalImage *image_create(MetalBackend &b, const s_gpu_image_desc &in)
{
    const MetalFormatInfo &format = metal_format_info(in.format);
    if (format.pixel == MTLPixelFormatInvalid || in.width == 0 || in.height == 0) {
        metal_log(b, "metal: image of format %s (%ux%u) cannot be made", gpu_format_name(in.format), in.width,
                  in.height);
        return nullptr;
    }
    metal_report_format(b, in.format);
    s_gpu_image_desc desc = in;
    if (desc.usage == 0)
        desc.usage = k_gpu_image_sampled | k_gpu_image_transfer_dst;
    desc.depth = desc.depth != 0 ? desc.depth : 1;
    desc.mip_levels = desc.mip_levels != 0 ? desc.mip_levels : 1;
    desc.array_layers = desc.array_layers != 0 ? desc.array_layers : 1;
    const bool depth = (format.flags & k_metal_format_depth) != 0;
    const bool attachment = (desc.usage & (k_gpu_image_color_attachment | k_gpu_image_depth_stencil_attachment)) != 0;
    const bool storage = (desc.usage & k_gpu_image_storage) != 0;

    MTLTextureDescriptor *d = [MTLTextureDescriptor new];
    d.pixelFormat = format.pixel;
    d.width = desc.width;
    d.height = desc.height;
    d.mipmapLevelCount = desc.mip_levels;
    switch (desc.view_type) {
    case k_gpu_view_3d:
        d.textureType = MTLTextureType3D;
        d.depth = desc.depth;
        break;
    case k_gpu_view_cube:
        if (desc.array_layers > 6) {
            d.textureType = MTLTextureTypeCubeArray;
            d.arrayLength = desc.array_layers / 6;
        } else {
            d.textureType = MTLTextureTypeCube;
        }
        break;
    case k_gpu_view_2d_array:
        d.textureType = MTLTextureType2DArray;
        d.arrayLength = desc.array_layers;
        break;
    default:
        d.textureType = desc.array_layers > 1 ? MTLTextureType2DArray : MTLTextureType2D;
        d.arrayLength = desc.array_layers;
        break;
    }
    // Every image is readable by shaders (sampled, the helper passes and the EDRAM depth gather read attachments).
    // PixelFormatView only for depth / stencil images: metal_present.mm reads their stencil through an X32_Stencil8
    // view (another pixel format). The views made here keep the texture's own pixel format and change only the type,
    // slices or swizzle, which Metal allows without PixelFormatView. Apple GPUs do not compress (lossless) textures
    // made with PixelFormatView or ShaderWrite, so neither is asked for where it is not needed: render targets that
    // are sampled keep their framebuffer compression (bandwidth of every load / store / sample of them).
    MTLTextureUsage usage = MTLTextureUsageShaderRead;
    if (depth)
        usage |= MTLTextureUsagePixelFormatView;
    if (attachment)
        usage |= MTLTextureUsageRenderTarget;
    if (storage)
        usage |= MTLTextureUsageShaderWrite;
    d.usage = usage;
    // Private: the GPU's tiled layout; uploads go through the staging ring (metal_upload_blit_encoder).
    d.storageMode = MTLStorageModePrivate;
    id<MTLTexture> texture = [b.device newTextureWithDescriptor:d];
    if (texture == nil) {
        metal_log(b, "metal: a %ux%ux%u %s image (%u mips, %u layers) could not be made", desc.width, desc.height,
                  desc.depth, gpu_format_name(desc.format), desc.mip_levels, desc.array_layers);
        return nullptr;
    }
    __atomic_fetch_add(&b.stats.memory_allocations, 1u, __ATOMIC_RELAXED);
    MetalImage *image = new (std::nothrow) MetalImage{};
    if (image == nullptr)
        return nullptr;
    image->texture = texture;
    image->desc = desc;
    image->format = format;
    image->view_texture = depth ? texture
                                : make_view(*image, texture.textureType, all_slices(texture),
                                            metal_swizzle(desc.swizzle, format.flags));
    image->view = add_view(b, image->view_texture, image);
    // Depth / stencil resolves are sampled by Xenos shaders through texture2d<float> (which returns R001 without a
    // swizzle); Xenos k_24_8 / k_24_8_FLOAT replicate depth across RGBA (matching Vulkan / D3D12 / GL's RRRR view).
    if (depth && (desc.usage & k_gpu_image_sampled) != 0) {
        const MTLTextureSwizzleChannels depth_swizzle = MTLTextureSwizzleChannelsMake(
            MTLTextureSwizzleRed, MTLTextureSwizzleRed, MTLTextureSwizzleRed, MTLTextureSwizzleRed);
        id<MTLTexture> sampled = make_view(*image, texture.textureType, all_slices(texture), depth_swizzle);
        image->sampled_texture = sampled != nil ? sampled : image->view_texture;
        image->sampled_view = image->sampled_texture != image->view_texture
                                  ? add_view(b, image->sampled_texture, image)
                                  : image->view;
    } else {
        image->sampled_texture = image->view_texture;
        image->sampled_view = image->view;
    }
    if (image->view == GPU_NULL_HANDLE || image->sampled_view == GPU_NULL_HANDLE) {
        metal_log(b, "metal: no view of a %s image", gpu_format_name(desc.format));
        image_delete(b, image);
        return nullptr;
    }
    audit_image_created(b, *image);
    return image;
}

s_gpu_image *op_image_create(s_gpu_backend *gpu, const s_gpu_image_desc *desc)
{
    return reinterpret_cast<s_gpu_image *>(image_create(metal(gpu), *desc));
}

void op_image_destroy(s_gpu_backend *gpu, s_gpu_image *image)
{
    MetalBackend &b = metal(gpu);
    if (image == nullptr)
        return;
    b.view_epoch.fetch_add(1);
    image_delete(b, metal_image(image));
}

// Texture groups holding its views must not be bound again (gpu_view_epoch); the views stay valid until the frames
// that may use them are done.
void op_image_retire(s_gpu_backend *gpu, s_gpu_image *image)
{
    MetalBackend &b = metal(gpu);
    if (image == nullptr)
        return;
    b.view_epoch.fetch_add(1);
    metal_retire_call(b, image_delete_retired, metal_image(image));
}

void op_image_get_desc(const s_gpu_backend *, const s_gpu_image *image, s_gpu_image_desc *out)
{
    *out = metal_image(image)->desc;
}

gpu_view op_image_view(const s_gpu_backend *, const s_gpu_image *image) { return metal_image(image)->view; }

gpu_view op_image_sampled_view(const s_gpu_backend *, const s_gpu_image *image)
{
    return metal_image(image)->sampled_view;
}

gpu_view op_image_array_view(s_gpu_backend *gpu, s_gpu_image *handle)
{
    MetalBackend &b = metal(gpu);
    MetalImage &image = *metal_image(handle);
    if (image.texture.textureType != MTLTextureType2D)
        return image.view; // already an array (or a 3D / cube image: its own view)
    if (image.array_view == GPU_NULL_HANDLE) {
        const bool depth = (image.format.flags & k_metal_format_depth) != 0;
        const MTLTextureSwizzleChannels swizzle =
            depth ? MTLTextureSwizzleChannelsMake(MTLTextureSwizzleRed, MTLTextureSwizzleRed,
                                                  MTLTextureSwizzleRed, MTLTextureSwizzleRed)
                  : metal_swizzle(image.desc.swizzle, image.format.flags);
        image.array_texture = make_view(image, MTLTextureType2DArray, NSMakeRange(0, 1), swizzle);
        if (image.array_texture == nil && depth)
            image.array_texture = make_view(image, MTLTextureType2DArray, NSMakeRange(0, 1), metal_swizzle(0, 0));
        image.array_view = add_view(b, image.array_texture, &image);
    }
    return image.array_view;
}

gpu_view op_image_swizzled_view(s_gpu_backend *gpu, s_gpu_image *handle, uint32_t swizzle)
{
    MetalBackend &b = metal(gpu);
    MetalImage &image = *metal_image(handle);
    if (swizzle == image.desc.swizzle)
        return image.view;
    if (image.swizzled_view != GPU_NULL_HANDLE) {
        if (image.swizzled_swizzle == swizzle)
            return image.swizzled_view;
        metal_log(b, "metal: a second swizzled view of one image (%08x after %08x) is refused", swizzle,
                  image.swizzled_swizzle);
        return GPU_NULL_HANDLE;
    }
    if ((image.format.flags & k_metal_format_depth) != 0)
        return image.sampled_view;
    // same pixel format, another swizzle: no PixelFormatView needed
    image.swizzled_texture = make_view(image, image.texture.textureType, all_slices(image.texture),
                                       metal_swizzle(swizzle, image.format.flags));
    image.swizzled_view = add_view(b, image.swizzled_texture, &image);
    image.swizzled_swizzle = swizzle;
    return image.swizzled_view;
}

// One copy of image_upload: a level and slice (a layer or cube face; 3D: the whole depth) of the image.
struct UploadJob {
    const uint8_t *source;     // the bytes in data (for synthesized mip 0: mip 1's source bytes)
    uint32_t source_row;       // bytes between rows of blocks in data
    uint32_t source_image;     // bytes between depth slices in data
    uint32_t row, image;       // the same in the staging copy (rgb32: expanded to 16-byte texels)
    size_t bytes;              // of the staging copy
    uint32_t blocks_w, blocks_h;
    uint32_t level, slice;
    uint32_t width, height, depth; // texels (destination)
    uint32_t src_width, src_height, src_depth; // nonzero when synthesized by exact 2x upsampling from mip 1
};

bool can_upsample_mip(const MetalFormatInfo &f)
{
    if (f.block_width == 1 && f.block_height == 1)
        return f.source_bytes != 0 && f.bytes_per_block != 0;
    if (f.block_width != 4 || f.block_height != 4)
        return false;
    switch (f.pixel) {
    case MTLPixelFormatBC1_RGBA:
    case MTLPixelFormatBC1_RGBA_sRGB:
    case MTLPixelFormatBC2_RGBA:
    case MTLPixelFormatBC2_RGBA_sRGB:
    case MTLPixelFormatBC3_RGBA:
    case MTLPixelFormatBC3_RGBA_sRGB:
    case MTLPixelFormatBC4_RUnorm:
    case MTLPixelFormatBC5_RGUnorm:
    case MTLPixelFormatBC5_RGSnorm:
        return true;
    default:
        return false;
    }
}

// Duplicate each pair of indices to a 4x2 rectangle, using the bit widths of BC color (2),
// interpolated alpha (3) or explicit alpha (4). The endpoints need no conversion.
template <unsigned N> static inline uint64_t expand_pair(uint64_t value)
{
    constexpr unsigned mask = (1u << N) - 1u;
    const uint64_t spaced = (value & mask) | ((value & (mask << N)) << N);
    return spaced * ((1u << N) + 1u) * ((1u << (4 * N)) + 1u);
}

template <unsigned N> static inline void expand_quadrant(const uint8_t *src, uint8_t *dst, unsigned x, unsigned y, bool edge_x, bool edge_y)
{
    constexpr unsigned shift = 64 - 16 * N;
    uint64_t bits;
    memcpy(&bits, src, sizeof(bits));
    const uint64_t endpoints = bits & ((1ull << shift) - 1ull);
    bits >>= shift + (4 * y + x) * N;
    uint64_t lower = edge_y ? bits : bits >> (4 * N);
    if (edge_x) {
        constexpr uint64_t mask = (1u << N) - 1u;
        bits = (bits & mask) * ((1u << N) + 1u);
        lower = (lower & mask) * ((1u << N) + 1u);
    }
    const uint64_t expanded = expand_pair<N>(bits) | (expand_pair<N>(lower) << (8 * N));
    const uint64_t encoded = endpoints | (expanded << shift);
    memcpy(dst, &encoded, sizeof(encoded));
}

// Each 4x4 destination block needs one 2x2 quadrant of a single compressed block. Clamp the
// final pair on an odd edge. The same mapping works for a 1x1 source and for a volume's slices.
template <unsigned First, unsigned Second = 0>
void expand_blocks(const UploadJob &j, uint8_t *out)
{
    constexpr size_t bytes = Second ? 16 : 8;
    for (uint32_t z = 0; z < j.depth; ++z) {
        const unsigned sz = z / 2 < j.src_depth ? z / 2 : j.src_depth - 1;
        for (uint32_t by = 0; by < j.blocks_h; ++by) {
            const unsigned y = by * 2 < j.src_height ? by * 2 : j.src_height - 1;
            const bool edge_y = y + 1 >= j.src_height;
            const uint8_t *src = j.source + (size_t)sz * j.source_image + (size_t)(y / 4) * j.source_row;
            uint8_t *dst = out + (size_t)z * j.image + (size_t)by * j.row;
            for (uint32_t bx = 0; bx < j.blocks_w; ++bx) {
                const unsigned x = bx * 2 < j.src_width ? bx * 2 : j.src_width - 1;
                const bool edge_x = x + 1 >= j.src_width;
                const uint8_t *block = src + (x / 4) * bytes;
                expand_quadrant<First>(block, dst, x & 3, y & 3, edge_x, edge_y);
                if constexpr (Second)
                    expand_quadrant<Second>(block + 8, dst + 8, x & 3, y & 3, edge_x, edge_y);
                dst += bytes;
            }
        }
    }
}

template <unsigned Bytes> void expand_texels(const UploadJob &j, uint8_t *out)
{
    for (uint32_t y = 0; y < j.src_height; ++y) {
        const uint8_t *src = j.source + (size_t)y * j.source_row;
        uint8_t *dst = out + (size_t)y * 2 * j.row;
        for (uint32_t x = 0; x < j.src_width; ++x) {
            uint8_t pair[2 * Bytes];
            memcpy(pair, src, Bytes);
            memcpy(pair + Bytes, src, Bytes);
            memcpy(dst, pair, sizeof(pair));
            memcpy(dst + j.row, pair, sizeof(pair));
            src += Bytes;
            dst += sizeof(pair);
        }
    }
}

// Copies a job's bytes into write-combined staging memory (expanding 12-byte texels to 16 with alpha 1, or
// synthesizing mip 0 by 2x upsampling from mip 1 when j.src_width != 0).
void write_job(const UploadJob &j, uint8_t *out, const MetalFormatInfo &f, bool expand, uint32_t one)
{
    if (j.src_width != 0) {
        if (f.block_width == 1 && f.block_height == 1) {
            if (!expand && j.depth == 1 && j.width == j.src_width * 2 && j.height == j.src_height * 2) {
                switch (f.source_bytes) {
                case 1: return expand_texels<1>(j, out);
                case 2: return expand_texels<2>(j, out);
                case 4: return expand_texels<4>(j, out);
                case 8: return expand_texels<8>(j, out);
                case 16: return expand_texels<16>(j, out);
                }
            }
            for (uint32_t z = 0; z < j.depth; z++) {
                const uint32_t sz = (z >> 1) < j.src_depth ? (z >> 1) : j.src_depth - 1u;
                for (uint32_t y = 0; y < j.height; y++) {
                    const uint32_t sy = (y >> 1) < j.src_height ? (y >> 1) : j.src_height - 1u;
                    const uint8_t *src = j.source + (size_t)sz * j.source_image + (size_t)sy * j.source_row;
                    uint8_t *dst = out + (size_t)z * j.image + (size_t)y * j.row;
                    for (uint32_t x = 0; x < j.width; x++) {
                        const uint32_t sx = (x >> 1) < j.src_width ? (x >> 1) : j.src_width - 1u;
                        memcpy(dst + (size_t)x * f.bytes_per_block, src + (size_t)sx * f.source_bytes, f.source_bytes);
                        if (expand)
                            memcpy(dst + (size_t)x * 16u + 12u, &one, 4);
                    }
                }
            }
            return;
        }
        switch (f.pixel) {
        case MTLPixelFormatBC1_RGBA:
        case MTLPixelFormatBC1_RGBA_sRGB: return expand_blocks<2>(j, out);
        case MTLPixelFormatBC2_RGBA:
        case MTLPixelFormatBC2_RGBA_sRGB: return expand_blocks<4, 2>(j, out);
        case MTLPixelFormatBC3_RGBA:
        case MTLPixelFormatBC3_RGBA_sRGB: return expand_blocks<3, 2>(j, out);
        case MTLPixelFormatBC4_RUnorm: return expand_blocks<3>(j, out);
        case MTLPixelFormatBC5_RGUnorm:
        case MTLPixelFormatBC5_RGSnorm: return expand_blocks<3, 3>(j, out);
        default: return; // excluded by can_upsample_mip
        }
    }
    if (!expand) {
        memcpy(out, j.source, j.bytes);
        return;
    }
    for (uint32_t z = 0; z < j.depth; z++)
        for (uint32_t y = 0; y < j.blocks_h; y++) {
            const uint8_t *src = j.source + (size_t)z * j.source_image + (size_t)y * j.source_row;
            uint8_t *dst = out + (size_t)z * j.image + (size_t)y * j.row;
            for (uint32_t x = 0; x < j.blocks_w; x++) {
                memcpy(dst + x * 16u, src + x * 12u, 12);
                memcpy(dst + x * 16u + 12u, &one, 4);
            }
        }
}

void encode_job(id<MTLBlitCommandEncoder> blit, id<MTLBuffer> buffer, size_t offset, const UploadJob &j,
                id<MTLTexture> texture)
{
    [blit copyFromBuffer:buffer sourceOffset:offset sourceBytesPerRow:j.row sourceBytesPerImage:j.image
              sourceSize:MTLSizeMake(j.width, j.height, j.depth) toTexture:texture destinationSlice:j.slice
        destinationLevel:j.level destinationOrigin:MTLOriginMake(0, 0, 0)];
}

// Inside a frame: copied into the slot's staging ring and blitted by the frame's one upload encoder, committed ahead
// of the frame's commands (no CPU wait, no allocation in the steady state). Outside a frame (start-up): one staging
// buffer and an immediate submission.
gpu_result op_image_upload(s_gpu_backend *gpu, s_gpu_image *handle, const s_gpu_image_region *regions,
                           uint32_t region_count, const void *data, uint32_t size)
{
    MetalBackend &b = metal(gpu);
    MetalImage &image = *metal_image(handle);
    const MetalFormatInfo &f = image.format;
    if ((f.flags & k_metal_format_depth) != 0) {
        metal_log(b, "metal: uploads to depth / stencil images are not supported");
        return k_gpu_unsupported;
    }
    const bool is3d = image.texture.textureType == MTLTextureType3D;
    const bool expand = (f.flags & k_metal_format_expand_rgb32) != 0;
    const uint32_t one = (f.flags & k_metal_format_float32) != 0 ? 0x3f800000u : 1u;
    // reused across calls (no allocation once grown); one recording thread uploads at a time
    static thread_local std::vector<UploadJob> job_list;
    job_list.clear();
    bool has_mip0 = false;
    for (uint32_t r = 0; r < region_count; r++) {
        const s_gpu_image_region &g = regions[r];
        const uint32_t width = g.width, height = g.height, depth = is3d ? (g.depth ? g.depth : 1) : 1;
        if (width == 0 || height == 0 || g.mip_level >= image.desc.mip_levels)
            continue;
        const uint32_t blocks_w = (width + f.block_width - 1) / f.block_width;
        const uint32_t blocks_h = (height + f.block_height - 1) / f.block_height;
        const uint32_t row_pitch = g.row_pitch != 0 ? g.row_pitch : blocks_w * f.source_bytes;
        const uint32_t slice_pitch = g.slice_pitch != 0 ? g.slice_pitch : row_pitch * blocks_h;
        const size_t source_bytes = (size_t)slice_pitch * (depth - 1) + (size_t)row_pitch * (blocks_h - 1) +
                                    (size_t)blocks_w * f.source_bytes;
        const uint32_t layers = is3d ? 1 : (g.layer_count != 0 ? g.layer_count : 1);
        for (uint32_t l = 0; l < layers; l++) {
            const size_t offset = (size_t)g.offset + (size_t)slice_pitch * l;
            if (offset > size || source_bytes > size - offset) {
                metal_log(b, "metal: image_upload region %u layer %u is outside the %u bytes given", r, l, size);
                return k_gpu_error;
            }
            UploadJob j = {};
            j.source = (const uint8_t *)data + offset;
            j.source_row = row_pitch;
            j.source_image = slice_pitch;
            j.row = expand ? blocks_w * 16u : row_pitch;
            j.image = expand ? j.row * blocks_h : slice_pitch;
            j.bytes = expand ? (size_t)j.image * depth : source_bytes;
            j.blocks_w = blocks_w;
            j.blocks_h = blocks_h;
            j.level = g.mip_level;
            j.slice = g.base_layer + l;
            j.width = width;
            j.height = height;
            j.depth = depth;
            if (g.mip_level == 0)
                has_mip0 = true;
            job_list.push_back(j);
        }
    }
    // Metal ignores MTLSamplerDescriptor.lodMinClamp for texture sample variants with an explicit level() (e.g.
    // Xenos cubemaps and TEX_FETCH explicit-LOD reads). Split textures uploaded starting at mip 1 (first_level == 1)
    // would otherwise sample uninitialized private VRAM from mip 0: synthesize mip 0 by exact 2x upsampling from mip 1.
    if (!has_mip0 && !image.mip0_uploaded && image.desc.mip_levels > 1 && can_upsample_mip(f)) {
        const size_t base_count = job_list.size();
        const uint32_t dst_w = image.desc.width, dst_h = image.desc.height;
        const uint32_t dst_d = is3d ? image.desc.depth : 1u;
        const uint32_t dst_bw = (dst_w + f.block_width - 1u) / f.block_width;
        const uint32_t dst_bh = (dst_h + f.block_height - 1u) / f.block_height;
        const uint32_t dst_row = dst_bw * f.bytes_per_block;
        const uint32_t dst_img = dst_row * dst_bh;
        const size_t dst_bytes = (size_t)dst_img * dst_d;
        for (size_t i = 0; i < base_count; i++) {
            if (job_list[i].level != 1)
                continue;
            const UploadJob src_job = job_list[i]; // copy by value before push_back may reallocate
            UploadJob synth = {};
            synth.source = src_job.source;
            synth.source_row = src_job.source_row;
            synth.source_image = src_job.source_image;
            synth.row = dst_row;
            synth.image = dst_img;
            synth.bytes = dst_bytes;
            synth.blocks_w = dst_bw;
            synth.blocks_h = dst_bh;
            synth.level = 0;
            synth.slice = src_job.slice;
            synth.width = dst_w;
            synth.height = dst_h;
            synth.depth = dst_d;
            synth.src_width = src_job.width;
            synth.src_height = src_job.height;
            synth.src_depth = src_job.depth;
            job_list.push_back(synth);
        }
    }
    const UploadJob *jobs = job_list.data();
    const size_t count = job_list.size();
    if (count == 0)
        return k_gpu_ok;
    if (audit_enabled()) {
        uint64_t bytes = 0;
        for (size_t i = 0; i < count; i++)
            bytes += jobs[i].bytes;
        audit_upload(bytes);
    }
    id<MTLTexture> texture = image.texture;
    if (b.recording) {
        id<MTLBlitCommandEncoder> blit = metal_upload_blit_encoder(b);
        if (blit == nil)
            return k_gpu_device_lost;
        for (size_t i = 0; i < count; i++) {
            MetalUploadAllocation staging;
            if (!metal_staging_alloc(b, jobs[i].bytes, 256, &staging))
                return k_gpu_out_of_memory;
            write_job(jobs[i], (uint8_t *)staging.cpu, f, expand, one);
            encode_job(blit, staging.buffer, staging.offset, jobs[i], texture);
        }
        if (has_mip0)
            image.mip0_uploaded = 1;
        return k_gpu_ok;
    }
    size_t total = 0;
    for (size_t i = 0; i < count; i++)
        total = (total + jobs[i].bytes + 255) & ~(size_t)255;
    id<MTLBuffer> staging = [b.device newBufferWithLength:total options:MTLResourceStorageModeShared |
                                                                         MTLResourceCPUCacheModeWriteCombined];
    if (staging == nil)
        return k_gpu_out_of_memory;
    size_t at = 0;
    for (size_t i = 0; i < count; i++) {
        write_job(jobs[i], (uint8_t *)staging.contents + at, f, expand, one);
        at = (at + jobs[i].bytes + 255) & ~(size_t)255;
    }
    const UploadJob *list = jobs;
    const gpu_result result = metal_submit_immediate(b, ^(id<MTLCommandBuffer> commands) {
        id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
        size_t offset = 0;
        for (size_t i = 0; i < count; i++) {
            encode_job(blit, staging, offset, list[i], texture);
            offset = (offset + list[i].bytes + 255) & ~(size_t)255;
        }
        [blit endEncoding];
    });
    if (result == k_gpu_ok && has_mip0)
        image.mip0_uploaded = 1;
    return result;
}

// ---- samplers ----

MTLSamplerAddressMode address_mode(uint32_t mode)
{
    switch (mode) {
    case k_gpu_address_mirrored_repeat: return MTLSamplerAddressModeMirrorRepeat;
    case k_gpu_address_clamp_to_edge: return MTLSamplerAddressModeClampToEdge;
    case k_gpu_address_clamp_to_border: return MTLSamplerAddressModeClampToBorderColor;
    case k_gpu_address_mirror_clamp_to_edge: return MTLSamplerAddressModeMirrorClampToEdge;
    default: return MTLSamplerAddressModeRepeat;
    }
}

MTLSamplerBorderColor border_color(uint32_t color)
{
    switch (color) {
    case k_gpu_border_opaque_black: return MTLSamplerBorderColorOpaqueBlack;
    case k_gpu_border_opaque_white: return MTLSamplerBorderColorOpaqueWhite;
    default: return MTLSamplerBorderColorTransparentBlack;
    }
}

float canonical_zero(float v) { return v == 0.0f ? 0.0f : v; }

float clamp_sampler_lod_bias(float v)
{
    if (!(v == v))
        return 0.0f;
    if (v < -16.0f)
        return -16.0f;
    if (v > 15.999f)
        return 15.999f;
    return canonical_zero(v);
}

bool sampler_supports_lod_bias()
{
    static const bool supported = [MTLSamplerDescriptor instancesRespondToSelector:@selector(setLodBias:)] != NO;
    return supported;
}

// Sampler states are cached by their normalized effective descriptor. macOS 26+ supports MTLSamplerDescriptor.lodBias
// ([-16, 15.999], S4.6); on older macOS the bias is kept in MetalSamplerEntry::mip_lod_bias only. When anisotropy is
// active across multiple mips, promote nearest mip filtering to linear (matching D3D11 / D3D12 / GL and preventing
// discrete mip snapping on anisotropic bilinear textures).
gpu_sampler op_sampler_create(s_gpu_backend *gpu, const s_gpu_sampler_desc *desc)
{
    static_assert(sizeof(s_gpu_sampler_desc) == 13u * 4u, "no padding bytes in sampler cache key");
    MetalBackend &b = metal(gpu);
    const bool has_lod_bias = sampler_supports_lod_bias();
    const float aniso_in = desc->max_anisotropy;
    const uint32_t max_aniso = !(aniso_in > 1.0f) ? 1u
                               : aniso_in >= 16.0f ? 16u
                                                   : (uint32_t)(aniso_in + 0.5f);
    const float lod_min = desc->min_lod > 0.0f ? desc->min_lod : 0.0f;
    const float lod_max = (!(desc->max_lod == desc->max_lod) || desc->max_lod >= 1000.0f)
                              ? FLT_MAX
                              : (desc->max_lod > lod_min ? desc->max_lod : lod_min);
    const uint32_t mip_mode = (desc->mipmap_mode == k_gpu_filter_linear || (max_aniso > 1u && lod_max > lod_min))
                                  ? (uint32_t)k_gpu_filter_linear
                                  : (uint32_t)k_gpu_filter_nearest;
    const float lod_bias = has_lod_bias ? clamp_sampler_lod_bias(desc->mip_lod_bias) : 0.0f;

    s_gpu_sampler_desc key = {};
    key.mag_filter = desc->mag_filter == k_gpu_filter_linear ? (uint32_t)k_gpu_filter_linear
                                                             : (uint32_t)k_gpu_filter_nearest;
    key.min_filter = desc->min_filter == k_gpu_filter_linear ? (uint32_t)k_gpu_filter_linear
                                                             : (uint32_t)k_gpu_filter_nearest;
    key.mipmap_mode = mip_mode;
    key.address_u = (uint32_t)address_mode(desc->address_u);
    key.address_v = (uint32_t)address_mode(desc->address_v);
    key.address_w = (uint32_t)address_mode(desc->address_w);
    key.mip_lod_bias = lod_bias;
    key.max_anisotropy = (float)max_aniso;
    key.compare_enable = desc->compare_enable != 0 ? 1u : 0u;
    key.compare_op = key.compare_enable ? (desc->compare_op <= 7u ? desc->compare_op : 7u) : 0u;
    key.min_lod = lod_min;
    key.max_lod = lod_max;
    key.border_color = (uint32_t)border_color(desc->border_color);

    MetalStateCaches &caches = *b.state_caches;
    os_unfair_lock_lock(&caches.lock);
    auto found = caches.samplers.find(key);
    id<MTLSamplerState> state = found != caches.samplers.end() ? found->second : nil;
    os_unfair_lock_unlock(&caches.lock);
    if (state == nil) {
        MTLSamplerDescriptor *d = [MTLSamplerDescriptor new];
        d.magFilter = key.mag_filter == k_gpu_filter_linear ? MTLSamplerMinMagFilterLinear
                                                            : MTLSamplerMinMagFilterNearest;
        d.minFilter = key.min_filter == k_gpu_filter_linear ? MTLSamplerMinMagFilterLinear
                                                            : MTLSamplerMinMagFilterNearest;
        d.mipFilter = key.mipmap_mode == k_gpu_filter_linear ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
        d.sAddressMode = (MTLSamplerAddressMode)key.address_u;
        d.tAddressMode = (MTLSamplerAddressMode)key.address_v;
        d.rAddressMode = (MTLSamplerAddressMode)key.address_w;
        d.borderColor = (MTLSamplerBorderColor)key.border_color;
        d.maxAnisotropy = (NSUInteger)max_aniso;
        d.lodMinClamp = lod_min;
        d.lodMaxClamp = lod_max;
        if (has_lod_bias && lod_bias != 0.0f)
            ((void (*)(id, SEL, float))objc_msgSend)(d, @selector(setLodBias:), lod_bias);
        // e_gpu_compare_op and MTLCompareFunction share the order never .. always
        d.compareFunction = key.compare_enable ? (MTLCompareFunction)key.compare_op : MTLCompareFunctionNever;
        d.normalizedCoordinates = YES;
        d.supportArgumentBuffers = YES;
        state = [b.device newSamplerStateWithDescriptor:d];
        if (state == nil) {
            metal_log(b, "metal: a sampler state could not be made");
            return GPU_NULL_HANDLE;
        }
        os_unfair_lock_lock(&caches.lock);
        auto inserted = caches.samplers.emplace(key, state);
        state = inserted.first->second; // a racing creator's state wins
        os_unfair_lock_unlock(&caches.lock);
        audit_sampler(b, *desc, inserted.second ? d : nil, lod_bias);
    } else {
        audit_sampler(b, *desc, nil, lod_bias);
    }
    return (gpu_sampler)(uintptr_t)b.samplers.insert(MetalSamplerEntry{state, desc->mip_lod_bias});
}

void op_sampler_destroy(s_gpu_backend *gpu, gpu_sampler sampler)
{
    if (sampler != GPU_NULL_HANDLE)
        metal(gpu).samplers.remove((uint64_t)(uintptr_t)sampler); // the state stays in the cache
}

// ---- render targets ----

s_gpu_render_target *op_render_target_create(s_gpu_backend *gpu, uint32_t width, uint32_t height, uint32_t color_format,
                                             uint32_t flags)
{
    MetalBackend &b = metal(gpu);
    MetalRenderTarget *target = new (std::nothrow) MetalRenderTarget{};
    if (target == nullptr)
        return nullptr;
    target->width = width;
    target->height = height;
    s_gpu_image_desc color = {};
    color.view_type = k_gpu_view_2d;
    color.format = color_format;
    color.width = width;
    color.height = height;
    color.depth = color.mip_levels = color.array_layers = 1;
    color.usage = k_gpu_image_sampled | k_gpu_image_transfer_src | k_gpu_image_transfer_dst |
                  k_gpu_image_color_attachment | ((flags & k_gpu_render_target_storage) ? k_gpu_image_storage : 0u);
    target->color = image_create(b, color);
    if (target->color != nullptr && (flags & k_gpu_render_target_depth) != 0) {
        s_gpu_image_desc depth = color;
        depth.format = b.base.caps.depth_stencil_format;
        depth.usage = k_gpu_image_sampled | k_gpu_image_transfer_src | k_gpu_image_transfer_dst |
                      k_gpu_image_depth_stencil_attachment;
        target->depth = image_create(b, depth);
    }
    const uint32_t bytes = metal_format_info(color_format).bytes_per_block;
    target->readback_row_pitch = (width * bytes + 255u) & ~255u;
    s_gpu_buffer *readback = op_buffer_create(gpu, target->readback_row_pitch * height,
                                              k_gpu_buffer_transfer_dst, k_gpu_memory_readback);
    target->readback = metal_buffer(readback);
    if (target->color == nullptr || target->readback == nullptr ||
        ((flags & k_gpu_render_target_depth) != 0 && target->depth == nullptr)) {
        image_delete(b, target->color);
        image_delete(b, target->depth);
        delete target->readback;
        delete target;
        return nullptr;
    }
    return reinterpret_cast<s_gpu_render_target *>(target);
}

void op_render_target_destroy(s_gpu_backend *gpu, s_gpu_render_target *handle)
{
    MetalBackend &b = metal(gpu);
    MetalRenderTarget *target = metal_render_target(handle);
    if (target == nullptr)
        return;
    b.view_epoch.fetch_add(1);
    image_delete(b, target->color);
    image_delete(b, target->depth);
    delete target->readback;
    delete target;
}

void op_render_target_get_info(const s_gpu_backend *, const s_gpu_render_target *handle, s_gpu_render_target_info *out)
{
    const MetalRenderTarget *target = metal_render_target(handle);
    out->width = target->width;
    out->height = target->height;
    out->color_format = target->color->desc.format;
    out->depth_format = target->depth != nullptr ? target->depth->desc.format : (uint32_t)k_gpu_format_undefined;
    out->readback_row_pitch = target->readback_row_pitch;
}

s_gpu_image *op_render_target_color_image(s_gpu_backend *, s_gpu_render_target *handle)
{
    return reinterpret_cast<s_gpu_image *>(metal_render_target(handle)->color);
}

const void *op_render_target_read(s_gpu_backend *, s_gpu_render_target *handle)
{
    return metal_render_target(handle)->readback->contents; // shared: coherent once the frame finished
}

// ---- format queries ----

// Apple GPUs write every ordinary color format from shaders except sRGB, the 16-bit packed and compressed ones; the
// stand-in formats (approx / swap_rb / expand) would write the wrong bits.
uint32_t op_format_storage(s_gpu_backend *, uint32_t format)
{
    const MetalFormatInfo &f = metal_format_info(format);
    const uint32_t refused = k_metal_format_approx | k_metal_format_swap_rb | k_metal_format_expand_rgb32 |
                             k_metal_format_compressed | k_metal_format_depth | k_metal_format_srgb |
                             k_metal_format_packed16;
    return f.pixel != MTLPixelFormatInvalid && (f.flags & refused) == 0 ? 1u : 0u;
}

uint32_t op_format_blendable_filterable(s_gpu_backend *gpu, uint32_t format)
{
    const MetalFormatInfo &f = metal_format_info(format);
    const uint32_t refused = k_metal_format_integer | k_metal_format_compressed | k_metal_format_depth |
                             k_metal_format_swap_rb | k_metal_format_expand_rgb32;
    if (f.pixel == MTLPixelFormatInvalid || (f.flags & refused) != 0)
        return 0;
    if ((f.flags & k_metal_format_float32) != 0)
        return metal(gpu).float32_filtering;
    return 1;
}

} // namespace

void metal_resources_fill_ops(s_gpu_backend_ops &o)
{
    o.format_storage = op_format_storage;
    o.format_blendable_filterable = op_format_blendable_filterable;
    o.buffer_create = op_buffer_create;
    o.buffer_destroy = op_buffer_destroy;
    o.buffer_retire = op_buffer_retire;
    o.buffer_mapped = op_buffer_mapped;
    o.buffer_invalidate = op_buffer_invalidate;
    o.buffer_download = op_buffer_download;
    o.buffer_upload = op_buffer_upload;
    o.buffer_device_address = op_buffer_device_address;
    o.image_create = op_image_create;
    o.image_destroy = op_image_destroy;
    o.image_retire = op_image_retire;
    o.image_get_desc = op_image_get_desc;
    o.image_view = op_image_view;
    o.image_sampled_view = op_image_sampled_view;
    o.image_array_view = op_image_array_view;
    o.image_swizzled_view = op_image_swizzled_view;
    o.image_upload = op_image_upload;
    o.sampler_create = op_sampler_create;
    o.sampler_destroy = op_sampler_destroy;
    o.render_target_create = op_render_target_create;
    o.render_target_destroy = op_render_target_destroy;
    o.render_target_get_info = op_render_target_get_info;
    o.render_target_color_image = op_render_target_color_image;
    o.render_target_read = op_render_target_read;
}
