// port/sdk/online/campaign_bots_squad.inl: what the squad is doing (included by campaign_bots.cpp).
//
// A squadmate goes by the people it plays with, not by its own sightings alone: whether one of them is in a fight (they
// fire at someone, or are hit by someone), whether they are on the move, and where the marines with them are. Only
// what anyone beside them would see or hear. The distances that follow from it are in campaign_bot_tactics.h.

#define BOT_ALLY_MAX 12
struct s_bot_squad {
    long leader;                    // the person the bots stay with
    bool leader_moving;             // gone some way in the last second
    real_point3d mark;              // where they were at mark_tick
    long mark_tick;
    long fight_tick, fight_since;   // when a person was last in a fight, and since when this one goes on
    real_point3d fight_pos;         // the enemy they are fighting
    real_point3d allies[BOT_ALLY_MAX]; // the marines about the leader
    int ally_count;
    real_point3d ally_middle;
    float vitality[16];             // each player's shield and health at the last look
    long hurt_tick[16];
};
static s_bot_squad g_squad = { NONE };
static long g_squad_tick = -1000;

static void bot_squad_clear(void)
{
    memset(&g_squad, 0, sizeof(g_squad));
    g_squad.leader = NONE;
    g_squad.mark_tick = g_squad.fight_tick = g_squad.fight_since = -1000;
    for (int i = 0; i < 16; i++)
        g_squad.hurt_tick[i] = -1000;
    g_squad_tick = -1000;
}

struct s_squad_enemy {
    long unit_index;
    const unit_datum *unit;
};

