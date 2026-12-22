// Keep the two worlds separate. Event slot 2 and fire slot 1 refer to the
// same weapon. Sender and receiver use independent shooter state on remote fire.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <iomanip>
#include <string>
#include <new>
#define WEAPON_REPLAY
#define REPLAY_HANDS
#define TRIGGER_TO_SCORE
namespace fire {}
using namespace fire; // extracted bodies also use ::qualified weapon references
namespace fire {
#include "weapon_firing.cpp"
constexpr int _object_mask_weapon=4;
auto object_get_and_verify_type(long i,int mask) { return object_try_and_get_and_verify_type(i,mask); }
auto tls_game_time_globals() { return &ticks; }
long unit_inventory_try_get_weapon(long i,int slot) {
    return slot<0 ? NONE : unit_get(i)->unit.weapon_object_indices[slot];
}
int interrupted;
void simulation_action_unit_reload_interrupt(long i,bool first,bool second) {
    assert(i==owner);
    interrupted=first+2*second;
}
enum { _unit_message_put_away_end_primary, _unit_message_put_away_end_secondary };
void weapon_put_away(long,bool,bool) {}
bool weapon_can_be_stowed(long,long) { return false; }
void item_hide_inventory(long) {}
void weapon_stow(long,long) { std::abort(); }
void unit_action_send_message_to_first_person(long,int) {}
#include "recovery.inc"

struct Profile {
    std::string name,level;
    weapon_definition data{};
    unsigned flags[2]{};
    int report[2]{};
    float speed[2]{};
    bool read() {
        auto &in=std::cin;
        if (!(in>>name>>level)) return false;
        reset();
        in>>def.magazines.count>>def.magazines.data[0].rounds_loaded_maximum
          >>def.magazines.data[0].rounds_reload>>def.m_flags.bits
          >>def.heat_recovery_threshold>>def.overheated_threshold>>def.heat_detonation_threshold
          >>def.heat_detonation_fraction>>def.heat_loss_per_second>>def.heat_loss_age_scale>>def.heat_rate_scale
          >>def.misfire_start>>def.misfire_chance>>def.reload_interrupt_mode>>def.trigger_count;
        for (int i=0;i<def.trigger_count;++i) {
            auto &t=def.triggers[i];
            in>>t.flags>>t.input>>t.behavior>>t.primary_barrel>>t.barrel_index>>t.prediction_type
              >>t.autofire_time>>t.autofire_threshold>>t.secondary_action>>t.primary_action
              >>t.charging_time>>t.charged_time>>t.overcharged_action>>t.cancelled_trigger_throw
              >>t.release_time>>t.lock_time>>t.locked_time>>t.tracking_time;
        }
        in>>def.barrel_count;
        for (int i=0;i<def.barrel_count;++i) {
            auto &x=def.barrels[i];
            int kind,present;
            in>>x.flags>>x.rounds_per_second_lower>>x.rounds_per_second_upper>>x.shots_minimum
              >>x.shots_maximum>>x.recovery_time>>x.recovery_fraction>>x.magazine_index
              >>x.minimum_rounds>>x.rounds_per_shot>>x.tracer_frequency>>x.prediction_type
              >>x.direction_error_lower>>x.direction_error_upper>>x.dual_error_rate>>x.dual_error_decay_rate
              >>x.dual_error_minimum>>x.dual_error_lower>>x.dual_error_upper>>x.dual_damage_scale
              >>x.distribution_function>>x.projectile_count>>x.spread_angle>>x.error_minimum
              >>x.error_lower>>x.error_upper>>kind>>x.heat_recovery_threshold>>x.amount_a>>x.amount_b
              >>x.error_rate>>x.error_decay_rate>>x.illumination_recovery_rate>>x.ejection_port_recovery_rate
              >>x.rate_of_fire_acceleration>>x.rate_of_fire_deceleration>>x.error_rate_b>>x.error_decay_rate_b
              >>present;
            x.damage_reporting_type=kind;
            if (present) in>>flags[i]>>report[i]>>speed[i];
            else x.projectile_index=NONE;
            assert(in && x.magazine_index>=-1 && x.magazine_index<def.magazines.count);
        }
        data=def;
        return true;
    }
    void start(int hz,int mode) const {
        reset(hz);
        draw=2007;
        simulation.options={mode,2};
        g_network_configuration={0,.66f,.1f,1.f};
        world.unit.unit.player_index=1;
        identifiers.next_shot_identifier=701;
        shooters[1]={};
        def=data;
        mag.predicted_rounds_loaded=mag.rounds_loaded=def.magazines.data[0].rounds_loaded_maximum;
        for(int i=0;i<def.barrel_count;++i) {
            auto &projectile=i ? other_projectile_def : projectile_def;
            projectile={};
            projectile.initial_velocity=speed[i];
            projectile.targeting_flags=flags[i];
            projectile.reporting_type=report[i];
        }
    }
};
}
#undef PD_ADD
#undef PD_EVENT
#undef TEST_BIT
#undef SET_BIT
#undef VALID_INDEX
#undef TAG_GET
#undef MIN
#undef MAX
#undef PIN
namespace events {}
using namespace events;
namespace events {
#include "shot_events.cpp"
}

