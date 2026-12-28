// clang++ -std=c++17 -Wall -Wextra -Werror port/tools/tests/bot_nav_start.cpp -o bot_nav_start
#include <cassert>
#include <cstdio>

enum { _map_id_sandbox = 730 };
static const unsigned long stock = 0xd4141a0ful;
static const unsigned long matchmaking = 0x7fbf2f6dul;
static const struct { long map_id; unsigned long terrain; } k_bot_shipped_maps[] = {
    { _map_id_sandbox, stock }, { 740, matchmaking }, { _map_id_sandbox, matchmaking }
};
static int k_bot_shipped_map_count = 2;
#include "../../sdk/online/mp_bots_nav_start.inl"
#include "../../sdk/online/mp_bots_survey_budget.inl"

int main()
{
    // The other map's bake cannot replace Sandbox. An exact Sandbox bake takes precedence.
    assert(bot_shipped_terrain(_map_id_sandbox, stock) == stock);
    assert(bot_shipped_terrain(_map_id_sandbox, matchmaking) == stock);
    assert(bot_shipped_terrain(740, matchmaking) == matchmaking);
    assert(bot_shipped_terrain(_map_id_sandbox, 1234) == 1234);
    ++k_bot_shipped_map_count;
    assert(bot_shipped_terrain(_map_id_sandbox, matchmaking) == matchmaking);

    s_sv_budget budget = {};
    budget.rays_per_tick = 1500;
    for (int i = 0; i < 60; ++i)
        budget.sample(1500, 1.5, true);
    assert(budget.rays_per_tick == 1500 && !budget.window_ticks);
    // Only active scan work contributes. At one microsecond per ray, 5000 rays fit in 5 ms.
    for (int i = 0; i < 29; ++i)
        budget.sample(1500, 1.5, false);
    budget.sample(0, 33.0, false);
    budget.sample(1500, 0.0, false);
    assert(budget.rays_per_tick == 1500);
    budget.sample(1500, 1.5, false);
    assert(budget.rays_per_tick == 5000 && budget.us_per_ray == 1.0f);
    for (int i = 0; i < 30; ++i)
        budget.sample(1000, 10.0, false);
    assert(budget.rays_per_tick == 800);
    for (int i = 0; i < 30; ++i)
        budget.sample(1000, 0.1, false);
    assert(budget.rays_per_tick == 20000);
    std::puts("Bot navigation startup checks passed");
}
