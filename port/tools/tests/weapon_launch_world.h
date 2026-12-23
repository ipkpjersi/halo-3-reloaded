// Inputs and observations at the boundaries of weapon_barrel_create_projectiles.
struct real_matrix4x3 { real_point3d position; real_vector3d forward, up; };
struct object_marker { real_matrix4x3 matrix; };
struct object_placement_data {
    long definition, owner, flags;
    s_damage_owner source;
    real_point3d position;
    real_vector3d forward, up, linear_velocity;
};
struct s_damage_data {
    long flags, object_index, location;
    real_point3d position, origin;
    float scale[1];
    real_vector3d cone_direction;
    unsigned char reporting_info;
    s_damage_owner damage_owner;
};
struct weapons_create_projectile {
    long definition_index, parent_unit_index, weapon_index, collision_object, collision_node;
    real_point3d collision_position;
    struct { long m_storage; } flags;
    float damage_scale;
    short shot_id;
    s_projectile_targeting_data targeting_data;
};
struct projectile_definition {
    unsigned char reporting_type;
    long targeting_flags;
    struct { int count; } conical_distribution;
    float initial_velocity;
} projectile_def;
#ifdef REPLAY_HANDS
projectile_definition other_projectile_def;
#endif
struct vehicle_definition { unsigned long flags; } vehicle_def;
struct cache_file_tag_instance { void *definition; } global_tag_instances[12];
struct actor_datum { long combat_aim_mode; } actor;
int actor_data;
template<class T> T *datum_get(int,long) { return &actor; }
// Match the direct and flat views read in the launch loop.
struct weapons_unit_datum_flat_view {
    object_datum object;
    long player_index, actor_index, gunner_object_index, parent_seat_index;
    decltype(unit_datum::unit.current_weapon_set) current_weapon_set;
    long weapon_object_indices[4];
    short current_weapon_index, secondary_weapon_index, current_weapon_indices[2];
#ifdef REPLAY_HANDS
    unsigned char dual_error_ticks[2];
#endif
    s_aim_assist_targeting_result targeting;
};
static_assert(sizeof(weapons_unit_datum_flat_view)==sizeof(unit_datum));
using e_object_type = unsigned long;
struct { struct { int simulation_type, game_mode; } options; } simulation, *game_globals = &simulation;
template<class T,int N> struct c_static_array {
    T data[N];
    int get_count() const { return N; }
    auto get_elements() { return data; }
};
auto &weapons_create_result_at(c_static_array<s_simulation_action_projectile_fire_result,16> *a,long i) {
    assert(i>=0 && i<16);
    return a->data[i];
}
struct Launch {
    int markers=1, notices=0, attempts=0, spawned=0, updates=0, replicated=0, events=0, results=0;
    int areas=0, cone_calls=0, aim_calls=0;
    bool fail=false, queued=false, secondary=false, return_seed=false;
    bool block_crate=false, aim_ok=true, adjust_position=false;
    float cone_min=0, cone_max=0;
    real_vector3d motion{}, early{};
    object_placement_data placements[40]{};
    weapons_create_projectile projectiles[40]{};
    // Read these at the call boundary, before the weapon resumes.
    struct { short shot_id; float damage_scale; } initial[40]{};
    bool has_seed[40]{};
    unsigned short seeds[40]{};
    s_simulation_action_projectile_fire_result reported[16]{};
} launch;

