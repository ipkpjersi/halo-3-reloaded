// interfacelibxbox/c_gui_screen_widget.obj: from the records 0x485008 0x485118 0x485190 0x485230 0x485350 0x4853e8 0x485478 0x485560 0x485630 0x485640 0x485758 0x4858d8 0x4859b0 0x4859b8 0x485b10 0x485d20 0x485d90 0x486030 0x4860a0 0x486130 0x486340 0x486448 0x486498 0x486578 0x4865f8 0x486668 0x486700 0x4868a8 0x486918 0x486988 0x486998 0x4869e8 0x486a48 0x486a98 0x486ba0 0x486ca0 0x486dd8 0x486f08 0x486f80 0x487148 0x487228 0x4bdfc0 0x4be280 0x4be958 0x4beb40 0x4bebc8 0x4bece0 0x4bf0e8
// @address 0x49c440 ?initialize@c_gui_screen_widget@@UAAXXZ
// @address 0x49c4e0 ?initialize_datasource@c_gui_screen_widget@@UAAXXZ
// @compiler xdk6130
#include "scenario/scenario.h"
#include "scenario/scenario_tag.h"
#include "hs/hs.h"
// @flags /TP /O2 /Oc
#include "interface/controller_types.h"
 #include "interface/c_gui_screen_widget_externs.h"
#include "interface/gui_screen_widget_datasources.h"
#include "interface/c_gui_data_array_test.h"
#include "interface/c_gui_list_widget.h"
#include "interface/c_gui_list_item_widget.h"
#include "math/real_math_types.h"
#include "interface/user_interface_data.h"
#include "memory/static_arrays.h"
#include "multithreading/synchronized_value.h"
#include "memory/data_types.h"
#include "memory/data_handle_access.h"
#include "shell/shell.h"
#include "interface/gui_widget_types.h"
#include "interface/core_widget_definition.h"
#include "tag_files/tag_types.h"
#include "interface/user_interface_messages.h"
#include "interface/user_interface_memory.h"
#include "text/unicode.h"
#include "text/text_group.h"
#include "hs/hs_runtime.h"
#include "interface/user_interface_text_parser.h"
#include "interface/c_gui_model_widget.h"
#include "interface/gui_screens/start_menu/panes/settings_camera/start_menu_settings_camera.h"
#include "interface/gui_screens/start_menu/panes/settings_controls/start_menu_settings_controls.h"
#include "interface/gui_screens/start_menu/panes/settings_display/start_menu_settings_display.h"
#include "interface/user_interface_window_manager.h"
#include "game/players.h"
#include "saved_games/content_catalogue.h"
#include "interface/game_tag_parser.h"
#include "interface/c_gui_group_widget.h"
#include "interface/c_gui_button_key_widget.h"
#include "interface/c_gui_text_widget.h"
#include "math/real_math_types.h"
#include "hs/hs_thread_types.h"
#include "hs/hs_script_types.h"
#include "cache/cache_files.h"
#include "interface/user_interface_sound.h"
class c_gui_data;
class c_gui_list_widget;
// @address 0x49e1d8 ?add_game_tag_parser@c_gui_screen_widget@@IAAXPAVc_game_tag_parser@@@Z
// @address 0x49cc88 ?add_definition_fields@c_gui_screen_widget@@QAAXPBUs_screen_widget_definition@@_N@Z
// @address 0x49df70 ?get_constants_datasource_integer@c_gui_screen_widget@@QAAJJ@Z
// @address 0x49dc68 ?get_string_by_string_id@c_gui_screen_widget@@UAA_NJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x49d060 ?set_initial_focused_widget@c_gui_screen_widget@@AAAXXZ
// @address 0x49e4f8 ??0s_runtime_screen_widget_definition@@QAA@XZ
// @address 0x49c600 ?dispose@c_gui_screen_widget@@UAAXXZ
// @address 0x49c830 ?post_initialize@c_gui_screen_widget@@UAAXXZ
// @address 0x49d300 ?post_update@c_gui_screen_widget@@AAAXXZ
// @address 0x49c3c8 ?reconstruct@c_gui_screen_widget@@UAAXXZ
// @address 0x49c910 ?load_display_group@c_gui_screen_widget@@AAAPAVc_gui_group_widget@@PBUs_runtime_screen_widget_definition@@W4e_display_group_type@1@J@Z
// @address 0x49cba8 ?dispose_display_group@c_gui_screen_widget@@AAAXPAVc_gui_group_widget@@@Z
// @address 0x49cde0 ?create_and_add_child_widgets_from_definition@c_gui_screen_widget@@AAAXPAUs_runtime_screen_widget_definition@@@Z
// @address 0x49dcb8 ?set_text_widget_string_id@c_gui_screen_widget@@QAAXJJ@Z
// @address 0x49dd18 gui_screen_widget_set_text_widget_text
// @address 0x49dd68 ?set_text_widget_text_from_datasource@c_gui_screen_widget@@QAAXJJJJ@Z
// @address 0x49de70 ?set_text_widget_string_id_from_datasource@c_gui_screen_widget@@QAAXJJJJ@Z
// @address 0x49d768 ?handle_focused_widget_selected@c_gui_screen_widget@@UAA_NPBVc_controller_input_message@@PAVc_gui_widget@@@Z
// @address 0x233de8 ?set_disabled_element@c_gui_data@@UAAXJJ@Z
// @address 0x233de8 ?set_element@c_gui_data@@UAAXJPBXJ@Z
// @address 0x4a2278 ?start_animation_at_time@c_gui_widget@@QAAXW4e_animation_state@@K_N@Z
// @address 0x233de8 ?update@c_gui_data@@UAAXXZ
// @address 0x49c238 ?user_interface_free@@YAXPBX@Z
// @address 0x49c140 ?user_interface_malloc_tracked@@YAPAXIPBDJ@Z
// @address 0x49e5b0 ?user_interface_text_parser_unregister@@YAXPAVc_game_tag_parser@@J@Z
// @address 0x4a0840 ??0c_gui_widget@@QAA@W4e_gui_widget_type@@@Z
// @address 0x233de8 ?clear_disabled_elements@c_gui_data@@UAAXXZ
// @address 0x4b8f50 ?clear_disabled_elements@c_gui_ordered_data@@UAAXXZ
// @address 0x294128 ?content_catalogue_display_device_selection_guide_interface@@YAXW4e_controller_index@@@Z
// @address 0x4a2ec8 ?delete_all_children@c_gui_widget@@QAAXXZ
// @address 0x233de8 ?delete_element@c_gui_data@@UAAXJ@Z
// @address 0x233de8 ?disable_all_elements@c_gui_data@@UAAXJ@Z
// @address 0x4b8fa0 ?disable_all_elements@c_gui_ordered_data@@UAAXJ@Z
// @address 0x233de8 ?dispose@c_gui_data@@UAAXXZ
// @address 0x499528 ?dispose_screen@c_window_manager@@QAAXPAVc_gui_screen_widget@@@Z
// @address 0x233de8 ?enable_element@c_gui_data@@UAAXJJ@Z
// @address 0x4b9068 ?enable_element@c_gui_ordered_data@@UAAXJJ@Z
// @address 0x4a0c18 ?get_any_responding_controller@c_gui_widget@@QBA?AW4e_controller_index@@XZ
// @address 0x4a3180 ?get_child_widget@c_gui_widget@@QAAPAV1@W4e_gui_widget_type@@J@Z
// @address 0x4b8728 ?get_column_names@c_gui_tag_datasource@@UAAXQAJPAJ@Z
// @address 0x4b86f0 ?get_current_item_count_internal@c_gui_tag_datasource@@MAAJXZ
// @address 0x4a30e8 ?get_deepest_widget_that_can_receive_focus@c_gui_widget@@QAAPAV1@XZ
// @address 0x1c3400 ?get_element@c_gui_data@@UAA_NJPAXJ@Z
// @address 0x4b8978 ?get_element@c_gui_tag_datasource@@UAA_NJPAXJ@Z
// @address 0x4a0b88 ?get_enabled@c_gui_widget@@UBA_NXZ
// @address 0x1c3400 ?get_gui_selected_item@c_gui_data@@UBAPBVc_gui_selected_item@@J@Z
// @address 0x1c3400 ?get_integer_value@c_gui_data@@UAA_NJJPAJ@Z
// @address 0x4b8a08 ?get_integer_value@c_gui_tag_datasource@@UAA_NJJPAJ@Z
// @address 0x1c3400 ?get_invoked_control@c_gui_data@@UAA_NJPAJ@Z
// @address 0x4b8bc0 ?get_invoked_control@c_gui_tag_datasource@@UAA_NJPAJ@Z
// @address 0x1c3400 ?get_player_appearance@c_gui_data@@UAA_NJPAUs_player_appearance@@@Z
// @address 0x1c3400 ?get_qword_value@c_gui_data@@UAA_NJJPA_K@Z
// @address 0x1c3400 ?get_real_value@c_gui_data@@UAA_NJJPAM@Z
// @address 0x1c3400 ?get_string_id_value@c_gui_data@@UAA_NJJPAJ@Z
// @address 0x4b8b30 ?get_string_id_value@c_gui_tag_datasource@@UAA_NJJPAJ@Z
// @address 0x1c3400 ?get_text_value@c_gui_data@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x25e690 ?hs_runtime_script_begin@@YAJFW4e_hs_script_type@@W4e_hs_thread_type@@@Z
// @address 0xbb908 ?hs_thread_delete@@YAXJ_N@Z
// @address 0x1c6f80 ?in_use@c_controller_interface@@QBA_NXZ
// @address 0x4d9f00 ?initialize@c_gui_data@@UAA_NJ@Z
// @address 0x4b86c8 ?initialize@c_gui_tag_datasource@@UAA_NJ@Z
// @address 0x1fbfc8 ?length@?$c_static_wchar_string@$0EAA@@@QBAJXZ
// @address 0x4a0980 ?post_initialize@c_gui_widget@@UAAXXZ
// @address 0x4a0a08 ?dispose@c_gui_widget@@UAAXXZ
// @address 0x4a0ec8 ?add_definition_fields@c_gui_widget@@SAXW4e_gui_widget_type@@PBUs_core_widget_definition@@PAUs_runtime_core_widget_definition@@PBTreal_rectangle2d@@_N@Z
#include <ppcintrinsics.h>
#include <string.h>

