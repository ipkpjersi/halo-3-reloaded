// Three small executables exchange predicted contacts, host rays and hit requests.
#include <iostream>
#include <iomanip>
#include <string>
#define BR_TIMING
#if defined(CHAIN_FLIGHT)
#include "br_trace_flight.cpp"

int main() {
    std::cout<<std::setprecision(9);
    int client,id,tick;
    float x,y,z,centre,edge;
    while(std::cin>>client>>id>>tick>>x>>y>>z>>centre>>edge) {
        shoot(30,id,x,y,z,client);
        clock_data.time+=tick;
        patch(5,target,0,centre,0,.2f);
        if(edge>0) patch(4,NONE,0,edge+.5f,0,.5f);
        first_sweep();
        if(client) {
            assert(p.flags.test(_projectile_collision_recorded_bit) && p.collision_object==target);
            assert(p.collision_node==2 && !scene.hits && near_value(p.collision_position.x,5));
            std::cout<<p.collision_position.y<<' '<<p.collision_position.z<<'\n';
        } else if(scene.hits) {
            auto &hit=scene.direct[0];
            auto &d=hit.data;
            assert(scene.hits==1 && hit.target==target && d.shot_id==id && near_value(d.position.x,5));
            assert(d.damage_owner.player_index==1 && d.damage_owner.team==1 && d.flags==8);
            std::cout<<"target "<<d.scale[0]<<' '<<d.scale[1]<<' '<<d.scale[2]<<' '<<int(d.reporting_info)<<'\n';
        } else {
            if(scene.contact_count) assert(edge>0 && near_value(p.position.x,4));
            std::cout<<(scene.contact_count ? "cover" : "clear")<<" 0 0 0 0\n";
        }
    }
}
#elif defined(CHAIN_DAMAGE)
#define TRIGGER_TO_SCORE
#include "vitality.cpp"

int main() {
    int id,tick,report;
    float scale,shield,multiplier;
    std::string contact;
    while(std::cin>>id>>tick>>contact>>scale>>shield>>multiplier>>report) {
        if(id==701) reset();
        time_data.time=3001+tick;
        seen={};
        float before=victim.shield_vitality;
        if(contact=="target") {
            damage_data_new(&shot,0);
            shot.owner_data.set(1,1,1);
            shot.shot_id=short(id);
            shot.flags=8;
            shot.scale[0]=scale;
            shot.scale[1]=shield;
            shot.scale[2]=multiplier;
            shot.reporting_info=static_cast<unsigned char>(report);
            fire(10); // Fixed synthetic damage to measure eligibility, not BR balance.
            assert(seen.shots==1 && seen.shot_identifier==id);
        }
        float delta=before-victim.shield_vitality;
        assert((delta>0)==(contact=="target") && victim.body_vitality==1);
        std::cout<<delta*victim.maximum_shield_vitality<<'\n';
    }
}
#else
#include "br_trace.cpp"

namespace cutoff {
using capacity::c_simulation_queue;
using capacity::s_simulation_queue_element;
using simulation_update=c_simulation_queue;
struct c_simulation_world : c_simulation_queue {
    void build_player_actions(simulation_update *);
};
// Only game-global events take the bitstream branch. Never silently simulate one.
struct c_bitstream {
    long m_data_size_alignment,m_data_size_bytes;
    unsigned char *m_data,*m_data_max;
    void reset(int) { std::abort(); }
    long read_integer(const char *,int) { std::abort(); }
    bool error_occurred() { std::abort(); }
    void finish_reading() { std::abort(); }
};
#include "cutoff.inc"

// Queue markers stand in for three already decoded events. Quarter ticks
// order insertion and snapshot without claiming any measured arrival time.
void replay(int last_insert,int sixth_snapshot) {
    c_simulation_queue pending{};
    pending.initialized=true;
    s_simulation_queue_element markers[3]{};
    const int at[]={7,15,last_insert};
    int inserted=0,moved=0;
    for(int tick=1;tick<=7;++tick) {
        int snapshot=tick==6 ? sixth_snapshot : tick*4;
        while(inserted<3 && at[inserted]<snapshot) {
            auto &marker=markers[inserted++];
            marker.type=capacity::_simulation_queue_element_type_event;
            ++pending.allocated_elements;
            pending.allocated_bytes+=sizeof(marker);
            pending.enqueue(&marker);
        }
        c_simulation_world update{};
        update.initialized=true;
        simulation_world_build_move_queue(&update,&pending);
        for(auto *e=update.get_first_element();e;e=update.get_next_element(e)) {
            assert(moved<3 && e==&markers[moved]);
            ++moved;
            std::cout<<tick-2;
        }
    }
    assert(moved==3 && !pending.queued_count() && !pending.allocated_bytes);
    std::cout<<'\n';
}
}

int main(int argc,char **argv) {
    if(argc==2 && std::string(argv[1])=="--cutoff") {
        cutoff::replay(23,24); // regular insertion, regular snapshot
        cutoff::replay(21,24); // earlier insertion in the same window
        cutoff::replay(25,24); // later insertion misses the snapshot
        cutoff::replay(23,22); // earlier snapshot misses a regular insertion
        return 0;
    }
    fire::Profile profile;
    assert(profile.read());
    auto client=fire::local(profile,30,false,false);
    std::cout<<std::setprecision(9);
    for(auto &s:client.shots)
        std::cout<<s.ray.i<<' '<<s.ray.j<<' '<<s.ray.k<<'\n';

    int tick,hint,index=0,previous=0;
    float centre,y,z;
    while(std::cin>>tick>>hint>>centre>>y>>z) {
        if(index==0) {
            fire::start(profile,30,5);
            previous=0;
        }
        Request r=client.shots[index].event;
        assert(tick>previous && tick>r.tick);
        int idle=0;
        // Apply before the weapon update. step() increments time on entry,
        // so share the event tick with the first step after dispatch.
        for(int t=previous;t<tick;++t) {
            fire::step(0);
            ++idle;
        }
        assert(fire::b.firing_error_fraction==0 && fire::b.state_1==0);
        if(hint) {
            r.count=1;
            r.results[0]={0,true,3,0,{},false,0};
        }
        r.enqueue();
        // Contact-centred synthetic node. At send time the patch is at y=0.
        events::target.nodes[0].dx=5;
        node_y=y+centre;
        node_z=z;
        ++fire::ticks.time;
        events::simulation_queue_event_apply(&events::element);
        --fire::ticks.time;
        assert(events::seen.checks==1 && events::seen.dispatches==1 && !events::PM_QUEUE_REJECTIONS);
        assert(fire::launch.updates==index+1 && fire::mag.rounds_loaded==35-index);
        assert(fire::launch.initial[index].shot_id==701+index);
        auto v=fire::launch.placements[index].forward;
        int used=events::seen.report.predicted_count;
        assert(used==hint);
        if(used) assert(std::fabs(5*v.j/v.i-node_y)<.00001f && std::fabs(5*v.k/v.i-node_z)<.00001f);
        std::cout<<v.i<<' '<<v.j<<' '<<v.k<<' '<<idle<<' '<<used<<' '<<fire::seed
                 <<' '<<fire::launch.cone_max*57.2957795f<<'\n';
        previous=tick;
        index=(index+1)%3;
    }
    assert(index==0);
}
#endif
