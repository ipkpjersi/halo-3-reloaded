// Part of mp_bots.cpp, a step of a bot's turn (mp_bots_now.inl). What it does now, and where. How it chooses: mp_bots_choice.inl.

// How the game stands, as far as it matters to somebody with this job: what is away from home, who has it for one who is
// after him or with him, whether it lies loose for one who came to pick it up, which hill, zone or side it is. A flag that
// is dropped and picked up again is no news to the rest.
static unsigned long game_moment(const s_bot_task &job)
{
    const bool with_carrier = job.kind == _bot_task_hunt || job.kind == _bot_task_escort;
    const bool to_item = job.kind == _bot_task_take || (job.kind == _bot_task_stand && !job.area);
    unsigned long h = 2166136261u;
    auto add = [&](long v) { h = (h ^ (unsigned long)v) * 16777619u; };
    for (int i = 0; i < g_world.item_count; i++) {
        const auto &item = g_world.items[i];
        add(item.weapon);
        add((item.state ? 1 : 0) + (item.armed ? 2 : 0));
        if (with_carrier)
            add(item.carrier);
        if (to_item)
            add(item.state);
    }
    if (g_world.hill)
        add((long)(g_world.hill_pos.x * 4.0f) * 4099 + (long)(g_world.hill_pos.y * 4.0f));
    for (int p = 0; p < 16; p++)
        add(g_obj_players[p].present ? g_obj_players[p].side : -1);
    if (g_game.engine == _game_engine_type_territories && game_engine_globals) {
        auto &t = game_engine_globals->territories();
        for (int i = 0; i < t.number_of_areas && i < 8; i++)
            add(t.areas[i].controlling_team_designator * 8 + t.areas[i].state);
    }
    if (g_game.engine == _game_engine_type_vip && game_engine_globals) {
        for (int d = 0; d < 8; d++)
            add(game_engine_globals->vip().vip_player_index[d]);
    }
    return h;
}

// Something has been worked out for it to do (in `offered`): does it stay with what it has?
bool s_bot_now::keeps_task(const s_bot_task &offered)
{
    s_choice &c = choice();
    const s_bot_task &t = brain.task;
    const unsigned long moment = game_moment(t);
    if (c.asked_since && offered.kind == t.kind && offered.key == t.key && offered.object_index == t.object_index &&
        offered.player_abs == t.player_abs)
        return false; // (the same, with the news)
    if (choice_keeps_task(c, moment, t.kind, t.weight, t.shy, offered.kind ? offered.weight : 0, offered.shy, temper.patient, now_tick))
        return true;
    c.asked_since = now_tick;
    c.asked_moment = game_moment(offered);
    return false;
}

s_choice &s_bot_now::choice()
{
    s_choice &c = g_choice[player_absolute_index & 15];
    if (c.unit != me->unit_index || now_tick < c.last || now_tick - c.last > 180) {
        memset(&c, 0, sizeof(c));
        c.unit = me->unit_index;
        c.contact = NONE;
    }
    c.last = now_tick;
    return c;
}

