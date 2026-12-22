// The match as each bot has it: a reaction ago. (Part of mp_bots.cpp.)
//
// Something happens, and for a third of a second or so nobody it matters to has done anything about it: the eye has to
// take it in, the head has to make something of it, the hand has to answer. That is not a thing to remember at every
// decision, so no decision has to. Everything the bots share about the match is brought up to date once a tick
// (bots_shared_tick) and kept for a second. When a bot's turn comes it is handed all of it as it was one reaction ago,
// and it plays its whole turn on that: who is alive and where, their shields and its own, who is shooting at whom, what
// can be heard, the grenades, what the side has called out, the team's plan, calls for help, the flag, the hill and the
// score. New code gets it without asking.
//
//   how long ago   is the bot's pace just then (mp_bots_pace.inl), and the only number there is.
//   its own body   is the one thing it has at once: where it is, what it carries, what it has just said.
//   the others     are carried forward along the way they were going, as people do without thinking.
//
// What the bots read is const, so nothing in a bot's turn can write to it by mistake. What a bot does or says is written
// to the live tables (`..._live`). Reading those in a bot's turn goes behind its back: tools/botsim/test_senses.py looks
// for it. What is asked of the game itself goes through mp_bots_senses_live.inl.
//
// `--ab 4194304`: odd-numbered bots have the match as it is, with no reaction time at all.

struct s_bot_moment {
    long tick;
    s_obj_player players[16];
    s_bot_action_spot spots[BOT_MAX_ACTION_SPOTS];
    s_bot_hazard hazards[BOT_MAX_HAZARDS];
    int hazard_count;
    s_world world;
    s_bot_vehicles vehicles;
    s_plan_sighting called[18][16];
    s_plan_fight fights[16], aims[16];
    s_brain_signal board[16];
    short place[16];
    s_director_state director;
};
static s_bot_moment g_moments[k_moments];
static struct {
    s_obj_player players[16];
    s_brain_signal board[16];
    s_world world;
    s_bot_vehicles vehicles;
    short place[16];
} g_moment_mine; // the parts of it that have the bot itself in them

static bool veh_holds(const s_bot_vehicle &v, long unit)
{
    for (int i = 0; i < v.seat_count; i++)
        if (v.seats[i].occupant == unit)
            return true;
    return false;
}

// The end of the shared work of a tick.
static void moment_keep(long now, bool restarted)
{
    if (restarted) {
        for (auto &m : g_moments)
            m.tick = -1;
        memset(g_view, 0, sizeof(g_view));
    }
    s_bot_moment &m = g_moments[now & (k_moments - 1)];
    m.tick = now;
    memcpy(m.players, g_obj_players_live, sizeof(m.players));
    memcpy(m.spots, g_action_spots_live, sizeof(m.spots));
    memcpy(m.hazards, g_hazards_live, sizeof(m.hazards));
    m.hazard_count = g_hazard_count_live;
    m.world = g_world_live;
    m.vehicles = g_vehicles_live;
    memcpy(m.called, g_plan_seen_live, sizeof(m.called));
    memcpy(m.fights, g_plan_fights_live, sizeof(m.fights));
    memcpy(m.aims, g_plan_aims_live, sizeof(m.aims));
    memcpy(m.board, g_reason_read_live, sizeof(m.board));
    memcpy(m.place, g_pic_player_place_live, sizeof(m.place));
    memcpy(&m.director, &g_director_live, sizeof(m.director));
}

static void moment_leave(void)
{
    g_obj_players_seen = &g_obj_players_live;
    g_action_spots_seen = &g_action_spots_live;
    g_hazards_seen = &g_hazards_live;
    g_hazard_count_seen = &g_hazard_count_live;
    g_world_seen = &g_world_live;
    g_vehicles_seen = &g_vehicles_live;
    g_plan_seen_seen = &g_plan_seen_live;
    g_plan_fights_seen = &g_plan_fights_live;
    g_plan_aims_seen = &g_plan_aims_live;
    g_reason_read_seen = &g_reason_read_live;
    g_pic_player_place_seen = &g_pic_player_place_live;
    g_director_seen = &g_director_live;
}

