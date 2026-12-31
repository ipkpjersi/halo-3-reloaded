// @address 0x5b5220 XTLGetLanguage
// blamlibxbox/main_game.obj: from the records 0xd5310 0x198e00 0x199618 0x199b30 0x1b5590 0x1e3358 0x1e3508 0x1e35b0 0x1e38b8 0x1e3a10 0x1e3e38 0x1e3f70 0x1e4018 0x1e40f8 0x1e4188 0x1e4238 0x1e4320 0x1e43f0 0x1e45b0 0x1e4640 0x1e4708 0x1e4770 0x1f06c0 0x580c08
// @flags /TP /O2 /Oc
#include "main/main_game_externs.h"
#if (!defined(_XBOX) || defined(__clang__)) && defined(PORT_ANDROID)
extern "C" void __cdecl port_vk_prewarm_map(int map_id);
extern "C" void __cdecl port_vk_prewarm_gameplay(int playing);
#endif
#include "shell/utility_drive.h"
#include "interface/user_interface_squad_session.h"
#include "effects/effects.h"
#include "tag_files/tag_types.h"
#include "input/input.h"
#include "game/game_types.h"
#include "multithreading/synchronization.h"
#include "game/game_globals_storage.h"
#include "memory/tls_globals.h"
#include "game/game.h"
#include "game/players.h"
#include "objects/objects.h"
#include "simulation/simulation.h"
#include "cache/cache_file_tag_resource_runtime.h"
#include "cache/cache_file_tag_resource_vtable_list.h"
#include "cache/cache_file_globals.h"
#include "cache/xbox_sound_cache.h"
#include "game/game_engine_variant.h"
#include "input/input_xenon.h"
#include "main/game_preferences.h"
#include "main/main.h"
#include "main/main_game.h"
#include "networking/logic/network_life_cycle.h"
#include "text/font_cache.h"
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "game/game_engine.h"
#include "main/levels.h"
#include "main/levels_globals.h"
#include "game/game_state_accessors.h"
#include "bink/bink_playback_types.h"
#include "main/main_render.h"
#include "networking/logic/network_session_interface.h"
#include "scenario/scenario.h"
#include "main/loading.h"
#include "main/loading_progress.h"
#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "cache/physical_memory_map.h"
#include "memory/physical_memory_map_types.h"
#include "saved_games/game_state.h"
#include "saved_games/campaign_autosave.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_tag.h"
#include "scenario/scenario_zone_state.h"
#include "scenario/scenario_bits_state_types.h"
#include "cseries/data_mining_event_types.h"
#include "input/input_abstraction.h"
#include "cseries/language.h"
#include "memory/data_types.h"
#include "input/input_abstraction_types.h"
#include "game/game_options.h"
#include "text/text_group.h"
#include <ppcintrinsics.h>
#include "interface/controller_types.h"
#include "interface/controller_inline.h"
#include "networking/online/online_marketplace.h"
#include "memory/data.h"
#include "sound/sound_cache_inline.h"
#include <string.h>
#include "shell/shell.h"
#include "main/main_flag_state.h"
#include "math/random_math.h"
#include "cache/geometry_storage.h"
#include "saved_games/game_state_xenon_types.h"
#include "cache/cache_file_tag_resource_runtime_interface.h"
#include "saved_games/game_state_procs.h"
#include "networking/network_memory.h"
#if !defined(_XBOX) || defined(__clang__)
#include "networking/campaign_netcode_setting.h"
#include "networking/network_trace.h"
#endif
#include "interface/user_interface_memory.h"
#include "cseries/async.h"
#include "networking/online/online_files.h"
#include "saved_games/saved_film.h"
// @address 0x1de790 ?create_default@c_map_variant@@QAAXW4e_map_id@@@Z
// @address 0x254530 ?game_engine_variant_validate@@YA_NPAVc_game_variant@@@Z
// @address 0x2073a8 ?generate_random_seed@@YAKXZ
// @address 0x945a8 ?levels_get_campaign_next_map_id@@YA?AW4e_map_id@@W4e_campaign_id@@W41@@Z
// @address 0x1f4528 ?main_menu_build_game_options@@YAXPAUgame_options@@@Z
// @address 0x3c73b0 ?network_squad_session_set_coop_game_options@@YA_NW4e_campaign_id@@W4e_map_id@@PBDFPBX@Z
// @address 0x1eed70 ?players_build_persistent_player_options@@YAXPAUgame_options@@@Z
// @address 0x1eefc8 ?players_store_persistent_campaign_data_on_game_won@@YAXPAUs_campaign_armaments@@@Z
// @address 0x90618 ?game_in_progress@@YA_NXZ
// @address 0x9af20 ?is_signed_in_to_live@c_controller_interface@@QBA_NXZ
// @address 0x1dec38 ?map_variant_is_valid@@YA_NPBUs_map_variant_validation@@@Z
// @address 0x1f3ee8 ?main_game_internal_pregame_load@@YAXXZ
// @address 0x1f4070 ?main_game_internal_close_caches@@YAXXZ
// @address 0x1f3db0 ?main_game_unload_and_prepare_for_next_game@@YAXPBUgame_options@@@Z
// @address 0x1f4100 ?main_game_configure_map_memory_push@@YAXJ@Z
// @address 0x1c5570 main_game_sort_heap
// @address 0x76b7d8 ?g_active_language_pack@@3JA
long g_active_language_pack = -1;


#include "cache/physical_memory_map.h"


/* The release event builder fills a 24-byte local event. */

#include "game/game_system_types.h"
#include "physics/havok_monitor_storage.h"
#include "game/game_simulation_types.h"
#include "memory/physical_memory_map.h"
#include "networking/session/network_session_interface_globals_types.h"
#include "simulation/simulation_world_types.h"
extern "C" char *getenv(const char *name); // tmp/probe: the host C library's
extern "C" long atol(const char *text);
extern "C" int port_coop_4p_enabled(void); // tmp/coop_4p: port/sdk/xam/xam.c (HALO3_COOP_4P)

// Slot 3 of the map memory callbacks has nothing to initialize.
// @address 0x233de8 ?map_memory_initialize_empty@@YAXW4e_map_memory_configuration@@@Z
void map_memory_initialize_empty(e_map_memory_configuration)
{
}