void barrels(const fire::Profile &p) {
    for(int i=0;i<p.data.barrel_count;++i) {
        std::cout<<"barrel "<<p.name<<' '<<p.level<<' '<<i;
        for(int hz:{30,60}) for(int mode:{1,4,5}) {
            p.start(hz,mode);
            auto &x=fire::def.barrels[i];
            auto &l=fire::launch;
            int before=fire::mag.rounds_loaded;
            fire::weapon_barrel_fire(fire::gun,i,false);
            fire::weapons_fire_barrels();
            int debit=before-fire::mag.rounds_loaded;
            std::cout<<' '<<debit<<'/'<<l.updates<<'/'<<l.events;
            assert(l.updates==l.spawned);
            assert(debit==(x.magazine_index<0 ? 0 : x.minimum_rounds));
            bool local=mode==1 || x.prediction_type==1 || (mode==4 && x.prediction_type==2);
            assert(l.spawned==(local && x.projectile_index!=fire::NONE ? x.projectile_count : 0));
            assert(l.events==(mode!=1 && x.prediction_type!=1));
        }
        std::cout<<'\n';
    }
}


struct Request {
    int tick;
    bool primary,local;
    int count;
    events::s_simulation_action_projectile_fire_result results[16]{};
    Request(int t):tick(t),primary(fire::launch.secondary),local(fire::launch.queued),count(fire::launch.results) {
        for(int j=0;j<count;++j) {
            auto &x=fire::launch.reported[j];
            assert(!x.impact_valid); // initial update observer has no contact hints
            results[j]={x.projectile_id,false,-1,-1,{},x.conical_valid,x.conical_random_seed};
        }
    }
    void enqueue(bool deny=false,bool missing=false,bool lost_target=false) const {
        events::reset(local ? 5 : 4);
        auto &x=events::definition.barrels[0];
        x.prediction_type=fire::bd.prediction_type;
        x.damage_reporting_type=fire::bd.damage_reporting_type;
        x.flags=fire::bd.flags;
        events::input.allocation_failure=deny;
        events::input.missing_ref=missing;
        events::input.lost_target=lost_target;
        events::simulation_action_weapon_fire(2,0,primary,results,count,local);
        if (!local) {
            assert(seen.sent==1);
            unsigned char cells[1024];
            c_bitstream tape{};
            tape.set_data(cells,sizeof(cells));
            receiver.event_payload_encode(sizeof(seen.event),&seen.event,&tape,true);
            role(5);
            s_simulation_weapon_fire_event_data incoming{};
            tape.set_data(cells,tape.get_space_used_in_bytes());
            assert(receiver.event_payload_decode(sizeof(incoming),&incoming,&tape,true));
            s_replication_allocation_block allocation{sizeof(incoming),&incoming};
            distributed.event_handler.m_type_collection=&types;
            distributed.event_handler.process_incoming_event(_simulation_event_type_weapon_fire,
                &seen.reference,1,&allocation);
            assert(!allocation.block_data);
        }
        assert(seen.queued==(!deny && !missing));
    }
    void deliver(bool swap=false,bool deny=false) const {
        enqueue(deny);
        if(swap) events::weapon.item.object.definition_index=1;
        if(!deny) simulation_queue_event_apply(&element);
    }
};

