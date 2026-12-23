#include "projectile_world.h"
#include "projectile_blast.h"
// The original detonation signature reserves two unused inputs.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

void reset(int rate=30) {
    scene=Scene{};
    blast::state={};
    game.options={1,2,1};
    clock_data={100,rate};
    for (int i=0;i<12;++i) {
        auto &o=scene.objects[i];
        scene.headers[i]={&o,0};
        o.parent=o.parent_node_index=o.first_child_object_index=o.next_object_index=NONE;
        o.ignore_object_index=o.target_object_index=o.targeting_data.object_index=NONE;
        o.gamestate_index=100+i;
        o.definition_index=11;
        o.unit.player_index=o.havok_component_index=o.component_index=NONE;
        o.node_matrices_offset=offsetof(object_datum,nodes);
        for (auto &node : o.nodes) node=*global_identity4x3;
        o.forward={1,0,0};
        o.up={0,0,1};
    }
    for (auto &m : scene.materials) m.parent_material_type={NONE};
    scene.object_def.model.index=NONE;
    scene.multiplier=1;
    for (int i=0;i<8;++i) scene.responses[i].material={i};
    def.responses={8,scene.responses};
    def.targeting_flags=1<<5;
    def.guided1=300;
    def.maximum_damage_distance_default=100;
    def.maximum_damage_distance_flagged=50;
    def.collision_damage={30};
    def.impact_damage=def.attached_impact_damage=def.super_impact_damage={NONE};
    def.detonation_damage=def.attached_detonation_damage=def.super_detonation_damage={NONE};
    def.impact_effect=def.object_impact_effect=def.detonation_started=def.flyby_sound={NONE};
    def.detonation_sound=def.detonation_effect_airborne=def.detonation_effect_ground=def.super_detonation={NONE};
    p.definition_index=10;
    p.object_type=scene.headers[round_id].object_type=3;
    mapping={};
    p.damage_owner={shooter,7,1};
    p.location={9};
    p.collision_object=NONE;
    scene.last_effect=NONE;
    g_projectile_last_damaged_parent=NONE;
}

void spawn(long player=7) {
    object_placement_data placement{shooter,player,p.position};
    assert(projectile_new(round_id,&placement,nullptr));
    assert(p.shot_id==NONE);
    p.shot_id=101; // assigned by the weapon after object_new
}
void advance() {
    ++clock_data.time;
    assert(projectile_update(round_id));
}
void launch() {
    spawn();
    bool distributed=true;
    unsigned short seed=0;
    projectile_initial_update(round_id,false,0,&distributed,&seed);
    assert(!distributed);
}
Patch &patch(float x,long object,long material=0,float y=0,float z=0,float radius=.01f) {
    assert(scene.count<16);
    auto &s=scene.patches[scene.count++];
    s={x,y,z,radius,object,material};
    return s;
}
bool near_value(float a,float b) { return std::fabs(a-b)<.0001f; }

void check_basic() {
    reset();
    launch();
    assert(near_value(p.position.x,10) && scene.rays==1 && !scene.hits);
    reset();
    patch(4,target);
    launch();
    assert(scene.hits==1 && scene.direct[0].target==target && scene.deletes==1);
    auto &r=scene.direct[0];
    assert(r.data.definition_index==30 && r.data.damage_owner.player_index==7 && r.data.shot_id==101);
    assert(r.node==2 && r.region==3 && r.material==4 && r.normal.i==-1);
    assert(r.data.flags==8 && r.data.direction.i==1 && near_value(r.data.position.x,4));
    assert(p.flags.test(_projectile_collided_bit) && p.flags.test(_projectile_detonated_bit));
}

