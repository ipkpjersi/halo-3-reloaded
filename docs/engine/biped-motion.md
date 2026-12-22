# Biped motion after placement

[Engine map](README.md) · [Placement](placement.md) · [Havok contacts](havok-contacts.md) ? [Motor tables and activation](motor-tables.md)

**Can a biped be unsupported while its ground program is still running?** Yes. The character component, the active motor program and the clock that measures time without support are distinct. The normal fall decision requires all three. The airborne motor program itself uses ground-mode character physics.

## The two passes in one tick

Read a row as a possible call path for an eligible biped. Parent state, update flags, activity, damage and animation can change which path executes. `objects_post_update` can revisit an object. Do not count callbacks by rendered frame.

| When | Path | Effect |
| --- | --- | --- |
| After scripts, before the world step | [`objects_update`](../../tu/objectslibxbox/objects.cpp#L6439) → [`object_update`](../../tu/objectslibxbox/objects.cpp#L6598) → [`object_type_update`](../../tu/objectslibxbox/object_types.cpp#L588) | Calls type updates in part order and type post-updates in reverse. This is where the mover's **post-update** runs, before the world step. |
| Same pass | [`mover_post_update`](../../tu/objectslibxbox/mover.cpp#L40) → [`motor_system_update`](../../tu/objectslibxbox/motor_system.cpp#L205) | Tests interruption, updates actions, rereads the current program, calls its update, then performs motor post-processing. A program change during action update matters. |
| Before integration | [`pre_simulation_update`](../../tu/objectslibxbox/objects.cpp#L6635) → [world step](havok-contacts.md) | Captures body state for comparison with the later collision result. |
| After world and proxy movement | [`objects_move`](../../tu/objectslibxbox/objects.cpp#L6410) → [`object_move`](../../tu/objectslibxbox/objects.cpp#L5889) → [`objects_object_type_move`](../../tu/objectslibxbox/objects.cpp#L5878) | Runs the parts' move callbacks. The mover registers [`mover_move`](../../tu/objectslibxbox/object_types.cpp#L280). |
| Same move pass | [`mover_move`](../../tu/objectslibxbox/mover.cpp#L65) → program move → [`set_program`](../../tu/objectslibxbox/motor_programs.cpp#L971) | A returned program other than none requests a transition. The 64-bit path reacquires the object and state after the callback. A valid motor request is submitted after switching programs. |

## Decision trace

1. **Enter ground.** [`biped_ground_activate`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L1143) resets `airborne_ticks` to 0 and `ticks_since_jump` to 127. These are distinct signed bytes in [biped_ground_program_state](../../include/motor/biped_ground_program_state.h#L8).
2. **Count unsupported updates.** [`biped_ground_update`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L1552) requires a component and passes a parent/root check. Character `m_flags & 2` increments `airborne_ticks` up to 127. Otherwise the count resets. Mask 1 feeds a separate slipping counter. The count sees the component state already present at update time.
3. **Re-evaluate contact.** [`biped_ground_move`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L1172) passes a recent-jump flag while `ticks_since_jump × tick_length < 0.16`. [`motor_system_biped_move`](../../tu/objectslibxbox/motor_system_biped.cpp#L569) can return false without a fresh contact evaluation. When the ground-mode move runs, [contact resolution](havok-contacts.md) updates the component's mask 2. A successful move in ground mode with output mask 2 also calls `biped_start_landing`.
4. **Decide whether to fall.** Jump success short-circuits the fall check. Otherwise [`biped_ground_can_fall`](../../tu/objectslibxbox/biped_ground_motor_program.cpp#L765) requires object physics bit 9 clear, character mask 2 set, enough counted ticks, and ground physics mode. This check is outside the successful-move branch. It can read a retained flag.
5. **Enter air.** [`biped_airborne_activate`](../../tu/objectslibxbox/biped_airborne_motor_program.cpp#L102) switches character physics to ground mode if needed. [`biped_airborne_update`](../../tu/objectslibxbox/biped_airborne_motor_program.cpp#L210) passes true for the airborne update input. A second way into air is task 7, [`biped_force_airborne_submit`](../../tu/objectslibxbox/motor_tasks_common.cpp#L721), which directly requests the airborne program.
6. **Land.** [`biped_airborne_move`](../../tu/objectslibxbox/biped_airborne_motor_program.cpp#L159) needs a successful motor move, ground physics mode and move output mask 2. It packages landing velocity into a request and returns the ground program. If this fails, it calls [`biped_falling_damage`](../../tu/objectslibxbox/motor_system_biped.cpp#L722) only on the non-predicted branch. A call is not proof that damage was applied.

### Timing evidence

The fall threshold is `int(ticks_per_second × 0.18 × effective_scale + 0.5)`, where a nonpositive definition scale selects 1. The ground update counts prior observations and the move checks current state. The table gives required **counter values**, not a guaranteed delay after teleportation.

| Simulated tick rate | Scale 0.5 | Default | Scale 2 |
| --- | ---: | ---: | ---: |
| 30 Hz | 3 | 5 | 11 |
| 60 Hz | 5 | 11 | 22 |

The [CPU fixture](../../port/tools/tests/biped_motion.py) exercises ten extracted functions in the biped checks plus the [position selector](position-corrections.md). It tests the tick immediately below each threshold, equality, nonpositive scales, all three other fall gates, the 0.16-second boundary at 30 Hz, jump bypass, landing request, prediction branch and velocity clamp. Both rates are fixture inputs. The [stand-ins](../../port/tools/tests/biped_motion.cpp) supply timing, observed contacts and action results. This does not simulate a world, run the scheduler or confirm retail parity.

## Where gravity enters

The object update builds input in [`biped_initialize_character_physics_update_input`](../../tu/objectslibxbox/motor_system_biped.cpp#L1068). Gravity starts at the physics constants. A player applies the movement trait multiplier. Otherwise the actor-gravity branch scales by biped scale. Follow argument positions through [`character_physics_update_input_datum_initialize`](../../tu/objectslibxbox/motor_system_biped.cpp#L925). The parameter named `use_actor_gravity` also supplies the update input's airborne bit. `movement_scale` receives gravity. The input-gravity bit comes from the prior character mask 1 via [`motor_system_biped_character_physics_flag`](../../tu/objectslibxbox/motor_system_biped.cpp#L961).

[`motor_system_biped_physics_preupdate_moving`](../../tu/objectslibxbox/motor_system_biped.cpp#L1230) runs [`c_character_physics_component::update`](../../tu/blamlibxbox/character_physics.cpp#L701). In the ground mode, [`update_internal`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L244) branches on **update input** flags.

- With bit 0 clear, construct velocity in the requested basis and suppress the gravity flag.
- With bit 0 set and bit 2 set, steer horizontal velocity and subtract `tick_length × movement_scale` from vertical velocity. This subtraction does not depend on the input-gravity bit.
- With bit 0 set and bit 2 clear, project desired movement, clamp the requested velocity change, then consider adhesion, friction and gravity. An unclipped change or snap-to-ground clears `apply_gravity`. Adhesion has a separate [`character_physics_mode_ground_adhesion_forces_disabled`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L88) and can contribute even when the gravity term is absent. A subsequent acceleration limit can further modify velocity.

[`character_physics_mode_ground_clamp_velocity_change`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L125) limits the delta magnitude to speed × tick length, with a conditional opposing-direction boost above 0.8. The output gravity flag feeds character mask 1 at [`m_flags`](../../tu/blamlibxbox/character_physics.cpp#L779). That flag alone cannot tell us whether the airborne subtraction ran.

[`motor_system_biped_physics_postupdate_moving`](../../tu/objectslibxbox/motor_system_biped.cpp#L516) can submit desired velocity for a connected character and keep the body active when accelerating. With object physics bit 7 clear it directly advances position and clears desired velocity. A movement input followed by a fall is compatible with several branches. This sequence alone cannot identify the cause.

## What to capture across the first two ticks

At placement record the outcome, object and component IDs. At pre-update record program, mode, object bits 7 and 9, character masks 1 and 2, timers and gravity scale. At move record whether it actually ran, body activity and both output masks. At the next update check whether the prior result incremented the counter or whether activation reset it. Keep peers and clocks separate. No runtime trace is implied by this source map.

## Source questions

The downhill interpolation branch at [`downhill_k0`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L356) tests `k < downhill_k0` after `k <= downhill_k0` failed. With stable inputs this branch is unreachable. The adjacent formula references both downhill thresholds. That establishes an inconsistency worth comparing to independent evidence. It does not establish which comparison, if any, should change.
