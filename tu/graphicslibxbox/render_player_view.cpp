// @address 0x17f178 ?render_decorators@c_structure_renderer@@SAXXZ
// @address 0x17f120 ?rasterizer_set_packed_blend_state@@YAXPAUD3DDevice@@KUblend_state_value@@@Z
// @address 0x8afed0 g_dynamic_render_target_indices
// graphicslibxbox/render_player_view.obj: from the records 0x147098 0x148240 0x152610 0x1528d0 0x152d40 0x153208 0x153830 0x153ac8 0x153b90 0x153c40 0x162838 0x16ad08 0x16bce0 0x16e730 0x16eb28 0x16edb0 0x170090 0x170730 0x175fb0 0x1764e0 0x177218 0x1787a8 0x1788b0 0x178b68 0x178d90 0x179140 0x1798d0 0x17bd18 0x17be18 0x17c010 0x17c680 0x17f490 0x17f7c8 0x17fdd0 0x17fe30 0x180018 0x180130 0x180eb0 0x44cc78 0x44ccb8 0x44cd20 0x44cdc0 0x44ce98 0x44d0b8 0x44d1f0 0x44d200 0x44d248 0x44d308 0x44d370 0x44d3c8 0x44d4b0 0x44d548 0x44d5e8 0x44d600 0x44f9d8
// @address 0x75042c g_aspect_ratio_scale
// @address 0x83f590 g_rasterizer_last_rectangles
// @address 0x8e688a g_disable_render_state_cache_optimization
// @address 0x8e688b g_render_method_submit_cached_state_enabled
// @flags /TP /O2 /Oc
// @address 0x8e66f0 g_rasterizer_device
// @address 0x83f624 g_rasterizer_alpha_blend_mode
#include "rasterizer/rasterizer_device_state.h"
#if !defined(_XBOX) || defined(__clang__)
#include "main/port_profile.h"
#endif
#include "game/player_control_globals.h"
#include "rasterizer/rasterizer_surface_globals.h"
// @address 0x74cd3a g_using_albedo_sampler
// @address 0x8545f0 g_rasterizer_surface_groups
#include "game/game_engine_waypoint_constants.h"
#include "camera/observer_globals_types.h"
#include "camera/saved_film_director_storage.h"
#include "camera/director_storage_types.h"
#include "render/render_transparency_globals.h"
#include "rasterizer/rasterizer_shader_gpr_globals.h"
#include "main/screenshot_globals_header.h"
#include "visibility/visible_items_types.h"
#include "visibility/visible_items.h"
#include "objects/light_globals.h"
#include "render/render_texture_camera_globals.h"
#include "render/render_object_storage.h"
#include "render/render_simple_lights.h"
#include "render/render_lights.h"
#include "gpu_particle/gpu_particle_globals.h"
#include "cseries/long_sort.h"
#include "platform/renderer.h"
#include "render/reflection_capture.h"
#include "render/render_quality_settings.h"
#include "render/render_texture_camera_view_globals.h"
#include "memory/tls_data_arrays.h"
#include "rasterizer/rasterizer_device_globals.h"
#include "render/render_objects_globals.h"
struct s_data_array;

#include "cutscene/cinematic_globals_types.h"
#include "game/game_time_runtime.h"

#include "render/render_player_view_globals.h"
class c_player_view;



#include "rasterizer/rasterizer_main_globals.h"
#include "rasterizer/render_target_types.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "render/render_camera_types.h"
#include "objects/object_reference_types.h"
#include "math/real_math_types.h"
#include "memory/data_types.h"
#include "objects/object_placement.h"
#include "rasterizer/rasterizer_video_mode_types.h"
#include "camera/observer_depth_of_field_types.h"
#include "render/render_visibility_collection_globals.h"
// @address 0x1638a0 ?get_player_render_camera_orientation@c_player_view@@SAXPAUreal_matrix4x3@@@Z
// @address 0x163c00 rasterizer_camera_get_fov_scale
// @address 0x18fe48 render_player_view_initialize_window_bounds
// @address 0x463a90 ?disown_vertex_shader_constants@c_rasterizer@@SAXJJ@Z
// @address 0x463ad0 render_player_view_compute_exposure_multiplier
// @address 0x464008 ?__tls_set_g_render_texture_camera_globals_allocator@@YAXPAX@Z
// @address 0x464120 render_texture_camera_attach_to_object
// @address 0x1779b8 ?set_sampler_texture@c_rasterizer@@SAXJABVc_rasterizer_texture_ref@@@Z
#include "render/structure_renderer.h"
class c_object_renderer;
#include "render/object_renderer.h"

#include "cseries/cseries.h"
#include "memory/data.h"
#include "tag_files/tag_types.h"
#include "cache/restricted_memory.h"
#include "render_methods/render_method_definitions.h"
#include "rasterizer/rasterizer_occlusion_query_globals.h"
#include "scenario/scenario_tag.h"
#include "game/game_globals.h"
#define XVIDEO_MODE XDK_XVIDEO_MODE
#include <xtl.h>
#include "main/screenshot_globals.h"
#include "cache/restricted_memory_regions.h"
#include "game/game.h"
#include "objects/objects.h"
#undef XVIDEO_MODE
#include "rasterizer/rasterizer_occlusion_queries.h"
#include "cache/cache_files.h"
#include "render/render_visibility_collection.h"
#include "scenario/scenario.h"
#include "scenario/scenario_access.h"
#include "effects/effects_particle_system_entry_types.h"
#include "rasterizer/occlusion_query_types.h"
#include "effects/effects_particle_system_list_types.h"
#include "main/main_render.h"
#include "render/render_cameras.h"
#include "effects/particle_system.h"
#include "rasterizer/rasterizer_states.h"
#include "render/render_structure.h"
#include "render/render_structure_globals_types.h"
#include "render/views/render_player_view.h"
#include "sky_atm/atmosphere.h"
#include "render/render_lens_flares.h"
#include "render/views/render_view.h"
#include "bink/bink_playback.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "interface/chud/chud.h"
#include "interface/user_interface_controller.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/xenon/rasterizer_xenon_main.h"
#include "render/render_objects.h"
#include "render/render_transparents.h"
#include "render_methods/render_method_submit.h"
#include "visibility/visibility_render_objects.h"
#include "camera/observer.h"
#include "interface/interface_constants.h"
#include "render/render.h"
#include "sky_atm/atmosphere_fog_interface.h"
#include "math/real_math_functions.h"
#include "render/render_player_view_dependencies.h"
#include "game/player_mapping_types.h"
#include <math.h>
#include <string.h>

#include "math/matrix_math_types.h"


#include "rasterizer/rasterizer_render_globals_types.h"


#include "render/scripted_exposure.h"
// @address 0x8e6760 g_postprocess_exposure_offset
float g_postprocess_exposure_offset;



#include "render/views/player_view_types.h"
#include "render/views/lightmap_shadows_view.h"



class c_rasterizer;
#include "rasterizer/rasterizer_vertex_definitions.h"

#include "rasterizer/rasterizer_textures_cache.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_sampler_texture_calls.h"
#include "game/director_perspective_types.h"
#include "effects/contrail_system.h"
#include "rasterizer/global_shader_parameter_types.h"
#include "rasterizer/rasterizer_global_definitions.h"





struct s_observer_result;
extern "C" {

// @address 0x41d30 x_default_observer_result
// @rdata 0x82041d30..0x82041da0
const s_observer_result x_default_observer_result = { 0 };
// @rdata-end
// @address 0x812a90 g_particle_system_lists
// @address 0x8e640c c_particle_system::x_observer_result
const s_observer_result *c_particle_system::x_observer_result;

}

// @address 0x1201ea4 g_render_texture_camera_globals
// @address 0x1202094 render_game_globals
extern "C" {
__declspec(thread) s_render_texture_camera_globals *g_render_texture_camera_globals;
__declspec(thread) s_render_game_state *render_game_globals;
}

#include "visibility/visibility_collection.h"
#include "visibility/visibility_globals.h"
#include "visibility/visibility_region_types.h"






#include "math/real_math.h"
#include "math/point_math.h"
#include "cubemaps/cubemap_sample.h"
#include "render/render_texture_camera_allocator.h"
#include "cache/restricted_memory_layout.h"
#include "rasterizer/render_surface_types.h"
#include "rasterizer/rasterizer_render_target_types.h"
#include "render/render_object_globals_types.h"
#include "effects/decal_definition_types.h"
#include "effects/decal_system_types.h"
#include "render/camera_fx_values.h"
#include "../../port/probe/splitscreen_view.h"
#if !defined(_XBOX) || defined(__clang__)
#include "render/splitscreen_layout_setting.h"
#endif
#include "scenario/scenario_structure_bsp_reference.h"
#include "structures/structure_bsp_tag.h"
#include "main/main_render_types.h"
#include "rasterizer/xenon/command_buffer_cache.h"
#include "sky_atm/weighted_atmosphere_parameters.h"
#include "sky_atm/sky_atm_parameters_types.h"
#include "render/render_texture_camera_types.h"
#include "objects/object_datum.h"
#include "render/views/occlusion_view.h"
#include "camera/director_globals_types.h"
#include "interface/interface_constants_dependencies.h"
#include "render/render_view.h"
#include "rasterizer/rasterizer_dynamic_render_target_types.h"
#include "render/render_texture_camera.h"
#include "render/views/simple_view_types.h"
#include "render/views/texture_camera_view.h"
#include "units/unit_types.h"
#include "render/render_lightmap_shadows_globals.h"
#include "game/player_control_types.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "render/screen_postprocess.h"
#include "render/render_player_view.h"
#include "camera/camera_types.h"
#include "game/game_globals_storage.h"
#include "render/render_objects_submission_globals.h"
#include "memory/datum_index_inlines.h"
#include "memory/datum_index.h"
struct s_transparent_sort_workspace {
    unsigned short pivot;
    unsigned short front[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short back[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short front_count, back_count;
    unsigned short after_front[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short after_back[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short after_front_count, after_back_count;
};
typedef char render_view_zoom_offset[(offsetof(s_player_control_globals, output_state) + offsetof(s_player_control_output_state, output) + offsetof(s_player_control_state,
    desired_zoom_level) == 0x3ea) ? 1 : -1];

// @address 0x162680 particle_system_begin_view
extern "C" void particle_system_begin_view(int user_index)
{
    int visibility_bucket;
    s_effects_particle_system_list *bucket_list;
    bool is_first_person;
    int entry_handle;
    const s_observer_result *observer_camera;
    unsigned char valid_user;
    c_particle_system *current_system;
    int filtered_user;
    struct { long visibility[4]; c_particle_system *system; s_data_iterator iterator; } iteration_state;
    for (long list_index = 0; list_index < 4; list_index++)
        g_particle_system_lists[list_index].count = 0;
    valid_user = 0;
    if (user_index != -1 && g_director_globals->director_info[user_index].perspective == _director_perspective_first_person)
        valid_user = 1;
    filtered_user = valid_user ? user_index : -1;
    iteration_state.iterator.absolute_index = -1;
    iteration_state.iterator.index = -1;
    iteration_state.iterator.data = (s_data_array *)g_particle_system_data_array;
    current_system = (c_particle_system *)data_iterator_next(&iteration_state.iterator);
    iteration_state.system = current_system;
    while (current_system != 0) {
        visibility_bucket = particle_system_calculate_pass(current_system, filtered_user, (bool *)iteration_state.visibility);
        if (visibility_bucket < 4) {
            bucket_list = &g_particle_system_lists[visibility_bucket];
            entry_handle = iteration_state.iterator.index;
            is_first_person = *(bool *)iteration_state.visibility;
            bucket_list->entries[bucket_list->count].datum_index = entry_handle;
            bucket_list->entries[bucket_list->count].first_person = is_first_person;
            ++bucket_list->count;
        }
        current_system = (c_particle_system *)data_iterator_next(&iteration_state.iterator);
        iteration_state.system = current_system;
    }
    observer_camera = observer_try_and_get_camera(user_index);
    c_particle_system::x_observer_result = observer_camera;
    if (observer_camera == 0)
        c_particle_system::x_observer_result = &x_default_observer_result;
    return;
}


void c_player_view::get_player_render_camera_orientation(real_matrix4x3 *camera)
{
    const render_camera *view_camera = c_player_view::get_global_player_view()->get_render_camera();
    camera->position = view_camera->position;
    camera->forward = view_camera->forward;
    camera->up = view_camera->up;
    cross_product3d(&camera->up, &camera->forward, &camera->left);
    camera->scale = 1.0f;
}





// match: this caller retains its pointer view of the player argument.


// @address 0x163b38 ?lights_prepare_for_window@@YAXJ@Z
void lights_prepare_for_window(long player_window_index)
{
    long light_count = light_data->count;
    real_matrix4x3 camera;
    c_player_view::get_player_render_camera_orientation(&camera);
    float scale = rasterizer_camera_get_fov_scale() * 2.0f;
    for (long absolute_index = 0; absolute_index < light_count; absolute_index++)
    {
        if (lights_game_globals->light_active_bitvector[absolute_index >> 5] & (1 << (absolute_index & 31)))
        {
            long light_index = datum_absolute_index_to_index(light_data, absolute_index);
            light_prepare_for_window(light_index, player_window_index, &camera, scale);
        }
    }
}

float rasterizer_camera_get_fov_scale(void)
{
    float result = (float)(c_rasterizer::render_globals.k_render_resolution_x /
                             (c_player_view::get_global_player_view()->rasterizer_camera.window_pixel_bounds.x1 -
                                 c_player_view::get_global_player_view()->rasterizer_camera.window_pixel_bounds.x0)
                         + c_rasterizer::render_globals.k_render_resolution_y /
                             (c_player_view::get_global_player_view()->rasterizer_camera.window_pixel_bounds.y1 -
                                 c_player_view::get_global_player_view()->rasterizer_camera.window_pixel_bounds.y0))
                 * c_player_view::get_global_player_view()->rasterizer_camera.field_of_view_scale * 0.5f;
    if (c_player_view::get_global_player_view()->rasterizer_camera.enlarge_view) {
        result = (c_player_view::get_global_player_view()->rasterizer_camera.enlarge_size.y
            + c_player_view::get_global_player_view()->rasterizer_camera.enlarge_size.x) * result * 0.5f;
    }
    if (result <= 0.001f) {
        return 0.001f;
    }
    return result;
}

// @address 0x163cb0 ?compute_visibility@c_player_view@@UAAXXZ

static __forceinline void render_player_view_game_clusters_set(s_game_cluster_bit_vectors *v, s_cluster_reference r, bool value)
{
    v->bit_vectors[r.bsp_index].set(r.cluster_index, value);
}
static __forceinline void render_player_view_add_visible_clusters_to_frame_visible_clusters() {
    s_visibility_region *region = (s_visibility_region *)g_visibility_globals.collection_input;
    s_game_cluster_bit_vectors *bits = &render_visibility_collection_globals.visible_clusters_bitvectors_frame;
    for (long i = 0; i < region->cluster_count; i++) {
        const visibility_cluster *cluster = &region->clusters[i];
        render_player_view_game_clusters_set(bits, cluster->cluster_reference, true);
    }
}

void c_player_view::compute_visibility()
{
    {
        s_cluster_reference starting_cluster = invalid_cluster_reference_get();
        c_visible_items::clear_all();
        c_visible_items::push_marker();
        get_starting_cluster(&starting_cluster);
        render_visibility_camera_collection_compute(get_render_camera(), starting_cluster, get_render_projection(), user_index, player_window_index, false);
    }
    render_player_view_add_visible_clusters_to_frame_visible_clusters();
}



// @address 0x17eba0 ?setup_targets_albedo@c_rasterizer@@SAX_N@Z
void c_rasterizer::setup_targets_albedo(bool unused)
{
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_albedo);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_normal);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);

    unsigned long clear_target = c_rasterizer::_clear_zbuffer;
    unsigned long clear_color = 0x8d1b3c8d;
    if (screenshot_globals_get()->in_progress) clear_target = c_rasterizer::_clear_zbuffer | c_rasterizer::_clear_target0;
#ifdef HALO3_64BIT
    // Decorators replace only stencil bit 5. Clear the previous frame's object and
    // first-person bits too, before the scope reads them as heat from _surface_depth_camera_stencil.
    // Also clear TARGET0 (albedo) to black (from Summer's halo-3 port, v0.10.0): Vulkan then
    // uses a fast LOAD_OP_CLEAR instead of copying the prior frame's accum_ldr snapshot into albedo, and uncovered
    // pixels are not the 0x8d1b3c8d debug blue, which leaks into bloom and skews auto-exposure in fades/void views.
    if (!(clear_target & c_rasterizer::_clear_target0)) {
        clear_target |= c_rasterizer::_clear_target0;
        clear_color = 0x00000000;
    }
    clear_target |= c_rasterizer::_clear_stencil;
#endif
    c_rasterizer::refresh_tiling_render_targets();
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    c_rasterizer::clear(clear_target, clear_color, 1.0f, 0);
    c_rasterizer::clear(_clear_target1, 0x8080ff, 1.0f, 0);
}

// @address 0x17ee28 rasterizer_setup_render_target_globals_with_exposure
void rasterizer_setup_render_target_globals_with_exposure(float view_exposure, float illum_scale, float HDR_target_stops, bool alpha_blend)
{
    real_vector4d constants;
    constants.n[0] = view_exposure;
    constants.n[1] = (float)pow(2.0, (double)HDR_target_stops);
    constants.n[2] = c_rasterizer::get_render_target_alpha_multiplier(1);
    constants.n[3] = c_rasterizer::get_render_target_alpha_multiplier(0);
    g_rasterizer_device->SetVertexShaderConstantF(232, (const float *)&constants, 1);
    g_rasterizer_device->SetPixelShaderConstantF(0, (const float *)&constants, 1);

    real_vector4d scale;
    scale.n[0] = illum_scale;
    scale.n[1] = view_exposure * illum_scale;
    scale.n[3] = 0.0f;
    scale.n[2] = 0.0f;
    g_rasterizer_device->SetVertexShaderConstantF(239, (const float *)&scale, 1);
    g_rasterizer_device->SetPixelShaderConstantF(12, (const float *)&scale, 1);

    int flags[2];
    flags[0] = !alpha_blend && c_rasterizer::g_LDR_render_mode == c_rasterizer::_render_mode_gamma2 && !c_rasterizer::g_HDR_alpha_blend;
    flags[1] = !alpha_blend && c_rasterizer::g_HDR_render_mode == c_rasterizer::_render_mode_gamma2 && !c_rasterizer::g_HDR_alpha_blend;
    g_rasterizer_device->SetPixelShaderConstantB(14, flags, 2);
}


// @address 0x17bd58 camera_fx_values_get_render_exposure
float camera_fx_values_get_render_exposure(c_camera_fx_values *camera_fx_values)
{
    float blend = scripted_exposure_game_globals->m_exposure_blend;
    double power = pow(2.0,
        (double)((1.0f - blend) * camera_fx_values->m_exposure + scripted_exposure_game_globals->m_exposure_stops * blend + scripted_exposure_game_globals->m_exposure_bias +
            camera_fx_values->m_exposure_boost + g_postprocess_exposure_offset));
    float scale = (float)power;
    return c_screen_postprocess::x_editable_settings.m_tone_curve_white_point * scale * 0.66943294f;
}

// @address 0x1891b8 ?setup_targets_static_lighting@c_rasterizer@@SAXMM_NM0@Z
void c_rasterizer::setup_targets_static_lighting(float exposure, float multiplier, bool hdr_alpha_blend, float stops, bool clear_targets)
{
    stops = c_camera_fx_values::g_HDR_target_stops;
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::g_HDR_alpha_blend = 0;
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_accum_LDR);
    if (hdr_alpha_blend) {
        c_rasterizer::g_HDR_alpha_blend = 0;
        c_rasterizer::set_render_target(1, c_rasterizer::_surface_accum_HDR);
    } else {
        c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    }
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
    c_rasterizer::refresh_tiling_render_targets();
    float maximum_z = 1.0f;
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, maximum_z);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    if (clear_targets)
        c_rasterizer::clear(_clear_target1, 1, maximum_z, 0);
    rasterizer_setup_render_target_globals_with_exposure(exposure, multiplier, stops, false);
}