// What there is to do without looking for it: what the game, the team and its teammates ask, a weapon it has seen, a dot on
// the motion tracker, the spot it was fighting from.
int s_bot_now::standing_offers(s_offer *o)
{
    int n = 0;
    auto offer = [&](int kind, int sub, long key, const real_point3d &where, float worth, int as, bool stay, bool must) {
        o[n++] = { kind, sub, key, where, worth, as, stay, must };
    };
    const long asked = task.kind + 31L * (task.key + 31L * (task.object_index + 31L * task.player_abs));
    can_coach = job.role && !carried && !in_vehicle && places_sense &&
        !bot_ab_off(player_absolute_index, _bot_ab_objective) && g_director.units[squad_slot] == me->unit_index;
    const bool splits = job_splits_hunt(), posts = job_posts();
    // The objective: on the way to it, standing in it, or back to a post it was drawn away from.
    if (task_goto && (task_dist > 0.4f || interaction)) {
        offer(_intent_objective, task.kind, asked, task.pos, task_worth() + ((task.advice & ba_priority) ? 0.55f : 0.0f),
            task.kind == _bot_task_hunt ? _bot_mode_chase : _bot_mode_roam, false, true);
    } else if (task.kind == _bot_task_stand && task_inside) {
        offer(_intent_objective, task.kind, asked, brain.task_spot,
            6.6f + (carried ? 2.2f : 0.0f) + (objective_focus ? 1.4f : 0.0f) + (interaction ? 2.0f : 0.0f), _bot_mode_hold, true, true);
    }
    const bool escorts = !posts && task.kind == _bot_task_escort && task.has_dest;
    const bool guards = task.kind == _bot_task_guard && (task.key == k_order_task_key || team_post(duty));
    const float boundary = escorts ? (task.directed ? 2.0f : 3.0f) : task.radius + 1.0f;
    const bool return_now = post_return_update(brain.post_return, escorts || guards ? task.kind : 0, task.key,
        task.object_index, boundary, task_dist);
    if ((escorts || guards) && return_now) {
        float worth;
        if (escorts)
            worth = (task.weight >= 2 ? 7.0f : 5.4f) + (task.directed && task_dist > 7.0f ? 1.8f : 0.0f);
        else
            worth = (task_dist > 8.0f ? 7.6f : 6.4f) +
                (duty == _dir_help || duty == _dir_cutoff || duty == _dir_cover || duty == _dir_search ? 0.8f : 0.0f);
        offer(_intent_objective, task.kind, asked, task.pos, worth, _bot_mode_roam, false, true);
    }
    // A teammate it has said yes to.
    if (reasoning_answer.assist) {
        const int mate = reasoning_answer.signal.peer;
        offer(_intent_support, 0, mate, g_reason_read[mate].position, reasoning_answer.assist_score, _bot_mode_roam, false, false);
    }
    // A job that would help the side. Once there it stays: to watch, or to have looked.
    if (can_coach && (splits || posts || task.kind == _bot_task_none ||
        (task.kind == _bot_task_guard && task.weight == 1 && !task.shy))) {
        const bool there = vec_dist_sq(my_pos, job.target) < 2.25f;
        offer(_intent_coach, job.role, job.role * 64L + job.slot, job.target, job_worth(),
            there ? _bot_mode_hold : _bot_mode_roam, there, false);
    }
    // A weapon or equipment.
    if (want_pickup && (!(escorts || guards) || primary_empty ||
        post_allows_detour(return_now, boundary, vec_dist(task.pos, pickup_pos)))) {
        const float worth = primary_empty ? 8.4f : pickup_detour ?
            3.4f + brain.pickup_value * 1.55f + (brain.pickup_is_powerup ? 0.6f : 0.0f) : 2.3f + brain.pickup_value;
        offer(_intent_pickup, primary_empty ? 1 : 2, brain.pickup_since_tick, pickup_pos, worth, _bot_mode_roam, false, false);
    }
    // A dot on the tracker near enough to go and find. (The one it was after anyway: see keep_errand.)
    const bool dot = brain.radar_player != NONE && !best_enemy_unit && !retreating && cur_shield > 0.5f &&
        brain.radar_node >= 0 && brain.radar_node < g_nav.count && !(task.shy || (task_roam && !game_post_allows(task, brain.radar_pos)));
    if (dot) {
        const float reach = 3.6f + 4.6f * (1.0f - brain.positional), away = vec_dist_2d(my_pos, brain.radar_pos);
        if (brain.radar_hunting || away < reach)
            offer(_intent_chase, 1, brain.radar_player, g_nav.nodes[brain.radar_node].pos, 3.9f, _bot_mode_chase, false, false);
    } else {
        brain.radar_hunting = false;
    }
    // Out of sight beside the spot it was fighting from: back to it, and watch where he was for a couple of seconds.
    if (stand.set && !best_enemy_unit && !retreating && !in_vehicle && !brain.last_known_enemy_weak &&
        plan_player_alive((int)(stand.enemy & 15))) {
        if (stand.watch_tick == 0)
            stand.watch_tick = now_tick;
        if (now_tick - stand.watch_tick > 60 + (long)(45.0f * (temper.patient > 0.0f ? temper.patient : 0.0f)))
            stand_drop(stand, (int)player_absolute_index, now_tick, _stand_gone, 0);
        else
            offer(_intent_hold, -2, stand.enemy, stand.fire, 5.4f - 0.9f * temper.bold, _bot_mode_hold,
                vec_dist_2d(my_pos, stand.fire) < 0.7f, false);
    } else {
        stand.watch_tick = 0;
    }
    return n;
}

