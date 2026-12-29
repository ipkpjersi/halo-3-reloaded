// interfacelibxbox/gui_selected_items_game_variant.obj: from the records 0x243ad8 0x4ecdf0 0x4ece70 0x4ecf40 0x4ed180 0x4ed200 0x4ed368 0x4ed4f0 0x4ed5d8 0x4ed5e0 0x4ed650 0x4ed6f8 0x4ed720 0x4ed7d0 0x4ed960 0x4eda00 0x4eda50 0x4eda68 0x4edc48 0x4edcd0 0x4eddb8 0x4eddf0 0x4ede00 0x4edf88 0x4ee130 0x4ee148 0x4ee178 0x4f4038
// @flags /TP /O2
#include "tag_files/files_windows_types.h"
#include "tag_files/tag_types.h"
#include "shell/utility_drive.h"
// @address 0x8c3f05 g_utility_drive_mounted
#include <string.h>
#include "game/game_types.h"
#include "shell/shell.h"
#include "game/game_globals.h"
#include "interface/gui_data.h"
#include "memory/static_arrays.h"
#include "interface/user_interface.h"
#include "interface/gui_selected_items_game_variant.h"
#include "interface/gui_selected_items.h"
#include "tag_files/files_windows.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "game/game_engine_group.h"
#include "cseries/async.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/content_catalogue_close.h"
#include "interface/user_interface_error_manager.h"
#include "cache/cache_files.h"
#include "scenario/scenario.h"
#include "saved_games/content_item_types.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"
#include "saved_games/content_catalogue_types.h"
#include "saved_games/content_catalogue_iteration.h"
#include "saved_games/saved_game_item_metadata.h"
#include "game/game_engine_variant_lookup.h"
#include "text/string_list_strings.h"
#include "cseries/crt_xdk.h"
#include "interface/gui_selected_items_game_variant_dependencies.h"
// @address 0x254688 ?game_engine_tag_defined_variant_get_default_variant_count@@YAJW4e_game_engine_type@@@Z
// @address 0x506e80 ?get_file_path@c_gui_game_variant_selected_item@@UBA_NPADJ@Z
// @address 0x507068 ?add_game_engine@c_gui_game_variant_category_datasource@@AAAXPAVc_gui_data@@W4e_game_engine_type@@@Z
// @address 0x5071f0 ?get_game_engine_sort_order@c_gui_game_variant_category_datasource@@KAJPAVc_gui_data@@J@Z
// @address 0x5072d8 ?get_current_item_count_internal@c_gui_game_variant_category_datasource@@MAAJXZ
// @address 0x5072e0 ?get_text_value@c_gui_game_variant_category_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x5073f8 ?get_string_id_value@c_gui_game_variant_category_datasource@@UAA_NJJPAJ@Z
// @address 0x507660 ??4c_gui_game_variant_selected_item@@QAAAAV0@ABV0@@Z
// @address 0x507750 ?update@c_gui_game_variant_subitem_selectable_item_datasource@@UAAXXZ
// @address 0x5078a0 ?get_integer_value@c_gui_game_variant_subitem_selectable_item_datasource@@UAA_NJJPAJ@Z
// @address 0x507b08 ?get_string_id_value@c_gui_game_variant_subitem_selectable_item_datasource@@UAA_NJJPAJ@Z
// @address 0x507c38 ?update_autosave_enumeration@c_gui_game_variant_subitem_selectable_item_datasource@@QAAXXZ
// @address 0x507dc0 gui_game_variant_subitem_selectable_item_datasource_update_content_enumeration
// @address 0x506b70 ??0c_gui_game_variant_selected_item@@QAA@PBUs_ui_saved_game_item_metadata@@W4e_gui_selected_item_location@@JPBUs_file_reference@@JJ_N3@Z
// @address 0x507f68 ?is_busy@c_gui_game_variant_subitem_selectable_item_datasource@@UAA_NXZ
// @address 0x507bf0 ?get_gui_selected_item@c_gui_game_variant_subitem_selectable_item_datasource@@UBAPBVc_gui_selected_item@@J@Z
// @address 0x507c28 ?get_current_item_count_internal@c_gui_game_variant_subitem_selectable_item_datasource@@MAAJXZ
// @address 0x507420 ??_Gc_gui_game_variant_subitem_selectable_item_datasource@@UAAPAXI@Z
// @address 0x507420 ??_Ec_gui_game_variant_subitem_selectable_item_datasource@@UAAPAXI@Z
// @address 0x506988 ?game_variant_category_sort_proc@@YAHPBX0@Z
// @address 0x507f80 game_variant_selected_item_sort_proc
// @address 0x50a118 ?get_column_names@c_gui_game_variant_category_datasource@@UAAXQAJPAJ@Z
// @address 0x1bea30 ?file_location_get_full_path@@YAXFPBDPADJ@Z
// @address 0x2d1a28 ?game_engine_settings_try_and_get@@YAPBUs_game_engine_settings_definition@@XZ
// @address 0x5a4760 memset
// @address 0x1fbfc8 ?length@?$c_static_wchar_string@$0EAA@@@QBAJXZ
// @address 0x1cfcc8 ?set@?$c_static_wchar_string@$0BAA@@@QAAXPB_W@Z
// @address 0x1cfd40 ?set@?$c_static_wchar_string@$0EAA@@@QAAXPB_W@Z
// @address 0x7f0684 ?global_game_globals@@3PAUs_game_globals@@A
// @address 0x7f0f8c ?global_tag_instances@@3PBUcache_file_tag_instance@@B
// @address 0x506af0 ??0c_gui_game_variant_selected_item@@QAA@XZ
// @address 0x575cc ??_7c_gui_game_variant_selected_item@@6B@
// @address 0x506f00 ?initialize@c_gui_game_variant_category_datasource@@UAA_NJ@Z
// @address 0x507a80 ?get_text_value@c_gui_game_variant_subitem_selectable_item_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x9b110 ?interface_get_global_datasource@@YAPAVc_gui_data@@J@Z
#include "game/game_engine_settings_definitions.h"
#include "tag_files/file_reference.h"
#include "interface/gui_simple_selected_item.h"

