#include "saved_games/saved_game_files_operations.h"
#include "saved_games/content_catalogue_iteration.h"
// interfacelibxbox/gui_selected_items_map.obj: from the records 0x4eb9e0 0x4ebac0 0x4ebcc8 0x4ebd48 0x4ebf60 0x4ebf68 0x4ebfd8 0x4ec0a0 0x4ec0c8 0x4ec1a8 0x4ec258 0x4ec3b0 0x4ec448 0x4ec498 0x4ec4b0 0x4ec5e8 0x4ec7c0 0x4ec848 0x4ec930 0x4ec968 0x4ec978 0x4ecb08 0x4ecca0 0x4eccb8 0x4f3930
// @flags /TP /O2
// @compiler xdk6021
#include "interface/gui_selected_items_map_dependencies.h"
#include "interface/file_share_category_dependencies.h"
// @address 0x8c3f05 g_utility_drive_mounted
#include "memory/static_arrays.h"
#include <string.h>
#include <stdlib.h>
#include "game/game_types.h"
#include "interface/gui_data.h"
#include "main/levels_map_datum_types.h"
#include "main/levels_globals.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"
// @address 0x506988 ?game_variant_category_sort_proc@@YAHPBX0@Z
// @address 0x1cfcc8 ?set@?$c_static_wchar_string@$0BAA@@@QAAXPB_W@Z
// @address 0x1cfd40 ?set@?$c_static_wchar_string@$0EAA@@@QAAXPB_W@Z
// @address 0x505b50 ?initialize@c_gui_map_category_datasource@@UIAA_NJ@Z
// @address 0x505d70 ?get_text_value@c_gui_map_category_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x5061b8 ??4c_gui_map_selected_item@@QAAAAV0@ABV0@@Z
// @address 0x506648 ?update_autosave_enumeration@c_gui_map_subitem_selectable_item_datasource@@IAAXJW4e_map_id@@@Z
// @address 0x5067d8 ?update_content_enumeration@c_gui_map_subitem_selectable_item_datasource@@IAAXJW4e_map_id@@@Z
// @address 0x505ed0 ??0c_gui_map_subitem_selectable_item_datasource@@QAA@XZ
// @address 0x4a8fe0 ??0c_gui_simple_selected_item@@QAA@W4e_gui_selected_item_type@@PB_W1W4e_special_item_type@c_gui_selected_item@@W4e_gui_selected_item_location@@JJ@Z
// @address 0x5062a0 ?begin_enumeration@c_gui_map_subitem_selectable_item_datasource@@IAAXJW4e_map_id@@@Z
// @address 0x505ad0 ?get_file_path@c_gui_map_selected_item@@UBA_NPADJ@Z
// @address 0x506638 ?get_current_item_count_internal@c_gui_map_subitem_selectable_item_datasource@@MAAJXZ
// @address 0x505ea8 ?get_string_id_value@c_gui_map_category_datasource@@UAA_NJJPAJ@Z
// @address 0x506600 ?get_gui_selected_item@c_gui_map_subitem_selectable_item_datasource@@UBAPBVc_gui_selected_item@@J@Z
// @address 0x505d68 ?get_current_item_count_internal@c_gui_map_category_datasource@@MAAJXZ
// @address 0x506250 ?cancel@c_gui_map_subitem_selectable_item_datasource@@QAAXXZ
// @address 0x506060 ?initialize@c_gui_map_subitem_selectable_item_datasource@@UAA_NJW4e_map_id@@W4e_controller_index@@@Z
// @address 0x506970 ?is_enumerating@c_gui_map_subitem_selectable_item_datasource@@QAAJXZ
// @address 0x5062b8 ?get_integer_value@c_gui_map_subitem_selectable_item_datasource@@UAA_NJJPAJ@Z
// @address 0x507768 ?get_column_names@c_gui_map_subitem_selectable_item_datasource@@UAAXQAJPAJ@Z
// @address 0x506518 ?get_string_id_value@c_gui_map_subitem_selectable_item_datasource@@UAA_NJJPAJ@Z
// @address 0x1bea30 ?file_location_get_full_path@@YAXFPBDPADJ@Z
// @address 0x5a4760 memset
// @address 0x295f80 content_catalogue_content_item_get_saved_game_metadata
#include <ppcintrinsics.h>
#include "interface/gui_selected_items_game_variant.h"
#include "interface/gui_selected_items_hopper.h"
#include "interface/gui_selected_items_level.h"
#include "interface/gui_selected_item_metadata.h"
#include "tag_files/files_windows.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "cseries/async.h"
#include "shell/shell_types.h"
#include "memory/data_types.h"
#include "saved_games/saved_game_item_metadata.h"
#include "interface/gui_selected_items_map.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/file_reference.h"
#include "cseries/async_helpers.h"
#include "saved_games/content_item_types.h"
#include "saved_games/content_catalogue_types.h"
#include "saved_games/saved_game_variant_file_types.h"
#include "cseries/read_write_barrier.h"
#include "cseries/compiler_intrinsics.h"
#include <wchar.h>
#include "cseries/async_block.h"
#include "saved_games/content_catalogue_lookup.h"
#include "tag_files/string_ids.h"
// @address 0x5a4230 memcpy
// @address 0x5a56c8 wcscmp

