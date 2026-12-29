// graphicslibxbox/render_objects_static_lighting.obj: from the records 0xd1468 0xf0608 0x149590 0x149720 0x149a00 0x149a20 0x159710 0x159b10 0x159f78 0x15a168 0x15a430 0x15b500 0x15be20 0x15beb0 0x15c608 0x15ca08 0x1634d0 0x16aa78 0x1706b0 0x17c5b8 0x23d820 0x23d9f8 0x44cbd0 0x44eb80 0x44eb98 0x44ec60 0x44f448 0x44f740 0x44f7d0 0x51e398 0x57f068 0x5804a0 0x5805b0 0x580628
// @address 0xe1290 ?arccosine@@YAMM@Z
// @address 0x1201f0c g_director_globals
// @address 0x815390 g_object_marker_globals
// @address 0x8e6738 ?x_current_player_view@c_player_view@@1PAV1@A
// @address 0xa09f50 g_visibility_globals
// @address 0x1201fdc g_screen_effect_data
// @address 0x1202078 g_object_message_queue
// @address 0x12020c0 g_cinematic_light_globals
// @compiler xdk6130
// @address 0x1201f10 g_cached_object_render_states
// @flags /TP /O2 /Oc
// @address 0x1004d0 ?interpolate_scalar@@YAXPAMMM@Z
// @address 0x159790 ?object_get_cached_render_state@@YAJJ@Z
// @address 0x16a4a0 ?render_object_is_first_person@@YA_NJJ@Z
// @address 0x16be90 ?interpolate_value_perceptual@@YAMMMM@Z
// @address 0x16bf20 ?render_object_update_change_colors@@YAXJ_N@Z
// @address 0x180728 ?object_visibility_new@c_visibility_collection@@SAXPAUs_visible_object_render_visibility@@@Z
// @address 0x18c630 object_get_cached_render_lighting
// @address 0x24e3d0 ?accumulate_settings@s_screen_effect_settings@@QAAXPBU1@M@Z
// @address 0x4639e8 xmmatrix_determinant
// @address 0x465998 __tls_set_g_cached_object_render_states_allocator
// @address 0x466558 ?render_object_invalidate_render_state@@YAXJ@Z
// @address 0x337248 ?add_message@?$t_message_queue@Us_object_render_thread_message@@$0IAA@@@QAAXPBUs_object_render_thread_message@@@Z
// @address 0x1fccf8 ?data_set_new_base_address@@YAXPAPAUs_data_array@@PAU1@@Z
// @address 0xbac50 ?datum_new@@YAJPAUs_data_array@@@Z
// @address 0xbc528 ?object_try_and_get_and_verify_type@@YAPAXJK@Z
// @address 0x32d308 ?reset_object_cached_render_state@@YAXJ@Z

#include "tag_files/string_ids.h"
#include "render/render_static_lighting_storage.h"
#include "camera/saved_film_director_storage.h"
#include "objects/cinematic_light_globals.h"
#include "main/main_loop_globals.h"
#include "game/players_globals_types.h"
#include "objects/object_render_state_tls.h"
#include "math/real_constant_pool.h"
#include "render/render_transparency_globals.h"
#include "visibility/visible_items_types.h"
#include "visibility/visible_items.h"
#include "render/render_objects_globals.h"
#include "ai/ai_dialogue_globals.h"
#include "camera/camera_fx_settings.h"
#include "objects/object_reference_types.h"
#include "math/real_math_globals.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "math/matrix_math_types.h"
#include "memory/data_types.h"
#include "memory/data.h"
#include "memory/datum_index_inlines.h"
#include "tag_files/tag_types.h"
#include "objects/object_datum.h"
#include "memory/static_arrays.h"
#include "cseries/cseries.h"
#include <ppcintrinsics.h>
#include <vectorintrinsics.h>
#include <string.h>
#include "render/views/player_view_types.h"
#include "objects/object_definitions.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_globals.h"
#include <math.h>
#include "cache/restricted_memory_regions.h"
#include "cache/restricted_memory_regions_inline.h"
#include "game/game.h"
#include "scenario/scenario_tag.h"
#include "scenario/cluster_reference_helpers.h"
#include "render/render_camera_types.h"
#include "cache/restricted_memory.h"
#include "memory/tls_globals.h"
#if !defined(_XBOX) || defined(__clang__)
#include "../../port/sdk/runtime/port_config.h"
#endif
#include "cache/restricted_memory_registration.h"
#include "objects/objects.h"
#include "objects/object_header.h"
#include "simulation/simulation.h"
#include "geometry/geometry_sampling.h"
#include "render/render.h"
#include "render/render_objects_static_lighting.h"
#include "scenario/scenario_definitions.h"
#include "objects/lights.h"
#include "objects/object_lights.h"
#include "render/render_visibility_collection.h"
#include "render/views/render_player_view.h"
#include "units/vehicles.h"
#include "cache/restricted_memory_layout.h"
#include "geometry/geometry_sampling_types.h"
#include "game/game_time_types.h"
#include "effects/transparent_sort_layer_types.h"
#include "render/render_objects_static_lighting_hierarchy_levels_types.h"
#include "render/render_object_info.h"
#include "scenario/scenario.h"
#include "cache/cache_files.h"
#include "math/function_definitions.h"
#include "effects/screen_effect_datum.h"
#include "models/model_types.h"
#include "cutscene/cinematic_globals_types.h"
#include "game/player_mapping_types.h"
#include "models/render_model_definitions.h"
#include "render/render_transparents.h"
#include "render/render_objects.h"
#include "render/render_objects_static_lighting_imports.h"
#include "objects/object_marker_access.h"
#include "saved_games/saved_film_globals.h"
#include "scenario/scenario_lightmap_types.h"
#include "camera/director_globals_types.h"
#include "units/biped_types.h"
#include "render/render_visibility_cached_state_types.h"
#include "render/render_lighting_types.h"
#include "cubemaps/cubemap_sample.h"
#include "render/shader_extern_info_types.h"
#include "objects/object_render_thread_message.h"
#include "multithreading/message_queue.h"
#include "math/xenon_matrix_types.h"
#include "rasterizer/xenon/xenon_matrix.h"
#include "effects/screen_effect_definition_types.h"
#include "scenario/scenario_lightmap_lighting_types.h"
#include "effects/effect_lightprobes.h"
#include "render/lighting_interface.h"
#include "objects/light_cinematic_types.h"
#include "render/scripted_exposure.h"
#include "render/render_camera_projection.h"
#include "render/render_lightmap_shadows_globals.h"
#include "rasterizer/rasterizer_performance_throttles.h"
#include "units/unit_types.h"
#include "camera/camera_types.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "objects/object_marker_globals_types.h"
#include "units/vehicle_types.h"
#include "cseries/cseries_wrapped.h"
#include <stdlib.h>
#include "units/giant_definitions.h"
#include "memory/datum_index.h"
#include "math/random_math_range.h"
#include "objects/scenery.h"
#include "render/render_first_person_globals_types.h"
#include "game/director_perspective_types.h"

// @address 0x7e6c64 g_render_object_time_fade_scale
extern "C" {
float g_render_object_time_fade_scale = 3.125f;
}

// @address 0x847b38 render_object_globals
s_render_object_first_person_globals render_object_globals;

class c_camera_fx_values;
struct s_effect_lightprobe_result;
struct s_render_object_info;
struct s_geometry_sampling_probe;
struct render_objects_static_lighting_definition { long count; TAG_POINTER(float) values; };

struct s_transparent_sample_table
{
    real_point2d points[9];
    float radians_per_degree;
    float epsilon;
};

typedef char static_lighting_scenery_probe_offset[(offsetof(s_scenario_lightmap_scenery_probe, probe) == 8) ? 1 : -1];
typedef char static_lighting_machine_probe_offset[(offsetof(s_scenario_lightmap_device_machine_probe, probe) == 12) ? 1 : -1];
typedef char static_lighting_machine_probes_count_offset[(offsetof(s_scenario_lightmap_device_machine_probe_data, probes_count) == 32) ? 1 :
    -1];
typedef char static_lighting_machine_size[(sizeof(s_scenario_lightmap_device_machine_probe_data) == 44) ? 1 : -1];

// A type 2 object inherits its first-person ownership from its parent.

// match: 0x466260: inline keeps interpolate_vector at 756 bytes; out of line it links 152 bytes short
#if defined(_XBOX) && !defined(__clang__)
inline void interpolate_scalar(float *value, float target, float rate)
#else
void interpolate_scalar(float *value, float target, float rate)
#endif
{
    float difference = target - *value;
    *value += PIN(difference, -rate, rate);
}

bool render_object_is_first_person(long user_index, long object_index)
{
    bool is_first_person = false;
    long index = object_index;
    if (index != -1 && user_index != -1) {
        if (g_director_globals->director_info[user_index].perspective == _director_perspective_first_person) {
            object_header_datum *headers = (object_header_datum *)object_header_data->data;
            long resolved_object_index = index;
            if (headers[datum_index_to_absolute_index(index)].type == _object_type_weapon)
                resolved_object_index = headers[datum_index_to_absolute_index(index)].datum->parent_object_index;
            index = resolved_object_index;
            if (index != -1 && headers[datum_index_to_absolute_index(index)].type == _object_type_biped) {
                if (index == player_mapping_globals->output_user_unit_mapping[user_index])
                    is_first_person = true;
            }
        }
    }
    return is_first_person;
}

// @address 0x461030 ?initialize_default_shader_extern_info@@YAXPAUs_shader_extern_info@@@Z

// @address 0xee560 ?object_get_function_value_simple@@YAMJJJ@Z

static __forceinline object_render_state *render_objects_static_lighting_cached_get(long index)
{
    return &((object_render_state
        *)g_cached_object_render_states->data)[datum_index_to_absolute_index(index)];
}

