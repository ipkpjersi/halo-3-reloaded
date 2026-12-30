#if !defined(_XBOX) || defined(__clang__)
#include "main/port_diagnostics.h"
#include "networking/simulation_campaign_state.h"
#include "../../port/sdk/runtime/port_abi.h"
#include "../../port/sdk/xam/guide_ingame.h"
#endif
// blamlibxbox/game_state.obj: from the records 0x848a8 0x19a838 0x19a840 0x19a8e0 0x19a8f0 0x19a948 0x19a960 0x19a978 0x19aa48 0x19afb8 0x19b110 0x19b2a0 0x19b310 0x19b440 0x19b518 0x19b760 0x19b970 0x19bbc0 0x19bcb0 0x19bda0 0x19be58 0x19c018 0x19c0d0 0x19c210 0x19c240 0x19c310 0x19c470 0x19c4f0 0x19c5d0 0x19c7c0 0x1d5ed8 0x1d5fd0 0x1d6028 0x1d6030 0x1d6038 0x1d60b8 0x1d6118 0x1d62a0 0x1d6468 0x1d65f0 0x1d6948 0x1e23c8 0x1ebee8 0x3c4898 0x7079c0 0x70b628
// @address 0x8e62f8 ?g_camera_globals@@3Us_camera_globals@@A
// @address 0x119f700 g_window_manager
// @flags /TP /O2 /Oc
// @address 0x8c3f2c g_active_designer_zone_mask
// @address 0x8c3f30 g_active_cinematic_zone_mask
// @address 0x9907c0 g_optional_cache_globals
// @address 0x970410 saved_film_manager_globals
// @address 0x76b844 g_runtime_state_allocation
// @address 0x96afd8 main_globals
// @address 0x8c3f05 g_utility_drive_mounted
#include "game/campaign_metagame_globals.h"
#include "memory/runtime_state_allocation.h"
#include "scenario/scenario_runtime_symbols.h"
#include "memory/normal_allocation.h"
#include "shell/utility_drive.h"
#include "saved_games/game_state_procs_externs.h"
#include "networking/logic/life_cycle/life_cycle_runtime_globals.h"
#include "memory/tls_globals.h"
#include "memory/tls_data_arrays.h"
#if !defined(_XBOX) || defined(__clang__)
#include "memory/checkpoint_array_owners.h"
#endif
#include "camera/camera_globals.h"
#include "memory/static_arrays.h"
#include "main/levels.h"
#include <stdio.h>
#include "cseries/cseries_wrapped.h"
#include "shell/shell.h"
#include "game/game_types.h"
#include "game/map_variant.h"
#include "game/game_options.h"
#include "game/game_results_externs.h"
#include <new>
#include <stdlib.h>
#include "memory/data.h"
#include "game/game_time_types.h"
#include "game/game_globals_storage.h"
#include "game/game_state_accessors.h"
#include "cache/restricted_memory_regions.h"
#include "cache/restricted_memory_regions_inline.h"
#include "game/game.h"
#include "game/players.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "cache/cache_file_tag_resource_runtime.h"
#include "cache/security_functions.h"
#include "main/main_game.h"
#include "main/main_time.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "saved_games/game_state_xenon.h"
#include "saved_games/saved_film.h"
#include "tag_files/files.h"
#include "tag_files/files_windows.h"
#include "zlib/blam_zlib_memory.h"
#include "game/game_time.h"
#include "memory/memory_pool.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/campaign_autosave.h"
#include "memory/crc.h"
#include "tag_files/file_reference.h"
#include "interface/c_gui_screen_widget.h"
#include "cache/restricted_memory.h"
#include "saved_games/game_state_allocation_callbacks.h"
#include "cache/cache_file_globals.h"
#include "cseries/async.h"
#include "text/text_group.h"
#include "interface/user_interface_networking.h"
#include "memory/zlib_compression_level_types.h"
#include "cseries/write_position_flags_types.h"
#include "cache/cache_files.h"
#include "interface/user_interface_session.h"
#include "memory/data_compress.h"
#include "zlib/blam_zlib_memory_types.h"
#include "main/main_halt.h"
#include "memory/physical_memory_map.h"
#include "main/main.h"
#include "sound/game_sound.h"
#include "bink/bink_playback.h"
#include "physics/havok.h"
#include "tag_files/string_ids.h"
#if !defined(_XBOX) || defined(__clang__)
#include "gpu_particle/contrail_layout_types.h"
#include "rasterizer/rasterizer_shader_gpr_types.h"
#endif

enum memory_stage;
// @address 0x1e5e80 ?idle@c_game_state_saving_optional_cache_callback@@UAAXPBX@Z
// @address 0x1e5e88 ?terminate@c_game_state_saving_optional_cache_callback@@UAAXPBX@Z
// @address 0x1e5f70 game_state_update_async_save
// @address 0x1e60f8 game_state_wait_for_async_save
// @address 0x1de700 ??0c_map_variant@@QAA@XZ
// @address 0x297a08 ?blam_zlib_malloc@@YAPAXPAXII@Z
// @address 0x297a58 ?blam_zlib_free@@YAXPAX0@Z
// @address 0x193f68 ?crc_checksum_buffer@@YAKKPBXJ@Z
// @address 0x8c3f24 ?g_active_structure_bsp_mask@@3KA
// @address 0x1c8560 ?game_options_match@@YA_NPBUgame_options@@0@Z
// @address 0x1c77e0 ?game_options_verify@@YA_NPBUgame_options@@PADJ@Z
// @address 0x3cb2b0 ?network_life_cycle_session_get_map@@YA_NPAW4e_campaign_id@@PAW4e_map_id@@@Z
// @address 0x1a9fd0 ?scenario_game_states_match@@YA_NPBUs_scenario_game_state@@0@Z
// @address 0x1aefc8 ?security_calculate_hash@@YA_NPBDK_NPAUs_network_http_request_hash@@@Z
// @address 0x3b7118 ?transport_secure_random@@YAXJPAE@Z
// @address 0x484620 ?user_interface_game_settings_get_campaign_difficulty@@YA?AW4e_campaign_difficulty_level@@XZ
// @address 0x92370 _vsnprintf
// @address 0x3ad580 uncompress2
// @address 0x1aa8b0 ?filter_base_offset@c_restricted_memory_callbacks@@UAAJJ@Z
// @address 0x1aa7a8 ??0game_options@@QAA@XZ
// @address 0x1aa858 ?handle_allocation@c_gamestate_nondeterministic_allocation_callbacks@@UAAXPBVc_restricted_memory@@PBD1JPAXI@Z
// @address 0x1aa8b8 ?game_state_reset_mapping@@YAXJ@Z
// @address 0x1aa8d0 ?game_state_set_header_address@@YAXPAX@Z
// @address 0x1aa8e8 game_state_shell_gobble_first_physical_allocation
// @address 0x1ab080 ?game_state_initialize_for_new_map@@YAXXZ
// @address 0x1ab210 ?game_state_initialize_for_new_structure_bsp@@YAXK@Z
// @address 0x1ab210 ?game_state_initialize_for_new_designer_zone_set@@YAXPBUs_game_non_bsp_zone_set@@@Z
// @address 0x1ab3b0 ?game_state_prepare_for_revert@@YAXXZ
// @address 0x1abc20 game_state_security_write_signature
// @address 0x1abd10 ?game_state_header_valid@@YA_NPAUgame_state_header@@@Z
// @address 0x1abf88 ?game_state_header_matches@@YA_NPBUgame_state_header@@PAU1@@Z
// @address 0x1ac180 ?game_state_set_revert_time@@YAXJ@Z
// @address 0x1ac1b0 game_state_header_matches_current_network_session_settings
// @address 0x1ac280 ?game_state_read_game_options_from_persistent_storage_blocking@@YA_NW4e_controller_index@@PAUgame_options@@@Z
// @address 0x1e5e28 ?get_memory_configuration@c_game_state_saving_optional_cache_callback@@UAAXW4e_map_memory_configuration@@PAUs_optional_cache_user_memory_configuration@@@Z
// @address 0x1e5e90 ?get_memory_configuration@c_game_state_loading_optional_cache_callback@@UAAXW4e_map_memory_configuration@@PAUs_optional_cache_user_memory_configuration@@@Z
// @address 0x1e5f10 game_state_compute_hash_async
// @address 0x3dadc8 ?print@?$c_static_string@$0GAA@@@QAAPBDPBDZZ
#include <stdarg.h>
#include <string.h>
#include <ppcintrinsics.h>
#include "cseries/crt_xdk.h"

#include "scenario/scenario_game_state.h"
#include "memory/game_state_globals.h"
typedef char game_state_cache_hash_offset[
    (sizeof(void *) != 4 || ((offsetof(s_cache_file_globals, header)
    + offsetof(s_cache_file_header, digest) + 10 * sizeof(unsigned long) == 872))) ? 1 : -1];
#include "multithreading/synchronized_value.h"
#include "saved_games/game_state_externs.h"
#include "saved_games/game_state_constants.h"


#include "saved_games/game_state_memory_mapping_types.h"
// @address 0x59fed0 XPhysicalProtect
#include "cseries/xdk_memory.h"

#include "cache/restricted_memory.h"


#include "saved_games/game_state_header_types.h"
#include "game/game_state_procs_types.h"
#include "game/game_skull_types.h"
#include "game/game_simulation_types.h"
#include "saved_games/game_state_compression_types.h"
// 0x19b970

extern "C" {
#include "multithreading/xenon_intrinsics.h"
}
#include "simulation/simulation_world_types.h"
#include "simulation/simulation_globals.h"
#include "saved_games/game_state_pending_request.h"
#include "main/main_debug_upload.h"
#include "networking/logic/storage/network_http_request_hash.h"
#include "shell/shell_build.h"
#include "networking/logic/network_session_interface.h"
#include "networking/logic/network_banhammer.h"
#include "saved_games/game_state_compression.h"
#include "memory/memory_pool_types.h"
#include "zlib/zlib.h"
#include "cseries/async_helpers.h"
#include "cseries/file_handle_types.h"
#include "multithreading/synchronized_value.h"
#include "cseries/async_write_position.h"
#include "cseries/async_completion.h"
#include "saved_games/game_state_procs_types.h"
#include "saved_games/game_state_lock.h"
#include "cache/tag_resource_cache_thread_lock.h"
#include "saved_games/game_state_procs_externs.h"
#include "camera/saved_film_director_internals.h"
#include "camera/saved_film_director_storage.h"
#include "game/player_mapping_types.h"
#include "memory/gameplay_tls_globals.h"
#include "saved_games/saved_film_globals.h"
#include "simulation/simulation_globals.h"
#include "simulation/simulation_watcher_types.h"
#include "main/main_flag_state.h"
#include "networking/logic/life_cycle/life_cycle_globals_types.h"
#include "networking/session/network_session.h"
#include "interface/c_window_manager.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_match_internals.h"
#include "simulation/simulation_abort.h"
#if !defined(_XBOX) || defined(__clang__)
#include "game/players_globals.h"
#endif
struct s_game_state_file_handle { void * value; };
// The hash's 20 bytes, stored as two 8-byte words and a tail.
struct game_state_digest_payload {
    __int64 parts[2];
    long tail;
};
typedef char game_state_watcher_initial_player_offset[
    (sizeof(void *) != 4 || ((offsetof(c_simulation_watcher, m_game_revert_occurred) == 0x13f5))) ? 1 : -1];