class c_game_tag_parser;
class c_gui_list_widget;
class c_user_interface_text_parse_manager;
#include "interface/list_widget_definition.h"
#include "interface/user_interface_clock.h"

#include "interface/c_gui_screen_widget.h"
#include "interface/c_gui_screen_codeless_widget.h"

#include "interface/gui_data.h"
#include "interface/c_window_manager.h"
#include "interface/group_widget_definition.h"
#include "interface/gui_screens/start_menu/start_menu_string_ids.h"
#include "tag_files/string_ids.h"
#include <new>
#if !defined(_XBOX) || defined(__clang__)
#include "interface/interface_constants_inline.h"
#include "../../port/probe/splitscreen_view.h"
#include "render/splitscreen_layout_setting.h"
#endif

class c_gui_widget;
class c_gui_screen_widget;
struct cache_file_tag_instance;

// Screen widget tag (scn3): the core widget fields, then the string list and parent screen references.
struct s_screen_widget_definition
{
    s_core_widget_definition core;
    s_tag_reference string_list_tag_reference;
    s_tag_reference template_reference;
    long initial_button_key_name;
    s_tag_block datasource_blocks, group_blocks, button_key_blocks;
    s_tag_reference sound_override_reference;
    char script_name[32];
    short script_index;
};

#if !defined(_XBOX) || defined(__clang__)
// Retrieve the authored groups without allocating or showing the donor screen.
const s_tag_block *port_get_screen_widget_groups(long name)
{
    long index = c_window_manager::locate_screen_definition_tag_by_name(name);
    if (index == -1)
        return 0;
    const s_screen_widget_definition *screen = (const s_screen_widget_definition *)
        ((cache_file_tag_instance *)global_tag_instances)[(unsigned short)index].definition;
    return &screen->group_blocks;
}
#endif

inline s_runtime_screen_widget_definition::s_runtime_screen_widget_definition() :
        string_list_tag_reference_index(-1),
        initial_button_key_name(-1),
        datasource_blocks(),
        group_blocks(),
        button_key_blocks(),
        sound_override_reference_index(-1),
        script_name()
    {
        datasource_blocks.count = 0;
        datasource_blocks.address = 0;
        group_blocks.count = 0;
        group_blocks.address = 0;
        button_key_blocks.count = 0;
        button_key_blocks.address = 0;
        script_name[0] = 0;
        script_index = -1;
    }


static __forceinline c_window_manager *window_manager_get() { return &g_window_manager; }

class c_allocation_base;



// @address 0x49c2b8 ??0c_gui_screen_widget@@QAA@J@Z
c_gui_screen_widget::c_gui_screen_widget(long name) :
    c_gui_widget(_gui_screen),
    m_screen_index(-1),
    m_creation_time_milliseconds(g_user_interface_globals.m_current_milliseconds.peek()),
    m_disposal_time_milliseconds(0xffffffff),
    m_last_focus_change_time_milliseconds(0xffffffff),
    m_current_focused_widget(0),
    m_suppress_focus(false),
    m_render_in_screenshot(false),
    m_reload_next_frame(false),
    m_responds_to_controller_events(true),
    m_initial_focused_widget(-1),
    m_initial_focused_widget_element_handle(-1),
    m_initial_focused_widget_column_name(-1),
    m_initial_focused_widget_column_value(-1),
    m_definition(),
    m_datasource_count(0),
    m_game_tag_parser_count(0),
    m_render_data(),
    m_running_in_codeless_mode(false)
{
    m_definition.widget_identifier = name;
    for (unsigned long datasource_index = 0; datasource_index < 32; datasource_index++)
        m_datasource[datasource_index] = 0;
    for (unsigned long parser_index = 0; parser_index < 20; parser_index++)
        m_game_tag_parsers[parser_index] = 0;
    clear_display_groups();
}

// @address 0x49c3c8 ?reconstruct@c_gui_screen_widget@@UAAXXZ
void c_gui_screen_widget::reconstruct()
{
    memset(&m_animated_state, 0, sizeof(m_animated_state));
    m_current_focused_widget = 0;
    clear_display_groups();
    dispose_child_screens();
    delete_all_children();
}

// 0x485190

void c_gui_screen_widget::initialize()
{
    long datasource_size = get_render_data_size();
    void *datasource_storage = user_interface_malloc_tracked(datasource_size, 0, 0);
    m_render_data.render_data_buffer = (char *)datasource_storage;
    if (datasource_storage != 0) {
        memset(datasource_storage, 0, datasource_size);
        m_render_data.render_data_buffer_length = datasource_size;
    }
    reload_assets();
    c_gui_widget::initialize();
    initialize_datasource();
}

void c_gui_screen_widget::reload_next_frame()
{
    m_reload_next_frame = true;
}

s_runtime_core_widget_definition *c_gui_screen_widget::get_core_definition()
{
    return &m_definition;
}

