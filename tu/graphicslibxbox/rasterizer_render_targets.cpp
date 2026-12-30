// graphicslibxbox/rasterizer_render_targets.obj: from the records 0x14c8a8 0x14c918 0x151df0 0x168618 0x16b718 0x16cd20 0x16d238 0x16d278 0x16ef90 0x177748 0x178708 0x178860 0x17f900 0x17fd48 0x2a46e8 0x44fa48 0x450090 0x450168 0x4502d0 0x4504f8 0x450558 0x4505b0
// @flags /TP /O2
// @address 0x5bd7b8 D3DResource_Release
// @address 0x5baf28 D3DSurface_GetDesc
// @address 0x96d80 XGSetTextureHeader
// @address 0x1878e8 D3DDevice_Resolve
// @address 0x5a4760 memset
// @address 0x8e66f8 ?g_color_surfaces@c_rasterizer@@0PAW4e_surface@1@A
#include "rasterizer/xenon/rasterizer_d3d_calls.h"
#include "rasterizer/rasterizer_main_globals.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "rasterizer/rasterizer.h"
// @address 0x15c988 ?get_specialized_surface@c_render_surface_group@@QAAPAVc_render_surface@@W4e_surface@c_rasterizer@@@Z
// @address 0x466ea8 ?release@c_render_surface_group@@QAAJXZ
// @address 0x466f80 ?create_resolve_resources@c_render_surface@@QAAXABUs_surface_description@@@Z
// @address 0x1877c0 ?resolve_surface@c_rasterizer@@SAXW4e_surface@1@JPBTrectangle2d@@JJ@Z
#include "math/real_math.h"
#include <string.h>
#include <math.h>
#include "rasterizer/rasterizer_textures_cache.h"
#include "rasterizer/xenon/rasterizer_texture_description.h"
#include "rasterizer/dx9/rasterizer_dx9_device.h"
#include "rasterizer/xenon/rasterizer_xenon_d3d.h"

extern "C" {
struct D3DDevice;
}
class c_render_surface;
class c_rasterizer_texture_ref;
#include "rasterizer/rasterizer_render_target_types.h"
#include "rasterizer/rasterizer_render_globals_types.h"
#if !defined(_XBOX) || defined(__clang__)
#include "rasterizer/rasterizer_device_globals.h"
#endif
#include "main/screenshot_render_engine.h"
extern "C" {
// @address 0x8e6714 g_antialiasing_mode
int g_antialiasing_mode;
// @address 0x74cd3a g_using_albedo_sampler
bool g_using_albedo_sampler = true;
// @address 0x8545f0 g_rasterizer_surface_groups
c_render_surface_group g_rasterizer_surface_groups[c_rasterizer::k_number_of_surfaces];
}


#include "cseries/xenon_platform_api.h"
#include "cseries/crt_xdk.h"
#include "rasterizer/xenon/rasterizer_render_target_resources.h"
struct D3DSurface;
struct D3DTexture;

enum _D3DFORMAT { _render_target_format_unknown = 0 };
typedef _D3DFORMAT D3DFORMAT;
enum _D3DMULTISAMPLE_TYPE { _render_target_multisample_none = 0 };
typedef _D3DMULTISAMPLE_TYPE D3DMULTISAMPLE_TYPE;
#include "rasterizer/rasterizer_d3d_allocations.h"


extern "C" {

struct D3DBaseTexture;
}


#include "rasterizer/render_surfaces_interface.h"

struct s_resolve_rect {
    long x1;
    long y1;
    long x2;
    long y2;
};
struct s_resolve_point {
    long x;
    long y;
};


#include "rasterizer/xenon/rasterizer_tiling_settings_types.h"
#if !defined(_XBOX) || defined(__clang__)
#include "render/splitscreen_layout_setting.h"
#endif




// @address 0x15c918 ?set_render_target@c_rasterizer@@SAXJW4e_surface@1@@Z
void c_rasterizer::set_render_target(long index, e_surface surface)
{
    g_color_surfaces[index] = surface;
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    D3DSurface *d3d_surface = render_surface->get_d3d_surface();
    long result = c_rasterizer::get_device()->SetRenderTarget(index, d3d_surface);
}

c_render_surface *c_render_surface_group::get_specialized_surface(c_rasterizer::e_surface surface_context)
{
    c_render_surface_group *slot = this;
    int index = 0;
    if (slot->m_group_desc.specialization_flags & _specialization_screen_res)
        index = c_rasterizer::g_screen_resolution;
    if (slot->m_group_desc.specialization_flags & _specialization_tiled_surface) {
        int variant = c_rasterizer::g_tiling_configuration;
        if (!(D3DDevice_GetDeviceState(c_rasterizer::get_device()) & 1) && (variant == c_rasterizer::_tiling_config_1152x640_2xmsaa_2_tiles || variant == c_rasterizer::_tiling_config_1152x640_4xmsaa_4_tiles))
            variant = c_rasterizer::_tiling_config_1152x640_nomsaa;
        switch (g_antialiasing_mode) {
        case 1:
            variant = c_rasterizer::_tiling_config_1152x320_2xmsaa;
            break;
        case 2:
            variant = c_rasterizer::_tiling_config_576x320_4xmsaa;
            break;
        case 3:
            variant = c_rasterizer::_tiling_config_864x320_2xmsaa;
            break;
        }
        index = index * 6 + variant;
    }
    if (slot->m_group_desc.specialization_flags & _specialization_HDRformat) {
        index *= 4;
        switch (surface_context) {
        case c_rasterizer::_surface_accum_HDR:
        case c_rasterizer::_surface_post_HDR:
            if (c_rasterizer::g_HDR_alpha_blend && c_rasterizer::g_HDR_render_mode == c_rasterizer::_render_mode_gamma2)
                index += 3;
            else
                index += c_rasterizer::g_HDR_render_mode;
            break;
        case c_rasterizer::_surface_accum_LDR:
        case c_rasterizer::_surface_post_LDR:
            if (c_rasterizer::g_HDR_alpha_blend && c_rasterizer::g_LDR_render_mode == c_rasterizer::_render_mode_gamma2)
                index += 3;
            else
                index += c_rasterizer::g_LDR_render_mode;
            break;
        }
    }
    if (slot->m_group_desc.specialization_flags & _specialization_splitscreen_res)
        index = index * 4 + g_antialiasing_mode;
    return &slot->surfaces[index];
}

