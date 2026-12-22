// No sockets, packets, game objects or timers. Pass the captured event record
// across the sender/receiver boundary and change roles explicitly.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "items/hit_evidence.h"
#include "items/hit_registration.h"
#include "items/weapon_fire_types.h"
#include "networking/replication/replication_prediction.h"
#include "units/unit_control.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

void role(int mode) {
    game.options={mode,mode,2};
    world={mode==5 ? 7 : 8,&distributed,&watcher};
}
void reset(int mode=4) {
    role(mode);
    seen={}; PM_QUEUE_REJECTIONS=0;
    input={}; input.local=input.ready=true;
    player.machine_index=3;
    weapon={}; weapon.item.owner_relation=true; weapon.item.unit_object_index=1;
    weapon.tracked_object_index=NONE;
    definition={}; definition.barrel_count=1;
    definition.barrels[0].prediction_type=2; definition.barrels[0].damage_reporting_type=11;
    owner={}; owner.unit.player_index=6; owner.unit.gunner_object_index=NONE;
    owner.unit.weapon_object_indices[0]=2; owner.unit.aiming_vector.i=1;
    owner.unit.targeting.target_object_index=NONE;
    gunner=owner;
    target.node_matrices={sizeof(target.nodes),offsetof(object_datum,nodes)};
    target.nodes[0].dx=10;
    headers[1]={0,&owner}; headers[2]={2,&weapon}; headers[3]={0,&target}; headers[4]={0,&gunner};
}
void send(bool queue=false,const s_simulation_action_projectile_fire_result *r=nullptr,long n=0) {
    simulation_action_weapon_fire(2,0,1,r,n,queue);
}
bool receive(int mode=5) {
    assert(seen.sent+seen.queued==1);
    role(mode);
    long ref=simulation_entity_get_gamestate_index(seen.reference);
    // A target can disappear independently of the shooter.
    if (input.lost_target) ref=11;
    receiver.prepare_event_data_for_gameworld(sizeof(seen.event),&seen.event);
    return receiver.apply_game_event(1,&ref,sizeof(seen.event),&seen.event);
}

void routing() {
    for (int i:{1,2,3}) { reset(i); send(); assert(!seen.sent); }
    reset(); input.cooperative=true; send(); assert(!seen.sent);
    reset(); definition.barrels[0].prediction_type=1; send(); assert(!seen.sent);
    reset(); input.local=false; send(); assert(!seen.sent);
    reset(); owner.unit.player_index=NONE; send(); assert(!seen.sent);
    owner.unit.gunner_object_index=4; send();
    assert(seen.sent && seen.reference==101 && seen.mask==0xffffffff && seen.delay==17);
    assert(receive() && seen.unit==4 && !seen.predicted && seen.debits==1 && seen.recovery==1);
    reset(5); input.local=false; send();
    assert(seen.sent==1 && !seen.queued && (seen.mask&0xffffffffUL)==0xfffffff7UL);
    assert(receive(4) && seen.predicted && seen.errors==1 && seen.forced==NONE);
    reset(5); player.machine_index=NONE; send(); assert(seen.mask==0xffffffff);
    reset(5); owner.unit.player_index=NONE; send(); assert(seen.sent && seen.mask==0xffffffff);
    for (bool queue:{false,true}) {
        reset(5); input.missing_ref=true; send(queue); assert(!seen.sent && !seen.queued);
        reset(5); world.m_world_type=6; send(queue); assert(!seen.sent && !seen.queued);
    }
    reset(5); weapon.item.owner_relation=false; input.inventory=NONE; send(true);
    assert(seen.reference==102 && receive() && !seen.facing);
}

void admission() {
    for (int i=0;i<6;++i) {
        reset(); send();
        switch (i) {
        case 0: owner.object.damage_flags=4; break;
        case 1: owner.unit.current_weapon_indices[0]=owner.unit.current_weapon_indices[1]=1; break;
        case 2: owner.unit.weapon_object_indices[0]=NONE; break;
        case 3: weapon.item.object.definition_index=1; break;
        case 4: definition.barrel_count=0; break;
        case 5: seen.reference=109; break;
        }
        assert(!receive() && !seen.interrupts && !seen.dispatches && !PM_QUEUE_REJECTIONS);
    }
    reset(); input.ready=false; send();
    assert(!receive() && seen.checks==1 && seen.interrupts==1 && seen.facing==1);
    assert(!seen.debits && !seen.errors && !seen.dispatches && PM_QUEUE_REJECTIONS==1);
    assert(seen.queue_reports==1 && !seen.report.accepted);
    for (bool maximum:{false,true}) {
        reset(); input.maximum=maximum; send(); seen.event.primary_trigger=false;
        assert(receive() && seen.debits==1 && seen.recovery==maximum && seen.delays==!maximum);
    }
    for (int kind:{11,12,14,15,5}) for (int prediction:{0,2}) {
        reset(5); input.ready=false;
        definition.barrels[0].prediction_type=prediction;
        definition.barrels[0].damage_reporting_type=kind;
        send(true);
        assert(seen.queued==1 && !seen.sent && seen.event.generated_from_host_live_fire);
        assert(receive() && seen.interrupts==1 && !seen.checks && !seen.debits && !seen.recovery);
        assert(seen.dispatches==1 && seen.forced==0);
        bool skip=(kind==11 || kind==12) && prediction==2;
        assert(seen.errors==!skip && seen.queue_reports==(kind!=5));
        if (kind!=5) assert(seen.report.accepted && seen.report.skip_error==skip);
    }
}

