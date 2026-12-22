// Exercise the BR's control, event and dispatch path with real cone sampling.
// Deliberately separate the queue's memory limits from synthetic scalar packing.
#include <cassert>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <cstddef>
#define BR_TRACE
namespace cone {
union real_vector3d { struct { float i,j,k; }; };
static_assert(sizeof(unsigned long)==4,"requires Windows 32-bit long");
constexpr float k_real_zero_storage=0;
float normalize3d(real_vector3d *v) {
    float m=std::sqrt(v->i*v->i+v->j*v->j+v->k*v->k);
    if(m<.0001f) return 0;
    float inverse=1/m;
    v->i*=inverse; v->j*=inverse; v->k*=inverse;
    return m;
}
float sine(float a) { return std::sin(a); }
float cosine(float a) { return std::cos(a); }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "cone.inc"
#pragma clang diagnostic pop
void sample(unsigned long *seed,float lo,float hi,float &x,float &y,float &z) {
    real_vector3d v{x,y,z};
    _random_vector_in_cone3d(seed,"","",0,&v,lo,hi,&v);
    x=v.i; y=v.j; z=v.k;
}
}
float node_y,node_z;
#include "weapon_replay.cpp"

namespace capacity {
#include "simulation/simulation_queue.h"
struct c_simulation_world {
    c_simulation_queue bookkeeping,simulation;
    bool runs_simulation() { return true; }
    void simulation_queue_allocate(e_simulation_queue_element_type,long,s_simulation_queue_element **);
};
struct { float simulation_queue_allocated_bytes_limit,simulation_queue_allocated_elements_limit; }
    g_network_configuration{.9f,.9f};
alignas(s_simulation_queue_element) unsigned char space[1100];
void *queue_network_heap_allocate_block(int,int,int,long n) {
    assert(n>0 && n<=long(sizeof(space)));
    return space;
}
void queue_copy_memory_description(...) { std::abort(); }
#include "admission.inc"
bool admits(int count,int bytes,int payload) {
    c_simulation_world w{};
    w.simulation.initialized=true;
    w.simulation.allocated_elements=count;
    w.simulation.allocated_bytes=bytes;
    s_simulation_queue_element *e=nullptr;
    w.simulation_queue_allocate(_simulation_queue_element_type_event,payload,&e);
    return e!=nullptr;
}
}

