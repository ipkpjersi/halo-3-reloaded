// port/sdk/online/mp_bots.cpp: Native host-simulated Halo 3 multiplayer bots, named like players.
//
// Runs directly inside the match host (zero external server cost/bandwidth, zero bot latency, works in every
// Matchmaking playlist and Custom Games, and replicates cleanly to all connected human clients through Halo 3's
// standard distributed simulation).
//
// Architecture:
//   1. Virtual Bot Peers: each bot occupies 1 peer slot + 1 player slot on the host (peer_user_index = 0,
//      controller_index = 0) with an unmistakable virtual MAC (02:B0:75:48:33:xx), player identifier
//      (B0:75:48:33:00:00:slot:gen), and Live-format XUID (0x0009B07000000000 + id). Because every bot is its own
//      solo party of size 1, Halo 3's team picker balances teams cleanly in every playlist.
//   2. Matchmaking & Custom Games Lifecycle:
//      - Matchmaking: respects Start Menu > Settings > Network > Bot Backfill (Normal / Delay 45s /
//        Humans Only). Searches for real humans first, backfills empty slots with bots, automatically
//        drops a bot whenever a real human joins, never lets a bot become host, and never lets bots block vetoes.
//      - Custom Games: respects Start Menu > Settings > Network > Custom Game Bots (0..15) when hosting a
//        multiplayer Custom Games lobby, automatically balancing teams.
//   3. In-Game 3D Bot AI (30 Hz on authority):
//      - Auto-builds a live 3D waypoint graph on any map from scenario starting locations, placed weapons/items,
//        and live player trails. Links are one-way and tested with collision rays for walls at body width and for
//        the floor height along the line (so a ledge can be dropped off but not walked up), then followed by BFS.
//      - Baked-in per-bot skill profiles: four tiers close together, all at experienced-player level (tightening
//        further in Ranked playlists). In Custom Games you host, Bot Difficulty (Edit Game Options, or Start Menu >
//        Settings > Gameplay / HUD) can instead set every bot to Easy, Normal, Heroic, Legendary or Mythic, or
//        Mixed (each bot draws one of Easy to Mythic for the match); Auto, the default, keeps the baked-in
//        tiers, and matchmaking always does. Aim is human rather than perfect: a reaction time before responding
//        to a new enemy, and tracking from a slightly old read of the target
//        so strafe reversals cause misses. Plus weapon-aware shot leading, shield-break headshot shift,
//        burst discipline, combat strafing/crouch-strafing/jump-shots, melee finishers, sword/hammer lunges, smart
//        grenades, equipment use, reloads, weapon swaps, weapon pickups, teammate support, and full objective play
//        (CTF, Oddball, KOTH, Territories, Assault, Infection, VIP, Juggernaut, Slayer).
#include "mp_bots.h"
#include "../../../include/main/port_diagnostics.h"
#include "../../../include/main/port_profile.h"
#include "networking/logic/port_matchmaking_search.h"
#include "networking/logic/logic_matchmaking_composition_types.h"
#include "networking/logic/logic_matchmaking_composition_data_types.h"
#include "networking/logic/logic_matchmaking_composition.h"

#include <math.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cseries/crt_xdk.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "memory/data_absolute_index.h"
#include "memory/tls_globals.h"
#include "game/game_globals_storage.h"
#include "game/game_time_access.h"
#include "game/game_time_types.h"
#include "game/game_types.h"
#include "game/game_variant.h"
#include "game/hopper_configuration.h"
#include "game/multiplayer_game_hopper.h"
#include "game/multiplayer_game_hopper_globals.h"
#include "game/player_configuration.h"
#include "game/player_identifier_types.h"
#include "game/player_types.h"
#include "game/players.h"
#include "game/players_globals.h"
#include "game/player_mapping_globals.h"
#include "game/player_mapping_types.h"
#include "game/game_engine_globals.h"
#include "game/game_engine_scoring_globals.h"
#include "game/game_engine_king_globals.h"
#include "game/game_engine_territories_types.h"
#include "game/game_engine_team.h"
#include "game/game_engine.h"
#include "game/game_engine_variant.h"
#include "game/game_engine_area_set_types.h"
#include "game/game_engine_ctf_variant.h"
#include "game/game_engine_spawn_influencer.h"
#include "game/multiplayer_constants.h"
#include "game/game_engine_assault_variant.h"
#include "game/game_engine_assault_globals.h"
#include "game/game_engine_territories_variant.h"
#include "game/game_engine_vip_types.h"
#include "game/game_engine_vip_variant.h"
#include "game/game_engine_vip_globals.h"
#include "game/game_engine_juggernaut_types.h"
#include "game/game_engine_juggernaut_variant.h"
#include "game/game_engine_infection_globals.h"
#include "game/game_engine_infection_variant.h"
#include "game/game_engine_king_variant.h"
#include "game/game_engine_oddball_variant.h"
#include "game/game_variant_inline.h"
#include "tag_files/tag_groups.h"
#include "items/projectile_definitions.h"
#include "items/projectile_material_response_definitions.h"
#include "items/weapon_definitions.h"
#include "items/projectile_types.h"
#include "items/projectiles.h"
#include "objects/damage_effect_definitions.h"
#include "game/game_state_accessors.h"
#include "interface/user_interface_session.h"
#include "networking/logic/network_session_interface.h"
#include "interface/user_interface_matchmaking.h"
#include "interface/gui_pregame_setup_manager.h"
#include "interface/gui_pregame_setup_dependencies.h"
#include "interface/user_interface_session_game_setup.h"
#include "game/map_variant.h"
#include "game/game_options.h"
#include "interface/gui_game_mode_types.h"
#include "objects/object_datum.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "units/unit_types.h"
#include "units/motor_program_state.h"
#include "units/units.h"
#include "objects/object_placement.h"
#include "units/unit_definitions.h"
#include "units/unit_seat.h"
#include "units/unit_seat_source.h"
#include "units/vehicles.h"
#include "units/vehicle_definitions.h"
#include "units/vehicle_alien_scout_definitions.h"
#include "scenario/scenario_trigger_volumes.h"
#include "scenario/scenario_soft_ceilings.h"
#include "items/equipment.h"
#include "items/equipment_definitions.h"
#include "objects/crate_definitions.h"
#include "interface/chud/chud_persistent_global_data.h"
#include "interface/chud/chud_user_data_types.h" // (the HUD line a bot answers an order with)
#include "motor/mover_action_state.h"
#include "physics/physics_constants_globals.h"

// The game's own motion tracker test (see the motion tracker section below).
bool object_velocity_exceeds_threshold(long object_index);
#include "ai/weapon_datum_types.h"
#include "items/weapons.h"
#include "items/hit_evidence.h"
#include "physics/collision_test_vector.h"
#include "physics/collision_sphere_queries.h"
#include "physics/collision_types.h"
#include "physics/collision_result_types.h"
#include "physics/physics_constants_globals.h"
#include "objects/object_definitions.h"
#include "objects/object_markers_inline.h"
#include "objects/multiplayer_game_objects.h"
#include "models/model_types.h"
#include "physics/physics_model_definition_types.h"
#include "physics/havok_component.h"
#include "physics/havok_component_class.h"
#include "units/biped_definitions.h"
#include "game/game_globals.h"
#include "game/player_information_definition.h"
#include "objects/multiplayer_object_types.h"
#include "scenario/scenario.h"
#include "scenario/scenario_tag.h"
#include "scenario/scenario_player_starting_location.h"
#include "simulation/player_action.h"
#include "game/aim_assist.h"
#include "camera/first_person_camera.h"
#include "networking/transport/transport_security.h"
#include "networking/session/network_session_peer_state_types.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session.h"
#include "networking/logic/life_cycle/life_cycle_globals_types.h"
#include "networking/network_time_types.h"
#include "scenario/scenario_access.h"
#include "structures/structure_bsp_tag.h"
#include "ai/pathfinding_data.h"
#include "../kernel/storage.h"
#include "bot_commands.h"     // spoken squad commands (mp_bots_orders.inl)
#include "../xhv/bot_voice.h" // ... heard by the microphone

extern "C" {
int port_config_bot_backfill(void);
int port_config_custom_bots(void);
PORT_MS_ABI unsigned port_config_bot_telemetry_epoch(void);
PORT_MS_ABI int port_config_bot_telemetry(void);
PORT_MS_ABI int port_config_bot_voice(void);
PORT_MS_ABI int port_config_bot_voice_feedback(void);
PORT_MS_ABI int port_config_bot_difficulty(void);
PORT_MS_ABI unsigned int port_input_function_presses(int number);
char *getenv(const char *name);
void port_write_error(const char *text);
// live.h (cross-play & community bot telemetry)
PORT_MS_ABI int port_live_players_other_port(const unsigned long long *xuids, unsigned int count);
PORT_MS_ABI void port_live_session_bots(const unsigned char xnkid[8], unsigned int count);
PORT_MS_ABI void port_live_bot_telemetry_upload(const char *json, unsigned int len);
PORT_MS_ABI void port_live_bot_recording_upload(long map_id, unsigned long layout_hash, long engine, long started,
    int chunk_count, int duration_sec, int delete_after, int evidence);
}

char *csnzprintf(char *buffer, unsigned int size, const char *format, ...);

// ============================================================================================================
// Constants & Virtual Bot Identity
// ============================================================================================================

namespace {

static const unsigned char k_bot_mac_magic[5] = { 0x02, 0xB0, 0x75, 0x48, 0x33 };
static const unsigned char k_bot_pid_magic[4] = { 0xB0, 0x75, 0x48, 0x33 };
static const unsigned __int64 k_bot_xuid_base = 0x0009B07000000000ULL;
static const unsigned __int64 k_bot_xuid_mask = 0xFFFFFFFFFFFF0000ULL;

static const float k_pi = 3.14159265358979323846f;
static const float k_two_pi = 6.28318530717958647692f;
static const float k_half_pi = 1.57079632679489661923f;

// The bots' profiles (mp_bots_personas.inl): a made-up gamertag, service tag, look and baked-in natural skill tier
// (0=Casual, 1=Solid, 2=Competitive, 3=Ace) each, so matches feel naturally varied like a real Halo 3 lobby.
// (Bot Difficulty, when not Auto, replaces the persona's tier in Custom Games you host: resolve_bot_difficulty.)
struct s_bot_persona {
    const char *name;
    const char *tag;
    unsigned char skill_tier; // 0..3 baked-in natural skill
    unsigned char model;      // 0 = Spartan, 1 = Elite
    unsigned char helmet;
    unsigned char shoulder_l;
    unsigned char shoulder_r;
    unsigned char chest;
    unsigned char primary_color;
    unsigned char secondary_color;
    unsigned char tertiary_color;
    unsigned char emblem_fg;
    unsigned char emblem_bg;
};

#include "bot_roster.h"
#include "mp_bots_personas.inl"
static const int k_bot_persona_count = (int)(sizeof(k_bot_personas) / sizeof(k_bot_personas[0]));
static_assert(k_bot_persona_count == k_bot_roster_size, "profile registry must match the roster");

// Deterministic fast PRNG (xorshift32).
static unsigned int g_bot_rng = 0x4833B075u;

static unsigned int bot_rand(void)
{
    unsigned int x = g_bot_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_bot_rng = x ? x : 0xA511E9B3u;
    return g_bot_rng;
}

static float bot_rand_float(void)
{
    return (float)(bot_rand() & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

static float bot_rand_signed(void)
{
    return bot_rand_float() * 2.0f - 1.0f;
}

static bool bot_log_enabled(void)
{
    static int checked = -1;
    if (checked == -1) {
        const char *v = getenv("HALO3_BOT_LOG");
        const char *v2 = getenv("HALO3_NET_LOG");
        checked = ((v && v[0] && v[0] != '0') || (v2 && v2[0] && v2[0] != '0')) ? 1 : 0;
    }
    return checked != 0;
}

static void bot_log(const char *msg)
{
    if (bot_log_enabled())
        port_write_error(msg);
}

static unsigned long bot_time_ms(void)
{
    if (network_time_globals.time_locked)
        return network_time_globals.time_locked_timestamp;
    return GetTickCount();
}

static void copy_ascii_to_wchar(wchar_t *dst, int dst_cap, const char *src)
{
    int i = 0;
    while (i < dst_cap - 1 && src[i] != 0) {
        dst[i] = (wchar_t)(unsigned char)src[i];
        i++;
    }
    dst[i] = 0;
}

// A bot's gamertag: its profile's name as it is, with no mark that it is a bot (the missing Bungie.net mark tells).
static void format_bot_gamertag(wchar_t out[16], const char *base_name)
{
    int i = 0;
    for (int c = 0; base_name[c] != 0 && i < 15; c++)
        out[i++] = (wchar_t)(unsigned char)base_name[c];
    out[i] = 0;
}

static bool wchar_eq_ci(const wchar_t *a, const wchar_t *b)
{
    for (int i = 0; i < 16; i++) {
        wchar_t ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (wchar_t)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (wchar_t)(cb - 'A' + 'a');
        if (ca != cb)
            return false;
        if (ca == 0)
            return true;
    }
    return true;
}

// ============================================================================================================
// Part A: Virtual Bot Peer Management (Matchmaking & Custom Games)
// ============================================================================================================

static unsigned char g_bot_generation = 1;
static unsigned long g_last_backfill_add_ms = 0;
static unsigned long g_last_custom_sync_ms = 0;
static unsigned long g_sim_lobby_seen_ms = 0;       // simulation runs: last time the Custom Games lobby was idle
static unsigned long g_sim_lobby_full_since_ms = 0; // ... and since when it has had all of its bots

static void make_virtual_bot_address(unsigned char bot_slot, s_transport_secure_address *out)
{
    memset(out, 0, sizeof(*out));
    // Loopback-style IPv4 so nothing ever tries to route to a real internet IP.
    out->ina[0] = 127;
    out->ina[1] = 0;
    out->ina[2] = 176;
    out->ina[3] = bot_slot;
    out->ina_online[0] = 127;
    out->ina_online[1] = 0;
    out->ina_online[2] = 176;
    out->ina_online[3] = bot_slot;
    unsigned short port = (unsigned short)(3100 + bot_slot);
    out->port_online[0] = (unsigned char)(port & 0xFF);
    out->port_online[1] = (unsigned char)((port >> 8) & 0xFF);
    memcpy(out->identifier, k_bot_mac_magic, 5);
    out->identifier[5] = bot_slot;
    // Distinct online token bytes.
    memcpy(out->ab_online, k_bot_mac_magic, 5);
    out->ab_online[5] = bot_slot;
    out->ab_online[6] = g_bot_generation;
}

static void make_virtual_bot_player_id(unsigned char bot_slot, unsigned char persona_index, s_player_identifier *out)
{
    out->identifier[0] = k_bot_pid_magic[0];
    out->identifier[1] = k_bot_pid_magic[1];
    out->identifier[2] = k_bot_pid_magic[2];
    out->identifier[3] = k_bot_pid_magic[3];
    out->identifier[4] = persona_index;
    out->identifier[5] = 0;
    out->identifier[6] = bot_slot;
    out->identifier[7] = g_bot_generation;
}

static int pick_unused_persona(const c_network_session_membership *membership)
{
    int start = (int)(bot_rand() % (unsigned int)k_bot_persona_count);
    for (int offset = 0; offset < k_bot_persona_count; offset++) {
        int idx = (start + offset) % k_bot_persona_count;
        wchar_t candidate[16];
        format_bot_gamertag(candidate, k_bot_personas[idx].name);
        bool used = false;
        for (long p = membership->get_first_player(); p != -1; p = membership->get_next_player(p)) {
            const s_network_session_player *pl = membership->get_player(p);
            if (pl && wchar_eq_ci(pl->player_data.client.desired_name, candidate)) {
                used = true;
                break;
            }
        }
        if (!used)
            return idx;
    }
    return start;
}

static int count_virtual_bot_peers(const c_network_session_membership *membership)
{
    int count = 0;
    for (long p = membership->get_first_peer(); p != -1; p = membership->get_next_peer(p)) {
        if (port_is_virtual_bot_address(&membership->get_peer(p)->secure_address))
            count++;
    }
    return count;
}

static int count_human_players(const c_network_session_membership *membership)
{
    int count = 0;
    for (long pl = membership->get_first_player(); pl != -1; pl = membership->get_next_player(pl)) {
        const s_network_session_player *player = membership->get_player(pl);
        if (player && !port_is_virtual_bot_player_id(&player->player_identifier))
            count++;
    }
    return count;
}

// Cross-play: whether a real player of this lobby plays another port's game, which does not know how to play with
// these bots (they are players with made-up addresses it can never reach): 1 yes, 0 no, -1 not known yet (the
// server is being asked; ask again on a later frame). No bots go into such a lobby.
static bool bot_sim_enabled(void);
static int lobby_has_other_port_player(const c_network_session_membership *membership)
{
    unsigned long long xuids[16];
    unsigned int n = 0;
    for (long pl = membership->get_first_player(); pl != -1 && n < 16; pl = membership->get_next_player(pl)) {
        const s_network_session_player *player = membership->get_player(pl);
        if (!player || port_is_virtual_bot_player_id(&player->player_identifier))
            continue;
        const unsigned long long xuid = membership->get_player_xuid(pl);
        if (xuid != 0)
            xuids[n++] = xuid;
    }
    // (A simulation runs offline, where nobody can be on another port and the server is never asked.)
    if (n == 0 || bot_sim_enabled())
        return 0;
    return port_live_players_other_port(xuids, n);
}

// Cross-play: the server is told how many bots the host's matchmaking lobby has, whenever that changes, so other
// ports' searches pass it by.
static void report_lobby_bots(c_network_session *session, const c_network_session_membership *membership)
{
    static unsigned char reported_id[8];
    static int reported = -1;
    s_transport_secure_identifier id;
    if (!session->get_session_id(&id))
        return;
    const int bots = count_virtual_bot_peers(membership);
    if (bots == reported && memcmp(reported_id, id.data, 8) == 0)
        return;
    memcpy(reported_id, id.data, 8);
    reported = bots;
    port_live_session_bots(id.data, (unsigned int)bots);
}

static void sync_virtual_bot_peer_properties(c_network_session *session)
{
    if (!session || !session->is_host() || !session->established())
        return;
    c_network_session_membership *membership = session->get_session_membership_for_update();
    if (!membership || !membership->has_membership())
        return;
    long host_peer_index = membership->local_peer_index();
    if (host_peer_index < 0 || !membership->is_peer_valid(host_peer_index))
        return;
    const s_network_session_peer *host_peer = membership->get_peer(host_peer_index);
    unsigned short valid_peer_mask = (unsigned short)(membership->get_peer_valid_mask() & 0xFFFFu);
    bool any_changed = false;

    for (long peer_index = membership->get_first_peer(); peer_index != -1; peer_index = membership->get_next_peer(peer_index)) {
        s_network_session_peer *peer = membership->get_peer(peer_index);
        if (!port_is_virtual_bot_address(&peer->secure_address))
            continue;

        s_network_session_peer_properties desired = peer->properties;
        desired.available_multiplayer_map_mask = host_peer->properties.available_multiplayer_map_mask;
        desired.peer_map_id = host_peer->properties.peer_map_id;
        desired.peer_map_status = host_peer->properties.peer_map_status;
        desired.peer_map_progress_percentage = host_peer->properties.peer_map_progress_percentage;
        desired.ready_hopper_identifier = host_peer->properties.ready_hopper_identifier;
        desired.game_start_error = 0;
        desired.has_hard_drive = host_peer->properties.has_hard_drive;
        desired.peer_estimated_downstream_bandwidth_bps = 0xA00000;
        desired.peer_estimated_upstream_bandwidth_bps = 0xA00000;
        desired.peer_upstream_estimate_is_reliable = false;
        desired.peer_nat_type = 1; // Open
        desired.connectivity_badness_rating = 0;
        desired.host_badness_rating = 100; // Never the best choice of host, as belt-and-suspenders
        desired.client_badness_rating = 0;
        desired.peer_connectivity.peer_to_peer_connectivity_mask = valid_peer_mask;
        desired.peer_connectivity.peer_to_peer_probed_mask = valid_peer_mask;
        desired.peer_connectivity.latency_minimum_msec = 1;
        desired.peer_connectivity.latency_estimate_msec = 1;
        desired.peer_connectivity.latency_maximum_msec = 1;
        desired.language = host_peer->properties.language;
        desired.determinism_version = host_peer->properties.determinism_version;
        desired.determinism_compatible_version = host_peer->properties.determinism_compatible_version;
        desired.flags = host_peer->properties.flags;

        if (peer->peer_connection_state != (e_network_session_peer_state)8) {
            peer->peer_connection_state = (e_network_session_peer_state)8;
            any_changed = true;
        }
        if (memcmp(&peer->properties, &desired, sizeof(desired)) != 0) {
            peer->properties = desired;
            any_changed = true;
        }
    }

    if (any_changed)
        membership->increment_update();
}

// Custom Games team games: the bots make up the numbers, so they are the ones who move to keep the sides even.
// The lobby's own team assignment (network_session_update_team_indices) only places a player once, and while the
// lobby is on a free-for-all game type every player's team is just their player number, so nothing a bot is given
// when it joins can be trusted once the host switches to a team game or changes sides. Run from the lobby idle tick:
// people stay where they chose to be, the teams in play are the ones people are on (two at least), and bots are moved,
// as few as possible, until no team in play is more than one player bigger than another.
static void balance_custom_bot_teams(c_network_session *session, const c_game_variant *variant)
{
    if (!variant || (unsigned long)variant->m_game_engine_index >= k_number_of_game_engine_types || !variant->has_teams())
        return;
    const c_network_session_membership *membership = session->get_session_membership();
    if (!membership || !membership->has_membership())
        return;
    long host_peer_index = membership->local_peer_index();
    if (host_peer_index < 0 || !membership->is_peer_valid(host_peer_index))
        return;
    long max_teams = game_engine_variant_get_maximum_team_count(
        variant, (e_map_id)membership->get_peer(host_peer_index)->properties.peer_map_id);
    if (max_teams > 8)
        max_teams = 8;
    if (max_teams < 2)
        return;

    long size[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    bool in_play[8] = { false, false, false, false, false, false, false, false };
    long bot_players[16];
    long bot_team[16];
    long bot_count = 0;
    long teams_in_play = 0;
    for (long pl = membership->get_first_player(); pl != -1; pl = membership->get_next_player(pl)) {
        const s_network_session_player *player = membership->get_player(pl);
        if (!player)
            continue;
        long team = player->player_data.host.team_index;
        if (port_is_virtual_bot_player_id(&player->player_identifier)) {
            if (bot_count < 16) {
                bot_players[bot_count] = pl;
                bot_team[bot_count] = team;
                bot_count++;
            }
            continue;
        }
        if (team < 0 || team >= max_teams)
            return; // the lobby has not placed this person yet; it will, and this runs again
        if (!in_play[team]) {
            in_play[team] = true;
            teams_in_play++;
        }
        size[team]++;
    }
    if (bot_count == 0)
        return;
    for (long team = 0; team < max_teams && teams_in_play < 2; team++) {
        if (!in_play[team]) {
            in_play[team] = true;
            teams_in_play++;
        }
    }

    bool changed = false;
    for (long b = 0; b < bot_count; b++) {
        if (bot_team[b] >= 0 && bot_team[b] < max_teams && in_play[bot_team[b]])
            size[bot_team[b]]++;
        else
            bot_team[b] = -1;
    }
    for (long b = 0; b < bot_count; b++) {
        if (bot_team[b] != -1)
            continue;
        long smallest = -1;
        for (long team = 0; team < max_teams; team++) {
            if (in_play[team] && (smallest < 0 || size[team] < size[smallest]))
                smallest = team;
        }
        bot_team[b] = smallest;
        size[smallest]++;
        changed = true;
    }
    for (long pass = 0; pass < 16; pass++) {
        long smallest = -1;
        long largest = -1; // the biggest team that has a bot to give
        for (long team = 0; team < max_teams; team++) {
            if (!in_play[team])
                continue;
            if (smallest < 0 || size[team] < size[smallest])
                smallest = team;
            bool has_bot = false;
            for (long b = 0; b < bot_count; b++)
                has_bot = has_bot || bot_team[b] == team;
            if (has_bot && (largest < 0 || size[team] > size[largest]))
                largest = team;
        }
        if (smallest < 0 || largest < 0 || size[largest] - size[smallest] <= 1)
            break;
        for (long b = bot_count - 1; b >= 0; b--) {
            if (bot_team[b] == largest) {
                bot_team[b] = smallest;
                break;
            }
        }
        size[largest]--;
        size[smallest]++;
        changed = true;
    }
    if (!changed)
        return;

    c_network_session_membership *update = session->get_session_membership_for_update();
    if (!update || !update->has_membership())
        return;
    for (long b = 0; b < bot_count; b++) {
        s_network_session_player *player = update->get_player(bot_players[b]);
        if (!player)
            continue;
        // all three: what the bot "asked for", what the lobby granted, and the team it is on
        player->player_data.client.user_selected_team_index = (signed char)bot_team[b];
        player->player_data.host.assigned_team_index = bot_team[b];
        player->player_data.host.team_index = bot_team[b];
    }
    update->increment_update();
    if (bot_log_enabled()) {
        char line[96];
        csnzprintf(line, sizeof(line), "mp-bots: teams evened (%ld %ld %ld %ld)\n", size[0], size[1], size[2], size[3]);
        bot_log(line);
    }
}

#include "mp_bots_profiles.inl"

static const int *bot_league_lineup()
{
    static int lineup[k_bot_league_size];
    static int valid = -1;
    if (valid == -1) {
        const char *server = getenv("HALO3_LIVE_SERVER");
        valid = bot_sim_enabled() && server && !strcmp(server, "off") &&
            bot_parse_lineup(getenv("HALO3_BOT_LEAGUE"), lineup);
    }
    return valid ? lineup : 0;
}

static int bot_player_persona(const s_player_identifier &pid)
{
    if (port_is_virtual_bot_player_id(&pid))
        return bot_persona_from_id(reinterpret_cast<const unsigned char *>(&pid));
    const int *lineup = bot_league_lineup();
    return lineup ? lineup[0] : -1;
}

static bool add_virtual_bot_peer(c_network_session *session, unsigned __int64 forced_party_nonce, bool assign_custom_team)
{
    if (!session || !session->is_host() || !session->established())
        return false;
    c_network_session_membership *membership = session->get_session_membership_for_update();
    if (!membership || !membership->has_membership())
        return false;
    if (membership->get_peer_count() >= 16 || membership->get_player_count() >= 16)
        return false;

    // Find a free peer slot.
    long free_peer = -1;
    for (long i = 0; i < 16; i++) {
        if (!membership->is_peer_valid(i)) {
            free_peer = i;
            break;
        }
    }
    if (free_peer < 0)
        return false;

    // Pick a unique bot_slot (1..250) not currently used by any peer in this session.
    unsigned char bot_slot = 0;
    for (unsigned char candidate = 1; candidate <= 250; candidate++) {
        bool in_use = false;
        for (long p = membership->get_first_peer(); p != -1; p = membership->get_next_peer(p)) {
            const s_transport_secure_address *addr = membership->get_peer_address(p);
            if (port_is_virtual_bot_address(addr) && addr->identifier[5] == candidate) {
                in_use = true;
                break;
            }
        }
        if (!in_use) {
            bot_slot = candidate;
            break;
        }
    }
    const int *lineup = bot_league_lineup();
    if (bot_slot == 0 || (lineup && bot_slot >= k_bot_league_size))
        return false;

    s_transport_secure_address bot_addr;
    make_virtual_bot_address(bot_slot, &bot_addr);

    unsigned __int64 join_nonce = ((unsigned __int64)0xB0754833u << 32) | ((unsigned __int64)bot_slot << 16) | (unsigned __int64)(bot_rand() & 0xFFFFu);
    unsigned __int64 party_nonce = forced_party_nonce ? forced_party_nonce : join_nonce;

    long host_peer_index = membership->local_peer_index();
    if ((unsigned long)host_peer_index >= 16 || !membership->is_peer_valid(host_peer_index))
        return false;
    const s_network_session_peer *host_peer = membership->get_peer(host_peer_index);
    const long local_player = port_bot_host_player(host_peer->user_player_indices, membership->get_player_valid_mask());
    if (assign_custom_team && local_player == -1)
        return false; // local player registration can trail the switch to Custom Games
    long peer_version = host_peer->network_version_number;

    // Note: c_network_session_membership::add_peer takes (join_nonce, party_nonce) and stores them as
    // peer->party_nonce = arg4, peer->join_nonce = arg5! Pass party_nonce first so peer->party_nonce matches.
    if (!membership->add_peer(free_peer, (e_network_session_peer_state)8, peer_version, &bot_addr, party_nonce, join_nonce))
        return false;

    int persona_idx = lineup ? lineup[bot_slot] : bot_profile_pick_persona(membership);
    const s_bot_persona &persona = k_bot_personas[persona_idx];

    s_player_identifier pid;
    make_virtual_bot_player_id(bot_slot, (unsigned char)persona_idx, &pid);
    // The reserved byte next to the persona now holds its high bits.
    reinterpret_cast<unsigned char *>(&pid)[5] = (unsigned char)(persona_idx >> 8);

    unsigned __int64 xuid = bot_profile_xuid(persona_idx); // the same in every match: its statistics follow it
    bool is_online = (session->m_session_class == _network_session_class_xbox_live);
    const s_network_session_player *host_player = local_player >= 0 ? membership->get_player(local_player) : 0;

    // Start from the host player's client configuration so all capability/permission flags match Halo 3's checks.
    s_player_configuration_from_client cfg;
    if (host_player) {
        cfg = host_player->player_data.client;
    } else {
        memset(&cfg, 0, sizeof(cfg));
        cfg.hopper_access_flags = 0xFF;
        cfg.global_statistics.valid = true;
        cfg.global_statistics.highest_skill_attained = 10;
        cfg.hopper_statistics.valid = true;
        cfg.hopper_statistics.old_displayed_skill = 10;
    }

    // Override bot-specific identity & safe capability flags.
    memset(cfg.desired_name, 0, sizeof(cfg.desired_name));
    format_bot_gamertag(cfg.desired_name, persona.name);
    cfg.xuid = xuid;
    cfg.is_silver_or_gold_live = host_player ? host_player->player_data.client.is_silver_or_gold_live : is_online;
    cfg.is_online_enabled = host_player ? host_player->player_data.client.is_online_enabled : is_online;
    cfg.is_controller_attached = true; // Must be true or pre-game thinks controller is disconnected (error 62)
    cfg.is_user_created_content_allowed = true; // (needed for custom Forge maps like New Foundry)
    cfg.is_friend_created_content_allowed = true;
    cfg.desires_veto = false; // bots never vote to veto
    cfg.desires_rematch = false;
    cfg.is_griefer = false;
    cfg.cheat_flags = 0;
    cfg.ban_flags = 0;
    cfg.experience_growth_banned = false;
    cfg.repeated_play_coefficient = 100; // a new opponent to this machine every time: a match counts in full for it
    cfg.user_selected_team_index = -1;
    bot_profile_start_statistics(&cfg); // its own rank and skill (mp_bots_profiles.inl), not the host's

    // Appearance: varied armor, colors, emblem, service tag.
    memset(&cfg.appearance, 0, sizeof(cfg.appearance));
    cfg.appearance.change_color_index[0] = (signed char)persona.primary_color;
    cfg.appearance.change_color_index[1] = (signed char)persona.secondary_color;
    cfg.appearance.change_color_index[2] = (signed char)persona.tertiary_color;
    cfg.appearance.player_model_choice = (signed char)persona.model;
    cfg.appearance.emblem_info.foreground_emblem_index = persona.emblem_fg;
    cfg.appearance.emblem_info.background_emblem_index = persona.emblem_bg;
    cfg.appearance.emblem_info.primary_color_index = (signed char)persona.primary_color;
    cfg.appearance.emblem_info.secondary_color_index = (signed char)persona.secondary_color;
    cfg.appearance.emblem_info.background_color_index = (signed char)persona.tertiary_color;
    cfg.appearance.model_permutations[persona.model][0] = persona.helmet;
    cfg.appearance.model_permutations[persona.model][1] = persona.shoulder_l;
    cfg.appearance.model_permutations[persona.model][2] = persona.shoulder_r;
    cfg.appearance.model_permutations[persona.model][3] = persona.chest;
    copy_ascii_to_wchar(cfg.appearance.service_tag, 4, persona.tag);

    long player_index = membership->find_or_add_player(
        free_peer, 0, &pid, xuid, cfg.is_silver_or_gold_live, cfg.is_online_enabled, cfg.is_user_created_content_allowed, cfg.is_friend_created_content_allowed, false);
    if (player_index < 0) {
        membership->remove_peer(free_peer);
        return false;
    }

    // Set peer name to bot gamertag as well.
    s_network_session_peer *bot_peer = membership->get_peer(free_peer);
    memcpy(bot_peer->properties.peer_name, cfg.desired_name, sizeof(bot_peer->properties.peer_name));

    membership->set_player_properties(player_index, 1, (e_controller_index)0, &cfg, 0);

    // Also set host.name & host.team_index directly so lobby UI and scoreboard show the bot's name immediately.
    s_network_session_player *player = membership->get_player(player_index);
    if (player) {
        memcpy(player->player_data.host.name, cfg.desired_name, sizeof(player->player_data.host.name));
    }

    sync_virtual_bot_peer_properties(session);

    if (bot_log_enabled()) {
        char line[128];
        csnzprintf(line, sizeof(line), "mp-bots: added %s (peer=%ld player=%ld total=%ld)\n",
            persona.name, free_peer, player_index, membership->get_player_count());
        bot_log(line);
    }
    return true;
}

static bool remove_one_virtual_bot_peer(c_network_session *session)
{
    if (!session || !session->is_host() || !session->established())
        return false;
    c_network_session_membership *membership = session->get_session_membership_for_update();
    if (!membership || !membership->has_membership())
        return false;

    // Remove the highest-indexed virtual bot peer first (LIFO feels cleanest in lobby UI).
    long target_peer = -1;
    for (long p = membership->get_first_peer(); p != -1; p = membership->get_next_peer(p)) {
        if (port_is_virtual_bot_address(&membership->get_peer(p)->secure_address))
            target_peer = p;
    }
    if (target_peer < 0)
        return false;

    membership->remove_peer(target_peer);
    sync_virtual_bot_peer_properties(session);

    if (bot_log_enabled()) {
        char line[96];
        csnzprintf(line, sizeof(line), "mp-bots: removed bot peer=%ld (remaining=%ld)\n",
            target_peer, membership->get_player_count());
        bot_log(line);
    }
    return true;
}

static void remove_all_virtual_bot_peers(c_network_session *session)
{
    while (remove_one_virtual_bot_peer(session)) {
    }
}

// Compute the desired total player count for a matchmaking hopper when backfilling with bots.
static long compute_matchmaking_target_players(const c_hopper_configuration *hopper, long human_count)
{
    if (!hopper)
        return human_count;
    long min_p = hopper->get_minimum_player_count();
    long max_p = hopper->get_maximum_player_count();
    if (min_p < 2)
        min_p = 2;
    if (max_p < min_p)
        max_p = min_p;
    if (max_p > 16)
        max_p = 16;

    // Fill to max_players for small/standard playlists (<= 8 players: Lone Wolves 6, Team Slayer 8, Doubles 4)
    // and to at least min_players (capped at 12 for smooth CPU performance on large BTB maps, or max if humans push it higher).
    long target = max_p;
    if (target > 12)
        target = (min_p > 12) ? min_p : 12;
    if (target < min_p)
        target = min_p;
    if (target < human_count)
        target = human_count;

    // Keep team counts even in team-based playlists so team picker always succeeds cleanly.
    if (hopper->is_team_based()) {
        long team_count = hopper->get_team_count();
        if (team_count >= 2 && team_count <= 8) {
            long rem = target % team_count;
            if (rem != 0) {
                if (target + (team_count - rem) <= max_p)
                    target += (team_count - rem);
                else if (target - rem >= min_p && target - rem >= human_count)
                    target -= rem;
            }
        }
    }
    return target;
}

// ============================================================================================================
// Part B: In-Game 3D Native Halo 3 Bot AI
// ============================================================================================================

struct s_bot_skill_profile {
    float aim_gain;             // 1/sec: how fast the crosshair closes on where the bot believes the target is
    float aim_turn_rate;        // radians/sec cap on turning speed
    float aim_jitter;           // radians of slow hand drift around the aim point
    float lead_accuracy;        // 0..1 how much of the weapon's projectile flight time the bot leads by
    int reaction_ticks;         // ticks between first seeing an enemy and turning/firing on them
    int track_delay_ticks;      // how old the bot's read of a moving target is: a strafe reversal fools it this long
    float strafe_chance;        // 0..1 likelihood of combat strafing
    float crouch_strafe_chance; // 0..1 likelihood of crouch-strafing
    float jump_combat_chance;   // 0..1 likelihood of combat jump-shots
    float grenade_chance;       // 0..1 grenade usage aggressiveness
    float melee_range;          // world units threshold for melee finish
    float headshot_skill;       // 0..1 how accurately bot shifts to head when shields drop
    float pickup_desire;        // 0..1 likelihood to route for power/fresh weapons
};

// Four tiers kept close together and all at experienced-player level: the weakest bot is a solid regular, the best
// is a very good player. None of them is superhuman. They only react to what is inside their view and line of
// sight, they take a human reaction time to notice an enemy (0.17..0.27s), and they aim at where the target was a
// moment ago carried forward along its movement (track_delay_ticks), so they land nearly every shot on someone
// running in a straight line and miss for a beat whenever the target reverses a strafe, the way a person does.
static const s_bot_skill_profile k_skill_profiles[4] = {
    //  gain   turn   jitter  lead  react track strafe crouch jump  nade  melee  head  pickup
    {   9.0f, 6.0f, 0.016f, 0.85f, 8,    5,   0.88f, 0.30f, 0.38f, 0.65f, 1.15f, 0.82f, 0.65f },
    {  10.5f, 6.8f, 0.013f, 0.90f, 7,    4,   0.94f, 0.44f, 0.46f, 0.76f, 1.25f, 0.89f, 0.78f },
    {  12.0f, 7.6f, 0.010f, 0.95f, 6,    4,   0.98f, 0.58f, 0.54f, 0.86f, 1.32f, 0.94f, 0.88f },
    {  13.5f, 8.5f, 0.008f, 1.00f, 5,    3,   1.00f, 0.70f, 0.62f, 0.95f, 1.38f, 0.98f, 0.95f },
};

// The hand. A person's crosshair is never dead on: it wanders, more the harder the shot (a target crossing the
// view fast, the shooter in the air, the shooter being hit), it lands a little off at the end of a swing onto
// someone new, and it follows a turning target a reaction time behind. And nobody lands nearly all their shots.
// Counted shot by shot (mp_bots_shots.inl) over three matches in December 2026, a good player firing with an enemy
// in sight near the crosshair landed 65% of his battle rifle rounds; the community's recordings from before shots
// were counted, read the same way, put the usual player at about 52%, and the bots of the time at about 55%. Each
// bot counts its own such shots and hits and loosens or steadies its hand to stay at its share (`cap`, a little
// more or less from bot to bot): about what the usual player manages, under what a good one does, never more.
// (A first setting of 38-41%, from an estimate that read a third low, made every bot miss at arm's length.)
enum { _bot_hand_rifle = 0, _bot_hand_auto = 1, _bot_hand_sniper = 2, k_bot_hand_classes = 3 };
struct s_bot_hand {
    float steady;       // radians the crosshair wanders by on someone standing still
    float track;        // seconds: wander added for each radian a second the target crosses the view at
    float air;          // radians added while the bot is off the ground
    float hurt;         // radians added just after it is hit, fading over half a second
    float settle;       // the share of a swing onto a new target that it lands off by
    float lead_slack;   // how far its lead on a moving target strays either side of exact
    int track_delay;    // ticks: how old its read of a moving target is
    float cap[k_bot_hand_classes]; // the most of its shots it lands: rifles fired a shot or a burst at a time,
                                   // automatics, sniper rifles (no measurement of people yet: a guess)
};
static const s_bot_hand k_bot_hand[4] = {
    //  steady   track    air     hurt   settle slack delay   rifle  auto  sniper
    {  0.0105f, 0.075f, 0.016f, 0.016f, 0.16f, 0.35f, 6,   { 0.47f, 0.53f, 0.30f } },
    {  0.0095f, 0.068f, 0.014f, 0.014f, 0.14f, 0.30f, 5,   { 0.50f, 0.56f, 0.32f } },
    {  0.0085f, 0.061f, 0.012f, 0.012f, 0.12f, 0.26f, 5,   { 0.53f, 0.59f, 0.34f } },
    {  0.0078f, 0.055f, 0.011f, 0.010f, 0.10f, 0.22f, 4,   { 0.56f, 0.62f, 0.36f } },
};
// (No looser than about twice its usual wander: past that a bot is seen to be aiming at nothing.)
static const float k_bot_hand_loose_min = 0.6f, k_bot_hand_loose_max = 2.2f;
// How loose bots of each tier have had to be lately to stay under their share: where a new bot starts.
static float g_bot_hand_usual[4][k_bot_hand_classes] = {
    { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f },
};

// Map waypoint graph, built automatically at the start of each match: seeded from spawn points and items, then
// grown outward over every piece of ground a player can walk, hop or drop to from there (a waypoint every couple
// of world units), plus the odd spot a live player reaches that the growing missed.
#define BOT_MAX_WAYPOINTS 4096
#define BOT_MAX_NEIGHBORS 14
#define BOT_TRACK_HISTORY 12

// Edges are one-way: neighbors[] lists the nodes a player can travel to from this one. A ledge you can drop off
// but not climb back up gets an edge in the downward direction only.
struct s_bot_waypoint {
    real_point3d pos;
    short neighbors[BOT_MAX_NEIGHBORS];
    unsigned char neighbor_count;
    unsigned char kind; // 0 = spawn, 1 = item/weapon, 2 = objective, 3 = live trail, 4 = grown from another waypoint, 5 = dead, 7 = on a big vehicle (mp_bots_terrain.inl)
    short sight;        // 0..100: how much of the rest of the map can be seen from here (a good place to watch from)
    float vantage;      // how good a position this is to hold: height over its surroundings plus sightlines
};

struct s_bot_nav_graph {
    long built_for_scenario; // pointer tag / game time check
    long last_trail_tick;
    long last_connect_tick;
    int connect_cursor;      // seeded nodes below this index have had their edges tested
    int seeded_count;        // nodes present when the graph was seeded (connected a few per tick)
    int flood_cursor;        // next waypoint to grow new waypoints from
    bool flood_done;
    float min_x, max_x, min_y, max_y, min_z, max_z; // the graph stays inside this box around the seeds
    int vantage_cursor;      // next waypoint to score as a position
    bool vantage_ready;      // sight and vantage are filled in
    short strike_from[12], strike_to[12]; // links a bot recently got stuck on (twice and the link is dropped)
    int strike_next;
    // Where a bot walked off and fell to its death this match, and which way it was going: the others do not
    // follow it (as players learn a map's bad edges by falling off them once).
    real_point3d fall_pos[16];
    float fall_dx[16], fall_dy[16];
    int fall_count;
    float bottom_z;          // nothing lower than this is ground (see nav_floor_bottom)
    int bottom_count;        // waypoint count when that was worked out
    float vantage_good;      // a vantage score in the top quarter of this map's waypoints
    float step;              // how far apart the graph is grown: 1.25 (small, tight maps) to 2.5 world units (big ones)
    int pruned_count;        // waypoint count when dead ends were last looked for
    bool surveyed;           // made by the survey of the level (mp_bots_survey.inl), not grown by probing
    bool phys_read; // the player physics (g_phys) has been read on this map
    bool portals_seen; // teleporters, lifts and man cannons put on this graph (mp_bots_lifts.inl)
    int count;
    s_bot_waypoint nodes[BOT_MAX_WAYPOINTS];
};

static s_bot_nav_graph g_nav;

// The links that take more than a walk (made by the survey, mp_bots_survey.inl): which way, what it takes, and where
// to take off and come down. A bot on one of these goes to the take-off point and jumps there on purpose.
enum {
    _nav_special_hop = 1,
    _nav_special_climb = 2,
    _nav_special_drop = 3,
    _nav_special_gap = 4,
    _nav_special_teleporter = 5,
    _nav_special_lift = 6,
    _nav_special_cannon = 7,
};
#define BOT_MAX_SPECIAL 3000
struct s_nav_special {
    short from, to;
    unsigned char kind, pad[3];
    real_point3d takeoff, land;
};
static s_nav_special g_nav_special[BOT_MAX_SPECIAL];
static int g_nav_special_count;

// Index special moves by departure. Route search and place construction ask
// about every link, so a linear scan through all jumps per link is too costly.
static int g_special_indexed = -1;
static const s_nav_special *nav_special_find(int from, int to)
{
    if (from < 0 || from >= g_nav.count || to < 0)
        return 0;
    static short head[BOT_MAX_WAYPOINTS], next[BOT_MAX_SPECIAL];
    if (g_special_indexed != g_nav_special_count) {
        memset(head, -1, sizeof(head));
        for (int i = g_nav_special_count - 1; i >= 0; --i) {
            int start = g_nav_special[i].from;
            if (start < 0 || start >= BOT_MAX_WAYPOINTS)
                continue;
            next[i] = head[start];
            head[start] = (short)i;
        }
        g_special_indexed = g_nav_special_count;
    }
    for (int i = head[from]; i >= 0; i = next[i])
        if (g_nav_special[i].to == to)
            return &g_nav_special[i];
    return 0;
}

// Map memory. A player learns a map once and knows it from then on; so do the bots. The first time a layout is
// played the graph is built as described above and written to a file in the data folder (bot_maps/). Every later
// match on that layout reads the file and the bots know the map from the first tick. What they find out while
// playing is kept too: places the graph had missed that a player turned out to stand on, edges bots fell off, and
// links and waypoints they gave up on.
//
// A layout is the map plus everything placed on it: a Forge variant is a different layout from the map it was made
// on, and so is the same variant under another game type (which decides what is put down).
static const unsigned long k_bot_map_file_magic = 0x50414D42ul; // "BMAP"
static const long k_bot_map_file_version = 3; // 3: the survey's special links after the training
// BUMP THIS whenever the way the graph is built changes (what counts as ground, a wall, a link, how positions are
// scored). Every remembered map is then learned afresh instead of being used as the old rules left it.
// 2: waypoints stand a body's width clear of walls. 3: no links down through a floor to the storey below.
static const long k_bot_map_builder_version = 11; // 11: through shield doors. 10: body clearance and traversal corridors. 9: Forge variants surveyed where they are played (maps saved from 8 on those were of the wrong place). 4: ledges up to k_bot_hop are jumped. 5: the survey (mp_bots_survey.inl). 6: pre-built maps shipped in the game (mp_bots_shipped.inl). 7: player training no longer edits a surveyed map. 8: the floor kept for walking on (mp_bots_surface.inl)
#define BOT_MAP_MAX_DOUBTS 256

// Something bots gave up on: a link they kept getting stuck on, or a waypoint they could not reach. One match of
// that may be bad luck (a vehicle parked across it). It is only left out of the remembered map for good when it
// has happened in two different matches.
struct s_bot_map_doubt {
    short from, to;   // the link from -> to; with to == -1, the waypoint `from` itself
    short matches;    // matches before this one in which it was given up on
    short this_match; // and whether it has been in this one
};

struct s_bot_map_file_header {
    unsigned long magic;
    long file_version;
    long builder_version;
    long waypoint_size, max_neighbors;
    long map_id;
    unsigned long layout;
    long engine;
    long matches; // how many matches have been played on it
    long count, seeded_count;
    float step;
    float min_x, max_x, min_y, max_y, min_z, max_z;
    float vantage_good;
    long fall_count;
    real_point3d fall_pos[16];
    float fall_dx[16], fall_dy[16];
    long doubt_count;
    s_bot_map_doubt doubts[BOT_MAP_MAX_DOUBTS];
};

struct s_bot_map_memory {
    bool active;     // there is a file name for the layout being played
    bool from_file;  // the graph in use was read from it, not built this match
    bool saved;      // it has been written at least once (this match or before)
    bool dirty;      // something has been learned since
    bool baked;      // (bake mode) the pre-built map has been written out
    const char *source; // where the graph came from, for the log
    long map_id;
    unsigned long layout;
    unsigned long terrain; // bot_map_terrain_hash
    long engine;
    long matches;
    long saved_tick;
    int shadow_count;
    int floor_misses;
    long floor_check_tick;
    bool floor_checked;
    int doubt_count;
    s_bot_map_doubt doubts[BOT_MAP_MAX_DOUBTS];
    char name[64];
};

static s_bot_map_memory g_map_memory;
static bool g_map_force_survey; // the next map build surveys the level as it stands (see nav_ensure_built)
// The waypoints as the file has them: what the graph was before anything bots gave up on in this match.
static s_bot_waypoint g_map_shadow[BOT_MAX_WAYPOINTS];

// Training. The bots are taught how a map is played by watching one player play it: the one at this machine, and
// only on a machine marked as the trainer's (the file bot_maps/trainer.txt in the data folder, or HALO3_BOT_TRAINER=1).
// Nobody else's play is recorded anywhere. What is watched, kept with the map:
//   - the links the player travels, waypoint to waypoint, and how often. Bots' routes prefer them; one the graph did
//     not have is added to it (a way the map's builder could not see that a player demonstrably takes); one walked
//     more than once is never struck out because a bot got stuck on it.
//   - whether the player was in the air on the way (a jump).
//   - how often each waypoint is passed, and how long the player stands at it.
#define BOT_TRAIN_MAX_LINKS 6000
enum {
    _bot_train_link_jumped = 1,      // the player was off the ground on the way
    _bot_train_link_lift = 8,        // confirmed upward ride between grounded endpoints
    _bot_train_link_added = 2,       // the graph did not have it: it is there because the player went that way
    _bot_train_link_bots_cannot = 4, // bots gave up on it in two matches: not put back however often it is shown
};
struct s_bot_train_link {
    short from, to;
    unsigned short uses;
    unsigned char flags;
    unsigned char lift_offset; // previously reserved, zero on ordinary links
};

// Keep the observed lift entrance relative to its waypoint without changing
// the training file layout. Two signed quarter-unit offsets, zero at the node.
static unsigned char bot_lift_offset(const real_point3d &base, const real_point3d &entry)
{
    auto encode = [](float d) {
        int v = (int)(d * 4.0f + (d < 0 ? -0.5f : 0.5f));
        return (v < -7 ? -7 : v > 7 ? 7 : v) & 15;
    };
    return (unsigned char)(encode(entry.x - base.x) | (encode(entry.y - base.y) << 4));
}

static real_point3d bot_lift_entry(real_point3d base, unsigned char offset)
{
    auto decode = [](int n) { return (n < 8 ? n : n - 16) * 0.25f; };
    base.x += decode(offset & 15);
    base.y += decode(offset >> 4);
    return base;
}

struct s_bot_training {
    long seconds; // how long the player has been watched on this layout
    long link_count;
    s_bot_train_link links[BOT_TRAIN_MAX_LINKS];
    unsigned short visits[BOT_MAX_WAYPOINTS];
    unsigned short dwell[BOT_MAX_WAYPOINTS]; // seconds stood still there
};
static s_bot_training g_training;
// How often the player has used each link of the graph, laid out like neighbors[] for the route planner (worked out
// again from g_training whenever the graph's links change).
static unsigned char g_train_use[BOT_MAX_WAYPOINTS][BOT_MAX_NEIGHBORS];
static bool g_train_use_valid = false;
struct s_bot_trainer_state {
    int node;         // the waypoint the player was last at
    long node_tick;   // and when
    int air_ticks;    // ticks in a row off the ground
    bool jumped;      // off the ground for a while since leaving it
    int still_ticks;
    int ticks;
    long last_tick;
    real_point3d last_pos;
};
static s_bot_trainer_state g_trainer;

static unsigned char g_map_file_buffer[sizeof(s_bot_map_file_header) + sizeof(g_map_shadow) + sizeof(s_bot_training) +
    sizeof(long) + sizeof(g_nav_special) + 3000000];

// What the player showed on a layout whose graph has to be built again (the rules for building it changed). It is
// kept by position, and put onto the new graph once that is built (bot_train_carry_apply).
struct s_bot_train_carry {
    bool pending;
    int count;
    real_point3d pos[BOT_MAX_WAYPOINTS];
    unsigned char kind[BOT_MAX_WAYPOINTS];
    s_bot_training training;
};
static s_bot_train_carry g_train_carry;

// A rise greater than this between two waypoints is more than one jump: the player got up there in two hops, or
// was carried. It is remembered as a way the player went, and not given to the bots as a link.
static const float k_bot_train_jump_rise = 1.0f;

static s_bot_train_link *bot_train_find_link(int from, int to)
{
    for (long i = 0; i < g_training.link_count; i++) {
        if (g_training.links[i].from == from && g_training.links[i].to == to)
            return &g_training.links[i];
    }
    return 0;
}

static bool bot_nav_bake_enabled(void);
static void bot_telemetry_note_given_up(int from, int to);
static void bot_telemetry_note_flip(const real_point3d &pos);

static void bot_map_note_given_up(int from, int to)
{
    bot_telemetry_note_given_up(from, to);
    if (!g_map_memory.active)
        return;
    // (Not about a waypoint put on the map for a big vehicle: those are not remembered, see mp_bots_terrain.inl.)
    if ((from >= 0 && from < g_nav.count && g_nav.nodes[from].kind == 7) || (to >= 0 && to < g_nav.count && g_nav.nodes[to].kind == 7))
        return;
    g_map_memory.dirty = true;
    for (int i = 0; i < g_map_memory.doubt_count; i++) {
        s_bot_map_doubt &d = g_map_memory.doubts[i];
        if (d.from == from && d.to == to) {
            d.this_match = 1;
            return;
        }
    }
    if (g_map_memory.doubt_count < BOT_MAP_MAX_DOUBTS) {
        s_bot_map_doubt &d = g_map_memory.doubts[g_map_memory.doubt_count++];
        d.from = (short)from;
        d.to = (short)to;
        d.matches = 0;
        d.this_match = 1;
    }
}

// Shared live gunfire / combat sound awareness (fair audible/radar cues so bots converge on fights).
#define BOT_MAX_ACTION_SPOTS 12
struct s_bot_action_spot {
    real_point3d pos;
    long tick;
    long since;             // when this bout of it started
    long source_player_abs;
};
// (Tables like this one come in two: `..._live` is what is written, the plain name what is read. In a bot's turn that
// is the match as the bot has it, a reaction ago: mp_bots_moment.inl.)
static s_bot_action_spot g_action_spots_live[BOT_MAX_ACTION_SPOTS];
static const s_bot_action_spot (*g_action_spots_seen)[BOT_MAX_ACTION_SPOTS] = &g_action_spots_live;
#define g_action_spots (*g_action_spots_seen)
static long g_action_scan_tick = -1;
static float g_action_last_vitality[16]; // shield + health of each player at the last scan, to tell who is being hit

#define BOT_VEH_ROUTE 32
#include "mp_bots_task.inl"
#include "mp_bots_post.inl"

// Per-player (0..15) runtime AI brain state.
// A button prompt the bot has seen (mp_bots_reflex.inl): what it is, when it was last in reach, when the bot can
// answer it.
struct s_bot_prompt { long key; long seen_tick; long ready_tick; };

// Private to this bot and this life. Nothing here goes in a saved or shipped map.
struct s_motion_progress {
    long sample_tick, last_tick, active_ticks;
    real_point3d start, sample, destination;
    float walked;
};

struct s_travel_response {
    long sidestep_until, next_scan, vehicle;
    float sidestep_yaw;
    long move_until, next_move, next_replan, exposed_until, last_contact;
    int side, move_kind;
    real_point3d step, danger, support;
    bool supported, ahead;
    long lane_check, escort_check, wait_until, next_wait;
};

#include "mp_bots_portals.inl"
struct s_bot_motion {
    s_travel_response response;
    struct s_delay {
        short from, to;
        long until;
    } delay[4];
    s_portal_history crossing;
    s_motion_progress foot, drive;
    real_point3d foothold, previous;
    bool have_foothold, have_previous;
};

struct s_bot_brain {
    s_bot_motion motion;
    long last_unit_index;
    long last_tick;
    int skill_tier; // 0..3
    int difficulty; // Bot Difficulty in Custom Games you host: 0 auto (its own tier), 1 easy .. 5 mythic

    // Smooth steady look state (no rapid sinusoidal wobble)
    float yaw;
    float pitch;
    bool angles_initialized;
    float aim_drift_yaw;
    float aim_drift_pitch;
    float aim_drift_goal_yaw;
    float aim_drift_goal_pitch;
    long aim_drift_next_tick;

    // The hand (k_bot_hand): the wander of the crosshair off the point aimed for, in units of hand_amp.
    float hand_u_yaw, hand_u_pitch;
    float hand_goal_yaw, hand_goal_pitch;
    long hand_next_tick;
    float hand_amp;                 // radians: how wide the wander is just now
    float hand_settle_yaw, hand_settle_pitch; // what is left of the error of the swing onto this target
    bool hand_settle_due;           // a new target: the swing onto it has yet to be made
    float hand_lead, hand_lead_goal; // the share of a moving target's lead it is giving just now (1: exact)

    // Combat target & memory
    long target_player_index;
    long recent_target_player_index; // last player this bot had in sight (kept after losing them)
    long target_spotted_tick;
    long open_tick;                  // no shot at him before this: he has only just come into view
    long react_ticks;                // how long this sighting takes it to answer (mp_bots_reflex.inl)
    bool enemy_was_weak;             // (for the log)
    long target_lost_tick;           // last tick any enemy was in sight
    // What the bot has seen of its target over the last few ticks (newest at track_head). Aim works from a
    // slightly old sample so the bot reacts to direction changes late, like a person.
    real_point3d track_pos[BOT_TRACK_HISTORY];
    real_vector3d track_vel[BOT_TRACK_HISTORY];
    int track_head;
    int track_count;
    real_point3d last_known_enemy_pos;
    bool has_last_known_enemy;
    bool flushed_last_known;
    float last_shield;
    float last_body;
    long hurt_react_tick;             // reaction delay before turning toward incoming damage direction
    long hurt_turn_until_tick;
    real_point3d hurt_pos;            // about where the last hit came from (the same guess the cover search uses)
    long hurt_by;                     // who that was, when it was nobody the bot could see (NONE: nobody to mind)
    long hurt_by_tick;                // when he last hit it
    bool hurt_untold;                 // not yet in its picture of the match
    bool retreat_early;               // broke off with shield to spare (mp_bots_cover.inl)
    bool retreat_load;                // stepped out of sight to load an empty gun (mp_bots_stand.inl)
    bool settle_recharge;             // stopped somewhere out of sight after a fight until its shield is back
    float retreat_exit_shield;        // shield at which this retreat is over
    float hurt_yaw;

    // Movement & navigation
    int goal_node;
    int next_node;
    long path_recalc_tick;
    int route_step_node;  // waypoint currently being walked toward on the way to a destination out of reach (-1: none)
    int route_from_node;  // the waypoint that leg of the route starts from
    // The route being followed: the next dozen waypoints of it, which one the bot is walking to, and where the
    // route was planned to. Kept from tick to tick, so the bot commits to a way instead of thinking again every
    // third of a second (which had it running back and forth between two waypoints).
    short route_nodes[12];
    short route_lanes[12]; // directed crossing selected for each incoming leg, zero for ordinary graph
    int route_len;
    int route_idx;
    int route_goal_node;
    // Simulation runs: where the bot last had ground under it and what it was doing, to explain deaths by falling.
    real_point3d last_pos;
    real_point3d ground_pos;
    long ground_tick;
    int ground_branch;
    int last_jump_reason;
    long last_jump_tick;
    long edge_stop_tick;  // when the bot last pulled up short of walking off the map
    real_point3d stuck_last_pos; // where the bot last got stuck, and how many times running it has been there
    long stuck_last_tick;
    int stuck_streak;
    long approach_route_until_tick;   // the straight way at the enemy was off a ledge: go round by the graph till then
    long approach_blocked_until_tick; // no way round either: do not look for one again till then
    long approach_check_tick;         // when the bot last noted how far off the enemy it is closing on was
    long no_route_until_tick;         // gunfire it was drawn to turned out to be somewhere with no way to it
    int cover_repicks;                // cover spots tried and found wanting in this retreat
    short cover_tried[4];             // which they were (waypoint + 1; 0 = none)
    long no_cut_until_tick;           // just got stuck: keep to the links of the graph till then, no short cuts
    int cliff_held_ticks;             // how long the bot has been kept back from a drop its way leads over
    long cliff_held_tick;             // and when it last was
    int steer_side;                   // which way round the last obstacle the bot went (+1 left, -1 right)
    int slow_ticks;                   // ticks running that it has been walking somewhere and hardly moving
    long still_tick;                  // when it last stood still on purpose (just spawned, pulled up at an edge)
    bool jump_air;                    // in the air (or about to be) from a jump of its own
    bool launched;                    // in the air because something threw it (a man cannon, a lift, a blast)
    bool jump_dir_valid;              // that jump was a running one
    float jump_dir_yaw;               // and this is the way it was going
    // A link of the route that takes a jump or a drop (g_nav_special): what it takes, where to take off and land.
    int leap_kind;                    // 0 none, else _nav_special_*
    real_point3d leap_takeoff, leap_land;
    bool leap_go;                     // at the take-off point, facing the landing: jump now
    long leap_until_tick;             // on its way over: no stopping at the edge till then
    long leap_tick;                   // when it last jumped for one
    long ledge_try_tick;              // when it last jumped for a ledge, and how high up it was standing then
    float ledge_try_z;
    long ledge_retry_tick;            // that did not get it up: no more jumping at ledges till then
    long slow_tick;
    short dbg_ground_drop, dbg_ground_known; // simulation log: the drop ahead when last on the ground
    // Simulation log: where the bot was, where it was heading and which way it pushed, each of the last 26 ticks.
    short dbg_tr_x[26], dbg_tr_y[26], dbg_tr_tx[26], dbg_tr_ty[26], dbg_tr_step[26];
    signed char dbg_tr_mx[26], dbg_tr_my[26];
    unsigned char dbg_tr_br[26];
    long steer_side_until_tick;       // and until when it keeps to that side
    // Simulation runs: what steered the bot since the last stuck check (ticks of each), to explain stuck events.
    unsigned char dbg_cliff, dbg_whisker, dbg_vault, dbg_edge, dbg_replan, dbg_retarget, dbg_scrape;
    unsigned char dbg_branch_last, dbg_branch_switch; // what moved it last tick, and how often that changed
    unsigned char dbg_stop_why; // the last guard that stopped it (1 far edge, 2 near edge, 3 a fall here, 4 sliding off, 5 unknown floor below)
    real_point3d idle_watch_pos; // where it was when it last got anywhere (see "Getting nowhere")
    long idle_watch_tick;
    int dbg_last_step;
    float approach_check_dist;
    // Walking the floor itself (mp_bots_surface.inl): the line along it to where the route leads, pulled tight round
    // corners. surf_on: the bot is walking it this tick (the ray tests for drops ahead are not needed on it).
    bool surf_on;
    long surf_tick;               // when the line was last worked out
    real_point3d surf_goal;       // where it leads
    int surf_goal_idx;            // the route's waypoint it leads to (its index in route_nodes; -1 none)
    real_point3d surf_pts[8];     // its corners in turn, the last of them surf_goal
    int surf_pt_count;
    short surf_rects[64];         // the floor's rectangles it crosses
    int surf_rect_count;
    long surf_short_until;        // the line goes no further than the next waypoint until then (further failed)
    long route_tick;      // when route_step_node was last worked out
    real_point3d stuck_check_pos;
    int stuck_travel_ticks;  // ticks spent trying to walk somewhere since the last stuck check
    long stuck_check_tick;
    real_point3d stuck_from;    // where it was a tick ago
    float stuck_walked;         // how far it has walked since the last check, there and back
    bool stuck_turned;          // it had turned round at the last check
    int stuck_escape_ticks;
    float stuck_escape_yaw;

    // Combat rhythm timers
    int strafe_dir;
    bool strafe_active;           // gated by skill.strafe_chance on each strafe beat
    long strafe_switch_tick;
    int strafe_style; // 0 = classic strafe, 1 = aggressive push-strafe, 2 = juke/crouch-strafe
    long jump_cooldown_tick;
    long gandhi_crouch_until_tick;
    long grenade_cooldown_tick;
    long nade_switch_wait_tick;   // brief pause when switching grenade slots before throwing
    long equip_cooldown_tick;     // cooldown after popping equipment
    long melee_cooldown_tick;
    long melee_since_tick;        // when the enemy came into what the bot takes for striking distance (0: not)
    long melee_seen_tick;         // the last tick they were in it
    long melee_press_tick;        // when the hand gets there
    float melee_judge;            // how the bot reads striking distance this time (1 = exactly)
    long melee_bait_until_tick;   // Hammer/Sword footsies bait-and-punish phase timer
    int melee_bait_phase;         // 0 = approach/punish, 1 = feint/backstep
    long would_break_tick;        // (simulation only) last time a bot with early breaks off would have made one
    long peek_until_tick;         // corner peek-shooting rhythm timer
    int peek_dir;                 // 0 = none, +1 = peek left, -1 = peek right
    long pp_overcharge_fired_tick;// when a charged Plasma Pistol bolt was released (for noob-combo swap)
    long charge_start_tick;       // when charging (Spartan Laser / PP) began
    long reload_cooldown_tick;
    long swap_cooldown_tick;
    long pickup_cooldown_tick;
    int burst_tick;
    long fire_burst_until_tick;       // at the edge of the weapon's range: firing until here,
    long fire_pause_until_tick;       // then nothing until here
    float usual_fight_dist;           // how far off fights have been on this map (0 until the first one)
    long pickup_scan_tick;
    bool pickup_wanted;               // a weapon or equipment/powerup lying about that is worth going over to
    bool pickup_is_equip;             // true when pickup_spot is equipment/powerup rather than a weapon
    bool pickup_is_powerup;           // true when pickup_spot is an auto-touch powerup (OS/Camo)
    float pickup_value;               // (what that one is worth: another has to beat it clearly to change the bot's mind)
    real_point3d pickup_spot;
    long pickup_since_tick;
    real_point3d pickup_ignore_spot;  // one the bot could not get to: left alone
    long pickup_ignore_until_tick;
    s_post_return post_return;
    bool flush_decided;               // has made up its mind about a grenade after the enemy who just got away

    // Tactics
    bool alive;                       // had a body last tick (for noticing deaths)
    int side;                         // team in a team game, -1 in a free-for-all (everyone then counts as "same side"
                                      // for keeping out of each other's positions, as before)
    real_point3d answered_pos;        // a fight the bot heard, went to, and found nothing to shoot at
    long answered_until_tick;         // ... and leaves alone until then
    int mode;                         // e_bot_mode, what the bot is doing this tick
    float positional;                 // 0..1 how much this bot likes to take a good position and hold it
    float lone;                       // 0..1 how much it likes to go its own way rather than the way the team is going
    long last_damage_tick;
    long last_attacker_abs;           // absolute player index of whoever last hurt the bot, NONE if unknown
    long target_commit_tick;          // when the current target was chosen (no switching for a moment after)
    real_vector3d last_known_enemy_vel;
    bool last_known_enemy_weak;       // the enemy that got away had little or no shield left: worth hunting down
    long chase_until_tick;
    int chase_stage;                  // 0: go to where they were last seen, 1: carry on the way they were heading
    real_point3d chase_pos;
    // Falling back to recharge shields
    long retreat_until_tick;          // retreating while now < this
    long retreat_started_tick;
    bool cover_nade_pending;          // owes a grenade thrown back at the pursuer on the way out
    real_point3d threat_pos;          // where the danger is (what the cover has to block)
    real_point3d cover_pos;
    int cover_node;
    bool has_cover;
    bool cover_crouch;                // low-wall/crate cover that requires crouching to break LOS
    long cover_arrival_tick;          // first arrival at the current local spot, or -1
    long cover_check_tick;
    // Holding a position
    bool hold_on_arrival;             // the roaming destination is a spot to hold once reached
    int hold_node;
    long hold_until_tick;
    float watch_yaw;
    long watch_next_tick;
    real_point3d hold_spot;           // where to stand around the held waypoint (shifts every few seconds)
    int fight_spot_node;              // higher ground nearby the bot is moving to mid-fight (-1: none)
    long overlook_check_tick;
    long fight_spot_check_tick;
    long fight_spot_since_tick;       // when the bot set off for the spot it is heading up to
    float last_known_enemy_shield;    // how much shield the enemy being fought had when last seen
    long hold_shift_tick;
    // Grenades and other things about to explode nearby
    long hazard_object;
    long hazard_seen_tick;
    long hazard_notice_ticks;        // how long that grenade takes it to notice
    s_bot_prompt prompt;             // the action prompt in reach (mp_bots_reflex.inl)
    long empty_since_tick, empty_ready_tick; // its gun ran dry then, and it answers that then
    // Motion tracker
    long radar_next_read_tick;        // when the bot next glances at its motion tracker
    long radar_player;                // whose dot the bot is minding (NONE: nobody's)
    long radar_first_tick;            // when it first noticed that dot
    long radar_seen_tick;             // when a glance last showed it
    real_point3d radar_pos;           // where the dot was then (the tracker gives no height: the bot's own is used)
    int radar_level;                  // 0: taken to be on the bot's own floor, 1: looked and nobody there, so above or below
    int radar_clear_looks;            // glances in a row with the dot's spot in plain view and nobody on it
    int radar_node;                   // the waypoint to go and look from (-1: none)
    bool radar_face;                  // no wall right in front of the bot that way: worth turning to look
    bool radar_logged;
    bool radar_hunting;               // has set off to find whoever the dot is
    long radar_ignore_player;         // a dot the bot went looking for and gave up on
    long radar_ignore_until_tick;
    real_point3d radar_ignore_pos;    // ... and where: other dots at that spot are left alone too (a team stands together)
    int radar_giveups;                // dots given up on in a row with no enemy seen in between (each is left longer)
    // The objective
    s_bot_task task;
    long task_tick;                   // when it is next thought about
    bool task_carrying;               // had a flag, bomb or ball in hand when it last was
    real_point3d task_spot;           // standing in an area: where in it (shifts every few seconds)
    long task_spot_tick;
    // Vehicles (mp_bots_vehicles.inl)
    long veh_want;                    // on foot: the vehicle it is walking to, or NONE
    long veh_seat_unit;               // ... the unit the seat is on (the vehicle, or a turret fixed to it)
    short veh_seat;                   // ... and which seat
    unsigned char veh_role;           // ... and what that seat is (driver, gunner, passenger)
    long veh_want_tick;
    long veh_think_tick;              // when it next looks for one
    long veh_door_tick;               // since when it has stood at the seat without being let in
    float veh_near;                   // the nearest it has got to it, and when it last got nearer
    long veh_near_tick;
    long veh_shun;                    // a vehicle it has given up on, or just got out of
    long veh_shun_until_tick;
    long veh_flip;                    // one that went over with the bot in it: to be put back on its wheels
    long veh_flip_until_tick;
    long veh_ahead_tick;              // driving: when it next looks whether the waypoint after next can be steered for
    long veh_in;                      // the vehicle it is in, or NONE
    long veh_in_tick;
    long veh_known_tick;              // when what it is in was last found among the vehicles on the map
    int veh_leave;                    // getting out: why (0 not getting out)
    long veh_leave_tick;
    long veh_alone_tick;              // riding: when there was last a driver, or one on the way
    short veh_route[BOT_VEH_ROUTE];   // driving: the waypoints to pass
    int veh_route_count, veh_route_at;
    bool veh_route_complete;          // the route reaches the goal (not just as near as a vehicle gets)
    long veh_route_tick;              // when it is next worked out
    long veh_route_made_tick;         // when it was last worked out
    long veh_probe_tick;              // the ground ahead: when it is next looked at
    float veh_probe_limit;            // ... and the speed it allows
    real_point3d veh_route_goal;
    int veh_goal_node;                // nothing else to go to: the waypoint it is driving to
    long veh_goal_tick;
    real_point3d veh_stuck_pos;
    long veh_stuck_tick, veh_stuck_last_tick;
    int veh_stuck_count;
    int veh_stuck_reverse;            // backing off something it ran into (not a turn in the road)
    long veh_reverse_until_tick;
    int veh_orbit;                    // which way round it circles an enemy: 1 or -1
    long veh_orbit_tick, veh_side_tick, veh_clear_tick;
    bool veh_clear;                   // nothing between the vehicle and the enemy at ground level
    int veh_air_state;                // flying vehicles: 0 takeoff, 1 cruise, 2 strafe, 3 pullup
    long veh_air_tick;                // flying state transition / pullup end tick
    real_point3d veh_air_goal;        // aerial patrol point
    long veh_air_goal_tick;           // when to pick a fresh aerial patrol point
    long veh_sec_cd_tick;             // secondary weapon cooldown (fuel-rod / rockets)
    long veh_human_wait_tick;         // when driver started waiting for an approaching human teammate
    long veh_board_start_tick;        // when bot started clinging to a boarding seat
    int veh_board_grenades;           // total grenades held when boarding began
    // Sizing up the enemy (mp_bots_threat.inl)
    float target_danger, target_value; // the one it is shooting at: what he can do to the bot, what stopping him is worth
    float target_relevance;            // and what fighting him does for winning (mp_bots_game.inl)
    int focus;                         // what it is putting first for now: the objective or the fight (mp_bots_game.inl)
    int focus_why;
    long focus_until_tick;             // ... decided until then, unless something forces a rethink
    long focus_hurt_tick;              // the hit it last rethought over
    real_point3d guard_alert_pos;      // guarding: where the side last saw the attack coming from, as the bot set up for it
    bool guard_alert;
    bool hunt_cutting_off;             // hunting a carrier: heading them off on the way to their goal
    long unreach_last_tick;
    float unreach_gap;
    // A failed approach applies to the reported position, not the player's next life.
    long hunt_blocked_until, hunt_blocked_unit;
    real_point3d hunt_blocked_at;
    int route_state;                   // last route planned: 1 to the target, 2 to the nearest reachable point, 3 none,
                                       // 4 to the nearest reachable point, which is inside the objective's area
    long big_tick;                    // when it last had in view an enemy vehicle it can do little to
    long big_vehicle;                 // ... which vehicle
    int big_kind;                     // ... what sort (light, heavy, in the air)
    float big_danger, big_speed, big_dist;
    real_point3d big_pos;
    long hide_until_tick;             // in cover from it: shields coming back does not end that
    long rush_tick;                   // when it last set off to board it
    // What it has decided to do between fights (mp_bots_plan.inl)
    int plan_kind;
    int plan_player;                  // the enemy it is about (-1 none)
    int plan_mate;                    // the teammate whose fight it is going to (-1 none)
    real_point3d plan_pos;            // where it leads
    long plan_pos_tick;               // when what that rests on was seen
    int plan_node;                    // the waypoint picked for it (-1: plan_pos as it is)
    int plan_stage;
    long plan_since, plan_review_tick, plan_think_tick;
    float plan_best_dist;             // the nearest it has got, and when it last got nearer
    long plan_progress_tick;
    int plan_failed_kind;             // the last plan that came to nothing, where, and until when that counts
    real_point3d plan_failed_pos;
    long plan_failed_until;
    // Map control & coordinated teamplay (mp_bots_control.inl)
    short control_pad_idx;            // power pad this bot is rotating to / contesting (-1 none)
    long spawn_tick;                  // when this life started (for anti-trickle regrouping)
    long wake_tick;                   // when its hands are on the stick
    long regroup_until_tick;          // brief staging pause waiting for trailing teammate
    long regroup_cd_tick;             // cooldown so regroup never stalls repeatedly
    real_point3d regroup_pos;         // offset staging spot while regrouping
    short lane_node;                  // lateral Left/Right wing waypoint for wide pushes (-1 none)
    long lane_until_tick;             // brief commitment to the wing waypoint
    // Objective craft state (mp_bots_obj.inl)
    long juggle_drop_tick;            // pending tick to release CTF flag mid-juggle jump (0 none)
    long juggle_next_tick;            // cooldown before next CTF juggle jump
    long juggle_regrab_until;         // urgent self-regrab window after tossing own CTF flag
    long oddball_drop_until;          // duel window after dropping Oddball skull to fight with gun
    // Waypoints it could not get to from where it was (mp_bots_plan.inl)
    short unreach_node[8];
    long unreach_until[8];
    int unreach_next;
    long overunder_tick;              // since when the waypoint it is walking to has been right over or under it
    int stuck_last_step;              // the waypoint it was making for when it last got stuck, and when
    long stuck_last_step_tick;
    // Simulation log
    real_point3d tele_last_pos;
    float tele_distance;
    long tele_next_tick;
    struct {
        bool active, sampled;
        long start, retries, from, step, start_intent, intent, branch, layers;
        real_point3d origin, target;
        float distance;
    } travel_trace;
};

static s_bot_brain g_brains[16];

enum e_bot_mode { _bot_mode_roam = 0, _bot_mode_engage, _bot_mode_chase, _bot_mode_retreat, _bot_mode_hold };
static const char *const k_bot_mode_names[] = { "roam", "engage", "chase", "retreat", "hold" };

// Why a bot jumped (simulation log).
enum e_bot_jump_reason { _bot_jump_vault = 1, _bot_jump_evade, _bot_jump_grenade, _bot_jump_close_fight,
    _bot_jump_idle, _bot_jump_unstick, _bot_jump_ledge, _bot_jump_bump };

// Solid world collision flags: BSP structure + instanced geometry + Forge crates + scenery + machines + vehicles,
// ignoring bipeds, weapons, and projectiles.
// (What a player's feet and shoulders meet, not what a bullet meets: the game's k_collision_test_default, 0x6809,
// leaves out surfaces that are invisible or two-sided, which bullets pass and players do not. A grating to walk
// on, the invisible ramp over a flight of steps and the invisible wall at the edge of a map are all of that kind;
// without them a bot sees holes in the floor and runs into walls that are not there. 0x809 is what the game tests
// the ground under a biped with.)
static const s_collision_test_flags k_bot_world_solid_flags = { 0x0809u, 0x2985u };

// ---- 3D math helpers ----

static float vec_dist_sq(const real_point3d &a, const real_point3d &b)
{
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    return dx * dx + dy * dy + dz * dz;
}

static float vec_dist(const real_point3d &a, const real_point3d &b)
{
    return sqrtf(vec_dist_sq(a, b));
}

static float vec_dist_2d(const real_point3d &a, const real_point3d &b)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    return sqrtf(dx * dx + dy * dy);
}

static float wrap_yaw(float a)
{
    while (a < 0.0f) a += k_two_pi;
    while (a >= k_two_pi) a -= k_two_pi;
    return a;
}

static float angle_diff(float from, float to)
{
    float d = to - from;
    while (d > k_pi) d -= k_two_pi;
    while (d < -k_pi) d += k_two_pi;
    return d;
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static bool bot_has_los(const real_point3d &from, const real_point3d &to, long ignore_a, long ignore_b)
{
    real_vector3d delta;
    delta.i = to.x - from.x;
    delta.j = to.y - from.y;
    delta.k = to.z - from.z;
    collision_result hit;
    memset(&hit, 0, sizeof(hit));
    return !collision_test_vector(k_perception_collision_flags, false, &from, &delta, ignore_a, ignore_b, NONE, &hit);
}

// How level the surface a ray hit is: 1 flat, 0 a wall. Ground steeper than a player can stand on (about 45
// degrees: the rocks and sloping rim round the outside of a map) slides them down it, and is not somewhere to walk
// or to land. (A surface that reports no direction counts as level.)
static const float k_bot_steep = 0.72f;

static const float k_bot_slip = 0.819f; // 35 degrees, the game's own limit for those (k_minimum_slip_surface_slope)

static float bot_hit_levelness(const collision_result &hit)
{
    float i = hit.plane.n.i, j = hit.plane.n.j, k = hit.plane.n.k;
    float len2 = i * i + j * j + k * k;
    if (len2 < 0.8f || len2 > 1.25f)
        return 1.0f;
    // What the level's makers marked as a surface to slide off (the game slides a player down one of those from
    // 35 degrees) is no floor at all.
    if ((hit.flags & (1 << 6)) != 0 && fabsf(k) < k_bot_slip)
        return 0.0f;
    return fabsf(k);
}

// Things a player on foot walks straight through although shots and rays stop at them: an energy shield door. The
// game's physics says which they are: every part of the thing is a volume, not a body, and the volume leaves people on
// foot alone. (A grav lift or a man cannon is a volume too, but one that throws them: mp_bots_lifts.inl.)
static bool bot_object_walk_through(long object_index)
{
    static struct { long definition; bool through; } s_known[16];
    static int s_next;
    static long s_scenario;
    const long scenario = (long)(size_t)global_scenario;
    if (s_scenario != scenario) {
        s_scenario = scenario;
        for (auto &k : s_known)
            k.definition = NONE;
    }
    const object_datum *obj = object_index == NONE ? 0 :
        (const object_datum *)object_try_and_get_unsafe_and_verify_type(object_index, _object_mask_all);
    if (!obj || obj->definition_index == NONE)
        return false;
    for (const auto &k : s_known) {
        if (k.definition == obj->definition_index)
            return k.through;
    }
    bool through = false;
    const _object_definition *odef = (const _object_definition *)tag_get('obje', obj->definition_index);
    const s_model_definition *mdef = (odef && odef->model.index != NONE) ?
        (const s_model_definition *)tag_get('hlmt', odef->model.index) : 0;
    const s_physics_model_definition *phmo = (mdef && mdef->physics_model_index != NONE) ?
        (const s_physics_model_definition *)tag_get('phmo', mdef->physics_model_index) : 0;
    if (phmo && phmo->materials.count() > 0 && phmo->materials.address && phmo->phantom_types.count > 0 &&
        phmo->phantom_types.address)
    {
        const auto *parts = (const s_physics_model_material *)phmo->materials.address;
        const auto *types = (const s_physics_model_phantom_type *)phmo->phantom_types.address;
        through = true;
        for (long i = 0; i < phmo->materials.count() && through; i++) {
            const long type = parts[i].phantom_type_block_index;
            // (Bit 5 and up: the kinds of object the volume ignores, bipeds first.)
            through = type >= 0 && type < phmo->phantom_types.count && (types[type].flags & (1ul << 5)) != 0;
        }
    }
    s_known[s_next].definition = obj->definition_index;
    s_known[s_next].through = through;
    s_next = (s_next + 1) % 16;
    return through;
}

// While one of these is about, the rays below are asked where a body can walk, and go through a shield door as it
// does. Without one they are asked what is in sight or in the way of a shot, and stop at it.
static bool g_rays_walk = false;
struct s_walk_rays {
    bool was;
    explicit s_walk_rays(bool on = true) : was(g_rays_walk) { g_rays_walk = on; }
    ~s_walk_rays() { g_rays_walk = was; }
    s_walk_rays(const s_walk_rays &) = delete;
    s_walk_rays &operator=(const s_walk_rays &) = delete;
};

static bool bot_ray_world(s_collision_test_flags flags, const real_point3d &from, const real_vector3d &delta,
    long ignore_unit, collision_result &hit)
{
    memset(&hit, 0, sizeof(hit));
    if (!collision_test_vector(flags, false, &from, &delta, ignore_unit, NONE, NONE, &hit))
        return false;
    if (!g_rays_walk || hit.type != _collision_result_object || !bot_object_walk_through(hit.object_index))
        return true;
    const long door = hit.object_index;
    memset(&hit, 0, sizeof(hit));
    return collision_test_vector(flags, false, &from, &delta, ignore_unit, door, NONE, &hit);
}

static bool bot_ray_solid(const real_point3d &from, const real_vector3d &delta, long ignore_unit, float *out_t,
    float *out_level = 0, real_vector3d *normal = nullptr)
{
    collision_result hit;
    if (bot_ray_world(k_bot_world_solid_flags, from, delta, ignore_unit, hit)) {
        if (out_t)
            *out_t = hit.t;
        if (out_level)
            *out_level = bot_hit_levelness(hit);
        if (normal)
            *normal = hit.plane.n;
        return true;
    }
    return false;
}

// The map itself for building the waypoint graph: level geometry, Forge pieces, scenery and machines, but not
// vehicles (they drive away, and a Warthog parked on a route at the start of a match must not close it for good).
static const s_collision_test_flags k_bot_world_static_flags = { 0x0809u, 0x2981u };

static long g_static_rays; // how many have been cast (the graph builder spends a fixed number a tick)
// Set while a big vehicle is being put on the map (mp_bots_terrain.inl): the map's own tests then see vehicles too.
static bool g_nav_solid_vehicles = false;

static bool bot_ray_static(const real_point3d &from, const real_vector3d &delta, float *out_t, float *out_level = 0)
{
    g_static_rays++;
    collision_result hit;
    if (bot_ray_world(g_nav_solid_vehicles ? k_bot_world_solid_flags : k_bot_world_static_flags, from, delta, NONE, hit)) {
        if (out_t)
            *out_t = hit.t;
        if (out_level)
            *out_level = bot_hit_levelness(hit);
        return true;
    }
    return false;
}

// Test the world BSP at the body's radius, then sample across the diameter
// for placed scenery and Forge pieces which the BSP-only sphere query omits.
static bool nav_body_blocked(const real_point3d &p, float radius)
{
    ++g_static_rays;
    if (collision_test_sphere(k_bot_world_static_flags, &p, radius, NONE, NONE))
        return true;
    const float diameter = 2.f * radius;
    return bot_ray_static({p.x - radius, p.y, p.z}, {diameter, 0.f, 0.f}, nullptr) ||
        bot_ray_static({p.x, p.y - radius, p.z}, {0.f, diameter, 0.f}, nullptr) ||
        bot_ray_static({p.x, p.y, p.z - radius}, {0.f, 0.f, diameter}, nullptr);
}

static void record_action_spot(const real_point3d &pos, long tick, long source_abs)
{
    // Merge into an existing nearby spot if within 4.5 world units.
    int oldest_idx = 0;
    long oldest_tick = g_action_spots_live[0].tick;
    for (int i = 0; i < BOT_MAX_ACTION_SPOTS; i++) {
        if (g_action_spots_live[i].tick > 0 && tick - g_action_spots_live[i].tick < 180 &&
            vec_dist_sq(g_action_spots_live[i].pos, pos) < 20.25f)
        {
            g_action_spots_live[i].pos = pos;
            if (tick - g_action_spots_live[i].tick > 30)
                g_action_spots_live[i].since = tick;
            g_action_spots_live[i].tick = tick;
            g_action_spots_live[i].source_player_abs = source_abs;
            return;
        }
        if (g_action_spots_live[i].tick < oldest_tick) {
            oldest_tick = g_action_spots_live[i].tick;
            oldest_idx = i;
        }
    }
    g_action_spots_live[oldest_idx].pos = pos;
    g_action_spots_live[oldest_idx].tick = g_action_spots_live[oldest_idx].since = tick;
    g_action_spots_live[oldest_idx].source_player_abs = source_abs;
}

static void update_live_action_spots(long now_tick)
{
    if (now_tick == g_action_scan_tick)
        return;
    if (now_tick < g_action_scan_tick)
        memset(g_action_spots_live, 0, sizeof(g_action_spots_live));
    g_action_scan_tick = now_tick;
    if ((now_tick & 3) != 0) // scan at ~7.5 Hz
        return;

    s_data_array *players = tls_player_data();
    if (!players || !players->data)
        return;
    c_data_iterator<player_datum> it;
    it.begin(players);
    while (it.next()) {
        player_datum *pl = it.get_datum();
        if (!pl || (pl->flags & 2) != 0 || pl->unit_index == NONE)
            continue;
        unit_datum *u = (unit_datum *)object_try_and_get_unsafe_and_verify_type(pl->unit_index, _object_mask_unit);
        if (!u)
            continue;
        // A fight that can be heard: active firearm gunfire (never silent melee swings or hidden vitality drops).
        long abs_index = it.get_index() & 0xFFFF;
        if (u->unit.primary_trigger > 0.15f) {
            signed char ws = u->unit.current_weapon_set.weapon_indices[0];
            long w_idx = (ws >= 0 && ws < 4) ? u->unit.weapon_object_indices[ws] : NONE;
            if (w_idx != NONE && !weapon_is_melee_only(w_idx))
                record_action_spot(u->object.relative_position, now_tick, abs_index);
        }
    }
}

// `been_there`: a place the bot has already gone to look at and found nothing to shoot (0: none). Fights heard from
// around there are left alone. Occluded gunfire is attenuated by walls and resolved to room-level bearing.
static bool find_nearest_action_spot(const real_point3d &my_pos, long my_abs, long now_tick, float max_dist,
    const real_point3d *been_there, real_point3d *out_pos)
{
    float best_score = 1e30f;
    bool found = false;
    real_point3d ear = { my_pos.x, my_pos.y, my_pos.z + 0.55f };
    for (int i = 0; i < BOT_MAX_ACTION_SPOTS; i++) {
        long age = now_tick - g_action_spots[i].tick;
        if (g_action_spots[i].tick <= 0 || age < 0 || age > 180) // 6s decay
            continue;
        if (g_action_spots[i].source_player_abs == my_abs)
            continue;
        const real_point3d &sp = g_action_spots[i].pos;
        float d = vec_dist(my_pos, sp);
        if (d < 2.2f || d > max_dist)
            continue;
        if (been_there && vec_dist_sq(*been_there, sp) < 9.0f * 9.0f)
            continue;
        // Fair acoustic attenuation: gunfire behind solid walls carries ~58% as far and carries slight room uncertainty.
        real_vector3d to_s = { sp.x - ear.x, sp.y - ear.y, (sp.z + 0.5f) - ear.z };
        bool occluded = bot_ray_static(ear, to_s, 0);
        if (occluded && d > max_dist * 0.58f)
            continue;
        float score = d * (occluded ? 1.25f : 1.0f) + (float)age * 0.08f;
        if (score < best_score) {
            best_score = score;
            *out_pos = sp;
            found = true;
        }
    }
    return found;
}

static bool bot_sim_enabled(void);
static bool bot_tele_on(void);
static void bot_tele_out(const char *line);
static int g_record_epoch;
static void journey_reset_match();
#include "mp_bots_reliability.inl"

static void diag_graph_update(int node, int dest, int added);
static void nav_add_edge(int a, int b)
{
    if (a == b || a < 0 || b < 0 || a >= g_nav.count || b >= g_nav.count)
        return;
    s_bot_waypoint &na = g_nav.nodes[a];
    for (int i = 0; i < na.neighbor_count; i++) {
        if (na.neighbors[i] == b)
            return;
    }
    g_train_use_valid = false;
    if (na.neighbor_count < BOT_MAX_NEIGHBORS) {
        na.neighbors[na.neighbor_count++] = (short)b;
        diag_graph_update(a, b, 1);
        return;
    }
    // Full: the new link takes the place of the longest one if it is shorter (the far end of a long link can
    // still be reached by way of the nearer waypoints).
    int longest = -1;
    float longest_d2 = vec_dist_sq(na.pos, g_nav.nodes[b].pos);
    for (int i = 0; i < na.neighbor_count; i++) {
        float d2 = vec_dist_sq(na.pos, g_nav.nodes[na.neighbors[i]].pos);
        if (d2 > longest_d2) {
            longest_d2 = d2;
            longest = i;
        }
    }
    if (longest >= 0) {
        na.neighbors[longest] = (short)b;
        diag_graph_update(a, b, 2);
    }
}

// The highest step a player gets up with a jump, crouching in the air to clear the edge (as the bots do: see
// _bot_jump_ledge). Playtests showed players jumping onto ledges 0.76-0.80 high (Cold Storage's and Epitaph's upper
// walkways) that an older limit of 0.72 refused, so the bots' map could drop off those walkways but never get back up.
static const float k_bot_hop = 0.86f;

// Given the floor heights read along a straight line, can a player travel it (in the given direction)? Each step
// may rise by a walkable slope, or by a hop no higher than a jump (at most two hops per edge, counting the things
// in the way that have to be jumped over); drops are fine up to a long fall.
static bool nav_profile_passable(const float *floor_z, int n, bool reverse, float walk_rise, int hops)
{
    for (int i = 1; i < n; i++) {
        float from = reverse ? floor_z[n - i] : floor_z[i - 1];
        float to = reverse ? floor_z[n - 1 - i] : floor_z[i];
        float rise = to - from;
        if (rise < -3.5f)
            return false;
        if (rise > walk_rise) {
            if (rise > k_bot_hop || ++hops > 2)
                return false;
        }
    }
    return hops <= 2;
}

// Why candidate waypoints and links were turned down while the graph grew (written to the log when it is done).
static int g_nav_why[8]; // 0 outside box, 1 no ground, 2 covered, 3 no headroom, 4 wall, 5 gap in floor, 6 too steep, 7 kept

// Is the way between two points clear at body width?
#include "mp_bots_bounds.inl"

static bool nav_segment_clear(const real_point3d &from, const real_point3d &to, float sx, float sy)
{
    real_vector3d ray = { to.x - from.x, to.y - from.y, to.z - from.z };
    real_point3d l = { from.x + sx, from.y + sy, from.z };
    real_point3d r = { from.x - sx, from.y - sy, from.z };
    return !bot_ray_static(from, ray, 0) && !bot_ray_static(l, ray, 0) && !bot_ray_static(r, ray, 0);
}

// Moves a spot a player could stand on away from whatever is within a body's width of it at the waist (a wall, a
// pillar, a railing), so that it is somewhere a player's middle can actually be: a player cannot walk with their
// centre against a wall. Waypoints left against walls have links that look blocked (the line between two of them
// runs inside the wall's width) where a player walks past freely. Between two walls closer together than that, the
// spot ends up between them. False when moving it took it off the ground it was on.
static const float k_bot_body_clear = 0.30f;

static bool nav_stand_clear(real_point3d *c)
{
    for (int pass = 0; pass < 2; pass++) {
        real_point3d waist = { c->x, c->y, c->z + 0.48f };
        float px = 0.0f, py = 0.0f, deepest = 0.0f;
        for (int d = 0; d < 8; d++) {
            float ang = (float)d * (k_two_pi / 8.0f);
            float cx = cosf(ang), cy = sinf(ang);
            real_vector3d out = { cx * k_bot_body_clear, cy * k_bot_body_clear, 0.0f };
            float t = 1.0f;
            if (!bot_ray_static(waist, out, &t))
                continue;
            float push = (1.0f - t) * k_bot_body_clear + 0.02f;
            px -= cx * push;
            py -= cy * push;
            if (push > deepest)
                deepest = push;
        }
        if (deepest <= 0.0f)
            return true;
        // (Several rays find the same wall: together they may not push further than a corner would need.)
        float len = sqrtf(px * px + py * py), most = deepest * 1.42f;
        if (len > most) {
            px *= most / len;
            py *= most / len;
        }
        if (len < 0.01f)
            return true; // held between two walls
        c->x += px;
        c->y += py;
        real_point3d from = { c->x, c->y, c->z + 0.5f };
        real_vector3d down = { 0.0f, 0.0f, -1.1f };
        float hit_t = 1.0f, level = 1.0f;
        if (!bot_ray_static(from, down, &hit_t, &level) || level < k_bot_steep)
            return false;
        c->z = from.z - 1.1f * hit_t;
    }
    return true;
}

// Why the last link tested was turned down, and how many steps along it (for the report on links a player has
// walked that this test refuses): 0 it was not, 1 out of range, 5 no floor under it, 44 another floor between the
// line and the far waypoint, 41 something in the way that cannot be jumped, 42 a third thing to jump, 43 no room over a step, 6 too high or too steep to climb,
// 45 it crosses the edge of the map.
static int g_nav_edge_why;
static int g_nav_edge_at;

// Tests the straight line between two waypoints and reports, separately for each direction, whether a player can
// travel it. The line is followed along the ground a short step at a time, as a player walking it would go: over
// the brow of a ramp, up and down steps, off ledges. There must be floor under all of it, and each step must be
// clear at body width, or have only something low enough to jump in the way (a railing, a kerb). The floor heights
// then decide direction: walking off a ledge is allowed, walking up a wall too tall to jump is not.
static void nav_test_edge(int a, int b, bool *a_to_b, bool *b_to_a)
{
    *a_to_b = false;
    *b_to_a = false;
    g_nav_edge_why = 1; // out of range, until it gets further
    g_nav_edge_at = 0;
    const real_point3d &na = g_nav.nodes[a].pos;
    const real_point3d &nb = g_nav.nodes[b].pos;
    float d2 = vec_dist_sq(na, nb);
    // Waypoints up to 6 world units apart.
    if (d2 > 36.0f || d2 < 0.25f || fabsf(na.z - nb.z) > 3.0f)
        return;
    float dx = nb.x - na.x, dy = nb.y - na.y;
    float hlen = sqrtf(dx * dx + dy * dy);
    if (hlen < 0.3f)
        return; // one above the other
    float sx = (-dy / hlen) * 0.24f;
    float sy = (dx / hlen) * 0.24f;

    int steps = (int)(hlen / 0.45f) + 1;
    if (steps > 16) steps = 16;
    float seg = hlen / (float)steps;
    float walk_rise = seg * 0.75f + 0.08f;

    // The floor along the line, each reading taken from a jump's height above the one before, so the line follows
    // the surface a player would be on and not a floor above or below it.
    float floor_z[18];
    floor_z[0] = na.z;
    for (int i = 1; i < steps; i++) {
        float t = (float)i / (float)steps;
        real_point3d from = { na.x + dx * t, na.y + dy * t, floor_z[i - 1] + 0.80f };
        real_vector3d down = { 0.0f, 0.0f, -4.4f };
        float hit_t = 1.0f;
        if (!bot_ray_static(from, down, &hit_t)) {
            g_nav_why[5]++;
            g_nav_edge_why = 5;
            g_nav_edge_at = i;
            return; // no floor under the line: a pit or the edge of the map
        }
        floor_z[i] = from.z - 4.4f * hit_t;
    }
    // The far end. Coming along the line, the floor found at the far waypoint has to be the one that waypoint is
    // on. If there is another floor above it there, the waypoint is on the storey below and the line does not lead
    // to it: it ends on the floor above, and a link down "through" that floor is one no player can take.
    {
        real_point3d from = { nb.x, nb.y, floor_z[steps - 1] + 0.80f };
        real_vector3d down = { 0.0f, 0.0f, -4.4f };
        float hit_t = 1.0f;
        if (bot_ray_static(from, down, &hit_t) && from.z - 4.4f * hit_t > nb.z + 0.35f) {
            g_nav_why[5]++;
            g_nav_edge_why = 44;
            g_nav_edge_at = steps;
            return;
        }
    }
    floor_z[steps] = nb.z;

    // Not across the edge of the map (a kill zone, or a barrier nothing shows: see mp_bots_bounds.inl).
    for (int i = 1; i <= steps; i += 2) {
        float t = (float)i / (float)steps;
        real_point3d at = { na.x + dx * t, na.y + dy * t, floor_z[i] };
        if (bot_out_of_bounds(at)) {
            g_nav_why[0]++;
            g_nav_edge_why = 45;
            g_nav_edge_at = i;
            return;
        }
    }

    // Room to get through each step of it.
    int obstacle_hops = 0;
    for (int i = 0; i < steps; i++) {
        float t0 = (float)i / (float)steps, t1 = (float)(i + 1) / (float)steps;
        float z0 = floor_z[i], z1 = floor_z[i + 1];
        real_point3d p0 = { na.x + dx * t0, na.y + dy * t0, z0 };
        real_point3d p1 = { na.x + dx * t1, na.y + dy * t1, z1 };
        if (fabsf(z1 - z0) <= walk_rise) {
            // Level or sloping ground: clear at the waist and at the head.
            real_point3d w0 = { p0.x, p0.y, z0 + 0.48f }, w1 = { p1.x, p1.y, z1 + 0.48f };
            real_point3d h0 = { p0.x, p0.y, z0 + 0.68f };
            real_vector3d head = { p1.x - p0.x, p1.y - p0.y, z1 - z0 };
            if (nav_segment_clear(w0, w1, sx, sy) && !bot_ray_static(h0, head, 0))
                continue;
            // Something in the way. If it is clear a little higher it can be jumped.
            real_point3d j0 = { p0.x, p0.y, z0 + 0.88f }, j1 = { p1.x, p1.y, z1 + 0.88f };
            bool over = nav_segment_clear(j0, j1, sx, sy);
            if (!over || ++obstacle_hops > 2) {
                g_nav_why[4]++;
                g_nav_edge_why = over ? 42 : 41;
                g_nav_edge_at = i;
                return;
            }
        } else {
            // A step up or a drop: clear across the top of it.
            float top = (z0 > z1 ? z0 : z1) + 0.48f;
            real_point3d w0 = { p0.x, p0.y, top }, w1 = { p1.x, p1.y, top };
            if (!nav_segment_clear(w0, w1, sx, sy)) {
                g_nav_why[4]++;
                g_nav_edge_why = 43;
                g_nav_edge_at = i;
                return;
            }
        }
    }

    *a_to_b = nav_profile_passable(floor_z, steps + 1, false, walk_rise, obstacle_hops);
    *b_to_a = nav_profile_passable(floor_z, steps + 1, true, walk_rise, obstacle_hops);
    if (!*a_to_b && !*b_to_a)
        g_nav_why[6]++;
    g_nav_edge_why = (*a_to_b || *b_to_a) ? 0 : 6;
}

static void nav_connect_pair(int a, int b)
{
    bool a_to_b = false, b_to_a = false;
    nav_test_edge(a, b, &a_to_b, &b_to_a);
    if (a_to_b)
        nav_add_edge(a, b);
    if (b_to_a)
        nav_add_edge(b, a);
}

// Connects a waypoint added after the graph was seeded to the waypoints within `radius` of it.
static void nav_connect_node(int idx, float radius)
{
    float r2 = radius * radius;
    for (int j = 0; j < g_nav.count; j++) {
        if (j != idx && vec_dist_sq(g_nav.nodes[idx].pos, g_nav.nodes[j].pos) <= r2)
            nav_connect_pair(idx, j);
    }
}

static void nav_remove_edge(int a, int b)
{
    if (a < 0 || b < 0 || a >= g_nav.count || b >= g_nav.count)
        return;
    s_bot_waypoint &na = g_nav.nodes[a];
    for (int i = 0; i < na.neighbor_count; i++) {
        if (na.neighbors[i] == b) {
            g_train_use_valid = false;
            na.neighbors[i] = na.neighbors[na.neighbor_count - 1];
            na.neighbor_count--;
            diag_graph_update(a, b, 0);
            return;
        }
    }
}

static void nav_tmp_cut(int a, int b, long object, long now_tick, long hold); // (mp_bots_terrain.inl)
static long g_strike_tick; // (the game tick, for the links closed for a while below)

#include "mp_bots_connectivity.inl"

// A bot got stuck walking the link a -> b. The first time may be bad luck (another player in the way). The second
// time the link is taken out of the graph, so routes stop using a way that does not work in practice.
// On a map made by the survey (or shipped with the game) every link was tested against the level with the player's
// own physics: a bot stuck on one was stopped by something else (a player, a scrum at a door, its own footing), so the
// link is only closed for a while, as for a thing in the way. Taken out for good, one stuck bot after another split
// the map in pieces in the course of a match, and bots found no way to the objective.
static bool nav_strike_edge(int a, int b)
{
    if (a < 0 || b < 0 || a == b || a >= g_nav.count || b >= g_nav.count)
        return false;
    // (Nothing a bot runs into while a map is being made to ship changes it: the survey alone goes in.)
    if (bot_nav_bake_enabled())
        return false;
    // (Not one the player has walked more than once: it works, and what stopped the bot was something else.)
    const s_bot_train_link *shown = bot_train_find_link(a, b);
    if (shown && shown->uses >= 2 && !(shown->flags & _bot_train_link_jumped))
        return false;
    for (int i = 0; i < 12; i++) {
        if (g_nav.strike_from[i] == a + 1 && g_nav.strike_to[i] == b + 1) {
            g_nav.strike_from[i] = 0;
            if (g_nav.surveyed) {
                // Never the last ways off a spot: closing those strands every bot standing there (on a ledge with
                // one way down, they all stood still until it opened again).
                if (g_nav.nodes[a].neighbor_count < 3)
                    return false;
                // Nor the only way to what is beyond it, however many other ways lead off here: closing a jump up to a
                // deck took the hill on it away from every bot at once. The bot's own delay on the leg still counts.
                if (!nav_has_way_round(a, b))
                    return false;
                nav_tmp_cut(a, b, NONE, g_strike_tick, 240);
                return true;
            }
            nav_remove_edge(a, b);
            bot_map_note_given_up(a, b);
            return true;
        }
    }
    g_nav.strike_from[g_nav.strike_next] = (short)(a + 1);
    g_nav.strike_to[g_nav.strike_next] = (short)(b + 1);
    g_nav.strike_next = (g_nav.strike_next + 1) % 12;
    return false;
}

// Grows the graph from waypoint i: looks a couple of world units out in twelve directions for ground a player can
// stand on, and keeps each spot that can be walked, hopped or dropped to from i and is not already covered by
// another waypoint. Where the full step finds nothing (the edge of a narrow walkway, a wall) a shorter step is
// tried, so the graph follows bridges and ledges narrower than its usual spacing. The new waypoints are grown from
// in their turn, so the graph spreads over everything reachable from the seeds: up ramps and stairs, onto ledges a
// jump high, down off drops.
static void nav_flood_expand(int i)
{
    const float k_steps[2] = { g_nav.step, g_nav.step * 0.56f };
    const float k_spacing[2] = { g_nav.step * 0.8f, g_nav.step * 0.48f };
    const float link_radius = g_nav.step * 1.5f;
    const real_point3d p = g_nav.nodes[i].pos;
    for (int d = 0; d < 12; d++) {
        float ang = (float)d * (k_two_pi / 12.0f) + 0.13f;
        for (int pass = 0; pass < 2; pass++) {
            if (g_nav.count >= BOT_MAX_WAYPOINTS - 24)
                return;
            real_point3d c = { p.x + cosf(ang) * k_steps[pass], p.y + sinf(ang) * k_steps[pass], p.z };
            if (c.x < g_nav.min_x || c.x > g_nav.max_x || c.y < g_nav.min_y || c.y > g_nav.max_y) {
                g_nav_why[0]++;
                continue;
            }
            // Ground under the spot, from a little above waypoint height down to a storey below.
            real_point3d from = { c.x, c.y, p.z + 1.0f };
            real_vector3d down = { 0.0f, 0.0f, -4.2f };
            float hit_t = 1.0f, level = 1.0f;
            if (!bot_ray_static(from, down, &hit_t, &level)) {
                g_nav_why[1]++;
                continue;
            }
            if (level < k_bot_steep) {
                g_nav_why[1]++;
                continue; // too steep to stand on
            }
            c.z = from.z - 4.2f * hit_t;
            if (c.z < g_nav.min_z || c.z > g_nav.max_z) {
                g_nav_why[0]++;
                continue;
            }
            bool covered = false;
            float spacing_sq = k_spacing[pass] * k_spacing[pass];
            for (int j = 0; j < g_nav.count && !covered; j++)
                covered = (vec_dist_sq(g_nav.nodes[j].pos, c) < spacing_sq);
            if (covered) {
                g_nav_why[2]++;
                break; // this direction is already taken care of
            }
            // Stood clear of the walls (which may bring it to where there is a waypoint already).
            if (!nav_stand_clear(&c)) {
                g_nav_why[1]++;
                continue;
            }
            for (int j = 0; j < g_nav.count && !covered; j++)
                covered = (vec_dist_sq(g_nav.nodes[j].pos, c) < spacing_sq);
            if (covered) {
                g_nav_why[2]++;
                break;
            }
            // Room to stand.
            real_point3d feet = { c.x, c.y, c.z + 0.12f };
            real_vector3d up = { 0.0f, 0.0f, 0.70f };
            if (bot_ray_static(feet, up, 0)) {
                g_nav_why[3]++;
                continue;
            }
            // Inside the map as its makers marked it.
            if (bot_out_of_bounds(c)) {
                g_nav_why[0]++;
                continue;
            }
            int idx = g_nav.count++;
            g_nav.nodes[idx].pos = c;
            g_nav.nodes[idx].neighbor_count = 0;
            g_nav.nodes[idx].kind = 4;
            g_nav.nodes[idx].sight = 0;
            g_nav.nodes[idx].vantage = 0.0f;
            bool out = false, back = false;
            nav_test_edge(i, idx, &out, &back);
            if (!out) {
                g_nav.count--;
                continue;
            }
            g_nav_why[7]++;
            nav_add_edge(i, idx);
            if (back)
                nav_add_edge(idx, i);
            for (int j = 0; j < idx; j++) {
                if (j != i && vec_dist_sq(g_nav.nodes[j].pos, c) < link_radius * link_radius)
                    nav_connect_pair(idx, j);
            }
            break;
        }
    }
}

// Takes one waypoint out of use: a bot keeps getting stuck trying to reach it.
static void nav_kill_node(int idx)
{
    if (idx < 0 || idx >= g_nav.count)
        return;
    for (int i = 0; i < g_nav.count; i++)
        nav_remove_edge(i, idx);
    g_nav.nodes[idx].neighbor_count = 0;
    g_nav.nodes[idx].kind = 5;
    bot_map_note_given_up(idx, -1);
}

// Can a player walk from the bots' map to this spot? The ground is followed from the waypoints nearest to it, the
// way the map's own links are tested: so a spot behind a fence, over a drop or past the edge of the map is not
// somewhere to set off for, however near it is.
static bool nav_can_walk_to(const real_point3d &spot)
{
    const s_walk_rays walking;
    if (g_nav.count <= 0 || g_nav.count >= BOT_MAX_WAYPOINTS - 1)
        return false;
    real_point3d from = { spot.x, spot.y, spot.z + 0.6f };
    real_vector3d down = { 0.0f, 0.0f, -2.6f };
    float hit_t = 1.0f, level = 1.0f;
    if (!bot_ray_static(from, down, &hit_t, &level) || level < k_bot_steep)
        return false;
    real_point3d c = { spot.x, spot.y, from.z - 2.6f * hit_t };
    if (bot_out_of_bounds(c))
        return false;
    int near_node[4] = { -1, -1, -1, -1 };
    float near_d[4] = { 36.0f, 36.0f, 36.0f, 36.0f };
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5 || wp.neighbor_count == 0)
            continue;
        float d = vec_dist_sq(wp.pos, c);
        for (int k = 0; k < 4; k++) {
            if (d < near_d[k]) {
                for (int m = 3; m > k; m--) {
                    near_d[m] = near_d[m - 1];
                    near_node[m] = near_node[m - 1];
                }
                near_d[k] = d;
                near_node[k] = i;
                break;
            }
        }
    }
    // (The spot stands in as a waypoint for the length of the test.)
    int idx = g_nav.count++;
    g_nav.nodes[idx].pos = c;
    g_nav.nodes[idx].neighbor_count = 0;
    g_nav.nodes[idx].kind = 4;
    bool ok = false;
    for (int k = 0; k < 4 && !ok; k++) {
        if (near_node[k] < 0)
            continue;
        if (near_d[k] < 0.3f) {
            ok = true;
            break;
        }
        bool out = false, back = false;
        nav_test_edge(near_node[k], idx, &out, &back);
        ok = out;
    }
    g_nav.count--;
    return ok;
}

static void bot_bounds_report(void)
{
    if (!bot_tele_on() && !bot_log_enabled())
        return;
    const scenario *sc = global_scenario;
    char line[200];
    csnzprintf(line, sizeof(line), "botsim B waypoints=%d kill_zones=%ld out_of_bounds=%d links_cut=%d\n", g_nav.count,
        sc ? (long)sc->kill_trigger_volumes.count : 0L, g_bounds_removed, g_bounds_cut);
    if (bot_tele_on())
        bot_tele_out(line);
    else
        bot_log(line);
}

// (For the simulation's report: one line for each waypoint taken out, 1, and each link cut, 2, and which of the
// game's marks it was: 1 a kill zone, 2 a soft barrier.)
static void bot_bounds_note(int what, const real_point3d &a, const real_point3d &b)
{
    if (!bot_tele_on())
        return;
    real_point3d waist = { a.x, a.y, a.z + 0.4f };
    char line[200];
    csnzprintf(line, sizeof(line), "botsim BX what=%d why=%d x=%ld y=%ld z=%ld bx=%ld by=%ld bz=%ld\n", what,
        bot_in_kill_zone(waist) ? 1 : 2, (long)(a.x * 100.0f), (long)(a.y * 100.0f), (long)(a.z * 100.0f),
        (long)(b.x * 100.0f), (long)(b.y * 100.0f), (long)(b.z * 100.0f));
    bot_tele_out(line);
}

// Goes over the map once for waypoints and links that are out of bounds by the game's own marks: a map remembered
// from before those were asked has them, and a map just grown has none (it asks as it grows).
static void nav_bounds_tick(void)
{
    if (g_bounds_scenario != g_nav.built_for_scenario) {
        g_bounds_scenario = g_nav.built_for_scenario;
        g_bounds_cursor = 0;
        g_bounds_checked = false;
        g_bounds_removed = 0;
        g_bounds_cut = 0;
    }
    if (g_bounds_checked || !g_nav.flood_done)
        return;
    int looked = 0;
    while (g_bounds_cursor < g_nav.count && looked < 24) {
        int i = g_bounds_cursor++;
        looked++;
        s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5)
            continue;
        if (bot_out_of_bounds(wp.pos)) {
            bot_bounds_note(1, wp.pos, wp.pos);
            nav_kill_node(i);
            g_bounds_removed++;
            continue;
        }
        for (int k = wp.neighbor_count - 1; k >= 0; k--) {
            int b = wp.neighbors[k];
            if (b < 0 || b >= g_nav.count)
                continue;
            if (vec_dist_sq(wp.pos, g_nav.nodes[b].pos) > 1.0f && bot_line_out_of_bounds(wp.pos, g_nav.nodes[b].pos)) {
                bot_bounds_note(2, wp.pos, g_nav.nodes[b].pos);
                nav_remove_edge(i, b);
                g_bounds_cut++;
            }
        }
    }
    if (g_bounds_cursor >= g_nav.count) {
        g_bounds_checked = true;
        // (What was cut may leave places there is no way back from: those are looked for again.)
        if (g_bounds_removed > 0 || g_bounds_cut > 0)
            g_nav.pruned_count = 0;
        bot_bounds_report();
    }
}

// A survey starts on player starts, variant markers and actual players. An item on
// a roof can seed a bigger network than the playable floor, but is not a start.
#include "mp_bots_traversals.inl"

static bool nav_play_anchor(const s_bot_waypoint &wp)
{
    return wp.kind == 0 || wp.kind == 2 || wp.kind == 3;
}

// Topology is independent of today's movement traits and temporary
// blocks. A deck with a jump as its sole return must survive pruning.
template<class Visitor> static void nav_topology_exits(int i, Visitor visit)
{
    const auto &wp = g_nav.nodes[i];
    if (wp.kind == 5)
        return;
    for (int k = 0; k < wp.neighbor_count; ++k) {
        int to = wp.neighbors[k];
        if (to >= 0 && to < g_nav.count && g_nav.nodes[to].kind != 5)
            visit(to);
    }
    for (int id = g_nav_lanes.head[i]; id; id = g_nav_lanes.lanes[id].next) {
        const auto &e = g_nav_lanes.lanes[id].edge;
        if (nav_lane_node(e.from) && nav_lane_node(e.to))
            visit(e.to);
    }
}

// Keep directed paths from a playable start back to any playable start. This also
// preserves separate playable regions and one-way routes between them. The old
// largest-component estimate is only a fallback for a graph without anchors.
static int nav_prune_topology(int &best_size)
{
    static int rev_start[BOT_MAX_WAYPOINTS + 1];
    static int rev_fill[BOT_MAX_WAYPOINTS];
    static short rev_list[BOT_MAX_WAYPOINTS * BOT_MAX_NEIGHBORS + k_nav_lane_limit];
    static short queue[BOT_MAX_WAYPOINTS];
    static unsigned char fwd[BOT_MAX_WAYPOINTS], back[BOT_MAX_WAYPOINTS], can_return[BOT_MAX_WAYPOINTS];
    int n = g_nav.count;
    if (n < 8 || g_nav.seeded_count < 1)
        return 0;
    memset(rev_start, 0, sizeof(rev_start));
    for (int i = 0; i < n; i++) {
        nav_topology_exits(i, [&](int to) { ++rev_start[to + 1]; });
    }
    for (int i = 0; i < n; i++)
        rev_start[i + 1] += rev_start[i];
    for (int i = 0; i < n; i++)
        rev_fill[i] = rev_start[i];
    for (int i = 0; i < n; i++) {
        nav_topology_exits(i, [&](int to) { rev_list[rev_fill[to]++] = (short)i; });
    }

    best_size = 0;
    int stride = g_nav.seeded_count / 6;
    if (stride < 1)
        stride = 1;
    int anchors = 0;
    if (g_nav.surveyed) {
        for (int i = 0; i < n; ++i)
            if (nav_play_anchor(g_nav.nodes[i]) && (g_nav.nodes[i].neighbor_count || g_nav_lanes.head[i]))
                ++anchors;
    }
    for (int seed = 0; seed < g_nav.seeded_count; seed += stride) {
        memset(fwd, 0, n);
        memset(back, 0, n);
        int head = 0, tail = 0;
        for (int i = 0; i < n; ++i) {
            if (anchors ? (nav_play_anchor(g_nav.nodes[i]) && (g_nav.nodes[i].neighbor_count || g_nav_lanes.head[i])) : i == seed) {
                fwd[i] = back[i] = 1;
                queue[tail++] = (short)i;
            }
        }
        int roots = tail;
        while (head < tail) {
            int here = queue[head++];
            nav_topology_exits(here, [&](int nb) {
                if (!fwd[nb]) {
                    fwd[nb] = 1;
                    queue[tail++] = (short)nb;
                }
            });
        }
        // The first entries still contain the original roots.
        head = 0;
        tail = roots;
        while (head < tail) {
            int cur = queue[head++];
            for (int k = rev_start[cur]; k < rev_start[cur + 1]; k++) {
                int from = rev_list[k];
                if (!back[from]) {
                    back[from] = 1;
                    queue[tail++] = (short)from;
                }
            }
        }
        int size = 0;
        for (int i = 0; i < n; i++)
            size += (fwd[i] && back[i]);
        if (size > best_size) {
            best_size = size;
            for (int i = 0; i < n; ++i)
                can_return[i] = back[i] && (!g_nav.surveyed || fwd[i]);
        }
        if (anchors)
            break;
    }
    // A graph in small pieces says nothing about which piece is the map.
    if (best_size < (anchors ? 8 : n / 3))
        return 0;
    g_nav.bottom_count = 0;
    int dead = 0;
    for (int i = 0; i < n; i++) {
        s_bot_waypoint &wp = g_nav.nodes[i];
        if (!can_return[i]) {
            if (wp.kind != 5)
                dead++;
            wp.kind = 5;
            wp.neighbor_count = 0;
            continue;
        }
        for (int k = 0; k < wp.neighbor_count;) {
            if (!can_return[wp.neighbors[k]]) {
                g_train_use_valid = false;
                wp.neighbors[k] = wp.neighbors[--wp.neighbor_count];
            }
            else
                k++;
        }
    }
    return dead;
}

static void nav_prune_dead_ends(void)
{
    int best_size = 0;
    int dead = nav_prune_topology(best_size);
    const int n = g_nav.count;
    if (dead > 0 && bot_log_enabled()) {
        char line[128];
        csnzprintf(line, sizeof(line), "mp-bots: %d dead-end waypoints taken out of use (%d of %d reach one another)\n",
            dead, best_size, n);
        bot_log(line);
    }
}

// Adds a waypoint unless one already exists within min_spacing (then returns that one). With snap_to_floor the
// point is dropped onto the ground below it, and skipped (-1) when there is no ground just underneath: a weapon
// sitting on a wall rack or floating Forge piece is not somewhere a player can stand.
static int nav_try_add_point(const real_point3d &pos_in, unsigned char kind, float min_spacing, bool snap_to_floor)
{
    if (g_nav.count >= BOT_MAX_WAYPOINTS)
        return -1;
    real_point3d pos = pos_in;
    if (snap_to_floor) {
        real_point3d from = { pos.x, pos.y, pos.z + 0.35f };
        real_vector3d down = { 0.0f, 0.0f, -1.6f };
        float hit_t = 1.0f;
        if (bot_ray_static(from, down, &hit_t)) {
            pos.z = from.z - 1.6f * hit_t;
            real_point3d clear = pos;
            if (nav_stand_clear(&clear))
                pos = clear;
        }
        else if (kind != 0)
            return -1;
    }
    float min_sq = min_spacing * min_spacing;
    for (int i = 0; i < g_nav.count; i++) {
        if (vec_dist_sq(g_nav.nodes[i].pos, pos) < min_sq)
            return i;
    }
    int idx = g_nav.count++;
    g_nav.nodes[idx].pos = pos;
    g_nav.nodes[idx].neighbor_count = 0;
    g_nav.nodes[idx].kind = kind;
    return idx;
}

// Scores waypoint i as a position to hold: how far it stands above the ground around it, and how much of the
// rest of the map (a spread sample of the other waypoints 6..40 world units away) can be seen from it, ground
// below it counting for more.
static void nav_score_node(int i)
{
    const s_walk_rays looking(false); // (what can be seen from there)
    const real_point3d &p = g_nav.nodes[i].pos;
    float sum_z = 0.0f;
    int n = 0;
    for (int j = 0; j < g_nav.count; j++) {
        if (vec_dist_2d(p, g_nav.nodes[j].pos) < 15.0f) {
            sum_z += g_nav.nodes[j].pos.z;
            n++;
        }
    }
    float prominence = (n > 0) ? p.z - sum_z / (float)n : 0.0f;

    int stride = g_nav.count / 40;
    if (stride < 1)
        stride = 1;
    float seen = 0.0f, possible = 0.0f;
    real_point3d from = { p.x, p.y, p.z + 0.6f };
    for (int j = (i * 7) % stride; j < g_nav.count; j += stride) {
        if (j == i)
            continue;
        const real_point3d &q = g_nav.nodes[j].pos;
        float d2 = vec_dist_sq(p, q);
        if (d2 < 36.0f || d2 > 1600.0f)
            continue;
        float weight = (q.z < p.z - 0.5f) ? 1.5f : 1.0f;
        possible += weight;
        real_vector3d ray = { q.x - from.x, q.y - from.y, q.z + 0.5f - from.z };
        if (!bot_ray_static(from, ray, 0))
            seen += weight;
    }
    float sight = (possible > 3.0f) ? seen / possible : 0.0f;
    g_nav.nodes[i].sight = (short)(sight * 100.0f);
    // Height over the surroundings counts most. Long sightlines add to it, but on flat open ground (a beach, a
    // field) they are worth little: everyone can see the bot there too.
    g_nav.nodes[i].vantage = clampf(prominence, -1.5f, 3.0f) * 1.5f +
        sight * 3.0f * clampf(0.35f + prominence * 0.65f, 0.35f, 1.0f);
}

static void nav_finish_vantage(void)
{
    // The score that the best sixth or so of this map's waypoints reach (and never less than clearly raised ground).
    float sorted[BOT_MAX_WAYPOINTS];
    int n = g_nav.count;
    for (int i = 0; i < n; i++) {
        float v = g_nav.nodes[i].vantage;
        int k = i;
        while (k > 0 && sorted[k - 1] > v) {
            sorted[k] = sorted[k - 1];
            k--;
        }
        sorted[k] = v;
    }
    g_nav.vantage_good = (n > 0) ? sorted[(n * 17) / 20] : 0.0f;
    if (g_nav.vantage_good < 1.6f)
        g_nav.vantage_good = 1.6f;
    if (bot_log_enabled() && !g_nav.vantage_ready) {
        char line[128];
        csnzprintf(line, sizeof(line), "mp-bots: positions scored: best %d/100, good from %d/100\n",
            (int)(n > 0 ? sorted[n - 1] * 100.0f : 0.0f), (int)(g_nav.vantage_good * 100.0f));
        bot_log(line);
    }
    // Simulation runs: write the whole graph out once, for port/tools/botsim/plot.py to draw.
    if (bot_tele_on() && !g_nav.vantage_ready) {
        char line[224];
        for (int i = 0; i < g_nav.count; i++) {
            const s_bot_waypoint &wp = g_nav.nodes[i];
            int len = 0;
            csnzprintf(line, sizeof(line), "botsim N i=%d x=%d y=%d z=%d k=%d v=%d s=%d to=", i, (int)(wp.pos.x * 100.0f),
                (int)(wp.pos.y * 100.0f), (int)(wp.pos.z * 100.0f), (int)wp.kind, (int)(wp.vantage * 100.0f), (int)wp.sight);
            while (line[len] != 0)
                len++;
            for (int k = 0; k < wp.neighbor_count && len < (int)sizeof(line) - 8; k++) {
                csnzprintf(line + len, sizeof(line) - len, k ? ",%d" : "%d", (int)wp.neighbors[k]);
                while (line[len] != 0)
                    len++;
            }
            line[len++] = '\n';
            line[len] = 0;
            bot_tele_out(line);
        }
    }
}

static unsigned long bot_map_hash_bytes(unsigned long h, const void *data, unsigned int size)
{
    const unsigned char *b = (const unsigned char *)data;
    for (unsigned int i = 0; i < size; i++)
        h = (h ^ b[i]) * 16777619ul;
    return h;
}

// What is placed on the map, as one number: every object of the map variant in play (what it is, where, which way
// up, and when the game type puts it down). Two matches with the same number are played on the same layout.
static unsigned long bot_map_layout_hash(const c_map_variant *variant)
{
    unsigned long h = 2166136261ul;
    for (int i = 0; i < 640; i++) {
        const s_variant_object_datum &o = variant->m_variant_objects[i];
        if (!o.flags.test(_map_variant_occupied_slot))
            continue;
        long definition = (o.definition_index >= 0 && o.definition_index < 256) ? variant->quotas[o.definition_index].object_definition_index : -1;
        h = bot_map_hash_bytes(h, &definition, sizeof(definition));
        h = bot_map_hash_bytes(h, &o.position, sizeof(o.position));
        h = bot_map_hash_bytes(h, &o.forward, sizeof(o.forward));
        h = bot_map_hash_bytes(h, &o.up, sizeof(o.up));
        h = bot_map_hash_bytes(h, &o.multiplayer_game_object_properties, sizeof(o.multiplayer_game_object_properties));
    }
    return h;
}

// What the bots' map depends on beyond the level itself: the large solid objects standing on it (crates, walls,
// machines, scenery), each by what it is and where it stands to the nearest world unit. Weapons, flags, hills and
// spawn points do not count, so game types that place the same solid objects share one map. Taken in any order.
static unsigned long bot_map_terrain_hash(unsigned long *out_count = 0)
{
    s_data_array *objs = tls_object_header_data();
    if (!objs || !objs->data)
        return 0;
    long limit = objs->count;
    if (limit > 2048)
        limit = 2048;
    unsigned long sum = 0, count = 0;
    for (long i = 0; i < limit; i++) {
        const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
        if (!hdr || hdr->identifier == 0 || !hdr->datum)
            continue;
        if (hdr->type != _object_type_scenery && hdr->type != _object_type_crate &&
            hdr->type != _object_type_machine && hdr->type != _object_type_control)
            continue;
        const object_datum *obj = (const object_datum *)hdr->datum;
        if (obj->parent_object_index != NONE || obj->bounding_sphere_radius < 0.6f ||
            !(obj->flags & (1ul << _object_uses_collidable_list_bit)) ||
            (obj->flags & ((1ul << _object_hidden_bit) | (1ul << _object_in_limbo_bit))))
            continue;
        // (Not a game type's own marker - a flag stand, a hill, a bomb plate, a territory, a spawn point: those come
        // and go with the game type, and the ground is the same.)
        const s_multiplayer_object_properties *mp = (obj->multiplayer_data_offset != NONE) ?
            (const s_multiplayer_object_properties *)((const char *)obj + obj->multiplayer.offset) : 0;
        if (mp && mp->type >= _player_spawn_location &&
            mp->type <= _juggernaut_destination_zone)
            continue;
        long key[4] = {
            (long)(obj->definition_index & 0xFFFF),
            (long)floorf(obj->relative_position.x + 0.5f),
            (long)floorf(obj->relative_position.y + 0.5f),
            (long)floorf(obj->relative_position.z + 0.5f),
        };
        sum += bot_map_hash_bytes(2166136261ul, key, sizeof(key));
        count++;
        if (getenv("HALO3_BOT_TERRAIN_LOG")) {
            char line[160];
            csnzprintf(line, sizeof(line), "botsim TO type=%d def=%ld x=%ld y=%ld z=%ld r=%ld\n", (int)hdr->type,
                key[0], key[1], key[2], key[3], (long)(obj->bounding_sphere_radius * 100.0f));
            port_write_error(line);
        }
    }
    if (out_count)
        *out_count = count;
    return bot_map_hash_bytes(2166136261ul ^ sum, &count, sizeof(count));
}

// The bots' maps that come with the game, one per level as it stands by default (made by navbake.py: the survey run
// once per level, the result kept as it was the moment the survey finished, before any match was played on it). Each
// is a map file without what a player showed: header, waypoints, special links.
struct s_bot_shipped_map {
    long map_id;
    unsigned long terrain;
    unsigned int bytes;
    const unsigned int *data;
};
#include "mp_bots_shipped.inl"
#include "mp_bots_traversal_io.inl"
#include "mp_bots_surface.inl"

// The oldest rules a shipped map may have been made under and still be used (6: the first shipped maps).
static const long k_bot_shipped_min_builder = 8; // (8: the floor, mp_bots_surface.inl)

// Older surveys sometimes saved the roof and deleted the playable storey.
// Deleted links cannot be recovered from the cache. Let the normal incremental
// survey rebuild those maps, including when the bundled copy has the same flaw.
static bool nav_lost_playable_floor(const s_bot_waypoint *nodes, int count)
{
    int dead = 0;
    for (int i = 0; i < count; ++i) {
        if (nav_play_anchor(nodes[i]) && nodes[i].neighbor_count)
            return false;
        dead += nodes[i].kind == 5;
    }
    return dead >= 8 && dead * 4 >= count;
}

static bool bot_map_shipped_usable(const s_bot_shipped_map &e)
{
    if (!e.data || e.bytes < sizeof(s_bot_map_file_header))
        return false;
    s_bot_map_file_header h;
    memcpy(&h, e.data, sizeof(h));
    if (h.count < 8 || h.count > BOT_MAX_WAYPOINTS || h.waypoint_size != sizeof(s_bot_waypoint) ||
        e.bytes < sizeof(h) + h.count * sizeof(s_bot_waypoint))
        return false;
    const auto *nodes = (const s_bot_waypoint *)((const unsigned char *)e.data + sizeof(h));
    return !nav_lost_playable_floor(nodes, h.count);
}

static bool bot_map_shipped_exists(void)
{
    for (int i = 0; i < k_bot_shipped_map_count; i++) {
        if (k_bot_shipped_maps[i].map_id == g_map_memory.map_id && k_bot_shipped_maps[i].terrain == g_map_memory.terrain &&
            bot_map_shipped_usable(k_bot_shipped_maps[i]))
            return true;
    }
    return false;
}

// Puts the shipped map for this level, if there is one for its solid objects as they stand, into g_map_file_buffer
// as a map file of no matches and nothing shown. Its size, or 0.
static unsigned int bot_map_shipped_fill(void)
{
    for (int i = 0; i < k_bot_shipped_map_count; i++) {
        const s_bot_shipped_map &e = k_bot_shipped_maps[i];
        if (e.map_id != g_map_memory.map_id || e.terrain != g_map_memory.terrain || !bot_map_shipped_usable(e))
            continue;
        const unsigned char *blob = (const unsigned char *)e.data;
        s_bot_map_file_header h;
        if (e.bytes < sizeof(h))
            continue;
        memcpy(&h, blob, sizeof(h));
        if (h.count < 8 || h.count > BOT_MAX_WAYPOINTS)
            continue;
        unsigned int nodes = (unsigned int)sizeof(s_bot_waypoint) * (unsigned int)h.count;
        if (e.bytes < sizeof(h) + nodes + sizeof(long))
            continue;
        long specials = 0;
        memcpy(&specials, blob + sizeof(h) + nodes, sizeof(specials));
        if (specials < 0 || specials > BOT_MAX_SPECIAL ||
            e.bytes < sizeof(h) + nodes + sizeof(long) + sizeof(s_nav_special) * (unsigned int)specials)
            continue;
        if (h.builder_version < k_bot_shipped_min_builder || h.builder_version > k_bot_map_builder_version)
            continue;
        h.builder_version = k_bot_map_builder_version;
        h.layout = g_map_memory.layout;
        h.engine = g_map_memory.engine;
        h.matches = 0;
        h.fall_count = 0;
        h.doubt_count = 0;
        unsigned char *p = g_map_file_buffer;
        memcpy(p, &h, sizeof(h));
        p += sizeof(h);
        memcpy(p, blob + sizeof(h), nodes);
        p += nodes;
        memset(p, 0, sizeof(s_bot_training));
        p += sizeof(s_bot_training);
        unsigned int tail = e.bytes - (unsigned int)(sizeof(h) + nodes); // (the special links, then the floor)
        if (tail > sizeof(g_map_file_buffer) - (sizeof(h) + nodes + sizeof(s_bot_training)))
            continue;
        memcpy(p, blob + sizeof(h) + nodes, tail);
        return (unsigned int)(sizeof(h) + nodes + sizeof(s_bot_training)) + tail;
    }
    return 0;
}

// Bake mode (HALO3_BOT_NAV_BAKE=1, navbake.py): the survey's map of each level is written out to be shipped.
static unsigned long bot_sim_seed(void);
static bool bot_nav_bake_enabled(void)
{
    static int on = -1;
    if (on < 0) {
        const char *v = getenv("HALO3_BOT_NAV_BAKE");
        on = (v && v[0] && v[0] != '0') ? 1 : 0;
    }
    return on != 0;
}

// Is the graph whole (grown, pruned and scored), so that what is written is a finished map?
static bool bot_map_graph_settled(void)
{
    return g_nav.flood_done && g_nav.vantage_ready && g_nav.flood_cursor >= g_nav.count &&
        g_nav.vantage_cursor >= g_nav.count && g_nav.count >= 8;
}

static bool bot_map_has_link(const s_bot_waypoint &wp, int to)
{
    for (int k = 0; k < wp.neighbor_count; k++) {
        if (wp.neighbors[k] == to)
            return true;
    }
    return false;
}

static void nav_objects_strip(s_bot_waypoint *out, int count); // (mp_bots_terrain.inl)
static void nav_tmp_cuts_strip(s_bot_waypoint *out, int count);
static void bot_portals_strip(s_bot_waypoint *out, int count, long *out_special_count); // (mp_bots_lifts.inl)
static float bot_portal_edge_cost(int from_wp, int to_wp, float default_cost);

static void bot_map_memory_save(long current_tick)
{
    if (!g_map_memory.active || !bot_map_graph_settled() || bot_sim_seed() != 0)
        return;
    s_bot_map_file_header *header = (s_bot_map_file_header *)g_map_file_buffer;
    s_bot_waypoint *out = (s_bot_waypoint *)(g_map_file_buffer + sizeof(s_bot_map_file_header));
    int count = g_nav.count;
    memset(header, 0, sizeof(*header));
    memcpy(out, g_nav.nodes, sizeof(s_bot_waypoint) * count);
    nav_objects_strip(out, count);
    nav_tmp_cuts_strip(out, count);
    long special_count_save = g_nav_special_count;
    bot_portals_strip(out, count, &special_count_save);

    // What bots gave up on in this match only goes back in as it was: it takes a second match to leave it out.
    int kept = 0;
    for (int i = 0; i < g_map_memory.doubt_count; i++) {
        const s_bot_map_doubt &d = g_map_memory.doubts[i];
        int total = d.matches + d.this_match;
        if (total >= 2) {
            // Left out for good. (If it was one the player showed, it is not to be put back by showing it again.)
            s_bot_train_link *shown = (d.to >= 0) ? bot_train_find_link(d.from, d.to) : 0;
            if (shown)
                shown->flags |= _bot_train_link_bots_cannot;
            continue;
        }
        if (d.this_match && d.from >= 0 && d.from < g_map_memory.shadow_count) {
            if (d.to >= 0) {
                s_bot_waypoint &wp = out[d.from];
                if (d.to < count && bot_map_has_link(g_map_shadow[d.from], d.to) && !bot_map_has_link(wp, d.to) &&
                    wp.kind != 5 && wp.neighbor_count < BOT_MAX_NEIGHBORS)
                {
                    wp.neighbors[wp.neighbor_count++] = d.to;
                }
            } else {
                out[d.from] = g_map_shadow[d.from];
                for (int j = 0; j < g_map_memory.shadow_count; j++) {
                    s_bot_waypoint &wp = out[j];
                    if (j != d.from && bot_map_has_link(g_map_shadow[j], d.from) && !bot_map_has_link(wp, d.from) &&
                        wp.kind != 5 && wp.neighbor_count < BOT_MAX_NEIGHBORS)
                    {
                        wp.neighbors[wp.neighbor_count++] = d.from;
                    }
                }
            }
        }
        header->doubts[kept] = d;
        header->doubts[kept].matches = (short)total;
        header->doubts[kept].this_match = 0;
        kept++;
    }
    header->doubt_count = kept;
    header->magic = k_bot_map_file_magic;
    header->file_version = k_bot_map_file_version;
    header->builder_version = k_bot_map_builder_version;
    header->waypoint_size = sizeof(s_bot_waypoint);
    header->max_neighbors = BOT_MAX_NEIGHBORS;
    header->map_id = g_map_memory.map_id;
    header->layout = g_map_memory.layout;
    header->engine = g_map_memory.engine;
    header->matches = g_map_memory.matches;
    header->count = count;
    header->seeded_count = g_nav.seeded_count;
    header->step = g_nav.step;
    header->min_x = g_nav.min_x; header->max_x = g_nav.max_x;
    header->min_y = g_nav.min_y; header->max_y = g_nav.max_y;
    header->min_z = g_nav.min_z; header->max_z = g_nav.max_z;
    header->vantage_good = g_nav.vantage_good;
    header->fall_count = g_nav.fall_count;
    memcpy(header->fall_pos, g_nav.fall_pos, sizeof(header->fall_pos));
    memcpy(header->fall_dx, g_nav.fall_dx, sizeof(header->fall_dx));
    memcpy(header->fall_dy, g_nav.fall_dy, sizeof(header->fall_dy));

    memcpy(out + count, &g_training, sizeof(g_training));
    unsigned char *tail = (unsigned char *)(out + count) + sizeof(g_training);
    long special_count = special_count_save;
    memcpy(tail, &special_count, sizeof(special_count));
    memcpy(tail + sizeof(special_count), g_nav_special, sizeof(s_nav_special) * (size_t)special_count);
    // Then the floor (mp_bots_surface.inl), when there is one.
    unsigned int surf_bytes = surf_file_write(tail + sizeof(special_count) + sizeof(s_nav_special) * (size_t)special_count);
    unsigned int tail_bytes = (unsigned int)(sizeof(special_count) + sizeof(s_nav_special) * (unsigned int)special_count) +
        surf_bytes;
    unsigned int size = (unsigned int)(sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * count + sizeof(g_training)) +
        tail_bytes;
    if (g_surf.ready && g_nav_lanes.complete) {
        const unsigned int lanes = nav_lane_write(g_map_file_buffer + size,
            (unsigned int)sizeof(g_map_file_buffer)-size,count);
        tail_bytes += lanes;
        size += lanes;
    }
    unsigned int status = port_storage_data_write(g_map_memory.name, g_map_file_buffer, size);
    g_map_memory.saved_tick = current_tick;
    if (status == 0) {
        g_map_memory.dirty = false;
        g_map_memory.saved = true;
        memcpy(g_map_shadow, out, sizeof(s_bot_waypoint) * count);
        g_map_memory.shadow_count = count;
    }
    // Bake mode: the map as the survey made it, to be shipped (the first save, before any match is played on it).
    // Written over the buffer just saved: header without matches, falls or doubts, the waypoints, the special links.
    if (bot_nav_bake_enabled() && !g_map_memory.baked && !g_map_memory.from_file && g_nav.surveyed && g_bounds_checked &&
        (!g_surf.ready || g_nav_lanes.complete) &&
        g_nav.pruned_count == g_nav.count) {
        g_map_memory.baked = true;
        char line[240];
        if (kept > 0 || g_training.link_count > 0 || g_nav.fall_count > 0) {
            csnzprintf(line, sizeof(line), "botsim BAKE map=%ld terrain=%08lx failed doubts=%d trained=%ld falls=%ld\n",
                g_map_memory.map_id, g_map_memory.terrain, kept, g_training.link_count, g_nav.fall_count);
        } else {
            header->matches = 0;
            header->fall_count = 0;
            header->doubt_count = 0;
            memset(header->doubts, 0, sizeof(header->doubts));
            header->layout = 0;
            header->engine = 0;
            memmove(out + count, tail, tail_bytes);
            unsigned int bake_size = (unsigned int)(sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * count) +
                tail_bytes;
            char name[80];
            csnzprintf(name, sizeof(name), "bot_nav_bake/map%ld_t%08lx.nav", g_map_memory.map_id, g_map_memory.terrain);
            unsigned int bake_status = port_storage_data_write(name, g_map_file_buffer, bake_size);
            int edges = 0;
            for (int i = 0; i < count; i++)
                edges += out[i].neighbor_count;
            csnzprintf(line, sizeof(line), "botsim BAKE map=%ld terrain=%08lx file=%s waypoints=%d links=%d specials=%ld rects=%ld portals=%ld bytes=%u status=%u\n",
                g_map_memory.map_id, g_map_memory.terrain, name, count, edges, special_count,
                g_surf.ready ? g_surf.h.rect_count : 0L, g_surf.ready ? g_surf.h.portal_count : 0L, bake_size, bake_status);
        }
        port_write_error(line);
    }
    if (bot_log_enabled()) {
        char line[200];
        csnzprintf(line, sizeof(line), "mp-bots: map memory: wrote %s, %d waypoints, %d falls, %d doubts, match %ld, status %u\n",
            g_map_memory.name, count, (int)(g_nav.fall_count < 16 ? g_nav.fall_count : 16), kept, g_map_memory.matches, status);
        bot_log(line);
        if (g_training.link_count > 0 || g_training.seconds > 0) {
            int added = 0, jumped = 0, cannot = 0;
            for (long i = 0; i < g_training.link_count; i++) {
                added += (g_training.links[i].flags & _bot_train_link_added) != 0;
                jumped += (g_training.links[i].flags & _bot_train_link_jumped) != 0;
                cannot += (g_training.links[i].flags & _bot_train_link_bots_cannot) != 0;
            }
            csnzprintf(line, sizeof(line), "mp-bots: training: player watched %ld s on this layout; %ld links travelled (%d new to the map, %d with a jump, %d bots cannot do)\n",
                g_training.seconds, g_training.link_count, added, jumped, cannot);
            bot_log(line);
        }
    }
}

// Works out which layout is being played and reads what is remembered of it. True when the graph came from the file.
static bool bot_map_memory_begin(long current_tick)
{
    ++g_record_epoch;
    memset(&g_map_memory, 0, sizeof(g_map_memory));
    memset(&g_training, 0, sizeof(g_training));
    memset(&g_trainer, 0, sizeof(g_trainer));
    g_trainer.node = -1;
    g_train_use_valid = false;
    g_train_carry.pending = false;
    s_game_engine_globals *ge = game_engine_globals;
    if (!ge)
        return false;
    const c_map_variant *variant = &ge->runtime_map_variant;
    g_map_memory.map_id = variant->map_id;
    g_map_memory.layout = bot_map_layout_hash(variant);
    g_map_memory.engine = ge->game_engine_index;
    g_map_memory.terrain = bot_map_terrain_hash();
    g_map_memory.matches = 1;
    g_map_memory.source = "this machine";
    csnzprintf(g_map_memory.name, sizeof(g_map_memory.name), "bot_maps/map%ld_e%ld_%08lx.bin", g_map_memory.map_id,
        g_map_memory.engine, g_map_memory.layout);
    g_map_memory.active = true;

    unsigned int size = 0;
    unsigned int status = bot_sim_seed() != 0 ? 1u
        : port_storage_data_read(g_map_memory.name, g_map_file_buffer, sizeof(g_map_file_buffer), &size);
    const s_bot_map_file_header *header = (const s_bot_map_file_header *)g_map_file_buffer;
    const s_bot_waypoint *in = (const s_bot_waypoint *)(g_map_file_buffer + sizeof(s_bot_map_file_header));
    // (Sims only, HALO3_BOT_SIM_SURVEY=1: neither this machine's file nor the shipped map, but the level surveyed as it
    // loads, as a Forge map variant is - to test the survey itself.)
    bool sim_survey = bot_sim_enabled() && getenv("HALO3_BOT_SIM_SURVEY") != 0;
    // (And after pieces of a Forge map appeared some seconds into the match - "place at start: no" - the map is
    // surveyed again as it now stands, whatever was saved or shipped: see nav_ensure_built.)
    const bool forced = g_map_force_survey;
    g_map_force_survey = false;
    // Validate a personal file even on a forced survey so training and fall history can carry over.
    const char *why = (status != 0) ? "not played before" : sim_survey ? "surveyed afresh (sim)" : 0;
    long file_specials = 0;
    // What is kept of an older file when the map comes with the game: matches played and where bots fell.
    static s_bot_map_file_header s_older;
    bool older = false;
    // The personal file first; if it cannot be used as it is, the shipped map (once).
    for (int pass = 0; pass < 2; pass++) {
    if (pass == 1) {
        if (!why || bot_nav_bake_enabled() || sim_survey || forced)
            break;
        unsigned int shipped = bot_map_shipped_fill();
        if (shipped == 0)
            break;
        if (older) {
            s_bot_map_file_header *h = (s_bot_map_file_header *)g_map_file_buffer;
            h->matches = s_older.matches;
            h->fall_count = s_older.fall_count;
            memcpy(h->fall_pos, s_older.fall_pos, sizeof(h->fall_pos));
            memcpy(h->fall_dx, s_older.fall_dx, sizeof(h->fall_dx));
            memcpy(h->fall_dy, s_older.fall_dy, sizeof(h->fall_dy));
        }
        size = shipped;
        why = 0;
        g_map_memory.source = "shipped with the game";
    }
    if (why)
        ;
    else if (size < sizeof(s_bot_map_file_header) || header->magic != k_bot_map_file_magic ||
        (header->file_version != k_bot_map_file_version && header->file_version != 2) ||
        header->waypoint_size != (long)sizeof(s_bot_waypoint) ||
        header->max_neighbors != BOT_MAX_NEIGHBORS)
        why = "file from another version";
    else if (header->map_id != g_map_memory.map_id || header->layout != g_map_memory.layout ||
        header->engine != g_map_memory.engine)
        why = "file is for another layout";
    else if (header->count < 8 || header->count > BOT_MAX_WAYPOINTS ||
        size < sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * (unsigned int)header->count + sizeof(s_bot_training) ||
        header->doubt_count < 0 || header->doubt_count > BOT_MAP_MAX_DOUBTS)
        why = "file damaged";
    file_specials = 0;
    // (A file of version 2 has no special links. Its builder version is older too, so only what the player showed
    // is taken from it, below.)
    if (!why && header->file_version == 2) {
        if (size != sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * (unsigned int)header->count + sizeof(s_bot_training))
            why = "file damaged";
    } else if (!why) {
        const unsigned char *tail = (const unsigned char *)(in + header->count) + sizeof(s_bot_training);
        memcpy(&file_specials, tail, sizeof(file_specials));
        if (file_specials < 0 || file_specials > BOT_MAX_SPECIAL ||
            size < sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * (unsigned int)header->count + sizeof(s_bot_training) +
                sizeof(long) + sizeof(s_nav_special) * (unsigned int)file_specials)
            why = "file damaged";
    }
    if (!why) {
        const s_bot_training *training = (const s_bot_training *)(in + header->count);
        if (training->link_count < 0 || training->link_count > BOT_TRAIN_MAX_LINKS)
            why = "file damaged";
        for (long i = 0; !why && i < training->link_count; i++) {
            if (training->links[i].from < 0 || training->links[i].from >= header->count ||
                training->links[i].to < 0 || training->links[i].to >= header->count)
                why = "file damaged";
        }
    }
    if (!why) {
        for (int i = 0; i < header->count && !why; i++) {
            if (in[i].neighbor_count > BOT_MAX_NEIGHBORS)
                why = "file damaged";
            for (int k = 0; k < in[i].neighbor_count && !why; k++) {
                if (in[i].neighbors[k] < 0 || in[i].neighbors[k] >= header->count)
                    why = "file damaged";
            }
        }
    }
    if (!why && header->builder_version != k_bot_map_builder_version && pass == 1) {
        why = "the map shipped with the game was made under other rules";
    } else if (!why && pass == 0 && (forced || header->builder_version != k_bot_map_builder_version ||
        nav_lost_playable_floor(in, header->count) || bot_map_shipped_exists())) {
        // The graph is built again under the new rules, or comes with the game (the same for everyone: what bots
        // on this machine learned does not change it). What does not depend on the graph is kept: how many
        // matches, where bots fell, and everything the player showed (by position, onto the new graph).
        why = forced ? "surveyed again: cached floor no longer fits the level" :
            (header->builder_version != k_bot_map_builder_version) ?
            "learned under older rules; what the player showed is kept" :
            nav_lost_playable_floor(in, header->count) ? "no playable starts survived pruning" :
            "the map comes with the game; what the player showed is kept";
        older = true;
        memcpy(&s_older, header, sizeof(s_older));
        g_map_memory.matches = header->matches + 1;
        g_nav.fall_count = header->fall_count;
        memcpy(g_nav.fall_pos, header->fall_pos, sizeof(g_nav.fall_pos));
        memcpy(g_nav.fall_dx, header->fall_dx, sizeof(g_nav.fall_dx));
        memcpy(g_nav.fall_dy, header->fall_dy, sizeof(g_nav.fall_dy));
        const s_bot_training *training = (const s_bot_training *)(in + header->count);
        if (training->link_count > 0 || training->seconds > 0) {
            g_train_carry.pending = true;
            g_train_carry.count = header->count;
            for (int i = 0; i < header->count; i++) {
                g_train_carry.pos[i] = in[i].pos;
                g_train_carry.kind[i] = in[i].kind;
            }
            memcpy(&g_train_carry.training, training, sizeof(s_bot_training));
        }
    }
    if (!why)
        break;
    }
    if (bot_tele_on()) {
        char line[160];
        csnzprintf(line, sizeof(line), "botsim MS map=%ld engine=%ld terrain=%08lx src=%s\n", g_map_memory.map_id,
            g_map_memory.engine, g_map_memory.terrain,
            why ? "survey" : (g_map_memory.source[0] == 's' ? "shipped" : "file"));
        bot_tele_out(line);
    }
    if (why) {
        if (bot_log_enabled()) {
            char line[240];
            csnzprintf(line, sizeof(line), "mp-bots: map memory: learning %s (%s; terrain %08lx)\n", g_map_memory.name, why,
                g_map_memory.terrain);
            bot_log(line);
        }
        return false;
    }

    int count = header->count;
    unsigned int lane_offset = size;
    memcpy(&g_training, in + count, sizeof(g_training));
    g_nav_special_count = (int)file_specials;
    memcpy(g_nav_special, (const unsigned char *)(in + count) + sizeof(s_bot_training) + sizeof(long),
        sizeof(s_nav_special) * (size_t)file_specials);
    g_nav.surveyed = (file_specials > 0) || header->builder_version >= 5;
    // The floor (mp_bots_surface.inl), after the special links, when the file has it.
    {
        unsigned int spec_end = (unsigned int)(sizeof(s_bot_map_file_header) + sizeof(s_bot_waypoint) * (unsigned int)count +
            sizeof(s_bot_training) + sizeof(long) + sizeof(s_nav_special) * (unsigned int)file_specials);
        surf_reset();
        if (size >= spec_end + 4) {
            unsigned int block = 0;
            memcpy(&block, g_map_file_buffer + spec_end, 4);
            if (block <= size - spec_end - 4 &&
                surf_file_read(g_map_file_buffer + spec_end, block + 4, count))
                lane_offset = spec_end + block + 4;
        }
        surf_log(g_map_memory.source[0] == 's' ? "shipped" : "file");
    }
    memcpy(g_nav.nodes, in, sizeof(s_bot_waypoint) * count);
    memcpy(g_map_shadow, in, sizeof(s_bot_waypoint) * count);
    g_map_memory.shadow_count = count;
    g_nav.count = count;
    if (g_surf.ready && lane_offset < size &&
        nav_lane_read(g_map_file_buffer + lane_offset, size - lane_offset) && bot_tele_on()) {
        char report[128];
        csnzprintf(report, sizeof(report), "botsim LANES t=%ld map=%ld count=%d cache=1\n",
            current_tick, g_map_memory.map_id, g_nav_lanes.count);
        bot_tele_out(report);
    }
    g_nav.seeded_count = header->seeded_count;
    g_nav.connect_cursor = g_nav.seeded_count;
    g_nav.flood_cursor = count;
    g_nav.flood_done = true;
    g_nav.pruned_count = count;
    g_nav.vantage_cursor = count;
    g_nav.vantage_ready = true;
    g_nav.vantage_good = header->vantage_good;
    g_nav.step = header->step;
    g_nav.min_x = header->min_x; g_nav.max_x = header->max_x;
    g_nav.min_y = header->min_y; g_nav.max_y = header->max_y;
    g_nav.min_z = header->min_z; g_nav.max_z = header->max_z;
    g_nav.fall_count = header->fall_count;
    memcpy(g_nav.fall_pos, header->fall_pos, sizeof(g_nav.fall_pos));
    memcpy(g_nav.fall_dx, header->fall_dx, sizeof(g_nav.fall_dx));
    memcpy(g_nav.fall_dy, header->fall_dy, sizeof(g_nav.fall_dy));
    g_map_memory.doubt_count = header->doubt_count;
    memcpy(g_map_memory.doubts, header->doubts, sizeof(s_bot_map_doubt) * header->doubt_count);
    g_map_memory.matches = header->matches + 1;
    g_map_memory.from_file = true;
    g_map_memory.saved = true;
    g_map_memory.dirty = true; // the count of matches played, if nothing else
    if (bot_log_enabled()) {
        int edges = 0;
        for (int i = 0; i < count; i++)
            edges += g_nav.nodes[i].neighbor_count;
        char line[300];
        csnzprintf(line, sizeof(line), "mp-bots: map memory: known map %s (%s, terrain %08lx), %d waypoints, %d links, %ld special, %d falls, %d doubts, match %ld; trained %ld s, %ld links\n",
            g_map_memory.name, g_map_memory.source, g_map_memory.terrain, count, edges, (long)g_nav_special_count,
            (int)(g_nav.fall_count < 16 ? g_nav.fall_count : 16),
            g_map_memory.doubt_count, g_map_memory.matches, g_training.seconds, g_training.link_count);
        bot_log(line);
    }
    return true;
}

// Is this the trainer's machine? (Decided once.)
static bool bot_trainer_enabled(void)
{
    static int checked = -1;
    if (checked == -1) {
        checked = 0;
        if (bot_sim_enabled()) {
            // A simulation has no player. (HALO3_BOT_SIM_TRAINER=1 has the bot playing for the host watched in
            // their place, to test the recording.)
            const char *v = getenv("HALO3_BOT_SIM_TRAINER");
            checked = (v && v[0] && v[0] != '0') ? 1 : 0;
        } else {
            const char *v = getenv("HALO3_BOT_TRAINER");
            char text[8];
            unsigned int size = 0;
            unsigned int status = port_storage_data_read("bot_maps/trainer.txt", text, sizeof(text), &size);
            if ((v && v[0] && v[0] != '0') || status == 0 || size > 0 || status == 122 /* there, and longer than that */)
                checked = 1;
        }
        if (bot_log_enabled())
            bot_log(checked ? "mp-bots: training: this machine's player is being watched\n" : "mp-bots: training: off\n");
    }
    return checked != 0;
}

// The unit of the player at this machine, or NONE.
static long bot_trainer_unit(void)
{
    s_player_mapping_globals *users = player_mapping_globals;
    if (!users)
        return NONE;
    for (int u = 0; u < 4; u++) {
        if (users->output_user_player_mapping[u] != NONE)
            return users->output_user_unit_mapping[u];
    }
    return NONE;
}

static void bot_train_use_rebuild(void)
{
    memset(g_train_use, 0, sizeof(g_train_use));
    for (long i = 0; i < g_training.link_count; i++) {
        const s_bot_train_link &l = g_training.links[i];
        if (l.from < 0 || l.from >= g_nav.count)
            continue;
        const s_bot_waypoint &wp = g_nav.nodes[l.from];
        for (int k = 0; k < wp.neighbor_count; k++) {
            if (wp.neighbors[k] == l.to)
                g_train_use[l.from][k] = (unsigned char)(l.uses > 255 ? 255 : l.uses);
        }
    }
    g_train_use_valid = true;
}

// The shortest way from a to b by at most three links and no longer than `limit`. Fills `way` with the waypoints
// after a, in order (b last) and returns how many; 0 when there is none.
static int nav_short_way(int a, int b, float limit, int *way)
{
    int best_n = 0;
    float best_len = limit;
    const s_bot_waypoint &wa = g_nav.nodes[a];
    for (int i = 0; i < wa.neighbor_count; i++) {
        int n1 = wa.neighbors[i];
        float d1 = vec_dist(wa.pos, g_nav.nodes[n1].pos);
        if (d1 > best_len)
            continue;
        if (n1 == b) {
            best_len = d1;
            best_n = 1;
            way[0] = b;
            continue;
        }
        const s_bot_waypoint &w1 = g_nav.nodes[n1];
        for (int j = 0; j < w1.neighbor_count; j++) {
            int n2 = w1.neighbors[j];
            if (n2 == a)
                continue;
            float d2 = d1 + vec_dist(w1.pos, g_nav.nodes[n2].pos);
            if (d2 > best_len)
                continue;
            if (n2 == b) {
                best_len = d2;
                best_n = 2;
                way[0] = n1;
                way[1] = b;
                continue;
            }
            const s_bot_waypoint &w2 = g_nav.nodes[n2];
            for (int k = 0; k < w2.neighbor_count; k++) {
                if (w2.neighbors[k] != b)
                    continue;
                float d3 = d2 + vec_dist(w2.pos, g_nav.nodes[b].pos);
                if (d3 <= best_len) {
                    best_len = d3;
                    best_n = 3;
                    way[0] = n1;
                    way[1] = n2;
                    way[2] = b;
                }
            }
        }
    }
    return best_n;
}

// The record of the player using the link from -> to (made if there is none), with `uses` more uses.
static s_bot_train_link *bot_train_count_link(int from, int to, long uses, unsigned char flags)
{
    s_bot_train_link *l = bot_train_find_link(from, to);
    if (!l) {
        if (g_training.link_count >= BOT_TRAIN_MAX_LINKS)
            return 0;
        l = &g_training.links[g_training.link_count++];
        l->from = (short)from;
        l->to = (short)to;
        l->uses = 0;
        l->flags = 0;
        l->lift_offset = 0;
    }
    uses += l->uses;
    l->uses = (unsigned short)(uses > 65535 ? 65535 : uses);
    l->flags |= flags;
    return l;
}

// The player went from one waypoint to another that the graph has no link between. The player was not walking the
// straight line between the two waypoints, only passing nearest each in turn: where the graph knows a short way
// between them, that is the way the player went, and its links are the ones used. (A straight link would be one
// the builder had turned down, as a rule for running too near a wall.) Not for a jump to another level: that is a
// way of its own. True when the use was counted along a way the graph has.
static bool bot_train_count_way(int from, int to, long uses, bool jumped)
{
    const real_point3d &a = g_nav.nodes[from].pos, &b = g_nav.nodes[to].pos;
    if (jumped && fabsf(b.z - a.z) >= 0.4f)
        return false;
    int way[3];
    int n = nav_short_way(from, to, vec_dist(a, b) * 1.7f + 0.6f, way);
    if (n < 2)
        return false;
    int at = from;
    for (int i = 0; i < n; i++) {
        bot_train_count_link(at, way[i], uses, 0);
        at = way[i];
    }
    return true;
}

// Is a way the player went one to give the bots as a link? (Not when bots have failed at it in two matches, and
// not when it climbs more than one jump can.)
static bool bot_train_link_for_bots(const s_bot_train_link &l)
{
    if (l.flags & _bot_train_link_bots_cannot)
        return false;
    if (g_nav.nodes[l.from].kind == 5 || g_nav.nodes[l.to].kind == 5)
        return false;
    return g_nav.nodes[l.to].pos.z - g_nav.nodes[l.from].pos.z <= k_bot_train_jump_rise;
}

static void nav_grow_box(const real_point3d &q)
{
    if (q.x - 5.0f < g_nav.min_x) g_nav.min_x = q.x - 5.0f;
    if (q.x + 5.0f > g_nav.max_x) g_nav.max_x = q.x + 5.0f;
    if (q.y - 5.0f < g_nav.min_y) g_nav.min_y = q.y - 5.0f;
    if (q.y + 5.0f > g_nav.max_y) g_nav.max_y = q.y + 5.0f;
    if (q.z - 3.0f < g_nav.min_z) g_nav.min_z = q.z - 3.0f;
    if (q.z + 5.0f > g_nav.max_z) g_nav.max_z = q.z + 5.0f;
}

// The waypoint of the graph now in use that stands for a place in the old one: the nearest on that level within
// `reach`, or -1.
static int bot_train_carry_near(const real_point3d &p, float reach)
{
    int best = -1;
    float best_d2 = reach * reach;
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5 || fabsf(wp.pos.z - p.z) > 1.0f)
            continue;
        float dx = wp.pos.x - p.x, dy = wp.pos.y - p.y;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

// The same, exactly: a waypoint within half a pace of the place, added to the graph if there is none.
static int bot_train_carry_exact(const real_point3d &p, int *added)
{
    int n = bot_train_carry_near(p, 0.6f);
    if (n >= 0 && fabsf(g_nav.nodes[n].pos.z - p.z) <= 0.4f)
        return n;
    if (g_nav.count >= BOT_MAX_WAYPOINTS - 24)
        return -1;
    int prev = g_nav.count;
    n = nav_try_add_point(p, 3, 0.6f, false);
    if (n >= prev) {
        nav_connect_node(n, g_nav.step * 1.8f);
        nav_grow_box(g_nav.nodes[n].pos);
        (*added)++;
    }
    return (n >= 0 && g_nav.nodes[n].kind != 5) ? n : -1;
}

// Puts what the player showed on the old graph onto the one just built. A link between two old waypoints becomes
// the link between the new waypoints standing nearest them when the new graph has that link. When it has not (the
// player's way is one the builder still does not find), the old waypoints themselves go into the new graph, so the
// link is where the player walked and not somewhere near it.
static void bot_train_carry_apply(void)
{
    if (!g_train_carry.pending)
        return;
    g_train_carry.pending = false;
    static short near_node[BOT_MAX_WAYPOINTS];
    const s_bot_training &old = g_train_carry.training;
    int count = g_train_carry.count;
    float reach = g_nav.step * 0.9f;
    if (reach < 1.2f)
        reach = 1.2f;
    for (int i = 0; i < count; i++)
        near_node[i] = (short)((g_train_carry.kind[i] != 5) ? bot_train_carry_near(g_train_carry.pos[i], reach) : -1);

    g_training.seconds += old.seconds;
    for (int i = 0; i < count; i++) {
        int n = near_node[i];
        if (n < 0)
            continue;
        long v = (long)g_training.visits[n] + old.visits[i], d = (long)g_training.dwell[n] + old.dwell[i];
        g_training.visits[n] = (unsigned short)(v > 65535 ? 65535 : v);
        g_training.dwell[n] = (unsigned short)(d > 65535 ? 65535 : d);
    }

    int kept = 0, by_way = 0, same = 0, lacked = 0, lost = 0, added_nodes = 0;
    for (long i = 0; i < old.link_count; i++) {
        const s_bot_train_link &o = old.links[i];
        if (o.from < 0 || o.from >= count || o.to < 0 || o.to >= count ||
            g_train_carry.kind[o.from] == 5 || g_train_carry.kind[o.to] == 5)
        {
            lost++;
            continue;
        }
        int a = near_node[o.from], b = near_node[o.to];
        bool jumped = (o.flags & _bot_train_link_jumped) != 0;
        if (a >= 0 && a == b) {
            same++; // one place, on the new graph
            continue;
        }
        if (!(o.flags & _bot_train_link_lift) && a >= 0 && b >= 0 && !bot_map_has_link(g_nav.nodes[a], b) &&
            bot_train_count_way(a, b, o.uses, jumped)) {
            by_way++;
            continue;
        }
        // (Not onto a surveyed map: that has every way a player can go already, and is the same for everyone.)
        if (!g_nav.surveyed && (a < 0 || b < 0 || !bot_map_has_link(g_nav.nodes[a], b))) {
            a = bot_train_carry_exact(g_train_carry.pos[o.from], &added_nodes);
            b = bot_train_carry_exact(g_train_carry.pos[o.to], &added_nodes);
        }
        if (a < 0 || b < 0 || a == b) {
            lost++;
            continue;
        }
        s_bot_train_link *l = bot_train_count_link(a, b, o.uses,
            (unsigned char)(o.flags & (_bot_train_link_jumped | _bot_train_link_bots_cannot | _bot_train_link_lift)));
        if (!l) {
            lost++;
            continue;
        }
        if (o.flags & _bot_train_link_lift) {
            real_point3d entry = bot_lift_entry(g_train_carry.pos[o.from], o.lift_offset);
            l->lift_offset = bot_lift_offset(g_nav.nodes[a].pos, entry);
        }
        kept++;
        if (!bot_map_has_link(g_nav.nodes[a], b)) {
            lacked++;
            if (bot_train_link_for_bots(*l) && !g_nav.surveyed) {
                nav_add_edge(a, b);
                if (bot_map_has_link(g_nav.nodes[a], b))
                    l->flags |= _bot_train_link_added;
            }
        }
    }
    g_train_use_valid = false;
    g_map_memory.dirty = true;
    if (bot_log_enabled()) {
        char line[240];
        csnzprintf(line, sizeof(line), "mp-bots: training: carried onto the rebuilt map: of %ld ways the player went, %d are links of it, %d follow a short way it has, %d are one place now, %d it did not have (%d waypoints added), %d lost; %ld s\n",
            old.link_count, kept - lacked, by_way, same, lacked, added_nodes, lost, old.seconds);
        bot_log(line);
    }
}

// The player went from one waypoint to another.
static void bot_train_note_link(int from, int to, bool jumped)
{
    if (g_nav.nodes[from].kind == 7 || g_nav.nodes[to].kind == 7)
        return; // (on a big vehicle: somewhere else next match)
    g_train_use_valid = false;
    g_map_memory.dirty = true;
    if (!bot_map_has_link(g_nav.nodes[from], to) && !bot_train_find_link(from, to) &&
        bot_train_count_way(from, to, 1, jumped))
        return;
    s_bot_train_link *l = bot_train_count_link(from, to, 1, jumped ? _bot_train_link_jumped : 0);
    if (!l)
        return;
    // A way the graph did not have: it does now.
    if (bot_train_link_for_bots(*l) && !bot_map_has_link(g_nav.nodes[from], to) && !g_nav.surveyed) {
        nav_add_edge(from, to);
        if (bot_map_has_link(g_nav.nodes[from], to)) {
            l->flags |= _bot_train_link_added;
            if (bot_log_enabled()) {
                char line[160];
                csnzprintf(line, sizeof(line), "mp-bots: training: new link %d -> %d (%d,%d,%d to %d,%d,%d)%s\n", from, to,
                    (int)(g_nav.nodes[from].pos.x * 100.0f), (int)(g_nav.nodes[from].pos.y * 100.0f),
                    (int)(g_nav.nodes[from].pos.z * 100.0f), (int)(g_nav.nodes[to].pos.x * 100.0f),
                    (int)(g_nav.nodes[to].pos.y * 100.0f), (int)(g_nav.nodes[to].pos.z * 100.0f), jumped ? ", a jump" : "");
                bot_log(line);
            }
            // The play log: the way the player showed, and why the bots' own test of it says no (g_nav_edge_why: 1
            // out of range, 5 no floor, 44 a floor in between, 41 blocked, 42 a third thing to jump, 43 no room over a
            // step, 6 too high or steep, 45 the map's edge; `at` how many steps along).
            if (bot_tele_on()) {
                bool ab = false, ba = false;
                nav_test_edge(from, to, &ab, &ba);
                const real_point3d &a = g_nav.nodes[from].pos, &b = g_nav.nodes[to].pos;
                char line[224];
                csnzprintf(line, sizeof(line), "botsim TL from=%d fx=%d fy=%d fz=%d to=%d tx=%d ty=%d tz=%d jumped=%d why=%d at=%d ab=%d ba=%d\n",
                    from, (int)(a.x * 100.0f), (int)(a.y * 100.0f), (int)(a.z * 100.0f), to, (int)(b.x * 100.0f),
                    (int)(b.y * 100.0f), (int)(b.z * 100.0f), jumped ? 1 : 0, g_nav_edge_why, g_nav_edge_at, ab ? 1 : 0,
                    ba ? 1 : 0);
                bot_tele_out(line);
            }
        }
    }
    g_train_use_valid = false;
    g_map_memory.dirty = true;
}

// Watches the player for a tick.
static void bot_train_tick(long now_tick)
{
    if (!bot_trainer_enabled() || !g_map_memory.active || !bot_map_graph_settled())
        return;
    long unit_index = bot_trainer_unit();
    unit_datum *unit = (unit_index != NONE)
        ? (unit_datum *)object_try_and_get_unsafe_and_verify_type(unit_index, _object_mask_unit) : 0;
    bool fresh = (now_tick - g_trainer.last_tick != 1);
    g_trainer.last_tick = now_tick;
    // Dead, or riding in something: nothing to learn about walking.
    if (!unit || unit->object.parent_object_index != NONE) {
        g_trainer.node = -1;
        return;
    }
    const real_point3d pos = unit->object.relative_position;
    float moved = sqrtf(vec_dist_sq(pos, g_trainer.last_pos));
    g_trainer.last_pos = pos;
    if (fresh || moved > 1.2f) { // spawned, or carried somewhere by a teleporter
        g_trainer.node = -1;
        g_trainer.air_ticks = 0;
        g_trainer.jumped = false;
        return;
    }
    if (++g_trainer.ticks >= 30) {
        g_trainer.ticks = 0;
        g_training.seconds++;
    }
    real_point3d feet = { pos.x, pos.y, pos.z + 0.3f };
    real_vector3d under = { 0.0f, 0.0f, -0.6f };
    if (!bot_ray_solid(feet, under, unit_index, 0)) {
        if (++g_trainer.air_ticks >= 6)
            g_trainer.jumped = true;
        return;
    }
    g_trainer.air_ticks = 0;

    // The waypoint the player is at: the nearest one on this level, staying with the one they were at until
    // another is clearly nearer.
    float r = g_nav.step * 0.9f;
    if (r < 1.2f)
        r = 1.2f;
    int best = -1;
    float best_d2 = r * r, held_d2 = 1.0e30f;
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5 || fabsf(wp.pos.z - pos.z) > 1.0f)
            continue;
        float dx = wp.pos.x - pos.x, dy = wp.pos.y - pos.y;
        float d2 = dx * dx + dy * dy;
        if (i == g_trainer.node)
            held_d2 = d2;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    if (best >= 0 && g_trainer.node >= 0 && best != g_trainer.node && held_d2 < r * r &&
        sqrtf(held_d2) - sqrtf(best_d2) < 0.25f)
    {
        best = g_trainer.node;
    }
    if (best < 0) {
        // Ground the graph does not know (it is added from the player's position, below). The link from where
        // they left it is still good for a few seconds.
        if (g_trainer.node >= 0 && now_tick - g_trainer.node_tick > 150)
            g_trainer.node = -1;
        return;
    }
    if (best != g_trainer.node) {
        if (g_trainer.node >= 0 && now_tick - g_trainer.node_tick <= 150) {
            const real_point3d &a = g_nav.nodes[g_trainer.node].pos, &b = g_nav.nodes[best].pos;
            float dx = b.x - a.x, dy = b.y - a.y;
            float reach = g_nav.step * 2.4f;
            // (Further apart than that and it was not one stride of a route: a man cannon, a lift.)
            if (dx * dx + dy * dy <= reach * reach && fabsf(b.z - a.z) <= 3.2f)
                bot_train_note_link(g_trainer.node, best, g_trainer.jumped);
        }
        if (g_training.visits[best] < 65535)
            g_training.visits[best]++;
        g_trainer.node = best;
        g_trainer.still_ticks = 0;
        g_map_memory.dirty = true;
    }
    g_trainer.node_tick = now_tick;
    g_trainer.jumped = false;
    if (moved < 0.01f) {
        if (++g_trainer.still_ticks >= 30) {
            g_trainer.still_ticks = 0;
            if (g_training.dwell[best] < 65535)
                g_training.dwell[best]++;
            g_map_memory.dirty = true;
        }
    }
}

// In a simulation started on a map the player has been watched on: what the builder's own link test makes of each
// way the player went, and of each link bots gave up on. ("botsim L" and "botsim Q" lines, read by linkdiag.py.)
static void bot_train_log_links(void)
{
    if (!bot_sim_enabled() || !bot_log_enabled())
        return;
    char line[240];
    for (long i = 0; i < g_training.link_count; i++) {
        const s_bot_train_link &l = g_training.links[i];
        const real_point3d &a = g_nav.nodes[l.from].pos, &b = g_nav.nodes[l.to].pos;
        bool ab = false, ba = false;
        nav_test_edge(l.from, l.to, &ab, &ba);
        csnzprintf(line, sizeof(line), "botsim L %d %d %d %d %d %d %d %d uses=%d flags=%d why=%d at=%d ab=%d ba=%d nb=%d\n", l.from, l.to,
            (int)(a.x * 100.0f), (int)(a.y * 100.0f), (int)(a.z * 100.0f), (int)(b.x * 100.0f), (int)(b.y * 100.0f),
            (int)(b.z * 100.0f), l.uses, l.flags, g_nav_edge_why, g_nav_edge_at, ab ? 1 : 0, ba ? 1 : 0,
            g_nav.nodes[l.from].neighbor_count);
        bot_log(line);
    }
    for (int i = 0; i < g_map_memory.doubt_count; i++) {
        const s_bot_map_doubt &d = g_map_memory.doubts[i];
        if (d.from < 0 || d.from >= g_nav.count || d.to >= g_nav.count)
            continue;
        const real_point3d &a = g_nav.nodes[d.from].pos;
        if (d.to < 0) {
            csnzprintf(line, sizeof(line), "botsim Q %d -1 %d %d %d 0 0 0 matches=%d walked=0 why=0 at=0 ab=0 ba=0\n", d.from,
                (int)(a.x * 100.0f), (int)(a.y * 100.0f), (int)(a.z * 100.0f), d.matches);
        } else {
            const real_point3d &b = g_nav.nodes[d.to].pos;
            bool ab = false, ba = false;
            nav_test_edge(d.from, d.to, &ab, &ba);
            const s_bot_train_link *shown = bot_train_find_link(d.from, d.to);
            csnzprintf(line, sizeof(line), "botsim Q %d %d %d %d %d %d %d %d matches=%d walked=%d why=%d at=%d ab=%d ba=%d\n", d.from, d.to,
                (int)(a.x * 100.0f), (int)(a.y * 100.0f), (int)(a.z * 100.0f), (int)(b.x * 100.0f), (int)(b.y * 100.0f),
                (int)(b.z * 100.0f), d.matches, shown ? shown->uses : 0, g_nav_edge_why, g_nav_edge_at, ab ? 1 : 0, ba ? 1 : 0);
        }
        bot_log(line);
    }
}

// Does the map carry the campaign AI's own pathfinding data? (Logged once a match: the answer decides whether the
// engine's pathfinder could be used here at all.)
static void bot_map_log_engine_pathfinding(void)
{
    if (!bot_log_enabled() || !global_scenario)
        return;
    for (long b = 0; b < 16; b++) {
        if (!structure_bsp_is_active(b))
            continue;
        const structure_bsp *bsp = global_structure_bsp_get(b);
        if (!bsp)
            continue;
        long sectors = 0, links = 0, hints = 0;
        if (bsp->pathfinding_data.count > 0 && bsp->pathfinding_data.address) {
            const pathfinding_data *data = (const pathfinding_data *)bsp->pathfinding_data.address;
            sectors = data->sectors.count;
            links = data->sector_links.count;
            hints = data->hints.count;
        }
        char line[200];
        csnzprintf(line, sizeof(line), "mp-bots: engine pathfinding: bsp %ld has %ld data block(s): %ld sectors, %ld links, %ld hints; scenario ai pathfinding blocks %ld\n",
            b, (long)bsp->pathfinding_data.count, sectors, links, hints, (long)global_scenario->ai_pathfinding_data.count);
        bot_log(line);
    }
}

// The old way of making the bots' map, kept for when the survey cannot be made (no player start to spread from):
// waypoints seeded at the player starts and weapons, grown outwards by probing the ground a step at a time.
static void nav_seed_probe(void)
{
    // 1. Seed from all player starting locations in the scenario.
    if (global_scenario->players.address && global_scenario->players.count > 0) {
        const scenario_player *locs =
            (const scenario_player *)global_scenario->players.address;
        long n = global_scenario->players.count;
        for (long i = 0; i < n && g_nav.count < 150; i++)
            nav_try_add_point(locs[i].position, 0, 2.0f, true);
    }

    // 2. Seed from loose weapons and equipment on the map (places players actually go).
    s_data_array *objs = tls_object_header_data();
    if (objs && objs->data) {
        long limit = objs->count;
        if (limit > 2048) limit = 2048;
        for (long i = 0; i < limit && g_nav.count < 220; i++) {
            const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
            if (!hdr || hdr->identifier == 0 || !hdr->datum)
                continue;
            if (hdr->type == _object_type_weapon || hdr->type == _object_type_equipment) {
                const object_datum *obj = (const object_datum *)hdr->datum;
                if (obj->parent_object_index == NONE)
                    nav_try_add_point(obj->relative_position, 1, 2.0f, true);
            }
        }
    }
    g_nav.seeded_count = g_nav.count;
    g_nav.connect_cursor = 0;
    // The graph grows from the seeds but stays inside a box around them: the playable part of the map.
    if (g_nav.count > 0) {
        g_nav.min_x = g_nav.max_x = g_nav.nodes[0].pos.x;
        g_nav.min_y = g_nav.max_y = g_nav.nodes[0].pos.y;
        g_nav.min_z = g_nav.max_z = g_nav.nodes[0].pos.z;
        for (int i = 1; i < g_nav.count; i++) {
            const real_point3d &q = g_nav.nodes[i].pos;
            if (q.x < g_nav.min_x) g_nav.min_x = q.x;
            if (q.x > g_nav.max_x) g_nav.max_x = q.x;
            if (q.y < g_nav.min_y) g_nav.min_y = q.y;
            if (q.y > g_nav.max_y) g_nav.max_y = q.y;
            if (q.z < g_nav.min_z) g_nav.min_z = q.z;
            if (q.z > g_nav.max_z) g_nav.max_z = q.z;
        }
        // A small map of walkways and rooms needs its waypoints close together to follow them; a big open one
        // does not, and has too much ground for that.
        float area = (g_nav.max_x - g_nav.min_x) * (g_nav.max_y - g_nav.min_y);
        g_nav.step = clampf(sqrtf(area / 1000.0f), 1.25f, 2.5f);
        g_nav.min_x -= 5.0f; g_nav.max_x += 5.0f;
        g_nav.min_y -= 5.0f; g_nav.max_y += 5.0f;
        g_nav.min_z -= 3.0f; g_nav.max_z += 5.0f;
    }
}

#include "mp_bots_survey.inl"
#include "mp_bots_discovery.inl"

// The survey is done: its waypoints and links are the bots' map. The rest of the way a map is made (dead ends left
// out, positions scored, the player's training put on, written to the map memory) follows as for any other.
static void nav_survey_install(void)
{
    surf_build();
    g_nav.surveyed = true;
    g_nav.step = g_sv.spacing;
    g_nav.seeded_count = g_nav.count;
    g_nav.connect_cursor = g_nav.count;
    g_nav.flood_cursor = g_nav.count;
    g_nav.flood_done = true;
    g_nav.pruned_count = 0;
    g_nav.vantage_cursor = 0;
    g_nav.vantage_ready = false;
    if (g_nav.count > 0) {
        g_nav.min_x = g_nav.max_x = g_nav.nodes[0].pos.x;
        g_nav.min_y = g_nav.max_y = g_nav.nodes[0].pos.y;
        g_nav.min_z = g_nav.max_z = g_nav.nodes[0].pos.z;
        for (int i = 1; i < g_nav.count; i++) {
            const real_point3d &q = g_nav.nodes[i].pos;
            if (q.x < g_nav.min_x) g_nav.min_x = q.x;
            if (q.x > g_nav.max_x) g_nav.max_x = q.x;
            if (q.y < g_nav.min_y) g_nav.min_y = q.y;
            if (q.y > g_nav.max_y) g_nav.max_y = q.y;
            if (q.z < g_nav.min_z) g_nav.min_z = q.z;
            if (q.z > g_nav.max_z) g_nav.max_z = q.z;
        }
        g_nav.min_x -= 5.0f; g_nav.max_x += 5.0f;
        g_nav.min_y -= 5.0f; g_nav.max_y += 5.0f;
        g_nav.min_z -= 3.0f; g_nav.max_z += 5.0f;
    }
}

static void director_invalidate();
static void spatial_reset();

static void nav_ensure_built(long current_tick)
{
    const s_walk_rays walking;
    long scenario_key = (long)(size_t)global_scenario;
    if (scenario_key == 0)
        return;
    // Rebuild on new map or new match (game_time restarted). The clock is watched here, every tick: on a surveyed map
    // nothing else moves last_trail_tick on, so two matches in a row on one level (two Forge variants of Sandbox) were
    // played on the first one's map.
    static long s_seen_tick = -1;
    bool restarted = (s_seen_tick >= 0 && current_tick < s_seen_tick - 60);
    s_seen_tick = current_tick;
    // More of the map some seconds in: a Forge map's pieces set not to be placed at the start (floors and walls that
    // appear in mid-air 10-15 s into the match) were not there when the map was made. In the first minute, every
    // three seconds, the solid objects are counted again (from 1.5 s in, when everything placed at the start is
    // there); more of them than before, and the map is made again from the level as it now stands. (A count, not the
    // hash: a crate knocked about by a grenade is not a new piece of the map.) At most three times a match.
    static unsigned long s_solid_base;
    static int s_regrowths;
    if (restarted || g_nav.built_for_scenario != scenario_key) {
        s_regrowths = 0;
        g_map_force_survey = false;
    }
    bool grown = false;
    if (!restarted && g_nav.built_for_scenario == scenario_key && g_map_memory.active && !bot_nav_bake_enabled() &&
        current_tick >= 45 && current_tick <= 1800 && (current_tick % 90) == 45 && s_regrowths < 3)
    {
        unsigned long n = 0;
        bot_map_terrain_hash(&n);
        if (current_tick == 45) {
            s_solid_base = n;
        } else if (n >= s_solid_base + 5) {
            // (Five or more: a player's deployable cover is a solid object too, one at a time; a Forge map's late
            // pieces come in by the dozen.)
            if (bot_tele_on()) {
                char line[120];
                csnzprintf(line, sizeof(line), "botsim REGROW t=%ld solids=%lu was=%lu\n", current_tick, n, s_solid_base);
                bot_tele_out(line);
            }
            s_solid_base = n;
            s_regrowths++;
            g_map_force_survey = true;
            grown = true;
        }
    }
    if (g_nav.built_for_scenario != scenario_key || current_tick < g_nav.last_trail_tick - 60 || restarted || grown ||
        g_map_force_survey) {
        // (What was learned in the match just left, if it never got written.)
        if (g_map_memory.active && g_map_memory.dirty && g_map_memory.saved)
            bot_map_memory_save(current_tick);
        memset(&g_nav, 0, sizeof(g_nav));
        leg_reset();
        journey_reset_match();
        g_special_indexed = -1;
        g_phys.read = false;
        spatial_reset();
        director_invalidate();
        g_bounds_scenario = 0; // same level can have a different graph on the next layout
        for (auto &b : g_brains) {
            b.motion = {};
            b.route_len = b.surf_rect_count = b.surf_pt_count = b.veh_route_count = 0;
            b.route_tick = b.veh_route_tick = b.hold_until_tick = b.regroup_until_tick = 0;
            b.hold_node = b.fight_spot_node = b.lane_node = -1;
            b.veh_route_at = b.stuck_escape_ticks = b.leap_kind = 0;
            b.veh_route_complete = b.hold_on_arrival = b.surf_on = false;
            memset(b.unreach_until, 0, sizeof(b.unreach_until));
            b.route_from_node = b.route_step_node = b.goal_node = b.veh_goal_node = -1;
        }
        g_nav_special_count = 0;
        nav_lanes_clear();
        nav_discovery_reset();
        surf_reset();
        g_sv.phase = 0;
        memset(g_nav_why, 0, sizeof(g_nav_why));
        memset(g_action_spots_live, 0, sizeof(g_action_spots_live));
        g_action_scan_tick = -1;
        g_nav.built_for_scenario = scenario_key;
        g_nav.step = 2.5f;
        g_nav.last_trail_tick = current_tick;
        g_nav.last_connect_tick = current_tick - 1;
        bot_map_log_engine_pathfinding();
        // A map the bots have played before: they know it already.
        if (bot_map_memory_begin(current_tick)) {
            // (What the player showed on an older map of this layout, put onto the shipped one.)
            bot_train_carry_apply();
            bot_train_log_links();
            return;
        }

        // The bots' map is made by surveying the level (mp_bots_survey.inl), a few milliseconds a tick.
        sv_begin(current_tick);
        return;
    }

    // The survey, until it is done. If it cannot be made, the old way.
    if (g_sv.phase >= 1 && g_sv.phase <= 3) {
        if (!sv_step(current_tick))
            return;
        if (g_sv.phase == 4) {
            nav_survey_install();
        } else {
            g_nav.count = 0;
            g_nav_special_count = 0;
            nav_seed_probe();
        }
    }

    // 3. Work out which seeded waypoints connect, a few per tick so a big map does not hitch the start of the
    //    match (each pair costs a dozen or so collision rays). Bots walk straight at their goals until it is done,
    //    about half a second.
    if (g_nav.connect_cursor < g_nav.seeded_count) {
        if (g_nav.last_connect_tick != current_tick) {
            g_nav.last_connect_tick = current_tick;
            for (int budget = 0; budget < 4 && g_nav.connect_cursor < g_nav.seeded_count; budget++) {
                int idx = g_nav.connect_cursor++;
                for (int j = idx + 1; j < g_nav.seeded_count; j++)
                    nav_connect_pair(idx, j);
            }
            if (g_nav.connect_cursor >= g_nav.seeded_count && bot_log_enabled()) {
                int edges = 0, isolated = 0;
                for (int i = 0; i < g_nav.count; i++) {
                    edges += g_nav.nodes[i].neighbor_count;
                    if (g_nav.nodes[i].neighbor_count == 0)
                        isolated++;
                }
                char line[128];
                csnzprintf(line, sizeof(line), "mp-bots: nav graph ready: %d waypoints, %d one-way links, %d unconnected\n",
                    g_nav.count, edges, isolated);
                bot_log(line);
            }
        }
        return;
    }

    // 3a. Grow the graph over the walkable ground around the seeds, two waypoints' worth per tick (a few hundred
    //     collision rays). A large map takes ten to twenty seconds; bots use what there is so far meanwhile. Later
    //     additions (step 4) are grown from in the same way.
    bool worked = false;
    long rays_before = g_static_rays;
    while (g_nav.flood_cursor < g_nav.count && g_nav.count < BOT_MAX_WAYPOINTS - 24 &&
        g_static_rays - rays_before < 500)
    {
        worked = true;
        nav_flood_expand(g_nav.flood_cursor++);
    }
    if (!g_nav.flood_done) {
        if (g_nav.flood_cursor < g_nav.count && g_nav.count < BOT_MAX_WAYPOINTS - 24)
            return;
        g_nav.flood_done = true;
        if (bot_log_enabled()) {
            int edges = 0, isolated = 0;
            for (int i = 0; i < g_nav.count; i++) {
                edges += g_nav.nodes[i].neighbor_count;
                if (g_nav.nodes[i].neighbor_count == 0)
                    isolated++;
            }
            char line[288];
            csnzprintf(line, sizeof(line), "mp-bots: nav graph grown: %d waypoints (%d seeds) %d/100 apart, %d one-way links, %d unconnected, tick %ld; turned down: box %d, no ground %d, covered %d, headroom %d, wall %d, gap %d, steep %d; kept %d\n",
                g_nav.count, g_nav.seeded_count, (int)(g_nav.step * 100.0f), edges, isolated, current_tick, g_nav_why[0], g_nav_why[1],
                g_nav_why[2], g_nav_why[3], g_nav_why[4], g_nav_why[5], g_nav_why[6], g_nav_why[7]);
            bot_log(line);
        }
    }

    // The boundary pass can be the only route to an apparently isolated
    // platform. Do not destroy its owner before that pass can inspect it.
    const bool awaiting_lanes = g_nav.surveyed && g_surf.ready && g_phys.read && !g_nav_lanes.complete;
    if (!awaiting_lanes && g_nav.flood_cursor >= g_nav.count && g_nav.pruned_count != g_nav.count) {
        g_nav.pruned_count = g_nav.count;
        nav_prune_dead_ends();
        if (g_nav.vantage_ready && !g_map_memory.saved)
            bot_map_memory_save(current_tick);
    }

    // 3b. Score each waypoint as a position to hold, a few per tick (and any added later, as they come).
    if (!worked && g_nav.vantage_cursor < g_nav.count) {
        worked = true;
        while (g_nav.vantage_cursor < g_nav.count && g_static_rays - rays_before < 400)
            nav_score_node(g_nav.vantage_cursor++);
        if (g_nav.vantage_cursor >= g_nav.count) {
            nav_finish_vantage();
            g_nav.vantage_ready = true;
            // (What the player showed on the graph this one replaces. It may add waypoints: they are grown from
            // and scored in their turn, and this is come back to.)
            bot_train_carry_apply();
            // A map just learned is written down at once.
            if (!g_map_memory.saved && !awaiting_lanes)
                bot_map_memory_save(current_tick);
        }
    }
    if (!g_nav.vantage_ready)
        return;
    // The player physics, for a map that was not surveyed this match (read once; logged as "botsim PH").
    if (!g_nav.phys_read)
        g_nav.phys_read = g_phys.read || bot_physics_read();
    // Bake mode: the map is written out once it has also been gone over for the edges of the map (and pruned again).
    if (bot_nav_bake_enabled() && !g_map_memory.baked && g_bounds_checked &&
        (!g_surf.ready || g_nav_lanes.complete) && g_nav.pruned_count == g_nav.count)
        bot_map_memory_save(current_tick);

    // 4. Periodically sample live moving grounded players to enrich the graph with real corridors, doorways & ramps!
    // (Not on a surveyed map: the survey has every place a player can get to already.)
    if (!g_nav.surveyed && current_tick - g_nav.last_trail_tick >= 30 && g_nav.count < BOT_MAX_WAYPOINTS) {
        g_nav.last_trail_tick = current_tick;
        s_data_array *players = tls_player_data();
        if (players && players->data) {
            c_data_iterator<player_datum> it;
            it.begin(players);
            while (it.next() && g_nav.count < BOT_MAX_WAYPOINTS) {
                player_datum *pl = it.get_datum();
                if (!pl || pl->unit_index == NONE)
                    continue;
                // (On the trainer's machine the map is added to from the trainer's steps alone.)
                if (bot_trainer_enabled() && pl->unit_index != bot_trainer_unit())
                    continue;
                object_datum *obj = (object_datum *)object_try_and_get_unsafe_and_verify_type(pl->unit_index, _object_mask_unit);
                if (!obj || obj->parent_object_index != NONE)
                    continue;
                // Only add if standing on solid ground (structure or Forge crate/platform).
                real_point3d check = obj->relative_position;
                check.z += 0.3f;
                real_vector3d down = { 0.0f, 0.0f, -0.6f };
                if (bot_ray_solid(check, down, pl->unit_index, 0)) {
                    int prev_count = g_nav.count;
                    int idx = nav_try_add_point(obj->relative_position, 3, g_nav.step * 0.88f, false);
                    if (idx >= prev_count) {
                        // A spot a player actually stood on that the graph had missed (a spawn area with no
                        // weapons near it, a ledge, a rooftop): link it in. The graph then grows on from it
                        // (step 3a) and it is scored as a position (step 3b).
                        nav_connect_node(idx, g_nav.step * 1.8f);
                        g_map_memory.dirty = true;
                        nav_grow_box(g_nav.nodes[idx].pos);
                    }
                }
            }
        }
    }
}

// Is this somewhere players walk: a waypoint in use close by and on the same level? Used before stepping or jumping
// down onto lower ground. Solid ground under a ray is not enough: the sloping outside of a map is solid too, and
// slides a player off into the void. (While the graph is still being grown, everywhere counts.)
static bool nav_floor_known(const real_point3d &p, float level = 1.0f)
{
    if (g_nav.count < 8 || g_nav.flood_cursor < g_nav.count)
        return true;
    if (g_surf.ready) {
        float below = level < 0.45f ? level : 0.45f;
        float above = level < 0.55f ? level : 0.55f;
        float margin = g_phys.radius > 0.05f ? clampf(g_phys.radius, 0.18f, 0.28f) : 0.22f;
        if (surf_find_support(p, margin, below, above) >= 0)
            return true;
        // Dynamic vehicle decks (kind 7) and runtime-trained waypoints outside the static survey.
        float r = clampf(g_nav.step * 0.6f, 0.9f, 1.2f);
        float dyn_z = level < 0.65f ? level : 0.65f;
        for (int i = 0; i < g_nav.count; i++) {
            const s_bot_waypoint &wp = g_nav.nodes[i];
            if (wp.kind == 5 || (wp.kind != 7 && i < g_nav.seeded_count) || fabsf(wp.pos.z - p.z) > dyn_z)
                continue;
            float dx = wp.pos.x - p.x, dy = wp.pos.y - p.y;
            if (dx * dx + dy * dy < r * r)
                return true;
        }
        return false;
    }
    float r = g_nav.step * 0.9f;
    if (r < 1.2f)
        r = 1.2f;
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.kind == 5 || fabsf(wp.pos.z - p.z) > level)
            continue;
        float dx = wp.pos.x - p.x, dy = wp.pos.y - p.y;
        if (dx * dx + dy * dy < r * r)
            return true;
    }
    return false;
}

// The bottom of the map: a short fall below the lowest place players walk. Solid things further down (the rocks
// under a map hung in the air, a sea bed) are below where a falling player is killed: a ray finding them has not
// found ground. (Nothing is ruled out while the graph is still being grown.)
static float nav_floor_bottom()
{
    if (g_nav.count < 8 || g_nav.flood_cursor < g_nav.count)
        return -1.0e30f;
    if (g_nav.bottom_count != g_nav.count) {
        float low = 1.0e30f;
        for (int i = 0; i < g_nav.count; i++) {
            if (g_nav.nodes[i].kind != 5 && g_nav.nodes[i].pos.z < low)
                low = g_nav.nodes[i].pos.z;
        }
        g_nav.bottom_z = low - 1.5f;
        g_nav.bottom_count = g_nav.count;
    }
    return g_nav.bottom_z;
}

static int nav_find_nearest(const real_point3d &pos, bool walking = false)
{
    // A newly surveyed vehicle deck can sit just above the static floor.
    // Prefer a connected deck patch only when the goal is on that patch.
    if (walking && g_nav.count > g_nav.seeded_count) {
        int deck = -1;
        float best = 0.8f * 0.8f;
        for (int i = g_nav.seeded_count; i < g_nav.count; ++i) {
            const auto &w = g_nav.nodes[i];
            if (w.kind != 7 || !w.neighbor_count || fabsf(pos.z - w.pos.z) > 0.3f)
                continue;
            float d = vec_dist_sq(pos, w.pos);
            if (d < best) {
                best = d;
                deck = i;
            }
        }
        if (deck >= 0)
            return deck;
    }
    // On stacked floors, prefer the waypoint owning the destination's actual patch of floor.
    if (walking && g_surf.ready) {
        int rect = surf_find(pos, 0, 0.75f);
        int owner = rect >= 0 ? g_surf.rects[rect].owner : -1;
        if (owner >= 0 && owner < g_nav.count && g_nav.nodes[owner].kind != 5 &&
            fabsf(g_nav.nodes[owner].pos.z - pos.z) < 0.85f)
            return owner;
    }
    int best = -1;
    float best_d2 = 1e30f;
    for (int i = 0; i < g_nav.count; i++) {
        if (g_nav.nodes[i].kind == 5)
            continue; // a dead end
        float d2 = vec_dist_sq(pos, g_nav.nodes[i].pos);
        if (walking) {
            float dz = pos.z - g_nav.nodes[i].pos.z;
            d2 += 3.0f * dz * dz;
        }
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

static bool bot_ground_between(const real_point3d &a, const real_point3d &b, long ignore_unit, float max_drop = 1.7f);

// Looking over a low rail or down into a shallow trough does not prove
// it is possible to walk straight to a target. Use the same clearance
// gate for picking up a route and for cutting its corners. Keep smooth
// ramps and deliberate, supported descents available.
static bool nav_walk_clear(const real_point3d &start, const real_point3d &q, long unit, float max_drop)
{
    const s_walk_rays walking;
    const real_vector3d d = {q.x-start.x, q.y-start.y, q.z-start.z};
    const float length = sqrtf(d.i*d.i+d.j*d.j);
    if (length < .05f)
        return fabsf(d.k) < .25f;
    const float sx = -d.j / length;
    const float sy = d.i / length;
    const bool measured = g_surf.ready && g_phys.read;
    for (int side = 0; side < 3; ++side) {
        const float sign = side == 0 ? 0.f : side == 1 ? -1.f : 1.f;
        const real_point3d shoulder = {start.x+sx*.26f*sign,start.y+sy*.26f*sign,start.z+.48f};
        if (bot_ray_solid(shoulder, d, unit, nullptr))
            return false;
        if (measured) {
            const float r = clampf(g_phys.radius,.10f,.26f);
            const real_point3d knee = {start.x+sx*r*sign,start.y+sy*r*sign,start.z+.16f};
            if (bot_ray_solid(knee,d,unit,nullptr))
                return false;
        }
    }
    if (!measured)
        return bot_ground_between(start,q,unit,max_drop);
    // Check the playable floor, not just any triangle under the chord.
    // A stride of .6 can skip an entire slot between two platforms.
    // Bound the work on long legs. Those still have a surface route.
    const float stride=clampf(g_phys.radius*1.30f,.16f,.29f);
    int n=(int)ceilf(length/stride);
    if (n>48) n=48;
    const bool descending=d.k<-.20f;
    const float depth=descending ? max_drop : clampf(max_drop,0.f,.35f);
    const float step=length/(float)n;
    float z=start.z, prev_k=1.f;
    for (int j=1;j<n;++j) {
        const float t=(float)j/(float)n;
        real_point3d at={start.x+t*d.i,start.y+t*d.j,start.z+t*d.k+.5f};
        float f=0.f,k=0.f;
        if (!bot_ray_solid(at,{0,0,-(.5f+depth)},unit,&f,&k) || k<g_phys.walk_k)
            return false;
        const float next=at.z-f*(.5f+depth);
        const float rise=next-z;
        // A ramp is fine. A rail, or stepping back out of a trench,
        // requires a real transition even if both ends look level.
        if (rise>.17f && ((prev_k>.97f && k>.97f) || rise>step*g_phys.slope_tan+.07f))
            return false;
        z=next;
        prev_k=k;
    }
    return q.z-z<=.19f || (prev_k<=.97f && q.z-z<=step*g_phys.slope_tan+.07f);
}

// A waypoint this bot found it could not get to from where it was (mp_bots_plan.inl), within the last twenty seconds.
static bool bot_node_unreachable(const s_bot_brain *b, int node, long now_tick)
{
    if (!b)
        return false;
    for (int i = 0; i < 8; i++) {
        if (b->unreach_node[i] == node && now_tick < b->unreach_until[i] && b->unreach_until[i] - now_tick <= 600)
            return true;
    }
    return false;
}

// The nearest waypoint the bot can walk straight to. The plain nearest one is often on the other side of a wall or
// on the floor above, and starting a route from there walks the bot into that wall.
static int nav_find_nearest_reachable(const real_point3d &pos, long ignore_unit, const s_bot_brain *who = 0,
    long now_tick = 0)
{
    const s_walk_rays walking;
    int best[3] = { -1, -1, -1 };
    float best_d2[3] = { 1e30f, 1e30f, 1e30f };
    for (int i = 0; i < g_nav.count; i++) {
        if (g_nav.nodes[i].kind == 5 || bot_node_unreachable(who, i, now_tick))
            continue; // a dead end, or one this bot could not get to
        float d2 = vec_dist_sq(pos, g_nav.nodes[i].pos);
        float dz = g_nav.nodes[i].pos.z - pos.z;
        if (dz > 0.55f || dz < -1.6f)
            d2 += 36.0f; // up on a ledge or on another level: only as a last resort
        for (int k = 0; k < 3; k++) {
            if (d2 < best_d2[k]) {
                for (int m = 2; m > k; m--) {
                    best_d2[m] = best_d2[m - 1];
                    best[m] = best[m - 1];
                }
                best_d2[k] = d2;
                best[k] = i;
                break;
            }
        }
    }
    // A clear centre ray can see over a low rail or across an opening.
    // Starting on its far side would omit the very first required jump.
    auto can_start = [&](const real_point3d &np, float max_drop) {
        if (g_surf.ready && g_phys.read)
            return nav_walk_clear(pos, np, ignore_unit, max_drop);
        const real_point3d from = {pos.x,pos.y,pos.z+.48f};
        const real_vector3d d = {np.x-pos.x, np.y-pos.y, np.z-pos.z};
        return !bot_ray_solid(from,d,ignore_unit,0) && bot_ground_between(pos,np,ignore_unit,max_drop);
    };
    for (int k = 0; k < 3 && best[k] >= 0; k++) {
        const real_point3d &np = g_nav.nodes[best[k]].pos;
        if (can_start(np, 1.7f))
            return best[k];
    }
    // None of them: the bot is up on something the graph does not cover (thrown there, or it jumped). Look wider for
    // a waypoint, level with it or below, that it has a clear line to with ground all the way (a hop down counts),
    // nearest first.
    {
        int near_node[10];
        float near_d2[10];
        int near_count = 0;
        for (int i = 0; i < g_nav.count; i++) {
            const s_bot_waypoint &wp = g_nav.nodes[i];
            if (wp.kind == 5 || wp.pos.z > pos.z + 0.4f || wp.pos.z < pos.z - 6.0f || bot_node_unreachable(who, i, now_tick))
                continue;
            float d2 = vec_dist_sq(pos, wp.pos);
            if (d2 > 7.0f * 7.0f || i == best[0] || i == best[1] || i == best[2])
                continue;
            int k = near_count < 10 ? near_count : 9;
            if (near_count == 10 && d2 >= near_d2[9])
                continue;
            while (k > 0 && near_d2[k - 1] > d2) {
                near_d2[k] = near_d2[k - 1];
                near_node[k] = near_node[k - 1];
                k--;
            }
            near_d2[k] = d2;
            near_node[k] = i;
            if (near_count < 10)
                near_count++;
        }
        for (int k = 0; k < near_count; k++) {
            const real_point3d &np = g_nav.nodes[near_node[k]].pos;
            if (can_start(np, 6.2f))
                return near_node[k];
        }
    }
    // Without a verified approach, never start a route on a different floor.
    if (best[0] >= 0 && fabsf(g_nav.nodes[best[0]].pos.z - pos.z) > 0.85f)
        return -1;
    return best[0];
}

// Is a bot at `pos` on the leg a -> b of its route: within `beside` of the line between the two waypoints, and at
// the height of it? A bot that has been knocked or has fallen off its route is somewhere else, and what stops it
// there says nothing about that link.
static bool bot_on_leg(const real_point3d &pos, int a, int b, float beside)
{
    if (a < 0 || b < 0 || a >= g_nav.count || b >= g_nav.count)
        return false;
    const real_point3d &pa = g_nav.nodes[a].pos, &pb = g_nav.nodes[b].pos;
    float abx = pb.x - pa.x, aby = pb.y - pa.y;
    float ab2 = abx * abx + aby * aby;
    float t = (ab2 > 0.01f) ? ((pos.x - pa.x) * abx + (pos.y - pa.y) * aby) / ab2 : 0.0f;
    t = clampf(t, 0.0f, 1.0f);
    float px = pa.x + abx * t - pos.x, py = pa.y + aby * t - pos.y;
    if (px * px + py * py > beside * beside)
        return false;
    float lo = (pa.z < pb.z ? pa.z : pb.z) - 0.7f, hi = (pa.z > pb.z ? pa.z : pb.z) + 0.7f;
    return pos.z >= lo && pos.z <= hi;
}

#include "mp_bots_places.inl"
#include "mp_bots_journey.inl"
static void journey_reset_match()
{
    memset(g_journey_pursuit,0,sizeof(g_journey_pursuit));
}
static int bot_know_side(long abs_index);
static void tele_event(long tick, long player_abs, const char *ev, long a, long b);
static void leg_result(int slot,int from,int to,long now,bool landed,int lane)
{
    int side=bot_know_side(slot);
    if (lane) {
        nav_lane_result(side, lane, now, landed);
        // A real miss also gives this bot time to get off the lip. Other
        // players may still use this lane, and parallel approaches stay open.
        if (!landed)
            nav_lane_veto(slot, lane, now);
        tele_event(now, slot, landed ? "laneland" : "lanemiss", lane, to);
        return;
    }
    const auto *edge=nav_special_find(from,to);
    float before=leg_cost(side,edge,now);
    leg_observe(side,slot,from,to,now,landed);
    float after=leg_cost(side,edge,now);
    if (after!=before)
        tele_event(now,slot,landed ? "legopen" : after>=9.f ? "legavoid" : "legmiss",from,to);
}
#include "mp_bots_motion.inl"
#include "mp_bots_traversal_runtime.inl"
#include "mp_bots_profile_steer.inl"

// Personal travel history, independent of where the bot planned to go. Decays over 45 seconds.
static long g_motion_visit[16][PLACE_MAX];
static float motion_recent_visit(int player, int place, long now)
{
    if (player < 0 || player >= 16 || place < 0 || place >= PLACE_MAX)
        return 0.0f;
    long last = g_motion_visit[player][place];
    if (last <= 0 || now < last || now - last >= 1350)
        return 0.0f;
    return 1.0f - (float)(now - last) / 1350.0f;
}

// ---- Choosing between ways to get somewhere ----
// Left to the shortest path, every bot takes the same way to the same place every time: all of them over the top of
// the bridge, into the same guns, for the whole match. Players do not. Three things bend a bot's routes:
//   - what its side has learned this match about where it gets hurt (g_side_danger): ground where it and its
//     teammates have been shot and killed lately counts as longer, the more so the worse it has gone there, and
//     fades back over a minute or so. A team that keeps dying on the bridge starts coming round underneath it.
//   - where its teammates are going (g_route_mark): a way several of them have already picked counts as longer,
//     much longer for a bot that likes to go its own way, so a team arrives from more than one side.
//   - its own mood this life (route_taste): each time it spawns, a bot fancies some parts of the map a little more
//     than others.
// In a free-for-all a bot's "side" is itself: it remembers where it was hurt, and nobody's plans but its own.
static float g_side_danger[16][BOT_MAX_WAYPOINTS];
static long g_side_danger_tick = 0;
static long g_route_mark[16][BOT_MAX_WAYPOINTS]; // the stamp of the plan that last ran through each waypoint
static long g_route_stamp[16];                   // each bot's current plan (0: none)
static long g_route_stamp_tick[16];              // and when it was made
static long g_route_stamp_next = 1;
static const float *director_heat(int self);
static unsigned long g_bot_lives[16];            // how many times each bot has spawned (its mood changes each time)

struct s_route_prefs {
    bool adaptive_crossings;
    int self;            // the bot's player number
    int side;            // whose danger memory it goes by: its team's, or its own in a free-for-all
    bool team_game;
    long now_tick;
    float danger_weight; // how much longer ground counts for each point of danger on it
    float crowd_weight;  // ... and for each teammate already going that way
    float taste;         // how much its mood this life sways it (0: not at all)
    unsigned long taste_seed;
    const s_bot_brain *who; // waypoints this bot could not get to count as a long way round (0: none)
    int avoid_count;     // parts of the map it means to keep clear of this time (where its own last lives ended)
    real_point3d avoid_pos[4];
    float avoid_weight[4];
    const float *traffic;
    const float *place_cost; // per place (mp_bots_places.inl): how much enemy it reckons can see into it (0: not asked)
    bool exploring;
    bool cautious;
    const s_travel_response *response;
    float jump_reach, gap_reach;
    float gravity, jump_velocity, run_speed, tuck_height, caution;
    float place_weight;      // route penalty per point of perceived exposure
};

// Which danger memory a bot goes by.
static int bot_know_side(long abs_index)
{
    if (abs_index < 0 || abs_index >= 16)
        return 0;
    int side = g_brains[abs_index].side;
    return (side >= 0 && side < 16) ? side : (int)abs_index;
}

// Someone on `side` was hurt (or killed) at `pos`: that spot and the ground a couple of steps around it.
static void danger_note(int side, const real_point3d &pos, float amount)
{
    if (side < 0 || side >= 16 || g_nav.count <= 0)
        return;
    int best = -1;
    float best_d2 = 6.0f * 6.0f;
    for (int i = 0; i < g_nav.count; i++) {
        float d2 = vec_dist_sq(pos, g_nav.nodes[i].pos);
        if (d2 < best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    if (best < 0)
        return;
    float *danger = g_side_danger[side];
    auto add = [&](int node, float a) {
        danger[node] += a;
        if (danger[node] > 5.0f)
            danger[node] = 5.0f;
    };
    add(best, amount);
    const s_bot_waypoint &wp = g_nav.nodes[best];
    for (int k = 0; k < wp.neighbor_count; k++) {
        int nb = wp.neighbors[k];
        if (nb < 0 || nb >= g_nav.count || nb == best)
            continue;
        add(nb, amount * 0.6f);
        const s_bot_waypoint &wp2 = g_nav.nodes[nb];
        for (int j = 0; j < wp2.neighbor_count; j++) {
            int nb2 = wp2.neighbors[j];
            if (nb2 >= 0 && nb2 < g_nav.count && nb2 != best)
                add(nb2, amount * 0.15f);
        }
    }
}

// Once a second: what was learned fades (half of it gone in 40 seconds). A new match starts with none.
static void danger_tick(long now_tick)
{
    if (now_tick < g_side_danger_tick) {
        memset(g_side_danger, 0, sizeof(g_side_danger));
        memset(g_route_stamp, 0, sizeof(g_route_stamp));
        g_side_danger_tick = now_tick;
        return;
    }
    if (now_tick - g_side_danger_tick < 30)
        return;
    g_side_danger_tick = now_tick;
    for (int side = 0; side < 16; side++) {
        float *danger = g_side_danger[side];
        for (int i = 0; i < g_nav.count; i++) {
            if (danger[i] > 0.0f)
                danger[i] = (danger[i] < 0.02f) ? 0.0f : danger[i] * 0.9828f;
        }
    }
}

// 0..1: how little a bot fancies the part of the map `p` is in, this life. The same for every waypoint in a block
// five world units square and one storey high, so whole passages are in or out of favour, not single steps.
static float route_taste(unsigned long seed, const real_point3d &p)
{
    long cx = (long)floorf(p.x / 5.0f), cy = (long)floorf(p.y / 5.0f), cz = (long)floorf(p.z / 2.0f);
    unsigned long h = seed ^ ((unsigned long)cx * 73856093ul) ^ ((unsigned long)cy * 19349663ul) ^
        ((unsigned long)cz * 83492791ul);
    h ^= h >> 13;
    h *= 0x5bd1e995ul;
    h ^= h >> 15;
    return (float)(h & 0xFFFFul) / 65535.0f;
}

// Both the main search and the nearest-reachable fallback must agree on which
// deck a bot can reach with its current movement traits.
static bool route_can_use_lane(const s_nav_lane &lane, const s_route_prefs *prefs)
{
    if (!nav_lane_node(lane.edge.from) || !nav_lane_node(lane.edge.to))
        return false;
    if (!prefs)
        return g_nav_lanes.now >= lane.blocked_until;
    if (nav_lane_vetoed(prefs->self, lane, prefs->now_tick))
        return false;
    if (prefs->run_speed <= 0.f && prefs->jump_reach > 0.f &&
        (lane.edge.land.z - lane.edge.takeoff.z > prefs->jump_reach ||
         vec_dist_2d(lane.edge.takeoff, lane.edge.land) > prefs->gap_reach + .35f))
        return false;
    return nav_lane_usable(lane, prefs->now_tick, prefs->gravity, prefs->jump_velocity, prefs->run_speed, prefs->tuck_height);
}

// A measured lane can run alongside a straight waypoint edge that the
// body cannot actually walk. Charge for the detour only when this player
// can take the measured alternative now. Leave ordinary open paths alone.
static bool route_walk_obstructed(int a, int b, const s_route_prefs *prefs)
{
    for (int id = g_nav_lanes.head[a]; id; id = g_nav_lanes.lanes[id].next) {
        const auto &lane = g_nav_lanes.lanes[id];
        if (lane.edge.to == b && lane.walk_obstructed && route_can_use_lane(lane, prefs))
            return true;
    }
    return false;
}

static bool route_can_cross(const s_nav_special *cross, const s_route_prefs *prefs)
{
    if (!cross || !prefs || prefs->jump_reach <= 0.0f)
        return true;
    float climb = cross->land.z - cross->takeoff.z;
    if (cross->kind == _nav_special_climb || cross->kind == _nav_special_hop)
        return climb <= prefs->jump_reach + 0.15f;
    if (cross->kind == _nav_special_gap && climb >= -0.25f)
        return vec_dist_2d(cross->takeoff, cross->land) <= prefs->gap_reach + 0.35f;
    return true;
}

// The shortest way along the graph from start_node to goal_node (by distance, a climb counting a little extra,
// raised ground counting as nearer by up to height_pref, and the way bent by `prefs`, see above): returns the first
// waypoint to walk to, or -1 when the goal cannot be reached from here.
// The first few waypoints of the route the last call found (the first of them is what it returned).
static int g_route_ahead[11];
static short g_route_lanes[11];
static int g_route_ahead_count;

static int nav_next_step(int start_node, int goal_node, float height_pref = 0.0f, const s_route_prefs *prefs = 0)
{
    g_route_ahead_count = 0;
    if (start_node < 0 || goal_node < 0 || start_node >= g_nav.count || goal_node >= g_nav.count)
        return -1;
    if (start_node == goal_node)
        return goal_node;

    // How much longer each waypoint counts for this bot, this time.
    static float weight[BOT_MAX_WAYPOINTS];
    if (prefs) {
        static unsigned char crowd[BOT_MAX_WAYPOINTS];
        memset(crowd, 0, (size_t)g_nav.count);
        if (prefs->team_game && prefs->crowd_weight > 0.0f && prefs->self >= 0 && prefs->self < 16) {
            for (int b = 0; b < 16; b++) {
                if (b == prefs->self || !g_brains[b].alive || g_brains[b].side != g_brains[prefs->self].side ||
                    g_route_stamp[b] == 0 || prefs->now_tick - g_route_stamp_tick[b] > 150)
                {
                    continue;
                }
                const long *mark = g_route_mark[b];
                long stamp = g_route_stamp[b];
                for (int i = 0; i < g_nav.count; i++) {
                    if (mark[i] == stamp && crowd[i] < 4)
                        crowd[i]++;
                }
            }
        }
        const float *danger = g_side_danger[(prefs->side >= 0 && prefs->side < 16) ? prefs->side : 0];
        // The way it is already going counts as a quarter shorter: a bot changes its mind when another way has
        // become clearly better, not every time two ways come out about even (it ran back and forth between them).
        const long *own_mark = 0;
        long own_stamp = 0;
        if (prefs->self >= 0 && prefs->self < 16 && g_route_stamp[prefs->self] != 0 &&
            prefs->now_tick - g_route_stamp_tick[prefs->self] <= 150)
        {
            own_mark = g_route_mark[prefs->self];
            own_stamp = g_route_stamp[prefs->self];
        }
        for (int i = 0; i < g_nav.count; i++) {
            float w = 1.0f + prefs->danger_weight * (danger[i] > 3.0f ? 3.0f : danger[i]) +
                prefs->crowd_weight * (float)crowd[i];
            for (int a = 0; a < prefs->avoid_count; a++) {
                // (All of it at the spot, none nine world units off.)
                float d2 = vec_dist_sq(g_nav.nodes[i].pos, prefs->avoid_pos[a]);
                if (d2 < 9.0f * 9.0f)
                    w += prefs->avoid_weight[a] * (1.0f - sqrtf(d2) / 9.0f);
            }
            if (prefs->place_cost && g_places.ready && i < g_places.nav_count && g_places.of_node[i] < g_places.count) {
                float seen = prefs->place_cost[g_places.of_node[i]];
                w += prefs->place_weight * (seen > 2.0f ? 2.0f : seen);
            }
            // Penalise the exposed part of a trip, not its endpoint. A nearby
            // friendly screen can make a slightly longer approach worthwhile.
            if (prefs->response && i != goal_node && i != start_node) {
                const auto &r = *prefs->response;
                const auto &wp = g_nav.nodes[i];
                float d2 = vec_dist_sq(wp.pos, r.danger);
                if (d2 < 100.0f)
                    w += (prefs->cautious ? 2.4f : 1.3f) * (1.0f - d2 * 0.01f);
                if (wp.neighbor_count < 3 && wp.kind != 7)
                    w += 0.35f;
                if (r.supported && r.ahead && vec_dist_sq(wp.pos, r.support) < 36.0f)
                    w *= 0.86f;
            }
            if (prefs->traffic && i != goal_node && i != start_node) {
                int place = place_of_node(i);
                if (place >= 0)
                    w += clampf(prefs->traffic[place], 0.0f, 1.15f);
            }
            if (prefs->exploring && i != goal_node)
                w += 0.32f * motion_recent_visit(prefs->self, place_of_node(i), prefs->now_tick);
            if (prefs->who && bot_node_unreachable(prefs->who, i, prefs->now_tick))
                w += 40.0f;
            if (prefs->taste > 0.0f)
                w *= 1.0f + prefs->taste * route_taste(prefs->taste_seed, g_nav.nodes[i].pos);
            if (own_mark && own_mark[i] == own_stamp && !prefs->response)
                w *= 0.75f;
            weight[i] = w;
        }
    }

    if (g_training.link_count > 0 && !g_train_use_valid)
        bot_train_use_rebuild();
    const bool trained = (g_training.link_count > 0);
    static float dist[BOT_MAX_WAYPOINTS];
    static short parent[BOT_MAX_WAYPOINTS], parent_lane[BOT_MAX_WAYPOINTS];
    struct s_entry { float d; short node; };
    constexpr int capacity = BOT_MAX_WAYPOINTS * BOT_MAX_NEIGHBORS + k_nav_lane_limit;
    static s_entry heap[capacity + 1];
    int heap_count = 0;
    for (int i = 0; i < g_nav.count; i++) {
        dist[i] = 1e30f;
        parent[i] = -1;
        parent_lane[i] = 0;
    }
    dist[start_node] = 0.0f;
    heap[heap_count].d = 0.0f;
    heap[heap_count++].node = (short)start_node;

    bool found = false;
    while (heap_count > 0) {
        s_entry top = heap[0];
        // Pop the nearest.
        s_entry last = heap[--heap_count];
        int at = 0;
        for (;;) {
            int child = at * 2 + 1;
            if (child >= heap_count)
                break;
            if (child + 1 < heap_count && heap[child + 1].d < heap[child].d)
                child++;
            if (last.d <= heap[child].d)
                break;
            heap[at] = heap[child];
            at = child;
        }
        heap[at] = last;

        int cur = top.node;
        if (top.d > dist[cur])
            continue; // an out-of-date entry
        if (cur == goal_node) {
            found = true;
            break;
        }
        const s_bot_waypoint &wp = g_nav.nodes[cur];
        int next_lane = g_nav_lanes.head[cur];
        for (int k = 0; k < wp.neighbor_count || next_lane; k++) {
            const int id = k < wp.neighbor_count ? 0 : next_lane;
            const auto *lane = id ? &g_nav_lanes.lanes[id] : nullptr;
            if (lane)
                next_lane = lane->next;
            int nb = lane ? lane->edge.to : wp.neighbors[k];
            if (nb < 0 || nb >= g_nav.count || g_nav.nodes[nb].kind == 5)
                continue;
            const auto *cross = lane ? &lane->edge : nav_special_find(cur, nb);
            if (lane ? !route_can_use_lane(*lane, prefs) : !route_can_cross(cross, prefs))
                continue;
            float rise = g_nav.nodes[nb].pos.z - wp.pos.z;
            float leg = vec_dist(wp.pos, g_nav.nodes[nb].pos) + (rise > 0.3f ? rise * 0.8f : 0.0f);
            // Prefer a walk-in approach to a deck over scrambling up its side.
            // Keep steep ways available when they are the sole connection.
            if (!cross && (wp.kind == 7 || g_nav.nodes[nb].kind == 7) && rise > 0.28f &&
                rise > 0.36f * vec_dist_2d(wp.pos, g_nav.nodes[nb].pos))
                leg += 2.4f;
            if (lane) {
                leg = nav_lane_cost(*lane, leg, prefs ? prefs->gravity : 0.f,
                    prefs ? prefs->jump_velocity : 0.f, prefs ? prefs->run_speed : 0.f, prefs ? prefs->tuck_height : 0.f,
                    prefs && prefs->caution > 0.f ? prefs->caution : 1.f);
            } else if (!cross && route_walk_obstructed(cur, nb, prefs)) {
                leg += 3.f;
            } else if (cross) {
                leg += nav_cross_setup(*cross, leg);
                // Both exits require a physical manoeuvre. Prefer a
                // measured runway over a point sample unless the latter
                // shortens the route or the measured jump has failed.
                if (cross->kind <= _nav_special_gap) {
                    for (int i = g_nav_lanes.head[cur]; i; i = g_nav_lanes.lanes[i].next) {
                        const auto &other = g_nav_lanes.lanes[i];
                        if (other.edge.to == nb && route_can_use_lane(other, prefs)) {
                            leg += cross->kind == _nav_special_drop ? .85f : 1.35f;
                            break;
                        }
                    }
                }
                leg = bot_portal_edge_cost(cur, nb, leg);
                if (leg >= 1e6f)
                    continue;
            }
            // The ways the player goes count as shorter (up to a third, for one taken half a dozen times): given
            // two routes of much the same length, a bot takes the one players take.
            if (!lane && trained && g_train_use[cur][k] > 0)
                leg *= 1.0f - 0.33f * (float)(g_train_use[cur][k] > 6 ? 6 : g_train_use[cur][k]) / 6.0f;
            // A bot that likes high ground counts raised waypoints as closer, so its routes run along the upper
            // levels when that is not much of a detour.
            if (height_pref > 0.0f && g_nav.vantage_ready && g_nav.vantage_good > 0.1f)
                leg *= 1.0f - height_pref * clampf(g_nav.nodes[nb].vantage / g_nav.vantage_good, 0.0f, 1.0f);
            if (prefs)
                leg *= weight[nb];
            if (prefs && prefs->who) {
                float local = lane ? 0.f : motion_delay(prefs->who->motion, cur, nb, prefs->now_tick);
                float learned = lane ? nav_lane_delay(prefs->side, id, prefs->now_tick)
                                     : leg_cost(prefs->side,cross,prefs->now_tick,prefs->adaptive_crossings);
                leg += learned > local ? learned : local;
            }
            float nd = top.d + leg;
            if (nd < dist[nb]) {
                dist[nb] = nd;
                parent[nb] = (short)cur;
                parent_lane[nb] = (short)id;
                // Guard Dijkstra heap capacity so dense graphs can never overrun static storage!
                if (heap_count < capacity) {
                    int slot = heap_count++;
                    while (slot > 0) {
                        int up = (slot - 1) / 2;
                        if (heap[up].d <= nd)
                            break;
                        heap[slot] = heap[up];
                        slot = up;
                    }
                    heap[slot].d = nd;
                    heap[slot].node = (short)nb;
                }
            }
        }
    }
    if (!found)
        return -1;

    int step = goal_node;
    int guard = 0;
    int ring[16];
    ring[0] = goal_node;
    int walked = 0;
    // The whole of the way is put down as this bot's plan, for its teammates to see when they make theirs.
    long *mark = 0;
    long stamp = 0;
    if (prefs && prefs->self >= 0 && prefs->self < 16) {
        mark = g_route_mark[prefs->self];
        stamp = g_route_stamp_next++;
        g_route_stamp[prefs->self] = stamp;
        g_route_stamp_tick[prefs->self] = prefs->now_tick;
        mark[goal_node] = stamp;
    }
    while (parent[step] != start_node && parent[step] >= 0 && guard++ < BOT_MAX_WAYPOINTS) {
        step = parent[step];
        ring[++walked & 15] = step;
        if (mark)
            mark[step] = stamp;
    }
    g_route_ahead_count = (walked + 1 < 11) ? walked + 1 : 11;
    for (int k = 0; k < g_route_ahead_count; k++) {
        g_route_ahead[k] = ring[(walked - k) & 15];
        g_route_lanes[k] = parent_lane[g_route_ahead[k]];
    }
    return step;
}

static bool obj_in_area(const c_area *area, const real_point3d &feet);

// Of everywhere the map leads to from start_node, the waypoint nearest a point (a climb or a drop counting double):
// where to go for something there is no way to along the map (on a deck the map has no way up to, behind a fence).
// -1 when start_node leads nowhere. *gap: how far that waypoint is from the point.
static int nav_closest_reachable(int start_node, const real_point3d &target, const c_area *area, float *gap,
    const s_route_prefs *prefs)
{
    *gap = 1e30f;
    if (start_node < 0 || start_node >= g_nav.count)
        return -1;
    static unsigned char seen[BOT_MAX_WAYPOINTS];
    static short queue[BOT_MAX_WAYPOINTS];
    memset(seen, 0, (size_t)g_nav.count);
    int head = 0, tail = 0;
    queue[tail++] = (short)start_node;
    seen[start_node] = 1;
    int best = -1;
    float best_score = 1e30f;
    bool inside = false;
    while (head < tail) {
        int cur = queue[head++];
        const s_bot_waypoint &wp = g_nav.nodes[cur];
        float dx = wp.pos.x - target.x, dy = wp.pos.y - target.y, dz = (wp.pos.z - target.z) * 2.0f;
        float score = dx * dx + dy * dy + dz * dz;
        bool enters = area && (!inside || score < best_score) && obj_in_area(area, wp.pos);
        if ((enters && !inside) || (enters == inside && score < best_score)) {
            inside = enters;
            best_score = score;
            best = cur;
        }
        for (int id = g_nav_lanes.head[cur]; id; id = g_nav_lanes.lanes[id].next) {
            const auto &lane = g_nav_lanes.lanes[id];
            const int nb = lane.edge.to;
            if (!seen[nb] && route_can_use_lane(lane, prefs)) {
                seen[nb] = 1;
                queue[tail++] = (short)nb;
            }
        }
        for (int k = 0; k < wp.neighbor_count; k++) {
            int nb = wp.neighbors[k];
            if (nb >= 0 && nb < g_nav.count && !seen[nb] && g_nav.nodes[nb].kind != 5) {
                const auto *cross = nav_special_find(cur, nb);
                if (!route_can_cross(cross, prefs) || (cross && bot_portal_edge_cost(cur, nb, 0.0f) >= 1e6f))
                    continue;
                seen[nb] = 1;
                queue[tail++] = (short)nb;
            }
        }
    }
    if (best >= 0)
        *gap = vec_dist(g_nav.nodes[best].pos, target);
    return best;
}

// How many waypoints can be walked to from `start` (forward), or can walk to it (backward), over the map as it is now.
static int nav_reach_count(int start, bool backward, unsigned char *seen)
{
    if (start < 0 || start >= g_nav.count)
        return 0;
    static short queue[BOT_MAX_WAYPOINTS];
    // (Backward goes by the links turned round, listed afresh each time: [first[i], first[i + 1]) come into i.)
    static int first[BOT_MAX_WAYPOINTS + 1];
    static short into[BOT_MAX_WAYPOINTS * BOT_MAX_NEIGHBORS + k_nav_lane_limit];
    // Diagnostic floods describe standard-trait connectivity. Count a
    // discovered lane in both directions of the search, never as a reverse jump.
    auto active = [](const s_nav_lane &lane) {
        return g_phys.read && nav_lane_node(lane.edge.from) && nav_lane_node(lane.edge.to) &&
            nav_lane_usable(lane, g_nav_lanes.now, nd_effective_gravity(), nd_jump_velocity(),
                nd_run_speed(), nd_stand_height() - nd_crouch_height());
    };
    if (backward) {
        memset(first, 0, sizeof(int) * (size_t)(g_nav.count + 1));
        for (int i = 0; i < g_nav.count; i++) {
            const s_bot_waypoint &wp = g_nav.nodes[i];
            for (int k = 0; k < wp.neighbor_count; k++) {
                if (wp.neighbors[k] >= 0 && wp.neighbors[k] < g_nav.count)
                    first[wp.neighbors[k] + 1]++;
            }
        }
        for (int id = 1; id <= g_nav_lanes.count; ++id)
            if (active(g_nav_lanes.lanes[id]))
                ++first[g_nav_lanes.lanes[id].edge.to + 1];
        for (int i = 0; i < g_nav.count; i++)
            first[i + 1] += first[i];
        static int fill[BOT_MAX_WAYPOINTS];
        memcpy(fill, first, sizeof(int) * (size_t)g_nav.count);
        for (int i = 0; i < g_nav.count; i++) {
            const s_bot_waypoint &wp = g_nav.nodes[i];
            for (int k = 0; k < wp.neighbor_count; k++) {
                int nb = wp.neighbors[k];
                if (nb >= 0 && nb < g_nav.count)
                    into[fill[nb]++] = (short)i;
            }
        }
        for (int id = 1; id <= g_nav_lanes.count; ++id) {
            const auto &lane = g_nav_lanes.lanes[id];
            if (active(lane))
                into[fill[lane.edge.to]++] = lane.edge.from;
        }
    }
    memset(seen, 0, (size_t)g_nav.count);
    int head = 0, tail = 0;
    queue[tail++] = (short)start;
    seen[start] = 1;
    while (head < tail) {
        int cur = queue[head++];
        if (!backward) {
            const s_bot_waypoint &wp = g_nav.nodes[cur];
            for (int k = 0; k < wp.neighbor_count; k++) {
                int nb = wp.neighbors[k];
                if (nb >= 0 && nb < g_nav.count && !seen[nb] && g_nav.nodes[nb].kind != 5) {
                    seen[nb] = 1;
                    queue[tail++] = (short)nb;
                }
            }
            for (int id = g_nav_lanes.head[cur]; id; id = g_nav_lanes.lanes[id].next) {
                const auto &lane = g_nav_lanes.lanes[id];
                if (active(lane) && !seen[lane.edge.to]) {
                    seen[lane.edge.to] = 1;
                    queue[tail++] = lane.edge.to;
                }
            }
        } else {
            for (int k = first[cur]; k < first[cur + 1]; k++) {
                int nb = into[k];
                if (!seen[nb] && g_nav.nodes[nb].kind != 5) {
                    seen[nb] = 1;
                    queue[tail++] = (short)nb;
                }
            }
        }
    }
    return tail;
}

// The log, when a bot finds no way along the map to where it is going: where from and to, how much of the map each end
// connects to (a small "out" means the bot stands somewhere it cannot leave; a small "in" means the target is
// somewhere nothing leads to: a level the map can drop from but not climb to).
static void nav_noroute_log(long now_tick, long player_abs, int from, int to, int alt, float gap)
{
    if (!bot_tele_on() || from < 0 || to < 0)
        return;
    static unsigned char seen[BOT_MAX_WAYPOINTS];
    int out = nav_reach_count(from, false, seen);
    int in = nav_reach_count(to, true, seen);
    const real_point3d &a = g_nav.nodes[from].pos, &b = g_nav.nodes[to].pos;
    const real_point3d &c = g_nav.nodes[alt >= 0 ? alt : from].pos;
    char line[256];
    csnzprintf(line, sizeof(line), "botsim NR t=%ld p=%ld from=%d fx=%d fy=%d fz=%d to=%d tx=%d ty=%d tz=%d out=%d in=%d "
        "alive=%d alt=%d ax=%d ay=%d az=%d gap=%d\n", now_tick, player_abs, from, (int)(a.x * 100.0f), (int)(a.y * 100.0f),
        (int)(a.z * 100.0f), to, (int)(b.x * 100.0f), (int)(b.y * 100.0f), (int)(b.z * 100.0f), out, in,
        g_nav.count, alt, (int)(c.x * 100.0f), (int)(c.y * 100.0f), (int)(c.z * 100.0f), (int)(gap * 100.0f));
    bot_tele_out(line);
}

// The shape of the bots' map, every thirty seconds and whenever it changes size: how much of it hangs together both
// ways, how much can be left but not got back to ("in only": ledges and levels with no way up the map knows), how
// much can be got to but not left. Up to eight spots of the one-way parts, a few world units apart, say where.
static void nav_health_log(long now_tick)
{
    static long last_tick = -100000, last_links = -1;
    if (!bot_tele_on() || g_nav.count <= 0 || !g_nav.vantage_ready)
        return;
    long links = 0;
    int alive = 0, seed = -1;
    for (int i = 0; i < g_nav.count; i++) {
        if (g_nav.nodes[i].kind == 5)
            continue;
        alive++;
        links += g_nav.nodes[i].neighbor_count;
        if (seed < 0 || (g_nav.nodes[i].kind == 0 && g_nav.nodes[seed].kind != 0))
            seed = i;
    }
    if (now_tick < last_tick)
        last_tick = -100000; // (a new match)
    if (links == last_links && now_tick - last_tick < 900)
        return;
    last_tick = now_tick;
    last_links = links;
    // The main part: what the seed reaches and is reached from, tried from a few seeds for the largest.
    static unsigned char fwd[BOT_MAX_WAYPOINTS], back[BOT_MAX_WAYPOINTS], best_fwd[BOT_MAX_WAYPOINTS],
        best_back[BOT_MAX_WAYPOINTS];
    int best_main = -1;
    for (int s = 0; s < 4; s++) {
        int start = (s == 0) ? seed : (int)(((long)s * g_nav.count) / 4);
        while (start < g_nav.count && g_nav.nodes[start].kind == 5)
            start++;
        if (start >= g_nav.count)
            continue;
        nav_reach_count(start, false, fwd);
        nav_reach_count(start, true, back);
        int main_size = 0;
        for (int i = 0; i < g_nav.count; i++)
            main_size += (fwd[i] && back[i]) ? 1 : 0;
        if (main_size > best_main) {
            best_main = main_size;
            memcpy(best_fwd, fwd, (size_t)g_nav.count);
            memcpy(best_back, back, (size_t)g_nav.count);
        }
    }
    int in_only = 0, out_only = 0, apart = 0;
    char spots[160];
    int len = 0, nspots = 0;
    real_point3d shown[8];
    spots[0] = 0;
    for (int i = 0; i < g_nav.count; i++) {
        if (g_nav.nodes[i].kind == 5 || (best_fwd[i] && best_back[i]))
            continue;
        // (best_back: it can walk to the main part. best_fwd: the main part can walk to it.)
        bool leaves = best_back[i] != 0, entered = best_fwd[i] != 0;
        if (leaves && !entered)
            in_only++;
        else if (entered && !leaves)
            out_only++;
        else
            apart++;
        const real_point3d &p = g_nav.nodes[i].pos;
        bool near_shown = false;
        for (int k = 0; k < nspots && !near_shown; k++)
            near_shown = vec_dist(shown[k], p) < 4.0f;
        if (!near_shown && nspots < 8 && len < (int)sizeof(spots) - 24) {
            shown[nspots++] = p;
            csnzprintf(spots + len, sizeof(spots) - len, "%s%d:%d:%d:%d", nspots > 1 ? "," : "",
                leaves && !entered ? 1 : (entered && !leaves ? 2 : 3), (int)(p.x * 10.0f), (int)(p.y * 10.0f),
                (int)(p.z * 10.0f));
            len = (int)strlen(spots);
        }
    }
    char line[320];
    csnzprintf(line, sizeof(line), "botsim NG t=%ld nodes=%d alive=%d links=%ld main=%d inonly=%d outonly=%d apart=%d hop=%d spots=%s\n",
        now_tick, g_nav.count, alive, links, best_main, in_only, out_only, apart,
        (int)((g_phys.hop > 0.0f ? g_phys.hop : k_bot_hop) * 100.0f),
        spots[0] ? spots : "-");
    bot_tele_out(line);
}

extern "C" bool port_is_virtual_bot_player_id(const void *player_identifier);
static int resolve_bot_skill_tier(long player_abs_index, const s_player_identifier &pid)
{
    // Baked-in per-bot skill from its persona (0=Casual, 1=Solid, 2=Competitive, 3=Ace).
    // (In an all-bot simulation this machine's own player is played by a bot too, and has none.)
    int persona_idx = port_is_virtual_bot_player_id(&pid) ? (int)pid.identifier[4] : -1;
    int tier = (persona_idx >= 0 && persona_idx < k_bot_persona_count)
        ? (int)k_bot_personas[persona_idx].skill_tier
        : (int)((player_abs_index + 1) & 3);

    // A larger roster also uses the reserved byte, and the league host has its own profile.
    const int full_index = bot_player_persona(pid);
    if (full_index != persona_idx && full_index >= 0 && full_index < k_bot_persona_count)
        tier = k_bot_personas[full_index].skill_tier;

    // Ranked playlists naturally raise the skill floor so bots stay competitive.
    const c_hopper_configuration *hopper = multiplayer_game_hoppers_get_current_hopper_configuration();
    if (((hopper && hopper->is_ranked()) || bot_league_lineup()) && tier < 1)
        tier = 1;

    if (tier < 0) tier = 0;
    if (tier > 3) tier = 3;
    return tier;
}

// ---- Bot Difficulty (Edit Game Options, or Settings > Gameplay / HUD: port_config_bot_difficulty) ----
// Auto keeps each bot's baked-in tier above. The others apply only to Custom Games this PC hosts (never to
// matchmaking, where other players expect the usual bots) and set how well every bot plays:
//   Easy       the Casual tier, slowed further: slower aim and reactions, a wider hand, fewer shots landed
//   Normal     the Solid tier as it is
//   Heroic     the Ace tier as it is (the best of the baked-in tiers)
//   Legendary  the Ace tier, sharpened past it: quicker aim and reactions, a steadier hand, more shots landed
//   Mythic     the Ace tier, sharpened further than Legendary, for players who want to be punished
//   Mixed      each bot draws one of Easy to Mythic for the match, so a lobby has some of each
// Everything here only changes how the bot aims and how quickly it answers: it still plays through its inputs.
// (0 is Auto, so a brain that has not been through a tick yet, all zeros, keeps its own tier.)
enum { _bot_difficulty_auto = 0, _bot_difficulty_easy, _bot_difficulty_normal, _bot_difficulty_heroic,
       _bot_difficulty_legendary, _bot_difficulty_mythic, k_bot_difficulties };
// (The setting's last choice, after the levels: Mixed.)
enum { _bot_difficulty_setting_mixed = k_bot_difficulties };
static const int k_bot_difficulty_tier[k_bot_difficulties] = { 0, 0, 1, 3, 3, 3 }; // (Auto: resolve_bot_skill_tier)
// Added to its tier's share of shots landed (k_bot_hand cap): the hand loosens or steadies to hold it.
static const float k_bot_difficulty_cap_shift[k_bot_difficulties] = { 0.0f, -0.14f, -0.02f, 0.02f, 0.10f, 0.18f };
// How wide its aim wanders against its tier's: on foot the hand, against what its count says (bot_hand_count),
// and in a vehicle the slow drift that stands in for the hand there (aim_jitter, bot_difficulty_bend).
static const float k_bot_difficulty_hand_scale[k_bot_difficulties] = { 1.0f, 1.45f, 1.0f, 1.0f, 0.85f, 0.7f };
// How long its reactions take against its tier's.
static const float k_bot_difficulty_react_scale[k_bot_difficulties] = { 1.0f, 1.6f, 1.0f, 1.0f, 0.8f, 0.7f };

static int resolve_bot_difficulty(long player_abs_index, const s_player_identifier &pid)
{
    if (network_life_cycle_in_matchmaking())
        return _bot_difficulty_auto;
    const int setting = port_config_bot_difficulty(); // 0 auto, 1 easy .. 5 mythic, 6 mixed
    if (setting >= _bot_difficulty_easy && setting <= _bot_difficulty_mythic)
        return setting;
    if (setting != _bot_difficulty_setting_mixed)
        return _bot_difficulty_auto;
    // Mixed: the same draw for this bot all match long (its identifier, its slot and the match's random seed, which
    // the game rolls for each match: a new draw every match, without taking a number from the bots' own dice, so
    // Auto bots go on drawing theirs exactly as before).
    unsigned int h = 2166136261u ^ (unsigned int)game_globals->options.random_seed;
    for (int i = 0; i < 8; i++) {
        h ^= pid.identifier[i];
        h *= 16777619u;
    }
    h ^= (unsigned int)player_abs_index * 0x9E3779B9u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    return _bot_difficulty_easy + (int)(h % (unsigned int)(_bot_difficulty_mythic - _bot_difficulty_easy + 1));
}

// Who has which level: a line per bot when its level is first known in a match, and again if it changes (Mixed draws a
// new one every match): "mp-bots: level: <name> (red) is mythic this match". On by default, as it is no more than a
// line per bot per match; HALO3_BOT_LEVEL_LOG=0 turns it off. (The rest of the bot log waits for HALO3_BOT_LOG.)
static void bot_log_difficulty(long player_abs_index, const player_datum *me, int difficulty, int tier)
{
    static const char *const k_level[k_bot_difficulties] = { "auto", "easy", "normal", "heroic", "legendary", "mythic" };
    static const char *const k_team[8] = { "red", "blue", "green", "orange", "purple", "gold", "brown", "pink" };
    static int enabled = -1;
    static bool said[16];
    static unsigned long said_seed[16];
    static int said_level[16];
    if (enabled < 0) {
        const char *v = getenv("HALO3_BOT_LEVEL_LOG");
        enabled = (v && v[0] == '0') ? 0 : 1;
    }
    const int i = (int)(player_abs_index & 15);
    const unsigned long seed = game_globals ? (unsigned long)game_globals->options.random_seed : 0;
    const int level = difficulty * 16 + tier;
    if (!enabled || !me || (said[i] && said_seed[i] == seed && said_level[i] == level))
        return;
    said[i] = true;
    said_seed[i] = seed;
    said_level[i] = level;
    char name[17];
    int n = 0;
    for (; n < 16 && me->configuration.host.name[n]; n++) {
        const unsigned int c = (unsigned int)me->configuration.host.name[n];
        name[n] = c >= 32 && c < 127 ? (char)c : '?';
    }
    name[n] = 0;
    const long team = (long)me->configuration.host.team_index;
    char side[16];
    if (!game_engine_has_teams())
        csnzprintf(side, sizeof(side), "no teams");
    else if (team >= 0 && team < 8)
        csnzprintf(side, sizeof(side), "%s", k_team[team]);
    else
        csnzprintf(side, sizeof(side), "team %ld", team);
    char line[160];
    if (difficulty > _bot_difficulty_auto && difficulty < k_bot_difficulties)
        csnzprintf(line, sizeof(line), "mp-bots: level: %s (%s) is %s this match\n", n ? name : "?", side, k_level[difficulty]);
    else
        csnzprintf(line, sizeof(line), "mp-bots: level: %s (%s) is auto, tier %d, this match\n", n ? name : "?", side, tier);
    port_write_error(line);
}

// How old its read of a moving target is, in ticks (track_delay_ticks, and on foot the hand's own track_delay):
// longer on Easy, shorter on Legendary and shorter again on Mythic, never under 2.
static int bot_difficulty_track_delay(int difficulty, int ticks)
{
    if (difficulty == _bot_difficulty_easy)
        return ticks + 3;
    const int quicker = difficulty == _bot_difficulty_legendary ? 1 : difficulty == _bot_difficulty_mythic ? 2 : 0;
    if (quicker == 0 || ticks <= 2)
        return ticks;
    return ticks - quicker < 2 ? 2 : ticks - quicker;
}

// Easy, Legendary and Mythic move a tier's aim past where any baked-in tier goes; Normal and Heroic leave it alone.
static void bot_difficulty_bend(s_bot_skill_profile &s, int difficulty)
{
    if (difficulty <= _bot_difficulty_auto || difficulty >= k_bot_difficulties)
        return;
    if (difficulty == _bot_difficulty_easy) {
        s.aim_gain *= 0.65f;
        s.aim_turn_rate *= 0.75f;
        s.lead_accuracy *= 0.7f;
        s.reaction_ticks += 5;
        s.strafe_chance *= 0.6f;
        s.crouch_strafe_chance *= 0.4f;
        s.jump_combat_chance *= 0.4f;
        s.grenade_chance *= 0.5f;
        s.headshot_skill *= 0.6f;
        s.pickup_desire *= 0.7f;
    } else if (difficulty == _bot_difficulty_legendary) {
        s.aim_gain *= 1.2f;
        s.aim_turn_rate *= 1.15f;
        if (s.reaction_ticks > 4)
            s.reaction_ticks--;
    } else if (difficulty == _bot_difficulty_mythic) {
        s.aim_gain *= 1.35f;
        s.aim_turn_rate *= 1.3f;
        if (s.reaction_ticks > 3)
            s.reaction_ticks = s.reaction_ticks - 2 < 3 ? 3 : s.reaction_ticks - 2;
        s.headshot_skill = clampf(s.headshot_skill * 1.05f, 0.0f, 1.0f);
    }
    // The wander and the read of a moving target, the same as on foot (mp_bots_step_aim.inl): this is what reaches
    // the aim in a vehicle, and on foot with the hand turned off.
    s.aim_jitter *= k_bot_difficulty_hand_scale[difficulty];
    s.track_delay_ticks = bot_difficulty_track_delay(difficulty, s.track_delay_ticks);
}

static int bot_difficulty_of(long abs)
{
    const int d = g_brains[abs & 15].difficulty;
    return (d > _bot_difficulty_auto && d < k_bot_difficulties) ? d : _bot_difficulty_auto;
}

static float bot_difficulty_cap_shift(long abs)
{
    return k_bot_difficulty_cap_shift[bot_difficulty_of(abs)];
}

static float bot_difficulty_hand_scale(long abs)
{
    return k_bot_difficulty_hand_scale[bot_difficulty_of(abs)];
}

static long bot_difficulty_react(long abs, long ticks)
{
    const int d = bot_difficulty_of(abs);
    if (d == _bot_difficulty_auto || ticks <= 0)
        return ticks;
    const long scaled = (long)((float)ticks * k_bot_difficulty_react_scale[d] + 0.5f);
    return scaled < 1 ? 1 : scaled;
}

// ---- Motion tracker ----
// A bot reads the same motion tracker a player has on screen, by the game's own rules for what shows on it
// (c_chud_motion_sensor, tu/interfacelibxbox/chud_motion_sensor.cpp): an enemy within the tracker's range, measured
// flat (it shows people on the floors above and below just the same, and not which), who is moving faster than a
// crouch-walk, firing, or in the middle of some action. Standing still or creeping about crouched keeps them off
// it. Walls make no difference to it. Whether there is a tracker at all, and how far it reaches, comes from the
// game type, as it does for a player.

static const long k_bot_radar_memory = 90; // ticks a dot that has gone out is still kept in mind

// The tracker's range in world units: 0 when the game type gives no tracker, or one that shows no enemies.
static float bot_radar_range(const player_datum *me, bool *always)
{
    long setting = me->player_traits.m_sensors.m_motion_tracker_setting;
    long range_setting = me->player_traits.m_sensors.m_motion_tracker_range_setting;
    if (setting == 0)
        setting = 3;
    *always = (setting == 4); // "enhanced": everyone in range shows, moving or not
    if (setting != 3 && setting != 4)
        return 0.0f; // off, or allies only
    float meters = range_setting == 0 ? 25.0f : me->player_traits.m_sensors.get_motion_tracker_range_meters();
    return meters * 0.328084f;
}

// Standing inside a radar jammer's field the tracker fills with false dots: nothing on it can be trusted.
static bool bot_radar_jammed(const real_point3d &head)
{
    if (!c_chud_manager::x_persistent_global_data)
        return false;
    // (A field is `updated_this_tick` from one tick of the game to the next, and `valid` until the display is next drawn:
    // going by that, how long a jammer lasted would depend on the frame rate.)
    for (const c_chud_equipment_effect_manager::s_noisemaker_zone &zone :
         c_chud_manager::x_persistent_global_data->m_equipment_effect_manager.m_noisemaker_zones) {
        if (zone.updated_this_tick && vec_dist_sq(head, zone.position) < zone.blip_radius * zone.blip_radius)
            return true;
    }
    return false;
}

// Does this enemy show as a dot on a tracker of that range held at my_pos, and where (flat position only)?
static bool bot_radar_shows(long unit_index, const real_point3d &my_pos, float range, bool always, real_point3d *out_pos)
{
    object_datum *unit = (object_datum *)object_try_and_get_unsafe_and_verify_type(unit_index, _object_mask_unit);
    if (!unit)
        return false;
    real_point3d at;
    object_get_origin(unit_index, &at);
    float dx = at.x - my_pos.x, dy = at.y - my_pos.y;
    if (dx * dx + dy * dy >= range * range)
        return false;
    if ((unit->flags & 1) != 0 || (unit->damage_flags & (1 << 2)) != 0)
        return false; // hidden, or dead
    *out_pos = at;
    if (always)
        return true;
    const unit_datum *u = (const unit_datum *)unit;
    if (u->unit.primary_fire_timer || u->unit.secondary_fire_timer)
        return true; // fired in the last third of a second
    const s_action_state *act = (u->unit.action.offset > 0 &&
        u->unit.action.size >= (short)sizeof(s_action_state))
        ? (const s_action_state *)((const char *)unit + u->unit.action.offset) : 0;
    if (act && act->throw_state != 0 && act->throw_state != 3)
        return true; // in the middle of an action
    if (object_velocity_exceeds_threshold(unit_index))
        return true;
    // Riding in something: what it is riding in is the dot.
    long root = object_get_ultimate_parent(unit_index);
    if (root != NONE && root != unit_index && object_try_and_get_unsafe_and_verify_type(root, 0xFFFFFFFFul) &&
        object_velocity_exceeds_threshold(root))
    {
        return true;
    }
    return false;
}

// Where to go to look for whoever a dot is. The tracker says where on the plan, not which floor: the waypoint
// nearest the dot is taken, on the bot's own floor if there is one there (a player's first guess), and once the bot
// has looked and seen nobody (level 1), on the nearest floor above or below instead.
static int bot_radar_node(const real_point3d &dot, float my_z, int level)
{
    int best = -1;
    float best_score = 1e30f;
    for (int i = 0; i < g_nav.count; i++) {
        if (g_nav.nodes[i].kind == 5)
            continue;
        const real_point3d &p = g_nav.nodes[i].pos;
        float dx = p.x - dot.x, dy = p.y - dot.y;
        float d2 = dx * dx + dy * dy;
        if (d2 > 2.5f * 2.5f)
            continue;
        float dz = fabsf(p.z - my_z);
        if (level != 0 && dz < 1.2f)
            continue;
        float score = dz * 2.0f + sqrtf(d2);
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

// ---- The objective ----
// What a game type asks of a player, worked out the same way on every map from what the game itself knows: where its
// flags, bombs, balls, hills, territories and zones are (the objects the map's maker put down, Forge included), who
// holds what, and whose turn it is to attack. A bot has one task at a time (s_bot_task): take something, carry it,
// stand in an area, guard a place, escort a teammate or hunt a marked enemy. Who does which is shared out by the
// kind of player each bot is: the ones that like holding positions stay back and guard, the roamers go forward.
// Everything a task is built on is something the game shows every player on screen (the waypoints over a flag, its
// carrier, the hill, the VIP): nothing here tells a bot where an unmarked enemy is.


#include "mp_bots_pace.inl"
#include "mp_bots_character.inl"

// Everyone in the game, as this code sees them (looked up once a tick).
struct s_obj_player {
    bool present, alive, bot, public_waypoint;
    int team; // the game's team number
    int side; // who is with whom (obj_side_of)
    long handle, unit, respawn_ticks;
    real_point3d pos;
    float positional;
    bool standing;       // alive, and not a body still falling
    float shield, body;
    real_vector3d vel;   // (worked out from where he was the tick before, so whatever he is riding counts)
    long hit_tick;       // when his shield or health last went down
};
static s_obj_player g_obj_players_live[16];
static const s_obj_player (*g_obj_players_seen)[16] = &g_obj_players_live;
#define g_obj_players (*g_obj_players_seen)
static long g_obj_tick = -1;

// 0.25 (a roamer) .. 0.9 (a position player): each bot's own taste, the same all match.
static float bot_style_positional(const player_datum *pl, int abs)
{
    long seed = port_is_virtual_bot_player_id(&pl->player_identifier) ? (long)pl->player_identifier.identifier[4] : (long)abs;
    // (Its patience, for a bot that has its character: mp_bots_character.inl.)
    if (g_char[abs & 15].set && !bot_ab_off(abs, k_bot_ab_character)) {
        s_bot_temper t;
        bot_char_temper(abs, &t);
        return 0.575f + 0.325f * t.patient;
    }
    return 0.25f + 0.65f * (float)((seed * 37 + 11) % 100) / 100.0f;
}

// Who is with whom. Teams in a team game. In Infection the living against the dead. In Juggernaut, where the game
// type says so, everyone against the juggernaut. Otherwise every player is a side of their own.
static int obj_side_of(int abs, const player_datum *pl)
{
    s_game_engine_globals *ge = game_engine_globals;
    if (ge && ge->game_engine_index == _game_engine_type_infection) {
        const s_infection_globals &inf = ((game_engine_infection_engine_globals *)ge)->infection;
        return (inf.zombie_bitvector & (1 << abs)) != 0 ? 100 : 101;
    }
    if (ge && ge->game_engine_index == _game_engine_type_juggernaut && juggernaut_variant &&
        juggernaut_variant->get_allied_against_juggernaut())
    {
        const s_juggernaut_globals &js = ge->juggernaut();
        if (js.juggernaut_player_index != NONE)
            return (js.juggernaut_delay_ticks <= 0 && (js.juggernaut_player_index & 0xFFFF) == abs) ? 100 : 101;
    }
    if (game_engine_has_teams())
        return (int)pl->configuration.host.team_index;
    return 200 + abs;
}

static int player_abs_of(const player_datum *pl)
{
    s_data_array *players = tls_player_data();
    if (!players || !players->data || !pl || players->size <= 0)
        return -1;
    return (int)(((const char *)pl - (const char *)players->data) / players->size);
}

static bool is_enemy_player(const player_datum *me, const player_datum *other, bool team_game)
{
    (void)team_game;
    if (!me || !other || me == other)
        return false;
    if ((other->flags & 2) != 0) // left game
        return false;
    if (other->unit_index == NONE)
        return false;
    return obj_side_of(player_abs_of(me), me) != obj_side_of(player_abs_of(other), other);
}

static void obj_update_roster(long now_tick, s_data_array *players)
{
    if (g_obj_tick == now_tick)
        return;
    const bool next = (g_obj_tick == now_tick - 1);
    g_obj_tick = now_tick;
    for (int i = 0; i < 16; i++)
        g_obj_players_live[i].present = false;
    c_data_iterator<player_datum> it;
    it.begin(players);
    while (it.next()) {
        player_datum *pl = it.get_datum();
        int abs = (int)(it.get_index() & 0xFFFF);
        if (!pl || (pl->flags & 2) != 0 || abs < 0 || abs >= 16)
            continue;
        s_obj_player &o = g_obj_players_live[abs];
        o.present = true;
        o.handle = it.get_index();
        o.team = (int)pl->configuration.host.team_index;
        o.side = obj_side_of(abs, pl);
        o.bot = port_is_virtual_bot_player_id(&pl->player_identifier) || bot_sim_enabled();
        o.positional = bot_style_positional(pl, abs);
        const s_obj_player was = o;
        o.unit = pl->unit_index;
        o.respawn_ticks = pl->respawn_timer;
        // Same enemy permission as c_game_engine::should_draw_nav_point.
        o.public_waypoint = pl->player_traits.get_appearance_traits()->get_waypoint_setting() == _waypoint_all;
        o.alive = o.standing = false;
        o.vel.i = o.vel.j = o.vel.k = 0.0f;
        const object_datum *u = (o.unit != NONE)
            ? (const object_datum *)object_try_and_get_unsafe_and_verify_type(o.unit, _object_mask_unit) : 0;
        if (!u)
            continue;
        o.alive = true;
        // (unit_index can stay on a dying body for ten or fifteen ticks.)
        o.standing = (u->flags & 1) == 0 && (u->damage_flags & (1 << 2)) == 0;
        object_get_origin(o.unit, &o.pos);
        o.shield = u->shield_vitality;
        o.body = u->body_vitality;
        if (!next || !was.alive || was.unit != o.unit) {
            o.hit_tick = now_tick - 100000;
            continue;
        }
        if (o.shield + o.body < was.shield + was.body - 0.004f)
            o.hit_tick = now_tick;
        const float dx = o.pos.x - was.pos.x, dy = o.pos.y - was.pos.y, dz = o.pos.z - was.pos.z;
        if (dx * dx + dy * dy + dz * dz < 1.7f) { // (a teleporter is not a speed)
            o.vel.i = dx * 30.0f;
            o.vel.j = dy * 30.0f;
            o.vel.k = dz * 30.0f;
        }
    }
}

static bool team_area_ready(int self);
static bool team_area_claim(int self, int kind, const real_point3d &target, const c_area *area,
    int subject, bool contested, bool fallback, bool *covered = nullptr);
static void team_watch_sector(s_bot_task *t, int self, const real_point3d &centre, real_point3d front);

// Dynamic, human-aware attacker/defender role split:
//   - Counts ALL teammates on `me.side` (humans + bots) when sizing the defensive line.
//   - Counts human teammates already defending near `defend_pos` (within 14 wu) and subtracts them from
//     the bots needed on defense, so bots push when humans defend and anchor defense when humans push.
//   - Blends `positional` taste with proximity to `defend_pos` so the bot nearest home naturally stays back
//     rather than pulling a bot deep in enemy territory back across the map.
static bool obj_stays_back(int abs, float share, int at_least, const real_point3d *defend_pos = 0)
{
    const s_obj_player &me = g_obj_players[abs];
    int total_team = 0;
    int bot_count = 0;
    int human_defending = 0;
    for (int i = 0; i < 16; i++) {
        const s_obj_player &o = g_obj_players[i];
        if (!o.present || o.side != me.side)
            continue;
        total_team++;
        if (o.bot) {
            bot_count++;
        } else if (defend_pos && o.alive && vec_dist_2d(o.pos, *defend_pos) < 14.0f) {
            human_defending++;
        }
    }
    if (bot_count <= 0)
        return false;
    int want_total = (int)((float)total_team * share + 0.5f);
    if (want_total < at_least)
        want_total = at_least;
    if (want_total > total_team - 1)
        want_total = total_team - 1;
    int want_bots = want_total - human_defending;
    if (want_bots <= 0)
        return false;
    if (want_bots > bot_count)
        want_bots = bot_count;
    // Never hold every single bot back if there are no humans attacking either.
    if (total_team == bot_count && want_bots > bot_count - 1)
        want_bots = bot_count - 1;

    auto def_affinity = [&](int idx) -> float {
        const s_obj_player &o = g_obj_players[idx];
        float aff = o.positional;
        if (defend_pos && o.alive) {
            float d = vec_dist_2d(o.pos, *defend_pos);
            aff += clampf((22.0f - d) / 40.0f, -0.35f, 0.45f);
        }
        return aff;
    };
    float my_aff = def_affinity(abs);
    int ahead = 0;
    for (int i = 0; i < 16; i++) {
        const s_obj_player &o = g_obj_players[i];
        if (i == abs || !o.present || !o.bot || o.side != me.side)
            continue;
        float oa = def_affinity(i);
        if (oa > my_aff || (oa == my_aff && i < abs))
            ahead++;
    }
    return ahead < want_bots;
}

// How many living players on this bot's side are nearer to a point than it is.
static int obj_nearer_friends(int abs, const real_point3d &pos)
{
    const s_obj_player &me = g_obj_players[abs];
    float mine = vec_dist_sq(me.pos, pos);
    int nearer = 0;
    for (int i = 0; i < 16; i++) {
        const s_obj_player &o = g_obj_players[i];
        if (i != abs && o.present && o.alive && o.side == me.side && vec_dist_sq(o.pos, pos) < mine)
            nearer++;
    }
    return nearer;
}

// The middle of the living players on this bot's side, itself left out. False when there are none.
static bool obj_friends_middle(int abs, real_point3d *out)
{
    const s_obj_player &me = g_obj_players[abs];
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int n = 0;
    for (int i = 0; i < 16; i++) {
        const s_obj_player &o = g_obj_players[i];
        if (i == abs || !o.present || !o.alive || o.side != me.side)
            continue;
        x += o.pos.x;
        y += o.pos.y;
        z += o.pos.z;
        n++;
    }
    if (n == 0)
        return false;
    out->x = x / (float)n;
    out->y = y / (float)n;
    out->z = z / (float)n;
    return true;
}

// Where a flag, bomb or ball is: with whoever carries it, or where it lies.
static bool obj_tracker_pos(const s_multiplayer_weapon_tracker &tr, real_point3d *out)
{
    if (tr.weapon_index == NONE)
        return false;
    if (tr.owner_unit_index != NONE && object_try_and_get_unsafe_and_verify_type(tr.owner_unit_index, _object_mask_unit)) {
        object_get_origin(tr.owner_unit_index, out);
        return true;
    }
    if (!object_try_and_get_unsafe_and_verify_type(tr.weapon_index, _object_mask_all))
        return false;
    object_get_origin(tr.weapon_index, out);
    return true;
}

static bool director_reported_player(int self, int other, long now, real_point3d *out);

// Only fresh reports permit a direct hunt. Older evidence can still
// guide a room search through the Director's movement advice.
static bool obj_reported_position(int self, long now, const s_multiplayer_weapon_tracker &tr, real_point3d *out)
{
    if (tr.owner_player_index == NONE)
        return tr.owner_unit_index == NONE && obj_tracker_pos(tr, out);
    int other = (int)(tr.owner_player_index & 0xffff);
    if (other >= 16)
        return false;
    if (other == self || (g_obj_players[other].present && g_obj_players[other].side == g_obj_players[self].side))
        return obj_tracker_pos(tr, out);
    return director_reported_player(self, other, now, out);
}

// The flag, bomb or ball this player is carrying, if any.
static const s_multiplayer_weapon_tracker *bot_carried_objective(long player_handle)
{
    s_game_engine_globals *ge = game_engine_globals;
    if (!ge)
        return 0;
    long engine = ge->game_engine_index;
    if (engine != _game_engine_type_ctf && engine != _game_engine_type_assault && engine != _game_engine_type_oddball)
        return 0;
    long count = ge->multiplayer_weapon_count;
    if (count > 8)
        count = 8;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index != NONE && tr.owner_player_index == player_handle)
            return &tr;
    }
    return 0;
}

// The game's record of a flag, bomb or ball, from the object itself.
static const s_multiplayer_weapon_tracker *bot_objective_tracker(long weapon_index)
{
    s_game_engine_globals *ge = game_engine_globals;
    if (!ge || weapon_index == NONE)
        return 0;
    long count = ge->multiplayer_weapon_count;
    if (count > 8)
        count = 8;
    for (long i = 0; i < count; i++) {
        if (ge->multiplayer_weapons[i].weapon_index == weapon_index)
            return &ge->multiplayer_weapons[i];
    }
    return 0;
}

template <class t_area, long k_count>
static const t_area *obj_nearest_area(c_area_set<t_area, k_count> &set, const real_point3d &from, real_point3d *out_pos,
    float *out_dist = 0)
{
    const t_area *best = 0;
    float best_d = 1e30f;
    long n = set.m_area_count;
    if (n > k_count)
        n = k_count;
    for (long i = 0; i < n; i++) {
        const t_area &a = set.m_areas[i];
        if (a.m_object_index == NONE)
            continue;
        real_point3d c;
        a.get_center(&c);
        float d = vec_dist(from, c);
        if (d < best_d) {
            best_d = d;
            best = &a;
            *out_pos = c;
        }
    }
    if (best && out_dist)
        *out_dist = best_d;
    return best;
}

// The one of a set of areas that is in play now (the hill, the zone to get to, the safe haven).
template <class t_area, long k_count>
static const t_area *obj_selected_area(c_area_set<t_area, k_count> &set)
{
    long n = set.m_area_count;
    if (n > k_count)
        n = k_count;
    for (long i = 0; i < n; i++) {
        const t_area &a = set.m_areas[i];
        if (a.m_object_index != NONE && a.is_selected())
            return &a;
    }
    return 0;
}

static bool obj_in_area(const c_area *area, const real_point3d &feet)
{
    real_point3d body = { feet.x, feet.y, feet.z + 0.35f };
    return area->point_inside(&feet) || area->point_inside(&body);
}

// Forward declarations for Halo 3 Objective Craft helpers (mp_bots_obj.inl / mp_bots_game.inl)
static void tele_event(long tick, long player_abs, const char *ev, long a, long b);
static long world_time_left_ticks(void);
static int world_hill_allies_inside(int side, bool *out_ours_only);
static bool plan_side_threat_near(int side, const real_point3d &place, float range, long now_tick, long max_age,
    real_point3d *out);
static bool bot_obj_enemy_near_site(int side, const real_point3d &site_pos, float radius, long now_tick, long max_age);
static bool bot_obj_pick_safe_pocket(int self_abs, int side, const real_point3d &anchor, float min_r, float max_r,
    long now_tick, real_point3d *out_pos);
static real_point3d bot_obj_lead_point(int self_abs, const real_point3d &carrier_pos, const real_point3d &goal_pos,
    float lead_dist);
static bool bot_ctf_flag_at_home_to_score(void);
static const c_area *bot_king_next_ordered_hill(long *out_ticks_left, bool *out_is_random);
static bool bot_infection_stronghold(const s_infection_globals &inf, long now_tick, real_point3d *out_pos);

// Capture the Flag. A flag's number is the team it belongs to (8: one nobody owns). A team scores by carrying an
// enemy flag into its own return area; its own flag, dropped, goes home when a teammate stands by it.
static void obj_choose_ctf(int abs, long my_handle, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const s_obj_player &me = g_obj_players[abs];
    int team = me.team;
    int des = (int)game_engine_team_index_to_team_designator((e_game_team)team);
    long count = ge->multiplayer_weapon_count;
    if (count > 8)
        count = 8;
    const s_multiplayer_weapon_tracker *own = 0, *held = 0;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index == NONE || tr.multiplayer_weapon_identifier < 0 || tr.multiplayer_weapon_identifier > 8)
            continue;
        if (tr.owner_player_index == my_handle)
            held = &tr;
        if (tr.multiplayer_weapon_identifier == team)
            own = &tr;
    }
    real_point3d home = my_pos;
    const c_area *home_area = (des >= 0 && des < 9) ? obj_nearest_area(ge->ctf.goal_areas_by_team_designator[des], my_pos, &home) : 0;
    bool own_away = (own && team >= 0 && team < 9 && (ge->ctf.flag_weapon_flags[team] & 1) != 0);
    if (held) {
        if (home_area) {
            // Own-flag-away discipline: when flag-at-home-to-score is active and our flag is away,
            // hold a safe defensive pocket near home base instead of standing exposed on the cap plate!
            if (own_away && bot_ctf_flag_at_home_to_score() && vec_dist_2d(my_pos, home) < 18.0f) {
                real_point3d pocket = home;
                bot_obj_pick_safe_pocket(abs, me.side, home, 4.5f, 13.0f, now_tick, &pocket);
                obj_task(t, _bot_task_guard, 2, pocket);
                t->radius = 5.5f;
                t->shy = true;
            } else {
                obj_task(t, _bot_task_carry, 2, home);
                t->area = home_area;
            }
        }
        return;
    }
    // Just juggled an enemy flag forward: immediately re-grab our own tossed flag with top priority!
    if (abs >= 0 && abs < 16 && now_tick < g_brains[abs].juggle_regrab_until) {
        for (long i = 0; i < count; i++) {
            const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
            if (tr.weapon_index == NONE || tr.multiplayer_weapon_identifier < 0 || tr.multiplayer_weapon_identifier > 8 || tr.multiplayer_weapon_identifier == team || tr.owner_player_index != NONE)
                continue;
            real_point3d p;
            if (obj_reported_position(abs, now_tick, tr, &p) && vec_dist(my_pos, p) < 10.0f) {
                obj_task(t, _bot_task_take, 3, p);
                t->object_index = tr.weapon_index;
                return;
            }
        }
    }
    // With a flag of their own to mind and one to go and get, a third stay back. With only one to mind (the
    // defenders of a one-flag game), two thirds do.
    bool anything_to_take = false;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index != NONE && tr.multiplayer_weapon_identifier >= 0 && tr.multiplayer_weapon_identifier <= 8 && tr.multiplayer_weapon_identifier != team)
            anything_to_take = true;
    }
    real_point3d ctf_def_pos = home;
    if (own && !own_away)
        obj_reported_position(abs, now_tick, *own, &ctf_def_pos);
    bool back = own ? obj_stays_back(abs, anything_to_take ? 0.34f : 0.67f, 1, &ctf_def_pos) : false;
    if (own_away) {
        real_point3d fp;
        if (obj_reported_position(abs, now_tick, *own, &fp)) {
            if (own->owner_player_index != NONE) {
                // Someone is running off with our flag: prioritize returning it (up to 3 teammates collapse!).
                if (back || vec_dist(my_pos, fp) < 38.0f || obj_nearer_friends(abs, fp) < 3) {
                    obj_task(t, _bot_task_hunt, 2, fp);
                    t->object_index = own->owner_unit_index;
                    t->player_abs = own->owner_player_index & 0xFFFF;
                    int c = (int)t->player_abs;
                    if (c >= 0 && c < 16 && g_obj_players[c].present) {
                        int cdes = (int)game_engine_team_index_to_team_designator((e_game_team)g_obj_players[c].team);
                        if (cdes >= 0 && cdes < 9 && obj_nearest_area(ge->ctf.goal_areas_by_team_designator[cdes], fp, &t->dest))
                            t->has_dest = true;
                    }
                    return;
                }
            } else if (back || obj_nearer_friends(abs, fp) < 3 || vec_dist(my_pos, fp) < 16.0f) {
                // Lying where it was dropped: return it urgently (especially if our carrier is waiting to cap!).
                obj_task(t, _bot_task_stand, 2, fp);
                t->radius = 0.45f;
                return;
            }
        }
    }
    // An enemy flag: one a teammate is bringing home, or one to go and get.
    const s_multiplayer_weapon_tracker *friend_carry = 0, *target = 0;
    real_point3d friend_pos = my_pos, target_pos = my_pos;
    float target_d = 1e30f;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index == NONE || tr.multiplayer_weapon_identifier < 0 || tr.multiplayer_weapon_identifier > 8 || tr.multiplayer_weapon_identifier == team)
            continue;
        real_point3d p;
        if (!obj_reported_position(abs, now_tick, tr, &p))
            continue;
        if (tr.owner_player_index != NONE) {
            int c = (int)(tr.owner_player_index & 0xFFFF);
            if (c >= 0 && c < 16 && g_obj_players[c].present && g_obj_players[c].side == me.side) {
                friend_carry = &tr;
                friend_pos = p;
                continue;
            }
        }
        float d = vec_dist(my_pos, p);
        if (d < target_d) {
            target_d = d;
            target = &tr;
            target_pos = p;
        }
    }
    if (back) {
        real_point3d post = home;
        if (!own_away)
            obj_reported_position(abs, now_tick, *own, &post);
        else if (des >= 0 && des < 9)
            obj_nearest_area(ge->ctf.spawn_areas_by_team_designator[des], my_pos, &post);
        obj_task(t, _bot_task_guard, 1, post);
        t->radius = 9.0f;
        return;
    }
    if (friend_carry) {
        // Lead 7 wu AHEAD of our flag carrier toward home to block & clear interceptors!
        real_point3d lead = home_area ? bot_obj_lead_point(abs, friend_pos, home, 7.5f) : friend_pos;
        obj_task(t, _bot_task_escort, 1, lead);
        t->object_index = friend_carry->owner_unit_index;
        t->has_dest = home_area != 0;
        if (t->has_dest)
            t->dest = home;
        t->radius = 6.5f;
        return;
    }
    if (target) {
        if (target->owner_player_index != NONE) {
            obj_task(t, _bot_task_hunt, 1, target_pos);
            t->object_index = target->owner_unit_index;
            t->player_abs = target->owner_player_index & 0xFFFF;
        } else {
            obj_task(t, _bot_task_take, target_d < 35.0f ? 2 : 1, target_pos);
            t->object_index = target->weapon_index;
        }
    }
}

// Assault. A bomb's number is the team that plants it (8: anybody's). It is armed by standing with it in an enemy
// goal for a few seconds, then goes off after its fuse unless a defender stands in that goal long enough first.
static void obj_choose_assault(int abs, long my_handle, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const s_obj_player &me = g_obj_players[abs];
    int team = me.team;
    int des = (int)game_engine_team_index_to_team_designator((e_game_team)team);
    long count = ge->multiplayer_weapon_count;
    if (count > 8)
        count = 8;
    const s_multiplayer_weapon_tracker *held = 0, *ours = 0, *theirs = 0;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index == NONE || tr.multiplayer_weapon_identifier < 0 || tr.multiplayer_weapon_identifier > 8)
            continue;
        if (tr.owner_player_index == my_handle)
            held = &tr;
        if (tr.multiplayer_weapon_identifier == team || tr.multiplayer_weapon_identifier == 8)
            ours = &tr;
        else
            theirs = &tr;
    }
    auto goal_near = [&](const real_point3d &from, bool enemy_only, real_point3d *out_pos, int *out_des) -> const c_area * {
        const c_area *best = 0;
        float best_d = 1e30f;
        for (int d = 0; d < 8; d++) {
            if (enemy_only && d == des)
                continue;
            real_point3d c;
            float dist = 0.0f;
            const c_area *a = obj_nearest_area(ge->assault.goal_areas_by_team_designator[d], from, &c, &dist);
            if (a && dist < best_d) {
                best_d = dist;
                best = a;
                *out_pos = c;
                if (out_des)
                    *out_des = d;
            }
        }
        return best;
    };
    if (held) {
        real_point3d goal = my_pos;
        const c_area *area = goal_near(my_pos, true, &goal, 0);
        if (area) {
            obj_task(t, _bot_task_stand, 2, goal);
            t->area = area;
        }
        return;
    }
    // A bomb that is armed: in our goal, nearest 1-2 teammates defuse urgently while excess teammates clear
    // defenders right on site so a single grenade doesn't wipe all defusers; in theirs, guard until detonation.
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index == NONE || tr.multiplayer_weapon_identifier < 0 || tr.multiplayer_weapon_identifier > 8 || (ge->assault.bomb_flags[tr.multiplayer_weapon_identifier] & 4) == 0)
            continue;
        real_point3d bomb, goal = my_pos;
        if (!obj_reported_position(abs, now_tick, tr, &bomb))
            continue;
        int at_des = -1;
        const c_area *area = goal_near(bomb, false, &goal, &at_des);
        if (!area)
            continue;
        if (at_des == des) {
            long tl = world_time_left_ticks();
            bool urgent_clock = (tl >= 0 && tl < 900);
            if (urgent_clock || obj_nearer_friends(abs, goal) < 2 || !bot_obj_enemy_near_site(me.side, goal, 9.0f, now_tick, 90)) {
                obj_task(t, _bot_task_stand, 2, goal);
                t->area = area;
            } else {
                // Already 2 teammates closer to defuse and enemies contesting: clear attackers around site!
                obj_task(t, _bot_task_guard, 2, goal);
                t->radius = 8.0f;
            }
        } else {
            obj_task(t, _bot_task_guard, 1, goal);
            t->radius = 7.5f;
        }
        return;
    }
    real_point3d assault_own_goal = my_pos;
    bool has_assault_own_goal = (des >= 0 && des < 9 && obj_nearest_area(ge->assault.goal_areas_by_team_designator[des], my_pos, &assault_own_goal) != 0);
    const real_point3d *assault_def_ptr = has_assault_own_goal ? &assault_own_goal : 0;
    bool back = ours ? (theirs != 0 && obj_stays_back(abs, 0.34f, 1, assault_def_ptr)) : obj_stays_back(abs, 0.67f, 1, assault_def_ptr);
    if (ours && !back) {
        real_point3d p;
        if (obj_reported_position(abs, now_tick, *ours, &p)) {
            if (ours->owner_player_index != NONE) {
                int c = (int)(ours->owner_player_index & 0xFFFF);
                if (c >= 0 && c < 16 && g_obj_players[c].present && g_obj_players[c].side == me.side) {
                    // Blocker/runner coordination: escorts lead 8 wu AHEAD of our bomb carrier toward the plant site
                    // to clear defenders before the carrier arrives!
                    real_point3d enemy_goal = p;
                    const c_area *eg = goal_near(p, true, &enemy_goal, 0);
                    real_point3d lead = eg ? bot_obj_lead_point(abs, p, enemy_goal, 8.5f) : p;
                    // If defenders are spotted right on the plant site and carrier is within 18 wu, push hard to clear!
                    int w = (eg && vec_dist_2d(p, enemy_goal) < 18.0f &&
                        bot_obj_enemy_near_site(me.side, enemy_goal, 9.5f, now_tick, 90)) ? 2 : 1;
                    obj_task(t, _bot_task_escort, w, lead);
                    t->object_index = ours->owner_unit_index;
                    t->has_dest = eg != 0;
                    t->dest = enemy_goal;
                    t->radius = 6.5f;
                } else {
                    obj_task(t, _bot_task_hunt, 2, p);
                    t->object_index = ours->owner_unit_index;
                    t->player_abs = c;
                }
            } else {
                obj_task(t, _bot_task_take, vec_dist(my_pos, p) < 9.0f ? 2 : 1, p);
                t->object_index = ours->weapon_index;
            }
            return;
        }
    }
    real_point3d post = my_pos;
    const c_area *own_goal = (des >= 0 && des < 9) ? obj_nearest_area(ge->assault.goal_areas_by_team_designator[des], my_pos, &post) : 0;
    if (!own_goal)
        return;
    if (theirs && theirs->owner_player_index != NONE) {
        real_point3d p;
        if (obj_reported_position(abs, now_tick, *theirs, &p) && vec_dist(p, post) < 30.0f) {
            obj_task(t, _bot_task_hunt, 2, p);
            t->object_index = theirs->owner_unit_index;
            t->player_abs = theirs->owner_player_index & 0xFFFF;
            t->has_dest = true;
            t->dest = post;
            return;
        }
    }
    if (back) {
        obj_task(t, _bot_task_guard, 1, post);
        t->radius = 9.0f;
    }
}

// Oddball. Holding the ball scores. Carrier sets up in a defensible backline pocket (or drops skull to win a
// winnable 1v1 and re-grabs after); teammates screen chokes between the carrier and approaching enemies.
static void obj_choose_oddball(int abs, long my_handle, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const s_obj_player &me = g_obj_players[abs];
    long count = ge->multiplayer_weapon_count;
    if (count > 8)
        count = 8;
    const s_multiplayer_weapon_tracker *best = 0;
    real_point3d best_pos = my_pos;
    float best_d = 1e30f, best_rank = 1e30f;
    for (long i = 0; i < count; i++) {
        const s_multiplayer_weapon_tracker &tr = ge->multiplayer_weapons[i];
        if (tr.weapon_index == NONE)
            continue;
        if (tr.owner_player_index == my_handle) {
            real_point3d anchor = my_pos;
            bool with_team = game_engine_has_teams() && obj_friends_middle(abs, &anchor);
            // Keep our existing safe pocket if it is still safe and near our team (prevents carrier reversals!).
            real_point3d pocket = anchor;
            bool keep_prev = (abs >= 0 && abs < 16 && g_brains[abs].task.kind == _bot_task_guard &&
                g_brains[abs].task.shy && vec_dist_2d(g_brains[abs].task.pos, anchor) < (with_team ? 14.0f : 18.0f) &&
                !bot_obj_enemy_near_site(me.side, g_brains[abs].task.pos, 7.5f, now_tick, 90));
            if (keep_prev)
                pocket = g_brains[abs].task.pos;
            else
                bot_obj_pick_safe_pocket(abs, me.side, anchor, 2.0f, with_team ? 11.0f : 16.0f, now_tick, &pocket);
            obj_task(t, _bot_task_guard, 2, pocket);
            t->radius = with_team ? 6.5f : 11.0f;
            t->shy = true;
            return;
        }
        real_point3d p;
        if (!obj_reported_position(abs, now_tick, tr, &p))
            continue;
        float d = vec_dist(my_pos, p);
        // With several balls, do not leave a holder who has settled for one that is only slightly nearer.
        float rank = d;
        if (tr.owner_player_index != NONE) {
            s_bot_temper tp;
            bot_char_temper(abs, &tp);
            rank -= 6.0f * journey_drive(g_journey_pursuit[abs], tr.owner_unit_index, now_tick, tp.objective, tp.bold);
        }
        if (rank < best_rank) {
            best_rank = rank;
            best_d = d;
            best = &tr;
            best_pos = p;
        }
    }
    if (!best)
        return;
    if (best->owner_player_index != NONE) {
        int c = (int)(best->owner_player_index & 0xFFFF);
        if (c >= 0 && c < 16 && g_obj_players[c].present && g_obj_players[c].side == me.side) {
            // Screen exterior chokes 7.5 wu outward from our carrier toward the nearest recent enemy sighting!
            real_point3d screen = best_pos;
            real_point3d threat = best_pos;
            if (plan_side_threat_near(me.side, best_pos, 32.0f, now_tick, 210, &threat))
                screen = bot_obj_lead_point(abs, best_pos, threat, 7.5f);
            if (!team_area_claim(abs, _team_protect, best_pos, nullptr, c, false, true)) {
                team_watch_sector(t, abs, best_pos, threat);
                return;
            }
            obj_task(t, _bot_task_escort, 1, screen);
            t->object_index = best->owner_unit_index;
            t->radius = 7.5f;
        } else {
            if (best_d > 7.0f && !team_area_claim(abs, _team_hunter, best_pos, nullptr, c, false, true)) {
                team_watch_sector(t, abs, best_pos, best_pos);
                return;
            }
            obj_task(t, _bot_task_hunt, best_d < 12.0f ? 2 : 1, best_pos);
            t->object_index = best->owner_unit_index;
            t->player_abs = c;
        }
    } else {
        // Just intentionally dropped the skull to win a 1v1: stay in fight mode briefly if an enemy is right here!
        if (abs >= 0 && abs < 16 && now_tick < g_brains[abs].oddball_drop_until &&
            bot_obj_enemy_near_site(me.side, my_pos, 14.0f, now_tick, 45))
        {
            obj_task(t, _bot_task_guard, 1, best_pos);
            t->radius = 7.0f;
            return;
        }
        if (!team_area_claim(abs, _team_loose, best_pos, nullptr, -1, false, true)) {
            team_watch_sector(t, abs, best_pos, best_pos);
            return;
        }
        obj_task(t, _bot_task_take, (best_d < 12.0f || obj_nearer_friends(abs, best_pos) < 2) ? 2 : 1, best_pos);
        t->object_index = best->weapon_index;
    }
}

static float world_king_guard_share(int side); // (mp_bots_game.inl)

// King of the Hill. 1-2 players score inside while teammates guard exterior sightlines/chokes.
// When the gametype uses ordered hills (`_area_cycle_sequential`) and the legal HUD timer has <= 9s left,
// non-scoring guards / distant players pre-rotate to the next ordered hill (never cheats random hills!).
static void obj_choose_king(int abs, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const c_area *hill = obj_selected_area(ge->king().the_hills);
    if (!hill)
        return;
    real_point3d centre;
    hill->get_center(&centre);
    int side = g_obj_players[abs].side;
    bool ours_only = false;
    int allies_in_hill = world_hill_allies_inside(side, &ours_only);
    bool inside_now = obj_in_area(hill, my_pos);
    float d_hill = vec_dist(my_pos, centre);

    long ticks_left = -1;
    bool is_random = false;
    const c_area *next_hill = bot_king_next_ordered_hill(&ticks_left, &is_random);
    bool guard_role = game_engine_has_teams() && obj_stays_back(abs, world_king_guard_share(side), 0, &centre);
    // Anti-grenade-pile cap + role hysteresis: if 2+ teammates are already scoring, distant teammates (> 9 wu)
    // hold exterior chokes; keep bots already committed to standing/guarding near the hill from flipping every second.
    if (game_engine_has_teams() && !inside_now && d_hill > 9.0f && allies_in_hill >= 2 && ours_only)
        guard_role = true;
    if (abs >= 0 && abs < 16 && !inside_now && d_hill <= 12.0f &&
        g_brains[abs].task.kind == _bot_task_stand && g_brains[abs].task.area == hill && allies_in_hill < 3)
        guard_role = false;

    // Keep live scorers on the point. With no scorer, keep a designated
    // entrant until the switch is closer than their likely arrival.
    guard_role = !team_area_claim(abs, _team_hill, centre, hill, -1, !ours_only, !guard_role);

    // Fair legal pre-rotation on ordered hills (~9s before move):
    if (next_hill && ticks_left > 0 && ticks_left <= 270) {
        bool peel_early = team_area_ready(abs)
            ? guard_role || (!inside_now && d_hill*10.0f > ticks_left)
            : guard_role || (d_hill > 14.0f && !inside_now) ||
                (ticks_left <= 150 && allies_in_hill >= 2 && (abs & 1) == 0);
        if (peel_early) {
            real_point3d next_c;
            next_hill->get_center(&next_c);
            obj_task(t, _bot_task_guard, 2, next_c);
            t->radius = 8.0f;
            if ((now_tick % 60) == 0)
                tele_event(now_tick, abs, "hillrot", ticks_left / 30, 0);
            return;
        }
    } else if (is_random && ticks_left > 0 && ticks_left <= 150 && d_hill > 16.0f && !inside_now) {
        // Random hill order with <= 5s left and we're too far to score: don't sprint into a dead hill; take map control.
        return;
    }

    if (guard_role) {
        obj_task(t, _bot_task_guard, 1, centre);
        t->radius = 12.0f;
        return;
    }
    obj_task(t, _bot_task_stand, 2, centre);
    t->area = hill;
}

// Territories. A territory is taken by standing in it with no enemy in it, faster with more players. One being
// taken from this side is saved by standing in it.
static void obj_choose_territories(int abs, const real_point3d &my_pos, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const s_obj_player &me = g_obj_players[abs];
    s_territories_globals &tg = ge->territories();
    int des = (int)game_engine_team_index_to_team_designator((e_game_team)me.team);
    long n = tg.number_of_areas;
    if (n > 8)
        n = 8;
    bool one_sided = false;
    {
        const c_game_variant *gv = current_game_variant();
        const c_game_engine_territories_variant *v = 0;
        if (gv && gv->get_active_variant()->can_be_cast_to(_game_engine_type_territories, (const void **)&v) && v)
            one_sided = v->get_one_sided();
    }
    int owned = 0;
    // 1. One of this side's being taken, or with the enemy standing in it.
    int save = -1;
    float save_d = 1e30f;
    for (long i = 0; i < n; i++) {
        const s_territory_data &a = tg.areas[i];
        if (a.m_object_index == NONE || a.controlling_team_designator != des)
            continue;
        if (a.state != 1)
            owned++;
        if (a.state != 2 && a.state != 3)
            continue;
        real_point3d c;
        a.get_center(&c);
        float d = vec_dist(my_pos, c);
        if (d < save_d && team_area_claim(abs, _team_territory, c, &a, -1, true,
                d < 15.0f || obj_nearer_friends(abs, c) < 2)) {
            save_d = d;
            save = (int)i;
        }
    }
    if (save >= 0) {
        real_point3d c;
        tg.areas[save].get_center(&c);
        obj_task(t, _bot_task_stand, 2, c);
        t->area = &tg.areas[save];
        t->key = save;
        return;
    }
    // 2. One to take: the nearest, the ones teammates are already going for counting as further off.
    int take = -1;
    bool guard_capture = false;
    float take_score = 1e30f, take_d = 0.0f;
    for (long i = 0; i < n; i++) {
        const s_territory_data &a = tg.areas[i];
        if (a.m_object_index == NONE || a.controlling_team_designator == des || a.state == 1)
            continue;
        real_point3d c;
        a.get_center(&c);
        float d = vec_dist(my_pos, c);
        int going = 0;
        for (int b = 0; b < 16; b++) {
            if (b != abs && g_obj_players[b].present && g_obj_players[b].side == me.side && g_brains[b].alive &&
                g_brains[b].task.kind == _bot_task_stand && g_brains[b].task.key == (int)i)
            {
                going++;
            }
        }
        bool covered = false;
        bool entrant = team_area_claim(abs, _team_territory, c, &a, -1, a.state == 3, true, &covered);
        float score = d + 9.0f * (float)going;
        if (!entrant) score += covered ? 22.0f : 7.0f;
        if (des >= 0 && des < 8 && a.team_capture_time[des] > 0)
            score *= 0.7f;
        if (score < take_score) {
            take_score = score;
            take = (int)i;
            take_d = d;
            guard_capture = covered;
        }
    }
    real_point3d terr_def_pos = my_pos;
    bool has_terr_def = false;
    if (owned > 0) {
        for (long i = 0; i < n; i++) {
            const s_territory_data &a = tg.areas[i];
            if (a.m_object_index != NONE && a.controlling_team_designator == des && a.state != 1) {
                a.get_center(&terr_def_pos);
                has_terr_def = true;
                break;
            }
        }
    }
    bool back = (!one_sided && owned > 0 && obj_stays_back(abs, 0.3f, 0, has_terr_def ? &terr_def_pos : 0));
    if (take >= 0 && !back) {
        real_point3d c;
        tg.areas[take].get_center(&c);
        if (guard_capture) {
            team_watch_sector(t, abs, c, c);
            t->key = take;
            return;
        }
        obj_task(t, _bot_task_stand, take_d < 10.0f ? 2 : 1, c);
        t->area = &tg.areas[take];
        t->key = take;
        return;
    }
    // 3. Nothing to take: hold one of this side's, the bots spreading themselves over them.
    if (owned > 0) {
        int pick = abs % owned;
        for (long i = 0; i < n; i++) {
            const s_territory_data &a = tg.areas[i];
            if (a.m_object_index == NONE || a.controlling_team_designator != des || a.state == 1)
                continue;
            if (pick-- == 0) {
                real_point3d c;
                a.get_center(&c);
                obj_task(t, _bot_task_guard, 1, c);
                t->radius = 7.0f;
                t->key = 100 + (int)i;
                return;
            }
        }
    }
}

// VIP. A team scores by killing the other side's VIP (and, where the game type has them, by getting its own to
// the marked zones).
static void obj_choose_vip(int abs, long my_handle, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    const s_obj_player &me = g_obj_players[abs];
    s_vip_globals &vg = ge->vip();
    int des = (int)game_engine_team_index_to_team_designator((e_game_team)me.team);
    long my_vip = (des >= 0 && des < 8) ? vg.vip_player_index[des] : NONE;
    bool zones = (vip_variant && vip_variant->get_destination_zones_enabled());
    if (my_vip != NONE && my_vip == my_handle) {
        if (zones) {
            const c_destination_zone *zone = obj_selected_area(vg.zones);
            if (zone && !zone->has_team_visited((e_multiplayer_team_designator)des)) {
                real_point3d c;
                zone->get_center(&c);
                obj_task(t, _bot_task_stand, 1, c);
                t->area = zone;
                return;
            }
        }
        real_point3d middle = my_pos;
        if (obj_friends_middle(abs, &middle)) {
            obj_task(t, _bot_task_guard, 1, middle);
            t->radius = 6.0f;
            t->shy = true;
        }
        return;
    }
    // The other side's VIP, the nearest if there are several.
    int quarry = -1;
    float quarry_d = 1e30f;
    real_point3d quarry_pos = {};
    for (int d = 0; d < 8; d++) {
        long h = vg.vip_player_index[d];
        if (d == des || h == NONE)
            continue;
        int c = (int)(h & 0xFFFF);
        if (c < 0 || c >= 16 || !g_obj_players[c].present || !g_obj_players[c].alive || g_obj_players[c].side == me.side)
            continue;
        real_point3d report;
        if (!director_reported_player(abs, c, now_tick, &report))
            continue;
        float dist = vec_dist(my_pos, report);
        if (dist < quarry_d) {
            quarry_pos = report;
            quarry_d = dist;
            quarry = c;
        }
    }
    int own = (my_vip != NONE) ? (int)(my_vip & 0xFFFF) : -1;
    bool own_alive = (own >= 0 && own < 16 && g_obj_players[own].present && g_obj_players[own].alive);
    // (Dynamic human-aware VIP escort: screen outward toward the nearest threat rather than trailing passively.)
    bool escort = own_alive && team_area_claim(abs, _team_protect, g_obj_players[own].pos, nullptr,
        own, false, quarry < 0 || obj_stays_back(abs, 0.34f, 1, &g_obj_players[own].pos));
    if (own_alive && quarry < 0 && !escort) {
        real_point3d front = g_obj_players[own].pos;
        const auto *next = zones ? obj_selected_area(vg.zones) : nullptr;
        if (next && !next->has_team_visited((e_multiplayer_team_designator)des))
            next->get_center(&front);
        team_watch_sector(t, abs, g_obj_players[own].pos, front);
        return;
    }
    if (escort) {
        real_point3d screen = g_obj_players[own].pos;
        if (quarry >= 0)
            screen = bot_obj_lead_point(abs, g_obj_players[own].pos, quarry_pos, 6.5f);
        obj_task(t, _bot_task_escort, 1, screen);
        t->object_index = g_obj_players[own].unit;
        t->radius = 6.0f;
        if (quarry >= 0 && team_area_ready(abs)) {
            t->has_dest = true;
            t->dest = quarry_pos;
        }
        return;
    }
    if (quarry >= 0) {
        // (Close on them: through whoever is in the way.)
        obj_task(t, _bot_task_hunt, quarry_d < 25.0f ? 2 : 1, quarry_pos);
        t->object_index = g_obj_players[quarry].unit;
        t->player_abs = quarry;
    }
}

// Juggernaut. Everyone goes for the juggernaut; the juggernaut goes for everyone (and for its zones, if it has any).
static void obj_choose_juggernaut(int abs, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    s_juggernaut_globals &js = ge->juggernaut();
    if (js.juggernaut_player_index == NONE || js.juggernaut_delay_ticks > 0)
        return;
    int jug = (int)(js.juggernaut_player_index & 0xFFFF);
    if (jug == abs) {
        if (juggernaut_variant && juggernaut_variant->get_destination_zones_enabled()) {
            const c_area *zone = obj_selected_area(js.zones);
            if (zone) {
                real_point3d c;
                zone->get_center(&c);
                obj_task(t, _bot_task_stand, 1, c);
                t->area = zone;
            }
        }
        return;
    }
    real_point3d report;
    if (director_reported_player(abs, jug, now_tick, &report)) {
        obj_task(t, _bot_task_hunt, 1, report);
        t->object_index = g_obj_players[jug].unit;
        t->player_abs = jug;
    }
}

// Infection. Zombies hunt the nearest reachable survivor with pack spreading & flank lanes (never empty-centroid
// suicide runs). Survivors hold Safe Havens or form a cohesive high-ground stronghold together (no solo shy fleeing!).
// Price a detour through the directed room graph without running another waypoint
// search per candidate. Room centres overestimate short routes across a threshold.
// Unknown floors retain the direct estimate. A missing connection is soft evidence.
static int bot_surface_place(const real_point3d &pos)
{
    if (!places_ready())
        return -1;
    int rect = surf_find_support(pos, 0.0f, 0.30f, 0.75f);
    if (rect < 0)
        return -1;
    int node = g_surf.rects[rect].owner;
    return node >= 0 && node < g_nav.count && g_nav.nodes[node].kind != 7 ? place_of_node(node) : -1;
}

static float bot_approach_cost(int from, const real_point3d &goal, float direct)
{
    if (from < 0 || direct < 1.5f)
        return direct;
    int to = bot_surface_place(goal);
    if (to < 0 || from == to)
        return direct;
    float walk = g_places.walk[from][to];
    if (walk > 1e29f)
        return direct + 14.0f;
    float extra = walk - g_places.p[from].radius - g_places.p[to].radius - direct;
    return direct + (extra > 0.0f ? (extra > 24.0f ? 24.0f : extra) * 0.75f : 0.0f);
}

// Optimistic travel time with a quarter off for shortcuts and faster traits.
static float bot_trip_ticks(const real_point3d &pos, const real_point3d &goal)
{
    float distance = bot_approach_cost(bot_surface_place(pos), goal, vec_dist(pos, goal));
    float speed = g_phys.read && g_phys.run_speed > 2.25f ? g_phys.run_speed : 2.25f;
    return distance * 22.5f / speed;
}

static void obj_choose_infection(int abs, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    s_game_engine_globals *ge = game_engine_globals;
    s_infection_globals &inf = ((game_engine_infection_engine_globals *)ge)->infection;
    if ((inf.zombie_bitvector & (1 << abs)) != 0) {
        // Infected: hunt the nearest reachable living survivor (with mild pack spreading across zombies).
        int best_surv = -1;
        const int from = bot_surface_place(my_pos);
        const auto &hunter = g_brains[abs];
        real_point3d survivor_pos = {};
        float best_score = 1e30f;
        for (int p = 0; p < 16; p++) {
            const s_obj_player &o = g_obj_players[p];
            if (!o.present || !o.alive || (inf.zombie_bitvector & (1 << p)) != 0)
                continue;
            real_point3d report;
            if (!director_reported_player(abs, p, now_tick, &report))
                continue;
            float d = vec_dist(my_pos, report);
            int other_z = 0;
            for (int z = 0; z < 16; z++) {
                if (z != abs && (inf.zombie_bitvector & (1 << z)) != 0 && g_brains[z].alive &&
                    g_brains[z].task.kind == _bot_task_hunt && g_brains[z].task.player_abs == p)
                    other_z++;
            }
            float score = bot_approach_cost(from, report, d) + 6.5f * (float)other_z;
            if (now_tick < hunter.hunt_blocked_until && hunter.hunt_blocked_unit == o.unit &&
                vec_dist_sq(report, hunter.hunt_blocked_at) < 4.0f && d > 1.5f)
                score += 30.0f;
            if (score < best_score) {
                best_score = score;
                best_surv = p;
                survivor_pos = report;
            }
        }
        if (best_surv >= 0) {
            obj_task(t, _bot_task_hunt, 2, survivor_pos);
            t->object_index = g_obj_players[best_surv].unit;
            t->player_abs = best_surv;
        }
        return;
    }
    if (infection_variant && infection_variant->m_safe_havens != 0) {
        const c_area *haven = obj_selected_area(inf.safe_havens);
        if (haven) {
            real_point3d c;
            haven->get_center(&c);
            obj_task(t, _bot_task_stand, vec_dist(my_pos, c) < 12.0f ? 2 : 1, c);
            t->area = haven;
            return;
        }
    }
    // Cohesive survivor stronghold: hold high ground / chokepoints together with outward crossfire!
    real_point3d fort = my_pos;
    bool has_fort = bot_infection_stronghold(inf, now_tick, &fort);
    if (!has_fort)
        obj_friends_middle(abs, &fort);
    obj_task(t, _bot_task_guard, 1, fort);
    t->radius = 6.5f;
    t->shy = false; // hold crossfire together instead of panic-fleeing solo into corners!
}

static void bot_choose_task(int abs, long my_handle, const real_point3d &my_pos, long now_tick, s_bot_task *t)
{
    obj_task(t, _bot_task_none, 0, my_pos);
    s_game_engine_globals *ge = game_engine_globals;
    if (!ge || !game_engine_in_round() || abs < 0 || abs >= 16 || !g_obj_players[abs].present)
        return;
    switch (ge->game_engine_index) {
    case _game_engine_type_ctf: obj_choose_ctf(abs, my_handle, my_pos, now_tick, t); break;
    case _game_engine_type_assault: obj_choose_assault(abs, my_handle, my_pos, now_tick, t); break;
    case _game_engine_type_oddball: obj_choose_oddball(abs, my_handle, my_pos, now_tick, t); break;
    case _game_engine_type_king: obj_choose_king(abs, my_pos, now_tick, t); break;
    case _game_engine_type_territories: obj_choose_territories(abs, my_pos, t); break;
    case _game_engine_type_vip: obj_choose_vip(abs, my_handle, my_pos, now_tick, t); break;
    case _game_engine_type_juggernaut: obj_choose_juggernaut(abs, now_tick, t); break;
    case _game_engine_type_infection: obj_choose_infection(abs, my_pos, now_tick, t); break;
    default: break;
    }
}

// Find a nearby loose weapon on the ground worth picking up when out of ammo or seeking power weapons.
// ---- What a weapon is good for ----
// The campaign's enemies are told this in their character files: for every weapon a range to fight at and a range
// past which they do not fire (character_weapon_properties: the normal combat range, the maximum firing range).
// Those files are not in multiplayer maps, so the same figures are worked out here from the weapon's own tag, which
// is: the distance its aim assist is complete to is where it does all it can, the distance the reticle turns red
// at is as far as it is worth firing, a scope carries both out by its magnification, and a slow projectile cuts
// them back to what it can cover before the target has moved. Any weapon on any map gets its figures this way,
// and everything a bot decides about a weapon (when to fire, which of two to hold, what to pick up, when a
// grenade is the better answer) reads them from here.
enum e_bot_melee_class {
    _bot_melee_none = 0,
    _bot_melee_objective,   // Flag, Oddball, Bomb (multiplayer_weapon_type != 0)
    _bot_melee_sword,       // Energy Sword: single-target lunge melee weapon
    _bot_melee_hammer,      // Gravity Hammer: AoE shockwave / knockback melee weapon
};

enum e_bot_charge_kind {
    _bot_charge_none = 0,
    _bot_charge_auto_fire,  // Spartan Laser: hold continuously until full charge auto-fires
    _bot_charge_release,    // Plasma Pistol: hold to charge EMP bolt, release to fire; tap for bolt
};

struct s_bot_weapon_use {
    bool valid;
    bool melee_only;
    bool scoped;            // has a scope: full and reach are with it in use
    short zoom_levels;      // zoom_level_count (1 or 2+)
    float zoom_min;         // zoom_magnification_minimum
    float zoom_max;         // zoom_magnification_maximum
    bool automatic;         // sprays (trigger behavior 0): toward the edge of its range it is fired in bursts
    bool support;           // carried in both hands (a detached turret, a missile pod): changing weapon drops it
    bool headshot_capable;  // projectile damage has headshot flag (1 << 1)
    bool headshot_through_shields; // Sniper/Beam: single-projectile headshot lethal through full shields
    bool explosive;         // detonation damage has meaningful splash radius >= 1.2 wu
    float splash_radius;    // detonation splash radius (or Hammer shockwave radius)
    int charge_kind;        // e_bot_charge_kind
    float charge_time;      // trigger charging_time in seconds
    int melee_class;        // e_bot_melee_class
    float melee_lunge;      // effective strike/lunge range for melee-only weapons
    float full;             // within this distance it does all it can
    float reach;            // past this, shots are wasted
    float unscoped_reach;   // past this the scope is needed
    float ideal;            // where to stand to fight with it
    float power;            // how fast it kills at its best, about (kills a second): for choosing between weapons
    float shot_damage;      // what one pull of the trigger does when it all lands (0 unknown)
    float shots_a_second;
    float shot_speed;       // world units a second (0 unknown or instant)
};

static const float k_bot_player_vitality = 115.0f; // a Spartan's shields and body together, in damage points

static bool bot_weapon_use(long def_index, bool melee_only, s_bot_weapon_use *out)
{
    memset(out, 0, sizeof(*out));
    out->full = 3.4f;
    out->reach = 9.0f;
    out->unscoped_reach = 9.0f;
    out->ideal = 3.4f;
    out->power = 0.5f;
    out->zoom_min = 1.0f;
    out->zoom_max = 1.0f;
    if (def_index == NONE)
        return false;
    const weapon_definition *wd = (const weapon_definition *)tag_get(0, def_index);
    if (!wd)
        return false;
    out->valid = true;
    out->melee_only = melee_only;
    out->support = wd->m_flags.test(_weapon_support_bit) || wd->m_flags.test(_weapon_must_be_readied_bit);
    if (melee_only) {
        if (wd->multiplayer_weapon_type != 0) {
            out->melee_class = _bot_melee_objective;
            out->melee_lunge = 1.15f;
            out->full = 1.0f;
            out->reach = 1.25f;
            out->unscoped_reach = 1.25f;
            out->ideal = 0.45f;
            out->power = 1.0f;
            return true;
        }
        // Distinguish Gravity Hammer (AoE shockwave radius on melee damage) from Energy Sword (single-target
        // lunge blade with longer autoaim_range and zero AoE blast radius).
        float max_radius = 0.0f;
        bool sword_lunge_trigger = (wd->trigger_count > 0 && wd->triggers && wd->triggers[0].behavior == 7);
        auto scan_melee_de = [&](long de_idx) {
            if (de_idx == NONE)
                return;
            const s_damage_effect_definition *de = (const s_damage_effect_definition *)tag_get(0, de_idx);
            if (!de)
                return;
            float r = de->radius.upper;
            if (de->damage.area_of_effect_core_radius > r && de->damage.area_of_effect_core_radius < 20.0f)
                r = de->damage.area_of_effect_core_radius;
            if (de->forward_radius > r && de->forward_radius < 20.0f)
                r = de->forward_radius;
            if (de->outward_radius > r && de->outward_radius < 20.0f)
                r = de->outward_radius;
            if (r > max_radius && r < 20.0f)
                max_radius = r;
        };
        scan_melee_de(wd->melee_attack_damage);
        for (int mi = 0; mi < 6; mi++)
            scan_melee_de(wd->melee_damage_parameters[mi].damage_effect.index);
        if (wd->barrel_count > 0 && wd->barrels)
            scan_melee_de(wd->barrels[0].damage_effect_index);

        if (!sword_lunge_trigger && (max_radius >= 0.8f || (wd->primary_autoaim_distance > 0.1f && wd->primary_autoaim_distance < 2.0f && wd->magnetism_distance >= 4.0f))) {
            out->melee_class = _bot_melee_hammer;
            out->splash_radius = (max_radius >= 1.2f) ? max_radius : 1.95f;
            out->melee_lunge = clampf(out->splash_radius, 1.70f, 2.25f);
            out->ideal = clampf(out->melee_lunge * 0.85f, 1.40f, 1.90f);
        } else {
            out->melee_class = _bot_melee_sword;
            float aa = (wd->primary_autoaim_distance >= 1.4f && wd->primary_autoaim_distance <= 3.0f) ? wd->primary_autoaim_distance : 2.20f;
            out->melee_lunge = clampf(aa, 1.90f, 2.40f);
            out->ideal = 1.40f;
        }
        out->full = out->melee_lunge * 0.85f;
        out->reach = out->melee_lunge;
        out->unscoped_reach = out->melee_lunge;
        out->power = 1.6f; // one swing kills, once in reach
        return true;
    }
    float falloff = clampf(wd->primary_autoaim_falloff_distance, 1.5f, 60.0f);
    float range = clampf(wd->primary_autoaim_distance, falloff, 80.0f);
    out->zoom_levels = wd->zoom_level_count;
    out->scoped = (wd->zoom_level_count >= 1);
    out->unscoped_reach = range;
    if (out->scoped) {
        out->zoom_min = clampf(wd->zoom_magnification_minimum, 1.0f, 10.0f);
        out->zoom_max = clampf(wd->zoom_magnification_maximum, out->zoom_min, 10.0f);
        out->full = clampf(falloff * out->zoom_max, falloff, 45.0f);
        out->reach = clampf(range * out->zoom_max, range, 60.0f);
        out->ideal = (out->zoom_levels >= 2 || out->zoom_max >= 4.0f) ? 11.5f : 7.0f;
    } else {
        out->full = falloff;
        out->reach = range;
        out->ideal = clampf(falloff * 0.45f, 1.5f, 3.4f);
    }

    // Trigger behavior & charge classification (Spartan Laser vs Plasma Pistol vs automatic vs latch/burst).
    short trig_behavior = -1;
    short charge_barrel = -1;
    if (wd->trigger_count > 0 && wd->triggers) {
        const weapon_trigger_definition &tr = wd->triggers[0];
        trig_behavior = tr.behavior;
        if ((tr.behavior == 3 || tr.behavior == 6) && tr.charging_time > 0.25f) {
            out->charge_kind = _bot_charge_auto_fire;
            out->charge_time = tr.charging_time;
            charge_barrel = tr.secondary_barrel_index;
        } else if (tr.behavior == 2 && tr.secondary_action == 1 && tr.charging_time > 0.15f) {
            out->charge_kind = _bot_charge_release;
            out->charge_time = tr.charging_time;
            charge_barrel = tr.secondary_barrel_index;
        }
    }

    // Inspect the firing barrel (and for auto-fire charge weapons like Spartan Laser, prefer the charged barrel
    // if barrel 0 is the targeting beam or has lower damage).
    auto inspect_barrel = [&](int bi, float *b_dmg, float *b_single, float *b_rate, float *b_speed,
                              bool *b_hs, bool *b_expl, float *b_splash) {
        *b_dmg = 0.0f; *b_single = 0.0f; *b_rate = 0.0f; *b_speed = 0.0f;
        *b_hs = false; *b_expl = false; *b_splash = 0.0f;
        if (bi < 0 || bi >= wd->barrel_count || !wd->barrels)
            return;
        const weapon_barrel_definition &b = wd->barrels[bi];
        float rate = b.final_rate_of_fire;
        if (rate < 0.5f)
            rate = (b.fire_recovery_time > 0.15f && b.fire_recovery_time < 4.0f) ? 1.0f / b.fire_recovery_time : 2.5f;
        *b_rate = rate;
        float pellets = (b.projectiles_per_shot > 1) ? (float)b.projectiles_per_shot : 1.0f;
        const projectile_definition *pd = (b.projectile_index != NONE)
            ? (const projectile_definition *)tag_get(0, b.projectile_index) : 0;
        if (pd && pd->conical_projection.count > 0) {
            const short *cone = (const short *)pd->conical_projection.address;
            if (cone && cone[0] >= 1 && cone[0] <= 30 && cone[1] >= 1 && cone[1] <= 30)
                pellets = (float)(cone[0] * cone[1]);
        }
        float single = 0.0f;
        if (pd) {
            const long refs[3] = { pd->impact_damage.index, pd->detonation_damage.index, pd->attached_detonation_damage.index };
            for (int i = 0; i < 3; i++) {
                const s_damage_effect_definition *de = (refs[i] != NONE)
                    ? (const s_damage_effect_definition *)tag_get(0, refs[i]) : 0;
                if (!de)
                    continue;
                if ((de->damage.flags & (1UL << 1)) != 0)
                    *b_hs = true;
                if (i < 2 && de->damage.damage_upper_bound.lower > 0.0f && de->damage.damage_upper_bound.lower < 100000.0f)
                    single += de->damage.damage_upper_bound.lower;
                if (i == 1 && de->radius.upper >= 0.80f && de->radius.upper < 25.0f &&
                    de->damage.damage_upper_bound.lower >= 35.0f)
                {
                    *b_expl = true;
                    *b_splash = de->radius.upper;
                }
            }
            if (single <= 0.0f && pd->attached_detonation_damage.index != NONE) {
                const s_damage_effect_definition *de = (const s_damage_effect_definition *)tag_get(0, pd->attached_detonation_damage.index);
                if (de && de->damage.damage_upper_bound.lower > 0.0f && de->damage.damage_upper_bound.lower < 100000.0f)
                    single = de->damage.damage_upper_bound.lower;
            }
            float speed = pd->initial_velocity;
            if (speed > 0.5f && speed < 100000.0f)
                *b_speed = speed;
        }
        if (b.damage_effect_index != NONE) {
            const s_damage_effect_definition *de = (const s_damage_effect_definition *)tag_get(0, b.damage_effect_index);
            if (de) {
                if ((de->damage.flags & (1UL << 1)) != 0)
                    *b_hs = true;
                if (single <= 0.0f && de->damage.damage_upper_bound.lower > 0.0f && de->damage.damage_upper_bound.lower < 100000.0f)
                    single = de->damage.damage_upper_bound.lower;
                if (de->radius.upper >= 1.2f && de->radius.upper < 25.0f && de->damage.damage_upper_bound.lower >= 35.0f) {
                    *b_expl = true;
                    if (de->radius.upper > *b_splash)
                        *b_splash = de->radius.upper;
                }
            }
        }
        *b_single = single;
        *b_dmg = single * pellets;
    };

    int main_barrel = 0;
    float b_dmg = 0.0f, b_single = 0.0f, b_rate = 0.0f, b_speed = 0.0f, b_splash = 0.0f;
    bool b_hs = false, b_expl = false;
    if (wd->barrel_count > 0) {
        inspect_barrel(0, &b_dmg, &b_single, &b_rate, &b_speed, &b_hs, &b_expl, &b_splash);
        if (out->charge_kind == _bot_charge_auto_fire && charge_barrel >= 0 && charge_barrel < wd->barrel_count && charge_barrel != 0) {
            float c_dmg = 0.0f, c_single = 0.0f, c_rate = 0.0f, c_speed = 0.0f, c_splash = 0.0f;
            bool c_hs = false, c_expl = false;
            inspect_barrel(charge_barrel, &c_dmg, &c_single, &c_rate, &c_speed, &c_hs, &c_expl, &c_splash);
            if (c_dmg > b_dmg) {
                main_barrel = charge_barrel;
                b_dmg = c_dmg; b_single = c_single; b_rate = c_rate; b_speed = c_speed;
                b_hs = c_hs; b_expl = c_expl; b_splash = c_splash;
            }
        }
        out->shots_a_second = b_rate;
        // True automatic weapons use trigger behavior 0 (hold-to-spray); burst/semi-auto latch weapons (e.g. BR,
        // Carbine, Sniper, Magnum) use behavior 1 even if a 3-round burst has high intra-burst RPS.
        out->automatic = (trig_behavior >= 0) ? (trig_behavior == 0) : (out->shots_a_second >= 5.0f);
        out->shot_damage = b_dmg;
        out->shot_speed = b_speed;
        out->headshot_capable = b_hs;
        out->explosive = b_expl;
        out->splash_radius = b_splash;
        // Single-projectile precision power rifles (Sniper / Beam Rifle) kill through full shields on headshot.
        out->headshot_through_shields = (out->headshot_capable && !out->explosive &&
            out->charge_kind != _bot_charge_auto_fire && b_single >= 60.0f);
    }

    // Keep explosive users outside their own blast radius, and Spartan Laser users at mid-long sightlines.
    if (out->explosive) {
        out->ideal = clampf(out->splash_radius * 2.2f, 5.0f, 9.0f);
    } else if (out->charge_kind == _bot_charge_auto_fire) {
        out->ideal = 14.0f;
        if (out->reach < 30.0f)
            out->reach = 45.0f;
        if (out->full < 20.0f)
            out->full = 30.0f;
    }

    // A slow shot (a rocket, a brute shot grenade, a needle) is only good as far as it gets before the target is
    // somewhere else: the ranges come in to what the game itself reckons the shot covers in that time.
    if (wd->barrel_count > main_barrel && wd->barrels[main_barrel].projectile_index != NONE &&
        out->charge_kind != _bot_charge_auto_fire)
    {
        long projectile = wd->barrels[main_barrel].projectile_index;
        const float limits[2] = { 0.40f, 0.85f };
        float *ranges[2] = { &out->full, &out->reach };
        for (int i = 0; i < 2; i++) {
            float t = projectile_estimate_time_to_target(projectile, *ranges[i]);
            if (!(t > limits[i]) || t > 60.0f)
                continue;
            float lo = 1.0f, hi = *ranges[i];
            for (int step = 0; step < 8; step++) {
                float mid = (lo + hi) * 0.5f;
                float tm = projectile_estimate_time_to_target(projectile, mid);
                if (tm > limits[i])
                    hi = mid;
                else
                    lo = mid;
            }
            *ranges[i] = lo;
        }
        if (out->full < 2.0f)
            out->full = 2.0f;
        if (out->reach < out->full + 1.0f)
            out->reach = out->full + 1.0f;
        if (out->unscoped_reach > out->reach)
            out->unscoped_reach = out->reach;
    }
    // How fast it kills when everything lands: the trigger pulls a kill takes, at the rate it fires.
    if (out->charge_kind == _bot_charge_auto_fire) {
        out->power = 1.55f; // Spartan Laser: one-shot kill on players and vehicles
    } else if (out->headshot_through_shields) {
        out->power = 1.50f; // Sniper / Beam Rifle: instant headshot through full shields
    } else if (out->shot_damage > 0.5f) {
        float rate = out->shots_a_second >= 0.5f ? out->shots_a_second : 2.5f;
        float pulls = ceilf(k_bot_player_vitality / out->shot_damage);
        float seconds = (pulls - 1.0f) / rate + 0.35f;
        out->power = clampf(1.0f / seconds, 0.2f, 1.6f);
    }
    return true;
}

// How much good a weapon does at a distance, 0..1: all of it inside its full range, little at the edge of its
// reach, next to nothing past that. A long scope is a handicap in someone's face.
static float bot_weapon_effect(const s_bot_weapon_use &use, float dist)
{
    if (use.melee_only)
        return dist < use.reach ? 1.0f : (dist < 4.0f ? 0.35f : 0.02f);
    float effect;
    if (dist <= use.full)
        effect = 1.0f;
    else if (dist <= use.reach)
        effect = 1.0f - 0.7f * (dist - use.full) / (use.reach - use.full > 0.1f ? use.reach - use.full : 0.1f);
    else
        effect = 0.04f;
    if (use.scoped && use.reach > 45.0f && dist < 4.0f)
        effect *= 0.5f;
    return effect;
}

// What a weapon is worth having, whatever the distance: how fast it kills, more so the further it reaches.
// (And by the taste of the bot doing the weighing, set while it thinks: one that likes its distance rates what
// reaches far up to 15% higher and what does not that much lower, a brawler the other way about. Enough to choose
// between two weapons much alike, not enough to take a pistol over a rocket launcher.)
static float g_bot_weapon_taste = 0.0f; // -1 close .. 1 far (mp_bots_character.inl: reach)
static float bot_weapon_value(const s_bot_weapon_use &use)
{
    float far_reach = use.reach < 40.0f ? use.reach : 40.0f;
    float value = use.power * (0.35f + 0.65f * far_reach / 40.0f);
    return value * (1.0f + 0.15f * g_bot_weapon_taste * (far_reach / 20.0f - 1.0f));
}

static bool bot_weapon_has_shots(const weapon_datum *w)
{
    return (w->magazines[0].rounds_loaded > 0 || w->magazines[0].rounds_inventory > 0 || w->age < 0.85f);
}

// A weapon lying about that is worth going over to: better than the worse of the two carried (or anything at
// all, with a hand free or nothing left to fire), near enough for what it is. High-value power weapons
// (Sniper, Rocket, Laser, Sword, Hammer, Shotgun, Brute Shot) are sought across floors & rooms!
static bool find_weapon_worth_taking(int self_abs, int side, const real_point3d &my_pos, float max_dist,
                                     float worth_more_than, long carried_def_a, long carried_def_b,
                                     const real_point3d *ignore_pos, real_point3d *out_pos, float *out_value)
{
    s_data_array *objs = tls_object_header_data();
    if (!objs || !objs->data)
        return false;
    float best_score = 0.0f;
    bool found = false;
    long limit = objs->count;
    if (limit > 2048) limit = 2048;
    for (long i = 0; i < limit; i++) {
        const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
        if (!hdr || hdr->identifier == 0 || !hdr->datum || hdr->type != _object_type_weapon)
            continue;
        const weapon_datum *w = (const weapon_datum *)hdr->datum;
        if (w->item.object.parent_object_index != NONE || !bot_weapon_has_shots(w))
            continue;
        long def = w->item.object.definition_index;
        if (def == carried_def_a || def == carried_def_b)
            continue; // (walking over one of those tops up the ammunition by itself)
        const real_point3d &p = w->item.object.relative_position;
        float d2d = vec_dist_2d(my_pos, p);
        float dz = fabsf(p.z - my_pos.z);
        float eff_d = d2d + dz * 1.35f;
        if (eff_d > max_dist || dz > 8.5f)
            continue;
        if (ignore_pos && vec_dist_sq(*ignore_pos, p) < 1.0f)
            continue;
        s_bot_weapon_use use;
        long weapon_index = ((long)(unsigned short)hdr->identifier << 16) | (i & 0xFFFF);
        if (!bot_weapon_use(def, weapon_is_melee_only(weapon_index), &use))
            continue;
        if (use.support)
            continue; // (two-handed and dropped on a change of weapon: not something the bots can make use of yet)
        float value = bot_weapon_value(use);
        bool power_wep = (use.headshot_through_shields || use.explosive || use.charge_kind == _bot_charge_auto_fire ||
            (use.melee_only && (use.melee_class == _bot_melee_sword || use.melee_class == _bot_melee_hammer)) ||
            value >= 0.68f);
        if (power_wep && value < 0.90f)
            value = 0.90f; // ensure Sword/Hammer/Shotgun beat starter rifles across rooms
        if (value <= worth_more_than)
            continue;
        // Ordinary weapons stay on the local floor; power weapons are worth climbing stairs/lifts for!
        if (!power_wep && dz > 1.8f)
            continue;
        float reach_cap = power_wep ? 34.0f : (4.0f + 12.0f * clampf((value - 0.35f) / 0.5f, 0.0f, 1.0f));
        if (eff_d > reach_cap)
            continue;
        if (dz > 1.5f && g_nav.count > 0) {
            int nn = nav_find_nearest(p);
            if (nn < 0 || vec_dist(p, g_nav.nodes[nn].pos) > 4.5f)
                continue;
        }
        // Avoid sending two teammates across the map for the exact same dropped weapon.
        bool mate_claimed = false;
        for (int b = 0; b < 16; b++) {
            if (b == self_abs || !g_brains[b].alive || g_brains[b].side != side)
                continue;
            if (g_brains[b].pickup_wanted && !g_brains[b].pickup_is_equip &&
                vec_dist_sq(g_brains[b].pickup_spot, p) < 4.0f)
            {
                mate_claimed = true;
                break;
            }
        }
        if (mate_claimed)
            continue;
        float score = value / (eff_d + 2.0f);
        if (score > best_score) {
            best_score = score;
            *out_pos = p;
            if (out_value)
                *out_value = value;
            found = true;
        }
    }
    return found;
}

static bool find_nearby_weapon_pickup(const real_point3d &my_pos, float max_dist, real_point3d *out_pos)
{
    s_data_array *objs = tls_object_header_data();
    if (!objs || !objs->data)
        return false;
    float best_d2 = max_dist * max_dist;
    bool found = false;
    long limit = objs->count;
    if (limit > 2048) limit = 2048;
    for (long i = 0; i < limit; i++) {
        const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
        if (!hdr || hdr->identifier == 0 || !hdr->datum || hdr->type != _object_type_weapon)
            continue;
        const weapon_datum *w = (const weapon_datum *)hdr->datum;
        if (w->item.object.parent_object_index != NONE)
            continue;
        // Skip completely empty weapons.
        bool has_ammo = (w->magazines[0].rounds_loaded > 0 || w->magazines[0].rounds_inventory > 0 || w->age < 0.85f);
        if (!has_ammo)
            continue;
        float d2 = vec_dist_sq(my_pos, w->item.object.relative_position);
        float dz = fabsf(w->item.object.relative_position.z - my_pos.z);
        if (d2 < best_d2 && dz < 1.2f) {
            best_d2 = d2;
            *out_pos = w->item.object.relative_position;
            found = true;
        }
    }
    return found;
}

// ---- Simulation mode and its log ----
//
// HALO3_BOT_SIM=1 (set by port/tools/botsim, never by a player's launch) makes the bot AI drive every player in
// the match, the host's own included, so a match can run with nobody at the controls, and writes what the bots do
// to the error stream as "botsim ..." lines for port/tools/botsim/analyze.py to turn into numbers.

static bool bot_sim_enabled(void)
{
    static int checked = -1;
    if (checked == -1) {
        const char *v = getenv("HALO3_BOT_SIM");
        checked = (v && v[0] && v[0] != '0') ? 1 : 0;
    }
    return checked != 0;
}

// HALO3_BOT_SIM_SEED=<n>, simulations only: the same match again. The game's dice and the bots' both start from n, the
// bots play on the map that ships with the game and nothing learned is kept. Two runs of one build then go the same
// way tick by tick ("botsim SUM" lines, repeat.py), so builds that ought to play alike can be told apart. 0 is off.
static unsigned long bot_sim_seed(void)
{
    static unsigned long seed;
    static bool asked;
    if (!asked) {
        asked = true;
        const char *v = bot_sim_enabled() ? getenv("HALO3_BOT_SIM_SEED") : 0;
        for (; v && *v >= '0' && *v <= '9'; v++)
            seed = seed * 10 + (unsigned long)(*v - '0');
    }
    return seed;
}

static unsigned int sum_add(unsigned int sum, const void *data, unsigned int size)
{
    const unsigned char *bytes = (const unsigned char *)data;
    for (unsigned int i = 0; i < size; i++)
        sum = (sum ^ bytes[i]) * 16777619u;
    return sum;
}

static unsigned int g_sim_input_sum = 2166136261u; // everything the bots pressed since the last "botsim SUM" line

// The playtest log. The lines a simulation writes (what each bot is doing once a second, the things it decides, the
// score), written to a file during a person's own matches with the bots, so what the bots did in a playtest can be
// looked at afterwards (port/tools/botsim's scripts read it as they read a simulation's log). Only on a machine where
// the data folder holds a file named bot_logs.on; a file a session, in bot_logs/ there.
static FILE *g_play_log;
static int g_play_log_state = -1; // -1 not yet asked, 0 off, 1 on
static long g_play_log_bytes;
static int g_record_number;

static bool bot_play_log_on(void)
{
    if (g_play_log_state == -1) {
        g_play_log_state = 0;
        char path[PORT_STORAGE_PATH];
        if (!bot_sim_enabled() && port_storage_data_file("bot_logs.on", path)) {
            FILE *f = fopen(path, "rb");
            if (f) {
                fclose(f);
                g_play_log_state = 1;
            }
        }
    }
    return g_play_log_state == 1;
}

static void bot_play_log_write(const char *line)
{
    if (!bot_play_log_on())
        return;
    if (!g_play_log) {
        // (The next number not yet used: play_0001.log, play_0002.log, ...)
        char name[96];
        char path[PORT_STORAGE_PATH];
        name[0] = 0;
        int n = 1;
        for (; n < 10000; n++) {
            csnzprintf(name, sizeof(name), "bot_logs/play_%04d.log", n);
            if (!port_storage_data_file(name, path)) {
                g_play_log_state = 0;
                return;
            }
            FILE *f = fopen(path, "rb");
            if (!f) {
                char frames_name[96];
                csnzprintf(frames_name,sizeof(frames_name),"bot_logs/play_%04d.frames",n);
                if (!port_storage_data_file(frames_name,path) || !(f=fopen(path,"rb")))
                    break;
            }
            fclose(f);
        }
        if (n>=10000) { g_play_log_state=0; return; }
        g_record_number = n;
        if (!port_storage_data_file(name, path) || (g_play_log = fopen(path, "ab")) == 0) {
            g_play_log_state = 0;
            return;
        }
    }
    size_t n = strlen(line);
    g_play_log_bytes += (long)n;
    if (g_play_log_bytes > 200L * 1024L * 1024L)
        return; // (a session left running for days: enough is enough)
    fwrite(line, 1, n, g_play_log);
}

static void bot_play_log_flush(void)
{
    if (g_play_log)
        fflush(g_play_log);
}

// Whether the simulation's lines are wanted (a simulation, or the playtest log), and where they go.
static bool bot_tele_on(void)
{
    return bot_sim_enabled() || bot_play_log_on();
}

static void bot_tele_out(const char *line)
{
    if (bot_sim_enabled())
        port_write_error(line);
    else
        bot_play_log_write(line);
}

// A foot ray reaches below a rising or descending biped. The active
// movement program is authoritative while the engine is still flying it.
// Use the ray alone for units without a motor, including during spawn.
static bool bot_motor_airborne(const unit_datum *unit)
{
    const auto &ref = unit->unit.motor_state;
    if (ref.offset <= 0 || ref.size < (short)sizeof(c_motor_program_state))
        return false;
    const auto *state = (const c_motor_program_state *)((const unsigned char *)unit + ref.offset);
    return state->m_program_type == _motor_program_biped_airborne;
}

#include "mp_bots_sim_journey.inl"

// Experiments. HALO3_BOT_SIM_AB=<sum of the numbers below> turns those behaviours off for the odd-numbered
// players of a simulation run, so the two halves of one match can be compared (analyze.py prints both halves'
// kills and deaths). Never set outside simulation runs.
enum {
    _bot_ab_retreat = 1,      // falling back to cover when losing a fight
    _bot_ab_dodge = 2,        // getting away from grenades
    _bot_ab_evade_jump = 4,   // jumping when under fire
    _bot_ab_high_ground = 8,  // stepping up to higher ground, overlooking fights, preferring raised routes
    _bot_ab_pursuit = 16,     // staying on an enemy who slips out of view
    _bot_ab_radar = 32,       // turning to and going after dots on the motion tracker
    _bot_ab_routes = 64,      // routes bent by danger, teammates' plans and mood (off: always the shortest way)
    _bot_ab_weapon_sense = 128, // firing only where the weapon is good, holding the better of two, going for better ones
    _bot_ab_grenade_sense = 256, // grenades only where a grenade is the better answer
    _bot_ab_melee_sense = 512, // melee by a player's rules: the game's own lunge reach, a person's timing and misjudging
    _bot_ab_aim_assist = 1024, // the game's aim assist, as every player has it (off: shots fly dead straight)
    _bot_ab_objective = 2048, // playing the game type: flags, bombs, balls, hills, territories, VIPs (off: fights only)
    _bot_ab_vehicles = 4096,  // getting into vehicles and driving, gunning and riding in them
    _bot_ab_threat = 8192,    // sizing enemies up: who matters most, what to hide from, what to board (off: the nearest)
    _bot_ab_adapt = 16384,    // keeping clear of where its own last lives ended
    _bot_ab_plan = 32768,     // plans between fights, kept to (hunt, back up a teammate, push, relocate); off: as before
    _bot_ab_hand = 65536,     // a person's hand: wander by how hard the shot is, a hit rate held to people's (off: as before)
    _bot_ab_spread = 131072,  // who to shoot: nearness counts, no third on a man two of the side are on (off: as before)
    _bot_ab_break = 262144,   // out of a fight it is well behind in while there is shield left, if cover is near (off: as before)
    _bot_ab_character = 524288, // each bot its own leanings, form and mood (mp_bots_character.inl; off: all alike, as before)
    _bot_ab_blade = 1048576,  // the sword by the game's own lunge rule: swing when the game gives the lunge (off: from 2.4 wu, as before)
    _bot_ab_reflex = 4194304, // reaction times that differ by bot and each time, a ping, prompts answered late (mp_bots_reflex.inl)
    _bot_ab_places = 2097152, // the map as places and a picture of where the enemy is (mp_bots_places.inl, mp_bots_picture.inl; off: as before)
    _bot_ab_patterns = 8388608, // match history, tactical openings and concealed approaches
    _bot_ab_team = 16777216,  // full simulation control match, since teammates share one set of jobs
    _bot_ab_stand = 33554432, // a spot with cover a step away to fight from, chosen as the fight starts (mp_bots_stand.inl)
    _bot_ab_choice = 134217728, // one errand at a time, chosen once and seen through (mp_bots_choice.inl; off: as before)
    _bot_ab_stalls = 268435456, // getting stuck less: turning round, ledges, shield doors (off: as before)
    _bot_ab_slayer = 536870912, // learned patrol and likely onward movement on supported Slayer layouts
    _bot_ab_hurt = 67108864,  // remembering where a hit from nobody in view came from (mp_bots_hurt.inl; off: as before)
};

static int bot_sim_ab_mask(void)
{
    static int mask = -1;
    if (mask == -1) {
        mask = 0;
        const char *v = bot_sim_enabled() ? getenv("HALO3_BOT_SIM_AB") : 0;
        for (; v && *v >= '0' && *v <= '9'; v++)
            mask = mask * 10 + (*v - '0');
    }
    return mask;
}

static bool bot_ab_off(long player_abs, int feature)
{
    // (HALO3_BOT_SIM_AB_SWAP=1: off for the even-numbered ones instead. A map is not the same from both ends, so a fair
    // comparison plays each match both ways round.)
    static int swapped = -1;
    if (swapped < 0)
        swapped = bot_sim_enabled() && getenv("HALO3_BOT_SIM_AB_SWAP") != 0;
    return (player_abs & 1) != swapped && (bot_sim_ab_mask() & feature) != 0;
}

#include "mp_bots_recorder.inl"

// One thing a bot did: "botsim E t=<tick> p=<player> ev=<what> a=<n> b=<n>".
static void bot_research_event(const char *what, long a, long b);
static void tele_event(long tick, long player_abs, const char *what, long a, long b)
{
    extern void rec_incident(long, long, const char *, long, long);
    rec_incident(tick, player_abs, what, a, b);
    if (port_diag_enabled() && what[0] == 'c') {
        const int outcome = !strcmp(what, "crossstart") ? 1 : !strcmp(what, "crossland") ? 2 :
                            !strcmp(what, "crossfail") ? 3 : 0;
        if (outcome) {
            if (outcome == 1) PD_ADD(PM_CROSSINGS, 1);
            if (outcome == 2) PD_ADD(PM_CROSS_LANDED, 1);
            if (outcome == 3) PD_ADD(PM_CROSS_FAILED, 1);
            PD_EVENT(PD_TRAVERSAL, outcome, player_abs, a, b);
        }
    }
    bot_research_event(what, a, b);
    if (!bot_tele_on())
        return;
    char line[160];
    csnzprintf(line, sizeof(line), "botsim E t=%ld p=%ld ev=%s a=%ld b=%ld\n", tick, player_abs, what, a, b);
    if (bot_play_log_on())
        record_event(tick, player_abs, what, a, b);
    bot_tele_out(line);
}

// ---- Grenades and other things about to explode ----

#define BOT_MAX_HAZARDS 12
struct s_bot_hazard {
    real_point3d pos;      // where it will be in about a third of a second
    real_vector3d vel;
    float radius;          // how far to get from it
    long object_index;
};
static s_bot_hazard g_hazards_live[BOT_MAX_HAZARDS];
static int g_hazard_count_live;
static const s_bot_hazard (*g_hazards_seen)[BOT_MAX_HAZARDS] = &g_hazards_live;
#define g_hazards (*g_hazards_seen)
static const int *g_hazard_count_seen = &g_hazard_count_live;
#define g_hazard_count (*g_hazard_count_seen)
static long g_hazard_tick = -1;

// Simulation log: what else is alive on the map besides the players (a map's own creatures and empty vehicles),
// once a minute. For finding out what a map has that the bots or the game's aiming might take for an enemy.
static long g_strangers_slot = -1;
static void sim_log_strangers(long now_tick)
{
    if (now_tick / 1800 == g_strangers_slot)
        return;
    g_strangers_slot = now_tick / 1800;
    s_data_array *objs = tls_object_header_data();
    if (!objs || !objs->data)
        return;
    long limit = objs->count;
    if (limit > 2048) limit = 2048;
    int lines = 0;
    for (long i = 0; i < limit && lines < 48; i++) {
        const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
        if (!hdr || hdr->identifier == 0 || !hdr->datum)
            continue;
        if (hdr->type != _object_type_biped && hdr->type != _object_type_vehicle &&
            hdr->type != _object_type_creature)
            continue;
        const object_datum *obj = (const object_datum *)hdr->datum;
        long team = -9, owner = -9;
        if (hdr->type != _object_type_creature) {
            const unit_datum *u = (const unit_datum *)hdr->datum;
            team = (long)u->unit.team_index;
            owner = u->unit.player_index;
            if (owner != NONE)
                continue;
        }
        char line[200];
        csnzprintf(line, sizeof(line), "botsim O t=%ld type=%d def=%ld team=%ld x=%ld y=%ld z=%ld r=%ld parent=%ld\n",
            now_tick, (int)hdr->type, obj->definition_index & 0xFFFF, team, (long)(obj->relative_position.x * 100.0f),
            (long)(obj->relative_position.y * 100.0f), (long)(obj->relative_position.z * 100.0f), (long)(obj->bounding_sphere_radius * 100.0f),
            obj->parent_object_index == NONE ? -1L : (obj->parent_object_index & 0xFFFF));
        port_write_error(line);
        lines++;
    }
}

// Finds the live explosives on the map, once per tick for all bots: projectiles that are slow enough to get away
// from (a thrown or resting grenade, not a rocket in flight) and whose tag gives them a danger radius, which is
// what the game's own AI flees from.
static void update_hazards(long now_tick)
{
    if (now_tick == g_hazard_tick)
        return;
    g_hazard_tick = now_tick;
    g_hazard_count_live = 0;
    s_data_array *objs = tls_object_header_data();
    if (!objs || !objs->data)
        return;
    long limit = objs->count;
    if (limit > 2048) limit = 2048;
    for (long i = 0; i < limit && g_hazard_count_live < BOT_MAX_HAZARDS; i++) {
        const object_header_datum *hdr = (const object_header_datum *)((const unsigned char *)objs->data + i * objs->size);
        if (!hdr || hdr->identifier == 0 || !hdr->datum || hdr->type != _object_type_projectile)
            continue;
        const object_datum *obj = (const object_datum *)hdr->datum;
        const real_vector3d &v = obj->translational_velocity;
        if (v.i * v.i + v.j * v.j + v.k * v.k > 16.0f * 16.0f)
            continue;
        if (obj->definition_index == NONE)
            continue;
        const projectile_definition *def = (const projectile_definition *)tag_get(0, obj->definition_index);
        if (!def || def->danger_radius < 0.9f || def->danger_radius > 12.0f)
            continue;
        real_point3d pos = obj->relative_position;
        if (obj->parent_object_index != NONE) {
            // (Still in the hand of whoever is about to throw it: no danger to anybody yet, least of all to him.)
            if (((const projectile_datum *)obj)->projectile.ignore_object_index == obj->parent_object_index)
                continue;
            // Stuck to someone or something: it is wherever that is.
            const object_datum *parent =
                (const object_datum *)object_try_and_get_unsafe_and_verify_type(obj->parent_object_index, _object_mask_all);
            if (!parent)
                continue;
            pos = parent->relative_position;
        } else {
            pos.x += v.i * 0.33f;
            pos.y += v.j * 0.33f;
        }
        s_bot_hazard &h = g_hazards_live[g_hazard_count_live++];
        h.vel = v;
        if (obj->parent_object_index != NONE)
            h.vel.i = h.vel.j = h.vel.k = 0.0f;
        h.pos = pos;
        h.radius = clampf(def->danger_radius, 1.6f, 3.2f);
        h.object_index = ((long)(unsigned short)hdr->identifier << 16) | (i & 0xFFFF);
    }
}

// The explosive this bot most needs to get away from, if fairly perceived via FOV+LOS or short-range bounce/hiss audio.
// Never telepathically dodges silent grenades thrown behind the bot's back or through solid walls!
// `behind`: how many ticks ago this was. One that will have gone by since then is no danger to it.
static const s_bot_hazard *find_threatening_hazard(const real_point3d &my_pos, const real_point3d &my_eye, float my_yaw,
    long behind)
{
    const s_bot_hazard *worst = 0;
    float worst_margin = 0.0f;
    for (int i = 0; i < g_hazard_count; i++) {
        const s_bot_hazard &h = g_hazards[i];
        if (fabsf(h.pos.z - my_pos.z) > 1.6f)
            continue;
        float d2d = vec_dist_2d(my_pos, h.pos);
        const float later = (float)behind / 30.0f;
        const real_point3d by_now = { h.pos.x + h.vel.i * later, h.pos.y + h.vel.j * later, h.pos.z };
        const float d_then = vec_dist_2d(my_pos, by_now);
        float margin = h.radius - (d_then > d2d ? d_then : d2d);
        if (margin <= worst_margin)
            continue;
        real_vector3d to_h = { h.pos.x - my_eye.x, h.pos.y - my_eye.y, (h.pos.z + 0.12f) - my_eye.z };
        bool clear_los = (d2d < 0.6f) || !bot_ray_static(my_eye, to_h, 0);
        float hyaw = atan2f(h.pos.y - my_pos.y, h.pos.x - my_pos.x);
        bool in_fov = (fabsf(angle_diff(my_yaw, hyaw)) <= 1.32f); // ~±75 deg forward cone
        // Fair perception: saw it in FOV+LOS, OR heard loud bounce/hiss right nearby in open room (<= 4.5 wu) or doorway lip (<= 2.2 wu).
        bool perceived = (clear_los && (in_fov || d2d <= 4.5f)) || (d2d <= 2.2f);
        if (!perceived)
            continue;
        worst_margin = margin;
        worst = &h;
    }
    return worst;
}

// ---- Cover ----

// A nearby waypoint the threat cannot see, to fall back to when hurt: close, not on the far side of the threat,
// and a few steps along the waypoint graph from where the bot is (so it is somewhere it can actually get to).
static bool find_cover_position(const real_point3d &my_pos, const real_point3d &threat_pos, int from_node,
    int exclude_node, real_point3d *out_pos, int *out_node, const short *tried = 0, const real_point3d *keep_near = 0,
    const float *place_threat = 0)
{
    // Waypoints within five steps of from_node.
    signed char steps[BOT_MAX_WAYPOINTS];
    memset(steps, -1, sizeof(steps));
    if (from_node >= 0 && from_node < g_nav.count) {
        short queue[BOT_MAX_WAYPOINTS];
        int head = 0, tail = 0;
        steps[from_node] = 0;
        queue[tail++] = (short)from_node;
        while (head < tail) {
            int cur = queue[head++];
            if (steps[cur] >= (int)(12.5f / g_nav.step + 0.5f)) // about 12 world units of route
                continue;
            const s_bot_waypoint &wp = g_nav.nodes[cur];
            for (int k = 0; k < wp.neighbor_count; k++) {
                int nb = wp.neighbors[k];
                if (nb >= 0 && nb < g_nav.count && steps[nb] < 0) {
                    steps[nb] = (signed char)(steps[cur] + 1);
                    queue[tail++] = (short)nb;
                }
            }
        }
    }

    real_point3d threat_eye = { threat_pos.x, threat_pos.y, threat_pos.z + 0.55f };
    float tx = threat_pos.x - my_pos.x, ty = threat_pos.y - my_pos.y;
    float tlen = sqrtf(tx * tx + ty * ty);
    if (tlen > 0.01f) {
        tx /= tlen;
        ty /= tlen;
    }
    // Where the threat will be looking from in a moment: a few steps nearer, or a couple of steps to either side.
    // Cover that is only cover from where they stand now stops being cover as soon as they move.
    float adv = (tlen > 6.0f) ? 3.0f : tlen * 0.5f;
    const real_point3d peek[3] = {
        { threat_eye.x - tx * adv, threat_eye.y - ty * adv, threat_eye.z },
        { threat_eye.x - ty * 2.5f, threat_eye.y + tx * 2.5f, threat_eye.z },
        { threat_eye.x + ty * 2.5f, threat_eye.y - tx * 2.5f, threat_eye.z },
    };
    bool peek_ok[3];
    for (int k = 0; k < 3; k++) {
        // (Only places the threat can actually step to: not through the wall beside them.)
        real_vector3d to_peek = { peek[k].x - threat_eye.x, peek[k].y - threat_eye.y, 0.0f };
        peek_ok[k] = !bot_ray_static(threat_eye, to_peek, 0);
    }
    float best = 1e30f;
    bool found = false;
    for (int i = 0; i < g_nav.count; i++) {
        if (i == exclude_node)
            continue;
        if (tried && (tried[0] == i + 1 || tried[1] == i + 1 || tried[2] == i + 1 || tried[3] == i + 1))
            continue;
        if (from_node >= 0 && steps[i] < 0)
            continue;
        const real_point3d &np = g_nav.nodes[i].pos;
        float d = vec_dist_2d(my_pos, np);
        if (d > 9.0f || d < 0.8f || fabsf(np.z - my_pos.z) > 2.4f)
            continue;
        float d_threat = vec_dist_2d(threat_pos, np);
        if (d_threat < 2.5f)
            continue;
        // Running at the threat to reach cover is rarely survivable.
        float toward = (np.x - my_pos.x) * tx + (np.y - my_pos.y) * ty;
        float score = d + (toward > 0.0f ? toward * 1.6f : 0.0f) - (d_threat > 12.0f ? 12.0f : d_threat) * 0.15f;
        if (keep_near) {
            // With the objective first: cover that gives up ground on the way to it costs, cover on the way is free.
            float lost = vec_dist_2d(np, *keep_near) - vec_dist_2d(my_pos, *keep_near);
            if (lost > 0.0f)
                score += lost * 0.9f;
        }
        // Out of this one's sight and into someone else's is no cover: what the bot reckons can see into the place
        // the spot is in counts against it (mp_bots_picture.inl).
        if (place_threat && g_places.ready && i < g_places.nav_count && g_places.of_node[i] < g_places.count) {
            float seen = place_threat[g_places.of_node[i]];
            score += 1.8f * (seen > 2.0f ? 2.0f : seen);
        }
        if (score >= best)
            continue;
        real_vector3d low = { np.x - threat_eye.x, np.y - threat_eye.y, np.z + 0.30f - threat_eye.z };
        real_vector3d high = { np.x - threat_eye.x, np.y - threat_eye.y, np.z + 0.62f - threat_eye.z };
        if (!bot_ray_static(threat_eye, low, 0) || !bot_ray_static(threat_eye, high, 0))
            continue;
        for (int k = 0; k < 3 && score < best; k++) {
            if (!peek_ok[k])
                continue;
            real_vector3d see = { np.x - peek[k].x, np.y - peek[k].y, np.z + 0.62f - peek[k].z };
            if (!bot_ray_static(peek[k], see, 0))
                score += 2.2f; // in plain view from there: worth a longer run to somewhere better
        }
        if (score >= best)
            continue;
        best = score;
        *out_pos = np;
        *out_node = i;
        found = true;
    }
    return found;
}

// ---- Keeping out of each other's positions ----

// How much of waypoint `node` another teammate (bot OR human!) on the same side has already claimed or is
// standing on: 1 when occupied/targeted directly, falling off to 0 at `radius` world units from it.
static float bot_spot_claimed(int node, long self_abs, long now_tick, float radius)
{
    if (node < 0 || node >= g_nav.count || self_abs < 0 || self_abs >= 16)
        return 0.0f;
    const real_point3d &np = g_nav.nodes[node].pos;
    int my_side = g_brains[self_abs].side;
    float most = 0.0f;
    for (int b = 0; b < 16; b++) {
        if (b == self_abs)
            continue;
        // Respect live positions of ALL living teammates (including human teammates!) so bots form real
        // defensive lines and spacing rather than piling onto a human's corner.
        const s_obj_player &op = g_obj_players[b];
        if (op.present && op.alive && op.side == my_side && fabsf(op.pos.z - np.z) <= 2.0f) {
            float dp = vec_dist_2d(op.pos, np);
            if (dp < radius) {
                float w = (1.0f - dp / radius) * (op.bot ? 0.85f : 1.0f);
                if (w > most)
                    most = w;
            }
        }
        const s_bot_brain &other = g_brains[b];
        if (!other.alive || other.side != my_side)
            continue;
        int claims[3] = { other.goal_node, other.fight_spot_node,
            (now_tick < other.hold_until_tick) ? other.hold_node : -1 };
        for (int k = 0; k < 3; k++) {
            int c = claims[k];
            if (c < 0 || c >= g_nav.count)
                continue;
            if (c == node)
                return 1.0f;
            const real_point3d &cp = g_nav.nodes[c].pos;
            if (fabsf(cp.z - np.z) > 2.0f)
                continue; // another floor
            float d = vec_dist_2d(cp, np);
            if (d < radius && 1.0f - d / radius > most)
                most = 1.0f - d / radius;
        }
    }
    return most;
}

// ---- Overlooking a fight ----

// A raised waypoint with a clear view down onto `target` (where the shooting is), not too far for the bot to get
// to: somewhere to go and shoot from instead of running in at ground level. -1 when there is none.
static int find_overlook(const real_point3d &my_pos, const real_point3d &target, long self_abs, long now_tick)
{
    if (!g_nav.vantage_ready)
        return -1;
    real_point3d chest = { target.x, target.y, target.z + 0.5f };
    int best = -1;
    float best_score = -1e9f;
    for (int i = 0; i < g_nav.count; i++) {
        const s_bot_waypoint &wp = g_nav.nodes[i];
        if (wp.neighbor_count == 0 || wp.vantage < g_nav.vantage_good * 0.75f || wp.pos.z < target.z + 0.7f)
            continue;
        float to_target = vec_dist_2d(wp.pos, target);
        if (to_target < 5.0f || to_target > 17.0f)
            continue;
        float to_me = vec_dist(wp.pos, my_pos);
        if (to_me > 24.0f)
            continue;
        float score = wp.vantage - to_me * 0.14f - fabsf(to_target - 9.0f) * 0.12f;
        if (score <= best_score)
            continue;
        if (bot_spot_claimed(i, self_abs, now_tick, 3.0f) > 0.0f)
            continue;
        real_point3d eye = { wp.pos.x, wp.pos.y, wp.pos.z + 0.6f };
        real_vector3d ray = { chest.x - eye.x, chest.y - eye.y, chest.z - eye.z };
        if (bot_ray_static(eye, ray, 0))
            continue;
        best_score = score;
        best = i;
    }
    return best;
}

// ---- Higher ground mid-fight ----

// A waypoint a few steps away along the graph that is clearly higher than both the bot and its enemy and has a
// clear view of the enemy: somewhere worth stepping up to and shooting from. -1 when there is nothing better
// than where the bot stands.
static int find_fight_spot(const real_point3d &my_pos, const real_point3d &enemy_pos, int from_node, long self_abs,
    long now_tick)
{
    if (from_node < 0 || from_node >= g_nav.count)
        return -1;
    static signed char steps[BOT_MAX_WAYPOINTS];
    static short queue[BOT_MAX_WAYPOINTS];
    memset(steps, -1, sizeof(steps));
    int head = 0, tail = 0;
    steps[from_node] = 0;
    queue[tail++] = (short)from_node;
    float enemy_dist = vec_dist_2d(my_pos, enemy_pos);
    real_point3d enemy_chest = { enemy_pos.x, enemy_pos.y, enemy_pos.z + 0.5f };
    int best = -1;
    float best_score = 0.6f;
    while (head < tail) {
        int cur = queue[head++];
        const s_bot_waypoint &wp = g_nav.nodes[cur];
        if (steps[cur] > 0) {
            float rise = wp.pos.z - my_pos.z;
            float over_enemy = wp.pos.z - enemy_pos.z;
            float d_enemy = vec_dist_2d(wp.pos, enemy_pos);
            if (rise >= 0.40f && over_enemy >= 0.5f && d_enemy >= 3.5f && d_enemy <= enemy_dist + 4.0f) {
                float score = clampf(rise, 0.0f, 2.5f) * 2.0f + clampf(wp.vantage, -1.0f, 5.0f) * 0.4f -
                    (float)steps[cur] * 0.22f * g_nav.step;
                if (score > best_score) {
                    bool taken = (bot_spot_claimed(cur, self_abs, now_tick, 2.0f) > 0.0f);
                    real_point3d eye = { wp.pos.x, wp.pos.y, wp.pos.z + 0.6f };
                    real_vector3d ray = { enemy_chest.x - eye.x, enemy_chest.y - eye.y, enemy_chest.z - eye.z };
                    if (!taken && !bot_ray_static(eye, ray, 0)) {
                        best_score = score;
                        best = cur;
                    }
                }
            }
        }
        if (steps[cur] >= (int)(10.0f / g_nav.step + 0.5f)) // about 10 world units of route
            continue;
        for (int k = 0; k < wp.neighbor_count; k++) {
            int nb = wp.neighbors[k];
            if (nb >= 0 && nb < g_nav.count && steps[nb] < 0) {
                steps[nb] = (signed char)(steps[cur] + 1);
                queue[tail++] = (short)nb;
            }
        }
    }
    return best;
}

// Is there ground all the way along a straight line between two points? (A clear line of sight across a gap is
// not a way across it.)
static bool bot_ground_between(const real_point3d &a, const real_point3d &b, long ignore_unit, float max_drop)
{
    const s_walk_rays walking;
    float dx = b.x - a.x, dy = b.y - a.y;
    int n = (int)(sqrtf(dx * dx + dy * dy) / 0.6f);
    for (int i = 1; i <= n; i++) {
        float t = (float)i / (float)(n + 1);
        real_point3d from = { a.x + dx * t, a.y + dy * t, a.z + (b.z - a.z) * t + 0.5f };
        real_vector3d down = { 0.0f, 0.0f, -(max_drop + 0.5f) };
        if (!bot_ray_solid(from, down, ignore_unit, 0))
            return false;
    }
    return true;
}

} // namespace

// ============================================================================================================
// Exported C Interface
// ============================================================================================================

extern "C" bool port_is_virtual_bot_address(const void *secure_address)
{
    if (!secure_address)
        return false;
    const s_transport_secure_address *addr = (const s_transport_secure_address *)secure_address;
    return memcmp(addr->identifier, k_bot_mac_magic, 5) == 0 && addr->identifier[5] != 0;
}

extern "C" bool port_is_virtual_bot_machine_id(const void *machine_identifier)
{
    if (!machine_identifier)
        return false;
    const unsigned char *bytes = (const unsigned char *)machine_identifier;
    return memcmp(bytes, k_bot_mac_magic, 5) == 0 && bytes[5] != 0;
}

extern "C" bool port_is_virtual_bot_player_id(const void *player_identifier)
{
    if (!player_identifier)
        return false;
    const unsigned char *bytes = (const unsigned char *)player_identifier;
    return memcmp(bytes, k_bot_pid_magic, 4) == 0;
}

extern "C" bool port_is_virtual_bot_xuid(unsigned __int64 xuid)
{
    return (xuid & k_bot_xuid_mask) == k_bot_xuid_base && (xuid & 0xFFFFULL) != 0;
}

// (Read in the postgame, while the game's players are still there: the brain keeps the difficulty of the bot's last
// tick, the one it played at. Only the host runs its bots, so on any other PC every brain is Auto.)
extern "C" int port_bot_difficulty_of_xuid(unsigned __int64 xuid)
{
    if (!port_is_virtual_bot_xuid(xuid))
        return _bot_difficulty_auto;
    s_data_array *players = tls_player_data();
    if (!players || !players->data)
        return _bot_difficulty_auto;
    c_data_iterator<player_datum> it;
    it.begin(players);
    while (it.next()) {
        const player_datum *pl = it.get_datum();
        if (pl && pl->configuration.client.xuid == xuid)
            return bot_difficulty_of(it.get_index() & 0xFFFF);
    }
    return _bot_difficulty_auto;
}

// The gamer card's name for a player who is not on this console (guide_ui.cpp, XShowGamerCardUI): this console holds
// only its own players' profiles, but the lobby and the match's group session name every player in them, people and
// bots alike, so a bot's card reads like anyone else's. UTF-8 into out (at most size bytes, ended); false when the
// player is in neither session. Run on the game's thread, as the title's call is.
static bool session_player_gamertag(const c_network_session *session, unsigned __int64 xuid, char *out,
                                    unsigned int size)
{
    if (!session || session->disconnected())
        return false;
    const c_network_session_membership *membership = session->get_session_membership();
    if (!membership || !membership->has_membership())
        return false;
    for (long p = membership->get_first_player(); p != -1; p = membership->get_next_player(p)) {
        const s_network_session_player *pl = membership->get_player(p);
        if (!pl || membership->get_player_xuid(p) != xuid)
            continue;
        const wchar_t *name = pl->player_data.host.name[0] != 0 ? pl->player_data.host.name
                                                                   : pl->player_data.client.desired_name;
        unsigned int n = 0;
        for (int i = 0; i < 16 && name[i] != 0; i++) {
            const unsigned int c = (unsigned int)(unsigned short)name[i];
            const unsigned int len = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
            if (n + len >= size)
                break;
            if (len == 1) {
                out[n++] = (char)c;
            } else if (len == 2) {
                out[n++] = (char)(0xC0 | (c >> 6));
                out[n++] = (char)(0x80 | (c & 0x3F));
            } else {
                out[n++] = (char)(0xE0 | (c >> 12));
                out[n++] = (char)(0x80 | ((c >> 6) & 0x3F));
                out[n++] = (char)(0x80 | (c & 0x3F));
            }
        }
        out[n] = 0;
        return n != 0;
    }
    return false;
}

extern "C" bool port_session_player_gamertag(unsigned __int64 xuid, char *out, unsigned int size)
{
    if (!out || size == 0 || xuid == 0)
        return false;
    out[0] = 0;
    const s_network_life_cycle_globals *life_cycle = network_life_cycle_globals_get();
    if (!life_cycle->initialized)
        return false;
    return session_player_gamertag(life_cycle->manager.m_group_session, xuid, out, size) ||
           session_player_gamertag(life_cycle->manager.m_active_squad_session, xuid, out, size);
}

extern "C" bool port_session_has_virtual_bots(const void *network_session)
{
    if (!network_session)
        return false;
    const c_network_session *session = (const c_network_session *)network_session;
    const c_network_session_membership *membership = session->get_session_membership();
    if (!membership || !membership->has_membership())
        return false;
    return count_virtual_bot_peers(membership) > 0;
}

// Leaving a lobby the host filled with bots (issue #10): the leave hands the session to another peer, and a bot
// can't take it, so the host sat in the lobby trying each bot in turn. The bots go first; then the session passes
// to a real player if there is one, or simply closes.
extern "C" void port_bots_host_leaving(void *network_session)
{
    c_network_session *session = (c_network_session *)network_session;
    if (session && port_session_has_virtual_bots(session))
        remove_all_virtual_bot_peers(session);
}

extern "C" long port_squad_session_human_peer_count(void)
{
    long peer_count = 0;
    unsigned long peer_valid_mask = 0;
    const s_network_session_peer *peers = 0;
    if (!network_squad_session_get_membership(0, 0, 0, 0, &peer_count, &peer_valid_mask, &peers, 0, 0, 0) || !peers)
        return peer_count;
    long humans = 0;
    for (long p = 0; p < 16; p++) {
        if ((peer_valid_mask & (1ul << p)) && !port_is_virtual_bot_address(&peers[p].secure_address))
            humans++;
    }
    return humans;
}

// ---- A change of host with bots in the session ----
//
// A bot is a peer with no machine behind it: the host's game plays it. Before a matchmaking game the host looks
// for a better-placed machine and hands the session over. The old host waits for every peer to acknowledge that,
// and the new host asks every peer to check in with it (the old host last) and drops the ones that do not. A bot
// can do neither. The old host sat out its timeout for them, the new host waited longer for them than the old
// host waits for the new one, the old host took the session back, and the group fell apart: about 25 seconds of
// nothing, then one player back in the lobby and the other in an empty match that ended at once.
//
// In a matchmaking group that is choosing its host, the bots now count as having answered on both machines and
// stay in the session; the new host plays them from then on. Hosting is only offered to a game that does this,
// which it says with the network version its peer carries in the membership (nothing else reads that number;
// retail TU2 games report 12070, this port one more: TU0 builds of this port reported 11856). Anywhere else (a Custom Games lobby, a game in progress) a session with bots keeps
// its host: c_network_session::host_delegate_host.

static const long k_peer_network_version_bots_follow_host = 12071;

extern "C" long port_local_peer_network_version(void)
{
    return k_peer_network_version_bots_follow_host;
}

extern "C" bool port_peer_keeps_bots_as_host(const void *network_session, long peer_index)
{
    if (!network_session || peer_index < 0 || peer_index >= 16)
        return false;
    const c_network_session_membership *membership = ((const c_network_session *)network_session)->get_session_membership();
    if (!membership || !membership->has_membership() || !membership->is_peer_valid(peer_index))
        return false;
    return membership->get_peer(peer_index)->network_version_number >= k_peer_network_version_bots_follow_host;
}

extern "C" unsigned long port_virtual_bot_peer_mask(const void *network_session)
{
    unsigned long mask = 0;
    if (!network_session)
        return 0;
    const c_network_session_membership *membership = ((const c_network_session *)network_session)->get_session_membership();
    if (!membership || !membership->has_membership())
        return 0;
    for (long p = membership->get_first_peer(); p != -1; p = membership->get_next_peer(p)) {
        if (port_is_virtual_bot_address(&membership->get_peer(p)->secure_address))
            mask |= 1ul << p;
    }
    return mask;
}

extern "C" bool port_bots_follow_host_change(const void *network_session)
{
    if (!port_session_has_virtual_bots(network_session))
        return false;
    c_network_session *session = (c_network_session *)network_session;
    if (session->m_session_type != _network_session_type_group)
        return false;
    c_network_session_parameters *params = session->get_session_parameters();
    return params && params->m_parameters.session_mode.get() == _network_session_mode_setup;
}

extern "C" void port_bots_note_host_change(const void *network_session, unsigned long bot_peer_mask)
{
    (void)network_session;
    if (bot_log_enabled()) {
        char line[96];
        csnzprintf(line, sizeof(line), "mp-bots: this game is the new host; its bots stay (peers %04lx)\n", bot_peer_mask);
        bot_log(line);
    }
}

extern "C" void port_bots_make_room_for_join(void *network_session, long incoming_players)
{
    if (!network_session || incoming_players <= 0)
        return;
    c_network_session *session = (c_network_session *)network_session;
    if (!session->is_host() || !session->established())
        return;
    const c_network_session_membership *membership = session->get_session_membership();
    if (!membership || !membership->has_membership())
        return;

    long max_players = 16;
    if (session->m_session_type == _network_session_type_group) {
        const c_hopper_configuration *hopper = multiplayer_game_hoppers_get_current_hopper_configuration();
        if (hopper)
            max_players = hopper->get_maximum_player_count();
    } else {
        long pub_priv = membership->m_shared_network_membership.public_slot_count + membership->m_shared_network_membership.private_slot_count;
        if (pub_priv > 0 && pub_priv <= 16)
            max_players = pub_priv;
    }

    // Drop virtual bots until the incoming human party fits cleanly (and always leave room for humans over bots).
    while ((membership->get_player_count() + incoming_players > max_players ||
            membership->get_peer_count() + 1 > 16) &&
           count_virtual_bot_peers(membership) > 0)
    {
        if (!remove_one_virtual_bot_peer(session))
            break;
    }
}

extern "C" void port_bots_session_idle(void *network_session)
{
    if (!network_session)
        return;
    c_network_session *session = (c_network_session *)network_session;
    if (!session->is_host() || !session->established())
        return;

    const c_network_session_membership *roster = session->get_session_membership();
    if (!roster || !roster->has_membership() || (unsigned long)roster->local_peer_index() >= 16 ||
        !roster->is_peer_valid(roster->local_peer_index()))
        return;

    // 1. Always keep virtual bot peer properties (map status, connectivity, arbitration flags) synced to host.
    sync_virtual_bot_peer_properties(session);
    bot_profiles_session_update(session); // and each bot's own statistics (mp_bots_profiles.inl)

    // 2. Matchmaking group session: if player switched Bot Backfill to Humans Only while gathering, drop bots.
    if (session->m_session_type == _network_session_type_group) {
        c_network_session_parameters *params = session->get_session_parameters();
        if (params && params->m_parameters.session_mode.get() == _network_session_mode_matchmaking_gathering) {
            const c_network_session_membership *membership = session->get_session_membership();
            if (port_config_bot_backfill() == 2 ||
                (membership && membership->has_membership() && lobby_has_other_port_player(membership) == 1))
                remove_all_virtual_bot_peers(session);
            if (membership && membership->has_membership())
                report_lobby_bots(session, membership);
        }
        return;
    }

    // 3. Squad session: manage Custom Games bots (Start Menu > Settings > Network > Custom Game Bots).
    if (session->m_session_type == _network_session_type_squad) {
        c_network_session_parameters *params = session->get_session_parameters();
        if (!params || !params->m_parameters.session_mode.get_allowed())
            return;
        long mode = params->m_parameters.session_mode.get();
        // Only modify roster while sitting idle in pre-game lobby (mode == 1).
        if (mode != _network_session_mode_idle)
            return;

        unsigned long now_ms = bot_time_ms();
        if (now_ms - g_last_custom_sync_ms < 250)
            return;
        g_last_custom_sync_ms = now_ms;

        // Unpublished parameters during a lobby transition do not mean the player left.
        if (!params->m_parameters.ui_game_mode.get_allowed())
            return;
        const e_gui_game_mode *ui_mode = params->m_parameters.ui_game_mode.get();
        if (!ui_mode)
            return;

        const c_network_session_membership *membership = session->get_session_membership();
        int cur_bots = count_virtual_bot_peers(membership);

        if (*ui_mode != _gui_game_setup_mode_multiplayer) {
            // Left Custom Games (e.g. switched to Matchmaking, Campaign, Forge, or Theater): remove Custom Games bots!
            if (cur_bots > 0)
                remove_all_virtual_bot_peers(session);
            return;
        }

        int desired_bots = port_config_custom_bots();
        // The UI can already say Custom Games while the new session's rules are
        // still unavailable. Never balance against a previous screen's variant.
        const c_game_variant *variant = params->m_parameters.game_variant.get_allowed()
            ? params->m_parameters.game_variant.get() : 0;
        // cross-play: no bots in a lobby with another port's player (none added while it is not known yet). A Local
        // lobby has nobody else in it, so there is nothing to ask.
        const int other_port = session->m_session_class == _network_session_class_offline
            ? 0 : lobby_has_other_port_player(membership);
        if (other_port == 1)
            desired_bots = 0;
        else if (other_port == -1 && desired_bots > cur_bots)
            desired_bots = cur_bots;
        int humans = count_human_players(membership);
        if (desired_bots && (!variant || variant->m_game_engine_index <= _game_engine_type_none ||
            variant->m_game_engine_index >= k_number_of_game_engine_types || !humans))
            return;
        long slots = membership->m_shared_network_membership.public_slot_count +
                     membership->m_shared_network_membership.private_slot_count;
        desired_bots = port_custom_bot_target(desired_bots, slots, humans);

        if (cur_bots < desired_bots)
            add_virtual_bot_peer(session, 0, true);
        else if (cur_bots > desired_bots)
            remove_one_virtual_bot_peer(session);
        else if (cur_bots)
            balance_custom_bot_teams(session, variant); // the lobby has all its bots: keep the teams even

        // For the simulation director: when the Custom Games lobby was last seen, and since when it has had all
        // of its bots.
        unsigned long wall_ms = GetTickCount() | 1;
        g_sim_lobby_seen_ms = wall_ms;
        if (cur_bots != desired_bots || g_sim_lobby_full_since_ms == 0)
            g_sim_lobby_full_since_ms = wall_ms;
    }
}

static const c_network_session_membership *matchmaking_fill_candidates(c_network_session *group,
    const c_hopper_configuration *hopper)
{
    if (!hopper || !group || !group->is_host() || !group->established())
        return 0;
    const c_network_session_membership *membership = group->get_session_membership();
    if (!membership || !membership->has_membership() || !membership->all_peers_established() ||
        membership->get_peer_count() >= 16)
        return 0;
    long target = compute_matchmaking_target_players(hopper, count_human_players(membership));
    return membership->get_player_count() < target ? membership : 0;
}

extern "C" bool port_bots_matchmaking_fill_pending(void *group_session)
{
    if (!port_matchmaking_within_fill_window(port_config_bot_backfill(), port_matchmaking_search_elapsed_ms()))
        return false;
    const c_network_session_membership *membership = matchmaking_fill_candidates(
        (c_network_session *)group_session, multiplayer_game_hoppers_get_current_hopper_configuration());
    // A pending cross-play lookup may finish during the grace period. A known
    // mixed lobby must follow the human-only playlist rules immediately.
    return membership && lobby_has_other_port_player(membership) != 1;
}

static void matchmaking_fill(c_network_session *group, long elapsed_ms, bool finding)
{
    if (!group || !group->is_host() || !group->established())
        return;
    const int backfill = port_config_bot_backfill();
    if (backfill == 2) {
        if (!finding)
            remove_all_virtual_bot_peers(group);
        return;
    }
    const c_hopper_configuration *hopper = multiplayer_game_hoppers_get_current_hopper_configuration();
    const c_network_session_membership *membership = matchmaking_fill_candidates(group, hopper);
    if (!membership)
        return;
    const int bots = count_virtual_bot_peers(membership);
    if (!port_matchmaking_backfill_due(backfill, finding, bots != 0, elapsed_ms))
        return;

    const int other_port = lobby_has_other_port_player(membership);
    if (other_port != 0) {
        if (other_port == 1 && bots)
            remove_all_virtual_bot_peers(group);
        return;
    }
    const unsigned long now_ms = bot_time_ms();
    if (now_ms - g_last_backfill_add_ms < (finding ? 600ul : 750ul))
        return;
    g_last_backfill_add_ms = now_ms;
    if (!bots)
        g_bot_generation = (unsigned char)((g_bot_generation % 250) + 1);

    // The retail validator rejects a singleton in a big-squads-only search.
    // Add the complete opposing party before the next validation, using the
    // size of the actual party, not the total number of humans in the lobby.
    long party_size = MAX(1L, hopper->get_minimum_party_size());
    if (hopper->get_hopper_type() == 3) {
        s_network_session_matchmaking_composition composition;
        if (network_session_build_matchmaking_composition(group, &composition) !=
            _network_session_matchmaking_composition_build_result_success)
            return;
        if (composition.big_party_count > 0 && composition.big_party_count < hopper->get_team_count())
            for (long i = 0; i < composition.party_count; ++i)
                party_size = MAX(party_size, composition.parties[i].player_count);
    }
    if (party_size == 1) {
        add_virtual_bot_peer(group, 0, false);
        return;
    }
    if (party_size > hopper->get_maximum_party_size() ||
        party_size > hopper->get_maximum_player_count() - membership->get_player_count() ||
        party_size > 16 - membership->get_peer_count())
        return;

    unsigned long original_peers = 0;
    for (long p = membership->get_first_peer(); p != -1; p = membership->get_next_peer(p))
        original_peers |= 1ul << p;
    const unsigned __int64 party = 0xB075483300000000ULL | bot_rand();
    for (long i = 0; i < party_size; ++i) {
        if (!add_virtual_bot_peer(group, party, false)) {
            // Never leave half a party for the next composition check.
            for (long p = 0; p < 16; ++p)
                if (!(original_peers & (1ul << p)) && membership->is_peer_valid(p) &&
                    port_is_virtual_bot_address(membership->get_peer_address(p)))
                    group->get_session_membership_for_update()->remove_peer(p);
            sync_virtual_bot_peer_properties(group);
            break;
        }
    }
}

extern "C" void port_bots_matchmaking_find_update(void *group_session, void *squad_session, long elapsed_ms)
{
    c_network_session *squad = (c_network_session *)squad_session;
    if (squad && squad->is_host())
        matchmaking_fill((c_network_session *)group_session, elapsed_ms, true);
}

extern "C" void port_bots_matchmaking_assemble_update(void *group_session, long elapsed_ms)
{
    matchmaking_fill((c_network_session *)group_session, elapsed_ms, false);
}

// ============================================================================================================
// Part C: In-Game 30 Hz Bot AI Action Generation
// ============================================================================================================

extern "C" bool port_bot_sim_enabled(void)
{
    return bot_sim_enabled();
}

// The dice a match starts with: as the game rolled them, or a seeded simulation's own (HALO3_BOT_SIM_SEED).
extern "C" unsigned long port_bot_sim_match_seed(unsigned long rolled)
{
    const unsigned long seed = bot_sim_seed();
    return seed != 0 ? seed : rolled;
}

// The simulation director. From the main menu it opens the Custom Games lobby (the same call the menu entry
// makes); once the lobby has had its bots for a few seconds it starts the countdown (the same call Start Game
// makes). After a match the game returns to the lobby and the next match starts the same way.
extern "C" void port_bot_sim_director_tick(void)
{
    if (!bot_sim_enabled())
        return;
    static unsigned long first_ms = 0;
    static unsigned long last_ms = 0;
    static unsigned long last_open_ms = 0;
    unsigned long now_ms = GetTickCount() | 1;
    if (first_ms == 0)
        first_ms = now_ms;
    if (now_ms - last_ms < 1000)
        return;
    last_ms = now_ms;
    static bool journey_rejected = false;
    if (journey_rejected)
        return;
    static bool setup_applied = false;
    static int match_number = 0;
    if (game_in_progress_inline() && !game_is_ui_shell()) {
        if (setup_applied)
            match_number++;
        setup_applied = false; // in a match: the next visit to the lobby sets up the next one
    }
    if (!game_in_progress_inline() || !game_is_ui_shell() || now_ms - first_ms < 6000)
        return; // loading, in a match, or the menus are not up yet

    // HALO3_BOT_SIM_MM=<playlist id, or 1 for the one the lobby opens on>: Matchmaking instead of Custom Games. Opens
    // the Matchmaking lobby and starts the search, and again whenever the game has been back in the menus a while
    // (the search itself, once running, restarts on its own). For testing matchmaking against a local server.
    {
        static int mm_id = -1;
        if (mm_id == -1) {
            const char *mm = getenv("HALO3_BOT_SIM_MM");
            mm_id = 0;
            for (; mm && *mm >= '0' && *mm <= '9'; mm++)
                mm_id = mm_id * 10 + (*mm - '0');
        }
        if (mm_id > 0) {
            static unsigned long mm_open_ms = 0;
            static int mm_stage = 0;
            char line[128];
            if (mm_stage == 0) {
                bool ok = user_interface_networking_enter_pregame_location(_gui_game_setup_mode_matchmaking);
                csnzprintf(line, sizeof(line), "botsim D ev=open_matchmaking ok=%d\n", ok ? 1 : 0);
                port_write_error(line);
                mm_open_ms = now_ms;
                mm_stage = 1;
            } else if (mm_stage == 1 && now_ms - mm_open_ms > 12000) {
                bool set = (mm_id > 1) ? user_interface_matchmaking_set_hopper((short)mm_id) : true;
                csnzprintf(line, sizeof(line), "botsim D ev=set_playlist id=%d ok=%d\n", mm_id, set ? 1 : 0);
                port_write_error(line);
                mm_open_ms = now_ms;
                mm_stage = 2;
            } else if (mm_stage == 2 && now_ms - mm_open_ms > 4000) {
                bool ok = user_interface_squad_start_countdown_timer(_controller0, 6, 4);
                csnzprintf(line, sizeof(line), "botsim D ev=start_search ok=%d\n", ok ? 1 : 0);
                port_write_error(line);
                mm_open_ms = now_ms;
                if (ok)
                    mm_stage = 3;
            }
            return;
        }
    }

    bool in_lobby = (g_sim_lobby_seen_ms != 0 && now_ms - g_sim_lobby_seen_ms < 3000);
    if (!in_lobby) {
        g_sim_lobby_full_since_ms = 0;
        if (last_open_ms == 0 || now_ms - last_open_ms > 8000) {
            last_open_ms = now_ms;
            bool ok = user_interface_networking_enter_pregame_location(_gui_game_setup_mode_multiplayer);
            port_write_error(ok ? "botsim D ev=open_lobby ok=1\n" : "botsim D ev=open_lobby ok=0\n");
        }
        return;
    }
    // Before the first countdown of each visit to the lobby: the game type and map this run asked for.
    //   HALO3_BOT_SIM_TEAMS=1        team game (the lobby's game type with teams switched on)
    //   HALO3_BOT_SIM_MAPS=30,320    map ids, one per match in turn (30 Last Resort, 300 Construct, 310 High
    //                                Ground, 320 Guardian, 330 Isolation, 340 Valhalla, 350 Epitaph, 360 Snowbound,
    //                                380 Narrows, 390 The Pit, 400 Sandtrap, 410 Standoff)
    if (!setup_applied && g_sim_lobby_full_since_ms != 0 && now_ms - g_sim_lobby_full_since_ms > 3000) {
        setup_applied = true;
        char line[128];
        const char *teams = getenv("HALO3_BOT_SIM_TEAMS");
        // HALO3_BOT_SIM_ENGINE=<n>: the game type, as the game's own default variant of it (1 Capture the Flag,
        // 2 Slayer, 3 Oddball, 4 King of the Hill, 6 VIP, 7 Juggernaut, 8 Territories, 9 Assault, 10 Infection).
        int engine_id = 0;
        for (const char *e = getenv("HALO3_BOT_SIM_ENGINE"); e && *e >= '0' && *e <= '9'; e++)
            engine_id = engine_id * 10 + (*e - '0');
        const c_game_variant *current = user_interface_game_settings_get_game_variant();
        if (engine_id > 0 && engine_id < k_number_of_game_engine_types && engine_id != _game_engine_type_sandbox) {
            static c_game_variant variant;
            build_default_game_variant(&variant, engine_id);
            if (teams && teams[0] && variant.has_teams() != (teams[0] != '0'))
                variant.m_variant_storage[0x100 + sizeof(void *) - 4] ^= 1;
            // HALO3_BOT_SIM_WEAPON=<n>[,<m>]: what everyone starts with, as numbers in the game's own list of
            // starting weapons (the list the custom game menu shows); m = -1 for no second weapon. For matches
            // that test one weapon, such as everyone on swords.
            if (const char *w = getenv("HALO3_BOT_SIM_WEAPON")) {
                int picks[2] = { -2, -2 };
                for (int k = 0; k < 2 && *w; k++) {
                    bool minus = (*w == '-');
                    if (minus)
                        w++;
                    int v = 0;
                    while (*w >= '0' && *w <= '9')
                        v = v * 10 + (*w++ - '0');
                    picks[k] = minus ? -v : v;
                    if (*w == ',')
                        w++;
                }
                c_player_trait_weapons *start = (c_player_trait_weapons *)&variant.m_variant_storage[0x100 + sizeof(void *) - 4 + 0x38];
                start->set_initial_primary_weapon_absolute_index((char)picks[0], true);
                start->set_initial_secondary_weapon_absolute_index((char)picks[1], true);
            }
            bool ok = user_interface_squad_set_game_variant(&variant);
            csnzprintf(line, sizeof(line), "botsim D ev=set_engine engine=%d teams=%d ok=%d\n", engine_id,
                variant.has_teams() ? 1 : 0, ok ? 1 : 0);
            port_write_error(line);
        } else if (teams && teams[0] && current) {
            static c_game_variant variant;
            game_variant_copy_from_unsafe(&variant, current);
            bool want_teams = (teams[0] != '0');
            if (variant.has_teams() != want_teams) {
                variant.m_variant_storage[0x100 + sizeof(void *) - 4] ^= 1;
                bool ok = user_interface_squad_set_game_variant(&variant);
                csnzprintf(line, sizeof(line), "botsim D ev=set_teams teams=%d ok=%d\n", want_teams ? 1 : 0, ok ? 1 : 0);
                port_write_error(line);
            }
        }
        const char *maps = getenv("HALO3_BOT_SIM_MAPS");
        if (maps && maps[0]) {
            int ids[16];
            int count = 0;
            for (const char *c = maps; *c && count < 16;) {
                int id = 0;
                while (*c >= '0' && *c <= '9')
                    id = id * 10 + (*c++ - '0');
                if (id > 0)
                    ids[count++] = id;
                while (*c && (*c < '0' || *c > '9'))
                    c++;
            }
            if (count > 0) {
                int id = ids[match_number % count];
                static c_map_variant map_variant;
                map_variant.create_default((e_map_id)id);
                bool ok = user_interface_squad_set_multiplayer_map(
                    (s_user_interface_session_privacy_request *)&map_variant);
                csnzprintf(line, sizeof(line), "botsim D ev=set_map map=%d ok=%d\n", id, ok ? 1 : 0);
                port_write_error(line);
                if (!ok && sim_journey_enabled()) {
                    // A failed map selection leaves the lobby on its default
                    // level. Do not run a destination test against that map.
                    journey_rejected = true;
                    g_sim_lobby_full_since_ms = 0;
                    return;
                }
            }
        }
        g_sim_lobby_full_since_ms = now_ms; // time for the map to load before the countdown
        return;
    }
    if (setup_applied && g_sim_lobby_full_since_ms != 0 && now_ms - g_sim_lobby_full_since_ms > 7000) {
        if (user_interface_squad_start_countdown_timer(_controller0, 6, 4))
            port_write_error("botsim D ev=countdown\n");
    }
}

namespace {

static long g_shared_tick = -1;
static bool g_sim_round_seen = false;
static bool g_sim_round_over_logged = false;

// Work shared by every bot, done once per tick by whichever bot runs first: the waypoint graph, where the
// fighting is, live explosives, and the simulation log's match-level lines.
#include "mp_bots_reflex.inl"
#include "mp_bots_senses.inl"
#include "mp_bots_senses_live.inl"
#include "mp_bots_game.inl"
// What a bot has been told by a teammate (mp_bots_orders.inl, below), as the vehicles and the coach ask it.
static bool bot_order_holds(int abs);
static bool bot_order_driver_expected(int abs, long vehicle);
static bool bot_order_wait_for_issuer(int abs, long vehicle);
static bool bot_order_wants_out(int abs, long vehicle, int role);
#include "mp_bots_vehicles.inl"
#include "mp_bots_terrain.inl"
#include "mp_bots_threat.inl"
#include "mp_bots_combat.inl"
#include "mp_bots_control.inl"
#include "mp_bots_plan.inl"
static void director_observe(int self, int other, const real_point3d &pos, long tick, int source);
#include "mp_bots_picture.inl"
#include "mp_bots_obj.inl"
#include "mp_bots_lifts.inl"
#include "mp_bots_gaze.inl"
#include "mp_bots_cover.inl"
#include "mp_bots_hurt.inl"
#include "mp_bots_stand.inl"
#include "mp_bots_intent.inl"
#include "mp_bots_choice.inl"
// What goes with a plan it has thought of: who it is about, whose fight it is, the waypoint, and how fresh the news.
struct s_plan_find { int player, mate, node; long as_of; };
static s_choice g_choice[16];

// A team's score in the game being played (flags taken, bombs set off, seconds in the hill).
static long bot_team_score(int team)
{
    c_game_statborg *stats = game_engine_get_statborg();
    if (!stats || team < 0 || team >= 8)
        return 0;
    const s_game_statborg_team_stats &t = stats->teams[team];
    return t.total_score_is_final_score ? (long)t.stats[_statborg_entry_total_score] : (long)t.stats[_statborg_entry_total_score] + (long)t.stats[_statborg_entry_round_score];
}

// Sanity check the cached floor against actual feet once players have spawned.
// Require a majority near discarded nodes on two separate samples. A jump,
// vehicle ride or one player on a prop must not invalidate the whole graph.
static void nav_check_spawn_floor(long now)
{
    if (!g_map_memory.from_file || g_map_memory.floor_checked || now < g_map_memory.floor_check_tick ||
        bot_nav_bake_enabled() || !g_nav.surveyed)
        return;
    g_map_memory.floor_check_tick = now + 30;
    int supported = 0, missing = 0;
    for (const auto &p : g_obj_players) {
        if (!p.present || !p.alive)
            continue;
        const auto *u = (const unit_datum *)object_try_and_get_unsafe_and_verify_type(p.unit, _object_mask_unit);
        if (!u || u->object.parent_object_index != NONE)
            continue;
        bool live = false, dead = false;
        for (int i = 0; i < g_nav.count && !live; ++i) {
            const auto &wp = g_nav.nodes[i];
            if (fabsf(wp.pos.z - p.pos.z) > 0.85f)
                continue;
            float dx = wp.pos.x - p.pos.x, dy = wp.pos.y - p.pos.y;
            if (dx * dx + dy * dy > 4.0f)
                continue;
            if (wp.kind == 5)
                dead = true;
            else
                live = true;
        }
        supported += live;
        missing += dead && !live;
    }
    if (supported >= 2 && supported >= missing)
        g_map_memory.floor_checked = true;
    if (missing < 2 || missing <= supported) {
        g_map_memory.floor_misses = 0;
        return;
    }
    if (++g_map_memory.floor_misses >= 2) {
        g_map_force_survey = true;
        g_map_memory.dirty = false;
        tele_event(now, -1, "resurvey", missing, supported);
    }
}

#include "mp_bots_spawn_runtime.inl"
#include "mp_bots_ground.inl"
#include "mp_bots_spatial.inl"
#include "mp_bots_tactical.inl"
static int reason_mode();
#include "mp_bots_director.inl"
#include "mp_bots_orders.inl"
#include "mp_bots_reason.inl"
#include "mp_bots_horizon.inl"
#include "mp_bots_reason_live.inl"
#include "mp_bots_moment.inl"

static const float *director_heat(int self)
{
    return g_director.heat[self & 15];
}

// A seeded simulation's tick: the bots' dice set at the start of a match, then one line that sums up the state of the
// match as this tick finds it (the game's dice, every player's body) and what the bots pressed since the last line.
static void sim_seed_tick(long now_tick, bool first, s_data_array *players)
{
    if (first)
        g_bot_rng = (0x4833B075u ^ (unsigned int)(bot_sim_seed() * 2654435761ul)) | 1u;
    unsigned int bodies = 2166136261u;
    for (long i = 0; i < 16; i++) {
        const player_datum *pl = (const player_datum *)datum_try_and_get_absolute(players, i);
        const unit_datum *u = (pl && pl->unit_index != NONE)
            ? (const unit_datum *)object_try_and_get_unsafe_and_verify_type(pl->unit_index, _object_mask_unit) : 0;
        if (!u)
            continue;
        bodies = sum_add(bodies, &i, sizeof(i));
        bodies = sum_add(bodies, &u->object.relative_position, sizeof(u->object.relative_position));
        bodies = sum_add(bodies, &u->unit.aiming_vector, sizeof(u->unit.aiming_vector));
        bodies = sum_add(bodies, &u->object.shield_vitality, sizeof(u->object.shield_vitality));
        bodies = sum_add(bodies, &u->object.body_vitality, sizeof(u->object.body_vitality));
    }
    char line[128];
    csnzprintf(line, sizeof(line), "botsim SUM t=%ld game=%08lx bodies=%08x input=%08x dice=%08x\n", now_tick,
        *TLS_RANDOM_SEED, bodies, g_sim_input_sum, g_bot_rng);
    bot_tele_out(line);
    g_sim_input_sum = 2166136261u;
}

static void bots_shared_tick(long now_tick, s_data_array *players)
{
    if (now_tick == g_shared_tick)
        return;
    bool restarted = (now_tick < g_shared_tick);
    if (bot_sim_seed() != 0)
        sim_seed_tick(now_tick, restarted || g_shared_tick < 0, players);
    g_shared_tick = now_tick;
    nav_ensure_built(now_tick);
    places_tick(now_tick);
    obj_update_roster(now_tick, players);
    senses_tick(now_tick, restarted);
    if (bot_play_log_on() && !g_record_stopped)
        record_poll(now_tick);
    nav_check_spawn_floor(now_tick);
    {
        bool present[16], alive[16], is_bot[16];
        for (int p = 0; p < 16; p++) {
            present[p] = g_obj_players[p].present;
            alive[p] = g_obj_players[p].alive;
            is_bot[p] = g_obj_players[p].bot;
        }
        bot_char_people_tick(now_tick, present, alive, is_bot);
    }
    nav_bounds_tick();
    nav_lanes_tick(now_tick);
    if (bot_sim_enabled())
        sim_journey_profile();
    veh_scan(now_tick);
    veh_graph_tick(now_tick);
    {
        const s_walk_rays walking;
        nav_objects_tick(now_tick);
        nav_tmp_cuts_tick(now_tick);
    }
    bot_portals_tick(now_tick);
    {
        const s_walk_rays walking;
        bot_train_tick(now_tick);
        spatial_tick(now_tick);
    }
    spawn_audit_tick(now_tick,restarted);
    update_live_action_spots(now_tick);
    update_hazards(now_tick);
    danger_tick(now_tick);
    plan_scan_fights(now_tick);
    picture_shared_tick(now_tick);
    game_sense_tick(now_tick);
    game_world_tick(now_tick);
    bot_orders_tick(now_tick);
    reason_tick(now_tick, restarted || g_director_reset || g_director.engine!=g_game.engine);
    director_tick(now_tick);
    bot_control_tick(now_tick);
    moment_keep(now_tick, restarted);
    game_world_log(now_tick);
    nav_objects_log(now_tick);
    surf_tick_log(now_tick);
    nav_health_log(now_tick);
    {
        static bool round_seen = false;
        bool playing = game_engine_in_round();
        if (restarted)
            round_seen = false;
        if (playing)
            round_seen = true;
        if (g_map_memory.active && g_map_memory.saved && g_map_memory.dirty &&
            ((!playing && round_seen) || (bot_sim_enabled() && now_tick - g_map_memory.saved_tick >= 1800)))
        {
            bot_map_memory_save(now_tick);
        }
    }

    if (!bot_tele_on())
        return;
    if (restarted) {
        g_sim_round_seen = false;
        g_sim_round_over_logged = false;
    }
    char line[192];
    bool in_round = game_engine_in_round();
    if (in_round && !g_sim_round_seen) {
        g_sim_round_seen = true;
        csnzprintf(line, sizeof(line), "botsim M t=%ld ev=start teams=%d ab=%d engine=%d map=%ld\n", now_tick,
            game_engine_has_teams() ? 1 : 0, bot_sim_ab_mask(),
            game_engine_globals ? (int)game_engine_globals->game_engine_index : -1, g_map_memory.map_id);
        bot_tele_out(line);
    }
    const bool finished = !in_round && g_sim_round_seen && !g_sim_round_over_logged;
    const bool league_final = finished && bot_league_lineup() && !game_engine_has_teams();
    if (finished) {
        g_sim_round_over_logged = true;
        if (!league_final) {
            csnzprintf(line, sizeof(line), "botsim M t=%ld ev=end\n", now_tick);
            bot_tele_out(line);
        }
    }
    if (league_final || (now_tick % 300) == 0 || (!in_round && g_sim_round_over_logged && (now_tick % 30) == 0)) {
        c_data_iterator<player_datum> it;
        it.begin(players);
        while (it.next()) {
            player_datum *pl = it.get_datum();
            if (!pl || (pl->flags & 2) != 0)
                continue;
            long abs_index = it.get_index() & 0xFFFF;
            if (abs_index < 0 || abs_index >= 16)
                continue;
            // Pair each final scoreboard row with its permanent profile, including
            // the AI driving the host. Earlier samples can miss the winning kill.
            if (league_final) {
                csnzprintf(line, sizeof(line), "botsim L t=%ld profile=%d p=%ld\n",
                    now_tick, bot_player_persona(pl->player_identifier) + 1, abs_index);
                bot_tele_out(line);
            }
            // (kills= is what the game engine calls kills, which in some game types is the score; rk/rd/ra are the
            // kills, deaths and assists on the scoreboard.)
            c_game_statborg *sb = game_engine_get_statborg();
            csnzprintf(line, sizeof(line), "botsim K t=%ld p=%ld kills=%ld team=%ld tier=%d pos=%d nodes=%d score=%ld rk=%d rd=%d ra=%d human=%d\n",
                now_tick, abs_index, game_engine_get_player_score(it.get_index()),
                (long)pl->configuration.host.team_index, g_brains[abs_index].skill_tier,
                (int)(g_brains[abs_index].positional * 100.0f), g_nav.count,
                game_engine_get_player_score_for_display(it.get_index(), true),
                sb ? (int)sb->get_player_stat(it.get_index(), _statborg_entry_kills) : -1,
                sb ? (int)sb->get_player_stat(it.get_index(), _statborg_entry_deaths) : -1,
                sb ? (int)sb->get_player_stat(it.get_index(), _statborg_entry_assists) : -1,
                g_obj_players[abs_index].bot ? 0 : 1);
            bot_tele_out(line);
        }
        // The score of the game itself (flags, bombs, time in the hill), by team.
        if (game_engine_has_teams() && game_engine_globals) {
            csnzprintf(line, sizeof(line), "botsim R t=%ld engine=%d s0=%ld s1=%ld\n", now_tick,
                (int)game_engine_globals->game_engine_index, bot_team_score(0), bot_team_score(1));
            bot_tele_out(line);
        }
        if (league_final) {
            csnzprintf(line, sizeof(line), "botsim M t=%ld ev=end\n", now_tick);
            bot_tele_out(line);
        }
        bot_play_log_flush();
    }
}

#include "mp_bots_shots.inl"
#include "mp_bots_telemetry.inl"

// ============================================================================================================
// Play recorder: the training beyond movement
// ============================================================================================================
// Everything the watched player does in a multiplayer match, and what was around them while they did it: their
// input every tick (where they look, move, fire, jump, crouch, melee, throw, reload, zoom, swap), their state (place,
// speed, shields, weapon, ammunition, grenades, vehicle), and ten times a second every other player (place, facing,
// shields, weapon, firing, in sight or not). Enabled by local training or Full recording permission.
// Written to bot_training/ in the data folder, at least one chunk a minute, read by
// port/tools/botsim/playrec.py. Nothing here changes how a bot plays: it is the material the bots' fighting is
// measured against and set from.

#pragma pack(push, 1)
struct s_rec_header {
    unsigned long magic;          // "BREC"
    unsigned short version;
    unsigned short header_size;
    long map_id;
    unsigned long layout;         // bot_map_layout_hash
    long engine;                  // game type
    long started;                 // unix time the recording of this match began
    unsigned short chunk;         // 0, 1, 2 ... through the match
    unsigned char team_game;
    unsigned char authority;      // hosted on this machine
    long first_tick;
    unsigned long bytes;          // of records after this header
    unsigned char self_abs;
    unsigned char sizes[5];       // bytes of a self, world, other, event and weapon record
    unsigned char shot_size;      // bytes of a shot record (type 5, mp_bots_shots.inl); 0 in files from before it
    unsigned char evidence_version; // writer capability, even when the tail is absent
};
struct s_rec_self {               // type 1: every tick the player is alive
    unsigned char type;
    unsigned char state;          // 1 on the ground, 2 in a vehicle, 4 crouched, 8 zoomed, 16 second weapon, 32 has
                                  // equipment, 64 something to pick up or use in reach
    unsigned short action_flags;  // the buttons, as the game sends them
    long tick;
    real_point3d pos;
    real_vector3d vel;
    float yaw, pitch;             // where the input faces
    signed char move_x, move_y;   // forward and left, -127..127
    unsigned char primary, secondary; // triggers, 0..255
    unsigned long flags;
    signed char zoom, grenade;
    signed char weapon_slots[2];
    unsigned char shield, body;   // 0..255
    unsigned short weapon_def, weapon2_def; // 0xFFFF none
    short rounds_loaded, rounds_reserve;
    unsigned char heat, age;
    signed char grenades[4];
    unsigned short vehicle_def;
    signed char seat;
    unsigned char team;
    short kills;
};
struct s_rec_world {              // type 2: ten times a second, followed by `count` others
    unsigned char type;
    unsigned char count;
    short pad;
    long tick;
};
struct s_rec_other {
    unsigned char abs;
    unsigned char state;          // 1 enemy, 2 in sight, 4 in a vehicle, 8 crouched, 16 firing, 32 zoomed, 64 a bot
    short pos[3];                 // 1/50 world unit
    signed char yaw, pitch;       // 128 steps a half turn
    unsigned char shield, body;
    unsigned short weapon_def;
    short kills;
};
struct s_rec_event {              // type 3
    unsigned char type;
    unsigned char kind;           // 1 spawned, 2 died (a: who by), 3 hurt (a: who by, amount: 255 = a full bar)
    signed char a;
    unsigned char amount;
    long tick;
    real_point3d pos;
};
struct s_rec_weapon {             // type 4: what a weapon number in this file stands for, from its tag
    unsigned char type;
    unsigned char zoom_levels;
    unsigned char melee_only;
    unsigned char pad;
    unsigned short def;
    short magazine_rounds;        // a full magazine (0: a weapon without one)
    short magazine_total;         // the most it carries
    short multiplayer_type;
    float rounds_per_second;      // first barrel, at full rate
    float zoom_max, autoaim_angle, autoaim_range, autoaim_falloff, magnetism_range, deviation_angle;
};
#pragma pack(pop)

static const unsigned long k_rec_magic = 0x43455242ul; // "BREC"
static const unsigned short k_rec_version = 1;
#define BOT_REC_BUFFER (512 * 1024)
#define BOT_REC_FLUSH_BYTES (384 * 1024)
#define BOT_REC_FLUSH_TICKS 1800

struct s_bot_recorder {
    bool active;                  // a match is being recorded
    bool can_share;               // Full permission held continuously since recording began
    unsigned consent_epoch;
    unsigned record_key[2];
    long next_marker_tick;
    long last_tick;
    long chunk_tick;              // when this chunk began
    s_rec_header header;
    unsigned long used;           // bytes of records in the buffer
    unsigned short weapons[64];   // already described in this chunk
    int weapon_count;
    long self_unit;
    float last_shield, last_body;
    bool alive;
    long files, bytes_written;
    bool failed;
};
static s_bot_recorder g_rec;
static unsigned char g_rec_buffer[sizeof(s_rec_header) + BOT_REC_BUFFER];

static void rec_put(const void *record, unsigned int size)
{
    if (g_rec.failed) return;
    if (size <= BOT_REC_BUFFER - g_rec.used) {
        memcpy(g_rec_buffer + sizeof(s_rec_header) + g_rec.used, record, size);
        g_rec.used += size;
    } else {
        // Some records have a variable tail. Losing even one write can make the rest ambiguous.
        g_rec.failed = true;
        PD_ADD(PM_RECORD_DROPS, 1);
        PD_EVENT(PD_CAPTURE, 9, g_rec.used, size, BOT_REC_BUFFER);
    }
}

static void rec_flush(void)
{
    if (!g_rec.active || g_rec.used == 0)
        return;
    // A broken base chain can never be uploaded. Keep the explicit trainer's local
    // recording limit independent of the maximum accepted by the Live worker.
    if (!g_rec.failed && g_rec.files >= 64 && !bot_trainer_enabled()) {
        g_rec.failed = true;
        PD_ADD(PM_RECORD_DROPS, 1);
        PD_EVENT(PD_CAPTURE, 10, g_rec.files, g_rec.used, 64);
    }
    if (g_rec.failed) {
        g_rec.used = 0;
        return;
    }
    g_rec.header.bytes = g_rec.used;
    memcpy(g_rec_buffer, &g_rec.header, sizeof(g_rec.header));
    char name[96];
    csnzprintf(name, sizeof(name), "bot_training/m%ld_%08lx_%03d.rec", g_rec.header.map_id,
        (unsigned long)g_rec.header.started, (int)g_rec.header.chunk);
    // Not flushed: this runs on the game's thread in the middle of a match, and a flush froze some machines for
    // 50-100 ms every minute. The upload checks every chunk, and a match cut short is never uploaded.
    unsigned int status = port_storage_data_write_unflushed(name, g_rec_buffer,
        (unsigned int)(sizeof(s_rec_header) + g_rec.used));
    if (status == 0) {
        g_rec.files++;
        g_rec.bytes_written += (long)g_rec.used;
        ++g_rec.header.chunk;
    } else {
        g_rec.failed = true;
        PD_ADD(PM_RECORD_DROPS, 1);
        PD_EVENT(PD_CAPTURE, 11, g_rec.header.chunk, status, g_rec.used);
        char line[160];
        csnzprintf(line, sizeof(line), "mp-bots: play recorder: could not write %s (error %u)\n", name, status);
        port_write_error(line);
    }
    g_rec.used = 0;
    g_rec.weapon_count = 0;
}

#include "mp_bots_evidence.inl"
#include "mp_bots_diagnostic.inl"

void rec_incident(long tick, long slot, const char *event, long a, long b)
{
    const bool capture = slot >= 0 && slot < 16 && g_rec.active && g_rec.header.authority &&
                         tick >= g_evidence.incident_tick[slot];
    if (!capture && !port_diag_enabled()) return;
    static const char *const labels[] = {"crossfail", "navstall", "crossfalse", "stuck", "intdrop",
        "planend", "legavoid", "coachpass", "pursuit", "press", "crossblock", "noroute"};
    for (int i = 0; i < (int)(sizeof(labels) / sizeof(labels[0])); ++i) {
        if (strcmp(event, labels[i]) != 0) continue;
        if (i <= 3 || i == 11) {
            PD_ADD(PM_BOT_FAILURES, 1);
            if (capture) diag_graph_snapshot(tick, slot, i);
            PD_EVENT(PD_FAILURE, 2 + i, slot, a, b);
        }
        if (!capture) return;
        g_evidence.incident_tick[slot] = tick + 30;
        hit_evidence::record(13, tick, -1, -1, hit_evidence::incident{(int)slot, i, (int)a, (int)b});
        break;
    }
}

static void rec_end(void)
{
    if (!g_rec.active)
        return;
    bot_shots_close_all(); // shots still out when the round ended go in its last file
    rec_flush();
    // Snapshot before optional tails. A failed tail leaves an intact baseline.
    const bool complete = g_rec.files > 0 && !g_rec.failed;
    const bool evidence = rec_evidence_flush();
    const bool graph = diag_graph_flush();
    if (graph) PD_EVENT(PD_CAPTURE, 6, g_bot_diag.meta.nodes, g_bot_diag.meta.choices, g_bot_diag.meta.discarded);
    if (complete) PD_ADD(PM_RECORD_COMPLETE, 1);
    if (g_rec.failed && complete) PD_EVENT(PD_CAPTURE, 12, g_rec.files, evidence, graph);
    PD_EVENT(PD_CAPTURE, 2, g_rec.failed, g_rec.files, evidence);
    PD_EVENT(PD_QUALITY, g_evidence.counts.written, g_evidence.counts.dropped,
             g_evidence.used, g_evidence.timeline_used);
    if (!evidence && (g_evidence.used || g_evidence.timeline_used)) PD_ADD(PM_RECORD_OMISSIONS, 1);
    if (bot_log_enabled()) {
        char line[160];
        csnzprintf(line, sizeof(line), "mp-bots: play recorder: map %ld baseline %s, %ld files, %ld KB\n",
            g_rec.header.map_id, complete ? "complete" : "incomplete", g_rec.files, g_rec.bytes_written / 1024);
        bot_log(line);
    }
    if (g_rec.files > 0) {
        bool is_trainer = bot_trainer_enabled();
        int duration_sec = (int)((g_rec.last_tick - g_rec.header.first_tick) / 30);
        PD_EVENT(PD_CAPTURE, 3, port_config_bot_telemetry(), duration_sec, bot_telemetry_min_seconds());
        if (complete && g_rec.files <= 64 && g_rec.can_share &&
            g_rec.consent_epoch == port_config_bot_telemetry_epoch() &&
            port_config_bot_telemetry() >= 2 && duration_sec >= bot_telemetry_min_seconds()) {
            port_live_bot_recording_upload(g_rec.header.map_id, g_rec.header.layout, g_rec.header.engine,
                g_rec.header.started, (int)g_rec.files, duration_sec, is_trainer ? 0 : 1, (evidence ? 1 : 0) | (graph ? 2 : 0));
        } else if (!is_trainer) {
            if (g_rec.can_share) PD_ADD(PM_RECORD_OMISSIONS, 1);
            for (long i = 0; i < g_rec.files && i < 64; i++) {
                char name[96];
                csnzprintf(name, sizeof(name), "bot_training/m%ld_%08lx_%03d.rec", g_rec.header.map_id,
                    (unsigned long)g_rec.header.started, (int)i);
                port_storage_data_remove(name);
            }
        }
    }
    g_rec.active = false;
}

static unsigned short rec_weapon(long weapon_index)
{
    weapon_datum *weapon = (weapon_index != NONE)
        ? (weapon_datum *)object_try_and_get_unsafe_and_verify_type(weapon_index, _object_mask_weapon) : 0;
    if (!weapon)
        return 0xFFFF;
    long def_index = ((const object_datum *)weapon)->definition_index;
    unsigned short def = (unsigned short)(def_index & 0xFFFF);
    for (int i = 0; i < g_rec.weapon_count; i++)
        if (g_rec.weapons[i] == def)
            return def;
    if (g_rec.weapon_count < 64) {
        const weapon_definition *wd = (const weapon_definition *)tag_get(0, def_index);
        if (wd) {
            g_rec.weapons[g_rec.weapon_count++] = def;
            s_rec_weapon w;
            memset(&w, 0, sizeof(w));
            w.type = 4;
            w.zoom_levels = (unsigned char)wd->zoom_level_count;
            w.melee_only = weapon_is_melee_only(weapon_index) ? 1 : 0;
            w.def = def;
            if (wd->magazines.count() > 0) {
                w.magazine_rounds = wd->magazines[0].rounds_loaded_maximum;
                w.magazine_total = wd->magazines[0].rounds_total_maximum;
            }
            w.multiplayer_type = wd->multiplayer_weapon_type;
            if (wd->barrel_count > 0 && wd->barrels)
                w.rounds_per_second = wd->barrels[0].final_rate_of_fire;
            w.zoom_max = wd->zoom_magnification_maximum;
            w.autoaim_angle = wd->primary_autoaim_angle;
            w.autoaim_range = wd->primary_autoaim_distance;
            w.autoaim_falloff = wd->primary_autoaim_falloff_distance;
            w.magnetism_range = wd->magnetism_distance;
            w.deviation_angle = wd->deviation_angle;
            rec_put(&w, sizeof(w));
        }
    }
    return def;
}

static unsigned char rec_unit_byte(float v)
{
    return (unsigned char)(clampf(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

static long rec_held_weapon(const unit_datum *unit, int which)
{
    signed char slot = unit->unit.current_weapon_set.weapon_indices[which];
    return (slot >= 0 && slot < 4) ? unit->unit.weapon_object_indices[slot] : NONE;
}

// The shot counter's records (mp_bots_shots.inl), when a match is being recorded.
static void rec_shot_weapon(long weapon_index)
{
    if (g_rec.active)
        rec_weapon(weapon_index);
}

static void rec_shot_write(const s_rec_shot &rec)
{
    if (g_rec.active)
        rec_put(&rec, sizeof(rec));
}

static void rec_tick(const player_action *actions, unsigned long valid_mask, bool authority)
{
    // (Not a saved film being watched: that is not the player playing.)
    const bool sharing = port_config_bot_telemetry() >= 2;
    if (g_rec.active && (!sharing || g_rec.consent_epoch != port_config_bot_telemetry_epoch())) g_rec.can_share = false;
    bool want_rec = bot_trainer_enabled() || sharing;
    bool playing = want_rec && !game_is_ui_shell() && tls_game_globals()->options.game_playback == 0 &&
        game_engine_running() && game_engine_in_round() &&
        game_engine_globals && player_mapping_globals;
    long now_tick = playing ? game_time_get() : 0;
    if (!playing || (g_rec.active && now_tick < g_rec.last_tick)) {
        rec_end();
        if (!playing)
            return;
    }
    if (now_tick == g_rec.last_tick && g_rec.active)
        return;

    // The player at this machine.
    long self_handle = NONE;
    for (int u = 0; u < 4 && self_handle == NONE; u++)
        self_handle = player_mapping_globals->output_user_player_mapping[u];
    s_data_array *players = tls_player_data();
    long self_abs = self_handle & 0xFFFF;
    if (self_handle == NONE || self_abs >= 16 || !players || !players->data)
        return;
    player_datum *me = (player_datum *)datum_try_and_get_absolute(players, self_abs);
    if (!me || (me->flags & 2) != 0)
        return;

    if (!g_rec.active) {
        memset(&g_rec, 0, sizeof(g_rec));
        const c_map_variant *variant = &game_engine_globals->runtime_map_variant;
        ++g_diagnostic_epoch;
        memset(&g_evidence, 0, sizeof(g_evidence));
        g_rec.active = true;
        g_rec.can_share = sharing;
        g_rec.consent_epoch = port_config_bot_telemetry_epoch();
        diag_graph_begin(authority);
        g_rec.header.magic = k_rec_magic;
        g_rec.header.version = k_rec_version;
        g_rec.header.header_size = (unsigned short)sizeof(s_rec_header);
        g_rec.header.map_id = variant->map_id;
        g_rec.header.layout = bot_map_layout_hash(variant);
        g_rec.header.engine = game_engine_globals->game_engine_index;
        g_rec.header.started = (long)_time64(0);
        g_rec.header.team_game = game_engine_has_teams() ? 1 : 0;
        g_rec.header.authority = authority ? 1 : 0;
        g_rec.header.first_tick = now_tick;
        g_rec.header.self_abs = (unsigned char)self_abs;
        g_rec.header.sizes[0] = (unsigned char)sizeof(s_rec_self);
        g_rec.header.sizes[1] = (unsigned char)sizeof(s_rec_world);
        g_rec.header.sizes[2] = (unsigned char)sizeof(s_rec_other);
        g_rec.header.sizes[3] = (unsigned char)sizeof(s_rec_event);
        g_rec.header.sizes[4] = (unsigned char)sizeof(s_rec_weapon);
        g_rec.header.shot_size = (unsigned char)sizeof(s_rec_shot);
        g_rec.header.evidence_version = 1;
        if (port_diag_recording(g_rec.record_key, sharing, bot_trainer_enabled()))
            hit_evidence::record(19, now_tick, -1, -1, hit_evidence::recording_key{g_rec.record_key[0], g_rec.record_key[1]});
        g_rec.next_marker_tick = now_tick + 120;
        PD_ADD(PM_RECORD_ATTEMPTS, 1);
        PD_EVENT(PD_CAPTURE, 1, g_rec.header.map_id, g_rec.header.engine, authority);
        g_rec.chunk_tick = now_tick;
        g_rec.self_unit = NONE;
        if (bot_log_enabled())
            bot_log("mp-bots: play recorder: recording this match\n");
    }
    // A subsequent page must be able to prove which recording its rows belong to
    // even after the original start marker has rolled out of the bounded history.
    if (now_tick >= g_rec.next_marker_tick && !g_rec.failed &&
        (g_rec.record_key[0] || g_rec.record_key[1]) && port_diag_enabled() &&
        g_rec.consent_epoch == port_config_bot_telemetry_epoch()) {
        PD_EVENT(PD_CAPTURE, 8, g_rec.record_key[0], g_rec.record_key[1], 1);
        g_rec.next_marker_tick = now_tick + 120;
    }
    g_rec.last_tick = now_tick;

    unit_datum *my_unit = (me->unit_index != NONE)
        ? (unit_datum *)object_try_and_get_unsafe_and_verify_type(me->unit_index, _object_mask_unit) : 0;
    s_rec_event event;
    memset(&event, 0, sizeof(event));
    event.type = 3;
    event.tick = now_tick;
    event.a = -1;
    if (!my_unit) {
        if (g_rec.alive) {
            g_rec.alive = false;
            event.kind = 2;
            rec_put(&event, sizeof(event));
        }
    } else {
        real_point3d my_pos = my_unit->object.relative_position;
        if (my_unit->object.parent_object_index != NONE)
            object_get_origin(me->unit_index, &my_pos);
        float shield = my_unit->object.shield_vitality, body = my_unit->object.body_vitality;
        if (!g_rec.alive || g_rec.self_unit != me->unit_index) {
            g_rec.alive = true;
            g_rec.self_unit = me->unit_index;
            g_rec.last_shield = shield;
            g_rec.last_body = body;
            event.kind = 1;
            event.pos = my_pos;
            rec_put(&event, sizeof(event));
        }
        float lost = (shield < g_rec.last_shield ? g_rec.last_shield - shield : 0.0f) +
            (body < g_rec.last_body ? g_rec.last_body - body : 0.0f);
        if (lost > 0.02f) {
            event.kind = 3;
            event.pos = my_pos;
            event.amount = rec_unit_byte(lost * 0.5f);
            if (my_unit->object.damage_owner.damage_owner_player_index != NONE)
                event.a = (signed char)(my_unit->object.damage_owner.damage_owner_player_index & 0xF);
            rec_put(&event, sizeof(event));
        }
        g_rec.last_shield = shield;
        g_rec.last_body = body;

        bool in_vehicle = (my_unit->object.parent_object_index != NONE && my_unit->unit.parent_seat_index != NONE);
        long weapon_index = rec_held_weapon(my_unit, 0), weapon2_index = rec_held_weapon(my_unit, 1);
        weapon_datum *weapon = (weapon_index != NONE)
            ? (weapon_datum *)object_try_and_get_unsafe_and_verify_type(weapon_index, _object_mask_weapon) : 0;

        s_rec_self self;
        memset(&self, 0, sizeof(self));
        self.type = 1;
        self.tick = now_tick;
        self.pos = my_pos;
        self.vel = my_unit->object.translational_velocity;
        real_point3d feet = { my_pos.x, my_pos.y, my_pos.z + 0.3f };
        real_vector3d under = { 0.0f, 0.0f, -0.6f };
        self.state = (unsigned char)((!in_vehicle && bot_ray_solid(feet, under, me->unit_index, 0) ? 1 : 0) |
            (in_vehicle ? 2 : 0) | (my_unit->unit.crouch > 0.5f && !in_vehicle ? 4 : 0) |
            (my_unit->unit.current_zoom_level >= 0 ? 8 : 0) | (weapon2_index != NONE && weapon2_index != weapon_index ? 16 : 0) |
            (my_unit->unit.equipment_object_index != NONE ? 32 : 0));
        self.yaw = wrap_yaw(atan2f(my_unit->unit.aiming_vector.j, my_unit->unit.aiming_vector.i));
        {
            float horiz = sqrtf(my_unit->unit.aiming_vector.i * my_unit->unit.aiming_vector.i +
                my_unit->unit.aiming_vector.j * my_unit->unit.aiming_vector.j);
            self.pitch = atan2f(my_unit->unit.aiming_vector.k, horiz > 0.001f ? horiz : 0.001f);
        }
        self.primary = rec_unit_byte(my_unit->unit.primary_trigger);
        self.secondary = rec_unit_byte(my_unit->unit.secondary_trigger);
        if (actions && (valid_mask & (1ul << self_abs)) != 0) {
            // What the player asked for this tick, before the game acts on it.
            const player_action &a = actions[self_abs];
            self.action_flags = a.action_flags;
            self.yaw = a.desired_facing_angles.yaw;
            self.pitch = a.desired_facing_angles.pitch;
            self.move_x = (signed char)(clampf(a.throttle.i, -1.0f, 1.0f) * 127.0f);
            self.move_y = (signed char)(clampf(a.throttle.j, -1.0f, 1.0f) * 127.0f);
            self.primary = rec_unit_byte(a.primary_trigger);
            self.secondary = rec_unit_byte(a.secondary_trigger);
            self.flags = a.control_flags;
            self.zoom = (signed char)a.desired_zoom_level;
            self.grenade = (signed char)a.desired_grenade_index;
            if (a.action_context.interaction.object_index != NONE)
                self.state |= 64;
        } else {
            self.zoom = my_unit->unit.current_zoom_level;
            self.grenade = my_unit->unit.current_grenade_index;
        }
        self.weapon_slots[0] = my_unit->unit.current_weapon_set.weapon_indices[0];
        self.weapon_slots[1] = my_unit->unit.current_weapon_set.weapon_indices[1];
        self.shield = rec_unit_byte(shield);
        self.body = rec_unit_byte(body);
        self.weapon_def = rec_weapon(weapon_index);
        self.weapon2_def = (weapon2_index != weapon_index) ? rec_weapon(weapon2_index) : 0xFFFF;
        self.rounds_loaded = weapon ? weapon->magazines[0].rounds_loaded : 0;
        self.rounds_reserve = weapon ? weapon->magazines[0].rounds_inventory : 0;
        self.heat = weapon ? rec_unit_byte(weapon->heat) : 0;
        self.age = weapon ? rec_unit_byte(weapon->age) : 0;
        memcpy(self.grenades, my_unit->unit.grenade_counts, sizeof(self.grenades));
        self.vehicle_def = 0xFFFF;
        self.seat = -1;
        if (in_vehicle) {
            const object_datum *vehicle = (const object_datum *)object_try_and_get_unsafe_and_verify_type(
                my_unit->object.parent_object_index, _object_mask_unit);
            if (vehicle)
                self.vehicle_def = (unsigned short)(vehicle->definition_index & 0xFFFF);
            self.seat = (signed char)my_unit->unit.parent_seat_index;
        }
        self.team = (unsigned char)me->configuration.host.team_index;
        self.kills = (short)game_engine_get_player_score(self_handle);
        rec_put(&self, sizeof(self));

        // Everyone else, ten times a second.
        if ((now_tick % 3) == 0) {
            real_point3d my_eye = my_pos;
            my_eye.z += 0.52f;
            bool team_game = game_engine_has_teams();
            s_rec_other others[16];
            int count = 0;
            c_data_iterator<player_datum> it;
            it.begin(players);
            while (it.next() && count < 16) {
                player_datum *pl = it.get_datum();
                long abs_index = it.get_index() & 0xFFFF;
                if (!pl || pl == me || (pl->flags & 2) != 0 || abs_index >= 16 || pl->unit_index == NONE)
                    continue;
                unit_datum *unit = (unit_datum *)object_try_and_get_unsafe_and_verify_type(pl->unit_index, _object_mask_unit);
                if (!unit)
                    continue;
                real_point3d pos = unit->object.relative_position;
                bool riding = (unit->object.parent_object_index != NONE);
                if (riding)
                    object_get_origin(pl->unit_index, &pos);
                real_point3d eye = pos;
                eye.z += 0.52f;
                s_rec_other &o = others[count++];
                memset(&o, 0, sizeof(o));
                o.abs = (unsigned char)abs_index;
                o.state = (unsigned char)((is_enemy_player(me, pl, team_game) ? 1 : 0) |
                    (bot_has_los(my_eye, eye, me->unit_index, pl->unit_index) ? 2 : 0) | (riding ? 4 : 0) |
                    (unit->unit.crouch > 0.5f && !riding ? 8 : 0) | (unit->unit.primary_trigger > 0.1f ? 16 : 0) |
                    (unit->unit.current_zoom_level >= 0 ? 32 : 0) | (port_is_virtual_bot_player_id(&pl->player_identifier) ? 64 : 0));
                if (authority && (o.state & 64) && now_tick % 150 == (abs_index % 16) * 3) {
                    const auto &brain = g_brains[abs_index];
                    const auto &task = brain.task;
                    const auto &v = unit->object.translational_velocity;
                    hit_evidence::record(12, now_tick, -1, -1, hit_evidence::decision{
                        (short)abs_index, (short)brain.mode, (short)task.kind, (short)task.weight,
                        (short)brain.target_player_index, (short)brain.route_goal_node, (short)brain.route_from_node,
                        (short)brain.route_step_node, (short)brain.route_idx, (short)brain.route_len,
                        (short)brain.skill_tier, (short)riding, {task.pos.x, task.pos.y, task.pos.z}, {v.i, v.j, v.k}});
                }
                o.pos[0] = (short)clampf(pos.x * 50.0f, -32767.0f, 32767.0f);
                o.pos[1] = (short)clampf(pos.y * 50.0f, -32767.0f, 32767.0f);
                o.pos[2] = (short)clampf(pos.z * 50.0f, -32767.0f, 32767.0f);
                // (Where they mean to aim: on some units the settled aiming vector is never brought up to date and
                // reads as straight down the x axis for the whole match.)
                const real_vector3d &aim = unit->unit.desired_aiming_vector;
                float horiz = sqrtf(aim.i * aim.i + aim.j * aim.j);
                o.yaw = (signed char)clampf(wrap_yaw(atan2f(aim.j, aim.i)) * (127.0f / k_pi), -127.0f, 127.0f);
                o.pitch = (signed char)clampf(atan2f(aim.k, horiz > 0.001f ? horiz : 0.001f) *
                    (127.0f / k_pi), -127.0f, 127.0f);
                o.shield = rec_unit_byte(unit->object.shield_vitality);
                o.body = rec_unit_byte(unit->object.body_vitality);
                o.weapon_def = rec_weapon(rec_held_weapon(unit, 0));
                o.kills = (short)game_engine_get_player_score(it.get_index());
            }
            s_rec_world world;
            memset(&world, 0, sizeof(world));
            world.type = 2;
            world.count = (unsigned char)count;
            world.tick = now_tick;
            rec_put(&world, sizeof(world));
            rec_put(others, (unsigned int)(sizeof(s_rec_other) * count));
        }
    }

    if (g_rec.used >= BOT_REC_FLUSH_BYTES || now_tick - g_rec.chunk_tick >= BOT_REC_FLUSH_TICKS) {
        rec_flush();
        g_rec.chunk_tick = now_tick;
    }
}

// Who each bot in the match is (mp_bots_character.inl), into the recording once a minute and so into every file of
// it: two events a bot, in the place a position would be. Kind 4: a = the bot, amount = its kind + 16 x its approach
// (0 easing off, 1 as it comes, 2 leaning in), then bold, reach, patient. Kind 5: a = the bot, amount = its form
// (0..200 for -1..1), then team, objective, flank. Only the machine hosting the match has bots to describe.
static void rec_characters(bool authority)
{
    static long last_tick = -1000000;
    if (!authority || !g_rec.active)
        return;
    long now_tick = game_time_get();
    if (now_tick >= last_tick && now_tick - last_tick < 1800)
        return;
    last_tick = now_tick;
    for (int abs = 0; abs < 16; abs++) {
        const s_bot_character &c = g_char[abs];
        if (!c.set || !g_obj_players[abs].present || !g_obj_players[abs].bot || now_tick < c.last_tick ||
            now_tick - c.last_tick > 600)
            continue;
        s_rec_event event;
        memset(&event, 0, sizeof(event));
        event.type = 3;
        event.tick = now_tick;
        event.a = (signed char)abs;
        event.kind = 4;
        event.amount = (unsigned char)(c.archetype + 16 * (c.stance + 1));
        event.pos.x = c.lean.bold;
        event.pos.y = c.lean.reach;
        event.pos.z = c.lean.patient;
        rec_put(&event, sizeof(event));
        event.kind = 5;
        event.amount = (unsigned char)((c.form + 1.0f) * 100.0f);
        event.pos.x = c.lean.team;
        event.pos.y = c.lean.objective;
        event.pos.z = c.lean.flank;
        rec_put(&event, sizeof(event));
    }
}

} // namespace

// Called once a tick with every player's input for it, on the host and on a machine that joined.
extern "C" void port_bot_record_tick(const void *actions, unsigned long valid_mask, bool authority)
{
    rec_tick((const player_action *)actions, valid_mask, authority);
    bot_telemetry_tick((const player_action *)actions, valid_mask, authority);
    bot_shots_tick(authority);
    rec_characters(authority);
}

// Called by the game's damage code (objects/damage.cpp) when a player's numbered shot does damage to another
// player's body or vehicle. Counted only; the game is left as it is.
extern "C" void port_bot_shot_landed(long owner_player_index, long victim_player_index, short shot_id)
{
    bot_shot_landed(owner_player_index, victim_player_index, (unsigned short)shot_id);
    bot_char_note_hit((int)(owner_player_index & 0xFFFF), (int)(victim_player_index & 0xFFFF), game_time_get());
}

// The game's own aim assist, for a bot. Every player's shots are drawn a little toward an enemy the crosshair is
// near enough to (a few degrees, by weapon, inside the weapon's range): the game works it out for each person from
// where they are aiming and sends it along with their buttons. A bot's input had nothing there, so its shots flew
// dead straight where anyone else's would have been bent onto the target, and a bot that was aiming as well as a
// player hit a good deal less. This fills it in the way the game does for a player (player_aim_assist),
// and only ever for an enemy player: a map's own creatures, which the game counts as enemies too, are left alone.
bool aim_assist_compute(const aim_assist_parameters *query, const real_point3d *position, const real_vector3d *direction,
    long localized_physics_object_index, long ignore_object_index, e_game_team ignore_team_index, s_aim_assist_target *target);
bool aim_assist_build_query_parameters(long unit_index, c_flags<e_aim_assist_flags, unsigned char, 2> flags,
    short zoom_level, aim_assist_parameters *parameters);

// Where a unit is in the world and how it is moving, and what it is riding in (NONE: nothing).
static void bot_unit_world(long unit_index, const unit_datum *unit, real_point3d *pos, real_vector3d *vel, long *vehicle_index)
{
    *pos = unit->object.relative_position;
    *vel = unit->object.translational_velocity;
    *vehicle_index = NONE;
    if (unit->object.parent_object_index == NONE)
        return;
    object_get_origin(unit_index, pos);
    long root = object_get_ultimate_parent(unit_index);
    const object_datum *ro = (root != NONE && root != unit_index)
        ? (const object_datum *)object_try_and_get_unsafe_and_verify_type(root, 0xFFFFFFFFul) : 0;
    if (ro) {
        *vel = ro->translational_velocity;
        *vehicle_index = root;
    }
}

static void bot_aim_assist(long player_index, const player_datum *me, const real_euler_angles2d *facing, short zoom_level,
    long enemy_unit_index, s_aim_assist_targeting_result *out)
{
    aim_assist_targeting_clear(out);
    long aiming_unit = unit_get_aiming_unit_index(me->unit_index);
    if (aiming_unit == NONE || enemy_unit_index == NONE)
        return;
    c_flags<e_aim_assist_flags, unsigned char, 2> flags;
    flags.clear();
    flags.set(_aim_assist_compute_target_lead_vector_bit, true);
    aim_assist_parameters parameters;
    if (!aim_assist_build_query_parameters(aiming_unit, flags, zoom_level, &parameters))
        return;
    real_vector3d aiming;
    player_build_aiming_vector_from_facing(player_index, facing, &aiming);
    real_point3d camera;
    real_vector3d camera_forward;
    first_person_camera_deterministic(me->unit_index, &camera, &camera_forward);
    float along = ((parameters.position.x - camera.x) * aiming.i + (parameters.position.y - camera.y) * aiming.j +
        (parameters.position.z - camera.z) * aiming.k) * 0.9f;
    real_point3d aim_point = { camera.x + aiming.i * along, camera.y + aiming.j * along, camera.z + aiming.k * along };
    long source = object_accepted_local_physics_object_get(object_get_root_object(aiming_unit));
    s_aim_assist_target target;
    if (!aim_assist_compute(&parameters, &aim_point, &aiming, source, unit_ignore_object_index_get(me->unit_index),
            (e_game_team)me->configuration.host.team_index, &target))
        return;
    if (target.friendly_target || (target.primary_autoaim_level <= 0.0f && target.secondary_autoaim_level <= 0.0f))
        return;
    const unit_datum *aimed = (const unit_datum *)object_try_and_get_unsafe_and_verify_type(target.object_index, _object_mask_unit);
    if (!aimed || (target.object_index != enemy_unit_index && aimed->unit.player_index == NONE))
        return;
    out->primary_autoaim_level = target.primary_autoaim_level;
    out->secondary_autoaim_level = target.secondary_autoaim_level;
    out->object_index = target.object_index;
    out->model_target_index = target.model_target_index;
    out->player_index = aimed->unit.player_index;
}

#include "mp_bots_now.inl"
#include "mp_bots_footing.inl"
#include "mp_bots_step_seat.inl"
#include "mp_bots_step_begin.inl"
#include "mp_bots_step_look.inl"
#include "mp_bots_step_track.inl"
#include "mp_bots_step_objective.inl"
#include "mp_bots_step_survive.inl"
#include "mp_bots_step_pickup.inl"
#include "mp_bots_step_options.inl"
#include "mp_bots_step_choose.inl"
#include "mp_bots_step_decide.inl"
#include "mp_bots_step_travel.inl"
#include "mp_bots_step_route.inl"
#include "mp_bots_step_aim.inl"
#include "mp_bots_step_turn.inl"
#include "mp_bots_step_steer.inl"
#include "mp_bots_step_unstick.inl"
#include "mp_bots_step_avoid.inl"
#include "mp_bots_step_air.inl"
#include "mp_bots_step_edge.inl"
#include "mp_bots_step_act.inl"
#include "mp_bots_step_report.inl"

static bool bot_play_turn(long player_absolute_index, void *out_player_action)
{
    if (player_absolute_index < 0 || player_absolute_index >= 16 || !out_player_action)
        return false;
    player_action *action = (player_action *)out_player_action;
    player_action_clear(action);
    if (game_is_ui_shell())
        return false; // the main menu's backdrop is a map with a player in it too: nothing to play there

    s_bot_self self(player_absolute_index);
    if (!self.take())
        return false;
    // From here to the end of its turn the match is what it was a reaction ago (mp_bots_moment.inl).
    const s_bot_turn turn((int)player_absolute_index, self.now_tick);
    s_bot_now now(self, action);
    if (!now.begin())
        return now.acts;
    now.look();
    now.track();
    if (!now.objective())
        return now.acts;
    now.survive();
    now.pickup();
    now.choose();
    now.travel();
    now.route();
    now.aim();
    now.turn();
    now.steer();
    now.unstick();
    now.avoid();
    now.air();
    now.edge();
    now.act();
    now.report();
    return true;
}

// One bot's turn: what it presses this tick (called for each bot by the game that hosts the match).
extern "C" bool port_bot_ai_generate_action(long player_absolute_index, void *out_player_action)
{
    port_profile_probe bot = {};
    port_profile_step(&bot, pp_bots);
    const bool acts = bot_play_turn(player_absolute_index, out_player_action);
    if (acts && bot_sim_seed() != 0) {
        g_sim_input_sum = sum_add(g_sim_input_sum, &player_absolute_index, sizeof(player_absolute_index));
        g_sim_input_sum = sum_add(g_sim_input_sum, out_player_action, sizeof(player_action));
    }
    port_profile_step(&bot, pp_none);
    return acts;
}