void hints() {
    for (int mode:{4,5}) for (bool lost:{false,true}) {
        reset(mode);
        definition.barrels[0].flags=1<<13;
        weapon.tracked_object_index=3; weapon.tracked_model_target_index=2;
        owner.unit.targeting.target_object_index=3;
        s_simulation_action_projectile_fire_result r[6]{};
        for (int i=0;i<6;++i) {
            r[i].projectile_id=i; r[i].impact_object_index=3; r[i].impact_valid=true;
            r[i].impact_position.x=2+i;
        }
        r[1].impact_node_index=1;
        r[2].conical_valid=true; r[2].conical_random_seed=125;
        r[3].impact_object_index=NONE;
        r[5].impact_valid=false;
        send(mode==5,r,6);
        assert(seen.event.projectile_count==4 && seen.event.impact_target_count==1);
        assert(seen.event.impact_targets[0].entity_index==(mode==4 ? 103 : 203));
        assert(seen.event.tracked_data_valid && seen.event.tracked_entity_index==(mode==4 ? 103 : 203));
        weapon.tracked_object_index=NONE; owner.unit.targeting.target_object_index=NONE;
        input.lost_target=lost;
        assert(receive() && seen.dispatches==1 && seen.count==(lost ? 1 : 2));
        assert(seen.report.predicted_count==seen.count && seen.report.projectile_count==4);
        assert(weapon.tracked_object_index==(lost ? NONE : 3));
        assert(owner.unit.targeting.target_object_index==3);
        if (!lost) assert(seen.hints[0].projectile_id==0 && seen.hints[0].impact_position.x==12);
        const auto &p=seen.hints[seen.count-1];
        assert(p.projectile_id==2 && p.conical_valid && p.conical_random_seed==125);
        assert(p.impact_valid==!lost && (lost || p.impact_position.x==14));
    }
    reset();
    s_simulation_action_projectile_fire_result many[6]{};
    for (int i=0;i<6;++i) {
        many[i].projectile_id=i%4; many[i].conical_valid=true; many[i].conical_random_seed=80+i;
    }
    send(false,many,6);
    assert(seen.event.projectile_count==6 && receive() && seen.count==4);
    for (int i=0;i<4;++i) assert(seen.hints[i].conical_random_seed==80+i);
}

void presentation() {
    for (int i=0;i<9;++i) {
        reset();
        s_simulation_projectile_impact_effect_event_data a{};
        s_simulation_projectile_object_impact_effect_event_data b{};
        a.position.x=b.position.x=2; a.material_index=b.material_index=7;
        long ref=13;
        switch(i) {
        case 1: a.definition_index=b.definition_index=NONE; break;
        case 2: a.definition_index=b.definition_index=1; break;
        case 3: a.scale=b.scale=-.1f; break;
        case 4: a.error=b.error=1.1f; break;
        case 5: a.material_index=b.material_index=9; break;
        case 6: b.node_index=1; break;
        case 7: ref=NONE; break;
        case 8: ref=19; break;
        }
        assert(surface_effect.apply_game_event(0,nullptr,sizeof(a),&a));
        assert(seen.effects==(i==0 || i>=6));
        if (seen.effects) assert(seen.object==NONE && seen.x==2);
        seen.effects=0;
        assert(object_effect.apply_game_event(1,&ref,sizeof(b),&b));
        assert(seen.effects==(i==0));
        if (seen.effects) assert(seen.object==3 && seen.x==12);
        assert(!seen.dispatches && !seen.sent && !seen.queued);
    }
}

int main() {
    routing(); admission(); hints(); presentation();
    std::puts("Fire routing, acceptance, host replay, target hints and impact effects passed");
}
