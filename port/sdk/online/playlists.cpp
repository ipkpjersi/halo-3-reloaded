// port/sdk/online/playlists.cpp: lobby playlists' game side (playlists.h). From the squad session's idle, every frame:
// in the Custom Games lobby this PC hosts, a playlist's key picks a game of it and sets it as the lobby's game variant
// and map variant (as choosing them in the lobby does); the stop key ends the playlist. Once a game the playlist picked
// is under way its results name the playlist (as a matchmaking game's do: hopper_name and hopper_ranked, its hopper
// left NONE so nothing takes it for a matchmade game), and when the lobby comes back the next game is picked. Leaving
// Custom Games ends the playlist. Keys pressed anywhere else are not kept for later.
#include "cseries/cseries.h"
#include "cseries/crt_xdk.h"
#include "game/game_results.h"
#include "game/game_results_storage_types.h"
#include "game/game_variant.h"
#include "game/map_variant.h"
#include "saved_games/saved_game_variant_file_types.h"
#include "interface/gui_game_mode_types.h"
#include "interface/user_interface_session.h"
#include "main/levels.h"
#include "main/levels_globals.h"
#include "networking/session/network_session_types.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session.h"
#include "../xam/guide_ingame.h"
#include "playlists.h"
#include <string.h>

extern "C" {
PORT_MS_ABI unsigned int port_input_function_presses(int number);
PORT_MS_ABI int port_config_lobby_playlists(void);
PORT_MS_ABI void port_write_error(const char *text);
}

typedef char playlists_game_variant_size[sizeof(s_blffile_game_variant) == PORT_PLAYLIST_GAME_VARIANT ? 1 : -1];
typedef char playlists_map_variant_size[sizeof(s_blffile_map_variant) == PORT_PLAYLIST_MAP_VARIANT ? 1 : -1];

