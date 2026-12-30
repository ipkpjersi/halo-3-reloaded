// interfacelibxbox/gui_selected_items_saved_film.obj: from the records 0x221c08 0x221c88 0x4ee2b0 0x4ee330 0x4ee3f0 0x4ee5e0 0x4ee618 0x4ee738 0x4ee7a8 0x4ee8b0 0x4ee960 0x4ee9d0 0x4ee9d8 0x4eea00 0x4eeab8 0x4eec00 0x4eec20 0x4eed78 0x4ef070 0x4ef0f8 0x4ef218 0x4ef250 0x4ef260 0x4ef3f0 0x4ef490 0x4ef638 0x4ef650 0x4ef768
// @flags /TP /O2 /Oc
// @address 0x28f7d8 ??0s_blf_saved_film@@QAA@XZ
#include <stddef.h>
#include "shell/utility_drive.h"
// @address 0x8c3f05 g_utility_drive_mounted
#include "game/map_variant.h"
// @address 0x1bea30 ?file_location_get_full_path@@YAXFPBDPADJ@Z
// @address 0x486018 ?get_alpha_is_internal_beta@@YA_NXZ
// @address 0x1cfd40 ?set@?$c_static_wchar_string@$0EAA@@@QAAXPB_W@Z
// @address 0x94f90 ?simple_yield_function@@YA_NPAVc_synchronized_long@@@Z
// @address 0x9a3c0 ?ustrnzcpy@@YAPA_WPA_WPB_WJ@Z
// @address 0x5081f8 ?get_film_details@c_gui_saved_film_selected_item@@QBA_NPAUgame_options@@PAJ1@Z
// @address 0x5083e8 ?get_file_path@c_gui_saved_film_selected_item@@UBA_NPADJ@Z
// @address 0x508420 ?initialize@c_gui_saved_film_category_datasource@@UAA_NJ@Z
// @address 0x5085b0 ?add_category@c_gui_saved_film_category_datasource@@AAAXJJW4e_saved_film_category@@J@Z
// @address 0x5086b8 ?get_integer_value@c_gui_saved_film_category_datasource@@UAA_NJJPAJ@Z
// @address 0x508768 ?get_text_value@c_gui_saved_film_category_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x5087d8 ?get_current_item_count_internal@c_gui_saved_film_category_datasource@@MAAJXZ
// @address 0x5087e0 ?get_string_id_value@c_gui_saved_film_category_datasource@@UAA_NJJPAJ@Z
// @address 0x508808 ??0c_gui_saved_film_subitem_datasource@@QAA@HH@Z
// @address 0x499350 ?get_screen_by_screen_index@c_window_manager@@QAAPAVc_gui_screen_widget@@J@Z
// @address 0x5080b8 ??0c_gui_saved_film_selected_item@@QAA@XZ
// @address 0x4a8fe0 ??0c_gui_simple_selected_item@@QAA@W4e_gui_selected_item_type@@PB_W1W4e_special_item_type@c_gui_selected_item@@W4e_gui_selected_item_location@@JJ@Z
// @address 0x5091f8 ??4c_gui_saved_film_selected_item@@QAAAAV0@ABV0@@Z
// @address 0x509020 ?get_gui_selected_item@c_gui_saved_film_subitem_datasource@@UBAPBVc_gui_selected_item@@J@Z
// @address 0x508e78 ?get_text_value@c_gui_saved_film_subitem_datasource@@UAA_NJJPAV?$c_static_wchar_string@$0EAA@@@@Z
// @address 0x295f80 content_catalogue_content_item_get_saved_game_metadata
// @address 0x508b80 ?get_integer_value@c_gui_saved_film_subitem_datasource@@UAA_NJJPAJ@Z
#include <ppcintrinsics.h>
#include <math.h>
#include <stdlib.h>
#include <ppcintrinsics.h>
#include "memory/static_arrays.h"
#include "interface/gui_data.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "text/unicode.h"
#include "tag_files/files_windows.h"
#include "interface/user_interface.h"
#include "cseries/async.h"
#include "shell/shell_types.h"
#include "game/game_variant.h"
#include "interface/gui_selected_items_saved_film.h"
#include "interface/gui_selected_items.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/file_reference.h"
#include "tag_files/string_ids.h"
#include "saved_games/metadata_file_type.h"
#include "saved_games/saved_game_item_metadata.h"

