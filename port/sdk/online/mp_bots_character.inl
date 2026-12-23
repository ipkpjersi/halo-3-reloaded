// Who each bot is. (Part of mp_bots.cpp, which includes this file. It is not compiled on its own.)
//
// No two people play alike, and nobody plays the same way all match. Until this was written every bot of a tier
// made every decision by the same figures, so a lobby of them played like one player eight times over. Here each
// bot has a character in three layers, slowest first:
//
//   who it is     Leanings that belong to the name and are the same in every match: how bold, how much a team
//                 player, how far off it likes to fight, how patient, how much the objective matters to it against
//                 kills, how fond of the way round, how much it jumps and ducks about. Each bot takes after one of a
//                 few kinds of player (k_bot_arch) and then differs from it in its own way, so there are kinds that
//                 can be told apart and no two bots the same. Ability is a leaning too, and a narrow one: the tiers
//                 stay close together, and nothing here lifts a bot over what people land (k_bot_hand).
//   today         Form: a little up or down for the whole match, drawn afresh each match.
//   how it goes   Mood. Confidence rises with a kill and falls with a death and fades back in a minute or so. And
//                 an approach, reviewed every few lives: as it comes, leaning in, or easing off. If the approach in
//                 hand is costing more lives than it earns kills, the bot tries another (first the one it has not
//                 tried), and goes back to whichever paid best; if it is working it is kept. A stubborn bot takes
//                 longer over it than one that adapts fast. This is the assess, execute, re-assess rule at the
//                 scale of a match: the approach only ever changes at a review, never in the middle of a life.
//
// None of this is a switch. Every leaning is a number from -1 to 1 that moves a threshold or a score a decision
// already had (when to break off, whether to go after the one who got away, how far off to stand, whose fight to
// join), so a bold bot stays in a little longer and a careful one leaves a little sooner, and both still do the
// plainly sensible thing when it is plain. The floor is the same for all of them: a character is a different way
// of playing well, never a licence to play badly.

static void tele_event(long tick, long player_abs, const char *what, long a, long b);
static bool bot_ab_off(long player_abs, int feature);
static const int k_bot_ab_character = 524288; // (listed with the other experiments in mp_bots.cpp)

enum {
    _bot_arch_rusher = 0, // in close and first through the door
    _bot_arch_slayer,     // on its own, after kills
    _bot_arch_anchor,     // takes a position and makes it expensive
    _bot_arch_support,    // where its side is, backing up whoever is fighting
    _bot_arch_tactician,  // the way round, the higher ground, the second look
    _bot_arch_marksman,   // at a distance, and stays there
    _bot_arch_runner,     // the flag, the hill, the ball: the game before the kill
    k_bot_archetypes
};

struct s_bot_lean {
    float bold;      // -1 careful .. 1 bold
    float team;      // -1 on its own .. 1 with its side
    float reach;     // -1 fights close .. 1 keeps its distance
    float patient;   // -1 always moving .. 1 takes a place and holds it
    float objective; // -1 kills first .. 1 the objective first
    float flank;     // -1 straight at them .. 1 the way round
};

static const s_bot_lean k_bot_arch[k_bot_archetypes] = {
    //  bold    team   reach  patient objective flank
    {  0.70f, -0.20f, -0.60f, -0.60f,  0.00f, -0.30f }, // rusher
    {  0.35f, -0.55f,  0.00f, -0.30f, -0.50f,  0.20f }, // slayer
    { -0.50f,  0.20f,  0.30f,  0.80f,  0.30f, -0.40f }, // anchor
    { -0.10f,  0.80f,  0.10f,  0.10f,  0.30f, -0.20f }, // support
    {  0.00f,  0.00f,  0.20f,  0.30f,  0.00f,  0.80f }, // tactician
    { -0.30f, -0.10f,  0.80f,  0.50f, -0.20f,  0.10f }, // marksman
    {  0.30f,  0.10f, -0.20f, -0.50f,  0.90f,  0.30f }, // runner
};

