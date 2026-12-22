// Use the real player and team rows, with local sinks for results, update
// requests and the base mode callback. Nothing leaves the test process.
#define MIN(x,y) ((x)<(y) ? (x) : (y))
#define PD_EVENT(...) ((void)0)
#define TEST_BIT(v,n) (((v)&(1UL<<(n)))!=0)
constexpr int k_maximum_teams=8;
using e_game_results_statistic=int;
struct ScoreLog {
    unsigned long requested;
    int changes,custom,base;
    long last_old,last_new;
    int player[8][16],teams[8][16];
} logbook;
c_game_engine_slayer_variant slayer, *slayer_variant=&slayer;
void game_engine_slayer_traits_initialize_player_traits(c_player_traits *) {}
struct Rules {
    e_team_scoring_method team_scoring_method;
    Rules *get_active_variant() { return this; }
    void custom_team_score_stats(e_game_team,long old_score,long new_score) {
        ++logbook.custom; logbook.last_old=old_score; logbook.last_new=new_score;
    }
} rules;
auto current_game_variant() { return &rules; }
auto get_current_entry() { return &engine; }
auto current_game_engine() { return &engine; }
auto default_game_engine_get_statborg() { return &tracker; }
bool thread_state_test() { return false; }
namespace game_simulation {
    bool game_is_predicted() { return game.options.game_simulation==4; }
    bool game_is_authoritative() { return !game_is_predicted(); }
}
bool game_is_authoritative() { return game_simulation::game_is_authoritative(); }
void game_engine_handle_player_killed(const c_slayer_engine *e,long k,long object,long v,bool b,KillFlags f,long streak) {
    ++logbook.base;
    e->c_game_engine::player_killed_player(k,object,v,b,f,streak);
}
int slots;
player_datum *player_get(long i) { return datum_get<player_datum>(player_data,i); }
player_datum *datum_try_and_get_absolute(s_data_array *,long i) {
    return i>=0 && i<slots && roster[i].identifier ? roster+i : nullptr;
}
long player_try_and_get_player_index_from_absolute_player_index(long i) {
    return datum_try_and_get_absolute(player_data,i) ? handle(i) : NONE;
}
template<class T> T *datum_get_typed(s_data_array *a,long i) { return datum_get<T>(a,i); }
template<class T> struct c_data_iterator {
    int slot;
    void begin(s_data_array * = nullptr) { slot=-1; }
    bool next() { return ++slot<slots; }
    T *get_datum() { return roster+slot; }
    long get_index() { return handle(slot); }
};
using c_player_in_game_iterator=c_data_iterator<player_datum>;
void default_player_iterator_begin(c_player_in_game_iterator *it) { it->begin(player_data); }
void simulation_action_game_statborg_update(unsigned long);
struct s_simulation_gamestate_entity_datum { long entity_index; } stat_entity;
struct EntityTable { void *data; } entity_table{&stat_entity}, *g_simulation_gamestate_entity_data=&entity_table;
bool coop;
int stat_index;
long game_engine_globals_get_statborg_gamestate_index() { return stat_index; }
bool game_is_cooperative() { return coop; }
void simulation_entity_update(long entity,long view,unsigned long mask) {
    assert(entity==12 && view==NONE);
    logbook.requested|=mask; ++logbook.changes;
}
void game_results_statistic_set(long player,int team,int stat,long value) {
    assert(stat>=0 && stat<16);
    if (player!=NONE) { assert(player>=0 && player<8); logbook.player[player][stat]=value; }
    else { assert(team>=0 && team<8); logbook.teams[team][stat]=value; }
}
static_assert(sizeof(s_statborg_update)==sizeof(s_apply_statborg_update));
static_assert(sizeof(s_statborg_kill_stat)==sizeof(s_player_statborg_statistics));
static_assert(sizeof(s_statborg_team)==24);

constexpr int _game_results_statistic_in_game_total_score=7;
struct s_simulation_entity {};
struct c_simulation_game_statborg_entity_definition {
    bool build_updated_state_data(const s_simulation_entity *,unsigned long *,long,void *);
    bool update_game_entity(long,unsigned long,long,const void *);
    bool gameworld_attachment_valid(long i) { return i==42; }
} stats_entity;
auto statborg_current_game_engine() { return &engine; }
