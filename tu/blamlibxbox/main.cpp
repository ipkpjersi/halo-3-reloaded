#include "game/campaign_bots_hooks.h"
// blamlibxbox/main.obj: from the records 0x80278 0x84820 0x84af0 0xa3ea0 0x126b38 0x13f858 0x13f958 0x141ea0 0x142720 0x192420 0x1a8388 0x1a8398 0x1a83e8 0x1a8480 0x1a8838 0x1a8a08 0x1a8ed8 0x1a9678 0x1a9790 0x1a9940 0x1a9a68 0x1a9c08 0x1a9c70 0x1a9cd0 0x1a9da8 0x1a9e28 0x1a9f50 0x1a9fd8 0x1aa040 0x1aa0f0 0x1aa1d0 0x1aa240 0x1aa2e8 0x1aa350 0x1aa498 0x1aab08 0x1aac60 0x1aad00 0x1aade0 0x1aae88 0x1aaec0 0x1aaf60 0x1aaf78 0x1acce8 0x1acf10 0x1ad0f0 0x1ad158 0x1ad2d8 0x1ad470 0x1b2f48 0x1ba700 0x1ba720 0x1ba740 0x1e4828 0x1e4900 0x1e4a28 0x1e4a40 0x1e4c00 0x1e4ca8 0x1e4e30 0x1e7420 0x1f0630 0x211690 0x211810 0x211ab8 0x2197d0 0x2261a8 0x2263b8 0x2a7050 0x2a7188 0x2a74f0 0x2a7678 0x2a83c8 0x2a84e8 0x2a8798 0x2a8a60 0x2a8cc0 0x2a8da0 0x2a8e70 0x2a8f10 0x2a9058 0x2a9198 0x2a9308 0x2a9458 0x2a95a0 0x2a9708 0x2a9798 0x2a9898 0x2a9938 0x2a9b70 0x2a9e58 0x2a9f28 0x2aa040 0x2ff870 0x2ff8d8 0x44a9d8 0x46b000
// @address 0x91ac8 cache_files_copy_do_work
// @address 0x91dc8 main_loading_idle
// @address 0x119cb88 g_controller_globals
// @address 0x8295e0 g_simulation_globals
// @address 0x8c3f2c g_active_designer_zone_mask
// @address 0x8c3f30 g_active_cinematic_zone_mask
// @address 0x970410 saved_film_manager_globals
// @address 0x9907c0 g_optional_cache_globals
// @address 0x1201e80 game_globals
// @address 0x1201edc x_persistent_user_data
// @address 0x1201f5c x_persistent_global_data
// @address 0x1202078 g_object_message_queue
#include "simulation/simulation_watcher_types.h"
// @address 0x75e330 widget_type_definitions
#include "networking/simulation_netstats.h"
#include "main/port_profile.h"
#include "networking/simulation_campaign_state.h"
#include "networking/network_trace.h"
// @address 0x8e4a18 g_screenshots_uploader
// @address 0x119f700 g_window_manager
#include "render/water_interaction_tls.h"
#include "memory/game_state_globals.h"
#include "memory/tls_globals.h"
#include "multithreading/thread_tls.h"
// @flags /TP /O2 /Oz
#include "render/scripted_exposure.h"
#include "objects/damage_acceleration_types.h"
#include "main/main_debug_upload.h"
// @split_bss
// @sparse_bss 0x828e4a18..0x828e6984
#include <xtl.h>
#include "memory/physical_memory_map_types.h"
#include "effects/player_effect_tls.h"
#include "cseries/crt_xdk.h"
#include "text/unicode_inline.h"
#include <time.h>
#include "memory/static_arrays.h"
#include <stdio.h>
#include "cseries/cseries_wrapped.h"
#include "game/game_time_types.h"
#include "main/game_tick_time_samples.h"
#include <math.h>
#include "shell/shell.h"
#include "game/game_types.h"
#include "game/game_globals_storage.h"
// @address 0x1f4b78 crash_user_input_upload_now
// @address 0x90278 ?publish_waiting_gamestate@@YAXXZ
// @address 0x1a2178 ?unlock_resources_and_resume_render_thread@@YAXK@Z
// @address 0x1b8348 ?main_thread_combine_timing_data@@YAXPAX@Z
// @address 0x236d58 ?__tls_set_g_physics_constants_allocator@@YAXPAX@Z
// @address 0x4617f0 ?__tls_set_g_water_interaction_event_allocator@@YAXPAX@Z
// @address 0x1e6a08 ?restricted_region_free_member@@YAXJJ@Z
// @address 0x1bd2b8 ??0c_crash_report_output_path@@QAA@XZ
// @address 0x1b9f30 ?main_switch_zone_set@@YAXJ@Z
// @address 0x4917d8 ?chud_messaging_special_load@@YAX_N@Z
// @address 0x1bace0 ?main_startup_sequence@@YA_NXZ
// @address 0x152790 ?_internal_halt_render_thread_and_lock_resources@@YAKPBDJ@Z
// @address 0x94820 main_game_launch_default
// @address 0x94af0 main_events_pending
#include <stdarg.h>
#include <stddef.h>
#include <float.h>
#include <string.h>
#include <ppcintrinsics.h>
#include "cseries/crt_xdk.h"
#include "multithreading/synchronization.h"
#include "cache/restricted_memory_regions.h"
#include "game/game.h"
#include "game/players.h"
#include "interface/gui_screens/scoreboard/gui_screen_scoreboard.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "simulation/simulation.h"
#include "sound/game_sound.h"
#include "cache/cache_file_tag_resource_runtime.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/async.h"
#include "cseries/async_xoverlapped.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "input/input_abstraction.h"
#include "input/input_abstraction_types.h"
#include "input/input_xenon.h"
#include "interface/chud/chud.h"
#include "interface/chud/chud_manager.h"
#include "interface/chud/chud_messaging.h"
#include "interface/chud/chud_persistent_global_data.h"
#include "interface/first_person_weapons.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "multithreading/threads.h"
#include "profiler/profiler_stopwatch.h"
#include "networking/network_globals.h"
#include "networking/online/online_achievements.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/camera_fx_settings.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs_externs.h"
#include "saved_games/saved_film_snippet.h"
#include "saved_games/saved_game_files.h"
#include "saved_games/campaign_autosave.h"
#include "networking/logic/network_session_interface.h"
#include "scenario/scenario_interpolators.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"
#include "tag_files/files_windows.h"
#include "text/font_cache.h"
#include "bink/bink_playback.h"
#include "game/game_engine.h"
#include "interface/c_controller.h"
#include "main/game_preferences.h"
#include "main/game_preferences_globals.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_render_targets.h"
#include "rasterizer/xenon/rasterizer_xenon_main.h"
#include "render/render.h"
#include "saved_games/saved_film.h"
#include "scenario/scenario.h"
#include "cseries/upload_debug.h"
#include "game/campaign_metagame.h"
#include "tag_files/tag_resource_cache_external_access.h"
#include "tag_files/tag_resource_cache_paging.h"
#include "tag_files/tag_resource_cache_paging.h"
#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "main/loading.h"
#include "main/loading_progress.h"
#include "networking/network_configuration.h"
#include "cseries/async_helpers.h"
#include "simulation/simulation_globals.h"
#include "main/player_profile_summary_types.h"
#include "interface/user_interface_session.h"
#include "scenario/scenario_bits_change_types.h"
#include "networking/online/online_lsp.h"
#include "cseries/data_mining_event_types.h"
#include "objects/widgets/widget_type.h"
#include "game/game_achievements_types.h"
#include "interface/c_player_profile.h"

enum e_controller_index;
enum e_window_index;
#include "interface/user_interface_messages.h"
#include "interface/gui_screens/gui_screen_in_progress.h"
#include "tag_files/string_ids.h"
#include "interface/gui_screens/campaign/campaign_select_difficulty_message.h"
#include <new>
struct game_state_header;
class c_restricted_memory;
#include "cache/restricted_memory.h"
class c_tag_resources_game_lock
{
public:
    c_tag_resources_game_lock() { m_resource_key = tag_resources_lock_game(); }
    ~c_tag_resources_game_lock() { tag_resources_unlock_game(m_resource_key); }
private:
    long m_resource_key;
};
class c_message;
struct s_file_reference;
struct D3DDevice;
#include "main/main_loop_globals.h"
#include "main/main_internal.h"
#include "interface/gui_screens/sandbox_menu/gui_screen_sandbox_menu.h"
#include "game/game_state_procs_types.h"
#include "game/game_skull_types.h"
#include "interface/virtual_keyboard_task.h"
#include "memory/physical_memory_map.h"
#include "multithreading/registered_thread_types.h"
extern "C" {


#include "main/main_global_declarations.h"


// match: 0x5b6170: SDK header adoption is blocked by this unit's current types/API arguments: '<unnamed-tag>' : 'enum' type redefinition.

#include "cseries/xenon_platform_api.h"

}

struct s_sound_location;
#include "physics/physics_constants_types.h"
#include "physics/physics_constants_tls.h"
#include "render/camera_fx_globals.h"
#include "interface/controller_types.h"

// @address 0x1201ed0 g_main_gamestate_timing_data
__declspec(thread) s_game_tick_time_samples *g_main_gamestate_timing_data;
// @address 0x1201fd8 g_main_render_timing_data
__declspec(thread) s_game_tick_time_samples *g_main_render_timing_data;

#include "cache/restricted_memory_layout.h"

extern "C" {

}
class c_restricted_memory;
#include "cache/restricted_memory_regions.h"

#include "tag_files/file_reference.h"
extern "C" {
#include "bink/bink_playback_globals.h"


#include "bink/bink_playback_requests.h"

}



#include "main/main_runtime_globals.h"


#include "main/main_flag_state.h"
#include "scenario/scenario_tag.h"
#include "scenario/scenario_definitions.h"

extern "C" {


}
class c_interlocked_long;
struct scenario;

// The added functions have no surviving dev-build names or paired dev bodies.

#include "game/game_options.h"


#include "cache/tag_resource_page_table.h"
#include "cache/tag_resource_cache_new.h"
#include "cseries/bit_operations.h"
#include "game/game_state_accessors.h"
#include "saved_games/saved_film_recording_types.h"

// Hoisted file-scope includes and TU-private types; original relative order kept.
// Delay-load failure codes the XDK does not name: SEVERITY_ERROR | FACILITY_VISUALCPP | ERROR_MOD_NOT_FOUND (126) / ERROR_PROC_NOT_FOUND (127).
enum e_vc_delay_load_exception {
    _vc_exception_delayload_module_not_found = 0xc06d007e,
    _vc_exception_delayload_proc_not_found = 0xc06d007f
};

extern "C" {
#include "main/main_resource_demand_processing.h"

}

#include "tag_files/tag_resource_cache_controller_demand_collector.h"

#include "main/main_render_resources.h"

#include "rasterizer/rasterizer.h"

#include "rasterizer/rasterizer_main_globals.h"

#include "sound/game_sound_message_queue.h"

#include "multithreading/synchronization_types.h"

#include "cseries/async_helpers_internal.h"

#include "bink/bink_playback_types.h"

#include "cache/cache_files_windows.h"
#if !defined(_XBOX) || defined(__clang__)
#include "cache/cache_file_lifecycle.h"
#include "main/port_game_exit.h"
#endif

#include "main/main_crash_report.h"

#include "main/main_render_types.h"

#include "main/main_loop_dependencies.h"

#include "networking/network_configuration_types.h"

#include "main/main_crash_report_progress.h"

#include "main/main_crash_support.h"

// c_aligned_buffered_file_writer (saved_games/buffered_file_writer_types.h) together with its buffer.
struct s_main_crash_report_writer
{
    s_file_reference *m_file;
    char *m_write_buffer;
    long m_write_buffer_size;
    long m_write_buffer_count;
    char m_buffer[4096];
};

#include "physics/physics_constants.h"

#include "cseries/minidump_streams.h"

#include "cseries/minidump_interfaces.h"
#include "cseries/pointer_utilities.h"

struct s_cache_file_section_file_bounds
{
    long offset;
    long size;
};

#include "cseries/minidump_directory_types.h"

struct s_main_writer_context
{
    EXCEPTION_POINTERS *exception_pointers;
    unsigned long thread_id;
};

// The original calls this c_minidump_writer.
struct s_main_block_writer
{
    c_minidump_file_output_interface *device;
    s_main_writer_context context;
    c_minidump_provider_interface *source;
    long mode;
    long byte_swap;
    void (*progress)(float percent);
    s_minidump_entry headers[8];
    s_cache_file_section_file_bounds sections[64];
    unsigned long entry_count;
    long context_rva;
    unsigned long section_count;

    unsigned char write_inclusive_memory_descriptors64_internal();
};

struct s_main_stream_block
{
    unsigned __int64 first;
    unsigned int second;
    unsigned int third;
};

struct s_main_pair_header { __int64 first; unsigned __int64 second; };


union u_main_word_pair
{
    unsigned __int64 value;
    struct
    {
        unsigned int high;
        unsigned int low;
    } words;
};

#include "interface/spartan_program_handler.h"
#include "game/player_configuration.h"
#include "game/date_and_time_types.h"
#include "game/multiplayer_game_hopper.h"
#include "game/hopper_configuration.h"
#include "networking/logic/network_leaderboard_globals_types.h"
#include "networking/network_configuration_globals.h"

#include "game/game_achievements.h"

#include "interface/c_window_manager.h"

#include "interface/c_gui_screen_widget.h"

#include "effects/player_effect_globals_types.h"

#include "saved_games/saved_film_globals.h"

#include "game/game_system_types.h"

#include "cseries/progress.h"

#include "effects/decal_message_types.h"

#include "objects/object_render_thread_message.h"

#include "multithreading/message_queue.h"

#include "main/main_time_globals.h"

#include "main/main_time_allocator.h"


#include "networking/network_update.h"

#include "networking/network_globals_types.h"

extern "C" {
#include "saved_games/game_state_runtime.h"

}

#if defined(_XBOX) && !defined(__clang__)
#include "interface/closed_caption_types.h"
#else
#include "interface/closed_caption.h"
#endif

#include "interface/user_interface_clock.h"

#include "simulation/simulation_update_types.h"

#include "simulation/simulation_update_metadata_types.h"

#include "game/game_time_inline.h"

#include "simulation/simulation_world_types.h"

#include "game/player_mapping_types.h"

#include "simulation/simulation_update.h"



#include "cache/cache_file_tag_resource_runtime_interface.h"

extern "C" {
#include "saved_games/saved_film_camera_states.h"

#include "cache/tag_resource_update.h"

}

#include "networking/online/minidump_file_output_secure.h"

#include "multithreading/threads_externs.h"

#include "cseries/retail_minidump_info_provider.h"

typedef bool (*t_main_region_callback)(void *);

union u_main_callback_storage
{
    t_main_region_callback callbacks[4];
    __int64 counter;
};

extern "C" {
#include "main/xenon_minidump_regions.h"
}

#include "cache/cache_file_memory_region.h"


#include "networking/online/online_lsp_manager.h"

#include "networking/tools/http_client.h"

#include "interface/gui_screens/start_menu/gui_start_menu_hq_transfers_item_selected.h"

#include "networking/tools/network_webstats_globals.h"

#include "networking/transport/transport_globals.h"

#include "networking/online/online_guide.h"
#if !defined(_XBOX) || defined(__clang__)
#include "networking/text_chat.h"
#endif

#include "multithreading/thread_system_globals.h"

#include "multithreading/thread_definitions.h"

struct s_main_delay_load_information
{
    unsigned long size;
    void *descriptor;
    void *function;
    const char *library_name;
};



static __forceinline bool main_request_bit_is_set(unsigned int flags, int bit_index)
{
    return (flags & (1U << bit_index)) != 0;
}
static __forceinline void main_request_set_bit(unsigned int &flags, int bit_index)
{
    flags |= 1U << bit_index;
}
static __forceinline unsigned long main_status_strnlen(const char *s, unsigned long maximum)
{
    unsigned long length = 0;
    while (length < maximum && *s++)
        ++length;
    return length;
}


static __forceinline bool main_render_thread_enabled()
{
    return g_render_thread_enabled.peek() == 1;
}
static __forceinline bool main_restricted_region_publish_to_mirror(long index)
{
    return g_restricted_regions[index].mirror_contents();
}

void publish_waiting_gamestate()
{
    if (main_render_thread_enabled() && !g_main_gamestate_timing_data->publishing_flags_empty()) {
        main_time_mark_publishing_start_time();
        if (main_restricted_region_publish_to_mirror(k_game_state_shared_region)) {
            rasterizer_main_wake_render_thread();
            g_main_gamestate_timing_data->reset();
            ::main_render_purge_pending_messages();
            main_render_update_last_milliseconds();
        }
    }
}


extern "C" void main_game_launch_default(void)
{
    if (main_game_globals.game_loaded_status != _game_loaded_status_map_loaded && main_game_globals.game_loaded_status != _game_loaded_status_pregame)
    {
        game_options options;
        if (main_game_globals.map_change_pending == 0)
        {
            main_menu_launch();
            return;
        }
        main_globals.startup_sequence = 0;
    }
}

extern "C" {

}

extern "C" unsigned char main_events_pending(void)
{
    bool startup = false;
    if (main_game_globals.map_change_pending != 0)
        startup = true;
    do {
        if (main_globals.skip_cinematic != 0) break;
        if (main_globals.reset_map != 0) break;
        if (main_globals.revert_map != 0) break;
        if (main_globals.modify_active_cinematic_tag != 0) break;
        if ((unsigned char)saved_film_manager_has_pending_global_state_change() != 0) break;
        if (main_globals.gamestate_decompression_pending != 0) break;
        if (game_state_globals.game_state_compressor.m_lock_pending != 0) break;
        if (main_globals.reset_zone_resources != 0) break;
        if (main_globals.prepare_to_switch_zone_set != 0) break;
        if (main_globals.switch_zone_set != 0) break;
        if (main_globals.save_map != 0) break;
        if (main_globals.save_map_and_exit != 0) break;
        if (main_globals.save_core != 0) break;
        if (main_globals.load_core != 0) break;
        if (main_globals.ui_saving_files) break;
        if (main_globals.reload_active_zone_set != 0) break;
        if (main_globals.modify_zone_activation != 0) break;
        bool busy = false;
        c_cache_file_tag_resource_runtime_manager *manager = g_resource_runtime_manager.m_live_object;
        if (manager != 0 && manager->m_dirty_prefetch_map_state != 0)
            busy = true;
        if (busy)
            break;
        return startup;
    } while (0);
    return 1;
}



static __forceinline char *main_status_strncpy(char *destination, const char *source, unsigned int size)
{
    strncpy(destination, source, size);
    destination[size - 1] = 0;
    return destination;
}
static __forceinline int main_status_vsnprintf(char *buffer, unsigned int size, const char *format, va_list list)
{
    int result = _vsnprintf(buffer, size - 1, format, list);
    buffer[size - 1] = 0;
    return result;
}

struct s_main_resource_paging_cache;
extern "C" {


}
// @address 0x1170 ??_7c_tag_resource_cache_controller_demand_collector@@6B@


