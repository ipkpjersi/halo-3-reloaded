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
    game.options={2,2,5}; globals={}; globals.game_engine_index=1; globals.flags=8;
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
void expect(int credit,int assists=0,bool exempt=false) {
    bool credited=credit!=NONE;
    bool teammate=credited && credit!=0 && team(credit)==team(0);
    bool kill=credited && team(credit)!=team(0);
    assert(seen.killer==handle(credit) && seen.victim==handle(0) && seen.notifications==1);
    assert(seen.inserted==(kill ? handle(credit) : NONE));
    assert(seen.betrayal==(teammate || credit==0));
    assert(seen.pvp[0]==credited && seen.pvp[1]==credited);
    assert(seen.notify_order<seen.death_order);
    if (kill) assert(seen.kill_order<seen.notify_order);
    if (assists) assert(seen.notify_order<seen.assist_order && seen.assist_order<seen.death_order);
    for (int i=0;i<8;++i) {
        auto &s=seen.counters[i];
        assert(s[_statborg_entry_deaths]==(i==0));
        assert(s[_statborg_entry_kills]==(kill && credit==i));
        assert(s[_statborg_entry_suicides]==(i==0 && credit==0));
        assert(s[_statborg_entry_betrayals]==(teammate && !exempt && credit==i));
        assert(s[_statborg_entry_assists]==((assists>>i)&1));
        assert(seen.assist_callbacks[i]==s[_statborg_entry_assists]);
    }
}
void direct_credit() {
    reset(); finish(1);
    expect(1); assert(seen.source==NONE && seen.info==sniper);
    assert(seen.by_damage[1][0]==15 && seen.by_damage[1][4]==15 && seen.by_damage[0][1]==15);
    reset(); hit(2,100); hit(1,10); finish(1,90);
    expect(1,1<<2); assert(seen.source==1 && seen.info==sniper);
    reset(); hit(2,5); hit(1,10); finish(1,90);
    expect(1,1<<2); // 40% of the earlier 10, not the final 90
    reset(); hit(1,100); hit(2,40); hit(3,40.01f); hit(4,200); finish(1);
    expect(1,1<<3);
    reset(); hit(2,40); hit(3,41); finish(1,100);
    expect(1,1<<3); assert(seen.source==NONE);
    reset(); hit(2,.4f); hit(3,.41f); finish(1,.01f);
    expect(1,1<<3);
    reset(); hit(1,0); hit(2,90); finish(1);
    expect(1);
    reset(); hit(1,10,7*hz); hit(2,5,20*hz); finish(1);
    expect(1,1<<2); assert(seen.source==1);
    reset(); hit(1,20); hit(2,50); roster[2].identifier=2; finish(1);
    expect(1);
    reset(); hit(1,20); roster[1].identifier=2; finish(1);
    expect(NONE);
    reset(); units[0].unit.player_index=NONE; finish(1);
    assert(!seen.notifications && seen.inserted==NONE && !seen.death_order && !seen.kill_order);
}
void indirect_credit() {
    reset(); finish(NONE); expect(NONE);
    reset(); finish(0); expect(0);
    reset(); finish(4); expect(4);
    assert(seen.grief==NONE && roster[0].respawn_player_index==handle(4) && seen.update_mask==1024);
    reset(); mapping.player_input_user_mapping[4]=0; finish(4); expect(4);
    assert(seen.grief==handle(4));
    reset(); roster[0].respawn_player_index=handle(3); finish(4); expect(4);
    assert(roster[0].respawn_player_index==handle(3) && !seen.update_mask);
    reset(); finish(4,100,true); expect(4,0,true);
    assert(roster[0].respawn_player_index==NONE);
    for (int slot:{NONE,0,4}) {
        reset(); hit(2,30,1); hit(1,60,2); finish(slot);
        expect(1,1<<2); assert(!seen.info && seen.source==1);
        assert(seen.by_damage[1][0]==1 && !seen.by_damage[1][4]);
    }
    reset(); hit(0,60); hit(2,25); finish(0);
    expect(0,1<<2);
    reset(); hit(4,60); hit(2,24); finish(4); expect(4);
    reset(); hit(4,100); finish(NONE); expect(NONE);
    reset(); hit(1,20); hit(4,50); finish(4);
    expect(4); // threshold is strict even when betrayal wins
    reset(); hit(1,21); hit(4,50); finish(4); expect(4,1<<1);
    reset(); hit(1,30); finish(4,100,true); expect(1);
    assert(seen.info==0 && seen.message==0 && !roster[4].respawn_penalty_ticks);
    reset(); hit(3,60,5); hit(2,60,1); finish(NONE); expect(3,1<<2);
    reset(); hit(1,60); hit(2,10); roster[1].identifier=2; finish(NONE); expect(2);
}
void boundaries() {
    for (int rate:{30,60}) {
        for (int d:{-1,0,1}) {
            reset(rate); hit(1,50,6*rate+d); finish(NONE); expect(d<0 ? 1 : NONE);
            reset(rate); hit(1,50,6*rate+d); finish(2,100); expect(2,1<<1);
            reset(rate); tracker.stats[1].last_kill_time=tick-4*rate-d;
            tracker.stats[1].multikill_count=2;
            finish(1); expect(1);
            assert(tracker.stats[1].multikill_count==(d<=0 ? 3 : 1));
        }
        reset(rate); tick=5*rate; hit(1,50,1); finish(NONE); expect(NONE);
        reset(rate); tick=6*rate; hit(1,50,1); finish(NONE); expect(1);
    }
}
void history() {
    auto &u=units[0].unit;
    reset(); hit(1,12,30,1); hit(1,8,1,7,9);
    assert(u.damage_records[0].damage==20 && u.damage_records[0].object_index==1);
    assert(u.damage_records[0].time==(unsigned long)tick-1 && u.damage_record_flags[0]==9);
    hit(3,4,0,1); assert(u.damage_records[0].damage==24 && u.damage_records[0].player_index==handle(1));
    assert(u.damage_records[1].player_index==NONE);
    reset(); hit(1,100,30); hit(2,30,20); hit(3,10,5); hit(5,5,2); hit(6,50);
    assert(u.damage_records[0].player_index==handle(1) && u.damage_records[1].player_index==handle(6));
    finish(NONE); expect(1,1<<6);
    reset(); hit(1,100,7*hz); hit(1,1,1); hit(2,80); finish(NONE); expect(1,1<<2);
    reset(); hit(1,10); hit(2,20); hit(1,5,0,2);
    assert(u.damage_records[0].damage==15 && u.damage_records[1].damage==25);
}
void unit_streak() {
    // This unit-level spree update runs separately from the player counters.
    for (int rate:{30,60}) for (int age:{4*rate,4*rate+1}) {
        reset(rate);
        units[1].unit.driver_object_index=2;
        units[1].unit.gunner_object_index=3;
        auto &driver=units[2].unit;
        driver.killing_spree_time=tick-age;
        driver.killing_spree_count=2;
        unit_record_damage(0,10,9,true,handle(1),blue,1,44);
        assert(driver.killing_spree_count==(age==4*rate ? 3 : 1));
        unit_record_damage(0,10,0,true,handle(1),blue,1,44);
        assert(units[3].unit.killing_spree_count==1 && !units[1].unit.killing_spree_count);
        units[3].object.damage_flags=4;
        unit_record_damage(0,10,0,true,handle(1),blue,1,44);
        assert(units[3].unit.killing_spree_count==1 && !seen.notifications);
        assert(!seen.kill_order && !seen.death_order);
    }
    reset(); roster[1].unit_index=NONE;
    unit_record_damage(0,5,0,true,handle(1),blue,2,44);
    assert(units[2].unit.killing_spree_count==1);
    unit_record_damage(0,5,0,true,handle(4),red,4,44);
    assert(!units[4].unit.killing_spree_count);
}
void driver_assist() {
    for (int driver:{NONE,1,2,4}) for (bool prior:{false,true}) {
        reset();
        units[1].object.parent_object_index=8;
        units[8].object.parent_object_index=9;
        objects[9].object_type=1;
        units[9].unit.driver_object_index=driver;
        if (prior) hit(2,50);
        finish(1); expect(1,(prior || driver==2) ? 1<<2 : 0);
    }
    reset(); roster[1].unit_index=NONE; units[1].unit.driver_object_index=2;
    finish(1); expect(1);
}
void notices() {
    reset(); finish(NONE); expect(NONE);
    assert(seen.message==13 && seen.event_cause==NONE && seen.event_victim==handle(0));
    reset(); finish(NONE,10,false,1<<2); expect(NONE); assert(seen.message==35);
    for (int code:{33,58}) {
        reset(); finish(NONE,10,false,code<<2); expect(NONE);
        assert(seen.message==NONE && seen.respawns==1);
    }
    reset(); finish(0); expect(0);
    assert(seen.message==1 && roster[0].respawn_penalty_ticks==3*hz);
    reset(); finish(4); expect(4);
    assert(seen.message==2 && roster[4].respawn_penalty_ticks==7*hz);
    reset(); finish(4,100,true); expect(4,0,true);
    assert(seen.message==2 && roster[4].respawn_penalty_ticks==7*hz);
    reset(); roster[0].respawn_timer=1; finish(4); expect(4);
    assert(seen.message==2 && roster[4].respawn_penalty_ticks==0);
    reset(); hit(1,20); finish(0); expect(1);
    assert(seen.message==0 && !roster[0].respawn_penalty_ticks && !seen.notice_flags);
    reset(); finish(1); expect(1);
    assert(seen.message==43 && seen.event_cause==handle(1) && seen.time_messages[41]==1);
    assert(seen.notice_flags==(1<<_game_engine_kill_flag_headshot) && seen.spree==1);
    reset(); finish(1,100,false,(3<<2)|2); expect(1);
    assert(seen.message==44 && seen.notice_flags==3 && seen.time_messages[42]==1);
    reset(); finish(1,100,false,(27<<2)|2); expect(1);
    assert(seen.message==42 && seen.notice_flags==(1<<_game_engine_kill_flag_sticky));
    reset(); finish(1,100,false,2<<2); expect(1);
    assert(seen.message==36 && seen.notice_flags==(1<<_game_engine_kill_flag_splatter));
    reset(); override_message_id=77; finish(1); expect(1); assert(seen.message==77);
    for (int rate:{30,60}) {
        // PC delay. A missing current unit alone does not grant this message.
        // With float(1/60), three ticks round slightly above 0.05f.
        const int first=rate==30 ? 2 : 3;
        for (int ticks:{first-1,first,first+1}) {
            reset(rate); roster[1].unit_index=NONE; roster[1].airborne_ticks=ticks;
            finish(1); expect(1);
            assert(seen.message==(ticks>=first ? 51 : 43));
            assert(seen.time_messages[37]==(ticks>=first));
        }
        reset(rate); roster[1].unit_index=NONE; roster[1].airborne_ticks=rate;
        hit(1,20); finish(NONE); expect(1);
        assert(seen.message==0 && !seen.time_messages[37]);
    }
    reset(); roster[0].lives=1; globals.shared_team_lives[0]=2; finish(1); expect(1);
    assert(roster[0].lives==1 && globals.shared_team_lives[0]==1 && seen.shared_updates==1);
    assert(seen.update_mask==0x200 && seen.respawns==1);
    reset(); roster[0].lives=1; finish(1); expect(1);
    assert(roster[0].lives==0 && !seen.shared_updates);
    reset(); roster[0].lives=2; globals.shared_team_lives[0]=2; finish(1); expect(1);
    assert(roster[0].lives==1 && !seen.shared_updates);
    // Deliberate direct notification, bypassing the normal predicted aftermath gate.
    reset(); game.options.game_simulation=4; roster[0].lives=1;
    game_engine_notify_player_killed(handle(1),NONE,handle(0),false,sniper,true);
    assert(roster[0].lives==1 && seen.message==NONE && seen.notifications==1 && seen.respawns==1);
}
#ifdef IMPORT_DEATHS
#include "death_receipts.h"
#endif

int main() {
    direct_credit(); indirect_credit(); boundaries(); history(); unit_streak(); driver_assist(); notices();
#ifdef IMPORT_DEATHS
    replay_deaths();
#else
    std::puts("Killer selection, damage history, deaths, assists, driver credit, timing and notices passed");
#endif
}
