// Isolated tag, memory, listener and object data. No game assets.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <initializer_list>
#define __assume(x) assert(x)
void *released;
void radfree(void *p) { released = p; }
struct s_memory_pool { unsigned bytes; };
bool memory_pool_block_allocate(s_memory_pool *pool, void **p, unsigned bytes) {
    pool->bytes = bytes;
    *p = pool;
    return true;
}
void memory_pool_block_free(s_memory_pool *pool, void **p) {
    assert(*p == pool);
    pool->bytes = 0;
}

struct real_point3d { float x,y,z; };
struct real_vector3d { float i,j,k; };
float distance_squared3d(real_point3d *a, real_point3d *b) {
    float x=a->x-b->x, y=a->y-b->y, z=a->z-b->z;
    return x*x+y*y+z*z;
}
float distance3d(real_point3d *a, real_point3d *b) { return sqrtf(distance_squared3d(a,b)); }

struct ref { long index; };
struct block { long size,offset; };
struct real_matrix4x3 { float data[12]; };
struct object_datum {
    long definition,component,flags;
    block regions,nodes;
    char region_data[36];
    real_matrix4x3 matrix;
} obj;
struct s_object_material_definition { ref model; } definition;
struct s_model_definition { long physics_model_index; } model;
struct s_physics_model_definition {} physics;
struct s_physics_model_instance {
    long object_index,component_index,model_index,physics_model_index;
    real_matrix4x3 world_matrix;
    s_model_definition *model;
    s_physics_model_definition *physics_model;
    char *regions;
    real_matrix4x3 *node_matrices;
};
object_datum *object_get(long) { return &obj; }
void object_get_world_matrix(long,real_matrix4x3 *out) { out->data[0]=42; }
struct s_render_geometry { struct { long count; } meshes; };
struct structure_bsp { long import_info_checksum; s_render_geometry render_geometry; } bsp;
struct scenario_structure_bsp_reference { ref structure_bsp; } link_bsp;
struct scenario { struct { void *address; } structure_bsps; ref lightmap; } scene;
struct s_scenario_lightmap_bsp_data {
    long structure_checksum;
    s_render_geometry render_geometry;
    ref coefficients_bitmap,dominant_light_bitmap;
} lightmap;
bool loaded;
s_scenario_lightmap_bsp_data *scenario_lightmap_find_bsp(long, long) { return loaded ? &lightmap : nullptr; }
void *tag_get(int type, long) {
    switch (type) {
        case 'obje': return &definition;
        case 'hlmt': return &model;
        case 'phmo': return &physics;
        case 'scnr': return &scene;
        case 'sbsp': return &bsp;
        default: assert(false); return nullptr;
    }
}
template<class T> struct entries {
    T data[3]; short used;
    short count() const { return used; }
    const T &operator[](long index) const { assert(index>=0 && index<used); return data[index]; }
};
struct s_text_value_pair { long value; };
struct s_object_property_definition { long name; entries<s_text_value_pair> values; };
struct s_object_properties_tag_block_definition { entries<s_object_property_definition> properties; } props;
auto get_sandbox_object_property_values() { return &props; }
struct weapon_first_person_interface_definition {};
struct interfaces { long count; weapon_first_person_interface_definition items[2]; };
struct weapon_definition { interfaces first_person_interfaces; };
const void *tag_block_get_element_with_size(const interfaces *p,long i,size_t size) {
    assert(i<p->count && size==sizeof(p->items[0]));
    return &p->items[i];
}
using X3DAUDIO_VECTOR = real_point3d;
struct X3DAUDIO_LISTENER { X3DAUDIO_VECTOR OrientFront, OrientTop, Position, Velocity; };
struct s_platform_sound_listener { real_vector3d forward,up; real_point3d position; real_vector3d velocity; };
template<class A,class B,int N> struct c_flags {
    A mask;
    bool test(int i) const { return mask & (1u<<i); }
};
using flags4 = c_flags<unsigned long,unsigned long,4>;
struct c_xenon_audio_voice_manager {
    flags4 listener_flags;
    X3DAUDIO_LISTENER listeners[4];
    void update_listeners(const s_platform_sound_listener *,flags4);
} g_xaudio_voice_manager;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "decisions.inc"
#pragma clang diagnostic pop

