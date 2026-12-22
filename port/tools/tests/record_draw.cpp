// CPU-only call capture. No graphics API, window or device.
#include <cassert>
#include <cstdio>
#define _CountLeadingZeros(x) __builtin_clz(x)
enum D3DPRIMITIVETYPE { D3DPT_POINTLIST, D3DPT_LINELIST, D3DPT_LINESTRIP,
    D3DPT_TRIANGLELIST, D3DPT_TRIANGLEFAN, D3DPT_TRIANGLESTRIP, D3DPT_QUADLIST, D3DPT_FORCE_DWORD };
enum { D3DRS_ALPHABLENDENABLE, D3DRS_CULLMODE, D3DRS_COLORWRITEENABLE,
       _vertex_type_screen, _transfer_vector_vertex_none, _entry_point_default };
struct c_rasterizer_index_buffer {
    enum e_primitive_type { point, list=3, _primitive_type_triangle_strip=5 } kind;
    e_primitive_type get_primitive_type() const { return kind; }
    int get_d3d_buffer() const { return 7; }
};
struct device {
    int indices,mask;
    long start,count;
    D3DPRIMITIVETYPE kind;
    void SetIndices(int id) { indices=id; }
    void DrawPrimitive(D3DPRIMITIVETYPE t,long s,long c) { kind=t;start=s;count=c; }
    void DrawIndexedPrimitive(D3DPRIMITIVETYPE t,long,long,long,long s,long c) { DrawPrimitive(t,s,c); }
    void DrawPrimitiveUP(D3DPRIMITIVETYPE t,unsigned long c,const void*,unsigned long) { DrawPrimitive(t,0,c); }
    void SetRenderState(int id,int value) { if (id==D3DRS_COLORWRITEENABLE) mask=value; }
} capture;
struct c_rasterizer_texture_ref {
    long reference;
    long get_datum_ref() const { return reference; }
};
using rasterizer_sampler_texture_reference_call = void (*)(int,const c_rasterizer_texture_ref &);
struct c_rasterizer_globals {
    c_rasterizer_texture_ref get_default_texture_rasterizer_texture_ref(int n) { return {n}; }
} defaults;
void *tag_get(int,long) { return &defaults; }
struct game { struct { long index; } rasterizer_globals_ref; } globals;
game *global_game_globals=&globals;
struct c_rasterizer {
    enum { _alpha_blend_opaque, _stencil_mode_off, _sampler_filter_mode_point };
    enum e_surface { _surface_none=-1, target=8 };
    using e_z_buffer_mode=int;
    using e_sampler_address_mode=int;
    static inline device *g_device=&capture;
    static inline int g_current_alpha_blend_mode=1, draws=0, sampler=-1;
    static inline bool ready=false;
    static device *get_device() { return g_device; }
    static void draw_primitive(c_rasterizer_index_buffer::e_primitive_type,long,long);
    static void draw_indexed_primitive(const c_rasterizer_index_buffer *,long,long,long,long);
    static void draw_primitive_up(c_rasterizer_index_buffer::e_primitive_type,unsigned long,const void*,unsigned long);
    static bool set_explicit_shaders(int id,int,int,int) { return id==89 && ready; }
    static void set_z_buffer_mode(int) {}
    static void set_stencil_mode(int) {}
    static void set_scissor_rect(int) {}
    static void end_high_quality_blend() {}
    static void set_render_target(int n,e_surface s) { assert(s==(n ? _surface_none : target)); }
    static void set_depth_stencil_surface(e_surface) {}
    static void refresh_tiling_render_targets() {}
    static void set_sampler_texture(int slot,const c_rasterizer_texture_ref &ref) {
        assert(!slot); sampler=ref.reference;
    }
    static void set_sampler_address_mode(int,int,int,int) {}
    static void set_sampler_filter_mode(int,int) {}
    static long get_surface_height(e_surface) { return 90; }
    static long get_surface_width(e_surface) { return 160; }
    static void draw_fullscreen_quad(long h,long w) {
        assert(h==90 && w==160 && sampler==9 && capture.mask==1); ++draws;
    }
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "decisions.inc"
#pragma clang diagnostic pop

int main() {
    // Width rounds up to a multiple of 32. A 64x32 region of four-byte texels
    // occupies two full tiles with no duplicate offsets.
    bool seen[2048]={};
    for (unsigned y=0;y<32;y++) for (unsigned x=0;x<64;x++) {
        auto n=XGAddress2DTiledOffset(x,y,64,4);
        assert(n<2048 && !seen[n]);
        seen[n]=true;
        if (x<33) assert(n==XGAddress2DTiledOffset(x,y,33,4));
    }
    using buffer=c_rasterizer_index_buffer;
    buffer b{buffer::_primitive_type_triangle_strip};
    c_rasterizer::draw_indexed_primitive(&b,0,12,5,9);
    assert(capture.indices==7 && capture.start==5 && capture.count==7 && capture.kind==D3DPT_TRIANGLESTRIP);
    b.kind=buffer::list;
    c_rasterizer::draw_indexed_primitive(&b,0,12,0,9);
    assert(capture.count==3 && capture.kind==D3DPT_TRIANGLELIST);
    c_rasterizer::draw_primitive(buffer::point,2,5);
    assert(!capture.indices && capture.start==2 && capture.count==5);
    c_rasterizer::draw_primitive_up(buffer::list,6,seen,4);
    assert(capture.count==6);
    rasterizer_stipple_initialize();
    assert(!c_rasterizer::draws);
    c_rasterizer::ready=true;
    rasterizer_stipple_initialize();
    assert(c_rasterizer::draws==1 && c_rasterizer::sampler==-1 && capture.mask==15);
    std::puts("Tile offsets, primitive counts and stipple command capture passed");
}
