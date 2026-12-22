// What a bot has taken in, and when (port/sdk/online/mp_bots_senses.inl), and how quick it is (mp_bots_pace.inl).
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
struct real_point3d { float x, y, z; };
struct real_vector3d { float i, j, k; };
#include "../../sdk/online/mp_bots_pace.inl"
#include "../../sdk/online/mp_bots_senses.inl"

static bool near(float a, float b) { float d = a - b; return d < 0.001f && d > -0.001f; }
static float roll() { return (float)(rand() % 10001) / 10000.0f; }

// Every bot keeps inside what people do, has a pace of its own, and drifts about it a little at a time.
static void pace()
{
    float quickest = 1.0f, slowest = 0.0f;
    int below = 0;
    for (int bot = 0; bot < 200; bot++) {
        s_bot_pace p;
        pace_begin(p, ((float)bot + 0.5f) / 200.0f, 100);
        quickest = p.usual < quickest ? p.usual : quickest;
        slowest = p.usual > slowest ? p.usual : slowest;
        const long usual = pace_ticks(p, k_pace_quick_ms, k_pace_slow_ms);
        below += usual <= 11;
        double sum = 0.0;
        long low = 1000, high = 0, last = usual;
        const int steps = 4000;
        for (int i = 0; i < steps; i++) {
            const float was = p.now;
            pace_step(p, roll(), 100 + i * k_pace_beat);
            const long ticks = pace_ticks(p, k_pace_quick_ms, k_pace_slow_ms);
            assert(ticks >= 8 && ticks <= 15);                      // 270 to 500 ms
            const long open = pace_ticks(p, k_pace_open_quick_ms, k_pace_open_slow_ms);
            assert(open >= 15 && open <= 33);                       // 500 to 1100 ms
            assert(fabsf(p.now - was) <= 0.301f && labs(ticks - last) <= 2); // never far from the last
            last = ticks;
            low = ticks < low ? ticks : low;
            high = ticks > high ? ticks : high;
            sum += p.now;
        }
        assert(high - low >= 2);                                    // not a clock either
        assert(fabs(sum / steps - p.usual) < 0.16);                 // and it stays the same person
    }
    assert(quickest < 0.01f && slowest > 0.98f && below > 80 && below < 140);
}

static int look(s_sense_face &f, long unit, bool in_view, long now, long behind = 10)
{
    const real_point3d pos = { (float)now, 0.0f, 0.0f };
    const real_vector3d vel = { 30.0f, 0.0f, 0.0f }; // one unit a tick
    return sense_face(f, unit, in_view, pos, vel, behind, now);
}

static void faces()
{
    s_sense_face f = {};
    for (long now = 50; now < 60; now++)
        assert(look(f, 5, true, now) == _sense_unseen);
    for (long now = 60; now < 70; now++)
        assert(look(f, 5, true, now) == _sense_seen);
    assert(f.fresh && f.since == 50);
    // Round the corner: taken to be still going the way he was, for as long as it takes to see that he has gone.
    for (long now = 70; now < 80; now++) {
        assert(look(f, 5, false, now) == _sense_supposed);
        const float x = sense_supposed_at(f.pos, f.vel, now - f.last).x;
        assert(near(x, 69.0f + (float)(now - 69)) && near(f.pos.x, 69.0f)); // (not where he really is)
    }
    assert(look(f, 5, false, 80) == _sense_unseen);
    // Back within a second: the same man, but he is still not there on the spot.
    for (long now = 85; now < 95; now++)
        assert(look(f, 5, true, now) == _sense_unseen);
    assert(look(f, 5, true, 95) == _sense_seen && !f.fresh && f.since == 85);
    // Behind a post for a moment: never missed, and nothing starts over.
    for (long now = 96; now < 99; now++)
        assert(look(f, 5, false, now) == _sense_supposed);
    for (long now = 99; now < 120; now++)
        assert(look(f, 5, true, now) == _sense_seen && f.since == 85);
    // Down behind a crate for nearly as long as it takes to miss him: still the same sighting.
    for (long now = 120; now < 129; now++)
        assert(look(f, 5, false, now) == _sense_supposed);
    assert(look(f, 5, true, 129) == _sense_seen && f.since == 85);
    // A different body is a different man.
    assert(look(f, 6, true, 130) == _sense_unseen && f.fresh);
}

static void glimpses()
{
    // A glimpse is seen late, for as long as it lasted.
    s_sense_face f = {};
    int seen = 0;
    for (long now = 10; now < 60; now++) {
        const int s = look(f, 5, now < 14, now);
        assert(s == ((now >= 20 && now < 24) ? _sense_supposed : _sense_unseen));
        seen += s != _sense_unseen;
    }
    assert(seen == 4);
    // The bot's pace slips while it is looking at him: it does not lose him over that. (The moment it has got to never
    // goes backwards, mp_bots_moment.inl.)
    s_sense_face g = {};
    for (long now = 100; now < 109; now++)
        look(g, 5, true, now, 9);
    assert(look(g, 5, true, 109, 9) == _sense_seen && look(g, 5, true, 110, 10) == _sense_seen);
    // A long time between looks forgets the old ones, whoever it was still looking at when it went down.
    assert(look(g, 5, true, 200, 10) == _sense_unseen && look(g, 5, true, 209, 10) == _sense_unseen);
    // ...and so does a pace that has slowed since: what went before a gap is not what is in view now.
    s_sense_face k = {};
    look(k, 5, true, 300, 10);
    for (long now = 301; now < 312; now++)
        look(k, 5, false, now, 10);
    assert(look(k, 5, true, 312, 10) == _sense_unseen && look(k, 5, true, 313, 13) == _sense_unseen);
    // With the experiment off a bot takes no time over anything, as before.
    s_sense_face h = {};
    assert(look(h, 5, true, 10, 0) == _sense_seen);
    assert(look(h, 5, false, 11, 0) == _sense_unseen);
    assert(look(h, 5, true, 12, 0) == _sense_seen);
}

int main()
{
    pace();
    faces();
    glimpses();
    puts("Bot senses checks passed");
}
