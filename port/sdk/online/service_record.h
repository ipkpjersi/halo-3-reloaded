// port/sdk/online/service_record.h: the Local Match History. Halo 3 sent the carnage report of every multiplayer game
// to Bungie.net, whose service record added it up; this keeps every game's record on this PC, with or without a
// connection (rank, EXP and skill are left to Halo 3 Online's Records). Once a frame (port_service_record_tick, from
// the main loop) service_record.cpp watches for a finished multiplayer game (the game's own final results, the numbers
// the carnage report shows) and copies the signed-in players' lines of it into a port_service_record_game, which
// service_record_files.c adds to the record in <data>/service-record: a file per game under games/, each map's picture
// under maps/ (taken once from the map's own thumbnail), the running totals and the game list under data/, and
// index.html, the record to open in a browser, laid out like Bungie.net's Career Stats. Recording a game takes as long
// however many came before it, and the page loads the totals and only the part of the game list it shows.
//
// Off unless Settings > Gameplay / HUD > Local Match History is on ([network] service_record in halo3.ini,
// HALO3_SERVICE_RECORD).
//
// Ranked and Social: only a matchmade game (its results have a hopper) is Ranked (its playlist was ranked) or Social.
// Every other game is a Custom Game, whatever else its results say; the page counts Custom Games as Social unless told
// not to.
//
// Only ints, 64-bit ints and chars cross: alike in both ABIs.
#ifndef PORT_ONLINE_SERVICE_RECORD_H
#define PORT_ONLINE_SERVICE_RECORD_H

#include "../runtime/port_abi.h"

#define PORT_SERVICE_RECORD_STATISTICS 51 // e_game_results_statistic
#define PORT_SERVICE_RECORD_MEDALS 58     // s_game_results_player_statistics::medals
#define PORT_SERVICE_RECORD_WEAPONS 61    // e_damage_reporting_type
#define PORT_SERVICE_RECORD_PLAYERS 16
#define PORT_SERVICE_RECORD_LOCAL 4       // signed-in players of this PC
#define PORT_SERVICE_RECORD_TEXT 64       // UTF-8 bytes, the terminator included

// Everyone in the game, for its carnage report.
typedef struct port_service_record_roster {
    char name[PORT_SERVICE_RECORD_TEXT];
    int team;     // -1 in a free-for-all
    int standing; // 0 first
    int score;
    int kills, deaths, assists;
    int bot;      // 1: one of the host's bots
    int difficulty; // a bot's Bot Difficulty in this game, 1 easy .. 5 mythic; 0: Auto, not known here, or a person
    int local;    // 1: a signed-in player of this PC
} port_service_record_roster;

// A signed-in player of this PC: everything the game counted for them.
typedef struct port_service_record_player {
    unsigned long long xuid;
    char name[PORT_SERVICE_RECORD_TEXT];
    char service_tag[16];
    // The emblem (its foreground and background numbers and flags) and its colors and the armor's, as 0xRRGGBB from
    // the game's own color table; -1 for a color not set.
    int emblem_foreground, emblem_background, emblem_flags;
    int emblem_colors[3]; // primary, secondary, background
    int armor_colors[2];  // primary, secondary
    int team;
    int standing;
    int score;
    int statistics[PORT_SERVICE_RECORD_STATISTICS];
    int medals[PORT_SERVICE_RECORD_MEDALS];
    // per weapon or vehicle (e_damage_reporting_type): kills, deaths, betrayals, suicides, headshots
    int weapons[PORT_SERVICE_RECORD_WEAPONS][5];
} port_service_record_player;

typedef struct port_service_record_game {
    unsigned long long unique_id;
    unsigned long long time;   // Unix seconds when it was recorded (the game's own clock, _time64)
    char map[PORT_SERVICE_RECORD_TEXT];         // the map's name ("The Pit")
    char map_variant[PORT_SERVICE_RECORD_TEXT]; // the map variant's ("MLG Pit 8"), "" for the map as it comes
    char gametype[PORT_SERVICE_RECORD_TEXT];    // the game variant's ("MLG TS 8")
    char playlist[PORT_SERVICE_RECORD_TEXT];    // the matchmaking playlist's, "" for Custom Games
    char map_image[256];   // the map's thumbnail as the game names it ("d:\maps\images\m_guardian_sm.blf"), "" none
    int matchmaking;       // 1: matchmade (its results have a hopper); 0: a Custom Game
    int ranked;            // 1: the playlist was ranked (matchmade games only)
    int map_id;
    int engine;            // e_game_engine_type
    int teams;             // 1: a team game
    int seconds;           // how long it lasted, 0 when unknown
    int team_scores[16];   // -1 for a team not in the game
    int team_standings[16];
    int roster_count;
    port_service_record_roster roster[PORT_SERVICE_RECORD_PLAYERS];
    int local_count;
    port_service_record_player local[PORT_SERVICE_RECORD_LOCAL];
    char weapon_names[PORT_SERVICE_RECORD_WEAPONS][PORT_SERVICE_RECORD_TEXT]; // the game's own names, "" unknown
} port_service_record_game;

#ifdef __cplusplus
extern "C" {
#endif
// Adds the game to the record (host C, service_record_files.c). Off the hot path: called once when a game ends.
PORT_MS_ABI void port_service_record_save(const port_service_record_game *game);
// Once, the first frame the record is on: loads the totals, or makes them again from the games when they are missing
// or of an older layout, and writes index.html when it changed (host C).
PORT_MS_ABI void port_service_record_refresh(void);
// Once a frame from the main loop (service_record.cpp): records each multiplayer game once when it ends.
void port_service_record_tick(void);
#ifdef __cplusplus
}
#endif

#endif