// @address 0x178690 ?set_depth_stencil_surface@c_rasterizer@@SAXW4e_surface@1@@Z
void c_rasterizer::set_depth_stencil_surface(e_surface surface)
{
    g_depth_stencil_surface = surface;
    c_render_surface *depth_surface = 0;
    if (surface != _surface_none)
        depth_surface = c_render_surfaces_interface::get_render_surface(surface);
    long result = 0;
    if (g_color_surfaces[0] != _surface_none && depth_surface) {
        c_render_surface *color_surface = c_render_surfaces_interface::get_render_surface(g_color_surfaces[0]);
        result = Direct3D_CheckDepthStencilMatch(0, 1, 0x28280186,
            color_surface->get_surface_description().m_surface_format,
            depth_surface->get_surface_description().m_surface_format);
    }
    if (depth_surface && depth_surface->get_surface_description().m_surface_format == 0x1a220197)
        c_rasterizer::m_use_floating_point_z_buffer = true;
    else
        c_rasterizer::m_use_floating_point_z_buffer = false;
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    D3DSurface *d3d_surface = render_surface->get_d3d_surface();
    result = c_rasterizer::get_device()->SetDepthStencilSurface(d3d_surface);
}
// @address 0x17b790 ?lock_surface_as_texture@c_rasterizer@@SA_NW4e_surface@1@KPAPADPAJ@Z
bool c_rasterizer::lock_surface_as_texture(e_surface surface, unsigned long flags, char **pixels, long *pitch)
{
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    _D3DLOCKED_RECT locked;
    long result = render_surface->get_d3d_texture()->LockRect(0, &locked, 0, 16);
    if (result == 0) {
        *pixels = (char *)locked.pBits;
        *pitch = locked.Pitch;
    } else {
        *pixels = 0;
        *pitch = 0;
    }
    return result == 0;
}

// @address 0x17cd98 rasterizer_setup_targets_simple
extern "C" void rasterizer_setup_targets_simple(void)
{
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_accum_LDR);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
}

// @address 0x17d2b0 ?get_surface_height@c_rasterizer@@SAJW4e_surface@1@@Z
long c_rasterizer::get_surface_height(e_surface surface)
{
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    return render_surface->get_surface_description().m_texture_width;
}

// @address 0x17d2f0 ?get_surface_width@c_rasterizer@@SAJW4e_surface@1@@Z
long c_rasterizer::get_surface_width(e_surface surface)
{
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    return render_surface->get_surface_description().m_texture_height;
}

// @address 0x17f008 ?get_render_target_alpha_multiplier@c_rasterizer@@SAMJ@Z
float c_rasterizer::get_render_target_alpha_multiplier(long surface_index)
{
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(g_color_surfaces[surface_index]);
    return 1.0f / (float)(1 << render_surface->get_surface_description().surface_exp_bias);
}

extern "C" {
// @address 0x84790c g_rasterizer_resolved_surface_mask
}

void c_rasterizer::resolve_surface(e_surface slot_index, long target, const rectangle2d *bounds, long x, long y)
{
    bool rebound = false;
    c_render_surface *handle = g_rasterizer_surface_groups[slot_index].get_specialized_surface(slot_index);
    if (handle->resolve != handle->surface) {
        D3DDevice_SetRenderTarget_External(c_rasterizer::get_device(), target, handle->resolve);
        rebound = true;
    }
    D3DBaseTexture *destination = (D3DBaseTexture *)&handle->texture;
    long resolve_target = target;
    if (target == 4)
        resolve_target = 20;
    unsigned long flags = (handle->description.m_resolve_exp_bias << 26) | resolve_target;
    s_resolve_rect rect;
    s_resolve_rect *source = 0;
    if (bounds) {
        source = &rect;
        rect.x1 = bounds->x0;
        rect.x2 = bounds->x1;
        rect.y1 = bounds->y0;
        rect.y2 = bounds->y1;
    }
    s_resolve_point point;
    point.x = x;
    point.y = y;
    D3DDevice_Resolve(c_rasterizer::get_device(), flags, source, destination, &point, 0, 0, 0, 1.0f, 0, 0);
    rasterizer_mark_surface_resolved(handle);
    if (rebound)
        D3DDevice_SetRenderTarget_External(c_rasterizer::get_device(), target, handle->surface);
}

// @address 0x188780 rasterizer_mark_surface_resolved
void rasterizer_mark_surface_resolved(c_render_surface *surface)
{
    for (long word = 0; word < 7; word++)
        g_rasterizer_resolved_surface_mask[word] &= ~surface->clear_mask[word];
    g_rasterizer_resolved_surface_mask[surface->index >> 5] |= 1 << (surface->index & 31);
}

// @address 0x1888d8 ?set_using_albedo_sampler@c_rasterizer@@SAX_N@Z
void c_rasterizer::set_using_albedo_sampler(bool using_albedo_sampler)
{
    g_using_albedo_sampler = using_albedo_sampler;
    int sampler_value = !using_albedo_sampler;
    set_pixel_shader_constant_bool(0, 1, &sampler_value);
}

// @address 0x18f978 ?surface_valid@c_rasterizer@@SA_NW4e_surface@1@@Z
bool c_rasterizer::surface_valid(c_rasterizer::e_surface surface)
{
    c_render_surface *handle = c_render_surfaces_interface::get_render_surface(surface);
    long index = handle->index;
    return (g_rasterizer_resolved_surface_mask[index >> 5] & (1 << (index & 31))) != 0;
}

// @address 0x18fdc0 ?set_aliased_surface_as_texture@c_rasterizer@@SAXJW4e_surface@1@@Z
void c_rasterizer::set_aliased_surface_as_texture(long sampler_index, e_surface surface)
{
    x_last_sampler_textures[sampler_index] = -1;
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(surface);
    c_rasterizer::get_device()->SetTexture(sampler_index, render_surface->get_d3d_texture());
}
// @address 0x2b6008 ?init_bloom_accumulate@c_screenshot_render_engine@@CAXK@Z
void c_screenshot_render_engine::init_bloom_accumulate(unsigned long color)
{
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_aux_small);
    c_rasterizer::clear(c_rasterizer::_clear_target, color, 1.0f, 0);
    c_rasterizer::resolve_surface(c_rasterizer::_surface_aux_small, 0, 0, 0, 0);
}