// @address 0x14f9c8 ?demand_optional_resources_internal@c_tag_resource_cache_new@@QAAXPAUc_fixed_or_dynamic_resource_predictor@@PAVc_tag_resource_demand_callback@@@Z
void c_tag_resource_cache_new::demand_optional_resources_internal(c_fixed_or_dynamic_resource_predictor *resource_predictor,
    c_tag_resource_demand_callback *demand_callback)
{
    if (!tag_resource_page_table_all_pending_pages_processed(&m_cache_page_table))
        return;
    c_tag_resource_address_cache_control_interface *address_cache_control = &m_cache_address_cache.m_controller_interface;
    c_tag_resource_cache_controller *controller = &m_cache_controller;
    tag_resource_cache_controller_stagnate_deferred_resources(controller, address_cache_control);
    bool active = true;
    long first_count = demand_callback->get_maximum_priority_count();
    long second_count = demand_callback->get_cutoff_priority_count();
    long index = 0;
    while (true) {
        if (active ? index >= first_count : index >= second_count)
            break;
        c_tag_resource_cache_controller_demand_collector collector(m_use_fast_prediction ? resource_predictor : 0);
        demand_callback->demand_callback(index, &collector);
        if (m_enable_incremental_publish) {
            c_wrapped_flags flags;
            flags.set_bits(collector.m_demanded_resources, 0xffff);
            tag_resource_cache_controller_demand_resource_list(controller, &flags, address_cache_control,
                &m_page_table_io_listener, &active);
        }
        index++;
    }
    if (controller->m_optional_caching_enabled) {
        m_local_resource_state_changed = true;
        controller->m_prediction_can_occur = false;
    } else {
        controller->m_prediction_can_occur = false;
    }
}

// @address 0xb3c80 main_status
extern "C" void main_status(const char *status_type, const char *format, ...)
{
    long index = -1;
    char buffer[512];
    va_list list;
    va_start(list, format);
    if (!format)
        main_status_strncpy(buffer, "", sizeof(buffer));
    else
        main_status_vsnprintf(buffer, sizeof(buffer), format, list);
    for (unsigned long i = 0; i < 32; i++) {
        s_main_status_value *status_value = &g_status_values[i];
        if (strncmp(status_value->status_type, status_type, sizeof(status_value->status_type)) == 0) {
            index = i;
            break;
        }
    }
    if (format) {
        if (index == -1) {
            for (unsigned long i = 0; i < 32; i++) {
                s_main_status_value *status_value = &g_status_values[i];
                if (!main_status_strnlen(status_value->status_type, sizeof(status_value->status_type))) {
                    index = i;
                    main_status_strncpy(status_value->status_type, status_type, sizeof(status_value->status_type));
                    break;
                }
            }
        }
    }
    if (index != -1) {
        s_main_status_value *status_value = &g_status_values[index];
        if (format) {
            main_status_strncpy(status_value->status_data, buffer, sizeof(status_value->status_data));
        } else {
            main_status_strncpy(status_value->status_type, "", sizeof(status_value->status_type));
            main_status_strncpy(status_value->status_data, "", sizeof(status_value->status_data));
        }
    }
    va_end(list);
}


// match: 0x1ba478: the shipped game inlines c_rasterizer::setup_targets_simple (rasterizer_states.cpp in March;
// the tree has no out-of-line body yet); this is its body.
static __forceinline void main_setup_targets_simple()
{
    c_rasterizer::set_depth_stencil_surface(c_rasterizer::_surface_depth_stencil);
    c_rasterizer::set_render_target(0, c_rasterizer::_surface_accum_LDR);
    c_rasterizer::set_render_target(1, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(2, c_rasterizer::_surface_none);
    c_rasterizer::set_render_target(3, c_rasterizer::_surface_none);
}

void unlock_resources_and_resume_render_thread(unsigned long token)
{
    if ((token & 1) != 0) {
        c_rasterizer::rasterizer_device_release_thread();
        restricted_region_unlock_primary(k_global_render_data_region);
        restricted_region_unlock_primary(k_game_state_render_region);
    }
    if ((token & 2) != 0)
        g_render_thread_enabled.set_if_equal(1, 0);
    if ((token & 3) != 0)
        rasterizer_main_wake_render_thread();
}

// @address 0x1b8338 __tls_set_g_main_render_timing_data_allocator
void __tls_set_g_main_render_timing_data_allocator(void *new_address)
{
    g_main_render_timing_data = (s_game_tick_time_samples *)new_address;
}

void main_thread_combine_timing_data(void *old_address)
{
    s_game_tick_time_samples *samples = (s_game_tick_time_samples *)old_address;
    g_main_gamestate_timing_data->accum(samples);
}


static __forceinline bool main_rasterizer_thread_owns_device()
{
    return g_thread_owning_device.peek() == get_current_thread_index();
}

#if !defined(_XBOX) || defined(__clang__)
// PC (tmp/probe/extra/high_hz_interpolation.cpp, GAME-CHANGES M2): above 30 frames a second, blends the published
// mirror's tick-driven poses between the previous tick and this one before it is drawn.
void render_interpolation_apply();
// PC (port/probe/extra/ui_mouse.cpp): title-menu cursor mode and pointer navigation after user_interface_update.
void port_ui_mouse_tick();
// PC (port/sdk/online/mp_bots.cpp): in a bot simulation run (HALO3_BOT_SIM), opens Custom Games and starts matches.
extern "C" void port_bot_sim_director_tick(void);
// PC (port/sdk/online/service_record.cpp): adds each finished multiplayer game to the offline Service Record.
extern "C" void port_service_record_tick(void);
#endif

// @address 0x1b8430 ?process_published_game_state@@YAX_N@Z
void process_published_game_state(bool render)
{
    g_main_render_timing_data->accum(g_main_gamestate_timing_data);
    if (render && main_rasterizer_thread_owns_device()) {
#if !defined(_XBOX) || defined(__clang__)
        port_profile_probe render_probe = {};
        port_profile_step(&render_probe, pp_interpolation);
        render_interpolation_apply();
        port_profile_step(&render_probe, pp_render);
#endif
        main_render();
#if !defined(_XBOX) || defined(__clang__)
        port_profile_step(&render_probe, pp_none);
#endif
        return;
    }
    main_render_process_messages();
}


extern "C" {
// @address 0xa06ca0 g_render_sound_messages
}

static __forceinline game_sound_render_message *main_reverse_pending_list(game_sound_render_message *list)
{
    game_sound_render_message *result = list;
    if (list)
    {
        game_sound_render_message *previous = 0;
        do
        {
            game_sound_render_message *next = list->next;
            list->next = previous;
            previous = list;
            list = next;
        } while (list);
        result = previous;
    }
    return result;
}

// @address 0x1b8398 ?main_thread_process_pending_messages@@YAXXZ
void main_thread_process_pending_messages(void)
{
    process_game_engine_globals_messages();
    game_sound_render_message *list = (game_sound_render_message *)InterlockedFlushSList((slist_header_ptr)&g_render_sound_messages.pending_list);
    __lwsync();
    game_sound_render_message *entry = main_reverse_pending_list(list);
    while (entry)
    {
        ::unattached_impulse_sound_new(entry->handle, (s_sound_location const *)&entry->location, entry->value);
        game_sound_render_message *next = entry->next;
        __lwsync();
        InterlockedPushEntrySList((slist_header_ptr)&g_render_sound_messages.free_list, (slist_entry_ptr)entry);
        entry = next;
    }
}



struct s_synchronization_globals;

static __forceinline void main_m1_critical_section_leave(int lock)
{
    _InterlockedDecrement(&g_synch_globals.critical_section[lock].lock_count.value);
    RtlLeaveCriticalSection(&g_synch_globals.critical_section[lock].critical_section);
}

#if (!defined(_XBOX) || defined(__clang__)) && (defined(PORT_MACOS) || defined(PORT_ANDROID))
static bool g_main_can_receive_during_render_wait;
constexpr unsigned long k_render_wait_network_interval_ms = 32;
constexpr long k_render_wait_max_pending_updates = 900;

extern "C" bool port_campaign_can_service_network()
{
    if (g_thread_system_initialized.peek() == 0 || get_current_thread_index() != 1 ||
        !g_main_can_receive_during_render_wait || !g_restricted_address[k_game_state_update_region] ||
        main_globals.main_loop_pregame_entered != 0 || network_globals.entered)
        return false;

    const game_globals_storage *game = tls_game_globals();
    if (!game || game->options.game_mode != 1 || game->options.game_playback)
        return false;

    const s_simulation_globals *simulation = simulation_globals_get();
    if (!simulation->initialized || simulation->simulation_aborted || !simulation->world)
        return false;

    const c_simulation_world *world = simulation->world;
    return (world->m_world_type == _simulation_world_type_synchronous_game_client ||
            world->m_world_type == _simulation_world_type_synchronous_game_authority) &&
        world->m_world_state == _simulation_world_state_active && !world->m_time_immediate_update &&
        !world->synchronous_gamestate_write_in_progress() &&
        world->m_update_queue_length < k_render_wait_max_pending_updates;
}

extern "C" void port_campaign_service_network()
{
    if (!port_campaign_can_service_network())
        return;
    const unsigned long now = GetTickCount();
    if (now - main_globals.main_loop_pregame_last_time < k_render_wait_network_interval_ms)
        return;
    main_globals.main_loop_pregame_last_time = now;

    // Keep the connection and reliable queue moving. The normal main-loop
    // update still applies simulation ticks after the renderer is ready.
    ++main_globals.main_loop_pregame_entered;
    network_receive();
    network_send();
    --main_globals.main_loop_pregame_entered;
}
#endif

unsigned long _internal_halt_render_thread_and_lock_resources(char const * file, long line)
{
    int result = 0;
    if (g_render_thread_enabled.peek() != 2 && g_thread_system_initialized.peek() != 0 &&
        g_restricted_regions[k_game_state_render_region].initialized() && get_current_thread_index() != k_thread_render)
    {
        result = (g_render_thread_enabled.set_if_equal(0, 1) == 1) ? 2 : 0;
        if (result != 0)
            rasterizer_main_wake_render_thread();
        if (!g_restricted_address[k_game_state_render_region])
        {
#if (!defined(_XBOX) || defined(__clang__)) && (defined(PORT_MACOS) || defined(PORT_ANDROID))
            while (port_campaign_can_service_network() && !restricted_region_try_and_lock_primary(k_game_state_render_region))
            {
                port_campaign_service_network();
                Sleep(1);
            }
#endif
            if (!g_restricted_address[k_game_state_render_region])
                ::restricted_region_lock_primary(k_game_state_render_region);
            ::restricted_region_lock_primary(k_global_render_data_region);
            ::c_rasterizer::rasterizer_device_acquire_thread();
            result |= 1;
            if (g_crashed_thread_signal[k_thread_render].peek() != 1)
            {
                restricted_region_unlock_primary(k_game_state_shared_region);
                c_restricted_memory *queue = &g_restricted_regions[k_game_state_shared_region];
                if (queue->m_internal_lock != -1)
                    internal_critical_section_enter(queue->m_internal_lock);
                long count = queue->m_mirror_count;
                if (queue->m_internal_lock != -1)
                    main_m1_critical_section_leave(queue->m_internal_lock);
                for (long i = count; i != 0; i--)
                {
                    g_restricted_address[k_game_state_shared_region] = (char *)queue->lock_mirror();
                    if (g_restricted_address[k_game_state_shared_region])
                    {
                        int time = ::tag_resources_lock_game();
                        process_published_game_state(false);
                        ::tag_resources_unlock_game((*(long *)(&time)));
                        if (::restricted_region_mirror_locked_for_current_thread(k_game_state_shared_region))
                        {
                            g_restricted_address[k_game_state_shared_region] = 0;
                            queue->unlock_mirror();
                        }
                    }
                }
                ::restricted_region_lock_primary(k_game_state_shared_region);
            }
        }
        if (get_current_thread_index() == k_thread_main && g_restricted_address[k_game_state_update_region])
            main_thread_process_pending_messages();
    }
    return (unsigned long)(result);
}

// @address 0x1b9be8 main_loop_pregame_disable
extern "C" void main_loop_pregame_disable(unsigned char enter)
{
    bool main_thread = g_thread_system_initialized.peek() == 0 || get_current_thread_index() == k_thread_main;
    if (!main_thread) return;
    if (enter) {
        main_globals.main_loop_pregame_entered++;
        return;
    }
    main_globals.main_loop_pregame_entered--;
}

extern "C" {


}

// @address 0x1b9c50 main_loop_status_message
extern "C" void main_loop_status_message(const wchar_t *message)
{
    unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main.cpp", 1448));
    c_rasterizer::begin_frame();
    rasterizer_setup_targets_simple();
    main_render_status_message(L"");
    main_time_throttle(0);
    c_rasterizer::end_frame();
    unlock_resources_and_resume_render_thread(lock);
}

// @address 0x1b9cb0 main_activate_designer_zone
extern "C" void main_activate_designer_zone(int designer_zone_index)
{
    unsigned int forbidden_bits;
    unsigned int required_bits;
    if (global_zone_set_index != -1) {
        const s_scenario_zone_set *zone_set = &((s_scenario_zone_set *)global_scenario->zone_sets.address)[global_zone_set_index];
        forbidden_bits = zone_set->forbidden_designer_zone_flags;
        required_bits = zone_set->required_designer_zone_flags;
    } else {
        forbidden_bits = 0;
        required_bits = 0;
    }
    unsigned int mask = 1U << designer_zone_index;
    if ((mask & forbidden_bits) == 0 && (mask & required_bits) != 0 &&
        !main_request_bit_is_set(g_active_designer_zone_mask, designer_zone_index)) {
        main_request_set_bit(main_globals.activating_designer_zone_mask, designer_zone_index);
        main_globals.deactivating_designer_zone_mask &= ~mask;
        bool idle = main_globals.deactivating_designer_zone_mask == 0 && main_globals.activating_designer_zone_mask == 0 &&
                    main_globals.deactivating_cinematic_zone_mask == 0 && main_globals.activating_cinematic_zone_mask == 0;
        main_globals.modify_zone_activation = !idle;
    }
}

// @address 0x1b9d88 ?main_deactivate_cinematic_zone@@YAXH@Z
void main_deactivate_cinematic_zone(int cinematic_zone_index)
{
    if (((1 << cinematic_zone_index) & g_active_cinematic_zone_mask) == 0) return;
    main_globals.deactivating_cinematic_zone_mask = main_globals.deactivating_cinematic_zone_mask | (1 << cinematic_zone_index);
    main_globals.activating_cinematic_zone_mask = main_globals.activating_cinematic_zone_mask & ~(1 << cinematic_zone_index);
    bool idle = main_globals.deactivating_designer_zone_mask == 0 && main_globals.activating_designer_zone_mask == 0 &&
                main_globals.deactivating_cinematic_zone_mask == 0 && main_globals.activating_cinematic_zone_mask == 0;
    main_globals.modify_zone_activation = !idle;
}


// @address 0x1b9e08 main_activate_cinematic_zone_for_debugging
extern "C" void main_activate_cinematic_zone_for_debugging(int cinematic_zone_index)
{
    unsigned int cinematic_zone_mask;
    if (global_zone_set_index != -1) {
        const s_scenario_zone_set *zone_set = &((s_scenario_zone_set *)global_scenario->zone_sets.address)[global_zone_set_index];
        cinematic_zone_mask = zone_set->cinematic_zone_flags;
    } else {
        cinematic_zone_mask = 0;
    }
    if (((1U << cinematic_zone_index) & cinematic_zone_mask) == 0) {
        for (int i = 0; i < global_scenario->zone_sets.count; i++) {
            const s_scenario_zone_set *zone_set = &((s_scenario_zone_set *)global_scenario->zone_sets.address)[i];
            if ((zone_set->cinematic_zone_flags & (1U << cinematic_zone_index)) != 0) {
                main_switch_zone_set(i);
                break;
            }
        }
    }
    if (((1U << cinematic_zone_index) & g_active_cinematic_zone_mask) == 0) {
        main_globals.activating_cinematic_zone_mask = (1U << cinematic_zone_index) | main_globals.activating_cinematic_zone_mask;
        main_globals.deactivating_cinematic_zone_mask = main_globals.deactivating_cinematic_zone_mask & ~(1U << cinematic_zone_index);
        bool idle = main_globals.deactivating_designer_zone_mask == 0 && main_globals.activating_designer_zone_mask == 0 &&
                    main_globals.deactivating_cinematic_zone_mask == 0 && main_globals.activating_cinematic_zone_mask == 0;
        main_globals.modify_zone_activation = !idle;
    }
}


void main_switch_zone_set(long new_zone_set_index)
{
    if (global_scenario == 0) return;
    if (new_zone_set_index < 0) return;
    if (new_zone_set_index >= global_scenario->zone_sets.count) return;
#if !defined(_XBOX) || defined(__clang__)
    simulation_campaign_state_record_zone_set(new_zone_set_index, false);
#endif
    bool load;
    if (scenario_zone_set_is_fully_active(new_zone_set_index)) {
        if (main_globals.switch_zone_set == 0) return;
        main_globals.switch_zone_set = 0;
        main_globals.switch_to_zone_set_index = new_zone_set_index;
        load = false;
    } else {
        main_globals.switch_zone_set = 1;
        main_globals.switch_to_zone_set_index = new_zone_set_index;
        load = true;
    }
    chud_messaging_special_load(load);
}

// @address 0x1b9fb8 ?main_prepare_for_switch_zone_set@@YAXH@Z
void main_prepare_for_switch_zone_set(int new_zone_set_index)
{
    if (global_scenario == 0) return;
    if (new_zone_set_index < 0) return;
    if (new_zone_set_index >= global_scenario->zone_sets.count) return;
#if !defined(_XBOX) || defined(__clang__)
    simulation_campaign_state_record_zone_set(new_zone_set_index, true);
#endif
    if (new_zone_set_index == global_zone_set_index) {
        if (main_globals.prepare_to_switch_zone_set == 0) return;
        main_globals.prepare_to_switch_zone_set = 0;
        main_globals.prepare_to_switch_to_zone_set_index = new_zone_set_index;
        return;
    }
    main_globals.prepare_to_switch_zone_set = 1;
    main_globals.prepare_to_switch_to_zone_set_index = new_zone_set_index;
}


// @address 0x1ba1b0 ?main_switch_zone_set_private@@YAXXZ
void main_switch_zone_set_private()
{
    bool success = scenario_switch_zone_set_internal(main_globals.switch_to_zone_set_index, true);
    chud_messaging_special_load(false);
    if (!success)
        main_game_load_panic();
    main_globals.switch_zone_set = 0;
    main_globals.switch_to_zone_set_index = -1;
}

// @address 0x1ba2c8 ?main_clear_global_pending_zone_activation@@YAXJ@Z
void main_clear_global_pending_zone_activation(long IGNORE_game_state_proc_flags)
{
    if (main_globals.prepare_to_switch_zone_set != 0) {
        main_globals.prepare_to_switch_zone_set = 0;
        main_globals.prepare_to_switch_to_zone_set_index = -1;
    }
    if (main_globals.switch_zone_set != 0) {
        main_globals.switch_zone_set = 0;
        main_globals.switch_to_zone_set_index = -1;
    }
    if (main_globals.modify_zone_activation == 0) return;
    main_globals.modify_zone_activation = 0;
    main_globals.deactivating_designer_zone_mask = 0;
    main_globals.activating_designer_zone_mask = 0;
    main_globals.deactivating_cinematic_zone_mask = 0;
    main_globals.activating_cinematic_zone_mask = 0;
}

// @address 0x1ba330 main_events_reset
extern "C" void main_events_reset(void)
{
    if (main_globals.skip_cinematic) main_globals.skip_cinematic = 0;
    if (main_globals.reset_map) main_globals.reset_map = 0;
    if (main_globals.revert_map) main_globals.revert_map = 0;
    if (main_globals.activating_cinematic_tag) main_globals.activating_cinematic_tag = 0;
    if (main_globals.gamestate_decompression_pending) main_globals.gamestate_decompression_pending = 0;
    if (main_globals.reset_zone_resources) main_globals.reset_zone_resources = 0;
    if (main_globals.prepare_to_switch_zone_set) main_globals.prepare_to_switch_zone_set = 0;
    if (main_globals.switch_zone_set) main_globals.switch_zone_set = 0;
    if (main_globals.save_map) main_globals.save_map = 0;
    if (main_globals.save_map_and_exit) main_globals.save_map_and_exit = 0;
    if (main_globals.reverted_by_scripting) main_globals.reverted_by_scripting = 0;
    if (main_globals.keep_playing_cinematic_outros_on_revert) main_globals.keep_playing_cinematic_outros_on_revert = 0;
    if (main_globals.reload_active_zone_set) main_globals.reload_active_zone_set = 0;
    if (main_globals.modify_zone_activation) main_globals.modify_zone_activation = 0;
    main_globals.deactivating_designer_zone_mask = 0;
    main_globals.activating_designer_zone_mask = 0;
    main_globals.deactivating_cinematic_zone_mask = 0;
    main_globals.activating_cinematic_zone_mask = 0;
    if (main_globals.drop_cheat_tag) main_globals.drop_cheat_tag = 0;
}

// @address 0x1baae8 main_status_dump
extern "C" void main_status_dump(s_file_reference *crash_status_file)
{
    char buffer[256];
    if (crash_status_file != 0) {
        const char *header = "fatal error detected, current status was:";
        file_write(crash_status_file, strlen(header), header);
        file_write(crash_status_file, 2, "\r\n");
    }
    for (unsigned long i = 0; i < 32; i++) {
        s_main_status_value *status_value = &g_status_values[i];
        if (main_status_strnlen(status_value->status_type, 256) != 0) {
            buffer[0] = 0;
            ((c_static_string<256> *)buffer)->print("    %s: %s", status_value->status_type, status_value->status_data);
            if (crash_status_file != 0) {
                file_write(crash_status_file, ((const c_static_string<256> *)buffer)->length(), buffer);
                file_write(crash_status_file, 2, "\r\n");
            }
        }
    }
}

extern "C" {





















}

// @address 0x1bccc8 exception_code_get_string
const char *exception_code_get_string(unsigned long status)
{
    const char *name = 0;
    switch (status) {
    case STATUS_DATATYPE_MISALIGNMENT: name = "EXCEPTION_DATATYPE_MISALIGNMENT"; break;
    case STATUS_BREAKPOINT: name = "EXCEPTION_BREAKPOINT"; break;
    case STATUS_SINGLE_STEP: name = "EXCEPTION_SINGLE_STEP"; break;
    case STATUS_ACCESS_VIOLATION: name = "EXCEPTION_ACCESS_VIOLATION"; break;
    case STATUS_ILLEGAL_INSTRUCTION: name = "EXCEPTION_ILLEGAL_INSTRUCTION"; break;
    case STATUS_NONCONTINUABLE_EXCEPTION: name = "EXCEPTION_NONCONTINUABLE_EXCEPTION"; break;
    case STATUS_ARRAY_BOUNDS_EXCEEDED: name = "EXCEPTION_ARRAY_BOUNDS_EXCEEDED"; break;
    case STATUS_FLOAT_DENORMAL_OPERAND: name = "EXCEPTION_FLT_DENORMAL_OPERAND"; break;
    case STATUS_FLOAT_DIVIDE_BY_ZERO: name = "EXCEPTION_FLT_DIVIDE_BY_ZERO"; break;
    case STATUS_FLOAT_INEXACT_RESULT: name = "EXCEPTION_FLT_INEXACT_RESULT"; break;
    case STATUS_FLOAT_INVALID_OPERATION: name = "EXCEPTION_FLT_INVALID_OPERATION"; break;
    case STATUS_FLOAT_OVERFLOW: name = "EXCEPTION_FLT_OVERFLOW"; break;
    case STATUS_FLOAT_STACK_CHECK: name = "EXCEPTION_FLT_STACK_CHECK"; break;
    case STATUS_FLOAT_UNDERFLOW: name = "EXCEPTION_FLT_UNDERFLOW"; break;
    case STATUS_INTEGER_DIVIDE_BY_ZERO: name = "EXCEPTION_INT_DIVIDE_BY_ZERO"; break;
    case STATUS_INTEGER_OVERFLOW: name = "EXCEPTION_INT_OVERFLOW"; break;
    case STATUS_PRIVILEGED_INSTRUCTION: name = "EXCEPTION_PRIV_INSTRUCTION"; break;
    case STATUS_FLOAT_MULTIPLE_FAULTS: name = "STATUS_FLOAT_MULTIPLE_FAULTS"; break;
    case STATUS_FLOAT_MULTIPLE_TRAPS: name = "STATUS_FLOAT_MULTIPLE_TRAPS"; break;
    case _vc_exception_delayload_module_not_found: name = "VCPPEXCEPTION_MODULE_NOT_FOUND"; break;
    case _vc_exception_delayload_proc_not_found: name = "VCPPEXCEPTION_PROC_NOT_FOUND"; break;
    }
    return name;
}

#if !defined(_XBOX) || defined(__clang__)
extern "C" char *getenv(const char *name); // the host C library's
#endif

// @address 0x1bac40 ?main_kick_startup_masking_sequence@@YAEE@Z
unsigned char main_kick_startup_masking_sequence(unsigned char starting_for_blocking_map_load)
{
    bool result = false;
    int movie_path[66];
#if !defined(_XBOX) || defined(__clang__)
    // PC: HALO3_SKIP_INTRO=1 (development launches) skips the opening movie, as when no masking movie is pending
    const char *skip_intro = getenv("HALO3_SKIP_INTRO");
    if (skip_intro && skip_intro[0] == '1')
        main_globals.startup_sequence = 0;
#endif
    if (main_globals.startup_sequence != 0)
    {
        *(unsigned char *)movie_path = 0;
        ((c_static_string<256> *)movie_path)->print("d:\\bink\\%s_%d.bik", "intro", 60);
        bink_playback_start((char *)movie_path, -1, ((((unsigned char)starting_for_blocking_map_load != 0) ? -1 : 0) & 0x100) | (0xde & -0x101));
        result = true;
        main_globals.startup_sequence = 0;
    }
    main_globals.startup_sequence_performed = 1;
    return result;
}

// @address 0x8c3f08 g_main_startup_movie_path
extern "C" {
char g_main_startup_movie_path[8];
}

struct _bink_globals;
struct s_input_abstraction_globals;

bool main_startup_sequence(void)
{
    bool result = false;
    if (main_globals.startup_sequence != 0)
    {
        if (::csstricmp(g_main_startup_movie_path, "xdemo") != 0)
        {
            bool bink_ready = bink_globals.initialized != 0 && bink_globals.playing != 0;
            if (!bink_ready)
            {
                ::main_kick_startup_masking_sequence(0);
                input_abstraction_globals.device_enumeration_startup_timer = GetTickCount();
                input_update();
                bink_globals.map_load_complete = 1;
            }
            result = bink_globals.initialized != 0 && bink_globals.playing != 0;
        }
        input_abstraction_globals.device_enumeration_startup_timer = GetTickCount();
        main_globals.startup_sequence = 0;
    }
    return result;
}

template<long k_region_index, void (*k_adopt_function)(void *), void (*k_post_copy_function)(void *), void (*k_set_allocator_function)(void *)>
void *t_restricted_allocation_manager<k_region_index, k_adopt_function, k_post_copy_function, k_set_allocator_function>::reserve_memory(
    const char *name, const char *type, unsigned int size, long alignment_bits)
{
    int member_index = g_restricted_regions[k_region_index].add_member(name, type, size, 0,
        k_region_index == k_game_state_shared_region ? __tls_set_g_main_gamestate_timing_data_allocator : __tls_set_g_main_render_timing_data_allocator, k_adopt_function, k_post_copy_function);
    unsigned int offset = ((s_field_layout *)g_restricted_regions)[k_region_index].fields[member_index].offset;
    void *address = g_restricted_address[k_region_index] + offset;
    int owner = get_current_thread_index();
    m_thread_id = owner;
    m_member_index = member_index;
    if (k_region_index == k_game_state_shared_region)
        g_main_gamestate_timing_data = (s_game_tick_time_samples *)address;
    else
        g_main_render_timing_data = (s_game_tick_time_samples *)address;
    return g_restricted_address[k_region_index] + ((s_field_layout *)g_restricted_regions)[k_region_index].fields[member_index].offset;
}

template<long k_region_index, void (*k_adopt_function)(void *), void (*k_post_copy_function)(void *), void (*k_set_allocator_function)(void *)>
void *t_restricted_allocation_manager<k_region_index, k_adopt_function, k_post_copy_function, k_set_allocator_function>::allocate(
    unsigned int size, const char *name)
{
    return reserve_memory(name, "", size, 0);
}
// @address 0x1badc0
template void *
t_restricted_allocation_manager<k_game_state_shared_region, &main_thread_combine_timing_data, static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_gamestate_timing_data_allocator>::reserve_memory(
    const char *, const char *, unsigned int, long);
// @address 0x1bae68
template void *
t_restricted_allocation_manager<k_game_state_shared_region, &main_thread_combine_timing_data, static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_gamestate_timing_data_allocator>::allocate(
    unsigned int, const char *);
// @address 0x1baea0
template void *t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_render_timing_data_allocator>::reserve_memory(
    const char *, const char *, unsigned int, long);
// @address 0x1baf40
template void *t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_render_timing_data_allocator>::allocate(unsigned int, const char *);

// @address 0x1baf58 ?deallocate@?$t_restricted_allocation_manager@$01$0A@$0A@$1?__tls_set_g_main_render_timing_data_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<> void t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_render_timing_data_allocator>::deallocate(void *memory)
{
    int value = m_member_index;
    g_main_render_timing_data = 0;
    restricted_region_free_member(k_game_state_render_region, value);
}







extern "C" {




}

// @address 0x1bcef0 main_crash_handle_exception
extern "C" void main_crash_handle_exception(long exception_code, s_exception_information *exception_record)
{
    if (g_main_crash_recursion_lock)
        return;

    s_file_reference file;
    // match: 0x1bcef0: the aggregate initializer replaces the byte store at stack offset 416 and the 271-byte tail clear with a 272-byte memset.
    unsigned char *file_bytes = reinterpret_cast<unsigned char *>(&file);
    file_bytes[0] = 0;
    memset(file_bytes + 1, 0, sizeof(file) - 1);
    char text[0x6000] = "";
    bool enabled = g_network_configuration.display_crash_handling_ui || g_minidump_always_force_regular_minidumps_with_ui;
    c_crash_report_output_path crash_report_path;

    g_main_crash_recursion_lock = true;
    if (enabled)
    {
        text[0] = 0;
        csstrnzcat(text, "\r\nbuilding crash report, please wait...", sizeof(text));
        crash_uploading_render_pregame_safe(text);
    }
    input_clear_all_rumblers();
    crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string, crash_report_path.m_crash_folder_name.m_string,
        "minidump.sdmp");
    if (file_reference_create_from_path(&file, crash_report_path.m_path.m_string, false) && file_exists(&file))
        file_delete(&file);
    if (!g_fake_minidump_creation)
    {
        long mode = g_network_configuration.minidump_generation;
        if (mode != _minidump_generation_none || g_minidump_always_force_regular_minidumps_with_ui)
        {
            unsigned long flags = 0;
            if (mode == _minidump_generation_minimini)
                flags |= 2;
            else
                flags &= ~2;
            if (mode == _minidump_generation_regular)
                flags |= 1;
            else
                flags &= ~1;
            if (enabled)
                flags |= 4;
            else
                flags &= ~4;
            crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string,
                crash_report_path.m_crash_folder_name.m_string, "minidump.sdmp");
            main_write_crash_minidump(flags, crash_report_path.m_path.m_string, exception_code, exception_record);
        }
    }
    if (enabled)
    {
        text[0] = 0;
        csstrnzcat(text, "\r\nCompressing crash report, please wait...", sizeof(text));
        crash_uploading_render_pregame_safe(text);
    }
}

