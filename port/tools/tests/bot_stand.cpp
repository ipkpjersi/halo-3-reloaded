// Where a bot fights from, and where it thinks a shot came from (mp_bots_stand.inl, mp_bots_hurt.inl), in rooms made
// of boxes. No engine and no maps: what is asked for has to hold in any room, turned any way round.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
struct real_point3d { float x, y, z; };
struct real_vector3d { float i, j, k; };
enum { NONE = -1, BOT_MAX_ACTION_SPOTS = 4 };
static const float k_pi = 3.14159265f, k_bot_steep = 0.72f;
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float wrap_yaw(float a) { while (a > k_pi) a -= 2*k_pi; while (a < -k_pi) a += 2*k_pi; return a; }
static float angle_diff(float a, float b) { return wrap_yaw(b - a); }
static float vec_dist_sq(const real_point3d &a, const real_point3d &b)
{ return (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z); }
static float vec_dist_2d(const real_point3d &a, const real_point3d &b) { return hypotf(a.x-b.x, a.y-b.y); }

// Boxes standing on a floor at z = 0, all turned by `turn` round the origin.
struct s_box { float x0, y0, x1, y1, top; };
static s_box boxes[16];
static int box_count, rays;
static float turn;
static real_point3d world(float x, float y, float z = 0)
{ return { x*cosf(turn)-y*sinf(turn), x*sinf(turn)+y*cosf(turn), z }; }
static bool cast(const real_point3d &a, const real_vector3d &d, float *out)
{
    ++rays;
    const float c = cosf(turn), s = sinf(turn);
    const float o[3] = { a.x*c+a.y*s, -a.x*s+a.y*c, a.z }, v[3] = { d.i*c+d.j*s, -d.i*s+d.j*c, d.k };
    float best = 2;
    if (v[2] < 0 && o[2] >= 0 && -o[2]/v[2] <= 1) best = -o[2]/v[2];
    for (int b = 0; b < box_count; b++) {
        const float lo[3] = { boxes[b].x0, boxes[b].y0, 0 }, hi[3] = { boxes[b].x1, boxes[b].y1, boxes[b].top };
        float t0 = 0, t1 = 1;
        for (int k = 0; k < 3; k++) {
            if (fabsf(v[k]) < 1e-6f) { if (o[k] < lo[k] || o[k] > hi[k]) t1 = -1; continue; }
            float p = (lo[k]-o[k])/v[k], q = (hi[k]-o[k])/v[k];
            if (p > q) { float w = p; p = q; q = w; }
            if (p > t0) t0 = p;
            if (q < t1) t1 = q;
        }
        if (t0 <= t1 && t0 < best) best = t0;
    }
    if (best > 1) return false;
    if (out) *out = best;
    return true;
}
static bool bot_ray_solid(const real_point3d &a, const real_vector3d &d, long, float *t, float *level = 0)
{ if (level) *level = 1; return cast(a, d, t); }
static bool bot_ray_static(const real_point3d &a, const real_vector3d &d, float *t) { return cast(a, d, t); }
static bool bot_has_los(const real_point3d &a, const real_point3d &b, long, long)
{ return !cast(a, { b.x-a.x, b.y-a.y, b.z-a.z }, 0); }
static bool bot_ground_between(const real_point3d &, const real_point3d &, long, float) { return true; }
static bool bot_out_of_bounds(const real_point3d &) { return false; }
static bool inside(const real_point3d &p)
{
    const float c = cosf(turn), s = sinf(turn), x = p.x*c+p.y*s, y = -p.x*s+p.y*c;
    for (int b = 0; b < box_count; b++)
        if (x > boxes[b].x0-0.2f && x < boxes[b].x1+0.2f && y > boxes[b].y0-0.2f && y < boxes[b].y1+0.2f) return true;
    return false;
}
static int surf_find_support(const real_point3d &p, float, float, float) { return inside(p) ? -1 : 0; }
static int bot_surface_place(const real_point3d &) { return -1; }
static struct { bool ready; } g_surf = { true };
static struct { bool ready; int count; } g_places;
static struct { float walk_k; } g_phys = { 0.7f };
struct s_bot_hazard { real_point3d pos; float radius; };
static s_bot_hazard g_hazards[2];
static int g_hazard_count;
struct s_bot_action_spot { real_point3d pos; long tick, source_player_abs; };
static s_bot_action_spot g_action_spots[BOT_MAX_ACTION_SPOTS];
static unsigned bot_rand() { return 7; }
static char last_event[16];
static void tele_event(long, long, const char *what, long, long) { snprintf(last_event, sizeof(last_event), "%s", what); }
#include "../../sdk/online/mp_bots_hurt.inl"
#include "../../sdk/online/mp_bots_stand.inl"

