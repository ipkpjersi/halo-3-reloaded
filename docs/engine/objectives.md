# Squad orders and task status

Use [encounter placement](encounters.md) to establish which squads exist and when they became active. Then separate the assignment request, the current lists, the decision cursor and the task's activation history.

## Three ways to request an assignment

The [opcode comparison](script-names.md) identifies 391 as `ai_set_task`, 392 as `ai_set_objective` and 345 as `ai_flood_disperse`. Searching for the C++ symbol closest to the mission spelling can send you to the wrong body.

| HS slot | Path | Failure semantics |
| --- | --- | --- |
| 391 [`ai_scripting_set_task_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5297) | AI index, objective string ID, task string ID | A missing nonzero task name clears **both** destination indices. |
| 392 [`ai_scripting_set_task2_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5309) | AI index, objective string ID and implicit task name zero | A resolved objective with task −1 means unassigned within that objective. |
| 345 [`ai_scripting_set_objective_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L16444) | AI index and packed AI target | A valid objective with an invalid task retains the objective. The wrapper returns void and the body has actor side effects before target validation. |

[`ai_scripting_set_task`](../../tu/ailibxbox/objectives.cpp#L2662) resolves the first matching [`objectives_objective_get_by_name`](../../tu/ailibxbox/objectives.cpp#L2643) and, for nonzero names, [`objectives_objective_task_get_by_name`](../../tu/ailibxbox/objectives.cpp#L2652). Both name-based wrappers get true from the helper even if no squad was visited or a lookup failed. A failed lookup with a nonempty selection can **remove an existing assignment**.

For the packed path, read [`ai_scripting_set_objective`](../../tu/ailibxbox/ai_script.cpp#L1026) from the beginning. It writes a timer, visits actors for type-specific handling including Flood morph, parasite ejection, kill or destroy, and makes a second pass for swarm dispersal. Only then does [`objective_index`](../../tu/ailibxbox/ai_script.cpp#L1074) face the type 5 and AI-enabled test for squad assignment. [Assembly opcode 0x159](https://github.com/XboxChaos/Assembly/blob/456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml#L1463) and [C20's prototype](https://github.com/Sigmmma/c20/blob/35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/functions.yml#L3197) support the Flood command name and its two AI arguments. Retail equivalence of the combined effects remains unverified.

All three paths can call [`squad_set_objective`](../../tu/ailibxbox/objectives.cpp#L2375) with `temporary=false`. The function stores the new indices, moves squads between assigned and unassigned lists as required and invokes [`finalize_task_change`](../../tu/ailibxbox/objectives.cpp#L2424) on a non-temporary change relative to the saved assignment. Check the old and new list heads as well as the call result.

## When does a decision happen?

[`objectives_update`](../../tu/ailibxbox/objectives.cpp#L213) runs between squads and clumps in [`ai_update`](../../tu/ailibxbox/ai.cpp#L2396).

1. Every objective gets an [`objective_update`](../../tu/ailibxbox/objectives.cpp#L2739) call. Unchanged records return immediately. A changed record zeroes task counts, adds [`living_count`](../../tu/ailibxbox/objectives.cpp#L2764) for valid assignments, checks active squads on **both** lists, runs [`task_update`](../../tu/ailibxbox/objectives.cpp#L2784) and [`task_update_behaviors`](../../tu/ailibxbox/objectives.cpp#L2791), and clears `changed` when there are no active squads.
2. Starting at `next_decision_index`, the scheduler tries at most the number of objectives. A negative or past-end cursor resets to zero **before a probe**. Each probe advances the cursor, including the successful one. The first true [`objective_decide`](../../tu/ailibxbox/objectives.cpp#L626) ends the search.
3. That result becomes true once a changed objective has an assigned or unassigned squad head, before [`decide_task_group`](../../tu/ailibxbox/objectives.cpp#L702) runs. It consumes the decision opportunity even if the assignment stays the same. The accounting also uses [`living_count`](../../tu/ailibxbox/objectives.cpp#L673) here.

For three objectives with cursor 2, a rejected 2 followed by accepted 0 leaves cursor 1. If every probe then fails, the next pass tries 1, 2, 0. A script assignment late in a tick can therefore precede a full decision by several ticks.

## What can HS observe?

[`ai_scripting_task_status_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5323) (393) calls [`ai_scripting_task_status`](../../tu/ailibxbox/objectives.cpp#L2616). Read the conditions in order.

| Result | First matching case |
| --- | --- |
| −1 | Wrong type, invalid objective (signed low 16 bits) or task (bits 16–28) |
| 0 | No `_task_record_activated` history |
| 1 | An actor iterator returns an actor, even if the record is exhausted |
| 2 | Activation test succeeds |
| 4 | Activation test fails and reports exhaustion |
| 3 | Activation test fails without exhaustion |

Slot 394 [`ai_scripting_set_task_condition_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L5336) calls [`ai_scripting_set_task_condition`](../../tu/ailibxbox/objectives.cpp#L1881). A valid type 5 target gets `active_latched = condition` and `exhausted = !condition`. This leaves the separate activation history unchanged. Setting true can still yield status 0.

[`objective_task_test_activation`](../../tu/ailibxbox/objectives.cpp#L2536) checks exhaustion, difficulty and task flag 10, death and minimum-strength limits, and a body-count rule requiring task info and zero squad count. These precede the active latch and script fallback. Status queries supply no task info and `update=false`. They skip the body-count rule and do not persist the activation or exhaustion writes guarded by `update`. They can still evaluate the script fallback. A reported 4 need not correspond to an already stored exhausted bit.

## Reproducible boundaries

Run `python -B port/tools/tests/ai_decisions.py`. The [fixture](../../port/tools/tests/ai_decisions.cpp) extracts the nine functions listed in [the driver](../../port/tools/tests/ai_decisions.py). It verifies the placement gate, name resolution and arguments sent to assignment, task counting with divergent fields, cursor wrap and stop, status precedence, a missing task-info case and the minimum-strength boundary.

The scenario, lists, iterators, decision result, strength, script return and task side effects are controlled inputs. The fixture does not run the packed Flood path, actual list mutation, squad allocation, script interpreter or a mission. To check a live discrepancy record the slot and arguments, selection size, before/after assignment, `changed`, both list heads, cursor, task flags and actor-iterator result on the same simulation machine.