void c_gui_screen_widget::add_definition_fields(const s_screen_widget_definition *definition, bool was_templated)
{
    c_gui_widget::add_definition_fields(m_type, &definition->core, &m_definition, 0, was_templated);
    if (definition->initial_button_key_name != 0)
        m_definition.initial_button_key_name = definition->initial_button_key_name;
    if (definition->string_list_tag_reference.index != -1 && definition->string_list_tag_reference.index != 0)
        m_definition.string_list_tag_reference_index = definition->string_list_tag_reference.index;
    if (definition->datasource_blocks.count > 0 && definition->datasource_blocks.address != 0)
        m_definition.datasource_blocks = definition->datasource_blocks;
    if (definition->group_blocks.count > 0 && definition->group_blocks.address != 0)
        m_definition.group_blocks = definition->group_blocks;
    if (definition->button_key_blocks.count > 0 && definition->button_key_blocks.address != 0)
        m_definition.button_key_blocks = definition->button_key_blocks;
    if (definition->sound_override_reference.index != -1 && definition->sound_override_reference.index != 0)
        m_definition.sound_override_reference_index = definition->sound_override_reference.index;
    if (definition->script_name[0])
        csstrnzcpy(m_definition.script_name, definition->script_name, 32);
    else
        m_definition.script_name[0] = 0;
    m_definition.script_index = definition->script_index;
}

// @address 0x49c728 ?reload_assets@c_gui_screen_widget@@UAAXXZ
void c_gui_screen_widget::reload_assets()
{
    long screen_definition_name = m_definition.widget_identifier;
    long screen_definition_index = c_window_manager::locate_screen_definition_tag_by_name(screen_definition_name);
    delete_all_children();
    s_runtime_screen_widget_definition definition;
    memcpy(&m_definition, &definition, sizeof(definition));
    m_definition.widget_identifier = screen_definition_name;
    clear_display_groups();
    if (screen_definition_index != -1)
    {
        const s_screen_widget_definition *screen_definition =
            (const s_screen_widget_definition *)((cache_file_tag_instance *)global_tag_instances)[(unsigned short)screen_definition_index]
                .definition;
        bool require_nonzero_bounds = false;
        if (screen_definition->template_reference.index != -1)
        {
            const s_screen_widget_definition *parent_definition =
                (const s_screen_widget_definition *)((cache_file_tag_instance *)global_tag_instances)[(unsigned short)screen_definition->template_reference.index]
                    .definition;
            add_definition_fields(parent_definition, false);
            require_nonzero_bounds = true;
        }
        add_definition_fields(screen_definition, require_nonzero_bounds);
    }
    m_name = m_definition.widget_identifier;
    gui_screen_widget_reposition_for_splitscreen(this);
    create_and_add_child_widgets_from_definition(&m_definition);
}


static __forceinline bool c_gui_screen_widget_group_widget_loaded_on_initialization(const s_group_widget_block *group)
{
    bool result = false;
    if ((group->override_definition.core.flags & FLAG(s_list_widget_definition::_submenu_list_bit)) != 0)
        result = true;
    else if (group->widget_template_reference.index != -1)
        result = (((const s_group_widget_definition *)((cache_file_tag_instance *)global_tag_instances)[(unsigned short)group->widget_template_reference.index]
            .definition)->core.flags & FLAG(s_list_widget_definition::_submenu_list_bit)) != 0;
    return result;
}

// @address 0x49cff0 ?dispose_child_screens@c_gui_screen_widget@@QAAXXZ
void c_gui_screen_widget::dispose_child_screens()
{
    bool disposed_screen;
    do
    {
        disposed_screen = false;
        for (c_gui_widget *child = m_children.get_value(); child != 0; child = child->m_next.get_value())
        {
            if (child->m_type == _gui_screen)
            {
                window_manager_get()->dispose_screen((c_gui_screen_widget *)child);
                disposed_screen = true;
                break;
            }
        }
    } while (disposed_screen);
}

void c_gui_screen_widget::set_initial_focused_widget()
{
    if (m_initial_focused_widget != -1)
    {
        c_gui_widget *widget = get_child_list_widget(m_initial_focused_widget);
        if (widget != 0 && widget->m_type == _gui_list)
        {
            c_gui_list_widget *list = (c_gui_list_widget *)widget;
            if (m_initial_focused_widget_column_name == -1)
            {
                (this)->transfer_focus_to_list(list, m_initial_focused_widget_element_handle, false, false);
            }
            else
            {
                c_gui_data *data = list->get_data();
                if (data != 0)
                {
                    for (long element_handle = data->get_first_element_handle(); element_handle != -1;
                         element_handle = data->get_next_element_handle(element_handle))
                    {
                        long value = -1;
                        if (data->get_string_id_value(element_handle, m_initial_focused_widget_column_name, &value) && value == m_initial_focused_widget_column_value)
                        {
                            (this)
                                ->transfer_focus_to_list(
                                    (c_gui_list_widget *)widget, element_handle, false, false);
                            break;
                        }
                    }
                }
            }
        }
    }
    else
    {
        c_gui_widget *widget = this->get_deepest_widget_that_can_receive_focus();
        this->transfer_focus_without_animations(widget != 0 ? widget : (c_gui_widget *)this, false, false);
    }
}

// @address 0x49d370 ?process_message@c_gui_screen_widget@@UAA_NPBVc_message@@@Z
bool c_gui_screen_widget::process_message(const c_message *message)
{
    bool result = false;
    e_ui_message_type message_type = message->get_type();
    if (message_type != _message_type_controller_input)
    {
        if (message_type == _message_type_dialog_result)
            return handle_dialog_result((const c_dialog_result_message *)message);
    }
    else
    {
        const c_controller_input_message *input_message = (const c_controller_input_message *)message;
        bool handled = handle_controller_input_message(input_message);
        if (handled)
            window_manager_play_controller_sound(m_definition.sound_override_reference_index, input_message->get_event_type(), input_message->get_component());
        result = handled;
    }
    return result;
}

// @address 0x49d400 ?handle_controller_input_message@c_gui_screen_widget@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_widget::handle_controller_input_message(const c_controller_input_message *message)
{
    bool handled = false;
    c_gui_screen_widget *screen = this;
    c_gui_widget *focused = screen->get_focused_widget();
    if (!handled && focused)
    {
        switch (message->get_event_type())
        {
        case _event_type_tab_up: case _event_type_tab_left: case _event_type_tab_down: case _event_type_tab_right:
            {
                bool result = false;
                c_gui_widget *tab = screen->get_focused_widget();
                if (tab)
                    result = tab->handle_tab(message);
                else
                    result = false;
                handled = result;
            }
            break;
        case _event_type_alt_stick_up: case _event_type_alt_stick_left: case _event_type_alt_stick_down: case _event_type_alt_stick_right:
            handled = gui_screen_widget_handle_controller_alt_stick_attempt(this, message);
            break;
        case _event_type_alt_tab_up: case _event_type_alt_tab_left: case _event_type_alt_tab_down: case _event_type_alt_tab_right:
            {
                bool result = false;
                c_gui_widget *tab = screen->get_focused_widget();
                if (tab)
                    result = tab->handle_alt_tab(message);
                else
                    result = false;
                handled = result;
            }
            break;
        case _event_type_button_press:
            switch (message->get_component())
            {
            case _controller_component_button_a:
                handled = focused->handle_widget_selected();
                handled |= screen->handle_focused_widget_selected(message, focused);
                break;
            case _controller_component_button_b:
                if (focused != screen)
                    handled = focused->handle_widget_back_out();
                break;
            case _controller_component_button_left_trigger:
            case _controller_component_button_right_trigger:
                {
                    bool result = false;
                    c_gui_widget *tab = screen->get_focused_widget();
                    if (tab)
                        result = tab->handle_tab(message);
                    else
                        result = false;
                    handled = result;
                }
                break;
            }
            break;
        }
    }
    if (!handled)
    {
        switch (message->get_event_type())
        {
        case _event_type_button_press:
            switch (message->get_component())
            {
            case _controller_component_button_b:
                if (!(screen->get_core_definition()->flags & FLAG(s_list_widget_definition::_submenu_list_bit)))
                {
                    screen->transition_out_with_transition_type(_transition_out_back_out, _screen_transition_type_normal);
                    handled = true;
                }
                break;
            }
            break;
        }
    }
    return handled;
}

