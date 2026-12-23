// Multiplayer player unit only. History writes go to the same units and player
// handles as record_kill. Observe notifications and stop at the unit_died call.
struct DamageCalls { int fades, notices, deaths; long attacker, object; } calls;
void c_game_engine::player_damaged_player(long attacker,long object,long victim,bool) const {
    assert(victim==handle(0));
    ++calls.notices;
    calls.attacker=attacker;
    calls.object=object;
}
auto notifications_datum_try_and_get(s_data_array *a,long i) { return datum_try_and_get(a,i); }
void game_engine_player_set_fade_state(long player,int state) {
    assert(player==handle(0) && state==3);
    ++calls.fades;
}
namespace aftermath {
auto game_globals=&game;
struct { int ticks_per_second; } clock_state, *game_time_globals=&clock_state;
struct s_damage_effect_definition {
    struct { short category; float active_camouflage_damage,stun,maximum_stun,stun_time; } damage;
    float ai_stun_radius;
    struct { float lower,upper; } ai_stun_bounds;
} effect;
void *tag_get(int,long index) { assert(index==0); return &effect; }
long director_get_perspective(...) { return NONE; }
void unit_died(long i,short,real_vector3d const *,bool,bool) { assert(i==0); ++calls.deaths; }
void unit_active_camouflage_ding(...) {}
void unit_make_damage_sound(...) {}
void unit_unzoom(...) {}
void motor_task_interrupt(...) {}
void ai_handle_damage(...) {}
void ai_handle_death(long,long,short) { std::abort(); }
struct { bool enabled; } ai, *ai_globals=&ai;
struct c_datamine { c_datamine(int,const char *,int,const char *,const char *) {} };
constexpr char k_units_datamine_multiplayer[]="multiplayer";
void data_mine_add_player_death_with_killer_data(...) {}

// The extracted body also names campaign skulls, HUD, actor and stun services.
// None should run for this stationary, unseated player with no local camera.
struct actor_datum { int type; };
s_data_array *actor_data;
struct Ref { long index; };
struct s_grenade_definition { Ref equipment; };
struct s_item_definition { Ref detonation_damage_effect, detonating_effect; };
struct s_game_globals {
    struct {
        int count() { std::abort(); }
        s_grenade_definition &operator[](int) { std::abort(); }
    } grenades;
    int player_information;
} *global_game_globals;
struct s_damage_data {
    float scale[1]; s_damage_owner owner; int reporting_info, location;
    real_point3d position,origin;
};
struct { Ref death_effect; } *chud_globals;
struct Camera { struct { struct { real_point3d position; } camera_result; } blocks[1]; };
Camera *observer_get_globals() { std::abort(); }
struct action_request {
    int type;
    struct { int region,type,has_direction; real_vector3d direction; } ping;
};
struct s_game_engine_fade_entry {};
struct Nav { s_game_engine_fade_entry waypoints[1]; };
Nav *chud_navpoint_globals() { std::abort(); }
struct s_player_information_definition { float stun_penalty_minimum_time, stun_penalty_maximum_time; };
void *tag_block_get_element_with_size(...) { std::abort(); }
bool game_campaign_is_multiplayer() { std::abort(); }
bool unit_secondary_skull_test(...) { std::abort(); }
bool unit_get_gun_position(...) { std::abort(); }
bool action_submit(...) { std::abort(); }
void units_object_get_damage_owner(...) { std::abort(); }
void object_get_origin(...) { std::abort(); }
void damage_data_new(...) { std::abort(); }
void object_get_location(...) { std::abort(); }
void area_of_effect_cause_damage(...) { std::abort(); }
void effect_new_from_object(...) { std::abort(); }
void vector_from_points3d(...) { std::abort(); }
void normalize3d(...) { std::abort(); }
void player_effect_start(...) { std::abort(); }
void game_engine_fade_set_state(...) { std::abort(); }
void ai_handle_stun(...) { std::abort(); }
void unit_apply_emp_stun(...) { std::abort(); }
void data_mine_insert_sp_actor_death(...) { std::abort(); }
} // namespace aftermath
