// port/sdk/d3d: the OpenGL backend of the GPU seam (gpu_backend.h), for GPUs without a usable Vulkan or Direct3D driver.
// OpenGL 3.3 core, or 3.1 / 3.2 with the extensions of k_extensions_31 (Intel HD Graphics 2000 / 3000 on Windows), is the
// least it takes; what later versions add is used where the driver has it (s_gl::has_*). Host C++
// (halo3_gpu): no exceptions, RTTI or dynamic initializers; the C library through gpu_crt.h; the contexts through
// gl_context.h, the driver's functions through gl_mini.h.
//
// What it maps the seam onto:
//   - shaders: the GLSL pack (shaderpack --glsl, glsl.cpp): text the driver compiles. The stages before the rasterizer
//     and the fragment shader are programs of their own (separate shader objects) where the driver has them, else one
//     program per pair. Programs are made on any thread (each worker gets a context of the share group) and their
//     binaries are the pipeline cache;
//   - constant blocks: uniform blocks bound at the frontend's ring offsets; vertex streams: buffer textures; memexport:
//     storage buffers (OpenGL 4.3), else the exporting shader's words drawn as points (export_points);
//   - rectangle lists: the pack's geometry shader (OpenGL 3.2), else every rectangle an instance of a strip whose vertex
//     shader runs for its three corners (draw_rectangles);
//   - tessellation: OpenGL 4.0's, else every patch as an instance of one grid (k_patch_segments);
//   - upload and readback buffers: mapped for good (buffer storage), else a CPU copy sent or fetched by ranges;
//   - pipelines: all fixed-function state is set per draw, so pipelines differ only by their shaders
//     (caps.dynamic_draw_state, graphics_state_static_key);
//   - the compute helpers and scaling copies: full-screen draws.
// Orientation: row 0 of every image is Direct3D's top row. The shaders flip y (glsl.cpp xe_clip_position), so window
// coordinates are Direct3D's and a clockwise front face is counterclockwise here. Only the present flips the picture.
// Diagnostics: HALO3_GL_DEBUG=1 makes debug contexts and logs what the driver reports; HALO3_GL_VERSION=33 (31, 40, 43 ..)
// asks for that version and leaves later ones' features off.
#if defined(_WIN32) || defined(__linux__)

#include "gpu_backend.h"
#include "bc_decode.h"
#include "gl_context.h"
#include "gl_mini.h"
#include "gpu_crt.h"
#include "gpu_host.h"
#include "../../shaders/shader_pack.h"
#include "../../shaders/xenos_spirv_abi.h"
#include "../runtime/port_runtime.h"
#include "../runtime/port_window.h"

