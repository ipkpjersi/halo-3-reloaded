# Loading, memory and system file reviews

One entry per file for 85 files. [How maps, memory and the system work](loading-and-system.md) shows how they fit together.

**Understood** means the callers, inputs, effects and limits of the described behaviour were traced in the source. It does not mean every function in the file was followed, and nothing here was run. "On PC" and "the port" mark what this port changed; everything else describes the original code as reconstructed here. Values that come from a map file were not examined.

## Work done in the background

### One worker for slow jobs

**Understood** · [`async_work_function`](../../tu/blamlibxbox/async.cpp#L217)

Slow jobs such as reading files are given to one worker thread, so that the game does not have to wait. There is room for 25 jobs. The list is kept in order of importance, and the worker takes the first job, does one step of it and looks again. That way a new and important job does not have to wait until a long one is finished.

### Reading and writing files in steps

**Understood** · [`async_compare_tasks`](../../tu/blamlibxbox/async_helpers.cpp#L1383)

The jobs themselves: read, write, copy, create, delete, and ask for a size. A copy reads up to 128 KB at a time and uses two buffers, so one can be filled while the other is written. Reads that wait at the same importance are kept in the order in which they lie in their files, so a new one goes in between its neighbours. This saved a DVD drive a lot of moving about.

### Requests to the console itself

**Understood** · [`overlapped_update`](../../tu/blamlibxbox/async_xoverlapped.cpp#L272)

Signing in, looking up players, handling downloaded content and similar requests go to the console's own services. Up to 64 can be remembered and at most 3 run at the same time. Each frame this looks at which are finished and starts the next.

### Memory for those requests

**Understood** · [`c_fallback_optional_cache_backend::initialize`](../../tu/blamlibxbox/async_xoverlapped_memory.cpp#L159)

The requests share one block of memory of a fixed size. Optional stores have separate memory. Where that comes from and how big it is depends on where you are, for example in the menu or in a game.

## Opening and copying maps

### Which map to fetch next

**Understood** · [`main_loading_get_action`](../../tu/blamlibxbox/loading.cpp#L103)

While you are in the menu or play, the game prepares what probably comes next. The main shared file comes first, then the menu. Next comes the opening mission if it is the one set to start, then the shared campaign file, and at last the next mission or the chosen map. While matchmaking is searching it names no map. In the same file [`main_load_map_with_insertion_point`](../../tu/blamlibxbox/loading.cpp#L209) loads a map while the loading screen stays on.

### Opening a map file

**Understood** · [`scenario_tags_load`](../../tu/blamlibxbox/cache_files.cpp#L871)

A map is checked before it is used. The beginning must be correct, the build must be one of those accepted and the size may not be over the limit for that kind of map: about 150 MB for multiplayer and 500 MB for campaign. After that the definitions are read to a fixed place in memory, and Bungie's signature over them is checked. If anything is wrong the map is not used. The game then also clears its note of which version its stored map copies belong to. On PC the setting for modded maps lifts the size limit and the signature check.

### Copying maps to the hard drive

**Understood** · [`cache_file_copy_do_action`](../../tu/blamlibxbox/cache_files_windows.cpp#L1421)

On the console, maps are copied from the disc to the hard drive because that is faster. There is room for ten multiplayer maps, two missions, the menu and two shared files. A copy is made in steps and its beginning is written last, so a half copy never counts as a map. A map that failed three times is not tried again by itself. An update by itself does not throw the copies away in this version, because the running version is always on its own list of versions that fit. On PC maps are read where they are, and nothing is copied or deleted.

### Checking while reading

**Understood** · [`try_to_decompress_another_buffer`](../../tu/blamlibxbox/cache_file_bulk_reader.cpp#L665)

Reads a large part of a map in several pieces at the same time. The pieces may arrive in any order, but the check sum is calculated in the right order.

### Is this really from Bungie

**Understood** · [`security_rsa_compute_and_verify_signature`](../../tu/blamlibxbox/security_functions.cpp#L77)

Checks a signature with a public key that is inside the program. The key can only be used to check, not to make signatures. That is why a changed map can not be given a new valid signature.

### A mixed bag of basics

**Understood** · [`scenario_load`](../../tu/blamlibxbox/cseries.cpp#L526)

Mostly small helpers: comparing and printing text, finding the console's language and country, and cleaning up at the end. It also has one step of loading: a map only goes on if its campaign and map numbers are the expected ones.

### Knowing what an object will need

**Understood** · [`predicted_resources_add_all_resources_from_object_definition`](../../tu/blamlibxbox/predicted_resources.cpp#L437)

Goes through everything that belongs to an object, such as its model, its textures and its sounds, and lists what must be loaded for it. The result is used to load things a little before they come into view.

### How far along

**Understood** · [`progress_update_with_description`](../../tu/blamlibxbox/progress.cpp#L54)

A small helper that turns "this much of that much" into a percentage and passes it to whoever draws it. It is also used while a crash report is written.

## Bringing in textures, models and sounds while you play

### The manager

**Understood** · [`cache_file_tag_resource_runtime_manager_idle`](../../tu/blamlibxbox/cache_file_tag_resource_runtime.cpp#L3263)

A map has more textures, models and sounds than fit in memory. This keeps track of which parts of the map are active and which data those parts need. When the active part changes, it brings in what is missing and lets go of what is no longer used.

### Needed, or free to go

**Understood** · [`adopt_necessary_resources`](../../tu/blamlibxbox/tag_resource_cache_control.cpp#L453)

Keeps the state of each piece of data. If a part of the map needs it, it is kept. If nothing needs it any more it becomes an orphan: it stays in memory as long as there is room, and is thrown out first when there is not.

### What happens each frame

**Understood** · [`tag_resource_cache_new_idle`](../../tu/blamlibxbox/tag_resource_cache_external_access.cpp#L1507)

Finishes the reads that arrived, drops what is not used, starts the next read and changes the size of the store if asked. Bigger changes are made only while nobody else can read the list.

### A coarse and a fine version

**Understood** · [`tag_resource_cache_new_begin_tracking_resource`](../../tu/blamlibxbox/tag_resource_cache_external_access_x.cpp#L43)

Much of the data has two parts: one that must be there and one with finer detail. The required part is loaded first. The finer part follows when there is time and room. A texture that looks blurred for a moment and then turns sharp fits with this, although that was not tested.

### Reading it from the map

**Understood** · [`tag_resource_page_datum_validate_buffer`](../../tu/blamlibxbox/tag_resource_cache_paging.cpp#L558)

The data sits in the map in pages. A page is asked for in the background and, when it arrives, compared with the check sum stored in the map. When the needed part of the map changes, the store is pushed together, so that its free room is in one piece. At other times a new page takes the place of pages nobody needs, or has to wait.

### The list of what is ready

**Understood** · [`populate_access_cache`](../../tu/blamlibxbox/tag_resource_cache_address_cache.cpp#L89)

Makes a list with the address of everything that can be used now. If the fine version is there it is taken, otherwise the coarse one.

### How large that list is

**Understood** · [`get_total_unaligned_raw_size`](../../tu/blamlibxbox/tag_resource_cache_access_cache.cpp#L17)

Small helpers that calculate how much memory the list of ready data needs and give each part of the list its place in that memory.

### Changing the list safely

**Understood** · [`publish_access_cache`](../../tu/blamlibxbox/tag_resource_cache_thread_lock.cpp#L31)

Several threads read the list at the same time. A new list is put beside the old one, and each thread goes on with the old one until it is done with its work. Nothing is taken away while someone still uses it.

### Who is reading right now

**Understood** · [`unlock_access_for_current_thread_internal`](../../tu/blamlibxbox/tag_resource_threading.cpp#L16)

Every thread says when it starts to use the data and when it stops. This is the part that says it stops.

### From places in a file to places in memory

**Understood** · [`tag_resource_internals_fixup_manually_for_cache`](../../tu/blamlibxbox/tag_resource_internals.cpp#L90)

Data in the map can not know where it will end up in memory, so it says "so many bytes from the start". After loading, this changes these into real addresses.

### Making model data ready to draw

**Understood** · [`tag_d3d_vertex_buffer_fixup`](../../tu/blamlibxbox/tag_vertex_buffers.cpp#L11)

After model data is loaded, or moved, the graphics side is told where the points and triangles are now.

### Making textures ready to draw

**Understood** · [`tag_d3d_texture_fixup`](../../tu/blamlibxbox/bitmap_group_xenon_interop.cpp#L146)

The same for textures. Two small textures can be packed together into one block on the console; this takes them apart again.

## Ways to keep memory

### Memory in layers

**Understood** · [`_physical_memory_malloc`](../../tu/blamlibxbox/physical_memory_map.cpp#L48)

At the start the game takes nearly all memory and then divides it itself. The memory is used in layers: first what is needed always, on top of that what belongs to the game, then what belongs to the map, and so on. A layer can be taken off in one go. So when a map ends, everything that belonged to it is gone and nothing can be forgotten.

### Memory that stays for good

**Understood** · [`runtime_state_malloc`](../../tu/blamlibxbox/runtime_state.cpp#L69)

A block of about 3 MB, or 6 MB on 64-bit, for things that live as long as the program. It is handed out from front to back and never returned.

### Throwing out what was used longest ago

**Understood** · [`lruv_cache_find_hole`](../../tu/blamlibxbox/lruv_cache.cpp#L308)

Used for stores that are always full. To make room it looks for a stretch of memory by age, by how little is wasted, or by a mix of both. What was used in this frame, or is locked, is never thrown out. For letters the frame before counts too.

### A box that can be tidied

**Understood** · [`memory_pool_compact`](../../tu/blamlibxbox/memory_pool.cpp#L226)

A block for pieces of different sizes, such as the changing data of objects. Pieces are reached through a reference, so they can be moved. That makes it possible to push them together when there are too many small gaps.

### The numbered lists used everywhere

**Understood** · [`datum_new`](../../tu/blamlibxbox/data.cpp#L74)

Players, objects, effects and almost everything else live in lists with a fixed number of places. A reference has two parts: the place and a serial number. When something is removed and the place is used again, the serial number is different. An old reference is then noticed instead of pointing to the wrong thing.

### Finding things by name or value

**Understood** · [`hash_table_add`](../../tu/blamlibxbox/hashtable.cpp#L33)

A table for looking things up quickly. The function shown here corrects the links in it after the table was moved to another place in memory.

### Several lists in one block

**Understood** · [`allocate_list_contiguous`](../../tu/blamlibxbox/contiguous_allocation.cpp#L27)

Calculates how much several lists need together, asks once for memory and gives each its own part.

### Memory for the network's small pieces

**Understood** · [`NewArea`](../../tu/blamlibxbox/rockall_heap.cpp#L147)

The network code needs memory in many small pieces, for messages and events. It gets a heap of its own with a fixed size, handed out in pages of 4 KB, so it can not use up the memory of the rest of the game.

### A still picture of the game for drawing

**Understood** · [`c_restricted_memory::mirror_contents`](../../tu/blamlibxbox/restricted_memory.cpp#L114)

Moving the game on and drawing it happen at the same time in two threads. If drawing looked at the live game, half of it could already have moved. So the state is copied at a fixed moment and drawing uses the copy.

### Who may touch which part

**Understood** · [`restricted_region_lock_primary`](../../tu/blamlibxbox/restricted_memory_regions.cpp#L75)

The shared memory is divided into numbered regions. A thread has to ask for a region before it uses it, and says when it is done. Drawing asks for the copy, the game for the real one.

### Many readers or one writer

**Understood** · [`c_read_write_lock::write_lock`](../../tu/blamlibxbox/read_write_lock.cpp#L28)

Many threads may read at the same time, but someone who wants to change something must be alone. The writer takes the place of every reader one by one, and then knows that nobody is left.

## Putting a frame together

### One frame from start to finish

**Understood** · [`main_render`](../../tu/blamlibxbox/main_render.cpp#L1380)

Draws a crash message, the loading screen or the game. For the game it goes through each player's part of the screen, and then the picture waits for the right moment to be shown on the television. The ring that fills up while a mission loads is drawn here too. It is smoothed, so it does not jump when a large part is finished.

### How much time has passed

**Understood** · [`main_time_update`](../../tu/blamlibxbox/main_time.cpp#L266)

Calculates how far the game should move on. On the console, time is counted in refreshes of the screen, so movement and picture stay in step. One step is never longer than ten seconds, however long the game was held up. On PC an ordinary clock can be used instead.

### Pictures larger than the screen

**Understood** · [`composite_single_tile`](../../tu/blamlibxbox/main_screenshot.cpp#L202)

A big picture is made from tiles. The same moment is drawn again for each tile with the camera aimed at another part of the picture. Blur in the distance is made stronger to match the larger size.

### Named points on a model

**Understood** · [`render_model_get_markers_by_group_index`](../../tu/blamlibxbox/render_models.cpp#L34)

A model has named points, for example where a weapon is held or where smoke comes out. This finds them for the parts of the model that are used right now, and can mirror them for the other hand.

### A stopwatch

**Understood** · [`c_stop_watch::start`](../../tu/blamlibxbox/profiler_stopwatch.cpp#L24)

Measures how long something takes. It can be paused and started again, and then goes on from where it was.

## Pictures and films

### Playing films

**Understood** · [`bink_playback_start_internal`](../../tu/blamlibxbox/bink_playback.cpp#L775)

Plays the films of the menu and the story, and draws them over the screen. A film can be opened ahead of time so that it starts at once. It has its own part of the memory. When nobody touches the menu for a while, one of three films is played.

### Picking a picture from a set

**Understood** · [`bitmap_group_get_bitmap_index_from_sequence`](../../tu/blamlibxbox/bitmap_group.cpp#L204)

Several pictures can be kept together and be used as a series, for example for an animated icon. This finds the right one for a moment in the series.

### Describing a picture

**Understood** · [`bitmap_2d_initialize`](../../tu/blamlibxbox/bitmaps.cpp#L97)

Fills in the description of a new picture: its size and its kind. The number of smaller versions is always set to none.

### The colour of one point

**Understood** · [`bitmap_2d_xenon_get_real_pixel`](../../tu/blamlibxbox/bitmap_xenon.cpp#L44)

Lets the game look up the colour at one point of a picture. That is slow, so it is meant for few points, such as reading the light that falls on an object from the stored lighting of the map.

### Reading the console's picture formats

**Understood** · [`bitmap_2d_xenon_get_real_pixel`](../../tu/blamlibxbox/bitmap_xenon_cache_builder.cpp#L121)

The actual work for that lookup: the console keeps pictures in a shuffled order and packed in several formats, and this finds the point and unpacks it.

### Unpacking a small block

**Understood** · [`decode_xenon_dxt5a_block_single_pixel`](../../tu/blamlibxbox/s3tc.cpp#L20)

Pictures are packed in blocks of four by four points. This unpacks one point of a block in one of those formats.

## Text

### The words of the game

**Understood** · [`security_validate_hash`](../../tu/blamlibxbox/text_group.cpp#L93)

All words are kept per language in the map, and only the language in use is loaded. The loaded words are compared with check sums from the map. The rest of the game asks for a word by its name and gets it in the right language.

### Letters for each language

**Understood** · [`font_load_callback`](../../tu/blamlibxbox/font_group.cpp#L367)

Loads the package of letters. Languages such as Japanese, Korean and Chinese need their own package. Letters are stored packed and are unpacked here when they are needed.

### Letters that are used now

**Understood** · [`font_package_get`](../../tu/blamlibxbox/font_cache.cpp#L655)

A package is too large to keep in memory. It is read in pages of 32 KB and only the pages used last are kept. When the package can not be opened or its first part is bad, the game tries again three times and then shows an error and stops. A single page that can not be read only leaves its letters out.

### From words to a line on the screen

**Understood** · [`c_draw_string::build_one_line_of_text_to_draw`](../../tu/blamlibxbox/draw_string.cpp#L694)

Goes through a text letter by letter. Codes in the text can change the colour, the font or the place on the line. If a line is full and the text may wrap, it goes on at the next line, if possible after a whole word. Other text is cut off at the edge.

### Text in every language

**Understood** · [`utf32_can_line_break`](../../tu/blamlibxbox/unicode.cpp#L486)

Helpers for text that is not only made of plain letters. They convert between ways to store text and know where a line may be broken. Japanese and Chinese are written without spaces, so other rules are used there.

### Text with marks in it

**Understood** · [`c_xml_parser<wchar_t>::parse_text`](../../tu/blamlibxbox/xml_parser.cpp#L161)

Reads a simple text with marks in the style of a web page. It is used for messages that come from outside the game, such as the message of the day.

## Curves and colours

### Curves made by the designers

**Understood** · [`c_function_definition::evaluate_legacy`](../../tu/blamlibxbox/function_definitions.cpp#L134)

Much in the game follows a curve that was drawn by a designer: how an effect fades, how a sound changes with speed. There are eleven kinds, from a fixed value to a curve with several parts. This calculates the value at one point.

### Flicker, waves and soft starts

**Understood** · [`periodic_function_evaluate`](../../tu/blamlibxbox/periodic_functions.cpp#L1365)

Shapes that repeat, such as a wave or a flicker, and shapes that go from one value to another. They are ready-made tables of 1,024 steps inside the program, and the game only looks values up and blends between two of them.

### Mixing colours

**Understood** · [`rgb_colors_interpolate`](../../tu/blamlibxbox/color_math.cpp#L122)

Mixes two colours. It can do that straight, or by going round the colour circle, which keeps the mix from turning grey.

## The system underneath

### Where the program begins

**Understood** · [`main`](../../tu/blamlibxbox/shell_xenon.cpp#L176)

The very first function. It takes about 420 MB of memory at once, starts every part of the game in order, runs the main loop until the game ends and then closes the parts again, roughly in the opposite order. It also finds out if the game runs from a disc.

### Which versions fit together

**Understood** · [`shell_build_string_is_compatible`](../../tu/blamlibxbox/shell.cpp#L40)

Maps and saves carry the name of the build that made them. This has the list of builds that are accepted: the game on the disc, both title updates and one build between them.

### The workers and what each one does

**Understood** · [`start_thread`](../../tu/blamlibxbox/threads.cpp#L296)

The game runs on several threads: the main one, one for drawing, one for files, one for sound and some for testing. When one crashes it lets go of what it holds, so that the others can still write a report. Only the first crash is kept, since later ones are often a result of it.

### Waiting for each other

**Understood** · [`internal_critical_section_enter`](../../tu/blamlibxbox/synchronization.cpp#L168)

Most locks and signals between threads are made here from one fixed list: 61 locks, 7 signals and 5 counters. A few parts, such as sound, drawing and physics, also make their own. A thread that crashed can be made to give up what it held.

### A number that threads can share

**Understood** · [`c_synchronized_long::set_bit`](../../tu/blamlibxbox/synchronized_value.cpp#L6)

Changes one bit of a shared number in one step, so that two threads can not undo each other's change.

### Naming a file

**Understood** · [`file_reference_create_from_path`](../../tu/blamlibxbox/files.cpp#L29)

The game does not use plain file names but a reference with a place and a path. These functions build one and read it.

### Reading and writing files

**Understood** · [`file_open`](../../tu/blamlibxbox/files_windows.cpp#L116)

Opening, reading, writing, finding, copying and deleting files. It can also delete a folder with everything in it. On an error it puts together a text with the file and the error number, but in this version that text is thrown away.

### Closing, and how much memory there is

**Understood** · [`system_exit`](../../tu/blamlibxbox/cseries_windows.cpp#L15)

Three small functions: an endless loop where the program stays when it is finished, one that tells how much memory there is, and one that gives the place for the picture of the screen taken at a crash.

### Did anyone press this

**Understood** · [`input_any_controller_button_down`](../../tu/blamlibxbox/input.cpp#L10)

Looks at all four controllers for one button. It is used where it does not matter who presses, such as skipping a film.

### Turning numbers around

**Understood** · [`_byte_swap_data`](../../tu/blamlibxbox/byte_swapping.cpp#L18)

The console stores the bytes of a number in the opposite order from a PC. On the console this turns them around following a description of the data. On PC it leaves them as they are.

### Packing data as small as possible

**Understood** · [`c_bitstream::write_axes`](../../tu/blamlibxbox/bitstream.cpp#L238)

Writes data bit by bit, for the network, films and saved game types. Values get only as many bits as they need. The way an object is turned takes 28 bits: 19 for up, 8 for the turn around it and 1 that says if up is simply up. When it is, only 9 bits are needed.

### Has this changed

**Understood** · [`crc_checksum_buffer`](../../tu/blamlibxbox/crc.cpp#L29)

Makes a short number from a large piece of data. If the data changes, the number almost always does too. There is a normal way and a faster one.

### Making data smaller

**Understood** · [`runtime_data_compress`](../../tu/blamlibxbox/data_compress.cpp#L263)

Packs data with a common method, for example a saved game. It can also pack and scramble a crash report while it is written, 4 KB at a time. Memory that can not be read is filled in so the report goes on.

### Scripts are already translated

**Understood** · [`hs_compile_postprocess_fast`](../../tu/blamlibxbox/hs_compile.cpp#L15)

In the finished game, mission scripts are stored in a translated form. This only connects them to their text. The part that translates a script is not in the release, so the original game can not read new ones.

### Seats by name, for scripts

**Understood** · [`hs_get_unit_seats`](../../tu/blamlibxbox/hs_unit_seats.cpp#L45)

A script can name a group of seats. For each kind of vehicle the map says which seats belong to that group. This finds them, and can keep only the empty or only the taken ones.

### Is this skull on

**Understood** · [`ice_cream_flavor_available`](../../tu/blamlibxbox/cheats.cpp#L10)

Asks if one of the main skulls is switched on. The answer is always no outside the campaign.

## Maths

### Numbers, directions and shapes

**Understood** · [`quantize_real`](../../tu/blamlibxbox/real_math.cpp#L290)

The large set of maths used everywhere: directions, distances, turning, boxes and planes. [`quantize_real`](../../tu/blamlibxbox/real_math.cpp#L290) turns a number within a range into a small whole number, which is how values are made small for the network.

### Place, turn and size

**Understood** · [`matrix4x3_multiply`](../../tu/blamlibxbox/matrix_math.cpp#L95)

Combines the place, turn and size of one thing with that of another. A hand follows an arm this way, and a gun follows the hand.

### Finding a bit

**Understood** · [`bit_vector_lowest_bit_set`](../../tu/blamlibxbox/integer_math.cpp#L38)

Four small helpers for long rows of on and off values: find the first or the last one that is on, switch off a part from the start, and count how many are on.

### Chance

**Understood** · [`_distriubuite_vector_in_cone3d`](../../tu/blamlibxbox/random_math.cpp#L1150)

Makes random numbers, directions and points. There are two series: one that is the same on all machines, for everything that matters in the game, and one that may differ, for looks. The function shown here picks a direction within a cone, as for the spread of a shot.

## Crash reports

### Writing a crash report

**Understood** · [`minidump_writer_write_system_information_stream`](../../tu/blamlibxbox/minidump_writer.cpp#L85)

Writes a report in the common Windows format: what machine it was, what each thread was doing and pieces of the memory.

### The fixed part of the report

**Understood** · [`get_minidump_header`](../../tu/blamlibxbox/minidump_provider_common.cpp#L10)

Fills in the parts that are the same in every report, such as the version of the system.

### Do not crash while reporting a crash

**Understood** · [`minidump_test_memory_readable`](../../tu/blamlibxbox/minidump_secure_writer_helper.cpp#L7)

Tests if a piece of memory can be read before it is copied into the report. Without that, a bad address would crash the program a second time.

### Stopping everything else

**Understood** · [`suspend_non_calling_threads`](../../tu/blamlibxbox/retail_minidump_info_provider.cpp#L66)

Holds all other threads, up to 63, so that nothing changes while the report is made. On the console it then collects where each one was.

### Where the report is kept

**Understood** · [`upload_minidump_start`](../../tu/blamlibxbox/xbox_minidump.cpp#L10)

Gives the name and place of the report on the hard drive. The file is always called minidump.sdmp.

### The state of the game in the report

**Understood** · [`xenon_minidump_get_game_state_region`](../../tu/blamlibxbox/xenon_minidump.cpp#L18)

Adds the whole state of the game, about 16 MB, to the report. With that, someone can see exactly what was happening.

### A report that a PC can read

**Understood** · [`change_system_info_struct_endianness`](../../tu/blamlibxbox/xenon_minidump_endian.cpp#L65)

The console stores the bytes of a number in the opposite order from a PC. This turns them around so that the report can be opened with tools on a PC.

### "Oops, something bad happened!"

**Understood** · [`upload_debug_report_progress`](../../tu/blamlibxbox/upload_debug.cpp#L32)

Shows the screen with that text while a report is written, with how far it is. It is only shown when a setting asks for it.

## Left over from making the game

### A window that watches one object

**Understood** · [`watch_object`](../../tu/blamlibxbox/watch_window.cpp#L26)

A tool for the makers to follow the values of an object. In the release only an empty shell is left, and it always answers that it failed to get information.

### Notes about what happens

**Understood** · [`c_datamine::c_datamine`](../../tu/blamlibxbox/data_mining.cpp#L6)

The game still says at many places "write this down", for example when a round ends. In the release those notes are thrown away: only empty functions are left.
