// port/sdk/d3d: the native Metal backend's shader modules and pipelines (metal_internal.h): the Xenos shader
// library provider (metal_shader_function: MSL source archive, prebuilt metallib, MSL source directory), the
// universal Xenos layout, render / compute pipeline states from s_gpu_graphics_state (cached by what Metal bakes into
// them), the argument buffer layout of every function (metal_bind.h) and an MTLBinaryArchive pipeline cache.
//
// Performance: Metal prewarms recorded keys and portable menu pipelines. Unseen keys build on demand. A render pipeline
// state is shared by every s_gpu_graphics_state that differs only in what an encoder sets (depth / stencil / cull /
// bias / stencil reference / blend constants).
//   - No compile on the draw thread: MSL libraries, function specializations and render pipeline states are built by
//     a small worker pool. graphics_pipeline_create_stages waits for a pipeline at most HALO3_METAL_PIPELINE_WAIT_MS
//     (default 2) per frame in total; past that it returns a pipeline whose render state is nil (metal_commands.mm
//     skips its draws) and fills it in when the worker is done (layouts first, then the state, after a release
//     fence). HALO3_METAL_ASYNC_PIPELINES=0 waits for every pipeline (the draw thread then compiles itself).
//     Compute pipelines (memexport: a skipped dispatch would lose memory) are always waited for.
//   - Every pipeline made is appended to a key list (pipelines-v5-<math>/metal3-pipeline-keys.bin: the PsoKey, i.e. the
//     module hashes, the alpha-test specialization and the attachment / blend state). At the next start the workers
//     rebuild every listed pipeline in the background (HALO3_METAL_KEY_PREWARM=0 turns it off), so the draws find
//     them made; the archive's compute kernels (never deferred) and vertex libraries are prewarmed with them.
//     HALO3_METAL_PIPELINE_THREADS: worker count (default 3).
//   - The system's Metal shader cache is per executable, so the first run of a game binary on an OS build compiles
//     every archive module once at background QoS (one at a time, results dropped; marker
//     <caches>/Halo3/metal3-shader-cache-<uuid>-<os>-<math>-<n>.warm; HALO3_METAL_WARM_CACHE=0 turns it off).
//   - New pipelines are added to binary archives on a background queue so the next run finds their GPU code
//     without compiling. Each math mode has separate archives for regular pipelines and pipelines
//     without a color-writing fragment stage (Metal may fail to pack those: "expecting 'fragment' stage"). A failed
//     serialization drops only the additions that cannot be packed (each checked alone), never the whole archive.
//     HALO3_METAL_BINARY_ARCHIVE=0 turns the archives off; HALO3_METAL_CACHE_DIR replaces <caches>/Halo3.
//   - HALO3_METAL_MATH: safe (default: IEEE, as the SPIR-V), relaxed or fast (MTLCompileOptions math mode).
//     HALO3_METAL_SHADER_SALT=<text> prepends a comment to every MSL source (a cold system shader cache without
//     deleting it: measurements only).
#import <Metal/Metal.h>
#import <Foundation/Foundation.h>
#include "metal_bind.h"
#include "metal_cache_file.h"
#include "../../shaders/shader_pack.h"
#include "../../shaders/metal_archive.h"
#include <dispatch/dispatch.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <sys/sysctl.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <unistd.h>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#pragma clang diagnostic ignored "-Wunguarded-availability"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace {

struct PsoKey {
    uint64_t vertex, fragment;          // module hashes (fragment 0: none)
    uint64_t layout;
    uint32_t variant, alpha_test;       // vertex variant mask (+ bit 31: point size), fragment specialization
    uint32_t topology_class;
    uint32_t color_formats[GPU_MAX_COLOR_ATTACHMENTS];
    uint32_t blend[GPU_MAX_COLOR_ATTACHMENTS][8];
    uint32_t depth_format, stencil_format;
    uint32_t alpha_to_coverage;
    uint32_t pad;
};
struct PsoKeyHash {
    size_t operator()(const PsoKey &k) const { return gpu_hash_bytes(2166136261u, &k, sizeof(k)); }
};
struct PsoKeyEqual {
    bool operator()(const PsoKey &a, const PsoKey &b) const { return memcmp(&a, &b, sizeof(a)) == 0; }
};
// A compute pipeline's key: the kernel's hash in `vertex`, this topology class (no render key has it).
constexpr uint32_t k_compute_key = ~0u;
// A module load alone (the library compiled into the system shader cache ahead of its pipelines): this class.
constexpr uint32_t k_module_key = ~0u - 1;

enum class VertexFetch { generic, fixed, native };

struct FixedLookup {
    const PsoJob *generic = nullptr, *fixed = nullptr;
    uint32_t generation = 0, vertex_end = 0, native = 0, native_streams = 0;
};
constexpr uint32_t k_fixed_lookups = 1024;

// One pipeline being or having been built by the workers (render or compute), shared by every request of its key.
enum : uint32_t { k_job_queued, k_job_running, k_job_ready, k_job_failed };

} // namespace

struct PsoJob {
    PsoKey key = {};                    // variant 0: the worker derives it from the modules' interfaces
    MetalShaderModule *vs = nullptr, *ps = nullptr; // vs: the kernel of a compute job
    std::atomic<uint32_t> state{k_job_queued};
    uint32_t urgent = 0;                // a draw asked for it (queued ahead of the prewarm)
    uint32_t from_list = 0;             // its key came from the key list (not appended again)
    id<MTLRenderPipelineState> render;  // set before state becomes k_job_ready
    id<MTLComputePipelineState> compute;
    dispatch_group_t done = dispatch_group_create(); // entered while not ready / failed
    std::vector<struct MetalPipeline *> waiters;     // pipelines returned without their state (lock)
    uint64_t queued_ns = 0;
    const MetalVertexLayout *layout = nullptr;
};

namespace {

// A binary archive file: `lookup` (read by pipeline creation), `record` (written on the archive queue).
struct ArchiveFile {
    const char *name = nullptr;
    NSURL *url;
    id<MTLBinaryArchive> lookup, record;
    NSMutableArray *added;              // the descriptors added this run (re-added when the record is rebuilt, including hits)
    uint32_t recorded = 0, serialized = 0, dropped = 0, rebuilt = 0;
};

} // namespace

struct MetalPipelineState {
    os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
    MTLCompileOptions *options;
    // settings (read once)
    uint32_t async = 1;                 // HALO3_METAL_ASYNC_PIPELINES
    uint64_t wait_budget_ns = 2000000;  // HALO3_METAL_PIPELINE_WAIT_MS: per frame
    uint32_t key_prewarm = 1;           // HALO3_METAL_KEY_PREWARM
    VertexFetch vertex_fetch = VertexFetch::native;
    std::unordered_map<uint64_t, MetalVertexLayout> vertex_layouts;
    FixedLookup fixed_lookups[k_fixed_lookups];
    NSURL *vertex_layouts_url;
    std::unordered_set<uint64_t> vertex_layouts_listed;
    NSString *salt;                     // HALO3_METAL_SHADER_SALT: "// ...\n" prepended to every MSL source
    // the frame's waits (draw thread)
    uint64_t budget_serial = 0, budget_used_ns = 0;
    // modules: once per module (library, specialization, interface), state 1 loaded / 2 failed
    struct ModuleLoad {
        std::once_flag once;
        std::atomic<uint32_t> state{0};
    };
    std::unordered_map<uint64_t, ModuleLoad *> loads; // by module hash (lock)
    // pipeline jobs and the workers (lock)
    std::unordered_map<PsoKey, PsoJob *, PsoKeyHash, PsoKeyEqual> jobs;
    std::unordered_map<const struct MetalPipeline *, PsoJob *> pending; // pipelines waiting for their job
    std::deque<PsoJob *> urgent_queue, prewarm_queue, library_queue;
    uint32_t workers = 0, worker_limit = 3;
    uint32_t demand_outstanding = 0;    // urgent jobs not yet finished
    uint64_t demand_started_ns = 0;     // when demand_outstanding last left 0
    // counters (lock)
    uint32_t built = 0, failed = 0, deferred = 0, waited = 0, prewarm_queued = 0, prewarm_built = 0, prewarm_finished = 0;
    uint64_t prewarm_started_ns = 0;
    uint64_t waited_ns = 0, max_wait_ns = 0, deferred_drawn_ns = 0;
    uint32_t prewarm_reported = 0;
    // key list (appended on `queue`)
    NSURL *keys_url;
    FILE *keys_file = nullptr;
    const char *archive_math = "safe";
    std::unordered_set<PsoKey, PsoKeyHash, PsoKeyEqual> keys_listed; // queue only
    // shader sources: the H3MS archive (mapped) and the source directories
    uint32_t sources_searched = 0;
    NSData *archive;
    const uint8_t *archive_entries = nullptr;
    uint32_t archive_count = 0;
    uint32_t archive_blob = 0;
    NSArray<NSString *> *source_dirs;
    // prebuilt libraries: HALO3_METAL_LIBRARY first (explicit), then the others after the source archive
    uint32_t libraries_searched = 0;
    id<MTLLibrary> explicit_library;
    NSMutableDictionary<NSString *, id<MTLLibrary>> *compiled;
    NSSet<NSString *> *explicit_names;
    NSMutableArray<id<MTLLibrary>> *libraries;
    NSMutableArray<NSSet<NSString *> *> *library_names;
    std::unordered_map<uint64_t, id<MTLLibrary>> source_libraries; // hash -> library compiled from its source
    // modules
    std::unordered_map<uint64_t, MetalShaderModule *> modules;
    const s_shader_pack *pack = nullptr;          // the pack pack_modules indexes
    std::vector<MetalShaderModule *> pack_modules;
    MTLFunctionConstantValues *alpha_off, *alpha_on;
    // binary archives: [0] color-writing pipelines and compute, [1] the others; `lookups` is what descriptors name
    ArchiveFile archives[2];
    NSArray<id<MTLBinaryArchive>> *lookups;
    dispatch_queue_t queue;             // the archives' and the key list's serial queue
    // reports
    uint32_t prewarm_started = 0;
    std::atomic<uint32_t> prewarm_cancel{0};      // metal_pipeline_shutdown stops the prewarm
    dispatch_group_t prewarm_group = dispatch_group_create();
    uint32_t reported_v2 = 0, reported_stages = 0, reported_memory = 0;
};

namespace {

MetalPipelineState &pstate(MetalBackend &b)
{
    if (b.pipeline_state == nullptr) {
        MetalPipelineState *s = new MetalPipelineState{};
        s->options = [MTLCompileOptions new];
        s->options.languageVersion = MTLLanguageVersion3_0;
        s->options.preserveInvariance = YES; // [[position, invariant]]
        // HALO3_METAL_MATH: safe (default) keeps IEEE results, as the SPIR-V (no fast-math reassociation); keep the
        // launcher's shader cache warm-up (launcher_macos.m WarmCompileOptions) identical
        const char *math = getenv("HALO3_METAL_MATH");
        if (math != nullptr && strcmp(math, "fast") == 0) {
            s->options.fastMathEnabled = YES;
            s->archive_math = "fast";
        } else if (math != nullptr && strcmp(math, "relaxed") == 0 &&
                   [s->options respondsToSelector:@selector(setMathMode:)]) {
            s->options.mathMode = MTLMathModeRelaxed;
            s->archive_math = "relaxed";
        } else {
            s->options.fastMathEnabled = NO;
        }
        const char *async = getenv("HALO3_METAL_ASYNC_PIPELINES");
        s->async = async != nullptr && strcmp(async, "0") == 0 ? 0u : 1u;
        if (const char *wait = getenv("HALO3_METAL_PIPELINE_WAIT_MS"))
            s->wait_budget_ns = (uint64_t)(strtod(wait, nullptr) * 1e6);
        const char *keys = getenv("HALO3_METAL_KEY_PREWARM");
        s->key_prewarm = keys != nullptr && strcmp(keys, "0") == 0 ? 0u : 1u;
        if (const char *fetch = getenv("HALO3_METAL_VERTEX_FETCH"))
            s->vertex_fetch = strcmp(fetch, "generic") == 0 ? VertexFetch::generic
                              : strcmp(fetch, "fixed") == 0 ? VertexFetch::fixed : VertexFetch::native;
        if (const char *salt = getenv("HALO3_METAL_SHADER_SALT"))
            if (salt[0] != '\0')
                s->salt = [NSString stringWithFormat:@"// h3 salt %s\n", salt];
        if (const char *threads = getenv("HALO3_METAL_PIPELINE_THREADS"))
            s->worker_limit = (uint32_t)strtoul(threads, nullptr, 10);
        if (s->worker_limit == 0 || s->worker_limit > 16)
            s->worker_limit = 3;
        s->libraries = [NSMutableArray array];
        s->library_names = [NSMutableArray array];
        bool off = false, on = true;
        s->alpha_off = [MTLFunctionConstantValues new];
        [s->alpha_off setConstantValue:&off type:MTLDataTypeBool atIndex:0];
        s->alpha_on = [MTLFunctionConstantValues new];
        [s->alpha_on setConstantValue:&on type:MTLDataTypeBool atIndex:0];
        b.pipeline_state = s;
    }
    return *b.pipeline_state;
}

NSString *data_dir()
{
    if (const char *data = getenv("HALO3_DATA"))
        if (data[0] != '\0')
            return [NSString stringWithUTF8String:data];
    return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Halo3"];
}

NSString *env_path(const char *name)
{
    const char *value = getenv(name);
    return value != nullptr && value[0] != '\0' ? [NSString stringWithUTF8String:value] : nil;
}

NSString *function_name(uint64_t hash)
{
    return [NSString stringWithFormat:@"h3_module_%016llx", (unsigned long long)hash];
}

uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

// Maps the H3MS archive and lists the source directories (once). Caller holds the lock.
void find_sources(MetalBackend &b, MetalPipelineState &s)
{
    if (s.sources_searched)
        return;
    s.sources_searched = 1;
    NSString *data = data_dir();
    NSMutableArray<NSString *> *archives = [NSMutableArray array];
    if (NSString *env = env_path("HALO3_METAL_MSL_ARCHIVE"))
        [archives addObject:env];
    [archives addObject:[data stringByAppendingPathComponent:@"shaders/halo3_xenos.msl.pack"]];
    for (NSString *path in archives) {
        NSData *file = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
        if (file == nil)
            continue;
        const uint8_t *p = (const uint8_t *)file.bytes;
        const size_t size = file.length;
        if (size < k_msl_header || rd32(p) != k_msl_magic || rd32(p + 4) != k_msl_version ||
            rd32(p + 20) != k_msl_entry || rd32(p + 28) != XE_ABI_VERSION) {
            metal_log(b, "metal: %s is not an H3MS v1 ABI %u archive", path.UTF8String, XE_ABI_VERSION);
            continue;
        }
        const uint32_t count = rd32(p + 12), entries = rd32(p + 16), blob = rd32(p + 24);
        if ((uint64_t)entries + (uint64_t)count * k_msl_entry > blob || blob > size) {
            metal_log(b, "metal: %s has an invalid entry table", path.UTF8String);
            continue;
        }
        s.archive = file;
        s.archive_entries = p + entries;
        s.archive_count = count;
        s.archive_blob = blob;
        metal_log(b, "metal: Xenos MSL sources: %s (%u modules)", path.UTF8String, count);
        break;
    }
    NSMutableArray<NSString *> *dirs = [NSMutableArray array];
    if (NSString *env = env_path("HALO3_METAL_MSL_DIR"))
        [dirs addObject:env];
    [dirs addObject:[data stringByAppendingPathComponent:@"shaders/msl"]];
    [dirs addObject:[data stringByAppendingPathComponent:@"shaders/msl-cache/msl1"]];
    NSMutableArray<NSString *> *found = [NSMutableArray array];
    BOOL directory = NO;
    for (NSString *dir in dirs)
        if ([NSFileManager.defaultManager fileExistsAtPath:dir isDirectory:&directory] && directory)
            [found addObject:dir];
    s.source_dirs = found;
}

// The archive entry of `hash`, NULL when absent. Caller holds the lock (or the sources are found already).
const uint8_t *archive_entry(MetalPipelineState &s, uint64_t hash)
{
    if (s.archive_count == 0)
        return nullptr;
    uint32_t lo = 0, hi = s.archive_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const uint64_t key = rd64(s.archive_entries + (size_t)mid * k_msl_entry);
        if (key < hash)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo >= s.archive_count)
        return nullptr;
    const uint8_t *e = s.archive_entries + (size_t)lo * k_msl_entry;
    return rd64(e) == hash ? e : nullptr;
}

