// port/sdk/d3d: the native Metal backend's helper compute passes and presentation (metal_internal.h):
// cmd_reinterpret_7e3, cmd_convert_pwl, cmd_downscale_image, cmd_pack_depth_stencil, cmd_apply_display_gamma,
// cmd_scale_image_rect, cmd_blit_to_swapchain, and the surface / swapchain creation that replaces the core's defaults.
//
// The helpers are hand ports of the HLSL compute shaders (edram_7e3.hlsl, pwl_convert.hlsl + pwl_curve.hlsli,
// resolve_downscale.hlsl, depth_pack.hlsl, display_gamma.hlsl, resolve_scale.hlsl, aa_post.hlsl) to MSL: no dxc / SPIR-V on macOS.
// The source below is compiled once per backend with newLibraryWithSource: on a background queue, started when the
// surface is made (the frontend's start-up); the first helper op waits for it if it has not finished. Fast math is off
// so the float arithmetic (7e3 / 20e4 rounding, PWL truncation) is the HLSL's IEEE arithmetic.
//
// Differences from the HLSL that do not change results: out-of-range source reads return 0 (HLSL Load semantics) and
// out-of-range destination writes are dropped (robust storage writes) by explicit checks, since Metal leaves
// both undefined; one texel per thread everywhere (display_gamma's SPIR-V build does two per thread for occupancy).
//
// Presentation: CAMetalLayer with 3 drawables, displaySyncEnabled from the vsync setting unless the frame rate
// cap is paced (metal_schedule_present: display sync and a minimum duration per frame), framebufferOnly, opaque,
// BGRA8Unorm (the display image already holds display-gamma values: no sRGB encode: a UNORM drawable),
// drawableSize the render size widened to the window's aspect (metal_present_fit_drawable: 2560x1600 in a 3360x2100
// backing, so the blit is 1:1 and only the compositor scales, once; capped at the window's pixels;
// HALO3_METAL_DRAWABLE=window: the backing pixels as before). cmd_blit_to_swapchain draws
// the final image into the drawable with a full-screen triangle (linear filter, as a LINEAR
// blit) inside a viewport letterboxed / pillarboxed to the image's aspect (9:5 shown as 16:9), black bars from the
// pass's clear (free on a tile GPU). The drawable is taken by swapchain_acquire, which the frontend calls right before
// the blit, after the frame's rendering is recorded.
//
// HALO3_METAL_HELPER_SELFTEST=1: when the surface is made, every kernel and the blit run once on tiny textures and the
// results are checked against known values (logged "metal: helper self-test ...").
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <Foundation/Foundation.h>
#include "metal_pass_trace.h"
#include <atomic>
#include <dispatch/dispatch.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
extern "C" {
#include "../runtime/port_window.h"
}

// HALO3_METAL_HELPER_SELFTEST (defined at the end of the file).
static bool metal_present_selftest(MetalBackend &b);

// ---- the MSL source of the helpers ----

