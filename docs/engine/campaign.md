# From a scenario to a mission script call

[Source map](README.md) · [System and zone order](lifecycle.md) · [Placement](placement.md)

## Getting onto the scheduler

1. System 76 registers [`hs_initialize_for_new_map`](../../tu/blamlibxbox/game.cpp#L766). Its [`hs_initialize_for_new_map`](../../tu/blamlibxbox/hs.cpp#L2323) overload can connect scenario syntax nodes, postprocess compiled syntax and verify AI scripts. It initializes object lists and calls [`hs_runtime_initialize_for_new_map`](../../tu/blamlibxbox/hs_runtime.cpp#L1885).
2. The runtime validates thread arrays and marks itself initialized. With a scenario present, it creates a temporary global initializer thread, evaluates each global root, reconciles writes and deletes that thread before creating scenario threads. A script event during loading can come from this temporary thread.
3. [`hs_runtime_initialize_threads`](../../tu/blamlibxbox/hs_runtime.cpp#L1238) selects scenario script types 0, 1 and 2 on the non-predicted path. When `game_is_predicted()` is true, it selects **only type 1**. [`hs_thread_new`](../../tu/blamlibxbox/hs_runtime.cpp#L253) allocates from the deterministic array. Type 1 starts dormant at `sleep_until = -2`. The other two start at zero. `PD_SCRIPT` records the allocation attempt and success, not each execution of the body.
4. The [system table](lifecycle.md) is one route into this code. The game engine can also dispose and [`hs_runtime_initialize_for_new_map`](../../tu/blamlibxbox/game_engine.cpp#L3721) again before object creation. Seeing two sets of thread creations does not by itself prove duplicate execution.

## Order inside a tick

[`game_tick`](../../tu/blamlibxbox/game.cpp#L2244) builds an update, records it for films and applies the before-game phase. Bit 0 of `update.flags` gates the following ordered subsequence.

| Phase | Relevant operations |
| --- | --- |
| Before scripting | Player pre-update, deterministic seed pulse, AI, recorded animations, game engine and results |
| Scripting | [`hs_runtime_update`](../../tu/blamlibxbox/game.cpp#L2298) followed by visibility and water ripple updates |
| Objects and physics | Activation regions, object update, acceleration flush, proxy update, Havok step, proxy movement, object movement and post-update |
| Later in the tick | Player post-update, game loss, save processing, cinematic update and scripted camera tick |

If the bit is clear the alternative branch flushes tracked accelerations. Distribution occurs on both paths. Only the flagged path increments game time. A script can change placement before physics runs in the **same tick**. The next sampled position can already contain physics movement.

[`hs_runtime_waiting_for_players`](../../tu/blamlibxbox/hs_runtime.cpp#L768) is a PC gate for distributed, non-predicted campaign games. It waits for any player with a unit and latches that observation until time decreases. It does not check that every player has spawned. After this gate, [`hs_runtime_update`](../../tu/blamlibxbox/hs_runtime.cpp#L790) applies incoming campaign state before checking runtime initialization. It visits deterministic threads, clears a `-3` block when command scripting permits, and runs those with `0 <= sleep_until <= time`.

## What actually runs

For a value that changes between a call and its destination, trace the [actual and desired types](script-types.md). This also explains why a single AI selection can yield a different result when used as a unit or an object list.

[`hs_thread_main`](../../tu/blamlibxbox/hs_runtime.cpp#L435) enters the script root through [`hs_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L320) on an empty stack. A frame with expression flag `2` calls [`hs_script_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L2480). Otherwise `constant_type` selects an evaluator in [`hs_function_table`](../../tu/blamlibxbox/hs_function_definitions.cpp#L2416). On normal completion of a script thread, types 0 and 1 are parked at `-1`. Type 2 can run again. Cleanup scripts have a separate frame transition.

- Slot 21, [`hs_evaluate_sleep_until`](../../tu/blamlibxbox/hs_runtime.cpp#L2564), starts with period 30 and timeout -1. Script ticks are converted through [`hs_runtime_ticks_to_seconds`](../../tu/blamlibxbox/hs_runtime.cpp#L207) at 30 per second. The evaluator checks the condition before timeout, schedules another evaluation if necessary, clamps the wait to at least one simulation tick and caps the wake time at a finite deadline.
- Slot 22, [`hs_evaluate_wake`](../../tu/blamlibxbox/hs_runtime.cpp#L1084), looks up an existing thread by script. [`hs_wake`](../../tu/blamlibxbox/hs_runtime.cpp#L1353) ignores states -1 and -3. It can restore a previous sleep time or pop a waiting condition frame. A wake command does not guarantee a fresh thread or immediate execution.

## Dispatch index and predicted co-op

`python -B port/tools/hs_index.py --find 42` returns the zero-based slot, evaluator, source line, relay policy, return type, formal arguments, flags and definition line. The tool follows actual pointer array order. The definition suffix is not the slot number. The parser checks the current C++ initializer format and seven evaluator source files. It does not infer the original scenario command spelling or resolve arbitrary C++ macros.

At the baseline, 1,465 slots reference 917 distinct named evaluator bodies plus one null entry. Slot 3 (`cond`) has a zero evaluator. Its reachability from compiled syntax remains unknown. Of the named entries, 493 slots share [`main_noop_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L12259), which immediately returns zero. Another 27 share [`hs_print_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L13765), which evaluates arguments before returning zero. Neither count establishes missing retail functionality.

Use the [script name lookup](script-names.md) to go from public command to opcode or from an evaluator to its script spellings. Preserve the opcode in traces. Four pairs of abort commands have identical public names and argument types but write to different places.

The PC host records zero-argument calls at dispatch and records evaluated arguments in [`hs_arguments_evaluate`](../../tu/blamlibxbox/hs_runtime.cpp#L1382). [`simulation_campaign_state_record_call`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L906) checks host role, relay membership, argument count and encoding. [`relay_flags`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L203) matches evaluator pointers in [`k_campaign_relay_functions`](../../tu/blamlibxbox/hs_function_definitions.cpp#L2914). This explains why 292 entries cover 295 slots.

| Policy at baseline | Slots | Meaning in the receiver |
| --- | ---: | --- |
| State | 252 | Eligible during history catch-up as well as live delivery |
| Transient | 38 | Skip historical playback of one-shot calls |
| Local | 5 | Skip missing or already replicated objects on the local-only path |
| Unlisted | 1,170 | No call through this relay. Other replication paths may still carry the result. |

[`simulation_campaign_state_apply`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L1200) requires a client and an established authority view. [`make_call`](../../tu/networkinglibxbox/simulation_campaign_state.cpp#L380) checks the command and decodes arguments. When applying a call, the evaluator receives thread index -1, reads the supplied arguments and bypasses the usual [`hs_return`](../../tu/blamlibxbox/hs_runtime.cpp#L576) stack write. The index describes eligibility. Delivery, object availability and application require separate evidence.

Global assignments have a [separate relay filter](script-globals.md). For a missing value, check the encoded global index, its backing storage and any aliases before looking at the function relay.

## Cinematics and checkpoints share the tick

The [offline checkpoint test](../../port/tools/tests/campaign_decisions.py) supplies a simulated clock and safe or unsafe answers. In an ordinary save the player iteration sets [`body_vitality`](../../tu/blamlibxbox/game_save.cpp#L281) to 1 and clears [`body_stun_ticks`](../../tu/blamlibxbox/game_save.cpp#L282) only for a valid unit below 1. A state 4 save takes the [`director_reset`](../../tu/blamlibxbox/game_save.cpp#L267) branch and skips those writes. The fixture observes the call through a stand-in. See [timing and test limits](gameplay-reviews.md#checkpoint-timing-and-player-health).

Slots 800 and 801 call [`cinematic_start`](../../tu/blamlibxbox/cinematics.cpp#L328) and [`cinematic_stop`](../../tu/blamlibxbox/cinematics.cpp#L351). Start inhibits player input, disables AI dialogue, marks the cinematic active and selects camera mode 5. Stop re-enables input and dialogue, clears the cinematic flags and selects mode 1. A [zone switch](lifecycle.md) provides another stop path. The later [`cinematic_update`](../../tu/blamlibxbox/cinematics.cpp#L1427) includes subtitle timing.

Slot 914 queries save safety. Slots 917, 919, 920 and 1251 request states 1 (safe), 2 (no timeout), 3 (immediate) and 4 (cinematic skip). [`hs_function_game_save`](../../tu/blamlibxbox/hs_function.cpp#L1101) only raises the request priority and resets its counters on an increase. Slot 918 clears the request.

[`game_save_update`](../../tu/blamlibxbox/game_save.cpp#L197) processes only state 4 during a cinematic. Outside one, positive requests are active. Immediate requests cancel when the game is lost. Ordinary requests need three consecutive successful safety checks, with a countdown reset to the tick equivalent of 0.33 seconds between checks. State 1 can time out after eight seconds. State 2 bypasses that timeout. A pending request can outlive a cinematic. The timer uses the original request time.

`PD_CHECKPOINT` records the save or cancellation decision before [`main_save_map`](../../tu/blamlibxbox/game_save.cpp#L287). Despite its name, [`reset_requested`](../../tu/blamlibxbox/game_save.cpp#L193) is the flag set by this helper. [`main_loop_process_global_state_changes`](../../tu/blamlibxbox/main.cpp#L3337) checks zone and scenario changes before consuming the flag. It calls [`game_state_save`](../../tu/blamlibxbox/main.cpp#L3431) only while a game is in progress, then clears the request. The separate shutdown flag gates save-and-exit. A save decision alone does not establish that a persistent write finished or that a checkpoint can be reopened.
