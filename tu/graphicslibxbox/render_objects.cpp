// graphicslibxbox/render_objects.obj: from the records 0x1638f8 0x1639e0 0x163b78 0x163df0 0x1641f8 0x1643b8 0x164458 0x1644b8 0x164540 0x164f90 0x165218 0x165350 0x165520 0x1655f0 0x165860 0x165998 0x16bd70 0x170880 0x170958 0x170a18 0x170aa8 0x170c98 0x172c48 0x172f50 0x1741d0 0x176110 0x17ec20 0x17f970 0x17fa98 0x180598 0x202a40 0x23d168 0x23d1f8 0x4470b0 0x447b60 0x447b78 0x468ef0 0x468f00 0x468f70 0x468fd0 0x469228 0x469290 0x4695d0 0x469638 0x4696b0 0x469b78 0x469d60 0x469e98 0x469fe0 0x46a1d8 0x46a278 0x46a290
#include "tag_files/string_ids.h"
#include "cseries/string_literal_pool.h"
#include "cseries/pointer_utilities.h"
#include "rasterizer/rasterizer_device_state.h"
#include "rasterizer/rasterizer_sampler_filter_state.h"
#include "camera/observer_gamestate_tls.h"
#include "rasterizer/rasterizer_synchronization.h"
#include "rasterizer/xenon/command_buffer_cache.h"
#include "math/d3dx_matrix.h"
#include "cseries/placement_new.h"
#include "cutscene/cinematic_new_globals_types.h"
#include "interface/chud/chud_manager.h"
#include "visibility/visible_items_types.h"
#include "effects/effect_array_globals.h"
#include "visibility/visible_items.h"
#include "render/render_object_storage.h"
#include "render/render_simple_lights.h"
#include "rasterizer/rasterizer_device_globals.h"
#include "structures/structure_bsp_tag.h"
#include "rasterizer/xenon/rasterizer_xenon_device.h"
#include "rasterizer/xenon/rasterizer_xenon_d3d.h"
#include "render/render_objects_submission_globals.h"
#include "render/render_objects_globals.h"
#include "render_methods/render_method_data.h"
#include "rasterizer/rasterizer_implicit_geometry_types.h"
#include "game/game_engine_scoring_globals.h"
#include "render/render_player_view_globals.h"
#include "render/render_water_globals.h"
#include "render_methods/render_method_submit_globals.h"
#include "rasterizer/rasterizer_viewport_state.h"
#include "effects/lens_flare_attachment_types.h"
#include "rasterizer/rasterizer_main_globals.h"
#include "render/render_camera_types.h"
#include "objects/object_reference_types.h"
#include "game/game_globals_storage.h"
#include "game/game_state_accessors.h"
#include "memory/data_types.h"
#include "memory/data.h"
#include "memory/datum_index.h"
#include "math/real_math_types.h"
#include "math/real_math.h"
#include "math/matrix_math_types.h"
#include "tag_files/tag_types.h"
#include "objects/object_datum.h"
#include "objects/object_placement.h"
#include "objects/widgets/widget_types.h"
#include "render/render_object_globals_types.h"
#include "structures/structure_globals.h"
#include "structures/structure_seam_cluster_stack.h"
#include "models/model_skinning_types.h"
#include "models/render_model_definitions.h"
#include "scenario/scenario_structure_bsp_reference.h"
#include "structures/structure_seams.h"
#include "rasterizer/rasterizer_hdr_targets.h"
#include "render/render_quality_settings.h"
#include "game/game_engine_list.h"
#include <ppcintrinsics.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "cache/restricted_memory_regions.h"
#include "objects/objects.h"
#include "effects/player_effects.h"
#include "game/game_engine_display.h"
#include "game/game_engine_util.h"
#include "game/game_time.h"
#include "game/game_time_types.h"
#include "interface/chud/chud.h"
#include "interface/chud/chud_draw.h"
#include "structures/structure_cluster_portal.h"
#include "scenario/scenario_tag.h"
#include "geometry/render_geometry_types.h"
#include "geometry/compression_info_types.h"
#include "cache/restricted_memory_layout.h"
#include "cache/restricted_memory.h"
#include "interface/interface_constants.h"
#include "models/model_skinning.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/rasterizer_occlusion_queries.h"
#include "render/render.h"
#include "render/render_mesh.h"
#include "render/render_objects.h"
#include "render/render_objects_static_lighting.h"
#include "render_methods/render_method_submit.h"
#include "structures/structures.h"
#include "units/vehicle_type_component.h"
#include "visibility/visibility_render_objects.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "interface/user_interface.h"
#include "rasterizer/dx9/rasterizer_dx9_dynamic_geometry.h"
#include "rasterizer/rasterizer_implicit_geometry.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "rasterizer/xenon/rasterizer_xenon_main.h"
#include "render/render_water.h"
#include "rasterizer/rasterizer_states.h"
#include "render/render_lens_flares.h"
#include "render/render_lights.h"
#include "render/views/render_player_view.h"
#include "math/matrix_math.h"
#include "game/game_engine_default.h"
#include "game/player_masks_types.h"
#include "effects/transparent_sort_layer_types.h"
#include "cache/cache_files.h"
#include "scenario/scenario.h"
#include "sky_atm/atmosphere.h"
#include "game/player_mapping_types.h"
#include "render/render_transparents.h"
#include "models/model_skinning_matrix_types.h"
#include "render/lighting_interface.h"
#include "main/screenshot_globals_header.h"
#include "memory/tls_data_arrays.h"
#include "render/render_object_info.h"
#include "objects/object_material_types.h"
#include "models/model_types.h"
#include "sky_atm/sky_atm_parameters_types.h"
#include "rasterizer/rasterizer_game_states.h"
#include "rasterizer/xenon/rasterizer_device_types.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "render_methods/render_method_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_stencil.h"
#include "geometry/geometry_material_types.h"
#include "geometry/render_geometry_parts.h"
#include "geometry/render_geometry_mesh_types.h"
#include "render/object_renderer.h"
#include "rasterizer/rasterizer_main.h"
#include "render/render_view.h"
#include "camera/director_globals_types.h"
#include "camera/saved_film_director_storage.h"
#include "render/render_first_person_globals_types.h"
#include "cache/restricted_memory_region_members.h"
#include "sky_atm/weighted_atmosphere_parameters.h"
#include "render/render_objects_dependencies.h"
#include "render/render_lighting_types.h"
#include "render/views/player_view_types.h"
#include "render/render_visibility_collection_imports.h"
#include "rasterizer/rasterizer_skinning_memory_types.h"
#include "math/matrix_math_functions.h"
#include "objects/object_marker_globals_types.h"
#include "visibility/visibility_collection.h"
#include "render/render_water_xenon.h"
#include "objects/object_definitions.h"
#include "objects/object_attachment_types.h"
#include "effects/lens_flares.h"
#include "geometry/transparent_sorting_node_types.h"
#include "render_methods/render_method.h"
#include "render/shader_extern_info_types.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "game/game_globals.h"
#if !defined(_XBOX) || defined(__clang__)
#include "platform/renderer.h"
#endif
#include "rasterizer/rasterizer_state_globals.h"
#include "render/water_renderer.h"
#include "sky_atm/atmosphere_fog_interface.h"
#include "render/screen_postprocess.h"
#include "rasterizer/rasterizer_render_target_types.h"
#include "rasterizer/rasterizer_stipple.h"
#include "objects/object_header.h"
#include "objects/object_markers_inline.h"
#include "objects/object_node_matrices_inline.h"
#include "tag_files/tag_groups.h"
#include "interface/chud/chud_user_data_types.h"
#include "game/director_perspective_types.h"
#include "effects/contrail_system.h"

struct s_shield_impact_parameters
{
    s_tag_reference m_shield_impact_noise_texture1;
    s_tag_reference m_shield_impact_noise_texture2;
    float extrusion_distance;
    float texture_scale;
    float scroll_speed;
    float plasma_sharpness1;
    float plasma_scale1;
    float plasma_threshold1;
    float plasma_sharpness2;
    float plasma_scale2;
    float plasma_threshold2;
    real_rgb_color overshield_color1;
    float overshield_intensity1;
    real_rgb_color overshield_color2;
    float overshield_intensity2;
    real_rgb_color overshield_ambient_color;
    float overshield_ambient_intensity;
    real_rgb_color shield_impact_color1;
    float shield_impact_intensity1;
    real_rgb_color shield_impact_color2;
    float shield_impact_intensity2;
    real_rgb_color shield_impact_ambient_color;
    float shield_impact_ambient_intensity;
};


// @address 0x8e688a g_disable_render_state_cache_optimization
unsigned char g_disable_render_state_cache_optimization;
// @address 0x8e688b g_render_method_submit_cached_state_enabled
// @address 0x1201f0c g_director_globals
// @address 0x8e6738 ?x_current_player_view@c_player_view@@1PAV1@A
// @address 0x17f120 ?rasterizer_set_packed_blend_state@@YAXPAUD3DDevice@@KUblend_state_value@@@Z
// @address 0x12020c0 g_cinematic_light_globals
// @address 0x815390 g_object_marker_globals
// @address 0x75e330 widget_type_definitions
// @address 0x8c3f24 ?g_active_structure_bsp_mask@@3KA
// @address 0x8e66f0 g_rasterizer_device
// @address 0x83f624 g_rasterizer_alpha_blend_mode
// @address 0x7e6bf8 g_rasterizer_sampler_filter_modes
// @address 0x1a5df8 rasterizer_device_set_sampler_filter_modes
// @flags /TP /O2
// @address 0x12020e4 g_render_object_globals
extern "C" {
__declspec(thread) s_render_object_globals *g_render_object_globals;
}
// @address 0x5bb5c0 D3DDevice_SetRenderState_ClipPlaneEnable
// @address 0x5bc8d0 D3DDevice_SetClipPlane
struct s_data_array;

struct s_data_array;

// @address 0x182fc8 ?pop_marker@c_object_renderer@@SAXXZ
// @address 0x213188 ?__tls_set_g_observer_gamestate_globals_allocator@@YAXPAX@Z
// @address 0x47fd10 ?__tls_set_g_render_object_globals_allocator@@YAXPAX@Z
// @address 0x47fd20 ?add_object_render_context@c_object_renderer@@SAJXZ

struct s_render_object_info;
// @address 0x7574fc g_object_to_use_special_alpha_on
// @address 0x757500 g_physics_object_to_use_special_alpha_on

// 0x1643b8

// @address 0x1744c8 object_get_render_model_instance_bitfield_visible
extern "C" bool object_get_render_model_instance_bitfield_visible(long object_index, void **instance_bitfield)
{
  object_datum *object = object_get(object_index);
  if ((bool)(_rotl(object->flags, 32 - _object_render_model_has_instances_bit) & 1)) {
    short *block_offset = &object->region_information_offset;
    *instance_bitfield = (char *)object + (block_offset[-1] + *block_offset) - 8;
    return true;
  }
  return false;
}

struct s_shield_impact_parameters;



static __forceinline bool render_objects_bsp_is_active(long bsp_index)
{
  return (unsigned long)bsp_index <= 15 && ((1 << bsp_index) & g_active_structure_bsp_mask) != 0;
}

static __forceinline int render_objects_thread_index()
{
  return g_registered_thread_index;
}
static __forceinline s_structure_globals *render_objects_structure_globals_get()
{
  int current_thread = render_objects_thread_index();
  return &thread_structure_globals[current_thread - 1];
}
static __forceinline void render_objects_cluster_mark(s_cluster_reference reference)
{
  s_structure_globals *globals = render_objects_structure_globals_get();
  globals->cluster_magic_numbers[reference.bsp_index][reference.cluster_index] = globals->cluster_marker;
}
static __forceinline bool render_objects_cluster_unmarked(s_cluster_reference reference)
{
  s_structure_globals *globals = render_objects_structure_globals_get();
  return globals->cluster_magic_numbers[reference.bsp_index][reference.cluster_index] != globals->cluster_marker;
}
static __forceinline structure_bsp *render_objects_bsp_get(long bsp_index)
{
  return (structure_bsp *)tag_get(0, ((scenario_structure_bsp_reference *)global_scenario->structure_bsp_references.address)[bsp_index].structure_bsp.index);
}

// @address 0x175590 structure_distance_to_closest_portal
extern "C" float structure_distance_to_closest_portal(const real_point3d *position, s_cluster_reference cluster_reference)
{
  float result = 3.4028234663852886e+38f;
  structure_bsp *bsp = (structure_bsp *)tag_get(0, 
      ((scenario_structure_bsp_reference *)global_scenario->structure_bsp_references.address)[cluster_reference.bsp_index].structure_bsp.index);
  structure_cluster *cluster = &((structure_cluster *)bsp->clusters.address)[cluster_reference.cluster_index];
  for (long portal_index = 0; portal_index < cluster->portal_indices.count; portal_index++) {
    short portal = (short)((unsigned short *)cluster->portal_indices.address)[portal_index];
    float distance = structure_distance_to_portal((const structure_bsp *)bsp,
        (const cluster_portal *)((char *)bsp->cluster_portals.address + portal * 40), position);
    if (!(result < distance))
      result = distance;
  }
  return result;
}

// @address 0x1753c0 structure_find_closest_cluster_distance_by_seams
extern "C" float structure_find_closest_cluster_distance_by_seams(s_cluster_reference starting_cluster_reference, const real_point3d *position,
                              long *equivalency_classes, s_cluster_reference cluster_reference)
{
  float result;
  if (starting_cluster_reference.bsp_index == cluster_reference.bsp_index && starting_cluster_reference.cluster_index == cluster_reference.cluster_index) {
    result = 0.0f;
  } else {
    result = structure_distance_to_closest_portal(position, cluster_reference);
  }
  long packed_reference = (cluster_reference.bsp_index << 8) + cluster_reference.cluster_index;
  render_objects_cluster_mark(cluster_reference);
  structure_bsp *bsp = render_objects_bsp_get(cluster_reference.bsp_index);
  structure_cluster *cluster = &((structure_cluster *)bsp->clusters.address)[cluster_reference.cluster_index];
  if (cluster->seam_indices.count > 0) {
    s_cluster_stack connected;
    connected.m_count = 0;
    if (structure_seams_connected_cluster_references_get(global_scenario_index, cluster_reference, false, &connected)) {
      for (long i = 0; i < connected.m_count; i++) {
        s_cluster_reference adjacent = connected.m_elements[i];
        if (render_objects_cluster_unmarked(adjacent)) {
          long adjacent_packed = (adjacent.bsp_index << 8) + adjacent.cluster_index;
          equivalency_classes[adjacent_packed] = equivalency_classes[packed_reference];
          float distance = structure_find_closest_cluster_distance_by_seams(starting_cluster_reference, position, equivalency_classes, adjacent);
          if (distance < result)
            result = distance;
        }
      }
    }
  }
  return result;
}

static __forceinline long render_objects_cluster_reference_index(s_cluster_reference reference)
{
  return (reference.bsp_index << 8) + reference.cluster_index;
}

// @address 0x175288 structure_compute_cluster_distances
extern "C" void structure_compute_cluster_distances(s_cluster_reference starting_cluster_reference, const real_point3d *position,
                             long cluster_count, const s_cluster_reference *cluster_references,
                             float *out_cluster_distances)
{
  int current_thread = render_objects_thread_index();
  s_structure_globals *globals_end = thread_structure_globals + current_thread;
  s_structure_globals *globals = globals_end - 1;
  globals->cluster_marker++;
  globals->cluster_marker_initialized = true;
  long cluster_indices[4096];
  for (long i = 0; i < cluster_count; i++) {
    s_cluster_reference reference = cluster_references[i];
    if (globals->cluster_magic_numbers[reference.bsp_index][reference.cluster_index] != globals->cluster_marker) {
      cluster_indices[render_objects_cluster_reference_index(cluster_references[i])] = i;
      out_cluster_distances[i] = structure_find_closest_cluster_distance_by_seams(starting_cluster_reference, position, cluster_indices, reference);
    } else {
      out_cluster_distances[i] = out_cluster_distances[cluster_indices[render_objects_cluster_reference_index(cluster_references[i])]];
    }
  }
  globals_end[-1].cluster_marker_initialized = false;
}