// 0x17fdd0
extern "C" {
// @address 0x8e689f g_active_camo_capture_pending
// @address 0x8e68a4 g_active_camo_resolve_pending
// @address 0x886ea4 g_active_camo_texture_bounds
// @address 0x886eb4 g_active_camo_resolve_bounds
}
extern "C" void render_player_view_initialize_window_bounds(const rectangle2d *window, const rectangle2d *render_bounds)
{
    if (g_active_camo_capture_pending) {
        g_active_camo_resolve_bounds = *window;
        g_active_camo_resolve_pending = true;
        g_active_camo_capture_pending = false;
        g_active_camo_texture_bounds.x0 = 0.0f;
        g_active_camo_texture_bounds.x1 = 0.0f;
        g_active_camo_texture_bounds.y0 = 1.0f;
        g_active_camo_texture_bounds.y1 = 1.0f;
    }
}

// @address 0x190090 render_player_view_find_transparent_boundary
extern "C" void render_player_view_find_transparent_boundary(void *buffer, unsigned short first, unsigned short last, unsigned short *boundary)
{
    unsigned short *indices = (unsigned short *)buffer;
    if (last <= first) {
        *boundary = first;
        return;
    }
    const unsigned int count = (unsigned int)(last - first);
    if (count > (unsigned int)c_transparency_renderer::k_maximum_transparent_count) {
        // Safe in-place partition fallback when transparent count exceeds stack scratch.
        unsigned short write = first;
        for (unsigned short i = first; i < last; ++i) {
            unsigned short value = indices[i];
            if (c_transparency_renderer::transparents.m_storage[value].use_plane) {
                for (unsigned short j = i; j > write; --j)
                    indices[j] = indices[j - 1];
                indices[write++] = value;
            }
        }
        *boundary = write;
        return;
    }
    unsigned short enabled[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short disabled[c_transparency_renderer::k_maximum_transparent_count];
    unsigned short disabled_count = 0;
    unsigned short enabled_count = 0;
    for (unsigned short i = first; i < last; ++i) {
        unsigned short value = indices[i];
        if (c_transparency_renderer::transparents.m_storage[value].use_plane)
            enabled[enabled_count++] = value;
        else
            disabled[disabled_count++] = value;
    }
    for (unsigned short i = 0; i < enabled_count; ++i)
        indices[first + i] = enabled[i];
    unsigned short enabled_end = (unsigned short)(first + enabled_count);
    *boundary = enabled_end;
    for (unsigned short i = 0; i < disabled_count; ++i)
        indices[enabled_end + i] = disabled[i];
}

void c_rasterizer::disown_vertex_shader_constants(long start_register, long count)
{
    unsigned int first = (unsigned int)start_register >> 2;
    unsigned int last = ((unsigned int)start_register + count - 1) >> 2;
    unsigned __int64 mask = (unsigned __int64)((__int64)0x8000000000000000i64 >> (last - first)) >> first;
    g_device->m_Pending.m_Mask[0] |= mask;
}

float render_player_view_compute_exposure_multiplier(c_camera_fx_values *camera_fx_values)
{
    float blend = scripted_exposure_game_globals->m_exposure_blend;
    float exposure = (1.0f - blend) * camera_fx_values->m_exposure + scripted_exposure_game_globals->m_exposure_stops * blend + scripted_exposure_game_globals->m_exposure_bias;
    return (float)pow(2.0, (double)(camera_fx_values->m_self_illum_exposure - exposure));
}

void __tls_set_g_render_texture_camera_globals_allocator(void *new_address)
{
    g_render_texture_camera_globals = (s_render_texture_camera_globals *)new_address;
}


// @address 0x464018 ?render_texture_camera_initialize@@YAXXZ
void render_texture_camera_initialize(void)
{
    g_render_texture_camera_globals = (s_render_texture_camera_globals *)g_render_texture_camera_globals_allocator.reserve_memory(
        "render texture globals", 0, sizeof(s_render_texture_camera_globals), 0);
}

// @address 0x233de8 ?render_texture_camera_dispose@@YAXXZ
void render_texture_camera_dispose(void)
{
}


void render_texture_camera_attach_to_object(long object_index, long marker_id)
{
    if (object_try_and_get_and_verify_type(object_index, (unsigned long)-1)) {
        g_render_texture_camera_globals->position_type = _texture_camera_type_marker_id;
        g_render_texture_camera_globals->object_index = object_index;
        g_render_texture_camera_globals->marker_index = marker_id;
        g_render_texture_camera_globals->position_offset_point.x = 0.0f;
        g_render_texture_camera_globals->position_offset_point.y = 0.0f;
        g_render_texture_camera_globals->position_offset_point.z = 0.0f;
    }
}

static const float render_player_view_radians_per_degree = 0.017453292f;

// @address 0x464188 render_texture_camera_set_fov
void render_texture_camera_set_fov(float vertical_field_of_view_degrees)
{
    g_render_texture_camera_globals->fov_type = _texture_camera_fov_fixed;
    float clamped = 1.0f;
    if (vertical_field_of_view_degrees > clamped) {
        clamped = 179.9f;
        if (vertical_field_of_view_degrees < clamped) {
            g_render_texture_camera_globals->vertical_fov_radians = vertical_field_of_view_degrees * render_player_view_radians_per_degree;
            return;
        }
    }
    g_render_texture_camera_globals->vertical_fov_radians = clamped * render_player_view_radians_per_degree;
}

static __forceinline void render_player_view_texture_camera_off()
{
    g_render_texture_camera_globals->active = false;
    g_render_texture_camera_globals->bink_is_active = false;
}

// @address 0x4641e0 ?render_texture_camera_set_object_marker@@YAXJJM@Z
void render_texture_camera_set_object_marker(long object_index, long marker_id, float vertical_field_of_view_degrees)
{
    object_marker marker;
    if (object_index != -1 &&
        object_try_and_get_and_verify_type(object_index, (unsigned long)-1) &&
        internal_object_get_markers_by_string_id(object_index, marker_id, &marker, 1, false))
    {
        g_render_texture_camera_globals->active = true;
        g_render_texture_camera_globals->position_type = _texture_camera_type_marker_id;
        g_render_texture_camera_globals->target_type = _texture_camera_type_position;
        g_render_texture_camera_globals->orientation_type = _texture_camera_orientation_position_marker;
        g_render_texture_camera_globals->projection_type = _texture_camera_projection_projective;
        g_render_texture_camera_globals->object_index = object_index;
        g_render_texture_camera_globals->marker_index = marker_id;
        g_render_texture_camera_globals->position_offset_point.x = 0.0f;
        g_render_texture_camera_globals->position_offset_point.y = 0.0f;
        g_render_texture_camera_globals->position_offset_point.z = 0.0f;
        render_texture_camera_set_fov(vertical_field_of_view_degrees);
    }
    else
    {
        render_player_view_texture_camera_off();
    }
}

// @address 0x4642c8 render_texture_camera_set_position_and_direction
void render_texture_camera_set_position_and_direction(bool enable, const real_point3d *position, const real_vector3d *forward,
    const real_vector3d *up, float vertical_field_of_view_degrees)
{
    s_render_texture_camera_globals *texture_camera_globals = g_render_texture_camera_globals;
    real_vector3d *camera_forward = &texture_camera_globals->camera_forward;
    real_vector3d *camera_up = &texture_camera_globals->camera_up;
    // match: 0x4642c8: the first store goes through the thread-local global to keep the address-register order
    g_render_texture_camera_globals->position_type = _texture_camera_type_position;
    texture_camera_globals->target_type = _texture_camera_type_position;
    real_point3d *camera_position = &texture_camera_globals->position;
    texture_camera_globals->orientation_type = _texture_camera_orientation_explicit;
    texture_camera_globals->projection_type = _texture_camera_projection_projective;
    *camera_position = *position;
    texture_camera_globals->position_offset_point.x = 0.0f;
    texture_camera_globals->position_offset_point.y = 0.0f;
    texture_camera_globals->position_offset_point.z = 0.0f;
    *camera_forward = *forward;
    *camera_up = *up;
    render_texture_camera_set_fov(vertical_field_of_view_degrees);
}

// Registers a member of field layout 1 (see c_restricted_memory::add_member) and publishes its
// per-thread address. One of a family of identical allocators that differ
// only in the layout index, the update callback and the thread-local pointer.


// @address 0x464360 ?reserve_memory@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_render_texture_camera_globals_allocator@@YAXPAX@Z@@QAAPAXPBD0IJ@Z
template<>
void *t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_texture_camera_globals_allocator>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits)
{
  int member_index = g_restricted_regions[k_game_state_shared_region].add_member(name, type, size, 0, __tls_set_g_render_texture_camera_globals_allocator, 0, 0);
  unsigned int offset = g_restricted_regions[k_game_state_shared_region].get_member_offset(member_index);
  void *address = g_restricted_address[k_game_state_shared_region] + offset;
  int owner = g_registered_thread_index;
  m_thread_id = owner;
  m_member_index = member_index;
  g_render_texture_camera_globals = (s_render_texture_camera_globals *)address;
  return g_restricted_address[k_game_state_shared_region] + g_restricted_regions[k_game_state_shared_region].get_member_offset(member_index);
}


extern "C" {

// @address 0x8e6714 g_antialiasing_mode
}


// @address 0x1e6a08 ?restricted_region_free_member@@YAXJJ@Z

// @address 0x464418 ?deallocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_render_texture_camera_globals_allocator@@YAXPAX@Z@@UAAXPAX@Z
template <>
void t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_texture_camera_globals_allocator>::deallocate(void *memory)
{
    long value = m_member_index;
    g_render_texture_camera_globals = 0;
    restricted_region_free_member(k_game_state_shared_region, value);
}