struct s_bot_character {
    bool set;
    long seed;         // the bot's place in the list of names (or its player number, for a stand-in)
    int archetype;
    s_bot_lean lean;
    float flair;       // -1 plain on its feet .. 1 jumps and ducks about a good deal
    float stubborn;    // 0 changes its approach quickly .. 1 slowly
    float ability;     // -1 .. 1: a narrow band either side of its tier
    int strafe_habit;  // the way it most often moves in a fight (brain.strafe_style)
    float form;        // -1 .. 1 today
    float confidence;  // -1 .. 1 just now
    float urgency;     // 0 .. 1: its side behind, the other close to winning, the clock running out (mp_bots_game.inl)
    long mood_tick;
    int stance;        // -1 easing off, 0 as it comes, 1 leaning in
    float pay[3];      // how each approach has paid when tried: kills a life, less the life
    int tried[3];
    int window_lives, window_kills; // since the last review
    int kills, deaths;
    int last_killer;   // who killed it last (-1 nobody yet), and how many times running without being paid back
    int killer_streak;
    long last_tick;
    // Reflexes (mp_bots_reflex.inl): how quick it is, and this match's ping (round trip).
    s_bot_pace pace;
    float ping_ms;
};
static s_bot_character g_char[16];
static void bot_reflex_init(s_bot_character &c, long now_tick);

struct s_bot_char_hit { int attacker; long tick; };
static s_bot_char_hit g_char_hit[16]; // who last landed a shot on each player
static bool g_char_was_alive[16];

// What the decisions go by: the leanings as they stand this moment, mood included. All zero for a bot with the
// experiment off (then every figure is what it was before there were characters).
struct s_bot_temper {
    float bold, team, reach, patient, objective, flank, flair;
    float ability; // with today's form and a touch of confidence
};

