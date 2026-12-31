// blamlibxbox/light_volumes.obj: from the records 0x14bf30 0x156d30 0x2b6938 0x2b69d8 0x2b69f8 0x2b6a98 0x2b6ab8 0x2b6ad0 0x2b6b58 0x2b6c58 0x2b6d40 0x2b6dc0 0x2b6ec8 0x2b7010 0x2b71b8 0x2b7220 0x2b7278 0x2b7290 0x2b7420 0x2b7480 0x2b7600 0x2b7608 0x2b7730 0x2b7830 0x2b78e8 0x2b7988 0x2b79a8 0x2b7a48 0x2b7a68 0x2b7b08
#include "effects/effect_runtime_storage.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "tag_files/tag_groups.h"
#include "memory/data_types.h"
#include "math/matrix_math.h"
#include <ppcintrinsics.h>
#include <vectorintrinsics.h>
#include "cache/restricted_memory_regions.h"
#include "effects/contrails.h"
#include "effects/effects.h"
#include "memory/data.h"
#include "effects/beams.h"
#include "effects/particle.h"
#include "effects/transparent_sort_layer_types.h"
#include "effects/event_status_types.h"
#include "visibility/visibility_test.h"
#include "math/function_definitions.h"
#include "cache/restricted_memory.h"
#include "math/matrix_math_types.h"
#include "tag_files/tag_types.h"
#include "effects/beams_globals.h"
#include "cache/restricted_memory_registration.h"
#include "effects/effect_globals_definition.h"
#include "effects/beam_types.h"
#include "effects/beam_gpu.h"
#include "cache/restricted_memory_layout.h"
#include "effects/light_volume_allocators.h"
#include "cache/restricted_memory_regions_inline.h"
#include "multithreading/thread_tls.h"
#include "effects/light_volume_allocators_inline.h"
#include "effects/beam_location.h"
#include "math/random_math_range.h"
#include "effects/beam_states.h"
#include "effects/editable_property.h"
#include "render_methods/render_method.h"
#include "render/render_objects_static_lighting.h"
#include "visibility/visibility_region_types.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_globals.h"
#include "effects/light_volume_allocator_globals.h"
#include "effects/contrail_system.h"
// @address 0x1201f94 g_beam_system_data
__declspec(thread) s_data_array *g_beam_system_data;
// @address 0x1202018 g_beam_data
__declspec(thread) s_data_array *g_beam_data;
// @address 0x1201fe8 g_beam_gpu_data
// @address 0x1202038 g_beam_gpu_row_data
// @address 0x1201ff4 g_light_volume_location_data
// @address 0x1202014 g_light_volume_data
// @flags /TP /O2
// @address 0x2ccc70 ?__tls_set_g_beam_allocator@@YAXPAX@Z
// @address 0x2cce18 ?destroy@c_beam@@SAXJ@Z

class c_beam_system;
class c_beam_states;

// @address 0x11bcbec g_beam_system_last_allocation_succeeded
// @address 0x11bcbf0 g_beam_location_last_allocation_succeeded
// @address 0x11bcbf4 g_beam_last_allocation_succeeded
extern "C" {
char g_beam_system_last_allocation_succeeded[4];
bool g_beam_location_last_allocation_succeeded[4];
bool g_beam_last_allocation_succeeded[4];
}

// @address 0x8e6404 effect_globals
// @address 0x1201ff8 g_beam_location_data


// @address 0x2cc330 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_light_volume_location_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<> void *t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_light_volume_location_allocator>::allocate(unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x2cc3d0 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_light_volume_location_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_light_volume_location_allocator>::deallocate(void *memory)
{
    g_light_volume_location_data = 0;
    restricted_region_free_member(k_game_state_render_region, m_member_index);
}

// @address 0x2cc3f0 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_light_volume_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<> void *t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_light_volume_allocator>::allocate(unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x2cc490 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_light_volume_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_light_volume_allocator>::deallocate(void *memory)
{
    g_light_volume_data = 0;
    restricted_region_free_member(k_game_state_render_region, m_member_index);
}

// @address 0x2cc4b0 ?__tls_set_g_beam_system_allocator@@YAXPAX@Z
void __tls_set_g_beam_system_allocator(void *new_address)
{
    data_set_new_base_address((s_data_array **)&g_beam_system_data, (s_data_array *)new_address);
}