// @address 0x464400 ?allocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_render_texture_camera_globals_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template <>
void *t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_texture_camera_globals_allocator>::allocate(unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x4667f0 render_texture_slot_get_surface
extern "C" c_render_surface *render_texture_slot_get_surface(const c_render_surface_group *slot, long surface, long resolution, long unused)
{
    long flags = slot->m_group_desc.specialization_flags;
    unsigned int value = c_rasterizer::_screen_resolution_1152x640;
    if (flags & _specialization_screen_res)
        value = c_rasterizer::g_screen_resolution;
    if (flags & _specialization_tiled_surface)
        value = (value + (value << 1)) << 1;
    if (flags & _specialization_HDRformat)
        value = value << 2;
    if (flags & _specialization_splitscreen_res)
        value = (value << 2) + g_antialiasing_mode;
    return &slot->surfaces[value];
}

// @address 0x1728a8 ?render_submit_visibility@c_player_view@@UAAXXZ

static __forceinline void render_player_view_structure_reset()
{
    g_render_structure_globals.render_cluster_part_count = 0;
    g_render_structure_globals.render_instance_part_count = 0;
    g_render_structure_globals.marker_index = -1;
    g_cluster_sorted_order.m_count = 0;
    g_render_structure_globals.stack_b[5] = -1;
    g_render_structure_globals.last_instance_definition_index = -1;
    g_render_structure_globals.last_structure_instance_index = -1;
}
static __forceinline void render_player_view_structure_push()
{
    ++g_render_structure_globals.marker_index;
    g_render_structure_globals.cluster_markers[g_render_structure_globals.marker_index] = g_render_structure_globals.render_cluster_part_count;
    g_render_structure_globals.instance_markers[g_render_structure_globals.marker_index] = g_render_structure_globals.render_instance_part_count;
}
static __forceinline void render_object_markers_reset()
{
    s_render_object_globals *g = g_render_object_globals;
    g->object_render_context_count = 0;
    g->total_context_mesh_part_count = 0;
    g->marker_index = -1;
    g->currently_adding_to_context = false;
}
static __forceinline void render_player_view_object_push()
{
    s_render_object_globals *g = g_render_object_globals;
    ++g->marker_index;
    g->object_render_context_starting_index[g->marker_index] = g->object_render_context_count;
    g->context_mesh_part_starting_index[g->marker_index] = g->total_context_mesh_part_count;
}
static __forceinline void render_player_view_object_pop()
{
    s_render_object_globals *g = g_render_object_globals;
    --g->marker_index;
    g->object_render_context_count = g->object_render_context_starting_index[g->marker_index + 1];
    g->total_context_mesh_part_count = g->context_mesh_part_starting_index[g->marker_index + 1];
}


// @address 0x186558 ?render_albedo_decals@c_player_view@@SAX_N0@Z
/* __real@3f800000 (a literal pool owned by another object): 1.0f at [0] */

void c_player_view::render_albedo_decals(bool render_object_decals, bool render_structure_decals)
{
    ::c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_read);
    c_rasterizer::begin_high_quality_blend();
    if (render_object_decals) {
        int enabled = 1;
        g_rasterizer_device->SetVertexShaderConstantB(2, &enabled, 1);
        real_vector4d color = {1.0f, 1.0f, 1.0f, 1.0f};
        g_rasterizer_device->SetPixelShaderConstantF(32, &color.x, 1);
        real_vector4d transform = {0.0f, 0.0f, 1.0f, 1.0f};
        g_rasterizer_device->SetVertexShaderConstantF(228, &transform.x, 1);
        ::c_object_renderer::render_object_contexts(_entry_point_default, FLAG(_render_object_mesh_part_decal_bit));
    }
    if (render_structure_decals) c_decal_system::render_all(c_decal_definition::_pass_post_albedo);
}

extern "C" {
// @address 0x8e66e0 c_rasterizer::g_tiling_resolve_fragment_index
}

// @address 0x188820 rasterizer_end_albedo
extern "C" bool rasterizer_end_albedo(const rectangle2d *resolve_rectangle)
{
    if (D3DDevice_GetDeviceState(g_rasterizer_device) & 1) {
        c_rasterizer::resolve_surface_tiled(c_rasterizer::_surface_albedo, 0, false, false);
        c_rasterizer::resolve_surface_tiled(c_rasterizer::_surface_normal, 1, false, c_rasterizer::g_tiling_resolve_fragment_index != 0);
    } else {
        c_rasterizer::resolve_surface(c_rasterizer::_surface_albedo, 0, resolve_rectangle, resolve_rectangle->x0, resolve_rectangle->y0);
        c_rasterizer::resolve_surface(c_rasterizer::_surface_normal, 1, resolve_rectangle, resolve_rectangle->x0, resolve_rectangle->y0);
    }
    return true;
}

// @address 0x188be0 ?submit_occlusion_tests@c_player_view@@IAAX_N0@Z
void c_player_view::submit_occlusion_tests(bool occlusion, bool conditional)
{
    if (screenshot_globals_get()->in_progress) return;
    ::c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_read);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    if (occlusion) lens_flares_submit_occlusions(user_index, _lens_flare_occlusion_type_occlusion);
    if (conditional) lens_flares_submit_occlusions(user_index, _lens_flare_occlusion_type_conditional);
}

// the render view state the shadow-map pass and the static lighting pass read


// @address 0x463cb0 player_view_draw_static_lighting_composite
extern "C" void player_view_draw_static_lighting_composite(const c_player_view *params)
{
    if (c_rasterizer::set_explicit_shaders(c_rasterizer_globals::_shader_ldr_hdr_depth_restore, _vertex_type_screen, _transfer_vertex_none, _entry_point_default)) {
        c_rasterizer::set_render_target(0, c_rasterizer::_surface_depth_stencil_fill);
        c_rasterizer::set_render_target(1, c_rasterizer::_surface_accum_LDR);
        c_rasterizer::set_render_target(2, c_rasterizer::_surface_accum_HDR);
        c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
        c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_none);
        D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 15);
        D3DDevice_SetRenderState_ColorWriteEnable1(g_rasterizer_device, 15);
        D3DDevice_SetRenderState_ColorWriteEnable2(g_rasterizer_device, 15);
        if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_opaque) {
            g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_opaque;
            D3DDevice_SetRenderState_AlphaBlendEnable(g_rasterizer_device, 0);
        }
        c_rasterizer::end_high_quality_blend();
        ::c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_off);
        c_rasterizer::set_aliased_surface_as_texture(0, c_rasterizer::_surface_accum_LDR);
        c_rasterizer::set_sampler_address_mode(0, c_rasterizer::_sampler_address_clamp, c_rasterizer::_sampler_address_clamp,
            c_rasterizer::_sampler_address_clamp);
        c_rasterizer::set_sampler_filter_mode(0, c_rasterizer::_sampler_filter_point);
        c_rasterizer::set_aliased_surface_as_texture(1, c_rasterizer::_surface_accum_HDR);
        c_rasterizer::set_sampler_address_mode(1, c_rasterizer::_sampler_address_clamp, c_rasterizer::_sampler_address_clamp,
            c_rasterizer::_sampler_address_clamp);
        c_rasterizer::set_sampler_filter_mode(1, c_rasterizer::_sampler_filter_point);
        c_rasterizer::set_aliased_surface_as_texture(2, c_rasterizer::_surface_depth_stencil_fill);
        c_rasterizer::set_sampler_address_mode(2, c_rasterizer::_sampler_address_clamp, c_rasterizer::_sampler_address_clamp,
            c_rasterizer::_sampler_address_clamp);
        c_rasterizer::set_sampler_filter_mode(2, c_rasterizer::_sampler_filter_point);
        c_rasterizer::draw_fullscreen_quad();
        // match: 0x463cb0: preserve accepted sampler temporary lifetimes through the canonical ABI adapter.
        rasterizer_set_sampler_texture_reference(0, c_rasterizer_texture_ref());
        rasterizer_set_sampler_texture_reference(1, c_rasterizer_texture_ref());
        rasterizer_set_sampler_texture_reference(2, c_rasterizer_texture_ref());
        c_rasterizer::set_render_target(0, c_rasterizer::_surface_none);
        c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
        c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
        c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
        c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil_multisample);
        D3DDevice_FlushHiZStencil(g_rasterizer_device, D3DFHZS_SYNCHRONOUS);
        rasterizer_rebuild_hierarchical_z_buffer();
    }
    bool hdr_alpha_blend = c_screen_postprocess::x_editable_settings.m_postprocess || screenshot_globals_get()->in_progress;
    c_rasterizer::setup_targets_static_lighting(params->m_render_exposure, params->m_illum_render_scale, hdr_alpha_blend, c_camera_fx_values::g_HDR_target_stops, false);
    ::c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
}

struct structure_camera_fx_palette_entry;


// @address 0x1582b0 ?setup_camera@c_player_view@@QAAXJJJJPBUs_observer_result@@_N@Z
void c_player_view::setup_camera(long player_window_index, long player_window_count, long player_window_arrangement, long controller, const s_observer_result *observer, bool freeze_render_camera)
{
    render_camera *camera = &rasterizer_camera;
    render_view_compute_fullscreen_bounds(camera);
    render_view_compute_window_bounds(player_window_index, player_window_count, &camera->window_pixel_bounds, &camera->window_title_safe_pixel_bounds);
    short x = camera->window_pixel_bounds.x0;
    short y = camera->window_pixel_bounds.y0;
    camera->window_final_location.x = x;
    camera->window_final_location.y = y;
    camera->window_pixel_bounds.x0 = 0;
    camera->window_pixel_bounds.y0 = 0;
    camera->window_pixel_bounds.x1 -= x;
    camera->window_pixel_bounds.y1 -= y;
    camera->window_title_safe_pixel_bounds.x1 -= x;
    camera->window_title_safe_pixel_bounds.x0 -= x;
    camera->window_title_safe_pixel_bounds.y1 -= y;
    camera->window_title_safe_pixel_bounds.y0 -= y;
    bool widescreen = rasterizer_get_is_widescreen()->fIsWideScreen != 0;
    splitscreen_res_index = splitscreen_view_config(widescreen, player_window_count, player_window_index).render_target_resolution;
    splitscreen_resolve_surface = c_rasterizer::_surface_none;
    switch (player_window_count)
    {
    case 2: {
        long type;
        if (splitscreen_res_index == c_rasterizer::_res_8_x_3_half_height)
            type = player_window_index + c_rasterizer::_surface_splitscreen_8_x_3_half_height_0;
        else
            type = player_window_index + c_rasterizer::_surface_splitscreen_half_height_0;
        splitscreen_resolve_surface = type;
        break;
    }
    case 3:
        if (player_window_index == 0)
        {
            if (splitscreen_res_index == c_rasterizer::_res_8_x_3_half_height)
                splitscreen_resolve_surface = c_rasterizer::_surface_splitscreen_8_x_3_half_height_0;
            else
                splitscreen_resolve_surface = c_rasterizer::_surface_splitscreen_half_height_0;
        }
        else
            splitscreen_resolve_surface = player_window_index + c_rasterizer::_surface_splitscreen_half_size_0;
        break;
    case 4:
        splitscreen_resolve_surface = player_window_index + c_rasterizer::_surface_splitscreen_half_size_0;
        break;
    }
    render_camera_build(camera, observer);
    if (observer)
    {
        const s_observer_depth_of_field *const &source = &observer->depth_of_field;
        s_observer_depth_of_field *const &destination = &m_observer_depth_of_field;
        *destination = *source;
    }
    else
        m_observer_depth_of_field.flags = 0;
    real_rectangle2d bounds;
    render_camera_build_viewport_frustum_bounds(camera, &bounds);
    render_projection *projection = &rasterizer_projection;
    render_camera_build_projection(camera, &bounds, projection, 0.0f);
    memcpy(&m_render_camera, camera, sizeof(*camera));
    memcpy(&m_render_projection, projection, sizeof(*projection));
    this->player_window_index = player_window_index;
    this->player_window_count = player_window_count;
    this->player_window_arrangement = player_window_arrangement;
    user_index = controller;
    controller_index = controller_index_from_user_index(user_index);
    m_window_game_state = &render_game_globals->player_window[player_window_index];
}
// @address 0x17ad80 ?setup_camera_fx_parameters@c_player_view@@QAAXM@Z
void c_player_view::setup_camera_fx_parameters(float exposure_boost)
{
    struct scenario *scenario = global_scenario;
    const cache_file_tag_instance *instances = global_tag_instances;
    const c_camera_fx_settings *scenario_settings = 0;
    if (scenario && scenario->camera_effects.index != -1)
        scenario_settings = (const c_camera_fx_settings *)instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(scenario->camera_effects.index)].definition;
    s_cluster_reference cluster;
    this->get_starting_cluster(&cluster);
    const structure_bsp *structure = (const structure_bsp *)instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(
        ((scenario_structure_bsp_reference *)scenario->structure_bsp_references.address)[cluster.bsp_index].structure_bsp.index)].definition;
    short palette_index = ((structure_cluster *)structure->clusters.address)[cluster.cluster_index].camera_fx_palette_index;
    const structure_camera_fx_palette_entry *palette = 0;
    if (palette_index != -1)
        palette = (const structure_camera_fx_palette_entry *)((const structure_camera_fx_palette_entry *)structure->camera_fx_palette.address + palette_index);
    const c_camera_fx_settings *game_settings = 0;
    if (global_game_globals && global_game_globals->default_camera_fx_settings.index != -1)
        game_settings = (const c_camera_fx_settings *)instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(
            global_game_globals->default_camera_fx_settings.index)].definition;
    this->m_window_game_state->m_camera_fx_values.update(
        &this->m_window_game_state->m_camera_fx_settings, palette, scenario_settings, game_settings, exposure_boost);
    float range = render_player_view_compute_exposure_multiplier(&this->m_window_game_state->m_camera_fx_values);
    this->m_lights_view.exposure = scripted_exposure_game_globals->m_light_intensity_scale * range;
    this->m_render_exposure = camera_fx_values_get_render_exposure(&this->m_window_game_state->m_camera_fx_values);
    this->m_illum_render_scale = render_player_view_compute_exposure_multiplier(&this->m_window_game_state->m_camera_fx_values);
}




// @address 0x463b38 player_view_handle_occlusion_callback
extern "C" void player_view_handle_occlusion_callback(long)
{
    c_player_render_camera_iterator camera_iterator;
    bool should_set_z_buffer = !c_rasterizer::get_is_tiling_enabled() && camera_iterator.get_window_count() == 1;
    c_transparency_renderer::render(should_set_z_buffer);
    long height = g_rasterizer_surface_groups[c_rasterizer::_surface_distortion].get_specialized_surface(c_rasterizer::_surface_distortion)->description.m_texture_height;
    c_render_surface *surface = g_rasterizer_surface_groups[c_rasterizer::_surface_distortion].get_specialized_surface(c_rasterizer::_surface_distortion);
    if (chud_contain_turbulence)
        chud_apply_distortion(surface->description.m_texture_width, height);
}