// 0x149720
long object_get_cached_render_state(long object_index)
{
    long result = -1;
    s_data_array *cached_states = g_cached_object_render_states;
#ifdef HALO3_64BIT
    if (cached_states != 0 && object_index != -1)
#else
    if (cached_states != 0)
#endif
    {
#ifdef HALO3_64BIT
        unsigned long current_frame = c_render_globals::get_frame_index();
#endif
        do
        {
            int index_offset = (datum_index_to_absolute_index(object_index)) << 2;
            char *render_data = (char *)g_object_render_data;
            long cached_index = *(long *)(render_data + index_offset);
            bool newly_allocated = false;

            if (cached_index != -1 && ((object_render_state
                *)cached_states->data)[datum_index_to_absolute_index(cached_index)].object_index == object_index)
            {
                result = cached_index;
            }
            else
            {
                result = datum_new(cached_states);
                if (result == -1)
                {
                    s_data_array *states = g_cached_object_render_states;
#ifdef HALO3_64BIT
                    long max_diff = -1;
                    float rand = _real_random_range(get_local_random_seed_address(), 0.0f, 1.0f);
                    long start_index = (long)(rand * (float)(states->maximum_count - 32));
                    long remaining = states->actual_count;
                    long next_index = ::data_next_index(states, start_index);
                    if (next_index == -1)
                        next_index = ::data_next_index(states, -1);
                    while (next_index != -1 && remaining-- > 0)
                    {
                        object_render_state *entry = &((object_render_state
                            *)states->data)[datum_index_to_absolute_index(next_index)];
                        if (entry->object_index == -1)
                        {
                            result = next_index;
                            break;
                        }
                        if (entry->render_frame_index != current_frame && entry->last_access_frame != current_frame)
                        {
                            unsigned long age_source = (entry->render_frame_index == -1) ? entry->last_access_frame : entry->render_frame_index;
                            long age = (long)(current_frame - age_source);
                            long candidate = age >= 0 ? age : 1000;
                            if (candidate > max_diff)
                            {
                                max_diff = candidate;
                                result = next_index;
                                if (candidate > 1000)
                                    break;
                            }
                        }
                        next_index = ::data_next_index(states, next_index);
                        if (next_index == -1)
                            next_index = ::data_next_index(states, -1);
                    }
#else
                    int max_diff = (int)0x80000000;
                    float rand = _real_random_range(get_local_random_seed_address(), 0.0f, 1.0f);
                    long start_index = (long)(rand * (float)(states->maximum_count - 32));
                    long next_index = ::data_next_index(states, start_index);
                    if (next_index != -1)
                    {
                        do
                        {
                            object_render_state *entry = &((object_render_state
                                *)g_cached_object_render_states->data)[datum_index_to_absolute_index(next_index)];
                            long candidate = c_render_globals::get_frame_index() - entry->render_frame_index;
                            candidate = (long)((double)candidate >= 0.0 ? (double)candidate : 1000.0);
                            if (candidate > max_diff)
                            {
                                max_diff = candidate;
                                result = next_index;
                                if (candidate > 1000)
                                    break;
                            }
                            next_index = ::data_next_index(g_cached_object_render_states, next_index);
                        } while (next_index != -1);
                    }
#endif

                    if (result == -1)
                        break;
                    {
                        object_render_state *evicted = &((object_render_state
                            *)g_cached_object_render_states->data)[datum_index_to_absolute_index(result)];
                        long old_object_index = evicted->object_index;
                        if (old_object_index != -1)
#ifdef HALO3_64BIT
                        {
                            if (((long *)render_data)[datum_index_to_absolute_index(old_object_index)] == result)
                                reset_object_cached_render_state(old_object_index);
                        }
#else
                            reset_object_cached_render_state(old_object_index);
#endif
                    }
                }

                newly_allocated = true;
                if (result == -1)
                    break;
            }

            object_render_state *state = &((object_render_state
                *)g_cached_object_render_states->data)[datum_index_to_absolute_index(result)];
            if (newly_allocated)
            {
                state->object_index = object_index;
                state->refresh_frame_index = -1;
                state->render_frame_index = -1;
#ifdef HALO3_64BIT
                state->last_access_frame = current_frame;
                state->reach_desired_lighting = false;
                state->lighting_at_rest = false;
#endif
                state->valid_sample_has_been_made = false;
                state->valid_lighting = 0;

                initialize_default_shader_extern_info(&state->render_info);
                state->render_info.context = object_index;
                state->render_info.context_interface = object_get_function_value_simple;

                state->cubemap_sample.set_defaults();

                state->last_level_of_detail_rendered = -1;

                object_datum *datum = ((object_header_datum
                    *)object_header_data->data)[(datum_index_to_absolute_index(object_index))].datum;
                int region_size = datum->region_information.size;
                char *region_base = (char *)datum + datum->region_information.offset;
                if ((unsigned char)((datum->flags >> _object_render_model_has_instances_bit) & 1))
                    region_size -= 16;

                int copy_size = region_size / 10;
                char *source = region_base + (copy_size << 3);
                char *dest = state->last_rendered_permutation_indices[0];
                for (unsigned int i = 4; i != 0; --i)
                {
                    memcpy(dest, source, copy_size);
                    dest += 16;
                }

                *(long *)(render_data + index_offset) = result;
                render_object_update_change_colors(object_index, true);
            }
#ifdef HALO3_64BIT
            else
            {
                state->last_access_frame = current_frame;
            }
#endif
        } while (false);
    }

    return result;
}

// @address 0x1e6a08 ?restricted_region_free_member@@YAXJJ@Z

// Allocator of the cached object render states (region 2 on Xbox 32-bit, region 4 on PC 64-bit).

// @address 0x159a70 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_cached_object_render_states_allocator@@YAXPAX@Z@@UAAXPAX@Z
template <>
void t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_cached_object_render_states_allocator>::deallocate(void *memory)
{
    g_cached_object_render_states = 0;
#ifdef HALO3_64BIT
    restricted_region_free_member(k_global_render_data_region, m_member_index);
#else
    restricted_region_free_member(k_game_state_render_region, m_member_index);
#endif
}

// @address 0x7f0f8c ?global_tag_instances@@3PBUcache_file_tag_instance@@B

// @address 0x7f0f88 ?global_scenario@@3PAUscenario@@A

// @address 0x159a90 apply_chocolate_mountain_lighting
extern "C" void apply_chocolate_mountain_lighting(long object_index, const float *unused_a, const float *unused_b,
    const float *unused_c, float *result)
{
    *result = -1.0f;
    long definition_index = global_scenario->chocolate_mountain_settings.index;
    if (definition_index != -1) {
        render_objects_static_lighting_definition *definition =
            (render_objects_static_lighting_definition
                *)global_tag_instances[datum_index_to_absolute_index(definition_index)].definition;
        if (object_index >= 0 && object_index < definition->count) {
            float value = definition->values[object_index];
            if (value > 0.0f) {
                c_player_view *view =
                    &c_player_view::x_global_player_views[g_visibility_globals.collection_input->player_window_index];
                if (view != 0) {
                    bool in_progress = false;
                    s_cinematic_globals_definition *cinematic = cinematic_globals;
                    if (cinematic != 0)
                        in_progress = cinematic->cinematic_in_progress;
                    float exposure;
                    if (in_progress)
                        exposure = camera_fx_values_get_render_exposure(&view->m_window_game_state->m_camera_fx_values);
                    else
                        exposure = view->m_render_exposure;
                    *result = sqrtf(value / exposure);
                }
            }
        }
    }
}

static __forceinline unsigned long render_objects_static_lighting_real_rgb_color_to_pixel32(const real_rgb_color *color)
{
    unsigned long red = (long)(color->red * 255.0f);
    unsigned long green = (long)(color->green * 255.0f);
    unsigned long blue = (long)(color->blue * 255.0f);
    return ((((0xff00 | red) << 8) | green) << 8) | blue;
}

float interpolate_value_perceptual(float from, float target_value, float speed)
{
    float from_log = (float)log(from);
    float to_log = (float)log(target_value);
    float blended;
    if (fabs(from_log - to_log) < 5.0f)
        blended = (1.0f - speed) * from_log + to_log * speed;
    else
        blended = (to_log + from_log) * 0.5f;
    return (float)exp(blended);
}

void render_object_update_change_colors(long object_index, bool force_update)
{
#ifdef HALO3_64BIT
    if (!restricted_region_locked_for_current_thread(k_game_state_render_region) || !restricted_region_locked_for_current_thread(k_global_render_data_region))
#else
    if (!restricted_region_locked_for_current_thread(k_game_state_render_region))
#endif
    {
        s_object_render_thread_message message;
        message.object_index = object_index;
        message.message_type = 2;
        message.message_param = force_update != false;
        g_object_message_queue->add_message(&message);
    }
    else
    {
        object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);
        if (object)
        {
            _object_definition *definition = (_object_definition
                *)global_tag_instances[datum_index_to_absolute_index(object->definition_index)].definition;
            long render_state_index = ((long *)g_object_render_data)[datum_index_to_absolute_index(object_index)];
            if (render_state_index != -1 && (force_update || (definition->runtime_flags & 1)))
            {
                object_render_state *state = &((object_render_state
                    *)g_cached_object_render_states->data)[datum_index_to_absolute_index(render_state_index)];
                state->render_info.change_color_count = 0;
                for (long i = 0; i < 4; ++i)
                {
                    real_rgb_color color;
                    if (object_get_change_color(object_index, i + 1, &color))
                    {
                        ((unsigned long *)&state->render_info.change_colors)[i] =
                            render_objects_static_lighting_real_rgb_color_to_pixel32(&color);
                        state->render_info.change_color_count++;
                    }
                }
            }
        }
    }
}

void c_visibility_collection::object_visibility_new(s_visible_object_render_visibility *visibility_object)
{
    s_render_object_info *info = &visibility_object->info;
    visibility_object->flags = 0;
    visibility_object->object_index = -1;
    visibility_object->subpart_bitvector = 0;
    info->render_info = 0;
    info->lightmap_object_index = -1;
    info->lod_index = 1;
    info->region_count = 0;
    memset(info->region_mesh_indices, 0, sizeof(info->region_mesh_indices));
    memset(info->region_z_sort_offset_enum_index, 0, sizeof(info->region_z_sort_offset_enum_index));
    s_shader_extern_info *render_info = info->render_info;
    info->render_model_index = -1;
    info->skinning_matrix_count = 0;
    info->skinning_memory_designator = -1;
    if (render_info)
        initialize_default_shader_extern_info(render_info);
}

extern "C" const render_lighting *object_get_cached_render_lighting(long object_index)
{
    object_datum *object = object_get(object_index);
    const render_lighting *lighting = 0;
    if (object->parent_object_index != -1)
        lighting = object_get_cached_render_lighting(inl_object_get_ultimate_parent(object_index));
    else
    {
        long state_index = object_get_cached_render_state(object_index);
        if (state_index != -1)
        {
            object_render_state *state = render_objects_static_lighting_cached_get(state_index);
            if (state->valid_lighting)
                lighting = &state->render_info.lighting;
        }
    }
    return lighting;
}

XMVECTOR xmmatrix_determinant(XMMATRIX M)
{
    XMVECTOR V0, V1, V2, V3, V4, V5;
    XMVECTOR P0, P1, P2, R, S;
    XMVECTOR Result;
    XMVECTOR Zero, SignMask;

    V0 = __vpermwi(M.r[2], 0x40);
    V1 = __vpermwi(M.r[3], 0xA5);
    V2 = __vpermwi(M.r[2], 0x40);
    V3 = __vpermwi(M.r[3], 0xFE);
    V4 = __vpermwi(M.r[2], 0xA5);
    V5 = __vpermwi(M.r[3], 0xFE);

    P0 = __vmulfp(V0, V1);
    P1 = __vmulfp(V2, V3);
    P2 = __vmulfp(V4, V5);

    V0 = __vpermwi(M.r[2], 0xA5);
    V1 = __vpermwi(M.r[3], 0x40);
    V2 = __vpermwi(M.r[2], 0xFE);
    V3 = __vpermwi(M.r[3], 0x40);
    V4 = __vpermwi(M.r[2], 0xFE);
    V5 = __vpermwi(M.r[3], 0xA5);

    P0 = __vnmsubfp(V0, V1, P0);
    P1 = __vnmsubfp(V2, V3, P1);
    P2 = __vnmsubfp(V4, V5, P2);

    V0 = __vpermwi(M.r[1], 0xFE);
    V1 = __vpermwi(M.r[1], 0xA5);
    V2 = __vpermwi(M.r[1], 0x40);

    R = __vmulfp(V0, P0);
    SignMask = __vspltisw(-1);
    Zero = __vspltisw(0);
    R = __vnmsubfp(V1, P1, R);
    SignMask = __vslw(SignMask, SignMask);
    SignMask = __vmrghw(Zero, SignMask);
    R = __vmaddfp(V2, P2, R);
    S = __vxor(M.r[0], SignMask);

    Result = __vmsum4fp(S, R);

    return Result;
}

void __tls_set_g_cached_object_render_states_allocator(void *new_address)
{
    data_set_new_base_address(&g_cached_object_render_states, (s_data_array *)new_address);
}

static __forceinline void render_objects_static_lighting_clear_all_object_render_data()
{
    for (long i = 0; i < g_allocated_object_count; ++i) ((long *)g_object_render_data)[i] = -1;
}
// @address 0x4659b0 ?render_objects_reset_render_state@@YAXJ@Z
void render_objects_reset_render_state(long game_state_proc_flags)
{
    render_objects_static_lighting_clear_all_object_render_data();
    for (long index = ::data_next_index(g_cached_object_render_states, -1); index != -1;
        index = inl_data_next_index(g_cached_object_render_states, index))
    {
        object_render_state *state = &((object_render_state
            *)g_cached_object_render_states->data)[datum_index_to_absolute_index(index)];
        state->object_index = -1;
    }
}

