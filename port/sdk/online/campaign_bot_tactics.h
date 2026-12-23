#ifndef PORT_ONLINE_CAMPAIGN_BOT_TACTICS_H
#define PORT_ONLINE_CAMPAIGN_BOT_TACTICS_H

// Alternate bounds. Keep at least one shooter covering. The first
// flank advances, the second follows, then both cover the lead shooter.
static inline bool campaign_cover_turn(int flank, long now, bool support)
{
    if (!support)
        return false;
    long phase = (now / 60) % 3;
    return flank == 0 ? phase != 2 : (flank > 0 ? phase == 2 : phase != 1);
}

static inline bool campaign_seat_role(bool driver, bool gunner, bool driven, bool human_aboard,
    bool convoy, bool fighting, bool turret)
{
    if (turret)
        return fighting && (driver || gunner);
    if (driver)
        return convoy && !human_aboard;
    if (human_aboard)
        return true;
    return gunner && (driven || fighting);
}

// How pressing an enemy in view is: the lowest score is fought. In metres: the nearest first, before them whoever is
// shooting at the bot and whoever is nearly finished; it stays with the one it is on unless another is clearly more
// pressing; one two squadmates are on already can wait, and so can one flying or driving off, and one nothing it
// does seems to hurt (a dropship, or someone it cannot get a shot at).
struct s_campaign_target {
    float distance;     // metres
    float turn;         // radians away from where it looks
    float leaving;      // metres a second they are going away from it
    float driver_looks; // 0..1: how much the driver of its vehicle looks their way (0 on foot)
    bool current, after_me, firing, nearly_done, crowded, no_use;
};

static inline float campaign_target_score(const s_campaign_target &t)
{
    float score = t.distance + t.turn * 6.0f - t.driver_looks * 8.0f;
    if (t.current)
        score -= 8.0f;
    if (t.after_me)
        score -= t.firing ? 7.0f : 3.0f;
    else if (t.leaving > 2.0f)
        score += 8.0f;
    if (t.nearly_done)
        score -= 5.0f;
    if (t.crowded && !t.current)
        score += 6.0f;
    if (t.no_use)
        score += 30.0f;
    return score;
}

// Only act on the exact prompt. A changed interaction can mean a different
// seat, an unrelated control, or swapping out the player's current weapon.
static inline bool campaign_enter_prompt(int type, long object, short seat, long wanted, short wanted_seat)
{
    return (type == 4 || type == 5) && object == wanted && seat == wanted_seat;
}

// How far a bot lets the leader get before it goes to them, and how near it then comes (straight, and on foot).
//   calm:              tight, and off with them as soon as they move
//   a person fights:   one with nothing to shoot at rallies to them, one with a shot spreads out
//   its own fight:     it stays in it, unless the leader goes on without it
struct s_campaign_leash {
    float start, start_walk, stop, stop_walk;
};

static inline s_campaign_leash campaign_leash(bool fighting, bool person_fights, bool has_shot, bool leader_moving, long slot)
{
    const float apart = (float)slot;
    if (!fighting) {
        const s_campaign_leash still = {8.0f, 12.0f, 2.6f + 0.7f * apart, 6.0f};
        const s_campaign_leash moving = {5.5f, 8.0f, 2.6f + 0.7f * apart, 6.0f};
        return leader_moving ? moving : still;
    }
    if (person_fights) {
        const s_campaign_leash rally = {9.0f, 13.0f, 4.5f + 1.0f * apart, 10.0f};
        const s_campaign_leash spread = {20.0f, 30.0f, 13.0f, 20.0f};
        return has_shot ? spread : rally;
    }
    if (leader_moving) {
        const s_campaign_leash shooting = {14.0f, 20.0f, 7.0f, 11.0f};
        const s_campaign_leash idle = {8.0f, 12.0f, 3.5f + 0.8f * apart, 8.0f};
        return has_shot ? shooting : idle;
    }
    const s_campaign_leash shooting = {20.0f, 30.0f, 12.0f, 18.0f};
    const s_campaign_leash idle = {12.0f, 18.0f, 6.0f, 10.0f};
    return has_shot ? shooting : idle;
}

// Whether it is on its way to the leader. Once it is, it goes on until it is near, or of use well inside its limit:
// never back and forth on the edge of it.
static inline bool campaign_regroup(bool on_its_way, const s_campaign_leash &leash, float distance, float walk, bool of_use)
{
    if (!on_its_way)
        return distance > leash.start || walk > leash.start_walk;
    if (distance < leash.stop && walk < leash.stop_walk)
        return false;
    return !(of_use && distance < leash.start * 0.8f && walk < leash.start_walk * 0.8f);
}

// The furthest from the leader it takes a place to stand.
static inline float campaign_post_limit(bool fighting, bool person_fights)
{
    return !fighting ? 6.5f : (person_fights ? 17.0f : 11.0f);
}

struct s_campaign_device_use {
    long current, since, used;

    bool update(long object, long now)
    {
        if (object == -1 || used == object) {
            current = -1;
            return false;
        }
        if (object != current) {
            current = object;
            since = now;
        }
        if (now - since < 15)
            return false;
        used = object;
        return true;
    }
};
#endif
