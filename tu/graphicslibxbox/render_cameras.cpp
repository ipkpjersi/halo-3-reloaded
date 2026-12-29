// graphicslibxbox/render_cameras.obj: from the records 0x148468 0x148608 0x148950 0x148bc8 0x148c88 0x148ff8 0x1534c0 0x1570a8 0x167268
// @flags /TP /O2 /Oc
#include "render/render_camera_types.h"
#include "render/render_camera_projection.h"
// @address 0x1589c0 ?render_camera_build_viewport_frustum_bounds@@YA_NPBUrender_camera@@PATreal_rectangle2d@@@Z
// @address 0x45dca8 ?rasterizer_get_is_widescreen@@YAPAUXVIDEO_MODE@@XZ

#include "math/real_math.h"
#include "math/matrix_math.h"
#include "objects/object_header.h"
#include "game/game_globals_storage.h"
#include "tag_files/tag_groups.h"
#include <math.h>
#include <string.h>
#include "interface/first_person_weapons.h"
#include "interface/first_person_weapon_runtime_types.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_main.h"
#include "render/render_cameras.h"
#include "render/render_first_person_model_types.h"
#include "../../port/probe/splitscreen_view.h"
#include "../../port/sdk/runtime/port_config.h"
#include "rasterizer/rasterizer_render_globals_types.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "models/model_types.h"
#include "cutscene/cinematic_globals_types.h"
#include "animations/animation_id.h"
#include "game/game_allegiance_data.h"
#include "interface/interface_globals.h"
#include "interface/first_person_weapon_runtime_types.h"
extern "C" {
// 32 view configs: index 0 selects standard aspect, index 1 widescreen.
// @address 0x750bb8 k_interface_splitscreen_view_configs
const s_splitscreen_view_config k_interface_splitscreen_view_configs[2][4][4] = {
    {
        { { 0.0f, 0.0f, 1.0f, 1.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default },
            { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.0f, 0.0f, 1.0f, 0.5f, c_rasterizer::_res_half_width }, { 0.0f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_width },
            { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.0f, 0.0f, 1.0f, 0.5f, c_rasterizer::_res_half_width }, { 0.0f, 0.5f, 0.5f, 1.0f, c_rasterizer::_res_half_size },
            { 0.5f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_size }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.0f, 0.0f, 0.5f, 0.5f, c_rasterizer::_res_half_size }, { 0.5f, 0.0f, 1.0f, 0.5f, c_rasterizer::_res_half_size },
            { 0.0f, 0.5f, 0.5f, 1.0f, c_rasterizer::_res_half_size }, { 0.5f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_size } }
    },
    {
        { { 0.0f, 0.0f, 1.0f, 1.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default },
            { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.125f, 0.0f, 0.875f, 0.5f, c_rasterizer::_res_8_x_3_half_height }, { 0.125f, 0.5f, 0.875f, 1.0f, c_rasterizer::_res_8_x_3_half_height },
            { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.125f, 0.0f, 0.875f, 0.5f, c_rasterizer::_res_8_x_3_half_height }, { 0.0f, 0.5f, 0.5f, 1.0f, c_rasterizer::_res_half_size },
            { 0.5f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_size }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
        { { 0.0f, 0.0f, 0.5f, 0.5f, c_rasterizer::_res_half_size }, { 0.5f, 0.0f, 1.0f, 0.5f, c_rasterizer::_res_half_size },
            { 0.0f, 0.5f, 0.5f, 1.0f, c_rasterizer::_res_half_size }, { 0.5f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_size } }
    }
};
}
// @address 0x258e8 k_observer_default_aspect_ratio

union rectangle2d;
union rectangle2d;
#include "rasterizer/rasterizer.h"
struct render_camera;
#include "rasterizer/rasterizer_video_mode_types.h"


#include "interface/chud_draw_globals.h"
#include "interface/chud/chud_draw_types.h"
#include "render/views/player_view_types.h"

struct render_view_parameters
{
    real_rectangle2d frustum_bounds;
    real_vector2d viewport_size;
    real_vector2d projection_scale;
    real_vector2d projection_offset;
    real_vector2d projection_coefficients;
    real_rectangle2d projection_bounds;
};



