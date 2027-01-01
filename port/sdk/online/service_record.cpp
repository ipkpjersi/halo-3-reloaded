// port/sdk/online/service_record.cpp: the Local Match History's game side (service_record.h). Once a frame it
// looks at the game's final results; when a multiplayer game has just been finalized, it copies the signed-in players'
// numbers (statistics, medals, weapons), everyone's line of the carnage report and the game's own weapon names into a
// port_service_record_game and hands it to the host side, which writes the files. Each game is recorded once: the
// results stay finalized until the next game starts, so the last one recorded is remembered by its id. It runs in the
// postgame, while the map is still loaded: the color table comes from it.
#include "cseries/cseries.h"
#include "cseries/crt_xdk.h"
#include "game/game_results_finalized.h"
#include "game/game_engine_base_variant.h"
#include "game/game_variant.h"
#include "game/player_configuration.h"
#include "interface/custom_map_image_types.h"
#include "main/levels.h"
#include "main/levels_globals.h"
#include "cseries/async_helpers.h"
#include "math/real_math_types.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "interface/user_interface_shared_globals.h"
#include "objects/damage_reporting.h"
#include "text/text_group.h"
#include "service_record.h"
#include "mp_bots.h"
#include <string.h>

extern "C" bool gui_custom_bitmap_widget_get_map_filename(e_custom_map_image_type type, int map_id,
    c_static_string<256> *path);

extern "C" {
PORT_MS_ABI int port_profile_signed_in(unsigned int user_index);
PORT_MS_ABI int port_profile_user_owns_xuid(unsigned int user_index, unsigned long long xuid);
PORT_MS_ABI int port_config_service_record(void);
}

