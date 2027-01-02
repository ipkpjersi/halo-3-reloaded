// interfacelibxbox/c_gui_bitmap_widget.obj: from the records 0x4e49e0 0x4e6438 0x4e64e8 0x4e6578 0x4e6580 0x4e6760 0x4e6908 0x4e6988 0x4e6cc0 0x4e6d20 0x4e6e08 0x4e6ed0 0x4e6f98 0x4e70c0
// @compiler xdk6130
// @flags /TP /O2 /Oc
#include "render/render_texture_camera_globals.h"
#include "math/real_math_types.h"
#include "bitmaps/bitmap_access.h"
#include "interface/gui_widget_hierarchy.h"
#include "math/real_math.h"
#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "shell/shell.h"
#include "game/player_types.h"
#include "interface/gui_widget_types.h"
#include "interface/core_widget_definition.h"
#include "interface/gui_data.h"
#include "interface/user_interface.h"
#include "bitmaps/bitmap_group.h"
#include "interface/interface_constants.h"
#include "objects/emblems.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9_dynamic_geometry.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/bitmap_widget_definition.h"
#include "interface/gui_custom_bitmap_storage.h"
#include "rasterizer/rasterizer_textures_cache.h"
#include "interface/c_gui_widget.h"
#include "bitmaps/bitmap_data.h"
#include "rasterizer/rasterizer_vertex_screen_types.h"
#include "bitmaps/bitmap_group_definitions.h"
#include "rasterizer/rasterizer_render_target_types.h"
#include "interface/controller_inline.h"
#include "interface/c_player_profile.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_geometry_types.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_calls.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_render_globals_types.h"
#include "render/screen_postprocess.h"
#include "rasterizer/rasterizer_dynamic_render_targets.h"
#include "interface/gui_custom_bitmap_storage_item.h"
#include "interface/gui_widget.h"
#include "interface/c_gui_list_widget.h"
#include "interface/c_gui_screen_widget.h"
#include "cseries/crt_xdk.h"
#include "memory/data_types.h"
#include "memory/static_arrays.h"
#include <math.h>
#include "interface/user_interface_shared_globals.h"
#include "rasterizer/rasterizer_dynamic_render_target_types.h"
#include "memory/data_typed_access.h"
#include "math/color_math.h"
#include "tag_files/string_ids.h"
#if !defined(_XBOX) || defined(__clang__)
#include "port_cui_canvas.h"
#include "game/extended_player_colors.h"
#include "game/players.h"
#include "game/game_globals.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "interface/main_menu_scene.h"

static const unsigned long k_extended_palette = 0x4000;
static const unsigned long k_inactive_palette = 0x2000;
static const unsigned long k_mythic_channel = 0x1000;
#endif
#include "interface/c_gui_list_item_widget.h"
#include "interface/list_widget_definition.h"
// @address 0x83f590 g_rasterizer_last_rectangles
// @address 0x8545f0 g_rasterizer_surface_groups

static __forceinline real_vector2d c_gui_bitmap_widget_authoring_to_target_dimensions_scaling()
{
    calculate_authoring_to_target_dimensions_scaling();
    return g_interface_authoring_to_target_dimensions_scaling;
}

// @address 0x4fe5f0 c_gui_bitmap_widget_clip_points_to_bounds
extern "C" void c_gui_bitmap_widget_clip_points_to_bounds(real_point2d *points, const real_rectangle2d *bounds)
{
    if (points[0].x < bounds->x0)
        points[0].x = bounds->x0;
    else if (points[0].x > bounds->x1)
        points[0].x = bounds->x1;
    if (points[0].y < bounds->y0)
        points[0].y = bounds->y0;
    else if (points[0].y > bounds->y1)
        points[0].y = bounds->y1;
    if (points[1].x < bounds->x0)
        points[1].x = bounds->x0;
    else if (points[1].x > bounds->x1)
        points[1].x = bounds->x1;
    if (points[1].y < bounds->y0)
        points[1].y = bounds->y0;
    else if (points[1].y > bounds->y1)
        points[1].y = bounds->y1;
    if (points[2].x < bounds->x0)
        points[2].x = bounds->x0;
    else if (points[2].x > bounds->x1)
        points[2].x = bounds->x1;
    if (points[2].y < bounds->y0)
        points[2].y = bounds->y0;
    else if (points[2].y > bounds->y1)
        points[2].y = bounds->y1;
    if (points[3].x < bounds->x0)
        points[3].x = bounds->x0;
    else if (points[3].x > bounds->x1)
        points[3].x = bounds->x1;
    if (points[3].y < bounds->y0)
        points[3].y = bounds->y0;
    else if (points[3].y > bounds->y1)
        points[3].y = bounds->y1;
}

// @address 0x5000a8 ??0c_gui_bitmap_widget@@QAA@XZ
c_gui_bitmap_widget::c_gui_bitmap_widget() :
    c_gui_widget(_gui_bitmap), m_override_sprite_bitmap_index(-1), m_override_sprite_frame(-1), m_override_sprite_sequence(-1), m_definition()
{
}

// @address 0x500158 ?initialize@c_gui_bitmap_widget@@UAAXPBUs_bitmap_widget_block@@@Z
void c_gui_bitmap_widget::initialize(const struct s_bitmap_widget_block *template_and_override_block)
{
    if (template_and_override_block != 0)
    {
        const s_bitmap_widget_block *block = template_and_override_block;
        real_rectangle2d parent_bounds;
        m_parent.get_value()->get_authored_bounds(&parent_bounds);
        s_runtime_bitmap_widget_definition *definition = &m_definition;
        bool replace = false;
        if (block->widget_template_reference.index != -1)
        {
            add_definition_fields((const s_bitmap_widget_definition *)tag_get('bmp3', block->widget_template_reference.index),
                definition, &parent_bounds, replace);
            replace = true;
        }
        add_definition_fields(&block->override_definition, definition, &parent_bounds, replace);
        m_name = m_definition.widget_identifier;
    }
    c_gui_widget::initialize();
}