// Walking or watching over its own ground, or its post: the thing to do when there is nothing better.
s_offer s_bot_now::ground_offer()
{
    const bool holds = now_tick < brain.hold_until_tick && brain.hold_node >= 0 && brain.hold_node < g_nav.count;
    float worth = 2.0f + (task_roam ? 1.0f : 0.0f);
    if (holds) {
        worth = 2.6f + 0.95f * brain.positional + (task_roam ? 0.7f : 0.0f) + 0.4f * (temper.patient > 0.0f ? temper.patient : 0.0f) +
            (brain.settle_recharge ? 1.5f : 0.0f);
        if (g_nav.vantage_ready && g_nav.nodes[brain.hold_node].vantage >= g_nav.vantage_good * 0.75f)
            worth += 0.75f;
    }
    return { _intent_roam, 0, 0, holds ? brain.hold_spot : my_pos, worth, holds ? _bot_mode_hold : _bot_mode_roam, holds, false };
}

// What it finds by thinking about it: after somebody, to a teammate's fight, to gunfire, to a power weapon, and what to do
// with the ground it has just fought over.
int s_bot_now::far_offers(s_offer *o, int n, int room, const s_plan_ctx &pc, s_plan_find *found, bool after_fight)
{
    if (!pc.objective_first) {
        plan_offers(brain, pc, temper, [&](int kind, float worth, int player, int mate, const real_point3d &pos, long as_of, int node) {
            if (n >= room || !plan_task_allows(pc, pos))
                return;
            const bool after = kind == _plan_hunt || kind == _plan_support;
            found[n] = { player, mate, node, as_of };
            o[n++] = { _intent_plan, kind, kind * 64L + player, pos, worth + 1.7f + (kind == _plan_relocate ? 1.9f : 0.0f),
                after ? _bot_mode_chase : _bot_mode_roam, false, false, after || kind == _plan_push ? as_of : 0 };
        });
    }
    if (after_fight && !carried && !in_vehicle && !interaction && !task_inside && !(task_goto && task.weight >= 2)) {
        // Hurt: out of sight of where he went until the shield is back.
        if (can_recharge && cur_shield < 0.5f - 0.18f * temper.bold && !brain.last_known_enemy_weak && n < room)
            o[n++] = { _intent_roam, 1, 1, my_pos, 6.2f, _bot_mode_hold, true, false };
        // Won some ground: a patient one stays on it a while and watches the way he went.
        else if (task.kind == _bot_task_none && temper.patient > 0.05f && !brain.last_known_enemy_weak && n < room)
            o[n++] = { _intent_roam, 2, 2, my_pos, 3.6f + 1.6f * temper.patient, _bot_mode_hold, true, false };
    }
    return n;
}