// The MSL text the compiler sees (HALO3_METAL_SHADER_SALT first).
NSString *compile_source(MetalPipelineState &s, NSString *source)
{
    return s.salt != nil && source != nil ? [s.salt stringByAppendingString:source] : source;
}

NSString *archive_source(MetalBackend &b, MetalPipelineState &s, uint64_t hash)
{
    if (s.archive_count == 0)
        return nil;
    uint32_t lo = 0, hi = s.archive_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        const uint64_t key = rd64(s.archive_entries + (size_t)mid * k_msl_entry);
        if (key < hash)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo >= s.archive_count)
        return nil;
    const uint8_t *e = s.archive_entries + (size_t)lo * k_msl_entry;
    if (rd64(e) != hash)
        return nil;
    const uint32_t offset = rd32(e + 8), compressed = rd32(e + 12), size = rd32(e + 16);
    const size_t start = (size_t)s.archive_blob + offset;
    if (compressed < 6 || start + compressed > s.archive.length)
        return nil;
    // zlib (RFC 1950): a 2-byte header, raw DEFLATE (NSDataCompressionAlgorithmZlib), a 4-byte Adler-32
    NSData *deflated = [s.archive subdataWithRange:NSMakeRange(start + 2, compressed - 6)];
    NSError *error = nil;
    NSData *text = [deflated decompressedDataUsingAlgorithm:NSDataCompressionAlgorithmZlib error:&error];
    if (text == nil || text.length != size) {
        metal_log(b, "metal: the MSL source of %016llx could not be inflated", (unsigned long long)hash);
        return nil;
    }
    return [[NSString alloc] initWithData:text encoding:NSUTF8StringEncoding];
}

NSString *directory_source(MetalPipelineState &s, uint64_t hash)
{
    NSString *name = function_name(hash);
    for (NSString *dir in s.source_dirs) {
        NSString *a = [dir stringByAppendingPathComponent:[name stringByAppendingString:@".metal"]];
        NSString *text = [NSString stringWithContentsOfFile:a encoding:NSUTF8StringEncoding error:nil];
        if (text != nil)
            return text;
        NSString *bare = [dir stringByAppendingPathComponent:[NSString stringWithFormat:@"%016llx.metal",
                                                                                         (unsigned long long)hash]];
        text = [NSString stringWithContentsOfFile:bare encoding:NSUTF8StringEncoding error:nil];
        if (text != nil)
            return text;
    }
    return nil;
}

void add_library(MetalBackend &b, MetalPipelineState &s, NSString *path, bool is_explicit)
{
    if (path == nil || ![NSFileManager.defaultManager fileExistsAtPath:path])
        return;
    NSError *error = nil;
    id<MTLLibrary> library = [b.device newLibraryWithURL:[NSURL fileURLWithPath:path] error:&error];
    if (library == nil) {
        metal_log_error(b, path.UTF8String, error);
        return;
    }
    NSSet<NSString *> *names = [NSSet setWithArray:library.functionNames];
    metal_log(b, "metal: Xenos metallib: %s (%lu functions)", path.UTF8String, (unsigned long)names.count);
    if (is_explicit) {
        s.explicit_library = library;
        s.explicit_names = names;
    } else {
        [s.libraries addObject:library];
        [s.library_names addObject:names];
    }
}

// The prebuilt libraries (once). Caller holds the lock.
void find_libraries(MetalBackend &b, MetalPipelineState &s)
{
    if (s.libraries_searched)
        return;
    s.libraries_searched = 1;
    add_library(b, s, env_path("HALO3_METAL_LIBRARY"), true);
    // The test runner validates these libraries against the exact MSL archive. Use the archive for
    // stage metadata and variant source so initial registration can stay lazy.
    if (NSString *dir = env_path("HALO3_METAL_PRECOMPILED")) {
        s.compiled = [NSMutableDictionary dictionary];
        for (NSString *file in [NSFileManager.defaultManager contentsOfDirectoryAtPath:dir error:nil]) {
            if (![file.pathExtension isEqualToString:@"metallib"])
                continue;
            NSURL *url = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:file]];
            NSError *error = nil;
            id<MTLLibrary> library = [b.device newLibraryWithURL:url error:&error];
            if (library == nil) {
                metal_log_error(b, file.UTF8String, error);
                continue;
            }
            for (NSString *name in library.functionNames)
                s.compiled[name] = library;
        }
        metal_log(b, "metal: %lu precompiled Xenos functions", (unsigned long)s.compiled.count);
    }
    add_library(b, s, [data_dir() stringByAppendingPathComponent:@"shaders/halo3_xenos.metallib"], false);
    NSString *resources = NSBundle.mainBundle.resourcePath;
    if (resources != nil)
        add_library(b, s, [resources stringByAppendingPathComponent:@"halo3.metallib"], false);
}

// The library holding h3_module_<hash>: HALO3_METAL_LIBRARY, the MSL source archive (compiled, cached), the prebuilt
// metallibs (data dir, bundle, metal_fallback_library), the MSL source directories (compiled, cached). Also returns
// the source when the function came from one. Thread-safe (compiles outside the lock).
id<MTLLibrary> library_for(MetalBackend &b, uint64_t hash, NSString **out_source)
{
    MetalPipelineState &s = pstate(b);
    NSString *name = function_name(hash);
    os_unfair_lock_lock(&s.lock);
    find_libraries(b, s);
    find_sources(b, s);
    auto cached = s.source_libraries.find(hash);
    id<MTLLibrary> library = cached != s.source_libraries.end() ? cached->second : s.compiled[name];
    id<MTLLibrary> explicit_library = [s.explicit_names containsObject:name] ? s.explicit_library : nil;
    NSString *source = explicit_library == nil && library == nil ? archive_source(b, s, hash) : nil;
    id<MTLLibrary> prebuilt = nil;
    if (explicit_library == nil && library == nil && source == nil) {
        for (NSUInteger i = 0; i < s.libraries.count && prebuilt == nil; i++)
            if ([s.library_names[i] containsObject:name])
                prebuilt = s.libraries[i];
    }
    os_unfair_lock_unlock(&s.lock);
    if (explicit_library != nil)
        return explicit_library;
    if (library != nil) {
        if (out_source != nullptr)
            *out_source = metal_shader_source_for_hash(b, hash);
        return library;
    }
    if (prebuilt == nil && source == nil) {
        id<MTLLibrary> fallback = metal_fallback_library(b);
        if (fallback != nil && [fallback.functionNames containsObject:name])
            return fallback;
        os_unfair_lock_lock(&s.lock);
        source = directory_source(s, hash);
        os_unfair_lock_unlock(&s.lock);
    }
    if (prebuilt != nil)
        return prebuilt;
    if (source == nil)
        return nil;
    const uint64_t started = metal_now_ns();
    NSError *error = nil;
    library = [b.device newLibraryWithSource:compile_source(s, source) options:s.options error:&error];
    if (library == nil) {
        metal_log_error(b, name.UTF8String, error);
        return nil;
    }
    if (b.stats_log)
        metal_log(b, "metal: compiled %s from MSL in %.1f ms", name.UTF8String,
                  (double)(metal_now_ns() - started) * 1e-6);
    os_unfair_lock_lock(&s.lock);
    auto inserted = s.source_libraries.emplace(hash, library);
    library = inserted.first->second;
    os_unfair_lock_unlock(&s.lock);
    if (out_source != nullptr)
        *out_source = source;
    return library;
}

// ---- stage interfaces (MSL text) ----

// The body of `struct <name>` ({ .. }), empty when absent.
NSRange struct_body(NSString *source, NSString *name)
{
    NSRange head = [source rangeOfString:[NSString stringWithFormat:@"struct %@\n{", name]];
    if (head.location == NSNotFound)
        return NSMakeRange(NSNotFound, 0);
    const NSUInteger start = NSMaxRange(head);
    NSRange end = [source rangeOfString:@"\n};" options:0 range:NSMakeRange(start, source.length - start)];
    if (end.location == NSNotFound)
        return NSMakeRange(NSNotFound, 0);
    return NSMakeRange(start, end.location - start);
}

uint32_t user_locations(NSString *body)
{
    uint32_t mask = 0;
    const char *text = body.UTF8String;
    for (const char *p = strstr(text, "user(locn"); p != nullptr; p = strstr(p + 1, "user(locn")) {
        const unsigned n = (unsigned)strtoul(p + 9, nullptr, 10);
        if (n < 32)
            mask |= 1u << n;
    }
    return mask;
}

// Reads a module's interface from its source (once).
void module_interface(MetalBackend &b, MetalShaderModule &m, NSString *source)
{
    if (m.interface_known)
        return;
    if (source == nil)
        source = metal_shader_source_for_hash(b, m.hash);
    m.interface_known = 1;
    if (source == nil)
        return;
    NSString *name = function_name(m.hash);
    const bool vertex = m.type == MTLFunctionTypeVertex;
    NSRange body = struct_body(source, [name stringByAppendingString:vertex ? @"_out" : @"_in"]);
    if (body.location == NSNotFound) {
        m.locations = 0; // no struct: no user() interface
        return;
    }
    NSString *text = [source substringWithRange:body];
    m.locations = user_locations(text);
    if (vertex)
        m.writes_point_size = [text rangeOfString:@"[[point_size]]"].location != NSNotFound ? 1u : 0u;
}

NSString *interface_source(NSString *source, NSString *name, uint32_t mask, uint32_t point_size)
{
    NSRange body = struct_body(source, [name stringByAppendingString:@"_out"]);
    if (body.location == NSNotFound)
        return nil;
    NSMutableString *extra = [NSMutableString string];
    for (uint32_t n = 0; n < 32; n++)
        if ((mask & (1u << n)) != 0)
            [extra appendFormat:@"\n    float4 h3_pad_locn%u [[user(locn%u)]];", n, n];
    if (point_size)
        [extra appendString:@"\n    float h3_point_size [[point_size]];"];
    NSMutableString *patched = [source mutableCopy];
    [patched insertString:extra atIndex:NSMaxRange(body)];
    if (point_size)
        [patched replaceOccurrencesOfString:@"return out;" withString:@"out.h3_point_size = 1.0; return out;"
                                    options:0 range:NSMakeRange(0, patched.length)];
    return patched;
}

// A vertex function that also writes (zero) the user(locnN) of `mask` and, with point_size, [[point_size]] 1.
id<MTLFunction> vertex_variant(MetalBackend &b, MetalShaderModule &m, uint32_t mask, uint32_t point_size)
{
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    for (const MetalShaderModule::Variant &v : m.variants)
        if (v.mask == mask && v.point_size == point_size) {
            id<MTLFunction> f = v.function;
            os_unfair_lock_unlock(&s.lock);
            return f;
        }
    os_unfair_lock_unlock(&s.lock);
    NSString *name = function_name(m.hash);
    NSString *source = metal_shader_source_for_hash(b, m.hash);
    id<MTLFunction> function = nil;
    if (source != nil) {
        if (NSString *patched = interface_source(source, name, mask, point_size)) {
            NSError *error = nil;
            id<MTLLibrary> library = [b.device newLibraryWithSource:compile_source(s, patched) options:s.options
                                                               error:&error];
            if (library == nil)
                metal_log_error(b, [name stringByAppendingString:@" (interface variant)"].UTF8String, error);
            function = [library newFunctionWithName:name];
        }
    }
    if (function == nil)
        metal_log(b, "metal: no interface variant of %s (outputs %08x, point size %u): its MSL source is needed",
                  name.UTF8String, mask, point_size);
    os_unfair_lock_lock(&s.lock);
    m.variants.push_back(MetalShaderModule::Variant{mask, point_size, function});
    os_unfair_lock_unlock(&s.lock);
    return function;
}

