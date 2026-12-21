// port/sdk/online/campaign_bots_route.inl: how a bot gets somewhere (included by campaign_bots.cpp).
//
// A bot walks the way the Covenant do, over the level's own AI map, with every step the AI takes to turn that map into
// a path (path_state_build_path): the search across the map's sectors, the smoothing that cuts a corner a body's width
// clear of it, and the way round the crates, vehicles and people standing on it now.
// A person is not on that map all the time, though, so the bots also need:
//   - a place on the map to start from when they stand off it (on a rock, a crate, a ledge), and one near the goal;
//   - the way the squad's leader really went (the trail), for the jumps and drops the AI's map has no link for;
//   - never a straight line through whatever is in between: only a short step they can see is clear, with a floor.

// ---------------------------------------------------------------------------------------------------------------------
// Looking at the ground

// Whether a step of `distance` that way is clear at chest height and has a floor to land on.
static bool bot_step_safe(long my_unit, const real_point3d &from, float yaw, float distance)
{
    real_point3d chest = { from.x, from.y, from.z + 0.55f };
    real_point3d probe = { chest.x + cosf(yaw) * distance, chest.y + sinf(yaw) * distance, chest.z };
    real_point3d below = { probe.x, probe.y, probe.z - 3.0f };
    return bot_clear_line(chest, probe, my_unit, NONE) && !bot_clear_line(probe, below, my_unit, NONE);
}

// Whether something low enough to hop over is in the way.
static bool bot_step_hop(long my_unit, const real_point3d &from, float yaw)
{
    real_point3d knee = { from.x, from.y, from.z + 0.25f }, over = { from.x, from.y, from.z + 1.25f };
    real_point3d knee_to = { knee.x + cosf(yaw) * 0.8f, knee.y + sinf(yaw) * 0.8f, knee.z };
    real_point3d over_to = { knee_to.x, knee_to.y, over.z };
    return !bot_clear_line(knee, knee_to, my_unit, NONE) && bot_clear_line(over, over_to, my_unit, NONE);
}