namespace {

const char k_helper_source[] = R"MSL(
#include <metal_stdlib>
using namespace metal;
#pragma clang fp contract(off)

// edram_7e3.hlsl / display_gamma.hlsl float_to_7e3 (DirectXTex / xenia PreClampedFloat32To7e3)
static uint float_to_7e3(float value)
{
    const float clamped = min(max(value, 0.0f), 31.875f);
    uint bits = as_type<uint>(clamped);
    if (bits < 0x3e800000u) {
        const uint shift = min(125u - (bits >> 23), 24u);
        bits = ((bits & 0x7fffffu) | 0x800000u) >> shift;
    } else {
        bits -= 124u << 23;
    }
    return ((bits + 0x7fffu + ((bits >> 16) & 1u)) >> 16) & 0x3ffu;
}

// pwl_curve.hlsli
static float pwl_to_linear(float gamma)
{
    gamma = saturate(gamma);
    float scale, offset;
    if (gamma >= 96.0f / 255.0f) {
        if (gamma >= 192.0f / 255.0f) { scale = 8.0f / 1024.0f; offset = -1024.0f; }
        else                          { scale = 4.0f / 1024.0f; offset = -256.0f; }
    } else {
        if (gamma >= 64.0f / 255.0f)  { scale = 2.0f / 1024.0f; offset = -64.0f; }
        else                          { scale = 1.0f / 1024.0f; offset = 0.0f; }
    }
    float value = gamma * ((255.0f * 1024.0f) * scale) + offset;
    value += trunc(value * scale);
    return value * (1.0f / 1023.0f);
}

static float linear_to_pwl(float value)
{
    value = saturate(value);
    float scale, offset;
    if (value >= 128.0f / 1023.0f) {
        if (value >= 512.0f / 1023.0f) { scale = 1023.0f / 8.0f; offset = 128.0f / 255.0f; }
        else                           { scale = 1023.0f / 4.0f; offset = 64.0f / 255.0f; }
    } else {
        if (value >= 64.0f / 1023.0f)  { scale = 1023.0f / 2.0f; offset = 32.0f / 255.0f; }
        else                           { scale = 1023.0f; offset = 0.0f; }
    }
    return trunc(value * scale + 1.0f / 64.0f) * (1.0f / 255.0f) + offset;
}

// HLSL Texture2D.Load: 0 outside the texture
static float4 load(texture2d<float, access::read> t, int2 at)
{
    if (at.x < 0 || at.y < 0 || uint(at.x) >= t.get_width() || uint(at.y) >= t.get_height())
        return float4(0.0f);
    return t.read(uint2(at));
}

// edram_7e3.hlsl
kernel void h3_edram_7e3(texture2d<float, access::read> source [[texture(0)]],
                         texture2d<float, access::write> destination [[texture(1)]],
                         uint2 id [[thread_position_in_grid]])
{
    if (id.x >= destination.get_width() || id.y >= destination.get_height())
        return;
    const float4 color = load(source, int2(id));
    const uint3 encoded = uint3(float_to_7e3(color.r), float_to_7e3(color.g), float_to_7e3(color.b));
    destination.write(float4(float3(encoded) / 1023.0f, saturate(color.a)), id);
}

// pwl_convert.hlsl (PWL_ENCODE 0 / 1)
static float4 pwl_decoded(float4 color)
{
    return float4(pwl_to_linear(color.r), pwl_to_linear(color.g), pwl_to_linear(color.b), color.a);
}

static float4 pwl_encoded(float4 color)
{
    return float4(linear_to_pwl(color.r), linear_to_pwl(color.g), linear_to_pwl(color.b), color.a);
}

static bool pwl_in_range(texture2d<float, access::read> source, texture2d<float, access::write> destination, uint2 id)
{
    const uint2 extent = min(uint2(destination.get_width(), destination.get_height()),
                             uint2(source.get_width(), source.get_height()));
    return all(id < extent);
}

kernel void h3_pwl_decode(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          uint2 id [[thread_position_in_grid]])
{
    if (!pwl_in_range(source, destination, id))
        return;
    destination.write(pwl_decoded(source.read(id)), id);
}

kernel void h3_pwl_encode(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          uint2 id [[thread_position_in_grid]])
{
    if (!pwl_in_range(source, destination, id))
        return;
    destination.write(pwl_encoded(source.read(id)), id);
}

// resolve_downscale.hlsl
kernel void h3_resolve_downscale(texture2d<float, access::read> source [[texture(0)]],
                                 texture2d<float, access::write> destination [[texture(1)]],
                                 uint2 id [[thread_position_in_grid]])
{
    const uint width = destination.get_width(), height = destination.get_height();
    if (id.x >= width || id.y >= height)
        return;
    const uint2 n = uint2(source.get_width() / width, source.get_height() / height);
    const int2 first = int2(id * n);
    float4 sum = float4(0.0f);
    for (uint y = 0; y < n.y; y++)
        for (uint x = 0; x < n.x; x++)
            sum += load(source, first + int2(int(x), int(y)));
    destination.write(sum / float(n.x * n.y), id);
}

// depth_pack.hlsl: float32 -> 20e4 (xenia-edge XeFloat32To20e4)
static uint float32_to_20e4(uint f)
{
    f = min(f <= 0x7fffffffu ? f : 0u, 0x3ffffff8u);
    const uint denormalized = ((f & 0x7fffffu) | 0x800000u) >> min(113u - (f >> 23u), 24u);
    uint f24 = f < 0x38800000u ? denormalized : f + 0xc8000000u;
    f24 += 3u + ((f24 >> 3u) & 1u);
    return (f24 >> 3u) & 0xffffffu;
}

static void depth_pack(depth2d<float, access::read> depth, texture2d<float, access::write> destination,
                       texture2d<uint, access::read> stencil, uint2 id, bool unorm24)
{
    if (id.x >= destination.get_width() || id.y >= destination.get_height())
        return;
    const bool inside = id.x < depth.get_width() && id.y < depth.get_height();
    const float z = inside ? depth.read(id) : 0.0f;
    const uint s = inside ? stencil.read(id).r : 0u;
    const uint z24 = unorm24 ? uint(saturate(z) * 16777215.0f + 0.5f) : float32_to_20e4(as_type<uint>(z));
    const uint word = (z24 << 8) | (s & 0xffu);
    destination.write(float4((uint4(word) >> uint4(0, 8, 16, 24)) & 0xffu) / 255.0f, id);
}

kernel void h3_depth_pack_20e4(depth2d<float, access::read> depth [[texture(0)]],
                               texture2d<float, access::write> destination [[texture(1)]],
                               texture2d<uint, access::read> stencil [[texture(2)]],
                               uint2 id [[thread_position_in_grid]])
{
    depth_pack(depth, destination, stencil, id, false);
}

kernel void h3_depth_pack_unorm24(depth2d<float, access::read> depth [[texture(0)]],
                                  texture2d<float, access::write> destination [[texture(1)]],
                                  texture2d<uint, access::read> stencil [[texture(2)]],
                                  uint2 id [[thread_position_in_grid]])
{
    depth_pack(depth, destination, stencil, id, true);
}

// display_gamma.hlsl
struct display_ramp {
    uint4 header;      // x: 0 none, 1 table, 2 PWL; y: 1 when the source is a float 7e3 target
    uint4 table[256];
};

static float apply_pwl(uint input, uint segment)
{
    const uint base = (segment & 0xffffu) >> 6;
    const uint delta = segment >> 22;
    return saturate((float(base) + float((input & 7u) * delta) * (1.0f / 8.0f)) * (1.0f / 1023.0f));
}

static float apply_table(uint word) { return float(word >> 6) * (1.0f / 1023.0f); }

static float4 display_gamma(constant display_ramp &ramp, float3 raw)
{
    float3 output;
    if (ramp.header.y != 0u) {
        const uint3 input = uint3(float_to_7e3(raw.r), float_to_7e3(raw.g), float_to_7e3(raw.b));
        if (ramp.header.x == 2u) {
            output.r = apply_pwl(input.r, ramp.table[input.r >> 3].x);
            output.g = apply_pwl(input.g, ramp.table[input.g >> 3].y);
            output.b = apply_pwl(input.b, ramp.table[input.b >> 3].z);
        } else if (ramp.header.x == 1u) {
            const uint3 idx = uint3(float3(input) * (255.0f / 1023.0f) + 0.5f);
            output.r = apply_table(ramp.table[idx.r].x);
            output.g = apply_table(ramp.table[idx.g].y);
            output.b = apply_table(ramp.table[idx.b].z);
        } else {
            output = float3(input) * (1.0f / 1023.0f);
        }
    } else {
        const float3 color = saturate(raw);
        if (ramp.header.x == 2u) {
            const uint3 input = uint3(color * 1023.0f + 0.5f);
            output.r = apply_pwl(input.r, ramp.table[input.r >> 3].x);
            output.g = apply_pwl(input.g, ramp.table[input.g >> 3].y);
            output.b = apply_pwl(input.b, ramp.table[input.b >> 3].z);
        } else if (ramp.header.x == 1u) {
            const uint3 input = uint3(color * 255.0f + 0.5f);
            output.r = apply_table(ramp.table[input.r].x);
            output.g = apply_table(ramp.table[input.g].y);
            output.b = apply_table(ramp.table[input.b].z);
        } else {
            output = color;
        }
    }
    return float4(output, 1.0f);
}

kernel void h3_display_gamma(texture2d<float, access::read> source [[texture(0)]],
                             texture2d<float, access::write> destination [[texture(1)]],
                             constant display_ramp &ramp [[buffer(0)]],
                             uint2 id [[thread_position_in_grid]])
{
    if (id.x >= destination.get_width() || id.y >= destination.get_height())
        return;
    destination.write(display_gamma(ramp, load(source, int2(id)).rgb), id);
}

// resolve_scale.hlsl (both builds: Metal writes any float format without a declared storage format)
struct scale_parameters {
    int4 rect;    // x, y, width, height
    float4 scale; // .x 2^bias; .y non-zero: clamp to [.z, .w]
};

kernel void h3_resolve_scale(texture2d<float, access::read> source [[texture(0)]],
                             texture2d<float, access::write> destination [[texture(1)]],
                             constant scale_parameters &p [[buffer(0)]],
                             uint2 id [[thread_position_in_grid]])
{
    if (id.x >= uint(p.rect.z) || id.y >= uint(p.rect.w))
        return;
    const int2 at = p.rect.xy + int2(id);
    if (at.x < 0 || at.y < 0 || uint(at.x) >= destination.get_width() || uint(at.y) >= destination.get_height())
        return;
    const float4 v = load(source, at) * p.scale.x;
    destination.write(p.scale.y != 0.0f ? clamp(v, p.scale.z, p.scale.w) : v, uint2(at));
}

// Pre-HUD FXAA and SMAA, ported from this project's aa_post.hlsl (Summer's port).
// Clamp reads to the local player viewport. Preserve the scene's alpha and HDR range.
// The 7e3 target stores biased linear light. light.x undoes the bias, or is zero for display-space RGB.
struct aa_parameters {
    int4 rect;
    float4 light;
};

static float perceptual_luma(float3 rgb, float light_scale)
{
    if (light_scale == 0.0f)
        return dot(saturate(rgb), float3(0.299f, 0.587f, 0.114f));
    float3 c = max(rgb, 0.0f) * light_scale;
    // Gentle shoulder above 1.0 so bright HDR highlights don't blow out edge contrast
    c = c / (1.0f + c * 0.25f);
    float l = dot(c, float3(0.299f, 0.587f, 0.114f));
    return sqrt(max(l, 0.0f));
}

// Color as the eye sees it, for blending: the square root up to white, and a slower curve above it. Blended as linear
// light, the steps between a bright and a dark surface come out nearly as bright as the bright one and still show.
static float3 to_seen(float3 rgb, float light_scale)
{
    if (light_scale == 0.0f)
        return rgb;
    const float3 c = max(rgb, 0.0f) * light_scale;
    return mix(sqrt(c), 1.0f + 0.5f * log(max(c, 1.0f)), step(float3(1.0f), c));
}

static float3 from_seen(float3 seen, float light_scale)
{
    if (light_scale == 0.0f)
        return seen;
    return mix(seen * seen, exp(2.0f * (max(seen, 1.0f) - 1.0f)), step(float3(1.0f), seen)) / light_scale;
}

static int2 clamp_rect(int2 p, int4 r)
{
    return clamp(p, r.xy, r.xy + r.zw - int2(1, 1));
}


static float4 fetch_clamped(texture2d<float, access::read> source, int4 rect, int2 p)
{
    return source.read(uint2(clamp_rect(p, rect)));
}

static float luma_at(texture2d<float, access::read> source, int4 rect, float light_scale, int2 p)
{
    return perceptual_luma(fetch_clamped(source, rect, p).rgb, light_scale);
}

static float4 weight_at(texture2d<float, access::read> weights, int4 rect, int2 p)
{
    if (any(p < rect.xy) || any(p >= rect.xy + rect.zw))
        return float4(0.0f);
    return weights.read(uint2(p));
}

static float2 edge_at(texture2d<float, access::read> edges, int4 rect, int2 p)
{
    return weight_at(edges, rect, p).rg;
}

static float3 seen_at(texture2d<float, access::read> source, int4 rect, float light_scale, int2 p)
{
    return to_seen(fetch_clamped(source, rect, p).rgb, light_scale);
}

// Interpolate the four lumas, so FXAA compares edge samples in the same space as its reference.
static float luma_bilinear(texture2d<float, access::read> source, int4 rect, float light_scale, float2 p)
{
    float2 f = floor(p);
    float2 w = p - f;
    int2 p0 = int2(f);
    float c00 = luma_at(source, rect, light_scale, p0);
    float c10 = luma_at(source, rect, light_scale, p0 + int2(1, 0));
    float c01 = luma_at(source, rect, light_scale, p0 + int2(0, 1));
    float c11 = luma_at(source, rect, light_scale, p0 + int2(1, 1));
    return mix(mix(c00, c10, w.x), mix(c01, c11, w.x), w.y);
}

static float3 seen_bilinear(texture2d<float, access::read> source, int4 rect, float light_scale, float2 p)
{
    float2 f = floor(p);
    float2 w = p - f;
    int2 p0 = int2(f);
    float3 c00 = seen_at(source, rect, light_scale, p0);
    float3 c10 = seen_at(source, rect, light_scale, p0 + int2(1, 0));
    float3 c01 = seen_at(source, rect, light_scale, p0 + int2(0, 1));
    float3 c11 = seen_at(source, rect, light_scale, p0 + int2(1, 1));
    return mix(mix(c00, c10, w.x), mix(c01, c11, w.x), w.y);
}

kernel void h3_fxaa(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          constant aa_parameters &params [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    const int4 rect = params.rect;
    const float light_scale = params.light.x;
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float4 rgbaM = fetch_clamped(source, rect, at);
    const float lumaM = perceptual_luma(rgbaM.rgb, light_scale);
    const float lumaN = luma_at(source, rect, light_scale, at + int2(0, -1));
    const float lumaS = luma_at(source, rect, light_scale, at + int2(0, 1));
    const float lumaW = luma_at(source, rect, light_scale, at + int2(-1, 0));
    const float lumaE = luma_at(source, rect, light_scale, at + int2(1, 0));

    const float rangeMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
    const float rangeMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
    const float range = rangeMax - rangeMin;

    if (range < max(0.0312f, rangeMax * 0.125f))
    {
        destination.write(rgbaM, uint2(at));
        return;
    }

    const float lumaNW = luma_at(source, rect, light_scale, at + int2(-1, -1));
    const float lumaNE = luma_at(source, rect, light_scale, at + int2(1, -1));
    const float lumaSW = luma_at(source, rect, light_scale, at + int2(-1, 1));
    const float lumaSE = luma_at(source, rect, light_scale, at + int2(1, 1));

    const float lumaNS = lumaN + lumaS;
    const float lumaWE = lumaW + lumaE;
    const float lumaCornersN = lumaNW + lumaNE;
    const float lumaCornersS = lumaSW + lumaSE;
    const float lumaCornersW = lumaNW + lumaSW;
    const float lumaCornersE = lumaNE + lumaSE;

    const float edgeHorz =
        abs(-2.0f * lumaW + lumaCornersW) +
        abs(-2.0f * lumaM + lumaNS) * 2.0f +
        abs(-2.0f * lumaE + lumaCornersE);
    const float edgeVert =
        abs(-2.0f * lumaN + lumaCornersN) +
        abs(-2.0f * lumaM + lumaWE) * 2.0f +
        abs(-2.0f * lumaS + lumaCornersS);
    const bool isHorz = (edgeHorz >= edgeVert);

    float luma1 = isHorz ? lumaN : lumaW;
    float luma2 = isHorz ? lumaS : lumaE;
    const float grad1 = abs(luma1 - lumaM);
    const float grad2 = abs(luma2 - lumaM);
    const bool is1Steepest = (grad1 >= grad2);
    const float gradScaled = 0.25f * max(grad1, grad2);

    float stepLength = is1Steepest ? -1.0f : 1.0f;
    float lumaLocalAvg = 0.5f * ((is1Steepest ? luma1 : luma2) + lumaM);

    float2 currentPos = float2(at);
    if (isHorz)
        currentPos.y += stepLength * 0.5f;
    else
        currentPos.x += stepLength * 0.5f;

    const float2 offset = isHorz ? float2(1.0f, 0.0f) : float2(0.0f, 1.0f);
    float2 pos1 = currentPos - offset;
    float2 pos2 = currentPos + offset;

    float lumaEnd1 = luma_bilinear(source, rect, light_scale, pos1) - lumaLocalAvg;
    float lumaEnd2 = luma_bilinear(source, rect, light_scale, pos2) - lumaLocalAvg;
    bool reached1 = abs(lumaEnd1) >= gradScaled;
    bool reached2 = abs(lumaEnd2) >= gradScaled;
    bool reachedBoth = reached1 && reached2;

    if (!reached1) pos1 -= offset;
    if (!reached2) pos2 += offset;

    const float k_steps[10] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.5f, 2.0f, 2.0f, 2.0f, 2.0f, 4.0f };
    if (!reachedBoth)
    {
        for (int i = 0; i < 10; i++)
        {
            if (!reached1)
                lumaEnd1 = luma_bilinear(source, rect, light_scale, pos1) - lumaLocalAvg;
            if (!reached2)
                lumaEnd2 = luma_bilinear(source, rect, light_scale, pos2) - lumaLocalAvg;
            reached1 = abs(lumaEnd1) >= gradScaled;
            reached2 = abs(lumaEnd2) >= gradScaled;
            reachedBoth = reached1 && reached2;
            if (!reached1) pos1 -= offset * k_steps[i];
            if (!reached2) pos2 += offset * k_steps[i];
            if (reachedBoth) break;
        }
    }

    const float dist1 = isHorz ? (float(at.x) - pos1.x) : (float(at.y) - pos1.y);
    const float dist2 = isHorz ? (pos2.x - float(at.x)) : (pos2.y - float(at.y));
    const bool isDir1 = dist1 < dist2;
    const float distMin = min(dist1, dist2);
    const float edgeThickness = dist1 + dist2;
    const float pixelOffset = -distMin / max(edgeThickness, 1e-4f) + 0.5f;

    const bool isLumaMSmaller = lumaM < lumaLocalAvg;
    const bool correctVariation = ((isDir1 ? lumaEnd1 : lumaEnd2) < 0.0f) != isLumaMSmaller;
    float finalOffset = correctVariation ? pixelOffset : 0.0f;

    // Subpixel aliasing (moderate 0.75 cap to keep texture crispness)
    const float lumaAvg = (1.0f / 12.0f) * (2.0f * (lumaNS + lumaWE) + lumaCornersW + lumaCornersE);
    const float subpix1 = saturate(abs(lumaAvg - lumaM) / range);
    const float subpix2 = (-2.0f * subpix1 + 3.0f) * subpix1 * subpix1;
    const float subpixOffset = subpix2 * subpix2 * 0.75f;
    finalOffset = max(finalOffset, subpixOffset);

    float2 finalPos = float2(at);
    if (isHorz)
        finalPos.y += finalOffset * stepLength;
    else
        finalPos.x += finalOffset * stepLength;

    const float3 result = seen_bilinear(source, rect, light_scale, finalPos);
    destination.write(float4(from_seen(result, light_scale), rgbaM.a), uint2(at));
}

kernel void h3_smaa_edge(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          constant aa_parameters &params [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    const int4 rect = params.rect;
    const float light_scale = params.light.x;
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float k_threshold = 0.05f; // SMAA Ultra preset threshold
    const float k_local_contrast_adaptation = 2.0f;

    const float L = luma_at(source, rect, light_scale, at);
    const float Lleft = luma_at(source, rect, light_scale, at + int2(-1, 0));
    const float Ltop = luma_at(source, rect, light_scale, at + int2(0, -1));

    float2 delta;
    delta.x = abs(L - Lleft); // vertical edge on left border
    delta.y = abs(L - Ltop);  // horizontal edge on top border

    float2 edges = step(float2(k_threshold, k_threshold), delta);
    if (dot(edges, float2(1.0f, 1.0f)) == 0.0f)
    {
        destination.write(float4(0.0f, 0.0f, 0.0f, 0.0f), uint2(at));
        return;
    }

    const float Lright = luma_at(source, rect, light_scale, at + int2(1, 0));
    const float Lbottom = luma_at(source, rect, light_scale, at + int2(0, 1));
    const float Lleftleft = luma_at(source, rect, light_scale, at + int2(-2, 0));
    const float Ltoptop = luma_at(source, rect, light_scale, at + int2(0, -2));

    float maxDelta = max(delta.x, delta.y);
    maxDelta = max(maxDelta, abs(L - Lright));
    maxDelta = max(maxDelta, abs(L - Lbottom));
    maxDelta = max(maxDelta, abs(Lleft - Lleftleft));
    maxDelta = max(maxDelta, abs(Ltop - Ltoptop));

    edges *= step(maxDelta, k_local_contrast_adaptation * delta);
    destination.write(float4(edges.x, edges.y, 0.0f, 0.0f), uint2(at));
}

// 1 for the end of the run that is nearer to this pixel, half for each when they are as far
static float2 nearer_end(int d1, int d2)
{
    return d1 == d2 ? float2(0.5f, 0.5f) : d1 < d2 ? float2(1.0f, 0.0f) : float2(0.0f, 1.0f);
}

// Keeps square corners: blend only a quarter there, as SMAA's corner rounding of 25 does. At a corner the crossing
// edge goes on past its first pixel. At a step of a slanted edge it does not, and those are what to smooth.
// past_neg / past_pos: whether it goes on, at the two ends, on the negative and on the positive side.
static float2 corner_factor(float2 near, float2 past_neg, float2 past_pos)
{
    return saturate(1.0f - 0.75f * float2(dot(near, past_neg), dot(near, past_pos)));
}

// Analytical SMAA trapezoidal crossing-edge area for a line of length (d1 + d2 + 1)
// with crossing indicators (e1, e2) in {0, 1, 2, 3}:
//   bit 0 = crossing edge on negative side (up for horizontal, left for vertical)
//   bit 1 = crossing edge on positive side (down for horizontal, right for vertical)
// Returns (weight_neg, weight_pos) in [0, 0.5].
static float2 smaa_area(float d1, float d2, int e1, int e2)
{
    const float total = d1 + d2 + 1.0f;
    // Signed crossing offsets: -0.5 for neg side, +0.5 for pos side, 0 for none/both
    const float s1 = (e1 == 1) ? -0.5f : ((e1 == 2) ? 0.5f : 0.0f);
    const float s2 = (e2 == 1) ? -0.5f : ((e2 == 2) ? 0.5f : 0.0f);

    if (s1 == 0.0f && s2 == 0.0f)
        return float2(0.0f, 0.0f);

    // Line height at left and right of this pixel (center at x = d1 + 0.5)
    float yA = mix(s1, s2, d1 / total);
    float yB = mix(s1, s2, (d1 + 1.0f) / total);

    // Same-side U-shape (both endpoints bend in same direction): keep gentle
    if (s1 * s2 > 0.0f)
    {
        float dist = min(d1, d2);
        float halfLen = 0.5f * total;
        float h = 0.5f * saturate(1.0f - (dist + 0.5f) / max(halfLen, 1.0f));
        return (s1 < 0.0f) ? float2(h, 0.0f) : float2(0.0f, h);
    }

    // Z-shape or L-shape: compute exact trapezoidal area on negative and positive sides
    if (yA * yB >= 0.0f)
    {
        float area = 0.5f * (abs(yA) + abs(yB));
        return (yA + yB < 0.0f) ? float2(area, 0.0f) : float2(0.0f, area);
    }
    else
    {
        // Zero crossing inside this pixel
        float t = abs(yA) / (abs(yA) + abs(yB));
        float areaA = 0.5f * abs(yA) * t;
        float areaB = 0.5f * abs(yB) * (1.0f - t);
        return (yA < 0.0f) ? float2(areaA, areaB) : float2(areaB, areaA);
    }
}

kernel void h3_smaa_weight(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          constant aa_parameters &params [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    const int4 rect = params.rect;
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float2 e = edge_at(source, rect, at);
    float4 weights = float4(0.0f, 0.0f, 0.0f, 0.0f);
    const int k_max_steps = 16;

    // Horizontal edge (top border of pixel): blend vertically (weights.r = top, weights.g = bottom)
    if (e.y > 0.5f)
    {
        int dLeft = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(source, rect, at + int2(-i, 0)).y < 0.5f)
                break;
            dLeft = i;
        }
        int dRight = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(source, rect, at + int2(i, 0)).y < 0.5f)
                break;
            dRight = i;
        }
        // Crossing vertical edges at the left and right ends of this horizontal run
        int eLeft = (edge_at(source, rect, at + int2(-dLeft, -1)).x > 0.5f ? 1 : 0) |
                    (edge_at(source, rect, at + int2(-dLeft,  0)).x > 0.5f ? 2 : 0);
        int eRight = (edge_at(source, rect, at + int2(dRight + 1, -1)).x > 0.5f ? 1 : 0) |
                     (edge_at(source, rect, at + int2(dRight + 1,  0)).x > 0.5f ? 2 : 0);

