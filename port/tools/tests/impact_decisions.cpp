// Inputs are synthetic. Observe the request before health, motor and network processing.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "fixture_vectors.h"

#ifndef __forceinline
#define __forceinline inline
#endif
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define PIN(x,a,b) MIN(MAX(x,a),b)
#define FLAG(i) (1u<<(i))
#define TEST_BIT(x,b) (((x) >> (b)) & 1)
#define TAG_BLOCK_GET_ELEMENT(block,index,type) (&model_damage)
constexpr int NONE = -1;
constexpr float k_real_epsilon = 0.0001f;
using real = float;
struct s_melee_clamp_data { real_vector3d initial_velocity; };
struct s_melee_magnitude { float value; };
struct s_melee_adjustment { real_vector3d offset, previous; };
struct s_rate_input { unsigned long flags; float maximum; long target_unit_index, count; };
struct clock_data { float tick_length; } clock_state;
#define TLS_GAME_TIME_GLOBALS (&clock_state)
float magnitude3d(const real_vector3d *v) { return sqrtf(magnitude_squared3d(v)); }
float square_root(float f) { return sqrtf(f); }
void normalize3d_with_default(real_vector3d *,real_vector3d *) { assert(false); }
void limit3d(real_vector3d *,float) { assert(false); }
real_point3d origin{}, *global_origin3d = &origin;
real_vector3d zero{}, up_axis{0,0,1};
auto global_zero_vector3d = &zero, global_up3d = &up_axis;