// @address 0x1bd0d0 crash_uploading_render_pregame_safe
extern "C" void crash_uploading_render_pregame_safe(const char *text)
{
    if (text)
    {
        unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\cseries\\cseries_windows_debug.cpp", 497));
        main_render_pregame(_main_pregame_frame_crash_uploading, text);
        c_rasterizer::end_frame();
        unlock_resources_and_resume_render_thread(lock);
    }
}

// @address 0x1bd138 crash_report_folder_create_if_not_present
extern "C" void crash_report_folder_create_if_not_present(void)
{
    s_file_reference file;
    c_crash_report_output_path crash_report_path;
    c_static_string<260> path;
    path.print("%s%s", crash_report_path.m_root.m_string, crash_report_path.m_crash_folder_name.m_string);
    if (file_reference_create_from_path(&file, path, true) != 0 && !file_exists(&file))
    {
        file_create_parent_directories_if_not_present(&file);
        ::file_create(&file);
    }
}

c_crash_report_output_path::c_crash_report_output_path()
{
    clear();
    main_status_strncpy(m_root.m_string, "cache1:\\", 32);
    main_status_strncpy(m_crash_folder_name.m_string, "crash_report\\", 32);
}

// @address 0x1bd450 ?print@?$c_static_string@$0EIE@@@QAAPBDPBDZZ
template <long k_maximum_count>
const char *c_static_string<k_maximum_count>::print(const char *format, ...)
{
    va_list list;
    va_start(list, format);
    main_status_vsnprintf(m_string, k_maximum_count, format, list);
    va_end(list);
    return m_string;
}
template const char *c_static_string<1156>::print(const char *format, ...);
extern template const char *c_static_string<256>::print(const char *format, ...);
extern template const char *c_static_string<260>::print(const char *format, ...);


// @address 0x200af8 main_loading_progress_new
extern "C" void main_loading_progress_new(void)
{
    main_loop_pregame();
}


// @address 0x98ff90 g_main_crash_upload_progress



// @address 0x1f47a0 main_crash_update_upload_progress
extern "C" void main_crash_update_upload_progress(long current, long total)
{
    g_main_crash_upload_progress.current.set(current);
    g_main_crash_upload_progress.total.set(total);
}





// @address 0x1f4878 upload_debug_get_output
extern "C" bool upload_debug_get_output(char *buffer, long buffer_length)
{
    if (buffer != NULL)
    {
        *buffer = '\0';
        if (g_main_crash_upload_progress.complete.peek() != 0)
        {
            if (g_main_crash_upload_progress.failed.peek() != 0)
            {
                csnzappendf(buffer, 1024,
                    "\r\nFile upload to server complete.  Visit http://www.bungie.net for more information.  (Safe to reboot)");
                return true;
            }
            else
            {
                csnzappendf(buffer, 1024,
                    "\r\nFile upload to server failed.  Please visit http://www.bungie.net and report this.  (Safe to reboot)");
                return true;
            }
        }
        else
        {
            float percent;
            if (g_main_crash_upload_progress.total.peek() == 0)
            {
                percent = 0.0f;
            }
            else
            {
                percent = ((float)g_main_crash_upload_progress.current.peek() /
                              (float)g_main_crash_upload_progress.total.peek()) *
                    100.0f;
            }
            csnzappendf(buffer, 1024, "\r\nUploading files to server, please wait... %i %%", (int)percent);
            return true;
        }
    }
    return true;
}



// @address 0x1f49a0 crash_text_buffer_upload_callback
extern "C" void crash_text_buffer_upload_callback(bool, void *)
{
    g_crash_text.upload_completed = true;
}









// @address 0x1f4c20 upload_debug_start
extern "C" void upload_debug_start(void)
{
    c_crash_report_output_path crash_report_path;

    g_main_crash_upload_progress.active.set(1);
    g_main_crash_upload_progress.current.set(0);
    g_main_crash_upload_progress.total.set(100);

    progress_new("uploading crash files");
    unsigned long tick = GetTickCount();

    s_progress_globals *globals = &progress_globals;
    if (globals->currently_valid)
    {
        globals->last_progress = 0;
        globals->last_milliseconds = tick;
        if (!globals->disable_callbacks)
        {
            if (globals->custom_callbacks.update_proc != NULL)
            {
                globals->custom_callbacks.update_proc(globals->description, 0, 0, globals->custom_callbacks.user_data);
            }
            else if (globals->default_callbacks.update_proc != NULL)
            {
                globals->default_callbacks.update_proc(globals->description, 0, 0, globals->default_callbacks.user_data);
            }
        }
    }

    if (g_network_configuration.minidump_generation == _minidump_generation_none)
    {
        crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string,
            crash_report_path.m_crash_folder_name.m_string, "crash_screenshot.dds");
        netdebug_upload_file(NULL, crash_report_path.m_path.m_string, main_crash_update_upload_progress, progress_finish_crash_report, NULL);
    }
    else
    {
        crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string,
            crash_report_path.m_crash_folder_name.m_string, "minidump.sdmp");
        netdebug_upload_file(
            NULL, crash_report_path.m_path.m_string, main_crash_update_upload_progress, upload_debug_minidump_sequential_completion_callback, NULL);
    }
}

// @address 0x1f4da8 upload_debug_minidump_sequential_completion_callback
extern "C" void upload_debug_minidump_sequential_completion_callback(bool minidump_success, void *)
{
    if (minidump_success != 0)
    {
        c_crash_report_output_path crash_report_path;

        g_main_crash_upload_progress.current.set(0);
        g_main_crash_upload_progress.total.set(100);
        crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string,
            crash_report_path.m_crash_folder_name.m_string, "crash_screenshot.dds");
        netdebug_upload_file(NULL, crash_report_path.m_path.m_string, main_crash_update_upload_progress, progress_finish_crash_report, NULL);
        return;
    }

    g_main_crash_upload_progress.failed.set(0);
    g_main_crash_upload_progress.active.set(0);
    g_main_crash_upload_progress.complete.set(1);
    progress_finish_crash_report(false, NULL);
}




// @address 0x1f49b8 write_crash_text_buffer_to_disk
extern "C" int write_crash_text_buffer_to_disk()
{
    bool success = false;
    unsigned long error = 0;
    s_file_reference reference;
    s_main_crash_report_writer writer;
    c_crash_report_output_path crash_report_path;

    writer.m_write_buffer = 0;
    writer.m_write_buffer_size = 0;
    writer.m_write_buffer_count = 0;
    crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string, crash_report_path.m_crash_folder_name.m_string,
        "crash_user_input.txt");
    file_reference_create_from_path(&reference, crash_report_path.m_path.m_string, false);
    bool opened = ::file_create(&reference) && file_open(&reference, FLAG(_permission_write_bit), &error);

    writer.m_file = &reference;
    writer.m_write_buffer = writer.m_buffer;
    writer.m_write_buffer_size = sizeof(writer.m_buffer);
    writer.m_write_buffer_count = 0;
    g_crash_text.buffer[1023] = 0;
    bool written = opened && aligned_buffered_file_writer_write(&writer, g_crash_text.buffer, strlen(g_crash_text.buffer));
    success = written && aligned_buffered_file_writer_flush(&writer);
    file_close(&reference);
    return success;
}

extern "C" void crash_user_input_upload_now(const char *source, long size)
{
    char *destination = g_crash_text.buffer;
    strncpy(destination, source, size);
    g_crash_text.buffer[size - 1] = 0;
    write_crash_text_buffer_to_disk();
    c_crash_report_output_path crash_report_path;
    g_crash_text.upload_in_progress = true;
    crash_report_path.m_path.print("%s%s%s", crash_report_path.m_root.m_string, crash_report_path.m_crash_folder_name.m_string,
        "crash_user_input.txt");
    netdebug_upload_file(NULL, crash_report_path.m_path.m_string, NULL, crash_text_buffer_upload_callback, NULL);
}

