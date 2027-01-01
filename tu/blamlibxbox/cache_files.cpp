// blamlibxbox/cache_files.obj: from the records 0x82308 0x87af0 0xf17b8 0x1a0e60 0x1a1060 0x1a10b0 0x1a11d0 0x1a17e8 0x1a18d0 0x1a1948 0x1a19d0 0x1a1a30 0x1a1b68 0x1a1c60 0x1a1cf0 0x1f04d8 0x1f5de0 0x1f5e98 0x219bc0 0x2af458
// @flags /TP /O2 /Oc
#include "game/game_engine_waypoint_constants.h"
// @address 0x91e90 cache_files_get_file_status
// @address 0x92308 ?print@?$c_static_string@$0BAA@@@QAAPBDPBDZZ
#include "cache/cached_map_file_read.h"
#include "tag_files/tag_groups.h"
#include "game/game_globals.h"
#include "main/global_preferences_scope_lock.h"
#include "multithreading/thread_tls.h"
#include "cseries/crt_xdk.h"
#include <ppcintrinsics.h>
#include "cache/cache_file_globals.h"
#include "cache/cache_file_memory_region.h"
#include "cache/cache_file_progress_types.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/security_functions.h"

#include "main/main.h"
#include "main/loading.h"
#include "cseries/async.h"
#include "networking/session/network_session_parameters.h"
#include "cache/cache_file_allocation_range_types.h"
#include "cache/cache_file_ancestor_list_types.h"
#include "multithreading/threads.h"
#include "cache/cache_file_runtime_globals.h"
#include "cache/cache_file_byte_swap.h"
#include "cache/cache_file_mods.h"
#include "cseries/async_block.h"
#include "cseries/xdk_memory.h"
#include "cseries/pointer_utilities.h"
#include "rasterizer/rasterizer_device_globals.h"
#include "memory/physical_memory_map.h"
#include "scenario/scenario_tag.h"
#include "rasterizer/rasterizer_global_definitions.h"
#include "main/game_preferences_types.h"
#include "main/global_preferences_scope_lock_inlines.h"
#include "main/game_preferences_inlines.h"
#include "text/text_group.h"

#include "cache/security_signature.h"
#include "shell/shell_build.h"
// @address 0x8c3f05 g_utility_drive_mounted
#include "shell/utility_drive.h"
#include "tag_files/tag_resource_internals_types.h"
#include "networking/online/voice_observer_constants.h"


#include "saved_games/game_state_xenon_types.h"
#include "cache/cache_files_windows_paths.h"
#include "multithreading/synchronized_value.h"
#include "xbox/system_time.h"
#include "main/loading_progress.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_globals_reference_types.h"
#include "sound/sound_cache_file_definitions.h"
#include "objects/object_definitions.h"
#include "cache/physical_memory_map.h"
#include "networking/session/network_session_interface_globals_types.h"
#include "multithreading/registered_thread_types.h"

// @address 0x11bcb74 g_maps_directory
const char *g_maps_directory;

// @address 0x7f0f8c ?global_tag_instances@@3PBUcache_file_tag_instance@@B
const cache_file_tag_instance *global_tag_instances;
// @address 0x967fb0 ?g_cache_file_globals@@3Us_cache_file_globals@@A
s_cache_file_globals g_cache_file_globals;

struct s_memory_region_information {
    const void *base_address;
    long size;
};
// 0xf17b8

#include "cache/tag_resource_page_table.h"
#include "cache/cache_file_tag_resource_runtime_interface.h"
#include "cache/tag_resource_cache_new.h"
#include "cache/geometry_globals.h"




struct s_exposed_variable {
    unsigned long m_id;
    const void *m_address;

    __forceinline s_exposed_variable() : m_id(0), m_address(0) {}
    static __forceinline s_exposed_variable *get_global_array() { return x_global_array; }
private:
    static s_exposed_variable x_global_array[256];
};

struct s_cache_file_security_globals {
    s_cache_file_header clean_header;
    bool hashes_valid;
    long hash_sizes[3];
    void *hash_addresses[3];
    s_network_http_request_hash hashes[3];
    unsigned char hash_working_memory[0x400];
    s_network_http_request_hash hash_of_hashes;
    unsigned char rsa_signature[256];
};
#if defined(_M_PPCBE) || defined(_XBOX)
typedef char cache_files_size_security_globals[(sizeof(void *) != 4 || (sizeof(s_cache_file_security_globals) == 0x3570)) ? 1 : -1];
typedef char cache_files_offset_hashes[(sizeof(void *) != 4 || (offsetof(s_cache_file_security_globals, hashes) == 0x301c)) ? 1 : -1];
#endif

static __forceinline const s_cache_file_tag_group *tag_instance_get_group(const cache_file_tag_instance *instance)
{
    const s_cache_file_tag_group *group = &g_cache_file_globals.tags_header->groups[instance->group_index];
    return group;
}
static __forceinline const cache_file_tag_instance *tag_instance_try_and_get(long tag_index)
{
    short salt = (short)(tag_index >> 16);
    short index = (short)tag_index;
    const cache_file_tag_instance *instance = 0;
    if ((unsigned long)index < (unsigned long)g_cache_file_globals.tags_header->instance_count &&
        salt == (short)global_tag_instances[index].tag_index_datum_header)
        instance = &global_tag_instances[index];
    return instance;
}
template<long k_maximum_count>
const char *c_static_string<k_maximum_count>::print(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    _vsnprintf(m_string, k_maximum_count - 1, format, args);
    m_string[k_maximum_count - 1] = 0;
    return m_string;
}
template const char *c_static_string<256>::print(const char *format, ...);
void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index)
{
    const cache_file_tag_instance *instance = tag_instance_try_and_get(tag_index);
    void *result = 0;
    if (instance)
    {
        const s_cache_file_tag_group *group = tag_instance_get_group(instance);
        if (group->group_tags[0] == expected_group_tag || group->group_tags[1] == expected_group_tag || group->group_tags[2] == expected_group_tag)
            result = instance->definition;
    }
    return result;
}