namespace {

const unsigned long k_settle_ms = 1500; // the lobby back for this long before the next game is picked

char g_active[PORT_PLAYLIST_NAME];      // the playlist being played, "" for none
int g_active_ranked = 0;
bool g_game_picked = false;             // the game under way is the playlist's
bool g_pick_pending = false;            // pick the next game when the lobby is back
unsigned long g_idle_since = 0;         // when the lobby came back
e_network_session_mode g_last_mode = _network_session_mode_none;
unsigned int g_presses[13];
unsigned long g_presses_time = 0;
unsigned int g_seed = 0;
port_playlist_pick g_pick;              // large: kept off the stack
s_blffile_game_variant g_game_file;
s_blffile_map_variant g_map_file;
c_game_variant g_game_variant;
c_map_variant g_map_variant;

void log_line(const char *a, const char *b, const char *c)
{
    char line[320];
    unsigned int n = 0;
    const char *parts[4] = { "playlists: ", a, b, c };
    for (int p = 0; p < 4; p++)
        for (const char *s = parts[p]; s && *s && n < sizeof(line) - 2; s++)
            line[n++] = *s;
    line[n++] = '\n';
    line[n] = 0;
    port_write_error(line);
}

// UTF-16 to UTF-8, at most `count` units.
void copy_utf8(char *out, unsigned int size, const wchar_t *text, unsigned int count)
{
    unsigned int used = 0;
    for (unsigned int i = 0; text && i < count && text[i]; i++) {
        unsigned int c = (unsigned short)text[i];
        if (c >= 0xd800 && c < 0xe000)
            c = '?';
        unsigned char bytes[3];
        unsigned int length;
        if (c < 0x80) {
            bytes[0] = (unsigned char)c;
            length = 1;
        } else if (c < 0x800) {
            bytes[0] = (unsigned char)(0xc0 | (c >> 6));
            bytes[1] = (unsigned char)(0x80 | (c & 0x3f));
            length = 2;
        } else {
            bytes[0] = (unsigned char)(0xe0 | (c >> 12));
            bytes[1] = (unsigned char)(0x80 | ((c >> 6) & 0x3f));
            bytes[2] = (unsigned char)(0x80 | (c & 0x3f));
            length = 3;
        }
        if (used + length >= size)
            break;
        memcpy(out + used, bytes, length);
        used += length;
    }
    out[used] = 0;
}

// The name a picked map goes by: its variant's, but a variant named for its map ("Rat's Nest 001", as the matchmaking
// archives' are) by the map's.
void map_name(char *out, unsigned int size, const c_map_variant &variant)
{
    copy_utf8(out, size, variant.m_metadata.name, 16);
    s_datum level;
    char base[PORT_PLAYLIST_NAME];
    if (!levels_try_and_get_datum(g_level_globals.multiplayer_levels, (int)variant.m_map_id, &level))
        return;
    copy_utf8(base, sizeof(base), level.display_name, 32);
    const unsigned int length = (unsigned int)strlen(base);
    if (!length || strncmp(out, base, length))
        return;
    const char *rest = out + length;
    if (*rest == ' ')
        rest++;
    while (*rest >= '0' && *rest <= '9')
        rest++;
    if (!*rest)
        memcpy(out, base, length + 1);
}

void key_name(char out[8], int key)
{
    out[0] = 'F';
    if (key >= 10) {
        out[1] = '1';
        out[2] = (char)('0' + key - 10);
        out[3] = 0;
    } else {
        out[1] = (char)('0' + key);
        out[2] = 0;
    }
}

// The F keys pressed since the last frame, as bits 1..12. After a pause (no squad session for a while) the counts
// start over, so a press from then is not taken now.
unsigned int take_presses()
{
    const unsigned long now = GetTickCount();
    const bool fresh = g_presses_time != 0 && now - g_presses_time < 1000;
    g_presses_time = now | 1;
    unsigned int pressed = 0;
    for (int key = 1; key <= 12; key++) {
        const unsigned int count = port_input_function_presses(key);
        if (fresh && count != g_presses[key])
            pressed |= 1u << key;
        g_presses[key] = count;
    }
    return pressed;
}

// The playlist named `name` in the file as it is now (read again), -1 for none.
int find_playlist(const char *name, port_playlist_info *info)
{
    const int count = port_playlists_load();
    for (int i = 0; i < count; i++)
        if (port_playlists_info(i, info) && !strcmp(info->name, name))
            return i;
    return -1;
}

void stop(bool notice)
{
    if (g_active[0] && notice) {
        guide_toast_post(GUIDE_TOAST_NOTICE, g_active, "Playlist stopped", "", "");
        log_line(g_active, " stopped", 0);
    }
    g_active[0] = 0;
    g_game_picked = false;
    g_pick_pending = false;
}

// Picks a game of playlist `index` and sets it in the lobby. A pick whose variants do not load or whose map is not
// installed is passed over for another.
bool apply(int index, const port_playlist_info &info)
{
    for (int attempt = 0; attempt < 8; attempt++) {
        g_seed = g_seed * 1664525u + 1013904223u + (unsigned int)_time64(0) + (unsigned int)GetTickCount();
        if (!port_playlists_pick(index, g_seed, &g_pick))
            break;
        memcpy(&g_game_file, g_pick.game_variant, sizeof(g_game_file));
        memcpy(&g_map_file, g_pick.map_variant, sizeof(g_map_file));
        bool game_valid = false, map_valid = false;
        if (!g_game_file.copy_to_and_validate(&g_game_variant, &game_valid) || !game_valid) {
            log_line("game type not valid: ", g_pick.gametype, 0);
            continue;
        }
        if (!g_map_file.copy_to_and_validate(&g_map_variant, &map_valid) || !map_valid) {
            log_line("map variant not valid: ", g_pick.map, 0);
            continue;
        }
        if (!user_interface_squad_set_map_variant(&g_map_variant, false)) {
            log_line("map not installed: ", g_pick.map, 0);
            continue;
        }
        if (!user_interface_squad_set_game_variant(&g_game_variant, false)) {
            log_line("game type not set: ", g_pick.gametype, 0);
            continue;
        }
        char gametype[PORT_PLAYLIST_NAME], map[PORT_PLAYLIST_NAME], text[PORT_PLAYLIST_NAME * 2 + 8], hint[64];
        copy_utf8(gametype, sizeof(gametype), g_game_variant.get_name(), 16);
        map_name(map, sizeof(map), g_map_variant);
        if (!gametype[0])
            memcpy(gametype, g_pick.gametype, sizeof(gametype));
        if (!map[0])
            memcpy(map, g_pick.map, sizeof(map));
        unsigned int n = 0;
        for (const char *parts[3] = { gametype, " on ", map }, **part = parts; part < parts + 3; part++)
            for (const char *s = *part; *s && n + 1 < sizeof(text); s++)
                text[n++] = *s;
        text[n] = 0;
        char again[8], stop_key[8];
        key_name(again, info.key);
        const int stop_number = port_playlists_stop_key();
        key_name(stop_key, stop_number);
        n = 0;
        const char *hint_parts[5] = { again, ": another game", stop_number ? "    " : "", stop_number ? stop_key : "",
            stop_number ? ": stop playlist" : "" };
        for (int p = 0; p < (info.key ? 5 : 0); p++)
            for (const char *s = hint_parts[p]; *s && n + 1 < sizeof(hint); s++)
                hint[n++] = *s;
        hint[n] = 0;
        guide_toast_post(GUIDE_TOAST_NOTICE, info.name, text, "", hint);
        log_line(info.name, ": ", text);
        return true;
    }
    guide_toast_post(GUIDE_TOAST_NOTICE, info.name, "No game could be picked", "", "See halo3.log and playlists.ini");
    log_line(info.name, ": no game could be picked", 0);
    return false;
}

void start(int index, const port_playlist_info &info)
{
    strncpy(g_active, info.name, sizeof(g_active) - 1);
    g_active[sizeof(g_active) - 1] = 0;
    g_active_ranked = info.ranked;
    g_pick_pending = false;
    if (!apply(index, info))
        stop(false);
}

// While the playlist's game is under way: its results name the playlist (once they are set up for the new map).
void name_results()
{
    c_game_results *results = &g_current_game_results;
    if (!results->initialized || results->finalized || results->hopper_name[0])
        return;
    wchar_t name[32];
    unsigned int n = 0;
    for (const unsigned char *s = (const unsigned char *)g_active; *s && n < 31; s++)
        name[n++] = *s < 0x80 ? (wchar_t)*s : L'?';
    name[n] = 0;
    memcpy(results->hopper_name, name, (n + 1) * sizeof(name[0]));
    results->hopper_ranked = g_active_ranked != 0;
}

} // namespace

