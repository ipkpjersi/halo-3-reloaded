// graphicslibxbox/render_lights.obj: from the records 0x16c2a0 0x179480 0x45c490 0x45c4c0 0x45c9b0 0x45ca80 0x45cb08 0x45d018 0x45d248 0x45d2d8 0x45d440 0x45d5b8 0x45d708
// @flags /TP /O2 /Oc
#include "memory/data.h"
#include "memory/datum_index.h"
#include "cutscene/cinematic_new_globals_types.h"
#include "visibility/visible_items_types.h"
#include "visibility/visible_items.h"
#include "objects/light_globals.h"
#include "render/render_object_storage.h"
#include "render/render_simple_lights.h"
#include "render/render_object_globals_types.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "cutscene/cinematic_globals_types.h"
#include "rasterizer/rasterizer_main_globals.h"
#include "tag_files/tag_types.h"
#include <xtl.h>
#include <d3dx9math.h>
#include <string.h>
#include <math.h>
#include "math/matrix_math.h"
#include "math/color_math.h"
#include "objects/object_header.h"
#include "objects/lights.h"
#include "render/render.h"
#include "render/render_lights.h"
#include "render/render_structure.h"
#include "visibility/visibility_projection_types.h"
#include "render_methods/render_method_definitions.h"
#include "objects/light_intermediate_geometry_types.h"
#include "objects/light_geometry_types.h"
#include "cache/cache_files.h"
#include "rasterizer/rasterizer_render_globals_types.h"
#include "visibility/visibility_collection_types.h"
#include "render/render_occlusions.h"
#include "rasterizer/rasterizer.h"
#include "render/render_camera_types.h"
#include "render/object_renderer.h"
#include "render/structure_renderer.h"
#include "objects/light_datum.h"
#include "render/render_view.h"
#include "render/views/world_view_types.h"
#include "render/views/lightmap_shadows_view.h"
#include "objects/light_definitions.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_globals.h"
#include "render/render_structure_globals_types.h"
#include "camera/cinematic_scene_types.h"
#include "render/views/player_view_types.h"
#include "render/render_structure_lighting.h"
#include "render/render_view_stack_globals.h"

// @address 0x1894f8 ?submit_light_draw_list_to_shader@c_lights_view@@SAXPBMJ@Z
// @address 0x473900 ?render_setup@c_lights_view@@UAAXXZ
// @address 0x473e98 ?setup_clip_planes@c_lights_view@@QAAXXZ
// @address 0x4742c0 insert_light_priority
// @address 0x474438 add_simple_light_callback
// @address 0x474588 lights_view_submit_single_expensive_light


// @address 0x1621e8 ?set_scissor_rect@c_rasterizer@@SAXPBTrectangle2d@@@Z

class c_lights_view;
typedef char render_lights_count_offset[(sizeof(void *) != 4 || ((offsetof(c_lights_view, m_simple_light_count) == 0x1034))) ? 1 : -1];
typedef char render_lights_single_offset[(sizeof(void *) != 4 || ((offsetof(c_lights_view, m_local_light) == 0x1038))) ? 1 : -1];
typedef char render_m_simple_lights_list_offset[(sizeof(void *) != 4 || ((offsetof(c_lights_view, m_simple_lights) == 0x1088))) ? 1 : -1];


static __forceinline float render_lights_cos(float angle) { return (float)cos((double)angle); }
static __forceinline float render_lights_pow(float base,float exponent) { return (float)pow((double)base,(double)exponent); }
extern "C" {
// @address 0x7e9740 k_render_light_clip_plane_normals
const real_vector3d k_render_light_clip_plane_normals[6] = {
    { 1.0f, 0.0f, 0.0f },
    { -1.0f, 0.0f, 0.0f },
    { 0.0f, 1.0f, 0.0f },
    { 0.0f, -1.0f, 0.0f },
    { 0.0f, 0.0f, 1.0f },
    { 0.0f, 0.0f, -1.0f },
};
// @address 0x7e9788 k_render_light_clip_plane_distances
const float k_render_light_clip_plane_distances[6] = { 0.0f, -1.0f, 0.0f, -1.0f, 0.0f, -1.0f };
}