namespace {

// ---- sizes ----

const uint32_t k_group_images = XE_BINDING_SAMPLER;              // 0-127 of bind group 1
const uint32_t k_group_samplers = 6u * XE_SAMPLER_VARIANT_STRIDE; // 128-319
const uint32_t k_blocks = XE_BINDING_VERTEX_FETCH + 1u;
const uint32_t k_streams = XE_D3D12_VERTEX_STREAMS;
const uint32_t k_exports = XE_D3D12_MEMEXPORT_BUFFERS;
const uint32_t k_max_textures = 32;     // a shader's textures
// texture units (OpenGL 3.3 has at least 48, 3.1 at least 32): the fragment shader's, the vertex streams, the vertex
// stage's textures (vertex_unit); the last one also serves uploads and other work outside a draw
const uint32_t k_units = 48;
const uint32_t k_locations = 28;
const uint32_t k_occlusion_records = 1024;
const uint32_t k_occlusion_record_queries = 8;
const uint32_t k_identity_swizzle = 0x06050403u;
const uint32_t k_unknown = 0xffffffffu;
const uint32_t k_patch_segments = 8;       // an edge of a patch without a tessellator (the game asks for 1 to 15)
const uint32_t k_export_width = 2048;      // words a row of the export targets
const size_t k_binary_bytes = 192u << 20; // program binaries kept (AMD's are 50 KiB to 1 MiB); the driver has a cache too

const uint32_t k_block_size[k_blocks] = { 288u, 4096u, 4096u, (uint32_t)sizeof(xe_bool_loop), (uint32_t)sizeof(xe_fetch),
                                          (uint32_t)sizeof(xe_vertex_fetch) };
const char *const k_block_names[k_blocks] = { "XeSystem", "XeFloatVS", "XeFloatPS", "XeBoolLoop", "XeFetch",
                                              "XeVertexFetch" };

// ---- small containers (plain data) ----

template <typename T> struct s_array {
    T *items;
    uint32_t count, capacity;
    T *push()
    {
        if (count == capacity) {
            const uint32_t grown = capacity != 0 ? capacity * 2u : 16u;
            T *more = (T *)realloc(items, grown * sizeof(T));
            if (more == 0)
                return 0;
            items = more;
            capacity = grown;
        }
        memset(&items[count], 0, sizeof(T));
        return &items[count++];
    }
    void release()
    {
        free(items);
        items = 0;
        count = capacity = 0;
    }
};

uint32_t align_up(uint32_t value, uint32_t alignment) { return (value + alignment - 1u) / alignment * alignment; }
uint32_t least(uint32_t a, uint32_t b) { return a < b ? a : b; }

// ---- formats ----

enum e_aspect {
    k_aspect_color = 1,
    k_aspect_depth = 2,
    k_aspect_stencil = 4,
};

struct s_format {
    GLenum internal;     // 0: not an image format here
    GLenum format, type; // the data's (block-compressed: 0)
    uint32_t aspect;
};

#define F_NONE { 0, 0, 0, 0 }
#define F_COLOR(internal, format, type) { internal, format, type, k_aspect_color }
const s_format k_formats[] = {
    F_NONE,
    F_COLOR(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE), F_COLOR(GL_RGBA8_SNORM, GL_RGBA, GL_BYTE), F_NONE, F_NONE,
    F_COLOR(GL_RGBA8UI, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE), F_COLOR(GL_RGBA8I, GL_RGBA_INTEGER, GL_BYTE),
    F_COLOR(GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE),
    F_COLOR(GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE), F_NONE, F_NONE, F_NONE, F_NONE, F_NONE,
    F_COLOR(GL_SRGB8_ALPHA8, GL_BGRA, GL_UNSIGNED_BYTE),
    F_COLOR(GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV), F_NONE, F_NONE, F_NONE,
    F_COLOR(GL_RGB10_A2UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT_2_10_10_10_REV), F_NONE,
    F_COLOR(GL_RG16, GL_RG, GL_UNSIGNED_SHORT), F_COLOR(GL_RG16_SNORM, GL_RG, GL_SHORT), F_NONE, F_NONE,
    F_COLOR(GL_RG16UI, GL_RG_INTEGER, GL_UNSIGNED_SHORT), F_COLOR(GL_RG16I, GL_RG_INTEGER, GL_SHORT),
    F_COLOR(GL_RG16F, GL_RG, GL_HALF_FLOAT),
    F_COLOR(GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT), F_COLOR(GL_RGBA16_SNORM, GL_RGBA, GL_SHORT), F_NONE, F_NONE,
    F_COLOR(GL_RGBA16UI, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT), F_COLOR(GL_RGBA16I, GL_RGBA_INTEGER, GL_SHORT),
    F_COLOR(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT),
    F_COLOR(GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT), F_COLOR(GL_R32I, GL_RED_INTEGER, GL_INT),
    F_COLOR(GL_R32F, GL_RED, GL_FLOAT),
    F_COLOR(GL_RG32UI, GL_RG_INTEGER, GL_UNSIGNED_INT), F_COLOR(GL_RG32I, GL_RG_INTEGER, GL_INT),
    F_COLOR(GL_RG32F, GL_RG, GL_FLOAT),
    F_COLOR(GL_RGB32UI, GL_RGB_INTEGER, GL_UNSIGNED_INT), F_COLOR(GL_RGB32I, GL_RGB_INTEGER, GL_INT),
    F_COLOR(GL_RGB32F, GL_RGB, GL_FLOAT),
    F_COLOR(GL_RGBA32UI, GL_RGBA_INTEGER, GL_UNSIGNED_INT), F_COLOR(GL_RGBA32I, GL_RGBA_INTEGER, GL_INT),
    F_COLOR(GL_RGBA32F, GL_RGBA, GL_FLOAT),
    F_COLOR(GL_R8, GL_RED, GL_UNSIGNED_BYTE), F_COLOR(GL_R8_SNORM, GL_RED, GL_BYTE),
    F_COLOR(GL_RG8, GL_RG, GL_UNSIGNED_BYTE), F_COLOR(GL_RG8_SNORM, GL_RG, GL_BYTE),
    F_COLOR(GL_R16, GL_RED, GL_UNSIGNED_SHORT), F_COLOR(GL_R16_SNORM, GL_RED, GL_SHORT),
    F_COLOR(GL_R16F, GL_RED, GL_HALF_FLOAT),
    F_COLOR(GL_RGBA4, GL_BGRA, GL_UNSIGNED_SHORT_4_4_4_4),
    F_COLOR(GL_RGB8, GL_RGB, GL_UNSIGNED_SHORT_5_6_5_REV), // (GL_RGB565 is OpenGL 4.1's: the driver widens)
    F_COLOR(GL_RGB5_A1, GL_BGRA, GL_UNSIGNED_SHORT_1_5_5_5_REV),
    F_COLOR(GL_COMPRESSED_RGBA_S3TC_DXT1, 0, 0), F_COLOR(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1, 0, 0),
    F_COLOR(GL_COMPRESSED_RGBA_S3TC_DXT3, 0, 0), F_COLOR(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3, 0, 0),
    F_COLOR(GL_COMPRESSED_RGBA_S3TC_DXT5, 0, 0), F_COLOR(GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5, 0, 0),
    F_COLOR(GL_COMPRESSED_RED_RGTC1, 0, 0), F_COLOR(GL_COMPRESSED_RG_RGTC2, 0, 0),
    F_COLOR(GL_COMPRESSED_SIGNED_RG_RGTC2, 0, 0),
    { GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, k_aspect_depth | k_aspect_stencil },
    { GL_DEPTH32F_STENCIL8, GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV, k_aspect_depth | k_aspect_stencil },
};
#undef F_COLOR
#undef F_NONE
static_assert(sizeof(k_formats) / sizeof(k_formats[0]) == k_gpu_format_count, "an OpenGL format per e_gpu_format");

const s_format &format_of(uint32_t format) { return k_formats[format < k_gpu_format_count ? format : 0u]; }
bool format_is_bc(uint32_t format) { return format >= k_gpu_format_bc1_rgba_unorm && format <= k_gpu_format_bc5_snorm; }

bool format_is_integer(uint32_t format)
{
    switch (format_of(format).format) {
    case GL_RED_INTEGER: case GL_RG_INTEGER: case GL_RGB_INTEGER: case GL_RGBA_INTEGER: return true;
    default: return false;
    }
}

// What a block-compressed volume is kept as (OpenGL has none).
uint32_t bc_decoded_format(uint32_t format)
{
    switch (format) {
    case k_gpu_format_bc1_rgba_srgb:
    case k_gpu_format_bc2_srgb:
    case k_gpu_format_bc3_srgb: return k_gpu_format_r8g8b8a8_srgb;
    case k_gpu_format_bc4_unorm: return k_gpu_format_r8_unorm;
    case k_gpu_format_bc5_unorm: return k_gpu_format_r8g8_unorm;
    case k_gpu_format_bc5_snorm: return k_gpu_format_r8g8_snorm;
    default: return k_gpu_format_r8g8b8a8_unorm;
    }
}

// A view's swizzle (GPU_SWIZZLE) with every component's source spelled out.
uint32_t swizzle_code(uint32_t swizzle)
{
    uint32_t code = 0;
    for (uint32_t i = 0; i < 4; i++) {
        const uint32_t s = (swizzle >> (8u * i)) & 0xffu;
        code |= (s >= k_gpu_swizzle_zero && s <= k_gpu_swizzle_a ? s : k_gpu_swizzle_r + i) << (8u * i);
    }
    return code;
}

// ---- objects ----

// A texture object. Views share it (bind groups keep views of images the frontend destroyed), so it counts them.
struct s_texture {
    GLuint id;
    GLenum target;
    uint32_t swizzle; // what GL_TEXTURE_SWIZZLE_RGBA is
    uint32_t references;
};

struct s_view {
    s_texture *texture;
    uint32_t swizzle;
};

struct s_sampler {
    GLuint id;
    uint32_t references;
};

struct s_buffer {
    GLuint id;
    s_texture *view;     // the vertex stream view (GL_R32UI over the whole buffer), made on first use
    uint32_t size;       // as asked for
    uint32_t allocated;
    uint32_t usage, memory;
    uint8_t *mapped;     // upload / readback memory
    uint32_t persistent; // `mapped` is the buffer's own memory, else a CPU copy
    uint32_t written;    // readback without persistent mapping: GPU writes since the last invalidate
    // upload without persistent mapping: the ranges sent since sync_serial's frame began
    uint32_t sync_serial, sync_count;
    uint32_t sync_begin[8], sync_end[8];
    s_buffer *alias;     // the copy a stream reads while the draw exports into the buffer
};

struct s_image {
    s_gpu_image_desc desc;
    uint32_t internal_format; // the e_gpu_format the texture holds
    uint32_t decode_bc;
    uint32_t aspect;
    s_texture *texture;
    s_view view;         // desc.view_type, desc.swizzle; depth images: the depth, RRRR
    s_view array_view;
    s_view stencil_view; // depth images: the stencil (OpenGL 4.3)
    s_view swizzled[8];
    uint32_t swizzled_count;
};

struct s_texture_slot {
    uint8_t image;       // the bind group's image slot (0-127)
    uint8_t sampler;     // the group's sampler slot (0-191)
};

// A pack module: its text and what it binds.
struct s_shader {
    const char *text;
    uint32_t size;
    uint64_t hash;
    uint32_t inputs, outputs; // interface locations
    uint32_t texture_count;
    s_texture_slot textures[k_max_textures];
    uint32_t streams, exports; // exports: the places in the text that export (up to four words each)
};

enum e_stage_index {
    k_stage_vertex = 0,
    k_stage_tess_control,
    k_stage_tess_eval,
    k_stage_geometry,
    k_stage_fragment,
    k_stage_compute,
    k_stage_count,
};

enum e_program_flags {
    k_program_streams = 1u,   // 16 vertex streams, else 4
    k_program_points = 2u,
    k_program_separable = 4u,
    k_program_grid = 8u,           // the vertex stage is a tessellation evaluation shader
    k_program_export_points = 16u, // the vertex stage is a compute shader
    k_program_rectangles = 32u,    // the vertex stage makes rectangles
};

struct s_program_key {
    s_shader *stages[k_stage_count];
    uint32_t varyings;        // the locations the fragment shader's interface carries
    uint32_t flags;
};

enum e_program_status {
    k_program_building = 0,
    k_program_ready,
    k_program_failed,
};

struct s_program {
    s_program_key key;
    GLuint id;
    uint32_t status;
    GLint viewport, export_target, rectangle; // uniform locations: xe_viewport, xe_export_target, xe_rect
    float viewport_set[4];
};

struct s_binary {
    uint64_t key;
    uint32_t format, size;
    uint8_t *data;
};

enum e_bind_layout_kind {
    k_bind_constants = 0,
    k_bind_textures = 1,
};

struct s_bind_layout {
    uint32_t kind;
};

struct s_pipeline {
    uint32_t bind_point;
    s_shader *stages[k_stage_count];
    s_gpu_graphics_state state;
    uint32_t patch_control_points;
    uint32_t varyings;
    // [0]: 4 vertex streams, [1]: 16
    s_program *programs[2];   // the stages before the rasterizer, or all; compute
    s_program *fragment;      // with separate programs
    GLuint containers[2];     // program pipeline objects (the frame thread's context)
};

struct s_group {
    uint32_t kind, lifetime, frame_serial;
    s_buffer *buffers[k_blocks];
    uint32_t offsets[k_blocks];
    s_view views[k_group_images];
    s_sampler *samplers[k_group_samplers];
    uint32_t highest_view, highest_sampler;
    s_group *next_free;
};

enum e_retired_kind {
    k_retired_buffer = 0,
    k_retired_image,
    k_retired_group,
};

struct s_retired {
    uint32_t kind;
    void *object;
};

struct s_occlusion_record {
    uint32_t queries[k_occlusion_record_queries];
    uint32_t query_count;
};

struct s_frame {
    GLsync done;
    uint32_t serial;
    uint32_t submitted;
    s_array<s_retired> retired;
    s_array<s_group *> groups;
    s_array<GLuint> occlusion_queries;
    uint32_t occlusion_used;
    s_occlusion_record *records;
    uint32_t occlusion_records;
    uint32_t results_serial, result_count;
    uint64_t *results;
    GLuint timestamps[2];
    uint32_t timestamps_written;
    uint32_t acquired;
};

struct s_bind_state {
    s_pipeline *pipeline;
    s_buffer *cb_buffer[k_blocks];
    uint32_t cb_offset[k_blocks];
    const s_group *textures;
    s_buffer *streams[k_streams];
    s_buffer *exports[k_exports];
};

struct s_attachment {
    GLuint texture;
    GLenum target;
    uint32_t level, layer;
};

struct s_framebuffer {
    GLuint id;
    s_attachment colors[GPU_MAX_COLOR_ATTACHMENTS];
    s_attachment depth;
};

enum e_pass {
    k_pass_copy = 0,
    k_pass_present,
    k_pass_7e3,
    k_pass_pwl_decode,
    k_pass_pwl_encode,
    k_pass_depth_20e4,
    k_pass_depth_unorm24,
    k_pass_gamma,
    k_pass_scale,
    k_pass_downscale,
    k_pass_count,
};

struct s_pass {
    GLuint program;
    GLint source, destination, parameters; // uniform locations
    uint32_t failed;
};

struct s_viewport {
    float x, y, width, height, min_depth, max_depth;
};

struct s_rectangle {
    int32_t x, y, width, height;
};

struct s_gl {
    s_gpu_backend base; // first: the seam's s_gpu_backend * is this object
    uint32_t lost;      // the device is gone for good (gpu_device_lost; wait_frame sets it)
    gpu_log_function log;
    void *log_context;
    // contexts
    s_gl_platform *platform;
    s_gl_context *root;      // never current: the others share with it (a driver may refuse to share with a busy one)
    s_gl_context *primary;   // the frame thread's
    s_array<s_gl_context *> workers;
    const void *primary_thread; // the thread that has it (thread_mark), 0: none
    uint32_t serial;            // this backend among those the process made
    uint32_t on_window;         // a window is attached
    int version;                // 33, 43 ..
    int glsl;
    s_port_gpu_monitor *monitor; // programs, binaries, workers
    // features
    uint32_t has_separate, has_buffer_storage, has_clip_control, has_texture_view, has_texture_storage, has_copy_image,
        has_blend_indexed, has_storage_buffers, has_binaries, has_half_packing, has_viewport_float, has_stencil_view,
        has_mirror_clamp, has_debug, has_tessellation, has_geometry;
    float max_anisotropy;
    uint32_t renderable[k_gpu_format_count];
    uint32_t units, stream_unit; // texture units; the first vertex stream's (the fragment shader's come before it)
    // frames
    s_frame frames[GPU_FRAMES_MAX];
    uint32_t frame_count, frame_index, frame_serial;
    uint32_t recording;
    // what the frame thread's context has bound (k_unknown where it is not known)
    GLuint vertex_array;
    GLuint framebuffer_draw, framebuffer_read;
    GLuint program_set, container_set;
    uint32_t active_unit;
    GLuint unit_texture[k_units][5]; // by target
    GLuint unit_sampler[k_units];
    GLuint block_buffer[k_blocks];
    uint32_t block_offset[k_blocks];
    GLuint index_set;
    s_gpu_graphics_state state_set;
    uint32_t state_valid, viewport_valid, scissor_valid;
    uint32_t restart_index_set;
    // what the frontend bound
    s_bind_state bind[2];
    s_gpu_graphics_state state_wanted;
    s_viewport viewport;
    float viewport_exact[4]; // without fractional viewports: the shaders' scale and offset
    s_rectangle scissor;
    s_buffer *index_buffer;
    uint32_t index_offset, index_type;
    // rendering
    uint32_t rendering, rendering_width, rendering_height;
    s_image *colors[GPU_MAX_COLOR_ATTACHMENTS];
    uint32_t color_count;
    s_image *depth;
    uint32_t occlusion_active, occlusion_running;
    // objects
    s_array<s_framebuffer> framebuffers;
    s_array<s_group *> cached_groups;
    s_group *free_groups;
    s_array<s_shader *> modules;
    s_array<s_program *> programs;
    s_array<s_binary> binaries;
    size_t binary_bytes;
    uint64_t binary_seed;     // the driver: another one's binaries are not looked at
    s_bind_layout bind_layouts[2];
    s_pass passes[k_pass_count];
    s_program *program_used;     // the last draw's or dispatch's
    s_shader *export_fragment;   // export_points
    s_texture *export_targets[k_exports];
    uint32_t export_rows[k_exports];
    s_texture *null_textures[4]; // by image slot / 32: 2D, 3D, cube, 2D array
    GLuint linear_clamp;
    uint32_t pipelines_created;
    uint32_t memory_failures;
    uint32_t view_epoch;
    s_gpu_stats stats;
    uint64_t reported;
    // presentation
    uint32_t swapchain, swapchain_width, swapchain_height;
    uint32_t vsync, limit_queue;
    uint32_t present_pending;
    s_gl_functions f;
};

s_gl *self_of(s_gpu_backend *gpu) { return (s_gl *)gpu; }
const s_gl *self_of(const s_gpu_backend *gpu) { return (const s_gl *)gpu; }

struct s_gpu_handle_value {
    uintptr_t raw;
    operator uint64_t() const { return (uint64_t)raw; }
    template <typename H> operator H *() const { return (H *)raw; }
};
template <typename T> s_gpu_handle_value handle_of(T *pointer) { return { (uintptr_t)pointer }; }
template <typename T, typename H> T *pointer_of(H handle) { return (T *)(uintptr_t)handle; }

// ---- logging ----

void default_log(void *, const char *text) { port_write_error(text); }

void log_text(s_gl *d, const char *format, ...)
{
    char text[1536];
    __builtin_va_list arguments;
    __builtin_va_start(arguments, format);
#if defined(PORT_DATA_HAVE_LIBC_HEADERS)
    int length = vsnprintf(text, sizeof(text) - 1, format, arguments);
#else
    int length = _vsnprintf(text, sizeof(text) - 2, format, arguments);
#endif
    __builtin_va_end(arguments);
    if (length < 0 || (size_t)length > sizeof(text) - 2)
        length = (int)(sizeof(text) - 2);
    text[length] = '\n';
    text[length + 1] = '\0';
    d->log(d->log_context, text);
}

enum e_report {
    k_report_pack = 0,
    k_report_library,
    k_report_copy_format,
    k_report_depth_copy,
    k_report_vertex_buffer,
    k_report_layout,
    k_report_image_buffer,
    k_report_exports,
    k_report_framebuffer,
    k_report_array_view,
    k_report_blend,
    k_report_thread,
    k_report_stencil,
    k_report_units,
};

bool report_once(s_gl *d, uint32_t bit)
{
    if ((d->reported & (1ull << bit)) != 0)
        return false;
    d->reported |= 1ull << bit;
    return true;
}

void GL_CALL debug_message(GLenum, GLenum, GLuint id, GLenum severity, GLsizei, const GLchar *message, const void *user)
{
    if (severity != GL_DEBUG_SEVERITY_NOTIFICATION)
        log_text((s_gl *)(uintptr_t)user, "gl: driver message %u: %s", id, message);
}

// ---- threads ----
//
// A context is current on one thread. The frames' context is the drawing thread's from a frame's start until it is shown;
// between frames nobody has it, because the game draws from more than one thread (s_borrow, gl_gpu_release_thread).
// Threads that only make pipelines get contexts of their own.

thread_local char t_mark;                 // its address names the thread
thread_local uint32_t t_primary;          // the serial of the backend whose primary context this thread has
thread_local s_gl_context *t_worker;      // this thread's own context and the serial of its backend
thread_local uint32_t t_worker_serial, t_worker_current;

const void *thread_mark() { return &t_mark; }

void forget_bindings(s_gl *d);

void primary_release(s_gl *d)
{
    if (t_primary != d->serial)
        return;
    d->f.Flush();
    gl_context_make_current(d->platform, 0, false);
    t_primary = 0;
    __atomic_store_n(&d->primary_thread, (const void *)0, __ATOMIC_RELEASE);
}

// The primary context for the calling thread; waits for the thread that has it to give it up (false: it does not).
bool primary_take(s_gl *d)
{
    if (__builtin_expect(t_primary == d->serial, 1))
        return true;
    for (uint32_t waited = 0;; waited++) {
        const void *none = 0;
        if (__atomic_compare_exchange_n(&d->primary_thread, &none, thread_mark(), false, __ATOMIC_ACQ_REL,
                                        __ATOMIC_RELAXED))
            break;
        if (waited == 4000u) {
            if (report_once(d, k_report_thread))
                log_text(d, "gl: a second thread uses the renderer while the first draws (its work is dropped)");
            return false;
        }
        gl_platform_sleep(1);
    }
    if (!gl_context_make_current(d->platform, d->primary, d->on_window != 0)) {
        __atomic_store_n(&d->primary_thread, (const void *)0, __ATOMIC_RELEASE);
        log_text(d, "gl: the context could not be made current");
        return false;
    }
    t_primary = d->serial;
    t_worker_current = 0;
    return true;
}


// A call that may come from any thread, in a frame or not: one that had to take the context gives it back at its end, so
// only the thread that draws the frames keeps it (the threads that load would otherwise hold it for good).
struct s_borrow {
    s_gl *d;
    bool held;
    explicit s_borrow(s_gpu_backend *gpu) : d((s_gl *)gpu), held(t_primary == ((s_gl *)gpu)->serial) {}
    ~s_borrow()
    {
        if (!held && !d->recording && !d->present_pending)
            primary_release(d);
    }
};

// Any context of the share group, for making programs: the primary where this thread has it, else the thread's own.
bool any_context(s_gl *d)
{
    if (t_primary == d->serial)
        return true;
    if (t_worker_serial == d->serial && t_worker_current)
        return true;
    if (t_worker_serial != d->serial) {
        port_gpu_monitor_lock(d->monitor); // (contexts are made one at a time)
        s_gl_context *context = gl_context_create(d->platform, d->root, d->version / 10, d->version % 10, false);
        s_gl_context **slot = context != 0 ? d->workers.push() : 0;
        if (slot != 0)
            *slot = context;
        port_gpu_monitor_unlock(d->monitor);
        if (slot == 0) {
            log_text(d, "gl: no context for a worker thread");
            return false;
        }
        t_worker = context;
        t_worker_serial = d->serial;
    }
    t_worker_current = gl_context_make_current(d->platform, t_worker, false) ? 1u : 0u;
    return t_worker_current != 0;
}

bool recording(s_gl *d, const char *caller)
{
    if (__builtin_expect(!d->recording, 0)) {
        log_text(d, "gl: %s outside gpu_frame_begin / gpu_frame_end", caller);
        return false;
    }
    return primary_take(d);
}

// ---- the context's bindings ----

// What the context has bound is unknown from here on.
void forget_bindings(s_gl *d)
{
    d->framebuffer_draw = d->framebuffer_read = k_unknown;
    d->program_set = d->container_set = k_unknown;
    d->active_unit = k_unknown;
    memset(d->unit_texture, 0xff, sizeof(d->unit_texture));
    memset(d->unit_sampler, 0xff, sizeof(d->unit_sampler));
    memset(d->block_buffer, 0xff, sizeof(d->block_buffer));
    d->index_set = k_unknown;
    d->state_valid = d->viewport_valid = d->scissor_valid = 0;
    d->restart_index_set = 0;
}

uint32_t target_index(GLenum target)
{
    switch (target) {
    case GL_TEXTURE_2D: return 0;
    case GL_TEXTURE_3D: return 1;
    case GL_TEXTURE_CUBE_MAP: return 2;
    case GL_TEXTURE_2D_ARRAY: return 3;
    default: return 4; // GL_TEXTURE_BUFFER
    }
}

void active_unit(s_gl *d, uint32_t unit)
{
    if (d->active_unit != unit) {
        d->f.ActiveTexture(GL_TEXTURE0 + unit);
        d->active_unit = unit;
    }
}

// The first unit of the vertex stage's `count` textures: after its 4 or 16 streams, or where 16 leave no unit behind them
// the fragment shader's last ones (program_link sees that it leaves them free).
uint32_t vertex_unit(const s_gl *d, bool many_streams, uint32_t count)
{
    if (many_streams && d->stream_unit + k_streams + count >= d->units)
        return d->stream_unit - count;
    return d->stream_unit + (many_streams ? k_streams : 4u);
}

// The texture on the unit for uploads and parameters.
void bind_scratch(s_gl *d, GLenum target, GLuint id)
{
    active_unit(d, d->units - 1u);
    d->f.BindTexture(target, id);
    d->unit_texture[d->units - 1u][target_index(target)] = k_unknown;
}

void set_swizzle(s_gl *d, s_texture *texture, uint32_t swizzle)
{
    GLint sources[4];
    for (uint32_t i = 0; i < 4; i++) {
        const uint32_t s = (swizzle >> (8u * i)) & 0xffu;
        sources[i] = s == k_gpu_swizzle_zero ? GL_ZERO : s == k_gpu_swizzle_one ? GL_ONE : (GLint)(GL_RED + s - k_gpu_swizzle_r);
    }
    d->f.TexParameteriv(texture->target, GL_TEXTURE_SWIZZLE_RGBA, sources);
    texture->swizzle = swizzle;
}

void bind_texture(s_gl *d, uint32_t unit, s_texture *texture, uint32_t swizzle)
{
    GLuint &set = d->unit_texture[unit][target_index(texture->target)];
    if (set != texture->id) {
        active_unit(d, unit);
        d->f.BindTexture(texture->target, texture->id);
        set = texture->id;
    }
    if (texture->target != GL_TEXTURE_BUFFER && texture->swizzle != swizzle) {
        active_unit(d, unit);
        set_swizzle(d, texture, swizzle);
    }
}

void bind_sampler(s_gl *d, uint32_t unit, GLuint sampler)
{
    if (d->unit_sampler[unit] != sampler) {
        d->f.BindSampler(unit, sampler);
        d->unit_sampler[unit] = sampler;
    }
}

void bind_framebuffer(s_gl *d, GLenum target, GLuint id)
{
    GLuint &set = target == GL_DRAW_FRAMEBUFFER ? d->framebuffer_draw : d->framebuffer_read;
    if (set != id) {
        d->f.BindFramebuffer(target, id);
        set = id;
    }
}

void use_program(s_gl *d, GLuint program)
{
    if (d->program_set != program) {
        d->f.UseProgram(program);
        d->program_set = program;
    }
}

// ---- textures ----

s_texture *texture_make(s_gl *d, GLenum target)
{
    s_texture *texture = (s_texture *)calloc(1, sizeof(s_texture));
    if (texture == 0)
        return 0;
    d->f.GenTextures(1, &texture->id);
    texture->target = target;
    texture->swizzle = k_identity_swizzle;
    texture->references = 1;
    return texture;
}

s_texture *texture_keep(s_texture *texture)
{
    if (texture != 0)
        texture->references++;
    return texture;
}

void texture_release(s_gl *d, s_texture *&texture)
{
    if (texture == 0)
        return;
    if (--texture->references == 0) {
        // the framebuffers and units that name it: a new texture may get its number
        for (uint32_t i = 0; i < d->framebuffers.count;) {
            s_framebuffer &f = d->framebuffers.items[i];
            bool names = f.depth.texture == texture->id;
            for (const s_attachment &a : f.colors)
                names = names || a.texture == texture->id;
            if (!names) {
                i++;
                continue;
            }
            if (d->framebuffer_draw == f.id)
                d->framebuffer_draw = k_unknown;
            if (d->framebuffer_read == f.id)
                d->framebuffer_read = k_unknown;
            d->f.DeleteFramebuffers(1, &f.id);
            f = d->framebuffers.items[--d->framebuffers.count];
        }
        const uint32_t index = target_index(texture->target);
        for (uint32_t unit = 0; unit < k_units; unit++)
            if (d->unit_texture[unit][index] == texture->id)
                d->unit_texture[unit][index] = k_unknown;
        d->f.DeleteTextures(1, &texture->id);
        free(texture);
    }
    texture = 0;
}

void sampler_release(s_gl *d, s_sampler *&sampler)
{
    if (sampler == 0)
        return;
    if (--sampler->references == 0) {
        for (uint32_t unit = 0; unit < k_units; unit++)
            if (d->unit_sampler[unit] == sampler->id)
                d->unit_sampler[unit] = k_unknown;
        d->f.DeleteSamplers(1, &sampler->id);
        free(sampler);
    }
    sampler = 0;
}

uint32_t level_size(uint32_t size, uint32_t level)
{
    const uint32_t s = level < 32u ? size >> level : 0u;
    return s != 0 ? s : 1u;
}

// The texture's storage, every level: immutable where the driver has it (texture views need that).
void texture_allocate(s_gl *d, const s_texture *texture, uint32_t format, uint32_t levels, uint32_t width, uint32_t height,
                      uint32_t depth)
{
    const s_format &f = format_of(format);
    const bool volume = texture->target == GL_TEXTURE_3D, layered = volume || texture->target == GL_TEXTURE_2D_ARRAY;
    bind_scratch(d, texture->target, texture->id);
    d->f.TexParameteri(texture->target, GL_TEXTURE_MAX_LEVEL, (GLint)levels - 1);
    d->f.TexParameteri(texture->target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    d->f.TexParameteri(texture->target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    if (d->has_texture_storage) {
        if (layered)
            d->f.TexStorage3D(texture->target, (GLsizei)levels, f.internal, (GLsizei)width, (GLsizei)height, (GLsizei)depth);
        else
            d->f.TexStorage2D(texture->target, (GLsizei)levels, f.internal, (GLsizei)width, (GLsizei)height);
        return;
    }
    uint32_t block_width = 1, block_height = 1, block_bytes = 4;
    gpu_format_block_info(format, &block_width, &block_height, &block_bytes);
    d->f.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (uint32_t level = 0; level < levels; level++) {
        const uint32_t w = level_size(width, level), h = level_size(height, level);
        const uint32_t z = volume ? level_size(depth, level) : depth;
        const GLsizei bytes = (GLsizei)((w + block_width - 1u) / block_width * ((h + block_height - 1u) / block_height) *
                                        block_bytes);
        const uint32_t faces = texture->target == GL_TEXTURE_CUBE_MAP ? 6u : 1u;
        for (uint32_t face = 0; face < faces; face++) {
            const GLenum target = faces == 6u ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : texture->target;
            if (layered && f.format == 0)
                d->f.CompressedTexImage3D(target, (GLint)level, f.internal, (GLsizei)w, (GLsizei)h, (GLsizei)z, 0,
                                          bytes * (GLsizei)z, 0);
            else if (layered)
                d->f.TexImage3D(target, (GLint)level, (GLint)f.internal, (GLsizei)w, (GLsizei)h, (GLsizei)z, 0, f.format,
                                f.type, 0);
            else if (f.format == 0)
                d->f.CompressedTexImage2D(target, (GLint)level, f.internal, (GLsizei)w, (GLsizei)h, 0, bytes, 0);
            else
                d->f.TexImage2D(target, (GLint)level, (GLint)f.internal, (GLsizei)w, (GLsizei)h, 0, f.format, f.type, 0);
        }
    }
}

// ---- framebuffers ----

void attach(s_gl *d, GLenum target, GLenum point, const s_attachment &a)
{
    if (a.texture == 0)
        return;
    if (a.target == GL_TEXTURE_2D)
        d->f.FramebufferTexture2D(target, point, GL_TEXTURE_2D, a.texture, (GLint)a.level);
    else if (a.target == GL_TEXTURE_CUBE_MAP)
        d->f.FramebufferTexture2D(target, point, GL_TEXTURE_CUBE_MAP_POSITIVE_X + a.layer, a.texture, (GLint)a.level);
    else
        d->f.FramebufferTextureLayer(target, point, a.texture, (GLint)a.level, (GLint)a.layer);
}

bool same_attachment(const s_attachment &a, const s_attachment &b)
{
    return a.texture == b.texture && a.level == b.level && a.layer == b.layer;
}

// The framebuffer object of these attachments, made on first use and left bound to `target`; 0 when it cannot be.
GLuint framebuffer_of(s_gl *d, GLenum target, const s_attachment *colors, uint32_t count, const s_attachment &depth)
{
    s_framebuffer wanted = {};
    for (uint32_t i = 0; i < count; i++)
        wanted.colors[i] = colors[i];
    wanted.depth = depth;
    for (uint32_t i = 0; i < d->framebuffers.count; i++) {
        const s_framebuffer &f = d->framebuffers.items[i];
        bool same = same_attachment(f.depth, wanted.depth);
        for (uint32_t c = 0; c < GPU_MAX_COLOR_ATTACHMENTS && same; c++)
            same = same_attachment(f.colors[c], wanted.colors[c]);
        if (same) {
            bind_framebuffer(d, target, f.id);
            return f.id;
        }
    }
    if (d->framebuffers.count >= 512u) {
        for (uint32_t i = 0; i < d->framebuffers.count; i++)
            d->f.DeleteFramebuffers(1, &d->framebuffers.items[i].id);
        d->framebuffers.count = 0;
        d->framebuffer_draw = d->framebuffer_read = k_unknown;
    }
    d->f.GenFramebuffers(1, &wanted.id);
    bind_framebuffer(d, target, wanted.id);
    GLenum buffers[GPU_MAX_COLOR_ATTACHMENTS];
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        attach(d, target, GL_COLOR_ATTACHMENT0 + i, wanted.colors[i]);
        buffers[i] = wanted.colors[i].texture != 0 ? GL_COLOR_ATTACHMENT0 + i : GL_NONE;
    }
    attach(d, target, GL_DEPTH_STENCIL_ATTACHMENT, wanted.depth);
    // both of the object's buffer settings, whichever way it is bound now
    bind_framebuffer(d, GL_DRAW_FRAMEBUFFER, wanted.id);
    bind_framebuffer(d, GL_READ_FRAMEBUFFER, wanted.id);
    d->f.DrawBuffers(GPU_MAX_COLOR_ATTACHMENTS, buffers);
    d->f.ReadBuffer(buffers[0]);
    const GLenum status = d->f.CheckFramebufferStatus(target);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        if (report_once(d, k_report_framebuffer))
            log_text(d, "gl: a framebuffer is not complete (%04x)", status);
        d->f.DeleteFramebuffers(1, &wanted.id);
        d->framebuffer_draw = d->framebuffer_read = k_unknown;
        return 0;
    }
    if (s_framebuffer *slot = d->framebuffers.push())
        *slot = wanted;
    return wanted.id;
}

s_attachment attachment_of(const s_image *image, uint32_t level, uint32_t layer)
{
    s_attachment a = {};
    if (image != 0 && image->texture != 0)
        a = { image->texture->id, image->texture->target, level, layer };
    return a;
}

GLuint framebuffer_color(s_gl *d, GLenum target, const s_image *image, uint32_t level, uint32_t layer)
{
    const s_attachment color = attachment_of(image, level, layer), none = {};
    return framebuffer_of(d, target, &color, 1, none);
}

GLuint framebuffer_depth(s_gl *d, GLenum target, const s_image *image)
{
    return framebuffer_of(d, target, 0, 0, attachment_of(image, 0, 0));
}

// ---- deferred destruction ----

void buffer_release(s_gl *d, s_buffer *buffer);
void image_release(s_gl *d, s_image *image);
void group_release(s_gl *d, s_group *group);

void forget_object(s_gl *d, const void *object)
{
    for (s_bind_state &b : d->bind) {
        if (b.textures == object)
            b.textures = 0;
        for (s_buffer *&buffer : b.cb_buffer)
            if (buffer == object)
                buffer = 0;
        for (s_buffer *&buffer : b.streams)
            if (buffer == object)
                buffer = 0;
        for (s_buffer *&buffer : b.exports)
            if (buffer == object)
                buffer = 0;
    }
    if (d->index_buffer == object)
        d->index_buffer = 0;
}

void destroy_one(s_gl *d, const s_retired &r)
{
    switch (r.kind) {
    case k_retired_buffer: buffer_release(d, (s_buffer *)r.object); break;
    case k_retired_image: image_release(d, (s_image *)r.object); break;
    default: group_release(d, (s_group *)r.object); break;
    }
}

void destroy_retired(s_gl *d, s_frame &frame)
{
    for (uint32_t i = 0; i < frame.retired.count; i++)
        destroy_one(d, frame.retired.items[i]);
    frame.retired.count = 0;
}

// (the driver keeps an object the GPU still uses; what waits for the frame slot is what bindings may still point at, and
// the memory the frontend writes)
void retire(s_gl *d, uint32_t kind, void *object)
{
    forget_object(d, object);
    const s_retired r = { kind, object };
    s_retired *slot = d->frames[d->frame_index].retired.push();
    if (slot == 0)
        destroy_one(d, r);
    else
        *slot = r;
}

// ---- buffers ----

void buffer_release(s_gl *d, s_buffer *buffer)
{
    if (buffer == 0)
        return;
    forget_object(d, buffer);
    if (buffer->alias != 0)
        buffer_release(d, buffer->alias);
    texture_release(d, buffer->view);
    for (GLuint &set : d->block_buffer)
        if (set == buffer->id)
            set = k_unknown;
    if (d->index_set == buffer->id)
        d->index_set = k_unknown;
    if (buffer->id != 0)
        d->f.DeleteBuffers(1, &buffer->id); // (unmaps it)
    if (!buffer->persistent)
        free(buffer->mapped);
    free(buffer);
}

s_buffer *buffer_make(s_gl *d, uint32_t size, uint32_t usage, uint32_t memory)
{
    s_buffer *buffer = (s_buffer *)calloc(1, sizeof(s_buffer));
    if (buffer == 0)
        return 0;
    buffer->size = size;
    // a uniform block is bound whole: past the end of what the frontend wrote there is still memory
    buffer->allocated = align_up(size != 0 ? size : 4u, 16u) + ((usage & k_gpu_buffer_uniform) != 0 ? 8192u : 0u);
    buffer->usage = usage;
    buffer->memory = memory;
    while (d->f.GetError() != 0) {
    }
    d->f.GenBuffers(1, &buffer->id);
    d->f.BindBuffer(GL_COPY_WRITE_BUFFER, buffer->id);
    if (memory != k_gpu_memory_gpu && d->has_buffer_storage) {
        // (upload memory is read back by some of the frontend's paths: cached, not only write-combined)
        const GLbitfield access = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT |
                                  (memory == k_gpu_memory_upload ? GL_MAP_WRITE_BIT : 0u);
        d->f.BufferStorage(GL_COPY_WRITE_BUFFER, buffer->allocated, 0, access);
        buffer->mapped = (uint8_t *)d->f.MapBufferRange(GL_COPY_WRITE_BUFFER, 0, buffer->allocated, access);
        buffer->persistent = 1;
    } else {
        d->f.BufferData(GL_COPY_WRITE_BUFFER, buffer->allocated, 0,
                        memory == k_gpu_memory_gpu        ? GL_DYNAMIC_DRAW
                        : memory == k_gpu_memory_readback ? GL_STREAM_READ
                                                          : GL_STREAM_DRAW);
        if (memory != k_gpu_memory_gpu)
            buffer->mapped = (uint8_t *)calloc(1, buffer->allocated);
    }
    const GLenum error = d->f.GetError();
    if (error != 0 || (memory != k_gpu_memory_gpu && buffer->mapped == 0)) {
        __atomic_fetch_add(&d->memory_failures, 1u, __ATOMIC_RELAXED);
        log_text(d, "gl: a %u-byte buffer could not be made (%04x)", size, error);
        buffer_release(d, buffer);
        return 0;
    }
    d->stats.memory_allocations++;
    return buffer;
}

// The bytes [begin, end) of an upload buffer's CPU copy to the GPU, unless this frame sent the very range already.
void sync_range(s_gl *d, s_buffer *buffer, uint32_t begin, uint32_t end)
{
    if (buffer == 0 || buffer->memory != k_gpu_memory_upload || buffer->persistent)
        return;
    end = least(align_up(least(end, buffer->allocated), 4u), buffer->allocated);
    begin &= ~3u;
    if (begin >= end)
        return;
    if (buffer->sync_serial != d->frame_serial) {
        buffer->sync_serial = d->frame_serial;
        buffer->sync_count = 0;
    }
    // (a range inside an earlier one may cover ring space written after that was sent)
    for (uint32_t i = 0; i < least(buffer->sync_count, 8u); i++)
        if (buffer->sync_begin[i] == begin && buffer->sync_end[i] == end)
            return;
    d->f.BindBuffer(GL_COPY_WRITE_BUFFER, buffer->id);
    // unsynchronized: the frontend writes a slot's memory only once its last frame is done
    void *memory = d->f.MapBufferRange(GL_COPY_WRITE_BUFFER, begin, end - begin,
                                       GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
    if (memory != 0) {
        memcpy(memory, buffer->mapped + begin, end - begin);
        d->f.UnmapBuffer(GL_COPY_WRITE_BUFFER);
    }
    const uint32_t slot = buffer->sync_count++ & 7u;
    buffer->sync_begin[slot] = begin;
    buffer->sync_end[slot] = end;
    d->stats.deferred_uploads++;
}

void readback_apply(s_gl *d, s_buffer *buffer)
{
    if (buffer == 0 || buffer->memory != k_gpu_memory_readback || buffer->persistent || !buffer->written)
        return;
    d->f.BindBuffer(GL_COPY_READ_BUFFER, buffer->id);
    d->f.GetBufferSubData(GL_COPY_READ_BUFFER, 0, buffer->allocated, buffer->mapped);
    buffer->written = 0;
}

s_texture *buffer_view(s_gl *d, s_buffer *buffer)
{
    if (buffer->view == 0 && (buffer->view = texture_make(d, GL_TEXTURE_BUFFER)) != 0) {
        bind_scratch(d, GL_TEXTURE_BUFFER, buffer->view->id);
        d->f.TexBuffer(GL_TEXTURE_BUFFER, GL_R32UI, buffer->id);
    }
    return buffer->view;
}

void copy_bytes(s_gl *d, s_buffer *source, uint32_t source_offset, s_buffer *destination, uint32_t destination_offset,
                uint32_t size)
{
    d->f.BindBuffer(GL_COPY_READ_BUFFER, source->id);
    d->f.BindBuffer(GL_COPY_WRITE_BUFFER, destination->id);
    d->f.CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, source_offset, destination_offset, size);
}

// ---- images ----

void image_release(s_gl *d, s_image *image)
{
    if (image == 0)
        return;
    for (s_image *&color : d->colors)
        if (color == image)
            color = 0;
    if (d->depth == image)
        d->depth = 0;
    texture_release(d, image->view.texture);
    texture_release(d, image->array_view.texture);
    texture_release(d, image->stencil_view.texture);
    for (uint32_t i = 0; i < image->swizzled_count; i++)
        texture_release(d, image->swizzled[i].texture);
    texture_release(d, image->texture);
    free(image);
}

// A texture that is another way to see an image's (texture views).
s_texture *texture_view(s_gl *d, const s_image *image, GLenum target, uint32_t layers)
{
    if (!d->has_texture_view)
        return 0;
    s_texture *view = texture_make(d, target);
    if (view == 0)
        return 0;
    d->f.TextureView(view->id, target, image->texture->id, format_of(image->internal_format).internal, 0,
                     image->desc.mip_levels, 0, layers);
    bind_scratch(d, target, view->id);
    d->f.TexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    d->f.TexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return view;
}

s_image *image_make(s_gl *d, const s_gpu_image_desc *in)
{
    const s_format &format = format_of(in->format);
    if (format.internal == 0 || in->width == 0 || in->height == 0) {
        log_text(d, "gl: an image of format %s (%ux%u) cannot be made here", gpu_format_name(in->format), in->width,
                 in->height);
        return 0;
    }
    if (format.aspect == k_aspect_color && (in->usage & (k_gpu_image_color_attachment | k_gpu_image_storage)) != 0 &&
        !d->renderable[in->format]) {
        log_text(d, "gl: format %s cannot be drawn into here", gpu_format_name(in->format));
        return 0;
    }
    s_image *image = (s_image *)calloc(1, sizeof(s_image));
    if (image == 0)
        return 0;
    image->desc = *in;
    s_gpu_image_desc &desc = image->desc;
    if (desc.usage == 0)
        desc.usage = k_gpu_image_sampled | k_gpu_image_transfer_dst;
    if (desc.view_type == k_gpu_view_none)
        desc.view_type = k_gpu_view_2d;
    if (desc.depth == 0 || desc.view_type != k_gpu_view_3d)
        desc.depth = 1;
    if (desc.mip_levels == 0)
        desc.mip_levels = 1;
    if (desc.array_layers == 0 || desc.view_type == k_gpu_view_3d)
        desc.array_layers = desc.view_type == k_gpu_view_cube ? 6u : 1u;
    image->aspect = format.aspect;
    image->internal_format = desc.format;
    if (format_is_bc(desc.format) && desc.view_type == k_gpu_view_3d) {
        image->internal_format = bc_decoded_format(desc.format);
        image->decode_bc = 1;
    }
    const bool layered = desc.view_type == k_gpu_view_2d_array || (desc.view_type == k_gpu_view_2d && desc.array_layers > 1u);
    const GLenum target = desc.view_type == k_gpu_view_3d     ? GL_TEXTURE_3D
                          : desc.view_type == k_gpu_view_cube ? GL_TEXTURE_CUBE_MAP
                          : layered                           ? GL_TEXTURE_2D_ARRAY
                                                              : GL_TEXTURE_2D;
    while (d->f.GetError() != 0) {
    }
    image->texture = texture_make(d, target);
    if (image->texture != 0)
        texture_allocate(d, image->texture, image->internal_format, desc.mip_levels, desc.width, desc.height,
                         target == GL_TEXTURE_3D ? desc.depth : desc.array_layers);
    const GLenum error = d->f.GetError();
    if (image->texture == 0 || error != 0) {
        __atomic_fetch_add(&d->memory_failures, 1u, __ATOMIC_RELAXED);
        log_text(d, "gl: a %ux%ux%u %s image (%u levels, %u layers) could not be made (%04x)", desc.width, desc.height,
                 desc.depth, gpu_format_name(desc.format), desc.mip_levels, desc.array_layers, error);
        image_release(d, image);
        return 0;
    }
    d->stats.memory_allocations++;
    // depth reads as RRRR (Vulkan's view of it)
    image->view.swizzle = image->aspect == k_aspect_color ? swizzle_code(desc.swizzle) : 0x03030303u;
    if (layered && desc.view_type == k_gpu_view_2d)
        image->view.texture = texture_view(d, image, GL_TEXTURE_2D, 1);
    if (image->view.texture == 0)
        image->view.texture = texture_keep(image->texture);
    return image;
}

// Texels at `data` (rows `row_pitch` bytes apart, slices `slice_pitch`, in the image's own format) into a box of one level
// and layer. With a buffer bound for unpacking `data` is an offset into it.
void write_texels(s_gl *d, const s_image *image, uint32_t level, uint32_t layer, uint32_t x, uint32_t y, uint32_t width,
                  uint32_t height, uint32_t depth, const uint8_t *data, uint32_t row_pitch, uint32_t slice_pitch)
{
    const GLenum target = image->texture->target;
    const GLenum face = target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + layer : target;
    const bool layered = target == GL_TEXTURE_3D || target == GL_TEXTURE_2D_ARRAY;
    const s_format &format = format_of(image->internal_format);
    uint32_t block_width = 1, block_height = 1, block_bytes = 4;
    gpu_format_block_info(image->desc.format, &block_width, &block_height, &block_bytes);
    bind_scratch(d, target, image->texture->id);
    d->f.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    d->f.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    uint8_t *converted = 0;
    if (image->decode_bc) {
        uint32_t bw, bh, texel = 4;
        gpu_format_block_info(image->internal_format, &bw, &bh, &texel);
        converted = (uint8_t *)malloc((size_t)width * height * depth * texel);
        if (converted == 0)
            return;
        for (uint32_t z = 0; z < depth; z++)
            decode_bc_blocks(image->desc.format, data + (size_t)slice_pitch * z, row_pitch, width, height,
                             converted + (size_t)width * height * texel * z, width * texel);
        data = converted;
        row_pitch = width * texel;
        slice_pitch = row_pitch * height;
        block_width = block_height = 1;
        block_bytes = texel;
    }
    const uint32_t row_bytes = (width + block_width - 1u) / block_width * block_bytes;
    const uint32_t rows = (height + block_height - 1u) / block_height;
    for (uint32_t z = 0; z < depth; z++) {
        const uint8_t *slice = data + (size_t)slice_pitch * z;
        const GLint at = (GLint)(target == GL_TEXTURE_3D ? z : layer);
        // whole slices where the pitch can be told to the driver, else row by row
        const bool whole = row_pitch == row_bytes || (format.format != 0 && row_pitch % block_bytes == 0);
        if (format.format != 0 && whole)
            d->f.PixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(row_pitch / block_bytes));
        const uint32_t step = whole ? rows : 1u;
        for (uint32_t row = 0; row < rows; row += step) {
            const uint8_t *source = slice + (size_t)row_pitch * row;
            const uint32_t top = y + row * block_height, tall = least(step * block_height, height - row * block_height);
            if (format.format == 0 && layered)
                d->f.CompressedTexSubImage3D(target, (GLint)level, (GLint)x, (GLint)top, at, (GLsizei)width, (GLsizei)tall,
                                             1, format.internal, (GLsizei)(row_bytes * step), source);
            else if (format.format == 0)
                d->f.CompressedTexSubImage2D(face, (GLint)level, (GLint)x, (GLint)top, (GLsizei)width, (GLsizei)tall,
                                             format.internal, (GLsizei)(row_bytes * step), source);
            else if (layered)
                d->f.TexSubImage3D(target, (GLint)level, (GLint)x, (GLint)top, at, (GLsizei)width, (GLsizei)tall, 1,
                                   format.format, format.type, source);
            else
                d->f.TexSubImage2D(face, (GLint)level, (GLint)x, (GLint)top, (GLsizei)width, (GLsizei)tall, format.format,
                                   format.type, source);
        }
    }
    free(converted);
}

gpu_result image_upload(s_gl *d, s_image *image, const s_gpu_image_region *regions, uint32_t region_count, const void *data,
                        uint32_t size)
{
    uint32_t block_width, block_height, block_bytes;
    if (image->aspect != k_aspect_color ||
        !gpu_format_block_info(image->desc.format, &block_width, &block_height, &block_bytes)) {
        log_text(d, "gl: image upload into a %s image", gpu_format_name(image->desc.format));
        return k_gpu_unsupported;
    }
    d->f.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (uint32_t i = 0; i < region_count; i++) {
        const s_gpu_image_region &region = regions[i];
        const uint32_t row_bytes = (region.width + block_width - 1u) / block_width * block_bytes;
        const uint32_t row_pitch = region.row_pitch != 0 ? region.row_pitch : row_bytes;
        const uint32_t rows = (region.height + block_height - 1u) / block_height;
        const uint32_t slice_pitch = region.slice_pitch != 0 ? region.slice_pitch : row_pitch * rows;
        const uint32_t layers = region.layer_count != 0 ? region.layer_count : 1u;
        const uint32_t depth = region.depth != 0 ? region.depth : 1u;
        const uint64_t end = (uint64_t)region.offset + (uint64_t)slice_pitch * (depth * layers - 1u) +
                             (uint64_t)row_pitch * (rows - 1u) + row_bytes;
        if (region.width == 0 || region.height == 0 || end > size || row_pitch < row_bytes ||
            region.mip_level >= image->desc.mip_levels || region.width > level_size(image->desc.width, region.mip_level) ||
            region.height > level_size(image->desc.height, region.mip_level) ||
            depth > level_size(image->desc.depth, region.mip_level) ||
            region.base_layer + layers > image->desc.array_layers) {
            log_text(d, "gl: image upload region %u (level %u, %ux%ux%u, layers %u+%u at offset %u) is outside the "
                        "%ux%ux%u image of %u levels and %u layers or the %u bytes of data", i, region.mip_level,
                     region.width, region.height, depth, region.base_layer, layers, region.offset, image->desc.width,
                     image->desc.height, image->desc.depth, image->desc.mip_levels, image->desc.array_layers, size);
            return k_gpu_error;
        }
        for (uint32_t layer = 0; layer < layers; layer++)
            write_texels(d, image, region.mip_level, region.base_layer + layer, 0, 0, region.width, region.height, depth,
                         (const uint8_t *)data + region.offset + (size_t)slice_pitch * depth * layer, row_pitch,
                         slice_pitch);
    }
    return k_gpu_ok;
}