#include "interface/gui_game_variant_datasource_types.h"
#include "tag_files/string_ids.h"
class c_gui_selected_item;

#include "game/game_variant.h"
#include "game/game_engine_base_variant.h"

// the autosave queue variant of the enumeration.


#include "saved_games/saved_game_file_types.h"
#include "cseries/async_helpers.h"
#include "saved_games/saved_game_variant_file_types.h"
#include "game/game_engine_variant_display.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#if !defined(_XBOX) || defined(__clang__)
#include "game/custom_game_presets.h"
#include "game/game_options.h"
#include "interface/gui_game_mode_types.h"
#include "memory/bitstream.h"
#include "networking/logic/network_session_interface.h"

namespace custom_presets
{
    static void metadata_for(const preset &entry, s_saved_game_item_metadata *metadata)
    {
        saved_game_item_metadata_initialize(metadata, -1, game_engine_index_to_saved_game_file_type(entry.engine),
            entry.name, entry.description, 0, 0x3bc);
        metadata->game_engine_index = entry.engine;
        metadata->author[0] = 0;
        metadata->date = 0;
    }

    static bool load(const preset &entry, c_game_variant *variant)
    {
        // Build one variant on selection. No dependency on a server connection,
        // playlist cache, storage device or the current matchmaking playlist.
        s_saved_game_item_metadata metadata;
        metadata_for(entry, &metadata);
        unsigned char buffer[512] = {};
        c_bitstream packet;
        bitstream_construct(&packet, buffer, sizeof(buffer));
        packet.begin_writing(1);
        packet.write_integer("engine", entry.engine, 4);
        saved_game_item_metadata_encode(&metadata, &packet);
        write_rules(packet, entry);
        long size = 0;
        packet.finish_writing(&size);
        if (packet.error_occurred())
            return false;
        packet.begin_reading();
        bool valid = game_variant_decode(variant, &packet) && !packet.error_occurred() &&
            variant->get_game_engine_index() == entry.engine;
        packet.finish_reading();
        return valid;
    }

