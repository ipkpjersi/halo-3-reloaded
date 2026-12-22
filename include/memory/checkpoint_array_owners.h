#ifndef MEMORY_CHECKPOINT_ARRAY_OWNERS_H
#define MEMORY_CHECKPOINT_ARRAY_OWNERS_H

#include "memory/data_types.h"
#include "saved_games/game_state_constants.h"
#include <stddef.h>

// The primary game state is overwritten in place. Keep the allocator from
// each live array's initialization outside the bytes saved to a checkpoint.
struct s_checkpoint_array_owners
{
    // Four primary restricted regions, each with at most 128 registered members.
    struct entry { s_data_array *array; c_allocation_base *owner; };
    entry entries[4 * 128];
    char *base;
    unsigned count;

    void reset(char *buffer)
    {
        base = buffer;
        count = 0;
    }

    bool contains(const s_data_array *array) const
    {
        return base && (size_t)array - (size_t)base <= k_game_state_file_size - sizeof(*array);
    }

    void remember(s_data_array *array)
    {
        if (!contains(array))
            return;
        for (unsigned i = 0; i < count; ++i) {
            if (entries[i].array == array) {
                entries[i].owner = array->allocator;
                return;
            }
        }
        if (count < sizeof(entries) / sizeof(entries[0]))
            entries[count++] = {array, array->allocator};
    }

    void forget(s_data_array *array)
    {
        if (!contains(array))
            return;
        for (unsigned i = 0; i < count; ++i) {
            if (entries[i].array == array) {
                entries[i] = entries[--count];
                return;
            }
        }
    }

    void restore() const
    {
        for (unsigned i = 0; i < count; ++i)
            entries[i].array->allocator = entries[i].owner;
    }
};

extern s_checkpoint_array_owners g_checkpoint_array_owners;

#endif
