# Reviews of the file, save and system files

What stands in for the console's own system software: files, saved games, reading maps, memory, threads and clocks.

These notes cover files this project added; the original engine is described on [its own pages](README.md). "The console" is the Xbox 360 and "the port" is this PC version. The notes come from reading the source. They were not made by running the game or measuring it.

## Files and folders

### Turning console drive names into folders on the PC

**Understood** · [`port_storage_path`](../../port/sdk/kernel/storage.c#L508), [`PORT_STORAGE_PATH`](../../port/sdk/kernel/storage.h#L12)

The game still asks for files by console drive names, such as `d:` for the disc or `cache:` for scratch space. This part turns each name into a real folder. The disc is a folder with the player's own game files, and nothing can be written there. If a folder is chosen in the settings, only that one is used. Otherwise a few usual places are tried, and the first with a `maps` folder is used for the whole run. Saves, settings and scratch files go to a separate data folder in the player's own user area. The two console scratch drives become `cache0` and `cache1` inside it.

Saved games and downloads appear as extra drives while they are open, at most 16 at a time. Paths that try to climb out of their drive are refused. The file also offers safe ways to replace a data file, set a damaged one aside, or lock one so that two copies of the game do not share it.

### Swapping in modded maps, menu pictures and the other main menu

Part of [`port_mod_overlay`](../../port/sdk/kernel/storage.c#L380), [`port_mod_enumerate_info`](../../port/sdk/kernel/storage.c#L432), [`port_mythic_menu_path`](../../port/sdk/kernel/storage.c#L450).

A player can use changed maps without touching the disc folder. When the modded maps setting is on, a map in the `mods/maps` folder is opened in place of the disc map with the same name. Pictures in its `images` folder replace menu pictures, and files in its `info` folder describe extra maps. The setting is off by default, so a normal game never looks there.

A second swap covers the main menu scene. If the player picks the "mythic" menu and owns that file from the Halo 3: ODST disc, it is opened in place of the normal menu map. Its header and size are checked first. If they do not fit, the normal menu is used. The default is the classic menu. The console version has neither swap.

### Writing a file so that a crash cannot leave half of it

**Understood** · [`port_host_match_case`](../../port/sdk/kernel/storage_host.h#L30), [`port_host_write_file_atomic`](../../port/sdk/kernel/storage_windows.c#L321), [`port_host_write_file_atomic`](../../port/sdk/kernel/storage_linux.c#L351), [`port_host_write_file_atomic`](../../port/sdk/kernel/storage_macos.c#L353)

These are the basic file jobs that each system does in its own way: list a folder, make or empty one, check free space, copy, rename and lock. The most important one is the safe write. The new contents go to a temporary file, are pushed to the drive, and only then take the old file's name. After a power cut the player has the old file or the new one, never a mix.

The Linux and macOS versions do two extra things. They also push the folder itself to the drive, and they find files when only the capital letters differ. The game expects that, because the console and Windows ignore capitals. Emptying a folder never follows links to other places.

## Saved games, downloads and Forge maps

### Keeping saved games and downloads in ordinary folders

**Understood** · [`port_content_open`](../../port/sdk/kernel/content.c#L1076), [`port_content_package`](../../port/sdk/kernel/content.h#L20)

On the console, each saved film, game type, map or download is a package on the hard drive. The port keeps each package as a folder, sorted by owner, game and kind. A small header file beside it holds the full name shown in the menus. Opening a package makes its folder appear to the game as a drive. Creating, opening, listing and deleting answer the way the console does.

The port shows one storage device, called the hard drive. It lists up to 2,048 packages per owner and content type in name order. The game requests up to 151 items per profile by default, or 2,048 with Expanded Save Catalogue enabled. Odd characters in names are written in a coded form so that every system can store them.

### Finding and installing map packs

Part of [`port_install`](../../port/sdk/kernel/content.c#L565).

Downloaded map packs belong to every profile. They can be folders, or console package files that the player drops into the `dlc` folder. A package file is unpacked once into a cache folder, because the game needs ordinary files to read from while playing.

Before unpacking, the free space is checked, and every block of the package is checked while it is read. A small stamp file is written last. If the game closes halfway, the stamp is missing and the work starts again next time. A package that has changed is unpacked again. The game sees map packs as read-only and cannot delete them.

### Bringing in saves from an Xbox 360

Part of [`port_import_saved_content`](../../port/sdk/kernel/content.c#L890).

A player can copy saved packages from a console into the `import` folder. Once in each run, when the game first lists saved items for a profile, this part looks through that folder, up to six folders deep, and copies what it knows into the profile. It takes Forge maps, game types, films, clips and screenshots. It does not take campaign progress or profile settings.

Each item is unpacked into a hidden folder first and renamed when it is complete. A stamp remembers what was brought in, so an item the player later deletes does not come back. The dropped files are only read, never changed.

### Saving Forge maps as single files that can be shared

Part of [`port_forge_target`](../../port/sdk/kernel/content.c#L741), [`port_scan_usermap`](../../port/sdk/kernel/content.c#L1317).

A Forge map saved with "Save As" becomes one `.blf` file in the profile's `forge` folder, where it is easy to find and send to a friend. A shared `forge` folder in the data folder is listed too. If a console package with a map is dropped there, the map inside is written out as a `.blf` beside it.

The game itself does not know about any of this. It opens a drive with one file called `sandbox.map` in it, as on the console, and this part passes the reads and writes to the right file. Maps saved in the older folder form still work.

### Reading the console's package files

**Understood** · [`port_stfs_open`](../../port/sdk/kernel/stfs.c#L306), [`port_stfs_entry`](../../port/sdk/kernel/stfs.h#L57)

The console stores a save or a download as one large file with a small file system inside. This reader opens such a file, lists what is in it and reads it out. It never writes one.

The contents are cut into blocks of 4 KB. Tables between the blocks hold a check value for each one, so a damaged copy is noticed while it is read and refused. The reader also refuses block chains that lead outside the file, and names a PC cannot store. A chain that runs in circles cannot trap it, because it stops at the stated length. It handles packages with up to 1,024 entries that are a single file. The kind that is split over several files is not supported. [`port_content_open`](../../port/sdk/kernel/content.c#L1076) uses it for map packs. Saves from a console are read with it when the game lists saved items.

### Converting Forge maps between console and PC number order

**Understood** · [`port_forge_blf_decode`](../../port/sdk/kernel/forge_blf.c#L280), [`PORT_FORGE_FILE_SIZE`](../../port/sdk/kernel/forge_blf.h#L10), [`port_forge_write`](../../port/sdk/kernel/forge_files.c#L49)

The console stores the bytes of each number in the opposite order from a PC. A Forge map file therefore has to be turned around before the PC game can use it. This part does that both ways. It saves in the console's order, and it can also read older files that were saved in PC order.

Before a map is accepted, its parts, counts, texts and numbers are checked. A bad file is refused, not half loaded. Links to objects from the session in which the map was saved are cleared when it is opened. Renaming a map changes both places that hold the name in one safe write.

The same code converts single game types and screenshots from a console, and the headers of films fetched from the community service.

## Reading maps while playing

### Choosing how map data is read from the drive

**Understood** · [`port_cache_io_submit`](../../port/sdk/kernel/cache_io.c#L40)

Halo 3 loads parts of a map while the player moves through it. Those reads must not make the game wait. This file is the front door for them. It sends each read either to the port's own reader or to the older route, which copies the way the console's file calls worked.

The choice is the native streaming setting, which is on by default and is read at startup. An open file and all its waiting reads stay with the same reader. If one route gives trouble on a computer, the player can turn the setting off and restart.

### The port's own background map reader

**Understood** · [`port_stream_next`](../../port/sdk/kernel/map_stream.c#L196), [`port_stream_block`](../../port/sdk/kernel/map_stream.h#L31), [`port_stream_dup_fd`](../../port/sdk/kernel/map_stream_fd.inl#L3), [`run_reads`](../../port/sdk/kernel/map_stream_posix.c#L23), [`port_stream_host_start`](../../port/sdk/kernel/map_stream_windows.c#L53)

This reader takes up to 128 requests and splits each into pieces of 64 KB. A piece is first read into a private buffer and copied to the game's memory only when the game collects the result. A late or canceled read can therefore never write over memory that has a new use.

A read that gives an error or ends too early is reported to the game as failed. A piece that takes longer than 30 seconds also fails, and a message in the console suggests checking the drive or turning native streaming off.

Windows starts several reads at once and lets the system finish them. Linux and macOS use one worker thread that reads the pieces in turn.

### An older way to convert whole maps while reading

**Understood** · [`port_map_swap_after_read`](../../port/sdk/kernel/map_swap.c#L64), [`PORT_MAP_SWAP_HEADER_SIZE`](../../port/sdk/kernel/map_swap.h#L35)

Map files hold their numbers in the console's byte order. This layer was the first answer to that: it turned the map header around when it was read, and the main data right after the map's signature was checked, so the game code did not have to know.

The game code now does this conversion itself, so the layer is off. It only runs when the `HALO3_AUTO_MAP_SWAP` variable is set to 1, which is meant for tests of this folder without the full game. A player never uses it.

## Memory

### Keeping the game's memory at low addresses

**Understood** · [`port_memory_in_window`](../../port/sdk/kernel/pc_memory.h#L24), [`port_mmap_game`](../../port/sdk/kernel/pc_memory_posix.inl#L25), [`port_guest_map`](../../port/sdk/kernel/guest_memory_macos.c#L91), [`port_guest_memory_init`](../../port/sdk/kernel/guest_memory_macos.h#L12)

Halo 3 stores addresses in 32 bits, inside maps and in its own data. A modern PC program uses 64 bits. The port keeps the old size, so all memory whose address the game may store has to lie below 4 GB. These files hold the rules for which addresses may be used and search for a free place in steps of 64 KB. Two stretches in the middle stay reserved for the copy of the console's graphics memory.

On Linux the search asks the system for a fixed address in that range. Macs with Apple's own processors do not let a program use the lowest 4 GB at all. There, a block of 4 GB is reserved elsewhere, and a stored address is treated as a distance from its start.

If no free place is left, the request fails, as it does when the console runs out of memory.

### Small blocks of memory for the network and other game code

**Understood** · [`ROCKALL_FRONT_END`](../../port/sdk/kernel/rockall.cpp#L273)

The console game used a ready-made memory manager from Microsoft called Rockall. Its code is not available, so this file is a new one with the same functions. It asks the game for large areas, cuts them into the sizes that are needed, and joins neighboring free pieces again.

The areas come from the game's own memory pools, so the limits the game sets still count. A pointer that does not belong to a block in use is refused when it is handed back. Empty areas can be returned to the pool.

### Remembering which memory may be written

**Understood** · [`XPhysicalProtect`](../../port/sdk/kernel/xapi.c#L107)

The game marks some memory as read-only and later asks how it was marked. The console answers with its own flags, some of which have no match on a PC. This file changes the protection on the PC and also remembers the console's flags, so the game gets the answer it expects.

There is room for 1,024 records. If that ever runs out, the program stops with a message. The file also has an empty version of the call that sets the console's file cache size, because a PC manages that by itself.

## Threads, waiting and time

### Tasks that take turns on one thread

**Understood** · [`SwitchToFiber`](../../port/sdk/kernel/fibers_windows.c#L107), [`SwitchToFiber`](../../port/sdk/kernel/fibers_linux.c#L202), [`SwitchToFiber`](../../port/sdk/kernel/fibers_macos.c#L275)

A fiber is a task with its own stack that runs until it hands over by itself. The game uses fibers to unpack map data in small steps. The unpacker can stop in the middle when it runs out of input and carry on later from the same point.

Windows has fibers, so that version is a thin layer over them. Linux and macOS have none that fit, so those versions save and restore the processor's registers with a few lines of machine code. Their stacks are at least 64 KB, with a blocked page at the end that stops the program if a stack overflows.

### Reads that report back when the thread is ready

**Understood** · [`SleepEx`](../../port/sdk/kernel/xapi_io.c#L170), [`port_callback_context`](../../port/sdk/kernel/xapi_io.h#L13)

Some reads and writes carry a function to call when they finish. On the console that function never runs at a random moment. It runs on the thread that asked, and only while that thread waits in a special way that allows it. Game code relies on this.

This file keeps the same rule on every system. Finished calls wait in a queue and run in the order they were made. The queue holds 1,024. When it is full, a new read or write fails before anything is moved.

### Clocks and short exact waits

**Understood** · [`port_sleep_until_counter`](../../port/sdk/kernel/time_windows.c#L140), [`port_sleep_until_counter`](../../port/sdk/kernel/time_linux.c#L98), [`port_sleep_until_counter`](../../port/sdk/kernel/time_macos.c#L92)

These files give the game its clocks. The millisecond clock starts at 10,000 when the game starts, not at the time since the PC was switched on. A PC that has been on for weeks would give numbers the game code was never written for, and a value near zero could look like "never".

They also wait until an exact moment, which keeps the time between pictures even. A normal sleep often ends a little late. The wait therefore sleeps for most of the time and checks the clock without pause for the last part of a millisecond. That last part is 250 microseconds on Windows, 150 on Linux and 400 on macOS.

## The console's system calls

### Console system calls on Windows

**Understood** · [`XPhysicalAlloc`](../../port/sdk/kernel/win32_windows.c#L719), [`PORT_HOST_IMPORT`](../../port/sdk/kernel/win32_host.h#L9)

The console's system calls look much like those of Windows, so this version passes many of them on. It steps in where the two differ. File names go through [`port_storage_path`](../../port/sdk/kernel/storage.c#L508) first. Locks are rebuilt to fit the smaller space the console gave them. The game may still choose which console processor a thread runs on, but the choice is only noted, and Windows decides.

Memory gets the most care. With the first request, the whole usable range of low addresses is claimed, so that graphics drivers do not fill it before the game needs it. Small requests come from ready-made sizes and are used again after they are freed. A failed request of 1 MB or more is written to the log. The game is told of 2 GB of memory at most, because its own numbers cannot hold more.

### Console system calls on Linux and macOS

**Understood** · [`port_new_object`](../../port/sdk/kernel/kernel_linux.c#L845), [`port_new_object`](../../port/sdk/kernel/kernel_macos.c#L898)

Linux and macOS have no such calls, so these two files build them: files, folder searches, threads, locks, signals between threads, waiting for several things at once, and memory. Everything the game opens gets a place in one table with room for 4,096 items. If the table fills up, the program stops with a message.

Some Windows habits are copied on purpose. A file that one part of the game has opened for itself cannot be opened by another part. Suspending a thread works by sending it a signal that makes it wait. Thread priority is ignored. File reads made here finish before the call returns.

The macOS file is a near copy. It differs in the size of a memory page, the clock used for waiting, and the way low memory works, described with [`port_guest_map`](../../port/sdk/kernel/guest_memory_macos.c#L91).

### Smaller system services the game still asks for

**Understood** · [`XMemAllocDefault`](../../port/sdk/kernel/xapi_system.c#L47)

This file collects calls that belong to the console's system more than to files or threads. One hands out memory in the console's normal or graphics kind. Others translate error codes, report a system version, or answer the screen saver setting, which is only remembered.

Leaving for the console's dashboard has no meaning on a PC, so that call saves what is still waiting and closes the game. Loading extra code modules only works for the few names the port knows, which belong to the sound effects.

Copying large blocks of memory is here as well. On Linux, copies of 256 KB or more can be shared between four threads.

## Checking and unlocking console files

### Reading keys from the player's own disc and checking files with them

**Understood** · [`XexGetModuleSection`](../../port/sdk/kernel/xex_crypt.c#L323)

The console game carries some data inside its own program file, such as the key for checking maps and the list of achievements. The port does not ship any of that. This file opens `default.xex` in the player's disc folder once, unlocks it, and keeps the pieces the game asks for. Only the storage form used by the original disc is supported. Without the file, parts that need that data cannot work.

The rest of the file is the console's set of checking and locking functions. They work out check values, test the signature on a map, and lock or unlock data such as uploaded films and screenshots. On Intel and AMD processors that have built-in instructions for check values, those are used, because large parts of a map are checked this way. Other processors use the plain method.

## Crash reports

### Answering the questions of the game's own crash report

**Understood** · [`xenon_minidump_get_module_info`](../../port/sdk/kernel/minidump_windows.c#L170), [`xenon_minidump_get_module_info`](../../port/sdk/kernel/minidump_linux.c#L108), [`xenon_minidump_get_module_info`](../../port/sdk/kernel/minidump_macos.c#L85)

The original game can write a small report file about a crash. To do so it asks the system which program files are loaded, which threads exist and which memory can be read. On the console the system answered. These files can answer on a PC, but an ordinary crash does not get that far. The port has its own crash handler, which writes a short text and closes the game first. On Linux and macOS the game's own crash catching is left out of the build.

The report still has the console's layout, with room for addresses of 32 bits and for the console's own processor. Memory is listed only in the low range, and the registers of a PC processor are not filled in. The report is therefore less complete than one from a normal PC tool.

Windows lists the threads here. On Linux and macOS that part sits with the thread code in [`port_new_object`](../../port/sdk/kernel/kernel_linux.c#L845) and its macOS version.