__forceinline real_vector3d *render_lights_transform_normal(const real_matrix4x3 *m,const real_vector3d *n,real_vector3d *out) {
 float i=n->i,j=n->j,k=n->k;
 out->i=i*m->forward.i+j*m->left.i+k*m->up.i;
 out->j=i*m->forward.j+j*m->left.j+k*m->up.j;
 out->k=i*m->forward.k+j*m->left.k+k*m->up.k;
 return out;
}
__forceinline real_plane3d *render_lights_transform_plane(const real_matrix4x3 *m,const real_plane3d *p,real_plane3d *out) {
 render_lights_transform_normal(m,&p->normal,&out->normal);
 out->distance=m->scale*p->distance+dot_product3d(&m->position,&out->normal);
 return out;
}

void c_lights_view::submit_light_draw_list_to_shader(const float *light_array,long light_count) {
    int light_counts[4]={light_count,0,5,0};
    c_rasterizer::get_device()->SetPixelShaderConstantI(0,light_counts,1);
    float light_count_float[4];
    light_count_float[0]=light_count_float[1]=light_count_float[2]=light_count_float[3]=(float)light_count;
    c_rasterizer::get_device()->SetPixelShaderConstantF(17,light_count_float,1);
    if(light_count>0) c_rasterizer::get_device()->SetPixelShaderConstantF(18,light_array,80);
}

void c_lights_view::render_setup() {
    rectangle2d bounds;
    bounds.y0 = 0;
    bounds.x0 = 0;
    bounds.x1 = (short)shadow_res_x;
    bounds.y1 = (short)shadow_res_y;
    rectangle2d scissor = bounds;
    rectangle2d viewport = bounds;
    c_rasterizer::set_viewport(viewport, 0.0f, 1.0f);
    g_rasterizer_last_rectangles.viewport = bounds;
    c_rasterizer::set_scissor_rect(&scissor);
    g_rasterizer_last_rectangles.scissor = bounds;
}

void c_lights_view::setup_clip_planes(void) {
 c_rasterizer::get_device()->SetRenderState(D3DRS_CLIPPLANEENABLE,63);
 D3DXMATRIX player_matrix;
 memcpy(&player_matrix,&c_player_view::get_global_player_view()->get_rasterizer_projection()->projection_matrix,sizeof(player_matrix));
 D3DXMatrixTranspose(&player_matrix, &player_matrix);
 D3DXMatrixInverse(&player_matrix, 0, &player_matrix);
 const render_projection *rasterizer=&rasterizer_projection;
 D3DXMATRIX gel_matrix;
 memcpy(&gel_matrix,texture_projection_matrix,sizeof(gel_matrix));
 D3DXMatrixInverse(&gel_matrix, 0, &gel_matrix);
 D3DXMatrixTranspose(&gel_matrix, &gel_matrix);
 D3DXMatrixInverse(&gel_matrix, 0, &gel_matrix);
 for(long plane_index=0;plane_index<6;plane_index++) {
  real_plane3d clip;
  clip.normal=k_render_light_clip_plane_normals[plane_index]; clip.distance=-k_render_light_clip_plane_distances[plane_index];
  real_plane3d transformed,world,player,final_plane;
  D3DXPlaneTransform((D3DXPLANE *)&transformed, (const D3DXPLANE *)&clip,
      &gel_matrix);
  transformed.distance=-transformed.distance;
  render_lights_transform_plane(&rasterizer->view_to_world,&transformed,&world);
  render_lights_transform_plane(&c_player_view::get_global_player_view()->get_rasterizer_projection()->world_to_view,&world,&player);
  player.distance=-player.distance;
  D3DXPlaneTransform((D3DXPLANE *)&final_plane, (const D3DXPLANE *)&player,
      &player_matrix);
  c_rasterizer::get_device()->SetClipPlane(plane_index,(const float*)&final_plane);
 }
}

// @address 0x4740c8 render_cpu_light_callback
extern "C" void render_cpu_light_callback(long light_index, long player_window_index, float light_intensity_scale, c_lights_view *light_view) {
 light_geometry geometry;
 if (light_build_render_geometry(light_index, &geometry)) {
  c_visible_items::push_marker();
  light_view->compute_visibility(light_index, &geometry);
  light_view->submit_visibility_and_render(light_index, light_intensity_scale, &geometry);
  c_rasterizer::clear_sampler_textures(0xffff);
  c_visible_items::pop_marker();
 }
}