void render_object_invalidate_render_state(long object_index)
{
    if (g_cached_object_render_states == 0)
    {
        s_object_render_thread_message message;
        message.object_index = object_index;
        message.message_type = 1;
        message.message_param = 0;
        g_object_message_queue->add_message(&message);
    }
    else
    {
        long render_state_index = object_get_cached_render_state(object_index);
        if (render_state_index != -1)
            render_objects_static_lighting_cached_get(render_state_index)->valid_sample_has_been_made = false;
    }
}

// @address 0x4665e8 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_cached_object_render_states_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template <>
void *t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_cached_object_render_states_allocator>::allocate(unsigned int size, const char *name)
{
#ifdef HALO3_64BIT
    int member_index = g_restricted_regions[k_global_render_data_region].add_member(name, "", size, 0, __tls_set_g_cached_object_render_states_allocator, 0,
        0);
    unsigned int offset = g_restricted_regions[k_global_render_data_region].get_member_offset(member_index);
    data_set_new_base_address(&g_cached_object_render_states, (s_data_array *)(g_restricted_address[k_global_render_data_region] + offset));
    m_member_index = member_index;
    m_thread_id = g_registered_thread_index;
    return g_restricted_address[k_global_render_data_region] + g_restricted_regions[k_global_render_data_region].get_member_offset(member_index);
#else
    int member_index = g_restricted_regions[k_game_state_render_region].add_member(name, "", size, 0, __tls_set_g_cached_object_render_states_allocator, 0,
        0);
    unsigned int offset = g_restricted_regions[k_game_state_render_region].get_member_offset(member_index);
    data_set_new_base_address(&g_cached_object_render_states, (s_data_array *)(g_restricted_address[k_game_state_render_region] + offset));
    m_member_index = member_index;
    m_thread_id = g_registered_thread_index;
    return g_restricted_address[k_game_state_render_region] + g_restricted_regions[k_game_state_render_region].get_member_offset(member_index);
#endif
}

// @address 0x538208 ?__tls_set_g_vocalization_record_allocator@@YAXPAX@Z
void __tls_set_g_vocalization_record_allocator(void *new_address)
{
    data_set_new_base_address((s_data_array **)&vocalization_record_data, (s_data_array *)new_address);
}

// Adds one screen effect to the running total: the weight is clamped to [0, 1], the first
// eight channels take the larger of the stored and the scaled incoming value,
// the next three blend against (1 - blend), and the last three again take the
// larger value.
void s_screen_effect_settings::accumulate_settings(const s_screen_effect_settings *settings, float falloff)
{
    float *out = &exposure_boost;
    const float *in = &settings->exposure_boost;
    falloff = MIN(MAX(falloff, 0.0f), 1.0f);
    out[0] = out[0] > in[0] * falloff ? out[0] : in[0] * falloff;
    out[1] = out[1] > in[1] * falloff ? out[1] : in[1] * falloff;
    out[2] = out[2] > in[2] * falloff ? out[2] : in[2] * falloff;
    out[3] = out[3] > in[3] * falloff ? out[3] : in[3] * falloff;
    out[4] = out[4] > in[4] * falloff ? out[4] : in[4] * falloff;
    out[5] = out[5] > in[5] * falloff ? out[5] : in[5] * falloff;
    out[6] = out[6] > in[6] * falloff ? out[6] : in[6] * falloff;
    out[7] = out[7] > in[7] * falloff ? out[7] : in[7] * falloff;
    out[8] = out[8] > (1.0f - falloff) + (in[8] * falloff) ? (1.0f - falloff) + (in[8] * falloff) : out[8];
    out[9] = out[9] > (1.0f - falloff) + (in[9] * falloff) ? (1.0f - falloff) + (in[9] * falloff) : out[9];
    out[10] = out[10] > (1.0f - falloff) + (in[10] * falloff) ? (1.0f - falloff) + (in[10] * falloff) : out[10];
    out[11] = out[11] > in[11] * falloff ? out[11] : in[11] * falloff;
    out[12] = out[12] > in[12] * falloff ? out[12] : in[12] * falloff;
    out[13] = out[13] > in[13] * falloff ? out[13] : in[13] * falloff;
}

// @rdata 0x82024c60..0x82024cb0
static const s_transparent_sample_table k_sample_table = {
    {{0.0f, 0.0f}, {-0.5f, 0.5f}, {0.5f, 0.5f}, {-0.5f, -0.5f}, {0.5f, -0.5f}, {-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f,
        1.0f}, {0.0f, -1.0f}},
    0.017453292f, 0.0001f};
// @rdata-end


static __forceinline real_plane3d *render_objects_static_lighting_copy_plane(const real_plane3d *plane, real_plane3d
    *result)
{
    *result = *plane;
    return result;
}

// @address 0x173540 ?add_element@c_transparency_renderer@@SA_NPBTreal_point3d@@PBUreal_plane3d@@MW4e_transparent_sort_layer@@P6AXPBXJ@Z3JM@Z
// match: 0x173540: noalias declaration preserves caller live registers
__declspec(noalias) bool c_transparency_renderer::add_element(const real_point3d *centroid, const
    real_plane3d *plane,
    float bias, e_transparent_sort_layer sort_layer, void (*render_callback)(const void *, long),
    const void *user_data, long user, float radius)
{
    real_matrix4x3 camera;
    float scale_x = 0.0f; float scale_y = 0.0f;

    bool result = false;
    int count = c_transparency_renderer::m_total_transparent_count;
    if (count < c_transparency_renderer::k_maximum_transparent_count)
    {
        int next_count = count + 1;
        c_transparency_renderer::transparent_sorted_order.m_order[count] = (short)count;
        s_transparent_types *entry = &c_transparency_renderer::transparents.m_storage[count];
        c_transparency_renderer::transparent_sorted_order.m_count =
            (short)MAX((int)(unsigned short)c_transparency_renderer::transparent_sorted_order.m_count, next_count);

        entry->use_plane = (plane != 0 && radius > 0.0001f && sqrtf(plane->n.j * plane->n.j + plane->n.i * plane->n.i +
            plane->n.k * plane->n.k) > 0.5f);

        c_player_view::get_player_render_camera_orientation(&camera);
        float cam_pos_z = camera.position.z;
        float cam_pos_y = camera.position.y;
        float cam_pos_x = camera.position.x;
        float cam_fwd_k = camera.forward.k;
        float cam_fwd_j = camera.forward.j;
        float cam_fwd_i = camera.forward.i; float cam_up_k = camera.up.k;

        if (entry->use_plane)
        {
            if (!(plane->n.j * cam_pos_y + plane->n.i * cam_pos_x + plane->n.k * cam_pos_z - plane->d >= 0.0f))
            {
                entry->plane.n.i = -plane->n.i;
                entry->plane.n.j = -plane->n.j;
                entry->plane.n.k = -plane->n.k;
                entry->plane.d = -plane->d;
            }
            else
            {
                render_objects_static_lighting_copy_plane(plane, &entry->plane);
            }

            float distance;
            {
                real_vector3d offset;
                offset.i = centroid->x - cam_pos_x;
                offset.j = centroid->y - cam_pos_y;
                offset.k = centroid->z - cam_pos_z;
                distance = normalize3d(&offset);
            }

            float clamped_dot = PIN(-dot_product3d(&camera.forward, &entry->plane.n), 0.0f, 1.0f);
            entry->importance = (clamped_dot * (radius * radius)) / distance;

            {
            real_vector3d basis1;
            real_vector3d basis2;
            float dot_up = plane->n.j * camera.up.j + plane->n.i * camera.up.i + plane->n.k * cam_up_k;
            if (fabsf(dot_up) < 0.9f)
            {
                basis1.i = camera.up.j * plane->n.k - camera.up.k * plane->n.j;
                basis1.j = camera.up.k * plane->n.i - camera.up.i * plane->n.k;
                basis1.k = camera.up.i * plane->n.j - camera.up.j * plane->n.i;
            }
            else
            {
                basis1.i = camera.left.j * plane->n.k - camera.left.k * plane->n.j;
                basis1.j = camera.left.k * plane->n.i - camera.left.i * plane->n.k;
                basis1.k = camera.left.i * plane->n.j - camera.left.j * plane->n.i;
            }

            basis2.i = plane->n.j * basis1.k - plane->n.k * basis1.j;
            basis2.k = plane->n.i * basis1.j - plane->n.j * basis1.i;
            basis2.j = plane->n.k * basis1.i - plane->n.i * basis1.k;

            normalize3d(&basis1);
            normalize3d(&basis2);

            for (unsigned short i = 0; i < 9; ++i)
            {
                real_point3d *sample_point = &entry->anchor_points[i];
                float scaled[3];
                scale_x = k_sample_table.points[i].x * radius;
                scaled[0] = basis1.i * scale_x;
                scaled[1] = basis1.j * scale_x;
                scaled[2] = basis1.k * scale_x;
                sample_point->x = centroid->x + scaled[0];
                sample_point->y = centroid->y + scaled[1];
                sample_point->z = centroid->z + scaled[2];
                scale_y = k_sample_table.points[i].y * radius;
                scaled[0] = basis2.i * scale_y;
                scaled[1] = basis2.j * scale_y;
                scaled[2] = basis2.k * scale_y;
                sample_point->x = sample_point->x + scaled[0];
                sample_point->y = sample_point->y + scaled[1];
                sample_point->z = sample_point->z + scaled[2];
            }
            }

        }
        else
        {
            entry->importance = 0.0f;
        }

        entry->centroid = *centroid;
        float to_x = centroid->x - cam_pos_x; float to_y = centroid->y - cam_pos_y; float to_z = centroid->z - cam_pos_z;
        c_transparency_renderer::m_total_transparent_count = next_count;
        entry->sort_layer = sort_layer;
        entry->render_callback = render_callback;
        entry->user_data = user_data;
        entry->user_context = user;
        entry->z_sort = -(to_x * cam_fwd_i + (to_y * cam_fwd_j + to_z * cam_fwd_k)) - bias;

        result = true;
    }

    return result;
}

// @address 0x24e5a8 ?evaluate_falloff@s_single_screen_effect_definition@@QBAMMMM@Z
float s_single_screen_effect_definition::evaluate_falloff(float distance_world, float angle_radians, float time_seconds) const
{
    if ((flags & FLAG(_allow_effect_outside_radius_bit)) == 0 && distance_world > radius)
        return 0.0f;
    float half = 0.5f;
    float distance_fraction = distance_world / radius;
    float distance_scale = distance_falloff.function.evaluate_scalar(PIN(distance_fraction, 0.0f, 1.0f), half);
    float time_fraction;
    if (lifetime <= k_real_epsilon)
        time_fraction = time_seconds;
    else
    {
        time_fraction = time_seconds / lifetime;
        time_fraction = MIN(MAX(time_fraction, 0.0f), 1.0f);
    }
    float combined = time_falloff.function.evaluate_scalar(time_fraction, half) * distance_scale;
    float angle_fraction = angle_radians * 0.31830987f;
    return angle_falloff.function.evaluate_scalar(PIN(angle_fraction, 0.0f, 1.0f), half) * combined;
}
// match: noalias declaration preserves caller live registers

// @address 0x466260 interpolate_vector
extern "C" void interpolate_vector(real_vector3d *current, const real_vector3d *desired, float maximum_speed)
{
    const float epsilon = 0.0001f;
    const float one = 1.0f;
    float magnitude = PIN(magnitude3d(current), 0.0001f, 10.0f);
    float target_magnitude = PIN(magnitude3d(desired), 0.0001f, 10.0f);
    real_vector3d direction;
    scale_vector3d(current, one / magnitude, &direction);
    real_vector3d target_direction;
    scale_vector3d(desired, one / target_magnitude, &target_direction);
    float alignment = dot_product3d(&target_direction, &direction);
    if (!(fabsf(alignment) >= 0.9999f) && !(magnitude <= epsilon) && !(target_magnitude <= epsilon))
    {
        float angle = arccosine(alignment);
        float rotation = angle * maximum_speed;
        real_vector3d axis;
        cross_product3d(&direction, &target_direction, &axis);
        normalize3d(&axis);
        float cosine = (float)cos(rotation);
        float sine = (float)sin(rotation);
        rotate_vector_about_axis(&direction, &axis, sine, cosine);
        interpolate_scalar(&magnitude, target_magnitude, maximum_speed);
        scale_vector3d(&direction, magnitude, current);
    }
    else
    {
        interpolate_scalar(&current->i, desired->i, maximum_speed);
        interpolate_scalar(&current->j, desired->j, maximum_speed);
        interpolate_scalar(&current->k, desired->k, maximum_speed);
    }
}