long c_render_surface_group::release()
{
  unsigned int *resource;
  int surface_index;
  c_render_surface *surface;

  surface_index = 0;
  if (0 < m_count_specializations) {
    do {
      // match: 0x466ea8: retain the member-reference boundary for commutative add ordering.
      c_render_surface *const &surface_array = surfaces;
      surface = &surface_array[surface_index];
      resource = (unsigned int *)surface->resource;
      if (resource != 0) {
        if ((*resource & 0x100000) == 0) {
          if (surface->description.m_texture_alias_surface == c_rasterizer::_surface_none) {
            XPhysicalFree((void *)(size_t)(resource[8] & 0xfffff000));
          }
          RtlFreeHeap(GetProcessHeap(),0,resource);
        }
        else {
          D3DResource_Release(resource);
        }
        surface->resource = 0;
      }
      if (surface->resolve != surface->surface) {
        if (surface->resolve != 0) {
          D3DResource_Release(surface->resolve);
        }
        surface->resolve = 0;
      }
      if (surface->surface != 0) {
        D3DResource_Release(surface->surface);
        surface->surface = 0;
      }
      surface_index = surface_index + 1;
    } while (surface_index < m_count_specializations);
  }
  return 0;
}

void c_render_surface::create_resolve_resources(const s_surface_description &description)
{
    c_render_surface *self = this;
    if (self->resource && (self->resource->words[8] & 0xfffff000)) {
        int format = description.m_texture_format;
        if (description.m_surface_srgb)
            format |= 0x7e00;
        XGSetTextureHeader(description.m_texture_width, description.m_texture_height, 1, 1, format,
                      0, 0, 0, 0, &self->texture, 0, 0);
        self->texture.words[8] = (self->texture.words[8] & 0xfff) |
                                (self->resource->words[8] & 0xfffff000);
        self->texture.words[12] = (self->texture.words[12] & 0xfff) |
                                 (self->resource->words[12] & 0xfffff000);
        self->texture.words[7] = (self->texture.words[7] & ~0x300u) |
                                ((self->texture.words[7] & 0xc) << 6);
    } else {
        memset(&self->texture, 0, sizeof(self->texture));
    }
    if (self->surface) {
        int format = description.m_surface_format;
        if (description.m_surface_srgb)
            format |= 0x7e00;
        if (format == 0x1a2201bf) {
            s_surface_parameters parameters;
            parameters.base = description.m_base_EDRAM_tile_offset;
            parameters.flags = 0;
            parameters.hierarchical_z = description.m_base_hierarchical_z_EDRAM_tile_offset;
            int resolve_format = description.m_texture_format == 0x28280136 ?
                                 0x1a2001b6 : 0x1a2201bf;
            c_d3d_resource_allocator::create_render_target(description.surface_width, description.surface_height,
                          (D3DFORMAT)resolve_format, (D3DMULTISAMPLE_TYPE)description.m_multisample_type, 0, 0,
                          &self->resolve, &parameters);
        } else {
            self->resolve = self->surface;
        }
    } else {
        self->resolve = 0;
    }
}
// @address 0x467310 rasterizer_set_depth_stencil_surface_direct
extern "C" void rasterizer_set_depth_stencil_surface_direct(D3DSurface *surface)
{
    s_render_targets_surface_desc desc;
    D3DSurface_GetDesc(surface, &desc);
    c_rasterizer::set_use_floating_point_z_buffer(desc.format == 0x1a220197);
    c_rasterizer::get_device()->SetDepthStencilSurface(surface);
}

// @address 0x467370 rasterizer_set_back_buffer_render_target
extern "C" void rasterizer_set_back_buffer_render_target(long, long)
{
    c_rasterizer::g_color_surfaces[0] = c_rasterizer::_surface_display;
    c_render_surface *render_surface = c_render_surfaces_interface::get_render_surface(c_rasterizer::_surface_display);
    D3DSurface *resolve_surface = render_surface->resolve;
    if (resolve_surface)
        c_rasterizer::get_device()->SetRenderTarget(0, resolve_surface);
}


inline unsigned long c_rasterizer_texture_ref::get_d3d_format()
{
    D3DBaseTexture *texture = get_d3d_texture();
    unsigned long format = 0;
    s_render_targets_surface_desc desc;
    if (texture && get_texture_level_desc(texture, 0, &desc))
        format = desc.format;
    return format;
}

// @address 0x4673c8 ?resolve_entire_surface@c_rasterizer@@SAXVc_rasterizer_texture_ref@@J@Z
void c_rasterizer::resolve_entire_surface(c_rasterizer_texture_ref surface, long source_render_target)
{
    unsigned long flags = source_render_target;
    unsigned long format = surface.get_d3d_format();
    if (format == 0x1a20015a || format == 0x2d22ab9f)
        flags |= 0xec000000;
    D3DDevice_Resolve(c_rasterizer::get_device(), flags, 0, surface.get_d3d_texture(), 0, 0, 0, 0, 1.0f, 0, 0);
}

__forceinline void c_rasterizer::set_pixel_shader_constant_bool(long constant_index, long count, const int *values)
{
    D3DDevice_SetPixelShaderConstantB(c_rasterizer::get_device(), constant_index, values, count);
}

extern "C" {
// @address 0x8e6880 g_rasterizer_surface_count
// @address 0x8e68b8 g_d3d_resource_allocator_device
}

static __forceinline int rasterizer_render_targets_srgb_format(int format)
{
    return g_gputextureformat_to_srgb_gputextureformat_table[format & 63] | (format & ~63) | 0x7e00;
}

static __forceinline long rasterizer_render_targets_create_depth(unsigned int width, unsigned int height, int format,
    int multisample, D3DSurface **surface, const s_surface_parameters *parameters)
{
    *surface = 0;
    long result = 0;
    if (g_d3d_resource_allocator_device) {
        *surface = D3DDevice_CreateSurface(width, height, format, multisample, parameters);
        if (*surface)
            result = 0;
        else
            result = 0x8007000e;
    }
    return result;
}

#if !defined(_XBOX) || defined(__clang__)
extern "C" void port_write_error(const char *text);
#endif