#include "interface/gui_selected_items_saved_film_externs.h"
#include "saved_games/content_catalogue_iteration.h"
#include "saved_games/content_item_types.h"
#include "interface/gui_screens/start_menu/panes/game_editor/start_menu_game_editor.h"
// @address 0x3eb74 ??_7c_gui_saved_screenshot_selected_item@@6B@
// @address 0x3eb74 ??_7c_gui_saved_film_selected_item@@6B@

#include "saved_games/content_catalogue_types.h"
#include "saved_games/saved_film_recording_types.h"
#include "multithreading/synchronized_value.h"

struct s_saved_film_workspace {
    // match: 0x5081f8: nothing is stored in the flags before they are used
    __forceinline s_saved_film_workspace() :
        saved_complete(c_synchronized_long::s_defer_initialization()), saved_success(c_synchronized_long::s_defer_initialization()),
        builtin_success(c_synchronized_long::s_defer_initialization()), builtin_complete(c_synchronized_long::s_defer_initialization()) {}
    bool invalid;
    c_synchronized_long saved_complete;
    c_synchronized_long saved_success;
    c_synchronized_long builtin_success;
    c_synchronized_long builtin_complete;
    __declspec(align(16)) char file_path[256];
    s_blf_saved_film film;
};

   /* ustrnzcpy */

#include "interface/c_gui_screen_widget.h"
#include "interface/user_interface_window_manager.h"



#include "interface/gui_simple_selected_item.h"
#include "saved_games/autosave_queue_types.h"

   /* g_window_manager */

// c_static_wchar_string<1024>::set declared in the template

// @address 0x57750 ??_7c_gui_saved_film_subitem_datasource@@6B@
// @address 0x5088c0 ??_Gc_gui_saved_film_subitem_datasource@@UAAPAXI@Z
// @address 0x5088c0 ??_Ec_gui_saved_film_subitem_datasource@@UAAPAXI@Z

#include <new>
#include "saved_games/saved_game_file_types.h"

// The enumeration writes a full queue item; the trailing bytes are never read here.
struct s_saved_film_scratch { s_saved_game_item_enumeration_data item; char trailing_bytes[8]; };

// @address 0x2327d0 ??0c_gui_saved_screenshot_selected_item@@QAA@PBUs_saved_game_item_metadata@@PBD_K2W4e_gui_selected_item_location@@JPBUs_file_reference@@_N@Z
c_gui_saved_screenshot_selected_item::c_gui_saved_screenshot_selected_item(const s_saved_game_item_metadata *metadata,
    const char *author_name, unsigned __int64 creation_date, unsigned __int64 file_size,
    e_gui_selected_item_location, long controller_index, const s_file_reference *file_reference, bool corrupt) :
    c_gui_simple_selected_item(_gui_selection_type_screenshot, metadata, _gui_stored_item_location_saved_game_file, corrupt, false)
{
    m_controller_index = controller_index;
    memset(&m_file_reference, 0, sizeof(m_file_reference));
    m_date = creation_date;
    m_size_in_bytes = file_size;
    m_list_item_index = -1;
    memcpy(&m_file_reference, file_reference, offsetof(s_file_reference, handle));
    csstrnzcpy(m_author, author_name, sizeof(m_author));
}

c_gui_saved_film_selected_item::c_gui_saved_film_selected_item() :
    c_gui_simple_selected_item(_gui_selection_type_none, L"", L"",
        c_gui_selected_item::_special_item_type_none, _gui_stored_item_location_none, 0, 0)
{
    controller_index = -1;
    memset(&file_reference, 0, sizeof(file_reference));
    m_sort_order = 0;
    m_category = _saved_film_category_none;
}