void __tls_set_g_physics_constants_allocator(void *new_address)
{
    g_physics_constants = (s_physics_constants *)new_address;
}



// @address 0x236f68 ?deallocate@?$t_restricted_allocation_manager@$02$0A@$0A@$1?__tls_set_g_physics_constants_allocator@@YAXPAX@Z@@UAAXPAX@Z
template<>
void t_restricted_allocation_manager<k_game_state_shared_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_physics_constants_allocator>::deallocate(
    void *memory)
{
    int value = m_member_index;
    g_physics_constants = 0;
    restricted_region_free_member(k_game_state_shared_region, value);
}






typedef char main_writer_entry_count_offset[(sizeof(void *) != 4 || ((offsetof(s_main_block_writer, entry_count) == 0x27c))) ? 1 : -1];
typedef char main_writer_context_rva[(sizeof(void *) != 4 || ((offsetof(s_main_block_writer, context_rva) == 0x280))) ? 1 : -1];
typedef char main_writer_sections_offset[(sizeof(void *) != 4 || ((offsetof(s_main_block_writer, sections) == 0x7c))) ? 1 : -1];
typedef char main_writer_section_count_offset[(sizeof(void *) != 4 || ((offsetof(s_main_block_writer, section_count) == 0x284))) ? 1 : -1];



// @address 0x2bce30 minidump_writer_write_header
extern "C" bool minidump_writer_write_header(s_main_block_writer *writer)
{
    bool result = false;
    if (writer->device->is_valid())
    {
        if (writer->source != NULL)
        {
            _MINIDUMP_HEADER header;
            memset(&header, 0, sizeof(header));
            writer->source->get_minidump_header(&header, 8);
            if (writer->mode == 3)
            {
                header.fields.flags.QuadPart = 2;
            }
            if (writer->byte_swap == 0)
            {
                unsigned long flags_high = header.words[7];
                unsigned long flags_low = header.words[6];
                unsigned long checksum = header.words[4];
                unsigned long stream_count = header.words[2];
                unsigned long signature = header.words[0];
                unsigned long directory_rva = header.words[3];
                unsigned long timestamp = header.words[5];
                unsigned long version = header.words[1];
                header.words[4] = _byteswap_ulong(checksum);
                header.words[2] = _byteswap_ulong(stream_count);
                header.words[0] = _byteswap_ulong(signature);
                header.words[3] = _byteswap_ulong(directory_rva);
                header.words[5] = _byteswap_ulong(timestamp);
                header.words[1] = _byteswap_ulong(version);
                header.fields.flags.QuadPart = (((unsigned __int64)_byteswap_ulong(flags_high)) << 32) | (unsigned int)_byteswap_ulong(flags_low);
            }
            result = writer->device->write(&header, sizeof(header));
        }
    }
    return result;
}

static __forceinline void main_swap_first(unsigned int *p)
{
    if (p)
    {
        unsigned int z = _byteswap_ulong(p[2]);
        unsigned int y = _byteswap_ulong(p[1]);
        p[0] = _byteswap_ulong(p[0]);
        p[2] = z;
        p[1] = y;
    }
}

static __forceinline void main_swap_last(unsigned int *p)
{
    if (p)
    {
        unsigned int x = _byteswap_ulong(p[0]);
        unsigned int y = _byteswap_ulong(p[1]);
        p[2] = _byteswap_ulong(p[2]);
        p[0] = x;
        p[1] = y;
    }
}

// @address 0x2bcfb8 minidump_writer_write_stream_directories
extern "C" bool minidump_writer_write_stream_directories(s_main_block_writer *writer)
{
    bool result = false;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        result = true;
        for (long index = 0; result && index < 8; ++index)
        {
            unsigned int *header = (unsigned int *)&writer->headers[index];
            if (writer->byte_swap == 0)
                main_swap_first(header);
            result = writer->device->write(header, 12);
            if (writer->byte_swap == 0)
                main_swap_last(header);
        }
    }
    return result;
}

// @address 0x2be600 minidump_writer_write_inclusive_memory_descriptors_internal
extern "C" unsigned char minidump_writer_write_inclusive_memory_descriptors_internal(s_main_block_writer *writer, long offset)
{
    bool result = false;
    s_main_stream_block block;
    if (writer->device->is_valid())
    {
        if (writer->source != NULL)
        {
            result = true;
            unsigned long index = 0;
            long q0 = 0;
            long q1 = 0;
            long q2 = 0;
            long *section_size = &writer->sections[0].size;
            memset(&block, 0, sizeof(block));
            do
            {
                if (index >= writer->section_count) break;
                block.third = offset;
                block.second = *section_size;
                block.first = section_size[-1];
                if (writer->byte_swap == 0)
                    main_encode_stream_block(&block);
                result = writer->device->write(&block, 16);
                q0 = offset;
                q1 = offset;
                q2 = offset;
                offset += *section_size;
                section_size += 2;
                index++;
            } while (result);
        }
    }
    return result;
}


// @address 0x2be6e0 ?write_inclusive_memory_descriptors64_internal@s_main_block_writer@@QAAEXZ
unsigned char s_main_block_writer::write_inclusive_memory_descriptors64_internal()
{
    unsigned int i = 0;
    bool result = false;
    if (device->is_valid() && source != 0)
    {
        result = true;
        long *pair = &sections[0].size;
        s_main_pair_header header;
        memset(&header, 0, sizeof(header));
        do
        {
            if (i >= section_count) break;
            int first = (int)pair[-1];
            header.second = (unsigned long)*pair;
            header.first = first;
            if (byte_swap == 0)
            {
                main_encode_pair_entry((unsigned __int64 *)&header);
            }
            result = device->write(&header, 16);
            i++;
            pair += 2;
        } while (result);
    }
    return result;
}

// @address 0x2be7b0 minidump_writer_write_inclusive_memory_raw_internal
extern "C" bool minidump_writer_write_inclusive_memory_raw_internal(s_main_block_writer *writer)
{
    bool success = false;
    if (writer->device->is_valid() && writer->source) {
        success = true;
        for (unsigned long i = 0; success && i < writer->section_count; i++)
            success = writer->device->write(writer->sections[i].offset, writer->sections[i].size);
    }
    return success;
}


struct s_minidump_writer;



// @address 0x2bdd08 minidump_writer_write_memory_inclusive_internal_no_committed
extern "C" int minidump_writer_write_memory_inclusive_internal_no_committed(s_main_block_writer *writer)
{
    int result = 0;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        long data_size = (writer->section_count << 4) + 4;
#if !defined(_XBOX) || defined(__clang__)
        minidump_writer_update_stream_directory(
            (s_minidump_writer *)writer, writer->device->tell(), data_size, 5);
        unsigned char ok = minidump_writer_write_unsigned_long(writer, writer->section_count);
#else
        // The Xbox directory-entry leaf leaves the writer in r3 for the next call.
        s_main_block_writer *w2 = minidump_writer_update_stream_directory(
            (s_minidump_writer *)writer, writer->device->tell(), data_size, 5);
        unsigned char ok = minidump_writer_write_unsigned_long(w2, writer->section_count);
#endif
        long offset = writer->device->tell() + (writer->section_count << 4);
        unsigned char descriptors_written = (ok != 0) && (minidump_writer_write_inclusive_memory_descriptors_internal(writer, offset) != 0);
        unsigned char section_data_written = (descriptors_written != 0) && (minidump_writer_write_inclusive_memory_raw_internal(writer) != 0);
        result = section_data_written;
    }
    return result;
}

// @address 0x2be850 minidump_writer_write_virtual_memory_descriptors_internal
extern "C" bool minidump_writer_write_virtual_memory_descriptors_internal(s_main_block_writer *writer, long offset)
{
    bool result = false;
    unsigned long start = 0;
    unsigned long length = 0;
    if (writer->device->is_valid() && writer->source) {
        s_main_stream_block entry;
        memset(&entry, 0, sizeof(entry));
        if (writer->source->start_committed_region_query()) {
            bool success = true;
            do {
                if (writer->source->get_next_committed_region_info(&start, &length)) {
                    long size = length;
                    unsigned long position = start;
                    if (!minidump_writer_should_ignore_memory_region(writer, position, size)) {
                        long native_order = writer->byte_swap;
                        entry.second = size;
                        entry.third = offset;
                        entry.first = position;
                        if (native_order == 0)
                            main_encode_stream_block(&entry);
                        success = writer->device->write(&entry, sizeof(entry));
                        offset = length + offset;
                    }
                } else {
                    break;
                }
            } while (success);
            writer->source->end_committed_region_query();
            result = success;
        }
    }
    return result;
}


// @address 0x2be998 minidump_writer_write_virtual_memory_descriptors64_internal
extern "C" bool minidump_writer_write_virtual_memory_descriptors64_internal(s_main_block_writer *writer)
{
    unsigned long start = 0;
    unsigned long length = 0;
    bool result = false;
    if (writer->device->is_valid() && writer->source) {
        unsigned __int64 entry[2];
        memset(entry, 0, sizeof(entry));
        if (writer->source->start_committed_region_query()) {
            bool ok = true;
            do {
                if (!writer->source->get_next_committed_region_info(&start, &length)) break;
                if (!minidump_writer_should_ignore_memory_region(writer, start, length)) {
                    entry[0] = start;
                    entry[1] = length;
                    if (writer->byte_swap == 0) main_encode_pair_entry(entry);
                    ok = writer->device->write(entry, 16);
                }
            } while (ok);
            writer->source->end_committed_region_query();
            result = ok;
        }
    }
    return result;
}

// @address 0x2bec48 minidump_writer_write_module_memory_descriptors_internal
extern "C" bool minidump_writer_write_module_memory_descriptors_internal(s_main_block_writer *writer, long offset, unsigned long count)
{
    bool ok = false;
    s_main_stream_block block;
    unsigned long key = 0;
    unsigned long value = 0;

    block.first = 0;
    memset(&block.second, 0, sizeof(block.second) + sizeof(block.third));
    if (writer->device->is_valid() && writer->source) {
        ok = true;
        unsigned long index = 0;
        do {
            if (index >= count) return ok;
            if (writer->source->start_module_section_memory_query(index)) {
                while (ok && writer->source->get_next_module_section_memory_info(&key, &value)) {
                    block.third = offset;
                    block.first = key;
                    block.second = value;
                    if (writer->byte_swap == 0) main_encode_stream_block(&block);
                    ok = writer->device->write(&block, 16);
                    offset += value;
                }
                writer->source->end_module_section_memory_query();
            }
            index++;
        } while (ok);
    }
    return ok;
}

// @address 0x2bed98 minidump_writer_write_module_memory_descriptors64_internal
extern "C" unsigned char minidump_writer_write_module_memory_descriptors64_internal(s_main_block_writer *writer, unsigned long count)
{
    bool result = false;
    unsigned __int64 entry[2] = {0};
    unsigned long first = 0;
    unsigned long second = 0;
    if (writer->device->is_valid() && writer->source)
    {
        bool success = true;
        unsigned long index = 0;
        do
        {
            if (index >= count) break;
            if (writer->source->start_module_section_memory_query(index))
            {
                while (success && writer->source->get_next_module_section_memory_info(&first, &second))
                {
                    entry[0] = first;
                    entry[1] = second;
                    if (writer->byte_swap == 0) main_encode_pair_entry(entry);
                    success = writer->device->write(entry, sizeof(entry));
                }
                writer->source->end_module_section_memory_query();
            }
            ++index;
        } while (success);
        result = success;
    }
    return result;
}

// @address 0x2bf048 minidump_writer_compute_inclusive_raw_memory
extern "C" long minidump_writer_compute_inclusive_raw_memory(s_main_block_writer *writer)
{
    long total = 0;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        for (unsigned long i = 0; i < writer->section_count; i++)
        {
            total += writer->sections[i].size;
        }
    }
    return total;
}

// @address 0x2bf0d8 minidump_writer_compute_module_sections_raw_memory
extern "C" unsigned long minidump_writer_compute_module_sections_raw_memory(s_main_block_writer *writer, unsigned long count)
{
    unsigned long total = 0;
    unsigned long key = 0;
    unsigned long value = 0;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        for (unsigned long index = 0; index < count; index++)
        {
            if (writer->source->start_module_section_memory_query(index))
            {
                while (writer->source->get_next_module_section_memory_info(&key, &value))
                    total += value;
                writer->source->end_module_section_memory_query();
            }
        }
    }
    return total;
}

// @address 0x2bf1d8 minidump_writer_write_unsigned_long
extern "C" bool minidump_writer_write_unsigned_long(s_main_block_writer *writer, unsigned long value)
{
    bool result = false;
    if (writer->device->is_valid())
    {
        if (writer->byte_swap == 0)
        {
            value = _byteswap_ulong(value);
        }
        result = writer->device->write(&value, 4);
    }
    return result;
}

// @address 0x2bf278 minidump_writer_write_unsigned_int64
extern "C" bool minidump_writer_write_unsigned_int64(s_main_block_writer *writer, unsigned __int64 value)
{
    bool result = false;
    if (writer->device->is_valid())
    {
        if (writer->byte_swap == 0)
        {
            unsigned long low = ((const ULARGE_INTEGER *)&value)->LowPart;
            unsigned long high = ((const ULARGE_INTEGER *)&value)->HighPart;
            value = ((unsigned __int64)_byteswap_ulong(low) << 32) | (unsigned int)_byteswap_ulong(high);
        }
        result = writer->device->write(&value, 8);
    }
    return result;
}

static __forceinline bool main_in_range(unsigned long value, unsigned long low, unsigned long high)
{
    bool result = false;
    if (value >= low && value <= high)
        result = true;
    return result;
}

// @address 0x2bf798 minidump_writer_should_ignore_memory_region
extern "C" bool minidump_writer_should_ignore_memory_region(s_main_block_writer *writer, unsigned long start, long length)
{
    bool result = true;
    unsigned long end = start + length;
    long mode = writer->mode;
    if (mode == 0 || mode == 1 || mode == 3)
    {
        result = false;
    }
    else if (mode == 2)
    {
        unsigned long count = writer->section_count;
        result = false;
        for (unsigned long i = 0; i < count; i++)
        {
            unsigned long low = writer->sections[i].offset;
            unsigned long high = low + writer->sections[i].size;
            if (main_in_range(start, low, high))
                return true;
            if (main_in_range(end, low, high))
                return true;
        }
    }
    return result;
}

// @address 0x2bf868 minidump_writer_get_valid_committed_region_count
extern "C" unsigned __int64 minidump_writer_get_valid_committed_region_count(s_main_block_writer *writer)
{
    unsigned __int64 count = 0;
    unsigned long start = 0;
    unsigned long length = 0;

    if (writer->device->is_valid() && writer->source != NULL)
    {
        if (writer->source->start_committed_region_query())
        {
            while (writer->source->get_next_committed_region_info(&start, &length))
            {
                if (!minidump_writer_should_ignore_memory_region(writer, start, length))
                    count++;
            }
            writer->source->end_committed_region_query();
        }
    }
    return count;
}


static __forceinline unsigned __int64 main_byte_swap64(unsigned __int64 value)
{
    u_main_word_pair source;
    source.value = value;
    return ((unsigned __int64)_byteswap_ulong(source.words.low) << 32) | _byteswap_ulong(source.words.high);
}

// @address 0x315708 main_encode_stream_block
extern "C" void main_encode_stream_block(s_main_stream_block *data)
{
    if (data)
    {
        unsigned __int64 first = data->first;
        data->second = _byteswap_ulong(data->second);
        data->third = _byteswap_ulong(data->third);
        data->first = main_byte_swap64(first);
    }
}

// @address 0x315770 main_encode_pair_entry
extern "C" void main_encode_pair_entry(unsigned __int64 *data)
{
    if (data)
    {
        unsigned __int64 second = data[1];
        unsigned __int64 first = data[0];
        data[1] = main_byte_swap64(second);
        data[0] = main_byte_swap64(first);
    }
}

void __tls_set_g_water_interaction_event_allocator(void *new_address)
{
    g_water_new_interaction_events = (s_new_interaction_event *)new_address;
}

// 0x211810: one pass over the four controllers. Each signed-in controller's cached profile summary is compared with the
// live one; when the live element handle is better, a load screen message is posted and the profile gets the handle.
// @address 0x4ecd0 ??_7c_load_spartan_rank_screen_message@@6B@







// TU2 (12070): fills one controller's state from the playlist the player is in (their
// hopper statistics, the playlist's rank and the leaderboard's highest skill) and works out the player's spartan
// milestone in it, as TU0's network_configuration_get_player_class did from the global rank. False when the player
// has no playlist statistics yet.
// @address 0x221d38 ?update_player_state@c_spartan_program_handler@@AAA_NW4e_controller_index@@@Z
bool c_spartan_program_handler::update_player_state(e_controller_index controller_index)
{
    s_player_state *entry = &m_player_state[controller_index];
    if (controller_index == -1)
        return false;
    long player_index = user_interface_session_get_player_at_local_controller(controller_index);
    if (player_index == -1)
        return false;
    const s_player_configuration *player = user_interface_session_get_player_data(player_index);
    if (player == 0 || !player->client.hopper_statistics.valid)
        return false;
    const c_hopper_configuration *hopper = multiplayer_game_hoppers_get_hopper_configuration(player->client.hopper_statistics.hopper_identifier);
    if (hopper == 0)
        return false;
    bool skill_valid = false;
    long user_index = g_controller_globals.controller[controller_index].m_user_index;
    if ((unsigned long)user_index <= 3) {
        const s_network_leaderboard_query_user_statistics *user = &network_leaderboard_globals.query_user_stats[user_index];
        if (user->valid && (user->highest_skill_update_state == _network_leaderboard_user_highest_skill_update_ready || user->highest_skill_update_state == _network_leaderboard_user_highest_skill_update_uploading)) {
            long highest_skill = user->queried_stats.stats[_leaderboard_statistic_global_highest_skill_level_attained].stat_data.value.integer;
            if (highest_skill <= 1)
                highest_skill = 1;
            else if (highest_skill >= 50)
                highest_skill = 50;
            entry->player_stats.highest_skill = highest_skill;
            if (highest_skill <= user->highest_skill)
                highest_skill = user->highest_skill;
            entry->player_stats.highest_skill = highest_skill;
            skill_valid = true;
        }
    }
    if (!skill_valid)
        return false;
    long global_experience = 0;
    long global_rank = 0;
    long global_grade = 0;
    entry->hopper_id = hopper->get_hopper_identifier();
    entry->xlast_index = hopper->get_hopper_configuration()->xlast_index;
    multiplayer_game_hopper_compute_player_experience_rank_and_grade(player, &global_experience, &global_rank, &global_grade,
        &entry->player_stats.experience, &entry->player_stats.rank, &entry->player_stats.grade);
    entry->player_stats.games_completed = player->client.hopper_statistics.games_completed;
    e_experience_milestone milestone = _experience_milestone_none;
    if (entry->player_stats.highest_skill != -1 && !g_network_configuration_globals.last_download_failed && g_network_configuration_globals.has_downloaded_network_configuration) {
        if (entry->player_stats.rank >= _experience_rank_lieutenant && entry->player_stats.highest_skill >= g_network_configuration.hopper_skill_for_rank[7])
            milestone = _experience_milestone_officer;
        else if (entry->player_stats.rank >= _experience_rank_sergeant)
            milestone = _experience_milestone_spartan;
        else if (entry->player_stats.experience >= g_network_configuration.basic_training_completion_minimum_experience
            || entry->player_stats.games_completed >= g_network_configuration.basic_training_completion_minimum_games_completed)
            milestone = _experience_milestone_training;
        else if (entry->player_stats.rank >= _experience_rank_recruit || entry->player_stats.games_completed > 0)
            milestone = _experience_milestone_recruit;
    }
    entry->milestone = milestone;
    return true;
}