// 0x486340

// @address 0x49d610 gui_screen_widget_handle_controller_alt_stick_attempt
extern "C" bool gui_screen_widget_handle_controller_alt_stick_attempt(c_gui_screen_widget *screen, const c_controller_input_message *message)
{
    c_gui_widget *widget = screen->m_suppress_focus ? 0 : (c_gui_widget *)screen->m_current_focused_widget;
    for (; widget != 0; widget = widget->m_parent.get_value())
    {
        c_gui_model_widget *model = (c_gui_model_widget *)gui_widget_get_first_child_widget_by_type(widget, _gui_model);
        if (model != 0)
        {
            float x = 0.0f;
            float y = 0.0f;
            switch (message->get_event_type())
            {
            case _event_type_alt_stick_up: y = -1.0f; break;
            case _event_type_alt_stick_left: x = -1.0f; break;
            case _event_type_alt_stick_down: y = 1.0f; break;
            case _event_type_alt_stick_right: x = 1.0f; break;
            }
            model->handle_camera_input(x, y);
        }
    }
    return false;
}

// @address 0x49d718 ?handle_dialog_result@c_gui_screen_widget@@UAA_NPBVc_dialog_result_message@@@Z
bool c_gui_screen_widget::handle_dialog_result(const c_dialog_result_message *message)
{
    bool result = false;
    if (message->m_dialog_name == _string_id_gui_dialog__need_to_select_storage_device_to_save) {
        if (message->m_dialog_result == _gui_dialog_choice_first) {
            content_catalogue_display_device_selection_guide_interface(message->m_controller);
        }
        result = true;
    }
    return result;
}

// @address 0x49d768 ?handle_focused_widget_selected@c_gui_screen_widget@@UAA_NPBVc_controller_input_message@@PAVc_gui_widget@@@Z

bool c_gui_screen_widget::handle_focused_widget_selected(const c_controller_input_message *message, c_gui_widget *widget)
{
    bool result = false;
    if (message != 0 && message->get_event_type() == _event_type_button_press && message->get_component() == _controller_component_button_a)
    {
        c_gui_list_widget *list = gui_widget_get_parent_list(widget);
        c_gui_list_item_widget *list_item = widget->m_type == _gui_list_item ? (c_gui_list_item_widget *)widget : 0;
        if (list != 0 && list_item != 0)
        {
            if (list_item->get_enabled())
            {
                c_gui_data *data = (list)->get_data();
                if (data != 0)
                {
                    result = handle_list_item_chosen(message, list->get_name(), list_item, data);
                }
            }
            else
            {
                ::user_interface_play_sound(_ui_global_sound_effect_failure, m_definition.sound_override_reference_index);
            }
        }
    }
    return result;
}

void c_gui_screen_widget::submenu_invoked(c_gui_list_widget *submenu_widget)
{
}

e_window_index c_gui_screen_widget::get_render_window()
{
    return window_manager_get()->get_render_window_for_screen(this);
}

c_gui_data *c_gui_screen_widget::get_data(long name, long *datasource_index)
{
    return find_data(name, datasource_index);
}

// 0x486668
// @address 0x49d938 ?transfer_focus_without_animations@c_gui_screen_widget@@QAAXPAVc_gui_widget@@_N1@Z
void c_gui_screen_widget::transfer_focus_without_animations(c_gui_widget *new_focused_widget, bool play_received_animation, bool play_lost_animation)
{
    if (!new_focused_widget->can_receive_focus())
        return;
    c_gui_widget *previous = (c_gui_widget *)m_current_focused_widget;
    if (play_received_animation)
        new_focused_widget->start_animation_at_time(_control_received_focus, 0xffffffff, true);
    if (previous != 0 && play_lost_animation)
        previous->start_animation_at_time(_control_lost_focus, 0xffffffff, true);
    m_current_focused_widget = new_focused_widget;
}

// 0x486700

static __forceinline c_gui_widget *c_gui_screen_widget_next_list_item(c_gui_widget *item)
{
    c_gui_widget *next = gui_widget_get_next_widget_of_type(item, _gui_list_item);
    if (next != 0 && next->get_element_handle() == -1)
        next = 0;
    return next;
}

// @address 0x49d9d0 ?transfer_focus_to_list@c_gui_screen_widget@@QAAXPAVc_gui_list_widget@@J_N1@Z
void c_gui_screen_widget::transfer_focus_to_list(class c_gui_list_widget * list_widget, long element_handle, bool play_received_animation, bool play_lost_animation)
{
    c_gui_data *data = (list_widget)->get_data();
    if (data == 0)
        return;
    bool found = false;
    long handle;
    for (handle = data->get_first_element_handle(); handle != -1; handle = data->get_next_element_handle(handle))
    {
        if (handle == element_handle)
        {
            found = true;
            break;
        }
    }
    if (!found)
        element_handle = data->get_first_element_handle();
    if (element_handle == -1)
        return;
    long index = 0;
    for (handle = data->get_first_element_handle(); handle != -1 && handle != element_handle; handle = data->get_next_element_handle(handle))
        index++;
    list_widget->set_focused_item_index(index, false);
    long focused = (list_widget)->get_focused_element_handle();
    for (c_gui_widget *item = gui_widget_get_first_child_widget_by_type((c_gui_widget *)list_widget, _gui_list_item); item != 0; item = c_gui_screen_widget_next_list_item(item))
    {
        if (focused == item->get_element_handle())
        {
            this->transfer_focus_without_animations(item, play_received_animation, play_lost_animation);
            return;
        }
    }
}

bool c_gui_screen_widget::transitioning_in()
{
    bool result = (m_animated_state.state_flags & (1ui64 << 7)) != 0
        || (m_animated_state.state_flags & (1ui64 << 9)) != 0
        || (m_animated_state.state_flags & (1ui64 << 10)) != 0
        || (m_animated_state.state_flags & (1ui64 << 11)) != 0
        || (m_animated_state.state_flags & (1ui64 << 32)) != 0
        || (m_animated_state.state_flags & (1ui64 << 34)) != 0;
    return result;
}

bool c_gui_screen_widget::transitioning_out()
{
    bool result = (m_animated_state.state_flags & (1ui64 << 6)) != 0
        || (m_animated_state.state_flags & (1ui64 << 8)) != 0
        || (m_animated_state.state_flags & (1ui64 << 12)) != 0
        || (m_animated_state.state_flags & (1ui64 << 13)) != 0
        || (m_animated_state.state_flags & (1ui64 << 33)) != 0
        || (m_animated_state.state_flags & (1ui64 << 35)) != 0;
    return result;
}


// @address 0x49dc58 ?transition_out_with_transition_type@c_gui_screen_widget@@UAAXJW4e_screen_transition_type@@@Z
void c_gui_screen_widget::transition_out_with_transition_type(long transition_out, e_screen_transition_type transition_type)
{
    window_manager_begin_transition_out(window_manager_get(), this, transition_type);
}

