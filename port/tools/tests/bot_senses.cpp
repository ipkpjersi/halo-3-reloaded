#include <cassert>
#include <cstdio>
struct real_point3d { float x, y, z; };
struct real_vector3d { float i, j, k; };
#include "../../sdk/online/mp_bots_senses.inl"

static bool near(float a, float b) { float d = a - b; return d < 0.001f && d > -0.001f; }

// A shield that goes is known about a reaction time later, all of it in order, and not before.
static void own_shield()
{
    s_sense_past p = {};
    const real_point3d here = { 1, 2, 3 };
    for (long now = 1; now <= 200; now++) {
        const float shield = now < 100 ? 1.0f : now < 103 ? 0.6f : 0.0f;
        sense_note(p, 7, shield, 1.0f, here, now);
        sense_note(p, 7, 0.123f, 0.0f, here, now); // (a second reading on one tick changes nothing)
        assert(sense_fresh_trouble(p, now) == (now == 100));
        for (long behind = 0; behind <= 30; behind++) {
            const long then = now - behind;
            const float was = then < 100 ? 1.0f : then < 103 ? 0.6f : 0.0f;
            assert(near(p.shield[sense_slot(now, behind)], was));
        }
    }
    assert(p.hit == 103 && p.changed == 103 && p.changed_before == 100);
    assert(sense_age(p, 0.0f, 200) == k_sense_behind);
    // (Never further back than is kept.)
    assert(sense_slot(200, 500) == sense_slot(200, k_sense_behind) && sense_slot(200, -5) == sense_slot(200, 0));
    // A new life starts whole: nothing of the last one is left in it.
    sense_note(p, 8, 1.0f, 1.0f, here, 201);
    for (long behind = 0; behind <= 30; behind++)
        assert(near(p.shield[sense_slot(201, behind)], 1.0f));
    assert(!sense_fresh_trouble(p, 201));
    // Ticks nobody looked are filled in; a match starting over does not read the old one.
    sense_note(p, 8, 0.5f, 1.0f, here, 205);
    assert(near(p.shield[sense_slot(205, 2)], 0.5f) && near(p.shield[sense_slot(205, 4)], 1.0f));
    sense_note(p, 8, 0.9f, 1.0f, here, 3);
    assert(p.tick == 3 && near(p.shield[sense_slot(3, 20)], 0.9f));
}

static void moving()
{
    s_sense_past p = {};
    for (long now = 1; now <= 40; now++) {
        const real_point3d at = { 0.1f * (float)now, now < 40 ? 0.0f : 90.0f, 0 };
        sense_note(p, 1, 1, 1, at, now);
        if (now > 1 && now < 40)
            assert(near(p.vel[sense_slot(now, 0)].i, 3.0f));
    }
    assert(near(p.vel[sense_slot(40, 0)].i, 0.0f)); // (a teleporter)
}

struct s_ask { int news, expected, gone; };
static int look(s_sense_face &f, long unit, bool in_view, long now, s_ask &asked, bool expected = false, long ticks = 10)
{
    const real_point3d at = { (float)now, 0, 0 };
    const real_vector3d vel = { 30, 0, 0 };
    return sense_face(f, unit, in_view, at, vel, expected, now, [&](int what) -> long {
        (what == _sense_new ? asked.news : what == _sense_expected ? asked.expected : asked.gone)++;
        return what == _sense_expected ? ticks / 2 : ticks;
    });
}

static void faces()
{
    s_sense_face f = {};
    s_ask asked = {};
    for (long now = 50; now < 60; now++)
        assert(look(f, 5, true, now, asked) == _sense_unseen);
    for (long now = 60; now < 70; now++)
        assert(look(f, 5, true, now, asked) == _sense_seen);
    assert(asked.news == 1 && asked.gone == 0);
    // Round the corner: taken to be still going the way he was, for as long as it takes to see that he has gone.
    for (long now = 70; now < 79; now++) {
        assert(look(f, 5, false, now, asked) == _sense_supposed);
        const float x = sense_supposed_at(f, now).x;
        assert(near(x, 69.0f + (float)(now - 69)) && near(f.pos.x, 69.0f)); // (not where he really is)
    }
    assert(look(f, 5, false, 79, asked) == _sense_unseen);
    assert(asked.gone == 1);
    // Back within a second: the same man, taken in quicker, but not on the spot.
    for (long now = 85; now < 90; now++)
        assert(look(f, 5, true, now, asked) == _sense_unseen);
    assert(look(f, 5, true, 90, asked) == _sense_seen && asked.expected == 1 && asked.news == 1);
    // Behind a post for a moment: never missed, and nothing starts over.
    for (long now = 91; now < 96; now++)
        assert(look(f, 5, false, now, asked) == _sense_supposed);
    assert(look(f, 5, true, 96, asked) == _sense_seen && asked.news == 1 && asked.expected == 1);
    // Shot dead in plain sight: still there until the bot has seen him go down, and not for good.
    s_sense_face d = f;
    for (long now = 97; now < 106; now++)
        assert(sense_still(d, now) && look(d, 5, false, now, asked) == _sense_supposed);
    assert(look(d, 5, false, 106, asked) == _sense_unseen && !sense_still(d, 107));
    // (Somebody it had not taken in yet is not missed either.)
    s_sense_face n = {};
    look(n, 5, true, 10, asked);
    assert(!sense_still(n, 11));
    asked.news--;
    // A different body is a different man.
    assert(look(f, 6, true, 97, asked) == _sense_unseen && asked.news == 2);
}

static void glimpses()
{
    // A glimpse shorter than it takes is not a sighting.
    s_sense_face f = {};
    s_ask asked = {};
    for (long now = 10; now < 15; now++)
        assert(look(f, 5, true, now, asked) == _sense_unseen);
    for (long now = 15; now < 60; now++)
        assert(look(f, 5, false, now, asked) == _sense_unseen);
    assert(asked.gone == 0);
    // A railing in the way for a tick or two while he is being taken in does not start it over.
    for (long now = 100; now < 110; now++)
        assert(look(f, 5, now != 104 && now != 105, now, asked) == _sense_unseen);
    assert(look(f, 5, true, 110, asked) == _sense_seen && asked.news == 2);
    // Warned of him: half the time.
    s_sense_face g = {};
    for (long now = 10; now < 15; now++)
        assert(look(g, 5, true, now, asked, true) == _sense_unseen);
    assert(look(g, 5, true, 15, asked, true) == _sense_seen);
    // With the experiment off a bot takes no time over anything, as before.
    s_sense_face h = {};
    assert(look(h, 5, true, 10, asked, false, 0) == _sense_seen);
    assert(look(h, 5, false, 11, asked, false, 0) == _sense_unseen);
    assert(look(h, 5, true, 12, asked, false, 0) == _sense_seen);
}

int main()
{
    own_shield();
    moving();
    faces();
    glimpses();
    puts("Bot senses checks passed");
}
