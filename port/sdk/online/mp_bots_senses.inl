// Who a bot takes to be there. (Part of mp_bots.cpp. tests/bot_senses.cpp compiles it on its own.)
//
// Whoever is in plain view is worked out afresh every tick. What the bot goes by is that, a reaction ago: he is there
// once he was in view that long since, and he is gone once nothing has been seen of him for as long. In between it
// goes on by where he was heading, and shoots at the wall he went behind.

struct s_sense_face {
    long unit;
    long tick;
    unsigned long in_view;  // the last 32 ticks, this one in bit 0
    bool known;
    long since;             // when he last came into view
    long last;              // the last tick he really was in view
    bool fresh;             // nothing had been seen of him for a second before that
    real_point3d pos;       // where he was then, and how he was moving
    real_vector3d vel;
};
enum { _sense_unseen = 0, _sense_seen, _sense_supposed };

static int sense_face(s_sense_face &f, long unit, bool in_view, const real_point3d &pos, const real_vector3d &vel,
    long behind, long now)
{
    if (f.unit != unit || now < f.tick) {
        f = {};
        f.unit = unit;
        f.last = now - 100000;
        f.tick = now - 1;
    }
    const long passed = now - f.tick;
    f.in_view = passed >= 32 ? 0 : f.in_view << passed;
    f.tick = now;
    if (behind < 0) behind = 0;
    if (behind > 30) behind = 30;
    const unsigned long lately = (2UL << behind) - 1;
    if (in_view) {
        if ((f.in_view & lately) == 0) { // (gone for less time than it takes to miss him is not a new sighting)
            f.in_view = 0;
            f.known = false;
            f.since = now;
            f.fresh = now - f.last > 30;
        }
        f.in_view |= 1;
        f.last = now;
        f.pos = pos;
        f.vel = vel;
    }
    f.known = f.known ? (f.in_view & lately) != 0 : (f.in_view >> behind & 1) != 0;
    return !f.known ? _sense_unseen : in_view ? _sense_seen : _sense_supposed;
}

// Where somebody would be after `ticks` more of the way he was going.
static real_point3d sense_supposed_at(const real_point3d &pos, const real_vector3d &vel, long ticks)
{
    float t = (float)ticks / 30.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 0.6f) t = 0.6f;
    real_point3d p = { pos.x + vel.i * t, pos.y + vel.j * t, pos.z + vel.k * t * 0.4f };
    return p;
}
