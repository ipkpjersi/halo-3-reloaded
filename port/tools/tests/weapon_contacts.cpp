// Consume one burst at a time. Real projectile and damage bodies live in
// different fixtures, so carry only the measured fields across the boundary.
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <string>
#define TRIGGER_TO_SCORE
#ifdef FLIGHT
#include "projectile_flight.cpp"
#elif defined(DAMAGE)
#include "vitality.cpp"
#else
#include "shot_credit.cpp"
#endif

#ifdef FLIGHT
void timer(const std::string &name,int hz) {
    int start,area;
    float lo,hi;
    std::cin>>start>>lo>>hi>>area;
    assert(std::cin && start>=1 && start<=3 && hi==lo && lo>0);
    reset(hz);
    def.timer_start=start;
    def.lifetime_minimum=lo;
    def.detonation_timer=hi;
    if(area) def.detonation_damage={31};
    launch();
    assert(!p.flags.test(_projectile_timer_started_bit));
    p.flags.set(start==1 ? _projectile_grounded_bit :
                start==2 ? _projectile_stopped_bit : _projectile_collided_bit,true);
    int steps=0;
    while(!scene.deletes && steps<hz*2) { advance(); ++steps; }
    assert(scene.deletes==1 && scene.areas==area);
    assert(std::abs(steps-lo*hz)<=1.01f);
    std::cout<<"fuse "<<name<<' '<<hz<<' '<<steps<<' '<<scene.areas<<'\n';
}
#endif