        float2 a = smaa_area((float)dLeft, (float)dRight, eLeft, eRight);
        const float2 near = nearer_end(dLeft, dRight);
        weights.rg = a * corner_factor(near,
            float2(edge_at(source, rect, at + int2(-dLeft, -2)).x, edge_at(source, rect, at + int2(dRight + 1, -2)).x),
            float2(edge_at(source, rect, at + int2(-dLeft,  1)).x, edge_at(source, rect, at + int2(dRight + 1,  1)).x));
    }

    // Vertical edge (left border of pixel): blend horizontally (weights.b = left, weights.a = right)
    if (e.x > 0.5f)
    {
        int dUp = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(source, rect, at + int2(0, -i)).x < 0.5f)
                break;
            dUp = i;
        }
        int dDown = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(source, rect, at + int2(0, i)).x < 0.5f)
                break;
            dDown = i;
        }
        int eUp = (edge_at(source, rect, at + int2(-1, -dUp)).y > 0.5f ? 1 : 0) |
                  (edge_at(source, rect, at + int2( 0, -dUp)).y > 0.5f ? 2 : 0);
        int eDown = (edge_at(source, rect, at + int2(-1, dDown + 1)).y > 0.5f ? 1 : 0) |
                    (edge_at(source, rect, at + int2( 0, dDown + 1)).y > 0.5f ? 2 : 0);

        float2 a = smaa_area((float)dUp, (float)dDown, eUp, eDown);
        const float2 near = nearer_end(dUp, dDown);
        weights.ba = a * corner_factor(near,
            float2(edge_at(source, rect, at + int2(-2, -dUp)).y, edge_at(source, rect, at + int2(-2, dDown + 1)).y),
            float2(edge_at(source, rect, at + int2( 1, -dUp)).y, edge_at(source, rect, at + int2( 1, dDown + 1)).y));
    }

    destination.write(weights, uint2(at));
}

kernel void h3_smaa_blend(texture2d<float, access::read> source [[texture(0)]],
                          texture2d<float, access::write> destination [[texture(1)]],
                          texture2d<float, access::read> weights [[texture(2)]],
                          constant aa_parameters &params [[buffer(0)]], uint2 id [[thread_position_in_grid]])
{
    const int4 rect = params.rect;
    const float light_scale = params.light.x;
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float4 center = fetch_clamped(source, rect, at);

    // Fetch blending weights for the 4 borders around this pixel:
    //   a.x = right border  (left weight of right neighbor)
    //   a.y = bottom border (top weight of bottom neighbor)
    //   a.z = top border    (bottom weight of this pixel)
    //   a.w = left border   (right weight of this pixel)
    const float4 wHere = weight_at(weights, rect, at);
    const float4 wRight = weight_at(weights, rect, at + int2(1, 0));
    const float4 wBottom = weight_at(weights, rect, at + int2(0, 1));

    float4 a;
    a.x = wRight.b;  // right
    a.y = wBottom.r; // bottom
    a.z = wHere.g;   // top
    a.w = wHere.a;   // left

    if (dot(a, float4(1.0f, 1.0f, 1.0f, 1.0f)) < 1e-5f)
    {
        destination.write(center, uint2(at));
        return;
    }

    // Choose dominant blending axis (horizontal vs vertical)
    const bool horiz = max(a.x, a.w) > max(a.y, a.z);
    float2 blendWeights = horiz ? float2(a.x, a.w) : float2(a.y, a.z);
    blendWeights /= max(blendWeights.x + blendWeights.y, 1e-5f);

    const float3 seen = to_seen(center.rgb, light_scale);
    float3 c1 = horiz ? mix(seen, seen_at(source, rect, light_scale, at + int2(1, 0)), a.x)
                      : mix(seen, seen_at(source, rect, light_scale, at + int2(0, 1)), a.y);
    float3 c2 = horiz ? mix(seen, seen_at(source, rect, light_scale, at + int2(-1, 0)), a.w)
                      : mix(seen, seen_at(source, rect, light_scale, at + int2(0, -1)), a.z);

    float3 blended = c1 * blendWeights.x + c2 * blendWeights.y;
    destination.write(float4(from_seen(blended, light_scale), center.a), uint2(at));
}