bool c_gui_screen_widget::get_string_by_string_id(long string_identifier, c_static_wchar_string<1024> *buffer)
{
#if !defined(_XBOX) || defined(__clang__)
    if (string_identifier == _string_id_gui__marketplace) // Media > Marketplace
    {
        buffer->set(L"Blam Network");
        return true;
    }
#endif
    bool result = false;
    if (string_identifier != _string_id_empty_string && string_identifier != -1 && m_definition.string_list_tag_reference_index != -1)
    {
        string_list_get_interface_string(m_definition.string_list_tag_reference_index, string_identifier, buffer);
        result = true;
    }
    return result;
}

// @address 0x49dcb8 ?set_text_widget_string_id@c_gui_screen_widget@@QAAXJJ@Z
void c_gui_screen_widget::set_text_widget_string_id(long widget_name, long widget_text)
{
    c_gui_text_widget *text_widget = get_child_text_widget(widget_name);
    if (text_widget != 0)
        text_widget->set_text_from_string_id(this, widget_text);
}

// @address 0x49dd18 gui_screen_widget_set_text_widget_text
extern "C" void gui_screen_widget_set_text_widget_text(c_gui_screen_widget *screen, long widget_name, const wchar_t *widget_text)
{
    c_gui_text_widget *text_widget = screen->get_child_text_widget(widget_name);
    if (text_widget != 0)
        text_widget->set_text(widget_text);
}

// @address 0x49dd68 ?set_text_widget_text_from_datasource@c_gui_screen_widget@@QAAXJJJJ@Z
void c_gui_screen_widget::set_text_widget_text_from_datasource(long text_widget_name, long datasource_name, long element_handle, long column_name)
{
    c_gui_text_widget *text_widget = get_child_text_widget(_string_id_global__description);
    c_gui_data *data = find_data(datasource_name, 0);
    if (data != 0 && text_widget != 0)
    {
        c_static_wchar_string<1024> string;
        if (data->get_text_value(element_handle, column_name, &string) && string.length() > 0)
            text_widget->set_text(string.get_string());
        else
            text_widget->set_text(L" ");
    }
}

// @address 0x49de70 ?set_text_widget_string_id_from_datasource@c_gui_screen_widget@@QAAXJJJJ@Z
void c_gui_screen_widget::set_text_widget_string_id_from_datasource(long text_widget_name, long datasource_name, long element_handle, long column_name)
{
    c_gui_text_widget *text_widget = get_child_text_widget(text_widget_name);
    long string_id;
    c_gui_data *data = find_data(datasource_name, 0);
    if (data != 0 && text_widget != 0)
    {
        if (data->get_string_id_value(element_handle, column_name, &string_id) && string_id != -1)
            text_widget->set_text_from_string_id(this, string_id);
        else
            text_widget->set_text(L" ");
    }
}

// Rebuilds the datasource children from the widget's tag entries.
void c_gui_screen_widget::initialize_datasource()
{
    dispose_datasource();
    for (long i = 0; i < m_definition.datasource_blocks.count; i++)
    {
        const s_tag_reference &datasource = ((s_tag_reference *)m_definition.datasource_blocks.address)[i];
        long handle = datasource.index;
        if (handle == -1)
            continue;
        long *definition = (long *)((cache_file_tag_instance *)global_tag_instances)[(unsigned short)handle].definition;
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_tag_datasource), 0, 0);
        if (memory != 0)
        {
            c_gui_tag_datasource *child = new (memory) c_gui_tag_datasource(handle);
            long value = (*definition == -1 || *definition == 0) ? m_name : *definition;
            if (child->initialize(value))
            {
                m_datasource[m_datasource_count] = child;
                m_datasource_count++;
            }
            else
            {
                child->~c_gui_tag_datasource();
                user_interface_free(child);
            }
        }
    }
}
// Disposes, destroys and frees every child, then empties the list.
// @address 0x49c698 ?dispose_datasource@c_gui_screen_widget@@AAAXXZ
void c_gui_screen_widget::dispose_datasource()
{
  c_gui_screen_widget *owner = this;
  for (long i = 0; i < owner->m_datasource_count; i++) {
    if (owner->m_datasource[i] != 0) {
      owner->m_datasource[i]->dispose();
      c_gui_data *child = owner->m_datasource[i];
      child->~c_gui_data();
      user_interface_free(child);
      owner->m_datasource[i] = 0;
    }
  }
  owner->m_datasource_count = 0;
}

// @address 0x49c600 ?dispose@c_gui_screen_widget@@UAAXXZ
void c_gui_screen_widget::dispose()
{
    this->c_gui_widget::dispose();
    if (m_render_data.render_data_buffer != 0)
        user_interface_free(m_render_data.render_data_buffer);
    dispose_datasource();
    for (long i = 0; i < m_game_tag_parser_count; ++i)
    {
        user_interface_text_parser_unregister(m_game_tag_parsers[i], m_screen_index);
        c_game_tag_parser *parser = m_game_tag_parsers[i];
        parser->~c_game_tag_parser();
        user_interface_free(parser);
        m_game_tag_parsers[i] = 0;
    }
    m_game_tag_parser_count = 0;
}

// @address 0x49c830 ?post_initialize@c_gui_screen_widget@@UAAXXZ
void c_gui_screen_widget::post_initialize()
{
    set_initial_focused_widget();
    long script_index = m_definition.script_index;
    if (script_index != -1)
    {
        c_window_manager *window_manager = window_manager_get();
        if (window_manager->m_hs_thread_index != -1)
        {
            if (datum_try_and_get_inline(g_hs_thread_tracking_data, window_manager->m_hs_thread_index))
                hs_thread_delete(window_manager->m_hs_thread_index, false);
            window_manager->m_hs_thread_index = -1;
        }
        // match: 0x49c830: the script type is read sign-extended; hs.h stores it unsigned.
        window_manager->m_hs_thread_index = hs_runtime_script_begin(script_index,
            (e_hs_script_type)(short)((hs_script *)global_scenario->hs_scripts.address)[script_index].script_type,
            _hs_thread_type_script);
    }
    this->c_gui_widget::post_initialize();
}

__forceinline c_gui_group_widget *c_gui_screen_widget::load_display_group_inline(
    const s_runtime_screen_widget_definition *definition, e_display_group_type group_type, long group)
{
    c_gui_group_widget *result = 0;
    do
    {
        if (group_type == _display_group_type_default)
        {
            if (group < 0 || group >= definition->group_blocks.count)
                break;
            s_group_widget_block *block = &((s_group_widget_block *)definition->group_blocks.address)[group];
            c_gui_group_widget *group_widget = create_group_widget(&block->override_definition);
            if (group_widget != 0)
            {
                gui_widget_add_child_widget((c_gui_widget *)this, (c_gui_widget *)group_widget);
                group_widget->initialize(block, true);
            }
            result = group_widget;
        }
        else if (group_type == _display_group_type_button_key)
        {
            if (group < 0 || group >= definition->button_key_blocks.count)
                break;
            s_button_key_block *block = &((s_button_key_block *)definition->button_key_blocks.address)[group];
            const s_button_key_definition *tag_definition =
                (const s_button_key_definition *)((cache_file_tag_instance *)global_tag_instances)[(unsigned short)block->button_key_reference.index].definition;
            c_gui_group_widget *button_key_widget = 0;
            if (tag_definition != 0)
            {
                button_key_widget = create_button_key_widget(tag_definition);
                if (button_key_widget != 0)
                {
                    gui_widget_add_child_widget((c_gui_widget *)this, (c_gui_widget *)button_key_widget);
                    ((c_gui_button_key_widget *)button_key_widget)->initialize(block, true);
                }
            }
            result = button_key_widget;
        }
    } while (0);
    return result;
}

