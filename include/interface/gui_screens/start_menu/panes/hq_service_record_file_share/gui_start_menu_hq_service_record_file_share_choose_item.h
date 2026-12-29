#ifndef INTERFACE_GUI_SCREENS_START_MENU_PANES_HQ_SERVICE_RECORD_FILE_SHARE_GUI_START_MENU_HQ_SERVICE_RECORD_FILE_SHARE_CHOOSE_ITEM_H
#define INTERFACE_GUI_SCREENS_START_MENU_PANES_HQ_SERVICE_RECORD_FILE_SHARE_GUI_START_MENU_HQ_SERVICE_RECORD_FILE_SHARE_CHOOSE_ITEM_H

#include "interface/c_gui_screen_widget.h"
#include "interface/c_player_profile.h"
#include "cseries/async_xoverlapped_types.h"
#include "networking/online/virtual_keyboard_task.h"
#include "networking/online/online_file_work_item_types.h"
#include "saved_games/saved_game_file_types.h"
#include "interface/gui_data.h"
#include "tag_files/file_reference.h"
#include "tag_files/file_last_modification_date.h"
#include "saved_games/saved_game_collect_files.h"
#include "saved_games/saved_game_item_metadata.h"
#include "saved_games/saved_item_list.h"
#include "memory/static_arrays.h"
#include "multithreading/synchronized_value.h"
#include "tag_files/string_ids.h"

class c_gui_content_item_datasource : public c_gui_ordered_data
{
public:
    __forceinline c_gui_content_item_datasource(e_controller_index controller_index, e_saved_game_file_type item_type)
        : m_controller_index(controller_index), m_item_type(item_type), m_content_item_count(0), m_enumeration_complete(false)
    {
#ifdef HALO3_64BIT
        m_content_items.initialize(0);
#endif
    }
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual long get_current_item_count_internal();
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
    virtual void update();

    e_controller_index m_controller_index;
    e_saved_game_file_type m_item_type;
    SAVED_ITEM_LIST(s_saved_game_item_enumeration_data, m_content_items);
    long m_content_item_count;
    bool m_enumeration_complete;
    __forceinline const s_saved_game_item_metadata *get_metadata(long element_handle) const
    {
        const s_saved_game_item_metadata *metadata = 0;
        if (element_handle >= 0 && element_handle < m_content_item_count)
            metadata = &m_content_items[element_handle].metadata;
        return metadata;
    }
private:
    void update_enumeration();
};


typedef char file_share_content_items_offset[(sizeof(void *) != 4 || offsetof(c_gui_content_item_datasource, m_content_items) == 0x118) ? 1 : -1];
typedef char file_share_content_count_offset[(sizeof(void *) != 4 || offsetof(c_gui_content_item_datasource, m_content_item_count) == 0x13d40) ? 1 : -1];
typedef char file_share_content_datasource_size[(sizeof(void *) != 4 || sizeof(c_gui_content_item_datasource) == 0x13d48) ? 1 : -1];

// Functions defined in tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share_choose_item.cpp.

class c_gui_start_menu_hq_service_record_file_share_choose_item;

extern "C" bool parse_quota_used(void *context, wchar_t *buffer, unsigned long buffer_length);
extern "C" bool parse_quota_total(void *context, wchar_t *buffer, unsigned long buffer_length);

class c_gui_start_menu_hq_service_record_file_share_choose_item : public c_gui_screen_widget
{
public:
    // values of c_gui_start_menu_hq_service_record_file_share_choose_item::m_preparing_to_upload_state
    enum e_preparing_to_upload_state
    {
        _preparing_to_upload_state_none = 0,
        _preparing_to_upload_state_verifying_string,
        _preparing_to_upload_state_edit_name,
        _preparing_to_upload_state_edit_description,
        _preparing_to_upload_state_async_edit_operation_running
    };