// cmd_blit_to_swapchain: a full-screen triangle over the letterboxed viewport, linear filtering
struct present_varyings {
    float4 position [[position]];
    float2 uv;
};

vertex present_varyings h3_present_vs(uint vid [[vertex_id]])
{
    const float2 p = float2(float((vid << 1) & 2u), float(vid & 2u));
    present_varyings out;
    out.position = float4(p * 2.0f - 1.0f, 0.0f, 1.0f);
    out.uv = float2(p.x, 1.0f - p.y);
    return out;
}

fragment float4 h3_present_fs(present_varyings in [[stage_in]], texture2d<float> source [[texture(0)]],
                              constant float2 &uv_scale [[buffer(0)]])
{
    constexpr sampler linear_clamp(filter::linear, address::clamp_to_edge);
    return source.sample(linear_clamp, in.uv * uv_scale);
}

struct color_load_out {
    float4 slot0 [[color(0)]];
    float4 slot1 [[color(1)]];
    float4 slot2 [[color(2)]];
    float4 slot3 [[color(3)]];
};

static color_load_out in_every_slot(float4 color) { return { color, color, color, color }; }

fragment color_load_out h3_load_copy(float4 position [[position]], texture2d<float, access::read> source [[texture(0)]])
{
    return in_every_slot(source.read(uint2(position.xy)));
}

fragment color_load_out h3_load_pwl_decode(float4 position [[position]],
                                           texture2d<float, access::read> source [[texture(0)]])
{
    return in_every_slot(pwl_decoded(source.read(uint2(position.xy))));
}

fragment color_load_out h3_load_pwl_encode(float4 position [[position]],
                                           texture2d<float, access::read> source [[texture(0)]])
{
    return in_every_slot(pwl_encoded(source.read(uint2(position.xy))));
}
)MSL";

enum e_kernel : uint32_t {
    k_kernel_edram_7e3,
    k_kernel_pwl_decode,
    k_kernel_pwl_encode,
    k_kernel_downscale,
    k_kernel_depth_pack_20e4,
    k_kernel_depth_pack_unorm24,
    k_kernel_display_gamma,
    k_kernel_resolve_scale,
    k_kernel_fxaa,
    k_kernel_smaa_edge,
    k_kernel_smaa_weight,
    k_kernel_smaa_blend,
    k_kernel_count
};

const char *const k_kernel_names[k_kernel_count] = {
    "h3_edram_7e3",       "h3_pwl_decode",         "h3_pwl_encode",    "h3_resolve_downscale",
    "h3_depth_pack_20e4", "h3_depth_pack_unorm24", "h3_display_gamma", "h3_resolve_scale",
    "h3_fxaa", "h3_smaa_edge", "h3_smaa_weight", "h3_smaa_blend",
};

NSString *const k_color_load_names[] = { @"h3_load_copy", @"h3_load_pwl_decode", @"h3_load_pwl_encode" };
static_assert(sizeof(k_color_load_names) / sizeof(k_color_load_names[0]) == k_gpu_color_load_pwl_encode + 1,
              "k_color_load_names has a name per e_gpu_color_load");

// Threads per threadgroup (Apple GPUs: SIMD width 32): 8x8 tiles, 16x8 for the per-texel-cheap passes.
MTLSize kernel_group(uint32_t kernel)
{
    switch (kernel) {
    case k_kernel_pwl_decode:
    case k_kernel_pwl_encode:
    case k_kernel_display_gamma:
        return MTLSizeMake(16, 8, 1);
    default:
        return MTLSizeMake(8, 8, 1);
    }
}

// Log-once bits (MetalPresentState::reported).
enum e_report : uint32_t {
    k_report_outside_frame = 1u << 0,
    k_report_not_ready = 1u << 1,
    k_report_no_storage = 1u << 2,
    k_report_display_format = 1u << 3,
    k_report_depth_pack = 1u << 4,
    k_report_no_drawable = 1u << 5,
    k_report_buffer_range = 1u << 6,
    k_report_view_type = 1u << 7,
    k_report_swapchain = 1u << 8,
};

} // namespace

struct MetalPresentState {
    dispatch_group_t compiled;                         // the background compile (library + pipelines)
    bool waited = false;                               // compiled has been waited for (recording thread)
    id<MTLLibrary> library;
    id<MTLComputePipelineState> kernels[k_kernel_count];
    id<MTLFunction> present_vs;
    id<MTLFunction> present_fs;
    id<MTLRenderPipelineState> present;                // for present_format
    MTLPixelFormat present_format = MTLPixelFormatInvalid;
    MTLRenderPassDescriptor *present_pass;             // reused every frame (texture set / cleared per blit)
    std::atomic<uint32_t> reported{0};                 // e_report bits already logged
    double compile_ms = 0.0;                           // background compile time
    uint32_t window_width = 0, window_height = 0;     // backing pixels, also used by pointer hit testing
    uint32_t swapchain_width = 0, swapchain_height = 0;// last drawableSize set (for the log)
};

namespace {

constexpr MTLPixelFormat k_present_format = MTLPixelFormatBGRA8Unorm;

MetalPresentState *present_start(MetalBackend &b);

bool report_once(MetalBackend &b, uint32_t bit)
{
    MetalPresentState *s = present_start(b);
    return (s->reported.fetch_or(bit) & bit) == 0;
}

id<MTLRenderPipelineState> make_present_pipeline(MetalBackend &b, MetalPresentState &s, MTLPixelFormat format)
{
    if (s.present_vs == nil || s.present_fs == nil)
        return nil;
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.label = @"halo3 present";
    d.vertexFunction = s.present_vs;
    d.fragmentFunction = s.present_fs;
    d.colorAttachments[0].pixelFormat = format;
    NSError *error = nil;
    id<MTLRenderPipelineState> pipeline = [b.device newRenderPipelineStateWithDescriptor:d error:&error];
    metal_log_error(b, "the present pipeline", error);
    return pipeline;
}

// Starts the background compile of the helper library and pipelines (once per backend; recording thread).
MetalPresentState *present_start(MetalBackend &b)
{
    if (b.present_state != nullptr)
        return b.present_state;
    MetalPresentState *s = new MetalPresentState{};
    s->compiled = dispatch_group_create();
    s->present_pass = [MTLRenderPassDescriptor renderPassDescriptor];
    s->present_pass.colorAttachments[0].loadAction = MTLLoadActionClear; // the letterbox bars (free on a TBDR GPU)
    s->present_pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    s->present_pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
    b.present_state = s;
    MetalBackend *backend = &b;
    dispatch_group_async(s->compiled, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        @autoreleasepool {
            const uint64_t start = metal_now_ns();
            MTLCompileOptions *options = [MTLCompileOptions new];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            options.fastMathEnabled = NO; // IEEE arithmetic: the 7e3 / 20e4 / PWL rounding is the HLSL's
#pragma clang diagnostic pop
            if (@available(macOS 13.0, *))
                options.languageVersion = MTLLanguageVersion3_0;
            else
                return;
            NSError *error = nil;
            s->library = [backend->device newLibraryWithSource:@(k_helper_source) options:options error:&error];
            if (s->library == nil) {
                metal_log_error(*backend, "compiling the helper passes", error);
                return;
            }
            s->library.label = @"halo3 helpers";
            for (uint32_t k = 0; k < k_kernel_count; k++) {
                id<MTLFunction> function = [s->library newFunctionWithName:@(k_kernel_names[k])];
                MTLComputePipelineDescriptor *d = [MTLComputePipelineDescriptor new];
                d.computeFunction = function;
                d.label = @(k_kernel_names[k]);
                d.threadGroupSizeIsMultipleOfThreadExecutionWidth = NO;
                error = nil;
                s->kernels[k] = function != nil ? [backend->device newComputePipelineStateWithDescriptor:d
                                                                                                 options:MTLPipelineOptionNone
                                                                                              reflection:nil
                                                                                                   error:&error]
                                                : nil;
                if (s->kernels[k] == nil)
                    metal_log(*backend, "metal: helper pass %s: %s", k_kernel_names[k],
                              error != nil ? error.localizedDescription.UTF8String : "no such function");
            }
            s->present_vs = [s->library newFunctionWithName:@"h3_present_vs"];
            s->present_fs = [s->library newFunctionWithName:@"h3_present_fs"];
            s->present = make_present_pipeline(*backend, *s, k_present_format);
            s->present_format = k_present_format;
            s->compile_ms = (double)(metal_now_ns() - start) * 1e-6;
        }
    });
    return s;
}

// The helper state with its compile finished (waits the first time if needed).
MetalPresentState &present_ready(MetalBackend &b)
{
    MetalPresentState *s = present_start(b);
    if (!s->waited) {
        dispatch_group_wait(s->compiled, DISPATCH_TIME_FOREVER);
        s->waited = true;
    }
    return *s;
}

id<MTLRenderPipelineState> present_pipeline(MetalBackend &b, MTLPixelFormat format)
{
    MetalPresentState &s = present_ready(b);
    if (s.present_format != format || s.present == nil) {
        s.present = make_present_pipeline(b, s, format);
        s.present_format = format;
    }
    return s.present;
}

// One dispatch of a helper kernel: texture 0 source, 1 destination, 2 extra (stencil), buffer 0 parameters.
void encode_kernel(id<MTLComputeCommandEncoder> encoder, id<MTLComputePipelineState> pipeline, uint32_t kernel,
                   id<MTLTexture> source, id<MTLTexture> destination, id<MTLTexture> extra, id<MTLBuffer> parameters,
                   NSUInteger parameters_offset, NSUInteger width, NSUInteger height)
{
    [encoder setComputePipelineState:pipeline];
    [encoder setTexture:source atIndex:0];
    [encoder setTexture:destination atIndex:1];
    if (extra != nil)
        [encoder setTexture:extra atIndex:2];
    if (parameters != nil)
        [encoder setBuffer:parameters offset:parameters_offset atIndex:0];
    [encoder dispatchThreads:MTLSizeMake(width, height, 1) threadsPerThreadgroup:kernel_group(kernel)];
}

// Match port_pointer_in_frame. A fitted drawable can match the source even when the compositor
// doubles it on Retina. Only a 1:1 blit into the actual window keeps Original's 9:5 pixel aspect.
bool present_as_widescreen(uint32_t ww, uint32_t wh, uint32_t tw, uint32_t th)
{
    return (ww != tw || wh != th) && (uint64_t)tw * 5u == (uint64_t)th * 9u;
}