// @address 0x4670e8 ?create@c_render_surface@@QAAJABUs_surface_description@@J@Z
long c_render_surface::create(const s_surface_description &description, long surface_index)
{
    (void)surface_index;
    surface = 0;
    resource = 0;
    resolve = 0;
    index = g_rasterizer_surface_count;
    const s_surface_description *source = &description;
    memcpy(&this->description, source, sizeof(description));
    long result = 0;
    if (description.m_texture_width > 0 && description.m_texture_height > 0) {
        int format = description.m_texture_format;
        unsigned long flags = 0;
        void *data = 0;
        if (description.texture_srgb)
            format = rasterizer_render_targets_srgb_format(format);
        if (description.m_texture_alias_surface) {
            flags = 3;
            c_render_surface *alias = (c_render_surface *)g_rasterizer_surface_groups[description.m_texture_alias_surface].surfaces;
            data = (void *)(size_t)((alias->resource->words[8] & 0xfffff000) + description.m_texture_alias_byte_offset);
        }
        s_texture_header *created = 0;
        result = c_d3d_resource_allocator::create_texture(description.m_texture_width, description.m_texture_height, 1, 1, (D3DFORMAT)format, 0,
                             (D3DTexture **)&created, 0, (unsigned char *)data, flags);
#if !defined(_XBOX) || defined(__clang__)
        // PC: create_texture reports success when its memory could not be allocated (the 360's never failed) and
        // leaves the texture unset: an out-of-memory failure, not a texture to fill in
        if (result >= 0 && created == 0) {
            port_write_error("port: rasterizer: no memory below 4 GB for a render target at this resolution\n");
            result = 0x8007000e; // E_OUTOFMEMORY
        }
#endif
        if (result >= 0) {
            // match: 0x4670e8: restrict on d keeps m_texture_exp_bias in r9 with the exp_adjust destination in r10 across the rlwimi insert
            const s_surface_description *__restrict d = &description; created->exp_adjust = d->m_texture_exp_bias;
            resource = created;
        } else {
            resource = 0;
            return result;
        }
    }
    if ((int)description.surface_width > 0 && (int)description.surface_height > 0) {
        int format = description.m_surface_format;
        if (description.m_surface_srgb)
            format |= 0x7e00;
        s_surface_parameters parameters;
        parameters.base = description.m_base_EDRAM_tile_offset;
        parameters.flags = description.surface_exp_bias;
        parameters.hierarchical_z = description.m_base_hierarchical_z_EDRAM_tile_offset;
        if (description.m_is_depth_stencil) {
            D3DSurface *created;
            long status = rasterizer_render_targets_create_depth(description.surface_width, description.surface_height,
                format, description.m_multisample_type, &created, &parameters);
            result |= status;
            if (status >= 0) {
                surface = created;
            } else {
                surface = 0;
                return result;
            }
        } else {
            D3DSurface *created = 0;
            long status = c_d3d_resource_allocator::create_render_target(description.surface_width, description.surface_height,
                (D3DFORMAT)format, (D3DMULTISAMPLE_TYPE)description.m_multisample_type, 0, 1, &created, &parameters);
            result |= status;
            if (status >= 0)
                surface = created;
            else
                surface = 0;
        }
    }
    create_resolve_resources(description);
    return result;
}

// @address 0x84af70 ?g_surface_buffer@c_render_surface_group@@2PAVc_render_surface@@A
c_render_surface c_render_surface_group::g_surface_buffer[224];