id<MTLLibrary> fixed_library(MetalBackend &b, MetalShaderModule &m, uint32_t mask, uint32_t point_size)
{
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    for (const MetalShaderModule::FixedLibrary &made : m.fixed_libraries)
        if (made.mask == mask && made.point_size == point_size) {
            id<MTLLibrary> library = made.library;
            os_unfair_lock_unlock(&s.lock);
            return library;
        }
    os_unfair_lock_unlock(&s.lock);
    NSString *name = function_name(m.hash);
    NSString *source = metal_fixed_vertex_source(metal_shader_source_for_hash(b, m.hash), name).source;
    if (source == nil)
        return nil;
    if (mask != 0 || point_size != 0)
        source = interface_source(source, name, mask, point_size);
    NSError *error = nil;
    id<MTLLibrary> library = [b.device newLibraryWithSource:compile_source(s, source) options:s.options error:&error];
    if (library == nil)
        metal_log_error(b, [name stringByAppendingString:@" (fixed vertex layout)"].UTF8String, error);
    os_unfair_lock_lock(&s.lock);
    m.fixed_libraries.push_back({mask, point_size, library});
    os_unfair_lock_unlock(&s.lock);
    return library;
}

id<MTLFunction> fixed_vertex_function(MetalBackend &b, MetalShaderModule &m, const MetalVertexLayout &layout,
                                      uint32_t mask, uint32_t point_size)
{
    const bool fits_module = m.fixed_elements != 0 && layout.elements == m.fixed_elements &&
                             (layout.native & ~m.native_elements) == 0;
    if (!fits_module)
        return nil;
    id<MTLLibrary> library = fixed_library(b, m, mask, point_size);
    NSError *error = nil;
    id<MTLFunction> function = [library newFunctionWithName:function_name(m.hash)
                                             constantValues:metal_vertex_layout_constants(layout) error:&error];
    if (function == nil && library != nil)
        metal_log_error(b, function_name(m.hash).UTF8String, error);
    return function;
}

// ---- modules ----

// A module's load record (made with the module).
MetalPipelineState::ModuleLoad &module_load(MetalPipelineState &s, uint64_t hash)
{
    os_unfair_lock_lock(&s.lock);
    MetalPipelineState::ModuleLoad *&load = s.loads[hash];
    if (load == nullptr)
        load = new MetalPipelineState::ModuleLoad{};
    MetalPipelineState::ModuleLoad *l = load;
    os_unfair_lock_unlock(&s.lock);
    return *l;
}

void module_vertex_fetch(MetalBackend &b, MetalShaderModule &m, NSString *source)
{
    if (m.type != MTLFunctionTypeVertex || m.tess_eval || pstate(b).vertex_fetch == VertexFetch::generic)
        return;
    const MetalFixedVertexSource fixed = metal_fixed_vertex_source(source, function_name(m.hash));
    m.fixed_elements = fixed.elements;
    m.native_elements = pstate(b).vertex_fetch == VertexFetch::native ? fixed.native_elements : 0;
}

// Compiles a module's library and its alpha_test_enable false function and reads its stage interface, once (the
// first caller compiles, the others wait). True when the module has a function. Any thread: the workers call it,
// the draw thread only without an MSL source archive entry (a prebuilt metallib: no compile).
bool module_ensure(MetalBackend &b, MetalShaderModule &m)
{
    MetalPipelineState &s = pstate(b);
    MetalPipelineState::ModuleLoad &load = module_load(s, m.hash);
    std::call_once(load.once, [&] {
        @autoreleasepool {
            NSString *source = nil;
            id<MTLLibrary> library = library_for(b, m.hash, &source);
            NSString *name = function_name(m.hash);
            id<MTLFunction> function = nil;
            if (library != nil) {
                NSError *error = nil;
                function = [library newFunctionWithName:name constantValues:s.alpha_off error:&error];
                if (function == nil)
                    metal_log_error(b, name.UTF8String, error);
            } else {
                metal_log(b, "metal: no Metal function %s (no MSL source archive or metallib has it)", name.UTF8String);
            }
            if (function != nil) {
                if (function.functionType != m.type)
                    metal_log(b, "metal: %s is not the stage its archive entry names", name.UTF8String);
                m.function = function;
                module_interface(b, m, source);
                module_vertex_fetch(b, m, source);
            }
            load.state.store(function != nil && function.functionType == m.type ? 1u : 2u, std::memory_order_release);
        }
    });
    return load.state.load(std::memory_order_acquire) == 1;
}

// False once a module is known not to load (its pipelines are not made).
bool module_usable(MetalBackend &b, const MetalShaderModule &m)
{
    return module_load(pstate(b), m.hash).state.load(std::memory_order_acquire) != 2;
}

// The module of `hash`, made without compiling when the MSL source archive names its stage (the workers compile it
// with the first pipeline that needs it); otherwise loaded now. NULL when it cannot exist.
MetalShaderModule *module_for_hash(MetalBackend &b, uint64_t hash)
{
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    find_libraries(b, s);
    find_sources(b, s);
    auto found = s.modules.find(hash);
    MetalShaderModule *m = found != s.modules.end() ? found->second : nullptr;
    // HALO3_METAL_LIBRARY wins over the archive (library_for): its modules are loaded now
    const bool explicit_has = [s.explicit_names containsObject:function_name(hash)];
    const uint8_t *entry = explicit_has ? nullptr : archive_entry(s, hash);
    os_unfair_lock_unlock(&s.lock);
    if (m == nullptr) {
        m = new MetalShaderModule{};
        m->hash = hash;
        uint32_t stage = entry != nullptr ? rd32(entry + 24) : ~0u;
        m->type = stage == 0 ? MTLFunctionTypeVertex : stage == 4 ? MTLFunctionTypeFragment
                  : stage == 5 ? MTLFunctionTypeKernel : MTLFunctionTypeVertex;
        m->tess_eval = stage == 2 ? 1u : 0u; // Tessellation_Eval: a post-tessellation vertex function
        if (stage != 0 && stage != 2 && stage != 4 && stage != 5) {
            // no archive stage: the function says (a prebuilt metallib or a source directory; loaded now)
            NSString *source = nil;
            id<MTLLibrary> library = library_for(b, hash, &source);
            id<MTLFunction> probe = [library newFunctionWithName:function_name(hash) constantValues:s.alpha_off
                                                           error:nil];
            if (probe != nil) {
                m->type = probe.functionType;
                m->tess_eval = probe.patchType != MTLPatchTypeNone ? 1u : 0u;
            }
        }
        os_unfair_lock_lock(&s.lock);
        auto inserted = s.modules.emplace(hash, m);
        if (!inserted.second) {
            delete m;
            m = inserted.first->second;
        }
        const bool needs_load = entry == nullptr;
        os_unfair_lock_unlock(&s.lock);
        if (needs_load && !module_ensure(b, *m))
            return nullptr;
    }
    return module_usable(b, *m) ? m : nullptr;
}

id<MTLFunction> module_function(MetalBackend &b, MetalShaderModule &m, uint32_t alpha_test)
{
    if (m.type != MTLFunctionTypeFragment || !alpha_test)
        return m.function;
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    id<MTLFunction> f = m.alpha_function;
    os_unfair_lock_unlock(&s.lock);
    if (f != nil)
        return f;
    id<MTLLibrary> library = library_for(b, m.hash, nullptr);
    NSError *error = nil;
    f = [library newFunctionWithName:function_name(m.hash) constantValues:s.alpha_on error:&error];
    if (f == nil) {
        metal_log_error(b, function_name(m.hash).UTF8String, error);
        return m.function;
    }
    os_unfair_lock_lock(&s.lock);
    if (m.alpha_function == nil)
        m.alpha_function = f;
    f = m.alpha_function;
    os_unfair_lock_unlock(&s.lock);
    return f;
}

MetalShaderModule *shader_module(gpu_shader shader) { return reinterpret_cast<MetalShaderModule *>(shader); }

// ---- argument layouts from reflection ----

void fill_layout(MetalArgLayout &out, id<MTLBinding> binding)
{
    if (binding.type != MTLBindingTypeBuffer)
        return;
    id<MTLBufferBinding> buffer = (id<MTLBufferBinding>)binding;
    MTLStructType *type = buffer.bufferStructType;
    out.entries.clear();
    out.bytes = 0;
    for (MTLStructMember *member in type.members) {
        const uint32_t offset = (uint32_t)member.offset;
        out.entries.push_back((uint32_t)member.argumentIndex | offset << 16);
        if (offset + 8 > out.bytes)
            out.bytes = offset + 8;
    }
    out.count = (uint32_t)out.entries.size();
}

void fill_layouts(MetalShaderModule &m, NSArray<id<MTLBinding>> *bindings)
{
    for (id<MTLBinding> binding in bindings)
        if (binding.type == MTLBindingTypeBuffer && binding.index < 2)
            fill_layout(m.layouts[binding.index], binding);
    m.layouts_known = 1;
}

const MetalArgLayout *layout_of(const MetalShaderModule *m, uint32_t set)
{
    return m != nullptr && m->layouts[set].count != 0 ? &m->layouts[set] : nullptr;
}

// ---- binary archives and the key list ----

NSURL *caches_url()
{
    if (NSString *dir = env_path("HALO3_METAL_CACHE_DIR"))
        return [NSURL fileURLWithPath:dir isDirectory:YES];
    NSURL *caches = [NSFileManager.defaultManager URLsForDirectory:NSCachesDirectory inDomains:NSUserDomainMask].firstObject;
    return [caches URLByAppendingPathComponent:@"Halo3" isDirectory:YES];
}

constexpr uint32_t k_keys_magic = 0x4B503348u; // 'H3PK'
constexpr uint32_t k_keys_version = 3;
constexpr uint32_t k_vertex_layouts_magic = 0x4C563348u;

struct VertexLayoutRecord {
    uint64_t hash;
    MetalVertexLayout layout;
};

void archive_file_open(MetalBackend &b, ArchiveFile &a, NSURL *dir, const char *name)
{
    a.name = name;
    a.url = [dir URLByAppendingPathComponent:@(name)];
    a.added = [NSMutableArray array];
    const bool exists = [NSFileManager.defaultManager fileExistsAtPath:a.url.path];
    auto open = [&](bool from_file) -> id<MTLBinaryArchive> {
        MTLBinaryArchiveDescriptor *d = [MTLBinaryArchiveDescriptor new];
        if (from_file)
            d.url = a.url;
        return [b.device newBinaryArchiveWithDescriptor:d error:nil];
    };
    a.lookup = exists ? open(true) : nil;
    a.record = exists ? open(true) : nil;
    if (a.record == nil) {
        a.lookup = nil;
        a.record = open(false);
    }
}

void archive_open(MetalBackend &b, MetalPipelineState &s)
{
    if (s.queue != nullptr)
        return;
    NSURL *dir = caches_url();
    const bool made = [NSFileManager.defaultManager createDirectoryAtURL:dir withIntermediateDirectories:YES
                                                               attributes:nil error:nil];
    s.queue = dispatch_queue_create("halo3.metal.pipeline-archive", DISPATCH_QUEUE_SERIAL);
    if (!made)
        return;
    dir = [dir URLByAppendingPathComponent:[NSString stringWithFormat:@"pipelines-v5-%s", s.archive_math]];
    if (![NSFileManager.defaultManager createDirectoryAtURL:dir withIntermediateDirectories:YES attributes:nil error:nil])
        return;
    s.keys_url = [dir URLByAppendingPathComponent:@"metal3-pipeline-keys.bin"];
    s.vertex_layouts_url = [dir URLByAppendingPathComponent:@"metal3-vertex-layouts.bin"];
    const char *setting = getenv("HALO3_METAL_BINARY_ARCHIVE");
    if (setting != nullptr && strcmp(setting, "0") == 0)
        return;
    archive_file_open(b, s.archives[0], dir, "metal3-xenos-pipelines.bin");
    archive_file_open(b, s.archives[1], dir, "metal3-xenos-pipelines-nocolor.bin");
    NSMutableArray *lookups = [NSMutableArray array];
    for (ArchiveFile &a : s.archives)
        if (a.lookup != nil)
            [lookups addObject:a.lookup];
    s.lookups = lookups.count != 0 ? lookups : nil;
    metal_log(b, "metal: pipeline archives in %s (%s, %s)", dir.path.UTF8String,
              s.archives[0].lookup != nil ? "loaded" : "new", s.archives[1].lookup != nil ? "loaded" : "new");
}

bool archive_add_one(id<MTLBinaryArchive> archive, id descriptor, NSError **error)
{
    if ([descriptor isKindOfClass:[MTLRenderPipelineDescriptor class]])
        return [archive addRenderPipelineFunctionsWithDescriptor:descriptor error:error];
    return [archive addComputePipelineFunctionsWithDescriptor:descriptor error:error];
}

bool archive_write(ArchiveFile &a, id<MTLBinaryArchive> archive, NSError **error)
{
    NSURL *tmp = [a.url URLByAppendingPathExtension:@"tmp"];
    if (![archive serializeToURL:tmp error:error])
        return false;
    if (rename(tmp.fileSystemRepresentation, a.url.fileSystemRepresentation) != 0) {
        [NSFileManager.defaultManager removeItemAtURL:tmp error:nil];
        return false;
    }
    return true;
}

// A fresh archive of `descriptors` (those Metal cannot add are left out); nil when none can be made.
id<MTLBinaryArchive> archive_from(MetalBackend &b, NSArray *descriptors)
{
    id<MTLBinaryArchive> fresh = [b.device newBinaryArchiveWithDescriptor:[MTLBinaryArchiveDescriptor new] error:nil];
    for (id descriptor in descriptors)
        @autoreleasepool {
            archive_add_one(fresh, descriptor, nil);
        }
    return fresh;
}