static __forceinline void get_fullscreen_render_pixel_bounds(rectangle2d *bounds) {
 bounds->y0 = 0;
 bounds->x0 = 0;
 bounds->x1 = (short)c_rasterizer::render_globals.k_render_resolution_x;
 bounds->y1 = (short)c_rasterizer::render_globals.k_render_resolution_y;
}
// @address 0x1584d8 ?render_view_compute_fullscreen_bounds@@YAXPAUrender_camera@@@Z
void render_view_compute_fullscreen_bounds(struct render_camera * camera) {
 get_fullscreen_render_pixel_bounds(&camera->render_pixel_bounds);
 ::c_rasterizer::get_fullscreen_render_title_safe_pixel_bounds(&camera->render_title_safe_pixel_bounds);
 ::c_rasterizer::get_display_pixel_bounds(&camera->display_pixel_bounds);
 camera->window_pixel_bounds = camera->render_pixel_bounds;
 camera->window_title_safe_pixel_bounds = camera->render_title_safe_pixel_bounds;
}

// match: 0x1589c0: __restrict on camera hoists the enlarge_view load above the frustum_bounds stores (sinks below + recolors r8->r11 without it)
bool render_camera_build_viewport_frustum_bounds(const render_camera * __restrict camera, real_rectangle2d *frustum_bounds)
{
    rectangle2d window_bounds = camera->window_pixel_bounds;
    rectangle2d title_safe_bounds = camera->window_title_safe_pixel_bounds;
    real_point2d scale;
    scale.x = (float)camera->display_pixel_bounds.x1 / (float)camera->render_pixel_bounds.x1;
    scale.y = (float)camera->display_pixel_bounds.y1 / (float)camera->render_pixel_bounds.y1;
    rectangle2d_scale_around_origin(&window_bounds, &scale);
    rectangle2d_scale_around_origin(&title_safe_bounds, &scale);

    float aspect_ratio = (float)(window_bounds.y1 - window_bounds.y0) / (float)(window_bounds.x1 - window_bounds.x0);
    float center_x = (float)(title_safe_bounds.x0 + title_safe_bounds.x1) / 2.0f;
    float center_y = (float)(title_safe_bounds.y0 + title_safe_bounds.y1) / 2.0f;
    float scale_y = 2.0f / (float)(window_bounds.y1 - window_bounds.y0);
    float scale_x = scale_y * aspect_ratio;
    frustum_bounds->x0 = scale_x * ((float)window_bounds.x0 - center_x);
    frustum_bounds->x1 = scale_x * ((float)window_bounds.x1 - center_x);
    frustum_bounds->y0 = scale_y * (center_y - (float)window_bounds.y1);
    frustum_bounds->y1 = scale_y * (center_y - (float)window_bounds.y0);
    if (camera->enlarge_view)
    {
        float width = camera->enlarge_size.x * (frustum_bounds->x1 - frustum_bounds->x0);
        float height = camera->enlarge_size.y * (frustum_bounds->y1 - frustum_bounds->y0);
        float adjusted_center_x = frustum_bounds->x0 + (0.5f + 0.5f * camera->enlarge_center.x) * (frustum_bounds->x1 - frustum_bounds->x0);
        float adjusted_center_y = frustum_bounds->y0 + (0.5f + 0.5f * camera->enlarge_center.y) * (frustum_bounds->y1 - frustum_bounds->y0);
        frustum_bounds->x0 = adjusted_center_x - 0.5f * width;
        frustum_bounds->x1 = adjusted_center_x + 0.5f * width;
        frustum_bounds->y0 = adjusted_center_y - 0.5f * height;
        frustum_bounds->y1 = adjusted_center_y + 0.5f * height;
    }
    return true;
}

// Scale interface bounds for the Xenon scaler.
// @address 0x158c38 rectangle2d_scale_around_origin
// match: 0x158c38: __restrict on scale pins the scale.x/scale.y loads above the bounds stores (short-convert chain recolors + reorders without it)
extern "C" void rectangle2d_scale_around_origin(rectangle2d *in_out, const real_point2d * __restrict scale)
{
    in_out->x0 = (short)((float)in_out->x0 * scale->x);
    in_out->y0 = (short)((float)in_out->y0 * scale->y);
    in_out->x1 = (short)((float)in_out->x1 * scale->x);
    in_out->y1 = (short)((float)in_out->y1 * scale->y);
}

