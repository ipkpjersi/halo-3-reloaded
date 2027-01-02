#include "metal_pass_trace.h"
#include <algorithm>
#include <memory>
#include <stdio.h>
#include <stdlib.h>

constexpr uint32_t k_passes_max = 512;
constexpr uint32_t k_stages_max = 2;
constexpr uint32_t k_samples_per_stage = 2;
constexpr uint32_t k_samples_per_pass = k_stages_max * k_samples_per_stage;
constexpr uint32_t k_default_period = 120;

struct MetalPassKind {
    const char *work;
    const char *shader;
    const char *stages[k_stages_max];
};

namespace {

constexpr MetalPassKind k_render = {"draws", "ps", {"vertex", "fragment"}};
constexpr MetalPassKind k_compute = {"dispatches", "cs", {"compute", nullptr}};
constexpr MetalPassKind k_blit = {"copies", nullptr, {"blit", nullptr}};

struct StageTime {
    bool is_sampled;
    double start_ms, end_ms;
    double share_ms;
};

struct PassTime {
    StageTime stages[k_stages_max];

    bool is_sampled() const { return stages[0].is_sampled || stages[1].is_sampled; }
    double share_ms() const { return stages[0].share_ms + stages[1].share_ms; }
    double stages_ms() const { return length_ms(stages[0]) + length_ms(stages[1]); }
    static double length_ms(const StageTime &stage) { return stage.end_ms - stage.start_ms; }
};

id<MTLCounterSet> timestamp_counters(id<MTLDevice> device)
{
    for (id<MTLCounterSet> counters in device.counterSets)
        if ([counters.name isEqualToString:MTLCommonCounterSetTimestamp])
            return counters;
    return nil;
}

}

uint32_t metal_pass_trace_period(const MetalBackend &b)
{
    const char *setting = getenv("HALO3_METAL_PASS_TRACE");
    const long asked = setting != nullptr ? strtol(setting, nullptr, 10) : 0;
    if (asked <= 0)
        return 0;
    if (![b.device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] || timestamp_counters(b.device) == nil) {
        metal_log(b, "metal: HALO3_METAL_PASS_TRACE: %s takes no timestamps at stage boundaries", b.device.name.UTF8String);
        return 0;
    }
    const uint32_t period = asked == 1 ? k_default_period : (uint32_t)asked;
    metal_log(b, "metal: HALO3_METAL_PASS_TRACE: one frame in %u is traced", period);
    return period;
}

MetalPassTrace *metal_pass_trace_begin(const MetalBackend &b, uint64_t serial, id<MTLCommandBuffer> previous_frame)
{
    if (b.pass_trace_period == 0 || serial % b.pass_trace_period != 0)
        return nullptr;
    MTLCounterSampleBufferDescriptor *descriptor = [MTLCounterSampleBufferDescriptor new];
    descriptor.counterSet = timestamp_counters(b.device);
    descriptor.storageMode = MTLStorageModeShared;
    descriptor.sampleCount = k_passes_max * k_samples_per_pass;
    NSError *error = nil;
    id<MTLCounterSampleBuffer> samples = [b.device newCounterSampleBufferWithDescriptor:descriptor error:&error];
    if (samples == nil) {
        metal_log_error(b, "the pass trace's counter buffer", error);
        return nullptr;
    }
    MetalPassTrace *trace = new MetalPassTrace{};
    trace->serial = serial;
    trace->samples = samples;
    trace->previous_frame = previous_frame;
    trace->spans.reserve(k_passes_max);
    [b.device sampleTimestamps:&trace->cpu_start gpuTimestamp:&trace->gpu_start];
    return trace;
}

