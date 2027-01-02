// port/sdk/d3d/deferred_ao_shadow.hlsl: pass 2 (full resolution) of the opt-in Ambient Occlusion setting.
//
// Upsamples pass 1's half-resolution visibility (deferred_ao_raw.hlsl)
// against the full-resolution scene depth (t0) and multiplies the lighting already in the LDR and HDR accumulation
// targets by it. Each of the 5x5 half-resolution taps is weighted by how close it lies to the plane through this
// pixel (its depth and its depth slope), so the visibility neither bleeds across a silhouette nor breaks up on a
// surface seen at a shallow angle.
//
// Rebuild deferred_ao_shadow_spirv.h / deferred_ao_shadow_dxil.h with port/tools/helper_shaders.py.

#ifdef __spirv__
#define AO_VK(...) __VA_ARGS__
#else
#define AO_VK(...)
#endif

#define AO_SHADOW_ROOT_SIGNATURE \
    "RootFlags(0), " \
    "DescriptorTable(SRV(t0, numDescriptors = 2, flags = DESCRIPTORS_VOLATILE), visibility = SHADER_VISIBILITY_PIXEL), " \
    "CBV(b0, visibility = SHADER_VISIBILITY_PIXEL)"

AO_VK([[vk::binding(0, 0)]]) Texture2D<float> scene_depth : register(t0);
AO_VK([[vk::binding(1, 0)]]) Texture2D<float4> ao_raw : register(t1);
AO_VK([[vk::binding(2, 0)]]) cbuffer AoShadowParams : register(b0)
{
    float4 window_guest;
    float4 window_host;        // the player's window in pixels of the depth image, inclusive: x0, y0, x1, y1
    float4 strip_rows;
    float4 proj_params;
    float4 proj_z_depth;       // z: depth.i (-1/m32), w: depth.j (m22*depth.i)
    float4 viewport_transform;
    float4 reserved1;
    float4 mode_params;
    float4 scale_tile;         // z, w: the drawn strip's corner in the depth image (0: the whole screen is drawn)
    float4 target_bounds;      // x: depth image width - 1, y: height - 1, z: half width, w: half height
};

// The same two distances as pass 1: the first-person weapon reads as closer than this and is left alone.
static const float k_first_person_near = 0.16f;
static const float k_first_person_far = 0.26f;

[RootSignature(AO_SHADOW_ROOT_SIGNATURE)]
float4 vs_main(uint vertex_id : SV_VertexID) : SV_Position
{
    float2 pos = float2((vertex_id == 2u) ? 3.0f : -1.0f, (vertex_id == 1u) ? 3.0f : -1.0f);
    return float4(pos, 0.0f, 1.0f);
}

struct PsOut
{
    float4 ldr : SV_Target0;
    float4 hdr : SV_Target1;
};

// View distance of a host pixel; negative for the sky.
float view_distance(int2 px)
{
    const float z_ndc = scene_depth.Load(int3(px, 0));
    const float denom = z_ndc * proj_z_depth.z + proj_z_depth.w;
    return (z_ndc <= 1e-5f || abs(denom) <= 1e-7f) ? -1.0f : max(-1.0f / denom, 0.0f);
}

PsOut plain(float v)
{
    // Multiplying by one leaves both colour targets untouched. There are
    // no depth, alpha or stencil writes in this pass.
    if (v == 1.0f)
        discard;
    PsOut o;
    o.ldr = float4(v, v, v, 1.0f);
    o.hdr = float4(v, v, v, 1.0f);
    return o;
}

struct AoTaps
{
    int2 base_half, px, half_lo, half_hi;
    float view_dist;
    float2 slope;
    float inv_tolerance;
};

bool outside(int2 tap, AoTaps t)
{
    return tap.x < t.half_lo.x || tap.x > t.half_hi.x || tap.y < t.half_lo.y || tap.y > t.half_hi.y;
}

// How far a tap at `offset` host pixels with view distance `z` lies from this pixel's plane, in tolerances.
float plane_error(float z, float2 offset, AoTaps t)
{
    return abs(z - (t.view_dist + dot(t.slope, offset))) * t.inv_tolerance;
}

float4 load_ao(int2 tap)
{
    float4 s = ao_raw.Load(int3(tap, 0));
    return float4(abs(s.x), 1.0f, s.y, s.x < 0.0f ? 0.0f : 1.0f);
}

// x: the taps' weighted visibility, y: their weight, exp(-distance^2 / 18) * exp(-error^2). A tap pass 1 marked as not
// valid (the sky) holds a view distance beyond every surface: its weight is 0 by itself.
float2 weighted_taps(AoTaps t, bool at_edge)
{
    float2 sums = 0.0f;
    // In each 2x2 host block, only the phase within the block varies.
    // Reuse each row and column's integer distance across five taps.
    const float2 phase = float2(t.px - 2 * t.base_half);
    [unroll]
    for (int ty = -2; ty <= 2; ++ty)
    {
        [unroll]
        for (int tx = -2; tx <= 2; ++tx)
        {
            const int2 tap = t.base_half + int2(tx, ty);
            if (at_edge && outside(tap, t))
                continue;
            const float4 s = load_ao(tap);
            // half-resolution texel `tap` was traced at host pixel 2 * tap
            const float2 offset = float2(2 * tx, 2 * ty) - phase;
            const float error = plane_error(s.z, offset, t);
            const float distance2 = offset.x * offset.x + offset.y * offset.y;
            const float w = exp2(-1.44269504f * (error * error + distance2 * (1.0f / 18.0f)));
            sums += float2(s.x, 1.0f) * w;
        }
    }
    return sums;
}

