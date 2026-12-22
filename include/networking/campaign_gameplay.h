#ifndef NETWORKING_CAMPAIGN_GAMEPLAY_H
#define NETWORKING_CAMPAIGN_GAMEPLAY_H

#include "game/game_simulation_types.h"

namespace campaign_gameplay {

inline bool lockstep_campaign(long mode, long simulation)
{
    return mode == 1 && (simulation == _game_simulation_synchronous_server ||
                         simulation == _game_simulation_synchronous_client);
}

inline bool nearby_in_loaded_section(unsigned long active, unsigned long player_bsp,
                                     unsigned long source_bsp, float distance_squared)
{
    return player_bsp < 32 && (active & (1ul << player_bsp)) && player_bsp == source_bsp &&
           distance_squared <= 4.0f * 4.0f;
}

inline bool rack_matches(long requested, long parent, long child_gamestate, long parent_gamestate)
{
    // A missing reference can only identify a local-only rack.
    return child_gamestate == -1 && parent != -1 &&
           (requested == parent || (requested == -1 && parent_gamestate == -1));
}

inline signed char axis(float v)
{
    if (!(v >= -1.0f && v <= 1.0f))
        return 0;
    return (signed char)(v * 127.0f);
}

// Units in front of a viewer or in close combat get refreshed more frequently.
// Distant units still age into the budget. Never build a backlog of old poses.
inline unsigned pose_period(float distance_sq, bool in_front, bool firing, bool overflow)
{
    if (distance_sq <= 36 || (in_front && distance_sq <= 400) || (firing && distance_sq <= 900))
        return overflow ? 3 : 6;
    return distance_sq <= 1600 ? 12 : 30;
}

// Replication handles use a ten-bit slot and a salt. Always compare the full
// handle before reusing history, including after a checkpoint or a deletion.
enum { entity_slots = 1024 };
inline unsigned entity_slot(long entity) { return entity & (entity_slots - 1); }

struct pose_history {
    long entity, sent, due;
    unsigned sequence;
    bool eligible(long handle, long now, long period)
    {
        if (entity != handle || !due || now < sent) {
            entity = handle;
            sent = 0;
            due = now;
            sequence = 0;
        }
        if (sent && sent + period < due) due = sent + period;
        return now >= due;
    }
    void mark(long now, long period)
    {
        sent = now;
        due = now + period;
        sequence = sequence % 65535 + 1; // zero belongs to senders without sequence numbers
    }
};

inline unsigned skipped_poses(unsigned prior, unsigned current)
{
    if (!prior || !current) return 0;
    const unsigned delta = (current + 65535 - prior) % 65535;
    return delta && delta < 32768 ? delta - 1 : 0;
}

// Age continues to accrue even for a new entity that missed the last budget.
inline long pose_score(long overdue, long period)
{
    return overdue * 30 / period + 30 - period;
}

// Seat, position, orientation and both velocities use independent bits.
// When an exit and its transform arrive together, let the motor detach first.
inline unsigned long exit_motion(unsigned long mask, bool leaving, bool attached)
{
    return (mask & 0x8000) && leaving && attached ? mask & 0x36 : 0;
}

inline bool needs_refresh(bool detached, bool moving, unsigned long age_ms, bool pending,
                          unsigned long since_request_ms, unsigned long since_any_ms)
{
    return (detached || (moving && age_ms >= 1250)) && since_any_ms >= 250 &&
        (!pending || since_request_ms >= 2000);
}

struct refresh_history {
    long entity, last, parent;
    bool valid, detached;
    void observe(long handle, long now, long attachment)
    {
        if (!valid || entity != handle || now < last) {
            valid = true;
            entity = handle;
            last = now;
            detached = false;
        } else if (parent != -1 && attachment == -1) {
            detached = true;
        }
        parent = attachment;
        if (parent != -1) {
            last = now;
            detached = false;
        }
    }
    long priority(long now, long period, bool requested) const
    {
        if (parent != -1) return 0;
        const long age = now - last;
        if (requested || detached) return 1000 + age;
        return age < period ? 0 : age * 30 / period;
    }
};

template<class T, unsigned N>
struct recent_queue {
    T items[N];
    unsigned head, count;
    void pop() { head = (head + 1) % N; --count; }
    void push(const T &item) {
        if (count == N) pop();
        items[(head + count++) % N] = item;
    }
    T &front() { return items[head]; }
};

template<class Actor, unsigned N>
inline long free_actor_slot(const Actor (&actors)[N])
{
    for (unsigned i = 0; i < N; ++i)
        if (!actors[i].exists())
            return (long)i;
    return -1;
}

}
#endif
