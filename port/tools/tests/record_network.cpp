// Local inputs only. Packet, clock, lookup and session stand-ins never access a network.
#include <cassert>
#include <cstdio>
#include <cstring>

struct s_transport_secure_identifier { long id; };
struct c_network_session {
    long id;
    bool compare_session_id(const s_transport_secure_identifier *p) { return id==p->id; }
};
struct c_network_session_manager {
    c_network_session *m_sessions[3];
    c_network_session *get_session(const s_transport_secure_identifier *);
};
struct c_bitstream {
    long words[3]; int cursor; bool error;
    void write_integer(const char *,long n,int width) { assert(width==32); words[cursor++]=n; }
    long read_integer(const char *,int width) { assert(width==32); return words[cursor++]; }
    void write_bool(const char *,bool b) { words[cursor++]=b; }
    bool read_bool(const char *) { return words[cursor++]!=0; }
    bool error_occurred() { return error; }
};
struct c_game_variant {
    long value;
    bool is_equal_to(const c_game_variant *p) const { return p->value==value; }
    void copy_from_and_validate(const c_game_variant *p) { value=p->value; }
    void encode(c_bitstream *p) const { p->write_integer("",value,32); }
};
bool variant_valid(const c_game_variant *v) { return v->value>=0; }
int invalid;
void game_engine_variant_describe_invalidity(const c_game_variant *) { ++invalid; }
bool game_variant_decode(c_game_variant *v,c_bitstream *p) { v->value=p->read_integer("",32); return true; }
struct s_network_session_parameter_game_variant { bool valid; c_game_variant game_variant; };
struct c_network_session_parameter_game_variant {
    s_network_session_parameter_game_variant m_data;
    int updates;
    bool allowed;
    bool set_allowed() { return allowed; }
    bool get_allowed() { return true; }
    void set_update_required() { ++updates; }
    bool set(const c_game_variant *);
    void encode_update(c_bitstream *,const s_network_session_parameter_game_variant *);
    bool decode_change_request(c_bitstream *,s_network_session_parameter_game_variant *);
};

#define HALO3_64BIT
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
unsigned long k_online_context_id_map[6]={12}, k_online_context_value_map[59]={7,8};
unsigned long k_online_property_id_map[61]={10,11,12};
struct XUSER_CONTEXT { unsigned long dwContextId,dwValue; };
struct XUSER_PROPERTY {
    unsigned long dwPropertyId;
    struct { struct { wchar_t *pwszData; } string; } value;
};
struct XSESSION_INFO { long id; };
struct XSESSION_SEARCHRESULT {
    XSESSION_INFO info;
    unsigned long dwOpenPublicSlots,dwOpenPrivateSlots,dwFilledPublicSlots,dwFilledPrivateSlots;
    unsigned long cContexts,cProperties;
    XUSER_CONTEXT *pContexts;
    XUSER_PROPERTY *pProperties;
};
struct XSESSION_SEARCHRESULT_HEADER { unsigned long dwSearchResults; XSESSION_SEARCHRESULT *pResults; };
struct s_online_search_result {
    wchar_t name[32]; XSESSION_INFO info;
    unsigned long public_open,private_open,public_filled,private_filled;
    long property_count; XUSER_PROPERTY properties[3];
    long context_count; XUSER_CONTEXT contexts[2];
};
struct s_online_search_results { unsigned long count; s_online_search_result entries[50]; };
struct task {
    char padding[16];
    XSESSION_SEARCHRESULT_HEADER header;
    const void *get_results_buffer() { return &header; }
};
struct { task *search_task,*search_by_id_task; } online_session_search_globals;

struct game_globals_storage { struct { long game_mode,game_playback,simulation_type; } options; } game;
game_globals_storage *tls_game_globals() { return &game; }
struct s_campaign_relay_function { int evaluate,flags; };
const s_campaign_relay_function k_campaign_relay_functions[]={{1,0},{2,3},{0,0}};
constexpr int k_campaign_relay_function_table_count=4, k_function_count_max=4;
struct entry { int evaluate; } a{1}, b{2}, c{3};
entry *hs_function_table[]={&a,&b,&c,&a};
bool g_relay_flags_ready;
unsigned char g_relay_flags[k_function_count_max];

