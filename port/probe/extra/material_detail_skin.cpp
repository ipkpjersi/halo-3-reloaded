// Material Detail (port/sdk/d3d/material_detail.h) deepens the bump maps of every surface, which made faces look wet and
// deeply creased. The renderer cannot tell what a texture is for, so find the bump maps of flesh here: the textures of
// the materials made with the game's own "organism" shading, which people's faces, hands and hair have, and some aliens
// and the Flood. A texture that another kind of material shares, such as the pores of human skin, counts too.
#include <string.h>

#include "cache/cache_files.h"
#include "platform/renderer.h"
#include "render_methods/render_method.h"
#include "tag_files/tag_groups.h"

#if defined(HALO3_64BIT)

extern "C" unsigned int __cdecl port_config_material_detail(void);

namespace {

// shaders\shader's options: the fifth is the material model
const short k_material_model_category = 4;
const long k_material_model_organism = 6;

unsigned long g_flesh_bitmaps[0x10000 / 32]; // by absolute tag index, for the map that is loaded

} // namespace

// A map's tags are ready to use. This cannot wait for the first texture: while a map loads, its header is already the
// new one, but the tags are still those of the map before.
void port_material_detail_map_loaded()
{
    memset(g_flesh_bitmaps, 0, sizeof(g_flesh_bitmaps));
    tag_iterator iterator = {};
    iterator.key_group_tag = 'rmsh';
    for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
    {
        const c_render_method *material = c_render_method::get(tag_index);
        if (!material || material->get_selected_option(k_material_model_category) != k_material_model_organism ||
            material->m_postprocess_definition.count <= 0)
            continue;
        const s_tag_block &textures = material->get_postprocess_definition()->m_textures;
        for (long index = 0; index < textures.count; index++)
        {
            const long bitmap = ((const s_render_method_postprocess_texture *)textures.address)[index].bitmap_reference.index;
            if (bitmap != NONE)
                g_flesh_bitmaps[(bitmap & 0xffff) >> 5] |= 1ul << (bitmap & 31);
        }
    }
}

// The hardware texture of a bitmap tag was looked up, which comes before the renderer converts it.
void port_material_detail_texture_found(long bitmap_tag_index, const void *texture)
{
    static const bool enabled = port_config_material_detail() != 0; // the setting needs a restart
    if (enabled)
        port_renderer_texture_keep_relief(texture,
            (g_flesh_bitmaps[(bitmap_tag_index & 0xffff) >> 5] >> (bitmap_tag_index & 31)) & 1);
}

#endif
