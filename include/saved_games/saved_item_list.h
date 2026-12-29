#ifndef SAVED_GAMES_SAVED_ITEM_LIST_H
#define SAVED_GAMES_SAVED_ITEM_LIST_H

#include "saved_games/saved_item_limits.h"

// A menu's list of saved items. The console keeps it in an array inside the menu's object. The 64-bit port's is larger
// and on the process heap: the UI memory pool has a fixed size, and comes out of the memory the maps use.
#ifdef HALO3_64BIT

#include <new>
#include "cseries/crt_xdk.h"

template<class t_item>
class c_saved_item_list {
public:
    c_saved_item_list() : m_items(0), m_capacity(0) {}
    // In expanded mode the base map, tag-defined game types and presets are extra menu rows.
    bool initialize(long built_in_count)
    {
        const long limit = saved_item_limit();
        const long count = limit == k_retail_saved_items ? limit : limit + built_in_count;
        if (m_items)
            return count <= m_capacity;
        m_items = static_cast<t_item *>(RtlAllocateHeap(GetProcessHeap(), 0, count * sizeof(t_item)));
        if (!m_items)
            return false;
        m_capacity = count;
        for (long index = 0; index < capacity(); ++index)
            new (&m_items[index]) t_item;
        return true;
    }
    ~c_saved_item_list()
    {
        for (long index = 0; index < capacity(); ++index)
            m_items[index].~t_item();
        if (m_items != 0)
            RtlFreeHeap(GetProcessHeap(), 0, m_items);
    }
    // 0 when there was no memory for the list
    long capacity() const { return m_capacity; }
    operator t_item *() { return m_items; }
    operator const t_item *() const { return m_items; }

private:
    c_saved_item_list(const c_saved_item_list &);
    c_saved_item_list &operator=(const c_saved_item_list &);

    t_item *m_items;
    long m_capacity;
};

#define SAVED_ITEM_LIST(type, name) c_saved_item_list<type> name
#define SAVED_ITEM_LIST_CAPACITY(name) ((name).capacity())

#else

#define SAVED_ITEM_LIST(type, name) type name[k_retail_saved_items]
#define SAVED_ITEM_LIST_CAPACITY(name) k_retail_saved_items

#endif

#endif // SAVED_GAMES_SAVED_ITEM_LIST_H