// @address 0x474158 ?initialize_simple_light@c_lights_view@@SAXPAUs_simple_light@@Treal_point3d@@Treal_rgb_color@@MMTreal_vector3d@@MMM@Z
void c_lights_view::initialize_simple_light(s_simple_light *simple_light, real_point3d position, real_rgb_color color, float intensity, float max_dist,
    real_vector3d direction, float cone_angle_radians, float cone_smoothness, float sphere_percentage)
{
 simple_light->m_position=position;
 simple_light->m_light_source_size=intensity;
 simple_light->m_inv_direction.i=-direction.i;
 simple_light->m_inv_direction.j=-direction.j;
 simple_light->m_inv_direction.k=-direction.k;
 simple_light->m_sphere=sphere_percentage;
 real_rgb_color_scale(&color,1.0f/(intensity>0.000001f ? intensity : 0.000001f),&simple_light->m_color);
 simple_light->m_cone_smooth=cone_smoothness;
 float radius_squared=max_dist*max_dist;
 if(cone_angle_radians<0.0001f) {
  simple_light->m_cone_scale=0.0f;
  simple_light->m_cone_offset=1.0f;
 } else {
  float cosine=render_lights_cos(cone_angle_radians/2.0f);
  simple_light->m_cone_scale=render_lights_pow(1.0f-sphere_percentage,1.0f/cone_smoothness)/(1.0f-cosine);
  simple_light->m_cone_offset=-simple_light->m_cone_scale*cosine;
 }
 simple_light->m_distance_scale=intensity*(intensity+radius_squared)/radius_squared;
 simple_light->m_distance_offset=-intensity/radius_squared;
 simple_light->m_bounding_radius2=radius_squared;
}

// match: 0x4742c0: __restrict on items keeps the carried values[] element in fr13 across shift-loop iterations (spills to fr0 + reorders stores without it)
extern "C" int insert_light_priority(int item,float value,float * values,int *__restrict items,int *count) {
 int list_count=*count;
 int insert_index=-1;
 if(list_count<16) {
  insert_index=list_count;
  *count=list_count+1;
 } else if(values[list_count-1]<value) {
  insert_index=list_count-1;
 }
 if(insert_index!=-1) {
  for(;insert_index>0;insert_index--) {
   if(values[insert_index-1]>=value) break;
   values[insert_index]=values[insert_index-1];
   items[insert_index]=items[insert_index-1];
  }
  values[insert_index]=value;
  items[insert_index]=item;
 }
 return insert_index;
}

static const float render_lights_half = 0.5f;
static const float render_lights_zero = 0.0f;
static const float render_lights_one = 1.0f;
static const float render_lights_five = 5.0f;
extern "C" void add_simple_light_callback(int light_index, int player_window_index, float light_intensity_scale, void *light_view)
{
    c_lights_view *state = static_cast<c_lights_view *>(light_view);
    light_datum *datum = datum_get<light_datum>(light_data, light_index);
    real_rgb_color color;
    color.red = datum->color.red * light_intensity_scale;
    color.green = datum->color.green * light_intensity_scale;
    color.blue = datum->color.blue * light_intensity_scale;
    const light_definition *definition = (const light_definition *)global_tag_instances[datum_index_to_absolute_index(datum->definition_index)].definition;

    float diffuse;
    if (definition->geometry_type == _light_type_spherical) diffuse = render_lights_one;
    else diffuse = definition->light_angular_ambient;
    float exponent = definition->light_angular_smoothness;
    float angle = definition->field_of_view;
    float radius = definition->maximum_distance;
    int count = state->m_simple_light_count;
    float intensity = definition->light_distance_diffusion;
    real_vector3d direction = datum->forward;
    real_point3d position = datum->position;
    if (count < 16) {
        if (radius <= render_lights_zero) radius = render_lights_five;
        if (angle <= render_lights_zero) angle = render_lights_half;
        if (exponent <= render_lights_zero) exponent = render_lights_one;
        state->m_simple_light_count = count + 1;
        c_lights_view::initialize_simple_light(&state->m_simple_lights[count], position, color, intensity, radius, direction, angle, exponent,
            diffuse);
    }
}

