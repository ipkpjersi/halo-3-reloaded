// Observe the event requests and the call into game mode scoring. The
// simulation dispatcher, respawn setup and medal handlers are stand-ins.
#define MAX(x,y) ((x)>(y) ? (x) : (y))
struct c_game_variant { int suicide_penalty_seconds,betrayal_penalty_seconds; } variant{3,7};
auto notifications_current_game_variant() { return &variant; }
int game_tick_rate() { return hz; }
float game_tick_length() { return 1.f/hz; }
bool in_round=true;
bool game_engine_in_round() { return in_round; }
auto game_engine_get() { return &engine; }
auto game_engine_get_statborg() { return &tracker; }
long override_message_id;
long c_game_engine::player_killed_player_get_kill_message(long,long,bool) const { return override_message_id; }
void c_game_engine::player_killed_player(long killer,long source,long victim,bool betrayal,KillFlags flags,long spree) const {
    ++seen.notifications; seen.notify_order=++seen.order;
    seen.killer=killer; seen.source=source; seen.victim=victim;
    seen.betrayal=betrayal; seen.notice_flags=flags.bits; seen.spree=spree;
}
struct s_game_engine_event_data { long message,cause,effect_player_index,effect_team_index; };
void notifications_event_initialize(int,long m,s_game_engine_event_data *e) { *e={m,NONE,NONE,NONE}; }
void notifications_event_set_cause(long i,s_game_engine_event_data *e) { e->cause=i; }
void game_engine_send_event(s_game_engine_event_data *e) {
    seen.message=e->message; seen.event_cause=e->cause; seen.event_victim=e->effect_player_index;
}
void game_engine_handle_time_messages(int id,long,long,long,int *) {
    assert(id>=0 && id<46); ++seen.time_messages[id];
}
void simulation_action_game_engine_globals_update(long mask) { assert(mask==2); ++seen.shared_updates; }
void game_engine_setup_player_for_respawn(long i) { assert(i==handle(0)); ++seen.respawns; }
#ifdef SCORE_LIST
bool game_engine_are_players_tied();
long game_engine_get_player_place(long);
#else
bool game_engine_are_players_tied() { return true; }
long game_engine_get_player_place(long) { return 1; }
#endif
long game_engine_teams_get_number_of_players_alive(int) { return 2; }
struct c_player_with_unit_iterator {
    struct { s_data_array *data; long absolute_index,index; } iterator;
    bool next() { return false; }
};
struct weapon_definition { long animation_weapon_class; };
struct Tag { weapon_definition *definition; } global_tag_instances[1];
bool notifications_kill_unit_is_action(s_object_header *) { return false; }
constexpr int _unit_seat_driver_bit=0;
bool unit_seat_test_flag(long,short,int) { return false; }
short unit_get_driver_seat(long) { return NONE; }
long unit_seat_get_occupant(long,short) { return NONE; }