extern "C" {
// @address 0x8e68ac g_transparent_sort_partition_count
long g_transparent_sort_partition_count;

}
static __forceinline bool render_player_view_transparent_after(unsigned short a, unsigned short b)
{
    long forward = c_transparency_renderer::plane_location_testing(a, b);
    bool result;
    if (forward == 9) result = true;
    else if (forward == -9) result = false;
    else {
        long reverse = c_transparency_renderer::plane_location_testing(b, a);
        if (reverse == 9) result = false;
        else if (reverse == -9) result = true;
        else {
            long difference = forward - reverse;
            if (difference) result = difference > 0;
            else result = forward > 0;
        }
    }
    return result;
}
static __forceinline float render_player_view_plane_distance(const real_point3d *point, const real_plane3d *plane)
{
    return point->x * plane->normal.i + point->y * plane->normal.j + point->z * plane->normal.k - plane->distance;
}
// @address 0x1901a8 ?sort_plane_and_point@c_transparency_renderer@@SAXPAXGGG0GG@Z
void c_transparency_renderer::sort_plane_and_point(void *transparent_order, unsigned short starting_index, unsigned short ending_index,
    unsigned short plane_marker, void *splitter, unsigned short max_recursive_level, unsigned short current_recursive_level)
{
    if ((unsigned short)(ending_index - starting_index) > 1 && (unsigned short)(plane_marker - starting_index) != 0) {
        unsigned short *indices = (unsigned short *)transparent_order;
        s_transparent_sort_workspace *workspace = (s_transparent_sort_workspace *)splitter;
        unsigned short pivot_index = (unsigned short)-1;
        float furthest = -1000.0f;
        for (unsigned short i = starting_index; i < plane_marker; ++i) {
            const s_transparent_types *const &entry = &c_transparency_renderer::transparents.m_storage[indices[i]];
            float distance = entry->importance;
            if (!(distance <= furthest)) {
                furthest = distance;
                pivot_index = i;
            }
        }
        unsigned short pivot = indices[pivot_index];
        workspace->pivot = pivot;
        workspace->front_count = 0;
        workspace->back_count = 0;
        workspace->after_front_count = 0;
        workspace->after_back_count = 0;
        for (unsigned short i = starting_index; i < plane_marker; ++i) {
            if (i != pivot_index) {
                unsigned short value = indices[i];
                if (render_player_view_transparent_after(value, workspace->pivot)) {
                    workspace->after_front[workspace->after_front_count] = value;
                    ++workspace->after_front_count;
                } else {
                    workspace->front[workspace->front_count] = value;
                    ++workspace->front_count;
                }
            }
        }
        const s_transparent_types *pivot_entry = &c_transparency_renderer::transparents.m_storage[workspace->pivot];
        for (unsigned short i = plane_marker; i < ending_index; ++i) {
            unsigned short value = indices[i];
            if (!(render_player_view_plane_distance(&c_transparency_renderer::transparents.m_storage[value].centroid, &pivot_entry->plane) < 0.0f)) {
                workspace->after_back[workspace->after_back_count] = value;
                ++workspace->after_back_count;
            } else {
                workspace->back[workspace->back_count] = value;
                ++workspace->back_count;
            }
        }
        unsigned short write = starting_index;
        for (unsigned short i = 0; i < workspace->front_count; ++i) indices[write++] = workspace->front[i];
        for (unsigned short i = 0; i < workspace->back_count; ++i) indices[write++] = workspace->back[i];
        indices[write++] = workspace->pivot;
        for (unsigned short i = 0; i < workspace->after_front_count; ++i) indices[write++] = workspace->after_front[i];
        for (unsigned short i = 0; i < workspace->after_back_count; ++i) indices[write++] = workspace->after_back[i];
        unsigned short front_boundary = starting_index + workspace->front_count;
        unsigned short front_end = front_boundary + workspace->back_count;
        unsigned short after_first = front_end + 1;
        unsigned short after_boundary = after_first + workspace->after_front_count;
        unsigned short after_end = after_boundary + workspace->after_back_count;
        if (front_end - starting_index > 1)
            c_transparency_renderer::sort_plane_and_point(transparent_order, starting_index, front_end, front_boundary, splitter, max_recursive_level, (unsigned short)(current_recursive_level + 1));
        if (after_end - after_first > 1)
            c_transparency_renderer::sort_plane_and_point(
                transparent_order, after_first, after_end, after_boundary, splitter, max_recursive_level, (unsigned short)(current_recursive_level + 1));
        ++g_transparent_sort_partition_count;
    }
}

extern "C" {

// @address 0x8e68a8 g_transparent_sort_mode
unsigned short g_transparent_sort_mode;

}
// @address 0x18fea8 render_player_view_sort_transparents
extern "C" void render_player_view_sort_transparents()
{
    unsigned short buckets[4];
    unsigned short boundary;
    unsigned short indices[c_transparency_renderer::k_maximum_transparent_count];
    s_transparent_sort_workspace workspace;
    c_sorter<s_transparent_types, c_transparency_renderer::k_maximum_transparent_count> &order = c_transparency_renderer::transparent_sorted_order;
    long first = c_transparency_renderer::m_markers[c_transparency_renderer::m_current_marker_index].starting_transparent_index;
    unsigned long count = c_transparency_renderer::m_total_transparent_count;
    order.sort((bool (*)(short, short, const void *))transparent_layer_and_z_sort_proc, first);
    if (g_transparent_sort_mode == _transparent_sort_method_bsp) {
        buckets[0] = first;
        buckets[1] = first;
        buckets[2] = first;
        buckets[3] = first;
        for (long i = first; (unsigned long)i < count; ++i) {
            unsigned short value = order.get_order_entry(i);
            indices[i] = value;
            buckets[c_transparency_renderer::transparents.m_storage[value].sort_layer] = (unsigned short)(i + 1);
        }
        if (buckets[1] == first) buckets[1] = buckets[0];
        if (buckets[2] == first) buckets[2] = buckets[1];
        if (buckets[3] == first) buckets[3] = buckets[2];
        for (long bucket = 0; bucket < 3; ++bucket) {
            unsigned short low = buckets[bucket];
            unsigned short high = buckets[bucket + 1];
            if (high - low >= 2) {
                boundary = (unsigned short)-1;
                render_player_view_find_transparent_boundary(indices, low, high, &boundary);
                unsigned short enabled_end = boundary;
                g_transparent_sort_partition_count = 0;
                c_transparency_renderer::sort_plane_and_point(indices, low, high, enabled_end, &workspace, enabled_end, 0);
            }
        }
        for (long i = first; (unsigned long)i < count; ++i) {
            order.set_order_entry(i, indices[i]);
        }
    }
}

// @address 0x258ec k_widescreen_aspect_ratio
// @address 0x464060 ?render_texture_camera_initialize_for_new_map@@YAXXZ
void render_texture_camera_initialize_for_new_map()
{
    memset(g_render_texture_camera_globals, 0, sizeof(*g_render_texture_camera_globals));
    g_render_texture_camera_globals->active = false;
    g_render_texture_camera_globals->bink_is_active = false;
    g_render_texture_camera_globals->dynamic_lights = false;
    g_render_texture_camera_globals->render_mode = _texture_camera_render_default;
    g_render_texture_camera_globals->position_type = _texture_camera_type_position;
    g_render_texture_camera_globals->target_type = _texture_camera_type_position;
    g_render_texture_camera_globals->orientation_type = _texture_camera_orientation_target_auto;
    g_render_texture_camera_globals->projection_type = _texture_camera_projection_projective;
    g_render_texture_camera_globals->fov_type = _texture_camera_fov_frame_target;
    set_real_point3d(&g_render_texture_camera_globals->position, 0.0f, 0.0f, 0.0f);
    set_real_point3d(&g_render_texture_camera_globals->position_offset_point, 0.0f, 0.0f, 0.0f);
    set_real_point3d(&g_render_texture_camera_globals->target, 1.0f, 0.0f, 0.0f);
    g_render_texture_camera_globals->vertical_fov_radians = 1.0f;
    g_render_texture_camera_globals->aspect_ratio = k_widescreen_aspect_ratio;
    g_render_texture_camera_globals->width = 384;
    g_render_texture_camera_globals->height = 384;
}

// @address 0x233de8 ?render_texture_camera_dispose_from_old_map@@YAXXZ
void render_texture_camera_dispose_from_old_map(void)
{
}

// @address 0x75a1a8 ?m_fov_scale@c_first_person_view@@2MA
float c_first_person_view::m_fov_scale = 0.88f;

// @address 0x7e6c60 ?k_first_person_far_clip_scale@@3MA
float k_first_person_far_clip_scale = 3.2f;


// @address 0x1807a8 ?override_projection@c_first_person_view@@QAAX_N@Z
void c_first_person_view::override_projection(bool scale_far)
{
    render_camera *camera = &rasterizer_camera;
    memcpy(camera, default_rasterizer_camera, sizeof(render_camera));
    float width = (float)(camera->window_pixel_bounds.y1 - camera->window_pixel_bounds.y0);
#if !defined(_XBOX) || defined(__clang__)
    // PC (port/GAME-CHANGES.md, "Custom resolutions"): 1.8 is the 360's full screen, 1152x640: a view wider than the
    // screen is a split-screen one (2 or 3 players), whose weapon is drawn with less field of view. At a custom
    // resolution the screen is wider than 1.8 (21:9) or narrower (16:9), so the test is against the screen itself.
    const float split_aspect_ratio = (float)c_rasterizer::render_globals.k_render_resolution_x / (float)c_rasterizer::render_globals.k_render_resolution_y;
#else
    const float split_aspect_ratio = 1.8f;
#endif
    if (width > 0.0001f)
    {
        if ((float)(camera->window_pixel_bounds.x1 - camera->window_pixel_bounds.x0) / width > split_aspect_ratio)
        {
            if (camera->window_pixel_bounds.y0 > 0)
                camera->vertical_field_of_view *= 0.7f;
            else
                camera->vertical_field_of_view *= 0.73f;
        }
        else
            camera->vertical_field_of_view *= c_first_person_view::m_fov_scale;
    }
    else
        camera->vertical_field_of_view *= c_first_person_view::m_fov_scale;
    float chud_scale = MAX(cortana_effect_get_fov_scale(), 0.0001f);
    camera->vertical_field_of_view /= chud_scale;
    if (scale_far)
    {
        float *far_clip = &camera->z_near;
        *far_clip *= k_first_person_far_clip_scale;
    }
    real_rectangle2d bounds;
    render_camera_build_viewport_frustum_bounds((const render_camera *)camera, &bounds);
    render_projection *projection = &m_render_projection;
    render_camera_build_projection((const render_camera *)camera, &bounds, projection, 0.0f);
    render_setup_window((const render_camera *)camera, projection);
}




void c_player_view::render_submit_visibility()
{
    bool visible = true;
    c_transparency_renderer::reset();
    c_transparency_renderer::push_marker();
    render_player_view_structure_reset(); render_player_view_structure_push();
    ::c_structure_renderer::submit_visibility(visible);
    render_object_markers_reset(); render_player_view_object_push();
    ::c_object_renderer::submit_visibility(visible);
}

extern "C" {


// @address 0x8e6889 g_use_motion_blur_alpha_blend_mode


// @address 0x1152710 g_command_buffer_cache

}

// @address 0x189948 ?render_static_lighting@c_object_renderer@@SAXJ@Z
void c_object_renderer::render_static_lighting(long mesh_part_flags)
{
    c_rasterizer::set_z_buffer_mode(g_using_albedo_sampler ? c_rasterizer::_z_buffer_mode_read : c_rasterizer::_z_buffer_mode_write);
    render_method_submit_single_extern(_render_method_extern_texture_global_target_texaccum);
    render_method_submit_single_extern(_render_method_extern_texture_global_target_normal);
    if (use_command_buffers) {
        if (!g_use_motion_blur_alpha_blend_mode && g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_opaque) {
            g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_opaque;
            D3DDevice_SetRenderState_AlphaBlendEnable(g_rasterizer_device, 0);
        }
        render_objects_set_hiz_stencil_state(&g_command_buffer_cache);
    }
    D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 2);
    D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 15);
    g_render_method_submit_cached_state_enabled = g_disable_render_state_cache_optimization == 0;
    c_object_renderer::render_object_contexts(_entry_point_static_lighting_prt_quadratic, mesh_part_flags);
    render_method_submit_reset_cached_state();
    c_object_renderer::render_object_widgets(_entry_point_static_lighting_sh);
    c_object_renderer::render_unattached_widgets(_entry_point_static_lighting_sh);
}

// @address 0x18f840 player_view_render_first_person_albedo
extern "C" void player_view_render_first_person_albedo(c_first_person_view *first_person_view, long view_index)
{
    c_object_renderer::render_static_lighting(FLAG(_render_object_mesh_part_first_person_squished_bit));
    first_person_view->override_projection(false);
    c_object_renderer::render_static_lighting(FLAG(_render_object_mesh_part_first_person_unsquished_bit));
}



// @address 0x18bd90 atmosphere_fog_interface_set_atmosphere_constants_by_index
extern "C" void atmosphere_fog_interface_set_atmosphere_constants_by_index(long custom_index)
{
    if (c_atmosphere_fog_interface::m_last_custom_index != custom_index) {
        long sky_index = global_scenario->global_atmosphere_settings.index;
        if (sky_index != -1) {
            const c_sky_atm_parameters *definition =
                (const c_sky_atm_parameters *)tag_get('skya', sky_index);
            long count = definition->atmosphere_settings.count;
            if (count > 0 && custom_index >= 0 && custom_index < count) {
                const c_atmosphere_setting *setting = &((const c_atmosphere_setting *)definition->atmosphere_settings.address)[custom_index];
                if (setting) {
                    c_atmosphere_fog_interface::m_last_custom_index = custom_index;
                    s_weighted_atmosphere_parameters parameters = { false };
                    s_cluster_reference cluster;
                    ((c_player_view *)c_player_view::get_global_player_view())->get_starting_cluster(&cluster);
                    atmosphere_fog_interface_accumulate_atmosphere_settings(cluster, setting, &parameters, 1.0f);
                    c_atmosphere_fog_interface::set_constant(&parameters, true, true);
                    return;
                }
            }
        }
        c_atmosphere_fog_interface::disable_atmosphere();
    }
}

// the camera a render texture is drawn from




// NOTE: the shared distance3d helper reorders the subtract/multiply chain at the call below
// (verified by standalone asm diff); this local spelling matches the shipped image, so keep it.
static __forceinline float render_player_view_distance3d(const real_point3d *a, const real_point3d *b)
{
    float dx = a->x - b->x;
    float dz = a->z - b->z;
    float dy = a->y - b->y;
    return sqrtf(dy * dy + (dz * dz + dx * dx));
}