int main() {
    std::cout<<std::setprecision(9);
    std::string path;
    int hz,at,id,scene_id;
    while(std::cin>>path>>hz) {
#ifdef DAMAGE
        if(path=="bounds") {
            std::string kind,name;
            float lo,hi;
            std::cin>>kind>>name>>lo>>hi;
            std::cout<<"bounds "<<hz<<' '<<kind<<' '<<name;
            for(float scale:{0.f,.5f,1.f}) {
                reset(hz);
                info.maximum_shield_vitality=512;
                object_initialize_vitality(0,nullptr,nullptr);
                effect.damage.damage_lower_bound=lo;
                effect.damage.damage_upper_bound={hi,hi};
                shot.scale[0]=scale;
                real_vector3d plane{{-1,0,0}};
                object_cause_damage(&shot,0,NONE,NONE,0,&plane);
                float loss=512*(1-victim.shield_vitality);
                assert(seen.shots==1 && std::fabs(loss-(lo+(hi-lo)*scale))<.001f);
                std::cout<<' '<<loss;
            }
            std::cout<<'\n';
            continue;
        }
        if(path=="pistol") {
            reset(hz);
            effect.damage.damage_lower_bound=4;
            effect.damage.damage_upper_bound={7,7};
            std::cin>>shot.scale[0];
            real_vector3d plane{{-1,0,0}};
            object_cause_damage(&shot,0,NONE,NONE,0,&plane);
            assert(seen.shots==1 && near(victim.shield_vitality*40,36));
            std::cout<<"floor "<<hz<<" 36\n";
            continue;
        }
#endif
#ifdef FLIGHT
        if(path=="radius") {
            std::string name;
            float inner,outer,core;
            std::cin>>name>>inner>>outer>>core;
            float distance=(inner+outer)*.5f;
            std::cout<<"radius "<<hz<<' '<<name;
            for(float cover:{-1.f,.05f,5.f}) {
                setup_blast(-1,core,distance);
                clock_data={100,hz};
                blast::state.effect.radius={inner,outer};
                if(cover>=0) patch(2+distance*.5f,NONE,0,0,0,cover);
                launch();
                assert(scene.areas==1 && scene.hits<=1);
                if(cover<0) assert(scene.hits==1);
                if(cover>1) assert(!scene.hits);
                if(scene.hits) assert(near_value(scene.direct[0].data.scale[0],.5f));
                std::cout<<' '<<scene.hits;
            }
            std::cout<<'\n';
            continue;
        }
        if(path.find("_grenade")!=std::string::npos) { timer(path,hz); continue; }
#endif
        std::cin>>at>>id>>scene_id;
        assert(std::cin && id>=701 && id<=703);
        bool predicted=path=="client";
        std::cout<<path<<' '<<hz<<' '<<at<<' '<<id<<' '<<scene_id;
#ifdef FLIGHT
        reset(hz);
        float x,y,speed,power;
        std::cin>>x>>y>>speed>>power;
        assert(std::cin && speed==180 && power==1);
        scene.predicted=predicted;
        game.options.game_simulation=predicted ? 4 : 5;
        scene.objects[shooter].unit.player_index=1;
        scene.objects[shooter].unit.team=1;
        def.guided1=speed;
        def.reporting_type=def.damage_reporting_flags=11;
        def.targeting_flags=32;
        p.damage_owner={shooter,1,1};
        p.forward={x,y,0};
        spawn(1);
        p.shot_id=short(id);
        p.damage_scale=power;
        // At X=5 the 60 Hz shot needs a second translation.
        // Move the patch between sweeps and across the burst.
        auto &surface=patch(5,target,0,0,0,scene_id==2 ? .007f : .1f);
        if(scene_id==1) patch(1,NONE,0,0,0,.1f);
        bool distributed=false;
        unsigned short seed=0;
        int dt=0;
        for(;dt<2;++dt) {
            if(scene_id==3) surface.y=.62f*(at+dt)/hz;
            if(!dt) projectile_initial_update(round_id,false,0,&distributed,&seed);
            else advance();
            if(scene.contact_count) break;
        }
        int contact=!scene.contact_count ? 0 : (scene_id==1 ? 1 : 2);
        assert(scene.contact_count<=1 && scene.hits==(!predicted && contact==2));
        if(contact) assert(std::fabs(p.position.x-(contact==1 ? 1.f : 5.f))<.001f);
        std::cout<<' '<<contact<<' '<<scene.hits;
        if(scene.hits) {
            auto &h=scene.direct[0];
            auto &d=h.data;
            assert(h.target==target && d.damage_owner.player_index==1 && d.shot_id==id);
            assert(d.reporting_info==44 && d.scale[0]==1);
            std::cout<<' '<<d.flags<<' '<<int(d.reporting_info)<<' '<<d.position.x<<' '<<d.position.y
                     <<' '<<d.direction.i<<' '<<d.direction.j<<' '<<d.scale[0]<<' '<<d.scale[1]<<' '<<d.scale[2];
        }
#elif defined(DAMAGE)
        int contact,hits;
        std::cin>>contact>>hits;
        if(id==701) {
            reset(hz);
            info.maximum_shield_vitality=12;
            object_initialize_vitality(0,nullptr,nullptr);
            effect.damage.damage_upper_bound={6,6};
        }
        time_data.time=100+at;
        seen={};
        if(hits) {
            int report;
            damage_data_new(&shot,0);
            shot.owner_data.set(1,1,1);
            shot.shot_id=short(id);
            float vx,vy;
            std::cin>>shot.flags>>report>>shot.position.x>>shot.position.y>>vx>>vy
                    >>shot.scale[0]>>shot.scale[1]>>shot.scale[2];
            shot.direction={{vx,vy,0}};
            shot.origin=shot.position;
            shot.reporting_info=report;
            real_vector3d plane{{-1,0,0}};
            object_cause_damage(&shot,0,NONE,NONE,0,&plane);
            assert(seen.shot_identifier==id && seen.shot_owner==1 && seen.shot_victim==0);
        }
        assert(std::cin && seen.shots==hits && (!predicted || !hits));
        std::cout<<' '<<contact<<' '<<seen.shots<<' '<<12*victim.shield_vitality<<' '<<100*victim.body_vitality;
#else
        int contact,calls;
        float shield,body;
        std::cin>>contact>>calls>>shield>>body;
        if(id==701) { credit_rate=hz; reset(); engine.next_shot_identifier=701; }
        tick=101+at;
        int before=PM_HITS;
        if(!predicted) {
            assert(game_engine_notify_shot_fired(1,44)==id);
            if(calls) land(short(id),0,1);
            observe();
        }
        assert(std::cin && PM_HITS-before==calls && PM_HITS==int(g_shots.landed_all[1]));
        std::cout<<' '<<contact<<' '<<calls<<' '<<shield<<' '<<body<<' '<<PM_HITS;
#endif
        std::cout<<'\n';
    }
    return 0;
}
