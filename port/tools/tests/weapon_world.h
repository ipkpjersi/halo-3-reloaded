// Small stand-ins around the extracted functions. Unexpected subsystems fail closed.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include "items/weapon_definition_flags.h"

constexpr long NONE = -1, gun = 1, owner = 2, partner = 3, first_object = 8;
using datum_index = long;
#include "items/weapon_control_flags.h"
enum { _string_id_idle, _string_id_fire_1, _string_id_fire_2, _string_id_chamber_1,
       _string_id_chamber_2, _string_id_reload_1, _string_id_charged_2, _string_id_ready,
       _string_id_put_away, _string_id_disabled, _string_id_default, _string_id_dual,
       _string_id_current, _weapon_state_put_away=10 };
using e_unit_messages = int;
using e_sound_type = int;
using e_ai_sound_volume = int;
using e_animation_frame_event_types = int;
enum { _action_primary_weapon_primary_reload, _action_primary_weapon_secondary_reload,
       _action_secondary_weapon_primary_reload, _action_secondary_weapon_secondary_reload,
       _unit_message_idle = 10, _unit_message_overheat_enter, _unit_message_overheat_exit,
       _unit_message_reload_finished, _unit_message_fully_charged, _animation_frame_event_type_primary_keyframe };
bool bit_test(unsigned long v, int b) { return (v & (1ul << b)) != 0; }
#define TEST_BIT bit_test
#define test_bit bit_test
#define SET_BIT(v,b,on) ((v) = (on) ? ((v) | (1ul << (b))) : ((v) & ~(1ul << (b))))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define PIN(v,a,b) MIN(MAX(v,a),b)
template<class E=int, class T=unsigned long, int N=32> struct c_flags {
    T bits;
    void set(int b, bool on) { SET_BIT(bits,b,on); }
    bool test(int b) const { return bit_test(bits,b); }
    T get_unsafe() const { return bits; }
};
struct s_projectile_targeting_data { long object_index; short model_target_index; };
struct s_weapon_trigger_definition {
    short behavior, input, primary_barrel, barrel_index, primary_action, secondary_action, prediction_type;
    long flags, charging_damage_response, charging_effect, cancelled_trigger_throw;
    long charging_damage, release_damage, release_effect, overcharged_action;
    float charging_time, charged_time, release_time, lock_time, locked_time;
    float autofire_time, autofire_threshold, tracking_time, charging_age_degeneration;
};
struct s_barrel_firing_effect {
    short shot_count_lower_bound, shot_count_upper_bound;
    struct { long index; } effects[4], damage_effects[4], rider_damage_effects[4];
};
struct s_weapon_barrel_definition {
    unsigned long flags;
    short minimum_rounds, rounds_per_shot, magazine_index, shots_minimum, shots_maximum;
    short prediction_type, firing_noise, firing_recoil_function, tracer_frequency, distribution_function, projectile_count;
    long marker_name, projectile_index, secondary_projectile_index, damage_effect_index, crate_index, first_person_offset_count;
    real_point3d *first_person_offsets;
    unsigned char damage_reporting_type;
    long firing_effect_count;
    s_barrel_firing_effect *firing_effects;
    float rounds_per_second_lower, rounds_per_second_upper, recovery_time, recovery_fraction;
    float error_rate, error_rate_b, dual_error_rate, dual_error_decay_rate, error_decay_rate, error_decay_rate_b;
    float heat_recovery_threshold, amount_a, amount_b, firing_recoil_minimum, firing_recoil_maximum;
    float ejection_port_recovery_time, ejection_port_recovery_rate, illumination_recovery_rate;
    float rate_of_fire_acceleration, rate_of_fire_deceleration, firing_effect_threshold, firing_noise_scale;
    float direction_error_lower, direction_error_upper, dual_error_lower, dual_error_upper, dual_error_minimum;
    float error_lower, error_upper, error_minimum, spread_angle, dual_damage_scale, crate_velocity;
};
struct s_weapon_magazine_definition { long flags; short rounds_loaded_maximum, rounds_recharged, rounds_reload;
    long chamber_effect, reload_effect;
    float chamber_time; };
