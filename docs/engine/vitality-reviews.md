# When a hit changes shields, health and the death record

The [projectile replay](projectile-flight.md) feeds selected direct and area requests into this fixture. It includes cover, falloff, zero scale, duplicate shot IDs and blocked friendly fire.

**A landed shot, health loss and a credited kill are different observations.** The PC hook can receive a shot ID before damage takes effect. The shield and body calculations can change a local object without asking the statistics system to record a kill. A kill request still has to go through attribution and game rules.

## Reproduce the checks

Run `python -B port/tools/tests/vitality.py` from the checkout root. The [driver](../../port/tools/tests/vitality.py) extracts C++ bodies from this checkout. The [cases](../../port/tools/tests/vitality.cpp) call the full damage dispatcher and advance the damage update with [synthetic players, tags, modes and clocks](../../port/tools/tests/vitality_world.h). The data, response, owner, section state and aftermath records reuse source declarations. Object storage, material lists and player lookups are small stand-ins.

The checks exercise reconstructed PC code. They use one damageable biped, a shooter, a spare role slot, equal lower and upper values for the random damage range and neutral difficulty. The default test target has a **40-point shield and 100-point body**. These are convenient test values. No claim about a shipped weapon's damage or shots to kill follows from them.

For the twelve comparison cases run `python -B port/tools/tests/vitality.py --tsv`. All checks run before any rows are emitted. Each row starts from a fresh player. Vitality fields are fractions of capacity. Response fields are the game's recorded values before the history cap. The last four columns distinguish the object's depleted bit, the outgoing aftermath bit, calls to the statistics spy and the requested player index (−1 for no call). A recorded request is not a scoreboard change.

### What runs in the fixture

