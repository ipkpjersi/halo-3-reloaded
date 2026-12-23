// The bots' senses in the match: what a bot asks of the game itself, on the spot, and not of the tables that come to it
// late by themselves (mp_bots_moment.inl). Part of mp_bots.cpp.

static const int k_moments = 32; // ticks of the match kept
struct s_bot_view {
    long tick;          // the moment the bot has got to
    long behind;        // how many ticks ago that was
};
static s_bot_view g_view[16];

struct s_sense_self {
    long unit;
    long news;          // it thinks again then: something has come up (0: nothing has)
    s_bot_prompt vehicle, gone; // a vehicle bearing down on it; what it was going for is no longer there
    long told;          // (simulation log: when it did)
    long dot_due;       // a new dot on the tracker, taken in by then (0: none)
};
static s_sense_face g_sense_faces[16][16]; // [bot][player]
static s_sense_self g_sense_self[16];
static long g_sense_open[16][16]; // (simulation log: see sense_opening)

// Simulation log: how long after a thing happened a bot did something about it, whether or not it waits (`reflex.py`).
enum { _late_target = 0, _late_cover, _late_finish, _late_lost, _late_help, _late_order, _late_zoom, _late_shot };
static void sense_late(int abs, int what, long ticks, long now)
{
    if (ticks >= 0 && ticks <= 90)
        tele_event(now, abs, "late", what, ticks);
}

// How long this one takes, in ticks. (None at all with the experiment off for this bot.)
static long sense_react(int abs, int kind, long now)
{
    return bot_react_ticks(abs, g_brains[abs & 15].skill_tier, kind, 0, now);
}

static void senses_tick(long now, bool restarted)
{
    if (restarted) {
        memset(g_sense_faces, 0, sizeof(g_sense_faces));
        memset(g_sense_self, 0, sizeof(g_sense_self));
        memset(g_sense_open, 0, sizeof(g_sense_open));
    }
    bot_pace_step(now);
    for (int p = 0; p < 16; p++) {
        s_sense_self &self = g_sense_self[p];
        if (self.unit != g_obj_players[p].unit) {
            self = {};
            self.unit = g_obj_players[p].unit;
        }
    }
}

// Simulation log: from somebody new coming into view, near enough and in front of the bot, to its first shot at him.
// (Real players are measured the same way, from their recordings.)
static void sense_opening(int abs, int other, const real_point3d &at, long now)
{
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    if (!bot_tele_on() || face.since != now)
        return;
    const real_point3d &from = g_obj_players[abs & 15].pos;
    const float turn = fabsf(angle_diff(g_brains[abs & 15].yaw, atan2f(at.y - from.y, at.x - from.x)));
    g_sense_open[abs & 15][other & 15] = (face.fresh && turn < 0.52f && vec_dist(from, at) < 18.0f) ? now : 0;
}
static void sense_shot(int abs, int other, long now)
{
    long &open = g_sense_open[abs & 15][other & 15];
    if (open > 0)
        sense_late(abs, _late_shot, now - open, now);
    open = 0;
}

// Is he there for this bot? `at` becomes where it takes him to be.
static int sense_see(int abs, int other, long unit, bool in_view, long now, real_point3d *at)
{
    s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    const int seen = sense_face(face, unit, in_view, *at, g_obj_players[other & 15].vel, g_view[abs & 15].behind, now);
    if (in_view)
        sense_opening(abs, other, *at, now);
    if (seen == _sense_supposed)
        *at = sense_supposed_at(face.pos, face.vel, now - face.last);
    return seen;
}

// Out of sight, and the bot has not yet seen that he has gone: where it takes him to be, and how it thinks he moves.
static bool sense_supposed(int abs, int other, long now, real_point3d *pos, real_vector3d *vel)
{
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    if (!face.known || face.last >= now)
        return false;
    *pos = sense_supposed_at(face.pos, face.vel, now - face.last);
    if (vel)
        *vel = face.vel;
    return true;
}

// Something to think again about: a new job, a flag gone, a word from a teammate. It does once that has got to it, and
// more of it before the first has sunk in does not start the wait over.
static void sense_news(int abs, long now)
{
    s_sense_self &self = g_sense_self[abs & 15];
    s_bot_brain &brain = g_brains[abs & 15];
    if (self.told == 0)
        self.told = now;
    if (!bot_reflex_on(abs)) {
        brain.task_tick = 0;
        return;
    }
    if (self.news <= now || self.news > now + 90)
        self.news = now + sense_react(abs, _bot_react_news, now) + 2; // (its pace may slip a tick meanwhile)
    brain.task_tick = self.news;
}

// What it was going for is not there any more: true once the bot has taken that in.
static bool sense_gone(int abs, bool gone, long now)
{
    return bot_prompt_ready(abs, g_brains[abs & 15].skill_tier, g_sense_self[abs & 15].gone, gone ? 1 : NONE, _bot_react_gone, now) && gone;
}