// @address 0x167118 render_projection_sphere_diameter_in_pixels
float render_projection_sphere_diameter_in_pixels(const render_projection *projection, const real_point3d *center, float radius)
{
    float depth = projection->world_to_view.forward.k * center->x +
        (projection->world_to_view.up.k * center->z + projection->world_to_view.left.k * center->y) +
        projection->world_to_view.position.z;
    float distance = depth < 0.0f ? -depth : depth;
    if (distance <= 0.1f) distance = 0.1f;
    float scale = projection->world_to_screen_size.j;
    int enabled = 0;
    if (cinematic_globals != 0) enabled = cinematic_globals->cinematic_in_progress;
    if ((unsigned int)(enabled & 255) != 0 && rasterizer_get_is_widescreen()->fIsWideScreen == 0) scale = scale * 1.333f;
    return scale / distance * radius * 2.0f;
}

static __forceinline void render_cameras_calculate_safe_bounds(const rectangle2d *bounds, const rectangle2d *safe, rectangle2d *clipped)
{
    *clipped = *bounds;
    if (bounds->x0 < safe->x0) clipped->x0 = safe->x0;
    if (bounds->x1 > safe->x1) clipped->x1 = safe->x1;
    if (bounds->y0 < safe->y0) clipped->y0 = safe->y0;
    if (bounds->y1 > safe->y1) clipped->y1 = safe->y1;
}
#if !defined(_XBOX) || defined(__clang__)
#include "platform/renderer.h"
#else
extern "C" unsigned int port_vk_render_resolution_scale(void);
#endif

#if !defined(_XBOX) || defined(__clang__)
#include "render/splitscreen_layout_setting.h"
extern "C" unsigned int __cdecl port_config_splitscreen_layout(void);

extern "C" bool splitscreen_side_by_side_wanted(void)
{
    const unsigned int layout = port_config_splitscreen_layout();
    if (layout != 1)
        return layout == 2;
    // auto: 21:9 or wider, but for the pixel or two a "21:9" size may be off
    return rasterizer_get_aspect_ratio() > 21.0f / 9.0f * 0.99f;
}

extern "C" bool splitscreen_side_by_side(long count)
{
    return (count == 2 || count == 3) && rasterizer_render_targets_side_by_side() && splitscreen_side_by_side_wanted();
}

extern "C" bool splitscreen_full_height_view(long count, long screen)
{
    return splitscreen_side_by_side(count) && (count == 2 || screen == 0);
}

// Two players, then three.
static const s_splitscreen_view_config k_splitscreen_side_by_side_view_configs[2][3] = {
    { { 0.0f, 0.0f, 0.5f, 1.0f, c_rasterizer::_res_8_x_3_half_height }, { 0.5f, 0.0f, 1.0f, 1.0f, c_rasterizer::_res_8_x_3_half_height }, { 0.0f, 0.0f, 0.0f, 0.0f, c_rasterizer::_res_default } },
    { { 0.0f, 0.0f, 0.5f, 1.0f, c_rasterizer::_res_8_x_3_half_height }, { 0.5f, 0.0f, 1.0f, 0.5f, c_rasterizer::_res_half_size }, { 0.5f, 0.5f, 1.0f, 1.0f, c_rasterizer::_res_half_size } }
};
#endif

const s_splitscreen_view_config &splitscreen_view_config(bool widescreen, long count, long screen)
{
#if !defined(_XBOX) || defined(__clang__)
    if (screen >= 0 && screen < count && splitscreen_side_by_side(count))
        return k_splitscreen_side_by_side_view_configs[count - 2][screen];
#endif
    if (widescreen && ((count == 2 && screen < 2) || (count == 3 && screen == 0)) &&
        (c_rasterizer::render_globals.k_render_resolution_x != 1152 || c_rasterizer::render_globals.k_render_resolution_y != 640 ||
#if !defined(_XBOX) || defined(__clang__)
            port_renderer_resolution_scale() > 1 || rasterizer_render_targets_side_by_side()))
#else
            port_vk_render_resolution_scale() > 1))
#endif
    {
        // The standard-aspect row also selects the full-width, half-height intermediate render target.
        return k_interface_splitscreen_view_configs[0][count - 1][screen];
    }
    return k_interface_splitscreen_view_configs[widescreen][count - 1][screen];
}

