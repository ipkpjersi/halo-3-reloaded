# Source review of the 21 files without named address tags

At the start of the review, 1,078 of 1,099 tracked TU C++ files contained at least one named address tag. The remaining 21 are accounted for below. This does not measure the percentage of the game implemented or understood. The [original index](source-index.md) still reports the raw annotations.

## How to read the ratings

Each rating applies to the **specific behaviour described**. Unknown means the purpose is unclear. Identified means we can explain the purpose. Understood adds callers, dependencies, effects and limitations. Verified adds a reproducible check for the stated claim. Retail verified requires comparison with Xbox behaviour. Unassessed means a file has no entry in this review ledger. Existing research elsewhere still counts as evidence for future reviews.

Here, 18 files have selected C++ behaviours exercised offline, one has a checked descriptor table, and two contain only comments. No rating asserts complete behavioural coverage of a file. The tests use stand-ins for the surrounding game. No running game, real network session, GPU or retail files are involved.

## Matching the builds

The [25-row map](record-map.tsv) preserves the disc and Title Update 2 relative addresses. Each of the 15 original source files lists disc addresses in its header. Check the older [metadata layout](../../metadata/tu2-unplaced/README.md) before mixing addresses. For example, the bounding sphere header still lists `0x577aa8` while the [`match`](../../tu/blamlibxbox/geometry.cpp#L14) comment gives `0x591870`. The migration in commit `4c1f08f2` updated that body comment.

With `--history`, [the lookup](../../port/tools/record_index.py) reads the disc metadata at the parent of that migration and joins to [the current records](../../metadata/judge-inputs/retail-names.tsv) on library, object, decorated symbol and development address. It requires one result, the expected file and a matching definition. The Forge integer and float overloads are separated by decorated argument types. Never assign labels by sorted address. The variant encoder and decoder change relative order between builds.

The join is unique for all 25. Original metadata methods vary, with eight `exact`, six `loose`, four `callee`, four `haiku`, two `calls+sim` and one `caller`. Those are upstream classifications. The check cannot prove the original symbol assignment, binary identity or active PC linkage. Four PC implementations and two empty units are classified separately. The lookup leaves the production sources and address annotations untouched.

```sh
python -B port/tools/record_index.py --history
python -B port/tools/record_index.py --find 0x577aa8
python -B port/tools/record_index.py --tsv
python -B port/tools/engine_map.py --reviews
python -B port/tools/tests/record_checks.py
python -B port/tools/tests/test_hs_index.py
```

Only `--history` needs the historical Git object. The [fixture runner](../../port/tools/tests/record_checks.py) compiles three small groups in sequence using Clang++. Pass a group name to run just that group. It includes the 15 original translation units with their includes replaced by stand-ins and extracts selected functions from three PC files.

## Game world and resources

[World checks](../../port/tools/tests/record_world.cpp) run with `record_world`.

### First-person weapon selection

**Verified** · [`weapon_definition_get_first_person_interface_by_character`](../../tu/objectslibxbox/weapon_definitions.cpp#L8)

The first-person weapon caller ([`weapon_definition_get_first_person_interface_by_character`](../../tu/interfacelibxbox/first_person_weapons.cpp#L742)) passes the player's character type. Types 1, 3 and 4 prefer interface 1, while 0, 2 and unknown values use interface 0. The check covers types 0–5, an empty block returning null and fallback to the first interface when the second is absent. A valid interface alone cannot guarantee the animation or model exists.

### Physics model construction

**Verified** · [`physics_model_instance_new`](../../tu/blamlibxbox/physics_models.cpp#L13)

The Havok component ([`physics_model_instance_new`](../../tu/blamlibxbox/havok_component.cpp#L2992)) uses this result before building rigid bodies. It follows object → model → physics tag, copies indices and the world transform, and borrows node and region pointers from the object. Flag bit 11 removes 16 bytes before dividing the region size by ten. The permutation pointer advances eight bytes per resulting region. For a 36-byte sample the offset changes from 24 to 16. Both missing-tag paths return false. The test does not exercise Havok or object lifetime.

### Light bounds

**Verified** · [`geometry_compute_points_minimum_bounding_sphere`](../../tu/blamlibxbox/geometry.cpp#L11)

Lights ([`geometry_compute_points_minimum_bounding_sphere`](../../tu/objectslibxbox/lights.cpp#L1204)) supply eight points. This routine fixes the centre midway between the farthest pair, then expands the radius to include any outside point. Adding a point three units above a four-unit diameter raised the test radius from two to three without moving the centre. The name alone does not guarantee a mathematically minimal sphere. The implementation assumes eight points.

### Map lighting geometry

**Verified** · [`scenario_structure_bsp_get_render_geometry`](../../tu/blamlibxbox/scenario_geometry.cpp#L52)

The render path ([`scenario_structure_bsp_get_render_geometry`](../../tu/blamlibxbox/main_render.cpp#L746)) starts with the level section's geometry. [`scenario_structure_bsp_has_valid_lightmap_geometry`](../../tu/blamlibxbox/scenario_geometry.cpp#L30) also serves geometry sampling ([`scenario_structure_bsp_has_valid_lightmap_geometry`](../../tu/blamlibxbox/geometry_sampling.cpp#L1493)). The check verified selection of baked geometry and fallback to the base mesh when the lightmap tag, per-section data or either lighting bitmap is absent, or when checksum or mesh count differs. It checks selection, not the resulting image.

### Forge property values

**Verified** · [`map_variant_value_pair_get_value_index`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L10)

The object properties menu ([`map_variant_value_pair_get_value_index`](../../tu/interfacelibxbox/gui_screen_object_properties_menu.cpp#L116)) converts values to menu indices. The integer overload takes the exact match first, then the greatest smaller value above −1. With choices 2, 7 and 5, input 6 selects 5. Below the supported range it returns −1. The [`map_variant_value_pair_get_value_index`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L58) float overload truncates distance from the first value in half-unit steps and does not clamp to the second value. Starting from 2, 8.25 yields index 12 even with 7 in the second slot. The menu reads back [`map_variant_value_pair_get_real`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L81) and [`map_variant_value_pair_get_integer`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L105). The test confirms 8.0 for that float example. Callers still determine which values a player can enter.

### Numeric string IDs

**Verified** · [`string_id_number`](../../tu/blamlibxbox/string_ids.cpp#L4)

The team display ([`string_id_number`](../../tu/blamlibxbox/game_engine_display.cpp#L184)) requests a string identifier. The test covers every integer 0–100 mapping to 312–412, plus −1 and 101 returning 0. This only selects a key. Translation and formatting happen elsewhere.

### Audio listener updates

**Verified** · [`update_listeners`](../../tu/blamlibxbox/sound_xaudio_xenon_voice_manager.cpp#L20)

The sound update ([`update_listeners`](../../tu/blamlibxbox/sound_xaudio_xenon.cpp#L185)) supplies a four-bit mask and listener data. Enabled slots receive forward, up, position and velocity in component order. Disabled slots retain their previous data. With only bit 3 set, listener 3 received its velocity and listener 0 kept its previous position. This checks the manager's state before audio mixing.

### Compression memory callbacks

**Verified** · [`blam_zlib_malloc`](../../tu/blamlibxbox/blam_zlib_memory.cpp#L10)

Compression setup ([`blam_zlib_malloc`](../../tu/blamlibxbox/data_compress.cpp#L193)) installs this allocator and [`blam_zlib_free`](../../tu/blamlibxbox/blam_zlib_memory.cpp#L17). They take the heap from the context. A test requesting three items of eleven bytes reached the same pool with 33 bytes and released the returned pointer. Allocation failure depends on the pool's output convention because the wrapper ignores the success flag. Only the success path was exercised.

### Bink audio cleanup

**Verified** · [`BinkAudioDecompressClose`](../../tu/binkxenon/binkacd.cpp#L6)

The wrapper passes the original audio pointer to [`radfree`](../../tu/binkxenon/radmem.cpp#L66), whose header selects the deallocator. A spy checked the pointer handoff. No direct caller appeared in the scanned TU, public header or SDK sources. The test establishes the wrapper contract only. Whether the PC decoder calls it remains open.

## Rendering

[Draw checks](../../port/tools/tests/record_draw.cpp) run with `record_draw`. A recorder accepts draw commands. These tests make no claims about displayed pixels.

### Texture layout

**Verified** · [`XGAddress2DTiledOffset`](../../tu/blamlibxbox/xenon_d3d_library.cpp#L9)

The bitmap builder ([`XGAddress2DTiledOffset`](../../tu/blamlibxbox/bitmap_xenon_cache_builder.cpp#L47)) multiplies the returned block index by bytes per block. The routine rounds the width to a multiple of 32 and combines tile and within-tile coordinates. A 64×32 test with four-byte blocks visited all 2,048 offsets exactly once. The overlapping coordinates of width 33 gave the same offsets as width 64. Other formats and data uploaded to hardware remain outside this check.

### Primitive submission

**Verified** · [`draw_indexed_primitive`](../../tu/graphicslibxbox/rasterizer_primitives.cpp#L16)

Decals ([`draw_indexed_primitive`](../../tu/blamlibxbox/decals.cpp#L1329)) submit indexed geometry. Nine indices became seven strip triangles or three list triangles. The recording checked index buffer binding and start index. Contrails ([`draw_primitive`](../../tu/graphicslibxbox/contrail_gpu.cpp#L1090)) use [`draw_primitive`](../../tu/graphicslibxbox/rasterizer_primitives.cpp#L11), which clears the index binding. Lightmap shadows ([`draw_primitive_up`](../../tu/graphicslibxbox/render_lightmap_shadows.cpp#L551)) use [`draw_primitive_up`](../../tu/graphicslibxbox/rasterizer_primitives.cpp#L22) with caller-supplied vertex data. The latter two paths forward the supplied primitive count.

### Stipple pass

**Verified** · [`rasterizer_stipple_initialize`](../../tu/graphicslibxbox/rasterizer_stipple.cpp#L38)

The object renderer ([`rasterizer_stipple_initialize`](../../tu/graphicslibxbox/render_objects.cpp#L2377)) enters this pass after beginning tiling. A failed shader selection produced no draw. With shader 89 accepted and valid globals, the recorder saw target 8, texture 9, write mask 1 and one full-screen draw using the target dimensions. The function then set the mask to 15 and cleared the sampler. That is a fixed reset, with no test of subsequent graphics state.

## Sessions and multiplayer

[Session checks](../../port/tools/tests/record_network.cpp) run with `record_network`. The packet stand-in records logical values and field order. It does not implement network transport or verify the wire encoding.

### Session lookup

**Verified** · [`get_session`](../../tu/networkinglibxbox/network_session_manager.cpp#L9)

Join processing ([`get_session`](../../tu/networkinglibxbox/network_join.cpp#L733)) looks up an identifier among three slots. Null entries are skipped. The first matching session wins even if another slot has the same ID. An absent ID returns null. The comparison itself is supplied by the session object.

### Game rules in a lobby

**Verified** · [`c_network_session_parameter_game_variant::set`](../../tu/networkinglibxbox/network_session_parameters_game_variant.cpp#L18)

Match preparation ([`game_variant`](../../tu/networkinglibxbox/life_cycle_handler_matchmaking_prepare_map.cpp#L389)) requests the downloaded variant. The setter respects write permission, rejects invalid variants, and schedules an update for a changed variant or when reads are disallowed. Clearing a valid variant zeros its storage. The fixture covered denied, invalid, changed, repeated and cleared requests. [`encode_update`](../../tu/networkinglibxbox/network_session_parameters_game_variant.cpp#L51) writes the validity flag before the optional variant. [`decode_change_request`](../../tu/networkinglibxbox/network_session_parameters_game_variant.cpp#L60) checks decoding, validity and packet errors. The test exercised valid, invalid and cleared input using a simplified variant. The reverse directions live in [`encode_change_request`](../../tu/networkinglibxbox/network_session_parameters.cpp#L3047) and [`decode_update`](../../tu/networkinglibxbox/network_session_parameters.cpp#L3057).

### Matchmaking population

**Verified** · [`matchmaking_hopper_statistics_encode_function`](../../tu/networkinglibxbox/network_storage_files.cpp#L16)

The parameter registry ([`matchmaking_hopper_statistics_decode_function`](../../tu/networkinglibxbox/network_session_parameter_types.cpp#L121)) installs the pair for hopper statistics. Total and playlist populations each gain one in a 32-bit field. [`matchmaking_hopper_statistics_decode_function`](../../tu/networkinglibxbox/network_storage_files.cpp#L23) subtracts one, then checks the stream error. The test round-tripped −1 and 12 through 0 and 13 and rejected a stream error. The values come from elsewhere.

### PC matchmaking search

**Verified** · [`online_session_build_search_result_from_results_buffer`](../../tu/networkinglibxbox/online_session_search_xenon.cpp#L211)

The matchmaking seeker ([`online_session_build_search_result_from_results_buffer`](../../tu/networkinglibxbox/logic_matchmaking_seeker.cpp#L580)) and recruiting seeker ([`online_session_build_search_result_from_results_buffer`](../../tu/networkinglibxbox/logic_recruiting_seeker.cpp#L111)) pass an older task-relative buffer position. On the 64-bit branch, both known task types redirect that position through the task accessor. The converter accepts at most 50 results. It keeps up to two contexts and three properties per result, translates lookup values and copies the name property into the result. Tests covered both redirects, a short name, context and property limits and rejection of a count of 51. No live search was attempted. The [`online_session_search_get_status`](../../tu/networkinglibxbox/online_session_search_xenon.cpp#L103) state machine and service availability remain separate.

### PC campaign command replay

**Verified** · [`relay_flags`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L203)

This PC implementation derives relay flags from evaluator identity. The test used separate synthetic entries and a shared evaluator, checking that aliases share a policy, unknown entries return zero and the first valid policy survives via a plus-one encoding. The mode test checked campaign simulation type 5 and playback exclusion. [`campaign_state_is_host`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L223) selects 5 and the client selects 4.

HS argument evaluation ([`simulation_campaign_state_record_call`](../../tu/blamlibxbox/hs_runtime.cpp#L1424)) can call [`simulation_campaign_state_record_call`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L906). The host checks argument counts, encodes references and records successful commands. Script update ([`simulation_campaign_state_apply`](../../tu/blamlibxbox/hs_runtime.cpp#L795)) reaches [`simulation_campaign_state_apply`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L1200) on the receiving side. An established authority view is required. A missing object on a live command can hold later commands in order for up to [`k_object_wait_msec`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L92) (1,500 ms), subject to [`object_known_missing`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L1297), history and ending conditions. That wait, late join and checkpoint replay are source traces only. See [campaign dispatch](campaign.md) and [global writes](script-globals.md).

### PC networking diagnostics

**Verified** · [`simulation_netstats_input_poll`](../../tu/networkinglibxbox/simulation_netstats.cpp#L591)

The main loop ([`simulation_netstats_input_poll`](../../tu/blamlibxbox/main.cpp#L2909)) records input polls. Player control ([`simulation_netstats_input_submit`](../../tu/blamlibxbox/player_control.cpp#L853)) calls [`simulation_netstats_input_submit`](../../tu/networkinglibxbox/simulation_netstats.cpp#L605) on submission. A second poll replaces the pending timestamp. Polls at 10 and 15 ms followed by submits at 23 and 31 ms produced one 8 ms sample. This measures local poll-to-submit time, not network round-trip time. Simulation ([`simulation_netstats_update`](../../tu/networkinglibxbox/simulation.cpp#L1392)) calls [`simulation_netstats_update`](../../tu/networkinglibxbox/simulation_netstats.cpp#L626), which can close the summary on finish, connection loss or restart. Peer sampling, frame gaps and end-of-game reporting remain outside the timing fixture.

## PC table and empty units

### PC script descriptors

**Verified** · [`hs_function_table`](../../tu/blamlibxbox/hs_function_definitions.cpp#L2416)

The checked claim is table structure. Script dispatch ([`hs_function_table`](../../tu/blamlibxbox/hs_runtime.cpp#L471)) indexes descriptors by opcode. Each supplies a result type, flags, evaluator and parameter information. The PC [`k_campaign_relay_functions`](../../tu/blamlibxbox/hs_function_definitions.cpp#L2914) list supplies evaluator-based policies. [Index tests](../../port/tools/tests/test_hs_index.py) check table order, missing definitions, counts, shared handlers and selected policies. The [name comparison](script-names.md) covers all 1,465 slots. Individual mission behaviour and null slot reachability are separate questions.

### Breakable surface placeholder

**Understood** · [`breakable_surface_crack`](../../tu/blamlibxbox/breakable_surface_crack.cpp#L1)

The file contains comments only. Its note points to [`collision_bsp_test_context_initialize`](../../tu/blamlibxbox/collisions.cpp#L1536), called in the collision path ([`collision_bsp_test_context_initialize`](../../tu/blamlibxbox/collisions.cpp#L317)). No standalone function exists here to test. That finding says nothing about visual crack effects elsewhere.

### Start menu placeholder

**Understood** · [`start_menu_headquarters`](../../tu/interfacelibxbox/start_menu_headquarters.cpp#L1)

The header lists no records. There is no executable statement, definition or registration in this file. The inventory checks that both placeholders remain comment-only. The name is insufficient evidence to assign a menu screen to it or conclude that a feature is missing.