// @address 0x232750 ??0c_gui_saved_screenshot_selected_item@@QAA@XZ
c_gui_saved_screenshot_selected_item::c_gui_saved_screenshot_selected_item() :
    c_gui_simple_selected_item(_gui_selection_type_none, L"", L"",
        c_gui_selected_item::_special_item_type_none, _gui_stored_item_location_none, 0, 0)
{
    m_controller_index = -1;
    memset(&m_file_reference, 0, sizeof(m_file_reference));
    m_list_item_index = -1;
}

// @address 0x508138 ??0c_gui_saved_film_selected_item@@QAA@PBUs_saved_game_item_metadata@@W4e_saved_film_category@@W4e_gui_selected_item_location@@JPBUs_file_reference@@J_N4@Z
c_gui_saved_film_selected_item::c_gui_saved_film_selected_item(const s_saved_game_item_metadata *metadata,
    e_saved_film_category category, e_gui_selected_item_location location, long controller,
    const s_file_reference *reference, long, bool corrupt, bool is_new) :
    c_gui_simple_selected_item(_gui_selection_type_film, metadata, location, corrupt, is_new)
{
    controller_index = controller;
    memset(&file_reference, 0, sizeof(file_reference));
    m_category = category;
    m_sort_order = 0;
    memcpy(&file_reference, reference, offsetof(s_file_reference, handle));
}

bool c_gui_saved_film_selected_item::get_film_details(game_options *options, long *out_length_in_ticks, long *out_start_tick) const
{
    bool result = false;
    s_saved_film_workspace work;
    if (get_location() != _gui_stored_item_location_saved_game_file) {
        const s_file_reference *reference = &this->file_reference;
        work.builtin_success.value = 0;
        work.builtin_complete.value = 0;
        file_location_get_full_path(reference->location, reference->path, work.file_path, sizeof(work.file_path));
        int task = async_read_entire_file(work.file_path, &work.film, sizeof(work.film), 0, _async_category_saved_games, _async_priority_important_non_blocking, &work.builtin_success, &work.builtin_complete);
        if (task != -1) {
            internal_async_yield_until_done(&work.builtin_complete, simple_yield_function, 0, 0, 0, 0);
            if (work.builtin_success.peek() == 1) {
                work.invalid = false;
                if (blf_saved_film_copy_to_and_validate(&work.film, options, out_length_in_ticks, out_start_tick, &work.invalid))
                    result = true;
            }
        }
    } else {
        c_content_catalogue *catalogue = &content_catalogues().user_catalogues[this->controller_index];
        int content_item = content_catalogue_content_item_try_and_get_from_file_reference(catalogue, &this->file_reference);
        if (content_item != -1 && ((unsigned char)content_catalogue_content_item_mount(catalogue, content_item, 1))) {
            work.saved_success.value = 0;
            work.saved_complete.value = 0;
            int task = saved_game_files_read(this->controller_index, content_item, &work.film,
                sizeof(work.film), &work.saved_success, &work.saved_complete);
            if (task != -1) {
                internal_async_yield_until_done(&work.saved_complete, simple_yield_function, 0, 0, 0, 0);
                if (work.saved_success.peek() == 1) {
                    work.invalid = false;
                    if (blf_saved_film_copy_to_and_validate(&work.film, options, out_length_in_ticks, out_start_tick, &work.invalid))
                        result = true;
                }
            }
            content_catalogue_content_item_unmount(catalogue, content_item, 1);
        }
    }
    return result;
}

bool c_gui_saved_film_selected_item::get_file_path(char *path, long maximum_characters) const
{
    const s_file_reference *reference = &file_reference;
    file_location_get_full_path((unsigned short)reference->location, reference->path, path, maximum_characters);
    return 1;
}