// @address 0x158678 ?render_view_compute_window_bounds@@YAXJJPATrectangle2d@@0@Z
void render_view_compute_window_bounds(long player_window_index, long player_window_count, rectangle2d *out_window_pixel_bounds, rectangle2d *out_window_title_safe_pixel_bounds)
{
    rectangle2d fullscreen_bounds;
    get_fullscreen_render_pixel_bounds(&fullscreen_bounds);
    bool widescreen = rasterizer_get_is_widescreen()->fIsWideScreen != 0;
    const s_splitscreen_view_config *view = &splitscreen_view_config(widescreen, player_window_count, player_window_index);
    long width = fullscreen_bounds.x1 - fullscreen_bounds.x0;
    long height = fullscreen_bounds.y1 - fullscreen_bounds.y0;
    out_window_pixel_bounds->x0 = (short)(view->left * width);
    out_window_pixel_bounds->x1 = (short)(view->right * width);
    out_window_pixel_bounds->y0 = (short)(view->top * height);
    out_window_pixel_bounds->y1 = (short)(view->bottom * height);
    if (player_window_count > 1 && port_config_splitscreen_symmetric_hud())
    {
        // Round 2.5% of the viewport width and 3.5% of its height once for each pair of edges.
        const int dx = ((out_window_pixel_bounds->x1 - out_window_pixel_bounds->x0) + 20) / 40;
        const int dy = (7 * (out_window_pixel_bounds->y1 - out_window_pixel_bounds->y0) + 100) / 200;
        out_window_title_safe_pixel_bounds->x0 = out_window_pixel_bounds->x0 + dx;
        out_window_title_safe_pixel_bounds->x1 = out_window_pixel_bounds->x1 - dx;
        out_window_title_safe_pixel_bounds->y0 = out_window_pixel_bounds->y0 + dy;
        out_window_title_safe_pixel_bounds->y1 = out_window_pixel_bounds->y1 - dy;
        return;
    }
    rectangle2d safe_bounds;
#if !defined(_XBOX) || defined(__clang__)
    // The views of a split screen reach the display's edges, so their margins are the display's, not those of its centred
    // 16:9 frame, which would move the aim point of a view on one side far off its middle.
    rasterizer_get_view_title_safe_pixel_bounds(&safe_bounds, widescreen && player_window_count > 1);
#else
    rasterizer_get_view_title_safe_pixel_bounds(&safe_bounds, widescreen && view->render_target_resolution == c_rasterizer::_res_half_width);
#endif
    render_cameras_calculate_safe_bounds(out_window_pixel_bounds, &safe_bounds, out_window_title_safe_pixel_bounds);
}

// @address 0x8b9318 g_chud_draw_globals
// @rdata 0x8202496c
static const float k_render_cameras_normalize_epsilon = 0.0001f;
static __forceinline void render_cameras_normalize3d(real_vector3d *vector)
{
    float length = sqrtf(vector->i * vector->i + vector->j * vector->j + vector->k * vector->k);
    if (!(fabsf(length) < k_render_cameras_normalize_epsilon))
    {
        float inverse = 1.0f / length;
        vector->i *= inverse;
        vector->j *= inverse;
        vector->k *= inverse;
    }
}
// @address 0x1772d8 ??0c_curved_hud_test@@QAA@XZ
c_curved_hud_test::c_curved_hud_test()
{
    memset(this, 0, sizeof(*this));
    m_source_fov_y = 0.6981317f;
    m_source_aspect = 1.5f;
    m_offset_z = 0.5f;
    if (g_chud_draw_globals.current_curvature_info)
    {
        float amount = g_chud_draw_globals.global_first_person_theta;
        m_source_fov_y = (float)((1.0 - amount) * 0.017453292f + g_chud_draw_globals.current_curvature_info->source_fov_y * amount);
        m_source_aspect = g_chud_draw_globals.current_curvature_info->source_aspect;
        m_offset_z = (float)(g_chud_draw_globals.current_curvature_info->dest_offset_z * amount - (1.0 - amount) * 0.9f);
    }
    m_offset.i = (float)tan(m_source_aspect * m_source_fov_y);
    m_offset.j = (float)tan(m_source_fov_y);
    set_real_vector3d(&m_basis[0].xyz, -m_offset.i, m_offset.j, 1.0f);
    set_real_vector3d(&m_basis[1].xyz, m_offset.i, m_offset.j, 1.0f);
    set_real_vector3d(&m_basis[2].xyz, m_offset.i, -m_offset.j, 1.0f);
    set_real_vector3d(&m_basis[3].xyz, -m_offset.i, -m_offset.j, 1.0f);
    for (long i = 0; i < 4; i++)
        render_cameras_normalize3d(&m_basis[i].xyz);
    m_scale.i = (m_basis[1].k + m_offset_z) / m_basis[1].i;
    m_scale.j = (m_basis[1].k + m_offset_z) / m_basis[1].j;
    c_player_view *view = c_player_view::get_global_player_view();
    m_screen_offset.x = (float)(g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.x0 - view->rasterizer_camera.window_pixel_bounds.x0);
    m_screen_offset.y = (float)(g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.y0 - view->rasterizer_camera.window_pixel_bounds.y0);
    m_screen_half_scale.i = (float)(g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.x1 - g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.x0) * 0.5f;
    m_screen_half_scale.j = (float)(g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.y1 - g_chud_draw_globals.adjusted_camera_window_title_safe_pixel_bounds.y0) * 0.5f;
    m_z_value_scale = angle_between_vectors3d(&m_basis[0].xyz, &m_basis[1].xyz) / g_chud_draw_globals.virtual_width;
}

