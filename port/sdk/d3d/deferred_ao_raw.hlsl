// port/sdk/d3d/deferred_ao_raw.hlsl: pass 1 (half resolution, compute) of the opt-in Ambient Occlusion setting.
//
// Horizon-based ambient occlusion (GTAO: Jimenez et al., "Practical Real-Time Strategies for Accurate Indirect
// Occlusion") from the scene depth alone. The surface normal is rebuilt from depth, not read from the game's bumped
// normal buffer, so a flat normal-mapped wall is a flat wall here and stays unshaded. Writes
// half-precision visibility and view distance into a half-resolution image. Pass 2
// (deferred_ao_shadow.hlsl) upsamples it against the full-resolution depth and multiplies the lighting by it.
//
// Halo 3's lightmaps already hold the large-scale occlusion of the level, so this pass only looks for nearby
// occluders (k_world_radius) and stays moderate: it adds the contact shading the lightmaps and the per-object
// shadows are too coarse for (where objects meet the ground, wall corners, crevices).
//
// Rebuild deferred_ao_shadow_spirv.h / deferred_ao_shadow_dxil.h with port/tools/helper_shaders.py.

#include "helper_binding.hlsli"

XE_VK([[vk::binding(0, 0)]]) Texture2D<float> scene_depth : register(t0);
// Negative visibility marks invalid taps. Both formats retain identical
// precision, and the upsampler reads only the first two components.
#ifdef AO_RG16
[[vk::binding(1, 0)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> ao_out : register(u0);
#define AO_VALUE(visibility, distance_z, valid) float2((valid) ? (visibility) : -1.0f, distance_z)
#else
XE_VK([[vk::binding(1, 0)]] [[vk::image_format("rgba16f")]]) RWTexture2D<float4> ao_out : register(u0);
#define AO_VALUE(visibility, distance_z, valid) float4((valid) ? (visibility) : -1.0f, distance_z, 0.0f, 0.0f)
#endif
XE_VK([[vk::binding(2, 0)]]) cbuffer AoShadowParams : register(b0)
{
    float4 window_guest;       // the player's window in guest pixels: x0, y0, x1, y1
    float4 window_host;        // the same window in pixels of the depth image, inclusive: x0, y0, x1, y1
    float4 strip_rows;         // the rows of the depth image pass 2 shades now, inclusive: x: first, y: last
    float4 proj_params;        // x: m[0][0], y: m[1][1], z: m[2][0], w: m[2][1]
    float4 proj_z_depth;       // x: m[2][2], y: m[3][2], z: depth.i (-1/m32), w: depth.j (m22*depth.i)
    float4 viewport_transform; // guest pixel -> NDC: x: 2/vw, y: -2/vh, z: -2*x0/vw - 1, w: 2*y0/vh + 1
    float4 reserved1;
    float4 mode_params;        // x: ao_mode (1 medium, 2 high), y: unused, z: guest window width, w: guest window height
    float4 scale_tile;         // x: guest pixels per host pixel, y: host per guest, z, w: the drawn strip's corner in
                               // the depth image (0: the whole screen is drawn)
    float4 target_bounds;      // x: depth image width - 1, y: height - 1, z: half width, w: half height
};

static const float k_pi = 3.14159265f;
static const float k_half_pi = 1.57079633f;

// World units: 1 is about 3 m. Occluders further than this from a surface point do not shade it.
static const float k_world_radius = 0.35f;
// The search never reaches further than this share of the window's height, whatever the distance.
static const float k_max_radius_window = 0.16f;
// The first-person weapon and arms are in the depth image too, drawn with their own near plane: under the scene's
// projection they read as closer than anything the camera can get to. Nothing that close shades or is shaded.
static const float k_first_person_near = 0.16f;
static const float k_first_person_far = 0.26f;

float ign(float2 pixel)
{
    return frac(52.9829189f * frac(dot(pixel, float2(0.06711056f, 0.00583715f))));
}

float linearize_view_z(float z_ndc)
{
    const float denom = z_ndc * proj_z_depth.z + proj_z_depth.w;
    return (abs(denom) > 1e-7f) ? (1.0f / denom) : -1e5f;
}

// The view-space position of the centre of host pixel `px` at depth `z_ndc` (view space looks down -z). `px` counts
// from the corner of the whole screen, as the depth image does, even while the menus are drawn in strips.
float3 view_position(int2 px, float z_ndc)
{
    const float z_view = linearize_view_z(z_ndc);
    const float2 guest_px = (float2(px) + 0.5f) * scale_tile.x;
    const float2 ndc = guest_px * viewport_transform.xy + viewport_transform.zw;
    return float3(-(ndc.x + proj_params.z) * z_view / proj_params.x, -(ndc.y + proj_params.w) * z_view / proj_params.y,
                  z_view);
}

// The geometric normal from the four neighbours' depths, taking on each axis the neighbour nearer in depth so the
// normal does not bend across a silhouette. Scale-free: a surface a hand's width from the camera has neighbours a
// fraction of a millimetre apart, and an absolute "too small to trust" test would throw its normal away.
float3 geometric_normal(int2 px, float3 P, float3 V, int2 lo, int2 hi)
{
    const int2 px_l = int2(max(px.x - 1, lo.x), px.y);
    const int2 px_r = int2(min(px.x + 1, hi.x), px.y);
    const int2 px_u = int2(px.x, max(px.y - 1, lo.y));
    const int2 px_d = int2(px.x, min(px.y + 1, hi.y));
    const float3 Pl = view_position(px_l, max(scene_depth.Load(int3(px_l, 0)), 1e-6f));
    const float3 Pr = view_position(px_r, max(scene_depth.Load(int3(px_r, 0)), 1e-6f));
    const float3 Pu = view_position(px_u, max(scene_depth.Load(int3(px_u, 0)), 1e-6f));
    const float3 Pd = view_position(px_d, max(scene_depth.Load(int3(px_d, 0)), 1e-6f));
    const float3 dx = (abs(Pl.z - P.z) < abs(Pr.z - P.z)) ? (P - Pl) : (Pr - P);
    const float3 dy = (abs(Pu.z - P.z) < abs(Pd.z - P.z)) ? (P - Pu) : (Pd - P);
    float3 N = cross(dx, dy);
    const float len2 = dot(N, N);
    if (!(len2 > dot(dx, dx) * dot(dy, dy) * 1e-8f))
        return V;
    N *= rsqrt(len2);
    return (dot(N, V) < 0.0f) ? -N : N;
}

// The cosine-weighted visible share of one slice between horizon angles h1 <= n <= h2, for a normal at angle n.
float integrate_arc(float h1, float h2, float n)
{
    const float cos_n = cos(n);
    const float sin_n = sin(n);
    return 0.25f * ((-cos(2.0f * h1 - n) + cos_n + 2.0f * h1 * sin_n) + (-cos(2.0f * h2 - n) + cos_n + 2.0f * h2 * sin_n));
}

// Fetch a complete slice before evaluating the two horizons. Both backends can issue
// the eight independent depth reads together instead of waiting on each
// sample to decide whether to issue the next.
static const uint k_steps = 4u;
struct SliceSamples
{
    float2 pixels[2 * k_steps];
    float depths[2 * k_steps];
};

SliceSamples load_slice(int2 centre, float2 omega, float4 distances, int2 lo, int2 hi)
{
    SliceSamples samples;
    [unroll]
    for (uint st = 0u; st < k_steps; ++st)
    {
        const float2 offset = omega * distances[st];
        samples.pixels[st] = floor(float2(centre) + 0.5f + offset);
        samples.pixels[st + k_steps] = floor(float2(centre) + 0.5f - offset);
#ifdef __spirv__
        // Vulkan need not return zero for an out-of-bounds fetch. Issue
        // only legal reads, then mask samples outside the player window.
        samples.depths[st] = scene_depth.Load(int3(clamp(int2(samples.pixels[st]), lo, hi), 0));
        samples.depths[st + k_steps] = scene_depth.Load(int3(clamp(int2(samples.pixels[st + k_steps]), lo, hi), 0));
#else
        samples.depths[st] = scene_depth.Load(int3(samples.pixels[st], 0));
        samples.depths[st + k_steps] = scene_depth.Load(int3(samples.pixels[st + k_steps], 0));
#endif
    }
#ifndef __spirv__
    // DX12 returns zero off the resource. Samples advance monotonically from the centre on either side of a
    // straight line, so a ray cannot re-enter the image. Only sub-windows
    // need extra clipping against pixels in the same depth resource.
    [branch]
    if (any(lo != 0) || any(hi != int2(target_bounds.xy)))
#endif
    {
        [unroll]
        for (uint i = 0; i < k_steps * 2u; ++i)
            samples.depths[i] = all(uint2(int2(samples.pixels[i]) - lo) <= uint2(hi - lo)) ? samples.depths[i] : 0.0f;
    }
    return samples;
}

float2 march_slice(SliceSamples samples, int2 centre, float3 P, float3 V, float2 start, float radius)
{
    float2 horizon = start;
    // The view ray is affine in host pixel coordinates. Reuse the centre
    // ray and its pixel step across all slices. For a sample at distance z,
    // S - P = (z - P.z) * ray + z * (sp - centre) * ray_step in xy.
    // Keeping the displacement local also avoids subtracting two large
    // world-space coordinates for a tap just one pixel away.
    const float2 ray = P.xy / P.z;
    const float2 ray_step = -scale_tile.x * viewport_transform.xy / proj_params.xy;
    const float inv_falloff = rcp(0.6f * radius);
    [unroll]
    for (uint side = 0u; side < 2u; ++side)
    {
        float4 candidates;
        [unroll]
        for (uint st = 0u; st < k_steps; ++st)
        {
            // floor already gave integer-valued coordinates within the
            // exact float range. Keep them for the view-space displacement.
            const float2 sp = samples.pixels[side * k_steps + st];
            const float sz = samples.depths[side * k_steps + st];
            const float z = linearize_view_z(sz);
            const float dz = z - P.z;
            const float2 offset = (sp - float2(centre)) * ray_step;
            const float3 d = float3(ray * dz + offset * z, dz);
            const float len2 = dot(d, d);
            const bool valid = (sz > 1e-5f) & (-z >= k_first_person_far) &
                               (len2 < radius * radius) & (len2 > 0.0f);
            // The reciprocal needs a positive argument only. Let it run
            // independently of the sky, weapon and radius tests.
            const float inv_len = rsqrt(select(len2 > 0.0f, len2, 1.0f));
            const float weight = saturate((radius - len2 * inv_len) * inv_falloff);
            const float candidate = lerp(start[side], dot(d, V) * inv_len, weight);
            candidates[st] = select(valid, candidate, start[side]);
        }
        // Each candidate uses the original tangent. Reduce the four
        // independent samples without carrying a dependency between taps.
        horizon[side] = max(start[side], max(max(candidates.x, candidates.y), max(candidates.z, candidates.w)));
    }
    return horizon;
}

[RootSignature(XE_HELPER_ROOT_SIGNATURE)]
#ifdef __spirv__
[numthreads(8, 8, 1)]
#else
[numthreads(16, 16, 1)]
#endif
void main(uint3 gid : SV_GroupID, uint lane : SV_GroupIndex)
{
#ifdef __spirv__
    // Keep the portable 64-invocation group size. Walk the same complete
    // 64x64 tiles in 8x8 groups, leaving partial tiles in raster order.
    uint2 group = gid.xy;
    const uint2 full = uint2(target_bounds.zw) >> 6u;
    if (all((group >> 3u) < full))
    {
        const uint index = (group.y & 7u) * (full.x * 8u) + group.x;
        group.x = ((index >> 6u) << 3u) | (index & 7u);
        group.y = (group.y & ~7u) | ((index >> 3u) & 7u);
    }
    const uint2 tid = (group << 3u) | uint2(lane & 7u, lane >> 3u);
#else
    // Keep adjacent rays together in a 16x16 group, with each 32
    // consecutive threads tracing a compact 8x4 region. Permute
    // complete 64x64 blocks only, before bounds checks or noise.
    uint2 group = gid.xy;
    const uint2 full = uint2(target_bounds.zw) >> 6u;
    if (all((group >> 2u) < full))
    {
        const uint index = (group.y & 3u) * (full.x * 4u) + group.x;
        group.x = ((index >> 4u) << 2u) | (index & 3u);
        group.y = (group.y & ~3u) | ((index >> 2u) & 3u);
    }
    const uint2 local = uint2(((lane >> 2u) & 8u) | (lane & 7u),
                              ((lane >> 4u) & 12u) | ((lane >> 3u) & 3u));
    const uint2 tid = (group << 4u) | local;
#endif
    if (tid.x >= (uint)target_bounds.z || tid.y >= (uint)target_bounds.w)
        return;
    const int2 lo = int2(window_host.xy);
    const int2 hi = int2(window_host.zw);
    const int2 px = int2(tid.xy * 2u);
    // The menus are drawn in strips, each with its own dispatch: trace only the rows pass 2's 5x5 taps can reach from
    // the strip being drawn (5 host pixels at most). It reads none of the others.
    if (px.y < int(strip_rows.x) - 6 || px.y > int(strip_rows.y) + 6)
        return;
    if (px.x < lo.x || px.x > hi.x || px.y < lo.y || px.y > hi.y)
    {
        ao_out[tid.xy] = AO_VALUE(1.0f, 1e5f, 0.0f);
        return;
    }
    const float z_ndc = scene_depth.Load(int3(px, 0));
    if (z_ndc <= 1e-5f || abs(z_ndc * proj_z_depth.z + proj_z_depth.w) <= 1e-7f)
    {
        ao_out[tid.xy] = AO_VALUE(1.0f, 1e5f, 0.0f); // sky
        return;
    }
    const float3 P = view_position(px, z_ndc);
    const float view_dist = max(-P.z, 0.0f);

    // host pixels a world unit covers at this depth; the search is capped at a share of the window's height, which
    // also shortens the world radius it stands for (so the falloff still reaches zero at the edge of the search)
    const float window_height = mode_params.w * scale_tile.y;
    const float pixels_per_unit = abs(proj_params.y) * 0.5f * window_height / max(view_dist, 0.05f);
    const float max_radius_px = k_max_radius_window * window_height;
    float radius = k_world_radius;
    float radius_px = radius * pixels_per_unit;
    if (radius_px > max_radius_px)
    {
        radius_px = max_radius_px;
        radius = radius_px / pixels_per_unit;
    }
    // too far for the search to cover more than a few pixels: nothing to find, fade out
    const float weight = smoothstep(k_first_person_near, k_first_person_far, view_dist) * saturate((radius_px - 3.0f) / 5.0f);
    if (weight <= 0.001f)
    {
        ao_out[tid.xy] = AO_VALUE(1.0f, view_dist, 1.0f);
        return;
    }

    const float3 V = normalize(-P);
    const float3 N = geometric_normal(px, P, V, lo, hi);
    const float noise_direction = ign(float2(tid.xy));
    const float noise_step = ign(float2(tid.xy) + float2(7.31f, 13.73f));
    // a few degrees above the tangent plane: depth is stored per pixel, so a flat surface is a staircase of samples
    static const float k_horizon_bias = 0.07f;
    static const uint k_slices = 6u;
    const float4 f = (float4(0, 1, 2, 3) + 0.2f + 0.8f * noise_step) / (float)k_steps;
    const float4 distances = max(f * f * radius_px, 1.5f);

    float visibility = 0.0f;
    for (uint s = 0u; s < k_slices; ++s)
    {
        float sin_phi, cos_phi;
        sincos(((float)s + noise_direction) * (k_pi / (float)k_slices), sin_phi, cos_phi);
        const float2 omega = float2(cos_phi, sin_phi);
        // Run the tangent and angular calculations while the slice's
        // scattered depth reads are in flight.
        const SliceSamples samples = load_slice(px, omega, distances, lo, hi);
        // the slice's direction in view space: one host pixel along omega at P's depth, made perpendicular to V
        const float2 ndc_step = omega * (scale_tile.x * viewport_transform.xy);
        float3 T = float3(-ndc_step.x * P.z / proj_params.x, -ndc_step.y * P.z / proj_params.y, 0.0f);
        T -= V * dot(T, V);
        const float t_len2 = dot(T, T);
        if (!(t_len2 > 0.0f))
        {
            visibility += 1.0f;
            continue;
        }
        T *= rsqrt(t_len2);
        const float n_v = dot(N, V);
        const float n_t = dot(N, T);
        const float n_len = sqrt(n_v * n_v + n_t * n_t);
        if (n_len <= 1e-4f)
        {
            visibility += 1.0f;
            continue;
        }
        const float n = atan2(n_t, max(n_v, 1e-4f));
        const float start_pos = cos(min(n + k_half_pi - k_horizon_bias, k_pi));
        const float start_neg = cos(min(k_half_pi - n - k_horizon_bias, k_pi));
        const float2 horizons = march_slice(samples, px, P, V, float2(start_pos, start_neg), radius);
        const float cos_pos = horizons.x, cos_neg = horizons.y;
        // an untouched horizon is the tangent plane itself (the bias taken back out): a flat surface is exactly 1
        float h2 = (cos_pos <= start_pos + 1e-4f) ? (n + k_half_pi) : acos(clamp(cos_pos, -1.0f, 1.0f));
        float h1 = (cos_neg <= start_neg + 1e-4f) ? (n - k_half_pi) : -acos(clamp(cos_neg, -1.0f, 1.0f));
        h1 = n + max(h1 - n, -k_half_pi);
        h2 = n + min(h2 - n, k_half_pi);
        visibility += n_len * integrate_arc(h1, h2, n);
    }
    visibility = saturate(visibility / (float)k_slices);

    // Medium and High trace the same thing; High only shades more deeply.
    const bool high = mode_params.x > 1.5f;
    const float ao = lerp(1.0f, max(visibility, high ? 0.35f : 0.50f), (high ? 1.0f : 0.6f) * weight);
    ao_out[tid.xy] = AO_VALUE(ao, view_dist, 1.0f);
}