// The indexed entry (680 bytes each, from 272) when the index is in range, else null.



// The owner's list of 620-byte items (from 0x5cc) and its count (0x7ee4).

class c_gui_selected_item;
// The display metadata block a selected item copies out (the item's block at +0x18).

#include "interface/gui_selected_item.h"
#include "interface/gui_selected_items.h"
// @address 0x574c0 ??_7c_gui_map_selected_item@@6B@
// @address 0x505fb0 ??_Gc_gui_map_subitem_selectable_item_datasource@@UAAPAXI@Z
// @address 0x505fb0 ??_Ec_gui_map_subitem_selectable_item_datasource@@UAAPAXI@Z
#include "interface/gui_simple_selected_item.h"
typedef char c_gui_simple_selected_item_size[(sizeof(void *) != 4 || ((sizeof(c_gui_simple_selected_item) == 0x190))) ? 1 : -1];
typedef char c_gui_map_selected_item_size[(sizeof(void *) != 4 || ((sizeof(c_gui_map_selected_item) == 0x2a8))) ? 1 : -1];
// What a saved-game file enumeration hands back: the file reference (0x110), the item's kind, then the packed metadata.


#include "interface/gui_game_variant_datasource_types.h"


// The category list's entries (620 bytes each): kind, id, name, description text, sort value.

// The autosave queue's per-controller session (672 bytes): its flags at 0x298 say whether the queue is ready.

// The autosave queue entry's metadata: its file type (10 = map variant) and its map id.

__forceinline c_gui_map_selected_item::c_gui_map_selected_item() :
    c_gui_simple_selected_item(_gui_selection_type_none, (const wchar_t *)L"", (const wchar_t *)L"",
        c_gui_selected_item::_special_item_type_none, _gui_stored_item_location_built_in, 0, 0)
{
    m_sort_order = 0;
}





extern "C" {



}

bool c_gui_map_selected_item::get_file_path(char *path, long maximum_characters) const
{
    if (get_location() != _gui_stored_item_location_saved_game_file && get_location() != _gui_stored_item_location_autosave_queue)
        return false;
    const s_file_reference *reference = &m_file_reference;
    file_location_get_full_path(reference->location, reference->path, path, maximum_characters);
    return true;
}

// 0x4ebd48
// match: 0x505b50: restrict-qualified this preserves the flag-load scheduling.
bool c_gui_map_category_datasource::initialize(long name) __restrict
{
    this->m_name = name;
    this->m_map_count = 0;
    this->m_maps[this->m_map_count].type = 0;
    this->m_maps[this->m_map_count].map_id = -1;
    this->m_maps[this->m_map_count].title.set(this->m_recent_item_name);
    this->m_maps[this->m_map_count].description.set(this->m_recent_item_description);
    this->m_maps[this->m_map_count].sort_order = -2;
    this->m_map_count++;
    if (content_file_share_enabled()) {
        this->m_maps[this->m_map_count].type = 1;
        this->m_maps[this->m_map_count].map_id = -1;
        this->m_maps[this->m_map_count].title.set(this->m_file_share_name);
        this->m_maps[this->m_map_count].description.set(this->m_file_share_description);
        this->m_maps[this->m_map_count].sort_order = -1;
        this->m_map_count++;
    }
    long unique_ids[52];
    long unique_id_count = 50;
    levels_get_multiplayer_map_ids(unique_ids, &unique_id_count);
    s_level_datum level;
    long count = unique_id_count;
    for (long i = 0; i < count; i++) {
        long id = unique_ids[i];
        if (levels_get_multiplayer_map_is_allowed(id) && levels_try_and_get_by_map_id(g_level_globals.multiplayer_levels, id, &level)) {
            this->m_maps[this->m_map_count].type = 2;
            this->m_maps[this->m_map_count].map_id = id;
            this->m_maps[this->m_map_count].title.set(level.name);
            this->m_maps[this->m_map_count].description.set(level.description);
            this->m_maps[this->m_map_count].sort_order = level.sort_order;
            this->m_map_count++;
        }
    }
    qsort(this->m_maps, this->m_map_count, sizeof(s_map_category), game_variant_category_sort_proc);
    return 1;
}

