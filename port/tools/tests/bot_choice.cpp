// One errand at a time, chosen once and seen through (port/sdk/online/mp_bots_choice.inl).
//   clang++ -std=c++17 -Wall -Wextra -Werror port/tools/tests/bot_choice.cpp -o bot_choice && ./bot_choice
#include <cassert>
#include <cmath>
#include <cstdio>
struct real_point3d { float x, y, z; };
struct real_vector3d { float i, j, k; };
static float vec_dist_sq(real_point3d a, real_point3d b)
{
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}
static float vec_dist(real_point3d a, real_point3d b) { return std::sqrt(vec_dist_sq(a, b)); }
#include "../../sdk/online/mp_bots_choice.inl"

enum { flag = 4, gun = 5, hunt = 6, ground = 10 };
static const real_point3d here = { 0, 0, 0 };
static const real_vector3d still = { 0, 0, 0 };

static s_offer offer(int kind, long key, float worth, float x, bool must = false, long news = 0)
{
    return { kind, 0, key, { x, 0, 0 }, worth, 0, false, must, news };
}

static int pick(const s_choice &c, const s_offer *o, int n, long now, real_vector3d going = still)
{
    return choice_pick(c, o, n, nullptr, here, going, 0.0f, now, nullptr);
}

int main()
{
    // The best wins; what it is doing stands against something a little better, and not against something much better.
    s_choice c = {};
    s_offer o[3] = { offer(gun, 1, 5.0f, 10), offer(hunt, 2, 5.5f, 10), offer(ground, 0, 2.0f, 10) };
    assert(pick(c, o, 3, 0) == 1);
    choice_take(c, o[0], here, 0, 0.0f);
    assert(pick(c, o, 3, 0) == 0);
    o[1].worth = 6.0f;
    assert(pick(c, o, 3, 0) == 1);
    // The same errand taken again keeps the time it was begun, and is looked at again later.
    choice_take(c, o[0], here, 50, 0.0f);
    assert(c.now.since == 0 && c.now.review == 50 + k_choice_review);
    // Turning right round takes a better reason.
    s_offer turn[2] = { offer(hunt, 2, 5.5f, -10), offer(hunt, 3, 5.0f, 10) };
    s_choice free = {};
    assert(pick(free, turn, 2, 0) == 0);
    assert(pick(free, turn, 2, 0, { 2, 0, 0 }) == 1);

    // Sandbox, tick 500. The only offer was to recharge shields, with no waypoints yet.
    // The bot's preference still changes the recorded score after the search for cover fails.
    s_offer recharge = { ground, 1, 1, here, 6.2f, 4, true, false, 0 };
    const float lean = -0.062545896f;
    float value = 0;
    assert(choice_pick(free, &recharge, 1, &lean, here, still, 0.0f, 500, &value) == 0);
    recharge.worth = k_choice_unavailable;
    assert(choice_pick(free, &recharge, 1, &lean, here, still, 0.0f, 500, &value) == -1);
    assert(value == k_choice_unavailable + lean);

    // A failed lookout or hunt should still leave any reachable fallback available.
    s_offer watch = offer(ground, 2, 3.6f, 0);
    watch.sub = 2;
    assert(pick(free, &watch, 1, 0) == 0);
    watch.worth = k_choice_unavailable;
    assert(pick(free, &watch, 1, 0) == -1);
    s_offer retry[] = { watch, offer(hunt, 1, 5.0f, 10), offer(ground, 0, 2.0f, 0) };
    assert(pick(free, retry, 3, 0) == 1);
    retry[1].worth = k_choice_unavailable;
    assert(pick(free, retry, 3, 0) == 2);
    assert(pick(free, retry, 2, 0) == -1);

    // Nowhere: three seconds on the spot. Not while it waits on purpose, and not while it covers ground on the way round.
    s_errand e = {};
    static_cast<s_offer &>(e) = offer(gun, 1, 5.0f, 10);
    e.best = 10.0f;
    long t = 0;
    for (; t < 200; t++)
        assert(choice_gets_on(e, here, true, false, t));
    for (; t < 289; t++)
        assert(choice_gets_on(e, here, false, false, t));
    assert(!choice_gets_on(e, here, false, false, t));
    e = {};
    static_cast<s_offer &>(e) = offer(gun, 1, 5.0f, 100);
    e.best = 100.0f;
    for (t = 0; t < 299; t++)
        assert(choice_gets_on(e, { 0, t * 0.1f, 0 }, false, false, t));
    assert(!choice_gets_on(e, { 0, t * 0.1f, 0 }, false, false, t + 1));
    // No way there at all: a second and a half.
    e = {};
    static_cast<s_offer &>(e) = offer(gun, 1, 5.0f, 100);
    for (t = 1; t < 47; t++)
        assert(choice_gets_on(e, here, false, true, t));
    assert(!choice_gets_on(e, here, false, true, t));

    // Given up: not that one again, nor one lying beside it, until the time is up or there is news of it.
    s_choice s = {};
    choice_shun(s, o[0], 100, 400);
    assert(choice_shunned(s, offer(gun, 1, 5.0f, 50), 200));
    assert(choice_shunned(s, offer(gun, 9, 5.0f, 12), 200));
    assert(!choice_shunned(s, offer(gun, 9, 5.0f, 50), 200));
    assert(!choice_shunned(s, offer(hunt, 1, 5.0f, 10), 200));
    assert(!choice_shunned(s, offer(gun, 1, 5.0f, 10, false, 150), 200));
    assert(!choice_shunned(s, o[0], 400));
    assert(pick(s, o, 3, 200) == 1);
    // (What the game asks is never given up.)
    s_offer must = offer(flag, 7, 5.0f, 10, true);
    choice_shun(s, must, 100, 400);
    assert(pick(s, &must, 1, 200) == 0);

    // Something new and clearly better is worth a look, once: at once for what the game asks, once a second for the rest.
    s_choice b = {};
    choice_take(b, offer(gun, 1, 5.0f, 10), here, 0, 0.0f);
    choice_looked(b, o, 1, 0);
    s_offer fresh[2] = { offer(gun, 1, 5.0f, 10), offer(hunt, 2, 7.0f, 10) };
    assert(!choice_better(b, fresh, 2, 10));
    assert(choice_better(b, fresh, 2, 30));
    choice_looked(b, fresh, 2, 30);
    assert(!choice_better(b, fresh, 2, 90));
    fresh[1] = offer(flag, 3, 7.0f, 10, true);
    assert(choice_better(b, fresh, 2, 31));
    fresh[1].worth = 5.5f;
    assert(!choice_better(b, fresh, 2, 31));

    // What is asked of it: kept while the game stands as it did, for eight seconds; dropped for something more urgent.
    s_choice a = {};
    assert(!choice_keeps_task(a, 5, flag, 1, false, 1, false, 0.0f, 10));
    a.asked_since = 10;
    a.asked_moment = 5;
    assert(choice_keeps_task(a, 5, flag, 1, false, 1, false, 0.0f, 100));
    assert(choice_keeps_task(a, 5, flag, 2, false, 1, false, 0.0f, 100));
    assert(!choice_keeps_task(a, 5, flag, 1, false, 2, false, 0.0f, 100));
    assert(!choice_keeps_task(a, 6, flag, 1, false, 1, false, 0.0f, 100));
    assert(!choice_keeps_task(a, 5, flag, 1, false, 1, true, 0.0f, 100));
    assert(!choice_keeps_task(a, 5, 0, 0, false, 1, false, 0.0f, 100));
    assert(!choice_keeps_task(a, 5, flag, 1, false, 1, false, 0.0f, 250));
    puts("One errand at a time: checks passed");
}
