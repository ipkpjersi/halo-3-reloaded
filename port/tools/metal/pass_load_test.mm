// Offscreen test. No game files or shader pack are needed.
#include "../../sdk/d3d/metal_bind.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" gpu_result vulkan_gpu_backend_create(const s_gpu_backend_create_info *, s_gpu_backend **)
{
    return k_gpu_unsupported;
}
extern "C" void PORT_MS_ABI port_write_error(const char *text) { fputs(text, stderr); }
extern "C" int port_window_is_focused(void) { return 1; }
extern "C" uint32_t PORT_MS_ABI port_vk_frame_rate(void) { return 0; }
extern "C" void port_window_extent(unsigned int *w, unsigned int *h, unsigned long *revision)
{
    *w = *h = 0;
    *revision = 0;
}

namespace {
constexpr uint32_t width = 256, height = 4;
std::atomic<int> totals{0};
s_gpu_backend *gpu;

void log_line(void *, const char *text)
{
    if (strstr(text, "gpass: frame") && strstr(text, " total="))
        ++totals;
    fprintf(stderr, "%s\n", text);
}

s_gpu_image *image(uint32_t format, uint32_t w = width)
{
    s_gpu_image_desc desc = {};
    desc.view_type = k_gpu_view_2d;
    desc.width = w;
    desc.height = height;
    desc.depth = desc.array_layers = desc.mip_levels = 1;
    desc.format = format;
    desc.usage = k_gpu_image_color_attachment | k_gpu_image_sampled | k_gpu_image_storage |
                 k_gpu_image_transfer_src | k_gpu_image_transfer_dst;
    auto *result = gpu_image_create(gpu, &desc);
    assert(result);
    return result;
}

std::vector<uint8_t> pixels(s_gpu_image *input)
{
    const NSUInteger stride = width * (metal_image(input)->desc.format == k_gpu_format_r16g16b16a16_unorm ? 8 : 4);
    id<MTLBuffer> data = [metal(gpu).device newBufferWithLength:stride * height options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> cmd = [metal(gpu).queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
    [blit copyFromTexture:metal_image(input)->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(width, height, 1) toBuffer:data destinationOffset:0
     destinationBytesPerRow:stride destinationBytesPerImage:stride * height];
    [blit endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];
    assert(data && cmd.status == MTLCommandBufferStatusCompleted);
    auto *bytes = (const uint8_t *)data.contents;
    return {bytes, bytes + stride * height};
}

void compare(uint32_t mode, uint32_t slot)
{
    const auto codes = k_gpu_format_r8g8b8a8_unorm, linear = k_gpu_format_r16g16b16a16_unorm;
    const bool encode = mode == k_gpu_color_load_pwl_encode;
    auto *source = image(encode ? linear : codes);
    const auto format = mode == k_gpu_color_load_pwl_decode ? linear : codes;
    auto *reference = image(format), *actual = image(format);
    auto *small = image(codes, width / 2), *half = image(k_gpu_format_r16g16b16a16_sfloat);
    const uint32_t stride = width * (encode ? 8 : 4);
    id<MTLBuffer> data = [metal(gpu).device newBufferWithLength:stride * height options:MTLResourceStorageModeShared];
    for (unsigned i = 0; i < stride * height; ++i)
        ((uint8_t *)data.contents)[i] = (uint8_t)(i * 37 + i / 4);
    id<MTLCommandBuffer> cmd = [metal(gpu).queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
    [blit copyFromBuffer:data sourceOffset:0 sourceBytesPerRow:stride sourceBytesPerImage:stride * height
               sourceSize:MTLSizeMake(width, height, 1) toTexture:metal_image(source)->texture destinationSlice:0
         destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];
    assert(cmd.status == MTLCommandBufferStatusCompleted);
    assert(gpu_frame_begin(gpu) == k_gpu_ok);
    if (mode == k_gpu_color_load_copy)
        gpu_cmd_copy_image(gpu, source, 0, 0, width, height, reference, 0, 0, 0, 0, width, height);
    else
        assert(gpu_cmd_convert_pwl(gpu, source, reference, encode));
    s_gpu_color_load load{source, slot, mode};
    s_gpu_image *targets[4] = {};
    targets[slot] = actual;
    assert(gpu_loads_color_inside_pass(gpu, targets, slot + 1, nullptr, &load));
    gpu_cmd_begin_rendering_with_load(gpu, targets, slot + 1, nullptr, nullptr, &load);
    gpu_cmd_end_rendering(gpu);
    load.slot = 0;
    assert(!gpu_loads_color_inside_pass(gpu, &source, 1, nullptr, &load));
    assert(!gpu_loads_color_inside_pass(gpu, &half, 1, nullptr, &load));
    s_gpu_image *partial[] = {actual, small};
    assert(!gpu_loads_color_inside_pass(gpu, partial, 2, nullptr, &load));
    assert(gpu_frame_end(gpu, 1) == k_gpu_ok);
    auto expected = pixels(reference);
    assert(expected[0] != expected[4] || expected[1] != expected[5]);
    assert(pixels(actual) == expected);
    for (auto *item : {source, reference, actual, small, half})
        gpu_image_destroy(gpu, item);
}
} // namespace

int main()
{
    @autoreleasepool {
        s_gpu_backend_create_info info = {};
        info.device_index = -1;
        info.log = log_line;
        assert(metal_gpu_backend_create(&info, &gpu) == k_gpu_ok);
        for (unsigned slot : {0u, 2u})
            for (unsigned mode = 0; mode <= k_gpu_color_load_pwl_encode; ++mode)
                compare(mode, slot);
        const uint32_t period = metal(gpu).pass_trace_period;
        gpu_backend_destroy(gpu);
        assert(totals == (period ? 6 / period : 0));
        printf("6 Metal copy and gamma comparisons passed, %d traced frames\n", totals.load());
    }
}