// 0x4ebf60
// @address 0x50a118 ?get_column_names@c_gui_map_category_datasource@@UAAXQAJPAJ@Z
void c_gui_map_category_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[0] = _string_id_global__category;
    column_names[++*column_count] = _string_id_global__title;
    column_names[++*column_count] = _string_id_global__description;
    ++*column_count;
}

long c_gui_map_category_datasource::get_current_item_count_internal()
{
    return this->m_map_count;
}

bool c_gui_map_category_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer)
{
    bool found = false;
    if (element_handle >= 0 && element_handle < m_map_count) {
        switch (value_name) {
        case _string_id_global__title:
            buffer->set(m_maps[element_handle].title);
            found = true;
            break;
        case _string_id_global__description:
            buffer->set(m_maps[element_handle].description.m_string);
            found = true;
            break;
        }
    }
    return found;
}

bool c_gui_map_category_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__map_image;
        found = true;
    }
    return found;
}

// 0x4ec0c8
c_gui_map_subitem_selectable_item_datasource::c_gui_map_subitem_selectable_item_datasource() :
    m_enumeration_map_id(-1),
    m_map_count(0),
    m_controller_index(-1),
    m_enumeration_complete(0)
{
}

// 0x4ec3b0
c_gui_map_selected_item &c_gui_map_selected_item::operator=(const c_gui_map_selected_item &other)
{
    m_selection_type = other.m_selection_type;
    m_special_item_type = other.m_special_item_type;
    m_location = other.m_location;
    m_enabled = other.m_enabled;
    m_corrupt = other.m_corrupt;
    m_is_new = other.m_is_new;
    memcpy(&m_metadata, &other.m_metadata, sizeof(m_metadata));
    controller_index = other.controller_index;
    m_file_reference = other.m_file_reference;
    m_sort_order = other.m_sort_order;
    return *this;
}

// 0x4ec498
void c_gui_map_subitem_selectable_item_datasource::begin_enumeration(long controller_index, e_map_id map_id)
{
    if (m_enumeration_map_id == -1)
        update_autosave_enumeration(controller_index, map_id);
    else
        update_content_enumeration(controller_index, map_id);
}

// The subitem datasource column set.
void c_gui_map_subitem_selectable_item_datasource::get_column_names(long *const column_names, long *column_count)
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

// 0x4ec7c0: the entry's display text comes from its metadata block through the saved-files formatter.
// @address 0x506490 ?get_text_value@c_gui_map_subitem_selectable_item_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
bool c_gui_map_subitem_selectable_item_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer)
{
    bool result = false;
    if (element_handle >= 0 && element_handle < this->item_count()) {
        const c_gui_map_selected_item *item =
            this->item_at(element_handle);
        s_ui_saved_game_item_metadata metadata;
        result = ui_saved_game_item_metadata_get_metadata_text(item->get_metadata(&metadata), value_name, buffer);
    }
    return result;
}

// Look up the selected item string identifier.
bool c_gui_map_subitem_selectable_item_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__map_variant_image;
        found = true;
    } else if (value_name == _string_id_gui__no_hdd) {
        *value = _string_id_gui__recent_maps_no_hdd;
        found = true;
    } else if (value_name == _string_id_gui__no_items) {
        *value = _string_id_gui__recent_maps_no_items;
        found = true;
    } else if (value_name == _string_id_gui__item_can_be_saved) {
        *value = _string_id_gui__map_variant_can_be_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_saved) {
        *value = _string_id_gui__map_variant_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_built_in) {
        *value = _string_id_gui__map_variant_built_in;
        found = true;
    } else if (value_name == _string_id_gui__item_options) {
        *value = _string_id_gui__map_variant_options;
        found = true;
    }
    return found;
}

