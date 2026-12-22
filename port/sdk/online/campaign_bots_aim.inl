// One way of looking about, aiming and turning, on foot and at a vehicle's gun alike.

static void campaign_look(const real_point3d &from, const real_point3d &to, float *yaw, float *pitch)
{
    *yaw = atan2f(to.y - from.y, to.x - from.x);
    *pitch = atan2f(to.z - from.z, dist2d(from, to));
}

// The hand's own unsteadiness: it wanders slowly, more on someone crossing its view and just after being hit.
static void bot_hand_move(s_bot_brain &brain, const s_bot_hand &hand, const real_vector3d &my_velocity, const unit_datum *enemy,
    const real_point3d &eye, long now, float dt)
{
    float amp = hand.steady;
    if (enemy) {
        const real_vector3d &ev = brain.track_vel[brain.track_head];
        const real_point3d &c = enemy->object.bounding_center;
        const real_vector3d line = { c.x - eye.x, c.y - eye.y, c.z - eye.z };
        const float line_len = sqrtf(line.i * line.i + line.j * line.j + line.k * line.k);
        if (line_len > 0.3f) {
            const real_vector3d rel = { ev.i - my_velocity.i, ev.j - my_velocity.j, ev.k - my_velocity.k };
            const float along = (rel.i * line.i + rel.j * line.j + rel.k * line.k) / line_len;
            const float across2 = rel.i * rel.i + rel.j * rel.j + rel.k * rel.k - along * along;
            amp += hand.track * clampf(sqrtf(across2 > 0.0f ? across2 : 0.0f) / line_len, 0.0f, 0.5f);
        }
    }
    const long hurt_age = now - brain.last_hurt_tick;
    if (hurt_age >= 0 && hurt_age < 15)
        amp += hand.hurt * (1.0f - (float)hurt_age / 15.0f);
    brain.hand_amp += (amp - brain.hand_amp) * clampf(dt * 5.0f, 0.0f, 1.0f);
    if (now >= brain.hand_next_tick) {
        brain.hand_goal_yaw = bot_bell();
        brain.hand_goal_pitch = bot_bell();
        brain.hand_lead_goal = 1.0f + bot_rand_signed() * hand.lead_slack;
        brain.hand_next_tick = now + 14 + (long)(bot_rand() % 18u);
    }
    const float drift = clampf(dt * 3.2f, 0.0f, 1.0f), settle_keep = 1.0f - clampf(dt * 3.5f, 0.0f, 1.0f);
    brain.hand_u_yaw += (brain.hand_goal_yaw - brain.hand_u_yaw) * drift;
    brain.hand_u_pitch += (brain.hand_goal_pitch - brain.hand_u_pitch) * drift;
    brain.hand_lead += (brain.hand_lead_goal - brain.hand_lead) * drift;
    brain.settle_yaw *= settle_keep;
    brain.settle_pitch *= settle_keep;
}

// Aims at the one it is fighting: where they were a moment ago, carried forward by the time the shot takes (`flight`
// seconds), with the hand's wander on top. `mark` is the point it means to hit. Returns how far off it looks now.
static float bot_aim_at(s_bot_brain &brain, const s_bot_hand &hand, const s_bot_skill &skill, const real_point3d &eye, float flight,
    bool at_feet, float dt, float *yaw, float *pitch, real_point3d *mark)
{
    int delay = hand.track_delay;
    if (delay > brain.track_count - 1)
        delay = brain.track_count - 1;
    if (delay < 0)
        delay = 0;
    const int sample = (brain.track_head - delay + BOT_TRACK_HISTORY) % BOT_TRACK_HISTORY;
    const real_vector3d &seen_vel = brain.track_vel[sample];
    *mark = brain.track_pos[sample];
    const float ahead = ((float)delay * dt + 0.9f / skill.aim_gain + flight * skill.lead_accuracy) * brain.hand_lead;
    mark->x += seen_vel.i * ahead;
    mark->y += seen_vel.j * ahead;
    mark->z += seen_vel.k * ahead * 0.5f;
    // A blast weapon at their feet; anything else at the middle of them.
    if (at_feet)
        mark->z -= 0.35f;
    float true_yaw, true_pitch;
    campaign_look(eye, *mark, &true_yaw, &true_pitch);
    if (brain.settle_due) {
        // The swing onto someone new ends a little off, by the size of the swing, and is then corrected.
        brain.settle_due = false;
        const float swing = fabsf(angle_diff(brain.yaw, true_yaw)) + fabsf(true_pitch - brain.pitch);
        const float off = clampf(swing * hand.settle, 0.0f, 0.10f);
        brain.settle_yaw = bot_bell() * off;
        brain.settle_pitch = bot_bell() * off * 0.5f;
    }
    *yaw = wrap_yaw(true_yaw + brain.hand_u_yaw * brain.hand_amp + brain.settle_yaw);
    *pitch = clampf(true_pitch + brain.hand_u_pitch * brain.hand_amp * 0.6f + brain.settle_pitch, -1.35f, 1.35f);
    return fabsf(angle_diff(brain.yaw, true_yaw)) + fabsf(brain.pitch - true_pitch);
}