// @address 0x39af8 k_main_game_map_memory_callbacks
// @tu0-rdata 0x820394f8..0x82039538
const main_game_callback k_main_game_map_memory_callbacks[8] =
{
    { optional_cache_memory_dispose, optional_cache_memory_initialize },
    { network_memory_shared_dispose, network_memory_shared_initialize },
    { user_interface_memory_dispose, user_interface_memory_initialize },
    { user_interface_networking_memory_dispose, map_memory_initialize_empty },
    { online_files_memory_dispose, online_files_memory_initialize },
    { bink_playback_memory_dispose, bink_playback_memory_initialize },
    { saved_film_manager_memory_dispose, saved_film_manager_memory_initialize },
    { screenshots_uploader_memory_dispose, screenshots_uploader_memory_initialize }
};
// @rdata-end

static __forceinline void main_game_physical_memory_stage_push(void)
{
    long next_stage = physical_memory_globals.current_stage + 1;
    physical_memory_globals.stages[next_stage] = physical_memory_globals.stages[physical_memory_globals.current_stage];
    physical_memory_globals.current_stage = next_stage;
}


// @address 0x1f41b0 ?main_game_configure_map_memory@@YAXPBUgame_options@@@Z

struct s_level_datum;
struct s_map_variant_validation;
// generate_random_seed stays an out-of-line call here.
// @address 0x2073a8 ?generate_random_seed@@YAKXZ

static __forceinline const game_options *main_game_options_get()
{
    return &tls_game_globals()->options;
}
// @address 0x1f3830 ?main_game_goto_next_level@@YA_NXZ

static __forceinline void main_game_user_interface_enter_game_shell()
{
    long milliseconds = g_user_interface_globals.m_current_milliseconds.peek();
    __lwsync();
    _InterlockedExchange(&g_user_interface_globals.last_event_handled_milliseconds.value, milliseconds);
}

// @address 0x1f45b8 ?main_menu_launch@@YAXXZ


bool scenario_language_pack_load(const game_options *)
{
    bool result;
    s_game_globals *tr11;
    tr11 = global_game_globals;
    int tr29;
    tr29 = g_current_language;
    s_game_globals *tr28;
    tr28 = tr11;
    if (tr29 == -1) {
        tr29 = ::get_e_language_from_xbox_language(XTLGetLanguage());
        tr11 = global_game_globals;
        g_current_language = (e_language)tr29;
    }
    result = false;
    int tr10;
    tr10 = g_active_language_pack;
    if (tr10 != -1) {
        if (tr11 != 0) {
            c_language_pack *pack = &tr11->language_packs[tr10];
            if (pack->m_data_loaded != 0) {
                pack->strings = 0;
                pack->data = 0;
                pack->m_data_loaded = 0;
            }
        }
        g_active_language_pack = -1;
    }
    if (tr29 != -1) {
        if ((unsigned char)tr28->language_packs[tr29].load_data() != 0) {
            g_active_language_pack = tr29;
            result = true;
        }
    } else {
        result = true;
    }
    return result;
}

bool main_game_goto_next_level(void)
{
    bool result = false;
    game_options options;
    e_map_id next_map_id = _map_id_none;
    char next_scenario_path[256];
    next_scenario_path[0] = 0;
    ::data_mine_insert_single_player_game_options("level completed");
    (game_options &)options = *main_game_options_get();
    if (options.campaign_id != _campaign_id_none) {
        next_map_id = levels_get_campaign_next_map_id(options.campaign_id, options.map_id);
        if (next_map_id != _map_id_none) {
            s_level_datum next_level;
            if (levels_try_and_get_by_map_id(g_level_globals.campaign_levels, next_map_id, &next_level))
                csstrnzcpy(next_scenario_path, next_level.scenario_file, sizeof(next_scenario_path));
        }
    }
    if (next_map_id != _map_id_none && next_scenario_path[0]) {
        options.map_id = next_map_id;
        options.campaign_insertion_point = 0;
        csstrnzcpy(options.scenario_path, next_scenario_path, sizeof(options.scenario_path));
        options.survival_mode_enabled = false;
        options.random_seed = generate_random_seed();
        players_build_persistent_player_options(&options);
        players_store_persistent_campaign_data_on_game_won(&options.campaign_armaments);
        if (!network_squad_session_set_coop_game_options(
                options.campaign_id, next_map_id, next_scenario_path, options.campaign_insertion_point, &options.campaign_armaments))
        {
            options.initial_zone_set_index = 0;
            game_options_validate(&options);
            main_game_change(&options);
        }
        result = true;
    }
    return result;
}

void main_game_internal_pregame_load(void)
{
    main_game_physical_memory_stage_push();
    main_game_physical_memory_stage_push();
    main_game_globals.game_loaded_status = _game_loaded_status_pregame;
}

void main_game_configure_map_memory_push(long desired_memory_configuration)
{
    main_game_physical_memory_stage_push();
    main_game_globals.map_memory_configuration = desired_memory_configuration;
    for (unsigned long index = 0; index < 8; index++) {
        if (k_main_game_map_memory_callbacks[index].initialize) {
            k_main_game_map_memory_callbacks[index].initialize(static_cast<e_map_memory_configuration>(desired_memory_configuration));
        }
    }
}

#if !defined(_XBOX) || defined(__clang__)
// A predicted campaign game (networking/campaign_netcode_setting.h) runs on the distributed
// simulation: its map memory has the distributed world a campaign game's leaves out (network_memory_shared_initialize).
static bool g_map_memory_distributed_campaign;
bool main_game_map_memory_distributed_campaign()
{
    return g_map_memory_distributed_campaign;
}
#endif