extern "C" {
// @address 0x74cafe g_reduce_widescreen_fov_during_cinematics
bool g_reduce_widescreen_fov_during_cinematics = true;
// @address 0x59708 k_render_camera_cinematic_widescreen_scale
const float k_render_camera_cinematic_widescreen_scale = 0.5625f;
}
static __forceinline float render_cameras_half_field_of_view(const render_camera *camera)
{
    return camera->vertical_field_of_view * 0.5f;
}
static __forceinline bool render_cameras_cinematic_active()
{
    bool result = false;
    if (cinematic_globals != 0)
        result = cinematic_globals->cinematic_in_progress;
    return result;
}
// @rdata 0x8202496c
static const float render_cameras_projection_epsilon = 0.0001f;
// match: 0x159068: aggregate helper retains the tangent operand rank.
static __forceinline render_cameras_projection_factors render_cameras_compute_projection_factors(
    const render_view_parameters *projection, float half_field_of_view)
{
    render_cameras_projection_factors factors;
    factors.tangent = (float)tan(half_field_of_view);
    factors.aspect = projection->viewport_size.i / projection->viewport_size.j;
    return factors;
}
// match: 0x159068: aggregate helper retains the vertical-scale operand rank.
static __forceinline render_cameras_vertical_factors render_cameras_compute_vertical_factors(
    const render_view_parameters *projection, short display_height)
{
    render_cameras_vertical_factors factors;
    factors.lower = projection->frustum_bounds.y0;
    factors.upper = projection->frustum_bounds.y1;
    factors.scale = projection->viewport_size.j / (float)display_height;
    return factors;
}

