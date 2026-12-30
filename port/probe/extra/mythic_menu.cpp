// The Mythic main menu scene (Halo 3: ODST Disc 2's menu map) with the campaign. That disc is multiplayer only, so its
// lists leave out the campaign rows and its panels are laid out without them. user_interface_data.cpp puts the rows
// below back into the lists; the screens then call the functions here for the layout of the Halo 3 disc.
#include "interface/bitmap_widget_definition.h"
#include "interface/c_gui_bitmap_widget.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/group_widget_definition.h"
#include "interface/interface_constants.h"
#include "interface/main_menu_scene.h"
#include "interface/text_widget_definition.h"
#include "memory/static_arrays.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_calls.h"
#include "rasterizer/dx9/rasterizer_dynamic_screen_geometry_types.h"
#include "rasterizer/rasterizer_main_globals.h"
#include "rasterizer/rasterizer_vertex_screen_types.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

const s_tag_block *port_get_screen_widget_groups(long name); // c_gui_screen_widget.cpp

namespace {

// The two menu maps number their later string ids differently, so these are the Disc 2 menu's own.
enum
{
    _mythic_string_id_channel = 0x22e2, // the backdrop of the main menu's list and of a lobby
    _mythic_string_id_channel_blur = 0x22e3,
    _mythic_string_id_switch_campaign_level = 0x252a,
    _mythic_string_id_switch_campaign_difficulty = 0x252b,
    _mythic_string_id_campaign_help = 0x2568
};

const s_mythic_menu_row k_main_menu_rows[] = {
    { _string_id_gui__start_new_campaign, NONE, NONE },
    { _string_id_gui__resume_campaign, NONE, NONE },
    { _string_id_gui__campaign, NONE, NONE }
};
const s_mythic_menu_row k_campaign_lobby_rows[] = {
    { _mythic_string_id_switch_campaign_level, _string_id_gui__target, _string_id_global__level },
    { _mythic_string_id_switch_campaign_difficulty, _string_id_gui__target, _string_id_global__difficulty },
    { _string_id_gui__start_game, NONE, NONE }
};
const s_mythic_menu_row k_switch_lobby_rows[] = {
    { _string_id_gui__campaign, _string_id_global__description, _mythic_string_id_campaign_help }
};

// disc_count, the rows on Disc 2, tells its campaign lobby from the other lobbies, which are complete.
const struct { long datasource_name, disc_count; s_mythic_menu_rows rows; } k_mythic_lists[] = {
    { _string_id_gui__main_menu, 6, { 0, NUMBEROF(k_main_menu_rows), k_main_menu_rows } },
    { _string_id_gui__lobby_list, 2, { 2, NUMBEROF(k_campaign_lobby_rows), k_campaign_lobby_rows } },
    { _string_id_gui__switch_lobby, 4, { 0, NUMBEROF(k_switch_lobby_rows), k_switch_lobby_rows } }
};

// Disc 2 lays the menu panel out without the campaign rows. With those rows back (user_interface_data.cpp) the list ran
// into the Settings prompt, so give each part of the panel the bounds it has on the Halo 3 disc. The title and the
// Bungie logo keep Disc 2's, which fit its own pictures.
struct s_mythic_menu_place
{
    e_gui_widget_type type;
    long name;
    rectangle2d disc_2[k_authored_ui_aspect_ratio_count], halo_3[k_authored_ui_aspect_ratio_count]; // 16:9, 4:3
};
const s_mythic_menu_place k_mythic_menu_places[] = {
    { _gui_list, _string_id_gui__main_menu,
        { { 436, 85, 0, 0 }, { 328, 48, 0, 0 } }, { { 400, 85, 0, 0 }, { 312, 48, 0, 0 } } },
    { _gui_text, _string_id_empty_string, // the build number
        { { 504, 580, 570, 1036 }, { 406, 244, 460, 590 } }, { { 454, 580, 520, 1036 }, { 356, 244, 410, 590 } } },
    { _gui_text, _mythic_string_id_version_number,
        { { 533, 78, 563, 373 }, { 402, 43, 432, 209 } }, { { 533, 78, 563, 373 }, { 407, 40, 437, 206 } } },
    { _gui_bitmap, _mythic_string_id_channel,
        { { 400, 78, 595, 385 }, { 301, 41, 448, 216 } }, { { 364, 78, 595, 385 }, { 285, 40, 450, 216 } } },
    { _gui_bitmap, _mythic_string_id_channel, // the gradient below it
        { { 595, 78, 640, 385 }, { 448, 40, 480, 216 } }, { { 595, 78, 640, 385 }, { 450, 40, 480, 216 } } },
    { _gui_bitmap, _mythic_string_id_channel_blur,
        { { 400, 78, 677, 385 }, { 301, 41, 517, 216 } }, { { 364, 78, 640, 385 }, { 285, 40, 480, 216 } } }
};

// Bounds are absolute, both as authored and as scaled for the display. A list has no extent: its rows move with it.
void mythic_menu_move(c_gui_widget *widget, const real_rectangle2d *offset, float scale_x, float scale_y)
{
    s_runtime_core_widget_definition *core = widget->get_core_definition();
    core->authored_bounds.x0 += offset->x0;
    core->authored_bounds.x1 += offset->x1;
    core->authored_bounds.y0 += offset->y0;
    core->authored_bounds.y1 += offset->y1;
    core->runtime_bounds.x0 += offset->x0 * scale_x;
    core->runtime_bounds.x1 += offset->x1 * scale_x;
    core->runtime_bounds.y0 += offset->y0 * scale_y;
    core->runtime_bounds.y1 += offset->y1 * scale_y;
    for (c_gui_widget *child = widget->get_children(); child; child = child->get_next())
        mythic_menu_move(child, offset, scale_x, scale_y);
}

// A text of the panel that the other lobbies share.
const s_text_widget_block *mythic_menu_find_lobby_text(long name)
{
    const s_tag_block *groups = port_get_screen_widget_groups(_string_id_gui__pregame_lobby_multiplayer);
    for (long index = 0; groups && index < groups->count; index++)
    {
        const long tag_index = ((const s_group_widget_block *)groups->address)[index].widget_template_reference.index;
        if (tag_index == NONE)
            continue;
        const s_tag_block &texts = TAG_GET('grup', const s_group_widget_definition, tag_index)->text_blocks;
        for (long text = 0; text < texts.count; text++)
        {
            const s_text_widget_block *block = &((const s_text_widget_block *)texts.address)[text];
            if (block->override_definition.core.widget_identifier == name)
                return block;
        }
    }
    return 0;
}

} // namespace