GLuint sampler_make(s_gl *d, const s_gpu_sampler_desc *in)
{
    GLuint id = 0;
    d->f.GenSamplers(1, &id);
    static const GLint k_address[5] = { GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_BORDER,
                                        GL_MIRROR_CLAMP_TO_EDGE };
    const uint32_t modes[3] = { in->address_u, in->address_v, in->address_w };
    static const GLenum k_wrap[3] = { GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R };
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t mode = modes[i] <= k_gpu_address_mirror_clamp_to_edge ? modes[i] : (uint32_t)k_gpu_address_repeat;
        if (mode == k_gpu_address_mirror_clamp_to_edge && !d->has_mirror_clamp)
            mode = k_gpu_address_clamp_to_edge;
        d->f.SamplerParameteri(id, k_wrap[i], k_address[mode]);
    }
    const bool anisotropic = in->max_anisotropy > 1.0f && d->max_anisotropy > 1.0f;
    const bool min_linear = anisotropic || in->min_filter == k_gpu_filter_linear;
    const bool mip_linear = anisotropic || in->mipmap_mode == k_gpu_filter_linear;
    d->f.SamplerParameteri(id, GL_TEXTURE_MAG_FILTER, anisotropic || in->mag_filter == k_gpu_filter_linear ? GL_LINEAR : GL_NEAREST);
    d->f.SamplerParameteri(id, GL_TEXTURE_MIN_FILTER, min_linear ? (mip_linear ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST)
                                                                 : (mip_linear ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST));
    if (anisotropic)
        d->f.SamplerParameterf(id, GL_TEXTURE_MAX_ANISOTROPY,
                               in->max_anisotropy < d->max_anisotropy ? in->max_anisotropy : d->max_anisotropy);
    d->f.SamplerParameterf(id, GL_TEXTURE_LOD_BIAS, in->mip_lod_bias);
    d->f.SamplerParameterf(id, GL_TEXTURE_MIN_LOD, in->min_lod);
    d->f.SamplerParameterf(id, GL_TEXTURE_MAX_LOD, in->max_lod);
    if (in->compare_enable) {
        d->f.SamplerParameteri(id, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        d->f.SamplerParameteri(id, GL_TEXTURE_COMPARE_FUNC, (GLint)(GL_NEVER + (in->compare_op & 7u)));
    }
    const float color = in->border_color == k_gpu_border_opaque_white ? 1.0f : 0.0f;
    const float border[4] = { color, color, color, in->border_color == k_gpu_border_transparent_black ? 0.0f : 1.0f };
    d->f.SamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, border);
    return id;
}

// ---- shaders and programs ----

uint64_t hash_bytes(uint64_t hash, const void *data, size_t size)
{
    const uint8_t *bytes = (const uint8_t *)data;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}
const uint64_t k_hash_start = 14695981039346656037ull;

bool starts_with(const char *text, const char *end, const char *prefix)
{
    for (; *prefix != 0; text++, prefix++)
        if (text >= end || *text != *prefix)
            return false;
    return true;
}

uint32_t parse_number(const char *text, const char *end, uint32_t base, const char **out_end)
{
    uint32_t value = 0;
    for (; text < end; text++) {
        const char c = *text;
        const uint32_t digit = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'A' && c <= 'F' ? (uint32_t)(c - 'A') + 10u : 99u;
        if (digit >= base)
            break;
        value = value * base + digit;
    }
    *out_end = text;
    return value;
}

const char *const k_dimensions[4] = { "2d", "3d", "cube", "stacked" };

// What a module binds, from its declarations (glsl.cpp's names say the universal slots).
s_shader *shader_wrap(const char *text, uint32_t size)
{
    s_shader *shader = (s_shader *)calloc(1, sizeof(s_shader));
    if (shader == 0)
        return 0;
    shader->text = text;
    shader->size = size;
    shader->hash = hash_bytes(k_hash_start, text, size);
    const char *const end = text + size;
    const char *rest;
    for (const char *line = text; line < end;) {
        const char *next = line;
        while (next < end && *next != '\n')
            next++;
        if (starts_with(line, next, "void main("))
            break;
        if (starts_with(line, next, "uniform sampler")) {
            const char *name = line + 15;
            while (name < next && *name != ' ')
                name++;
            if (starts_with(name, next, " xe_tf") && shader->texture_count < k_max_textures) {
                const uint32_t fetch = parse_number(name + 6, next, 10, &rest);
                for (uint32_t dimension = 0; dimension < 4; dimension++) {
                    if (!starts_with(rest + 1, next, k_dimensions[dimension]))
                        continue;
                    const char *variant = rest + 1 + strlen(k_dimensions[dimension]) + 2; // "_s"
                    const uint32_t v = parse_number(variant, next, 10, &variant);
                    if (fetch < 32u && v < 6u)
                        shader->textures[shader->texture_count++] = { (uint8_t)(32u * dimension + fetch),
                                                                      (uint8_t)(XE_SAMPLER_VARIANT_STRIDE * v + fetch) };
                }
            }
        } else if (starts_with(line, next, "uniform usamplerBuffer xe_vertex_stream")) {
            shader->streams = 1;
        } else if (starts_with(line, next, "layout(std430) buffer XeExport")) {
            shader->exports = 1;
        } else if (starts_with(line, next, "#if (XE_VARYINGS & 0x")) {
            shader->inputs |= parse_number(line + 21, next, 16, &rest);
        } else {
            const char *out = line;
            if (starts_with(out, next, "XE_LOC")) { // XE_LOC3 out vec4 xe_g3;
                parse_number(out + 6, next, 10, &rest);
                out = rest + 1;
            }
            if (starts_with(out, next, "out vec4 xe_v") || starts_with(out, next, "out vec4 xe_g"))
                shader->outputs |= 1u << (parse_number(out + 13, next, 10, &rest) & 31u);
        }
        line = next + 1;
    }
    if (shader->exports) {
        shader->exports = 0;
        for (const char *at = text; at < end; at++)
            if (*at == 'x' && starts_with(at, end, "xe_memexport_store("))
                shader->exports++;
        shader->exports--; // (the function itself)
    }
    return shader;
}

struct s_text {
    char data[4096];
    uint32_t length;
    void add(const char *format, ...)
    {
        __builtin_va_list arguments;
        __builtin_va_start(arguments, format);
        const size_t room = sizeof(data) - length;
#if defined(PORT_DATA_HAVE_LIBC_HEADERS)
        const int n = vsnprintf(data + length, room, format, arguments);
#else
        const int n = _vsnprintf(data + length, room, format, arguments);
#endif
        __builtin_va_end(arguments);
        if (n > 0 && (size_t)n < room)
            length += (uint32_t)n;
    }
};

// The #version line, and below 3.30 the extensions that bring what the shaders use of it.
void version_lines(const s_gl *d, s_text *out)
{
    out->length = 0;
    out->add(d->glsl < 150 ? "#version %d\n" : "#version %d core\n", d->glsl);
    if (d->glsl < 330)
        out->add("#extension GL_ARB_explicit_attrib_location : require\n#extension GL_ARB_shader_bit_encoding : require\n");
}

// The lines in front of a module's text (glsl.cpp lists the macros).
void program_prologue(const s_gl *d, const s_program_key &key, s_text *out)
{
    const bool separable = (key.flags & k_program_separable) != 0;
    version_lines(d, out);
    if (separable && d->glsl < 410)
        out->add("#extension GL_ARB_separate_shader_objects : require\n");
    if (d->has_half_packing && d->glsl < 420)
        out->add("#extension GL_ARB_shading_language_packing : require\n");
    if (separable)
        out->add("#define XE_SEPARATE\n");
    if (d->has_half_packing)
        out->add("#define XE_HALF_PACKING\n");
    if (d->has_storage_buffers)
        out->add("#define XE_STORAGE\n");
    if (d->has_clip_control)
        out->add("#define XE_CLIP_CONTROL\n");
    // the names of a geometry shader's outputs matter only where the programs are linked by name
    if (key.stages[k_stage_geometry] != 0)
        out->add("#define XE_GEOMETRY\n");
    if ((key.flags & k_program_points) != 0)
        out->add("#define XE_POINTS\n");
    if ((key.flags & k_program_export_points) != 0)
        out->add("#define XE_EXPORT_POINTS\n");
    else if (!d->has_viewport_float)
        out->add("#define XE_VIEWPORT\n");
    if ((key.flags & k_program_rectangles) != 0)
        out->add("#define XE_RECTS\n");
    if ((key.flags & k_program_grid) != 0)
        out->add("#define XE_TESS_LEVEL %u\n", k_patch_segments);
    out->add("#define XE_STREAMS %d\n#define XE_VARYINGS %d\n", (key.flags & k_program_streams) != 0 ? 16 : 4,
             (int)key.varyings);
    uint32_t location = 0;
    for (uint32_t l = 0; l < k_locations; l++) {
        if (separable && (key.varyings & (1u << l)) != 0)
            out->add("#define XE_LOC%d layout(location = %d)\n", l, location++);
        else
            out->add("#define XE_LOC%d\n", l);
    }
}

const GLenum k_shader_types[k_stage_count] = { GL_VERTEX_SHADER, GL_TESS_CONTROL_SHADER, GL_TESS_EVALUATION_SHADER,
                                               GL_GEOMETRY_SHADER, GL_FRAGMENT_SHADER, GL_COMPUTE_SHADER };

GLuint shader_compile(s_gl *d, GLenum type, const char *prologue, uint32_t prologue_size, const char *text, uint32_t size)
{
    const GLuint shader = d->f.CreateShader(type);
    const GLchar *const strings[2] = { prologue, text };
    const GLint lengths[2] = { (GLint)prologue_size, (GLint)size };
    d->f.ShaderSource(shader, 2, strings, lengths);
    d->f.CompileShader(shader);
    GLint ok = 0;
    d->f.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok)
        return shader;
    char message[1024] = "";
    d->f.GetShaderInfoLog(shader, sizeof(message), 0, message);
    log_text(d, "gl: a shader did not compile (type %04x): %s", type, message);
    d->f.DeleteShader(shader);
    return 0;
}

// Which units and blocks a linked program reads (kept in the program object, not in its binary).
void program_bindings(s_gl *d, GLuint program, const s_program_key &key)
{
    for (uint32_t i = 0; i < k_blocks; i++) {
        const GLuint index = d->f.GetUniformBlockIndex(program, k_block_names[i]);
        if (index != GL_INVALID_INDEX)
            d->f.UniformBlockBinding(program, index, i);
    }
    d->f.UseProgram(program);
    char name[48];
    for (uint32_t stage = 0; stage < k_stage_count; stage++) {
        const s_shader *shader = key.stages[stage];
        if (shader == 0)
            continue;
        const uint32_t base = stage == k_stage_fragment ? 0u : vertex_unit(d, (key.flags & k_program_streams) != 0, shader->texture_count);
        for (uint32_t i = 0; i < shader->texture_count; i++) {
            const s_texture_slot &slot = shader->textures[i];
            snprintf(name, sizeof(name), "xe_tf%u_%s_s%u", slot.image % 32u, k_dimensions[slot.image / 32u],
                     slot.sampler / XE_SAMPLER_VARIANT_STRIDE);
            const GLint location = d->f.GetUniformLocation(program, name);
            if (location >= 0)
                d->f.Uniform1i(location, (GLint)(base + i));
        }
        for (uint32_t s = 0; s < k_streams && shader->streams; s++) {
            snprintf(name, sizeof(name), "xe_vertex_stream%u", s);
            const GLint location = d->f.GetUniformLocation(program, name);
            if (location >= 0)
                d->f.Uniform1i(location, (GLint)(d->stream_unit + s));
        }
        for (uint32_t e = 0; e < k_exports && shader->exports && d->has_storage_buffers; e++) {
            snprintf(name, sizeof(name), "XeExport%u", e);
            const GLuint index = d->f.GetProgramResourceIndex(program, GL_SHADER_STORAGE_BLOCK, name);
            if (index != GL_INVALID_INDEX)
                d->f.ShaderStorageBlockBinding(program, index, e);
        }
    }
    d->f.UseProgram(0);
    if (t_primary == d->serial)
        d->program_set = 0;
}

// The program from its cached binary; 0 when there is none the driver takes.
GLuint program_from_binary(s_gl *d, uint64_t hash, bool separable)
{
    if (!d->has_binaries)
        return 0;
    uint8_t *data = 0;
    uint32_t format = 0, size = 0;
    port_gpu_monitor_lock(d->monitor);
    for (uint32_t i = 0; i < d->binaries.count; i++) {
        const s_binary &b = d->binaries.items[i];
        if (b.key == hash) {
            data = b.data; // (never freed or replaced while the backend lives)
            format = b.format;
            size = b.size;
            break;
        }
    }
    port_gpu_monitor_unlock(d->monitor);
    if (data == 0)
        return 0;
    const GLuint program = d->f.CreateProgram();
    if (separable)
        d->f.ProgramParameteri(program, GL_PROGRAM_SEPARABLE, 1);
    d->f.ProgramBinary(program, format, data, (GLsizei)size);
    GLint ok = 0;
    d->f.GetProgramiv(program, GL_LINK_STATUS, &ok);
    if (ok)
        return program;
    d->f.DeleteProgram(program);
    return 0;
}

void program_keep_binary(s_gl *d, uint64_t hash, GLuint program)
{
    if (!d->has_binaries)
        return;
    GLint size = 0;
    d->f.GetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &size);
    port_gpu_monitor_lock(d->monitor);
    const bool full = d->binary_bytes + (size_t)(size > 0 ? size : 0) > k_binary_bytes;
    port_gpu_monitor_unlock(d->monitor);
    uint8_t *data = size > 0 && !full ? (uint8_t *)malloc((size_t)size) : 0;
    if (data == 0)
        return;
    GLsizei length = 0;
    GLenum format = 0;
    d->f.GetProgramBinary(program, size, &length, &format, data);
    port_gpu_monitor_lock(d->monitor);
    s_binary *slot = 0;
    for (uint32_t i = 0; i < d->binaries.count && slot == 0; i++)
        if (d->binaries.items[i].key == hash)
            slot = &d->binaries.items[i]; // one the driver refused
    if (slot == 0 && length > 0)
        slot = d->binaries.push();
    if (slot != 0 && length > 0) {
        *slot = { hash, format, (uint32_t)length, data };
        d->binary_bytes += (size_t)length;
        data = 0;
    }
    port_gpu_monitor_unlock(d->monitor);
    free(data);
}

GLuint program_link(s_gl *d, const s_program_key &key)
{
    uint32_t textures = key.stages[k_stage_fragment] != 0 ? key.stages[k_stage_fragment]->texture_count : 0u;
    const s_shader *vertex = key.stages[k_stage_vertex];
    if (vertex != 0 && vertex->texture_count != 0 &&
        vertex_unit(d, (key.flags & k_program_streams) != 0, vertex->texture_count) < d->stream_unit)
        textures += vertex->texture_count; // (they share the fragment shader's units)
    if (textures > d->stream_unit) {
        if (report_once(d, k_report_units))
            log_text(d, "gl: a program reads %u textures, the driver has %u units for them (its draws are left out)", textures,
                     d->stream_unit);
        return 0;
    }
    s_text prologue;
    program_prologue(d, key, &prologue);
    const bool separable = (key.flags & k_program_separable) != 0;
    uint64_t hash = hash_bytes(d->binary_seed, prologue.data, prologue.length);
    for (uint32_t stage = 0; stage < k_stage_count; stage++) {
        const uint64_t part = key.stages[stage] != 0 ? key.stages[stage]->hash : stage;
        hash = hash_bytes(hash, &part, sizeof(part));
    }
    GLuint program = program_from_binary(d, hash, separable);
    if (program == 0) {
        GLuint shaders[k_stage_count] = {};
        bool compiled = true;
        for (uint32_t stage = 0; stage < k_stage_count && compiled; stage++) {
            if (key.stages[stage] == 0)
                continue;
            shaders[stage] = shader_compile(d, k_shader_types[stage], prologue.data, prologue.length, key.stages[stage]->text,
                                            key.stages[stage]->size);
            compiled = shaders[stage] != 0;
        }
        if (compiled) {
            program = d->f.CreateProgram();
            if (separable)
                d->f.ProgramParameteri(program, GL_PROGRAM_SEPARABLE, 1);
            if (d->has_binaries)
                d->f.ProgramParameteri(program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, 1);
            for (GLuint shader : shaders)
                if (shader != 0)
                    d->f.AttachShader(program, shader);
            d->f.LinkProgram(program);
            GLint ok = 0;
            d->f.GetProgramiv(program, GL_LINK_STATUS, &ok);
            for (GLuint shader : shaders)
                if (shader != 0)
                    d->f.DetachShader(program, shader);
            if (ok) {
                program_keep_binary(d, hash, program);
                __atomic_fetch_add(&d->pipelines_created, 1u, __ATOMIC_RELAXED);
            } else {
                char message[1024] = "";
                d->f.GetProgramInfoLog(program, sizeof(message), 0, message);
                log_text(d, "gl: a program did not link: %s", message);
                d->f.DeleteProgram(program);
                program = 0;
            }
        }
        for (GLuint shader : shaders)
            if (shader != 0)
                d->f.DeleteShader(shader);
    }
    if (program != 0)
        program_bindings(d, program, key);
    return program;
}

// The program of a key, made on first use (any thread; another one that needs it meanwhile waits); NULL when it cannot be.
s_program *program_get(s_gl *d, const s_program_key &key)
{
    if (!any_context(d))
        return 0;
    port_gpu_monitor_lock(d->monitor);
    for (uint32_t i = 0; i < d->programs.count; i++) {
        s_program *program = d->programs.items[i];
        if (memcmp(&program->key, &key, sizeof(key)) != 0)
            continue;
        while (program->status == k_program_building)
            port_gpu_monitor_wait(d->monitor);
        const bool ready = program->status == k_program_ready;
        port_gpu_monitor_unlock(d->monitor);
        return ready ? program : 0;
    }
    s_program *program = (s_program *)calloc(1, sizeof(s_program));
    s_program **slot = program != 0 ? d->programs.push() : 0;
    if (slot == 0) {
        port_gpu_monitor_unlock(d->monitor);
        free(program);
        return 0;
    }
    memcpy(&program->key, &key, sizeof(key));
    *slot = program;
    port_gpu_monitor_unlock(d->monitor);
    const GLuint id = program_link(d, key);
    if (t_primary != d->serial)
        d->f.Finish(); // the other contexts see the whole program
    port_gpu_monitor_lock(d->monitor);
    program->id = id;
    program->viewport = id != 0 && !d->has_viewport_float ? d->f.GetUniformLocation(id, "xe_viewport") : -1;
    program->export_target = (key.flags & k_program_export_points) != 0 && id != 0 ? d->f.GetUniformLocation(id, "xe_export_target") : -1;
    program->rectangle = (key.flags & k_program_rectangles) != 0 && id != 0 ? d->f.GetUniformLocation(id, "xe_rect") : -1;
    program->status = id != 0 ? k_program_ready : k_program_failed;
    port_gpu_monitor_broadcast(d->monitor);
    port_gpu_monitor_unlock(d->monitor);
    return id != 0 ? program : 0;
}

// The program of a pipeline's stages before the rasterizer (all of them without separate programs) for up to 4 or 16
// vertex streams.
s_program *pipeline_program(s_gl *d, s_pipeline *pipeline, uint32_t streams)
{
    if (pipeline->programs[streams] != 0)
        return pipeline->programs[streams];
    s_program_key key;
    memset(&key, 0, sizeof(key));
    memcpy(key.stages, pipeline->stages, sizeof(key.stages));
    key.varyings = pipeline->varyings;
    key.flags = streams != 0 ? (uint32_t)k_program_streams : 0u;
    if (pipeline->bind_point == k_gpu_bind_graphics) {
        if (d->has_separate) {
            key.stages[k_stage_fragment] = 0;
            key.flags |= k_program_separable;
        } else if (pipeline->state.topology == k_gpu_topology_point_list) {
            key.flags |= k_program_points;
        }
        if (key.stages[k_stage_tess_eval] != 0 && !d->has_tessellation) {
            key.stages[k_stage_vertex] = key.stages[k_stage_tess_eval];
            key.stages[k_stage_tess_control] = key.stages[k_stage_tess_eval] = 0;
            key.flags |= k_program_grid;
        }
        if (key.stages[k_stage_geometry] != 0 && !d->has_geometry) {
            key.stages[k_stage_geometry] = 0;
            key.flags |= k_program_rectangles;
        }
    } else if (!d->has_storage_buffers) {
        key.stages[k_stage_vertex] = key.stages[k_stage_compute];
        key.stages[k_stage_fragment] = d->export_fragment;
        key.stages[k_stage_compute] = 0;
        key.flags |= k_program_export_points;
    }
    return pipeline->programs[streams] = program_get(d, key);
}

s_shader *vertex_stage(const s_pipeline *pipeline)
{
    return pipeline->stages[k_stage_tess_eval] != 0 ? pipeline->stages[k_stage_tess_eval] : pipeline->stages[k_stage_vertex];
}

s_pipeline *graphics_pipeline(s_gl *d, const s_gpu_shader_stage *stages, uint32_t stage_count,
                              const s_gpu_graphics_state &state, uint32_t patch_control_points)
{
    s_pipeline *pipeline = (s_pipeline *)calloc(1, sizeof(s_pipeline));
    if (pipeline == 0)
        return 0;
    pipeline->bind_point = k_gpu_bind_graphics;
    pipeline->state = state;
    pipeline->patch_control_points = patch_control_points;
    for (uint32_t i = 0; i < stage_count; i++) {
        const uint32_t stage = stages[i].stage == k_gpu_stage_vertex         ? (uint32_t)k_stage_vertex
                               : stages[i].stage == k_gpu_stage_tess_control ? (uint32_t)k_stage_tess_control
                               : stages[i].stage == k_gpu_stage_tess_eval    ? (uint32_t)k_stage_tess_eval
                               : stages[i].stage == k_gpu_stage_geometry     ? (uint32_t)k_stage_geometry
                                                                             : (uint32_t)k_stage_fragment;
        pipeline->stages[stage] = pointer_of<s_shader>(stages[i].module);
    }
    if (pipeline->stages[k_stage_vertex] == 0) {
        log_text(d, "gl: a graphics pipeline without a vertex shader");
        free(pipeline);
        return 0;
    }
    const s_shader *last = pipeline->stages[k_stage_geometry] != 0 ? pipeline->stages[k_stage_geometry] : vertex_stage(pipeline);
    pipeline->varyings = last->outputs;
    bool ok = pipeline_program(d, pipeline, 0) != 0;
    if (ok && d->has_separate && pipeline->stages[k_stage_fragment] != 0) {
        s_program_key key;
        memset(&key, 0, sizeof(key));
        key.stages[k_stage_fragment] = pipeline->stages[k_stage_fragment];
        key.varyings = pipeline->varyings;
        key.flags = k_program_separable | (state.topology == k_gpu_topology_point_list ? (uint32_t)k_program_points : 0u);
        pipeline->fragment = program_get(d, key);
        ok = pipeline->fragment != 0;
    }
    if (!ok) {
        free(pipeline);
        return 0;
    }
    return pipeline;
}

// ---- bind groups ----

s_group *group_make(s_gl *d, const s_bind_layout *layout, uint32_t lifetime)
{
    s_group *group = d->free_groups;
    if (group != 0)
        d->free_groups = group->next_free;
    else
        group = (s_group *)malloc(sizeof(s_group));
    if (group == 0)
        return 0;
    memset(group, 0, sizeof(s_group));
    group->kind = layout->kind;
    group->lifetime = lifetime;
    group->frame_serial = d->frame_serial;
    s_array<s_group *> *list = lifetime == k_gpu_bind_cached_textures ? &d->cached_groups
                               : lifetime == k_gpu_bind_persistent    ? 0
                                                                      : &d->frames[d->frame_index].groups;
    if (list != 0) {
        s_group **slot = list != &d->cached_groups && !d->recording ? 0 : list->push();
        if (slot == 0) {
            log_text(d, "gl: a frame bind group outside a frame");
            group_release(d, group);
            return 0;
        }
        *slot = group;
    }
    return group;
}

void group_release(s_gl *d, s_group *group)
{
    for (uint32_t i = 0; i < group->highest_view; i++)
        texture_release(d, group->views[i].texture);
    for (uint32_t i = 0; i < group->highest_sampler; i++)
        sampler_release(d, group->samplers[i]);
    group->highest_view = group->highest_sampler = 0;
    for (s_bind_state &b : d->bind)
        if (b.textures == group)
            b.textures = 0;
    group->next_free = d->free_groups;
    d->free_groups = group;
}

void group_write(s_gl *d, s_group *group, uint32_t slot, uint64_t handle)
{
    if (group->kind != k_bind_textures)
        return;
    if (slot < k_group_images) {
        const s_view *view = pointer_of<const s_view>(handle);
        s_view kept = {};
        if (view != 0)
            kept = { texture_keep(view->texture), view->swizzle };
        texture_release(d, group->views[slot].texture);
        group->views[slot] = kept;
        if (slot >= group->highest_view)
            group->highest_view = slot + 1u;
    } else if (slot - k_group_images < k_group_samplers) {
        const uint32_t i = slot - k_group_images;
        s_sampler *sampler = pointer_of<s_sampler>(handle);
        if (sampler != 0)
            sampler->references++;
        sampler_release(d, group->samplers[i]);
        group->samplers[i] = sampler;
        if (i >= group->highest_sampler)
            group->highest_sampler = i + 1u;
    }
}

// ---- occlusion queries ----

void occlusion_resume(s_gl *d)
{
    s_frame &frame = d->frames[d->frame_index];
    if (d->occlusion_active == 0 || d->occlusion_running != 0 || frame.records == 0)
        return;
    s_occlusion_record &record = frame.records[d->occlusion_active - 1u];
    if (record.query_count >= k_occlusion_record_queries)
        return; // the rest of its draws go uncounted
    if (frame.occlusion_used >= frame.occlusion_queries.count) {
        GLuint *slot = frame.occlusion_queries.count < k_occlusion_records * 2u ? frame.occlusion_queries.push() : 0;
        if (slot == 0)
            return;
        d->f.GenQueries(1, slot);
    }
    const uint32_t index = frame.occlusion_used++;
    record.queries[record.query_count++] = index;
    d->f.BeginQuery(GL_SAMPLES_PASSED, frame.occlusion_queries.items[index]);
    d->occlusion_running = index + 1u;
}

void occlusion_suspend(s_gl *d)
{
    if (d->occlusion_running == 0)
        return;
    d->f.EndQuery(GL_SAMPLES_PASSED);
    d->occlusion_running = 0;
}

uint64_t occlusion_total(s_gl *d, const s_frame &frame, uint32_t record)
{
    uint64_t total = 0;
    const s_occlusion_record &r = frame.records[record];
    for (uint32_t q = 0; q < r.query_count; q++) {
        GLuint samples = 0;
        d->f.GetQueryObjectuiv(frame.occlusion_queries.items[r.queries[q]], GL_QUERY_RESULT, &samples);
        total += samples;
    }
    return total;
}

int occlusion_begin(s_gl *d, uint32_t *out_serial, uint32_t *out_record)
{
    s_frame &frame = d->frames[d->frame_index];
    if (!recording(d, "gpu_occlusion_begin") || frame.records == 0 || frame.occlusion_records >= k_occlusion_records)
        return 0;
    occlusion_suspend(d); // the open record ends
    const uint32_t index = frame.occlusion_records++;
    frame.records[index].query_count = 0;
    d->occlusion_active = index + 1u;
    if (d->rendering)
        occlusion_resume(d);
    *out_serial = frame.serial;
    *out_record = index;
    return 1;
}

