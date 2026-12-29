#ifndef INTERFACE_GUI_GAME_VARIANT_DATASOURCE_TYPES_H
#define INTERFACE_GUI_GAME_VARIANT_DATASOURCE_TYPES_H

#include <stddef.h>
#include "interface/gui_data.h"
#include "interface/gui_selected_items_game_variant.h"
#include "tag_files/file_reference.h"
#include "saved_games/saved_game_collect_files.h"
#include "saved_games/saved_item_list.h"

#include "multithreading/synchronized_value.h"
#include "cseries/async.h"
#include "cseries/async_block.h"

class c_gui_game_variant_subitem_selectable_item_datasource : public c_gui_ordered_data {
public:
    __forceinline c_gui_game_variant_subitem_selectable_item_datasource() :
        m_game_engine_type(_game_engine_type_none), m_game_variant_count(0), m_controller_index(-1), m_enumeration_complete(false) {}
    virtual void dispose();
    virtual void update();
    virtual bool is_busy();
    virtual void get_column_names(long *const column_names, long *column_count);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
    virtual const c_gui_selected_item *get_gui_selected_item(long element_handle) const;
    virtual bool initialize(long name, e_game_engine_type game_engine_type, e_controller_index controller_index);
    void update_autosave_enumeration();
protected:
    virtual long get_current_item_count_internal();
public:
    e_game_engine_type m_game_engine_type;
    SAVED_ITEM_LIST(c_gui_game_variant_selected_item, m_game_variants);
    long m_game_variant_count;
    long m_controller_index;
    bool m_enumeration_complete;
    c_autosave_queue_enumerator m_autosave_enumerator;
};
typedef char gv_subitem_entries_offset[
    (sizeof(void *) != 4 || offsetof(c_gui_game_variant_subitem_selectable_item_datasource, m_game_variants) == 0x110) ? 1 : -1];
typedef char gv_subitem_count_offset[
    (sizeof(void *) != 4 || offsetof(c_gui_game_variant_subitem_selectable_item_datasource, m_game_variant_count) == 0x196e0) ? 1 : -1];
typedef char gv_subitem_queue_offset[
    (sizeof(void *) != 4 || offsetof(c_gui_game_variant_subitem_selectable_item_datasource, m_autosave_enumerator) == 0x196f0) ? 1 : -1];


#include "interface/gui_selected_items_map.h"
class c_gui_game_variant_category_datasource : public c_gui_ordered_data {
public:
    c_gui_game_variant_category_datasource(const wchar_t *recent_item_name, const wchar_t *recent_item_description,
        const wchar_t *file_share_name, const wchar_t *file_share_description);
private:
    void add_game_engine(c_gui_data *datasource, e_game_engine_type game_engine_type);
public:
    virtual bool initialize(long name);
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
    virtual void get_column_names(long *const column_names, long *column_count);
protected:
    virtual long get_current_item_count_internal();
    static long get_game_engine_sort_order(c_gui_data *datasource, long game_engine_index);
    c_static_wchar_string<48> m_recent_item_name;
    c_static_wchar_string<256> m_recent_item_description;
    c_static_wchar_string<48> m_file_share_name;
    c_static_wchar_string<256> m_file_share_description;
public:
    struct s_game_variant_category
    {
        long special_item_type;
        long game_engine_type;
        c_static_wchar_string<48> title;
        wchar_t description[256];
        long sort_order;
        __forceinline s_game_variant_category() { description[0] = 0; }
    };
protected:
    c_static_array<s_game_variant_category, 11> m_game_variants;
    long m_game_engine_count;
};

#endif