bool c_gui_saved_film_category_datasource::initialize(long datasource_name)

{
  unsigned char internal_beta;
  
  m_name = datasource_name;
  c_gui_saved_film_category_datasource *ds = this;
  ds->add_category(_string_id_gui__recent_films, _string_id_gui__recent_films_description, _saved_film_category_recent_films, c_gui_selected_item::_special_item_type_recent);
  if (g_utility_drive_mounted) {
    ds->add_category(_string_id_gui__file_share_owner, _string_id_gui__file_share_owner_description, _saved_film_category_none, c_gui_selected_item::_special_item_type_my_file_share);
  }
  internal_beta = get_alpha_is_internal_beta();
  if (internal_beta == '\0') {
    ds->add_category(_string_id_gui__film_clip, _string_id_gui__film_clip_description, _saved_film_category_film_clips, c_gui_selected_item::_special_item_type_category);
    ds->add_category(_string_id_gui__campaign_film, _string_id_gui__campaign_film_description, _saved_film_category_campaign, c_gui_selected_item::_special_item_type_category);
  }
  ds->add_category(_string_id_gui__multiplayer_film, _string_id_gui__multiplayer_film_description, _saved_film_category_multiplayer, c_gui_selected_item::_special_item_type_category);
  internal_beta = get_alpha_is_internal_beta();
  if (internal_beta == '\0') {
    ds->add_category(_string_id_gui__editor_film, _string_id_gui__editor_film_description, _saved_film_category_editor, c_gui_selected_item::_special_item_type_category);
  }
  return 1;
}

// @address 0x508540 ?get_column_names@c_gui_saved_film_category_datasource@@UAAXQAJPAJ@Z
void c_gui_saved_film_category_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[0] = _string_id_global__category;
    *column_count = *column_count + 1;
    column_names[*column_count] = _string_id_global__title;
    *column_count = *column_count + 1;
    column_names[*column_count] = _string_id_global__description;
    *column_count = *column_count + 1;
    column_names[*column_count] = _string_id_gui__special_status;
    *column_count = *column_count + 1;
}

void c_gui_saved_film_category_datasource::add_category(long title_id, long description_id, e_saved_film_category category, long mode)
{
    c_static_wchar_string<1024> title;
    c_static_wchar_string<1024> description;
    c_gui_screen_widget *screen = g_window_manager.get_screen_by_screen_index(m_owner_screen_index);
    if (m_saved_film_count < 7 && screen->get_string_by_string_id(title_id, &title) && screen->get_string_by_string_id(description_id, &description))
    {
        title.copy_to(m_saved_films[m_saved_film_count].name, 48);
        description.copy_to(m_saved_films[m_saved_film_count].description, 256);
        m_saved_films[m_saved_film_count].category = category;
        m_saved_films[m_saved_film_count].special_item_type = mode;
        m_saved_film_count++;
    }
}

bool c_gui_saved_film_category_datasource::get_integer_value(long element_handle, long value_name, long *value_address)
{
    bool result = false;
    *value_address = -1;
    if (element_handle >= 0 && element_handle < m_saved_film_count)
    {
        switch (value_name)
        {
        case _string_id_gui__special_status:
            result = true;
            *value_address = m_saved_films[element_handle].special_item_type;
            break;
        case _string_id_gui__image_index:
        {
            result = true;
            long category_mode = m_saved_films[element_handle].special_item_type;
            if (category_mode == c_gui_selected_item::_special_item_type_recent)
                *value_address = 0;
            else if (category_mode == c_gui_selected_item::_special_item_type_my_file_share)
                result = *value_address = 1;
            else
                *value_address = m_saved_films[element_handle].category;
            break;
        }
        case _string_id_global__category:
            result = true;
            *value_address = m_saved_films[element_handle].category;
            break;
        }
    }
    return result;
}

