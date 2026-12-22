// The bots' senses in the match (mp_bots_senses.inl has the rule). Part of mp_bots.cpp.

struct s_sense_self {
    long unit;
    long behind;        // how far behind its own shield and health it is just now, in ticks
    long news, told;    // it acts on the latest news then; the news came then (0: none waiting)
    s_bot_prompt vehicle, gone; // a vehicle bearing down on it; what it was going for is no longer there
    long dot_due;       // a new dot on the tracker, taken in by then (0: none)
};
static s_sense_past g_sense_past[16];
static s_sense_face g_sense_faces[16][16]; // [bot][player]
static s_sense_self g_sense_self[16];
static long g_sense_open[16][16]; // (simulation log: see sense_opening)

// How long this one takes, in ticks. (None at all with the experiment off for this bot: `--ab 4194304`.)
static long sense_react(int abs, int kind, long now)
{
    return bot_reflex_on(abs) ? bot_react_draw(abs, g_brains[abs & 15].skill_tier, kind, now) : 0;
}

// Simulation log: how long after a thing happened a bot did something about it, whether or not it waits (`reflex.py`).
enum { _late_target = 0, _late_cover, _late_finish, _late_lost, _late_help, _late_order, _late_zoom, _late_shot };
static void sense_late(int abs, int what, long ticks, long now)
{
    if (ticks >= 0 && ticks <= 90)
        tele_event(now, abs, "late", what, ticks);
}

static void senses_tick(long now, bool restarted)
{
    if (restarted) {
        memset(g_sense_past, 0, sizeof(g_sense_past));
        memset(g_sense_faces, 0, sizeof(g_sense_faces));
        memset(g_sense_self, 0, sizeof(g_sense_self));
        memset(g_sense_open, 0, sizeof(g_sense_open));
    }
    for (int p = 0; p < 16; p++) {
        const s_obj_player &o = g_obj_players[p];
        if (!o.present || !o.alive)
            continue;
        const unit_datum *u = (const unit_datum *)object_try_and_get_unsafe_and_verify_type(o.unit, _object_mask_unit);
        if (!u)
            continue;
        s_sense_past &past = g_sense_past[p];
        sense_note(past, o.unit, u->object.shield_vitality, u->object.body_vitality, o.pos, now);
        s_sense_self &self = g_sense_self[p];
        if (!o.bot)
            continue;
        if (self.unit != o.unit) {
            self = {};
            self.unit = o.unit;
            self.behind = sense_react(p, _bot_react_hurt, now);
        } else if (sense_fresh_trouble(past, now)) {
            self.behind = sense_react(p, _bot_react_hurt, now);
        }
    }
}

// Its own shield and health, as it knows them.
static void sense_own(int abs, long now, float *shield, float *body)
{
    const s_sense_past &past = g_sense_past[abs & 15];
    if (!bot_reflex_on(abs) || past.unit != g_sense_self[abs & 15].unit || past.tick != now)
        return;
    const int i = sense_slot(now, g_sense_self[abs & 15].behind);
    *shield = past.shield[i];
    *body = past.body[i];
}

// Somebody else's shield, as this bot has seen it.
static float sense_shield(int abs, int other, float live, long now)
{
    const s_sense_past &past = g_sense_past[other & 15];
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    if (!bot_reflex_on(abs) || past.unit != face.unit)
        return live;
    // (Down, and so not kept up with any more: as it was that long ago, and in the end as it last was.)
    return past.shield[sense_slot(past.tick, (face.react > 5 ? face.react : 5) - (now - past.tick))];
}

// Simulation log: from somebody new coming into view, near enough and in front of the bot, to its first shot at him.
// (Real players are measured the same way, from their recordings.)
static void sense_opening(int abs, int other, const real_point3d &at, long now)
{
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    if (!bot_tele_on() || face.since != 0)
        return;
    const real_point3d &from = g_obj_players[abs & 15].pos;
    const float turn = fabsf(angle_diff(g_brains[abs & 15].yaw, atan2f(at.y - from.y, at.x - from.x)));
    g_sense_open[abs & 15][other & 15] =
        (now - face.last > k_sense_again && turn < 0.52f && vec_dist(from, at) < 18.0f) ? now : 0;
}
static void sense_shot(int abs, int other, long now)
{
    long &open = g_sense_open[abs & 15][other & 15];
    if (open > 0)
        sense_late(abs, _late_shot, now - open, now);
    open = 0;
}

// Down, but not yet for this bot: the body it is still shooting at (NONE: nobody it had in its sights).
static long sense_fallen(int abs, int other, long now)
{
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    return bot_reflex_on(abs) && sense_still(face, now) ? face.unit : NONE;
}

// Is he there for this bot? `at` becomes where it takes him to be.
static int sense_see(int abs, int other, long unit, bool in_view, bool expected, long now, real_point3d *at)
{
    const s_sense_past &past = g_sense_past[other & 15];
    real_vector3d vel = { 0.0f, 0.0f, 0.0f };
    if (past.unit == unit && past.tick == now)
        vel = past.vel[sense_slot(now, 0)];
    if (in_view)
        sense_opening(abs, other, *at, now);
    s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    const int seen = sense_face(face, unit, in_view, *at, vel, expected, now, [&](int what) {
        return sense_react(abs, what == _sense_new ? _bot_react_sight : what == _sense_gone ? _bot_react_gone
            : _bot_react_again, now);
    });
    if (seen == _sense_supposed)
        *at = sense_supposed_at(face, now);
    return seen;
}

// Out of sight, and the bot has not yet seen that he has gone: where it takes him to be, and how it thinks he moves.
static bool sense_supposed(int abs, int other, long now, real_point3d *pos, real_vector3d *vel)
{
    const s_sense_face &face = g_sense_faces[abs & 15][other & 15];
    if (!face.known || face.last >= now)
        return false;
    *pos = sense_supposed_at(face, now);
    if (vel)
        *vel = face.vel;
    return true;
}

// Something to think again about: a new job, a flag gone, a word from a teammate. More of it before the first has sunk
// in does not start the wait over.
static void sense_news(int abs, long now)
{
    s_sense_self &self = g_sense_self[abs & 15];
    s_bot_brain &brain = g_brains[abs & 15];
    if (!bot_reflex_on(abs)) {
        self.told = now;
        brain.task_tick = 0;
        return;
    }
    if (self.told != 0 && self.news > now && self.news <= now + 90) {
        brain.task_tick = self.news;
        return;
    }
    self.told = now;
    self.news = now + sense_react(abs, _bot_react_news, now);
    brain.task_tick = self.news;
}

// What it was going for is not there any more: true once the bot has taken that in.
static bool sense_gone(int abs, bool gone, long now)
{
    return bot_prompt_ready(abs, g_brains[abs & 15].skill_tier, g_sense_self[abs & 15].gone, gone ? 1 : NONE,
        _bot_react_gone, now) && gone;
}