const c_gui_selected_item *c_gui_map_subitem_selectable_item_datasource::get_gui_selected_item(long element_handle) const
{

    const c_gui_map_selected_item *result = 0;
    if (element_handle >= 0 && element_handle < m_map_count)
        result = &m_maps[element_handle];
    return (const c_gui_selected_item *)result;
}

long c_gui_map_subitem_selectable_item_datasource::get_current_item_count_internal()
{
    return m_map_count;
}

void c_gui_map_subitem_selectable_item_datasource::update_autosave_enumeration(long controller_index, e_map_id map_id)
{
    if (m_enumeration_complete != 0)
        return;
    s_saved_game_item_enumeration_data item;
    while (m_autosave_enumerator.are_items_available() && m_autosave_enumerator.dequeue_item(&item)) {
        if (item.state != s_saved_game_item_enumeration_data::_item_state_ready)
            continue;
        if (m_map_count >= SAVED_ITEM_LIST_CAPACITY(m_maps))
            continue;
        s_ui_saved_game_item_metadata metadata;
        ui_saved_game_item_metadata_set(&metadata, &item.metadata);
        long index = m_map_count++;
        m_maps[index] = c_gui_map_selected_item(&metadata, _gui_stored_item_location_autosave_queue,
            m_controller_index, &item.file, 0, -1, item.state == s_saved_game_item_enumeration_data::_item_state_corrupt, 0);
    }
    qsort(m_maps, m_map_count, sizeof(m_maps[0]), map_selected_item_sort_proc);
    if (!m_autosave_enumerator.is_busy() && !m_autosave_enumerator.are_items_available())
        m_enumeration_complete = 1;
}

class c_content_catalogue;
extern "C" {




}

// 0x4ebac0
class c_map_variant;
extern "C" {
}

static __forceinline long gui_selected_items_map_autosave_queue_read_file(
    const s_file_reference *file, void *buffer, long buffer_size, c_synchronized_long *success, c_synchronized_long *done)
{
    char file_path[256];
    file_location_get_full_path(file->location, file->path, file_path, sizeof(file_path));
    return async_read_entire_file(file_path, buffer, buffer_size, 0, _async_category_saved_games, _async_priority_important_non_blocking, success, done);
}

bool c_gui_map_selected_item::get_map_variant(c_map_variant *map_variant) const
{
    bool result = false;
    switch (get_location())
    {
    case _gui_stored_item_location_saved_game_file:
    {
        c_content_catalogue *catalogue = (c_content_catalogue *)&content_catalogues().user_catalogues[controller_index];
        long content_item_index = content_catalogue_content_item_try_and_get_from_file_reference(catalogue, &m_file_reference);
        if (content_item_index != -1 && content_catalogue_content_item_mount(catalogue, content_item_index, true))
        {
            s_blffile_map_variant blf_file;
            c_synchronized_long success(0);
            c_synchronized_long done(0);
            if (saved_game_files_read(controller_index, content_item_index, &blf_file, sizeof(blf_file), &success, &done) != -1)
            {
                internal_async_yield_until_done(&done, simple_yield_function, 0, 0, 0, 0);
                if (success.peek() == 1)
                {
                    bool valid = false;
                    if (blf_file.copy_to_and_validate(map_variant, &valid))
                        result = true;
                }
            }
            content_catalogue_content_item_unmount(catalogue, content_item_index, true);
        }
        break;
    }
    case _gui_stored_item_location_autosave_queue:
    {
        s_blffile_map_variant blf_file;
        c_synchronized_long success(0);
        c_synchronized_long done(0);
        if (gui_selected_items_map_autosave_queue_read_file(&m_file_reference, &blf_file, sizeof(blf_file), &success, &done) != -1)
        {
            internal_async_yield_until_done(&done, simple_yield_function, 0, 0, 0, 0);
            if (success.peek() == 1)
            {
                bool valid = false;
                if (blf_file.copy_to_and_validate(map_variant, &valid))
                    result = true;
            }
        }
        break;
    }
    }
    return result;
}

