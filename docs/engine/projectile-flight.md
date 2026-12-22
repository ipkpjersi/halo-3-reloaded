# From a fired round to shield and body damage

[Trigger and launch](weapon-firing.md) -> **flight, contact and blast** -> [shield, body and death requests](vitality-reviews.md).

**What did the target actually lose?** A projectile can hit a wall, notify the landed-shot hook without reducing health, or create several damage requests with one shot ID. A useful trace follows the chosen contact, damage requests and remaining vitality separately.

## Reproduce the checks

Run from the checkout root with Python and Clang. Each command runs independently.

```sh
python -B port/tools/tests/projectile_flight.py
python -B port/tools/tests/projectile_flight.py --coverage
python -B port/tools/tests/projectile_damage.py
```

The [flight driver](../../port/tools/tests/projectile_flight.py) compiles the selected function bodies unchanged. The [scene](../../port/tools/tests/projectile_world.h) provides small flat surfaces at chosen coordinates, synthetic objects and material definitions. The [blast services](../../port/tools/tests/projectile_blast.h) supply candidate objects and line tests against the same surfaces. The [checks](../../port/tools/tests/projectile_flight.cpp) run the real movement, ray selection, material response and damage dispatch decisions around those inputs.

The [replay](../../port/tools/tests/projectile_damage.py) runs two small executables in sequence. The first emits numeric records at the object damage call. The [receiver](../../port/tools/tests/projectile_receipts.h) validates the IDs and values, maps the shooter, target, effect and material into the [vitality fixture](../../port/tools/tests/vitality.cpp), and calls [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825). It carries the observed flags, shot ID, shooter team, scales, radial distance and reporting byte. The geometry fields cover only the X components of position, direction and normal. The receiver uses zero for the other components and assigns the same point to position and origin. Synthetic node and region indices have no counterpart on the single-section target. No extra model targets or attached children are configured. The replay uses a fresh target for each scenario and keeps both requests in the two-ray case. The `same_team` output compares the two player slots in this synthetic team game. The [shot counter replay](shot-registration.md) uses this value instead of the case name.

### Selected results from the 15 replay cases

The target begins with 40 shield and 100 body points. Ranges and damage values are synthetic. The results are absolute points remaining. A missing request is shown as -1 in the TSV's shot, position and scale columns.

| Case | Object damage calls | Landed hook calls | Shield left | Body left |
| --- | ---: | ---: | ---: | ---: |
| Wall before target, no blast | 0 | 0 | 40 | 100 |
| Direct hit at 6 units, scale 0.25 | 1 | 1 | 20 | 100 |
| Direct hit at 4 units, scale 0.50 | 1 | 1 | 0 | 100 |
| Direct hit at 2 units, scale 0.75 | 1 | 1 | 0 | 80 |
| Direct hit at 9 units, zero scale and zero minimum | 1 | 1 | 40 | 100 |
| Same hit, minimum damage 10 | 1 | 1 | 30 | 100 |
| Friendly fire blocked | 1 | 1 | 40 | 100 |
| Two rays sharing shot ID 101 | 2 | 2 | 0 | 80 |
| Open blast or narrow cover with an open offset path | 1 | 1 | 0 | 90 |
| Narrow cover with a single line or wide cover with offset paths | 0 | 0 | 40 | 100 |