// @rdata 0x82025558..0x820258e8
static const s_rasterizer_tiling_settings k_rasterizer_render_targets_tiling_settings[6] = {
    {0x480, 0x280, 0x480, 0x280, 0x1, 0x0,
        {{0x0, 0x0, 0x480, 0x280}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
    {0x480, 0x280, 0x480, 0x140, 0x2, 0x1,
        {{0x0, 0x0, 0x480, 0x140}, {0x0, 0x140, 0x480, 0x280}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
    {0x480, 0x280, 0x480, 0xa0, 0x4, 0x2,
        {{0x0, 0x0, 0x480, 0xa0}, {0x0, 0xa0, 0x480, 0x140}, {0x0, 0x140, 0x480, 0x1e0}, {0x0, 0x1e0, 0x480, 0x280}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
    {0x480, 0x140, 0x480, 0x140, 0x1, 0x1,
        {{0x0, 0x0, 0x480, 0x140}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
    {0x240, 0x140, 0x240, 0x140, 0x1, 0x2,
        {{0x0, 0x0, 0x240, 0x140}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
    {0x360, 0x140, 0x360, 0x140, 0x1, 0x1,
        {{0x0, 0x0, 0x360, 0x140}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0},
            {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}, {0x0, 0x0, 0x0, 0x0}}},
};
// @rdata-end

#if !defined(_XBOX) || defined(__clang__)
// PC (port/GAME-CHANGES.md, "Custom resolutions"): the tiling settings at the size the game renders at. The table above
// is the 360's, made for its one 1152x640 frame; c_rasterizer::render_globals is that size unless a custom resolution
// gave it another before the device was made (c_rasterizer::initialize_device, which then calls
// rasterizer_render_targets_update_tiling_settings). Each size and tile edge is scaled from 1152x640 to the render size
// and rounded once, so the tiles still meet edge to edge; a tile's size (resolve_width / resolve_height) is then that of
// its largest tile. At 1152x640 this is the retail table exactly.
static s_rasterizer_tiling_settings g_rasterizer_render_targets_scaled_tiling_settings[6];
static bool g_rasterizer_render_targets_tiling_settings_scaled;

static bool g_rasterizer_render_targets_side_by_side;

extern "C" bool rasterizer_render_targets_side_by_side(void)
{
    return g_rasterizer_render_targets_side_by_side;
}

static __forceinline long rasterizer_render_targets_scale_length(long length, long size, long authored)
{
    return (length * size + authored / 2) / authored;
}

extern "C" void rasterizer_render_targets_update_tiling_settings(void)
{
    const long width = c_rasterizer::render_globals.k_render_resolution_x;
    const long height = c_rasterizer::render_globals.k_render_resolution_y;
    for (long configuration = 0; configuration < 6; configuration++)
    {
        const s_rasterizer_tiling_settings *authored = &k_rasterizer_render_targets_tiling_settings[configuration];
        s_rasterizer_tiling_settings *scaled = &g_rasterizer_render_targets_scaled_tiling_settings[configuration];
        *scaled = *authored;
        scaled->k_render_resolution_x = rasterizer_render_targets_scale_length(authored->k_render_resolution_x, width, 1152);
        scaled->k_render_resolution_y = rasterizer_render_targets_scale_length(authored->k_render_resolution_y, height, 640);
        scaled->k_tiling_resolution_x = rasterizer_render_targets_scale_length(authored->k_tiling_resolution_x, width, 1152);
        scaled->k_tiling_resolution_y = rasterizer_render_targets_scale_length(authored->k_tiling_resolution_y, height, 640);
        for (long tile = 0; tile < (long)NUMBEROF(scaled->k_tiling_rectangles); tile++)
        {
            D3DRECT *rect = &scaled->k_tiling_rectangles[tile];
            rect->x1 = rasterizer_render_targets_scale_length(authored->k_tiling_rectangles[tile].x1, width, 1152);
            rect->y1 = rasterizer_render_targets_scale_length(authored->k_tiling_rectangles[tile].y1, height, 640);
            rect->x2 = rasterizer_render_targets_scale_length(authored->k_tiling_rectangles[tile].x2, width, 1152);
            rect->y2 = rasterizer_render_targets_scale_length(authored->k_tiling_rectangles[tile].y2, height, 640);
            if (tile < scaled->k_tile_count)
            {
                if (rect->x2 - rect->x1 > scaled->k_tiling_resolution_x)
                    scaled->k_tiling_resolution_x = rect->x2 - rect->x1;
                if (rect->y2 - rect->y1 > scaled->k_tiling_resolution_y)
                    scaled->k_tiling_resolution_y = rect->y2 - rect->y1;
            }
        }
    }
    // Side-by-side views (render/splitscreen_layout_setting.h): view type 3 is half the width, not multisampled.
    g_rasterizer_render_targets_side_by_side = width != 1152 || height != 640 || splitscreen_side_by_side_wanted();
    if (g_rasterizer_render_targets_side_by_side)
    {
        s_rasterizer_tiling_settings *side_by_side = &g_rasterizer_render_targets_scaled_tiling_settings[c_rasterizer::_tiling_config_864x320_2xmsaa];
        side_by_side->k_render_resolution_x = side_by_side->k_tiling_resolution_x = width / 2;
        side_by_side->k_render_resolution_y = side_by_side->k_tiling_resolution_y = height;
        side_by_side->k_multisample_type = 0;
        side_by_side->k_tiling_rectangles[0].x2 = width / 2;
        side_by_side->k_tiling_rectangles[0].y2 = height;
    }
    g_rasterizer_render_targets_tiling_settings_scaled = true;
}
#endif

const s_rasterizer_tiling_settings *rasterizer_xenon_main_get_tiling_settings(long screen_resolution, long tiling_configuration)
{
#if !defined(_XBOX) || defined(__clang__)
    if (g_rasterizer_render_targets_tiling_settings_scaled)
        return &g_rasterizer_render_targets_scaled_tiling_settings[screen_resolution * 6 + tiling_configuration];
#endif
    return &k_rasterizer_render_targets_tiling_settings[screen_resolution * 6 + tiling_configuration];
}

static __forceinline long rasterizer_render_targets_scaled_size(float scale, float size)
{
    if (!(scale > 1.0f))
        scale = 1.0f;
    return (long)(float)floor(size / scale + 0.5f);
}

#if defined(_XBOX) && !defined(__clang__)
// (retail's c_render_surface_group::create; on PC rasterizer_render_targets_surface_description takes the tiling sizes)
static __forceinline void rasterizer_render_targets_create_tiling_surface_desc(s_surface_description *description, long tiling_configuration)
{
    const s_rasterizer_tiling_settings *tiling_settings = &k_rasterizer_render_targets_tiling_settings[tiling_configuration];
    description->surface_width = tiling_settings->k_tiling_resolution_x;
    description->surface_height = tiling_settings->k_tiling_resolution_y;
    description->m_texture_width = tiling_settings->k_render_resolution_x;
    description->m_texture_height = tiling_settings->k_render_resolution_y;
    description->m_multisample_type = tiling_settings->k_multisample_type;
}
#endif

#if !defined(_XBOX) || defined(__clang__)
// The full-screen view's depth-of-field source (render_player_view.cpp, tron_effect_resolve_and_process_z_camera): the
// size of the 32-pixel aligned depth region it resolves and of the region the scene texture is copied from.
extern "C" void player_view_depth_of_field_source_extents(const rectangle2d *window_bounds, const rectangle2d *title_safe_bounds,
    long *resolve_width, long *resolve_height, long *width, long *height);

// PC (port/GAME-CHANGES.md, "Custom resolutions"): the surfaces g_surface_group_descriptions gives in pixels of
// the 360's 1152x640 frame although they are the screen's, at the size the game renders at (the same sizes at 1152x640):
//   depth_stencil_tron_edram(_8x3)  the scene depth's 4x multisampled views (576x320, 432x320) over the 1x depth buffer's
//            logical target: a 4x pixel is 2x2 samples, so half of 1152x640 (and 3/8 x 1/2) of the render size;
//   depth_camera_depth, _stencil    the depth the scope screens' texture is resolved through (and its A8R8G8B8 header),
//            320x192: the full-screen view's depth-of-field region (half its quarter-screen centre, cropped to 9:5)
//            32-pixel aligned;
//   depth_camera                    that texture, 288x160: the region itself.
// The shadow map and the water ripple surfaces (800x800) are not the screen's.
static __forceinline void rasterizer_render_targets_screen_size(long surface, s_surface_description *description)
{
    const long width = c_rasterizer::render_globals.k_render_resolution_x;
    const long height = c_rasterizer::render_globals.k_render_resolution_y;
    switch (surface)
    {
    case c_rasterizer::_surface_shadow_1:
        description->m_texture_width = description->m_texture_height = description->surface_width = description->surface_height =
            c_rasterizer::render_globals.k_shadow_resolution;
        break;
    case c_rasterizer::_surface_depth_stencil_tron_edram:
    case c_rasterizer::_surface_depth_stencil_tron_edram_8x3:
        description->m_texture_width = rasterizer_render_targets_scale_length(description->m_texture_width, width, 1152);
        description->m_texture_height = rasterizer_render_targets_scale_length(description->m_texture_height, height, 640);
        description->surface_width = rasterizer_render_targets_scale_length(description->surface_width, width, 1152);
        description->surface_height = rasterizer_render_targets_scale_length(description->surface_height, height, 640);
        break;
    case c_rasterizer::_surface_depth_camera_depth:
    case c_rasterizer::_surface_depth_camera_stencil:
    case c_rasterizer::_surface_depth_camera:
    {
        rectangle2d window_bounds;
        window_bounds.x0 = 0;
        window_bounds.y0 = 0;
        window_bounds.x1 = (short)width;
        window_bounds.y1 = (short)height;
        rectangle2d title_safe_bounds;
        c_rasterizer::get_fullscreen_render_title_safe_pixel_bounds(&title_safe_bounds);
        long resolve_width, resolve_height, region_width, region_height;
        player_view_depth_of_field_source_extents(&window_bounds, &title_safe_bounds, &resolve_width, &resolve_height,
            &region_width, &region_height);
        description->m_texture_width = description->surface_width = surface == c_rasterizer::_surface_depth_camera ? region_width : resolve_width;
        description->m_texture_height = description->surface_height = surface == c_rasterizer::_surface_depth_camera ? region_height : resolve_height;
        break;
    }
    }
}

// Describes each surface of a group at the current render resolution without EDRAM/RAM alias packing.
static void rasterizer_render_targets_surface_description(const s_surface_group_description *group_description,
    long surface, long surface_index, s_surface_description *description)
{
    memset(description, 0, sizeof(*description));
    description->m_is_depth_stencil = group_description->m_is_depth_stencil;
    description->m_texture_width = (long)group_description->m_texture_width_param;
    description->m_texture_height = (long)group_description->m_texture_height_param;
    description->m_texture_format = group_description->m_texture_format;
    description->texture_srgb = group_description->texture_srgb;
    description->m_texture_exp_bias = group_description->m_texture_exp_bias;
    description->surface_width = (long)group_description->surface_width_param;
    description->surface_height = (long)group_description->surface_height_param;
    description->m_surface_format = group_description->surface_format;
    description->m_surface_srgb = group_description->m_surface_srgb;
    description->surface_exp_bias = group_description->surface_exp_bias;
    description->m_resolve_exp_bias = group_description->m_resolve_exp_bias;
    description->m_multisample_type = group_description->surface_msaa;
    description->m_texture_alias_surface = (!(group_description->specialization_flags & _specialization_splitscreen_res) && surface_index > 0) ? surface : group_description->m_texture_alias_surface;
    description->m_texture_alias_byte_offset = 0;
    description->m_base_EDRAM_tile_offset = group_description->surface_EDRAM_offset;
    description->m_base_hierarchical_z_EDRAM_tile_offset = group_description->surface_HiZ_offset;
    long index = surface_index;
    long view = 0;
    long tiling_configuration = c_rasterizer::_tiling_config_1152x640_nomsaa;
    long level = 0;
    const long flags = group_description->specialization_flags;
    if (flags & _specialization_splitscreen_res)
    {
        level = surface_index % 4;
        index = surface_index / 4;
    }
    if (flags & _specialization_HDRformat)
    {
        view = surface_index % 4;
        index = surface_index / 4;
    }
    if (flags & _specialization_tiled_surface)
    {
        tiling_configuration = index % 6;
        index = index / 6;
    }
#if !defined(_XBOX) || defined(__clang__)
    float screen_width = (float)c_rasterizer::render_globals.k_render_resolution_x;
    float screen_height = (float)c_rasterizer::render_globals.k_render_resolution_y;
#endif
    if (flags & _specialization_screen_res)
    {
#if !defined(_XBOX) || defined(__clang__)
        if (surface >= c_rasterizer::_surface_aux_small && surface <= c_rasterizer::_surface_aux_mini_8_x_3_half_height && screen_height > 640.0f)
        {
            // PC port (from Summer's halo-3 v0.11.3): the bloom and auto-exposure pyramid (small to mini) stays at the
            // Xbox 360's 640p height (the aspect kept), so bloom spread and the exposure metering match retail at any
            // resolution. The star ones stay at the full W/4 x H/4 for the anti-aliased bloom extraction.
            screen_width = screen_width * (640.0f / screen_height);
            screen_height = 640.0f;
        }
#else
        const float screen_width = (float)c_rasterizer::render_globals.width;
        const float screen_height = (float)c_rasterizer::render_globals.height;
#endif
        description->surface_width = rasterizer_render_targets_scaled_size(group_description->surface_width_param, screen_width);
        description->surface_height = rasterizer_render_targets_scaled_size(group_description->surface_height_param, screen_height);
        description->m_texture_width = rasterizer_render_targets_scaled_size(group_description->m_texture_width_param, screen_width);
        description->m_texture_height = rasterizer_render_targets_scaled_size(group_description->m_texture_height_param, screen_height);
    }
    else
    {
        rasterizer_render_targets_screen_size(surface, description);
    }
#if !defined(_XBOX) || defined(__clang__)
    // Side-by-side views (render/splitscreen_layout_setting.h): view type 3's targets are the full-screen view's, at
    // half the width: the depth's 4x view (6), the bloom pyramid's (29, 33, 37, 41) and the views' own (61, 62), which
    // k_render_surface_group_descriptions gives for a view 3/4 as wide and half as high, and level 3 of the others.
    if (g_rasterizer_render_targets_side_by_side)
    {
        switch (surface)
        {
        case c_rasterizer::_surface_depth_stencil_tron_edram_8x3:
            description->m_texture_width = description->surface_width = c_rasterizer::render_globals.k_render_resolution_x / 4;
            description->m_texture_height = description->surface_height = c_rasterizer::render_globals.k_render_resolution_y / 2;
            break;
        case c_rasterizer::_surface_aux_star_8_x_3_half_height:
        case c_rasterizer::_surface_aux_small_8_x_3_half_height:
        case c_rasterizer::_surface_aux_tiny_8_x_3_half_height:
        case c_rasterizer::_surface_aux_mini_8_x_3_half_height:
        case c_rasterizer::_surface_splitscreen_8_x_3_half_height_0:
        case c_rasterizer::_surface_splitscreen_8_x_3_half_height_1:
            description->surface_width = rasterizer_render_targets_scaled_size(group_description->surface_width_param * 1.5f, screen_width);
            description->surface_height = rasterizer_render_targets_scaled_size(group_description->surface_height_param * 0.5f, screen_height);
            description->m_texture_width = rasterizer_render_targets_scaled_size(group_description->m_texture_width_param * 1.5f, screen_width);
            description->m_texture_height = rasterizer_render_targets_scaled_size(group_description->m_texture_height_param * 0.5f, screen_height);
            break;
        }
    }
    if (g_rasterizer_render_targets_side_by_side && (flags & _specialization_splitscreen_res) && level == c_rasterizer::_res_8_x_3_half_height)
    {
        description->surface_width = (long)description->surface_width / 2;
        description->m_texture_width = description->m_texture_width / 2;
        level = c_rasterizer::_res_default;
    }
#endif
    // _surface_distortion stays half its view's size: player_view_submit_distortions.
    if (surface == c_rasterizer::_surface_depth_stencil_multisample)
    {
        switch (level)
        {
        case 1:
        case 3:
            description->surface_height *= 2;
            description->m_texture_height *= 2;
            break;
        case 2:
            description->surface_width *= 2;
            description->surface_height *= 2;
            description->m_texture_width *= 2;
            description->m_texture_height *= 2;
            break;
        }
    }
    if (flags & _specialization_splitscreen_res)
    {
        switch (level)
        {
        case 1:
            description->surface_height = (long)description->surface_height / 2;
            description->m_texture_height = description->m_texture_height / 2;
            break;
        case 2:
            description->surface_width = (long)description->surface_width / 2;
            description->surface_height = (long)description->surface_height / 2;
            description->m_texture_width = description->m_texture_width / 2;
            description->m_texture_height = description->m_texture_height / 2;
            break;
        case 3:
            description->surface_width = (long)(description->surface_width * 3) / 4;
            description->surface_height = (long)description->surface_height / 2;
            description->m_texture_width = description->m_texture_width * 3 / 4;
            description->m_texture_height = description->m_texture_height / 2;
            break;
        }
    }
    if (flags & _specialization_HDRformat)
    {
        // retail's switch: every view 0x18280186, unbiased, sRGB but view 2
        description->m_surface_format = 0x18280186;
        description->m_texture_format = 0x18280186;
        description->surface_exp_bias = 0;
        description->m_resolve_exp_bias = 0;
        description->m_texture_exp_bias = 0;
        description->m_surface_srgb = view != 2;
        description->texture_srgb = view != 2;
    }
    if (flags & _specialization_tiled_surface)
    {
        const s_rasterizer_tiling_settings *tiling_settings = rasterizer_xenon_main_get_tiling_settings(c_rasterizer::_screen_resolution_1152x640, tiling_configuration);
        description->surface_width = tiling_settings->k_tiling_resolution_x;
        description->surface_height = tiling_settings->k_tiling_resolution_y;
        description->m_texture_width = tiling_settings->k_render_resolution_x;
        description->m_texture_height = tiling_settings->k_render_resolution_y;
        description->m_multisample_type = tiling_settings->k_multisample_type;
        if (!(flags & _specialization_screen_sized_texture))
        {
            description->m_texture_width = description->surface_width;
            description->m_texture_height = description->surface_height;
        }
    }
    if (flags & _specialization_EDRAM_tile_width_aligned)
    {
        if (description->m_multisample_type == 0 || description->m_multisample_type == 1)
            description->surface_width = (description->surface_width + 79) / 80 * 80;
        else if (description->m_multisample_type == 2)
            description->surface_width = (description->surface_width + 39) / 40 * 40;
    }
}
#endif

// @address 0x466860 ?create@c_render_surface_group@@QAAJABUs_surface_group_description@@W4e_surface@c_rasterizer@@PAUD3DSurface@@@Z
long c_render_surface_group::create(const s_surface_group_description &surface_group_description, c_rasterizer::e_surface surface, D3DSurface *d3d_surface)
{
    c_render_surface_group *group = this;
    group->m_count_specializations = 1;
    memcpy(&group->m_group_desc, &surface_group_description, sizeof(group->m_group_desc));
    long group_flags = group->m_group_desc.specialization_flags;
    if (group_flags & _specialization_tiled_surface)
        group->m_count_specializations = 6;
    if (group_flags & _specialization_HDRformat)
        group->m_count_specializations *= 4;
    if (group_flags & _specialization_splitscreen_res)
        group->m_count_specializations *= 4;
    group->surfaces = &c_render_surface_group::g_surface_buffer[g_rasterizer_surface_count];
#if !defined(_XBOX) || defined(__clang__)
    long result = 0;
    for (long surface_index = 0; surface_index < group->m_count_specializations; surface_index++, g_rasterizer_surface_count++)
    {
        s_surface_description description;
        rasterizer_render_targets_surface_description(&group->m_group_desc, surface, surface_index, &description);
        result |= group->surfaces[surface_index].create(description, g_rasterizer_surface_count);
    }
    return result;
#else
    s_surface_description description = { 0 };
    description.m_is_depth_stencil = group->m_group_desc.m_is_depth_stencil;
    description.m_texture_width = (long)group->m_group_desc.m_texture_width_param;
    description.m_texture_height = (long)group->m_group_desc.m_texture_height_param;
    description.m_texture_format = group->m_group_desc.m_texture_format;
    description.texture_srgb = group->m_group_desc.texture_srgb;
    description.m_texture_exp_bias = group->m_group_desc.m_texture_exp_bias;
    description.surface_width = (long)group->m_group_desc.surface_width_param;
    description.surface_height = (long)group->m_group_desc.surface_height_param;
    description.m_surface_format = group->m_group_desc.surface_format;
    description.m_surface_srgb = group->m_group_desc.m_surface_srgb;
    description.surface_exp_bias = group->m_group_desc.surface_exp_bias;
    description.m_resolve_exp_bias = group->m_group_desc.m_resolve_exp_bias;
    description.m_multisample_type = group->m_group_desc.surface_msaa;
    description.m_texture_alias_surface = group->m_group_desc.m_texture_alias_surface;
    description.m_texture_alias_byte_offset = 0;
    description.m_base_EDRAM_tile_offset = group->m_group_desc.surface_EDRAM_offset;
    description.m_base_hierarchical_z_EDRAM_tile_offset = group->m_group_desc.surface_HiZ_offset;
    long result = 0;
    for (long surface_index = 0; surface_index < group->m_count_specializations; surface_index++, g_rasterizer_surface_count++)
    {
        long index = surface_index;
        long view = 0;
        long tiling_configuration = 0;
        long level = 0;
        long flags = group->m_group_desc.specialization_flags;
        if (flags & 32)
        {
            level = surface_index % 4;
            index = surface_index / 4;
        }
        if (flags & 8)
        {
            view = surface_index % 4;
            index = surface_index / 4;
        }
        if (flags & 2)
        {
            tiling_configuration = index % 6;
            index = index / 6;
        }
        if (flags & 1)
        {
            description.surface_width = rasterizer_render_targets_scaled_size(group->m_group_desc.surface_width_param, 1152.0f);
            description.surface_height = rasterizer_render_targets_scaled_size(group->m_group_desc.surface_height_param, 640.0f);
            description.m_texture_width = rasterizer_render_targets_scaled_size(group->m_group_desc.m_texture_width_param, 1152.0f);
            description.m_texture_height = rasterizer_render_targets_scaled_size(group->m_group_desc.m_texture_height_param, 640.0f);
        }
        if (surface == c_rasterizer::_surface_depth_stencil_multisample || surface == c_rasterizer::_surface_distortion)
        {
            switch (level)
            {
            case 1:
            case 3:
                description.surface_height *= 2;
                description.m_texture_height *= 2;
                break;
            case 2:
                description.surface_width *= 2;
                description.surface_height *= 2;
                description.m_texture_width *= 2;
                description.m_texture_height *= 2;
                break;
            }
        }
        flags = group->m_group_desc.specialization_flags;
        if (flags & 32)
        {
            switch (level)
            {
            case 1:
                description.surface_height = (long)description.surface_height / 2;
                description.m_texture_height = description.m_texture_height / 2;
                break;
            case 2:
                description.surface_width = (long)description.surface_width / 2;
                description.surface_height = (long)description.surface_height / 2;
                description.m_texture_width = description.m_texture_width / 2;
                description.m_texture_height = description.m_texture_height / 2;
                break;
            case 3:
                description.surface_width = (long)(description.surface_width * 3) / 4;
                description.surface_height = (long)description.surface_height / 2;
                description.m_texture_width = description.m_texture_width * 3 / 4;
                description.m_texture_height = description.m_texture_height / 2;
                break;
            }
        }
        if (flags & 8)
        {
            switch (view)
            {
            case 0:
            case 1:
                description.m_surface_format = 0x18280186;
                description.m_texture_format = 0x18280186;
                description.surface_exp_bias = 0;
                description.m_resolve_exp_bias = 0;
                description.m_texture_exp_bias = 0;
                description.m_surface_srgb = 1;
                description.texture_srgb = 1;
                break;
            case 2:
                description.m_surface_format = 0x18280186;
                description.m_texture_format = 0x18280186;
                description.surface_exp_bias = 0;
                description.m_resolve_exp_bias = 0;
                description.m_texture_exp_bias = 0;
                description.m_surface_srgb = 0;
                description.texture_srgb = 0;
                break;
            case 3:
                description.m_surface_format = 0x18280186;
                description.m_texture_format = 0x18280186;
                description.surface_exp_bias = 0;
                description.m_resolve_exp_bias = 0;
                description.m_texture_exp_bias = 0;
                description.m_surface_srgb = 1;
                description.texture_srgb = 1;
                break;
            }
        }
        if (flags & 2)
        {
            rasterizer_render_targets_create_tiling_surface_desc(&description, tiling_configuration);
            if (!(flags & 4))
            {
                description.m_texture_width = description.surface_width;
                description.m_texture_height = description.surface_height;
            }
        }
        if (flags & 16)
        {
            switch (description.m_multisample_type)
            {
            case 0:
                description.surface_width = (description.surface_width + 79) / 80 * 80;
                break;
            case 1:
                description.surface_width = (description.surface_width + 79) / 80 * 80;
                break;
            case 2:
                description.surface_width = (description.surface_width + 39) / 40 * 40;
                break;
            }
        }
        if (flags & 64)
        {
            s_render_surface_texture_desc texture_desc;
            c_render_surface *alias = (c_render_surface *)g_rasterizer_surface_groups[description.m_texture_alias_surface].surfaces;
            XGGetTextureDesc(alias->resource, 0, &texture_desc);
            unsigned int original_size = 0;
            XGSetTextureHeader(texture_desc.width, texture_desc.height, 1, 0, texture_desc.format, 0, 0, 0, 0, 0, &original_size, 0);
            unsigned int current_size = 0;
            XGSetTextureHeader(description.m_texture_width, description.m_texture_height, 1, 0, description.m_texture_format, 0, 0, 0, 0, 0, &current_size, 0);
            description.m_texture_alias_byte_offset = original_size - current_size;
        }
        if (surface_index > 0)
        {
            description.m_texture_alias_surface = surface;
            description.m_texture_alias_byte_offset = 0;
        }
        result |= group->surfaces[surface_index].create(description, g_rasterizer_surface_count);
    }
    return result;
#endif
}

extern "C" {
// @tu0-address 0x8c4688 c_rasterizer::g_tiling_viewport_offset
real_vector2d c_rasterizer::g_tiling_viewport_offset;
// @address 0x161f60 D3DDevice_SetViewportF
}
// @address 0x161e60 ?set_viewport@c_rasterizer@@SAXABTrectangle2d@@MM@Z
void c_rasterizer::set_viewport(union rectangle2d const &viewport_bounds, float minz, float maxz)
{
    long vp[10];
    short sx1 = viewport_bounds.x1;
    long *cursor = &vp[1];
    short sx0 = viewport_bounds.x0;
    short sy1 = viewport_bounds.y1;
    short sy0 = viewport_bounds.y0;
    int x0 = sx0;
    int y0 = sy0;
    int w = sx1 - x0;
    int h = sy1 - y0;
    int n = 6;
    do
    {
        *cursor = 0;
        ++cursor;
    } while (--n > 0);
    float *fvp = (float *)vp;
    fvp[4] = 0.0f;
    fvp[5] = 1.0f;
    fvp[2] = (float)(unsigned int)w;
    fvp[3] = (float)(unsigned int)h;
    fvp[0] = (float)(unsigned int)x0 + c_rasterizer::g_tiling_viewport_offset.i;
    fvp[1] = (float)(unsigned int)y0 + c_rasterizer::g_tiling_viewport_offset.j;
    D3DDevice_SetViewportF(c_rasterizer::get_device(), vp);
}