void trace(const char *path,int hz,int t,int start) {
    auto &l=fire::launch;
    std::cout<<"round "<<path<<' '<<hz<<' '<<t<<' '<<fire::mag.rounds_loaded<<' '<<l.updates-start
             <<' '<<fire::b.firing_error_fraction<<' '<<l.cone_max;
    if(l.updates>start) {
        auto &v=l.placements[start];
        assert(v.position.x==0 && v.position.y==0 && v.position.z==0 && v.forward.k==0);
        assert(l.initial[start].shot_id==701+start);
        std::cout<<' '<<l.initial[start].shot_id<<' '<<v.forward.i<<' '<<v.forward.j
                 <<' '<<fire::projectile_def.initial_velocity<<' '<<l.initial[start].damage_scale;
    }
    std::cout<<'\n';
}

void burst(const fire::Profile &p,int hz) {
    fire::launch={};
    Request requests[3]={Request(-1),Request(-1),Request(-1)};
    unsigned draws[3]{};
    unsigned seed=2007;
    for(auto &v:draws) { v=seed; seed=1664525u*seed+1013904223u; }
    for(int mode:{5,4}) {
        p.start(hz,mode);
        fire::step(0);
        int n=0;
        for(int i=0;i<hz/2;++i) {
            auto &l=fire::launch;
            int before=l.events,start=l.updates;
            int cones=l.cone_calls;
            fire::step(i ? 0 : fire::down,i ? 0 : 1);
            if(before==l.events) continue;
            assert(n<3 && l.events==before+1 && i==n*hz/15);
            Request r(i);
            if(mode==5) {
                assert(r.local && l.updates==start);
                assert(l.cone_calls==cones+1);
                fire::draw=draws[n]; // pair the creation draw with the client's
                r.deliver();
                assert(seen.dispatches==1 && !seen.errors && !seen.checks);
            } else {
                assert(!r.local);
                requests[n]=r;
            }
            assert(l.updates==start+1 && fire::mag.rounds_loaded==35-n);
            assert(l.cone_calls==cones+(mode==5 ? 2 : 1));
            assert(std::fabs(fire::b.firing_error_fraction-(i+1)*5.f/hz)<.00001f);
            trace(mode==5 ? "host" : "client",hz,i,start);
            ++n;
        }
        assert(n==3);
    }
    for(int delay:{0,hz/10,-1}) {
        p.start(hz,5);
        int last=-1;
        for(auto &r:requests) {
            int tick=r.tick+(delay>0 ? delay : 0);
            while(last<tick) {
                if(delay<0) ++fire::ticks.time;
                else fire::step(0);
                ++last;
            }
            int start=fire::launch.updates;
            fire::draw=draws[start];
            r.deliver();
            assert(seen.checks==1 && seen.dispatches==1 && seen.errors==1);
            assert(fire::launch.updates==start+1 && fire::mag.rounds_loaded==35-start);
            float expected=(delay<0 ? start+1 : 1)*5.f/hz;
            assert(std::fabs(fire::b.firing_error_fraction-expected)<.00001f);
            trace(delay<0 ? "no_update" : delay ? "delayed" : "remote",hz,tick,start);
        }
        requests[2].deliver();
        assert(seen.checks==1 && !seen.dispatches && PM_QUEUE_REJECTIONS==1);
        assert(fire::mag.rounds_loaded==33 && fire::launch.updates==3);
    }
    for(int kind=0;kind<4;++kind) {
        p.start(hz,5);
        fire::step(0);
        auto &r=requests[0];
        r.deliver(kind==0,kind==1);
        if(kind>=2) {
            if(kind==3) for(int i=0;i<hz/3;++i) fire::step(0);
            r.deliver();
        }
        assert(fire::mag.rounds_loaded==(kind<2 ? 36 : 34) && fire::launch.updates==(kind<2 ? 0 : 2));
        std::cout<<"control "<<hz<<' '<<kind<<' '<<seen.checks<<' '<<seen.dispatches<<' '
                 <<fire::mag.rounds_loaded<<' '<<fire::launch.updates<<'\n';
    }
}