// @address 0x162db0 frame_texture_get_source
extern "C" bool frame_texture_get_source(long frame_texture_index, s_frame_texture_camera *out_camera, c_player_view *player_view)
{
    s_render_texture_camera_globals *globals = g_render_texture_camera_globals;
#if !defined(_XBOX) || defined(__clang__)
    const short width = (short)(globals->width > 0 ? globals->width : 384);
    const short height = (short)(globals->height > 0 ? globals->height : 384);
#else
    const short width = 384;
    const short height = 384;
#endif
    out_camera->width = width;
    out_camera->height = height;
    out_camera->vertical_field_of_view = globals->vertical_fov_radians;
    bool result;
    switch (frame_texture_index) {
    case _dynamic_render_target_type_texture_camera: {
        result = globals->active;
        if (result) {
            object_datum *position_object = NULL;
            bool position_marker_valid = false;
            const real_point3d *target_point = NULL;
            object_datum *target_object = NULL;
            bool target_marker_valid = false;
            object_marker position_marker;
            object_marker target_marker;

            switch (globals->position_type) {
            case _texture_camera_type_marker_id: {
                long object_index = globals->object_index;
                position_object = (object_datum *)object_try_and_get_and_verify_type(object_index, (unsigned long)-1);
                if (position_object) {
                    if (internal_object_get_markers_by_string_id(object_index, globals->marker_index, &position_marker, 1, false)) {
                        position_marker_valid = true;
                        add_points3d(&globals->position_offset_point, &position_marker.matrix.position, &out_camera->position);
                    } else {
                        add_points3d(&position_object->bounding_sphere_center, &globals->position_offset_point, &out_camera->position);
                    }
                } else {
                    render_player_view_texture_camera_off();
                    result = false;
                }
                break;
            }
            case _texture_camera_type_position:
                add_points3d(&globals->position, &globals->position_offset_point, &out_camera->position);
                break;
            }

            switch (globals->target_type) {
            case _texture_camera_type_marker_id: {
                long object_index = globals->target_object_index;
                target_object = (object_datum *)object_try_and_get_and_verify_type(object_index, (unsigned long)-1);
                if (target_object) {
                    if (internal_object_get_markers_by_string_id(object_index, globals->target_marker_id, &target_marker, 1, false)) {
                        target_point = &target_marker.matrix.position;
                        target_marker_valid = true;
                    } else {
                        target_point = &target_object->bounding_sphere_center;
                    }
                } else {
                    render_player_view_texture_camera_off();
                    result = false;
                }
                break;
            }
            case _texture_camera_type_position:
                target_point = &globals->target;
                break;
            }

            if (result) {
                bool look_at_target = false;
                switch (globals->orientation_type) {
                case _texture_camera_orientation_target_auto:
                    look_at_target = true;
                    break;
                case _texture_camera_orientation_position_marker:
                    if (position_marker_valid) {
                        out_camera->forward = position_marker.matrix.forward;
                        out_camera->up = position_marker.matrix.up;
                    } else {
                        look_at_target = true;
                    }
                    break;
                case _texture_camera_orientation_target_marker:
                    if (target_marker_valid) {
                        out_camera->forward = target_marker.matrix.forward;
                        out_camera->up = target_marker.matrix.up;
                    } else {
                        look_at_target = true;
                    }
                    break;
                case _texture_camera_orientation_explicit:
                    out_camera->forward = globals->camera_forward;
                    out_camera->up = globals->camera_up;
                    break;
                case _texture_camera_orientation_attached_object_orient:
                    if (position_object) {
                        out_camera->forward = position_object->forward;
                        out_camera->up = position_object->up;
                    } else {
                        look_at_target = true;
                    }
                    break;
                }

                if (look_at_target) {
                    if (target_point)
                        vector_from_points3d(&out_camera->position, target_point, &out_camera->forward);
                    real_vector3d forward = out_camera->forward;
                    normalize3d(&forward);
                    if (!target_point || !valid_real_normal3d(&forward)) {
                        forward.i = 1.0f;
                        forward.j = 0.0f;
                        forward.k = 0.0f;
                    }
                    real_vector3d left;
                    real_vector3d_build_axes_from_vectors(&forward, global_up3d, &out_camera->forward, &left, &out_camera->up);
                }

                switch (globals->fov_type) {
                case _texture_camera_fov_fixed:
                    out_camera->vertical_field_of_view = globals->vertical_fov_radians;
                    break;
                case _texture_camera_fov_frame_target:
                    if (target_point && target_object) {
                        float radius = target_object->bounding_sphere_radius * globals->vertical_fov_radians;
                        float distance = render_player_view_distance3d(&out_camera->position, &target_object->bounding_sphere_center);
                        out_camera->vertical_field_of_view = (float)atan2(radius, MAX(distance, 0.01f)) * 2.0f;
                    } else {
                        out_camera->vertical_field_of_view = 1.5707964f;
                    }
                    break;
                }
            }
        }
        break;
    }
    case _dynamic_render_target_type_mirror:
        if (globals->active) {
            result = false;
            break;
        }
        result = false;
        break;
    default:
        result = false;
        break;
    }
    out_camera->horizontal_field_of_view = out_camera->vertical_field_of_view;
    return result;
}


// @address 0x18c6f8 ?render_submit_visibility@c_occlusion_view@@UAAXXZ
void c_occlusion_view::render_submit_visibility()
{
    ::c_structure_renderer::submit_visibility(0);
    ::c_object_renderer::submit_visibility(FLAG(_submit_visibility_treat_active_camo_as_opaque) | FLAG(_submit_visibility_ignore_lighting));
}

inline void c_lightmap_shadows_view::render_submit_visibility()
{
    ::c_structure_renderer::submit_visibility(0);
    ::c_object_renderer::submit_visibility(FLAG(_submit_visibility_treat_active_camo_as_opaque) | FLAG(_submit_visibility_ignore_lighting));
}


// @address 0x74ce7a ?render_lightmap_shadows_enabled@@3_NA
bool render_lightmap_shadows_enabled = true;
// @address 0x18be90 player_view_render_lightmap_shadows
extern "C" void player_view_render_lightmap_shadows(c_player_view *p0)
{
    bool use_second = c_screen_postprocess::x_editable_settings.m_postprocess || (screenshot_globals_get()->in_progress != 0);
    rasterizer_setup_targets_static_lighting_alpha_blend(use_second, true);
    if (render_lightmap_shadows_enabled)
    {
        long r = p0->user_index;
        long unit_index = -1;
        s_director_globals *g = g_director_globals;
        if (g->director_info[r].perspective == _director_perspective_first_person)
        {
            long first_person_unit_index = -1;
            if (r != -1)
                first_person_unit_index = player_mapping_globals->output_user_unit_mapping[r];
            unit_index = first_person_unit_index;
            if (first_person_unit_index != -1)
                lightmap_shadows_view_render_first_person(&p0->m_lightmap_shadows_view, first_person_unit_index, p0->player_window_index);
        }
        p0->m_lightmap_shadows_view.render(unit_index);
    }
    D3DDevice_FlushHiZStencil(g_rasterizer_device, static_cast<D3DFHZS_FLUSHTYPE>(0));
}

// @address 0x190f28 ?render_patchy_fog@c_player_view@@IAAXXZ
void c_player_view::render_patchy_fog()
{
    const render_camera *camera = get_rasterizer_camera();
    const render_projection *projection = get_rasterizer_projection();
    m_patchy_fog.render_patchy_fog(&camera->position, &camera->forward, &camera->up, &camera->window_pixel_bounds,
        &camera->window_pixel_bounds, &projection->world_to_view, camera->z_near, projection->projection_matrix);
    m_lights_view.submit_simple_light_draw_list_to_shader();
}



// @address 0x463ed0 ?submit_attachments@c_player_view@@IAAXXZ
void c_player_view::submit_attachments()
{
    long view = this->user_index;
    long iterator;
    s_visible_object_render_visibility *item = c_visible_items::m_items.objects.list_iterator_new(&iterator, c_visible_items::get_objects_starting_index());
    while (item != 0)
    {
        ::c_object_renderer::submit_object_attachments(view, item->object_index);
        item = c_visible_items::m_items.objects.list_iterator_next(&iterator);
    }
    long object_count = c_visible_items::m_items.lights.m_count;
    for (long i = c_visible_items::get_light_starting_index(); i < object_count; ++i)
    {
        long object = c_visible_items::m_items.lights.data[i];
        if (object != -1)
            light_submit_lens_flares(object, g_visibility_globals.collection_input->user_index);
    }
}

extern "C" {
// @address 0x74cd3f g_cinematic_restrict_scissor_rect
// match: existing callers retain distinct point and vector views.


}

static __forceinline rectangle2d render_player_view_get_scissor_bounds(const render_camera *camera)
{
    rectangle2d scissor_bounds = camera->window_pixel_bounds;
    if (inl_cinematic_in_progress() && g_cinematic_restrict_scissor_rect)
    {
        {
            rectangle2d top_bar, bottom_bar;
            get_cinematic_bounds(&scissor_bounds, &top_bar, &bottom_bar);
        }
        calculate_aspect_ratio_scaling();
        real_vector2d scale = g_aspect_ratio_scale;
        interface_scale_rectangle2d_for_xenon_scaler(&scissor_bounds, &scale);
    }
    return scissor_bounds;
}

// @address 0x463bd8 ?render_setup@c_player_view@@UAAXXZ
void c_player_view::render_setup()
{
    c_rasterizer::begin(get_rasterizer_camera()->window_pixel_bounds, render_player_view_get_scissor_bounds(get_rasterizer_camera()));
    render_setup_window(get_rasterizer_camera(), get_rasterizer_projection());
    particle_system_begin_view(user_index);
}

struct c_view;


extern "C" {

// @address 0x83f770 g_view_stack

}




class c_texture_camera_view;

extern "C" {

// @address 0x8e6728 c_rasterizer::g_max_ps_gprs



// @address 0x8e6910 c_render_flags::g_this_frame
// @address 0x4a77c k_reflection_view_vftable

}

static __forceinline void render_player_view_set_texture_camera_gprs_allocation()
{
    if (g_rasterizer_gpr_allocation != c_rasterizer::_gpr_max_to_vertex_shader)
    {
        (*rasterizer_shader_gpr_get_globals())[0] = 128 - c_rasterizer::g_max_ps_gprs;
        (*rasterizer_shader_gpr_get_globals())[1] = c_rasterizer::g_max_ps_gprs;
        g_rasterizer_device->SetShaderGPRAllocation(0, (*rasterizer_shader_gpr_get_globals())[0], (*rasterizer_shader_gpr_get_globals())[1]);
        g_rasterizer_gpr_allocation = c_rasterizer::_gpr_max_to_vertex_shader;
    }
}

static __forceinline bool render_player_view_target_allocated(long target_type)
{
    return g_dynamic_render_target_indices[target_type] != -1;
}

static __forceinline long render_player_view_get_target_index_from_type(long target_type)
{
    return g_dynamic_render_target_indices[target_type];
}

static __forceinline s_dynamic_render_target *render_player_view_get_dynamic_target(long target_index)
{
    return &((s_dynamic_render_target *)g_dynamic_render_targets->data)[datum_index_to_absolute_index(target_index)];
}

static __forceinline long render_player_view_get_frame_texture_target(long target_type, long width, long height, char *name)
{
    long target_index = g_dynamic_render_target_indices[target_type];
#if !defined(_XBOX) || defined(__clang__)
    if (target_index != -1) {
        s_dynamic_render_target *target = render_player_view_get_dynamic_target(target_index);
        long current_width = 0, current_height = 0;
        if (target && target->accumulation_texture.get_width_height(0, &current_width, &current_height) &&
            (current_width != width || current_height != height)) {
            return c_dynamic_render_targets::allocate_target(
                (e_render_target_type)target_type, width, height, target_index, c_render_globals::get_frame_index(), name);
        }
        return target_index;
    }
#endif
    return target_index != -1
        ? target_index
        : c_dynamic_render_targets::allocate_target((e_render_target_type)target_type, width, height, -1, c_render_globals::get_frame_index(), name);
}

static __forceinline void render_player_view_get_render_target_bounds(rectangle2d *bounds)
{
    bounds->y0 = 0;
    bounds->x0 = 0;
    bounds->x1 = (short)c_rasterizer::render_globals.k_render_resolution_x;
    bounds->y1 = (short)c_rasterizer::render_globals.k_render_resolution_y;
}

static __forceinline bool render_player_view_texture_camera_rendered()
{
    return (c_render_flags::g_this_frame >> c_render_flags::_texture_camera_rendered_bit) & 1;
}

static __forceinline void render_player_view_set_texture_camera_rendered()
{
    c_render_flags::g_this_frame |= FLAG(c_render_flags::_texture_camera_rendered_bit);
}



#if !defined(_XBOX) || defined(__clang__)
s_reflection_note g_reflection_notes[k_maximum_reflection_notes];
long g_reflection_note_count;
bool g_reflection_capturing;

// The picture being taken. A side is drawn for a few frames before it is read, so the textures it shows are loaded.
static struct
{
    bool active;
    long id, side, drawn, structure_bsp_index, scenario_index, steady;
    real_point3d position;
} g_reflection_capture;

// What to draw this frame for the Reflections setting: false for nothing.
static bool render_player_view_next_reflection_side(long size)
{
    // How long each has been in use as it is: a texture header may have just been given to another picture, and the
    // renderer learns which picture it holds when it draws it, a few frames behind.
    static s_reflection_note previous[k_maximum_reflection_notes];
    static long previous_count;
    const long notes = g_reflection_note_count;
    g_reflection_note_count = 0;
    for (long i = 0; i < notes; i++)
        for (long j = 0; j < previous_count; j++)
            if (previous[j].texture == g_reflection_notes[i].texture && previous[j].bitmap_index == g_reflection_notes[i].bitmap_index &&
                previous[j].structure_bsp_index == g_reflection_notes[i].structure_bsp_index)
                g_reflection_notes[i].frames = previous[j].frames + 1;
    for (long i = 0; i < notes; i++)
        previous[i] = g_reflection_notes[i];
    previous_count = notes;
    if (g_reflection_capture.scenario_index != global_scenario_index || notes == 0 || size == 0 ||
        (cinematic_globals && cinematic_globals->cinematic_in_progress)) // a cinematic changes every camera's angle
    {
        g_reflection_capture.scenario_index = global_scenario_index;
        g_reflection_capture.steady = 0;
    }
    else if (g_reflection_capture.steady < 60) // a level just entered is still loading
        g_reflection_capture.steady++;
    if (g_reflection_capture.active &&
        (g_reflection_capture.steady == 0 || !structure_bsp_is_active(g_reflection_capture.structure_bsp_index)))
    {
        port_renderer_reflection_abort(g_reflection_capture.id);
        g_reflection_capture.active = false;
    }
    if (g_reflection_capture.steady < 60 || !port_renderer_reflection_ready())
        return false;
    if (g_reflection_capture.active && g_reflection_capture.side == 6)
        g_reflection_capture.active = false;
    for (long i = 0; i < notes && !g_reflection_capture.active; i++)
    {
        if (g_reflection_notes[i].frames < 10)
            continue;
        g_reflection_capture.id = port_renderer_reflection_begin(g_reflection_notes[i].texture, &g_reflection_notes[i].position.x);
        if (g_reflection_capture.id < 0)
            continue;
        g_reflection_capture.active = true;
        g_reflection_capture.side = g_reflection_capture.drawn = 0;
        g_reflection_capture.structure_bsp_index = g_reflection_notes[i].structure_bsp_index;
        g_reflection_capture.position = g_reflection_notes[i].position;
    }
    return g_reflection_capture.active;
}
#endif