// Is what it is doing still on, and where has it got to? _look_none: yes.
int s_bot_now::keep_errand(s_choice &c, const s_offer *o, int n, const s_plan_ctx &pc, bool busy)
{
    s_errand &e = c.now;
    if (!e.kind)
        return _look_idle;
    if (e.kind == _intent_plan) {
        // The enemy it is after has turned up on the tracker: that is where he is.
        if (brain.plan_kind == _plan_hunt && brain.radar_player != NONE && (brain.radar_player & 0xFFFF) == brain.plan_player &&
            brain.radar_node >= 0 && brain.radar_node < g_nav.count &&
            vec_dist_2d(brain.plan_pos, g_nav.nodes[brain.radar_node].pos) > 2.0f) {
            brain.plan_pos = g_nav.nodes[brain.radar_node].pos;
            brain.plan_node = brain.radar_node;
            brain.plan_pos_tick = now_tick;
            brain.plan_stage = 1;
            brain.plan_best_dist = vec_dist(my_pos, brain.plan_pos);
            brain.plan_progress_tick = now_tick;
        }
        const bool hunted = brain.plan_kind == _plan_hunt;
        if (!plan_keep(brain, pc) && brain.plan_kind != _plan_none)
            plan_end(brain, pc, 3);
        if (brain.plan_kind == _plan_none) {
            if (hunted)
                brain.has_last_known_enemy = false;
            choice_shun(c, e, now_tick, now_tick + 300); // (been there. Not again unless there is news)
            return _look_done;
        }
        e.where = brain.plan_pos;
        e.stay = brain.plan_kind == _plan_control && vec_dist_2d(my_pos, brain.plan_pos) < 1.0f;
    } else if (e.kind == _intent_roam) {
        if (best_enemy_unit || running_to_cover || rush_big)
            return _look_none; // (nobody walks about in a fight)
        const bool holds = now_tick < brain.hold_until_tick && brain.hold_node >= 0;
        const int g = brain.goal_node;
        const bool there = g >= 0 && g < g_nav.count && vec_dist_2d(my_pos, g_nav.nodes[g].pos) < 1.8f &&
            fabsf(my_pos.z - g_nav.nodes[g].pos.z) < 1.0f;
        if (!holds && (g < 0 || g >= g_nav.count || (there && !brain.hold_on_arrival) || now_tick - brain.path_recalc_tick > 600))
            return _look_done;
        const s_offer ground = ground_offer();
        e.worth = ground.worth;
        e.stay = ground.stay;
        e.where = holds ? brain.hold_spot : g_nav.nodes[g].pos;
    } else {
        int i = 0;
        while (i < n && !offer_same(o[i], e))
            i++;
        if (i < n) {
            static_cast<s_offer &>(e) = o[i];
        } else if (e.kind == _intent_coach && !carried) {
            // (The team has thought of somewhere better since. It was on its way here: it has its look first.)
            e.stay = vec_dist_sq(my_pos, e.where) < 2.25f;
            e.mode = e.stay ? _bot_mode_hold : _bot_mode_roam;
        } else {
            return _look_done;
        }
        // Had its look round: that corner is quiet. (A lookout stays as long as the team wants one there.)
        if (e.kind == _intent_coach && e.stay && e.sub != _dir_watch && now_tick - e.progress > 90) {
            choice_shun(c, e, now_tick, now_tick + 450);
            return _look_done;
        }
    }
    const bool waiting = busy || now_tick < brain.regroup_until_tick || now_tick < brain.motion.response.wait_until ||
        brain.leap_kind == _nav_special_lift || (e.stay && (e.kind != _intent_coach || e.sub == _dir_watch));
    if (e.kind == _intent_roam || choice_gets_on(e, my_pos, waiting, brain.route_state == 3, now_tick))
        return _look_none;
    if (e.must) {
        // It has to get there: another way, then.
        e.failures++;
        brain.route_tick = 0;
        return _look_none;
    }
    choice_shun(c, e, now_tick, now_tick + 450);
    return _look_hopeless;
}