void check_flight() {
    for (int hz : {30,60}) {
        reset(hz);
        def.targeting_flags=0;
        launch();
        assert(p.age==0 && p.position.x==0 && !scene.rays);
        for (int i=1; i<=hz; ++i) {
            advance();
            assert(near_value(p.time,300.f*i/hz) && near_value(p.position.x,p.time));
        }
        assert(p.age==hz && !scene.hits && !scene.areas && !scene.deletes);
        reset(hz);
        def.air_gravity_scale=1;
        def.water_gravity_scale=.5f;
        launch();
        for (int i=1;i<hz;++i) advance();
        assert(near_value(p.position.z,-5) && near_value(p.linear_velocity.k,-10));
        assert(p.time>p.position.x);
        reset(hz);
        scene.water=true;
        def.water_gravity_scale=.5f;
        launch();
        assert(p.maximum_damage_distance==50 && near_value(p.linear_velocity.k,-5.f/hz));
        reset(hz);
        def.guided2=600;
        def.scale=.01f;
        launch();
        assert(near_value(p.distance,300.f/hz));
        advance();
        assert(near_value(p.linear_velocity.i,300+900.f/hz));
        assert(near_value(p.position.x,(600+450.f/hz)/hz));
        reset(hz);
        def.targeting_flags|=1;
        p.angular_velocity={0,0,1};
        def.air_gravity_scale=1;
        launch();
        assert(p.flags.test(_projectile_rotating_bit) && p.forward.k<0);
        assert(near_value(dot_product3d(&p.forward,&p.up),0));
        reset(hz);
        scene.multiplier=.5f;
        p.linear_velocity={5,2,0};
        scene.objects[shooter].parent=other;
        spawn(NONE);
        assert(p.parent_unit_index==other && p.linear_velocity.i==155 && p.linear_velocity.j==2);
    }
    reset();
    def.guided2=300;
    def.angular_velocity_minimum=def.angular_velocity_maximum=1;
    def.minimum_angular_velocity=1;
    scene.objects[target].position={10,10,0};
    spawn();
    p.target_object_index=p.targeting_data.object_index=target;
    advance();
    assert(p.position.y>0 && p.linear_velocity.j>0);
    reset();
    // Use the actual float tick product for equality (300.f / 30 differs from 300.f * (1.f/30)).
    def.lifetime=def.guided1*game_tick_length();
    def.detonation_damage={31};
    launch();
    assert(near_value(p.position.x,10) && !scene.deletes);
    advance();
    assert(near_value(p.position.x,10) && scene.deletes==1 && scene.areas==1);
    reset();
    def.maximum_travel_distance=3;
    def.detonation_damage={31};
    patch(4,target);
    launch();
    assert(near_value(p.position.x,3) && scene.hits==0 && scene.areas==1);
    reset();
    def.lifetime=3;
    def.maximum_travel_distance=7;
    launch();
    assert(near_value(p.position.x,7)); // second limit replaces the first scale
    reset();
    p.physics_flags=1<<9;
    launch();
    assert(!scene.rays && p.age==1 && p.flags.test(_projectile_use_physics_bit));
}

void check_obstruction() {
    reset();
    patch(7,target);
    patch(2,NONE).breakable=true;
    patch(1,shooter);
    launch();
    assert(scene.hits==0 && scene.surfaces==1 && near_value(p.position.x,2));
    assert(scene.surface[0].data.shot_id==101 && scene.surface[0].data.definition_index==30);
    reset();
    def.collision_radius=1;
    patch(7,target,0,1);
    patch(2,other,0,-1);
    launch();
    assert(scene.rays==2 && scene.offset_rays==1 && scene.last_self==NONE);
    assert(scene.direct[0].target==target && near_value(p.position.y,1));
    reset();
    def.collision_radius=1;
    def.targeting_flags|=1<<11;
    patch(7,target,0,1);
    patch(2,other,0,-1);
    launch();
    assert(scene.rays==5 && scene.offset_rays==4 && scene.last_self==round_id);
    assert(scene.direct[0].target==other && near_value(p.position.y,0) && near_value(p.position.x,2));
    for (bool wide : {false,true})
    for (bool player : {false,true})
    for (int wall=1;wall<=9;++wall)
    for (int side=1;side<=9;++side) {
        reset();
        def.collision_radius=1;
        if (wide) def.targeting_flags|=1<<11;
        if (!player) p.damage_owner.player_index=NONE;
        patch(float(wall),NONE);
        patch(float(side),target,0,1);
        launch();
        bool selected=wide && side<wall;
        assert(scene.hits==selected);
        assert(near_value(p.position.x,float(selected ? side : wall)));
        assert(scene.rays==(wide ? 5 : 1));
    }
    for (bool player : {false,true})
    for (float radius : {0.f,.00009f,.0001f,.25f}) {
        reset();
        def.collision_radius=radius;
        if (!player) p.damage_owner.player_index=NONE;
        launch();
        assert(scene.rays==(player && radius>=.0001f ? 3 : 1));
        assert(!scene.hits && !scene.deletes);
    }
    reset();
    def.collision_radius=1;
    patch(4,other,0,-1);
    launch();
    assert(scene.hits==1 && scene.rays==3 && scene.direct[0].target==other);
    reset();
    def.targeting_flags|=1<<11;
    def.collision_radius=1;
    launch();
    assert(!scene.hits && scene.rays==5 && near_value(p.position.x,10));
    real_point3d vertical{0,0,10},from[4],to[4];
    projectile_collision_build_fat_test_points(&origin,&vertical,1,4,from,to);
    assert(from[0].y==1 && from[1].y==-1 && from[2].x==1 && from[3].x==-1);
}

