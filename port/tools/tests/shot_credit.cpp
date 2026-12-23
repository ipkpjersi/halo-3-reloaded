// Real notification ring and SDK observation loop. Supply a small player roster,
// recording sinks, clock, and no generated aim context.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include "items/hit_evidence.h"

constexpr long NONE=-1;
struct s_player_shot_info { unsigned short identifier; unsigned char flags; long time; };
struct player_datum {
    int player_identifier, unit_index, flags;
    struct { struct { int team_index; } host; } configuration;
    s_player_shot_info shots[8];
} roster[3];
struct s_data_array { void *data; int size; } players{roster, sizeof(player_datum)};
s_data_array *tls_player_data() { return &players; }
player_datum *datum_try_and_get_absolute(s_data_array *, long i) { return i<3 ? roster+i : nullptr; }
player_datum *notifications_player_get(long i) { return roster+i; }
template<class T> struct c_data_iterator {
    int i;
    void begin(s_data_array *) { i=-1; }
    bool next() { return ++i<3; }
    int get_index() { return i; }
    T *get_datum() { return roster+i; }
};
enum { _game_engine_infection=1, _game_engine_juggernaut };
struct s_juggernaut_spawn_state { int player_index, state_status; };
struct s_game_engine_globals {
    unsigned short next_shot_identifier;
    int game_engine_index;
    s_juggernaut_spawn_state juggernaut() { return {NONE,0}; }
};
struct game_engine_infection_state { int zombies; };
struct game_engine_infection_engine_globals : s_game_engine_globals {
    game_engine_infection_state infection;
} engine;
s_game_engine_globals *game_engine_globals=&engine;
struct Variant { bool get_allied_against_juggernaut() { return false; } } *g_juggernaut_variant;
struct Game { struct { int game_playback; } options; } game;
long tick;
bool teams, running;
Game *tls_game_globals() { return &game; }
bool game_engine_has_teams() { return teams; }
bool game_is_ui_shell() { return false; }
bool game_engine_in_round() { return running; }
bool game_engine_running() { return running; }
bool game_engine_get() { return running; }
long credit_rate=30;
long game_tick_rate() { return credit_rate; }
long game_time_get() { return tick; }
bool port_is_virtual_bot_player_id(int *id) { return *id==1; }
bool port_diag_enabled() { return true; }
bool bot_tele_on() { return false; }
void bot_shots_log(long) {}
void bot_char_note_hit(int,int,long) {}
void hit_evidence::port_hit_write(const header *, const void *) {}
float clampf(float f,float lo,float hi) { return std::clamp(f,lo,hi); }

int PM_SHOTS, PM_HITS, records;
#define PD_ADD(metric,n) ((metric)+=(n))
#define PD_EVENT(type,id,...) ((void)(id))
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "decisions.inc"
#pragma clang diagnostic pop
s_rec_shot last;
static void rec_shot_write(const s_rec_shot &r) { ++records; last=r; }
static void bot_shot_context(s_bot_shot &,s_data_array *,player_datum *,bool) {}

void reset(bool active=true) {
    g_shots={}; game={}; engine={}; last={};
    tick=100; teams=running=true;
    records=PM_SHOTS=PM_HITS=0;
    engine.next_shot_identifier=101;
    for (auto &p:roster) {
        p={};
        for (auto &info:p.shots) info.identifier=0xffff;
    }
    roster[1].configuration.host.team_index=1;
    if (active) bot_shots_tick(true);
    ++tick;
}
short fire(int owner=0) { return game_engine_notify_shot_fired(owner,(11<<2)|3); }
void land(short id, int victim=1, int owner=0) { port_bot_shot_landed(owner,victim,id); }
void observe() { bot_shots_tick(true); }