// TU2 (12070); replaces TU0's controller_update_signin_cache (0x8ea58). Every controller signed in to the
// machine as a real (not guest, not unsigned-in) user gets its entry refilled; the rest are marked not valid.
// @address 0x221f88 ?update_player_states@c_spartan_program_handler@@AAAXXZ
void c_spartan_program_handler::update_player_states()
{
    long controller_index = _controller0;
    long next_controller_index;
    do {
        c_controller_interface *controller = &g_controller_globals.controller[controller_index];
        bool valid = false;
        if (controller != 0 && controller->is_signed_in_to_machine() && !controller->is_guest() &&
            !controller->is_unsigned_in_user())
            valid = update_player_state((e_controller_index)controller_index);
        m_player_state[controller_index].valid = valid;
        next_controller_index = -1;
        if ((unsigned long)controller_index <= _controller2)
            next_controller_index = controller_index + 1;
        controller_index = next_controller_index;
    } while (next_controller_index != -1);
}

// TU2 (12070): ranks are kept per playlist. Each valid state names a playlist and its profile slot
// (c_player_profile_interface::last_played.spartan_program_best_rank); a slot that held another playlist is reset to 0, and when the
// cached rank_grade passes the one saved in the slot the rank dialog is posted and the slot is saved with it.
// TU0 compared the global rank against the cache and saved nothing.
// @address 0x2221b8 ?update_ranks@c_spartan_program_handler@@AAAXXZ
void c_spartan_program_handler::update_ranks()
{
    long controller_index = _controller0;
    long next_controller_index;
    do {
        s_player_state *entry = &m_player_state[controller_index];
        if (entry->valid) {
            c_player_profile_interface *player_profile = g_controller_globals.controller[controller_index].get_player_profile_interface();
            long rank_grade = (entry->player_stats.rank << 2) | entry->player_stats.grade;
            const s_hopper_best_rank *saved = &player_profile->m_multiplayer.spartan_program_best_rank[entry->xlast_index];
            long saved_rank_grade = saved->best_rank_index;
            if ((unsigned short)saved->hopper_id != entry->hopper_id) {
                player_profile->set_spartan_program_best_rank(entry->xlast_index, entry->hopper_id, 0, true);
                saved_rank_grade = 0;
            }
            if (rank_grade > saved_rank_grade &&
                !is_rank_or_milestone_dialog_showing()) {
                void *message_storage = user_interface_malloc_tracked(sizeof(c_load_spartan_rank_screen_message), 0, 0);
                if (message_storage != 0) {
                    c_load_spartan_rank_screen_message *message =
                        new (message_storage) c_load_spartan_rank_screen_message((e_controller_index)controller_index, _console_window,
                            (e_experience_rank)(saved_rank_grade >> 2), (e_experience_grade)(saved_rank_grade & 3),
                            (e_experience_rank)entry->player_stats.rank, (e_experience_grade)entry->player_stats.grade);
                    ::user_interface_messaging_post(message);
                }
                player_profile->set_spartan_program_best_rank(entry->xlast_index, entry->hopper_id, rank_grade, true);
            }
        }
        next_controller_index = -1;
        if ((unsigned long)controller_index <= _controller2)
            next_controller_index = controller_index + 1;
        controller_index = next_controller_index;
    } while (next_controller_index != -1);
}

// TU2 (12070): the spartan milestone now comes from the player's state in their playlist. When it
// passes the one saved in the profile (last_played.spartan_program_best_milestone), the milestone dialog is posted, the matching
// achievement is granted and the profile saves it. TU0 compared the global player class against the cache and
// updated the cache too.
// @address 0x222088 ?update_milestones@c_spartan_program_handler@@AAAXXZ
void c_spartan_program_handler::update_milestones()
{
    long controller_index = _controller0;
    long next_controller_index;
    do {
        s_player_state *entry = &m_player_state[controller_index];
        if (entry->valid) {
            c_player_profile_interface *player_profile = g_controller_globals.controller[controller_index].get_player_profile_interface();
            if (entry->milestone > player_profile->m_multiplayer.spartan_program_best_milestone &&
                !is_rank_or_milestone_dialog_showing()) {
                void *message_storage = user_interface_malloc_tracked(sizeof(c_load_spartan_milestone_screen_message), 0, 0);
                if (message_storage != 0) {
                    c_load_spartan_milestone_screen_message *message = new (message_storage) c_load_spartan_milestone_screen_message(
                        (e_controller_index)controller_index, _console_window, (e_experience_milestone)entry->milestone);
                    ::user_interface_messaging_post(message);
                }
                switch (entry->milestone) {
                case _experience_milestone_training:
                    game_grant_achievement_to_local_player((e_controller_index)controller_index, _achievement_spartan_recruit, true);
                    break;
                case _experience_milestone_spartan:
                    game_grant_achievement_to_local_player((e_controller_index)controller_index, _achievement_spartan_graduate, true);
                    break;
                case _experience_milestone_officer:
                    game_grant_achievement_to_local_player((e_controller_index)controller_index, _achievement_spartan_officer, true);
                    break;
                }
                if (entry->milestone >= 0)
                    player_profile->set_spartan_program_best_milestone(entry->milestone, true);
            }
        }
        next_controller_index = -1;
        if ((unsigned long)controller_index <= _controller2)
            next_controller_index = controller_index + 1;
        controller_index = next_controller_index;
    } while (next_controller_index != -1);
}

// 0x211ab8: refresh every controller's Spartan program state, then post campaign-difficulty
// and profile-summary load-screen messages unless the topmost screen or the
// current game mode hides them.
extern "C" {


}

// 0x126b38 natural source
// @address 0x136a20 game_frame
struct s_scripted_exposure;


extern "C" void game_frame(float delta_time)
{
    if (delta_time > 0.0f)
    {
        for (short i = 0; i < 4; i++)
        {
            widget_type_definition *type = &widget_type_definitions[i];
            if (type->update != 0)
                type->update(delta_time);
        }
        ::game_sound_update(delta_time);
        scenario_interpolators_frame_update(delta_time);
        scripted_exposure_game_globals->update_scripted_exposure(delta_time);
    }
    c_render_globals::set_frame_time(c_render_globals::get_frame_time() + delta_time);
    g_player_effect_globals->render_time_available = delta_time;
    tls_game_globals()->game_had_an_update_tick_this_frame = false;
}



// @address 0x1ba020 ?main_reset_map_private@@YAXXZ
void main_reset_map_private()
{
    if (game_in_progress_inline() && !game_time_get_paused())
    {
        main_clear_global_pending_zone_activation(-1);
#if !defined(_XBOX) || defined(__clang__)
        simulation_campaign_state_host_reload_begin();
#endif
        main_game_reset_map(main_globals.reset_map_random_seed);
        main_globals.reset_map = 0;
        main_globals.reset_map_random_seed = false;
    }
}

// @address 0x1ba220 main_modify_zone_activation_private
extern "C" void main_modify_zone_activation_private(void)
{
    main_globals.modify_zone_activation = 0;
    if (game_in_progress_inline())
        scenario_modify_active_zones((const s_scenario_zone_activation *)&main_globals.deactivating_designer_zone_mask);
    main_globals.deactivating_designer_zone_mask = 0;
    main_globals.activating_designer_zone_mask = 0;
    main_globals.deactivating_cinematic_zone_mask = 0;
    main_globals.activating_cinematic_zone_mask = 0;
}


// @address 0x222310 ?is_rank_or_milestone_dialog_showing@c_spartan_program_handler@@AAA_NXZ
bool c_spartan_program_handler::is_rank_or_milestone_dialog_showing()
{
    c_gui_screen_widget *rank_dialog = g_window_manager.get_screen_by_name(_console_window, _string_id_gui__spartan_rank_dialog);
    c_gui_screen_widget *milestone_dialog = g_window_manager.get_screen_by_name(_console_window, _string_id_gui__spartan_milestone_dialog);
    bool result;
    if ((rank_dialog == 0 || rank_dialog->transitioning_out()) && (milestone_dialog == 0 || milestone_dialog->transitioning_out()) &&
        c_window_manager::is_screen_queued_to_be_loaded(_string_id_gui__spartan_rank_dialog, _console_window) == 0 &&
        c_window_manager::is_screen_queued_to_be_loaded(_string_id_gui__spartan_milestone_dialog, _console_window) == 0)
        result = false;
    else
        result = true;
    return result;
}

// TU2 (12070): one flag gates both updates (TU0 kept two that were always equal), the states are refilled by
// update_player_states, and after the rank update two Vidmaster achievements are granted: Lightswitch for rank 7
// in the playlist, 7 on 7 for 7 playlist experience on the 7th day of a month.
// @address 0x222408 ?update@c_spartan_program_handler@@QAAXXZ
void c_spartan_program_handler::update()
{
    bool show = true;
    c_gui_screen_widget *node = g_window_manager.get_topmost_screen(_console_window);
    game_globals_storage *globals = tls_game_globals();
    bool active = globals && (globals->initializing || globals->map_active);
    if (!active || globals->options.game_mode != _game_mode_ui_shell)
        show = false;
    if (node) {
        switch (node->get_name()) {
        case _string_id_gui__spartan_milestone_dialog:
        case _string_id_gui__spartan_rank_dialog:
        case _string_id_gui__gui_alert_toast:
        case _string_id_gui__gui_alert_ingame_full:
        case _string_id_gui__gui_alert_ingame_split:
        case _string_id_gui__gui_dialog_two_items:
        case _string_id_gui__gui_dialog_four_items:
        case _string_id_gui__in_progress:
            show = false;
            break;
        }
    }
    update_player_states();
    if (show) {
        update_milestones();
        update_ranks();
        long controller_index = _controller0;
        long next_controller_index;
        do {
            s_player_state *entry = &m_player_state[controller_index];
            if (entry->valid) {
                if (entry->player_stats.rank == _experience_rank_lieutenant)
                    game_grant_achievement_to_local_player((e_controller_index)controller_index, _achievement_dlc_vidmaster_challenge_lightswitch, true);
                s_date_and_time date_and_time;
                game_time_get_date_and_time(&date_and_time);
                if (date_and_time.day == 7 && entry->player_stats.experience == 7)
                    game_grant_achievement_to_local_player((e_controller_index)controller_index, _achievement_dlc_vidmaster_challenge_7_on_7, true);
            }
            next_controller_index = -1;
            if ((unsigned long)controller_index <= _controller2)
                next_controller_index = controller_index + 1;
            controller_index = next_controller_index;
        } while (next_controller_index != -1);
    }
}

// @address 0x2bf4b0 minidump_writer_write_memory_region
extern "C" bool minidump_writer_write_memory_region(s_main_block_writer *writer, const char *memory, long length)
{
    bool result = false;
    if (writer->source != NULL)
    {
        if (writer->device->is_valid())
        {
            if (memory != NULL && length > 0)
            {
                if (writer->source->should_resolve_memory())
                {
                    unsigned long offset = 0;
                    result = true;
                    do
                    {
                        if (offset >= (unsigned long)length)
                            break;
                        long chunk = length - (long)offset;
                        if ((unsigned long)chunk >= 0x400)
                            chunk = 0x400;
                        unsigned long actual = 0;
                        if (!writer->source->resolve_memory(memory + offset, chunk, g_main_minidump_copy_buffer, &actual))
                        {
                            const char *fallback = "XXminidump could not resolve this memoryXX";
                            long fallback_length = strlen(fallback);
                            if (chunk > 0)
                            {
                                long copied = 0;
                                do
                                {
                                    long piece = chunk - copied;
                                    if (piece >= fallback_length)
                                        piece = fallback_length;
                                    strncpy(g_main_minidump_copy_buffer + copied, fallback, piece);
                                    copied += piece;
                                } while (copied < chunk);
                            }
                            actual = chunk;
                        }
                        result = writer->device->write(g_main_minidump_copy_buffer, actual);
                        offset += actual;
                    } while (result);
                }
                else
                    result = writer->device->write(memory, length);
            }
        }
    }
    return result;
}

// @address 0x2bead8 minidump_writer_write_virtual_memory_raw_internal
extern "C" bool minidump_writer_write_virtual_memory_raw_internal(s_main_block_writer *writer, unsigned long count)
{
    bool result = false;
    unsigned long index = 0;
    unsigned long start = 0;
    unsigned long length = 0;
    if (writer->device->is_valid() && writer->source && count)
    {
        if (writer->source->start_committed_region_query())
        {
            bool success = true;
            do
            {
                if (!writer->source->get_next_committed_region_info(&start, &length)) break;
                long size = length;
                unsigned long position = start;
                if (!minidump_writer_should_ignore_memory_region(writer, position, size))
                    success = minidump_writer_write_memory_region(writer, static_cast<const char *>(pointer_from_address(position)), size);
                ++index;
                if (writer->progress)
                    writer->progress((float)index * 50.0f / (float)count + 50.0f);
            } while (success);
            writer->source->end_committed_region_query();
            result = success;
        }
    }
    return result;
}


static __forceinline bool main21_write_blocks(s_main_block_writer *writer, unsigned long count)
{
    bool result = false;
    unsigned long start = 0;
    unsigned long length = 0;
    if (writer->device->is_valid() && writer->source)
    {
        bool success = true;
        unsigned long index = 0;
        do
        {
            if (index >= count) break;
            if (writer->source->start_module_section_memory_query(index))
            {
                while (success && writer->source->get_next_module_section_memory_info(&start, &length))
                    success = minidump_writer_write_memory_region(writer, static_cast<const char *>(pointer_from_address(start)), length);
                writer->source->end_module_section_memory_query();
            }
            if (writer->progress)
                writer->progress((float)(index + 1) * 50.0f / (float)count);
            ++index;
        } while (success);
        return success;
    }
    return result;
}
// @address 0x2beee0 minidump_writer_write_module_memory_raw_internal
extern "C" bool minidump_writer_write_module_memory_raw_internal(s_main_block_writer *writer, unsigned long count)
{
    return main21_write_blocks(writer, count);
}

// @address 0x2bde28 minidump_writer_write_memory_inclusive_internal_committed
extern "C" int minidump_writer_write_memory_inclusive_internal_committed(s_main_block_writer *writer)
{
    int result = 0;
    long total = 0;
    unsigned long size = 0;
    unsigned long count = 0;
    unsigned long item_size = 0;
    if (writer->device->is_valid() && writer->source) {
        writer->source->get_committed_region_count(&size);
        writer->source->get_loaded_module_count(&count);
        total = writer->section_count + size;
        for (unsigned long i = 0; i < count; i++) {
            writer->source->get_loaded_module_section_count(i, &item_size);
            total = item_size + total;
        }
        int base = writer->device->tell();
        if (writer->entry_count < 8) {
            writer->headers[writer->entry_count].rva = base;
            writer->headers[writer->entry_count].data_size = total * 16 + 4;
            writer->headers[writer->entry_count].stream_type = 5;
            writer->entry_count++;
        }
        unsigned char ok = minidump_writer_write_unsigned_long((s_main_block_writer *)writer, total);
        long offset = writer->device->tell() + total * 16;
        ok = ok && minidump_writer_write_inclusive_memory_descriptors_internal((s_main_block_writer *)writer, offset);
        offset = minidump_writer_compute_inclusive_raw_memory((s_main_block_writer *)writer) + offset;
        ok = ok && minidump_writer_write_module_memory_descriptors_internal((s_main_block_writer *)writer, offset, count);
        offset = minidump_writer_compute_module_sections_raw_memory((s_main_block_writer *)writer, count) + offset;
        ok = ok && minidump_writer_write_virtual_memory_descriptors_internal((s_main_block_writer *)writer, offset);
        ok = ok && minidump_writer_write_inclusive_memory_raw_internal((s_main_block_writer *)writer);
        ok = ok && minidump_writer_write_module_memory_raw_internal((s_main_block_writer *)writer, count);
        ok = ok && minidump_writer_write_virtual_memory_raw_internal((s_main_block_writer *)writer, size);
        result = ok;
    }
    return result;
}

// @address 0x2be0d8 minidump_writer_write_memory_fulldump_internal_committed
extern "C" int minidump_writer_write_memory_fulldump_internal_committed(s_main_block_writer *writer)
{
    int result = 0;
    unsigned __int64 total = 0;
    unsigned long size = 0;
    unsigned long count = 0;
    unsigned long item_size = 0;
    if (writer->device->is_valid() && writer->source) {
        writer->source->get_committed_region_count(&size);
        writer->source->get_loaded_module_count(&count);
        total = (unsigned __int64)(unsigned long)writer->section_count + size;
        for (unsigned long i = 0; i < count; i++) {
            writer->source->get_loaded_module_section_count(i, &item_size);
            total = item_size + total;
        }
        int base = writer->device->tell();
        if (writer->entry_count < 8) {
            writer->headers[writer->entry_count].rva = base;
            writer->headers[writer->entry_count].data_size = (total + 1) * 16;
            writer->headers[writer->entry_count].stream_type = 9;
            writer->entry_count++;
        }
        unsigned char ok = minidump_writer_write_unsigned_int64((s_main_block_writer *)writer, total);
        unsigned __int64 offset = (unsigned long)(writer->device->tell() + total * 16 + 8);
        ok = ok && minidump_writer_write_unsigned_int64((s_main_block_writer *)writer, offset);
        ok = ok && writer->write_inclusive_memory_descriptors64_internal();
        minidump_writer_compute_inclusive_raw_memory((s_main_block_writer *)writer);
        ok = ok && minidump_writer_write_module_memory_descriptors64_internal((s_main_block_writer *)writer, count);
        ok = ok && minidump_writer_write_virtual_memory_descriptors64_internal((s_main_block_writer *)writer);
        ok = ok && minidump_writer_write_inclusive_memory_raw_internal((s_main_block_writer *)writer);
        ok = ok && minidump_writer_write_module_memory_raw_internal((s_main_block_writer *)writer, count);
        ok = ok && minidump_writer_write_virtual_memory_raw_internal((s_main_block_writer *)writer, size);
        result = ok;
    }
    return result;
}

// @address 0x2be3a0 minidump_writer_write_memory_exclusive_internal_committed
extern "C" int minidump_writer_write_memory_exclusive_internal_committed(s_main_block_writer *writer)
{
    int result = 0;
    unsigned long size = 0;
    unsigned long count = 0;
    unsigned long item_size = 0;
    if (writer->device->is_valid() && writer->source) {
        writer->source->get_committed_region_count(&size);
        unsigned __int64 extra = ((unsigned __int64 (*)(s_main_block_writer *, unsigned long))minidump_writer_get_valid_committed_region_count)((s_main_block_writer *)writer, size);
        writer->source->get_loaded_module_count(&count);
        unsigned __int64 total = extra;
        for (unsigned long i = 0; i < count; i++) {
            writer->source->get_loaded_module_section_count(i, &item_size);
            total = item_size + total;
        }
        int base = writer->device->tell();
        if (writer->entry_count < 8) {
            writer->headers[writer->entry_count].rva = base;
            writer->headers[writer->entry_count].data_size = total * 16 + 4;
            writer->headers[writer->entry_count].stream_type = 5;
            writer->entry_count++;
        }
        unsigned char ok = ((unsigned char (*)(s_main_block_writer *, unsigned __int64))minidump_writer_write_unsigned_long)((s_main_block_writer *)writer, total);
        unsigned long offset = writer->device->tell() + total * 16;
        ok = ok && minidump_writer_write_module_memory_descriptors_internal((s_main_block_writer *)writer, offset, count);
        unsigned long next = minidump_writer_compute_module_sections_raw_memory((s_main_block_writer *)writer, count) + offset;
        ok = ok && minidump_writer_write_virtual_memory_descriptors_internal((s_main_block_writer *)writer, next);
        ok = ok && minidump_writer_write_module_memory_raw_internal((s_main_block_writer *)writer, count);
        ok = ok && ((unsigned char (*)(s_main_block_writer *, unsigned __int64))minidump_writer_write_virtual_memory_raw_internal)((s_main_block_writer *)writer, extra);
        result = ok;
    }
    return result;
}