extern "C" {
// @address 0xb84 k_render_camera_width_scale
const float k_render_camera_width_scale = 1280.0f;
// @address 0x59798 k_render_camera_height_scale
const float k_render_camera_height_scale = 720.0f;
}
// @address 0x158cf8 render_camera_build_projection
extern "C" void render_camera_build_projection(const render_camera *camera, const real_rectangle2d *frustum_bounds,
    render_projection *projection, float desired_aspect_ratio)
{
    float near_clip = camera->z_near;
    float far_clip = camera->z_far;
    render_view_parameters parameters;
    render_camera_build_view_parameters(camera, frustum_bounds, &parameters, desired_aspect_ratio);
    real_vector3d backward;
    real_vector3d left;
    real_vector3d up;
    cross_product3d(&camera->forward, &camera->up, &left);
    cross_product3d(&left, &camera->forward, &up);
    negate_vector3d(&camera->forward, &backward);
    normalize3d(&left);
    normalize3d(&up);
    normalize3d(&backward);
    projection->view_to_world.forward = left;
    projection->view_to_world.left = up;
    projection->view_to_world.up = backward;
    projection->view_to_world.position = camera->position;
    projection->view_to_world.scale = 1.0f;
    matrix4x3_inverse(&projection->view_to_world, &projection->world_to_view);
    float width = (float)(camera->display_pixel_bounds.x1 - camera->display_pixel_bounds.x0);
    float height = (float)(camera->display_pixel_bounds.y1 - camera->display_pixel_bounds.y0);
    float width_scale = 1.0f;
    float height_scale = 1.0f;
    if (width > render_cameras_projection_epsilon)
        width_scale = k_render_camera_width_scale / width;
    if (height > render_cameras_projection_epsilon)
        height_scale = k_render_camera_height_scale / height;
    projection->world_to_screen_size.i = ((parameters.viewport_size.i * parameters.projection_coefficients.i) * width_scale) * 0.5f;
    projection->world_to_screen_size.j = ((parameters.viewport_size.j * parameters.projection_coefficients.j) * height_scale) * 0.5f;
    projection->projection_bounds = parameters.projection_bounds;
    real_plane3d plane;
    if (far_clip == 0.0f)
        matrix4x3_transform_plane(&projection->world_to_view, &camera->mirror_plane, &plane);
    else {
        plane.n.i = 0.0f;
        plane.n.j = 0.0f;
        plane.n.k = 1.0f;
        plane.d = -far_clip;
    }
    float far_distance = -plane.d / plane.n.k;
    float near_distance = near_clip;
    float depth_scale = near_distance / ((fabsf(plane.n.i / plane.n.k) + fabsf(plane.n.j / plane.n.k) + 1.0f) * (near_distance - far_distance));
    plane.n.i = ((1.0f / plane.n.k) * depth_scale) * plane.n.i;
    plane.n.j = (depth_scale / plane.n.k) * plane.n.j;
    plane.n.k = depth_scale;
    plane.d = -depth_scale * far_distance;
    if (plane.d > 0.0f && far_clip == 0.0f) {
        plane.n.i = -plane.n.i;
        plane.n.j = -plane.n.j;
        plane.n.k = -plane.n.k;
        plane.d = -plane.d;
    }
    memset(projection->projection_matrix, 0, sizeof(projection->projection_matrix));
    projection->projection_matrix[0][0] = parameters.projection_coefficients.i;
    projection->projection_matrix[0][2] = -plane.n.i;
    projection->projection_matrix[1][1] = parameters.projection_coefficients.j;
    projection->projection_matrix[1][2] = -plane.n.j;
    projection->projection_matrix[2][0] = -parameters.projection_offset.i;
    projection->projection_matrix[2][1] = -parameters.projection_offset.j;
    projection->projection_matrix[2][2] = -plane.n.k;
    projection->projection_matrix[2][3] = -1.0f;
    projection->projection_matrix[3][2] = plane.d;
}
// @address 0x159068 render_camera_build_view_parameters
extern "C" void render_camera_build_view_parameters(
    // match: 0x159068: __restrict on projection keeps camera bounds loads above projection stores (frame 0xC0->0xB0 + reorder without it)
    const render_camera *camera, const real_rectangle2d *frustum_bounds, render_view_parameters *__restrict projection, float desired_aspect_ratio)
{
    real_point2d scale;
    scale.x = (float)camera->display_pixel_bounds.x1 / (float)camera->render_pixel_bounds.x1;
    scale.y = (float)camera->display_pixel_bounds.y1 / (float)camera->render_pixel_bounds.y1;
    projection->viewport_size.i = (float)(camera->window_pixel_bounds.x1 - camera->window_pixel_bounds.x0) * scale.x;
    projection->viewport_size.j = (float)(camera->window_pixel_bounds.y1 - camera->window_pixel_bounds.y0) * scale.y;
    if (!frustum_bounds)
    {
        projection->frustum_bounds.y1 = 1.0f;
        projection->frustum_bounds.x1 = 1.0f;
        projection->frustum_bounds.y0 = -1.0f;
        projection->frustum_bounds.x0 = -1.0f;
    }
    else
        projection->frustum_bounds = *frustum_bounds;
    float half_field_of_view = render_cameras_half_field_of_view(camera);
    projection->projection_scale.i = (projection->frustum_bounds.x1 - projection->frustum_bounds.x0) * 0.5f;
    projection->projection_scale.j = (projection->frustum_bounds.y1 - projection->frustum_bounds.y0) * 0.5f;
    projection->projection_offset.i = (projection->frustum_bounds.x0 + projection->frustum_bounds.x1) / projection->projection_scale.i * -0.5f;
    projection->projection_offset.j = (projection->frustum_bounds.y0 + projection->frustum_bounds.y1) / projection->projection_scale.j * -0.5f;
    const render_cameras_projection_factors &initial =
        render_cameras_compute_projection_factors(projection, half_field_of_view);
    float tangent = initial.tangent;
    float aspect = initial.aspect;
    if (desired_aspect_ratio == 0.0f)
    {
        float target_aspect = 0.0f;
        target_aspect = rasterizer_get_aspect_ratio();
        rectangle2d display;
        c_rasterizer::get_display_pixel_bounds(&display);
        float display_aspect = (float)(display.x1 - display.x0) / (float)(display.y1 - display.y0);
        if (fabs(display_aspect - target_aspect) >= render_cameras_projection_epsilon)
            aspect = (aspect / display_aspect) * target_aspect;
    }
    else
        aspect = desired_aspect_ratio;
    bool cinematic = render_cameras_cinematic_active();
    if (cinematic != 0)
    {
        if (rasterizer_get_is_widescreen()->fIsWideScreen != 0)
        {
            if (g_reduce_widescreen_fov_during_cinematics != 0)
            {
                tangent = (initial.tangent * k_observer_default_aspect_ratio) * k_render_camera_cinematic_widescreen_scale;
            }
        }
        else
        {
            rectangle2d display;
            c_rasterizer::get_display_pixel_bounds(&display);
            const render_cameras_vertical_factors &vertical =
                render_cameras_compute_vertical_factors(projection, display.y1);
            projection->frustum_bounds.y0 = vertical.lower * vertical.scale;
            projection->frustum_bounds.y1 = vertical.scale * vertical.upper;
        }
    }
    projection->projection_coefficients.j = 1.0f / (projection->projection_scale.j * tangent);
    projection->projection_coefficients.i = 1.0f / (projection->projection_scale.i * aspect * tangent);
    float inverse_y = 1.0f / projection->projection_coefficients.j;
    float inverse_x = 1.0f / projection->projection_coefficients.i;
    projection->projection_bounds.x0 = -((projection->projection_offset.i + 1.0f) * inverse_x);
    projection->projection_bounds.x1 = -((projection->projection_offset.i - 1.0f) * inverse_x);
    projection->projection_bounds.y0 = -((projection->projection_offset.j + 1.0f) * inverse_y);
    projection->projection_bounds.y1 = -((projection->projection_offset.j - 1.0f) * inverse_y);
}