// @address 0x101680 tag_group_get_min_ancestor_depth
extern "C" int tag_group_get_min_ancestor_depth(int initial_group_tag, s_cache_file_ancestor_list ancestors)
{
    int best = 0x7fffffff;
    for (long i = 0; i < ancestors.count; ++i)
    {
        int depth = tag_group_get_ancestor_depth(initial_group_tag, ancestors.tags[i]);
        if (depth <= best)
            best = depth;
    }
    return best;
}

// @address 0x1b18f8 cache_file_compare_digests
extern "C" int cache_file_compare_digests(const unsigned char *a, unsigned int size, const unsigned char *b, unsigned char full)
{
    int result = 0;
    if (size == 60) {
        int difference;
        if (full)
            difference = memcmp(a, b, size);
        else
            difference = memcmp(a + size - sizeof(s_network_http_request_hash),
                b + size - sizeof(s_network_http_request_hash), sizeof(s_network_http_request_hash));
        if (difference == 0)
            result = 1;
    }
    return result;
}
static __forceinline bool cache_files_range_contains(const cache_file_allocation_range *range, unsigned int address)
{
    return address >= (unsigned int)range->start && address <= (unsigned int)(range->start + range->size);
}
// @address 0x1b19e0 cache_file_is_tag_address
extern "C" unsigned char cache_file_is_tag_address(unsigned int address)
{
    int result;
    if (cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_patched_tags], address) ||
        cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_language_read_only], address) ||
        cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_language_read_write], address) ||
        cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_read_write], address) ||
        cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_write_combined], address) ||
        cache_files_range_contains(&g_cache_file_globals.header.ranges[_cache_file_allocation_read_only], address))
        result = 1;
    else
        result = 0;
    return (unsigned char)result;
}

static __forceinline long tag_instance_get_tag_index(const cache_file_tag_instance *instance, long index)
{
    return index | ((long)instance->tag_index_datum_header << 16);
}
// match: 0x1b1b18: iterator cannot alias the tag globals, so instance_count stays hoisted in r31 across the next_index++ store
long tag_iterator_next(tag_iterator *__restrict iterator)
{
    long result = -1;
    while (iterator->absolute_index < g_cache_file_globals.tags_header->instance_count) {
        long index = iterator->absolute_index;
        const cache_file_tag_instance *instance = &global_tag_instances[index];
        iterator->absolute_index++;
        if (instance && instance->tag_index_datum_header != 0xffff && instance->group_index != -1) {
            bool group_matches;
            if (iterator->key_group_tag == 0xffffffff)
                group_matches = true;
            else {
                const s_cache_file_tag_group *group = tag_instance_get_group(instance);
                group_matches = iterator->key_group_tag == group->group_tags[0] ||
                    iterator->key_group_tag == group->group_tags[1] ||
                    iterator->key_group_tag == group->group_tags[2];
            }
            if (group_matches) {
                long tag_index = tag_instance_get_tag_index(instance, index);
                iterator->index = tag_index;
                result = tag_index;
                break;
            }
        }
    }
    return result;
}

// @address 0x74f77f ?cache_files_enable_memory_protection@@3_NA
bool cache_files_enable_memory_protection = true;

// @address 0x22a708 cache_file_try_and_get_memory_region
extern "C" bool cache_file_try_and_get_memory_region(s_memory_region_information *information)
{
    bool result = false;
    if (cache_files_enable_memory_protection)
    {
        information->base_address = cache_file_globals_get_tag_cache_base_address();
        information->size = cache_files_get_total_tags_size();
        result = true;
    }
    return result;
}

static __forceinline long cache_files_find_group(const s_cache_file_tags_header *header, unsigned long group_tag)
{
    const s_cache_file_tag_group *base = header->groups;
    long count = header->group_count;
    while (count)
    {
        const s_cache_file_tag_group *group = base + (count >> 1);
        long difference = group_tag - group->group_tags[0];
        if (!difference)
            return group - header->groups;
        if (difference > 0)
        {
            base = group + 1;
            --count;
        }
        count >>= 1;
    }
    return -1;
}

static __forceinline unsigned long cache_files_parent_group(unsigned long group_tag)
{
    unsigned long parent_group = 0xffffffff;
    const s_cache_file_tags_header *header = g_cache_file_globals.tags_header;
    if (header)
    {
        long index = cache_files_find_group(header, group_tag);
        if (index != -1)
        {
            const s_cache_file_tag_group *group = &header->groups[index];
            if (group)
                parent_group = group->group_tags[1];
        }
    }
    return parent_group;
}

