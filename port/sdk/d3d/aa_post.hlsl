// port/sdk/d3d/aa_post.hlsl: Pre-HUD post-tonemap anti-aliasing (FXAA 3.11 Quality and SMAA 1x).
// Runs on the finished 3D scene render target right after screen_postprocess_render_view and before
// HUD/UI/text rendering so 3D edges are smoothed while HD fonts, reticles, and menus stay razor-sharp.
//
// Edge detection operates in perceptual gamma space (sqrt(reinhard(rgb))), and colors are
// blended close to how the eye sees them (to_seen). Alpha is kept. Halo 3's R16G16B16A16_SFLOAT 7e3 target holds linear light times
// 2^its exponent bias (32 for white): light.x takes that off again, as the thresholds are for white at 1. An
// R8G8B8A8_UNORM target is gamma-encoded already.
//
// All fetches are clamped inside rect = (x0, y0, width, height) so split-screen viewports never bleed.

#include "helper_binding.hlsli"

#ifndef AA_DST_FORMAT
#define AA_DST_FORMAT "rgba16f"
#endif

// Perceptual luma: of linear/HDR color (Reinhard-compressed + gamma 2.0 approximation) with light_scale to bring
// white to 1, or with light_scale 0 of color that is gamma-encoded already
float perceptual_luma(float3 rgb, float light_scale)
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
float3 to_seen(float3 rgb, float light_scale)
{
    if (light_scale == 0.0f)
        return rgb;
    const float3 c = max(rgb, 0.0f) * light_scale;
    return lerp(sqrt(c), 1.0f + 0.5f * log(max(c, 1.0f)), step(1.0f, c));
}

float3 from_seen(float3 seen, float light_scale)
{
    if (light_scale == 0.0f)
        return seen;
    return lerp(seen * seen, exp(2.0f * (max(seen, 1.0f) - 1.0f)), step(1.0f, seen)) / light_scale;
}

int2 clamp_rect(int2 p, int4 r)
{
    return clamp(p, r.xy, r.xy + r.zw - int2(1, 1));
}

// ============================================================================
// FXAA 3.11 Quality (1-pass compute shader)
// ============================================================================
#ifdef AA_PASS_FXAA

XE_VK([[vk::binding(0, 0)]]) Texture2D<float4> source : register(t0);
XE_VK([[vk::binding(1, 0)]] [[vk::image_format(AA_DST_FORMAT)]]) RWTexture2D<float4> destination : register(u0);
XE_VK([[vk::binding(2, 0)]]) cbuffer parameters : register(b0)
{
    int4 rect; // x0, y0, width, height
    float4 light; // x: perceptual_luma's light_scale
};

float4 fetch_clamped(int2 p)
{
    return source.Load(int3(clamp_rect(p, rect), 0));
}

float luma_at(int2 p)
{
    return perceptual_luma(fetch_clamped(p).rgb, light.x);
}

// The mean of the texels' lumas, which the end-of-edge search compares with other means of lumas. (The luma of their
// mean color is higher, so the search ended too early.)
float luma_bilinear(float2 p)
{
    float2 f = floor(p);
    float2 w = p - f;
    int2 p0 = int2(f);
    return lerp(lerp(luma_at(p0), luma_at(p0 + int2(1, 0)), w.x),
                lerp(luma_at(p0 + int2(0, 1)), luma_at(p0 + int2(1, 1)), w.x), w.y);
}

float3 seen_at(int2 p)
{
    return to_seen(fetch_clamped(p).rgb, light.x);
}

float3 seen_bilinear(float2 p)
{
    float2 f = floor(p);
    float2 w = p - f;
    int2 p0 = int2(f);
    return lerp(lerp(seen_at(p0), seen_at(p0 + int2(1, 0)), w.x),
                lerp(seen_at(p0 + int2(0, 1)), seen_at(p0 + int2(1, 1)), w.x), w.y);
}