struct s_damage_owner {
    long object_index, player_index, team;
    void set(long s,long p,long t) { *this = {s,p,t}; }
};
const s_damage_owner k_damage_owner_unknown{-1,-1,-1};
struct s_vehicle_auto_control { bool active; s_damage_owner damage_owner; } control;
auto vehicle_get_auto_control(int, long) { return &control; }
struct physics_state {
    int mode;
    bool immune;
    int get_mode() const { return mode; }
    bool is_immune_to_collision_damage() { return immune; }
    auto get_mode_dead() { return this; }
    void set_death_node_acceleration(int,real_vector3d *) { assert(false); }
};
enum e_object_type { _object_type_biped, _object_type_vehicle };
struct object_datum {
    struct { e_object_type type; long parent_object_index; int definition_index;
             long first_child_object_index, next_object_index; } object;
    real_vector3d linear_velocity;
    long parent;
    e_object_type object_type;
    int collision_damage_scale;
    struct { int type_state; } vehicle;
    struct { long driver_object_index, actor_index, player_index, team, death_state, gunner_object_index;
             unsigned unit_flags;
             float boost_time, boost_decay_time; short parent_seat_index; } unit;
    struct { physics_state physics; } biped;
    s_damage_owner damage_owner;
    int definition_index, havok_component_index, location;
    unsigned physics_flags, damage_flags;
    float body_vitality, maximum_body_vitality, shield_vitality, maximum_shield_vitality;
} objects[3];
using s_damage_object_datum = object_datum;
using unit_datum = object_datum;
using biped_datum = object_datum;
using vehicle_datum = object_datum;
struct s_object_header { e_object_type object_type; object_datum *datum; } headers[3];
struct header_table { s_object_header *data; } table{headers}, *object_header_data = &table;
auto object_header_get(long i) { return &headers[i]; }
long datum_index_to_absolute_index(long i) { return i; }
auto unit_get(long i) { return &objects[i]; }
float real_constant_pool_zero() { return 0; }
float real_constant_pool_one() { return 1; }
constexpr float k_real_one_thousandth_storage = 0.001f;
auto object_get(long i) { assert(i >= 0 && i < 3); return &objects[i]; }
auto havok_collision_damage_get_object_datum(long i) { return object_get(i); }
auto havok_collision_damage_get_object_type(long i) { return headers[i].object_type; }
void object_get_origin(long id, real_point3d *p) { *p = {float(id),0,0}; }
bool predicted, distributed;
namespace game_simulation {
bool game_is_distributed() { return distributed; }
bool game_is_predicted() { return predicted; }
}
bool game_team_is_ally(long a, long b) { return a == b; }
bool game_is_campaign() { return false; }
int mover_get_motor_program(long) { return 0; }
constexpr int _vehicle_type_turret = 5;
int vehicle_get_type(object_datum *) { assert(false); return 0; }
struct reference { int index; };
struct globals {
    struct { int game_mode, campaign_difficulty; } options;
    reference breakable_surface_damage, collision_damage;
} data{{2,0},{2},{3}}, *game_globals = &data;
auto havok_collision_damage_get_game_globals() { return &data; }
struct s_collision_damage_definition { float v[10]; };
s_collision_damage_definition profiles[] = {
    {{1,1,2,6,0.2f,1,1,2,1,1}}, // defaults
    {{1,0.5f,0,0,0,0,0,0,0,0}},
    {{2,0.5f,0,0,0,0,0,0,0,0}},
};
struct damage_definition {
    struct { float lower, upper; } damage_upper_bound;
    float damage_lower_bound;
};
struct s_damage_effect_definition {
    damage_definition damage;
    float aoe_spike_damage_bump;
} effect{{{100,100},0},0};
struct s_object_definition {
    e_object_type object_type;
    reference model, material_effects;
    int sweetener_size;
    reference collision_damage, boost_collision_damage;
    float boost_peak_time, boost_decay_time;
} defs[] = {
    {_object_type_biped,{-1},{-1},0,{-1},{-1},1,1},
    {_object_type_vehicle,{-1},{-1},0,{4},{5},2,1},
};
using unit_definition = s_object_definition;
using vehicle_definition = s_object_definition;
void *tag_get(int,long index) {
    assert(index >= 0 && index <= 5);
    if (index >= 3) return &profiles[index-3];
    if (index == 2) return &effect;
    return &defs[index];
}
struct s_model_definition { struct { int count; } damage_info; };
struct s_model_damage_info { int collision_damage_reporting_type; } model_damage;
#include "impact_contacts.h"
struct c_havok_component {
    struct c_rigid_body {
        real_vector3d m_pre_simulation_linear_velocity, m_pre_simulation_angular_velocity;
    } m_rigid_bodies[1];
    long index;
    phys_rigid_body rigid;
    long get_object_index() { return index; }
    auto havok_component_get_rigid_body(long) { return &rigid; }
    bool calculate_impulse(long,long,long,float *,real_point3d *,real_vector3d *);
    int get_rigid_body_count() { return 1; }
    auto get_rigid_body_pre_simulation_linear_velocity(int) { return &m_rigid_bodies[0].m_pre_simulation_linear_velocity; }
    bool get_rigid_body_is_fixed(long) { assert(false); return false; }
    void set_rigid_body_linear_velocity(long,real_vector3d *) { assert(false); }
    void set_rigid_body_angular_velocity(long,real_vector3d *) { assert(false); }
} body, victim;
auto object_get_and_verify_type(long i,unsigned) { return object_get(i); }
auto havok_component_get(long i) { assert(i == 1); return &body; }
auto havok_collision_damage_get_havok_component(int) { return &body; }
long havok_collision_damage_controlling_rigid_body_index(c_havok_component *) { return 0; }
using c_global_material_type = int;
using e_sweetener_size = int;
constexpr int _effect_type_collision_damage = 1, _action_none = 0;
void havok_collision_damage_material_effect_new(...) { assert(false); }
int damage_reporting_info_build(int a,int) { return a; }
struct s_damage_data {
    int effect, reporting_info;
    real_vector3d direction;
    real_point3d position, origin;
    float amount, multiplier;
    bool close, in_range;
    s_damage_owner owner;
    long damage_owner_object_index;
    unsigned flags;
} captured;
// The impact path sets flag 8, so the team/difficulty path must stay unused.
constexpr int TLS_RANDOM_SEED = 0, _game_team_player = 0;
using e_game_team = int;
unsigned random_seed_next(int) { assert(false); return 0; }
void ai_adjust_damage(long,long,s_damage_data *,float *) { assert(false); }
object_datum *object_try_and_get_and_verify_type(long,int) { assert(false); return nullptr; }
bool game_engine_running() { assert(false); return false; }
long damage_unit_get_player_index(long) { assert(false); return -1; }
float game_engine_spawn_influencers_add_ally_bias(long,long) { assert(false); return 0; }
bool game_team_is_enemy(int,int) { assert(false); return false; }
float game_difficulty_get_value_by_difficulty(int,int) { assert(false); return 0; }
bool edited;
bool game_engine_is_object_being_edited(long,long *) { return edited; }
extern "C" float damage_compute_amount(s_damage_data *,const s_damage_effect_definition *,
                                       const damage_definition *,long,bool *);
float computed_amount;
int submissions, stuns;
void damage_data_new(s_damage_data *d,long id) {
    *d = {};
    d->effect = id;
    d->damage_owner_object_index = NONE;
    d->owner = k_damage_owner_unknown;
    d->amount = d->multiplier = 1;
}
void object_cause_damage(s_damage_data *d,long id,int,int,int,void *) {
    assert(id == 0);
    bool scaled = true;
    computed_amount = damage_compute_amount(d,&effect,&effect.damage,id,&scaled);
    assert(!scaled);
    captured = *d;
    ++submissions;
}
struct c_motor_request { void setup_stun(int) {} };
void motor_system_submit(long id,c_motor_request *) { assert(id == 0); ++stuns; }

