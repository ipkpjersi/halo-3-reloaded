// Packet opportunities, not packet captures. One connected simulation channel,
// no heartbeat, no voice payload, no sequence pressure, fixed stream bandwidth.
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
using int64=long long;
struct c_network_channel_simulation_interface { bool m_authority; };
struct c_network_channel {
    bool connected() const { return true; }
    bool simulation_attached() const { return true; }
    long get_connection_safe_sequence_range() const { return 64; }
    long get_connection_safe_sequence_range_remaining() const { return 64; }
    c_network_channel_simulation_interface *const *simulation_interface_storage() { std::abort(); }
};
struct c_network_link { static bool adjust_packet_size(bool,long,long *); };
struct s_channel_observer {
    bool voice_active=false,stream_requires_more_bandwidth=false;
    bool stream_packet_rate_limited=false,voice_talker=true;
    float stream_packet_rate=0;
    long stream_bandwidth_bps=65536;
    unsigned long stream_last_packet_time=0;
};
// Built-in thresholds plus PC broadband simulation rate. No downloaded overrides.
struct Configuration {
    float simulation_packet_rate=30, safe_sequence_threshold=.5f;
    float safe_packet_rate_minimum=0,safe_packet_rate_maximum=0;
    float voice_fraction_authority=0,voice_fraction_client=0,voice_fraction_unattached=0;
    long stream_packet_overhead_high=96,stream_packet_overhead_low=0,stream_packet_rate_count=7;
    float stream_packet_rate_thresholds[7]={1.f,2.f/3,.5f,1.f/3,.25f,.2f,.1f};
};
struct { Configuration observer; } g_network_configuration;
static unsigned long now;
unsigned long network_observer_time_get() { return now; }
struct c_network_observer {
    Configuration *m_configuration=&g_network_configuration.observer;
    s_channel_observer peer;
    s_channel_observer *find_observer_by_channel(c_network_channel *) { return &peer; }
    long find_observer_index_by_observer(s_channel_observer *) { return 0; }
    bool observer_desires_heartbeat(long) { return false; }
    bool voice_data_available(long,bool,long *) { return false; }
    void stream_packet_bandwidth_restricted(long) { std::abort(); }
    long voice_data_build(long,long,void *) { std::abort(); }
    float packet_rate_maximum() const { return 30; }
    float packet_rate_get_maximum_given_bandwidth_bps(long,bool,bool) const;
    bool channel_should_send_packet(c_network_channel *,bool,bool,bool,bool *,bool *,long *,long *,long,void *);
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"
#pragma clang diagnostic pop

// 18 units per ms keeps 30/60/120/144 Hz exact. Only the observer's clock
// is truncated to integer milliseconds. Frames run a tick once it is due.
constexpr int ms=18,tick=600;
using Times=std::array<int,3>;
// At 30 packets/s the 33 ms timer and the 30 Hz game clock realign
// after 100 intervals = 99 ticks. Include five periods to align 144 Hz.
constexpr int cycle=495;
using Waits=std::array<int,cycle+5>;
Waits opportunities(int fps,bool stream,bool continuous) {
    assert(1000*ms%fps==0);
    c_network_channel channel;
    c_network_observer observer;
    auto &peer=observer.peer;
    peer.voice_active=stream; // Stream control flag, independent of actual voice payload.
    peer.stream_packet_rate=observer.packet_rate_get_maximum_given_bandwidth_bps(
        peer.stream_bandwidth_bps,true,false);
    assert(peer.stream_packet_rate==30);
    Waits waits{};
    int sent=0;
    for(int t=0;t<(int(waits.size())+1)*tick;t+=1000*ms/fps) {
        if(sent==int(waits.size())) break;
        bool pending=t>=sent*tick; // One background update per simulation tick.
        now=10000+t/ms;
        bool sequenced,fill;
        long game,voice;
        if(observer.channel_should_send_packet(&channel,pending || continuous,false,false,
                                               &sequenced,&fill,&game,&voice,0,nullptr)) {
            assert(sequenced && !fill && game>=48 && voice==0);
            // Adjacent tick deadlines can share a send frame at 144 Hz.
            // These are candidate launch ticks, not two BR rounds in a packet.
            while(sent<int(waits.size()) && t>=sent*tick) {
                waits[sent]=t-sent*tick;
                assert(waits[sent]<2*tick);
                ++sent;
            }
        }
    }
    assert(sent==int(waits.size()));
    return waits;
}

Times burst(const Waits &waits,int start) {
    return {waits[start],waits[start+2],waits[start+4]};
}

// Host polls once per frame, before running ticks. A report that just misses
// the poll on a tick frame can be decoded on a later frame with no tick due.
Times host_ticks(Times waits,int phase,int early_poll=-1) {
    Times applied{};
    int received=0,used=0;
    for(int frame=0;frame<=28;++frame) {
        int poll=frame*tick/4+phase*ms-(frame==early_poll*4 ? 6*ms : 0);
        while(received<3 && received*2*tick+waits[received]+20*ms<=poll) ++received;
        if(frame%4==0)
            while(used<received) applied[used++]=frame/4;
    }
    assert(used==3);
    return applied;
}

void check(const char *name,Times waits,int phase,int early_poll,Times expected) {
    auto a=host_ticks(waits,phase,early_poll);
    std::printf("%-24s wait_ms %5.2f %5.2f %5.2f  host %d/%d/%d\n",
                name,double(waits[0])/ms,double(waits[1])/ms,double(waits[2])/ms,a[0],a[1],a[2]);
    assert(a==expected);
}

void phases(int fps,bool stream) {
    auto waits=opportunities(fps,stream,false);
    int short_gap=0,long_gap=0,uneven=0,worst=0;
    for(int start=0;start<cycle;++start) {
        auto a=host_ticks(burst(waits,start),25);
        int frame=1000*ms/fps;
        int generation=(frame-start*tick%frame)%frame;
        int wait=waits[start]-generation;
        assert(wait>=0 && (stream || wait==0));
        if(stream && fps>30 && start>0) {
            // First 33 ms deadline after the frame preceding generation.
            int previous=start*tick+generation-frame;
            int deadline=(previous/(33*ms)+1)*33*ms;
            int eligible=(deadline+frame-1)/frame*frame;
            assert(start*tick+waits[start]==eligible);
        }
        if(!stream && fps==144)
            assert((host_ticks(burst(waits,start),26)==Times{0,2,4}));
        if(wait>worst) worst=wait;
        if(a[1]-a[0]!=2 || a[2]-a[1]!=2) ++uneven;
        for(int i=1;i<=2;++i) {
            int gap=a[i]-a[i-1];
            assert(gap>=1 && gap<=3);
            short_gap+=gap==1;
            long_gap+=gap==3;
        }
    }
    std::printf("%d %s, %d starts: max_gate_ms %.2f uneven %d one_tick %d three_tick %d\n",
                fps,stream ? "stream" : "tick data",cycle,double(worst)/ms,uneven,short_gap,long_gap);
    // Regression counts for this phase, not match frequencies.
    assert(short_gap==long_gap);
    if(fps==144) {
        assert(uneven==(stream ? 123 : 297) && short_gap==(stream ? 102 : 198));
    } else if(stream && fps!=30) {
        assert(uneven==40 && short_gap==20);
    } else {
        assert(!uneven);
    }
}

#ifndef MP_NETWORK_SENDER
int main() {
    auto plain=burst(opportunities(120,false,false),21);
    auto stream=burst(opportunities(120,true,false),21);
    assert((plain==Times{0,0,0}) && (stream==Times{0,0,25*ms}));
    check("120 tick data",plain,25,-1,{0,2,4});
    check("120 stream",stream,25,-1,{0,2,5});
    check("120 stream phase 12ms",stream,12,-1,{1,3,5});
    check("120 tick data phase 12ms",plain,12,-1,{1,3,5});
    check("120 earlier host poll",plain,25,4,{0,2,5});
    check("120 early middle poll",plain,25,2,{0,3,4});
    check("120 continuous data",burst(opportunities(120,false,true),21),25,-1,{0,3,5});
    check("60 stream",burst(opportunities(60,true,false),21),25,-1,{0,2,4});
    check("60 stream later burst",burst(opportunities(60,true,false),46),25,-1,{0,2,5});
    check("30 stream",burst(opportunities(30,true,false),21),25,-1,{0,2,4});
    for(int fps:{30,60,120,144}) {
        phases(fps,false);
        phases(fps,true);
    }
}
#endif