// @address 0x1758d0 ?get_atmosphere_setting@c_atmosphere_fog_interface@@SAPAUc_atmosphere_setting@@Us_cluster_reference@@PAPBD@Z
c_atmosphere_setting *c_atmosphere_fog_interface::get_atmosphere_setting(s_cluster_reference starting_cluster_reference, const char **atmosphere_name)
{
  c_atmosphere_setting *result = 0;
  if (atmosphere_name != 0)
    *atmosphere_name = 0;
  if (g_rasterizer_game_states->atmosphere_fog_enabled != 0) {
    long bsp_index = starting_cluster_reference.bsp_index;
    if (bsp_index != -1 && render_objects_bsp_is_active(bsp_index)) {
      ::scenario *scenario = (::scenario *)global_scenario;
      if (scenario->global_atmosphere_settings.index != -1) {
        c_sky_atm_parameters *element_tag =
            (c_sky_atm_parameters *)tag_get(0, scenario->global_atmosphere_settings.index);
        if (element_tag != 0) {
          structure_bsp *bsp_tag =
              (structure_bsp *)tag_get(0, ((scenario_structure_bsp_reference *)scenario->structure_bsp_references.address)[bsp_index].structure_bsp.index);
          signed char element_index = ((structure_cluster *)bsp_tag->clusters.address)[starting_cluster_reference.cluster_index].atmosphere_palette_index;
          if (element_index != -1) {
            unsigned short element =
                ((structure_atmosphere_palette_entry *)bsp_tag->atmosphere_palette.address)[element_index].atmosphere_setting_index;
            if (element < element_tag->atmosphere_settings.count)
              result = &((c_atmosphere_setting *)element_tag->atmosphere_settings.address)[element];
          } else if (element_tag->atmosphere_settings.count > 0) {
            result = (c_atmosphere_setting *)element_tag->atmosphere_settings.address;
            if (atmosphere_name != 0)
              *atmosphere_name = "global_default";
          }
        }
      }
    }
  }
  return result;
}

static __forceinline void render_objects_clear_element_weights(c_sky_atm_parameters *element_tag)
{
  for (long i = 0; i < element_tag->atmosphere_settings.count; i++) {
    c_atmosphere_setting *element = (c_atmosphere_setting *)(&((c_atmosphere_setting *)element_tag->atmosphere_settings.address)[i]);
    element->weight = 0.0f;
    element->effect_weight = 0.0f;
  }
}

static __forceinline void render_objects_element_add_weight(float *value, float weight)
{
  *value += weight;
}

static __forceinline bool render_objects_cluster_references_equal(s_cluster_reference a, s_cluster_reference b)
{
  return a.value() == b.value();
}

// @address 0x175000 atmosphere_fog_interface_compute_cluster_weights
extern "C" void atmosphere_fog_interface_compute_cluster_weights(s_cluster_reference starting_cluster_reference, const real_point3d *eye_point)
{
  if (g_rasterizer_game_states->atmosphere_fog_enabled == 0)
    return;
  ::scenario *scenario = (::scenario *)global_scenario;
  if (scenario->global_atmosphere_settings.index == -1)
    return;
  c_sky_atm_parameters *element_tag =
      (c_sky_atm_parameters *)tag_get(0, scenario->global_atmosphere_settings.index);

  if (game_globals->options.game_mode == _game_mode_multiplayer && scenario->atmosphere_palette.count <= 1) {
    render_objects_clear_element_weights(element_tag);
    const char *name;
    c_atmosphere_setting *element = c_atmosphere_fog_interface::get_atmosphere_setting(starting_cluster_reference, &name);
    if (element != 0) {
      element->weight = 1.0f;
      element->effect_weight = 1.0f;
    }
    return;
  }

  float falloff_distance = element_tag->cluster_search_radius;
  float falloff_start = element_tag->falloff_start_distance;
  float falloff_exponent = element_tag->distance_falloff_power;
  float radius = falloff_distance * 3.0f;
  s_cluster_reference cluster_references[100];
  float distances[100];
  long cluster_count = structure_clusters_in_sphere(starting_cluster_reference, eye_point, radius < 20.0f ? 20.0f : radius, 100, cluster_references, 0);
  structure_compute_cluster_distances(starting_cluster_reference, eye_point, cluster_count, cluster_references, distances);

  float total_weight = 0.0f;
  for (long i = 0; i < cluster_count; i++)
    total_weight += render_objects_compute_falloff_weight(distances[i], falloff_start, falloff_exponent, falloff_distance);

  render_objects_clear_element_weights(element_tag);
  for (long i = 0; i < cluster_count; i++) {
    const char *name = 0;
    c_atmosphere_setting *element = c_atmosphere_fog_interface::get_atmosphere_setting(cluster_references[i], &name);
    if (element != 0) {
      float weight = render_objects_compute_falloff_weight(distances[i], falloff_start, falloff_exponent, falloff_distance) / total_weight;
      render_objects_element_add_weight(&element->weight, weight);
      if (element_tag->sky_atm_flags & 1) {
        if (render_objects_cluster_references_equal(cluster_references[i], starting_cluster_reference))
          element->effect_weight = 1.0f;
      } else {
        render_objects_element_add_weight(&element->effect_weight, weight);
      }
    }
  }
}

// @address 0x1809d0 render_objects_set_hiz_stencil_state
extern "C" void render_objects_set_hiz_stencil_state(void *memory)
{
  g_rasterizer_device->m_ControlPacket.HiControl.dword |= 1;
  g_rasterizer_device->m_ControlPacket.HiControl.dword |= 2;
  g_rasterizer_device->m_ControlPacket.HiControl.dword &= ~4;
  g_rasterizer_device->m_ControlPacket.HiControl.dword &= ~8;
  g_rasterizer_device->m_ControlPacket.HiControl.dword |= 0x10;
  g_rasterizer_device->m_ControlPacket.HiControl.dword |= 0x20;
  g_rasterizer_device->m_ControlPacket.HiControl.bytes[2] = 0;
  g_rasterizer_device->m_ControlPacket.HiControl.dword &= 0x1ffff;
  g_rasterizer_device->m_Pending.m_Mask[2] |= 0x100;
  g_rasterizer_device->m_ControlPacket.EdramModeControl = (g_rasterizer_device->m_ControlPacket.EdramModeControl & ~7) | 4;
  g_rasterizer_device->m_Pending.m_Mask[2] |= 8;
  D3DDevice_FlushHiZStencil(g_rasterizer_device, 0);
}

typedef char render_objects_material_size[(sizeof(geometry_material) == 36) ? 1 : -1];

typedef char render_objects_mesh_size[(sizeof(s_mesh) == 0x4c) ? 1 : -1];
typedef char render_objects_mesh_type_offset[(offsetof(s_mesh, vertex_type) == 0x2e) ? 1 : -1];
struct s_part;
// @address 0x174428 ?submit_object_instances@c_object_renderer@@SAXPAUs_object_render_context@@PAUs_visible_object_render_visibility@@J@Z
void c_object_renderer::submit_object_instances(s_object_render_context *render_context, s_visible_object_render_visibility *visibility_object,
    long render_mask_flags)
{
  render_model_definition *definition =
      (render_model_definition *)tag_get(0, visibility_object->info.render_model_index);
  void *address;
  if (definition->instance_mesh_index != -1 && definition->instance_placements.count > 0 &&
      object_get_render_model_instance_bitfield_visible(visibility_object->object_index, &address)) {
    add_context_mesh_part(render_context, &visibility_object->info,
        (unsigned long *)address, definition->instance_mesh_index, -1, -1, -1, render_mask_flags | FLAG(_render_object_mesh_part_instance_bit));
  }
}

// @address 0x174528 ?add_context_mesh_part@c_object_renderer@@SAJPAUs_object_render_context@@PAUs_render_object_info@@PAKJJJJJ@Z
long c_object_renderer::add_context_mesh_part(s_object_render_context *render_context, s_render_object_info *info,
    unsigned long *subpart_bitvector, long mesh_index, long part_index, long region_index, long render_method_index, long render_mask_flags)
{
  s_render_object_globals *globals = g_render_object_globals;
  long result = -1;
#ifdef HALO3_64BIT
  if (globals->total_context_mesh_part_count < static_cast<long>(sizeof(globals->context_mesh_parts) / sizeof(globals->context_mesh_parts[0]))) {
#else
  if (globals->total_context_mesh_part_count < 8192) {
#endif
    result = globals->total_context_mesh_part_count;
    long index = globals->total_context_mesh_part_count++;
    s_context_mesh_part *part = &globals->context_mesh_parts[index];
    part->flags = render_mask_flags;
    part->info = info;
    part->subpart_bitvector = subpart_bitvector;
    part->part_index = part_index;
    part->mesh_index = mesh_index;
    part->region_index = region_index;
    part->render_method_template_index = render_method_index;
    part->shield_impact_parameters = 0;
    render_context->mesh_part_count++;
  }
  return result;
}

// @address 0x8e68aa g_render_static_lighting_active

// 0x468ef0 natural source
void __tls_set_g_render_object_globals_allocator(void *new_address)
{
  g_render_object_globals = (s_render_object_globals *)new_address;
}

static __forceinline long render_objects_add_object_render_context()
{
  s_render_object_globals *globals = g_render_object_globals;
  long context_index = -1;
  globals->currently_adding_to_context = true;
#ifdef HALO3_64BIT
  if (globals->object_render_context_count < static_cast<long>(sizeof(globals->object_render_contexts) / sizeof(globals->object_render_contexts[0]))) {
#else
  if (globals->object_render_context_count < 1024) {
#endif
    s_object_render_context *context = &globals->object_render_contexts[globals->object_render_context_count];
    context->first_context_mesh_part_index = globals->total_context_mesh_part_count;
    context->mesh_part_count = 0;
    context->lighting = 0;
    context->shader_extern_info = 0;
    context_index = globals->object_render_context_count++;
  }
  return context_index;
}

long c_object_renderer::add_object_render_context(void)
{
  return render_objects_add_object_render_context();
}

// @address 0x180a90 ?render_object_contexts@c_object_renderer@@SAXW4e_entry_point@@J@Z
void c_object_renderer::render_object_contexts(e_entry_point entry_point, long mesh_part_mask)
{
  s_render_object_globals *globals = g_render_object_globals;
  long index = globals->object_render_context_starting_index[globals->marker_index];
  if (index < globals->object_render_context_count) {
    do {
      render_object_context(index, entry_point, mesh_part_mask, false);
      index++;
    } while (index < globals->object_render_context_count);
  }
  if (g_render_static_lighting_active == 0)
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
}

static __forceinline s_visible_object_render_visibility *render_objects_visible_list_next(c_simple_list<s_visible_object_render_visibility, 896> *list, long *index)
{
  if (*index < (long)list->m_count - 1) {
    (*index)++;
    return &list->data[*index];
  }
  *index = -1;
  return 0;
}

static __forceinline s_visible_object_render_visibility *render_objects_visible_list_new(c_simple_list<s_visible_object_render_visibility, 896> *list, long *index, long start)
{
  *index = start - 1;
  return render_objects_visible_list_next(list, index);
}

// @address 0x182cc0 ?render_object_widgets@c_object_renderer@@SAXW4e_entry_point@@@Z
void c_object_renderer::render_object_widgets(e_entry_point entry_point)
{
  long index;
  s_visible_object_render_visibility *object = render_objects_visible_list_new(&c_visible_items::m_items.objects, &index,
      c_visible_items::get_objects_starting_index());
  for (; object != 0; object = render_objects_visible_list_next(&c_visible_items::m_items.objects, &index)) {
    if ((object->flags & FLAG(_visibility_object_has_widget_bit)) != 0)
      widgets_render_opaque(object->object_index, entry_point);
  }
}

static __forceinline s_visible_object_hierarchy *render_objects_visible_hierarchy_next(c_simple_list<s_visible_object_hierarchy, 768> *list, long *index)
{
  if (*index < (long)list->m_count - 1) {
    (*index)++;
    return &list->data[*index];
  }
  *index = -1;
  return 0;
}
static __forceinline s_visible_object_hierarchy *render_objects_visible_hierarchy_new(c_simple_list<s_visible_object_hierarchy, 768> *list, long *index, long start)
{
  *index = start - 1;
  return render_objects_visible_hierarchy_next(list, index);
}

// @address 0x173968 ?submit_visibility@c_object_renderer@@SAXJ@Z
void c_object_renderer::submit_visibility(long submit_visibility_flags)
{
  long index;
  c_simple_list<s_visible_object_hierarchy, 768> *hierarchies = &c_visible_items::m_items.root_objects;
  s_visible_object_hierarchy *hierarchy = render_objects_visible_hierarchy_new(hierarchies, &index, c_visible_items::get_root_objects_starting_index());
  for (; hierarchy != 0; hierarchy = render_objects_visible_hierarchy_next(hierarchies, &index)) {
    if ((hierarchy->flags & FLAG(_visible_item_subparts_visible_bit)) != 0) {
      if (hierarchy->visibility_object_index_count != 0) {
        submit_object_hierarchy(hierarchy->first_visibility_object_index, hierarchy->visibility_object_index_count, hierarchy->lod_transparency_word,
            hierarchy->flags & (FLAG(_visible_item_lit_bit) | FLAG(_visible_item_shadow_casting_bit)), submit_visibility_flags);
      }
    }
  }
}

void c_object_renderer::pop_marker(void)
{
  s_render_object_globals *globals = g_render_object_globals;
  globals->marker_index--;
  globals->object_render_context_count = globals->object_render_context_starting_index[globals->marker_index + 1];
  globals->total_context_mesh_part_count = globals->context_mesh_part_starting_index[globals->marker_index + 1];
}

void __tls_set_g_observer_gamestate_globals_allocator(void *new_address)
{
    g_observer_gamestate_globals = new_address;
}

const float k_render_objects_pow_one = 1.0f;

static __forceinline float render_objects_clamp_unit_interval(float t)
{
    if (t > k_render_objects_pow_one)
        return k_render_objects_pow_one;
    if (t > 0.0f)
        return t <= k_render_objects_pow_one ? t : k_render_objects_pow_one;
    return 0.0f;
}

// @address 0x24dd18 render_objects_compute_falloff_weight
extern "C" float render_objects_compute_falloff_weight(float p0, float p1, float p2, float p3)
{
    if (p3 <= p1)
        return k_render_objects_pow_one;
    float span = p3 - p0;
    float t = render_objects_clamp_unit_interval(span / (p3 - p1));
    return (float)pow((double)t, (double)p2);
}

// @address 0x45dc88 ?__tls_set_g_rasterizer_game_states_allocator@@YAXPAX@Z
void __tls_set_g_rasterizer_game_states_allocator(void *new_address)
{
    g_rasterizer_game_states = (s_rasterizer_game_states *)new_address;
}

// @address 0x45e738 ?allocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_rasterizer_game_states_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<>
void *t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_rasterizer_game_states_allocator>::allocate(unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x45e750 ?deallocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_rasterizer_game_states_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<>
void t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_rasterizer_game_states_allocator>::deallocate(void *allocation)
{
    int value = m_member_index;
    g_rasterizer_game_states = 0;
    restricted_region_free_member(k_game_state_shared_region, value);
}

static __forceinline widget_type_definition *widget_definition_get(short widget_type)
{
    return &widget_type_definitions[widget_type];
}
static __forceinline long widget_type_get_flags(short widget_type)
{
    widget_type_definition *definition = widget_definition_get(widget_type);
    return definition->flags;
}
static __forceinline void widgets_render_unattached(long entry_point)
{
    for (long widget_type = 0; widget_type < 4; ++widget_type) {
        widget_type_definition *definition = widget_definition_get((short)widget_type);
        if ((widget_type_get_flags((short)widget_type) & FLAG(_widget_can_be_unnattached_from_object_bit)) != 0 && definition->unattached_visibility_and_render)
            definition->unattached_visibility_and_render(entry_point);
    }
}

// @address 0x47fd90 render_objects_get_lighting_definition
extern "C" void *render_objects_get_lighting_definition(long tag_index, unsigned char flag)
{
    void *result = 0;
    s_object_material_definition *definition = (s_object_material_definition *)tag_get(0, tag_index);
    long model_index = definition->model.index;
    if (model_index != -1) {
        s_model_definition *model = (s_model_definition *)tag_get(0, model_index);
        long child_index;
        if (flag != 0) {
            child_index = model->shield_impact_parameter_override_first_person_index;
        } else {
            child_index = model->shield_impact_parameter_override_index;
        }
        if (child_index != -1) {
            result = tag_get(0, child_index);
        }
    }
    return result;
}

// @address 0x480048 use_special_alpha
extern "C" bool use_special_alpha(long object_index)
{
    long ultimate_parent = -1;
    if (object_index != -1) {
            do {
            ultimate_parent = object_index;
            object_index = object_get(ultimate_parent)->parent_object_index;
        } while (object_index != -1);
    }
    return ultimate_parent == g_object_to_use_special_alpha_on || ultimate_parent == g_physics_object_to_use_special_alpha_on;
}

// @address 0x18ec98 ?render_shadows_generate@c_object_renderer@@SAXW4e_z_buffer_mode@c_rasterizer@@@Z
void c_object_renderer::render_shadows_generate(c_rasterizer::e_z_buffer_mode z_buffer_mode)
{
  c_rasterizer::set_z_buffer_mode(z_buffer_mode);
  D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 2);
  D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 0);
  c_object_renderer::render_object_contexts(_entry_point_shadow_generate, FLAG(_render_object_mesh_part_shadow_casting_bit));
  c_object_renderer::render_object_widgets(_entry_point_shadow_generate);
  c_object_renderer::render_unattached_widgets(_entry_point_shadow_generate);
}

// @address 0x4803f0 ?render_lights@c_object_renderer@@SAXW4e_entry_point@@@Z
void c_object_renderer::render_lights(e_entry_point entry_point)
{
  D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 2);
  D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 15);
  c_object_renderer::render_object_contexts(entry_point, FLAG(_render_object_mesh_part_lit_bit));
  c_object_renderer::render_object_widgets(entry_point);
  c_object_renderer::render_unattached_widgets(entry_point);
}