namespace {

port_service_record_game g_record;                // the game being recorded (large: kept off the stack)
unsigned long long g_last_recorded = 0;           // the id of the last game recorded
bool g_last_recorded_valid = false;
bool g_refreshed = false;                         // port_service_record_refresh has run

// UTF-16 to UTF-8, at most `count` units, into `out` (always terminated).
void copy_utf8(char *out, unsigned int size, const wchar_t *text, unsigned int count)
{
    unsigned int used = 0;
    for (unsigned int i = 0; text && i < count && text[i]; i++) {
        unsigned int c = (unsigned short)text[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < count && (unsigned short)text[i + 1] >= 0xdc00 &&
            (unsigned short)text[i + 1] < 0xe000) {
            c = 0x10000 + ((c - 0xd800) << 10) + ((unsigned short)text[i + 1] - 0xdc00);
            i++;
        } else if (c >= 0xd800 && c < 0xe000) {
            c = '?';
        }
        unsigned char bytes[4];
        unsigned int length;
        if (c < 0x80) {
            bytes[0] = (unsigned char)c;
            length = 1;
        } else if (c < 0x800) {
            bytes[0] = (unsigned char)(0xc0 | (c >> 6));
            bytes[1] = (unsigned char)(0x80 | (c & 0x3f));
            length = 2;
        } else if (c < 0x10000) {
            bytes[0] = (unsigned char)(0xe0 | (c >> 12));
            bytes[1] = (unsigned char)(0x80 | ((c >> 6) & 0x3f));
            bytes[2] = (unsigned char)(0x80 | (c & 0x3f));
            length = 3;
        } else {
            bytes[0] = (unsigned char)(0xf0 | (c >> 18));
            bytes[1] = (unsigned char)(0x80 | ((c >> 12) & 0x3f));
            bytes[2] = (unsigned char)(0x80 | ((c >> 6) & 0x3f));
            bytes[3] = (unsigned char)(0x80 | (c & 0x3f));
            length = 4;
        }
        if (used + length >= size)
            break;
        memcpy(out + used, bytes, length);
        used += length;
    }
    out[used] = 0;
}

// A statistic's value: the high 15 bits of its halfword (bit 0 is its flag).
int statistic_value(const s_integer_statistic &statistic)
{
    return statistic.packed >> 1;
}

// Whether `xuid` is one of the players signed in on this PC.
bool xuid_is_local(unsigned long long xuid)
{
    if (!xuid)
        return false;
    for (unsigned int user = 0; user < 4; user++)
        if (port_profile_signed_in(user) && port_profile_user_owns_xuid(user, xuid))
            return true;
    return false;
}

// The same results again (the id, else a hash of the numbers when the game gave it no id).
unsigned long long results_key(const c_game_results *results)
{
    if (results->unique_id)
        return results->unique_id;
    unsigned long long hash = 1469598103934665603ull;
    const unsigned char *bytes = (const unsigned char *)&results->statistics;
    for (unsigned int i = 0; i < sizeof(results->statistics); i++)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash ^ (unsigned long long)(unsigned long)results->map_id;
}

// A player color index as 0xRRGGBB from the map's color table; -1 for none.
int player_color(long index)
{
    if (index < 0)
        return -1;
    real_rgb_color color;
    player_profile_get_rgb_color(&color, index);
    const float channels[3] = { color.red, color.green, color.blue };
    int rgb = 0;
    for (int i = 0; i < 3; i++) {
        float value = channels[i] < 0.0f ? 0.0f : channels[i] > 1.0f ? 1.0f : channels[i];
        rgb = (rgb << 8) | (int)(value * 255.0f + 0.5f);
    }
    return rgb;
}

// The game's own name of each weapon or vehicle, as the carnage report shows it; "" when the text is not loaded.
void copy_weapon_names(port_service_record_game *game)
{
    const s_user_interface_shared_globals *shared = user_interface_shared_tag_globals_try_and_get();
    for (long i = 0; i < PORT_SERVICE_RECORD_WEAPONS; i++) {
        game->weapon_names[i][0] = 0;
        if (!shared || shared->ui_damage_reporting_list.index == -1)
            continue;
        c_static_wchar_string<1024> name;
        name.m_string[0] = 0;
        if (string_list_get_interface_string(shared->ui_damage_reporting_list.index, g_damage_reporting_type_string_list[i], &name))
            copy_utf8(game->weapon_names[i], PORT_SERVICE_RECORD_TEXT, name.m_string, 1024);
    }
}

void record(const c_game_results *results)
{
    port_service_record_game *game = &g_record;
    memset(game, 0, sizeof(*game));
    game->unique_id = results->unique_id;
    game->time = (unsigned long long)_time64(0);
    // The results name the map variant ("MLG Guardian 8"); the map's own name ("Guardian") comes from its level.
    copy_utf8(game->map_variant, sizeof(game->map_variant), (const wchar_t *)results->map_name, 32);
    s_level_datum level;
    if (levels_try_and_get_by_map_id(g_level_globals.multiplayer_levels, (int)results->map_id, &level))
        copy_utf8(game->map, sizeof(game->map), level.name, 32);
    if (!game->map[0])
        memcpy(game->map, game->map_variant, sizeof(game->map));
    // The map as it comes has no variant name of its own: one named for its map alone, or with a number ("Rat's Nest
    // 001", as the matchmaking archives' are), is not kept.
    const size_t map_length = strlen(game->map);
    if (map_length && !strncmp(game->map_variant, game->map, map_length)) {
        const char *rest = game->map_variant + map_length;
        if (*rest == ' ')
            rest++;
        while (*rest >= '0' && *rest <= '9')
            rest++;
        if (!*rest)
            game->map_variant[0] = 0;
    }
    game->map_id = (int)results->map_id;
    game->engine = (int)results->game_variant.get_game_engine_index();
    game->teams = results->teams_enabled ? 1 : 0;
    copy_utf8(game->gametype, sizeof(game->gametype), results->game_variant.get_active_variant()->get_name(), 16);
    // A matchmade game has its hopper (game_results.cpp sets the identifier NONE for every other game): only its
    // playlist and ranked flag are kept, so a Custom Game counts as one whatever else its results say.
    game->matchmaking = results->hopper_identifier != (unsigned short)NONE ? 1 : 0;
    if (game->matchmaking) {
        copy_utf8(game->playlist, sizeof(game->playlist), (const wchar_t *)results->hopper_name, 32);
        game->ranked = results->hopper_ranked ? 1 : 0;
    }
    c_static_string<256> image;
    image.m_string[0] = 0;
    if (gui_custom_bitmap_widget_get_map_filename(_custom_map_image_type_small, (int)results->map_id, &image)) {
        strncpy(game->map_image, image.m_string, sizeof(game->map_image) - 1);
        game->map_image[sizeof(game->map_image) - 1] = 0;
    }
    // The game's own clock (game_results.cpp): Unix seconds when it started (start_time, set once the game starts) and
    // finished (finish_time, after finished); left at 0 when either is missing or makes no sense.
    long started = results->started ? results->start_time : 0;
    long finished = results->finished ? results->finish_time : 0;
    if (started > 0 && finished >= started && finished - started < 6 * 3600)
        game->seconds = (int)(finished - started);
    for (int team = 0; team < 16; team++) {
        game->team_scores[team] = results->teams.team[team].exists ? results->teams.team[team].score : -1;
        game->team_standings[team] = results->teams.team[team].exists ? results->teams.team[team].standing : -1;
    }

    for (int i = 0; i < PORT_SERVICE_RECORD_PLAYERS; i++) {
        const s_game_results_player_data &player = results->players[i];
        if (!player.exists)
            continue;
        const s_game_results_player_statistics &statistics = results->statistics.player[i];
        const unsigned long long xuid = player.configuration.client.xuid;
        const bool local = xuid_is_local(xuid);
        port_service_record_roster &line = game->roster[game->roster_count++];
        copy_utf8(line.name, sizeof(line.name), player.configuration.host.name, 16);
        line.team = game->teams ? (int)player.configuration.host.team_index : -1;
        line.standing = player.standing;
        line.score = player.score;
        line.kills = statistic_value(statistics.game_statistics[_game_results_statistic_kills]);
        line.deaths = statistic_value(statistics.game_statistics[_game_results_statistic_deaths]);
        line.assists = statistic_value(statistics.game_statistics[_game_results_statistic_assists]);
        line.bot = port_is_virtual_bot_xuid(xuid) ? 1 : 0;
        line.difficulty = line.bot ? port_bot_difficulty_of_xuid(xuid) : 0;
        line.local = local ? 1 : 0;
        if (!local || line.bot || game->local_count >= PORT_SERVICE_RECORD_LOCAL)
            continue;
        port_service_record_player &me = game->local[game->local_count++];
        me.xuid = xuid;
        memcpy(me.name, line.name, sizeof(me.name));
        const s_player_appearance &appearance = player.configuration.client.appearance;
        copy_utf8(me.service_tag, sizeof(me.service_tag), appearance.service_tag, 4);
        me.emblem_foreground = appearance.emblem_info.foreground_emblem_index;
        me.emblem_background = appearance.emblem_info.background_emblem_index;
        me.emblem_flags = appearance.emblem_info.emblem_info_flags;
        me.emblem_colors[0] = player_color(appearance.emblem_info.primary_color_index);
        me.emblem_colors[1] = player_color(appearance.emblem_info.secondary_color_index);
        me.emblem_colors[2] = player_color(appearance.emblem_info.background_color_index);
        me.armor_colors[0] = player_color(appearance.change_color_index[0]);
        me.armor_colors[1] = player_color(appearance.change_color_index[1]);
        me.team = line.team;
        me.standing = line.standing;
        me.score = line.score;
        for (int s = 0; s < PORT_SERVICE_RECORD_STATISTICS; s++)
            me.statistics[s] = statistic_value(statistics.game_statistics[s]);
        for (int m = 0; m < PORT_SERVICE_RECORD_MEDALS; m++)
            me.medals[m] = statistic_value(statistics.medals[m]);
        for (int w = 0; w < PORT_SERVICE_RECORD_WEAPONS; w++)
            for (int v = 0; v < 5; v++)
                me.weapons[w][v] = statistics.damage_statistics[w].valid ?
                    statistic_value(statistics.damage_statistics[w].statistics[v]) : 0;
    }
    if (!game->local_count)
        return; // nobody of this PC played (a film, or watching): nothing to add to their record
    copy_weapon_names(game);
    port_service_record_save(game);
}

} // namespace

extern "C" void port_service_record_tick(void)
{
    if (!port_config_service_record())
        return; // off (the default): Halo 3 as it was
    if (!g_refreshed) { // the totals ready (made again after an update that changed them) and the page current
        g_refreshed = true;
        port_service_record_refresh();
    }
    const c_game_results *results = game_results_get_final_results();
    if (!results || results->aborted)
        return;
    const e_game_engine_type engine = (e_game_engine_type)results->game_variant.get_game_engine_index();
    if (engine <= _game_engine_type_none || engine >= k_number_of_game_engine_types)
        return; // not a multiplayer game
    const unsigned long long key = results_key(results);
    if (g_last_recorded_valid && key == g_last_recorded)
        return;
    g_last_recorded = key;
    g_last_recorded_valid = true;
    record(results);
}
