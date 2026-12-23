// ---- Somewhere to fight from (included by mp_bots.cpp) ----
//
// A good player seldom fights in the open. As the shooting starts he has already moved to the corner, the crate or
// the low wall a few steps away, somewhere he can shoot from and be out of sight of with one step. When it goes badly
// the way out is one step long, and he takes it with shield left. The bots looked for cover only once they were
// losing, from wherever they happened to be standing, and mostly died on the way.
//
// So as a fight starts the bot looks over the floor round it for a pair of spots: one with a clear shot at the
// enemy, and one a step away (or the same one, crouched, behind something low) that he cannot see. Then it
//   goes to the first and fights round it,
//   steps to the second to load an empty gun, or when it is time to break off (mp_bots_cover.inl decides when),
//   and comes back to the first, watching where he was.
//
// It goes by the ground alone, worked out there and then: nothing here knows one map from another. What it knows of
// the other enemies is what is in its picture of the match. When there is nothing like that near, it fights as before.

struct s_bot_stand {
    long unit;             // the life it was chosen in
    long enemy;            // who it was chosen against (absolute player index)
    real_point3d fire;     // where it can shoot him from
    real_point3d hide;     // where he cannot see it
    real_point3d enemy_at; // where he was when that was last looked at
    long since, reached_tick;
    long check_tick, think_tick, seen_tick;
    long watch_tick;       // out of sight: since when it has been back watching for him (0: it is not)
    bool set, reached;
    bool duck;             // hiding is crouching where it stands
};
static s_bot_stand g_bot_stand[16];

struct s_stand_view {
    int self;
    long unit, enemy_unit, now;
    real_point3d pos, enemy;
    float ideal, reach;            // the weapon: the distance it is best at, and the furthest it is any use
    float bold, patient;
    const real_point3d *leash;     // a spot to stay round, or null
    float leash_radius;
    const real_point3d *others;    // where other enemies are thought to be
    int other_count;
    const real_point3d *taken;     // where teammates are, or are going to stand
    int taken_count;
    const float *place_threat;     // by place, or null
};

enum { _stand_gone = 1, _stand_seen = 2, _stand_blind = 3, _stand_late = 4, _stand_left = 5, _stand_stale = 6 };

static const float k_stand_eye = 0.60f, k_stand_low = 0.34f; // a head standing, and crouched

static bool stand_sees(const real_point3d &from, float from_up, const real_point3d &to, float to_up, long a, long b)
{
    const real_point3d p = { from.x, from.y, from.z + from_up }, q = { to.x, to.y, to.z + to_up };
    return bot_has_los(p, q, a, b);
}

// Can he see anything of the bot at this spot, standing or crouched?
static bool stand_hidden(const s_stand_view &v, const real_point3d &enemy, const real_point3d &at, bool crouched)
{
    return !stand_sees(enemy, k_stand_eye, at, k_stand_low, v.enemy_unit, v.unit) &&
        (crouched || !stand_sees(enemy, k_stand_eye, at, k_stand_eye, v.enemy_unit, v.unit));
}

// A few steps in a straight line on ground that is there, with room for a body.
static bool stand_walkable(const real_point3d &a, const real_point3d &b, long unit)
{
    const real_point3d chest = { a.x, a.y, a.z + 0.50f };
    const real_vector3d way = { b.x - a.x, b.y - a.y, b.z - a.z };
    if (way.i * way.i + way.j * way.j < 0.04f)
        return true;
    if (bot_ray_solid(chest, way, unit, 0))
        return false;
    return bot_ground_between(a, b, unit, 0.70f);
}

// The furthest from him worth making a stand at with this weapon.
static float stand_far(float ideal, float reach)
{
    float far = ideal * 1.6f > ideal + 2.5f ? ideal * 1.6f : ideal + 2.5f;
    return far > reach * 0.95f ? reach * 0.95f : far;
}