// @address 0x596590 convert_probe_to_lighting_sample
extern "C" void convert_probe_to_lighting_sample(const half_rgb_lightprobe_with_dominant_light *probe,
    // match: 0x596590: pointer __restrict qualifier prevents alias reload
    const real_point3d *__restrict position, s_geometry_sample *lighting_sample)
{
    lighting_sample->diffuse.i = 0.0f;
    lighting_sample->diffuse.j = 0.0f;
    lighting_sample->diffuse.k = 0.0f;
    lighting_sample->normal = *global_up3d;
    lighting_sample->needs_interpolation = false;
    lighting_sample->sample_point = *position;
    lighting_sample->dominant_light_contrast = 10.0f;
    lighting_sample->m_dominant_light_dir.i = ::half_to_real(probe->dominant_light_direction[0]);
    lighting_sample->m_dominant_light_dir.j = ::half_to_real(probe->dominant_light_direction[1]);
    lighting_sample->m_dominant_light_dir.k = ::half_to_real(probe->dominant_light_direction[2]);
    lighting_sample->dominant_light_intensity.red = ::half_to_real(probe->dominant_light_intensity[0]);
    lighting_sample->dominant_light_intensity.green = ::half_to_real(probe->dominant_light_intensity[1]);
    lighting_sample->dominant_light_intensity.blue = ::half_to_real(probe->dominant_light_intensity[2]);
    for (long i = 0; i < 9; ++i)
    {
        lighting_sample->light_probe_r[i] = ::half_to_real(probe->channel_coefficients[0][i]);
        lighting_sample->light_probe_g[i] = ::half_to_real(probe->channel_coefficients[1][i]);
        lighting_sample->light_probe_b[i] = ::half_to_real(probe->channel_coefficients[2][i]);
    }
}
// Callee returns 0/1; declared long so the caller keeps a plain copy (no bool narrow).

// @address 0x5966a0 render_objects_sample_effect_lightprobe
extern "C" long render_objects_sample_effect_lightprobe(long p0, long object_index, const real_point3d *p2,
    s_effect_lightprobe_result *result)
{
    real_point3d point = ((object_header_datum
        *)object_header_data->data)[datum_index_to_absolute_index(object_index)].datum->bounding_sphere_center;
    long ok = effect_sample_lightprobes(&point, result);
    return (_geometry_sample_result_sampled != ok) << 1;
}

// @address 0x596718 lights_sky_lighting_at_point_new
extern "C" long lights_sky_lighting_at_point_new(long object_index, s_geometry_sample *info)
{
    long result = _geometry_sample_result_no_geometry;
    s_location location;
    char message[256];
    float intensity;
    object_get_location(object_index, &location);
    const s_cluster_reference *cluster = &location.cluster_reference;
    long cluster_index = cluster->cluster_index;
    long bsp_index = cluster->bsp_index;
    if (cluster_index != -1 && bsp_index != -1)
    {
        scenario *scenario_definition = global_scenario;
        long sky_index = scenario_zone_set_structure_bsp_cluster_visible_sky_index_get(
            scenario_definition, global_zone_set_index, bsp_index, cluster_index);
        const scenario *scenario_view = scenario_definition;
        if (sky_index != -1 && sky_index >= 0 && sky_index < scenario_view->sky_references.count)
        {
            long object_tag_index = ((const scenario_sky_reference
                *)scenario_view->sky_references.address)[sky_index].sky_reference.index;
            if (object_tag_index != -1)
            {
                const _object_definition *object_definition =
                    (const _object_definition
                        *)global_tag_instances[datum_index_to_absolute_index(object_tag_index)].definition;
                long model_index = object_definition->model.index;
                if (model_index != -1)
                {
                    const s_model_definition *model =
                        (const s_model_definition
                            *)global_tag_instances[datum_index_to_absolute_index(model_index)].definition;
                    long render_model_index = model->render_model_index;
                    if (render_model_index != -1)
                    {
                        const render_model_definition *render_model =
                            (const render_model_definition
                                *)global_tag_instances[datum_index_to_absolute_index(render_model_index)].definition;
                        memcpy(info->light_probe_r, (const long *)render_model->default_lightprobe_r, 9 * sizeof(long));
                        memcpy(info->light_probe_g, (const long *)render_model->default_lightprobe_g, 9 * sizeof(long));
                        memcpy(info->light_probe_b, (const long *)render_model->default_lightprobe_b, 9 * sizeof(long));
                        calculate_dominant_light_from_lightprobe(
                            render_model->default_lightprobe_r, render_model->default_lightprobe_g, render_model->default_lightprobe_b,
                            &info->m_dominant_light_dir, &info->dominant_light_intensity, &intensity);
                        info->normal = global_identity4x3->up;
                        info->dominant_light_contrast = intensity;
                        info->diffuse.i = 0.0f;
                        info->diffuse.j = 0.0f;
                        info->diffuse.k = 0.0f;
                        result = _geometry_sample_result_sampled;
                        csnzprintf(message, sizeof(message), "Sb%d", object_index);
                    }
                }
            }
        }
    }
    if (result != _geometry_sample_result_sampled && c_visible_items::m_items.skies.m_count != 0
        && lighting_interface_get_default_sky_lightprobe((long *)info->light_probe_r, (long *)info->light_probe_g, (long *)info->light_probe_b,
            &info->m_dominant_light_dir, &info->dominant_light_intensity) != 0)
    {
        info->normal = global_identity4x3->up;
        info->dominant_light_contrast = 10.0f;
        info->diffuse.i = 1.0f;
        info->diffuse.j = 1.0f;
        info->diffuse.k = 1.0f;
        result = _geometry_sample_result_sampled;
        csnzprintf(message, sizeof(message), "Sf%d", object_index);
    }
    return result;
}

// @address 0x16c678 ?search_for_cubemap_sample@c_dynamic_cubemap_sample@@QAA_NPBTreal_point3d@@M@Z
bool c_dynamic_cubemap_sample::search_for_cubemap_sample(const real_point3d *current_position, float /*blend*/)
{
    bool result = false;
    if (m_blend_factor >= 1.0f)
    {
        s_cluster_reference reference = scenario_cluster_reference_from_point(current_position);
        if (cluster_reference_valid(&reference))
            search_for_cubemap_sample_in_cluster(reference, current_position, 0.1f);
    }
    return result;
}

// @address 0x16b570 interpoloate_lighting_sample
extern "C" bool interpoloate_lighting_sample(
    s_geometry_sample *current, const s_geometry_sample *desired, float speed, long is_linear_interpolation)
{
    bool result = false;
    float error = 0.0f;
    float r_sum0 = 0.0f;
    float g_sum0 = 0.0f;
    float b_sum0 = 0.0f;
    float r_sum1 = 0.0f;
    float g_sum1 = 0.0f;
    float b_sum1 = 0.0f;
    for (unsigned long i = 0; i < 9; ++i)
    {
        r_sum0 = (r_sum0 + (current->light_probe_r[i] * current->light_probe_r[i]));
        g_sum0 = (g_sum0 + (current->light_probe_g[i] * current->light_probe_g[i]));
        b_sum0 = (b_sum0 + (current->light_probe_b[i] * current->light_probe_b[i]));
        r_sum1 = (r_sum1 + (desired->light_probe_r[i] * desired->light_probe_r[i]));
        g_sum1 = (g_sum1 + (desired->light_probe_g[i] * desired->light_probe_g[i]));
        b_sum1 = (b_sum1 + (desired->light_probe_b[i] * desired->light_probe_b[i]));
    }
    float epsilon = 0.00001f;
    real_rgb_color sample_magnitude;
    real_rgb_color target_magnitude;
    real_rgb_color magnitude;
    sample_magnitude.red = sqrt(r_sum0);
    sample_magnitude.green = sqrt(g_sum0);
    sample_magnitude.blue = sqrt(b_sum0);
    target_magnitude.red = sqrt(r_sum1);
    target_magnitude.green = sqrt(g_sum1);
    target_magnitude.blue = sqrt(b_sum1);

    sample_magnitude.red = MAX(sample_magnitude.red, epsilon);
    sample_magnitude.green = MAX(sample_magnitude.green, epsilon);
    sample_magnitude.blue = MAX(sample_magnitude.blue, epsilon);
    target_magnitude.red = MAX(target_magnitude.red, epsilon);
    target_magnitude.green = MAX(target_magnitude.green, epsilon);
    target_magnitude.blue = MAX(target_magnitude.blue, epsilon);

    magnitude.red = interpolate_value_perceptual(sample_magnitude.red, target_magnitude.red, speed);
    magnitude.green = interpolate_value_perceptual(sample_magnitude.green, target_magnitude.green, speed);
    magnitude.blue = interpolate_value_perceptual(sample_magnitude.blue, target_magnitude.blue, speed);

    float inverse_rate = 1.0f - speed;
    for (unsigned long i = 0; i < 9; ++i)
    {
        current->light_probe_r[i] = ((((current->light_probe_r[i] / sample_magnitude.red) * inverse_rate) +
                                          ((desired->light_probe_r[i] / target_magnitude.red) * speed)) *
            magnitude.red);
        current->light_probe_g[i] = ((((current->light_probe_g[i] / sample_magnitude.green) * inverse_rate) +
                                          ((desired->light_probe_g[i] / target_magnitude.green) * speed)) *
            magnitude.green);
        current->light_probe_b[i] = ((((current->light_probe_b[i] / sample_magnitude.blue) * inverse_rate) +
                                          ((desired->light_probe_b[i] / target_magnitude.blue) * speed)) *
            magnitude.blue);
    }

    current->dominant_light_contrast = (inverse_rate * current->dominant_light_contrast) +
        (desired->dominant_light_contrast * speed);
    current->dominant_light_intensity.red = inverse_rate * current->dominant_light_intensity.red +
        desired->dominant_light_intensity.red * speed;
    current->dominant_light_intensity.green = inverse_rate * current->dominant_light_intensity.green +
        desired->dominant_light_intensity.green * speed;
    current->dominant_light_intensity.blue = inverse_rate * current->dominant_light_intensity.blue +
        desired->dominant_light_intensity.blue * speed;

    interpolate_vector(&current->m_dominant_light_dir, &desired->m_dominant_light_dir, speed);

    for (unsigned long i = 0; i < 9; ++i)
    {
        error = (error + (fabs((current->light_probe_r[i] - desired->light_probe_r[i]))));
        error = (error + (fabs((current->light_probe_g[i] - desired->light_probe_g[i]))));
        error = (error + (fabs((current->light_probe_b[i] - desired->light_probe_b[i]))));
    }
    error = (error + fabs(current->dominant_light_intensity.red - desired->dominant_light_intensity.red));
    error += fabs(current->dominant_light_intensity.green - desired->dominant_light_intensity.green);
    error += fabs(current->dominant_light_intensity.blue - desired->dominant_light_intensity.blue);
    error += fabs(current->m_dominant_light_dir.i - desired->m_dominant_light_dir.i);
    error += fabs(current->m_dominant_light_dir.j - desired->m_dominant_light_dir.j);
    error += fabs(current->m_dominant_light_dir.k - desired->m_dominant_light_dir.k);

    if (error < (target_magnitude.red + target_magnitude.green + target_magnitude.blue) * 0.05f)
        result = true;

    return result;
}