// @address 0x2cc4c8 ?initialize_for_map@c_beam_system@@SAXXZ
void c_beam_system::initialize_for_map()
{
    data_make_valid((s_data_array *)g_beam_system_data);
    data_make_valid((s_data_array *)g_beam_location_data);
    data_make_valid((s_data_array *)g_beam_data);
    c_beam_gpu::initialize_shaders();
    data_make_valid((s_data_array *)g_beam_gpu_data);
    data_make_valid((s_data_array *)g_beam_gpu_row_data);
}

// @address 0x2cc550 beam_system_create
extern "C" long beam_system_create(unsigned char priority, long definition_index, long effect_index, unsigned char event_block_index, long event_counter, long effect_definition_index, unsigned char camera_mode)
{
    long index = -1;
    if (((s_data_array *)g_beam_system_data)->actual_count + 1 <= effect_globals->component_holdbacks[_effect_holdback_type_beam_system].holdbacks[priority].m_budget)
    {
        index = ::datum_new((s_data_array *)g_beam_system_data);
        c_beam_system *system = c_beam_system::get(index);
        system->m_age = 0.0f;
        system->m_effect_scale_a = 0.0f;
        system->m_definition_index = definition_index;
        system->m_effect_scale_b = 0.0f;
        system->m_priority = priority;
        system->m_effect_index = effect_index;
        system->m_event_block_index = event_block_index;
        system->m_event_counter = event_counter;
        system->m_first_location_index = -1;
        system->m_camera_mode = camera_mode;
        system->m_first_person_user_mask = -1;
        system->m_lod = 0;
        system->set_should_live(true);
        system->set_should_frame_advance(true);
        system->set_should_render(true);
        system->set_ever_frame_advanced(false);
        g_beam_system_last_allocation_succeeded[priority] = 1;
    }
    else
    {
        g_beam_system_last_allocation_succeeded[priority] = 0;
    }
    return index;
}

// @address 0x2cc650 ?add_beam_location@c_beam_system@@QAAJPBUreal_matrix4x3@@K@Z
long c_beam_system::add_beam_location(struct real_matrix4x3 const * matrix, unsigned long random_seed)
{
    s_data_array *systems = (s_data_array *)g_beam_system_data;
    long handle = (long)(this - (c_beam_system *)systems->data) |
        ((unsigned long)this->m_identifier << 16);
    long index = beam_location_create(this->m_priority, handle, matrix, random_seed);
    if (index != -1)
    {
        if (this->m_first_location_index == -1)
            this->m_first_location_index = index;
        else
        {
            c_beam_location *location = c_beam_location::get(this->m_first_location_index);
            if (location->m_next_sibling_index == -1)
                location->m_next_sibling_index = index;
            else
                c_beam_location::get(location->m_next_sibling_index)->add_sibling(index);
        }
    }
    return index;
}


class c_beam_states;

__forceinline const c_beam_location *c_beam::get_parent_location() const
{
    return c_beam_location::get(m_parent_location_index);
}

// @address 0x2ccbb0 ?destroy@c_beam_location@@SAXJ@Z
void c_beam_location::destroy(long datum_index)
{
    c_beam_location *location = get(datum_index);
    if (location->m_first_beam_index != -1)
        c_beam::destroy(location->m_first_beam_index);
    if (location->m_next_sibling_index != -1)
        c_beam_location::destroy(location->m_next_sibling_index);
    ::datum_delete((s_data_array *)g_beam_location_data, datum_index);
}

// @address 0x2ccc18 ?add_sibling@c_beam_location@@QAAXJ@Z
void c_beam_location::add_sibling(long sibling_index)
{
    if (m_next_sibling_index == -1)
        m_next_sibling_index = sibling_index;
    else
    {
        c_beam_location *sibling = get(m_next_sibling_index);
        sibling->add_sibling(sibling_index);
    }
}

void __tls_set_g_beam_allocator(void *new_address)
{
    data_set_new_base_address((s_data_array **)&g_beam_data, (s_data_array *)new_address);
}

static __forceinline void beams_set_uninitialized(float *value)
{
    *(unsigned long *)value = 0xffffffff;
}