[RootSignature(XE_HELPER_ROOT_SIGNATURE)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float4 rgbaM = fetch_clamped(at);
    const float lumaM = perceptual_luma(rgbaM.rgb, light.x);
    const float lumaN = luma_at(at + int2(0, -1));
    const float lumaS = luma_at(at + int2(0, 1));
    const float lumaW = luma_at(at + int2(-1, 0));
    const float lumaE = luma_at(at + int2(1, 0));

    const float rangeMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
    const float rangeMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
    const float range = rangeMax - rangeMin;

    if (range < max(0.0312f, rangeMax * 0.125f))
    {
        destination[at] = rgbaM;
        return;
    }

    const float lumaNW = luma_at(at + int2(-1, -1));
    const float lumaNE = luma_at(at + int2(1, -1));
    const float lumaSW = luma_at(at + int2(-1, 1));
    const float lumaSE = luma_at(at + int2(1, 1));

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

    float lumaEnd1 = luma_bilinear(pos1) - lumaLocalAvg;
    float lumaEnd2 = luma_bilinear(pos2) - lumaLocalAvg;
    bool reached1 = abs(lumaEnd1) >= gradScaled;
    bool reached2 = abs(lumaEnd2) >= gradScaled;
    bool reachedBoth = reached1 && reached2;

    if (!reached1) pos1 -= offset;
    if (!reached2) pos2 += offset;

    static const float k_steps[10] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.5f, 2.0f, 2.0f, 2.0f, 2.0f, 4.0f };
    if (!reachedBoth)
    {
        [unroll]
        for (int i = 0; i < 10; i++)
        {
            if (!reached1)
                lumaEnd1 = luma_bilinear(pos1) - lumaLocalAvg;
            if (!reached2)
                lumaEnd2 = luma_bilinear(pos2) - lumaLocalAvg;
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

    destination[at] = float4(from_seen(seen_bilinear(finalPos), light.x), rgbaM.a);
}

#endif // AA_PASS_FXAA

// ============================================================================
// SMAA 1x Pass 1: Perceptual Luma Edge Detection with Local Contrast Adaptation
// ============================================================================
#ifdef AA_PASS_SMAA_EDGE

XE_VK([[vk::binding(0, 0)]]) Texture2D<float4> source : register(t0);
XE_VK([[vk::binding(1, 0)]] [[vk::image_format("rgba8")]]) RWTexture2D<float4> destination : register(u0);
XE_VK([[vk::binding(2, 0)]]) cbuffer parameters : register(b0)
{
    int4 rect; // x0, y0, width, height
    float4 light; // x: perceptual_luma's light_scale
};

float luma_at(int2 p)
{
    return perceptual_luma(source.Load(int3(clamp_rect(p, rect), 0)).rgb, light.x);
}

[RootSignature(XE_HELPER_ROOT_SIGNATURE)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float k_threshold = 0.05f; // SMAA Ultra preset threshold: menus and night scenes are dark
    const float k_local_contrast_adaptation = 2.0f;

    const float L = luma_at(at);
    const float Lleft = luma_at(at + int2(-1, 0));
    const float Ltop = luma_at(at + int2(0, -1));

    float2 delta;
    delta.x = abs(L - Lleft); // vertical edge on left border
    delta.y = abs(L - Ltop);  // horizontal edge on top border

    float2 edges = step(float2(k_threshold, k_threshold), delta);
    if (dot(edges, float2(1.0f, 1.0f)) == 0.0f)
    {
        destination[at] = float4(0.0f, 0.0f, 0.0f, 0.0f);
        return;
    }

    const float Lright = luma_at(at + int2(1, 0));
    const float Lbottom = luma_at(at + int2(0, 1));
    const float Lleftleft = luma_at(at + int2(-2, 0));
    const float Ltoptop = luma_at(at + int2(0, -2));

    float maxDelta = max(delta.x, delta.y);
    maxDelta = max(maxDelta, abs(L - Lright));
    maxDelta = max(maxDelta, abs(L - Lbottom));
    maxDelta = max(maxDelta, abs(Lleft - Lleftleft));
    maxDelta = max(maxDelta, abs(Ltop - Ltoptop));

    edges *= step(maxDelta, k_local_contrast_adaptation * delta);
    destination[at] = float4(edges.x, edges.y, 0.0f, 0.0f);
}

#endif // AA_PASS_SMAA_EDGE

// ============================================================================
// SMAA 1x Pass 2: Analytical Blending Weight Calculation (L / Z / U patterns)
// ============================================================================
#ifdef AA_PASS_SMAA_WEIGHT

XE_VK([[vk::binding(0, 0)]]) Texture2D<float4> edgesTex : register(t0);
XE_VK([[vk::binding(1, 0)]] [[vk::image_format("rgba8")]]) RWTexture2D<float4> destination : register(u0);
XE_VK([[vk::binding(2, 0)]]) cbuffer parameters : register(b0)
{
    int4 rect; // x0, y0, width, height
    float4 light; // x: perceptual_luma's light_scale
};

float2 edge_at(int2 p)
{
    if (p.x < rect.x || p.y < rect.y || p.x >= rect.x + rect.z || p.y >= rect.y + rect.w)
        return float2(0.0f, 0.0f);
    return edgesTex.Load(int3(p, 0)).rg;
}

// 1 for the end of the run that is nearer to this pixel, half for each when they are as far
float2 nearer_end(int d1, int d2)
{
    return d1 == d2 ? float2(0.5f, 0.5f) : d1 < d2 ? float2(1.0f, 0.0f) : float2(0.0f, 1.0f);
}

// Keeps square corners: blend only a quarter there, as SMAA's corner rounding of 25 does. At a corner the crossing
// edge goes on past its first pixel. At a step of a slanted edge it does not, and those are what to smooth.
// past_neg / past_pos: whether it goes on, at the two ends, on the negative and on the positive side.
float2 corner_factor(float2 near, float2 past_neg, float2 past_pos)
{
    return saturate(1.0f - 0.75f * float2(dot(near, past_neg), dot(near, past_pos)));
}

// Analytical SMAA trapezoidal crossing-edge area for a line of length (d1 + d2 + 1)
// with crossing indicators (e1, e2) in {0, 1, 2, 3}:
//   bit 0 = crossing edge on negative side (up for horizontal, left for vertical)
//   bit 1 = crossing edge on positive side (down for horizontal, right for vertical)
// Returns (weight_neg, weight_pos) in [0, 0.5].
float2 smaa_area(float d1, float d2, int e1, int e2)
{
    const float total = d1 + d2 + 1.0f;
    // Signed crossing offsets: -0.5 for neg side, +0.5 for pos side, 0 for none/both
    const float s1 = (e1 == 1) ? -0.5f : ((e1 == 2) ? 0.5f : 0.0f);
    const float s2 = (e2 == 1) ? -0.5f : ((e2 == 2) ? 0.5f : 0.0f);

    if (s1 == 0.0f && s2 == 0.0f)
        return float2(0.0f, 0.0f);

    // Line height at left and right of this pixel (center at x = d1 + 0.5)
    float yA = lerp(s1, s2, d1 / total);
    float yB = lerp(s1, s2, (d1 + 1.0f) / total);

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

[RootSignature(XE_HELPER_ROOT_SIGNATURE)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float2 e = edge_at(at);
    float4 weights = float4(0.0f, 0.0f, 0.0f, 0.0f);
    const int k_max_steps = 16;

    // Horizontal edge (top border of pixel): blend vertically (weights.r = top, weights.g = bottom)
    if (e.y > 0.5f)
    {
        int dLeft = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(at + int2(-i, 0)).y < 0.5f)
                break;
            dLeft = i;
        }
        int dRight = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(at + int2(i, 0)).y < 0.5f)
                break;
            dRight = i;
        }
        // Crossing vertical edges at the left and right ends of this horizontal run
        int eLeft = (edge_at(at + int2(-dLeft, -1)).x > 0.5f ? 1 : 0) |
                    (edge_at(at + int2(-dLeft,  0)).x > 0.5f ? 2 : 0);
        int eRight = (edge_at(at + int2(dRight + 1, -1)).x > 0.5f ? 1 : 0) |
                     (edge_at(at + int2(dRight + 1,  0)).x > 0.5f ? 2 : 0);

        float2 a = smaa_area((float)dLeft, (float)dRight, eLeft, eRight);
        const float2 near = nearer_end(dLeft, dRight);
        weights.rg = a * corner_factor(near,
            float2(edge_at(at + int2(-dLeft, -2)).x, edge_at(at + int2(dRight + 1, -2)).x),
            float2(edge_at(at + int2(-dLeft,  1)).x, edge_at(at + int2(dRight + 1,  1)).x));
    }

    // Vertical edge (left border of pixel): blend horizontally (weights.b = left, weights.a = right)
    if (e.x > 0.5f)
    {
        int dUp = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(at + int2(0, -i)).x < 0.5f)
                break;
            dUp = i;
        }
        int dDown = 0;
        for (int i = 1; i <= k_max_steps; i++)
        {
            if (edge_at(at + int2(0, i)).x < 0.5f)
                break;
            dDown = i;
        }
        int eUp = (edge_at(at + int2(-1, -dUp)).y > 0.5f ? 1 : 0) |
                  (edge_at(at + int2( 0, -dUp)).y > 0.5f ? 2 : 0);
        int eDown = (edge_at(at + int2(-1, dDown + 1)).y > 0.5f ? 1 : 0) |
                    (edge_at(at + int2( 0, dDown + 1)).y > 0.5f ? 2 : 0);

        float2 a = smaa_area((float)dUp, (float)dDown, eUp, eDown);
        const float2 near = nearer_end(dUp, dDown);
        weights.ba = a * corner_factor(near,
            float2(edge_at(at + int2(-2, -dUp)).y, edge_at(at + int2(-2, dDown + 1)).y),
            float2(edge_at(at + int2( 1, -dUp)).y, edge_at(at + int2( 1, dDown + 1)).y));
    }

    destination[at] = weights;
}