For the first three direct hits, the effect ranges from 0 to 80 over eight distance units. [`damage_scale`](../../tu/objectslibxbox/projectiles.cpp#L2115) declines with accumulated travel when targeting bit 4 is set. [`damage_lower_bound`](../../tu/objectslibxbox/damage.cpp#L1733) is important even when scale reaches zero. The calculation interpolates between that minimum and a sampled upper value. In the two-ray test, each request uses a 40-point upper value and scale 0.75. The [`port_bot_shot_landed`](../../tu/objectslibxbox/damage.cpp#L3889) hook runs once per qualifying request. This fixture counts calls. The [local shot replay](shot-registration.md) checks the actual consumer separately. The two requests shared one ID and earned one enemy landing.

## Flight and first contact

1. The weapon calls [`projectile_initial_update`](../../tu/objectslibxbox/weapons.cpp#L5431) after creation. The flight fixture starts independently at [`projectile_new`](../../tu/objectslibxbox/projectiles.cpp#L1532) with matching example ID 101 assigned after construction. [`projectile_initial_update`](../../tu/objectslibxbox/projectiles.cpp#L3114) translates immediately with targeting bit 5. Without it, the tested projectile remained at age zero until [`projectile_update`](../../tu/objectslibxbox/projectiles.cpp#L1446). A 2 by 3 conical distribution performed six translations on one reused object and one final deletion. The test supplied identical directions to isolate the loop and seed handoff.
2. [`projectile_translate`](../../tu/objectslibxbox/projectiles.cpp#L2831) moves by average velocity over the tick. A 300-unit-per-second example travelled 300 units in one second at 30 and 60 Hz. Gravity 10 dropped it five units at both rates. Water and air scales, inherited velocity, acceleration, steering and rotation have separate cases. [`projectile->time`](../../tu/objectslibxbox/projectiles.cpp#L3016) accumulates distance here, while age increases per translation.
3. [`projectile_test_collision`](../../tu/objectslibxbox/projectiles.cpp#L1712) starts on the centre line. Targeting bit 11 adds four rays using [`projectile_collision_build_fat_test_points`](../../tu/objectslibxbox/projectiles.cpp#L680). Only a strictly smaller [`closest_fraction`](../../tu/objectslibxbox/projectiles.cpp#L1746) replaces the current result. A selected offset fraction is projected back onto the centre line. Across 324 combinations of player ownership, test mode, wall position and side target position, the wall won a tie.
4. Without bit 11 a centre miss can trigger two side checks for a player-owned projectile with radius at least 0.0001. The [`collision_test_vector_from_points`](../../tu/objectslibxbox/projectiles.cpp#L1782) calls short-circuit. With the first side hitting at seven units and the second at two, this path chose seven and retained the side position. The four-ray path chose two and restored the central position. These tests exercise the caller's selection rules. They do not compare actual map geometry.

## What a contact does

* **Direct request.** [`projectile_collision`](../../tu/objectslibxbox/projectiles.cpp#L2073) calls [`object_cause_damage`](../../tu/objectslibxbox/projectiles.cpp#L2174) for an eligible object before choosing its final surface response. Even a fizzle produced one direct request with collision damage configured. A breakable wall used a separate surface request. The [`g_projectile_last_damaged_parent`](../../tu/objectslibxbox/projectiles.cpp#L2195) check suppresses consecutive requests to the same root. A, A, B, A produced three requests. The guard [`g_projectile_last_damaged_parent`](../../tu/objectslibxbox/projectiles.cpp#L2833) resets at the next translation.
* **Penetration.** [`projectile_definition_find_material_response`](../../tu/objectslibxbox/projectiles.cpp#L296) climbs material parents and falls back to a default. The test sweeps 480 combinations of response flags, object types, difficulty, speed and random draw. Response 2 against an object applies [`initial_friction`](../../tu/objectslibxbox/projectiles.cpp#L2326) and places the struck index in [`projectile->team`](../../tu/objectslibxbox/projectiles.cpp#L2327) for the next ignore list. With a contact two units into a ten-unit step and 50% initial friction, the projectile reached six units. A target at five was hit that tick. A target at seven waited for the next update. [`response_type`](../../tu/objectslibxbox/projectiles.cpp#L2275) converts this response to impact for non-object contacts. After ten penetrations in one tick the [`collision_count`](../../tu/objectslibxbox/projectiles.cpp#L2999) guard terminated the example.
* **Bounce and attachment.** Response 4 reflected velocity with separate normal and tangential losses. Response 5 also zeroed [`damage_scale`](../../tu/objectslibxbox/projectiles.cpp#L2338) for subsequent contacts. Response 3 invoked [`projectile_attach`](../../tu/objectslibxbox/projectiles.cpp#L827), except that a predicted object contact selected a bounce at [`predicted`](../../tu/objectslibxbox/projectiles.cpp#L2277). The attachment routine sets [`_projectile_perception_attached_bit`](../../tu/objectslibxbox/projectiles.cpp#L857). The separately tested [`_projectile_attached_bit`](../../tu/objectslibxbox/projectiles.cpp#L1926) selects a different damage definition. The checks set the latter explicitly and leave its normal writer open.
* **Timing.** The fuse can start immediately, on ground, stop or collision. Tests cover a delayed action, a slow stopped projectile, attachment, parent destruction and a minimum-speed trigger. When both [`lifetime`](../../tu/objectslibxbox/projectiles.cpp#L2963) and [`maximum_travel_distance`](../../tu/objectslibxbox/projectiles.cpp#L2968) clipped a synthetic step, the second calculation replaced the first. Limits of three and seven ended at seven. Check whether shipped tags exercise both limits before classifying that as a defect.

## Detonation and cover

[`projectile_detonate`](../../tu/objectslibxbox/projectiles.cpp#L2523) guards against repeated detonation, can apply a separate [`object_cause_damage`](../../tu/objectslibxbox/projectiles.cpp#L2630) request to a parent, and calls [`projectile_cause_impact_damage`](../../tu/objectslibxbox/projectiles.cpp#L2715) for area damage. Targeting bit 17 can also call [`projectile_cause_impact_damage`](../../tu/objectslibxbox/projectiles.cpp#L2223) at contact. With both enabled in a synthetic example we observed one direct and two area requests. We did not establish that a named weapon uses this combination.

For grouped detonations the [`projectile_check_for_supercombine`](../../tu/objectslibxbox/projectiles.cpp#L574) decision requires a count strictly above [`supercombine_count`](../../tu/objectslibxbox/projectiles.cpp#L584) in the tested path. At a threshold of two, two qualifying attached objects did nothing and three allowed the authority to consume two. The test also distinguishes campaign players, a local predicted request, consumed children and recursive counting.

[`area_of_effect_cause_damage`](../../tu/objectslibxbox/damage.cpp#L2572) sorts candidates. [`damage_handle_area_effect`](../../tu/objectslibxbox/damage.cpp#L2649) runs [`area_effect_damage_consider_object`](../../tu/objectslibxbox/damage.cpp#L1689), computes distance from the bounding surface in the no-physics-component case, then checks [`area_effect_damage_test_obstruction`](../../tu/objectslibxbox/damage.cpp#L3701). A caller-supplied ultimate parent gets distance zero in the tested falloff branch. With inner and outer radii two and six, a point target four units away received half weight. An ordinary 100-point blast removed the shield and ten body points. A tested effect flag retained the incoming amount instead of replacing it with [`proximity_weight`](../../tu/objectslibxbox/damage.cpp#L2109).

The explosion was at X=2, cover at X=4 and the target at X=6. A single centre line failed against a patch extending 0.2 units either side. For a living unit with [`aoe_core_radius`](../../tu/objectslibxbox/damage.cpp#L3709) set to one, the first clear offset path let damage through. A patch reaching 0.5 units blocked all four paths. The scene uses idealised surfaces, a clear lateral probe and explicit sphere candidates. Real mesh queries, Havok shapes, attached equipment shields and live cover remain outside the test.

## Evidence limits

* In the distributed cases the first eligible collision records an object and node or a [`collision_object`](../../tu/objectslibxbox/projectiles.cpp#L2135) parent fallback. Predicted game mode suppressed direct and area requests. A predicted projectile with a gamestate index used [`object_set_hidden`](../../tu/objectslibxbox/projectiles.cpp#L3089) where the tested authority deleted its projectile. Network transport and reconciliation were absent.
* The two executables exchange selected fields. Damage effects on the target cannot feed back into material selection in the already completed flight run. The synthetic services replace object allocation, motion services, random draws, cone sampling, hit tracing, optional entry correction, audio, visuals and network delivery. See [measured coverage](fixture-coverage.md). No game or retail comparison ran.
