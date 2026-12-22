// Two players and two objects. The unit state is deliberately smaller than the engine's.
// Calls into the renderer, object database, team service and network are observed or stubbed.
struct c_player_trait_shield_vitality {
    int m_damage_resistance, m_shield_recharge_rate, m_vampirism, m_shield_multiplier;
    struct { int m_value; } m_headshot_immunity;
    float get_damage_resistance_percentage() const;
    float get_shield_recharge_rate_percentage() const;
    float get_maximum_shield_vitality() const;
};
struct c_player_trait_weapons {
    int m_damage_modifier;
    float get_damage_modifier_percentage() const;
};
struct player_datum {
    long unit_index;
    struct {
        c_player_trait_shield_vitality m_shield_vitality_traits;
        c_player_trait_weapons weapons;
        auto get_weapons_traits() { return &weapons; }
    } traits;
    struct { struct { union { int team; int team_index; }; } host; } configuration;
} players[3];
struct data_array { void *data; } player_array{players}, *player_data = &player_array;
auto tls_player_data() { return player_data; }
void *datum_try_and_get(data_array *,long i) { return i >= 0 && i < 3 ? players+i : nullptr; }
template<class T> T *datum_get(data_array *array,long i) {
    assert(array == player_data && i >= 0 && i < 2);
    return static_cast<T *>(array->data)+i;
}
player_datum *datum_get(player_datum *base,long i) { assert(i >= 0 && i < 2); return base+i; }
struct actor_datum { int character_index; };
data_array *actor_data;
struct character_vitality_properties {
    float surge_duration, stun_time, shield_recharge_rate, body_recharge_rate, body_recharge_fraction;
    float current_damage_decay_delay, current_damage_decay_time;
    float recent_damage_decay_delay, recent_damage_decay_time;
};
character_vitality_properties *character_definition_vitality_properties_get(long) { assert(false); return nullptr; }
struct c_game_variant { unsigned variant_flags, social_options_flags; };
struct game_options {
    int game_mode, simulation_type, campaign_difficulty, determinism_version;
    unsigned primary_skulls;
    c_game_variant game_variant;
};
struct globals { game_options options; } game, *game_globals = &game;
struct game_time_globals_definition { int ticks_per_second; float tick_length; int time; } time_data, *game_time_globals = &time_data;
auto damage_update_get_game_time() { return game_time_globals; }
using e_game_team = int;
constexpr int _game_team_player = 1, _game_team_none = -1;
bool editing, passengers;
bool game_is_multiplayer() { return game.options.game_mode == 2; }
bool game_is_predicted() { return game.options.simulation_type == 4; }
bool game_is_authoritative() { return !game_is_predicted(); }
auto tls_game_globals() { return game_globals; }
bool game_engine_running();
bool current_game_engine_entry() { return game_engine_running(); }
bool game_engine_is_object_being_edited(long,long *) { return editing; }
float game_difficulty_get_team_value(int,int) { return 1; }
float game_difficulty_get_value_by_difficulty(int,int) { return 1; }
constexpr float rasterizer_states_mode_5_slope_scale_bias = -0.1f;
constexpr float k_damage_cone_epsilon = 0.0001f, k_damage_update_one = 1;
constexpr int TLS_RANDOM_SEED = 0;
unsigned random_seed_next(int) { assert(false); return 0; }
void ai_adjust_damage(long,long,s_damage_data *,float *) {}

struct s_tag_block { long count; void *address; };
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (static_cast<t *>((b)->address)+(i))
struct reference { int index; };
struct s_damage_armor_modifier { long key; float modifier; };
struct s_damage_material_modifiers { long key, count; s_damage_armor_modifier *modifiers; };
struct s_global_material_definition { long armor_type_a, armor_type_b; };
struct s_falling_damage_definition { reference falling_damage; };
struct material_data {
    s_tag_block damage_tables, materials, falling_damage;
    int material_count;
} materials, *global_game_globals = &materials;
struct damage_definition {
    float rider_direct_damage_scale;
    struct { float lower, upper; } damage_upper_bound;
    float damage_lower_bound;
    unsigned flags;
    int category, general_damage, specific_damage, side_effect, custom_response_label;
};
struct s_damage_effect_definition { damage_definition damage; float aoe_spike_damage_bump; struct { float lower,upper; } radius; } effect;
struct s_damage_model_material { int damage_section; c_global_material_type material; } hit_material;
struct s_damage_section {
    unsigned flags;
    float vitality, recharge_rate, damage_stun_time;
    s_tag_block responses;
} section;
struct s_instantaneous_damage_response {
    float threshold, vitality, skip_fraction, delay;
    long region_a, region_b, state_a, state_b, condition, condition_argument, delay_effect_marker;
    unsigned flags;
    reference delay_effect;
} responses[3];
struct object_region_information { long state; } region;
void object_get_region_information(long,long *n,char **,char **,object_region_information **out) {
    *n = 1;
    *out = &region;
}
struct s_damage_node { int runtime_damage_part; };
struct s_damage_seat_region_state_setting { float a,b,c; };
struct transfer {
    long region, name;
    s_damage_seat_region_state_setting damaged, destroyed, dead;
} seat_transfer;
struct s_damage_seat_info {
    long flags, count;
    float a,b,c;
    transfer *settings;
} seat_info;
struct unit_seat { long label; } seat;
long model_find_region_by_name(long,long) { assert(false); return NONE; }
struct s_model_damage_info {
    s_tag_block seats;
    unsigned flags;
    float maximum_body_vitality, maximum_shield_vitality;
    c_global_material_type shield_material_type, indirect_material_type;
    s_tag_block sections, nodes;
    int indirect_damage_section;
    reference shield_depletion_effect, shield_warning_effect, shield_recharge_effect;
    float shield_warning_threshold, shield_damage_threshold, shield_stun_time;
    float minimum_stun_damage, stun_time, shield_recharge_rate, body_recharge_rate, body_recharge_fraction;
} info;
struct unit_definition { reference model; s_tag_block seats; } unit_def;
struct biped_definition { reference death_effect; } biped_def{{-1}};
struct s_model_definition { s_tag_block materials, damage_info, targets; } model;
void *tag_get(int type, long index) {
    switch (type) {
        case 0:
            if (index == 1) return &unit_def;
            assert(index == 0);
            return &effect;
        case 'jpt!': return &effect;
        case 'obje': return &unit_def;
        case 'hlmt': return &model;
        case 'bipd': return &biped_def;
        default: assert(false); return nullptr;
    }
}
auto unit_override_damage_info_material_type(long,c_global_material_type m) { return m; }