void main_game_configure_map_memory(const game_options *options)
{
    long stage = _map_memory_configuration_none;
    if (options)
    {
        long mode = options->game_mode;
        if (mode != _game_mode_campaign)
        {
            if (mode != _game_mode_multiplayer)
            {
                if (mode == _game_mode_ui_shell)
                    stage = _map_memory_configuration_main_menu;
            }
            else
            {
                stage = _map_memory_configuration_multiplayer;
                if (options->game_playback != _game_playback_none)
                    stage = _map_memory_configuration_multiplayer_saved_film;
            }
        }
        else
        {
            stage = _map_memory_configuration_campaign;
            if (options->game_playback != _game_playback_none)
                stage = _map_memory_configuration_campaign_saved_film;
            else if (options->map_id == _map_id_epilogue)
                stage = _map_memory_configuration_campaign_epilogue;
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    // Stage 6 is the epilogue's, which follows the last mission in the same co-op game.
    const bool distributed_campaign = (stage == _map_memory_configuration_campaign || stage == _map_memory_configuration_campaign_epilogue) && options &&
        (options->game_simulation == _game_simulation_distributed_client || options->game_simulation == _game_simulation_distributed_server);
    const bool reconfigure = main_game_globals.map_memory_configuration > _map_memory_configuration_none && distributed_campaign != g_map_memory_distributed_campaign;
    g_map_memory_distributed_campaign = distributed_campaign;
    if ((stage == _map_memory_configuration_campaign || stage == _map_memory_configuration_campaign_epilogue) && options && options->game_simulation >= _game_simulation_synchronous_client)
        port_net_note(distributed_campaign ? "campaign netcode: predicted" : "campaign netcode: lockstep");
    if (main_game_globals.map_memory_configuration != stage || reconfigure)
#else
    if (main_game_globals.map_memory_configuration != stage)
#endif
    {
        if (main_game_globals.map_memory_configuration > _map_memory_configuration_none)
        {
            for (long index = NUMBEROF(k_main_game_map_memory_callbacks) - 1; index >= 0; index--)
            {
                if (k_main_game_map_memory_callbacks[index].dispose)
                    k_main_game_map_memory_callbacks[index].dispose();
            }
            physical_memory_stage_pop(_memory_stage_map_configuration);
            main_game_globals.map_memory_configuration = _map_memory_configuration_none;
        }
        if (stage > _map_memory_configuration_none)
            main_game_configure_map_memory_push(stage);
    }
}

void main_menu_build_game_options(game_options *options)
{
    game_options_new(options);
    options->game_mode = _game_mode_ui_shell;
    internal_critical_section_enter(k_crit_section_levels);
    s_level_datum map = g_level_globals.main_menu;
    internal_critical_section_leave(k_crit_section_levels);
    csstrnzcpy(options->scenario_path, map.scenario_file, sizeof(options->scenario_path));
    // tmp/probe: HALO3_PROBE_MAP=<campaign map file> (010_jungle) launches that campaign level (map id 3000 + its
    // number, as the campaign's level ids run), normal difficulty, first insertion point, instead of the main menu:
    // the probe's stand-in for the campaign lobby. The level list is not enumerated yet at the first launch.
    if (const char *probe_map = getenv("HALO3_PROBE_MAP")) {
        long number = atol(probe_map);
        if (number > 0) {
            options->game_mode = _game_mode_campaign;
            options->campaign_id = _campaign_id_default;
            options->map_id = (e_map_id)(3000 + number);
            options->campaign_difficulty = _campaign_difficulty_level_normal;
            options->campaign_insertion_point = 0;
            if (const char *probe_difficulty = getenv("HALO3_PROBE_DIFFICULTY")) {
                const long diff = atol(probe_difficulty);
                if (diff >= 0 && diff < k_campaign_difficulty_levels_count)
                    options->campaign_difficulty = (short)diff;
            }
            if (const char *probe_p_skulls = getenv("HALO3_PROBE_PRIMARY_SKULLS"))
                options->campaign_active_primary_skulls = (long)strtoul(probe_p_skulls, 0, 0);
            if (const char *probe_s_skulls = getenv("HALO3_PROBE_SECONDARY_SKULLS"))
                options->campaign_active_secondary_skulls = (long)strtoul(probe_s_skulls, 0, 0);
            if (const char *probe_meta = getenv("HALO3_PROBE_METAGAME")) {
                if (atol(probe_meta) != 0) {
                    options->campaign_metagame_scoring = _metagame_on_group_scoring;
                    options->campaign_metagame_enabled = true;
                }
            }
            if (const char *probe_film = getenv("HALO3_PROBE_RECORD_FILM"))
                options->record_saved_film = atol(probe_film) != 0;
            // tmp/coop_4p: HALO3_PROBE_INSERTION=<n> (0..3) starts at the level's insertion point n (010_jungle: 0 Mission
            // Start, 1 Rally Point Alpha, 2 Rally Point Bravo; the startup script runs that insertion's script) with the
            // insertion's zone set, as the campaign lobby's launch does (life_cycle_handler_in_game) once the level list is
            // enumerated (until then the level starts in zone set 0 and its insertion script switches).
            if (const char *probe_insertion = getenv("HALO3_PROBE_INSERTION")) {
                const long insertion_point = atol(probe_insertion);
                if (insertion_point >= 0 && insertion_point < 4) {
                    options->campaign_insertion_point = (short)insertion_point;
                    s_level_insertion_datum insertion;
                    if (levels_try_and_get_campaign_insertion(options->map_id, &insertion) && insertion_point < insertion.insertion_point_count &&
                        insertion.insertion_point_initial_zone_set[insertion_point] != 0xff)
                        options->initial_zone_set_index = insertion.insertion_point_initial_zone_set[insertion_point];
                }
            }
            csnzprintf(options->scenario_path, sizeof(options->scenario_path), "%s%s", "d:\\maps\\", probe_map);
        }
        // tmp/mp_bringup: HALO3_PROBE_MAP=<multiplayer map file> (riverworld) starts a local multiplayer game on that
        // map (map id from maps/info/<map>.mapinfo) with the default variant of HALO3_PROBE_ENGINE (slayer unless given:
        // ctf, slayer, oddball, king, sandbox (Forge), vip, juggernaut, territories, assault, infection) and the map's
        // default map variant: the probe's stand-in for the Custom Games and Forge lobbies.
        static const struct { const char *name; long map_id; } k_probe_multiplayer_maps[] = {
            { "zanzibar", _map_id_zanzibar }, { "construct", _map_id_construct }, { "deadlock", _map_id_deadlock }, { "guardian", _map_id_guardian }, { "isolation", _map_id_isolation },
            { "riverworld", _map_id_riverworld }, { "salvation", _map_id_salvation }, { "snowbound", _map_id_snowbound }, { "chill", _map_id_chill }, { "cyberdyne", _map_id_cyberdyne },
            { "shrine", _map_id_shrine },
#if !defined(_XBOX) || defined(__clang__)
            // A probe can supply the installed Assembly DLC through its isolated maps overlay.
            { "descent", _map_id_descent },
#endif
        };
        static const char *const k_probe_engines[] = {
            "", "ctf", "slayer", "oddball", "king", "sandbox", "vip", "juggernaut", "territories", "assault", "infection",
        };
        for (long index = 0; index < NUMBEROF(k_probe_multiplayer_maps); index++) {
            if (strcmp(probe_map, k_probe_multiplayer_maps[index].name) != 0)
                continue;
            long engine = _game_engine_type_slayer;
            if (const char *probe_engine = getenv("HALO3_PROBE_ENGINE")) {
                for (long candidate = 1; candidate < NUMBEROF(k_probe_engines); candidate++)
                    if (strcmp(probe_engine, k_probe_engines[candidate]) == 0)
                        engine = candidate;
            }
            options->game_mode = _game_mode_multiplayer;
            options->map_id = (e_map_id)k_probe_multiplayer_maps[index].map_id;
            csnzprintf(options->scenario_path, sizeof(options->scenario_path), "%s%s", "d:\\maps\\", probe_map);
            build_default_game_variant(&options->multiplayer_variant, engine);
            options->map_variant.create_default(options->map_id);
            if (const char *probe_film = getenv("HALO3_PROBE_RECORD_FILM"))
                options->record_saved_film = atol(probe_film) != 0;
        }
    }
    game_options_setup_default_players(1, options);
    // Match retail Campaign Lobby's calculate_campaign_completion() default (4 = none)
    // instead of memset's 0 (Easy completed), which breaks 040_voi's campaign_is_finished_normal check.
    if (getenv("HALO3_PROBE_MAP") != 0)
        options->players[0].configuration_data.client.campaign_difficulty_completed = _campaign_progress_none;
    // tmp/rumble_splitscreen + tmp/coop_4p: with HALO3_PROBE_MAP, HALO3_LOCAL_PLAYERS=2..4 adds local players 1..N-1
    // (split screen), player n on user n and controller n with its own identifier (and in multiplayer its own team), as
    // each local player who joins the lobby is: the probe's stand-in for signing in on controllers 2..4 in the lobby.
    // Retail's game_options_setup_default_players always makes one player. A campaign takes as many local players as
    // the campaign lobby lets start (LIFE_CYCLE_PRE_GAME_MAXIMUM_CAMPAIGN_LOCAL_PLAYERS): 2, or 4 with HALO3_COOP_4P=1.
    const char *local_players = getenv("HALO3_LOCAL_PLAYERS");
    if (getenv("HALO3_PROBE_MAP") != 0 && local_players != 0) {
        long count = atol(local_players);
        const long maximum_campaign_local_players = port_coop_4p_enabled() ? 4 : 2;
        if (options->game_mode == _game_mode_campaign && count > maximum_campaign_local_players)
            count = maximum_campaign_local_players;
        for (long player_index = 1; player_index < count && player_index < k_number_of_controllers; player_index++) {
            game_player_options *player = &options->players[player_index];
            *player = options->players[0];
            player->user_index = (short)player_index;
            player->controller_index = player_index;
            player->player_identifier.identifier[0] = (unsigned char)player_index;
            if (options->game_mode == _game_mode_multiplayer)
                player->configuration_data.host.team_index = player_index;
        }
    }
}

void main_menu_launch(void)
{
    if (!main_globals.halted_with_errors) {
        if (game_in_progress() && main_game_options_get()->game_mode == _game_mode_ui_shell) {
            main_game_user_interface_enter_game_shell();
        } else {
            game_options options;
            main_menu_build_game_options(&options);
            game_options_validate(&options);
            main_game_change(&options);
        }
    }
}

// @address 0x1f4680 main_menu_launch_force
extern "C" void main_menu_launch_force(void)
{
    game_options options;
    main_menu_build_game_options(&options);
    game_engine_variant_validate(&options.multiplayer_variant);
    if (!map_variant_is_valid((const s_map_variant_validation *)&options.map_variant))
        options.map_variant.create_default((e_map_id)options.map_variant.map_id);
    main_game_change(&options);
}

// @address 0x1f46e8 ?data_mine_insert_single_player_game_options@@YAXPBD@Z
void data_mine_insert_single_player_game_options(char const * event_name)
{
  if (game_in_progress_inline() && tls_game_globals()->options.game_mode == _game_mode_campaign && tls_game_globals()->options.machines.local_machine_exists) {
    c_datamine event(0, event_name, 2, "main", "game");
  }
}

// @address 0x596da8 ?start@c_online_marketplace_purchase_task@@UAAKPAX@Z
unsigned long c_online_marketplace_purchase_task::start(void *platform_handle)
{
    unsigned long result = 0x80004005;
    if (controller_get(m_controller_index)->is_signed_in_to_live())
        result = main_game_submit_live_request(m_controller_index, 0x3e9, &m_offer_id, 1, &m_purchase_result, platform_handle);
    return result;
}


// std::sort_heap over 24-byte elements
static __forceinline void main_game_pop_heap(s_rollover_entry_estimated *first,
    s_rollover_entry_estimated *last, c_rollover_address_ordering predicate)
{
    if (1 < last - first)
    {
        s_rollover_entry_estimated value = *(last - 1);
        *(last - 1) = *first;
        cache_file_tag_resource_sort_adjust_heap(first, 0, (last - 1) - first, value, predicate);
    }
}
extern "C" void main_game_sort_heap(s_rollover_entry_estimated *first,
    s_rollover_entry_estimated *last, c_rollover_address_ordering predicate)
{
    for (; 1 < last - first; --last)
        main_game_pop_heap(first, last, predicate);
}

// @address 0xe5160 game_dispose_from_old_structure_bsp
extern "C" void game_dispose_from_old_structure_bsp(int deactivating_structure_bsp_mask)
{
    game_globals_storage *game_globals = tls_game_globals();
    for (long index = 0; index < 16; index++)
    {
        if ((deactivating_structure_bsp_mask & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_pvs[index][word] = 0;
        }
    }
    for (long index = 0; index < 16; index++)
    {
        if ((deactivating_structure_bsp_mask & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_pvs_local[index][word] = 0;
        }
    }
    for (long index = 0; index < 16; index++)
    {
        if ((deactivating_structure_bsp_mask & (1u << index)) != 0)
        {
            for (long word = 0; word < 8; word++)
                game_globals->cluster_activation[index][word] = 0;
        }
    }
    g_havok_globals.can_modify_state++;
    for (long system_index = NUMBEROF(g_game_systems) - 1; system_index >= 0; system_index--)
    {
        if (g_game_systems[system_index].dispose_from_old_structure_bsp_proc)
            g_game_systems[system_index].dispose_from_old_structure_bsp_proc(deactivating_structure_bsp_mask);
    }
    ::objects_purge_deleted_objects();
    g_havok_globals.can_modify_state--;
    tls_game_globals()->active_structure_bsp_mask = 0;
}

// @address 0x1a8d70 scenario_unload
extern "C" void scenario_unload(void)
{
    scenario_resources_unload_active_zone_set();
    scenario_tags_unload();
    global_scenario_index = -1;
    global_scenario = 0;
    global_game_globals = 0;
    global_zone_set_index = -1;
    g_active_structure_bsp_mask = 0;
}

// match: 0x1a9588: keeps the 256-byte map_file_name memcpy an out-of-line call
#pragma function(memcpy)

// @address 0x1f3480 main_game_change
extern "C" void main_game_change(const game_options *options)
{
    if (options != 0)
        memcpy(&main_game_globals.pending_game_options, options, sizeof(main_game_globals.pending_game_options));
    main_game_globals.map_change_pending = 1;
    main_game_globals.map_change_pending_unload = (options == 0);
    main_game_globals.map_change_initiate_time = GetTickCount();
    if (options == 0) {
        if (!network_life_cycle_globals_get()->initialized) network_life_cycle_end();
        else if (network_life_cycle_globals_get()->manager.m_current_state == _life_cycle_state_none) network_life_cycle_end();
        else user_interface_leave_squad(0);
    }
}

// @address 0x1a9588 scenario_switch_to_null_zone_set
extern "C" void scenario_switch_to_null_zone_set(void)
{
    c_cache_file_tag_resource_runtime_manager *manager = g_resource_runtime_manager.m_live_object;
    manager->m_cache_pages_for_next_map = true;
    if (manager->m_active_game_mode == _game_mode_ui_shell) {
        manager->m_last_ui_prefetch_state = manager->m_prefetching_state.active_prefetch;
    } else {
        manager->m_last_game_prefetch_state.insertion_point_index = -1;
        long index = cache_file_table_of_contents.open_map_file_index;
        bool valid = true;
        if (index < 0 || index >= 15)
            valid = false;
        if (valid)
            memcpy(manager->m_last_game_prefetch_state.map_name.get_buffer(), cache_file_table_of_contents.cached_map_files[index].header.path,
                sizeof(manager->m_last_game_prefetch_state.map_name));
    }
    game_globals_storage *game = tls_game_globals();
    s_scenario_zone_change state;
    state.original_designer_zone_mask = game->active_designer_zone_mask;
    state.original_cinematic_zone_mask = game->active_cinematic_zone_mask;
    state.new_designer_zone_mask = 0;
    state.new_cinematic_zone_mask = 0;
    scenario_modify_zone_activation_internal(-1, game->active_structure_bsp_mask, 0, 0, &state, 0, true);
    scenario_resources_unload_active_zone_set();
}


struct tag_header;
// @address 0x3c1b0 ??_7c_cache_file_runtime_decompressor_registry@@6B@

// @address 0x1f3f90 main_game_internal_open_caches
extern "C" bool main_game_internal_open_caches(const game_options *options)
{
    bool success = true;
    success &= scenario_language_pack_load(options);
    s_data_array *sounds = xbox_sound_cache_globals.cache_sounds;
    sounds->valid = true;
    data_delete_all(sounds);
    s_cache_file_tags_header *header = g_cache_file_globals.tags_header;
    long game_mode = options->game_mode;
    long zone_tag_index = -1;
    for (long i = 0; i < header->global_tag_count; i++)
    {
        if (header->global_tags[i].group_tag == 'zone')
            zone_tag_index = header->global_tags[i].tag_index;
    }
    if (zone_tag_index != -1)
    {
        c_wrapped_array<const s_cache_file_tag_resource_vtable *> resources(g_cache_file_tag_resource_vtable_list, g_cache_file_tag_resource_vtable_count);
        c_cache_file_runtime_decompressor_registry resolver;
        g_resource_runtime_manager.m_live_object->initialize_for_new_map((tag_header *)header, game_mode, zone_tag_index,
            resources, &resolver);
    }
    return success;
}
static __forceinline void scenario_language_pack_unload(void)
{
    long language = g_active_language_pack;
    if (language != -1)
    {
        s_game_globals *globals = global_game_globals;
        if (globals)
        {
            c_language_pack *pack = &globals->language_packs[language];
            if (pack->m_data_loaded)
            {
                pack->strings = 0;
                pack->data = 0;
                pack->m_data_loaded = 0;
            }
        }
        g_active_language_pack = -1;
    }
}

void main_game_internal_close_caches(void)
{
    cache_file_tag_resource_runtime_manager_dispose_from_old_map(g_resource_runtime_manager.m_live_object);
    sound_cache_flush_all_sound_guaranteed();
    xbox_sound_cache_globals.cache_sounds->valid = false;
    scenario_language_pack_unload();
}


void main_game_unload_and_prepare_for_next_game(const game_options *next_game_options)
{
    unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 970));
    if (game_in_progress_inline())
    {
        ::data_mine_insert_single_player_game_options("game finish");
        game_engine_game_ending();
        simulation_stop();
        scenario_switch_to_null_zone_set();
        ::game_dispose_from_old_map();
    }
    switch (main_game_globals.game_loaded_status)
    {
    case _game_loaded_status_none:
        break;
    case _game_loaded_status_map_loaded:
    case _game_loaded_status_map_reloading:
        main_game_internal_close_caches();
        main_game_globals.game_loaded_status = _game_loaded_status_map_unloading;
        csstrnzcpy(main_game_globals.game_loaded_scenario_path, "", sizeof(main_game_globals.game_loaded_scenario_path));
        scenario_unload();
        physical_memory_stage_pop(_memory_stage_level_initialize);
        main_game_globals.game_loaded_status = _game_loaded_status_none;
        break;
    case _game_loaded_status_pregame:
        physical_memory_stage_pop(_memory_stage_level_initialize);
        physical_memory_stage_pop(_memory_stage_map_configuration);
        main_game_globals.game_loaded_status = _game_loaded_status_none;
        break;
    default:
        // match: 0x3d5d4: unreachable hint omits dead branch check
        __assume(0);
    }
    main_game_configure_map_memory(next_game_options);
    unlock_resources_and_resume_render_thread(lock);
}

template<typename T> static __forceinline const T &main_game_max(const T &a, const T &b) { return a > b ? a : b; }
template<typename T> static __forceinline const T &main_game_min(const T &a, const T &b) { return a < b ? a : b; }
static __forceinline bool main_game_is_playback()
{
    bool result = false;
    if (tls_game_globals()->options.game_simulation == _game_simulation_distributed_client)
        result = true;
    return result;
}
static __forceinline void main_game_create_ai(e_game_create_mode mode)
{
    int lock = ::tag_resources_lock_game();
    long game_mode = tls_game_globals()->options.game_mode;
    if (!main_game_is_playback() && (game_mode == _game_mode_campaign || game_mode == _game_mode_multiplayer))
        squads_create_for_new_map();
    ::tag_resources_unlock_game((*(long *)(&lock)));
}

// @address 0x1f4368 ?main_game_start@@YA_NPBUgame_options@@@Z
bool main_game_start(const game_options *options)
{
    long zone_set_index = main_game_min(
        main_game_max(options->initial_zone_set_index, (short)0), (short)(global_scenario->zone_sets.count - 1));
    unsigned long lock = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 1832));
    bool success = false;
    game_initialize_for_new_map(options);
    s_scenario_zone_change state;
    state.original_designer_zone_mask = 0;
    state.original_cinematic_zone_mask = 0;
    state.new_designer_zone_mask = 0;
    state.new_cinematic_zone_mask = 0;
    scenario_modify_zone_activation_internal(zone_set_index, 0, 0, 0, &state, 0, true);
    game_create_objects(_game_create_from_main);
    game_create_players();
    bool zone_set_switched = false;
    if (scenario_switch_zone_set_internal(zone_set_index, true))
        zone_set_switched = true;
    if (zone_set_switched)
    {
        game_start(_game_create_from_main);
        main_game_create_ai(_game_create_from_main);
        success = true;
    }
    if (success)
    {
        if (tls_game_globals()->options.game_mode != _game_mode_ui_shell)
        {
            c_datamine event(0, "game start", 1, "main");
        }
    }
    else
    {
        ::game_dispose_from_old_map();
    }
    unlock_resources_and_resume_render_thread(lock);
    return success;
}