int occlusion_result(s_gl *d, uint32_t serial, uint32_t record, uint64_t *out_samples)
{
    *out_samples = 0;
    for (uint32_t i = 0; i < d->frame_count; i++) {
        s_frame &frame = d->frames[i];
        if (frame.results_serial == serial && frame.serial != serial) {
            if (record < frame.result_count)
                *out_samples = frame.results[record];
            return 1;
        }
        if (frame.serial != serial)
            continue;
        if ((d->recording && i == d->frame_index) || !frame.submitted || !primary_take(d))
            return 0; // still being recorded
        const GLenum status = frame.done != 0 ? d->f.ClientWaitSync(frame.done, 0, 0) : GL_ALREADY_SIGNALED;
        if (status != GL_ALREADY_SIGNALED && status != GL_CONDITION_SATISFIED)
            return 0;
        if (record < frame.occlusion_records)
            *out_samples = occlusion_total(d, frame, record);
        return 1;
    }
    return 1; // older than every frame slot: nothing to report
}

// ---- frames ----

void end_rendering(s_gl *d)
{
    // an open occlusion query ends with its rendering and the next begins another: the backend's own draws between
    // renderings are never counted
    occlusion_suspend(d);
    d->rendering = 0;
}

bool wait_frame(s_gl *d, const s_frame &frame)
{
    while (frame.done != 0) {
        const GLenum status = d->f.ClientWaitSync(frame.done, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ull);
        if (status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED)
            return true;
        if (status != GL_TIMEOUT_EXPIRED) {
            log_text(d, "gl: waiting for the GPU failed (%04x)", d->f.GetError());
            __atomic_store_n(&d->lost, 1u, __ATOMIC_RELEASE);
            return false;
        }
    }
    return true;
}

gpu_result frame_begin(s_gl *d)
{
    if (d->recording) {
        log_text(d, "gl: gpu_frame_begin inside a frame");
        return k_gpu_error;
    }
    if (!primary_take(d))
        return k_gpu_error;
    if (d->limit_queue && d->frame_count > 1 && d->frames[d->frame_index].submitted &&
        !wait_frame(d, d->frames[d->frame_index]))
        return k_gpu_device_lost;
    d->frame_index = (d->frame_index + 1u) % d->frame_count;
    s_frame &frame = d->frames[d->frame_index];
    if (frame.submitted && !wait_frame(d, frame))
        return k_gpu_device_lost;
    // the slot's frame is done: its occlusion results and GPU time before its queries are used again
    for (uint32_t r = 0; r < frame.occlusion_records; r++)
        frame.results[r] = occlusion_total(d, frame, r);
    frame.result_count = frame.occlusion_records;
    frame.results_serial = frame.serial;
    if (frame.timestamps_written) {
        uint64_t begin = 0, end = 0;
        d->f.GetQueryObjectui64v(frame.timestamps[0], GL_QUERY_RESULT, &begin);
        d->f.GetQueryObjectui64v(frame.timestamps[1], GL_QUERY_RESULT, &end);
        if (end >= begin) {
            d->stats.gpu_frame_ms = (float)((double)(end - begin) * 1.0e-6);
            d->stats.timed_serial = frame.serial;
        }
        frame.timestamps_written = 0;
    }
    if (frame.done != 0)
        d->f.DeleteSync(frame.done);
    frame.done = 0;
    destroy_retired(d, frame);
    for (uint32_t i = 0; i < frame.groups.count; i++)
        group_release(d, frame.groups.items[i]);
    frame.groups.count = 0;
    frame.serial = ++d->frame_serial;
    frame.submitted = 0;
    frame.occlusion_records = frame.occlusion_used = 0;
    frame.acquired = 0;
    d->recording = 1;
    memset(d->bind, 0, sizeof(d->bind));
    d->occlusion_active = d->occlusion_running = 0;
    d->rendering = 0;
    d->f.QueryCounter(frame.timestamps[0], GL_TIMESTAMP);
    return k_gpu_ok;
}

gpu_result frame_end(s_gl *d, uint32_t wait)
{
    if (!recording(d, "gpu_frame_end"))
        return k_gpu_error;
    s_frame &frame = d->frames[d->frame_index];
    end_rendering(d);
    d->occlusion_active = 0;
    d->f.QueryCounter(frame.timestamps[1], GL_TIMESTAMP);
    frame.timestamps_written = 1;
    frame.done = d->f.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    d->f.Flush();
    frame.submitted = 1;
    d->recording = 0;
    d->present_pending = frame.acquired;
    if (wait && !wait_frame(d, frame))
        return k_gpu_device_lost;
    if (!d->present_pending)
        primary_release(d);
    return k_gpu_ok;
}

// ---- fixed-function state ----

GLenum blend_factor(uint32_t factor)
{
    static const GLenum k_factors[] = { GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_DST_COLOR,
                                        GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA,
                                        GL_ONE_MINUS_DST_ALPHA, GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR,
                                        GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA, GL_SRC_ALPHA_SATURATE };
    return factor <= k_gpu_blend_src_alpha_saturate ? k_factors[factor] : (GLenum)GL_ONE;
}

GLenum blend_op(uint32_t op)
{
    static const GLenum k_ops[] = { GL_FUNC_ADD, GL_FUNC_SUBTRACT, GL_FUNC_REVERSE_SUBTRACT, GL_MIN, GL_MAX };
    return op <= k_gpu_blend_op_max ? k_ops[op] : (GLenum)GL_FUNC_ADD;
}

GLenum stencil_op(uint32_t op)
{
    static const GLenum k_ops[] = { GL_KEEP, GL_ZERO, GL_REPLACE, GL_INCR, GL_DECR, GL_INVERT, GL_INCR_WRAP, GL_DECR_WRAP };
    return k_ops[op & 7u];
}

GLenum compare_function(uint32_t op) { return GL_NEVER + (op & 7u); }

void enable(s_gl *d, GLenum capability, bool on)
{
    if (on)
        d->f.Enable(capability);
    else
        d->f.Disable(capability);
}

bool same_blend(const s_gpu_blend_attachment &a, const s_gpu_blend_attachment &b) { return memcmp(&a, &b, sizeof(a)) == 0; }

bool blends(const s_gpu_blend_attachment &b) { return b.enable && b.write_mask != 0; }

// Without a blend function for each target (OpenGL 4.0): the state of the second of two draws, for the targets that blend
// unlike the first one that does, which `first` leaves out then. False when one draw does it.
bool blend_split(s_gl *d, s_gpu_graphics_state *first, s_gpu_graphics_state *second)
{
    const s_gpu_blend_attachment *functions[2] = {};
    uint32_t others = 0;
    for (uint32_t i = 0; i < first->color_attachment_count && i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        const s_gpu_blend_attachment &b = first->blend[i];
        if (!blends(b))
            continue;
        const uint32_t draw = functions[0] != 0 && memcmp(&b.src_color, &functions[0]->src_color, 6u * sizeof(uint32_t)) != 0;
        if (functions[draw] == 0)
            functions[draw] = &b;
        else if (memcmp(&b.src_color, &functions[draw]->src_color, 6u * sizeof(uint32_t)) != 0 && report_once(d, k_report_blend))
            log_text(d, "gl: a draw blends its targets in three ways (OpenGL 4.0), of which this driver gets two");
        others |= draw << i;
    }
    if (others == 0)
        return false;
    *second = *first;
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        s_gpu_blend_attachment &left_out = ((others >> i) & 1u) != 0 ? first->blend[i] : second->blend[i];
        left_out.enable = left_out.write_mask = 0;
    }
    // depth and stencil are the first draw's to write: the second passes where that one did
    if (first->depth_write) {
        if (first->depth_compare == k_gpu_compare_less)
            second->depth_compare = k_gpu_compare_less_equal;
        else if (first->depth_compare == k_gpu_compare_greater)
            second->depth_compare = k_gpu_compare_greater_equal;
        second->depth_write = 0;
    }
    second->stencil_front.write_mask = second->stencil_back.write_mask = 0;
    return true;
}

void occlusion_resume(s_gl *d);
void occlusion_suspend(s_gl *d);

// Draws, once or twice (blend_split); an occlusion query counts the first.
template <typename Draw> void draw_blended(s_gl *d, const Draw &draw)
{
    s_gpu_graphics_state first, second;
    if (!d->has_blend_indexed) {
        first = d->state_wanted;
        if (blend_split(d, &first, &second)) {
            const s_gpu_graphics_state asked = d->state_wanted;
            d->state_wanted = first;
            draw();
            d->state_wanted = second;
            const bool counting = d->occlusion_running != 0;
            occlusion_suspend(d);
            draw();
            if (counting)
                occlusion_resume(d);
            d->state_wanted = asked;
            return;
        }
    }
    draw();
}

// The draw's state onto the context, what changed since the last draw.
void apply_state(s_gl *d, const s_gpu_graphics_state &now)
{
    s_gpu_graphics_state &set = d->state_set;
    const bool all = !d->state_valid;
#define CHANGED(field) (all || set.field != now.field)
    if (CHANGED(polygon_mode))
        d->f.PolygonMode(GL_FRONT_AND_BACK, now.polygon_mode == k_gpu_polygon_line    ? GL_LINE
                                            : now.polygon_mode == k_gpu_polygon_point ? GL_POINT
                                                                                      : GL_FILL);
    if (CHANGED(cull_mode)) {
        enable(d, GL_CULL_FACE, now.cull_mode != k_gpu_cull_none);
        if (now.cull_mode != k_gpu_cull_none)
            d->f.CullFace(now.cull_mode == k_gpu_cull_front ? GL_FRONT : now.cull_mode == k_gpu_cull_back ? GL_BACK : GL_FRONT_AND_BACK);
    }
    if (CHANGED(front_face)) // (the window's y grows downwards here: the other way round)
        d->f.FrontFace(now.front_face == k_gpu_front_face_counter_clockwise ? GL_CW : GL_CCW);
    if (CHANGED(depth_test))
        enable(d, GL_DEPTH_TEST, now.depth_test != 0);
    if (CHANGED(depth_write))
        d->f.DepthMask(now.depth_write != 0);
    if (CHANGED(depth_compare))
        d->f.DepthFunc(compare_function(now.depth_compare));
    if (CHANGED(depth_bias_enable)) {
        enable(d, GL_POLYGON_OFFSET_FILL, now.depth_bias_enable != 0);
        enable(d, GL_POLYGON_OFFSET_LINE, now.depth_bias_enable != 0);
        enable(d, GL_POLYGON_OFFSET_POINT, now.depth_bias_enable != 0);
    }
    if (now.depth_bias_enable && (CHANGED(depth_bias_enable) || CHANGED(depth_bias_constant) || CHANGED(depth_bias_slope)))
        d->f.PolygonOffset(now.depth_bias_slope, now.depth_bias_constant);
    if (CHANGED(stencil_test))
        enable(d, GL_STENCIL_TEST, now.stencil_test != 0);
    if (all || memcmp(&set.stencil_front, &now.stencil_front, 2u * sizeof(now.stencil_front)) != 0) {
        const s_gpu_stencil_face *faces[2] = { &now.stencil_front, &now.stencil_back };
        for (uint32_t i = 0; i < 2; i++) {
            const GLenum side = i == 0 ? GL_FRONT : GL_BACK;
            d->f.StencilFuncSeparate(side, compare_function(faces[i]->compare_op), (GLint)(faces[i]->reference & 0xffu),
                                     faces[i]->compare_mask);
            d->f.StencilOpSeparate(side, stencil_op(faces[i]->fail_op), stencil_op(faces[i]->depth_fail_op),
                                   stencil_op(faces[i]->pass_op));
            d->f.StencilMaskSeparate(side, faces[i]->write_mask);
        }
    }
    if (CHANGED(alpha_to_coverage))
        enable(d, GL_SAMPLE_ALPHA_TO_COVERAGE, now.alpha_to_coverage != 0);
    for (uint32_t i = 0; i < GPU_MAX_COLOR_ATTACHMENTS; i++) {
        const s_gpu_blend_attachment &b = now.blend[i], &was = set.blend[i];
        if (!all && same_blend(b, was))
            continue;
        if (all || b.write_mask != was.write_mask)
            d->f.ColorMaski(i, (b.write_mask & 1u) != 0, (b.write_mask & 2u) != 0, (b.write_mask & 4u) != 0,
                            (b.write_mask & 8u) != 0);
        if (all || b.enable != was.enable) {
            if (b.enable)
                d->f.Enablei(GL_BLEND, i);
            else
                d->f.Disablei(GL_BLEND, i);
        }
        if (d->has_blend_indexed) {
            d->f.BlendFuncSeparatei(i, blend_factor(b.src_color), blend_factor(b.dst_color), blend_factor(b.src_alpha),
                                    blend_factor(b.dst_alpha));
            d->f.BlendEquationSeparatei(i, blend_op(b.color_op), blend_op(b.alpha_op));
        }
    }
    if (!d->has_blend_indexed) {
        // one blend function for every target: the first's that blends (draw_blended draws again for the others)
        uint32_t first = 0;
        while (first + 1u < GPU_MAX_COLOR_ATTACHMENTS && !blends(now.blend[first]))
            first++;
        const s_gpu_blend_attachment &b = now.blend[first];
        if (b.enable) {
            d->f.BlendFuncSeparate(blend_factor(b.src_color), blend_factor(b.dst_color), blend_factor(b.src_alpha),
                                   blend_factor(b.dst_alpha));
            d->f.BlendEquationSeparate(blend_op(b.color_op), blend_op(b.alpha_op));
        }
    }
    if (all || memcmp(set.blend_constants, now.blend_constants, sizeof(now.blend_constants)) != 0)
        d->f.BlendColor(now.blend_constants[0], now.blend_constants[1], now.blend_constants[2], now.blend_constants[3]);
#undef CHANGED
    if (all) {
        d->f.Enable(GL_SCISSOR_TEST);
        d->f.Enable(GL_FRAMEBUFFER_SRGB); // (sRGB render targets encode, as Direct3D's; the others are not touched)
        for (uint32_t i = 0; i < XE_CLIP_PLANES; i++)
            d->f.Enable(GL_CLIP_DISTANCE0 + i);
    }
    set = now;
    d->state_valid = 1;
}

int32_t floor_int(float value)
{
    const int32_t whole = (int32_t)value;
    return (float)whole > value ? whole - 1 : whole;
}

int32_t greatest(int32_t a, int32_t b) { return a > b ? a : b; }

void apply_viewport(s_gl *d)
{
    if (!d->viewport_valid) {
        const s_viewport &v = d->viewport;
        if (d->has_viewport_float)
            d->f.ViewportIndexedf(0, v.x, v.y, v.width, v.height);
        else {
            // the whole pixels around it; the shaders scale and move into it (glsl.cpp XE_VIEWPORT)
            const int32_t left = floor_int(v.x), top = floor_int(v.y);
            const int32_t width = greatest(-floor_int(-(v.x + v.width)) - left, 1), height = greatest(-floor_int(-(v.y + v.height)) - top, 1);
            d->f.Viewport(left, top, width, height);
            d->viewport_exact[0] = v.width / (float)width;
            d->viewport_exact[1] = v.height / (float)height;
            d->viewport_exact[2] = (2.0f * (v.x - (float)left) + v.width) / (float)width - 1.0f;
            d->viewport_exact[3] = (2.0f * (v.y - (float)top) + v.height) / (float)height - 1.0f;
        }
        d->f.DepthRange(v.min_depth, v.max_depth);
        d->viewport_valid = 1;
    }
    if (!d->scissor_valid) {
        d->f.Scissor(d->scissor.x, d->scissor.y, d->scissor.width, d->scissor.height);
        d->scissor_valid = 1;
    }
}

// ---- a draw's bindings ----

const xe_vertex_fetch *vertex_fetch_block(const s_bind_state &b)
{
    const s_buffer *source = b.cb_buffer[XE_BINDING_VERTEX_FETCH];
    const uint32_t offset = b.cb_offset[XE_BINDING_VERTEX_FETCH];
    if (source == 0 || source->mapped == 0 || offset > source->allocated ||
        source->allocated - offset < sizeof(xe_vertex_fetch))
        return 0;
    return (const xe_vertex_fetch *)(source->mapped + offset);
}

void bind_blocks(s_gl *d, const s_bind_state &b)
{
    for (uint32_t i = 0; i < k_blocks; i++) {
        s_buffer *buffer = b.cb_buffer[i];
        const uint32_t offset = b.cb_offset[i];
        if (buffer == 0 || offset > buffer->allocated || buffer->allocated - offset < k_block_size[i])
            continue;
        sync_range(d, buffer, offset, offset + k_block_size[i]);
        if (d->block_buffer[i] == buffer->id && d->block_offset[i] == offset)
            continue;
        d->f.BindBufferRange(GL_UNIFORM_BUFFER, i, buffer->id, offset, k_block_size[i]);
        d->block_buffer[i] = buffer->id;
        d->block_offset[i] = offset;
        d->stats.dynamic_states++;
    }
}

void bind_textures(s_gl *d, const s_shader *shader, const s_group *group, uint32_t base)
{
    static const GLenum k_targets[4] = { GL_TEXTURE_2D, GL_TEXTURE_3D, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_2D_ARRAY };
    for (uint32_t i = 0; i < shader->texture_count && base + i < d->units; i++) {
        const s_texture_slot &slot = shader->textures[i];
        const s_view *view = group != 0 ? &group->views[slot.image] : 0;
        if (view != 0 && view->texture != 0 && view->texture->target == k_targets[slot.image / 32u])
            bind_texture(d, base + i, view->texture, view->swizzle);
        else
            bind_texture(d, base + i, d->null_textures[slot.image / 32u], k_identity_swizzle);
        const s_sampler *sampler = group != 0 ? group->samplers[slot.sampler] : 0;
        bind_sampler(d, base + i, sampler != 0 ? sampler->id : 0u);
    }
}

void bind_streams(s_gl *d, const s_bind_state &b, uint32_t count, bool exports)
{
    const xe_vertex_fetch *vf = 0;
    for (uint32_t i = 0; i < count; i++) {
        s_buffer *buffer = b.streams[i];
        if (buffer == 0)
            continue; // (the shader reads no element of it)
        bool exported = false;
        for (uint32_t e = 0; e < k_exports && exports; e++)
            exported = exported || b.exports[e] == buffer;
        if (exported || (buffer->memory == k_gpu_memory_upload && !buffer->persistent)) {
            if (vf == 0)
                vf = vertex_fetch_block(b);
            uint32_t begin = 0, end = buffer->size;
            if (vf != 0 && vf->stream[i].size_bytes != 0 && vf->stream[i].address_lo < buffer->allocated) {
                begin = vf->stream[i].address_lo & ~3u;
                const uint64_t last = (uint64_t)vf->stream[i].address_lo + vf->stream[i].size_bytes;
                end = last < buffer->allocated ? align_up((uint32_t)last, 4u) : buffer->allocated;
            }
            if (exported) {
                // read from a copy made now: what the draw writes into the buffer is not to be read by it
                if (buffer->alias == 0)
                    buffer->alias = buffer_make(d, buffer->allocated, k_gpu_buffer_storage, k_gpu_memory_gpu);
                if (buffer->alias != 0 && begin < end) {
                    copy_bytes(d, buffer, begin, buffer->alias, begin, end - begin);
                    buffer = buffer->alias;
                }
            } else {
                sync_range(d, buffer, begin, end);
            }
        }
        if (s_texture *view = buffer_view(d, buffer))
            bind_texture(d, d->stream_unit + i, view, 0);
    }
}

bool bind_exports(s_gl *d, const s_bind_state &b, const s_shader *shader)
{
    if (shader == 0 || !shader->exports || !d->has_storage_buffers)
        return false; // (without storage buffers: export_points)
    bool any = false;
    for (uint32_t e = 0; e < k_exports; e++) {
        if (b.exports[e] == 0)
            continue;
        d->f.BindBufferRange(GL_SHADER_STORAGE_BUFFER, e, b.exports[e]->id, 0, b.exports[e]->allocated);
        any = true;
    }
    return any;
}

// The draw's or dispatch's bindings onto the context. False when it cannot be drawn.
bool prepare(s_gl *d, uint32_t bind_point, const char *caller, bool *out_exports)
{
    *out_exports = false;
    if (!recording(d, caller))
        return false;
    s_bind_state &b = d->bind[bind_point];
    s_pipeline *pipeline = b.pipeline;
    if (pipeline == 0) {
        log_text(d, "gl: %s without a pipeline bound", caller);
        return false;
    }
    const s_group *textures = b.textures;
    if (textures != 0 && (textures->lifetime == k_gpu_bind_frame || textures->lifetime == k_gpu_bind_frame_textures) &&
        textures->frame_serial != d->frame_serial)
        textures = 0; // a frame group of an earlier frame is gone
    const bool compute = bind_point == k_gpu_bind_compute;
    const s_shader *vertex = compute ? pipeline->stages[k_stage_compute] : vertex_stage(pipeline);
    const s_shader *fragment = compute ? 0 : pipeline->stages[k_stage_fragment];
    uint32_t streams = 0;
    if (vertex->streams)
        for (uint32_t i = 4; i < k_streams; i++)
            streams |= b.streams[i] != 0 ? 1u : 0u;
    s_program *program = pipeline_program(d, pipeline, streams);
    if (program == 0)
        return false;
    d->program_used = program;
    if (compute || !d->has_separate) {
        use_program(d, program->id);
    } else {
        GLuint &container = pipeline->containers[streams];
        if (container == 0) {
            d->f.GenProgramPipelines(1, &container);
            GLbitfield stages = GL_VERTEX_SHADER_BIT;
            if (pipeline->stages[k_stage_geometry] != 0)
                stages |= GL_GEOMETRY_SHADER_BIT;
            if (pipeline->stages[k_stage_tess_eval] != 0)
                stages |= GL_TESS_CONTROL_SHADER_BIT | GL_TESS_EVALUATION_SHADER_BIT;
            d->f.UseProgramStages(container, stages, program->id);
            if (pipeline->fragment != 0)
                d->f.UseProgramStages(container, GL_FRAGMENT_SHADER_BIT, pipeline->fragment->id);
        }
        use_program(d, 0); // (a program in use hides the pipeline object)
        if (d->container_set != container) {
            d->f.BindProgramPipeline(container);
            d->container_set = container;
        }
    }
    if (fragment != 0 && fragment->exports && !d->has_storage_buffers && report_once(d, k_report_exports))
        log_text(d, "gl: a pixel shader's memory exports need OpenGL 4.3 (left out)");
    bind_blocks(d, b);
    const bool vertex_exports = bind_exports(d, b, vertex), fragment_exports = bind_exports(d, b, fragment);
    *out_exports = vertex_exports || fragment_exports;
    if (vertex->streams)
        bind_streams(d, b, streams != 0 ? k_streams : 4u, *out_exports);
    bind_textures(d, vertex, textures, vertex_unit(d, streams != 0, vertex->texture_count));
    if (fragment != 0)
        bind_textures(d, fragment, textures, 0);
    if (!compute) {
        apply_state(d, d->state_wanted);
        apply_viewport(d);
        if (program->viewport >= 0 && memcmp(program->viewport_set, d->viewport_exact, sizeof(d->viewport_exact)) != 0) {
            memcpy(program->viewport_set, d->viewport_exact, sizeof(d->viewport_exact));
            if (d->has_separate)
                d->f.ProgramUniform4fv(program->id, program->viewport, 1, d->viewport_exact);
            else
                d->f.Uniform4fv(program->viewport, 1, d->viewport_exact);
        }
    }
    return true;
}

// ---- the backend's own passes ----

const char k_pass_vertex[] =
    "void main() {\n"
    "    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
    "    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

const char k_pass_prologue[] =
    "uniform ivec4 source_rect;\n"
    "uniform ivec4 destination_rect;\n"
    "uniform vec4 parameters;\n"
    "out vec4 result;\n";

// float_to_7e3, float32_to_20e4: edram_7e3.hlsl, depth_pack.hlsl
#define PASS_7E3 \
    "uint to_7e3(float value) {\n" \
    "    uint bits = floatBitsToUint(min(max(value, 0.0), 31.875));\n" \
    "    if (bits < 0x3e800000u) bits = ((bits & 0x7fffffu) | 0x800000u) >> min(125u - (bits >> 23), 24u);\n" \
    "    else bits -= 124u << 23;\n" \
    "    return ((bits + 0x7fffu + ((bits >> 16) & 1u)) >> 16) & 0x3ffu;\n" \
    "}\n" \
    "uvec3 to_7e3(vec3 v) { return uvec3(to_7e3(v.r), to_7e3(v.g), to_7e3(v.b)); }\n"
#define PASS_DEPTH_PACK(encode) \
    "uniform sampler2D source;\n" \
    "uniform usampler2D stencil;\n" \
    encode \
    "void main() {\n" \
    "    ivec2 p = ivec2(gl_FragCoord.xy);\n" \
    "    uint word = (pack_depth(texelFetch(source, p, 0).x) << 8) | (parameters.x != 0.0 ? texelFetch(stencil, p, 0).x & 0xffu : 0u);\n" \
    "    result = vec4((uvec4(word) >> uvec4(0u, 8u, 16u, 24u)) & 0xffu) / 255.0;\n" \
    "}\n"

const char *const k_pass_text[k_pass_count] = {
    // a rectangle of a color image into a rectangle of another, by nearest texel
    "uniform sampler2D source;\n"
    "void main() {\n"
    "    vec2 scale = vec2(source_rect.zw) / vec2(destination_rect.zw);\n"
    "    ivec2 texel = source_rect.xy + ivec2(floor((gl_FragCoord.xy - vec2(destination_rect.xy)) * scale));\n"
    "    result = texelFetch(source, texel, 0);\n"
    "}\n",
    // the display image into the window, whose first row is the bottom one
    "uniform sampler2D source;\n"
    "void main() {\n"
    "    vec2 uv = (gl_FragCoord.xy - vec2(destination_rect.xy)) / vec2(destination_rect.zw);\n"
    "    result = vec4(textureLod(source, vec2(uv.x, 1.0 - uv.y), 0.0).rgb, 1.0);\n"
    "}\n",
    "uniform sampler2D source;\n" PASS_7E3
    "void main() {\n"
    "    vec4 color = texelFetch(source, ivec2(gl_FragCoord.xy), 0);\n"
    "    result = vec4(vec3(to_7e3(color.rgb)) / 1023.0, clamp(color.a, 0.0, 1.0));\n"
    "}\n",
    // pwl_convert.hlsl
    "uniform sampler2D source;\n"
    "float convert(float gamma) {\n"
    "    gamma = clamp(gamma, 0.0, 1.0);\n"
    "    float scale = 1.0 / 1024.0, offset = 0.0;\n"
    "    if (gamma >= 192.0 / 255.0) { scale = 8.0 / 1024.0; offset = -1024.0; }\n"
    "    else if (gamma >= 96.0 / 255.0) { scale = 4.0 / 1024.0; offset = -256.0; }\n"
    "    else if (gamma >= 64.0 / 255.0) { scale = 2.0 / 1024.0; offset = -64.0; }\n"
    "    float value = gamma * ((255.0 * 1024.0) * scale) + offset;\n"
    "    value += trunc(value * scale);\n"
    "    return value * (1.0 / 1023.0);\n"
    "}\n"
    "void main() {\n"
    "    vec4 color = texelFetch(source, ivec2(gl_FragCoord.xy), 0);\n"
    "    result = vec4(convert(color.r), convert(color.g), convert(color.b), color.a);\n"
    "}\n",
    "uniform sampler2D source;\n"
    "float convert(float value) {\n"
    "    value = clamp(value, 0.0, 1.0);\n"
    "    float scale = 1023.0, offset = 0.0;\n"
    "    if (value >= 512.0 / 1023.0) { scale = 1023.0 / 8.0; offset = 128.0 / 255.0; }\n"
    "    else if (value >= 128.0 / 1023.0) { scale = 1023.0 / 4.0; offset = 64.0 / 255.0; }\n"
    "    else if (value >= 64.0 / 1023.0) { scale = 1023.0 / 2.0; offset = 32.0 / 255.0; }\n"
    "    return trunc(value * scale + 1.0 / 64.0) * (1.0 / 255.0) + offset;\n"
    "}\n"
    "void main() {\n"
    "    vec4 color = texelFetch(source, ivec2(gl_FragCoord.xy), 0);\n"
    "    result = vec4(convert(color.r), convert(color.g), convert(color.b), color.a);\n"
    "}\n",
    PASS_DEPTH_PACK("uint pack_depth(float z) {\n"
                    "    uint f = floatBitsToUint(z);\n"
                    "    f = min(f <= 0x7fffffffu ? f : 0u, 0x3ffffff8u);\n"
                    "    uint small = ((f & 0x7fffffu) | 0x800000u) >> min(113u - (f >> 23u), 24u);\n"
                    "    uint f24 = f < 0x38800000u ? small : f + 0xc8000000u;\n"
                    "    f24 += 3u + ((f24 >> 3u) & 1u);\n"
                    "    return (f24 >> 3u) & 0xffffffu;\n"
                    "}\n"),
    PASS_DEPTH_PACK("uint pack_depth(float z) { return uint(clamp(z, 0.0, 1.0) * 16777215.0 + 0.5); }\n"),
    // display_gamma.hlsl
    "uniform sampler2D source;\n"
    "layout(std140) uniform ramp {\n    uvec4 header;\n    uvec4 table[256];\n};\n" PASS_7E3
    "float pwl(uint i, uint segment) {\n"
    "    float base = float((segment & 0xffffu) >> 6), delta = float((i & 7u) * (segment >> 22));\n"
    "    return clamp((base + delta * (1.0 / 8.0)) * (1.0 / 1023.0), 0.0, 1.0);\n"
    "}\n"
    "float entry(uint word) { return float(word >> 6) * (1.0 / 1023.0); }\n"
    "void main() {\n"
    "    vec3 raw = texelFetch(source, ivec2(gl_FragCoord.xy), 0).rgb, color = clamp(raw, 0.0, 1.0);\n"
    "    if (header.x == 2u) {\n"
    "        uvec3 i = header.y != 0u ? to_7e3(raw) : uvec3(color * 1023.0 + 0.5);\n"
    "        color = vec3(pwl(i.r, table[i.r >> 3].x), pwl(i.g, table[i.g >> 3].y), pwl(i.b, table[i.b >> 3].z));\n"
    "    } else if (header.x == 1u) {\n"
    "        uvec3 i = header.y != 0u ? uvec3(vec3(to_7e3(raw)) * (255.0 / 1023.0) + 0.5) : uvec3(color * 255.0 + 0.5);\n"
    "        color = vec3(entry(table[i.r].x), entry(table[i.g].y), entry(table[i.b].z));\n"
    "    } else if (header.y != 0u) {\n"
    "        color = vec3(to_7e3(raw)) * (1.0 / 1023.0);\n"
    "    }\n"
    "    result = vec4(color, 1.0);\n"
    "}\n",
    // resolve_scale.hlsl
    "uniform sampler2D source;\n"
    "void main() {\n"
    "    vec4 v = texelFetch(source, ivec2(gl_FragCoord.xy), 0) * parameters.x;\n"
    "    result = parameters.y != 0.0 ? clamp(v, parameters.z, parameters.w) : v;\n"
    "}\n",
    // resolve_downscale.hlsl
    "uniform sampler2D source;\n"
    "void main() {\n"
    "    ivec2 n = source_rect.zw / destination_rect.zw, first = ivec2(gl_FragCoord.xy) * n;\n"
    "    vec4 sum = vec4(0.0);\n"
    "    for (int y = 0; y < n.y; y++)\n"
    "        for (int x = 0; x < n.x; x++) sum += texelFetch(source, first + ivec2(x, y), 0);\n"
    "    result = sum / float(n.x * n.y);\n"
    "}\n",
};