// @address 0x162940 ?create_frame_textures@c_player_view@@QAAXJ@Z
void c_player_view::create_frame_textures(long player_window_index)
{
    render_player_view_set_texture_camera_gprs_allocation();
    for (long target_type = _dynamic_render_target_type_texture_camera; target_type <= _dynamic_render_target_type_refraction; target_type++)
    {
        s_render_texture_camera_globals *globals = g_render_texture_camera_globals;
        if (globals->active && globals->bink_is_active && target_type == _dynamic_render_target_type_texture_camera)
        {
#if !defined(_XBOX) || defined(__clang__)
            long target_index = render_player_view_get_frame_texture_target(
                target_type, globals->width > 0 ? globals->width : 384, globals->height > 0 ? globals->height : 384, "texture camera");
#else
            long target_index = render_player_view_get_frame_texture_target(target_type, 384, 384, "texture camera");
#endif
            if (target_index != -1)
            {
                rectangle2d bounds;
                render_player_view_get_render_target_bounds(&bounds);
                s_dynamic_render_target *target = render_player_view_get_dynamic_target(target_index);
                c_reflection_view reflection_view;
                c_view::begin((c_view *)&reflection_view);
                c_rasterizer::begin(bounds, bounds);
                render_setup_window(get_rasterizer_camera(), get_rasterizer_projection());
                g_rasterizer_device->SetRenderTarget(0, target->accumulation_surface);
                rasterizer_set_depth_stencil_surface_direct(target->depth_surface);
                c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
                c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
                c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
                bink_display_frame(&bounds);
                c_rasterizer_texture_ref texture = target->accumulation_texture;
                c_rasterizer::resolve_entire_surface(texture, 0);
                c_view::end();
            }
        }
        else
        {
            s_frame_texture_camera camera;
            if (!frame_texture_get_source(target_type, &camera, this) || render_player_view_texture_camera_rendered())
                continue;
            long target_index = render_player_view_get_frame_texture_target(target_type, camera.width, camera.height, camera.name);
            if (target_index == -1)
                continue;
            s_observer_result observer;
            observer.position = camera.position;
            observer.forward = camera.forward;
            observer.up = camera.up;
            observer.horizontal_field_of_view = camera.horizontal_field_of_view;
            observer.vertical_field_of_view = camera.vertical_field_of_view;
            observer.field_of_view_scale = 1.0f;
            s_dynamic_render_target *target = render_player_view_get_dynamic_target(target_index);
            c_texture_camera_view texture_camera_view;
            texture_camera_view.set_render_flags((g_render_texture_camera_globals->dynamic_lights ? FLAG(c_texture_camera_view::_render_dynamic_lights_bit) : 0) | 188);
            texture_camera_view.set_render_target(target->accumulation_texture, target->albedo_texture, target->normal_texture, -1, c_rasterizer::_surface_depth_stencil);
            texture_camera_view.set_render_target(target->accumulation_surface, target->albedo_surface, target->normal_surface, -1, target->depth_surface);
            texture_camera_view.setup_camera(&observer, -1);
            c_player_view *previous_player_view = c_player_view::get_global_player_view();
            c_player_view::set_global_player_view(&texture_camera_view);
            c_view::begin(&texture_camera_view);
            texture_camera_view.render_texture_camera(player_window_index);
            c_view::end();
            c_player_view::set_global_player_view(previous_player_view);
            render_player_view_set_texture_camera_rendered();
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    if (render_player_view_texture_camera_rendered())
        return;
    const long size = (long)render_quality_reflection_size();
    if (!render_player_view_next_reflection_side(size))
        return;
    // a cube's sides, as the environment mapping shaders look them up (they negate y)
    static const real_vector3d k_side_forward[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, -1, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    static const real_vector3d k_side_up[6] = { { 0, -1, 0 }, { 0, -1, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { 0, -1, 0 }, { 0, -1, 0 } };
    const long side_target_index = render_player_view_get_frame_texture_target(_dynamic_render_target_type_texture_camera, size, size, "reflection");
    if (side_target_index == -1)
        return;
    s_observer_result side_observer = {};
    side_observer.position = g_reflection_capture.position;
    side_observer.forward = k_side_forward[g_reflection_capture.side];
    side_observer.up = k_side_up[g_reflection_capture.side];
    side_observer.horizontal_field_of_view = side_observer.vertical_field_of_view = 1.5707964f;
    side_observer.field_of_view_scale = 1.0f;
    s_dynamic_render_target *side_target = render_player_view_get_dynamic_target(side_target_index);
    c_texture_camera_view side_view;
    side_view.set_render_flags(188);
    side_view.set_render_target(side_target->accumulation_texture, side_target->albedo_texture, side_target->normal_texture, -1, c_rasterizer::_surface_depth_stencil);
    side_view.set_render_target(side_target->accumulation_surface, side_target->albedo_surface, side_target->normal_surface, -1, side_target->depth_surface);
    g_reflection_capturing = true;
    side_view.setup_camera(&side_observer, -1);
    c_player_view *side_previous_view = c_player_view::get_global_player_view();
    const float side_exposure = g_texture_cam_exposure, side_multiplier = g_texture_cam_illum_scale;
    g_texture_cam_exposure = g_texture_cam_illum_scale = 1.0f;
    c_player_view::set_global_player_view(&side_view);
    c_view::begin(&side_view);
    side_view.render_texture_camera(player_window_index);
    c_view::end();
    c_player_view::set_global_player_view(side_previous_view);
    g_reflection_capturing = false;
    g_texture_cam_exposure = side_exposure;
    g_texture_cam_illum_scale = side_multiplier;
    render_player_view_set_texture_camera_rendered();
    if (++g_reflection_capture.drawn < 8)
        return;
    // 1 / distance along the view, which the depth buffer holds scaled and offset: depth * w = a * w + b
    const render_projection *side_projection = side_view.get_rasterizer_projection();
    float side_matrix[4][4];
    combine_projection_and_view_matrix(&side_projection->world_to_view, side_projection->projection_matrix, &side_matrix[0][0]);
    const float *side_z = side_matrix[2], *side_w = side_matrix[3];
    const float side_a = side_z[0] * side_w[0] + side_z[1] * side_w[1] + side_z[2] * side_w[2];
    const float side_b = side_z[3] - side_a * side_w[3];
    const float side_depth_to_inverse[2] = { 1.0f / side_b, -side_a / side_b };
    rasterizer_set_depth_stencil_surface_direct(side_target->depth_surface);
    port_renderer_reflection_side(g_reflection_capture.id, g_reflection_capture.side, side_target->accumulation_texture.get_d3d_texture(),
        side_depth_to_inverse);
    g_reflection_capture.drawn = 0;
    g_reflection_capture.side++;
#endif
}

// @address 0x157108 main_render_view
extern "C" void main_render_view(c_player_view *frame, long player_window_index)
{
    c_view *view = (c_view *)frame;
    c_player_view::set_global_player_view(frame);
    c_view::begin(view);
    g_occlusion_query_globals.conditional_rendering_count = 0;
    frame->create_frame_textures(player_window_index);
    render_prepare_for_window(player_window_index, frame->user_index);
#if !defined(_XBOX) || defined(__clang__)
    port_profile_probe probe = {};
    port_profile_step(&probe, pp_visibility);
#endif
    view->compute_visibility();
#if !defined(_XBOX) || defined(__clang__)
    port_profile_step(&probe, pp_submit_visibility);
#endif
    view->render_submit_visibility();
#if !defined(_XBOX) || defined(__clang__)
    port_profile_step(&probe, pp_view_draw);
#endif
    view->render();
#if !defined(_XBOX) || defined(__clang__)
    port_profile_step(&probe, pp_none);
#endif
    c_view::end();
    c_player_view::set_global_player_view(0);
}

extern "C" {
// @address 0x8e6918 c_render_flags::g_this_window
// @address 0x8e691c c_render_flags::g_last_window
unsigned long c_render_flags::g_last_window;
// @address 0x8e6920 c_render_flags::g_last_windows
unsigned long c_render_flags::g_last_windows[4];
// @address 0x8e6930 c_render_flags::g_active_player_window_index
long c_render_flags::g_active_player_window_index;
}

// @address 0x163278 render_prepare_for_window
extern "C" void render_prepare_for_window(long player_window_index, long user_index)
{
    render_objects_prepare_for_window(user_index);
    lights_prepare_for_window(player_window_index);
    c_render_flags::prepare_for_player_window(player_window_index);
}







// @address 0x18c088 lightmap_shadows_view_render_first_person
extern "C" void lightmap_shadows_view_render_first_person(c_lightmap_shadows_view *view, long object_index, long player_window_index)
{
    if (TEST_BIT(c_performance_throttles::m_current_throttles.throttle_flags, s_performance_throttles::_disable_first_person_shadow_bit))
        return;

    real one = 1.0f;
    real fade = one;
    real shadow_fade = ((unit_datum *)((object_header_datum *)object_header_data->data)[datum_index_to_absolute_index(object_index)].datum)->unit.active_camouflage;
    if (shadow_fade >= 0.0f && shadow_fade <= one)
        fade = one - shadow_fade;

    c_visible_items::push_marker();
    view->compute_visibility(object_index, -1);
    if (object_index != -1)
        c_visibility_collection::postprocess_filter_isolate_shadowing_object(object_index, false);
    view->submit_visibility_and_render(fade, one);
    c_rasterizer::clear_sampler_textures(0xffff);
    c_visible_items::pop_marker();
}



// @address 0x186028 object_renderer_submit_and_render_sky
// match: preserve this caller's unsigned visibility mask.


extern "C" void object_renderer_submit_and_render_sky(unsigned int entry_point_type, unsigned int player_window_index)
{
    unsigned short count = (unsigned short)c_transparency_renderer::m_total_transparent_count;
    long index = ++c_transparency_renderer::m_current_marker_index;
    render_player_view_object_push();
    c_transparency_renderer::m_markers[index].starting_transparent_index = count;
    c_transparency_renderer::transparent_sorted_order.set_count(count);
    c_visible_items::push_marker();
    c_visibility_collection::expand_sky_object(player_window_index);
    c_object_renderer::submit_visibility(entry_point_type == _entry_point_static_lighting_default);
    if (entry_point_type >= _entry_point_albedo)
    {
        if (entry_point_type != _entry_point_albedo)
        {
            if (entry_point_type < _entry_point_static_lighting_per_pixel)
            {
                render_player_view_sort_transparents();
                c_transparency_renderer::render(1);
            }
        }
        else
            c_object_renderer::render_static_lighting(FLAG(_render_object_mesh_part_lit_bit));
    }
    else
        c_object_renderer::render_albedo(FLAG(_render_object_mesh_part_lit_bit));
    c_visible_items::pop_marker();
    c_transparency_renderer::pop_marker();
    render_player_view_object_pop();
}

// --- 0x170090 support types ---






extern "C" {
// @address 0x8e6746 g_render_first_person_active
unsigned char g_render_first_person_active;


}

// @address 0x180108 ?render_first_person@c_player_view@@IAAXXZ
void c_player_view::render_first_person()
{
    short zoom = -1;
    if (user_index != -1)
        zoom = player_control_globals->output_state[user_index].output.desired_zoom_level;
    if (zoom == -1)
    {
        g_render_first_person_active = true;
        c_visible_items::push_marker();
        render_player_view_object_push();

        m_first_person_view.default_rasterizer_camera = &rasterizer_camera;
        m_first_person_view.m_render_camera = m_render_camera;
        m_first_person_view.rasterizer_camera = rasterizer_camera;

        long user = user_index;
        s_director_globals *g = g_director_globals;
        if (user != -1 && g->director_info[user].perspective == _director_perspective_first_person)
        {
            long unit = player_mapping_globals->output_user_unit_mapping[user];
            if (unit != -1)
                render_visibility_add_first_person_object_to_items(user, unit, true, true);
        }
        c_object_renderer::submit_visibility(FLAG(_submit_visibility_first_person));
        c_view::begin(&m_first_person_view);
        c_first_person_view *first_person = &m_first_person_view;
        first_person->override_projection(true);
        c_object_renderer::render_albedo(FLAG(_render_object_mesh_part_first_person_squished_bit) | FLAG(_render_object_mesh_part_cancel_shadows_for_first_person_albedo));
        first_person->override_projection(false);
        c_object_renderer::render_albedo(FLAG(_render_object_mesh_part_first_person_unsquished_bit) | FLAG(_render_object_mesh_part_cancel_shadows_for_first_person_albedo));
        c_view::end();
        c_visible_items::pop_marker();
        g_render_first_person_active = false;
        render_player_view_object_pop();
    }
}

// 0x177218

// @address 0x187290 tron_effect_resolve_and_process_z_camera

#if !defined(_XBOX) || defined(__clang__)
// PC (port/GAME-CHANGES.md, "Custom resolutions"): the window's depth-of-field source (the scope screens' scene
// texture), retail's arithmetic as tron_effect_resolve_and_process_z_camera had it inline: the quarter-size centre of
// a width x height window around its title-safe centre (window pixels), cropped to the scene texture's 9:5.
static void player_view_depth_of_field_source_bounds(int width, int height, real center_x, real center_y,
    rectangle2d *resolve_bounds)
{
    real aspect_ratio = (real)width / (real)height;
    resolve_bounds->x0 = (short)(center_x - (real)(width / 4));
    resolve_bounds->x1 = (short)(center_x + (real)(width / 4));
    resolve_bounds->y0 = (short)(center_y - (real)(height / 4));
    resolve_bounds->y1 = (short)(center_y + (real)(height / 4));

    int resolve_width = resolve_bounds->x1 - resolve_bounds->x0;
    int resolve_height = resolve_bounds->y1 - resolve_bounds->y0;
    if (aspect_ratio > 1.801f) {
        int crop = (resolve_width - (int)floorf((real)resolve_height * 1.8f + 0.5f)) / 2;
        resolve_bounds->x0 += crop;
        resolve_bounds->x1 -= crop;
    } else if (aspect_ratio < 1.7989999f) {
        int crop = (resolve_height - (int)floorf((real)resolve_width * 0.5555556f + 0.5f)) / 2;
        resolve_bounds->y0 += crop;
        resolve_bounds->y1 -= crop;
    }
}

// The sizes c_render_surface_group::create gives the depth camera texture (the region) and the depth it is resolved through
// (53, 54: the region aligned to 32 pixels) for the full-screen view, the largest. At 1152x640 they are retail's 288x160
// and 320x192. The region in the depth's 4x view is half the window's (g_antialiasing_mode 0, the only one Halo 3 uses).
extern "C" void player_view_depth_of_field_source_extents(const rectangle2d *window_bounds, const rectangle2d *title_safe_bounds,
    long *resolve_width, long *resolve_height, long *width, long *height)
{
    rectangle2d bounds;
    player_view_depth_of_field_source_bounds(window_bounds->x1 - window_bounds->x0, window_bounds->y1 - window_bounds->y0,
        (real)(title_safe_bounds->x1 - title_safe_bounds->x0) * 0.5f + (real)title_safe_bounds->x0 - (real)window_bounds->x0,
        (real)(title_safe_bounds->y1 - title_safe_bounds->y0) * 0.5f + (real)title_safe_bounds->y0 - (real)window_bounds->y0,
        &bounds);
    const long x0 = bounds.x0 / 2, y0 = bounds.y0 / 2, x1 = bounds.x1 / 2, y1 = bounds.y1 / 2;
    *width = x1 - x0;
    *height = y1 - y0;
    *resolve_width = ((x1 + 31) & ~31) - (x0 & ~31);
    *resolve_height = ((y1 + 31) & ~31) - (y0 & ~31);
}
#endif

extern "C" void tron_effect_resolve_and_process_z_camera(long player_window_index, const rectangle2d *resolve_rectangle, bool use_fullsize_depth_texture)
{
    if (!TEST_BIT(c_render_flags::g_last_window, c_render_flags::_tron_effect_bit))
        return;

    int width = resolve_rectangle->x1 - resolve_rectangle->x0;
    int height = resolve_rectangle->y1 - resolve_rectangle->y0;
    rectangle2d resolve_bounds = *resolve_rectangle;
    const c_player_view *player_view = c_player_view::get_global_player_view();
#if !defined(_XBOX) || defined(__clang__)
    player_view_depth_of_field_source_bounds(width, height,
        (real)(player_view->rasterizer_camera.window_title_safe_pixel_bounds.x1 -
                  player_view->rasterizer_camera.window_title_safe_pixel_bounds.x0) * 0.5f
            + (real)player_view->rasterizer_camera.window_title_safe_pixel_bounds.x0
            - (real)player_view->rasterizer_camera.window_pixel_bounds.x0,
        (real)(player_view->rasterizer_camera.window_title_safe_pixel_bounds.y1 -
                  player_view->rasterizer_camera.window_title_safe_pixel_bounds.y0) * 0.5f
            + (real)player_view->rasterizer_camera.window_title_safe_pixel_bounds.y0
            - (real)player_view->rasterizer_camera.window_pixel_bounds.y0,
        &resolve_bounds);

    // the copy into the depth camera's texture is the texture's size, through the depth resolve's texels: retail's
    // 288x160 and 1 / 320x192 at 1152x640 (rasterizer_render_targets_screen_size)
    const c_render_surface *scene_texture = g_rasterizer_surface_groups[c_rasterizer::_surface_depth_camera].get_specialized_surface(c_rasterizer::_surface_depth_camera);
    const c_render_surface *depth_resolve = g_rasterizer_surface_groups[c_rasterizer::_surface_depth_camera_depth].get_specialized_surface(c_rasterizer::_surface_depth_camera_depth);
    const real texel_width = 1.0f / (real)depth_resolve->description.m_texture_width;
    const real texel_height = 1.0f / (real)depth_resolve->description.m_texture_height;
    real x_offset = 0.0f;
    real y_offset = 0.0f;
    real x_extent = (real)scene_texture->description.m_texture_width;
    real y_extent = (real)scene_texture->description.m_texture_height;
    long depth_surface = 5;
#else
    real aspect_ratio = (real)width / (real)height;
    real center_x = (real)(player_view->rasterizer_camera.window_title_safe_pixel_bounds.x1 -
                             player_view->rasterizer_camera.window_title_safe_pixel_bounds.x0) * 0.5f
        + (real)player_view->rasterizer_camera.window_title_safe_pixel_bounds.x0
        - (real)player_view->rasterizer_camera.window_pixel_bounds.x0;
    real center_y = (real)(player_view->rasterizer_camera.window_title_safe_pixel_bounds.y1 -
                             player_view->rasterizer_camera.window_title_safe_pixel_bounds.y0) * 0.5f
        + (real)player_view->rasterizer_camera.window_title_safe_pixel_bounds.y0
        - (real)player_view->rasterizer_camera.window_pixel_bounds.y0;
    resolve_bounds.x0 = (short)(center_x - (real)(width / 4));
    resolve_bounds.x1 = (short)(center_x + (real)(width / 4));
    resolve_bounds.y0 = (short)(center_y - (real)(height / 4));
    resolve_bounds.y1 = (short)(center_y + (real)(height / 4));

    int resolve_width = resolve_bounds.x1 - resolve_bounds.x0;
    int resolve_height = resolve_bounds.y1 - resolve_bounds.y0;
    if (aspect_ratio > 1.801f) {
        int crop = (resolve_width - (int)floorf((real)resolve_height * 1.8f + 0.5f)) / 2;
        resolve_bounds.x0 += crop;
        resolve_bounds.x1 -= crop;
    } else if (aspect_ratio < 1.7989999f) {
        int crop = (resolve_height - (int)floorf((real)resolve_width * 0.5555556f + 0.5f)) / 2;
        resolve_bounds.y0 += crop;
        resolve_bounds.y1 -= crop;
    }

    real x_offset = 0.0f;
    real y_offset = 0.0f;
    real x_extent = 288.0f;
    real y_extent = 160.0f;
    long depth_surface = 5;
#endif
#if !defined(_XBOX) || defined(__clang__)
    if (g_antialiasing_mode == c_rasterizer::_res_8_x_3_half_height && rasterizer_render_targets_side_by_side())
    {
        // Side by side (render/splitscreen_layout_setting.h): the full-screen view's halving, on that view's depth.
        depth_surface = c_rasterizer::_surface_depth_stencil_tron_edram_8x3;
        resolve_bounds.x0 /= 2;
        resolve_bounds.y0 /= 2;
        resolve_bounds.x1 /= 2;
        resolve_bounds.y1 /= 2;
        x_extent = (real)(resolve_bounds.x1 - resolve_bounds.x0);
        y_extent = (real)(resolve_bounds.y1 - resolve_bounds.y0);
    }
    else
#endif
    switch (g_antialiasing_mode) {
    case 0:
        resolve_bounds.x0 /= 2;
        resolve_bounds.y0 /= 2;
        resolve_bounds.x1 /= 2;
        resolve_bounds.y1 /= 2;
        break;
    case 1:
        resolve_bounds.x0 /= 2;
        x_offset = 0.0f;
#if !defined(_XBOX) || defined(__clang__)
        x_extent = (real)scene_texture->description.m_texture_width * 0.5f;
#else
        x_extent = 144.0f;
#endif
        resolve_bounds.x1 /= 2;
        break;
    case 3:
        resolve_bounds.x0 /= 2;
        depth_surface = 6;
        x_offset = 0.0f;
#if !defined(_XBOX) || defined(__clang__)
        x_extent = (real)scene_texture->description.m_texture_width * 0.5f;
#else
        x_extent = 144.0f;
#endif
        resolve_bounds.x1 /= 2;
        break;
    }

    int remainder = resolve_bounds.x0 & 31;
    if (remainder != 0) {
        resolve_bounds.x0 -= remainder;
        x_offset = (real)remainder;
        x_extent += (real)remainder;
    }
    remainder = resolve_bounds.x1 & 31;
    if (remainder != 0)
        resolve_bounds.x1 = resolve_bounds.x1 - remainder + 32;
    remainder = resolve_bounds.y0 & 31;
    if (remainder != 0) {
        resolve_bounds.y0 -= remainder;
        y_offset = (real)remainder;
        y_extent += (real)remainder;
    }
    remainder = resolve_bounds.y1 & 31;
    if (remainder != 0)
        resolve_bounds.y1 = resolve_bounds.y1 - remainder + 32;

    c_rasterizer::set_render_target(0, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    c_rasterizer::set_depth_stencil_surface((c_rasterizer::e_surface)depth_surface);
    c_rasterizer::resolve_surface(c_rasterizer::_surface_depth_camera_depth, 4, &resolve_bounds, 0, 0);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_none);
    c_screen_postprocess::setup_rasterizer_for_postprocess(false);
    c_rasterizer::set_aliased_surface_as_texture(1, c_rasterizer::_surface_depth_camera_stencil);
#if !defined(_XBOX) || defined(__clang__)
    real_rectangle2d texcoords = { x_offset * texel_width, x_extent * texel_width, y_offset * texel_height, y_extent * texel_height };
#else
    real_rectangle2d texcoords = { x_offset * 0.003125f, x_extent * 0.003125f, y_offset * 0.0052083335f, y_extent * 0.0052083335f };
#endif
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_none);
    c_screen_postprocess::copy(c_rasterizer_globals::_shader_sniper_scope, c_rasterizer::_surface_depth_camera_depth, c_rasterizer::_surface_depth_camera, c_rasterizer::_sampler_filter_point,
        c_rasterizer::_sampler_address_clamp, global_invalid_dead_point.z, 1000.0f, global_invalid_dead_point.z, 1.0f, &texcoords);
    c_rasterizer::resolve_surface(c_rasterizer::_surface_depth_camera, 0, 0, 0, 0);
}

extern "C" {

// @address 0x75a180 g_distortion_conditional_rendering_index
long g_distortion_conditional_rendering_index = -1;
}
static __forceinline bool render_player_view_get_distortion_active()
{
    if (chud_contain_turbulence) {
        c_render_globals::set_distortion_active(true);
        c_render_globals::set_distortion_visible(true);
    }
    return c_render_globals::get_distortion_active();
}

// @address 0x188928 player_view_submit_distortions
extern "C" void player_view_submit_distortions(c_player_view *player_view)
{
    if (!render_player_view_get_distortion_active() || !c_screen_postprocess::x_editable_settings.m_postprocess)
        return;
    c_transparency_renderer::push_marker();
    long window_index = player_view->user_index;
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_read);
    s_effects_particle_system_list *list = &g_particle_system_lists[2];
    for (long i = 0; i < list->count; ++i) {
        s_effects_particle_system_entry *entry = &list->entries[i];
        c_particle_system *system = &((c_particle_system *)g_particle_system_data_array->data)[(unsigned short)entry->datum_index];
        particle_system_render(system, window_index, entry->first_person, _effect_pass_distortion);
    }
    if (c_render_globals::get_distortion_visible()) {
        rectangle2d bounds;
        long occlusion_result;
        bounds.y0 = player_view->rasterizer_camera.window_pixel_bounds.y0 / 2;
        bounds.x0 = player_view->rasterizer_camera.window_pixel_bounds.x0 / 2;
        bounds.y1 = player_view->rasterizer_camera.window_pixel_bounds.y1 / 2;
        bounds.x1 = player_view->rasterizer_camera.window_pixel_bounds.x1 / 2;
#if !defined(_XBOX) || defined(__clang__)
        // Side by side (render/splitscreen_layout_setting.h), the view is not multisampled: halved, as the full-screen one.
        if (player_view->splitscreen_res_index != c_rasterizer::_res_8_x_3_half_height || !rasterizer_render_targets_side_by_side())
#endif
        switch (player_view->splitscreen_res_index) {
        case c_rasterizer::_res_half_width:
        case c_rasterizer::_res_8_x_3_half_height:
            bounds.y0 *= 2;
            bounds.y1 *= 2;
            break;
        case c_rasterizer::_res_half_size:
            bounds.x0 *= 2;
            bounds.x1 *= 2;
            bounds.y0 *= 2;
            bounds.y1 *= 2;
            break;
        }
        render_method_submit_single_extern(_render_method_extern_texture_global_target_z);
        c_player_render_camera_iterator camera_iterator;
        bool special = !c_rasterizer::get_is_tiling_enabled() && camera_iterator.get_window_count() == 1;
        rasterizer_setup_targets_distortion(&bounds, special);
        rasterizer_occlusion_submit(k_occlusion_query_type_distortion,
            FLAG(_occlusion_query_rendering_type_conditional_bit) | FLAG(_occlusion_query_dont_cull_geometry), 0, player_view->player_window_index,
            player_view_handle_occlusion_callback);
        rasterizer_occlusions_get_result(k_occlusion_query_type_distortion, 0, player_view->player_window_index, &occlusion_result, &g_distortion_conditional_rendering_index);
        if (g_distortion_conditional_rendering_index != -1)
            D3DDevice_BeginConditionalRendering(g_rasterizer_device, g_distortion_conditional_rendering_index);
        c_rasterizer::resolve_surface(c_rasterizer::_surface_distortion, 0, &bounds, bounds.x0, bounds.y0);
        if (g_distortion_conditional_rendering_index != -1)
            D3DDevice_EndConditionalRendering(g_rasterizer_device);
    }
    c_transparency_renderer::pop_marker();
}



void c_player_view::render_lens_flares()
{
    g_using_albedo_sampler = false;
    int enabled = true;
    g_rasterizer_device->SetPixelShaderConstantB(0, &enabled, 1);
    rasterizer_occlusions_retrieve(player_window_index);
    lens_flares_render(user_index);
    bool albedo = c_rasterizer::surface_valid(c_rasterizer::_surface_albedo);
    g_using_albedo_sampler = albedo;
    int disabled = !albedo;
    g_rasterizer_device->SetPixelShaderConstantB(0, &disabled, 1);
}

long c_player_view::get_player_view_user_index()
{
    return user_index;
}




void render_player_view_build_lighting(
    c_lights_view *lights, long user, long window, D3DSurface *surface0, D3DSurface *surface1, D3DSurface *surface2)
{
    lights->render_target0 = surface0;
    lights->render_target1 = surface1;
    lights->m_user_index = user;
    lights->depth_stencil = surface2;
    lights->fade_and_process_highest_priority_visible_lights(user, window, c_performance_throttles::m_current_throttles.cpu_dynamic_light_max_count, true, false, lights->exposure,
        reinterpret_cast<void (*)(int, int, float, void *)>(&render_cpu_light_callback));
}


extern "C" {

// @address 0x74cb02 g_motion_blur_enabled

// @address 0x84790c g_rasterizer_resolved_surface_mask

}

static __forceinline c_director *render_player_view_get_director(long user)
{
    return g_director_globals->directors[user].get_director();
}

static __forceinline bool render_player_view_clear_cooperative_albedo(c_player_view *view)
{
    return game_is_playback() && game_globals->options.game_mode == _game_mode_campaign &&
        render_player_view_get_director(view->user_index)->get_type() == _director_mode_saved_film &&
        render_player_view_get_director(view->user_index)->get_camera()->get_type() == _camera_mode_flying;
}

static __forceinline void render_player_view_set_vertex_shader_constant_owned(long start_register, long count, const float *constants)
{
    D3DVECTOR4 *data = D3DDevice_GpuBeginShaderConstantF4(g_rasterizer_device, false, start_register, count);
    memcpy(data, constants, count * sizeof(D3DVECTOR4));
}

static __forceinline void render_player_view_submit_albedo_lights(c_lights_view *lights, long start_register)
{
    c_lights_view *const *lights_ref = &lights;
    int constants[4];
    constants[0] = (*lights_ref)->m_simple_light_count;
    constants[1] = 0;
    constants[2] = 5;
    constants[3] = 0;
    g_rasterizer_device->SetVertexShaderConstantI(0, constants, 1);
    if (lights->m_simple_light_count > 0)
    {
        render_player_view_set_vertex_shader_constant_owned(start_register, 80, lights->simple_light_data);
    }
}

// @address 0x17e7a8 ?render_albedo@c_player_view@@IAA_NXZ
bool c_player_view::render_albedo()
{
    bool result = false;
    c_rasterizer::end_high_quality_blend();
    c_rasterizer::setup_targets_albedo(false);
    if (render_player_view_clear_cooperative_albedo(this))
    {
        c_rasterizer::clear(c_rasterizer::_clear_target0, 0x707070, 1.0f, 0);
    }
    c_render_globals::set_skinning_constants_owned(true);
    g_rasterizer_device->m_Pending.m_Mask[0] &= 0xf00000000000007fui64;
    if (g_rasterizer_gpr_allocation != c_rasterizer::_gpr_decorator_allocation)
    {
        (*rasterizer_shader_gpr_get_globals())[0] = 75;
        (*rasterizer_shader_gpr_get_globals())[1] = 53;
        g_rasterizer_device->SetShaderGPRAllocation(0, 75, 53);
        g_rasterizer_gpr_allocation = c_rasterizer::_gpr_decorator_allocation;
    }
    rasterizer_setup_render_target_globals_with_exposure(m_render_exposure, m_illum_render_scale, c_camera_fx_values::g_HDR_target_stops, false);
    render_player_view_submit_albedo_lights(&m_lights_view, 16);
    bool &decorator_albedo = g_use_motion_blur_alpha_blend_mode;
    if (g_motion_blur_enabled)
    {
        if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_motion_blur_static)
        {
            blend_state_value blend_state = { 0xe0001 };
            g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_motion_blur_static;
            g_rasterizer_device->SetRenderState(D3DRS_BLENDFACTOR, 0);
            rasterizer_set_packed_blend_state(g_rasterizer_device, 0, blend_state);
        }
        decorator_albedo = true;
    }
    c_structure_renderer::render_decorators();
    if (g_motion_blur_enabled)
    {
        decorator_albedo = false;
        if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_opaque)
        {
            g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_opaque;
            rasterizer_set_alpha_blend_mode(g_rasterizer_device, c_rasterizer::_alpha_blend_opaque);
        }
    }
    c_rasterizer::set_gprs_allocation(c_rasterizer::_gpr_default);
    if (!TEST_BIT(c_render_flags::g_last_window, c_render_flags::_tron_effect_bit))
        render_first_person();
    c_object_renderer::render_albedo(FLAG(_render_object_mesh_part_lit_bit));
    c_structure_renderer::render_albedo();
    object_renderer_submit_and_render_sky(_entry_point_default, player_window_index);
    c_rasterizer::disown_vertex_shader_constants(16, 212);
    c_render_globals::set_skinning_constants_owned(false);
    c_player_view::render_albedo_decals(true, true);
    if (!(D3DDevice_GetDeviceState(g_rasterizer_device) & 1))
        tron_effect_resolve_and_process_z_camera(player_window_index, &get_rasterizer_camera()->window_pixel_bounds, false);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_albedo);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_normal);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
    if (TEST_BIT(c_render_flags::g_last_window, c_render_flags::_tron_effect_bit))
        render_first_person();
    if (D3DDevice_GetDeviceState(g_rasterizer_device) & 1)
    {
        c_rasterizer::resolve_surface_tiled(c_rasterizer::_surface_depth_stencil, 4, false, true);
        const c_render_surface *surface =
            render_texture_slot_get_surface(&g_rasterizer_surface_groups[c_rasterizer::_surface_depth_stencil], 3, c_rasterizer::g_screen_resolution, 0);
        g_rasterizer_resolved_surface_mask[surface->index >> 5] |= 1 << (surface->index & 31);
    }
    else
    {
        const rectangle2d *bounds = &get_rasterizer_camera()->window_pixel_bounds;
        c_rasterizer::resolve_surface(c_rasterizer::_surface_depth_stencil, 4, bounds, bounds->x0, bounds->y0);
    }
    c_rasterizer::begin_high_quality_blend();
    if (rasterizer_end_albedo(&get_rasterizer_camera()->window_pixel_bounds))
        result = true;
    return result;
}