// @address 0x5001e8 ?get_core_definition@c_gui_bitmap_widget@@UAAPAUs_runtime_core_widget_definition@@XZ
s_runtime_core_widget_definition *c_gui_bitmap_widget::get_core_definition()
{
    return &m_definition;
}

// @address 0x5001f0 ?get_current_bounds@c_gui_bitmap_widget@@UAAPATreal_rectangle2d@@PAT2@@Z
real_rectangle2d *c_gui_bitmap_widget::get_current_bounds(real_rectangle2d *unanimated_bounds)
{
    c_gui_widget::get_current_bounds(unanimated_bounds);
    if (!(get_core_definition()->flags & FLAG(s_list_widget_definition::_submenu_list_bit)))
    {
        const bitmap_data *bitmap = get_current_bitmap();
        if (bitmap != 0)
        {
            float width_scale = 1.0f;
            float height_scale = 1.0f;
            real_vector2d dimensions_scale = c_gui_bitmap_widget_authoring_to_target_dimensions_scaling();
            real_vector2d aspect_scale = interface_get_authoring_aspect_conversion_scaling(interface_get_closest_authored_ui_aspect_ratio());
            if (m_definition.bitmap_reference_index != -1 &&
                (unsigned short)m_animated_state.bitmap_sprite_sequence != 0xffff &&
                (unsigned short)m_animated_state.bitmap_sprite_frame != 0xffff)
            {
                const bitmap_group *group = (const bitmap_group *)tag_get('bitm', m_definition.bitmap_reference_index);
                if (group != 0 && group->sequences.count > 0)
                {
                    real_rectangle2d *sprite_bounds = bitmap_group_get_bounding_rect_from_sequence(m_definition.bitmap_reference_index,
                        m_animated_state.bitmap_sprite_sequence, m_animated_state.bitmap_sprite_frame);
                    if (sprite_bounds != 0)
                    {
                        width_scale = sprite_bounds->x1 - sprite_bounds->x0;
                        height_scale = sprite_bounds->y1 - sprite_bounds->y0;
                        unanimated_bounds->x0 = unanimated_bounds->x0 - group->sprite_spacing * aspect_scale.i * dimensions_scale.i * 0.5f;
                        unanimated_bounds->y0 = unanimated_bounds->y0 - group->sprite_spacing * aspect_scale.j * dimensions_scale.j * 0.5f;
                    }
                }
            }
            unanimated_bounds->x1 = bitmap->width * aspect_scale.i * dimensions_scale.i * width_scale + unanimated_bounds->x0;
            unanimated_bounds->y1 = bitmap->height * aspect_scale.j * dimensions_scale.j * height_scale + unanimated_bounds->y0;
        }
    }
    return unanimated_bounds;
}

// @address 0x5003d0 ?update_render_state@c_gui_bitmap_widget@@UAAXK@Z
void c_gui_bitmap_widget::update_render_state(unsigned long current_milliseconds)
{
    this->c_gui_widget::update_render_state(current_milliseconds);
    unsigned int flags = get_core_definition()->flags;
    bool bitmap_from_data = (flags >> s_bitmap_widget_definition::_attach_sprite_frame_to_exported_integer_bit) & 1;
    bool sequence_from_data = (flags >> s_bitmap_widget_definition::_attach_sprite_sequence_to_exported_integer_bit) & 1;
    if (m_override_sprite_sequence != -1)
        m_animated_state.bitmap_sprite_sequence = (short)m_override_sprite_sequence;
    if (m_override_sprite_frame != -1)
    {
        m_animated_state.bitmap_sprite_frame = (short)m_override_sprite_frame;
    }
    else if (bitmap_from_data || sequence_from_data)
    {
        c_gui_data *data = 0;
        long element_handle = -1;
        c_gui_screen_widget *screen = this->get_parent_screen();
        long data_name = m_definition.value_identifier;
        if (screen && m_definition.value_override_list != _string_id_empty_string && m_definition.value_override_list != -1)
        {
            c_gui_widget *list = 0;
            if (m_definition.value_override_list == _string_id_gui__focused_list)
            {
                if (!screen->m_suppress_focus && screen->m_current_focused_widget)
                    list = gui_widget_get_parent_list(screen->m_current_focused_widget);
            }
            else
            {
                list = ((c_gui_widget *)screen)->get_child_widget(_gui_list, m_definition.value_override_list);
            }
            if (list)
            {
                data = ((c_gui_list_widget *)list)->get_data();
                element_handle = ((c_gui_list_widget *)list)->get_focused_element_handle();
            }
        }
        else
        {
            data = gui_widget_get_parent_list(this)
                ? static_cast<c_gui_list_widget *>(gui_widget_get_parent_list(this))->get_data()
                : 0;
            element_handle = get_element_handle();
        }
        long value;
        if (data && element_handle != -1 &&
            data->get_integer_value(element_handle, data_name, &value))
        {
            if (bitmap_from_data)
                m_animated_state.bitmap_sprite_frame = (short)value;
            else if (sequence_from_data)
                m_animated_state.bitmap_sprite_sequence = (short)value;
        }
        else
        {
            m_animated_state.bitmap_sprite_sequence = -1;
            m_animated_state.bitmap_sprite_frame = -1;
        }
    }
}

void c_gui_bitmap_widget::set_animated_state_baseline(s_animation_transform *transform)
{
    c_gui_widget::set_animated_state_baseline(transform);
    transform->bitmap_sprite_sequence = m_definition.initial_sprite_sequence;
    transform->bitmap_sprite_frame = m_definition.initial_sprite_frame;
}