    static void append(c_gui_game_variant_subitem_selectable_item_datasource *data)
    {
        if (network_life_cycle_squad_session_get_ui_game_mode() != _gui_game_setup_mode_multiplayer)
            return;
        for (long i = 0; i < count && data->m_game_variant_count < SAVED_ITEM_LIST_CAPACITY(data->m_game_variants); ++i)
        {
            const preset &entry = presets[i];
            if (entry.engine != data->m_game_engine_type)
                continue;
            bool duplicate = false;
            for (long j = 0; j < data->m_game_variant_count; ++j)
            {
                const c_gui_game_variant_selected_item &item = data->m_game_variants[j];
                if (item.get_location() == _gui_stored_item_location_built_in && !wcscmp(item.get_title(), entry.name))
                {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate)
                continue;
            s_saved_game_item_metadata metadata;
            metadata_for(entry, &metadata);
            s_ui_saved_game_item_metadata display;
            ui_saved_game_item_metadata_set(&display, &metadata);
            ustrnzcpy_inline(display.description, entry.description, NUMBEROF(display.description));
            data->m_game_variants[data->m_game_variant_count++] = c_gui_game_variant_selected_item(&display,
                _gui_stored_item_location_built_in, data->m_controller_index, 0, first_id + i, first_id + i, false, false);
        }
    }

    // Lobby playlists (port/sdk/online/playlists.cpp) build a preset as choosing it in the Game list does.
    bool load_by_index(long index, c_game_variant *variant)
    {
        return index >= 0 && index < count && load(presets[index], variant);
    }
}
#endif


// 0x4ed7d0

// 0x243ad8
long game_engine_tag_defined_variant_get_default_variant_count(e_game_engine_type game_engine_type)
{
    long result = 0;
    const s_game_engine_settings_definition *settings = game_engine_settings_try_and_get();
    if (settings) {
        switch (game_engine_type) {
        case _game_engine_type_ctf: result = settings->ctf_definitions.count; break;
        case _game_engine_type_slayer: result = settings->slayer_definitions.count; break;
        case _game_engine_type_oddball: result = settings->oddball_definitions.count; break;
        case _game_engine_type_king: result = settings->king_definitions.count; break;
        case _game_engine_type_sandbox: result = settings->sandbox_definitions.count; break;
        case _game_engine_type_vip: result = settings->vip_definitions.count; break;
        case _game_engine_type_juggernaut: result = settings->juggernaut_definitions.count; break;
        case _game_engine_type_territories: result = settings->territories_definitions.count; break;
        case _game_engine_type_assault: result = settings->assault_definitions.count; break;
        case _game_engine_type_infection: result = settings->infection_definitions.count; break;
        }
    }
    return result;
}

c_gui_game_variant_selected_item::c_gui_game_variant_selected_item() :
    c_gui_simple_selected_item(_gui_selection_type_none, L"", L"", c_gui_selected_item::_special_item_type_none,
        _gui_stored_item_location_none, 0, 0)
{
    m_controller_index = -1;
    m_variant_index = -1;
    memset(&m_file_reference, 0, sizeof(m_file_reference));
    m_sort_order = 0;
}

c_gui_game_variant_selected_item::c_gui_game_variant_selected_item(const s_ui_saved_game_item_metadata *metadata,
    e_gui_selected_item_location location, long controller_index, const s_file_reference *file_reference, long variant_index, long sort_order, bool corrupt,
    bool is_new) :
    c_gui_simple_selected_item(_gui_selection_type_game_variant, metadata, location, corrupt, is_new)
{
    this->m_controller_index = controller_index;
    this->m_variant_index = variant_index;
    memset(&this->m_file_reference, 0, sizeof(this->m_file_reference));
    this->m_sort_order = sort_order;
    if (file_reference != 0)
        memcpy(&this->m_file_reference, file_reference, offsetof(s_file_reference, handle));
}

bool c_gui_game_variant_selected_item::get_file_path(char *path, long maximum_characters) const
{
    if (get_location() != _gui_stored_item_location_saved_game_file && get_location() != _gui_stored_item_location_autosave_queue)
        return false;
    const s_file_reference *reference = &m_file_reference;
    file_location_get_full_path(reference->location, reference->path, path, maximum_characters);
    return true;
}

// 0x4ed200

bool c_gui_game_variant_category_datasource::initialize(long name)
{
    m_name = name;
    c_gui_data *global_datasource = interface_get_global_datasource(_string_id_global__game_variant);
    m_game_engine_count = 0;
    if (global_datasource)
    {
        m_game_variants[0].special_item_type = c_gui_selected_item::_special_item_type_recent;
        s_game_variant_category *categories = m_game_variants.m_storage;
        m_game_variants[m_game_engine_count].game_engine_type = _game_engine_type_none;
        m_game_variants[m_game_engine_count].title.set(m_recent_item_name.m_string);
        ((c_static_wchar_string<256> *)m_game_variants[m_game_engine_count].description)->set(m_recent_item_description.m_string);
        m_game_variants[m_game_engine_count].sort_order = -2;
        ++m_game_engine_count;
        if (g_utility_drive_mounted)
        {
            m_game_variants[m_game_engine_count].special_item_type = c_gui_selected_item::_special_item_type_my_file_share;
            m_game_variants[m_game_engine_count].game_engine_type = _game_engine_type_none;
            m_game_variants[m_game_engine_count].title.set(m_file_share_name.m_string);
            ((c_static_wchar_string<256> *)m_game_variants[m_game_engine_count].description)->set(m_file_share_description.m_string);
            m_game_variants[m_game_engine_count].sort_order = -1;
            ++m_game_engine_count;
        }
        for (long game_engine_type = 0; game_engine_type < k_number_of_game_engine_types; ++game_engine_type)
        {
            if (game_engine_type != _game_engine_type_none && game_engine_type != _game_engine_type_sandbox)
                add_game_engine(global_datasource, (e_game_engine_type)game_engine_type);
        }
        qsort(categories, m_game_engine_count, sizeof(s_game_variant_category), game_variant_category_sort_proc);
    }
    return true;
}

// March 82c89e30: public wrapper around the variant's protected virtual.
__forceinline void c_game_engine_base_variant::get_game_engine_description(c_static_wchar_string<1024> *description) const
{
    description->m_string[0] = 0;
    if (global_game_globals != 0 && global_game_globals->multiplayer_globals_index != -1)
    {
        const s_multiplayer_globals_definition *tag_instance =
            TAG_GET('mulg', const s_multiplayer_globals_definition, global_game_globals->multiplayer_globals_index);
        if (tag_instance->universal.count > 0)
        {
            const s_multiplayer_universal_globals_definition *tag = (const s_multiplayer_universal_globals_definition *)tag_instance->universal.address;
            long string_id = get_game_engine_default_description_string_id();
            if (string_id != -1)
                string_list_get_interface_string(tag->multiplayer_text_index, string_id, description);
        }
    }
}

// 0x4ed368
void c_gui_game_variant_category_datasource::add_game_engine(c_gui_data *datasource, e_game_engine_type game_engine_type)
{
    c_static_wchar_string<1024> name;
    c_static_wchar_string<1024> description;
    name.m_string[0] = 0;
    c_game_variant variant;
    build_default_game_variant(&variant, game_engine_type);
    variant.get_active_variant()->get_game_engine_name(&name);
    variant.get_active_variant()->get_game_engine_description(&description);
    if (name.length() > 0 && game_engine_tag_defined_variant_get_default_variant_count(game_engine_type) > 0)
    {
        m_game_variants[m_game_engine_count].special_item_type = c_gui_selected_item::_special_item_type_category;
        m_game_variants[m_game_engine_count].game_engine_type = game_engine_type;
        m_game_variants[m_game_engine_count].title.set(name.m_string);
        ((c_static_wchar_string<256> *)m_game_variants[m_game_engine_count].description)->set(description.m_string);
        s_game_variant_category *category = &m_game_variants[m_game_engine_count];
        category->sort_order = get_game_engine_sort_order(datasource, game_engine_type);
        ++m_game_engine_count;
    }
}

// 0x4ed4f0
long c_gui_game_variant_category_datasource::get_game_engine_sort_order(c_gui_data *datasource, long game_engine_index)
{
    long sort_order = 0;
    for (long element_handle = datasource->get_first_element_handle(); element_handle != -1;
         element_handle = datasource->get_next_element_handle(element_handle))
    {
        long engine_type = -1;
        long engine_sort_order = -1;
        if (datasource->get_integer_value(element_handle, _string_id_gui__game_engine_index, &engine_type) &&
            engine_type == game_engine_index &&
            datasource->get_integer_value(element_handle, _string_id_gui__sort_order, &engine_sort_order))
        {
            sort_order = engine_sort_order;
            break;
        }
    }
    return sort_order;
}

// 0x4ed5d8
long c_gui_game_variant_category_datasource::get_current_item_count_internal()
{
    return m_game_engine_count;
}

// 0x4ed5e0
bool c_gui_game_variant_category_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer)
{
    bool found = false;
    if (element_handle >= 0 && element_handle < m_game_engine_count) {
        switch (value_name) {
        case _string_id_global__title:
            buffer->set(m_game_variants[element_handle].title);
            found = true;
            break;
        case _string_id_global__description:
            buffer->set(m_game_variants[element_handle].description);
            found = true;
            break;
        }
    }
    return found;
}