int main() {
    s_memory_pool pool{};
    s_zlib_memory memory{&pool};
    void *p=blam_zlib_malloc(&memory,3,11);
    assert(p==&pool && pool.bytes==33);
    blam_zlib_free(&memory,p);
    assert(!pool.bytes);
    BinkAudioDecompressClose(&memory);
    assert(released==&memory);

    real_point3d points[8]={{-2,0,0},{2,0,0}}, center{};
    float radius=0;
    geometry_compute_points_minimum_bounding_sphere(points,8,&center,&radius);
    assert(center.x==0 && radius==2);
    points[2]={0,3,0};
    geometry_compute_points_minimum_bounding_sphere(points,8,&center,&radius);
    assert(center.y==0 && radius==3);

    s_physics_model_instance instance{};
    definition.model.index=-1;
    assert(!physics_model_instance_new(&instance,1));
    definition.model.index=3;
    model.physics_model_index=-1;
    assert(!physics_model_instance_new(&instance,1));
    model.physics_model_index=4;
    obj.regions={36,offsetof(object_datum,region_data)};
    obj.nodes={sizeof(real_matrix4x3),offsetof(object_datum,matrix)};
    obj.flags=1<<11;
    assert(physics_model_instance_new(&instance,1));
    assert(instance.regions==obj.region_data+16 && instance.node_matrices==&obj.matrix);
    assert(instance.world_matrix.data[0]==42 && instance.physics_model==&physics);
    obj.flags=0;
    assert(physics_model_instance_new(&instance,1) && instance.regions==obj.region_data+24);

    scene.structure_bsps.address=&link_bsp;
    auto baked=[] { return scenario_structure_bsp_get_render_geometry(0,0)==&lightmap.render_geometry; };
    assert(!baked());
    loaded=true;
    assert(baked());
    for (long *field : {&scene.lightmap.index,&lightmap.coefficients_bitmap.index,
                        &lightmap.dominant_light_bitmap.index,&lightmap.structure_checksum,
                        &lightmap.render_geometry.meshes.count}) {
        *field=-1;
        assert(!baked() && scenario_structure_bsp_get_render_geometry(0,0)==&bsp.render_geometry);
        *field=0;
    }
    props.properties.used=1;
    auto &v=props.properties.data[0].values;
    v.used=3;
    v.data[0].value=2; v.data[1].value=7; v.data[2].value=5;
    assert(map_variant_value_pair_get_value_index(0,7L)==1);
    assert(map_variant_value_pair_get_value_index(0,6L)==2);
    assert(map_variant_value_pair_get_value_index(0,1L)==-1);
    assert(map_variant_value_pair_get_integer(0,2)==5);
    assert(map_variant_value_pair_get_value_index(0,8.25f)==12);
    assert(map_variant_value_pair_get_real(0,12)==8.f);
    assert(map_variant_value_pair_get_real(0,-1)==0.f);
    for (int i=-1;i<=101;i++)
        assert(string_id_number(i)==(i<0 || i>100 ? 0 : 312+i));

    weapon_definition weapon{};
    auto lookup=[&](long type) { return weapon_definition_get_first_person_interface_by_character(&weapon,type); };
    auto &fp=weapon.first_person_interfaces;
    assert(!lookup(0));
    fp.count=1;
    assert(lookup(3)==fp.items);
    fp.count=2;
    for (int i=0;i<=5;i++)
        assert(lookup(i)==fp.items+(i==1 || i==3 || i==4));
    s_platform_sound_listener speakers[4]{};
    speakers[0].position.x=5;
    speakers[3].velocity.k=7;
    g_xaudio_voice_manager.update_listeners(speakers,{8});
    assert(g_xaudio_voice_manager.listeners[0].Position.x==0);
    assert(g_xaudio_voice_manager.listeners[3].Velocity.z==7);
    std::puts("World, Forge, weapon, audio and memory checks passed");
}