constexpr int _sweetener_size_large = 2, _unit_seat_boarding_seat_bit = 1;
bool boarding;
bool unit_seat_test_flag(long, unsigned short, int) { return boarding; }
enum { PD_IMPULSE, PD_COLLISION };
int collision_events;
bool event_qualified;
int pd_scaled(float x, int factor) { return int(x * factor); }
#define PD_ADD(...) ((void)0)
void PD_EVENT(int type, int, int, int, int result) {
    if (type == PD_COLLISION) { ++collision_events; event_qualified = result; }
}

#include "decisions.inc"

bool near(float a,float b) { return std::fabs(a-b) < 0.00001f; }

void setup() {
    for (int i = 0; i < 3; ++i) {
        auto &o = objects[i];
        o = {};
        o.object.definition_index = o.definition_index = i == 1;
        o.object.type = i == 1 ? _object_type_vehicle : _object_type_biped;
        o.havok_component_index = i;
        o.object.parent_object_index = NONE;
        o.object.first_child_object_index = o.object.next_object_index = NONE;
        o.unit = {NONE,NONE,NONE,i,0,NONE,0,0,0,-1};
        headers[i] = {o.object.type,&o};
    }
    body = {};
    body.index = 1;
    victim = {};
    objects[0].body_vitality = 0.5f;
    objects[0].maximum_body_vitality = 100;
    objects[0].shield_vitality = 0.25f;
    objects[0].maximum_shield_vitality = 40;
    objects[1].unit.driver_object_index = 2;
    objects[1].damage_owner = {10,11,12};
    objects[2].unit.player_index = 42;
    control = {false,{90,91,92}};
    predicted = distributed = edited = boarding = false;
    data.options.game_mode = 2;
}

bool hit(float impulse, float victim_speed = 0, float vehicle_speed = 4) {
    s_collision_damage_definition target{}, car{};
    assert(havok_collision_damage_collision_damage_definition_get(0,&target));
    assert(havok_collision_damage_collision_damage_definition_get(1,&car));
    *body.get_rigid_body_pre_simulation_linear_velocity(0) = {vehicle_speed,0,0};
    submissions = stuns = 0;
    captured = {};
    bool result = havok_collision_damage_apply_impact_damage(
        &target,&car,&origin,0,victim_speed,nullptr,&up_axis,1,0,impulse);
    assert(submissions == (result && !predicted ? 1 : 0));
    assert(stuns == submissions);
    return result;
}

void impact() {
    setup();
    assert(!hit(2) && hit(std::nextafter(2.0f,3.0f)));
    assert(!hit(10,1,1.49f) && hit(10,1,1.5f));
    assert(!hit(4,8,4) && hit(8,8,4));
    assert(hit(4) && near(captured.amount,0.6f) && near(captured.multiplier,0.6001f));
    assert(near(computed_amount,36.006f));
    assert(captured.flags & FLAG(15));
    assert(hit(6) && captured.amount == 1 && near(captured.multiplier,0.8001f));
    assert(near(computed_amount,80.01f));
    assert(!(captured.flags & FLAG(15)));
    edited = true;
    assert(hit(6) && computed_amount == 0);
    edited = false;
    assert(hit(20) && captured.amount == 1);
    objects[1].unit.team = 0;
    assert(!hit(4) && hit(8) && near(captured.amount,0.6f));
    distributed = true;
    assert(hit(8) && submissions == 1);
    predicted = true;
    assert(hit(8) && !submissions && !stuns);
    predicted = false;
    objects[0].biped.physics.mode = 6;
    assert(!hit(8));
    objects[0].biped.physics.mode = 0;
    objects[0].biped.physics.immune = true;
    assert(!hit(8));
    distributed = false;
    assert(havok_collision_damage_can_damage_objects(0,2));
    distributed = true;
    assert(!havok_collision_damage_can_damage_objects(0,2));
}

void hierarchy() {
    setup();
    *body.get_rigid_body_pre_simulation_linear_velocity(0) = {5,0,0};
    auto collide = [](float speed, float relative, bool valid) {
        submissions = stuns = collision_events = 0;
        havok_collision_damage_apply_impact_to_hierarchy(
            &profiles[0],&profiles[1],&origin,0,speed,&up_axis,&up_axis,1,0,relative,valid,8);
        assert(collision_events == 1);
    };
    collide(5,4,true);
    assert(event_qualified && submissions == 1 && stuns == 1);
    predicted = distributed = true;
    collide(5,4,true);
    assert(event_qualified && !submissions && !stuns);
    predicted = distributed = false;
    data.options.game_mode = 1;
    collide(5,4,true);
    assert(event_qualified && submissions == 2 && stuns == 1);
    assert((captured.flags & FLAG(14)) && captured.owner.player_index == 42);
    collide(5,4,false);
    assert(submissions == 1 && !(captured.flags & FLAG(14)));
    collide(4,2,true);
    assert(!event_qualified && !submissions);
    collide(5,2,true);
    assert(!event_qualified && submissions == 1 && stuns == 0);
    assert(captured.damage_owner_object_index == NONE);
    // A seated child enters the list unless the seat is marked for boarding.
    objects[0].object.first_child_object_index = 2;
    objects[2].object.parent_object_index = 0;
    objects[2].unit.parent_seat_index = 0;
    int ids[513]{};
    havok_collision_damage_collect_objects(0,ids);
    assert(ids[0] == 2 && ids[1] == 0 && ids[2] == 2);
    boarding = true;
    ids[0] = 0;
    havok_collision_damage_collect_objects(0,ids);
    assert(ids[0] == 1 && ids[1] == 0);
}