// 0x4ed650
bool c_gui_game_variant_category_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
    bool valid = false;
    *value = -1;
    if (element_handle >= 0 && element_handle < m_game_engine_count) {
        switch (value_name) {
        case _string_id_global__category:
            *value = m_game_variants[element_handle].game_engine_type;
            valid = true;
            break;
        case _string_id_gui__image_index:
            if (m_game_variants[element_handle].special_item_type == c_gui_selected_item::_special_item_type_recent)
                *value = 0;
            else if (m_game_variants[element_handle].special_item_type == c_gui_selected_item::_special_item_type_my_file_share)
                *value = 11;
            else
                *value = m_game_variants[element_handle].game_engine_type;
            valid = true;
            break;
        case _string_id_gui__special_status:
            *value = m_game_variants[element_handle].special_item_type;
            valid = true;
            break;
        }
    }
    return valid;
}
// 0x4ed6f8
bool c_gui_game_variant_category_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__gametype_image;
        found = true;
    }
    return found;
}

// @address 0x94f90 ?simple_yield_function@@YA_NPAVc_synchronized_long@@@Z

static __forceinline void gui_selected_items_game_variant_internal_async_yield_until_done(
    c_synchronized_long *done, bool with_spinner, bool with_idle, long file, long line)
{
    internal_async_yield_until_done(done, simple_yield_function, with_spinner, with_idle, file, line);
}