static bool stand_find(const s_stand_view &v, s_bot_stand *out, float *out_score)
{
    enum { half = 5, side = half * 2 + 1 };
    static const float k_gap = 0.90f, k_round = 4.6f;
    enum { none = 0, open = 1, low = 2, hidden = 3 };
    real_point3d spot[side * side];
    unsigned char kind[side * side];
    memset(kind, 0, sizeof(kind));

    float dx = v.enemy.x - v.pos.x, dy = v.enemy.y - v.pos.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 1.0f)
        return false;
    dx /= dist;
    dy /= dist;
    const float far = stand_far(v.ideal, v.reach);
    const float near_limit = v.ideal * 0.6f > 2.8f ? v.ideal * 0.6f : 2.8f;
    const float walk = (g_phys.walk_k > 0.3f) ? g_phys.walk_k : k_bot_steep;

    // The floor round the bot, on a grid laid along the line to him: a column of it is a step across his view.
    for (int j = 0; j < side; j++) {
        for (int i = 0; i < side; i++) {
            const float along = (float)(i - half) * k_gap, across = (float)(j - half) * k_gap;
            if (along * along + across * across > k_round * k_round)
                continue;
            const int n = j * side + i;
            real_point3d p = { v.pos.x + dx * along - dy * across, v.pos.y + dy * along + dx * across, v.pos.z };
            if (i == half && j == half) {
                spot[n] = v.pos;
            } else {
                if (g_surf.ready && surf_find_support(p, 0.05f, 1.2f, 1.2f) < 0)
                    continue;
                const real_point3d top = { p.x, p.y, p.z + 1.05f };
                const real_vector3d down = { 0.0f, 0.0f, -2.30f };
                float t = 1.0f, level = 1.0f;
                if (!bot_ray_solid(top, down, v.unit, &t, &level) || level < walk)
                    continue;
                p.z = top.z - 2.30f * t;
                if (bot_out_of_bounds(p))
                    continue;
                spot[n] = p;
            }
            if (stand_sees(v.enemy, k_stand_eye, spot[n], k_stand_eye, v.enemy_unit, v.unit))
                kind[n] = stand_sees(v.enemy, k_stand_eye, spot[n], k_stand_low, v.enemy_unit, v.unit) ? open : low;
            else if (!stand_sees(v.enemy, k_stand_eye, spot[n], k_stand_low, v.enemy_unit, v.unit))
                kind[n] = hidden;
        }
    }

    // Where he will be looking from in a moment: a stride to either side, where there is room for one.
    real_point3d beside[2];
    int beside_count = 0;
    for (int s = -1; s <= 1; s += 2) {
        const real_point3d q = { v.enemy.x - dy * 1.6f * (float)s, v.enemy.y + dx * 1.6f * (float)s, v.enemy.z };
        if (stand_sees(v.enemy, k_stand_eye, q, k_stand_eye, v.enemy_unit, NONE))
            beside[beside_count++] = q;
    }

    float best = 3.4f + 0.7f * v.patient - 0.7f * v.bold;
    bool found = false;
    int tests = 0;
    for (int j = 0; j < side; j++) {
        for (int i = 0; i < side; i++) {
            const int n = j * side + i;
            if (kind[n] != open && kind[n] != low)
                continue;
            const real_point3d &fire = spot[n];
            const float d = vec_dist_2d(fire, v.enemy);
            if (d < near_limit || d > far)
                continue;
            if (v.leash && vec_dist_2d(fire, *v.leash) > v.leash_radius)
                continue;
            // (Getting there is time spent in the open; walking up to him to do it is worse.)
            const float forward = dist - d;
            float base = vec_dist_2d(v.pos, fire) * 0.45f + (forward > 0.0f ? forward * 0.15f : 0.0f);
            const float off = fabsf(d - v.ideal) - 1.5f;
            if (off > 0.0f)
                base += off * 0.35f;
            base -= clampf(fire.z - v.enemy.z, -1.5f, 1.5f) * 0.80f;
            if (base >= best)
                continue;
            for (int k = 0; k < v.taken_count; k++) {
                const float to = vec_dist_2d(fire, v.taken[k]);
                if (to < 1.8f && fabsf(fire.z - v.taken[k].z) < 1.5f)
                    base += 2.5f * (1.0f - to / 1.8f) + 0.5f;
            }
            for (int k = 0; k < g_hazard_count; k++) {
                if (vec_dist_2d(fire, g_hazards[k].pos) < g_hazards[k].radius && fabsf(fire.z - g_hazards[k].pos.z) < 1.6f)
                    base += 10.0f;
            }
            if (v.place_threat && g_places.ready) {
                const int place = bot_surface_place(fire);
                if (place >= 0 && place < g_places.count) {
                    const float seen = v.place_threat[place];
                    base += 0.5f * (seen > 2.0f ? 2.0f : seen);
                }
            }
            for (int k = 0; k < v.other_count && base < best; k++) {
                if (stand_sees(v.others[k], k_stand_eye, fire, k_stand_eye, NONE, v.unit))
                    base += 1.0f;
            }
            if (base >= best)
                continue;
            for (int m = (kind[n] == low ? -1 : 0); m < 8; m++) {
                static const signed char k_step[8][2] =
                    { { 0, 1 }, { 0, -1 }, { -1, 1 }, { -1, -1 }, { -1, 0 }, { 1, 1 }, { 1, -1 }, { 1, 0 } };
                const bool duck = (m < 0);
                int h = n;
                if (!duck) {
                    const int a = i + k_step[m][0], b = j + k_step[m][1];
                    if (a < 0 || b < 0 || a >= side || b >= side)
                        continue;
                    h = b * side + a;
                    if (kind[h] != hidden || fabsf(spot[h].z - fire.z) > 0.70f)
                        continue;
                }
                // (Crouched behind a wall is out of sight and also blind: a corner is better.)
                float score = base + (duck ? 0.70f : vec_dist_2d(fire, spot[h]) * 0.25f);
                if (score >= best)
                    continue;
                const float up = duck ? k_stand_low : k_stand_eye;
                for (int k = 0; k < beside_count; k++) {
                    if (stand_sees(beside[k], k_stand_eye, spot[h], up, v.enemy_unit, v.unit))
                        score += 0.8f;
                }
                for (int k = 0; k < v.other_count && score < best; k++) {
                    if (stand_sees(v.others[k], k_stand_eye, spot[h], up, NONE, v.unit))
                        score += 1.8f;
                }
                if (score >= best || ++tests > 40)
                    continue;
                if (!stand_sees(fire, k_stand_eye, v.enemy, 0.44f, v.unit, v.enemy_unit) ||
                    (!duck && !stand_walkable(fire, spot[h], v.unit)))
                    continue;
                // Straight to it, or out from behind what it will hide behind.
                if (!stand_walkable(v.pos, fire, v.unit) && (duck || !stand_walkable(v.pos, spot[h], v.unit)))
                    continue;
                best = score;
                out->fire = fire;
                out->hide = spot[h];
                out->duck = duck;
                found = true;
            }
        }
    }
    if (found)
        *out_score = best;
    return found;
}

