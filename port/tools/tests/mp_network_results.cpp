// Distributed results messages use a separate sequence from scoreboard rows.
// Minimal records preserve the fields and array bounds used by the functions.
// No bitstream, actual message queue, achievement service or persistence.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "game/game_results_types.h"

struct s_game_results_statistic { short value; bool flag; };
using Stat=s_game_results_statistic;
struct s_entry { int id; };
struct s_game_results_team_data { int team_exists,standing,final_score,id; };
struct s_game_results_player_data { int player_exists,standing,team; };
struct Stats {
    struct {
        union { Stat game_statistics[51],statistics[51]; };
        Stat medals[58],achievements[49];
        struct { Stat values[5]; } damage_statistics[61];
    } player[16];
    Stat pvp_statistics[16][16][2];
    struct { Stat statistics[51]; } team[16];
};
struct Teams { s_game_results_team_data team[16]; };
struct c_game_results {
    bool summary_valid,finish_valid,finalized;
    long end_reason,finish_value;
    s_game_results_player_data players[16];
    Stats statistics;
    Teams teams;
    s_entry entries[16];
} g_current_game_results;
struct s_game_results_incremental {
    bool summary_valid,finish_valid,finalized;
    long summary_value,finish_value;
    struct { s_game_results_player_data player[16]; } players;
    struct { Stats values; } statistics;
    Teams teams;
    struct { s_entry machine[16]; } machines;
} previous;
struct s_game_results_packet_player { bool exists,has_definition; s_game_results_player_data definition; };
struct s_game_results_packet_team {
    bool exists,has_identifier;
    int flag,standing,final_score;
    s_game_results_team_data identifier[1];
};
struct s_game_results_packet_player_statistics {
    bool exists,statistics_valid,statistics_58_valid,statistics_49_valid;
    Stat statistics[51],statistics_58[58],statistics_49[49];
    struct { bool active; Stat values[5]; } damage[61];
};
struct s_game_results_packet_player_vs_player_statistics { bool valid; Stat statistics[2]; };
struct s_game_results_packet_team_statistics { bool valid; Stat statistics[51]; };
struct s_game_results_packet_machine { bool valid; s_entry identifier[1]; };
struct s_game_results_incremental_update {
    bool summary_valid,finish_valid,finalized;
    long summary_value,finish_value;
    s_game_results_packet_player players[16];
    s_game_results_packet_team teams[16];
    s_game_results_packet_player_statistics player_statistics[16];
    s_game_results_packet_player_vs_player_statistics player_vs_player_statistics[16][16];
    s_game_results_packet_team_statistics team_statistics[16];
    s_game_results_packet_machine machines[16];
};
struct s_network_message_distributed_game_results {
    long establishment_identifier,update_number;
    s_game_results_incremental_update update_data[1];
} g_network_message_decode_buffer,first,second,final,full;
struct c_game_results_replicator {
    s_game_results_incremental m_incremental;
    long m_next_update_number;
    bool m_receiving_updates,fatal_error;
};
struct s_simulation_distributed_view { c_game_results_replicator game_results; } distributed;
struct c_simulation_view { long m_view_type,m_establishment_identifier; s_simulation_distributed_view *m_distributed_view; };
c_simulation_view view{3,17,&distributed};
enum { _network_channel_state_connected, _network_message_type_distributed_game_results };
struct Channel { int get_state() { return _network_channel_state_connected; } } channel;
c_simulation_view *simulation_get_remote_view_by_channel(Channel *) { return &view; }
int grants;
void game_results_grant_top_player_achievement(c_game_results *) { ++grants; }
void game_results_apply_achievement_update(long,Stat const *) { assert(false); }
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "decisions.inc"

void receive(const s_network_message_distributed_game_results &m) {
    auto *network_channel=&channel;
    g_network_message_decode_buffer=m;
    switch (_network_message_type_distributed_game_results) {
#include "case.inc"
    }
}
auto &client=distributed.game_results;
void attach() {
    client={};
    client.m_receiving_updates=true;
    g_current_game_results={};
    grants=0;
}
void make(s_network_message_distributed_game_results &m,long n) {
    m.establishment_identifier=17;
    m.update_number=n;
    assert(game_results_calculate_incremental_update(&previous,m.update_data));
    game_results_apply_incremental_update(&previous,m.update_data);
}
constexpr int kills=_game_results_statistic_kills,assists=_game_results_statistic_assists;
void check_final() {
    const auto &g=g_current_game_results;
    assert(g.finalized && g.finish_valid && grants==1 && !client.fatal_error);
    assert(g.players[2].team==1 && g.teams.team[1].final_score==6);
    assert(g.statistics.player[1].statistics[kills].value==1);
    assert(g.statistics.player[2].statistics[assists].value==1);
}
int main() {
    auto &g=g_current_game_results;
    g.players[1]={1,0,1};
    g.players[2]={1,1,0};
    g.statistics.player[1].statistics[kills].value=1;
    make(first,0);
    g.players[2].team=1;
    g.statistics.player[2].statistics[assists].value=1;
    make(second,1);
    g.teams.team[1]={1,0,6,1};
    g.finalized=g.finish_valid=true;
    make(final,2);
    previous={};
    make(full,0);

    attach();
    view.m_establishment_identifier=18;
    receive(first);
    assert(!client.m_next_update_number && !g.players[1].player_exists);
    view.m_establishment_identifier=17;
    receive(first);
    receive(second);
    receive(final);
    check_final();

    attach();
    receive(first);
    receive(final);
    assert(client.fatal_error && !g.finalized && client.m_next_update_number==1);
    attach();
    receive(first);
    receive(second);
    receive(second);
    assert(client.fatal_error && client.m_next_update_number==2);

    attach();
    receive(full);
    check_final();
    receive(first); // forced zero from the same establishment after finalisation
    assert(client.m_next_update_number==1 && !client.m_incremental.finalized);
    check_final();
    std::puts("Results: numbered deltas, wrong session, gap, duplicate, fresh baseline and final guard passed");
}