void check_penetration() {
    reset();
    response.response=2;
    response.initial_friction=.5f;
    patch(2,target);
    patch(3,target);
    patch(5,other,1);
    launch();
    assert(scene.hits==2 && scene.direct[0].target==target && scene.direct[1].target==other);
    assert(scene.last_ignored==target && scene.rays==2 && near_value(p.position.x,5));
    reset();
    response.response=2;
    response.initial_friction=.5f;
    patch(2,target);
    patch(7,other,1);
    launch();
    assert(scene.hits==1 && near_value(p.position.x,6) && p.linear_velocity.i==150);
    advance();
    assert(scene.hits==2 && scene.direct[1].target==other);
    reset();
    response.response=2;
    patch(1,target);
    patch(2,NONE);
    launch();
    assert(scene.hits==1 && scene.deletes==1 && scene.last_effect==_effect_type_impact);
    assert(near_value(p.position.x,2));
    reset();
    response.response=2;
    scene.objects[5].parent=target;
    scene.objects[6].parent=target;
    patch(1,5);
    patch(2,6);
    patch(3,other);
    patch(4,5);
    launch();
    assert(scene.contact_count==4 && scene.hits==3);
    assert(scene.direct[0].target==5 && scene.direct[1].target==other && scene.direct[2].target==5);
    patch(11,6);
    advance();
    assert(scene.hits==4 && scene.direct[3].target==6);
    reset();
    response.response=2;
    def.targeting_flags|=1<<4;
    def.maximum_damage_distance_default=8;
    patch(2,target);
    patch(6,other);
    patch(9,5);
    launch();
    assert(scene.hits==3);
    assert(near_value(scene.direct[0].data.scale[0],.75f));
    assert(near_value(scene.direct[1].data.scale[0],.25f));
    assert(scene.direct[2].data.scale[0]==0);
    reset();
    response.response=2;
    for (int i=0;i<12;++i) patch(.5f*(i+1),i%2 ? other : target);
    launch();
    assert(scene.rays==10 && scene.hits==10 && scene.deletes==1);
    assert(near_value(p.position.x,5));
}

void check_responses();
void check_timers();
void check_combine();
void check_distribution();

void setup_blast(float cover, float core, float distance=4) {
    reset();
    scene.resolve_blast=true;
    def.detonation_damage={31};
    patch(2,NONE);
    if (cover>=0) patch(4,NONE,0,0,0,cover);
    auto &s=blast::state;
    s.candidates[s.count++]=target;
    s.effect.radius={2,6};
    s.effect.damage.aoe_core_radius=core;
    auto &victim=scene.objects[target];
    victim.position={2+distance,0,0};
    victim.unit.player_index=5;
}

