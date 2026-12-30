#pragma once

#if !defined(_XBOX) || defined(__clang__)
// True only when the Disc 2 menu was actually selected by the storage layer.
extern "C" int __cdecl port_mythic_menu_active(void);

// The main menu's version text: the two menu maps number their later string ids differently.
enum { _mythic_string_id_version_number = 0x22e1 };

// port/probe/extra/mythic_menu.cpp: the campaign in the Disc 2 menu, which leaves it out.
struct s_mythic_menu_row { long name, column, value; }; // its name, and one more column unless NONE
struct s_mythic_menu_rows { long first, count; const s_mythic_menu_row *rows; };
// The rows to put back into a list that has disc_count rows on the disc, or null.
const s_mythic_menu_rows *mythic_menu_rows(long datasource_name, long disc_count);
class c_gui_widget;
class c_gui_screen_widget;
void mythic_menu_fit_main_menu(c_gui_screen_widget *screen);
void mythic_menu_fit_campaign_lobby(c_gui_screen_widget *screen);
void mythic_menu_fit_switch_lobby(c_gui_screen_widget *screen);
// The backdrop of the main menu's list, which mythic_menu_draw_channel draws from an image of that many rows.
bool mythic_menu_is_channel(c_gui_widget *widget);
struct rasterizer_dynamic_screen_geometry_parameters;
struct rasterizer_vertex_screen;
void mythic_menu_draw_channel(rasterizer_dynamic_screen_geometry_parameters *parameters,
    const rasterizer_vertex_screen *vertices, float rows);
#endif