const s_mythic_menu_rows *mythic_menu_rows(long datasource_name, long disc_count)
{
    if (port_mythic_menu_active())
        for (const auto &list : k_mythic_lists)
            if (list.datasource_name == datasource_name && list.disc_count == disc_count)
                return &list.rows;
    return 0;
}

void mythic_menu_fit_main_menu(c_gui_screen_widget *screen)
{
    c_gui_widget *blur = port_mythic_menu_active() ? screen->get_child_widget(_gui_bitmap, _mythic_string_id_channel_blur) : 0;
    if (!blur)
        return;
    const s_runtime_core_widget_definition *core = blur->get_core_definition();
    const float width = core->authored_bounds.x1 - core->authored_bounds.x0;
    const float height = core->authored_bounds.y1 - core->authored_bounds.y0;
    if (width <= 0 || height <= 0)
        return;
    const float scale_x = (core->runtime_bounds.x1 - core->runtime_bounds.x0) / width;
    const float scale_y = (core->runtime_bounds.y1 - core->runtime_bounds.y0) / height;
    const e_authored_ui_aspect_ratio aspect_ratio = interface_get_closest_authored_ui_aspect_ratio();
    for (c_gui_widget *child = blur->get_parent()->get_children(); child; child = child->get_next())
        for (long index = 0; index < NUMBEROF(k_mythic_menu_places); index++)
        {
            const s_mythic_menu_place *place = &k_mythic_menu_places[index];
            const rectangle2d &from = place->disc_2[aspect_ratio], &to = place->halo_3[aspect_ratio];
            if (child->m_type != place->type || child->m_name != place->name)
                continue;
            const bool list = child->m_type == _gui_list;
            // the height tells the two channels apart
            const real_rectangle2d &bounds = child->get_core_definition()->authored_bounds;
            if (!list && (long)(bounds.y1 - bounds.y0 + 0.5f) != from.y1 - from.y0)
                continue;
            real_rectangle2d offset;
            offset.x0 = (float)(to.x0 - from.x0);
            offset.y0 = (float)(to.y0 - from.y0);
            offset.x1 = list ? offset.x0 : (float)(to.x1 - from.x1);
            offset.y1 = list ? offset.y0 : (float)(to.y1 - from.y1);
            mythic_menu_move(child, &offset, scale_x, scale_y);
            break;
        }
}