namespace {

MetalPassSpan *add_span(MetalBackend &b, const MetalPassKind &kind, std::string name, bool is_upload)
{
    MetalPassTrace &trace = *b.pass_trace;
    if (trace.spans.size() == k_passes_max) {
        trace.omitted++;
        return nullptr;
    }
    const bool is_split = b.scene != nil;
    const uint32_t first_sample = (uint32_t)trace.spans.size() * k_samples_per_pass;
    trace.spans.push_back({&kind, std::move(name), first_sample, (is_split ? 2u : 0u) + (is_upload ? 0u : 1u)});
    return &trace.spans.back();
}

const char *format_name(MTLPixelFormat pixel)
{
    for (uint32_t format = 0; format < k_gpu_format_count; format++) {
        const MetalFormatInfo &info = metal_format_info(format);
        if (info.pixel == pixel && (info.flags & k_metal_format_exact) != 0)
            return gpu_format_name(format);
    }
    return "?";
}

const char *load_name(MTLLoadAction action)
{
    return action == MTLLoadActionLoad ? "load" : action == MTLLoadActionClear ? "clear" : "dont_care";
}

const char *store_name(MTLStoreAction action)
{
    return action == MTLStoreActionStore ? "store" : action == MTLStoreActionDontCare ? "dont_care" : "resolve";
}

std::string actions_of(MTLRenderPassAttachmentDescriptor *attachment)
{
    return std::string("[") + load_name(attachment.loadAction) + "/" + store_name(attachment.storeAction) + "]";
}

std::string attachment_text(MTLRenderPassAttachmentDescriptor *attachment)
{
    return attachment.texture == nil ? "" : std::string(" ") + format_name(attachment.texture.pixelFormat) + actions_of(attachment);
}

std::string size_text(NSUInteger width, NSUInteger height)
{
    return " " + std::to_string(width) + "x" + std::to_string(height);
}

std::string level_size_text(id<MTLTexture> texture, NSUInteger level)
{
    return size_text(std::max<NSUInteger>(texture.width >> level, 1), std::max<NSUInteger>(texture.height >> level, 1));
}

MTLRenderPassAttachmentDescriptor *first_attachment(MTLRenderPassDescriptor *pass)
{
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++)
        if (pass.colorAttachments[i].texture != nil)
            return pass.colorAttachments[i];
    return pass.depthAttachment.texture != nil ? pass.depthAttachment : pass.stencilAttachment;
}

std::string attachments_text(MTLRenderPassDescriptor *pass)
{
    MTLRenderPassAttachmentDescriptor *first = first_attachment(pass);
    std::string text = pass.renderTargetWidth != 0 ? size_text(pass.renderTargetWidth, pass.renderTargetHeight)
                                                   : level_size_text(first.texture, first.level);
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++)
        text += attachment_text(pass.colorAttachments[i]);
    text += attachment_text(pass.depthAttachment);
    const bool shares_depth_texture = pass.stencilAttachment.texture == pass.depthAttachment.texture;
    if (!shares_depth_texture)
        text += attachment_text(pass.stencilAttachment);
    else if (pass.stencilAttachment.texture != nil && actions_of(pass.stencilAttachment) != actions_of(pass.depthAttachment))
        text += " stencil" + actions_of(pass.stencilAttachment);
    return text + " x" + std::to_string(first.texture.sampleCount);
}

id<MTLBlitCommandEncoder> sampled_blit_encoder(id<MTLCommandBuffer> commands, const MetalPassTrace &trace,
                                               const MetalPassSpan *span)
{
    MTLBlitPassDescriptor *pass = [MTLBlitPassDescriptor blitPassDescriptor];
    if (span != nullptr) {
        MTLBlitPassSampleBufferAttachmentDescriptor *samples = pass.sampleBufferAttachments[0];
        samples.sampleBuffer = trace.samples;
        samples.startOfEncoderSampleIndex = span->first_sample;
        samples.endOfEncoderSampleIndex = span->first_sample + 1;
    }
    return [commands blitCommandEncoderWithDescriptor:pass];
}

}

id<MTLRenderCommandEncoder> metal_traced_render_encoder(MetalBackend &b, MTLRenderPassDescriptor *pass, const char *name)
{
    MetalPassTrace &trace = *b.pass_trace;
    const MetalPassSpan *span = trace.open = add_span(b, k_render, name + attachments_text(pass), false);
    MTLRenderPassSampleBufferAttachmentDescriptor *samples = pass.sampleBufferAttachments[0];
    if (span != nullptr) {
        samples.sampleBuffer = trace.samples;
        samples.startOfVertexSampleIndex = span->first_sample;
        samples.endOfVertexSampleIndex = span->first_sample + 1;
        samples.startOfFragmentSampleIndex = span->first_sample + 2;
        samples.endOfFragmentSampleIndex = span->first_sample + 3;
    }
    id<MTLRenderCommandEncoder> encoder = [b.command_buffer renderCommandEncoderWithDescriptor:pass];
    samples.sampleBuffer = nil;
    return encoder;
}

id<MTLComputeCommandEncoder> metal_traced_compute_encoder(MetalBackend &b)
{
    MetalPassTrace &trace = *b.pass_trace;
    const MetalPassSpan *span = trace.open = add_span(b, k_compute, "compute", false);
    MTLComputePassDescriptor *pass = [MTLComputePassDescriptor computePassDescriptor];
    if (span != nullptr) {
        MTLComputePassSampleBufferAttachmentDescriptor *samples = pass.sampleBufferAttachments[0];
        samples.sampleBuffer = trace.samples;
        samples.startOfEncoderSampleIndex = span->first_sample;
        samples.endOfEncoderSampleIndex = span->first_sample + 1;
    }
    return [b.command_buffer computeCommandEncoderWithDescriptor:pass];
}

