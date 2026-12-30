# How the PC version works

This project has two halves. The first is the original engine from 2007, in `tu/`. The second is everything that lets it run on a PC: 674 added files, and changes inside 407 of the 1,099 original source files and 320 of the headers they share. This page explains the second half as a whole. Look up a single file in the reviews that each section names, in [the list of changed source files](pc-changes.md) or in [the list of changed headers](pc-header-changes.md).

## The short version

1. The engine still believes it runs on an Xbox 360. It asks the console for memory, files, pictures, sound and players, and the port answers.
2. The rules of the game were kept. Damage, movement and scoring come from the original code, 30 steps per second.
3. Between two steps the port draws extra pictures, by blending. That is why the game looks smooth at a high frame rate without playing differently.
4. The game's maps, sounds and videos are not part of the project. They come from the player's own disc, and are converted on the player's PC.
5. Matches run on the players' own machines, as in 2007. The project's server only introduces players to each other and keeps the records.

## Where to look

| Question | Page |
| --- | --- |
| How does it get installed and updated? | [Launchers, installers and small tools](pc-launcher-reviews.md) |
| What happens before the menu appears? | [Start-up and map conversion](pc-startup-and-maps-reviews.md) |
| Where do saves, maps and memory go? | [Files, saves and system](pc-files-and-saves-reviews.md) |
| How does a picture get to the screen? | [The graphics device and Direct3D](pc-direct3d-reviews.md), [the shared renderer and Vulkan](pc-renderer-reviews.md), [shaders, textures and picture effects](pc-shaders-and-picture-reviews.md) |
| How do sound, videos and voice work? | [Sound, video and voice](pc-sound-and-video-reviews.md) |
| How do mouse, keyboard and controllers work? | [Controls and window](pc-controls-and-window-reviews.md) |
| Where do settings, profiles and the Guide come from? | [Menus, settings and the Guide](pc-menus-and-guide-reviews.md) |
| How do players find each other? | [Online play on the player's PC](pc-online-reviews.md), [the project's server](pc-server-reviews.md) |
| How do bots work? | [Multiplayer bots](pc-multiplayer-bots-reviews.md), [their maps and movement](pc-bot-maps-reviews.md), [campaign bots](pc-campaign-bots-reviews.md) |
| What are all the small headers for? | [Console kit stand-ins](pc-console-kit-reviews.md), [shared headers the port adds](pc-shared-headers-reviews.md) |

## From the icon to the first match

1. The player starts the launcher and not the game. The first time, it asks for the player's own disc image or an unpacked folder. It only reads from it.
2. Small tools unpack the disc, turn the console program into a form the port can read, and translate the drawing programs. The results are built under temporary names and swapped in together, so a failure leaves the old ones in place.
3. The launcher starts the game and tells it which folders, player and version to use.
4. The game installs its crash handler, reads the settings and starts its recorder. Only then does it call the original main function.
5. The player is signed in. The menu asks its usual console questions, and the port answers them.
6. When a map loads, all its numbers are turned around. The console wrote them with the largest part first, and PCs need the smallest part first. Models and textures follow when they are first needed.

## From a button to the picture

1. The window collects keys, clicks and mouse movement. Another part reads the controllers. Both end up as one state of the controller for player one, except that the mouse turns the view directly.
2. The original engine takes one step. It moves everything, works out hits and decides what is to be drawn.
3. For each picture, the port takes the last two steps and blends them on a copy. The real state of the game is not touched.
4. The engine gives its drawing orders to what it thinks is the console's graphics chip ([`D3DDevice_Swap`](../../port/sdk/d3d/null_device.cpp#L3624)). That stand-in passes them to one shared renderer.
5. The shared renderer knows the habits of the console's chip and repeats them. It gives simple jobs to Vulkan, Direct3D 12 or Direct3D 11. Left to choose, it tries them in that order, once, when the game starts.
6. The Guide and small messages are drawn over the finished picture.

Sound takes its own way. One worker unpacks, changes and mixes all voices in steps of about five thousandths of a second. The sound device sets the pace.

## Playing together

1. A PC signs in to the server with a key saved on that machine, and tells it every 15 seconds that it is still there.
2. A host registers its lobby. Others find it by searching, by an invite or by a code.
3. The PCs then talk directly to each other. If their routers do not allow that, a relay carries the traffic.
4. In multiplayer, the host decides what happened and the others predict it, as on the console. In a campaign, every PC normally does the same steps and waits for the others. That is why sorting and arithmetic have to give the same result on Windows, Linux and macOS.
5. After a match, the PCs send the results. The server counts a match once and works out rank and skill.
6. Without the server, the campaign, split screen and System Link still work.

## Where the bots fit in