void present_rect(uint32_t sw, uint32_t sh, uint32_t tw, uint32_t th, uint32_t ww, uint32_t wh, uint32_t out[4])
{
    uint32_t dst_x = 0, dst_y = 0, dst_w = sw, dst_h = sh;
    const bool widescreen = present_as_widescreen(ww, wh, tw, th);
    if (sw != tw || sh != th || widescreen) {
        const uint64_t aspect_num = widescreen ? 16u : tw;
        const uint64_t aspect_den = widescreen ? 9u : th;
        if ((uint64_t)sw * aspect_den > (uint64_t)sh * aspect_num) {
            dst_h = sh;
            dst_w = (uint32_t)(((uint64_t)sh * aspect_num + aspect_den / 2u) / aspect_den);
            if (dst_w == 0)
                dst_w = 1;
            if (dst_w > sw)
                dst_w = sw;
            dst_x = (sw - dst_w) / 2u;
        } else if ((uint64_t)sw * aspect_den < (uint64_t)sh * aspect_num) {
            dst_w = sw;
            dst_h = (uint32_t)(((uint64_t)sw * aspect_den + aspect_num / 2u) / aspect_num);
            if (dst_h == 0)
                dst_h = 1;
            if (dst_h > sh)
                dst_h = sh;
            dst_y = (sh - dst_h) / 2u;
        }
    }
    out[0] = dst_x;
    out[1] = dst_y;
    out[2] = dst_w;
    out[3] = dst_h;
}

using NewRenderEncoder = id<MTLRenderCommandEncoder> (^)(MTLRenderPassDescriptor *pass);

// Draws the top-left tw x th of `source` into `destination` (cleared black outside the letterboxed rectangle).
bool encode_present(MetalPresentState &s, NewRenderEncoder new_encoder, id<MTLRenderPipelineState> pipeline,
                    id<MTLTexture> source, uint32_t tw, uint32_t th, id<MTLTexture> destination)
{
    const uint32_t sw = (uint32_t)destination.width, sh = (uint32_t)destination.height;
    if (sw == 0 || sh == 0 || pipeline == nil)
        return false;
    tw = tw != 0 ? tw : 1u;
    th = th != 0 ? th : 1u;
    uint32_t rect[4];
    present_rect(sw, sh, tw, th, s.window_width, s.window_height, rect);
    s.present_pass.colorAttachments[0].texture = destination;
    id<MTLRenderCommandEncoder> encoder = new_encoder(s.present_pass);
    s.present_pass.colorAttachments[0].texture = nil; // do not keep the drawable alive
    if (encoder == nil)
        return false;
    encoder.label = @"halo3 present";
    [encoder setRenderPipelineState:pipeline];
    const MTLViewport viewport = { (double)rect[0], (double)rect[1], (double)rect[2], (double)rect[3], 0.0, 1.0 };
    [encoder setViewport:viewport];
    const float uv_scale[2] = { (float)tw / (float)source.width, (float)th / (float)source.height };
    [encoder setFragmentBytes:uv_scale length:sizeof(uv_scale) atIndex:0];
    [encoder setFragmentTexture:source atIndex:0];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [encoder endEncoding];
    return true;
}

// ---- the helper ops ----

// What a helper pass reads: the image's own view (its swizzle), a 2D texture.
id<MTLTexture> pass_source(MetalBackend &b, const char *name, MetalImage *image)
{
    if (image == nullptr)
        return nil;
    id<MTLTexture> t = image->view_texture != nil ? image->view_texture : image->texture;
    if (t.textureType != MTLTextureType2D) {
        if (report_once(b, k_report_view_type))
            metal_log(b, "metal: %s reads a texture that is not 2D (type %u)", name, (unsigned)t.textureType);
        return nil;
    }
    return t;
}

// What a helper pass writes: the image's texture (made with storage use: ShaderWrite), 2D.
id<MTLTexture> pass_destination(MetalBackend &b, const char *name, MetalImage *image)
{
    if (image == nullptr)
        return nil;
    id<MTLTexture> t = image->texture;
    if ((image->desc.usage & k_gpu_image_storage) == 0 || (t.usage & MTLTextureUsageShaderWrite) == 0) {
        if (report_once(b, k_report_no_storage))
            metal_log(b, "metal: %s into an image without storage use", name);
        return nil;
    }
    if (t.textureType != MTLTextureType2D) {
        if (report_once(b, k_report_view_type))
            metal_log(b, "metal: %s writes a texture that is not 2D (type %u)", name, (unsigned)t.textureType);
        return nil;
    }
    return t;
}

// Records one helper dispatch into the frame via metal_commands_helper_compute_encoder (closing any open or pending
// render pass through cmd_end_rendering, waiting on any pending memexport fence, and invalidating the cached Xenos
// compute PSO). Consecutive helper kernels share the open compute encoder. 1 when recorded.
uint32_t run_kernel(MetalBackend &b, const char *name, uint32_t kernel, id<MTLTexture> source,
                    id<MTLTexture> destination, id<MTLTexture> extra, id<MTLBuffer> parameters,
                    NSUInteger parameters_offset, NSUInteger width, NSUInteger height)
{
    if (source == nil || destination == nil || width == 0 || height == 0)
        return 0;
    if (!b.recording) {
        if (report_once(b, k_report_outside_frame))
            metal_log(b, "metal: %s outside a frame", name);
        return 0;
    }
    MetalPresentState &s = present_ready(b);
    id<MTLComputePipelineState> pipeline = s.kernels[kernel];
    if (pipeline == nil) {
        if (report_once(b, k_report_not_ready))
            metal_log(b, "metal: %s: the helper pass %s is not available", name, k_kernel_names[kernel]);
        return 0;
    }
    id<MTLComputeCommandEncoder> encoder = metal_commands_helper_compute_encoder(b);
    if (encoder == nil)
        return 0;
    encode_kernel(encoder, pipeline, kernel, source, destination, extra, parameters, parameters_offset, width, height);
    metal_note_helper(b, k_kernel_names[kernel], source, destination);
    // The compute encoder stays open so back-to-back helper kernels share it; whatever opens the next encoder closes it.
    return 1;
}

bool buffer_range(MetalBackend &b, const char *name, s_gpu_buffer *buffer, uint32_t offset, uint32_t size)
{
    const MetalBuffer *m = buffer != nullptr ? metal_buffer(buffer) : nullptr;
    if (m != nullptr && m->buffer != nil && (uint64_t)offset + size <= m->buffer.length)
        return true;
    if (report_once(b, k_report_buffer_range))
        metal_log(b, "metal: %s: %u parameter bytes at %u are outside the buffer", name, size, offset);
    return false;
}

void op_cmd_reinterpret_7e3(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination)
{
    static const char name[] = "cmd_reinterpret_7e3";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr)
        return;
    MetalImage *d = metal_image(destination);
    run_kernel(b, name, k_kernel_edram_7e3, pass_source(b, name, metal_image(source)), pass_destination(b, name, d),
               nil, nil, 0, d->desc.width, d->desc.height);
}

uint32_t op_cmd_convert_pwl(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, uint32_t encode)
{
    static const char name[] = "cmd_convert_pwl";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr)
        return 0;
    MetalImage *d = metal_image(destination);
    return run_kernel(b, name, encode ? k_kernel_pwl_encode : k_kernel_pwl_decode,
                      pass_source(b, name, metal_image(source)), pass_destination(b, name, d), nil, nil, 0,
                      d->desc.width, d->desc.height);
}

uint32_t op_cmd_downscale_image(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination)
{
    static const char name[] = "cmd_downscale_image";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr)
        return 0;
    MetalImage *d = metal_image(destination);
    return run_kernel(b, name, k_kernel_downscale, pass_source(b, name, metal_image(source)),
                      pass_destination(b, name, d), nil, nil, 0, d->desc.width, d->desc.height);
}

uint32_t op_cmd_pack_depth_stencil(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination,
                                   uint32_t float_depth)
{
    static const char name[] = "cmd_pack_depth_stencil";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr || !b.recording)
        return 0;
    MetalImage *s = metal_image(source);
    MetalImage *d = metal_image(destination);
    const uint32_t ds = k_metal_format_depth | k_metal_format_stencil;
    if ((s->format.flags & ds) != ds || (s->texture.usage & MTLTextureUsagePixelFormatView) == 0 ||
        s->texture.textureType != MTLTextureType2D || d->desc.format != k_gpu_format_r8g8b8a8_unorm ||
        d->desc.swizzle != 0) {
        if (report_once(b, k_report_depth_pack))
            metal_log(b, "metal: %s needs a sampled depth/stencil image and an R8G8B8A8_UNORM storage image with "
                         "the identity view", name);
        return 0;
    }
    id<MTLTexture> target = pass_destination(b, name, d);
    if (target == nil)
        return 0;
    // The stencil aspect: an X32_Stencil8 view, kept until the frame's command buffer has completed (frame command
    // buffers do not retain; metal_retire_object releases it only after completion, never on the frame event).
    id<MTLTexture> stencil = [s->texture newTextureViewWithPixelFormat:MTLPixelFormatX32_Stencil8];
    if (stencil == nil)
        return 0;
    metal_retire_object(b, stencil);
    return run_kernel(b, name, float_depth ? k_kernel_depth_pack_20e4 : k_kernel_depth_pack_unorm24, s->texture,
                      target, stencil, nil, 0, d->desc.width, d->desc.height);
}

void op_cmd_apply_display_gamma(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination,
                                s_gpu_buffer *ramp, uint32_t ramp_offset)
{
    static const char name[] = "cmd_apply_display_gamma";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr || ramp == nullptr)
        return;
    MetalImage *d = metal_image(destination);
    if (d->desc.format != k_gpu_format_r8g8b8a8_unorm) {
        if (report_once(b, k_report_display_format))
            metal_log(b, "metal: %s into an image that is not R8G8B8A8_UNORM", name);
        return;
    }
    if (!buffer_range(b, name, ramp, ramp_offset, GPU_DISPLAY_GAMMA_RAMP_SIZE))
        return;
    run_kernel(b, name, k_kernel_display_gamma, pass_source(b, name, metal_image(source)),
               pass_destination(b, name, d), nil, metal_buffer(ramp)->buffer, ramp_offset, d->desc.width,
               d->desc.height);
}

// The formats the scaled resolve takes (resolve_scale.hlsl's float16 build and its any-format build).
uint32_t op_cmd_scale_image_rect(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination,
                                 s_gpu_buffer *parameters, uint32_t parameters_offset, uint32_t width, uint32_t height)
{
    static const char name[] = "cmd_scale_image_rect";
    MetalBackend &b = metal(gpu);
    if (source == nullptr || destination == nullptr || parameters == nullptr)
        return 0;
    MetalImage *d = metal_image(destination);
    const uint32_t format = d->desc.format;
    if ((d->desc.usage & k_gpu_image_storage) == 0 ||
        (format != k_gpu_format_r16g16b16a16_sfloat && format != k_gpu_format_r16g16_sfloat &&
         format != k_gpu_format_r32g32_sfloat && format != k_gpu_format_r32g32b32a32_sfloat))
        return 0;
    if (!buffer_range(b, name, parameters, parameters_offset, GPU_SCALE_IMAGE_PARAMETERS_SIZE))
        return 0;
    return run_kernel(b, name, k_kernel_resolve_scale, pass_source(b, name, metal_image(source)),
                      pass_destination(b, name, d), nil, metal_buffer(parameters)->buffer, parameters_offset, width,
                      height);
}