// @address 0x480458 ?render_unattached_widgets@c_object_renderer@@SAXW4e_entry_point@@@Z
void c_object_renderer::render_unattached_widgets(e_entry_point entry_point)
{
    if (c_view::get_current_stack_level() == 0)
        widgets_render_unattached(entry_point);
}


// @address 0x8e6889 g_use_motion_blur_alpha_blend_mode

// @address 0x1152710 g_command_buffer_cache


// @address 0x1808f8 ?render_albedo@c_object_renderer@@SAXJ@Z
void c_object_renderer::render_albedo(long mesh_part_flags)
{
  c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
  if ((unsigned int)use_command_buffers != 0) {
    if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_opaque) {
      g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_opaque;
      D3DDevice_SetRenderState_AlphaBlendEnable(g_rasterizer_device, 0);
    }
    render_objects_set_hiz_stencil_state(&g_command_buffer_cache);
  }
  D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 2);
  D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 15);
  D3DDevice_SetRenderState_ColorWriteEnable1(g_rasterizer_device, 15);
  g_render_method_submit_cached_state_enabled = g_disable_render_state_cache_optimization == 0;
  c_object_renderer::render_object_contexts(_entry_point_albedo, mesh_part_flags);
  render_method_submit_reset_cached_state();
  c_object_renderer::render_object_widgets(_entry_point_albedo);
  c_object_renderer::render_unattached_widgets(_entry_point_albedo);
}

static __forceinline void render_objects_first_person_matrix_from_point_and_quaternion(
    real_matrix4x3 *matrix, const real_point3d *point, const real_quaternion *quaternion)
{
    matrix3x3_rotation_from_quaternion(&matrix->matrix3x3, quaternion);
    matrix->scale = 1.0f;
    matrix->position = *point;
}

// @address 0x480e00 ?first_person_get_markers_by_string_id@@YAFJJPAUobject_marker@@J@Z
short first_person_get_markers_by_string_id(long user_index, long marker_name, object_marker *markers, long max_marker_count)
{
    long count = 0;
    s_render_object_first_person_globals *globals = &render_object_globals;
    if (user_index != -1 && g_director_globals->director_info[user_index].perspective == _director_perspective_first_person) {
        for (long instance_index = 0; instance_index < globals->first_person_model_count - 1; instance_index++) {
            render_first_person_model *instance = &globals->first_person_models[instance_index];
            if (instance->render_model_index != -1) {
                render_model_definition *definition = (render_model_definition *)tag_get(0, instance->render_model_index);
                for (long group_index = 0; group_index < definition->marker_groups.count; group_index++) {
                    render_model_marker_group *group = &((render_model_marker_group *)definition->marker_groups.address)[group_index];
                    if (group->name == marker_name) {
                        for (long marker_index = 0; marker_index < group->markers.count; marker_index++) {
                            if (count < 16) {
                                render_model_marker *marker = &((render_model_marker *)group->markers.address)[marker_index];
                                render_model_node *node = &((render_model_node *)definition->nodes.address)[marker->node_index];
                                real_matrix4x3 node_matrix;
                                memcpy(&node_matrix, &instance->node_matrices[marker->node_index], sizeof(node_matrix));
                                real_matrix4x3 inverse;
                                matrix4x3_inverse(&node->default_inverse_matrix, &inverse);
                                real_matrix4x3 unused;
                                matrix4x3_multiply(&node_matrix, &inverse, &unused);
                                real_matrix4x3 marker_matrix;
                                render_objects_first_person_matrix_from_point_and_quaternion(&marker_matrix, &marker->translation, &marker->rotation);
                                matrix4x3_multiply(&node_matrix, &marker_matrix, &marker_matrix);
                                markers[count].node_index = marker->node_index;
                                memcpy(&markers[count].matrix, &marker_matrix, sizeof(real_matrix4x3));
                                memcpy(&markers[count].node_matrix, &node_matrix, sizeof(real_matrix4x3));
                                markers[count].radius = 1.0f;
                                count++;
                            }
                        }
                    }
                }
            }
        }
    }
    return (short)count;
}

// @address 0x480ff8 ?reserve_memory@?$t_restricted_allocation_manager@$03$0A@$0A@$1?__tls_set_g_render_object_globals_allocator@@YAXPAX@Z@@QAAPAXPBD0IJ@Z
template<>
void *t_restricted_allocation_manager<k_global_render_data_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_object_globals_allocator>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits)
{
    int member_index = g_restricted_regions[k_global_render_data_region].add_member(name, type, size, 0, __tls_set_g_render_object_globals_allocator, 0, 0);
    unsigned int offset = g_restricted_regions[k_global_render_data_region].get_member_offset(member_index);
    void *address = g_restricted_address[k_global_render_data_region] + offset;
    int owner = g_registered_thread_index;
    m_thread_id = owner;
    m_member_index = member_index;
    g_render_object_globals = (s_render_object_globals *)address;
    return g_restricted_address[k_global_render_data_region] + g_restricted_regions[k_global_render_data_region].get_member_offset(member_index);
}

// @address 0x4810b0 ?deallocate@?$t_restricted_allocation_manager@$03$0A@$0A@$1?__tls_set_g_render_object_globals_allocator@@YAXPAX@Z@@UAAXPAX@Z
template <>
void t_restricted_allocation_manager<k_global_render_data_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_object_globals_allocator>::deallocate(void *memory)
{
    long value = m_member_index;
    g_render_object_globals = 0;
    restricted_region_free_member(k_global_render_data_region, value);
}

// @address 0x481098 ?allocate@?$t_restricted_allocation_manager@$03$0A@$0A@$1?__tls_set_g_render_object_globals_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template <>
void *t_restricted_allocation_manager<k_global_render_data_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_object_globals_allocator>::allocate(unsigned int size, const char *name)
{
    return (void *)reserve_memory(name, "", size, 0);
}

// @address 0x175660 atmosphere_fog_interface_accumulate_atmosphere_settings

extern "C" void atmosphere_fog_interface_accumulate_atmosphere_settings(s_cluster_reference starting_cluster_reference, const c_atmosphere_setting *src_parameters,
                             // match: 0x175660: pointer __restrict qualifier prevents alias reload
                             s_weighted_atmosphere_parameters *__restrict accumulated_parameters, float weight)
{
  if ((src_parameters->m_atmosphere_flags & FLAG(k_enable_atmosphere_fog)) != 0) {
    if (weight > 0.0f)
      accumulated_parameters->atmosphere_enabled = true;
    real_rgb_color color;
    real_vector3d direction;
    atmosphere_fog_interface_get_sun_parameters(starting_cluster_reference, src_parameters, &color, &direction);
    accumulated_parameters->sun_intensity.red = color.red * weight + accumulated_parameters->sun_intensity.red;
    accumulated_parameters->sun_intensity.green = color.green * weight + accumulated_parameters->sun_intensity.green;
    accumulated_parameters->sun_intensity.blue = color.blue * weight + accumulated_parameters->sun_intensity.blue;
    accumulated_parameters->sun_direction.i = direction.i * weight + accumulated_parameters->sun_direction.i;
    accumulated_parameters->sun_direction.j = direction.j * weight + accumulated_parameters->sun_direction.j;
    accumulated_parameters->sun_direction.k = direction.k * weight + accumulated_parameters->sun_direction.k;
    accumulated_parameters->distance_bias = src_parameters->distance_bias * weight + accumulated_parameters->distance_bias;
    accumulated_parameters->max_fog_thickness = src_parameters->max_fog_thickness * weight + accumulated_parameters->max_fog_thickness;
    accumulated_parameters->beta_m.red = src_parameters->beta_m.i * weight + accumulated_parameters->beta_m.red;
    accumulated_parameters->beta_m.green = src_parameters->beta_m.j * weight + accumulated_parameters->beta_m.green;
    accumulated_parameters->beta_m.blue = src_parameters->beta_m.k * weight + accumulated_parameters->beta_m.blue;
    accumulated_parameters->beta_p.red = src_parameters->beta_p.i * weight + accumulated_parameters->beta_p.red;
    accumulated_parameters->beta_p.green = src_parameters->beta_p.j * weight + accumulated_parameters->beta_p.green;
    accumulated_parameters->beta_p.blue = src_parameters->beta_p.k * weight + accumulated_parameters->beta_p.blue;
    accumulated_parameters->beta_m_angular.red = src_parameters->beta_m_angular_prefix.i * weight + accumulated_parameters->beta_m_angular.red;
    accumulated_parameters->beta_m_angular.green = src_parameters->beta_m_angular_prefix.j * weight + accumulated_parameters->beta_m_angular.green;
    accumulated_parameters->beta_m_angular.blue = src_parameters->beta_m_angular_prefix.k * weight + accumulated_parameters->beta_m_angular.blue;
    accumulated_parameters->beta_p_angular.red = src_parameters->beta_p_angular_prefix.i * weight + accumulated_parameters->beta_p_angular.red;
    accumulated_parameters->beta_p_angular.green = src_parameters->beta_p_angular_prefix.j * weight + accumulated_parameters->beta_p_angular.green;
    accumulated_parameters->beta_p_angular.blue = src_parameters->beta_p_angular_prefix.k * weight + accumulated_parameters->beta_p_angular.blue;
    accumulated_parameters->heyey_greenstein = src_parameters->hg * weight + accumulated_parameters->heyey_greenstein;
    accumulated_parameters->reference_datum_plane = src_parameters->reference_datum_plane * weight + accumulated_parameters->reference_datum_plane;
    accumulated_parameters->mie_height = src_parameters->mie_height_scale * weight + accumulated_parameters->mie_height;
    accumulated_parameters->rayleigh_height = src_parameters->rayleigh_height_scale * weight + accumulated_parameters->rayleigh_height;
    if ((src_parameters->m_atmosphere_flags & FLAG(k_atmosphere_enable_patchy_fog)) != 0) {
      accumulated_parameters->patchy_fog_density = src_parameters->patchy_fog_density * weight + accumulated_parameters->patchy_fog_density;
      accumulated_parameters->full_intensity_height = src_parameters->full_intensity_height * weight + accumulated_parameters->full_intensity_height;
      accumulated_parameters->half_intensity_height = src_parameters->half_intensity_height * weight + accumulated_parameters->half_intensity_height;
      accumulated_parameters->wind_direction.i = src_parameters->wind_direction.i * weight + accumulated_parameters->wind_direction.i;
      accumulated_parameters->wind_direction.j = src_parameters->wind_direction.j * weight + accumulated_parameters->wind_direction.j;
      accumulated_parameters->wind_direction.k = src_parameters->wind_direction.k * weight + accumulated_parameters->wind_direction.k;
    }
  }
}

typedef char render_objects_lighting_probe_offset[(offsetof(render_lighting, lightprobe_sample.light_probe_r) == 0x18) ? 1 : -1];
typedef char render_objects_lighting_direction_offset[(offsetof(render_lighting, lightprobe_sample.m_dominant_light_dir) == 0x1e0) ? 1 : -1];
typedef char render_objects_lighting_scale_offset[(offsetof(render_lighting, lightprobe_sample.chocalate_mountain_scale) == 0x200) ? 1 : -1];
typedef char render_objects_lighting_index_offset[(offsetof(render_lighting, cinematic_sh_light_index) == 0x214) ? 1 : -1];

// @address 0x8e6898 c_lighting_interface::m_render_debug_lightprobes


static __forceinline float render_objects_lighting_luminance_sum(const float *red, const float *green, const float *blue)
{
    float sum = 0.0f;
    unsigned long remaining = 4;
    long i = 0;
    do {
        sum = (float)fabs(green[i]) * 0.715158f + (float)fabs(red[i]) * 0.212656f + (float)fabs(blue[i]) * 0.0721856f + sum;
        ++i;
    } while (--remaining != 0);
    return sum;
}


// @address 0x847928 g_cinematic_clip_plane_parameters
extern "C" {
D3DXPLANE g_cinematic_clip_plane_parameters[32];
}

static __forceinline void render_objects_clip_plane_from_entry(const s_cinematic_clip_global *entry, real_plane3d *plane)
{
    float y = entry->plane_center.j;
    float x = entry->plane_center.i;
    float z = entry->plane_center.k;
    const real_vector3d *normal = &entry->plane_direction;
    plane->normal = *normal;
    plane->distance = z * plane->normal.k + (x * plane->normal.i + y * plane->normal.j);
}

// @address 0x17bde8 render_objects_update_clip_planes
extern "C" void render_objects_update_clip_planes(void *view)
{
    const s_cinematic_clip_global *entries = cinematic_new_globals->clip;
    long count = cinematic_new_globals->clip_count;
    D3DXMATRIX projection;
    memcpy(&projection, &c_player_view::get_global_player_view()->get_rasterizer_projection()->projection_matrix, sizeof(projection));
    D3DXMatrixTranspose(&projection, &projection);
    D3DXMatrixInverse(&projection, 0, &projection);
    long time = game_time_globals->time;
    if (count > 0)
    {
        for (long index = 0; index < count; ++index)
        {
            const s_cinematic_clip_global *entry = &entries[index];
            real_plane3d plane;
            D3DXPLANE zero_plane;
            union
            {
                real_plane3d engine;
                D3DXPLANE d3d;
            } transformed_plane;
            D3DXPLANE projected_plane;
            if (time >= entry->game_start && time < entry->game_end)
            {
                render_objects_clip_plane_from_entry(entry, &plane);
                matrix4x3_transform_plane(&c_player_view::get_global_player_view()->get_rasterizer_projection()->world_to_view,
                    &plane, new (&transformed_plane.engine) real_plane3d);
                const real_plane3d view_plane = transformed_plane.engine;
                transformed_plane.d3d.a = view_plane.normal.i;
                transformed_plane.d3d.b = view_plane.normal.j;
                transformed_plane.d3d.c = view_plane.normal.k;
                transformed_plane.d3d.d = -view_plane.distance;
                D3DXPlaneTransform(&projected_plane, &transformed_plane.d3d, &projection);
                g_cinematic_clip_plane_parameters[index] = projected_plane;
            }
            else
            {
                zero_plane.d = 0.0f;
                zero_plane.a = 0.0f;
                zero_plane.b = 0.0f;
                zero_plane.c = 0.0f;
                g_cinematic_clip_plane_parameters[index] = zero_plane;
            }
        }
    }
    D3DDevice_SetRenderState_ClipPlaneEnable(g_rasterizer_device, 0);
}


