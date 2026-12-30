// interfacelibxbox/gui_screen_game_options.obj: from the records 0x2659a8 0x4b92c0 0x4d31f0 0x4d3260 0x4d32e8 0x4d3340 0x4d33c0 0x4d3480 0x4d3660 0x4d36c0 0x4d3820 0x4d3878 0x4d3a98 0x4d3b80 0x4d3dc8 0x4d3e60 0x4d3f48 0x4d4150 0x4d42c0 0x4d4430 0x4d4a40 0x4d4f40 0x4d5278 0x4d5a10 0x4d5b30 0x4d5cb0 0x4d5d90 0x4d5ed8 0x4d60b8 0x4d6208 0x4d6468 0x4d6568 0x4d66b8 0x4d66c8 0x4d4b18
// @address 0x119cb88 g_controller_globals
// @address 0xf84c08 g_network_session_interface_local_users
// @address 0x76b578 g_current_language
#include "saved_games/content_catalogue_types.h"
#include "saved_games/saved_game_files_operations.h"
// @flags /TP /O2 /Oc
#include "interface/gui_screen_widget_text.h"
#include "cseries/cseries_unicode.h"
#include "networking/logic/network_session_interface.h"
#include "interface/user_interface_clock.h"
#include "tag_files/tag_groups.h"
#include "saved_games/content_item_status_types.h"
#include "cseries/cseries_wrapped.h"
#include "saved_games/saved_game_item_metadata.h"
#include "saved_games/game_content_types.h"
#include <stddef.h>
#include "memory/static_arrays.h"
#include "interface/gui_selected_items.h"
#include "shell/shell.h"
#include "game/game_types.h"
#include "interface/gui_widget_types.h"
#include "interface/gui_data.h"
#include "cseries/cseries.h"
#include "tag_files/tag_types.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_session.h"
#include "text/unicode.h"
#include "cseries/async_xoverlapped.h"
#include "game/game_engine_variant.h"
#include "interface/gui_pregame_setup_manager.h"
#include "main/game_preferences.h"
#include "networking/logic/network_life_cycle.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "interface/user_interface_utilities.h"
#include "saved_games/content_catalogue.h"
#include "saved_games/saved_game_files.h"
#include "interface/gui_screens/game_options/gui_screen_game_options.h"
#include "networking/online/online_guide_xenon.h"
#include "interface/game_tag_parser.h"
#include "interface/user_interface_error_manager.h"
#include "interface/controller_types.h"
#include "cseries/async_xoverlapped_types.h"
#include "networking/session/network_session_class.h"
#include "game/game_variant_parameter_types.h"
#include "saved_games/saved_game_files_context_types.h"
#include "interface/user_interface_messages.h"
#include "interface/text_value_pair_types.h"
#include "interface/c_gui_list_widget.h"
#include "interface/c_gui_list_item_widget.h"
#include "interface/gui_screens/game_options/game_engine_category_types.h"
#include "cache/cache_files.h"
#include "interface/sandbox_object_properties.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/c_player_profile.h"
enum e_game_variant_parameter;
class c_game_variant;
struct utf8;
class c_gui_screen_widget;
class c_gui_screen_game_options;
class c_virtual_keyboard_task;
class c_content_catalogue;
class c_gui_selected_item;
#include "game/game_variant.h"
#include "game/game_engine_base_variant.h"
#include <new>
#include "interface/gui_screen_game_options_externs.h"
#include "interface/c_gui_screen_widget.h"
#include "interface/gui_widget.h"
#include "interface/c_gui_group_widget.h"
#include "saved_games/saved_game_variant_file_types.h"
#ifdef HALO3_64BIT
#include "saved_games/saved_game_files_blf_variant.h"
#endif
#include "interface/gui_pregame_setup_types.h"
#include "multithreading/synchronized_value.h"
#include "saved_games/saved_game_file_types.h"
#include "interface/virtual_keyboard_task.h"
#include "interface/user_interface_allocation.h"
#include "text/utf8_conversion.h"
#include <ppcintrinsics.h>
#include "cseries/compiler_intrinsics.h"
#include "tag_files/file_reference.h"
#include "saved_games/game_content_conversion.h"
#include "interface/user_interface_device_selection.h"
#include "interface/user_interface_session_game_setup.h"
#include "interface/gui_selected_items_game_variant.h"
#include "interface/gui_pregame_setup_manager_types.h"
#include "cseries/crt_xdk.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"
#include <string.h>
#include "networking/session/network_session_interface_types.h"
#include "cseries/language.h"
#if !defined(_XBOX) || defined(__clang__)
#include "interface/custom_game_bots.h"
#include "interface/gui_game_mode_types.h"

static __forceinline bool gui_screen_game_options_can_edit();

static bool show_host_options(long category)
{
    return custom_game_bots::root(category) &&
        network_life_cycle_squad_session_get_ui_game_mode() == _gui_game_setup_mode_multiplayer &&
        gui_screen_game_options_can_edit();
}

// The host preferences listed after a root category's own options, in this order: Bot Count, then Bot Difficulty
// beneath it. Each is kept in halo3.ini, never in the game variant.
struct s_host_option
{
    long parameter, name, description, choice, count;
    int(__cdecl *get)(void);
    int(__cdecl *locked)(void);
    void(__cdecl *set)(int);
};
static const s_host_option k_host_options[] = {
    { custom_game_bots::parameter, custom_game_bots::name, custom_game_bots::description, custom_game_bots::choice,
      custom_game_bots::count, port_config_custom_bots, port_config_custom_bots_locked, port_config_set_custom_bots },
    { custom_game_bot_difficulty::parameter, custom_game_bot_difficulty::name, custom_game_bot_difficulty::description,
      custom_game_bot_difficulty::choice, custom_game_bot_difficulty::count, port_config_bot_difficulty,
      port_config_bot_difficulty_locked, port_config_set_bot_difficulty },
};
static const long k_host_option_count = (long)(sizeof(k_host_options) / sizeof(k_host_options[0]));

static const s_host_option *host_option_by_parameter(long parameter)
{
    for (long i = 0; i < k_host_option_count; i++)
        if (k_host_options[i].parameter == parameter)
            return &k_host_options[i];
    return 0;
}

static const s_host_option *host_option_by_name(long name)
{
    for (long i = 0; i < k_host_option_count; i++)
        if (k_host_options[i].name == name)
            return &k_host_options[i];
    return 0;
}

// The host preference at row `index` of a root category whose own options are its first `options` rows, or none.
static const s_host_option *host_option_at(long category, long options, long index)
{
    const long extra = index - options;
    return extra >= 0 && extra < k_host_option_count && show_host_options(category) ? &k_host_options[extra] : 0;
}

bool c_gui_screen_game_options::get_string_by_string_id(long id, c_static_wchar_string<1024> *text)
{
    if (id == custom_game_bots::name)
        text->set(L"Bot Count");
    else if (id == custom_game_bots::description)
        text->set(port_config_custom_bots_locked() ? L"Bot count is set by the launch environment." :
            L"Add bots to this lobby. Human players take priority in the 16 available slots.");
    else if (id >= custom_game_bots::choice && id < custom_game_bots::choice + custom_game_bots::count)
    {
        if (id == custom_game_bots::choice)
            text->set(L"Off");
        else
            text->print(L"%ld", id - custom_game_bots::choice);
    }
    else if (id == custom_game_bot_difficulty::name)
        text->set(L"Bot Difficulty");
    else if (id == custom_game_bot_difficulty::description)
        text->set(port_config_bot_difficulty_locked() ? L"Bot difficulty is set by the launch environment." :
            L"How well bots play. Auto gives each bot its own level. Mixed draws Easy to Mythic for each bot.");
    else if (id >= custom_game_bot_difficulty::choice &&
             id < custom_game_bot_difficulty::choice + custom_game_bot_difficulty::count)
    {
        static const wchar_t *const k_levels[custom_game_bot_difficulty::count] = {
            L"Auto", L"Easy", L"Normal", L"Heroic", L"Legendary", L"Mythic", L"Mixed" };
        text->set(k_levels[id - custom_game_bot_difficulty::choice]);
    }
    else
        return c_gui_screen_widget::get_string_by_string_id(id, text);
    return true;
}
#endif
// @address 0x49a518 ??0c_load_screen_message@@QAA@JW4e_controller_index@@W4e_window_index@@J@Z
// @address 0x49d848 ?get_render_window@c_gui_screen_widget@@QAA?AW4e_window_index@@XZ
// @address 0x4a3180 ?get_child_widget@c_gui_widget@@QAAPAV1@W4e_gui_widget_type@@J@Z
// @address 0x4a0c18 ?get_any_responding_controller@c_gui_widget@@QBA?AW4e_controller_index@@XZ
// @address 0x49c2b8 ??0c_gui_screen_widget@@QAA@J@Z
// @address 0x49c440 ?reload_next_frame@c_gui_screen_widget@@UAAXXZ
// @address 0x49c830 ?post_initialize@c_gui_screen_widget@@UAAXXZ
// @address 0x49e1d8 ?add_game_tag_parser@c_gui_screen_widget@@IAAXPAVc_game_tag_parser@@@Z
// @address 0x49c140 ?user_interface_malloc_tracked@@YAPAXIPBDJ@Z
// @address 0x49c238 ?user_interface_free@@YAXPBX@Z
// @address 0x49a700 ??0c_load_in_progress_screen_message@@QAA@W4e_controller_index@@W4e_window_index@@JJ@Z

struct s_game_options_category_entry { long name; long category; };

class c_game_options_parameter_datasource : public c_gui_ordered_data
{
public:
    __forceinline c_game_options_parameter_datasource(e_game_variant_parameter parameter) : m_parameter(parameter) {}
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
protected:
    virtual long get_current_item_count_internal(void);
    const s_text_value_pair *text_value_pair_try_and_get(long element_handle) const;

    long m_parameter;
};

class c_game_options_category_datasource : public c_gui_ordered_data
{
public:
    __forceinline c_game_options_category_datasource(e_game_engine_category template_category, e_game_engine_category interface_category,
        const c_game_variant *edit_variant) :
        m_edit_variant(edit_variant), m_template_category(template_category), m_interface_category(interface_category)
    {
    }
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_element(long element_handle, void *element, long element_size);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
protected:
    virtual long get_current_item_count_internal(void);

    const c_game_variant *m_edit_variant;
    long m_template_category;
    long m_interface_category;
};

struct s_game_options_parameter_definition
{
    long parameter;
    long name;
    long description;
};

struct s_gui_screen_game_options_saved_game_context
{
    int index;
    int zero4;
    unsigned short *name;
    int zero12;
    int handle;
};

struct s_game_variant_option_tag
{
    e_game_variant_parameter parameter;
    long item_count;
    TAG_POINTER(const s_game_options_category_entry) entries;
};


