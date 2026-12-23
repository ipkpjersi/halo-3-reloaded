// Damage-side services for a small set of explicit area candidates.
// Resolve cover with the same finite patches used in the projectile sweep.
namespace blast {
#define MAX(a,b) ((a)>(b)?(a):(b))
#define OBJECT_GET(i,type,mask) (static_cast<type *>(object_get_and_verify_type(i,mask)))
using s_damage_object_datum=s_projectile_object_datum;
using vehicle_datum=s_projectile_object_datum;
using player_datum=struct player_data_entry { long unit_index; };
using e_game_team=long;
struct s_scenery_object { unsigned long flags; };
struct unit_definition : s_object_definition {};
struct s_equipment_definition { long flags; };
struct s_damage_best_choice { long object_index; float weight; };
struct s_area_of_effect_object { float distance_squared; long object_index; bool low_priority; };
struct s_damage_effect_definition {
    long effect_flags;
    struct { float lower,upper; } radius;
    float aoe_spike_radius,shake_radius,emp_radius,ai_stun_radius;
    struct {
        unsigned long flags;
        float dmg_outer_cone_angle,dmg_inner_cone_angle,aoe_core_radius;
        struct { float lower,upper; } damage_upper_bound;
    } damage;
};
struct State {
    s_damage_effect_definition effect;
    unit_definition unit;
    long candidates[10],count,lines;
} state;
struct { float minimum_radius; } g_havok_constants{.01f};
unsigned char inactive, *g_breakable_surface_globals=&inactive;
constexpr float k_damage_cone_epsilon=.0001f;
constexpr s_collision_test_flags k_collision_test_visibility{3,0},k_collision_test_visibility_first_person{4,0};
void *tag_get(long group,long) {
    if (group=='jpt!') return &state.effect;
    if (group=='unit' || group=='obje') return &state.unit;
    std::abort();
}
void object_get_bounding_sphere(long i,real_point3d *q,float *radius) {
    *q=scene.objects[i].position;
    *radius=scene.objects[i].bounding_radius;
}
void object_get_center_of_mass(long i,real_point3d *q) { *q=scene.objects[i].position; }
float distance_squared3d(const real_point3d *a,const real_point3d *b) {
    real_vector3d delta;
    return magnitude_squared3d(vector_from_points3d(a,b,&delta));
}
bool point_in_sphere(const real_point3d *a,const real_point3d *b,float r) { return distance_squared3d(a,b)<=r*r; }
long objects_in_sphere(int,unsigned long,const s_location *,const real_point3d *q,float r,long *out,long capacity) {
    int n=0;
    for (int j=0;j<state.count;++j) {
        long i=state.candidates[j];
        if (point_in_sphere(q,&scene.objects[i].position,r+scene.objects[i].bounding_radius)) {
            assert(n<capacity);
            out[n++]=i;
        }
    }
    return n;
}
bool collision_test_line(s_collision_test_flags flags,const real_point3d *from,const real_point3d *to,
                         long first,long second,collision_result *hit) {
    ++state.lines;
    real_vector3d v;
    vector_from_points3d(from,to,&v);
    return ::collision_test_vector(flags,false,from,&v,first,second,NONE,hit);
}
bool game_team_is_enemy(long a,long b) { return a!=b; }
bool object_has_hidden_flag(long) { return false; }
bool game_uses_predicted_simulation() { return game.options.game_simulation==4; }
long damage_player_index_from_unit(long i) { return scene.objects[i].unit.player_index; }
long damage_player_index_from_unit_index(long i) { return damage_player_index_from_unit(i); }
long object_get_ultimate_parent(long i) { return i; }
long inl_object_get_ultimate_parent(long i) { return i; }
float equipment_active_fraction(long) { return 0; }
auto object_get_damage_info(long) { return &scene.shield; }
auto damage_owner_unknown() { return &p.damage_owner; }
bool area_effect_infection_form_damage(...) { return false; }
bool vehicle_has_passengers(...) { return false; }
float arccosine(float x) { return std::acos(x); }
void player_effect_start(...) {}
bool damage_proximity_find_nearest(...) { std::abort(); }
bool calculate_closest_point_and_normal_on_havok_component(...) { std::abort(); }
bool object_test_vector(...) { std::abort(); }
UNEXPECTED(breakable_surface_damage_area_of_effect)
struct real_rectangle3d { float z0,z1; };
struct c_havok_component { bool calculate_physics_bounding_box(...) { std::abort(); } };
void *damage_component_get(long) { std::abort(); }
struct c_havok_contact_point_iterator {
    c_havok_contact_point_iterator(long,bool) { std::abort(); }
    bool valid() const { std::abort(); }
};
template<class T> struct c_data_iterator {
    void begin(long) {}
    bool next() { return false; }
    T *get_datum() { std::abort(); }
};
}