static s_stand_view look(real_point3d me, real_point3d him, float ideal = 7)
{
    s_stand_view v = {};
    v.unit = 1; v.enemy_unit = 2; v.now = 100;
    v.pos = me; v.enemy = him; v.ideal = ideal; v.reach = 20;
    return v;
}
// What makes it a spot at all: he can be shot from the one, cannot see the other, and it is a step between them.
static void check(const s_stand_view &v, const s_bot_stand &s)
{
    assert(stand_sees(s.fire, k_stand_eye, v.enemy, 0.44f, 1, 2));
    assert(stand_hidden(v, v.enemy, s.hide, s.duck));
    assert(vec_dist_2d(s.fire, s.hide) < 1.35f && vec_dist_2d(v.pos, s.fire) < 4.7f && !inside(s.fire) && !inside(s.hide));
}
static void rooms(float angle)
{
    turn = angle;
    s_bot_stand s = {};
    float score = 0;
    const real_point3d me = world(0, 0), him = world(8, 0);
    // Open ground: nothing, and it goes on fighting as it did.
    box_count = 0;
    assert(!stand_find(look(me, him), &s, &score));
    // A pillar off to one side.
    box_count = 1;
    boxes[0] = { 1.0f, 1.2f, 2.4f, 2.6f, 3 };
    rays = 0;
    assert(stand_find(look(me, him), &s, &score) && !s.duck);
    check(look(me, him), s);
    assert(rays < 900);
    // A teammate has that corner: another, or none, but not the one he is in.
    s_stand_view v = look(me, him);
    const real_point3d mate = s.fire;
    v.taken = &mate; v.taken_count = 1;
    s_bot_stand other = {};
    if (stand_find(v, &other, &score)) { check(v, other); assert(vec_dist_2d(other.fire, mate) > 0.8f); }
    // Told to stay round somewhere the pillar is out of reach of.
    const real_point3d post = world(-3, -4);
    v = look(me, him);
    v.leash = &post; v.leash_radius = 1.5f;
    assert(!stand_find(v, &other, &score));
    // A low wall in front: crouched behind it is out of sight, standing is not.
    boxes[0] = { 1.0f, -4, 1.3f, 4, 0.5f };
    assert(stand_find(look(me, him), &s, &score) && s.duck);
    check(look(me, him), s);
    // Too far for a short gun to be any use from any of it.
    boxes[0] = { 1.0f, 1.2f, 2.4f, 2.6f, 3 };
    assert(!stand_find(look(me, world(16, 0), 3), &s, &score));
    // Two corners alike, and a second enemy who can see round behind one of them.
    box_count = 2;
    boxes[0] = { 1.0f, 1.2f, 2.4f, 2.6f, 3 };
    boxes[1] = { 1.0f, -2.6f, 2.4f, -1.2f, 3 };
    const real_point3d second = world(9, 6);
    v = look(me, him);
    v.others = &second; v.other_count = 1;
    assert(stand_find(v, &s, &score));
    check(v, s);
    assert(!stand_sees(second, k_stand_eye, s.hide, k_stand_eye, 3, 1));
    // And one he can see behind both of: no use to it.
    const real_point3d flank = world(-1, 7);
    v.others = &flank;
    assert(!stand_find(v, &s, &score));
}
static void through_a_fight()
{
    turn = 0.4f;
    box_count = 1;
    boxes[0] = { 1.0f, 1.2f, 2.4f, 2.6f, 3 };
    s_bot_stand s = {};
    s_stand_view v = look(world(0, 0), world(8, 0));
    stand_update(s, v, 5, false, true);
    assert(!s.set);
    stand_update(s, v, 5, true, true);
    assert(s.set && !s.reached && s.enemy == 5);
    v.pos = s.fire; v.now += 40;
    stand_update(s, v, 5, true, true);
    assert(s.reached && !strcmp(last_event, "standat"));
    real_point3d out; bool crouch;
    assert(stand_way_out(s, v, v.enemy, &out, &crouch) && !crouch && vec_dist_2d(out, s.hide) < 0.01f);
    // Out of sight for a moment it is still its spot; for ten seconds and more it is not.
    v.now += 60; stand_update(s, v, NONE, false, false);
    assert(s.set);
    s_bot_stand kept = s;
    v.now += 400; stand_update(s, v, NONE, false, false);
    assert(!s.set);
    // He walks round to where he can see behind it: no longer cover.
    s = kept;
    v.now = s.seen_tick + 10;
    v.enemy = s.hide; v.enemy.x += 0.1f;
    assert(!stand_way_out(s, v, v.enemy, &out, &crouch));
    stand_update(s, v, 5, false, true);
    assert(!s.set && !strcmp(last_event, "standoff"));
    // A new life starts with nothing.
    s = kept; v.unit = 9;
    stand_update(s, v, NONE, false, false);
    assert(!s.set && s.unit == 9);
}
static void shots(float angle)
{
    // In a corridor along x, hit from up it, with the wedge a little off into the wall.
    turn = angle;
    box_count = 2;
    boxes[0] = { -30, 1.5f, 30, 2, 3 };
    boxes[1] = { -30, -2, 30, -1.5f, 3 };
    const real_point3d eye = world(0, 0, 0.6f);
    real_point3d at;
    float yaw = wrap_yaw(angle + 0.3f);
    hurt_locate(eye, &yaw, 0, &at);
    assert(fabsf(angle_diff(yaw, angle)) < 0.15f && vec_dist_2d(at, eye) > 9);
    // Heard as well: there. Heard from behind when the wedge says in front: that is somebody else's gun.
    real_point3d heard = world(6, 0.5f);
    yaw = wrap_yaw(angle + 0.3f);
    hurt_locate(eye, &yaw, &heard, &at);
    assert(vec_dist_2d(at, heard) < 0.01f);
    heard = world(-6, 0);
    yaw = angle;
    hurt_locate(eye, &yaw, &heard, &at);
    assert(vec_dist_2d(at, world(-6, 0)) > 12);
    // Gunfire counts when it is his, recent, and near.
    g_action_spots[0] = { world(6, 0), 90, 3 };
    assert(hurt_heard(3, eye, 100, &at) && !hurt_heard(4, eye, 100, &at) && !hurt_heard(3, eye, 200, &at));
    g_action_spots[0].pos = world(25, 0);
    assert(!hurt_heard(3, eye, 100, &at));
    // Hit again from there while turning is the same news; from behind, or much later, it is new.
    assert(hurt_same_way(0.2f, 0.5f, 130, 100) && !hurt_same_way(0.2f, 3.0f, 130, 100) && !hurt_same_way(0.2f, 0.5f, 130, 160));
    assert(!hurt_same_way(0, 0, 0, 5));
}
int main()
{
    for (int k = 0; k < 24; k++) {
        rooms(0.2618f * (float)k + 0.01f);
        shots(0.2618f * (float)k + 0.01f);
    }
    through_a_fight();
    puts("bot stand: ok");
}