static float bot_char_hash(long seed, int k)
{
    unsigned int h = (unsigned int)(seed + 1) * 2654435761u + (unsigned int)(k + 1) * 2246822519u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return (float)(h & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

// -1 .. 1, mostly near the middle.
static float bot_char_spread(long seed, int k)
{
    return bot_char_hash(seed, k) + bot_char_hash(seed, k + 50) - 1.0f;
}

static float bot_char_clamp(float v)
{
    return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
}

static void bot_char_log(int abs, long now_tick)
{
    const s_bot_character &c = g_char[abs & 15];
    // (Simulation log: who this bot is. a: kind x 1000 + (bold + 1) x 100, b: packed leanings, two digits each
    // from 00 (-1) to 99 (+1): team, reach, patient, objective, flank.)
    long packed = 0;
    const float v[5] = { c.lean.team, c.lean.reach, c.lean.patient, c.lean.objective, c.lean.flank };
    for (int i = 0; i < 4; i++)
        packed = packed * 100 + (long)((v[i] + 1.0f) * 49.5f);
    tele_event(now_tick, abs, "char", (long)c.archetype * 1000 + (long)((c.lean.bold + 1.0f) * 100.0f), packed);
    tele_event(now_tick, abs, "char2", (long)((c.ability + 1.0f) * 100.0f) * 1000 + (long)((c.form + 1.0f) * 100.0f),
        (long)(c.stubborn * 100.0f) * 1000 + (long)((c.lean.flank + 1.0f) * 100.0f));
    // (Its reflexes. a: where its own pace is between the quickest and the slowest, in hundredths, b: ping in ms.)
    tele_event(now_tick, abs, "reflex", (long)(c.pace.usual * 100.0f + 0.5f), (long)c.ping_ms);
}

// Makes sure the bot in this seat has its character: worked out from its name the first time, and its form and
// mood started afresh with each match.
static s_bot_character &bot_char_ensure(int abs, long seed, long now_tick)
{
    s_bot_character &c = g_char[abs & 15];
    if (c.set && c.seed == seed && now_tick >= c.last_tick) {
        c.last_tick = now_tick;
        return c;
    }
    memset(&c, 0, sizeof(c));
    c.set = true;
    c.seed = seed;
    c.last_tick = now_tick;
    c.mood_tick = now_tick;
    c.last_killer = -1;
    c.archetype = (int)(bot_char_hash(seed, 0) * (float)k_bot_archetypes);
    if (c.archetype >= k_bot_archetypes)
        c.archetype = k_bot_archetypes - 1;
    const s_bot_lean &a = k_bot_arch[c.archetype];
    // (Its own way of being that kind of player: up to a third of the scale either side, mostly less.)
    c.lean.bold = bot_char_clamp(a.bold + 0.35f * bot_char_spread(seed, 1));
    c.lean.team = bot_char_clamp(a.team + 0.35f * bot_char_spread(seed, 2));
    c.lean.reach = bot_char_clamp(a.reach + 0.35f * bot_char_spread(seed, 3));
    c.lean.patient = bot_char_clamp(a.patient + 0.35f * bot_char_spread(seed, 4));
    c.lean.objective = bot_char_clamp(a.objective + 0.35f * bot_char_spread(seed, 5));
    c.lean.flank = bot_char_clamp(a.flank + 0.35f * bot_char_spread(seed, 6));
    c.flair = bot_char_spread(seed, 7);
    c.stubborn = bot_char_hash(seed, 8);
    c.ability = bot_char_spread(seed, 9);
    c.strafe_habit = (int)(bot_char_hash(seed, 10) * 3.0f) % 3;
    // Today: not from the name.
    c.form = bot_rand_float() + bot_rand_float() - 1.0f;
    bot_reflex_init(c, now_tick);
    bot_char_log(abs, now_tick);
    return c;
}

static void bot_char_settle(s_bot_character &c, long now_tick)
{
    long elapsed = now_tick - c.mood_tick;
    if (elapsed < 30)
        return;
    // (Half gone in 45 seconds.)
    c.confidence *= powf(0.5f, (float)elapsed / 1350.0f);
    c.mood_tick = now_tick;
}

static void bot_char_temper(int abs, s_bot_temper *t)
{
    memset(t, 0, sizeof(*t));
    const s_bot_character &c = g_char[abs & 15];
    if (!c.set || bot_ab_off(abs, k_bot_ab_character))
        return;
    // (The approach in hand moves boldness by four tenths of the scale at most, and confidence by a quarter: a
    // careful bot leaning in is still more careful than a bold one easing off.)
    // Behind with time running out, everyone takes more chances.
    t->bold = bot_char_clamp(c.lean.bold + 0.40f * (float)c.stance + 0.25f * c.confidence + 0.10f * c.form +
        0.30f * c.urgency);
    t->patient = bot_char_clamp(c.lean.patient - 0.25f * (float)c.stance);
    t->team = c.lean.team;
    t->reach = c.lean.reach;
    t->objective = c.lean.objective;
    t->flank = c.lean.flank;
    t->flair = c.flair;
    t->ability = bot_char_clamp(0.55f * c.ability + 0.35f * c.form + 0.15f * c.confidence);
}

// Just the boldness, for the code that needs nothing else.
static float bot_char_bold(int abs)
{
    s_bot_temper t;
    bot_char_temper(abs, &t);
    return t.bold;
}

static void bot_char_note_hit(int attacker, int victim, long now_tick)
{
    if (attacker < 0 || attacker >= 16 || victim < 0 || victim >= 16 || attacker == victim)
        return;
    g_char_hit[victim].attacker = attacker;
    g_char_hit[victim].tick = now_tick > 0 ? now_tick : 1;
}

static void bot_char_note_kill(int abs, int victim, long now_tick)
{
    if (abs < 0 || abs >= 16 || !g_char[abs].set)
        return;
    s_bot_character &c = g_char[abs];
    bot_char_settle(c, now_tick);
    c.confidence = bot_char_clamp(c.confidence + 0.30f);
    c.kills++;
    c.window_kills++;
    if (victim == c.last_killer)
        c.killer_streak = 0; // (paid back)
}

// How wary this bot has become of one player, 0 to 1: someone who has killed it twice or more running, with
// nothing got back in between, is someone to be more careful round (to break off from sooner, and not to go
// chasing after alone). People learn who the good player in the room is; so do these. It is never a reason to go
// looking for him: the best player in a match would have half the bots after him.
static float bot_char_wary_of(int abs, int other)
{
    if (abs < 0 || abs >= 16 || other < 0)
        return 0.0f;
    const s_bot_character &c = g_char[abs];
    if (!c.set || other != c.last_killer || c.killer_streak < 2 || bot_ab_off(abs, k_bot_ab_character))
        return 0.0f;
    return c.killer_streak >= 3 ? 1.0f : 0.5f;
}

// The end of a life, and every few of them the review: is the way it has been playing worth keeping?
static void bot_char_note_death(int abs, int killer, long now_tick)
{
    if (abs < 0 || abs >= 16 || !g_char[abs].set)
        return;
    s_bot_character &c = g_char[abs];
    bot_char_settle(c, now_tick);
    c.confidence = bot_char_clamp(c.confidence - 0.35f);
    if (killer >= 0 && killer < 16) {
        if (killer == c.last_killer) {
            c.killer_streak++;
        } else {
            c.last_killer = killer;
            c.killer_streak = 1;
        }
    }
    c.deaths++;
    c.window_lives++;
    int every = 2 + (int)(c.stubborn * 2.99f); // two to four lives
    if (c.window_lives < every)
        return;
    float pay = (float)(c.window_kills - c.window_lives) / (float)c.window_lives;
    int cur = c.stance + 1;
    c.pay[cur] = c.tried[cur] ? 0.5f * c.pay[cur] + 0.5f * pay : pay;
    c.tried[cur]++;
    c.window_lives = 0;
    c.window_kills = 0;
    int next = c.stance;
    if (pay < -0.25f) {
        // Not working. Something not tried yet comes first: from its usual way the step away from its nature (a
        // bold bot eases off, a careful one leans in), from anything else back to its usual way.
        int away = (c.lean.bold >= 0.0f) ? -1 : 1;
        int first = (c.stance == 0) ? away : 0;
        int second = (c.stance == 0) ? -away : -c.stance;
        if (!c.tried[first + 1]) {
            next = first;
        } else if (!c.tried[second + 1]) {
            next = second;
        } else {
            // All three tried: whichever has paid best, if that is not the one in hand.
            int best = cur;
            for (int i = 0; i < 3; i++) {
                if (c.pay[i] > c.pay[best] + 0.10f)
                    best = i;
            }
            next = best - 1;
        }
    }
    if (next != c.stance) {
        // (Simulation log: a new approach. a: the approach (0 easing off, 1 as it comes, 2 leaning in) x 10 + the
        // old one, b: what the old one paid x 100.)
        tele_event(now_tick, abs, "mood", (long)(next + 1) * 10 + (long)cur, (long)(pay * 100.0f));
        c.stance = next;
    } else {
        tele_event(now_tick, abs, "moodkeep", (long)cur, (long)(pay * 100.0f));
    }
}

// Once a tick: a person who has just died is a kill to whoever last landed a shot on them. (A bot's own death is
// noted where it is noticed, with whoever last hurt it by any means.)
static void bot_char_people_tick(long now_tick, const bool *present, const bool *alive, const bool *is_bot)
{
    for (int p = 0; p < 16; p++) {
        bool live = present[p] && alive[p];
        if (g_char_was_alive[p] && !live && present[p] && !is_bot[p]) {
            const s_bot_char_hit &h = g_char_hit[p];
            if (h.tick != 0 && now_tick >= h.tick && now_tick - h.tick <= 90)
                bot_char_note_kill(h.attacker, p, now_tick);
        }
        g_char_was_alive[p] = live;
    }
}

// Somewhere close by to stop for a while after a fight: a few steps off at most and on this floor, a good place to
// see from if `want_view` (and with a view of where the enemy went), out of sight of where he went if not (a place
// to get a shield back). -1: nowhere better than where it stands.
static int bot_pick_settle_node(const real_point3d &my_pos, const real_point3d &look, bool want_view)
{
    int best = -1;
    float best_score = -1e9f;
    real_point3d chest = { my_pos.x, my_pos.y, my_pos.z + 0.45f };
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5 || wp.neighbor_count == 0 || fabsf(wp.pos.z - my_pos.z) > 1.2f)
            continue;
        float dx = wp.pos.x - my_pos.x, dy = wp.pos.y - my_pos.y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 5.5f)
            continue;
        float score = (g_nav.vantage_ready ? wp.vantage * 0.8f : 0.0f) - d * 0.25f;
        real_point3d eye = { wp.pos.x, wp.pos.y, wp.pos.z + 0.55f };
        real_vector3d to_look = { look.x - eye.x, look.y - eye.y, look.z + 0.5f - eye.z };
        bool seen = !bot_ray_static(eye, to_look, 0);
        score += want_view ? (seen ? 1.5f : 0.0f) : (seen ? -3.0f : 0.5f);
        // (Somewhere it can walk straight to.)
        real_vector3d across = { wp.pos.x - chest.x, wp.pos.y - chest.y, wp.pos.z + 0.45f - chest.z };
        if (d > 0.5f && bot_ray_static(chest, across, 0))
            score -= 2.5f;
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}
