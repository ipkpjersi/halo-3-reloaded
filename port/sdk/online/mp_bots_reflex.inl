// Reaction times and ping. (Part of mp_bots.cpp, which includes this file. It is not compiled on its own.)
//
// Nobody does anything the instant it becomes possible. Something happens, the eye takes it in, the hand answers a
// moment later. Bots run on the host and had nothing of the kind: at first a fixed reaction to a new face and nothing
// at all between a button prompt showing and the press, so a bot took a weapon, climbed into a seat or boarded
// someone's vehicle on the very tick the game allowed it, which no player can do.
//
// Here each bot has:
//   its own pace    how quick it is, between the quickest and the slowest of real players, and how quick just now
//                   (mp_bots_pace.inl). One number for everything it does.
//   a ping          a round trip drawn for the match from what online players have (about 30 to 120 ms): how much
//                   older its read of a moving target is.
//
// Where it waits: everything about the match comes to a bot that much late, without anybody asking for it
// (mp_bots_moment.inl). What it asks of the game itself on the spot waits here: a press of the action button for a
// prompt (a weapon or equipment to take, the flag, the bomb or the ball, a seat, a vehicle to board or turn over), a
// swing at someone come within reach, a gun run dry. Anything new of that sort goes through bot_react_ticks or
// bot_prompt_ready. `--ab 4194304` turns all of it off for odd-numbered bots.

static const int k_bot_ab_reflex = 4194304; // (listed with the other experiments above)

enum e_bot_react {
    _bot_react_sight = 0, // the first shot at someone new
    _bot_react_hurt,      // hit from out of view: the red wedge on the screen
    _bot_react_hazard,    // a grenade landing close, a vehicle bearing down on it
    _bot_react_melee,     // someone inside arm's reach
    _bot_react_prompt,    // the action prompt for something it came for
    _bot_react_board,     // the prompt to board someone's vehicle going past
    _bot_react_empty,     // the gun has run dry
    _bot_react_turn,      // turning to someone it could see already, or a new dot on the tracker
    _bot_react_gone,      // whatever it was going for taken
    _bot_react_news,      // a new job, or something that changes the one in hand
    k_bot_react_kinds
};

static bool bot_reflex_on(long abs)
{
    return !bot_ab_off(abs, k_bot_ab_reflex);
}

// Its own pace, and its ping: worked out with its character (bot_char_ensure). The pace belongs to its name.
static void bot_reflex_init(s_bot_character &c, long now_tick)
{
    pace_begin(c.pace, bot_char_hash(c.seed, 20), now_tick);
    // (A round trip for this match: 30 to 120 ms, most of them under 70.)
    float u = bot_rand_float();
    c.ping_ms = 30.0f + 90.0f * u * u;
}

// How long it takes this bot to see a thing and answer it, just now, in ticks.
static long bot_pace_ticks(long abs)
{
    return pace_ticks(g_char[abs & 15].pace, k_pace_quick_ms, k_pace_slow_ms);
}

// Everybody's pace moves on. (Simulation log: "pace", a: where it is between the quickest and the slowest, in
// hundredths, b: what that makes, in ticks.)
static void bot_pace_step(long now_tick)
{
    for (int p = 0; p < 16; p++) {
        s_bot_character &c = g_char[p];
        if (!c.set || (now_tick >= c.pace.tick && now_tick - c.pace.tick < k_pace_beat))
            continue;
        pace_step(c.pace, bot_rand_float(), now_tick);
        if (bot_reflex_on(p))
            tele_event(now_tick, p, "pace", (long)(c.pace.now * 100.0f + 0.5f), bot_pace_ticks(p));
    }
}

// How many ticks this takes the bot (`old_ticks` with the experiment off: what it was before there was any of this).
static long bot_react_ticks(long abs, int /*tier*/, int kind, long old_ticks, long now_tick)
{
    if (!bot_reflex_on(abs))
        return old_ticks;
    // (A hit and a grenade come to it a reaction late as it is: mp_bots_moment.inl.)
    if (kind == _bot_react_hurt)
        return 1;
    // (Bot Difficulty: Easy bots answer more slowly, Legendary ones more quickly. Auto, Normal and Heroic: as is.)
    const long ticks = bot_difficulty_react(abs, kind == _bot_react_sight
        ? pace_ticks(g_char[abs & 15].pace, k_pace_open_quick_ms, k_pace_open_slow_ms) : bot_pace_ticks(abs));
    // (Simulation log: a reaction. a: what to, b: how long, in ticks.)
    tele_event(now_tick, abs, "react", kind, ticks);
    return ticks;
}

// Back in the match, the stick is not always pushed on the very tick: people take up to half a second over it, and
// half of them no time at all.
static long bot_wake_ticks(long abs)
{
    const float pace = g_char[abs & 15].pace.now;
    return bot_reflex_on(abs) ? 1 + (long)(14.0f * pace * pace) : 0;
}

// Ticks the ping adds to how old its read of a moving target is (half the round trip).
static int bot_reflex_lag_ticks(long abs)
{
    if (!bot_reflex_on(abs))
        return 0;
    const s_bot_character &c = g_char[abs & 15];
    return c.set ? (int)(c.ping_ms * 0.5f * 0.03f + 0.5f) : 1;
}

// The action prompt: true once what is in reach now has been in reach for a reaction time. Called every tick
// with what the game says is in reach (`key` NONE: nothing). A prompt that drops out for a moment (a step back and
// forth at the edge of reach) is the same prompt; one gone for a third of a second is new when it comes back.
static bool bot_prompt_ready(long abs, int tier, s_bot_prompt &p, long key, int kind, long now_tick)
{
    if (!bot_reflex_on(abs))
        return true;
    if (key == NONE)
        return false;
    if (key != p.key || now_tick - p.seen_tick > 10) {
        p.key = key;
        p.ready_tick = now_tick + bot_react_ticks(abs, tier, kind, 0, now_tick);
    }
    p.seen_tick = now_tick;
    return now_tick >= p.ready_tick;
}