bool c_gui_saved_film_category_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *out_string)
{
    bool success = false;
    if (element_handle >= 0 && element_handle < m_saved_film_count)
    {
        if (value_name != _string_id_global__title)
        {
            if (value_name == _string_id_global__description)
            {
                out_string->set(m_saved_films[element_handle].description);
                success = true;
            }
        }
        else
        {
            out_string->set(m_saved_films[element_handle].name);
            success = true;
        }
    }
    return success;
}

long c_gui_saved_film_category_datasource::get_current_item_count_internal()
{
    return m_saved_film_count;
}

bool c_gui_saved_film_category_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__film_category_image;
        found = true;
    }
    return found;
}

c_gui_saved_film_subitem_datasource::c_gui_saved_film_subitem_datasource(int controller_index,
    int category) : c_gui_ordered_data(), m_saved_film_count(0),m_category(category),m_controller_index(controller_index),m_enumeration_complete(false)
{
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
    m_saved_films.initialize(0);
#endif
}

// 0x4eed78
bool c_gui_saved_film_subitem_datasource::get_integer_value(long element_handle, long value_name, long *value)
{
    bool valid = false;
    *value = -1;
    if (element_handle >= 0 && element_handle < this->m_saved_film_count) {
        switch (value_name) {
        case _string_id_global__locked:
            *value = this->m_saved_films[element_handle].get_location() ? -1 : 0;
            valid = true;
            break;
        case _string_id_gui__game_engine_index: {
            const s_ui_saved_game_item_metadata *item = &this->m_saved_films[element_handle].m_metadata;
            if (item->campaign_id == -1)
                *value = item->game_engine_index;
            else
                *value = -1;
            valid = true;
            break;
        }
        case _string_id_gui__map_id: {
            const s_ui_saved_game_item_metadata *item = &this->m_saved_films[element_handle].m_metadata;
            *value = item->map_id;
            valid = true;
            break;
        }
        case _string_id_gui__corrupt_file:
            *value = -(this->m_saved_films[element_handle].get_corrupt() == 0);
            valid = true;
            break;
        case _string_id_gui__item_saved: {
            c_gui_saved_film_selected_item *item = &this->m_saved_films[element_handle];
            if (item->get_location() == _gui_stored_item_location_autosave_queue) {
                s_ui_saved_game_item_metadata metadata;
                const unsigned __int64 *unique_id = (const unsigned __int64 *)item->get_metadata(&metadata);
                *value = (unsigned char)saved_game_files_does_file_exist(this->m_controller_index, *unique_id);
                valid = true;
            } else {
                *value = 1;
                valid = true;
            }
            break;
        }
        case _string_id_gui__image_index: {
            c_gui_saved_film_selected_item *item = &this->m_saved_films[element_handle];
            s_ui_saved_game_item_metadata metadata;
            long file_type = ((const s_ui_saved_game_item_metadata *)item->get_metadata(&metadata))->file_type;
            if (file_type != _saved_game_film) {
                if (file_type == _saved_game_film_clip) {
                    *value = 1;
                    valid = true;
                }
            } else {
                *value = 0;
                valid = true;
            }
            break;
        }
        case _string_id_gui__map_image_type: {
            c_gui_saved_film_selected_item *item = &this->m_saved_films[element_handle];
            s_ui_saved_game_item_metadata metadata;
            long file_type = ((const s_ui_saved_game_item_metadata *)item->get_metadata(&metadata))->file_type;
            if (file_type != _saved_game_film) {
                if (file_type == _saved_game_film_clip) {
                    *value = 4;
                    valid = true;
                }
            } else {
                *value = 3;
                valid = true;
            }
            break;
        }
        case _string_id_gui__new:
            *value = -(this->m_saved_films[element_handle].get_is_new() == 0);
            valid = true;
            break;
        }
    }
    return valid;
}

typedef char saved_film_subitem_m_autosave_enumerator_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_saved_film_subitem_datasource, m_autosave_enumerator) == 0x19ba8) )) ? 1 : -1];
typedef char saved_film_screen_queue_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_saved_film_subitem_datasource, m_autosave_enumerator) == 0x19ba8) )) ? 1 : -1];