s_pass *pass_ready(s_gl *d, uint32_t index)
{
    s_pass &pass = d->passes[index];
    if (pass.program != 0)
        return &pass;
    if (pass.failed)
        return 0;
    pass.failed = 1;
    s_text lines;
    version_lines(d, &lines);
    const GLuint vertex = shader_compile(d, GL_VERTEX_SHADER, lines.data, lines.length, k_pass_vertex, (uint32_t)strlen(k_pass_vertex));
    lines.add("%s", k_pass_prologue);
    const GLuint fragment = shader_compile(d, GL_FRAGMENT_SHADER, lines.data, lines.length, k_pass_text[index],
                                           (uint32_t)strlen(k_pass_text[index]));
    if (vertex != 0 && fragment != 0) {
        const GLuint program = d->f.CreateProgram();
        d->f.AttachShader(program, vertex);
        d->f.AttachShader(program, fragment);
        d->f.LinkProgram(program);
        GLint ok = 0;
        d->f.GetProgramiv(program, GL_LINK_STATUS, &ok);
        if (ok) {
            pass.program = program;
            pass.failed = 0;
            use_program(d, program);
            pass.source = d->f.GetUniformLocation(program, "source_rect");
            pass.destination = d->f.GetUniformLocation(program, "destination_rect");
            pass.parameters = d->f.GetUniformLocation(program, "parameters");
            d->f.Uniform1i(d->f.GetUniformLocation(program, "source"), 0);
            const GLint stencil = d->f.GetUniformLocation(program, "stencil");
            if (stencil >= 0)
                d->f.Uniform1i(stencil, 1);
            const GLuint ramp = d->f.GetUniformBlockIndex(program, "ramp");
            if (ramp != GL_INVALID_INDEX)
                d->f.UniformBlockBinding(program, ramp, 0);
        } else {
            char message[512] = "";
            d->f.GetProgramInfoLog(program, sizeof(message), 0, message);
            log_text(d, "gl: the backend's pass %u did not link: %s", index, message);
            d->f.DeleteProgram(program);
        }
    }
    d->f.DeleteShader(vertex);
    d->f.DeleteShader(fragment);
    return pass.program != 0 ? &pass : 0;
}

// A pass over `rect` of the framebuffer bound for drawing; `source` (and `stencil`) without their swizzles.
void pass_draw(s_gl *d, s_pass *pass, s_texture *source, uint32_t swizzle, s_texture *stencil, const s_rectangle &from,
               const s_rectangle &rect, const float parameters[4], bool window)
{
    use_program(d, pass->program);
    static const float k_zeros[4] = {};
    d->f.Uniform4iv(pass->source, 1, &from.x);
    d->f.Uniform4iv(pass->destination, 1, &rect.x);
    d->f.Uniform4fv(pass->parameters, 1, parameters != 0 ? parameters : k_zeros);
    bind_texture(d, 0, source, swizzle);
    bind_sampler(d, 0, window ? d->linear_clamp : 0u);
    if (stencil != 0) {
        bind_texture(d, 1, stencil, k_identity_swizzle);
        bind_sampler(d, 1, 0);
    }
    s_gpu_graphics_state state;
    gpu_graphics_state_default(&state, k_gpu_format_r8g8b8a8_unorm, k_gpu_format_undefined);
    apply_state(d, state);
    for (uint32_t i = 0; i < XE_CLIP_PLANES; i++)
        d->f.Disable(GL_CLIP_DISTANCE0 + i); // the vertex shader writes none
    if (window)
        d->f.Disable(GL_FRAMEBUFFER_SRGB); // the picture's values are the display's
    d->f.Viewport(rect.x, rect.y, rect.width, rect.height);
    d->f.DepthRange(0.0, 1.0);
    d->f.Scissor(rect.x, rect.y, rect.width, rect.height);
    d->f.DrawArrays(GL_TRIANGLES, 0, 3);
    d->state_valid = d->viewport_valid = d->scissor_valid = 0;
}

// A pass into level 0 of an image.
bool image_pass(s_gl *d, uint32_t index, const char *name, s_image *source, s_texture *stencil, s_image *destination,
                const s_rectangle &rect, const float parameters[4])
{
    if (!recording(d, name))
        return false;
    if (d->rendering)
        end_rendering(d);
    s_pass *pass = pass_ready(d, index);
    if (pass == 0 || !d->renderable[destination->desc.format] || framebuffer_color(d, GL_DRAW_FRAMEBUFFER, destination, 0, 0) == 0)
        return false;
    const s_rectangle from = { 0, 0, (int32_t)source->desc.width, (int32_t)source->desc.height };
    pass_draw(d, pass, source->texture, k_identity_swizzle, stencil, from, rect, parameters, false);
    return true;
}

s_rectangle whole_image(const s_image *image) { return { 0, 0, (int32_t)image->desc.width, (int32_t)image->desc.height }; }

// ---- rendering ----

void set_viewport(s_gl *d, const s_viewport &viewport)
{
    if (d->viewport_valid && memcmp(&d->viewport, &viewport, sizeof(viewport)) == 0)
        return;
    d->viewport = viewport;
    d->viewport_valid = 0;
}

void set_scissor(s_gl *d, const s_rectangle &scissor)
{
    if (d->scissor_valid && memcmp(&d->scissor, &scissor, sizeof(scissor)) == 0)
        return;
    d->scissor = scissor;
    d->scissor_valid = 0;
}

// Clears rectangles of the current rendering's attachments.
void clear_rects(s_gl *d, const s_gpu_clear *clear, const s_rectangle *rects, uint32_t count)
{
    uint32_t colors = 0;
    if ((clear->flags & k_gpu_clear_color) != 0)
        for (uint32_t i = 0; i < d->color_count; i++)
            if (d->colors[i] != 0 && (clear->color_mask & (1u << i)) != 0)
                colors |= 1u << i;
    const bool depth = (clear->flags & k_gpu_clear_depth) != 0 && d->depth != 0;
    const bool stencil = (clear->flags & k_gpu_clear_stencil) != 0 && d->depth != 0;
    if (colors == 0 && !depth && !stencil)
        return;
    // clears obey the scissor and the write masks
    d->f.Enable(GL_SCISSOR_TEST);
    d->f.Enable(GL_FRAMEBUFFER_SRGB);
    for (uint32_t i = 0; i < d->color_count; i++)
        if ((colors & (1u << i)) != 0)
            d->f.ColorMaski(i, 1, 1, 1, 1);
    if (depth)
        d->f.DepthMask(1);
    if (stencil)
        d->f.StencilMaskSeparate(GL_FRONT_AND_BACK, 0xffu);
    const GLint stencil_value = (GLint)(clear->stencil & 0xffu);
    for (uint32_t r = 0; r < count; r++) {
        d->f.Scissor(rects[r].x, rects[r].y, rects[r].width, rects[r].height);
        for (uint32_t i = 0; i < d->color_count; i++)
            if ((colors & (1u << i)) != 0)
                d->f.ClearBufferfv(GL_COLOR, (GLint)i, clear->color);
        if (depth && stencil)
            d->f.ClearBufferfi(GL_DEPTH_STENCIL, 0, clear->depth, stencil_value);
        else if (depth)
            d->f.ClearBufferfv(GL_DEPTH, 0, &clear->depth);
        else if (stencil)
            d->f.ClearBufferiv(GL_STENCIL, 0, &stencil_value);
    }
    d->state_valid = d->scissor_valid = 0;
}

void begin_rendering(s_gl *d, s_gpu_image *const *colors_in, uint32_t color_count, s_gpu_image *depth_in,
                     const s_gpu_clear *clear)
{
    if (!recording(d, "gpu_cmd_begin_rendering"))
        return;
    if (d->rendering)
        end_rendering(d);
    color_count = least(color_count, GPU_MAX_COLOR_ATTACHMENTS);
    while (color_count != 0 && colors_in[color_count - 1u] == 0)
        color_count--;
    uint32_t width = 0, height = 0;
    s_attachment attachments[GPU_MAX_COLOR_ATTACHMENTS] = {};
    s_image *depth = (s_image *)depth_in;
    if (depth != 0 && (depth->aspect & k_aspect_depth) == 0) {
        log_text(d, "gl: gpu_cmd_begin_rendering: the depth attachment is not a depth / stencil image");
        depth = 0;
    }
    memset(d->colors, 0, sizeof(d->colors));
    for (uint32_t i = 0; i <= color_count; i++) {
        s_image *image = i < color_count ? (s_image *)colors_in[i] : depth;
        if (image == 0)
            continue;
        if (i < color_count) {
            if (!d->renderable[image->desc.format]) {
                log_text(d, "gl: gpu_cmd_begin_rendering: color attachment %u is not a render target", i);
                continue;
            }
            d->colors[i] = image;
            attachments[i] = attachment_of(image, 0, 0);
        }
        width = width == 0 ? image->desc.width : least(width, image->desc.width);
        height = height == 0 ? image->desc.height : least(height, image->desc.height);
    }
    if (width == 0) {
        log_text(d, "gl: begin rendering without attachments");
        return;
    }
    if (framebuffer_of(d, GL_DRAW_FRAMEBUFFER, attachments, color_count, attachment_of(depth, 0, 0)) == 0)
        return;
    d->color_count = color_count;
    d->depth = depth;
    d->rendering = 1;
    d->rendering_width = width;
    d->rendering_height = height;
    set_viewport(d, { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f });
    const s_rectangle area = { 0, 0, (int32_t)width, (int32_t)height };
    set_scissor(d, area);
    if (clear != 0)
        clear_rects(d, clear, &area, 1);
    occlusion_resume(d);
}

void clear_attachments(s_gl *d, const s_gpu_clear *clear, const int32_t *rects, uint32_t rect_count)
{
    if (!recording(d, "gpu_cmd_clear_attachments") || clear == 0)
        return;
    if (!d->rendering) {
        log_text(d, "gl: gpu_cmd_clear_attachments outside rendering");
        return;
    }
    const s_rectangle whole = { 0, 0, (int32_t)d->rendering_width, (int32_t)d->rendering_height };
    if (rects == 0 || rect_count == 0) {
        clear_rects(d, clear, &whole, 1);
        return;
    }
    for (uint32_t i = 0; i < rect_count; i++) {
        const int32_t x0 = rects[4 * i] < 0 ? 0 : rects[4 * i], y0 = rects[4 * i + 1] < 0 ? 0 : rects[4 * i + 1];
        const int32_t x1 = rects[4 * i + 2] > whole.width ? whole.width : rects[4 * i + 2];
        const int32_t y1 = rects[4 * i + 3] > whole.height ? whole.height : rects[4 * i + 3];
        const s_rectangle rect = { x0, y0, x1 - x0, y1 - y0 };
        if (x1 > x0 && y1 > y0)
            clear_rects(d, clear, &rect, 1);
    }
}

// ---- drawing ----

GLenum topology_of(const s_pipeline *pipeline, const s_gpu_graphics_state &state)
{
    if (pipeline->stages[k_stage_tess_eval] != 0)
        return GL_PATCHES; // (without a tessellator draw_indexed draws the grid)
    switch (state.topology) {
    case k_gpu_topology_point_list: return GL_POINTS;
    case k_gpu_topology_line_list: return GL_LINES;
    case k_gpu_topology_line_strip: return GL_LINE_STRIP;
    case k_gpu_topology_triangle_strip: return GL_TRIANGLE_STRIP;
    case k_gpu_topology_triangle_fan: return GL_TRIANGLE_FAN;
    default: return GL_TRIANGLES;
    }
}

void bind_pipeline(s_gl *d, const s_pipeline *pipeline, const s_gpu_graphics_state *state)
{
    if (!recording(d, "gpu_cmd_bind_pipeline") || pipeline == 0)
        return;
    s_bind_state &b = d->bind[pipeline->bind_point == k_gpu_bind_compute ? 1 : 0];
    if (b.pipeline == pipeline)
        d->stats.pipelines_skipped++;
    else
        d->stats.pipelines++;
    b.pipeline = (s_pipeline *)pipeline;
    if (pipeline->bind_point == k_gpu_bind_graphics)
        d->state_wanted = state != 0 ? *state : pipeline->state;
}

void bind_group(s_gl *d, const s_pipeline *pipeline, gpu_bind_group handle, uint32_t offset_count, const uint32_t *offsets)
{
    s_group *group = pointer_of<s_group>(handle);
    if (!recording(d, "gpu_cmd_bind_group") || pipeline == 0 || group == 0)
        return;
    s_bind_state &b = d->bind[pipeline->bind_point == k_gpu_bind_compute ? 1 : 0];
    d->stats.sets++;
    if (group->kind != k_bind_constants) {
        b.textures = group;
        return;
    }
    uint32_t next = 0;
    for (uint32_t i = 0; i < k_blocks; i++) {
        b.cb_buffer[i] = group->buffers[i];
        if (group->buffers[i] == 0)
            continue;
        b.cb_offset[i] = group->offsets[i] + (next < offset_count ? offsets[next] : 0u);
        next++;
    }
}

GLenum draw_begin(s_gl *d, const char *caller, bool *out_exports)
{
    if (!d->rendering) {
        log_text(d, "gl: %s outside rendering", caller);
        return k_unknown;
    }
    if (!prepare(d, k_gpu_bind_graphics, caller, out_exports))
        return k_unknown;
    const s_pipeline *pipeline = d->bind[0].pipeline;
    const GLenum mode = topology_of(pipeline, d->state_wanted);
    if (mode == GL_PATCHES && d->has_tessellation)
        d->f.PatchParameteri(GL_PATCH_VERTICES, (GLint)(pipeline->patch_control_points != 0 ? pipeline->patch_control_points : 3u));
    return mode;
}

// Whether the pipeline's rectangles are drawn without its geometry shader.
bool draws_rectangles(const s_gl *d) { return !d->has_geometry && d->bind[0].pipeline->stages[k_stage_geometry] != 0; }

// `count` rectangles, each an instance of a strip of four (glsl.cpp XE_RECTS): the first one's vertices are `ids`, the
// next one's `step` later.
void draw_rectangles(s_gl *d, const GLint ids[3], GLint step, uint32_t count)
{
    const GLint rectangle[4] = { ids[0], ids[1], ids[2], step };
    d->f.Uniform4iv(d->program_used->rectangle, 1, rectangle); // (without separate programs: the program in use)
    d->f.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)count);
}

void draw(s_gl *d, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex)
{
    bool exports;
    const GLenum mode = draw_begin(d, "gpu_cmd_draw", &exports);
    if (mode == k_unknown)
        return;
    if (draws_rectangles(d)) {
        const GLint first = (GLint)first_vertex, ids[3] = { first, first + 1, first + 2 };
        draw_rectangles(d, ids, 3, vertex_count / 3u);
        return;
    }
    if (instance_count == 1u)
        d->f.DrawArrays(mode, (GLint)first_vertex, (GLsizei)vertex_count);
    else
        d->f.DrawArraysInstanced(mode, (GLint)first_vertex, (GLsizei)vertex_count, (GLsizei)instance_count);
    if (exports)
        d->f.MemoryBarrier(GL_ALL_BARRIER_BITS);
}

void draw_indexed(s_gl *d, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset)
{
    if (d->index_buffer == 0) {
        log_text(d, "gl: gpu_cmd_draw_indexed without an index buffer");
        return;
    }
    bool exports;
    const GLenum mode = draw_begin(d, "gpu_cmd_draw_indexed", &exports);
    if (mode == k_unknown)
        return;
    if (mode == GL_PATCHES && !d->has_tessellation) { // (the indices are the patches' edge factors)
        d->f.DrawArraysInstanced(GL_TRIANGLES, 0, (GLsizei)(3u * k_patch_segments * k_patch_segments), (GLsizei)(index_count / 3u));
        return;
    }
    const uint32_t index_bytes = d->index_type == k_gpu_index_uint16 ? 2u : 4u;
    const uint64_t begin = (uint64_t)d->index_offset + (uint64_t)first_index * index_bytes;
    if (begin + (uint64_t)index_count * index_bytes > d->index_buffer->allocated)
        return; // past the buffer
    if (draws_rectangles(d)) {
        // the indices are read here: a rectangle a draw
        const uint32_t bytes = index_count * index_bytes;
        uint8_t *fetched = 0;
        const uint8_t *indices = d->index_buffer->mapped;
        if (indices != 0) {
            indices += begin;
        } else { // in device memory: fetched, which waits for the GPU
            if ((fetched = (uint8_t *)malloc(bytes)) == 0)
                return;
            d->f.BindBuffer(GL_COPY_READ_BUFFER, d->index_buffer->id);
            d->f.GetBufferSubData(GL_COPY_READ_BUFFER, (GLintptr)begin, (GLsizeiptr)bytes, fetched);
            indices = fetched;
        }
        for (uint32_t r = 0; r + 3u <= index_count; r += 3u) {
            GLint ids[3];
            for (uint32_t k = 0; k < 3u; k++) {
                uint32_t index = 0;
                memcpy(&index, indices + (size_t)(r + k) * index_bytes, index_bytes);
                ids[k] = (GLint)index + vertex_offset;
            }
            draw_rectangles(d, ids, 0, 1);
        }
        free(fetched);
        return;
    }
    sync_range(d, d->index_buffer, (uint32_t)begin, (uint32_t)begin + index_count * index_bytes);
    if (d->index_set != d->index_buffer->id) {
        d->f.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, d->index_buffer->id);
        d->index_set = d->index_buffer->id;
    }
    // the all-ones index ends a strip where the draw says so; in lists it is an index like any other
    const uint32_t restart = !d->state_wanted.primitive_restart ? 1u : index_bytes == 2u ? 0xffffu : 0xffffffffu;
    if (d->restart_index_set != restart) {
        enable(d, GL_PRIMITIVE_RESTART, restart != 1u);
        if (restart != 1u)
            d->f.PrimitiveRestartIndex(restart);
        d->restart_index_set = restart;
    }
    const GLenum type = index_bytes == 2u ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;
    const void *offset = (const void *)(uintptr_t)begin;
    if (instance_count == 1u)
        d->f.DrawElementsBaseVertex(mode, (GLsizei)index_count, type, offset, vertex_offset);
    else
        d->f.DrawElementsInstancedBaseVertex(mode, (GLsizei)index_count, type, offset, (GLsizei)instance_count, vertex_offset);
    if (exports)
        d->f.MemoryBarrier(GL_ALL_BARRIER_BITS);
}

// `words` of a buffer from word `first` into the export target (whole rows, then the rest), or back.
void export_move(s_gl *d, const s_texture *target, const s_buffer *buffer, uint32_t first, uint32_t words, bool back)
{
    const GLenum point = back ? GL_PIXEL_PACK_BUFFER : GL_PIXEL_UNPACK_BUFFER;
    d->f.BindBuffer(point, buffer->id);
    d->f.PixelStorei(back ? GL_PACK_ALIGNMENT : GL_UNPACK_ALIGNMENT, 4);
    d->f.PixelStorei(back ? GL_PACK_ROW_LENGTH : GL_UNPACK_ROW_LENGTH, 0);
    if (!back)
        bind_scratch(d, GL_TEXTURE_2D, target->id);
    const uint32_t rows = words / k_export_width;
    for (uint32_t part = 0; part < 2u; part++) {
        const uint32_t width = part == 0 ? k_export_width : words % k_export_width, height = part == 0 ? rows : 1u;
        void *at = (void *)(uintptr_t)(((size_t)first + (part == 0 ? 0u : rows * k_export_width)) * 4u);
        if (width == 0 || height == 0)
            continue;
        if (back)
            d->f.ReadPixels(0, part == 0 ? 0 : (GLint)rows, (GLsizei)width, (GLsizei)height, GL_RED_INTEGER, GL_UNSIGNED_INT, at);
        else
            d->f.TexSubImage2D(GL_TEXTURE_2D, 0, 0, part == 0 ? 0 : (GLint)rows, (GLsizei)width, (GLsizei)height, GL_RED_INTEGER,
                               GL_UNSIGNED_INT, at);
    }
    d->f.BindBuffer(point, 0);
}

// A memory export dispatch without storage buffers. The compute shader runs as a vertex shader: instance i of vertex v
// draws the i-th word invocation v writes as a point of an R32UI target that holds the exported range, which then goes
// back into the buffer. All ranges are drawn before the first is written: the shader reads what it updates.
void export_points(s_gl *d, uint32_t invocations)
{
    s_bind_state &b = d->bind[k_gpu_bind_compute];
    if (!recording(d, "gpu_cmd_dispatch") || b.pipeline == 0)
        return;
    const s_shader *shader = b.pipeline->stages[k_stage_compute];
    const s_buffer *system = b.cb_buffer[XE_BINDING_SYSTEM];
    const uint32_t offset = b.cb_offset[XE_BINDING_SYSTEM];
    if (shader == 0 || !shader->exports || system == 0 || system->mapped == 0 || offset > system->allocated ||
        system->allocated - offset < k_block_size[XE_BINDING_SYSTEM])
        return;
    uint32_t ranges[k_exports][4];
    memcpy(ranges, ((const xe_system *)(system->mapped + offset))->memexport, sizeof(ranges));
    uint32_t drawn = 0;
    for (uint32_t e = 0; e < k_exports; e++) {
        const uint32_t first = ranges[e][2] / 4u, words = ranges[e][1];
        if (b.exports[e] == 0 || words == 0 || first > b.exports[e]->allocated / 4u ||
            words > b.exports[e]->allocated / 4u - first)
            continue;
        const uint32_t rows = (words + k_export_width - 1u) / k_export_width;
        if (d->export_rows[e] < rows) {
            texture_release(d, d->export_targets[e]);
            d->export_rows[e] = 0;
            if ((d->export_targets[e] = texture_make(d, GL_TEXTURE_2D)) == 0)
                continue;
            d->export_rows[e] = align_up(rows, 64u);
            texture_allocate(d, d->export_targets[e], k_gpu_format_r32_uint, 1, k_export_width, d->export_rows[e], 1);
        }
        export_move(d, d->export_targets[e], b.exports[e], first, words, false);
        drawn |= 1u << e;
    }
    bool exports;
    if (drawn == 0 || !prepare(d, k_gpu_bind_compute, "gpu_cmd_dispatch", &exports))
        return;
    s_gpu_graphics_state state;
    gpu_graphics_state_default(&state, k_gpu_format_r32_uint, k_gpu_format_undefined);
    apply_state(d, state);
    for (uint32_t i = 0; i < XE_CLIP_PLANES; i++)
        d->f.Disable(GL_CLIP_DISTANCE0 + i);
    d->f.DepthRange(0.0, 1.0);
    const s_attachment none = {};
    for (uint32_t back = 0; back < 2u; back++)
        for (uint32_t e = 0; e < k_exports; e++) {
            if ((drawn & (1u << e)) == 0)
                continue;
            const s_attachment color = { d->export_targets[e]->id, GL_TEXTURE_2D, 0, 0 };
            if (framebuffer_of(d, back ? GL_READ_FRAMEBUFFER : GL_DRAW_FRAMEBUFFER, &color, 1, none) == 0)
                continue;
            const int32_t first = (int32_t)(ranges[e][2] / 4u), rows = (int32_t)d->export_rows[e];
            if (back) {
                export_move(d, d->export_targets[e], b.exports[e], (uint32_t)first, ranges[e][1], true);
                continue;
            }
            const GLint target[4] = { (GLint)e, first, (GLint)k_export_width, rows };
            d->f.Uniform4iv(d->program_used->export_target, 1, target);
            d->f.Viewport(0, 0, (GLsizei)k_export_width, rows);
            d->f.Scissor(0, 0, (GLsizei)k_export_width, rows);
            d->f.DrawArraysInstanced(GL_POINTS, 0, (GLsizei)invocations, (GLsizei)(shader->exports * 4u));
        }
    d->state_valid = d->viewport_valid = d->scissor_valid = 0;
}

void dispatch(s_gl *d, uint32_t x, uint32_t y, uint32_t z)
{
    if (d->rendering)
        end_rendering(d);
    if (!d->has_storage_buffers) {
        export_points(d, x * y * z * 64u); // (the shaders' local_size_x)
        return;
    }
    bool exports;
    if (!prepare(d, k_gpu_bind_compute, "gpu_cmd_dispatch", &exports))
        return;
    d->f.DispatchCompute(x, y, z);
    d->f.MemoryBarrier(GL_ALL_BARRIER_BITS);
}

// ---- copies ----

// One axis of a copy clipped to both images. False when nothing is left.
bool clip_axis(int32_t &source, uint32_t source_extent, int32_t &destination, uint32_t destination_extent, uint32_t &size)
{
    const int32_t below = source < destination ? source : destination;
    if (below < 0) {
        if ((uint32_t)-below >= size)
            return false;
        size -= (uint32_t)-below;
        source -= below;
        destination -= below;
    }
    if ((uint32_t)source >= source_extent || (uint32_t)destination >= destination_extent)
        return false;
    size = least(size, least(source_extent - (uint32_t)source, destination_extent - (uint32_t)destination));
    return size != 0;
}

void level_extent(const s_image *image, uint32_t level, uint32_t *width, uint32_t *height)
{
    uint32_t block_width = 1, block_height = 1, block_bytes = 4;
    gpu_format_block_info(image->internal_format, &block_width, &block_height, &block_bytes);
    *width = align_up(level_size(image->desc.width, level), block_width);
    *height = align_up(level_size(image->desc.height, level), block_height);
}

