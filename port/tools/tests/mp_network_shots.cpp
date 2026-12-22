// Synthetic BR inputs shared with the weapon replay. Keep distinct event
// and weapon worlds, passing only explicit records between roles.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>
#define WEAPON_REPLAY
#define TRIGGER_TO_SCORE
namespace fire {}
using namespace fire;
namespace fire {
#include "weapon_firing.cpp"
constexpr int _object_mask_weapon=4;
auto object_get_and_verify_type(long i,int mask) { return object_try_and_get_and_verify_type(i,mask); }
auto tls_game_time_globals() { return &ticks; }
#include "recovery.inc"
void start(int hz,int mode) {
    reset(hz);
    simulation.options={mode,2};
    g_network_configuration={0,.66f,.1f,1.f};
    world.unit.unit.player_index=1;
    identifiers.next_shot_identifier=701;
    shooters[1]={};
    trigger.behavior=4;
    trigger.primary_barrel=trigger.barrel_index=0;
    bd.flags=3584;
    bd.damage_reporting_type=11;
    bd.prediction_type=2;
    bd.rounds_per_second_lower=bd.rounds_per_second_upper=15;
    bd.shots_minimum=bd.shots_maximum=3;
    bd.recovery_time=.28f;
    bd.rounds_per_shot=0;
    bd.tracer_frequency=2;
    bd.error_lower=.15f*.017453293f;
    bd.error_upper=.50f*.017453293f;
    bd.error_rate_b=5;
    bd.error_decay_rate_b=10;
    projectile_def.initial_velocity=180;
    projectile_def.targeting_flags=32;
    mag.predicted_rounds_loaded=mag.rounds_loaded=def.magazines.data[0].rounds_loaded_maximum=36;
    mag.predicted_rounds_inventory=mag.rounds_inventory=72;
    step(0);
}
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
struct Report {
    long reference;
    s_simulation_weapon_fire_event_data data;
};
Report capture(int mode,bool contact=false,int type=0) {
    reset(mode);
    definition.barrels[0].flags=fire::bd.flags;
    headers[3].object_type=type;
    auto &l=fire::launch;
    assert(l.events && !l.queued);
    s_simulation_action_projectile_fire_result r{};
    assert(l.results<=1);
    if (l.results) {
        auto &p=l.reported[0];
        assert(!p.impact_valid);
        r={p.projectile_id,false,-1,-1,{},p.conical_valid,p.conical_random_seed};
    }
    if (contact) {
        r={0,true,3,0,{},true,125};
        r.impact_position.x=2;
    }
    simulation_action_weapon_fire(2,0,l.secondary,&r,contact ? 1 : l.results,false);
    assert(seen.sent==1 && seen.reference==101);
    if (mode==5) assert((seen.mask&0xffffffffUL)==0xfffffff7UL);
    return {seen.reference,seen.event};
}
enum Change { clean, lost_queue, stale, swapped, dropped, wrong, dead, no_barrel, replacement, gunner_changed };
void deliver(Report report,Change change=clean,int mode=5,int shift=0,bool deleted=false,bool bad_node=false) {
    reset(mode);
    definition.barrels[0].flags=fire::bd.flags;
    input.allocation_failure=change==lost_queue;
    input.lost_target=deleted;
    unsigned char cells[1024];
    c_bitstream tape{};
    tape.set_data(cells,sizeof(cells));
    receiver.event_payload_encode(sizeof(report.data),&report.data,&tape,true);
    s_simulation_weapon_fire_event_data data{};
    tape.set_data(cells,tape.get_space_used_in_bytes());
    assert(receiver.event_payload_decode(sizeof(data),&data,&tape,true) && tape.pos==tape.size);
    if (change==stale) report.reference=109; // maps to a handle with no live object
    s_replication_allocation_block block{sizeof(data),&data};
    distributed.event_handler.m_type_collection=&types;
    distributed.event_handler.process_incoming_event(_simulation_event_type_weapon_fire,&report.reference,1,&block);
    assert(!block.block_data && seen.queued==(change!=lost_queue));
    if (!seen.queued) return;
    target.nodes[0].dx+=shift;
    if (bad_node) target.node_matrices.size=0;
    auto other_weapon=weapon;
    switch (change) {
    case swapped: owner.unit.current_weapon_indices[0]=owner.unit.current_weapon_indices[1]=1; break;
    case dropped: owner.unit.weapon_object_indices[0]=NONE; break;
    case wrong: weapon.item.object.definition_index=1; break;
    case dead: owner.object.damage_flags=4; break;
    case no_barrel: definition.barrel_count=0; break;
    case replacement:
        headers[2].datum=&other_weapon; // reused slot, same definition
        fire::mag.rounds_loaded=17;
        break;
    case gunner_changed: headers[1].object_type=1; owner.unit.gunner_object_index=4; break;
    default: break;
    }
    simulation_queue_event_apply(&element);
    headers[2].datum=&weapon;
}
}