// match: 0x1b1880 0x1a19d0: `inline` lets link-time code generation expand this lookup into those two small
// callers; scenario_tags_load calls the out-of-line copy
// @address 0x1b0fd0 cache_file_get_security_globals
extern "C" inline s_cache_file_security_globals *cache_file_get_security_globals(void)
{
    const void *section_address = 0;
    unsigned long section_size = 0;
    security_get_working_memory(_secure_memory_region_cache_files, &section_address, &section_size);
    if (section_size >= sizeof(s_cache_file_security_globals))
        return (s_cache_file_security_globals *)section_address;
    return 0;
}
// @address 0x1b1880 cache_file_get_content_signature
extern "C" unsigned char cache_file_get_content_signature(unsigned long *out_signature_size, const void **out_signature)
{
    s_cache_file_security_globals *security_globals = cache_file_get_security_globals();
    bool has_map_digest = false;
    if (security_globals && security_globals->hashes_valid)
    {
        has_map_digest = true;
        *out_signature_size = sizeof(security_globals->hashes);
        *out_signature = security_globals->hashes;
    }
    return has_map_digest;
}
// @address 0x1b1980 cache_file_invalidate_signature
extern "C" void cache_file_invalidate_signature(void)
{
    s_cache_file_security_globals *security_globals = cache_file_get_security_globals();
    if (security_globals)
        memset(security_globals, 0, sizeof(*security_globals));
}
static __forceinline void cache_files_dispose_all_tags(s_cache_file_tags_header *header)
{
    long tag_index = 0;
    global_tag_instances = 0;
    if (header->interop_fixup_count > 0)
    {
        long entry_offset = 0;
        do
        {
            s_cache_file_tag_interop_type_fixup *entry = (s_cache_file_tag_interop_type_fixup *)((char *)header->interop_fixups + entry_offset);
            const s_tag_resource_interop_type *type = k_tag_resource_interop_types[entry->cache_file_interop_type];
            if (type->teardown != 0)
            {
                type->teardown((s_tag_interop *)entry->interop);
                header = g_cache_file_globals.tags_header;
            }
            tag_index++;
            entry_offset += 8;
        } while (tag_index < header->interop_fixup_count);
    }
}
#if !defined(_XBOX) || defined(__clang__)
// The physical stage owns the tag bytes. Drop all published aliases before
// releasing auxiliary storage, including on a load that never reached fixup.
static void cache_files_release_tag_storage()
{
    const void *owner = g_cache_file_globals.tag_cache_base_address;
    g_cache_file_globals.tags_loaded = false;
    g_cache_file_globals.tags_header = 0;
    g_cache_file_globals.tag_cache_base_address = 0;
    global_tag_instances = 0;
    global_scenario_index = -1;
    global_scenario_game_globals_index = -1;
    global_scenario = 0;
    global_game_globals = 0;
    s_exposed_variable::get_global_array()[1].m_address = 0;
    s_exposed_variable::get_global_array()[1].m_id = 0;
    g_exposed_variable_list = 0;
    port_cache_release_tags(owner);
}
#endif

// @address 0x1b1798 scenario_tags_unload
extern "C" void scenario_tags_unload(void)
{
    if (cache_file_table_of_contents.open_map_file_index != -1)
    {
        cache_file_block_until_not_busy();
        cache_file_table_of_contents.open_map_file_index = -1;
    }
    cache_file_invalidate_signature();
    g_cache_file_globals.tags_loaded = false;
#if !defined(_XBOX) || defined(__clang__)
    if (g_cache_file_globals.tags_header)
        cache_files_dispose_all_tags(g_cache_file_globals.tags_header);
    cache_files_release_tag_storage();
#else
    cache_files_dispose_all_tags(g_cache_file_globals.tags_header);
    g_cache_file_globals.tag_cache_base_address = 0;
#endif
    memset(&g_cache_file_globals.header, 0, sizeof(g_cache_file_globals.header));
    g_cache_file_globals.tags_header = 0;
}
// @address 0x2c4d30 tag_group_get_ancestor_depth
extern "C" int tag_group_get_ancestor_depth(int initial_group_tag, unsigned int ancestor_group_tag)
{
    long result = 0x7fffffff;
    unsigned long group_tag = initial_group_tag;
    long depth = 0;
    while (group_tag != -1)
    {
        if ((unsigned long)group_tag == ancestor_group_tag)
        {
            result = depth;
            break;
        }
        ++depth;
        group_tag = cache_files_parent_group(group_tag);
    }
    return result;
}