A bot is a player whose controller is moved by a program. The host's PC runs that program. All the rest is done by the original engine, so the other PCs and saved films see an ordinary player. In multiplayer, a bot sees the match with a delay as long as its own reaction time. It knows an enemy only by sight, by sound, from the motion tracker or from a team mate.

Multiplayer maps contain nothing about where one can walk. The port works that out from the shape of the level and the limits of a player's jump. Campaign maps do contain it, for the Covenant, and campaign bots use the same information.

## What differs with no setting changed

The aim is that everything new is a setting that is off at first. These are the exceptions. The full list is in [the changes](pc-changes.md), under "Different".

- The picture has the size and speed of the player's screen. The console drew 1152x640 dots, 30 times a second.
- Objects are drawn from twice as far away, and shadows have twice the resolution. A view can hold twice as many objects and see-through parts. Split screen keeps full quality. With two players it fills the width of a wide screen, and the display has even margins.
- Mouse and keyboard work, with a modern layout.
- Four people can play the campaign on one machine, where the console took two.
- Every checkpoint of a campaign played on one PC is saved in the background, with a save for each number of players. The console saved only when a lone player chose Save and Quit.
- Bots fill empty places in matchmaking, and the search accepts wider differences in rank while few people are playing.
- Down on the D-pad lowers the weapon.
- The message for a kill after one's own death appears after a shorter time.
- The Marketplace entry leads to the Blam Network, a community service.
- In an online game, a PC may be silent for at least ten seconds before it is dropped. Characters and vehicles are updated at least every 0.2 seconds, and on the console every 0.8.
- The Bungie.net mark stands beside every person, and never beside a bot. The list of playlists shows how many people are in each.

## Names that mislead

- `null_device.cpp` is not an empty stand-in. It is the graphics device that the game uses.
- `vulkan_device.cpp` is the shared renderer for all three graphics systems, and not only for Vulkan.
- `xlive_offline.cpp` also answers when the player is online.
- `mp_bots_*.inl` are not files of their own. They are parts of `mp_bots.cpp`, included by it.

## Things that look wrong and are not changed yet

These were found while reading. None was tried in the running game, and none was changed.

What a player could notice:

- On the Mac, the launcher writes a limit of 30 pictures per second before the first start. So the game never takes the speed of the screen there.
- With Direct3D 11 or 12, the game is meant to close with a message after the graphics card was lost. The check only looks at Vulkan ([`port_vk_present`](../../port/sdk/d3d/vulkan_device.cpp#L10602)), so the picture would stay frozen.
- Several graphics settings do nothing with some graphics systems, and the menu does not say so. Edge smoothing and traced reflections need Vulkan and a fairly recent graphics card. Direct3D 11 has none of the added effects.
- "Reset to defaults" changes a chosen "summary" for match recordings back to "auto", which can share more.
- A Forge map that was dropped into the shared folder comes back after it is deleted in the game.
- When Player 2 signs in from the first player's Guide and the name is taken, the page shows the first player's name.
- Campaign bots check that no player is in the way of a shot or a grenade, but not that no marine is.
- Bots judge some pieces of equipment by the number of enemies near a spot. That number includes enemies they have not seen.
- On Windows, a silent update brings back a desktop shortcut that was deleted.
- Three or more people who play from one home within a few minutes can be taken for the machines of a bot server ([`g_bot_cluster_ip_count`](../../tu/networkinglibxbox/network_session.cpp#L109)). Their names are then remembered as bots, and nothing removes them again.
- In a free-for-all, bots do not keep track of when weapons come back.

What a developer should know:

- On Apple chips, an instruction that should keep memory in order between processor cores ([`__lwsync`](../../port/sdk/include/ppcintrinsics.h#L87)) only holds back the compiler. The same instruction written in another way does it properly. More than 50 engine files use the first one, so rare timing faults are possible there.
- The game's own crash report would list wrong addresses on 64-bit Windows. The port's crash handler steps in before it, so this matters only if somebody wants that report back.
- A dead sound device on the Mac is never reported, so the sound could stay stuck.
- On the Mac, the watchdog that looks for hangs watches the window's thread and not the game's.
- Bad links inside a map stop the loading only when somebody asks for statistics, and the game does not.
- Joining and leaving of campaign bots is timed in pictures and not in seconds.
- The shared renderer keeps one sample per dot. The console's menus use four.
- Two lists for the bots, learned jumps and ways of steering, are read by test tools only.
- When the server is stopped, the last second of changes to File Share can be lost.
- Many comments refer to `port/GAME-CHANGES.md`, which is not in the repository.
- About 2,700 changed lines in 105 original files carry no mark for the build. The console's version of those files can no longer match the original.

## Evidence limits

All of this comes from reading the source. It says what the code does, and not how it feels in play or how fast it is. A second reader checked the notes against the source. Where something matters, read the linked code again before changing it.
