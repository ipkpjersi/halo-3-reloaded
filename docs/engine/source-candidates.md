# Reviewing function records without a current tag

Run `python -B port/tools/source_index.py candidates` for the reading list. It starts with [the function records](source-index.md) that have neither a current address annotation nor a library classification at the same RVA. At `eac8057f` this selects 904 rows.

The scanner looks for the supplied identifier and simple scopes followed by parameters and an opening brace. For restricted allocation managers it also keys on the final template callback. It strips comments and quoted strings, checks the tracked TU C++ files serially and reports every location it finds. It does not compile, resolve macros, inspect headers, check argument types or choose an overload. A single candidate still needs review. An empty search does not imply missing functionality.

| Candidate result | Rows | Interpretation |
| --- | ---: | --- |
| `owner` | 757 | One body-shaped match in the expected source path |
| `other` | 112 | One match elsewhere. All 112 rows have CIL library metadata without an object path. |
| `multiple` | 14 | More than one match. Use the type, scope and target checks below. |
| `unsupported` | 19 | Special compiler names or template spellings outside the scanner's rules |
| `none` | 2 | Supported spelling with no matching definition in the scanned files |

The tables below record manual leads for all 35 rows outside the single-candidate groups. Each RVA is a lookup key from metadata. Links identify the source evidence to review, without certifying an address or binary match.

## Multiple candidates