struct s_tag_block { long count; };
struct weapon_definition {
    c_flags<> m_flags;
    short trigger_count, barrel_count, reload_interrupt_mode, tracking_type;
    s_weapon_trigger_definition triggers[2];
    mutable s_weapon_barrel_definition barrels[2];
    struct : s_tag_block { s_weapon_magazine_definition data[2]; } magazines;
    long depleted_effect, overheated_effect, overheated_damage_effect, turn_on_effect, turn_off_effect;
    float heat_rate_scale, overheated_threshold, heat_recovery_threshold, heat_loss_age_scale;
    float heat_loss_per_second, overheated_heat_loss_per_second, turn_on_speed, turn_off_speed;
    float heat_detonation_threshold, heat_detonation_fraction, misfire_start, misfire_chance;
    float active_camo_ding, active_camo_regrowth_rate;
};
struct object_datum {
    long definition_index, parent_object_index, damage_flags, physics_flags, havok_component_index, flags, object_type;
    long gamestate_index;
    float shield_vitality, maximum_shield_vitality;
    struct { long offset, size; } animation, node_matrices;
};
struct weapon_datum {
    union { struct { object_datum object; long inventory_flags, owner_relation, unit_object_index; } item; long definition_index; };
    union { unsigned short flags; c_flags<int,unsigned short,16> weapon_flags; };
    unsigned short control_flags;
    unsigned char analog_trigger, previous_analog_trigger, trigger_reference, prediction_ticks, analog_value;
    signed char trigger_direction, trigger_ticks, current_state_ticks;
    short weapon_state;
    struct {
        struct { void clear() {} } animation_id;
        long animation_graph_index, animation_name, secondary;
        float authored_time;
    } first_person_emulation;
    short ready_ticks, time_184, ready_for_use_timer, turn_on_timer, queued_projectile_count;
    long tracked_object_index, target_time, overheated_effect_index, game_time_last_fired;
    float heat, age, predicted_age, f198, f1a0, current_power;
    s_weapon_barrel barrels[2];
    s_weapon_trigger triggers[2];
    s_weapon_magazine magazines[2];
};
struct unit_definition { long flags; };
struct s_aim_assist_targeting_result {
    union { long target_object_index, object_index; };
    union { long model_target, entry_index; };
    float primary_autoaim_level;
};
struct s_object_definition { struct { long index; } model; long autoaim_flags; };
using biped_definition = s_object_definition;
struct s_model_target { long flags; };
struct s_model_definition { struct { long count; s_model_target *address; } targets; };
struct action_request {
    long type;
    struct { long type, target, weapon_slot; } melee_player;
};
struct unit_datum {
    object_datum object;
    struct Fields {
        long player_index, actor_index, gunner_object_index, parent_seat_index;
        struct { short weapon_indices[2]; } current_weapon_set;
        long weapon_object_indices[4];
        short current_weapon_index, secondary_weapon_index, current_weapon_indices[2];
#ifdef REPLAY_HANDS
        unsigned char dual_error_ticks[2];
#endif
        s_aim_assist_targeting_result targeting;
    } unit;
};
struct s_object_header { void *datum; unsigned long object_type; };
struct s_damage_owner { long index; };
struct World {
    weapon_datum weapon, other;
    weapon_definition def;
    s_barrel_firing_effect effects;
    unit_datum unit, parent;
    unit_definition unit_def;
    s_model_target target;
    s_model_definition model_def;
    s_object_definition obj_def;
    action_request action;
    float distance;
    bool controlled;
    s_object_header headers[48];
    bool unlimited, boosting, paired;
    float roll;
    long state_updates, empty, reloads, interrupts, message, effect, detonations;
    long calls, last_barrel;
} world;
auto &w = world.weapon;
auto &def = world.def;
auto &mag = w.magazines[0];
auto &b = w.barrels[0];
auto &bd = def.barrels[0];
auto &trigger = def.triggers[0];
struct { void *data; } header_table{world.headers}, *object_header_data = &header_table;
constexpr float k_real_zero_storage=0, weapons_timer_real_zero=0, weapons_timer_real_one=1;
struct game_time_globals_definition { long time, ticks_per_second; float tick_length; } ticks, *game_time_globals = &ticks;
struct { float trigger_mispredict_time, weapon_ticks_threshold, weapon_ticks_minimum, weapon_ticks_seconds; } g_network_configuration;
struct { long last_loud_weapon_fire_time; } runtime;
auto tls_object_runtime_globals() { return &runtime; }
long datum_index_to_absolute_index(long i) { assert(i >= 0 && i < 48); return i; }
auto object_header_get(long i) { return &world.headers[datum_index_to_absolute_index(i)]; }
auto weapon_get(long i) {
    auto *p = object_header_get(i)->datum;
    assert(p);
    return static_cast<weapon_datum *>(p);
}
long object_get_type(long i) { return object_header_get(i)->object_type; }
void *object_try_and_get_and_verify_type(long i, unsigned long mask) {
    return bit_test(mask,object_get_type(i)) ? object_header_get(i)->datum : nullptr;
}
void *object_try_and_get_unsafe_and_verify_type(long i, unsigned long mask) {
    return i==NONE ? nullptr : object_try_and_get_and_verify_type(i,mask);
}
void *tag_get(long group) {
    if (group=='unit') return &world.unit_def;
    if (group=='obje') return &world.obj_def;
    assert(group=='hlmt');
    return &world.model_def;
}
unit_datum *unit_get(long i) { return static_cast<unit_datum *>(object_header_get(i)->datum); }
void *tag_get(long group,long index) { assert((group==0 || group=='weap') && index==10); return &def; }
#define TAG_GET(tag,type,id) (static_cast<type *>(tag_get(tag)))
void object_get_origin(long i,real_point3d *p) { *p={i==owner ? 0.f : world.distance,0,0}; }
float distance_squared3d(real_point3d *p,real_point3d *q) { return (p->x-q->x)*(p->x-q->x); }
bool simulation_query_local_predictive_control(...) { return world.controlled; }
void action_submit(long i,action_request *request) { assert(i==owner); world.action=*request; }
weapon_definition *weapon_definition_get(long i);
auto weapon_barrel_get(weapon_datum *p, int i) { assert(i==0 || i==1); return &p->barrels[i]; }
auto weapon_get_trigger(weapon_datum *p, int i) { return &p->triggers[i]; }
auto trigger_definition_get(weapon_definition *d, int i) { return &d->triggers[i]; }
auto magazine_definition_get(weapon_definition *d, int i) { return &d->magazines.data[i]; }
long weapon_owner_unit_index_get(long i) { return weapon_get(i)->item.object.parent_object_index; }
long weapon_get_owner_unit_index(long i) { return weapon_owner_unit_index_get(i); }
long seat_object(long, int slot) { return slot ? (world.paired ? partner : NONE) : gun; }
bool weapon_is_dual_wielded(long) { return world.paired; }
#ifdef REPLAY_HANDS
long unit_inventory_try_get_weapon(long,int);
float game_ticks_to_seconds(float t) { return t*ticks.tick_length; }
float unit_get_weapon_dual_error_theta(long,long);
#else
float unit_get_weapon_dual_error_theta(long,long) { return world.paired ? 1.f : 0.f; }
#endif
float unit_compute_boost_fraction(long) { return world.boosting ? 1.f : 0.f; }
bool game_engine_player_has_infinite_ammo(long) { return world.unlimited; }
auto object_get(long i) { return object_header_get(i)->datum; }
long game_tick_rate() { return ticks.ticks_per_second; }
float game_tick_length() { return 1.f / game_tick_rate(); }
float game_seconds_to_ticks_real(float s) { return game_tick_rate()*s; }
long game_seconds_to_ticks_round(float s) { return std::lround(game_seconds_to_ticks_real(s)); }
float real_floor(float x) { return std::floor(x); }
unsigned long seed;
auto tls_random_seed() { return &seed; }
float _real_random(...) { return world.roll; }
long _random(...) { return 0; }
long random_range(...) { std::abort(); }
void simulation_action_weapon_state_update(long) { ++world.state_updates; }
void simulation_action_weapon_empty_click(long) { ++world.empty; }
void weapons_unit_interrupt_motor_task(long,int) { ++world.interrupts; }
bool action_submit_event(long i,long action) {
    assert(i==owner && action>=61 && action<=64);
    ++world.reloads;
    return true;
}
void simulation_action_unit_reload(long,bool,bool) {}
bool player_is_on_local_machine(long p) { return p==6; }
long first_person_weapon_state_from_message(short m) { return m; }
void weapon_stop_first_person_sound(...) {}
void weapon_send_message_to_unit(long, int id) { world.message = id; }
long weapon_effect_new(long,long,long effect,float,float) { return world.effect = effect; }
void weapon_detonate(long) { ++world.detonations; }
template<class T> struct c_object_iterator {
    bool visited = false;
    void begin(int,int) {}
    bool next() { bool first = !visited; visited = true; return first; }
    auto get_datum() { return &w; }
    long get_index() { return gun; }
};

