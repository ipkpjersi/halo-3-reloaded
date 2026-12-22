#include <cwchar>
#include "death_setup.h"

void start(bool teams=true) {
    reset();
    stat_entity.entity_index=12; stat_index=0; coop=false;
    standings={};
    limited=false; starting=true; pending_start=false; session_count=0;
    for (int i=0;i<8;++i) roster[i].player_identifier=i;
    slots=5; in_round=true; game.game_finished=0;
    globals.flags=teams ? 8 : 0;
    globals.ever_active_teams=3;
    rules.team_scoring_method=_team_scoring_method_sum;
    slayer.initialize();
    logbook={};
    for (auto &cache:g_game_engine_score_cache) cache.time=NONE;
}
int points(int i) { return game_engine_get_player_score(handle(i),false); }
int total(int t) { return game_engine_get_scores_player_score(t,false); }
void award(int killer=1,unsigned flags=0,int streak=1,bool betrayal=false) {
    engine.player_killed_player(handle(killer),NONE,handle(0),betrayal,KillFlags(flags),streak);
}
void attribution() {
    start();
    assert(slayer.m_score_to_win==25 && slayer.m_kill_points==1 && !slayer.m_assist_points);
    hit(2,50); finish(1,100);
    assert(seen.killer==handle(1) && logbook.base==1);
    assert(points(1)==1 && points(2)==0 && points(0)==0);
    assert(total(blue)==1 && total(red)==0);
    assert(tracker.get_player_stat(2,_statborg_entry_assists)==1);
    assert(tracker.get_team_stat(blue,_statborg_entry_assists)==1);
    assert(tracker.get_team_stat(blue,_statborg_entry_kills)==1);
    assert(tracker.get_team_stat(red,_statborg_entry_deaths)==1);
    assert(logbook.player[1][6]==1 && logbook.player[1][8]==1);
    assert(logbook.player[2][9]==1 && logbook.player[0][10]==1);
    assert(logbook.teams[blue][6]==1 && logbook.teams[blue][9]==1);
    assert(logbook.requested==0x30007 && logbook.custom==1);
    start(); finish(0); assert(points(0)==-1 && total(red)==-1 && logbook.player[0][12]==1);
    start(); finish(4); assert(points(4)==-1 && total(red)==-1 && logbook.player[4][11]==1);
    start(); finish(4,100,true);
    assert(points(4)==-1 && total(red)==-1 && !logbook.player[4][11] && seen.message==2);
    start(); finish(NONE); assert(points(0)==0 && total(red)==0 && logbook.player[0][10]==1);
    start(); hit(1,75); finish(NONE); assert(points(1)==1 && !seen.info);
    start(); slayer.m_assist_points=2; slayer.m_kill_points=3; slayer.m_death_points=-1;
    slayer.m_headshot_points=4; hit(2,50); finish(1);
    assert(points(1)==7 && points(2)==2 && points(0)==-1);
    assert(total(blue)==9 && total(red)==-1 && logbook.custom==3);
    start(); slayer.m_assist_points=2; hit(2,50); units[1].unit.driver_object_index=2;
    finish(1); assert(points(2)==2 && total(blue)==3 && logbook.player[2][9]==1);
    start(); slayer.m_death_points=-2; slayer.m_betrayal_points=-3;
    finish(4); assert(points(4)==-3 && points(0)==-2 && total(red)==-5);
    start(); slayer.m_death_points=-2; finish(0); assert(points(0)==-1);
    start(); slayer.m_death_points=-2; finish(NONE); assert(!points(0));
    start(false); hit(2,50); finish(1);
    assert(points(1)==1 && !total(blue) && logbook.requested==7 && !logbook.custom);
}
void bonuses() {
    start(); slayer.m_melee_points=2; slayer.m_assassination_points=4;
    finish(1,100,false,(3<<2)|2);
    assert(points(1)==5); // assassination replaces melee
    start(); slayer.m_melee_points=2; finish(1,100,false,3<<2); assert(points(1)==3);
    start(); slayer.m_sticky_points=2; finish(1,100,false,(27<<2)|2); assert(points(1)==3);
    start(); slayer.m_splatter_points=3; finish(1,100,false,2<<2); assert(points(1)==4);
    for (int streak:{0,4,5,6,10}) {
        start(); slayer.m_killing_spree_points=3;
        tracker.stats[1].killing_spree=streak-1;
        finish(1); assert(points(1)==(streak==5 || streak==10 ? 4 : 1));
    }
    start(); slayer.m_leader_killed_points=2; slayer.m_elimination_points=3;
    slayer.m_headshot_points=4; slayer.m_killing_spree_points=5;
    award(1,0xf0,5); assert(points(1)==15); // both elimination flags count once
    start(false); slayer.m_elimination_points=3;
    award(1,1<<_game_engine_kill_flag_solo_elimination); assert(points(1)==4);
    start(); slayer.m_headshot_points=5; award(4,16,1,true); assert(points(4)==-1);
    start(); slayer.m_headshot_points=5; award(0,16,1,false); assert(points(0)==-1);
    start(); slayer.m_headshot_points=5; roster[0].flags=2;
    award(); assert(!points(1)); award(1,16); assert(points(1)==5);
}
void gates() {
    start(); game.options.game_simulation=4; slayer.m_assist_points=3;
    award(); engine.player_assisted_with_kill(handle(2));
    assert(logbook.base==1 && !logbook.changes && !total(blue));
    start(); in_round=false; slayer.m_assist_points=3;
    award(); engine.player_assisted_with_kill(handle(2)); assert(!logbook.changes);
    start(); slayer.m_assist_points=-1; engine.player_assisted_with_kill(NONE); assert(!logbook.changes);
    engine.player_assisted_with_kill(handle(2)); assert(points(2)==-1 && total(blue)==-1);
    start();
    roster[1].configuration.host.team_index=8;
    assert(game_engine_adjust_player_score(handle(1),3));
    tracker.adjust_player_stat(1,_statborg_entry_kills,1,NONE,true);
    assert(points(1)==3 && logbook.requested==2 && !logbook.player[1][8]);
    start(); assert(!game_engine_adjust_player_score(NONE,1));
    roster[1].configuration.host.team_index=NONE; award();
    assert(points(1)==1 && !total(blue) && logbook.requested==2);
    assert(g_game_engine_score_cache[0].time==NONE && g_game_engine_score_cache[1].time==NONE && (globals.flags&1));
}
void team_rules() {
    start(); game_engine_adjust_team_score_for_composition(blue);
    assert(!logbook.changes && !logbook.custom);
    start(); rules.team_scoring_method=_team_scoring_method_none;
    finish(1);
    assert(points(1)==1 && total(blue)==0 && tracker.get_team_stat(blue,_statborg_entry_kills)==1);
    for (int sign:{1,-1}) {
        start();
        rules.team_scoring_method=sign==1 ? _team_scoring_method_maximum : _team_scoring_method_minimum;
        assert(game_engine_adjust_player_score(handle(1),sign*4));
        assert(total(blue)==sign*4);
        game_engine_adjust_player_score(handle(2),sign*3);
        assert(total(blue)==sign*4 && logbook.custom==1);
        // A new leader crosses the old one by one point on a two-point change.
        game_engine_adjust_player_score(handle(2),sign*2);
        assert(points(2)==sign*5 && total(blue)==sign*4 && logbook.custom==1);
        game_engine_adjust_team_score_for_composition(blue);
        assert(total(blue)==sign*4);
    }
    start();
    tracker.players[1].pending=29999;
    tracker.teams[blue].pending=29999;
    game_engine_adjust_player_score(handle(1),5);
    assert(points(1)==30000 && total(blue)==30000);
    assert(logbook.last_new==30004 && logbook.teams[blue][6]==30000);
    start();
    tracker.players[1].pending=-29999; tracker.teams[blue].pending=-29999;
    game_engine_adjust_player_score(handle(1),-5);
    assert(points(1)==-30000 && total(blue)==-30000 && logbook.last_new==-30004);
    start();
    tracker.players[1].pending=30000;
    game_engine_adjust_player_score(handle(1),1);
    assert(points(1)==30000 && total(blue)==1); // sum uses requested delta
}
void rounds() {
    start();
    finish(1); assert(points(1)==1 && game_engine_get_player_score(handle(1),true)==1);
    tracker.stats_reset_for_round_switch();
    assert(!points(1) && !total(blue));
    assert(game_engine_get_player_score(handle(1),true)==1 && game_engine_get_scores_player_score(blue,true)==1);
    assert(logbook.player[1][7]==1 && logbook.teams[blue][7]==1);
    assert(tracker.get_player_stat(1,_statborg_entry_kills)==1 && !tracker.stats[1].killing_spree);
    game_engine_adjust_player_score(handle(1),3);
    assert(points(1)==3 && game_engine_get_player_score(handle(1),true)==4);
    game.game_finished=1;
    tracker.stats_reset_for_round_switch();
    assert(tracker.players[1].round_locked && tracker.teams[blue].round_locked && !tracker.players[0].round_locked);
    assert(points(1)==3 && total(blue)==3);
    assert(game_engine_get_player_score(handle(1),true)==4 && game_engine_get_scores_player_score(blue,true)==4);
    logbook.requested=0;
    tracker.stats_reset_for_round_switch();
    assert(!logbook.requested && game_engine_get_player_score(handle(1),true)==4);
}
unsigned long build(s_statborg_update &snapshot,unsigned long mask) {
    assert(stats_entity.build_updated_state_data(nullptr,&mask,sizeof(snapshot),&snapshot));
    return mask;
}
void updates() {
    start();
    s_statborg_update flags_only{};
    tracker.players[1].round_locked=1;
    tracker.teams[blue].round_locked=1;
    assert(build(flags_only,0x1ffffff)==0x20002);
    assert(flags_only.players[1].flag && flags_only.teams[blue].flag && !build(flags_only,0x1ffffff));
    start(); hit(2,50); finish(1);
    s_statborg_update snapshot{};
    unsigned long requested=logbook.requested;
    assert(build(snapshot,requested)==0x30007 && !build(snapshot,requested));
    assert(snapshot.players[0].values[3]==1 && snapshot.players[1].values[0]==1 &&
           snapshot.players[1].values[2]==1 && snapshot.players[2].values[6]==1);
    assert(snapshot.teams[red].values[3]==1 && snapshot.teams[blue].values[0]==1);
    tracker.stats[1].killing_spree=17;
    assert(!build(snapshot,requested)); // eleven entries, not a full player row
    game.game_finished=1; tracker.stats_reset_for_round_switch(); tracker.m_finalized=true;
    unsigned long delta=build(snapshot,0x1ffffff);
    assert(delta==0x1020002 && snapshot.flag && snapshot.players[1].flag && snapshot.teams[blue].flag);
    assert(build(snapshot,0x1ffffff)==0);
    start(); game.options.game_simulation=4;
    for (auto &cache:g_game_engine_score_cache) cache.time=tick;
    assert(!stats_entity.update_game_entity(41,requested,sizeof(snapshot),&snapshot));
    assert(!points(1) && !tracker.update_mask && g_game_engine_score_cache[0].time==tick);
    assert(stats_entity.update_game_entity(42,1<<1,sizeof(snapshot),&snapshot));
    assert(points(1)==1 && !total(blue) && tracker.update_mask==2 && !tracker.m_finalized);
    assert(!tracker.stats[1].killing_spree && !logbook.changes);
    assert(g_game_engine_score_cache[0].time==NONE && g_game_engine_score_cache[1].time==NONE);
    assert(stats_entity.update_game_entity(42,requested|delta,sizeof(snapshot),&snapshot));
    assert(total(blue)==1 && tracker.m_finalized && tracker.update_mask==(requested|delta));
    assert(tracker.get_player_stat(2,_statborg_entry_assists)==1 && tracker.teams[blue].round_locked);
    assert(game_engine_get_scores_player_score(blue,true)==1 && game_engine_get_player_score(handle(1),true)==1);
    start(false);
    assert(stats_entity.update_game_entity(42,requested,sizeof(snapshot),&snapshot));
    assert(points(1)==1 && !total(blue) && !tracker.update_mask);
    s_statborg_update solo{};
    assert(build(solo,requested)==7);
}
#include "slayer_board_cases.h"