// queue only. Serializing an archive that grew after it was serialized (or loaded) can fail for the whole archive
// ("cannot pack ... expecting 'fragment' stage in pipeline no. N", seen with color-writing pipelines too) although
// every pipeline packs alone and a fresh archive of the same pipelines serializes. So a failed serialization is
// retried with a fresh archive of this run's additions (every listed pipeline is rebuilt, and added, each run);
// only if that fails too is each addition packed alone and the ones that cannot be packed left out. One bad
// addition never costs the archive the others.
void archive_serialize(MetalBackend &b, MetalPipelineState &s, ArchiveFile &a)
{
    if (a.record == nil || a.recorded == a.serialized)
        return;
    NSError *error = nil;
    if (archive_write(a, a.record, &error)) {
        a.serialized = a.recorded;
        return;
    }
    a.rebuilt++;
    id<MTLBinaryArchive> fresh = archive_from(b, a.added);
    if (fresh != nil && archive_write(a, fresh, nil)) {
        a.record = fresh;
        a.serialized = a.recorded;
        if (b.stats_log)
            metal_log(b, "metal: %s rewritten from %u pipelines (the grown archive did not serialize)", a.name,
                      (unsigned)a.added.count);
        return;
    }
    metal_log_error(b, [NSString stringWithFormat:@"serializing %s (rebuilding it without the pipelines that "
                                                  @"cannot be packed)", a.name].UTF8String, error);
    NSMutableArray *kept = [NSMutableArray array];
    NSURL *probe_url = [a.url URLByAppendingPathExtension:@"probe"];
    uint32_t dropped = 0;
    for (id descriptor in a.added) {
        @autoreleasepool {
            id<MTLBinaryArchive> one = [b.device newBinaryArchiveWithDescriptor:[MTLBinaryArchiveDescriptor new]
                                                                          error:nil];
            if (one != nil && archive_add_one(one, descriptor, nil) && [one serializeToURL:probe_url error:nil])
                [kept addObject:descriptor];
            else
                dropped++;
        }
    }
    [NSFileManager.defaultManager removeItemAtURL:probe_url error:nil];
    a.added = kept;
    a.dropped += dropped;
    fresh = archive_from(b, kept);
    error = nil;
    if (fresh != nil && archive_write(a, fresh, &error)) {
        a.record = fresh;
        a.recorded = a.serialized = (uint32_t)kept.count;
        metal_log(b, "metal: %s rebuilt: %u pipelines kept, %u left out (cannot be packed)", a.name,
                  (unsigned)kept.count, dropped);
    } else {
        metal_log_error(b, [NSString stringWithFormat:@"%s rebuilt but not saved (no more pipelines are added this run)",
                                                      a.name].UTF8String, error);
        a.record = nil;
    }
}

// Serializes the archives with at least `min_new` unsaved additions (queue; when the draws' work is done).
void archive_flush(MetalBackend &b, uint32_t min_new)
{
    MetalPipelineState &s = pstate(b);
    if (s.queue == nullptr)
        return;
    MetalBackend *backend = &b;
    dispatch_async(s.queue, ^{
        @autoreleasepool {
            MetalPipelineState &q = *backend->pipeline_state;
            for (ArchiveFile &a : q.archives)
                if (a.recorded - a.serialized >= min_new)
                    archive_serialize(*backend, q, a);
        }
    });
}

// A new pipeline's descriptor into an archive (queue: compiles from the system cache; serialized every 64 additions,
// when the draws' pipelines are done and at shutdown).
void archive_add(MetalBackend &b, uint32_t which, id descriptor, bool hit)
{
    MetalPipelineState &s = pstate(b);
    if (s.queue == nullptr || s.archives[which].url == nil)
        return;
    id copy = [descriptor copy];
    [copy setBinaryArchives:nil];
    MetalBackend *backend = &b;
    dispatch_async(s.queue, ^{
        @autoreleasepool {
            MetalPipelineState &q = *backend->pipeline_state;
            ArchiveFile &a = q.archives[which];
            // Remember hits only for recovery if Metal refuses to serialize a grown archive.
            // Re-recording every known pipeline makes a warm launch rewrite the entire file repeatedly.
            if (hit) {
                [a.added addObject:copy];
                return;
            }
            if (a.record == nil || !archive_add_one(a.record, copy, nil))
                return;
            [a.added addObject:copy];
            if (++a.recorded - a.serialized >= 64)
                archive_serialize(*backend, q, a);
        }
    });
}

constexpr metal_cache::Header k_keys_header{k_keys_magic, k_keys_version, sizeof(PsoKey), 0};
constexpr metal_cache::Header k_layout_header{k_vertex_layouts_magic, k_keys_version, sizeof(VertexLayoutRecord), 0};

uint64_t vertex_layout_hash(const MetalVertexLayout &layout)
{
    uint64_t hash = 14695981039346656037ull;
    const uint8_t *bytes = (const uint8_t *)&layout;
    for (size_t i = 0; i < sizeof(layout); i++)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

bool vertex_layout_append(MetalPipelineState &s, uint64_t hash, const MetalVertexLayout &layout)
{
    if (s.vertex_layouts_listed.count(hash))
        return true;
    if (s.vertex_layouts_url == nil)
        return false;
    FILE *f = metal_cache::open_list(s.vertex_layouts_url.fileSystemRepresentation, k_layout_header);
    if (!f)
        return false;
    const VertexLayoutRecord record = {hash, layout};
    const bool written = metal_cache::write(f, &record, sizeof(record));
    if (fclose(f) != 0 || !written)
        return false;
    s.vertex_layouts_listed.insert(hash);
    return true;
}

void vertex_layouts_read(MetalPipelineState &s)
{
    NSData *data = s.vertex_layouts_url != nil ? [NSData dataWithContentsOfURL:s.vertex_layouts_url] : nil;
    if (data == nil)
        return;
    const uint8_t *p = (const uint8_t *)data.bytes;
    if (!metal_cache::matches(p, data.length, k_layout_header))
        return;
    for (size_t at = 16; at + sizeof(VertexLayoutRecord) <= data.length; at += sizeof(VertexLayoutRecord)) {
        VertexLayoutRecord record;
        memcpy(&record, p + at, sizeof(record));
        if (!record.hash || vertex_layout_hash(record.layout) != record.hash ||
            !metal_valid_vertex_layout(record.layout))
            continue;
        s.vertex_layouts.emplace(record.hash, record.layout);
        s.vertex_layouts_listed.insert(record.hash);
    }
}

// A made pipeline's key appended to the list (once per key).
void keys_append(MetalBackend &b, const PsoKey &key, const MetalVertexLayout *layout)
{
    MetalPipelineState &s = pstate(b);
    if (s.queue == nullptr)
        return;
    MetalBackend *backend = &b;
    dispatch_async(s.queue, ^{
        MetalPipelineState &q = *backend->pipeline_state;
        if (!q.keys_url || q.keys_listed.count(key) ||
            (layout && !vertex_layout_append(q, key.layout, *layout)))
            return;
        if (!q.keys_file)
            q.keys_file = metal_cache::open_list(q.keys_url.fileSystemRepresentation, k_keys_header);
        if (!q.keys_file)
            return;
        if (metal_cache::write(q.keys_file, &key, sizeof(key))) {
            q.keys_listed.insert(key);
        } else {
            fclose(q.keys_file);
            q.keys_file = nullptr;
        }
    });
}

// The cache is disposable. Reject unknown formats, incompatible stages and invalid blend states before
// putting persisted values in a Metal descriptor.
bool valid_listed_key(const PsoKey &key)
{
    if (key.variant || key.pad || !key.vertex || key.alpha_test > 1 || key.alpha_to_coverage > 1)
        return false;
    if (key.topology_class == k_compute_key) {
        PsoKey expected = {};
        expected.vertex = key.vertex;
        expected.topology_class = k_compute_key;
        return PsoKeyEqual{}(key, expected);
    }
    if (key.topology_class < MTLPrimitiveTopologyClassPoint || key.topology_class > MTLPrimitiveTopologyClassTriangle ||
        (!key.fragment && key.alpha_test))
        return false;
    auto valid_format = [](uint32_t pixel, uint32_t aspect, bool blend) {
        if (!pixel)
            return !blend;
        for (uint32_t i = 1; i < k_gpu_format_count; ++i) {
            const MetalFormatInfo &info = metal_format_info(i);
            if ((uint32_t)info.pixel != pixel)
                continue;
            if (aspect)
                return (info.flags & aspect) != 0;
            return !(info.flags & (k_metal_format_depth | k_metal_format_stencil | k_metal_format_compressed)) &&
                   (!blend || !(info.flags & k_metal_format_integer));
        }
        return false;
    };
    for (unsigned i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; ++i) {
        const auto &a = key.blend[i];
        if (a[0] > 1 || a[1] >= 15 || a[2] >= 15 || a[3] >= 5 || a[4] >= 15 || a[5] >= 15 || a[6] >= 5 ||
            (a[7] & ~GPU_COLOR_WRITE_ALL) || !valid_format(key.color_formats[i], 0, a[0]))
            return false;
    }
    return valid_format(key.depth_format, k_metal_format_depth, false) &&
           valid_format(key.stencil_format, k_metal_format_stencil, false);
}


std::vector<PsoKey> keys_read(MetalPipelineState &s)
{
    std::vector<PsoKey> keys;
    if (s.keys_url == nil)
        return keys;
    NSData *data = [NSData dataWithContentsOfURL:s.keys_url];
    const uint8_t *p = (const uint8_t *)data.bytes;
    if (!metal_cache::matches(p, data.length, k_keys_header))
        return keys;
    const size_t count = (data.length - 16) / sizeof(PsoKey);
    std::unordered_set<PsoKey, PsoKeyHash, PsoKeyEqual> seen;
    for (size_t i = 0; i < count; i++) {
        PsoKey key;
        memcpy(&key, p + 16 + i * sizeof(PsoKey), sizeof(key));
        if (valid_listed_key(key) && seen.insert(key).second)
            keys.push_back(key);
    }
    return keys;
}

// ---- state translation ----

const MTLBlendFactor k_blend_factor[15] = {
    MTLBlendFactorZero, MTLBlendFactorOne, MTLBlendFactorSourceColor, MTLBlendFactorOneMinusSourceColor,
    MTLBlendFactorDestinationColor, MTLBlendFactorOneMinusDestinationColor, MTLBlendFactorSourceAlpha,
    MTLBlendFactorOneMinusSourceAlpha, MTLBlendFactorDestinationAlpha, MTLBlendFactorOneMinusDestinationAlpha,
    MTLBlendFactorBlendColor, MTLBlendFactorOneMinusBlendColor, MTLBlendFactorBlendAlpha,
    MTLBlendFactorOneMinusBlendAlpha, MTLBlendFactorSourceAlphaSaturated,
};
const MTLBlendOperation k_blend_op[5] = {
    MTLBlendOperationAdd, MTLBlendOperationSubtract, MTLBlendOperationReverseSubtract, MTLBlendOperationMin,
    MTLBlendOperationMax,
};

MTLBlendFactor blend_factor(uint32_t f, MTLBlendFactor fallback) { return f < 15 ? k_blend_factor[f] : fallback; }
MTLBlendOperation blend_op(uint32_t op) { return op < 5 ? k_blend_op[op] : MTLBlendOperationAdd; }

MTLColorWriteMask write_mask(uint32_t mask)
{
    return (MTLColorWriteMask)(((mask & GPU_COLOR_WRITE_R) ? MTLColorWriteMaskRed : 0) |
                               ((mask & GPU_COLOR_WRITE_G) ? MTLColorWriteMaskGreen : 0) |
                               ((mask & GPU_COLOR_WRITE_B) ? MTLColorWriteMaskBlue : 0) |
                               ((mask & GPU_COLOR_WRITE_A) ? MTLColorWriteMaskAlpha : 0));
}

MTLPrimitiveType primitive_type(uint32_t topology)
{
    switch (topology) {
    case k_gpu_topology_point_list: return MTLPrimitiveTypePoint;
    case k_gpu_topology_line_list: return MTLPrimitiveTypeLine;
    case k_gpu_topology_line_strip: return MTLPrimitiveTypeLineStrip;
    case k_gpu_topology_triangle_strip: return MTLPrimitiveTypeTriangleStrip;
    default: return MTLPrimitiveTypeTriangle; // lists (fans arrive as lists: caps.triangle_fans 0)
    }
}

MTLPrimitiveTopologyClass topology_class(uint32_t topology)
{
    switch (topology) {
    case k_gpu_topology_point_list: return MTLPrimitiveTopologyClassPoint;
    case k_gpu_topology_line_list:
    case k_gpu_topology_line_strip: return MTLPrimitiveTopologyClassLine;
    default: return MTLPrimitiveTopologyClassTriangle;
    }
}

bool has_depth(uint32_t format) { return (metal_format_info(format).flags & k_metal_format_depth) != 0; }
bool has_stencil(uint32_t format) { return (metal_format_info(format).flags & k_metal_format_stencil) != 0; }

// The PSO key of a graphics state (what MTLRenderPipelineDescriptor holds).
void pso_key(MetalBackend &b, const s_gpu_graphics_state &state, PsoKey &key)
{
    const uint32_t colors = state.color_attachment_count < GPU_MAX_COLOR_ATTACHMENTS ? state.color_attachment_count
                                                                                     : GPU_MAX_COLOR_ATTACHMENTS;
    for (uint32_t i = 0; i < colors; i++) {
        const uint32_t format = state.color_formats[i];
        if (format == k_gpu_format_undefined || metal_format(format) == MTLPixelFormatInvalid)
            continue;
        key.color_formats[i] = (uint32_t)metal_format(format);
        const s_gpu_blend_attachment &a = state.blend[i];
        key.blend[i][7] = a.write_mask & GPU_COLOR_WRITE_ALL;
        // integer formats never blend; others only when the backend says they can
        const bool blendable = (metal_format_info(format).flags & k_metal_format_integer) == 0 &&
                               b.base.ops->format_blendable_filterable(&b.base, format) != 0;
        if (a.enable && blendable) {
            key.blend[i][0] = 1;
            key.blend[i][1] = a.src_color;
            key.blend[i][2] = a.dst_color;
            key.blend[i][3] = a.color_op;
            key.blend[i][4] = a.src_alpha;
            key.blend[i][5] = a.dst_alpha;
            key.blend[i][6] = a.alpha_op;
        }
    }
    if (state.depth_format != k_gpu_format_undefined && has_depth(state.depth_format)) {
        key.depth_format = (uint32_t)metal_format(state.depth_format);
        if (has_stencil(state.depth_format))
            key.stencil_format = key.depth_format;
    }
    if (state.stencil_format != k_gpu_format_undefined && has_stencil(state.stencil_format))
        key.stencil_format = (uint32_t)metal_format(state.stencil_format);
    key.alpha_to_coverage = state.alpha_to_coverage ? 1u : 0u;
    key.topology_class = (uint32_t)topology_class(state.topology);
}

MTLRenderPipelineDescriptor *pso_descriptor(const PsoKey &key, id<MTLFunction> vertex, id<MTLFunction> fragment)
{
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = vertex;
    d.fragmentFunction = fragment;
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        if (key.color_formats[i] == 0)
            continue;
        MTLRenderPipelineColorAttachmentDescriptor *c = d.colorAttachments[i];
        c.pixelFormat = (MTLPixelFormat)key.color_formats[i];
        c.writeMask = fragment != nil ? write_mask(key.blend[i][7]) : MTLColorWriteMaskNone;
        if (key.blend[i][0]) {
            c.blendingEnabled = YES;
            c.sourceRGBBlendFactor = blend_factor(key.blend[i][1], MTLBlendFactorOne);
            c.destinationRGBBlendFactor = blend_factor(key.blend[i][2], MTLBlendFactorZero);
            c.rgbBlendOperation = blend_op(key.blend[i][3]);
            c.sourceAlphaBlendFactor = blend_factor(key.blend[i][4], MTLBlendFactorOne);
            c.destinationAlphaBlendFactor = blend_factor(key.blend[i][5], MTLBlendFactorZero);
            c.alphaBlendOperation = blend_op(key.blend[i][6]);
        }
    }
    d.depthAttachmentPixelFormat = (MTLPixelFormat)key.depth_format;
    d.stencilAttachmentPixelFormat = (MTLPixelFormat)key.stencil_format;
    d.rasterSampleCount = 1; // Metal images are single-sampled (metal_resources.mm)
    d.alphaToCoverageEnabled = key.alpha_to_coverage != 0;
    d.inputPrimitiveTopology = (MTLPrimitiveTopologyClass)key.topology_class;
    return d;
}

