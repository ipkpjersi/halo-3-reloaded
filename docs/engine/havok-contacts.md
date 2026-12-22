# Havok step, collision contacts and support

[Engine map](README.md) · [Biped motor decisions](biped-motion.md) · [Scripted placement](placement.md)

A useful order for a floating-player report is **component → active body → recorded contact → ground decision → moving support → motor transition**. These are separate decisions with separate evidence. The source has been traced through these branches. No mission or solver was run.

## World and body

- [`havok_initialize_havok_world`](../../tu/blamlibxbox/havok.cpp#L2165) sets world gravity to zero, selects the eight-iteration soft solver preset and requests continuous simulation. [`g_phys_world_force_mt_simulation`](../../tu/hkdynamics/hkWorld.cpp#L2152) can override that choice before [`phys_continuous_simulation`](../../tu/hkdynamics/hkWorld.cpp#L2165) is selected. The path below assumes the continuous choice.
- [`build_character_component`](../../tu/blamlibxbox/havok_component.cpp#L2821) sets component mask 2 on the live character branch and clears it for a dead character. [`pre_simulation_update`](../../tu/blamlibxbox/havok_component.cpp#L3537) requires connection and an active entity. It bounds velocities and calls [`update_rigid_body_pre_simulation_state`](../../tu/blamlibxbox/havok_component.cpp#L627) before its generic acceleration call. The call requires an active body, component mask 2 clear and motion type other than 6 or 7. The [character controller](biped-motion.md) computes its own vertical term. Zero world gravity does not establish a missing force.
- [`havok_update`](../../tu/blamlibxbox/havok.cpp#L2103) sets `update_in_progress` around one world step with the game tick length. [`phys_world::step_delta_time`](../../tu/hkdynamics/hkWorld.cpp#L408) forwards to the selected simulation. The [`phys_simulation::step_delta_time`](../../tu/hkdynamics/hkSimulation.cpp#L107) success path integrates, collides, then advances time. Each stage checks the prior result. Do not assume all three ran on a failed step.
- The continuous [`collide_internal`](../../tu/hkinternal/hkContinuousSimulation.cpp#L920) runs island broadphase then narrowphase collision detection. [`advance_time_internal`](../../tu/hkinternal/hkContinuousSimulation.cpp#L224) processes pending time-of-impact events. These events are distinct from the persistent manifold contacts that the character iterator reads.

## Contact lifetime

| Stage | Source and guards |
| --- | --- |
| Add | [`contact_point_added_callback`](../../tu/blamlibxbox/havok_listeners.cpp#L233) checks rejection, both bodies and manifold type. [`add_contact_point_to_havok_component`](../../tu/blamlibxbox/havok_listeners.cpp#L269) resolves the other component or BSP, obtains surface/material data and updates the stored point for the callback side. |
| Store | [`notify_contact_point_added`](../../tu/blamlibxbox/havok_component.cpp#L1986) requires recording enabled. [`add_contact_point`](../../tu/blamlibxbox/havok_component.cpp#L1949) admits up to 60 points per body. At capacity, the non-physics-model biped path can replace the eligible point with the lowest normal Z and no impact reference. This bound applies to the recorded list. It is not a limit on all contacts the solver can examine. |
| Refresh | [`contact_process_callback`](../../tu/blamlibxbox/havok_listeners.cpp#L196) dispatches from the side that fired. Processing uses the corresponding body and other-body indices. |
| Remove | [`contact_point_removed_callback`](../../tu/blamlibxbox/havok_listeners.cpp#L218) routes to [`notify_contact_point_removed`](../../tu/blamlibxbox/havok_listeners.cpp#L253). The body's [`remove_contact_point`](../../tu/blamlibxbox/havok_component.cpp#L1833) matches the description, deletes immediately outside the step or marks the point during the step. [notify_is_deleted](../../include/physics/havok_contact_point.h#L39) sets lifecycle mask 2. |
| Retire | [`havok_post_process_simulating_entities`](../../tu/blamlibxbox/havok.cpp#L2078) covers simulating entities and queued deactivated entities that stayed inactive. [`impacts_post_process_havok_entity`](../../tu/blamlibxbox/impacts.cpp#L1898) reads and clears lifecycle flags, then removes destroyed entries. The [`remove_contact_point`](../../tu/blamlibxbox/havok_component.cpp#L1851) index overload drops an impact reference before removing the array entry. |
| Read | The [c_havok_contact_point_iterator](../../include/physics/havok_contact_point_iterator_inlines.h#L7) starts at body 0 and calls [`c_havok_contact_point_iterator::next`](../../tu/blamlibxbox/havok_contact_points.cpp#L23). Filtered iteration skips lifecycle bit 1. A pair of list indices is not a durable contact identifier across removal. |

## Two ground decisions

**During update, what support motion should we inherit?** [`character_physics_update_input_datum_initialize_ground`](../../tu/blamlibxbox/character_physics.cpp#L579) copies the old support component, rigid body, matrix and plane. The ground-mode [`update`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L645) clears its stored support IDs. A localized velocity solution takes priority. Otherwise [`update_ground_velocity`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L684) considers contacts below `position.z + radius - 0.001` with normal alignment above 0.8660254 to the prior ground plane. For finite inputs it keeps the highest such alignment.

A matching component and body are needed before inheriting point velocity. Stopped-vehicle and actor-control checks can veto it. A new candidate can still write the next support IDs and matrix even when this pass returns false. The accepted velocity is subtracted before controller work and added back afterward. A player can stand on static geometry without a moving support event.

**During move, should the next update count time without ground?** [`biped_initialize_character_physics_move_input`](../../tu/objectslibxbox/motor_system_biped.cpp#L419) calls [`character_physics_move_input_datum_initialize`](../../tu/blamlibxbox/character_physics.cpp#L312). This is a different flag layout from the update input. On this biped path the arguments for `velocity` and `up` are world-matrix up and unit throttle respectively. The rigid body's pre-simulation velocity is fetched separately. Read argument positions before assigning a physical meaning to a dot product.

| Move input bit | Set by this path |
| --- | --- |
| 0 / 1 | Object physics bit 9 / airborne motor input |
| 2 / 3 | Combined animation flags / recent jump |
| 4 | Initially false |
| 5 / 6 | Both take `force_ground` at initialization |
| 7 / 8 | Early mover velocity available / actor index present |

[`c_character_physics_component::move`](../../tu/blamlibxbox/character_physics.cpp#L344) initializes output and dispatches by mode. Ground-mode [`move`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L1094) clears output bit 0 first. It skips the search for interpolation, rest without airborne input, a recent jump or bit 4. The recent-jump and bit-4 paths explicitly set bit 0 before the final activity check.

1. The first pass over filtered contacts tracks a fastest reference and a separate best reference. It tests contact/surface normal agreement, the other component or approach speed, climbability and sticking. For the biped initializer [`motor_system_biped_input_initialize_ground`](../../tu/objectslibxbox/motor_system_biped.cpp#L453) receives false for `ground_enabled`. A valid best contact already classified as ground takes the direct branch, records the plane and sets output bit 1.
2. Otherwise [`calculate_ground_contact`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L804) considers prior support, localized or early movement, slip limits and snap/force settings. The regular selection loop requires both original and current dot products below -0.025. It can choose up to three planes. A forced first-plane fallback has separate rules. [`build_composite_ground_plane`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L499) combines these. Success needs at least one plane and either force-ground or a composite Z strictly above the effective minimum.
3. The fallback computes a landing speed from positive approach velocities at sufficiently low contacts for airborne input. On success the caller gives [`set_contact`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L157) the composite plane but the **fastest** reference for material information. It sets move bit 1 only with a valid first-pass best reference. A successful plane calculation and a landing request are different observations.
4. Failure sets bit 0. The [`havok_component_has_active_entity`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L1215) check can clear this bit again. A physics-only surface can invalidate the output contact separately. The component finally copies move bit 0 to [`m_flags`](../../tu/blamlibxbox/character_physics.cpp#L382) mask 2. Inactive-body suppression is a concrete reason to inspect body activation before blaming the fall timer. Whether it explains a real teleport incident remains open.

## Reading diagnostics

| Local event | What is recorded | What absence cannot rule out |
| --- | --- | --- |
| [`PD_SURFACE`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L254) | Component low 16 bits, friction × 1000, friction switch and packed snap, airborne, input-gravity flags at entry | A different physics mode or an update skipped before this point |
| [`PD_SUPPORT`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L731) | Packed component/object low halves and inherited point velocity × 100 on the accepted support path | Static ground, localized motion, a fresh candidate or a veto |
| [`PD_CONTACT`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L1191) | Component low 16 bits and composite normal × 1000 on fallback success | Direct ground acceptance, a disabled search or skipped processing |

Truncation, filtering and recording limits apply in all cases. Never join solely by the low 16 bits across reloads. Record the tick, peer, map and live object-to-component relationship.

## Unresolved source evidence

[`character_physics_mode_ground_verify_contact_point`](../../tu/blamlibxbox/character_physics_mode_ground.cpp#L792) returns true unconditionally. This helper cannot reject a point here, although its callers still run their own tests. The implementation alone does not establish whether retail had additional filtering. The [downhill branch](biped-motion.md) is a separate source question. Compare independently before changing either behavior.