static void bot_squad_update(long now)
{
    if (now - g_squad_tick < 5 && now >= g_squad_tick)
        return;
    if (g_squad_tick < 0)
        bot_squad_clear();
    g_squad_tick = now;

    // The people.
    struct s_person { long unit_index; unit_datum *unit; int slot; long fight; } people[4];
    int people_count = 0;
    c_player_in_game_iterator iterator;
    iterator.begin();
    while (iterator.next() && people_count < 4) {
        player_datum *player = iterator.get_datum();
        unit_datum *unit = player->unit_index != NONE && !bot_player_is_bot(player) ? bot_unit(player->unit_index) : 0;
        if (!bot_unit_alive(unit))
            continue;
        s_person &person = people[people_count++];
        person.unit_index = player->unit_index;
        person.unit = unit;
        person.slot = iterator.get_absolute_index() & 15;
        person.fight = -1000;
        const float vitality = unit->object.shield_vitality + unit->object.body_vitality;
        if (vitality < g_squad.vitality[person.slot] - 0.01f)
            g_squad.hurt_tick[person.slot] = now;
        g_squad.vitality[person.slot] = vitality;
    }
    if (!people_count) {
        g_squad.leader = NONE;
        g_squad.ally_count = 0;
        return;
    }
    const s_person *leader = 0;
    for (int i = 0; i < people_count; i++)
        if (people[i].unit_index == g_squad.leader)
            leader = &people[i];
    if (!leader) {
        leader = &people[0];
        g_squad.leader = leader->unit_index;
        g_squad.mark = leader->unit->object.position;
        g_squad.mark_tick = now;
        g_squad.leader_moving = false;
    }
    if (now - g_squad.mark_tick >= 30) {
        g_squad.leader_moving = dist3(leader->unit->object.position, g_squad.mark) > 1.6f;
        g_squad.mark = leader->unit->object.position;
        g_squad.mark_tick = now;
    }

    // Everyone about them: the enemies, and the marines (and who those are shooting at).
    s_squad_enemy enemies[32];
    int enemy_count = 0;
    g_squad.ally_count = 0;
    g_squad.ally_middle = leader->unit->object.position;
    real_point3d sum = { 0.0f, 0.0f, 0.0f };
    c_object_iterator<unit_datum> units;
    units.begin(_object_mask_unit, 0);
    while (units.next()) {
        unit_datum *unit = units.get_datum();
        if (!bot_unit_alive(unit) || unit->unit.player_index != NONE || unit->object.parent_object_index != NONE)
            continue;
        if (bot_is_enemy_team(leader->unit->unit.team, unit->unit.team)) {
            if (enemy_count < 32 && dist3(unit->object.position, leader->unit->object.position) < 60.0f) {
                enemies[enemy_count].unit_index = units.get_index();
                enemies[enemy_count++].unit = unit;
            }
            continue;
        }
        if (unit->unit.actor_index == NONE || dist3(unit->object.position, leader->unit->object.position) > 14.0f)
            continue;
        if (g_squad.ally_count < BOT_ALLY_MAX) {
            const real_point3d &p = unit->object.position;
            g_squad.allies[g_squad.ally_count++] = p;
            sum.x += p.x;
            sum.y += p.y;
            sum.z += p.z;
        }
        const actor_datum *actor = actor_data ? (const actor_datum *)datum_try_and_get(actor_data, unit->unit.actor_index) : 0;
        if (actor && actor->current_fire_target_type > 0) {
            const unit_datum *target = bot_unit(actor->target_object_index);
            if (bot_unit_alive(target) && bot_is_enemy_team(unit->unit.team, target->unit.team))
                bot_sighting_note(actor->target_object_index, target->object.position, now, true);
        }
    }
    if (g_squad.ally_count) {
        const float share = 1.0f / (float)g_squad.ally_count;
        g_squad.ally_middle.x = sum.x * share;
        g_squad.ally_middle.y = sum.y * share;
        g_squad.ally_middle.z = sum.z * share;
    }

    // Who is in a fight: firing at an enemy in front of them, or hit by one who is after them.
    for (int i = 0; i < people_count; i++) {
        s_person &person = people[i];
        const bool firing = person.unit->unit.primary_trigger > 0.2f;
        const bool hurt = now - g_squad.hurt_tick[person.slot] < 45;
        if (!firing && !hurt)
            continue;
        real_point3d eye;
        unit_get_camera_position(person.unit_index, &eye);
        const real_vector3d &aim = person.unit->unit.aiming_vector;
        float best = 1e30f;
        const s_squad_enemy *found = 0;
        for (int e = 0; e < enemy_count; e++) {
            const real_point3d &c = enemies[e].unit->object.bounding_center;
            const float d = dist3(eye, c);
            bool shooting = false;
            const bool after = hurt && bot_unit_after(enemies[e].unit, person.unit_index, &shooting) && shooting;
            const float along = d > 0.1f ? ((c.x - eye.x) * aim.i + (c.y - eye.y) * aim.j + (c.z - eye.z) * aim.k) / d : 1.0f;
            // (Room for the size of them up close, and for the sway of a fight.)
            const bool at_it = firing && along > (d < 5.0f ? 0.86f : 0.965f);
            if ((!after && !at_it) || d >= best)
                continue;
            if (!bot_clear_line(eye, c, person.unit_index, enemies[e].unit_index)) {
                // Gone behind something just now is still the one they are fighting.
                bool lately = after;
                for (int s = 0; s < g_sighting_count && !lately; s++)
                    lately = g_sightings[s].unit_index == enemies[e].unit_index && now - g_sightings[s].tick < 90;
                if (!lately)
                    continue;
            }
            best = d;
            found = &enemies[e];
        }
        if (!found)
            continue;
        person.fight = now;
        bot_sighting_note(found->unit_index, found->unit->object.position, now, true); // called out to the squad
        if (now - g_squad.fight_tick > 150) {
            g_squad.fight_since = now;
            bot_log("campaign-bot: squad: a person is in a fight, %.1f from them", best);
        }
        g_squad.fight_tick = now;
        g_squad.fight_pos = found->unit->object.position;
        // With more than one person: the bots go with the one who needs them.
        if (person.unit_index != g_squad.leader && leader->fight != now) {
            g_squad.leader = person.unit_index;
            leader = &person;
            g_squad.mark = person.unit->object.position;
            g_squad.mark_tick = now;
        }
    }
}