// The user(locnN) a "Fragment input(s) `user(locn5),user(locn6)` mismatching vertex shader output ..." error names.
uint32_t mismatched_locations(NSError *error)
{
    if (error == nil)
        return 0;
    NSString *text = error.localizedDescription;
    if ([text rangeOfString:@"Fragment input"].location == NSNotFound)
        return 0;
    return user_locations(text);
}

} // namespace

// Refuse an absent or mismatched source archive before taking ownership of the window.
// setup.sh builds the ABI 5 pack and this archive together. The Vulkan fallback has its own pack.
extern "C" int metal_shader_archive_matches(uint32_t table_crc)
{
    @autoreleasepool {
        NSString *path = env_path("HALO3_METAL_MSL_ARCHIVE");
        if (!path)
            return 0;
        NSData *file = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
        return metal_archive_matches((const metal_archive_header *)file.bytes, file.length, table_crc);
    }
}

// ---- the library provider (metal_internal.h) ----

NSString *metal_shader_source_for_hash(MetalBackend &b, uint64_t hash)
{
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    find_sources(b, s);
    NSString *source = archive_source(b, s, hash);
    if (source == nil)
        source = directory_source(s, hash);
    os_unfair_lock_unlock(&s.lock);
    return source;
}

id<MTLFunction> metal_shader_function(MetalBackend &b, uint64_t hash, MTLFunctionConstantValues *constants)
{
    NSString *name = function_name(hash);
    if (constants == nil) {
        os_unfair_lock_lock(&b.functions_lock);
        id<MTLFunction> cached = b.functions[@(hash)];
        os_unfair_lock_unlock(&b.functions_lock);
        if (cached != nil)
            return cached;
    }
    id<MTLLibrary> library = library_for(b, hash, nullptr);
    if (library == nil)
        return nil;
    if (constants != nil)
        return [library newFunctionWithName:name constantValues:constants error:nil];
    id<MTLFunction> function = [library newFunctionWithName:name constantValues:pstate(b).alpha_off error:nil];
    if (function == nil)
        return nil;
    os_unfair_lock_lock(&b.functions_lock);
    if (id<MTLFunction> raced = b.functions[@(hash)])
        function = raced;
    else
        b.functions[@(hash)] = function;
    os_unfair_lock_unlock(&b.functions_lock);
    return function;
}

namespace {

// Compiles one module the way library_for / module_ensure do (same source, options and alpha_test_enable false
// specialization) and drops the result: the system's Metal shader cache keeps it for this executable.
void warm_module(MetalBackend &b, MetalPipelineState &s, uint64_t hash)
{
    NSString *source = metal_shader_source_for_hash(b, hash);
    if (source == nil)
        return;
    id<MTLLibrary> library = [b.device newLibraryWithSource:compile_source(s, source) options:s.options error:nil];
    (void)[library newFunctionWithName:function_name(hash) constantValues:s.alpha_off error:nil];
}

// The system's Metal shader cache is per executable (a launcher-side warm-up does not reach the game: measured), so
// the game warms its own once: this marker names the executable (LC_UUID) and the OS build (whose updates clear the
// cache) and the compile settings. nil when unknown.
NSURL *warm_marker_url(MetalPipelineState &s)
{
    const struct mach_header_64 *header = (const struct mach_header_64 *)_dyld_get_image_header(0);
    if (header == nullptr || header->magic != MH_MAGIC_64)
        return nil;
    const uint8_t *cmd = (const uint8_t *)(header + 1);
    const uint8_t *uuid = nullptr;
    for (uint32_t i = 0; i < header->ncmds; i++) {
        const struct load_command *lc = (const struct load_command *)cmd;
        if (lc->cmd == LC_UUID) {
            uuid = ((const struct uuid_command *)lc)->uuid;
            break;
        }
        cmd += lc->cmdsize;
    }
    char build[64] = {};
    size_t size = sizeof(build) - 1;
    if (uuid == nullptr || sysctlbyname("kern.osversion", build, &size, nullptr, 0) != 0)
        return nil;
    const char *math = getenv("HALO3_METAL_MATH");
    NSString *name = [NSString stringWithFormat:@"metal3-shader-cache-%02x%02x%02x%02x%02x%02x%02x%02x-%s-%s-%08x.warm",
                      uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7], build,
                      math != nullptr && math[0] != '\0' ? math : "safe",
                      (unsigned)s.archive_count ^ (unsigned)(s.salt.hash & 0xffffffffu)];
    return [caches_url() URLByAppendingPathComponent:name];
}

// Every module of the MSL source archive on a background queue, `slots` at a time: kept in library_for's cache
// (`keep`, HALO3_METAL_PREWARM=1) or only compiled into the system's shader cache (then `marker` is written at the
// end). Returns the number queued (0: no archive or already started).
uint32_t prewarm_modules(MetalBackend &b, bool keep, uint32_t slot_count, dispatch_qos_class_t qos, NSURL *marker)
{
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    find_sources(b, s);
    const uint32_t count = s.prewarm_started ? 0u : s.archive_count;
    s.prewarm_started = 1;
    std::vector<uint64_t> hashes;
    for (uint32_t i = 0; i < count; i++)
        hashes.push_back(rd64(s.archive_entries + (size_t)i * k_msl_entry));
    os_unfair_lock_unlock(&s.lock);
    if (count == 0)
        return 0;
    MetalBackend *backend = &b;
    dispatch_queue_t queue = dispatch_get_global_queue(qos, 0);
    const uint64_t started = metal_now_ns();
    std::atomic<uint32_t> *left = new std::atomic<uint32_t>(count);
    std::atomic<uint32_t> *cancel = &s.prewarm_cancel;
    dispatch_group_t group = s.prewarm_group;
    // a few at a time: the compiler service is itself parallel and the game keeps running
    dispatch_semaphore_t slots = dispatch_semaphore_create(slot_count);
    dispatch_group_async(group, queue, ^{
        for (uint64_t hash : hashes) {
            dispatch_semaphore_wait(slots, DISPATCH_TIME_FOREVER);
            if (cancel->load()) {
                dispatch_semaphore_signal(slots);
                break;
            }
            dispatch_group_async(group, queue, ^{
                @autoreleasepool {
                    if (!cancel->load()) {
                        if (keep)
                            library_for(*backend, hash, nullptr);
                        else
                            warm_module(*backend, *backend->pipeline_state, hash);
                    }
                }
                dispatch_semaphore_signal(slots);
                if (left->fetch_sub(1) == 1 && !cancel->load()) {
                    if (marker != nil)
                        [[NSData data] writeToURL:marker atomically:YES];
                    metal_log(*backend, "metal: %s %u Xenos modules in %.1f s", keep ? "prewarmed" : "shader cache warmed:",
                              count, (double)(metal_now_ns() - started) * 1e-9);
                }
            });
        }
    });
    metal_log(b, "metal: %s %u Xenos modules in the background", keep ? "prewarming" : "warming the shader cache with",
              count);
    return count;
}

} // namespace

// Compiles every module of the MSL source archive into its cached library on a concurrent background queue (a cold
// runtime compile of every module is ~50-90 s; the libraries are cached by the system's Metal compiler cache
// afterwards too). Returns the number of modules queued (0: no archive or already started). Any thread.
uint32_t metal_prewarm_all_modules(MetalBackend &b)
{
    return prewarm_modules(b, true, 3, QOS_CLASS_UTILITY, nil);
}

void metal_pipeline_dynamic_state(MetalBackend &b, const s_gpu_graphics_state &state, MetalPipeline &out)
{
    // depth / stencil tests only with the attachments the state names (an encoder without depth ignores them, but the
    // state's attachment formats are what the pass has)
    s_gpu_graphics_state ds = state;
    if (state.depth_format == k_gpu_format_undefined || !has_depth(state.depth_format))
        ds.depth_test = ds.depth_write = 0;
    const bool stencil = (state.depth_format != k_gpu_format_undefined && has_stencil(state.depth_format)) ||
                         (state.stencil_format != k_gpu_format_undefined && has_stencil(state.stencil_format));
    if (!stencil)
        ds.stencil_test = 0;
    out.depth_stencil = metal_depth_stencil_state(b, ds);
    out.primitive = primitive_type(state.topology);
    out.point_list = state.topology == k_gpu_topology_point_list ? 1u : 0u;
    out.cull = state.cull_mode == k_gpu_cull_front ? MTLCullModeFront
               : state.cull_mode == k_gpu_cull_back ? MTLCullModeBack : MTLCullModeNone;
    // D3D's orientation (gpu_backend.h e_gpu_front_face): Metal's viewport already has D3D's y-down framebuffer and
    // y-up NDC, so the D3D winding holds as it is
    out.winding = state.front_face == k_gpu_front_face_counter_clockwise ? MTLWindingCounterClockwise
                                                                         : MTLWindingClockwise;
    out.fill = state.polygon_mode == k_gpu_polygon_line ? MTLTriangleFillModeLines : MTLTriangleFillModeFill;
    out.depth_bias = state.depth_bias_enable ? state.depth_bias_constant : 0.0f;
    out.depth_slope = state.depth_bias_enable ? state.depth_bias_slope : 0.0f;
    out.stencil_front = ds.stencil_test ? state.stencil_front.reference & 0xffu : 0u;
    out.stencil_back = ds.stencil_test ? state.stencil_back.reference & 0xffu : 0u;
    memcpy(out.blend_constants, state.blend_constants, sizeof(out.blend_constants));
}

namespace {

// ---- the ops ----

void report_once(MetalBackend &b, uint32_t &flag, const char *text)
{
    if (flag++ == 0)
        metal_log(b, "%s", text);
}

// Version 2 (Performance) packs: Metal takes ABI 5 Xenos packs only (caps.shader_module_format, the frontend's pack
// check); these never run on Metal.
gpu_shader op_pack_shader_module(s_gpu_backend *gpu, s_shader_pack *, uint32_t, const char **out_entry)
{
    if (out_entry != nullptr)
        *out_entry = nullptr;
    report_once(metal(gpu), pstate(metal(gpu)).reported_v2, "metal: version 2 shader packs are not supported");
    return GPU_NULL_HANDLE;
}

s_gpu_pipeline *op_pack_graphics_pipeline(s_gpu_backend *gpu, s_shader_pack *, uint32_t, uint32_t,
                                          const s_xenos_vertex_declaration *, const s_gpu_graphics_state *)
{
    report_once(metal(gpu), pstate(metal(gpu)).reported_v2, "metal: version 2 shader packs are not supported");
    return nullptr;
}

s_gpu_pipeline *op_pack_compute_pipeline(s_gpu_backend *gpu, s_shader_pack *, uint32_t)
{
    report_once(metal(gpu), pstate(metal(gpu)).reported_v2, "metal: version 2 shader packs are not supported");
    return nullptr;
}

// A Xenos module: its MetalShaderModule (the function specialized with alpha_test_enable false; layouts and the
// alpha-tested specialization come later). Cached by module index for the pack, by hash for the backend's life.
gpu_shader op_pack_xenos_module(s_gpu_backend *gpu, s_shader_pack *pack, uint32_t index)
{
    MetalBackend &b = metal(gpu);
    if (shader_pack_version(pack) != SHADER_PACK_VERSION_XENOS || index >= shader_pack_module_count(pack))
        return GPU_NULL_HANDLE;
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    if (s.pack != pack) {
        s.pack = pack;
        s.pack_modules.assign(shader_pack_module_count(pack), nullptr);
    }
    MetalShaderModule *m = s.pack_modules[index];
    os_unfair_lock_unlock(&s.lock);
    if (m != nullptr)
        return module_usable(b, *m) ? (gpu_shader)(void *)m : GPU_NULL_HANDLE;
    const uint64_t hash = shader_pack_module_hash(pack, index);
    if (index == shader_pack_xenos_helper(pack, 1)) {
        // the tessellation control helper has no Metal stage (the MSL archive leaves it out): a placeholder the
        // tessellated pipelines accept, whose work the backend's factor kernel does (metal_commands.mm)
        os_unfair_lock_lock(&s.lock);
        MetalShaderModule *&helper = s.modules[hash];
        if (helper == nullptr) {
            helper = new MetalShaderModule{};
            helper->hash = hash;
            helper->tess_helper = 1;
        }
        m = helper;
        if (s.pack == pack && index < s.pack_modules.size())
            s.pack_modules[index] = m;
        os_unfair_lock_unlock(&s.lock);
        module_load(s, hash).state.store(1, std::memory_order_release); // usable; never compiled
        return (gpu_shader)(void *)m;
    }
    m = module_for_hash(b, hash);
    if (m == nullptr) {
        os_unfair_lock_lock(&s.lock);
        auto found = s.modules.find(hash);
        m = found != s.modules.end() ? found->second : nullptr;
        os_unfair_lock_unlock(&s.lock);
    }
    os_unfair_lock_lock(&s.lock);
    if (s.pack == pack && index < s.pack_modules.size())
        s.pack_modules[index] = m;
    os_unfair_lock_unlock(&s.lock);
    return m != nullptr && module_usable(b, *m) ? (gpu_shader)(void *)m : GPU_NULL_HANDLE;
}

void op_pack_release(s_gpu_backend *gpu)
{
    MetalPipelineState &s = pstate(metal(gpu));
    os_unfair_lock_lock(&s.lock);
    s.pack = nullptr;
    s.pack_modules.clear();
    os_unfair_lock_unlock(&s.lock);
}

// ---- the pipeline workers ----

bool pipeline_writes_color(const PsoKey &key)
{
    if (key.fragment == 0)
        return false;
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++)
        if (key.color_formats[i] != 0 && key.blend[i][7] != 0)
            return true;
    return false;
}