// @address 0x200b00 main_loading_progress_update
extern "C" void main_loading_progress_update(void *context, void *user_data, long percent_complete)
{
    if (loading_globals.visible && (unsigned long)loading_globals.stage <= _basic_loading_phase_resource_load)
        loading_basic_progress_update_size((unsigned int)((1.0f - (float)percent_complete * 0.01f) * loading_globals.maximum[loading_globals.stage]));
    main_loop_pregame();
}

struct game_options;


class s_decal_message;
struct s_object_render_thread_message;
extern "C" {


}

static __forceinline void main_render_purge_pending_messages_inline()
{
    ((t_message_queue<s_object_render_thread_message, 2048> *)g_object_message_queue)->clear();
    reset_effect_render_message_queue(false);
    g_decal_message_queue->clear();
}

static __forceinline void main_physical_memory_resize_region_dispose()
{
    physical_memory_stage_pop(_memory_stage_resize_available);
    if (physical_memory_globals.listener)
        physical_memory_globals.listener->dispose_resize_buffer(physical_memory_current_stage_buffer());
    physical_memory_stage_pop(_memory_stage_resize_initialize);
}

static __forceinline void main_game_dispose()
{
    game_globals = NULL;
    for (long system_index = 91; system_index >= 0; system_index--)
        g_game_systems[system_index].dispose_proc();
}

static __forceinline void progress_set_default_callbacks(const progress_callbacks *callbacks)
{
    if (callbacks)
        progress_globals.default_callbacks = *callbacks;
    else
        memset((&progress_globals.default_callbacks), 0, sizeof(progress_callbacks));
}

static __forceinline void main_loading_dispose()
{
    loading_globals.active = false;
    progress_set_default_callbacks(NULL);
}

void main_loop_exit()
{
    main_render_purge_pending_messages_inline();
    g_exit_thread_signal[k_thread_render].set(1);
    rasterizer_main_wake_render_thread();
    wait_for_thread_to_exit(k_thread_render, 0xffffffff);
#if !defined(_XBOX) || defined(__clang__)
    cache_files_windows_stop_copying();
    // The title's voice-update thread is separate from the host mixer.
    // Stop it while the current map and voice managers are still valid.
    g_exit_thread_signal[k_thread_audio].set(1);
    SetEvent(g_synch_globals.sync_event[k_event_sound_render_deferred_start].handle);
    wait_for_thread_to_exit(k_thread_audio, 0xffffffff);
#endif
    main_game_unload_and_prepare_for_next_game(NULL);
#if !defined(_XBOX) || defined(__clang__)
    cache_files_windows_dispose_files();
#endif
    main_physical_memory_resize_region_dispose();
    main_game_dispose();
    main_loading_dispose();
}


static __forceinline void main_loop_loading_initialize()
{
    progress_callbacks callbacks = {};
    callbacks.new_proc = (void (*)(const char *, void *))main_loading_progress_new;
    callbacks.update_proc = (void (*)(const char *, const char *, long, void *))main_loading_progress_update;
    callbacks.done_proc = (void (*)(const char *, void *))main_loading_progress_new;
    main_globals.startup_sequence_performed = false;
    loading_globals.active = false;
    progress_globals.default_callbacks = callbacks;
}
static __forceinline void main_loop_time_initialize()
{
    g_main_time_globals = (s_main_time_globals *)g_main_time_globals_allocator.reserve_memory("main_timing",
        "globals", 64, 0);
    unsigned long now = GetTickCount();
    s_main_time_globals *globals = g_main_time_globals;
    globals->last_milliseconds = now;
    __int64 *timing = &globals->last_vblank_index;
    timing[0] = 0;
    timing[1] = 0;
    timing[2] = 0;
    timing[3] = 0;
}
// @address 0x1b87e8 ?main_loop_enter@@YAXXZ
void main_loop_enter()
{
    main_globals.startup_sequence = true;
    main_loop_loading_initialize();
    main_game_globals.map_advance_pending = false;
    main_loop_time_initialize();
    rasterizer_globals_initialize();
    game_initialize();
    g_main_gamestate_timing_data = (s_game_tick_time_samples *)g_main_gamestate_timing_data_allocator.reserve_memory("timing samples",
        "global", 20, 0);
    g_main_render_timing_data = (s_game_tick_time_samples *)g_main_render_timing_data_allocator.reserve_memory("timing samples",
        "global", 20, 0);
    physical_memory_resize_region_initialize();
    g_main_gamestate_timing_data->initialize();
    g_main_render_timing_data->initialize();
    main_render_purge_pending_messages_inline();
    main_time_mark_publishing_start_time();
    main_render_update_last_milliseconds();
    rasterizer_main_initialize_render_thread_wake();
    // TU2 (12070): draws one frame of the user interface over black before the render threads start.
    unsigned long lock = _internal_halt_render_thread_and_lock_resources("..\\main\\main.cpp", 1192);
    c_rasterizer::begin_frame();
    rasterizer_setup_targets_simple();
    main_render_first_frame();
    main_time_throttle(0);
    c_rasterizer::end_frame();
    unlock_resources_and_resume_render_thread(lock);
    c_rasterizer::rasterizer_device_release_thread();
    start_thread(k_thread_render);
    start_thread(k_thread_audio);
}



struct s_network_globals;
static __forceinline bool main_bink_playback_enabled()
{
    bool result = false;
    if (bink_globals.initialized)
        result = bink_globals.playing != 0;
    return result;
}
// @address 0x1b9920 main_loop_pregame
extern "C" void main_loop_pregame()
{
    unsigned long now = GetTickCount();
    bool main_thread = g_thread_system_initialized.peek() == 0 || get_current_thread_index() == k_thread_main;
    if (main_thread && (int)main_globals.main_loop_pregame_entered == 0) {
        unsigned long last = main_globals.main_loop_pregame_last_time;
        if (last != 0 && now - last >= 32) {
            main_globals.main_loop_pregame_entered = 1;
            main_globals.main_loop_pregame_last_time = now;
            main_thread_process_pending_messages();
            overlapped_update();
            if (network_globals.entered == 0) {
                network_receive();
                network_update();
                network_send();
            }
            if (g_render_thread_enabled.peek() == 0) {
                main_loop_pregame_show_progress_screen();
            }
            sound_idle();
            if (bink_globals.initialized && main_bink_playback_enabled() &&
                bink_globals.bink_runtime.bink_signal_movie_finished != 0) {
                bink_playback_stop();
            }
            main_globals.main_loop_pregame_entered = main_globals.main_loop_pregame_entered - 1;
        }
    }
}

extern "C" {
// @address 0x76b834 g_main_save_map_enabled
char g_main_save_map_enabled = 1;



}
static __forceinline bool main_save_map_should_write_state()
{
    if (tls_game_globals()->options.game_mode != _game_mode_campaign
        || tls_game_globals()->options.game_playback
        || game_is_playback()
        || game_is_predicted()
        || user_interface_squad_get_machine_count() > 1)
    {
        return false;
    }
    if (tls_game_globals()->game_lost && !game_is_cooperative() && (tls_game_globals()->options.campaign_active_primary_skulls & FLAG(_campaign_skull_primary_iron)) != 0)
        return false;
    long players = 0;
    for (long i = 0; i < 16; ++i) {
        if (tls_game_globals()->options.players[i].valid)
            ++players;
    }
    return players >= 1 && players <= saved_game_files_get_max_coop_players();
}
// @address 0x1ba0d0 ?main_save_map_and_exit_private@@YAXXZ
void main_save_map_and_exit_private()
{
    if (!game_is_playback()) {
        saved_film_manager_close();
        if (g_main_save_map_enabled != 0 && main_save_map_should_write_state()) {
#if !defined(_XBOX) || defined(__clang__)
            game_state_save_for_exit();
#else
            game_state_revert(0);
            game_state_call_before_save_procs(0);
            ::saved_game_files_write_saved_game_state((game_state_header const *)game_state_globals.base_address,
                0xf998, (void const *)(game_state_globals.base_address), 0x7e0000);
            game_state_call_after_save_procs(0);
#endif
        }
        game_finish();
    }
    main_globals.save_map_and_exit = 0;
}

enum e_async_priority;
enum e_async_category;
enum e_async_completion;

static __forceinline float game_time_get_speed()
{
    return game_time_globals->speed;
}
// @rdata 0x8202496c
static const float main_loop_rate_scale_epsilon = 0.0001f;
struct s_chud_globals_definition;
struct main_loop_waypoints;
struct main_loop_signin_cache;
struct c_screenshots_uploader;
extern "C" {

static c_screenshots_uploader *g_screenshots_uploader;
// @address 0x8e6938 g_closed_caption_globals
#if defined(_XBOX) && !defined(__clang__)
static s_closed_caption_globals g_closed_caption_globals;
#else
s_closed_caption_globals g_closed_caption_globals;
#endif












}
static __forceinline long main_loop_first_active_user()
{
    long result = -1;
    for (long i = 0; i < 4; ++i)
        if (tls_player_mapping_globals()->output_user_player_mapping[i] != -1)
        {
            result = i;
            break;
        }
    return result;
}


static __forceinline bool shell_application_is_paused()
{
    return g_shell_application_paused;
}
static __forceinline bool main_time_halted()
{
    bool halted = shell_application_is_paused();
    return halted;
}

