#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <math.h>
#include <random>
#include <string>
#include <vector>

#include "../../sdk/d3d/metal_vertex_fetch.h"

namespace {

constexpr uint32_t k_vertices = 64, k_layouts_per_module = 8, k_stream_bytes = 8192;
constexpr uint32_t k_capture_index = 30, k_constant_bytes = 8192;
constexpr uint32_t k_ordinary_exponent_byte = 0x3c, k_sign_bit = 0x80;
constexpr uint32_t k_formats[] = {6, 7, 16, 17, 25, 26, 31, 32, 33, 34, 35, 36, 37, 38, 57};

struct Stage {
    id<MTLRenderPipelineState> pipeline;
    id<MTLArgumentEncoder> resources[2];
};

struct Scene {
    id<MTLBuffer> streams, constants, fetch;
    id<MTLTexture> textures[4];
    id<MTLSamplerState> sampler;
};

struct Totals {
    uint32_t modules = 0, unrecognized = 0, comparisons = 0, native_comparisons = 0, failures = 0;
};

id<MTLDevice> g_device;
id<MTLCommandQueue> g_queue;
MTLCompileOptions *g_options;
std::mt19937 g_random(20261224);

uint32_t random_below(uint32_t limit) { return g_random() % limit; }

uint32_t format_words(uint32_t format)
{
    switch (format) {
    case 26: case 32: case 34: case 37: return 2;
    case 57: return 3;
    case 35: case 38: return 4;
    default: return 1;
    }
}

NSString *replace(NSString *text, NSString *pattern, NSString *replacement)
{
    NSRegularExpression *expression =
        [NSRegularExpression regularExpressionWithPattern:pattern options:NSRegularExpressionAnchorsMatchLines error:nil];
    return [expression stringByReplacingMatchesInString:text options:0 range:NSMakeRange(0, text.length)
                                           withTemplate:replacement];
}

NSString *capturing_source(NSString *source, NSString *name)
{
    NSString *output = [name stringByAppendingString:@"_out"];
    NSRange head = [source rangeOfString:[NSString stringWithFormat:@"struct %@\n{", output]];
    NSRange tail = [source rangeOfString:@"\n};" options:0
                                   range:NSMakeRange(NSMaxRange(head), source.length - NSMaxRange(head))];
    NSRange body = NSMakeRange(head.location, tail.location - head.location);
    NSString *plain = replace([source substringWithRange:body], @" \\[\\[[^\\]]*\\]\\]", @"");
    NSString *text = [source stringByReplacingCharactersInRange:body withString:plain];
    NSString *signature = [NSString stringWithFormat:@"^vertex %@ %@\\(([^\\n]*)\\)$", output, name];
    NSRegularExpression *expression =
        [NSRegularExpression regularExpressionWithPattern:signature options:NSRegularExpressionAnchorsMatchLines error:nil];
    NSTextCheckingResult *match = [expression firstMatchInString:text options:0 range:NSMakeRange(0, text.length)];
    NSString *parameters = [text substringWithRange:[match rangeAtIndex:1]];
    NSMutableArray<NSString *> *arguments = [NSMutableArray array];
    for (NSString *parameter in [parameters componentsSeparatedByString:@", "]) {
        NSString *declaration = replace(parameter, @" \\[\\[.*$", @"");
        [arguments addObject:replace([declaration componentsSeparatedByString:@" "].lastObject, @"&", @"")];
    }
    NSString *inner = replace(parameters, @" \\[\\[[^\\]]*\\]\\]", @"");
    NSString *header = [NSString stringWithFormat:@"static %@ h3_inner(%@)", output, inner];
    text = [text stringByReplacingCharactersInRange:match.range withString:header];
    return [text stringByAppendingFormat:@"\nvertex void %@(%@, device %@* h3_capture [[buffer(%u)]])\n"
                                         @"{\n    h3_capture[gl_VertexIndex] = h3_inner(%@);\n}\n",
                                         name, parameters, output, k_capture_index,
                                         [arguments componentsJoinedByString:@", "]];
}

Stage make_stage(NSString *source, NSString *name, MTLFunctionConstantValues *constants, MTLVertexDescriptor *descriptor)
{
    Stage stage;
    NSError *error = nil;
    id<MTLLibrary> library = [g_device newLibraryWithSource:capturing_source(source, name) options:g_options error:&error];
    id<MTLFunction> function = constants != nil ? [library newFunctionWithName:name constantValues:constants error:&error]
                                                : [library newFunctionWithName:name];
    if (function == nil) {
        printf("FAIL %s: %s\n", name.UTF8String, error.localizedDescription.UTF8String);
        return stage;
    }
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = function;
    d.vertexDescriptor = descriptor;
    d.rasterizationEnabled = NO;
    stage.pipeline = [g_device newRenderPipelineStateWithDescriptor:d error:&error];
    if (stage.pipeline == nil)
        printf("FAIL %s: %s\n", name.UTF8String, error.localizedDescription.UTF8String);
    for (uint32_t set = 0; set < 2; set++)
        if ([source rangeOfString:[NSString stringWithFormat:@"spvDescriptorSet%u [[buffer(%u)]]", set, set]].location !=
            NSNotFound)
            stage.resources[set] = [function newArgumentEncoderWithBufferIndex:set];
    return stage;
}

id<MTLBuffer> resource_table(const Stage &stage, uint32_t set, NSString *source, const Scene &scene)
{
    id<MTLArgumentEncoder> encoder = stage.resources[set];
    if (encoder == nil)
        return nil;
    id<MTLBuffer> table = [g_device newBufferWithLength:encoder.encodedLength options:MTLResourceStorageModeShared];
    [encoder setArgumentBuffer:table offset:0];
    NSRange start = [source rangeOfString:[NSString stringWithFormat:@"struct spvDescriptorSetBuffer%u\n", set]];
    NSRange end = [source rangeOfString:@"\n};" options:0 range:NSMakeRange(start.location, source.length - start.location)];
    NSString *body = [source substringWithRange:NSMakeRange(start.location, end.location - start.location)];
    NSRegularExpression *member =
        [NSRegularExpression regularExpressionWithPattern:@"^    (.*) \\w+ \\[\\[id\\((\\d+)\\)\\]\\];$"
                                                  options:NSRegularExpressionAnchorsMatchLines error:nil];
    for (NSTextCheckingResult *match in [member matchesInString:body options:0 range:NSMakeRange(0, body.length)]) {
        NSString *type = [body substringWithRange:[match rangeAtIndex:1]];
        const NSUInteger index = (NSUInteger)[body substringWithRange:[match rangeAtIndex:2]].integerValue;
        if ([type hasPrefix:@"sampler"])
            [encoder setSamplerState:scene.sampler atIndex:index];
        else if ([type hasPrefix:@"texture3d"])
            [encoder setTexture:scene.textures[1] atIndex:index];
        else if ([type hasPrefix:@"texturecube"])
            [encoder setTexture:scene.textures[2] atIndex:index];
        else if ([type hasPrefix:@"texture2d_array"])
            [encoder setTexture:scene.textures[3] atIndex:index];
        else if ([type hasPrefix:@"texture"])
            [encoder setTexture:scene.textures[0] atIndex:index];
        else
            [encoder setBuffer:[type containsString:@"XeVertexFetch"] ? scene.fetch : scene.constants
                        offset:[type containsString:@"XeSystem"] ? k_constant_bytes : 0 atIndex:index];
    }
    return table;
}

std::vector<uint32_t> run(const Stage &stage, NSString *source, const Scene &scene, const MetalVertexLayout *layout,
                          uint32_t first_vertex)
{
    id<MTLBuffer> capture = [g_device newBufferWithLength:(first_vertex + k_vertices) * 1024
                                                  options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> commands = [g_queue commandBuffer];
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.renderTargetWidth = pass.renderTargetHeight = 16;
    pass.defaultRasterSampleCount = 1;
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    [encoder setRenderPipelineState:stage.pipeline];
    for (uint32_t set = 0; set < 2; set++)
        if (id<MTLBuffer> table = resource_table(stage, set, source, scene))
            [encoder setVertexBuffer:table offset:0 atIndex:set];
    [encoder useResource:scene.constants usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
    [encoder useResource:scene.fetch usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
    [encoder useResource:scene.streams usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
    for (id<MTLTexture> texture : scene.textures)
        [encoder useResource:texture usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
    if (layout != nullptr && layout->native != 0)
        for (uint32_t s = 0; s < k_metal_vertex_streams; s++)
            [encoder setVertexBuffer:scene.streams offset:s * k_stream_bytes atIndex:k_metal_vertex_buffer_base + s];
    [encoder setVertexBuffer:capture offset:0 atIndex:k_capture_index];
    [encoder drawPrimitives:MTLPrimitiveTypePoint vertexStart:first_vertex vertexCount:k_vertices];
    [encoder endEncoding];
    [commands commit];
    [commands waitUntilCompleted];
    if (commands.error != nil) {
        printf("FAIL command buffer: %s\n", commands.error.localizedDescription.UTF8String);
        return {};
    }
    const uint32_t *words = (const uint32_t *)capture.contents;
    return std::vector<uint32_t>(words, words + capture.length / 4);
}

uint32_t comparable(uint32_t bits)
{
    const uint32_t magnitude = bits & 0x7fffffffu;
    if (magnitude > 0x7f800000u)
        return 0x7fc00000u;
    return magnitude < 0x00800000u ? bits & 0x80000000u : bits;
}

size_t first_difference(const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    for (size_t i = 0; i < a.size(); i++)
        if (comparable(a[i]) != comparable(b[i]))
            return i;
    return a.size();
}

bool has_output(const std::vector<uint32_t> &words)
{
    for (uint32_t word : words)
        if (word != 0)
            return true;
    return false;
}

id<MTLTexture> make_texture(MTLTextureType type)
{
    MTLTextureDescriptor *d = [MTLTextureDescriptor new];
    d.textureType = type;
    d.pixelFormat = MTLPixelFormatRGBA32Float;
    d.width = d.height = 4;
    d.depth = type == MTLTextureType3D ? 4 : 1;
    d.storageMode = MTLStorageModeShared;
    id<MTLTexture> texture = [g_device newTextureWithDescriptor:d];
    float texels[4 * 4 * 4];
    for (float &texel : texels)
        texel = (float)random_below(1000) / 500.0f;
    const uint32_t slices = type == MTLTextureTypeCube ? 6 : 1;
    for (uint32_t slice = 0; slice < slices; slice++)
        for (uint32_t z = 0; z < d.depth; z++)
            [texture replaceRegion:MTLRegionMake3D(0, 0, z, 4, 4, 1) mipmapLevel:0 slice:slice withBytes:texels
                       bytesPerRow:64 bytesPerImage:256];
    return texture;
}

void randomize_constants(Scene &scene)
{
    float *values = (float *)scene.constants.contents;
    for (uint32_t i = 0; i < k_constant_bytes / 4; i++)
        values[i] = (float)random_below(4000) / 1000.0f - 2.0f;
    uint8_t *system = (uint8_t *)scene.constants.contents + k_constant_bytes;
    memset(system, 0, k_constant_bytes);
    for (uint32_t i = 0; i < 12; i++)
        ((float *)system)[i] = 1.0f;
}

void randomize_streams(Scene &scene, bool ordinary_floats)
{
    uint8_t *bytes = (uint8_t *)scene.streams.contents;
    for (uint32_t i = 0; i < scene.streams.length; i++)
        bytes[i] = (uint8_t)(ordinary_floats ? k_ordinary_exponent_byte + g_random() % 8 + g_random() % 2 * k_sign_bit
                                             : g_random());
}

void randomize_fetch(Scene &scene, uint32_t elements, uint32_t fixed_format, uint32_t last_vertices)
{
    xe_vertex_fetch &fetch = *(xe_vertex_fetch *)scene.fetch.contents;
    memset(&fetch, 0, sizeof(fetch));
    for (uint32_t s = 0; s < k_metal_vertex_streams; s++) {
        const uint64_t address = scene.streams.gpuAddress + s * k_stream_bytes;
        const uint32_t stride = 4u * (4u + random_below(10));
        fetch.stream[s].address_lo = (uint32_t)address;
        fetch.stream[s].address_hi = (uint32_t)(address >> 32);
        fetch.stream[s].size_bytes = last_vertices != 0 ? last_vertices * stride : k_stream_bytes;
        fetch.stream[s].stride_endian = stride | random_below(4) << 16;
    }
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++) {
        if ((elements & (1u << k)) == 0)
            continue;
        const uint32_t format = fixed_format != 0 ? fixed_format : k_formats[random_below(std::size(k_formats))];
        const uint32_t stream = random_below(k_metal_vertex_streams);
        const uint32_t stride_words = (fetch.stream[stream].stride_endian & 0xffffu) / 4;
        xe_vertex_element &e = fetch.element[k];
        e.stream = stream;
        e.offset_bytes = 4u * random_below(stride_words - format_words(format) + 1u);
        e.format = random_below(16) == 0 ? 0u : format;
        const uint32_t swizzle = random_below(6) | random_below(6) << 3 | random_below(6) << 6 | random_below(6) << 9;
        e.flags = random_below(8) | (random_below(2) ? XE_VF_HAS_SWIZZLE | swizzle << XE_VF_SWIZZLE_SHIFT : 0u) |
                  (uint32_t)(uint8_t)(int8_t)((int)random_below(7) - 3) << 8;
        xe_vertex_unpack_fill(e.format, e.flags, &fetch.unpack[k], fetch.denominator[k]);
    }
}

void compare(Totals &totals, NSString *name, const char *path, const std::vector<uint32_t> &expected, const Stage &stage,
             NSString *source, const Scene &scene, const MetalVertexLayout &layout, uint32_t first_vertex)
{
    totals.comparisons++;
    const std::vector<uint32_t> actual =
        stage.pipeline != nil ? run(stage, source, scene, &layout, first_vertex) : std::vector<uint32_t>();
    if (expected.empty() || actual.empty()) {
        totals.failures++;
        printf("FAIL %s: %s was not drawn\n", name.UTF8String, path);
        return;
    }
    const size_t at = first_difference(expected, actual);
    if (at == expected.size())
        return;
    totals.failures++;
    printf("FAIL %s: %s word %zu is %08x, the generic fetch gives %08x\n", name.UTF8String, path, at, actual[at],
           expected[at]);
}

void test_module(Totals &totals, NSString *file, Scene &scene)
{
    NSString *source = [NSString stringWithContentsOfFile:file encoding:NSUTF8StringEncoding error:nil];
    NSString *name = file.lastPathComponent.stringByDeletingPathExtension;
    if ([source rangeOfString:@"\nvertex "].location == NSNotFound ||
        [source rangeOfString:@"XeVertexFetch* "].location == NSNotFound)
        return;
    totals.modules++;
    const MetalFixedVertexSource fixed = metal_fixed_vertex_source(source, name);
    if (fixed.source == nil) {
        totals.unrecognized++;
        printf("FAIL %s: not recognized\n", name.UTF8String);
        return;
    }
    const Stage generic = make_stage(source, name, nil, nil);
    if (generic.pipeline == nil) {
        totals.failures++;
        return;
    }
    const xe_vertex_fetch &fetch = *(const xe_vertex_fetch *)scene.fetch.contents;
    for (uint32_t i = 0; i < k_layouts_per_module; i++) {
        const bool truncated = i % 4 == 3;
        randomize_constants(scene);
        randomize_streams(scene, i % 2 == 0);
        randomize_fetch(scene, fixed.elements, 0, truncated ? k_vertices / 2 : 0);
        const uint32_t first_vertex = random_below(20);
        const std::vector<uint32_t> expected = run(generic, source, scene, nullptr, first_vertex);
        if (!has_output(expected))
            printf("note %s: the generic output is all zeros\n", name.UTF8String);
        MetalVertexLayout layout = metal_vertex_layout(fetch, fixed.elements);
        const Stage bounded = make_stage(fixed.source, name, metal_vertex_layout_constants(layout),
                                         metal_vertex_descriptor(layout));
        compare(totals, name, "fixed", expected, bounded, fixed.source, scene, layout, first_vertex);
        layout.native = metal_native_elements(layout, fetch, fixed.native_elements, first_vertex + k_vertices);
        if (truncated && layout.native != 0) {
            totals.failures++;
            printf("FAIL %s: native fetch past the end of a stream\n", name.UTF8String);
        }
        if (layout.native == 0)
            continue;
        const Stage native = make_stage(fixed.source, name, metal_vertex_layout_constants(layout),
                                        metal_vertex_descriptor(layout));
        compare(totals, name, "native", expected, native, fixed.source, scene, layout, first_vertex);
        totals.native_comparisons++;
    }
}

void test_unrecognized_source(Totals &totals)
{
    NSString *text = @"struct h3_module_1_out\n{\n};\nvertex h3_module_1_out h3_module_1(uint gl_VertexIndex "
                     @"[[vertex_id]])\n{\n    return {};\n}\n";
    if (metal_fixed_vertex_source(text, @"h3_module_1").source == nil)
        return;
    totals.failures++;
    printf("FAIL a shader without vertex fetches was transformed\n");
}

Scene make_scene()
{
    Scene scene;
    scene.streams = [g_device newBufferWithLength:k_metal_vertex_streams * k_stream_bytes
                                          options:MTLResourceStorageModeShared];
    scene.constants = [g_device newBufferWithLength:2 * k_constant_bytes options:MTLResourceStorageModeShared];
    scene.fetch = [g_device newBufferWithLength:sizeof(xe_vertex_fetch) options:MTLResourceStorageModeShared];
    const MTLTextureType types[] = {MTLTextureType2D, MTLTextureType3D, MTLTextureTypeCube, MTLTextureType2DArray};
    for (uint32_t i = 0; i < 4; i++)
        scene.textures[i] = make_texture(types[i]);
    MTLSamplerDescriptor *sampler = [MTLSamplerDescriptor new];
    sampler.supportArgumentBuffers = YES;
    scene.sampler = [g_device newSamplerStateWithDescriptor:sampler];
    return scene;
}

void expect(Totals &totals, bool holds, const char *rule)
{
    if (holds)
        return;
    printf("FAIL %s\n", rule);
    totals.failures++;
}

void test_missing_source(Totals &totals)
{
    const MetalFixedVertexSource fixed = metal_fixed_vertex_source(nil, @"h3_module_missing");
    expect(totals, fixed.source == nil && fixed.elements == 0, "a module without source stays generic");
}

MetalFixedVertexSource rewrite_with_element_index(NSString *index)
{
    NSString *text = [NSString
        stringWithFormat:@"struct h3_module_1_out\n{\n};\nstruct spvDescriptorSetBuffer0\n{\n"
                         @"    constant XeVertexFetch* m_54 [[id(5)]];\n};\n"
                         @"vertex h3_module_1_out h3_module_1(uint gl_VertexIndex [[vertex_id]])\n{\n"
                         @"    uint _9 = (*spvDescriptorSet0.m_54).element[%@].x & 15u;\n    return {};\n}\n", index];
    return metal_fixed_vertex_source(text, @"h3_module_1");
}

void test_element_index(Totals &totals)
{
    expect(totals, rewrite_with_element_index(@"_7 + 0u").source == nil, "a computed element index stays generic");
    expect(totals, rewrite_with_element_index(@"32u").source == nil, "an element past the last one stays generic");
}

uint32_t vertex_end_of(const std::vector<uint32_t> &indices, int32_t vertex_offset, bool is_strip)
{
    return metal_vertex_end(metal_index_range(indices.data(), (uint32_t)indices.size()), vertex_offset, is_strip);
}

void test_vertex_end(Totals &totals)
{
    const uint32_t restart = 0xffffffffu;
    expect(totals, vertex_end_of({4, 9, 7}, 0, false) == 10, "the end is one past the highest index");
    expect(totals, vertex_end_of({4, 9, 7}, 20, false) == 30, "the vertex offset moves the end");
    expect(totals, vertex_end_of({4, 9, 7}, -4, false) == 6, "a negative offset that stays in the stream is proven");
    expect(totals, vertex_end_of({4, 9, 7}, -5, false) == 0, "vertices before the stream are not proven");
    expect(totals, vertex_end_of({4, restart, 7}, 0, true) == 8, "a strip skips the restart index");
    expect(totals, vertex_end_of({4, restart, 7}, 0, false) == 0, "a restart index in a list is not proven");
    expect(totals, vertex_end_of({restart, restart}, 0, true) == 0, "only restart indices are not proven");
    expect(totals, vertex_end_of({0xfffffffeu}, 10, false) == 0, "an end past 32 bits is not proven");
}

} // namespace

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 4) {
            printf("usage: vertex_fetch_test <directory of .metal modules> <shard> <shards>\n");
            return 2;
        }
        const NSUInteger shard = (NSUInteger)atoi(argv[2]), shards = (NSUInteger)atoi(argv[3]);
        g_device = MTLCreateSystemDefaultDevice();
        g_queue = [g_device newCommandQueue];
        g_options = [MTLCompileOptions new];
        g_options.languageVersion = MTLLanguageVersion3_0;
        g_options.mathMode = MTLMathModeSafe;
        g_options.preserveInvariance = YES;
        Scene scene = make_scene();
        Totals totals;
        test_unrecognized_source(totals);
        test_missing_source(totals);
        test_element_index(totals);
        test_vertex_end(totals);
        NSString *directory = @(argv[1]);
        NSArray<NSString *> *files = [[NSFileManager.defaultManager contentsOfDirectoryAtPath:directory error:nil]
            sortedArrayUsingSelector:@selector(compare:)];
        for (NSUInteger i = shard; i < files.count; i += shards)
            if ([files[i].pathExtension isEqualToString:@"metal"])
                @autoreleasepool {
                    test_module(totals, [directory stringByAppendingPathComponent:files[i]], scene);
                }
        printf("%u vertex modules, %u unrecognized, %u comparisons (%u native), %u failures\n", totals.modules,
               totals.unrecognized, totals.comparisons, totals.native_comparisons, totals.failures);
        return totals.modules != 0 && totals.unrecognized == 0 && totals.failures == 0 ? 0 : 1;
    }
}
