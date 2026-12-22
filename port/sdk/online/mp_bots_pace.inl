// How quick somebody is, and how quick he is just now. (Part of mp_bots.cpp and campaign_bots.cpp. tests/bot_senses.cpp
// compiles it alone.)
//
// Everybody is somewhere between the quickest and the slowest: that is his own, and he keeps it. From one thing he
// does to the next he drifts a little about it, a shade sharper for a while, then a shade slower, the way people have a
// rhythm. It is not thrown afresh each time: the next answer is always close to the last.
//
// The ends are people, not guesses: the usual (median) time of the quickest and of the slowest of the 17 whose matches
// were measured in December 2026, half of them below 350 ms and 700 ms.
static const float k_pace_quick_ms = 270.0f, k_pace_slow_ms = 500.0f;        // to see a thing and answer it
static const float k_pace_open_quick_ms = 500.0f, k_pace_open_slow_ms = 1100.0f; // to the first shot at a new face
static const long k_pace_beat = 15; // it moves on twice a second

struct s_bot_pace {
    float usual;    // 0 the quickest there is, 1 the slowest
    float now;
    long tick;
};

// `share`: where he stands among people, 0..1, any as likely as another (more of them are quick than slow).
static void pace_begin(s_bot_pace &p, float share, long now)
{
    share = share < 0.0f ? 0.0f : (share > 1.0f ? 1.0f : share);
    p.usual = p.now = share * sqrtf(share);
    p.tick = now;
}

// `random`: 0..1.
static void pace_step(s_bot_pace &p, float random, long now)
{
    p.tick = now;
    p.now += (p.usual - p.now) * 0.15f + 0.15f * (2.0f * random - 1.0f);
    p.now = p.now < 0.0f ? 0.0f : (p.now > 1.0f ? 1.0f : p.now);
}

static float pace_ms(const s_bot_pace &p, float quick_ms, float slow_ms)
{
    return quick_ms + (slow_ms - quick_ms) * p.now;
}

static long pace_ticks(const s_bot_pace &p, float quick_ms, float slow_ms)
{
    return (long)(pace_ms(p, quick_ms, slow_ms) * 0.03f + 0.5f); // 30 ticks a second
}