typedef void (*game_state_member_proc_t)(void *address);
typedef char s_game_state_memory_mapping_size_check[(sizeof(void *) != 4 || ((sizeof(s_game_state_memory_mapping) == 0x50))) ? 1 : -1];

struct s_game_state_scratch_file
{
    s_file_reference reference;
    volatile unsigned char suppress_upload_debug;
    // Unreferenced tail of the stack scratch allocation; layout retained.
    char scratch_storage[0x198 - 0x111];
};
struct s_game_state_compression_buffer
{
    char header_copy[0x10000];
    c_game_state_compressor compressor;
};
class c_game_state_load_flags
{
public:
    __forceinline c_game_state_load_flags() : m_storage(0) {}
    __forceinline void set(long bit, bool value) { if (value) m_storage |= 1 << bit; else m_storage &= ~(1 << bit); }
    unsigned long m_storage;
};

long c_restricted_memory_callbacks::filter_base_offset(long base_offset)
{
    return base_offset;
}

unsigned int c_gamestate_nondeterministic_allocation_callbacks::filter_size_request(unsigned int in_size)
{
    unsigned int result = (in_size + 3) & ~3u;
    return result;
}

void c_gamestate_nondeterministic_allocation_callbacks::handle_allocation(
    const c_restricted_memory *manager, const char *name, const char *type_name, long member_index, void *primary_address, unsigned int size)
{
    game_state_globals.allocation_size_checksum = crc_checksum_buffer(game_state_globals.allocation_size_checksum, &size, sizeof(size));
}

unsigned int c_gamestate_deterministic_allocation_callbacks::filter_size_request(unsigned int in_size)
{
    unsigned int result = (in_size + 3) & ~3u;
    return result;
}

void c_gamestate_deterministic_allocation_callbacks::handle_allocation(
    const c_restricted_memory *manager, const char *name, const char *type_name, long member_index, void *primary_address, unsigned int size)
{
    game_state_globals.allocation_size_checksum = crc_checksum_buffer(game_state_globals.allocation_size_checksum, &size, sizeof(size));
}

// @address 0x76b83c g_gamestate_deterministic_allocation_callbacks
c_gamestate_deterministic_allocation_callbacks g_gamestate_deterministic_allocation_callbacks;
// @address 0x76b840 g_gamestate_nondeterministic_allocation_callbacks
c_gamestate_nondeterministic_allocation_callbacks g_gamestate_nondeterministic_allocation_callbacks;

static __forceinline void game_state_set_buffer_protection(void *buffer, long cpu_size, long guard_page_size)
{
    XPhysicalProtect(buffer, cpu_size + guard_page_size, 4);
}
void game_state_reset_mapping(long game_state_proc_flags)
{
    game_state_set_buffer_protection(g_game_state_async_file_state.address, g_game_state_async_file_state.size, 0);
}

void game_state_set_header_address(void *new_address)
{
    game_state_globals.header = (game_state_header *)new_address;
}


// 0x19a978
void game_state_shell_gobble_first_physical_allocation(void)
{
    game_state_globals.guard_page_size = 0;
    void *base = ::_physical_memory_malloc(_memory_stage_game_initialize, (char const *)(0), 0xff0000, 0, (char const *)(0), -1);
    unsigned long random_value;
    transport_secure_random(sizeof(random_value), (unsigned char *)&random_value);
    char *aligned = (char *)base + ((random_value << 7) & 0xff80);
    long size = game_state_globals.guard_page_size;
    g_game_state_async_file_state.allocated = 1;
    g_game_state_async_file_state.address = base;
    g_game_state_async_file_state.size = 0xff0000;
    g_game_state_async_file_state.primary_buffer_capacity = 0xfe0000;
    g_game_state_async_file_state.save_buffer_size = k_game_state_file_size;
    g_game_state_async_file_state.primary_buffer_address = aligned;
    game_state_globals.base_address = aligned;
#if !defined(_XBOX) || defined(__clang__)
    g_checkpoint_array_owners.reset(aligned);
#endif
    memset(aligned, 0, size + 0xfe0000);
}

static __forceinline void game_state_initialize_scenario(s_scenario_game_state *scenario_game_state)
{
    scenario_game_state->flags = FLAG(_scenario_using_designer_zones_bit);
    scenario_game_state->designer_zone_mask = 0;
    scenario_game_state->touched_bsp_mask = 0;
    scenario_game_state->cinematic_zone_mask = 0;
    scenario_game_state->touched_cinematic_zone_mask = 0;
    scenario_game_state->zone_set_index = -1;
}

static __forceinline game_state_header *game_state_current_header()
{
    return game_state_globals.header;
}

extern "C" char g_main_save_map_enabled;
static bool g_game_state_checkpoint_autosave_armed = false;
static bool g_game_state_autosave_rollback_pending = false;
#if !defined(_XBOX) || defined(__clang__)
// Outside the checkpoint image. A menu launch is deferred, so the failed
// campaign can still receive save, reset and exit requests this frame.
static bool g_checkpoint_protected = false;
static bool g_resume_menu_pending = false;
#endif

static long game_state_count_options_players(const game_options *options)
{
    if (!options)
        return 0;
    long count = 0;
    for (long i = 0; i < 16; ++i) {
        if (options->players[i].valid)
            ++count;
    }
    return count;
}

static bool game_state_is_local_saveable_campaign(const game_options *options)
{
    if (!options || options->game_mode != _game_mode_campaign || options->game_playback)
        return false;
    if (game_is_playback() || game_is_predicted())
        return false;
    if (user_interface_squad_get_machine_count() > 1)
        return false;
    const long player_count = game_state_count_options_players(options);
    const long max_coop_players = saved_game_files_get_max_coop_players();
    return player_count >= 1 && player_count <= max_coop_players;
}

static bool game_state_should_autosave_checkpoint(void)
{
#if !defined(_XBOX) || defined(__clang__)
    if (g_checkpoint_protected)
        return false;
#endif
    return g_main_save_map_enabled != 0
        && tls_game_globals() != 0
        && game_state_is_local_saveable_campaign(&tls_game_globals()->options);
}

extern "C" void game_state_set_checkpoint_autosave_armed(bool armed)
{
    g_game_state_checkpoint_autosave_armed = armed;
}

extern "C" void game_state_delete_campaign_session_autosave(const game_options *options)
{
#if !defined(_XBOX) || defined(__clang__)
    if (g_checkpoint_protected)
        return;
#endif
    if (g_game_state_async_file_state.async_save_address != 0)
        game_state_wait_for_async_save(g_game_state_async_file_state.async_save_address);
    saved_game_files_wait_for_async_autosave(-1);
    saved_game_files_delete_campaign_session_saved_game_state(options);
}

void game_state_initialize_for_new_map()
{
#if !defined(_XBOX) || defined(__clang__)
    g_checkpoint_protected = false;
#endif
    game_state_reset_mapping(0);
    game_state_globals.allocations_locked = true;
    game_state_globals.saved_game_valid = false;
    game_state_globals.fallback_valid = false;
    game_state_globals.current_saved_game_index = 0;
    memset(game_state_globals.saved_game_header, 0, sizeof(game_state_globals.saved_game_header));
    game_state_globals.revert_time = -1;
    memset(game_state_current_header(), 0, sizeof(game_state_header));
    game_state_initialize_scenario(&game_state_current_header()->scenario_game_state);
    game_state_current_header()->allocation_size_checksum = (long)game_state_globals.allocation_size_checksum;
    csstrnzcpy(game_state_current_header()->map_name, g_cache_file_globals.header.tag_path, 256);
    csstrnzcpy(game_state_current_header()->build_number, "12070.08.09.05.2031.halo3_ship", 32);
    game_state_current_header()->cache_file_checksum = crc_checksum_buffer(-1, &g_cache_file_globals.header.digest.hashes[2], sizeof(s_network_http_request_hash));
    memcpy(&game_state_current_header()->options, &tls_game_globals()->options, sizeof(game_options));
    game_state_globals.loaded_from_persistent_storage = false;
    g_game_state_checkpoint_autosave_armed = false;
    g_game_state_autosave_rollback_pending = false;
}

void game_state_initialize_for_new_structure_bsp(unsigned long activating_structure_bsp_mask)
{
    // match: 0x1ab210: __restrict lets the zone-mask loads hoist above the state stores
    s_scenario_game_state * __restrict state = &game_state_current_header()->scenario_game_state;
    state->flags = FLAG(_scenario_using_designer_zones_bit);
    state->zone_set_index = global_zone_set_index;
    state->active_bsp_mask = g_active_structure_bsp_mask;
    state->designer_zone_mask = g_active_designer_zone_mask;
    state->touched_bsp_mask = g_touched_structure_bsp_mask;
    state->cinematic_zone_mask = g_active_cinematic_zone_mask;
    state->touched_cinematic_zone_mask = g_touched_cinematic_zone_mask;
}

void game_state_initialize_for_new_designer_zone_set(const s_game_non_bsp_zone_set *new_zone_set)
{
    // match: 0x1ab210: __restrict lets the zone-mask loads hoist above the state stores
    s_scenario_game_state * __restrict state = &game_state_current_header()->scenario_game_state;
    state->flags = FLAG(_scenario_using_designer_zones_bit);
    state->zone_set_index = global_zone_set_index;
    state->active_bsp_mask = g_active_structure_bsp_mask;
    state->designer_zone_mask = g_active_designer_zone_mask;
    state->touched_bsp_mask = g_touched_structure_bsp_mask;
    state->cinematic_zone_mask = g_active_cinematic_zone_mask;
    state->touched_cinematic_zone_mask = g_touched_cinematic_zone_mask;
}

// @address 0x233de8 ?game_state_initialize@@YAXXZ
void game_state_initialize()
{
}

// @address 0x233de8 ?game_state_dispose@@YAXXZ
void game_state_dispose()
{
}

// @address 0x233de8 ?game_state_dispose_from_old_map@@YAXXZ
void game_state_dispose_from_old_map()
{
}

// @address 0x233de8 ?game_state_dispose_from_old_structure_bsp@@YAXK@Z
void game_state_dispose_from_old_structure_bsp(unsigned long deactivating_structure_bsp_mask)
{
}

