// port/sdk/d3d/d3d12_copy.hlsl: the Direct3D 12 backend's graphics copies (d3d12_backend.cpp), the ones Direct3D 12
// cannot do with a copy command and Vulkan does with vkCmdBlitImage / vkCmdCopyImage:
//   COPY_COLOR    a rectangle of a color image into a rectangle of another's render target, scaled by nearest texel
//                 (vkCmdBlitImage, VK_FILTER_NEAREST: texel floor((pixel centre - destination origin) * source size /
//                 destination size) of the source rectangle) and converted to the target's format by value;
//   COPY_PRESENT  the display image onto the swapchain's back buffer with bilinear filtering (vkCmdBlitImage,
//                 VK_FILTER_LINEAR), the viewport being the letterboxed / pillarboxed destination rectangle;
//   COPY_DEPTH    a rectangle of a depth image's depth into another depth image of its format (SV_Depth): Direct3D 12
//                 copies depth / stencil subresources only whole (CopyTextureRegion);
//   COPY_STENCIL  one bit of the same rectangle's stencil: the pixel is discarded unless the source's stencil has bit
//                 options.x, and the pipeline replaces only that bit (stencil write mask 1 << bit, reference 0xff),
//                 after the rectangle's stencil was cleared to 0; eight draws copy the stencil (shaders cannot write
//                 stencil without SV_StencilRef, which not every device has);
//   COPY_DEPTH_STENCIL  both at once, on a device that has SV_StencilRef.
//   COPY_PWL and COPY_7E3  load one source texel for each destination pixel. These use the compute helpers'
//                 transfer functions with a render target output (see d3d12_color_shaders.py).
// One vertex shader (vs_main) draws a triangle covering the viewport; the scissor keeps the destination rectangle.
//
// Built into d3d12_copy_dxil.h (do not edit that file by hand; tmp/d3d12_phase3_backend/scripts/dxil_headers.sh):
//   dxc -T vs_6_0 -E vs_main -HV 2021 -O3 -WX port/sdk/d3d/d3d12_copy.hlsl -Fo <out>.dxil
//   dxc -T ps_6_0 -E ps_main -HV 2021 -O3 -WX -D COPY_COLOR port/sdk/d3d/d3d12_copy.hlsl -Fo <out>.dxil
//   (and -D COPY_PRESENT, -D COPY_DEPTH, -D COPY_STENCIL, -D COPY_DEPTH_STENCIL the same way)
// Root signature (every entry point embeds it): root constants b0 (the rectangles, the stencil bit), an SRV table
// t0-t1 (t0 the source color / depth, t1 the source stencil, its view mapping the stencil into .x) and a static linear
// clamping sampler s0.

#define XE_COPY_ROOT_SIGNATURE \
    "RootConstants(num32BitConstants = 12, b0), " \
    "DescriptorTable(SRV(t0, numDescriptors = 2, flags = DESCRIPTORS_VOLATILE)), " \
    "StaticSampler(s0, filter = FILTER_MIN_MAG_MIP_LINEAR, addressU = TEXTURE_ADDRESS_CLAMP, " \
    "addressV = TEXTURE_ADDRESS_CLAMP, addressW = TEXTURE_ADDRESS_CLAMP)"

cbuffer copy_constants : register(b0)
{
    int4 source_rect;      // x, y, width, height in source texels
    int4 destination_rect; // x, y, width, height in render target pixels
    uint4 options;         // x: the stencil bit (COPY_STENCIL); y: not 0: gathers a 4x view's sample 0 (the depth and
                           // stencil copies), y render target pixels a guest pixel; z: its rows too
};

#if defined(COPY_COLOR) || defined(COPY_PRESENT) || defined(COPY_PWL) || defined(COPY_7E3) || \
    defined(COPY_RESTORE) || defined(COPY_DECODE8) || defined(COPY_ENCODE16)
Texture2D<float4> source : register(t0);
#endif
#ifdef COPY_PRESENT
SamplerState linear_clamp : register(s0);
#endif
#if defined(COPY_DEPTH) || defined(COPY_DEPTH_STENCIL)
Texture2D<float> source_depth : register(t0);
#endif
#if defined(COPY_STENCIL) || defined(COPY_DEPTH_STENCIL)
Texture2D<uint> source_stencil : register(t1);
#endif