// @address 0x2ccc88 ?create@c_beam@@SAJEJJK@Z
long c_beam::create(unsigned char priority, long parent_index, long definition_block_index, unsigned long random_seed)
{
    long result = -1;
    if (((s_data_array *)g_beam_data)->actual_count + 1 <= effect_globals->component_holdbacks[_effect_holdback_type_beam].holdbacks[priority].m_budget)
    {
        long index = ::datum_new((s_data_array *)g_beam_data);
        c_beam *volume = c_beam::get(index);
        volume->m_parent_location_index = parent_index;
        volume->m_next_sibling_index = -1;
        volume->m_definition_block_index = definition_block_index;
        volume->m_flags = 0;
        beams_set_uninitialized(&volume->m_uncapped_length);
        beams_set_uninitialized(&volume->m_offset);
        beams_set_uninitialized(&volume->m_profile_density);
        volume->m_random_seed_starter = random_seed;
        for (long i = 0; i < 2; ++i)
            volume->m_random_seed[i] = _real_random_range(&volume->m_random_seed_starter, 0.0f, 1.0f);
        volume->m_beam_gpu_index = c_beam_gpu::create(priority, index);
        if (volume->m_beam_gpu_index == -1)
        {
            c_beam::destroy(index);
            index = -1;
        }
        g_beam_last_allocation_succeeded[priority] = true;
        result = index;
    }
    else
    {
        g_beam_last_allocation_succeeded[priority] = false;
    }
    return result;
}

// @address 0x2cce18 ?destroy@c_beam@@SAXJ@Z
void c_beam::destroy(long datum_index)
{
    c_beam *light_volume = get(datum_index);
    if (light_volume->m_beam_gpu_index != -1)
        c_beam_gpu::destroy(light_volume->m_beam_gpu_index);
    if (light_volume->m_next_sibling_index != -1)
        c_beam::destroy(light_volume->m_next_sibling_index);
    ::datum_delete((s_data_array *)g_beam_data, datum_index);
}

struct s_function_definition;
// @address 0x8e6488 c_beam_states::x_force_used_states
extern "C" {
unsigned long c_beam_states::x_force_used_states;
}




// @address 0x2cc738 ?query_effect@c_beam_system@@QAAXM@Z
void c_beam_system::query_effect(float delta_time)
{
    if (!(delta_time <= 0.0f))
        effect_update_beam_system(this, delta_time);
    unsigned long status = effect_get_event_status(m_effect_index, m_event_block_index, m_event_counter, &m_age);
    if (status >= _event_dormant) {
        if (status != _event_dormant)
            set_should_live(false);
        else
            m_flags &= ~(FLAG(_beam_system_should_frame_advance_bit) | FLAG(_beam_system_should_render_bit));
    } else {
        m_flags |= (FLAG(_beam_system_should_frame_advance_bit) | FLAG(_beam_system_should_render_bit));
    }
}

// @address 0x2cc7b8 ?frame_advance@c_beam_system@@QAAXM@Z
void c_beam_system::frame_advance(float delta_time)
{
    c_beam_states states;
    (&states)->set_beam_system(this);
    for (long location_index = m_first_location_index; location_index != -1; )
    {
        c_beam_location *location = c_beam_location::get(location_index);
        states.set_beam_location(location);
        for (long volume_index = location->m_first_beam_index; volume_index != -1; )
        {
            c_beam *volume = c_beam::get(volume_index);
            volume->frame_advance(delta_time, &states);
            volume_index = volume->m_next_sibling_index;
        }
        location_index = location->m_next_sibling_index;
    }
    set_ever_frame_advanced(true);
}

// @address 0x2cc8c0 beam_system_submit
extern "C" void beam_system_submit(c_beam_system *system, long first_person_user_index, long pass)
{
    bool visible = true;
    long mode = system->m_camera_mode;
    bool user_bit = (system->m_first_person_user_mask & (1 << first_person_user_index)) != 0;
    if ((mode == _effect_camera_mode_first_person_only && !user_bit) || (mode == _effect_camera_mode_third_person_only && user_bit))
        visible = false;
    if (pass != _effect_pass_transparent)
        visible = false;
    if (visible)
    {
        bool first_person = user_bit && mode != _effect_camera_mode_independent;
        for (long location_index = system->m_first_location_index; location_index != -1; )
        {
            c_beam_location *location = c_beam_location::get(location_index);
            if (first_person == (location->m_flags & FLAG(c_beam_location::_first_person_bit)))
            {
                for (long volume_index = location->m_first_beam_index; volume_index != -1; )
                {
                    c_beam *volume = c_beam::get(volume_index);
                    volume->submit();
                    volume_index = volume->m_next_sibling_index;
                }
            }
            location_index = location->m_next_sibling_index;
        }
    }
}