// @address 0x507700 ?dispose@c_gui_game_variant_subitem_selectable_item_datasource@@UAAXXZ
void c_gui_game_variant_subitem_selectable_item_datasource::dispose()
{
    m_autosave_enumerator.stop();
}

// 0x4eda50
void c_gui_game_variant_subitem_selectable_item_datasource::update()
{
    if (m_game_engine_type == _game_engine_type_none)
        update_autosave_enumeration();
    else
        gui_game_variant_subitem_selectable_item_datasource_update_content_enumeration(this);
}

// 0x4eda68
bool c_gui_game_variant_subitem_selectable_item_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
    bool valid = false;
    *value = -1;
    if (element_handle >= 0 && element_handle < m_game_variant_count) {
        switch (value_name) {
        case _string_id_global__category:
        case _string_id_gui__image_index: {
            c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
            *value = item->get_game_engine_type();
            valid = true;
            break;
        }
        case _string_id_global__locked: {
            c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
            *value = item->get_location() ? -1 : 0;
            valid = true;
            break;
        }
        case _string_id_gui__corrupt_file: {
            c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
            *value = -(item->get_corrupt() == 0);
            valid = true;
            break;
        }
        case _string_id_gui__item_saved: {
            c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
            if (item->get_location() == _gui_stored_item_location_autosave_queue) {
                s_ui_saved_game_item_metadata metadata;
                const unsigned __int64 *unique_id = (const unsigned __int64 *)item->get_metadata(&metadata);
                *value = (unsigned char)saved_game_files_does_file_exist(m_controller_index, *unique_id);
                valid = true;
                break;
            } else {
                *value = 1;
                valid = true;
                break;
            }
        }
        case _string_id_gui__new: {
            c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
            *value = -(item->get_is_new() == 0);
            valid = true;
            break;
        }
        }
    }
    return valid;
}

// 0x4edc48

bool c_gui_game_variant_subitem_selectable_item_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer)
{
    bool result = false;
    if (element_handle >= 0 && element_handle < m_game_variant_count)
    {
        const c_gui_game_variant_selected_item *item = &m_game_variants[element_handle];
        s_ui_saved_game_item_metadata metadata;
        result = ui_saved_game_item_metadata_get_metadata_text(item->get_metadata(&metadata), value_name, buffer);
    }
    return result;
}

// 0x4edcd0
bool c_gui_game_variant_subitem_selectable_item_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__gametype_variant_image;
        found = true;
    } else if (value_name == _string_id_gui__no_hdd) {
        *value = _string_id_gui__recent_games_no_hdd;
        found = true;
    } else if (value_name == _string_id_gui__no_items) {
        *value = _string_id_gui__recent_games_no_items;
        found = true;
    } else if (value_name == _string_id_gui__item_can_be_saved) {
        *value = _string_id_gui__game_variant_can_be_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_saved) {
        *value = _string_id_gui__game_variant_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_built_in) {
        *value = _string_id_gui__game_variant_built_in;
        found = true;
    } else if (value_name == _string_id_gui__item_options) {
        *value = _string_id_gui__game_variant_options;
        found = true;
    }
    return found;
}

const c_gui_selected_item *c_gui_game_variant_subitem_selectable_item_datasource::get_gui_selected_item(long element_handle) const
{
    const c_gui_game_variant_selected_item *result = 0;
    if (element_handle >= 0 && element_handle < m_game_variant_count)
        result = &m_game_variants[element_handle];
    return (const c_gui_selected_item *)result;
}