// @address 0x508a08 ?update@c_gui_saved_film_subitem_datasource@@UAAXXZ
void c_gui_saved_film_subitem_datasource::update()
{
    if (this->m_category == _saved_film_category_recent_films) {
        gui_saved_film_subitem_datasource_update_autosave_enumeration(this);
        return;
    }
    gui_saved_film_subitem_datasource_update_content_enumeration(this);
}

// @address 0x508a28 ?get_column_names@c_gui_saved_film_subitem_datasource@@UAAXQAJPAJ@Z
void c_gui_saved_film_subitem_datasource::get_column_names(long *const column_names, long *column_count)
{
    *column_count = 0;
    column_names[(*column_count)++] = _string_id_global__title;
    column_names[(*column_count)++] = _string_id_global__description;
    column_names[(*column_count)++] = _string_id_global__locked;
    column_names[(*column_count)++] = _string_id_gui__game_engine_index;
    column_names[(*column_count)++] = _string_id_gui__map_id;
    column_names[(*column_count)++] = _string_id_gui__item_saved;
    column_names[(*column_count)++] = _string_id_gui__image_name;
    column_names[(*column_count)++] = _string_id_gui__no_hdd;
    column_names[(*column_count)++] = _string_id_gui__no_items;
    column_names[(*column_count)++] = _string_id_gui__item_can_be_saved;
    column_names[(*column_count)++] = _string_id_gui__item_built_in;
    column_names[(*column_count)++] = _string_id_gui__item_options;
}

// 0x4ef070

bool c_gui_saved_film_subitem_datasource::get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer)
{
    bool result = false;
    if (element_handle >= 0 && element_handle < this->m_saved_film_count) {
        s_ui_saved_game_item_metadata metadata;
        result = ui_saved_game_item_metadata_get_metadata_text(this->m_saved_films[element_handle].get_metadata(&metadata), value_name, buffer);
    }
    return result;
}

// 0x4ef0f8
// @address 0x508f00 ?get_string_id_value@c_gui_saved_film_subitem_datasource@@UAA_NJJPAJ@Z
bool c_gui_saved_film_subitem_datasource::get_string_id_value(long element_handle, long value_name, long *value)
{
    bool found = false;
    if (value_name == _string_id_gui__image_name) {
        *value = _string_id_gui__film_image;
        found = true;
    } else if (value_name == _string_id_gui__no_hdd) {
        *value = _string_id_gui__recent_films_no_hdd;
        found = true;
    } else if (value_name == _string_id_gui__no_items) {
        *value = this->m_category == _saved_film_category_recent_films ? _string_id_gui__recent_films_no_items : _string_id_gui__recent_films_no_items_in_category;
        found = true;
    } else if (value_name == _string_id_gui__item_can_be_saved) {
        *value = _string_id_gui__film_can_be_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_saved) {
        *value = _string_id_gui__film_saved;
        found = true;
    } else if (value_name == _string_id_gui__item_built_in) {
        *value = _string_id_gui__film_built_in;
        found = true;
    } else if (value_name == _string_id_gui__item_options) {
        *value = _string_id_gui__film_options;
        found = true;
    }
    return found;
}

const c_gui_selected_item *c_gui_saved_film_subitem_datasource::get_gui_selected_item(long element_handle) const
{
    const c_gui_saved_film_subitem_datasource *self = this;
    const c_gui_saved_film_selected_item *result = 0;
    if (element_handle >= 0) {
        if (element_handle < self->m_saved_film_count) {
            result = &self->m_saved_films[element_handle];
        }
    }
    return (const c_gui_selected_item *)result;
}

// @address 0x509058 ?get_current_item_count_internal@c_gui_saved_film_subitem_datasource@@MAAJXZ
long c_gui_saved_film_subitem_datasource::get_current_item_count_internal()
{
    return m_saved_film_count;
}