// An enemy in view while it has something to do: goes on with it, and shoots on the way? Decided for a second at a time.
bool s_bot_now::passes_by(s_choice &c)
{
    const s_errand &e = c.now;
    bool pass = false;
    switch (e.kind) {
    case _intent_objective:
        pass = task_goto ? want_task_through :
            task_inside ? carried || interaction || (objective_focus && best_enemy_dist > 5.5f) : best_enemy_dist > 6.0f && !recently_hit;
        break;
    case _intent_support:
        pass = best_enemy_dist > 8.0f && !recently_hit;
        break;
    case _intent_pickup:
        pass = primary_empty ? best_enemy_dist > 5.5f : not_worth_it;
        break;
    case _intent_coach:
    case _intent_plan:
        pass = not_worth_it;
        break;
    }
    const bool settled_on = c.contact == best_enemy_handle && now_tick < c.contact_until && !took_damage && best_enemy_dist > 5.5f &&
        !finish_runup;
    if (settled_on && pass != c.passing && e.kind)
        return c.passing;
    if (!settled_on || pass != c.passing)
        c.contact_until = now_tick + 30;
    c.contact = best_enemy_handle;
    c.passing = pass;
    return pass;
}

// What kind of way it goes about it (the route's leanings: mp_bots_step_route.inl).
int s_bot_now::manner(const s_errand &e) const
{
    if (e.failures)
        return e.failures == 1 ? mt_flank : mt_reposition;
    if (carried || interaction || close_clock)
        return mt_secure;
    if (e.kind == _intent_plan)
        return e.sub == _plan_support ? mt_screen : e.sub == _plan_control ? mt_secure : e.sub == _plan_relocate ? mt_reposition : mt_search;
    if (e.kind != _intent_objective)
        return mt_advance;
    if (task_inside || task.kind == _bot_task_guard)
        return mt_guard;
    if (task.kind == _bot_task_hunt)
        return mt_intercept;
    if (task.kind == _bot_task_escort)
        return mt_screen;
    const float risk = my_place >= 0 ? g_pic_threat[squad_slot][my_place] : 0.0f;
    const bool wide = duty == _dir_flank || duty == _dir_cutoff || (task.advice & ba_lane);
    return wide || (task_dist > 6.0f && (reasoning_answer.split_with >= 0 || risk + 0.5f * temper.flank > 0.55f)) ? mt_flank : mt_advance;
}

