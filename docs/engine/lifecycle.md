# Game systems, zones and shutdown

[Source map](README.md) · [Mission scripts](campaign.md)

A system number is the zero-based row of [`g_game_systems`](../../tu/blamlibxbox/game.cpp#L661). The [s_game_system](../../include/game/game_system_types.h#L14) fields give its 12 phases. `python -B port/tools/engine_map.py --systems` expands the C++ aggregate in field order, including trailing nulls. At the baseline there are 92 rows and 405 populated callback slots. Of these, 41 explicitly call `game_system_empty_proc`. Repeated callbacks are counted per registration.

## Four different lifetimes

| Lifetime | Enter | Leave |
| --- | --- | --- |
| Process game systems | [`game_initialize`](../../tu/blamlibxbox/game.cpp#L797) reserves game globals and walks 0 → 91, calling every initializer. | [`main_game_dispose`](../../tu/blamlibxbox/main.cpp#L2644) clears `game_globals` before walking 91 → 0. Every disposer is called. |
| Map | [`game_initialize_for_new_map`](../../tu/blamlibxbox/game.cpp#L898) sets `initializing` and calls the 74 populated map initializers in ascending order, then marks the map active. | [`game_dispose_from_old_map`](../../tu/blamlibxbox/game.cpp#L858) clears active zone masks and `in_progress` and calls 74 populated map disposers in descending order. |
| Structure BSP (world geometry) | [`initialize_for_new_structure_bsp`](../../tu/blamlibxbox/scenario.cpp#L725) dispatches added bits in ascending order after the resource checks. | [`main_game_dispose_from_old_structure_bsp`](../../tu/blamlibxbox/main_game.cpp#L497) clears cluster state, then calls [`dispose_from_old_structure_bsp_proc`](../../tu/blamlibxbox/main_game.cpp#L528) in reverse. There are 25 entries on each side. |
| Designer and cinematic zones | [`initialize_for_new_non_bsp_zone_set`](../../tu/blamlibxbox/scenario.cpp#L427) receives added bits. | [`dispose_from_old_non_bsp_zone_set`](../../tu/blamlibxbox/scenario.cpp#L548) receives removed bits in reverse order. Only row 21, game state, has a non-empty procedure in each of these columns. |

An easy name to misread is [`game_dispose_from_old_structure_bsp`](../../tu/blamlibxbox/game.cpp#L878). This helper copies and validates game options, seeds randomness and resets game flags during map startup. The similarly named `main_game_` function above performs the BSP disposal walk. Check the caller and signature before attributing a teardown.

## Zone change and cinematic interruption

1. [`scenario_apply_zone_set_change`](../../tu/blamlibxbox/scenario.cpp#L660) validates the incoming structure mask and calls [`scenario_dispose_old_zones`](../../tu/blamlibxbox/scenario.cpp#L516). Designer switch preparation runs forward with previous/current masks and a pending registry. Rows 55, 56, 72 and 79 have substantive callbacks for decals, effects, cinematics and placement.
2. In row 72, [`cinematic_update_activation`](../../tu/blamlibxbox/cinematics.cpp#L261) checks the current scene against scenario cinematic references and the incoming cinematic mask. If a scene is set and no active match is found, it calls [`cinematic_stop`](../../tu/blamlibxbox/cinematics.cpp#L281) under the Havok lock counter. This branch can finish a cinematic without script slot 801. A separate mask check can also stop the CHUD screen effect.
3. With changed geometry the forward [`prepare_for_new_zone_set`](../../tu/blamlibxbox/scenario.cpp#L677) walk reaches object placement and Bink. Removed bits are `old & ~new`. The engine tears these down before the [`scenario_commit_zone_resources`](../../tu/blamlibxbox/scenario.cpp#L706) check. Failure clears the global zone index and active BSP mask and skips the success branch. A stopped cinematic alone cannot establish that the new geometry loaded.
4. On success, designer notification precedes BSP initialization. A changed nonzero new mask triggers the forward callbacks with `new & ~old`. Removing only some BSPs can therefore send **zero added bits**. Inspect the supplied mask before inferring that a particular BSP was added.

## Visibility and activation

[`game_pvs_update`](../../tu/blamlibxbox/game.cpp#L1664) compares old and new cluster bit vectors separately. Changes to the global and local potentially visible sets each call `change_pvs_proc` with a different Boolean. Rows 55 (decals) and 58 (atmosphere fog) can each receive both calls in a tick. The activation vector has a separate comparison and just one callback, row 33 [`objects_activation`](../../tu/objectslibxbox/objects.cpp#L4559). It checks clusters active now that were absent from the previous set. A visibility change alone does not establish object activation.

## What to inspect on quit

[`main_loop_exit`](../../tu/blamlibxbox/main.cpp#L2665) waits for the render thread. On PC it stops cache copying and joins the title voice thread before unloading. In [`main_game_unload_and_prepare_for_next_game`](../../tu/blamlibxbox/main_game.cpp#L650), a game in progress takes the ending, simulation stop, [`main_game_reset_zone_state_for_unload`](../../tu/blamlibxbox/main_game.cpp#L566) and old-map disposal path. PC file cleanup and physical memory region disposal precede the final system walk.

In that final walk, game save (87) precedes AI (84), Havok proxies (82), Havok (80), scripts (76), cinematics (72), objects (33), simulation (29) and players (25). A fault in an earlier disposer can hide another fault further down. Identify the active walk, row and callback before reasoning about the owner. Registration order describes lifetime, **not** per-tick execution order.