static void stand_drop(s_bot_stand &s, int self, long now, int why, long rest)
{
    if (s.set)
        tele_event(now, self, "standoff", why, now - s.since);
    s.set = s.reached = false;
    s.think_tick = now + rest;
}

// Once a tick. `wanted`: the bot is in a fight of the kind this is for. `in_view`: he is in sight now.
static void stand_update(s_bot_stand &s, const s_stand_view &v, long enemy_abs, bool wanted, bool in_view)
{
    if (s.unit != v.unit) {
        memset(&s, 0, sizeof(s));
        s.unit = v.unit;
        s.enemy = NONE;
    }
    if (s.set) {
        const float to_fire = vec_dist_2d(v.pos, s.fire), to_hide = vec_dist_2d(v.pos, s.hide);
        if (in_view) {
            s.seen_tick = v.now;
            if (v.now >= s.check_tick || enemy_abs != s.enemy) {
                s.check_tick = v.now + 6;
                s.enemy = enemy_abs;
                s.enemy_at = v.enemy;
                // He moves, and what was cover stops being cover: then it is somewhere else, or nowhere.
                if (!stand_hidden(v, v.enemy, s.hide, s.duck))
                    stand_drop(s, v.self, v.now, _stand_seen, 12);
                else if (!stand_sees(s.fire, k_stand_eye, v.enemy, 0.44f, v.unit, v.enemy_unit))
                    stand_drop(s, v.self, v.now, _stand_blind, 12);
            }
        }
        if (s.set && !s.reached && to_fire < 0.7f && fabsf(v.pos.z - s.fire.z) < 0.8f) {
            s.reached = true;
            s.reached_tick = v.now;
            tele_event(v.now, v.self, "standat", v.now - s.since, (long)(vec_dist_2d(v.pos, v.enemy) * 100.0f));
        }
        if (s.set) {
            if (v.now - s.seen_tick > 330)
                stand_drop(s, v.self, v.now, _stand_gone, 0);
            else if (!s.reached && v.now - s.since > 90)
                stand_drop(s, v.self, v.now, _stand_late, 90);
            else if (s.reached && to_fire > 4.0f && to_hide > 4.0f)
                stand_drop(s, v.self, v.now, _stand_left, 30);
            // (Two people behind two corners can go on for ever. After ten seconds or so of it, something else.)
            else if (s.reached && (float)(v.now - s.reached_tick) > 330.0f + 150.0f * v.patient)
                stand_drop(s, v.self, v.now, _stand_stale, 240);
        }
    }
    if (s.set || !wanted || !in_view || v.now < s.think_tick)
        return;
    s.think_tick = v.now + 24 + (long)(bot_rand() % 16u);
    float score = 0.0f;
    if (!stand_find(v, &s, &score))
        return;
    s.set = true;
    s.reached = false;
    s.enemy = enemy_abs;
    s.enemy_at = v.enemy;
    s.since = s.seen_tick = v.now;
    s.check_tick = v.now + 6;
    tele_event(v.now, v.self, "stand", (long)(vec_dist_2d(v.pos, s.fire) * 100.0f), (long)(score * 100.0f) * 10 + (s.duck ? 1 : 0));
}

// The way out, when it is a step or two off and still out of his sight.
static bool stand_way_out(const s_bot_stand &s, const s_stand_view &v, const real_point3d &threat, real_point3d *out, bool *crouch)
{
    if (!s.set || vec_dist_2d(v.pos, s.hide) > 3.2f || fabsf(v.pos.z - s.hide.z) > 1.2f ||
        !stand_hidden(v, threat, s.hide, s.duck) || !stand_walkable(v.pos, s.hide, v.unit))
        return false;
    *out = s.hide;
    *crouch = s.duck;
    return true;
}