// @address 0x233de8 ?game_state_dispose_from_old_designer_zone_set@@YAXPBUs_game_non_bsp_zone_set@@@Z
void game_state_dispose_from_old_designer_zone_set(const s_game_non_bsp_zone_set *old_zone_set)
{
}

// @address 0x233de8 ?game_state_restore_internal@@YAXJ@Z
void game_state_restore_internal(long game_state_proc_flags)
{
}


// @address 0x1ab280 ?game_state_save@@YAXXZ
void game_state_save()
{
    main_loop_pregame_disable(1);
    game_state_globals.number_of_bad_reverts = 0;
    game_state_globals.game_time_at_last_save = game_time_globals->time;
    game_state_globals.fallback_valid = game_state_globals.saved_game_valid;
    game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % game_state_globals.runtime_saved_game_storage_count;
    game_state_call_before_save_procs(FLAG(_defer_writing_signature_bit));
    if (g_game_state_async_file_state.storage_mode != _game_state_storage_memory)
    {
        game_state_write_to_file(game_state_globals.current_saved_game_index);
    }
    else
    {
        g_game_state_async_file_state.memory_save_valid = false;
        memcpy(g_game_state_async_file_state.memory_save_address,
            g_game_state_async_file_state.primary_buffer_address, g_game_state_async_file_state.save_buffer_size);
        g_game_state_async_file_state.memory_save_size = g_game_state_async_file_state.save_buffer_size;
        game_state_security_write_signature(0, g_game_state_async_file_state.memory_save_address);
        g_game_state_async_file_state.memory_save_valid = true;
    }
    game_state_call_after_save_procs(FLAG(_defer_writing_signature_bit));
    game_state_globals.saved_game_valid = true;
    memcpy(&game_state_globals.saved_game_header[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_globals.saved_game_header[0]));
    if (g_game_state_async_file_state.storage_mode == _game_state_storage_memory)
    {
        if (g_game_state_checkpoint_autosave_armed
            && g_game_state_async_file_state.memory_save_valid
            && game_state_should_autosave_checkpoint())
        {
            saved_game_files_write_saved_game_state(
                (const game_state_header *)g_game_state_async_file_state.memory_save_address,
                sizeof(game_state_header),
                g_game_state_async_file_state.memory_save_address,
                k_game_state_file_size);
        }
        g_game_state_checkpoint_autosave_armed = false;
    }
    g_game_state_autosave_rollback_pending = false;
    main_time_reset();
    players_update_for_checkpoint();
    main_loop_pregame_disable(0);
}

void game_state_prepare_for_revert()
{
    if (!game_is_cooperative()
        && (tls_game_globals()->options.campaign_active_primary_skulls & FLAG(_campaign_skull_primary_iron)) != 0
        && game_state_should_autosave_checkpoint())
    {
        game_state_delete_campaign_session_autosave(&tls_game_globals()->options);
        return;
    }
    if (game_state_globals.saved_game_valid && game_state_globals.fallback_valid &&
        (float)(unsigned long)(game_time_globals->time - game_state_globals.game_time_at_last_save) * game_time_globals->tick_length < 8.0f)
    {
        game_state_globals.number_of_bad_reverts = game_state_globals.number_of_bad_reverts + 1;
        if (game_state_globals.number_of_bad_reverts < 5)
            return;
        game_state_globals.saved_game_valid = true;
        game_state_globals.fallback_valid = false;
        game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % game_state_globals.runtime_saved_game_storage_count;
        if (g_game_state_async_file_state.storage_mode != _game_state_storage_memory && game_state_globals.runtime_saved_game_storage_count > 1)
            g_game_state_autosave_rollback_pending = true;
        return;
    }
    game_state_globals.number_of_bad_reverts = 0;
}

// The image's 140 bytes at 0x96df48 are all zero.
// @address 0x98ffa8 g_game_state_pending_request
extern "C" {
s_game_state_pending_request g_game_state_pending_request;
}



// @address 0x1ab8e0 game_state_save_core
extern "C" void game_state_save_core(const char *name)
{
    long mode = 0;
    long authoritative = true;
    game_globals_storage *globals = tls_game_globals();
    signed char simulation = globals->options.game_simulation;
    if (simulation == _game_simulation_synchronous_client || simulation == _game_simulation_distributed_client)
        authoritative = false;
    unsigned char simulation_allowed = (unsigned char)authoritative;
    if (!simulation_allowed)
    {
        if ((unsigned long)(simulation - 4) <= 1)
            simulation_allowed = true;
        if (!simulation_allowed)
            // match: 0x1ab8e0: goto keeps mode=200 ahead of the else block; the || form swaps the block order
            goto no_simulation;
    }
    if (game_is_playback())
    {
no_simulation:
        mode = 200;
    }
    else
    {
        if (game_in_progress_inline())
            simulation_globals_get()->world->m_gamestate_flushed_outside_game_tick = true;
    }
    game_state_call_before_save_procs(mode);
    bool success = false;
    char *buffer = game_state_globals.base_address;
    s_game_state_scratch_file file;
    s_file_reference *reference = &file.reference;
    unsigned long error;
    file_create_parent_directories_if_not_present(reference);
    if (!file_exists(reference))
        file_create(reference);
    if (file_open(reference, FLAG(_permission_write_bit), &error))
    {
        success = file_write(reference, k_game_state_file_size, buffer);
        file_close(reference);
    }
    game_state_call_after_save_procs(mode);
    if (g_game_state_pending_request.armed != 0 && strncmp(g_game_state_pending_request.name, name, 128) == 0)
    {
        if (success != 0 && g_suppress_upload_debug == 0)
        {
            file.suppress_upload_debug = g_suppress_upload_debug;
            main_loop_pregame_disable(1);
            main_loop_pregame_disable(0);
        }
        g_game_state_pending_request.armed = 0;
    }
}

// 0x19bbc0


// @address 0x1abb30 game_state_header_valid_for_saving
bool game_state_header_valid_for_saving(const game_state_header *header)
{
    bool valid = true;
    valid &= header->options.game_mode == _game_mode_campaign;
    valid &= header->options.language >= 0 && header->options.language < k_language_count;
    valid &= levels_get_campaign_level_index(header->options.campaign_id, header->options.map_id) != -1;
    valid &= header->options.campaign_difficulty >= 0 && header->options.campaign_difficulty < k_campaign_difficulty_levels_count;
    valid &= header->options.campaign_insertion_point >= 0 && header->options.campaign_insertion_point < 4;
    valid &= header->options.campaign_metagame_scoring >= 0 && header->options.campaign_metagame_scoring < k_metagame_scoring_count;
    return valid;
}


// 0x19bcb0

void game_state_security_write_signature(unsigned char insecure, void *optional_base_address)
{
    char *buffer;
    game_state_header *header;
    if (optional_base_address == 0)
    {
        buffer = game_state_globals.base_address;
        header = game_state_current_header();
    }
    else
    {
        buffer = (char *)optional_base_address;
        header = (game_state_header *)optional_base_address;
    }
    if (insecure != 0)
    {
        long *marks = (long *)&header->gamestate_hash;
        marks[0] = -0x44444445;
        marks[1] = -0x44444445;
        marks[2] = -0x44444445;
        marks[3] = -0x44444445;
        marks[4] = -0x44444445;
    }
    else
    {
        transport_secure_random(20, header->random_salt);
        game_state_digest_payload *payload = (game_state_digest_payload *)&header->gamestate_hash;
        payload->parts[0] = 0;
        payload->parts[1] = 0;
        payload->tail = 0;
        s_network_http_request_hash *hash = (s_network_http_request_hash *)payload;
        s_network_http_request_hash computed;
        if (security_calculate_hash(buffer, k_game_state_file_size, true, &computed))
        {
            *hash = computed;
        }
    }
}

// 0x19bda0

bool game_state_header_valid(game_state_header *header)
{
    bool valid = false;
    if (shell_build_string_is_compatible(header->build_number) && (unsigned long)header->allocation_size_checksum == game_state_globals.allocation_size_checksum &&
        strlen(header->map_name) != 0)
    {
        char error[512];
        if (game_options_verify(&header->options, error, sizeof(error)))
        {
            valid = true;
        }
    }
    return valid;
}


// 0x19c018
bool game_state_header_matches(const game_state_header *current_header, game_state_header *file_header)
{
    bool matches = false;
    if (game_state_header_valid(file_header)
        && strcmp(current_header->map_name, file_header->map_name) == 0
        && current_header->cache_file_checksum == file_header->cache_file_checksum
        && game_options_match(&current_header->options, &file_header->options)
        && scenario_game_states_match(&current_header->scenario_game_state, &file_header->scenario_game_state))
    {
        matches = true;
    }
    return matches;
}


// @address 0x1ac040 game_state_security_verify_signature_internal
extern "C" bool game_state_security_verify_signature_internal(game_state_header *optional_base_address, bool allow_insecure_signature)
{
    GetTickCount();
    bool valid = false;
    char *buffer;
    game_state_header *header;
    s_network_http_request_hash saved;
    s_network_http_request_hash actual;
    if (optional_base_address == 0)
    {
        buffer = game_state_globals.base_address;
        header = game_state_globals.header;
    }
    else
    {
        buffer = (char *)optional_base_address;
        header = optional_base_address;
    }
    if (allow_insecure_signature)
    {
        memset(&saved, 0xbb, sizeof(saved));
        if (memcmp(&header->gamestate_hash, &saved, sizeof(saved)) == 0)
            valid = true;
    }
    if (!valid)
    {
        game_state_digest_payload *digest = (game_state_digest_payload *)&header->gamestate_hash;
        memcpy(&saved, digest, sizeof(saved));
        memset(digest, 0, sizeof(saved));
        valid = security_validate_hash(buffer, k_game_state_file_size, true, &saved, &actual);
        memcpy(digest, &saved, sizeof(saved));
    }
    if (valid)
        GetTickCount();
    else if (optional_base_address == 0)
        main_halt_and_display_errors();
    return valid;
}

// 0x19c210
void game_state_set_revert_time(long)
{
    game_state_globals.revert_time = game_time_globals->time;
    game_time_set_paused(0, _game_time_pause_ui);
}

// 0x19c240


