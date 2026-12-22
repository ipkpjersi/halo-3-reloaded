# From a vehicle contact to a damage request

**A collision record cannot tell you how much health a player lost.** It reports one decision for the first object in a list. A prediction check can suppress the damage call and a separate calculation can still request damage after the recorded decision.

Run `python -B port/tools/tests/impact_decisions.py`. The [driver](../../port/tools/tests/impact_decisions.py) compiles selected functions from six source files. The [test](../../port/tools/tests/impact_decisions.cpp) supplies synthetic bodies, tags, teams and mode flags. It intercepts the damage and stun calls, then runs the game's amount calculation on the captured request. It does not change health. Numeric examples here are test inputs and outputs, independent of the tuning of any particular vehicle or map.

## From the contact list to the damage calculation

1. The active object path calls [`havok_collision_damage_update_object`](../../tu/objectslibxbox/objects.cpp#L5456). The [`calculate_impulse`](../../tu/blamlibxbox/havok_component.cpp#L1340) helper averages positions and normalizes the summed normal for contacts with the same other object. The fixture supplies two matching contacts and an unrelated third. With balanced contacts, unit masses and relative speed 8 along the normal, the result was 4. Moving both contacts one unit off centre reduced it to 2 with identity inverse inertia. The fixed-body branch gave 8 for the same supplied velocities. These isolate the formula. [Scalar vector and contact substitutes](../../port/tools/tests/impact_contacts.h) stand in for the world and SIMD operations.
2. The outer update weights the [`relative_impulse`](../../tu/blamlibxbox/havok_collision_damage.cpp#L900) by the body's share of total mass. It tracks the strongest eligible non-fixed [`maximum_object_impulse`](../../tu/blamlibxbox/havok_collision_damage.cpp#L919) separately from the strongest eligible [`maximum_impulse`](../../tu/blamlibxbox/havok_collision_damage.cpp#L926), which can include a fixed surface. They can come from different contacts. The test passes the balanced result directly to the [hierarchy call](#what-the-collision-flag-measures) as a one-body case. Selection among contacts in this outer update is a source trace.
3. The [`havok_collision_damage_collect_objects`](../../tu/blamlibxbox/havok_collision_damage.cpp#L104) test included the root and a seated child. Flagging that seat for boarding left only the root. An event emitted at list position zero cannot summarize all children.

### Boost and the collision profile

**Verified** · [`unit_compute_boost_fraction`](../../tu/objectslibxbox/units.cpp#L1077)

With boost time 0.5 and peak time 2, the function returned 0.25. That was enough to select the entire alternate [`boost_collision_damage`](../../tu/blamlibxbox/havok_collision_damage.cpp#L225) profile. The test doubled the synthetic impact coefficient, turning a previously rejected impulse of 2 into a qualifying hit. At the decay boundary the same input failed again. A profile must be present. The [`havok_collision_damage_collision_damage_definition_get`](../../tu/blamlibxbox/havok_collision_damage.cpp#L215) test also checked fallback to global values for zero fields and a target scale of 40 moving the lower threshold from 2 to 4.

The [death tests](death-credit.md#the-fatal-hit-has-not-joined-the-history-yet) exercise another function in this file. [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L1891) updates the four entries used for attribution and can update a separate unit streak. The [two-shooter replay](trigger-to-score.md) exercises [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/units.cpp#L4713) through that write, the player damage notification and the call to [`unit_died`](../../tu/objectslibxbox/units.cpp#L4925).

### What the collision flag measures

**Verified** · [`havok_collision_damage_apply_impact_to_hierarchy`](../../tu/blamlibxbox/havok_collision_damage.cpp#L746)

The [`havok_collision_damage_apply_impact_damage`](../../tu/blamlibxbox/havok_collision_damage.cpp#L596) path rejects two speeds below 1.5. Otherwise it scales the relative impulse by the other body's share of the larger speed, then by the ally or ordinary coefficient. The result must strictly exceed the target threshold. In the test an ally coefficient of 0.5 raised the impulse needed to cross a threshold of 2. Exactly 4 failed, 8 passed. An immune biped and a biped in melee mode 6 both rejected the hit.

The first object's [`PD_COLLISION`](../../tu/blamlibxbox/havok_collision_damage.cpp#L763) records the impact result even on a predicted client where the [`game_is_predicted`](../../tu/blamlibxbox/havok_collision_damage.cpp#L697) guard suppresses local damage and stun. Then, when the maximum is valid, [`havok_collision_damage_apply_absolute_damage`](../../tu/blamlibxbox/havok_collision_damage.cpp#L767) gets a separate decision. The unparented multiplayer biped is excluded from that second path by [`absolute_damage`](../../tu/blamlibxbox/havok_collision_damage.cpp#L456).

| Synthetic unparented biped with a valid maximum | Recorded impact flag | Damage calls | Stun requests |
| --- | --- | ---: | ---: |
| Multiplayer, local application, speed 5 and relative impulse 4 | Yes | 1 | 1 |
| Same inputs on predicted client | Yes | 0 | 0 |
| Campaign, local application, speed 5 and relative impulse 4 | Yes | 2 | 1 |
| Campaign, speed 5 and relative impulse 2 | No | 1 | 0 |
| Campaign, speed 4 and relative impulse 2 | No | 0 | 0 |

All rows supply a maximum impulse of 8. Without a valid maximum, the two-call campaign case fell to one. The second path requires the speed argument to exceed 4 here. The first call's downstream effects are deliberately absent, so two observed calls do not establish two losses of health in play.

### Attribution of a vehicle impact

**Verified** · [`damage_compute_damage_owner_from_object_index`](../../tu/objectslibxbox/damage_owner.cpp#L43)

The [`damage_compute_damage_owner_from_object_index`](../../tu/blamlibxbox/havok_collision_damage.cpp#L679) call resolved to the player driving the test vehicle. The request also retained the vehicle as the source object in [`damage_owner_object_index`](../../tu/blamlibxbox/havok_collision_damage.cpp#L680). Active vehicle auto-control took priority over the driver. Without either, a vehicle with an actor supplied its own identity and a vehicle with neither actor nor player used its stored owner. Missing object index returned the unknown owner. Scoreboard credit remains downstream.

## What the damage request means

The test runs [`damage_compute_amount`](../../tu/objectslibxbox/damage.cpp#L1720) where [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) would use it. Remaining body and shield values totalled 60. With the upper damage range fixed at 100, lower bound zero and a partial impact fraction of 0.6, the [`havok_collision_damage_calculate_multiplier`](../../tu/blamlibxbox/havok_collision_damage.cpp#L573) result was 0.6001. The amount calculation yielded about 36.006. A full hit added the 0.2 bonus and yielded about 80.01. The separate absolute calculation uses [`havok_collision_damage_compute_multiplier`](../../tu/blamlibxbox/havok_collision_damage.cpp#L278), which also considers maximum vitality.

The impact sets [`FLAG(8)`](../../tu/blamlibxbox/havok_collision_damage.cpp#L681), bypassing the ordinary [`0x100`](../../tu/objectslibxbox/damage.cpp#L1736) adjustment block. Marking the target as [`game_engine_is_object_being_edited`](../../tu/objectslibxbox/damage.cpp#L1773) still reduced the computed amount to zero. The remaining work is to trace the later shield, body and death responses and compare those writes to the event stream.

## Melee movement

### Lunge time estimate and exit velocity

**Verified** · [`character_physics_mode_melee_clamp_velocity`](../../tu/blamlibxbox/character_physics_mode_melee.cpp#L60)

The [`character_physics_mode_melee_predict_impact`](../../tu/blamlibxbox/character_physics_mode_melee.cpp#L193) path calls [`character_physics_mode_melee_predict_ticks`](../../tu/blamlibxbox/character_physics_mode_melee.cpp#L147). A test distance of 2 with count 8 gave estimates of 6.5 ticks at 30 Hz and 11.5 at 60 Hz. Setting maximum distance to 2 gave the same 30 Hz estimate for distance 5. These are fractional estimates before the remaining movement logic.

On completion the update calls [`character_physics_mode_melee_clamp_velocity`](../../tu/blamlibxbox/character_physics_mode_melee.cpp#L518). From initial forward speed 2, requested speed 6 became 2.8 and a request of −2 became zero. With that initial forward velocity and no vertical speed, adding upward speed 1 left 0.3 while downward speed −1 survived. The vertical cap is one-sided. Target acquisition, actual lunge duration, animation and melee damage remain untested.