id<MTLBlitCommandEncoder> metal_traced_blit_encoder(MetalBackend &b)
{
    MetalPassTrace &trace = *b.pass_trace;
    trace.open = add_span(b, k_blit, "copy", false);
    return sampled_blit_encoder(b.command_buffer, trace, trace.open);
}

id<MTLBlitCommandEncoder> metal_traced_upload_encoder(MetalBackend &b)
{
    MetalPassTrace &trace = *b.pass_trace;
    trace.uploads = add_span(b, k_blit, "uploads", true);
    return sampled_blit_encoder(b.upload_command_buffer, trace, trace.uploads);
}

void metal_traced_shader_work(MetalPassTrace &trace, uint64_t shader)
{
    if (trace.open == nullptr)
        return;
    trace.open->work++;
    if (shader != 0)
        trace.open->shader = shader;
}

void metal_traced_copy(MetalPassTrace &trace, id<MTLResource> destination)
{
    if (trace.open == nullptr)
        return;
    MetalPassSpan &span = *trace.open;
    span.work++;
    if (![destination conformsToProtocol:@protocol(MTLTexture)] || destination.allocatedSize <= span.largest_copy)
        return;
    id<MTLTexture> texture = (id<MTLTexture>)destination;
    span.largest_copy = destination.allocatedSize;
    span.name = "copy" + level_size_text(texture, 0) + " " + format_name(texture.pixelFormat);
}

void metal_traced_helper(MetalPassTrace &trace, const char *kernel, id<MTLTexture> source, id<MTLTexture> destination)
{
    if (trace.open == nullptr)
        return;
    trace.open->work++;
    trace.open->name += std::string(" ") + kernel + level_size_text(destination, 0) + " " +
                        format_name(source.pixelFormat) + " to " + format_name(destination.pixelFormat);
}

void metal_traced_upload(MetalPassTrace &trace)
{
    if (trace.uploads != nullptr)
        trace.uploads->work++;
}

