// CPU-only coverage for the stack shared by Vulkan fragment hints and urgent work.
#include "../../sdk/d3d/fragment_prewarm.h"

#include <algorithm>
#include <cassert>
#include <cstdio>

struct Part {
    uint32_t fragment_rank;
};

int main()
{
    Part parts[] = {{174}, {191}, {204}, {0}, {0}, {225}};
    unsigned order[] = {0, 1, 2, 3, 4, 5};
    do {
        Part *stack[6] = {};
        unsigned count = 0;
        Part *newest = nullptr;
        for (unsigned index : order) {
            Part *item = &parts[index];
            if (item->fragment_rank)
                fragment_prewarm_insert(stack, stack + count, item);
            else
                newest = stack[count] = item;
            ++count;
        }
        // Draw requests and compute exports keep their LIFO priority, even
        // if a fragment arrived later. The remaining work follows first use.
        assert(stack[--count] == newest);
        assert(stack[--count] == (newest == &parts[3] ? &parts[4] : &parts[3]));
        assert(stack[--count] == &parts[0]);
        fragment_prewarm_insert(stack, stack + count, &parts[0]);
        ++count;
        for (unsigned i : {0u, 1u, 2u, 5u})
            assert(stack[--count] == &parts[i]);
        assert(!count);
    } while (std::next_permutation(order, order + 6));
    std::puts("PASS: 720 fragment and urgent queue orders");
}
