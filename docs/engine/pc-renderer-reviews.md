# Reviews of the shared renderer and Vulkan

These files turn the console's drawing orders into work for a PC's graphics card. The first part is shared by all three graphics systems, the last part belongs to Vulkan alone.

These notes cover files this project added; the original engine is described on [its own pages](README.md). "The console" is the Xbox 360 and "the port" is this PC version. The notes come from reading the source. They were not made by running the game or measuring it.

## The shared renderer

### Turning the console's drawing orders into PC drawing

**Understood** · [`port_vulkan_device_startup`](../../port/sdk/d3d/vulkan_device.cpp#L6854), [`s_port_vk_draw`](../../port/sdk/d3d/vulkan_device.h#L237)

This is the heart of the picture on PC, and with 19,000 lines the largest handwritten graphics file of the port. The stand-in for the console's graphics device hands it every draw, clear and copy as a plain description. This file turns that into work for the PC's graphics card. It remembers everything it made, so that a texture or shape is prepared once and then used again.

The name is old. It says Vulkan, because that was the only system at first. Today the file is shared by Vulkan, Direct3D 12 and Direct3D 11.

[`port_vulkan_device_startup`](../../port/sdk/d3d/vulkan_device.cpp#L6854) runs once at the start. It picks a graphics system, opens the window, loads the shader file and prepares the first memory. If one system fails, the next is tried. If all fail, the log says at which step and why.

The aim is the console's picture, not a new look. Many parts here copy an odd habit of the console's chip, because the original art was made with that habit in mind.

### A second thread that does the drawing work

Part of [`record_start`](../../port/sdk/d3d/vulkan_device.cpp#L1988).

Preparing thousands of draws takes a processor core a good part of each picture. With Vulkan, [`record_start`](../../port/sdk/d3d/vulkan_device.cpp#L1988) starts a helper thread for it. The game's thread only writes down what it wants in a queue of 8,192 places, and the helper does the rest while the game goes on.

This is only safe if the helper sees everything as it was when the game asked. So the values of each draw are copied into the queue. When the game wants to change memory that a waiting draw still needs, it first waits for that draw. When it asks for a result, it waits for the answer.

If the helper cannot be started, everything happens on one thread as before. With Direct3D, and on older Vulkan cards that need shader version 7, there is no helper of this kind.

### What happens in one draw

Part of [`port_vk_draw`](../../port/sdk/d3d/vulkan_device.cpp#L8930).

[`port_vk_draw`](../../port/sdk/d3d/vulkan_device.cpp#L8930) is called for each object, and a busy scene has thousands of them. It finds the translated shaders, the shape, the textures and the settings such as "see-through" or "hidden behind others". Then it gives the order to the card.

Most of the code around it exists to do less. Two draws in a row often differ in only a few values. So the file remembers what was sent last and sends only what changed. It even knows which of a shader's numbers are really read, and leaves out the others.

A draw that cannot be done is skipped, and the log gets one line about it. The same problem is reported only once, so that the log does not fill up.

### Surfaces that share the same memory

Part of [`logical_sync`](../../port/sdk/d3d/vulkan_device.cpp#L3417).

The console has one small, very fast memory for the picture being drawn. The engine uses the same piece of it under several names, for example once as bright light values and later as plain colors. On PC each name gets its own image.

So the port must keep them in step. It remembers which image was drawn last. When the engine then uses the same memory under another name, [`logical_sync`](../../port/sdk/d3d/vulkan_device.cpp#L3417) copies or converts the content first. It only does so for surfaces that the engine itself treats as one, not for every overlap in memory.

The port keeps one color per dot. The console can keep up to four and mix them for smooth edges. Where the engine asks for one of those extra colors, it gets the first one, and the log says so.

### Copying a finished picture into a texture

Part of [`port_vk_resolve`](../../port/sdk/d3d/vulkan_device.cpp#L9810).

The console cannot use a picture as a texture while it is in the fast memory. The engine therefore copies it out after each step, for example the shadow map, the scene's colors and its distances. [`port_vk_resolve`](../../port/sdk/d3d/vulkan_device.cpp#L9810) does this on PC.

It follows the rules of the console's copy step, such as making values brighter or darker by a fixed factor, or cutting off values that do not fit.

With Vulkan, nothing is copied at all where that is possible. For the shadow map, for example, the texture and the drawing surface just swap their images. With Direct3D, and on older Vulkan cards, the copy is always made. That saves time on many graphics cards. If the game's own code wants to read the result, such as the brightness of the scene, a copy is also sent back to normal memory.

### Textures and shapes on their way to the card

Part of [`texture_view_resolved`](../../port/sdk/d3d/vulkan_device.cpp#L4313).

The game's textures are stored in the console's order, which a PC card cannot read. [`texture_view_resolved`](../../port/sdk/d3d/vulkan_device.cpp#L4313) converts a texture the first time it is needed and keeps the result. It is made again only if the game changed the memory.

Shapes are handled in the same way. A shape that never changes is sent once. One that changes in every picture goes through a buffer, normally of 64 MB, that is filled anew for each picture. If a picture needs more, as a large screenshot does, the work so far is sent off and the next buffer is used.

The console knows two kinds of shape that PC cards do not. It can draw a rectangle from three corners, and four-cornered faces from a list. The port works out the missing corner or splits the face into triangles.

A texture or shape that has not been used for about 45 seconds (about 90 at 30 pictures per second) is removed, a few at a time, so that a long session does not fill the card's memory.

### Effects that the graphics card calculates itself

Part of [`xenos_memexport_draw`](../../port/sdk/d3d/vulkan_device.cpp#L17868).

Particles, smoke trails, beams and ripples on water are moved by the graphics chip, not by the processor. On the console a shader could write its results straight into memory. On PC, [`xenos_memexport_draw`](../../port/sdk/d3d/vulkan_device.cpp#L17868) runs such a shader as a pure calculation that writes into a buffer on the card, and later draws read from it.

The console has only one memory, so the game may also look at those results. On PC they are on the card. When the game asks for them, the port waits for the card and brings the bytes back in the order the game expects.

Dozens of such small calculations follow each other. With Vulkan, the port checks which ones touch the same memory. Those that do not may run at the same time. With Direct3D 12 each one waits for the one before. With Direct3D 11 the driver takes care of the order.

### Water with a surface that gets finer up close

Part of [`xenos_draw_tessellated`](../../port/sdk/d3d/vulkan_device.cpp#L18407).

Halo 3's water is made of large triangles that are split into smaller ones near the camera. First a shader works out how finely each edge should be split. The console's chip then does the splitting while drawing.

PC cards can do that too, and [`xenos_draw_tessellated`](../../port/sdk/d3d/vulkan_device.cpp#L18407) uses this ability with the values the first shader made. The rules for splitting are slightly different on the console, so the port adjusts the numbers to get the same shape.

If a card lacks this ability, the water is skipped and the log says so. An older way, which splits the water on the processor, is still in the file. It belongs to an older kind of shader file that is no longer made.

### Building shaders before they are needed

Part of [`prewarm_start`](../../port/sdk/d3d/vulkan_device.cpp#L16308).

A PC cannot use a shader right away. The graphics driver must first build it for the exact card, and that can take long enough to be seen as a stutter. [`prewarm_start`](../../port/sdk/d3d/vulkan_device.cpp#L16308) starts helper threads that do this ahead of time, while a map loads. By default half the processor cores are used, but at most twelve threads, and only one or two on a processor with four cores or fewer.

They know what to build in two ways. The map's shaders are announced while it loads. The port also keeps a list of the combinations that were needed before. For the normal shader file, version 5, it comes with a ready-made one. The loading map's work always goes first. What other maps used before is built only when nothing else is left to do.

If a draw needs something that is not ready, the game builds it on the spot, or waits if a helper is already building it. A setting for testing skips the draw instead, but that can leave holes in the picture. With Vulkan, helpers and some image work share one table, so they take turns with it. The other graphics APIs have no such table, so a frame there never waits for a helper unless it needs what that helper is building.

With Vulkan and Direct3D 12, the driver's finished work is saved in a file, so the next start is much faster. With Direct3D 11 the driver keeps its own store. A damaged or outdated file is ignored.

If the card's memory runs out, [`xe_memory_trim`](../../port/sdk/d3d/vulkan_device.cpp#L17471) gives back finished shaders. Those built ahead but never used go at once. The others go when they have not been used for a minute, and later for ten or two seconds.

### Drawing the menus in one go instead of four strips

Part of [`port_vk_shell_begin`](../../port/sdk/d3d/vulkan_device.cpp#L8204).

The console draws the menu's 3D background in four strips, and each strip repeats all the work. A PC does not need strips. [`port_vk_shell_begin`](../../port/sdk/d3d/vulkan_device.cpp#L8204) lends the menus a surface as tall as the whole screen, so that everything is drawn once.

This must look exactly the same, so each shader is checked first. Some use their position on the screen, and that position is different in a strip. [`port_vk_shell_draw`](../../port/sdk/d3d/vulkan_device.cpp#L8136) accepts a draw only if its shader is known to be safe. If one draw is not, the whole screen is drawn in strips. Larger drawing sizes and Direct3D also use the strips for some or all screens.

### Putting the picture on the screen

Part of [`port_vk_present`](../../port/sdk/d3d/vulkan_device.cpp#L10602).

[`port_vk_present`](../../port/sdk/d3d/vulkan_device.cpp#L10602) ends each picture. It applies the brightness curve of the television, stretches the picture to the window, and shows it. If the player changed vertical sync or the frame limit, it takes effect here without a restart. Some other display settings, such as the graphics system, do need one. Then it does small chores, such as saving newly built shaders and removing old textures.

While the window is not in front, the game shows at most 30 pictures per second, to save power. Waiting for the screen, which prevents torn pictures, is on by default only at 30 pictures per second. The player can switch it on or off.

If the player closes the window, the game is asked to end properly first.

## Timing and failures

### Showing pictures evenly and reacting quickly

**Understood** · [`s_jit_pacer`](../../port/sdk/d3d/frame_pacing.h#L30)

This file holds only small calculations about time. The first keeps an exact beat, so that rounding errors do not add up.

The second, [`s_jit_pacer`](../../port/sdk/d3d/frame_pacing.h#L30), makes the controls feel more direct. If the graphics card is slower than the processor, finished work waits in a line, and the picture shows what the player did some time ago. So the game waits a moment before it reads the controls for the next picture. The wait is chosen so that the work arrives just before the card is free. It rises slowly and falls quickly, and is zero if the processor is the slower part. This is used without a frame limit, when the PC cannot reach the limit, or above 30 pictures per second when the setting for variable refresh screens is on. With vertical sync on it is not used.

Another part notices when the game stays 1 to 8 percent below the wanted rate for two seconds in a row. That usually means that a driver or another program limits it, and the log says so. If the player turns on the setting for variable refresh screens, which is off by default, [`variable_refresh_rate`](../../port/sdk/d3d/frame_pacing.h#L264) keeps the game slightly below the screen's top rate on Windows, for example 138 on a 144 Hz screen.

### Special numbers when the graphics fail

**Understood** · [`H3_EXIT_DEVICE_LOST`](../../port/sdk/d3d/renderer_exit.h#L5)

When the game ends, it hands a number to the program that started it. Three are reserved here: the graphics could not start, the graphics card stopped while playing, and "nothing could start, please make the Direct3D shader files and start me again". The last one is only used on Windows. The launcher uses them to show the right message or to try again. Two more numbers, which ask for another version of the Vulkan shader file, are kept in a different file.

A graphics card can stop answering because of a driver fault or overheating. With Vulkan the game normally notices this at the next picture and closes. With Direct3D, and on older Vulkan cards, this exit is not used, and the picture stands still.

### Tools for looking inside a picture

Part of [`write_resolve_dumps`](../../port/sdk/d3d/vulkan_device.cpp#L6039).

Developers need to see what the renderer did. A set of start-up variables turns on measurements and copies. One prints how long pictures took, with the slowest ones and the reasons. One saves every shown picture as a file. [`write_resolve_dumps`](../../port/sdk/d3d/vulkan_device.cpp#L6039) saves each step in between as well, with a list that says where it came from. Another lists every draw of one chosen picture.

All of this is off for players and costs nothing then. There is no menu entry for it.

## The Vulkan part

### Starting Vulkan and choosing a graphics card

**Understood** · [`vulkan_backend_create`](../../port/sdk/d3d/vulkan_backend.cpp#L2102), [`s_vulkan_backend_create_info`](../../port/sdk/d3d/vulkan_backend.h#L78), [`s_vulkan_functions`](../../port/sdk/d3d/vulkan_mini.h#L2927), [`port_vk_load_library`](../../port/sdk/d3d/vulkan_host.h#L15)

This is everything that only concerns Vulkan. The game does not contain Vulkan itself. It looks for it on the PC when it starts, so a PC without it can still use Direct3D. [`s_vulkan_functions`](../../port/sdk/d3d/vulkan_mini.h#L2927) belongs to a short copy of the official description, with only the parts the game uses.

[`vulkan_backend_create`](../../port/sdk/d3d/vulkan_backend.cpp#L2102) looks at every graphics card in the PC. A card needs version 1.3, or version 1.2 with one certain extra. Among those that fit, a separate graphics card is preferred to one built into the processor. The log lists all of them and says why one was refused.

Older cards with version 1.2 lack some newer methods. The file has a second way for each of those, so the rest of the renderer does not notice.

### Memory on the graphics card

Part of [`vram_over_budget`](../../port/sdk/d3d/vulkan_backend.cpp#L2455).

Asking a driver for memory is slow, and the number of requests is limited. So small textures and buffers share larger blocks, and buffers that are no longer needed are kept for a while and used again.

[`vram_over_budget`](../../port/sdk/d3d/vulkan_backend.cpp#L2455) asks the driver how much of the card's memory the game may use. At 90 percent of that, new things are placed in the PC's normal memory. The game then gets slower but does not crash. The log mentions it once.

Nothing may be deleted while the card is still using it. Up to two pictures are in progress at the same time by default. So an old image or buffer first goes on a list, and is only removed when the picture that used it is finished.

### Doing things in the right order

Part of [`vulkan_frame_end`](../../port/sdk/d3d/vulkan_backend.cpp#L5747).

Vulkan does very little by itself. A program must say when one step has to wait for another, for example that a shadow map must be finished before it is read. If that is missing, the picture can flicker on some cards and look fine on others. If there is too much of it, the card stands idle.

This part keeps track of how each image was last used and adds exactly the waiting that is needed. New textures are sent in a separate list that runs before the picture's other work.

[`vulkan_frame_end`](../../port/sdk/d3d/vulkan_backend.cpp#L5747) hands a finished list to the card, and the next one can be filled while the card works.

### Small built-in helper programs

Part of [`image_pass`](../../port/sdk/d3d/vulkan_backend.cpp#L7554).

Some steps are not in the game's own shaders, because the console's chip did them in hardware. Examples are the brightness curve for the television, the conversion between two ways of storing light, and making a picture smaller. The extra effects a player can switch on are here too, such as smoother edges and sharpening.

Most are tiny programs that read one image and write another, and [`image_pass`](../../port/sdk/d3d/vulkan_backend.cpp#L7554) runs those. Soft shadows, corner shading, the last step of SMAA (smoothing edges) and the reading of distances have their own functions. Their shaders are part of the game itself and not of the shader file. One of the simple programs that fails to build is not tried again.

Shaders from the older kind of shader file get a small change when they are loaded. The current kind is used as it is, unless the Reflections setting is on.

### Connecting the shared renderer to Vulkan

**Understood** · [`record_barrier`](../../port/sdk/d3d/vulkan_gpu.cpp#L53), [`gpu_fp_from_device`](../../port/sdk/d3d/vulkan_fastpath.cpp#L41), [`vulkan_pack_shader_module`](../../port/sdk/d3d/vulkan_pack.cpp#L30), [`s_vulkan_retired`](../../port/sdk/d3d/vulkan_internal.h#L33)

The shared renderer speaks in general terms, such as "make an image". The first file translates those terms into Vulkan's, one function for each job. It adds one idea of its own: when many small effect calculations follow each other, it puts off the waiting between them until one really needs the result of another.

The second file is the faster road for the busiest calls, which only Vulkan has, and not on older cards. The third takes shaders out of the shader file when they are first needed. For the older kind of shader file it also works out what each one expects. The current shaders all share one fixed layout. The last holds the private notes that these files share.