static __forceinline unsigned long user_interface_milliseconds()
{
    return g_user_interface_globals.m_current_milliseconds.peek();
}
static __forceinline void closed_caption_update()
{
    unsigned long current_time = user_interface_milliseconds();
    for (unsigned long index = 0; index < 5; index++)
    {
        s_caption_entry *caption = &g_closed_caption_globals.entries[index];
        if (caption->flags & FLAG(s_caption_entry::_caption_valid_bit))
        {
            unsigned long elapsed = current_time - caption->entry_time_milliseconds;
            if (elapsed >= 5000)
                memset(caption, 0, sizeof(*caption));
        }
    }
}
// @address 0x1b8eb8 ?main_loop_body@@YAXXZ
void main_loop_body()
{
#if !defined(_XBOX) || defined(__clang__)
    simulation_netstats_input_poll();
#endif
    input_update();
    input_abstraction_update();
    global_preferences_update();
    async_idle();
    if (g_global_preferences_close_state.task != -1)
    {
        if (g_global_preferences_close_state.done.peek())
            g_global_preferences_close_state.task = -1;
    }
    else if (g_global_preferences_close_state.requested)
    {
        s_async_task task;
        memset(&task, 0, sizeof(task));
        g_global_preferences_close_state.task = async_task_add_ex(_async_priority_important_non_blocking, &task,
            _async_category_none, shell_flush_utility_drive_callback,
            &g_global_preferences_close_state.done, true);
        if (g_global_preferences_close_state.task != -1)
            g_global_preferences_close_state.requested = false;
    }
#if !defined(_XBOX) || defined(__clang__)
    simulation_netstats_phase(_net_resources);
#endif
    cache_files_copy_do_work();
    main_loading_idle();
#if !defined(_XBOX) || defined(__clang__)
    simulation_netstats_phase(_net_other);
#endif
    long listener_index = 0;
    // match: 0x1b8eb8: signed address comparison keeps cmpw at the listener loop back edge.
    for (s_optional_cache_user *entry = g_optional_cache_globals.cache_users;
        (intptr_t)entry < (intptr_t)(g_optional_cache_globals.cache_users + NUMBEROF(g_optional_cache_globals.cache_users)); ++entry, ++listener_index)
        if ((1 << (listener_index & 31)) & g_optional_cache_globals.active_cache_users[listener_index >> 5])
            entry->callback->idle(entry->allocated_memory);
#if (!defined(_XBOX) || defined(__clang__)) && (defined(PORT_MACOS) || defined(PORT_ANDROID))
    g_main_can_receive_during_render_wait = true;
#endif
    main_loop_process_global_state_changes();
#if !defined(_XBOX) || defined(__clang__)
    simulation_netstats_phase(_net_resources);
#endif
    cache_file_tag_resource_runtime_manager_idle(g_resource_runtime_manager.m_live_object);
#if !defined(_XBOX) || defined(__clang__)
    simulation_netstats_phase(_net_other);
#endif
#if (!defined(_XBOX) || defined(__clang__)) && (defined(PORT_MACOS) || defined(PORT_ANDROID))
    g_main_can_receive_during_render_wait = false;
#endif
    if (!shell_application_is_paused())
    {
        float seconds_elapsed = 0.0f;
        float world_seconds_elapsed = 0.0f;
        float game_seconds_elapsed = 0.0f;
        long game_ticks_elapsed = 0;
#if !defined(_XBOX) || defined(__clang__)
        port_profile_probe profile = {};
        port_profile_step(&profile, pp_pacing);
#endif
        seconds_elapsed = main_time_update();
#if !defined(_XBOX) || defined(__clang__)
        port_profile_step(&profile, pp_none);
#endif
        overlapped_update();
        c_tag_resources_game_lock lock;
        // match: 0x1b8eb8: March calls main_time_halted() twice here (ternary, then set(6)); one cached call keeps
        // the four late TLS address temps aligned so the minimum/maximum/total/tail adds keep the shipped order
        bool halted = main_time_halted();
        world_seconds_elapsed = halted ? 0.0f : seconds_elapsed;
        g_main_gamestate_timing_data->shell_dt += seconds_elapsed;
        g_main_gamestate_timing_data->world_dt += world_seconds_elapsed;
        g_main_gamestate_timing_data->flags.set(_game_published_main_time_halted, halted);
        user_interface_update(seconds_elapsed);
#if !defined(_XBOX) || defined(__clang__)
        port_ui_mouse_tick();
        port_bot_sim_director_tick();
        port_service_record_tick();
#endif
        closed_caption_update();
        bink_playback_update();
        if (g_screenshots_uploader)
            screenshots_uploader_update(g_screenshots_uploader);
        g_spartan_program_handler.update();
        saved_film_manager_update();
#if !defined(_XBOX) || defined(__clang__)
        simulation_netstats_phase(_net_receive);
        port_profile_step(&profile, pp_network);
#endif
        network_receive();
        network_update();
#if !defined(_XBOX) || defined(__clang__)
        text_chat_update();
        port_profile_step(&profile, pp_none);
#endif
        simulation_update();
        if (simulation_in_progress())
        {
            bool time_advanced = game_time_update(world_seconds_elapsed, &game_seconds_elapsed, &game_ticks_elapsed);
            g_main_gamestate_timing_data->flags.set(_game_published_game_time_unchanged, !time_advanced);
#if !defined(_XBOX) || defined(__clang__)
            // tmp/probe (GAME-CHANGES M2): a frame is published (drawn) only when one of these flags is set, and a
            // frame between two ticks sets none (flag 0 is "ticks ran"), so the frame rate never exceeds the tick rate.
            // Above 30 frames a second every frame in which game time advanced is published (flag 4, unused by the
            // game).
            if (time_advanced && port_d3d_frames_between_ticks())
                g_main_gamestate_timing_data->flags.set(_game_published_game_paused, true);
#endif
            g_main_gamestate_timing_data->game_dt += game_seconds_elapsed;
            g_main_gamestate_timing_data->elapsed_game_ticks += game_ticks_elapsed;
            g_main_gamestate_timing_data->flags.set(_game_published_new_game_tick,
                g_main_gamestate_timing_data->elapsed_game_ticks != 0);
            player_control_update(world_seconds_elapsed, game_seconds_elapsed);
#if !defined(_XBOX) || defined(__clang__)
            simulation_netstats_phase(_net_ticks);
#endif
            game_update(game_ticks_elapsed, &game_seconds_elapsed);
#if !defined(_XBOX) || defined(__clang__)
            simulation_netstats_phase(_net_send);
            port_profile_step(&profile, pp_network);
#endif
            network_send();
#if !defined(_XBOX) || defined(__clang__)
            port_profile_step(&profile, pp_none);
            simulation_netstats_phase(_net_other);
#endif
            game_frame(game_seconds_elapsed);
            director_update(world_seconds_elapsed);
            observer_update(world_seconds_elapsed);
            game_engine_interface_update(world_seconds_elapsed);
            if (chud_globals)
            {
                c_chud_manager::x_persistent_global_data->update();
                long user = main_loop_first_active_user();
                while (user != -1)
                {
                    c_chud_manager::x_persistent_user_data[user].update(user, world_seconds_elapsed);
                    user = players_next_active_user(user);
                }
            }
            rumble_update(world_seconds_elapsed);
            achievements_update(world_seconds_elapsed);
            for (long i = 0; i < 4; ++i)
                first_person_weapons_update_camera_estimate(i);
#if !defined(_XBOX) || defined(__clang__)
            port_profile_step(&profile, pp_audio);
#endif
            if (main_time_halted()) sound_idle(); else sound_render();
        }
        else
        {
            if (g_simulation_globals.initialized && game_in_progress() && g_simulation_globals.watcher->need_to_generate_updates())
            {
                struct simulation_update update;
                update.flags = 0;
                s_simulation_update_metadata metadata;
                simulation_build_update(0, &update, &metadata);
                saved_film_manager_write_simulation_update(&update);
                damage_globals->damage_acceleration_queue_active = true;
                simulation_apply_before_game(&update);
                damage_acceleration_queue_end();
                c_simulation_world::distribute_update(&update, &metadata);
                simulation_destroy_update(&update);
            }
#if !defined(_XBOX) || defined(__clang__)
            port_profile_step(&profile, pp_network);
#endif
            network_send();
#if !defined(_XBOX) || defined(__clang__)
            port_profile_step(&profile, pp_audio);
#endif
            rumble_clear_all_now();
            g_main_gamestate_timing_data->flags.set(_game_published_pregame, true);
            if (main_time_halted()) sound_idle(); else sound_render();
        }
#if !defined(_XBOX) || defined(__clang__)
        {
            extern void port_sim_scenario_tick(long game_ticks_elapsed, float world_seconds_elapsed);
            port_profile_step(&profile, pp_bots);
            port_sim_scenario_tick(game_ticks_elapsed, world_seconds_elapsed);
            campaign_bots_tick();
            port_profile_step(&profile, pp_none);
        }
#endif
    }
    else
        g_main_gamestate_timing_data->flags.set(_game_published_shell_paused, true);
    if (game_time_get_paused())
        g_main_gamestate_timing_data->flags.set(_game_published_game_time_paused, true);
    if (game_time_initialized() && fabs(game_time_get_speed() - 1.0f) >= main_loop_rate_scale_epsilon)
        g_main_gamestate_timing_data->flags.set(_game_published_game_speed_slowed, true);
    if (game_in_progress_inline() && game_is_playback() && !game_is_authoritative_playback())
        g_main_gamestate_timing_data->flags.set(_game_published_network_playback_client, true);
    s_game_tick_time_samples *timing = g_main_gamestate_timing_data;
    float elapsed = timing->world_dt;
    if (!(elapsed < 0.06666667f))
        timing->flags.set(_game_published_maintain_minimal_framerate, true);
#if !defined(_XBOX) || defined(__clang__)
    // Above 30 frames a second a film's frames are published like any other game's (flags 2 and 4), paused or not.
    else if (!port_d3d_frames_between_ticks() && game_in_progress() && game_is_playback() && elapsed > 0.0f &&
        elapsed < 0.025f && !timing->flags.test(_game_published_framerate_infinite) &&
#else
    else if (game_in_progress() && game_is_playback() && elapsed > 0.0f && elapsed < 0.025f && !timing->flags.test(8) &&
#endif
        !timing->flags.test(_game_published_ui_request) && !timing->flags.test(_game_published_new_game_tick))
        timing->flags.clear();
    timing->flags.set(_game_published_framerate_infinite, !main_time_is_throttled());
    main_render_predict_tag_resources();
    exceptions_update();
}

extern "C" {
// match: 0x90278: winbase.h adoption is blocked by this unit's types/API arguments; keep the intrinsic prototype and pragma.

}

struct s_rasterizer_globals;

static __forceinline bool main_loop_render_thread_requested()
{
    return g_single_thread_request_flags.peek() != 0;
}
static __forceinline void *main_loop_event_handle()
{
    return g_synch_globals.sync_event[k_event_main_time_update_vblank].handle;
}
static __forceinline __int64 main_loop_rasterizer_frame()
{
    return rasterizer_globals.vblank_index.peek();
}
// @address 0x1b9770 ?main_loop@@YAXXZ
void main_loop()
{
    unsigned long lock_token;

    main_loop_enter();
    restricted_region_unlock_primary(k_global_render_data_region);
    restricted_region_unlock_primary(k_game_state_render_region);
    rasterizer_main_wake_render_thread();
#if !defined(_XBOX) || defined(__clang__)
    port_game_loop_ready();
#endif
    __int64 last_frame = main_loop_rasterizer_frame();
    if (main_globals.exit_game == 0) {
    do {
        __int64 frame = main_loop_rasterizer_frame();
#if !defined(_XBOX) || defined(__clang__)
        // Wait before polling input. On a slow render keep servicing the game
        // and network, but defer the mirror copy until it can be consumed.
        // Latch the wall-clock decision once per iteration so main_loop,
        // main_time_update, and input_abstraction never split across a switch.
        const bool wall_clock = port_d3d_latch_wall_clock();
        const bool pace_publication = wall_clock && main_render_thread_enabled() && !disable_main_loop_throttle;
        simulation_netstats_phase(_net_render_wait);
        port_profile_probe render_wait = {};
        port_profile_step(&render_wait, pp_wait_render);
        if (pace_publication)
            rasterizer_main_wait_for_render_completion(16);
        // The wait below returns at once when a late frame left its event set. main_time_update then waited with this
        // frame's input already read, and so did every frame after it.
        const bool waited = !wall_clock && !disable_main_loop_throttle && main_render_thread_enabled() &&
            main_time_wait_for_frame();
        if (!waited && !disable_main_loop_throttle && frame == last_frame && !wall_clock) {
#else
        if (!disable_main_loop_throttle && frame == last_frame) {
#endif
            void *event = main_loop_event_handle();
            if (event != 0) {
                WaitForSingleObjectEx(event, 0xFFFFFFFF, 0);
            }
        }
#if !defined(_XBOX) || defined(__clang__)
        port_profile_step(&render_wait, pp_none);
        simulation_netstats_phase(_net_other);
#endif
        last_frame = main_loop_rasterizer_frame();
        main_globals.main_loop_pregame_last_time = GetTickCount();
        bool single_threaded = false;
        g_single_thread_request_flags.bitwise_and(~1);
        if (g_render_thread_enabled.peek() != 1 && g_render_thread_enabled.peek() != 2) {
            single_threaded = true;
            main_thread_process_pending_messages();
            main_loop_body_single_threaded();
        } else {
            main_thread_process_pending_messages();
#if !defined(_XBOX) || defined(__clang__)
            if (!pace_publication)
            {
                simulation_netstats_phase(_net_publish);
                publish_waiting_gamestate();
                simulation_netstats_phase(_net_other);
            }
#else
                publish_waiting_gamestate();
#endif
            main_loop_body();
#if !defined(_XBOX) || defined(__clang__)
            if (!pace_publication || !rasterizer_main_render_busy())
            {
                simulation_netstats_phase(_net_publish);
                publish_waiting_gamestate();
                simulation_netstats_phase(_net_other);
            }
#else
                publish_waiting_gamestate();
#endif
        }
        bool render_thread_requested = main_loop_render_thread_requested();
        if (render_thread_requested != single_threaded) {
            if (!single_threaded) {
                lock_token = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main.cpp", 0x506));
            } else {
                unlock_resources_and_resume_render_thread(lock_token);
            }
        }
#if !defined(_XBOX) || defined(__clang__)
        // Unload only at a stable frame boundary accepted by the map manager.
        long status = main_game_globals.game_loaded_status;
        if ((status == _game_loaded_status_none || status == _game_loaded_status_map_loaded || status == _game_loaded_status_map_reloading || status == _game_loaded_status_pregame) && port_begin_game_exit())
            main_globals.exit_game = 1;
#endif
    } while (main_globals.exit_game == 0);
    }
    if (g_render_thread_enabled.set_if_equal(0, 1) == 1)
        rasterizer_main_wake_render_thread();
    restricted_region_lock_primary(k_game_state_render_region);
    restricted_region_lock_primary(k_global_render_data_region);
    main_loop_exit();
}


// @address 0x76b8d0 g_resource_runtime_manager
// @address 0x8e66f0 g_rasterizer_device
// @address 0x5be268 D3DDevice_Suspend
// @address 0x481e80 ?main_halt_and_display_errors@@YAXXZ
void main_halt_and_display_errors()
{
    bool render_thread = g_thread_system_initialized.peek() == 0 || get_current_thread_index() == k_thread_render;
    if (render_thread)
    {
        if (main_rasterizer_thread_owns_device())
            c_rasterizer::rasterizer_device_release_thread();
        g_main_halt_requested = 1;
        for (;;)
            Sleep((unsigned long)-1);
    }
    shell_mount_utility_drive(1);
    if (g_rasterizer_device)
    {
        ((int)::_internal_halt_render_thread_and_lock_resources("..\\rasterizer\\xenon\\rasterizer_xenon_main.cpp", 951));
        if (!g_rasterizer_frame_has_ended)
            main_loop_status_message(L"");
        D3DDevice_Suspend(g_rasterizer_device);
    }
    e_controller_index controller = controller_get_first_signed_in_controller();
    if (controller == k_no_controller)
        controller = _controller0;
    XShowDirtyDiscErrorUI(controller);
}

// @address 0x1ca660 ?set_fail_boat@c_io_result@@UAAXXZ
void c_io_result::set_fail_boat()
{
    if (g_main_halt_on_state_change)
    {
        main_halt_and_display_errors();
        return;
    }
    m_page_failed = true;
}

// @address 0x1ca680 ?set_disk_failure@c_io_result@@UAAXXZ
void c_io_result::set_disk_failure()
{
    if (g_main_halt_on_state_change)
    {
        main_halt_and_display_errors();
        return;
    }
    m_read_failed = true;
}

// @address 0x1ca6a0 ?set_checksum_failure@c_io_result@@UAAXXZ
void c_io_result::set_checksum_failure()
{
    if (g_main_halt_on_state_change)
    {
        main_halt_and_display_errors();
        return;
    }
    m_hash_failed = true;
}

// @address 0x1b9a48 main_loop_pregame_show_progress_screen
extern "C" void main_loop_pregame_show_progress_screen()
{
    char text[12288];
    unsigned short wide_text[12292];
    long mode;

    wide_text[0] = 0;
    bool bink = bink_globals.initialized &&
                bink_globals.playing;
    if (bink) {
        mode = _main_pregame_frame_normal;
    } else {
        if (!loading_globals.visible)
            return;
        mode = _main_pregame_frame_loading_screen;
    }
    unsigned long lock = _internal_halt_render_thread_and_lock_resources("..\\main\\main.cpp", 1387);
    c_rasterizer::begin_frame();
    rasterizer_setup_targets_simple();
    if (mode == _main_pregame_frame_loading_screen) {
        if (!g_main_render_loading_globals.initialized)
            render_initialize_loading_screen();
        if (main_rasterizer_thread_owns_device() && g_main_render_loading_globals.owner_thread == get_current_thread_index())
            rasterizer_loading_screen_set_completion_remainder((1.0f - loading_globals.progress) * 100.0f);
        main_render_draw_loading_screen();
    } else if (mode == _main_pregame_frame_cache_loading) {
        main_render_status_message((const wchar_t *)wide_text);
    } else {
        unsigned short *source = wide_text;
        char *destination = text;
        long remaining = 12288;
        unsigned short c;
        do {
            c = *source;
            if (remaining == 1)
                *destination = 0;
            else if (c <= 127)
                *destination = (char)c;
            else
                *destination = '?';
            source++;
            destination++;
            remaining--;
        } while (c != 0 && remaining > 0);
        main_render_pregame((e_main_pregame_frame)mode, text);
    }
    if (mode != _main_pregame_frame_loading_debug)
        main_time_throttle(0);
    c_rasterizer::end_frame();
    unlock_resources_and_resume_render_thread(lock);
}

// --- 0x1a8a08 support types (TU-private) ---
extern "C" {











}

// @address 0x1b89e8 ?main_loop_process_global_state_changes@@YAXXZ
void main_loop_process_global_state_changes()
{
    s_saved_film_manager_user_director_state film_views[4];

    bool finished_seek;

    if (main_globals.run_xdemos != 0)
        main_globals.run_xdemos = 0;
    main_game_launch_default();
    main_game_change_update();
    if ((unsigned char)main_events_pending() == 0)
        return;

    unsigned long lock = (int)::_internal_halt_render_thread_and_lock_resources((char const *)"..\\main\\main.cpp", 758);

    if (main_globals.skip_cinematic != 0)
    {
        main_globals.revert_map = 1;
        main_globals.reverted_by_scripting = 1;
        main_globals.keep_playing_cinematic_outros_on_revert = 0;
        main_globals.skip_cinematic = 0;
    }
#if !defined(_XBOX) || defined(__clang__)
    if (main_globals.revert_map != 0 && simulation_campaign_state_is_client())
    {
        // The host's reaches this machine: see simulation_campaign_state.h.
        main_globals.reverted_by_scripting = 0;
        main_globals.keep_playing_cinematic_outros_on_revert = 0;
        main_globals.revert_map = 0;
    }
#endif
    if (main_globals.revert_map != 0)
    {
        unsigned long flags = 0;
        SET_BIT(flags, _game_state_revert_by_scripting_bit, main_globals.reverted_by_scripting);
        SET_BIT(flags, _game_state_revert_keep_playing_cinematic_outros_bit, main_globals.keep_playing_cinematic_outros_on_revert);
        campaign_metagame_notify_reverting();
#if !defined(_XBOX) || defined(__clang__)
        simulation_campaign_state_host_reload_begin();
#endif
        game_state_revert(flags);
#if !defined(_XBOX) || defined(__clang__)
        simulation_campaign_state_host_reload_end();
#endif
        campaign_metagame_notify_reverting_finished();
        c_datamine event(0, "checkpoint load", 1, "main");
        main_globals.reverted_by_scripting = 0;
        main_globals.keep_playing_cinematic_outros_on_revert = 0;
        main_globals.revert_map = 0;
    }
    if (main_globals.reset_map != 0)
        main_reset_map_private();
    if (main_globals.modify_active_cinematic_tag != 0)
        main_globals.modify_active_cinematic_tag = 0;
    if ((unsigned char)saved_film_manager_has_pending_global_state_change() != 0)
    {
        saved_film_manager_get_director_state(&film_views);
        if (saved_film_manager_globals.pending_gamestate_load)
        {
            saved_film_manager_load_pending_gamestate();
            saved_film_manager_globals.pending_gamestate_load = false;
        }
        finished_seek = false;
        if (saved_film_manager_revert_desired())
            saved_film_manager_perform_revert(&finished_seek);
        if (!finished_seek)
            saved_film_manager_set_director_state(&film_views);
    }
    if (main_globals.gamestate_decompression_pending != 0)
    {
        game_state_compressor_game_state_decompress_buffer(&game_state_globals.game_state_compressor, 1, 1, 0);
        main_globals.gamestate_decompression_pending = 0;
    }
    if (game_state_globals.game_state_compressor.m_lock_pending != 0)
        game_state_compressor_lock(&game_state_globals.game_state_compressor);
    if (main_globals.reset_zone_resources != 0)
        main_globals.reset_zone_resources = 0;
    if (main_globals.prepare_to_switch_zone_set != 0)
    {
        if (scenario_activate_initial_zone_set(main_globals.prepare_to_switch_to_zone_set_index) == 0)
            main_game_load_panic();
        main_globals.prepare_to_switch_zone_set = 0;
        main_globals.prepare_to_switch_to_zone_set_index = -1;
    }
    if (main_globals.switch_zone_set != 0)
        main_switch_zone_set_private();
    if (main_globals.modify_zone_activation != 0)
        main_modify_zone_activation_private();
    if (main_globals.save_map != 0)
    {
        chud_messaging_special_autosave(false);
        if (game_in_progress_inline())
        {
            game_state_set_checkpoint_autosave_armed(main_globals.save_map_and_exit == 0);
            game_state_save();
            c_datamine event(0, "checkpoint save", 1, "main");
        }
        main_globals.save_map = 0;
    }
    if (main_globals.save_map_and_exit != 0)
        main_save_map_and_exit_private();
    if (main_globals.save_core != 0)
    {
        if (game_in_progress_inline())
        {
            game_state_save_core((const char *)&main_globals.core_file_name[0]);
            main_globals.save_core = 0;
        }
    }
    if (main_globals.load_core != 0)
    {
        if (game_in_progress_inline())
            main_globals.load_core = 0;
    }
    if (main_globals.ui_saving_files)
    {
        main_globals.ui_saving_files = false;
        if (game_in_progress_inline())
            chud_messaging_special_saving(false);
    }
    if (main_globals.reload_active_zone_set != 0)
        main_globals.reload_active_zone_set = 0;
    bool busy = false;
    if (g_resource_runtime_manager.m_live_object != 0 && g_resource_runtime_manager.m_live_object->m_dirty_prefetch_map_state != 0)
        busy = true;
    c_cache_file_tag_resource_runtime_manager *manager = g_resource_runtime_manager.m_live_object;
    if (busy && manager != 0 && manager->m_dirty_prefetch_map_state)
    {
        manager->commit_zone_state();
        tag_resource_cache_new_gobble_up_memory(manager->get_resource_cache());
        manager->m_dirty_prefetch_map_state = false;
        manager->get_resource_cache()->m_cache_page_table.m_prefetching_can_run = true;
        cache_file_tag_resource_runtime_manager_process_prefetching_requests(manager);
    }
    unlock_resources_and_resume_render_thread(lock);
}

#if defined(_XBOX) && !defined(__clang__)
STATIC_ASSERT(offsetof(c_minidump_file_output_secure, buffered_writer) == 0x120, main_online_buffered_writer_offset);
STATIC_ASSERT(offsetof(c_minidump_file_output_secure, encrypted_writer) == 0x1130, main_online_encrypted_writer_offset);
#endif

// @address 0x42f10 ??_7c_minidump_file_output_secure@@6B@
static __forceinline bool main_write_minidump_modules(s_main_block_writer *writer)
{
    bool result = false;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        result = minidump_writer_write_module_list_loaded((s_minidump_writer *)writer);
        result = result && minidump_writer_write_module_list_names((s_minidump_writer *)writer);
    }
    return result;
}



#define const_seg data_seg
// @rdata 0x8202256c..0x82022bfc
static float main_minidump_progress_pad0[3] = { 0.8f, 0.6f, 0.3f };
static float main_minidump_progress_start = 0.0f;
static float main_minidump_progress_pad1[416] = { 1.0f };
// @rdata-end
// @rdata 0x82022bfc..0x82022c0c
static float main_minidump_progress_pad2 = 16.0f;
static float main_minidump_progress_end = 100.0f;
static float main_minidump_progress_pad3[2] = { 2.0f, 6.0f };
// @rdata-end
#undef const_seg

static __forceinline void main_report_minidump_progress(s_main_block_writer *writer, const float &percent)
{
    if (writer->progress)
        writer->progress(percent);
}

// @address 0x2bcac8 minidump_writer_write_internal
extern "C" bool minidump_writer_write_internal(s_main_block_writer *writer)
{
    bool result = false;
    if (writer->device->is_valid() && writer->source != NULL)
    {
        __try
        {
            writer->source->suspend_non_calling_threads();
            if (writer->source->minidump_begin(writer->context.exception_pointers))
            {
                main_report_minidump_progress(writer, main_minidump_progress_start);
                bool success = true;
                success = success && minidump_writer_write_header(writer);
                success = success && minidump_writer_write_stream_directories(writer);
                success = success && minidump_writer_write_system_information_stream((s_minidump_writer *)writer);
                success = success && minidump_writer_write_thread_list_stream((s_minidump_writer *)writer);
                success = success && main_write_minidump_modules(writer);
                success = success && minidump_writer_write_exception_stream((s_minidump_writer *)writer);
                success = success && minidump_writer_write_misc_info_stream((s_minidump_writer *)writer);
                success = success && (unsigned char)minidump_writer_write_memory_stream((s_minidump_writer *)writer);
                success = success && writer->device->seek(32);
                success = success && minidump_writer_write_stream_directories(writer);
                writer->source->minidump_end();
                result = success;
                main_report_minidump_progress(writer, main_minidump_progress_end);
            }
        }
        __finally
        {
            writer->source->resume_non_calling_threads();
        }
    }
    return result;
}

// @address 0x2bc990 minidump_writer_write
// match: 0x2bc990: pointer __restrict qualifier prevents alias reload
extern "C" bool minidump_writer_write(s_main_block_writer *writer, const char *path, s_main_writer_context *__restrict context)
{
    bool result = false;
    if (path && writer->source && context->exception_pointers) {
#if defined(_XBOX) && !defined(__clang__)
        c_minidump_file_output_secure upload;
        upload.m_open = false;
        upload.m_count = 0;
        upload.m_value = 0;
        upload.buffered_writer.m_write_buffer = NULL;
        upload.buffered_writer.m_write_buffer_size = 0;
        upload.buffered_writer.m_write_buffer_count = 0;
        memset(&upload.encrypted_writer, 0, offsetof(c_minidump_secure_writer_helper, writer));
        upload.encrypted_writer.writer = NULL;
#else
        c_minidump_file_output_secure upload{};
#endif
        writer->device = &upload;
        writer->device->open(path);
        if (writer->device->is_valid()) {
            writer->context = *context;
            bool opened = minidump_writer_write_internal(writer);
            bool finished = writer->device->close();
            result = opened && finished;
        }
        writer->device = NULL;
        upload.encrypted_writer.clear();
    }
    return result;
}

// Crash-dump data shared with the exception handler.



// @address 0x1d60 ??_7c_retail_minidump_info_provider@@6B@
// @address 0x3e9d8 ??_7c_minidump_provider_interface@@6B@
// @address 0x22a2c0 ??_Gc_retail_minidump_info_provider@@UAAPAXI@Z
// @address 0x22a2c0 ??_Ec_retail_minidump_info_provider@@UAAPAXI@Z
// @address 0x22a2c0 ??_Gc_minidump_provider_interface@@UAAPAXI@Z
// @address 0x22a2c0 ??_Ec_minidump_provider_interface@@UAAPAXI@Z
// @address 0x22a318 main_write_crash_minidump
extern "C" long main_write_crash_minidump(unsigned long flags, const char *path, long exception_code, s_exception_information *data)
{
    u_main_callback_storage storage;
    EXCEPTION_RECORD exception_record;
    s_main_block_writer writer;

    writer.device = NULL;
    writer.source = NULL;
    writer.context.exception_pointers = NULL;
    writer.context.thread_id = 0;
    writer.context_rva = 0;
    writer.entry_count = 0;
    for (long i = 0; i < 8; i++)
    {
        writer.headers[i].data_size = 0;
        writer.headers[i].rva = 0;
        writer.headers[i].stream_type = 0;
    }
    writer.section_count = 0;
    for (long i = 0; i < 64; i++)
    {
        writer.sections[i].offset = 0;
        writer.sections[i].size = 0;
    }

    s_main_writer_context context = {NULL};
    EXCEPTION_POINTERS exception_pointers = {NULL};
    memset(&exception_record.ExceptionFlags, 0, sizeof(exception_record) - sizeof(exception_record.ExceptionCode));

    storage.callbacks[0] = xenon_minidump_get_game_state_region;
    storage.callbacks[1] = network_shared_memory_get_bounds;
    storage.callbacks[2] = xenon_minidump_get_geometry_data;
    storage.callbacks[3] = cache_file_try_and_get_memory_region;

    if (g_minidump_always_force_regular_minidumps_with_ui)
        flags = 5;

    bool test = ((flags >> 1) & 1) != 0;
    if (test && cache_files_enable_memory_protection)
        cache_files_enable_memory_protection = false;

    bool report_progress = ((flags >> 2) & 1) != 0;
    void (*progress)(float) = report_progress ? upload_debug_report_progress : NULL;

    context.exception_pointers = &exception_pointers;
    exception_record.ExceptionAddress = data->exception_address;
    exception_pointers.ContextRecord = &data->context;
    exception_record.ExceptionCode = data->exception_code;
    exception_pointers.ExceptionRecord = &exception_record;
    exception_record.ExceptionFlags = data->exception_flags;
    exception_record.NumberParameters = data->parameter_count;
    if (data->parameter_count != 0)
    {
        unsigned int size = data->parameter_count * 4;
        if (size <= sizeof(exception_record.ExceptionInformation))
            memcpy(exception_record.ExceptionInformation, data->parameters, size);
    }

    writer.byte_swap = 0;
    writer.progress = progress;
    context.thread_id = data->thread_id;
    writer.mode = test == 0;

    if (!test)
    {
        for (long i = 0; i < 4; i++)
        {
            s_cache_file_section_file_bounds section = {0};
            t_main_region_callback callback = storage.callbacks[i];
            if (!callback(&section))
                continue;
            if ((unsigned long)section.offset != 0 && (unsigned long)section.size != 0 && writer.section_count < 64)
            {
                writer.sections[writer.section_count] = section;
                writer.section_count++;
            }
        }
    }

    if (!QueryPerformanceCounter((_LARGE_INTEGER *)&storage.counter))
        GetTickCount();

    unsigned long lock = _internal_halt_render_thread_and_lock_resources("..\\cseries\\xenon_minidump.cpp", 175);
    {
        c_retail_minidump_info_provider provider;
        writer.source = &provider;
        minidump_writer_write(&writer, path, &context);
        writer.source = NULL;
    }
    if (!QueryPerformanceCounter((_LARGE_INTEGER *)&storage.counter))
        GetTickCount();
    unlock_resources_and_resume_render_thread(lock);
    return -1;
}

extern "C" {
// @address 0x74f782 enable_tag_resource_prediction
bool enable_tag_resource_prediction = true;

}

// @address 0xd30 ??_7c_main_render_demand_callback@@6B@

// @address 0x43eec8
unsigned long c_main_render_demand_callback::get_maximum_priority_count()
{
    return 10;
}

// @address 0x415240
unsigned long c_main_render_demand_callback::get_cutoff_priority_count()
{
    return 4;
}


static __forceinline long main_demand_get_storage(c_cache_file_tag_resource_runtime_manager *&manager)
{
    if (enable_tag_resource_prediction)
    {
        manager = g_resource_runtime_manager.m_live_object;
        if (manager->get_resource_cache()->m_cache_controller.m_optional_caching_enabled)
            return true;
    }
    else
        manager = g_resource_runtime_manager.m_live_object;
    return false;
}

// @address 0x14f8c8 main_render_predict_tag_resources
extern "C" void main_render_predict_tag_resources()
{
    c_cache_file_tag_resource_runtime_manager *manager;
    const unsigned long &enabled = ((unsigned long)main_demand_get_storage(manager));
    long scenario_index = global_scenario_index;
    if ((unsigned char)enabled && scenario_index != -1)
    {
        c_main_render_demand_callback context(scenario_index, global_scenario_game_globals_index, global_zone_set_index, g_main_resource_demands_invalidated);
        c_fixed_or_dynamic_resource_predictor tables = { &manager->m_precomputed_resource_predictor, 0 };
        manager->get_resource_cache()->demand_optional_resources_internal(
            tables.m_fixed_predictor ? &tables : 0,
            &context);
        g_main_resource_demands_invalidated = false;
    }
}







extern "C" {

// @address 0x757703 g_catch_exceptions

// @address 0x8c3fcc g_suppress_upload_debug

// @address 0x11bcc1c g_main_last_ethernet_link_status










// match: 0x9a9f8: SDK header adoption is blocked by this unit's current types/API arguments: '<unnamed-tag>' : 'enum' type redefinition.

// match: 0x59ff78: SDK header adoption is blocked by this unit's current types/API arguments: '<unnamed-tag>' : 'enum' type redefinition.

}

static __forceinline unsigned int main_crash_csstrnlen(const char *string, unsigned int size)
{
    unsigned int length = 0;
    while (length < size)
    {
        if (*string++ == 0)
            break;
        ++length;
    }
    return length;
}

static __forceinline char *main_crash_csstrnzcat(char *destination, const char *source, unsigned int size)
{
    unsigned int length = main_crash_csstrnlen(destination, size);
    char *result = strncpy(destination + length, source, size - length);
    destination[size - 1] = 0;
    return result;
}

static __forceinline unsigned long system_seconds()
{
    return (unsigned long)_time64(NULL);
}

static void main_crash_set_test_options()
{
    g_catch_exceptions = true;
    g_set_never_a_debugger_present = true;
    g_force_upload_even_if_untracked = true;
    g_suppress_keyboard_for_minidump = true;
    g_suppress_upload_debug = false;
    main_status("test-type", "%s", "default");
}

static __forceinline void network_webstats_force_reset()
{
    if (g_webstats_globals_initialized && g_webstats_globals.upload_ready != _webstats_state_none)
        upload_failed(true);
}

static __forceinline void network_webstats_update_inline()
{
    if (g_webstats_globals_initialized && !update_lsp() && g_webstats_globals.upload_ready != _webstats_state_none)
        upload_failed(false);
}

static __forceinline void transport_global_update_inline()
{
    if (transport_globals.initialized)
    {
        bool available = transport_globals.initialized;
        unsigned long link_status = XNetGetEthernetLinkStatus();
        if (g_main_last_ethernet_link_status != link_status)
            g_main_last_ethernet_link_status = link_status;
        if (!(link_status & 1))
            available = false;
        if (transport_globals.network_available != available)
        {
            transport_globals.network_available = available;
            if (available)
                transport_startup();
            else
                transport_shutdown();
        }
        transport_secure_address_resolve();
    }
}

static __forceinline bool main_crash_upload_start()
{
    g_main_crash_upload_progress.complete.set(0);
    g_main_crash_upload_progress.active.set(0);
    g_main_crash_upload_progress.failed.set(0);
    if (!g_suppress_upload_debug)
        upload_debug_start();
    return g_main_crash_upload_progress.active.peek() != 0;
}

static __forceinline bool main_crash_upload_complete(bool *out_success)
{
    if (out_success)
        *out_success = g_main_crash_upload_progress.complete.peek() ? g_main_crash_upload_progress.failed.peek() != 0 : false;
    return !g_main_crash_upload_progress.active.peek() && g_main_crash_upload_progress.complete.peek() == 1;
}


// main_halt_and_catch_fire: the spin is an inline-asm nop (unique in the image); with /Oz c2 keeps
// global optimisation for this asm function but skips the post-RA li dedup (FUN_108744d0)
// @address 0x1ba478 main_halt_and_catch_fire
extern "C" void main_halt_and_catch_fire(void)
{
    main_loop_pregame_disable(true);
    if (!x_recursion_lock)
    {
        bool upload_started;
        bool upload_complete;
        bool upload_success;
        bool keyboard_active;
        wchar_t keyboard_result[256];
        char text[0x6000];
        _XOVERLAPPED overlapped;
        c_static_string<256> user_description;

        main_loop_pregame_disable(true);
        release_locks_safe_for_crash_release();
        crash_report_folder_create_if_not_present();
        GetTickCount();
        upload_complete = false;
        upload_success = false;
        bool enabled = g_network_configuration.display_crash_handling_ui || g_minidump_always_force_regular_minidumps_with_ui;
        x_recursion_lock = true;
        main_status("system_milliseconds", "time %d", GetTickCount());
        main_status_dump(NULL);
        font_initialize_emergency();
        transport_initialize();
        input_clear_all_rumblers();
        progress_set_default_callbacks(NULL);
        saved_film_manager_close();
        g_online_lsp_manager.go_into_crash_mode();
        network_webstats_force_reset();
        g_online_file_manager.set_upstream_quota(-1);
        if (g_main_halt_test_options)
            main_crash_set_test_options();

        user_description.clear();
        upload_started = main_crash_upload_start();
        keyboard_active = false;
        if (g_fake_minidump_creation)
        {
            keyboard_active = true;
        }
        else if (enabled && !g_suppress_upload_debug && !g_suppress_keyboard_for_minidump)
        {
            memset(&overlapped, 0, sizeof(overlapped));
            keyboard_active = online_guide_show_virtual_keyboard_ui(_controller0, FLAG(_virtual_keyboard_latin_full_bit), L"", L"Help us out!",
                                  L"Please enter a description of what you were doing right before this event occurred.  "
                                  L"You can plug a USB keyboard into your Xbox 360 to help enter text, or you can use your controller.",
                                  keyboard_result, sizeof(keyboard_result) / sizeof(keyboard_result[0]),
                                  &overlapped) == 997;
        }

        for (;;)
        {
            unsigned long lock = _internal_halt_render_thread_and_lock_resources("..\\main\\main.cpp", 2828);
            GetTickCount();
            if (enabled)
            {
                c_rasterizer::begin_frame();
                main_setup_targets_simple();
            }

            text[0] = 0;
            char upload_output[1024];
            if (upload_started && upload_debug_get_output(upload_output, sizeof(upload_output)))
                main_crash_csstrnzcat(text, upload_output, sizeof(text));

            if (keyboard_active)
            {
                if (g_fake_minidump_creation)
                {
                    c_static_string<256> crash_fast("crash fast");
                    keyboard_active = false;
                    crash_user_input_upload_now(crash_fast.get_string(), crash_fast.length() + 1);
                }
                else if (overlapped.InternalLow != 997)
                {
                    keyboard_active = false;
                    if (XGetOverlappedResult(&overlapped, NULL, false) == 0)
                    {
                        long length = 0;
                        char ascii_result[256];
                        wchar_string_to_ascii_string(keyboard_result, ascii_result, sizeof(ascii_result), &length);
                        if (length > 1)
                            crash_user_input_upload_now(ascii_result, length);
                    }
                }
            }

            e_main_pregame_frame pregame_frame = _main_pregame_frame_crash_uploading;
            if (upload_complete && upload_success)
                pregame_frame = _main_pregame_frame_crash_done;
            else if (!upload_complete)
            {
                if (system_seconds() & 1)
                    csnzappendf(text, sizeof(text), "\r\n\r\nOops, something bad happened!  Visit http://www.bungie.net for more information.");
                else
                    csnzappendf(text, sizeof(text),
                        "\r\n\r\nOops, something bad happened!  Visit http://www.bungie.net for more information.  (Please don't reboot)");
            }

            if (enabled)
            {
                main_render_pregame(pregame_frame, text);
                c_rasterizer::end_frame();
            }
            overlapped_update();
            input_update();
            g_online_lsp_manager.update();
            network_webstats_update_inline();
            transport_global_update_inline();
            if (upload_started && !upload_complete)
                upload_complete = main_crash_upload_complete(&upload_success);
            Sleep(0);
            unlock_resources_and_resume_render_thread(lock);
        }
        crash_user_input_upload_now(user_description.get_string(), user_description.length() + 1);
    }

    if (!g_main_halt_exit_spin_disabled)
    {
        for (;;)
#if defined(__clang__) && defined(_M_ARM64)
            __asm__ volatile("nop");
#else
            __asm nop;
#endif
    }
    abort();
    main_loop_pregame_disable(false);
}






extern "C" {















}

static const char *main_exception_registered_thread_name(long thread_index)
{
    return k_thread_default_definitions[thread_index].name;
}

static const char *main_exception_thread_name(unsigned long thread_id)
{
    const char *name = "unknown thread";
    for (unsigned long thread_index = 0; thread_index < 9; thread_index++)
    {
        if (g_thread_globals.thread_id[thread_index] == thread_id)
        {
            name = main_exception_registered_thread_name(thread_index);
            break;
        }
    }
    return name;
}

static __forceinline void main_exception_build_screenshot_path(c_crash_report_output_path *path)
{
    ((c_static_string<260> *)&path->m_path)->print("%s%s%s", path->m_root.m_string, path->m_crash_folder_name.m_string, "crash_screenshot.dds");
}

static __forceinline void main_exception_screenshot(bool release_sections)
{
    c_crash_report_output_path crash_report_path;
    if (release_sections)
        release_locks_safe_for_crash_release();
    main_exception_build_screenshot_path(&crash_report_path);
    rasterizer_dump_display_to_dds(crash_report_path.m_path.m_string, true);
}

// @address 0x151f10 exceptions_update
extern "C" long exceptions_update(void)
{
    long result = 0;
    if (g_exception_information.ready.peek())
    {
        main_loop_pregame_disable(true);
        unsigned long exception_code = g_exception_information.exception_code;
        const char *exception_name = exception_code_get_string(exception_code);
        if (g_catch_exceptions)
        {
            if (exception_code != 0x73746b)
            {
                c_static_string<1156> text;
                const char *thread_name = main_exception_thread_name(g_exception_information.thread_id);
                unsigned long thread_id = g_exception_information.thread_id;
                _clearfp();
                release_locks_safe_for_crash_release();
                crash_report_folder_create_if_not_present();
                void *exception_address = g_exception_information.exception_address;
                text.print("version:\r\n%s\r\n", "halo3 cache release xenon 12070.08.09.05.2031.halo3_ship  Sep  5 2008 20:34:25");
                text.append_print("thread information:\r\n thread_name: %s, thread_id: %08lx\r\n", thread_name, thread_id);
                if (exception_code == 0x61737274 && g_exception_information.parameter_count >= 4)
                {
                    const char *information = (const char *)g_exception_information.parameters[0];
                    const char *file = (const char *)g_exception_information.parameters[1];
                    long line = g_exception_information.parameters[2];
                    bool fatal = g_exception_information.parameters[3] != 0;
                    text.append_print("halt:\r\n%s at %s,#%d\r\n", fatal ? "### ASSERTION FAILED: " : "### RUNTIME WARNING: ", file, line);
                    if (information)
                        text.append_print("halt information:\r\n  %s\r\n", information);
                }
                else
                {
                    if (exception_name)
                    {
                        text.append_print("halt:\r\n### RUNTIME ERROR: %s at %08lX\r\n", exception_name, exception_address);
                        text.append_print("halt information:\r\n  (%s)\r\n", "");
                    }
                    else
                    {
                        text.append_print("halt:\r\n### RUNTIME ERROR: UNKNOWN EXCEPTION %08lX at %08lX\r\n", exception_code, exception_address);
                        text.append_print("halt information:\r\n  (%s)\r\n", "");
                    }
                    switch (exception_code)
                    {
                    case STATUS_ACCESS_VIOLATION:
                        if (g_exception_information.parameter_count >= 2)
                            text.append_print("crash:   tried to %s address %08lx\r\n",
                                g_exception_information.parameters[0] == 0 ? "read" : "write",
                                g_exception_information.parameters[1]);
                        break;
                    case _vc_exception_delayload_module_not_found:
                        if (g_exception_information.parameter_count >= 1)
                        {
                            const s_main_delay_load_information *information = (const s_main_delay_load_information *)g_exception_information.parameters[0];
                            text.append_print("  tried to load %s\r\n", information->library_name);
                        }
                        break;
                    }
                }
                main_exception_screenshot(false);
                main_crash_handle_exception(exception_code, &g_exception_information);
                main_halt_and_catch_fire();
                result = 1;
            }
            else
            {
                main_exception_screenshot(true);
                main_crash_handle_exception(exception_code, &g_exception_information);
                result = -1;
            }
        }
        else
            result = 0;
        g_exception_information.ready.set(0);
        main_loop_pregame_disable(false);
    }
    else
        result = 0;
    return result;
}

c_interlocked_long g_render_thread_enabled = c_interlocked_long(1);
c_interlocked_long g_rasterizer_device_reset_flag;
c_interlocked_long g_single_thread_request_flags;
_main_globals main_globals;
t_restricted_allocation_manager<k_game_state_shared_region, &main_thread_combine_timing_data, static_cast<void (*)(void *)>(0), &__tls_set_g_main_gamestate_timing_data_allocator>
    g_main_gamestate_timing_data_allocator;
t_restricted_allocation_manager<k_game_state_render_region, static_cast<void (*)(void *)>(0), static_cast<void (*)(void *)>(0),
    &__tls_set_g_main_render_timing_data_allocator> g_main_render_timing_data_allocator;
c_stop_watch g_main_status_timer;
c_stop_watch g_uber_startup_timer;
c_synchronized_long g_exception_caching_in_progress;
s_exception_information g_exception_information;


// @address 0x7f5f98 g_status_values
s_main_status_value g_status_values[32];
// @address 0x7fc268 g_crash_text
s_crash_text g_crash_text;
// @address 0x8c3f4b disable_main_loop_throttle
#if !defined(_XBOX) || defined(__clang__)
bool disable_main_loop_throttle;
#endif
// @address 0x8c3f54 g_force_upload_even_if_untracked
bool g_force_upload_even_if_untracked;
// @address 0x8c3f55 g_fake_minidump_creation
bool g_fake_minidump_creation;
// @address 0x8c3f56 g_suppress_keyboard_for_minidump
bool g_suppress_keyboard_for_minidump;
// @address 0x8c3f58 g_set_never_a_debugger_present
bool g_set_never_a_debugger_present;
// @address 0x8c3f5b g_main_halt_on_state_change
unsigned char g_main_halt_on_state_change;
// @address 0x8e4a1e g_minidump_always_force_regular_minidumps_with_ui
bool g_minidump_always_force_regular_minidumps_with_ui;
// @address 0x8e68ab g_main_halt_requested
unsigned char g_main_halt_requested;
// @address 0x11bcb78 x_recursion_lock
bool x_recursion_lock;
// @address 0x11bcb79 g_main_halt_test_options
bool g_main_halt_test_options;
// @address 0x11bcb7a g_main_halt_exit_spin_disabled
bool g_main_halt_exit_spin_disabled;
// @address 0x11bcb80 g_main_crash_recursion_lock
bool g_main_crash_recursion_lock;
// @address 0x11bcba4 g_main_resource_demands_invalidated
bool g_main_resource_demands_invalidated;
// @address 0x11bcd58 g_main_minidump_copy_buffer
char g_main_minidump_copy_buffer[1024];
