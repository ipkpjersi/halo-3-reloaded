# Motor programs, requests and body activation

[Engine map](README.md) · [Biped decisions](biped-motion.md) · [Contacts](havok-contacts.md)

## Three different number spaces

`python -B port/tools/motor_index.py` reads the PC branch of [motor_programs.cpp](../../tu/objectslibxbox/motor_programs.cpp) and the [unit enums](../../include/units/motor_enums.h). Pass `programs`, `tasks` or `actions` to print the corresponding TSV. Program and action line numbers refer to that translation unit. Task locations include the source file. The tool uses initializer order and resolves the shared ping entry in [motor_tasks_common.cpp](../../tu/objectslibxbox/motor_tasks_common.cpp).

| Lookup | Size at baseline | What selects the handler |
| --- | --- | --- |
| [`g_program_definition`](../../tu/objectslibxbox/motor_programs.cpp#L641) | 16 programs | Active program selects an ordered callback set, including update and move. |
| Program task lists | 133 registrations, 68 definitions, 46 numeric IDs | [`find_task_definition`](../../tu/objectslibxbox/motor_programs.cpp#L933) scans the current program's list in order and returns the first matching task. No within-program duplicate IDs were found. |
| [`g_action_definitions`](../../tu/objectslibxbox/motor_programs.cpp#L719) | 84 slots, 57 distinct non-null definitions | Action ID selects a handler through [action_get_definition](../../include/motor/action_system.h#L54). Several IDs share a handler. Slot 26, `_action_token`, is null. |

The initializer suffix is not an action ID. For example, action 20 points to definition 28. The parser strips one explicit function-pointer cast to expose its target. Table registration does not validate the callback ABI or prove that gameplay can reach a slot. The separate Xbox address table is outside this index.

### What the task enum omits

These are literal registrations in the PC table, with labels from the definitions. Leave the enum column blank where the source has no corresponding name.

| Task ID | Definition label | Programs |
| ---: | --- | --- |
| 21 | [`biped_ground_get_infected`](../../tu/objectslibxbox/motor_programs.cpp#L493) | ground |
| 22 | [`creature_ground_infect`](../../tu/objectslibxbox/motor_programs.cpp#L449) | creature ground |
| 25 | [`vehicle_flip`](../../tu/objectslibxbox/motor_programs.cpp#L459) | vehicle |
| 42 | [`biped_leap`](../../tu/objectslibxbox/motor_programs.cpp#L462) | ground and climb |

### Two traces

**Landing.** An airborne move can request a switch to ground and attach a [setup_land](../../include/units/motor_request.h#L82) request. This sets task 14 and marks the request valid, even with no action and no point. [`mover_move`](../../tu/objectslibxbox/mover.cpp#L65) changes the program before submitting. [`motor_system_submit`](../../tu/objectslibxbox/motor_system.cpp#L225) routes through the new program's submit callback. [`generic_motor_program_submit`](../../tu/objectslibxbox/motor_programs.cpp#L959) finds the task and calls [`biped_ground_land_submit`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L98). That function records a PC landing event after calling `biped_start_landing`. A direct call from [`biped_ground_move`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L1172) does not traverse this submit hook.

**Vehicle exit.** [`player_move_unit_to_position`](../../tu/blamlibxbox/players.cpp#L1028) submits event 20 if the player's unit is still parented at this point. [`action_submit_event`](../../tu/objectslibxbox/action_system.cpp#L226) creates an action request. [`action_submit`](../../tu/objectslibxbox/action_system.cpp#L181) checks the handler and submit pointer. [`unit_action_vehicle_exit_submit`](../../tu/objectslibxbox/actions.cpp#L2865) treats 20 as immediate. This branch is conditional because the [script placement helper](placement.md) can already have detached the unit.

## A velocity request can stop before the body

The connected biped path in [`motor_system_biped_physics_postupdate_moving`](../../tu/objectslibxbox/motor_system_biped.cpp#L516) can request continued activity for non-relaxed acceleration or a true [`biped_should_remain_active`](../../tu/objectslibxbox/bipeds.cpp#L268) result. The latter checks relaxation first. In ordinary live ground mode, squared throttle magnitude at least 0.0001 or an airborne program query can make it true. [`motor_system_in_airborne_state`](../../tu/objectslibxbox/motor_system.cpp#L89) consults a program callback. Ground has no such callback. Airborne uses [`motor_program_return_true`](../../tu/objectslibxbox/motor_programs.cpp#L551).

1. [`motor_system_biped_set_desired_velocities`](../../tu/objectslibxbox/motor_system_biped.cpp#L496) copies a supplied linear velocity into the object **before** forwarding it to Havok.
2. [`havok_object_set_velocities`](../../tu/blamlibxbox/havok.cpp#L1011) returns for a missing component. With object physics bit 9 set it also returns if both requested velocities are absent or their squared magnitudes are at most `9.999999e-09`. This test precedes the activation check.
3. Without an activation request it returns if [`havok_component_has_active_entity`](../../tu/blamlibxbox/havok.cpp#L327) finds no active rigid body. Otherwise eligible non-fixed, non-keyframed bodies receive the requested values. Vehicles have a separate controlling-body branch.
4. With an activation request and a connected component it calls [`havok_component_activate_rigid_bodies`](../../tu/blamlibxbox/havok_component.cpp#L1806) with restart zero. This iterates bodies and calls activate, skipping the optional reset of inactivity counters.

### Evidence and diagnostic limit

The [CPU fixture](../../port/tools/tests/biped_motion.cpp) runs the real biped activity predicate and velocity forwarding functions against a synthetic single dynamic body. With the body inactive and the same nonzero downward request it observes the following results. The last two rows are controls.

| Starting state | Request activity | Object velocity written | Body setter calls | Activation requests |
| --- | --- | --- | ---: | ---: |
| Inactive | No | Yes | 0 | 0 |
| Inactive | Yes | Yes | 1 | 1 |
| Inactive, bit 9 set, zero velocity | Yes | Yes | 0 | 0 |
| Active | No | Yes | 1 | 0 |

The fixture counts calls. It does not simulate the solver or prove that a particular player entered this state. After a teleport, compare the object velocity with the pre-step body velocity and activity, and identify which component survived the rebuild. The placement path can explicitly wake a body through [`object_set_at_rest`](../../tu/objectslibxbox/objects.cpp#L3676). A convincing diagnosis needs the first tick where those states diverge.
