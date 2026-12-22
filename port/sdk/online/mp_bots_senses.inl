// What a bot knows, and when it knows it. (Part of mp_bots.cpp. tests/bot_senses.cpp compiles it on its own.)
//
// Something happens, and for a third of a second or so nobody it matters to has done anything about it: the eye has
// to take it in, the head has to make something of it, the hand has to answer. The bots had that for turning and
// shooting only (mp_bots_reflex.inl). Everything they decided went by the state of the match on that very tick: feet
// already dodging someone they had not yet reacted to, off to cover on the tick the shield went, onto the head on
// the tick his went, trigger up and off to the next thing on the tick he passed a corner.
//
// So there is one rule, and it is kept here, where things come in, not at each decision: a bot decides by what it had
// taken in, never by what has just happened. Three shapes of it:
//   a state (shield, health)   is read as it was a reaction time ago. The time is drawn again for each new trouble.
//   somebody in view           is there for the bot once it has taken him in, and is not before. When he slips out of
//                              sight it goes on for a moment by where he was heading, and shoots at the wall. The
//                              same when he goes down: the last few shots go into a man already falling.
//   news (an order, a call)    is acted on a reaction time after it came.
// How long each takes is the bot's own, and different every time (mp_bots_reflex.inl).

static const int k_sense_ticks = 32;   // how much of each player's last second is kept
static const long k_sense_behind = 30; // the furthest behind any bot runs
static const long k_sense_again = 30;  // somebody back in view within a second is the same man, not a new one
static const long k_sense_quiet = 45;  // nothing for a second and a half: the next change is a fresh trouble

// One player over the last second.
struct s_sense_past {
    long unit, tick;
    long changed, changed_before; // when his shield or health last moved, and the time before that
    long hit;                     // when it last went down
    float shield[k_sense_ticks], body[k_sense_ticks];
    real_point3d pos[k_sense_ticks];
    real_vector3d vel[k_sense_ticks];
};

static int sense_slot(long now, long behind)
{
    if (behind < 0) behind = 0;
    if (behind > k_sense_behind) behind = k_sense_behind;
    return (int)((now - behind) & (k_sense_ticks - 1));
}

static void sense_note(s_sense_past &p, long unit, float shield, float body, const real_point3d &pos, long now)
{
    const bool fresh = p.unit != unit || now < p.tick || now - p.tick >= k_sense_ticks;
    if (fresh) {
        p.unit = unit;
        p.changed = p.changed_before = p.hit = now - 100000;
    } else if (now == p.tick) {
        return;
    }
    const int was = sense_slot(p.tick, 0);
    real_vector3d vel = { 0.0f, 0.0f, 0.0f };
    if (!fresh) {
        const float rate = 30.0f / (float)(now - p.tick);
        vel.i = (pos.x - p.pos[was].x) * rate;
        vel.j = (pos.y - p.pos[was].y) * rate;
        vel.k = (pos.z - p.pos[was].z) * rate;
        // (A teleporter is not a speed.)
        if (vel.i * vel.i + vel.j * vel.j + vel.k * vel.k > 40.0f * 40.0f)
            vel.i = vel.j = vel.k = 0.0f;
        const float shift = (shield + body) - (p.shield[was] + p.body[was]);
        if (shift > 0.004f || shift < -0.004f) {
            p.changed_before = p.changed;
            p.changed = now;
            if (shift < 0.0f)
                p.hit = now;
        }
    }
    for (long t = fresh ? now - k_sense_ticks + 1 : p.tick + 1; t <= now; t++) {
        const int i = sense_slot(t, 0);
        p.shield[i] = shield;
        p.body[i] = body;
        p.pos[i] = pos;
        p.vel[i] = vel;
    }
    p.tick = now;
}

static bool sense_fresh_trouble(const s_sense_past &p, long now)
{
    return p.changed == now && p.changed - p.changed_before > k_sense_quiet;
}

// How long his shield has been as low as this (for the log: how old the news is that a bot acts on).
static long sense_age(const s_sense_past &p, float shield, long now)
{
    long age = now - p.tick; // (down: nothing noted since)
    if (age < 0) age = 0;
    while (age < k_sense_behind && p.shield[sense_slot(now, age + 1)] <= shield + 0.01f)
        age++;
    return age;
}

// Somebody else, as one bot sees him.
struct s_sense_face {
    long unit;
    long since;         // the tick he came into view (0: he is not in view)
    long react;         // how long this time takes the bot
    long last;          // the last tick he really was in view
    long gone;          // how long the bot takes to see that he has gone
    bool known;         // taken in
    real_point3d pos;   // where he was when last in view, and how he was moving
    real_vector3d vel;
};
enum { _sense_unseen = 0, _sense_seen, _sense_supposed };
enum { _sense_new = 0, _sense_expected, _sense_gone };

// `react(what)` draws a reaction time in ticks, and is asked only when one is needed.
template <class t_react>
static int sense_face(s_sense_face &f, long unit, bool in_view, const real_point3d &pos, const real_vector3d &vel,
    bool expected, long now, t_react react)
{
    if (now < 1)
        now = 1;
    if (f.unit != unit || now < f.last) {
        f = {};
        f.unit = unit;
    }
    if (in_view) {
        if (f.since == 0) {
            const bool again = f.last > 0 && now - f.last <= k_sense_again;
            f.since = now;
            f.known = false;
            f.react = react(again || expected ? _sense_expected : _sense_new);
        }
        f.last = now;
        f.gone = -1;
        f.pos = pos;
        f.vel = vel;
        if (now - f.since >= f.react)
            f.known = true;
        return f.known ? _sense_seen : _sense_unseen;
    }
    if (f.since == 0)
        return _sense_unseen;
    if (f.known) {
        if (f.gone < 0)
            f.gone = react(_sense_gone);
        if (now - f.last < f.gone)
            return _sense_supposed;
    } else if (now - f.last <= 3) {
        return _sense_unseen; // (a railing in the way for a moment does not start it over)
    }
    f.since = 0;
    f.known = false;
    return _sense_unseen;
}

// He has gone down, or gone altogether: does the bot still take him to be there?
static bool sense_still(const s_sense_face &f, long now)
{
    return f.known && f.since != 0 && now >= f.last && now - f.last <= k_sense_behind;
}

// Where he would be by now had he kept on the way he was going.
static real_point3d sense_supposed_at(const s_sense_face &f, long now)
{
    float t = (float)(now - f.last) / 30.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 0.6f) t = 0.6f;
    real_point3d p = { f.pos.x + f.vel.i * t, f.pos.y + f.vel.j * t, f.pos.z + f.vel.k * t * 0.4f };
    return p;
}