// Builds a render job's state (any thread; the workers, or the draw thread with HALO3_METAL_ASYNC_PIPELINES=0): the
// modules' libraries and specializations, the vertex variant the stage interface needs, the pipeline (with
// reflection the first time a module is used: its argument layouts).
id<MTLRenderPipelineState> build_render(MetalBackend &b, PsoJob &job)
{
    MetalPipelineState &s = pstate(b);
    MetalShaderModule *vs = job.vs, *ps = job.ps;
    if (!module_ensure(b, *vs) || (ps != nullptr && !module_ensure(b, *ps)))
        return nil;
    if (vs->type != MTLFunctionTypeVertex || (ps != nullptr && ps->type != MTLFunctionTypeFragment))
        return nil;
    const PsoKey &key = job.key;
    // the stage interface: what the fragment function reads that the vertex function does not write
    uint32_t variant = 0;
    if (ps != nullptr && vs->locations != ~0u && ps->locations != ~0u)
        variant = ps->locations & ~vs->locations;
    if (key.topology_class == (uint32_t)MTLPrimitiveTopologyClassPoint && vs->interface_known &&
        vs->locations != ~0u && !vs->writes_point_size)
        variant |= 1u << 31;
    id<MTLFunction> fragment = ps != nullptr ? module_function(b, *ps, key.alpha_test) : nil;
    for (uint32_t attempt = 0; attempt < 2; attempt++) {
        const uint32_t padded = variant & 0x7fffffffu, point_size = variant >> 31;
        id<MTLFunction> vertex = job.layout != nullptr ? fixed_vertex_function(b, *vs, *job.layout, padded, point_size)
                                 : variant != 0 ? vertex_variant(b, *vs, padded, point_size) : vs->function;
        if (vertex == nil)
            return nil;
        MTLRenderPipelineDescriptor *d = pso_descriptor(key, vertex, fragment);
        if (job.layout != nullptr)
            d.vertexDescriptor = metal_vertex_descriptor(*job.layout);
        if (vs->tess_eval) {
            // the Xenos tessellator as the translated TES declares it (xenos_spirv translate.odin: Triangles,
            // SpacingFractionalEven, VertexOrderCw; Xenia: continuous / adaptive), one factor set a patch from the
            // factor kernel (metal_commands.mm), no control points (the shader fetches its corners by patch index).
            // Winding: SPIR-V's VertexOrderCw is clockwise in Vulkan's upper-left (y-down) domain; Metal measures its
            // output winding the other way round (MoltenVK reverses it too), so the TES's Cw is Metal's
            // CounterClockwise. With Clockwise the tessellated triangles came out mirrored against the pipeline's
            // front face: the water's cull mode dropped every patch but the wave faces that flip (thin stripes).
            d.tessellationPartitionMode = MTLTessellationPartitionModeFractionalEven;
            d.tessellationFactorStepFunction = MTLTessellationFactorStepFunctionPerPatch;
            d.tessellationOutputWindingOrder = MTLWindingCounterClockwise;
            d.tessellationControlPointIndexType = MTLTessellationControlPointIndexTypeNone;
            d.tessellationFactorFormat = MTLTessellationFactorFormatHalf;
            d.tessellationFactorScaleEnabled = NO;
            d.maxTessellationFactor = 64; // Apple GPUs on macOS; the Xenos levels stop at 15 + 1
        }
        d.binaryArchives = s.lookups;
        os_unfair_lock_lock(&s.lock);
        const bool reflect = !vs->layouts_known || (ps != nullptr && !ps->layouts_known);
        os_unfair_lock_unlock(&s.lock);
        NSError *error = nil;
        MTLAutoreleasedRenderPipelineReflection reflection = nil;
        const MTLPipelineOption options = reflect ? MTLPipelineOptionBindingInfo | MTLPipelineOptionBufferTypeInfo
                                                  : MTLPipelineOptionNone;
        // Only a successful fail-on-miss lookup is a hit. On any error retry the regular creation path,
        // including normal interface-variant recovery and reflection.
        id<MTLRenderPipelineState> pso = nil;
        if (s.lookups != nil)
            pso = [b.device newRenderPipelineStateWithDescriptor:d
                                                         options:options | MTLPipelineOptionFailOnBinaryArchiveMiss
                                                      reflection:reflect ? &reflection : nullptr error:nil];
        const bool hit = pso != nil;
        if (!hit)
            pso = [b.device newRenderPipelineStateWithDescriptor:d options:options
                                                      reflection:reflect ? &reflection : nullptr error:&error];
        if (pso != nil) {
            if (reflect) {
                os_unfair_lock_lock(&s.lock);
                if (!vs->layouts_known)
                    fill_layouts(*vs, reflection.vertexBindings);
                if (ps != nullptr && !ps->layouts_known)
                    fill_layouts(*ps, reflection.fragmentBindings);
                os_unfair_lock_unlock(&s.lock);
            }
            // pipelines without a color-writing fragment stage go to their own archive: Metal may refuse to pack
            // them ("expecting 'fragment' stage"), which must not cost the other archive its pipelines
            archive_add(b, pipeline_writes_color(key) ? 0u : 1u, d, hit);
            return pso;
        }
        const uint32_t missing = mismatched_locations(error);
        if (attempt == 0 && missing != 0 && (missing & ~(variant & 0x7fffffffu)) != 0) {
            variant |= missing; // the fragment function's source was not at hand: the error names what is missing
            continue;
        }
        metal_log(b, "metal: render pipeline %016llx / %016llx: %s", (unsigned long long)key.vertex,
                  (unsigned long long)key.fragment,
                  error != nil ? error.localizedDescription.UTF8String : "unknown error");
        return nil;
    }
    return nil;
}

id<MTLComputePipelineState> build_compute(MetalBackend &b, PsoJob &job)
{
    MetalPipelineState &s = pstate(b);
    MetalShaderModule *cs = job.vs;
    if (!module_ensure(b, *cs) || cs->type != MTLFunctionTypeKernel)
        return nil;
    MTLComputePipelineDescriptor *d = [MTLComputePipelineDescriptor new];
    d.computeFunction = cs->function;
    d.binaryArchives = s.lookups;
    os_unfair_lock_lock(&s.lock);
    const bool reflect = !cs->layouts_known;
    os_unfair_lock_unlock(&s.lock);
    NSError *error = nil;
    MTLAutoreleasedComputePipelineReflection reflection = nil;
    const MTLPipelineOption options = reflect ? MTLPipelineOptionBindingInfo | MTLPipelineOptionBufferTypeInfo
                                              : MTLPipelineOptionNone;
    id<MTLComputePipelineState> state = nil;
    if (s.lookups != nil)
        state = [b.device newComputePipelineStateWithDescriptor:d
                                                       options:options | MTLPipelineOptionFailOnBinaryArchiveMiss
                                                    reflection:reflect ? &reflection : nullptr error:nil];
    const bool hit = state != nil;
    if (!hit)
        state = [b.device newComputePipelineStateWithDescriptor:d options:options
                                                    reflection:reflect ? &reflection : nullptr error:&error];
    if (state == nil) {
        metal_log(b, "metal: compute pipeline %016llx: %s", (unsigned long long)cs->hash,
                  error != nil ? error.localizedDescription.UTF8String : "unknown error");
        return nil;
    }
    if (reflect) {
        os_unfair_lock_lock(&s.lock);
        if (!cs->layouts_known)
            fill_layouts(*cs, reflection.bindings);
        os_unfair_lock_unlock(&s.lock);
    }
    archive_add(b, 0, d, hit);
    return state;
}

// A waiting pipeline gets its job's state: layouts first, a release fence, then the render state the draw thread
// tests (metal_commands.mm prepare_draw skips a pipeline whose render is nil). Caller holds the lock.
void publish(PsoJob &job, MetalPipeline &p)
{
    p.layouts[0][0] = layout_of(job.vs, 0);
    p.layouts[0][1] = layout_of(job.vs, 1);
    p.layouts[1][0] = layout_of(job.ps, 0);
    p.layouts[1][1] = layout_of(job.ps, 1);
    id<MTLRenderPipelineState> render = job.render;
    std::atomic_thread_fence(std::memory_order_release);
    p.render = render;
}

void run_job(MetalBackend &b, PsoJob &job)
{
    MetalPipelineState &s = pstate(b);
    const uint64_t started = metal_now_ns();
    bool ok;
    @autoreleasepool {
        if (job.key.topology_class == k_module_key) {
            ok = module_ensure(b, *job.vs);
        } else if (job.key.topology_class == k_compute_key) {
            job.compute = build_compute(b, job);
            ok = job.compute != nil;
        } else {
            job.render = build_render(b, job);
            ok = job.render != nil;
        }
    }
    const uint64_t now = metal_now_ns();
    const bool module_only = job.key.topology_class == k_module_key;
    if (ok && !module_only) {
        b.pipelines_created.fetch_add(1);
        if (!job.from_list)
            keys_append(b, job.key, job.layout);
    }
    os_unfair_lock_lock(&s.lock);
    for (MetalPipeline *p : job.waiters) {
        if (ok)
            publish(job, *p);
        s.pending.erase(p);
    }
    const bool deferred = !job.waiters.empty();
    job.waiters.clear();
    job.state.store(ok ? k_job_ready : k_job_failed, std::memory_order_release);
    if (!module_only)
        ok ? s.built++ : s.failed++;
    if (job.from_list) {
        s.prewarm_finished++;
        if (ok)
            s.prewarm_built++;
    }
    bool drained = false;
    uint32_t built = s.built, deferred_total = s.deferred, waited = s.waited, prewarm_built = s.prewarm_built,
             prewarm_queued = s.prewarm_queued;
    double waited_ms = (double)s.waited_ns * 1e-6, max_wait_ms = (double)s.max_wait_ns * 1e-6;
    double demand_ms = 0.0;
    if (job.urgent && s.demand_outstanding != 0 && --s.demand_outstanding == 0) {
        drained = true;
        demand_ms = (double)(now - s.demand_started_ns) * 1e-6;
    }
    const bool prewarm_done = !s.prewarm_reported && s.prewarm_queued != 0 && s.prewarm_finished == s.prewarm_queued;
    if (prewarm_done)
        s.prewarm_reported = 1;
    os_unfair_lock_unlock(&s.lock);
    dispatch_group_leave(job.done);
    const double ms = (double)(now - started) * 1e-6;
    if (b.stats_log && ms > 30.0 && !module_only)
        metal_log(b, "metal: %s pipeline %016llx / %016llx built in %.1f ms on a worker%s",
                  job.key.topology_class == k_compute_key ? "compute" : "render", (unsigned long long)job.key.vertex,
                  (unsigned long long)job.key.fragment, ms, deferred ? " (its draws were skipped meanwhile)" : "");
    if (drained)
        archive_flush(b, 8);
    if (b.stats_log && drained)
        metal_log(b, "metal: pipeline workers idle after %.0f ms: %u built, %u deferred (draws skipped until ready), "
                     "%u waited for (%.1f ms, worst %.2f ms), prewarm %u/%u",
                  demand_ms, built, deferred_total, waited, waited_ms, max_wait_ms, prewarm_built, prewarm_queued);
    if (prewarm_done)
        metal_log(b, "metal: prewarmed %u of %u pipelines and libraries in %.0f ms", prewarm_built, prewarm_queued,
                  (double)(now - s.prewarm_started_ns) * 1e-6);
}

// Menu pipelines can arrive after the archive scan. Leave speculative vertex libraries until last.
void worker_loop(MetalBackend &b)
{
    MetalPipelineState &s = *b.pipeline_state;
    for (;;) {
        os_unfair_lock_lock(&s.lock);
        PsoJob *job = nullptr;
        if (!s.prewarm_cancel.load()) {
            auto &q = !s.urgent_queue.empty() ? s.urgent_queue :
                      !s.prewarm_queue.empty() ? s.prewarm_queue : s.library_queue;
            if (!q.empty()) {
                job = q.front();
                q.pop_front();
                job->state.store(k_job_running);
            }
        }
        if (job == nullptr) {
            s.workers--;
            os_unfair_lock_unlock(&s.lock);
            return;
        }
        os_unfair_lock_unlock(&s.lock);
        run_job(b, *job);
    }
}

// Caller holds the lock: one more worker when the pool has room.
void workers_wake(MetalBackend &b, MetalPipelineState &s)
{
    if (s.workers >= s.worker_limit || s.prewarm_cancel.load())
        return;
    s.workers++;
    MetalBackend *backend = &b;
    dispatch_group_async(s.prewarm_group, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        worker_loop(*backend);
    });
}