void pistol(const fire::Profile &p,int hz) {
    for(int duration:{1,hz/2,hz,hz+1}) for(bool shield:{false,true}) {
        p.start(hz,1);
        fire::world.unit.unit.targeting={{4},{0},1};
        fire::world.parent.object.shield_vitality=shield;
        fire::world.parent.object.maximum_shield_vitality=1;
        fire::world.obj_def.autoaim_flags=2;
        fire::step(0);
        for(int i=0;i<duration;++i) fire::step(fire::down,1);
        float charge=fire::weapon_trigger_get_charged_fraction(fire::gun,0);
        int state=fire::w.triggers[0].state;
        if(duration>hz) fire::weapon_reset(fire::gun);
        for(int i=0;i<5;++i) fire::step(0);
        auto &l=fire::launch;
        assert(l.updates==(duration<=hz));
        if(l.updates) {
            assert(l.placements[0].definition==(duration==hz ? 21 : 20));
            assert(l.projectiles[0].targeting_data.object_index==(duration==hz && shield ? 4 : -1));
        }
        std::cout<<"pistol "<<hz<<' '<<duration<<' '<<shield<<' '<<state<<' '<<charge<<' '<<l.updates;
        if(l.updates) std::cout<<' '<<l.placements[0].definition<<' '<<l.projectiles[0].targeting_data.object_index;
        std::cout<<'\n';
    }
}

void reload_cases(const fire::Profile &p,int hz) {
    p.start(hz,4);
    fire::step(0); fire::step(fire::down,1);
    Request r(0);
    for(bool changed:{false,true}) for(int offset:{0,1}) {
        p.start(hz,5);
        fire::mag.rounds_loaded=0;
        fire::mag.rounds_inventory=36;
        assert(fire::weapon_magazine_start_or_continue_reload(fire::gun,0));
        fire::mag.fire_id=hz/10+offset;
        r.deliver(changed);
        bool transfer=!changed && !offset;
        assert(seen.interrupts==!changed && seen.dispatches==!changed);
        assert(fire::mag.rounds_loaded==(transfer ? 35 : 0) && fire::mag.rounds_inventory==(transfer ? 0 : 36));
        assert(fire::launch.updates==transfer && fire::weapon_reloading(fire::gun,0,nullptr)==changed);
        std::cout<<"reload "<<hz<<' '<<changed<<' '<<offset<<' '<<seen.interrupts<<' '<<seen.dispatches
                 <<' '<<fire::mag.rounds_loaded<<' '<<fire::mag.rounds_inventory<<' '<<fire::launch.updates<<'\n';
    }
}