// Texels as they are between two images of one internal format.
void copy_texels(s_gl *d, s_image *source, int32_t sx, int32_t sy, s_image *destination, uint32_t level, uint32_t layer,
                 int32_t dx, int32_t dy, uint32_t width, uint32_t height)
{
    uint32_t source_width, source_height, destination_width, destination_height;
    level_extent(source, 0, &source_width, &source_height);
    level_extent(destination, level, &destination_width, &destination_height);
    const uint32_t layers = destination->texture->target == GL_TEXTURE_3D ? level_size(destination->desc.depth, level)
                                                                          : destination->desc.array_layers;
    if (level >= destination->desc.mip_levels || layer >= layers || !clip_axis(sx, source_width, dx, destination_width, width) ||
        !clip_axis(sy, source_height, dy, destination_height, height))
        return;
    if (d->has_copy_image) {
        d->f.CopyImageSubData(source->texture->id, source->texture->target, 0, sx, sy, 0, destination->texture->id,
                              destination->texture->target, (GLint)level, dx, dy, (GLint)layer, (GLsizei)width,
                              (GLsizei)height, 1);
        return;
    }
    if (!d->renderable[source->internal_format]) {
        if (report_once(d, k_report_copy_format))
            log_text(d, "gl: a copy of a %s image needs OpenGL 4.3 (skipped)", gpu_format_name(source->desc.format));
        return;
    }
    if (framebuffer_color(d, GL_READ_FRAMEBUFFER, source, 0, 0) == 0 ||
        framebuffer_color(d, GL_DRAW_FRAMEBUFFER, destination, level, layer) == 0 ||
        framebuffer_color(d, GL_READ_FRAMEBUFFER, source, 0, 0) == 0) // (making the second bound it both ways)
        return;
    d->f.Disable(GL_SCISSOR_TEST);
    d->f.Disable(GL_FRAMEBUFFER_SRGB);
    d->f.BlitFramebuffer(sx, sy, sx + (GLint)width, sy + (GLint)height, dx, dy, dx + (GLint)width, dy + (GLint)height,
                         GL_COLOR_BUFFER_BIT, GL_NEAREST);
    d->state_valid = 0;
}

void copy_depth_rects(s_gl *d, s_image *source, s_image *destination, const s_gpu_copy_rect *rects, uint32_t count)
{
    if (d->rendering)
        end_rendering(d);
    if (framebuffer_depth(d, GL_READ_FRAMEBUFFER, source) == 0 || framebuffer_depth(d, GL_DRAW_FRAMEBUFFER, destination) == 0 ||
        framebuffer_depth(d, GL_READ_FRAMEBUFFER, source) == 0)
        return;
    d->f.Disable(GL_SCISSOR_TEST);
    for (uint32_t i = 0; i < count; i++) {
        int32_t sx = rects[i].source_x, sy = rects[i].source_y, dx = rects[i].destination_x, dy = rects[i].destination_y;
        uint32_t w = rects[i].width, h = rects[i].height;
        if (w == 0 || h == 0 || !clip_axis(sx, source->desc.width, dx, destination->desc.width, w) ||
            !clip_axis(sy, source->desc.height, dy, destination->desc.height, h))
            continue;
        d->f.BlitFramebuffer(sx, sy, sx + (GLint)w, sy + (GLint)h, dx, dy, dx + (GLint)w, dy + (GLint)h,
                             GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
    }
    d->state_valid = 0;
}

void copy_image(s_gl *d, s_image *source, int32_t source_x, int32_t source_y, uint32_t width, uint32_t height,
                s_image *destination, uint32_t level, uint32_t layer, int32_t destination_x, int32_t destination_y,
                uint32_t destination_width, uint32_t destination_height)
{
    if (!recording(d, "gpu_cmd_copy_image") || source == 0 || destination == 0 || width == 0 || height == 0)
        return;
    const uint32_t out_width = destination_width != 0 ? destination_width : width;
    const uint32_t out_height = destination_height != 0 ? destination_height : height;
    const bool same_size = out_width == width && out_height == height;
    if (source->aspect != k_aspect_color || destination->aspect != k_aspect_color) {
        if (source->desc.format == destination->desc.format && same_size && level == 0 && layer == 0 && source != destination) {
            const s_gpu_copy_rect rect = { source_x, source_y, destination_x, destination_y, width, height };
            copy_depth_rects(d, source, destination, &rect, 1);
        } else if (report_once(d, k_report_depth_copy)) {
            log_text(d, "gl: a scaled or converting depth / stencil blit (skipped)");
        }
        return;
    }
    if (d->rendering)
        end_rendering(d);
    if (same_size && source != destination &&
        format_of(source->internal_format).internal == format_of(destination->internal_format).internal) {
        copy_texels(d, source, source_x, source_y, destination, level, layer, destination_x, destination_y, width, height);
        return;
    }
    // scaled (nearest) or converted by value: a draw into the destination
    s_pass *pass = 0;
    if (source == destination || !d->renderable[destination->internal_format] || source->texture->target != GL_TEXTURE_2D ||
        format_is_integer(source->internal_format) || format_is_integer(destination->internal_format) ||
        (pass = pass_ready(d, k_pass_copy)) == 0 ||
        framebuffer_color(d, GL_DRAW_FRAMEBUFFER, destination, level, layer) == 0) {
        if (report_once(d, k_report_copy_format))
            log_text(d, "gl: a blit from %s into %s it cannot draw (skipped)", gpu_format_name(source->desc.format),
                     gpu_format_name(destination->desc.format));
        return;
    }
    const s_rectangle from = { source_x, source_y, (int32_t)width, (int32_t)height };
    const s_rectangle to = { destination_x, destination_y, (int32_t)out_width, (int32_t)out_height };
    pass_draw(d, pass, source->texture, k_identity_swizzle, 0, from, to, 0, false);
}

void copy_rects(s_gl *d, s_image *source, s_image *destination, const s_gpu_copy_rect *rects, uint32_t count)
{
    if (!recording(d, "gpu_cmd_copy_rects") || source == 0 || destination == 0 || source == destination || count == 0)
        return;
    if (source->desc.format != destination->desc.format) {
        log_text(d, "gl: gpu_cmd_copy_rects needs two images of one format (%s, %s)", gpu_format_name(source->desc.format),
                 gpu_format_name(destination->desc.format));
        return;
    }
    if (source->aspect != k_aspect_color) {
        copy_depth_rects(d, source, destination, rects, count);
        return;
    }
    if (d->rendering)
        end_rendering(d);
    for (uint32_t i = 0; i < count; i++)
        if (rects[i].width != 0 && rects[i].height != 0)
            copy_texels(d, source, rects[i].source_x, rects[i].source_y, destination, 0, 0, rects[i].destination_x,
                        rects[i].destination_y, rects[i].width, rects[i].height);
}

void copy_buffer(s_gl *d, s_buffer *source, uint32_t source_offset, s_buffer *destination, uint32_t destination_offset,
                 uint32_t size)
{
    if (!recording(d, "gpu_cmd_copy_buffer") || source == 0 || destination == 0 || size == 0)
        return;
    if (source_offset > source->allocated || size > source->allocated - source_offset ||
        destination_offset > destination->allocated || size > destination->allocated - destination_offset) {
        log_text(d, "gl: gpu_cmd_copy_buffer of %u bytes (%u -> %u) overruns a buffer", size, source_offset, destination_offset);
        return;
    }
    sync_range(d, source, source_offset, source_offset + size);
    if (destination->memory == k_gpu_memory_readback)
        destination->written = 1;
    if (source != destination) {
        copy_bytes(d, source, source_offset, destination, destination_offset, size);
        return;
    }
    s_buffer *scratch = buffer_make(d, size, k_gpu_buffer_transfer_src, k_gpu_memory_gpu); // the ranges may overlap
    if (scratch == 0)
        return;
    copy_bytes(d, source, source_offset, scratch, 0, size);
    copy_bytes(d, scratch, 0, destination, destination_offset, size);
    buffer_release(d, scratch);
}

void copy_buffer_to_image(s_gl *d, s_buffer *buffer, uint32_t offset, uint32_t row_length, s_image *image, uint32_t width,
                          uint32_t height, uint32_t x, uint32_t y)
{
    if (!recording(d, "gpu_cmd_copy_buffer_to_image") || buffer == 0 || image == 0 || width == 0 || height == 0)
        return;
    uint32_t block_width, block_height, block_bytes;
    if (image->aspect != k_aspect_color || image->decode_bc ||
        !gpu_format_block_info(image->desc.format, &block_width, &block_height, &block_bytes)) {
        log_text(d, "gl: gpu_cmd_copy_buffer_to_image into a %s image it cannot copy to", gpu_format_name(image->desc.format));
        return;
    }
    const uint32_t texels = row_length != 0 ? row_length : width;
    const uint32_t pitch = (texels + block_width - 1u) / block_width * block_bytes;
    const uint32_t rows = (height + block_height - 1u) / block_height;
    const uint64_t end = (uint64_t)offset + (uint64_t)pitch * (rows - 1u) + (width + block_width - 1u) / block_width * block_bytes;
    if (end > buffer->allocated || x >= image->desc.width || y >= image->desc.height) {
        log_text(d, "gl: gpu_cmd_copy_buffer_to_image reads past the %u-byte buffer or writes past the image", buffer->allocated);
        return;
    }
    if (d->rendering)
        end_rendering(d);
    sync_range(d, buffer, offset, (uint32_t)end);
    d->f.BindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer->id);
    write_texels(d, image, 0, 0, x, y, least(width, image->desc.width - x), least(height, image->desc.height - y), 1,
                 (const uint8_t *)(uintptr_t)offset, pitch, pitch * rows);
    d->f.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
}

// A rectangle of a color image into a buffer, `width` texels a row.
void read_texels(s_gl *d, s_image *image, uint32_t level, uint32_t layer, int32_t x, int32_t y, uint32_t width,
                 uint32_t height, s_buffer *buffer, uint32_t offset)
{
    uint32_t block_width, block_height, block_bytes;
    if (image->aspect != k_aspect_color || image->internal_format != image->desc.format ||
        !d->renderable[image->desc.format] ||
        !gpu_format_block_info(image->desc.format, &block_width, &block_height, &block_bytes)) {
        if (report_once(d, k_report_image_buffer))
            log_text(d, "gl: a copy from a %s image into a buffer (skipped)", gpu_format_name(image->desc.format));
        return;
    }
    int32_t dx = 0, dy = 0;
    uint32_t w = width, h = height;
    if (!clip_axis(x, level_size(image->desc.width, level), dx, 0xffffffu, w) ||
        !clip_axis(y, level_size(image->desc.height, level), dy, 0xffffffu, h) ||
        (uint64_t)offset + (uint64_t)width * height * block_bytes > buffer->allocated)
        return;
    if (framebuffer_color(d, GL_READ_FRAMEBUFFER, image, level, layer) == 0)
        return;
    const s_format &format = format_of(image->desc.format);
    d->f.BindBuffer(GL_PIXEL_PACK_BUFFER, buffer->id);
    d->f.PixelStorei(GL_PACK_ALIGNMENT, 1);
    d->f.PixelStorei(GL_PACK_ROW_LENGTH, (GLint)width);
    d->f.ReadPixels(x, y, (GLsizei)w, (GLsizei)h, format.format, format.type,
                    (void *)(uintptr_t)(offset + ((uint32_t)dy * width + (uint32_t)dx) * block_bytes));
    d->f.BindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    buffer->written = 1;
}

// ---- offscreen render targets ----

struct s_render_target {
    uint32_t width, height, row_pitch;
    s_image *color, *depth;
    s_buffer *readback;
};

void render_target_destroy(s_gl *d, s_render_target *target)
{
    if (target == 0)
        return;
    image_release(d, target->color);
    image_release(d, target->depth);
    buffer_release(d, target->readback);
    free(target);
}

s_render_target *render_target_make(s_gl *d, uint32_t width, uint32_t height, uint32_t color_format, uint32_t flags)
{
    uint32_t block_width, block_height, block_bytes;
    if (!gpu_format_block_info(color_format, &block_width, &block_height, &block_bytes) || block_width != 1) {
        log_text(d, "gl: render target: format %s is not a color format", gpu_format_name(color_format));
        return 0;
    }
    s_render_target *target = (s_render_target *)calloc(1, sizeof(s_render_target));
    if (target == 0)
        return 0;
    target->width = width;
    target->height = height;
    target->row_pitch = width * block_bytes;
    s_gpu_image_desc desc = {};
    desc.view_type = k_gpu_view_2d;
    desc.format = color_format;
    desc.width = width;
    desc.height = height;
    desc.usage = k_gpu_image_color_attachment | k_gpu_image_transfer_src | k_gpu_image_transfer_dst | k_gpu_image_sampled;
    target->color = image_make(d, &desc);
    const bool with_depth = (flags & k_gpu_render_target_depth) != 0;
    if (target->color != 0 && with_depth) {
        desc.format = d->base.caps.depth_stencil_format;
        desc.usage = k_gpu_image_depth_stencil_attachment;
        target->depth = image_make(d, &desc);
    }
    target->readback = buffer_make(d, target->row_pitch * height, k_gpu_buffer_transfer_dst, k_gpu_memory_readback);
    if (target->color == 0 || (with_depth && target->depth == 0) || target->readback == 0) {
        render_target_destroy(d, target);
        return 0;
    }
    return target;
}

// ---- presentation ----

void blit_to_swapchain(s_gl *d, s_render_target *target)
{
    if (!recording(d, "gpu_cmd_blit_to_swapchain") || target == 0)
        return;
    if (!d->frames[d->frame_index].acquired) {
        log_text(d, "gl: gpu_cmd_blit_to_swapchain before gpu_swapchain_acquire");
        return;
    }
    const uint32_t sw = d->swapchain_width, sh = d->swapchain_height;
    const uint32_t tw = target->width != 0 ? target->width : 1u, th = target->height != 0 ? target->height : 1u;
    // the display's aspect ratio kept in a resized window (as the other backends): 1:1 when the window matches the
    // target, else centred 16:9 (a 9:5 target, Halo 3's 1152x640) or the target's own aspect with black bars
    s_rectangle to = { 0, 0, (int32_t)sw, (int32_t)sh };
    if (sw != tw || sh != th) {
        const bool guest = (uint64_t)tw * 5u == (uint64_t)th * 9u;
        const uint64_t aspect_num = guest ? 16u : tw, aspect_den = guest ? 9u : th;
        if ((uint64_t)sw * aspect_den > (uint64_t)sh * aspect_num) {
            const uint32_t w = (uint32_t)(((uint64_t)sh * aspect_num + aspect_den / 2u) / aspect_den);
            to.width = (int32_t)(w == 0 ? 1u : least(w, sw));
            to.x = (int32_t)(sw - (uint32_t)to.width) / 2;
        } else if ((uint64_t)sw * aspect_den < (uint64_t)sh * aspect_num) {
            const uint32_t h = (uint32_t)(((uint64_t)sw * aspect_den + aspect_num / 2u) / aspect_num);
            to.height = (int32_t)(h == 0 ? 1u : least(h, sh));
            to.y = (int32_t)(sh - (uint32_t)to.height) / 2;
        }
    }
    if (d->rendering)
        end_rendering(d);
    s_pass *pass = pass_ready(d, k_pass_present);
    if (pass == 0)
        return;
    bind_framebuffer(d, GL_DRAW_FRAMEBUFFER, 0);
    if (to.width < (int32_t)sw || to.height < (int32_t)sh) {
        static const float k_black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        d->f.Disable(GL_SCISSOR_TEST);
        d->f.ColorMaski(0, 1, 1, 1, 1);
        d->f.ClearBufferfv(GL_COLOR, 0, k_black);
        d->state_valid = 0;
    }
    pass_draw(d, pass, target->color->texture, k_identity_swizzle, 0, whole_image(target->color), to, 0, true);
}

gpu_result swapchain_create(s_gl *d, uint32_t width, uint32_t height, uint32_t vsync, uint32_t limit_queue)
{
    if (!d->on_window) {
        log_text(d, "gl: gpu_swapchain_create without a surface");
        return k_gpu_surface_lost;
    }
    if (!primary_take(d))
        return k_gpu_error;
    gl_window_size(d->platform, &width, &height);
    if (width == 0 || height == 0)
        width = height = 8;
    gl_window_resize(d->platform, width, height);
    d->swapchain_width = width;
    d->swapchain_height = height;
    d->vsync = vsync;
    d->limit_queue = vsync && limit_queue;
    gl_window_swap_interval(d->platform, vsync ? 1 : 0);
    d->swapchain = 1;
    return k_gpu_ok;
}

// ---- the operations (gpu_backend.h) ----

s_buffer *buffer_of(s_gpu_buffer *buffer) { return (s_buffer *)buffer; }
const s_buffer *buffer_of(const s_gpu_buffer *buffer) { return (const s_buffer *)buffer; }
s_image *image_of(s_gpu_image *image) { return (s_image *)image; }
const s_image *image_of(const s_gpu_image *image) { return (const s_image *)image; }
s_render_target *target_of(s_gpu_render_target *target) { return (s_render_target *)target; }
const s_pipeline *pipeline_of(const s_gpu_pipeline *pipeline) { return (const s_pipeline *)pipeline; }

void backend_destroy(s_gl *d);
void op_destroy(s_gpu_backend *gpu) { backend_destroy(self_of(gpu)); }

gpu_result op_wait_idle(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (!primary_take(d))
        return k_gpu_error;
    d->f.Finish();
    return k_gpu_ok;
}

// The programs' binaries: a header, then { key, format, size, data } each, 8-byte aligned (any thread).
struct s_cache_header {
    uint32_t magic, count;
    uint64_t seed;
};
struct s_cache_entry {
    uint64_t key;
    uint32_t format, size;
};
const uint32_t k_cache_magic = 0x31424c47u; // "GLB1"

gpu_result op_get_pipeline_cache(s_gpu_backend *gpu, void *data, size_t *size)
{
    s_gl *d = self_of(gpu);
    port_gpu_monitor_lock(d->monitor);
    size_t needed = sizeof(s_cache_header), used = sizeof(s_cache_header);
    s_cache_header header = { k_cache_magic, 0, d->binary_seed };
    for (uint32_t i = 0; i < d->binaries.count; i++) {
        const s_binary &b = d->binaries.items[i];
        const size_t bytes = sizeof(s_cache_entry) + align_up(b.size, 8u);
        needed += bytes;
        if (data == 0 || used + bytes > *size)
            continue; // (binaries made since the size was asked for)
        const s_cache_entry entry = { b.key, b.format, b.size };
        memcpy((uint8_t *)data + used, &entry, sizeof(entry));
        memset((uint8_t *)data + used + bytes - 8u, 0, 8u);
        memcpy((uint8_t *)data + used + sizeof(entry), b.data, b.size);
        used += bytes;
        header.count++;
    }
    port_gpu_monitor_unlock(d->monitor);
    if (needed == sizeof(s_cache_header)) {
        *size = 0;
        return k_gpu_ok;
    }
    if (data == 0) {
        *size = needed;
        return k_gpu_ok;
    }
    if (*size < sizeof(header))
        return k_gpu_error;
    memcpy(data, &header, sizeof(header));
    *size = used;
    return used < needed ? k_gpu_incomplete : k_gpu_ok;
}

void load_pipeline_cache(s_gl *d, const uint8_t *data, size_t size)
{
    s_cache_header header;
    if (data == 0 || size < sizeof(header))
        return;
    memcpy(&header, data, sizeof(header));
    if (header.magic != k_cache_magic || header.seed != d->binary_seed)
        return; // another driver's
    size_t at = sizeof(header);
    for (uint32_t i = 0; i < header.count && size - at >= sizeof(s_cache_entry); i++) {
        s_cache_entry entry;
        memcpy(&entry, data + at, sizeof(entry));
        at += sizeof(entry);
        if (entry.size == 0 || entry.size > size - at)
            return;
        uint8_t *copy = (uint8_t *)malloc(entry.size);
        s_binary *slot = copy != 0 ? d->binaries.push() : 0;
        if (slot == 0) {
            free(copy);
            return;
        }
        memcpy(copy, data + at, entry.size);
        *slot = { entry.key, entry.format, entry.size, copy };
        d->binary_bytes += entry.size;
        at += align_up(entry.size, 8u);
        if (at > size)
            return;
    }
}

uint32_t op_pipelines_created(const s_gpu_backend *gpu)
{
    return __atomic_load_n(&self_of(gpu)->pipelines_created, __ATOMIC_RELAXED);
}
uint32_t op_frame_index(const s_gpu_backend *gpu) { return self_of(gpu)->frame_index; }
uint32_t op_view_epoch(const s_gpu_backend *gpu) { return self_of(gpu)->view_epoch; }

void op_get_stats(const s_gpu_backend *gpu, s_gpu_stats *out)
{
    *out = self_of(gpu)->stats;
    out->frame_serial = self_of(gpu)->frame_serial;
    out->memory_failures = __atomic_load_n(&self_of(gpu)->memory_failures, __ATOMIC_RELAXED);
}

int op_rendering(const s_gpu_backend *gpu, uint32_t *out_width, uint32_t *out_height)
{
    const s_gl *d = self_of(gpu);
    if (out_width != 0)
        *out_width = d->rendering_width;
    if (out_height != 0)
        *out_height = d->rendering_height;
    return d->rendering != 0;
}

int op_occlusion_active(const s_gpu_backend *gpu) { return self_of(gpu)->occlusion_active != 0; }
void op_set_checkpoint_describe(s_gpu_backend *, gpu_checkpoint_describe_function, void *) {}

// Storage images are what the helper passes write: drawn into here.
uint32_t op_format_storage(s_gpu_backend *gpu, uint32_t format)
{
    return format < k_gpu_format_count && self_of(gpu)->renderable[format] && !format_is_integer(format) ? 1u : 0u;
}
uint32_t op_format_blendable_filterable(s_gpu_backend *gpu, uint32_t format) { return op_format_storage(gpu, format); }

// buffers

s_gpu_buffer *op_buffer_create(s_gpu_backend *gpu, uint32_t size, uint32_t usage, uint32_t memory_usage)
{
    const s_borrow borrow(gpu);
    if (memory_usage > k_gpu_memory_readback || !primary_take(self_of(gpu)))
        return 0;
    return (s_gpu_buffer *)buffer_make(self_of(gpu), size, usage, memory_usage);
}

void op_buffer_destroy(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    const s_borrow borrow(gpu);
    if (buffer != 0 && primary_take(self_of(gpu)))
        buffer_release(self_of(gpu), buffer_of(buffer));
}

void op_buffer_retire(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    const s_borrow borrow(gpu);
    if (buffer != 0 && primary_take(self_of(gpu)))
        retire(self_of(gpu), k_retired_buffer, buffer);
}

void *op_buffer_mapped(const s_gpu_backend *, const s_gpu_buffer *buffer) { return buffer_of(buffer)->mapped; }

void op_buffer_invalidate(s_gpu_backend *gpu, s_gpu_buffer *buffer)
{
    const s_borrow borrow(gpu);
    if (buffer != 0 && primary_take(self_of(gpu)))
        readback_apply(self_of(gpu), buffer_of(buffer));
}

gpu_result op_buffer_download(s_gpu_backend *gpu, s_gpu_buffer *handle, uint32_t offset, void *data, uint32_t size)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_buffer *buffer = buffer_of(handle);
    if (offset > buffer->size || size > buffer->size - offset) {
        log_text(d, "gl: buffer download of %u bytes at %u overruns the %u-byte buffer", size, offset, buffer->size);
        return k_gpu_error;
    }
    if (size == 0)
        return k_gpu_ok;
    if (!primary_take(d))
        return k_gpu_error;
    if (buffer->mapped != 0) {
        if (buffer->memory == k_gpu_memory_readback && buffer->persistent)
            d->f.Finish(); // what was copied into it is there
        readback_apply(d, buffer);
        memcpy(data, buffer->mapped + offset, size);
        return k_gpu_ok;
    }
    d->f.BindBuffer(GL_COPY_READ_BUFFER, buffer->id);
    d->f.GetBufferSubData(GL_COPY_READ_BUFFER, offset, size, data);
    d->stats.immediate_submits++;
    return k_gpu_ok;
}

gpu_result op_buffer_upload(s_gpu_backend *gpu, s_gpu_buffer *handle, uint32_t offset, const void *data, uint32_t size)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_buffer *buffer = buffer_of(handle);
    if (offset > buffer->size || size > buffer->size - offset || buffer->memory == k_gpu_memory_readback) {
        log_text(d, "gl: buffer upload of %u bytes at %u into a %u-byte buffer", size, offset, buffer->size);
        return k_gpu_error;
    }
    if (size == 0)
        return k_gpu_ok;
    if (buffer->memory == k_gpu_memory_upload) {
        memcpy(buffer->mapped + offset, data, size);
        buffer->sync_count = 0; // sent again when read
        return k_gpu_ok;
    }
    if (!primary_take(d))
        return k_gpu_error;
    d->f.BindBuffer(GL_COPY_WRITE_BUFFER, buffer->id);
    d->f.BufferSubData(GL_COPY_WRITE_BUFFER, offset, size, data);
    return k_gpu_ok;
}

void op_buffer_device_address(const s_gpu_backend *, const s_gpu_buffer *, uint32_t *out_lo, uint32_t *out_hi)
{
    *out_lo = *out_hi = 0; // caps.buffer_device_address = 0
}

// images, samplers

s_gpu_image *op_image_create(s_gpu_backend *gpu, const s_gpu_image_desc *desc)
{
    const s_borrow borrow(gpu);
    return primary_take(self_of(gpu)) ? (s_gpu_image *)image_make(self_of(gpu), desc) : 0;
}

void op_image_destroy(s_gpu_backend *gpu, s_gpu_image *image)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (image == 0 || !primary_take(d))
        return;
    d->view_epoch++;
    image_release(d, image_of(image));
}

void op_image_retire(s_gpu_backend *gpu, s_gpu_image *image)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (image == 0 || !primary_take(d))
        return;
    d->view_epoch++; // texture groups holding its views must not be bound again (gpu_bind_groups_reset_cached)
    retire(d, k_retired_image, image);
}

void op_image_get_desc(const s_gpu_backend *, const s_gpu_image *image, s_gpu_image_desc *out) { *out = image_of(image)->desc; }

gpu_view op_image_view(const s_gpu_backend *, const s_gpu_image *image)
{
    if (image == 0)
        return GPU_NULL_HANDLE;
    return handle_of(&image_of(image)->view); // (a depth image's reads its depth)
}

gpu_view op_image_array_view(s_gpu_backend *gpu, s_gpu_image *handle)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_image *image = image_of(handle);
    if (image == 0)
        return GPU_NULL_HANDLE;
    if (image->desc.view_type == k_gpu_view_2d_array)
        return handle_of(&image->view);
    if (image->desc.view_type != k_gpu_view_2d || !primary_take(d))
        return GPU_NULL_HANDLE;
    if (image->array_view.texture == 0) {
        image->array_view.swizzle = image->view.swizzle;
        image->array_view.texture = image->texture->target == GL_TEXTURE_2D_ARRAY
                                        ? texture_keep(image->texture)
                                        : texture_view(d, image, GL_TEXTURE_2D_ARRAY, 1);
        if (image->array_view.texture == 0) {
            if (report_once(d, k_report_array_view))
                log_text(d, "gl: a 2D texture read as a stack needs OpenGL 4.3 (it reads as nothing)");
            return GPU_NULL_HANDLE;
        }
    }
    return handle_of(&image->array_view);
}

gpu_view op_image_swizzled_view(s_gpu_backend *gpu, s_gpu_image *handle, uint32_t swizzle)
{
    const s_borrow borrow(gpu);
    s_image *image = image_of(handle);
    if (image == 0 || image->aspect != k_aspect_color)
        return GPU_NULL_HANDLE;
    const uint32_t code = swizzle_code(swizzle);
    if (code == image->view.swizzle)
        return handle_of(&image->view);
    for (uint32_t i = 0; i < image->swizzled_count; i++)
        if (image->swizzled[i].swizzle == code)
            return handle_of(&image->swizzled[i]);
    if (image->swizzled_count >= sizeof(image->swizzled) / sizeof(image->swizzled[0])) {
        log_text(self_of(gpu), "gl: gpu_image_swizzled_view: more than 8 swizzles of an image");
        return GPU_NULL_HANDLE;
    }
    // a texture view of its own where the driver has them: one draw may read the image through both swizzles
    s_gl *d = self_of(gpu);
    s_texture *texture = image->view.texture == image->texture && d->has_texture_view && primary_take(d)
                             ? texture_view(d, image, image->texture->target, image->desc.array_layers)
                             : 0;
    s_view &view = image->swizzled[image->swizzled_count++];
    view = { texture != 0 ? texture : texture_keep(image->view.texture), code };
    return handle_of(&view);
}