// Use the real setter with a layout adapter. Only the four round counts
// cross the adapter. The unit entity packet itself is not simulated.
namespace ammo {
struct s_weapon_magazine { short rounds_loaded,rounds_inventory,predicted_rounds_loaded,predicted_rounds_inventory; };
struct weapon_datum { long definition_index; unsigned char predicted; s_weapon_magazine magazines[1]; } slot;
struct s_weapon_magazine_definition { short rounds_loaded_maximum,rounds_inventory_maximum; };
struct weapon_definition { s_weapon_magazine_definition magazines[1]; } tag{{{36,108}}};
void *unit_get(long) { return &slot; }
void *tag_get(long,long) { return &tag; }
#define units_min(a,b) ((a)<(b)?(a):(b))
#define units_max(a,b) ((a)>(b)?(a):(b))
#include "ammo.inc"
void update(short loaded,short reserve) {
    auto &m=fire::mag;
    slot.predicted=fire::w.prediction_ticks;
    auto &a=slot.magazines[0];
    a={m.rounds_loaded,m.rounds_inventory,m.predicted_rounds_loaded,m.predicted_rounds_inventory};
    units_weapon_set_magazine_rounds(1,loaded,reserve);
    m.rounds_loaded=a.rounds_loaded; m.rounds_inventory=a.rounds_inventory;
    m.predicted_rounds_loaded=a.predicted_rounds_loaded; m.predicted_rounds_inventory=a.predicted_rounds_inventory;
}
}

