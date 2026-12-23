# Actor behavior selection

A behavior ID can name a group, an impulse that proposes another ID, a primitive that performs work, or a slot with no header. To reproduce a decision, start with the actor type, current stack and tick, then look up the **ordered** child entries for the parent. Some decisions use custom callbacks without any listed children.

## Find a behavior

```sh
python -B port/tools/behavior_index.py slots
python -B port/tools/behavior_index.py children --actor 9 --parent 46
python -B port/tools/tests/test_behavior_index.py
python -B port/tools/tests/behavior_decisions.py
```

[`global_behavior_info`](../../tu/ailibxbox/behavior.cpp#L17225) has 197 positions. The [index](../../port/tools/behavior_index.py) checks the constructor ID against every populated slot across the AI source files. It records the supplied selection and execution callbacks, source line and state size. Joint constructors pass through shared wrappers before reaching the supplied callbacks, as in [Joint_primitive_behavior](../../include/ai/joint_behavior.h#L71). An empty cell means the field does not apply. A literal `0` is an explicit null argument.

| Header | Count | Role |
| --- | ---: | --- |
| No header | 28 | Separators retained so subsequent IDs stay aligned |
| Impulse | 71 | Calls `get_impulse` to nominate a behavior |
| Group | 23 ordinary, 1 joint | Runs `decide`. For example [`obey_behavior`](../../tu/ailibxbox/behavior.cpp#L16515) has a callback and zero default children. |
| Primitive | 66 ordinary, 8 joint | Supplies optional `perform` and `control` callbacks |

[`behaviors_initialize`](../../tu/ailibxbox/ai.cpp#L1475) builds one list per group and actor type in [`behaviors_initialize`](../../tu/ailibxbox/behavior.cpp#L1818). The source has 166 default entries across 24 groups. Expanding them across 25 actor types with [`global_custom_behavior_list`](../../tu/ailibxbox/behavior.cpp#L1809) produces 4,200 ordered entries, including repeated IDs and one disabled entry. The overrides here come from the PC/Clang branch. These counts describe storage, not distinct choices in play.

[`construct_child_list_internal`](../../tu/ailibxbox/behavior.cpp#L6674) consumes the next pending override in order. Operation 0 inserts immediately, 2 replaces and consumes a matching default, 3 inserts after the last copied default and 4 waits for the end. An inserted child does not change the last copied default. That lets several overrides follow the same anchor.

- Type 1 inserts formation 192 after obey 4 in [`jackal_root`](../../tu/ailibxbox/behavior.cpp#L1650). Types 20–22 insert eight entries after stunned 194, then four after 8, from [`pureform_root`](../../tu/ailibxbox/behavior.cpp#L1695).
- Type 9 replaces guard 5 in [`behavior_presearch_children`](../../tu/ailibxbox/behavior.cpp#L15958) with an unsigned `NONE` in [`combatform_presearch`](../../tu/ailibxbox/behavior.cpp#L1671). It retains the sixth position. The signed conversion in [`test_child_entry`](../../tu/ailibxbox/behavior.cpp#L7546) rejects it before dereferencing the header.
- In [`behavior_root_children`](../../tu/ailibxbox/behavior.cpp#L16447), blind panic 12 occurs twice, with different stimulus indices. Deduplication changes which conditions can trigger it.

## Follow one tick

1. [`actors_update`](../../tu/ailibxbox/actors.cpp#L3359) resets and distributes perception timeslices, normally ten or five when throttled. It continues with other passes over actors. A positive behavior mode reaches [`actor_general_update`](../../tu/ailibxbox/actors.cpp#L3188), which sets `update_valid`, and a successful general update leads to [`actor_input_update`](../../tu/ailibxbox/actors.cpp#L2240). The budget alone does not cap the number of actors that can receive control.
2. [`actor_update`](../../tu/ailibxbox/actors.cpp#L3882) checks `update_valid`. It updates perception, targeting and related state before clearing control, running [`cs_actor_update`](../../tu/ailibxbox/cl_engine.cpp#L760) and invitations, then calling [`action_selection`](../../tu/ailibxbox/behavior.cpp#L10923). Nonpositive modes or inactive actors also have a separate command-script update path in [`actors_update`](../../tu/ailibxbox/actors.cpp#L3359).
3. [`generate_style_vector`](../../tu/ailibxbox/behavior.cpp#L7990) checks a command-script style override first. Otherwise it starts with the squad style or all entries and intersects with vehicle or character style where applicable. [`behavior_build_condition_flags`](../../tu/ailibxbox/behavior.cpp#L897) encodes combat status, vehicle role, and both true and false states of searching, suppressed combat, berserking, broken and cover. The header must include the required bits, pass style and lack the current selection stamp.
4. Selection starts at layer zero. An out-of-range leaf falls back to root 1 or swarm root 142. Groups decide, `-1` backs out and `-2` continues the existing child. For a new child [`behavior_find_layer`](../../tu/ailibxbox/behavior.cpp#L8666) resolves a layer up to 7, then [`behavior_change`](../../tu/ailibxbox/behavior.cpp#L991) can install it. A primitive finishes selection when its perform callback succeeds or is absent. Failure marks it for this selection and backs up.
5. The actor clears output and [`behavior_control`](../../tu/ailibxbox/actors.cpp#L3872) calls the selected primitive's optional control function. Swarms branch separately. Other actors apply persistent script state, destination, firing position, movement, look and combat updates before [`actor_unit_control`](../../tu/ailibxbox/actors.cpp#L2414). A selected behavior alone does not prove the unit received that input.

## Which candidate wins?

The root uses [`behavior_decide_prioritized`](../../tu/ailibxbox/behavior.cpp#L1899). It checks [`behavior_update_running_child`](../../tu/ailibxbox/behavior.cpp#L7493) first. A result of −3 skips the scan and returns no selection. Otherwise a running child restricts the scan to the preceding entries. A positive score can fill an empty result, while displacement of an existing result needs a score above one.

[`behavior_decide_internal`](../../tu/ailibxbox/behavior.cpp#L1852) stops at the running child, skips noninterrupting candidates while one runs, retains the earlier candidate on ties and stops on the first improvement above one. Only the winning setup callback runs. This makes list order observable even when a later entry could produce a higher score.

[`test_child_entry`](../../tu/ailibxbox/behavior.cpp#L7546) applies four entry tests after the header filters.

| Type | Requirement |
| --- | --- |
| 0 | No extra test |
| 1 | Timer index 0–13, never tested or elapsed seconds **strictly greater** than the configured value |
| 2 | Current game time equals the state start tick |
| 3 | The actor has the specified stimulus bit |

An accepted impulse must return an in-range ID that passes another stamp, condition and style check. Its score is 3. Other candidates call their desire callback if present. For any passing test with an index in 0–13, the time is written at [`child_test_times`](../../tu/ailibxbox/behavior.cpp#L7600), even if that candidate does not win.

## Evidence limits

The [offline comparison](../../port/tools/tests/behavior_decisions.py) feeds the source initializers through the actual C++ list constructor and initialization loops using minimal group headers. It checks every offset, count and ordered child ID against the Python expansion. Both share the source array discovery and group registrations. The [selection cases](../../port/tools/tests/behavior_decisions.cpp) call the real entry test and inner decision loop with synthetic desires, impulses, time, style and actor state. No scenario data, full behavior stack or live AI was executed.
