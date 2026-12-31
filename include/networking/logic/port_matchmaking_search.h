#ifndef NETWORKING_LOGIC_PORT_MATCHMAKING_SEARCH_H
#define NETWORKING_LOGIC_PORT_MATCHMAKING_SEARCH_H

// Finding, gathering and retrying are phases of the same player-initiated search.
// Keep this outside the retail state handlers, which are re-entered on retries.
struct s_port_matchmaking_search_clock
{
    unsigned int started;
    bool active;

    void transition(bool searching, unsigned int now)
    {
        if (searching && !active)
            started = now;
        active = searching;
    }

    unsigned int elapsed(unsigned int now) const { return active ? now - started : 0; }
};

enum { k_port_backfill_normal_ms = 8000, k_port_backfill_delay_ms = 45000 };

// The minimum lets a match start. Backfill aims for the playlist's full roster,
// leaving out only slots that cannot form equal teams without removing people.
inline long port_matchmaking_backfill_target(long minimum, long maximum, long teams, long humans)
{
    if (minimum < 2)
        minimum = 2;
    if (maximum < minimum)
        maximum = minimum;
    if (maximum > 16)
        maximum = 16;
    if (teams >= 2 && teams <= 8) {
        const long balanced = maximum - maximum % teams;
        if (balanced >= minimum && balanced >= humans)
            return balanced;
    }
    return maximum < humans ? humans : maximum;
}

inline bool port_matchmaking_backfill_due(int mode, bool finding, bool has_bots, long elapsed_ms)
{
    if (mode == 1)
        return elapsed_ms >= k_port_backfill_delay_ms;
    if (mode != 0)
        return false;
    return finding ? elapsed_ms >= k_port_backfill_normal_ms : has_bots || elapsed_ms >= 3000;
}

// Give the host time to add up to 15 peers at 750 ms intervals after the
// deadline. A failed fill must still reach the playlist's normal recovery path.
inline bool port_matchmaking_within_fill_window(int mode, unsigned int elapsed)
{
    return mode != 2 && elapsed < (mode == 1 ? k_port_backfill_delay_ms : k_port_backfill_normal_ms) + 15000u;
}

unsigned int port_matchmaking_search_elapsed_ms();
extern "C" int port_config_bot_backfill(void);
extern "C" bool port_bots_matchmaking_fill_pending(void *group_session);
#endif
