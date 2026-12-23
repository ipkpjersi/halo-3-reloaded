// Scalar substitutes for the vector operations used by calculate_impulse.
// One rigid body per component. Identity inverse inertia. Configurable contacts.
constexpr int k_motion_type_fixed = 1, k_motion_type_keyframed = 2;
constexpr float k_impulse_denominator_epsilon = 0.00001f;
#define __fsqrts sqrtf
struct phys_mat3 {};
struct scalar_value { float v; operator float() const { return v; } };
struct phys_vec4 {
    real_vector3d m_simd_quad;
    void set_zero4() { m_simd_quad = {}; }
    void set_add4(const phys_vec4 &a,const phys_vec4 &b) {
        add_vectors3d(&a.m_simd_quad,&b.m_simd_quad,&m_simd_quad);
    }
    void set_sub4(const phys_vec4 &a,const phys_vec4 &b) {
        subtract_vectors3d(&a.m_simd_quad,&b.m_simd_quad,&m_simd_quad);
    }
    void set_cross(const phys_vec4 &a,const phys_vec4 &b) {
        cross_product3d(&a.m_simd_quad,&b.m_simd_quad,&m_simd_quad);
    }
    void set_mul3(const phys_mat3 &,const phys_vec4 &v) { *this = v; }
    scalar_value dot3(const phys_vec4 &b) const { return {dot_product3d(&m_simd_quad,&b.m_simd_quad)}; }
};
void phys_vec4_from_real_point3d(phys_vec4 *v, const real_point3d *p) { v->m_simd_quad = {p->x,p->y,p->z}; }
void phys_vec4_from_real_vector3d(phys_vec4 *v, const real_vector3d *p) { v->m_simd_quad = *p; }
void add_points3d(real_point3d *a,real_point3d *b,real_point3d *out) {
    *out = {a->x+b->x,a->y+b->y,a->z+b->z};
}
void havok_component_normalize_contact_normal(real_vector3d *v) {
    if (!normalize3d(v)) *v = up_axis;
}
struct phys_rigid_body {
    float inverse_mass = 1;
    int motion = 0;
    phys_vec4 spin{};
    phys_vec4 get_center_of_mass_in_world() { return {}; }
    phys_vec4 get_angular_velocity() { return spin; }
    int get_motion_type() { return motion; }
    void get_inv_inertia_world(phys_mat3 &) {}
    float get_inv_mass() { return inverse_mass; }
} fixed_body{0,k_motion_type_fixed,{}};
auto get_havok_world_fixed_rigid_body() { return &fixed_body; }
struct contact {
    long other;
    real_point3d position;
    real_vector3d normal;
    long get_contact_point_object_index() { return other; }
    auto get_position() { return &position; }
    auto get_normal() { return &normal; }
} contacts[3];
struct c_havok_contact_point_iterator {
    int index = 0;
    c_havok_contact_point_iterator(long id,bool) { assert(id == 0); }
    bool valid() { return index < 3; }
    void next() { ++index; }
    auto get_contact_point_through_reference() { return &contacts[index]; }
};