static __forceinline bool cache_files_paths_equal(const char *a, const char *b)
{
    c_static_string<256> first;
    canonicalize_map_path(a, &first);
    c_static_string<256> second;
    canonicalize_map_path(b, &second);
    return strncmp(first.m_string, second.m_string, 256) == 0;
}
// @address 0x1b1ca0 ?cache_file_map_progress_helper@@YAMW4e_scenario_type@@PBDW4e_cache_file_progress_type@@@Z
float cache_file_map_progress_helper(e_scenario_type scenario_type, const char *map_name, e_cache_file_progress_type progress_type)
{
    float map_weight = 100.0f;
    float completed = 0.0f;
    float total = 0.0f;
    long status = cache_files_get_file_status(map_name);
    float map_progress = cache_files_individual_map_progress(map_name);
    float menu_progress = cache_files_individual_map_progress("levels\\ui\\mainmenu\\mainmenu");
    float multiplayer_progress = cache_files_individual_map_progress("levels\\shared\\shared\\shared");
    float campaign_progress = cache_files_individual_map_progress("levels\\shared\\shared\\campaign");
    bool introduction = cache_files_paths_equal(map_name, "levels\\solo\\005_intro\\005_intro");
    if (introduction)
    {
        scenario_type = _scenario_type_multiplayer;
        map_weight = 100.0f;
    }
    else if (scenario_type == _scenario_type_solo)
        map_weight = 280.0f;
    else if (scenario_type == _scenario_type_multiplayer)
        map_weight = 100.0f;
    long menu_status = cache_files_get_file_status("levels\\ui\\mainmenu\\mainmenu");
    long multiplayer_status = cache_files_get_file_status("levels\\shared\\shared\\shared");
    long campaign_status = cache_files_get_file_status("levels\\shared\\shared\\campaign");
    if (menu_status == _cache_file_failed_to_load) menu_progress = 1.0f;
    if (multiplayer_status == _cache_file_failed_to_load) multiplayer_progress = 1.0f;
    if (campaign_status == _cache_file_failed_to_load) campaign_progress = 1.0f;
    if (introduction) campaign_progress = 1.0f;
    total = 0.0f;
    switch (scenario_type)
    {
    case _scenario_type_solo:
        total = global_invalid_dead_point.z;
        completed = campaign_progress * total;
    case _scenario_type_multiplayer:
    case _scenario_type_single_player_shared:
        total += 200.0f;
        completed = multiplayer_progress * 200.0f + completed;
    case _scenario_type_multiplayer_shared:
        total += 80.0f;
        completed = menu_progress * 80.0f + completed;
    case _scenario_type_main_menu:
        total += map_weight;
        completed = map_progress * map_weight + completed;
    }
    if (total >= 0.0f)
    {
        switch (progress_type)
        {
        case _cache_file_progress_completed:
            completed = completed / total;
            break;
        case _cache_file_megabytes_remaining:
            completed = total - completed;
            break;
        default:
            // match: 0x1b1ca0: unreachable hint omits dead branch check
            __assume(0);
        }
    }
    else
    {
        completed = 1.0f;
    }
    if (progress_type == _cache_file_progress_completed)
        completed = ((completed > 0.0f ? completed : 0.0f) < 1.0f) ? (completed > 0.0f ? completed : 0.0f) : 1.0f;
    if (status == _cache_file_failed_to_load)
        completed = 0.0f;
    return completed;
}

class c_tag_resource_page_table;
// @address 0x8c3f07 g_cache_files_globals
// @address 0x2009a0 main_load_map_loading_progress
extern "C" float main_load_map_loading_progress(int scenario_type, short campaign_insertion_point_index, const char *map_name)
{
    float map_progress = cache_file_map_progress_helper((e_scenario_type)scenario_type, map_name, _cache_file_progress_completed);
    float result = 0.0f;
    long status = main_load_map_status_with_insertion_point(-1, map_name);
    if ((unsigned long)status >= _map_load_status_loaded_but_not_prefetched)
    {
        if ((unsigned long)status >= _map_load_status_failed_to_load)
        {
            result = 1.0f;
        }
        else
        {
            c_cache_file_tag_resource_runtime_manager *manager = g_resource_runtime_manager.m_live_object;
            if (manager != 0 && manager->m_cache_file_resource_gestalt_index != -1)
            {
                c_static_string<256> name;
                canonicalize_map_path(map_name, &name);
                if (!manager->m_dirty_prefetch_map_state && strncmp(manager->m_prefetching_state.active_prefetch.map_name.m_string, name.m_string, 256) == 0)
                {
                    if (campaign_insertion_point_index == -1 || manager->m_prefetching_state.active_prefetch.insertion_point_index == campaign_insertion_point_index)
                        result = tag_resource_page_table_prefetch_paging_progress(&manager->m_threaded_tag_resource_cache.m_cache_page_table);
                }
            }
        }
    }
    bool unlimited = CACHE_FILES_OVERRIDE || (CACHE_FILES_ENABLED && !g_utility_drive_mounted);
    if (unlimited)
        return result;
    return (result + map_progress) * 0.5f;
}

// @address 0x206440 cache_file_builder_security_clean_header
extern "C" void cache_file_builder_security_clean_header(s_cache_file_header *out_header)
{
    out_header->content_hash_mask = 0;
    out_header->signature_marker = 0;
    memset(&out_header->digest, 0, sizeof(out_header->digest));
    memset(out_header->signature, 0, sizeof(out_header->signature));
    memset(out_header->path, 0, sizeof(out_header->path));
    memset(&out_header->slot_modification_date, 0, sizeof(out_header->slot_modification_date));
    memset(out_header->creation_date, 0, sizeof(out_header->creation_date));
    memset(out_header->shared_creation_date, 0, sizeof(out_header->shared_creation_date));
    out_header->trailing_fields[0] = 0;
    out_header->trailing_fields[1] = 0;
    out_header->trailing_fields[2] = 0;
    out_header->trailing_fields[3] = 0;
}
// @address 0x1b1020 cache_files_verify_header_rsa_signature
extern "C" unsigned char cache_files_verify_header_rsa_signature(const s_cache_file_header *header)
{
    bool result = false;
    if (header->header_signature == k_cache_file_header_signature && header->footer_signature == k_cache_file_footer_signature)
    {
        s_cache_file_header copy;
        cache_file_header_construct(&copy);
        memcpy(&copy, header, sizeof(copy));
        cache_file_builder_security_clean_header(&copy);
        cache_file_header_to_disk(&copy);
        const s_cache_file_digest *expected = &header->digest;
        if (security_validate_hash(&copy, sizeof(copy), true, &expected->hashes[0], 0))
        {
            s_network_http_request_hash hash;
            security_calculate_hash((const char *)expected, 60, true, &hash);
            unsigned char signature[256];
            memcpy(signature, header->signature, sizeof(signature));
            if (security_rsa_compute_and_verify_signature(&hash, signature) != 0)
                result = true;
        }
    }
    return result;
}

