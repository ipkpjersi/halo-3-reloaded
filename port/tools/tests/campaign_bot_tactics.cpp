// clang++ port/tools/tests/campaign_bot_tactics.cpp -o campaign_bot_tactics.exe
#include "../../sdk/online/campaign_bot_tactics.h"
#include <assert.h>

int main()
{
    // Two- and three-bot groups always retain a covering shooter and
    // every member gets a window to move. A lone bot never waits for support.
    bool advanced[3] = {};
    for (long tick = 0; tick < 360; ++tick) {
        bool lead = campaign_cover_turn(0, tick, true);
        bool right = campaign_cover_turn(1, tick, true);
        bool left = campaign_cover_turn(-1, tick, true);
        assert(lead || right);
        assert(!campaign_cover_turn(0, tick, false));
        advanced[0] |= !lead;
        advanced[1] |= !right;
        advanced[2] |= !left;
    }
    assert(advanced[0] && advanced[1] && advanced[2]);

    // Prefer a seat with the leader. Only take a second vehicle for a convoy.
    assert(campaign_seat_role(false, true, true, true, true, false, false));
    assert(campaign_seat_role(false, false, true, true, true, false, false));
    assert(!campaign_seat_role(true, false, false, true, true, false, false));
    assert(!campaign_seat_role(true, false, false, false, false, false, false));
    assert(campaign_seat_role(true, false, false, false, true, false, false));
    assert(campaign_seat_role(true, true, false, false, false, true, true));
    assert(!campaign_seat_role(false, true, false, false, false, false, true));
    for (int type = 0; type <= 10; ++type)
        assert(campaign_enter_prompt(type, 42, 1, 42, 1) == (type == 4 || type == 5));
    assert(!campaign_enter_prompt(4, 42, 2, 42, 1));
    assert(!campaign_enter_prompt(5, 42, 1, 99, 1));

    // Losing the objective prompt resets the wait. A persistent control
    // should never be toggled twice while the squad waits beside it.
    s_campaign_device_use device = {-1, 0, -1};
    assert(!device.update(37, 20));
    assert(!device.update(-1, 34));
    assert(!device.update(37, 35));
    assert(!device.update(37, 49));
    assert(device.update(37, 50));
    assert(!device.update(37, 80));
    assert(!device.update(38, 81));
    assert(device.update(38, 96));

    // How far from the leader: every bot stops well inside where it sets off, or it would go back and forth.
    for (int c = 0; c < 16; ++c)
        for (long slot = 1; slot < 4; ++slot) {
            const s_campaign_leash leash = campaign_leash(c & 1, c & 2, c & 4, c & 8, slot);
            assert(leash.stop + 0.7f < leash.start && leash.stop_walk + 1.0f < leash.start_walk);
            assert(leash.start <= leash.start_walk && leash.stop <= leash.stop_walk);
            // On the very edge of it, it makes up its mind once.
            for (int use = 0; use < 2; ++use) {
                bool going = false;
                int changes = 0;
                for (int i = 0; i < 60; ++i) {
                    const float distance = leash.start + (i & 1 ? 0.3f : -0.3f);
                    const bool now_going = campaign_regroup(going, leash, distance, distance, use != 0);
                    changes += now_going != going;
                    going = now_going;
                }
                assert(going && changes == 1);
                assert(!campaign_regroup(true, leash, leash.stop - 0.1f, leash.stop - 0.1f, false));
            }
        }
    for (long slot = 1; slot < 4; ++slot) {
        const s_campaign_leash still = campaign_leash(false, false, false, false, slot);
        const s_campaign_leash moving = campaign_leash(false, false, false, true, slot);
        const s_campaign_leash rally = campaign_leash(true, true, false, false, slot);
        const s_campaign_leash spread = campaign_leash(true, true, true, false, slot);
        assert(moving.start < still.start);     // off with the leader as soon as they go
        assert(rally.start < spread.start);     // with nothing to shoot at, to them; with a shot, spread out
        assert(still.start < spread.start);     // tighter with nobody to fight
        assert(campaign_post_limit(false, false) < still.start);
        assert(campaign_post_limit(true, true) < spread.start);
        assert(campaign_post_limit(true, false) < campaign_leash(true, false, true, true, slot).start);
    }
    // Who to fight. A dropship flying off never comes before someone near who is shooting at the bot.
    const s_campaign_target plain = {20.0f, 0.2f, 0.0f, 0.0f, false, false, false, false, false, false};
    s_campaign_target shooter = plain, dropship = plain;
    shooter.after_me = shooter.firing = true;
    shooter.distance = 30.0f;
    shooter.turn = 0.8f;
    dropship.current = true;
    dropship.leaving = 9.0f;
    dropship.no_use = true;
    assert(campaign_target_score(shooter) < campaign_target_score(dropship));
    // One it gets nowhere with is left for anyone else in view, but still fought when alone.
    s_campaign_target stuck = plain, far = plain;
    stuck.current = stuck.after_me = stuck.firing = stuck.no_use = true;
    far.distance = 32.0f;
    assert(campaign_target_score(far) < campaign_target_score(stuck));
    // The nearer of two alike; no hopping between them; the one the driver looks at.
    s_campaign_target nearer = plain, current = plain, looked_at = plain;
    nearer.distance = 17.0f;
    current.current = true;
    looked_at.driver_looks = 1.0f;
    assert(campaign_target_score(nearer) < campaign_target_score(plain));
    assert(campaign_target_score(current) < campaign_target_score(nearer));
    assert(campaign_target_score(looked_at) < campaign_target_score(nearer));
    return 0;
}