void check_blast() {
    for (float core : {0.f,.0001f,1.f})
    for (float cover : {-1.f,.2f,.5f,1.f}) {
        setup_blast(cover,core);
        launch();
        assert(scene.areas==1 && scene.area[0].target==NONE && scene.area[0].data.definition_index==31);
        bool blocked=cover>=0 && (core<=.0001f || cover>=.5f);
        assert(scene.hits==!blocked);
        assert(blast::state.lines==(core==1 && blocked ? 4 : 1));
        if (!blocked) {
            auto &r=scene.direct[0];
            assert(r.target==target && r.node==NONE && r.material==NONE);
            assert(r.data.flags==0x10001 && r.data.shot_id==101);
            assert(near_value(r.data.distance,4) && near_value(r.data.scale[0],.5f));
            assert(near_value(r.data.position.x,2) && r.data.direction.i==1);
        }
    }
    for (int d=1;d<=8;++d)
    for (int radius=0;radius<=1;++radius) {
        setup_blast(-1,0,float(d));
        scene.objects[target].bounding_radius=float(radius);
        launch();
        int distance=d-radius;
        assert(scene.hits==(distance<6));
        if (scene.hits) {
            auto &r=scene.direct[0].data;
            float weight=distance<=2 ? 1.f : (6-distance)*.25f;
            assert(near_value(r.distance,float(distance)) && near_value(r.amount,weight));
        }
    }
    setup_blast(-1,0);
    scene.objects[other].position={3,0,0};
    blast::state.candidates[blast::state.count++]=other;
    launch();
    assert(scene.hits==2 && scene.direct[0].target==other && scene.direct[1].target==target);
    assert(scene.direct[0].data.amount==1 && scene.direct[1].data.amount==.5f);
    auto data=scene.area[0].data;
    assert(blast::area_of_effect_cause_damage(&data,NONE,NONE)==target); // player preference
    scene.hits=0;
    data.damage_identifier=17;
    assert(blast::area_of_effect_cause_damage(&data,NONE,other)==target);
    assert(scene.hits==1 && scene.objects[target].damage_identifier==17);
    assert(blast::area_of_effect_cause_damage(&data,NONE,other)==NONE && scene.hits==1);
    setup_blast(-1,0);
    scene.objects[target].first_child_object_index=other;
    scene.objects[other].position={5,0,0};
    scene.objects[other].physics_flags=1<<4;
    launch();
    assert(scene.hits==2 && scene.direct[1].target==other && scene.direct[1].data.amount==.75f);
    setup_blast(-1,0);
    blast::state.effect.effect_flags=1;
    spawn();
    p.damage_scale=.25f;
    advance();
    assert(scene.hits==1 && scene.direct[0].data.weight==.5f && scene.direct[0].data.amount==.25f);
    setup_blast(-1,0);
    blast::state.effect.damage.flags=8;
    scene.objects[target].unit.team=p.damage_owner.team;
    launch();
    assert(!scene.hits);
    setup_blast(-1,0);
    blast::state.effect.effect_flags=2;
    scene.objects[target].unit.player_index=NONE;
    launch();
    assert(!scene.hits);
    setup_blast(-1,0);
    def.targeting_flags|=1<<17;
    scene.count=0;
    patch(2,target);
    launch();
    assert(scene.hits==3 && scene.areas==2);
    assert(scene.direct[0].data.definition_index==30);
    assert(scene.direct[1].data.distance==0 && scene.direct[1].data.amount==1);
    assert(scene.direct[2].data.distance==0 && scene.direct[2].data.amount==1);
}

#ifdef EXPORT_CONTACTS
// One row per distinct request, including explicit zero-request cases.
// Cases 11 onward use the actual area dispatcher. The receiver checks all IDs.
void export_contacts() {
    for (int id=0;id<15;++id) {
        reset();
        def.targeting_flags|=1<<4;
        def.maximum_damage_distance_default=8;
        float distance[]={6,4,2,2,9,9,2,2,2,2,2};
        if (id<11) patch(distance[id],target);
        else setup_blast(id==11 ? -1.f : id==14 ? 1.f : .2f,id>=13 ? 1.f : 0.f);
        if (id==6) patch(1,NONE);
        if (id==7) game.options.game_simulation=4;
        if (id==8) p.damage_owner.team=0;
        scene.objects[shooter].unit.team=p.damage_owner.team;
        conical_distribution pair{1,2,0,1};
        if (id==10) def.conical_distribution={1,&pair};
        spawn();
        bool distributed=false;
        unsigned short seed=0;
        projectile_initial_update(round_id,false,0,&distributed,&seed);
        assert(scene.areas==(id>=11) && distributed==(id==10));
        std::printf("%d %ld %ld\n",id,scene.contact_count,scene.hits);
        for (int i=0;i<scene.hits;++i) {
            auto &r=scene.direct[i];
            auto &d=r.data;
            std::printf("%ld %ld %ld %ld %ld %ld %ld %ld %ld %ld %.9g %.9g %.9g %.9g %u %.9g %.9g %.9g\n",
                        r.target,r.node,r.region,r.material,d.definition_index,d.flags,d.shot_id,
                        d.damage_owner.object_index,d.damage_owner.player_index,d.damage_owner.team,d.scale[0],
                        d.position.x,d.direction.i,r.normal.i,unsigned(d.reporting_info),
                        d.distance,d.scale[1],d.scale[2]);
        }
    }
}
#endif

