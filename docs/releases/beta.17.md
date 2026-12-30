# Halo 3 Reloaded v1.0.0-beta.17

You can now host a rotation of Custom Games, set the bots to Mythic and look back through every carnage report afterwards. Text chat works in the lobby and in game. We've also added two experimental renderers and a way to save a performance report for an entire match.

Behind the scenes, we've restored thousands of original engine names.

## Custom Games

### Lobby playlists

Turn on **Settings > Gameplay / HUD > Lobby Playlists**. When you host a Custom Games lobby, a **Playlist** row appears above **Start Game**.

- Press **A** on the row to cycle through **Social Slayer**, **Rumble Pit**, **Social Skirmish**, **MLG**, **Social** and **MLG FFA**. Social mixes all three Social playlists.
- Press **F2** or click the **left stick** to pick another map and game type. The lobby picks the next game automatically when you return from a match. Choose **Off** to stop the rotation.
- Your bots and other lobby settings stay in place. You can play offline, and the matches still count as Custom Games.
- The game creates `playlists.ini` in your Halo 3 data folder the first time you use the row. Edit it to mix playlists, add your own variants or point to an archived Halo 3 matchmaking playlist. The default playlists skip maps you don't have installed.

### Bot difficulty

Open **Edit Game Options > Bot Difficulty** in a Custom Games lobby you host, or change it under **Settings > Gameplay / HUD**.

- **Auto** keeps each bot's own ability level. This is the default and the setting matchmaking always uses.
- **Easy**, **Normal**, **Heroic**, **Legendary** and **Mythic** set the difficulty for every bot. Mythic goes a step above Legendary. Difficulty affects aim and how quickly bots react to movement.
- **Mixed** gives each bot a level from Easy to Legendary at the start of each match.

## Text chat and the scoreboard

Both options start off. You'll find them under **Settings > Gameplay / HUD**.

- **Text Chat** lets you type to other players who have chat enabled. Press **T** for everyone or **Y** for your team. You can rebind both under **Keyboard & Mouse**. Existing bindings take priority if those keys are already in use.
- **Text Chat Size** offers Small, Normal, Large and Extra Large. Messages remain visible alongside the scoreboard and while you're waiting to respawn.
- **Host on Scoreboard** shows the host's gamertag alongside the round information. There's no host label in saved films or solo campaign.

## Local Match History

Turn on **Settings > Gameplay / HUD > Local Match History** to keep a record of multiplayer games you finish while signed in on this PC. It works offline, on private servers and on Halo 3 Online.

Open `service-record/index.html` in your Halo 3 data folder with a browser. The player list shows the server alongside each gamertag, so you can tell same-name profiles apart. Refresh the page after a game to see the latest results.

