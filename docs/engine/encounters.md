# From a placement request to an active encounter

A script request, a chosen starting location, an actor and an active squad are four different observations. For a disappearing encounter, keep the packed AI index, absolute squad, fire team, location, returned actor and game tick together. The counters below have different producers.

## Which tick runs the AI?

In [`game_tick`](../../tu/blamlibxbox/game.cpp#L2244), [`ai_update`](../../tu/blamlibxbox/game.cpp#L2284) precedes recorded animations, the game engine, [`hs_runtime_update`](../../tu/blamlibxbox/game.cpp#L2298) and the PVS update. An ordinary script placement during this HS pass can perform work immediately. The next regular squad and objective passes are still ahead of it on a later eligible tick.

[`ai_update`](../../tu/ailibxbox/ai.cpp#L2396) requires the AI gate and a non-predicted simulation for the main pass. [`u_ai_game_is_predicted`](../../tu/ailibxbox/ai.cpp#L2359) tests simulation type 4. With the AI active, player and globals updates precede squads, [objectives](objectives.md), clumps, joint states, swarm spawners, actors, dialogue and flocks. With the gate open on a non-predicted machine, switching from initialized to inactive freezes actors once. Predicted simulation still has a flock path. Check the separate `enabled` test at creation too.

## Script to actor

| HS entry | Input and side effects |
| --- | --- |
| 329 [`ai_scripting_place_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L4575) | [`ai_scripting_place_internal`](../../tu/ailibxbox/ai_script.cpp#L2214) decodes the high three bits. Squad (1) and group (2) expand via [`ai_index_squad_iterator_new`](../../tu/ailibxbox/ai_script.cpp#L548) with count −1. Starting location (4) validates squad bits 16–28, fire team bits 8–15 and location bits 0–7, requests one actor and remembers the containing squad. |
| 330 [`ai_scripting_place2_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L4586) | [`ai_scripting_place2_internal`](../../tu/ailibxbox/ai_script.cpp#L2244) calls creation only for type 1 and positive count. Every argument except −1 still updates `current_squad`, including a group or count zero. Neither HS entry returns a spawn count. |

1. [`squad_create`](../../tu/ailibxbox/squads.cpp#L2445) requires AI enabled. An explicit team and location take a direct branch. The general branch filters by difficulty and, for explicit counts, allocates across teams using the always, normal and total location pools. A positive count is a request.
2. [`fire_team_create`](../../tu/ailibxbox/squads.cpp#L2283) increments [`placed_count`](../../tu/ailibxbox/squads.cpp#L2318) for an in-range location **before** trying an emitter action or creating an actor. A successful emitter submission skips direct placement. Even on the direct path, seat type 6 bypasses the actor call and actor creation can fail. The outer loop subtracts this location count from its budget.
3. [`squad_place_actor`](../../tu/ailibxbox/squads.cpp#L1208) resolves the character, can substitute emitter marker 658, optionally collects garbage, then calls [`actor_place`](../../tu/ailibxbox/actors.cpp#L4003). Follow arguments by position here. The helper argument called `force` in the script layer becomes `created_by_script` at squad creation. The separate squad `force` is false and `collect` true. On the direct path [`created_by_script`](../../tu/ailibxbox/squads.cpp#L2397) supplies bit 1 of the actor flags, read as [`placement_flag`](../../tu/ailibxbox/actors.cpp#L4080) on the unit path. Both HS wrappers above pass false.
4. On success the caller updates the squad, handles task and vehicle state and calls [`squad_run_placement_script`](../../tu/ailibxbox/squads.cpp#L981). A named in-range type 4 script at the location wins over the fire team's fallback. [`cs_attach_command_script`](../../tu/ailibxbox/cl_engine.cpp#L527) marks the old chain for abort and queues if the current script context resolves to this actor. Otherwise it creates the replacement before removing the old chain.
5. When creation reports that some placement was outside emitters, [`ai_handle_squad_placement`](../../tu/ailibxbox/squads.cpp#L799) handles first placement under flag `4`, considers the definition's objective then the parent's fallback, and refreshes status. This path can run after an unsuccessful direct attempt.

## Count the same thing as the consumer

[`ai_scripting_living_count_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5113) uses count type 0 through [`ai_scripting_living_count`](../../tu/blamlibxbox/hs_function.cpp#L5079). In [`ai_scripting_count_internal`](../../tu/ailibxbox/ai_script.cpp#L1205), actor and location inputs use a single actor lookup. For types 0–2 of the **count selector**, a resolved actor contributes one on this branch. Squad iteration uses the field aliases starting with [`count0`](../../include/ai/squad_types.h#L38) rebuilt by [`squad_update_status`](../../tu/ailibxbox/squads.cpp#L1949).

| Squad query | Stored field | Contribution |
| --- | --- | --- |
| HS 378 living | `count0` / `strength` | One per unit plus creature count for swarm actors without a unit |
| HS 383 [`ai_scripting_swarm_count_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5177) | `count1` / `current_swarm_count` | Creature count on the swarm branch |
| HS 384 [`ai_scripting_nonswarm_count_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5190) | `count2` / `current_non_swarm_count` / `living_count` | One per unit. The objective task accumulation reads this field. |

For example, with two unit actors and a swarm of five creatures the refreshed squad living query gives seven. The same assigned squad contributes two when [`objective_update`](../../tu/ailibxbox/objectives.cpp#L2739) rebuilds the task count. Capture the refresh tick as well as the raw fields.

## Activation and evidence

[`squads_update`](../../tu/ailibxbox/squads.cpp#L2239) flushes dirty status before the one-second activation pass, then checks group activation. Group status runs at tick remainder 10 of a two-second period. Active squad status is staggered by the low 16 bits of the iterator index over half a second. There is another dirty flush at the end.

- [`ai_update_activation`](../../tu/ailibxbox/ai_script.cpp#L2402) starts with `count0 > 0`. Flag `0x200` can supply activation. If that flag is clear or activation has never happened, [`ai_script_squad_test_actor_activation`](../../tu/ailibxbox/ai_script.cpp#L2387) walks actors. [`actor_test_activation_cluster_bit_vector`](../../tu/ailibxbox/actors.cpp#L1030) checks locations against potentially visible clusters, including a swarm path.
- That first result resets or increments `inactive_ticks`. While still below 20 seconds, a valid task can rescue an otherwise inactive squad through an active structure BSP and an area cluster intersection in [`ai_script_bit_vector_and`](../../tu/ailibxbox/ai_script.cpp#L2431). This second test occurs **after** incrementing inactivity.
- Positive evidence reloads five seconds of activation time. Without it an active squad loses one interval when more than one remains, otherwise it deactivates. An empty squad can also reach this countdown. [`squad_group_test_activation`](../../tu/ailibxbox/squads.cpp#L1010) propagates activation from children and member squads.
- [`squad_activate`](../../tu/ailibxbox/squads.cpp#L1326) sets bit `0x80` provisionally. At least one already active actor or successful [`actor_set_active`](../../tu/ailibxbox/actors.cpp#L619) retains it and records the time. Failure clears it. Both outcomes increment the PC encounter metric and can mark a valid objective changed.

Read [`PD_ENCOUNTER`](../../tu/ailibxbox/squads.cpp#L1349) as `(squad, objective, any_active, 1)` for an attempt. [`squad_deactivate`](../../tu/ailibxbox/squads.cpp#L1358) emits `(squad, objective, 0, 0)`. Counting these events as spawns would include failed attempts and deactivations, and miss placements that did not change activation.

The [offline fixture](../../port/tools/tests/ai_decisions.py) checks the counted placement gate, argument order and remembered index with a recording creation stub. The rest of the placement and visibility paths above are source traces. No actual scenario, actor or PVS was loaded.
