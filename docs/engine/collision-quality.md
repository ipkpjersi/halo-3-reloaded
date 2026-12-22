# Havok body classes and pair quality

A biped does not have one contact threshold for everything it touches. Follow the body class on **each side**, look up their pair quality, then check the shape-specific [agent](collision-dispatch.md). A collision being eligible still leaves the [contact and support tests](havok-contacts.md) to pass.

## From game object to collider

[`havok_component_create_rigid_body`](../../tu/blamlibxbox/havok_component.cpp#L4016) computes the largest shape dimension and can change the requested motion type before calling [`havok_component_compute_deactivation_params`](../../tu/blamlibxbox/havok_component.cpp#L3936). The helper returns a quality and a threshold.

| Branch in order | Initial classification and threshold |
| --- | --- |
| Motion 6 or 7 | Unspecified quality (0), `0.4 × size`. This branch skips the campaign minimum. |
| Other motion | Critical with `0.4 × size`, raised to at least 0.1 in campaign mode 1 before the following overrides |
| Object type 0 with damage bit 2 clear | Character with `0.2 × size`, replacing the campaign minimum. With the bit set the previous critical result remains. |
| Types 2 or 3 | Critical |
| Type 1 | Critical. Vehicle definition flag 11 sets the threshold to 0.025. |
| Remaining types in Havok groups 17 or 18 | Debris |

These are ordered branches. Group 17 does not force a living biped through the final debris branch. After the helper, body flag 23 can still override the quality to debris outside motions 6 and 7. This caller multiplies the threshold by the deactivation scale and applies a floor when setting [`m_allowed_penetration_depth`](../../tu/blamlibxbox/havok_component.cpp#L4068). Keep this separate from world contact tolerance and the pair's contact-creation settings.

At [`m_collider_quality`](../../tu/hkdynamics/hkRigidBody.cpp#L429), a nonzero quality is copied to the broadphase handle. Otherwise fixed bodies resolve to 1, keyframed to 2 and the remainder to 3. These are [phys_collider_quality](../../include/phys/phys_collide.h#L532). The [collision_quality](../../include/phys/phys_dispatcher.h#L86) is a different set of numbers.

## The eight-by-eight lookup

[`init_collision_quality`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L321) builds a table for ordered pairs. The entity broadphase listener in [add_collision_pair](../../tu/hkdynamics/hkEntityEntityBroadPhaseListener.cpp#L27) looks it up, returns on zero and otherwise uses `m_use_ccd` to request predictive agents. Here CCD means continuous collision detection. TOI means time of impact.

| First / second | Fixed | Keyframed | Reporting | Debris | Moving | Critical | Bullet | Character |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Fixed | Skip | Skip | TOI | Discrete | High | Forced | High | Char forced |
| Keyframed | Skip | Skip | TOI | Discrete | TOI | TOI | TOI | Char |
| Reporting | TOI | TOI | TOI | Discrete | TOI | TOI | TOI | Char |
| Debris | Discrete | Discrete | Discrete | Discrete | Discrete | Discrete | TOI | Discrete |
| Moving | High | TOI | TOI | Discrete | Discrete | TOI | TOI | TOI |
| Critical | Forced | TOI | TOI | Discrete | TOI | TOI | TOI | Char |
| Bullet | High | TOI | TOI | TOI | TOI | TOI | TOI | TOI |
| Character | Char forced | Char | Char | Discrete | TOI | Char | TOI | TOI |

Reporting means keyframed reporting. High and Forced are the two higher TOI classes. Char copies High and Char forced copies Forced, then both restore positive tolerance for sweeps and contact creation. See [`COLLIDE_QUALITY_CHARACTER`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L448) and [`COLLIDE_QUALITY_CHARACTER_FORCED`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L455). With CCD disabled, TOI entries keep discrete defaults. The table names alone do not imply a continuous step.

For a living character, fixed level geometry selects Char forced, debris selects Discrete and another character selects ordinary TOI. The fixed pair and the character pair can therefore have different creation thresholds even though both include the same biped.

## Why zero world gravity still affects contact settings

[`havok_initialize_havok_world`](../../tu/blamlibxbox/havok.cpp#L2165) requests continuous simulation, zero gravity, a tolerance from the minimum radius, `CONTACT_POINT_REJECT_MANY` and [`game_tick_length`](../../tu/blamlibxbox/havok.cpp#L2184) for the expected step. The latter overrides the [m_expected_min_psi_dt](../../tu/hkdynamics/hkWorldCinfo.cpp#L127). The world stores [`m_gravity`](../../tu/hkdynamics/hkWorld.cpp#L1974). When its length is zero, the local [`gravity_len`](../../tu/hkdynamics/hkWorld.cpp#L2186) becomes 9.81 **for quality setup**. This leaves world acceleration unchanged.

Both negative-threshold options are enabled by the requested contact mode at [`m_neg_manifold_sweeps`](../../tu/hkdynamics/hkWorld.cpp#L2195) and [`m_neg_tol_non4d_contacts`](../../tu/hkdynamics/hkWorld.cpp#L2196). With step `dt` the dispatcher uses [`dist_per_step`](../../tu/hkcollide/hkCollisionDispatcher.cpp#L326) equal to `0.5 × 9.81 × dt²`. The discrete non-4D creation threshold is its negative and the manifold sweep threshold is twice that negative value.

| Input at initialization | Non-4D creation | Manifold sweep |
| --- | ---: | ---: |
| 1/30 second | −0.0054500 | −0.0109000 |
| 1/60 second | −0.0013625 | −0.0027250 |

These are calculated inputs, not observations of a running game. The 4D threshold and keep-contact tolerance stay positive in this setup. [`create_range_max`](../../tu/hkinternal/hkGskAgentUtil.cpp#L91) chooses by the sum of simplex dimensions and uses a strict less-than test for a new point. An existing closest point takes a different path. [`m_manifold_sweep_dist`](../../tu/hkinternal/hkPredGskAgent3.cpp#L197) participates in a separate end-distance test, with contact sweeps also gated by the agent.

## World recreation can reuse the first thresholds

[`havok_initialize_for_new_structure_bsp`](../../tu/blamlibxbox/havok.cpp#L2011) calls [`havok_initialize_havok_world`](../../tu/blamlibxbox/havok.cpp#L2043). The latter constructs a world first, so [`init_collision_quality`](../../tu/hkdynamics/hkWorld.cpp#L2203) runs before [`havok_initialize_collision_dispatcher`](../../tu/blamlibxbox/havok.cpp#L2212). On the first call the game caches the whole dispatcher. With `dispatcher_initialized` already set, [`memcpy`](../../tu/blamlibxbox/havok.cpp#L516) copies the cache back over the newly initialized dispatcher. The [m_quality_info](../../include/phys/phys_dispatcher.h#L118) and [m_expected_min_psi_dt](../../include/phys/phys_dispatcher.h#L129) are part of that object. On 64-bit builds [cached_dispatcher](../../include/physics/havok_monitor_storage.h#L33) uses its full size.

The [CPU fixture](../../port/tools/tests/collision_quality.cpp) ran the extracted classification, quality initialization and cache functions against small stand-ins. It checked all 64 ordered pairs at both input rates with CCD on and off. With a retained cache, a synthetic 30 Hz initialization followed by 60 Hz restored the 30 Hz expected step and creation threshold. Clearing only the fixture cache before a fresh 60 Hz initialization retained the 60 Hz values.

## Which clock can change?

[`game_time_initialize_for_new_map`](../../tu/blamlibxbox/game_time.cpp#L231) takes the options rate. HS slot 772, [`game_time_set_rate_scale_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L11558), passes three real arguments to [`game_time_set_rate_scale`](../../tu/blamlibxbox/hs_function.cpp#L11540). Both scales are clamped to 0.2–5.0. A positive duration starts at the initial scale. Otherwise the final scale takes effect immediately.

[`game_time_set_rate_scale_direct`](../../tu/blamlibxbox/game_time.cpp#L250) divides the options rate by the scale, rounds to the nearest whole tick rate and takes its reciprocal for the step. With a synthetic 30 Hz options rate, the fixture confirmed that scale 0.5 gives 60 ticks per second and 0.7 gives 43. It also found that an immediate request leaves an earlier ramp's duration and target intact. [`game_time_update`](../../tu/blamlibxbox/game_time.cpp#L471) checks that duration on subsequent in-progress updates. This last part is a source trace. The fixture runs the two setters and map-time initialization, without the full clock update.

[`havok_update`](../../tu/blamlibxbox/havok.cpp#L2103) reads the current [`game_tick_length`](../../include/game/game_time_inline.h#L18) each step. The quality records above are built during world creation. These are distinct reads. An ordinary rate change does not require recreating the world.

**Live question.** Does a supported path actually rebuild the world at a different step with that cache still populated? No specific map or script was shown to do so here. Compare the requested step, cache flag, stored step and pair quality before and after the copy in one process. Hold shape, body class, tolerance and contact mode constant. A rendering frame-rate change alone does not demonstrate a simulation-rate change.

Run `python -B port/tools/tests/collision_quality.py`. The [driver](../../port/tools/tests/collision_quality.py) reads the actual enums and quality record fields. The fixture substitutes object and tag storage, registration, debug cleanup and a reduced dispatcher. It does not step a physical world or reproduce a player symptom.
