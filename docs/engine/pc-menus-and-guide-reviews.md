# Reviews of the menu, settings, Guide and profile files

What the player sees around the game: the PC settings, the mouse in menus, the in-game Guide, profiles, and the smoothing of motion between game steps.

These notes cover files this project added; the original engine is described on [its own pages](README.md). "The console" is the Xbox 360 and "the port" is this PC version. The notes come from reading the source. They were not made by running the game or measuring it.

## Settings and what is set at the start

### Reading, checking and saving the player's settings file

**Understood** · [`port_config_init`](../../port/sdk/runtime/port_config.c#L1303), [`port_setting`](../../port/sdk/runtime/port_config.h#L38)

Every PC setting lives in one table, [`k_settings`](../../port/sdk/runtime/port_config.c#L107). It holds the name, the default and the allowed values. The player's choices are kept in a plain text file, `halo3.ini`.

A value can come from three places. A launch option (a variable that starts with `HALO3_`) wins over everything and locks the matching menu row. Then comes the file, then the built-in default. A bad value or an unknown name is reported with its line number and ignored, so one typing mistake never stops the game.

If there is a `halo3.ini` next to the game, or the maps are there, the whole setup counts as portable and stays in that folder. Otherwise the file goes in the user's own settings folder. A game started by a script, without a normal window, reads no file unless it is told which one.

Saving keeps the player's comments, the order of lines and unknown names. Missing settings are added at the end of their section with a short explanation. The new file is written completely before it replaces the old one. A file over 32,768 bytes is neither read nor overwritten.

Most settings act at once. Some wait for the next start, such as the renderer, the shadow resolution, the speakers and the network port.

### What a new player gets that differs from the console

Part of [`first_display_defaults`](../../port/sdk/runtime/port_config.c#L1198).

On a first normal start, [`first_display_defaults`](../../port/sdk/runtime/port_config.c#L1198) sets the resolution and the frame rate limit to those of the screen. The console drew 1152x640 at 30 pictures per second. If the screen does not say, the console's size and a limit of 60 are used.

These are on for a new player too, and the console did not have them or had less:
- full screen (a window on macOS), pictures blended between game steps, and no waiting for the screen above 30 pictures per second
- objects drawn from twice as far, sharper slanted textures, shadows with twice the resolution, and full quality in split screen
- even margins around the HUD of each player in split screen
- mouse and keyboard, with a modern layout
- up to four players on one PC in the campaign, where the console took two
- bots that fill empty places in matchmaking
- automatic router setup, and online play through the project's own server

Several other extras are off until the player asks: a wider view, edge smoothing, sharpening, softer shadows, new reflections, the microphone, campaign bots, friends in the lobby and modded maps. As on the console, the view is 70 degrees wide and the crosshair sits below the middle. Sound is stereo unless the player picks 5.1.

A beta version shares diagnostics and full match recordings by default and says so once. A stable version shares only match statistics. An "off" that the player chose in a current version is kept. In a settings file from an older version, an "off" that was only the old default is changed to the new default.

### The rows of the Settings menu

**Understood** · [`k_categories`](../../port/sdk/runtime/start_menu_settings.c#L199), [`append_number`](../../port/sdk/runtime/menu_text.h#L42)

This file decides which settings the player sees, in what order, and in which words. The groups are Display, Graphics, Gameplay and HUD, Audio, Network and Privacy. The key and button bindings have their own page.

Each row has a name, an explanation and its choices. The list of resolutions is built for the shape of the picture. With Aspect Ratio on Auto, the screen's own size is added. Lists go around at the end, and sliders stop. A row locked by a launch option is gray and names that option. A line of help says if a change acts now or after a restart. Every change is saved at once.

Some PC rows appear inside the game's own pages instead, such as controller vibration and bots in matchmaking. Brightness and subtitles are the game's own profile settings and are only shown here.

[`port_settings_reset_defaults`](../../port/sdk/runtime/start_menu_settings.c#L752) puts the PC settings on these pages back, with the ones shown on the game's own pages. It leaves alone the choice about diagnostics, match sharing if it is off, brightness and subtitles, and anything fixed by a launch option. The mouse settings and keys have their own reset. Changing a key is planned first: if the key already does something else, the player sees the conflict before anything changes. The small text helpers never cut a letter in half.

### Showing the PC settings as pages of the game's own menu

**Understood** · [`c_pc_settings_pane`](../../port/probe/extra/start_menu_pc_settings.cpp#L109), [`controls_map_view`](../../port/probe/extra/controls_map.h#L76), [`flatten`](../../port/probe/extra/controls_mouse.inl#L32), [`k_controls_controller_art`](../../port/probe/extra/controls_controller_art.h#L13665)

The console game has no pages for PC settings. This file builds them from the game's own Game Controls screen, so the list, title and help text look and sound like the rest of the menu.

The Game Controls page has two views, switched with the bumpers or with Q and E. The Controller view is the console page with a picture of a controller and a label for each button. The Keyboard & Mouse view shows a whole keyboard and a mouse. Keys that do something are lit.

Click a key, then press another, and its actions move there. Delete removes a binding and Escape cancels. An unused key opens a list of actions to choose from. Actions without any key show as small buttons marked "Not bound". The key that opens the game menu cannot be changed. If the file cannot be saved, the page says that the new keys only last for this session.

The menu decides what to show, and the drawing side reports back where each key landed on the screen, up to 160 places. That is how a click finds its key. The mouse is drawn from curves, and the controller is a set of pictures in several sizes, so both stay sharp.

## Mouse, friends and invites in the menus

### Using the mouse in the game's own menus

**Understood** · [`port_ui_mouse_tick`](../../port/probe/extra/ui_mouse.cpp#L1091)

The console menus only know a controller. This file adds the mouse without changing the menus: it works out where each row was drawn and then sends the same signals a controller would.

Moving over a row selects it. A left click is the A button, a right click is B, and the wheel scrolls. The button hints at the bottom, the arrows of a list and the page titles of the Start Menu can also be clicked. A click outside an open list of choices closes it.

[`handle_pointer`](../../port/probe/extra/ui_mouse.cpp#L998) has a fixed order, so that a click goes to one thing only: a page that waits for a key comes first, then dialogs, the keyboard picture, the friends list, and the normal rows and hints. Nothing happens while screens are sliding, while the Guide is open or while a system message waits. A click meant for a screen that has just been replaced is dropped.

### Friends shown under the players in a lobby

**Understood** · [`lobby_friends_update`](../../port/probe/extra/lobby_friends.cpp#L867), [`lobby_friends_pointer`](../../port/probe/extra/lobby_friends.h#L9)

With "Friends in Lobbies" on, a lobby shows friends who are online below the list of players. It is off by default, and the console had nothing like it. It uses copies of the game's own nameplates, so a friend looks as they would in the lobby, with emblem, colors and rank.

Up to eight friends fit, fewer when the lobby is full, and a line such as "+3 more" stands for the rest. Next to each name is what they are doing, a match clock, or a button to invite them. After an invite, the row says so for 60 seconds.

The other half runs even when the list is off, as long as the player is signed in online. Once a second, [`lobby_friends_update`](../../port/probe/extra/lobby_friends.cpp#L867) passes on what this player is doing. While a lobby is on the screen, it also passes on how their nameplate looks, so that friends who use the list can see it.

### Telling the invite system which squad the player is in

**Understood** · [`invite_lobby_update`](../../port/probe/extra/invite_lobby.cpp#L56)

A small link between the game and the code for invites. On every menu update it reports the squad the player is in now, so that an invite always leads to the right place.

Once a second it also collects the other people in an online session, up to 32, for the list of recent players in the Guide. System Link games do not count. Guests, bots and players on the same PC are left out.

## Sharp text and logos

### Making letters at the exact size of the screen

**Understood** · [`port_hd_font_render`](../../port/sdk/runtime/hd_font.c#L154), [`port_hd_font_available`](../../port/sdk/runtime/hd_font.h#L27), [`hd_atlas_glyph`](../../port/probe/extra/hd_text_atlas.cpp#L141), [`k_port_hd_pen_phases`](../../port/probe/extra/hd_text_atlas.h#L18)

The console's letters are small pictures made for 640 lines. On a large screen they look soft. The port has the outlines of the game's two typefaces built in and draws each letter again at the size it will have on the screen, up to 192 pixels.

A letter is made once and then kept in one large shared picture, so later uses are quick. It is stored for positions a quarter of a pixel apart, which keeps the spacing even. When the shared picture is full, it is cleared and filled again with what is needed. The little key symbols for keyboard hints are made the same way.

If this fails, the game's original letters are shown, and the port tries again after ten seconds.

### Sharp Halo 3 and Bungie logos in the main menu

**Understood** · [`port_h3_hd_logo_get_texture`](../../port/probe/extra/h3_hd_logo.cpp#L233)

The main menu's two logos come from the game disc in console size. This file finds them by name when the main menu is loaded and shows sharp built-in pictures in their place.

It is left out in the 32-bit version and with the Mythic main menu. If a picture cannot be prepared, the original logo stays.

### The campaign in the Mythic main menu

**Understood** · [`mythic_menu_rows`](../../port/probe/extra/mythic_menu.cpp#L116), [`mythic_menu_fit_main_menu`](../../port/probe/extra/mythic_menu.cpp#L125), [`mythic_menu_draw_channel`](../../port/probe/extra/mythic_menu.cpp#L217)

The Mythic main menu comes from a disc without the campaign. Its lists leave out the campaign lines, and its panels are laid out without them. This file holds the missing lines, which the lists ask for by their name and their number of lines on the disc. It then gives the main menu, the campaign lobby and the list of lobbies the layout they have on the Halo 3 disc.

The picture behind the main menu's list is shorter on that disc. [`mythic_menu_draw_channel`](../../port/probe/extra/mythic_menu.cpp#L217) draws it in three parts and stretches only the plain middle, so that its lines stay where the Halo 3 disc has them.

Nothing happens with the Classic main menu, which is the default.

## Smooth motion between game steps

### Blending two game steps into the pictures in between

**Understood** · [`render_interpolation_apply`](../../port/probe/extra/high_hz_interpolation.cpp#L1741)

The game moves its world 30 times per second, on PC as on the console. A faster screen would show each step several times, and motion would look jerky. This file fills the gaps. Before each picture, [`render_interpolation_apply`](../../port/probe/extra/high_hz_interpolation.cpp#L1741) works out how far time is between two steps and shows everything that far between its last and its newest position.

The price is that the world is shown up to one step late, one thirtieth of a second. Looking around is not: the direction the player turns to is used at once.

The blending happens in a copy that is used for drawing. The game's own numbers are never touched, so saved films, online play and hit tests are the same at any frame rate.

At 30 pictures per second, or with the setting off, each step is shown as it is. The "Current Tick" choice for live multiplayer also shows only the newest step: less delay, but less smooth motion.

### What is blended

Part of [`blend_objects`](../../port/probe/extra/high_hz_interpolation.cpp#L921).

Characters, vehicles, weapons and scenery are blended bone by bone. Turning takes the shortest way round, and position and size go in a straight line. The same goes for the hands and weapon the player sees up close, up to 400 lights, antennas that swing, and the markers on the HUD that point at things in the world.

Smoke, sparks and trails need nothing of their own, because they follow the blended bones.

A camera that the player turns is a special case. Its position follows the blended body or vehicle, but its direction is the player's own, without delay. A scripted camera is blended as a whole, with position, direction and zoom.

Bones that move are prepared once per step, up to 8,192 of them, and then reused for each picture. With more than that, a slower way takes over.

### What is not blended, and why

Part of [`record_and_blend_cameras`](../../port/probe/extra/high_hz_interpolation.cpp#L1176).

Blending two things that do not belong together would show a smear. So the newest step is shown as it is in these cases:
- an object that is new, or changed its model
- an object that moved more than 10 world units in one step, which means it was teleported
- a camera cut. Outside cutscenes this is a jump of more than 4 units or 30 degrees, or a sudden change of zoom. Within one shot of a cutscene, the camera may travel much farther in one step, but only turn 25 degrees, and a sudden jump that does not fit the movement before it also counts as a cut. A new shot always counts as one. After a cut in a cutscene, nothing at all is blended until the next game step
- a pause, a new map, a return to a checkpoint, or a gap of more than four steps

Each of these keeps a cut sharp and stops objects from flying across the screen.

In a vehicle, the seat limits how far the player can look up or down. There the view follows the vehicle as it is drawn, or it would shake at the limit. In co-op over the network, waiting for the other PC can erase the time between steps. A normal clock then takes over, and time never runs backward within a step.

## Small helpers around the menus

### Saving achievements that are still waiting when the game closes

**Understood** · [`achievements_exit_flush`](../../port/probe/extra/achievements_exit_flush.cpp#L26)

The game grants an achievement first and writes it a little later. If the player closes the game in between, it would be lost. When the game closes in the normal way, this file writes the ones that still wait. After a crash it does nothing.

It also notes achievement names it does not know in the log, once each and up to 64 names.

### An empty stand-in left from a test tool

**Understood** · [`port_sim_scenario_tick`](../../port/probe/extra/sim_noop.cpp#L2)

One function that does nothing, and one switch that is always off. Other parts of the program expect both to exist, because a separate test tool used them. In the released game they have no effect.

## The in-game Guide

### The Guide's pages and what happens when something is chosen

**Understood** · [`build_level_items`](../../port/sdk/xam/guide.c#L1063), [`guide_blade`](../../port/sdk/xam/guide.h#L73), [`guide_contact`](../../port/sdk/xam/guide_recent.h#L10)

On the console, the Guide belongs to the system and not to the game. A PC has nothing like it, so this file is the port's own Guide. The game asks for it with the same calls, for example to sign in, to show a message with buttons, or to ask for text.

The Guide button opens the menu, with profiles, achievements, friends, a voice party, messages, recent players, help, signing out and leaving the game. Each page is a list, built new from the current facts every time it is drawn or used. [`choose`](../../port/sdk/xam/guide.c#L2135) carries out what the player picks. Something that cannot be picked now plays the error sound and says why. A friend is only removed after the player has chosen it twice.

Only one request can be open at a time. While it is open, the game sees every controller as untouched.

The list of recent players holds up to 32 people for the first player's profile and survives closing the game. A review of another player only goes into the log, because there is no service to send it to.

If nobody can operate the Guide, as in a run without a window, each request is answered at once in the most likely way.

### Moving through the Guide with a controller, keyboard or mouse

Part of [`guide_controller`](../../port/sdk/xam/guide.c#L3990).

The Guide should feel like Halo 3's own menus, so it follows their rules. One press does one thing, lists go around at the end, and the sounds are the game's.

Holding a direction moves again after 325 thousandths of a second. Soon after, it moves about ten times per second: with the stick once half a second has passed, with the direction pad or the arrow keys after about eight tenths. The game passes in its own numbers for this. [`repeat_step`](../../port/sdk/xam/guide.c#L493) works with real time, so the speed is the same at any frame rate.

A button that was already down when the Guide opened does nothing until it is let go. The bumpers move between achievements, friends, party, messages and recent players. The triggers jump to the edge of the visible rows and then to the end of the list.

Text can be typed on the keyboard, pasted, or picked with a controller from a keyboard on the screen. Names take up to 15 letters, digits and spaces, and messages take 160 characters.

### Slow work that must not freeze the picture

Part of [`worker_main`](../../port/sdk/xam/guide.c#L3434).

Asking the online server, reading the clipboard or loading achievements can take a while. The Guide never does that while the game waits. [`run_effects`](../../port/sdk/xam/guide.c#L3455) puts such jobs in a line of up to eight, and one helper thread works through them. The result is only shown if the same Guide session is still open.

If the line is full, most jobs run at once on the thread that asked, which can cause a short stop. Requests to the Blam Network are refused instead. If no helper can be started, the thread that asked does the whole line itself.

Those downloads also run here. This file fetches the lists for the Start Menu, downloads one file at a time, and hands the finished file to the game to install. Small preview pictures use a second helper, with room for 32.

### Drawing the Guide with the game's own look

**Understood** · [`guide_ingame_ui_render`](../../port/probe/extra/guide_ingame_ui.cpp#L2593), [`guide_side_bounds`](../../port/probe/extra/guide_layout.h#L10), [`k_guide_controller_disconnected_png`](../../port/probe/extra/guide_controller_icon.h#L5), [`k_slopbox_live_logo_png`](../../port/probe/extra/slopbox_live_logo.h#L6)

Once per picture, when the game's frame is finished, [`guide_ingame_ui_render`](../../port/probe/extra/guide_ingame_ui.cpp#L2593) draws the Guide over it. It uses the game's fonts, colors and drawing functions, so it looks like part of Halo 3.

Most pages are a panel at the left edge, and the game stays visible beside it. When the game itself asks for a message with buttons, a sign-in or typed text, that page is a card in the middle, with the game blurred behind. The same kind of page opened from the Guide's own menu stays in the panel at the left. The sign-in page has four places, one for each player. Everything is laid out for a picture of 1152x640 and scaled to the real size. The Guide fades in over 140 thousandths of a second and out over 110.

While it draws, it notes where each row and button ended up, up to 160 places, so the mouse can find them. Afterward it puts every drawing setting back as the game left it.

During loading screens the game's fonts are not ready, so nothing is drawn. Two built-in pictures belong to this part: a missing controller for the sign-in page and the online logo for the choice of network in the menu.

### Pop-up messages, the keyboard picture and the controller labels

Part of [`draw_toast`](../../port/probe/extra/guide_ingame_ui.cpp#L1744).

The same file draws three more things. [`draw_toast`](../../port/probe/extra/guide_ingame_ui.cpp#L1744) shows the banner for an unlocked achievement, an invite or a server notice. The console's achievement pictures are only 64 pixels wide, so they are enlarged four times with a filter that keeps edges clean and are then sharpened a little.

[`draw_controls_map`](../../port/probe/extra/guide_ingame_ui.cpp#L2538) draws the two views of the Game Controls page: a full keyboard with a mouse, or a controller with a label on every button. The labels follow the Button Layout the player has chosen. A key glows if it does something and pulses while it is being changed. A small box next to the pointer says what the key does.

It also draws the window that lets the player pick an action or review a conflict between keys.

### Connecting the drawn Guide with the mouse, and the line of pop-ups

**Understood** · [`guide_ingame_pointer`](../../port/sdk/xam/guide_ingame.c#L444), [`guide_toast`](../../port/sdk/xam/guide_ingame.h#L145)

This file sits between the Guide's pages and the drawing. It hands the current page to the drawing code only when something has changed. In return it gets the places of all rows and buttons, and it uses them to turn a click into a choice. The right mouse button goes back. After a page change, the old places no longer count, so a click cannot hit something that is gone.

It also keeps the pop-ups, up to 96 of them, and shows one after the other. Each stays for four seconds, or eight for a notice from the server, plus the time to open and close. The clock only runs while pictures can be drawn, so a loading screen does not swallow one. If the Guide button is pressed while an invite is showing, the Guide opens on that invite.

For tests, a launch option can open sample pages, unlock an achievement or bring in a made-up invite.

### A separate Guide window as a fallback

**Understood** · [`guide_host_show`](../../port/sdk/xam/guide_host.h#L18), [`guide_host_show`](../../port/sdk/xam/guide_windows.c#L753), [`guide_host_show`](../../port/sdk/xam/guide_linux.c#L940), [`guide_host_show`](../../port/sdk/xam/guide_macos.c#L16), [`guide_host_open_file_url`](../../port/sdk/xam/guide_url_posix.inl#L5)

The first Guide was a small system window over the game. It is still there and can be turned on with `HALO3_GUIDE_RENDER=window`. Windows and Linux each have their own version, drawn with plain system text and boxes on a thread of its own. macOS has none. With that option on, the Guide still opens there and takes the controller's buttons, but it cannot be seen.

These files also hold things that the drawn Guide needs on each system. They start helper threads, open a web page in the browser, and turn the keys of the game window into Guide keys. On Linux and macOS, opening a page uses the system's standard program for it and waits until that program reports back.

### Opening the Guide with Back and Start

**Understood** · [`guide_shortcut_buttons`](../../port/sdk/xam/guide_shortcut.h#L6)

Many PC systems keep the Guide button for themselves. With the "Guide Shortcut" setting on, holding Back and pressing Start opens the Guide instead. It is off by default. Once both are down, the game sees neither button until both have been let go, so the pause menu does not open by accident.

### The Guide's sounds and menu speed inside the game

**Understood** · [`guide_menu_update`](../../port/probe/extra/guide_menu.cpp#L38)

A small link that runs with the game's menus. It tells the Guide how fast the game's menus repeat a held direction, and it plays the Guide's sounds with the game's own menu sounds.

Up to 16 sounds can wait. A sound older than a quarter of a second is dropped, so nothing plays late after a loading screen. Between maps there are no menu sounds, so the Guide is silent.

### The announcement page at the start

**Understood** · [`draw_startup_motd`](../../port/probe/extra/guide_startup_motd.inl#L35)

The server can send one announcement, which fills the screen the first time the player reaches the main menu after starting the game. It has a title, a text and sometimes a picture, and one button to go on. Other pop-ups wait until it is closed.

The picture must be a JPEG of 476x190 or 320x480 pixels. If it is not, or if it cannot be read, the text is shown alone. A long text gets smaller until it fits. If the player has already started something else before the message arrives, it is not shown.

## Profiles and the console's own services

### Local profiles, guests and who plays on which controller

**Understood** · [`port_profile_sign_in`](../../port/sdk/xam/profiles.c#L455), [`port_profile_user_info`](../../port/sdk/xam/xam_profile.h#L33)

The console keeps player profiles in its system. Here they are kept by the port. There are four built-in ones, "Player 1" to "Player 4", and the player can add up to 60 more. Added ones are listed in a small text file with the name and a fixed number. That number comes from the name, so the same name always finds the same saved games.

At the start, the first controller is signed in to "Player 1", unless a launch option asks for more players. A profile can only be used on one controller at a time. As on the console, a guest belongs to a signed-in profile, has a name such as "Player 1 (1)", and saves nothing. Each profile can have three guests. When the profile signs out, its guests go too. Campaign bots are guests with a name of their own.

If the list is damaged, it is set aside with a new name and the four built-in profiles still work. If it cannot be read, no new profile can be made, so that the list is never overwritten by mistake.

### Answering the game's questions to the console's system

**Understood** · [`XNotifyGetNext`](../../port/sdk/xam/xam.c#L183), [`port_xam_guide_begin`](../../port/sdk/xam/xam_ui.h#L25)

The game expects a console system to talk to. This file gives the answers. It says who is signed in, under which name, and if they are online. A guest of an online player counts as online too. Saved games stay with the local profile, even when an online name is shown.

The system also sends messages to the game: the Guide opened or closed, someone signed in or out, or an invite was accepted. Each listener has room for 16 messages, and more are dropped. [`XNotifyGetNext`](../../port/sdk/xam/xam.c#L183) hands them out in order.

Some questions have fixed answers. No other program ever starts the game with a message, and every signed-in player is allowed to do everything, because there are no parental controls.

### Joining keyboard, mouse and controllers into the console's four controllers

Part of [`XamInputGetState`](../../port/sdk/xam/xam.c#L739).

The game asks for the state of four controllers. [`controller_state`](../../port/sdk/xam/xam.c#L610) puts it together. The first is the keyboard and mouse joined with the first gamepad, and either can be used at any time. The other three are gamepads. A campaign bot holds a controller that never presses anything.

The Guide button is never shown to the game. While the Guide is open, or when the game window is not in front, all controllers look untouched. When the Guide closes, buttons and sticks that are still held stay hidden until they are let go. Without that, the press that closed the Guide would also do something in the game.

Vibration goes the other way, reduced to the strength the player has set, and stops when the window is not in front.

### The console's language, country and screen

**Understood** · [`XTLGetLanguage`](../../port/sdk/xam/xconfig.c#L37), [`port_host_language`](../../port/sdk/xam/xam_host.h#L7), [`port_host_language`](../../port/sdk/xam/locale_windows.c#L25), [`port_host_language`](../../port/sdk/xam/locale_linux.c#L10), [`port_host_language`](../../port/sdk/xam/locale_macos.c#L13)

On the console, the language is a system setting. The port asks the computer instead. Windows gives the language of its own menus, Linux the usual language variables, and macOS the first of the preferred languages. The answer is matched to the twelve languages the console knows, and anything else becomes English. Chinese is Traditional for Taiwan, Hong Kong and Macau, and Simplified elsewhere. An unknown country becomes the United States.

[`XGetVideoMode`](../../port/sdk/xam/xconfig.c#L68) reports a screen of 1280x720 at 60 pictures per second, the mode the game was made for. If the player has chosen another resolution, that size is reported.

### Copy and paste

**Understood** · [`port_clipboard_get`](../../port/sdk/xam/clipboard.c#L45), [`PORT_CLIPBOARD_MAX`](../../port/sdk/xam/clipboard.h#L16), [`port_clipboard_host_get`](../../port/sdk/xam/clipboard_windows.c#L163), [`port_clipboard_host_get`](../../port/sdk/xam/clipboard_linux.c#L704), [`port_clipboard_host_get`](../../port/sdk/xam/clipboard_macos.m#L23)

The console has no clipboard. Here, text can be pasted into the Guide's text fields. Up to 1,023 bytes of text are read, and a letter is never cut in half. The code for copying is there too, with a copy of its own for systems without a clipboard, but no page of the Guide copies anything at the moment.

Windows and macOS store copied text themselves, so that is quick. On Windows, another program can hold the clipboard for a moment, so the port tries ten times. On Linux, the program that copied the text must hand it out on each paste. A small thread takes care of this for the port, and a paste waits at most about 0.4 seconds for the other program. With the newer Wayland display system, the game window is asked first, and then helper programs if they are installed.

## Pictures for added maps

### Finding PNG and JPEG pictures for added maps

**Understood** · [`port_custom_map_image_candidate_path`](../../port/sdk/runtime/custom_map_image.c#L124)

The console game only shows map pictures in its own signed file type. People who make maps for the PC version would rather use normal pictures. When "Modded Maps" is on, the game first looks for a PNG or JPEG with the right name and then for the original kind. If a special version is missing, such as the small one, the main picture is used. The pictures in the campaign's terminals always stay original.

[`port_custom_map_image_check_raw_image`](../../port/sdk/runtime/custom_map_image.c#L198) reads only the size from the start of the file before anything else happens. A picture larger than 1920x1080 or with a broken start is refused, and the reason goes into the log. The setting is off by default.
