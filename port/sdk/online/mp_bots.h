// port/sdk/online/mp_bots.h: Native host-simulated multiplayer bots, named like players.
// C-linkage interface called from tu/networkinglibxbox/ and port/sdk/online/mp_bots.cpp.
#ifndef PORT_ONLINE_MP_BOTS_H
#define PORT_ONLINE_MP_BOTS_H

#ifdef __cplusplus
extern "C" {
#endif

// Virtual bot identity checks (usable on both host and remote clients).
bool port_is_virtual_bot_address(const void *secure_address);
bool port_is_virtual_bot_machine_id(const void *machine_identifier);
bool port_is_virtual_bot_player_id(const void *player_identifier);
bool port_is_virtual_bot_xuid(unsigned __int64 xuid);
// The Bot Difficulty the bot with this xuid played the game at, for the Local Match History: 1 easy .. 5 mythic
// (with Mixed, what it drew); 0 for Auto, a bot this PC does not run, or anyone who is not a bot.
int port_bot_difficulty_of_xuid(unsigned __int64 xuid);
// The gamertag the lobby or the match names `xuid` with (people and bots), UTF-8 into out; false when neither does.
bool port_session_player_gamertag(unsigned __int64 xuid, char *out, unsigned int size);

// Session helpers (called from tu/networkinglibxbox/).
bool port_session_has_virtual_bots(const void *network_session);
void port_bots_session_idle(void *network_session);
void port_bots_make_room_for_join(void *network_session, long incoming_players);
// The host is leaving the session: its bots leave with it (a bot can't take over as host).
void port_bots_host_leaving(void *network_session);
// Peers in the squad session that are real machines (everyone but bots).
long port_squad_session_human_peer_count(void);

// Matchmaking backfill hooks.
bool port_bots_matchmaking_fill_pending(void *group_session);
void port_bots_matchmaking_find_update(void *group_session, void *squad_session, long elapsed_ms);
void port_bots_matchmaking_assemble_update(void *group_session, long elapsed_ms);

// In-game simulation tick (authority only): fills a player_action for a native bot player.
bool port_bot_ai_generate_action(long player_absolute_index, void *out_player_action);

// True in a bot simulation run (HALO3_BOT_SIM=1, see port/tools/botsim): the bot AI then drives every player,
// the host's own included.
bool port_bot_sim_enabled(void);
// Once a frame from the main loop: in a simulation run, opens the Custom Games lobby from the main menu and
// starts a match whenever the lobby is ready, so matches run back to back with nobody at the controls.
void port_bot_sim_director_tick(void);
// The dice a match starts with: `rolled`, or the fixed ones of a seeded simulation (HALO3_BOT_SIM_SEED).
unsigned long port_bot_sim_match_seed(unsigned long rolled);

#ifdef __cplusplus
}
#endif

#endif // PORT_ONLINE_MP_BOTS_H
