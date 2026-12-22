// The event records above are from the checkout. The following world uses
// object slots 1=owner, 2=weapon, 3=target and 4=optional gunner.
constexpr long NONE=-1;
enum e_simulation_event_type { _simulation_event_type_weapon_fire };
enum e_simulation_node_space_encoding_type {
    _simulation_node_space_encoding_type_object, _simulation_node_space_encoding_type_world
};
enum { _weapon_barrel_tracks_target=13 };
struct s_weapon_barrel_definition {
    short prediction_type;
    unsigned char damage_reporting_type;
    struct Flags { unsigned long bits; bool test(int i) const { return (bits>>i)&1; } };
    union { unsigned long flags; Flags barrel_flags; };
};
struct weapon_definition { long barrel_count; s_weapon_barrel_definition barrels[2]; } definition;
struct weapon_datum {
    long definition_index,tracked_object_index,tracked_model_target_index;
    struct { bool owner_relation; long unit_object_index; struct { long definition_index; } object; } item;
} weapon;
struct unit_datum {
    struct { long damage_flags; struct { long type; long get_type() { return type; } } identifier; } object;
    struct {
        long gunner_object_index,driver_object_index,player_index,actor_index;
        long current_weapon_indices[2],weapon_object_indices[4];
        s_aim_assist_targeting_result targeting;
        real_vector3d aiming_vector;
    } unit;
} owner, gunner;
struct real_matrix4x3 { float dx; };
struct object_datum { struct { long size,offset; } node_matrices; real_matrix4x3 nodes[1]; } target;
struct s_object_header { int object_type; void *datum; } headers[5];
struct s_data_array { s_object_header *data; } storage{headers}, *object_header_data=&storage;
struct Tag { weapon_definition *definition; } global_tag_instances[1]={{&definition}};
struct game_options { int game_simulation,simulation_type,game_mode; };
struct game_globals_storage { game_options options; } game;
struct Time { int time; } clock_data;
struct Config { struct { long delay_msec; } event_relevance[1]; } g_network_configuration{{{17}}};
struct Identity { real_vector3d forward; } k_real_math_identity_matrix_storage;
struct Player { int machine_index; } player;
struct Cases {
    bool cooperative,local,ready,maximum,missing_ref,lost_target;
    long inventory;
} input;
struct Observations {
    int queued,sent,interrupts,checks,debits,recovery,delays,errors,dispatches,facing,effects,queue_reports;
    long reference,delay,forced,count,unit,object;
    unsigned long mask;
    bool predicted;
    float x;
    s_simulation_weapon_fire_event_data event;
    s_predicted_weapon_fire_data hints[4];
    hit_evidence::queue report;
} seen;
int PM_QUEUE_REJECTIONS;
#define PD_ADD(metric,n) ((metric)+=(n))
#define PD_EVENT(...) ((void)0)
#define csmemset memset
bool hit_evidence::port_hit_player(int) { return true; }
void hit_evidence::port_hit_write(const header *h,const void *p) {
    assert(h->event==8);
    seen.report=*static_cast<const queue *>(p);
    ++seen.queue_reports;
}
game_globals_storage *tls_game_globals() { return &game; }
Time *tls_game_time_globals() { return &clock_data; }
s_data_array *tls_object_header_data() { return &storage; }
namespace game_simulation {
    int game_simulation_get() { return game.options.game_simulation; }
    bool game_is_predicted() { return game_simulation_get()==4; }
}
bool game_is_authoritative() { return !game_simulation::game_is_predicted(); }
bool game_is_cooperative() { return input.cooperative; }
bool player_is_on_local_machine(long i) { return i==6 && input.local; }
Player *player_get(long i) { assert(i==6); return &player; }
long simulation_game_events_machine_identifier(long i) { return i; }
long datum_index_to_absolute_index(long i) { assert(i>=0 && i<5); return i; }
s_object_header *object_header_get(long i) { return headers+datum_index_to_absolute_index(i); }
void *object_get_and_verify_type(long i,unsigned long) { return object_header_get(i)->datum; }
void *tag_get(long,long) { return &definition; }
long weapon_get_owner_unit_inventory_index(long) { return input.inventory; }
long vehicle_get_ultimate_parent(long i) { return i; }
long simulation_object_get_predictive_entity_internal(long i,bool) { return i==3 ? 103 : NONE; }
long simulation_object_get_authoritative_entity_internal(long i,bool) { return i==3 ? 203 : NONE; }
long simulation_entity_get_gamestate_index(long i) { return input.lost_target ? NONE : 10+i%100; }
long simulation_gamestate_entity_get_object_index(long i) { return i>=11 && i<=14 ? i-10 : NONE; }
void simulation_game_build_predicted_aim_assist(const s_aim_assist_targeting_result *a,s_player_predicted_aim_assist *p) {
    p->target=a->target_object_index;
}
void simulation_game_reconstruct_predicted_aim_assist(const s_player_predicted_aim_assist *p,s_aim_assist_targeting_result *a) {
    a->target_object_index=p->target;
}
void simulation_event_build_entity_reference_indices(long n,const long *references,long *indices,long cap) {
    assert(n==1 && cap==2);
    indices[0]=input.missing_ref ? NONE : 100+references[0];
}
struct c_simulation_event_handler {
    void send_event(e_simulation_event_type,long n,long *ref,unsigned long mask,long size,const void *payload,long time) {
        assert(n==1 && size==sizeof(seen.event));
        seen.sent++; seen.reference=ref[0]; seen.mask=mask; seen.delay=time;
        seen.event=*static_cast<const s_simulation_weapon_fire_event_data *>(payload);
    }
};
struct Distributed { c_simulation_event_handler event_handler; } distributed;
struct Watcher { long get_machine_index_by_identifier(long i) { return i; } } watcher;
struct c_simulation_world {
    int m_world_type;
    Distributed *m_distributed_world;
    Watcher *m_watcher;
    bool is_distributed() { return m_world_type==7 || m_world_type==8; }
} world;
c_simulation_world *simulation_game_events_get_world() { return &world; }
void simulation_queue_event_insert(e_simulation_event_type,long n,long *ref,long size,void *payload) {
    assert(n==1 && size==sizeof(seen.event));
    seen.queued++; seen.reference=ref[0];
    seen.event=*static_cast<s_simulation_weapon_fire_event_data *>(payload);
}