// @address 0x276df8 gui_screen_game_options_set_variant_name
void gui_screen_game_options_set_variant_name(c_game_engine_base_variant *variant, const wchar_t *source)
{
    memset(variant->m_metadata.display_name, 0, sizeof(variant->m_metadata.display_name));
    ustrnzcpy_inline(variant->m_metadata.display_name, source, NUMBEROF(variant->m_metadata.display_name));
}




static __forceinline const s_text_value_pair *gui_screen_game_options_text_value_pair_try_and_get_by_index(
    const s_text_value_pair_definition *definition, short index)
{
    const s_text_value_pair *result;
    if (index >= 0 && index < definition->text_value_pair_block.count)
        result = &((const s_text_value_pair *)definition->text_value_pair_block.address)[index];
    else
        result = 0;
    return result;
}


// @address 0x4eb678 ?get_integer_value@c_game_options_parameter_datasource@@UAA_NJJPAJ@Z
bool c_game_options_parameter_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
#if !defined(_XBOX) || defined(__clang__)
    if (const s_host_option *host = host_option_by_parameter(m_parameter))
    {
        if (value_name != _string_id_global__value || (unsigned long)element_handle >= (unsigned long)host->count)
            return false;
        *value = element_handle;
        return true;
    }
#endif
    bool result = false;
    if (value_name == _string_id_global__value)
    {
        const s_text_value_pair *pair = text_value_pair_try_and_get(element_handle);
        if (pair && pair->type == _integer_value)
        {
            *value = pair->integer_value;
            result = true;
        }
    }
    return result;
}


// @address 0x4eb6e8 ?get_string_id_value@c_game_options_parameter_datasource@@UAA_NJJPAJ@Z
bool c_game_options_parameter_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
#if !defined(_XBOX) || defined(__clang__)
    if (const s_host_option *host = host_option_by_parameter(m_parameter))
    {
        if ((unsigned long)element_handle >= (unsigned long)host->count)
            return false;
        if (value_name == _string_id_global__description)
            *value = host->description;
        else if (value_name == _string_id_global__name || value_name == _string_id_global__value)
            *value = host->choice + element_handle;
        else
            return false;
        return true;
    }
#endif
    const s_text_value_pair *pair = text_value_pair_try_and_get(element_handle);
    bool result = false;
    if (pair)
    {
        switch (value_name)
        {
        case _string_id_global__value:
            if (pair->type == _string_id_value)
            {
                *value = pair->string_id_value;
                result = true;
            }
            break;
        case _string_id_global__name:
            *value = pair->text_label;
            result = true;
            break;
        case _string_id_global__description:
            *value = pair->description_text;
            result = true;
            break;
        }
    }
    return result;
}

long c_game_options_parameter_datasource::get_current_item_count_internal(void)
{
#if !defined(_XBOX) || defined(__clang__)
    if (const s_host_option *host = host_option_by_parameter(m_parameter))
        return host->count;
#endif
    long count;
    const s_text_value_pair_definition *definition = text_value_pair_definition_try_and_get(m_parameter);
    if (definition)
        count = definition->text_value_pair_block.count;
    else
        count = 0;
    return count;
}

inline const s_text_value_pair *c_game_options_parameter_datasource::text_value_pair_try_and_get(long element_handle) const
{
    const s_text_value_pair *result;
    const s_text_value_pair_definition *definition = text_value_pair_definition_try_and_get(m_parameter);
    if (definition)
        result = gui_screen_game_options_text_value_pair_try_and_get_by_index(definition, (short)element_handle);
    else
        result = 0;
    return result;
}


static __forceinline const s_variant_setting_edit_reference *gui_screen_game_options_variant_setting_edit_reference_try_and_get(long setting)
{
    const s_variant_setting_edit_reference *result;
    const s_multiplayer_variant_settings_interface_definition *definition = multiplayer_variant_settings_interface_definition_try_and_get_master();
    if (definition)
        result = variant_setting_edit_reference_try_and_get_by_setting_recursive(definition, setting);
    else
        result = 0;
    return result;
}


// @address 0x4eb908 ?get_string_id_value@c_game_options_category_datasource@@UAA_NJJPAJ@Z
bool c_game_options_category_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    const s_variant_setting_edit_reference *reference = (m_interface_category >= 0 && m_interface_category < k_number_of_editable_game_engine_category_groups)
        ? gui_screen_game_options_variant_setting_edit_reference_try_and_get(m_interface_category) : 0;
#if !defined(_XBOX) || defined(__clang__)
    if (const s_host_option *host = reference ? host_option_at(m_interface_category, reference->editing_options_block.count, element_handle) : 0)
    {
        switch (value_name)
        {
        case _string_id_global__name: *value = host->name; return true;
        case _string_id_global__description: *value = host->description; return true;
        case _string_id_global__value: *value = host->choice + host->get(); return true;
        default: return false;
        }
    }
#endif
    bool result = false;
    if (reference && element_handle >= 0 && element_handle < reference->editing_options_block.count)
    {
        const s_game_variant_category_block *option = &((const s_game_variant_category_block *)reference->editing_options_block.address)[element_handle];
        const void *category = option->subcategory_tag.index != NONE
            ? tag_get(option->subcategory_tag.group_tag, option->subcategory_tag.index) : NULL;
        const void *template_category = option->player_trait_template_tag.index != NONE
            ? tag_get(option->player_trait_template_tag.group_tag, option->player_trait_template_tag.index) : NULL;
        const s_game_options_parameter_definition *parameter = option->value_pair_tag.index != NONE
            ? (const s_game_options_parameter_definition *)tag_get(option->value_pair_tag.group_tag, option->value_pair_tag.index)
            : NULL;
        switch (value_name)
        {
        case _string_id_global__value:
            if (category || template_category)
                *value = _string_id_gui__elipsis;
            else if (parameter)
            {
                long template_category_id = m_template_category;
                long display_parameter = parameter->parameter;
                long parameter_id = display_parameter;
                if (template_category_id != -1)
                    parameter_id = get_player_trait_parameter_from_template_parameter(
                        (e_game_engine_category)template_category_id, (e_game_variant_parameter)parameter_id);
                s_text_value_pair pair;
                pair.flags = 0;
                short pair_index;
                const s_text_value_pair_definition *definition;
                bool found = get_text_value_pair_value_from_variant_parameter_value(m_edit_variant,
                    (e_game_variant_parameter)parameter_id, (e_game_variant_parameter)display_parameter,
                    &pair, &pair_index, &definition);
                long selected_value;
                if (found)
                    selected_value = pair.text_label;
                else
                    selected_value = _string_id_global__value;
                *value = selected_value;
            }
            else
                break;
            result = true;
            break;
        case _string_id_global__name:
            if (category || template_category)
                *value = option->category_name;
            else if (parameter)
                *value = parameter->name;
            else
                break;
            result = true;
            break;
        case _string_id_global__description:
            if (category || template_category)
                *value = option->category_description;
            else if (parameter)
                *value = parameter->description;
            else
                break;
            result = true;
            break;
        default:
            break;
        }
    }
    return result;
}

// @address 0x4eb628 ?get_column_names@c_game_options_parameter_datasource@@UAAXQAJPAJ@Z
void c_game_options_parameter_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[(*column_count)++] = _string_id_global__value;
    column_names[(*column_count)++] = _string_id_global__name;
    column_names[(*column_count)++] = _string_id_global__description;
}

// @address 0x4d1068 ?get_column_names@c_game_options_category_datasource@@UAAXQAJPAJ@Z
void c_game_options_category_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[*column_count] = _string_id_global__value;
    ++*column_count;
}

// @address 0x4eb848 ?get_element@c_game_options_category_datasource@@UAA_NJPAXJ@Z
bool c_game_options_category_datasource::get_element(long element_handle, void *element, long element_size)
{
    const s_variant_setting_edit_reference *reference =
        (m_interface_category >= 0 && m_interface_category < k_number_of_editable_game_engine_category_groups) ? gui_screen_game_options_variant_setting_edit_reference_try_and_get(m_interface_category) : 0;
#if !defined(_XBOX) || defined(__clang__)
    const s_host_option *host = (element && element_size == sizeof(s_game_variant_category_block) && reference)
        ? host_option_at(m_interface_category, reference->editing_options_block.count, element_handle) : 0;
    if (host)
    {
        s_game_variant_category_block *bot = (s_game_variant_category_block *)element;
        memset(bot, 0, sizeof(*bot));
        bot->subcategory_tag.index = bot->player_trait_template_tag.index = bot->value_pair_tag.index = NONE;
        bot->category_name = host->name;
        return true;
    }
#endif
    bool result;
    if (element && element_size == sizeof(s_game_variant_category_block) && reference && element_handle >= 0 && element_handle < reference->editing_options_block.count)
    {
        const s_game_variant_category_block *option = &((const s_game_variant_category_block *)reference->editing_options_block.address)[element_handle];
        *(s_game_variant_category_block *)element = *option;
        result = true;
    }
    else
        result = false;
    return result;
}

// @address 0x4ebae8 ?get_current_item_count_internal@c_game_options_category_datasource@@MAAJXZ
long c_game_options_category_datasource::get_current_item_count_internal(void)
{
    long count;
    const s_variant_setting_edit_reference *reference =
        (m_interface_category >= 0 && m_interface_category < k_number_of_editable_game_engine_category_groups) ? gui_screen_game_options_variant_setting_edit_reference_try_and_get(m_interface_category) : 0;
    if (reference)
        count = reference->editing_options_block.count;
    else
        count = 0;
#if !defined(_XBOX) || defined(__clang__)
    if (reference && show_host_options(m_interface_category))
        count += k_host_option_count;
#endif
    return count;
}



static __forceinline void gui_screen_game_options_copy_variant_name(wchar_t *destination, const c_game_variant *variant)
{
    const wchar_t *source = variant->m_name;
    long index = 0;
    do
    {
        wchar_t character = *source;
        destination[index] = character;
        if (character == 0)
            break;
        source++;
        index++;
    } while (index <= 127);
    destination[127] = 0;
}