// Looks at everything there is to do and settles on one.
void s_bot_now::look_again(s_choice &c, int why, s_offer *o, int n, const s_plan_ctx &pc)
{
    enum { ROOM = 32 };
    s_plan_find found[ROOM];
    float lean[ROOM], values[ROOM];
    const s_errand was = c.now;
    const bool calm = !best_enemy_unit && !retreating;
    choice_looked(c, o, n, now_tick);
    if (calm)
        n = far_offers(o, n, ROOM - 2, pc, found, why == _look_fight_over || lost_target_now);
    if (g_nav.count > 0)
        o[n++] = ground_offer();
    // (What it is doing is always one of them, though nobody would come up with it again now.)
    bool there = !was.kind;
    for (int i = 0; i < n && !there; i++)
        there = offer_same(was, o[i]);
    if (!there)
        o[n++] = was;
    for (int i = 0; i < n; i++) {
        s_bot_intent_cand like = {};
        like.kind = o[i].kind;
        like.sub_id = o[i].sub;
        like.emergency = o[i].worth >= 8.0f;
        lean[i] = bot_intent_leaning(temper, like);
    }
    int node = -1;
    int won = -1;
    while (true) {
        won = choice_pick(c, o, n, lean, my_pos, my_unit->object.translational_velocity, temper.patient, now_tick, values);
        if (won < 0)
            break;
        s_offer &w = o[won];
        if (c.now.kind && offer_same(c.now, w))
            break; // (goes on)
        node = -1;
        bool possible = true;
        if (w.kind == _intent_plan) {
            node = found[won].node;
            possible = plan_where(brain, pc, temper, w.sub, found[won].player, found[won].mate, w.where, &node);
        } else if (w.kind == _intent_roam && w.sub) {
            node = bot_pick_settle_node(my_pos, brain.last_known_enemy_pos, w.sub == 2);
            possible = node >= 0;
        }
        if (possible)
            break;
        w.worth = k_choice_unavailable; // (nowhere to do it from)
    }
    if (record) {
        for (int i = 0; i < n && record->candidate_count < 13; i++)
            record->options[record->candidate_count++] = { o[i].kind, o[i].worth, lean[i], values[i] };
    }
    if (won < 0) {
        c.now.kind = _intent_none;
        return;
    }
    const s_offer &w = o[won];
    const bool same = was.kind && offer_same(was, w);
    if (was.kind == _intent_plan && brain.plan_kind != _plan_none && !same)
        plan_end(brain, pc, 4);
    if (!same) {
        brain.route_tick = 0;
        brain.radar_hunting = w.kind == _intent_chase;
    }
    if (w.kind == _intent_plan) {
        if (!same)
            plan_start(brain, pc, w.sub, found[won].player, found[won].mate, w.where, found[won].as_of, node);
        o[won].where = brain.plan_pos;
    } else if (w.kind == _intent_roam) {
        if (w.sub) {
            brain.hold_node = node;
            brain.hold_spot = g_nav.nodes[node].pos;
            brain.hold_until_tick = now_tick + (w.sub == 1 ? 270 : (long)(180.0f * (1.0f + 0.6f * temper.patient)));
            brain.hold_shift_tick = now_tick + 75;
            brain.watch_next_tick = 0;
            brain.hold_on_arrival = false;
            brain.settle_recharge = w.sub == 1;
            o[won].where = brain.hold_spot;
        }
    } else if (!same && !task_roam) {
        brain.hold_until_tick = 0;
        brain.hold_on_arrival = false;
        brain.goal_node = -1;
    }
    choice_take(c, w, my_pos, now_tick, temper.patient);
    if (w.kind == _intent_roam)
        c.now.sub = c.now.key = 0; // (whatever it stopped for, from here on it is its own ground)
    if (!same) {
        tele_event(now_tick, player_absolute_index, "errand", w.kind * 10 + (w.kind == _intent_plan ? w.sub : 0), why);
        // (A change of mind: what it was doing was still there to be done.)
        if (was.kind && was.kind != _intent_roam && why >= _look_fight_over)
            tele_event(now_tick, player_absolute_index, "mind", was.kind, w.kind);
    }
}