// @address 0x595158 cinematic_sh_lighting_interface_apply_cinematic_lighting
extern "C" void cinematic_sh_lighting_interface_apply_cinematic_lighting(long object_index, render_lighting *lighting)
{
    s_cinematic_light_globals *cinematic = g_cinematic_light_globals;
    long object_entry_index = lights_find_cinematic_object_entry(cinematic, object_index, false);
    if (object_entry_index != -1)
    {
        lighting->cinematic_sh_light_index = object_entry_index;
        s_sh_light_state *entry = &cinematic->sh_lights[object_entry_index];
        real_vector3d *negated_key_color = &entry->final_render_lighting.shadow_direction;
        memcpy(negated_key_color, lighting, sizeof(*lighting));
        s_geometry_sample *sample = &entry->final_render_lighting.lightprobe_sample;
        float scale = entry->sampled_lighting_scale;
        float k = scripted_exposure_game_globals->m_light_intensity_scale;
        float k2 = k;
        for (long i = 0; i < 9; i++)
        {
            sample->light_probe_r[i] = sample->light_probe_r[i] * scale + entry->sh.r[i] * k;
            sample->light_probe_g[i] = sample->light_probe_g[i] * scale + entry->sh.g[i] * k;
            sample->light_probe_b[i] = sample->light_probe_b[i] * scale + entry->sh.b[i] * k2;
        }
        real_vector3d *key_color = &sample->m_dominant_light_dir;
        calculate_dominant_light_from_lightprobe(
            sample->light_probe_r, sample->light_probe_g, sample->light_probe_b, key_color, &sample->dominant_light_intensity,
                &sample->dominant_light_contrast);
        negated_key_color->i = -key_color->i;
        negated_key_color->j = -key_color->j;
        negated_key_color->k = -key_color->k;
    }
}

// Fallback static lighting used when no cached render state exists (536 bytes).

extern "C" {
// @address 0x11fd880 g_fallback_render_lighting
render_lighting g_fallback_render_lighting;
}

// @address 0x159600 ?object_update_cached_render_lighting@@YAPAUrender_lighting@@JM@Z
render_lighting *object_update_cached_render_lighting(long object_index, float level_of_detail_pixels)
{
    long ultimate_parent_index = -1;
    object_datum *object = object_get(object_index);
    long index = object_index;
    if (object_index != -1)
    {
        do
        {
            ultimate_parent_index = index;
            index = object_get(index)->parent_object_index;
        } while (index != -1);
    }
    long cached_index = object_get_cached_render_state(ultimate_parent_index);
    render_lighting *result = 0;
    if (cached_index != -1)
    {
        object_render_state *parent_state = render_objects_static_lighting_cached_get(cached_index);
        if (ultimate_parent_index == object_index)
        {
            object_refresh_lighting(cached_index, object_index, level_of_detail_pixels);
            result = &parent_state->render_info.lighting;
        }
        else
        {
            long object_cached_index = object_get_cached_render_state(object_index);
            if (object_cached_index != -1)
            {
                object_render_state *object_state =
                    render_objects_static_lighting_cached_get(object_cached_index);
                object_state->render_info.lighting = parent_state->render_info.lighting;
                result = &object_state->render_info.lighting;
                object_state->desired_lighting = parent_state->desired_lighting;
            }
        }
    }
    if (!result)
    {
        result = &g_fallback_render_lighting;
        lights_prepare_for_object_static_new(ultimate_parent_index, 1, &g_fallback_render_lighting.lightprobe_sample, 0);
        g_fallback_render_lighting.cubemap_state.search_for_cubemap_sample(&object->bounding_sphere_center, 0.1f);
    }
    if ((object->flags_bytes[BIG_ENDIAN_VIEW_INDEX(0, 4)] & FLAG(_object_hidden_bit)) != 0)
        cinematic_sh_lighting_interface_apply_cinematic_lighting(object_index, result);
    else if (result)
        result->cinematic_sh_light_index = -1;
    if (result)
        apply_chocolate_mountain_lighting(
            ((object_header_datum *)object_header_data->data)[datum_index_to_absolute_index(object_index)].type,
            result->lightprobe_sample.light_probe_r,
            result->lightprobe_sample.light_probe_g,
            result->lightprobe_sample.light_probe_b,
            &result->lightprobe_sample.chocalate_mountain_scale);
    return result;
}

// @address 0x85843c c_performance_throttles::m_current_throttles
extern "C" {
// @address 0x750e50 shadow_fade_distance_scale
// @address 0x757510 g_object_fade_modifiers

}
static __forceinline void *render_objects_static_lighting_fade_tag_get(long index)
{
    // match: 0x757510: value range assumption guides branch lowering
    __assume(index != -1);
    return global_tag_instances[datum_index_to_absolute_index(index)].definition;
}
static __forceinline long render_objects_static_lighting_render_model_get(const object_datum *object)
{
    const _object_definition *definition =
        (const _object_definition *)render_objects_static_lighting_fade_tag_get(object->definition_index);
    return definition->model.index;
}
static __forceinline bool render_objects_static_lighting_fade_cinematic()
{
    bool result = false;
    if (cinematic_globals)
        result = cinematic_globals->cinematic_in_progress;
    return result;
}
static __forceinline float render_objects_static_lighting_screen_fade(float projected_radius, float zero, float one)
{
    return PIN((projected_radius - 30.0f) / 6.0f, zero, one);
}

static __forceinline bool render_objects_static_lighting_fade_flag_test(unsigned long flags, long bit)
{
    return (flags & (1UL << bit)) != 0;
}
static __forceinline unsigned long render_objects_static_lighting_fade_split_view(long count) { return count >= 4 || 1
    < count; }

#include "render/render_quality_settings.h"
#if !defined(_XBOX) || defined(__clang__)
extern "C" int __cdecl port_config_splitscreen_full_quality(void);
#endif
// @address 0x169b80 visibility_render_objects_compute_lod_transparency
// match: 0x169b80: pointer __restrict qualifier prevents alias reload
extern "C" void visibility_render_objects_compute_lod_transparency(long object_index, float distance, unsigned char *__restrict desired_transparency)
{
    desired_transparency[0] = 0;
    desired_transparency[2] = 0;
    desired_transparency[1] = 0;
    object_header_datum *header = &((object_header_datum
        *)object_header_data->data)[datum_index_to_absolute_index(object_index)];
    object_datum *object = header->datum;
    long object_type = header->type;
    if (render_objects_static_lighting_fade_flag_test(object->flags, _object_cinematic_lod_bit)) {
        desired_transparency[2] = 255;
        desired_transparency[1] = 255;
        desired_transparency[0] = 255;
        return;
    }
    long model_index = render_objects_static_lighting_render_model_get(object);
    if (model_index == -1)
        return;
    s_model_level_of_detail parameters = ((s_model_definition
        *)render_objects_static_lighting_fade_tag_get(model_index))->level_of_detail;
    long parent_index = inl_object_get_ultimate_parent(object_index);
    if (parent_index != object_index) {
        long parent_model_index =
            render_objects_static_lighting_render_model_get(object_get(parent_index));
        if (parent_model_index != -1)
            parameters = ((s_model_definition *)render_objects_static_lighting_fade_tag_get(parent_model_index))->level_of_detail;
    }
    if (parameters.begin_fade_distance > 0.0f && parameters.max_draw_distance - parameters.begin_fade_distance >
        0.0001f) {
        float scale;
        if (!render_objects_static_lighting_fade_cinematic() && !players_globals->reading_terminal &&
            player_mapping_globals->active_output_user_count > 1 &&
#if !defined(_XBOX) || defined(__clang__)
            !port_config_splitscreen_full_quality() &&
#endif
                render_objects_static_lighting_fade_split_view(player_mapping_globals->active_output_user_count))
            {
            scale = g_object_fade_modifiers[object_type] * c_performance_throttles::m_current_throttles.object_fade_modifier;
            scale = PIN(scale, 0.001f, 1.0f);
        } else {
            scale = PIN(c_performance_throttles::m_current_throttles.object_fade_modifier, 0.001f, 1.0f);
        }
        parameters.max_draw_distance *= scale;
        parameters.begin_fade_distance *= scale;
        parameters.instance_max_draw_distance *= scale;
        parameters.instance_max_draw_distance = MIN(parameters.instance_max_draw_distance, parameters.max_draw_distance);
    }
    float fade_end = parameters.max_draw_distance;
    float fade_start = parameters.begin_fade_distance;
    float lod_distance = parameters.instance_max_draw_distance;
    float bounding_radius = object->bounding_sphere_radius;
    float radius_distance = bounding_radius * 7.0f;
    float shadow_fade = 1.0f;
    float visibility_fade = 1.0f;
    float lod_fade = 1.0f;
    float shadow_distance = shadow_fade_distance_scale * distance;
#if !defined(_XBOX) || defined(__clang__)
    // PC: Shadow Quality above Original keeps an object's shadow half as far again
    if (render_quality_shadow_mode() != _port_shadow_quality_original)
        shadow_distance *= 1.0f / 1.5f;
#endif
    if ((shadow_distance < parameters.cutoff_distance + radius_distance) == false) {
        shadow_fade = 0.0f;
    } else if (shadow_distance > parameters.cutoff_distance) {
        shadow_fade = 1.0f - (shadow_distance - parameters.cutoff_distance) / radius_distance;
        shadow_fade = PIN(shadow_fade, 0.0f, 1.0f);
        if ((shadow_fade > 0.03f) == false)
            shadow_fade = 0.0f;
    }
#if !defined(_XBOX) || defined(__clang__)
    // Extend the object fades after computing the shadow alpha at the real distance.
    const float draw_distance_scale = port_config_draw_distance();
    distance /= draw_distance_scale;
#endif
    float fade_range;
    if (fade_end > 0.0f && (fade_range = fade_end - fade_start) > 0.0001f) {
        if ((distance < fade_end) == false)
            visibility_fade = 0.0f;
        else if (distance > fade_start) {
            visibility_fade = 1.0f - (distance - fade_start) / fade_range;
            visibility_fade = PIN(visibility_fade, 0.0f, 1.0f);
        }
    } else {
        float projected_radius = render_projection_sphere_diameter_in_pixels(
            &c_player_view::get_global_player_view()->m_render_projection, &object->bounding_sphere_center, bounding_radius);
#if !defined(_XBOX) || defined(__clang__)
        projected_radius *= draw_distance_scale;
#endif
        visibility_fade = render_objects_static_lighting_screen_fade(projected_radius, 0.0f, 1.0f);
    }
    float near_distance = lod_distance;
    if (!(near_distance > 0.0f))
        near_distance = radius_distance;
    if (near_distance > 0.0f) {
        if ((distance < near_distance) == false)
            lod_fade = 0.0f;
        else if (distance > near_distance * 0.7f) {
            lod_fade = (near_distance - distance) / (near_distance * 0.3f);
            lod_fade = PIN(lod_fade, 0.0f, 1.0f);
        } else {
            lod_fade = 1.0f;
        }
    }
    unsigned char visibility = (unsigned char)(visibility_fade * 255.0f);
    unsigned char shadow = (unsigned char)(shadow_fade * 255.0f);
    unsigned char lod = (unsigned char)(lod_fade * 255.0f);
    desired_transparency[0] = visibility;
    desired_transparency[2] = shadow;
    desired_transparency[1] = lod;
}
// Object fade snapshots use the canonical game_time_globals_definition field offsets.