// 0x4ecb08
void c_gui_map_subitem_selectable_item_datasource::update_content_enumeration(long controller_index, e_map_id map_id)
{
    if (!m_enumeration_complete)
    {
        c_content_catalogue *session = &content_catalogues().user_catalogues[m_controller_index];
        if (content_catalogue_has_storage_device(session) && (unsigned char)((session->m_flags.value >> c_content_catalogue::_enumeration_completed_bit) & 1))
        {
            int handle = content_catalogue_first_content_item_index(session);
            while (handle != -1 && m_map_count < SAVED_ITEM_LIST_CAPACITY(m_maps))
            {
                s_saved_game_item_metadata metadata;
                s_file_reference file;
                wchar_t name[192];
                if (content_catalogue_content_item_get_saved_game_metadata((const c_content_catalogue *)session, handle, &metadata) &&
                    metadata.file_type == _saved_game_map_variant && metadata.map_id == m_enumeration_map_id &&
                    content_catalogue_content_item_get_game_file_reference((const c_content_catalogue *)session, handle, (s_file_reference *)&file))
                {
                    ui_saved_game_item_metadata_set((s_ui_saved_game_item_metadata *)name, &metadata);
                    int index = m_map_count++;
                    int special_type = content_catalogue_content_item_is_new(session, handle);
                    m_maps[index] = c_gui_map_selected_item((const s_ui_saved_game_item_metadata *)name,
                        _gui_stored_item_location_saved_game_file, m_controller_index, &file, 0, -1,
                        content_catalogue_content_item_is_corrupt(session, handle), (unsigned char)special_type);
                }
                handle = content_catalogue_next_content_item_index(session, handle);
            }
            qsort(m_maps, m_map_count, sizeof(m_maps[0]), map_selected_item_sort_proc);
            m_enumeration_complete = 1;
        }
    }
}

// The hopper subitem columns fold onto the same bytes: one copy serves both.
// @address 0x50a5c0 ?get_column_names@c_gui_hopper_subitem_selectable_item_datasource@@UAAXQAJPAJ@Z
void c_gui_hopper_subitem_selectable_item_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[(*column_count)++] = _string_id_global__title;
    column_names[(*column_count)++] = _string_id_global__description;
}

// The level subitem columns (March gui_selected_items_level.obj 0x83727c68: title 710, description 711)
// fold onto the same bytes as the game-variant and hopper copies above.
// @address 0x50a5c0 ?get_column_names@c_gui_level_subitem_selectable_item_datasource@@UAAXQAJPAJ@Z
void c_gui_level_subitem_selectable_item_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[(*column_count)++] = _string_id_global__title;
    column_names[(*column_count)++] = _string_id_global__description;
}

// @address 0x5057e8 ??0c_gui_map_selected_item@@QAA@PBUs_ui_saved_game_item_metadata@@W4e_gui_selected_item_location@@JPBUs_file_reference@@JJEE@Z
c_gui_map_selected_item::c_gui_map_selected_item(const s_ui_saved_game_item_metadata *metadata, e_gui_selected_item_location location,
    long controller_index, const s_file_reference *file, long sort_order, long, unsigned char enabled, unsigned char corrupt) :
    c_gui_simple_selected_item(_gui_selection_type_map, metadata, location, enabled, corrupt)
{
    this->controller_index = controller_index;
    memset(&this->m_file_reference, 0, sizeof(this->m_file_reference));
    m_sort_order = sort_order;
    if (file != 0)
        memcpy(&this->m_file_reference, file, offsetof(s_file_reference, handle));
    else
        memset(&this->m_file_reference, 0, sizeof(this->m_file_reference));
}




static __forceinline void gui_selected_items_map_wstring_copy(wchar_t *destination, const wchar_t *source, long count)
{
    long i = 0;
    do
    {
        if ((destination[i] = *source) == 0)
            break;
        source++;
        i++;
    } while (i <= count - 1);
    destination[count - 1] = 0;
}

// 0x4ec258
bool c_gui_map_subitem_selectable_item_datasource::initialize(long name, e_map_id map_id, e_controller_index controller_index)
{
    m_name = name;
    m_enumeration_map_id = map_id;
    m_map_count = 0;
    m_controller_index = controller_index;
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
    if (!m_maps.initialize(map_id == -1 ? 0 : 1))
        return false;
#endif
    bool success = true;
    if (map_id != -1)
    {
        s_level_datum level;
        if (levels_try_and_get_by_map_id(g_level_globals.multiplayer_levels, map_id, &level))
        {
            s_saved_game_item_metadata record;
            saved_game_item_metadata_initialize(&record,
                controller_index, _saved_game_map_variant, level.name, (const wchar_t *)L"", 0, 0);
            record.map_id = map_id;
            s_ui_saved_game_item_metadata metadata;
            ui_saved_game_item_metadata_set(&metadata, &record);
            gui_selected_items_map_wstring_copy(metadata.description, level.description, 128);
            c_gui_map_selected_item *entry = &m_maps[m_map_count];
            *entry = c_gui_map_selected_item(&metadata, _gui_stored_item_location_built_in,
                controller_index, 0, level.sort_order, -1, 0, 0);
            m_map_count++;
        }
        else
        {
            success = false;
        }
    }
    else
    {
        m_autosave_enumerator.start(_saved_game_map_variant);
    }
    return success;
}
// 0x4ec448
void c_gui_map_subitem_selectable_item_datasource::cancel()
{
    m_autosave_enumerator.stop();
}