| Step | What we exercise | What is supplied or intercepted |
| --- | --- | --- |
| Entry | [`damage_data_new`](../../tu/objectslibxbox/damage.cpp#L1778) and [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) | Target, owner, valid shot ID, material and effect. No projectile flight. |
| Scaling | [`damage_compute_amount`](../../tu/objectslibxbox/damage.cpp#L1720), team rules, player traits and armour search | Neutral AI adjustment, synthetic armour tables, no random draw. |
| State | [`object_damage_shield`](../../tu/objectslibxbox/damage.cpp#L3444), [`object_damage_body`](../../tu/objectslibxbox/damage.cpp#L2763), [`object_kill`](../../tu/objectslibxbox/damage.cpp#L1041) | One section with optional responses. Effects, section response handlers and network writes are intercepted. |
| Result | [`object_compute_damage_aftermath`](../../tu/objectslibxbox/damage.cpp#L3650) and [`object_apply_damage_aftermath`](../../tu/objectslibxbox/damage.cpp#L2238) | Unit-specific reaction, achievement, statistics and simulation consumers are stand-ins. The test observes calls to them. |
| Recovery | [`object_damage_update`](../../tu/objectslibxbox/damage.cpp#L4201) and [`object_damage_update_decay`](../../tu/objectslibxbox/damage.cpp#L1628) | The test advances one object update per tick. It bypasses the live scheduler. |

## Follow the shot

For an eligible object collision the projectile code [initializes the damage event](#projectile-entry), then calls [`object_cause_damage`](../../tu/objectslibxbox/projectiles.cpp#L2174). The fixture starts at the event, with the same mask 8 (bit 3). The projectile's collision gates and tracing are source observations here.

### Projectile entry

1. The projectile sets [`damage.flags`](../../tu/objectslibxbox/projectiles.cpp#L2154), fraction, reporting information, [`shot_id`](../../tu/objectslibxbox/projectiles.cpp#L2157), owner and direction. The predicted path has a separate [`projectile_supercombine_game_is_predicted`](../../tu/objectslibxbox/projectiles.cpp#L2149) gate.
2. The damage dispatcher tests for valid player and shot IDs, calls [`port_bot_shot_landed`](../../tu/objectslibxbox/damage.cpp#L3889) and clears [`shot_id`](../../tu/objectslibxbox/damage.cpp#L3891). Our spy saw the call even with an edited target, blocked friendly fire and maximum resistance. Reusing the same event produced no second call. This is a call count before the statistics consumer's own filters. In the [blocked teammate case](../../port/tools/tests/projectile_receipts.h), the shooter unit, player and damage owner share the target's team. The [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/damage.cpp#L2344) still occurred, with zero shield and body damage and no kill statistics request.
3. Use the projectile trace's [`shields`](../../tu/objectslibxbox/projectiles.cpp#L2170), [`health`](../../tu/objectslibxbox/projectiles.cpp#L2171) and revalidated [`after`](../../tu/objectslibxbox/projectiles.cpp#L2180) object to distinguish actual state changes. The evidence record's [`!after`](../../tu/objectslibxbox/projectiles.cpp#L2184) case signals removal. A missing object does not supply a numeric post-hit vitality.

## Team and mode decisions

### Selecting the engine and statistics recipient

**Verified** · [`game_engine_get_statborg`](../../tu/blamlibxbox/game_engine.cpp#L398)

The [`get_current_entry`](../../tu/blamlibxbox/game_engine.cpp#L245) and [`game_engine_statborg_in_range`](../../tu/blamlibxbox/game_engine.cpp#L253) checks require an engine index in 1–10 and a populated entry. The fixture supplied a default implementation at 2, Infection at 10 and Juggernaut at 7. Invalid indices and an intentionally empty slot returned no engine or statistics recipient. After a lethal hit, disabling the recipient's started flag suppressed the statistics call while unit aftermath still ran.

### Team mode and enemy dispatch

**Verified** · [`game_engine_team_is_enemy`](../../tu/blamlibxbox/game_engine_team.cpp#L62)

The enemy query dispatches to the selected implementation. Clearing engine flag mask 8 made [`game_engine_has_teams`](../../tu/blamlibxbox/game_engine_team.cpp#L40) false but still allowed the enemy query to use the engine. Invalid or empty engine slots returned false.

### Default team comparison

**Verified** · [`c_game_engine::team_is_enemy`](../../tu/blamlibxbox/game_engine_default.cpp#L427)

Equal assigned teams returned false and different teams returned true. Two unassigned team IDs also returned true. A self-hit has a separate player identity check before this comparison in the damage multiplier.

### Infection uses infected status

**Verified** · [`c_infection_engine::team_is_enemy`](../../tu/blamlibxbox/game_engine_infection.cpp#L160)

All 256 infected-team masks and all 64 ordered pairs of team slots behaved as two sides. Different infection status made the pair enemies. With friendly fire disabled, the same shot at team 0 from team 1 did no damage when both were infected and removed a quarter shield when only team 1 was infected. The mask is supplied. Infection progression is outside this check.

### Juggernaut uses a versioned role snapshot

**Verified** · [`c_juggernaut_engine::team_is_enemy`](../../tu/blamlibxbox/game_engine_juggernaut.cpp#L270)

With players allied against the Juggernaut, the test changed the role from team 2 to team 1. Version 1 saw the new player immediately. Version 2 kept teams 0 and 1 allied until [`juggernaut_update_active_player_index`](../../tu/blamlibxbox/game_engine_juggernaut.cpp#L123) refreshed the active slot. The damage test switched from protected to vulnerable across that call. With positive state status the refresh cleared the slot. A missing active player with status zero fell back to different-team comparison. We control update order here.

### Campaign relationships have direction

**Verified** · [`game_team_is_friendly`](../../tu/blamlibxbox/game_allegiance.cpp#L57)

Multiplayer delegates to the engine. In campaign the [`game_team_is_enemy`](../../tu/blamlibxbox/game_allegiance.cpp#L63) and [`game_team_is_ally`](../../tu/blamlibxbox/game_allegiance.cpp#L80) lookups read separate directed bits. A synthetic relationship from team 1 to 2 did not change the reverse lookup. Friendly is the union of non-enemy and ally. The test deliberately sets unusual bit combinations to distinguish the two predicates. It does not establish which combinations a mission sets.

### Attacker damage and friendly fire

**Verified** · [`game_engine_spawn_influencers_add_ally_bias`](../../tu/blamlibxbox/game_engine_spawn_influencer.cpp#L107)

Despite the name, [`damage_compute_amount`](../../tu/objectslibxbox/damage.cpp#L1720) uses the return as a damage multiplier. Distinct same-team players with social mask 1 clear yielded zero and cleared the event's [`in_range`](../../tu/objectslibxbox/damage.cpp#L1764) flag. Enabling the mask admitted the shooter's 200% modifier. The same player hitting themselves kept a factor of one. A request with bit 8 set skipped this adjustment, as seen in the [vehicle impact path](impact-reviews.md). Bit 8 is mask 256, distinct from the projectile's mask 8.

### Player resistance, attack strength and recharge

**Verified** · [`c_player_trait_shield_vitality::get_damage_resistance_percentage`](../../tu/blamlibxbox/game_engine_player_traits.cpp#L169)

The fixture varied [`get_damage_modifier_percentage`](../../tu/blamlibxbox/game_engine_player_traits.cpp#L264) across 0%, 50%, 100% and 200%, resistance across 50%, 100% and 200%, starting shield across four levels and base damage across twelve values. All 576 cases matched an independent calculation in absolute points with armour neutral. For an eligible normal hit, multiply by the attack factor, divide by resistance, consume shield and pass excess to body. With 200% attack and 200% resistance, 50 points removed the 40-point shield and 10 body points.

The maximum resistance setting suppressed both losses. Effect flag bit 20 bypassed that resistance. The [`get_shield_recharge_rate_percentage`](../../tu/blamlibxbox/game_engine_player_traits.cpp#L187) tests cover positive, zero and negative rates below.

### Armour modifiers compose

**Verified** · [`bsearch_elements`](../../tu/blamlibxbox/sort.cpp#L23)

The [`damage_armor_table_lookup`](../../tu/objectslibxbox/damage.cpp#L239) calls search the two damage keys and both armour keys and multiply the matched factors. The synthetic sorted tables gave 2 × 0.5 × 2 = 2. Missing keys left the factor at one. A second table selected by campaign skull bit 7 used neutral values. With separate shield and body materials each giving a factor of two, 30 input points exhausted 40 shield points and removed 20 body points. The shield calculation converts excess back through its factor before the body applies its own modifier.

## A hit on a seated rider

The [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) dispatcher can build a parent chain and walk it in reverse. The test supplies a rider and a vehicle, disconnects the incoming owner and uses a shared synthetic model. It follows a shot on the rider. The separate vehicle-to-passenger transfer on a hit to the hull is outside the test.

* With parent shield handling enabled, 60 input points depleted the vehicle's 40-point shield first. The seat scaled the remaining 20 by 0.125. The rider lost 2.5 shield points. Blocking parent shield handling sent all 60 to that scaling step, costing the rider 7.5.
* [`object_determine_rider_damage_scale`](../../tu/objectslibxbox/damage.cpp#L738) matches a seat label and multiplies the [`damage_seat_get_transfer_info`](../../tu/objectslibxbox/damage.cpp#L709) result by the effect's direct rider factor. For a 40-point hit, synthetic states 0 through 3 gave rider losses of 5, 10, 15 and 20. No matching seat label or effect bit 13 gave full damage. Event bit 8 selected only the hit object, bypassing parent processing and this scaling.
* On a separate direct vehicle test with event bit 8, [`damage_vehicles_indestructible_variant`](../../tu/objectslibxbox/damage.cpp#L964) blocked hull damage but the shield still depleted. Effect bit 20 bypassed the protection in that test. No occupants were simulated in this case.

## Health and headshots

These additional checks extend the existing [damage file review](gameplay-reviews.md#which-parent-supplies-the-acceleration-scale). They carry no extra file count.

| Controlled input | Observed outcome |
| --- | --- |
| 40 points on full shield, precision flags set | Shield empty, body full, no kill |
| Smallest float above 40, same flags | Positive overflow, headshot response and kill |
| 41 points with player immunity or either precision flag absent | Shield empty, 99 body points remain |
| 10 points with a shield-bypassing section | Shield full, 90 body points remain |
| 10 points with the event's `in_range` set | 30 shield and 90 body points remain |
| 150 points with the overcharging flag set | Both values unchanged |
| 50 points on full shield | 0 shield and 90 body points remain. Recorded shield response is 1.25 |

The headshot branch requires positive adjusted body damage, a [`damage_section`](../../tu/objectslibxbox/damage.cpp#L2778) with flag bit 7 and effect bit 1. [`damage_player_is_immune_to_headshot`](../../tu/objectslibxbox/damage.cpp#L2731) protects a campaign player in this branch. Removing the player index let the synthetic campaign biped take a headshot. This tests a damage event after material resolution. Precision, range and weapon tags determine whether a live shot supplies these inputs.

The [`shield_response`](../../tu/objectslibxbox/damage.cpp#L3517) records the request before the [`negative_shield`](../../tu/objectslibxbox/damage.cpp#L3591) calculation returns excess to body. [`object_apply_damage_aftermath`](../../tu/objectslibxbox/damage.cpp#L2238) caps the stored recent shield damage at one. Vampirism instead selects the [`post`](../../tu/objectslibxbox/damage.cpp#L3573) value on overflow. With a quarter shield left, a half-shield hit and 50% transfer, the attacker gained one eighth of a shield. The test also verified the attacker's cap and a same-team exclusion.

## Death and statistics

At 140 points the test saw [`object_kill`](../../tu/objectslibxbox/damage.cpp#L1041) clear body vitality, set the depleted bit and request update mask 1 once. Repeating the kill did not send another. The [`record_kill`](../../tu/objectslibxbox/damage.cpp#L2334) spy saw player 1 and a total of 4.5, the sum of 3.5 requested shield units and 1 body unit. That number cannot be read as actual lost health. Event flag bit 15 allowed zero body without the normal kill request. Pinned vitality stopped at 0.0001.

In a forced simulation-type-4 call, the local depleted bit changed but the dispatcher cleared the [`result.flags`](../../tu/objectslibxbox/damage.cpp#L4072) death bit before applying aftermath. No kill statistics call followed. A separate non-predicted test with damage event bit 7 set also suppressed the statistics request. The normal projectile gate can prevent this dispatch entirely on a predicted client. The [death replay](death-credit.md) passes the recorded arguments into the real attribution methods. The [Slayer checks](slayer-reviews.md) extend those cases through team points and scoreboard rows and separately exercise partial score updates.

### Killer selection, assists and death counter requests

**Verified** · [`c_game_statborg::record_kill`](../../tu/blamlibxbox/game_statborg.cpp#L420)

The [attribution cases](../../port/tools/tests/death_credit.cpp) check enemy priority, prior damage, unowned and self-inflicted deaths, team kills, driver credit and duplicate filtering. The [replay](../../port/tools/tests/death_replay.py) checks 14 sequences through the notification and counter calls. The game mode and counter storage are intercepted. See [which decisions are covered](death-credit.md#messages-penalties-and-the-scoring-boundary).

## Section damage and delayed responses

The fixture uses the [`s_damage_object_section_state`](../../include/models/model_damage_info.h#L95) declaration and runs [`damage_update_section_damage`](../../tu/objectslibxbox/damage.cpp#L3226). Handler calls are captured before effects, destruction or model changes.

* A section with bit 0 set absorbed damage without lowering body vitality. With a half-strength section, ten points against a 100-point body stored 50. The single-precision intermediate is 50.999996 before [`new_damage`](../../tu/objectslibxbox/damage.cpp#L3254) truncates to an integer. Rounding to nearest would yield 51. The section response can still appear in [`scaled_body_damage`](../../tu/objectslibxbox/damage.cpp#L3669) when shield and direct body responses are zero.
* Two responses sharing a threshold fired together. A third at a lower threshold waited for another hit. Section bit 2 plus a positive passenger query stopped the damage byte at 254.
* A half-second delay dispatched on update 15 at 30 Hz and 30 at 60 Hz. Changing the target region state before expiry prevented dispatch when the [`damage_section_response_is_valid`](../../tu/objectslibxbox/damage.cpp#L4230) check ran again. The test supplies the region and owner. A separate half-second section regeneration delay expired before the first recovery step.

## Scripted vitality

### Setting health and shield values from mission scripts

**Verified** · [`unit_scripting_set_current_vitality`](../../tu/objectslibxbox/unit_scripting.cpp#L560)

The [`unit_scripting_set_maximum_vitality_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L3578) and [`unit_scripting_set_current_vitality_evaluate`](../../tu/blamlibxbox/hs_function.cpp#L16506) functions pass a unit and two absolute values. With body and shield capacities of 100 and 40, current values of 25 and 20 wrote fractions 0.25 and 0.5. Setting [`unit_scripting_set_maximum_vitality`](../../tu/objectslibxbox/unit_scripting.cpp#L122) to those same numbers called [`object_initialize_vitality`](../../tu/objectslibxbox/damage.cpp#L326) and refilled both fractions to one. A 25-point hit then left 20 body points. Above-capacity requests saturated at one. A zero shield capacity stayed empty.

Taking a positive body to zero through the script called [`object_kill`](../../tu/objectslibxbox/unit_scripting.cpp#L593) directly. The test saw the depleted bit and no statistics request from that call. The list evaluators skipped the dead target and continued to the other player.

The [script adapter](../../port/tools/tests/vitality_script.h) supplies evaluated arguments and a two-unit iterator. It maps the nested unit fields onto the same object as the damage code. It forwards the script's three-argument [`object_set_shield_depleted`](../../tu/objectslibxbox/unit_scripting.cpp#L586) call to the two-argument [`object_set_shield_depleted`](../../tu/objectslibxbox/damage.cpp#L1111) body and uses the damage response record for the kill call. The check covers the decisions in these functions, leaving the script VM, cross-module calling convention and actual mission data untested.

## Recovery and damage history

The object loop calls [`object_damage_update`](../../tu/objectslibxbox/objects.cpp#L6626). In the fixture, at both 30 and 60 ticks per second, a 90-point hit left half body and no shield. A one-second body delay expired before regeneration, which reached the configured 75% cap. A two-second shield delay reached zero on the last countdown tick. The next update restored the first fraction of shield.

* A 200% recharge trait halved the [`shield_stun_time`](../../tu/objectslibxbox/damage.cpp#L3618) delay and doubled recovery speed. Zero recharge kept an empty shield empty. A negative 25% setting drained a full shield to 87.5% in one second with the test rate.
* A [`0x7fff`](../../tu/objectslibxbox/damage.cpp#L4382) shield timer stayed frozen. Simulated prediction also left nonzero body and shield timers unchanged during the test.
* After a 20-point hit, current shield damage decayed to zero in one second while half the shield was still missing. Recent damage started decaying at the two-second boundary. Damage history and shield vitality are separate fields.