// The source texel a pixel copies 1:1 (depth, stencil).
int2 source_texel(float2 position)
{
    int2 at = int2(position) - destination_rect.xy;
    if (options.y != 0u) {
        // depth_sample0 (vulkan_device.cpp): each pair of guest pixels comes from every other pair of the source
        const uint2 pixel = uint2(at) / options.y, within = uint2(at) % options.y;
        const uint2 sampled = (((pixel & ~1u) << 1u) | (pixel & 1u)) * options.y + within;
        at = int2(sampled.x, options.z != 0u ? (int)sampled.y : at.y);
    }
    return source_rect.xy + at;
}

[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 vs_main(uint id : SV_VertexID) : SV_Position
{
    const float2 corner = float2((id << 1) & 2u, id & 2u);
    return float4(corner * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
}

#if defined(COPY_PRESENT_GAMMA)
#include "display_gamma.hlsl"
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    return display_gamma(source.Load(int3(position.xy, 0)).rgb);
}
#elif defined(COPY_RESTORE)
// Equal-sized rectangles have an integer translation, including border fills.
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    return source.Load(int3(int2(position.xy) + (source_rect.xy - destination_rect.xy), 0));
}
#elif defined(COPY_DECODE8) || defined(COPY_ENCODE16)
// The four straight segments of pwl_convert.hlsl intersect at each
// breakpoint. Take their envelope in code space for the UNORM aliases.
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    float4 c = source.Load(int3(position.xy, 0));
#ifdef COPY_DECODE8
    float3 x = c.rgb * 255.0f;
    float3 v = max(max(x, 2.0f * x - 64.0f), max(4.0f * x - 256.0f, 8.0f * x - 1024.0f));
    // The low two segments contribute zero to this correction.
    c.rgb = (v + trunc(v * select(v >= 512.0f, 8.0f / 1024.0f, 4.0f / 1024.0f))) * (1.0f / 1023.0f);
#else
    // Truncate before adding the integer offsets. Adding them first can
    // round a value just below a code boundary up to the next code.
    const float bias = 1.0f / 64.0f;
    float3 x = c.rgb * 1023.0f;
    float3 a = min(trunc(x + bias), trunc(x * 0.5f + bias) + 32.0f);
    float3 b = min(trunc(x * 0.25f + bias) + 64.0f, trunc(x * 0.125f + bias) + 128.0f);
    c.rgb = min(a, b) * (1.0f / 255.0f);
#endif
    return c;
}
#elif defined(COPY_PWL)
#include "pwl_convert.hlsl"
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    return convert_pwl(source.Load(int3(position.xy, 0)));
}
#elif defined(COPY_7E3)
#include "edram_7e3.hlsl"
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    return encode_7e3(source.Load(int3(position.xy, 0)));
}
#elif defined(COPY_COLOR)
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    const float2 scale = float2(source_rect.zw) / float2(destination_rect.zw);
    const int2 texel = source_rect.xy + int2(floor((position.xy - float2(destination_rect.xy)) * scale));
    return source.Load(int3(texel, 0));
}
#elif defined(COPY_PRESENT)
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float4 ps_main(float4 position : SV_Position) : SV_Target0
{
    const float2 uv = (position.xy - float2(destination_rect.xy)) / float2(destination_rect.zw);
    return float4(source.SampleLevel(linear_clamp, uv, 0.0f).rgb, 1.0f);
}
#elif defined(COPY_DEPTH)
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
float ps_main(float4 position : SV_Position) : SV_Depth
{
    return source_depth.Load(int3(source_texel(position.xy), 0));
}
#elif defined(COPY_STENCIL)
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
void ps_main(float4 position : SV_Position)
{
    if (((source_stencil.Load(int3(source_texel(position.xy), 0)) >> options.x) & 1u) == 0u)
        discard;
}
#elif defined(COPY_DEPTH_STENCIL)
struct s_depth_stencil {
    float depth : SV_Depth;
    uint stencil : SV_StencilRef;
};
[RootSignature(XE_COPY_ROOT_SIGNATURE)]
s_depth_stencil ps_main(float4 position : SV_Position)
{
    const int3 texel = int3(source_texel(position.xy), 0);
    s_depth_stencil o;
    o.depth = source_depth.Load(texel);
    o.stencil = source_stencil.Load(texel);
    return o;
}
#endif