// 0x4eddf0
long c_gui_game_variant_subitem_selectable_item_datasource::get_current_item_count_internal()
{
    return m_game_variant_count;
}

// 0x4ede00

void c_gui_game_variant_subitem_selectable_item_datasource::update_autosave_enumeration()
{
    if (!m_enumeration_complete) {
        s_saved_game_item_enumeration_data item;
        while (m_autosave_enumerator.are_items_available() && m_autosave_enumerator.dequeue_item(&item)) {
            if (item.state == s_saved_game_item_enumeration_data::_item_state_ready && m_game_variant_count < SAVED_ITEM_LIST_CAPACITY(m_game_variants)) {
                s_ui_saved_game_item_metadata metadata;
                ui_saved_game_item_metadata_set(&metadata, &item.metadata);
                long index = m_game_variant_count++;
                m_game_variants[index] = c_gui_game_variant_selected_item(&metadata, _gui_stored_item_location_autosave_queue, m_controller_index, &item.file,
                    index + 1, 0, item.state == s_saved_game_item_enumeration_data::_item_state_corrupt, false);
            }
        }
#ifdef HALO3_64BIT
        qsort(m_game_variants, m_game_variant_count, sizeof(m_game_variants[0]), game_variant_selected_item_sort_proc);
#else
        qsort(m_game_variants, m_game_variant_count, 0x2b0, game_variant_selected_item_sort_proc);
#endif
        if (!m_autosave_enumerator.is_busy() && !m_autosave_enumerator.are_items_available())
            m_enumeration_complete = true;
    }
}

extern "C" void gui_game_variant_subitem_selectable_item_datasource_update_content_enumeration(c_gui_game_variant_subitem_selectable_item_datasource *datasource)
{
    if (datasource->m_enumeration_complete)
        return;
    c_content_catalogue *catalogue = &content_catalogues().user_catalogues[datasource->m_controller_index];
    if (!content_catalogue_has_storage_device(catalogue))
        return;
    if (!(bool)((catalogue->m_flags.value >> c_content_catalogue::_enumeration_completed_bit) & 1))
        return;
    long index = content_catalogue_first_content_item_index(catalogue);
    if (index != -1) {
#if !defined(_XBOX) || defined(__clang__)
        // Saved variants take priority when the fixed-size list is full.
        // Before the first sort, extra presets form a contiguous tail.
        while (datasource->m_game_variant_count > 0 &&
               datasource->m_game_variants[datasource->m_game_variant_count - 1].get_sort_order() >= custom_presets::first_id)
            --datasource->m_game_variant_count;
#endif
        do {
            if (datasource->m_game_variant_count >= SAVED_ITEM_LIST_CAPACITY(datasource->m_game_variants))
                break;
            s_saved_game_item_metadata metadata;
            if (content_catalogue_content_item_get_saved_game_metadata(catalogue, index, &metadata)) {
                bool active = content_catalogue_content_item_is_corrupt(catalogue, index);
                if ((unsigned int)(metadata.file_type - 1) <= 8 && (metadata.game_engine_index == datasource->m_game_engine_type || active)) {
                    s_file_reference reference;
                    if (content_catalogue_content_item_get_game_file_reference(catalogue, index, (s_file_reference *)&reference))
                    {
                        s_ui_saved_game_item_metadata display;
                        ui_saved_game_item_metadata_set(&display, &metadata);
                        long slot = datasource->m_game_variant_count;
                        datasource->m_game_variant_count = slot + 1;
                        datasource->m_game_variants[slot] = c_gui_game_variant_selected_item(&display, _gui_stored_item_location_saved_game_file,
                            datasource->m_controller_index, &reference, datasource->m_game_variant_count, 0, active,
                            content_catalogue_content_item_is_new(catalogue, index));
                    }
                }
            }
            index = content_catalogue_next_content_item_index(catalogue, index);
        } while (index != -1);
#if !defined(_XBOX) || defined(__clang__)
        if (datasource->m_game_engine_type != _game_engine_type_none)
            custom_presets::append(datasource);
#endif
    }
#ifdef HALO3_64BIT
    qsort(datasource->m_game_variants, datasource->m_game_variant_count, sizeof(datasource->m_game_variants[0]), game_variant_selected_item_sort_proc);
#else
    qsort(datasource->m_game_variants, datasource->m_game_variant_count, 0x2b0, game_variant_selected_item_sort_proc);
#endif
    datasource->m_enumeration_complete = 1;
}