#endif // AA_PASS_SMAA_WEIGHT

// ============================================================================
// SMAA 1x Pass 3: Neighborhood Blending
// ============================================================================
#ifdef AA_PASS_SMAA_BLEND

XE_VK([[vk::binding(0, 0)]]) Texture2D<float4> source : register(t0);
XE_VK([[vk::binding(1, 0)]]) Texture2D<float4> weightsTex : register(t1);
XE_VK([[vk::binding(2, 0)]] [[vk::image_format(AA_DST_FORMAT)]]) RWTexture2D<float4> destination : register(u0);
XE_VK([[vk::binding(3, 0)]]) cbuffer parameters : register(b0)
{
    int4 rect; // x0, y0, width, height
    float4 light; // x: perceptual_luma's light_scale
};

float4 color_at(int2 p)
{
    return source.Load(int3(clamp_rect(p, rect), 0));
}

float3 seen_at(int2 p)
{
    return to_seen(color_at(p).rgb, light.x);
}

float4 weight_at(int2 p)
{
    if (p.x < rect.x || p.y < rect.y || p.x >= rect.x + rect.z || p.y >= rect.y + rect.w)
        return float4(0.0f, 0.0f, 0.0f, 0.0f);
    return weightsTex.Load(int3(p, 0));
}

[RootSignature(XE_HELPER_ROOT_SIGNATURE)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= (uint)rect.z || id.y >= (uint)rect.w)
        return;

    const int2 at = rect.xy + int2(id.xy);
    const float4 center = color_at(at);

    // Fetch blending weights for the 4 borders around this pixel:
    //   a.x = right border  (left weight of right neighbor)
    //   a.y = bottom border (top weight of bottom neighbor)
    //   a.z = top border    (bottom weight of this pixel)
    //   a.w = left border   (right weight of this pixel)
    const float4 wHere = weight_at(at);
    const float4 wRight = weight_at(at + int2(1, 0));
    const float4 wBottom = weight_at(at + int2(0, 1));

    float4 a;
    a.x = wRight.b;  // right
    a.y = wBottom.r; // bottom
    a.z = wHere.g;   // top
    a.w = wHere.a;   // left

    if (dot(a, float4(1.0f, 1.0f, 1.0f, 1.0f)) < 1e-5f)
    {
        destination[at] = center;
        return;
    }

    // Choose dominant blending axis (horizontal vs vertical)
    const bool horiz = max(a.x, a.w) > max(a.y, a.z);
    float2 blendWeights = horiz ? float2(a.x, a.w) : float2(a.y, a.z);
    blendWeights /= max(blendWeights.x + blendWeights.y, 1e-5f);

    const float3 seen = to_seen(center.rgb, light.x);
    float3 c1 = horiz ? lerp(seen, seen_at(at + int2(1, 0)), a.x)
                      : lerp(seen, seen_at(at + int2(0, 1)), a.y);
    float3 c2 = horiz ? lerp(seen, seen_at(at + int2(-1, 0)), a.w)
                      : lerp(seen, seen_at(at + int2(0, -1)), a.z);

    float3 blended = c1 * blendWeights.x + c2 * blendWeights.y;
    destination[at] = float4(from_seen(blended, light.x), center.a);
}

#endif // AA_PASS_SMAA_BLEND