// ---- presentation ----

void configure_layer(MetalBackend &b)
{
    CAMetalLayer *layer = b.layer;
    layer.device = b.device;
    layer.pixelFormat = k_present_format;
    // Only diagnostic frame captures need to blit from a drawable (metal_commands.mm).
    const char *capture = getenv("HALO3_METAL_CAPTURE_FRAME");
    layer.framebufferOnly = capture == nullptr || capture[0] == '\0';
    layer.maximumDrawableCount = 3; // triple buffering, as the 3 frames in flight
    // CALayer (not CAMetalLayer) state belongs to the main thread's transactions.
    dispatch_async(dispatch_get_main_queue(), ^{ layer.opaque = YES; });
}

gpu_result op_surface_create(s_gpu_backend *gpu, uint32_t system, void *, uintptr_t native)
{
    if (system != k_gpu_window_system_metal || !native)
        return k_gpu_unsupported;
    MetalBackend &b = metal(gpu);
    b.layer = (__bridge CAMetalLayer *)(void *)native;
    configure_layer(b);
    present_start(b); // compile the helpers in the background while the frontend loads
    const char *selftest = getenv("HALO3_METAL_HELPER_SELFTEST");
    if (selftest != nullptr && selftest[0] != '\0' && selftest[0] != '0')
        metal_present_selftest(b);
    return k_gpu_ok;
}

void op_surface_destroy(s_gpu_backend *gpu)
{
    MetalBackend &b = metal(gpu);
    b.drawable = nil;
    b.layer = nil;
}

} // namespace

// The drawable size for a render size in a window of `ww` x `wh` backing pixels: the window's aspect, scaled so the
// render image fits at 1:1 (s = max(rw / ww, rh / wh), at most 1): a 2560x1600 image in a 3360x2100 backing (the
// MacBook Air's default "looks like 1680x1050" mode) gets 2560x1600 drawables, which the compositor scales once to
// the backing, instead of the blit upscaling to 3360x2100 and the display mode scaling back to the 2560x1600 panel
// (less blit work, 3 x 12 MB fewer drawable bytes). The aspect stays the window's: the layer stretches nothing and
// present_rect letterboxes as before. Outside a window (0 extent) the render size.
void metal_present_fit_drawable(MetalBackend &b)
{
    if (b.layer == nil)
        return;
    unsigned int ww = 0, wh = 0;
    unsigned long revision = 0;
    port_window_extent(&ww, &wh, &revision);
    if (b.drawable_fitted && revision == b.drawable_revision)
        return;
    b.drawable_fitted = 1;
    b.drawable_revision = revision;
    const uint32_t rw = b.render_width, rh = b.render_height;
    uint32_t w = ww, h = wh;
    if (ww == 0 || wh == 0) {
        w = rw;
        h = rh;
    } else if (b.drawable_fit && rw != 0 && rh != 0) {
        // Leave room for the corrected 16:9 image without first reducing its horizontal resolution.
        const double display_h = present_as_widescreen(ww, wh, rw, rh) ? rw * (9.0 / 16.0) : rh;
        const double s = fmax((double)rw / ww, display_h / wh);
        if (s < 1.0) {
            w = (uint32_t)(ww * s + 0.5);
            h = (uint32_t)(wh * s + 0.5);
            w = w < rw ? rw : w; // rounding never cuts the image
            h = h < rh ? rh : h;
        }
    }
    if (w == 0 || h == 0)
        return;
    const CGSize size = b.layer.drawableSize;
    if ((uint32_t)size.width != w || (uint32_t)size.height != h)
        b.layer.drawableSize = CGSizeMake(w, h);
    MetalPresentState *s = present_start(b);
    s->window_width = ww;
    s->window_height = wh;
    if (s->swapchain_width != w || s->swapchain_height != h) {
        s->swapchain_width = w;
        s->swapchain_height = h;
        metal_log(b, "metal: swapchain %ux%u (window pixels %ux%u, render %ux%u), %u drawables, vsync %s", w, h, ww, wh,
                  rw, rh, (unsigned)b.layer.maximumDrawableCount, b.vsync ? "on" : "off");
    }
}

namespace {

// The drawable: metal_present_fit_drawable (the render size at the window's aspect), kept so across window resizes
// (swapchain_acquire calls it again: window_macos.mm resets drawableSize to the backing pixels on resize).
gpu_result op_swapchain_create(s_gpu_backend *gpu, uint32_t width, uint32_t height, uint32_t vsync, uint32_t limit_queue)
{
    MetalBackend &b = metal(gpu);
    if (b.layer == nil)
        return k_gpu_surface_lost;
    b.vsync = vsync;
    b.drawable = nil;
    b.layer.displaySyncEnabled = vsync != 0;
    b.layer.maximumDrawableCount = limit_queue ? 2 : 3;
    const char *mode = getenv("HALO3_METAL_DRAWABLE");
    b.drawable_fit = mode != nullptr && strcmp(mode, "window") == 0 ? 0u : 1u;
    b.render_width = width;
    b.render_height = height;
    b.drawable_fitted = 0;
    metal_present_fit_drawable(b);
    metal_present_pacing_configure(b); // the next present decides display sync / minimum duration for the cap
    return k_gpu_ok;
}

void op_cmd_blit_to_swapchain(s_gpu_backend *gpu, s_gpu_render_target *target)
{
    MetalBackend &b = metal(gpu);
    if (!b.recording || target == nullptr)
        return;
    if (b.drawable == nil) {
        if (report_once(b, k_report_no_drawable))
            metal_log(b, "metal: cmd_blit_to_swapchain before swapchain_acquire");
        return;
    }
    const MetalRenderTarget *t = metal_render_target(target);
    if (t->color == nullptr || t->color->texture == nil)
        return;
    id<MTLTexture> drawable = b.drawable.texture;
    id<MTLRenderPipelineState> pipeline = present_pipeline(b, drawable.pixelFormat);
    if (b.base.ops != nullptr && b.base.ops->cmd_end_rendering != nullptr)
        b.base.ops->cmd_end_rendering(&b.base);
    else
        metal_end_encoders(b);
    MetalBackend *backend = &b;
    const NewRenderEncoder new_encoder = ^(MTLRenderPassDescriptor *pass) {
        return metal_new_render_encoder(*backend, pass, "present");
    };
    if (encode_present(*b.present_state, new_encoder, pipeline, t->color->texture, t->width, t->height, drawable))
        metal_note_shader_work(b, 0);
}

} // namespace

// ---- the self-test (HALO3_METAL_HELPER_SELFTEST=1) ----

namespace {

uint32_t cpu_float_to_7e3(float value)
{
    const float clamped = fminf(fmaxf(value, 0.0f), 31.875f);
    uint32_t bits;
    memcpy(&bits, &clamped, 4);
    if (bits < 0x3e800000u) {
        const uint32_t shift = 125u - (bits >> 23) < 24u ? 125u - (bits >> 23) : 24u;
        bits = ((bits & 0x7fffffu) | 0x800000u) >> shift;
    } else {
        bits -= 124u << 23;
    }
    return ((bits + 0x7fffu + ((bits >> 16) & 1u)) >> 16) & 0x3ffu;
}

id<MTLTexture> test_texture(MetalBackend &b, MTLPixelFormat format, NSUInteger width, NSUInteger height,
                            MTLTextureUsage usage, const void *data, NSUInteger row_bytes)
{
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:width
                                                                                height:height mipmapped:NO];
    d.usage = usage;
    d.storageMode = MTLStorageModeShared; // Apple GPUs: CPU-visible textures for the checks
    id<MTLTexture> t = [b.device newTextureWithDescriptor:d];
    if (t != nil && data != nullptr)
        [t replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0 withBytes:data bytesPerRow:row_bytes];
    return t;
}

struct SelfTest {
    MetalBackend &b;
    uint32_t passed = 0, failed = 0;
    void check(const char *what, bool ok, const char *detail)
    {
        (ok ? passed : failed)++;
        metal_log(b, "metal: helper self-test: %-28s %s%s%s", what, ok ? "ok" : "FAILED", ok ? "" : " - ",
                  ok ? "" : detail);
    }
};

} // namespace