#ifndef TRIGGER_TO_SCORE
int main() {
    check_basic();
    check_flight();
    check_obstruction();
    check_penetration();
    check_responses();
    check_timers();
    check_combine();
    check_distribution();
    check_blast();
#ifdef EXPORT_CONTACTS
    export_contacts();
#else
    std::puts("Flight, obstruction, penetration, response, timer and detonation checks passed");
#endif
}
#endif

void check_responses() {
    // Object damage precedes material response. A fizzle still has a direct hit.
    for (int type=0;type<=6;++type) {
        reset();
        response.response=type;
        def.detonation_damage={31};
        patch(4,target);
        launch();
        assert(scene.hits==1 && scene.direct[0].data.scale[0]==1);
        assert(scene.areas==(type==0));
        assert(scene.deletes==(type==0 || type==1 || type==6));
        assert(scene.attaches==(type==3));
        if (type==3) assert(p.parent==target && p.flags.test(_projectile_perception_attached_bit));
        if (type==4 || type==5) {
            assert(near_value(p.position.x,-2) && p.linear_velocity.i==-300);
            assert(p.damage_scale==(type==5 ? 0 : 1));
            assert(p.collision_count==1 && p.parent_unit_index==NONE);
        }
    }
    reset();
    p.linear_velocity={0,30,0};
    response.response=4;
    response.perpendicular_friction=.25f;
    response.parallel_friction=.5f;
    patch(4,NONE,0,0,0,3);
    launch();
    assert(near_value(p.linear_velocity.i,-225) && near_value(p.linear_velocity.j,15));
    reset();
    response.response=5;
    patch(2,NONE);
    patch(-3,target,1);
    launch();
    assert(scene.hits==1 && scene.direct[0].data.scale[0]==0);
    reset();
    def.responses.count=1;
    scene.materials[3].parent_material_type={2};
    scene.materials[2].parent_material_type={0};
    response.response=2;
    patch(5,target,3);
    launch();
    assert(scene.last_effect==_effect_type_overpenetrate && !scene.deletes);
    assert(projectile_definition_find_material_response(&def,{7})==&default_projectile_material_response);
    reset();
    game.options.game_simulation=4; // predicted contact queries shield material without applying damage
    scene.object_def.model={12};
    scene.model.damage_info={1,&scene.shield};
    scene.shield.shield_material_type={2};
    scene.objects[target].shield_vitality=1;
    scene.responses[2].response=1;
    patch(4,target);
    launch();
    assert(!scene.hits && scene.last_effect==_effect_type_fizzle && p.impact_material.m_index==2);
    for (int mask=0;mask<8;++mask)
    for (int type : {0,1,2})
    for (int difficulty : {1,2})
    for (float speed : {99.f,100.f,150.f,200.f,201.f})
    for (float roll : {.49f,.5f}) {
        reset();
        game.options.game_mode=1;
        game.options.campaign_difficulty=difficulty;
        scene.headers[target].object_type=type;
        scene.objects[target].unit.player_index=5;
        response.potential_flags=mask;
        response.potential_response=2;
        response.velocity={100,200};
        response.chance=.5f;
        def.guided1=speed;
        scene.roll=roll;
        patch(1,target);
        launch();
        bool unit=type<=1;
        bool blocked=((mask&1) && !unit) || ((mask&2) && unit) || ((mask&4) && difficulty==1 && unit);
        bool pass=!blocked && speed>=100 && speed<=200 && roll<.5f;
        assert(scene.hits==1 && scene.deletes==!pass);
        assert(scene.last_effect==(pass ? _effect_type_overpenetrate : _effect_type_impact));
    }
    reset();
    def.targeting_flags|=1<<19;
    patch(4,target);
    launch();
    assert(scene.last_effect==_effect_type_overpenetrate && !scene.deletes);
    reset();
    def.targeting_flags|=1<<17;
    def.detonation_damage={31};
    patch(4,target);
    spawn();
    p.damage_scale=.5f;
    advance();
    assert(scene.hits==1 && scene.areas==2);
    assert(scene.area[0].data.scale[0]==1 && scene.area[1].data.scale[0]==.5f);
    assert(scene.area[0].data.shot_id==101 && scene.area[1].data.shot_id==101);
    assert(scene.area[0].data.ultimate_parent_index==target && scene.area[1].target==target);
    projectile_detonate(round_id,target,false,0);
    assert(scene.areas==2 && scene.widgets==1);
    for (int mode : {1,4,5})
    for (bool local : {false,true})
    for (bool suppressed : {false,true}) {
        reset();
        game.options.game_simulation=mode;
        if (local) p.gamestate_index=NONE;
        if (suppressed) p.flags_d6=2;
        def.detonation_damage={31};
        def.detonation_effect_airborne={32};
        patch(3,target);
        launch();
        bool predict=mode==4;
        assert(scene.hits==(!predict && !suppressed) && scene.areas==scene.hits);
        assert(scene.hides==(predict && !local) && scene.deletes==!scene.hides);
        assert(scene.events==!predict);
        assert(p.flags.test(_projectile_collision_recorded_bit)==(mode!=1));
        if (mode!=1) assert(p.collision_object==target && p.collision_node==2 && near_value(p.collision_position.x,3));
    }
    reset();
    game.options.game_simulation=5;
    scene.objects[5].parent=target;
    scene.objects[5].parent_node_index=8;
    scene.objects[5].gamestate_index=NONE;
    response.response=2;
    patch(2,5);
    patch(5,other,1);
    launch();
    assert(p.collision_object==target && p.collision_node==8 && scene.hits==2);
    reset();
    scene.predicted=true;
    response.response=3;
    patch(4,target);
    launch();
    assert(!scene.attaches && scene.last_effect==_effect_type_bounce);
}

