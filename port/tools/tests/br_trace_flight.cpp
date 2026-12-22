#include <iostream>
#include <iomanip>
#include <cmath>
#include <cassert>
#include <string>
#define TRIGGER_TO_SCORE
#ifdef DEPLETION
#include "vitality.cpp"
int main() {
    for(int damage:{139,140}) {
        reset();
        fire(damage);
        assert(dead()==(damage==140));
        std::cout<<victim.damage_flags<<' ';
    }
    std::cout<<'\n';
}
#else
#include "projectile_flight.cpp"
void shoot(int hz,int id,float x,float y,float z,bool client) {
    reset(hz);
    game.options.game_simulation=client ? 4 : 5;
    scene.predicted=client;
    scene.objects[shooter].unit.player_index=1;
    def.guided1=180;
    def.reporting_type=def.damage_reporting_flags=11;
    def.targeting_flags=32;
    p.forward={x,y,z};
    p.damage_owner={shooter,1,1};
    spawn(1);
    p.shot_id=short(id);
    p.damage_scale=1;
}

void first_sweep() {
    bool distributed=false;
    unsigned short seed=0;
    projectile_initial_update(round_id,false,0,&distributed,&seed);
    assert(!distributed);
}

#ifndef BR_TIMING
int main() {
    std::cout<<std::setprecision(9);
    int hz,id;
    float x,y,z;
    std::string role;
    int accepted[6]{},corrected[6]{},count[6]{};
    while(std::cin>>role>>hz>>id>>x>>y>>z) {
        if(role=="client") {
            // Avoid exact sweep boundaries. The substitute patch query
            // ignores the first 1e-6 of a segment, unlike the PC entry test.
            for(float distance:{2.5f,5.f,8.5f}) {
                shoot(hz,id,x,y,z,true);
                patch(distance,target,0,0,0,.1f);
                first_sweep();
                bool recorded=p.flags.test(_projectile_collided_bit) && p.flags.test(_projectile_collision_recorded_bit);
                assert(recorded==(distance<180.f/hz) && !scene.hits);
                if(recorded) assert(p.collision_object==target && p.collision_node==2);
                float hit_y=recorded ? p.collision_position.y : y*distance/x;
                float hit_z=recorded ? p.collision_position.z : z*distance/x;
                std::cout<<hz<<' '<<id<<' '<<distance<<' '<<recorded<<' '<<hit_y<<' '<<hit_z<<'\n';
            }
        } else {
            int mode,hint;
            float distance,cy,cz;
            std::cin>>mode>>hint>>distance>>cy>>cz;
            assert(std::cin && role=="host");
            shoot(hz,id,x,y,z,false);
            patch(distance,target,0,cy,cz,mode>=4 ? .004f : .1f);
            if(mode==3) patch(1,NONE,0,0,0,.5f);
            first_sweep();
            for(int i=0;!scene.contact_count && i<4;++i) advance();
            bool expected=mode==0 || (mode==1 && hint) || (mode==4 && id==701) || mode==5;
            if(scene.hits!=expected || scene.contact_count!=(expected || mode==3))
                std::cerr<<"mismatch "<<hz<<' '<<id<<' '<<mode<<' '<<hint<<' '<<distance<<' '
                         <<cy<<' '<<cz<<' '<<x<<' '<<y<<' '<<z<<" result "<<scene.hits<<' '<<scene.contact_count
                         <<" pos "<<p.position.x<<' '<<p.position.y<<' '<<p.position.z<<'\n';
            assert(scene.hits==expected && scene.contact_count==(expected || mode==3));
            if(scene.hits) assert(scene.direct[0].data.shot_id==id);
            ++count[mode];
            accepted[mode]+=int(scene.hits);
            corrected[mode]+=hint;
        }
    }
    for(int i=0;i<6;++i) if(count[i])
        std::cout<<"scene "<<i<<" placements "<<count[i]<<" redirected "<<corrected[i]
                 <<" damage_requests "<<accepted[i]<<'\n';
}
#endif
#endif