// Whether a person could go straight there: near, nothing in between, no higher than a jump, no lower than a safe
// fall, and a floor all the way.
static bool bot_direct_ok(long my_unit, const real_point3d &from, const real_point3d &to, float most)
{
    const float distance = dist2d(from, to), rise = to.z - from.z;
    if (distance > most || rise > 1.0f || rise < -3.5f)
        return false;
    const float lift = rise > 0.3f ? 1.25f : 0.5f;
    real_point3d a = { from.x, from.y, from.z + lift }, b = { to.x, to.y, a.z };
    real_point3d end = { to.x, to.y, to.z + 0.3f };
    if (!bot_clear_line(a, b, my_unit, NONE) || !bot_clear_line(b, end, my_unit, NONE))
        return false;
    const int steps = (int)(distance / 0.8f);
    for (int i = 1; i <= steps; i++) {
        const float t = (float)i / (float)(steps + 1);
        real_point3d p = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z };
        real_point3d floor = { p.x, p.y, (rise < 0.0f ? to.z : from.z) - 1.5f };
        if (bot_clear_line(p, floor, my_unit, NONE))
            return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Where something is on the AI's map

struct s_bot_place {
    c_ai_point3d point;
    c_sector_ref sector;
    real_point3d world;
};

static bool bot_sector_walkable(const c_sector_ref &sector)
{
    return sector.sector_index != 0xffff && sector.structure_bsp_index != -1 &&
        (pathfinding_get_sector(sector)->flags & 1) != 0;
}

// The place on the AI's map for a unit (as the AI finds its own, from what the body stands on) or a point; the nearest
// one around it when that is off the map, on the same side of any wall.
static bool bot_place_find(long unit_index, const real_point3d &at, float around, s_bot_place *place)
{
    if (unit_index != NONE && object_pathfinding_available(unit_index)) {
        object_get_pathfinding_location(unit_index, &place->sector, &place->point);
        if (bot_sector_walkable(place->sector)) {
            ai_point_get_position(&place->point, &place->world);
            return true;
        }
    }
    if (bot_ground_sector(at, &place->point, &place->sector) && bot_sector_walkable(place->sector)) {
        ai_point_get_position(&place->point, &place->world);
        return true;
    }
    static const float k_rings[5] = { 0.4f, 0.8f, 1.4f, 2.2f, 3.2f };
    const real_point3d chest = { at.x, at.y, at.z + 0.6f };
    for (int ring = 0; ring < 5 && k_rings[ring] <= around; ring++) {
        float best = 1e30f;
        for (int i = 0; i < 8; i++) {
            const float yaw = (float)i * 0.25f * k_bot_pi;
            real_point3d probe = { at.x + cosf(yaw) * k_rings[ring], at.y + sinf(yaw) * k_rings[ring], at.z };
            real_point3d probe_chest = { probe.x, probe.y, chest.z };
            s_bot_place found;
            if (!bot_clear_line(chest, probe_chest, unit_index, NONE) ||
                !bot_ground_sector(probe, &found.point, &found.sector) || !bot_sector_walkable(found.sector))
                continue;
            ai_point_get_position(&found.point, &found.world);
            const float off = fabsf(found.world.z - at.z);
            if (off < best && off < 4.0f) {
                best = off;
                *place = found;
            }
        }
        if (best < 1e29f)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// The trail: where the squad's leader has walked, newest last

#define BOT_TRAIL_MAX 96
static real_point3d g_trail[BOT_TRAIL_MAX];
static long g_trail_count, g_trail_unit = NONE, g_trail_tick = -1;

static void bot_trail_clear(void)
{
    g_trail_count = 0;
    g_trail_unit = NONE;
    g_trail_tick = -1;
}

static void bot_trail_update(long leader, const unit_datum *leader_unit)
{
    if (!leader_unit || leader_unit->object.parent_object_index != NONE)
        return; // nobody, or driving: not a way to walk
    const real_point3d &at = leader_unit->object.position;
    if (leader != g_trail_unit || (g_trail_count && dist3(at, g_trail[g_trail_count - 1]) > 6.0f)) {
        g_trail_unit = leader; // someone else, or moved by the game: a new trail
        g_trail_count = 0;
    }
    if (g_trail_count && dist3(at, g_trail[g_trail_count - 1]) < 1.2f)
        return;
    if (!object_pathfinding_available(leader))
        return; // in the air
    if (g_trail_count == BOT_TRAIL_MAX) {
        memmove(g_trail, g_trail + 16, sizeof(g_trail[0]) * (BOT_TRAIL_MAX - 16));
        g_trail_count -= 16;
    }
    g_trail[g_trail_count++] = at;
}

// ---------------------------------------------------------------------------------------------------------------------
// Planning

static void bot_route_clear(s_bot_brain &brain)
{
    brain.route_count = brain.route_step = 0;
    brain.route_reaches = brain.route_more = brain.route_leg_new = false;
}

// `jump`: the way to this point from the one before it is a jump (or a drop).
static void bot_route_add(s_bot_brain &brain, const real_point3d &point, bool jump)
{
    if (brain.route_count >= BOT_ROUTE_MAX)
        return;
    brain.route_jump[brain.route_count] = jump ? 1 : 0;
    brain.route[brain.route_count++] = point;
}

// Walks the leader's own way: from the newest part of the trail the bot can step straight to, on toward the leader.
static bool bot_route_trail(s_bot_brain &brain, long my_unit, const real_point3d &from)
{
    for (long i = g_trail_count - 1; i >= 0 && i >= g_trail_count - 40; i--) {
        if (dist3(from, g_trail[i]) > 6.0f || !bot_direct_ok(my_unit, from, g_trail[i], 5.0f))
            continue;
        if (i == g_trail_count - 1 && dist3(from, g_trail[i]) < 0.8f)
            return false; // at its end already
        bot_route_clear(brain);
        bot_route_add(brain, g_trail[i], g_trail[i].z > from.z + 0.35f);
        for (long next = i + 1; next < g_trail_count && brain.route_count < 6; next++)
            bot_route_add(brain, g_trail[next], g_trail[next].z > g_trail[next - 1].z + 0.6f ||
                dist2d(g_trail[next], g_trail[next - 1]) > 2.0f); // it was in the air between them
        brain.route_more = brain.route_reaches = true;
        return true;
    }
    return false;
}

// Plans the bot's route to `to` (the place of `to_unit`, when it is going to someone or something, which is then not
// in its own way). False: there is no way to go there. brain.route_more: the route is only the first part of the way.
static bool bot_route_plan(s_bot_brain &brain, long my_unit, const real_point3d &from, const real_point3d &to, long to_unit,
    long now, bool to_leader)
{
    bot_route_clear(brain);
    s_bot_place start, goal;
    if (bot_place_find(my_unit, from, 3.2f, &start)) {
        brain.last_place = start.world;
        brain.last_place_valid = true;
    } else {
        // Off the map altogether: after the leader, or back to where it last was on it.
        if (to_leader && bot_route_trail(brain, my_unit, from))
            return true;
        if (brain.last_place_valid && bot_direct_ok(my_unit, from, brain.last_place, 8.0f)) {
            bot_route_add(brain, brain.last_place, brain.last_place.z > from.z + 0.35f);
            brain.route_more = brain.route_reaches = true;
            return true;
        }
        return false;
    }
    if (!bot_place_find(to_unit, to, 3.2f, &goal) &&
        !(to_leader && g_trail_count && bot_place_find(NONE, g_trail[g_trail_count - 1], 3.2f, &goal)))
        return to_leader && bot_route_trail(brain, my_unit, from);

    path_input input;
    memset(&input, 0, sizeof(input));
    input.radius = 0.3f;
    input.unit_index = my_unit;
    input.destination_object_index = to_unit;
    input.attractor_object_index = NONE;
    input.start = start.point;
    input.start_sector_ref = start.sector;
    input.start_set = true;
    if (now < brain.blocked_until) {
        // Where it was held up just now is a place to go round, the way the AI goes round a danger.
        input.use_attractor = true;
        input.pad47 = true;
        input.attractor = brain.blocked;
        input.attractor_radius = 1.2f;
        input.attractor_strength = 1.2f;
        input.attractor_weight = 10.0f;
    }
    // What an actor on foot may use (actor_special_movement_new): the links every actor takes, and jump links up
    // to a crouch's height (as high as a person jumps).
    special_movement movement;
    memset(&movement, 0, sizeof(movement));
    movement.hint_types = 0x301 | (1ul << 1);
    movement.jump_heights = (1 << 3) - 1;
    path_state *state = &g_path_state;
    // brain.path_error: the links it has been held up on, left out of the search as the AI leaves out its own.
    path_state_new(&input, state, &brain.path_error, 0, &movement, 0);
    state->goal.set(&goal.point, &goal.sector, 0.0f);
    state->has_goal = true;
    path_state_find(state);
    bool partial = false;
    if (path_node_from_hash_table(state, goal.sector) == NONE) {
        // No way through on the AI's map (a drop a player can take, say): as near as it goes.
        float nearest = 1e30f;
        short nearest_index = NONE;
        for (short i = 0; i < state->node_count; i++) {
            real_point3d at;
            ai_point_get_position(&state->node_list[i].point, &at);
            const float d = dist3(at, to);
            if (d < nearest) {
                nearest = d;
                nearest_index = i;
            }
        }
        if (nearest_index == NONE)
            return to_leader && bot_route_trail(brain, my_unit, from);
        const c_ai_point3d node_point = state->node_list[nearest_index].point;
        const c_sector_ref node_sector = state->node_list[nearest_index].sector_ref;
        state->goal.set(&node_point, &node_sector, 0.0f);
        partial = true;
    }
    state->error = brain.path_error; // its stage moves on when the bot is held up, not when there is no way
    // The AI's own path from the search: smoothed, and round what stands in the way.
    path_result result;
    memset(&result, 0, sizeof(result));
    path_step steps[4];
    memset(steps, 0, sizeof(steps));
    short count = 0;
    bool finished = false;
    const bool clear = path_state_build_path(NONE, state, &result);
    if (brain.path_error.a == 0) {
        brain.path_error = result.error; // the links on this route
        brain.path_error.a = 0;
    }
    if (clear && result.count > 0) {
        count = result.count;
        finished = result.final_point;
        // The engine keeps its path_steps in the result as they are (path_point names the first two fields the
        // other way about), so they are read back as path_steps.
        memcpy(steps, result.points, (size_t)count * sizeof(steps[0]));
    } else {
        // Something fills the way (someone in a doorway): go up to it all the same, it may move.
        path_step raw[40];
        path_step_source sources[10];
        short source_count = 0;
        finished = true;
        memset(&result, 0, sizeof(result));
        result.destination = state->goal;
        const short raw_count = build_raw_path(NONE, state, &result, path_node_from_hash_table(state, state->goal.sector), 40,
            raw, &finished, &source_count, sources, 10);
        if (raw_count <= 0)
            return to_leader && bot_route_trail(brain, my_unit, from);
        path_smooth(state, raw_count, raw, &count, steps, &finished);
    }
    if (dist2d(from, start.world) > 0.5f)
        bot_route_add(brain, start.world, start.world.z > from.z + 0.35f); // back onto the map first
    for (short i = 0; i < count; i++) {
        real_point3d at;
        ai_point_get_position(&steps[i].point, &at);
        // A jump link is two steps: where to take off, then where to land. The landing carries the link's type.
        bot_route_add(brain, at, steps[i].type == 1 || steps[i].type == 6);
    }
    if (brain.route_count == 0)
        return to_leader && bot_route_trail(brain, my_unit, from);
    brain.route_more = !finished;
    brain.route_reaches = !partial;
    if (partial && finished) {
        const real_point3d end = brain.route[brain.route_count - 1];
        if (bot_direct_ok(my_unit, end, to, 5.0f)) {
            bot_route_add(brain, to, to.z > end.z + 0.35f);
            brain.route_reaches = true;
        } else if (to_leader) {
            // The leader went on where the AI's map does not. At the end of it, go the way they went.
            if (dist2d(from, end) < 1.5f && bot_route_trail(brain, my_unit, from))
                return true;
            brain.route_more = true;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Walking it

// Moves on to the next point of the route once this one is reached or passed. A take-off point has to be stood on.
static void bot_route_advance(s_bot_brain &brain, long my_unit, const real_point3d &at)
{
    while (brain.route_step < brain.route_count - 1) {
        const real_point3d &point = brain.route[brain.route_step];
        const real_point3d &next = brain.route[brain.route_step + 1];
        const bool take_off = brain.route_jump[brain.route_step + 1] != 0;
        const float d = dist2d(at, point);
        if (fabsf(at.z - point.z) > 1.2f)
            return;
        // (A take-off is often at the foot of a wall, a body's width off it.)
        bool there = d < (take_off ? 0.55f : 0.35f);
        if (!there && d < 0.9f && !take_off) {
            // Past it, with the next one in the clear.
            const real_point3d &before = brain.route_step > 0 ? brain.route[brain.route_step - 1] : brain.route_from;
            const float along = (at.x - point.x) * (point.x - before.x) + (at.y - point.y) * (point.y - before.y);
            const real_point3d knee = { at.x, at.y, at.z + 0.35f }, ahead = { next.x, next.y, next.z + 0.35f };
            there = along > 0.0f && bot_clear_line(knee, ahead, my_unit, NONE);
        }
        if (!there)
            return;
        brain.route_step++;
        brain.route_leg_new = true;
        if (take_off)
            return;
    }
}

// Whether to jump now, on a leg of the route that is one: up onto something once near it, or over a gap from its
// edge. A drop straight down is only stepped off.
static bool bot_route_jump_now(s_bot_brain &brain, const real_point3d &at)
{
    const bool from_edge = brain.route_leg_new;
    brain.route_leg_new = false;
    if (!brain.route_jump[brain.route_step])
        return false;
    const real_point3d &land = brain.route[brain.route_step];
    const float rise = land.z - at.z, gap = dist2d(at, land);
    if (rise > 0.35f)
        return from_edge || gap < 1.6f;
    return from_edge && gap > (rise < -1.0f ? 2.0f : 1.2f);
}

// Held up on the way: that spot is one to go round for a while, and a link on the route is one to leave out next time.
static void bot_route_blocked(s_bot_brain &brain, const real_point3d &at, float yaw, long now)
{
    brain.blocked = at;
    brain.blocked.x += cosf(yaw) * 0.9f;
    brain.blocked.y += sinf(yaw) * 0.9f;
    brain.blocked_until = now + 150;
    if (++brain.path_error.a > 32)
        brain.path_error.a = 0;
    bot_route_clear(brain);
}