extern "C" void lights_view_submit_single_expensive_light(c_lights_view *state, real_point3d position, real_rgb_color color, float intensity,
    float max_dist, real_vector3d direction, float cone_angle_radians, float cone_smoothness, float sphere_percentage)
{
 if(max_dist<=0.0f) max_dist=5.0f;
 if(cone_angle_radians<=0.0f) cone_angle_radians=0.5f;
 if(cone_smoothness<=0.0f) cone_smoothness=1.0f;
 s_simple_light *light=&state->m_local_light;
 c_lights_view::initialize_simple_light(light,position,color,intensity,max_dist,direction,cone_angle_radians,cone_smoothness,sphere_percentage);
 c_lights_view::submit_light_draw_list_to_shader((const float *)light,1);
}


// @address 0x473310 ?render_submit_visibility@c_lights_view@@UAAXXZ
void c_lights_view::render_submit_visibility()
{
  ::c_structure_renderer::submit_visibility(0);
  ::c_object_renderer::submit_visibility(0);
}

#if !defined(_XBOX) || defined(__clang__)
// GAME-CHANGES F118: the Xbox c_lightmap_shadows_view vtable 0x82000e30 slot 3 is 0x17c680, which submits the objects
// in pass 6; 0x45c490 (pass 0) is c_lights_view's slot 3, where the Xbox build places this symbol.
void c_lightmap_shadows_view::render_submit_visibility()
{
  ::c_structure_renderer::submit_visibility(0);
  ::c_object_renderer::submit_visibility(FLAG(_submit_visibility_treat_active_camo_as_opaque) | FLAG(_submit_visibility_ignore_lighting));
}
#else
// @address 0x473310 ?render_submit_visibility@c_lightmap_shadows_view@@UAAXXZ
void c_lightmap_shadows_view::render_submit_visibility()
{
  ::c_structure_renderer::submit_visibility(0);
  ::c_object_renderer::submit_visibility(0);
}
#endif


// match: 0x473340: tuned against the old cross_product3d (one more local, i); 1 word differs without it
static __forceinline real_vector3d *render_lights_cross_product3d(const real_vector3d *a, const real_vector3d *b, real_vector3d *result)
{
    float i = a->j * b->k - a->k * b->j;
    float k = a->i * b->j - a->j * b->i;
    float j = a->k * b->i - a->i * b->k;
    result->i = i;
    result->j = j;
    result->k = k;
    return result;
}

