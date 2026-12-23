# From body motion to a network correction

[Engine map](README.md) · [Motor handoff](motor-tables.md) · [Placement](placement.md)

**Which velocity crosses the network?** There are two producers. A unit entity update reads the object's velocity field. The player prediction path calls a getter that may return zero, the controlling body's velocity or the field. A difference between two samples requires context, tick and direction before it means a sync problem. These are distributed simulation paths. Do not project them onto synchronous Lockstep.

## From a body back to an object

During [`object_move`](../../tu/objectslibxbox/objects.cpp#L5889), [`object_respond_to_physics`](../../tu/objectslibxbox/objects.cpp#L5410) runs before the type move callbacks if a component exists. For a connected component with bodies, eligible dynamic controlling bodies write the transform. If active, the body can also write back linear velocity and, unless inertia is infinite, angular velocity. Other branches zero velocities or set rest state. [`object_set_velocities_internal`](../../tu/objectslibxbox/objects.cpp#L1855) assigns supplied fields and, unless notification is suppressed, requests simulation updates for masks 16 and 32. A notification requests work. It does not guarantee a packet.

The [inactive-body fixture](motor-tables.md) demonstrates a divergence **before** this refresh. It cannot establish that the same difference is present when a packet is built.

## Producer A. Unit entity updates

1. [`handle_object_update`](../../tu/networkinglibxbox/simulation_game_units.cpp#L2033) passes the low 14 bits of the mask into [`object_handle_update`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L453). For unparented objects, mask 2 samples position clamped to world bounds. Masks 16 and 32 sample translational and angular velocity, with magnitude limits 350 and 30. Any component difference at least 0.0001 from stored state marks that vector changed. [linear_velocity](../../include/objects/object_datum.h#L59) and [translational_velocity](../../include/objects/object_datum.h#L60) share one union.
2. [`object_update_encode`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L1063) tests component headers. The two velocity fields call [`write_vector`](../../tu/blamlibxbox/bitstream.cpp#L219), which represents magnitudes below 0.03 as zero. Otherwise it writes direction and logarithmically quantized magnitude, with 10 magnitude bits for translation and 8 for angular velocity. The change test and the wire representation have different thresholds.
3. [`object_update_decode`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L1190) reads present components and validates the resulting vectors. [`update_game_entity`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L314) checks the object and attachment. [`apply_object_update`](../../tu/networkinglibxbox/simulation_game_units.cpp#L2553) passes the base mask to [`object_apply_update`](../../tu/networkinglibxbox/simulation_game_objects.cpp#L750). It builds pointers only for present fields and skips parented transforms.
4. [`simulation_query_local_predictive_control`](../../tu/networkinglibxbox/simulation_game_action.cpp#L546) selects context 1 when the simulation is predicted and the controlling player is local. For control type 0 the query can resolve a driver. Otherwise this caller selects context 0. Context and machine role are different concepts.

## Producer B. Player predictions

[`simulation_game_build_player_prediction`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L588) chooses an eligible unit, driven parent or edited object and obtains a predictive entity. It samples origin, orientation and [`object_get_velocities`](../../tu/objectslibxbox/objects.cpp#L542). That getter resolves the ultimate parent, then uses the first matching branch below.

| Condition | Returned velocity |
| --- | --- |
| Object physics bit 9 set | Zero, regardless of stored or body velocity |
| [`objects_is_main_thread_with_lock`](../../tu/objectslibxbox/objects.cpp#L2797) true, component present and [`objects_havok_controlling_body`](../../tu/objectslibxbox/objects.cpp#L503) valid | Body velocity. The getter checks thread index 1 and availability of restricted region 3. It does not require the body to be active. |
| Otherwise | Cached object fields |

The control path stages [`simulation_game_build_player_prediction`](../../tu/networkinglibxbox/simulation_world.cpp#L1890) output for the authority. On the other side the [`prediction_mask`](../../tu/networkinglibxbox/simulation.cpp#L1418) selects players. [`simulation_game_process_player_prediction`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L638) checks the identifier, control or editing relationship, melee state, input flags and parenting before the [`simulation_evaluate_position_update`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L632) call with context 2. Packet delivery, entity identifier remapping and control acknowledgements remain outside this trace.

## How the selector decides

The [context enum](../../include/simulation/simulation_game_position_update_types.h) names three paths. [`simulation_evaluate_position_update`](../../tu/networkinglibxbox/simulation_game_internal.cpp#L559) compares squared distances using **strict greater than**. Both `small_update` and `large_update` mean that the corresponding distance has been exceeded. The table assumes a live, unparented, unedited biped with no recent phantom interaction, linked teleporter or obstruction. Values are engine distance units after [`apply_pc_broadband_network_configuration`](../../tu/networkinglibxbox/network_configuration.cpp#L1389) sets non-vehicle thresholds to 1.5 and 1.25.

| Context | Base decision |
| --- | --- |
| 0 authority | At or below 0.2, adjust velocity. Above 0.2, warp. |
| 1 predicted | At or below 1.5, no correction. Above 1.5, warp position without applying incoming orientation. Linked teleporter endpoints also trigger the warp. |
| 2 client prediction | At or below 0.2, adjust velocity. Above 0.2 through 1.25, warp. Above 1.25, no correction. |

- Vehicle small distance is 0.4. Initial vehicle large distances are 9 and 7.5 in [`network_configuration_initialize_simulation_constants`](../../tu/networkinglibxbox/network_configuration.cpp#L379). A predicted vehicle warp includes orientation. Dead or dying bipeds have different small thresholds. Editing and selection have additional overrides.
- Eligible units with a valid `last_in_phantom_volume_time` less than one second ago can multiply the large threshold by 2.5. The ordinary predicted threshold then becomes 3.75. A parent suppresses the base correction. A locally edited object can also suppress the final result.
- On the non-predicted simulation branch a proposed biped warp with a type-7 shape tests a reduced capsule at the target. Collision changes the decision to a velocity adjustment. That result still needs velocity data to cause a write.

## What actually changes

[`simulation_apply_position_update`](../../tu/networkinglibxbox/simulation_game_internal.cpp#L432) records `PD_POSITION` for an eligible unparented position sample before applying the result. Its warp Boolean combines the two warp kinds. A false value cannot distinguish adjustment from no correction.

- **Adjust velocity.** This branch needs at least one supplied velocity and excludes dead or dying bipeds. Context 2 can suppress each field independently when squared deltas are at most 0.06 linear or 0.01 angular, outside editing. [`simulation_calculate_velocity_for_velocity_adjustment`](../../tu/networkinglibxbox/simulation_game_internal.cpp#L279) bounds the translation correction to 0.05 and the angular correction to 1. Only enabled fields are written.
- **Warp.** [`simulation_warp_object`](../../tu/networkinglibxbox/simulation_game_internal.cpp#L352) can preserve interpolation for nearby unparented, non-locally-predicted bipeds. It calls `object_set_position_direct` then [`object_set_velocities`](../../tu/objectslibxbox/objects.cpp#L3629). The latter requests activation and wakes significant motion. A position-only warp passes null orientation pointers but still forwards supplied velocities.
- **Motor request.** Eligible types submit [setup_handle_simulation_warp](../../include/units/motor_request.h#L42). In the PC task index the only registration for task 6 is the dead program's [`biped_dead_handle_simulation_warp`](../../tu/objectslibxbox/motor_programs.cpp#L477). Ordinary ground and airborne programs do not gain a matching task merely because the caller submitted it. This network path is separate from the scripted player placement helper.

## Reproducible checks

Run `python -B port/tools/tests/biped_motion.py`. The [velocity tests](../../port/tools/tests/biped_motion.cpp) exercise the getter and controlling-body bounds check with synthetic rest, lock and body states. The [correction tests](../../port/tools/tests/position_corrections.cpp) compile the actual selector with one-dimensional positions, fixed configuration inputs and controlled answers to collision, prediction and teleporter queries. They cover threshold equality, the next larger test value, recent phantom history versus exactly one second, obstruction, vehicle, death and parent cases. They do not run the encoder, a physics world or a network session.