void check_timers() {
    for (int start : {0,1,2,3}) {
        reset();
        def.timer_start=start;
        def.lifetime_minimum=def.detonation_timer=2.f/30;
        def.detonation_damage={31};
        launch();
        assert(p.scale_a==(start==0 ? .5f : 0.f));
        if (start) p.flags.set(start==1 ? _projectile_grounded_bit :
                               start==2 ? _projectile_stopped_bit : _projectile_collided_bit,true);
        advance();
        if (start) {
            assert(p.scale_a==.5f && !scene.deletes);
            advance();
        }
        assert(scene.areas==1 && scene.deletes==1 && scene.area[0].target==NONE);
    }
    reset();
    response.response=4;
    response.perpendicular_friction=1;
    def.detonation_timer=def.lifetime_minimum=.5f;
    def.timer_start=2;
    patch(4,NONE).normal={0,0,1};
    def.guided1=.2f;
    scene.patches[0].x=.002f;
    launch();
    assert(p.flags.test(_projectile_stopped_bit) && p.flags.test(_projectile_grounded_bit));
    assert(!p.flags.test(_projectile_timer_started_bit) && !scene.deletes);
    advance();
    assert(p.flags.test(_projectile_timer_started_bit) && p.scale_a>0);
    reset();
    response.response=2;
    response.initial_friction=.9f;
    def.minimum_velocity=40;
    def.timer_duration=1;
    patch(2,target);
    launch();
    assert(scene.deletes==1 && scene.hits==1);
    reset();
    def.timer_duration=.1f;
    def.detonation_damage={31};
    patch(2,target);
    launch();
    assert(p.action==1 && !scene.areas && !scene.deletes);
    advance();
    assert(!scene.areas);
    advance();
    assert(scene.areas==1 && scene.deletes==1);
    reset();
    def.maximum_travel_distance=2;
    def.detonation_proximity=.5f;
    def.detonation_effect_airborne={35};
    launch();
    assert(scene.rays==2 && scene.events==1 && (scene.last_flags&16) && scene.deletes==1);
    for (bool attached : {false,true}) {
        reset();
        response.response=3;
        def.impact_damage={32};
        def.attached_impact_damage={33};
        def.detonation_damage={34};
        def.attached_detonation_damage={35};
        def.timer_start=3;
        def.targeting_flags|=1<<2;
        def.detonation_timer=2.f/30;
        def.attached_detonation_timescale=1.f/30;
        p.flags.set(_projectile_attached_bit,attached);
        patch(4,target);
        launch();
        assert(scene.attaches==1 && scene.hits==1 && !scene.areas && p.parent==target);
        assert(p.timer_rate==(attached ? 1.f : .5f));
        advance();
        if (!attached) advance();
        assert(scene.hits==2 && scene.areas==1 && scene.deletes==1);
        assert(scene.direct[1].data.definition_index==(attached ? 33 : 32));
        assert(scene.direct[1].target==target && scene.direct[1].data.flags==0x1008);
        assert(scene.area[0].data.definition_index==(attached ? 35 : 34));
        assert(near_value(scene.area[0].data.origin.x,4-.000244140625f));
    }
    reset();
    response.response=3;
    patch(4,target);
    launch();
    assert(projectile_handle_parent_destroyed(round_id));
    assert(p.parent==NONE && !p.flags.test(_projectile_perception_attached_bit));
    advance();
    assert(scene.deletes==1);
}

