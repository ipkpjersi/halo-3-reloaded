// Only the player statistics and four-entry damage record layouts above come
// from the headers. Player handles carry a generation, unit slots are dense.
constexpr int NONE=-1;
#include "game/game_types.h"
constexpr e_game_team red=_game_team_default, blue=_game_team_player;
#include "game/statborg_entry_types.h"
#include "game/team_scoring_method_types.h"
#include "game/game_engine_score_types.h"
enum { _game_results_player_vs_player_statistic_kills, _game_results_player_vs_player_statistic_deaths,
       _game_results_statistic_most_kills_in_a_row };
constexpr long handle(int slot) { return slot<0 ? NONE : 0x10000+slot; }
long datum_index_to_absolute_index(long i) { return i&0xffff; }
struct s_player_appearance { long primary_color; wchar_t service_tag[8]; };
struct s_player_configuration {
    struct { union { int team_index,team; }; wchar_t name[8]; } host;
    struct { s_player_appearance appearance; } client;
};
struct player_datum {
    short identifier;
    union { short lives,count; };
    short airborne_ticks;
    int respawn_timer,respawn_penalty_ticks,flags,last_death_round_ticks;
    long unit_index,respawn_player_index;
    s_player_configuration configuration;
    int player_identifier;
} roster[8];
struct unit_datum {
    long definition_index;
    struct {
        long parent_object_index;
        unsigned long damage_flags;
#ifdef CHAIN_SCORE
        long object_type;
        float body_damage, shield_damage, current_body_damage, current_shield_damage;
#endif
    } object;
    struct {
        short parent_seat_index,current_weapon_index;
        long weapon_object_indices[4];
        e_game_team team;
        long player_index,driver_object_index,gunner_object_index,killing_spree_time,killing_spree_count;
        s_unit_damage_record damage_records[4];
        unsigned char damage_record_flags[4];
#ifdef CHAIN_SCORE
        long actor_index, damage_type, damaging_object_index;
        short damage_timer, damage_stun_ticks;
        float damage, look_difficulty_scale;
#endif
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
struct Game { struct { int game_mode,determinism_version; union { int game_simulation,simulation_type; }; } options;
    union { int game_finished,game_finished_state; }; } game;
struct Allegiance { unsigned long enemy_bits[8]; } allegiance;
struct Mapping { int player_input_user_mapping[8]; } mapping;
struct Observations {
    long killer,source,victim,info,inserted,grief,update_player,update_mask;
    bool betrayal;
    long message,notice_flags,spree,event_cause,event_victim;
    int time_messages[46],respawns,shared_updates;
    int notifications,pvp[2],counters[8][7],by_damage[8][5],assist_callbacks[8];
    int order,notify_order,death_order,assist_order,kill_order;
} seen;
struct c_game_statborg {
    union {
        short m_player_stats[16][26];
        s_player_statborg_statistics player_stats[16];
        s_statborg_player players[16];
        s_statborg_kill_stat stats[16];
    };
    void record_kill(long,long,e_game_team,unsigned char,float,bool);
    void record_player_kill(long,long,long,unsigned char);
    void record_player_death(long,long,bool,bool,unsigned char);
#ifdef SLAYER_SCORING
    union { short m_team_stats[8][12]; s_statborg_team teams[8]; };
    unsigned long update_mask;
    union { bool m_finalized; unsigned char flag; };
    void stats_reset_for_round_switch();
    void build_statborg_update(unsigned long *,long,void *);
    bool apply_statborg_update(unsigned long,long,const void *);
    short get_player_stat(long i,long n) const { return m_player_stats[i&65535][n]; }
    short get_team_stat(long i,long n) const { return m_team_stats[i][n]; }
    void adjust_player_stat(long,e_statborg_entry,short,long,bool);
    void adjust_team_stat(e_game_team,e_statborg_entry,short,long);
#else
    void adjust_player_stat(long i,int kind,int count,int,bool) {
        assert(count==1 && (i&65535)<8);
        ++seen.counters[i&65535][kind];
        if (kind==_statborg_entry_assists) seen.assist_order=++seen.order;
        if (kind==_statborg_entry_kills) seen.kill_order=++seen.order;
        if (kind==_statborg_entry_deaths) seen.death_order=++seen.order;
    }
#endif
};
struct s_game_engine_globals {
    c_game_statborg statborg;
    long ever_active_teams;
    long game_engine_index,flags,round_start_time,active_teams,shared_team_lives[8];
} globals,*game_engine_globals=&globals;
auto &tracker=globals.statborg;
s_game_engine_score_cache g_game_engine_score_cache[2];
auto tls_game_globals() { return &game; }
auto tls_game_allegiance_globals() { return &allegiance; }
auto tls_game_engine_globals() { return &globals; }
auto tls_player_mapping_globals() { return &mapping; }
bool game_engine_running() { return true; }
struct c_game_engine {
#ifdef CHAIN_SCORE
    void player_damaged_player(long,long,long,bool) const;
#endif
    bool team_is_enemy(e_game_team,e_game_team) const;
    long player_killed_player_get_kill_message(long,long,bool) const;
    virtual void player_killed_player(long,long,long,bool,KillFlags,long) const;
    long get_type() const { return globals.game_engine_index; }
    virtual void player_assisted_with_kill(long i) const { ++seen.assist_callbacks[i&65535]; }
#ifdef SLAYER_SCORING
    void recompute_team_score(e_game_team,long,e_team_scoring_method) const;
    long compare_players(long,long) const { return 0; }
    long compare_teams(e_game_team,e_game_team) const { return 0; }
#endif
};
c_game_engine *game_engines[11];
#ifdef SLAYER_SCORING
struct c_slayer_engine : c_game_engine {
    void player_killed_player(long,long,long,bool,KillFlags,long) const override;
    void player_assisted_with_kill(long) const override;
} engine;
#else
c_game_engine engine;
#endif
auto current_game_engine_entry() { return &engine; }
void game_results_damage_statistic_increment(int i,int kind,int damage,int n) {
    assert(i>=0 && i<8 && n==1);
    seen.by_damage[i][kind]=damage+1;
}
int game_statborg_results_statistic_get_current(long,long,long) { return 0; }
#ifdef SLAYER_SCORING
void game_results_statistic_set(long,int,int,long);
#else
void game_results_statistic_set(long,int,int,long) {}
#endif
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