unsigned long transfer(const s_statborg_update &snapshot,unsigned long mask,int budget) {
    s_simulation_game_statborg_state_data source{},dest{};
    std::memcpy(&source,&snapshot,sizeof(source));
    c_bitstream fields(budget);
    unsigned long written=0,decoded=0;
    bool started=stats_entity.entity_update_encode(false,mask,&written,sizeof(source),&source,nullptr,&fields,0,true);
    assert(started==(budget>=25));
    if (!started) { assert(!written); return 0; }
    bool ok=stats_entity.entity_update_decode(false,&decoded,sizeof(dest),&dest,&fields,false);
    assert(ok==(written!=0) && written==decoded && fields.consumed());
    if (ok) {
        s_apply_statborg_update copy{};
        std::memcpy(&copy,&dest,sizeof(copy));
        assert(stats_entity.update_game_entity(42,decoded,sizeof(copy),&copy));
    }
    return decoded;
}
void delivery() {
    board_start(true,3);
    slayer.m_death_points=-2; slayer.m_assist_points=3;
    hit(2,50); finish(1);
    game.game_finished=1;
    tracker.stats_reset_for_round_switch(); tracker.m_finalized=true;
    s_statborg_update snapshot{};
    unsigned long mask=build(snapshot,0x1ffffff);
    assert(mask==0x1030007);
    const auto host=rows_for();
    assert(host.rows[0].score==4 && row(host,0).score==-2 && row(host,2).score==3);
    board_start(true,3); game.options.game_simulation=4; game.game_finished=1;
    assert(!transfer(snapshot,0,2048));
    assert(!transfer(snapshot,mask,24) && !transfer(snapshot,mask,25));
    assert(!tracker.m_finalized && !tracker.update_mask);
    unsigned long partial=transfer(snapshot,mask,210);
    assert(partial==1 && !tracker.m_finalized && points(0)==-2 && !points(1) && !total(red));
    auto interim=rows_for();
    assert(row(interim,0).score==-2 && row(interim,1).score==0);
    // Explicitly supply remaining fields. Scheduling is outside this fixture.
    assert(transfer(snapshot,mask&~partial,2048)==(mask&~partial));
    assert(tracker.m_finalized && tracker.update_mask==mask && !logbook.requested);
    const auto client=rows_for();
    assert(client.count==host.count);
    for (int i=0;i<host.count;++i) {
        auto &a=host.rows[i]; auto &b=client.rows[i];
        assert(a.type==b.type && a.player_index==b.player_index && a.team_index==b.team_index);
        assert(a.place==b.place && a.score==b.score && a.round_score==b.round_score);
    }
    assert(tracker.m_player_stats[2][6]==1 && tracker.m_team_stats[red][3]==1);
    assert(total(red)==-2 && total(blue)==4);
}
#ifdef IMPORT_DEATHS
#include "death_receipts.h"
#endif
#ifndef TRIGGER_TO_SCORE
int main() {
    attribution(); bonuses(); gates(); team_rules(); rounds(); updates();
    team_board(); tie_breaks(); board_edges(); final_results(); request_gates(); delivery();
#ifdef IMPORT_DEATHS
    replay_deaths();
#else
    std::puts("Slayer points, assists, team totals, round locks, updates and scoreboard rows passed");
#endif
}
#endif