// Presentation and physics aren't simulated.
struct c_havok_component {};
c_havok_component *havok_component_get(long) { std::abort(); }
struct c_animation_channel {
    c_flags<int,unsigned short,13> get_event_flags() const { std::abort(); }
    bool reached_last_frame() const { std::abort(); }
    bool valid() const { std::abort(); }
    bool playing() const { std::abort(); }
};
struct c_animation_manager {
    c_animation_channel m_state_channel;
    auto get_state_channel() { return &m_state_channel; }
    bool set_goal(...) { std::abort(); }
    void update_state_animation(...) { std::abort(); }
};
struct c_model_animation { short frame_count; };
c_model_animation *channel_animation_lookup(...) { std::abort(); }
int object_animation_callback;
struct c_multi_unit_passenger_iterator {
    long passenger_index;
    void begin(long) { std::abort(); }
    bool next() { return false; }
};
struct c_tag_index { c_tag_index() = default; explicit c_tag_index(long) {} };
long weapon_get_effect_object_index(long i) { return i; }
long weapons_unit_get_ultimate_weapon_control_unit_index(...) { return NONE; }
long object_ultimate_parent_get(...) { return NONE; }
long director_get_perspective(...) { return NONE; }
float transition_function_evaluate(...) { std::abort(); }
int weapons_fire_weapon_type(...) { return 0; }
int weapon_get_deterministic_first_person_animation_duration_ticks(long,long,int event) {
    return event==0 ? 6 : event==3 ? 3 : 5;
}
#ifndef _MSC_VER
#define __assume(x) assert(x)
#endif
bool game_is_multiplayer() { return true; }
bool game_campaign_is_multiplayer() { return false; }
bool weapon_update_first_person_emulation(...) { return false; }
s_damage_owner unknown{NONE};
auto damage_owner_unknown() { return &unknown; }
real_vector3d up_vector{0,0,1}, *global_up3d = &up_vector;
#define WEAPONS_UPDATE_TRIGGER_SET_STATE(...) std::abort()
#define WEAPONS_UPDATE_TRIGGER_SET_STATE_H(...) std::abort()
#define UNEXPECTED(name) void name(...) { std::fprintf(stderr,"Unexpected %s\n",#name); std::abort(); }
UNEXPECTED(havok_component_update_phantom_state)
UNEXPECTED(item_detonate)
UNEXPECTED(unit_cause_self_damage)
void unit_notify_of_tracking_or_locking(...) {}
UNEXPECTED(weapons_inl_reload_clear_empty_click_bit)
UNEXPECTED(player_effect_start)
UNEXPECTED(weapons_barrel_idle)
UNEXPECTED(weapons_player_control_permanent_impulse)
#define IGNORE(name) void name(...) {}
IGNORE(effect_ping)
IGNORE(object_wake)
IGNORE(effect_stop)
IGNORE(unit_handle_weapon_state_change)
IGNORE(weapon_barrel_start_ejection_port)
IGNORE(unit_unzoom)
IGNORE(unit_active_camouflage_ding)
IGNORE(game_engine_player_set_fade_state)
IGNORE(weapons_campaign_player_fired_weapon)
IGNORE(ai_handle_unit_effect)
IGNORE(effect_create_on_object)
IGNORE(effect_delete_internal)
IGNORE(object_set_model_state_property_per_region)
IGNORE(damage_effect_new_on_weapon)

#include "weapon_launch_world.h"
