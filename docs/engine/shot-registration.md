# When does a shot count?

A spark, a fire report, a local accuracy entry and a change in health answer different questions. In the zero-scale test the offline counter running with authority enabled gave enemy credit while both shield and body stayed full. Two rays sharing a supplied shot ID removed 60 points between them and earned one landing. This replay starts at projectile creation. The [joined cases](combat-guide.md) separately generate IDs from weapon input.

Start with [firing](weapon-firing.md), [projectile contact](projectile-flight.md) and the [shield and body checks](vitality-reviews.md). The new checks join selected stages with synthetic data. Each stage has its own evidence.

## Evidence from the same damage cases

The target starts with 40 shield and 100 body points. The [damage receiver](../../port/tools/tests/projectile_receipts.h) checks every callback for shooter slot 1, victim slot 0 and ID 101. The [credit replay](../../port/tools/tests/shot_credit.py) recreates one firing notification for each case, relays the measured callback count and ID, and uses the receiver's `same_team` value to configure the counter's roster. It keeps the victim's unit present during notification. Hit counts refer to the port's diagnostic and enemy counters.

| Synthetic case | Calls to the shot counter | Player hits | Enemy landings | Shield left | Body left |
| --- | ---: | ---: | ---: | ---: | ---: |
| Predicted contact | 0 | 0 | 0 | 40 | 100 |
| Wall before target | 0 | 0 | 0 | 40 | 100 |
| Blocked friendly fire | 1 | 1 | 0 | 40 | 100 |
| Enemy, zero scale and zero minimum | 1 | 1 | 1 | 40 | 100 |
| Enemy, shield only | 1 | 1 | 1 | 20 | 100 |
| Two rays sharing one ID | 2 | 1 | 1 | 0 | 80 |

