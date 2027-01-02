# Graphics file reviews

One entry per file for 50 files about drawing. [How the picture is drawn](graphics.md) shows how they fit together. Two small drawing files, for simple shapes and dotted masks, are rated in earlier reviews.

**Understood** means the callers, inputs, effects and limits of the described behaviour were traced in the source. It does not mean every function in the file was followed, and nothing here was run. "On PC" and "the port" mark what this port changed; everything else describes the original code as reconstructed here. Values that come from a map file were not examined.

## Putting one picture together

### Setting up drawing for a map

**Understood** · [`render_initialize`](../../tu/graphicslibxbox/render.cpp#L169)

Starts the drawing systems and gives them their own block of memory, far larger on PC than on the console. Keeps a fixed number of remembered lighting results for objects: 384 on the console and 2,048 on PC. It also hands shaders the numbers every picture needs, such as the camera, the screen size and the current fade. The loading screen ends once the smoothed progress has passed 90 percent and a short fade has finished, or when no progress has been reported for a few seconds.

### Choosing where a picture is seen from

**Understood** · [`render_camera_build`](../../tu/graphicslibxbox/render_view.cpp#L378)

Builds the camera for each kind of picture: the player's view, a full-screen view, a menu, a shadow or a blank frame. The camera's room decides what can be seen, so when the camera is outside the level the game uses the watching player's room, or the last good one. A shadow is a picture too: it is taken from the light, looking straight at a box round the object.

### One player's picture, from start to finish

**Understood** · [`main_render_view`](../../tu/graphicslibxbox/render_player_view.cpp#L1811)

Runs once per player on the screen, up to four times. It works out the lighting, finds what can be seen, hands that list to the drawing code and then draws it in a fixed order. The world is drawn twice: first only its colours and surface directions, then again with the map's light applied. The player's own weapon has a separate camera, and is not drawn while zoomed. Water, see-through things, lens flares, blur and the HUD come later, in that order. On PC the same file also takes the extra pictures used for reflections.

### The order things are drawn in, and how objects are drawn

**Understood** · [`c_player_view::render`](../../tu/graphicslibxbox/render_objects.cpp#L2334)

Holds the order of one view: solid things, object shadows, moving lights, the first-person weapon, water, fog, see-through things, screen effects and finally the HUD. For each visible object it collects the parts to draw, their lighting and any special look. Camouflage draws the object using a copy of the picture behind it. A shield hit is drawn as an extra glowing layer over the same model. It also blends the fog settings of nearby rooms, so walking between rooms does not make the fog jump.

### How the light on a moving object is worked out

**Understood** · [`object_refresh_lighting`](../../tu/graphicslibxbox/render_objects_static_lighting.cpp#L1895)

A moving object takes its light from the level around it, and the result is remembered between frames. The light is measured again only after the object has moved far enough, and less often when the object looks small: every few pictures up close, at most once in sixty pictures far away. Between measurements the light slides towards the new value, faster for fast objects. The file also decides how far away each object, its shadow and its detail fade out. When the memory is full, PC replaces a result that has not been used for a long time.

### Preparing one visible object

**Understood** · [`visibility_render_objects_get_model_info`](../../tu/graphicslibxbox/render_visibility_collection.cpp#L293)

For each object that can be seen, this picks the level of detail, the model parts and the bone positions to draw. Bone positions are worked out once per frame and shared by every player's view if the detail level is the same. It also passes on how strong the camouflage, shield glow and shield damage are. If the memory for bones runs out, the object is not drawn that frame.

### Turning a camera into a shape that can be searched

**Understood** · [`render_visibility_build_projection`](../../tu/graphicslibxbox/render_visibility.cpp#L28)

Converts the camera into the slice of space it can see: four sides, a near limit and a far limit. The room search uses that shape to decide what is visible. It contains no drawing.

### Screen shapes, split screen and the lens

**Understood** · [`render_view_compute_window_bounds`](../../tu/graphicslibxbox/render_cameras.cpp#L189)

Lays out one to four player windows and the safe area for their HUD. With two players on a widescreen TV each window is narrower than the screen, with bars at the sides; PC can use the full width. It turns the field of view into the numbers used to draw, and can say how many pixels wide an object appears, always measured as if the screen were 1280 by 720. The curved shape of the HUD is also set up here.

### Drawing one piece of a model

**Understood** · [`render_mesh_part`](../../tu/graphicslibxbox/render_mesh.cpp#L140)

Selects the piece's points, its material and its kind of map light, then asks for it to be drawn. If only some sub-pieces are visible, neighbouring ones are joined into one request. Marks such as bullet holes are drawn here as well, fading with distance and age.

### Drawing the level itself, and its grass

**Understood** · [`render_decorators`](../../tu/graphicslibxbox/render_structure.cpp#L2234)

Lists the visible rooms and the repeated pieces placed in them, puts pieces of the same shape together and draws everything with the light stored in the map. See-through pieces are passed to a separate sorted list. At most 512 room pieces are taken at once. Grass and small plants are drawn in groups: each group has a fade distance, takes the colour of the sun, and bends with the wind of the camera's part of the level. When the draw-distance setting is raised on PC, grass is kept further out too.

### The order of see-through things

**Understood** · [`transparent_layer_and_z_sort_proc`](../../tu/graphicslibxbox/render_transparents.cpp#L33)

See-through things must be drawn from back to front, or they hide each other wrongly. They are sorted by layer first and by a distance number second. After that, items in a layer that have a flat surface are put in order again, by which side of that surface the others are on.

## Shadows, lights and glare

### The soft shadow under a character or vehicle

**Understood** · [`render_lightmap_shadow_calculate_radius`](../../tu/graphicslibxbox/render_lightmap_shadows.cpp#L110)

Each object close enough gets its own shadow, cast along the main direction of the light it stands in. The object is drawn from the light into a small picture, whose size depends on how big the object looks on screen, and that picture then darkens the scene inside a box. Objects held by another object share one shadow with it. If more shadows are needed than the budget allows, the distance at which they fade is slowly pulled in, and it is let out again when there is room. Shadows are also tinted by the fog in front of them.

### Which moving lights are drawn

**Understood** · [`fade_and_process_highest_priority_visible_lights`](../../tu/graphicslibxbox/render_lights.cpp#L529)

At most 16 lights compete, strongest first, and only a set number are drawn. A light that loses its place fades out over several frames and then waits 60 frames before it may return, so lights do not flicker in and out. Some cutscenes switch this off and draw all of them at full strength. A light that casts shadows first draws the objects and level near it from its own position. Small lights take a cheaper route: they are listed and added to every surface in one go.

### Lens flares and glare around lights

**Understood** · [`lens_flares_render`](../../tu/graphicslibxbox/render_lens_flares.cpp#L433)

Up to 256 flares are remembered, and one that is not asked for is dropped after a frame. The game counts how many dots of a small shape at the light are visible, and compares that with how many there would be with nothing in the way. The flare is drawn only when more than 5 percent is visible, and its strength follows that share. Distance, angle, time and age can also change its strength, colour, size and turn. At the start of each frame this file also empties the memory used for bones.

### Keeping rain out from under a roof

**Understood** · [`render_occlusions`](../../tu/graphicslibxbox/render_occlusions.cpp#L132)

Takes a depth picture looking straight down at the level around the camera. It contains only the distance to the first solid surface, with no colours. Falling weather is later compared with that picture, so it stops at a roof. The file also prepares the empty depth picture that shadows are drawn into.

### How much of something is hidden

**Understood** · [`rasterizer_occlusion_submit`](../../tu/graphicslibxbox/rasterizer_occlusion_queries.cpp#L133)

The graphics hardware can count how many dots of a shape are visible, but the answer comes late. This keeps up to 256 such questions for each player's view and reads the answers when they arrive, so the game never waits. Until then the last known answer is used, and a question that has not been asked again for more than three frames is dropped. It can also ask the hardware to skip drawing something by itself if its test shape turned out to be hidden.

## Water

### Water surfaces and ripples

**Understood** · [`water_renderer_ripple_add`](../../tu/graphicslibxbox/render_water.cpp#L1465)

When something touches water, the game writes down where, how fast and which kind of splash; at most 128 events are kept per frame. The graphics hardware keeps 2,048 ripples in a circle, so a new one replaces the oldest. Each frame it moves them, draws them into a height picture and turns that into slopes. The water surface is then divided more finely near the camera and bent by those slopes. If the camera is under water, the whole picture gets that water's colour and murkiness. Ripples are only for show and do not feed back into the game.

## Finishing the picture

### Glow, blur and final colours

**Understood** · [`screen_postprocess_render_view`](../../tu/graphicslibxbox/screen_postprocess_xenon.cpp#L932)

Turns the finished scene into the picture that is shown. Bright parts are copied out, made smaller, blurred and laid back on top, which gives the glow. If focus blur is on, a blurred copy is mixed in by distance. The last step applies exposure and colour changes. The wobble from distortion effects comes earlier, together with motion blur. The average brightness is measured here too and used in a later frame. Motion blur is skipped after a sharp turn or a jump of more than 5 units, since the previous picture no longer matches.

### How bright the picture is

**Understood** · [`c_camera_fx_values`](../../tu/graphicslibxbox/camera_fx_settings.cpp#L151)

Each room can choose its own brightness, glow and colour settings. With automatic exposure the target comes from the measured brightness, so eyes seem to adjust. Up to 60 recent targets are kept, and the picture changes only once the new brightness has lasted, not for a quick flash. Glow and colours slide towards their new values instead of jumping. On PC the adjustment still runs 30 times a second when the game draws faster.

### Focus blur in cutscenes

**Understood** · [`s_depth_of_field::update_internal`](../../tu/graphicslibxbox/depth_of_field.cpp#L178)

Holds the distance that is in focus and how quickly things blur nearer or further away. Changes are spread smoothly over a set number of game steps. A script or the camera in use can switch it on; otherwise it stays off.

### Drifting patches of fog

**Understood** · [`c_patchy_fog::render_patchy_fog`](../../tu/graphicslibxbox/render_patchy_fog.cpp#L264)

Draws eight flat sheets of fog, evenly spaced in front of the camera. The sheets keep their place in the world as the camera moves, and drift with their own wind. The scene's depth picture is handed to the shader, so solid things can cover the fog. It is used only where the atmosphere of the area asks for it.

### Changing the colours of the whole picture

**Understood** · [`hue_saturation_control_set_hue_saturaton_and_color_filters`](../../tu/graphicslibxbox/rasterizer_hue_saturation.cpp#L128)

Combines shifts in hue, saturation, brightness and tint into one table of numbers, which is then applied to every dot in the final step. Screen effects such as a colour filter work this way.

### The brightness setting

**Understood** · [`compute_LUT`](../../tu/graphicslibxbox/rasterizer_LUT_control.cpp#L66)

Turns the five steps of the player's brightness option into a table that maps every shade to the one sent to the screen. The steps change the curve only, so black stays black and white stays white. In one of the two table versions the last entry of green and blue is worked out from the red value, which only matters if the colours use different black levels.

## Small drawing jobs

### Drawing letters

**Understood** · [`hardware_cache_load_character`](../../tu/graphicslibxbox/rasterizer_text.cpp#L474)

Letters are read from the font files as they are needed and kept in one 512 by 512 picture. Text is collected first and then drawn in one go for each font and colour, with a shadow or an outline behind it if asked. A letter that is not loaded yet is left out and tried again in a later frame. On PC, text in the game's two main typefaces can be drawn from sharp outlines at the real screen size; other characters still use the original pictures.

### Flat shapes, distortion and big screenshots

**Understood** · [`draw_full_window_displacement`](../../tu/graphicslibxbox/rasterizer_dx9_dynamic_geometry.cpp#L1184)

Draws the simple shapes that other systems need: full-screen rectangles, triangles, lines and pictures. Distortion, such as heat haze, shifts the finished picture by an amount stored for each dot, and motion blur is added in the same step with 2 to 20 samples. A big screenshot is made by drawing the view again and again in tiles and joining them.

### Glowing zones in multiplayer

**Understood** · [`rasterizer_implicit_object_render_callback`](../../tu/graphicslibxbox/rasterizer_implicit_geometry.cpp#L146)

Draws simple see-through shapes: cylinders, spheres and boxes. VIP uses them to show the edge of a zone. The pattern on them moves once every three seconds. At most 64 can be drawn in a frame.

### One flat picture in the world

**Understood** · [`build_sprite`](../../tu/graphicslibxbox/render_sprite.cpp#L181)

Places a picture so that it lies along a direction. The code could also face it to the screen, turn it or mirror it, but nothing uses that. The only use found is the antenna, which is drawn as a row of such pictures from base to tip.

### A picture inside the picture

**Understood** · [`c_texture_camera_view::render`](../../tu/graphicslibxbox/render_texture_camera_view.cpp#L326)

Draws a second view of the world, or of a single object, into a picture that a surface in the level can then show. Level scripts, cutscenes, menus that show a model and crates set up as a camera decide where this camera is and what it looks at. It uses a shorter version of the normal order, and what is included can be switched on and off part by part. PC uses it for reflections too.

### Memory for those extra pictures

**Understood** · [`allocate_target`](../../tu/graphicslibxbox/rasterizer_dynamic_render_targets.cpp#L157)

Gives the extra views a picture to draw into. The console has one shared set of 384 by 384, so only one can be prepared at a time. On PC the size can be larger, and the pictures are made again when the size changes.

## Smoke, sparks and trails

### Moving particles on the graphics hardware

**Understood** · [`frame_advance`](../../tu/graphicslibxbox/particle_block.cpp#L876)

Particles live in rows of 16 on the graphics hardware. The game only decides where new ones start; after that the hardware moves all of them each frame. A row is given back once its longest-lived particle has ended. Each kind of effect has its own share of rows, so when that share is used up new particles are left out. Falling weather is tested against a depth picture from above, so it stops at a roof.

### Trails behind bullets and grenades

**Understood** · [`queue_profile`](../../tu/graphicslibxbox/contrail_gpu.cpp#L1395)

A trail is a chain of points. Each new point gets its place, speed, colour, size and lifetime, and the graphics hardware then moves it. The points are joined into a ribbon, or into two or more crossed ribbons for a fuller look. Like particles they are kept in rows of 16 with a fixed budget.

### Beams of light

**Understood** · [`c_light_volume_gpu::render`](../../tu/graphicslibxbox/light_volume_gpu.cpp#L870)

A beam is a row of up to 128 soft discs placed along a line. They have no life of their own: every frame all of them are placed again from the light's position, length and settings. If there is not enough room for the whole beam, none of it is drawn.

## Materials and light

### Putting a material on a surface

**Understood** · [`render_method_submit`](../../tu/graphicslibxbox/render_method_submit.cpp#L653)

Before something is drawn, its material has to be handed over: shaders, pictures and numbers. This is skipped when the last thing drawn used the same material. Moving materials read a value from the game, such as shield strength or time, and turn it into a colour or shift through a curve. If a picture is missing, a plain default one is used. Finished lists of commands are kept and used again, on the console and on PC. The PC also keeps a prepared plan for each material.

### Reading a material's picture settings

**Understood** · [`query_texture_transform`](../../tu/graphicslibxbox/render_method_definitions.cpp#L44)

Finds which picture a material uses, how it is stretched or moved, and which frame of an animated picture is due. The code that measures light and the code that finds out what kind of ground was hit use it to read a colour from a material without drawing it.

### Handing light to the shaders

**Understood** · [`setup_default_lighting`](../../tu/graphicslibxbox/lighting_interface.cpp#L283)

Light arriving from all sides is stored in nine numbers per colour, plus one main direction. This puts those numbers in the form the shaders expect. When there is no better source the light of the sky is used, and without a sky a plain default. Test modes that light everything from one fixed side are still present, but nothing in the source switches them on.

### Which reflection an object shows

**Understood** · [`search_for_cubemap_sample_in_cluster`](../../tu/graphicslibxbox/cubemap_sample.cpp#L52)

Each room has one or more recorded pictures of its surroundings. An object uses the nearest one in its room. In the same room it changes only when another is clearly nearer, by at least 10 percent, so it does not flick back and forth. The old and new pictures are blended.

## Talking to the graphics hardware

### The drawing thread

**Understood** · [`rasterizer_main_try_render_frame`](../../tu/graphicslibxbox/rasterizer_main.cpp#L343)

Drawing runs beside the game on its own thread. It waits for the game to finish a step, takes a copy of the state, draws from that copy and then waits again, so the two do not disturb each other. This file also starts the graphics system, creates 68 picture surfaces, works out the screen's safe area and builds the grid and glow of the loading screen.

### Starting and showing each picture

**Understood** · [`begin_frame`](../../tu/graphicslibxbox/rasterizer_xenon_main.cpp#L189)

Creates the graphics device, begins a frame and swaps the finished picture onto the screen. On the console this includes splitting a picture that did not fit in fast memory into parts, and dividing the shader hardware between two kinds of work. On PC it notices a change of resolution at the start of a frame and rebuilds the surfaces. It can also save the current picture to a file, which is used for crash reports.

### The surfaces that pictures are drawn on

**Understood** · [`resolve_surface`](../../tu/graphicslibxbox/rasterizer_render_targets.cpp#L213)

Keeps every surface used while drawing, such as colour, depth, shadows and small copies for glow. Many of them share the same memory, because the console had little. Several exist in more than one form, and the right one is chosen by the current mode. After drawing, a surface is copied to normal memory so that it can be read as a picture. PC scales them with the chosen resolution, but keeps the glow surfaces at the original height so the glow stays the same size.

### Switches for drawing

**Understood** · [`set_z_buffer_mode`](../../tu/graphicslibxbox/rasterizer_states.cpp#L409)

Holds the drawing switches: how colours mix, whether nearer things hide further ones, and which parts of the screen are masked. It remembers the current setting and sends only changes. Marks on walls get a small push towards the camera so they do not flicker against the surface.

### Keeping time with the screen

**Understood** · [`rasterizer_globals_vblank_callback`](../../tu/graphicslibxbox/rasterizer_globals.cpp#L74)

The screen announces each refresh, and that signal wakes the waiting parts of the game. The time between finished pictures is stored, and their average is used elsewhere. The basic picture size is also set here: 1152 by 640, with 512 by 512 for shadows.

### Lists of points

**Understood** · [`set_vertex_stream`](../../tu/graphicslibxbox/rasterizer_geometry.cpp#L66)

Tells the graphics hardware which list of points to read next, and handles making, filling and releasing such lists. Each kind of list always goes to the same slot.

### The layout of a point

**Understood** · [`rasterizer_vertex_get_stride_from_declaration`](../../tu/graphicslibxbox/rasterizer_vertex_definitions.cpp#L87)

Adds up how many bytes one point takes from the parts it contains, such as position, direction and picture position.

### Combining point layouts

**Understood** · [`rasterizer_get_vertex_declaration`](../../tu/graphicslibxbox/rasterizer_resource_definitions.cpp#L231)

Models can keep their points in several lists. This joins the separate layouts into the one that the shader needs, and can pack a direction into four bytes.

### Making room for a picture

**Understood** · [`allocate`](../../tu/graphicslibxbox/rasterizer_textures_cache.cpp#L42)

Creates a picture on the graphics hardware from its description: size, format and whether its colours need brightness correction. It can also report the size of an existing one.

### Picture formats

**Understood** · [`bitmap_format_to_hardware_format`](../../tu/graphicslibxbox/rasterizer_textures.cpp#L72)

Translates the game's picture formats into those of the graphics hardware, and lets code open a picture to write in it. Some entries have no hardware format and are refused.

### Asking for graphics memory

**Understood** · [`create_texture`](../../tu/graphicslibxbox/rasterizer_d3d_allocations.cpp#L73)

The usual place where point lists, shaders, pictures and surfaces are created while the game runs. The loading screen, depth surfaces and data that comes with the map have their own way. A picture that did not fit in memory is still reported as a success, only without a picture, so callers have to check for that.

### Finding the right shader

**Understood** · [`get_compiled_shader`](../../tu/graphicslibxbox/rasterizer_shader_definitions.cpp#L7)

A shader file holds many versions. This finds the one for a kind of point and a drawing step, and returns nothing if it is not there.

### Sending numbers to a shader

**Understood** · [`set_vertex_shader_constant`](../../tu/graphicslibxbox/rasterizer_constants.cpp#L7)

One short function that passes a set of numbers to the part of the shader that places points.

### Pointing an effect at its memory

**Understood** · [`common_gpu_vertex_buffer_set_address`](../../tu/graphicslibxbox/common_gpu.cpp#L11)

Connects the list used by particles, trails and beams to a given place in memory and works out its size.
