// port/sdk/online/campaign_bots_route.inl: how a bot gets somewhere (included by campaign_bots.cpp).
//
// A bot walks the way the Covenant do, over the level's own AI map, with every step the AI takes to turn that map into
// a path (path_state_build_path): the search across the map's sectors, the smoothing that cuts a corner a body's width
// clear of it, and the way round the crates, vehicles and people standing on it now.
// That map is in pieces: a step too high to walk up ends one, and a climb (the AI's hoists) or a jump joins it to the
// next. Sierra 117's first valley is only left by a climb. The AI climbs with an animation, a bot with its jump button,
// so it works out for itself where to stand and which way to go up (bot_climb_points).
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

// The place on the AI's map for a unit (as the AI finds its own, from what the body stands on) or a point.
static bool bot_place_at(long unit_index, const real_point3d &at, s_bot_place *place)
{
    if (unit_index != NONE && object_pathfinding_available(unit_index)) {
        object_get_pathfinding_location(unit_index, &place->sector, &place->point);
        if (bot_sector_walkable(place->sector)) {
            ai_point_get_position(&place->point, &place->world);
            return true;
        }
    }
    if (!bot_ground_sector(at, &place->point, &place->sector) || !bot_sector_walkable(place->sector))
        return false;
    ai_point_get_position(&place->point, &place->world);
    return true;
}

// The places round about it, nearest first, on the same side of any wall: a different part of the map each.
static int bot_places_around(long unit_index, const real_point3d &at, s_bot_place *places, int most)
{
    static const float k_rings[6] = { 0.4f, 0.8f, 1.3f, 1.9f, 2.6f, 3.4f };
    const real_point3d chest = { at.x, at.y, at.z + 0.6f };
    int count = 0;
    for (int ring = 0; ring < 6; ring++) {
        for (int i = 0; i < 8 && count < most; i++) {
            const float yaw = ((float)i + (ring & 1) * 0.5f) * 0.25f * k_bot_pi;
            real_point3d probe = { at.x + cosf(yaw) * k_rings[ring], at.y + sinf(yaw) * k_rings[ring], at.z };
            real_point3d probe_chest = { probe.x, probe.y, chest.z };
            s_bot_place &found = places[count];
            if (!bot_clear_line(chest, probe_chest, unit_index, NONE) || !bot_place_at(NONE, probe, &found))
                continue;
            bool known = false;
            for (int k = 0; k < count && !known; k++)
                known = places[k].sector == found.sector;
            if (!known)
                count++;
        }
    }
    return count;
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

// How a leg of the route is done.
enum { _bot_leg_walk, _bot_leg_jump, _bot_leg_climb };

static void bot_route_clear(s_bot_brain &brain)
{
    brain.route_count = brain.route_step = 0;
    brain.route_reaches = brain.route_more = brain.route_leg_new = brain.route_trail = false;
}

// `leg`: how it gets to this point from the one before.
static void bot_route_add(s_bot_brain &brain, const real_point3d &point, int leg)
{
    if (brain.route_count >= BOT_ROUTE_MAX)
        return;
    brain.route_jump[brain.route_count] = (unsigned char)leg;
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
        bot_route_add(brain, g_trail[i], g_trail[i].z > from.z + 0.35f ? _bot_leg_jump : _bot_leg_walk);
        for (long next = i + 1; next < g_trail_count && brain.route_count < 6; next++)
            bot_route_add(brain, g_trail[next], g_trail[next].z > g_trail[next - 1].z + 0.6f ||
                dist2d(g_trail[next], g_trail[next - 1]) > 2.0f ? _bot_leg_jump : _bot_leg_walk); // (it was in the air)
        brain.route_more = brain.route_reaches = brain.route_trail = true;
        return true;
    }
    return false;
}