namespace tests {
using events::Report;
void tick(int n) { while (n-->0) fire::step(0); }
void predict(int hz,Report *out) {
    fire::start(hz,4);
    int count=0;
    for (int t=0;t<=2*hz/15;++t) {
        fire::step(t ? 0 : fire::down,t ? 0 : 1);
        if (fire::launch.events>count) {
            assert(count<3 && t==count*hz/15);
            out[count++]=events::capture(4);
        }
    }
    assert(count==3 && fire::launch.updates==3 && fire::mag.rounds_loaded==33);
    assert(fire::w.prediction_ticks==hz);
}
void reconcile(int hz,int host_loaded,int host_reserve,bool late=false) {
    Report scratch[3];
    predict(hz,scratch);
    if (!late) ammo::update(host_loaded,host_reserve);
    tick(hz-1);
    assert(fire::w.prediction_ticks==1 && fire::mag.rounds_loaded==33 && fire::mag.rounds_inventory==72);
    tick(1);
    assert(!fire::w.prediction_ticks && fire::mag.rounds_loaded==(late ? 36 : host_loaded));
    if (late) ammo::update(host_loaded,host_reserve);
    assert(fire::mag.rounds_loaded==host_loaded && fire::mag.rounds_inventory==host_reserve);
}
void schedules(int hz,Report *r) {
    const int gap=hz/15;
    struct Schedule { const char *name; int ids[3],arrival[3]; int expected; };
    const Schedule cases[]={
        {"clean",{0,1,2},{0,gap,2*gap},3},
        {"100ms",{0,1,2},{hz/10,hz/10+gap,hz/10+2*gap},3},
        {"jitter",{0,1,2},{gap,2*gap,2*gap},3},
        {"reordered",{1,0,2},{gap,gap+1,2*gap},3},
        {"omit middle",{0,2,-1},{0,2*gap,0},2},
        {"duplicate first",{0,0,-1},{0,0,0},2},
        {"late first",{0,-1,-1},{hz,0,0},1}
    };
    for (auto &c:cases) {
        fire::start(hz,5);
        Report echo[3]{};
        int time=0,n=0;
        for (int i=0;i<3 && c.ids[i]>=0;++i) {
            tick(c.arrival[i]-time);
            time=c.arrival[i];
            events::deliver(r[c.ids[i]]);
            assert(events::seen.dispatches && !events::PM_QUEUE_REJECTIONS);
            echo[n++]=events::capture(5);
        }
        int loaded=fire::mag.rounds_loaded,reserve=fire::mag.rounds_inventory;
        std::printf("%d Hz %s: host %d launches, %d/%d\n",hz,c.name,fire::launch.updates,loaded,reserve);
        assert(fire::launch.updates==c.expected && loaded==36-c.expected && reserve==72);
        fire::start(hz,4);
        time=0;
        for (int i=0;i<n;++i) {
            tick(c.arrival[i]-time);
            time=c.arrival[i];
            events::deliver(echo[i],events::clean,4);
        }
        assert(fire::launch.updates==c.expected && fire::mag.rounds_loaded==loaded);
        reconcile(hz,loaded,reserve);
        if (c.ids[1]==1) reconcile(hz,loaded,reserve,true);
    }
}
void stale_ammo(int hz) {
    Report r[3];
    predict(hz,r);
    ammo::update(33,72);
    ammo::update(35,72); // older snapshot applied last
    tick(hz);
    assert(fire::mag.rounds_loaded==35 && fire::mag.rounds_inventory==72);
    ammo::update(33,72);
    assert(fire::mag.rounds_loaded==33);
    fire::start(hz,5);
    events::deliver(r[0]);
    events::deliver(r[0]);
    tick(hz/15);
    events::deliver(r[1]);
    tick(hz/15);
    assert(fire::launch.updates==3 && !events::PM_QUEUE_REJECTIONS);
    events::deliver(r[2]);
    assert(fire::launch.updates==3 && fire::mag.rounds_loaded==33 && events::PM_QUEUE_REJECTIONS==1);
    std::printf("%d Hz full burst plus duplicate: %d launches, %d loaded, last rejection %d\n",
        hz,fire::launch.updates,int(fire::mag.rounds_loaded),events::PM_QUEUE_REJECTIONS);
    tick(hz/2);
    events::deliver(r[0]);
    assert(fire::launch.updates==4 && fire::mag.rounds_loaded==32 && !events::PM_QUEUE_REJECTIONS);
    reconcile(hz,32,72);
}
void transitions(int hz,Report r) {
    events::reset();
    events::input.missing_ref=true;
    events::send();
    assert(!seen.sent && !seen.queued && !events::PM_QUEUE_REJECTIONS);
    for (auto change:{lost_queue,stale,swapped,dropped,wrong,dead,no_barrel,replacement,gunner_changed}) {
        for (int delay:{0,hz/10,hz/2}) {
            fire::start(hz,5);
            tick(delay);
            // State changes at 100 ms, before queue application on equality.
            bool changed=delay>=hz/10;
            events::deliver(r,changed ? change : clean);
            bool accepted=!changed || change==replacement || change==gunner_changed;
            assert(!events::PM_QUEUE_REJECTIONS && events::seen.queue_reports==accepted);
            assert(events::seen.interrupts==accepted && fire::launch.updates==accepted);
            assert(fire::mag.rounds_loaded==(changed && change==replacement ? 17 : 36)-accepted);
            if (changed && change==gunner_changed) assert(events::seen.unit==4);
        }
    }
    fire::start(hz,5);
    events::deliver(r,dead);
    tick(hz/2);
    events::deliver(r,stale); // old unit no longer resolves after respawn
    assert(!fire::launch.updates && !events::PM_QUEUE_REJECTIONS);
    reconcile(hz,36,72);

    for (bool recovering:{false,true}) for (int offset:{0,1}) {
        fire::start(hz,5);
        fire::mag.rounds_loaded=0;
        fire::def.magazines.data[0].rounds_reload=36;
        assert(fire::weapon_magazine_start_or_continue_reload(fire::gun,0));
        fire::mag.fire_id=hz/10+offset;
        if (recovering) { fire::b.state_1=2; fire::b.ticks=hz/5; }
        events::deliver(r);
        assert(events::seen.interrupts==1 && events::seen.checks==1);
        assert(events::PM_QUEUE_REJECTIONS==recovering && events::seen.dispatches==!recovering);
        int shots=!recovering && !offset;
        assert(fire::launch.updates==shots && fire::mag.rounds_loaded==(offset ? 0 : 36)-shots);
        assert(fire::mag.rounds_inventory==(offset ? 72 : 36));
        reconcile(hz,fire::mag.rounds_loaded,fire::mag.rounds_inventory);
    }
}
void moving(int hz) {
    for (int type:{0,1}) {
        fire::start(hz,4);
        fire::step(fire::down,1);
        Report r=events::capture(4,true,type);
        assert(r.data.impact_target_count==1);
        for (int kind=0;kind<4;++kind) {
            fire::start(hz,5);
            tick(kind ? hz/10 : 0);
            events::deliver(r,clean,5,kind ? -16 : 0,kind==2,kind==3);
            assert(fire::launch.updates==1 && fire::launch.has_seed[0] && fire::launch.seeds[0]==125);
            assert((fire::launch.placements[0].forward.i<0)==(kind==1));
            // A distinct cosmetic handler uses the node at effect receipt.
            s_simulation_projectile_object_impact_effect_event_data fx{};
            fx.material_index=7; fx.position.x=2;
            long ref=kind==2 ? -1 : 13;
            assert(object_effect.apply_game_event(1,&ref,sizeof(fx),&fx));
            assert(seen.effects==(kind<2));
            if (seen.effects) assert(seen.x==(kind ? -4 : 12));
        }
    }
}
}
int main() {
    for (int hz:{30,60}) {
        events::Report burst[3];
        tests::predict(hz,burst);
        tests::schedules(hz,burst);
        tests::stale_ammo(hz);
        tests::transitions(hz,burst[0]);
        tests::moving(hz);
    }
    std::puts("Host, observer, correction, switch, reload, rejection, gunner and moving node checks passed");
}