// @address 0x500b28 ?get_ambient_state@c_gui_bitmap_widget@@MAA?AW4e_animation_state@@XZ
e_animation_state c_gui_bitmap_widget::get_ambient_state()
{
    int ambient_state = -1;
    c_gui_widget *parent_list = gui_widget_get_parent_list(this);
    if (parent_list != 0)
    {
        const c_gui_list_widget *list = (const c_gui_list_widget *)parent_list;
        if (this == list->m_more_items_preceeding_bitmap && parent_list->get_enabled())
            ambient_state = (((c_gui_list_widget *)parent_list)->list_has_more_elements_preceeding() == 0) + 18;
        else if (this == list->m_more_items_following_bitmap && parent_list->get_enabled())
            ambient_state = (((c_gui_list_widget *)parent_list)->list_has_more_elements_following() == 0) + 18;
    }
    if (ambient_state == -1)
        ambient_state = c_gui_widget::get_ambient_state();
    return (e_animation_state)ambient_state;
}

// @address 0x4ff9c8 ?within_focus_chain@c_gui_bitmap_widget@@UAA_NXZ
bool c_gui_bitmap_widget::within_focus_chain()
{
    c_gui_widget *list_item = gui_widget_get_parent_list_item(this);
    if (list_item != 0)
        return list_item->within_focus_chain();
    return c_gui_widget::within_focus_chain();
}

// @address 0x500978 ?add_definition_fields@c_gui_bitmap_widget@@SAXPBUs_bitmap_widget_definition@@PAUs_runtime_bitmap_widget_definition@@PATreal_rectangle2d@@_N@Z
void c_gui_bitmap_widget::add_definition_fields(const s_bitmap_widget_definition *source_definition,
    s_runtime_bitmap_widget_definition *dest_definition, real_rectangle2d *positioning_bounds, bool was_templated)
{
    c_gui_widget::add_definition_fields(_gui_bitmap, &source_definition->core, dest_definition, positioning_bounds, was_templated);
    if (source_definition->bitmap_reference.index != -1 && source_definition->bitmap_reference.index != 0)
        dest_definition->bitmap_reference_index = source_definition->bitmap_reference.index;
    if (source_definition->explicit_shader_reference.index != -1 && source_definition->explicit_shader_reference.index != 0)
        dest_definition->explicit_shader_reference_index = source_definition->explicit_shader_reference.index;
    short blend_method = (short)source_definition->render_blend_mode;
    if (blend_method >= 0 && blend_method < c_rasterizer::k_number_of_alpha_blend_modes && blend_method != c_rasterizer::_alpha_blend_opaque)
        dest_definition->render_blend_mode = blend_method;
    if ((short)source_definition->initial_sprite_sequence > 0)
        dest_definition->initial_sprite_sequence = source_definition->initial_sprite_sequence;
    if ((short)source_definition->initial_sprite_frame > 0)
        dest_definition->initial_sprite_frame = source_definition->initial_sprite_frame;
    if (source_definition->value_identifier > 0)
        dest_definition->value_identifier = source_definition->value_identifier;
    if (source_definition->value_override_list > 0)
        dest_definition->value_override_list = source_definition->value_override_list;
}

const bitmap_data *c_gui_bitmap_widget::get_current_bitmap() const
{
    const bitmap_data *bitmap = 0;
    long bitmap_index = m_definition.bitmap_reference_index;
    if (m_override_sprite_bitmap_index != -1)
        bitmap_index = m_override_sprite_bitmap_index;
    if (bitmap_index != -1)
    {
        long sequence_index = get_animated_state()->bitmap_sprite_sequence;
        long frame_index = get_animated_state()->bitmap_sprite_frame;
        const bitmap_group *group = (const bitmap_group *)tag_get('bitm', m_definition.bitmap_reference_index);
        if (group)
        {
            if (sequence_index >= 0 &&
                sequence_index < group->sequences.count)
            {
                if (frame_index >= 0 &&
                    frame_index <
                        ((const bitmap_group_sequence *)group->sequences.address)[sequence_index].sprites.count)
                    bitmap = bitmap_group_get_bitmap_from_sequence(m_definition.bitmap_reference_index,
                        sequence_index, frame_index);
            }
            else if (frame_index >= 0 &&
                     frame_index < group->bitmaps.count)
            {
                bitmap = (const bitmap_data *)tag_block_get_element_with_size(&group->bitmaps, frame_index, sizeof(bitmap_data));
            }
        }
    }
    return bitmap;
}

// @address 0x500bf0 ?get_bitmap_and_hardware_format@@YAPAUbitmap_data@@JJJPAVc_rasterizer_texture_ref@@@Z
struct bitmap_data * get_bitmap_and_hardware_format(long bitmap_reference_index, long bitmap_sprite_sequence, long bitmap_sprite_frame, class c_rasterizer_texture_ref * bitmap_hardware_format)
{
    bitmap_data *bitmap = 0;
    if (bitmap_reference_index != -1)
    {
        const bitmap_group *group = (const bitmap_group *)tag_get('bitm', bitmap_reference_index);
        if (group)
        {
            const bitmap_data *hardware_bitmap;
            if (group->sequences.count > 0)
            {
                if (bitmap_sprite_sequence >= 0 && bitmap_sprite_sequence < group->sequences.count && bitmap_sprite_frame >= 0 &&
                    bitmap_sprite_frame < ((const bitmap_group_sequence *)group->sequences.address)[bitmap_sprite_sequence].sprites.count)
                {
                    long bitmap_index = bitmap_group_get_bitmap_index_from_sequence(bitmap_reference_index, (short)bitmap_sprite_sequence, (short)bitmap_sprite_frame);
                    if (::bitmap_group_get_xenon_hardware_format(bitmap_reference_index, bitmap_index, bitmap_hardware_format,
                            &hardware_bitmap, (__int64 *)(0)))
                        bitmap = bitmap_group_get_bitmap_from_sequence(bitmap_reference_index, (short)bitmap_sprite_sequence, (short)bitmap_sprite_frame);
                }
            }
            else if (bitmap_sprite_frame >= 0 && bitmap_sprite_frame < group->bitmaps.count)
            {
                if (::bitmap_group_get_xenon_hardware_format(bitmap_reference_index, bitmap_sprite_frame, bitmap_hardware_format,
                        &hardware_bitmap, (__int64 *)(0)))
                    bitmap = ((bitmap_data *)group->bitmaps.address) + bitmap_sprite_frame;
            }
        }
    }
    return bitmap;
}


