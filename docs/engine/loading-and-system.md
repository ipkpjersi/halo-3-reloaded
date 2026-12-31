# How maps, memory and the system work

This page explains how the game starts, how a map gets into memory, how textures and sounds come in while you play, and what happens in a crash. Look up a single file in [the loading, memory and system file reviews](loading-and-system-reviews.md). Which systems start and stop with a map is on [its own page](lifecycle.md).

A **thread** is a worker inside the program; several work at the same time. A **resource** is a texture, a model or a sound recording that is loaded only when needed.

## The short version

1. The game takes nearly all its memory at the start and divides it itself. Almost nothing is asked for later.
2. That memory is used in layers. When a map ends, its layer is taken off as a whole.
3. A map file has two halves. Definitions are read at once; textures, models and sounds come in while you play.
4. Moving the game on and drawing it happen at the same time. Drawing uses a copy of the game's state.
5. Slow work goes to one background worker, one small step at a time.

## Start and end of the program

[`main`](../../tu/blamlibxbox/shell_xenon.cpp#L176) takes about 420 MB, starts every part in order, and runs the main loop. At the end it closes them again, roughly in the opposite order.

| Thread | Work |
| --- | --- |
| Main | Moves the game on |
| Drawing | Draws the last finished state |
| Files | Reads and writes |
| Sound | Keeps recordings supplied |
| Network tests | Sends test files, when a test build asks for it |
| Three more | Named for measuring, logging and the network, but without any work in this source |

They are all listed in [`start_thread`](../../tu/blamlibxbox/threads.cpp#L296). Most locks and signals between them come from one fixed list ([`internal_critical_section_enter`](../../tu/blamlibxbox/synchronization.cpp#L168)).

## Loading a map

1. [`main_loading_get_action`](../../tu/blamlibxbox/loading.cpp#L103) decides what to fetch next. It does that before you ask: the main shared file, the menu, the opening mission if it is set to start, the shared campaign file, then the likely next map.
2. On the console [`cache_file_copy_do_action`](../../tu/blamlibxbox/cache_files_windows.cpp#L1421) copies the map from the disc to the hard drive. The beginning of the file is written last, so half a copy never counts.
3. [`scenario_tags_load`](../../tu/blamlibxbox/cache_files.cpp#L871) checks the beginning, the build and the size. It then reads the definitions to a fixed place and checks Bungie's signature over them.
4. Every system prepares itself for the map ([in this order](lifecycle.md)).
5. The first part of the map asks for its resources, and the loading screen stays until they are there.

A map that fails a check is not used. On PC the setting for modded maps skips the signature and the size limit.

## Resources while you play

A map holds far more than fits in memory.

| Order | Step | Start at |
| --- | --- | --- |
| 1 | Which parts of the map are active, and what do they need? | [`cache_file_tag_resource_runtime_manager_idle`](../../tu/blamlibxbox/cache_file_tag_resource_runtime.cpp#L3263) |
| 2 | Mark what is needed. The rest may go, but stays while there is room | [`adopt_necessary_resources`](../../tu/blamlibxbox/tag_resource_cache_control.cpp#L453) |
| 3 | Read the next page and check it | [`tag_resource_page_datum_validate_buffer`](../../tu/blamlibxbox/tag_resource_cache_paging.cpp#L558) |
| 4 | Make room if needed: what was used longest ago goes first | [`lruv_cache_find_hole`](../../tu/blamlibxbox/lruv_cache.cpp#L308) |
| 5 | Publish a new list of what is ready | [`publish_access_cache`](../../tu/blamlibxbox/tag_resource_cache_thread_lock.cpp#L31) |

Many resources have a coarse part that is required and a finer part that is optional. The coarse one comes first. Anything used in the present frame is never thrown out.

## Memory

| Kind | Used for | Start at |
| --- | --- | --- |
| Layers | Everything large. Taken off layer by layer | [`_physical_memory_malloc`](../../tu/blamlibxbox/physical_memory_map.cpp#L48) |
| Numbered lists | Players, objects, effects and almost everything else | [`datum_new`](../../tu/blamlibxbox/data.cpp#L74) |
| Tidy box | The changing data of objects. Can be pushed together | [`memory_pool_compact`](../../tu/blamlibxbox/memory_pool.cpp#L226) |
| Stores | Resources, sounds, letters. Always full, the oldest goes | [`lruv_cache_find_hole`](../../tu/blamlibxbox/lruv_cache.cpp#L308) |
| For good | Things that live as long as the program | [`runtime_state_malloc`](../../tu/blamlibxbox/runtime_state.cpp#L69) |

The numbered lists explain much of this source. A reference to a player or an object is a place plus a serial number. If the thing is gone, the serial number does not fit any more, and the reference counts as empty. They also set the limits of the game: when a list is full, nothing new is made.

All of the game's own state sits in one block. That is what makes checkpoints, films and the copy for drawing possible: copying the block copies the game ([checkpoints and films](game-rules.md#checkpoints-and-films)).

## Two workers, one game

[`c_restricted_memory::mirror_contents`](../../tu/blamlibxbox/restricted_memory.cpp#L114) copies the state after a step, and the drawing thread uses the copy. The shared memory is divided into regions, and a thread asks for one before it touches it ([`restricted_region_lock_primary`](../../tu/blamlibxbox/restricted_memory_regions.cpp#L75)). A picture is therefore always a little behind the game.

[`main_time_update`](../../tu/blamlibxbox/main_time.cpp#L266) decides how much time has passed. On the console it counts refreshes of the screen. One step is never more than ten seconds.

## Text, fonts and films

- Words are kept per language in the map, and only one language is loaded ([`security_validate_hash`](../../tu/blamlibxbox/text_group.cpp#L93)).
- Letters are read in pages of 32 KB, and only those used last stay ([`font_package_get`](../../tu/blamlibxbox/font_cache.cpp#L655)). If the package itself can not be opened, the game stops with an error.
- Films can be opened ahead of time so that they start at once ([`bink_playback_start_internal`](../../tu/blamlibxbox/bink_playback.cpp#L775)).

## When it crashes

1. The thread that crashed lets go of its locks and waits ([`thread_execution_crash_handler`](../../tu/blamlibxbox/threads.cpp#L209)). Only the first crash is kept.
2. All other threads are held ([`suspend_non_calling_threads`](../../tu/blamlibxbox/retail_minidump_info_provider.cpp#L66)).
3. A report is written with the threads, parts of the memory and the whole state of the game ([`xenon_minidump_get_game_state_region`](../../tu/blamlibxbox/xenon_minidump.cpp#L18)).

This is the original code for the console. The PC version has its own crash reports outside `tu/`.

## Where to look

| Question | Start at |
| --- | --- |
| Why does this map not load? | [`scenario_tags_load`](../../tu/blamlibxbox/cache_files.cpp#L871) |
| Why is this texture blurred? | [`populate_access_cache`](../../tu/blamlibxbox/tag_resource_cache_address_cache.cpp#L89) |
| Why does the game stop for a moment in a new area? | [`cache_file_tag_resource_runtime_manager_idle`](../../tu/blamlibxbox/cache_file_tag_resource_runtime.cpp#L3263), then [`async_work_function`](../../tu/blamlibxbox/async.cpp#L217) |
| Why was nothing created? | [`datum_new`](../../tu/blamlibxbox/data.cpp#L74): the list may be full |
| Is this save from a version that fits? | [`shell_build_string_is_compatible`](../../tu/blamlibxbox/shell.cpp#L40) |
| Why is a letter missing? | [`font_package_get`](../../tu/blamlibxbox/font_cache.cpp#L655) |
| Where does this line break come from? | [`utf32_can_line_break`](../../tu/blamlibxbox/unicode.cpp#L486) |
| How is this value packed for the network? | [`c_bitstream::write_axes`](../../tu/blamlibxbox/bitstream.cpp#L238), [`quantize_real`](../../tu/blamlibxbox/real_math.cpp#L290) |
| Is this random number shared by all machines? | [`_distriubuite_vector_in_cone3d`](../../tu/blamlibxbox/random_math.cpp#L1150) and the seed that is passed to it |

## Names that mislead

| Name | What it really means |
| --- | --- |
| `cache_files_windows`, `files_windows` | The console's version. "Windows" is only the kind of functions used |
| `game_state_xenon` | Checkpoint files, and also the beginnings of map files |
| `ice_cream_flavor_available` | This skull is on |
| `runtime_state` | Memory for things that last as long as the program, not the state of the game |
| `xbox_minidump`, `xenon_minidump` | Crash reports of the console. PC reports are made elsewhere |
| `tls_…` | Data of one thread. The drawing thread sees its copy under the same name |

## Left in the source

- [`watch_object`](../../tu/blamlibxbox/watch_window.cpp#L26) always answers that it failed to get information.
- [`c_datamine::c_datamine`](../../tu/blamlibxbox/data_mining.cpp#L6) is called at many places to note what happens, and throws the note away.
- The part that turns script text into something the game can run is not in the release. Only ready-made scripts work.

## Evidence limits

This comes from reading the source at this revision. Nothing was measured, no map was loaded, and no crash was caused for it. Sizes and times are the ones written in the code, mostly for the console; the 64-bit version often uses larger ones. How the PC version draws, plays sound, reads files and reports crashes is under `port/` and not covered.
