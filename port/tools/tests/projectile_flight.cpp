#include "projectile_world.h"
// The original detonation signature reserves two unused inputs.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

void reset(int rate=30) {
    scene=Scene{};
    game.options={1,2,1};
    clock_data={100,rate};
    for (int i=0;i<12;++i) {
        auto &o=scene.objects[i];
        scene.headers[i]={&o,0};
        o.parent=o.parent_node_index=o.first_child_object_index=o.next_object_index=NONE;
        o.ignore_object_index=o.target_object_index=o.targeting_data.object_index=NONE;
        o.gamestate_index=100+i;
        o.definition_index=11;
        o.unit.player_index=NONE;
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
    p.damage_owner={shooter,7};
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
    auto relative=p.linear_velocity;
    projectile_translate(round_id,&relative);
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

int main() {
    check_basic();
    check_flight();
    check_obstruction();
    check_penetration();
    std::puts("Flight, obstruction, multi-ray selection and penetration passed");
}