// @address 0x200b90 loading_basic_progress_enable
extern "C" void loading_basic_progress_enable(const char *map_name)
{
    struct main_game_loading_map_sizes
    {
        const char *scenario;
        unsigned long sizes[3];
    };
    loading_globals.scenario_path = map_name;
    loading_globals.visible = true;
    loading_globals.stage = -1;
    memset(loading_globals.maximum, 0, sizeof(loading_globals.maximum));
    memset(loading_globals.current, 0, sizeof(loading_globals.current));
    loading_globals.progress = 0.0f;
    if (map_name)
    {
        main_game_loading_map_sizes map_sizes[] = {
            { "005_intro", { 0xec0000, 0x150bd22, 0x3346ef4 } },
            { "010_jungle", { 0x2650000, 0xefce00, 0x418db6d } },
            { "020_base", { 0x2c60000, 0x1e28023, 0x46da671 } },
            { "030_outskirts", { 0x2d30000, 0x119dbe1, 0x25e8f9b } },
            { "040_voi", { 0x3130000, 0x13e45b2, 0x2dcfd50 } },
            { "050_floodvoi", { 0x2e50000, 0x14d678c, 0x2f78539 } },
            { "070_waste", { 0x3430000, 0x19941a3, 0x33c655c } },
            { "100_citadel", { 0x3490000, 0x17d2ac3, 0x1c8117a } },
            { "110_hc", { 0x21c0000, 0x12c183f, 0x22da39b } },
            { "120_halo", { 0x2eb0000, 0x19e8c40, 0x3c77b7f } },
            { "130_epilogue", { 0xe60000, 0x127c005, 0x29ec507 } }
        };
        for (unsigned long i = 0; i < sizeof(map_sizes) / sizeof(map_sizes[0]); ++i)
        {
            main_game_loading_map_sizes *map = &map_sizes[i];
            if (strstr(map_name, map->scenario))
            {
                loading_globals.maximum[1] = (float)map->sizes[0];
                loading_globals.current[1] = (float)map->sizes[0];
                loading_globals.maximum[2] = (float)map->sizes[g_utility_drive_mounted + 1];
                loading_globals.current[2] = (float)map->sizes[g_utility_drive_mounted + 1];
                break;
            }
        }
    }
}