weapon_definition *weapon_definition_get(long index) {
    if (index==10) return &def;
    if (index==11) return reinterpret_cast<weapon_definition *>(&world.unit_def);
    assert(index>=20 && index<=23);
#ifdef REPLAY_HANDS
    if (index==21) return reinterpret_cast<weapon_definition *>(&other_projectile_def);
#endif
    return reinterpret_cast<weapon_definition *>(&projectile_def);
}
auto tls_game_globals() { return game_globals; }
bool game_is_predicted() { return simulation.options.simulation_type==4; }
bool game_is_distributed() { return simulation.options.simulation_type==4 || simulation.options.simulation_type==5; }
bool weapons_create_unit_is_dual_wielding(long) { return world.paired; }
unsigned char weapons_create_reporting_info(unsigned char type, unsigned char mods) { return (type<<2)|mods; }
#ifdef TRIGGER_TO_SCORE
struct player_datum {
    struct { unsigned short identifier=0xffff; unsigned char flags=0; long time=0; } shots[8];
} shooters[3];
struct s_game_engine_globals { unsigned short next_shot_identifier; } identifiers, *game_engine_globals=&identifiers;
auto game_engine_get() { return game_engine_globals; }
long game_time_get() { return ticks.time; }
player_datum *notifications_player_get(long i) { assert(i==1 || i==2); return shooters+i; }
short game_engine_notify_shot_fired(long,unsigned char);
#else
short game_engine_notify_shot_fired(long player, unsigned char) {
    assert(player==6);
    return 100 + ++launch.notices;
}
#endif
short object_get_markers_by_string_id(long,long name,object_marker *markers,int capacity) {
    ++world.calls;
    world.last_barrel = name-202;
    assert(launch.markers>0 && launch.markers<=capacity);
    for (int i=0; i<launch.markers; ++i)
        markers[i].matrix = {{float(i),0,0},{1,0,0},{0,0,1}};
    return short(launch.markers);
}
void damage_compute_damage_owner_from_object_index(long i,s_damage_owner *d) { d->index=i; }
void object_placement_data_new(object_placement_data *p,long d,long i,s_damage_owner *source) {
    *p = {};
    p->definition=d;
    p->owner=i;
    p->source=*source;
}
long object_new(object_placement_data *p) {
    ++launch.attempts;
    if (launch.fail) return NONE;
    int n=launch.spawned++;
    assert(n<40);
    launch.placements[n]=*p;
    auto &obj=launch.projectiles[n];
    obj.definition_index=p->definition;
    obj.flags.m_storage=2;
    obj.weapon_index=obj.parent_unit_index=NONE;
    world.headers[first_object+n]={&obj,5};
    return first_object+n;
}
void simulation_action_object_create(long) { ++launch.replicated; }
bool simulation_query_object_placement(...) { return !launch.block_crate; }
void projectile_initial_update(long id,bool valid,unsigned short seed_in,bool *valid_out,unsigned short *seed_out) {
    int n=int(id-first_object);
    assert(n>=0 && n<launch.spawned);
    ++launch.updates;
    const auto &shot=launch.projectiles[n];
    launch.initial[n]={shot.shot_id,shot.damage_scale};
    launch.has_seed[n]=valid;
    launch.seeds[n]=seed_in;
    *valid_out=launch.return_seed;
    *seed_out=short(700+n);
}
void simulation_action_weapon_fire(long,short,bool secondary,s_simulation_action_projectile_fire_result *results,
                                   long count,bool queue) {
    ++launch.events;
    launch.queued=queue;
    launch.secondary=secondary;
    assert(count>=0 && count<=16);
    launch.results=count;
    for (int i=0; i<count; ++i) launch.reported[i]=results[i];
}
void damage_data_new(s_damage_data *data,long) { *data={}; }
void area_of_effect_cause_damage(...) { ++launch.areas; }
IGNORE(object_get_location)