// @address 0x4ebb48 ??0c_load_game_options_screen_message@@QAA@JW4e_controller_index@@W4e_window_index@@JPBVc_game_variant@@2W4e_game_engine_category@@3JPAUs_game_options_history_stack_node@@J@Z
c_load_game_options_screen_message::c_load_game_options_screen_message(
    long screen_name,
    e_controller_index controller_index,
    e_window_index window_index,
    long layered_position,
    const c_game_variant *edit_game_variant,
    const c_game_variant *revert_game_variant,
    e_game_engine_category template_category,
    e_game_engine_category interface_category,
    long focused_element_handle,
    s_game_options_history_stack_node *settings_history_stack,
    long history_stack_depth)
    : c_load_screen_message(_string_id_gui__game_options, controller_index, window_index, layered_position)
{
    m_template_category = template_category;
    m_interface_category = interface_category;
    m_focused_element_handle = focused_element_handle;
    memset(m_settings_history_stack, 0, sizeof(m_settings_history_stack));
    m_layered_position = layered_position;
    m_history_stack_depth = history_stack_depth;
    game_variant_copy_from_unsafe(&m_edit_game_variant, edit_game_variant);
    game_variant_copy_from_unsafe(&m_revert_game_variant, revert_game_variant);
    if (settings_history_stack && m_interface_category >= 0 && m_interface_category < k_number_of_editable_game_engine_category_groups)
    {
        if (history_stack_depth >= 0 && (unsigned long)history_stack_depth < 16)
        {
            memcpy(m_settings_history_stack, settings_history_stack, history_stack_depth * sizeof(s_game_options_history_stack_node));
            return;
        }
        m_history_stack_depth = 15;
        return;
    }
    memset(m_settings_history_stack, -1, sizeof(m_settings_history_stack));
}


extern "C" {
// @address 0x55cf0 ??_7c_game_options_category_datasource@@6B@
// @address 0x5040a8 ??_Ec_game_options_category_datasource@@UAAPAXI@Z
// @address 0x55c80 ??_7c_game_options_parameter_datasource@@6B@
// @address 0x5040a8 ??_Ec_game_options_parameter_datasource@@UAAPAXI@Z
// @address 0x55bb8 ??_7c_gui_screen_game_options@@6B@
// @address 0x4ebe70 ??_Ec_gui_screen_game_options@@UAAPAXI@Z
}

// @address 0x4ebd00 ??0c_gui_screen_game_options@@QAA@J@Z
c_gui_screen_game_options::c_gui_screen_game_options(long name) :
    c_gui_screen_widget(name),
    m_edit_game_variant(),
    m_revert_game_variant(),
    m_editing_parameter(-1),
    m_settings_history_stack(),
    m_setting_stack_depth(0),
    m_layered_position(-1),
    m_asynchronous_operation(c_gui_screen_game_options::_operation_none),
    m_confirmation_action(-1),
    m_confirmation_result(c_gui_screen_game_options::_result_indeterminate),
    m_variant_on_disk(),
    m_asynchronous_operation_controller(k_no_controller),
    m_keyboard_task(0),
    m_virtual_keyboard_results_buffer(),
    m_string_verify_task("..\\interface\\gui_screens\\game_options\\gui_screen_game_options.cpp" /* __FILE__ */, 0x190),
    m_saved_game_name_buffer(),
    m_saved_game_description_buffer(),
    m_create_new_variant_task(-1),
    m_write_new_variant_task(-1),
    m_delete_edit_variant_task(-1),
    m_write_variant_task(-1),
    m_async_success(0),
    m_async_complete(0),
    m_content_item_index(-1),
    m_progress_dialog_start_time_milliseconds(0)
{
}


// @address 0x4ebca8 ?apply_initial_state@c_load_game_options_screen_message@@UBAXPAVc_gui_screen_widget@@@Z
void c_load_game_options_screen_message::apply_initial_state(c_gui_screen_widget *screen_widget) const
{
    ((c_gui_screen_game_options *)screen_widget)->apply_initial_state(
        &m_edit_game_variant,
        &m_revert_game_variant,
        (e_game_engine_category)m_template_category,
        (e_game_engine_category)m_interface_category,
        m_focused_element_handle,
        m_settings_history_stack,
        m_history_stack_depth,
        m_layered_position);
}




static __forceinline long gui_screen_game_options_get_template_setting(c_gui_screen_game_options *screen)
{
    if (screen->m_setting_stack_depth >= 0 && (unsigned long)screen->m_setting_stack_depth < 16)
        return screen->m_settings_history_stack[screen->m_setting_stack_depth].template_category;
    return -1;
}

static __forceinline long gui_screen_game_options_get_interface_setting(c_gui_screen_game_options *screen)
{
    if (screen->m_setting_stack_depth >= 0 && (unsigned long)screen->m_setting_stack_depth < 16)
        return screen->m_settings_history_stack[screen->m_setting_stack_depth].interface_category;
    return -1;
}

