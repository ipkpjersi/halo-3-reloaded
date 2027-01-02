// port/tools/shaderpack: what its files share (main.cpp: options and the pack helpers; map.cpp: the .map reader;
// microcode.cpp: the retail shaders; xenos.cpp: the version 3 pack; dxil.cpp: the version 4 pack; dxbc.cpp: its
// Direct3D 11 and 10 forms; glsl.cpp: its OpenGL form; spawn.cpp: running DXC / spirv-opt).
#ifndef PORT_TOOLS_SHADERPACK_SHADERPACK_H
#define PORT_TOOLS_SHADERPACK_SHADERPACK_H

#include "../xenos_spirv/xenos.h"

// ---- main.cpp ----

enum Pack_Stage : u8 {
    VS = 0,
    PS = 1,
    CS = 2,
};
extern const char *const stage_name[3];

struct Options {
    Array<Str> maps;
    bool all;
    Str maps_dir;
    Array<Str> dlc_dirs;
    Str out;
    int jobs;
    bool rebuild;
    bool survey;
    Str dump;
    Str executable;
    Str game; // --game: the PC game whose own shader functions are read too (default: next to this tool)
    Str dxc;
    bool xenos;          // --xenos: the version 3 pack from the retail microcode (xenos.cpp)
    u32 xenos_abi;       // --xenos-abi 5|6|7
    Str xenos_modules;   // --xenos-modules DIR: also write each unique module as DIR/<index>.spv (spirv-val)
    bool xenos_no_opt;   // --no-opt: skip spirv-opt -O on --xenos modules
    bool xenos_rect_tess; // --rect-tess: rectangle lists through tessellation (hosts without geometry shaders, MoltenVK)
    bool dxil;           // --dxil: the version 4 pack, the retail microcode translated to HLSL and compiled to DXIL
    Str dxil_work;       // --dxil-work DIR
    bool dxbc;           // --dxbc: the Direct3D 11 pack, as --dxil compiled to shader model 5.0 DXBC (dxbc.cpp)
    bool dx10;           // --dx10 (with dxbc): the Direct3D 10 pack, shader model 4.0 (dxbc.cpp)
    bool glsl;           // --glsl: the OpenGL pack, as --dxil with GLSL 3.30 text for modules (glsl.cpp)
    bool out_given;
    bool progress; // --progress: emit "PROGRESS <0..100> <message>" lines for GUI launchers
};
extern Options opts;
extern Str g_exe; // this tool's path as it was started (argv[0])

// --dxbc, --dx10 and --glsl share the --dxil build path. Report the selected format throughout setup.
static inline const char *shaderpack_tag() {
    return opts.xenos ? "--xenos" : opts.glsl ? "--glsl" : opts.dx10 ? "--dx10" : opts.dxbc ? "--dxbc" : "--dxil";
}

template <typename... A> TOOL_NORETURN static inline void fail(const char *f, const A &...a) {
    errf("shaderpack: ");
    errfln(f, a...);
    tool_exit(2);
}

bool write_file(Str path, Str text);

// the pack's string table: each string once, NUL-terminated
struct Strings {
    Buf data;
    Map<Str, u32> offsets;
};
u32 intern(Strings *st, Str s);

// a tool's `--version` output (stdout then stderr), part of the --dxil compile cache key
Str tool_version(Str tool);

// zlib level 9 of data (a heap buffer)
Slice<u8> compress_module(Slice<u8> data, int level = 9);

// ---- spawn.cpp ----

// Runs cmd and blocks until it ends: whether it exited normally and its exit code. A run past the time limit is
// stopped and started again, up to three runs; err says so when every one of them got stuck (or why it could not run).
struct Spawn_Result {
    bool exited;
    int code;
    Str err;
};
Spawn_Result dxil_spawn(Slice<Str> cmd);

// ---- map.cpp ----

struct Map_File {
    Str path;
    Array<u8> b;
#ifdef __ANDROID__
    bool mapped;
#endif
    u32 vbase; // tag-space virtual base
    isize tag_file; // file offset of the tag section
    isize tag_size;
    isize names_at;
    isize nindex_at;
    isize sidx_at;
    isize sdata_at;
    isize nstrings;
    isize ngroups;
    isize groups;
    isize ntags;
    isize tags;
};