In [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) the [`shot_id`](../../tu/objectslibxbox/damage.cpp#L3884), player owner, unit type and victim player checks precede the PC [`port_bot_shot_landed`](../../tu/objectslibxbox/damage.cpp#L3889) call. The request then clears [`shot_id`](../../tu/objectslibxbox/damage.cpp#L3891). Separate requests can each carry the same ID. Read the later [`object_damage_shield`](../../tu/objectslibxbox/damage.cpp#L4006) and [`object_damage_body`](../../tu/objectslibxbox/damage.cpp#L4022) results to establish the actual loss. The direct collision [`projectile_supercombine_game_is_predicted`](../../tu/objectslibxbox/projectiles.cpp#L2149) and area [`projectile_supercombine_game_is_predicted`](../../tu/objectslibxbox/projectiles.cpp#L1922) gates explain why the predicted contact in the earlier fixture produced no such request.

## How a fire report reaches the weapon

The [BR replay](weapon-validation.md#battle-rifle) follows the calls below into the weapon. See the [network checks](multiplayer-network.md) for separate delivery, duplicate and score cases.

1. [`simulation_queue`](../../tu/objectslibxbox/weapons.cpp#L5512) distinguishes an ordinary host pass from prediction or forced playback in the reporting branch. [`simulation_action_weapon_fire`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2105) requires distributed simulation, non-cooperative play and a barrel other than prediction type 1. The [`simulation_query_predictive_event`](../../tu/networkinglibxbox/simulation_game_action.cpp#L595) check requires local predictive control on the client. The authority can proceed without a controlling player. We exercised both an owner and a gunner.
2. A normal [`simulation_event_generate`](../../tu/networkinglibxbox/simulation_game_events.cpp#L47) call passed the handler a mask excluding machine 3 when authority resolved that controller. An unresolved machine left all bits set. A missing first entity reference suppressed the request. The [`send_event`](../../tu/networkinglibxbox/simulation_event_handler.cpp#L172) view selection, transport and acknowledgement are outside the checks. The host's [`simulation_event_generate_for_simulation_queue`](../../tu/networkinglibxbox/simulation_game_events.cpp#L77) path requests local insertion directly.
3. For a simulated remote delivery we ran the fire [`event_payload_encode`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L584) and [`event_payload_decode`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L636) methods with the network flag set. We passed the resulting block directly to [`process_incoming_event`](../../include/simulation/simulation_event_handler_internals.h#L7). It relinquished the block and requested release even when queue allocation was refused. The real [`read_incoming_event`](../../tu/networkinglibxbox/simulation_event_handler.cpp#L66) and heap are outside the fixture.
4. Both routes reach [`simulation_queue_event_insert`](../../tu/networkinglibxbox/simulation_queue_events.cpp#L26). [`prepare_event_data_for_gameworld`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L698) maps tracked and impact entities to game-state handles before [`encode_event_to_buffer`](../../tu/networkinglibxbox/simulation_queue_events.cpp#L52) writes the local form. With allocation denied, neither route reached the weapon. With allocation granted, the test invoked [`simulation_queue_event_apply`](../../tu/networkinglibxbox/simulation_world.cpp#L2342) on the stored element. It runs [`decode_event_from_buffer`](../../tu/networkinglibxbox/simulation_queue_events.cpp#L80) and calls the event definition. The wrapper ignores the weapon handler's return value.

### What the receiver accepts

[`c_simulation_weapon_fire_event_definition::apply_game_event`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1382) rejected a missing object, a unit with damage flag bit 2, an unequipped or empty inventory slot, a changed weapon definition and an unavailable barrel. These early exits preceded reload interruption and the tested queue rejection metric. Later, a failed readiness check still had a facing call and a [`weapon_interrupt_reload_and_clear_timer`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1504) call. It incremented [`PM_QUEUE_REJECTIONS`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1530) once. That metric cannot count every discarded report.

| Case tested | Readiness checks | Barrel fire calls | Dispatch calls | Forced barrel |
| --- | ---: | ---: | ---: | --- |
| Ordinary, refused | 1 | 0 | 0 | None |
| Ordinary, ready | 1 | 1 | 1 | None |
| Host live fire, supplied readiness false | 0 | 0 | 1 | 0 |

An ordinary event passed the predicted flag on mode 4 and cleared it on mode 5. The host live-fire flag selects a call to [`weapon_fire_barrels`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1564) with an explicit barrel. In the normal host sequence the initial firing update has already occurred. The receiver branches on the event flag itself. In the tested multiplayer server cases [`barrel_already_updated`](../../include/items/hit_registration.h#L27) skipped the additional firing error for host live type 2 battle rifle and carbine reports. The sniper and beam rifle controls still requested an increment. This fixture observes weapon calls. The [separate firing test](weapon-firing.md) measures ammunition and projectile creation.

### Impact hints are optional

The earlier weapon path uses [`matrix4x3_inverse`](../../tu/objectslibxbox/weapons.cpp#L5464) to express a recorded hit relative to a node. The sender shared one entity entry across repeated impacts on that target. The field methods requested [`position_bits`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L604) of 12 for one reported projectile and 4 for two. The fixture stores scalar fields losslessly, so it cannot estimate spatial error.

The receiver retained at most four eligible entries, with [`projectile_id`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1463) from 0 through 3. A missing node or target eliminated an impact-only hint. A separate seed on the same entry still went through. When the target vanished, the test still observed dispatch with one seed and zero valid impact positions. An event can help reconstruct the shot without deciding how much damage it does.

## What an impact effect proves

The collision path checks [`effect_created`](../../tu/objectslibxbox/projectiles.cpp#L2456) and other conditions before calling [`simulation_action_projectile_impact`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2271). In the sender test, prediction, cooperative mode and an unregistered projectile each suppressed reporting. A registered target got an object-relative report. A target without a game-state handle fell back to a world-space report. If the attached route was chosen and the reference lookup subsequently failed, there was no world-space fallback.

We supplied X=12 at a node translated by 10, then moved the node to 15 before receipt. The [`c_simulation_projectile_object_impact_effect_event_definition::apply_game_event`](../../tu/networkinglibxbox/simulation_game_projectiles.cpp#L1061) reconstructed X=17. The [`c_simulation_projectile_impact_effect_event_definition::apply_game_event`](../../tu/networkinglibxbox/simulation_game_projectiles.cpp#L969) retained X=12. Each handler also returned true for a missing definition, invalid material or out-of-range scale or error while requesting no effects. A missing object or invalid node suppressed the object effect.

[`projectile_create_scaled_impact_effect`](../../tu/objectslibxbox/projectiles.cpp#L1297) requested the ordinary impact effect when the object-specific entry was absent. With neither entry nor material effects configured there was no request. Two synthetic material effects plus an object effect yielded three creation calls and one sound. A configured detonation-start effect took the early return, producing a single creation call. These observations end at effect and sound requests.

## Local shot accounting

* When [`create_projectiles`](../../tu/objectslibxbox/weapons.cpp#L4979) and owner conditions pass, the weapon calls [`game_engine_notify_shot_fired`](../../tu/objectslibxbox/weapons.cpp#L4987) once before assigning [`shot_id`](../../tu/objectslibxbox/weapons.cpp#L5408) to individual projectiles. [`notifications_next_shot_identifier`](../../tu/blamlibxbox/game_engine_notifications.cpp#L152) increments a 16-bit counter. [`game_engine_notify_shot_fired`](../../tu/blamlibxbox/game_engine_notifications.cpp#L159) writes one of eight player slots. Nine same-tick writes before observation yielded eight counted shots. At wrap the sequence 65534, 65535, 0 yielded two observations because 65535 is the empty sentinel.
* [`port_bot_record_tick`](../../tu/networkinglibxbox/simulation.cpp#L224) passes world authority to [`bot_shots_tick`](../../port/sdk/online/mp_bots.cpp#L8788). The [`bot_shots_tick`](../../port/sdk/online/mp_bots_shots.inl#L325) loop requires authority, active play, a round, no playback and available player data. It observes humans and bots. The tested non-authority and playback starts stayed inactive. Repeated scans in one tick did nothing. A later write stamped with the newest time already observed was skipped on the next scan.
* [`port_bot_shot_landed`](../../port/sdk/online/mp_bots.cpp#L8794) calls [`bot_shot_landed`](../../port/sdk/online/mp_bots_shots.inl#L283). The latter uses owner slot and unsigned ID, ignores self and missing players, and checks [`is_enemy_player`](../../port/sdk/online/mp_bots.cpp#L5243) at callback time. The tested team, free-for-all and missing-unit cases differed. A teammate first and an enemy second on the same early ID gave one teammate observation and zero enemy landings.
* A matching open shot resolves immediately. For an unseen fresh player record, a 16-entry early list keeps one pending victim per ID. [`bot_shot_fired`](../../port/sdk/online/mp_bots_shots.inl#L151) matched a two-tick gap and skipped a three-tick gap. [`bot_shot_mark_landed`](../../port/sdk/online/mp_bots_shots.inl#L133) adds [`PM_HITS`](../../port/sdk/online/mp_bots_shots.inl#L138) for either side. Only an enemy increments [`landed_all`](../../port/sdk/online/mp_bots_shots.inl#L142). The optional [`bot_shots_log`](../../port/sdk/online/mp_bots_shots.inl#L108) reads the latter.
* At age 60 ticks, a callback just before the scan still counted. The same callback after the scan came too late. [`bot_shot_close`](../../port/sdk/online/mp_bots_shots.inl#L83) marked premature eviction on the 65th open shot and early round closure with diagnostics enabled as incomplete (bit 128). The timeout is measured in ticks. The test does not establish how often any of these orderings occurs during play.

For lethal damage, continue to [killer selection and assist credit](death-credit.md).

## Reproduce and interpret

Run independently from the checkout root with Clang and Python. The last command runs the flight, vitality and credit programs in sequence.

```sh
python -B port/tools/tests/shot_events.py
python -B port/tools/tests/shot_credit.py
python -B port/tools/tests/shot_credit.py --contacts
```

The [event test](../../port/tools/tests/shot_events.py) uses [synthetic services](../../port/tools/tests/shot_event_world.h) and a [scalar field recorder](../../port/tools/tests/shot_queue.h). The [counter test](../../port/tools/tests/shot_credit.cpp) substitutes the clock, roster storage, aiming context, diagnostic writes and character tracking. The replay passes the team relation as a field and uses a synthetic reporting kind. Each row assumes one observed firing record, including the predicted and blocked cases. Those rows test the absence of landing credit. Whether a client shot enters the host's firing history depends on the earlier event and creation decisions. It does not carry packet or projectile memory across programs. See [measured scope](fixture-coverage.md).

Open questions include how often events arrive after a weapon change, how node motion and real quantisation affect aim, and how often an observation is overwritten before the scan. No live network, game, retail comparison, scoreboard accuracy, latency correction or host/client agreement was tested.