bool game_state_header_matches_current_network_session_settings(const game_state_header *header)
{
    if (!header || !game_state_is_local_saveable_campaign(&header->options))
        return false;
    const long saved_player_count = game_state_count_options_players(&header->options);
    long session_player_count = 0;
    if (user_interface_squad_exists()) {
        long total = user_interface_squad_get_player_count();
        long local = user_interface_squad_get_local_player_count();
        if (total != local)
            return false;
        session_player_count = total;
    } else {
        session_player_count = game_state_count_options_players(&tls_game_globals()->options);
    }
    if (saved_player_count < 1 || saved_player_count != session_player_count)
        return false;

    bool result = false;
    e_campaign_id campaign_id;
    e_map_id map_id;
    if (network_life_cycle_session_get_map(&campaign_id, &map_id))
    {
        e_campaign_difficulty_level difficulty = user_interface_game_settings_get_campaign_difficulty();
        // match: 0x1ac1b0: preserve the caller's full-register return before its signed-short comparison.
        int cheater_result = ((int (*)(void))network_life_cycle_session_get_campaign_insertion_point)();
        int field_result = network_life_cycle_session_get_campaign_active_primary_skulls();
        int precache_result = network_life_cycle_session_get_campaign_active_secondary_skulls();
        if (campaign_id == header->options.campaign_id && map_id == header->options.map_id)
        {
            if (difficulty == header->options.campaign_difficulty)
            {
                if ((short)cheater_result == header->options.campaign_insertion_point)
                {
                    if (field_result == header->options.campaign_active_primary_skulls)
                    {
                        if (precache_result == header->options.campaign_active_secondary_skulls)
                        {
                            result = true;
                        }
                    }
                }
            }
        }
    }
    return result;
}


// 0x19c310
bool game_state_read_game_options_from_persistent_storage_blocking(e_controller_index controller_index, game_options *options)
{
    bool result = false;
    game_state_header header;
    if (saved_game_files_get_saved_game_state_header_blocking(controller_index, &header, sizeof(header)))
    {
        memcpy(options, &header.options, sizeof(*options));
        result = true;
    }
    return result;
}

// Compressed saves retain a 64 KiB header before the compressor stream.



// @address 0x1ac3e0 game_state_compressor_game_state_get_compressed
extern "C" bool game_state_compressor_game_state_get_compressed(
    c_game_state_compressor *context, long run_save_procs, unsigned long compression_level, void **compressed_game_state_out, unsigned long *compressed_size_out)
{
    char *buffer = game_state_globals.base_address;
    game_state_call_before_save_procs(0);
    bool result = game_state_compressor_game_state_get_compressed_from_buffer(context, compression_level, buffer, k_game_state_file_size, compressed_game_state_out, compressed_size_out);
    game_state_call_after_save_procs(0);
    if (result)
        context->m_status = _game_state_compressor_contains_compressed_gamestate;
    return result;
}


// @address 0x1ac460 game_state_compressor_game_state_get_compressed_from_buffer
extern "C" bool game_state_compressor_game_state_get_compressed_from_buffer(c_game_state_compressor *context, unsigned long flags, const void *gamestate,
    // match: 0x1ac460: pointer __restrict qualifier prevents alias reload
    unsigned long gamestate_size, void **__restrict compressed_game_state_out, unsigned long *compressed_size_out)
{
    bool result = false;
    e_zlib_compression_level compression_level;
    if (flags >= _game_state_compression_level_best)
        compression_level = k_zlib_compression_best;
    else
    {
        // match: 0x1ac460: zero-bit rotate preserves 32-bit GPR value
        compression_level = (e_zlib_compression_level)_rotl(1, 0);
    }
    context->m_status = result;
    memset(context->m_compressed_game_state_buffer, 0, context->m_compressed_game_state_buffer_size);
    memcpy(context->m_compressed_game_state_buffer->header_copy, gamestate, sizeof(context->m_compressed_game_state_buffer->header_copy));
    unsigned long compressed_size;
    if (!runtime_data_compress(gamestate, gamestate_size, &context->m_compressed_game_state_buffer->compressor, &compressed_size,
            context->m_compressed_game_state_buffer_size - (long)sizeof(context->m_compressed_game_state_buffer->header_copy),
            compression_level, context->m_scratch_buffer_size, context->m_scratch_buffer))
    {
        context->m_compressed_game_state_size = 0;
        context->m_status = _game_state_compressor_compression_failed;
    } else {
        result = 1;
        context->m_compressed_game_state_size = compressed_size + sizeof(context->m_compressed_game_state_buffer->header_copy);
    }
    if (result) {
        *compressed_game_state_out = context->m_compressed_game_state_buffer;
        *compressed_size_out = context->m_compressed_game_state_size;
    }
    return result;
}


// @address 0x1ac540 game_state_compressor_game_state_decompress_buffer
extern "C" unsigned char game_state_compressor_game_state_decompress_buffer(c_game_state_compressor *state, int run_load_procs, int notify_saved_film_manager, int game_state_proc_flags)
{
    bool loaded = false;
    game_state_header *header = (game_state_header *)state->m_compressed_game_state_buffer->header_copy;
    state->m_status = _game_state_compressor_decompressing_gamestate;
    if (state->m_compressed_game_state_size <= (long)sizeof(state->m_compressed_game_state_buffer->header_copy))
        state->m_status = _game_state_compressor_buffer_too_small;
    else if (!game_state_header_valid(header))
        state->m_status = _game_state_compressor_header_validation_failed;
    else
    {
        bool valid = false;
        game_options_validate(&header->options);
        if (!game_state_header_prepare_to_load(header, true, false, &valid))
            state->m_status = _game_state_compressor_header_preparation_failed;
        else if (game_state_header_matches(game_state_globals.header, header))
          {
        unsigned long decompressed_size = 0;
        char *destination = game_state_globals.base_address;
        long saved_state = tls_game_globals()->options.game_playback;
        game_state_call_before_load_procs(0);
        bool decompressed = runtime_data_decompress(&state->m_compressed_game_state_buffer->compressor,
            (unsigned long)state->m_compressed_game_state_size - sizeof(state->m_compressed_game_state_buffer->header_copy), destination, &decompressed_size, k_game_state_file_size,
            state->m_scratch_buffer_size, state->m_scratch_buffer);
        if (!decompressed)
            state->m_status = _game_state_compressor_decompression_failed;
        else
            loaded = true;
        loaded &= game_state_security_verify_signature_internal(0, false);
        game_globals_storage *game = tls_game_globals();
        bool in_progress = false;
        if (game && game->game_in_progress && !game->initializing && game->map_active)
            in_progress = true;
        if (in_progress && game_is_playback() && game->options.game_mode == _game_mode_multiplayer)
            saved_film_history_notify_initial_gamestate_loaded();
        tls_game_globals()->options.game_playback = (short)saved_state;
        tls_game_globals()->options.record_saved_film = false;
        restricted_region_handle_gamestate_load();
        game_state_call_after_load_procs(0);
        saved_film_manager_notify_gamestate_decompression_after_load_procs();
          }
          else
            state->m_status = _game_state_compressor_header_mismatch;
    }
    if (loaded)
        state->m_status = _game_state_compressor_idle;
    return loaded;
}


// @address 0x1ac730 ?get_memory_configuration@c_game_state_compressor_callback@@UAAXW4e_map_memory_configuration@@PAUs_optional_cache_user_memory_configuration@@@Z
void c_game_state_compressor_callback::get_memory_configuration(e_map_memory_configuration map_configuration, s_optional_cache_user_memory_configuration *out_memory_configuration)
{
    if (map_configuration == _map_memory_configuration_main_menu)
    {
        out_memory_configuration->maximum_size = 0;
        out_memory_configuration->maximum_priority = _optional_cache_user_can_fail;
        return;
    }
    out_memory_configuration->maximum_priority = _optional_cache_user_cant_fail_blocking;
    out_memory_configuration->maximum_size = 0x400000;
}


static __forceinline s_game_state_memory_mapping *game_state_memory_mapping()
{
    return &g_game_state_async_file_state;
}

static __forceinline bool game_state_save_type_uses_mapping(long save_type)
{
    return save_type == _map_memory_configuration_campaign || save_type == _map_memory_configuration_campaign_saved_film || save_type == _map_memory_configuration_campaign_epilogue;
}

static __forceinline bool game_state_save_type_loads_from_mapping(long save_type)
{
    return save_type == _map_memory_configuration_multiplayer_saved_film || save_type == _map_memory_configuration_campaign_saved_film;
}

void c_game_state_saving_optional_cache_callback::get_memory_configuration(e_map_memory_configuration configuration, s_optional_cache_user_memory_configuration *memory_configuration)
{
    if (game_state_save_type_uses_mapping(configuration))
    {
        memory_configuration->maximum_priority = _optional_cache_user_cant_fail_blocking;
        memory_configuration->maximum_size = game_state_memory_mapping()->save_buffer_size;
    }
    else
    {
        memory_configuration->maximum_priority = _optional_cache_user_can_fail;
        memory_configuration->maximum_size = 0;
    }
}

void c_game_state_loading_optional_cache_callback::get_memory_configuration(e_map_memory_configuration configuration, s_optional_cache_user_memory_configuration *memory_configuration)
{
    if (game_state_save_type_uses_mapping(configuration) || game_state_save_type_loads_from_mapping(configuration))
    {
        memory_configuration->maximum_priority = _optional_cache_user_cant_fail_blocking;
        memory_configuration->maximum_size = game_state_memory_mapping()->save_buffer_size;
    }
    else
    {
        memory_configuration->maximum_priority = _optional_cache_user_can_fail;
        memory_configuration->maximum_size = 0;
    }
}


