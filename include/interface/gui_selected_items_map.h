#ifndef INTERFACE_GUI_SELECTED_ITEMS_MAP_H
#define INTERFACE_GUI_SELECTED_ITEMS_MAP_H

#include "interface/gui_data.h"
#include "memory/static_arrays.h"
#include <stddef.h>
#include "interface/gui_simple_selected_item.h"
#include "tag_files/file_reference.h"
#include "saved_games/saved_game_collect_files.h"
#include "saved_games/saved_item_list.h"
#include "game/game_types.h"
#include "multithreading/synchronized_value.h"

#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"

struct s_map_category
{
    long type;
    long map_id;
    c_static_wchar_string<48> title;
    c_static_wchar_string<256> description;
    long sort_order;
};

class c_gui_map_category_datasource : public c_gui_ordered_data
{
public:
    // match: 0x505b50: restrict-qualified this preserves shipped-image flag-load scheduling.
    virtual bool initialize(long name) __restrict;
    virtual void get_column_names(long *const column_names, long *column_count);
protected:
    virtual long get_current_item_count_internal();
public:
    c_gui_map_category_datasource(const wchar_t *recent_item_name, const wchar_t *recent_item_description, const wchar_t *file_share_name, const wchar_t *file_share_description);
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);

    c_static_wchar_string<48> m_recent_item_name;
    c_static_wchar_string<256> m_recent_item_description;
    c_static_wchar_string<48> m_file_share_name;
    c_static_wchar_string<256> m_file_share_description;
    s_map_category m_maps[50];
    long m_map_count;
};

typedef char gui_map_category_entry_size[(sizeof(s_map_category) == 0x26c) ? 1 : -1];
typedef char gui_map_category_items_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_map_category_datasource, m_maps) == 0x5cc))) ? 1 : -1];
typedef char gui_map_category_count_offset[(sizeof(void *) != 4 || ((offsetof(c_gui_map_category_datasource, m_map_count) == 0x7ee4))) ? 1 : -1];

int map_selected_item_sort_proc(const void *a, const void *b);

class c_gui_map_selected_item : public c_gui_simple_selected_item
{
public:
    c_gui_map_selected_item();
    c_gui_map_selected_item(const s_ui_saved_game_item_metadata *metadata, e_gui_selected_item_location location,
        long controller_index, const s_file_reference *file, long sort_order, long, unsigned char enabled, unsigned char corrupt);
    virtual bool get_file_path(char *path, long maximum_characters) const;
    __forceinline long get_special_item_type() const { return m_special_item_type; }
    __forceinline long get_sort_order() const { return m_sort_order; }
    __forceinline long get_map_id() const { return m_metadata.map_id; }
    c_gui_map_selected_item &operator=(const c_gui_map_selected_item &other);
    bool get_map_variant(class c_map_variant *map_variant) const;
private:
    long controller_index;
    s_file_reference m_file_reference;
    long m_sort_order;
};

class c_gui_map_subitem_selectable_item_datasource : public c_gui_ordered_data {
public:
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
    virtual const c_gui_selected_item *get_gui_selected_item(long element_handle) const;
    __forceinline long item_count() const { return m_map_count; }
    __forceinline const c_gui_map_selected_item *item_at(long index) const { return &m_maps[index]; }
    long is_enumerating();
    void cancel();
    virtual bool initialize(long name, e_map_id map_id, e_controller_index controller_index);
#if !defined(_XBOX) || defined(__clang__)
    // dispose() is cancel() (0x4ec448), update() the enumeration pump (0x4ec498), is_busy() is_enumerating()
    // (0x4ecca0).
    virtual void dispose() { cancel(); }
    virtual void update() { begin_enumeration(m_controller_index, static_cast<e_map_id>(m_enumeration_map_id)); }
    virtual bool is_busy() { return is_enumerating() != 0; }
#endif
protected:
    virtual long get_current_item_count_internal();
    void update_autosave_enumeration(long controller_index, e_map_id map_id);
    void update_content_enumeration(long controller_index, e_map_id map_id);
    void begin_enumeration(long controller_index, e_map_id map_id);
public:
    c_gui_map_subitem_selectable_item_datasource();
protected:
    long m_enumeration_map_id;
    SAVED_ITEM_LIST(c_gui_map_selected_item, m_maps);
    long m_map_count;
    long m_controller_index;
    unsigned char m_enumeration_complete;
    c_autosave_queue_enumerator m_autosave_enumerator;
};

#endif // INTERFACE_GUI_SELECTED_ITEMS_MAP_H