    __forceinline c_gui_start_menu_hq_service_record_file_share_choose_item(long name) :
        c_gui_screen_widget(name),
        m_content_item_datasource(0),
        m_preparing_to_upload_state(_preparing_to_upload_state_none),
        m_upload_filename(),
        m_string_verify_task("..\\interface\\gui_screens\\start_menu\\panes\\hq_service_record_file_share\\"
            "gui_start_menu_hq_service_record_file_share_choose_item.cpp", 219),
        m_keyboard_task(c_virtual_keyboard_task::get_instance(
            "..\\interface\\gui_screens\\start_menu\\panes\\hq_service_record_file_share\\"
            "gui_start_menu_hq_service_record_file_share_choose_item.cpp",
            223, k_no_controller, 0, 0, 0, 256, 0)),
        m_async_task_id(NONE),
        m_async_task_done(),
        m_async_task_success(),
        m_async_task_saved_game_result(0)
    {
    }
    virtual void update_render_state(unsigned long current_milliseconds);
    virtual bool handle_controller_input_message(const c_controller_input_message *message);
    virtual bool handle_list_item_chosen(const c_controller_input_message *message, long list_name, c_gui_list_item_widget *list_item_widget, c_gui_data *datasource);
    virtual void update(unsigned long current_milliseconds);
    virtual void initialize();
    virtual void initialize_datasource();
    virtual void dispose();
    virtual c_gui_bitmap_widget *create_bitmap_widget(const s_runtime_bitmap_widget_definition *definition);
    virtual bool handle_dialog_result(const c_dialog_result_message *dialog_result_message);
private:
    void update_prepare_to_upload();

public:
    void setup(unsigned __int64 user_xuid, unsigned __int64 share_xuid, long slot_index, long quota_used, long quota_total, e_saved_game_file_type item_type)
    {
        m_user_xuid = user_xuid;
        m_share_xuid = share_xuid;
        m_slot_index = slot_index;
        m_quota_used = quota_used;
        m_quota_total = quota_total;
        m_item_type = item_type;
    }
    long get_quota_used() { return m_quota_used; }
    long get_quota_total() { return m_quota_total; }

    unsigned __int64 m_user_xuid;
    unsigned __int64 m_share_xuid;
    long m_slot_index;
    long m_quota_used;
    long m_quota_total;
    int m_item_type;
    c_gui_content_item_datasource *m_content_item_datasource;
    long m_preparing_to_upload_state;
    s_online_file_description m_upload_description;
    c_static_string<256> m_upload_filename;
    c_string_verify_task m_string_verify_task;
    long m_rename_element_handle;
    c_virtual_keyboard_task *m_keyboard_task;
    wchar_t m_virtual_keyboard_results_buffer[256];
    long m_game_content_type;
    long m_async_task_id;
    c_synchronized_long m_async_task_done;
    c_synchronized_long m_async_task_success;
    long m_async_task_saved_game_result;
};
typedef char file_share_choose_item_file_name_offset[(sizeof(void *) != 4
    || offsetof(c_gui_start_menu_hq_service_record_file_share_choose_item, m_upload_filename) == 0x1bb8) ? 1 : -1];
typedef char file_share_choose_item_task_offset[(sizeof(void *) != 4
    || offsetof(c_gui_start_menu_hq_service_record_file_share_choose_item, m_string_verify_task) == 0x1cb8) ? 1 : -1];
typedef char file_share_choose_item_keyboard_offset[(sizeof(void *) != 4
    || offsetof(c_gui_start_menu_hq_service_record_file_share_choose_item, m_keyboard_task) == 0x2500) ? 1 : -1];
typedef char file_share_choose_item_size[(sizeof(void *) != 4
    || sizeof(c_gui_start_menu_hq_service_record_file_share_choose_item) == 0x2718) ? 1 : -1];

#endif // INTERFACE_GUI_SCREENS_START_MENU_PANES_HQ_SERVICE_RECORD_FILE_SHARE_GUI_START_MENU_HQ_SERVICE_RECORD_FILE_SHARE_CHOOSE_ITEM_H
