// One engagement per case. Each shooter has a fresh weapon. The target, shot
// counter, damage history and scores persist across the two chronological inputs.
#ifndef CHAIN_SCORE
#include <cassert>
#endif
#include <iomanip>
#include <iostream>
#include <limits>

#define TRIGGER_TO_SCORE
#if defined(CHAIN_FIRE)
#include "weapon_firing.cpp"
#elif defined(CHAIN_FLIGHT)
#include "projectile_flight.cpp"
#elif defined(CHAIN_DAMAGE)
#include "vitality.cpp"
#elif defined(CHAIN_SCORE)
#include "slayer_scoring.cpp"
#endif

namespace chain {
struct Scenario {
    const char *name;
    float first_range;
    int assist_points;
    // Expected outcomes are read only by assertions.
    float remaining_shield, final_body, fatal_amount;
    int assists;
    int wall_at=-1, released_at=-1;
    bool paired=false;
    float capacity=40, final_range=2;
};
constexpr Scenario cases[]={
    {"shield break",6,0, 0,0,1.2f,1},
    {"shield sliver",6.125f,0, 2.5f,0,4.175f,0},
    {"near break",6+1.f/1024,0, .01953125f,0,4.1998046875f,0},
    {"break with bonus",6,2, 0,0,1.2f,1},
    {"sliver with bonus",6.125f,2, 2.5f,0,4.175f,0},
    {"dual penalty",6,2, 2.5f,0,4.175f,0, -1,-1,true},
    // Identical first shot and shield remaining. Change only the finisher's range.
    {"sliver assist",3.125f,2, 2.5f,0,2.375f,1, -1,-1,false,100,2},
    {"sliver no assist",3.125f,2, 2.5f,0,2.475f,0, -1,-1,false,100,1.75f},
    {"first blocked",6,2, 40,20,0,0, 0},
    {"second blocked",6,2, 0,100,0,0, 1},
    {"first idle",6,2, 40,20,0,0, -1,0},
    {"second idle",6,2, 0,100,0,0, -1,1},
};

// Text fields only. Index and phase detect skipped or reordered rows, including
// a trigger that produces nothing. Each stage fills only its own observations.
struct Trace {
    int index, phase;
    int rounds, spawned, player, identifier, reporting, source_unit, tag, flags;
    float origin_x, forward_x, inherited_x, speed, power;
    int contacts, hits, owner_player, owner_team, hit_id, report, hit_flags;
    float impact_x, scale, shield_scale, multiplier;
    int landed, depleted, requests, killer, side, info, exception, updates;
    float amount, shield, body;
    int unit_flags, attacker_slot, object_slot, team_id, cause;
    float shield_damage, body_damage, live_shield_damage, live_body_damage;
    template<class F> void fields(F f) {
        f(index,phase,rounds,spawned,player,identifier,reporting,source_unit,tag,flags,
          origin_x,forward_x,inherited_x,speed,power);
        f(contacts,hits,owner_player,owner_team,hit_id,report,hit_flags,
          impact_x,scale,shield_scale,multiplier);
        f(landed,depleted,requests,killer,side,info,exception,updates,amount,shield,body,
          unit_flags,attacker_slot,object_slot,team_id,cause,shield_damage,body_damage,live_shield_damage,live_body_damage);
    }
};

#if defined(CHAIN_FIRE)
void run(const Scenario &test, Trace &r) {
    reset();
    if (!r.phase) {
        identifiers.next_shot_identifier=701;
        for (auto &s:shooters) s=player_datum{};
    }
    simulation.options={5,2};
    bd.prediction_type=1; // immediate local creation on the authority
    projectile_def.initial_velocity=300;
    projectile_def.targeting_flags=(1<<5)|(1<<4);
    projectile_def.reporting_type=r.phase ? 14 : 11;
    world.unit.unit.player_index=2-r.phase;
    world.paired=test.paired && !r.phase;
    bd.dual_damage_scale=.9375f;
    ticks.time=3000+r.phase;
    step(test.released_at==r.phase ? 0 : down);
    r.rounds=30-mag.rounds_loaded;
    r.spawned=launch.spawned;
    r.identifier=NONE;
    assert(r.rounds==(test.released_at!=r.phase) && r.spawned==r.rounds);
    assert(launch.updates==r.spawned && !launch.events);
    if (!r.spawned) return;
    auto &placement=launch.placements[0];
    const auto &projectile=launch.initial[0];
    assert(placement.owner==owner && placement.source.index==owner && placement.definition==20);
    assert(placement.position.y==0 && placement.position.z==0 && placement.forward.i==1);
    assert(placement.forward.j==0 && placement.forward.k==0 && placement.up.k==1);
    assert(placement.linear_velocity.j==0 && placement.linear_velocity.k==0 && !launch.has_seed[0]);
    r.source_unit=placement.source.index;
    r.player=world.unit.unit.player_index;
    r.tag=placement.definition;
    r.origin_x=placement.position.x;
    r.forward_x=placement.forward.i;
    r.inherited_x=placement.linear_velocity.i;
    r.speed=projectile_def.initial_velocity;
    r.power=projectile.damage_scale;
    assert(r.power==(world.paired ? .9375f : 1.f));
    r.identifier=projectile.shot_id;
    r.reporting=projectile_def.reporting_type;
    r.flags=projectile_def.targeting_flags;
    const auto &entry=shooters[r.player].shots[0];
    assert(entry.identifier==r.identifier && entry.flags==r.reporting*4 && entry.time==ticks.time);
    assert(r.identifier==701+(r.phase && test.released_at!=0));
}
#elif defined(CHAIN_FLIGHT)
void run(const Scenario &test, Trace &r) {
    if (!r.spawned) return;
    reset();
    game.options.game_simulation=5;
    clock_data.time=3001+r.phase;
    scene.objects[shooter].unit.player_index=r.player;
    scene.objects[shooter].unit.team=1;
    assert(r.tag==20 && r.source_unit==shooter && r.origin_x==0 && r.inherited_x==0);
    def.guided1=r.speed;
    def.targeting_flags=r.flags;
    def.reporting_type=def.damage_reporting_flags=r.reporting;
    def.maximum_damage_distance_default=8;
    p.position={r.origin_x,0,0};
    p.forward={r.forward_x,0,0};
    p.linear_velocity={r.inherited_x,0,0};
    p.damage_owner={r.source_unit,r.player,1};
    object_placement_data placement{r.source_unit,r.player,p.position};
    assert(projectile_new(round_id,&placement,nullptr));
    assert(p.parent_unit_index==shooter && p.shot_id==NONE && p.linear_velocity.i==r.speed);
    p.shot_id=short(r.identifier);
    p.damage_scale=r.power;
    float range=r.phase ? test.final_range : test.first_range;
    patch(range,target);
    if (test.wall_at==r.phase) patch(1,NONE);
    bool distributed=false;
    unsigned short seed=0;
    projectile_initial_update(round_id,false,0,&distributed,&seed);
    r.contacts=scene.contact_count;
    r.hits=scene.hits;
    assert(!distributed && r.contacts==1 && r.hits==(test.wall_at!=r.phase));
    if (!r.hits) return;
    const auto &hit=scene.direct[0];
    const auto &d=hit.data;
    assert(hit.target==target && hit.node==2 && hit.region==3 && hit.material==4);
    assert(d.definition_index==30 && d.damage_owner.object_index==shooter);
    assert(d.direction.i==1 && hit.normal.i==-1 && d.distance==0);
    r.owner_player=d.damage_owner.player_index;
    r.owner_team=d.damage_owner.team;
    r.hit_id=d.shot_id;
    r.report=d.reporting_info;
    r.hit_flags=d.flags;
    r.impact_x=d.position.x;
    r.scale=d.scale[0];
    r.shield_scale=d.scale[1];
    r.multiplier=d.scale[2];
    assert(r.hit_id==r.identifier && r.owner_player==r.player && r.owner_team==1);
    assert(r.report==r.reporting*4 && r.hit_flags==8 && near_value(r.impact_x,range));
    assert(near_value(r.scale,r.power*(1-range/8)) && r.shield_scale==1 && r.multiplier==1);
}
#elif defined(CHAIN_DAMAGE)
void run(const Scenario &test, Trace &r) {
    if (!r.phase) {
        reset();
        info.maximum_shield_vitality=test.capacity;
        object_initialize_vitality(0,nullptr,nullptr);
        assert(victim.maximum_shield_vitality==test.capacity);
        players[2]=players[1];
        effect.damage.damage_upper_bound={160,160};
    }
    time_data.time=3001+r.phase;
    seen={};
    if (r.hits) {
        // One active attacker object slot, two distinct player identities.
        players[3-r.owner_player].unit_index=NONE;
        players[r.owner_player].unit_index=1;
        attacker.unit.player_index=r.owner_player;
        damage_data_new(&shot,0);
        shot.owner_data.set(1,r.owner_player,r.owner_team);
        shot.shot_id=short(r.hit_id);
        shot.flags=r.hit_flags;
        shot.scale[0]=r.scale;
        shot.scale[1]=r.shield_scale;
        shot.scale[2]=r.multiplier;
        shot.position=shot.origin={r.impact_x,0,0};
        shot.direction={{1,0,0}};
        shot.reporting_info=static_cast<unsigned char>(r.report);
        real_vector3d plane{{-1,0,0}};
        object_cause_damage(&shot,0,NONE,NONE,0,&plane);
        assert(seen.shot_owner==r.owner_player && seen.shot_victim==0);
        assert(seen.shot_identifier==r.hit_id && shot.shot_id==NONE);
    }
    r.landed=seen.shots;
    r.shield=victim.maximum_shield_vitality*victim.shield_vitality;
    r.body=100*victim.body_vitality;
    r.depleted=dead();
    r.requests=seen.stat_requests;
    r.updates=seen.unit_requests;
    assert(r.landed==r.hits && r.updates==r.hits && r.requests==r.depleted);
    if (r.requests) {
        assert(!seen.units_before_stat);
        r.killer=seen.stat_player;
        r.side=seen.stat_team;
        r.info=seen.stat_info;
        r.amount=seen.stat_damage;
        r.exception=seen.stat_flag;
    }
    assert(near(r.shield,r.phase ? 0.f : test.remaining_shield));
    assert(near(r.body,r.phase ? test.final_body : 100.f));
    assert(r.depleted==(r.phase && test.fatal_amount>0));
    if (!r.updates) return;
    assert(seen.unit_target==0);
    const auto &a=seen.unit_request;
    r.unit_flags=a.flags;
    r.attacker_slot=a.owner_player_index;
    r.object_slot=a.damage_owner_object_index;
    r.team_id=a.owner_team;
    r.cause=a.reporting_info;
    r.shield_damage=a.shield_damage;
    r.body_damage=a.body_damage;
    r.live_shield_damage=victim.shield_damage;
    r.live_body_damage=victim.body_damage;
    assert(a.damage_definition_index==0 && !a.ping_type && !a.response_metadata);
    assert((r.unit_flags&1)==r.depleted && r.attacker_slot==r.player && r.object_slot==1);
    assert(r.team_id==r.owner_team && r.cause==r.report);
    if (r.requests) {
        assert(r.killer==r.attacker_slot && r.info==r.cause && r.side==r.team_id);
        assert(near(r.amount,r.shield_damage+r.body_damage) && near(r.amount,test.fatal_amount));
        assert(near(r.shield_damage,test.remaining_shield>0 ? 160*r.scale/test.capacity : 0.f));
    }
}
#elif defined(CHAIN_SCORE)
void apply_unit(const Trace &r) {
    // Map the current attacker object back to the persistent unit for its player.
    assert(r.object_slot==1 && r.attacker_slot==r.player);
    s_damage_aftermath_result_data a{};
    a.owner_player_index=handle(r.attacker_slot);
    a.damage_owner_object_index=roster[r.attacker_slot].unit_index;
    a.owner_team=static_cast<signed char>(r.team_id);
    a.reporting_info=static_cast<unsigned char>(r.cause);
    a.direction={1,0,0};
    a.flags=r.unit_flags;
    a.shield_damage=r.shield_damage;
    a.body_damage=r.body_damage;
    auto &victim=units[0];
    victim.object.shield_damage=r.live_shield_damage;
    victim.object.body_damage=r.live_body_damage;
    calls={};
    aftermath::unit_damage_aftermath_apply(0,&a);
    assert(calls.notices==1 && calls.fades==1 && calls.deaths==r.depleted);
    assert(calls.attacker==a.owner_player_index && calls.object==a.damage_owner_object_index);
    auto &u=victim.unit;
    int i=0;
    while (i<4 && u.damage_records[i].player_index!=a.owner_player_index) ++i;
    assert(i<4 && u.damage_records[i].object_index==a.damage_owner_object_index);
    assert(u.damage_records[i].damage==a.shield_damage+a.body_damage && u.damage_record_flags[i]==r.cause);
}
void run(const Scenario &test, Trace &r) {
    if (!r.index && !r.phase)
        std::cout<<"case\tinput\tmax_shield\tammo_spent\tshot_id\tlaunch_scale\timpact_scale\tcontacts\tlanded\tshield\tbody\tshield_damage\tbody_damage"
                   "\tdeath_request\tfatal_amount\tkills\tassists\tdeaths\tfinisher_points\thelper_points\tblue_points\n";
    if (!r.phase) {
        board_start(true,3);
        units[0].unit.actor_index=NONE;
        aftermath::clock_state.ticks_per_second=hz;
        assert(!slayer.m_assist_points);
        if (test.assist_points) slayer.m_assist_points=test.assist_points;
    }
    tick=3001+r.phase;
    if (r.requests) {
        assert(r.requests==1 && r.phase && r.killer==1 && !r.exception);
        tracker.record_kill(0,handle(r.killer),e_game_team(r.side),r.info,r.amount,r.exception!=0);
        assert(seen.notifications==1 && seen.killer==handle(r.killer) && seen.info==r.info);
    }
    if (r.updates) apply_unit(r);
    auto d=rows_for();
    int kills=tracker.get_player_stat(1,_statborg_entry_kills);
    int assists=tracker.get_player_stat(2,_statborg_entry_assists);
    int deaths=tracker.get_player_stat(0,_statborg_entry_deaths);
    int finisher=row(d,1).score, helper=row(d,2).score;
    int blue_score=total(blue);
    assert(units[1].unit.killing_spree_count==kills);
    assert(kills==r.requests && deaths==kills && row(d,0).score==0 && total(red)==0);
    assert(assists==(r.phase ? test.assists : 0));
    assert(finisher==kills && helper==assists*test.assist_points && blue_score==finisher+helper);
    assert(tracker.get_team_stat(blue,_statborg_entry_assists)==assists);
    assert(tracker.get_team_stat(blue,_statborg_entry_kills)==kills);
    assert(tracker.get_team_stat(red,_statborg_entry_deaths)==deaths);
    bool found=false;
    for (int i=0;i<d.count;++i) {
        if (d.rows[i].type==1 && d.rows[i].team_index==blue) {
            assert(d.rows[i].score==blue_score);
            found=true;
        }
    }
    assert(found);
    std::cout<<test.name<<'\t'<<r.phase+1<<'\t'<<test.capacity<<'\t'<<r.rounds<<'\t'<<r.identifier
             <<'\t'<<r.power<<'\t'<<r.scale<<'\t'<<r.contacts
             <<'\t'<<r.landed<<'\t'<<r.shield<<'\t'<<r.body<<'\t'<<r.shield_damage<<'\t'<<r.body_damage
             <<'\t'<<r.requests<<'\t'<<r.amount<<'\t'<<kills<<'\t'<<assists<<'\t'<<deaths
             <<'\t'<<finisher<<'\t'<<helper<<'\t'<<blue_score<<'\n';
}
#endif
} // namespace chain

int main() {
    std::cout<<std::setprecision(std::numeric_limits<float>::max_digits10);
    int index=0;
    for (auto &test:chain::cases) {
        for (int phase=0;phase<2;++phase) {
            chain::Trace r{};
#ifdef CHAIN_FIRE
            r.index=index;
            r.phase=phase;
#else
            r.fields([](auto &...v){ (std::cin >> ... >> v); });
            assert(std::cin && r.index==index && r.phase==phase);
#endif
            chain::run(test,r);
#ifndef CHAIN_SCORE
            r.fields([](auto ...v){ ((std::cout<<v<<' '),...); });
            std::cout<<'\n';
#endif
        }
        ++index;
    }
#ifndef CHAIN_FIRE
    std::cin>>std::ws;
    assert(std::cin.eof());
#endif
}