// Where to look with nobody it can shoot at: whoever just hit it, a dot on the tracker, where the enemy was, the way
// it is going, and otherwise about it, the way the person it is with looks.
static void bot_look_about(s_bot_brain &brain, const real_point3d &my_pos, const real_point3d &eye, float tracker_yaw, bool noticing,
    float move_speed, float move_dir, const unit_datum *leader_unit, long now, float *yaw, float *pitch)
{
    *pitch = 0.0f;
    if (now >= brain.scan_tick) {
        brain.scan_offset = bot_rand_signed() * (0.35f + 0.2f * (brain.character.patient + 1.0f));
        brain.scan_tick = now + 40 + (long)(bot_rand() % 60u);
    }
    const s_bot_sighting *watch = bot_sighting_freshest(my_pos, 40.0f);
    if (now >= brain.hurt_react_tick && now < brain.hurt_turn_until_tick) {
        *yaw = brain.hurt_yaw;
    } else if (tracker_yaw < 50.0f && (bot_rand() % 8u) != 0) {
        *yaw = tracker_yaw;
    } else if (noticing) {
        *yaw = brain.yaw; // taking them in
    } else if (watch && now - watch->tick < 300 && (move_speed < 0.5f || dist3(watch->pos, my_pos) < 25.0f)) {
        *yaw = atan2f(watch->pos.y - my_pos.y, watch->pos.x - my_pos.x);
        if (move_speed < 0.5f)
            *yaw = wrap_yaw(*yaw + brain.scan_offset * 0.6f);
        const float hd = dist2d(watch->pos, my_pos);
        *pitch = clampf(atan2f(watch->pos.z + 0.6f - eye.z, hd > 1.0f ? hd : 1.0f), -0.6f, 0.6f);
    } else if (move_speed > 0.5f) {
        *yaw = move_dir;
    } else if (leader_unit) {
        *yaw = wrap_yaw(atan2f(leader_unit->unit.aiming_vector.j, leader_unit->unit.aiming_vector.i) + brain.scan_offset);
    } else {
        *yaw = wrap_yaw(brain.yaw + brain.scan_offset * 0.05f);
    }
}

// Turning: as fast as a hand does, slower when nothing is in front of it (nobody whips round to look along a corridor).
static void bot_turn(s_bot_brain &brain, const s_bot_skill &skill, float yaw, float pitch, bool easy, float dt)
{
    float max_step = skill.aim_turn_rate * dt;
    float close_frac = clampf(skill.aim_gain * dt, 0.0f, 0.9f);
    if (easy) {
        max_step *= 0.6f;
        close_frac *= 0.5f;
    }
    brain.yaw = wrap_yaw(brain.yaw + clampf(angle_diff(brain.yaw, yaw) * close_frac, -max_step, max_step));
    brain.pitch = clampf(brain.pitch + clampf((pitch - brain.pitch) * close_frac, -max_step, max_step), -1.4f, 1.4f);
}