gpu_result op_image_upload(s_gpu_backend *gpu, s_gpu_image *image, const s_gpu_image_region *regions, uint32_t region_count,
                           const void *data, uint32_t size)
{
    const s_borrow borrow(gpu);
    if (image == 0 || regions == 0 || region_count == 0 || !primary_take(self_of(gpu)))
        return k_gpu_error;
    return image_upload(self_of(gpu), image_of(image), regions, region_count, data, size);
}

gpu_sampler op_sampler_create(s_gpu_backend *gpu, const s_gpu_sampler_desc *desc)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_sampler *sampler = primary_take(d) ? (s_sampler *)calloc(1, sizeof(s_sampler)) : 0;
    if (sampler == 0)
        return GPU_NULL_HANDLE;
    sampler->id = sampler_make(d, desc);
    sampler->references = 1;
    return handle_of(sampler);
}

void op_sampler_destroy(s_gpu_backend *gpu, gpu_sampler handle)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_sampler *sampler = pointer_of<s_sampler>(handle);
    if (sampler == 0 || !primary_take(d))
        return;
    d->view_epoch++;
    sampler_release(d, sampler); // groups that name it keep it
}

// shader pack modules and pipelines

bool pack_is_glsl(s_gl *d, s_shader_pack *pack)
{
    if (shader_pack_module_format(pack) == SHADER_PACK_MODULE_FORMAT_GLSL)
        return true;
    if (report_once(d, k_report_pack))
        log_text(d, "gl: the shader pack's modules are not GLSL (halo3_shaders_glsl.pack: shaderpack --glsl)");
    return false;
}

gpu_shader op_pack_shader_module(s_gpu_backend *gpu, s_shader_pack *, uint32_t, const char **out_entry_point)
{
    if (out_entry_point != 0)
        *out_entry_point = 0;
    if (report_once(self_of(gpu), k_report_pack))
        log_text(self_of(gpu), "gl: version 2 shader pack modules are SPIR-V (the OpenGL renderer takes the GLSL pack)");
    return GPU_NULL_HANDLE;
}

// (the prewarm's threads call it too, under the frontend's lock: no OpenGL here)
gpu_shader op_pack_xenos_module(s_gpu_backend *gpu, s_shader_pack *pack, uint32_t module_index)
{
    s_gl *d = self_of(gpu);
    const uint32_t count = shader_pack_module_count(pack);
    if (!pack_is_glsl(d, pack) || module_index >= count)
        return GPU_NULL_HANDLE;
    while (d->modules.count < count)
        if (d->modules.push() == 0)
            return GPU_NULL_HANDLE;
    s_shader *&shader = d->modules.items[module_index];
    if (shader == 0) {
        size_t size = 0;
        const uint32_t *code = shader_pack_module_code(pack, module_index, &size);
        if (code == 0 || size == 0) {
            log_text(d, "gl: shader pack module %u did not load: %s", module_index, shader_pack_last_error());
            return GPU_NULL_HANDLE;
        }
        shader = shader_wrap((const char *)code, (uint32_t)size);
    }
    return handle_of(shader);
}

void op_pack_release(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (primary_take(d)) {
        use_program(d, 0);
        for (uint32_t i = 0; i < d->programs.count; i++) {
            d->f.DeleteProgram(d->programs.items[i]->id);
            free(d->programs.items[i]);
        }
        d->programs.release();
    }
    for (uint32_t i = 0; i < d->modules.count; i++)
        free(d->modules.items[i]);
    d->modules.release();
}

s_gpu_pipeline *op_pack_graphics_pipeline(s_gpu_backend *gpu, s_shader_pack *pack, uint32_t, uint32_t,
                                          const s_xenos_vertex_declaration *, const s_gpu_graphics_state *)
{
    op_pack_shader_module(gpu, pack, 0, 0);
    return 0;
}

s_gpu_pipeline *op_pack_compute_pipeline(s_gpu_backend *gpu, s_shader_pack *pack, uint32_t)
{
    op_pack_shader_module(gpu, pack, 0, 0);
    return 0;
}

int op_xenos_layout(s_gpu_backend *gpu, s_shader_pack *pack, s_gpu_xenos_layout *out)
{
    s_gl *d = self_of(gpu);
    if (pack != 0 && !pack_is_glsl(d, pack))
        return 0;
    out->layout = handle_of(&d->bind_layouts[0]); // (one layout for every pipeline: any non-null handle)
    out->constants = handle_of(&d->bind_layouts[k_bind_constants]);
    out->textures = handle_of(&d->bind_layouts[k_bind_textures]);
    return 1;
}

s_gpu_pipeline *op_graphics_pipeline_create_stages(s_gpu_backend *gpu, const s_gpu_shader_stage *stages,
                                                   uint32_t stage_count, gpu_pipeline_layout,
                                                   const s_gpu_graphics_state *state, uint32_t patch_control_points)
{
    if (stages == 0 || state == 0)
        return 0;
    return (s_gpu_pipeline *)graphics_pipeline(self_of(gpu), stages, stage_count, *state, patch_control_points);
}

gpu_pipeline_handle op_compute_pipeline_create_handle(s_gpu_backend *gpu, gpu_shader module, const char *,
                                                      gpu_pipeline_layout)
{
    s_gl *d = self_of(gpu);
    s_shader *shader = pointer_of<s_shader>(module);
    s_pipeline *pipeline = shader != 0 ? (s_pipeline *)calloc(1, sizeof(s_pipeline)) : 0;
    if (pipeline == 0)
        return GPU_NULL_HANDLE;
    pipeline->bind_point = k_gpu_bind_compute;
    pipeline->stages[k_stage_compute] = shader;
    if (pipeline_program(d, pipeline, 0) == 0) {
        free(pipeline);
        return GPU_NULL_HANDLE;
    }
    return handle_of(pipeline);
}

s_gpu_pipeline *op_pipeline_adopt(s_gpu_backend *, gpu_pipeline_handle handle, gpu_pipeline_layout, uint32_t)
{
    return (s_gpu_pipeline *)pointer_of<s_pipeline>(handle);
}

void op_pipeline_destroy(s_gpu_backend *gpu, s_gpu_pipeline *handle)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_pipeline *pipeline = (s_pipeline *)handle;
    if (pipeline == 0)
        return;
    for (s_bind_state &b : d->bind)
        if (b.pipeline == pipeline)
            b.pipeline = 0;
    // (its programs stay for the pipelines that share them)
    if ((pipeline->containers[0] != 0 || pipeline->containers[1] != 0) && primary_take(d)) {
        d->f.DeleteProgramPipelines(2, pipeline->containers);
        d->container_set = k_unknown;
    }
    free(pipeline);
}

gpu_bind_layout op_pipeline_bind_layout(const s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, uint32_t set)
{
    if (pipeline == 0 || set > XE_SET_TEXTURES)
        return GPU_NULL_HANDLE;
    return handle_of(&self_of(gpu)->bind_layouts[set]);
}

uint32_t op_pipeline_vertex_streams(const s_gpu_backend *, const s_gpu_pipeline *) { return 0; }

// Pipeline library parts: none (caps.pipeline_library = 0), so the frontend never asks for them.
gpu_pipeline_handle library_unsupported(s_gpu_backend *gpu)
{
    if (report_once(self_of(gpu), k_report_library))
        log_text(self_of(gpu), "gl: pipeline library parts are not supported (caps.pipeline_library = 0)");
    return GPU_NULL_HANDLE;
}
gpu_pipeline_handle op_pipeline_library_vertex_input(s_gpu_backend *gpu, const s_gpu_graphics_state *, uint32_t)
{
    return library_unsupported(gpu);
}
gpu_pipeline_handle op_pipeline_library_pre_rasterization(s_gpu_backend *gpu, const s_gpu_shader_stage *, uint32_t,
                                                          gpu_pipeline_layout, const s_gpu_graphics_state *, uint32_t)
{
    return library_unsupported(gpu);
}
gpu_pipeline_handle op_pipeline_library_fragment_shader(s_gpu_backend *gpu, gpu_shader, gpu_pipeline_layout, uint32_t)
{
    return library_unsupported(gpu);
}
gpu_pipeline_handle op_pipeline_library_fragment_output(s_gpu_backend *gpu, const s_gpu_graphics_state *)
{
    return library_unsupported(gpu);
}
// A bare handle (compute_pipeline_create_handle) never adopted.
void op_pipeline_library_destroy(s_gpu_backend *, gpu_pipeline_handle handle) { free(pointer_of<s_pipeline>(handle)); }
s_gpu_pipeline *op_pipeline_link(s_gpu_backend *gpu, const gpu_pipeline_handle *, gpu_pipeline_layout,
                                 const s_gpu_graphics_state *, uint32_t)
{
    library_unsupported(gpu);
    return 0;
}
gpu_pipeline_handle op_pipeline_link_handle(s_gpu_backend *gpu, const gpu_pipeline_handle *, gpu_pipeline_layout, uint32_t)
{
    return library_unsupported(gpu);
}
void op_pipeline_replace(s_gpu_backend *gpu, s_gpu_pipeline *, gpu_pipeline_handle) { library_unsupported(gpu); }

// Every draw sets its state: a pipeline is its shaders and whether they draw points (glsl.cpp XE_POINTS).
void op_graphics_state_static_key(const s_gpu_backend *, const s_gpu_graphics_state *state, s_gpu_graphics_state *out)
{
    const uint32_t topology = state->topology;
    memset(out, 0, sizeof(*out));
    out->topology = topology == k_gpu_topology_point_list || topology == k_gpu_topology_patch_list
                        ? topology
                        : (uint32_t)k_gpu_topology_triangle_list;
    out->sample_count = 1;
}

// bind groups

gpu_bind_group op_bind_group_allocate(s_gpu_backend *gpu, gpu_bind_layout layout, uint32_t lifetime)
{
    const s_borrow borrow(gpu);
    const s_bind_layout *bind_layout = pointer_of<s_bind_layout>(layout);
    if (bind_layout == 0 || !primary_take(self_of(gpu)))
        return GPU_NULL_HANDLE;
    return handle_of(group_make(self_of(gpu), bind_layout, lifetime));
}

void op_bind_group_free(s_gpu_backend *gpu, gpu_bind_group handle)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    s_group *group = pointer_of<s_group>(handle);
    if (group == 0 || group->lifetime == k_gpu_bind_frame || group->lifetime == k_gpu_bind_frame_textures)
        return; // its frame slot recycles it
    if (group->lifetime == k_gpu_bind_cached_textures) {
        for (uint32_t i = 0; i < d->cached_groups.count; i++) {
            if (d->cached_groups.items[i] == group) {
                d->cached_groups.items[i] = d->cached_groups.items[--d->cached_groups.count];
                break;
            }
        }
    }
    if (primary_take(d))
        retire(d, k_retired_group, group);
}

void op_bind_groups_reset_cached(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (!primary_take(d))
        return;
    for (uint32_t i = 0; i < d->cached_groups.count; i++)
        retire(d, k_retired_group, d->cached_groups.items[i]);
    d->cached_groups.count = 0;
}

void op_bind_write_buffer(s_gpu_backend *gpu, gpu_bind_group handle, uint32_t binding, uint32_t array_element, uint32_t type,
                          s_gpu_buffer *buffer, uint32_t offset, uint32_t)
{
    s_group *group = pointer_of<s_group>(handle);
    if (group == 0)
        return;
    if (group->kind != k_bind_constants || binding >= k_blocks || array_element != 0) {
        if (report_once(self_of(gpu), k_report_layout))
            log_text(self_of(gpu), "gl: a buffer binding (%u, type %u) outside the Xenos layout's constant blocks", binding, type);
        return;
    }
    group->buffers[binding] = buffer_of(buffer);
    group->offsets[binding] = offset;
}

void op_bind_write_image(s_gpu_backend *gpu, gpu_bind_group handle, uint32_t binding, uint32_t array_element, uint32_t type,
                         gpu_view view)
{
    const s_borrow borrow(gpu);
    s_group *group = pointer_of<s_group>(handle);
    if (group != 0 && type == k_gpu_binding_sampled_image && binding + array_element < k_group_images &&
        primary_take(self_of(gpu)))
        group_write(self_of(gpu), group, binding + array_element, (uint64_t)view);
}

void op_bind_write_sampler(s_gpu_backend *gpu, gpu_bind_group handle, uint32_t binding, uint32_t array_element,
                           gpu_sampler sampler)
{
    const s_borrow borrow(gpu);
    s_group *group = pointer_of<s_group>(handle);
    if (group != 0 && binding + array_element >= k_group_images && primary_take(self_of(gpu)))
        group_write(self_of(gpu), group, binding + array_element, (uint64_t)sampler);
}

void op_bind_write_textures(s_gpu_backend *gpu, gpu_bind_group handle, uint32_t count, const uint32_t *binding,
                            const uint64_t *handles, uint32_t first_sampler)
{
    const s_borrow borrow(gpu);
    s_group *group = pointer_of<s_group>(handle);
    if (group == 0 || !primary_take(self_of(gpu)))
        return;
    for (uint32_t i = 0; i < count; i++)
        group_write(self_of(gpu), group,
                    binding[i] < first_sampler ? binding[i] : k_group_images + (binding[i] - first_sampler), handles[i]);
}

// frames

gpu_result op_frame_begin(s_gpu_backend *gpu) { return frame_begin(self_of(gpu)); }
gpu_result op_frame_end(s_gpu_backend *gpu, uint32_t wait) { return frame_end(self_of(gpu), wait); }

gpu_result op_frame_wait(s_gpu_backend *gpu, uint32_t slot)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (slot >= d->frame_count)
        return k_gpu_error;
    if (d->recording && slot == d->frame_index)
        return k_gpu_not_ready;
    if (!d->frames[slot].submitted)
        return k_gpu_ok;
    return primary_take(d) && wait_frame(d, d->frames[slot]) ? k_gpu_ok : k_gpu_device_lost;
}

// offscreen render targets

s_gpu_render_target *op_render_target_create(s_gpu_backend *gpu, uint32_t width, uint32_t height, uint32_t color_format,
                                             uint32_t flags)
{
    const s_borrow borrow(gpu);
    if (!primary_take(self_of(gpu)))
        return 0;
    return (s_gpu_render_target *)render_target_make(self_of(gpu), width, height, color_format, flags);
}

void op_render_target_destroy(s_gpu_backend *gpu, s_gpu_render_target *target)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (!primary_take(d))
        return;
    d->view_epoch++;
    render_target_destroy(d, target_of(target));
}

void op_render_target_get_info(const s_gpu_backend *, const s_gpu_render_target *handle, s_gpu_render_target_info *out)
{
    const s_render_target *target = (const s_render_target *)handle;
    out->width = target->width;
    out->height = target->height;
    out->color_format = target->color->desc.format;
    out->depth_format = target->depth != 0 ? target->depth->desc.format : (uint32_t)k_gpu_format_undefined;
    out->readback_row_pitch = target->row_pitch;
}

s_gpu_image *op_render_target_color_image(s_gpu_backend *, s_gpu_render_target *target)
{
    return target != 0 ? (s_gpu_image *)target_of(target)->color : 0;
}

const void *op_render_target_read(s_gpu_backend *gpu, s_gpu_render_target *target)
{
    const s_borrow borrow(gpu);
    s_render_target *t = target_of(target);
    if (primary_take(self_of(gpu)))
        readback_apply(self_of(gpu), t->readback);
    return t->readback->mapped;
}

// commands

void op_cmd_begin_rendering(s_gpu_backend *gpu, s_gpu_image *const *colors, uint32_t color_count, s_gpu_image *depth,
                            const s_gpu_clear *clear)
{
    begin_rendering(self_of(gpu), colors, color_count, depth, clear);
}

void op_cmd_end_rendering(s_gpu_backend *gpu)
{
    if (self_of(gpu)->rendering && recording(self_of(gpu), "gpu_cmd_end_rendering"))
        end_rendering(self_of(gpu));
}

void op_cmd_clear_attachments(s_gpu_backend *gpu, const s_gpu_clear *clear, const int32_t *rects, uint32_t rect_count)
{
    clear_attachments(self_of(gpu), clear, rects, rect_count);
}

void op_cmd_copy_image(s_gpu_backend *gpu, s_gpu_image *source, int32_t source_x, int32_t source_y, uint32_t width,
                       uint32_t height, s_gpu_image *destination, uint32_t destination_level, uint32_t destination_layer,
                       int32_t destination_x, int32_t destination_y, uint32_t destination_width, uint32_t destination_height)
{
    copy_image(self_of(gpu), image_of(source), source_x, source_y, width, height, image_of(destination), destination_level,
               destination_layer, destination_x, destination_y, destination_width, destination_height);
}

void op_cmd_copy_depth(s_gpu_backend *gpu, s_gpu_image *source, int32_t source_x, int32_t source_y, uint32_t width,
                       uint32_t height, s_gpu_image *destination, int32_t destination_x, int32_t destination_y)
{
    const s_gpu_copy_rect rect = { source_x, source_y, destination_x, destination_y, width, height };
    copy_rects(self_of(gpu), image_of(source), image_of(destination), &rect, 1);
}

void op_cmd_copy_rects(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, const s_gpu_copy_rect *rects,
                       uint32_t count)
{
    copy_rects(self_of(gpu), image_of(source), image_of(destination), rects, count);
}

void op_cmd_set_viewport(s_gpu_backend *gpu, float x, float y, float width, float height, float min_depth, float max_depth)
{
    set_viewport(self_of(gpu), { x, y, width, height, min_depth, max_depth });
}

void op_cmd_set_scissor(s_gpu_backend *gpu, int32_t x, int32_t y, uint32_t width, uint32_t height)
{
    set_scissor(self_of(gpu), { x, y, (int32_t)least(width, 0x7fffffffu), (int32_t)least(height, 0x7fffffffu) });
}

void op_cmd_bind_pipeline(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, const s_gpu_graphics_state *state)
{
    bind_pipeline(self_of(gpu), pipeline_of(pipeline), state);
}

void op_cmd_bind_group(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, uint32_t, gpu_bind_group group,
                       uint32_t offset_count, const uint32_t *offsets)
{
    bind_group(self_of(gpu), pipeline_of(pipeline), group, offset_count, offsets);
}

void op_cmd_bind_group_pair(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, gpu_bind_group group0,
                            uint32_t offset_count0, const uint32_t *offsets0, gpu_bind_group group1)
{
    bind_group(self_of(gpu), pipeline_of(pipeline), group0, offset_count0, offsets0);
    bind_group(self_of(gpu), pipeline_of(pipeline), group1, 0, 0);
}

// Version 2 packs' fixed-function vertex input (never here: the GLSL pack fetches its own vertices).
void op_cmd_bind_vertex_buffer(s_gpu_backend *gpu, uint32_t, const s_gpu_buffer *, uint32_t, uint32_t)
{
    if (report_once(self_of(gpu), k_report_vertex_buffer))
        log_text(self_of(gpu), "gl: fixed-function vertex buffers are not supported (a version 2 pack's draws)");
}

void op_cmd_bind_index_buffer(s_gpu_backend *gpu, const s_gpu_buffer *buffer, uint32_t offset, uint32_t index_type)
{
    s_gl *d = self_of(gpu);
    if (buffer == 0)
        return;
    d->index_buffer = (s_buffer *)buffer_of(buffer);
    d->index_offset = offset;
    d->index_type = index_type;
    d->stats.index_buffers++;
}

void op_cmd_xenos_bind_memory(s_gpu_backend *gpu, const s_gpu_pipeline *pipeline, s_gpu_buffer *const *streams,
                              s_gpu_buffer *const *exports)
{
    if (pipeline == 0)
        return;
    s_bind_state &b = self_of(gpu)->bind[pipeline_of(pipeline)->bind_point == k_gpu_bind_compute ? 1 : 0];
    for (uint32_t s = 0; s < k_streams; s++)
        b.streams[s] = streams != 0 ? buffer_of(streams[s]) : 0;
    for (uint32_t e = 0; e < k_exports; e++)
        b.exports[e] = exports != 0 ? buffer_of(exports[e]) : 0;
}

void op_cmd_draw(s_gpu_backend *gpu, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex, uint32_t)
{
    s_gl *d = self_of(gpu);
    draw_blended(d, [&] { draw(d, vertex_count, instance_count, first_vertex); });
}

void op_cmd_draw_indexed(s_gpu_backend *gpu, uint32_t index_count, uint32_t instance_count, uint32_t first_index,
                         int32_t vertex_offset, uint32_t)
{
    s_gl *d = self_of(gpu);
    draw_blended(d, [&] { draw_indexed(d, index_count, instance_count, first_index, vertex_offset); });
}

void op_cmd_dispatch(s_gpu_backend *gpu, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z)
{
    dispatch(self_of(gpu), groups_x, groups_y, groups_z);
}

// OpenGL orders every access but a shader's storage writes, whose barrier follows the draw or dispatch.
void op_cmd_memory_barrier(s_gpu_backend *) {}

void op_cmd_copy_buffer(s_gpu_backend *gpu, s_gpu_buffer *source, uint32_t source_offset, s_gpu_buffer *destination,
                        uint32_t destination_offset, uint32_t size)
{
    copy_buffer(self_of(gpu), buffer_of(source), source_offset, buffer_of(destination), destination_offset, size);
}

void op_cmd_copy_buffer_to_image(s_gpu_backend *gpu, s_gpu_buffer *buffer, uint32_t offset, uint32_t row_length,
                                 s_gpu_image *image, uint32_t width, uint32_t height, uint32_t x, uint32_t y)
{
    copy_buffer_to_image(self_of(gpu), buffer_of(buffer), offset, row_length, image_of(image), width, height, x, y);
}

void op_cmd_copy_image_to_buffer(s_gpu_backend *gpu, s_gpu_image *image, uint32_t level, uint32_t layer, int32_t x,
                                 int32_t y, uint32_t width, uint32_t height, s_gpu_buffer *buffer, uint32_t offset)
{
    s_gl *d = self_of(gpu);
    if (!recording(d, "gpu_cmd_copy_image_to_buffer") || image == 0 || buffer == 0 || width == 0 || height == 0)
        return;
    if (d->rendering)
        end_rendering(d);
    read_texels(d, image_of(image), level, layer, x, y, width, height, buffer_of(buffer), offset);
}

void op_cmd_readback(s_gpu_backend *gpu, s_gpu_render_target *target)
{
    s_gl *d = self_of(gpu);
    if (!recording(d, "gpu_cmd_readback") || target == 0)
        return;
    if (d->rendering)
        end_rendering(d);
    s_render_target *t = target_of(target);
    read_texels(d, t->color, 0, 0, 0, 0, t->width, t->height, t->readback, 0);
}

void op_cmd_checkpoint(s_gpu_backend *, const void *) {}

void op_cmd_reinterpret_7e3(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination)
{
    if (source != 0 && destination != 0)
        image_pass(self_of(gpu), k_pass_7e3, "gpu_cmd_reinterpret_7e3", image_of(source), 0, image_of(destination),
                   whole_image(image_of(destination)), 0);
}

uint32_t op_cmd_convert_pwl(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, uint32_t encode)
{
    s_image *from = image_of(source), *to = image_of(destination);
    if (to == 0 || from == 0 || from == to)
        return 0;
    const s_rectangle rect = { 0, 0, (int32_t)least(from->desc.width, to->desc.width),
                               (int32_t)least(from->desc.height, to->desc.height) };
    return image_pass(self_of(gpu), encode ? k_pass_pwl_encode : k_pass_pwl_decode, "gpu_cmd_convert_pwl", from, 0, to, rect, 0)
               ? 1u : 0u;
}

uint32_t op_cmd_downscale_image(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination)
{
    if (source == 0 || destination == 0)
        return 0;
    return image_pass(self_of(gpu), k_pass_downscale, "gpu_cmd_downscale_image", image_of(source), 0, image_of(destination),
                      whole_image(image_of(destination)), 0)
               ? 1u : 0u;
}

uint32_t op_cmd_pack_depth_stencil(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, uint32_t float_depth)
{
    s_gl *d = self_of(gpu);
    s_image *from = image_of(source), *to = image_of(destination);
    if (from == 0 || to == 0 || (from->aspect & k_aspect_depth) == 0 || to->desc.format != k_gpu_format_r8g8b8a8_unorm ||
        !recording(d, "gpu_cmd_pack_depth_stencil"))
        return 0;
    if (from->stencil_view.texture == 0 && d->has_stencil_view) {
        from->stencil_view.swizzle = k_identity_swizzle;
        from->stencil_view.texture = texture_view(d, from, GL_TEXTURE_2D, 1);
        if (from->stencil_view.texture != 0)
            d->f.TexParameteri(GL_TEXTURE_2D, GL_DEPTH_STENCIL_TEXTURE_MODE, GL_STENCIL_INDEX);
    }
    s_texture *stencil = from->stencil_view.texture;
    if (stencil == 0 && report_once(d, k_report_stencil))
        log_text(d, "gl: a stencil buffer read as a texture needs OpenGL 4.3 (it reads as 0)");
    const float parameters[4] = { stencil != 0 ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f };
    return image_pass(d, float_depth ? k_pass_depth_20e4 : k_pass_depth_unorm24, "gpu_cmd_pack_depth_stencil", from, stencil,
                      to, whole_image(to), parameters)
               ? 1u : 0u;
}

void op_cmd_apply_display_gamma(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, s_gpu_buffer *ramp,
                                uint32_t ramp_offset)
{
    s_gl *d = self_of(gpu);
    s_buffer *buffer = buffer_of(ramp);
    if (source == 0 || destination == 0 || buffer == 0 || !recording(d, "gpu_cmd_apply_display_gamma"))
        return;
    if (ramp_offset > buffer->allocated || buffer->allocated - ramp_offset < GPU_DISPLAY_GAMMA_RAMP_SIZE) {
        log_text(d, "gl: the display gamma ramp is outside its buffer");
        return;
    }
    sync_range(d, buffer, ramp_offset, ramp_offset + GPU_DISPLAY_GAMMA_RAMP_SIZE);
    d->f.BindBufferRange(GL_UNIFORM_BUFFER, 0, buffer->id, ramp_offset, GPU_DISPLAY_GAMMA_RAMP_SIZE);
    d->block_buffer[0] = k_unknown;
    image_pass(d, k_pass_gamma, "gpu_cmd_apply_display_gamma", image_of(source), 0, image_of(destination),
               whole_image(image_of(destination)), 0);
}

uint32_t op_cmd_scale_image_rect(s_gpu_backend *gpu, s_gpu_image *source, s_gpu_image *destination, s_gpu_buffer *parameters,
                                 uint32_t parameters_offset, uint32_t width, uint32_t height)
{
    s_image *from = image_of(source), *to = image_of(destination);
    const s_buffer *buffer = buffer_of(parameters);
    if (from == 0 || to == 0 || buffer == 0 || buffer->mapped == 0 || parameters_offset > buffer->allocated ||
        buffer->allocated - parameters_offset < GPU_SCALE_IMAGE_PARAMETERS_SIZE)
        return 0;
    switch (to->desc.format) { // the resolve exponent bias takes these float formats
    case k_gpu_format_r16g16b16a16_sfloat: case k_gpu_format_r16g16_sfloat: case k_gpu_format_r32g32_sfloat:
    case k_gpu_format_r32g32b32a32_sfloat: break;
    default: return 0;
    }
    s_rectangle rect;
    float scale[4];
    memcpy(&rect, buffer->mapped + parameters_offset, sizeof(rect));
    memcpy(scale, buffer->mapped + parameters_offset + sizeof(rect), sizeof(scale));
    rect.width = (int32_t)least((uint32_t)rect.width, align_up(width, 8u));
    rect.height = (int32_t)least((uint32_t)rect.height, align_up(height, 8u));
    return image_pass(self_of(gpu), k_pass_scale, "gpu_cmd_scale_image_rect", from, 0, to, rect, scale) ? 1u : 0u;
}

