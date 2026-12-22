// Only the player statistics and four-entry damage record layouts above come
// from the headers. Player handles carry a generation, unit slots are dense.
constexpr int NONE=-1;
enum e_game_team { _game_team_none=-1, red=0, blue=1 };
enum { _statborg_entry_kills, _statborg_entry_deaths, _statborg_entry_suicides,
       _statborg_entry_betrayals, _statborg_entry_assists };
enum { _game_results_player_vs_player_statistic_kills, _game_results_player_vs_player_statistic_deaths,
       _game_results_statistic_most_kills_in_a_row };
constexpr long handle(int slot) { return slot<0 ? NONE : 0x10000+slot; }
long datum_index_to_absolute_index(long i) { return i&0xffff; }
struct player_datum {
    short identifier,lives,airborne_ticks;
    int respawn_timer,respawn_penalty_ticks,flags,last_death_round_ticks;
    long unit_index,respawn_player_index;
    struct { struct { union { int team_index,team; }; } host; } configuration;
} roster[8];
struct unit_datum {
    long definition_index;
    struct { long parent_object_index; unsigned long damage_flags; } object;
    struct {
        short parent_seat_index,current_weapon_index;
        long weapon_object_indices[4];
        e_game_team team;
        long player_index,driver_object_index,gunner_object_index,killing_spree_time,killing_spree_count;
        s_unit_damage_record damage_records[4];
        unsigned char damage_record_flags[4];
    } unit;
} units[10];
struct s_object_header { long object_type; unit_datum *datum; } objects[10];
struct s_data_array { char *data; long size,first_unallocated; };
s_data_array players_table{(char *)roster,sizeof(player_datum),8}, *player_data=&players_table;
s_data_array object_table{(char *)objects,sizeof(s_object_header),10};
auto tls_player_data() { return player_data; }
auto tls_object_header_data() { return &object_table; }
template<class T> T *datum_get(s_data_array *a,long i) {
    assert((i&65535)<a->first_unallocated && a->size==sizeof(T));
    return reinterpret_cast<T *>(a->data+(i&65535)*a->size);
}
player_datum *datum_get(player_datum *p,long i) { assert((i&65535)<8); return p+(i&65535); }
static __forceinline void *statborg_datum_try_and_get(const s_data_array *,long);
void *datum_try_and_get(s_data_array *a,long i) { return statborg_datum_try_and_get(a,i); }
void *unit_damage_datum_try_and_get(s_data_array *a,long i) { return datum_try_and_get(a,i); }
unit_datum *unit_get(long i) { assert(i>=0 && i<10); return units+i; }
unit_datum *object_try_and_get_and_verify_type(long i,long mask) {
    return i>=0 && i<10 && ((1<<objects[i].object_type)&mask) ? units+i : nullptr;
}
auto unit_damage_try_get(long i,long mask) { return object_try_and_get_and_verify_type(i,mask); }
bool unit_damage_ai_handle_killing_spree(long,long) { return false; }
int tick,hz;
long game_time_get() { return tick; }
long game_seconds_to_ticks_round(float f) { return long(f*hz+.5f); }
float game_ticks_to_seconds(float t) { return t/hz; }
struct Game { struct { int game_mode,determinism_version,game_simulation; } options; } game;
struct Allegiance { unsigned long enemy_bits[8]; } allegiance;
struct Mapping { int player_input_user_mapping[8]; } mapping;
struct s_game_engine_globals {
    long game_engine_index,flags,round_start_time,active_teams,shared_team_lives[8];
} globals,*game_engine_globals=&globals;
struct Cache { long time; } g_game_engine_score_cache[2];
auto tls_game_globals() { return &game; }
auto tls_game_allegiance_globals() { return &allegiance; }
auto tls_game_engine_globals() { return &globals; }
auto tls_player_mapping_globals() { return &mapping; }
bool game_engine_running() { return true; }
struct Observations {
    long killer,source,victim,info,inserted,grief,update_player,update_mask;
    bool betrayal;
    long message,notice_flags,spree,event_cause,event_victim;
    int time_messages[46],respawns,shared_updates;
    int notifications,pvp[2],counters[8][5],by_damage[8][5],assist_callbacks[8];
    int order,notify_order,death_order,assist_order,kill_order;
} seen;
struct c_game_engine {
    bool team_is_enemy(e_game_team,e_game_team) const;
    long player_killed_player_get_kill_message(long,long,bool) const;
    void player_killed_player(long,long,long,bool,KillFlags,long) const;
    long get_type() const { return globals.game_engine_index; }
    void player_assisted_with_kill(long i) const { ++seen.assist_callbacks[i&65535]; }
} engine,*game_engines[11];
auto current_game_engine_entry() { return &engine; }
struct c_game_statborg {
    union {
        s_player_statborg_statistics player_stats[16];
        s_statborg_player players[16];
        s_statborg_kill_stat stats[16];
    };
    void record_kill(long,long,e_game_team,unsigned char,float,bool);
    void record_player_kill(long,long,long,unsigned char);
    void record_player_death(long,long,bool,bool,unsigned char);
    void adjust_player_stat(long i,int kind,int count,int,bool) {
        assert(count==1 && (i&65535)<8);
        ++seen.counters[i&65535][kind];
        if (kind==_statborg_entry_assists) seen.assist_order=++seen.order;
        if (kind==_statborg_entry_kills) seen.kill_order=++seen.order;
        if (kind==_statborg_entry_deaths) seen.death_order=++seen.order;
    }
} tracker;
void game_results_damage_statistic_increment(int i,int kind,int damage,int n) {
    assert(i>=0 && i<8 && n==1);
    seen.by_damage[i][kind]=damage+1;
}
int game_statborg_results_statistic_get_current(long,long,long) { return 0; }
void game_results_statistic_set(long,int,int,long) {}
void game_statborg_try_and_grant_forge_kill_achievement(long) {}
void game_grief_record_betrayal(long player) { seen.grief=player; }
void simulation_action_game_engine_player_update(short player,int mask) {
    seen.update_player=player; seen.update_mask=mask;
}
void game_results_insert_kill_event(long killer,long victim,unsigned char info) {
    assert(victim==handle(0)); seen.inserted=killer; seen.info=info;
}
void game_results_player_vs_player_statistic_increment(long a,long b,int kind,int n) {
    assert(n==1 && (kind==0 ? a : b)==(seen.killer&65535) && (kind==0 ? b : a)==0);
    ++seen.pvp[kind];
}
