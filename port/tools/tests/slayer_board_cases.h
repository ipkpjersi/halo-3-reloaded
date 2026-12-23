// Exercise the actual scoreboard update. Synthetic labels preserve numeric
// arguments (zero-based place, combined score, current round score).
void board_start(bool teams,int count) {
    start(teams); slots=count;
    for (auto &cache:g_game_engine_score_cache) cache.time=NONE;
}
c_gui_scoreboard_data rows_for(long mode=2) {
    c_gui_scoreboard_data d{};
    d.m_scoreboard_mode=mode;
    d.update();
    return d;
}
const s_gui_scoreboard_player_row &row(const c_gui_scoreboard_data &d,int slot) {
    for (int i=0;i<d.count;++i)
        if (!d.rows[i].type && d.rows[i].player_index==handle(slot)) return d.rows[i];
    assert(false);
    return d.rows[0];
}
void team_board() {
    board_start(true,5);
    slayer.m_assist_points=2; slayer.m_kill_points=3; slayer.m_death_points=-1;
    hit(2,50); finish(1);
    auto d=rows_for();
    assert(d.count==7);
    assert(d.rows[0].type==1 && d.rows[0].team_index==blue && d.rows[0].score==5 && !d.rows[0].place);
    assert(d.rows[1].player_index==handle(1) && d.rows[1].score==3);
    assert(d.rows[2].player_index==handle(2) && d.rows[2].score==2);
    assert(d.rows[3].player_index==handle(3) && d.rows[3].score==0 && d.rows[3].place==0);
    assert(d.rows[4].type==1 && d.rows[4].team_index==red && d.rows[4].score==-1 && d.rows[4].place==1);
    assert(row(d,0).score==-1 && row(d,0).place==1 && row(d,4).place==1);
    assert(game_engine_choose_winner_index()==blue);
    assert(game_engine_get_player_place(handle(3))==2); // individual rank differs from label
    assert(game_engine_find_team_place(7)==NONE);
    tracker.stats_reset_for_round_switch();
    game_engine_adjust_player_score(handle(4),4);
    d=rows_for(1);
    assert(d.rows[0].team_index==red && d.rows[0].score==3 && d.rows[0].round_score==4);
    assert(row(d,1).score==3 && row(d,1).round_score==0 && row(d,1).place==1);
    assert(row(d,4).score==4 && row(d,4).round_score==4 && !row(d,4).place);
    game.game_finished=1;
    tracker.stats_reset_for_round_switch();
    tracker.m_finalized=true;
    d=rows_for();
    assert(d.rows[0].team_index==blue && d.rows[0].score==5 && d.rows[0].round_score==0);
    assert(row(d,1).place==0 && row(d,4).place==1);
    assert(game_engine_find_team_place(red)==1 && game_engine_choose_winner_index()==red);
}
void tie_breaks() {
    board_start(false,3);
    tracker.players[0].pending=tracker.players[1].pending=4;
    tracker.players[2].pending=3;
    tracker.m_player_stats[1][_statborg_entry_kills]=2;
    auto d=rows_for();
    assert(d.count==3 && d.rows[0].player_index==handle(1));
    assert(d.rows[0].place==0 && d.rows[1].place==0 && d.rows[2].place==2);
    assert(game_engine_scoring_get_player_compound_rank(handle(0),0)==1);
    assert(game_engine_scoring_get_player_compound_rank(handle(2),0)==4);
    assert(game_engine_choose_winner_index()==NONE && game_engine_get_player_place(handle(7))==NONE);
    tracker.m_player_stats[0][_statborg_entry_kills]=2;
    tracker.m_player_stats[1][_statborg_entry_deaths]=1;
    d=rows_for(); assert(d.rows[0].player_index==handle(0));
    tracker.m_player_stats[0][_statborg_entry_deaths]=1;
    tracker.m_player_stats[1][_statborg_entry_assists]=1;
    d=rows_for(); assert(d.rows[0].player_index==handle(1) && d.rows[1].place==0);
    tracker.m_player_stats[0][_statborg_entry_assists]=1;
    d=rows_for(); assert(d.rows[0].player_index==handle(0));
    // A point award must invalidate the list even within the very same tick.
    assert(g_game_engine_score_cache[0].time==tick);
    game_engine_adjust_player_score(handle(2),2);
    assert(g_game_engine_score_cache[0].time==NONE && g_game_engine_score_cache[1].time==NONE);
    d=rows_for();
    assert(d.rows[0].player_index==handle(2) && d.rows[1].place==1 && d.rows[2].place==1);
    assert(game_engine_choose_winner_index()==handle(2));
    board_start(true,2);
    tracker.m_team_stats[blue][_statborg_entry_kills]=1;
    d=rows_for();
    assert(d.rows[0].team_index==blue && d.rows[0].type==1 && !d.rows[0].place && !d.rows[2].place);
    assert(game_engine_choose_winner_index()==NONE);
}
void board_edges() {
    board_start(false,3);
    tracker.players[1].pending=10; roster[1].flags=2;
    tracker.players[2].pending=9; roster[2].unit_index=NONE; roster[2].lives=0;
    limited=true;
    auto d=rows_for();
    assert(d.rows[0].player_index==handle(0) && d.rows[2].player_index==handle(1));
    assert(row(d,1).left && row(d,2).dead && row(d,2).place==1);
    pending_start=true; d=rows_for(); assert(!row(d,2).dead);
    starting=false; d=rows_for();
    assert(d.count==3 && d.rows[0].place==blank && d.rows[0].score==blank);
    session_count=2;
    starting=true; d=rows_for();
    assert(row(d,0).session_player_index==0 && row(d,1).session_player_index==1);
    assert(row(d,2).session_player_index==NONE && row(d,2).score==9);
    d=rows_for(3);
    assert(d.count==2 && d.rows[0].player_index==NONE && d.rows[0].score==blank);
    board_start(true,2);
    globals.ever_active_teams=1;
    game_engine_adjust_player_score(handle(1),3);
    d=rows_for();
    assert(total(blue)==3 && d.rows[0].team_index==blue && d.rows[0].type==1);
    assert(d.rows[0].score==0 && row(d,1).score==3);
    board_start(true,2);
    roster[0].configuration.host.team_index=NONE;
    d=rows_for();
    assert(d.count==3 && d.rows[0].type==1 && d.rows[1].type==1 && d.rows[2].player_index==handle(1));
    board_start(false,2);
    tracker.players[0].pending=5; tracker.players[1].pending=2;
    tracker.players[0].total=1; tracker.players[1].total=9;
    game.game_finished=1;
    d=rows_for();
    assert(d.rows[0].player_index==handle(1) && d.rows[0].place==1);
    tracker.m_finalized=true;
    d=rows_for();
    assert(d.rows[0].place==0 && d.rows[0].score==11);
    // Finished GUI compares rounds won before total. The rank list uses the
    // total before rounds won. Both inputs are explicitly supplied.
    tracker.m_player_stats[0][_statborg_entry_rounds_won]=1; ++tick;
    d=rows_for();
    assert(d.rows[0].player_index==handle(0) && d.rows[0].place==1 && d.rows[1].place==0);
}