// @address 0x11bcb88 debug_load_panic_to_main_menu
char debug_load_panic_to_main_menu;
// @address 0x1f4298 ?main_game_load_panic@@YAXXZ
void main_game_load_panic()
{
    bool main_menu_loaded = false;
    unsigned long resume_token = ((int)::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 0x5e1));
    g_object_message_queue->clear();
    reset_effect_render_message_queue(0);
    g_decal_message_queue->clear();
    main_game_unload_and_prepare_for_next_game(0);
    if ((unsigned char)debug_load_panic_to_main_menu == 0)
    {
        game_options options;
        debug_load_panic_to_main_menu = 1;
        main_menu_build_game_options(&options);
        main_game_change_immediate(&options);
        main_menu_loaded = true;
        debug_load_panic_to_main_menu = 0;
    }
    if (!main_menu_loaded)
    {
        main_game_internal_pregame_load();
        main_globals.halted_with_errors = 1;
        main_halt_and_display_errors();
    }
    unlock_resources_and_resume_render_thread(resume_token);
}


// @address 0x1f32d0 ?main_game_reset_map@@YAX_N@Z
void main_game_reset_map(bool use_new_random_seed)
{
    unsigned long resume_token = _internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 250);
    game_options options;
    main_game_globals.map_reset_in_progress = true;
    simulation_stop();
    players_detach_from_map();
    data_mine_insert_single_player_game_options("map reset");
    memcpy(&options, &tls_game_globals()->options, sizeof(game_options));
    if (options.game_mode == _game_mode_campaign && !options.game_playback && !game_is_predicted()
        && user_interface_squad_get_machine_count() <= 1)
    {
        game_state_delete_campaign_session_autosave(&options);
    }
    if (use_new_random_seed)
        options.random_seed = generate_random_seed();
    game_globals_storage *game_globals = tls_game_globals();
    long zone_set_index = options.initial_zone_set_index;
    unsigned long old_structure_bsp_mask = game_globals->active_structure_bsp_mask;
    unsigned long zone_set_bsp_mask;
    if (zone_set_index != -1)
        zone_set_bsp_mask = ((s_scenario_zone_set *)global_scenario->zone_sets.address)[zone_set_index].bsp_zone_flags;
    else
        zone_set_bsp_mask = 0;
    unsigned long active_designer_zone_mask = game_globals->active_designer_zone_mask;
    unsigned long active_cinematic_zone_mask = game_globals->active_cinematic_zone_mask;
    s_scenario_zone_change state;
    state.original_designer_zone_mask = active_designer_zone_mask;
    state.original_cinematic_zone_mask = active_cinematic_zone_mask;
    if (zone_set_index != -1)
        state.new_designer_zone_mask = ((s_scenario_zone_set *)global_scenario->zone_sets.address)[zone_set_index].required_designer_zone_flags;
    else
        state.new_designer_zone_mask = 0;
    state.new_cinematic_zone_mask = 0;
    scenario_modify_zone_activation_internal(zone_set_index, old_structure_bsp_mask, zone_set_bsp_mask, 0, &state, 0, true);
    long lock = tag_resources_lock_game();
    game_dispose_from_old_structure_bsp(g_active_structure_bsp_mask);
    tag_resources_unlock_game(lock);
    game_dispose_from_old_map();
    memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
    g_object_message_queue->clear();
    reset_effect_render_message_queue(0);
    g_decal_message_queue->clear();
    bool started = main_game_start(&options);
    main_game_globals.map_reset_in_progress = false;
    if (!started)
        main_game_load_panic();
    unlock_resources_and_resume_render_thread(resume_token);
}