// Attach the tested projectile first in the sibling list, followed by two others.
// The check counts eligible players recursively, then detonation walks direct children.
void check_combine() {
    for (int mode : {1,4,5})
    for (int count : {2,3})
    for (bool campaign_player : {false,true}) {
        reset();
        game.options.game_simulation=mode;
        game.options.game_mode=campaign_player ? 1 : 2;
        scene.objects[target].unit.player_index=5;
        def.supercombine_count=2;
        def.super_impact_damage={40};
        def.super_detonation_damage={41};
        def.targeting_flags|=1<<3;
        response.response=3;
        patch(2,target);
        launch();
        for (int i=1;i<count;++i) {
            auto &child=scene.objects[5+i];
            child.definition_index=p.definition_index;
            child.damage_owner=p.damage_owner;
            child.parent=target;
            child.position={float(2+2*i),0,0};
            scene.objects[i==1 ? round_id : 4+i].next_object_index=5+i;
        }
        long first=NONE;
        assert(projectile_count_attached_to_object_for_supercombine(target,p.definition_index,&first,nullptr)==count);
        assert(first==round_id);
        bool eligible=count>2 && !campaign_player;
        p.supercombine_timer_rate=1;
        advance();
        assert(p.flags.test(_projectile_supercombine_processed_bit));
        assert(scene.requests==(eligible && mode==4));
        assert(scene.areas==(eligible && mode!=4));
        if (scene.areas) {
            assert(scene.hits==2 && scene.direct[1].data.definition_index==40);
            assert(scene.area[0].data.definition_index==41 && near_value(scene.area[0].data.origin.x,5));
            assert(scene.objects[6].flags.test(_projectile_supercombine_consumed_bit));
            assert(scene.objects[7].flags.test(_projectile_supercombine_consumed_bit));
            assert(!p.flags.test(_projectile_supercombine_consumed_bit));
        }
    }
    reset();
    scene.objects[target].first_child_object_index=other;
    scene.objects[other].first_child_object_index=round_id;
    assert(projectile_count_attached_to_object_for_supercombine(target,10,nullptr,nullptr)==0);
    scene.objects[other].object_type=1;
    assert(projectile_count_attached_to_object_for_supercombine(target,10,nullptr,nullptr)==1);
    p.flags.set(_projectile_supercombine_consumed_bit,true);
    assert(projectile_count_attached_to_object_for_supercombine(target,10,nullptr,nullptr)==0);
}

void check_distribution() {
    for (bool use_seed : {false,true}) {
        reset();
        conical_distribution cone{2,3,.1f,1};
        def.conical_distribution={1,&cone};
        patch(3,target);
        spawn();
        bool distributed=false;
        unsigned short seed=0;
        projectile_initial_update(round_id,use_seed,123,&distributed,&seed);
        assert(distributed && seed==(use_seed ? 123 : 0x1234) && seed==scene.cone_seed);
        assert(scene.emissions==6 && scene.hits==6 && scene.deletes==1);
        assert(!p.flags.test(_projectile_distributing_bit));
        for (int i=0;i<6;++i) assert(scene.direct[i].data.shot_id==101);
    }
    reset();
    conical_distribution stationary{2,2,0,1};
    def.guided1=0;
    def.conical_distribution={1,&stationary};
    launch();
    assert(!scene.rays && !scene.emissions && !scene.deletes);
    reset();
    scene.mover=true;
    launch();
    assert(!scene.moves);
    advance();
    assert(scene.moves==1 && !scene.use_physics && p.linear_velocity.j==2);
    p.physics_flags=8;
    advance();
    assert(scene.moves==2 && scene.use_physics && p.linear_velocity.j==2);
}