// 0x4ecca0
long c_gui_map_subitem_selectable_item_datasource::is_enumerating()
{
    return m_enumeration_complete == 0;
}

// 0x4ec5e8
bool c_gui_map_subitem_selectable_item_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
    bool result = false;
    *value = -1;
    if (element_handle >= 0 && element_handle < m_map_count)
    {
        switch (value_name)
        {
        case _string_id_gui__map_id:
        {
            const c_gui_map_selected_item *entry = &m_maps[element_handle];
            *value = entry->get_map_id();
            result = true;
            break;
        }
        case _string_id_global__locked:
        {
            const c_gui_map_selected_item *entry = &m_maps[element_handle];
            *value = entry->get_location() ? -1 : 0;
            result = true;
            break;
        }
        case _string_id_gui__corrupt_file:
        {
            const c_gui_map_selected_item *view = &m_maps[element_handle];
            *value = -(view->get_corrupt() == 0);
            result = true;
            break;
        }
        case _string_id_gui__item_saved:
        {
            const c_gui_map_selected_item *entry = &m_maps[element_handle];
            if (entry->get_location() == _gui_stored_item_location_autosave_queue)
            {
                s_ui_saved_game_item_metadata metadata;
                const void *info = entry->get_metadata(&metadata);
                unsigned __int64 unique_id = ((const s_ui_saved_game_item_metadata *)info)->unique_id;
                *value = saved_game_files_does_file_exist(m_controller_index, unique_id);
                result = true;
            }
            else
            {
                *value = 1;
                result = true;
            }
            break;
        }
        case _string_id_gui__new:
        {
            const c_gui_map_selected_item *view = &m_maps[element_handle];
            *value = -(view->get_is_new() == 0);
            result = true;
            break;
        }
        }
    }
    return result;
}

// @address 0x5069b8 ?map_selected_item_sort_proc@@YAHPBX0@Z
int map_selected_item_sort_proc(const void *a, const void *b)
{
    int result = 0;
    const c_gui_map_selected_item *map_a = (const c_gui_map_selected_item *)a;
    const c_gui_map_selected_item *map_b = (const c_gui_map_selected_item *)b;
    s_ui_saved_game_item_metadata metadata_a, metadata_b;
    map_a->get_metadata(&metadata_a);
    map_b->get_metadata(&metadata_b);
    if (map_a->get_special_item_type() < map_b->get_special_item_type()) result = -1;
    else if (map_a->get_special_item_type() > map_b->get_special_item_type()) result = 1;
    else if (map_a->get_location() < map_b->get_location()) result = -1;
    else if (map_a->get_location() > map_b->get_location()) result = 1;
    else if (map_a->get_sort_order() < map_b->get_sort_order()) result = -1;
    else if (map_a->get_sort_order() > map_b->get_sort_order()) result = 1;
    else if (metadata_a.date > metadata_b.date) result = -1;
    else if (metadata_a.date < metadata_b.date) result = 1;
    else result = wcscmp(map_a->get_title(), map_b->get_title());
    return result;
}

// @address 0x505de0 ?get_integer_value@c_gui_map_category_datasource@@UAA_NJJPAJ@Z
bool c_gui_map_category_datasource::get_integer_value(long element_handle, long value_name, long * value)
{
    bool result = false;
    *value = -1;
    if (element_handle >= 0 && element_handle < m_map_count) {
        switch (value_name) {
        case _string_id_global__category:
        case _string_id_gui__map_id:
            *value = m_maps[element_handle].map_id;
            _ReadWriteBarrier();
            result = true;
            break;
        case _string_id_gui__image_index:
            if (m_maps[element_handle].type == 0) {
                *value = 0;
                result = true;
            } else if (m_maps[element_handle].type == 1) {
                *value = 1;
                result = true;
            }
            break;
        case _string_id_gui__special_status:
            *value = m_maps[element_handle].type;
            result = true;
            break;
        }
    }
    return result;
}