void contacts_to_request() {
    setup();
    contacts[0] = {1,{0,1,0},{1,0,0}};
    contacts[1] = {1,{0,-1,0},{1,0,0}};
    contacts[2] = {2,{99,0,0},{0,1,0}};
    float impulse = -1;
    real_point3d position;
    real_vector3d normal;
    assert(!victim.calculate_impulse(0,NONE,0,&impulse,&position,&normal) && impulse == -1);
    auto measure = [&] {
        assert(victim.calculate_impulse(0,1,0,&impulse,&position,&normal));
        return impulse;
    };
    *body.get_rigid_body_pre_simulation_linear_velocity(0) = {8,0,0};
    assert(near(measure(),4));
    assert(position.x == 0 && position.y == 0 && normal.i == 1 && normal.j == 0);
    submissions = stuns = 0;
    havok_collision_damage_apply_impact_to_hierarchy(
        &profiles[0],&profiles[1],&position,0,0,&normal,&zero,1,0,impulse,true,impulse);
    assert(submissions == 1 && stuns == 1 && near(computed_amount,36.006f));
    assert(captured.owner.player_index == 42);
    contacts[1].position.y = 1;
    assert(near(measure(),2));
    body.rigid.motion = k_motion_type_fixed;
    assert(near(measure(),8));
    contacts[1].normal.i = -1;
    assert(near(measure(),0) && normal.k == 1);
}

void boost() {
    setup();
    assert(!hit(2));
    objects[1].unit.boost_time = 0.5f;
    assert(near(unit_compute_boost_fraction(1),0.25f));
    assert(hit(2) && near(captured.amount,0.6f));
    objects[1].unit.boost_decay_time = 0.5f;
    assert(!hit(2));
    objects[0].collision_damage_scale = 40;
    assert(!hit(4) && hit(8) && near(captured.amount,0.6f));
    s_collision_damage_definition car{};
    assert(havok_collision_damage_collision_damage_definition_get(1,&car));
    assert(car.v[2] == 2 && car.v[3] == 6 && car.v[4] == 0.2f);
}

void attribution() {
    setup();
    assert(hit(4) && captured.owner.player_index == 42 && captured.owner.object_index == 2);
    assert(captured.damage_owner_object_index == 1);
    control.active = true;
    assert(hit(4) && captured.owner.object_index == 90 && captured.owner.player_index == 91);
    control.active = false;
    objects[1].unit.driver_object_index = NONE;
    assert(hit(4) && captured.owner.object_index == 10);
    objects[1].unit.actor_index = 8;
    assert(hit(4) && captured.owner.object_index == 1 && captured.owner.player_index == NONE);
    s_damage_owner owner{};
    damage_compute_damage_owner_from_object_index(NONE,&owner);
    assert(owner.object_index == NONE);
}

void melee() {
    clock_state.tick_length = 1.0f/30;
    s_rate_input input{0,0,NONE,8};
    assert(near(character_physics_mode_melee_predict_ticks(&input,2),6.5f));
    input.maximum = 2;
    assert(near(character_physics_mode_melee_predict_ticks(&input,5),6.5f));
    clock_state.tick_length = 1.0f/60;
    assert(near(character_physics_mode_melee_predict_ticks(&input,2),11.5f));
    s_melee_clamp_data start{{2,0,0}};
    auto clamp = [&](real_vector3d v, float x, float z, bool changed) {
        assert(character_physics_mode_melee_clamp_velocity(&start,&v) == changed);
        assert(near(v.i,x) && near(v.k,z));
    };
    clamp({2,0,0},2,0,false);
    clamp({6,0,0},2.8f,0,true);
    clamp({-2,0,0},0,0,true);
    clamp({2,0,1},2,0.3f,true);
    clamp({2,0,-1},2,-1,false);
}

int main() {
    impact();
    hierarchy();
    contacts_to_request();
    boost();
    attribution();
    melee();
    std::puts("Contact impulse, impact and absolute damage, prediction, attribution, boost and melee checks passed");
}