__forceinline void c_beam_system::pulse_all(float delta_time)
{
    c_data_iterator<c_beam_system> iterator;
    iterator.begin((s_data_array *)g_beam_system_data);
    while (iterator.next())
        iterator.get_datum()->query_effect(delta_time);
}

__forceinline void c_beam_system::destroy(long datum_index)
{
    if (datum_index != -1)
    {
        c_beam_system *system = get(datum_index);
        long location_index = system->m_first_location_index;
        system->m_first_location_index = -1;
        if (location_index != -1)
            c_beam_location::destroy(location_index);
        datum_delete((s_data_array *)g_beam_system_data, datum_index);
    }
}

// @address 0x15bfa0 ?frame_advance_all@c_beam_system@@SAXM@Z
void c_beam_system::frame_advance_all(float delta_time)
{
    if (delta_time > 0.0f)
        pulse_all(delta_time);
    c_data_iterator<c_beam_system> iterator;
    iterator.begin((s_data_array *)g_beam_system_data);
    while (iterator.next())
    {
        c_beam_system *system = iterator.get_datum();
        if (!system->get_should_live())
            c_beam_system::destroy(iterator.get_index());
        else if (system->get_should_frame_advance())
            system->frame_advance(delta_time);
    }
}




// @address 0x2cca08 beam_location_create
extern "C" long beam_location_create(unsigned char priority, unsigned long parent_index, const real_matrix4x3 *matrix, unsigned long random_seed)
{
    long index = -1;
    if (((s_data_array *)g_beam_location_data)->actual_count + 1 <= effect_globals->component_holdbacks[_effect_holdback_type_beam_location].holdbacks[priority].m_budget)
    {
        index = ::datum_new((s_data_array *)g_beam_location_data);
        c_beam_location *location = c_beam_location::get(index);
        location->m_next_sibling_index = -1;
        location->m_parent_system_index = parent_index;
        location->m_first_beam_index = -1;
        location->m_origin = matrix->position;
        location->m_direction = matrix->forward;
        c_beam_system *system = c_beam_system::get(parent_index);
        c_beam_system_definition *block = TAG_GET('beam', c_beam_system_definition, system->m_definition_index);
        c_beam *previous = 0;
        for (long definition_index = 0; definition_index < block->m_beams.count; definition_index++)
        {
            long beam_index = c_beam::create(priority, index, definition_index, random_seed);
            if (beam_index != -1)
            {
                if (previous)
                    previous->m_next_sibling_index = beam_index;
                else
                    location->m_first_beam_index = beam_index;
                previous = c_beam::get(beam_index);
            }
        }
        g_beam_location_last_allocation_succeeded[priority] = true;
    }
    else
    {
        g_beam_location_last_allocation_succeeded[priority] = false;
    }
    return index;
}

// @address 0x2cce78 ?frame_advance@c_beam@@QAAXMPAVc_beam_states@@@Z
void c_beam::frame_advance(float delta_time, c_beam_states *beam_states)
{
    beam_states->set_beam(this);
    const c_beam_definition *definition = get_definition();
    definition->evaluate_length_if_not_constant_over_time(beam_states, &m_uncapped_length);
    definition->evaluate_offset_if_not_constant_over_time(beam_states, &m_offset);
    definition->evaluate_profile_density_if_not_constant_over_time(beam_states, &m_profile_density);
    float length = c_beam_location::get(m_parent_location_index)->m_length_cap;
    if (length == 0.0f || length > m_uncapped_length)
        length = m_uncapped_length;
    m_capped_length = length;
}


static __forceinline __vector4 visibility_test_set(float x, float y, float z, float w)
{
    __vector4 xyzw = __lvlx(&x, 0);
    __vector4 yv = __lvlx(&y, 0);
    __vector4 zw = __lvlx(&z, 0);
    __vector4 wv = __lvlx(&w, 0);
    xyzw = __vrlimi(xyzw, yv, 4, 3);
    zw = __vrlimi(zw, wv, 4, 3);
    xyzw = __vrlimi(xyzw, zw, 3, 2);
    return xyzw;
}

static __forceinline __vector4 visibility_test_replicate(float value)
{
    __vector4 result = __lvlx(&value, 0);
    return __vspltw(result, 0);
}

