// The event records above are from the checkout. The following world uses
// object slots 1=owner, 2=weapon, 3=target and 4=optional gunner.
constexpr long NONE=-1;
enum e_simulation_event_type { _simulation_event_type_weapon_fire,
    _simulation_event_type_projectile_impact_effect, _simulation_event_type_projectile_object_impact_effect };
#include "simulation/simulation_node_space_encoding_types.h"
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
struct object_datum { struct { long size,offset; } node_matrices; real_matrix4x3 nodes[1]; long gamestate_index,definition_index; } target, bullet;
struct s_object_header { int object_type; void *datum; } headers[5];
struct s_data_array { s_object_header *data; } storage{headers}, *object_header_data=&storage;
struct Tag { weapon_definition *definition; } global_tag_instances[1]={{&definition}};
struct game_options { int game_simulation,simulation_type,game_mode; };
struct game_globals_storage { game_options options; } game;
struct Time { int time; } clock_data;
struct Config { struct { long delay_msec; } event_relevance[3]; } g_network_configuration{{{17}}};
struct Identity { real_vector3d forward; } k_real_math_identity_matrix_storage;
struct Player { int machine_index; } player;
struct Cases {
    bool cooperative,local,ready,maximum,missing_ref,lost_target,allocation_failure;
    long inventory;
} input;
struct Observations {
    s_simulation_projectile_impact_effect_event_data surface;
    s_simulation_projectile_object_impact_effect_event_data attached;
    int surface_reports,attached_reports;
    int queued,sent,interrupts,checks,debits,recovery,delays,errors,dispatches,facing,effects,queue_reports;
    long reference,delay,forced,count,unit,object;
    unsigned long mask;
    bool predicted;
    int effect_ids[4], sounds, material_lookups, deterministic;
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
struct EffectTag { long index; };
struct projectile_definition {
    struct { EffectTag material_effects; } object;
    EffectTag detonation_started,object_impact_effect,impact_effect;
} projectile;
void *tag_get(long group,long) { return group ? (void *)&definition : (void *)&projectile; }
long weapon_get_owner_unit_inventory_index(long) { return input.inventory; }
long vehicle_get_ultimate_parent(long i) { return i; }
long simulation_object_get_predictive_entity_internal(long i,bool) { return i==3 ? 103 : NONE; }
long simulation_object_get_authoritative_entity_internal(long i,bool) { return i==3 ? 203 : NONE; }
long simulation_entity_get_gamestate_index(long i) { return input.lost_target && i%100==3 ? NONE : 10+i%100; }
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
struct s_replication_allocation_block;
struct c_simulation_type_collection;
struct c_simulation_event_handler {
    c_simulation_type_collection *m_type_collection;
    void process_incoming_event(long,const long *,long,s_replication_allocation_block *);
    void send_event(e_simulation_event_type type,long n,long *ref,unsigned long mask,long size,const void *payload,long time) {
        if (type==_simulation_event_type_projectile_impact_effect) {
            assert(!n && !ref && size==sizeof(seen.surface));
            ++seen.surface_reports;
            seen.surface=*static_cast<const s_simulation_projectile_impact_effect_event_data *>(payload);
            return;
        }
        if (type==_simulation_event_type_projectile_object_impact_effect) {
            assert(n==1 && ref[0]==103 && size==sizeof(seen.attached));
            ++seen.attached_reports;
            seen.attached=*static_cast<const s_simulation_projectile_object_impact_effect_event_data *>(payload);
            return;
        }
        assert(n==1 && size==sizeof(seen.event));
        seen.sent++; seen.reference=ref[0]; seen.mask=mask; seen.delay=time;
        seen.event=*static_cast<const s_simulation_weapon_fire_event_data *>(payload);
    }
};
struct Distributed { c_simulation_event_handler event_handler; } distributed;
struct Watcher { long get_machine_index_by_identifier(long i) { return i; } } watcher;
struct s_simulation_queue_element;
struct c_simulation_world {
    void simulation_queue_allocate(int,long,s_simulation_queue_element **);
    void simulation_queue_enqueue(s_simulation_queue_element *);
    int m_world_type;
    Distributed *m_distributed_world;
    Watcher *m_watcher;
    bool is_distributed() { return m_world_type==7 || m_world_type==8; }
} world;
c_simulation_world *simulation_game_events_get_world() { return &world; }
template<class T,int N> struct c_static_array {
    T entries[N];
    T &operator[](int i) { assert(i>=0 && i<N); return entries[i]; }
    T *get_elements() { return entries; }
};
struct c_bitstream;
struct c_simulation_weapon_fire_event_definition {
    long number_of_entity_references();
    long payload_size();
    void event_payload_encode(long,const void *,c_bitstream *,bool);
    bool event_payload_decode(long,void *,c_bitstream *,bool);
    void prepare_event_data_for_gameworld(long,void *);
    bool apply_game_event(long,const long *,long,const void *);
} receiver;
const s_weapon_barrel_definition *simulation_game_weapons_fire_barrel_definition_get(weapon_definition *d,long i) {
    return &d->barrels[i];
}
void matrix4x3_transform_point(const real_matrix4x3 *m,const real_point3d *p,real_point3d *out) {
    *out=*p; out->x+=m->dx;
#ifdef BR_TRACE
    out->y+=node_y;
    out->z+=node_z;
#endif
}
void unit_set_facing(long u,const real_vector3d *,const real_vector3d *) { seen.unit=u; ++seen.facing; }
#ifdef WEAPON_REPLAY
#include "weapon_receiver.h"
#else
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
#endif

struct c_simulation_projectile_impact_effect_event_definition {
    bool apply_game_event(long,const long *,long,const void *);
} surface_effect;
struct c_simulation_projectile_object_impact_effect_event_definition {
    bool apply_game_event(long,const long *,long,const void *);
} object_effect;
struct c_global_material_type { long m_index; };
bool tag_try_and_get_unsafe(long,long i) { return i==0; }
struct Materials { int material_count; } materials{8}, *global_game_globals=&materials;
object_datum *simulation_game_projectiles_object_datum(long i) { assert(i==3); return &target; }
enum { _effect_creation_node_bit, _effect_creation_deterministic_bit, _effect_type_impact,
       _effect_type_attach, _sweetener_size_small };
struct s_location {};
struct s_effect_vector {};
struct s_effect_creation_data {
    struct Flags {
        int value;
        void clear() { value=0; }
        void set(int i,bool b) { assert(b); value|=1<<i; }
    } m_flags;
    long structure_bsp_index,node_index,effect_vector_count,definition_index;
    float scale_a,scale_b;
    s_effect_vector *effect_vectors;
};
struct Sound { real_point3d position; int rotation; real_vector3d velocity; };
struct s_projectile_sound_data { Sound sound; s_location location; };
real_vector3d zero{}, *global_zero_vector3d=&zero;
const c_global_material_type k_global_material_type_invalid{NONE};
void scenario_location_from_point(s_location *,const real_point3d *p) { seen.x=p->x; }
void build_common_effect_vectors(const real_point3d *,const real_vector3d *,const real_vector3d *,s_effect_vector *) {}
void effect_creation_data_initialize(s_effect_creation_data *d) { *d={}; }
void material_effect_find_effects(bool,const real_point3d *,long,c_global_material_type,c_global_material_type,
                                  bool,int,int,long *ids) {
    ++seen.material_lookups; ids[0]=60; ids[3]=61; ids[5]=62;
}
void effect_new_from_creation_data(s_effect_creation_data *d) {
    assert(d->effect_vector_count==7 && seen.effects<4);
    seen.object=(d->m_flags.value&1) ? d->structure_bsp_index : NONE;
    seen.deterministic+=(d->m_flags.value>>1)&1;
    seen.effect_ids[seen.effects++]=d->definition_index;
}
void projectiles_impact_sound_rotation(int *,const real_vector3d *) {}
void unattached_impulse_sound_new(long id,Sound *,float) { assert(id==60); ++seen.sounds; }

struct collision_result {
    long type,object_index,node_index;
    struct { real_vector3d n; } plane;
    c_global_material_type global_material;
    real_point3d point;
};
real_matrix4x3 *object_get_node_matrices(long i,long *count) { assert(i==3); *count=1; return target.nodes; }
void matrix4x3_inverse(const real_matrix4x3 *m,real_matrix4x3 *out) { out->dx=-m->dx; }
c_simulation_world *simulation_game_action_get_world() { return &world; }