int game_state_compute_hash_async(void)
{
    game_state_security_write_signature(0, g_game_state_async_file_state.async_save_address);
    __lwsync();
    _InterlockedExchange(&g_game_state_async_file_state.hash_done.value, 1);
    return _async_completion_done;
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
template const char *c_static_string<1536>::print(const char *format, ...);

static __forceinline unsigned long data_decompressed_size(const void *compressed_buffer,unsigned long compressed_size) {
    unsigned long result=0;
    if(compressed_size>=4) result=*(const unsigned long *)compressed_buffer;
    return result;
}
// @address 0x1fc3b0 ?runtime_data_decompress@@YA_NPBXKPAXPAKJJ1@Z
bool runtime_data_decompress(const void *compressed_buffer,
    unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, long maximum_decompressed_size, long scratch_size, void *scratch_buffer)
{
    bool success=false;
    s_memory_pool *pool=fixed_memory_pool_new("zlib pool",scratch_buffer,scratch_size,k_memory_pool_no_callback);
    if(pool) {
        s_blam_zlib_memory memory;
        blam_zlib_initialize(pool,&memory);
        *decompressed_size=data_decompressed_size(compressed_buffer,compressed_size);
        if (uncompress2((unsigned char *)decompressed_buffer, decompressed_size, (const unsigned char *)compressed_buffer + 4, compressed_size,
                blam_zlib_malloc, blam_zlib_free, &memory) == 0)
            success = true;
        blam_zlib_dispose(&memory);
    }
    return success;
}


static __forceinline s_game_state_file_handle game_state4_file_handle(void *value) { s_game_state_file_handle result = {value}; return result; }
static __forceinline s_file_handle game_state_make_file_handle(void *value) { s_file_handle result = {value}; return result; }
// 0x1d6118
void game_state_update_async_save(void *)
{
    bool finished = false;
    s_async_task task;
    switch (g_game_state_async_file_state.async_save_state)
    {
    case 2:
    {
        memset(&task, 0, sizeof(task));
        g_game_state_async_file_state.async_save_state = 3;
        __lwsync();
        _InterlockedExchange(&g_game_state_async_file_state.hash_done.value, 0);
        long result = ::async_task_add_ex(_async_priority_important_non_blocking, &task, _async_category_saved_games,
            (e_async_completion (*)(s_async_task *))game_state_compute_hash_async,
            &g_game_state_async_file_state.hash_done, true);
        g_game_state_async_file_state.async_task_id = result;
        if (result == -1) {
#if !defined(_XBOX) || defined(__clang__)
            PD_EVENT(PD_SAVE, 1, -1, 0, 0);
#endif
            saved_game_files_cancel_async_autosave();
            finished = 1;
        }
        break;
    }
    case 3:
    {
        long sync_value = g_game_state_async_file_state.hash_done.value;
        __lwsync();
        if (sync_value == 0)
            break;
        long slot = g_game_state_async_file_state.save_slot;

        g_game_state_async_file_state.async_task_id = -1;
        c_write_position_flags flags;
        ((long (*)(s_game_state_file_handle, void *, long, unsigned long, c_write_position_flags, long, long, bool,
            c_synchronized_long *, c_synchronized_long *))async_write_position_ex)(
            game_state4_file_handle(g_game_state_async_file_state.file_handles[slot]),
                g_game_state_async_file_state.async_save_address,
            g_game_state_async_file_state.save_buffer_size, 0, flags, 8, 5, true,
            &g_game_state_async_file_state.bytes_written,
            &g_game_state_async_file_state.write_done);
        g_game_state_async_file_state.async_save_state = 4;
    }
    // fall through: the write just started may already be done
    case 4:
    {
        long pending = g_game_state_async_file_state.write_done.value;
        __lwsync();
        if (pending != 0)
        {
            long written = g_game_state_async_file_state.bytes_written.value;
            __lwsync();
            g_game_state_async_file_state.slot_valid[g_game_state_async_file_state.save_slot] =
                (g_game_state_async_file_state.save_buffer_size - written == 0);
#if !defined(_XBOX) || defined(__clang__)
            if (written == g_game_state_async_file_state.save_buffer_size) PD_ADD(PM_SAVES, 1);
            else PD_ADD(PM_STORAGE_ERRORS, 1);
            PD_EVENT(PD_SAVE, 2, g_game_state_async_file_state.save_slot, written,
                     g_game_state_async_file_state.save_buffer_size);
#endif
            if (g_game_state_async_file_state.slot_valid[g_game_state_async_file_state.save_slot]
                && saved_game_files_has_prepared_async_autosave())
            {
                if (saved_game_files_start_async_autosave_commit(g_game_state_async_file_state.async_save_address)) {
                    g_game_state_async_file_state.async_save_state = 5;
                    break;
                }
            } else {
                saved_game_files_cancel_async_autosave();
            }
            finished = 1;
        }
        break;
    }
    case 5:
    {
        if (saved_game_files_is_async_autosave_commit_done()) {
            saved_game_files_finish_async_autosave();
            finished = 1;
        }
        break;
    }
    default:
        finished = 1;
        break;
    }
    if (finished != 0)
    {
        ::_optional_cache_free(_optional_cache_user_game_state_saving, g_game_state_async_file_state.async_save_address);
        g_game_state_async_file_state.async_save_address = 0;
        g_game_state_async_file_state.async_save_state = 0;
    }
}


void c_game_state_saving_optional_cache_callback::idle(const void *memory)
{
    game_state_update_async_save(const_cast<void *>(memory));
}

void c_game_state_saving_optional_cache_callback::terminate(const void *memory)
{
    game_state_wait_for_async_save(const_cast<void *>(memory));
}

void game_state_wait_for_async_save(void *buffer)
{
    while (g_game_state_async_file_state.async_save_address != 0)
    {
        game_state_update_async_save(buffer);
        if (g_game_state_async_file_state.async_save_address == 0)
            break;
        SwitchToThread();
    }
}

#if !defined(_XBOX) || defined(__clang__)
// A controller can sign out after the targets have been chosen but before
// the hash or cache write completes. Let the normal save owner finish first.
extern "C" void game_state_drain_prepared_checkpoint()
{
    const long state = g_game_state_async_file_state.async_save_state;
    if (state >= 2 && state <= 4 && g_game_state_async_file_state.async_save_address)
        game_state_wait_for_async_save(g_game_state_async_file_state.async_save_address);
}
#endif

// @address 0x77dd90 ?g_game_state_saving_optional_cache_callback@@3Vc_game_state_saving_optional_cache_callback@@A
// PC build only: on Xbox the image holds the object's vtable word (0x3cb88) and nothing in
// this unit constructs it.
#if !defined(_XBOX) || defined(__clang__)
c_game_state_saving_optional_cache_callback g_game_state_saving_optional_cache_callback;
#endif

// @address 0x1e62c0 game_state_write_to_file
extern "C" void game_state_write_to_file(int p0)
{
    if (g_game_state_async_file_state.async_save_address != 0)
        game_state_wait_for_async_save(g_game_state_async_file_state.async_save_address);
    g_game_state_async_file_state.save_slot = p0;
    g_game_state_async_file_state.slot_valid[p0] = 0;
    const bool autosave = g_game_state_checkpoint_autosave_armed && game_state_should_autosave_checkpoint();
    g_game_state_checkpoint_autosave_armed = false;
    g_game_state_async_file_state.async_save_address = _optional_cache_try_to_allocate(
        _optional_cache_user_game_state_saving, _optional_cache_user_cant_fail_blocking, g_game_state_async_file_state.save_buffer_size, &g_game_state_saving_optional_cache_callback);
    if (g_game_state_async_file_state.async_save_address != 0)
    {
        g_game_state_async_file_state.async_save_state = 1;
        g_game_state_async_file_state.async_task_id = -1;
        __lwsync();
        _InterlockedExchange(&g_game_state_async_file_state.hash_done.value, 0);
        __lwsync();
        _InterlockedExchange(&g_game_state_async_file_state.write_done.value, 0);
        __lwsync();
        _InterlockedExchange(&g_game_state_async_file_state.bytes_written.value, 0);
        memcpy(g_game_state_async_file_state.async_save_address,
            g_game_state_async_file_state.primary_buffer_address, g_game_state_async_file_state.save_buffer_size);
        if (autosave)
            saved_game_files_prepare_async_autosave((const game_state_header *)g_game_state_async_file_state.primary_buffer_address);
        else
            saved_game_files_cancel_async_autosave();
        g_game_state_async_file_state.async_save_state = 2;
        game_state_update_async_save(g_game_state_async_file_state.async_save_address);
        return;
    }
    game_state_security_write_signature(0, 0);
    c_synchronized_long done(0);
    c_synchronized_long bytes_written(0);
    c_write_position_flags flags;
    s_game_state_file_handle file = game_state4_file_handle(g_game_state_async_file_state.file_handles[p0]);
    async_write_position_ex(file.value, g_game_state_async_file_state.primary_buffer_address,
        g_game_state_async_file_state.save_buffer_size, 0,
        flags, _async_category_saved_games, _async_priority_blocking_below_sound, true, &bytes_written, &done);
    internal_async_yield_until_done(&done, simple_yield_function, 1, 0, 0, 0);
    g_game_state_async_file_state.slot_valid[p0] = (bytes_written.peek() == g_game_state_async_file_state.save_buffer_size);
    if (g_game_state_async_file_state.slot_valid[p0] && autosave)
    {
        saved_game_files_write_saved_game_state(
            (const game_state_header *)g_game_state_async_file_state.primary_buffer_address,
            sizeof(game_state_header),
            g_game_state_async_file_state.primary_buffer_address,
            k_game_state_file_size);
    }
}

// @address 0x77dd94 ?g_game_state_loading_optional_cache_callback@@3Vc_game_state_loading_optional_cache_callback@@A
// PC build only: on Xbox both slots are the shared empty body at 0x5bec98 and the image
// holds the object's vtable word (0x3cb94).
#if !defined(_XBOX) || defined(__clang__)
void c_game_state_loading_optional_cache_callback::idle(const void *memory)
{
}

void c_game_state_loading_optional_cache_callback::terminate(const void *memory)
{
}

c_game_state_loading_optional_cache_callback g_game_state_loading_optional_cache_callback;

// Reads use a temporary allocation when the cache can't lend us a slot.
// A short read or invalid digest must never replace the running game.
static void game_state_release_load_buffer(void *buffer)
{
    if (g_game_state_async_file_state.load_buffer_address)
        _optional_cache_free(_optional_cache_user_game_state_loading, buffer);
    else
        free(buffer);
    g_game_state_async_file_state.load_buffer_address = 0;
}
#endif


// @address 0x1e6448 game_state_read_from_file
extern "C" bool game_state_read_from_file(long index, unsigned long flags)
{
    bool success = false;
    void *pending = g_game_state_async_file_state.async_save_address;
    if (pending != 0)
        game_state_wait_for_async_save(pending);
    if (g_game_state_async_file_state.slot_valid[index] != 0)
    {
        void *buffer = _optional_cache_try_to_allocate(
            _optional_cache_user_game_state_loading, _optional_cache_user_cant_fail_blocking, g_game_state_async_file_state.save_buffer_size, &g_game_state_loading_optional_cache_callback);
        g_game_state_async_file_state.load_buffer_address = buffer;
#if !defined(_XBOX) || defined(__clang__)
        if (!buffer)
            buffer = malloc(k_game_state_file_size);
        if (!buffer)
            return false;
#else
        if (buffer == 0)
        {
            game_state_call_before_load_procs(flags);
            main_loop_pregame_disable(1);
        }
#endif
        c_synchronized_long done(0);
        c_synchronized_long bytes_read(0);
        async_read_position(g_game_state_async_file_state.file_handles[index],
            buffer != 0 ? buffer : g_game_state_async_file_state.primary_buffer_address,
                g_game_state_async_file_state.save_buffer_size, 0, _async_category_saved_games, _async_priority_blocking_generic,
            &bytes_read, &done);
        internal_async_yield_until_done(&done, simple_yield_function, 0, 0, 0, 0);
        success = bytes_read.peek() == g_game_state_async_file_state.save_buffer_size;
        if (buffer != 0)
        {
            if (success)
            {
                success = game_state_security_verify_signature_internal((game_state_header *)buffer, false) & success;
                if (success)
                {
                    game_state_call_before_load_procs(flags);
                    memcpy(g_game_state_async_file_state.primary_buffer_address, buffer,
                        g_game_state_async_file_state.save_buffer_size);
                    restricted_region_handle_gamestate_load();
                    game_state_call_after_load_procs(flags);
                }
            }
#if !defined(_XBOX) || defined(__clang__)
            game_state_release_load_buffer(buffer);
#else
            _optional_cache_free(_optional_cache_user_game_state_loading, g_game_state_async_file_state.load_buffer_address);
            g_game_state_async_file_state.load_buffer_address = 0;
#endif
        }
        else
        {
            bool valid = game_state_security_verify_signature_internal(0, false);
            success = valid & success;
            restricted_region_handle_gamestate_load();
            game_state_call_after_load_procs(flags);
            main_loop_pregame_disable(0);
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    PD_EVENT(PD_SAVE, 3, index, success, flags);
#endif
    return success;
}


// @address 0x1e5d30 game_state_close_save_files
extern "C" void game_state_close_save_files(void)
{
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_saving].callback = 0;
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_loading].callback = 0;
    if (g_game_state_async_file_state.storage_mode != _game_state_storage_memory)
    {
        c_synchronized_long done(0);
        for (short i = 0; (unsigned short)i < 2; i++)
        {
            async_close_file(game_state_make_file_handle(g_game_state_async_file_state.file_handles[i]),
                _async_category_saved_games, _async_priority_blocking_generic, &done);
            internal_async_yield_until_done(&done, simple_yield_function, 0, 0, 0, 0);
        }
        if (g_utility_drive_mounted != 0)
            XFlushUtilityDrive();
        g_game_state_async_file_state.slot_valid[2] = 0;
    }
    else if (g_game_state_async_file_state.memory_save_address != 0)
    {
        g_game_state_async_file_state.memory_save_address = 0;
    }
}


// 0x1d6948

// Shipped-image .rdata word at 0x340a4: the 32767 bound game_results_clamp_high loads.
// Hosted in this TU (which never reads it): a same-TU visible initializer folds the clamp's
// .rdata load into `li r11, 32767` plus a stack spill; the load must survive.
// @rdata 0x820346a4..0x820346a4
// @address 0x346a4 k_maximum_team_score
const long k_maximum_team_score = 32767;
// @rdata-end

// The render fence id game_state_call_before_load_procs blocks on; the image holds -1 (idle).
// @address 0x757664 g_game_state_render_fence
extern "C" {
volatile int g_game_state_render_fence = -1;
}

#if !defined(_XBOX) || defined(__clang__)
// The Xbox address aliases reach the same fence and shader allocation.
extern "C" {
s_contrail_layout g_gpu_particle_export_state = { g_game_state_render_fence, g_rasterizer_gpr_allocation };
s_contrail_layout g_rasterizer_particle_submission_state = { g_game_state_render_fence, g_rasterizer_gpr_allocation };
}
#endif

// The image's five after-load handlers in slot order (0x74b13c..0x74b150).
// @address 0x76b174 before_load_procs
extern "C" {
void (*before_load_procs[5])(long) =
{
    havok_save_to_game_state,
    game_state_reset_mapping,
    game_sound_clear,
    (void (*)(long))bink_playback_prepare_for_game_state_load,
    simulation_prepare_to_load_saved_game
};
}

// @address 0x1e67a0 game_state_call_before_load_procs
extern "C" void game_state_call_before_load_procs(int game_state_proc_flags)
{
    int fence;
    long token;
    int *marks;
    g_game_state_proc_globals.thread_inlock_token = ::_internal_halt_render_thread_and_lock_resources("..\\saved_games\\game_state_procs.cpp", 0x134);
    fence = g_game_state_render_fence;
    D3DDevice_IsFencePending(fence);
    D3DDevice_BlockOnFence(fence);
    g_game_state_proc_globals.state.set(1);
    token = ::tag_resources_lock_game();
    for (short i = 0; (unsigned short)i < 5; ++i)
        before_load_procs[i](game_state_proc_flags);
    ::tag_resources_unlock_game(token);
    _InterlockedExchange(&g_game_state_locked.value, 1);
    marks = (int *)&game_state_current_header()->gamestate_hash;
    memset(marks, 0xdd, sizeof(game_state_current_header()->gamestate_hash));
}


void game_state_shell_dispose(void)
{
    if (g_game_state_async_file_state.async_save_address != 0)
        game_state_wait_for_async_save(g_game_state_async_file_state.async_save_address);
    saved_game_files_wait_for_async_autosave(-1);
    g_game_state_checkpoint_autosave_armed = false;
    g_game_state_autosave_rollback_pending = false;
    restricted_region_unlock_primary(k_game_state_header_region);
    restricted_region_unlock_primary(k_game_state_update_region);
    restricted_region_unlock_primary(k_game_state_render_region);
    restricted_region_unlock_primary(k_game_state_shared_region);
    restricted_region_destroy(k_game_state_header_region);
    restricted_region_destroy(k_game_state_update_region);
    restricted_region_destroy(k_game_state_render_region);
    restricted_region_destroy(k_game_state_shared_region);
#if !defined(_XBOX) || defined(__clang__)
    g_checkpoint_array_owners.reset(0);
#endif
    g_game_state_async_file_state.address = 0;
    g_game_state_async_file_state.size = 0;
    g_game_state_async_file_state.primary_buffer_address = 0;
    g_game_state_async_file_state.primary_buffer_capacity = 0;
    g_game_state_async_file_state.allocated = 0;
    ((c_allocation_base *)&g_runtime_state_allocation)->deallocate(game_state_globals.game_state_compressor.m_scratch_buffer);
    if (game_state_globals.game_state_compressor.m_compressed_game_state_buffer)
        ::_optional_cache_free(_optional_cache_user_game_state_compressor, game_state_globals.game_state_compressor.m_compressed_game_state_buffer);
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_compressor].callback = 0;
    game_state_globals.game_state_compressor.m_compressed_game_state_buffer = 0;
    game_state_globals.game_state_compressor.m_compressed_game_state_buffer_size = 0;
    game_state_globals.game_state_compressor.m_scratch_buffer = 0;
    game_state_globals.game_state_compressor.m_scratch_buffer_size = 0;
    game_state_globals.game_state_compressor.m_compressed_game_state_size = 0;
    game_state_globals.game_state_compressor.m_locked = false;
    game_state_globals.game_state_compressor.m_lock_pending = false;
    game_state_globals.game_state_compressor.m_status = _game_state_compressor_idle;
    game_state_close_save_files();
    memset(&game_state_globals, 0, sizeof(game_state_globals));
}

