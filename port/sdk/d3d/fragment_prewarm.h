#ifndef PORT_FRAGMENT_PREWARM_H
#define PORT_FRAGMENT_PREWARM_H

#include <stdint.h>

// The worker pops from the end. Rank zero is reserved for urgent work
// (compute exports and draws). Insert an observed fragment below those,
// with the earliest observed fragment nearest the top of the stack.
// The caller holds the prewarm monitor and has already allocated *slot.
template <typename T>
static inline void fragment_prewarm_insert(T **first, T **slot, T *part)
{
    while (slot != first && slot[-1]->fragment_rank < part->fragment_rank) {
        *slot = slot[-1];
        --slot;
    }
    *slot = part;
}

#endif