static void moment_enter(int self, long now)
{
    moment_leave();
    s_bot_view &view = g_view[self & 15];
    if (!bot_reflex_on(self)) {
        view.tick = now;
        view.behind = 0;
        return;
    }
    // (Slowing down holds the picture still for a tick. It never runs backwards.)
    long at = now - bot_pace_ticks(self);
    if (at < view.tick && view.tick <= now && now - view.tick < k_moments)
        at = view.tick;
    if (at < 0 || g_moments[at & (k_moments - 1)].tick != at) {
        // The first moments of a match: nothing has happened yet.
        view.tick = now;
        view.behind = 0;
        return;
    }
    const s_bot_moment &m = g_moments[at & (k_moments - 1)];
    view.tick = at;
    view.behind = now - at;
    memcpy(g_moment_mine.players, m.players, sizeof(m.players));
    for (int p = 0; p < 16; p++) {
        s_obj_player &o = g_moment_mine.players[p];
        if (p != (self & 15) && o.alive)
            o.pos = sense_supposed_at(o.pos, o.vel, view.behind);
    }
    g_moment_mine.players[self & 15] = g_obj_players_live[self & 15];
    // (What the others said was fresh when they said it, and still is when it is heard.)
    memcpy(g_moment_mine.board, m.board, sizeof(m.board));
    for (auto &said : g_moment_mine.board)
        said.sent += view.behind;
    g_moment_mine.board[self & 15] = g_reason_read_live[self & 15];
    memcpy(g_moment_mine.place, m.place, sizeof(m.place));
    g_moment_mine.place[self & 15] = g_pic_player_place_live[self & 15];
    // (A flag it has just picked up, or let go of, is its own doing.)
    g_moment_mine.world = m.world;
    for (int i = 0; i < g_world_live.item_count && i < g_moment_mine.world.item_count; i++) {
        s_world_item &item = g_moment_mine.world.items[i];
        const s_world_item &live = g_world_live.items[i];
        if (item.weapon == live.weapon && item.carrier != live.carrier &&
            (item.carrier == (self & 15) || live.carrier == (self & 15)))
            item = live;
    }
    // (What it rides in goes where it steers it. That it is on fire, or has a grenade stuck to it, is news.)
    const long unit = g_obj_players_live[self & 15].unit;
    s_bot_vehicles &rides = g_moment_mine.vehicles;
    rides = m.vehicles;
    rides.tick += view.behind;
    for (int i = 0; i < rides.count; i++) {
        s_bot_vehicle &v = rides.list[i];
        const s_bot_vehicle *live = 0;
        for (int k = 0; k < g_vehicles_live.count && !live; k++)
            live = g_vehicles_live.list[k].index == v.index ? &g_vehicles_live.list[k] : 0;
        if (live && unit != NONE && (veh_holds(v, unit) || veh_holds(*live, unit))) {
            const bool doomed = v.doomed, stuck = v.has_stuck_grenade;
            v = *live;
            v.doomed = doomed;
            v.has_stuck_grenade = stuck;
        } else {
            v.pos = sense_supposed_at(v.pos, v.vel, view.behind);
        }
    }
    g_obj_players_seen = &g_moment_mine.players;
    g_reason_read_seen = &g_moment_mine.board;
    g_pic_player_place_seen = &g_moment_mine.place;
    g_world_seen = &g_moment_mine.world;
    g_vehicles_seen = &g_moment_mine.vehicles;
    g_action_spots_seen = &m.spots;
    g_hazards_seen = &m.hazards;
    g_hazard_count_seen = &m.hazard_count;
    g_plan_seen_seen = &m.called;
    g_plan_fights_seen = &m.fights;
    g_plan_aims_seen = &m.aims;
    g_director_seen = &m.director;
}

// One bot's turn.
struct s_bot_turn {
    s_bot_turn(int self, long now) { moment_enter(self, now); }
    ~s_bot_turn() { moment_leave(); }
};

// Its own shield and health, as it knows them.
static void sense_own(int abs, float *shield, float *body)
{
    const s_bot_view &view = g_view[abs & 15];
    const s_bot_moment &m = g_moments[view.tick & (k_moments - 1)];
    if (view.behind <= 0 || m.tick != view.tick || m.players[abs & 15].unit != g_obj_players_live[abs & 15].unit)
        return;
    *shield = m.players[abs & 15].shield;
    *body = m.players[abs & 15].body;
}

// Simulation log: how long ago this player's shield really got this low (it may be up again since).
static long sense_age(int player, float shield, long now)
{
    long age = 0;
    while (age < k_moments - 2) {
        const s_bot_moment &m = g_moments[(now - age) & (k_moments - 1)];
        if (m.tick != now - age || m.players[player & 15].shield <= shield + 0.01f)
            break;
        age++;
    }
    while (age < k_moments - 2) {
        const s_bot_moment &m = g_moments[(now - age - 1) & (k_moments - 1)];
        if (m.tick != now - age - 1 || m.players[player & 15].shield > shield + 0.01f)
            break;
        age++;
    }
    return age;
}

// Where somebody was `ago` ticks back (false: not known).
static bool sense_was(int player, long unit, long now, long ago, real_point3d *pos, real_vector3d *vel)
{
    const s_bot_moment &m = g_moments[(now - ago) & (k_moments - 1)];
    if (ago < 0 || ago >= k_moments || m.tick != now - ago || m.players[player & 15].unit != unit)
        return false;
    *pos = m.players[player & 15].pos;
    *vel = m.players[player & 15].vel;
    return true;
}
