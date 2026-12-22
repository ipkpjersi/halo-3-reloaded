// A decision fixture. No world step, collision geometry, animation or network is simulated.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

#ifndef _WIN32
static unsigned _rotl(unsigned v, int n) { return (v << n) | (v >> (32 - n)); }
#define __forceinline inline
#endif

struct real_vector3d { float i, j, k; };
static float normalize3d(real_vector3d *v)
{
    float length = std::sqrt(v->i * v->i + v->j * v->j + v->k * v->k);
    if (length > 0) {
        v->i /= length;
        v->j /= length;
        v->k /= length;
    }
    return length;
}

struct clock_data { int ticks_per_second; float tick_length; };
static clock_data timing = {30, 1.0f / 30};
static clock_data *game_time_globals = &timing;

struct c_character_physics_component {
    enum { _mode_ground = 1, _mode_flying = 2, _mode_dead = 3, _mode_melee = 6 };
    int m_mode = _mode_ground;
    unsigned m_flags = 2;
    int get_mode() { return m_mode; }
    bool is_sentinel_mode() { return false; }
    c_character_physics_component *get_mode_ground() { return this; }
    float get_landing_velocity() { return 7.5f; }
};
struct object_datum {
    unsigned physics_flags;
    int definition_index;
    long havok_component_index;
    real_vector3d linear_velocity;
    real_vector3d angular_velocity;
};
struct biped_datum {
    object_datum object;
    struct { real_vector3d throttle; } unit;
    struct { c_character_physics_component physics; } biped;
};
struct biped_ground_program_state { signed char airborne_ticks, ticks_since_jump; };
struct biped_definition { struct { struct { float airborne_reaction_time_scale; } ground; } physics; };
struct s_character_physics_move_output_datum { unsigned long flags; };
enum e_motor_program { _motor_program_none = -1, _motor_program_ground, _motor_program_airborne };
enum { _action_none = -1 };
struct c_motor_request {
    float landing = 0;
    void setup_land(int, int, int, float speed) { landing = speed; }
};