// @address 0x1201f0c g_director_globals

static __forceinline bool game_state_user_is_active(long user)
{
    bool result = false;
    if (user != -1)
        result = player_mapping_globals->output_user_player_mapping[user] + 1 != 0;
    return result;
}
// @address 0x1f2340 saved_film_manager_notify_gamestate_decompression_after_load_procs
extern "C" void saved_film_manager_notify_gamestate_decompression_after_load_procs(void)
{
    game_globals_storage *game_globals = tls_game_globals();
    if (game_in_progress_inline() && game_is_playback()) {
        if (game_globals->options.game_mode == _game_mode_campaign)
            game_state_save();
        long lock = ::tag_resources_lock_game();
        if (game_is_playback())
            players_rebuild_user_mapping(1);
        ::tag_resources_unlock_game(lock);
        memset(&saved_film_manager_globals.authored_cam_set_for_user, 0, sizeof(saved_film_manager_globals.authored_cam_set_for_user));
        for (long user = 0; user < 4; user++) {
            if (!game_state_user_is_active(user))
                continue;
            // match: 0x1f2340: a plain pointer local swaps the directors[user] address add to add r3,r11,r30.
            s_director_globals *const &controllers = tls_director_globals();
            c_director *user_director = controllers->directors[user].get_director();
            if (user_director->get_type() == _director_mode_saved_film) {
                s_director_globals *g = tls_director_globals();
                c_saved_film_director *director = static_cast<c_saved_film_director *>(g->directors[user].get_director());
                director->m_speed_controlled_by_trigger = false;
                float f0 = -g_camera_globals.saved_film_rewind_fade_in_time;
                g->fade_timer = f0;
                g->fade_maximum = f0;
            }
        }
    }
}