// 0x4ef3f0
c_gui_saved_film_selected_item &c_gui_saved_film_selected_item::operator=(const c_gui_saved_film_selected_item &other)
{
    m_selection_type = other.m_selection_type;
    m_special_item_type = other.m_special_item_type;
    m_location = other.m_location;
    m_enabled = other.m_enabled;
    m_corrupt = other.m_corrupt;
    m_is_new = other.m_is_new;
    m_metadata = other.m_metadata;
    controller_index = other.controller_index;
    file_reference = other.file_reference;
    m_sort_order = other.m_sort_order;
    m_category = other.m_category;
    return *this;
}

// @address 0x509440 ?is_busy@c_gui_saved_film_subitem_datasource@@UAA_NXZ
bool c_gui_saved_film_subitem_datasource::is_busy()
{
    return m_enumeration_complete == false;
}


extern "C" {
// @address 0x509458 gui_saved_film_subitem_datasource_film_matches_category
bool gui_saved_film_subitem_datasource_film_matches_category(const c_gui_saved_film_subitem_datasource *screen, const s_saved_game_item_metadata *metadata)
{
    switch (screen->m_category) {
    case _saved_film_category_recent_films:
        return true;
    case _saved_film_category_film_clips:
        return s_saved_game_item_metadata::get_file_type_from_saved_game_type((e_saved_game_file_type)metadata->file_type) == _metadata_file_type_film_clip;
    case _saved_film_category_campaign:
        return s_saved_game_item_metadata::get_file_type_from_saved_game_type((e_saved_game_file_type)metadata->file_type) == _metadata_file_type_film
            && metadata->campaign_id != -1;
    case _saved_film_category_editor:
        return s_saved_game_item_metadata::get_file_type_from_saved_game_type((e_saved_game_file_type)metadata->file_type) == _metadata_file_type_film
            && metadata->campaign_id == -1 && metadata->game_engine_index == _game_engine_type_sandbox;
    case _saved_film_category_multiplayer:
    default:
        return s_saved_game_item_metadata::get_file_type_from_saved_game_type((e_saved_game_file_type)metadata->file_type) == _metadata_file_type_film
            && metadata->campaign_id == -1 && metadata->game_engine_index != _game_engine_type_sandbox;
    }
}
}
// 0x4ef490

// @address 0x509298 gui_saved_film_subitem_datasource_update_content_enumeration
extern "C" void gui_saved_film_subitem_datasource_update_content_enumeration(c_gui_saved_film_subitem_datasource *screen)
{
    s_saved_game_item_metadata entry;
    s_file_reference reference;
    if (screen->m_enumeration_complete)
        return;
    c_content_catalogue *catalogue = &content_catalogues().user_catalogues[screen->m_controller_index];
    if (!content_catalogue_has_storage_device(catalogue))
        return;
    if (!(_rotl(catalogue->m_flags.value, 32 - c_content_catalogue::_enumeration_completed_bit) & 1))
        return;
    int index = content_catalogue_first_content_item_index(catalogue);
    {
        while (index != -1) {
            if (screen->m_saved_film_count >= SAVED_ITEM_LIST_CAPACITY(screen->m_saved_films))
                break;
            if (content_catalogue_content_item_get_saved_game_metadata(catalogue, index, &entry)) {
                if (entry.file_type == _saved_game_film || entry.file_type == _saved_game_film_clip) {
                    if (gui_saved_film_subitem_datasource_film_matches_category(screen, &entry) &&
                        content_catalogue_content_item_get_game_file_reference(catalogue, index,
                            (s_file_reference *)&reference))
                    {
                        long slot = screen->m_saved_film_count++;
                        screen->m_saved_films[slot] = c_gui_saved_film_selected_item(&entry,
                            static_cast<e_saved_film_category>(screen->m_category), _gui_stored_item_location_saved_game_file,
                            screen->m_controller_index, &reference, 0, content_catalogue_content_item_is_corrupt(catalogue, index),
                            content_catalogue_content_item_is_new(catalogue, index));
                    }
                }
            }
            index = content_catalogue_next_content_item_index(catalogue, index);
        }
    }
    qsort(screen->m_saved_films, screen->m_saved_film_count, sizeof(c_gui_saved_film_selected_item), (int (*)(const void *, const void *))saved_film_sort_proc);
    screen->m_enumeration_complete = 1;
}

