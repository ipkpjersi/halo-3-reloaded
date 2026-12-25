// port/sdk/online/playlists.h: lobby playlists. Halo 3's matchmaking playlists picked the game type and map of each
// game for the players; this brings that to the Custom Games lobby a player hosts, so a playlist can be played against
// the lobby's bots, offline. With Settings > Gameplay / HUD > Lobby Playlists on ([network] lobby_playlists in
// halo3.ini, HALO3_LOBBY_PLAYLISTS), a playlist's key (F5, F6, ...) in the lobby picks a game of it: a game type and a
// map, set as the lobby's game variant and map variant, and named in a notice. After each game the next one is picked
// when the lobby comes back; the stop key (F7) ends the playlist. The bots and every other lobby setting are left as
// they are. Each game a playlist picked names the playlist in its results, as matchmaking did (and whether it is
// ranked), for the Service Record.
//
// The playlists are <data>/playlists.ini (written with the default ones when there is none; its comments describe it),
// read again at each key press. Names come from a playlist folder of the Halo 3 matchmaking archives
// (Gametypes/<name>/<package> and Maps/<name>/<package>, Xbox 360 STFS packages) or from the player's saved game types
// and map variants (<data>/content). playlists.cpp is the game side (the lobby, the keys, the variants);
// playlists_files.c the host side (the file, the packages).
//
// Only ints and chars cross: alike in both ABIs.
#ifndef PORT_ONLINE_PLAYLISTS_H
#define PORT_ONLINE_PLAYLISTS_H

#include "../runtime/port_abi.h"

#define PORT_PLAYLIST_NAME 64                // UTF-8 bytes, the terminator included
#define PORT_PLAYLIST_GAME_VARIANT 0x3bcu    // sizeof(s_blffile_game_variant)
#define PORT_PLAYLIST_MAP_VARIANT 0xe1f0u    // sizeof(s_blffile_map_variant)

typedef struct port_playlist_info {
    char name[PORT_PLAYLIST_NAME];
    int key;    // its F key (1..12), 0 for a playlist only mixed into others
    int ranked; // 1: its games count as Ranked
} port_playlist_info;

// A game of a playlist: its two variants as their files hold them, ready for s_blffile_*::copy_to_and_validate (the
// map variant in the native byte order; the game variant in either).
typedef struct port_playlist_pick {
    char gametype[PORT_PLAYLIST_NAME]; // as playlists.ini names them
    char map[PORT_PLAYLIST_NAME];
    unsigned char game_variant[PORT_PLAYLIST_GAME_VARIANT];
    unsigned char map_variant[PORT_PLAYLIST_MAP_VARIANT];
} port_playlist_pick;

#ifdef __cplusplus
extern "C" {
#endif
// Host side (playlists_files.c). Off the hot path: called on a key press and once after each game.
// Reads playlists.ini again. Returns how many playlists it has.
PORT_MS_ABI int port_playlists_load(void);
// Playlist `index` (0 .. count-1). Returns 1, or 0 for no such playlist.
PORT_MS_ABI int port_playlists_info(int index, port_playlist_info *info);
// The F key that stops a playlist (1..12), 0 for none.
PORT_MS_ABI int port_playlists_stop_key(void);
// Picks a game of playlist `index` (the game type by its share, then one of its maps; not the last pair again when
// there is another) and loads both variants. `seed` varies the pick. Returns 1, or 0 when nothing could be loaded
// (logged).
PORT_MS_ABI int port_playlists_pick(int index, unsigned int seed, port_playlist_pick *pick);

// Game side (playlists.cpp): from the session's idle, every frame, for each session.
void port_playlist_session_idle(void *network_session);
#ifdef __cplusplus
}
#endif

#endif
