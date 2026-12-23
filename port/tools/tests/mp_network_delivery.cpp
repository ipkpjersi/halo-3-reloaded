// One view, one event, no sockets. Simulate packet outcomes after the writer
// commits a record. Record allocation and the bit budget are stand-ins.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>
using LONG_PTR = intptr_t;
struct Heap { void *allocate(size_t n) { return std::malloc(n); } } heap;
struct { Heap *heap; } network_shared_memory_globals{&heap};
void network_heap_free_block(void *p) { std::free(p); }
struct c_bitstream {
    int space;
    void push_position() {}
    void pop_position(bool rollback) { assert(rollback==(space<0)); }
    void write_bool(const char *,bool) {}
    void write_integer(const char *,long,int) {}
    void write_value_internal(unsigned long,int) {}
    int get_space_left_in_bits() { return space; }
};
struct c_replication_outgoing_event {
    unsigned long m_outgoing_mask=1,m_pending_acknowledgement_mask=0;
    long m_creation_time=0,m_cancel_timer=1500,m_type=1,m_payload_size=1;
    void *m_payload_data=nullptr;
    c_replication_outgoing_event *m_next=nullptr;
    long get_entity_reference(int i) { return i ? -1 : 101; }
};
struct s_replication_outgoing_request {
    c_replication_outgoing_event *event;
    long request_type,size_in_bits,client_index,priority;
};
struct c_simulation_event_handler {
    int retired=0;
    long calculate_requirements(void *,const void *,float *p) { *p=.5f; return 100; }
    void write_outgoing_event(long,long,void *,c_bitstream *) {}
    void notify_outgoing_event_retired(void *) { ++retired; }
};
struct c_replication_event_manager {
    c_simulation_event_handler *m_client;
    c_replication_outgoing_event *m_outgoing_events;
    void delete_outgoing_event(void *p) { assert(p==m_outgoing_events); m_outgoing_events=nullptr; }
    void retire_outgoing_event(long i,c_replication_outgoing_event *p,bool ack) {
        assert(!i && !ack);
        p->m_outgoing_mask=0;
        m_client->notify_outgoing_event_retired(p);
        delete_outgoing_event(p);
    }
};
long now_ms;
long network_time_since(long t) { return now_ms-t; }
struct { long event_timeout; } g_network_configuration{};
struct c_replication_event_manager_view {
    struct c_event_record { c_replication_outgoing_event *m_event; c_event_record *m_next; };
    struct c_packet_record { long m_sequence_number; c_packet_record *m_next; c_event_record *m_events; };
    c_packet_record *m_packet_records=nullptr;
    c_replication_event_manager *m_manager;
    long m_view_index=0,m_client_index=0,m_events_pending=1,m_events_in_transit=0,m_events_delivered=0,m_packet_count=0;
    bool m_client_disabled=false;
    long build_outgoing_requests(const void *,long,s_replication_outgoing_request *);
    void write_to_packet(LONG_PTR,long,const void *,long,c_bitstream *,long);
    void mark_packet_delivered(long,bool);
    void notify_packet_acknowledged(long);
    void notify_packet_retired(long,bool);
};
#define PD_EVENT(...) ((void)0)
#define PD_ADD(...) ((void)0)
enum e_network_read_result { _network_read_result_success, _network_read_result_discard };
struct c_network_connection {
    // Small window with a fixed left edge for the tested acknowledgement ranges.
    struct Window {
        long edge=100,newest=100;
        bool initialized() { return true; }
        long newest_sequence_number() { return newest; }
        long trailing_edge() { return edge; }
        long oldest_sequence_number() { return edge+1; }
        void reset(bool,long n) { edge=newest=n; }
        void close(long n) { edge=n; }
        void open(long n) { newest=n; }
    } m_incoming_window;
    struct s_connection_incoming_packet { unsigned long data; } history[8]{};
    s_connection_incoming_packet *get_incoming_packet(long n) {
        assert(n>=101 && n<=108);
        return &history[n-101];
    }
    void notify_packet_received(long);
    bool m_incoming_window_closed=false;
    long m_last_retired_incoming_sequence_number=100;
    e_network_read_result handle_sequence_number(bool,long,long,long *);
};
auto connection_incoming_packet(c_network_connection *c,long n) { return c->get_incoming_packet(n); }
#pragma clang diagnostic ignored "-Wunused-parameter"
#include "decisions.inc"

int main() {
    for (int lost=0;lost<3;++lost) {
        c_replication_outgoing_event e;
        c_simulation_event_handler client;
        c_replication_event_manager m{&client,&e};
        c_replication_event_manager_view v;
        v.m_manager=&m;
        auto request=[&](long t) {
            now_ms=t;
            s_replication_outgoing_request q{};
            long n=v.build_outgoing_requests(nullptr,1,&q);
            assert(!n || q.event==&e);
            return n;
        };
        auto write=[&](int seq,int left) {
            c_bitstream stream{left};
            v.write_to_packet(reinterpret_cast<LONG_PTR>(&e),0,nullptr,seq,&stream,0);
        };
        assert(request(0)==1);
        write(10,-1);
        assert(request(1)==1 && v.m_events_pending==1 && !v.m_events_in_transit);
        write(10,0);
        assert(!request(2) && v.m_events_in_transit==1);
        if (lost) {
            v.notify_packet_retired(10,false);
            assert(v.m_events_pending==1 && !client.retired);
            if (lost==1) {
                assert(request(1499)==1);
                write(11,0);
                assert(!request(1501) && !client.retired);
                v.notify_packet_acknowledged(11);
            } else assert(!request(1500));
        } else v.notify_packet_acknowledged(10);
        v.notify_packet_retired(10,true);
        assert(!v.m_events_pending && !v.m_events_in_transit && !v.m_packet_count);
        assert(v.m_events_delivered==(lost!=2) && client.retired==1 && !m.m_outgoing_events);
    }
    c_network_connection c;
    long seq;
    for (long bits:{101,108,104,104,108,101,100}) {
        bool seen=bits>100 && (c.get_incoming_packet(bits)->data&1);
        auto r=c.handle_sequence_number(true,bits,8,&seq);
        assert(seq==bits && (r==_network_read_result_success)==(bits>100));
        if (bits>100) {
            c.notify_packet_received(seq);
            assert(c.get_incoming_packet(seq)->data&1);
        }
        if (seen) std::printf("Sequence gate admitted marked packet %ld\n",seq);
    }
    std::puts("Delivery: rollback, ack, retry at 1499, expiry at 1500, in-flight past deadline; discarded 100");
}
