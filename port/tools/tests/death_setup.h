#include <cstdlib>
// Report a failing case to the test runner without a Windows assertion dialog.
#define assert(condition) do { if (!(condition)) { \
    std::fprintf(stderr,"%s:%d failed %s\n",__FILE__,__LINE__,#condition); std::exit(1); \
} } while (false)
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "objects/damage_reporting_types.h"
#include "game/game_engine_kill_flags_types.h"
#include "game/game_results_damage_type_description_types.h"
template<class E,class T,int N> struct c_flags {
    T bits;
    c_flags(T value=0):bits(value) {}
    void clear() { bits=0; }
    void set(E bit,bool on) { if (on) bits|=1L<<bit; else bits&=~(1L<<bit); }
    bool test(E bit) const { return (bits&(1L<<bit))!=0; }
    T get_unsafe() const { return bits; }
};
using KillFlags=c_flags<e_game_engine_kill_flags,long,24>;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wsign-compare"
#include "decisions.inc"
#pragma clang diagnostic pop

constexpr int sniper=(14<<2)|1;
e_game_team team(int slot) { return slot<0 ? _game_team_none : e_game_team(roster[slot].configuration.host.team_index); }
void reset(int rate=30) {
    hz=rate; tick=hz*100;
    game.options={2,2,{5}}; globals={}; globals.game_engine_index=1; globals.flags=8;
    globals.active_teams=3; override_message_id=NONE; game_engines[1]=&engine;
    seen={}; seen.message=seen.event_cause=seen.inserted=seen.grief=seen.killer=NONE;
    tracker={};
    for (int i=0;i<10;++i) {
        objects[i]={0,units+i};
        auto &u=units[i]; u={};
        u.object.parent_object_index=NONE;
        u.unit.parent_seat_index=u.unit.current_weapon_index=NONE;
        u.unit.player_index=i<8 ? handle(i) : NONE;
        u.unit.driver_object_index=u.unit.gunner_object_index=u.unit.killing_spree_time=NONE;
        for (auto &r:u.unit.damage_records) r={~0UL,0,NONE,NONE};
        if (i>=8) continue;
        auto &p=roster[i]; p={}; p.identifier=1; p.lives=NONE; p.unit_index=i; p.respawn_player_index=NONE;
        p.configuration.host.team_index=u.unit.team=(i==0 || i==4 ? red : blue);
        mapping.player_input_user_mapping[i]=NONE;
        tracker.stats[i].last_kill_time=NONE;
    }
}
void hit(int slot,float amount,int age=0,int source=-2,int report=11<<2) {
    assert(age>=0 && age<=tick);
    tick-=age;
    unit_record_damage(0,amount,0,false,handle(slot),team(slot),source==-2 ? slot : source,report);
    tick+=age;
}
void finish(int slot,float amount=100,bool flag=false,int report=sniper) {
    tracker.record_kill(0,handle(slot),team(slot),report,amount,flag);
}