static __forceinline float render_objects_static_lighting_fade_scale(float seconds)
{
    float fraction = PIN(seconds * 0.05f, 0.0f, 1.0f);
    return fraction * g_render_object_time_fade_scale + (1.0f - fraction);
}
// @rdata 0x82024334
static const float k_render_objects_static_lighting_alpha_minimum = 2.0f;
// @address 0x169780 ?render_object_calculate_lod_transparency@@YAXJPBTreal_point3d@@MJ_N1PAUs_lod_transparency@@@Z
void render_object_calculate_lod_transparency(long object_index, const real_point3d *object_center, float, long object_type, bool
    dead_biped,
    bool potentially_has_shadow, s_lod_transparency *out_transparency)
{
    unsigned char fade[4];
    fade[0] = 0;
    fade[2] = 0;
    fade[1] = 0;
    c_player_view *view = c_player_view::get_global_player_view();
    if (view != 0)
    {
        const render_camera *camera = view->get_rasterizer_camera();
        // match: 0x169780: the direct component differences preserve the component load schedule
        real_vector3d distance_vector;
        distance_vector.i = object_center->x - camera->position.x;
        distance_vector.j = object_center->y - camera->position.y;
        distance_vector.k = object_center->z - camera->position.z;
        float distance = sqrtf(distance_vector.i * distance_vector.i + distance_vector.j * distance_vector.j +
            distance_vector.k * distance_vector.k) * camera->field_of_view_scale;
        if (dead_biped)
        {
            object_header_datum *headers = (object_header_datum *)object_header_data->data;
            object_datum *object = (object_datum *)headers[datum_index_to_absolute_index(object_index)].datum;
            long tick = game_time_globals->time - object->last_motion_time;
            distance = distance * render_objects_static_lighting_fade_scale((float)tick *
                game_time_globals->tick_length);
        }
        visibility_render_objects_compute_lod_transparency(object_index, distance, &fade[0]);
        if (!potentially_has_shadow)
        {
            fade[2] = 0;
        }
        else
        {
            if (fade[2] != 0)
            {
                long cached_index = object_get_cached_render_state(object_index);
                if (cached_index != -1)
                {
                    float brightness = PIN(
                        datum_get<object_render_state>(g_cached_object_render_states, cached_index)
                            ->render_info.lightprobe_sample.dominant_light_contrast,
                        k_render_objects_static_lighting_alpha_minimum, 8.0f);
                    fade[2] = (unsigned char)(((brightness - k_render_objects_static_lighting_alpha_minimum) *
                        (float)fade[2]) * 0.16666667f);
                }
            }
        }
    }
    else
    {
        fade[2] = 255;
        fade[1] = 255;
        fade[0] = 255;
    }
    if (potentially_has_shadow && dead_biped)
    {
        bool found = false;
        for (long index = 0; index < 4; ++index)
        {
            c_director *entry = g_director_globals->directors[index].get_director();
            if (entry->get_camera()->get_target() == object_index)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            object_header_datum *headers = (object_header_datum *)object_header_data->data;
            unit_datum *object = (unit_datum *)headers[datum_index_to_absolute_index(object_index)].datum;
            long tick = game_time_globals->time - object->unit.time_of_death;
            float spawn_fade = 1.0f - ((float)tick * game_time_globals->tick_length -
                k_render_objects_static_lighting_alpha_minimum);
            float spawn_scale = PIN(spawn_fade, 0.0f, 1.0f);
            fade[2] = (unsigned char)((float)fade[2] * spawn_scale);
        }
    }
    if (object_type == _object_type_biped)
    {
        object_header_datum *headers = (object_header_datum *)object_header_data->data;
        unit_datum *object = (unit_datum *)headers[datum_index_to_absolute_index(object_index)].datum;
        float factor = object->unit.active_camouflage;
        if (factor >= 0.0f && factor <= 1.0f)
        {
            fade[2] = (unsigned char)((1.0f - factor) * (float)fade[2]);
        }
    }
    if (fade[2] != 0 && ((1 << object_type) & _object_mask_unit) != 0)
    {
        float function_value = 0.0f;
        bool active = false;
        bool extra;
        if (unit_compute_function_value(object_index, _string_id_global__active_camouflage, -1, &function_value, &active, &extra))
        {
            fade[2] = (unsigned char)((1.0f - function_value) * (float)fade[2]);
        }
    }
    *(long *)out_transparency = *(long *)fade;
}

__forceinline void s_screen_effect_settings::set_defaults(const float &zero, const float &one)
{
    exposure_boost = zero;
    hue_left = zero;
    hue_right = zero;
    saturate = zero;
    desaturate = zero;
    contrast_enhance = zero;
    gamma_enhance = zero;
    gamma_reduce = zero;
    color_filter.red = one;
    color_filter.green = one;
    color_filter.blue = one;
    real_rgb_color *floor = &color_floor;
    floor->red = zero;
    floor->green = zero;
    floor->blue = zero;
}

// @address 0x17aaf0 screen_effect_sample
extern "C" void screen_effect_sample(const real_point3d *sample_position, const real_vector3d *sample_forward,
    s_screen_effect_settings *result, long first_person_user_index)
{
    const float &zero = 0.0f;
    const float &one = 1.0f;
    scenario *scenario_definition = (scenario *)global_scenario;
    // match: 0x17aaf0: value range assumption guides branch lowering
    __assume(scenario_definition != 0);
    result->set_defaults(zero, one);
    long default_index = scenario_definition->global_screen_effect.index;
    if (default_index != -1)
    {
        s_area_screen_effect_definition *definition =
            (s_area_screen_effect_definition *)global_tag_instances[datum_index_to_absolute_index(default_index)].definition;
        if (definition->effects.count > 0)
            result->accumulate_settings(&definition->effects.address[0].settings, one);
    }

    for (long index = data_next_index(g_screen_effect_data, -1); index != -1; index =
        inl_data_next_index(g_screen_effect_data, index))
    {
        s_screen_effect_datum *screen_effect = &((s_screen_effect_datum
            *)g_screen_effect_data->data)[datum_index_to_absolute_index(index)];
        // match: 0x17aaf0: value range assumption guides branch lowering
        __assume(screen_effect != 0);
        real_vector3d displacement;
        displacement.k = screen_effect->world_position.z - sample_position->z;
        displacement.i = screen_effect->world_position.x - sample_position->x;
        displacement.j = screen_effect->world_position.y - sample_position->y;
        float distance = sqrtf(displacement.k * displacement.k + (displacement.j * displacement.j + displacement.i *
            displacement.i));
        float angle = angle_between_vectors3d(&displacement, sample_forward);
        s_area_screen_effect_definition *definition =
            (s_area_screen_effect_definition *)global_tag_instances[datum_index_to_absolute_index(screen_effect->definition_index)].definition;
        for (long effect_index = 0; effect_index < definition->effects.count; ++effect_index)
        {
            s_single_screen_effect_definition *effect = &definition->effects.address[effect_index];
            if (effect->lifetime <= zero || screen_effect->time_accumulator <= effect->lifetime)
            {
                bool apply = true;
                unsigned long flags = effect->flags;
                if ((flags & 4) != 0 || (flags & 8) != 0)
                {
                    long object_index = screen_effect->get_attached_object_index();
                    if (object_index != -1)
                    {
                        bool first_person = render_object_is_first_person(first_person_user_index, object_index);
                        if (((flags & 4) != 0 && !first_person) || ((flags & 8) != 0 && first_person))
                            apply = false;
                    }
                    else
                        apply = false;
                }
                if (apply)
                {
                    float weight = effect->evaluate_falloff(distance, angle, screen_effect->time_accumulator);
                    if (weight > zero)
                        result->accumulate_settings(&effect->settings, weight);
                }
            }
        }
    }
}

static __forceinline long render_objects_static_lighting_allocate_visible_object()
{
    long index = c_visible_items::m_items.objects.m_count;
    if ((unsigned long)index < c_visible_items::m_items.objects.m_maximum_count)
    {
        ++c_visible_items::m_items.objects.m_count;
        return index;
    }
    return -1;
}

static __forceinline bool render_objects_static_lighting_test_visible_object(const __vector4 *planes, const
    object_datum *object)
{
    real_point3d center = object->bounding_sphere_center;
    return visibility_volume_test_sphere_planes(planes, &center, object->bounding_sphere_radius) != 0;
}

static __forceinline const __vector4 *render_objects_static_lighting_get_active_planes(const
    s_visibility_input *input)
{
    const __vector4 *planes = 0;
    if (input->region.projection_count > 0)
        planes = input->region.projections[0].volume.vector_planes;
    return planes;
}

// @address 0x16a1d8 ?object_add_to_items@c_visibility_collection@@KAJJJMMPAG_N1J@Z
long c_visibility_collection::object_add_to_items(long object_index, long player_window_index, float lod_distance, float screen_pixels,
    unsigned short *object_count, bool perform_child_object_visibility, bool ignore_first_person_objects, long ignore_first_person_user_index)
{
    long result = -1;
    if (!ignore_first_person_objects || !render_object_is_first_person(ignore_first_person_user_index, object_index))
    {
        result = render_objects_static_lighting_allocate_visible_object();
        if (result != -1)
        {
            s_visible_object_render_visibility *visibility_object = &c_visible_items::m_items.objects.data[result];
            object_datum *object = object_get(object_index);
            bool visible = true;
            bool model_flag1 = false;
            bool model_flag2 = false;
            _object_definition *definition =
                (_object_definition
                    *)global_tag_instances[datum_index_to_absolute_index(object->definition_index)].definition;
            if (definition->model.index != -1)
            {
                s_model_definition *model =
                    (s_model_definition
                        *)global_tag_instances[datum_index_to_absolute_index(definition->model.index)].definition;
                model_flag1 = (model->flags & FLAG(_model_active_camo_never_bit)) != 0;
                model_flag2 = (model->flags & FLAG(_model_has_shield_impact_effect_bit)) != 0;
            }
            if (perform_child_object_visibility)
            {
                s_visibility_input *input =
                    (s_visibility_input
                        *)g_visibility_globals.collection_input;
                if (input->region.projection_count > 0)
                {
                    visible =
                        render_objects_static_lighting_test_visible_object(render_objects_static_lighting_get_active_planes(input), object);
                }
            }
            object_visibility_new(visibility_object);
            visibility_object->object_index = object_index;
            if (visible)
                visibility_object->flags |= FLAG(_visibility_object_visible_bit);
            else
                visibility_object->flags &= ~FLAG(_visibility_object_visible_bit);
            if (object->first_widget_index != -1)
                visibility_object->flags |= FLAG(_visibility_object_has_widget_bit);
            else
                visibility_object->flags &= ~FLAG(_visibility_object_has_widget_bit);
            if (model_flag1)
                visibility_object->flags |= FLAG(_visibility_object_never_active_camos_bit);
            else
                visibility_object->flags &= ~FLAG(_visibility_object_never_active_camos_bit);
            if (model_flag2)
                visibility_object->flags |= FLAG(_visibility_object_has_shield_impact_effect_bit);
            else
                visibility_object->flags &= ~FLAG(_visibility_object_has_shield_impact_effect_bit);
            if (!visibility_render_objects_get_model_info(object_index, lod_distance, screen_pixels, player_window_index,
                             &visibility_object->info))
                --c_visible_items::m_items.objects.m_count;
            else
                ++*object_count;
            for (long child_index = object->first_child_object_index; child_index != -1;
                 child_index = object_get(child_index)->next_object_index)
            {
                object_add_to_items(child_index, player_window_index, lod_distance, screen_pixels, object_count,
                             perform_child_object_visibility, ignore_first_person_objects, ignore_first_person_user_index);
            }
        }
    }
    return result;
}

static __forceinline s_object_marker_globals *render_objects_static_lighting_object_marker_globals_get()
{
    return &g_object_marker_globals[g_registered_thread_index - 1];
}

static __forceinline bool render_objects_static_lighting_object_mark(long object_index)
{
    s_object_marker_globals *markers = render_objects_static_lighting_object_marker_globals_get();
    long mark = markers->marker_magic_number;
    long previous = markers->object_marks[datum_index_to_absolute_index(object_index)];
    markers->object_marks[datum_index_to_absolute_index(object_index)] = mark;
    return previous != mark;
}

static __forceinline void render_objects_static_lighting_object_mark_set_data(long object_index, long data)
{
    render_objects_static_lighting_object_marker_globals_get()->object_user_datas[datum_index_to_absolute_index(object_index)]
        = data;
}

