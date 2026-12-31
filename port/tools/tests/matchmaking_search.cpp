// Standalone CPU test for matchmaking backfill. No game files or network needed.
#include "../../../include/networking/logic/port_matchmaking_search.h"

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main()
{
    // Social Big Team can start at 6v6, but should fill through 8v8 even from a solo search.
    for (long humans = 1; humans <= 16; ++humans) {
        CHECK(port_matchmaking_backfill_target(12, 16, 2, humans) == 16);
        CHECK(port_matchmaking_backfill_target(2, 16, 0, humans) == 16); // Quick Match and Fusion
    }
    CHECK(port_matchmaking_backfill_target(8, 13, 0, 1) == 13); // Living Dead
    CHECK(port_matchmaking_backfill_target(6, 8, 2, 3) == 8);
    CHECK(port_matchmaking_backfill_target(4, 6, 0, 1) == 6);
    CHECK(port_matchmaking_backfill_target(4, 4, 2, 1) == 4);
    CHECK(port_matchmaking_backfill_target(12, 24, 2, 1) == 16);
    CHECK(port_matchmaking_backfill_target(9, 16, 3, 1) == 15);
    CHECK(port_matchmaking_backfill_target(9, 16, 3, 16) == 16);

    s_port_matchmaking_search_clock clock = {};
    const unsigned int start = 0xffff8000u; // wraps during the search
    clock.transition(true, start);
    clock.transition(true, start + 12000); // gathering
    clock.transition(true, start + 28000); // automatic retry
    clock.transition(true, start + 41000); // assembly
    for (int finding = 0; finding <= 1; ++finding) {
        CHECK(!port_matchmaking_backfill_due(1, finding, false, clock.elapsed(start + 44999)));
        CHECK(port_matchmaking_backfill_due(1, finding, false, clock.elapsed(start + 45000)));
        CHECK(!port_matchmaking_backfill_due(2, finding, true, clock.elapsed(start + 120000)));
    }
    // First bot in Find, second in Assemble. No new delay.
    clock.transition(true, start + 45001);
    CHECK(port_matchmaking_backfill_due(1, false, true, clock.elapsed(start + 45750)));
    CHECK(port_matchmaking_within_fill_window(1, 59999));
    CHECK(!port_matchmaking_within_fill_window(1, 60000));
    CHECK(!port_matchmaking_within_fill_window(2, 0));

    clock.transition(false, start + 61000);
    CHECK(clock.elapsed(start + 62000) == 0);
    clock.transition(true, start + 63000);
    CHECK(clock.elapsed(start + 63001) == 1);
    CHECK(!port_matchmaking_backfill_due(1, true, false, clock.elapsed(start + 64000)));

    CHECK(!port_matchmaking_backfill_due(0, true, false, 7999));
    CHECK(port_matchmaking_backfill_due(0, true, false, 8000));
    CHECK(!port_matchmaking_backfill_due(0, false, false, 2999));
    CHECK(port_matchmaking_backfill_due(0, false, false, 3000));
    CHECK(port_matchmaking_backfill_due(0, false, true, 0));
    return 0;
}
