#ifndef INTERFACE_GUI_SELECTED_ITEMS_SAVED_FILM_H
#define INTERFACE_GUI_SELECTED_ITEMS_SAVED_FILM_H

#include "saved_games/saved_film_category_types.h"

// Functions defined in tu/interfacelibxbox/gui_selected_items_saved_film.cpp.

#include "interface/gui_selected_item_metadata.h"
#include "tag_files/file_reference.h"
#include "saved_games/saved_game_collect_files.h"
#include "saved_games/saved_item_list.h"
#include "interface/gui_data.h"
#include "interface/gui_simple_selected_item.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"

class c_gui_saved_film_selected_item : public c_gui_simple_selected_item
{
public:
    virtual bool get_file_path(char *path, long maximum_characters) const;
    c_gui_saved_film_selected_item();
    c_gui_saved_film_selected_item(const s_saved_game_item_metadata *metadata, e_saved_film_category category,
        e_gui_selected_item_location location, long controller, const s_file_reference *reference, long,
        bool corrupt, bool is_new);
    c_gui_saved_film_selected_item &operator=(const c_gui_saved_film_selected_item &other);

    long controller_index;
    s_file_reference file_reference;
    unsigned __int64 m_sort_order;
    e_saved_film_category m_category;
    e_saved_film_category get_saved_film_category() const { return m_category; }
    bool get_film_details(struct game_options *options, long *out_length_in_ticks, long *out_start_tick) const;
};
struct c_gui_saved_film_subitem_datasource;


extern "C" void gui_saved_film_subitem_datasource_update_content_enumeration(c_gui_saved_film_subitem_datasource *screen);
extern "C" int saved_film_sort_proc(const c_gui_saved_film_selected_item *item_a, const c_gui_saved_film_selected_item *item_b);
extern "C" void gui_saved_film_subitem_datasource_update_autosave_enumeration(c_gui_saved_film_subitem_datasource *screen);

struct c_gui_saved_film_subitem_datasource : c_gui_ordered_data {
 virtual bool initialize(long name);
 virtual void dispose();
 virtual bool is_busy();
 virtual bool get_integer_value(long element_handle, long value_name, long *value);
 virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *buffer);
 virtual bool get_string_id_value(long element_handle, long value_name, long *value);
 virtual void update();
 virtual void get_column_names(long *const column_names, long *column_count);
 virtual const c_gui_selected_item *get_gui_selected_item(long element_handle) const;
protected:
 virtual long get_current_item_count_internal();
public:
 int unused;
 SAVED_ITEM_LIST(c_gui_saved_film_selected_item, m_saved_films); int m_saved_film_count,m_category,m_controller_index; bool m_enumeration_complete; c_autosave_queue_enumerator m_autosave_enumerator;
 c_gui_saved_film_subitem_datasource(int,int);

};
struct s_film_category
{
    wchar_t name[48];
    wchar_t description[256];
    e_saved_film_category category;
    long special_item_type;
};
class c_gui_saved_film_category_datasource : public c_gui_ordered_data
{
public:
    __forceinline c_gui_saved_film_category_datasource(long owner_screen_index) : c_gui_ordered_data()
    {
        m_owner_screen_index = owner_screen_index;
        m_saved_film_count = 0;
    }
    virtual bool get_text_value(long element_handle, long value_name, c_static_wchar_string<1024> *value);
    virtual bool initialize(long name);
    virtual void get_column_names(long *const names, long *column_count);
    virtual bool get_integer_value(long element_handle, long value_name, long *value);
    virtual bool get_string_id_value(long element_handle, long value_name, long *value);
protected:
    virtual long get_current_item_count_internal();
private:
    void add_category(long title_id, long description_id, e_saved_film_category category, long mode);
public:
    c_static_array<s_film_category, 7> m_saved_films;
    long m_saved_film_count;
    long m_owner_screen_index;
};
#endif // INTERFACE_GUI_SELECTED_ITEMS_SAVED_FILM_H