// @address 0x11bcb84 g_main_game_previous_game_mode
long g_main_game_previous_game_mode;

// @address 0x1f3988 main_game_load_map
extern "C" unsigned char main_game_load_map(game_options *options)
{
#if (!defined(_XBOX) || defined(__clang__)) && defined(PORT_ANDROID)
    port_vk_prewarm_gameplay(0);
    // Keep startup hints active while the shell loads its own scenario.
    port_vk_prewarm_map(options->game_mode == _game_mode_ui_shell ? 0 : options->map_id);
#endif
    bool result = false;
    long phase = 0;
    char *path = options->scenario_path;
    long load_status = main_load_map_status_with_insertion_point(-1, path);
    if (load_status == _map_load_status_none || load_status == _map_load_status_loading) {
        main_game_unload_and_prepare_for_next_game(0);
        main_game_configure_map_memory_push(_map_memory_configuration_main_menu);
        main_game_physical_memory_stage_push();
        main_game_globals.game_loaded_status = _game_loaded_status_pregame;
    }
    if (main_kick_startup_masking_sequence(1) != 0) {
        bool playing_bink = bink_globals.initialized != 0 && bink_globals.playing != 0;
        if (!playing_bink) {
            if (g_main_game_previous_game_mode == _game_mode_campaign && options->game_mode == _game_mode_campaign)
                loading_basic_progress_enable(path);
            g_main_game_previous_game_mode = options->game_mode;
        }
    }
    else {
        if (g_main_game_previous_game_mode == _game_mode_campaign && options->game_mode == _game_mode_campaign)
            loading_basic_progress_enable(path);
        g_main_game_previous_game_mode = options->game_mode;
    }
    if (levels_path_is_dlc(path) != 0)
        content_catalogue_open_dlc(path, true);
    if ((unsigned long)load_status >= _map_load_status_loaded_but_not_prefetched) {
        if ((unsigned long)load_status == _map_load_status_loaded)
            phase = 1;
    }
    else {
        phase = main_load_map_with_insertion_point(-1, path, _map_load_type_immediate);
        if (load_status == _map_load_status_none || load_status == _map_load_status_loading) {
            physical_memory_stage_pop(_memory_stage_level_initialize);
            main_game_globals.game_loaded_status = _game_loaded_status_none;
            main_game_unload_and_prepare_for_next_game(options);
        }
    }
    if ((unsigned char)phase != 0) {
        main_game_physical_memory_stage_push();
        main_game_globals.game_loaded_status = _game_loaded_status_map_loading;
        if (scenario_load(options->campaign_id, options->map_id, path) != 0) {
            unsigned long populate = main_game_internal_open_caches(options);
            main_game_globals.game_loaded_status = _game_loaded_status_map_loaded;
            csstrnzcpy(main_game_globals.game_loaded_scenario_path, path, sizeof(main_game_globals.game_loaded_scenario_path));
            if ((populate & 1) != 0) {
                long zone_set_index = options->initial_zone_set_index;
                bool advance = true;
                scenario *scenario_definition = global_scenario;
                if (zone_set_index >= 0 && zone_set_index < scenario_definition->zone_sets.count) {
                    s_scenario_zone_state out_state;
                    scenario_get_global_zone_state(&out_state);
                    s_scenario_zone_set *entries = (s_scenario_zone_set *)scenario_definition->zone_sets.address;
                    s_scenario_zone_set *entry = &entries[zone_set_index];
                    out_state.pending_bsp_zone_mask |= entry->bsp_zone_flags;
                    out_state.pending_cinematic_zone_mask |= entry->cinematic_zone_flags;
                    out_state.pending_designer_zone_mask |= entry->required_designer_zone_flags;
                    long zone_data = scenario_zone_set_name_get();
                    cache_file_tag_resource_runtime_manager_set_zone_state(g_resource_runtime_manager.m_live_object, global_scenario_index, zone_data, &out_state);
#if !defined(_XBOX) || defined(__clang__)
                    // A failed initial zone can still unwind the entire map.
                    advance = scenario_try_commit_zone_resources(true);
#else
                    advance = scenario_load_resources_blocking(1);
#endif
                }
                if (advance != 0)
                    result = true;
                else
                    main_game_globals.game_loaded_status = _game_loaded_status_map_loaded_failure;
            }
            else
                main_game_globals.game_loaded_status = _game_loaded_status_map_loaded_failure;
        }
        if (!result) {
            if (main_game_globals.game_loaded_status == _game_loaded_status_map_loaded_failure) {
                main_game_internal_close_caches();
                scenario_unload();
            }
            physical_memory_stage_pop(_memory_stage_level_initialize);
            main_game_globals.game_loaded_status = _game_loaded_status_none;
        }
    }
#if !defined(_XBOX) || defined(__clang__)
    // main_game_change_immediate already recovers a failed level through
    // main_game_load_panic. Never recurse if the recovery menu itself fails.
    if (!result && (options->game_mode == _game_mode_ui_shell || debug_load_panic_to_main_menu))
#else
    if (!result)
#endif
        main_halt_and_display_errors();
    input_abstraction_globals.device_enumeration_startup_timer = GetTickCount();
    input_update();
    bink_globals.map_load_complete = 1;
    if (bink_playback_active()) {
        do {
            input_update();
            main_loop_pregame();
            cache_files_copy_do_work();
        } while (bink_playback_active());
    }
    if (loading_globals.visible) {
        loading_globals.stage = -1;
        memset(loading_globals.current, 0, sizeof(loading_globals.current));
        loading_globals.progress = 1.0f;
        if (g_main_render_loading_globals.initialized && render_is_loading_complete(1) == 0) {
            do {
                main_loop_pregame();
            } while (render_is_loading_complete(1) == 0);
        }
        loading_globals.visible = false;
        loading_globals.scenario_path = 0;
    }
#if (!defined(_XBOX) || defined(__clang__)) && defined(PORT_ANDROID)
    port_vk_prewarm_gameplay(result && options->game_mode != _game_mode_ui_shell);
#endif
    return result;
}