// A search from `start` over the AI's map, set up as an actor's on foot is (actor_path_input_new,
// actor_special_movement_new). With no goal it takes in everything within `radius` on foot. `hard`: through narrow
// gaps too, and over jumps only some of the AI make.
static bool bot_search(path_state *state, const s_bot_brain *brain, long my_unit, const s_bot_place &start,
    const s_bot_place *goal, long goal_unit, float radius, bool fighting, long now, bool hard = false)
{
    path_input input;
    memset(&input, 0, sizeof(input));
    input.radius = hard ? 0.2f : 0.3f;
    input.unit_index = my_unit;
    input.destination_object_index = goal_unit;
    input.attractor_object_index = NONE;
    input.start = start.point;
    input.start_sector_ref = start.sector;
    input.start_set = true;
    input.hint_cost = fighting ? 1.0f : 5.0f; // a jump or a climb is worth going round for, less so in a fight
    if (!goal) {
        input.bounded_search = true;
        input.maximum_distance = radius;
    }
    if (brain && now < brain->blocked_until) {
        // Where it was held up just now is a place to go round, the way the AI goes round a danger.
        input.use_attractor = true;
        input.pad47 = true;
        input.attractor = brain->blocked;
        input.attractor_radius = 1.2f;
        input.attractor_strength = 1.2f;
        input.attractor_weight = 10.0f;
    }
    special_movement movement;
    memset(&movement, 0, sizeof(movement));
    // The links every actor takes, jumps (1) and climbs (5). Climbs of every height (step, crouch and stand): the
    // highest are about a unit, and a person jumps higher than that.
    movement.hint_types = 0x301 | (1ul << 1) | (1ul << 5);
    movement.movement_hints = 0x400 | 0x800 | 0x1000;
    movement.jump_heights = (1 << (hard ? 4 : 3)) - 1;
    // path_error: the links it has been held up on, left out of the search as the AI leaves out its own.
    path_error_info error;
    memset(&error, 0, sizeof(error));
    if (brain)
        error = brain->path_error;
    path_state_new(&input, state, &error, 0, &movement, 0);
    if (goal) {
        state->goal.set(&goal->point, &goal->sector, 0.0f);
        state->has_goal = true;
    }
    path_state_find(state);
    state->error = error; // its stage moves on when the bot is held up, not when there is no way
    return goal != 0 && path_node_from_hash_table(state, goal->sector) != NONE;
}

// Whether a person can make every jump on the way a search found: some of the AI's go higher than theirs.
static bool bot_search_doable(path_state *state, const s_bot_place &goal)
{
    short index = path_node_from_hash_table(state, goal.sector);
    if (index == NONE)
        return false;
    for (int guard = 0; index != NONE && guard < state->node_count; guard++) {
        const path_node &node = state->node_list[index];
        const path_step_source &source = node.source;
        if ((source.type == 1 || source.type == 6) && source.structure_bsp_index != 0xffff && source.index != NONE) {
            const pathfinding_data *data = pathfinding_data_get(source.structure_bsp_index);
            const pathfinding_hint *hint = TAG_BLOCK_GET_ELEMENT(&data->hints, source.index, pathfinding_hint);
            // (Within one section of the level: the landing of one that leads to another is in that one's map.)
            if (!(hint->fields.flags & 4) && hint->fields.index1 != 0xffff && hint->fields.index3 != 0xffff &&
                TAG_BLOCK_GET_ELEMENT(&data->vertices, hint->fields.index3, real_point3d)->z -
                TAG_BLOCK_GET_ELEMENT(&data->vertices, hint->fields.index1, real_point3d)->z > 1.05f)
                return false;
        }
        index = node.parent_node_index;
    }
    return true;
}

// How far it is on foot to a place a search took in; a very long way when it did not.
static float bot_search_distance(path_state *state, const s_bot_place &place)
{
    const short index = path_node_from_hash_table(state, place.sector);
    if (index == NONE)
        return 1.0e6f;
    real_point3d at;
    ai_point_get_position(&state->node_list[index].point, &at);
    return state->node_list[index].x30 + dist3(at, place.world);
}

// The search of everything near someone (radius on foot). Someone on a bit of the map with no way off it (the top of
// a rock) is taken to be on the ground next to it.
#define BOT_ISLAND_NODES 12
static bool bot_search_near(path_state *state, long unit_index, const real_point3d &at, float radius, long now)
{
    s_bot_place start;
    if (bot_place_at(unit_index, at, &start)) {
        bot_search(state, 0, unit_index, start, 0, NONE, radius, false, now);
        if (state->node_count >= BOT_ISLAND_NODES)
            return true;
    }
    s_bot_place around[8];
    const int count = bot_places_around(unit_index, at, around, 8);
    for (int i = 0; i < count; i++) {
        bot_search(state, 0, unit_index, around[i], 0, NONE, radius, false, now);
        if (state->node_count >= BOT_ISLAND_NODES)
            return true;
    }
    return false;
}

