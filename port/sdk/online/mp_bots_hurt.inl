// ---- Where that came from: a hit from somebody the bot cannot see (included by mp_bots.cpp) ----
//
// The screen shows a red wedge, so a player knows the side it came from and not how far off. He turns that way,
// and for a good while after he remembers that somebody is over there: he keeps out of that line, he looks that way
// when he stops, and whatever he hides behind is between him and it. A bot turned for a second and then forgot.
//
// Two things a player works out without thinking about it are worked out here:
//   a shot comes along an open line   so of the directions inside the wedge the one he can see furthest along is the
//                                     likeliest, and the wall two steps to the left of it is not.
//   gunfire is heard                  when the shooter is near enough to hear, and about where the wedge points, the
//                                     sound says how far.
//
// Only the wedge and what is heard go in. Where the shooter really is does not.

static const float k_hurt_wedge = 0.36f;    // either side of the wedge's middle, in radians
static const float k_hurt_far = 24.0f;      // as far along a line as it looks
static const long k_hurt_memory = 300;      // ticks a hit from nobody in view is kept in mind: ten seconds

// Being hit again from about the same way is the same news. (Each hit used to start the reaction over again, so a
// bot under steady fire had not reacted to the first shot when the next one put it off once more.)
static bool hurt_same_way(float known_yaw, float yaw, long turn_until, long now)
{
    return turn_until > 0 && now < turn_until + 20 && fabsf(angle_diff(known_yaw, yaw)) < 1.0f;
}

// About where the shot came from. `yaw` is the wedge and is turned onto the line chosen. `heard`: gunfire from that
// player near enough to hear, or null.
static void hurt_locate(const real_point3d &eye, float *yaw, const real_point3d *heard, real_point3d *out)
{
    if (heard) {
        float hx = heard->x - eye.x, hy = heard->y - eye.y;
        float to = atan2f(hy, hx);
        if (hx * hx + hy * hy > 1.0f && fabsf(angle_diff(*yaw, to)) < 0.70f) {
            *yaw = to;
            *out = *heard;
            return;
        }
    }
    static const float k_off[5] = { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f };
    static const float k_rise[2] = { 0.0f, 0.22f }; // level, and up at a balcony
    float best = -1.0f, best_yaw = *yaw, best_depth = 3.0f, best_rise = 0.0f;
    for (int r = 0; r < 2; r++) {
        for (int k = 0; k < 5; k++) {
            float a = *yaw + k_off[k] * k_hurt_wedge;
            real_vector3d ray = { cosf(a) * k_hurt_far, sinf(a) * k_hurt_far, k_rise[r] * k_hurt_far };
            float t = 1.0f;
            float depth = bot_ray_static(eye, ray, &t) ? t * k_hurt_far : k_hurt_far;
            // (The middle of the wedge first, and level first: the others have to be clearly more open.)
            float worth = depth * (1.0f - 0.25f * fabsf(k_off[k])) * (r ? 0.65f : 1.0f);
            if (worth > best) {
                best = worth;
                best_yaw = a;
                best_depth = depth;
                best_rise = k_rise[r];
            }
        }
    }
    // (Most of the way along what is open, and no further than fights usually are.)
    float d = clampf(best_depth * 0.7f, 2.5f, 14.0f);
    *yaw = wrap_yaw(best_yaw);
    out->x = eye.x + cosf(best_yaw) * d;
    out->y = eye.y + sinf(best_yaw) * d;
    out->z = eye.z + best_rise * d - 0.60f;
}

// Gunfire from this player in the last second and a half, near enough to hear.
static bool hurt_heard(long shooter, const real_point3d &at, long now, real_point3d *out)
{
    long newest = 0;
    for (int i = 0; i < BOT_MAX_ACTION_SPOTS; i++) {
        const s_bot_action_spot &sp = g_action_spots[i];
        if (sp.source_player_abs != shooter || sp.tick <= newest || sp.tick > now || now - sp.tick > 45 ||
            vec_dist_sq(at, sp.pos) > 22.0f * 22.0f)
            continue;
        newest = sp.tick;
        *out = sp.pos;
    }
    return newest > 0;
}