struct flag_word {
    unsigned value;
    bool test(int i) const { return TEST_BIT(value,i); }
    void set(int i,bool on) { if (on) value |= FLAG(i); else value &= ~FLAG(i); }
};
struct s_damage_object_datum {
    long object_type, definition_index, component_index, parent, first_child_object_index, next_object_index;
    struct {
        long player_index, actor_index, team, gunner_object_index, parent_seat_index;
        unsigned unit_flags;
        int current_weapon_index, weapon_object_indices[2], last_damage_time;
    } unit;
    union { unsigned damage_flags; unsigned short damage_flags_words[2]; flag_word m_damage_flags; };
    union { short shield_stun_ticks; unsigned short damage_recharge_flags; };
    short body_stun_ticks;
    float maximum_body_vitality, maximum_shield_vitality, body_vitality, shield_vitality;
    float current_body_damage, current_shield_damage, body_damage, shield_damage;
    char body_damage_reset, shield_damage_reset;
    int shield_decay_timer;
    struct { int size, offset; } damage_sections;
    s_damage_object_section_state state;
    s_damage_owner damage_owner;
    flag_word m_object_flags;
} objects[2];
using object_datum = s_damage_object_datum;
constexpr int _object_data_flag_26 = 26;
using unit_datum = s_damage_object_datum;
struct s_object_header { long object_type; unit_datum *datum; } headers[2];
auto object_header_get(long i) { assert(i >= 0 && i < 2); return headers+i; }
auto object_try_and_get_and_verify_type(long i,unsigned) { return object_header_get(i)->datum; }
#define OBJECT_GET(i,t,mask) (object_header_get(i)->datum)
constexpr c_global_material_type k_global_material_type_invalid{-1};
const s_damage_owner unknown{-1,-1,-1,0};
const auto &k_damage_owner_unknown = unknown;
auto damage_owner_unknown() { return &unknown; }
void location_invalidate(s_location *l) { l->index = -1; }
void damage_compute_damage_owner_from_object_index(long,s_damage_owner *o) { *o = unknown; }
struct c_tag_index { explicit c_tag_index(int = -1) {} };
struct real_rgb_color {};
struct effect_vector_field {};
struct c_multi_unit_passenger_iterator {
    int passenger_index, seat_index;
    void begin(long) { assert(false); }
    bool next() { return false; }
};
constexpr int _unit_seat_boarding_seat_bit = 1;
constexpr int _achievement_we_re_in_for_some_chop = 1, _achievement_used_car_salesman = 2;
struct observations {
    long shot_owner, shot_victim, shot_identifier;
    int shots, kills, section_depletions, model_changes, updates[2], wakes;
    int stat_requests, unit_requests, stat_player;
    int stat_team, stat_info, units_before_stat;
    bool stat_flag;
    float stat_damage;
    int response_count;
    unsigned response_mask;
    long response_owner;
    s_damage_aftermath_result_data aftermath;
} seen;
void port_bot_shot_landed(long owner,long victim,long identifier) {
    ++seen.shots;
    seen.shot_owner=owner;
    seen.shot_victim=victim;
    seen.shot_identifier=identifier;
}
void simulation_action_object_update(long i,int mask) {
    assert(i >= 0 && i < 2);
    seen.updates[i] |= mask;
    if (mask == 1) ++seen.kills;
}
void object_set_model_state_property_per_region(...) { ++seen.model_changes; }
void object_wake(long) { ++seen.wakes; }
void simulation_action_damage_aftermath(long,const s_damage_aftermath_result_data *a) { seen.aftermath = *a; }
struct c_game_statborg {
    bool m_stats_started;
    void record_kill(long target,long player,int team,unsigned char info,float amount,bool flag) {
        seen.units_before_stat=seen.unit_requests;
        seen.stat_team=team;
        seen.stat_info=info;
        seen.stat_flag=flag;
        assert(target == 0);
        ++seen.stat_requests;
        seen.stat_player = player;
        seen.stat_damage = amount;
    }
};
struct c_game_engine { virtual bool team_is_enemy(int,int) const; } normal;
struct c_infection_engine : c_game_engine { bool team_is_enemy(int,int) const override; } infection;
struct c_juggernaut_engine : c_game_engine { bool team_is_enemy(int,int) const override; } juggernaut;
c_game_engine *game_engines[11];
struct s_juggernaut_spawn_state { long active_player_index, player_index, state_status; };
struct s_game_engine_globals {
    long game_engine_index;
    unsigned flags;
    c_game_statborg statborg;
    s_juggernaut_spawn_state jug;
    auto &juggernaut() { return jug; }
} engine_state, *game_engine_globals = &engine_state;
auto tls_game_engine_globals() { return &engine_state; }
auto &stats = engine_state.statborg;
auto get_juggernaut_spawn_state() { return &engine_state.jug; }
auto juggernaut_player_get(long i) { assert(i >= 0 && i < 3); return players+i; }
struct jug_settings {
    bool allied;
    bool get_allied_against_juggernaut() { return allied; }
} jug_variant, *g_juggernaut_variant = &jug_variant;
struct infected_teams { unsigned zombie_teams; } infected;
auto infection_globals() { return &infected; }
struct relations { unsigned enemy_bits[8], relation_bits[8]; } allegiance;
auto tls_game_allegiance_globals() { return &allegiance; }
#ifdef TRIGGER_TO_SCORE
s_damage_aftermath_result_data unit_request;
void unit_damage_aftermath_apply(long target,const s_damage_aftermath_result_data *data) {
    assert(target==0 && !seen.unit_requests);
    ++seen.unit_requests;
    unit_request=*data;
}
#else
void unit_damage_aftermath_apply(long,const s_damage_aftermath_result_data *) { ++seen.unit_requests; }
#endif
void damage_handle_kill_achievements(...) {}
void campaign_metagame_handle_kill(...) {}
void player_training_notify_kill(...) {}
void weapon_report_kill(...) { assert(false); }
void creature_damage_aftermath_apply(...) { assert(false); }
void damage_section_deplete(...) { ++seen.section_depletions; }
void damage_handle_section_response(const s_model_damage_info *,long,const s_damage_owner *owner,
                                    unsigned char,long,long index,s_damage_response_data *) {
    ++seen.response_count;
    seen.response_mask |= FLAG(index);
    seen.response_owner = owner->object_index;
}
bool vehicle_has_passengers(long,bool,bool,long,bool *,long *) { return passengers; }
void unit_damage_aftermath_compute(...) {}
void object_update_collision_culling(long) {}
void object_set_damage_owner(...) {}
void effect_new_from_object(...) {}
void damage_handle_acceleration(...) {}
bool damage_unit_seat_allows_assassination(long) { return false; }
bool unit_can_be_assassinated(...) { assert(false); return false; }
bool unit_seat_test_flag(...) { assert(false); return false; }
void object_cause_default_damage(...) { assert(false); }
void object_damage_constraints(...) { assert(false); }
void object_delete(...) { assert(false); }
void creature_damage_aftermath_compute(...) { assert(false); }
void game_results_try_and_grant_achievement(...) { assert(false); }
int damage_reporting_info_get_type(int) { return 0; }
void handle_vehicle_damage_transfer(...) { assert(false); }
#if defined(IMPORT_CONTACTS)
// Ordinary players have no extra model targets in the replay scene.
void area_of_effect_cause_damage_to_object_targets(s_damage_data *,float,long,s_damage_response_data *);
constexpr int MAXIMUM_MODEL_TARGETS_PER_MODEL=32;
struct s_model_target {
    long damage_section_index,marker_name;
    float size,maximum_distance,cone_angle;
};
struct object_marker { struct { real_point3d position; real_vector3d forward; } matrix; };
long object_get_markers_by_string_id(...) { assert(false); return 0; }
void vector_from_points3d(...) { assert(false); }
float normalize3d(...) { assert(false); return 0; }
float arccosine(...) { assert(false); return 0; }
float dot_product3d(...) { assert(false); return 0; }
#ifndef _MSC_VER
#define __assume(x) assert(x)
#endif
#else
void area_of_effect_cause_damage_to_object_targets(...) { assert(false); }
#endif
constexpr int _damage_section_response_delayed = 1;
void damage_spawn_effect_from_marker_name(...) { assert(false); }
void simulation_action_damage_section_response(...) { assert(false); }
void object_destroy_internal(...) { assert(false); }
void damage_update_kill_instantly(...) { assert(false); }