// @address 0x5005f8 ?assemble_render_data@c_gui_bitmap_widget@@UAAXPAUs_gui_widget_render_data@@PBTrectangle2d@@W4e_controller_index@@_N33@Z
void c_gui_bitmap_widget::assemble_render_data(s_gui_widget_render_data *render_data, const rectangle2d *window_bounds,
    e_controller_index local_controller_index, bool apply_translation, bool apply_scale, bool apply_rotation)
{
    c_gui_widget::assemble_render_data(render_data, window_bounds, local_controller_index, apply_translation, apply_scale, apply_rotation);
    s_gui_bitmap_widget_render_data *bitmap_render_data = static_cast<s_gui_bitmap_widget_render_data *>(render_data);
    s_player_appearance appearance;
    unsigned long definition_flags = m_definition.flags;
    bool scaled = (definition_flags >> s_bitmap_widget_definition::_render_as_screen_blur_bit) & 1;
    bool player_emblem = (definition_flags >> s_bitmap_widget_definition::_render_as_player_emblem_bit) & 1;
    if (scaled)
        bitmap_render_data->flags |= FLAG(s_gui_widget_render_data::_render_blurred_back_buffer_bit);
    else
        bitmap_render_data->flags &= ~FLAG(s_gui_widget_render_data::_render_blurred_back_buffer_bit);
    // TU2 (12070): two runtime-only definition flags, set by c_gui_roster_list_widget::update on matchmaking
    // rows (0x400 on the rank icons, 0x800 on the player bitmaps 0x103c6/0x103c7), passed on as render
    // flags 0x40/0x80; render_bitmap draws them with explicit shader -2/-3.
    bool alternate_shader_0 = (definition_flags >> s_bitmap_widget_definition::_render_as_au2_playlist_rating) & 1;
    bool alternate_shader_1 = (definition_flags >> s_bitmap_widget_definition::_render_as_au2_rank_tray) & 1;
    if (player_emblem)
        bitmap_render_data->flags |= FLAG(s_gui_widget_render_data::_render_as_player_emblem_bit);
    else
        bitmap_render_data->flags &= ~FLAG(s_gui_widget_render_data::_render_as_player_emblem_bit);
    if (alternate_shader_0)
        bitmap_render_data->flags |= FLAG(s_gui_widget_render_data::_render_as_au2_playlist_rating);
    else
        bitmap_render_data->flags &= ~FLAG(s_gui_widget_render_data::_render_as_au2_playlist_rating);
    if (alternate_shader_1)
        bitmap_render_data->flags |= FLAG(s_gui_widget_render_data::_render_as_au2_rank_tray);
    else
        bitmap_render_data->flags &= ~FLAG(s_gui_widget_render_data::_render_as_au2_rank_tray);
    long bitmap_definition_index = m_override_sprite_bitmap_index;
    if (bitmap_definition_index == -1)
        bitmap_definition_index = m_definition.bitmap_reference_index;
    bitmap_render_data->bitmap_definition_index = bitmap_definition_index;
    if (!scaled)
    {
        if (player_emblem)
        {
            bool found = get_parent_screen()->try_and_get_render_data_emblem_info(this, &bitmap_render_data->emblem);
            if (!found)
            {
                long element_handle = get_element_handle();
                if (element_handle != -1)
                {
                    c_gui_widget *list = gui_widget_get_parent_list(this);
                    if (list)
                    {
                        c_gui_data *data = (c_gui_data *)((c_gui_list_widget *)list)->get_data();
                        if (data && data->get_player_appearance(element_handle, &appearance))
                        {
                            found = true;
                            bitmap_render_data->emblem = appearance.emblem_info;
                        }
                    }
                }
            }
            if (!found)
            {
                if (bitmap_render_data->local_controller_index >= _controller0 && bitmap_render_data->local_controller_index < k_number_of_controllers)
                {
                    found = true;
                    bitmap_render_data->emblem = controller_get(bitmap_render_data->local_controller_index)->get_player_profile_interface()->get_emblem_info();
                }
            }
            if (found)
                bitmap_render_data->flags |= FLAG(s_gui_widget_render_data::_emblem_info_valid_bit);
            else
                bitmap_render_data->flags &= ~FLAG(s_gui_widget_render_data::_emblem_info_valid_bit);
        }
        else
        {
            bitmap_render_data->source.sequence_index = m_animated_state.bitmap_sprite_sequence;
            bitmap_render_data->source.frame_index = m_animated_state.bitmap_sprite_frame;
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    // The retail palette is one image. Compress it and its focus ring to the new row pitch.
    // The inactive palette is an unnamed bitmap at depth 10 on the Colors screen.
    bool inactive = m_name == _string_id_empty_string && m_definition.render_depth_bias == 10 && get_parent_screen() &&
        get_parent_screen()->get_name() == _string_id_gui__start_menu_settings_appearance_colors;
    bool palette = m_name == 0x2606 || inactive;
    bool ring = get_parent() && get_parent()->get_type() == _gui_list_item &&
        get_parent()->get_name() == _string_id_gui__color_swatch_focus;
    if ((palette || ring) && port_config_extended_colors()) {
        if (palette)
            bitmap_render_data->flags |= k_extended_palette;
        if (inactive)
            bitmap_render_data->flags |= k_inactive_palette;
        const float ratio = (float)k_extended_swatch_pitch / k_retail_swatch_pitch;
        real_point2d *points = bitmap_render_data->vertex;
        for (int i = 0; i < 4; i += 2)
            points[i + 1].y = points[i].y + (points[i + 1].y - points[i].y) * ratio;
    }
    if (!scaled && mythic_menu_is_channel(this))
        bitmap_render_data->flags |= k_mythic_channel;
    else
        bitmap_render_data->flags &= ~k_mythic_channel;
    bool is_network_mode_live_logo = false;
    if (m_animated_state.bitmap_sprite_sequence == 0 && m_animated_state.bitmap_sprite_frame == 0 &&
        bitmap_definition_index != -1 && !scaled && !player_emblem)
    {
        for (c_gui_widget *w = this; w != 0; w = w->m_parent.get_value())
        {
            if (w->m_name == _string_id_gui__network_mode || w->m_name == _string_id_gui__advertisement_mode_image)
            {
                is_network_mode_live_logo = true;
                break;
            }
        }
    }
    if (is_network_mode_live_logo)
        bitmap_render_data->flags |= 0x8000;
    else
        bitmap_render_data->flags &= ~0x8000;
#endif
    {
        real_argb_color tint;
        const real_argb_color *cumulative_tint = get_cumulative_color_tint(&tint);
        bitmap_render_data->argb_tint = real_a_rgb_color_to_pixel32(cumulative_tint->alpha, &cumulative_tint->rgb);
    }
    bitmap_render_data->texture_uv_offset = m_animated_state.texture_uv;
    bitmap_render_data->frame_buffer_blend_function = PIN(m_definition.render_blend_mode, 0, 12);
    bitmap_render_data->explicit_shader_index = m_definition.explicit_shader_reference_index;
    bool clip_to_window = (bitmap_render_data->flags >> s_gui_widget_render_data::_render_blurred_back_buffer_bit) & 1;
    if (clip_to_window)
    {
        real_rectangle2d bounds;
        bounds.x0 = (float)window_bounds->x0;
        bounds.x1 = (float)window_bounds->x1;
        bounds.y0 = (float)window_bounds->y0;
        bounds.y1 = (float)window_bounds->y1;
        c_gui_bitmap_widget_clip_points_to_bounds(bitmap_render_data->vertex, &bounds);
    }
}

static __forceinline float c_gui_bitmap_widget_quad_width(const gui_real_rectangle2d *bounds)
{
    real_vector2d edge;
    edge.i = bounds->vertex[2].x - bounds->vertex[0].x;
    edge.j = bounds->vertex[2].y - bounds->vertex[0].y;
    return sqrtf(edge.i * edge.i + edge.j * edge.j);
}

static __forceinline float c_gui_bitmap_widget_quad_height(const gui_real_rectangle2d *bounds)
{
    real_vector2d edge;
    edge.i = bounds->vertex[1].x - bounds->vertex[0].x;
    edge.j = bounds->vertex[1].y - bounds->vertex[0].y;
    return sqrtf(edge.i * edge.i + edge.j * edge.j);
}

static __forceinline s_dynamic_render_target *c_gui_bitmap_widget_get_dynamic_target()
{
    long index = g_dynamic_render_target_indices[1];
    return index != NONE ? datum_get_typed<s_dynamic_render_target>(g_dynamic_render_targets, index) : NULL;
}

// @rdata 0x8202496c
static const float c_gui_bitmap_widget_minimum_dimension = 0.0001f;
// @rdata 0x820266e4
static const float c_gui_bitmap_widget_default_blur = 1.5f;

static __forceinline const bitmap_data *c_gui_bitmap_widget_precache_bitmap(const bitmap_data *bitmap, float priority)
{
    return bitmap;
}

static __forceinline void c_gui_bitmap_widget_offset_bounds(unsigned long remaining_corners, gui_real_rectangle2d *bounds, const real_point2d *origin,
                                                            bool offset)
{
    if (offset)
    {
        for (unsigned long corner = 0; corner < remaining_corners; ++corner)
        {
            bounds->vertex[corner].x += origin->x;
            bounds->vertex[corner].y += origin->y;
        }
    }
}

extern "C" void *port_get_slopbox_live_logo_texture(void);

#if !defined(_XBOX) || defined(__clang__)
// Repeat just the panel's edge texel to the window edge. The quad draw changes
// its vertices in place, so take the two corners before drawing the panel.
static void draw_panel_edge(const rasterizer_dynamic_screen_geometry_parameters *parameters,
                            const rasterizer_vertex_screen *panel, bool bottom, float y, bool flipped, float inset)
{
    rasterizer_vertex_screen left = panel[bottom ? 3 : 0];
    rasterizer_vertex_screen right = panel[bottom ? 2 : 1];
    // The screen's vertical axis runs along U for a transposed sprite.
    (flipped ? left.u : left.v) += inset;
    (flipped ? right.u : right.v) += inset;
    rasterizer_vertex_screen strip[4] = { left, right, right, left };
    strip[bottom ? 3 : 0].y = strip[bottom ? 2 : 1].y = y;
    rasterizer_psuedo_dynamic_screen_quad_draw(parameters, strip);
}
#endif

// @address 0x500d18 render_bitmap
extern "C" void render_bitmap(const s_gui_bitmap_widget_render_data *render_data, const rectangle2d *window_bounds)
{
    real_point2d window_origin;
    window_origin.x = (float)window_bounds->x0;
    window_origin.y = (float)window_bounds->y0;
    float width = c_gui_bitmap_widget_quad_width(&render_data->projected_bounds);
    float height = c_gui_bitmap_widget_quad_height(&render_data->projected_bounds);
    if (width > c_gui_bitmap_widget_minimum_dimension && height > c_gui_bitmap_widget_minimum_dimension)
    {
        gui_real_rectangle2d effective_bounds = render_data->projected_bounds;
#if !defined(_XBOX) || defined(__clang__)
        // PC custom resolutions (16:9 vs authored 1152x640 = 1.8:1, or 21:9 ultrawide):
        // The 1152x640 authored UI canvas is centered inside the window, leaving ~13px uncovered
        // strips at top/bottom on 16:9 (or left/right on 21:9). Snap edge-anchored UI panels and
        // full-screen backdrops/blurs that already sit flush against the authored canvas boundary
        // to the true window edge so menus (like the Main Menu panel) never float above the bottom.
        // Anything else is clipped to the canvas on a wider window (from Summer's halo-3 port, v0.10.0):
        // panes sliding in from off-canvas stay hidden in the wings, as off the edge of a 16:9 TV.
        const port_cui_canvas canvas(*window_bounds);
        bool full_bleed = false;
        bool pad_top = false, pad_bottom = false;
        const float tol = 12.0f * canvas.scale;
        {
            const float win_w = (float)(window_bounds->x1 - window_bounds->x0);
            const float win_h = (float)(window_bounds->y1 - window_bounds->y0);
            const float canvas_y0 = canvas.top;
            const float canvas_y1 = canvas.top + canvas.height;
            const real_point2d *p = effective_bounds.vertex;
            const bool axis_aligned =
                fabsf(p[0].y - p[2].y) < 2.0f && fabsf(p[1].y - p[3].y) < 2.0f &&
                fabsf(p[0].x - p[1].x) < 2.0f && fabsf(p[2].x - p[3].x) < 2.0f;
            if (axis_aligned && height >= 8.0f * canvas.scale)
            {
                if (canvas_y0 > 0.5f && p[0].y > 0.0f && p[0].y <= canvas_y0 + tol)
                {
                    effective_bounds.vertex[0].y = 0.0f;
                    effective_bounds.vertex[2].y = 0.0f;
                }
                if (canvas_y1 < win_h - 0.5f && p[1].y < win_h && p[1].y >= canvas_y1 - tol)
                {
                    effective_bounds.vertex[1].y = win_h;
                    effective_bounds.vertex[3].y = win_h;
                }
                // Full-size quads also occur in sliding panes. Extend a backdrop
                // into the wings only while its projected quad covers the canvas.
                if (win_h >= canvas.height - tol && height >= canvas.height - tol &&
                    win_w >= canvas.width - tol && width >= canvas.width - tol &&
                    (canvas.left < 0.5f || (p[0].x <= canvas.left + tol && p[2].x >= canvas.left + canvas.width - tol &&
                                           p[0].y <= canvas_y0 + tol && p[1].y >= canvas_y1 - tol)))
                {
                    full_bleed = true;
                    const float x0 = p[0].x < 0.0f ? p[0].x : 0.0f;
                    const float x1 = p[2].x > win_w ? p[2].x : win_w;
                    effective_bounds.vertex[0].x = x0;
                    effective_bounds.vertex[1].x = x0;
                    effective_bounds.vertex[2].x = x1;
                    effective_bounds.vertex[3].x = x1;
                }
            }
        }
#endif
        short display_width = (short)c_rasterizer::render_globals.k_render_resolution_x;
        short display_height = (short)c_rasterizer::render_globals.k_render_resolution_y;
        rasterizer_get_is_widescreen();
        float screen_width = (float)display_width;
        float screen_height = (float)display_height;
        c_rasterizer_texture_ref texture;
        c_rasterizer_texture_ref secondary_texture;
        const bitmap_data *bitmap = NULL;
        const bitmap_data *secondary_bitmap = NULL;
        long shader_index = NONE;
        float u0 = 0.0f, texture_top = 0.0f, u1 = 1.0f, texture_bottom = 1.0f;
        bool flipped = false;
        if ((bool)((render_data->flags >> s_gui_widget_render_data::_render_texture_camera_bit) & 1))
        {
            s_dynamic_render_target *target = c_gui_bitmap_widget_get_dynamic_target();
            if (target)
            {
                float aspect_ratio = width / height;
                float target_aspect_ratio = g_render_texture_camera_globals->aspect_ratio;
                if (target_aspect_ratio > c_gui_bitmap_widget_minimum_dimension && aspect_ratio > c_gui_bitmap_widget_minimum_dimension)
                {
                    if (target_aspect_ratio > aspect_ratio)
                    {
                        const float &ratio = aspect_ratio / target_aspect_ratio;
                        const float &border = 1.0f - ratio;
                        u0 = border * 0.5f;
                        u1 = 1.0f - u0;
                    }
                    else if (target_aspect_ratio < aspect_ratio)
                    {
                        const float &border = 1.0f - target_aspect_ratio / aspect_ratio;
                        texture_top = border * 0.5f;
                        texture_bottom = 1.0f - texture_top;
                    }
                    texture = target->accumulation_texture;
                }
            }
        }
        else if ((bool)((render_data->flags >> s_gui_widget_render_data::_render_blurred_back_buffer_bit) & 1))
        {
            if (screen_width > c_gui_bitmap_widget_minimum_dimension && screen_height > c_gui_bitmap_widget_minimum_dimension)
            {
                float inverse_width = 1.0f / (float)(window_bounds->x1 - window_bounds->x0);
                float inverse_height = 1.0f / (float)(window_bounds->y1 - window_bounds->y0);
                u0 = (effective_bounds.vertex[0].x + 0.5f) * inverse_width;
                texture_top = (effective_bounds.vertex[2].y + 0.5f) * inverse_height;
                u1 = (effective_bounds.vertex[3].x + 0.5f) * inverse_width;
                texture_bottom = (effective_bounds.vertex[3].y + 0.5f) * inverse_height;
                const s_user_interface_shared_globals *globals = user_interface_shared_tag_globals_try_and_get();
                float blur_x = globals ? globals->horizontal_blur_factor : c_gui_bitmap_widget_default_blur;
                float blur_y = globals ? globals->vertical_blur_factor : c_gui_bitmap_widget_default_blur;
                c_screen_postprocess::setup_rasterizer_for_postprocess(false);
                c_rasterizer::e_surface surface = c_screen_postprocess::blur_display(blur_x, blur_y);
                c_rasterizer::set_render_target(0, c_rasterizer::_surface_display);
                c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
                c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
                texture = c_rasterizer_texture_ref((D3DBaseTexture *)g_rasterizer_surface_groups[surface].get_specialized_surface(surface)->resource);
            }
        }
        else if ((bool)((render_data->flags >> s_gui_widget_render_data::_render_as_player_emblem_bit) & 1))
        {
            bool valid_emblem =
                (bool)((render_data->flags >> s_gui_widget_render_data::_emblem_info_valid_bit) & 1) ? emblem_set_render_constants_from_user_interface(&render_data->emblem) : false;
            if (valid_emblem)
            {
                bitmap = get_bitmap_and_hardware_format(render_data->bitmap_definition_index, 0, render_data->emblem.background_emblem_index, &texture);
                secondary_bitmap = get_bitmap_and_hardware_format(render_data->bitmap_definition_index, 0, render_data->emblem.foreground_emblem_index, &secondary_texture);
                shader_index = c_rasterizer_globals::_shader_player_emblem_screen;
            }
        }
        else if ((bool)(render_data->flags & FLAG(s_gui_widget_render_data::_render_as_custom_storage_bitmap_bit)))
        {
            long bitmap_index = render_data->custom_storage_index;
            if (bitmap_index != NONE)
            {
                c_gui_custom_bitmap_storage_item *item = g_gui_custom_bitmap_storage_manager.get_bitmap(bitmap_index);
                if (item && item->m_bitmap_ready)
                {
                    bitmap = &item->m_bitmap_data;
                    if (bitmap)
                    {
                        texture = c_rasterizer_texture_ref(bitmap->internal_hardware_format);
                        shader_index = c_rasterizer_globals::_shader_custom_gamma_correct;
                    }
                }
            }
        }
        else if ((render_data->flags & 0x8000) != 0)
        {
            void *logo_tex = port_get_slopbox_live_logo_texture();
            if (logo_tex)
            {
                texture = c_rasterizer_texture_ref(static_cast<D3DBaseTexture *>(logo_tex));
                u0 = 0.0f;
                texture_top = 0.0f;
                u1 = 1.0f;
                texture_bottom = 1.0f;
                flipped = false;
                const float box_w = effective_bounds.vertex[2].x - effective_bounds.vertex[0].x;
                const float box_h = effective_bounds.vertex[1].y - effective_bounds.vertex[0].y;
                const float logo_aspect = 2.0f; // 512x256
                if (box_w > 0.0f && box_h > 0.0f)
                {
                    const float box_aspect = box_w / box_h;
                    if (box_aspect > logo_aspect)
                    {
                        const float fit_w = box_h * logo_aspect;
                        const float dx = (box_w - fit_w) * 0.5f;
                        effective_bounds.vertex[0].x += dx;
                        effective_bounds.vertex[1].x += dx;
                        effective_bounds.vertex[2].x -= dx;
                        effective_bounds.vertex[3].x -= dx;
                    }
                    else if (box_aspect < logo_aspect)
                    {
                        const float fit_h = box_w / logo_aspect;
                        const float dy = (box_h - fit_h) * 0.5f;
                        effective_bounds.vertex[0].y += dy;
                        effective_bounds.vertex[2].y += dy;
                        effective_bounds.vertex[1].y -= dy;
                        effective_bounds.vertex[3].y -= dy;
                    }
                }
            }
            else if (render_data->bitmap_definition_index != NONE)
            {
                bitmap = get_bitmap_and_hardware_format(render_data->bitmap_definition_index, render_data->source.sequence_index, render_data->source.frame_index,
                                                        &texture);
            }
        }
        else if (render_data->bitmap_definition_index != NONE)
        {
            bitmap = get_bitmap_and_hardware_format(render_data->bitmap_definition_index, render_data->source.sequence_index, render_data->source.frame_index,
                                                    &texture);
            if (render_data->source.sequence_index != NONE && render_data->source.frame_index != NONE)
            {
                real_rectangle2d *bounds =
                    bitmap_group_get_bounding_rect_from_sequence(
                        render_data->bitmap_definition_index, render_data->source.sequence_index, render_data->source.frame_index);
                if (bounds)
                {
                    u0 = bounds->x0;
                    texture_top = bounds->y0;
                    u1 = bounds->x1;
                    texture_bottom = bounds->y1;
                }
            }
            flipped = bitmap ? TEST_BIT(bitmap->flags, _bitmap_flipped_axes_bit) : false;
#if !defined(_XBOX) || defined(__clang__)
            // On taller displays stretching the panel moves its baked-in dividers away from the text.
            // Only undo vertical snapping for ordinary panels in a full window. Backdrops, split-screen
            // windows and the Mythic menu's separately scaled channel keep their existing layout.
            if (bitmap && !(render_data->flags & (k_mythic_channel | k_extended_palette)) &&
                display_width * 9 < display_height * 16 && width < canvas.width - tol &&
                window_bounds->x1 - window_bounds->x0 == display_width &&
                window_bounds->y1 - window_bounds->y0 == display_height)
            {
                pad_top = effective_bounds.vertex[0].y < render_data->projected_bounds.vertex[0].y;
                pad_bottom = effective_bounds.vertex[1].y > render_data->projected_bounds.vertex[1].y;
                effective_bounds = render_data->projected_bounds;
            }
#endif
            // TU2 (12070): see c_gui_bitmap_widget::assemble_render_data.
            if (TEST_BIT(render_data->flags, s_gui_widget_render_data::_render_as_au2_playlist_rating))
                shader_index = c_rasterizer_globals::_shader_hack_au2_playlist_rating;
            else if (TEST_BIT(render_data->flags, s_gui_widget_render_data::_render_as_au2_rank_tray))
                shader_index = c_rasterizer_globals::_shader_hack_au2_rank_tray;
        }

        bool bitmaps_ready = true;
        if (bitmap)
            bitmaps_ready &= c_gui_bitmap_widget_precache_bitmap(bitmap, 0.0f) != NULL;
        bitmaps_ready &= secondary_bitmap ? c_gui_bitmap_widget_precache_bitmap(secondary_bitmap, 0.0f) != NULL : true;
        if (bitmaps_ready)
        {
            rasterizer_dynamic_screen_geometry_parameters parameters;
            gui_real_rectangle2d bounds = effective_bounds;
            memset(&parameters, 0, sizeof(parameters));
            c_gui_bitmap_widget_offset_bounds(4, &bounds, &window_origin, true);
            rasterizer_vertex_screen vertices[4];
            vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = render_data->argb_tint;
            vertices[0].u = render_data->texture_uv_offset.x + u0;
            vertices[0].v = render_data->texture_uv_offset.y + texture_top;
            vertices[0].x = bounds.vertex[0].x;
            vertices[0].y = bounds.vertex[0].y;
            vertices[flipped ? 3 : 1].u = render_data->texture_uv_offset.x + u1;
            vertices[flipped ? 3 : 1].v = render_data->texture_uv_offset.y + texture_top;
            vertices[1].x = bounds.vertex[2].x;
            vertices[1].y = bounds.vertex[2].y;
            vertices[2].u = render_data->texture_uv_offset.x + u1;
            vertices[2].v = render_data->texture_uv_offset.y + texture_bottom;
            vertices[2].x = bounds.vertex[3].x;
            vertices[2].y = bounds.vertex[3].y;
            vertices[flipped ? 1 : 3].u = render_data->texture_uv_offset.x + u0;
            vertices[flipped ? 1 : 3].v = render_data->texture_uv_offset.y + texture_bottom;
            vertices[3].x = bounds.vertex[1].x;
            vertices[3].y = bounds.vertex[1].y;
            calculate_aspect_ratio_scaling();
            real_vector2d scale = g_aspect_ratio_scale;
            rasterizer_scale_screen_vertices(vertices, 4, &scale);
            parameters.map_wrapped[0] = render_data->texture_uv_offset.x != 0.0f || render_data->texture_uv_offset.y != 0.0f;
            parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
            parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
            unsigned long sampler_mask = 0;
            if (texture.valid())
            {
                parameters.hardware_formats[0] = texture;
                sampler_mask |= 1;
            }
            if (secondary_texture.valid())
            {
                parameters.hardware_formats[1] = secondary_texture;
                sampler_mask |= 2;
                parameters.map_wrapped[1] = parameters.map_wrapped[0];
                parameters.map_texture_scale[1] = parameters.map_texture_scale[0];
            }
            parameters.framebuffer_blend_function = (short)PIN(render_data->frame_buffer_blend_function, 0, 12);
            parameters.explicit_override_index = shader_index;
#if !defined(_XBOX) || defined(__clang__)
            // Blur generation above uses the full render target. Only its
            // compositing quad (also used for model previews) is a CUI draw.
            port_cui_widget_scissor scissor(*window_bounds, canvas, full_bleed);
            if (pad_top || pad_bottom)
            {
                // Sample half a texel inside the sprite to avoid bleeding from its neighbours.
                const float texels = (float)(flipped ? bitmap->width : bitmap->height);
                const bool reversed = flipped ? u1 < u0 : texture_bottom < texture_top;
                const float inset = (reversed ? -0.5f : 0.5f) / (texels > 0.0f ? texels : 1.0f);
                if (pad_top)
                    draw_panel_edge(&parameters, vertices, false, window_bounds->y0 * scale.j, flipped, inset);
                if (pad_bottom)
                    draw_panel_edge(&parameters, vertices, true, window_bounds->y1 * scale.j, flipped, -inset);
            }
            // The draw converts its vertices to clip space in place.
            const float x = vertices[0].x, y = vertices[0].y;
            if ((render_data->flags & k_mythic_channel) && bitmap)
                mythic_menu_draw_channel(&parameters, vertices, (float)(flipped ? bitmap->width : bitmap->height));
            else
#endif
            rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
#if !defined(_XBOX) || defined(__clang__)
            if ((render_data->flags & k_extended_palette) && global_game_globals &&
                global_game_globals->rasterizer_globals_ref.index != NONE) {
                const c_rasterizer_globals *globals = (const c_rasterizer_globals *)tag_get(
                    'rasg', global_game_globals->rasterizer_globals_ref.index);
                if (globals && globals->m_default_textures_refs.count() > 0) {
                    parameters.hardware_formats[0] = globals->get_default_texture_rasterizer_texture_ref(0);

                    const float brightness = (render_data->flags & k_inactive_palette) ? 0.2f : 1.0f;
                    const float top = k_retail_swatch_rows * k_extended_swatch_pitch;
                    for (int column = 0; column < k_swatch_columns; ++column) {
                        real_rgb_color rgb;
                        player_profile_get_rgb_color(&rgb, swatch_color(k_player_black + column));
                        rgb.red *= brightness;
                        rgb.green *= brightness;
                        rgb.blue *= brightness;
                        const unsigned long swatch = real_a_rgb_color_to_pixel32(1.0f, &rgb);
                        for (int i = 0; i < 4; ++i) {
                            vertices[i].x = x + (64 * column + (i == 1 || i == 2 ? 57 : 0)) * canvas.scale * scale.i;
                            vertices[i].y = y + (top + (i >= 2 ? 28 : 0)) * canvas.scale * scale.j;
                            vertices[i].u = vertices[i].v = 0.5f;
                            vertices[i].color = render_data->argb_tint & swatch;
                        }
                        rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
                    }
                }
            }
#endif
            c_rasterizer::clear_sampler_textures(sampler_mask);
        }
    }
}