static __forceinline long render_objects_static_lighting_allocate_visible_hierarchy()
{
    long index = c_visible_items::m_items.root_objects.m_count;
    if ((unsigned long)index < c_visible_items::m_items.root_objects.m_maximum_count)
    {
        ++c_visible_items::m_items.root_objects.m_count;
        return index;
    }
    return -1;
}

// @address 0x169fe8 ?add_root_object@c_visibility_collection@@SAJJPBTreal_point3d@@MJ_N11JUs_lod_transparency@@11J@Z
long c_visibility_collection::add_root_object(long object_index, const real_point3d *object_center, float object_radius,
    long player_window_index, bool lit, bool shadow_casting, bool fully_contained, long region_cluster_memory,
    s_lod_transparency lod_transparency, bool calculate_lod, bool ignore_first_person_objects, long ignore_first_person_user_index)
{
    long hierarchy_index = render_objects_static_lighting_allocate_visible_hierarchy();
    if (hierarchy_index != -1)
    {
        s_visible_object_hierarchy *hierarchy = &c_visible_items::m_items.root_objects.data[hierarchy_index];
        if (render_objects_static_lighting_object_mark(object_index))
            render_objects_static_lighting_object_mark_set_data(object_index, hierarchy_index);

        hierarchy->flags = (lit ? FLAG(_visible_item_lit_bit) : 0) | (shadow_casting ? FLAG(_visible_item_shadow_casting_bit) : 0) | (fully_contained ? FLAG(_visible_item_fully_visible_bit) : 0);
        hierarchy->region_cluster_bitvector_start_index = -1;
        hierarchy->visibility_object_index_count = 0;
        hierarchy->lod_transparency = lod_transparency;

        object_datum *object = object_get(object_index);
        bool perform_child_object_visibility = object->object_identifier.get_source() == _object_source_sky;
        float lod_distance = 0.0f;
        float screen_pixels = 1280.0f;
        if (calculate_lod)
        {
            c_player_view *view = c_player_view::get_global_player_view();
            if (view)
            {
                screen_pixels = render_projection_sphere_diameter_in_pixels(&view->m_render_projection, object_center,
                                                 object->scale * object_radius);
                if (view->get_render_camera() != 0)
                {
                    real_vector3d vector;
                    vector.j = 0.0f;
                    vector_from_points3d(object_center, &view->get_render_camera()->position, &vector);
                    lod_distance = magnitude3d(&vector);
                }
            }
        }
        hierarchy->first_visibility_object_index = object_add_to_items(object_index, player_window_index, lod_distance,
            screen_pixels,
                                               &hierarchy->visibility_object_index_count, perform_child_object_visibility, ignore_first_person_objects,
                                                   ignore_first_person_user_index);
    }
    return hierarchy_index;
}

static __forceinline object_header_datum *render_objects_static_lighting_sample_header_in_array(object_header_datum *headers,
    long object_index)
{
    return &headers[datum_index_to_absolute_index(object_index)];
}

static __forceinline object_header_datum *render_objects_static_lighting_sample_header(long object_index)
{
    return render_objects_static_lighting_sample_header_in_array((object_header_datum *)object_header_data->data,
        object_index);
}

static __forceinline bool render_objects_static_lighting_sample_model_flag(
    long model_index, unsigned long flag, const cache_file_tag_instance *tag_instances)
{
    return model_index != -1 &&
        (((const s_model_definition *)tag_instances[datum_index_to_absolute_index(model_index)].definition)->flags &
            flag) != 0;
}

static __forceinline bool render_objects_static_lighting_sample_sky(
    long (*const &getter)(long, s_geometry_sample *), long object_index, s_geometry_sample *sample)
{
    long status = getter(object_index,  sample);
    return _geometry_sample_result_sampled == status;
}

static __forceinline void render_objects_static_lighting_sample_compressed(
    const half_rgb_lightprobe_with_dominant_light *probe, long object_index, s_geometry_sample *sample)
{
    real_point3d point = object_get(object_index)->bounding_sphere_center;
    convert_probe_to_lighting_sample(probe, &point,  sample);
}

// @address 0x16ca78 lights_prepare_for_object_static_new
extern "C" bool lights_prepare_for_object_static_new(long object_index, bool does_not_have_valid_sample, s_geometry_sample *lighting_sample, long has_valid_lighting_before)
{
    object_datum *object = object_get(object_index);
    object_header_datum *header = render_objects_static_lighting_sample_header(object_index);
    const _object_definition *definition =
        (const _object_definition
            *)global_tag_instances[datum_index_to_absolute_index(object->definition_index)].definition;
    long model_index = definition->model.index;
    bool sky_only = render_objects_static_lighting_sample_model_flag(model_index, FLAG(_model_use_sky_lighting_bit), global_tag_instances);
    // match: 0x16ca78: const reference binding preserves temporary lifetime
    const unsigned long &effects_only_value = (unsigned
        char)render_objects_static_lighting_sample_model_flag(model_index, FLAG(_model_use_airprobe_lighting_bit), global_tag_instances);
    // match: 0x16ca78: const reference binding preserves temporary lifetime
    const unsigned char &effects_only = (unsigned char)effects_only_value;
    if (sky_only)
        return render_objects_static_lighting_sample_sky(lights_sky_lighting_at_point_new, object_index, lighting_sample);

    bool sampled = false;
    const scenario *scenario_definition =
        (const scenario *)global_scenario;
    if (effects_only && render_objects_sample_effect_lightprobe(0, object_index, &object->bounding_sphere_center,
        (s_effect_lightprobe_result *)lighting_sample) == _geometry_sample_result_sampled)
        sampled = true;
    const object_datum *lighting = (const object_datum *)object;
    if (!sampled && lighting->air_probe_index != -1 && scenario_definition->new_lightmaps.index != -1)
    {
        if (lighting->air_probe_index == 30000)
        {
            if (render_objects_sample_effect_lightprobe(0, object_index, &object->bounding_sphere_center,
                (s_effect_lightprobe_result *)lighting_sample) == _geometry_sample_result_sampled)
                sampled = true;
        }
        else if (lighting->air_probe_index >= 0)
        {
            if (geometry_sampler_sample_one_air_probe(&object->bounding_sphere_center, lighting->air_probe_index,
                (s_geometry_sampling_probe *)lighting_sample) == 0)
                sampled = true;
        }
    }
    if (!sampled && lighting->stock_probe_index != -1 && scenario_definition->new_lightmaps.index != -1)
    {
        object_header_datum *sample_header = render_objects_static_lighting_sample_header(object_index);
        const half_rgb_lightprobe_with_dominant_light *probe;
        short object_type = sample_header->type;
        if (object_type == _object_type_scenery)
        {
            if (!(header->flags & FLAG(_object_header_being_deleted_bit)))
            {
                const s_scenario_lightmap *lightmap =
                    (const s_scenario_lightmap
                        *)global_tag_instances[datum_index_to_absolute_index(scenario_definition->new_lightmaps.index)].definition;
                probe = &((const s_scenario_lightmap_scenery_probe
                    *)lightmap->scenery_probes.address)[lighting->stock_probe_index].probe;
                render_objects_static_lighting_sample_compressed(probe, object_index, lighting_sample);
                sampled = true;
            }
        }
        else if (object_type == _object_type_machine)
        {
            const s_scenario_lightmap *lightmap =
                (const s_scenario_lightmap
                    *)global_tag_instances[datum_index_to_absolute_index(scenario_definition->new_lightmaps.index)].definition;
            const s_scenario_lightmap_device_machine_probe_data *machine = &((const s_scenario_lightmap_device_machine_probe_data
                *)lightmap->device_probes.address)[lighting->stock_probe_index];
            if (!(header->flags & FLAG(_object_header_being_deleted_bit)) && machine->probes_count > 0)
            {
                probe = &machine->probes[0].probe;
                render_objects_static_lighting_sample_compressed(probe, object_index, lighting_sample);
                sampled = true;
            }
        }
    }
    if (!sampled)
    {
        long flags = 0;
        long needs_fallback = false;
        bool vertical_only = false;
        if (definition->type == _object_type_vehicle)
        {
            if ((1 << vehicle_get_type(object_index)) & (FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter) | FLAG(_vehicle_type_vtol)))
                vertical_only = true;
        }
        else if (definition->type == _object_type_biped)
        {
            if (((const biped_datum
                *)object_get(object_index))->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
                vertical_only = true;
        }
        else if (definition->type == _object_type_creature)
        {
            const object_datum *giant = object_get(object_index);
            const giant_definition *giant_tag =
                (const giant_definition
                    *)global_tag_instances[datum_index_to_absolute_index(giant->definition_index)].definition;
            typedef char light_toggle_name_offset[(offsetof(giant_definition, integrated_light_toggle_effect.name) == 0x110) ? 1 : -1];
            unsigned long light_toggle_name_bits;
            memcpy(&light_toggle_name_bits, &giant_tag->integrated_light_toggle_effect.name, sizeof(light_toggle_name_bits));
            if ((bool)((light_toggle_name_bits >> 4) & 1))
                vertical_only = true;
        }
        if ((bool)((object->flags >> _object_static_lighting_raycast_sideways_bit) & 1))
            flags |= 1;
        if ((bool)((definition->flags >> _object_searches_lightmaps_on_failure_bit) & 1))
            flags |= 1;
        bool unlit = false;
        long result = lights_distant_lighting_at_point_new(flags, object_index, object_index, does_not_have_valid_sample,
            &object->bounding_sphere_center, lighting_sample, 0, vertical_only);
        if (result == _geometry_sample_result_no_lightprobes || result == _geometry_sample_result_no_geometry || result == _geometry_sample_result_no_lightmap || result == _geometry_sample_result_unlit_geometry)
        {
            needs_fallback = true;
            if (result == _geometry_sample_result_unlit_geometry)
                unlit = true;
        }
        if ((unsigned char)needs_fallback && !vertical_only && (flags & 1))
        {
            flags |= 1;
            result = lights_distant_lighting_at_point_new(flags, object_index, object_index, does_not_have_valid_sample,
                &object->bounding_sphere_center, lighting_sample, 0, vertical_only);
            needs_fallback = result == _geometry_sample_result_no_lightprobes || result == _geometry_sample_result_no_geometry || result == _geometry_sample_result_no_lightmap || result == _geometry_sample_result_unlit_geometry;
            if (result == _geometry_sample_result_unlit_geometry)
                unlit = true;
        }
        if ((unsigned char)needs_fallback && result != _geometry_sample_result_no_lightmap && !(unlit && (unsigned char)has_valid_lighting_before))
        {
            result = render_objects_sample_effect_lightprobe(flags, object_index, &object->bounding_sphere_center,
                (s_effect_lightprobe_result *)lighting_sample);
            needs_fallback = result == _geometry_sample_result_no_lightprobes || result == _geometry_sample_result_no_geometry || result == _geometry_sample_result_no_lightmap || result == _geometry_sample_result_unlit_geometry;
        }
        if ((unsigned char)needs_fallback && !(unlit && (unsigned char)has_valid_lighting_before))
        {
            if (lights_sky_lighting_at_point_new(object_index,  lighting_sample) == _geometry_sample_result_sampled)
                needs_fallback = false;
        }
        return !(unsigned char)needs_fallback;
    }
    return true;
}

// @rdata 0x8202496c
static const float k_render_objects_static_lighting_refresh_epsilon = 0.0001f;
// @rdata 0x82022e18
static const float k_render_objects_static_lighting_refresh_cubemap_rate = 0.1f;
// @rdata 0x82033e58
static const float k_render_objects_static_lighting_refresh_rate = 0.2f;

static __forceinline void render_objects_static_lighting_refresh_cubemap(c_dynamic_cubemap_sample *sample, float rate)
{
    sample->m_blend_factor += rate;
    if (sample->m_blend_factor > 1.0f)
        sample->m_blend_factor = 1.0f;
}

static __forceinline float render_objects_static_lighting_refresh_magnitude3d(const real_vector3d *vector)
{
    return sqrtf(vector->i * vector->i + vector->j * vector->j + vector->k * vector->k);
}