static __forceinline void cache_files_async_yield_until_done(c_synchronized_long *done, bool with_spinner, bool with_idle, int file, long line)
{
    internal_async_yield_until_done(done, simple_yield_function, with_spinner, with_idle, file, line);
}

// @address 0x1b1c10 ?cache_file_blocking_read@@YA_NJJJPAX@Z
bool cache_file_blocking_read(long section, long offset, long size, void *buffer)
{
    c_synchronized_long done(0);
    c_synchronized_long size_read(0);
    bool success = false;
#if !defined(_XBOX) || defined(__clang__)
    // A missing section or rejected submission has no worker to signal done.
    if (cache_file_read_ex(section, offset, size, buffer, &size_read, &done, _async_category_cache_misc, _async_priority_blocking_generic) == -1)
        return false;
#else
    cache_file_read_ex(section, offset, size, buffer, &size_read, &done, 2, 9);
#endif
    cache_files_async_yield_until_done(&done, false, true, 1, 0);
    if (size_read.peek() == size)
        success = true;
    return success;
}

// @address 0x206388 cache_file_get_maximum_size
extern "C" unsigned long cache_file_get_maximum_size(unsigned long mode)
{
    unsigned long size = 0;
    switch (mode)
    {
    case _scenario_type_multiplayer:
        size = 0x9600000;
        break;
    case _scenario_type_solo:
        size = 0x1f400000;
        break;
    case _scenario_type_main_menu:
        size = 0x4100000;
        break;
    case _scenario_type_multiplayer_shared:
        size = 0xbe00000;
        break;
    case _scenario_type_single_player_shared:
        size = 0x22600000;
        break;
    }
#if !defined(_XBOX) || defined(__clang__)
    // Direct I/O alone must not relax the normal retail map size limits.
    return port_config_modded_maps() ? 0x7fffffff : size;
#else
    unsigned char unlimited;
    if (CACHE_FILES_OVERRIDE == 0 && (CACHE_FILES_ENABLED == 0 || g_utility_drive_mounted != 0))
        unlimited = 0;
    else
        unlimited = 1;
    if (unlimited == 0)
        return size;
    return 0x7fffffff;
#endif
}

// @address 0x76b8a0 g_cache_tag_memory_base
// @address 0x76b8a4 g_cache_tag_memory_end
extern "C" {
long g_cache_tag_memory_base = -0x60000000;
long g_cache_tag_memory_end = -0x40400000;
}
// @address 0x1b0dd0 ?cache_file_header_verify@@YA_NPBUs_cache_file_header@@PBD_N@Z
bool cache_file_header_verify(const s_cache_file_header *game_state_header, const char *file_name, bool p2)
{
    c_static_string<256> message;
    bool result = false;
    unsigned __int64 file_time[2];
    long maximum_size;
    unsigned long tag_memory_size;
    unsigned long tag_memory_base;
    unsigned long tag_memory_end;

    GetSystemTimeAsFileTime(file_time);
    if (game_state_header->version != k_cache_file_version)
        message.print("is an old version (%d, should be %d)", game_state_header->version, k_cache_file_version);
    else if (game_state_header->header_signature != k_cache_file_header_signature)
        message.print("does not have a valid header signature (is %08x, should be %08x)", game_state_header->header_signature, k_cache_file_header_signature);
    else if (game_state_header->footer_signature != k_cache_file_footer_signature)
        message.print("does not have a valid footer signature (is %08x, should be %08x)", game_state_header->footer_signature, k_cache_file_footer_signature);
    else if (game_state_header->xdk_version != 0x17f4)
        message.print("mismatch in xdk versions (cache file is %d, code is %d)", game_state_header->xdk_version, 0x17f4);
    else if ((tag_memory_size = game_state_header->total_tags_size) <= (unsigned long)(g_cache_tag_memory_end - g_cache_tag_memory_base))
    {
        do
        {
            if (tag_memory_size != 0)
            {
                tag_memory_base = game_state_header->expected_base_address;
                tag_memory_end = tag_memory_size + tag_memory_base;
                if (tag_memory_end != (unsigned long)g_cache_tag_memory_end)
                {
                    message.print("tag memory address invalid (cache file is %p-%p, code is %p-%p)",
                        tag_memory_base, tag_memory_end, g_cache_tag_memory_base, g_cache_tag_memory_end);
                    break;
                }
            }
            if (game_state_header->size >= 0 && game_state_header->size <= 0x7fffffff)
            {
                if (game_state_header->scenario_type >= 0 && game_state_header->scenario_type < _scenario_type_sounds_shared)
                {
                    maximum_size = (long)cache_file_get_maximum_size(game_state_header->scenario_type);
                    if (game_state_header->size > maximum_size)
                        message.print("was too large for its scenario type (%d, should be within [0, %d])", game_state_header->size, maximum_size);
#if !defined(_XBOX) || defined(__clang__)
                    else if (port_config_modded_maps())
                    {
                        // Assembly updates the body XOR at 0x2c4, which also changes the
                        // salted header digest. scenario_tags_load hashes the edited bytes.
                        const char *reason = cache_file_mod_layout_error(*game_state_header);
                        if (reason)
                            message.print("%s", reason);
                        else
                            result = true;
                    }
#endif
                    else if (strlen(game_state_header->name) >= 32)
                        message.print("had a corrupt name");
                    else if ((unsigned char)cache_files_verify_header_rsa_signature(game_state_header) == 0)
                        message.print("failed actual validation");
                    else
                        result = true;
                }
                else
                    message.print("had an invalid scenario type (%d, should be within [0, %d))", game_state_header->scenario_type, 5);
            }
            else
                message.print("had a size out of range for any cache file (%d, should be within [0, %d])", game_state_header->size, 0x7fffffff);
        } while (0);
    }
    else
        message.print("tag memory size invalid (%d, should be within [0, %d]", tag_memory_size, g_cache_tag_memory_end - g_cache_tag_memory_base);
#if !defined(_XBOX) || defined(__clang__)
    if (!result && port_config_modded_maps())
        cache_file_mod_log(file_name, message.get_string());
#endif
    return result;
}