// @address 0x83f768 g_last_skinning_matrix_count

static __forceinline s_model_skinning *render_objects_get_skinning(long designator);
static __forceinline const s_model_skinning_matrix *render_objects_skinning_region_matrices(
    const s_model_skinning *skinning, long region_index, long *matrix_count)
{
  *matrix_count = skinning->regions[region_index].matrix_count;
  return &skinning->matrices[(short)skinning->regions[region_index].first_matrix_index];
}
static __forceinline const s_model_skinning_matrix *render_objects_skinning_rigid_matrix(const s_model_skinning *skinning, long region_index)
{
  return &skinning->matrices[(short)skinning->regions[region_index].first_matrix_index];
}

// @address 0x480b80 ?setup_shared_state_for_mesh_part@c_object_renderer@@SAXPAUs_context_mesh_part@@_N@Z
void c_object_renderer::setup_shared_state_for_mesh_part(s_context_mesh_part *mesh_part, bool possible_redundant_skinning_mesh_constant_update)
{
  render_model_definition *model = (render_model_definition *)tag_get(0, 
      mesh_part->info->render_model_index);
  s_render_geometry *geometry = &model->render_geometry;
  s_mesh *mesh = &((s_mesh *)geometry->meshes.address)[mesh_part->mesh_index];
  render_mesh_submit_compression((const s_compression_info *)geometry->compression_infos.address);
  long matrix_count = 1;
  s_model_skinning *skinning = render_objects_get_skinning(mesh_part->info->skinning_memory_designator);
  const s_model_skinning_matrix *matrices;
  if (mesh->vertex_type == _vertex_type_skinned) {
    matrices = render_objects_skinning_region_matrices(skinning, mesh_part->region_index, &matrix_count);
  } else {
    matrices = render_objects_skinning_rigid_matrix(skinning, mesh_part->region_index);
  }
#if !defined(_XBOX) || defined(__clang__)
  // The PC renderer reuses transient matrix storage and records independent
  // command streams. Pointer equality cannot prove c16 still holds this pose.
  (void)possible_redundant_skinning_mesh_constant_update;
#else
  if (!possible_redundant_skinning_mesh_constant_update || g_last_skinning_matrix_address != matrices ||
      g_last_skinning_matrix_count != matrix_count)
#endif
    render_mesh_submit_skinning(matrices, matrix_count);
  render_method_submit_data(31 - _CountLeadingZeros(-((long)g_active_structure_bsp_mask) & ((long)g_active_structure_bsp_mask)),
      mesh_part->info->render_info);
}

// @address 0x480cb8 ?render_object_context_mesh_part@c_object_renderer@@SAXPAUs_context_mesh_part@@W4e_entry_point@@J_N@Z
void c_object_renderer::render_object_context_mesh_part(s_context_mesh_part *mesh_part, e_entry_point entry_point, long mesh_part_mask,
    bool possible_redundant_skinning_mesh_constant_update)
{
  render_model_definition *render_model =
      (render_model_definition *)tag_get(0, mesh_part->info->render_model_index);
  s_render_geometry *render_geometry = &render_model->render_geometry;
  s_mesh *mesh = &((s_mesh *)render_geometry->meshes.address)[mesh_part->mesh_index];
  setup_shared_state_for_mesh_part(mesh_part, possible_redundant_skinning_mesh_constant_update);
  if (mesh_part->info->clip_plane_masks != 0) {
    D3DXPLANE *plane = g_cinematic_clip_plane_parameters;
    long plane_index = 0;
    unsigned long enabled_planes = 0;
    long bit = 0;
    do {
      if ((((1 << bit) & mesh_part->info->clip_plane_masks) != 0) && (plane_index < 6)) {
        D3DDevice_SetClipPlane(g_rasterizer_device, plane_index, &plane->a);
        enabled_planes |= 1 << plane_index;
        plane_index++;
      }
      bit++;
      plane++;
    } while (bit < 32);
    D3DDevice_SetRenderState_ClipPlaneEnable(g_rasterizer_device, enabled_planes);
  }
  if (render_model->materials.count > 0) {
    unsigned __int64 high = ((unsigned __int64)(short)mesh_part->part_index << 16) + (unsigned __int64)(short)mesh_part->mesh_index;
    // The cache key adds the sign-extended 32-bit geometry address.
    const int geometry_address = static_cast<int>(address_from_pointer(render_geometry));
    unsigned __int64 packed = (high << 32) + (unsigned __int64)geometry_address;
    render_method_submit_draw_mesh_part(packed, render_geometry, mesh,
      &((s_part *)mesh->parts.address)[mesh_part->part_index], entry_point, 0, (void *)render_model->materials.address);
  }
  D3DDevice_SetRenderState_ClipPlaneEnable(g_rasterizer_device, 0);
  c_render_method_data::m_valid = false;
  render_method_submit_valid();
}

// @address 0x180d10 lighting_interface_setup_object_lighting_for_entry_point
extern "C" long lighting_interface_setup_object_lighting_for_entry_point(const render_lighting *lighting, long result, long type)
{
    if (type <= _entry_point_static_lighting_prt_quadratic || type == _entry_point_lightmap_debug_mode)
    {
        s_cinematic_light_globals *globals = g_cinematic_light_globals;
        const render_lighting *entry = lighting;
        if (lighting)
        {
            long index = lighting->cinematic_sh_light_index;
            if (index >= 0 && index < globals->sh_light_count)
                entry = &globals->sh_lights[index].final_render_lighting;
            if (entry)
            {
                float scale = 1.0f;
                if (lighting->lightprobe_sample.chocalate_mountain_scale > 0.0f && c_lighting_interface::m_render_debug_lightprobes == 0)
                {
                    const float *red = entry->lightprobe_sample.light_probe_r;
                    const float *green = entry->lightprobe_sample.light_probe_g;
                    const float *blue = entry->lightprobe_sample.light_probe_b;
                    float sum = render_objects_lighting_luminance_sum(red, green, blue);
                    if (sum <= 0.001f)
                        sum = 0.001f;
                    float requested = lighting->lightprobe_sample.chocalate_mountain_scale / sum;
                    if (requested > scale)
                        scale = requested;
                }
                c_lighting_interface::calculate_and_set_ravi_constants(entry->lightprobe_sample.light_probe_r, entry->lightprobe_sample.light_probe_g,
                    entry->lightprobe_sample.light_probe_b, scale);
                c_lighting_interface::set_object_dominant_light_direction_and_intensity(
                    &entry->lightprobe_sample.m_dominant_light_dir, &entry->lightprobe_sample.dominant_light_intensity);
                result = 1;
            }
        }
    }
    return result;
}

// @address 0x190610 ?render_transparent_object_mesh_part@c_object_renderer@@SAXPBXJ@Z
void c_object_renderer::render_transparent_object_mesh_part(const void *user_data, long user_context)
{
  const s_object_render_context *context = (const s_object_render_context *)user_data;
  s_render_object_globals *globals = g_render_object_globals;
  lighting_interface_setup_object_lighting_for_entry_point(context->lighting, 0, _entry_point_static_lighting_sh);
  rasterizer_set_shadow_stencil_ref(context->lod_transparency.model_alpha, 0, 1, 0);
  render_object_context_mesh_part(&globals->context_mesh_parts[user_context], _entry_point_static_lighting_prt_quadratic, FLAG(_render_object_mesh_part_transparent_bit), false);
  if (g_render_static_lighting_active == 0)
    c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
}

// @address 0x180b20 ?render_object_context@c_object_renderer@@SAXJW4e_entry_point@@J_N@Z
void c_object_renderer::render_object_context(long object_context_index, e_entry_point entry_point, long mesh_part_mask,
    bool reset_blend_modes_per_mesh_part_for_active_camo)
{
  s_render_object_globals *globals = g_render_object_globals;
  s_object_render_context *context = &globals->object_render_contexts[object_context_index];

  if (entry_point >= _entry_point_static_lighting_sh)
    lighting_interface_setup_object_lighting_for_entry_point(context->lighting, 0, entry_point);

  if (g_use_motion_blur_alpha_blend_mode != 0) {
    if ((context->use_special_alpha_constant & 1) != 0) {
      if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_motion_blur_inhibit) {
        blend_state_value blend_state = { 0xe0001 };
        g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_motion_blur_inhibit;
        D3DDevice_SetRenderState_BlendFactor(g_rasterizer_device, -1);
        rasterizer_set_packed_blend_state(g_rasterizer_device, 0, blend_state);
      }
    }
  }

  int stencil_index = context->lod_transparency.model_alpha;
  bool entry_flag = (((unsigned int)mesh_part_mask >> _render_object_mesh_part_cancel_shadows_for_first_person_albedo) & 1) != 0;
  unsigned long first = context->first_context_mesh_part_index;
  int current_stencil = 0;
  rasterizer_set_shadow_stencil_ref(stencil_index, 0, 1, entry_flag);

  bool first_part = true;
  unsigned long index = first;
  if (first < first + context->mesh_part_count) {
    unsigned char apply_blend = reset_blend_modes_per_mesh_part_for_active_camo;
    s_context_mesh_part *part = &globals->context_mesh_parts[first];
    do {
      if (apply_blend != 0 && g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_opaque) {
        g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_opaque;
        rasterizer_set_alpha_blend_mode(g_rasterizer_device, c_rasterizer::_alpha_blend_opaque);
      }
      int part_stencil = ((unsigned long)part->flags >> _render_object_mesh_part_generates_heat_bit) & 1;
      if (part_stencil != current_stencil) {
        current_stencil = part_stencil;
        rasterizer_set_shadow_stencil_ref(stencil_index, part_stencil, 1, entry_flag);
      }
      if ((part->flags & mesh_part_mask) != 0) {
        if ((part->flags & FLAG(_render_object_mesh_part_instance_bit)) != 0) {
          render_object_context_instances(part, entry_point, part->subpart_bitvector, context->lod_transparency_word, mesh_part_mask);
        } else {
          render_object_context_mesh_part(part, entry_point, mesh_part_mask, !first_part);
          first_part = false;
        }
      }
      index++;
      part++;
    } while (index < first + context->mesh_part_count);
  }

  if (g_use_motion_blur_alpha_blend_mode != 0 && (context->use_special_alpha_constant & 1) != 0 && g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_motion_blur_static) {
    g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_motion_blur_static;
    rasterizer_set_alpha_blend_mode(g_rasterizer_device, c_rasterizer::_alpha_blend_motion_blur_static);
  }
}

static __forceinline s_model_skinning *render_objects_get_skinning(long designator)
{
    s_model_skinning *skinning = 0;
    if (designator != -1 && (designator & (long)0x80000000) == 0)
        skinning = (s_model_skinning *)&rasterizer_memory_get_globals()->buffer[designator & 0x0fffffff];
    return skinning;
}
// match: noalias declaration preserves caller live registers
// match: noalias declaration preserves caller live registers

// @address 0x174268 ?add_transparent_mesh_part@c_object_renderer@@SA_NPBUs_render_geometry@@PBUs_mesh@@PBUs_part@@JJPBUs_object_render_context@@JPATreal_point3d@@_NEP6AXPBXJ@Z@Z
bool c_object_renderer::add_transparent_mesh_part(
    const s_render_geometry *render_geometry, const s_mesh *mesh, const s_part *part,
    long region_index, long skinning_memory_designator, const s_object_render_context *render_context, long mesh_part_index,
    real_point3d *origin, bool is_sky, unsigned char sort_layer, void (*render_callback)(const void *, long))
{
    if ((mesh->vertex_type) != _vertex_type_skinned && (mesh->vertex_type) != _vertex_type_rigid)
        return false;
    s_model_skinning *data = 0;
    if (skinning_memory_designator != -1 && (skinning_memory_designator & (int)0x80000000) == 0)
        data = (s_model_skinning *)&rasterizer_memory_get_globals()->buffer[skinning_memory_designator & 0xFFFFFFF];
    const s_model_skinning_matrix *skinning_matrix;
    long matrix_count;
    if ((mesh->vertex_type) == _vertex_type_skinned)
        skinning_matrix = render_objects_skinning_region_matrices(data, region_index, &matrix_count);
    else
        skinning_matrix = render_objects_skinning_rigid_matrix(data, region_index);
    const float *m = &skinning_matrix->rows[0][0];
    float length = sqrtf((m[4] * m[4] + m[0] * m[0]) + m[8] * m[8]);
    float divisor = length > 0.0001f ? length : 0.0001f;
    float normal = 1.0f / divisor;
    real_point3d transformed;
    real_matrix4x3 matrix;
    matrix.scale = length;
    matrix.matrix3x3.forward.i = m[0] * normal;
    matrix.matrix3x3.forward.j = m[4] * normal;
    matrix.matrix3x3.forward.k = m[8] * normal;
    matrix.matrix3x3.left.i = m[1] * normal;
    matrix.matrix3x3.left.j = m[5] * normal;
    matrix.matrix3x3.left.k = m[9] * normal;
    matrix.matrix3x3.up.i = m[2] * normal;
    matrix.position.x = m[3];
    matrix.matrix3x3.up.j = m[6] * normal;
    matrix.position.y = m[7];
    matrix.matrix3x3.up.k = m[10] * normal;
    matrix.position.z = m[11];
    matrix4x3_transform_point(&matrix, origin, &transformed);
    float sort_value = (float)region_index * 0.1f;
    if (is_sky)
        sort_value = sort_value + 100000.0f;
    return c_transparency_renderer::add_element(&transformed, 0, sort_value, (e_transparent_sort_layer)sort_layer, render_callback, render_context, mesh_part_index, 0.0f);
}

struct D3DSurface;
static __forceinline real_point3d *render_objects_fog_point_from_line3d(
    const real_point3d *point, const real_vector3d *direction, float distance, real_point3d *result)
{
    real_vector3d scaled;
    scaled.i = direction->i * distance;
    scaled.j = direction->j * distance;
    scaled.k = direction->k * distance;
    result->x = point->x + scaled.i;
    result->y = point->y + scaled.j;
    result->z = point->z + scaled.k;
    return result;
}
// @address 0x18f9e8 player_view_queue_patchy_fog
extern "C" void player_view_queue_patchy_fog(c_player_view *view)
{
    const c_sky_atm_parameters *parameters = 0;
    render_camera *camera = &view->m_render_camera;
    if (g_rasterizer_game_states->atmosphere_fog_enabled)
    {
        long index = global_scenario->global_atmosphere_settings.index;
        if (index != -1)
            parameters = (const c_sky_atm_parameters *)tag_get(0, index);
    }
    if (camera && parameters)
    {
        real_point3d point;
        real_plane3d plane;
        float distance = parameters->transparent_sort_distance;
        long sort_layer = parameters->transparent_sort_layer;
        render_objects_fog_point_from_line3d(&camera->position, &camera->forward, distance, &point);
        scale_vector3d(&camera->forward, -1.0f, &plane.normal);
        plane.distance = point.x * plane.normal.i + (point.y * plane.normal.j + point.z * plane.normal.k);
        if (sort_layer == _transparent_sort_layer_invalid)
            sort_layer = _transparent_sort_layer_normal;
        c_transparency_renderer::add_element(&point, &plane, 0.0f, (e_transparent_sort_layer)sort_layer,
            c_player_view::get_patchy_fog_callback(), view, 0, distance);
    }
}