// @address 0x49c910 ?load_display_group@c_gui_screen_widget@@AAAPAVc_gui_group_widget@@PBUs_runtime_screen_widget_definition@@W4e_display_group_type@1@J@Z
c_gui_group_widget *c_gui_screen_widget::load_display_group(const s_runtime_screen_widget_definition *definition, e_display_group_type group_type, long group)
{
    return load_display_group_inline(definition, group_type, group);
}

// 0x485758

static __forceinline long c_gui_screen_widget_find_display_group_index(c_gui_screen_widget *screen, long type, long name)
{
    long result = -1;
    if (type == c_gui_screen_widget::_display_group_type_default)
    {
        for (long i = 0; i < screen->m_definition.group_blocks.count; i++)
        {
            s_group_widget_block *block = &((s_group_widget_block *)screen->m_definition.group_blocks.address)[i];
            if (block->override_definition.core.widget_identifier == name)
            {
                result = i;
                break;
            }
        }
    }
    else if (type == c_gui_screen_widget::_display_group_type_button_key)
    {
        for (long i = 0; i < screen->m_definition.button_key_blocks.count; i++)
        {
            s_tag_reference *reference = &(
                (s_tag_reference *)screen->m_definition.button_key_blocks.address)[i];
            if (reference->index != -1)
            {
                s_core_widget_definition *definition = (s_core_widget_definition *)((
                    cache_file_tag_instance *)global_tag_instances)[(unsigned short)reference->index]
                                                                              .definition;
                if (definition->widget_identifier == name)
                {
                    result = i;
                    break;
                }
            }
        }
    }
    return result;
}

// @address 0x49ca28 gui_screen_widget_load_display_group_by_name
extern "C" void gui_screen_widget_load_display_group_by_name(c_gui_screen_widget *screen, long type, long name)
{
    long index = c_gui_screen_widget_find_display_group_index(screen, type, name);
    if (index == -1)
        return;
    if (index != screen->m_current_display_group_indices[type])
    {
        screen->dispose_display_group(screen->m_previous_display_group_widgets[type]);
        screen->m_previous_display_group_widgets[type] = screen->m_current_display_group_widgets[type];
        screen->m_current_display_group_widgets[type] = 0;
        if (screen->m_previous_display_group_widgets[type])
            screen->m_previous_display_group_widgets[type]->start_animation_at_time(_list_display_group_transition_out, 0xffffffff, true);
        screen->m_current_display_group_widgets[type] = screen->load_display_group(
            &screen->m_definition, (c_gui_screen_widget::e_display_group_type)type, index);
        if (screen->m_current_display_group_widgets[type])
        {
            screen->m_current_display_group_indices[type] = index;
            screen->m_current_display_group_widgets[type]->post_initialize();
            screen->m_current_display_group_widgets[type]->start_animation_at_time(_list_display_group_transition_in, 0xffffffff, true);
        }
        screen->m_current_display_group_indices[type] = index;
    }
}

// @address 0x49cba8 ?dispose_display_group@c_gui_screen_widget@@AAAXPAVc_gui_group_widget@@@Z
void c_gui_screen_widget::dispose_display_group(c_gui_group_widget *group_to_dispose)
{
    if (group_to_dispose == 0)
        return;
    bool within_focus_chain = group_to_dispose->within_focus_chain();
    for (long group_index = 0; group_index < k_display_group_type_count; ++group_index)
    {
        if (group_to_dispose == m_previous_display_group_widgets[group_index])
            m_previous_display_group_widgets[group_index] = 0;
        if (group_to_dispose == m_current_display_group_widgets[group_index])
        {
            m_current_display_group_widgets[group_index] = 0;
            m_current_display_group_indices[group_index] = -1;
        }
    }
    gui_widget_remove_child_widget((c_gui_widget *)this, (c_gui_widget *)group_to_dispose);
    group_to_dispose->dispose();
    group_to_dispose->~c_gui_group_widget();
    user_interface_free(group_to_dispose);
    if (within_focus_chain)
    {
        m_current_focused_widget = 0;
        set_initial_focused_widget();
    }
}

// @address 0x49cde0 ?create_and_add_child_widgets_from_definition@c_gui_screen_widget@@AAAXPAUs_runtime_screen_widget_definition@@@Z
void c_gui_screen_widget::create_and_add_child_widgets_from_definition(s_runtime_screen_widget_definition *definition)
{
    for (long group_index = 0; group_index < definition->group_blocks.count; ++group_index)
    {
        s_group_widget_block *block = &((s_group_widget_block *)definition->group_blocks.address)[group_index];
        if (!c_gui_screen_widget_group_widget_loaded_on_initialization(block))
            load_display_group_inline(definition, _display_group_type_default, group_index);
    }
    for (long button_index = 0; button_index < definition->button_key_blocks.count; ++button_index)
    {
        s_button_key_block *block = &((s_button_key_block *)definition->button_key_blocks.address)[button_index];
        if (block->button_key_reference.index == -1)
            continue;
        const s_core_widget_definition *tag_definition = (const s_core_widget_definition *)((cache_file_tag_instance *)global_tag_instances)
            [(unsigned short)block->button_key_reference.index].definition;
        if (!(((tag_definition->flags & FLAG(s_list_widget_definition::_submenu_list_bit)) != 0 && definition->initial_button_key_name == 0)
              || tag_definition->widget_identifier == definition->initial_button_key_name))
            continue;
        c_gui_group_widget *button_key_widget = load_display_group_inline(definition, _display_group_type_button_key, button_index);
        m_current_display_group_widgets[_display_group_type_button_key] = button_key_widget;
        m_current_display_group_indices[_display_group_type_button_key] = button_index;
        if (button_key_widget != 0)
            definition->initial_button_key_name = button_key_widget->m_name;
        break;
    }
}

// @address 0x49d300 ?post_update@c_gui_screen_widget@@AAAXXZ
void c_gui_screen_widget::post_update()
{
    for (long i = 0; i < k_display_group_type_count; ++i)
    {
        c_gui_group_widget *previous = m_previous_display_group_widgets[i];
        if (previous != 0 && previous->get_dispose_as_display_group())
            dispose_display_group(previous);
        c_gui_group_widget *current = m_current_display_group_widgets[i];
        if (current != 0 && current->get_dispose_as_display_group())
            dispose_display_group(current);
    }
}

long c_gui_screen_widget::get_constants_datasource_integer(long constant_name)
{
    long result = -1;
    c_gui_data *data = find_data(_string_id_gui__constants, 0);
    if (data)
    {
        for (long element_handle = data->get_first_element_handle(); element_handle != -1;
             element_handle = data->get_next_element_handle(element_handle))
        {
            long element_name = -1;
            if (data->get_string_id_value(element_handle, _string_id_global__name, &element_name) && element_name == constant_name)
            {
                long value = -1;
                if (data->get_integer_value(element_handle, _string_id_global__value, &value))
                {
                    result = value;
                    break;
                }
            }
        }
    }
    return result;
}

// 0x486dd8
// @address 0x50cf8 ??_7c_gui_data_array_test@@6B@
// @address 0x4b84e0 ??_Gc_gui_data_array_test@@UAAPAXI@Z
// @address 0x4b85e0 ?get_column_names@c_gui_data_array_test@@UAAXQAJPAJ@Z