static __forceinline unsigned char game_state_saved_file_valid(long index)
{
    unsigned char valid;
    if (g_game_state_async_file_state.storage_mode != _game_state_storage_memory) {
        if (g_game_state_async_file_state.async_save_address != 0)
            game_state_wait_for_async_save(g_game_state_async_file_state.async_save_address);
        valid = g_game_state_async_file_state.slot_valid[index];
    } else {
        valid = g_game_state_async_file_state.memory_save_valid;
    }
    return valid;
}
// @address 0x1ab488 ?game_state_revert@@YAXK@Z
#if !defined(_XBOX) || defined(__clang__)
static bool game_state_try_revert(unsigned long flags, bool for_exit)
#else
void game_state_revert(unsigned long flags)
#endif
{
#if !defined(_XBOX) || defined(__clang__)
    PD_EVENT(PD_CHECKPOINT, 3, game_state_globals.current_saved_game_index, flags, game_state_globals.saved_game_valid);
#endif
    bool reverted = false;
    if (game_state_globals.saved_game_valid && game_state_saved_file_valid(game_state_globals.current_saved_game_index)) {
        game_state_header header;
        memcpy(&header, &game_state_globals.saved_game_header[game_state_globals.current_saved_game_index], sizeof(header));
        if (game_state_header_valid(&header)
            && game_state_header_prepare_to_load(&header, true, false, 0)
            && game_state_header_matches(game_state_current_header(), &header)) {
            unsigned long base = (flags & FLAG(_game_state_revert_by_scripting_bit)) << 4;
            unsigned long load_flags = base | 32;
            bool second = ((flags >> _game_state_revert_keep_playing_cinematic_outros_bit) & 1) != 0;
            if (!second)
                load_flags = base & ~32u;
            bool loaded;
            if (g_game_state_async_file_state.storage_mode != _game_state_storage_memory) {
                loaded = game_state_read_from_file(game_state_globals.current_saved_game_index, load_flags);
            } else {
                bool success = false;
                if (g_game_state_async_file_state.memory_save_valid
                    && game_state_security_verify_signature_internal((game_state_header *)g_game_state_async_file_state.memory_save_address, false)) {
                    game_state_call_before_load_procs(load_flags);
                    memcpy(g_game_state_async_file_state.primary_buffer_address,
                        g_game_state_async_file_state.memory_save_address, g_game_state_async_file_state.save_buffer_size);
                    restricted_region_handle_gamestate_load();
                    game_state_call_after_load_procs(load_flags);
                    success = true;
                }
                loaded = success;
            }
            if (loaded && game_state_header_matches(game_state_current_header(), &header)) {
                players_update_for_checkpoint();
                if (game_in_progress_inline())
                    simulation_globals_get()->watcher->m_game_revert_occurred = true;
                reverted = true;
            }
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    PD_EVENT(PD_RESTORE, game_state_globals.current_saved_game_index, reverted, flags, g_game_state_async_file_state.storage_mode);
    if (!reverted) PD_EVENT(PD_BLOCK, 1, game_state_globals.current_saved_game_index, flags, 0);
    // A map reset deletes the campaign slot. Only gameplay reverts may
    // request one when restoration fails.
    if (!reverted && !for_exit) {
#else
    if (!reverted) {
#endif
        main_globals.reset_map = true;
        main_globals.reset_map_random_seed = false;
    }
    if (g_game_state_autosave_rollback_pending)
    {
        g_game_state_autosave_rollback_pending = false;
        if (reverted && main_globals.save_map_and_exit == 0 && game_state_should_autosave_checkpoint())
        {
            game_state_call_before_save_procs(0);
            memcpy(&game_state_globals.saved_game_header[game_state_globals.current_saved_game_index],
                game_state_current_header(), sizeof(game_state_globals.saved_game_header[0]));
            saved_game_files_write_saved_game_state(
                (const game_state_header *)game_state_current_header(),
                sizeof(game_state_header),
                game_state_globals.base_address,
                k_game_state_file_size);
            game_state_call_after_save_procs(0);
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    return reverted;
#endif
}

#if !defined(_XBOX) || defined(__clang__)
void game_state_revert(unsigned long flags)
{
    game_state_try_revert(flags, false);
}

static void game_state_restore_and_write_checkpoint()
{
    if (!game_state_try_revert(0, true)) {
        g_checkpoint_protected = true;
        guide_toast_post(GUIDE_TOAST_NOTICE, "Could not restore checkpoint",
            "No checkpoint was overwritten.", "", "");
        return;
    }

    game_state_call_before_save_procs(0);
    const bool saved = saved_game_files_try_write_checkpoint(
        (const game_state_header *)game_state_globals.base_address,
        game_state_globals.base_address, k_game_state_file_size);
    game_state_call_after_save_procs(0);
    if (!saved)
        guide_toast_post(GUIDE_TOAST_NOTICE, "Could not save campaign",
            "Check your profile and storage space.", "", "");
}

extern "C" void game_state_save_for_exit(void)
{
    if (g_checkpoint_protected)
        return;
    // Save and Quit restores the live world just like Revert. Even a solo host
    // can tick again before teardown, with units that came back from the save.
    // Rebuild after writing so new replication IDs stay out of the checkpoint.
    simulation_campaign_state_host_reload_begin();
    game_state_restore_and_write_checkpoint();
    simulation_campaign_state_host_reload_end();
}
#endif

// @address 0x1abdc8 game_state_header_prepare_to_load
extern "C" unsigned char game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps,
    bool *out_changed_maps)
{
    unsigned char result = true;
    if (!allow_networking) {
        if ((*network_life_cycle_globals_get()).manager.get_current_state() == _life_cycle_state_in_game)
            (*network_life_cycle_globals_get()).life_cycle_state_handler_in_game.get_flags().bits |= FLAG(_life_cycle_state_handler_in_game_core_load_pending);
        network_life_cycle_end();
    }
    header->options.game_simulation = _game_simulation_local;
    header->options.game_playback = _game_playback_none;
    game_state_current_header()->options.game_simulation = _game_simulation_local;
    game_globals_storage *game = tls_game_globals();
    if (!(game_in_progress_inline() &&
          game_options_match(&game->options, &header->options))) {
        if (allow_change_maps) {
            if (out_changed_maps)
                *out_changed_maps = true;
            result = main_game_change_immediate(&header->options);
        } else {
            result = false;
        }
    }
    bool loaded = result && scenario_prepare_for_game_state_revert(&header->scenario_game_state);
    if (loaded) {
        long zone_set = global_zone_set_index;
        unsigned long active_bsps = g_active_structure_bsp_mask;
        long non_bsp = g_active_designer_zone_mask;
        long touched = g_touched_structure_bsp_mask;
        long designer = g_active_cinematic_zone_mask;
        long cinematic = g_touched_cinematic_zone_mask;
        s_scenario_game_state *scenario_game_state = &game_state_current_header()->scenario_game_state;
        scenario_game_state->flags = FLAG(_scenario_using_designer_zones_bit);
        scenario_game_state->zone_set_index = zone_set;
        scenario_game_state->active_bsp_mask = active_bsps;
        scenario_game_state->designer_zone_mask = non_bsp;
        scenario_game_state->touched_bsp_mask = touched;
        scenario_game_state->cinematic_zone_mask = designer;
        scenario_game_state->touched_cinematic_zone_mask = cinematic;
    }
    return loaded;
}


#if !defined(_XBOX) || defined(__clang__)
// PC: a solo save made on another machine carries that machine's address, and a player identifier made from it.
// The simulation would not find its player in this session and would end the game, so both become this machine's.
static const game_player_options *game_state_get_solo_player(const game_options *options)
{
    if (game_state_count_options_players(options) == 1) {
        for (long i = 0; i < 16; i++) {
            if (options->players[i].valid)
                return &options->players[i];
        }
    }
    return 0;
}

static void game_state_replace_machine(s_machine_identifier *machine, const s_machine_identifier *from, const s_machine_identifier *to)
{
    if (memcmp(machine, from, sizeof(*machine)) == 0)
        *machine = *to;
}

static void game_state_move_solo_options(game_options *options, const game_player_options *from, const game_player_options *to)
{
    for (long i = 0; i < 16; i++) {
        game_state_replace_machine(&options->machines.machine_identifiers[i], &from->machine_identifier, &to->machine_identifier);
        if (options->players[i].valid) {
            game_state_replace_machine(&options->players[i].machine_identifier, &from->machine_identifier, &to->machine_identifier);
            options->players[i].player_identifier = to->player_identifier;
        }
    }
    game_state_replace_machine(&options->machines.local_machine_identifier, &from->machine_identifier, &to->machine_identifier);
}

static void game_state_move_solo_save_to_player(const game_player_options *local_player)
{
    const game_player_options *solo_player = game_state_get_solo_player(&game_state_current_header()->options);
    if (solo_player == 0 || memcmp(&solo_player->machine_identifier, &local_player->machine_identifier, sizeof(s_machine_identifier)) == 0)
        return;
    const game_player_options saved_player = *solo_player;
    players_global_data *players = tls_players_globals();
    for (long i = 0; i < 16; i++)
        game_state_replace_machine(&players->machine_identifiers[i], &saved_player.machine_identifier, &local_player->machine_identifier);
    game_state_replace_machine(&players->local_machine_identifier, &saved_player.machine_identifier, &local_player->machine_identifier);
    c_data_iterator<player_datum> iterator;
    iterator.begin(tls_player_data());
    while (iterator.next()) {
        game_state_replace_machine(&iterator.get_datum()->machine_identifier, &saved_player.machine_identifier, &local_player->machine_identifier);
        iterator.get_datum()->player_identifier = local_player->player_identifier;
    }
    for (long i = 0; i < 4; i++) {
        // Campaign scoring finds the player's score by the identifier.
        unsigned char *scored_player = g_campaign_metagame_runtime_globals->stats[i].player_identifier;
        if (memcmp(scored_player, &saved_player.player_identifier, sizeof(s_player_identifier)) == 0)
            memcpy(scored_player, &local_player->player_identifier, sizeof(s_player_identifier));
    }
    game_state_move_solo_options(&tls_game_globals()->options, &saved_player, local_player);
    game_state_move_solo_options(&game_state_current_header()->options, &saved_player, local_player);
}
#endif

// @address 0x1ab6d0 ?game_state_try_and_load_from_persistent_storage@@YAXW4e_controller_index@@@Z
void game_state_try_and_load_from_persistent_storage(e_controller_index controller_index)
{
    bool loaded = false;
    bool game_changed = false;
    game_state_header header;
    if (saved_game_files_get_saved_game_state_header_blocking(controller_index, &header, sizeof(header))
        && game_state_header_valid(&header)
        && game_state_header_matches_current_network_session_settings((const game_state_header *)&header)
        && game_state_header_prepare_to_load(&header, true, true, &game_changed)
        && game_state_header_matches(game_state_current_header(), &header))
    {
#if !defined(_XBOX) || defined(__clang__)
        const game_player_options *solo_player = game_state_get_solo_player(&tls_game_globals()->options);
        const bool solo = solo_player != 0;
        game_player_options local_player;
        if (solo)
            local_player = *solo_player;
#endif
        void *buffer = _optional_cache_try_to_allocate(
            _optional_cache_user_game_state_loading, _optional_cache_user_cant_fail_blocking, g_game_state_async_file_state.save_buffer_size, &g_game_state_loading_optional_cache_callback);
        g_game_state_async_file_state.load_buffer_address = buffer;
#if !defined(_XBOX) || defined(__clang__)
        if (!buffer)
            buffer = malloc(k_game_state_file_size);
#endif
        if (buffer != 0)
        {
            if (saved_game_files_get_saved_game_state_header(controller_index, (game_state_header *)buffer, k_game_state_file_size)
#if !defined(_XBOX) || defined(__clang__)
                // The two files must describe the same checkpoint generation.
                && memcmp(&header.gamestate_hash, &((game_state_header *)buffer)->gamestate_hash,
                    sizeof(header.gamestate_hash)) == 0
#endif
                && game_state_security_verify_signature_internal((game_state_header *)buffer, false))
            {
#if !defined(_XBOX) || defined(__clang__)
                // Resume swaps the new mission's objects for the checkpoint's, just like Revert. The host's
                // replication would still name the old ones, and its first tick would read them as the wrong type.
                simulation_campaign_state_host_reload_begin();
#endif
                game_state_call_before_load_procs(FLAG(_rebuild_players_bit) | FLAG(_disable_campaign_metagame_bit));
                memcpy(game_state_globals.base_address, buffer, k_game_state_file_size);
                restricted_region_handle_gamestate_load();
#if !defined(_XBOX) || defined(__clang__)
                if (solo)
                    game_state_move_solo_save_to_player(&local_player);
#endif
                game_state_call_after_load_procs(FLAG(_rebuild_players_bit) | FLAG(_disable_campaign_metagame_bit));
                loaded = true;
            }
#if !defined(_XBOX) || defined(__clang__)
            game_state_release_load_buffer(buffer);
#else
            _optional_cache_free(_optional_cache_user_game_state_loading, g_game_state_async_file_state.load_buffer_address);
            g_game_state_async_file_state.load_buffer_address = 0;
#endif
        }
#if defined(_XBOX) && !defined(__clang__)
        else
        {
            game_state_call_before_load_procs(0x404);
            bool read_ok = saved_game_files_get_saved_game_state_header(controller_index,
                (game_state_header *)game_state_globals.base_address, k_game_state_file_size);
            bool valid = game_state_security_verify_signature_internal(0, false);
            loaded = valid & read_ok;
            restricted_region_handle_gamestate_load();
#if !defined(_XBOX) || defined(__clang__)
            if (solo)
                game_state_move_solo_save_to_player(&local_player);
#endif
            game_state_call_after_load_procs(0x404);
        }
#endif
        if (loaded)
        {
            if (saved_film_manager_globals.saved_film.get_film_state() == _saved_film_open_for_write)
                saved_film_manager_notify_gamestate_load();
            game_state_save();
#if !defined(_XBOX) || defined(__clang__)
            // After the save, as in Save and Quit: new replication IDs stay out of the checkpoint.
            simulation_campaign_state_host_reload_end();
#endif
            game_state_globals.loaded_from_persistent_storage = true;
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    if (!loaded) {
        g_checkpoint_protected = true;
        g_game_state_checkpoint_autosave_armed = false;
        g_resume_menu_pending = true;
        guide_toast_post(GUIDE_TOAST_NOTICE, "Could not resume campaign",
            "Your checkpoint was left untouched.", "", "Returning to the main menu.");
    }
#else
    if (!loaded && game_changed)
        main_menu_launch();
#endif
}

// @address 0x980668 main_game_globals

// @address 0x948a8 main_game_change_update
extern "C" void main_game_change_update()
{
    if (main_game_globals.map_advance_pending) {
        bool metagame_blocks_change = false;
        if (g_campaign_metagame_runtime_globals != 0) {
            long flags = g_campaign_metagame_runtime_globals->flags;
            if ((flags & FLAG(s_campaign_metagame_runtime_globals::_initialized_bit)) != 0)
                metagame_blocks_change = ((unsigned long)flags >> s_campaign_metagame_runtime_globals::_postgame_in_progress_bit) & 1;
        }
        if (metagame_blocks_change == 0) {
            if (game_is_playback()) {
                c_gui_screen_widget *screen = g_window_manager.get_screen_by_name(_console_window, _string_id_gui__carnage_report);
                if (screen != 0)
                    screen->transition_out_with_transition_type(_transition_out_normal, _screen_transition_type_normal);
            } else {
                if (tls_game_globals() != 0 && game_state_is_local_saveable_campaign(&tls_game_globals()->options))
                    game_state_delete_campaign_session_autosave(&tls_game_globals()->options);
                bool advanced_to_next_level = false;
                if (game_in_progress() && tls_game_globals()->options.game_mode == _game_mode_campaign)
                    advanced_to_next_level = main_game_goto_next_level();
                if (advanced_to_next_level == false) {
                    bool session_is_established = false;
                    c_network_session *session = 0;
                    bool local_peer_is_leader = false;
                    bool has_session = false;
                    bool in_range;
                    if ((*network_life_cycle_globals_get()).initialized) {
                        long session_state = (*network_life_cycle_globals_get()).manager.m_active_squad_session->m_local_state;
                        // match: 0x948a8: value range assumption guides branch lowering
                        __assume(session_state >= 0 && session_state < 16);
                        if (session_state != _network_session_state_none) {
                            session = (*network_life_cycle_globals_get()).manager.m_active_squad_session;
                            has_session = true;
                        }
                    }
                    if (has_session) {
                        in_range = (unsigned long)session->m_local_state >= _network_session_state_peer_established && (unsigned long)session->m_local_state < _network_session_state_election;
                        if (in_range) {
                            session_is_established = true;
                            bool membership_has_local_leader = false;
                            if (session->m_session_membership.m_shared_network_membership.update_number != -1)
                                membership_has_local_leader = session->m_session_membership.local_peer_index()
                                    == session->m_session_membership.leader_peer_index();
                            local_peer_is_leader = membership_has_local_leader;
                        }
                    }
                    if (!session_is_established || local_peer_is_leader) {
                        if (!game_in_progress() || tls_game_globals()->options.game_mode != _game_mode_ui_shell)
                            simulation_abort_immediate(_simulation_abort_reason_failed_to_find_next_level);
                        if (user_interface_reset_networking_to_pregame() == false)
                            main_menu_launch();
                    }
                }
            }
            main_game_globals.map_advance_pending = false;
        }
    }
    if (main_game_globals.map_change_pending) {
        if (main_game_globals.map_change_pending_unload) {
            if (main_game_globals.game_loaded_status != _game_loaded_status_pregame)
                main_game_change_immediate(0);
        } else {
            main_game_change_immediate(&main_game_globals.pending_game_options);
        }
        main_game_globals.map_change_pending = false;
        main_game_globals.map_change_pending_unload = false;
        main_game_globals.map_change_timer = 0;
    }
#if !defined(_XBOX) || defined(__clang__)
    // main_menu_launch queues another map change. Do it after clearing
    // the campaign request above so the new request survives this frame.
    if (g_resume_menu_pending) {
        g_resume_menu_pending = false;
        main_menu_launch();
    }
#endif
}

// The sections the game state memory is carved into, in order.
enum e_game_state_section
{
    _game_state_section_header = 0,
    _game_state_section_update,
    _game_state_section_render,
    _game_state_section_shared,
    _game_state_section_shared_mirror0,
    _game_state_section_shared_mirror1
};

// The game state memory is carved into restricted sections, which back the four restricted regions.


// @address 0x76b838 g_game_state_compressor_optional_cache_callback
// PC build only: on Xbox update() is the shared empty body at 0x5bec98 and the image holds
// the object's vtable word (0x3ae74).
#if !defined(_XBOX) || defined(__clang__)
void c_game_state_compressor_callback::idle(const void *memory)
{
}

c_game_state_compressor_callback g_game_state_compressor_optional_cache_callback;
#endif

static __forceinline unsigned long game_state_crc_new(void)
{
    return 0xffffffff;
}

static __forceinline unsigned char *game_state_initialize_section(
    long section_index, unsigned char *starting_address, unsigned int size, long critical_section_id)
{
    g_restricted_section[section_index].initialize(starting_address, size, critical_section_id);
    return starting_address + size;
}

static __forceinline void game_state_restricted_region_create(
    long index, c_restricted_section *primary_section, long critical_section_index, c_restricted_memory_callbacks *callbacks)
{
    g_restricted_regions[index].initialize(index, primary_section, critical_section_index, callbacks);
}

static __forceinline void game_state_restricted_region_add_mirror(long index, c_restricted_section *mirror_section)
{
    g_restricted_regions[index].add_mirror(mirror_section);
}



// @address 0x1aa9b8 ?game_state_shell_initialize@@YAXXZ
void game_state_shell_initialize(void)
{
    g_game_state_proc_globals.state.set(0);
    game_state_globals.allocation_size_checksum = game_state_crc_new();

    c_allocation_base *allocator = (c_allocation_base *)&g_runtime_state_allocation;

    game_state_globals.game_state_compressor.m_scratch_buffer = allocator->allocate(0x4b000, "game-state-compression-scratch");
    game_state_globals.game_state_compressor.m_scratch_buffer_size = 0x4b000;
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_compressor].callback = &g_game_state_compressor_optional_cache_callback;
    game_state_globals.game_state_compressor.m_compressed_game_state_buffer = 0;
    game_state_globals.game_state_compressor.m_compressed_game_state_buffer_size = 0;
    game_state_globals.game_state_compressor.m_locked = false;
    game_state_globals.game_state_compressor.m_lock_pending = false;
    game_state_globals.game_state_compressor.m_status = _game_state_compressor_idle;
    game_state_globals.game_state_compressor.m_compressed_game_state_size = 0;

    if (g_utility_drive_mounted != 0)
    {
        g_game_state_async_file_state.storage_mode = _game_state_storage_file;
        game_state_create_or_open_file();
    }
    else
    {
        g_game_state_async_file_state.storage_mode = _game_state_storage_memory;
        g_game_state_async_file_state.memory_save_address = _physical_memory_malloc(_memory_stage_game_initialize, 0, k_game_state_file_size, 0, 0, -1);
    }
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_saving].callback = &g_game_state_saving_optional_cache_callback;
    g_optional_cache_globals.cache_users[_optional_cache_user_game_state_loading].callback = &g_game_state_loading_optional_cache_callback;

    unsigned char *address = game_state_initialize_section(_game_state_section_header, (unsigned char *)game_state_globals.base_address, 0x10000, k_crit_section_header_subsection);
    address = game_state_initialize_section(_game_state_section_update, address, 0x200000, k_crit_section_update_subsection);
    address = game_state_initialize_section(_game_state_section_render, address, 0x1d0000, k_crit_section_render_subsection);
    address = game_state_initialize_section(_game_state_section_shared, address, 0x400000, k_crit_section_shared_subsection);
    address = game_state_initialize_section(_game_state_section_shared_mirror0, address, 0x400000, k_crit_section_shared_subsection_mirror0);
    game_state_initialize_section(_game_state_section_shared_mirror1, address, 0x400000, k_crit_section_shared_subsection_mirror1);
    long buffer_count;
    if (g_utility_drive_mounted != 0)
        buffer_count = 2;
    else
        buffer_count = 1;
    game_state_globals.runtime_saved_game_storage_count = buffer_count;

    game_state_restricted_region_create(k_game_state_header_region, &g_restricted_section[_game_state_section_header], k_crit_section_header_region, &g_gamestate_deterministic_allocation_callbacks);
    game_state_restricted_region_create(k_game_state_update_region, &g_restricted_section[_game_state_section_update], k_crit_section_update_region, &g_gamestate_deterministic_allocation_callbacks);
    game_state_restricted_region_create(k_game_state_render_region, &g_restricted_section[_game_state_section_render], k_crit_section_render_region, &g_gamestate_nondeterministic_allocation_callbacks);
    game_state_restricted_region_create(k_game_state_shared_region, &g_restricted_section[_game_state_section_shared], k_crit_section_shared_region, &g_gamestate_deterministic_allocation_callbacks);
    game_state_restricted_region_add_mirror(k_game_state_shared_region, &g_restricted_section[_game_state_section_shared_mirror0]);
    game_state_restricted_region_add_mirror(k_game_state_shared_region, &g_restricted_section[_game_state_section_shared_mirror1]);

    restricted_region_lock_primary(k_game_state_header_region);
    restricted_region_lock_primary(k_game_state_update_region);
    restricted_region_lock_primary(k_game_state_render_region);
    restricted_region_lock_primary(k_game_state_shared_region);

    long header_member = g_restricted_regions[k_game_state_header_region].add_member(
        "header", "game_state_header", sizeof(game_state_header), 0,
            game_state_set_header_address, 0, 0);
    game_state_globals.header = (game_state_header *)restricted_region_get_member_address(k_game_state_header_region, header_member);
    game_state_globals.initialized = true;
}


c_synchronized_long g_game_state_unused_lock;
c_restricted_section g_restricted_section[7];
c_synchronized_long g_game_state_locked;
s_game_state_globals game_state_globals;
extern "C" {
s_game_state_memory_mapping g_game_state_async_file_state;
}
