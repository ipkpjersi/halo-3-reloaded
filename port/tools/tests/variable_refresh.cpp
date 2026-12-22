// clang++ -std=c++17 -Wall -Wextra -Werror port/tools/tests/variable_refresh.cpp -o variable_refresh
#include <cstdio>
#include "../../sdk/d3d/frame_pacing.h"
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main()
{
    // Uncapped, or a cap at or above the display's rate, stays just below it.
    const unsigned rates[][2] = { {60, 59}, {75, 73}, {100, 97}, {120, 116}, {144, 138}, {165, 157}, {240, 224}, {360, 324} };
    for (const auto &r : rates) {
        CHECK(variable_refresh_rate(0, r[0]) == r[1]);
        CHECK(variable_refresh_rate(r[0], r[0]) == r[1]);
        CHECK(variable_refresh_rate(1000, r[0]) == r[1]);
        // A lower cap is the player's choice.
        CHECK(variable_refresh_rate(50, r[0]) == 50);
        CHECK(variable_refresh_rate(r[1], r[0]) == r[1]);
    }
    for (unsigned refresh = 0; refresh <= 1000; ++refresh) {
        // The original 30 FPS never changes, and no display rate can switch a faster game to it.
        CHECK(variable_refresh_rate(30, refresh) == 30);
        CHECK(variable_refresh_rate(60, refresh) > 30 && variable_refresh_rate(60, refresh) <= 60);
        // Unknown and implausible rates leave the cap alone.
        if (refresh < 40)
            CHECK(variable_refresh_rate(0, refresh) == 0 && variable_refresh_rate(144, refresh) == 144);
        else
            CHECK(variable_refresh_rate(0, refresh) > 30 && variable_refresh_rate(0, refresh) < refresh);
    }
    return 0;
}