static __forceinline float render_objects_static_lighting_refresh_distance3d(const real_point3d *a, const real_point3d
    *b)
{
    real_vector3d delta;
    delta.j = 0.0f;
    delta.k = 0.0f;
    vector_from_points3d(a, b, &delta);
    return render_objects_static_lighting_refresh_magnitude3d(&delta);
}

#ifdef HALO3_64BIT
// PC: an object's light is sampled every few frames and blended in a little each frame, by amounts made for the 360's 30
// frames a second. At higher frame rates the light would change many times faster, so both go by the time passed instead.
static const float k_render_objects_static_lighting_frames_per_millisecond = 30.0f / 1000.0f;

// Use one timestamp for all objects and views, including the decision to sample again.
static float render_objects_static_lighting_frame_fraction(unsigned long *frame_milliseconds)
{
    static long last_frame_index = -1;
    static unsigned long last_milliseconds;
    static float fraction = 1.0f;
    const long frame_index = c_render_globals::get_frame_index();
    if (frame_index != last_frame_index)
    {
        const unsigned long milliseconds = GetTickCount();
        const unsigned long elapsed = milliseconds - last_milliseconds;
        // 30 to 33 milliseconds are a frame at 30 frames a second, timed in whole milliseconds
        fraction = elapsed >= 30 ? 1.0f : (float)elapsed * k_render_objects_static_lighting_frames_per_millisecond;
        last_milliseconds = milliseconds;
        last_frame_index = frame_index;
    }
    *frame_milliseconds = last_milliseconds;
    return fraction;
}

// `rate`, the share of the way to the target a value moves in one of the 360's frames, for part of such a frame.
static __forceinline float render_objects_static_lighting_partial_rate(float rate, float fraction)
{
    // Fast film playback can put the rate above 1. Keep the retail clamp even on a full frame.
    rate = PIN(rate, 0.0f, 1.0f);
    return fraction >= 1.0f ? rate : 1.0f - (float)pow(1.0f - rate, fraction);
}
#endif

// @address 0x465a78 object_refresh_lighting
extern "C" void object_refresh_lighting(long render_state_index, long object_index, float level_of_detail_pixels)
{
    object_render_state *state =
        (object_render_state *)render_objects_static_lighting_cached_get(render_state_index);
    long frames_since_sample = c_render_globals::get_frame_index() - state->refresh_frame_index;
    object_datum *object = object_get(object_index);
    float radius = object->bounding_sphere_radius;
    bool is_sky = false;
    if (((1 << ((object_header_datum *)object_header_data->data)[datum_index_to_absolute_index(object_index)].type)
        & _object_mask_scenery)
        && (((_scenery_datum *)object)->flags & FLAG(_scenery_sky_visibility_bit)))
        is_sky = true;
    if (is_sky)
    {
        const _object_definition *definition =
            (const _object_definition
                *)global_tag_instances[datum_index_to_absolute_index(object->definition_index)].definition;
        const s_model_definition *model =
            (const s_model_definition
                *)global_tag_instances[datum_index_to_absolute_index(definition->model.index)].definition;
        const render_model_definition *render_model =
            (const render_model_definition
                *)global_tag_instances[datum_index_to_absolute_index(model->render_model_index)].definition;
        render_lighting *lighting = &state->render_info.lighting;
        memcpy(lighting->lightprobe_sample.light_probe_r, render_model->default_lightprobe_r, 9 * sizeof(*lighting->lightprobe_sample.light_probe_r));
        memcpy(lighting->lightprobe_sample.light_probe_g, render_model->default_lightprobe_g, 9 * sizeof(*lighting->lightprobe_sample.light_probe_g));
        memcpy(lighting->lightprobe_sample.light_probe_b, render_model->default_lightprobe_b, 9 * sizeof(*lighting->lightprobe_sample.light_probe_b));
        real_vector3d direction;
        real_rgb_color color;
        float intensity;
        calculate_dominant_light_from_lightprobe(render_model->default_lightprobe_r, render_model->default_lightprobe_g,
            render_model->default_lightprobe_b, &direction, &color, &intensity);
        lighting->shadow_direction = direction;
        lighting->lightprobe_sample.m_dominant_light_dir = direction;
        lighting->lightprobe_sample.dominant_light_intensity = color;
        lighting->lightprobe_sample.dominant_light_contrast = intensity;
        state->valid_lighting = true;
        state->reach_desired_lighting = true;
    }
    else if (frames_since_sample)
    {
        long frames_since_update = c_render_globals::get_frame_index() - state->render_frame_index;
        bool refresh_sample = false;
        bool refresh_lighting = false;
        bool snap = false;
        bool invalid = !state->valid_lighting || !state->valid_sample_has_been_made;
        if (frames_since_sample < 0)
            frames_since_sample = 1;
#ifdef HALO3_64BIT
        bool at_rest = false;
        unsigned long frame_milliseconds;
        const float frame_fraction = render_objects_static_lighting_frame_fraction(&frame_milliseconds);
        if (state->refresh_frame_index != -1)
            frames_since_sample = MIN(frames_since_sample, (long)((float)(frame_milliseconds - state->sample_milliseconds) *
                k_render_objects_static_lighting_frames_per_millisecond + 0.5f));
#endif
        float distance = render_objects_static_lighting_refresh_distance3d(&state->refresh_sample_position,
            &object->bounding_sphere_center);
        bool stale;
        if (state->render_frame_index == -1 || frames_since_update > 1)
            stale = true;
        else
            stale = false;
        if (invalid)
        {
            refresh_sample = true;
            refresh_lighting = true;
            snap = true;
        }
        else
        {
            float distance_threshold = MAX(0.05f, MAX(k_render_objects_static_lighting_refresh_rate /
                MAX((float)frames_since_sample, 1.0f), 0.05f) * radius);
            if (distance > distance_threshold && frames_since_sample > 2)
            {
                refresh_sample = true;
                refresh_lighting = true;
            }
            if (!stale)
            {
                real_vector3d velocity;
                object_get_velocities(object_index, &velocity, 0);
                if (!(bool)((object->flags >> _object_cinematic_visibility_bit) & 1) &&
                    sqrtf((velocity.j * velocity.j + velocity.i * velocity.i) + velocity.k * velocity.k) <
                        k_render_objects_static_lighting_refresh_epsilon)
                {
                    snap = true;
                    refresh_sample = false;
                    refresh_lighting = false;
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
                    at_rest = true;
#else
                    state->reach_desired_lighting = true;
#endif
                }
            }
        }
        if (!invalid && refresh_sample && state->refresh_frame_index != -1 && frames_since_update < 2)
        {
            if (level_of_detail_pixels > 400.0f)
                refresh_sample = frames_since_sample > 2;
            else if (level_of_detail_pixels > 200.0f)
                refresh_sample = frames_since_sample > 5;
            else if (level_of_detail_pixels > 100.0f)
                refresh_sample = frames_since_sample > 8;
            else if (level_of_detail_pixels > 50.0f)
                refresh_sample = frames_since_sample > 15;
            else if (level_of_detail_pixels > 10.0f)
                refresh_sample = frames_since_sample > 45;
            else
                refresh_sample = frames_since_sample > 60;
        }
#if defined(HALO3_64BIT) && (!defined(_XBOX) || defined(__clang__))
        // A move can end between scheduled samples. Sample the final position once, even for a low LOD.
        // If it was already sampled, let snap finish any blend still in progress.
        if (at_rest && !state->lighting_at_rest && distance > k_render_objects_static_lighting_refresh_epsilon)
            refresh_sample = true;
        state->lighting_at_rest = at_rest;
#endif
        if (refresh_lighting && stale)
            snap = true;
        if (refresh_sample)
        {
            state->render_info.cubemap_state.search_for_cubemap_sample(&object->bounding_sphere_center,
                k_render_objects_static_lighting_refresh_cubemap_rate);
            state->refresh_frame_index = c_render_globals::get_frame_index();
#ifdef HALO3_64BIT
            state->sample_milliseconds = frame_milliseconds;
#endif
            if (lights_prepare_for_object_static_new(object_index, invalid, &state->target_sample, state->valid_lighting))
            {
                state->valid_sample_has_been_made = true;
                state->refresh_sample_position = object->bounding_sphere_center;
                s_geometry_sample *sample = &state->target_sample;
                state->target_down.i = -sample->m_dominant_light_dir.i;
                state->target_down.j = -sample->m_dominant_light_dir.j;
                state->target_down.k = -sample->m_dominant_light_dir.k;
                if (magnitude3d(&state->target_down) < 0.01f)
                    state->target_down = *global_down3d;
                normalize3d(&state->target_down);
                state->reach_desired_lighting = false;
                if (!state->target_sample.needs_interpolation)
                    snap = true;
            }
        }
        if ((refresh_lighting && state->valid_sample_has_been_made) || !state->reach_desired_lighting)
        {
            if (state->valid_lighting && !snap)
            {
                render_lighting *lighting = &state->render_info.lighting;
                render_lighting *target = &state->desired_lighting;
                const float minimum_speed = 0.15f;
                const float maximum_speed = 30.0f;
                real_vector3d velocity;
                object_get_velocities(object_index, &velocity, 0);
                float speed = sqrtf((velocity.j * velocity.j + velocity.i * velocity.i) + velocity.k * velocity.k);
                float fraction = (speed - minimum_speed) / (maximum_speed - minimum_speed);
                fraction = PIN(fraction, 0.0f, 1.0f);
                fraction /= (radius > k_render_objects_static_lighting_refresh_epsilon ? radius : 1.0f);
                fraction = PIN(fraction, 0.0f, 1.0f);
                float rate = fraction * k_render_objects_static_lighting_refresh_rate;
                rate *= (game_in_progress() ? game_time_globals->speed : 1.0f)
                    * (game_is_playback() ? saved_film_manager_globals.playback_game_speed : 1.0f);
                rate = MAX(rate, 0.08f);
#ifdef HALO3_64BIT
                state->reach_desired_lighting = interpoloate_lighting_sample(&lighting->lightprobe_sample, &target->lightprobe_sample,
                    render_objects_static_lighting_partial_rate(rate, frame_fraction), 0);
                render_objects_static_lighting_refresh_cubemap(&lighting->cubemap_state, rate * 0.5f * frame_fraction);
                interpolate_vector(&lighting->shadow_direction, &target->shadow_direction, render_objects_static_lighting_partial_rate(
                    rate * k_render_objects_static_lighting_refresh_cubemap_rate, frame_fraction));
#else
                state->reach_desired_lighting = interpoloate_lighting_sample(&lighting->lightprobe_sample,
                    &target->lightprobe_sample, MAX(0.0f, MIN(rate, 1.0f)), 0);
                render_objects_static_lighting_refresh_cubemap(&lighting->cubemap_state, rate * 0.5f);
                interpolate_vector(&lighting->shadow_direction, &target->shadow_direction, rate *
                    k_render_objects_static_lighting_refresh_cubemap_rate);
#endif
            }
            else
            {
                state->render_info.shadow_direction = state->target_down;
                state->render_info.lightprobe_sample = state->target_sample;
                state->render_info.cinematic_sh_light_index = state->instance_index;
                state->reach_desired_lighting = true;
            }
            state->valid_lighting = true;
        }
        else
        {
            render_objects_static_lighting_refresh_cubemap(&state->render_info.cubemap_state, 1.0f);
        }
    }
    state->render_frame_index = c_render_globals::get_frame_index();
    state->render_info.shadow_direction.k = -fabsf(state->render_info.shadow_direction.k);
    if (state->render_info.shadow_direction.k > -0.1f)
        state->render_info.shadow_direction.k = -0.1f;
}

typedef t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_cached_object_render_states_allocator>
    t_cached_object_render_states_allocator;
t_cached_object_render_states_allocator g_cached_object_render_states_allocator;

extern "C" {
__declspec(thread) s_data_array *g_cached_object_render_states;
}