namespace fire {
void hands(const Profile &p,int hz) {
    if(!p.data.m_flags.test(_weapon_definition_can_be_dual_wielded)) return;
    p.start(hz,1);
    world.paired=true;
    world.unit.unit.dual_error_ticks[1]=game_seconds_to_ticks_round(.3f);
    weapon_barrel_fire(gun,0,false);
    weapons_fire_barrels();
    assert(launch.updates==1);
    assert(std::fabs(launch.initial[0].damage_scale-bd.dual_damage_scale)<.00001f);
    std::cout<<"paired "<<p.name<<' '<<hz<<' '<<launch.initial[0].damage_scale<<'\n';
    if(!def.magazines.count || !bd.minimum_rounds) return;
    for(bool melee:{false,true}) {
        p.start(hz,1);
        mag.rounds_loaded=0;
        mag.rounds_inventory=def.magazines.data[0].rounds_loaded_maximum;
        assert(weapon_magazine_start_or_continue_reload(gun,0));
        mag.fire_id=1;
        world.other=w;
        auto &unit=world.unit.unit;
        unit.current_weapon_indices[1]=1;
        unit.weapon_object_indices[1]=partner;
        assert(weapon_reloading(partner,-1,nullptr));
        if(melee) {
            interrupted=0;
            actions_unit_interrupt_reload(owner);
            assert(interrupted==3 && !weapon_reloading(partner,-1,nullptr));
        } else {
            unit_action_weapon_put_away_end(owner,true);
            assert(unit.current_weapon_indices[0]==NONE && weapon_reloading(partner,-1,nullptr));
        }
        auto &other=world.other.magazines[0];
        assert(!weapon_reloading(gun,-1,nullptr) && mag.rounds_loaded==0 && other.rounds_loaded==0);
        assert(mag.rounds_inventory==def.magazines.data[0].rounds_loaded_maximum &&
               other.rounds_inventory==mag.rounds_inventory);
    }
}

void failures(const Profile &p,int hz) {
    if(p.name=="battle_rifle") {
        p.start(hz,5);
        step(0); step(down,1);
        Request event(0);
        launch.fail=true;
        event.deliver();
        assert(launch.attempts==1 && !launch.updates && identifiers.next_shot_identifier==702);
        assert(mag.rounds_loaded==35 && events::seen.dispatches==1);
        for(bool changed:{false,true}) {
            p.start(hz,5);
            step(0); step(down,1);
            Request dropped(0);
            dropped.deliver(changed,!changed);
            assert(mag.rounds_loaded==35 && !launch.attempts && identifiers.next_shot_identifier==701);
        }
    }
    if(p.data.misfire_chance<=0) return;
    for(int i=0;i<p.data.barrel_count;++i) for(float roll:{0.f,.5f}) {
        p.start(hz,1);
        w.age=.95f;
        world.roll=roll;
        weapon_barrel_fire(gun,i,false);
        weapons_fire_barrels();
        bool exempt=def.barrels[i].flags&(1<<14);
        assert(launch.updates==(exempt || roll>0));
        std::cout<<"wear "<<p.name<<' '<<hz<<' '<<i<<' '<<roll<<' '<<launch.updates<<' '<<exempt<<'\n';
    }
}
void cadence(const Profile &p,int hz) {
    if(p.name!="assault_rifle" && p.name!="smg" && p.name!="spike_rifle" &&
       p.name!="needler" && p.name!="plasma_rifle" && p.name!="machinegun_turret" &&
       p.name!="covenant_carbine" && p.name!="magnum" && p.name!="sniper_rifle" &&
       p.name!="beam_rifle" && p.name!="excavator" && p.name!="shotgun" &&
       p.name!="rocket_launcher" && p.name!="flak_cannon" && p.name!="brute_shot" &&
       p.name!="missile_pod" && p.name!="spartan_laser" && p.name!="spartan_laser_overloaded") return;
    p.start(hz,1);
    step(0);
    bool laser=trigger.behavior==6;
    int primary=0,secondary=0,first=-1;
    for(int i=0;i<(laser ? 3*hz : hz);++i) {
        launch={};
        step(i ? held : down,1);
        for(int j=0;j<launch.updates;++j) {
            if(launch.placements[j].definition==20) ++primary;
            else { ++secondary; if(first<0) first=i; }
        }
    }
    int expected=1;
    if(p.name=="assault_rifle") expected=10;
    if(p.name=="smg") expected=15;
    if(p.name=="spike_rifle") expected=8;
    if(p.name=="needler") expected=hz==30 ? 9 : 10;
    if(p.name=="plasma_rifle") expected=hz==30 ? 7 : 8;
    if(p.name=="machinegun_turret") expected=7;
    if(laser) expected=hz==30 ? 25 : 50;
    assert(primary==expected && secondary==(laser ? 5 : 0));
    assert(first==(laser ? 5*hz/2+1 : -1));
    std::cout<<"cadence "<<p.name<<' '<<hz<<' '<<primary<<' '<<secondary<<' '<<first<<' '<<mag.rounds_loaded<<'\n';
}
}
#ifndef BR_TRACE
int main() {
    std::cout<<std::setprecision(9);
    fire::Profile p;
    while (p.read()) {
        barrels(p);
        for(int hz:{30,60}) {
            if(p.name=="battle_rifle") { burst(p,hz); reload_cases(p,hz); }
            if(p.name=="plasma_pistol") pistol(p,hz);
            fire::hands(p,hz);
            fire::failures(p,hz);
            fire::cadence(p,hz);
        }
    }
}
#endif
