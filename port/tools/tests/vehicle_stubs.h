// One vehicle, one body and four contact points. No geometry queries or Havok world.
struct real_vector2d { float i, j; };
struct real_vector3d { float i, j, k; };
using real_point3d = real_vector3d;
struct real_quaternion { real_vector3d v; float w; };
struct real_matrix3x3 { real_vector3d up; };
struct real_matrix4x3 { real_matrix3x3 rotation; real_point3d position; };

float magnitude2d(const real_vector2d *v) { return std::hypot(v->i, v->j); }
float dot_product3d(const real_vector3d *a, const real_vector3d *b) {
    return a->i*b->i + a->j*b->j + a->k*b->k;
}
float magnitude_squared3d(const real_vector3d *v) { return dot_product3d(v, v); }
void scale_vector3d(const real_vector3d *a, float s, real_vector3d *out) {
    *out = {a->i*s, a->j*s, a->k*s};
}
float normalize3d(real_vector3d *v) {
    float d = sqrtf(magnitude_squared3d(v));
    if (d) scale_vector3d(v, 1/d, v);
    return d;
}
void point_from_line3d(const real_vector3d *a, const real_vector3d *b, float t, real_vector3d *out) {
    *out = {a->i+t*b->i, a->j+t*b->j, a->k+t*b->k};
}
void add_vectors3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    point_from_line3d(a,b,1,out);
}
void subtract_vectors3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    point_from_line3d(a,b,-1,out);
}
void vector_from_points3d(const real_point3d *a, const real_point3d *b, real_vector3d *out) {
    subtract_vectors3d(b,a,out);
}
void cross_product3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    *out = {a->j*b->k-a->k*b->j, a->k*b->i-a->i*b->k, a->i*b->j-a->j*b->i};
}

struct clock_data { float tick_length; int rate; } clock_state;
#define TLS_GAME_TIME_GLOBALS (&clock_state)
auto tls_game_time_globals() { return &clock_state; }
float game_tick_length() { return clock_state.tick_length; }
int game_tick_rate() { return clock_state.rate; }
float game_ticks_to_seconds(float t) { return t * game_tick_length(); }
long game_seconds_to_ticks_round(float t) { return long(t * game_tick_rate() + 0.5f); }
constexpr float k_real_epsilon = 0.0001f, global_lean_pivot_offset = 1.3f;
real_vector3d origin{}, up_axis{0,0,1}, forward_axis{1,0,0};
auto global_up3d = &up_axis, global_origin3d = &origin, global_forward3d = &forward_axis;
int sounds;
void object_impulse_sound_new(long, long, int, real_vector3d *, real_vector3d *, float) { ++sounds; }

struct vehicle_datum {
    struct { int definition_index, havok_component; real_vector3d forward, translational_velocity; } object;
    struct {
        struct { real_vector2d xy; float i; } throttle;
        float throttle_scale;
        int driver_object_index, control_flags;
    } unit;
    struct { int grounded; } vehicle;
} car;
void set_input(float x, float y) { car.unit.throttle = {{x,y},x}; }
struct s_havok_vehicle_friction_point_definition { unsigned flags; } points[4];
struct s_havok_vehicle_physics_definition { s_tag_block friction_points, anti_gravity_points; };
struct vehicle_definition { s_havok_vehicle_physics_definition havok_vehicle_physics; } definition;
struct s_friction_vehicle_physics_point_datum {
    float forward_velocity;
    bool grounded, sliding, braking;
    real_matrix4x3 matrix;
    real_point3d position;
};
struct s_havok_vehicle_physics_instance {
    s_havok_vehicle_physics_definition *definition;
    s_friction_vehicle_physics_point_datum friction_points[4];
    struct { float strength; } anti_gravity_points[1];
    int previous_grounded_friction_point_count, previous_active_anti_gravity_point_count;
    float mass, load_torque;
    real_matrix4x3 world_matrix;
} world;
struct s_vehicle_human_jeep_definition {
    s_vehicle_engine_definition engine;
    float wheel_circumference;
} jeep_def;
struct s_vehicle_human_tank_definition {
    s_vehicle_engine_definition engine;
    float wheel_circumference;
    struct { float positive_limit; } forward_differential, reverse_differential;
} tank_def;
#include "units/vehicle_counters.h"
struct c_vehicle_type_human_jeep {
    s_vehicle_engine engine;
    c_vehicle_stop_counter stop_counter;
    c_vehicle_braking_counter braking_counter;
    float turning_value, steering_value, velocity_value;
    bool e_braking;
    real_vector3d up;
    void update_physics(long,s_havok_vehicle_physics_instance *);
} jeep;
struct c_vehicle_type_human_tank {
    s_vehicle_engine m_engine;
    c_vehicle_stop_counter m_stop_counter;
    float m_left_tread_position, m_right_tread_position, m_differential;
    void compute_tread_speeds(long,float *,float *);
    void update_physics(long,s_havok_vehicle_physics_instance *);
} tank;
constexpr int _object_mask_vehicle = 2;
auto object_get(long) { return &car; }
auto object_get_and_verify_type(long, int) { return &car; }
auto tag_get(int, int) { return &definition; }
auto human_jeep_physics_vehicle_get(long) { return &car; }
auto human_jeep_vehicle_definition_get(int) { return &jeep_def; }
float human_jeep_game_tick_length() { return game_tick_length(); }
auto human_tank_vehicle_get(long) { return &car; }
auto human_tank_get_definition(int) { return &tank_def; }
void human_tank_physics_get_throttle(long, real_vector3d *v) {
    auto xy = car.unit.throttle.xy;
    *v = {xy.i * car.unit.throttle_scale, xy.j * car.unit.throttle_scale, 0};
}

// The tests supply straight wheels and identity rotation and inertia.
void human_jeep_matrix4x3_rotation_from_quaternion(real_matrix4x3 *, real_quaternion *) { assert(false); }
void matrix4x3_compute_product(real_matrix4x3 *, real_matrix4x3 *, real_matrix4x3 *) { assert(false); }
void matrix3x3_multiply(real_matrix3x3 *, real_matrix3x3 *, real_matrix3x3 *) {}
auto matrix3x3_transpose(real_matrix3x3 *a, real_matrix3x3 *) { return a; }
void matrix3x3_transform_vector(real_matrix3x3 *, real_vector3d *v, real_vector3d *out) { *out = *v; }
real_vector3d linear, angular, platform, written_linear, written_angular, applied_force;
bool allow_damping, moving;
struct c_havok_component {
    void get_rigid_body_inverse_inertia_tensor(int, real_matrix3x3 *out) { *out = {}; }
    void set_rigid_body_angular_velocity(long, real_vector3d *v) { written_angular = *v; }
} body;
auto havok_vehicle_physics_component_datum_get(int) { return &body; }
long havok_vehicle_physics_controlling_body_index(c_havok_component *) { return 0; }
void apply_rigid_body_linear_velocity(c_havok_component *, long, real_vector3d *v) { written_linear = *v; }
void object_get_velocities(long, real_vector3d *v, real_vector3d *w) {
    *v = linear;
    if (w) *w = angular;
}
bool object_get_early_mover_local_space_velocity(long, real_point3d *, real_vector3d *v,
                                                real_vector3d *w, bool, bool) {
    *v = platform;
    *w = {};
    return moving;
}
bool havok_vehicle_physics_compute(s_havok_vehicle_physics_instance *, bool, real_vector3d *f,
                                    real_vector3d *t, const real_point3d *) {
    *f = applied_force;
    *t = {};
    return allow_damping;
}
