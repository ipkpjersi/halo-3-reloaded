#ifndef PORT_D3D_METAL_PASS_TRACE_H
#define PORT_D3D_METAL_PASS_TRACE_H

#include "metal_internal.h"
#include <string>
#include <vector>

struct MetalPassKind;

struct MetalPassSpan {
    const MetalPassKind *kind;
    std::string name;
    uint32_t first_sample;
    uint32_t command_buffer;
    uint32_t work = 0;
    uint64_t shader = 0;
    NSUInteger largest_copy = 0;
};

struct MetalPassTrace {
    uint64_t serial = 0;
    id<MTLCounterSampleBuffer> samples;
    id<MTLCommandBuffer> previous_frame;
    MTLTimestamp cpu_start = 0, gpu_start = 0;
    std::vector<MetalPassSpan> spans;
    MetalPassSpan *open = nullptr, *uploads = nullptr;
    uint32_t omitted = 0;
};

uint32_t metal_pass_trace_period(const MetalBackend &b);
MetalPassTrace *metal_pass_trace_begin(const MetalBackend &b, uint64_t serial, id<MTLCommandBuffer> previous_frame);
void metal_pass_trace_finish(const MetalBackend &b, MetalPassTrace *trace, NSArray<id<MTLCommandBuffer>> *command_buffers,
                             double gpu_ms);

id<MTLRenderCommandEncoder> metal_traced_render_encoder(MetalBackend &b, MTLRenderPassDescriptor *pass, const char *name);
id<MTLComputeCommandEncoder> metal_traced_compute_encoder(MetalBackend &b);
id<MTLBlitCommandEncoder> metal_traced_blit_encoder(MetalBackend &b);
id<MTLBlitCommandEncoder> metal_traced_upload_encoder(MetalBackend &b);
void metal_traced_shader_work(MetalPassTrace &trace, uint64_t shader);
void metal_traced_copy(MetalPassTrace &trace, id<MTLResource> destination);
void metal_traced_helper(MetalPassTrace &trace, const char *kernel, id<MTLTexture> source, id<MTLTexture> destination);
void metal_traced_upload(MetalPassTrace &trace);

inline id<MTLRenderCommandEncoder> metal_new_render_encoder(MetalBackend &b, MTLRenderPassDescriptor *pass, const char *name)
{
    return b.pass_trace == nullptr ? [b.command_buffer renderCommandEncoderWithDescriptor:pass]
                                   : metal_traced_render_encoder(b, pass, name);
}

inline id<MTLComputeCommandEncoder> metal_new_compute_encoder(MetalBackend &b)
{
    return b.pass_trace == nullptr ? [b.command_buffer computeCommandEncoder] : metal_traced_compute_encoder(b);
}

inline id<MTLBlitCommandEncoder> metal_new_blit_encoder(MetalBackend &b)
{
    return b.pass_trace == nullptr ? [b.command_buffer blitCommandEncoder] : metal_traced_blit_encoder(b);
}

inline id<MTLBlitCommandEncoder> metal_new_upload_encoder(MetalBackend &b)
{
    return b.pass_trace == nullptr ? [b.upload_command_buffer blitCommandEncoder] : metal_traced_upload_encoder(b);
}

inline void metal_note_shader_work(MetalBackend &b, uint64_t shader)
{
    if (b.pass_trace != nullptr)
        metal_traced_shader_work(*b.pass_trace, shader);
}

inline void metal_note_copy(MetalBackend &b, id<MTLResource> destination)
{
    if (b.pass_trace != nullptr)
        metal_traced_copy(*b.pass_trace, destination);
}

inline void metal_note_helper(MetalBackend &b, const char *kernel, id<MTLTexture> source, id<MTLTexture> destination)
{
    if (b.pass_trace != nullptr)
        metal_traced_helper(*b.pass_trace, kernel, source, destination);
}

inline void metal_note_upload(MetalBackend &b)
{
    if (b.pass_trace != nullptr)
        metal_traced_upload(*b.pass_trace);
}

#endif