// The optional graphics passes (Soft shadows, Ambient Occlusion, Image Sharpening) are not in this backend: 0 tells the
// device nothing was drawn, and it draws the original picture.
uint32_t op_cmd_draw_pcss_shadow(s_gpu_backend *, const s_gpu_graphics_state *, s_gpu_image *, s_gpu_image *, s_gpu_image *,
                                 s_gpu_buffer *, uint32_t)
{
    return 0;
}
uint32_t op_cmd_draw_ao_shadow(s_gpu_backend *, const s_gpu_graphics_state *, s_gpu_image *, s_gpu_image *, s_gpu_buffer *,
                               uint32_t)
{
    return 0;
}
uint32_t op_cmd_dispatch_ao_raw(s_gpu_backend *, s_gpu_image *, s_gpu_image *, s_gpu_buffer *, uint32_t, uint32_t, uint32_t)
{
    return 0;
}
uint32_t op_cmd_cas(s_gpu_backend *, s_gpu_image *, s_gpu_image *, s_gpu_buffer *, uint32_t, uint32_t, uint32_t) { return 0; }

int op_occlusion_begin(s_gpu_backend *gpu, uint32_t *out_serial, uint32_t *out_record)
{
    return occlusion_begin(self_of(gpu), out_serial, out_record);
}

void op_occlusion_end(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (d->occlusion_active == 0 || !primary_take(d))
        return;
    occlusion_suspend(d);
    d->occlusion_active = 0;
}

int op_occlusion_result(s_gpu_backend *gpu, uint32_t serial, uint32_t record, uint64_t *out_samples)
{
    const s_borrow borrow(gpu);
    return occlusion_result(self_of(gpu), serial, record, out_samples);
}

void op_surface_destroy(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (!d->on_window || !primary_take(d))
        return;
    d->swapchain = 0;
    d->on_window = 0;
    d->present_pending = 0;
    gl_context_make_current(d->platform, d->primary, false); // off the window before it goes
    gl_window_detach(d->platform);
}

gpu_result op_surface_create(s_gpu_backend *gpu, uint32_t, void *, uintptr_t window)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (window == 0 || !primary_take(d))
        return k_gpu_unsupported;
    op_surface_destroy(gpu);
    if (!gl_window_attach(d->platform, window, 640, 360))
        return k_gpu_unsupported;
    if (!gl_context_make_current(d->platform, d->primary, true)) {
        log_text(d, "gl: the context does not take the window");
        gl_context_make_current(d->platform, d->primary, false);
        gl_window_detach(d->platform);
        return k_gpu_unsupported;
    }
    d->on_window = 1;
    return k_gpu_ok;
}

gpu_result op_swapchain_create(s_gpu_backend *gpu, uint32_t width, uint32_t height, uint32_t vsync, uint32_t limit_queue)
{
    const s_borrow borrow(gpu);
    return swapchain_create(self_of(gpu), width, height, vsync, limit_queue);
}

void op_swapchain_destroy(s_gpu_backend *gpu)
{
    self_of(gpu)->swapchain = 0;
    self_of(gpu)->present_pending = 0;
}

gpu_result op_swapchain_acquire(s_gpu_backend *gpu, uint32_t *out_image_index)
{
    s_gl *d = self_of(gpu);
    if (!d->recording || !d->swapchain) {
        log_text(d, "gl: gpu_swapchain_acquire needs a swapchain and a frame being recorded");
        return k_gpu_error;
    }
    s_frame &frame = d->frames[d->frame_index];
    if (!frame.acquired) {
        uint32_t width, height;
        if (gl_window_size(d->platform, &width, &height) && (width != d->swapchain_width || height != d->swapchain_height))
            return k_gpu_out_of_date;
        frame.acquired = 1;
    }
    if (out_image_index != 0)
        *out_image_index = 0;
    return k_gpu_ok;
}

void op_cmd_blit_to_swapchain(s_gpu_backend *gpu, s_gpu_render_target *target) { blit_to_swapchain(self_of(gpu), target_of(target)); }

gpu_result op_swapchain_present(s_gpu_backend *gpu)
{
    const s_borrow borrow(gpu);
    s_gl *d = self_of(gpu);
    if (!d->present_pending || !d->swapchain || !primary_take(d)) {
        log_text(d, "gl: gpu_swapchain_present without an acquired image in the last frame");
        return k_gpu_error;
    }
    d->present_pending = 0;
    const bool shown = gl_window_swap(d->platform);
    primary_release(d);
    return shown ? k_gpu_ok : k_gpu_surface_lost;
}

const s_gpu_backend_ops k_ops = {
    op_destroy,
    op_wait_idle,
    op_get_pipeline_cache,
    op_pipelines_created,
    op_frame_index,
    op_view_epoch,
    op_get_stats,
    op_rendering,
    op_occlusion_active,
    op_set_checkpoint_describe,
    op_format_storage,
    op_format_blendable_filterable,
    op_buffer_create,
    op_buffer_destroy,
    op_buffer_retire,
    op_buffer_mapped,
    op_buffer_invalidate,
    op_buffer_download,
    op_buffer_upload,
    op_buffer_device_address,
    op_image_create,
    op_image_destroy,
    op_image_retire,
    op_image_get_desc,
    op_image_view,
    op_image_view, // sampled_view
    op_image_array_view,
    op_image_swizzled_view,
    op_image_upload,
    op_sampler_create,
    op_sampler_destroy,
    op_pack_shader_module,
    op_pack_xenos_module,
    op_pack_release,
    op_pack_graphics_pipeline,
    op_pack_compute_pipeline,
    op_xenos_layout,
    op_graphics_pipeline_create_stages,
    op_compute_pipeline_create_handle,
    op_pipeline_adopt,
    op_pipeline_destroy,
    op_pipeline_bind_layout,
    op_pipeline_vertex_streams,
    op_pipeline_library_vertex_input,
    op_pipeline_library_pre_rasterization,
    op_pipeline_library_fragment_shader,
    op_pipeline_library_fragment_output,
    op_pipeline_library_destroy,
    op_pipeline_link,
    op_pipeline_link_handle,
    op_pipeline_replace,
    op_graphics_state_static_key,
    op_bind_group_allocate,
    op_bind_group_free,
    op_bind_groups_reset_cached,
    op_bind_write_buffer,
    op_bind_write_image,
    op_bind_write_sampler,
    op_bind_write_textures,
    op_frame_begin,
    op_frame_end,
    op_frame_wait,
    op_render_target_create,
    op_render_target_destroy,
    op_render_target_get_info,
    op_render_target_color_image,
    op_render_target_read,
    op_cmd_begin_rendering,
    op_cmd_end_rendering,
    op_cmd_clear_attachments,
    op_cmd_copy_image,
    op_cmd_copy_depth,
    op_cmd_copy_rects,
    op_cmd_set_viewport,
    op_cmd_set_scissor,
    op_cmd_bind_pipeline,
    op_cmd_bind_group,
    op_cmd_bind_group_pair,
    op_cmd_bind_vertex_buffer,
    op_cmd_bind_index_buffer,
    op_cmd_xenos_bind_memory,
    op_cmd_draw,
    op_cmd_draw_indexed,
    op_cmd_dispatch,
    op_cmd_memory_barrier,
    op_cmd_copy_buffer,
    op_cmd_copy_buffer_to_image,
    op_cmd_copy_image_to_buffer,
    op_cmd_readback,
    op_cmd_checkpoint,
    op_cmd_reinterpret_7e3,
    op_cmd_convert_pwl,
    op_cmd_downscale_image,
    op_cmd_pack_depth_stencil,
    op_cmd_apply_display_gamma,
    op_cmd_scale_image_rect,
    op_cmd_draw_pcss_shadow,
    op_cmd_draw_ao_shadow,
    op_cmd_dispatch_ao_raw,
    op_cmd_cas,
    op_occlusion_begin,
    op_occlusion_end,
    op_occlusion_result,
    op_surface_create,
    op_surface_destroy,
    op_swapchain_create,
    op_swapchain_destroy,
    op_swapchain_acquire,
    op_cmd_blit_to_swapchain,
    op_swapchain_present,
    nullptr, // cmd_xenos_vertex_input
    nullptr, // loads_color_inside_pass
    nullptr, // cmd_begin_rendering_with_load
};
static_assert(sizeof(k_ops) == 113 * sizeof(void *), "every operation of s_gpu_backend_ops");

// ---- creation ----

int32_t environment_number(const char *name, int32_t fallback)
{
    const char *text = getenv(name);
    if (text == 0 || *text < '0' || *text > '9')
        return fallback;
    int32_t value = 0;
    for (; *text >= '0' && *text <= '9' && value < 100000; text++)
        value = value * 10 + (*text - '0');
    return value;
}

bool load_functions(s_gl *d)
{
    char name[64];
    const char *missing = 0;
#define GL_LOAD(result, function, parameters)                          \
    {                                                                  \
        snprintf(name, sizeof(name), "gl%s", #function);               \
        void *address = gl_platform_function(d->platform, name);       \
        memcpy(&d->f.function, &address, sizeof(address));             \
    }
#define GL_LOAD_REQUIRED(result, function, parameters)                 \
    GL_LOAD(result, function, parameters)                              \
    if (d->f.function == 0)                                            \
        missing = #function;
    GL_REQUIRED_FUNCTIONS(GL_LOAD_REQUIRED)
    GL_OPTIONAL_FUNCTIONS(GL_LOAD)
#undef GL_LOAD_REQUIRED
#undef GL_LOAD
    if (missing != 0)
        log_text(d, "gl: the driver has no gl%s", missing);
    return missing == 0;
}

bool has_extension(s_gl *d, const char *name)
{
    GLint count = 0;
    d->f.GetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; i++) {
        const char *extension = (const char *)d->f.GetStringi(GL_EXTENSIONS, (GLuint)i);
        if (extension != 0 && strcmp(extension, name) == 0)
            return true;
    }
    return false;
}

gpu_result create_device(s_gl *d, const s_gpu_backend_create_info *info)
{
    d->platform = gl_platform_open(info->window_system, port_window_native_display(), d->log, d->log_context);
    if (d->platform == 0)
        return k_gpu_unsupported;
    const int32_t wanted = environment_number("HALO3_GL_VERSION", 0);
    const bool debug = environment_number("HALO3_GL_DEBUG", info->validation ? 1 : 0) != 0;
    static const int k_versions[] = { 46, 45, 44, 43, 42, 41, 40, 33, 32, 31 };
    for (int version : k_versions) {
        if (wanted >= 31 && version > wanted)
            continue;
        d->root = gl_context_create(d->platform, 0, version / 10, version % 10, false);
        if (d->root == 0)
            continue;
        d->version = version;
        d->primary = gl_context_create(d->platform, d->root, version / 10, version % 10, debug);
        break;
    }
    if (d->primary == 0) {
        log_text(d, "gl: the driver has no OpenGL 3.1 context");
        return k_gpu_unsupported;
    }
    if (!primary_take(d) || !load_functions(d))
        return k_gpu_unsupported;
    s_gpu_caps &caps = d->base.caps;
    GLint major = 0, minor = 0;
    d->f.GetIntegerv(GL_MAJOR_VERSION, &major);
    d->f.GetIntegerv(GL_MINOR_VERSION, &minor);
    // a driver may give a later version than asked for; HALO3_GL_VERSION then still holds it to the one named
    if (wanted < 31 && major * 10 + minor > d->version)
        d->version = major * 10 + minor;
    caps.api_major = (uint32_t)d->version / 10u;
    caps.api_minor = (uint32_t)d->version % 10u;
    const char *renderer = (const char *)d->f.GetString(GL_RENDERER);
    const char *driver = (const char *)d->f.GetString(GL_VERSION);
    snprintf(caps.device_name, sizeof(caps.device_name), "%s", renderer != 0 ? renderer : "unknown device");
    const int v = d->version;
    // extensions only where no version was asked for by name (that is how the fallbacks are tried out)
    const bool extensions = wanted < 31;
#define GL_HAS(since, extension) (v >= (since) || (extensions && has_extension(d, extension)))
    d->glsl = v >= 43 ? 430 : v >= 42 ? 420 : v >= 41 ? 410 : v >= 40 ? 400 : v >= 33 ? 330 : v >= 32 ? 150 : 140;
    // what OpenGL 3.3 brought and an older driver must have as extensions
    static const char *const k_extensions_31[] = { "GL_ARB_explicit_attrib_location", "GL_ARB_shader_bit_encoding",
                                                   "GL_ARB_sampler_objects", "GL_ARB_timer_query", "GL_ARB_sync",
                                                   "GL_ARB_draw_elements_base_vertex", "GL_ARB_seamless_cube_map" };
    for (const char *name : k_extensions_31)
        if (v < 33 && !has_extension(d, name)) {
            log_text(d, "gl: %s has OpenGL %d.%d without %s", caps.device_name, v / 10, v % 10, name);
            return k_gpu_unsupported;
        }
    if (v < 33 && !has_extension(d, "GL_EXT_texture_swizzle") && !has_extension(d, "GL_ARB_texture_swizzle")) {
        log_text(d, "gl: %s has OpenGL %d.%d without GL_EXT_texture_swizzle", caps.device_name, v / 10, v % 10);
        return k_gpu_unsupported;
    }
    d->has_geometry = v >= 32;
    // (not on 3.1, whatever its extensions: GLSL 1.40 cannot declare gl_PerVertex again, and draw_rectangles sets a uniform)
    d->has_separate = d->has_geometry && GL_HAS(41, "GL_ARB_separate_shader_objects") && d->f.UseProgramStages != 0 &&
                      d->f.GenProgramPipelines != 0 && d->f.BindProgramPipeline != 0 && d->f.DeleteProgramPipelines != 0 &&
                      d->f.ProgramParameteri != 0 && environment_number("HALO3_GL_SEPARATE", 1) != 0;
    d->has_buffer_storage = GL_HAS(44, "GL_ARB_buffer_storage") && d->f.BufferStorage != 0;
    d->has_clip_control = GL_HAS(45, "GL_ARB_clip_control") && d->f.ClipControl != 0;
    d->has_texture_storage = GL_HAS(42, "GL_ARB_texture_storage") && d->f.TexStorage2D != 0 && d->f.TexStorage3D != 0;
    d->has_texture_view = d->has_texture_storage && GL_HAS(43, "GL_ARB_texture_view") && d->f.TextureView != 0;
    d->has_stencil_view = d->has_texture_view && GL_HAS(43, "GL_ARB_stencil_texturing");
    d->has_copy_image = GL_HAS(43, "GL_ARB_copy_image") && d->f.CopyImageSubData != 0;
    d->has_blend_indexed = GL_HAS(40, "GL_ARB_draw_buffers_blend") && d->f.BlendFuncSeparatei != 0 &&
                           d->f.BlendEquationSeparatei != 0;
    d->has_storage_buffers = v >= 43 && d->f.DispatchCompute != 0 && d->f.ShaderStorageBlockBinding != 0 &&
                             d->f.GetProgramResourceIndex != 0 && d->f.MemoryBarrier != 0;
    d->has_half_packing = GL_HAS(42, "GL_ARB_shading_language_packing");
    d->has_viewport_float = GL_HAS(41, "GL_ARB_viewport_array") && d->f.ViewportIndexedf != 0;
    d->has_separate = d->has_separate && (d->has_viewport_float || d->f.ProgramUniform4fv != 0);
    d->has_mirror_clamp = GL_HAS(44, "GL_ARB_texture_mirror_clamp_to_edge") || has_extension(d, "GL_EXT_texture_mirror_clamp") ||
                          has_extension(d, "GL_ATI_texture_mirror_once");
    GLint binary_formats = 0;
    if (GL_HAS(41, "GL_ARB_get_program_binary") && d->f.GetProgramBinary != 0 && d->f.ProgramBinary != 0 &&
        d->f.ProgramParameteri != 0)
        d->f.GetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &binary_formats);
    d->has_binaries = binary_formats > 0;
    if (!has_extension(d, "GL_EXT_texture_compression_s3tc")) {
        log_text(d, "gl: %s has no S3TC textures", caps.device_name);
        return k_gpu_unsupported;
    }
    if (v >= 46 || has_extension(d, "GL_EXT_texture_filter_anisotropic") || has_extension(d, "GL_ARB_texture_filter_anisotropic"))
        d->f.GetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &d->max_anisotropy);
    if (debug && GL_HAS(43, "GL_KHR_debug") && d->f.DebugMessageCallback != 0) {
        d->has_debug = 1;
        d->f.Enable(GL_DEBUG_OUTPUT);
        d->f.Enable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        d->f.DebugMessageCallback(debug_message, d);
    }
    GLint alignment = 256, combined = 0, texels = 0;
    d->f.GetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
    d->f.GetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &combined);
    d->f.GetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &texels);
    if (wanted == 31)
        combined = 32; // (the least it may have, to try that out)
    d->units = combined >= (GLint)k_units ? k_units : 32u;
    d->stream_unit = d->units == k_units ? 20u : 16u;
    if (combined < 32 || texels < (32 << 20)) {
        log_text(d, "gl: %s has %d texture units and buffer textures of %d texels: too few", caps.device_name, combined, texels);
        return k_gpu_unsupported;
    }
    caps.uniform_offset_alignment = alignment > 16 ? (uint32_t)alignment : 16u;
    // the state no draw changes
    d->f.GenVertexArrays(1, &d->vertex_array);
    d->f.BindVertexArray(d->vertex_array); // the shaders fetch their own vertices: it holds the index buffer alone
    d->f.Enable(GL_PROGRAM_POINT_SIZE);
    if (v < 32) {
        d->f.Enable(0x8861 /* GL_POINT_SPRITE */); // (a 3.1 context may keep the old functions, where it is off at first)
        d->f.GetError();
    }
    d->f.PointParameteri(GL_POINT_SPRITE_COORD_ORIGIN, GL_LOWER_LEFT); // (the window's y grows downwards here)
    d->f.Enable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    if (d->has_clip_control)
        d->f.ClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    forget_bindings(d);
    // which formats can be drawn into
    for (uint32_t format = 0; format < k_gpu_format_count; format++) {
        const s_format &f = format_of(format);
        if (f.internal == 0 || format_is_bc(format))
            continue;
        s_texture *texture = texture_make(d, GL_TEXTURE_2D);
        if (texture == 0)
            return k_gpu_out_of_memory;
        texture_allocate(d, texture, format, 1, 4, 4, 1);
        GLuint framebuffer = 0;
        d->f.GenFramebuffers(1, &framebuffer);
        bind_framebuffer(d, GL_DRAW_FRAMEBUFFER, framebuffer);
        d->f.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, f.aspect == k_aspect_color ? GL_COLOR_ATTACHMENT0 : GL_DEPTH_STENCIL_ATTACHMENT,
                                  GL_TEXTURE_2D, texture->id, 0);
        const GLenum buffers[1] = { f.aspect == k_aspect_color ? (GLenum)GL_COLOR_ATTACHMENT0 : (GLenum)GL_NONE };
        d->f.DrawBuffers(1, buffers);
        d->renderable[format] = d->f.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE ? 1u : 0u;
        bind_framebuffer(d, GL_DRAW_FRAMEBUFFER, 0);
        d->f.DeleteFramebuffers(1, &framebuffer);
        texture_release(d, texture);
    }
    caps.depth_stencil_format = d->renderable[k_gpu_format_d32_sfloat_s8_uint] ? (uint32_t)k_gpu_format_d32_sfloat_s8_uint
                                                                               : (uint32_t)k_gpu_format_d24_unorm_s8_uint;
    // what an empty image slot reads: zeros
    static const GLenum k_targets[4] = { GL_TEXTURE_2D, GL_TEXTURE_3D, GL_TEXTURE_CUBE_MAP, GL_TEXTURE_2D_ARRAY };
    static const uint8_t k_zeros[4] = {};
    d->f.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (uint32_t i = 0; i < 4; i++) {
        s_texture *texture = d->null_textures[i] = texture_make(d, k_targets[i]);
        if (texture == 0)
            return k_gpu_out_of_memory;
        texture_allocate(d, texture, k_gpu_format_r8g8b8a8_unorm, 1, 1, 1, 1);
        for (uint32_t face = 0; face < (i == 2u ? 6u : 1u); face++) {
            if (i == 1u || i == 3u)
                d->f.TexSubImage3D(k_targets[i], 0, 0, 0, 0, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, k_zeros);
            else
                d->f.TexSubImage2D(i == 2u ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : k_targets[i], 0, 0, 0, 1, 1, GL_RGBA,
                                   GL_UNSIGNED_BYTE, k_zeros);
        }
    }
    s_gpu_sampler_desc clamp = {};
    clamp.mag_filter = clamp.min_filter = k_gpu_filter_linear;
    clamp.address_u = clamp.address_v = clamp.address_w = k_gpu_address_clamp_to_edge;
    d->linear_clamp = sampler_make(d, &clamp);
    // the binary cache is this driver's (and this version's shaders') alone
    d->binary_seed = hash_bytes(k_hash_start, caps.device_name, strlen(caps.device_name));
    if (driver != 0)
        d->binary_seed = hash_bytes(d->binary_seed, driver, strlen(driver));
    if (d->has_binaries)
        load_pipeline_cache(d, (const uint8_t *)info->pipeline_cache_data, info->pipeline_cache_size);
    // frames
    d->frame_count = info->frames_in_flight == 0 ? 2u : least(info->frames_in_flight, GPU_FRAMES_MAX);
    d->stats.gpu_frame_ms = -1.0f;
    for (uint32_t i = 0; i < d->frame_count; i++) {
        s_frame &frame = d->frames[i];
        d->f.GenQueries(2, frame.timestamps);
        frame.records = (s_occlusion_record *)calloc(k_occlusion_records, sizeof(s_occlusion_record));
        frame.results = (uint64_t *)calloc(k_occlusion_records, sizeof(uint64_t));
        if (frame.records == 0 || frame.results == 0)
            return k_gpu_out_of_memory;
    }
    d->frame_index = d->frame_count - 1u; // the first frame_begin takes slot 0
    d->bind_layouts[k_bind_constants].kind = k_bind_constants;
    d->bind_layouts[k_bind_textures].kind = k_bind_textures;
    d->has_tessellation = v >= 40 && d->f.PatchParameteri != 0;
    caps.tessellation = 1; // (k_patch_segments)
    static const char k_export_fragment[] = "flat in uint xe_export_word;\nout uint xe_word;\nvoid main() { xe_word = xe_export_word; }\n";
    if (!d->has_storage_buffers &&
        (d->export_fragment = shader_wrap(k_export_fragment, (uint32_t)sizeof(k_export_fragment) - 1u)) == 0)
        return k_gpu_out_of_memory;
    caps.sampler_mirror_clamp_to_edge = d->has_mirror_clamp;
#undef GL_HAS
    return k_gpu_ok;
}

void backend_destroy(s_gl *d)
{
    if (d == 0)
        return;
    if (d->platform != 0 && d->primary != 0 && primary_take(d) && d->f.Finish != 0) {
        op_surface_destroy(&d->base);
        d->f.Finish();
        for (s_frame &frame : d->frames) {
            destroy_retired(d, frame);
            for (uint32_t g = 0; g < frame.groups.count; g++)
                group_release(d, frame.groups.items[g]);
            frame.groups.release();
            frame.retired.release();
            if (frame.occlusion_queries.count != 0)
                d->f.DeleteQueries((GLsizei)frame.occlusion_queries.count, frame.occlusion_queries.items);
            frame.occlusion_queries.release();
            d->f.DeleteQueries(2, frame.timestamps);
            if (frame.done != 0)
                d->f.DeleteSync(frame.done);
        }
        for (uint32_t i = 0; i < d->cached_groups.count; i++)
            group_release(d, d->cached_groups.items[i]);
        op_pack_release(&d->base);
        for (s_pass &pass : d->passes)
            d->f.DeleteProgram(pass.program);
        for (s_texture *&target : d->export_targets)
            texture_release(d, target);
        free(d->export_fragment);
        for (s_texture *&texture : d->null_textures)
            texture_release(d, texture);
        d->f.DeleteSamplers(1, &d->linear_clamp);
        for (uint32_t i = 0; i < d->framebuffers.count; i++)
            d->f.DeleteFramebuffers(1, &d->framebuffers.items[i].id);
        d->f.DeleteVertexArrays(1, &d->vertex_array);
    }
    if (d->platform != 0) {
        if (d->primary != 0 && t_primary == d->serial) {
            gl_context_make_current(d->platform, 0, false);
            t_primary = 0;
        }
        for (uint32_t i = 0; i < d->workers.count; i++)
            gl_context_destroy(d->platform, d->workers.items[i]);
        gl_context_destroy(d->platform, d->primary);
        gl_context_destroy(d->platform, d->root);
        gl_platform_close(d->platform);
    }
    for (s_frame &frame : d->frames) {
        free(frame.records);
        free(frame.results);
    }
    d->cached_groups.release();
    while (d->free_groups != 0) {
        s_group *next = d->free_groups->next_free;
        free(d->free_groups);
        d->free_groups = next;
    }
    for (uint32_t i = 0; i < d->binaries.count; i++)
        free(d->binaries.items[i].data);
    d->binaries.release();
    d->framebuffers.release();
    d->workers.release();
    if (d->monitor != 0)
        port_gpu_monitor_destroy(d->monitor);
    free(d);
}

} // namespace

extern "C" gpu_result gl_gpu_backend_create(const s_gpu_backend_create_info *info, s_gpu_backend **out_backend)
{
    *out_backend = 0;
    s_gl *d = (s_gl *)calloc(1, sizeof(s_gl));
    if (d == 0)
        return k_gpu_out_of_memory;
    static uint32_t g_serial;
    d->serial = ++g_serial;
    d->log = info->log != 0 ? info->log : default_log;
    d->log_context = info->log != 0 ? info->log_context : 0;
    d->base.ops = &k_ops;
    d->base.lost_ptr = &d->lost;
    d->monitor = port_gpu_monitor_create();
    const gpu_result result = d->monitor != 0 ? create_device(d, info) : (gpu_result)k_gpu_out_of_memory;
    if (result != k_gpu_ok) {
        backend_destroy(d);
        return result;
    }
    s_gpu_caps &caps = d->base.caps;
    caps.kind = k_gpu_backend_gl;
    caps.name = "gl";
    caps.api_name = "OpenGL";
    caps.shader_module_format = SHADER_PACK_MODULE_FORMAT_GLSL;
    caps.pipeline_cache_file = gpu_backend_pipeline_cache_file(k_gpu_backend_gl);
    caps.frames_in_flight = d->frame_count;
    caps.validation = d->has_debug;
    caps.vertex_id_excludes_base_vertex = 0; // gl_VertexID counts from the draw's base vertex
    caps.point_sprites = 1;
    caps.triangle_fans = 1;
    caps.clip_distance = 1;
    caps.geometry = 1;
    caps.full_draw_index = 1;
    caps.dynamic_draw_state = 1;
    // the universal layout's counts: a module binds only what it reads
    caps.max_stage_samplers = 2048;
    caps.max_stage_sampled_images = 1000000;
    caps.max_stage_uniform_buffers = 14;
    caps.max_dynamic_uniform_buffers = k_blocks;
    caps.max_bind_groups = 2;
    d->base.frame_index_ptr = &d->frame_index;
    d->base.rendering_ptr = &d->rendering;
    d->base.rendering_width_ptr = &d->rendering_width;
    d->base.rendering_height_ptr = &d->rendering_height;
    log_text(d, "gl: %s, OpenGL %u.%u%s%s%s%s, %u cached programs", caps.device_name, caps.api_major, caps.api_minor,
             d->has_separate ? "" : ", linked pairs", d->has_buffer_storage ? "" : ", copied buffers",
             d->has_clip_control ? "" : ", -w..w depth", d->has_storage_buffers ? "" : ", exports as points", d->binaries.count);
    if (!d->has_geometry)
        log_text(d, "gl: no geometry shaders: rectangles are made by the vertex shader");
    if (!d->has_tessellation)
        log_text(d, "gl: no tessellation shaders: water is drawn as grids");
    primary_release(d); // the thread that draws may be another
    *out_backend = &d->base;
    return k_gpu_ok;
}

extern "C" void gl_gpu_release_thread(s_gpu_backend *gpu)
{
    if (gpu != 0 && gpu->ops == &k_ops)
        primary_release(self_of(gpu));
}

#endif
