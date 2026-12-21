// clang -O1 -Wall -Wextra -Werror port/tools/tests/sort_order.c -o sort_order
// The game's sort must give the Windows order for ties on every platform, or Lockstep co-op goes out of sync.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../sdk/runtime/sort_windows.h"

// The same fixed sequence of lists on every machine.
static unsigned long long state = 2007;
static unsigned next(void)
{
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return (unsigned)(state >> 32);
}

typedef struct { float weight; int next_index; int id; } entry;

// The rules in tu/: actor_perception.cpp, clump.cpp, damage.cpp and collisions.cpp.
#define PERCEPTION(a, b) ((a)->weight >= (b)->weight ? -1 : 1)
#define CLUMP(a, b) ((a)->weight > (b)->weight ? -1 : (a)->weight < (b)->weight ? 1 : \
    (a)->next_index != -1 && (b)->next_index == -1 ? -1 : 1)
#define DAMAGE(a, b) ((a)->weight > (b)->weight ? 1 : -1)
#define COLLISION(a, b) ((a)->weight > (b)->weight ? 1 : (a)->weight < (b)->weight ? -1 : 0)
#define RULE(name, compare) \
    static int PORT_MS_ABI name##_game(const void *a, const void *b) \
    { return compare((const entry *)a, (const entry *)b); } \
    static int name##_host(const void *a, const void *b) \
    { return compare((const entry *)a, (const entry *)b); }
RULE(perception, PERCEPTION)
RULE(clump, CLUMP)
RULE(damage, DAMAGE)
RULE(collision, COLLISION)

static const struct {
    const char *name;
    port_ms_cmp_fn game;
    int (*host)(const void *, const void *);
    unsigned long long windows_order; // Recorded from the Windows C library's qsort.
} rules[] = {
    { "perception", perception_game, perception_host, 0x2013024e30cce8aaULL },
    { "clump", clump_game, clump_host, 0x78c0f29b39e6fd74ULL },
    { "damage", damage_game, damage_host, 0x2ace59197cc663c6ULL },
    { "collision", collision_game, collision_host, 0x95b57277da2b6c2aULL },
};

static unsigned long long add(unsigned long long hash, const entry *list, int count)
{
    for (int i = 0; i < count; ++i)
        hash = (hash ^ (unsigned)list[i].id) * 1099511628211ULL;
    return hash;
}

int main(void)
{
    int failures = 0;
    for (unsigned r = 0; r < sizeof(rules) / sizeof(rules[0]); ++r) {
        unsigned long long game_order = 14695981039346656037ULL, host_order = game_order;
        int host_differs = 0;
        for (int round = 0; round < 20000; ++round) {
            entry game[256], host[256];
            int count = (int)(next() % (round % 50 ? 40 : 257));
            unsigned distinct = 1 + next() % (round % 3 ? 4 : 1000);
            for (int i = 0; i < count; ++i) {
                game[i].weight = (float)(next() % distinct) * 0.25f;
                game[i].next_index = next() & 1 ? -1 : (int)(next() % 16);
                game[i].id = i;
            }
            memcpy(host, game, sizeof(entry) * (size_t)count);
            sort_windows_checked(game, (size_t)count, sizeof(entry), rules[r].game);
            qsort(host, (size_t)count, sizeof(entry), rules[r].host);
            host_differs += memcmp(game, host, sizeof(entry) * (size_t)count) != 0;
            game_order = add(game_order, game, count);
            host_order = add(host_order, host, count);
        }
        printf("%-10s game %016llx, this C library %016llx (%d of 20000 lists differ)\n", rules[r].name, game_order,
            host_order, host_differs);
        failures += game_order != rules[r].windows_order;
#ifdef _WIN32
        failures += host_differs != 0;
#endif
    }
    puts(failures ? "FAIL" : "PASS");
    return failures != 0;
}