extern "C" {
// @address 0x8e6724 c_rasterizer::g_max_vs_gprs
// @address 0x8e6758 render_debug_depth_render
}

// @address 0x75a174 ?render_debug_depth_render_scale_r@@3MA
float render_debug_depth_render_scale_r = 9.0f;
// @address 0x75a178 ?render_debug_depth_render_scale_g@@3MA
float render_debug_depth_render_scale_g = 10.0f;
// @address 0x75a17c ?render_debug_depth_render_scale_b@@3MA
float render_debug_depth_render_scale_b = 9.0f;

static __forceinline void render_player_view_set_static_lighting_gprs_allocation()
{
    if (g_rasterizer_gpr_allocation != c_rasterizer::_gpr_max_to_pixel_shader)
    {
        (*rasterizer_shader_gpr_get_globals())[0] = c_rasterizer::g_max_vs_gprs;
        (*rasterizer_shader_gpr_get_globals())[1] = 128 - c_rasterizer::g_max_vs_gprs;
        g_rasterizer_device->SetShaderGPRAllocation(0, (*rasterizer_shader_gpr_get_globals())[0], (*rasterizer_shader_gpr_get_globals())[1]);
        g_rasterizer_gpr_allocation = c_rasterizer::_gpr_max_to_pixel_shader;
    }
}