namespace {

void order_as_submitted(std::vector<MetalPassSpan> &spans)
{
    std::stable_sort(spans.begin(), spans.end(), [](const MetalPassSpan &a, const MetalPassSpan &b) {
        return a.command_buffer < b.command_buffer;
    });
}

double ms_per_gpu_tick(const MetalBackend &b, const MetalPassTrace &trace)
{
    MTLTimestamp cpu_end = 0, gpu_end = 0;
    [b.device sampleTimestamps:&cpu_end gpuTimestamp:&gpu_end];
    if (gpu_end <= trace.gpu_start)
        return 0.0;
    return (double)(cpu_end - trace.cpu_start) / (double)(gpu_end - trace.gpu_start) * 1e-6;
}

bool is_time(MTLTimestamp stamp) { return stamp != 0 && stamp != MTLCounterErrorValue; }

StageTime stage_time(const MTLCounterResultTimestamp *samples, MTLTimestamp origin, double ms_per_tick)
{
    const MTLTimestamp start = samples[0].timestamp, end = samples[1].timestamp;
    if (!is_time(start) || !is_time(end) || end < start)
        return {};
    return {true, (double)(int64_t)(start - origin) * ms_per_tick, (double)(int64_t)(end - origin) * ms_per_tick, 0.0};
}

std::vector<PassTime> pass_times(const MetalBackend &b, const MetalPassTrace &trace)
{
    std::vector<PassTime> times(trace.spans.size());
    const NSUInteger count = trace.spans.size() * k_samples_per_pass;
    NSData *resolved = count != 0 ? [trace.samples resolveCounterRange:NSMakeRange(0, count)] : nil;
    if (resolved.length < count * sizeof(MTLCounterResultTimestamp))
        return times;
    const MTLCounterResultTimestamp *samples = (const MTLCounterResultTimestamp *)resolved.bytes;
    const double ms_per_tick = ms_per_gpu_tick(b, trace);
    if (ms_per_tick == 0.0)
        return times;
    for (size_t i = 0; i < times.size(); i++)
        for (uint32_t s = 0; s < k_stages_max && trace.spans[i].kind->stages[s] != nullptr; s++)
            times[i].stages[s] = stage_time(samples + trace.spans[i].first_sample + s * k_samples_per_stage,
                                            trace.gpu_start, ms_per_tick);
    return times;
}

std::vector<StageTime *> sampled_stages(std::vector<PassTime> &times)
{
    std::vector<StageTime *> stages;
    for (PassTime &pass : times)
        for (StageTime &stage : pass.stages)
            if (stage.is_sampled)
                stages.push_back(&stage);
    return stages;
}

void share_between_running(const std::vector<StageTime *> &stages, double from, double to)
{
    std::vector<StageTime *> running;
    for (StageTime *stage : stages)
        if (stage->start_ms <= from && stage->end_ms >= to)
            running.push_back(stage);
    for (StageTime *stage : running)
        stage->share_ms += (to - from) / (double)running.size();
}

void share_every_moment(std::vector<PassTime> &times)
{
    const std::vector<StageTime *> stages = sampled_stages(times);
    std::vector<double> moments;
    for (const StageTime *stage : stages) {
        moments.push_back(stage->start_ms);
        moments.push_back(stage->end_ms);
    }
    std::sort(moments.begin(), moments.end());
    for (size_t i = 1; i < moments.size(); i++)
        share_between_running(stages, moments[i - 1], moments[i]);
}

CFTimeInterval first_start(NSArray<id<MTLCommandBuffer>> *command_buffers)
{
    CFTimeInterval start = command_buffers.firstObject.GPUStartTime;
    for (id<MTLCommandBuffer> commands in command_buffers)
        start = std::min(start, commands.GPUStartTime);
    return start;
}

void log_command_buffers(const MetalBackend &b, const MetalPassTrace &trace, NSArray<id<MTLCommandBuffer>> *command_buffers)
{
    const CFTimeInterval start = first_start(command_buffers);
    for (id<MTLCommandBuffer> commands in command_buffers)
        metal_log(b, "gpass: frame %llu part %.3f .. %.3f ms: %s", (unsigned long long)trace.serial,
                  (commands.GPUStartTime - start) * 1e3, (commands.GPUEndTime - start) * 1e3, commands.label.UTF8String);
}

std::string work_text(const MetalPassSpan &span)
{
    std::string text = std::string(span.kind->work) + "=" + std::to_string(span.work);
    if (span.shader == 0)
        return text;
    char shader[32];
    snprintf(shader, sizeof(shader), " %s=%016llx", span.kind->shader, (unsigned long long)span.shader);
    return text + shader;
}

std::string stages_text(const MetalPassKind &kind, const PassTime &time)
{
    std::string text;
    for (uint32_t s = 0; s < k_stages_max && kind.stages[s] != nullptr; s++) {
        char stage[48] = "?";
        if (time.stages[s].is_sampled)
            snprintf(stage, sizeof(stage), "%.3f", PassTime::length_ms(time.stages[s]));
        text += std::string(" ") + kind.stages[s] + "=" + stage;
    }
    return text;
}

void log_passes(const MetalBackend &b, const MetalPassTrace &trace, const std::vector<PassTime> &times)
{
    for (size_t i = 0; i < times.size(); i++) {
        const MetalPassSpan &span = trace.spans[i];
        metal_log(b, "gpass:   #%02zu %s | %s | %.3f ms%s", i, span.name.c_str(), work_text(span).c_str(),
                  times[i].share_ms(), stages_text(*span.kind, times[i]).c_str());
    }
}

double shared_with_previous_frame_ms(const MetalPassTrace &trace, NSArray<id<MTLCommandBuffer>> *command_buffers)
{
    return std::max(0.0, (trace.previous_frame.GPUEndTime - first_start(command_buffers)) * 1e3);
}

}

void metal_pass_trace_finish(const MetalBackend &b, MetalPassTrace *trace, NSArray<id<MTLCommandBuffer>> *command_buffers,
                             double gpu_ms)
{
    const std::unique_ptr<MetalPassTrace> owner(trace);
    order_as_submitted(trace->spans);
    std::vector<PassTime> times = pass_times(b, *trace);
    share_every_moment(times);
    double total_ms = 0.0, stages_ms = 0.0;
    uint32_t unsampled = 0;
    for (const PassTime &time : times) {
        total_ms += time.share_ms();
        stages_ms += time.stages_ms();
        unsampled += time.is_sampled() ? 0u : 1u;
    }
    metal_log(b, "gpass: frame %llu passes=%zu omitted=%u unsampled=%u", (unsigned long long)trace->serial, times.size(),
              trace->omitted, unsampled);
    log_command_buffers(b, *trace, command_buffers);
    log_passes(b, *trace, times);
    metal_log(b, "gpass: frame %llu total=%.3f ms gpu=%.3f ms difference=%.3f ms overlap=%.3f ms previous_frame=%.3f ms",
              (unsigned long long)trace->serial, total_ms, gpu_ms, gpu_ms - total_ms, stages_ms - total_ms,
              shared_with_previous_frame_ms(*trace, command_buffers));
}
