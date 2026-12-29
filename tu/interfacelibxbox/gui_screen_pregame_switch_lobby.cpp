// interfacelibxbox/gui_screen_pregame_switch_lobby.obj: from the records 0x4c74d0 0x4c7630
// @flags /TP /O2 /Oc
// @address 0x4df630 ?post_initialize@c_gui_screen_pregame_switch_lobby@@UAAXXZ
// @address 0x49c830 ?post_initialize@c_gui_screen_widget@@UAAXXZ
// @address 0x486018 ?get_alpha_is_internal_beta@@YA_NXZ
// @address 0xa08c8 ?get_alpha_is_locked_down@@YA_NXZ
#include "interface/user_interface_messages.h"
#include <ppcintrinsics.h>
#include "interface/user_interface.h"
#include "interface/gui_pregame_setup_manager.h"
#include "main/game_preferences.h"
#include "interface/user_interface_matchmaking.h"

#include "networking/logic/network_session_interface.h"

#include "interface/gui_data.h"


#include "interface/c_gui_screen_widget.h"


#include "interface/c_gui_list_item_widget.h"

#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_switch_lobby.h"
#include "interface/gui_screens/pregame_lobby/gui_screen_pregame_lobby.h"
#include "tag_files/string_ids.h"
#if !defined(_XBOX) || defined(__clang__)
#include "interface/main_menu_scene.h"
#endif
#include "networking/logic/logic_matchmaking_seeker_search_types.h"

// switches the lobby's start options for alpha builds
void c_gui_screen_pregame_switch_lobby::post_initialize()
{
    for (long index = 0; index < m_datasource_count; index++)
    {
        if (m_datasource[index]->get_name() == _string_id_gui__switch_lobby)
        {
            c_gui_data *data = m_datasource[index];
            if (data != 0)
            {
                if (get_alpha_is_internal_beta())
                {
                    data->set_disabled_element(_string_id_global__name, _string_id_gui__campaign);
                    data->set_disabled_element(_string_id_global__name, _string_id_gui__mapeditor);
                }
                if (get_alpha_custom_games_disabled())
                    data->set_disabled_element(_string_id_global__name, _string_id_global__multiplayer);
                if (get_alpha_is_locked_down())
                {
                    data->set_disabled_element(_string_id_global__name, _string_id_gui__matchmaking);
                    data->set_disabled_element(_string_id_global__name, _string_id_gui__theater);
                }
                else
                {
                    data->set_disabled_element(_string_id_global__name, _string_id_global__locked);
                }
            }
            break;
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    mythic_menu_fit_switch_lobby(this);
#endif
    c_gui_screen_widget::post_initialize();
}

// @address 0x4df790 ?handle_list_item_chosen@c_gui_screen_pregame_switch_lobby@@UAA_NPBVc_controller_input_message@@JPAVc_gui_list_item_widget@@PAVc_gui_data@@@Z
bool c_gui_screen_pregame_switch_lobby::handle_list_item_chosen(
    const c_controller_input_message *message, long list_name, c_gui_list_item_widget *list_item_widget, c_gui_data *datasource)
{
    bool handled = false;
    if (list_name == _string_id_gui__switch_lobby)
    {
        long value = -1;
        if (datasource->get_string_id_value(list_item_widget->get_element_handle(), _string_id_global__name, &value))
        {
            long game_mode;
            switch (value)
            {
            case _string_id_gui__campaign:
                game_mode = _gui_game_setup_mode_campaign;
                break;
            case _string_id_gui__matchmaking:
                game_mode = _gui_game_setup_mode_matchmaking;
                break;
            case _string_id_global__multiplayer:
                game_mode = _gui_game_setup_mode_multiplayer;
                break;
            case _string_id_gui__mapeditor:
                game_mode = _gui_game_setup_mode_mapeditor;
                break;
            case _string_id_gui__theater:
                game_mode = _gui_game_setup_mode_theater;
                break;
            default:
                game_mode = -1;
                break;
            }
            if (game_mode != -1 && game_mode != ((long)::network_life_cycle_squad_session_get_ui_game_mode()))
            {
                global_preferences_set_last_main_menu_item(value);
                if (game_mode == _gui_game_setup_mode_matchmaking)
                    user_interface_matchmaking_squad_set_search_preference(_matchmaking_search_preference_none);
                user_interface_networking_enter_pregame_location(game_mode);
            }
            transition_out_with_transition_type(_transition_out_normal, _screen_transition_type_normal);
            handled = true;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_list_item_chosen(message, list_name, list_item_widget, datasource);
    return handled;
}