// Disc 2 draws the panel for two rows. The blur behind it still uses the panel of the other lobbies, which is the one
// the Halo 3 disc has here. The prompt for the campaign options is missing too; the lobby itself fills it in.
void mythic_menu_fit_campaign_lobby(c_gui_screen_widget *screen)
{
    c_gui_widget *channel = port_mythic_menu_active() ? screen->get_child_widget(_gui_bitmap, _mythic_string_id_channel) : 0;
    if (!channel)
        return;
    c_gui_bitmap_widget *panel = 0, *blur = 0;
    for (c_gui_widget *child = channel->get_parent()->get_children(); child; child = child->get_next())
        if (child->m_type == _gui_bitmap && child->m_name == _mythic_string_id_channel)
        {
            const bool blurs = (child->get_core_definition()->flags & FLAG(s_bitmap_widget_definition::_render_as_screen_blur_bit)) != 0;
            (blurs ? blur : panel) = static_cast<c_gui_bitmap_widget *>(child);
        }
    if (panel && blur)
        panel->m_definition.bitmap_reference_index = blur->m_definition.bitmap_reference_index;
    if (!screen->get_child_widget(_gui_text, _string_id_gui__advanced_options))
        if (const s_text_widget_block *prompt = mythic_menu_find_lobby_text(_string_id_gui__advanced_options))
            channel->get_parent()->create_and_add_child_text_widget(prompt);
}

// Disc 2's flyout is one row short, as it has no Campaign row. Its backdrop hangs from the title's, which is
// one row high.
void mythic_menu_fit_switch_lobby(c_gui_screen_widget *screen)
{
    c_gui_widget *list = port_mythic_menu_active() ? screen->get_child_widget(_gui_list, _string_id_gui__switch_lobby) : 0;
    if (!list)
        return;
    c_gui_widget *first = list->get_parent()->get_children();
    for (c_gui_widget *flyout = first; flyout; flyout = flyout->get_next())
        for (c_gui_widget *title = first; title; title = title->get_next())
        {
            if (flyout == title || flyout->m_type != _gui_bitmap || title->m_type != _gui_bitmap)
                continue;
            s_runtime_core_widget_definition *to = flyout->get_core_definition();
            const s_runtime_core_widget_definition *from = title->get_core_definition();
            if (to->authored_bounds.y0 != from->authored_bounds.y1)
                continue;
            to->authored_bounds.y1 += from->authored_bounds.y1 - from->authored_bounds.y0;
            to->runtime_bounds.y1 += from->runtime_bounds.y1 - from->runtime_bounds.y0;
            return;
        }
}

bool mythic_menu_is_channel(c_gui_widget *widget)
{
    if (!port_mythic_menu_active() || widget->m_name != _mythic_string_id_channel || !widget->get_parent_screen() ||
        widget->get_parent_screen()->get_name() != _string_id_gui__main_menu)
        return false;
    // the taller of the two channels: the other is the gradient below it
    const real_rectangle2d &bounds = widget->get_core_definition()->authored_bounds;
    return bounds.y1 - bounds.y0 > 100.0f;
}

// Disc 2's backdrop of the main menu's list is 194 rows high, for a list without the campaign; the Halo 3 disc's is 231.
// In both the divider below Resume keeps its distance from the top, and the one above Settings from the bottom. So draw
// the ends at the scale of the 231 rows and stretch only the plain part between them.
void mythic_menu_draw_channel(rasterizer_dynamic_screen_geometry_parameters *parameters,
    const rasterizer_vertex_screen *vertices, float rows)
{
    const float k_halo_3_rows = 231.0f, k_top_rows = 48.0f, k_bottom_rows = 60.0f;
    const float drawn[4] = { 0.0f, k_top_rows / k_halo_3_rows, 1.0f - k_bottom_rows / k_halo_3_rows, 1.0f };
    const float source[4] = { 0.0f, k_top_rows / rows, 1.0f - k_bottom_rows / rows, 1.0f };
    for (int part = 0; part < 3; ++part)
    {
        rasterizer_vertex_screen quad[4]; // top left, top right, bottom right, bottom left
        for (int i = 0; i < 4; ++i)
        {
            const rasterizer_vertex_screen &top = vertices[i == 1 || i == 2 ? 1 : 0];
            const rasterizer_vertex_screen &bottom = vertices[i == 1 || i == 2 ? 2 : 3];
            const int edge = part + (i >= 2 ? 1 : 0);
            quad[i] = top;
            quad[i].x += (bottom.x - top.x) * drawn[edge];
            quad[i].y += (bottom.y - top.y) * drawn[edge];
            quad[i].u += (bottom.u - top.u) * source[edge];
            quad[i].v += (bottom.v - top.v) * source[edge];
        }
        rasterizer_psuedo_dynamic_screen_quad_draw(parameters, quad);
    }
}