// No tap on this pixel's surface (a thin object): the one closest to it in depth, if it is close at all.
float nearest_tap(AoTaps t)
{
    float nearest = 1.0f;
    float nearest_error = 1e30f;
    // A single thin edge can put the whole wave on this fallback. Keep
    // the 25 depth reads independent and retain row order for equal errors.
    const float2 phase = float2(t.px - 2 * t.base_half);
    [unroll]
    for (int i = 0; i < 25; ++i)
    {
        const int2 tap = t.base_half + int2(i % 5 - 2, i / 5 - 2);
        // Keep the original tap for the window test even when its
        // address has to be clamped for a legal Vulkan fetch.
#ifdef __spirv__
        const float4 s = load_ao(clamp(tap, int2(0, 0), int2(target_bounds.zw) - 1));
#else
        const float4 s = load_ao(tap);
#endif
        const float2 offset = float2(2 * (i % 5 - 2), 2 * (i / 5 - 2)) - phase;
        const float error = plane_error(s.z, offset, t);
        const bool take = !outside(tap, t) & (s.w >= 0.5f) & (error < nearest_error);
        nearest_error = select(take, error, nearest_error);
        nearest = select(take, s.x, nearest);
    }
    return (nearest_error < 8.0f) ? nearest : 1.0f;
}

[RootSignature(AO_SHADOW_ROOT_SIGNATURE)]
PsOut ps_main(float4 sv_pos : SV_Position)
{
    const int2 lo = int2(window_host.xy);
    const int2 hi = int2(window_host.zw);
    // A 2x2 pixel quad already holds one neighbour on each axis. Take
    // the signed depth differences before any lane can leave. Clamping
    // the centre load replicates the window edge even for helper lanes.
    // The menus are drawn in strips: sv_pos counts from the strip's corner, but both images hold the whole screen.
    const int2 px = int2(floor(sv_pos.xy)) + int2(scale_tile.zw);
    const float view_dist = view_distance(clamp(px, lo, hi));
    const float2 inner = float2(ddx_fine(view_dist), ddy_fine(view_dist));
    const float2 parity = float2(px & 1) * 2.0f - 1.0f;
    const bool2 second = parity * float2(ddx_fine(parity.x), ddy_fine(parity.y)) > 0.0f;
    if (px.x < lo.x || px.x > hi.x || px.y < lo.y || px.y > hi.y)
        return plain(1.0f);
    const float near_fade = smoothstep(k_first_person_near, k_first_person_far, view_dist);
    if (near_fade <= 0.001f)
        return plain(1.0f); // sky, or the weapon in hand

    // The depth slope per host pixel, on each axis from the neighbour nearer in depth (as pass 1's normal).
    const int2 other = clamp(px + select(second, int2(1, 1), int2(-1, -1)), lo, hi);
    const float2 outer_depth = float2(view_distance(int2(other.x, px.y)), view_distance(int2(px.x, other.y)));
    const float2 outer_delta = outer_depth - view_dist;
    const float2 before = select(second, inner, -outer_delta);
    const float2 after = select(second, outer_delta, inner);
    // Keep right/down on ties, including the two sides of a silhouette.
    float2 slope = select(abs(before) < abs(after), before, after);
    // a slope steeper than this is a silhouette on both sides, not a surface
    const float max_slope = view_dist * 0.05f;
    slope = clamp(slope, -max_slope, max_slope);
    const float inv_tolerance = 1.0f / (view_dist * 0.006f + 0.5f * (abs(slope.x) + abs(slope.y)) + 1e-4f);

    const int2 half_lo = (lo + 1) / 2;
    const int2 half_hi = min(hi / 2, int2((int)target_bounds.z - 1, (int)target_bounds.w - 1));
    const int2 base_half = px / 2;
    const AoTaps taps = { base_half, px, half_lo, half_hi, view_dist, slope, inv_tolerance };

    // away from the window's edges every tap is inside it: no test per tap
    float2 sums;
    [branch]
    if (all(base_half - 2 >= half_lo) && all(base_half + 2 <= half_hi))
        sums = weighted_taps(taps, false);
    else
        sums = weighted_taps(taps, true);

    float visibility;
    [branch]
    if (sums.y > 1e-3f)
        visibility = sums.x / sums.y;
    else
        visibility = nearest_tap(taps);
    return plain(lerp(1.0f, saturate(visibility), near_fade));
}