// @address 0x473340 ?setup_shadow_camera_and_projection@c_lights_view@@QAA_NPAUlight_state@@PAUlight_geometry@@JJ@Z
bool c_lights_view::setup_shadow_camera_and_projection(light_state *light, light_geometry *geometry, long shadow_resolution_x, long shadow_resolution_y)
{
    c_lights_view *view = this;
    render_projection *projection = &view->rasterizer_projection;
    render_camera *camera = &view->rasterizer_camera;
    bool result = false;
    if (geometry->field_of_view < 3.1414928f && (short)geometry->geometry_type != _light_type_spherical)
    {
    float zoom;
    float aspect = 1.0f / geometry->intermediate.frustum.inverse_aspect;
    view->shadow_res_x = shadow_resolution_x; view->shadow_res_y = shadow_resolution_y;
    view->light_near_width = geometry->frustum_near_width;
    view->light_near_height = geometry->intermediate.frustum.inverse_aspect * geometry->frustum_near_width;
    view->light_orthogonal = geometry->field_of_view < 0.0001f;
    float distance = 0.0f;
    if (!view->light_orthogonal) { zoom = 1.0f / (float)tan(geometry->field_of_view * 0.5f); distance = 0.5f * view->light_near_width * zoom; }
    real_vector3d right, up, direction;
    render_lights_cross_product3d(&light->forward, &light->up, &right);
    render_lights_cross_product3d(&right, &light->forward, &up);
    negate_vector3d(&light->forward, &direction);
    normalize3d(&right); normalize3d(&up); normalize3d(&direction);
    projection->view_to_world.forward = right; projection->view_to_world.left = up; projection->view_to_world.up = direction;
    point_from_line3d(&light->position, &light->forward, -distance, &projection->view_to_world.position);
    projection->view_to_world.scale = 1.0f;
    matrix4x3_inverse(&projection->view_to_world, &projection->world_to_view);
    camera->position = projection->view_to_world.position; camera->forward = light->forward; camera->up = light->up;
    memset(projection->projection_matrix, 0, sizeof(projection->projection_matrix));
    real_vector3d transformed;
    matrix4x3_transform_vector(&projection->world_to_view, &geometry->intermediate.frustum.skew, &transformed);
    float x = -transformed.i / transformed.k;
    float y = -transformed.j / transformed.k;
    if (view->light_orthogonal) {
        float near_plane = 0.0f;
        float far_distance = geometry->intermediate.frustum.cutoff_distance;
        float factor = 2.0f / view->light_near_width, scaled = factor * aspect;
        view->light_near_depth = near_plane; view->light_far_depth = far_distance;
        projection->projection_matrix[0][0] = factor;
        projection->projection_matrix[1][1] = scaled;
        projection->projection_matrix[2][0] = factor * x;
        projection->projection_matrix[2][1] = scaled * y;
        projection->projection_matrix[3][0] = (float)(-1.0 / (float)shadow_resolution_x);
        projection->projection_matrix[3][1] = (float)(1.0 / (float)shadow_resolution_y);
        projection->projection_matrix[2][2] = -1.0f / (far_distance - near_plane);
        projection->projection_matrix[3][2] = near_plane / (far_distance - near_plane);
        projection->projection_matrix[3][3] = 1.0f;
        memcpy(view->texture_projection_matrix, projection->projection_matrix, sizeof(view->texture_projection_matrix));
        view->texture_projection_matrix[0] *= 0.5f; view->texture_projection_matrix[5] *= -0.5f;
        view->texture_projection_matrix[8] *= 0.5f; view->texture_projection_matrix[9] *= -0.5f;
        view->texture_projection_matrix[12] = 0.5f; view->texture_projection_matrix[13] = 0.5f;
    } else {
        float xscale = zoom;
        float factor = xscale * aspect;
        float far_plane = geometry->intermediate.frustum.cutoff_distance + distance;
        float near_plane = MAX(distance, far_plane * 0.01f);
        float dx = x * xscale, dy = factor * y;
        view->light_near_depth = near_plane; view->light_far_depth = far_plane;
        projection->projection_matrix[2][3] = -1.0f; projection->projection_matrix[0][0] = xscale;
            projection->projection_matrix[1][1] = factor;
        projection->projection_matrix[3][0] = dx*distance; projection->projection_matrix[3][1] = dy*distance;
        projection->projection_matrix[2][2] = -(far_plane/(far_plane-near_plane));
            projection->projection_matrix[3][2] = -(near_plane*far_plane/(far_plane-near_plane));
        projection->projection_matrix[2][0] = 1.0f/(float)shadow_resolution_x + dx; projection->projection_matrix[2][1] = dy - 1.0f/(float)shadow_resolution_y;
        memcpy(view->texture_projection_matrix, projection->projection_matrix, sizeof(view->texture_projection_matrix));
        view->texture_projection_matrix[0] *= 0.5f; view->texture_projection_matrix[5] *= -0.5f;
        view->texture_projection_matrix[8] = dx*0.5f - 0.5f; view->texture_projection_matrix[9] = dy*-0.5f - 0.5f;
        view->texture_projection_matrix[12] = dx*distance*0.5f; view->texture_projection_matrix[13] = dy*distance*-0.5f;
    }
    memcpy(&view->m_render_camera, camera, sizeof(view->m_render_camera));
    memcpy(&view->m_render_projection, projection, sizeof(view->m_render_projection));
    result = true;
    }
    return result;
}


static __forceinline c_visibility_collection *render_lights_get_global_camera_collection()
{ return (c_visibility_collection *)&g_visibility_globals.collection_input; }
static __forceinline void render_lights_compute_collection(c_visibility_collection collection,
    const visibility_projection *projections, long count,
    const real_point3d *center, float radius, long region_index, s_cluster_reference cluster, long option0, long option1)
{
    collection.compute(_visibility_collection_type_light, 0, projections, count, center, radius, region_index, cluster, option0, option1);
    c_visibility_collection::postprocess_filter_unlight_non_visible_items();
}