// @address 0x166da0 visibility_volume_test_sphere_planes
#ifdef HALO3_64BIT
__attribute__((used))
#endif
extern "C" inline long visibility_volume_test_sphere_planes(const __vector4 *planes, const real_point3d *center, float radius)
{
#if !defined(_XBOX) || defined(__clang__)
    // The VMX scalar loads can read a reused stack slot on ARM64. Keep the
    // homogeneous coordinate at 1 so plane offsets are independent of radius.
    const __vector4 c = {{center->x, center->y, center->z, 1.0f}};
    const __vector4 r = {{radius, radius, radius, radius}};
#else
    __vector4 c = visibility_test_set(center->x, center->y, center->z, 1.0f);
    __vector4 r = visibility_test_replicate(radius);
#endif
    return visibility_volume_test_sphere_vmx(c, r, planes[0], planes[1], planes[2], planes[3], planes[4], planes[5]);
}


// @address 0xa09f50 g_visibility_globals

static __forceinline c_visibility_collection *beams_get_global_camera_collection()
{
    return (c_visibility_collection *)&g_visibility_globals.collection_input;
}

// @address 0x2ccff8 ?render_callback@c_beam@@CAXPBXJ@Z
void c_beam::render_callback(const void *user_data, long user_context)
{
    static_cast<const c_beam *>(user_data)->render();
}

// @address 0x2cd128 ?submit@c_beam@@QBAXXZ
void c_beam::submit() const
{
    const c_beam_location *location = c_beam_location::get(m_parent_location_index);
    if (visibility_volume_test_sphere_planes(
        beams_get_global_camera_collection()->get_region()->projections[0].volume.vector_planes,
        location->get_origin(), get_capped_length())) {
        e_transparent_sort_layer sort_layer = (e_transparent_sort_layer)get_definition()->get_shader()->get_sort_layer();
        c_transparency_renderer::add_element(location->get_origin(), 0, 0.0f, sort_layer, render_callback, this, -1, 0.0f);
    }
}

// @address 0x2cc1b8 ?evaluate@?$c_editable_property@Vc_beam_states@@@@QBAMPBVc_beam_states@@@Z
float c_editable_property<c_beam_states>::evaluate(const c_beam_states *states) const
{
    return c_editable_property_base::evaluate(states);
}



// @address 0x2cd228 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_system_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<> void *t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_system_allocator>::allocate(unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}

// @address 0x2cd2c8 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_system_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_system_allocator>::deallocate(void *memory)
{
    g_beam_system_data = 0;
    restricted_region_free_member(k_game_state_render_region, m_member_index);
}

// @address 0x2cd2e8 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_location_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<> void *t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_location_allocator>::allocate(unsigned int size, const char *name)
{
    m_member_index = beams_restricted_region_add_member(name, "", size, 0,
        __tls_set_g_beam_location_allocator, (s_data_array **)&g_beam_location_data);
    m_thread_id = get_current_thread_index();
    return restricted_region_get_member_address(k_game_state_render_region, m_member_index);
}

// @address 0x2cd388 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_location_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_location_allocator>::deallocate(void *memory)
{
    g_beam_location_data = 0;
    restricted_region_free_member(k_game_state_render_region, m_member_index);
}

// @address 0x2cd3a8 ?allocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_allocator@@YAXPAX@Z@@UAAPAXIPBD@Z
template<> void *t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_allocator>::allocate(unsigned int size, const char *name)
{
    m_member_index = beams_restricted_region_add_member(name, "", size, 0,
        __tls_set_g_beam_allocator, (s_data_array **)&g_beam_data);
    m_thread_id = get_current_thread_index();
    return restricted_region_get_member_address(k_game_state_render_region, m_member_index);
}

// @address 0x2cd448 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_beam_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region,
    static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_beam_allocator>::deallocate(void *memory)
{
    g_beam_data = 0;
    restricted_region_free_member(k_game_state_render_region, m_member_index);
}

// @address 0x2cd000 ?render@c_beam@@QBAXXZ
void c_beam::render() const
{
    c_beam_states states;
    states.set_beam_system(get_parent_location()->get_parent_system());
    states.set_beam_location(get_parent_location());
    states.set_beam(this);
    const c_beam_gpu *gpu = c_beam_gpu::get(m_beam_gpu_index);
    gpu->render(&states);
}

// @address 0xfa350 ?evaluate_scalar@c_function_definition@@QBAMMM@Z


t_light_volume_location_allocator g_light_volume_location_allocator;
t_light_volume_allocator g_light_volume_allocator;
t_beam_system_allocator g_beam_system_allocator;
t_beam_location_allocator g_beam_location_allocator;
t_beam_allocator g_beam_allocator;