// Finds the way from the bot to `to` in g_path_state: from where it stands, or from beside the rock it stands on; to
// the goal, or to beside the rock that is on, or (`to_leader`) to the last place on the leader's trail there is a way
// to. Returns what it found; `goal` is where the way leads.
enum { _bot_way_none, _bot_way_near, _bot_way_trail, _bot_way_there };
static int bot_way_find(s_bot_brain &brain, long my_unit, const real_point3d &from, const real_point3d &to, long to_unit,
    long now, bool to_leader, bool fighting, s_bot_place *start, s_bot_place *goal)
{
    path_state *state = &g_path_state;
    s_bot_place starts[7], goals[8];
    int start_count = bot_place_at(my_unit, from, &starts[0]) ? 1 : 0;
    const bool on_map = start_count == 1;
    int goal_count = bot_place_at(to_unit, to, &goals[0]) ? 1 : 0;
    for (int hard = 0; hard < 2 && on_map && goal_count; hard++) {
        if (bot_search(state, &brain, my_unit, starts[0], &goals[0], to_unit, 0.0f, fighting, now, hard != 0) &&
            bot_search_doable(state, goals[0]))
        {
            *start = starts[0];
            *goal = goals[0];
            return _bot_way_there;
        }
    }
    // Not from there, or not to there. Everything there is a way to from the best place to start.
    if (brain.path_error.a > 0)
        memset(&brain.path_error, 0, sizeof(brain.path_error)); // (the link it was held up on may be the only way)
    goal_count += bot_places_around(to_unit, to, goals + goal_count, 8 - goal_count);
    int best = NONE;
    bool around = false;
    for (int s = 0;; s++) {
        if (s >= start_count) {
            if (around || (best != NONE && s > 0 && state->node_count >= BOT_ISLAND_NODES))
                break;
            around = true;
            start_count += bot_places_around(my_unit, from, starts + start_count, 7 - start_count);
            if (s >= start_count)
                break;
        }
        // (Somewhere it can step to, when it is not where it stands.)
        if ((s > 0 || !on_map) && !bot_direct_ok(my_unit, from, starts[s].world, 4.0f))
            continue;
        bot_search(state, &brain, my_unit, starts[s], 0, to_unit, 200.0f, fighting, now);
        best = s;
        if (state->node_count >= BOT_ISLAND_NODES)
            break;
    }
    if (best == NONE)
        return _bot_way_none;
    *start = starts[best];
    for (int g = 0; g < goal_count; g++) {
        if (bot_search_doable(state, goals[g])) {
            *goal = goals[g];
            return _bot_way_there;
        }
    }
    if (to_leader) {
        for (long i = g_trail_count - 1; i >= 0; i--) {
            if (bot_place_at(NONE, g_trail[i], goal) && path_node_from_hash_table(state, goal->sector) != NONE)
                return _bot_way_trail;
        }
    }
    float nearest = 1e30f;
    for (short i = 0; i < state->node_count; i++) {
        real_point3d at;
        ai_point_get_position(&state->node_list[i].point, &at);
        const float d = dist3(at, to);
        if (d < nearest) {
            nearest = d;
            goal->point = state->node_list[i].point;
            goal->sector = state->node_list[i].sector_ref;
            goal->world = at;
        }
    }
    return nearest < 1e29f ? _bot_way_near : _bot_way_none;
}

// Where to stand for a climb and where it ends, from the AI's hoist. (The engine only works out the first for an
// actor, from its animation; for anyone else it gives the place the path came onto the ground below.)
static bool bot_climb_points(const path_step &step, real_point3d *foot, real_point3d *top)
{
    if (step.hint.structure_bsp_index == -1 || step.hint.hint_index == -1)
        return false;
    const pathfinding_data *data = pathfinding_data_get(step.hint.structure_bsp_index);
    const pathfinding_hint *hint = TAG_BLOCK_GET_ELEMENT(&data->hints, step.hint.hint_index, pathfinding_hint);
    if (hint->type != 5)
        return false;
    // The edge it goes over, the way out from the wall, and a point on the ground below.
    const short frame = step.point.reference_frame();
    real_vector3d out;
    memcpy(&out, TAG_BLOCK_GET_ELEMENT(&data->vertices, hint->fields.index2, real_point3d), sizeof(out));
    if (frame != NONE)
        ai_reference_frame_transform_vector(frame, &out, &out);
    const float length = sqrtf(out.i * out.i + out.j * out.j);
    if (length < 0.01f)
        return false;
    c_ai_point3d below;
    below.set(TAG_BLOCK_GET_ELEMENT(&data->vertices, hint->fields.index0, real_point3d), frame, step.hint.structure_bsp_index);
    real_point3d edge, ground;
    ai_point_get_position(&step.point, &edge);
    ai_point_get_position(&below, &ground);
    foot->x = edge.x + out.i / length * 0.4f;
    foot->y = edge.y + out.j / length * 0.4f;
    foot->z = ground.z;
    top->x = edge.x - out.i / length * 0.25f;
    top->y = edge.y - out.j / length * 0.25f;
    top->z = edge.z;
    return true;
}