static __forceinline s_object_marker_globals *render_objects_get_subpart_state()
{
    return &g_object_marker_globals[render_objects_thread_index() - 1];
}

// @address 0x186188 ?expand_sky_object@c_visibility_collection@@SAXJ@Z
void c_visibility_collection::expand_sky_object(long player_window_index)
{
    if (c_visible_items::m_items.skies.m_count != 0)
    {
        s_lod_transparency levels = {255, 255, 255, 255};
        s_object_marker_globals *state = render_objects_get_subpart_state();
        state->object_marker_initialized = true;
        ++state->marker_magic_number;
        c_visibility_collection::add_root_object(c_visible_items::m_items.skies.data[0], global_origin3d, 999999.0f, player_window_index,
            true, true, true, -1, levels, false, false, -1);
        c_visibility_collection::render_objects_generate_visible_subparts();
        render_objects_get_subpart_state()->object_marker_initialized = false;
    }
}


// @address 0x886ea4 g_active_camo_texture_bounds
real_rectangle2d g_active_camo_texture_bounds;
// @address 0x886eb4 g_active_camo_resolve_bounds
rectangle2d g_active_camo_resolve_bounds;
// @address 0x8e689f g_active_camo_capture_pending
bool g_active_camo_capture_pending;

// @address 0x8e68a4 g_active_camo_resolve_pending
bool g_active_camo_resolve_pending;

// @address 0x74cb03 use_command_buffers
bool use_command_buffers = true;


// @address 0x18fb10 render_objects_render_transparent_pass
extern "C" void render_objects_render_transparent_pass(c_player_view *view)
{
  render_method_submit_single_extern(_render_method_extern_texture_global_target_z);
  render_method_submit_single_extern(_render_method_extern_scene_ldr_texture);
  c_lights_view *light_block = &view->m_lights_view;
  c_lights_view::submit_light_draw_list_to_shader(light_block->simple_light_data, light_block->m_simple_light_count);
  bool use_second_target = c_screen_postprocess::x_editable_settings.m_postprocess || screenshot_globals_get_header()->in_progress;
  rasterizer_setup_targets_static_lighting_alpha_blend(use_second_target, true);
  if (g_active_camo_capture_pending) {
    g_active_camo_resolve_bounds = view->get_rasterizer_camera()->window_pixel_bounds;
    g_active_camo_resolve_pending = true;
    g_active_camo_capture_pending = false;
    g_active_camo_texture_bounds.x0 = 0.0f;
    g_active_camo_texture_bounds.x1 = 0.0f;
    g_active_camo_texture_bounds.y0 = 1.0f;
    g_active_camo_texture_bounds.y1 = 1.0f;
  }
  g_using_albedo_sampler = false;
  int pixel_constant = 1;
  D3DDevice_SetPixelShaderConstantB(g_rasterizer_device, 0, &pixel_constant, 1);
  long user_index = view->player_window_index;
  unsigned short saved_count = (unsigned short)c_transparency_renderer::m_total_transparent_count;
  long transparency_depth = ++c_transparency_renderer::m_current_marker_index;
  {
    s_render_object_globals *globals = g_render_object_globals;
    globals->marker_index++;
    globals->object_render_context_starting_index[globals->marker_index] = globals->object_render_context_count;
    globals->context_mesh_part_starting_index[globals->marker_index] = globals->total_context_mesh_part_count;
  }
  c_transparency_renderer::m_markers[transparency_depth].starting_transparent_index = saved_count;
  c_transparency_renderer::transparent_sorted_order.set_count(saved_count);
  c_visible_items::push_marker();
  c_visibility_collection::expand_sky_object(user_index);
  c_object_renderer::submit_visibility(true);
  render_player_view_sort_transparents();
  c_transparency_renderer::render(true);
  c_visible_items::pop_marker();
  c_transparency_renderer::pop_marker();
  {
    s_render_object_globals *globals = g_render_object_globals;
    globals->marker_index--;
    globals->object_render_context_count = globals->object_render_context_starting_index[globals->marker_index + 1];
    globals->total_context_mesh_part_count = globals->context_mesh_part_starting_index[globals->marker_index + 1];
  }
  s_rasterizer_implicit_geometry_globals *submit_list = (s_rasterizer_implicit_geometry_globals *)g_rasterizer_implicit_geometry_globals;
  for (long index = 0; index < submit_list->implicit_object_count; index++) {
    s_rasterizer_implicit_object *entry = &submit_list->implicit_objects[index];
    c_transparency_renderer::add_element(&entry->transform.position, 0, 0.0f, _transparent_sort_layer_normal,
        rasterizer_implicit_object_render_callback, entry, -1, 0.0f);
  }
  effects_render_pass(view->user_index, _effect_pass_transparent);
  render_player_view_sort_transparents();
  c_transparency_renderer::render(true);
  g_active_camo_resolve_pending = false;
  bool using_albedo_sampler = c_rasterizer::surface_valid(c_rasterizer::_surface_albedo);
  g_using_albedo_sampler = using_albedo_sampler;
  int sampler_value = (using_albedo_sampler == 0);
  D3DDevice_SetPixelShaderConstantB(g_rasterizer_device, 0, &sampler_value, 1);
}


// @address 0x757504 g_screenspace_scale_x
// @address 0x757508 g_screenspace_scale_y


static __forceinline void render_objects_set_pending_mask(D3DTAGCOLLECTION *pending, unsigned long index, unsigned long long mask)
{
    pending->m_Mask[index] |= mask;
}

__forceinline void D3DDevice::SetPixelShaderConstantF(unsigned int start_register, const float *constant_data, unsigned long count)
{
    if (__IsIntConst((int)count) && count == 1)
    {
        real_vector4d *constants = m_Constants.PixelShaderF;
        constants[start_register].x = constant_data[0];
        constants[start_register].y = constant_data[1];
        constants[start_register].z = constant_data[2];
        constants[start_register].w = constant_data[3];
        render_objects_set_pending_mask(&m_Pending, 1, 1ui64 << (63 - start_register / 4));
    }
    else
        D3DDevice_SetPixelShaderConstantFN(this, start_register, constant_data, count,
            (~0ui64 >> (start_register / 4)) & (~0ui64 << (63 - (start_register + count - 1) / 4)));
}

// @address 0x480998
void c_object_renderer::render_active_camo_object_context(const void *user_data, long active_camo_value)
{
    const long context_index = static_cast<long>(reinterpret_cast<intptr_t>(user_data));
    if (g_active_camo_resolve_pending)
    {
        const bool saved_hdr_alpha_blend = c_rasterizer::g_HDR_alpha_blend;
        c_rasterizer::g_HDR_alpha_blend = false;
        c_rasterizer::resolve_surface(c_rasterizer::_surface_accum_LDR, 0, &g_active_camo_resolve_bounds, g_active_camo_resolve_bounds.x0,
            g_active_camo_resolve_bounds.y0);
        c_rasterizer::g_HDR_alpha_blend = saved_hdr_alpha_blend;
        g_active_camo_resolve_pending = false;
    }
    s_render_object_globals *globals = g_render_object_globals;
    const s_object_render_context *object_context = &globals->object_render_contexts[context_index];
    g_rasterizer_device->SetPixelShaderConstantF(233, (const float *)&g_active_camo_texture_bounds, 1);
    lighting_interface_setup_object_lighting_for_entry_point(object_context->lighting, 0, _entry_point_static_lighting_sh);
    D3DDevice_SetRenderState_ColorWriteEnable(g_rasterizer_device, 15);
    D3DDevice_SetRenderState_ColorWriteEnable1(g_rasterizer_device, 15);
    if (active_camo_value < 255)
    {
        c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
        render_object_context(context_index, _entry_point_static_lighting_prt_quadratic, FLAG(_render_object_mesh_part_transparent_bit), true);
        c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_read);
    }
    else
        c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_write);
    real_vector4d constants;
    constants.x = (float)active_camo_value / 255.0f;
    constants.y = g_screenspace_scale_x;
    constants.z = g_screenspace_scale_y;
    constants.w = 0.0f;
    g_rasterizer_device->SetPixelShaderConstantF(232, (const float *)&constants, 1);
    if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_alpha_blend)
    {
        D3DDevice *device = g_rasterizer_device;
        g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_alpha_blend;
        D3DDevice_SetRenderState_AlphaBlendEnable(device, 1);
        D3DDevice_SetRenderState_BlendOp(device, 0);
        D3DDevice_SetRenderState_SrcBlend(device, 6);
        D3DDevice_SetRenderState_DestBlend(device, 7);
    }
    render_object_context(context_index, _entry_point_active_camo, FLAG(_render_object_mesh_part_transparent_bit), false);
    c_rasterizer::set_z_buffer_mode(c_rasterizer::_z_buffer_mode_read);
}

// 0x165998 support (kept after all accepted bodies so sibling numbering never shifts)

static __forceinline void *render_objects_object_header_block_get_with_count(
    long object_index, const object_header_block_reference *reference, unsigned int element_size, long *count)
{
    object_datum *object = object_get(object_index);
    *count = reference->size / element_size;
    return (char *)object + reference->offset;
}

static __forceinline long render_objects_object_definition_index(const object_datum *object)
{
    return object->definition_index;
}

static __forceinline const real_rgb_color *render_objects_attachment_white()
{
    return (const real_rgb_color *)&objects_get_default_argb_white()->red;
}

static __forceinline void render_objects_widgets_object_submit_transparents(long object_index)
{
    object_datum *object = object_get(object_index);
    long widget_index = object->first_widget_index;
    while (widget_index != -1)
    {
        widget_datum *widget = &((widget_datum *)g_widget_data->data)[(unsigned short)widget_index];
        widget_submit_transparent(widget_index);
        widget_index = widget->next_widget_index;
    }
}

// @address 0x175a08 ?submit_object_attachments@c_object_renderer@@SAXJJ@Z
void c_object_renderer::submit_object_attachments(long user_index, long object_index)
{
    object_datum *object = object_get(object_index);
    _object_definition *definition = (_object_definition *)tag_get(0, object->definition_index);
    long attachment_count = object->attachments.size / sizeof(object_attachment);
    object_attachment *datum_attachments = (object_attachment *)((char *)object + object->attachments.offset);
    object_marker markers[16];
    real_rgb_color color;
    float function_value;
    bool deterministic1;
    bool deterministic2;
    for (long attachment_index = 0; attachment_index < attachment_count && attachment_index < definition->attachments.count; attachment_index++)
    {
        object_attachment_definition *attachment = &((object_attachment_definition *)definition->attachments.address)[attachment_index];
        object_attachment *datum_attachment = &datum_attachments[attachment_index];
        if (datum_attachment->attachment_type != -1 && datum_attachment->attachment_type == _object_attachment_type_render_simple)
        {
            bool first_person = render_object_is_first_person(user_index, object_index);
            float intensity = 1.0f;
            color = *render_objects_attachment_white();
            long marker_count = 0;
            if (!first_person)
            {
                if (attachment->marker_name == _string_id_empty_string || attachment->marker_name == _string_id_global__root)
                {
                    marker_count = 1;
                    memcpy(&markers[0].matrix, object_get_node_matrix(object_index, 0), sizeof(real_matrix4x3));
                }
                else
                {
                    marker_count = object_get_markers_by_string_id(object_index, attachment->marker_name, markers, 16);
                }
            }
            else if (object->parent_object_index == -1)
            {
                marker_count = first_person_get_markers_by_string_id(user_index, attachment->marker_name, markers, 16);
            }
            if (attachment->primary_scale_function_reference != 0 && attachment->primary_scale_function_reference != -1)
            {
                bool valid = object_get_function_value(
                    object_index, attachment->primary_scale_function_reference, render_objects_object_definition_index(object), &function_value, &deterministic1);
                intensity *= valid ? function_value : 0.0f;
            }
            if (attachment->secondary_scale_function_reference != 0 && attachment->secondary_scale_function_reference != -1)
            {
                bool valid = object_get_function_value(
                    object_index, attachment->secondary_scale_function_reference, render_objects_object_definition_index(object), &function_value, &deterministic2);
                intensity *= valid ? function_value : 0.0f;
            }
            if (attachment->change_color_reference != 0)
                object_get_change_color(object_index, attachment->change_color_reference, &color);
            if (intensity > 0.0f && attachment->type.group_tag == 'lens')
            {
                for (long marker_index = 0; marker_index < marker_count; marker_index++)
                {
                    lens_flares_create_internal(attachment->type.index, _lens_flare_attachment_type_object, object_index,
                        (unsigned short)(marker_index + attachment_index * 16),
                        &markers[marker_index].matrix.position, &markers[marker_index].matrix.matrix3x3.forward, &color, 0.0f,
                            intensity, markers[marker_index].matrix.scale, first_person, user_index);
                }
            }
        }
    }
    render_objects_widgets_object_submit_transparents(object_index);
}

// @address 0x8e6918 c_render_flags::g_this_window
unsigned long c_render_flags::g_this_window;

static __forceinline unsigned long render_objects_get_uses_tron_effect(long index)
{
    if (index != -1)
        return (c_render_method::get(index)->flags >> c_render_method::k_shader_flag_calculate_Z_camera_bit) & 1;
    return 0;
}
// @address 0x47fdf0 ?submit_object_mesh_parts_for_active_camo@c_object_renderer@@SAXPAUs_object_render_context@@PAUs_visible_object_render_visibility@@_N2@Z
void c_object_renderer::submit_object_mesh_parts_for_active_camo(s_object_render_context *render_context,
    s_visible_object_render_visibility *visibility_object, bool submit_for_shield_impact, bool is_first_person)
{
    s_render_object_info *object_info = &visibility_object->info;
    const render_model_definition *geometry =
        (const render_model_definition *)tag_get(0, object_info->render_model_index);
    const s_render_geometry *render_geometry = &geometry->render_geometry;
    if (geometry->materials.count > 0) {
        void *lighting;
        if (submit_for_shield_impact)
            lighting = render_objects_get_lighting_definition(object_get(visibility_object->object_index)->definition_index, is_first_person);
        const geometry_material *index_entries = (geometry_material *)geometry->materials.address;
        long mesh_slot = 0;
        if (object_info->region_count > 0) {
            do {
                long mesh_index = object_info->region_mesh_indices[mesh_slot];
                if (mesh_index != 255) {
                    s_mesh *mesh = &((s_mesh *)render_geometry->meshes.address)[mesh_index];
                    for (long part_index = 0; part_index < mesh->parts.count; part_index++) {
                        s_part *part = &static_cast<s_part *>(mesh->parts.address)[part_index];
                        long entry_index = part->render_method_index;
                        if (entry_index != -1) {
                            long part_tag_index = index_entries[entry_index].render_method.index;
                            if (part_tag_index != -1) {
                                const c_render_method *part_tag =
                                    (const c_render_method *)tag_get(0, part_tag_index);
                                c_render_flags::g_this_window |= (part_tag->flags >> c_render_method::k_shader_flag_calculate_Z_camera_bit) & 1;
                                unsigned long *subpart_bitvector = visibility_object->subpart_bitvector;
                                long mesh_part = add_context_mesh_part(render_context, object_info, subpart_bitvector,
                                                              mesh_index, part_index, mesh_slot, entry_index, 6);
                                if (mesh_part == -1)
                                    continue;
                                g_active_camo_capture_pending = true;
                                if (submit_for_shield_impact) {
                                    real_point3d position = *global_origin3d;
                                    if (part->transparent_sorting_index != -1 && (mesh->flags & FLAG(_mesh_use_region_index_for_transparent_sorting_bit)) == 0)
                                        position =
                                            ((const s_positioning *)render_geometry->positioning.address)
                                                [part->transparent_sorting_index].position;
                                    add_transparent_mesh_part(
                                        (const s_render_geometry *)render_geometry, (const s_mesh *)mesh, (const s_part *)part,
                                        mesh_slot, object_info->skinning_memory_designator, render_context, mesh_part, &position, false, _transparent_sort_layer_post,
                                        render_shield_impact_mesh_part);
                                    g_render_object_globals->context_mesh_parts[mesh_part].shield_impact_parameters = (const s_shield_impact_parameters *)lighting;
                                }
                            }
                        }
                    }
                }
                mesh_slot++;
            } while (mesh_slot < object_info->region_count);
        }
    }
}