// @address 0x49e0a8 ?initialize_datasource@c_gui_screen_codeless_widget@@UAAXXZ
void c_gui_screen_codeless_widget::initialize_datasource()
{
    c_gui_screen_codeless_widget *owner = this;
    ((c_gui_screen_widget *)owner)->c_gui_screen_widget::initialize_datasource();
    if (owner->m_datasource_count == 0) {
        void *memory = user_interface_malloc_tracked(sizeof(c_gui_data_array_test), 0, 0);
        c_gui_data_array_test *data = memory ? new (memory) c_gui_data_array_test() : 0;
        if (data) {
            if (data->initialize(owner->m_name)) {
                for (long i = 0; i < data->get_maximum_item_count(); ++i) {
                    long handle = data->add_element();
                    struct { short first; short second; } value;
                    value.second = 12345;
                    data->set_element(handle, &value, 4);
                }
                owner->m_datasource[owner->m_datasource_count] = (c_gui_data *)data;
                owner->m_datasource_count++;
            } else {
                data->~c_gui_data_array_test();
                user_interface_free(data);
            }
        }
    }
}

void c_gui_screen_widget::add_game_tag_parser(c_game_tag_parser *game_tag_parser)
{
    if (game_tag_parser != 0 && (unsigned long)m_game_tag_parser_count < 20)
    {
        g_parse_manager.register_parser(game_tag_parser, m_screen_index);
        m_game_tag_parsers[m_game_tag_parser_count] = game_tag_parser;
        m_game_tag_parser_count++;
    }
}

// @address 0x53568 ??_7c_settings_camera_sidebar_items_datasource@@6B@
// @address 0x5040a8 ??_Gc_settings_camera_sidebar_items_datasource@@UAAPAXI@Z
// @address 0x5040a8 ??_Ec_settings_camera_sidebar_items_datasource@@UAAPAXI@Z

// @address 0x4d1068 ?get_column_names@c_settings_camera_sidebar_items_datasource@@UAAXQAJPAJ@Z
void c_settings_camera_sidebar_items_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_global__value;
    ++*column_count;
}

// @address 0x4d5d78 ?get_string_id_value@c_settings_camera_sidebar_items_datasource@@UAA_NJJPAJ@Z
bool c_settings_camera_sidebar_items_datasource::get_string_id_value(long element_handle, long value_name, long *out)
{
    if (element_handle != -1 && (value_name == _string_id_global__value || value_name == _string_id_global__description)) {
        long found = -1;
        if (m_base_datasource->get_string_id_value(element_handle, _string_id_global__name, &found)) {
            c_gui_screen_widget *list = screen;
            int i;
            int count = list->m_datasource_count;
            for (i = 0; i < count; i++) {
                if (list->m_datasource[i]->m_name == found) {
                    c_gui_data *item = list->m_datasource[i];
                    if (item) {
                        int expect = -1;
                        int k;
                        switch (found) {
                        case _string_id_gui__camera_horizontal_inversion: expect = m_player_profile->m_camera.attached_horizontal; break;
                        case _string_id_gui__camera_panning: expect = m_player_profile->m_camera.panning; break;
                        case _string_id_gui__camera_look_sensitivity: expect = m_player_profile->m_camera.look_sensitivity; break;
                        case _string_id_gui__camera_speed: expect = m_player_profile->m_camera.flying_movement; break;
                        case _string_id_gui__camera_thrust: expect = m_player_profile->m_camera.flying_thrust; break;
                        }
                        k = item->get_first_element_handle();
                        while (k != -1) {
                            long value = -1;
                            if (item->get_integer_value(k, _string_id_global__value, &value) && value == expect) {
                                long result = -1;
                                if (item->get_string_id_value(k, value_name == _string_id_global__value ? _string_id_global__name : _string_id_global__description, &result))
                                    *out = result;
                                return 1;
                            }
                            k = item->get_next_element_handle(k);
                        }
                    }
                    return 1;
                }
            }
        }
        return 1;
    }
    return m_base_datasource->get_string_id_value(element_handle, value_name, out);
}

// @address 0x4d6038 ?initialize_datasource@c_start_menu_settings_camera@@UAAXXZ
void c_start_menu_settings_camera::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
    unsigned int controller = get_any_responding_controller();
    if (controller <= _controller3 && ((c_controller_interface *)&controller_globals().controller[controller])->in_use()) {
        long index = -1;
        c_gui_data *widget = get_data(_string_id_gui__sidebar_items, &index);
        if (widget != 0) {
            void *memory = user_interface_malloc_tracked(sizeof(c_settings_camera_sidebar_items_datasource), 0, 0);
            if (memory != 0) {
                c_settings_camera_sidebar_items_datasource *datasource = new (memory) c_settings_camera_sidebar_items_datasource(
                    widget, controller_globals().controller[controller].get_player_profile_interface(), this);
                if (datasource->initialize()) {
                    add_datasource(datasource);
                    return;
                }
                datasource->~c_settings_camera_sidebar_items_datasource();
                user_interface_free(datasource);
            }
        }
    }
}


// @address 0x4d6710 ?get_string_id_value@c_alternate_controller_datasource@@UAA_NJJPAJ@Z
bool c_alternate_controller_datasource::get_string_id_value(long index, long id, long *out)
{
    if (index == -1 || (id != _string_id_global__value && id != _string_id_global__description))
        return m_base_datasource->get_string_id_value(index, id, out);
    long found = -1;
    if (!m_base_datasource->get_string_id_value(index, _string_id_global__name, &found))
        return true;
    c_gui_screen_widget *screen = m_screen;
    for (long i = 0; i < screen->m_datasource_count; i++)
    {
        if (screen->m_datasource[i]->get_name() == found)
        {
            c_gui_data *item = screen->m_datasource[i];
            if (item != 0)
            {
                long expect = -1;
                switch (found)
                {
                case _string_id_gui__display_subtitles: expect = global_preferences_get_subtitle_setting(m_profile); break;
                case _string_id_gui__display_brightness: expect = global_preferences_get_display_brightness(); break;
                }
                for (long element = item->get_first_element_handle(); element != -1; element = item->get_next_element_handle(element))
                {
                    long value = -1;
                    if (item->get_integer_value(element, _string_id_global__value, &value) && value == expect)
                    {
                        long result = -1;
                        if (item->get_string_id_value(element, id == _string_id_global__value ? _string_id_global__name : _string_id_global__description, &result))
                            *out = result;
                        return true;
                    }
                }
            }
            return true;
        }
    }
    return true;
}

// @address 0x535d8 k_focused_item_tag_text
// @rdata 0x820535d8..0x82053614
extern "C" {
const wchar_t k_focused_item_tag_text[] = {
    '<', 'd', 'i', 's', 'p', 'l', 'a', 'y', '_', 's', 'e', 't', 't', 'i', 'n', 'g', '_',
    'd', 'e', 's', 'c', 'r', 'i', 'p', 't', 'i', 'o', 'n', 0, 0
};
}
// @rdata-end

// @address 0x4d68f8 ?initialize@c_start_menu_settings_display@@UAAXXZ
void c_start_menu_settings_display::initialize()
{
    c_gui_screen_widget::initialize();
    c_game_tag_parser *result_parser;
    void *memory = user_interface_malloc_tracked(sizeof(c_magic_string_game_tag_parser), 0, 0);
    if (memory != 0) {
        result_parser = new (memory) c_magic_string_game_tag_parser(
            k_focused_item_tag_text, this, parse_xml_display_setting_description);
    } else {
        result_parser = 0;
    }
    add_game_tag_parser(result_parser);
}