// A drop off a ledge is marked straight below its edge, with nowhere to walk to for someone standing on that. So its
// landing is moved a step out, into the ground below.
static void bot_drop_point(const path_step &step, const real_point3d &edge, real_point3d *at)
{
    if (edge.z - at->z < 0.5f || dist2d(edge, *at) > 2.5f || !bot_sector_walkable(step.sector) ||
        step.point.reference_frame() != NONE)
        return;
    const pathfinding_data *data = pathfinding_data_get(step.sector.structure_bsp_index);
    const long first = pathfinding_get_sector(step.sector)->first_link_index;
    long index = first;
    float x = 0.0f, y = 0.0f;
    int count = 0;
    for (int guard = 0; index >= 0 && guard < 128; guard++) {
        const sector_link *link = TAG_BLOCK_GET_ELEMENT(&data->links, index, sector_link);
        const real_point3d *a = TAG_BLOCK_GET_ELEMENT(&data->vertices, link->start_vertex, real_point3d);
        const real_point3d *b = TAG_BLOCK_GET_ELEMENT(&data->vertices, link->end_vertex, real_point3d);
        x += a->x + b->x;
        y += a->y + b->y;
        count += 2;
        index = link->links[link->sectors[1] == step.sector.sector_index];
        if (index == first)
            break;
    }
    if (!count)
        return;
    x = x / (float)count - at->x;
    y = y / (float)count - at->y;
    const float length = sqrtf(x * x + y * y);
    if (length < 0.05f)
        return;
    const float out = length < 0.7f ? length : 0.7f;
    at->x += x / length * out;
    at->y += y / length * out;
}

// Plans the bot's route to `to` (the place of `to_unit`, when it is going to someone or something, which is then not
// in its own way). False: there is no way to go there. brain.route_more: the route is only the first part of the way.
static bool bot_route_plan(s_bot_brain &brain, long my_unit, const real_point3d &from, const real_point3d &to, long to_unit,
    long now, bool to_leader, bool fighting)
{
    bot_route_clear(brain);
    brain.route_left = 500.0f + dist3(from, to);
    s_bot_place start, goal;
    const int way = bot_way_find(brain, my_unit, from, to, to_unit, now, to_leader, fighting, &start, &goal);
    if (way == _bot_way_none) {
        // Off the map altogether: after the leader, or back to where it last was on it.
        if (to_leader && bot_route_trail(brain, my_unit, from))
            return true;
        if (brain.last_place_valid && bot_direct_ok(my_unit, from, brain.last_place, 8.0f)) {
            bot_route_add(brain, brain.last_place, brain.last_place.z > from.z + 0.35f ? _bot_leg_jump : _bot_leg_walk);
            brain.route_more = brain.route_reaches = true;
            return true;
        }
        return false;
    }
    brain.last_place = start.world;
    brain.last_place_valid = true;
    // The leader went on where the AI's map does not. At the end of it, go the way they went.
    if (way != _bot_way_there && to_leader && dist2d(from, goal.world) < 1.5f && bot_route_trail(brain, my_unit, from))
        return true;
    path_state *state = &g_path_state;
    state->goal.set(&goal.point, &goal.sector, 0.0f);
    state->has_goal = true;
    if (way != _bot_way_near)
        brain.route_left = bot_search_distance(state, goal) + dist3(goal.world, to);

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
        // Something fills the way (someone in a doorway, a door that opens to them): go up to it all the same.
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
        bot_route_add(brain, start.world, start.world.z > from.z + 0.35f ? _bot_leg_jump : _bot_leg_walk); // onto the map
    for (short i = 0; i < count; i++) {
        real_point3d at, foot;
        ai_point_get_position(&steps[i].point, &at);
        // A jump or a climb is two steps: where to take off, then where to land. The landing carries the link's type.
        int leg = _bot_leg_walk;
        if (steps[i].type == 1 || steps[i].type == 6) {
            leg = _bot_leg_jump;
            bot_drop_point(steps[i], brain.route_count > 0 ? brain.route[brain.route_count - 1] : from, &at);
        } else if (steps[i].type == 5) {
            leg = _bot_leg_climb;
            if (bot_climb_points(steps[i], &foot, &at))
                bot_route_add(brain, foot, _bot_leg_walk);
        }
        bot_route_add(brain, at, leg);
    }
    if (brain.route_count == 0)
        return to_leader && bot_route_trail(brain, my_unit, from);
    // It stands at the take-off already when the first leg is a jump to somewhere near.
    brain.route_leg_new = brain.route_jump[0] == _bot_leg_jump && dist2d(from, brain.route[0]) < 2.6f;
    brain.route_more = !finished;
    brain.route_reaches = way != _bot_way_near;
    if (finished) {
        // The last bit, off the map (an item on a crate, the leader on a rock).
        const real_point3d end = brain.route[brain.route_count - 1];
        if (dist3(end, to) > 0.4f && bot_direct_ok(my_unit, end, to, 5.0f)) {
            bot_route_add(brain, to, to.z > end.z + 0.35f ? _bot_leg_jump : _bot_leg_walk);
            brain.route_reaches = true;
        } else if (way == _bot_way_trail) {
            brain.route_more = true; // then on along the trail
        }
    }
    return true;
}