static __forceinline first_person_weapon *render_cameras_first_person_get(long user_index)
{
    return &g_first_person_weapon_data[user_index];
}

static __forceinline first_person_weapon_data *render_cameras_first_person_weapon_get(first_person_weapon *first_person, long slot)
{
    return &first_person->weapon[slot];
}

static __forceinline const real_matrix4x3 *render_cameras_first_person_adjustment(long user_index)
{
    first_person_weapon_data *weapon = render_cameras_first_person_weapon_get(render_cameras_first_person_get(user_index), 0);
    const real_matrix4x3 *result = 0;
    if (weapon->camera_control_node != -1 && (weapon->flags & FLAG(_first_person_camera_matrix_ready_bit)))
        result = &weapon->camera_control_offset_matrix;
    return result;
}

static __forceinline bool render_cameras_first_person_hidden()
{
    unsigned long skulls = tls_game_globals()->options.game_mode == _game_mode_campaign ? tls_game_globals()->options.campaign_active_secondary_skulls : 0;
    return (skulls & 2) != 0;
}

static __forceinline real_matrix4x3 *render_cameras_object_node_matrices(long object_index, long *node_count)
{
    object_datum *object = object_get(object_index);
    *node_count = object->node_matrices.size / sizeof(real_matrix4x3);
    return (real_matrix4x3 *)object_header_block_get(object_get(object_index), &object->node_matrices);
}

static __forceinline void render_cameras_first_person_copy_model(long object_index, long render_model_index,
    long node_count, const real_matrix4x3 *nodes, render_first_person_model *model)
{
    model->object_index = object_index;
    model->render_model_index = render_model_index;
    model->flags = 0;
    if ((unsigned long)node_count > 64)
        node_count = 64;
    memcpy(model->node_matrices, nodes, node_count * sizeof(real_matrix4x3));
}