template<class T,int N> struct c_static_array {
    T entries[N];
    T &operator[](int i) { assert(i>=0 && i<N); return entries[i]; }
    T *get_elements() { return entries; }
};
struct c_simulation_weapon_fire_event_definition {
    void prepare_event_data_for_gameworld(long,void *);
    bool apply_game_event(long,const long *,long,const void *);
} receiver;
const s_weapon_barrel_definition *simulation_game_weapons_fire_barrel_definition_get(weapon_definition *d,long i) {
    return &d->barrels[i];
}
void matrix4x3_transform_point(const real_matrix4x3 *m,const real_point3d *p,real_point3d *out) {
    *out=*p; out->x+=m->dx;
}
void unit_set_facing(long u,const real_vector3d *,const real_vector3d *) { seen.unit=u; ++seen.facing; }
void weapon_interrupt_reload_and_clear_timer(long,int,bool) { ++seen.interrupts; }
bool weapon_barrel_is_ready_to_fire(long,short,long *,long *,long *,long *,long *) { ++seen.checks; return input.ready; }
void weapon_barrel_fire(long,short,bool predicted) { ++seen.debits; seen.predicted=predicted; }
bool simulation_game_weapons_barrel_has_maximum_shots(long,short) { return input.maximum; }
void weapon_barrel_recover(long,short,bool) { ++seen.recovery; }
void simulation_game_weapons_barrel_set_recovery_delay(long,short) { ++seen.delays; }
void weapon_barrel_add_fire_error(long,long) { ++seen.errors; }
void weapon_fire_barrels(long i,s_predicted_weapon_fire_data *data,long count,bool replay,long forced) {
    assert(i==2 && replay && count>=0 && count<=4);
    ++seen.dispatches; seen.forced=forced; seen.count=count;
    for (int j=0;j<count;++j) seen.hints[j]=data[j];
}

struct c_simulation_projectile_impact_effect_event_definition {
    bool apply_game_event(long,const long *,long,const void *);
} surface_effect;
struct c_simulation_projectile_object_impact_effect_event_definition {
    bool apply_game_event(long,const long *,long,const void *);
} object_effect;
struct c_global_material_type { long m_index; };
bool tag_try_and_get_unsafe(long,long i) { return i==0; }
c_global_material_type simulation_game_projectiles_material_from_index(long i) { return {i==7 ? 7 : NONE}; }
real_matrix4x3 *simulation_game_projectiles_object_node_matrices(long i,long *n) {
    assert(i==3); *n=1; return target.nodes;
}
void projectile_create_scaled_impact_effect(long,float,float,const real_vector3d *,const real_point3d *p,
        const real_vector3d *,c_global_material_type,bool attached,long i,long,bool,bool) {
    assert(attached==(i==3)); ++seen.effects; seen.x=p->x; seen.object=i;
}
