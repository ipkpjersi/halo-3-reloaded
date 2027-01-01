# Reviews of the shader, texture and picture files

How the console's drawing programs, textures and picture formats are turned into something a PC graphics card understands, and the extra picture effects a player can turn on.

These notes cover files this project added; the original engine is described on [its own pages](README.md). "The console" is the Xbox 360 and "the port" is this PC version. The notes come from reading the source. They were not made by running the game or measuring it.

## Extra picture effects a player can turn on

### Smoothing jagged edges (Anti-Aliasing)

**Understood** · [`perceptual_luma`](../../port/sdk/d3d/aa_post.hlsl#L20), [`k_aa_fxaa_f16_spirv`](../../port/sdk/d3d/aa_spirv.h#L5)

Slanted edges of 3D objects look like small stairs. This code looks for such stairs in the finished 3D picture and blends the pixels along them. It runs before the HUD and text are drawn, so those stay sharp.

There are two choices. FXAA is one quick pass. SMAA takes three: find the edges, work out how much of each pixel they cover, then blend with the neighbors. It follows an edge up to 16 pixels each way. Square corners are kept, and the steps of slanted edges are smoothed.

The finished picture is kept 32 times as bright as it will be shown. Both choices take that off before they look for edges, as they measure against plain white. They blend by how bright the pixels look, not by how much light they give, so the steps between a bright and a dark surface fade evenly.

It is off by default and works only with the Vulkan renderer, and not on older cards that need the special shader version for them. Elsewhere the setting changes nothing. In split screen, one player's picture never mixes with another's.

### Sharpening the 3D picture (Image Sharpening)

**Understood** · [`encode_color`](../../port/sdk/d3d/cas_post.hlsl#L34), [`k_cas_f16_spirv`](../../port/sdk/d3d/cas_post_spirv.h#L5), [`k_cas_dxil`](../../port/sdk/d3d/cas_post_dxil.h#L5)

Each pixel is compared with the eight around it, and the difference is made a little stronger. The code holds back where the contrast is already high or the picture is near black or white, so edges do not get bright rims.

It runs before the edge smoothing, as it would bring the smoothed steps back, and before the HUD. SMAA still finds its edges in the picture before sharpening. Low, Medium and High use a strength of 25, 60 and 95 percent. It is off by default and works with Vulkan and Direct3D 12. Direct3D 11 has no version of it and draws the normal picture.

### Shading corners and contact points (Ambient Occlusion)

**Understood** · [`march_horizon`](../../port/sdk/d3d/deferred_ao_raw.hlsl#L98), [`view_distance`](../../port/sdk/d3d/deferred_ao_shadow.hlsl#L56), [`k_ao_raw_cs_spirv`](../../port/sdk/d3d/deferred_ao_shadow_spirv.h#L5), [`k_ao_raw_cs_dxil`](../../port/sdk/d3d/deferred_ao_shadow_dxil.h#L5)

Light reaches a corner less easily than an open wall. Halo 3's stored lighting has this for large shapes, but not for small ones. This effect adds the small ones: where a crate meets the floor, or in a narrow gap.

The first step works at half the resolution. For each point it looks in six directions, both ways, for something nearby that covers the view, up to 0.35 world units away (about one meter). The second step brings the result to full size, without letting it spill over edges, and darkens the light with it.

The weapon in the player's hands is left out. High darkens more than Medium but looks for the same things. It is off by default and works with Vulkan and Direct3D 12.

### Soft shadows under characters and vehicles (Shadow Quality)

**Understood** · [`lit_share`](../../port/sdk/d3d/pcss_shadow.hlsl#L107), [`k_pcss_shadow_ps_spirv`](../../port/sdk/d3d/pcss_shadow_spirv.h#L25), [`k_pcss_shadow_ps_dxil`](../../port/sdk/d3d/pcss_shadow_dxil.h#L199)

The console gives a moving object's shadow the same blurry edge everywhere. A real shadow is sharp where the object touches the ground and softer further away. The "Soft" choice draws it that way.

For each point in the shadow, [`lit_share`](../../port/sdk/d3d/pcss_shadow.hlsl#L107) first takes 12 samples to find how far away the object is that blocks the light. The further away it is, the wider the edge, which is then built from 16 more samples. Darkness, color and fog follow the game's own formula, so only the edge changes.

If the pass cannot run, the game's own shadow is drawn instead. "Original" is the default. Soft works with Vulkan and Direct3D 12.

### Taking the reflection pictures again, but sharper (Reflections)

**Understood** · [`reflection_build`](../../port/sdk/d3d/reflections.h#L442)

Shiny surfaces in Halo 3 show stored pictures of their surroundings, 16 to 256 pixels wide on each side. With this setting, the game takes these pictures again from the same places, at 512 or 1024 pixels.

The game draws the six sides one after another while the player plays. A helper thread then builds the new picture. [`reflection_build`](../../port/sdk/d3d/reflections.h#L442) keeps the brightness and color of the original and only takes the fine detail from the new one. Small, blurry versions stay the original's, so rough surfaces look as before.

Finished pictures are saved in the player's data folder and used again next time. That folder is kept below 2 GB; the ones not used for longest go first. If a new picture comes out blank, the original stays. The setting needs Vulkan with the normal kind of shader file, and it is off by default.

### Making a reflection land in the right place

**Understood** · [`reflection_trace`](../../port/sdk/d3d/reflection_trace.glsl#L68), [`vulkan_spirv_patch_reflections`](../../port/sdk/d3d/reflection_trace.h#L12), [`k_reflection_trace_bound`](../../port/sdk/d3d/reflection_trace_spirv.h#L5)

The console treats everything in a reflection picture as if it were infinitely far away. So near things look too large and seem to slide along when the player moves.

The retaken pictures also store how far away everything is. [`reflection_trace`](../../port/sdk/d3d/reflection_trace.glsl#L68) follows the reflected ray through those distances and looks up the spot where it really lands. Where the picture cannot see the surface, the result is not trusted, and the old way is used, with a soft change between the two.

The game's own shaders do not know about this. [`vulkan_spirv_patch_reflections`](../../port/sdk/d3d/reflection_trace.h#L12) adds the new code to them when they are loaded, and the shader file on disk stays as it was. The setting is read at the start for this, so turning it on needs a restart.

### Deeper bumps on surfaces up close (Material Detail)

**Understood** · [`material_detail_endpoint`](../../port/sdk/d3d/material_detail.h#L6), [`port_material_detail_texture_found`](../../port/probe/extra/material_detail_skin.cpp#L50)

Many surfaces get their small bumps from a texture that says which way each spot faces. With "Enhanced", weak slopes in these textures are made stronger when they are loaded, and steep slopes are left almost alone. Only the four largest versions of a texture are changed, and most of all the largest, so the effect fades with distance.

Faces, hands and hair are left as they are, since deeper bumps made skin look wet and creased. The game has its own way of shading living things, and every texture that a material of that kind uses is skipped. That also covers some aliens and the Flood.

Only two kinds of bump texture are changed, from 128 pixels upward. The setting is "Original" by default and needs a restart.

## The console's own picture formats

### The brightness curve the console applies on the way to the TV

**Understood** · [`apply_pwl`](../../port/sdk/d3d/display_gamma.hlsl#L54), [`k_display_gamma_spirv`](../../port/sdk/d3d/display_gamma_spirv.h#L5), [`k_display_gamma_dxil`](../../port/sdk/d3d/display_gamma_dxil.h#L7)

On the console, the finished picture passes through one more table before it reaches the TV. The game fills this table itself. The picture in memory never has the change in it, so without this step colors would be wrong.

The port does the same with a small program that goes over every pixel. It knows both kinds of table: 128 short lines per color, or 256 fixed steps. If the picture is still in the console's special bright format, it is turned into the right numbers in the same pass, to save time.

### Reading the same picture memory in another form

**Understood** · [`float_to_7e3`](../../port/sdk/d3d/edram_7e3.hlsl#L20), [`k_edram_7e3_spirv`](../../port/sdk/d3d/edram_7e3_spirv.h#L5), [`k_edram_7e3_dxil`](../../port/sdk/d3d/edram_7e3_dxil.h#L7), [`decode_7e3`](../../port/sdk/d3d/edram_decode_7e3.hlsl#L18), [`k_edram_decode_7e3_spirv`](../../port/sdk/d3d/edram_decode_7e3_spirv.h#L5), [`convert_pwl`](../../port/sdk/d3d/pwl_convert.hlsl#L60), [`k_pwl_decode_spirv`](../../port/sdk/d3d/pwl_convert_spirv.h#L5), [`k_pwl_decode_dxil`](../../port/sdk/d3d/pwl_convert_dxil.h#L7), [`float32_to_20e4`](../../port/sdk/d3d/depth_pack.hlsl#L24), [`k_depth_pack_20e4_spirv`](../../port/sdk/d3d/depth_pack_spirv.h#L5), [`k_depth_pack_20e4_dxil`](../../port/sdk/d3d/depth_pack_dxil.h#L7)

The console's graphics chip draws into one small, fast memory. The game sometimes writes a picture there in one format and then reads the same bits as if they were another. On the console that costs nothing. On a PC each picture is a separate object with one format, so the bits must be worked out again.

These short programs do that. One turns bright colors into the console's 10-bit code, and one turns them back. The second one works only with Vulkan, and not on older cards that need shader version 7. Elsewhere that picture is not carried over, and the log says so. One changes between plain and gamma brightness. The last packs distance and mask values into the bytes that a color picture would show. All of them follow the console's own rounding.

### Copying a picture out with a brightness change or in a smaller size

**Understood** · [`parameters`](../../port/sdk/d3d/resolve_scale.hlsl#L25), [`k_resolve_scale_spirv`](../../port/sdk/d3d/resolve_scale_spirv.h#L5), [`k_resolve_scale_any_spirv`](../../port/sdk/d3d/resolve_scale_any_spirv.h#L5), [`k_resolve_scale_dxil`](../../port/sdk/d3d/resolve_scale_dxil.h#L7), [`destination`](../../port/sdk/d3d/resolve_downscale.hlsl#L36), [`k_resolve_downscale_spirv`](../../port/sdk/d3d/resolve_downscale_spirv.h#L5), [`k_resolve_downscale_dxil`](../../port/sdk/d3d/resolve_downscale_dxil.h#L7)

On the console, a finished picture must be copied out of the fast picture memory before it can be used as a texture. The console can make it brighter or darker by a power of two on the way. The first program does the same.

The second is for playing at a multiple of the console's resolution. Some of the game's effects, such as glow, take samples at places chosen for the console's picture size. In a larger picture they would miss most pixels. So each block of pixels is averaged into one, and those effects get a picture of the size they expect.

### Reading distances for the sniper scope and other small screens

**Understood** · [`source_pair_start`](../../port/sdk/d3d/depth_gather.hlsl#L18), [`k_depth_gather_spirv`](../../port/sdk/d3d/depth_gather_spirv.h#L5)

For a few effects, such as the screen of a sniper scope, the game reads its distance picture as if it had four values per pixel, although it was drawn with fewer. On the console this picks certain columns and rows of the same memory. This program picks the same ones, for Vulkan. Without it, or if it cannot run, a slower way with several copies gives the same result.

### Simple copies that Direct3D cannot do by itself

**Understood** · [`source_texel`](../../port/sdk/d3d/d3d12_copy.hlsl#L51), [`k_d3d12_copy_vs_dxil`](../../port/sdk/d3d/d3d12_copy_dxil.h#L7), [`source_texel`](../../port/sdk/d3d/d3d11_copy.hlsl#L47), [`k_d3d11_copy_vs_dxbc`](../../port/sdk/d3d/d3d11_shaders_dxbc.h#L7), [`XE_HELPER_ROOT_SIGNATURE`](../../port/sdk/d3d/helper_binding.hlsli#L19)

Vulkan can copy part of a picture into another one and change its size with one command. Direct3D 11 and 12 have no such command for every case. So the port draws a large triangle over the target instead and lets a tiny program fetch the right pixel.

There is one for color, one for the final picture in the window, one for distances, and one for the mask, which has to be copied one bit at a time. Direct3D 11 needs three more, among them one to clear only part of a picture.

The Direct3D 11 file also holds that renderer's versions of the format programs above. A small shared file lets the same source be used for Vulkan and Direct3D.

## Textures, shapes and picture files

### Building the console's description of a texture

**Understood** · [`init_base_texture_header`](../../port/sdk/d3d/xgraphics.cpp#L93), [`s_port_d3d_texture_source`](../../port/sdk/d3d/d3d_port_texture.h#L40), [`PORT_D3D_BUFFER_ID_XENOS_ORDER`](../../port/sdk/d3d/d3d_port_buffer.h#L21)

The game describes each texture with a small record in the console's own layout, and some of its code reads single bits of that record. So the port builds exactly the same records: size, format, number of smaller versions, and where the pixels are. It also answers how much memory a texture needs and where each smaller version begins.

[`port_d3d_texture_get_source`](../../port/sdk/d3d/xgraphics.cpp#L698) goes the other way. It turns a record into plain numbers for the PC renderer, which never sees the console's layout.

Two things do not fit in the record: that two textures share one block of memory, and that data is still in the console's byte order. The port keeps those in a field that the game never uses for textures and buffers.

If the largest version of a texture is not loaded yet, its address means nothing. The code then starts at the next smaller one.

### Reading the points of 3D shapes

**Understood** · [`xenos_vertex_convert_stream`](../../port/sdk/d3d/xenos_vertex.cpp#L812), [`s_xenos_vertex_declaration`](../../port/sdk/d3d/xenos_vertex.h#L183)

A 3D shape is a list of points with a position, a direction, texture places and more. Halo 3 has 22 basic layouts for this, plus a few for lighting. This file holds a copy of the game's own tables and says how each value is stored.

A PC graphics card reads most of these values as they are. Two packed kinds have no PC twin. [`xenos_vertex_convert_stream`](../../port/sdk/d3d/xenos_vertex.cpp#L812) changes them while copying, with a very small loss: values with 11 bits are rounded to 10. It also turns the byte order around where data still has the console's.

All of this changing and matching is only used for the older kind of shader file. The current shaders read the points themselves, straight from the game's data.

### Knowing which uploaded shapes are out of date

**Understood** · [`c_geometry_changes`](../../port/sdk/d3d/geometry_cache.h#L16)

The renderer keeps copies of 3D shapes on the graphics card. When the game loads new data over old memory, the copies made from that memory are wrong. The game can report hundreds of such changes at once.

This code sorts the changed areas, joins the ones that touch, and can then say quickly if a copy lies in one of them. Only those copies are made again. It takes up to 512 changes. With more, it treats everything as changed, which is slower but never wrong.

### Sending new letters to the graphics card

**Understood** · [`s_ui_atlas_upload`](../../port/sdk/d3d/ui_atlas_upload.h#L9), [`PORT_UI_ATLAS_SIZE`](../../port/sdk/d3d/ui_atlas.h#L6)

The sharp letters of the PC version live together in one picture of 2048x2048 pixels. When a new letter is needed, only that letter is sent, and not the whole picture. Letters that lie side by side are sent as one piece.

It holds up to 8,192 letters. When it is full, the text code clears it and starts again in the top left corner. A letter that would not fit is refused.

### Reading and writing PNG and JPEG pictures

**Understood** · [`D3DXLoadSurfaceFromFileInMemory`](../../port/sdk/d3d/d3dx_image.cpp#L458), [`port_image_decode`](../../port/sdk/d3d/d3dx_decode.cpp#L1077), [`s_port_image_info`](../../port/sdk/d3d/d3dx_decode.h#L33), [`port_image_encode`](../../port/sdk/d3d/d3dx_encode.cpp#L1191), [`PORT_IMAGE_JPEG_DEFAULT_QUALITY`](../../port/sdk/d3d/d3dx_encode.h#L14)

The game uses a library of the console to open small picture files, such as map previews in a lobby and pictures from file shares, and to save a screenshot as JPEG. The port has its own version, with nothing borrowed from outside except the unpacking of compressed data.

It reads all usual kinds of both formats, changes the size, and stores the result in the texture format the game asks for. JPEG files are written with the same settings and arithmetic as on the console, at quality 75. A broken file gives an error.

The same reader opens the port's own built-in pictures, such as controller drawings and logos. Pictures over 16,384 pixels on a side are refused.

### Three small math functions of the console's graphics library

**Understood** · [`D3DXMatrixInverse`](../../port/sdk/d3d/d3dx_math.cpp#L18)

The game calls three functions from a console library: turn a table of 4x4 numbers on its side, find its inverse, and move a flat plane with one. The game uses them, for example, to place the pattern of a light. If a table has no inverse, the answer is empty and the target is left as it was.

## Turning the console's shaders into PC shaders

### The file with all translated shaders

**Understood** · [`shader_pack_open`](../../port/shaders/shader_pack.cpp#L624), [`s_shader_pack_file_header_v3`](../../port/shaders/shader_pack.h#L440)

A shader is a small program that tells the graphics chip how to draw one kind of surface. Halo 3's shaders are written for the console's chip, and a PC cannot run them. They are translated once, when the player sets up the game, and stored in one file.

This code opens that file. It checks that all tables lie inside it and that a checksum fits, and it refuses a file made for another version of the game's renderer. When the game asks for a shader, it is found by a fingerprint of the original program. It is only unpacked the first time it is needed, and its own checksum is checked then.

There are different files for Vulkan, Direct3D 12 and Direct3D 11. An older kind, made from other source code, can still be read but is no longer made.

### What shaders and renderer agree on

**Understood** · [`XE_ABI_VERSION`](../../port/shaders/xenos_spirv_abi.h#L46), [`h3_shader_retry`](../../port/shaders/managed_shader_abi.h#L11)

A translated shader expects its numbers, textures and shapes in fixed places. This file writes the agreement down, so that the translator and the renderer cannot drift apart.

There are three versions. Number 5 is the normal one. Number 6 keeps textures in large shared tables, for graphics cards that offer too few fixed places. Number 7 is for older cards that lack a feature the other two need. The shader file records its version.

The launcher looks at the graphics card before setup and picks number 5 or 7. If the game then finds at the start that the card needs number 6 instead of 5, or the other way round, it closes with a special number. The launcher makes the shader file again in that version and starts the game once more. It does this only once, so it can never go in circles.

### The tool that builds the shader file

**Understood** · [`tool_main`](../../port/tools/shaderpack/main.cpp#L56), [`Options`](../../port/tools/shaderpack/shaderpack.h#L18), [`xenos_build`](../../port/tools/shaderpack/xenos.cpp#L344), [`dxil_spawn`](../../port/tools/shaderpack/spawn.cpp#L17)

The launcher runs this program during setup, on the player's own PC and with the player's own game files. That way no shader of the original game has to be passed on.

It reads every map, collects the shaders, translates each different one, and writes the file. Identical results are stored once. A shader that cannot be read from a map is left out with a message. If one cannot be translated, no file is written at all, so there can be no half-finished one. While it works, it reports its progress, which the launcher shows as a bar.

The tool can also use an outside program that makes shaders smaller. The launchers for Windows and Linux turn that step off, so that setup does not depend on what is installed. An outside program is stopped after two minutes, because one once got stuck, and is tried up to three times. The same rule covers Microsoft's compiler for Direct3D 12. If the third try fails too, no file is written.

### Finding every shader in the game's maps

**Understood** · [`map_read_microcode`](../../port/tools/shaderpack/microcode.cpp#L478), [`map_open_bytes`](../../port/tools/shaderpack/map.cpp#L19), [`package_list_maps`](../../port/tools/shaderpack/packages.cpp#L84)

The shaders are inside the map files, reached through several layers of tables. This code opens a map, follows the tables, and collects each shader with the names of its settings. A shader found in many maps is kept once.

Added maps are searched too, also when they are still inside a downloaded console package. That matters because the game only unpacks such a package after setup. A damaged package, or a damaged map inside one, is normally left out with a message. A damaged map file outside a package stops the tool.

A few shaders are not in any map. Some are in the original game program, and a few from the second game update are in the PC game itself. If the PC game is not found, those are left out.

### Shader files for Direct3D 12 and Direct3D 11

**Understood** · [`dxil_build`](../../port/tools/shaderpack/dxil.cpp#L275), [`DXBC_PRELUDE`](../../port/tools/shaderpack/dxbc.cpp#L33)

Direct3D does not take the same kind of program as Vulkan. Here each shader is translated into a readable shader language first, and Microsoft's own compiler then makes the final form.

As a check, each shader is also translated for Vulkan, and both results must agree on every input, output and texture. If any differ, no file is written. The compiler treats warnings as errors. For Direct3D 11, five kinds of warning are switched off first.

Direct3D 11 is older and allows less, so the text is changed for it before it is compiled. That works only on Windows. The tool can keep results that were already compiled, which makes a second run much faster for developers. The launcher deletes them after each build, so for players every build starts from the beginning.

## Inside the shader translator

### Understanding the console's shader programs

**Understood** · [`program_build`](../../port/tools/xenos_spirv/program.cpp#L57), [`alu_decode`](../../port/tools/xenos_spirv/ucode.cpp#L165), [`container_parse`](../../port/tools/xenos_spirv/container.cpp#L40), [`structure_walk`](../../port/tools/xenos_spirv/xenos.h#L714)

This is the first half of the translator. It opens the package around a shader, which lists fixed numbers, inputs and outputs. Then it splits the program into single instructions: calculate, fetch a texture, fetch a point, jump.

[`program_build`](../../port/tools/xenos_spirv/program.cpp#L57) follows the program from start to end and notes what it uses. A plain jump to nowhere, or a read past the end, is an error, and the shader is refused.

The console's programs use jumps. PC shaders want tidy "if" and "repeat" blocks. So the code looks for the shape of such blocks in the jumps. Where it finds none, the translated program keeps a list of steps and hops between them, which is slower but works for any shape.

### Writing a shader for Vulkan

**Understood** · [`translate_shader`](../../port/tools/xenos_spirv/translate.cpp#L1324), [`T`](../../port/tools/xenos_spirv/translate.h#L10), [`emit_tfetch`](../../port/tools/xenos_spirv/io.cpp#L947), [`type_struct`](../../port/tools/xenos_spirv/spirv.cpp#L65), [`Builder`](../../port/tools/xenos_spirv/spirv.h#L112)

The second half writes the new program, one instruction of the console at a time. The aim is the same result, down to the console's odd rules. For example, on that chip zero times anything is zero, even zero times infinity. A PC gives "not a number" there, which can spoil the picture. The rule is added wherever it can matter.

The console may also name a pixel by the corner where it begins. A PC can round that to the pixel before it. So [`fetch_coords`](../../port/tools/xenos_spirv/io.cpp#L648) aims a tiny step inside the pixel. Without it, every fifth column of the menu's background was a copy of its neighbor on a screen 5120 pixels wide.

[`translate_shader`](../../port/tools/xenos_spirv/translate.cpp#L1324) handles the calculations and jumps. The other files handle inputs and outputs, textures and points, and the exact form in which Vulkan wants a program.

### Writing a shader for Direct3D

**Understood** · [`translate_hlsl`](../../port/tools/xenos_spirv/hlsl.cpp#L81), [`H`](../../port/tools/xenos_spirv/hlsl.h#L13), [`hl_emit_tfetch`](../../port/tools/xenos_spirv/hlsl_io.cpp#L398), [`HLSL_PRELUDE`](../../port/tools/xenos_spirv/hlsl_text.h#L5)

This does the same job as the Vulkan side, but writes readable text for Microsoft's compiler. Both start from the same understood program and make the same choices in the same order. The tool compares what both versions read and write, and which shaders come out the same. A mistake there shows up as a difference. A mistake in a calculation does not, because the calculations are not compared.

### Helper shaders for shapes a PC card does not know

**Understood** · [`helper_rect_gs`](../../port/tools/xenos_spirv/helpers.cpp#L189), [`hlsl_helper_rect_gs`](../../port/tools/xenos_spirv/hlsl_helpers.cpp#L29)

The console's chip can draw some things that PC cards cannot. It can draw a rectangle from three corners, which the game uses for full-screen effects. It can also split a surface into smaller triangles on its own, which the game uses for water.

These helper programs fill the gap. One works out the fourth corner. Others tell the PC card how finely to split the water. Direct3D also needs one that turns a single point into a small square. macOS lacks the kind of program used for rectangles, so there the splitting feature does that job.