// The job of `key`, made (and queued) when new; an urgent request moves a queued prewarm job to the front. Caller
// holds the lock.
PsoJob *job_for(MetalBackend &b, MetalPipelineState &s, const PsoKey &key, MetalShaderModule *vs,
                          MetalShaderModule *ps, bool urgent, bool from_list)
{
    auto found = s.jobs.find(key);
    PsoJob *job = found != s.jobs.end() ? found->second : nullptr;
    if (job == nullptr) {
        job = new PsoJob{};
        job->key = key;
        job->vs = vs;
        job->ps = ps;
        job->urgent = urgent ? 1u : 0u;
        job->from_list = from_list ? 1u : 0u;
        job->queued_ns = metal_now_ns();
        dispatch_group_enter(job->done);
        s.jobs.emplace(key, job);
        if (urgent) {
            if (s.demand_outstanding++ == 0)
                s.demand_started_ns = job->queued_ns;
            s.urgent_queue.push_back(job);
        } else if (key.topology_class == k_module_key) {
            s.library_queue.push_back(job);
        } else {
            s.prewarm_queue.push_back(job);
        }
        workers_wake(b, s);
    } else if (urgent && !job->urgent) {
        job->urgent = 1;
        if (job->state.load() == k_job_queued) {
            for (auto i = s.prewarm_queue.begin(); i != s.prewarm_queue.end(); ++i)
                if (*i == job) {
                    s.prewarm_queue.erase(i);
                    s.urgent_queue.push_back(job);
                    if (s.demand_outstanding++ == 0)
                        s.demand_started_ns = metal_now_ns();
                    workers_wake(b, s);
                    break;
                }
        }
    }
    return job;
}

// Runs a job on this thread when no worker has taken it yet; otherwise waits for it. The job is then done.
void job_finish_here(MetalBackend &b, MetalPipelineState &s, PsoJob *job)
{
    os_unfair_lock_lock(&s.lock);
    bool mine = false;
    if (job->state.load() == k_job_queued) {
        std::deque<PsoJob *> &q = job->urgent ? s.urgent_queue : s.prewarm_queue;
        for (auto i = q.begin(); i != q.end(); ++i)
            if (*i == job) {
                q.erase(i);
                mine = true;
                break;
            }
        if (mine)
            job->state.store(k_job_running);
    }
    os_unfair_lock_unlock(&s.lock);
    if (mine)
        run_job(b, *job);
    else
        dispatch_group_wait(job->done, DISPATCH_TIME_FOREVER);
}

const MetalVertexLayout *listed_layout(const MetalPipelineState &s, const PsoKey &key)
{
    const auto found = s.vertex_layouts.find(key.layout);
    return key.layout != 0 && found != s.vertex_layouts.end() ? &found->second : nullptr;
}

bool queue_prewarm(MetalBackend &b, MetalPipelineState &s, const PsoKey &key, MetalShaderModule *vs, MetalShaderModule *ps)
{
    os_unfair_lock_lock(&s.lock);
    const bool fresh = s.jobs.find(key) == s.jobs.end();
    if (fresh) {
        job_for(b, s, key, vs, ps, false, true)->layout = listed_layout(s, key);
        s.prewarm_queued++;
    }
    os_unfair_lock_unlock(&s.lock);
    return fresh;
}

bool is_wanted_layout(const MetalPipelineState &s, const PsoKey &key)
{
    if (key.layout == 0)
        return true;
    const MetalVertexLayout *layout = listed_layout(s, key);
    if (layout == nullptr || s.vertex_fetch == VertexFetch::generic)
        return false;
    return layout->native == 0 || s.vertex_fetch == VertexFetch::native;
}

// The background work queued at start (behind every draw's request; HALO3_METAL_KEY_PREWARM=0: none): the compute
// pipelines of the archive's kernels (a dispatch always waits for its pipeline), the pipelines of the key list (the
// last runs' pipelines), then the libraries of the archive's vertex modules (shared by many pipelines).
void prewarm_start(MetalBackend &b, MetalPipelineState &s)
{
    if (s.queue == nullptr)
        return;
    std::vector<PsoKey> keys = keys_read(s);
    vertex_layouts_read(s);
    if (!keys.empty()) {
        // the listed keys are known to the appender (not written again)
        auto *listed = new std::vector<PsoKey>(keys);
        MetalBackend *backend = &b;
        dispatch_async(s.queue, ^{
            for (const PsoKey &k : *listed)
                backend->pipeline_state->keys_listed.insert(k);
            delete listed;
        });
    }
    // The appender must also know old keys when prewarming is disabled.
    if (!s.key_prewarm)
        return;
    std::vector<uint64_t> kernels, vertex;
    os_unfair_lock_lock(&s.lock);
    for (uint32_t i = 0; i < s.archive_count; i++) {
        const uint8_t *e = s.archive_entries + (size_t)i * k_msl_entry;
        const uint32_t stage = rd32(e + 24);
        if (stage == 5)
            kernels.push_back(rd64(e));
        else if (stage == 0)
            vertex.push_back(rd64(e));
    }
    os_unfair_lock_unlock(&s.lock);
    s.prewarm_started_ns = metal_now_ns();
    uint32_t queued = 0, modules = 0;
    for (uint64_t hash : kernels) {
        if (MetalShaderModule *cs = module_for_hash(b, hash)) {
            PsoKey key = {};
            key.vertex = hash;
            key.topology_class = k_compute_key;
            queued += queue_prewarm(b, s, key, cs, nullptr) ? 1u : 0u;
        }
    }
    for (const PsoKey &key : keys) {
        if (key.topology_class == k_module_key)
            continue;
        MetalShaderModule *vs = module_for_hash(b, key.vertex);
        MetalShaderModule *ps = key.fragment != 0 ? module_for_hash(b, key.fragment) : nullptr;
        const MTLFunctionType stage = key.topology_class == k_compute_key ? MTLFunctionTypeKernel : MTLFunctionTypeVertex;
        if (!vs || vs->type != stage || (key.fragment && (!ps || ps->type != MTLFunctionTypeFragment)) ||
            !is_wanted_layout(s, key))
            continue;
        queued += queue_prewarm(b, s, key, vs, ps) ? 1u : 0u;
    }
    for (uint64_t hash : vertex) {
        if (MetalShaderModule *vs = module_for_hash(b, hash)) {
            PsoKey key = {};
            key.vertex = hash;
            key.topology_class = k_module_key;
            modules += queue_prewarm(b, s, key, vs, nullptr) ? 1u : 0u;
        }
    }
    metal_log(b, "metal: prewarming %u pipelines (%zu listed in %s, %zu kernels) and %u vertex libraries in the "
                 "background", queued, keys.size(), s.keys_url.path.UTF8String, kernels.size(), modules);
}

int op_xenos_layout(s_gpu_backend *gpu, s_shader_pack *pack, s_gpu_xenos_layout *out)
{
    MetalBackend &b = metal(gpu);
    if (shader_pack_version(pack) != SHADER_PACK_VERSION_XENOS) {
        metal_log(b, "metal: the Xenos layout needs a version 3 (SPIR-V) Xenos pack");
        return 0;
    }
    if (shader_pack_xenos_abi_version(pack) != XE_ABI_VERSION) {
        metal_log(b, "metal: Xenos ABI %u packs are not supported (Metal runs ABI %u: shaderpack --xenos-abi 5)",
                  shader_pack_xenos_abi_version(pack), XE_ABI_VERSION);
        return 0;
    }
    MetalPipelineState &s = pstate(b);
    os_unfair_lock_lock(&s.lock);
    find_libraries(b, s);
    find_sources(b, s);
    const bool any = s.explicit_library != nil || s.archive_count != 0 || s.libraries.count != 0 ||
                     s.source_dirs.count != 0;
    const bool first = s.queue == nullptr;
    os_unfair_lock_unlock(&s.lock);
    if (!any && metal_fallback_library(b) == nil)
        metal_log(b, "metal: no Xenos shader library: set HALO3_METAL_MSL_ARCHIVE (an H3MS archive) or "
                     "HALO3_METAL_LIBRARY (a metallib); every draw will be skipped");
    archive_open(b, s);
    if (first) {
        metal_log(b, "metal: pipelines are built by %u workers (%s)", s.worker_limit,
                  s.async ? "draws skip a pipeline not ready within the frame's wait budget" : "draws wait for them");
        prewarm_start(b, s);
    }
    const char *prewarm = getenv("HALO3_METAL_PREWARM");
    if (prewarm != nullptr && strcmp(prewarm, "0") != 0) {
        metal_prewarm_all_modules(b);
    } else if (first && s.key_prewarm) {
        // the first run of this executable on this OS: every module once into the system's shader cache, one at a
        // time at background QoS (so the boot and the draws' compiles keep the CPU; minutes, resumed cheaply by the
        // next run when quit before), so later pipelines (new maps, effects) find their libraries compiled
        const char *warm = getenv("HALO3_METAL_WARM_CACHE");
        NSURL *marker = warm != nullptr && strcmp(warm, "0") == 0 ? nil : warm_marker_url(s);
        if (marker != nil && ![NSFileManager.defaultManager fileExistsAtPath:marker.path])
            prewarm_modules(b, false, 1, QOS_CLASS_BACKGROUND, marker);
    }
    out->layout = (gpu_pipeline_layout)k_metal_pipeline_layout_xenos;
    out->constants = (gpu_bind_layout)k_metal_bind_layout_constants;
    out->textures = (gpu_bind_layout)k_metal_bind_layout_textures;
    return 1;
}

// Waits for a draw's job within what is left of the frame's wait budget (all of it with HALO3_METAL_ASYNC_PIPELINES=0:
// then the draw thread builds the pipeline itself when no worker has started it). True when the job is done.
bool job_wait(MetalBackend &b, MetalPipelineState &s, PsoJob *job)
{
    if (job->state.load(std::memory_order_acquire) >= k_job_ready)
        return true;
    const uint64_t started = metal_now_ns();
    if (!s.async) {
        job_finish_here(b, s, job);
    } else {
        if (s.budget_serial != b.frame_serial) {
            s.budget_serial = b.frame_serial;
            s.budget_used_ns = 0;
        }
        const uint64_t left = s.budget_used_ns < s.wait_budget_ns ? s.wait_budget_ns - s.budget_used_ns : 0;
        if (left == 0)
            return false;
        dispatch_group_wait(job->done, dispatch_time(DISPATCH_TIME_NOW, (int64_t)left));
    }
    const uint64_t waited = metal_now_ns() - started;
    s.budget_used_ns += waited; // the draw thread's own
    b.pipeline_wait_ns += waited;
    const bool done = job->state.load(std::memory_order_acquire) >= k_job_ready;
    os_unfair_lock_lock(&s.lock);
    s.waited++;
    s.waited_ns += waited;
    s.max_wait_ns = waited > s.max_wait_ns ? waited : s.max_wait_ns;
    os_unfair_lock_unlock(&s.lock);
    return done;
}

s_gpu_pipeline *op_graphics_pipeline_create_stages(s_gpu_backend *gpu, const s_gpu_shader_stage *stages,
                                                   uint32_t stage_count, gpu_pipeline_layout layout,
                                                   const s_gpu_graphics_state *state, uint32_t)
{
    MetalBackend &b = metal(gpu);
    MetalPipelineState &s = pstate(b);
    MetalShaderModule *vs = nullptr, *ps = nullptr, *tes = nullptr;
    for (uint32_t i = 0; i < stage_count; i++) {
        switch (stages[i].stage) {
        case k_gpu_stage_vertex: vs = shader_module(stages[i].module); break;
        case k_gpu_stage_fragment: ps = shader_module(stages[i].module); break;
        case k_gpu_stage_tess_eval: tes = shader_module(stages[i].module); break;
        case k_gpu_stage_tess_control: break; // the helper placeholder: the factor kernel does its work
        default:
            // caps.geometry is 0: the frontend does not ask for geometry stages
            report_once(b, s.reported_stages, "metal: geometry stages are not supported (pipeline skipped)");
            return nullptr;
        }
    }
    if (tes != nullptr) {
        // tess_vs -> tess_tcs -> TES (vulkan_device.cpp k_xe_pipeline_tessellated): the TES is Metal's post-tessellation
        // vertex function; the helper vertex shader's work (factor + 1, clamped, byte order) is the factor kernel's
        if (!tes->tess_eval) {
            report_once(b, s.reported_stages, "metal: a tessellation evaluation stage that is no post-tessellation "
                                              "vertex function (pipeline skipped)");
            return nullptr;
        }
        vs = tes;
    } else if (vs != nullptr && (vs->tess_eval || vs->tess_helper)) {
        return nullptr;
    }
    if (vs == nullptr || !module_usable(b, *vs) || (ps != nullptr && !module_usable(b, *ps)) ||
        layout != (gpu_pipeline_layout)k_metal_pipeline_layout_xenos)
        return nullptr;
    // xe_state: fragcoord_offset[0] carries alpha_test_enable (specialization constant 0) for Xenos pipelines
    PsoKey key = {};
    key.vertex = vs->hash;
    key.fragment = ps != nullptr ? ps->hash : 0;
    key.alpha_test = ps != nullptr && state->fragcoord_offset[0] != 0 ? 1u : 0u;
    pso_key(b, *state, key);
    os_unfair_lock_lock(&s.lock);
    PsoJob *job = job_for(b, s, key, vs, ps, true, false);
    os_unfair_lock_unlock(&s.lock);
    const bool done = job_wait(b, s, job);
    if (done && job->state.load(std::memory_order_acquire) == k_job_failed)
        return nullptr;
    MetalPipeline *p = new (std::nothrow) MetalPipeline{};
    if (p == nullptr)
        return nullptr;
    p->bind_point = k_gpu_bind_graphics;
    metal_pipeline_dynamic_state(b, *state, *p);
    p->tessellated = vs->tess_eval;
    p->hashes[0] = vs->hash;
    p->hashes[1] = ps != nullptr ? ps->hash : 0;
    p->job = job;
    os_unfair_lock_lock(&s.lock);
    const uint32_t now = job->state.load(std::memory_order_acquire);
    if (now == k_job_ready) {
        publish(*job, *p);
    } else if (now != k_job_failed) {
        // not ready within the budget: draws with it are skipped until the worker publishes its state
        job->waiters.push_back(p);
        s.pending.emplace(p, job);
        s.deferred++;
    }
    os_unfair_lock_unlock(&s.lock);
    if (now == k_job_failed) {
        delete p;
        return nullptr;
    }
    return reinterpret_cast<s_gpu_pipeline *>(p);
}