extern "C" void port_playlist_session_idle(void *network_session)
{
    if (!network_session)
        return;
    c_network_session *session = (c_network_session *)network_session;
    if (session->m_session_type != _network_session_type_squad)
        return;
    const unsigned int pressed = take_presses();
    if (!port_config_lobby_playlists()) {
        stop(false);
        return;
    }
    if (!session->is_host() || !session->established())
        return;
    c_network_session_parameters *params = session->get_session_parameters();
    if (!params || !params->m_parameters.session_mode.get_allowed() || !params->m_parameters.ui_game_mode.get_allowed())
        return; // a lobby in transition
    const e_network_session_mode mode = params->m_parameters.session_mode.get();
    const e_gui_game_mode *ui_mode = params->m_parameters.ui_game_mode.get();
    const bool custom_games = ui_mode && *ui_mode == _gui_game_mode_multiplayer;
    const e_network_session_mode last_mode = g_last_mode;
    g_last_mode = mode;

    if (!custom_games) {
        stop(false); // left Custom Games
        return;
    }
    if (mode == _network_session_mode_in_game && g_active[0] && !g_game_picked) {
        g_game_picked = true; // the playlist's game is under way
        g_pick_pending = true;
    }
    if (g_game_picked && mode >= _network_session_mode_setup && mode <= _network_session_mode_post_game)
        name_results();
    if (mode != _network_session_mode_idle)
        return;

    // The lobby.
    const unsigned long now = GetTickCount();
    if (last_mode != _network_session_mode_idle)
        g_idle_since = now;
    g_game_picked = false;
    if (pressed) {
        port_playlists_load(); // as the file is now
        const int stop_key = port_playlists_stop_key();
        if (stop_key && (pressed & (1u << stop_key))) {
            stop(true);
            return;
        }
        port_playlist_info info;
        for (int i = 0; port_playlists_info(i, &info); i++)
            if (info.key && (pressed & (1u << info.key))) {
                start(i, info);
                return;
            }
    }
    if (g_active[0] && g_pick_pending && now - g_idle_since >= k_settle_ms) {
        g_pick_pending = false;
        port_playlist_info info;
        const int index = find_playlist(g_active, &info);
        if (index < 0) {
            log_line(g_active, " is no longer in playlists.ini", 0);
            stop(true);
            return;
        }
        g_active_ranked = info.ranked;
        if (!apply(index, info))
            stop(false);
    }
}