// bounds-checked big-endian reads (an out-of-range read stops the tool, as Odin's slices did)
static inline u32 be32(const Array<u8> &b, isize o) {
    TOOL_CHECK(o >= 0 && o + 4 <= b.len, "read past the end of a file");
    return be32_at(b.data + o);
}
static inline u32 be16(const Array<u8> &b, isize o) {
    TOOL_CHECK(o >= 0 && o + 2 <= b.len, "read past the end of a file");
    return be16_at(b.data + o);
}
static inline u32 be32(Slice<u8> b, isize o) {
    TOOL_CHECK(o >= 0 && o + 4 <= b.len, "read past the end of a file");
    return be32_at(b.data + o);
}
static inline u32 be16(Slice<u8> b, isize o) {
    TOOL_CHECK(o >= 0 && o + 2 <= b.len, "read past the end of a file");
    return be16_at(b.data + o);
}

struct Tag_Group {
    char g[4];
};
bool map_open(Str path, Map_File *m);
void map_close(Map_File *m);
bool map_open_bytes(Str path, Array<u8> b, Map_File *m); // takes `b`
bool map_at(Map_File *m, u32 ptr, isize size, isize *at);
Str map_sid(Map_File *m, u32 v);
bool map_tag_group(Map_File *m, isize t, Tag_Group *group, u32 *address);
Str map_tag_name(Map_File *m, isize t);
isize map_tag_ref(Map_File *m, isize o);
static inline bool group_is(Tag_Group g, const char *s) { return memcmp(g.g, s, 4) == 0; }

// ---- packages.cpp ----

// where a map is read from: a file, or an entry of a marketplace package
struct Map_Source {
    Str path;      // the file, or the package's path and the entry's name
    Str package;   // empty for a file
    isize entry;   // in the package
    bool optional; // a player's own add-on: left out when it cannot be read
};

void package_list_maps(Str path, Array<Map_Source> *out); // nothing for a file that is no Halo 3 marketplace package
bool package_read_map(const Map_Source *source, Array<u8> *out);

// ---- microcode.cpp ----

// D3DXREGISTER_SET
static const u8 REGSET_BOOL = 0;
static const u8 REGSET_INT4 = 1;
static const u8 REGSET_FLOAT4 = 2;
static const u8 REGSET_SAMPLER = 3;

struct Xbox_Constant {
    Str name; // the parameter's string id text
    u16 reg;
    u8 count;
    u8 set; // D3DXREGISTER_SET
};

enum Microcode_Kind : u8 {
    Kind_Explicit = 0, // rasterizer_globals explicit shader (vtsh / pixl)
    Kind_Template = 1, // render-method template's own vtsh / pixl (rmt2)
    Kind_Shared = 2,   // render-method definition's shared shaders (glvs / glps)
    Kind_Function = 3, // a D3D shader function the executable embeds (CreateVertexShader / CreatePixelShader)
};

// What one compiled shader implements, as the tags say.
struct Microcode_Source {
    Microcode_Kind kind;
    Str name; // explicit shader, template, or render method definition (shaders\<type>)
    isize explicit_slot; // explicit slot, -1 otherwise
    isize ep, vt; // entry point, vertex type (-1 when the tag does not say)
    isize category; // glps entry point selected per option of this category, -1 otherwise
    isize option;
    Array<Xbox_Constant> constants;
};

struct Microcode_Shader {
    u64 hash;
    isize size;
    Pack_Stage stage;
    Array<Microcode_Source> sources;
    // keep_code: the bytes the translator reads (xenos_spirv translate_shader): the D3D shader object (0x28 PS / 0x368
    // VS; zeros for an executable function, which has none) followed by the container's virtual part, and the physical
    // part (the hashed bytes)
    Array<u8> object;
    Array<u8> ucode;
    u64 semantics; // microcode_semantics of its container
};

struct Microcode_Set {
    Array<Microcode_Shader> shaders;
    Map<u64, isize> index; // hash ~ stage -> shaders index
    int errors;
    bool keep_code; // keep each shader's object and physical bytes (--xenos / --dxil)
};

xenos::Guest_Grid guest_grid(Microcode_Shader *s);
bool map_read_microcode(Map_File *m, Microcode_Set *set);
bool microcode_read_executable(Str path, Microcode_Set *set, int *found);
bool microcode_read_game_executable(Str path, Microcode_Set *set, int *found);
void microcode_survey(Microcode_Set *set);
void microcode_dump(Microcode_Set *set, Str filter);
static inline xenos::Stage xenos_stage(Pack_Stage s) { return s == PS ? xenos::Stage_Pixel : xenos::Stage_Vertex; }