| RVA | How to distinguish the candidates |
| --- | --- |
| `0x9b460` | [`cinematic_in_progress`](../../tu/blamlibxbox/cinematics.cpp#L180) is the ordinary definition in the recorded unit. [`cinematic_in_progress`](../../tu/blamlibxbox/game_save.cpp#L173) is a local inline copy. |
| `0xc7f70` | [`ai_vector_from_points3d`](../../tu/ailibxbox/ai_reference_frame.cpp#L182) takes a real point first. |
| `0xd4ca0` | [`ai_vector_from_points3d`](../../tu/ailibxbox/ai_reference_frame.cpp#L193) starts with two AI points. |
| `0x106788` | [`players_first_active_user`](../../tu/blamlibxbox/players.cpp#L545) is in the recorded unit. [`players_first_active_user`](../../tu/blamlibxbox/observer.cpp#L150) has local linkage. |
| `0x1ae788` | The requested [`project_point2d`](../../tu/blamlibxbox/real_math.cpp#L1416) returns a 3D point from a 2D point and plane. [`project_point2d`](../../tu/ailibxbox/sector_geometry.cpp#L384) goes the other direction. The first signature is split by a preprocessor branch. |
| `0x3171d8` | [`scripted_camera_set_animation_relative`](../../tu/blamlibxbox/camera_scripting.cpp#L615) has three long arguments and a short. The [`scripted_camera_set_animation_relative`](../../tu/blamlibxbox/camera_scripting.cpp#L210) overload has additional playback arguments. |
| `0x3360f8` | The [`object_reverse_compute_node_orientations_from_matrices`](../../tu/objectslibxbox/objects.cpp#L2634) overload has only the object and mask. Compare [`object_reverse_compute_node_orientations_from_matrices`](../../tu/objectslibxbox/objects.cpp#L2573). |
| `0x463708` | Both water allocators use the same callback. [`reserve_memory`](../../tu/graphicslibxbox/render_water.cpp#L701) has region 3. The region 1 [`reserve_memory`](../../tu/graphicslibxbox/render_water.cpp#L643) already has its own annotation. |
| `0x46c508` | [`draw`](../../tu/graphicslibxbox/rasterizer_text.cpp#L820) takes a UTF-32 pointer. The [`draw`](../../tu/graphicslibxbox/rasterizer_text.cpp#L684) overload takes a wide character pointer. |
| `0x47ed60` | [`get_target_from_target_type`](../../tu/graphicslibxbox/rasterizer_dynamic_render_targets.cpp#L196) and [`get_target_from_target_type`](../../tu/graphicslibxbox/rasterizer_dynamic_render_targets.cpp#L250) are alternate target branches. Inspect the second for the Xbox branch. |
| `0x47f7a8` | [`compute_LUT`](../../tu/graphicslibxbox/rasterizer_LUT_control.cpp#L65) accepts the gamma ramp. The [`compute_LUT`](../../tu/graphicslibxbox/rasterizer_LUT_control.cpp#L102) overload takes the piecewise-linear form. |
| `0x55b080` | [`actor_ready_to_flip`](../../tu/ailibxbox/behavior.cpp#L7390) takes typed vehicle-flip and joint data. The local [`actor_ready_to_flip`](../../tu/ailibxbox/behavior.cpp#L679) takes generic state pointers. |
| `0x596218` | [`map_variant_value_pair_get_value_index`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L10) searches for a long. |
| `0x596360` | [`map_variant_value_pair_get_value_index`](../../tu/blamlibxbox/scenario_map_variant_utilities.cpp#L58) searches for a float. |

## Special spellings and templates

| RVA | Candidate or limit |
| --- | --- |
| `0x137b38` | [count_bits](../../include/math/integer_math_count_bits.h#L5) is defined in a header. The explicit [`count_bits`](../../tu/blamlibxbox/integer_math.cpp#L8) instantiation names a signed type. Verify the unsigned instantiation separately. |
| `0x1a8158` | [`length`](../../tu/interfacelibxbox/c_gui_widget.cpp#L231) has an explicit [`length`](../../tu/interfacelibxbox/c_gui_widget.cpp#L241) instantiation for 256 characters. |
| `0x1af2b0` | Nested settings constructor [`s_multiplayer_settings`](../../tu/blamlibxbox/game_preferences.cpp#L214). |
| `0x270ca0` | Environment collision shape destructor [`c_environment_mopp_bv_tree_shape`](../../tu/blamlibxbox/havok_shapes.cpp#L192). |
| `0x2c0328` | Three-entry cache availability event queue [`initialize`](../../tu/blamlibxbox/tag_resource_cache_thread_lock.cpp#L80). |
| `0x2c03a0` | Same queue's [`reset`](../../tu/blamlibxbox/tag_resource_cache_thread_lock.cpp#L101). |
| `0x2fca88` | Area set [`player_in_set`](../../tu/blamlibxbox/game_engine_assault.cpp#L556) with explicit three-area [`player_in_set`](../../tu/blamlibxbox/game_engine_assault.cpp#L575) instantiation. |
| `0x3372c8` | Object message queue template [`try_to_append_message_queue`](../../tu/objectslibxbox/objects.cpp#L3045). Check the instantiated message and capacity. |
| `0x358c50` | Collision result assignment [`collision_result`](../../tu/objectslibxbox/projectiles.cpp#L200). |
| `0x3b3ba0` | Verification task [`c_string_verify_task`](../../tu/networkinglibxbox/online_guide_xenon.cpp#L270) takes a file and line. |
| `0x3cbcb0` | Session map [`request_change`](../../tu/networkinglibxbox/network_session_interface.cpp#L1530) specialization. |
| `0x3cbd48` | Session simulation protocol [`request_change`](../../tu/networkinglibxbox/network_session_interface.cpp#L1545) specialization. |
| `0x47c348` | Global light-volume render vertex constants [`initialize`](../../tu/graphicslibxbox/light_volume_gpu.cpp#L837). |
| `0x47c420` | Light-volume update vertex constants [`initialize`](../../tu/graphicslibxbox/light_volume_gpu.cpp#L929). |
| `0x4a4708` | In-class [`get_text_buffer_size`](../../tu/interfacelibxbox/c_gui_widget.cpp#L122) returns the template capacity. Verify the instantiated size separately. |
| `0x4a48a0` | In-class [`get_string`](../../tu/interfacelibxbox/c_gui_widget.cpp#L114) forwards to the stored string. Verify the instantiated size separately. |
| `0x5958c0` | Wide-character tag parser [`xml_get_hexidecimal_attribute`](../../tu/blamlibxbox/xml_parser.cpp#L59). The spelling matches the source. |
| `0x5960c0` | Wide-character parser [`parse_xml_tag`](../../tu/blamlibxbox/xml_parser.cpp#L278). |
| `0x721628` | Possible compiler initializer for [`s_nullAgent`](../../tu/hkcollide/hkNullAgent.cpp#L23). See the [Havok audit](source-index.md). |

## No TU body returned

| RVA | Candidate or limit |
| --- | --- |
| `0x20a598` | The [get_identifier](../../include/sound/sound_effect_manager_internals.h#L63) body is inline in the sound header. [`get_identifier`](../../tu/blamlibxbox/sound_effect_manager.cpp#L268) is a call site in the recorded unit. |
| `0x5efb00` | [deflate_slow](../../include/d3dx9/deflate.h#L94) has a declaration and the D3DX configuration table references [deflate_slow](../../tu/d3dx9/deflate.cpp#L50). The PC link replaces [deflate.cpp](../../port/build/sdk-replaced-units.txt#L10). These references do not establish a definition for the unqualified CIL symbol. It remains unresolved. |
