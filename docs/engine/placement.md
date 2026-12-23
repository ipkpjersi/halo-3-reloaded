# Trigger tests and scripted player placement

[Source map](README.md) · [Script scheduling and relay](campaign.md)

**Question.** A player changes position near a mission trigger. Which decision moved them, and what can a recording prove? The following is a source trace. It does not identify a particular mission script or diagnose any individual recording.

## Who is inside?

The [offline test](../../port/tools/tests/campaign_decisions.py) checks all six faces, a point just inside, a missing object and an unavailable frame. See [test limits](gameplay-reviews.md#trigger-volume-boundary-rules).

[`trigger_volume_get_matrix`](../../tu/blamlibxbox/scenario_trigger_volumes.cpp#L56) builds a world frame from a fixed volume or combines it with the named node on an attached object. Missing objects and unmatched nodes can prevent construction. [`scenario_trigger_volume_test_point`](../../tu/blamlibxbox/scenario_trigger_volumes.cpp#L88) defaults to false, transforms the supplied point into that frame and requires `0 < coordinate < extent` on **all three** axes. A point exactly on a face fails. The following paths use the object's bounding center, so visible overlap does not settle the result.

| Script slot | Decision | Diagnostic event in this branch |
| --- | --- | --- |
| 42 | [`hs_teleport_players_not_in_trigger_volume`](../../tu/blamlibxbox/hs_library_external.cpp#L123) skips players without a unit. For every other player it moves the unit if the [`hs_library_external_trigger_volume_test_object`](../../tu/blamlibxbox/hs_library_external.cpp#L112) test fails. | No direct `PD_VOLUME`. Failure to obtain an attached frame also gives false. |
| 43 | [`scenario_trigger_volume_test_object`](../../tu/blamlibxbox/scenario_trigger_volumes.cpp#L104) checks one object. A missing index (-1) returns false. | `PD_VOLUME` includes the low 16 bits of the object index and a final 0. |
| 44 / 45 | [`hs_trigger_volume_test_objects`](../../tu/blamlibxbox/hs_library_external.cpp#L134) short-circuits on the first passing object for any, or first failing object for all. An empty list returns `require_all`, so any is false and all is true. | Neither emits `PD_VOLUME` here. |
| 46 | [`scenario_trigger_volume_test_players`](../../tu/blamlibxbox/hs_function.cpp#L1406) returns true on the first player unit inside. | No direct `PD_VOLUME`. |
| 47 | [`scenario_trigger_volume_test_players_all`](../../tu/blamlibxbox/scenario_trigger_volumes.cpp#L121) requires at least one player with a unit and all such units inside. With no units, this differs from slot 45 on an empty list. | `PD_VOLUME` includes `found_player` and a final 1. |

The group test is evaluated separately for each player. There is no requirement for all players to be outside together. A previous volume event in a diagnostic timeline can belong to a different check.

## From a flag to a Havok placement

1. Slot 42 enters [`hs_teleport_players_not_in_trigger_volume_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L1369) with a volume and cutscene flag. Each selected unit reaches [`hs_object_teleport`](../../tu/blamlibxbox/hs_library_external.cpp#L419), which derives forward and up from the flag and passes its position onward. Slot 127 uses the same flag helper for one object. Slot 128 uses [`hs_object_teleport_to_point_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L2255) and requires point frame resolution.
2. [`hs_object_teleport_to_position`](../../tu/blamlibxbox/hs_library_external.cpp#L359) can detach a parented object or take it out of limbo. [`object_reset_after_teleport`](../../tu/objectslibxbox/objects.cpp#L3747) zeroes linear and angular velocity, clears rest, releases the Havok component, updates registered object parts and reacquires the component. The caller updates unit facing, aiming and looking vectors and requests an object simulation update.
3. For a player-controlled unit, the flag path calls [`player_move_unit_to_position`](../../tu/blamlibxbox/players.cpp#L1028) with a source index of -1 and a false third argument. It offsets Z by the Havok minimum radius. The third argument becomes `single_pass` in [`player_fix_unit_position`](../../tu/blamlibxbox/players.cpp#L6412). That call supplies a separate **false** final `teleported` argument. With source -1 the path skips the search around another unit and tries the player root at the requested location.
4. With Havok initialized, [`unit_fix_position`](../../tu/objectslibxbox/units.cpp#L6924) needs an unparented unit, a component and a usable rigid body. It tries [`rigid_body_calculate_fixed_position`](../../tu/objectslibxbox/units.cpp#L6987) up to three times, doubling the search radius after failure. Success writes the resolved origin with [`object_set_position_direct`](../../tu/objectslibxbox/units.cpp#L7003). When Havok is uninitialized and a destination is supplied, the [`object_set_position_direct`](../../tu/objectslibxbox/units.cpp#L7014) fallback writes it directly but leaves the return value false.
5. The player helper invalidates the cluster reference and calls [`player_update_unit_after_teleport`](../../tu/blamlibxbox/players.cpp#L2814) only on a true result. This emits `PD_TELEPORT`, clears the root's velocities and invalidates the motion sensor for the player's output users. Source -1 skips velocity inheritance. A false `teleported` argument leaves the `0x800` flag unset by this branch.
6. The outer HS helper ignores the placement result, switches off the positional write for this player and still sets facing. Its last direct transform has a null position for this branch. A turn toward the flag is therefore weak evidence of successful placement.

**Related path.** Slot 129, [`hs_object_set_facing_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L2275), passes `update_player = false`. It skips the player move but still reaches the common reset, including velocity clearing. Slots 127–129 have local object relay policy. Slot 42 is unlisted. No conclusion about replicated movement follows from relay membership alone.

## What a recording can distinguish

- A `PD_TELEPORT` event with a false flag and source -1 is compatible with successful mission-script placement. This combination does not uniquely identify slot 42.
- No `PD_VOLUME` event is required for a group teleport. Even with complete logs, event adjacency cannot identify the calling script. A failed placement can also leave facing or velocity changes without a successful player event.
- To distinguish placement failure from a later physics problem, correlate script slot and tick, volume matrix success, selected unit, target and resolved position, placement return, then the next support/contact and velocity samples. Existing records may omit these values. Compare the same unit on each peer before attributing a difference to networking.