// @address 0x509570 saved_film_sort_proc
extern "C" int saved_film_sort_proc(const c_gui_saved_film_selected_item *item_a, const c_gui_saved_film_selected_item *item_b)
{
    int result;
    s_ui_saved_game_item_metadata metadata_a;
    s_ui_saved_game_item_metadata metadata_b;
    item_a->get_metadata(&metadata_a);
    item_b->get_metadata(&metadata_b);
    unsigned __int64 sort_key_b = item_b->m_sort_order;
    unsigned __int64 sort_key_a = item_a->m_sort_order;
    if (sort_key_a < sort_key_b)
        result = 1;
    else if (sort_key_a > sort_key_b)
        result = -1;
    else if (metadata_a.date > metadata_b.date)
        result = -1;
    else if (metadata_a.date < metadata_b.date)
        result = 1;
    else
        result = wcscmp(item_a->get_title(), item_b->get_title());
    return result;
}

// @address 0x509068 gui_saved_film_subitem_datasource_update_autosave_enumeration
extern "C" void gui_saved_film_subitem_datasource_update_autosave_enumeration(c_gui_saved_film_subitem_datasource *screen)
{
    if (!screen->m_enumeration_complete)
    {
        s_saved_film_scratch scratch;
        c_autosave_queue_enumerator *enumerator = &screen->m_autosave_enumerator;
        while (enumerator->are_items_available() && enumerator->dequeue_item(&scratch.item))
        {
            if (scratch.item.state == s_saved_game_item_enumeration_data::_item_state_ready &&
                gui_saved_film_subitem_datasource_film_matches_category(screen, &scratch.item.metadata))
            {
                if (screen->m_saved_film_count < SAVED_ITEM_LIST_CAPACITY(screen->m_saved_films))
                {
                    long slot = screen->m_saved_film_count++;
                    screen->m_saved_films[slot] = c_gui_saved_film_selected_item(&scratch.item.metadata,
                        static_cast<e_saved_film_category>(screen->m_category), _gui_stored_item_location_autosave_queue,
                        screen->m_controller_index, &scratch.item.file, 0, false, false);
                }
            }
        }
        qsort(screen->m_saved_films, screen->m_saved_film_count, sizeof(c_gui_saved_film_selected_item), (int (*)(const void *, const void *))saved_film_sort_proc);
        if (!enumerator->is_busy() && !enumerator->are_items_available())
            screen->m_enumeration_complete = 1;
    }
}

typedef char saved_film_workspace_completion_offset[(offsetof(s_saved_film_workspace, saved_complete) == 4) ? 1 : -1];

typedef char saved_film_item_metadata_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_saved_film_selected_item, m_metadata) == 0x18))) ? 1 : -1];
typedef char saved_film_item_file_offset[(sizeof(void *) != 4 || (offsetof(c_gui_saved_film_selected_item, file_reference) == 0x194)) ? 1 : -1];
typedef char saved_film_category_special_item_type_offset[(offsetof(s_film_category, special_item_type) == 0x264) ? 1 : -1];

typedef char saved_film_m_autosave_enumerator_offset[(sizeof(void *) != 4 || (offsetof(c_gui_saved_film_subitem_datasource, m_autosave_enumerator) == 0x19ba8)) ? 1 : -1];
typedef char saved_film_item_size[(sizeof(void *) != 4 || ((sizeof(c_gui_saved_film_selected_item) == 0x2b8))) ? 1 : -1];