// Deterministic aiming and geometry services. Input vectors stay on simple axes.
constexpr float k_real_epsilon=.0001f, weapons_create_degrees_to_radians=.017453292f;
real_point3d origin{}, *global_origin3d=&origin;
real_vector3d zero{}, *global_zero_vector3d=&zero;
#define VALID_INDEX(i,n) ((i)>=0 && (i)<(n))
#define TLS_RANDOM_SEED tls_random_seed()
#ifndef _WIN32
unsigned long _rotl(unsigned long value,int shift) { assert(!shift); return value; }
#endif
float cosine(float v) { return std::cos(v); }
float sine(float v) { return std::sin(v); }
float dot_product3d(const real_vector3d *a,const real_vector3d *b) { return a->i*b->i+a->j*b->j+a->k*b->k; }
float magnitude3d(const real_vector3d *a) { return std::sqrt(dot_product3d(a,a)); }
void scale_vector3d(const real_vector3d *a,float s,real_vector3d *r) { *r={a->i*s,a->j*s,a->k*s}; }
void subtract_vectors3d(const real_vector3d *a,const real_vector3d *b,real_vector3d *r) { *r={a->i-b->i,a->j-b->j,a->k-b->k}; }
void add_vectors3d(const real_vector3d *a,const real_vector3d *b,real_vector3d *r) { *r={a->i+b->i,a->j+b->j,a->k+b->k}; }
void vector_from_points3d(const real_point3d *a,const real_point3d *b,real_vector3d *r) { *r={b->x-a->x,b->y-a->y,b->z-a->z}; }
void add_points3d(const real_point3d *a,const real_point3d *b,real_point3d *r) { *r={a->x+b->x,a->y+b->y,a->z+b->z}; }
void scale_point3d(const real_point3d *a,float s,real_point3d *r) { *r={a->x*s,a->y*s,a->z*s}; }
void point_from_line3d(const real_vector3d *a,const real_vector3d *b,float s,real_vector3d *r) {
    *r={a->i+s*b->i,a->j+s*b->j,a->k+s*b->k};
}
real_vector3d *perpendicular3d(const real_vector3d *v,real_vector3d *up) {
#ifdef BR_TRACE
    assert(v->i>.9f);
    *up={-v->k,0,v->i};
#else
    assert(v->k==0);
    *up={0,0,1};
#endif
    return up;
}
void rotate_vector_about_axis(real_vector3d *v,const real_vector3d *axis,float s,float c) {
    assert(axis->k==1);
    *v={v->i*c-v->j*s,v->i*s+v->j*c,0};
}
void unit_adjust_projectile_ray(long,real_point3d *,real_vector3d *,real_vector3d *v,real_point3d *,bool,bool,bool) {
    *v=launch.motion;
}
bool weapons_create_early_mover_velocity(long,real_vector3d *v,real_vector3d *axis) {
    *v=launch.early;
    *axis=up_vector;
    return true;
}
long object_get_root_object(long i) { return i; }
void unit_get_camera_position(long,real_point3d *p) { *p=origin; }
bool collision_find_good_projectile_point(real_point3d *,real_point3d *,real_point3d *out,long,long) {
    *out={9,0,0};
    return launch.adjust_position;
}
void player_aim_projectile(...) { ++launch.aim_calls; }
bool actor_aim_projectile(...) { return launch.aim_ok; }
float projectile_definition_get_velocity_multiplier(...) { return 1; }
float _real_random_range(unsigned long *,float low,float) { return low; }
#ifdef WEAPON_REPLAY
unsigned draw;
void _random_vector_in_cone3d(unsigned long *state,const char *,const char *,int,real_vector3d *,float lower,float upper,real_vector3d *out) {
#ifdef BR_TRACE
    cone::sample(state,lower,upper,out->i,out->j,out->k);
#else
    (void)state;
    // Fixed planar sample to compare cone bounds and carry a non-axial
    // placement into the scene. This is not the game's cone distribution.
    draw=1664525u*draw+1013904223u;
    float angle=lower+(upper-lower)*float(draw>>8)/16777216.f;
    *out={std::cos(angle),std::sin(angle),0};
#endif
#else
void _random_vector_in_cone3d(unsigned long *,const char *,const char *,int,real_vector3d *,float lower,float upper,real_vector3d *) {
#endif
    ++launch.cone_calls;
    launch.cone_min=lower;
    launch.cone_max=upper;
}
UNEXPECTED(matrix4x3_inverse)
UNEXPECTED(matrix4x3_transform_point)

// PC tracing is disabled. Keep the launch body and its conditional compilation intact.
#define PD_ADD(...) ((void)0)
#define PD_EVENT(...) ((void)0)
#define HITREG_TRACE(...) ((void)0)
namespace hit_registration {
bool tracing(int) { return false; }
bool precision_round(int) { return false; }
}
namespace hit_evidence {
bool port_hit_player(long) { return false; }
struct fire { int weapon,owner,user,player,barrel,kind,create,force,predicted; float error; };
struct launch {
    int weapon,owner,user,player,kind,zoom,motion,skip,target;
    float position[3],aim[3],forward[3],velocity[3],error,spread,scale;
};
UNEXPECTED(record)
}
int port_config_current_multiplayer_motion() { return 0; }
long player_get_first_output_user(...) { return NONE; }