// ---- 0x1a11d0 scenario_tags_load ----
enum memory_stage;

extern "C" {
struct _XHASH_STATE;
typedef _XHASH_STATE XHASH_STATE;
}
class c_interlocked_long;
// @address 0x8e4a0c ?g_exposed_variable_list@@3PAUs_exposed_variable@@A
s_exposed_variable *g_exposed_variable_list = 0;
// @address 0x8e6724 c_rasterizer::g_max_vs_gprs
// @address 0x8e6728 c_rasterizer::g_max_ps_gprs
static __forceinline s_cache_file_header *cache_file_globals_get_header()
{
    return &g_cache_file_globals.header;
}
static __forceinline const cache_file_tag_instance *tag_header_get_instances(const s_cache_file_tags_header *header)
{
    return header->instances;
}
static __forceinline long cache_file_round_up_read_size(long size)
{
    long rounded_size = size;
    if ((size & 0xfff) != 0)
        rounded_size = (size | 0xfff) + 1;
    return rounded_size;
}
static __forceinline bool loading_basic_progress_enabled()
{
    return loading_globals.visible;
}
static __forceinline void loading_basic_progress_phase_begin(long phase, unsigned int bytes_remaining)
{
    if (loading_basic_progress_enabled()) {
        loading_globals.stage = phase;
        loading_basic_progress_update_size(bytes_remaining);
    }
}
static __forceinline void loading_basic_progress_phase_end()
{
    if (loading_basic_progress_enabled()) {
        loading_basic_progress_update_size(0);
        loading_globals.stage = -1;
    }
}
static __forceinline bool cache_file_header_verify_and_version(const s_cache_file_header *header, const char *name, bool fatal)
{
    bool valid = false;
#if !defined(_XBOX) || defined(__clang__)
    if (port_config_modded_maps())
    {
        if (!cache_file_header_verify(header, name, fatal))
            return false;
        if (!header->tracked || !shell_build_string_is_compatible(header->build_number))
        {
            cache_file_mod_log(name, "untracked or incompatible cache build");
            return false;
        }
        const unsigned int table = address_from_pointer((s_cache_file_tags_header *)header->tags_header);
        if (!cache_file_mod_table_in_range(*header, table))
        {
            cache_file_mod_log(name, "tag table outside the allocated section");
            return false;
        }
        return true;
    }
#endif
    if (cache_file_header_verify(header, name, fatal)
        && header->tracked
        && shell_build_string_is_compatible(header->build_number) != 0)
        valid = true;
    return valid;
}
static __forceinline void global_preferences_invalidate_maps()
{
    bool skip = g_thread_system_initialized.peek() == 0 || get_current_thread_index() == k_thread_async_io;
    if (!skip) {
        c_global_preferences_scope_lock lock;
        s_global_preferences_internals_type *preferences = global_preferences_thread_storage();
        preferences->current.data.build_number = 0;
        preferences->dirty = true;
    }
}
static __forceinline void cache_file_close()
{
    if (cache_file_table_of_contents.open_map_file_index != -1) {
        cache_file_block_until_not_busy();
        cache_file_table_of_contents.open_map_file_index = -1;
    }
}
// @address 0x2069e8 scenario_tags_apply_sound_fixes
// guessed name: TU2 patches the loaded sound tags in place. Sound classes 1/3/4/15 get a fixed -10/-9 dB
// gain scale; on multiplayer scenarios class 16 becomes a short-range copy of class 42 and the melee
// sound of player representations 2 and 3 moves from class 42 to class 16.
static void scenario_tags_apply_sound_fixes(long game_globals_index, long scenario_index)
{
    if (game_globals_index == -1)
        return;
    s_game_globals *game_globals = (s_game_globals *)tag_get('matg', game_globals_index);
    if (!game_globals || game_globals->sound_globals.count() == 0 || !game_globals->sound_globals.address)
        return;
    sound_classes *classes_tag = (sound_classes *)tag_get('sncl', game_globals->sound_globals.begin()->sound_classes_reference.index);
    if (!classes_tag)
        return;
    sound_class_definition *classes = classes_tag->classes;
    const short k_gain_10_classes[] = { 1, 3 };
    const short k_gain_9_classes[] = { 4, 15 };
    for (long i = 0; i < NUMBEROF(k_gain_9_classes); i++)
    {
        sound_class_definition *sound_class = &classes[k_gain_9_classes[i]];
        if (sound_class)
        {
            sound_class->gain_lower_bound_db.value = -9.0f;
            sound_class->gain_upper_bound_db.value = -9.0f;
        }
    }
    for (long i = 0; i < NUMBEROF(k_gain_10_classes); i++)
    {
        sound_class_definition *sound_class = &classes[k_gain_10_classes[i]];
        if (sound_class)
        {
            sound_class->gain_lower_bound_db.value = -10.0f;
            sound_class->gain_upper_bound_db.value = -10.0f;
        }
    }
    if (scenario_index == -1 || ((scenario *)tag_get('scnr', scenario_index))->type != _scenario_type_multiplayer)
        return;
    memcpy(&classes[16], &classes[42], sizeof(sound_class_definition));
    classes[16].minimum_distance = 3.0f;
    classes[16].maximum_distance = 15.0f;
    const s_game_globals_player_representation *representations = game_globals->player_representation.begin();
    for (long representation_index = 2; representation_index <= 3; representation_index++)
    {
        long unit_index = representations[representation_index].third_person_unit.index;
        if (unit_index == -1)
            continue;
        _object_definition *unit = (_object_definition *)tag_get('obje', unit_index);
        if (unit->melee_sound_reference.index == -1)
            continue;
        s_cache_file_sound_definition *melee_sound = (s_cache_file_sound_definition *)tag_get('snd!', unit->melee_sound_reference.index);
        if (melee_sound->class_index == _sound_class_no_pad)
            melee_sound->class_index = _sound_class_effect_unused2;
    }
}