namespace fire {
using s_data_array=decltype(header_table);
struct s_player_motion {
    int type,identifier,facing,throttle,flags,weapon_set,zoom,exceeded;
    bool fire[4],aim_exists;
    struct { float primary_autoaim_level,secondary_autoaim_level; int target,model_target; } aim_assist;
};
struct player_action {
    int unit_valid,unit_flags,facing,move_vector,flags,extra_short,weapons,zoom;
    int aim_assist,velocity_exceeds_motion_tracker_threshold;
};
void player_action_clear(player_action *a) { *a={}; }
auto simulation_game_motion_weapon(const s_player_motion *m) { return &m->weapon_set; }
auto unit_inventory_get_weapon_or_none(long i,int slot) { return unit_inventory_try_get_weapon(i,slot); }
long u_networkinglibxbox_simulation_game_interface_object_get_ultimate_parent(long) { std::abort(); }
void get_ultimate_parent_weapon_control_weapon_indicies(unsigned int,int *) { std::abort(); }
void simulation_game_build_predicted_aim_assist(...) {}
void simulation_game_reconstruct_predicted_aim_assist(const decltype(s_player_motion::aim_assist)*,int*) {}
#define TEST_BIT bit_test
#define SET_BIT(v,b,on) ((v)=(on)?((v)|(1u<<(b))):((v)&~(1u<<(b))))
#include "motion.inc"
#undef SET_BIT
#undef TEST_BIT

int motion_flags() {
    s_player_motion m{};
    m.fire[0]=true;
    simulation_game_build_predicted_weapon(owner,&world.unit.unit.targeting,&m);
    player_action action{};
    simulation_game_reconstruct_simulated_action(&m,&action);
    return action.flags;
}

void start(const Profile &p,int hz,int mode) {
    p.start(hz,mode);
    seed=2007;
    assert(trigger.prediction_type==0 && bd.prediction_type==2 && trigger.behavior==4);
    assert(def.misfire_chance==0 && bd.rounds_per_second_lower==15 && bd.shots_minimum==3);
    step(0);
}

struct Shot {
    Request event;
    float fraction,limit;
    real_vector3d ray;
    Shot():event(-1) {}
};
struct Burst { Shot shots[3]; };

Burst local(const Profile &p,int hz,bool host,bool emit,bool guard=true) {
    start(p,hz,host ? 5 : 4);
    Burst out;
    int n=0;
    for(int t=0;t<=2*hz/15;++t) {
        int prev=launch.events;
        step(t ? 0 : down,t ? 0.f : 1.f);
        assert(!motion_flags());
        if(launch.events==prev) continue;
        assert(t==n*hz/15 && n<3 && mag.rounds_loaded==35-n);
        auto &s=out.shots[n];
        s.event=Request(t);
        if(host) {
            assert(launch.updates==n);
            s.event.enqueue();
            // Apply next tick before the next weapon update. No other RNG
            // users, camera changes or object updates in this interval.
            ++ticks.time;
            // Counterfactual only. Disable the MP guard on the receiver,
            // leaving the sender, simulation role and weapon unchanged.
#ifndef BR_RETAIL
            if(!guard) events::game.options.game_mode=1;
#endif
            events::simulation_queue_event_apply(&events::element);
            --ticks.time;
            assert(events::seen.errors==!guard && !events::seen.debits);
        }
        assert(launch.updates==n+1 && launch.initial[n].shot_id==701+n);
        s.fraction=b.firing_error_fraction;
        s.limit=launch.cone_max;
        s.ray=launch.placements[n].forward;
        int increments=t+1+(guard ? 0 : n+1);
        assert(std::fabs(s.fraction-std::fmin(1.f,increments*5.f/hz))<.00001f);
        if(emit) std::cout<<"ray client "<<hz<<' '<<701+n<<' '<<s.ray.i<<' '<<s.ray.j<<' '<<s.ray.k<<'\n';
        ++n;
    }
    assert(n==3 && launch.cone_calls==(host ? 6 : 3));
    // A positive control makes the movement path carry fire.
    trigger.prediction_type=1;
    bd.prediction_type=1;
    w.triggers[0].flags|=0x20;
    assert(motion_flags()==1<<20);
    return out;
}

float angle(real_vector3d v) {
    return std::atan2(std::sqrt(v.j*v.j+v.k*v.k),v.i)*57.2957795f;
}

void spread(const Profile &p,int hz,const Burst &client) {
    auto host=local(p,hz,true,false);
    auto extra=local(p,hz,true,false,false);
    std::cout<<"extra_increment "<<hz;
    for(auto &s:extra.shots) std::cout<<' '<<s.limit*57.2957795f;
    std::cout<<'\n';
    for(int gap:{0,1,hz/15}) {
        start(p,hz,5);
        for(int i=0;i<3;++i) {
            auto &s=client.shots[i];
            assert(host.shots[i].limit==s.limit);
            auto &r=s.event;
            assert(r.primary==(i==2));
            if(i) for(int k=0;k<gap;++k) step(0);
            float before=b.firing_error_fraction;
            r.deliver();
            assert(events::seen.checks && events::seen.errors && launch.updates==i+1);
            float expected=(gap ? 1 : i+1)*5.f/hz;
            assert(std::fabs(b.firing_error_fraction-expected)<.00001f);
            assert(b.state_1==(i==2 ? 2 : 0));
            auto ray=launch.placements[i].forward;
            assert(std::fabs(angle(ray)-angle(s.ray)*launch.cone_max/s.limit)<.0001f);
            std::cout<<"spread "<<hz<<' '<<gap<<' '<<i+1<<' '<<before<<' '<<b.firing_error_fraction
                     <<' '<<s.limit*57.2957795f<<' '<<launch.cone_max*57.2957795f
                     <<' '<<angle(s.ray)<<' '<<angle(host.shots[i].ray)<<' '<<angle(ray)<<'\n';
        }
    }
}

void loss(const Profile &p,int hz,unsigned alive,unsigned dead) {
    // A 64-byte control payload isolates capacity. No real memory pressure.
    using capacity::admits;
    int header=sizeof(capacity::s_simulation_queue_element);
    int count=100;
    int edge=0xe800-(count*14+36)/8+count*header-66;
    assert(admits(count,edge-1,64) && !admits(count,edge,64));
    assert(admits(0,0,64) && !admits(0,0,1024));
    std::cout<<"capacity "<<hz<<" last_admitted "<<edge-1<<" first_denied "<<edge<<'\n';
    for(int fault=0;fault<10;++fault) {
        start(p,hz,5);
        step(down,1);
        assert(launch.queued && !launch.attempts && mag.rounds_loaded==35);
        Request r(0);
        bool deny=fault==6 && !admits(count,edge,64);
        r.enqueue(deny,fault==7);
        ++ticks.time;
        if(fault==1) events::owner.object.damage_flags=alive;
        if(fault==2) events::owner.object.damage_flags=dead;
        if(fault==3) events::owner.unit.current_weapon_indices[0]=events::owner.unit.current_weapon_indices[1]=1;
        if(fault==4) events::weapon.item.object.definition_index=1;
        if(fault==5) launch.fail=true;
        if(fault==8) events::owner.unit.weapon_object_indices[0]=NONE;
        if(events::seen.queued) events::simulation_queue_event_apply(&events::element);
        if(fault==9) events::owner.object.damage_flags=dead;
        bool created=fault<2 || fault==9;
        assert(launch.updates==created && launch.attempts==(created || fault==5));
        assert(events::seen.dispatches==launch.attempts);
#ifndef BR_RETAIL
        assert(events::seen.queue_reports==launch.attempts);
#endif
        assert(identifiers.next_shot_identifier==701+launch.attempts && mag.rounds_loaded==35);
        assert(!events::PM_QUEUE_REJECTIONS);
        std::cout<<"loss "<<hz<<' '<<fault<<' '<<events::seen.queued<<' '<<events::seen.queue_reports
                 <<' '<<launch.attempts<<' '<<launch.updates<<' '<<mag.rounds_loaded<<'\n';
    }
}

void redirected(const Profile &p,int hz,int id,float distance,bool recorded,float y,float z) {
    auto client=local(p,hz,false,false);
    int index=id-701;
    for(int mode=0;mode<(distance==8.5f ? 6 : 4);++mode) {
        start(p,hz,5);
        for(int j=0;j<index;++j) {
            client.shots[j].event.deliver();
            for(int k=0;k<hz/15;++k) step(0);
        }
        Request r=client.shots[index].event;
        if(recorded) {
            // Synthetic node originated exactly at the measured contact.
            // Its node-space offset is zero in both scalar encodings.
            r.count=1;
            r.results[0]={0,true,3,0,{},false,0};
        }
        r.enqueue(false,false,mode==2);
        events::target.nodes[0].dx=distance;
        node_y=y+(mode==0 || mode>=4 ? 0.f : .2f);
        node_z=z;
        events::simulation_queue_event_apply(&events::element);
        auto v=launch.placements[index].forward;
        bool hint=recorded && mode!=2;
        assert(launch.updates==index+1 && events::seen.report.predicted_count==hint);
        if(hint) assert(std::fabs(v.j*distance/v.i-node_y)<.00001f && std::fabs(v.k*distance/v.i-node_z)<.00001f);
        else assert(angle(v)<=.20834f);
        if(mode==5) v=client.shots[index].ray; // matched-ray control for mode 4
        std::cout<<"host "<<hz<<' '<<id<<' '<<v.i<<' '<<v.j<<' '<<v.k<<' '<<mode<<' '<<hint
                 <<' '<<distance<<' '<<node_y<<' '<<node_z<<'\n';
    }
}
}

#if !defined(BR_RETAIL) && !defined(BR_TIMING)
int main() {
    std::cout<<std::setprecision(9);
    fire::Profile p;
    assert(p.read());
    unsigned alive,dead;
    std::cin>>alive>>dead;
    assert(std::cin && !(alive&4) && (dead&4));
    int hz,id,recorded;
    float distance,y,z;
    if(std::cin.peek()!=EOF && (std::cin>>std::ws).peek()!=EOF) {
        while(std::cin>>hz>>id>>distance>>recorded>>y>>z)
            fire::redirected(p,hz,id,distance,recorded,y,z);
        return 0;
    }
    for(int rate:{30,60}) {
        auto client=fire::local(p,rate,false,true);
        fire::spread(p,rate,client);
        fire::loss(p,rate,alive,dead);
    }
}
#endif