uint32_t native_stream_mask(const MetalVertexLayout &layout)
{
    uint32_t streams = 0;
    for (uint32_t k = 0; k < k_metal_vertex_elements; k++)
        if ((layout.native & (1u << k)) != 0)
            streams |= 1u << (layout.element[k].element.stream & 15u);
    return streams;
}

const PsoJob *fixed_job(MetalBackend &b, const PsoJob &generic, const MetalVertexLayout &layout)
{
    MetalPipelineState &s = pstate(b);
    PsoKey key = generic.key;
    key.layout = vertex_layout_hash(layout);
    if (!key.layout || !metal_valid_vertex_layout(layout))
        return nullptr;
    os_unfair_lock_lock(&s.lock);
    const MetalVertexLayout &interned = s.vertex_layouts.emplace(key.layout, layout).first->second;
    PsoJob *job = nullptr;
    if (memcmp(&interned, &layout, sizeof(layout)) == 0) {
        job = job_for(b, s, key, generic.vs, generic.ps, false, false);
        if (job->layout == nullptr)
            job->layout = &interned;
    }
    os_unfair_lock_unlock(&s.lock);
    return job;
}

FixedLookup fixed_lookup(MetalBackend &b, const PsoJob &generic, const MetalVertexInput &input)
{
    const MetalShaderModule &vs = *generic.vs;
    MetalVertexLayout layout = metal_vertex_layout(*input.fetch, vs.fixed_elements);
    layout.native = metal_native_elements(layout, *input.fetch, vs.native_elements, input.vertex_end);
    FixedLookup lookup;
    lookup.generic = &generic;
    lookup.fixed = fixed_job(b, generic, layout);
    lookup.generation = input.generation;
    lookup.vertex_end = input.vertex_end;
    lookup.native = layout.native;
    lookup.native_streams = native_stream_mask(layout);
    return lookup;
}

bool is_current_lookup(const FixedLookup &lookup, const PsoJob &generic, const MetalVertexInput &input)
{
    if (lookup.generic != &generic || input.generation == 0 || lookup.generation != input.generation)
        return false;
    const bool proves_shorter_draws = input.vertex_end != 0 && lookup.native == generic.vs->native_elements;
    return lookup.vertex_end == input.vertex_end || (proves_shorter_draws && input.vertex_end < lookup.vertex_end);
}

// Always waited for (a memexport dispatch skipped would lose the memory it writes): built here when no worker has
// started it (a prewarmed kernel is ready).
gpu_pipeline_handle op_compute_pipeline_create_handle(s_gpu_backend *gpu, gpu_shader module, const char *,
                                                      gpu_pipeline_layout)
{
    MetalBackend &b = metal(gpu);
    MetalShaderModule *cs = shader_module(module);
    if (cs == nullptr || !module_usable(b, *cs) || cs->type != MTLFunctionTypeKernel)
        return GPU_NULL_HANDLE;
    MetalPipelineState &s = pstate(b);
    PsoKey key = {};
    key.vertex = cs->hash;
    key.topology_class = k_compute_key;
    os_unfair_lock_lock(&s.lock);
    PsoJob *job = job_for(b, s, key, cs, nullptr, true, false);
    os_unfair_lock_unlock(&s.lock);
    const uint64_t started = b.history ? metal_now_ns() : 0;
    job_finish_here(b, s, job);
    if (started)
        b.pipeline_wait_ns += metal_now_ns() - started;
    if (job->state.load(std::memory_order_acquire) != k_job_ready)
        return GPU_NULL_HANDLE;
    MetalPipelineHandle *h = new (std::nothrow) MetalPipelineHandle{};
    if (h == nullptr)
        return GPU_NULL_HANDLE;
    h->compute = job->compute;
    os_unfair_lock_lock(&s.lock);
    h->layouts[0] = layout_of(cs, 0);
    h->layouts[1] = layout_of(cs, 1);
    os_unfair_lock_unlock(&s.lock);
    return (gpu_pipeline_handle)(void *)h;
}

s_gpu_pipeline *op_pipeline_adopt(s_gpu_backend *, gpu_pipeline_handle handle, gpu_pipeline_layout, uint32_t bind_point)
{
    MetalPipelineHandle *h = reinterpret_cast<MetalPipelineHandle *>(handle);
    if (h == nullptr || bind_point != k_gpu_bind_compute)
        return nullptr; // render pipelines are never bare handles (no pipeline libraries)
    MetalPipeline *p = new (std::nothrow) MetalPipeline{};
    if (p == nullptr)
        return nullptr;
    p->bind_point = k_gpu_bind_compute;
    p->compute = h->compute;
    p->layouts[0][0] = h->layouts[0];
    p->layouts[0][1] = h->layouts[1];
    p->threads = k_metal_compute_threads;
    delete h;
    return reinterpret_cast<s_gpu_pipeline *>(p);
}

// A pipeline still waiting for its job is taken off the job first (the worker would publish into it).
void op_pipeline_destroy(s_gpu_backend *gpu, s_gpu_pipeline *pipeline)
{
    MetalPipeline *p = metal_pipeline(pipeline);
    if (p == nullptr)
        return;
    if (metal(gpu).pipeline_state == nullptr) {
        delete p;
        return;
    }
    MetalPipelineState &s = *metal(gpu).pipeline_state;
    os_unfair_lock_lock(&s.lock);
    auto found = s.pending.find(p);
    if (found != s.pending.end()) {
        std::vector<MetalPipeline *> &w = found->second->waiters;
        for (auto i = w.begin(); i != w.end(); ++i)
            if (*i == p) {
                w.erase(i);
                break;
            }
        s.pending.erase(found);
    }
    os_unfair_lock_unlock(&s.lock);
    delete p;
}

gpu_bind_layout op_pipeline_bind_layout(const s_gpu_backend *, const s_gpu_pipeline *pipeline, uint32_t set)
{
    if (pipeline == nullptr || !metal_pipeline(pipeline)->xenos)
        return GPU_NULL_HANDLE;
    return set == XE_SET_CONSTANTS ? (gpu_bind_layout)k_metal_bind_layout_constants
           : set == XE_SET_TEXTURES ? (gpu_bind_layout)k_metal_bind_layout_textures : GPU_NULL_HANDLE;
}

uint32_t op_pipeline_vertex_streams(const s_gpu_backend *, const s_gpu_pipeline *) { return 0; }

// caps.pipeline_library 0: no parts are made; the frontend builds whole pipelines (graphics_pipeline_create_stages).
gpu_pipeline_handle op_pipeline_library_vertex_input(s_gpu_backend *, const s_gpu_graphics_state *, uint32_t)
{
    return GPU_NULL_HANDLE;
}
gpu_pipeline_handle op_pipeline_library_pre_rasterization(s_gpu_backend *, const s_gpu_shader_stage *, uint32_t,
                                                          gpu_pipeline_layout, const s_gpu_graphics_state *, uint32_t)
{
    return GPU_NULL_HANDLE;
}
gpu_pipeline_handle op_pipeline_library_fragment_shader(s_gpu_backend *, gpu_shader, gpu_pipeline_layout, uint32_t)
{
    return GPU_NULL_HANDLE;
}
gpu_pipeline_handle op_pipeline_library_fragment_output(s_gpu_backend *, const s_gpu_graphics_state *)
{
    return GPU_NULL_HANDLE;
}
// Also how the frontend drops a compute handle it did not adopt (xe_compute_pipeline).
void op_pipeline_library_destroy(s_gpu_backend *, gpu_pipeline_handle library)
{
    delete reinterpret_cast<MetalPipelineHandle *>(library);
}
s_gpu_pipeline *op_pipeline_link(s_gpu_backend *, const gpu_pipeline_handle[4], gpu_pipeline_layout,
                                 const s_gpu_graphics_state *, uint32_t)
{
    return nullptr;
}
gpu_pipeline_handle op_pipeline_link_handle(s_gpu_backend *, const gpu_pipeline_handle[4], gpu_pipeline_layout, uint32_t)
{
    return GPU_NULL_HANDLE;
}
// A compute handle swapped into a compute pipeline (the old state is kept until the frame is done).
void op_pipeline_replace(s_gpu_backend *gpu, s_gpu_pipeline *pipeline, gpu_pipeline_handle handle)
{
    MetalPipelineHandle *h = reinterpret_cast<MetalPipelineHandle *>(handle);
    MetalPipeline *p = metal_pipeline(pipeline);
    if (h == nullptr || p == nullptr)
        return;
    if (p->bind_point == k_gpu_bind_compute && h->compute != nil) {
        metal_retire_object(metal(gpu), p->compute);
        p->compute = h->compute;
        p->layouts[0][0] = h->layouts[0];
        p->layouts[0][1] = h->layouts[1];
    }
    delete h;
}

// Whole pipelines keyed on the full state (caps.extended_dynamic_state 0, caps.pipeline_library 0).
void op_graphics_state_static_key(const s_gpu_backend *, const s_gpu_graphics_state *state, s_gpu_graphics_state *out)
{
    *out = *state;
}

} // namespace

// Portable records have already been resolved against this shader pack and the device's attachment formats.
// Only share fully matching render states with runtime draws. Missing records still use the usual demand path.
extern "C" int metal_seed_pipeline(s_gpu_backend *gpu, uint64_t vertex, uint64_t fragment,
                                   const s_gpu_graphics_state *state)
{
    MetalBackend &b = metal(gpu);
    MetalPipelineState &s = pstate(b);
    if (!s.key_prewarm || s.queue == nullptr)
        return 0;
    MetalShaderModule *vs = module_for_hash(b, vertex);
    MetalShaderModule *ps = fragment ? module_for_hash(b, fragment) : nullptr;
    if (!vs || vs->type != MTLFunctionTypeVertex || (fragment && (!ps || ps->type != MTLFunctionTypeFragment)))
        return 0;
    PsoKey key = {};
    key.vertex = vertex;
    key.fragment = fragment;
    key.alpha_test = ps && state->fragcoord_offset[0] != 0;
    pso_key(b, *state, key);
    return queue_prewarm(b, s, key, vs, ps);
}


void metal_pipeline_fill_ops(s_gpu_backend_ops &o)
{
    o.pack_shader_module = op_pack_shader_module;
    o.pack_xenos_module = op_pack_xenos_module;
    o.pack_release = op_pack_release;
    o.pack_graphics_pipeline = op_pack_graphics_pipeline;
    o.pack_compute_pipeline = op_pack_compute_pipeline;
    o.xenos_layout = op_xenos_layout;
    o.graphics_pipeline_create_stages = op_graphics_pipeline_create_stages;
    o.compute_pipeline_create_handle = op_compute_pipeline_create_handle;
    o.pipeline_adopt = op_pipeline_adopt;
    o.pipeline_destroy = op_pipeline_destroy;
    o.pipeline_bind_layout = op_pipeline_bind_layout;
    o.pipeline_vertex_streams = op_pipeline_vertex_streams;
    o.pipeline_library_vertex_input = op_pipeline_library_vertex_input;
    o.pipeline_library_pre_rasterization = op_pipeline_library_pre_rasterization;
    o.pipeline_library_fragment_shader = op_pipeline_library_fragment_shader;
    o.pipeline_library_fragment_output = op_pipeline_library_fragment_output;
    o.pipeline_library_destroy = op_pipeline_library_destroy;
    o.pipeline_link = op_pipeline_link;
    o.pipeline_link_handle = op_pipeline_link_handle;
    o.pipeline_replace = op_pipeline_replace;
    o.graphics_state_static_key = op_graphics_state_static_key;
}

bool metal_has_native_elements(const MetalPipeline &pipeline)
{
    return pipeline.job != nullptr && pipeline.job->vs->native_elements != 0;
}

MetalFixedPipeline metal_fixed_pipeline(MetalBackend &b, const MetalPipeline &pipeline, const MetalVertexInput &input)
{
    const PsoJob *generic = pipeline.job;
    if (generic == nullptr || input.fetch == nullptr || generic->vs->fixed_elements == 0)
        return {};
    FixedLookup &lookup =
        pstate(b).fixed_lookups[metal_mixed_hash(input.generation, (uintptr_t)generic) % k_fixed_lookups];
    if (!is_current_lookup(lookup, *generic, input))
        lookup = fixed_lookup(b, *generic, input);
    if (lookup.fixed == nullptr || lookup.fixed->state.load(std::memory_order_acquire) != k_job_ready)
        return {};
    return {lookup.fixed->render, lookup.native_streams};
}

void metal_pipeline_shutdown(MetalBackend &b)
{
    MetalPipelineState *s = b.pipeline_state;
    if (s == nullptr)
        return;
    s->prewarm_cancel.store(1);
    dispatch_group_wait(s->prewarm_group, DISPATCH_TIME_FOREVER); // its blocks (prewarm, workers) use the backend
    if (s->queue != nullptr) {
        MetalBackend *backend = &b;
        dispatch_sync(s->queue, ^{
            MetalPipelineState &q = *backend->pipeline_state;
            for (ArchiveFile &a : q.archives)
                archive_serialize(*backend, q, a);
            if (q.keys_file != nullptr)
                fclose(q.keys_file);
            q.keys_file = nullptr;
        });
    }
    if (b.stats_log)
        metal_log(b, "metal: pipelines: %u built, %u failed, %u deferred, %u waited for (%.1f ms); archives %u + %u "
                     "pipelines added, %u left out",
                  s->built, s->failed, s->deferred, s->waited, (double)s->waited_ns * 1e-6, s->archives[0].recorded,
                  s->archives[1].recorded, s->archives[0].dropped + s->archives[1].dropped);
    for (auto &entry : s->jobs) {
        if (entry.second->state.load() < k_job_ready)
            dispatch_group_leave(entry.second->done); // never run (cancelled): balance the group before it goes
        delete entry.second; // pipelines still waiting keep a nil state (the frontend destroys them)
    }
    s->jobs.clear();
    s->pending.clear();
    for (auto &entry : s->loads)
        delete entry.second;
    s->loads.clear();
    for (auto &entry : s->modules)
        delete entry.second;
    s->modules.clear();
    b.pipeline_state = nullptr;
    delete s;
}