// @address 0x163530 first_person_weapon_build_models
extern "C" long first_person_weapon_build_models(long user_index, long first_person_object_index, long maximum_model_count, render_first_person_model *models)
{
    maximum_model_count = 4;
    first_person_weapon *first_person = render_cameras_first_person_get(user_index);
    bool active = false;
    bool visible = false;
    long model_count = 0;
    for (long slot = 0; slot < 2; ++slot)
    {
        first_person_weapon_data *weapon = render_cameras_first_person_weapon_get(first_person, slot);
        active |= (weapon->flags & FLAG(_weapon_visible_bit)) != 0;
        visible |= (weapon->flags & FLAG(_weapon_attached_bit)) != 0;
    }
    real_matrix4x3 camera;
    c_player_view::get_player_render_camera_orientation(&camera);
    const real_matrix4x3 *adjustment = render_cameras_first_person_adjustment(user_index);
    if (adjustment)
    {
        real_matrix4x3 inverse;
        matrix4x3_inverse(adjustment, &inverse);
        matrix4x3_multiply(&camera, &inverse, &camera);
    }
    memcpy(&first_person->estimated_root_matrix, &camera, sizeof(camera));
    if (active && visible && !render_cameras_first_person_hidden() &&
        first_person->unit_index == first_person_object_index && first_person->unit_index != -1)
    {
        render_first_person_model *unit_model = 0;
        for (long slot = 0; slot < 2; ++slot)
        {
            first_person_weapon_data *weapon = render_cameras_first_person_weapon_get(first_person, slot);
            if ((weapon->flags & FLAG(_weapon_visible_bit)) && (weapon->flags & FLAG(_weapon_attached_bit)))
            {
                render_first_person_model *weapon_model = 0;
                if (!unit_model && model_count < maximum_model_count && (weapon->flags & FLAG(_arm_node_table_valid_bit)) && weapon->attachment.hands_render_model_index != -1)
                {
                    unit_model = &models[model_count];
                    ++model_count;
                }
                if (unit_model && weapon->attachment.hands_render_model_index != -1)
                    first_person_weapon_build_model(first_person_object_index, weapon->attachment.hands_render_model_index, 1, &camera,
                        weapon->node_matrices_count, weapon->node_matrices, weapon->hands_matrix_remapping_table, unit_model);
                if (model_count < maximum_model_count && (weapon->flags & FLAG(_weapon_node_table_valid_bit)) && weapon->attachment.weapon_render_model_index != -1)
                {
                    weapon_model = &models[model_count];
                    ++model_count;
                    first_person_weapon_build_model(weapon->attachment.weapon_index, weapon->attachment.weapon_render_model_index, 1, &camera,
                        -1, weapon->node_matrices, weapon->weapon_node_remapping_table, weapon_model);
                }
                if (slot == 0 && unit_model && weapon_model)
                    process_first_person_weapon_ik(user_index, unit_model, weapon_model);
            }
        }
    }
    if (model_count < maximum_model_count && first_person->attachment.body_render_model_index != -1 &&
        first_person->unit_index == first_person_object_index && first_person->unit_index != -1)
    {
        long render_model_index = first_person->attachment.body_render_model_index;
        render_model_definition *render_model = TAG_GET('mode', render_model_definition, render_model_index);
        object_datum *object = object_get(first_person_object_index);
        _object_definition *definition = TAG_GET('obje', _object_definition, object->definition_index);
        if (definition->model.index != -1)
        {
            s_model_definition *model = TAG_GET('hlmt', s_model_definition, definition->model.index);
            if (model->render_model_index != -1)
            {
                render_model_definition *object_render_model = TAG_GET(
                    'mode', render_model_definition, model->render_model_index);
                long node_count = 0;
                real_matrix4x3 *nodes = render_cameras_object_node_matrices(first_person_object_index, &node_count);
                if (render_model->nodes.count == object_render_model->nodes.count &&
                    (unsigned long)render_model->node_list_checksum == (unsigned long)object_render_model->node_list_checksum &&
                    (render_model->dont_draw_over_cosine_angle == 0.0f || camera.forward.k < render_model->dont_draw_over_cosine_angle))
                {
                    render_first_person_model *model = &models[model_count];
                    render_cameras_first_person_copy_model(first_person_object_index, render_model_index, node_count, nodes, model);
                    ++model_count;
                }
            }
        }
    }
    return model_count;
}
