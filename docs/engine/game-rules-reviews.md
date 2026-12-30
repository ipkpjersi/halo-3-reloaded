# Match file reviews

One entry per file for 50 files about match rules, results, saves and films. [How a multiplayer match works](game-rules.md) shows how they fit together. Slayer, scoring and team rules are rated in [the Slayer reviews](slayer-reviews.md) and [the vitality reviews](vitality-reviews.md).

**Understood** means the callers, inputs, effects and limits of the described behaviour were traced in the source. It does not mean every function in the file was followed, and nothing here was run. "On PC" and "the port" mark what this port changed; everything else describes the original code as reconstructed here. Values that come from a map file were not examined.

## The rules of a multiplayer game

### The rules a match is played with

**Understood** · [`c_game_variant::copy_from_and_validate`](../../tu/blamlibxbox/game_options.cpp#L9862)

One block of data holds a complete game type: which mode it is, the options shared by all modes, and the mode's own options. Everything that brings one in from outside, such as a file, the lobby or the playlist, passes through this function, which puts each impossible value back to a default. Every setting in the options menu has a number, and two very long functions read and write a setting by that number ([`c_game_variant::set_game_engine_setting`](../../tu/blamlibxbox/game_options.cpp#L4454)). A game type's identity is calculated from its whole contents. That includes its name and author, and its date unless it is a built-in one, so a renamed copy counts as another game type. On PC, a damaged game type that arrives over the network or from a file is refused before it replaces the present one.

### Flags: taking, dropping and returning

**Understood** · [`c_ctf_engine::process_player_holding_object`](../../tu/blamlibxbox/game_engine_ctf.cpp#L426)

A capture counts when a player on foot stands in their own goal area with an enemy flag in hand. An option also asks for the team's own flag to be at home. A dropped flag goes back in two ways: a defender stands near it for the set time, and that count runs backwards when they leave, or nobody touches it until the reset time is over. It also returns when it falls out of the map. If the rules give extra time, the round does not end while a flag is carried or an enemy is close to it ([`c_ctf_engine::get_time_left_in_ticks`](../../tu/blamlibxbox/game_engine_ctf.cpp#L1655)). In the one-sided game the defending team changes every round.

### The hill

**Understood** · [`king_engine_update_scoring`](../../tu/blamlibxbox/game_engine_king.cpp#L762)

Points are given once a second for standing in the hill, with a bonus when no enemy is in it, and an option can give points for being outside. Contested means a second team is inside, or a second player without teams. Every new second is counted from the moment a player or team entered. The hill moves after a set time, in order or at random but never to the same place twice in a row. Only the host decides who is inside.

### The ball

**Understood** · [`oddball_update_ball`](../../tu/blamlibxbox/game_engine_oddball.cpp#L637)

A carrier scores once a second. Picking the ball up starts a new second, so passing it quickly between players earns nothing. A ball that nobody carries and that is away from its start goes back after a set time, unless something is holding it. A ball that falls too far is deleted and made again. A game type can ask for one to three balls. The melee kill medal and its points are given only to a player who holds the ball.

### Choosing the VIP

**Understood** · [`sanity_check_vips`](../../tu/blamlibxbox/game_engine_vip.cpp#L821)

Each team's VIP is remembered by player. This check runs on every step: when the VIP has left or changed team, the place is emptied and, where the rules say so, another player is picked at random, avoiding the last VIP if anyone else is there. The rules can also hand the role to the next player who dies. The team traits depend on the distance to the VIP, whose area of influence moves with them. If VIP zones are on, reaching one scores, and the next is chosen by time, by arrival or by a change of VIP.

### Taking a territory

**Understood** · [`update_territory`](../../tu/blamlibxbox/game_engine_territories.cpp#L1299)

Every step counts the players of each team inside each territory. With one team inside, that team's progress grows; with two players it grows a third faster, with three or more half as fast again, and further players add nothing. With two teams inside, nobody makes progress, and the progress of a team that has left falls back. Changing hands moves one point from one team to the other, so the score is the number of territories held ([`capture_territory`](../../tu/blamlibxbox/game_engine_territories.cpp#L652)). The round ends when one team holds all of them for six seconds, or when all are locked. In a one-sided game only the attackers score, and the defenders do not end the round by holding everything.

### The bomb

**Understood** · [`c_assault_engine::update_object`](../../tu/blamlibxbox/game_engine_assault.cpp#L1048)

Holding the bomb in an enemy goal area for the arming time arms it and leaves it standing there. Leaving early makes the arming count run backwards. An armed bomb cannot be picked up. Its fuse runs until it explodes, while defenders in the area count down the disarming time; if they leave, that count climbs again. The point goes to the player who planted it. The same file also holds the traits given by the three custom power-ups, which has nothing to do with Assault ([`game_get_powerup_traits`](../../tu/blamlibxbox/game_engine_assault.cpp#L763)).

### Weapons and vehicles that come back

**Understood** · [`c_candy_spawner::update`](../../tu/blamlibxbox/game_engine_candy_monitor.cpp#L258)

Two lists of 512: one of places that make objects, one of objects being watched. Each entry is looked at once a second. An object's timer starts when it has been moved and lies still, or when it is destroyed, as its map entry says; it also runs when the object is gone. It is made again when the timer is over and the map's limits for that object allow it. When fewer are left than the map asks for, the timer is skipped. A dropped weapon is deleted when nobody is within three units, nobody within eight units looks at it, and its time is over. A vehicle must also be still and empty. A vehicle whose place is blocked by a character is tried again after ten seconds.

### Teleporters

**Understood** · [`teleporter_area_update_players`](../../tu/blamlibxbox/game_engine_teleporters.cpp#L401)

A sender picks one of the free receivers on its channel at random. A player on foot leaves at the receiver with the same speed, now pointing the way the receiver faces, and the sender then rests for a set time. A teleported player or vehicle is marked, together with what it carries, so that it does not go straight back; the mark is cleared only when it is outside every teleporter. For a player that is measured with a slightly larger border. A receiver counts as blocked when there is no room for the player there. Two functions here have misleading names: [`sandbox_engine_set_player_mode`](../../tu/blamlibxbox/game_engine_teleporters.cpp#L217) and [`sandbox_engine_reassign_cameras_to_players`](../../tu/blamlibxbox/game_engine_teleporters.cpp#L150) move a player in and out of editing in Forge.

### Editing in Forge

**Understood** · [`c_sandbox_engine::update_player`](../../tu/blamlibxbox/game_engine_sandbox.cpp#L2720)

Entering edit mode swaps the player's body for a Monitor and keeps the old one for later. The object pointed at is found with a line from the player's view. Only one player can hold an object, and only the machine of the player who holds it moves it; the rest follow. An object that falls far behind the point of aim jumps there. Placing something costs its price from the map's budget and must fit the limit for its kind ([`game_engine_sandbox_update_budget_quotas`](../../tu/blamlibxbox/game_engine_sandbox.cpp#L1071)). Every change made on another machine goes to the host as a request and comes back as a change of the map.

### Choosing where a player appears

**Understood** · [`game_engine_find_best_player_respawn_object_index`](../../tu/blamlibxbox/game_engine_spawning.cpp#L166)

Collects up to 256 spawn points the player's team may use. The first spawn of a round uses the starting points together with the normal ones; if none fit, any point will do. Each gets a score from what is near it, such as enemies, teammates and objectives, and the best one with free room for a body wins. In campaign the room is not checked. The file also counts down the respawn timer, with a beep at three, two and one seconds, and hands out the starting weapons and grenades. A starting weapon the map does not know is replaced by the map's own.

### Turning an event into words, sound and medals

**Understood** · [`game_engine_events_update`](../../tu/blamlibxbox/game_engine_simulation.cpp#L344)

Modes only report what happened, such as "flag taken by this player". Each report waits 0.15 seconds in a list of 64, and two kinds wait two seconds, so that several can be put in order. For each player the game's data is searched for a response that suits who they are: the one who did it, a teammate, an enemy or everyone ([`find_event_response`](../../tu/blamlibxbox/game_engine_simulation.cpp#L437)). The response gives the text, the announcer line, the sound and the medal. The file also prepares a machine that has just become the host: it recounts teams, restores the round clock, and gives waiting players at least one second before they return.

### Shared services for the modes

**Understood** · [`game_engine_award_medal`](../../tu/blamlibxbox/game_engine_util.cpp#L438)

This function awards a medal: it adds one to the player's medal count and sends the event that shows it, if the mode allows that medal. The same file finds the special weapon a player carries, fills names and scores into message texts, and turns the number of a starting weapon into the real one. A random weapon is tried up to a hundred times until one is found that the game's data allows.

### The announcer's queue

**Understood** · [`game_engine_update_multiplayer_sound`](../../tu/blamlibxbox/game_engine_multiplayer_sounds.cpp#L184)

Up to five announcer lines wait in order, and one is played at a time. A line that has not started within five seconds is thrown away, so old news is not read out late. The same line is not queued twice for one event, apart from the respawn countdown.

### The line at the top of a multiplayer game

**Understood** · [`game_engine_hud_get_state_message`](../../tu/blamlibxbox/game_engine_display.cpp#L214)

Chooses the text that says what is going on: round over, game over, the round number, or the state of the player, such as waiting to respawn. While the game waits to start, the line is empty. The words come from the game's data. The file also draws the black fade over one player's view and formats times, places and scores.

### The order of hills, goals and zones

**Understood** · [`c_area_set_compare_by_order_index`](../../tu/blamlibxbox/game_engine_area_set.cpp#L50)

Areas of one kind are put in a fixed order: by the order number set in Forge, then by their place in the map, then by their place in the Forge map. Every machine therefore agrees which hill is next. The active area is marked on the object itself, which is how the choice reaches the other machines.

### Built-in rules in the game's data

**Understood** · [`game_engine_settings_player_traits_get_by_name`](../../tu/blamlibxbox/game_engine_group.cpp#L28)

Finds the block that holds the game types shipped with the game and the named sets of player traits they use. If the data is not loaded, callers get nothing and leave their values alone.

### Two script commands for multiplayer

**Understood** · [`game_engine_respawn_override_timers`](../../tu/blamlibxbox/game_engine_scripting.cpp#L18)

One brings back every waiting player of a team at once. The other gives an object to a team. Both work only on the host.

### Reading the game types that ship with the game

**Understood** · [`game_engine_tag_defined_variant_get_built_in_variant`](../../tu/blamlibxbox/game_engine_variant.cpp#L232)

Builds a complete game type from the game's data for a given mode and number. Several names in this function and in the data block are shifted: the list called "king" holds Assault, "vip" holds Infection and "infection" holds VIP. Follow the mode number, not the name.

### Weapon and vehicle sets

**Understood** · [`multiplayer_universal_data_get_random_weapon_definition_index`](../../tu/blamlibxbox/multiplayer_definitions.cpp#L63)

Looks up the weapons, vehicles and sets that game types refer to by number or name. A random weapon is drawn by weight, and a weapon with a weight of zero is never drawn.

### Options every mode shares

**Understood** · [`c_game_engine_base_variant::validate`](../../tu/blamlibxbox/game_engine_traits.cpp#L392)

Checks teams, rounds, respawning, social options and map options by copying them through functions that refuse values out of range. The limits are 50 lives for a player, 100 for a team and four minutes for a respawn or a penalty; anything beyond gets the default. The same file writes the results of a match into network packets ([`game_results_encode_player_data`](../../tu/blamlibxbox/game_engine_traits.cpp#L511)): only what changed is sent, for 16 players and 16 teams.

### Starting values for Capture the Flag

**Understood** · [`c_game_engine_ctf_variant::initialize`](../../tu/blamlibxbox/game_engine_ctf_traits.cpp#L286)

Without other settings a dropped flag returns after 30 seconds, and a defender needs five. Despite its name, much of this file belongs to Oddball: reading its built-in rules and sending them over the network.

### Starting values for Oddball

**Understood** · [`c_game_engine_oddball_variant::initialize`](../../tu/blamlibxbox/game_engine_oddball_traits.cpp#L81)

200 points to win, one point a second, one ball that first appears after five seconds and returns after 30. The file also reads the built-in rules of Slayer, and holds the code that sends the options shared by all modes over the network.

### Starting values for King of the Hill

**Understood** · [`c_game_engine_king_variant::initialize`](../../tu/blamlibxbox/game_engine_koth_traits.cpp#L231)

100 points to win, one point a second inside, and the hill moves every 30 seconds in a fixed order. The menu's choice is stored as a number from one to eight and turned into seconds here, from ten seconds to five minutes ([`game_engine_king_variant_get_hill_move_in_seconds`](../../tu/blamlibxbox/game_engine_koth_traits.cpp#L160)).

### Starting values for Juggernaut

**Understood** · [`c_game_engine_juggernaut_variant::initialize`](../../tu/blamlibxbox/game_engine_juggernaut_traits.cpp#L366)

15 points to win, no teams, a random first Juggernaut, one point for killing the Juggernaut or killing as one. The file also checks the rules of VIP and reads its built-in versions.

### Starting values for Assault

**Understood** · [`c_game_engine_assault_variant::initialize`](../../tu/blamlibxbox/game_engine_assault_traits.cpp#L118)

Three points to win; arming, disarming and the fuse take five seconds each, and a dropped bomb returns after 30. The file also reads the built-in rules of Juggernaut.

### Starting values for Infection

**Understood** · [`c_game_engine_infection_variant::initialize`](../../tu/blamlibxbox/game_engine_infection_traits.cpp#L115)

Two zombies at first, a point for a survivor who kills a zombie, none for infecting somebody, and safe havens that move every 30 seconds when they are switched on. 

### Starting values for VIP

**Understood** · [`c_game_engine_vip_variant::initialize`](../../tu/blamlibxbox/game_engine_vip_traits.cpp#L249)

15 points to win, a VIP in every team and no zones. All points start at zero, so the scoring of VIP comes completely from the chosen rules.

### Starting values for Territories

**Understood** · [`c_game_engine_territories_variant::initialize`](../../tu/blamlibxbox/game_engine_territories_traits.cpp#L151)

One-sided, 30 seconds to capture, and a captured territory is locked. The round is extended for as long as a territory is contested, because the extra time has no limit.

### Starting values for Forge

**Understood** · [`c_game_engine_sandbox_variant::initialize`](../../tu/blamlibxbox/game_engine_sandbox_traits.cpp#L110)

Five seconds to respawn, one round without a time limit, and everybody may edit. Everyone hears everyone, wherever they are.

## Results, saves and films

### Keeping the record of a match

**Understood** · [`game_results_update`](../../tu/blamlibxbox/game_results.cpp#L2071)

Holds one record of the match: players, teams, machines, statistics and up to 1,000 events. Each update copies the names and teams, asks the current mode for scores and places, and notes the connection quality of every machine. A statistic is kept between a smallest and a largest value ([`game_results_statistic_increment`](../../tu/blamlibxbox/game_results.cpp#L572)). When the event list is full, the oldest event is overwritten. A kill is stored with its weapon, its time and where both players stood, but only if both positions are known.

### Reporting to the statistics service

**Understood** · [`game_lsp_submit_campaign_result`](../../tu/blamlibxbox/game_lsp_statistics.cpp#L553)

Packs a finished game into the file format of the old Bungie service and hands it to the network code for sending. The campaign report holds the game's settings, the scoring of the mission and who was playing.

### When an achievement may be earned

**Understood** · [`game_conditions_allow_achievement`](../../tu/blamlibxbox/game_achievements.cpp#L54)

Nothing can be earned while a film plays. Mission achievements need the campaign, and the skull ones at least Normal difficulty. The kill achievements such as Triple Kill need a ranked match without teams, and "MVP" a ranked match with teams. "Fear the Pink Mist" and "Headshot Honcho" count in the campaign as well.

### Who may throw out a betrayer

**Understood** · [`game_grief_can_eject`](../../tu/blamlibxbox/game_grief.cpp#L82)

Counts how often a player killed teammates and marks the player when a limit from the network settings is reached. There is no vote: the betrayed player alone may throw the betrayer out. That is possible only if the game type allows it, if they have not thrown out too many people already, and if ten seconds have passed since they last chose to forgive.

### Difficulty as numbers

**Understood** · [`game_difficulty_get_team_value`](../../tu/blamlibxbox/game_globals.cpp#L79)

Every effect of difficulty, such as enemy health or accuracy, is a number looked up in the game's data. Multiplayer always uses Normal. In the campaign, allies have their own column for some values and Normal for the rest. The file also decides which body a player has: Chief, Arbiter, or one of the two co-op Elites.

### Campaign scoring

**Understood** · [`campaign_metagame_process_kill`](../../tu/blamlibxbox/campaign_metagame.cpp#L1212)

Every kill in the campaign is kept with its style, such as a headshot or a stick, and is worth points taken from the game's data. A kill by an ally in a vehicle counts for the player who drives it. Betrayals and suicides cost points. The points for each kill are multiplied by a factor for the difficulty and the skulls ([`campaign_metagame_scenario_subtotal_multiplier_get`](../../tu/blamlibxbox/campaign_metagame.cpp#L558)). The time counts once, at the end of the mission. Going back to a checkpoint counts as a death for everybody alive, so loading a checkpoint is never free.

### Checkpoints

**Understood** · [`game_state_save`](../../tu/blamlibxbox/game_state.cpp#L464)

A checkpoint is one plain copy of the whole game memory that matters: just under eight megabytes. It is copied first and written to disk afterwards, so the game stops only for the copy. A checksum in the header shows later whether the copy is intact. Two copies are kept. If the player dies five times in a row within eight seconds of a checkpoint, the older one is used ([`game_state_prepare_for_revert`](../../tu/blamlibxbox/game_state.cpp#L508)). The port also keeps a save on disk for resuming later, one for each number of players. It is left alone when it cannot be read while resuming or quitting. When going back fails during play, the mission starts again and that save is removed.

### Borrowing memory for a checkpoint

**Understood** · [`_optional_cache_try_to_allocate`](../../tu/blamlibxbox/game_state_procs.cpp#L232)

On the console there was no spare memory for a second copy of the game. This file borrows it from the graphics textures or other large buffers while the copy is made, and tells the owner when it is free again. If nobody can lend it, the caller has to do the work directly.

### The checkpoint files on disk

**Understood** · [`game_state_create_or_open_file`](../../tu/blamlibxbox/game_state_xenon.cpp#L275)

Opens two files of fixed size on the console's cache partition before the first checkpoint, so that saving never has to wait for space. Despite its name the file also has a part that is about maps: it reads the beginning of a map file, and checks that the three shared map files are the ones this map was made with.

### Playlists, votes and skill

**Understood** · [`multiplayer_game_hoppers_pick_one_entry`](../../tu/blamlibxbox/multiplayer_game_hopper.cpp#L274)

Holds the list of playlists that came from the server. From the chosen playlist it draws a map and game type by weight. Entries for more players than are present, or that need a map someone does not have, are left out. The player's skill level is the higher of two values: one from the skill rating and one from experience ([`multiplayer_game_hopper_compute_skill_level`](../../tu/blamlibxbox/multiplayer_game_hopper.cpp#L418)). It also works out how even two teams are, from 1 to 100, and gives less weight to a result when the same players meet again and again.

### Settings of the machine

**Understood** · [`global_preferences_write`](../../tu/blamlibxbox/game_preferences.cpp#L362)

Keeps the last menu choices, brightness, subtitles and language in one small file with a checksum. Changes are written only when the earlier write is finished and something really changed.

### Files the player owns

**Understood** · [`saved_game_files_write_atomic_target`](../../tu/blamlibxbox/saved_game_files.cpp#L2374)

Everything around the files a player can keep: game types, maps, films, screenshots and campaign saves. It reads and writes their titles and authors and finds a free name by adding a number up to 999. For campaign saves the port writes a new pair of files next to the old ones and swaps them at the end; the old save stays until the new one is complete. An interrupted swap is repaired at the next load ([`saved_game_files_recover_pair`](../../tu/blamlibxbox/saved_game_files.cpp#L2261)).

### Recent games kept without being asked

**Understood** · [`async_do_enumerate`](../../tu/blamlibxbox/autosave_queue.cpp#L776)

The last played game types, maps and films are kept in one folder: up to 25 of each kind, and each kind also has its own size limit. When a new one needs room, the files are listed, the ones that cannot be read are deleted, and the oldest goes. The work is done on the background thread, one file at a time, and can be stopped between two files. Part of the code that reads the list of maps also lives in this file.

### List of a player's saved items

**Understood** · [`content_catalogue_open_dlc`](../../tu/blamlibxbox/content_catalogue.cpp#L516)

Holds up to 151 items per controller by default. On PC, Expanded Save Catalogue raises the limit to 2,048 after a restart. The list is built in the background when the player signs in or the storage changes. Before a file is read, its package must be opened. This function finds the package from the path and opens it.

### Background jobs for saved items

**Understood** · [`start_content_create`](../../tu/blamlibxbox/content_catalogue_tasks.cpp#L180)

Small job objects for making, opening, closing, writing and deleting packages, and for listing them. Each one starts a system call that finishes later, and then marks the item as open, closed or damaged. Items are listed in two passes, first the player's own and then the other kind.

### One saved item

**Understood** · [`content_item_create`](../../tu/blamlibxbox/content_item.cpp#L113)

A package on the storage device with a title and a kind. Creating one checks the space left for that kind first. If the details of an item cannot be read, it is marked as damaged and its display name is used in place of them, so it can still be shown and deleted.

### Choosing where to save

**Understood** · [`c_storage_device::storage_device_selection_succeeded`](../../tu/blamlibxbox/c_storage_device.cpp#L103)

Handles the player's choice of hard drive or memory unit. If the device answers with its kind, size and name, the list of saved items is read again from it. Maps from outside the game's own map folder, such as downloaded ones, that failed to load before get a new chance, because the new device may hold them.

### Recording and playing films

**Understood** · [`saved_film_manager_write_simulation_update`](../../tu/blamlibxbox/saved_film.cpp#L2241)

A film does not hold pictures. It holds the starting state of the game and then every update the simulation received, tick by tick. Playing it means running the game again with the same inputs, so a film only plays in a version that computes the same results ([`saved_film_determinism_version_compatible`](../../tu/blamlibxbox/saved_film.cpp#L1487)). To jump back in a multiplayer film, up to 16 full copies of the game are kept while watching ([`saved_film_history_notify_initial_gamestate_loaded`](../../tu/blamlibxbox/saved_film.cpp#L1709)). If writing fails, recording stops and the game goes on.

### Jumping to a moment in a film

**Understood** · [`saved_film_manager_perform_revert`](../../tu/blamlibxbox/saved_film_snippet.cpp#L155)

To reach a given moment the film loads the nearest copy before it and then runs forward at two or three times the speed until it arrives. The same steps are used for making a clip: go to the start, put the cameras back, and record.

### Controls while watching a film

**Understood** · [`c_saved_film_director::update`](../../tu/blamlibxbox/saved_film_director.cpp#L43)

Reads the controller for the film: pause, faster playback with the trigger, jump back or forward, and the menu. The speed rises faster the further the trigger is pressed. While the film is still running to a target moment, camera changes are not blended.