// The datasource list lives in the base widget class, not in this unit's declaration.
// @address 0x4ec008 ?initialize_datasource@c_gui_screen_game_options@@UAAXXZ
void c_gui_screen_game_options::initialize_datasource(void)
{
    c_gui_screen_widget::initialize_datasource();

    void *memory = user_interface_malloc_tracked(sizeof(c_game_options_category_datasource), 0, 0);
    if (memory)
    {
        long interface_setting = gui_screen_game_options_get_interface_setting(this);
        long template_setting = gui_screen_game_options_get_template_setting(this);
        c_gui_data *datasource = (c_gui_data *)new (memory)
            c_game_options_category_datasource((e_game_engine_category)template_setting, (e_game_engine_category)interface_setting, &m_edit_game_variant);
        if (datasource->initialize(_string_id_gui__game_options))
        {
            add_datasource(datasource);
            long count = datasource->get_current_item_count();
            for (long index = 0; index < count; index++)
            {
                s_game_variant_category_block element;
#if !defined(_XBOX) || defined(__clang__)
                if (!datasource->get_element(index, &element, sizeof(element)))
                    continue;
                if (const s_host_option *host = host_option_by_name(element.category_name))
                {
                    void *storage = user_interface_malloc_tracked(sizeof(c_game_options_parameter_datasource), 0, 0);
                    if (storage)
                    {
                        c_gui_data *bots = new (storage) c_game_options_parameter_datasource(
                            (e_game_variant_parameter)host->parameter);
                        if (bots->initialize(host->name))
                            add_datasource(bots);
                        else
                        {
                            bots->~c_gui_data();
                            user_interface_free(bots);
                        }
                    }
                    continue;
                }
#else
                datasource->get_element(index, &element, 60);
#endif
                if (element.subcategory_tag.index == -1 && element.player_trait_template_tag.index == -1)
                {
                    if (element.value_pair_tag.index != -1)
                    {
                        const s_text_value_pair_definition *definition =
                            TAG_GET(element.value_pair_tag.group_tag, const s_text_value_pair_definition, element.value_pair_tag.index);
                        void *parameter_memory = user_interface_malloc_tracked(sizeof(c_game_options_parameter_datasource), 0, 0);
                        if (parameter_memory)
                        {
                            c_gui_data *parameter = (c_gui_data *)new (parameter_memory)
                                c_game_options_parameter_datasource((e_game_variant_parameter)definition->parameter);
                            if (parameter->initialize(definition->name))
                            {
                                add_datasource(parameter);
                            }
                            else
                            {
                                parameter->~c_gui_data();
                                user_interface_free(parameter);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            datasource->~c_gui_data();
            user_interface_free(datasource);
        }
    }
}



// @address 0x4ebf20 ?initialize@c_gui_screen_game_options@@UAAXXZ
void c_gui_screen_game_options::initialize(void)
{
    c_gui_screen_widget::initialize();
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<current-value", this, parse_current_selected_value));
    add_game_tag_parser(new(0, 0, _ui_allocation_marker_dummy) c_magic_string_game_tag_parser(L"<current-name", this, parse_current_selected_name));
}

// @address 0x4ec250 ?post_initialize@c_gui_screen_game_options@@UAAXXZ
void c_gui_screen_game_options::post_initialize(void)
{
    c_gui_screen_widget::post_initialize();

    if (m_setting_stack_depth >= 0 && (unsigned long)m_setting_stack_depth < 16)
    {
        long focus_item = m_settings_history_stack[m_setting_stack_depth].focused_element_handle;
        if (focus_item != -1)
        {
            c_gui_list_widget *list = get_child_list_widget(_string_id_gui__game_options);
            if (list)
                transfer_focus_to_list(list, focus_item, false, false);
        }
    }
}

// @address 0x4ec2e8 ?apply_initial_state@c_gui_screen_game_options@@QAAXPBVc_game_variant@@0W4e_game_engine_category@@1JPBUs_game_options_history_stack_node@@JJ@Z
void c_gui_screen_game_options::apply_initial_state(
    const c_game_variant *edit_game_variant,
    const c_game_variant *revert_game_variant,
    e_game_engine_category template_category,
    e_game_engine_category interface_category,
    long focused_element_handle,
    const s_game_options_history_stack_node *settings_history_stack,
    long history_stack_depth,
    long layered_position)
{
    game_variant_copy_from_unsafe(&m_edit_game_variant, edit_game_variant);
    game_variant_copy_from_unsafe(&m_revert_game_variant, revert_game_variant);
    if (settings_history_stack)
    {
        if (history_stack_depth >= 0 && (unsigned long)history_stack_depth < 16)
        {
            memcpy(m_settings_history_stack, settings_history_stack, sizeof(m_settings_history_stack));
        }
    }
    else
    {
        memset(m_settings_history_stack, -1, sizeof(m_settings_history_stack));
    }
    m_setting_stack_depth = history_stack_depth;
    m_layered_position = layered_position;
    if ((unsigned long)m_setting_stack_depth < 16)
    {
        m_settings_history_stack[m_setting_stack_depth].template_category = template_category;
        m_settings_history_stack[m_setting_stack_depth].interface_category = interface_category;
        m_settings_history_stack[m_setting_stack_depth].focused_element_handle = focused_element_handle;
    }
    else
    {
        m_setting_stack_depth = 15;
    }
}


// @address 0x1f8a40 ?game_engine_index_to_saved_game_file_type@@YA?AW4e_saved_game_file_type@@W4e_game_engine_type@@@Z

// @address 0x4ee690 ?begin_save_as_current_edited_variant@c_gui_screen_game_options@@IAAXW4e_controller_index@@@Z
void c_gui_screen_game_options::begin_save_as_current_edited_variant(e_controller_index controller_index)
{
    s_gui_screen_game_options_saved_game_context descriptor;
    wchar_t name[16];

    if (m_asynchronous_operation != _operation_none)
        return;
    if (m_keyboard_task == NULL)
        m_keyboard_task = c_virtual_keyboard_task::get_instance(
            "..\\interface\\gui_screens\\game_options\\gui_screen_game_options.cpp" /* __FILE__ */, 0x88e,
            k_no_controller, 0, 0, 0, 0x100, 0);
    if (m_keyboard_task == NULL)
        return;
    short task_state = (short)m_keyboard_task->get_task_state();
    bool busy = task_state == _overlapped_task_state_starting || task_state == _overlapped_task_state_pending
        || task_state == _overlapped_task_state_completing;
    if (busy)
        return;
    const s_gui_game_setup_storage *setup = global_preferences_get_game_setup_storage();
    memcpy(&m_multiplayer_setup, &setup->multiplayer, sizeof(m_multiplayer_setup));
    long engine_type = m_edit_game_variant.m_game_engine_index;
    c_static_wchar_string<1024> title_text;
    c_static_wchar_string<1024> description_text;
    descriptor.zero4 = 0;
    descriptor.zero12 = 0;
    descriptor.name = (unsigned short *)m_edit_game_variant.m_name;
    short user_index = g_controller_globals.controller[controller_index].m_user_index;
    descriptor.handle = -1;
    descriptor.index = user_index;
#ifdef HALO3_64BIT
    // The descriptor mirrors s_saved_game_file_text_parser_input's 32-bit layout (index, first, second, third, difficulty);
    // with 8-byte string pointers its name would land on campaign_map_name's upper half and its zeroes and -1 on
    // second_string, which the <game_variant_name> parser then copies from (0xffffffff00000000).
    s_saved_game_file_text_parser_input descriptor_context = {};
    descriptor_context.user_index = descriptor.index;
    descriptor_context.game_variant_name = m_edit_game_variant.m_name;
    descriptor_context.difficulty = descriptor.handle;
    saved_game_files_register_text_parsers(&descriptor_context);
#else
    saved_game_files_register_text_parsers((const s_saved_game_file_text_parser_input *)&descriptor);
#endif
    bool found = user_interface_global_string_get_and_parse_xml(user_index, 0x73617665, _string_id_saved_game__default_game_variant_save_name_format, name, 16);
    if (found)
        saved_game_files_uniquify_name(controller_index, game_engine_index_to_saved_game_file_type((e_game_engine_type)engine_type),
            name, 16);
    saved_game_files_unregister_text_parsers();
    if (!found)
    {
        const wchar_t *source = m_edit_game_variant.m_name;
        for (long index = 0; index <= 15; index++)
        {
            wchar_t character = *source;
            name[index] = character;
            if (character == 0)
                break;
            source++;
        }
        name[15] = 0;
    }
    get_string_by_string_id(_string_id_gui__save_game_settings_name, &title_text);
    get_string_by_string_id(_string_id_gui__save_game_settings_description, &description_text);
    m_keyboard_task->set_controller_index(controller_index);
    m_keyboard_task->set_default_text(name);
    m_keyboard_task->set_title_text(title_text.get_string());
    m_keyboard_task->set_description_text(description_text.get_string());
    m_keyboard_task->set_maximum_input_characters(16);
    m_keyboard_task->set_character_flags(FLAG(_virtual_keyboard_default_bit) | FLAG(_virtual_keyboard_highlight_initial_text_bit));
    if (overlapped_task_start_internal(m_keyboard_task,
            "..\\interface\\gui_screens\\game_options\\gui_screen_game_options.cpp" /* __FILE__ */, 0x8b0))
    {
        m_asynchronous_operation_controller = controller_index;
        m_asynchronous_operation = _operation_save_as_new;
        return;
    }
    m_keyboard_task->reset();
}

// @address 0x33c10 k_game_engine_type_string_ids

// @address 0x4ec3d0 ?setup_game_variant_for_write@c_gui_screen_game_options@@AAAXPAUs_blffile_game_variant@@PB_WPBVc_game_variant@@_N@Z
void c_gui_screen_game_options::setup_game_variant_for_write(
    s_blffile_game_variant *variant_on_disk, const wchar_t *game_file_name, const c_game_variant *game_variant, bool use_generic_game_engine_name_for_description)
{
    long controller = get_any_responding_controller();
    long engine_type = game_variant->m_game_engine_index;
    wchar_t name_buffer[128];

    if (use_generic_game_engine_name_for_description)
    {
        long string_table_id = (unsigned long)engine_type <= _game_engine_type_infection ? k_game_engine_type_string_ids[engine_type] : _string_id_global__unknown;
        unsigned short string_table_text[1024];
        string_table_text[0] = 0;
        if (user_interface_global_string_get(string_table_id, string_table_text))
        {
            ustrnzcpy(name_buffer, (const wchar_t *)string_table_text, 128);
        }
        else
        {
            gui_screen_game_options_copy_variant_name(name_buffer, game_variant);
        }
    }
    else
    {
        gui_screen_game_options_copy_variant_name(name_buffer, game_variant);
    }

    struct s_setup_game_variant_key
    {
        long f_0;
        long f_4;
        wchar_t *f_8;
        long f_c;
        long f_10;
    } key;
    short user_index = g_controller_globals.controller[controller].m_user_index;
    key.f_4 = 0;
    key.f_c = 0;
    key.f_8 = name_buffer;
    key.f_10 = -1;
    key.f_0 = user_index;

#ifdef HALO3_64BIT
    // key mirrors s_saved_game_file_text_parser_input's 32-bit layout: build the real one (8-byte string pointers)
    s_saved_game_file_text_parser_input key_context = {};
    key_context.user_index = key.f_0;
    key_context.game_variant_name = key.f_8;
    key_context.difficulty = key.f_10;
    saved_game_files_register_text_parsers(&key_context);
#else
    saved_game_files_register_text_parsers((const s_saved_game_file_text_parser_input *)&key);
#endif
    wchar_t *description = m_saved_game_description_buffer;
    bool description_found = user_interface_global_string_get_and_parse_xml(user_index, 1935767141, _string_id_saved_game__default_game_variant_save_description_format, description, 128);
    saved_game_files_unregister_text_parsers();
    if (!description_found)
    {
        unsigned short description_text[256];
        description_text[0] = 0;
        utf8_string_to_wchar_string((const utf8 *)game_variant->get_active_variant()->m_metadata.description,
            (wchar_t *)description_text, 256, NULL);
        ustrnzcpy(description, (const wchar_t *)description_text, 128);
    }

    char description_utf8[128];
    wchar_string_to_utf8_string(description, description_utf8, NUMBEROF(description_utf8), 0);

    c_game_engine_base_variant *base_variant = (c_game_engine_base_variant *)game_variant->get_active_variant();
    base_variant->set_built_in(false);
    game_engine_base_variant_set_description(base_variant, description_utf8);

    unsigned __int64 identifier = game_variant_get_unique_id(game_variant);
    saved_game_item_metadata_initialize((s_saved_game_item_metadata *)&variant_on_disk->get_metadata(), controller,
        game_engine_index_to_saved_game_file_type((e_game_engine_type)engine_type), game_file_name, description, identifier, 956);
    variant_on_disk->get_metadata().game_engine_index = engine_type;
#ifdef HALO3_64BIT
    game_variant_encode_blf(&variant_on_disk->variant.game_variant, game_variant);
#else
    game_variant_copy_from_unsafe(&variant_on_disk->variant.game_variant, game_variant);
#endif
}

// @address 0x4ede98 gui_screen_game_options_allow_user_to_transition
bool gui_screen_game_options_allow_user_to_transition(c_gui_screen_widget *screen)
{
    bool result = true;
    c_gui_widget *focused_widget = screen->get_focused_widget();
    e_animation_state transition_states[12];
    transition_states[0] = _transition_from_screen;
    transition_states[1] = _transition_to_screen;
    transition_states[2] = _transition_back_from_screen;
    transition_states[3] = _transition_back_to_screen;
    transition_states[4] = _cycle_in_previous_screen;
    transition_states[5] = _cycle_in_next_screen;
    transition_states[6] = _cycle_out_previous_screen;
    transition_states[7] = _cycle_out_next_screen;
    transition_states[8] = _custom_screen_transition_in0;
    transition_states[9] = _custom_screen_transition_out0;
    transition_states[10] = _custom_screen_transition_in1;
    transition_states[11] = _custom_screen_transition_out1;
    if (focused_widget != NULL)
    {
        c_gui_widget *child = gui_widget_get_first_child_widget_by_type(focused_widget, _gui_text);
        if (child != NULL)
        {
            for (unsigned long index = 0; index < NUMBEROF(transition_states); index++)
            {
                if (child->is_animation_active(transition_states[index]))
                {
                    result = false;
                    break;
                }
            }
        }
    }
    return result;
}












static __forceinline unsigned long gui_screen_game_options_clock_now()
{
    unsigned long milliseconds = g_user_interface_globals.m_current_milliseconds.peek();
    return milliseconds;
}

// @address 0x4ee8f0 ?load_progress_ui@c_gui_screen_game_options@@QAAXW4e_controller_index@@@Z
void c_gui_screen_game_options::load_progress_ui(e_controller_index controller_index)
{
    c_load_in_progress_screen_message *message = new(0, 0, _ui_allocation_marker_dummy)
        c_load_in_progress_screen_message(controller_index, get_render_window(),
            _string_id_gui__game_variant_save_progress_title, _string_id_gui__game_variant_save_progress_message);
    if (message)
    {
        message->set_parent_screen_index(get_screen_index());
        user_interface_messaging_post(message);
        m_progress_dialog_start_time_milliseconds = gui_screen_game_options_clock_now();
    }
}

// @address 0x4ee540 ?begin_save_current_edited_variant@c_gui_screen_game_options@@IAAXW4e_controller_index@@@Z
void c_gui_screen_game_options::begin_save_current_edited_variant(e_controller_index controller_index)
{
    if (m_asynchronous_operation != _operation_none)
        return;
    long *async_slot = &m_write_variant_task;
    if (*async_slot != -1)
        return;
    const s_gui_game_setup_storage *setup = global_preferences_get_game_setup_storage();
    memcpy(&m_multiplayer_setup, &setup->multiplayer, sizeof(m_multiplayer_setup));
    if (m_multiplayer_setup.game_variant_settings.only_local.valid && m_multiplayer_setup.game_variant_settings.only_local.location == _gui_stored_item_location_saved_game_file)
    {
        long engine_type = m_edit_game_variant.m_game_engine_index;
        c_game_variant *variant = &m_edit_game_variant;
        s_file_reference file;
        s_file_reference *reference = file_reference_create_from_path(&file, m_multiplayer_setup.game_variant_settings.only_local.file_path, false);
        long content_item = content_catalogue_content_item_try_and_get_from_file_reference((const c_content_catalogue *)&content_catalogues().user_catalogues[controller_index], reference);
        __lwsync();
        c_synchronized_long *slot = &m_content_item_index;
        _InterlockedExchange((long *)slot, content_item);
        long stored = slot->value;
        __lwsync();
        if (stored != -1)
        {
            s_blffile_game_variant *blf = &m_variant_on_disk;
            setup_game_variant_for_write(blf, m_edit_game_variant.m_name, variant, false);
            long current = slot->value;
            __lwsync();
            c_synchronized_long *completion = &m_async_success;
            c_synchronized_long *done = &m_async_complete;
            e_saved_game_file_type file_type = game_engine_index_to_saved_game_file_type((e_game_engine_type)engine_type);
            *async_slot = saved_game_files_write((long)controller_index, current, (long)file_type, blf, 0x3bc, completion, done);
        }
    }
    if (*async_slot == -1)
        return;
    m_asynchronous_operation_controller = controller_index;
    m_asynchronous_operation = _operation_save;
    load_progress_ui(controller_index);
}




// @address 0x4ee9f0 ?parse_current_selected_item_nugget@@YA_NPAXJPA_WJ@Z
static __forceinline long gui_screen_game_options_get_handle(c_gui_widget *widget)
{
    long handle;
    if (widget)
        handle = widget->get_element_handle();
    else
        handle = -1;
    return handle;
}

bool parse_current_selected_item_nugget(void *context, long nugget_id, wchar_t *buffer, long buffer_length)
{
    c_gui_screen_widget *screen = (c_gui_screen_widget *)context;
    bool result = false;
    c_gui_widget *selected = screen->get_focused_widget();
    for (long element_handle = gui_screen_game_options_get_handle(selected); element_handle != -1; element_handle = -1)
    {
        c_gui_list_widget *list = gui_widget_get_parent_list(selected);
        if (!list)
            continue;
        c_gui_data *data = (list->get_data());
        if (!data)
            continue;
        long integer_value;
        if (data->get_integer_value(element_handle, nugget_id, &integer_value))
        {
            usnzprintf(buffer, buffer_length, L"%ld", integer_value);
            result = true;
            continue;
        }
        long string_id;
        result = data->get_string_id_value(element_handle, nugget_id, &string_id);
        if (!result)
        {
            result = false;
            continue;
        }
        c_static_wchar_string<1024> text;
        result = screen->get_string_by_string_id(string_id, &text);
        if (!result)
        {
            result = false;
            continue;
        }
        ustrnzcpy(buffer, text.get_string(), buffer_length);
        result = true;
        continue;
    }
    return result;
}

// @address 0x4eeb40 ?parse_current_selected_value@@YA_NPAXPA_WJ@Z
bool parse_current_selected_value(void *context, wchar_t *buffer, long buffer_length)
{
    return parse_current_selected_item_nugget(context, _string_id_global__value, buffer, buffer_length);
}

// @address 0x4eeb50 ?parse_current_selected_name@@YA_NPAXPA_WJ@Z
bool parse_current_selected_name(void *context, wchar_t *buffer, long buffer_length)
{
    return parse_current_selected_item_nugget(context, _string_id_global__name, buffer, buffer_length);
}



typedef long (__cdecl *gui_screen_game_options_delete_async_abi)(int controller_index, const unsigned short *path, int file_type,
    c_synchronized_long *completion, c_synchronized_long *done, c_synchronized_long *status);

// @address 0x4ecec8 ?start_create_game_variant@c_gui_screen_game_options@@IAA_NPB_W@Z
bool c_gui_screen_game_options::start_create_game_variant(const wchar_t *name)
{
    int file_type = game_engine_index_to_saved_game_file_type((e_game_engine_type)m_edit_game_variant.m_game_engine_index);
    if (file_type != -1)
    {
        c_game_variant *variant = &m_edit_game_variant;
        c_game_engine_base_variant *base_variant = (c_game_engine_base_variant *)variant->get_active_variant();
        base_variant->set_built_in(false);
        gui_screen_game_options_set_variant_name(base_variant, m_virtual_keyboard_results_buffer);
        c_synchronized_long *completion = &m_async_success;
        c_synchronized_long *done = &m_async_complete;
        c_synchronized_long *status = &m_content_item_index;
        long result = reinterpret_cast<gui_screen_game_options_delete_async_abi>(&saved_game_files_create)(
            m_asynchronous_operation_controller, (const unsigned short *)name, file_type, completion, done, status);
        m_create_new_variant_task = result;
        if (result != -1)
        {
            load_progress_ui(m_asynchronous_operation_controller);
        }
        else
        {
            g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
        }
    }
    else
    {
        g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
    }
    return false;
}





static __forceinline c_content_catalogue *gui_screen_game_options_get_controller_catalogue(e_controller_index controller)
{
    const c_controller_interface *owner = &g_controller_globals.controller[controller];
    long index = owner - g_controller_globals.controller;
    return (c_content_catalogue *)&content_catalogues().user_catalogues[index];
}

static __forceinline c_content_catalogue *gui_screen_game_options_get_catalogue(e_controller_index controller)
{
    return (c_content_catalogue *)&content_catalogues().user_catalogues[controller];
}

static __forceinline bool gui_screen_game_options_variant_file_exists(c_gui_screen_game_options *screen, e_controller_index controller)
{
    c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(controller);
    e_game_content_type type = game_engine_index_to_game_content_type((e_game_engine_type)screen->m_edit_game_variant.m_game_engine_index);
    long item = catalogue->find_content_item_index_from_name_and_type(screen->m_edit_game_variant.get_name(), type);
    return item != -1;
}

static __forceinline bool gui_screen_game_options_handle_base_dialog(const c_dialog_result_message *message)
{
    bool result = false;
    if (message->m_dialog_name == _string_id_gui_dialog__need_to_select_storage_device_to_save)
    {
        if (message->m_dialog_result == _gui_dialog_choice_first)
            content_catalogue_display_device_selection_guide_interface(message->m_controller);
        result = true;
    }
    return result;
}

static bool gui_screen_game_options_saved_game_variant_file_already_exists(c_gui_screen_game_options *screen, const c_dialog_result_message *message)
{
    bool result = false;
    if (message)
    {
        c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(message->m_controller);
        e_game_content_type type = game_engine_index_to_game_content_type((e_game_engine_type)screen->m_edit_game_variant.m_game_engine_index);
        result = catalogue->find_content_item_index_from_name_and_type(
                     screen->m_edit_game_variant.get_name(), type) != -1;
    }
    return result;
}

// @address 0x4ed3c8 ?handle_dialog_result@c_gui_screen_game_options@@UAA_NPBVc_dialog_result_message@@@Z
bool c_gui_screen_game_options::handle_dialog_result(const c_dialog_result_message *message)
{
    long action = -1;
    bool handled = true;
    switch (message->m_dialog_name)
    {
    case _string_id_gui_dialog__variant_save_options:
        switch (message->m_dialog_result)
        {
        case _gui_dialog_choice_first: action = _save_as_new; break;
        case _gui_dialog_choice_second: action = _cancel; break;
        }
        break;
    case _string_id_gui_dialog__variant_save_options_dirty:
        switch (message->m_dialog_result)
        {
        case _gui_dialog_choice_first: action = _save_as_new; break;
        case _gui_dialog_choice_second: action = _save; break;
        case _gui_dialog_choice_third: action = _revert; break;
        case _gui_dialog_choice_fourth: action = _cancel; break;
        }
        break;
    case _string_id_gui_dialog__variant_save_options_nonwriteable:
        switch (message->m_dialog_result)
        {
        case _gui_dialog_choice_first: action = _save_as_new; break;
        case _gui_dialog_choice_second: action = _revert; break;
        case _gui_dialog_choice_third: action = _cancel; break;
        }
        break;
    case _string_id_gui_dialog__confirm_saved_game_overwrite:
        switch (message->m_dialog_result)
        {
        case _gui_dialog_choice_first:
            action = m_confirmation_action;
            m_confirmation_result = _result_confirmation;
            break;
        case _gui_dialog_choice_second:
            m_confirmation_result = _result_cancellation;
            break;
        }
        break;
    case _string_id_gui_dialog__confirm_bad_name:
        switch (message->m_dialog_result)
        {
        case _gui_dialog_choice_first:
            action = m_confirmation_action;
            m_confirmation_result = _result_confirmation;
            break;
        case _gui_dialog_choice_second:
            m_confirmation_result = _result_cancellation;
            break;
        }
        break;
    default:
        handled = false;
        break;
    }
    if (handled)
    {
        switch (action)
        {
        case _save:
        {
            bool file_exists = gui_screen_game_options_saved_game_variant_file_already_exists(this, message);
            bool overwrite_confirmed = m_confirmation_result == _result_confirmation;
            if (file_exists && !overwrite_confirmed)
            {
                void *memory = user_interface_malloc_tracked(sizeof(c_load_dialog_screen_message), 0, 0);
                if (memory)
                {
                    long name = m_name;
                    e_controller_index controller = message->m_controller;
                    c_load_dialog_screen_message *dialog = new (memory) c_load_dialog_screen_message(controller,
                        get_render_window(), name, _string_id_gui_dialog__confirm_saved_game_overwrite, name);
                    if (dialog)
                    {
                        dialog->set_parent_screen_index(m_screen_index);
                        ::user_interface_messaging_post(dialog);
                        m_confirmation_action = _save;
                        m_confirmation_result = _result_indeterminate;
                    }
                }
            }
            else
            {
                e_controller_index controller = message->m_controller;
                if (!content_catalogue_has_storage_device(gui_screen_game_options_get_controller_catalogue(controller)))
                    user_interface_offer_opportunity_to_select_storage_device(controller, m_name, m_screen_index);
                else
                {
                    begin_save_current_edited_variant(controller);
                    m_confirmation_action = -1;
                    m_confirmation_result = _result_indeterminate;
                }
            }
            break;
        }
        case _save_as_new:
        {
            e_controller_index controller = message->m_controller;
            if (!content_catalogue_has_storage_device(gui_screen_game_options_get_controller_catalogue(controller)))
                user_interface_offer_opportunity_to_select_storage_device(controller, m_name, m_screen_index);
            else if (m_confirmation_action != _save_as_new)
            {
                    begin_save_as_current_edited_variant(controller);
                    m_confirmation_action = -1;
                    m_confirmation_result = _result_indeterminate;
            }
            break;
        }
        case _revert:
            m_asynchronous_operation = _operation_revert_changes;
            break;
        }
    }
    if (!handled)
        handled = gui_screen_game_options_handle_base_dialog(message);
    return handled;
}






static __forceinline bool gui_screen_game_options_can_edit()
{
    bool allowed;
    if (user_interface_squad_exists())
        allowed = ::network_life_cycle_squad_local_peer_is_leader();
    else
        allowed = true;
    return allowed;
}

// @address 0x4ee138 ?propagate_changes_to_variant_without_saving@c_gui_screen_game_options@@IAAXW4e_controller_index@@@Z
void c_gui_screen_game_options::propagate_changes_to_variant_without_saving(e_controller_index controller)
{
    const c_game_variant *session_variant = user_interface_game_settings_get_game_variant();
    if (session_variant)
    {
        c_game_variant *variant = &m_edit_game_variant;
        if (!session_variant->is_equal_to(variant))
        {
            if (!game_engine_variant_is_valid(variant))
                game_engine_variant_describe_invalidity(variant);
            else if (::network_life_cycle_squad_local_peer_is_leader())
                user_interface_squad_set_game_variant(variant);
        }
        if (session_variant->get_game_engine_index() != _game_engine_type_sandbox)
        {
            const s_gui_game_setup_storage *source = global_preferences_get_game_setup_storage();
            s_gui_game_setup_storage setup;
            memcpy(&setup, source, sizeof(setup));
            setup.multiplayer.game_variant_settings.variant.copy_from_and_validate(variant);
            global_preferences_set_last_game_setup(&setup);
        }
    }
}



static __forceinline long gui_screen_game_options_synchronized_read(const c_synchronized_long *value)
{
    long result = value->value;
    __lwsync();
    return result;
}

// @address 0x4ec5d8 ?update@c_gui_screen_game_options@@UAAXK@Z
void c_gui_screen_game_options::update(unsigned long current_milliseconds)
{
    switch (m_asynchronous_operation)
    {
    case _operation_none:
    {
        c_gui_screen_widget *progress = (c_gui_screen_widget *)get_child_widget(_gui_screen, _string_id_gui__in_progress);
        if (progress != 0)
        {
            bool busy = progress->transitioning_out();
            if (!busy && (unsigned long)(gui_screen_game_options_clock_now() - m_progress_dialog_start_time_milliseconds) >= 0xbb8)
            {
                progress->transition_out_with_transition_type(_transition_out_normal, _screen_transition_type_normal);
                m_progress_dialog_start_time_milliseconds = 0;
            }
        }
        break;
    }
    case _operation_save:
        update_save_operation();
        break;
    case _operation_save_as_new:
        update_save_as_new_operation();
        break;
    case _operation_rename:
        update_rename_operation();
        break;
    case _operation_revert_changes:
        m_edit_game_variant.copy_from_and_validate(&m_revert_game_variant);
        m_asynchronous_operation = _operation_none;
        m_confirmation_action = -1;
        m_confirmation_result = _result_indeterminate;
        break;
    default:
        // match: 0x4ec5d8: unreachable hint omits dead branch check
        __assume(0);
    }

    c_gui_group_widget *display_group = m_current_display_group_widgets[1];
    if (display_group != 0)
    {
        long name = can_save_settings((e_game_engine_type)m_edit_game_variant.m_game_engine_index)
            ? _string_id_gui__button_key_game_options_party_leader
            : _string_id_gui__button_key_game_options_non_party_leader;
        if (display_group->m_name != name)
            gui_screen_widget_load_display_group_by_name(this, c_gui_screen_widget::_display_group_type_button_key, name);
    }
    c_gui_screen_widget::update(current_milliseconds);
}

// @address 0x4ec748 ?update_save_operation@c_gui_screen_game_options@@QAAXXZ
void c_gui_screen_game_options::update_save_operation()
{
    bool completed = false;
    long *request = &this->m_write_variant_task;
    bool success = false;
    if (*request != -1)
    {
        if (gui_screen_game_options_synchronized_read(&this->m_async_complete) == 1)
        {
            completed = true;
            if (gui_screen_game_options_synchronized_read(&this->m_async_success) == 1)
            {
                success = true;
                this->propagate_changes_to_variant_without_saving((e_controller_index)this->m_asynchronous_operation_controller);
            }
            else
            {
                g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
            }
            *request = -1;
        }
    }
    else
    {
        g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
        completed = true;
    }
    if (completed)
    {
        long *content_item = (long *)&this->m_content_item_index.value;
        if (gui_screen_game_options_synchronized_read((const c_synchronized_long *)content_item) != -1)
        {
            e_controller_index controller = (e_controller_index)this->m_asynchronous_operation_controller;
            c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(controller);
            long index = gui_screen_game_options_synchronized_read((const c_synchronized_long *)content_item);
            content_catalogue_content_item_unmount(catalogue, index, false);
            __lwsync();
            _InterlockedExchange(content_item, -1);
        }
        this->m_asynchronous_operation = _operation_none;
        this->m_confirmation_action = -1;
        this->m_confirmation_result = _result_indeterminate;
        if (success)
            game_variant_copy_from_unsafe(&this->m_revert_game_variant, &this->m_edit_game_variant);
    }
}






// @address 0x4ee218 ?propagate_changes_from_newly_created_game_variant_file@c_gui_screen_game_options@@IAAXW4e_controller_index@@J@Z
void c_gui_screen_game_options::propagate_changes_from_newly_created_game_variant_file(e_controller_index controller, long content_item_index)
{
    const c_content_catalogue *catalogue = (const c_content_catalogue *)&content_catalogues().user_catalogues[controller];
    char path[256];
    path[0] = 0;
    bool success = false;
    if (content_catalogue_content_item_get_game_file_path(catalogue, content_item_index, path, 256))
        success = true;

    if (success)
    {
        wchar_t description[256];
        description[0] = 0;
        utf8_string_to_wchar_string((const utf8 *)m_edit_game_variant.get_active_variant()->m_metadata.description, description, 256, NULL);

        long engine_type = m_edit_game_variant.m_game_engine_index;
        unsigned __int64 unique_id = game_variant_get_unique_id(&m_edit_game_variant);
        s_saved_game_item_metadata record;
        saved_game_item_metadata_initialize(&record, controller, game_engine_index_to_saved_game_file_type((e_game_engine_type)engine_type),
            m_edit_game_variant.get_name(), description, unique_id, 956);
        record.game_engine_index = m_edit_game_variant.m_game_engine_index;

        s_ui_saved_game_item_metadata metadata;
        ui_saved_game_item_metadata_set(&metadata, &record);
        bool is_new = content_catalogue_content_item_is_new(catalogue, content_item_index);
        bool corrupt = content_catalogue_content_item_is_corrupt(catalogue, content_item_index);
        s_file_reference file;
        c_gui_game_variant_selected_item selected_item(&metadata, _gui_stored_item_location_saved_game_file, controller,
            file_reference_create_from_path(&file, path, false), -1, -1, corrupt, is_new);
        g_gui_pregame_setup_manager.set_selected_item(controller, (const c_gui_selected_item *)&selected_item, false, -1);
    }
}


static __forceinline bool gui_screen_game_options_user_is_editing_setting(const c_gui_screen_game_options *screen)
{
#if !defined(_XBOX) || defined(__clang__)
    if (host_option_by_parameter(screen->m_editing_parameter))
        return true;
#endif
    return screen->m_editing_parameter >= 0 && screen->m_editing_parameter < k_number_of_editable_game_variant_parameters;
}

static __forceinline void gui_screen_game_options_finish_editing_setting(c_gui_screen_game_options *screen)
{
    screen->m_editing_parameter = -1;
}

// @address 0x4ee360 ?back_out_from_current_editing_category@c_gui_screen_game_options@@IAA_NW4e_controller_index@@@Z
bool c_gui_screen_game_options::back_out_from_current_editing_category(enum e_controller_index controller_index)
{
    bool result = true;

    if (gui_screen_game_options_user_is_editing_setting(this))
    {
        gui_screen_game_options_finish_editing_setting(this);
        result = false;
    }
    else if (m_setting_stack_depth >= 0)
    {
        long transition = m_setting_stack_depth > 0 ? _screen_transition_type_cycle_previous : _screen_transition_type_normal;

        transition_out_with_transition_type(_transition_out_back_out, (e_screen_transition_type)transition);

        m_settings_history_stack[m_setting_stack_depth].template_category = -1;
        m_settings_history_stack[m_setting_stack_depth].interface_category = -1;
        m_settings_history_stack[m_setting_stack_depth].focused_element_handle = -1;
        m_setting_stack_depth--;

        if (m_setting_stack_depth >= 0)
        {
            long category = m_settings_history_stack[m_setting_stack_depth].template_category;
            long parent_category = m_settings_history_stack[m_setting_stack_depth].interface_category;
            long item = m_settings_history_stack[m_setting_stack_depth].focused_element_handle;

            c_load_game_options_screen_message *message = new (0, 0, _ui_allocation_marker_dummy) c_load_game_options_screen_message(
                _string_id_gui__game_options,
                controller_index,
                get_render_window(),
                m_layered_position,
                &m_edit_game_variant,
                &m_revert_game_variant,
                (e_game_engine_category)category,
                (e_game_engine_category)parent_category,
                item,
                m_settings_history_stack,
                m_setting_stack_depth);
            if (message)
            {
                message->m_transition_type = _screen_transition_type_cycle_previous;
                ::user_interface_messaging_post(message);
            }
        }
        else if (gui_screen_game_options_can_edit())
        {
            propagate_changes_to_variant_without_saving(controller_index);
        }
    }

    return result;
}

// @address 0x4edfb8 ?handle_controller_input_message@c_gui_screen_game_options@@UAA_NPBVc_controller_input_message@@@Z
bool c_gui_screen_game_options::handle_controller_input_message(class c_controller_input_message const *p0)
{
    const c_controller_input_message *message = p0;
    bool handled = false;
    if (message->get_event_type() == _event_type_button_press)
    {
        switch (message->get_component())
        {
        case _controller_component_button_b:
        case _controller_component_button_back:
            if (gui_screen_game_options_allow_user_to_transition(this))
                handled = back_out_from_current_editing_category(message->get_controller());
            break;
        case _controller_component_button_x:
            if (can_save_settings((e_game_engine_type)m_edit_game_variant.m_game_engine_index))
            {
                s_gui_game_setup_storage *setup = global_preferences_get_game_setup_storage();
                bool existing = false;
                if (setup->multiplayer.game_variant_settings.only_local.valid && setup->multiplayer.game_variant_settings.only_local.location == _gui_stored_item_location_saved_game_file)
                {
                    s_file_reference file;
                    long controller = message->get_controller();
                    s_file_reference *reference = file_reference_create_from_path(&file, setup->multiplayer.game_variant_settings.only_local.file_path, false);
                    if (content_catalogue_content_item_try_and_get_from_file_reference((const c_content_catalogue *)&content_catalogues().user_catalogues[controller],
                        reference) != -1)
                        existing = true;
                }
                long dialog_name;
                if (existing)
                    dialog_name = _string_id_gui_dialog__variant_save_options_dirty;
                else
                    dialog_name = _string_id_gui_dialog__variant_save_options;
                void *memory = user_interface_malloc_tracked(sizeof(c_load_dialog_screen_message), 0, 0);
                if (memory)
                {
                    long name = m_name;
                    e_controller_index controller = message->get_controller();
                    c_load_dialog_screen_message *dialog = new (memory) c_load_dialog_screen_message(
                        controller, get_render_window(), _string_id_gui__top_most, dialog_name, name);
                    if (dialog)
                    {
                        ::user_interface_messaging_post(dialog);
                        handled = true;
                    }
                }
            }
            break;
        }
    }
    if (!handled)
        handled = c_gui_screen_widget::handle_controller_input_message(p0);
    return handled;
}


static __forceinline bool gui_screen_game_options_base_handle_list_item_chosen()
{
    return false;
}

static __forceinline c_gui_list_item_widget *gui_screen_game_options_get_focused_widget(c_gui_screen_game_options *screen)
{
    return (c_gui_list_item_widget *)screen->get_focused_widget();
}

static __forceinline void gui_screen_game_options_set_variant_author(c_gui_screen_game_options *screen, e_controller_index controller_index)
{
    s_saved_game_item_metadata metadata;
    memcpy(&metadata, &screen->m_edit_game_variant.get_active_variant()->m_metadata, sizeof(metadata));
    c_controller_interface *controller = &g_controller_globals.controller[controller_index];
    memset(metadata.author, 0, sizeof(metadata.author));
    if (controller->is_signed_in_to_live())
    {
        const wchar_t *source = controller->m_display_name;
        char *destination = metadata.author;
        long remaining = 16;
        wchar_t character;
        do
        {
            character = *source;
            if (remaining == 1)
                *destination = 0;
            else if (character <= 127)
                *destination = (char)character;
            else
                *destination = '?';
            ++source;
            ++destination;
            --remaining;
        } while (character != 0 && remaining > 0);
    }
    unsigned __int64 xuid = 0;
    if (controller->m_user_index >= 0 && controller->m_user_index < 4)
        xuid = g_network_session_interface_local_users[controller->m_user_index].xuid;
    metadata.author_xuid = xuid;
    metadata.author_is_xuid_online = ((const c_controller_interface *)controller)->is_signed_in_to_live();
    c_game_engine_base_variant *base = (c_game_engine_base_variant *)screen->m_edit_game_variant.get_active_variant();
    base->set_built_in(false);
    game_engine_base_variant_set_metadata((s_game_engine_base_variant_metadata_view *)base, &metadata);
}

// @address 0x4ed700 ?handle_list_item_chosen@c_gui_screen_game_options@@UAA_NPBVc_controller_input_message@@JPAVc_gui_list_item_widget@@PAVc_gui_data@@@Z
bool c_gui_screen_game_options::handle_list_item_chosen(
    const c_controller_input_message *message, long list_name, c_gui_list_item_widget *list_item_widget, c_gui_data *data)
{
    bool handled = false;

    switch (list_name)
    {
    case _string_id_gui__game_options:
        if (gui_screen_game_options_allow_user_to_transition(this))
        {
            long element_handle = list_item_widget->get_element_handle();
            s_game_variant_category_block option;
            if (data->get_element(element_handle, &option, sizeof(option)))
            {
#if !defined(_XBOX) || defined(__clang__)
                if (const s_host_option *host = host_option_by_name(option.category_name))
                {
                    c_gui_list_widget *list = gui_widget_get_parent_list(list_item_widget);
                    if (list && gui_screen_game_options_can_edit() && !host->locked() &&
                        list->invoke_submenu(_string_id_gui__spinner, host->name, false))
                    {
                        m_editing_parameter = host->parameter;
                        c_gui_list_widget *spinner = list_item_widget->get_child_list_widget(_string_id_gui__spinner);
                        if (spinner)
                            spinner->set_focused_element_handle(host->get(), false);
                        handled = true;
                    }
                    break;
                }
#endif
                if (option.player_trait_template_tag.index != -1)
                {
                    const s_game_variant_option_tag *definition = option.player_trait_template_tag.index != NONE
                        ? (const s_game_variant_option_tag *)tag_get(option.player_trait_template_tag.group_tag, option.player_trait_template_tag.index)
                        : NULL;
                    long template_setting = option.player_trait_category;
                    long category = definition->item_count > 0 ? definition->entries[0].category : -1;
                    if (category != -1 && m_setting_stack_depth >= 0 && (unsigned long)m_setting_stack_depth < 16)
                    {
                        m_settings_history_stack[m_setting_stack_depth].focused_element_handle = element_handle;
                        ++m_setting_stack_depth;
                        c_load_game_options_screen_message *load_message = new (0, 0, _ui_allocation_marker_dummy) c_load_game_options_screen_message(
                            _string_id_gui__game_options,
                            message->get_controller(),
                            get_render_window(),
                            m_layered_position,
                            &m_edit_game_variant,
                            &m_revert_game_variant,
                            (e_game_engine_category)template_setting,
                            (e_game_engine_category)category,
                            -1,
                            m_settings_history_stack,
                            m_setting_stack_depth);
                        if (load_message)
                        {
                            load_message->m_transition_type = _screen_transition_type_cycle_next;
                            ::user_interface_messaging_post(load_message);
                            handled = true;
                        }
                    }
                }
                if (!handled)
                {
                    if (option.subcategory_tag.index != -1)
                    {
                        const s_game_variant_option_tag *definition = option.subcategory_tag.index != NONE
                            ? (const s_game_variant_option_tag *)tag_get(option.subcategory_tag.group_tag, option.subcategory_tag.index)
                            : NULL;
                        long template_setting = gui_screen_game_options_get_template_setting(this);
                        long category = definition->item_count > 0 ? definition->entries[0].category : -1;
                        if (category != -1 && m_setting_stack_depth >= 0 && (unsigned long)m_setting_stack_depth < 16)
                        {
                            m_settings_history_stack[m_setting_stack_depth].focused_element_handle = element_handle;
                            ++m_setting_stack_depth;
                            c_load_game_options_screen_message *load_message = new (0, 0, _ui_allocation_marker_dummy) c_load_game_options_screen_message(
                                _string_id_gui__game_options,
                                message->get_controller(),
                                get_render_window(),
                                m_layered_position,
                                &m_edit_game_variant,
                                &m_revert_game_variant,
                                (e_game_engine_category)template_setting,
                                (e_game_engine_category)category,
                                -1,
                                m_settings_history_stack,
                                m_setting_stack_depth);
                            if (load_message)
                            {
                                load_message->m_transition_type = _screen_transition_type_cycle_next;
                                ::user_interface_messaging_post(load_message);
                                handled = true;
                            }
                        }
                    }
                    else if (option.value_pair_tag.index != -1)
                    {
                        if (gui_screen_game_options_can_edit())
                        {
                            const s_game_variant_option_tag *definition = option.value_pair_tag.index != NONE
                                ? (const s_game_variant_option_tag *)tag_get(option.value_pair_tag.group_tag, option.value_pair_tag.index)
                                : NULL;
                            long parameter = gui_screen_game_options_get_template_setting(this) != -1
                                ? get_player_trait_parameter_from_template_parameter(
                                      (e_game_engine_category)gui_screen_game_options_get_template_setting(this), definition->parameter)
                                : definition->parameter;
                            if (((c_gui_list_widget *)gui_widget_get_parent_list((c_gui_widget *)list_item_widget))
                                    ->invoke_submenu(_string_id_gui__spinner, definition->item_count, false))
                            {
                                c_gui_list_widget *submenu = (c_gui_list_widget *)list_item_widget->get_child_widget(_gui_list, _string_id_gui__spinner);
                                if (submenu)
                                {
                                    const s_text_value_pair_definition *pair_definition = 0;
                                    s_text_value_pair pair;
                                    pair.flags = 0;
                                    short pair_index;
                                    if (::get_text_value_pair_value_from_variant_parameter_value(&m_edit_game_variant, (e_game_variant_parameter)parameter,
                                        definition->parameter, &pair, &pair_index, &pair_definition)
                                        && pair_index != -1)
                                        submenu->set_focused_element_handle(pair_index, false);
                                }
                                m_editing_parameter = definition->parameter;
                                handled = true;
                            }
                        }
                    }
                }
            }
        }
        break;
    case _string_id_gui__spinner:
        if (gui_screen_game_options_can_edit() && gui_screen_game_options_user_is_editing_setting(this))
        {
            c_gui_list_item_widget *focused_widget = gui_screen_game_options_get_focused_widget(this);
            c_gui_list_item_widget *focused_item = (focused_widget && focused_widget->m_type == _gui_list_item) ? focused_widget : 0;
            c_gui_list_widget *parent_list =
                focused_item ? (c_gui_list_widget *)gui_widget_get_parent_list((c_gui_widget *)focused_item) : 0;
            c_gui_data *datasource = parent_list ? parent_list->get_data() : 0;
            long handle = focused_item ? focused_item->get_element_handle() : -1;
#if !defined(_XBOX) || defined(__clang__)
            if (const s_host_option *host = host_option_by_parameter(m_editing_parameter))
            {
                if (datasource && show_host_options(gui_screen_game_options_get_interface_setting(this)))
                    host->set(handle);
            }
            else
#endif
            if (datasource)
            {
                long template_setting = gui_screen_game_options_get_template_setting(this);
                long editing_parameter = m_editing_parameter;
                long parameter = template_setting != -1
                    ? get_player_trait_parameter_from_template_parameter((e_game_engine_category)template_setting, (e_game_variant_parameter)editing_parameter)
                    : editing_parameter;
                e_text_value_pair_parameter_type type = c_game_variant::get_expected_game_engine_setting_parameter_type((e_game_variant_parameter)parameter);
                switch (type)
                {
                case _integer_value:
                {
                    long integer_value;
                    if (datasource->get_integer_value(handle, _string_id_global__value, &integer_value)
                        && m_edit_game_variant.set_integer_game_engine_setting((e_game_variant_parameter)parameter, integer_value))
                        gui_screen_game_options_set_variant_author(this, message->m_controller);
                    break;
                }
                case _string_id_value:
                {
                    long string_id_value;
                    if (datasource->get_string_id_value(handle, _string_id_global__value, &string_id_value)
                        && m_edit_game_variant.set_string_id_game_engine_setting((e_game_variant_parameter)parameter, string_id_value))
                        gui_screen_game_options_set_variant_author(this, message->m_controller);
                    break;
                }
                }
            }
            if (focused_item)
                handled = focused_item->handle_widget_back_out();
        }
        gui_screen_game_options_finish_editing_setting(this);
        break;
    }
    if (!handled)
        handled = gui_screen_game_options_base_handle_list_item_chosen();
    return handled;
}


// @address 0x4ec8b8 ?update_save_as_new_operation@c_gui_screen_game_options@@QAAXXZ
void c_gui_screen_game_options::update_save_as_new_operation()
{
    bool finished = false;
    bool copy_edited = false;
    const wchar_t *verify_strings[4];
    s_saved_game_item_metadata packed_metadata;
    s_file_reference progress_file;
    wchar_t variant_name[256];
    s_ui_saved_game_item_metadata content_metadata;

    if (m_keyboard_task && m_keyboard_task->get_controller_index() >= 0 && m_keyboard_task->get_controller_index() < k_number_of_controllers)
    {
        if (!m_keyboard_task->busy())
        {
            if (m_keyboard_task->get_task_state() == _overlapped_task_state_succeeded)
            {
                c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(m_keyboard_task->get_controller_index());
                ((c_static_wchar_string<256> *)variant_name)->set(m_keyboard_task->get_keyboard_results());
                content_catalogue_trim_whitespace((unsigned short *)variant_name);
                long engine_type = m_edit_game_variant.m_game_engine_index;
                if (content_catalogue_has_storage_device(catalogue)
                    && content_catalogue_verify_name_or_show_error(catalogue, m_keyboard_task->get_controller_index(), variant_name,
                    game_engine_index_to_game_content_type((e_game_engine_type)engine_type)))
                {
                    wchar_t *name_buffer = (wchar_t *)m_virtual_keyboard_results_buffer;
                    ustrnzcpy(name_buffer, variant_name, 256);
                    if (network_squad_session_get_session_class() == _network_session_class_xbox_live)
                    {
                        verify_strings[0] = name_buffer;
                        e_language language = get_current_language();
                        c_string_verify_task *verify_task = &m_string_verify_task;
                        string_verify_task_initialize(verify_task, language, verify_strings, 1);
                        overlapped_task_start_internal((c_overlapped_task *)verify_task,
                            "..\\interface\\gui_screens\\game_options\\gui_screen_game_options.cpp" /* __FILE__ */, 0x300);
                    }
                    else
                    {
                        finished = start_create_game_variant(name_buffer);
                    }
                }
                else
                {
                    finished = true;
                }
            }
            else
            {
                finished = true;
            }
            m_keyboard_task->reset();
            m_keyboard_task->set_controller_index(k_no_controller);
            m_keyboard_task = 0;
        }
    }
    else if (m_string_verify_task.m_strings_to_verify_count > 0)
    {
        c_overlapped_task *verify_task = &m_string_verify_task;
        if (!verify_task->busy())
        {
            if (m_string_verify_task.m_results[0])
            {
                finished = start_create_game_variant((const wchar_t *)m_virtual_keyboard_results_buffer);
            }
            else if (!(unsigned long)m_progress_dialog_start_time_milliseconds)
            {
                void *memory = user_interface_malloc_tracked(sizeof(c_load_dialog_screen_message), 0, 0);
                c_load_dialog_screen_message *message = memory
                    ? new (memory) c_load_dialog_screen_message(m_asynchronous_operation_controller, get_render_window(),
                        m_name, _string_id_gui_dialog__confirm_bad_name, m_name)
                    : 0;
                if (message)
                {
                    message->set_parent_screen_index(m_screen_index);
                    ::user_interface_messaging_post(message);
                    m_confirmation_action = _save_as_new;
                    m_confirmation_result = _result_indeterminate;
                }
                else
                {
                    finished = true;
                }
            }
            verify_task->reset();
        }
    }
    else if (m_confirmation_action == _save_as_new)
    {
        switch (m_confirmation_result)
        {
        case _result_confirmation:
            finished = start_create_game_variant(m_edit_game_variant.get_name());
            m_confirmation_action = -1;
            m_confirmation_result = _result_indeterminate;
            break;
        case _result_cancellation:
            m_confirmation_action = -1;
            m_confirmation_result = _result_indeterminate;
            finished = true;
            break;
        }
    }
    else if (m_create_new_variant_task != -1)
    {
        if (m_async_complete.peek() == 1)
        {
            if (m_async_success.peek() == 1)
            {
                if (m_content_item_index.peek() != -1)
                {
                    copy_edited = true;
                    s_blffile_game_variant *blf = &m_variant_on_disk;
                    setup_game_variant_for_write(blf, (const wchar_t *)m_virtual_keyboard_results_buffer, &m_edit_game_variant, true);
                    long write_handle = saved_game_files_write(m_asynchronous_operation_controller, m_content_item_index.peek(),
                        m_variant_on_disk.get_metadata().file_type, blf, 0x3bc, &m_async_success, &m_async_complete);
                    m_write_new_variant_task = write_handle;
                    if (write_handle == -1)
                    {
                        g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
                        finished = true;
                    }
                }
                else
                {
                    g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
                    finished = true;
                }
            }
            else
            {
                g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
            }
            m_create_new_variant_task = -1;
        }
    }
    else if (m_write_new_variant_task != -1)
    {
        if (m_async_complete.peek() == 1)
        {
            finished = true;
            if (m_async_success.peek() == 1)
            {
                copy_edited = true;
                c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(m_asynchronous_operation_controller);
                if (content_catalogue_has_storage_device(catalogue)
                    && content_catalogue_content_item_get_game_file_reference(catalogue, m_content_item_index.peek(), &progress_file)
                    && content_catalogue_content_item_get_saved_game_metadata(catalogue, m_content_item_index.peek(), &packed_metadata))
                {
                    ui_saved_game_item_metadata_set(&content_metadata,
                        &packed_metadata);
                    c_gui_game_variant_selected_item selected_item(&content_metadata, _gui_stored_item_location_saved_game_file,
                        m_asynchronous_operation_controller, &progress_file, -1, -1, false, true);
                    g_gui_pregame_setup_manager.set_selected_item(m_asynchronous_operation_controller,
                        (const c_gui_selected_item *)&selected_item, false, m_screen_index);
                }
                long content_item = m_content_item_index.peek();
                if (content_item != -1)
                {
                    propagate_changes_from_newly_created_game_variant_file(m_asynchronous_operation_controller, content_item);
                }
            }
            else
            {
                g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
            }
            m_write_new_variant_task = -1;
        }
    }
    else
    {
        g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
        finished = true;
    }

    if (finished)
    {
        m_asynchronous_operation = _operation_none;
        m_confirmation_action = -1;
        m_confirmation_result = _result_indeterminate;
        if (copy_edited)
            game_variant_copy_from_unsafe(&m_revert_game_variant, &m_edit_game_variant);
        if (m_content_item_index.peek() != -1)
        {
            c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(m_asynchronous_operation_controller);
            content_catalogue_content_item_unmount(catalogue, m_content_item_index.peek(), false);
            __lwsync();
            _InterlockedExchange((long *)&m_content_item_index, -1);
        }
    }
}



// @address 0x4ecfa0 ?update_rename_operation@c_gui_screen_game_options@@QAAXXZ
void c_gui_screen_game_options::update_rename_operation()
{
    bool finished = false;
    bool copy_edited = false;
    s_file_reference file;

    if (m_keyboard_task && m_keyboard_task->get_controller_index() >= 0 && m_keyboard_task->get_controller_index() < k_number_of_controllers)
    {
        if (!m_keyboard_task->busy())
        {
            if (m_keyboard_task->get_task_state() == _overlapped_task_state_succeeded)
            {
                ustrnzcpy_inline((wchar_t *)m_virtual_keyboard_results_buffer, m_keyboard_task->get_keyboard_results(), 256);
                finished = start_create_game_variant((const wchar_t *)m_virtual_keyboard_results_buffer);
            }
            else
            {
                finished = true;
            }
            m_keyboard_task->reset();
            m_keyboard_task->set_controller_index(k_no_controller);
            m_keyboard_task = 0;
        }
    }
    else if (m_create_new_variant_task != -1)
    {
        if (m_async_complete.peek() == 1)
        {
            if (m_async_success.peek() == 1)
            {
                if (m_content_item_index.peek() != -1)
                {
                    copy_edited = true;
                    s_blffile_game_variant *blf = &m_variant_on_disk;
                    setup_game_variant_for_write(blf, (const wchar_t *)m_virtual_keyboard_results_buffer, &m_edit_game_variant, false);
                    long engine_type = m_edit_game_variant.m_game_engine_index;
                    long write_handle = saved_game_files_write(m_asynchronous_operation_controller, m_content_item_index.peek(),
                        (long)game_engine_index_to_saved_game_file_type((e_game_engine_type)engine_type), blf, 0x3bc, &m_async_success, &m_async_complete);
                    m_write_new_variant_task = write_handle;
                    if (write_handle == -1)
                    {
                        g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
                        finished = true;
                    }
                }
                else
                {
                    g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
                    finished = true;
                }
            }
            else
            {
                g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__save_game_variant_failed, 0, 0, k_any_controller, false, true);
            }
            m_create_new_variant_task = -1;
        }
    }
    else if (m_write_new_variant_task != -1)
    {
        if (m_async_complete.peek() == 1)
        {
            finished = true;
            if (m_async_success.peek() == 1)
            {
                copy_edited = true;
                long content_item_index = m_content_item_index.peek();
                if (content_item_index != -1)
                    propagate_changes_from_newly_created_game_variant_file(m_asynchronous_operation_controller, content_item_index);
                if (m_multiplayer_setup.game_variant_settings.only_local.valid
                    && m_multiplayer_setup.game_variant_settings.only_local.location == _gui_stored_item_location_saved_game_file)
                {
                    c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(m_asynchronous_operation_controller);
                    long content_item = content_catalogue_content_item_try_and_get_from_file_reference(catalogue,
                        file_reference_create_from_path(&file, m_multiplayer_setup.game_variant_settings.only_local.file_path, false));
                    if (content_item != -1)
                        m_delete_edit_variant_task = saved_game_files_delete(
                            m_asynchronous_operation_controller, content_item, &m_async_success, &m_async_complete);
                    if (m_delete_edit_variant_task != -1)
                        finished = false;
                }
            }
            m_write_new_variant_task = -1;
        }
    }
    else if (m_delete_edit_variant_task != -1)
    {
        if (m_async_complete.peek() == 1)
        {
            finished = true;
            if (m_async_success.peek() == 1)
                copy_edited = true;
            m_delete_edit_variant_task = -1;
        }
    }
    else
    {
        finished = true;
    }

    if (finished)
    {
        if (m_content_item_index.peek() != -1)
        {
            c_content_catalogue *catalogue = gui_screen_game_options_get_catalogue(m_asynchronous_operation_controller);
            content_catalogue_content_item_unmount(catalogue, m_content_item_index.peek(), false);
            __lwsync();
            _InterlockedExchange((long *)&m_content_item_index, -1);
        }
        m_asynchronous_operation = _operation_none;
        m_confirmation_action = -1;
        m_confirmation_result = _result_indeterminate;
        if (copy_edited)
            game_variant_copy_from_unsafe(&m_revert_game_variant, &m_edit_game_variant);
    }
}

typedef char game_options_packed_author_offset[(offsetof(s_saved_game_item_metadata, author_xuid) == 0xc0) ? 1 : -1];
typedef char game_options_record_author_offset[(offsetof(s_saved_game_item_metadata, author_xuid) == 0xc0) ? 1 : -1];