static biped_datum actor;
static biped_definition definition;
static biped_ground_program_state state;
static bool jumped, moved, predicted, recent_jump, air_call;
static unsigned long contact_flags;
static int damage_checks, landing_calls;
static bool relaxed, in_air;
static float magnitude_squared3d(const real_vector3d *v) { return v->i*v->i + v->j*v->j + v->k*v->k; }
static biped_datum *object_get_and_verify_type(long, int) { return &actor; }
static bool motor_system_is_relaxed(long) { return relaxed; }
static bool motor_system_in_airborne_state(long) { return in_air; }
static object_datum *object_get(long) { return &actor.object; }
struct c_havok_component {
    unsigned m_flags = 8;
    int writes = 0, activation_requests = 0;
    bool active = false;
    long m_object_postion_controlling_rigid_body_index = 0;
    real_vector3d body_velocity = {};
    long get_rigid_body_count() const { return 1; }
    void set_rigid_body_linear_velocity(long, const real_vector3d *v) { ++writes; body_velocity = *v; }
    void get_rigid_body_linear_velocity(long, real_vector3d *v) { *v = body_velocity; }
    void get_rigid_body_angular_velocity(long, real_vector3d *) { assert(false); }
    void set_rigid_body_angular_velocity(long, const real_vector3d *) { assert(false); }
};
static c_havok_component component;
static bool locked;
static const real_vector3d origin = {};
static const real_vector3d *global_zero_vector3d = &origin;
static bool objects_is_main_thread_with_lock() { return locked; }
static long inl_object_get_ultimate_parent(long index) { return index; }
static c_havok_component *objects_havok_component_get(long) { return &component; }
static c_havok_component *havok_velocity_component_get(long) { return &component; }
static bool havok_component_has_active_entity(c_havok_component *c) { return c->active; }
static void havok_component_activate_rigid_bodies(c_havok_component *c, int) { ++c->activation_requests; }
static short havok_velocity_position_controlling_rigid_body_index(c_havok_component *) { return 0; }
static bool havok_velocity_rigid_body_is_fixed(c_havok_component *, long) { return false; }
static bool havok_velocity_rigid_body_is_keyframed(c_havok_component *, long) { return false; }
struct header { int object_type; };
static header *object_header_get(long) { static header h = {0}; return &h; }
static biped_datum *biped_ground_unit_get(long) { return &actor; }
static biped_datum *biped_airborne_object_get(long) { return &actor; }
static biped_ground_program_state *biped_ground_state_get(biped_datum *) { return &state; }
static biped_definition *tag_get(int, int) { return &definition; }
static bool biped_update_jumping(long) { return jumped; }
static bool biped_airborne_game_is_predicted() { return predicted; }
static void biped_falling_damage(long) { ++damage_checks; }
static void biped_start_landing(long, float speed) { assert(speed == 7.5f); ++landing_calls; }
static void biped_get_camera_velocities(long, real_vector3d *, real_vector3d *) {}
static bool motor_system_biped_move(long, bool air, bool recent, bool, bool,
                                    s_character_physics_move_output_datum *out)
{
    air_call = air;
    recent_jump = recent;
    out->flags = contact_flags;
    return moved;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

static void check_fall_gate()
{
    for (auto test : {clock_data{30, 1.0f / 30}, clock_data{60, 1.0f / 60}}) {
        timing = test;
        for (float multiplier : {-1.0f, 0.0f, 0.5f, 1.0f, 2.0f}) {
            definition.physics.ground.airborne_reaction_time_scale = multiplier;
            const int at30 = multiplier == 2 ? 11 : multiplier == 0.5f ? 3 : 5;
            const int at60 = multiplier == 2 ? 22 : multiplier == 0.5f ? 5 : 11;
            const int threshold = timing.ticks_per_second == 30 ? at30 : at60;
            state.airborne_ticks = static_cast<signed char>(threshold - 1);
            assert(!biped_ground_can_fall(0));
            ++state.airborne_ticks;
            assert(biped_ground_can_fall(0));
        }
    }
    timing = {30, 1.0f / 30};
    definition.physics.ground.airborne_reaction_time_scale = 1;
    auto &physics = actor.biped.physics;
    actor.object.physics_flags = 1U << 9;
    assert(!biped_ground_can_fall(0));
    actor.object.physics_flags = 0;
    physics.m_flags = 0;
    assert(!biped_ground_can_fall(0));
    physics.m_flags = 2;
    physics.m_mode = c_character_physics_component::_mode_flying;
    assert(!biped_ground_can_fall(0));
    physics.m_mode = c_character_physics_component::_mode_ground;
}

static void check_motor_transitions()
{
    c_motor_request request;
    state = {4, 4};
    moved = true;
    assert(biped_ground_move(0, &request) == _motor_program_none);
    assert(recent_jump && !air_call);
    state = {5, 5};
    assert(biped_ground_move(0, &request) == _motor_program_airborne);
    assert(!recent_jump);
    state.airborne_ticks = 0;
    jumped = true;
    assert(biped_ground_move(0, &request) == _motor_program_airborne);
    jumped = false;
    contact_flags = 2;
    assert(biped_ground_move(0, &request) == _motor_program_none);
    assert(landing_calls == 1);
    assert(biped_airborne_move(0, &request) == _motor_program_ground);
    assert(air_call && request.landing == 7.5f && damage_checks == 0);
    moved = false;
    assert(biped_airborne_move(0, &request) == _motor_program_none);
    assert(damage_checks == 1);
    moved = true;
    contact_flags = 1;
    predicted = true;
    assert(biped_airborne_move(0, &request) == _motor_program_none);
    assert(damage_checks == 1);
    predicted = false;
    assert(biped_airborne_move(0, &request) == _motor_program_none);
    assert(damage_checks == 2);
}

static void check_clamp()
{
    real_vector3d normal = {1, 0, 0}, change = {-6, 0, 0}, result;
    bool started = false;
    auto clamp = [&](bool boost) {
        return character_physics_mode_ground_clamp_velocity_change(
            &normal, &change, &result, 30.0f, boost, &started);
    };
    assert(clamp(false) && !started && std::fabs(result.i + 1.0f) < 0.00001f);
    assert(clamp(true) && started && std::fabs(result.i + 50.0f / 30) < 0.00001f);
    change = {-0.8f, 0, 0};
    started = false;
    assert(!clamp(true) && !started && result.i == change.i);
}

static void check_velocity_handoff()
{
    // Keep the body inactive and vary the caller's activation request independently.
    const real_vector3d fall = {0, 0, -0.25f}, zero = {};
    actor.unit.throttle = {};
    assert(!biped_should_remain_active(0));
    motor_system_biped_set_desired_velocities(0, &fall, nullptr, false);
    assert(actor.object.linear_velocity.k == fall.k);
    assert(component.writes == 0 && component.activation_requests == 0);
    real_vector3d observed;
    locked = true;
    object_get_velocities(0, &observed, nullptr);
    assert(observed.k == 0);
    locked = false;
    object_get_velocities(0, &observed, nullptr);
    assert(observed.k == fall.k);
    locked = true;
    component.m_object_postion_controlling_rigid_body_index = -1;
    object_get_velocities(0, &observed, nullptr);
    assert(observed.k == fall.k);
    component.m_object_postion_controlling_rigid_body_index = 0;

    actor.unit.throttle.i = 0.02f;
    assert(biped_should_remain_active(0));
    motor_system_biped_set_desired_velocities(0, &fall, nullptr, true);
    assert(component.writes == 1 && component.activation_requests == 1);
    object_get_velocities(0, &observed, nullptr);
    assert(observed.k == fall.k);
    actor.object.physics_flags = 1U << 9;
    object_get_velocities(0, &observed, nullptr);
    assert(observed.k == 0);
    motor_system_biped_set_desired_velocities(0, &zero, nullptr, true);
    assert(actor.object.linear_velocity.k == 0);
    assert(component.writes == 1 && component.activation_requests == 1);

    actor.object.physics_flags = 0;
    component.active = true;
    motor_system_biped_set_desired_velocities(0, &fall, nullptr, false);
    assert(component.writes == 2 && component.activation_requests == 1);
    actor.unit.throttle = {};
    in_air = true;
    assert(biped_should_remain_active(0));
    relaxed = true;
    assert(!biped_should_remain_active(0));
}

int main()
{
    check_fall_gate();
    check_motor_transitions();
    check_clamp();
    check_velocity_handoff();
    std::puts("Biped fall gates, transitions, landing, clamp, inactive-body handoff and velocity reads passed");
}