// True while the subitem list is still being enumerated.
bool c_gui_game_variant_subitem_selectable_item_datasource::is_busy()
{
    return m_enumeration_complete == 0;
}

int game_variant_category_sort_proc(const void *p0, const void *p1)
{
    const c_gui_game_variant_category_datasource::s_game_variant_category *a =
        (const c_gui_game_variant_category_datasource::s_game_variant_category *)p0;
    const c_gui_game_variant_category_datasource::s_game_variant_category *b =
        (const c_gui_game_variant_category_datasource::s_game_variant_category *)p1;
    if (a->sort_order < b->sort_order)
        return -1;
    if (a->sort_order > b->sort_order)
        return 1;
    return wcscmp(a->title, b->title);
}

// 0x4ee178
extern "C" int game_variant_selected_item_sort_proc(const void *a, const void *b)
{
    int result = 0;
    const c_gui_game_variant_selected_item *item_a = (const c_gui_game_variant_selected_item *)a;
    const c_gui_game_variant_selected_item *item_b = (const c_gui_game_variant_selected_item *)b;
    s_ui_saved_game_item_metadata metadata_a, metadata_b;
    item_a->get_metadata(&metadata_a);
    item_b->get_metadata(&metadata_b);
    if (item_a->get_special_item_type() > item_b->get_special_item_type()) result = -1;
    else if (item_a->get_special_item_type() < item_b->get_special_item_type()) result = 1;
    else if (item_a->get_location() < item_b->get_location()) result = -1;
    else if (item_a->get_location() > item_b->get_location()) result = 1;
    else if (item_a->get_sort_order() < item_b->get_sort_order()) result = -1;
    else if (item_a->get_sort_order() > item_b->get_sort_order()) result = 1;
    else if (metadata_a.date > metadata_b.date) result = -1;
    else if (metadata_a.date < metadata_b.date) result = 1;
    else result = wcscmp(item_a->get_title(), item_b->get_title());
    return result;
}

// 0x4f4038
void c_gui_game_variant_category_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[0] = _string_id_global__category;
    column_names[++*column_count] = _string_id_global__title;
    column_names[++*column_count] = _string_id_global__description;
    ++*column_count;
}

// 0x4ecf40
class c_game_variant;
class c_content_catalogue;

static __forceinline long gui_selected_items_game_variant_synchronized_peek(const c_synchronized_long *value)
{
    long result = value->value;
    __lwsync();
    return result;
}

bool c_gui_game_variant_selected_item::get_game_variant(c_game_variant *game_variant) const
{
    bool result = false;
    switch (get_location()) {
    case _gui_stored_item_location_built_in:
#if !defined(_XBOX) || defined(__clang__)
        if (m_variant_index >= custom_presets::first_id)
        {
            const custom_presets::preset *entry = custom_presets::find(get_game_engine_type(), m_variant_index);
            return entry && custom_presets::load(*entry, game_variant);
        }
#endif
        result = game_engine_tag_defined_variant_get_built_in_variant((e_game_engine_type)m_metadata.game_engine_index, m_variant_index, game_variant);
        break;
    case _gui_stored_item_location_saved_game_file:
        if (game_engine_index_to_saved_game_file_type((e_game_engine_type)m_metadata.game_engine_index) != k_saved_game_file_type_none) {
            c_content_catalogue *catalogue = &content_catalogues().user_catalogues[m_controller_index];
            long content_item_index = content_catalogue_content_item_try_and_get_from_file_reference(catalogue, &m_file_reference);
            if (content_item_index != -1 && content_catalogue_content_item_mount(catalogue, content_item_index, true)) {
                s_blffile_game_variant blf_file;
                c_synchronized_long success;
                c_synchronized_long done;
                if (saved_game_files_read(m_controller_index, content_item_index, &blf_file, sizeof(blf_file), &success, &done) != -1) {
                    gui_selected_items_game_variant_internal_async_yield_until_done(&done, false, false, 0, 0);
                    if (gui_selected_items_game_variant_synchronized_peek(&success) == 1) {
                        bool valid = false;
                        if (blf_file.copy_to_and_validate(game_variant, &valid)) {
                            result = true;
                            if (!valid)
                                g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__pregame_selected_game_variant_invalid, 0, 0, (e_controller_index)m_controller_index, false, true);
                        } else {
                            g_gui_error_manager.post_error_with_custom_message(_string_id_gui_alert__pregame_selected_game_variant_invalid, 0, 0, (e_controller_index)m_controller_index, false, true);
                        }
                    }
                }
                content_catalogue_content_item_unmount(catalogue, content_item_index, true);
            }
        }
        break;
    default:
        s_blffile_game_variant blf_file;
        c_synchronized_long success;
        c_synchronized_long done;
        char file_path[256];
        const s_file_reference *reference = &m_file_reference;
        file_location_get_full_path(reference->location, reference->path, file_path, sizeof(file_path));
        if (async_read_entire_file(file_path, &blf_file, sizeof(blf_file), 0, _async_category_saved_games, _async_priority_important_non_blocking,
                &success, &done) != -1)
        {
            gui_selected_items_game_variant_internal_async_yield_until_done(&done, false, false, 0, 0);
            if (gui_selected_items_game_variant_synchronized_peek(&success) == 1) {
                bool valid = false;
                if (blf_file.copy_to_and_validate(game_variant, &valid))
                    result = true;
            }
        }
        break;
    }
    return result;
}