static bool metal_present_selftest(MetalBackend &b)
{
    MetalPresentState &s = present_ready(b);
    metal_log(b, "metal: helper self-test: library compiled in %.1f ms (background)", s.compile_ms);
    SelfTest t{b};
    for (uint32_t k = 0; k < k_kernel_count; k++)
        if (s.kernels[k] == nil)
            t.check(k_kernel_names[k], false, "no pipeline");
    id<MTLRenderPipelineState> present = present_pipeline(b, k_present_format);
    if (t.failed != 0 || present == nil) {
        t.check("pipelines", false, "compile failed");
        return false;
    }
    const MTLTextureUsage rw = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    char detail[256];

    // An exact client blit, a fitted Retina drawable, and fixed-height presets on a tall panel.
    uint32_t rect[4];
    present_rect(1152, 640, 1152, 640, 1152, 640, rect);
    t.check("Original 1:1", rect[0] == 0 && rect[1] == 0 && rect[2] == 1152 && rect[3] == 640, "1152x640");
    present_rect(1152, 640, 1152, 640, 2304, 1280, rect);
    t.check("Original Retina", rect[0] == 7 && rect[1] == 0 && rect[2] == 1138 && rect[3] == 640, "1138x640");
    present_rect(1920, 1247, 1920, 1080, 3024, 1964, rect);
    t.check("1080p letterbox", rect[0] == 0 && rect[1] == 83 && rect[2] == 1920 && rect[3] == 1080, "1920x1080");
    present_rect(1920, 1080, 1728, 1080, 2560, 1440, rect);
    t.check("16:10 pillarbox", rect[0] == 96 && rect[1] == 0 && rect[2] == 1728 && rect[3] == 1080, "1728x1080");

    // 7e3: known codewords (1.0 -> 384, 0.125 -> 64 denormal, 31.875 -> 1023, 2.5 -> 544, clamp 100 -> 1023, 0)
    const float in_7e3[2][4] = { { 1.0f, 0.125f, 31.875f, 1.0f }, { 2.5f, 100.0f, 0.0f, 0.0f } };
    id<MTLTexture> src_7e3 = test_texture(b, MTLPixelFormatRGBA32Float, 2, 1, MTLTextureUsageShaderRead, in_7e3, 32);
    id<MTLTexture> dst_7e3 = test_texture(b, MTLPixelFormatRGB10A2Unorm, 2, 1, rw, nullptr, 0);
    // PWL: all 256 codes decoded to RGBA16Unorm, encoded back to RGBA8 (pwl_convert.hlsl: exact round trip)
    uint8_t codes[256][4];
    for (uint32_t i = 0; i < 256; i++) {
        codes[i][0] = codes[i][1] = codes[i][2] = (uint8_t)i;
        codes[i][3] = (uint8_t)(255 - i);
    }
    id<MTLTexture> src_pwl = test_texture(b, MTLPixelFormatRGBA8Unorm, 256, 1, MTLTextureUsageShaderRead, codes, 1024);
    id<MTLTexture> lin_pwl = test_texture(b, MTLPixelFormatRGBA16Unorm, 256, 1, rw, nullptr, 0);
    id<MTLTexture> dst_pwl = test_texture(b, MTLPixelFormatRGBA8Unorm, 256, 1, rw, nullptr, 0);
    // downscale: 4x4 of x + 4y into 2x2 (box averages 2.5 4.5 / 10.5 12.5)
    float in_down[4][4][4];
    for (uint32_t y = 0; y < 4; y++)
        for (uint32_t x = 0; x < 4; x++)
            for (uint32_t c = 0; c < 4; c++)
                in_down[y][x][c] = (float)(x + 4 * y) + (float)c;
    id<MTLTexture> src_down = test_texture(b, MTLPixelFormatRGBA32Float, 4, 4, MTLTextureUsageShaderRead, in_down, 64);
    id<MTLTexture> dst_down = test_texture(b, MTLPixelFormatRGBA32Float, 2, 2, rw, nullptr, 0);
    // depth pack: depth 0.5, stencil 0x5a cleared by a pass; 20e4 word 0xe000005a, unorm24 word 0x8000005a
    MTLTextureDescriptor *dd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float_Stencil8
                                                                                 width:2 height:2 mipmapped:NO];
    dd.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget | MTLTextureUsagePixelFormatView;
    dd.storageMode = MTLStorageModePrivate;
    id<MTLTexture> depth = [b.device newTextureWithDescriptor:dd];
    id<MTLTexture> stencil = [depth newTextureViewWithPixelFormat:MTLPixelFormatX32_Stencil8];
    id<MTLTexture> dst_20e4 = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 2, rw, nullptr, 0);
    id<MTLTexture> dst_unorm24 = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 2, rw, nullptr, 0);
    // display gamma A: table ramp (header 1, 8-bit source): x = 0xffc0, y = 0, z = 0xffc0 on even entries only
    // display gamma B: PWL ramp fused with 7e3 (header 2, y 1): segment 48 = base 0, delta 1023
    struct Ramp { uint32_t header[4]; uint32_t table[256][4]; };
    static_assert(sizeof(Ramp) == GPU_DISPLAY_GAMMA_RAMP_SIZE, "display_gamma.hlsl's ramp");
    id<MTLBuffer> ramps = [b.device newBufferWithLength:2 * 4352 options:MTLResourceStorageModeShared];
    Ramp *ramp_a = (Ramp *)ramps.contents;
    Ramp *ramp_b = (Ramp *)((uint8_t *)ramps.contents + 4352);
    memset(ramps.contents, 0, ramps.length);
    ramp_a->header[0] = 1;
    for (uint32_t i = 0; i < 256; i++) {
        ramp_a->table[i][0] = 0xffc0u;
        ramp_a->table[i][2] = (i & 1) == 0 ? 0xffc0u : 0u;
    }
    ramp_b->header[0] = 2;
    ramp_b->header[1] = 1;
    for (uint32_t c = 0; c < 3; c++)
        ramp_b->table[48][c] = 1023u << 22;
    const uint8_t in_gamma_a[2][4] = { { 128, 128, 128, 255 }, { 129, 129, 129, 255 } };
    const float in_gamma_b[2][4] = { { 1.0078125f, 1.0078125f, 1.0078125f, 1 }, { 1.0f, 1.0f, 1.0f, 1 } };
    id<MTLTexture> src_gamma_a = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 1, MTLTextureUsageShaderRead, in_gamma_a, 8);
    id<MTLTexture> src_gamma_b = test_texture(b, MTLPixelFormatRGBA32Float, 2, 1, MTLTextureUsageShaderRead, in_gamma_b, 32);
    id<MTLTexture> dst_gamma_a = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 1, rw, nullptr, 0);
    id<MTLTexture> dst_gamma_b = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 1, rw, nullptr, 0);
    // resolve scale: 4x4 of 1.5 (half), rect (1, 1, 2, 2) x4 clamped to [0, 5]: 5 inside, 0 (untouched) outside
    __fp16 in_scale[16][4];
    for (auto &texel : in_scale)
        for (auto &c : texel)
            c = (__fp16)1.5f;
    __fp16 zero_scale[16][4] = {};
    id<MTLTexture> src_scale = test_texture(b, MTLPixelFormatRGBA16Float, 4, 4, MTLTextureUsageShaderRead, in_scale, 32);
    id<MTLTexture> dst_scale = test_texture(b, MTLPixelFormatRGBA16Float, 4, 4, rw, zero_scale, 32);
    struct { int32_t rect[4]; float scale[4]; } scale_parameters = { { 1, 1, 2, 2 }, { 4.0f, 1.0f, 0.0f, 5.0f } };
    static_assert(sizeof(scale_parameters) == GPU_SCALE_IMAGE_PARAMETERS_SIZE, "resolve_scale.hlsl's parameters");
    id<MTLBuffer> scale_buffer = [b.device newBufferWithBytes:&scale_parameters length:sizeof(scale_parameters)
                                                      options:MTLResourceStorageModeShared];
    // The test texture is RGBA8, so use the display-space AA path (zero light scale).
    const struct { int32_t rect[4]; float light[4]; } aa_parameters = { { 1, 1, 2, 2 }, {} };
    static_assert(sizeof(aa_parameters) == 32, "aa_post.hlsl's parameters");
    id<MTLBuffer> aa_buffer = [b.device newBufferWithBytes:&aa_parameters length:sizeof(aa_parameters)
                                            options:MTLResourceStorageModeShared];
    // AA only sees the inner 2x2 viewport. Green is in a neighbouring viewport. The bright
    // pixel inside must be filtered, alpha preserved, and surrounding texels left untouched.
    uint8_t aa[16][4] = {}, zero_aa[16][4] = {};
    for (int i = 0; i < 16; ++i) {
        aa[i][0] = i == 10 ? 255 : 0;
        aa[i][1] = i % 4 == 0 || i % 4 == 3 || i / 4 == 0 || i / 4 == 3 ? 255 : 0;
        aa[i][3] = (uint8_t)(20 + 10 * i);
    }
    id<MTLTexture> src_aa = test_texture(b, MTLPixelFormatRGBA8Unorm, 4, 4, MTLTextureUsageShaderRead, aa, 16);
    id<MTLTexture> dst_fxaa = test_texture(b, MTLPixelFormatRGBA8Unorm, 4, 4, rw, zero_aa, 16);
    id<MTLTexture> aa_edges = test_texture(b, MTLPixelFormatRGBA8Unorm, 4, 4, rw, zero_aa, 16);
    id<MTLTexture> aa_weights = test_texture(b, MTLPixelFormatRGBA8Unorm, 4, 4, rw, zero_aa, 16);
    id<MTLTexture> dst_smaa = test_texture(b, MTLPixelFormatRGBA8Unorm, 4, 4, rw, zero_aa, 16);
    // present: a 2x2 red image into a 4x2 target -> pillarboxed: black, red, red, black
    const uint8_t red[4][4] = { { 255, 0, 0, 255 }, { 255, 0, 0, 255 }, { 255, 0, 0, 255 }, { 255, 0, 0, 255 } };
    id<MTLTexture> src_present = test_texture(b, MTLPixelFormatRGBA8Unorm, 2, 2, MTLTextureUsageShaderRead, red, 8);
    id<MTLTexture> dst_present =
        test_texture(b, k_present_format, 4, 2, MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead, nullptr, 0);

    if (!src_7e3 || !dst_7e3 || !src_pwl || !lin_pwl || !dst_pwl || !src_down || !dst_down || !depth || !stencil ||
        !dst_20e4 || !dst_unorm24 || !ramps || !src_gamma_a || !src_gamma_b || !dst_gamma_a || !dst_gamma_b ||
        !src_scale || !dst_scale || !scale_buffer || !src_present || !dst_present ||
        !aa_buffer || !src_aa || !dst_fxaa || !aa_edges || !aa_weights || !dst_smaa) {
        t.check("test resources", false, "allocation failed");
        return false;
    }
    MetalPresentState *state = &s;
    const gpu_result submitted = metal_submit_immediate(b, ^(id<MTLCommandBuffer> commands) {
        MTLRenderPassDescriptor *clear = [MTLRenderPassDescriptor renderPassDescriptor];
        clear.depthAttachment.texture = depth;
        clear.depthAttachment.loadAction = MTLLoadActionClear;
        clear.depthAttachment.storeAction = MTLStoreActionStore;
        clear.depthAttachment.clearDepth = 0.5;
        clear.stencilAttachment.texture = depth;
        clear.stencilAttachment.loadAction = MTLLoadActionClear;
        clear.stencilAttachment.storeAction = MTLStoreActionStore;
        clear.stencilAttachment.clearStencil = 0x5a;
        [[commands renderCommandEncoderWithDescriptor:clear] endEncoding];
        id<MTLComputeCommandEncoder> e = [commands computeCommandEncoder];
        auto run = [&](uint32_t kernel, id<MTLTexture> source, id<MTLTexture> destination, id<MTLTexture> extra,
                       id<MTLBuffer> parameters, NSUInteger offset, NSUInteger width, NSUInteger height) {
            encode_kernel(e, state->kernels[kernel], kernel, source, destination, extra, parameters, offset, width,
                          height);
        };
        run(k_kernel_edram_7e3, src_7e3, dst_7e3, nil, nil, 0, 2, 1);
        run(k_kernel_pwl_decode, src_pwl, lin_pwl, nil, nil, 0, 256, 1);
        run(k_kernel_pwl_encode, lin_pwl, dst_pwl, nil, nil, 0, 256, 1);
        run(k_kernel_downscale, src_down, dst_down, nil, nil, 0, 2, 2);
        run(k_kernel_depth_pack_20e4, depth, dst_20e4, stencil, nil, 0, 2, 2);
        run(k_kernel_depth_pack_unorm24, depth, dst_unorm24, stencil, nil, 0, 2, 2);
        run(k_kernel_display_gamma, src_gamma_a, dst_gamma_a, nil, ramps, 0, 2, 1);
        run(k_kernel_display_gamma, src_gamma_b, dst_gamma_b, nil, ramps, 4352, 2, 1);
        run(k_kernel_resolve_scale, src_scale, dst_scale, nil, scale_buffer, 0, 2, 2);
        run(k_kernel_fxaa, src_aa, dst_fxaa, nil, aa_buffer, 0, 2, 2);
        run(k_kernel_smaa_edge, src_aa, aa_edges, nil, aa_buffer, 0, 2, 2);
        run(k_kernel_smaa_weight, aa_edges, aa_weights, nil, aa_buffer, 0, 2, 2);
        run(k_kernel_smaa_blend, src_aa, dst_smaa, aa_weights, aa_buffer, 0, 2, 2);
        [e endEncoding];
        const NewRenderEncoder new_encoder = ^(MTLRenderPassDescriptor *pass) {
            return [commands renderCommandEncoderWithDescriptor:pass];
        };
        encode_present(*state, new_encoder, present, src_present, 2, 2, dst_present);
    });
    if (submitted != k_gpu_ok) {
        t.check("submission", false, "the command buffer failed");
        return false;
    }

    { // 7e3
        uint32_t out[2];
        [dst_7e3 getBytes:out bytesPerRow:8 fromRegion:MTLRegionMake2D(0, 0, 2, 1) mipmapLevel:0];
        const uint32_t want[2][4] = { { 384, 64, 1023, 3 }, { 544, 1023, 0, 0 } };
        bool ok = true;
        for (uint32_t p = 0; p < 2; p++) {
            const uint32_t got[4] = { out[p] & 0x3ff, (out[p] >> 10) & 0x3ff, (out[p] >> 20) & 0x3ff, out[p] >> 30 };
            for (uint32_t c = 0; c < 4; c++)
                ok = ok && got[c] == want[p][c] && (c == 3 || got[c] == cpu_float_to_7e3(in_7e3[p][c]));
        }
        snprintf(detail, sizeof(detail), "words %08x %08x", out[0], out[1]);
        t.check("reinterpret_7e3 (edram_7e3)", ok, detail);
    }
    { // PWL decode values and the encode round trip
        uint16_t linear[256][4];
        uint8_t back[256][4];
        [lin_pwl getBytes:linear bytesPerRow:2048 fromRegion:MTLRegionMake2D(0, 0, 256, 1) mipmapLevel:0];
        [dst_pwl getBytes:back bytesPerRow:1024 fromRegion:MTLRegionMake2D(0, 0, 256, 1) mipmapLevel:0];
        uint32_t mismatches = 0, first = 256;
        for (uint32_t i = 0; i < 256; i++)
            if (memcmp(back[i], codes[i], 4) != 0 && mismatches++ == 0)
                first = i;
        // code 64 -> 64/1023, code 255 -> 1.0, code 0 -> 0; alpha copied
        const bool values = linear[64][0] == 4100 && linear[255][0] == 65535 && linear[0][0] == 0 &&
                            linear[64][3] == (uint16_t)(191 * 257);
        snprintf(detail, sizeof(detail), "%u of 256 codes differ (first %u -> %u); decode(64) %u decode(255) %u",
                 mismatches, first, first < 256 ? back[first][0] : 0, linear[64][0], linear[255][0]);
        t.check("convert_pwl decode+encode", mismatches == 0 && values, detail);
    }
    { // downscale
        float out[2][2][4];
        [dst_down getBytes:out bytesPerRow:32 fromRegion:MTLRegionMake2D(0, 0, 2, 2) mipmapLevel:0];
        const float want[2][2] = { { 2.5f, 4.5f }, { 10.5f, 12.5f } };
        bool ok = true;
        for (uint32_t y = 0; y < 2; y++)
            for (uint32_t x = 0; x < 2; x++)
                ok = ok && out[y][x][0] == want[y][x] && out[y][x][3] == want[y][x] + 3.0f;
        snprintf(detail, sizeof(detail), "%g %g / %g %g", out[0][0][0], out[0][1][0], out[1][0][0], out[1][1][0]);
        t.check("downscale_image", ok, detail);
    }
    { // depth pack
        uint32_t f20[4], u24[4];
        [dst_20e4 getBytes:f20 bytesPerRow:8 fromRegion:MTLRegionMake2D(0, 0, 2, 2) mipmapLevel:0];
        [dst_unorm24 getBytes:u24 bytesPerRow:8 fromRegion:MTLRegionMake2D(0, 0, 2, 2) mipmapLevel:0];
        bool ok = true;
        for (uint32_t i = 0; i < 4; i++)
            ok = ok && f20[i] == 0xe000005au && u24[i] == 0x8000005au;
        snprintf(detail, sizeof(detail), "20e4 %08x unorm24 %08x", f20[0], u24[0]);
        t.check("pack_depth_stencil 20e4+unorm24", ok, detail);
    }
    { // display gamma
        uint8_t a[2][4], g[2][4];
        [dst_gamma_a getBytes:a bytesPerRow:8 fromRegion:MTLRegionMake2D(0, 0, 2, 1) mipmapLevel:0];
        [dst_gamma_b getBytes:g bytesPerRow:8 fromRegion:MTLRegionMake2D(0, 0, 2, 1) mipmapLevel:0];
        // table: (255, 0, 255 at even index 128 / 0 at odd 129, 255); PWL 7e3: code 385 -> 1/8 = 32, 384 -> 0
        const bool ok_a = a[0][0] == 255 && a[0][1] == 0 && a[0][2] == 255 && a[0][3] == 255 && a[1][2] == 0;
        const bool ok_b = g[0][0] == 32 && g[0][1] == 32 && g[0][2] == 32 && g[0][3] == 255 && g[1][0] == 0;
        snprintf(detail, sizeof(detail), "table %u,%u,%u|%u  pwl+7e3 %u|%u", a[0][0], a[0][1], a[0][2], a[1][2],
                 g[0][0], g[1][0]);
        t.check("apply_display_gamma table+pwl", ok_a && ok_b, detail);
    }
    { // resolve scale
        __fp16 out[4][4][4];
        [dst_scale getBytes:out bytesPerRow:32 fromRegion:MTLRegionMake2D(0, 0, 4, 4) mipmapLevel:0];
        bool ok = true;
        for (uint32_t y = 0; y < 4; y++)
            for (uint32_t x = 0; x < 4; x++) {
                const bool inside = x >= 1 && x < 3 && y >= 1 && y < 3;
                for (uint32_t c = 0; c < 4; c++)
                    ok = ok && (float)out[y][x][c] == (inside ? 5.0f : 0.0f);
            }
        snprintf(detail, sizeof(detail), "(1,1) %g (0,0) %g", (float)out[1][1][0], (float)out[0][0][0]);
        t.check("scale_image_rect", ok, detail);
    }
    for (id<MTLTexture> target : { dst_fxaa, dst_smaa }) {
        uint8_t out[16][4];
        [target getBytes:out bytesPerRow:16 fromRegion:MTLRegionMake2D(0, 0, 4, 4) mipmapLevel:0];
        bool ok = out[10][0] > 0 && out[10][0] < 255;
        for (int i = 0; i < 16; ++i) {
            if (aa[i][1] != 0)
                ok = ok && !memcmp(out[i], zero_aa[i], 4);
            else
                ok = ok && out[i][1] == 0 && out[i][2] == 0 && out[i][3] == aa[i][3];
        }
        snprintf(detail, sizeof(detail), "bright pixel %u %u %u %u", out[10][0], out[10][1], out[10][2], out[10][3]);
        t.check(target == dst_fxaa ? "FXAA viewport and alpha" : "SMAA viewport and alpha", ok, detail);
    }
    { // present (BGRA bytes)
        uint8_t out[2][4][4];
        [dst_present getBytes:out bytesPerRow:16 fromRegion:MTLRegionMake2D(0, 0, 4, 2) mipmapLevel:0];
        bool ok = true;
        for (uint32_t y = 0; y < 2; y++)
            for (uint32_t x = 0; x < 4; x++) {
                const bool bar = x == 0 || x == 3;
                ok = ok && out[y][x][0] == 0 && out[y][x][1] == 0 && out[y][x][2] == (bar ? 0 : 255) &&
                     out[y][x][3] == 255;
            }
        snprintf(detail, sizeof(detail), "row %02x%02x%02x %02x%02x%02x %02x%02x%02x %02x%02x%02x", out[0][0][2],
                 out[0][0][1], out[0][0][0], out[0][1][2], out[0][1][1], out[0][1][0], out[0][2][2], out[0][2][1],
                 out[0][2][0], out[0][3][2], out[0][3][1], out[0][3][0]);
        t.check("blit_to_swapchain letterbox", ok, detail);
    }
    metal_log(b, "metal: helper self-test %s: %u of %u checks passed", t.failed == 0 ? "passed" : "FAILED", t.passed,
              t.passed + t.failed);
    return t.failed == 0;
}

