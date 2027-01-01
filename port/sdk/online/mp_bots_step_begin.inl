// Part of mp_bots.cpp, a step of a bot's turn (mp_bots_now.inl). Is it alive, what is in its hands, how hurt is it.
bool s_bot_now::begin()
{
    if (!my_unit) {
        if (brain.alive) {
            brain.alive = false;
            long killer = (now_tick - brain.last_damage_tick <= 90) ? brain.last_attacker_abs : NONE;
            // (Killed outright, by a sword, a rocket or a head shot, the bot never had a tick alive and hurt to
            // note who did it. The body the game leaves behind still says.)
            if (me->dead_unit_index != NONE) {
                unit_datum *body = (unit_datum *)object_try_and_get_unsafe_and_verify_type(me->dead_unit_index, _object_mask_unit);
                if (body && body->object.damage_owner.damage_owner_player_index != NONE) {
                    long owner_abs = body->object.damage_owner.damage_owner_player_index & 0xFFFF;
                    player_datum *by = (owner_abs < 16) ? (player_datum *)datum_try_and_get_absolute(players, owner_abs) : 0;
                    if (by && by != me && (!game_engine_has_teams() ||
                        by->configuration.host.team_index != me->configuration.host.team_index))
                    {
                        killer = owner_abs;
                    }
                }
            }
            if (brain.travel_trace.active)
                travel_finish(brain, now_tick, player_absolute_index, "traveldeath");
            tele_event(now_tick, player_absolute_index, "death", killer, brain.mode);
            bot_char_note_death((int)player_absolute_index, killer != NONE ? (int)(killer & 15) : -1, now_tick);
            if (killer != NONE && g_obj_players[killer & 15].bot)
                bot_char_note_kill((int)(killer & 15), (int)player_absolute_index, now_tick);
            if (killer != NONE) {
                danger_note(bot_know_side(player_absolute_index), brain.last_pos, 1.0f);
                // ... and for itself: the same part of the map again is a way that is not working.
                int alike = bot_adapt_note_death((int)player_absolute_index, brain.last_pos, now_tick);
                if (alike > 0)
                    tele_event(now_tick, player_absolute_index, "adapt", alike, brain.mode);
            }
            // Nobody killed it and it had been in the air a second or more, well below where it left the ground:
            // it fell. Remember the place.
            if (killer == NONE && now_tick - brain.ground_tick > 30 && now_tick - brain.ground_tick < 300 &&
                brain.ground_pos.z - brain.last_pos.z > 2.5f)
            {
                float fx = brain.last_pos.x - brain.ground_pos.x, fy = brain.last_pos.y - brain.ground_pos.y;
                float fl = sqrtf(fx * fx + fy * fy);
                if (fl > 0.3f) {
                    int slot = g_nav.fall_count % 16;
                    g_nav.fall_pos[slot] = brain.ground_pos;
                    g_nav.fall_dx[slot] = fx / fl;
                    g_nav.fall_dy[slot] = fy / fl;
                    g_nav.fall_count++;
                    g_map_memory.dirty = true;
                    bot_telemetry_note_fall(brain.ground_pos);
                    auto &history=g_record_history[player_absolute_index & 15];
                    if (bot_play_log_on() && history.active && history.epoch==g_record_epoch &&
                        now_tick>history.last_tick && now_tick-history.last_tick<=3) {
                        // End marker only. No new movement sample exists after death.
                        auto end=history.ring[(history.next+90)%91];
                        end.tick=now_tick;
                        end.reasons=32;
                        end.bookmark=0;
                        end.state=0;
                        record_push(history,end,record_write);
                    }
                }
            }
            if (bot_tele_on()) {
                char line[224];
                csnzprintf(line, sizeof(line), "botsim F t=%ld p=%ld x=%d y=%d z=%d gx=%d gy=%d gz=%d air=%ld br=%d jr=%d jt=%ld k=%ld dr=%d nk=%d\n",
                    now_tick, player_absolute_index, (int)(brain.last_pos.x * 100.0f), (int)(brain.last_pos.y * 100.0f),
                    (int)(brain.last_pos.z * 100.0f), (int)(brain.ground_pos.x * 100.0f),
                    (int)(brain.ground_pos.y * 100.0f), (int)(brain.ground_pos.z * 100.0f),
                    now_tick - brain.ground_tick, brain.ground_branch, brain.last_jump_reason,
                    now_tick - brain.last_jump_tick, killer, (int)brain.dbg_ground_drop, (int)brain.dbg_ground_known);
                bot_tele_out(line);
            }
        }
        return over(false);
    }

    dt = game_time_globals ? game_time_globals->tick_length : (1.0f / 30.0f);
    if (dt <= 0.001f || dt > 0.25f)
        dt = 1.0f / 30.0f;

    if (!brain.alive || brain.last_unit_index != me->unit_index || now_tick < brain.last_tick) {
        memset(&brain, 0, sizeof(brain));
        brain.alive = true;
        brain.last_unit_index = me->unit_index;
        brain.target_player_index = NONE;
        brain.recent_target_player_index = NONE;
        brain.last_attacker_abs = NONE;
        brain.hurt_by = NONE;
        brain.hazard_object = NONE;
        brain.radar_player = NONE;
        brain.radar_ignore_player = NONE;
        brain.answered_until_tick = 0;
        brain.radar_node = -1;
        brain.goal_node = -1;
        brain.next_node = -1;
        brain.route_step_node = -1;
        brain.route_from_node = -1;
        brain.cover_node = -1;
        brain.hold_node = -1;
        brain.fight_spot_node = -1;
        brain.veh_want = NONE;
        brain.veh_in = NONE;
        brain.veh_shun = NONE;
        brain.veh_air_state = 0;
        brain.veh_air_tick = 0;
        brain.veh_air_goal_tick = 0;
        brain.veh_sec_cd_tick = 0;
        brain.veh_human_wait_tick = 0;
        brain.veh_board_start_tick = 0;
        brain.veh_board_grenades = 0;
        brain.veh_flip = NONE;
        brain.veh_goal_node = -1;
        brain.plan_player = -1;
        brain.plan_mate = -1;
        brain.plan_node = -1;
        brain.control_pad_idx = -1;
        brain.wake_tick = now_tick + (sim_journey_enabled() ? 0 : bot_wake_ticks(player_absolute_index));
        brain.spawn_tick = brain.wake_tick;
        brain.regroup_until_tick = 0;
        brain.regroup_cd_tick = 0;
        brain.lane_node = -1;
        brain.lane_until_tick = 0;
        brain.juggle_drop_tick = 0;
        brain.juggle_next_tick = now_tick + 30;
        brain.juggle_regrab_until = 0;
        brain.oddball_drop_until = 0;
        brain.stuck_last_step = -1;
        for (int u = 0; u < 8; u++)
            brain.unreach_node[u] = -1;
        brain.last_damage_tick = now_tick - 100000;
        brain.retreat_started_tick = now_tick - 100000;
        brain.strafe_dir = (bot_rand() & 1) ? 1 : -1;
        brain.strafe_active = true;
        brain.strafe_style = (int)(bot_rand() % 3u);
        brain.stuck_check_pos = my_unit->object.relative_position;
        brain.stuck_check_tick = now_tick;
        brain.tele_last_pos = my_unit->object.relative_position;
        brain.last_shield = my_unit->object.shield_vitality;
        brain.last_body = my_unit->object.body_vitality;
        // Each bot keeps its own taste for taking and holding positions (0.25 roamer .. 0.9 position player).
        long style_seed = port_is_virtual_bot_player_id(&me->player_identifier)
            ? (long)me->player_identifier.identifier[4] : player_absolute_index;
        brain.positional = 0.25f + 0.65f * (float)((style_seed * 37 + 11) % 100) / 100.0f;
        brain.lone = (float)((style_seed * 53 + 29) % 100) / 100.0f;
        if (!bot_ab_off(player_absolute_index, k_bot_ab_character)) {
            // (Its character's, as they stand at the start of this life: mood moves them a little.)
            s_bot_temper born;
            bot_char_temper((int)player_absolute_index, &born);
            brain.positional = 0.575f + 0.325f * born.patient;
            brain.lone = 0.5f - 0.5f * born.team;
            // The way it moves in a fight is a habit: its own way two times in three.
            if (bot_rand_float() < 0.66f)
                brain.strafe_style = g_char[player_absolute_index & 15].strafe_habit;
        }
        g_bot_lives[player_absolute_index & 15]++;
        g_route_stamp[player_absolute_index & 15] = 0;
        // Initialize facing from current unit aiming vector.
        float fx = my_unit->unit.aiming_vector.i;
        float fy = my_unit->unit.aiming_vector.j;
        float fz = my_unit->unit.aiming_vector.k;
        float horiz = sqrtf(fx * fx + fy * fy);
        brain.yaw = (horiz > 0.001f) ? wrap_yaw(atan2f(fy, fx)) : 0.0f;
        brain.pitch = clampf(atan2f(fz, horiz > 0.001f ? horiz : 1.0f), -1.35f, 1.35f);
        brain.angles_initialized = true;
        if (bot_log_enabled()) {
            char line[128];
            csnzprintf(line, sizeof(line), "mp-bots: spawned slot=%ld unit=0x%08lx nav=%d\n",
                player_absolute_index, (unsigned long)me->unit_index, g_nav.count);
            bot_log(line);
        }
        tele_event(now_tick, player_absolute_index, "spawn", 0, 0);
        brain.still_tick = now_tick;
    }
    brain.last_tick = now_tick;
    brain.difficulty = resolve_bot_difficulty(player_absolute_index, me->player_identifier);
    brain.skill_tier = brain.difficulty != _bot_difficulty_auto ? k_bot_difficulty_tier[brain.difficulty]
                                             : resolve_bot_skill_tier(player_absolute_index, me->player_identifier);
    bot_log_difficulty(player_absolute_index, me, brain.difficulty, brain.skill_tier);
    if (now_tick < brain.wake_tick) {
        action->control_context = 1;
        action->control_context_identifier = (unsigned long)(my_unit->unit.control_context_identifier & 0xFu);
        action->desired_facing_angles.yaw = brain.yaw;
        action->desired_facing_angles.pitch = brain.pitch;
        action->desired_weapon_set = my_unit->unit.desired_weapon_set;
        action->desired_grenade_index = my_unit->unit.desired_grenade_index;
        action->desired_zoom_level = -1;
        return over(true);
    }
    // Its leanings as they stand this tick (all zero with the experiment off).
    bot_char_settle(g_char[player_absolute_index & 15], now_tick);
    g_char[player_absolute_index & 15].urgency = clampf(world_urgency(g_obj_players[player_absolute_index & 15].side), 0.0f, 1.0f);
    bot_char_temper((int)player_absolute_index, &temper);
    g_bot_weapon_taste = temper.reach;
    // Its tier's habits, bent a little its own way: how much it jumps and ducks in a fight, how free it is with
    // grenades. (What its hands can do, how fast it turns and reacts, is the tier's and nobody's to bend, except by
    // Bot Difficulty, which moves Easy and Legendary bots past their tier: bot_difficulty_bend.)
    skill = k_skill_profiles[brain.skill_tier];
    bot_difficulty_bend(skill, brain.difficulty);
    skill.jump_combat_chance = clampf(skill.jump_combat_chance * (1.0f + 0.40f * temper.flair), 0.0f, 1.0f);
    skill.crouch_strafe_chance = clampf(skill.crouch_strafe_chance * (1.0f + 0.40f * temper.flair), 0.0f, 1.0f);
    skill.grenade_chance = clampf(skill.grenade_chance * (1.0f + 0.25f * temper.bold), 0.0f, 1.0f);

    my_pos = my_unit->object.relative_position;
    in_vehicle = (my_unit->object.parent_object_index != NONE && my_unit->unit.parent_seat_index != NONE);
    // (Riding in something, the unit's own position is measured from the seat: where it is in the world is asked for.)
    if (my_unit->object.parent_object_index != NONE)
        object_get_origin(me->unit_index, &my_pos);
    my_eye = my_pos;
    my_eye.z += 0.52f; // Spartan eye height (~5.2 ft = 0.52 world units)
    sensing_yaw = brain.yaw; sensing_pitch = brain.pitch;

    // Inspect held primary weapon.
    primary_weapon_index = NONE;
    cur_wslot = my_unit->unit.current_weapon_set.weapon_indices[0];
    if (cur_wslot >= 0 && cur_wslot < 4)
        primary_weapon_index = my_unit->unit.weapon_object_indices[cur_wslot];
    primary_weapon = (primary_weapon_index != NONE)
        ? (weapon_datum *)object_try_and_get_unsafe_and_verify_type(primary_weapon_index, _object_mask_weapon)
        : 0;
    holding_melee_only = (primary_weapon_index != NONE && weapon_is_melee_only(primary_weapon_index));
    short mag_loaded = primary_weapon ? primary_weapon->magazines[0].rounds_loaded : 1;
    short mag_reserve = primary_weapon ? primary_weapon->magazines[0].rounds_inventory : 0;
    weapon_age = primary_weapon ? primary_weapon->age : 0.0f;
    weapon_heat = primary_weapon ? primary_weapon->heat : 0.0f;
    primary_empty = (primary_weapon && !holding_melee_only && mag_loaded <= 0 && mag_reserve <= 0 && weapon_age >= 0.99f);
    needs_reload = (primary_weapon && !holding_melee_only && mag_loaded <= 0 && mag_reserve > 0);
    low_mag = (primary_weapon && !holding_melee_only && mag_loaded > 0 && mag_loaded <= 4 && mag_reserve > 0);
    can_zoom_wep = unit_can_zoom(me->unit_index);
    primary_def_index = primary_weapon ? ((const object_datum *)primary_weapon)->definition_index : NONE;
    // Single source of truth for the held weapon and secondary weapon (from their tags via bot_weapon_use).
    weapon_sense = !bot_ab_off(player_absolute_index, _bot_ab_weapon_sense);
    grenade_sense = !bot_ab_off(player_absolute_index, _bot_ab_grenade_sense);
    melee_sense = !bot_ab_off(player_absolute_index, _bot_ab_melee_sense);
    bot_weapon_use(primary_def_index, holding_melee_only, &wep_use);
    // The sword's lunge as the game gives it (biped_melee_target_parameters_in_range): 1.6 wu between the two players'
    // edges, which is a little under 2 between their middles, and the target close to the crosshair at that
    // distance (within 4 degrees at the far end, 20 at 1 wu). The tag's aim-assist range, 2.5, is not it.
    blade_sense = (holding_melee_only && wep_use.melee_class == _bot_melee_sword &&
        !bot_ab_off(player_absolute_index, _bot_ab_blade));
    if (blade_sense) {
        wep_use.melee_lunge = 1.85f;
        wep_use.full = 1.55f;
        wep_use.reach = 1.85f;
        wep_use.unscoped_reach = 1.85f;
    }
    scoped_wep = wep_use.scoped;
    wep_reach = wep_use.valid ? wep_use.reach : 9.0f;
    wep_ideal = wep_use.valid ? wep_use.ideal : 3.4f;
    // (Each bot's own: one that likes its distance stands off a fifth further than the weapon's best, a brawler
    // comes that much nearer. Never past what the weapon reaches, and a sword is a sword.)
    if (wep_use.valid && !wep_use.melee_only) {
        wep_ideal *= clampf(1.0f + 0.22f * temper.reach - 0.10f * temper.bold, 0.72f, 1.30f);
        if (wep_ideal > wep_reach * 0.85f)
            wep_ideal = wep_reach * 0.85f;
    }
    other_wslot = -1;
    other_def_index = NONE;
    other_has_shots = false;
    carried_count = 0;
    for (short ws = 0; ws < 4; ws++) {
        long wi = my_unit->unit.weapon_object_indices[ws];
        if (wi == NONE)
            continue;
        const weapon_datum *ow = (const weapon_datum *)object_try_and_get_unsafe_and_verify_type(wi, _object_mask_weapon);
        if (!ow)
            continue;
        carried_count++;
        if (ws == cur_wslot || other_wslot >= 0)
            continue;
        other_wslot = ws;
        other_def_index = ((const object_datum *)ow)->definition_index;
        bool other_melee = weapon_is_melee_only(wi);
        other_has_shots = other_melee || bot_weapon_has_shots(ow);
        bot_weapon_use(other_def_index, other_melee, &other_use);
    }
    if (other_wslot < 0)
        bot_weapon_use(NONE, false, &other_use);
    if (bot_tele_on() && primary_def_index != NONE) {
        static long logged[48];
        static int logged_count;
        long def_index = primary_def_index;
        bool seen = false;
        for (int i = 0; i < logged_count && !seen; i++)
            seen = (logged[i] == def_index);
        if (!seen && logged_count < 48) {
            logged[logged_count++] = def_index;
            const weapon_definition *wd = (const weapon_definition *)tag_get(0, def_index);
            if (wd) {
                char line[448];
                csnzprintf(line, sizeof(line), "botsim W def=%ld zooms=%d mag=%d..%d aa_angle=%d aa_range=%d aa_fall=%d mg_range=%d dev=%d melee=%d\n",
                    def_index & 0xFFFF, (int)wd->zoom_level_count, (int)(wd->zoom_magnification_minimum * 100.0f),
                    (int)(wd->zoom_magnification_maximum * 100.0f), (int)(wd->primary_autoaim_angle * 10000.0f),
                    (int)(wd->primary_autoaim_distance * 100.0f), (int)(wd->primary_autoaim_falloff_distance * 100.0f),
                    (int)(wd->magnetism_distance * 100.0f), (int)(wd->deviation_angle * 10000.0f), holding_melee_only ? 1 : 0);
                bot_tele_out(line);
                csnzprintf(line, sizeof(line), "botsim WU def=%ld full=%d reach=%d bare=%d ideal=%d power=%d value=%d dmg=%d rate=%d speed=%d auto=%d hs=%d expl=%d chg=%d mcls=%d scare=%d\n",
                    def_index & 0xFFFF, (int)(wep_use.full * 100.0f), (int)(wep_use.reach * 100.0f),
                    (int)(wep_use.unscoped_reach * 100.0f), (int)(wep_use.ideal * 100.0f), (int)(wep_use.power * 100.0f),
                    (int)(bot_weapon_value(wep_use) * 100.0f), (int)(wep_use.shot_damage * 10.0f),
                    (int)(wep_use.shots_a_second * 100.0f), (int)(wep_use.shot_speed * 10.0f), wep_use.automatic ? 1 : (wep_use.support ? 2 : 0),
                    wep_use.headshot_through_shields ? 2 : (wep_use.headshot_capable ? 1 : 0),
                    wep_use.explosive ? (int)(wep_use.splash_radius * 100.0f) : 0,
                    wep_use.charge_kind, wep_use.melee_class,
                    (int)(wd->scariness * 100.0f));
                bot_tele_out(line);
            }
        }
    }

    // Incoming damage: remember when and from whom, and turn toward them.
    cur_shield = my_unit->object.shield_vitality;
    // Applied traits can change mid-life. A zero reading alone says nothing about
    // whether waiting in cover can restore it.
    const auto *vitality = me->player_traits.get_shield_vitality_traits();
    can_recharge = vitality->get_maximum_shield_vitality() > 0.0f &&
        vitality->get_shield_recharge_rate_percentage() > 0.0f;
    cur_body = my_unit->object.body_vitality;
    // (As it knows them: a hit is answered a reaction time after it lands.)
    sense_own((int)player_absolute_index, &cur_shield, &cur_body);
    previous_shield = brain.last_shield;
    took_damage = (cur_shield < brain.last_shield - 0.02f || cur_body < brain.last_body - 0.02f);
    hurt_sense = !bot_ab_off(player_absolute_index, _bot_ab_hurt);
    if (cur_shield > 1.05f && brain.last_shield <= 1.05f)
        bot_control_note_pickup(g_obj_players[player_absolute_index & 15].side, my_pos, NONE, now_tick);
    float hurt_amount = (cur_shield < brain.last_shield ? brain.last_shield - cur_shield : 0.0f) +
        (cur_body < brain.last_body ? brain.last_body - cur_body : 0.0f);
    brain.last_shield = cur_shield;
    brain.last_body = cur_body;
    if (took_damage) {
        brain.last_damage_tick = now_tick;
        long attacker_abs = NONE;
        if (my_unit->object.damage_owner.damage_owner_player_index != NONE) {
            long owner_abs = my_unit->object.damage_owner.damage_owner_player_index & 0xFFFF;
            player_datum *attacker = (player_datum *)datum_try_and_get_absolute(players, owner_abs);
            // (A teammate's stray shot or grenade is an accident: nothing to turn on, run from or hunt down.)
            if (attacker && attacker != me && (!game_engine_has_teams() ||
                attacker->configuration.host.team_index != me->configuration.host.team_index))
            {
                attacker_abs = owner_abs;
                // Shot here: somewhere its side now knows to be under fire.
                danger_note(bot_know_side(player_absolute_index), my_pos, clampf(hurt_amount * 0.5f, 0.0f, 0.6f));
                object_datum *au = (attacker->unit_index != NONE)
                    ? (object_datum *)object_try_and_get_unsafe_and_verify_type(attacker->unit_index, _object_mask_unit)
                    : 0;
                if (au) {
                    // Fair directional damage indicator (matching Halo 3's HUD red wedge): approximate bearing with
                    // angular jitter + brief human reaction delay; NEVER snaps exact hidden 3D coordinates through
                    // walls or across the map into last_known_enemy_pos / chase_pos!
                    float raw_yaw = atan2f(au->relative_position.y - my_pos.y, au->relative_position.x - my_pos.x);
                    float jitter = bot_rand_signed() * (0.26f + 0.12f * (float)(3 - brain.skill_tier));
                    const float wedge = wrap_yaw(raw_yaw + jitter);
                    if (hurt_sense && hurt_same_way(brain.hurt_yaw, wedge, brain.hurt_turn_until_tick, now_tick)) {
                        // More of the same: already turning, or about to. Each one makes the direction a little surer.
                        brain.hurt_yaw = wrap_yaw(brain.hurt_yaw + 0.35f * angle_diff(brain.hurt_yaw, wedge));
                        if (brain.hurt_turn_until_tick < now_tick + 28)
                            brain.hurt_turn_until_tick = now_tick + 28;
                    } else {
                        brain.hurt_yaw = wedge;
                        long react = bot_react_ticks(player_absolute_index, brain.skill_tier, _bot_react_hurt,
                            2 + skill.reaction_ticks / 2, now_tick);
                        brain.hurt_react_tick = now_tick + react;
                        brain.hurt_turn_until_tick = now_tick + react + 28;
                    }
                    if (hurt_sense) {
                        // About where from: along the open line in the wedge, or the gunfire itself if that is near.
                        real_point3d heard_at;
                        const bool heard_him = hurt_heard(owner_abs, my_pos, now_tick, &heard_at);
                        hurt_locate(my_eye, &brain.hurt_yaw, heard_him ? &heard_at : 0, &brain.hurt_pos);
                        brain.threat_pos = brain.hurt_pos;
                    } else {
                    // Synthetic directional threat probe clamped at nearest wall along hurt_yaw (8..12 wu) for cover geometry.
                    real_vector3d dir_ray = { cosf(brain.hurt_yaw) * 11.0f, sinf(brain.hurt_yaw) * 11.0f, 0.0f };
                    float wt = 1.0f;
                    float probe_d = bot_ray_static(my_eye, dir_ray, &wt) ? clampf(wt * 11.0f, 2.5f, 11.0f) : 11.0f;
                    brain.threat_pos.x = my_pos.x + cosf(brain.hurt_yaw) * probe_d;
                    brain.threat_pos.y = my_pos.y + sinf(brain.hurt_yaw) * probe_d;
                    brain.threat_pos.z = my_pos.z;
                    brain.hurt_pos = brain.threat_pos;
                    }
                }
            }
        }
        brain.last_attacker_abs = attacker_abs;
    }
    recently_hit = (now_tick - brain.last_damage_tick) <= 45;
    return true;
}