// ---- xenos.cpp ----

// s_shader_pack_file_xenos flags
static const u32 XENOS_FLAG_KILLS = 1;
static const u32 XENOS_FLAG_MEMEXPORT = 2;
static const u32 XENOS_FLAG_DEPTH = 4;
static const u32 XENOS_FLAG_LABELS = 8;
static const u32 XENOS_FLAG_POINT_SIZE = 16;
static const u32 XENOS_FLAG_BDA = 32;
static const u32 XENOS_FLAG_GUEST_GRID_MASK = 64;
static const u32 XENOS_FLAG_DISPLAY_GRID_MASK = 128;
static const u32 XENOS_FLAG_BOUNDED_FETCH = 256;
static const u32 XENOS_FLAG_PARTICLE_LAYOUT_V1 = 512;
static const u32 XENOS_FLAG_MESH_LAYOUT_NO_CLIP = 2048;
static const u32 XENOS_FLAG_ZERO_ALPHA = 4096;
static const u32 XENOS_FLAG_SNAPSHOT_ALPHA = 8192;

void read_game_shaders(Microcode_Set *mc);
void xenos_build(Microcode_Set *mc, isize maps);

// the xenos table order (hash_hi, hash_lo, stage) of the set's shaders
Array<isize> xenos_table_order(Microcode_Set *mc);
// one shader's xenos table row (and its texture / element / def / stream rows), shared by versions 3 and 4
struct Xenos_Tables {
    Buf xtable, textures, elements, defs, streams;
    u32 ntex, nel, ndef, nstream;
};
void xenos_table_row(Xenos_Tables *t, Strings *st, Microcode_Shader *s, xenos::Meta *m, isize module, u32 layout = 0);
// one manifest line's columns up to the memexport streams (no newline), shared by versions 3 and 4
void xenos_manifest_row(Buf *mb, Microcode_Shader *s, xenos::Meta *m, isize module);

// ---- dxil.cpp ----

void dxil_build(Microcode_Set *mc, isize maps);

struct Dxil_Module {
    Str text;
    Str profile;
    Str entry;
    u64 hash;
    Str label; // manifest: what the module is
    Slice<u8> code;
    Slice<u8> compressed;
    bool cached;
    Str error;
    u32 parts; // DXIL_PART_* found in the container
};

struct Dxil_Compile_Pool {
    Slice<Dxil_Module> modules;
    isize next;
    isize done;
    isize last_pct;
    Str dxc_version;
    Str work;
    bool dxbc; // --dxbc: shader model 5.0 through D3DCompile (dxbc.cpp)
    bool dx10; // --dx10: with dxbc, shader model 4.0
    bool glsl; // --glsl: GLSL text (glsl.cpp)
};

// ---- dxbc.cpp ----

static const u32 DXBC_FORMAT = 0x43425844; // "DXBC" little-endian (shader_pack.h SHADER_PACK_MODULE_FORMAT_DXBC)

static const u32 DX10_FORMAT = 0x34435844; // "DXC4" little-endian (shader_pack.h SHADER_PACK_MODULE_FORMAT_DXBC4)

// The Direct3D 12 module text in shader model 5.0 form (4.0: dx10) (a heap string), or false and *err (more textures or
// samplers than the device binds, or a form it does not know).
bool dxbc_module(Str text, Str profile, bool dx10, bool flips, Str *out, Str *err);
Str dxbc_profile(Str profile, bool dx10);
Str dxbc_check_container(Slice<u8> code);
void dxbc_compile_module(Dxil_Compile_Pool *pool, isize i);
Str dxbc_compiler_error();

// ---- glsl.cpp ----

static const u32 GLSL_FORMAT = 0x4C534C47; // "GLSL" little-endian (shader_pack.h SHADER_PACK_MODULE_FORMAT_GLSL)

// The Direct3D 12 module text as GLSL 3.30 without its #version line (a heap string), or false and *err.
bool glsl_module(Str text, Str profile, Str *out, Str *err);
Str glsl_helper_rect_gs(u32 locations);
Str glsl_helper_point_gs();
Str glsl_helper_tess_vs();
Str glsl_helper_tess_tcs();
void glsl_compile_module(Dxil_Compile_Pool *pool, isize i);

#endif