// ---- the sibling entry points ----

extern "C" uint32_t metal_cmd_antialias(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination,
                              s_gpu_image *edges, s_gpu_image *weights, s_gpu_buffer *params,
                              uint32_t offset, uint32_t width, uint32_t height)
{
    MetalBackend &b = metal(gpu);
    const char *name = weights ? "SMAA" : "FXAA";
    if (!source || (!destination && !(edges && weights)) || !buffer_range(b, name, params, offset, 32))
        return 0;
    id<MTLBuffer> buffer = metal_buffer(params)->buffer;
    id<MTLTexture> src = pass_source(b, name, metal_image(source));
    // Helper dispatches share a serial encoder. Each step reads the previous step's output.
    if (edges) {
        id<MTLTexture> e = pass_destination(b, name, metal_image(edges));
        id<MTLTexture> w = pass_destination(b, name, metal_image(weights));
        return run_kernel(b, name, k_kernel_smaa_edge, src, e, nil, buffer, offset, width, height) &&
               run_kernel(b, name, k_kernel_smaa_weight, e, w, nil, buffer, offset, width, height);
    }
    id<MTLTexture> dst = pass_destination(b, name, metal_image(destination));
    if (!weights)
        return run_kernel(b, name, k_kernel_fxaa, src, dst, nil, buffer, offset, width, height);
    id<MTLTexture> w = pass_destination(b, name, metal_image(weights));
    return run_kernel(b, name, k_kernel_smaa_blend, src, dst, w, buffer, offset, width, height);
}

MetalColorLoadFunctions metal_color_load_functions(MetalBackend &b, uint32_t mode)
{
    const MetalPresentState &s = present_ready(b);
    return { s.present_vs, [s.library newFunctionWithName:k_color_load_names[mode]] };
}

void metal_present_fill_ops(s_gpu_backend_ops &o)
{
    o.cmd_reinterpret_7e3 = op_cmd_reinterpret_7e3;
    o.cmd_convert_pwl = op_cmd_convert_pwl;
    o.cmd_downscale_image = op_cmd_downscale_image;
    o.cmd_pack_depth_stencil = op_cmd_pack_depth_stencil;
    o.cmd_apply_display_gamma = op_cmd_apply_display_gamma;
    o.cmd_scale_image_rect = op_cmd_scale_image_rect;
    o.cmd_blit_to_swapchain = op_cmd_blit_to_swapchain;
    // presentation: the core's acquire / present / swapchain_destroy are kept (acquire takes nextDrawable as the
    // frontend calls it, right before the blit; frame_end schedules presentDrawable on the frame's command buffer)
    o.surface_create = op_surface_create;
    o.surface_destroy = op_surface_destroy;
    o.swapchain_create = op_swapchain_create;
}

void metal_present_shutdown(MetalBackend &b)
{
    MetalPresentState *s = b.present_state;
    if (s == nullptr)
        return;
    dispatch_group_wait(s->compiled, DISPATCH_TIME_FOREVER); // the compile block touches the backend
    b.present_state = nullptr;
    delete s;
}