// @address 0x5074d0 ?initialize@c_gui_game_variant_subitem_selectable_item_datasource@@UAA_NJW4e_game_engine_type@@W4e_controller_index@@@Z
bool c_gui_game_variant_subitem_selectable_item_datasource::initialize(long name, e_game_engine_type game_engine_type, e_controller_index controller_index)
{
    m_name = name;
    m_game_engine_type = game_engine_type;
    m_controller_index = controller_index;
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
    const long item_count = game_engine_type == _game_engine_type_none ? 0 :
        game_engine_tag_defined_variant_get_default_variant_count(game_engine_type);
    if (item_count < 0 || item_count > custom_presets::first_id ||
        !m_game_variants.initialize(game_engine_type == _game_engine_type_none ? 0 : item_count + custom_presets::count))
        return false;
#endif
    if (game_engine_type != _game_engine_type_none)
    {
        if (game_engine_settings_try_and_get())
        {
#if !defined(HALO3_64BIT) || (defined(_XBOX) && !defined(__clang__))
            long item_count = game_engine_tag_defined_variant_get_default_variant_count(game_engine_type);
#endif
            for (long item_index = 0; item_index < item_count; item_index++)
            {
                c_static_wchar_string<48> variant_name;
                c_static_wchar_string<256> variant_description;
                variant_name.m_string[0] = 0;
                variant_description.m_string[0] = 0;
                if (game_engine_tag_defined_variant_get_strings(game_engine_type, item_index, &variant_name, &variant_description) && m_game_variant_count < SAVED_ITEM_LIST_CAPACITY(m_game_variants))
                {
                    s_saved_game_item_metadata metadata;
                    saved_game_item_metadata_initialize(&metadata, -1, game_engine_index_to_saved_game_file_type(game_engine_type),
                        variant_name.m_string, (const wchar_t *)L"", 0, 0);
                    metadata.game_engine_index = game_engine_type;
                    s_ui_saved_game_item_metadata display;
                    ui_saved_game_item_metadata_set(&display, &metadata);
                    ustrnzcpy_inline(display.description, variant_description.m_string, 128);
                    long index = m_game_variant_count++;
                    m_game_variants[index] = c_gui_game_variant_selected_item(&display, _gui_stored_item_location_built_in, controller_index, 0,
                        item_index, item_index, false, false);
                }
            }
#if !defined(_XBOX) || defined(__clang__)
            custom_presets::append(this);
#endif
        }
    }
    else
    {
        m_autosave_enumerator.start(k_saved_game_file_type_any_game_variant);
    }
    return true;
}

// @address 0x507768 ?get_column_names@c_gui_game_variant_subitem_selectable_item_datasource@@UAAXQAJPAJ@Z
void c_gui_game_variant_subitem_selectable_item_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[(*column_count)++] = _string_id_global__title;
    column_names[(*column_count)++] = _string_id_global__description;
    column_names[(*column_count)++] = _string_id_gui__image_index;
    column_names[(*column_count)++] = _string_id_global__locked;
    column_names[(*column_count)++] = _string_id_gui__item_saved;
    column_names[(*column_count)++] = _string_id_gui__image_name;
    column_names[(*column_count)++] = _string_id_gui__no_hdd;
    column_names[(*column_count)++] = _string_id_gui__no_items;
    column_names[(*column_count)++] = _string_id_gui__item_can_be_saved;
    column_names[(*column_count)++] = _string_id_gui__item_built_in;
    column_names[(*column_count)++] = _string_id_gui__item_options;
}
