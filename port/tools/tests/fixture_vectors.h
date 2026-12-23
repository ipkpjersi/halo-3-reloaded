// Small Euclidean math stand-ins for the vehicle and collision fixtures.
struct real_vector2d { float i, j; };
struct real_vector3d { float i, j, k; };
struct real_point3d { float x, y, z; };
struct real_quaternion { real_vector3d v; float w; };
struct real_matrix3x3 { real_vector3d up; };
struct real_matrix4x3 { real_matrix3x3 rotation; real_point3d position; };

float magnitude2d(const real_vector2d *v) { return std::hypot(v->i, v->j); }
float dot_product3d(const real_vector3d *a, const real_vector3d *b) {
    return a->i*b->i + a->j*b->j + a->k*b->k;
}
float magnitude_squared3d(const real_vector3d *v) { return dot_product3d(v, v); }
void scale_vector3d(const real_vector3d *a, float s, real_vector3d *out) {
    *out = {a->i*s, a->j*s, a->k*s};
}
float normalize3d(real_vector3d *v) {
    float d = sqrtf(magnitude_squared3d(v));
    if (d) scale_vector3d(v, 1/d, v);
    return d;
}
void point_from_line3d(const real_vector3d *a, const real_vector3d *b, float t, real_vector3d *out) {
    *out = {a->i+t*b->i, a->j+t*b->j, a->k+t*b->k};
}
void add_vectors3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    point_from_line3d(a,b,1,out);
}
void subtract_vectors3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    point_from_line3d(a,b,-1,out);
}
void vector_from_points3d(const real_point3d *a, const real_point3d *b, real_vector3d *out) {
    *out = {b->x-a->x,b->y-a->y,b->z-a->z};
}
void cross_product3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *out) {
    *out = {a->j*b->k-a->k*b->j, a->k*b->i-a->i*b->k, a->i*b->j-a->j*b->i};
}