// @address 0x4d6ea0 parse_xml_display_setting_description
extern "C" bool parse_xml_display_setting_description(void *context, wchar_t *buffer, long buffer_length)
{
    c_gui_screen_widget *self = (c_gui_screen_widget *)context;
    long value;
    bool success = false;
    c_gui_widget *other;
    if (!self->m_suppress_focus)
    {
        c_gui_widget *candidate = *(c_gui_widget **)&self->m_current_focused_widget;
        if (candidate)
            other = gui_widget_get_parent_list(candidate);
        else
            other = 0;
    }
    else
    {
        other = 0;
    }
    c_gui_data *data;
    c_gui_list_widget *list = self->get_child_list_widget(_string_id_gui__sidebar);
    if (list != 0)
        data = (list)->get_data();
    else
        data = 0;
    do
    {
        if (other == list && data != 0)
        {
            if (!data->get_string_id_value((list)->get_focused_element_handle(), _string_id_global__description, &value))
                break;
        }
        else
        {
            c_gui_data *focused_data = 0;
            long handle = -1;
            c_gui_list_widget *primary = self->get_child_list_widget(_string_id_gui__display_subtitles);
            c_gui_list_widget *secondary = self->get_child_list_widget(_string_id_gui__display_brightness);
            if (primary != 0 && primary->within_focus_chain())
            {
                focused_data = (primary)->get_data();
                handle = (primary)->get_focused_element_handle();
            }
            else if (secondary != 0 && secondary->within_focus_chain())
            {
                focused_data = (secondary)->get_data();
                handle = (secondary)->get_focused_element_handle();
            }
            if (focused_data == 0 || handle == -1)
                break;
            if (!focused_data->get_string_id_value(handle, _string_id_global__description, &value))
                break;
        }
        if (value != -1)
        {
            c_static_wchar_string<1024> text;
            if (self->get_string_by_string_id(value, &text))
            {
                unsigned int length = buffer_length;
                if (length > 0x400)
                    length = 0x400;
                ustrnzcpy(buffer, text.get_string(), length);
                success = true;
            }
        }
    } while (0);
    return success;
}
// @address 0x536e8 ??_7c_alternate_controller_datasource@@6B@
// @address 0x5040a8 ??_Gc_alternate_controller_datasource@@UAAPAXI@Z
// @address 0x5040a8 ??_Ec_alternate_controller_datasource@@UAAPAXI@Z

// @address 0x4d1068 ?get_column_names@c_alternate_controller_datasource@@UAAXQAJPAJ@Z
void c_alternate_controller_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_global__value;
    ++*column_count;
}

// @address 0x4d6980 ?initialize_datasource@c_start_menu_settings_display@@UAAXXZ
void c_start_menu_settings_display::initialize_datasource()
{
    c_gui_screen_widget::initialize_datasource();
    unsigned int controller = get_any_responding_controller();
    if (controller <= _controller3 && ((c_controller_interface *)&controller_globals().controller[controller])->in_use()) {
        long index = -1;
        c_gui_data *widget = get_data(_string_id_gui__sidebar_items, &index);
        if (widget != 0) {
            void *memory = user_interface_malloc_tracked(sizeof(c_alternate_controller_datasource), 0, 0);
            if (memory != 0) {
                c_alternate_controller_datasource *datasource = new (memory) c_alternate_controller_datasource(
                    widget, controller_globals().controller[controller].get_player_profile_interface(), this);
                if (datasource->initialize()) {
                    add_datasource(datasource);
                    return;
                }
                datasource->~c_alternate_controller_datasource();
                user_interface_free(datasource);
            }
        }
    }
}


// @address 0x4d6a98 ?dispose@c_start_menu_settings_display@@UAAXXZ
void c_start_menu_settings_display::dispose()
{
    c_gui_screen_widget::dispose();
    reset_brightness();
}

static __forceinline void c_gui_screen_widget_offset_real_rectangle2d(real_rectangle2d *rectangle, float dx, float dy)
{
    rectangle->x0 += dx;
    rectangle->y0 += dy;
    rectangle->x1 += dx;
    rectangle->y1 += dy;
}

// @address 0x49e250 gui_screen_widget_reposition_for_splitscreen
extern "C" void gui_screen_widget_reposition_for_splitscreen(c_gui_screen_widget *screen)
{
    if (screen->m_parent.get_value() != 0)
        return;
    e_window_index window = screen->get_render_window();
    if (window < 0 || window > 3)
        return;
    long player_count = players_get_active_user_count();
    if (player_count <= 1)
        return;
#if !defined(_XBOX) || defined(__clang__)
    if (splitscreen_full_height_view(player_count, window))
        return; // the view is the full height, with the single-player margins
#endif
    rectangle2d inset_render_bounds;
    rectangle2d render_bounds;
    interface_get_current_display_settings(0, 0, &render_bounds, &inset_render_bounds);
    long width = (render_bounds.x1 - render_bounds.x0) - (inset_render_bounds.x1 - inset_render_bounds.x0);
    long height = (render_bounds.y1 - render_bounds.y0) - (inset_render_bounds.y1 - inset_render_bounds.y0);
#if !defined(_XBOX) || defined(__clang__)
    // On a display that is not 16:9 the title-safe bounds are those of the centred 16:9 frame. The area outside that frame
    // is no margin of a split-screen view, which reaches the display's edges.
    long outside_width, outside_height;
    rasterizer_get_area_outside_widescreen_frame(&outside_width, &outside_height);
    width -= outside_width;
    height -= outside_height;
#endif
    float dy = (float)height * 0.25f;
    float dx = (float)width * 0.25f;
#if !defined(_XBOX) || defined(__clang__)
    // The margins are render pixels, and the widget bounds are authored units that are scaled to render pixels later.
    const real_vector2d scaling = interface_get_authoring_to_target_dimensions_scaling();
    dx /= scaling.i;
    dy /= scaling.j;
#endif
    if ((long)window >= (player_count >> 1))
        dy = -dy;
    float fx = 0.0f;
#if !defined(_XBOX) || defined(__clang__)
    if (splitscreen_side_by_side(player_count))
    {
        // Players 2 and 3 have the quarters on the right, player 2's above.
        fx = -dx;
        if (window == 1)
            dy = -dy;
    }
    else
#endif
    switch (player_count)
    {
    case 3:
        switch (window)
        {
        case _window1:
            fx = dx;
            break;
        case _window2:
            fx = -dx;
            break;
        }
        break;
    case 4:
        switch (window)
        {
        case _window0:
        case _window2:
            fx = dx;
            break;
        case _window1:
        case _window3:
            fx = -dx;
            break;
        }
        break;
    }
    c_gui_screen_widget_offset_real_rectangle2d(&screen->m_definition.runtime_bounds, fx, dy);
    c_gui_screen_widget_offset_real_rectangle2d(&screen->m_definition.authored_bounds, fx, dy);
}



// @address 0x49e418 gui_screen_widget_find_list_item
extern "C" c_gui_widget *gui_screen_widget_find_list_item(c_gui_widget *widget)
{
    c_gui_widget *result = 0;
    long value;
    c_gui_list_widget *list = widget->get_child_list_widget(_string_id_gui__lobby_list);
    if (list != 0)
    {
        c_gui_data *data = (list)->get_data();
        if (data != 0)
        {
            c_gui_widget *item = gui_widget_get_first_child_widget_by_type(list, _gui_list_item);
            if (item != 0)
            {
                do
                {
                    if (data->get_string_id_value(item->get_element_handle(), _string_id_global__name, &value) && value == _string_id_gui__start_game)
                    {
                        result = item;
                        break;
                    }
                    item = gui_widget_get_next_list_item_widget(item, true);
                } while (item != 0);
            }
        }
    }
    return result;
}