static __forceinline void set_alpha_blend_mode_cached(long mode)
{
    if (g_rasterizer_alpha_blend_mode != mode)
    {
        g_rasterizer_alpha_blend_mode = mode;
        if (mode == c_rasterizer::_alpha_blend_motion_blur_static)
        {
            D3DBLENDSTATE blend_state = { 1, 0, 0, 14, 0, 0 };
            g_rasterizer_device->SetRenderState(D3DRS_BLENDFACTOR, 0);
            g_rasterizer_device->SetBlendState(0, blend_state);
        }
        else
            rasterizer_set_alpha_blend_mode(g_rasterizer_device, mode);
    }
}

static const long *render_player_view_get_depth_render_address()
{
    return &render_debug_depth_render;
}

// @address 0x188e08 ?render_static_lighting@c_player_view@@IAAXXZ
void c_player_view::render_static_lighting()
{
    real_matrix4x3 camera;
    get_player_render_camera_orientation(&camera);
    bool hdr_alpha_blend = c_screen_postprocess::x_editable_settings.m_postprocess || screenshot_globals_get()->in_progress;
    c_rasterizer::setup_targets_static_lighting(m_render_exposure, m_illum_render_scale, hdr_alpha_blend, c_camera_fx_values::g_HDR_target_stops, true);
    if (inl_cinematic_in_progress())
        cinematic_clear_letterbox_bars(hdr_alpha_blend);
    m_lights_view.submit_simple_light_draw_list_to_shader();
    c_rasterizer::end_high_quality_blend();
    render_player_view_set_static_lighting_gprs_allocation();

    long window_index = user_index;
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
    s_effects_particle_system_list *list = g_particle_system_lists;
    for (long i = 0; i < list->count; ++i)
    {
        s_effects_particle_system_entry *entry = &list->entries[i];
        c_particle_system *system = &((c_particle_system *)g_particle_system_data_array->data)[(unsigned short)entry->datum_index];
        particle_system_render(system, window_index, entry->first_person, _effect_pass_opaque);
    }
    g_rasterizer_device->m_Pending.m_Mask[0] &= 0xf00000000000007fui64;
    c_render_globals::set_skinning_constants_owned(true);

    if (render_debug_depth_render <= 0)
    {
        if (g_motion_blur_enabled)
        {
            set_alpha_blend_mode_cached(c_rasterizer::_alpha_blend_motion_blur_static);
            g_use_motion_blur_alpha_blend_mode = true;
        }
        c_object_renderer::render_static_lighting(FLAG(_render_object_mesh_part_lit_bit));
        structure_renderer_render_static_lighting();
        object_renderer_submit_and_render_sky(_entry_point_albedo, player_window_index);
        if (g_motion_blur_enabled)
        {
            g_use_motion_blur_alpha_blend_mode = false;
            set_alpha_blend_mode_cached(c_rasterizer::_alpha_blend_opaque);
        }
    }
    if (render_debug_depth_render != 0)
    {
        c_screen_postprocess::setup_rasterizer_for_postprocess(false);
        if (render_debug_depth_render < 0)
            set_alpha_blend_mode_cached(c_rasterizer::_alpha_blend_additive);
        long shader = abs(render_debug_depth_render) == 1 ? c_rasterizer_globals::_shader_gradient : c_rasterizer_globals::_shader_double_gradient;
        if (c_rasterizer::set_explicit_shaders(shader, _vertex_type_screen, _transfer_vertex_none, _entry_point_default))
        {
            c_rasterizer::set_aliased_surface_as_texture(0, c_rasterizer::_surface_depth_stencil);
            c_rasterizer::set_sampler_address_mode(0, c_rasterizer::_sampler_address_clamp, c_rasterizer::_sampler_address_clamp,
                c_rasterizer::_sampler_address_clamp);
            c_rasterizer::set_sampler_filter_mode(0, c_rasterizer::_sampler_filter_point);
            real_vector4d constants;
            constants.n[0] = (float)pow(2.0, (double)render_debug_depth_render_scale_r);
            constants.n[1] = (float)pow(2.0, (double)render_debug_depth_render_scale_g);
            constants.n[2] = (float)pow(2.0, (double)render_debug_depth_render_scale_b);
            constants.n[3] = 1.0f;
            c_rasterizer::set_pixel_shader_constant(2, 1, &constants);
            c_rasterizer::draw_fullscreen_quad(
                c_rasterizer::get_surface_height(c_rasterizer::_surface_depth_stencil), c_rasterizer::get_surface_width(c_rasterizer::_surface_depth_stencil));
        }
        set_alpha_blend_mode_cached(c_rasterizer::_alpha_blend_opaque);
    }
    c_rasterizer::disown_vertex_shader_constants(16, 212);
    c_render_globals::set_skinning_constants_owned(false);
    c_decal_system::render_all(c_decal_definition::_pass_post_static_lighting);
    c_rasterizer::begin_high_quality_blend();
}


static __forceinline void render_player_view_first_person_begin_alpha_blend()
{
    if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_motion_blur_inhibit)
    {
        g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_motion_blur_inhibit;
        blend_state_value blend_state = { 0xe0001 };
        g_rasterizer_device->SetRenderState(D3DRS_BLENDFACTOR, (DWORD)-1);
        rasterizer_set_packed_blend_state(g_rasterizer_device, 0, blend_state);
    }
}

static __forceinline void render_player_view_first_person_push_objects()
{
    s_render_object_globals *globals = g_render_object_globals;
    long *marker = &globals->marker_index;
    ++*marker;
    globals->object_render_context_starting_index[*marker] = globals->object_render_context_count;
    globals->context_mesh_part_starting_index[*marker] = globals->total_context_mesh_part_count;
}

// @address 0x18f508 player_view_render_first_person_effects
extern "C" void player_view_render_first_person_effects(c_player_view *view, unsigned char render_effects)
{
    short zoom = -1;
    if (view->user_index != -1)
        zoom = player_control_globals->output_state[view->user_index].output.desired_zoom_level;
    if (zoom != -1)
        return;

    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
    view->m_lights_view.submit_simple_light_draw_list_to_shader();

    c_transparency_renderer::push_marker();
    c_visible_items::push_marker();
    render_player_view_first_person_push_objects();

    render_camera *rasterizer_camera = &view->rasterizer_camera;
    view->m_first_person_view.default_rasterizer_camera = rasterizer_camera;
    view->m_first_person_view.m_render_camera = view->m_render_camera;
    view->m_first_person_view.rasterizer_camera = *rasterizer_camera;

    c_view::begin(&view->m_first_person_view);

    if (!render_effects)
    {
        render_method_submit_single_extern(_render_method_extern_texture_global_target_texaccum);
        render_method_submit_single_extern(_render_method_extern_texture_global_target_normal);
    }
    c_first_person_view *first_person_view = &view->m_first_person_view;
    first_person_view->override_projection(true);

    long user_index = view->user_index;
    s_director_globals *director_globals = (s_director_globals *)g_director_globals;
    if (user_index != -1 && director_globals->director_info[user_index].perspective == _director_perspective_first_person)
    {
        long player_index = player_mapping_globals->output_user_unit_mapping[user_index];
        if (player_index != -1)
            render_visibility_add_first_person_object_to_items(user_index, player_index, true, true);
    }
    c_object_renderer::submit_visibility(FLAG(_submit_visibility_transparents) | FLAG(_submit_visibility_first_person));

    if (!render_effects)
    {
        c_rasterizer::set_using_albedo_sampler(true);
        if (g_motion_blur_enabled)
        {
            render_player_view_first_person_begin_alpha_blend();
            g_use_motion_blur_alpha_blend_mode = 1;
        }
        player_view_render_first_person_albedo(first_person_view, view->user_index);
        if (g_motion_blur_enabled)
        {
            g_use_motion_blur_alpha_blend_mode = 0;
            set_alpha_blend_mode_cached(c_rasterizer::_alpha_blend_opaque);
        }
    }
    else
    {
        effects_render_pass(view->user_index, _effect_pass_first_person);
        c_rasterizer::set_using_albedo_sampler(false);
        render_method_submit_single_extern(_render_method_extern_texture_global_target_z);
        render_method_submit_single_extern(_render_method_extern_scene_ldr_texture);
        render_player_view_initialize_window_bounds(&rasterizer_camera->window_pixel_bounds, &rasterizer_camera->render_pixel_bounds);
        render_player_view_sort_transparents();
        c_transparency_renderer::render(true);
    }

    c_view::end();
    c_visible_items::pop_marker();
    c_object_renderer::pop_marker();
    c_transparency_renderer::pop_marker();
    c_rasterizer::set_using_albedo_sampler(c_rasterizer::surface_valid(c_rasterizer::_surface_albedo));
}

t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_texture_camera_globals_allocator> g_render_texture_camera_globals_allocator;
