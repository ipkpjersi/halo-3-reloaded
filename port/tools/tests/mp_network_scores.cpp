// Keep the scoreboard fixture's actual award, encoder, decoder, apply and GUI
// row builders. Explicitly schedule masks after the sender has produced them.
#define TRIGGER_TO_SCORE
#include "slayer_scoring.cpp"

constexpr unsigned long all=0x1ffffff, final_bit=1UL<<24;
void client(bool finished=true) {
    board_start(true,3);
    game.options.game_simulation=4;
    game.game_finished=finished;
}
void same_board(const c_gui_scoreboard_data &host) {
    auto d=rows_for();
    assert(d.count==host.count && tracker.m_finalized);
    for (int i=0;i<d.count;++i) {
        auto &a=d.rows[i]; auto &b=host.rows[i];
        assert(a.type==b.type && a.player_index==b.player_index && a.team_index==b.team_index);
        assert(a.score==b.score && a.round_score==b.round_score && a.place==b.place);
    }
    assert(tracker.get_player_stat(1,_statborg_entry_kills)==1);
    assert(tracker.get_player_stat(2,_statborg_entry_assists)==1);
    assert(tracker.get_team_stat(blue,_statborg_entry_assists)==1);
    assert(tracker.get_team_stat(red,_statborg_entry_deaths)==1);
}
int main() {
    board_start(true,3);
    slayer.m_death_points=-2; slayer.m_assist_points=3;
    hit(2,50); finish(1);
    s_statborg_update live{},next{},done{};
    auto active=build(live,all);
    assert(active==0x30007 && !build(live,all));
    tracker.stats_reset_for_round_switch();
    next=live;
    auto reset_rows=build(next,all);
    assert(reset_rows==active);
    game_engine_adjust_player_score(handle(1),2);
    game.game_finished=1;
    tracker.stats_reset_for_round_switch();
    tracker.m_finalized=true;
    auto mask=build(done,all);
    assert(mask==(active|final_bit));
    auto host=rows_for();
    assert(row(host,1).score==3 && row(host,2).score==3 && host.rows[0].score==6);

    client(false);
    assert(transfer(live,active,2048)==active);
    assert(row(rows_for(),1).round_score==1 && total(blue)==4);
    assert(transfer(next,reset_rows,2048)==active);
    assert(row(rows_for(),1).round_score==0 && row(rows_for(),1).score==1);
    game.game_finished=1;
    assert(transfer(done,mask,2048)==mask);
    same_board(host);

    // Late attachment. Split the actual encoded mask into two deliveries.
    client();
    auto first=transfer(done,mask,210);
    assert(first==1 && !tracker.m_finalized && row(rows_for(),0).score==-2);
    auto rest=mask&~first;
    client();
    assert(transfer(done,rest,2048)==rest);
    assert(tracker.m_finalized && !row(rows_for(),0).score && !tracker.get_player_stat(0,_statborg_entry_deaths));
    assert(transfer(done,first,210)==first);
    same_board(host);
    assert(transfer(done,first,210)==first);
    same_board(host);

    // Inject an old row after the final update. The cumulative receipt mask
    // alone cannot tell us if the values in it are current.
    assert(transfer(live,2,210)==2);
    assert(tracker.update_mask==mask && tracker.m_finalized && !tracker.players[1].round_locked);
    assert(tracker.get_player_stat(1,_statborg_entry_kills)==1 && row(rows_for(),1).score!=3);
    std::printf("Final with stale killer: %ld instead of 3, team %ld\n",
        long(row(rows_for(),1).score),long(rows_for().rows[0].score));
    assert(transfer(done,2,210)==2);
    same_board(host);

    // Reattach with no retained rows. Roster membership is a separate input.
    client();
    roster[2].configuration.host.team_index=red;
    assert(transfer(done,final_bit,210)==final_bit);
    assert(tracker.m_finalized && row(rows_for(),2).score==0);
    assert(transfer(done,active,2048)==active);
    assert(row(rows_for(),2).team_index==red && row(rows_for(),2).score==3);
    roster[2].configuration.host.team_index=blue;
    same_board(host);
    std::puts("Scores: round rollover, split final, omitted victim, duplicate, stale row and roster recovery passed");
}