void final_results() {
    board_start(true,5);
    slayer.m_assist_points=2; hit(2,50); finish(1);
    game.game_finished=1; tracker.stats_reset_for_round_switch(); tracker.m_finalized=true;
    game_engine_update_score_and_standing();
    assert(standings.team[blue].writes==1 && standings.team[blue].score==3 && standings.team[blue].place==0);
    assert(standings.team[red].writes==1 && standings.team[red].score==0 && standings.team[red].place==1);
    assert(standings.player[1].score==1 && standings.player[1].place==1 && standings.player[2].score==2);
    assert(logbook.player[1][2] && logbook.player[2][2] && logbook.player[3][2] && !logbook.player[0][2]);
    auto d=rows_for();
    assert(row(d,1).place==0 && row(d,1).score==1);
    board_start(true,1);
    game.game_finished=1; tracker.m_finalized=true;
    game_engine_update_score_and_standing();
    assert(standings.team[blue].writes==1 && standings.team[red].writes==1 && !logbook.player[0][2]);
    board_start(false,3);
    tracker.players[0].pending=tracker.players[1].pending=4;
    tracker.players[2].pending=3;
    game.game_finished=1; tracker.stats_reset_for_round_switch(); tracker.m_finalized=true;
    game_engine_update_score_and_standing();
    assert(standings.player[0].place==0 && standings.player[1].place==0 && standings.player[2].place==2);
    assert(logbook.player[0][2]==1 && logbook.player[1][2]==1 && !logbook.player[2][2]);
    assert(!game_engine_are_players_tied() && game_engine_choose_winner_index()==NONE);
    board_start(false,2);
    game.game_finished=1; tracker.m_finalized=true;
    game_engine_update_score_and_standing();
    assert(game_engine_are_players_tied() && !logbook.player[0][2] && !logbook.player[1][2]);
    board_start(false,1);
    game_engine_update_score_and_standing();
    assert(!game_engine_are_players_tied() && logbook.player[0][2]);
    board_start(false,2);
    roster[1].flags=2; game_engine_update_score_and_standing();
    assert(standings.player[1].writes==1 && !logbook.player[1][1] && !logbook.player[1][2]);
}
void request_gates() {
    for (int test=0;test<5;++test) {
        start();
        if (test==0) game.options.game_simulation=1;
        if (test==1) coop=true;
        if (test==2) stat_entity.entity_index=NONE;
        if (test==3) stat_index=NONE;
        if (test==4) game.options.game_simulation=4;
        tracker.adjust_player_stat(1,_statborg_entry_kills,1,8,true);
        assert(!logbook.requested && tracker.m_player_stats[1][2]==1 && tracker.m_team_stats[blue][2]==1);
    }
    start(); roster[0].lives=1; globals.shared_team_lives[0]=1;
    finish(1);
    assert(seen.shared_updates==1 && points(1)==1 && roster[0].lives==1);
    unit_record_damage(0,10,0,true,handle(1),blue,1,56);
    assert(points(1)==1 && units[1].unit.killing_spree_count==1);
    start(); slayer.m_leader_killed_points=3;
    game_engine_adjust_player_score(handle(0),2);
    finish(1);
    assert(points(1)==4 && (seen.notice_flags&(1<<_game_engine_kill_flag_leader)));
}
