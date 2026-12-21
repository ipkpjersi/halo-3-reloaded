#include <initializer_list>
#include <cassert>
#include <cstdio>
#include "../../sdk/online/mp_bots_post.inl"

int main()
{
    for (float radius : {2.f, 3.f, 5.f}) {
        s_post_return state{};
        int old_changes = 0, changes = 0;
        bool old_return = false;
        for (int tick = 0; tick < 120; ++tick) {
            float distance = radius + ((tick / 6) % 2 ? -.1f : .1f);
            bool previous = state.closing;
            bool closing = post_return_update(state, 4, 0, 7, radius, distance);
            changes += previous != closing;
            old_changes += old_return != (distance > radius);
            old_return = distance > radius;
            assert(closing && !post_allows_detour(closing, radius, radius * .5f));
        }
        assert(old_changes == 20 && changes == 1);
        assert(!post_return_update(state, 4, 0, 7, radius, radius * .65f));
        assert(post_allows_detour(false, radius, radius * .5f));
        assert(!post_allows_detour(false, radius, radius + 1.f));
        assert(post_return_update(state, 5, 0, 7, radius, radius + 1.f));
        assert(!post_return_update(state, 5, 0, 8, radius, radius));
        assert(post_return_update(state, 5, 0, 8, radius, radius + 1.f));
        assert(!post_return_update(state, 0, 0, 8, radius, radius + 1.f));
    }
    puts("Guard and escort boundary checks passed");
}