// @address 0x24bbc object_generates_heat
#if !defined(_XBOX) || defined(__clang__)
const bool object_generates_heat[16] = {
    true, true, true, false, false, false, false, false, false, false, false, true, true, false, false, false,
};
#endif

static __forceinline bool render_objects_submit_part_is_valid(
    const s_part *part,
    const geometry_material *materials)
{
    return part->type != _geometry_part_type_lightmap_only && part->render_method_index != -1 &&
        materials[part->render_method_index].render_method.index != -1;
}

// @address 0x173e60 ?submit_object_mesh_parts@c_object_renderer@@SAXPAUs_object_render_context@@PAUs_visible_object_render_visibility@@J_N22@Z
void c_object_renderer::submit_object_mesh_parts(s_object_render_context *render_context, s_visible_object_render_visibility *visibility_object,
    long render_mask_flags, bool submit_transparents, bool submit_for_shield_impact, bool is_first_person)
{
    s_render_object_info *object_info = &visibility_object->info;
    const render_model_definition *render_model =
        (const render_model_definition *)tag_get(0, object_info->render_model_index);
    const s_render_geometry *render_geometry = &render_model->render_geometry;
    if (render_model->materials.count > 0) {
        const geometry_material *materials = (geometry_material *)render_model->materials.address;
        bool is_sky = (render_mask_flags & FLAG(_render_object_mesh_part_is_sky_bit)) != 0;
        object_datum *object = object_get(visibility_object->object_index);
        if (object_generates_heat[object->type])
            render_mask_flags |= FLAG(_render_object_mesh_part_generates_heat_bit);
        void *lighting;
        if (submit_for_shield_impact)
            lighting = render_objects_get_lighting_definition(object->definition_index, is_first_person);
        for (long mesh_slot = 0; mesh_slot < object_info->region_count; mesh_slot++) {
            long mesh_index = object_info->region_mesh_indices[mesh_slot];
            if (mesh_index != 255) {
                s_mesh *mesh = &((s_mesh *)render_geometry->meshes.address)[mesh_index];
                for (long part_index = 0; part_index < mesh->parts.count; part_index++) {
                    s_part *part = &static_cast<s_part *>(mesh->parts.address)[part_index];
                    if (render_objects_submit_part_is_valid(part, materials)) {
                        if (part->render_method_index != -1 && materials[part->render_method_index].render_method.index != -1) {
                            bool is_transparent = c_render_method::get_is_transparent(materials[part->render_method_index].render_method.index);
                            bool is_decal = c_render_method::get_is_decal(materials[part->render_method_index].render_method.index);
                            const unsigned long &uses_tron_effect = render_objects_get_uses_tron_effect(
                                materials[part->render_method_index].render_method.index);
                            c_render_flags::g_this_window |= uses_tron_effect;
                            is_transparent &= !is_decal;
                            long part_flags = is_transparent ? 4 : render_mask_flags;
                            if (is_decal) {
                                part_flags &= ~FLAG(_render_object_mesh_part_lit_bit);
                                part_flags |= FLAG(_render_object_mesh_part_decal_bit);
                            }
                            long context_part = add_context_mesh_part(render_context, object_info, visibility_object->subpart_bitvector,
                                mesh_index, part_index, mesh_slot, part->render_method_index, part_flags);
                            if (context_part == -1)
                                continue;
                            if (submit_transparents && (render_mask_flags & FLAG(_render_object_mesh_part_lit_bit)) && (is_transparent || submit_for_shield_impact)) {
                                real_point3d position = *global_origin3d;
                                if (part->transparent_sorting_index != -1 && (mesh->flags & FLAG(_mesh_use_region_index_for_transparent_sorting_bit)) == 0)
                                    position =
                                            ((const s_positioning *)render_geometry->positioning.address)
                                                [part->transparent_sorting_index].position;
                                if (is_transparent) {
                                    unsigned char sort_layer =
                                        ((const c_render_method *)
                                                tag_get(0, materials[part->render_method_index].render_method.index))
                                            ->sort_layer;
                                    add_transparent_mesh_part(
                                        (const s_render_geometry *)render_geometry, (const s_mesh *)mesh, (const s_part *)part,
                                        mesh_slot, object_info->skinning_memory_designator, render_context, context_part, &position,
                                            is_sky, sort_layer,
                                        render_transparent_object_mesh_part);
                                }
                                if (submit_for_shield_impact) {
                                    add_transparent_mesh_part(
                                        (const s_render_geometry *)render_geometry, (const s_mesh *)mesh, (const s_part *)part,
                                        mesh_slot, object_info->skinning_memory_designator, render_context, context_part, &position, false, _transparent_sort_layer_post,
                                        render_shield_impact_mesh_part);
                                    g_render_object_globals->context_mesh_parts[context_part].shield_impact_parameters = (const s_shield_impact_parameters *)lighting;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// @address 0x173be8 ?submit_object_hierarchy_recursive@c_object_renderer@@SAXPAJ0JPAUs_object_render_context@@JKPAK@Z
void c_object_renderer::submit_object_hierarchy_recursive(long *current_visibility_object_index, long *remaining_visibility_object_count,
    long render_mask_flags, s_object_render_context *render_context, long parent_active_camo_amount, unsigned long submit_visibility_flags,
    unsigned long *object_hierarchy_traits)
{
    s_visible_object_render_visibility *visibility_object = &c_visible_items::m_items.objects.data[*current_visibility_object_index];
    s_render_object_info *object_info = &visibility_object->info;
    object_datum *object = object_get(visibility_object->object_index);
    bool submit_transparents = (submit_visibility_flags & FLAG(_submit_visibility_transparents)) != 0;
    bool is_first_person = (submit_visibility_flags >> _submit_visibility_first_person) & 1;
    bool submit_for_shield_impact = submit_transparents && (submit_visibility_flags & FLAG(_submit_visibility_ignore_lighting)) == 0 &&
        (((visibility_object->flags & FLAG(_visibility_object_has_shield_impact_effect_bit)) != 0 && object_info->render_info->current_shield_damage) ||
            object_info->render_info->overshield_amount);
    long active_camo_amount = parent_active_camo_amount;
    if (object_info->render_info->active_camo_amount != 0)
        active_camo_amount = object_info->render_info->active_camo_amount;
    if ((visibility_object->flags & FLAG(_visibility_object_never_active_camos_bit)) != 0 || (submit_visibility_flags & FLAG(_submit_visibility_treat_active_camo_as_opaque)) != 0)
        active_camo_amount = 0;
    bool submit_mesh_parts = false;
    if ((visibility_object->flags & FLAG(_visibility_object_visible_bit)) != 0)
    {
        if (active_camo_amount > 0)
        {
            submit_mesh_parts = false;
            if (submit_transparents)
            {
                const unsigned __int64 &context_flags = *object_hierarchy_traits | 1;
                *object_hierarchy_traits = (unsigned long)context_flags;
            }
        }
        else if ((submit_visibility_flags & FLAG(_submit_visibility_ignore_lighting)) == 0 &&
            object_info->render_info->cinematic_sh_light_index != -1)
        {
            submit_mesh_parts = false;
            *object_hierarchy_traits |= 2;
        }
        else
        {
            if (object_info->render_info->tron_amount)
            {
                submit_mesh_parts = true;
                render_mask_flags = (render_mask_flags & ~FLAG(_render_object_mesh_part_lit_bit)) | FLAG(_render_object_mesh_part_tron_bit);
            }
            else
            {
                submit_mesh_parts = true;
            }
        }
        if (submit_for_shield_impact)
        {
            submit_mesh_parts = false;
            *object_hierarchy_traits |= 4;
        }
        if ((visibility_object->flags & FLAG(_visibility_object_is_first_person_bit)) != 0)
        {
            if ((visibility_object->flags & FLAG(_visibility_object_first_person_draw_squished_bit)) != 0)
                render_mask_flags = (render_mask_flags & ~(FLAG(_render_object_mesh_part_first_person_squished_bit) |
                    FLAG(_render_object_mesh_part_first_person_unsquished_bit))) | FLAG(_render_object_mesh_part_first_person_squished_bit);
            else
                render_mask_flags = (render_mask_flags & ~(FLAG(_render_object_mesh_part_first_person_squished_bit) |
                    FLAG(_render_object_mesh_part_first_person_unsquished_bit))) | FLAG(_render_object_mesh_part_first_person_unsquished_bit);
        }
    }
    if (submit_mesh_parts)
    {
        submit_object_mesh_parts(render_context, visibility_object, render_mask_flags, submit_transparents, false, is_first_person);
        if (render_context->lod_transparency.instance_alpha)
            submit_object_instances(render_context, visibility_object, render_mask_flags);
    }
    long child_object_index = object->first_child_object_index;
    ++*current_visibility_object_index;
    --*remaining_visibility_object_count;
    while (child_object_index != -1 && *remaining_visibility_object_count > 0)
    {
        if (c_visible_items::m_items.objects.m_count > *current_visibility_object_index)
            submit_object_hierarchy_recursive(current_visibility_object_index, remaining_visibility_object_count, render_mask_flags, render_context,
                active_camo_amount, submit_visibility_flags, object_hierarchy_traits);
        child_object_index = object_get(child_object_index)->next_object_index;
    }
}

// @address 0x4800b0 ?submit_object_hierarchy_for_special_traits_recursive@c_object_renderer@@SAXPAJ0JPBUrender_lighting@@JJPBTreal_point3d@@K@Z
void c_object_renderer::submit_object_hierarchy_for_special_traits_recursive(long *current_visibility_object_index,
    long *remaining_visibility_object_count, long render_mask_flags, const render_lighting *root_object_lighting, long lod_transparency,
    long parent_active_camo_amount, const real_point3d *parent_origin, unsigned long submit_visibility_flags)
{
    s_visible_object_render_visibility *visibility_object = &c_visible_items::m_items.objects.data[*current_visibility_object_index];
    s_render_object_info *object_info = &visibility_object->info;
    object_datum *object = object_get(visibility_object->object_index);
    const render_lighting *lighting =
        object_info->render_info->cinematic_sh_light_index != -1 ?
            &object_info->render_info->lighting :
            root_object_lighting;
    bool submit_transparents = (submit_visibility_flags & FLAG(_submit_visibility_transparents)) != 0;
    bool is_first_person = (submit_visibility_flags >> _submit_visibility_first_person) & 1;
    bool submit_for_shield_impact = submit_transparents && (submit_visibility_flags & FLAG(_submit_visibility_ignore_lighting)) == 0 &&
        (((visibility_object->flags & FLAG(_visibility_object_has_shield_impact_effect_bit)) != 0 && object_info->render_info->current_shield_damage) ||
            object_info->render_info->overshield_amount);
    long active_camo_amount = parent_active_camo_amount;
    if (object_info->render_info->active_camo_amount != 0)
        active_camo_amount = object_info->render_info->active_camo_amount;
    if ((visibility_object->flags & FLAG(_visibility_object_never_active_camos_bit)) != 0 || (submit_visibility_flags & FLAG(_submit_visibility_treat_active_camo_as_opaque)) != 0)
        active_camo_amount = 0;
    s_object_render_context *render_context = 0;
    if ((visibility_object->flags & FLAG(_visibility_object_visible_bit)) != 0)
    {
        if ((visibility_object->flags & FLAG(_visibility_object_is_first_person_bit)) != 0)
        {
            if ((visibility_object->flags & FLAG(_visibility_object_first_person_draw_squished_bit)) != 0)
                render_mask_flags = (render_mask_flags & ~(FLAG(_render_object_mesh_part_first_person_squished_bit) |
                    FLAG(_render_object_mesh_part_first_person_unsquished_bit))) | FLAG(_render_object_mesh_part_first_person_squished_bit);
            else
                render_mask_flags = (render_mask_flags & ~(FLAG(_render_object_mesh_part_first_person_squished_bit) |
                    FLAG(_render_object_mesh_part_first_person_unsquished_bit))) | FLAG(_render_object_mesh_part_first_person_unsquished_bit);
        }
        if (active_camo_amount > 0)
        {
            if (submit_transparents)
            {
                long context_index = add_object_render_context();
                if (context_index != -1)
                {
                    render_context = &g_render_object_globals->object_render_contexts[context_index];
                    render_context->lighting = lighting;
                    render_context->lod_transparency_word = lod_transparency;
                    render_context->shader_extern_info = object_info->render_info;
                    render_context->use_special_alpha_constant = use_special_alpha(visibility_object->object_index);
                    if (parent_origin == 0)
                        parent_origin = &object_get(visibility_object->object_index)->bounding_sphere_center;
                    c_transparency_renderer::add_element(parent_origin, 0, 0.0f, _transparent_sort_layer_normal,
                        render_active_camo_object_context,
                        reinterpret_cast<const void *>(static_cast<intptr_t>(context_index)), active_camo_amount, 0.0f);
                    submit_object_mesh_parts_for_active_camo(render_context, visibility_object, submit_for_shield_impact, is_first_person);
                    if (render_context->lod_transparency.instance_alpha)
                        submit_object_instances(render_context, visibility_object, FLAG(_render_object_mesh_part_shadow_casting_bit) | FLAG(_render_object_mesh_part_transparent_bit));
                }
                g_render_object_globals->currently_adding_to_context = false;
            }
        }
        else if (((submit_visibility_flags & FLAG(_submit_visibility_ignore_lighting)) == 0 &&
            object_info->render_info->cinematic_sh_light_index != -1) || submit_for_shield_impact)
        {
            long context_index = add_object_render_context();
            if (context_index != -1)
            {
                render_context = &g_render_object_globals->object_render_contexts[context_index];
                render_context->lighting = lighting;
                render_context->lod_transparency_word = lod_transparency;
                render_context->shader_extern_info = object_info->render_info;
                render_context->use_special_alpha_constant = use_special_alpha(visibility_object->object_index);
                submit_object_mesh_parts(render_context, visibility_object, render_mask_flags, submit_transparents, submit_for_shield_impact, is_first_person);
                if (render_context->lod_transparency.instance_alpha)
                    submit_object_instances(render_context, visibility_object, render_mask_flags);
            }
            g_render_object_globals->currently_adding_to_context = false;
        }
    }
    long child_object_index = object->first_child_object_index;
    ++*current_visibility_object_index;
    --*remaining_visibility_object_count;
    while (child_object_index != -1 && *remaining_visibility_object_count > 0)
    {
        if (c_visible_items::m_items.objects.m_count > *current_visibility_object_index)
            submit_object_hierarchy_for_special_traits_recursive(current_visibility_object_index, remaining_visibility_object_count, render_mask_flags, root_object_lighting,
                lod_transparency, active_camo_amount, parent_origin, submit_visibility_flags);
        child_object_index = object_get(child_object_index)->next_object_index;
    }
}

// @address 0x173a50 ?submit_object_hierarchy@c_object_renderer@@SAXJJJJK@Z
void c_object_renderer::submit_object_hierarchy(long visibility_object_index, long visibility_object_count, long lod_transparency,
    long render_mask_flags, unsigned long submit_visibility_flags)
{
    s_visible_object_render_visibility *root_object = &c_visible_items::m_items.objects.data[visibility_object_index];
    long remaining_count = visibility_object_count;
    unsigned long object_flags;
    if (object_get(root_object->object_index)->object_identifier.get_source() == _object_source_sky)
        object_flags = render_mask_flags | 64;
    else
        object_flags = render_mask_flags & ~64;
    while (remaining_count > 0)
    {
        long scratch_visibility_object_index = visibility_object_index;
        long scratch_visibility_object_count = remaining_count;
        unsigned long object_hierarchy_traits = 0;
        s_shader_extern_info *render_info = c_visible_items::m_items.objects.data[visibility_object_index].info.render_info;
        const render_lighting *lighting = &render_info->lighting;
        long context_index = render_objects_add_object_render_context();
        if (context_index == -1)
        {
            g_render_object_globals->currently_adding_to_context = false;
            return;
        }
        s_object_render_context *render_context = &g_render_object_globals->object_render_contexts[context_index];
        render_context->lighting = lighting;
        render_context->lod_transparency_word = lod_transparency;
        render_context->use_special_alpha_constant = use_special_alpha(root_object->object_index);
        submit_object_hierarchy_recursive(&scratch_visibility_object_index, &scratch_visibility_object_count, object_flags, render_context, 0, submit_visibility_flags, &object_hierarchy_traits);
        g_render_object_globals->currently_adding_to_context = false;
        if (object_hierarchy_traits != 0)
        {
            scratch_visibility_object_index = visibility_object_index;
            scratch_visibility_object_count = remaining_count;
            submit_object_hierarchy_for_special_traits_recursive(&scratch_visibility_object_index, &scratch_visibility_object_count, object_flags, lighting, lod_transparency, 0, 0, submit_visibility_flags);
        }
        visibility_object_index = scratch_visibility_object_index;
        remaining_count = scratch_visibility_object_count;
    }
}

static __forceinline void render_objects_shield_color_constant(const real_rgb_color &color, const float &intensity,
    real_vector4d *constant)
{
    constant->i = color.red * intensity;
    constant->j = color.green * intensity;
    constant->k = color.blue * intensity;
    constant->l = 0.0f;
}
struct s_decals_render_container;

static __forceinline void render_objects_shield_time_constant(const s_object_render_context *context, real_vector4d *constant)
{
    constant->i = game_time_get_safe_in_seconds();
    constant->j = context->shader_extern_info->current_shield_damage * (1.0f / 255.0f);
    constant->k = context->shader_extern_info->overshield_amount * (1.0f / 51.0f);
}

// @address 0x4804d0 ?render_shield_impact_mesh_part@c_object_renderer@@SAXPBXJ@Z
void c_object_renderer::render_shield_impact_mesh_part(const void *user_data, long user_context)
{
    s_render_object_globals *globals = g_render_object_globals;
    const void *const *user_data_reference = &user_data;
    const s_object_render_context *context = (const s_object_render_context *)*user_data_reference;
    rasterizer_set_shadow_stencil_ref(context->lod_transparency.model_alpha, 0, 1, 0);
    s_context_mesh_part *part = &globals->context_mesh_parts[user_context];
    const s_shield_impact_parameters *shield;
    const s_shield_impact_parameters *const *shield_override = &part->shield_impact_parameters;
    if (part->shield_impact_parameters)
        shield = *shield_override;
    else
    {
        const c_rasterizer_globals *rasterizer_globals =
            global_game_globals->rasterizer_globals_ref.index != -1 ?
            (const c_rasterizer_globals *)tag_get('rasg', global_game_globals->rasterizer_globals_ref.index) : 0;
        long shield_impact_index = rasterizer_globals->m_shield_impact_parameters.index;
        shield = shield_impact_index != -1 ?
            (const s_shield_impact_parameters *)global_tag_instances[datum_index_to_absolute_index(shield_impact_index)].definition : 0;
    }
    if (shield)
    {
        render_model_definition *model =
            (render_model_definition *)tag_get(0, part->info->render_model_index);
        s_render_geometry *geometry = &model->render_geometry;
        s_mesh *mesh = &((s_mesh *)geometry->meshes.address)[part->mesh_index];
        c_object_renderer::setup_shared_state_for_mesh_part(part, _entry_point_default);
        c_rasterizer::set_explicit_shaders(c_rasterizer_globals::_shader_shield_impact, static_cast<e_vertex_type>(mesh->vertex_type), _transfer_vertex_none, _entry_point_default);
        render_method_submit_set_texture(0, shield->m_shield_impact_noise_texture1.index, 0);
        c_rasterizer::set_sampler_address_mode(
            0, c_rasterizer::_sampler_address_wrap, c_rasterizer::_sampler_address_wrap, c_rasterizer::_sampler_address_wrap);
        if (g_rasterizer_sampler_filter_modes[0] != c_rasterizer::_sampler_filter_bilinear)
        {
            g_rasterizer_sampler_filter_modes[0] = c_rasterizer::_sampler_filter_bilinear;
            rasterizer_device_set_sampler_filter_modes(g_rasterizer_device, 0, c_rasterizer::_sampler_filter_bilinear, c_rasterizer::_sampler_filter_bilinear);
        }
        render_method_submit_set_texture(1, shield->m_shield_impact_noise_texture2.index, 0);
        c_rasterizer::set_sampler_address_mode(
            1, c_rasterizer::_sampler_address_wrap, c_rasterizer::_sampler_address_wrap, c_rasterizer::_sampler_address_wrap);
        if (g_rasterizer_sampler_filter_modes[1] != c_rasterizer::_sampler_filter_bilinear)
        {
            g_rasterizer_sampler_filter_modes[1] = c_rasterizer::_sampler_filter_bilinear;
            rasterizer_device_set_sampler_filter_modes(g_rasterizer_device, 1, c_rasterizer::_sampler_filter_bilinear, c_rasterizer::_sampler_filter_bilinear);
        }
        if (g_rasterizer_alpha_blend_mode != c_rasterizer::_alpha_blend_additive)
        {
            g_rasterizer_alpha_blend_mode = c_rasterizer::_alpha_blend_additive;
            D3DDevice *device = g_rasterizer_device;
            D3DDevice_SetRenderState_AlphaBlendEnable(device, 1);
            D3DDevice_SetRenderState_BlendOp(device, 0);
            D3DDevice_SetRenderState_SrcBlend(device, 1);
            D3DDevice_SetRenderState_DestBlend(device, 1);
        }
        real_vector4d time_constants;
        render_objects_shield_time_constant(context, &time_constants);
        c_rasterizer::set_pixel_shader_constant(101, 1, &time_constants);
        c_rasterizer::set_pixel_shader_constant(100, 1, &context->shader_extern_info->bounding_sphere);
        real_vector4d noise_constants;
        noise_constants.i = shield->texture_scale;
        noise_constants.j = shield->scroll_speed;
        noise_constants.k = 0.0f;
        noise_constants.l = 0.0f;
        c_rasterizer::set_pixel_shader_constant(102, 1, &noise_constants);
        real_vector4d offset_constants;
        offset_constants.i = shield->plasma_sharpness1;
        offset_constants.j = shield->plasma_scale1;
        offset_constants.k = shield->plasma_threshold1;
        c_rasterizer::set_pixel_shader_constant(103, 1, &offset_constants);
        offset_constants.i = shield->plasma_sharpness2;
        offset_constants.j = shield->plasma_scale2;
        offset_constants.k = shield->plasma_threshold2;
        c_rasterizer::set_pixel_shader_constant(104, 1, &offset_constants);
        real_vector4d color_constants;
        render_objects_shield_color_constant(shield->overshield_color1, shield->overshield_intensity1, &color_constants);
        c_rasterizer::set_pixel_shader_constant(105, 1, &color_constants);
        render_objects_shield_color_constant(shield->overshield_color2, shield->overshield_intensity2, &color_constants);
        c_rasterizer::set_pixel_shader_constant(106, 1, &color_constants);
        render_objects_shield_color_constant(shield->overshield_ambient_color, shield->overshield_ambient_intensity, &color_constants);
        c_rasterizer::set_pixel_shader_constant(107, 1, &color_constants);
        render_objects_shield_color_constant(shield->shield_impact_color1, shield->shield_impact_intensity1, &color_constants);
        c_rasterizer::set_pixel_shader_constant(108, 1, &color_constants);
        render_objects_shield_color_constant(shield->shield_impact_color2, shield->shield_impact_intensity2, &color_constants);
        c_rasterizer::set_pixel_shader_constant(109, 1, &color_constants);
        render_objects_shield_color_constant(shield->shield_impact_ambient_color, shield->shield_impact_ambient_intensity, &color_constants);
        c_rasterizer::set_pixel_shader_constant(110, 1, &color_constants);
        real_vector4d vertex_constants;
        vertex_constants.i = shield->extrusion_distance;
        c_rasterizer::set_vertex_shader_constant(228, 1, &vertex_constants);
        render_mesh_part_no_material(geometry, part->mesh_index, part->part_index, part->subpart_bitvector);
    }
    if (g_render_static_lighting_active == 0)
        c_rasterizer::set_stencil_mode(c_rasterizer::_stencil_mode_off);
}

static __forceinline void render_objects_instance_skinning_matrix(
    float scale, const real_matrix4x3 *matrix, float forward_i, s_model_skinning_matrix *skinning_matrix)
{
    skinning_matrix->rows[0][0] = scale * forward_i;
    skinning_matrix->rows[0][1] = matrix->left.i * scale;
    skinning_matrix->rows[0][2] = matrix->up.i * scale;
    skinning_matrix->rows[1][0] = matrix->forward.j * scale;
    skinning_matrix->rows[1][1] = matrix->left.j * scale;
    skinning_matrix->rows[1][2] = matrix->up.j * scale;
    skinning_matrix->rows[2][0] = matrix->forward.k * scale;
    skinning_matrix->rows[2][1] = matrix->left.k * scale;
    skinning_matrix->rows[2][2] = matrix->up.k * scale;
    skinning_matrix->rows[0][3] = matrix->position.x;
    skinning_matrix->rows[1][3] = matrix->position.y;
    skinning_matrix->rows[2][3] = matrix->position.z;
}

static __forceinline bool render_objects_instance_part_valid(const s_part *part, const geometry_material *materials)
{
    return part->type != _geometry_part_type_lightmap_only && part->render_method_index != -1 && materials[part->render_method_index].render_method.index != -1;
}

// @address 0x184248
void c_object_renderer::render_object_context_instances(
    s_context_mesh_part *context_part, e_entry_point entry_point, unsigned long *instance_mask, long stencil_index, long flags)
{
    render_model_definition *model =
        (render_model_definition *)
            tag_get(0, context_part->info->render_model_index);
    if (model->instance_mesh_index != -1)
    {
        s_render_geometry *geometry = &model->render_geometry;
        s_mesh *mesh = &((s_mesh *)geometry->meshes.address)[model->instance_mesh_index];
        if (entry_point == _entry_point_static_lighting_prt_quadratic)
            entry_point = _entry_point_static_lighting_sh;
        render_mesh_submit_compression((const s_compression_info *)geometry->compression_infos.address);
        render_method_submit_data(31 - _CountLeadingZeros(-((long)g_active_structure_bsp_mask) & ((long)g_active_structure_bsp_mask)),
            context_part->info->render_info);
        long instance_count = mesh->subparts.count < model->instance_placements.count ? mesh->subparts.count : model->instance_placements.count;
        for (long instance_index = 0; instance_index < instance_count; instance_index++)
        {
            if ((instance_mask[instance_index >> 5] & (1 << (instance_index & 31))) != 0)
            {
                const s_subpart *subpart = &static_cast<s_subpart *>(mesh->subparts.address)[instance_index];
                s_part *part = &static_cast<s_part *>(mesh->parts.address)[subpart->part_index];
                const s_render_model_instance_placement *instance =
                    &static_cast<const s_render_model_instance_placement *>(model->instance_placements.address)[instance_index];
                real_matrix4x3 node_matrix;
                real_matrix4x3 instance_matrix;
                s_model_skinning_matrix skinning_matrix;
                model_skinning_get_node_matrix(
                    render_objects_get_skinning(context_part->info->skinning_memory_designator),
                    instance->node_index, &node_matrix);
                matrix4x3_multiply(&node_matrix, &instance->model_transform, &instance_matrix);
                render_objects_instance_skinning_matrix(instance_matrix.scale, &instance_matrix, instance_matrix.forward.i, &skinning_matrix);
                render_mesh_submit_skinning(&skinning_matrix, 1);
                unsigned long subpart_mask[2];
                subpart_mask[1] = 0;
                subpart_mask[0] = 0;
                long part_subpart = instance_index - part->subpart_start;
                subpart_mask[part_subpart >> 5] |= 1 << (part_subpart & 31);
                if (instance_matrix.scale < 0.0f)
                    D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 6);
                if (model->materials.count > 0)
                {
                    geometry_material *materials = (geometry_material *)model->materials.address;
                    if (render_objects_instance_part_valid(part, materials))
                    {
                        unsigned __int64 high =
                            ((unsigned __int64)(short)context_part->part_index << 16) + (unsigned __int64)(short)context_part->mesh_index;
                        const int geometry_address = static_cast<int>(address_from_pointer(geometry));
                        unsigned __int64 key = (high << 32) + (unsigned __int64)geometry_address;
                        render_method_submit_draw_mesh_part(key, geometry, mesh, part, entry_point, subpart_mask, materials);
                    }
                }
                if (instance_matrix.scale < 0.0f)
                    D3DDevice_SetRenderState_CullMode(g_rasterizer_device, 2);
            }
        }
    }
    c_render_method_data::m_valid = false;
    render_method_submit_valid();
}

struct s_decals_cluster_request;
struct render_lights_state;
// @address 0x74cd37 g_enable_better_cpu_gpu_sync
// @address 0x74cdcb render_water_interaction_on
// @address 0x75a15c g_render_method_submit_cached_definition_index
// @address 0x75a184 g_last_ripple_add_time

// @address 0x765d10 g_decal_distance_inverse
// @address 0x8478f8 g_is_underwater
// @address 0x858434 c_cpu_gpu_synchronizer::m_fence

// @address 0x8e5830 g_decal_preplaced_render_counts
// @address 0x8e6038 g_decal_runtime_render_counts
// @address 0x8e6714 g_antialiasing_mode

// @address 0x8e6758 render_debug_depth_render
long render_debug_depth_render;


static __forceinline bool render_objects_water_ripples_active()
{
    return g_last_ripple_add_time != -1 && game_time_globals->time - g_last_ripple_add_time < 300;
}
__forceinline void c_lights_view::build_simple_light_draw_list(long window, const float &scale)
{
    // match: 0x1745b0: const reference binding preserves the user-index load order.
    const c_lights_view *const &self = this;
    // match: 0x1745b0: const reference binding preserves the scale reload.
    const float *const &scale_address = &scale;
    fade_and_process_highest_priority_visible_lights(self->m_user_index, window,
        c_performance_throttles::m_current_throttles.gpu_dynamic_light_max_count,
        false, true, *scale_address, add_simple_light_callback);
}
static __forceinline void render_objects_build_lighting(
    c_lights_view *data, long user, long window, D3DSurface *surface0, D3DSurface *surface1, D3DSurface *surface2)
{
    c_lights_view *lights = data;
    lights->render_target0 = surface0;
    lights->render_target1 = surface1;
    lights->m_user_index = user;
    lights->depth_stencil = surface2;
    lights->fade_and_process_highest_priority_visible_lights(user, window, c_performance_throttles::m_current_throttles.cpu_dynamic_light_max_count, true, false, data->exposure,
        reinterpret_cast<void (*)(int, int, float, void *)>(&render_cpu_light_callback));
}
static __forceinline D3DSurface *render_objects_get_hdr_surface()
{
    c_rasterizer::g_HDR_alpha_blend = true;
    return g_rasterizer_surface_groups[c_rasterizer::_surface_accum_LDR].get_specialized_surface(c_rasterizer::_surface_accum_LDR)->surface;
}
static __forceinline void render_objects_set_hdr_alpha_blend(bool enabled)
{
    c_rasterizer::g_HDR_alpha_blend = enabled;
}
static __forceinline void render_objects_set_default_atmosphere_constants(s_weighted_atmosphere_parameters *parameters)
{
    memcpy(&c_atmosphere_fog_interface::m_default_parameters, parameters, sizeof(*parameters));
    c_atmosphere_fog_interface::m_last_custom_index = -2;
    c_atmosphere_fog_interface::set_constant(&c_atmosphere_fog_interface::m_default_parameters, true, true);
}
static __forceinline void render_objects_set_atmosphere_constants()
{
    if (c_atmosphere_fog_interface::m_last_custom_index != -2)
    {
        c_atmosphere_fog_interface::m_last_custom_index = -2;
        c_atmosphere_fog_interface::set_constant(&c_atmosphere_fog_interface::m_default_parameters, true, true);
    }
}
static __forceinline bool screenshot_allow_ui_render()
{
    const volatile s_screenshot_globals_header &globals = *screenshot_globals_get_header();
    return !globals.in_progress || globals.simple_screenshot;
}
static __forceinline bool render_objects_use_second_target()
{
    return c_screen_postprocess::x_editable_settings.m_postprocess || screenshot_globals_get_header()->in_progress;
}
static __forceinline bool screenshot_in_progress()
{
    return screenshot_globals_get_header()->in_progress;
}
static __forceinline void render_objects_clear_draw_counts()
{
    for (long index = 0; index < 2; ++index)
    {
        g_decal_runtime_render_counts[index] = 0;
        g_decal_preplaced_render_counts[index] = 0;
    }
}
static __forceinline const c_game_engine *get_active_game_engine()
{
    if (game_engine_globals->game_engine_index >= _game_engine_type_ctf && game_engine_globals->game_engine_index <= _game_engine_type_infection)
        return game_engines[game_engine_globals->game_engine_index];
    return 0;
}
static __forceinline void render_objects_render_game_engine_player(long player_index)
{
    const c_game_engine *(*const get_engine)() = current_game_engine;
    const c_game_engine *engine = get_engine();
    engine->render(player_index);
}
static __forceinline long get_mapped_player_index(long user_index)
{
    return player_mapping_globals->output_user_player_mapping[user_index];
}
static __forceinline void render_objects_render_game_engine(long user_index)
{
    if (user_index != -1 && get_active_game_engine())
    {
        render_objects_render_game_engine_player(get_mapped_player_index(user_index));
    }
}
static __forceinline void render_objects_render_game_engine_debug(long user_index)
{
    if (game_in_progress_inline() && user_index != -1)
    {
        const c_game_engine *engine = current_game_engine();
        if (engine)
            engine->render_debug(get_mapped_player_index(user_index));
    }
}
static __forceinline void render_objects_render_hud_damage(long user_index)
{
    if (chud_should_draw_screen_normal(user_index) && ((void *)chud_globals) && (unsigned long)user_index <= 3)
    {
        // match: 0x1745b0: const reference binding preserves the TLS user-data load.
        c_chud_persistent_user_data *const &alpha_users = chud_persistent_user_data();
        float alpha = alpha_users[user_index].m_cinematic_fade.get_fade();
        float fade = chud_get_scoreboard_fade(user_index) * chud_get_cinematic_fade() * alpha;
        if (chud_draw_begin(user_index, fade, true, false))
        {
            // match: 0x1745b0: const reference binding preserves the damage-user address math.
            c_chud_persistent_user_data *const &damage_users = chud_persistent_user_data();
            const long &damage_offset = user_index * sizeof(c_chud_persistent_user_data);
            c_chud_persistent_user_data *damage_user = (c_chud_persistent_user_data *)((char *)damage_users + damage_offset);
            damage_user->m_directional_damage.draw(user_index);
        }
    }
}
static __forceinline void end_tiling_if_enabled()
{
    if (c_rasterizer::get_is_tiling_enabled())
    {
        g_rasterizer_device->m_Pending.m_Mask[1] |= 0x1000000000ui64;
        D3DDevice_EndTiling(g_rasterizer_device, 0, 0, 0, 0, 1.0f, 0, 0);
        real_vector4d zero;
        zero.i = 0.0f;
        memset(&zero.j, 0, 3 * sizeof(float));
        g_rasterizer_device->SetPixelShaderConstantF(108, zero.n, 1);
    }
}
static __forceinline D3DDevice *render_objects_get_device()
{
    return g_rasterizer_device;
}

#if !defined(_XBOX) || defined(__clang__)
// PC: the opt-in Ambient Occlusion setting. Shades the lighting already in the accumulation targets (static
// lighting and the per-object shadows) where nearby geometry closes a surface in, before the dynamic lights and
// everything transparent are drawn over it.
static void render_objects_apply_ambient_occlusion(c_player_view *view)
{
    const unsigned int ao_mode = render_quality_ambient_occlusion();
    if (ao_mode == 0u || screenshot_in_progress())
        return;
    const render_projection *proj = view->get_rasterizer_projection();
    const render_camera *cam = view->get_rasterizer_camera();
    if (!proj || !cam)
        return;
    const rectangle2d *vp = &cam->window_pixel_bounds;
    const float vw = (float)(vp->x1 - vp->x0);
    const float vh = (float)(vp->y1 - vp->y0);
    if (vw <= 1.0f || vh <= 1.0f || fabsf(proj->projection_matrix[3][2]) <= 1e-7f)
        return;

    // the targets the lightmap shadows before this were drawn into
    rasterizer_setup_targets_static_lighting_alpha_blend(true, true);
    c_rasterizer::set_viewport(*vp, 0.0f, 1.0f);
    c_rasterizer::set_scissor_rect(vp);
    c_rasterizer::set_aliased_surface_as_texture(0, c_rasterizer::_surface_depth_stencil);

    float params[32];
    memset(params, 0, sizeof(params));
    // the player's window, guest pixels
    params[0] = (float)vp->x0;
    params[1] = (float)vp->y0;
    params[2] = (float)vp->x1;
    params[3] = (float)vp->y1;
    // projection X/Y and Z/depth reconstruction
    params[12] = proj->projection_matrix[0][0];
    params[13] = proj->projection_matrix[1][1];
    params[14] = proj->projection_matrix[2][0];
    params[15] = proj->projection_matrix[2][1];
    const float depth_i = -1.0f / proj->projection_matrix[3][2];
    params[16] = proj->projection_matrix[2][2];
    params[17] = proj->projection_matrix[3][2];
    params[18] = depth_i;
    params[19] = proj->projection_matrix[2][2] * depth_i;
    // guest pixel -> NDC
    params[20] = 2.0f / vw;
    params[21] = -2.0f / vh;
    params[22] = (float)vp->x0 * -2.0f / vw - 1.0f;
    params[23] = (float)vp->y0 * 2.0f / vh + 1.0f;
    params[28] = (float)ao_mode;
    params[30] = vw;
    params[31] = vh;
    port_renderer_draw_ao_shadow(params, 32u);
}
#endif

// @address 0x1745b0 ?render@c_player_view@@UAAXXZ
void c_player_view::render()
{
    g_antialiasing_mode = splitscreen_res_index;
    g_render_method_submit_cached_definition_index = -1;
    s_cluster_reference starting_cluster;
    get_starting_cluster(&starting_cluster);
    const render_camera *camera = get_rasterizer_camera();
    atmosphere_fog_interface_compute_cluster_weights(starting_cluster, &camera->position);
    submit_attachments();
    bool water = false;
    water = c_water_renderer::update_water_part_list();
    if (water && render_water_interaction_on && render_objects_water_ripples_active())
    {
        c_water_renderer::ripple_apply();
        c_water_renderer::ripple_slope();
    }
    chud_draw_turbulence(user_index);
    s_screen_effect_settings screen_effect;
    screen_effect_sample(&camera->position, &rasterizer_camera.forward, &screen_effect, user_index);
    setup_camera_fx_parameters(screen_effect.exposure_boost);
    render_objects_update_clip_planes(this);
    long light_owner = user_index;
    c_lights_view *lights = &m_lights_view;
    lights->clear_simple_light_draw_list();
    lights->m_user_index = light_owner;
    lights->build_simple_light_draw_list(player_window_index, lights->exposure);
    s_weighted_atmosphere_parameters atmosphere;
    atmosphere.atmosphere_enabled = false;
    c_atmosphere_fog_interface::m_last_custom_index = -1;
    memset(&atmosphere.sun_intensity, 0, sizeof(atmosphere) - offsetof(s_weighted_atmosphere_parameters, sun_intensity));
    c_atmosphere_fog_interface::populate_atmosphere_parameters(starting_cluster, &atmosphere);
    render_objects_set_default_atmosphere_constants(&atmosphere);
    render_objects_set_atmosphere_constants();
    rasterizer_setup_targets_simple();
    c_rasterizer::begin_tiling();
    rasterizer_stipple_initialize();
    render_objects_clear_draw_counts();
    if (c_performance_throttles::m_current_throttles.decal_fade_distance_scale != 0.0f)
    {
#if !defined(_XBOX) || defined(__clang__)
        // Both decal visibility and opacity use this view's inverse distance scale.
        g_decal_distance_inverse = 1.0f / (c_performance_throttles::m_current_throttles.decal_fade_distance_scale *
            render_quality_draw_distance());
#else
        g_decal_distance_inverse = 1.0f / c_performance_throttles::m_current_throttles.decal_fade_distance_scale;
#endif
        c_data_iterator<s_decals_cluster_request> iterator;
        iterator.m_iterator.absolute_index = -1;
        iterator.m_iterator.index = -1;
        iterator.m_iterator.data = (s_data_array *)g_decal_system_data;
        while (iterator.next())
            decals_add_visible_system_decals(iterator.get_datum());
    }
    bool albedo = render_albedo();
    if (albedo)
    {
        c_rasterizer::set_using_albedo_sampler(true);
        if (!c_rasterizer::get_is_tiling_enabled())
        {
            player_view_submit_distortions(this);
            c_render_globals::set_distortion_history(c_render_globals::get_distortion_visible() || water || g_is_underwater != 0);
        }
        submit_occlusion_tests(false, true);
        if (m_stall_cpu_to_wait_for_gpu)
        {
            if (g_enable_better_cpu_gpu_sync && !(D3DDevice_GetDeviceState(render_objects_get_device()) & 1) && c_cpu_gpu_synchronizer::m_fence_is_valid)
                D3DDevice_BlockOnFence(c_cpu_gpu_synchronizer::m_fence);
            m_stall_cpu_to_wait_for_gpu = false;
        }
        render_static_lighting();
        player_view_render_lightmap_shadows(this);
#if !defined(_XBOX) || defined(__clang__)
        if (render_debug_depth_render == 0)
            render_objects_apply_ambient_occlusion(this);
#endif
        D3DSurface *surface0 = render_objects_get_hdr_surface();
        D3DSurface *surface1 = render_objects_get_hdr_surface();
        D3DSurface *surface2 = g_rasterizer_surface_groups[c_rasterizer::_surface_depth_stencil].get_specialized_surface(c_rasterizer::_surface_depth_stencil)->surface;
        render_objects_build_lighting(&m_lights_view,
            user_index, player_window_index, surface0, surface1, surface2);
    }
    if (albedo)
    {
        c_rasterizer::setup_targets_static_lighting(m_render_exposure, m_illum_render_scale, render_objects_use_second_target(),
            c_camera_fx_values::g_HDR_target_stops, false);
        if (render_debug_depth_render == 0)
            player_view_render_first_person_effects(this, false);
    }
    if (c_rasterizer::get_is_tiling_enabled())
        c_screen_postprocess::resolve_frame_buffers(&get_rasterizer_camera()->window_pixel_bounds);
    end_tiling_if_enabled();
    if (c_rasterizer::get_is_tiling_enabled())
    {
        player_view_submit_distortions(this);
        c_render_globals::set_distortion_history(c_render_globals::get_distortion_visible() || water || g_is_underwater != 0);
        player_view_draw_static_lighting_composite(this);
    }
    if (albedo)
    {
        if (c_rasterizer::get_is_tiling_enabled())
            tron_effect_resolve_and_process_z_camera(player_window_index, &get_rasterizer_camera()->window_pixel_bounds, 0);
        bool use_second_target = render_objects_use_second_target();
        c_rasterizer::setup_targets_static_lighting(m_render_exposure, m_illum_render_scale, use_second_target, c_camera_fx_values::g_HDR_target_stops, false);
        if (water || g_is_underwater != 0)
        {
            render_objects_set_hdr_alpha_blend(false);
            c_rasterizer::resolve_surface(c_rasterizer::_surface_accum_LDR, 0, 0, 0, 0);
            render_method_submit_single_extern(_render_method_extern_scene_ldr_texture);
            render_method_submit_single_extern(_render_method_extern_texture_global_target_z);
            water_renderer_render_underwater_fog();
            water_renderer_render_tessellation(screenshot_in_progress());
            c_water_renderer::render_shading();
        }
        if (g_rasterizer_game_states->patchy_fog_enabled)
            player_view_queue_patchy_fog(this);
        render_objects_render_transparent_pass(this);
        const long render_user_index = user_index;
        render_objects_render_game_engine(render_user_index);
        c_screen_postprocess::postprocess_player_view(this);
        if (render_debug_depth_render == 0)
        {
            rasterizer_setup_targets_static_lighting_alpha_blend(render_objects_use_second_target(), true);
            player_view_render_first_person_effects(this, true);
        }
        rasterizer_setup_targets_static_lighting_alpha_blend(use_second_target, false);
        render_lens_flares();
        submit_occlusion_tests(true, false);
        long hud_user_index = user_index;
        if (chud_generate_damage_flash_texture(hud_user_index))
        {
            rasterizer_setup_targets_static_lighting_alpha_blend(false, true);
            rasterizer_setup_render_target_globals_with_exposure(1.0f, 1.0f, 1.0f, true);
            c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
            render_objects_render_hud_damage(hud_user_index);
        }
        render_setup_window(get_rasterizer_camera(), get_rasterizer_projection());
        c_rasterizer::setup_targets_static_lighting(m_render_exposure, m_illum_render_scale, true, c_camera_fx_values::g_HDR_target_stops, false);
        c_screen_postprocess::resolve_frame_buffers(&get_rasterizer_camera()->window_pixel_bounds);
        render_method_submit_single_extern(_render_method_extern_scene_ldr_texture);
        render_weather_occlusion();
        if (screenshot_allow_ui_render())
        {
            screen_postprocess_render_view(&m_window_game_state->m_camera_fx_values, get_rasterizer_camera(), &screen_effect, splitscreen_res_index,
                &m_observer_depth_of_field, user_index);
#if !defined(_XBOX) || defined(__clang__)
            // the finished 3D view, before the HUD and text: FXAA / SMAA when Anti-Aliasing asks (off: nothing)
            const rectangle2d &aa_bounds = get_rasterizer_camera()->window_pixel_bounds;
            port_renderer_apply_antialiasing(aa_bounds.x0, aa_bounds.y0, aa_bounds.x1, aa_bounds.y1);
#endif
        }
    }
    if (screenshot_allow_ui_render())
    {
        long user = user_index;
        c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
        c_rasterizer::set_scissor_rect(&g_rasterizer_last_rectangles.scissor);
        rasterizer_setup_render_target_globals_with_exposure(1.0f, 1.0f, 1.0f, true);
        chud_draw_screen(user);
        game_engine_render_fade_to_black(user);
        rectangle2d bounds;
        interface_get_current_window_settings(0, 0, &bounds, 0);
        user_interface_render(controller_index, user, player_window_index, &bounds, 1, false);
        chud_draw_screen_saved_film(user);
        player_effect_render(user);
    }
    const long debug_user_index = user_index;
    render_objects_render_game_engine_debug(debug_user_index);
    c_rasterizer::set_viewport(g_rasterizer_last_rectangles.viewport, 0.0f, 1.0f);
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil_post);
    if (player_window_count > 1)
    {
        rectangle2d bounds = get_rasterizer_camera()->window_pixel_bounds;
        c_rasterizer::resolve_surface((c_rasterizer::e_surface)splitscreen_resolve_surface, 0, &bounds, bounds.x0, bounds.y0);
        c_rasterizer::set_render_target(0, (c_rasterizer::e_surface)splitscreen_resolve_surface);
    }
}

void c_lights_view::clear_simple_light_draw_list()
{
    m_simple_light_count = 0;
    memset(simple_light_data, 0, sizeof(simple_light_data));
}

t_restricted_allocation_manager<k_global_render_data_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_render_object_globals_allocator> g_render_object_globals_allocator;