struct s_effect_message;
// The effect-message flush callback is intentionally empty.
static void main_game_ignore_effect_message(s_effect_message *, long)
{
}

static __forceinline void main_game_effects_flush_messages()
{
    ((t_message_queue<s_effect_message, 512> *)g_effect_message_queue)->process_messages(
        main_game_ignore_effect_message, 0);
}

// @address 0x1f3528 ?main_game_change_immediate@@YA_NPBUgame_options@@@Z
bool main_game_change_immediate(const game_options *options)
{
    bool success = false;
    // The shared halt signals the render thread before acquiring the map's regions and device.
    const unsigned long lock = ::_internal_halt_render_thread_and_lock_resources("..\\main\\main_game.cpp", 526);
    g_object_message_queue->clear();
    reset_effect_render_message_queue(0);
    g_decal_message_queue->clear();
    main_game_effects_flush_messages();
    main_game_unload_and_prepare_for_next_game(options);
    main_game_effects_flush_messages();
    main_events_reset(0);
    main_game_effects_flush_messages();
    main_status("map", 0);
    if (!options)
    {
        main_game_internal_pregame_load();
        success = true;
    }
    else
    {
        memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
        main_status("map", "loading %s", options->scenario_path);
        main_game_effects_flush_messages();
        if (main_game_load_map((game_options *)options) && (main_game_effects_flush_messages(), main_game_start(options)))
            {
                main_status("map", "loaded %s", options->scenario_path);
                long minor_version = -1;
                if (global_scenario)
                    minor_version = g_cache_file_globals.header.minor_version_number;
                main_status("minor_version", "%i", minor_version);
                c_datamine event(0, "map loaded", 2, "main", "game");
                global_preferences_flush();
                if (options->game_mode == _game_mode_campaign)
                {
                    data_mine_insert_single_player_game_options("game start");
                    if (options->game_mode == _game_mode_campaign && options->map_id != -1)
                        user_interface_set_last_campaign_level(options->campaign_id, options->map_id);
                    if (!options->game_playback && !game_is_predicted() && user_interface_squad_get_machine_count() <= 1)
                    {
#if !defined(_XBOX) || defined(__clang__)
                        // Preparing a checkpoint can re-enter main_game_change_immediate.
                        // Consume the Resume request once, before changing maps.
                        long controller_index = _InterlockedExchange(&g_user_interface_globals.m_reload_from_persistent_storage_controller_at_next_map_load.value, -1);
#else
                        long controller_index = g_user_interface_globals.m_reload_from_persistent_storage_controller_at_next_map_load.peek();
#endif
                        if (controller_index != -1)
                        {
                            game_state_try_and_load_from_persistent_storage((e_controller_index)controller_index);
#if defined(_XBOX) && !defined(__clang__)
                            __lwsync();
                            _InterlockedExchange(&g_user_interface_globals.m_reload_from_persistent_storage_controller_at_next_map_load.value, -1);
#endif
                        }
                    }
                }
                else if (options->game_mode == _game_mode_ui_shell)
                {
                    if (!main_startup_sequence())
                        main_game_user_interface_enter_game_shell();
                    XNotifyDelayUI(0);
                }
                success = true;
            }
            else
        {
            main_status("map", "load-failed %s", options->scenario_path);
            main_game_load_panic();
        }
    }
    // The shared resume signals after releasing the regions and restoring the render state.
    unlock_resources_and_resume_render_thread(lock);
    return success;
}

// @address 0x1aa7a8 ??0game_options@@QAA@XZ
s_main_game_globals main_game_globals;


// @address 0x96afd8 main_globals
// @address 0x76b940 g_havok_globals
// @address 0x1202078 g_object_message_queue
// @address 0x8c3f05 g_utility_drive_mounted
// @address 0x91ac8 cache_files_copy_do_work
// @address 0x5b6108 main_game_submit_live_request
