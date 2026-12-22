#include "death_setup.h"

void start(bool teams=true) {
    reset();
    slots=5; in_round=true;
    globals.flags=teams ? 8 : 0;
    globals.ever_active_teams=3;
    rules.team_scoring_method=_team_scoring_method_sum;
    slayer.initialize();
    logbook={};
    for (auto &cache:g_game_engine_score_cache) cache.time=tick;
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
    start(); assert(!game_engine_adjust_player_score(NONE,1));
    roster[1].configuration.host.team_index=NONE; award();
    assert(points(1)==1 && !total(blue) && logbook.requested==2);
    assert(g_game_engine_score_cache[0].time==NONE && g_game_engine_score_cache[1].time==NONE && (globals.flags&1));
}
int main() {
    attribution(); bonuses(); gates();
    std::puts("Slayer points, assists, bonuses, team totals and authority passed");
}