#if !defined(_XBOX) || defined(__clang__)
static bool cache_files_has_definition(const s_cache_file_tags_header *header, long index)
{
    return index != -1 && (unsigned short)index < header->instance_count &&
        tag_header_get_instances(header)[(unsigned short)index].definition != 0;
}

// These references are used immediately after publication. A failed lookup
// must take the ordinary load rollback path before any of them are exposed.
static bool cache_files_has_scenario_globals(const s_cache_file_tags_header *header)
{
    if (header->global_tag_count <= 0 || !header->global_tags)
        return false;
    long game_index = cache_file_get_global_tag_index('matg');
    if (!cache_files_has_definition(header, cache_file_get_global_tag_index('scnr')) ||
        !cache_files_has_definition(header, game_index))
        return false;
    const s_game_globals *globals = (const s_game_globals *)tag_header_get_instances(header)[(unsigned short)game_index].definition;
    return cache_files_has_definition(header, globals->rasterizer_globals_ref.index);
}
#endif


#if defined(HALO3_64BIT)
// port/probe/extra/material_detail_skin.cpp: keeps Material Detail off faces
void port_material_detail_map_loaded();
#endif

// @address 0x1b1140 ?scenario_tags_load@@YA_NPBD@Z
bool scenario_tags_load(const char *scenario_path)
{
    long scenario_index = -1;
    bool success = false;
    bool file_opened = false;
    cache_file_invalidate_signature();
    if (cache_file_open(scenario_path, cache_file_globals_get_header()))
    {
        file_opened = true;
        if (cache_file_header_verify_and_version(cache_file_globals_get_header(), scenario_path, false))
        {
            g_cache_file_globals.tag_cache_base_address = _physical_memory_malloc(_memory_stage_level_initialize, (const char *)0,
                cache_file_globals_get_header()->total_tags_size, FLAG(_physical_memory_internal_fixed_address_bit), (const char *)0, -1);
            success = g_cache_file_globals.tag_cache_base_address != 0;
#if !defined(_XBOX) || defined(__clang__)
            if (success)
#endif
                XPhysicalProtect(g_cache_file_globals.tag_cache_base_address, cache_file_globals_get_header()->total_tags_size, 4);
            if (success)
            {
                loading_basic_progress_phase_begin(_basic_loading_phase_tag_load, (unsigned int)cache_file_round_up_read_size(cache_file_globals_get_header()->total_tags_size));
                success = cache_file_blocking_read(_cache_file_tag_section, cache_file_globals_get_header()->tags_offset,
                    cache_file_round_up_read_size(cache_file_globals_get_header()->total_tags_size), g_cache_file_globals.tag_cache_base_address);
                loading_basic_progress_phase_end();
            }
#if !defined(_XBOX) || defined(__clang__)
            if (!success)
                cache_file_mod_log(scenario_path, "could not allocate or read the tag section");
#endif
            if (success)
            {
                main_loop_pregame();
                s_cache_file_security_globals *security = cache_file_get_security_globals();
                if (security)
                {
                    security->hashes_valid = false;
                    memset(security->hashes, 187, sizeof(security->hashes));
                    memset(&security->hash_of_hashes, 204, sizeof(security->hash_of_hashes));
                    memset(security->rsa_signature, 221, sizeof(security->rsa_signature));
                    memcpy(&security->clean_header, cache_file_globals_get_header(), sizeof(s_cache_file_header));
                    cache_file_builder_security_clean_header(&security->clean_header);
                    cache_file_header_to_disk(&security->clean_header);
                    security->hash_sizes[0] = 0x3000;
                    security->hash_sizes[1] = g_cache_file_globals.header.ranges[_cache_file_allocation_patched_tags].size +
                        g_cache_file_globals.header.ranges[_cache_file_allocation_language_read_only].size + g_cache_file_globals.header.ranges[_cache_file_allocation_language_read_write].size;
                    security->hash_sizes[2] = g_cache_file_globals.header.ranges[_cache_file_allocation_read_write].size +
                        g_cache_file_globals.header.ranges[_cache_file_allocation_write_combined].size + g_cache_file_globals.header.ranges[_cache_file_allocation_read_only].size;
                    security->hash_addresses[0] = security;
                    security->hash_addresses[1] = g_cache_file_globals.tag_cache_base_address;
                    security->hash_addresses[2] = (char *)g_cache_file_globals.tag_cache_base_address + security->hash_sizes[1];
                    XHASH_STATE *hash_state = (XHASH_STATE *)security->hash_working_memory;
#if !defined(_XBOX) || defined(__clang__)
                    bool sections_hashed = true;
#endif
                    for (long section_index = 0; section_index < 3; section_index++)
                    {
                        const char *data = (const char *)security->hash_addresses[section_index];
                        long remaining = security->hash_sizes[section_index];
                        if (security_incremental_hash_begin(hash_state, 1024, true))
                        {
                            while (remaining > 0)
                            {
                                long chunk_size = remaining > 0x100000 ? 0x100000 : remaining;
                                XHashMemoryUpdate(hash_state, data, chunk_size);
                                main_loop_pregame();
                                remaining -= chunk_size;
                                data += chunk_size;
                            }
                            XHashMemoryEnd(hash_state, security->hashes[section_index].hash);
                        }
#if !defined(_XBOX) || defined(__clang__)
                        else
                            sections_hashed = false;
#endif
                    }
                    security_calculate_hash((const char *)security->hashes, sizeof(security->hashes), true, &security->hash_of_hashes);
                    memcpy(security->rsa_signature, cache_file_globals_get_header()->signature, sizeof(security->rsa_signature));
                    main_loop_pregame();
                    s_cache_file_security_globals *verified = cache_file_get_security_globals();
#if !defined(_XBOX) || defined(__clang__)
                    // Films and saves still need the digest of the actual edited bytes.
                    success = sections_hashed && (port_config_modded_maps() ||
                        security_rsa_compute_and_verify_signature(&verified->hash_of_hashes, verified->rsa_signature));
#else
                    success = security_rsa_compute_and_verify_signature(&verified->hash_of_hashes, verified->rsa_signature);
#endif
                    if (success)
                        verified->hashes_valid = true;
                }
                else
                {
                    success = false;
                }
            }
            if (success && !cache_file_tags_to_host(cache_file_globals_get_header(), g_cache_file_globals.tag_cache_base_address))
            {
#if !defined(_XBOX) || defined(__clang__)
                cache_file_mod_log(scenario_path, "tag table conversion failed (check injected blocks and pointers)");
#endif
                success = false;
            }
            if (success)
            {
                s_cache_file_tags_header *tags_header = cache_file_globals_get_header()->tags_header;
                success = success && cache_file_is_tag_address(address_from_pointer(tags_header)) != 0;
                success = success && tag_header_get_instances(tags_header) != 0;
                success = success && tags_header->instance_count > 0;
                success = success && tags_header->signature == 'tags';
#if !defined(_XBOX) || defined(__clang__)
                if (!success)
                    cache_file_mod_log(scenario_path, "invalid tag table signature, pointer or instance count");
#endif
                if (success)
                    g_cache_file_globals.tags_header = tags_header;
#if !defined(_XBOX) || defined(__clang__)
                if (success)
                    success = cache_files_has_scenario_globals(tags_header);
#endif
            }
            if (success)
            {
                void *protect_address = pointer_from_address(g_cache_file_globals.header.ranges[_cache_file_allocation_write_combined].start);
                XPhysicalProtect(protect_address, g_cache_file_globals.header.ranges[_cache_file_allocation_write_combined].size, 0x404);
                XQueryMemoryProtect(protect_address);
            }
            if (success)
            {
                global_tag_instances = g_cache_file_globals.tags_header->instances;
                s_exposed_variable::get_global_array()[1].m_id = 0x475449;
                s_exposed_variable::get_global_array()[1].m_address = global_tag_instances;
                g_exposed_variable_list = s_exposed_variable::get_global_array();
                g_cache_file_globals.tags_loaded = true;
#if defined(HALO3_64BIT)
                port_material_detail_map_loaded();
#endif
                scenario_index = cache_file_get_global_tag_index('scnr');
                scenario_tags_apply_sound_fixes(cache_file_get_global_tag_index('matg'), scenario_index);
            }
        }
    }
    if (!success)
    {
#if !defined(_XBOX) || defined(__clang__)
        if (port_config_modded_maps())
            cache_file_mod_log(scenario_path, "scenario load failed");
        else
#endif
        if (file_opened)
            global_preferences_invalidate_maps();
#if !defined(_XBOX) || defined(__clang__)
        cache_file_close();
        cache_file_invalidate_signature();
        cache_files_release_tag_storage();
        memset(&g_cache_file_globals.header, 0, sizeof(g_cache_file_globals.header));
#else
        if (g_cache_file_globals.tag_cache_base_address != 0)
            g_cache_file_globals.tag_cache_base_address = 0;
        cache_file_close();
#endif
    }
    global_scenario_index = scenario_index;
    if (scenario_index != -1)
    {
        global_scenario_game_globals_index = cache_file_get_global_tag_index('matg');
        global_scenario = TAG_GET('scnr', scenario, global_scenario_index);
        global_game_globals = TAG_GET('matg', s_game_globals, global_scenario_game_globals_index);
        long rasterizer_globals_index = global_game_globals->rasterizer_globals_ref.index;
        c_rasterizer_globals *rasterizer_globals = rasterizer_globals_index != -1
            ? TAG_GET('rasg', c_rasterizer_globals, rasterizer_globals_index) : 0;
        c_rasterizer::g_max_vs_gprs = rasterizer_globals->max_vs_gprs;
        c_rasterizer::g_max_ps_gprs = rasterizer_globals->max_ps_gprs;
        success = true;
    }
    return success;
}

s_exposed_variable s_exposed_variable::x_global_array[256];

