#ifndef RENDER_RENDER_VISIBILITY_CACHED_STATE_TYPES_H
#define RENDER_RENDER_VISIBILITY_CACHED_STATE_TYPES_H
#include <stddef.h>
#include "render/shader_extern_info_types.h"

// Cached-state layout shared by lighting, shader and LOD lookups.
// Sample and target offsets are corroborated by render_objects_static_lighting.
struct object_render_state
{
    short identifier;
    bool valid_sample_has_been_made;
    unsigned char valid_lighting;
    bool reach_desired_lighting;
    long object_index;
    long refresh_frame_index;
    long render_frame_index;
    real_point3d refresh_sample_position;
    union
    {
        render_lighting desired_lighting;
        struct
        {
            real_vector3d target_down;
            s_geometry_sample target_sample;
            c_dynamic_cubemap_sample cubemap_sample;
            long instance_index;
        };
    };
    s_shader_extern_info render_info;
    char last_level_of_detail_rendered;
    char last_rendered_permutation_indices[4][16];
#ifdef HALO3_64BIT
    unsigned long last_access_frame;
    unsigned long sample_milliseconds; // when the light was last sampled (object_refresh_lighting)
    bool lighting_at_rest;
#endif
};

typedef char visibility_cached_desired_lighting_offset[(offsetof(object_render_state, desired_lighting) == 0x20) ? 1 : -1];

typedef char visibility_cached_state_size[(sizeof(void *) != 4 || ((sizeof(object_render_state) == 0x4cc))) ? 1 : -1];
typedef char visibility_cached_shader_offset[(offsetof(object_render_state, render_info) == 0x238) ? 1 : -1];
typedef char visibility_cached_last_level_of_detail_rendered_offset[(sizeof(void *) != 4 || ((offsetof(object_render_state, last_level_of_detail_rendered) == 0x488))) ? 1 : -1];
typedef char visibility_cached_object_index_offset[(offsetof(object_render_state, object_index) == 0x8) ? 1 : -1];
typedef char visibility_cached_refresh_frame_index_offset[(offsetof(object_render_state, refresh_frame_index) == 0xc) ? 1 : -1];
typedef char visibility_cached_frame_offset[(offsetof(object_render_state, render_frame_index) == 0x10) ? 1 : -1];
typedef char visibility_cached_refresh_sample_position_offset[(offsetof(object_render_state, refresh_sample_position) == 0x14) ? 1 : -1];
typedef char visibility_cached_target_offset[(offsetof(object_render_state, target_down) == 0x20) ? 1 : -1];
typedef char visibility_cached_target_sample_offset[(offsetof(object_render_state, target_sample) == 0x2c) ? 1 : -1];
#endif