// @address 0x473830 ?compute_visibility@c_lights_view@@QAAXJPAUlight_geometry@@@Z
void c_lights_view::compute_visibility(long light_index, light_geometry *geometry)
{
    light_datum *light = datum_get<light_datum>(light_data, light_index);
    light_build_visibility_projections(&light->forward, &light->up, geometry, visibility_projections, &projection_count);
    c_visibility_collection *camera_collection = render_lights_get_global_camera_collection();
    s_visibility_input input;
    render_lights_compute_collection(c_visibility_collection(&input), visibility_projections, projection_count,
        &light->bounding_center, light->bounding_radius,
        camera_collection->get_input()->visible_items_marker_index, light->location.cluster_reference, camera_collection->get_input()->user_index,
            camera_collection->get_input()->player_window_index);
}

// @address 0x233de8 ?compute_visibility@c_lights_view@@UAAXXZ
void c_lights_view::compute_visibility()
{
}

extern "C" {
// @address 0x750e68 c_lights_view::g_gel_bitmap_index
long c_lights_view::g_gel_bitmap_index = -1;
// @address 0x83f770 g_view_stack
}
static __forceinline void render_lights_push_structure_marker()
{
    g_render_structure_globals.marker_index++;
    g_render_structure_globals.cluster_markers[g_render_structure_globals.marker_index] = g_render_structure_globals.render_cluster_part_count;
    g_render_structure_globals.instance_markers[g_render_structure_globals.marker_index] = g_render_structure_globals.render_instance_part_count;
}
static __forceinline void render_lights_push_object_marker()
{
    s_render_object_globals *globals = g_render_object_globals;
    long *marker_depth = &globals->marker_index;
    (*marker_depth)++;
    globals->object_render_context_starting_index[*marker_depth] = globals->object_render_context_count;
    globals->context_mesh_part_starting_index[*marker_depth] = globals->total_context_mesh_part_count;
}
// match: 0x473988, 0x17c318: calling the shared cinematic_in_progress() lets the optimizer merge the repeated tests (-36B, -28B)
static __forceinline bool render_lights_cinematic_in_progress()
{
    bool result = false;
    if (cinematic_globals)
        result = cinematic_globals->cinematic_in_progress;
    return result;
}

