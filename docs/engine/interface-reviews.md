# Interface file reviews

One entry per file for the 115 menu and HUD files that no other page rates. [How the menus and the in-game display work](interface.md) shows how they fit together. The scoreboard is rated in [the Slayer reviews](slayer-reviews.md) and Headquarters in [the unit reviews](unit-reviews.md).

**Understood** means the callers, inputs, effects and limits of the described behaviour were traced in the source. It does not mean every function in the file was followed, and nothing here was run. "On PC" marks what this port changed; everything else describes the original code as reconstructed here. Positions, words and most timings come from layouts in the map files, which were not examined.

## The menu system

### One pass of the menu system

**Understood** · [`user_interface_update`](../../tu/interfacelibxbox/user_interface.cpp#L174)

Runs once per pass of the main loop, while a map is active. In order: controllers, saved files, platform messages, the scoreboard, every screen, errors, then networking dialogs. Button presses made in this pass are therefore handled by the screens in the same pass. The file also keeps the menus' own clock in milliseconds, which does not stop when the game pauses. [`attract_mode_should_start`](../../tu/interfacelibxbox/user_interface.cpp#L492) decides when the attract video plays: only on the main menu, with no lobby open, after 75 seconds unless the data says otherwise.

### Stacks of screens

**Understood** · [`c_window_manager::update`](../../tu/interfacelibxbox/user_interface_window_manager.cpp#L2109)

Screens live in five stacks: one for each split-screen player, and one shared "console" stack for the main menu, dialogs and pause menu. A stack holds up to ten screens. Each update lets every screen read its messages, handles what is left over, updates screens that are not leaving, animates them, sorts their pieces from far to near and removes the ones that have finished leaving. A button press goes to the topmost screen that accepts input ([`c_window_manager::get_responding_screen_in_window`](../../tu/interfacelibxbox/user_interface_window_manager.cpp#L412)); if that screen belongs to another controller, the press is not passed further down. A screen with code behind it must be in the list in [`c_window_manager::named_screen_defined_in_code`](../../tu/interfacelibxbox/user_interface_window_manager.cpp#L1141); any other name still opens if the map contains its layout, but with no behaviour.

### Messages between screens

**Understood** · [`update_xenon_messages`](../../tu/interfacelibxbox/user_interface_messages.cpp#L329)

Nothing opens a screen directly. Code posts a message, and the window manager acts on it at its next update. The same queue carries button presses, dialog answers and "open this screen" requests. This file also turns platform notifications into actions: sign-in changes, storage changes, accepted invites and lost connections. On PC, an accepted invite or lobby code joins as Live or System Link according to the lobby it names.

### The menu follows the network

**Understood** · [`c_gui_location_manager::update`](../../tu/interfacelibxbox/gui_location_manager.cpp#L161)

The main menu, lobby, search, match found and after-match screens are chosen by the state of the network session, not by the button that was pressed. Every update compares where the session is with which of those screens is showing, and changes the screen when they differ. A change waits for 30 console frames (half a second) since the last one; on PC those frames are counted separately from the frame rate. A menu that looks stuck between two of these screens therefore points at the session state first.

### Error and warning messages

**Understood** · [`gui_error_manager_update`](../../tu/interfacelibxbox/user_interface_error_manager.cpp#L328)

Up to 32 messages wait in a list, sorted by importance and then by age. The most important one is shown as a pop-up or a small notice, depending on whether it needs an answer. Posting a message that is already waiting does not add a second one, and normally changes nothing. In a game, each player can have a message in their own view; in the menus only one shows at a time. Messages for a controller that is no longer in use are dropped.

### Memory for the menus

**Understood** · [`user_interface_memory_initialize`](../../tu/interfacelibxbox/user_interface_memory.cpp#L62)

All menus share one block of memory: 13 MB normally, and a much smaller one for three of the map memory configurations. If a request does not fit, it is tried once more and then fails. Screens check for this and simply do not appear, so a missing screen can mean the block is full.

### Turning buttons into menu input

**Understood** · [`event_manager_update`](../../tu/interfacelibxbox/user_interface_controller.cpp#L533)

Reads each controller and produces menu events. Only one button is reported per pass for all controllers together: the first controller goes first, and its buttons are checked in a fixed order starting with A. A stick must pass about 46% of its travel to count. Holding a direction repeats after a delay, and then faster; both times come from the game's data. The file also gathers the settings each player sends to a lobby ([`user_interface_controller_get_player_configuration`](../../tu/interfacelibxbox/user_interface_controller.cpp#L703)) and works out who may use voice.

### Lists of data behind the menus

**Understood** · [`c_gui_data_array::get_element`](../../tu/interfacelibxbox/user_interface_data.cpp#L219)

Every list on screen reads from a data source: rows, each with named values. Some come ready-made from the map file, others are filled by code. A screen asks for a value by name and gets "not found" when the row does not have it. Rows can be switched off, and then the list skips them, which is how options disappear from a menu.

### Shared menu helpers

**Understood** · [`get_tint_color`](../../tu/interfacelibxbox/user_interface_utilities.cpp#L167)

Small shared services: rank names and icons, dates, file sizes, percentages and player colours. Rank icons come from a fixed table of rank and grade. [`user_interface_get_player_appearance_biped`](../../tu/interfacelibxbox/user_interface_utilities.cpp#L516) finds the Spartan or Elite that stands in the main menu map, so the menus can dress it like the player. On PC, the extra player colours get their own tints here.

### Delay before menu music

**Understood** · [`get_music_fade_time_milliseconds`](../../tu/interfacelibxbox/user_interface_main_menu_music.cpp#L16)

Returns how long the menu music waits between changes. The normal wait comes from the game's data; just after a map load it is three seconds. The decision to play is in [`c_user_interface_main_menu_music::update_game_shell_music_state`](../../tu/interfacelibxbox/user_interface.cpp#L382), which stops the music when someone else joins the lobby or a countdown begins.

### Fitting menus to the screen

**Understood** · [`interface_get_closest_authored_ui_aspect_ratio`](../../tu/interfacelibxbox/interface_constants.cpp#L77)

Menus are laid out for two sizes: 1152 by 640, and 640 by 480. The console picks one and scales it. On PC, a widescreen display always uses the first layout, scaled evenly and centred, so an ultrawide screen keeps the menus in the middle.

## The pieces of a screen

### What every menu piece shares

**Understood** · [`c_gui_widget::animate`](../../tu/interfacelibxbox/c_gui_widget.cpp#L821)

Every piece of a screen is a widget: text, picture, 3D model, list, list entry, group or whole screen. Widgets form a tree. Each one has a layout from the map file, which can start from a template and override parts of it. [`gui_widget_calculate_animation_transform`](../../tu/interfacelibxbox/c_gui_widget.cpp#L2031) moves it through named states such as "focused", "not focused" or "leaving", changing colour, position, size, rotation, picture and font over time. Links between widgets are stored three times and repaired by majority, so one damaged copy does not break the tree.

### What every screen does

**Understood** · [`c_gui_screen_widget::handle_controller_input_message`](../../tu/interfacelibxbox/c_gui_screen_widget.cpp#L401)

A screen loads its layout, its data sources and its pieces by name. It gives button presses to the piece in focus first. If nobody uses a B press, the screen closes, unless its layout forbids that. Choosing a list entry calls the screen's own code with the chosen row. Button hints at the bottom are swapped as groups, so a screen can show different hints without being rebuilt.

### Lists and grids

**Understood** · [`c_gui_list_widget::set_focused_item_index`](../../tu/interfacelibxbox/c_gui_list_widget.cpp#L319)

A list shows a window onto its data: a scroll position plus the row in focus. Moving past the edge scrolls by whole rows, and may wrap around if the layout says so. [`c_gui_list_widget::handle_grid_tab`](../../tu/interfacelibxbox/c_gui_list_widget.cpp#L152) does the same in two directions for grids such as colours. If the row in focus disappears because the data shrinks, focus moves to the last row, or to the first one if the list was scrolled. A list can also open a second list under one of its entries.

### One entry in a list

**Understood** · [`c_gui_list_item_widget::get_element_handle`](../../tu/interfacelibxbox/c_gui_list_item_widget.cpp#L124)

An entry does not own its data. It looks up the row by its position plus the list's scroll position every time. The same entry therefore shows different rows as the list scrolls. An entry with no row is hidden and cannot be selected. Pressing A opens a sub-list when the row names one; pressing B in a sub-list closes it.

### Groups and button hints

**Understood** · [`c_gui_group_widget::create_and_add_children_from_definition`](../../tu/interfacelibxbox/c_gui_group_widget.cpp#L84)

Builds the lists, texts, pictures and models that belong together in a layout. Lists marked as sub-lists are left out until they are opened. The button hint bar is a special group with its own text. On PC, the main menu's hint bar gains the Guide button.

### A piece of text on a screen

**Understood** · [`c_gui_text_widget::update`](../../tu/interfacelibxbox/c_gui_text_widget.cpp#L363)

Each update looks for its words in order: the label of its list entry, a number, text or string name from the data source, then a fixed string. It only rebuilds the text when the source changed. Text comes in three sizes, for 48, 256 or 1,024 characters; longer text is cut off and marked as cut.

### A picture on a screen

**Understood** · [`c_gui_bitmap_widget::update_render_state`](../../tu/interfacelibxbox/c_gui_bitmap_widget.cpp#L187)

Draws one frame of a picture set. The frame can be fixed, or can come from the row it belongs to, which is how one icon place can show a different icon in every row. The size normally comes from the picture and not from the layout. On PC, the grid of extra player colours is drawn here too, dimmed while the grid is not in use.

### The 3D character in a menu

**Understood** · [`c_gui_model_widget::assemble_render_data`](../../tu/interfacelibxbox/c_gui_model_widget.cpp#L278)

The Spartan or Elite in the menus is a real character standing in the menu map. A second camera films it, and the menu shows that film as a picture. Turning and zooming move the character and that camera. When the player changes armour, [`user_interface_update_main_menu_character_model`](../../tu/interfacelibxbox/user_interface_utilities.cpp#L581) rebuilds the character with the new parts.

### Moving, turning and scaling pieces

**Understood** · [`gui_real_rectangle2d::transform_real_point3d`](../../tu/interfacelibxbox/gui_animation.cpp#L60)

Three helpers rotate, scale and project the corners of a widget. Menus have depth: a piece further away is drawn smaller, using distances from the game's data. Rotation and scaling happen around a point that belongs to the piece.

### Pictures loaded while the menu runs

**Understood** · [`c_gui_custom_bitmap_widget::update`](../../tu/interfacelibxbox/gui_custom_bitmap_widget.cpp#L335)

Map pictures, screenshots and downloaded pictures are not part of the map file. This widget loads one in the background and plays an animation when it is ready. Choosing another map picture waits for the present load to finish; a screenshot or a downloaded picture cancels it. If a picture cannot be loaded, the space stays empty.

### Sharing loaded pictures

**Understood** · [`release_bitmap`](../../tu/interfacelibxbox/gui_custom_bitmap_storage.cpp#L107)

Up to 32 loaded pictures are kept, each with a count of who is using it. Two widgets can show the same picture without loading it twice. A picture is only removed later, when nobody uses it. The same file queues background reads that also check a file's fingerprint.

### Turning a file into a picture

**Understood** · [`load_from_file_or_buffer`](../../tu/interfacelibxbox/gui_custom_bitmap_storage_xenon.cpp#L182)

Decodes an image file into something the graphics card can draw. Screenshots that are not widescreen get black bars; other pictures are stretched to fill the space. The same file does the reverse for screenshots, saving what was drawn as an image. Everything is limited to a fixed work area, so an oversized image fails instead of taking more memory.

## Text on screen

### Words that change while you play

**Understood** · [`user_interface_parse_string`](../../tu/interfacelibxbox/user_interface_text.cpp#L537)

Text can contain special characters that stand for something: a button, the map name, the playlist, a player's name, a countdown. Up to 127 fixed ones are listed in this file with the function that fills each in. Button prompts look up the player's own button layout, so "press X to reload" shows the button they actually use. On PC, the same prompts show a keyboard key when the keyboard was used last; a few prompts look at the words around them to decide which key is meant. PC text that names the original online service is replaced when it is drawn.

### Tags inside text

**Understood** · [`c_user_interface_text_parse_manager::register_parser`](../../tu/interfacelibxbox/user_interface_text_parser.cpp#L93)

Text may also contain tags in angle brackets. Up to 256 can be registered, for everywhere or for one screen only. A tag is replaced by a private character when the text is set, and that character is filled in again every time the text is drawn. That is why a name or a time inside a sentence stays up to date.

### Tags that work everywhere

**Understood** · [`user_interface_register_global_text_parsers`](../../tu/interfacelibxbox/user_interface_global_text_parsers.cpp#L47)

Registers the tags that every screen can use: simple page formatting, colour and font, player names for the four controllers, and the date and time. The build and version number tags are registered too, but both return empty text in this version.

### Simple page formatting in text

**Understood** · [`c_html_paragraph_game_tag_parser::parse_tag`](../../tu/interfacelibxbox/user_interface_html_text_parsers.cpp#L47)

Understands a small part of web page formatting: comments, line breaks, paragraphs, blocks, alignment, colour and font. Each tag becomes a line break or a control character for the text drawing code. Downloaded news and notices can use this formatting.

### Campaign objectives in the pause menu

**Understood** · [`user_interface_build_primary_objectives_text`](../../tu/interfacelibxbox/user_interface_objectives.cpp#L218)

Keeps ten primary and ten secondary objectives. Each is hidden, open, failed or done, and is shown with a box, a cross or a tick. The names come from the level's own text. Each of the two lists holds 256 characters, so a very long one is cut off.

### An unused caption display

**Understood** · [`closed_caption_render`](../../tu/interfacelibxbox/closed_caption.cpp#L88)

Can draw up to five caption lines that fade after three and a half seconds. A script command switches it on, but nothing in this source ever adds a line, so nothing would appear. The words it would print are always "test caption line" with a number, so this is a developer test and not the game's subtitles.

### An overhead map that was never finished

**Understood** · [`overhead_map_initialize_for_new_map`](../../tu/interfacelibxbox/overhead_map.cpp#L24)

Clears a block of 144 bytes on every map load. Apart from the engine's list of start-up and shut-down steps, nothing in the reconstructed source uses it. There is no overhead map to switch on.

### Split-screen borders and start-up

**Understood** · [`interface_splitscreen_render`](../../tu/interfacelibxbox/interface.cpp#L88)

Reserves memory for first-person weapons and campaign objectives. It also draws the black lines between players, and the black areas beside the views for two or three players on a widescreen display.

## The in-game display

### What the in-game display knows

**Understood** · [`c_chud_update_user_data`](../../tu/interfacelibxbox/chud.cpp#L4132)

Once per update, for each local player, this gathers one snapshot of everything the display can show: the weapons in hand and on the back, vehicle, grenades, equipment, shields, health, zoom, game type, team, voice and network state. Each piece of the display then checks the snapshot. It appears when all of its conditions are met, and moves between entering, shown, flashing and leaving ([`compute_desired_widget_state`](../../tu/interfacelibxbox/chud.cpp#L1611)). The layout data in the map decides which pieces exist, so most changes to what appears are data, not code. Spartans, Elites and Monitors have separate layouts and colours, and there is a layout for each screen shape and number of split-screen players. The code's own limit is 128 pieces per player. The curve calculation, the pieces' sounds and a few script commands were not followed.

### How long display animations last

**Understood** · [`s_chud_widget_base::compute_state_duration_msec`](../../tu/interfacelibxbox/chud_definitions.cpp#L28)

Gives the length of each animation of a display piece: appearing, shown, flashing, leaving and the pickup pulse. An animation that loops is reported as lasting for ever. The file also blends between animation steps in a straight line.

### Display colours

**Understood** · [`chud_globals_definition_get_skin_color`](../../tu/interfacelibxbox/chud_globals_definitions.cpp#L15)

Looks up one of 28 colours for the current character type. A request outside the table is moved to the nearest valid entry, so a wrong number gives a wrong colour, not a crash.

### Drawing the in-game display

**Understood** · [`chud_compute_anchor_basis`](../../tu/interfacelibxbox/chud_draw.cpp#L2564)

Turns each piece into picture tiles and places it relative to an anchor: a corner, the middle, the crosshair, a tracked object, a grenade slot, a score row or another piece. Pieces are cut into as many as 96 tiles so that the whole display can be bent into its curved shape. Navigation markers, messages, medals, the motion sensor, the red damage arrows, the cinematic strips and the ring shown while loading are all drawn here ([`chud_navpoint_manager_draw`](../../tu/interfacelibxbox/chud_draw.cpp#L3455), [`chud_loading_draw_screen`](../../tu/interfacelibxbox/chud_draw.cpp#L3058)). On PC, text in the display is drawn from sharp outlines at the real screen size, and falls back to the original letters if that fails ([`chud_draw_hd_characters`](../../tu/interfacelibxbox/chud_draw.cpp#L1905)).

### Messages, prompts and medals

**Understood** · [`chud_post_action_response`](../../tu/interfacelibxbox/chud_messaging.cpp#L627)

"Hold to pick up" and similar prompts are worked out here from what the player is standing next to: a weapon, equipment, a switch, a seat, an overturned vehicle or an ally with a weapon to trade. With nothing nearby, an empty weapon brings up the "switch weapon" or "no ammo" text. The text itself comes from the weapon's or vehicle's own data. Kill messages are kept separately. Up to four medals show at once, each for five seconds: the last second and a half is a fade ([`c_chud_messaging_manager::update_medals`](../../tu/interfacelibxbox/chud_messaging.cpp#L150)). The loading and checkpoint messages are only posted in campaign.

### The motion sensor

**Understood** · [`c_chud_motion_sensor::object_should_be_tracked`](../../tu/interfacelibxbox/chud_motion_sensor.cpp#L339)

Tracks up to 20 units, creatures and sound decoys inside the tracking range. Height is ignored. A dot appears when the target is moving, firing, or using certain equipment ([`c_chud_motion_sensor::entity_create_blip`](../../tu/interfacelibxbox/chud_motion_sensor.cpp#L631)). A player counts as moving at 5% above sneaking speed ([`object_velocity_exceeds_threshold`](../../tu/interfacelibxbox/chud_motion_sensor.cpp#L476)), so sneaking stays hidden; other units use a fixed, very low speed. Up-and-down movement counts for a third. The last ten updates are kept and drawn as the fading trail. In multiplayer, the game type's player traits set the range and who is shown. The same list also answers "are enemies near" and "is a slow enemy vehicle in reach to board".

### Navigation markers

**Understood** · [`c_chud_navpoint_manager::update`](../../tu/interfacelibxbox/chud_navpoints.cpp#L395)

Keeps up to 20 markers for each player: teammates, objectives, script markers and, in solo campaign, the companion. This file adds the teammates itself only in campaign; in multiplayer the game type decides who gets a marker. Each is offered again on every update and fades out over a quarter of a second once it stops being offered. When the list is full, the oldest marker is replaced. A teammate's marker shows talking, firing and being hit, and in campaign it stays for three seconds after a death. A marker shrinks with distance between two limits. The name appears when the player aims at someone. The distance appears on one marker at a time: the nearest to the centre of the view, within 10 degrees, and only for some kinds, such as flags, bombs, territories and script markers.

### The weapon in your hands

**Understood** · [`first_person_weapon_update`](../../tu/interfacelibxbox/first_person_weapons.cpp#L2381)

The arms and weapon seen in first person are a separate model with its own animations. They follow the real weapon; they do not control it. When a unit fires, reloads or swings, a message arrives here and is turned into an animation ([`first_person_weapon_handle_message`](../../tu/interfacelibxbox/first_person_weapons.cpp#L1634)), and the weapon's state decides what follows. The sway from walking, turning and firing is blended on top, and the ammunition on the weapon is posed from the real round count. After a random wait with no input, the idle fidget plays. Melee and reload lengths are read from this first-person animation ([`weapon_get_deterministic_first_person_animation_duration_ticks`](../../tu/interfacelibxbox/first_person_weapons.cpp#L763)), so for a player that animation also sets the timing of the action. On PC, a campaign bot's first-person sounds are silent, and the weapon sits slightly lower when the crosshair is centred.

## Players and profiles

### Who is holding each controller

**Understood** · [`c_controller_interface::update_controller_properties`](../../tu/interfacelibxbox/c_controller.cpp#L753)

Keeps the four controller slots in step with the platform: who is signed in, whether a controller is attached, and what each account is allowed to do. When the account changes, the old player is signed out, the profile, content list and achievements are cleared, and the new player is signed in. A lost sign-in is tolerated for one second first. A player without an account gets a random name that no other local player has. The campaign skulls offered in a lobby are those found by any signed-in player here ([`get_unlocked_secondary_skulls`](../../tu/interfacelibxbox/c_controller.cpp#L597), whose name says something else).

### A player's saved settings

**Understood** · [`c_player_profile_interface::update`](../../tu/interfacelibxbox/c_player_profile.cpp#L917)

Holds everything saved for a player: controls, look settings, colours, emblem, service tag, armour, campaign progress, skulls and the last game set up. Each setter ignores values above its limit and marks the profile as changed; the next update saves it and passes the controls on to the input system ([`c_player_profile_interface::propagate_settings`](../../tu/interfacelibxbox/c_player_profile.cpp#L965)). The ten look sensitivity steps and the button layouts are defined there. Locked armour is checked every time it is read, against achievements, skulls, gamerscore or finished levels ([`c_player_profile_interface::get_unlockable_unlocked`](../../tu/interfacelibxbox/c_player_profile.cpp#L676)), so a saved choice that is not unlocked shows as the default piece.

### Saving a profile

**Understood** · [`write_player_profile_interface_to_xenon_profile`](../../tu/interfacelibxbox/c_player_profile_storage.cpp#L523)

Copies the profile into two fixed blocks and hands them to the platform in the background: one with all settings, one with the rank reached in each playlist. When reading, a block with the wrong version or size is not used. A wrong size also marks the profile unsafe to save, so that a damaged file is not overwritten; a wrong version alone does not. On PC, a change made while a save is running is kept and saved next time; the original marked it as saved.

### Buying Bungie Pro

**Understood** · [`transition_state`](../../tu/interfacelibxbox/c_player_marketplace.cpp#L89)

The steps for turning a bought item into the Bungie.net subscription that gave extra File Share space: list what the player owns, tell Bungie's service that use is starting, use the item up on the platform, report that it is done, then ask for the player's new status. It needs web addresses on Bungie's old service. Whether anything answers on PC was not checked.

## Finding a game

### The list of open games

**Understood** · [`c_games_datasource::update`](../../tu/interfacelibxbox/gui_game_browser.cpp#L684)

Shows up to 25 games from the network search, leaving out this machine's own game and any game this machine is already in. Games made by an incompatible version always sort last. The connection quality column is always zero, and sorting by it sorts by player count. Choosing a game joins it straight away unless it has 16 players or more; the search itself lives in the networking code.

### Which menu model position to use

**Understood** · [`c_gui_model_widget::get_camera_settings_block`](../../tu/interfacelibxbox/gui_game_browser_search_criteria.cpp#L22)

Despite its name, this file holds no search settings. It has two small helpers for the Spartan or Elite shown in the menus: they pick the camera position made for that character, or the first one if there is none.

## The lobby

### The details page of a found game

**Understood** · [`c_gui_game_details_info_datasource::show_only_necessary_fields`](../../tu/interfacelibxbox/gui_game_details.cpp#L334)

Shows one game found in the browser, or the game another player is in. The details are copied when the page opens and are not refreshed. Only the rows that suit the kind of game are shown: campaign, matchmaking, custom game, Forge or film. The page offers to join only if the game is open, has room and does not already hold this player; an invitation needs Xbox Live and a free place in your own party. The connection icon uses the average quality of that party and appears only for Live games.

### The card for one player

**Understood** · [`player_select_actions_datasource_update_actions`](../../tu/interfacelibxbox/gui_player_select_screen_widget.cpp#L1427)

Opens when a player is chosen in a lobby or a report. The list of actions is rebuilt from rules: only the leader can remove someone or hand over the lead, nobody gets friend or mute choices for themselves, and guests get fewer. The player is looked up in the lobby first, then in the last results, then in the running game, and the card closes if they are gone. After a match it also shows medals, kills and deaths. The same file holds the campaign skulls and scoring screen and one unrelated script command that makes computer characters say a line.

### The list of players in a lobby

**Understood** · [`c_gui_squad_roster_data::update`](../../tu/interfacelibxbox/gui_roster_data.cpp#L778)

Rebuilds the player list on every update, with at most 16 rows. Besides players it adds "press A to join" rows for spare controllers and, during a search, rows for places still to be filled. In your own party the leader's team comes first, then the others by team and by who joined first. In a found match, players are sorted by team, then by the best skill in their party, then by skill and experience. Players of one party next to each other are counted so that a bracket can be drawn. The rank picture and the voice icon are chosen here.

### Drawing the player list

**Understood** · [`c_gui_roster_list_widget::update`](../../tu/interfacelibxbox/gui_roster_list_widget.cpp#L68)

Draws those rows: colour, emblem, rank, skill, voice icon, party bracket and "not ready" mark. Rows take the team colour in a team game and the player's own colour otherwise. A row is skipped if the layout lacks one of the expected pieces. While a player is choosing another team, the name of the chosen team is shown. On PC, the extra player colours are drawn with their own tint.

### Remembering the last setup of each lobby

**Understood** · [`gui_pregame_setup_manager_restore_game_setup_internal`](../../tu/interfacelibxbox/gui_pregame_setup_manager.cpp#L363)

Each kind of lobby has its own remembered setup: level and difficulty, playlist, game type and map, or Forge map. It is put back when that lobby opens, and anything that no longer exists is replaced by a default. A film is not put back: the theater lobby starts without one and picks the first in its list. The campaign lobby first looks for a saved game and takes its level, difficulty and skulls. The console does so only for one player alone. On PC it also does for two to four players on one PC, with a saved game for each number of players. Choosing an item anywhere in the menus ends in [`c_gui_pregame_setup_manager::set_selected_item`](../../tu/interfacelibxbox/gui_pregame_setup_manager.cpp#L813), which passes it to the lobby and stores it for next time.

### The main menu

**Understood** · [`c_main_menu_screen_widget::set_list_elements`](../../tu/interfacelibxbox/gui_screen_main_menu.cpp#L234)

Decides which main menu items can be used. "Resume" takes the place of "Start new" when there is a saved game. The console offers it only when one player is signed in. On PC up to four can be, and the saved game has to be for that number of players. Choosing a mode does not open a lobby screen: it sets the party to that mode, and the menu system follows. The last choice is remembered, and input is ignored during a fade. On PC, the release version is shown, Quit is kept, and B opens the Guide.

### Party size

**Understood** · [`c_gui_screen_maximum_party_size::update_availability`](../../tu/interfacelibxbox/gui_screen_maximum_party_size.cpp#L62)

The screen that limits how many players may join. Sizes smaller than the present party cannot be chosen, 16 is the most, and one choice closes the party altogether.

### What every lobby shares

**Understood** · [`c_gui_screen_pregame_lobby::update`](../../tu/interfacelibxbox/gui_screen_pregame_lobby.cpp#L1183)

The common part of the five lobbies. Only the leader's start button starts the countdown, and any player can delay it. When a game cannot start, one of about 60 reasons is shown as text ([`get_start_status_text`](../../tu/interfacelibxbox/gui_screen_pregame_lobby.cpp#L407)). A team change is held back for a moment and then sent, so scrolling through teams does not flood the network. The countdown sounds, the fade and the map loading percentage are also handled here. On PC, a row for extra options such as co-op and filling empty places is added.

### The campaign lobby

**Understood** · [`c_gui_screen_pregame_lobby_campaign::update_status`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_campaign.cpp#L137)

Shows the level, difficulty and rally point, and switches its button between starting anew and resuming. Whenever the players change it looks again for a saved game that fits, and loads the settings from it. While that happens, a "loading" message stays up for at least three seconds.

### The Forge lobby

**Understood** · [`c_gui_screen_pregame_lobby_mapeditor::post_initialize`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_mapeditor.cpp#L63)

Only the map can be chosen here, plus the game options. After a map was saved in Forge, opening this lobby once also makes that map the one set up for custom games.

### The matchmaking lobby

**Understood** · [`c_gui_screen_pregame_lobby_matchmaking::update_population`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_matchmaking.cpp#L338)

Shows the playlist, the number of players in it and the world map of players, which are two separate downloads. If the party is not online, the player is first asked to go online. On PC, the player count stays visible where the original layout has no place for it.

### The custom games lobby

**Understood** · [`c_gui_screen_pregame_lobby_multiplayer::update`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_multiplayer.cpp#L137)

Two rows, game and map, and a button for the game options. Everything else is the shared lobby. The campaign lobby's button for skulls and scoring is also in this file ([`c_gui_screen_pregame_lobby_campaign::handle_controller_input_message`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_multiplayer.cpp#L162)).

### The theater lobby

**Understood** · [`c_gui_screen_pregame_lobby_theater::update`](../../tu/interfacelibxbox/gui_screen_pregame_lobby_theater.cpp#L246)

Shows the chosen film with its map, game and length, or says that no film is chosen or that it cannot be played. If nothing is chosen, the newest film is picked once the list has been read.

### Changing to another lobby

**Understood** · [`c_gui_screen_pregame_switch_lobby::handle_list_item_chosen`](../../tu/interfacelibxbox/gui_screen_pregame_switch_lobby.cpp#L63)

The list of the five kinds of lobby. Choosing the present one does nothing. The party stays together, because only its mode changes.

### The two-column chooser

**Understood** · [`c_gui_screen_pregame_selection::set_current_category`](../../tu/interfacelibxbox/gui_screen_pregame_selection.cpp#L742)

One screen serves level, difficulty, map, game type, playlist, film and network choice. The left column holds categories and the right column the items of the highlighted category; a new list is made each time the highlight moves. The first category of maps, games and films is the recent ones, which the game keeps by itself and which can be saved from here. Saved files can also be renamed or deleted, one task at a time ([`gui_screen_pregame_selection_update_async_tasks`](../../tu/interfacelibxbox/gui_screen_pregame_selection.cpp#L1191)).

### Choosing a difficulty

**Understood** · [`c_gui_screen_campaign_select_difficulty::difficulty_chosen_immediate`](../../tu/interfacelibxbox/gui_screen_campaign_select_difficulty.cpp#L116)

Used in three ways: for a new campaign from the main menu, which always begins at the first level, for a chosen level, and for a change inside the lobby. In the first two the game starts by itself once the party is ready. A change inside the lobby that would make a saved game useless asks first and then deletes it. The choice is also written to the player's profile.

### Choosing a level and rally point

**Understood** · [`c_gui_insertion_point_data::set_campaign_level_id`](../../tu/interfacelibxbox/gui_screen_campaign_select_level.cpp#L131)

A level can be chosen when the player's profile has it unlocked; the first level always can. A rally point is named if any signed-in player has unlocked it, but it can be chosen only if the player at the controls has. The first one is always open. The screen also shows the difficulty icons already earned, alone and in co-op. If there is a saved game that the change would make useless, the player is asked before it is deleted.

### The screenshot browser

**Understood** · [`c_screenshots_viewer_screen_widget::update`](../../tu/interfacelibxbox/gui_screen_campaign_options.cpp#L338)

Despite its name, this file has nothing to do with campaign options. It shows a player's saved screenshots one at a time, with title, description and "page 2 of 7", and moves around in a circle. A second screen here shows a screenshot that is being downloaded ([`c_screenshots_file_share_previewer_screen_widget::update`](../../tu/interfacelibxbox/gui_screen_campaign_options.cpp#L310)).

### Changing the rules of a custom game

**Understood** · [`c_gui_screen_game_options::handle_list_item_chosen`](../../tu/interfacelibxbox/gui_screen_game_options.cpp#L1656)

The menu tree is data: each page lists sub-pages and settings, and one screen class shows them all, up to 16 pages deep. A new value goes into a working copy; leaving the last page sends that copy to the lobby and remembers it, without saving a file. Only the leader can change anything. Saving writes a file, and "save as" asks for a name first. The player who changes something becomes the author. On PC, the first page of a custom game has an extra row for the number of bots.

### One page for every set of player traits

**Understood** · [`get_player_trait_parameter_from_template_parameter`](../../tu/interfacelibxbox/user_interface_multiplayer_game_settings_group.cpp#L44)

The game stores separate player traits for many situations: normal, after respawning, flag carrier, zombie, VIP and so on. The menu has only one set of trait pages. This table turns "damage resistance, on the flag carrier page" into the right stored setting, which is why all these pages look the same.

## Searching for a match

### Search preference

**Understood** · [`c_gui_screen_matchmaking_advanced_options::update_histogram`](../../tu/interfacelibxbox/gui_screen_matchmaking_advanced_options.cpp#L243)

Lets the leader prefer good connections, similar skill or the same language. The skill choice is off for playlists that are not ranked. It also shows a picture of how skill is spread in the playlist, downloaded from the server; the player's own level picks which picture.

### The searching screen

**Understood** · [`c_gui_screen_matchmaking_searching::update_status`](../../tu/interfacelibxbox/gui_screen_matchmaking_searching.cpp#L457)

Only shows what the search code reports: how picky the search is at this moment, games found, players still needed and the time left before it gives up. The pulse animations follow counters in that report. The tips come from the server; the host picks one at random every so often, so the whole party reads the same tip.

### The match found screen

**Understood** · [`c_gui_screen_matchmaking_match_found::update_timer`](../../tu/interfacelibxbox/gui_screen_matchmaking_match_found.cpp#L525)

Shows the chosen game and map, the players, the veto count and the countdown. Pressing the veto button only sets a wish in this player's own details, which is then sent to the host; the count and the decision come back from the match-making code. It plays a sound for each new veto and starts the fade near the end of the countdown.

### Playlists as the menus see them

**Understood** · [`user_interface_matchmaking_update_hopper_statistics_for_screen`](../../tu/interfacelibxbox/user_interface_matchmaking.cpp#L337)

The menus never read the playlist file. They read the list the host has shared with the party, so everyone sees the same playlists. The first five category names are built into the game and the rest come from that list. The host downloads the number of players in every playlist and passes on two numbers: the total and the one for the chosen playlist. On PC the host refreshes this about twice a minute and also sees a number next to each playlist.

## The things you can choose

### One form for every choice

**Understood** · [`c_load_pregame_selection_screen_message::apply_initial_state`](../../tu/interfacelibxbox/gui_selected_items.cpp#L41)

The common form of a choosable thing: a name, a description, where it is stored, and whether it is damaged or new. Maps, game types, films and levels are all built on it, which is why one chooser can show them all.

### The four difficulties

**Understood** · [`c_gui_difficulty_category_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_difficulty.cpp#L130)

Makes the list of four difficulties with their names and descriptions. The small shared functions of all choosable things are also in this file.

### The list of campaign levels

**Understood** · [`c_gui_level_subitem_selectable_item_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_level.cpp#L311)

Lists the levels of a campaign, leaving out those the player has not unlocked. The first level is always open. A locked level is shown as "locked", without its name, only when a later level is unlocked. The finished list is sorted by map number.

### The list of playlists

**Understood** · [`c_gui_hopper_subitem_selectable_item_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_hopper.cpp#L131)

Lists the visible playlists of one category; those that cannot be played now are greyed out. On PC, the number of players is added behind the name in a short form such as "1.2k".

### The list of game types

**Understood** · [`c_gui_game_variant_subitem_selectable_item_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_game_variant.cpp#L712)

For each kind of game, the built-in types come first, followed by the player's saves. The "recent" list comes from what the game keeps by itself. Lists stop at 151 items by default. On PC, Expanded Save Catalogue allows up to 2,048 saved items per profile and reserves extra rows for built-in maps, game types and presets. The game checks each file when selected, refuses unreadable files with a message and corrects out-of-range values. In the PC Custom Games lobby, extra ready-made game types appear after Bungie's own and before the player's saves.

### The list of maps

**Understood** · [`c_gui_map_category_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_map.cpp#L126)

Each multiplayer map is a category; its items are the map as it came and the player's own Forge versions of it. Only maps that are installed and allowed appear. One loading function reads the recent list, the other the saved files.

### The network choices

**Understood** · [`c_gui_network_mode_subitem_selectable_item_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_network_mode.cpp#L105)

Three choices: Xbox Live, system link and offline. Xbox Live is split into open, friends only and invitation only; system link into hosting and looking for games. Offline has no further choice.

### The list of films

**Understood** · [`c_gui_saved_film_category_datasource::initialize`](../../tu/interfacelibxbox/gui_selected_items_saved_film.cpp#L198)

Sorts films into recent films, clips, campaign, multiplayer and Forge, using the details stored with each file. The newest comes first. The rules and map of a film are read from the start of its file, without loading the rest.

## Menus and the network

### Where the player is

**Understood** · [`user_interface_networking_get_current_location`](../../tu/interfacelibxbox/user_interface_networking.cpp#L557)

This answer decides which screen is open: main menu, lobby, searching, match found, in game or after the game. The same file turns failed joins into messages, asks before a player leaves a game or party to join another ([`user_interface_join_remote_session`](../../tu/interfacelibxbox/user_interface_networking.cpp#L925)), and handles sign-in problems. Changing between offline, system link and Live ends the party and makes a new one with the same setup ([`user_interface_networking_set_session_advertisement`](../../tu/interfacelibxbox/user_interface_networking.cpp#L757)). On PC, starting a solo game no longer waits for ever when the online session was refused.

### What the menus may ask the party

**Understood** · [`user_interface_squad_set_multiplayer_map_internal`](../../tu/interfacelibxbox/user_interface_session.cpp#L1635)

Nearly every question the menus have about players, teams, the leader and the countdown is answered here, and every change to the game, map or film goes through here. A player's own name for a game or map is not shown to others at once on Live: a neutral name is sent first, the text is checked, and then the real name or a default replaces it ([`user_interface_session_string_verify_update`](../../tu/interfacelibxbox/user_interface_session.cpp#L1429)). Without the right to go online, the plain version of the game or map is used instead.

### Reading the list of found games

**Understood** · [`user_interface_available_squads_iterate`](../../tu/interfacelibxbox/user_interface_network_search.cpp#L20)

Two small functions that walk through the games the network search has found. A game that reports an impossible number of players is left out.

## Boxes and notices

### Every question box

**Understood** · [`c_gui_dialog_screen_widget::set_dialog_name`](../../tu/interfacelibxbox/gui_screen_dialog.cpp#L174)

All question boxes share this one screen. The title, the text, up to four choices, the choice in focus at first and what B does come from one list in the game's data. The answer is sent as a message to the screen that asked. B can be blocked, can close the box without an answer, or can count as one of the choices. The same file greys out Forge objects that are over their limit or the budget ([`update_placeable_object`](../../tu/interfacelibxbox/gui_screen_dialog.cpp#L60)).

### The pop-up for an error or warning

**Understood** · [`c_gui_alert_screen_widget::update`](../../tu/interfacelibxbox/gui_screen_alert.cpp#L31)

Shows one message from the error list, with its own words or the standard ones for that error. It closes by itself after a time that can differ for each error, unless the error must be answered. It also closes when the error disappears from the list. The small notice version ignores the controller.

### "Please wait" and new rank notices

**Understood** · [`c_gui_screen_in_progress::update`](../../tu/interfacelibxbox/gui_screen_in_progress.cpp#L48)

The "please wait" box only shows a title and a text; the screen that opened it closes it. The same file has two notices after a match. The milestone notice shows the player's rank and experience in the present playlist, and its button works only after a short wait. The new rank notice shows the old and new rank with a sound, ignores the controller and closes by itself.

### Leftover test notices, and Forge's first save

**Understood** · [`c_gui_screen_forge_legal::handle_controller_input_message`](../../tu/interfacelibxbox/gui_screen_alpha_motd.cpp#L167)

Three screens here belong to the public test versions of the game: the legal notice, the message of the day and the "closed" notice. The fourth, named after an editor for that message, is in fact the box Forge shows before the first save of a map in a session: A goes on to save, B closes.

## During and after a match

### The report after a match

**Understood** · [`c_gui_screen_carnage_report::setup_pages`](../../tu/interfacelibxbox/gui_screen_carnage_report.cpp#L291)

A multiplayer report shows only finished results and closes if there are none. A campaign report reads the scores of the mission itself. A multiplayer report has pages for results, carnage, kill breakdown and field stats, plus the objectives page that belongs to the game type; a campaign report has its own five. Which numbers stand on which page is data. "Other" kills are all kills minus weapon, melee and grenade kills. The top medals are at most three, chosen by importance rather than by number, and normally not two of equal importance ([`c_gui_top_medals_data::initialize`](../../tu/interfacelibxbox/gui_screen_carnage_report.cpp#L1002)). The file also holds a script command for mission speech, which has nothing to do with reports.

### Between two matchmaking games

**Understood** · [`c_gui_screen_postgame_lobby::update_status`](../../tu/interfacelibxbox/gui_screen_postgame_lobby.cpp#L329)

Shows the votes to stay together, the countdown to the next match and the tip. Only the party leader can vote for the party, with X. The line at the top follows a fixed order: rematch being prepared, staying together not allowed in this playlist, not possible yet, already voted, or how to vote. Leaving asks first, except for a party leader who has not voted yet. Back opens the match report when the results are complete.

### Removing a teammate who betrayed you

**Understood** · [`c_gui_screen_boot_betrayer::boot_player`](../../tu/interfacelibxbox/gui_screen_boot_betrayer.cpp#L216)

Offered to a player who was betrayed. X asks for confirmation. Whether it is still allowed is checked again at that moment. On the host the player is removed at once; on another machine a request goes to the host. Closing the box without removing anyone starts a period of grace. Every removal is also counted in the settings stored on this machine, and that count goes down with time.

### Whose view you are watching

**Understood** · [`c_camera_list_datasource::populate`](../../tu/interfacelibxbox/gui_screen_observer_camera_list.cpp#L82)

The list of players on your team that a waiting player can watch. It is built again on every update and takes no input itself. It closes once the player has a body again, except while a film plays.

### The campaign's terminals

**Understood** · [`gui_screen_terminal_update_text_scroll`](../../tu/interfacelibxbox/gui_screen_terminals.cpp#L192)

Each terminal holds a separate set of texts and pictures for every difficulty. The main text is typed line by line, later pages faster than the first, across up to five text areas. Messages at the start and end sweep from alien symbols into readable words ([`gui_screen_terminal_update_translation`](../../tu/interfacelibxbox/gui_screen_terminals.cpp#L377)). The opening message stays for 20 seconds. In the last second and a half its words turn back into alien symbols, and then the main text starts.

## Forge and theater

### Placing an object in Forge

**Understood** · [`c_sandbox_object_menu_screen_widget::handle_list_item_chosen`](../../tu/interfacelibxbox/gui_screen_sandbox_menu.cpp#L562)

The categories, objects and prices come from the map's own lists. Objects that do not suit the game type of the map are left out. Choosing one does not create it here: a request goes into the action queue that all machines share, so each does the same thing at the same moment. The menu remembers the last category and object. X with no menu open brings up the properties of the object held or pointed at, or this menu when there is none ([`c_sandbox_budget_summary_screen_widget::handle_global_messages`](../../tu/interfacelibxbox/gui_screen_sandbox_menu.cpp#L926)).

### The properties of a Forge object

**Understood** · [`c_sandbox_object_properties_screen_widget::show_only_necessary_fields`](../../tu/interfacelibxbox/gui_screen_object_properties_menu.cpp#L323)

The rows depend on the kind of object: a weapon has spare clips, a teleporter a channel, a goal area a shape and size. Spare clips, teleporter channel and spawn order share one stored value. A new shape resets its sizes to one. The change is sent as a request to the shared action queue, not made here. In this code the field named teleporter channel is really the kind of object.

### The theater controls

**Understood** · [`c_saved_film_control_pad::update_enabled_menu_items`](../../tu/interfacelibxbox/gui_screen_saved_film_control_pad.cpp#L79)

Decides which buttons can be used from the state of the film and of clip recording. A clip needs a multiplayer film, one local player and someone signed in, and cannot start at the very first moment. A screenshot needs one local player, a storage device and no upload in progress. When a clip is finished, the save screen opens. Leaving asks first, and asks again while something is being uploaded.

### Taking a screenshot

**Understood** · [`c_saved_film_take_screenshot::update`](../../tu/interfacelibxbox/gui_screen_take_screenshot.cpp#L318)

Works in steps: draw the picture at 1920 by 1080 (1536 by 1152 on a screen that is not wide) with the film paused, wait for the graphics chip, let the player save, name or throw away, write the file, then, if the player is online with a Live account, send a copy to the service. That is not the File Share upload. The "saving" box should stay for at least a second and a half, but the start time it compares with is never set in this source. Names and texts start from a standard form, and a name already in use gets a number.

## The Start menu

### The frame of the Start menu

**Understood** · [`c_start_menu_screen_widget::load_pane`](../../tu/interfacelibxbox/gui_screen_start_menu.cpp#L276)

The frame has two main pages: one for the present game and one for settings. On the main menu the first is Headquarters instead. Every page is a screen inside this one, and the way back is remembered, up to eight pages deep. Which game page opens depends on what is running: a film, campaign, Forge or multiplayer. Opening it stops a film; it pauses campaign only when no other machine is in the game. A player's service record or File Share can be opened directly only from the main menu. On PC, leaving Settings and quickly returning no longer picks up the copy that is closing.

### What every Start menu page shares

**Understood** · [`c_start_menu_pane_screen_widget::handle_list_item_chosen`](../../tu/interfacelibxbox/start_menu_pane_screen_widget.cpp#L155)

Choosing a row follows its data: open another page, open a list beside it, or show a message. Only when none of these is given does the page's own code act. Start and B are passed to the frame, and on the first page so are left and right, which switch between the two main pages. On PC, the pages added by this port are accepted here too.

### The pause menu in campaign

**Understood** · [`c_start_menu_game_campaign::initialize_datasource`](../../tu/interfacelibxbox/start_menu_game_campaign.cpp#L178)

Only the host can restart the level or go back to the last checkpoint. "Save and quit" is offered to a player who plays alone; otherwise the choice is to leave. On PC it is also offered when up to four players all play on the same PC. Restart and checkpoint put a request into the shared action queue. Saving and quitting starts the fade-out and closes the menu. The two objectives lists are filled in here. The file also handles choices on the Headquarters page. On PC, another machine in a predicted co-op game that picks restart or checkpoint is asked to leave instead, because only the host can do these.

### The pause menu in multiplayer

**Understood** · [`start_menu_game_multiplayer_handle_leave_game_choice`](../../tu/interfacelibxbox/start_menu_game_multiplayer.cpp#L271)

Which warning appears before leaving depends on the mode, on ranked or not, on whether leaving costs experience, and on whether anyone else plays on this console. Outside matchmaking the leader can end the game for the whole party. Everyone else, and everyone in matchmaking, can only leave it. A team can be changed only in a custom game whose rules allow it. In matchmaking the playlist's name and description are shown. The film and Forge pages use the same leaving code.

### The pause menu in Forge, and saving a map

**Understood** · [`start_menu_game_editor_begin_save_current_edited_variant`](../../tu/interfacelibxbox/start_menu_game_editor.cpp#L284)

"Save" writes over the file the map came from; "save as" asks for a name first and makes a new file. Both prepare a complete copy with the objects every game type needs, write it in the background and make it the map of the next Forge session. Entering or leaving edit mode, changing the game type and resetting the map are requests to the shared action queue. Only the leader can reset the map or end the session, and since Title Update 2 edit mode can be limited to the leader.

### The pause menu in theater

**Understood** · [`c_start_menu_game_saved_film::handle_list_item_chosen`](../../tu/interfacelibxbox/start_menu_game_saved_film.cpp#L165)

The leader can stop the film for everyone; others can only leave the party. If something is being uploaded, the question says so, and the upload is stopped after a yes. This page opens under a name that suggests co-op ([`c_window_manager::allocate_named_screen`](../../tu/interfacelibxbox/user_interface_window_manager.cpp#L1490)).

### Headquarters and the service record

**Understood** · [`c_gui_start_menu_hq_service_record_pane::update`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record.cpp#L392)

Two pages. Headquarters shows the news text and picture, downloaded from the server in the player's language and asked for again when the game renews the service's web addresses. The service record shows a player from details handed to it, not from the server: rank, skill, experience, what the next rank needs, and the four insignia. The character on it is posed with that player's armour.

### The Settings page and the screenshot list

**Understood** · [`c_gui_start_menu_hq_screenshots::update`](../../tu/interfacelibxbox/start_menu_settings.cpp#L715)

The Settings page is a list from the data. Appearance can be changed only on the main menu. The service tag must be one letter and two digits, and a tag on a list of refused ones is not taken. The same file holds the list of saved screenshots, which loads one small picture at a time and reuses those already loaded. On PC, this port's pages and a reset row are added to the list.

## Settings

### Controls, voice, display and film settings

**Understood** · [`c_start_menu_settings_controls::handle_controller_input_message`](../../tu/interfacelibxbox/start_menu_settings_controls.cpp#L1077)

Four settings pages in one file. Choosing a value writes it to the player's profile at once. Brightness is applied while the list is open, and goes back if the player leaves without choosing. Brightness and subtitles belong to the machine, not to the player. The voice page warns when the platform's own voice settings disagree. The starting values for a new profile are taken from the player's platform preferences here. Nothing else in this source reads the three switches for saving films automatically. On PC, the controls page gains this port's rows and a keyboard view.

### Choosing a button layout

**Understood** · [`c_start_menu_settings_controls_button::handle_controller_input_message`](../../tu/interfacelibxbox/start_menu_settings_controls_button.cpp#L31)

Opens on the layout now in use. A stores the highlighted layout in the profile and closes the page.

### Choosing a stick layout

**Understood** · [`c_start_menu_settings_controls_thumbstick::handle_controller_input_message`](../../tu/interfacelibxbox/start_menu_settings_controls_thumbstick.cpp#L32)

The same page for the stick layout: it opens on the one in use, and A stores the highlighted one and closes.

### The appearance page

**Understood** · [`c_start_menu_settings_appearance::update_render_state`](../../tu/interfacelibxbox/start_menu_settings_appearance.cpp#L36)

A small file: it tints the page in the player's first colour and switched one row off in a test version. Changing the voice and the service tag is handled in [`c_start_menu_settings_appearance::handle_list_item_chosen`](../../tu/interfacelibxbox/start_menu_settings.cpp#L1246).

### Choosing colours

**Understood** · [`c_start_menu_settings_appearance_colors::handle_controller_input_message`](../../tu/interfacelibxbox/start_menu_settings_appearance_colors.cpp#L470)

Six colours: three for armour and three for the emblem. The character shows the highlighted colour before it is chosen; A stores it, B goes back to the stored one. X switches the second part of the emblem on or off. The film camera settings page is also in this file. On PC, the extra colours are part of the grid, and a stored extra colour shows as white when the option is off.

### Choosing an emblem

**Understood** · [`c_start_menu_settings_appearance_emblem::handle_list_item_chosen`](../../tu/interfacelibxbox/start_menu_settings_appearance_emblem.cpp#L106)

Two lists, one for the shape in front and one for the shape behind. Left and right move between them. A choice is stored at once. X switches the second part of the front shape, unless the profile is being saved at that moment.

### Choosing armour

**Understood** · [`c_start_menu_settings_appearance_model::update_model_widget`](../../tu/interfacelibxbox/start_menu_settings_appearance_model.cpp#L301)

Spartan or Elite, then helmet, two shoulders and body. The pieces come from the game's data for that character. A locked piece is either shown as "locked" or left out completely, as its data says. The character wears the highlighted piece before it is chosen; for a locked one it wears the first piece in the list. A locked piece cannot be chosen.

## File Share, screenshots and transfers

### A player's File Share

**Understood** · [`c_gui_start_menu_hq_service_record_file_share::update`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share.cpp#L1158)

Lists the places in a File Share, asked from the server when the page opens and again when a transfer or the owner's subscription changes. A place holds a file, a transfer in progress or nothing. Files being uploaded already count towards the space used. An empty place starts an upload only for the owner, and only with space left. The same page shows Bungie's own shares, which use reserved player numbers. If nobody is signed in or no cache drive is ready, it says which is missing.

### Sharing a file: choosing the kind

**Understood** · [`c_gui_start_menu_hq_service_record_file_share_choose_category::handle_list_item_chosen`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share_choose_category.cpp#L133)

Film, clip, map, screenshot or game type. Uploading needs a cache drive, a player signed in online who is not a guest, and either a full online account or Bungie's subscription ([`gui_start_menu_hq_service_record_file_share_user_meets_file_share_requirements_for_upload`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share_choose_category.cpp#L89)). The page closes when that stops being true.

### Sharing a file: choosing the file

**Understood** · [`c_gui_start_menu_hq_service_record_file_share_choose_item::update_prepare_to_upload`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share_choose_item.cpp#L269)

Lists the player's undamaged files of that kind. Files too large for the space left are greyed out and refused. X changes a file's name or description. Before the upload is put in line, the name and description go through the platform's text check, and each has its own message when it is refused.

### What you can do with a shared file

**Understood** · [`gui_start_menu_hq_service_record_file_share_item_selected_update_prepare_to_download`](../../tu/interfacelibxbox/gui_start_menu_hq_service_record_file_share_item_selected.cpp#L634)

Anyone can download the file, recommend it or view a screenshot; the owner can also delete it. A download needs free space for the file plus one megabyte. If the name is already taken, the player can choose another. The copy gets a new number of its own, and the transfer code does the rest. A recommendation is written in up to twelve languages, so that the other player can read it in their own. A check that the owner is a friend is still here, but nothing starts it.

### The list of transfers

**Understood** · [`c_gui_start_menu_hq_transfers::update`](../../tu/interfacelibxbox/gui_start_menu_hq_transfers.cpp#L306)

Shows what the transfer code reports: each file, its state and how far it is. Transfers only run on the main menu, so during a game the page says they are paused ([`online_file_manager_is_running`](../../tu/networkinglibxbox/online_files.cpp#L705)).

### Cancelling or moving up a transfer

**Understood** · [`c_gui_start_menu_hq_transfers_item_selected::handle_list_item_chosen`](../../tu/interfacelibxbox/gui_start_menu_hq_transfers_item_selected.cpp#L92)

Two choices: cancel, which removes the waiting files, or put it first. The second is not offered for the transfer that is already first.

### Changing or deleting a screenshot

**Understood** · [`c_gui_start_menu_hq_screenshots_options::update`](../../tu/interfacelibxbox/gui_start_menu_hq_screenshots_submenu.cpp#L97)

Renames a screenshot, changes its description or deletes it after a question. Each runs in the background. If that takes more than half a second, a "please wait" box appears and stays for at least three seconds.