#define PD_ADD(...)
#define PD_EVENT(...)
#define PD_MAX(...)
void port_diag_input(int) {}
unsigned long now;
unsigned long GetTickCount() { return now; }
struct {
    bool active,pending; unsigned long poll;
    struct { int poll_count,poll_max_ms; } sample;
} g_window;
struct {
    bool active,input_pending;
    unsigned long input_start;
    long input_total,input_samples,input_peak;
    struct { long input_peak; } period;
} g_netstats;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wsign-compare"
#include "decisions.inc"
#pragma clang diagnostic pop

int main() {
    c_network_session one{7}, two{7};
    c_network_session_manager manager{{nullptr,&one,&two}};
    s_transport_secure_identifier id{7};
    assert(manager.get_session(&id)==&one);
    id.id=9;
    assert(!manager.get_session(&id));

    c_bitstream packet{};
    s_matchmaking_hopper_statistics values{-1,12}, decoded{};
    matchmaking_hopper_statistics_encode_function(&packet,&values,8);
    assert(packet.words[0]==0 && packet.words[1]==13);
    packet.cursor=0;
    assert(matchmaking_hopper_statistics_decode_function(&packet,&decoded,8));
    assert(decoded.total_population==-1 && decoded.hopper_population==12);
    packet.cursor=0; packet.error=true;
    assert(!matchmaking_hopper_statistics_decode_function(&packet,&decoded,8));

    c_network_session_parameter_game_variant v{};
    c_game_variant rule{7}, bad{-1};
    assert(!v.set(&rule));
    v.allowed=true;
    assert(!v.set(&bad) && invalid==1);
    assert(v.set(&rule) && v.set(&rule) && v.updates==1);
    packet={};
    v.encode_update(&packet,&v.m_data);
    assert(packet.cursor==2 && packet.words[0]==1 && packet.words[1]==7);
    s_network_session_parameter_game_variant request{};
    packet.cursor=0;
    assert(v.decode_change_request(&packet,&request) && request.game_variant.value==7);
    packet.cursor=0; packet.words[1]=-1;
    assert(!v.decode_change_request(&packet,&request));
    assert(v.set(nullptr) && v.set(nullptr) && v.updates==2 && !v.m_data.valid);
    packet={};
    assert(v.decode_change_request(&packet,&request) && !request.valid && !request.game_variant.value);

    XUSER_CONTEXT contexts[3]={{12,8}};
    wchar_t text[]=L"test";
    XUSER_PROPERTY properties[4]{};
    properties[0].dwPropertyId=12;
    properties[0].value.string.pwszData=text;
    XSESSION_SEARCHRESULT result{{9},1,2,3,4,3,4,contexts,properties};
    task search{{},{1,&result}}, by_id{{},{0,nullptr}};
    online_session_search_globals={&search,&by_id};
    s_online_search_results output{};
    auto convert=[&](const void *data) { return online_session_build_search_result_from_results_buffer(data,&output); };
    assert(convert((const char *)&search+8) && output.count==1);
    auto &first=output.entries[0];
    assert(first.info.id==9 && first.private_filled==4 && first.context_count==2 && first.property_count==3);
    assert(first.contexts[0].dwValue==1 && first.properties[0].dwPropertyId==2);
    assert(first.properties[0].value.string.pwszData==first.name && first.name[0]==L't');
    assert(convert((const char *)&by_id+8) && !output.count);
    XSESSION_SEARCHRESULT_HEADER too_many{51,nullptr};
    assert(!convert(&too_many));

    game.options={1,0,5};
    assert(campaign_state_simulation_is(5) && !campaign_state_simulation_is(4));
    game.options.game_playback=1;
    assert(!campaign_state_simulation_is(5));
    assert(relay_flags(0)==1 && relay_flags(1)==4 && !relay_flags(2) && relay_flags(3)==1);
    assert(!relay_flags(-1) && !relay_flags(4));

    g_window.active=g_netstats.active=true;
    now=10; simulation_netstats_input_poll();
    now=15; simulation_netstats_input_poll();
    now=23; simulation_netstats_input_submit();
    now=31; simulation_netstats_input_submit();
    assert(g_netstats.input_samples==1 && g_netstats.input_total==8 && g_netstats.input_peak==8);
    assert(g_window.sample.poll_count==1 && g_window.sample.poll_max_ms==8);
    std::puts("Sessions, variants, population, search, campaign filters and input timing passed");
}