// How far the leader is on foot, looked at about once a second: ten steps away through a rock wall can be a long walk.
static void bot_leader_walk_update(s_bot_brain &brain, long user_index, long my_unit, const real_point3d &my_pos, long leader,
    const real_point3d &leader_pos, long now)
{
    if (brain.leader_walk_tick <= now && now - brain.leader_walk_tick < 30 + user_index * 3)
        return;
    brain.leader_walk_tick = now;
    s_bot_place start, goal;
    const int way = bot_way_find(brain, my_unit, my_pos, leader_pos, leader, now, true, false, &start, &goal);
    brain.leader_walk = way == _bot_way_there || way == _bot_way_trail
        ? dist3(my_pos, start.world) + bot_search_distance(&g_path_state, goal) + dist3(goal.world, leader_pos)
        : -1.0f; // not known
}

// ---------------------------------------------------------------------------------------------------------------------
// Walking it

// Moves on to the next point of the route once this one is reached or passed. A take-off point has to be stood on, and
// a jump or a climb is only done once it stands up there.
static void bot_route_advance(s_bot_brain &brain, long my_unit, const real_point3d &at, bool grounded)
{
    while (brain.route_step < brain.route_count - 1) {
        const real_point3d &point = brain.route[brain.route_step];
        const real_point3d &next = brain.route[brain.route_step + 1];
        const bool take_off = brain.route_jump[brain.route_step + 1] != _bot_leg_walk;
        const bool landing = brain.route_jump[brain.route_step] != _bot_leg_walk;
        const float d = dist2d(at, point);
        if (landing ? (!grounded || fabsf(at.z - point.z) > 0.3f) : fabsf(at.z - point.z) > 1.2f)
            return;
        bool there = d < (landing ? 0.6f : 0.35f);
        if (!there && d < 0.55f && take_off && brain.route_jump[brain.route_step + 1] == _bot_leg_jump)
            there = true; // (often at the foot of a wall, a body's width off it)
        if (!there && d < 0.9f && !take_off) {
            // Past it, with the next one in the clear for the width of a body.
            const real_point3d &before = brain.route_step > 0 ? brain.route[brain.route_step - 1] : brain.route_from;
            const float along = (at.x - point.x) * (point.x - before.x) + (at.y - point.y) * (point.y - before.y);
            if (along > 0.0f) {
                const float yaw = atan2f(next.y - at.y, next.x - at.x);
                const float sx = -sinf(yaw) * 0.22f, sy = cosf(yaw) * 0.22f;
                const real_point3d a = { at.x + sx, at.y + sy, at.z + 0.35f }, b = { next.x + sx, next.y + sy, next.z + 0.35f };
                const real_point3d c = { at.x - sx, at.y - sy, at.z + 0.35f }, e = { next.x - sx, next.y - sy, next.z + 0.35f };
                there = bot_clear_line(a, b, my_unit, NONE) && bot_clear_line(c, e, my_unit, NONE);
            }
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
    const int leg = brain.route_jump[brain.route_step];
    if (leg == _bot_leg_walk)
        return false;
    const real_point3d &land = brain.route[brain.route_step];
    const float rise = land.z - at.z, gap = dist2d(at, land);
    if (leg == _bot_leg_climb)
        return rise > 0.2f && gap < 1.0f;
    if (rise > 0.35f)
        return from_edge || gap < 1.6f;
    return from_edge && gap > (rise < -1.0f ? 2.0f : 1.2f);
}

// Whether it is in the middle of a jump or a climb, or about to start one: no time for another plan.
static bool bot_route_committed(const s_bot_brain &brain, const real_point3d &at)
{
    if (brain.route_step >= brain.route_count)
        return false;
    const real_point3d &point = brain.route[brain.route_step];
    if (brain.route_jump[brain.route_step] != _bot_leg_walk)
        return fabsf(at.z - point.z) > 0.3f || dist2d(at, point) > 0.6f;
    return brain.route_step + 1 < brain.route_count && brain.route_jump[brain.route_step + 1] != _bot_leg_walk &&
        dist2d(at, point) < 1.5f;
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