// @address 0x473988 ?submit_visibility_and_render@c_lights_view@@QAAXJMPAUlight_geometry@@@Z
void c_lights_view::submit_visibility_and_render(long light_index, float light_intensity_scale, light_geometry *geometry)
{
    light_datum *light = datum_get<light_datum>(light_data, light_index);
    const light_definition *definition = (const light_definition *)global_tag_instances[datum_index_to_absolute_index(light->definition_index)].definition;
    long target = c_rasterizer::render_globals.k_shadow_resolution;
#if !defined(_XBOX) || defined(__clang__)
    // The shader softens a light's shadow over a fixed number of texels, so a map sharper than the Xbox's 512 gives
    // hard edges. Cutscenes are lit for the soft ones, on faces above all: keep the Xbox's size there, in a corner of
    // the larger map.
    const long full_target = target;
    if (render_lights_cinematic_in_progress())
        target = MIN(target, 512);
    const float map_share = (float)target / (float)full_target;
#endif
    if (!setup_shadow_camera_and_projection(&light->state, geometry, target, target))
        return;

    c_lights_view *state = this;
#if !defined(_XBOX) || defined(__clang__)
    for (long row = 0; row < 4; row++) {
        state->texture_projection_matrix[row * 4] *= map_share;
        state->texture_projection_matrix[row * 4 + 1] *= map_share;
    }
#endif
    render_lights_push_structure_marker();
    render_lights_push_object_marker();
    render_submit_visibility();
    D3DDevice_FlushHiZStencil(c_rasterizer::get_device(), (D3DFHZS_FLUSHTYPE)1);
    bool shadows = (definition->flags & FLAG(_light_definition_shadow_casting_bit)) != 0 && (short)geometry->geometry_type != _light_type_spherical;
    if (shadows) {
        c_view::begin(this);
        render_setup_window((const render_camera *)&state->rasterizer_camera, (const render_projection *)&state->rasterizer_projection);
#if !defined(_XBOX) || defined(__clang__)
        rasterizer_setup_targets_shadow_generate(1, target, target);
#else
        rasterizer_setup_targets_shadow_generate(1, c_rasterizer::render_globals.k_shadow_resolution, c_rasterizer::render_globals.k_shadow_resolution);
#endif
        c_object_renderer::render_shadows_generate(c_rasterizer::_z_buffer_mode_shadow_generate_dynamic_lights);
        structure_renderer_render_shadows_generate(c_rasterizer::_z_buffer_mode_shadow_generate_dynamic_lights);
        c_rasterizer::resolve_surface(c_rasterizer::_surface_shadow_1, 4, 0, 0, 0);
        rasterizer_setup_targets_dynamic_light(state->render_target0, state->render_target1, state->depth_stencil);
        c_view::end();
    } else {
        rasterizer_setup_targets_dynamic_light(state->render_target0, state->render_target1, state->depth_stencil);
    }
    D3DDevice_FlushHiZStencil(c_rasterizer::get_device(), (D3DFHZS_FLUSHTYPE)1);
    rasterizer_setup_targets_dynamic_light(state->render_target0, state->render_target1, state->depth_stencil);
    if (c_rasterizer::g_current_alpha_blend_mode != c_rasterizer::_alpha_blend_additive) {
        c_rasterizer::g_current_alpha_blend_mode = c_rasterizer::_alpha_blend_additive;
        D3DDevice *device = c_rasterizer::get_device();
        D3DDevice_SetRenderState_AlphaBlendEnable(device, 1);
        D3DDevice_SetRenderState_BlendOp(device, 0);
        D3DDevice_SetRenderState_SrcBlend(device, 1);
        D3DDevice_SetRenderState_DestBlend(device, 1);
    }
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_shadow_apply);
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);

    real_rgb_color color;
    color.red = light->color.red * light_intensity_scale;
    color.green = light->color.green * light_intensity_scale;
    color.blue = light->color.blue * light_intensity_scale;
    lights_view_submit_single_expensive_light(this, geometry->origin, color, definition->light_distance_diffusion,
        geometry->cutoff_distance, geometry->intermediate.frustum.skew,
        geometry->field_of_view, definition->light_angular_smoothness, definition->light_angular_ambient);
    setup_clip_planes();
    float combined[4][4];
    combine_projection_and_view_matrix(&state->rasterizer_projection.world_to_view, (const float (*)[4])state->texture_projection_matrix,
        &combined[0][0]);
    c_rasterizer::set_vertex_shader_constant(240, 4, (const real_vector4d *)combined);
    c_rasterizer::set_pixel_shader_constant(1, 1, (const real_vector4d *)&combined[2]);

    real_vector4d direction;
    direction.i = -light->forward.i;
    direction.j = -light->forward.j;
    direction.k = -light->forward.k;
    normalize3d(&direction.xyz);
    float width = state->light_near_width / (float)state->shadow_res_x;
    float height = state->light_near_height / (float)state->shadow_res_y;
    float depth_scale = state->light_orthogonal ? 1.0f : state->light_near_depth;
    direction.l = sqrtf(height * height + width * width) * 0.5f / (state->light_far_depth - state->light_near_depth) / depth_scale;
    c_rasterizer::set_pixel_shader_constant(2, 1, &direction);
    real_vector4d gel_transform;
    gel_transform.i = gel_transform.j = 1.0f;
#if !defined(_XBOX) || defined(__clang__)
    gel_transform.i = gel_transform.j = 1.0f / map_share; // the light's pattern still covers all of it
#endif
    gel_transform.k = light->gel_translation_u;
    gel_transform.l = light->gel_translation_v;
    c_rasterizer::set_pixel_shader_constant(5, 1, &gel_transform);
    c_lights_view::g_gel_bitmap_index = definition->gel_bitmap_index;
    BOOL has_shadows = shadows != false;
    D3DDevice_SetPixelShaderConstantB(c_rasterizer::get_device(), 13, &has_shadows, 1);
    structure_renderer_render_lights((e_entry_point)(render_lights_cinematic_in_progress() ? _entry_point_dynamic_lighting_cinematic : _entry_point_dynamic_lighting));
    c_object_renderer::render_lights((e_entry_point)(render_lights_cinematic_in_progress() ? _entry_point_dynamic_lighting_cinematic : _entry_point_dynamic_lighting));
    D3DDevice_SetRenderState_ClipPlaneEnable(c_rasterizer::get_device(), 0);
    c_lights_view::g_gel_bitmap_index = -1;
    c_structure_renderer::pop_marker();
    c_object_renderer::pop_marker();
    c_rasterizer::begin_high_quality_blend();
}