void check_matching() {
    for (bool early:{false,true}) for (int victim:{0,1,2,3,16}) {
        reset();
        short id=fire();
        if (!early) observe();
        land(id,victim); land(id,victim);
        if (early) observe();
        land(id,victim);
        assert(PM_SHOTS==1 && g_shots.fired[0][11]==1);
        assert(PM_HITS==(victim==1 || victim==2) && records==PM_HITS);
        assert(g_shots.landed_all[0]==(victim==1) && g_shots.landed[0][11]==(victim==1));
        if (PM_HITS) assert(last.state==(victim==1 ? 3 : 1) && last.victim==victim);
    }
    reset();
    short id=fire();
    land(id,2); land(id,1); observe();
    assert(last.victim==2 && PM_HITS==1 && !g_shots.landed_all[0]);
    reset(); teams=false;
    id=fire(); observe();
    land(id+1); land(id,2,1); assert(!PM_HITS);
    land(id,2); assert(g_shots.landed_all[0]==1);
    reset(); roster[1].unit_index=NONE;
    id=fire(); observe(); land(id);
    assert(PM_HITS==1 && !g_shots.landed_all[0]);
    reset(); roster[0].player_identifier=1;
    id=fire(); observe(); tick+=7; land(id);
    assert(last.state==7 && last.landed_after==7 && records==1);
    reset(); engine.next_shot_identifier=65534;
    id=fire(); assert(id==-2); land(id);
    assert(fire()==-1); assert(fire()==0); observe();
    assert(PM_SHOTS==2 && PM_HITS==1);
    reset(); assert(fire(-1)==-1);
    running=false; assert(fire()==-1);
}

void check_timing() {
    reset(false);
    short id=fire(); bot_shots_tick(false); land(id);
    assert(!g_shots.active && !PM_SHOTS && !PM_HITS);
    game.options.game_playback=1; observe(); assert(!g_shots.active);
    reset();
    for (int i=0;i<9;++i) fire();
    observe(); observe();
    assert(PM_SHOTS==8 && roster[0].shots[0].identifier==109);
    ++tick; fire(); observe(); assert(PM_SHOTS==9);
    reset(); fire(); fire(); tick+=1801; fire();
    assert(roster[0].shots[0].identifier==103 && roster[0].shots[2].identifier==0xffff);
    reset(); fire(); observe(); fire(); ++tick; observe();
    assert(PM_SHOTS==1); // later write shares the newest time already scanned
    for (int lag:{2,3}) {
        reset(); id=fire(); tick+=lag; land(id); observe();
        assert(PM_HITS==(lag==2));
    }
    for (bool before_scan:{false,true}) {
        reset(); id=fire(); observe(); tick+=59; observe(); assert(!records);
        ++tick;
        if (before_scan) land(id);
        observe(); land(id);
        assert(records==1 && PM_HITS==before_scan && last.state==(before_scan ? 3 : 0));
    }
    reset(); fire(); observe(); running=false; observe();
    assert(records==1 && last.state==128 && !g_shots.active);
    reset();
    for (int i=0;i<65;++i) {
        fire(); if (i%8==7 || i==64) { observe(); ++tick; }
    }
    assert(PM_SHOTS==65 && records==1 && last.state==128);
}

#ifndef TRIGGER_TO_SCORE
int main(int argc,char **) {
    check_matching(); check_timing();
    std::fprintf(stderr,"Shot identity, team credit, scan order and expiry passed\n");
    if (argc==1) return 0;
    int id,calls,friendly;
#ifdef _MSC_VER
    auto scan=::scanf_s;
#else
    auto scan=std::scanf;
#endif
    while (scan("%d %d %d",&id,&calls,&friendly)==3) {
        reset();
        // These player slots and the ID are asserted at every damage callback
        // in projectile_receipts.h. Keep the target present during the callback.
        if (friendly) roster[1].configuration.host.team_index=0;
        short fired=fire(1);
        assert(id==(calls ? fired : -1));
        for (int i=0;i<calls;++i) land(short(id),0,1);
        observe();
        tick+=60; observe();
        assert(records==1 && PM_SHOTS==1 && PM_HITS==(calls>0));
        assert(g_shots.landed_all[1]==(calls>0 && !friendly));
        std::printf("%d\t%lu\n",PM_HITS,g_shots.landed_all[1]);
    }
}
#endif