void s_bot_now::decide()
{
    likes_high_ground = !bot_ab_off(player_absolute_index, _bot_ab_high_ground);
    nav_target = my_pos;
    has_nav_target = holding = to_fight_spot = approach_by_route = task_through = false;
    has_action_spot = radar_hunt = false;
    mode = _bot_mode_roam;
    intent_kind = _intent_none;
    s_choice &c = choice();
    horizon.method = c.now.kind ? manner(c.now) : mt_none;
    horizon.failures = c.now.failures;
    if (brain.settle_recharge && (!can_recharge || cur_shield >= 0.80f || best_enemy_unit || retreating)) {
        brain.settle_recharge = false;
        brain.hold_until_tick = now_tick;
    }
    fight_where();
    shift_spot();
    weigh_contact();
    start_record();
    // Behind in the fight but with him nearly down, or right on top of it: turning its back is worse than going on.
    if (running_to_cover && best_enemy_unit && reasoning_answer.cover_delta < 0.0f && (enemy_weak || best_enemy_dist < 5.5f))
        running_to_cover = false;

    s_offer offers[32];
    const int n = standing_offers(offers);
    const bool heard = !best_enemy_unit && now_tick >= brain.no_route_until_tick && find_nearest_action_spot(my_pos,
        player_absolute_index, now_tick, 28.0f, now_tick < brain.answered_until_tick ? &brain.answered_pos : 0, &heard_at);
    s_plan_ctx pc = plan_view(heard, heard_at);
    pc.preferred = _plan_none;
    const bool body = running_to_cover || rush_big;
    int why = keep_errand(c, offers, n, pc, body || (best_enemy_unit && !c.passing));
    if (why > _look_idle) {
        if (c.now.kind == _intent_plan && brain.plan_kind != _plan_none)
            plan_end(brain, pc, 2);
        c.now.kind = _intent_none;
    }
    if (body || best_enemy_unit) {
        // (In a fight only what is asked of it is looked at: whether the fight is the thing to stop for goes by that.)
        if (why || choice_better(c, offers, n, now_tick))
            look_again(c, why ? why : _look_better, offers, n, pc);
    }
    if (body || (best_enemy_unit && !passes_by(c))) {
        if (!c.busy) {
            c.busy = true;
            c.busy_since = now_tick;
        }
        has_nav_target = true;
        if (running_to_cover) {
            intent_kind = _intent_cover;
            nav_target = brain.cover_pos;
            mode = _bot_mode_retreat;
        } else if (rush_big) {
            brain.fight_spot_node = -1;
            intent_kind = _intent_board;
            nav_target = brain.big_pos;
            mode = _bot_mode_engage;
            approach_by_route = true;
        } else {
            intent_kind = _intent_engage;
            nav_target = engage_target;
            mode = retreating ? _bot_mode_retreat : _bot_mode_engage;
            approach_by_route = engage_approach_route;
            to_fight_spot = engage_to_fight_spot;
        }
    } else {
        if (c.busy) {
            c.busy = false;
            if (now_tick - c.busy_since >= 12) { // (less is a glimpse of somebody, not a fight)
                brain.task_tick = now_tick;
                if (!why)
                    why = _look_fight_over;
            }
        }
        if (!best_enemy_unit) {
            if (!why && now_tick >= c.now.review)
                why = _look_review;
            if (!why && choice_better(c, offers, n, now_tick))
                why = _look_better;
            if (why)
                look_again(c, why, offers, n, pc);
        }
        follow(c);
    }
    if (best_enemy_unit && task_inside && task.kind == _bot_task_stand) {
        to_fight_spot = approach_by_route = false;
        brain.fight_spot_node = -1;
    }
    publish_choice(c);
}

// Gets on with it.
void s_bot_now::follow(s_choice &c)
{
    const s_errand &e = c.now;
    if (!e.kind)
        return;
    intent_kind = e.kind;
    nav_target = e.where;
    has_nav_target = true;
    holding = e.stay;
    mode = e.mode;
    task_through = best_enemy_unit != 0;
    if (task_through) {
        brain.fight_spot_node = -1;
        if (!holding)
            mode = _bot_mode_engage;
    }
    if (e.kind == _intent_roam) {
        patrol();
        has_nav_target = roam_ready;
        nav_target = roam_target;
        holding = roam_is_hold;
        mode = holding ? _bot_mode_hold : _bot_mode_roam;
        if (holding)
            intent_kind = _intent_hold;
    } else if (e.kind == _intent_plan) {
        pad_in_reach();
    } else if (e.kind == _intent_chase) {
        radar_hunt = true;
    } else if (e.kind == _intent_coach) {
        g_director_live.followed[squad_slot] = now_tick;
    }
}

// What it is doing, for its teammates and the logs.
void s_bot_now::publish_choice(const s_choice &c)
{
    s_bot_intent_state &s = bot_intent_get(squad_slot, me->unit_index, now_tick);
    if (s.cur_kind != intent_kind || vec_dist_sq(s.cur_pos, nav_target) > 20.0f)
        s.commit_tick = now_tick;
    s.cur_kind = intent_kind;
    s.cur_sub_id = c.now.sub;
    s.cur_pos = intent_kind == _intent_objective ? task.pos : nav_target;
    s.cur_mode = mode;
    s.cur_holding = holding;
    s.last_carried = carried != 0;
    s.last_task_kind = task.kind;
    horizon.task = task.kind;
    horizon.key = task.key;
    horizon.action = intent_kind;
    if (reasoning)
        reason_publish(squad_slot, reasoning_answer, intent_kind, intent_kind, now_tick, true);
}