struct light_datum;
// @address 0x17c318 ?fade_and_process_highest_priority_visible_lights@c_lights_view@@QAAXJJJEEMP6AXHHMPAX@Z@Z
void c_lights_view::fade_and_process_highest_priority_visible_lights(long user_index, long player_window_index, long desired_light_count, unsigned char cpu_lights,
    unsigned char gpu_lights, float global_light_intensity_scale, void (*process_light_callback)(int, int, float, void *))
{
    int count = 0;
    float values[16];
    memset(values, 0, sizeof(values));
    int items[16];
    long first_index = c_visible_items::get_light_starting_index();
    long last_index = c_visible_items::m_items.lights.m_count;
    for (long i = first_index; i < last_index; ++i) {
        int id = c_visible_items::m_items.lights.data[i];
        light_datum *light = datum_get<light_datum>(light_data, id);
        const light_definition *definition = (const light_definition *)global_tag_instances[datum_index_to_absolute_index(light->definition_index)].definition;
        bool static_light = (definition->flags & 1) != 0;
        bool render = (static_light && cpu_lights) || (!static_light && gpu_lights);
        if (render) {
            s_nondeterministic_light_data *entry = &g_nondeterministic_light_data[datum_index_to_absolute_index(id)];
            if (light_adjust_position_from_attachment_last_minute((light_datum *)light,
                c_player_view::get_global_player_view()->get_rasterizer_camera())) {
                if (definition->flags & FLAG(_light_definition_never_priority_cull_bit)) {
                    process_light_callback(id, player_window_index, entry->distance_fade * entry->distance_fade * global_light_intensity_scale, this);
                    --desired_light_count;
                } else if (insert_light_priority(id, entry->priority, values, items, &count) == -1) {
                    entry->window[player_window_index].fade = 0;
                    entry->window[player_window_index].fade_out_pause_frames = 60;
                }
            }
        }
    }
    if (render_lights_cinematic_in_progress()) {
        if (render_lights_cinematic_in_progress() && cinematic_new_globals && cinematic_new_globals->cinematic_tag_index != -1 &&
            ((const s_cinematic_scene *)global_tag_instances[datum_index_to_absolute_index(cinematic_new_globals->cinematic_tag_index)].definition)->type == 0)
        {
            for (int i = 0; i < count; ++i) {
                s_nondeterministic_light_data::s_player_window *state =
                    &g_nondeterministic_light_data[datum_index_to_absolute_index(items[i])].window[player_window_index];
                state->fade_out_pause_frames = 0;
                state->fade = 255;
                process_light_callback(items[i], player_window_index, global_light_intensity_scale, this);
            }
            return;
        }
    }
    float threshold = 0.0f;
    if (count > desired_light_count)
        threshold = values[MIN(MAX(desired_light_count, 0), count - 1)] + 0.01f;
    for (int i = 0; i < count; ++i) {
        float value = values[i];
        s_nondeterministic_light_data *entry = &g_nondeterministic_light_data[datum_index_to_absolute_index(items[i])];
        s_nondeterministic_light_data::s_player_window *player = &entry->window[player_window_index];
        if (!(value < threshold) && desired_light_count > 0) {
            if (player->fade_out_pause_frames)
                player->fade_out_pause_frames--;
            else {
                long increased = player->fade + 1;
                if (increased > 255)
                    increased = 255;
                player->fade = increased;
            }
        } else {
            int decrement = (int)(36.0f - value * 2.0f);
            player->fade = MAX(player->fade - MAX(decrement, 1), 0);
            if (player->fade < 100)
                player->fade_out_pause_frames = 60;
        }
        unsigned long amount = player->fade;
        if (amount) {
            if (amount > 100)
                amount = 100;
            float factor = entry->distance_fade * (float)(long)amount * 0.01f;
            process_light_callback(items[i], player_window_index, factor * factor * global_light_intensity_scale, this);
        }
    }
}

// @address 0x8e6738 ?x_current_player_view@c_player_view@@1PAV1@A
// @address 0x83f590 g_rasterizer_last_rectangles