- **Career Stats** shows kills, deaths, assists and K/D. Filter by map or game type, check your favourite weapons under **Tool of Destruction**, or open the **Medal Chest**.
- **Matchmaking History** and **Custom Game History** list your games newest first. Select a game to see its carnage report, including the bots who played.
- Clear **Count Custom Games as Social** to keep Custom Games out of your Social totals. Your online rank, EXP and skill stay on [Halo 3 Online Records](https://haloreloaded.net/records).

## Multiplayer bots and matchmaking

- Bots can start backing around a corner before their shields break. They finish moving into cover, check the view from behind the corner and crouch behind low walls.
- In Slayer, bots can favour popular patrol spots and anticipate where a player might go after breaking line of sight. This prediction needs a sighting, fades after two seconds and expires after four. Sound or radar alone can't trigger it. Routes bots have already seen in the current match take priority.
- The first set of patrol and route data comes from 538 recorded matches. It covers **41 combinations of layout and team setting across 15 maps**. A map variant needs an exact match, and free-for-all and team games use separate data. Other layouts keep their existing behaviour.
- The roster has grown from **150 to 1,000 persistent bot profiles**. The original 150 keep their identities and records. In mixed-skill lobbies, matchmaking looks for opponents suited to individual players, starting at both ends of the skill range. Unrated players use the lobby average.
- Added support for a **Lone Wolves bot league**. When enabled, the service schedules 1,250 six-player Slayer games a day, with five to ten appearances per bot. The bots play in the game engine, separately from player matches. The server counts each final scoreboard once towards the bots' wins, EXP and ratings.
- Fixed a case where ending a Custom Game without scoring could roll back ranked wins and EXP earned in an earlier match.

## Ultrawide split-screen

Under **Settings > Gameplay / HUD**, you can now change the split-screen layout and HUD shapes independently. Both keep Halo 3's original look by default. Thanks to **tankermech** for [#43](https://github.com/madebyjordan/halo-3-reloaded/issues/43).

- **Split-Screen Layout** starts on **Stacked**. Choose **Side by Side** for two full-height views. On a 5120×1440 display, each player gets a 2560×1440 view. With three players, player 1 takes the left half and players 2 and 3 share the right half, one above the other.
- **Auto** uses Side by Side at 21:9 or wider and Stacked on narrower displays. Four players keep the original grid.
- Set **Split-Screen HUD Shapes** to **Natural** to keep crosshairs round and HUD elements in proportion. In wide views, the HUD sits in the centre at 16:9 while the game still fills the view. Choose **Original** to stretch the HUD across each view.
- At the original **1152×640** resolution, switching to Side by Side may need a restart or a resolution change.

## Graphics, menus and controllers

- **Split-screen** no longer leaves other players' views frozen when the last player on screen has active camouflage.
- **Linux** now detects controllers connected after the game starts.
- **Quit** sits below **Theater** on the main menu, restoring the spacing of the original menu items.
- Added experimental **OpenGL** on Windows and Linux and **Direct3D 10** on Windows for older graphics cards. In the Windows launcher, open **Display > Renderer**. **Auto** still tries Vulkan first. Allow time for shader setup the first time you switch.
- Updated the listed minimum requirements to Windows Vista SP2 (64-bit) and Vulkan 1.2 on Linux. We still recommend Vulkan 1.3.
- Vulkan and Direct3D 11 can draw the main menu scene in one pass. Vulkan also does less work when scaling up ambient occlusion.
- Direct3D 10 and 11 now upload only the vertices and shader values a draw needs. Fixed a frame pacing issue that could add a delay on these renderers and OpenGL.
- Direct3D 12 can now copy the depth information used by planar reflections. Both Direct3D 12 and Vulkan skip unnecessary texture colour conversions.
- Grouped GPU readbacks across renderers to reduce stalls when stepping into water.

## Performance reports and privacy

If a match stutters, you can now finish the game and get a report from the lobby. Press **F1** or **Start**, then open **Settings > Display**.

- **Copy Last Match Summary** copies the key timings to your clipboard. **Save Last Match Report** writes `performance-match.txt`. The last recorded multiplayer match survives a restart. Save it before you finish another recorded match.
- **Copy Last 30 Seconds** and **Save Last 30 Seconds** still work in menus and other modes. The shorter report saves separately as `performance.txt`.
- **Performance Profiling** records CPU and GPU timings, the slowest frames, time spent waiting, bot activity and particle counts. It works with the overlay hidden. On beta it defaults to on when Game Diagnostics is enabled. You can turn it off separately if it affects your frame rate.
- The frame graph now sits clear of the HUD and menu headings. CPU usage includes all game threads.

**Detailed performance reports stay on your PC until you share them.** Beta builds also share game diagnostics and full bot training recordings by default. Under **Settings > Privacy**, set both **Game Diagnostics** and **Bot Training Telemetry** to **Off** to stop automatic sharing. Your choices carry across updates. Both default to off on stable builds.

## Engine restoration and symbols

### Recovering the original names

A function name can change how you read a whole piece of code. For example, one check labelled `game_is_cooperative` actually asks whether the game is playing back a film. Another labelled `simulation_starting_up` checks whether a game is in progress. Both now say what they do.

We replaced roughly **2,600** provisional function names across the restoration passes. Here's how much of each group in the naming audit now uses Bungie's original names.

| Engine symbols | Original names identified |
| --- | ---: |
| Functions | 95.7% |
| Structures | 73.6% |
| Fields within structures | 75.7% |
| Named values in enums | 92.1% |

These figures measure naming coverage in the audited engine code. They exclude PC additions, Havok and system formats. They don't measure how much of the game has been tested or how closely it matches the original executable.

- Gave all **3,088 built-in text labels** across nine sets one shared list of names and IDs. Menus that use the same label now refer to it by the same name.
- Replaced thousands of unexplained numbers and flag combinations with named values. The number of places using a named value rose from **49,444 to 83,926**.
- Restored names for mission script commands, orders that scripts can give AI, player actions, network settings, weapon flags, rendering surfaces and function parameters.
- Documented what each AI behaviour remembers between decisions. Restored field names for squad behaviour, network messages, player controls, animation and saved games.
- Consolidated duplicate definitions for the scoreboard, first-person weapons, lightmaps, sound, films and explosions. Capture the Flag and Assault now share the same underlying data layout as in the original game.
- Updated the Xbox 360 code paths, PC menus, tests and tools to use the corrected names. The naming changes leave gameplay rules and balance alone.

### Engine fixes

- Fixed a 64-bit PC issue where the game could check a neighbouring object's list of map resources and skip loading something the current object needed ahead of time.
- Fixed a visibility check that could reuse the previous query's view count when checking lights and sounds.
- Restored the AI's checks for missing squad emitters, blocking obstacles and vehicle boarding seats.
- Corrected bot connection ratings so a bot won't be the preferred host.
- Restored a shared seed for cosmetic randomness and the original sequence when closing a map. Corrected five memory pool cleanup functions that cleared another pool's pointer.

### Mapping the engine

We added or updated **89 files** in the engine documentation. The guide follows a Battle Rifle burst from packet delivery through cover and shield damage, explains how enemies choose a target and traces how the game handles physics, vehicles, sound, graphics, films and networking.

- The function inventory identified **29,569 possible function definitions** in **1,099 original source files**. The guide distinguishes code referenced in the notes from the **437 functions** observed running in the documented offline tests, including the Battle Rifle packet replay.
- The PC port survey covers **674 added files**, changes in **406 original source files** and **320 shared headers**. It explains how the port handles input, graphics, saves, online play, bots and the server.
- Expanded offline checks for Battle Rifle bursts and co-op control after dismounting or reusing a character slot. Added checks for profile recovery on Linux, achievement ownership, download limits and server shutdown.

### For contributors and server operators

- The development launcher can start the game with the player selected in Halo Reloaded. The build tools reuse the existing build image when its recipe is unchanged.
- The Windows bot league monitor shows daily match progress separately from bot participation. Its leaderboard distinguishes provisional offline results from the server's standings.

## Known issue

Bots can time out trying to use the lift on **Blackout**, sometimes making several attempts. If you see this, please include the map variant, game type and a clip showing the bot's approach to the lift.

## Before you play

- Back up your campaign saves before switching versions. **Do not resume a beta checkpoint in v0.20.4.** The older version can restart the mission and overwrite your progress.
- To update, select **Beta** in [Halo Reloaded](https://github.com/madebyjordan/halo-reloaded-launcher/releases/tag/halo-reloaded) and check for updates.
- Please report problems on [Discord](https://discord.gg/DdydM9xSZB). Include your platform, renderer, map and what was happening. Keep sign-in files and profile codes private.

## Thanks

- @tankermech fixed split-screen freezes with active camouflage ([#41](https://github.com/madebyjordan/halo-3-reloaded/pull/41)) and controller detection on Linux ([#42](https://github.com/madebyjordan/halo-3-reloaded/pull/42)), and added ultrawide layouts and natural HUD shapes ([#43](https://github.com/madebyjordan/halo-3-reloaded/issues/43)).
- @ipkpjersi added Local Match History ([#44](https://github.com/madebyjordan/halo-3-reloaded/pull/44)), bot difficulty ([#46](https://github.com/madebyjordan/halo-3-reloaded/pull/46)) and lobby playlists ([#47](https://github.com/madebyjordan/halo-3-reloaded/pull/47)).
- @EAZYBLACK added text chat, the host display and new rendering options ([#48](https://github.com/madebyjordan/halo-3-reloaded/pull/48)).

The [Halo 2 source reconstruction](https://github.com/OpenCommunityEdition/halo2) by [@killzone64](https://github.com/killzone64), [@cybersecurity](https://github.com/cybersecurity) and [@bnunu](https://github.com/bnunu) helped us identify many of the original engine names. We used it as a reference only. No code from that project is included.
