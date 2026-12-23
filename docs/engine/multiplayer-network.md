# Multiplayer shots, ammo and scores

See [client and host timing](multiplayer-network-telemetry.md#client-and-host-timing) and [packet loss and client refusals](multiplayer-network-telemetry.md#packet-loss-and-client-refusals) for paired match evidence. The [retail investigation](br-retail.md) explains the inherited spread and death checks.

**A three-round burst can cost the right amount of ammo and still replay the wrong three reports.** When we supplied the first BR report twice, the host fixture accepted both, fired the middle round and refused the last one during recovery. The player and host both ended with 33 rounds. A final scoreboard can also have all the expected row bits set and still show a stale score.

These are offline observations of reconstructed code. **Pass** means the named comparison held. **Fail** means a specific expectation broke under the supplied conditions, even though the regression test passed by reproducing it. **Unknown** covers live reachability and retail behaviour. No change to game rules is implied.

| Check | Pass | Fail or limitation | Unknown |
| --- | --- | --- | --- |
| [Shooter, host and observer](#one-burst-across-three-roles) | Clean and fixed-delay counts agree | Injecting a duplicate displaced another round | End-to-end duplication, aim and live damage agreement |
| [Packet timing](#packet-timing) | Steady transit can still produce 0/2/5 | Sender pacing and host frame timing can look identical | Which boundary moved in recorded matches |
| [Sender pacing](#sender-pacing) | The packet writer reproduced the timer waits | A crowded packet can defer the same shot by another opportunity | Actual packet budgets and competing requests |
| [Rejected shots](#what-the-counter-misses) | Recovery refusal counted once | Early exits and accepted empty attempts are invisible to that counter | Frequency and cause in matches |
| [Magazine and reserve](#when-ammo-changes) | Fresh state converges | An older update applied last restored two extra rounds until refreshed | Real update order and time to refresh |
| [Moving targets](#moving-targets) | Both tested target types used the current node | A missing node removed the aim hint while the shot still fired | Which moving body or rider takes damage |
| [Weapon changes](#switches-and-respawn) | Wrong definition, empty slot and dead owner suppressed launch | A replacement of the same type in the same slot spent its own round | Real object lifetimes across swaps and respawns |
| [Score synchronisation](#live-scores-and-final-results) | Current rows recover and numbered results agree | Partial or stale live rows can coexist with finalisation | Reconnect timing, migration and saved results |

## Reproduce

From the repository root with Python and Clang++ run

```sh
python -B port/tools/tests/mp_network.py
```

Use `--only delivery`, `--only timing`, `--only sender`, `--only shots`, `--only scores` or `--only results` for a minimal rerun. The [driver](../../port/tools/tests/mp_network.py) compiles each small program separately and checks its exit status. All six passed. No map files are required.

The tests extract functions from the current checkout. They substitute object tables, clocks, input schedules, aiming, allocation, record layouts and field recorders. Report numbers below are **test labels**. There is no such sequence field in the [`event_payload_encode`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L584). They do not run sockets, full packets, actual bit packing, a physics world, the game executable or an Xbox comparison. These checks cover distributed simulation. See the [combat guide](combat-guide.md) for the local path and [position corrections](position-corrections.md) for separate motion updates.

## One burst across three roles

The BR replay in [`predict`](../../port/tools/tests/mp_network_shots.cpp#L153) uses selected values shared with the [battle rifle investigation](weapon-validation.md#battle-rifle) and [weapon replay](../../port/tools/tests/weapon_replay.cpp). Trigger behaviour 4, barrel prediction 2, reporting kind 11, 15 rounds/s, three-round burst and 0.28 s recovery. The synthetic reserve starts at 72. One arming step precedes a press and release. At 30 Hz the shooter fired at ticks 0, 2, 4. At 60 Hz it fired at 0, 4, 8. Let G be 2 or 4 respectively. Each role starts separately. The host and observer step idle controls between reports.

1. **Shooter** — [`weapon_barrel_fire`](../../tu/objectslibxbox/weapons.cpp#L4470) spends locally. [`prediction_type`](../../tu/objectslibxbox/weapons.cpp#L4944) 2 permits local projectiles and requests a report. The test passes the recorded fire mode and results to [`simulation_action_weapon_fire`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2105). [`simulation_query_predictive_event`](../../tu/networkinglibxbox/simulation_game_action.cpp#L595) requires local predictive control on a client.
2. **Host** — The test encodes and decodes each report with the network flag, supplies the incoming block, runs [`simulation_queue_event_insert`](../../tu/networkinglibxbox/simulation_queue_events.cpp#L26), then [`simulation_queue_event_apply`](../../tu/networkinglibxbox/simulation_world.cpp#L2342). The [receiver adapter](../../port/tools/tests/weapon_receiver.h) calls actual readiness, debit and launch code. This is where the host checks the current weapon and its readiness. The host's own live trigger follows a different route. It already spent a round before queueing locally and skips the second debit on [`generated_from_host_live_fire`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1505). See [weapon firing](weapon-firing.md#multiplayer-handoff).
3. **Observer** — A host launch requested a fresh report. [`simulation_event_generate`](../../tu/networkinglibxbox/simulation_game_events.cpp#L47) excluded the resolved shooter machine 3. We explicitly delivered that report to another mode-4 world with the same intervals. A missing machine lookup leaves the all-machines mask in the [routing controls](shot-registration.md#how-a-fire-report-reaches-the-weapon). Real view selection and the return journey were not simulated.

| [`schedules`](../../port/tools/tests/mp_network_shots.cpp#L177) | Expected comparison | Observed at both rates |
| --- | --- | --- |
| 0, 1, 2 at normal intervals or all delayed 100 ms | Three distinct shots | Host and observer each launched 3, 33/72 left |
| Arrivals G, 2G, 2G | Check if two adjacent reports in one tick survive | 3, 33/72 |
| 1, 0, 2 at G, G+1, 2G | Check for ordering by original shot | All 3 dispatched in supplied order, 33/72 |
| Omit 1 entirely | First missing host launch at G | 2, 34/72. No observer report for 1 |
| Only 0, twice at tick 0 | One logical shot | 2 launches, 34/72 |
| Only 0 after one second | Check receiver age limit | 1 launch, 35/72 |
| 0, 0, 1, 2 in [`stale_ammo`](../../port/tools/tests/mp_network_shots.cpp#L215) at 0, 0, G, 2G | Same three logical shots as baseline | Second 0 fired, 2 rejected. Host 33/72. Repeating 0 half a second later fired again, 32/72 |

The shooter always predicted three in this schedule. In the delay case its first local projectile preceded the first host dispatch. In the duplicate case the first extra dispatch happened before recovery. The 1/15 s interval is shorter than the configured 0.1 s [`minimum`](../../tu/objectslibxbox/weapons.cpp#L4384) for the firing-duration gate. Recovery has its own check. Identical counts do not establish identical trajectories. The separate [narrow target replay](../../port/tools/tests/weapon_contacts.cpp) found a spread difference on round two. Three remote rounds hit that synthetic target compared with two on the host's local trigger path. This comparison comes from the weapon replay with supplied aim and geometry. The networking test checks counts.

Motion and fire events travel separately. [`player_motion`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L253) starts with clear fire bits. The [`prediction_type`](../../tu/networkinglibxbox/simulation_game_interface.cpp#L302) decision there uses the **trigger**. The shared BR sample had trigger prediction 0, so neither branch sets a fire bit. [`process_incoming_request`](../../tu/networkinglibxbox/replication_control_view.cpp#L163) replaces pending motion per control, and [`generate_action`](../../tu/networkinglibxbox/simulation_players.cpp#L52) can retain a valid previous action until timeout. Idle steps are a controlled input, not a reconstruction of a particular remote player's controls.

## Packet timing

**The same late final round can come from either machine with constant transit time.** The [offline replay](../../port/tools/tests/mp_network_timing.cpp) runs the extracted packet rate, send decision and packet size routines. It models the frame schedule around them. It assumes every pending fire report fits on its first eligible packet, 20 ms one-way transit, no retries and immediate successful decode. This gives a way to isolate scheduling before adding packet contention or loss.

### Where to look

1. The [main loop](../../tu/blamlibxbox/main.cpp#L2988) polls before [running the frame's ticks](../../tu/blamlibxbox/game.cpp#L2110) and sends afterwards. A frame can poll without running a tick. Distributed peers [do not select the synchronous client clock](../../tu/networkinglibxbox/simulation_world.cpp#L2013). The replay uses exact tick deadlines and fixed frames, omitting clock drift, game work and stalls.
2. A [pending event](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L103) can make the [scheduler](../../tu/networkinglibxbox/replication_scheduler.cpp#L61) request a packet. The [send pass](../../tu/networkinglibxbox/network_globals.cpp#L275) samples the millisecond clock and [visits channels](../../tu/networkinglibxbox/network_link.cpp#L421). [Channel idle](../../tu/networkinglibxbox/network_channel.cpp#L612) asks the observer for permission before packet assembly. Eligibility does not guarantee that a specific report was packed.
3. On the host, [receive](../../tu/networkinglibxbox/network_globals.cpp#L251) drains [available packets](../../tu/networkinglibxbox/network_link.cpp#L454). After successful [scheduler decode](../../tu/networkinglibxbox/replication_scheduler.cpp#L219), the [event handler](../../include/simulation/simulation_event_handler_internals.h#L7) inserts into the simulation queue. In the ordinary frame loop the poll precedes the tick's queue snapshot. A packet becoming available after that poll can miss the tick even if it arrives before the snapshot. The earlier [queue experiment](br-trace.md#where-the-extra-tick-could-enter) varied insertion and snapshot independently.

### Which send decision applies?

The field `voice_active` also marks [stream initialization](../../tu/networkinglibxbox/network_observer.cpp#L3352). It can be true with no voice payload. [Session class](../../tu/networkinglibxbox/network_managed_session.cpp#L1266) selects the online environment. [Connection and owner priority](../../tu/networkinglibxbox/network_observer.cpp#L1485) also matter. The [registered channel owner](../../include/networking/session/network_session_parameter_observer.h#L87) exposes its second virtual method as the observer priority. The [watcher](../../tu/networkinglibxbox/simulation_watcher.cpp#L583) returns 1 for [distributed views 3 and 4](../../include/simulation/simulation_view.h#L88), so its priority alone does not trigger the priority-2 exception. Record the actual branch per channel.

- **Stream active.** At 65,536 bits/s with the built-in thresholds, [rate selection](../../tu/networkinglibxbox/network_observer.cpp#L2716) gives 30 packets/s. The [timer](../../tu/networkinglibxbox/network_observer.cpp#L2079) rounds to 33 ms and normally advances the previous deadline by 33 ms. A 30 Hz simulation tick takes 33⅓ ms. A send opportunity can gradually move to the frame just before a round is generated. At 120 FPS in the test an opportunity at 825 ms preceded the tick at 833⅓ ms. The next deadline was 858 ms and the first eligible frame was 858⅓ ms. That round waited 25 ms.
- **Stream inactive.** With [PC broadband settings](../../tu/networkinglibxbox/network_configuration.cpp#L1432), [pending game data](../../tu/networkinglibxbox/network_observer.cpp#L2027) selects 60 packets/s, rounded to 17 ms since the last permitted send. At 120 FPS with data only on ticks the three waits were zero. Keeping unrelated data pending every frame gave waits of 0, 8⅓ and 16⅔ ms. This is a separate traffic control.

### Fixed-delay results

The host polls at 120 FPS. The frame running each tick polls 25 ms after the corresponding shooter tick deadline. The tested burst starts at shooter tick 21. Times below are host simulation ticks relative to that start.

| Change | Sender waits in ms | Host ticks |
| --- | --- | --- |
| 120 FPS, stream inactive, tick data | 0 / 0 / 0 | 0/2/4 |
| Enable stream | 0 / 0 / 25 | 0/2/5 |
| Keep stream inactive, poll 6 ms earlier on last tick frame | 0 / 0 / 0 | 0/2/5 |
| Same earlier poll on middle tick frame only | 0 / 0 / 0 | 0/3/4 |
| Move all tick-frame polls to +12 ms, either mode | Same waits as respective first two rows | 1/3/5 |

The single early poll keeps the same tick due on that frame. It reads at +19 ms, just before arrival. The next poll can decode the report, but the next tick applies it. The [cover replay](br-trace.md#can-one-tick-change-a-hit) separately showed how these schedules can change damage.

At 60 FPS the stream burst at tick 21 had no wait. Starting at tick 46 delayed the last round by 16⅔ ms. To avoid selecting one favourable start, try every start in 495 ticks. This covers five alignments of the 33 ms schedule with 30 Hz and completes the 144 FPS frame cycle. The starts overlap and are **not independent matches**.

| Sender FPS | Longest stream wait after generation | Uneven bursts with stream | Uneven bursts without stream, tick data |
| ---: | ---: | ---: | ---: |
| 30 | 0 ms | 0 | 0 |
| 60 | 16.67 ms | 40 | 0 |
| 120 | 25 ms | 40 | 0 |
| 144 | 27.78 ms | 123 | 297 |

At 144 FPS without stream control the send gate added zero delay. The first frame running a due tick could itself be up to 5.56 ms after the deadline. Changing the host offset from +25 to +26 ms took the 297 uneven bursts to zero. These counts depend on the chosen phase. They cannot rank frame caps or explain the [paired match counts](multiplayer-network-telemetry.md#client-and-host-timing).

### Decisive live comparison

For a known burst, correlate by round, peer, direction, packet sequence and attempt. Record local monotonic times, frame and tick at generation, send decision (stream flag, rate, previous deadline, pending flags and budget), packet inclusion, actual send, earliest receive, decode, insertion, snapshot and application. Include first collision and damage. Compare intervals on each machine. A regular send with irregular first reads leaves transit and polling combined unless an earlier receive timestamp exists. Regular insertion with uneven application points to tick scheduling. Only investigate observer playback separately if host outcomes agree. No packet-rate, buffering or weapon change follows from this test alone.

## Sender pacing

**A shot can wait twice before it leaves the sender.** First the observer must allow a packet. Then the report must fit after higher-priority requests. The [sender test](../../port/tools/tests/mp_network_sender.cpp) follows each candidate round independently from the same initial clock through an actual event record committed by the writer. It stops before socket transmission.

Run `python -B port/tools/tests/mp_network.py --only sender`. The test uses the [observer decision](../../tu/networkinglibxbox/network_observer.cpp#L1991), [request ordering and budget](../../tu/networkinglibxbox/replication_scheduler.cpp#L88), [event writer](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L172) and [weapon encoder](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L584). The owner reference is active. Priorities, other traffic and channel overhead are controlled inputs. A counting bitstream tracks field widths and undoes rejected writes. No map, live peer or packet capture is involved.

### Time to the first packet

With room for a report containing both an impact hint and predicted aim target, the stream writer reproduced the earlier waits. For a burst starting on tick 46 at 60 FPS the third round waited 16.67 ms. Starting on tick 21 at 120 FPS it waited 25 ms. The first two rounds went straight in. The same bursts with stream control off and traffic only on ticks had zero wait. The prior host model with 20 ms transit and a +25 ms poll turned each delayed burst into 0/2/5.

In the 120 FPS example the first eligible packet for round three had 224 game bytes. Subtracting 96 assumed channel bits, five terminator bits and a 196-bit control request left 1,495 bits. The control size uses the [motion and prediction minima](../../tu/networkinglibxbox/replication_control_view.cpp#L31). That left ample room for the largest report below. The 25 ms delay had already happened before space became a question.

### When the first packet is crowded

The [fire size estimate](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L542) and [request builder](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L137) set an admission threshold. The eventual write can be larger. These counts include a 23-bit event header with one reference. The impact case uses one valid node and 12 bits per [position axis](../../include/memory/bitstream.h#L224). The [aim case](../../tu/networkinglibxbox/replication_encoding.cpp#L83) has a target without a model target or lead vector. No conical seed or tracked target was supplied.

| Report | Estimated bits | Written bits |
| --- | ---: | ---: |
| Plain | 68 | 70 |
| Aim target | 68 | 95 |
| Impact hint | 113 | 139 |
| Both | 113 | 164 |

One bit below the estimate the scheduler skipped the request. One bit below the written size the writer tried it, rolled back and left the event pending with no acknowledgement bit set. The scheduler's overflow return stayed false in that case. Exact fits committed. The test checks the packet sequence, pending count and event record on success.

Leaving 120 bits after higher-priority traffic let the plain report through. The impact report waited for the next packet. Giving the competitor lower priority let even the 164-bit report through. This deliberately tight boundary tests a mechanism. It gives no estimate of how often a match runs short of space.

| 120 FPS stream burst start | Final round wait with room | With 120 bits left | Modelled host ticks with pressure |
| --- | ---: | ---: | --- |
| Tick 19 | 0 ms | 33.33 ms | 0/2/5 |
| Tick 21 | 25 ms | 58.33 ms | 0/2/6 |

The latter four-tick gap exceeds the one-to-three-tick gaps in the [paired sample](multiplayer-network-telemetry.md#client-and-host-timing). Neither experiment used a lost packet or a retransmission.

### Would an exact 30 Hz timer solve it?

Only aligning the send opportunity with the frame that generated the shot gave zero wait in the clock comparison. Over 99 candidate tick starts the current stream gate averaged 8.25 ms at 60 FPS and 12.37 ms at 120 FPS. An ideal 30 Hz schedule with ample room kept even spacing at every tested frame offset. At 120 FPS its fixed wait could be 0, 8.33, 16.67 or 25 ms. With the same host poll, each nonzero offset yielded 1/3/5. Even spacing can conceal a late burst.

For a paired capture, record report generation, first eligible packet, actual inclusion and socket send separately. For the first opportunity, retain estimated bits, remaining bits after earlier requests, actual bits attempted and whether the event committed. An overflow counter alone misses the rollback above. Compare total delay alongside cadence before considering a timing change.

## Delivery and acknowledgement

The [delivery test](../../port/tools/tests/mp_network_delivery.cpp) is separate from the shot schedule. It uses one event, one view and a supplied packet budget and clock. The event recorder in the shot test uses a placeholder delay. This test uses the initial delay of [`1500`](../../tu/networkinglibxbox/network_configuration.cpp#L106) ms.

- A failed write rolled back. A committed write set [`m_pending_acknowledgement_mask`](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L229) and blocked another request. [`mark_packet_delivered`](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L340) retired the acknowledged event once. A later callback for the same packet did nothing.
- When the sender retired a packet as lost, its event became eligible again. Retry was eligible at 1499 ms. At 1500 ms the pending event expired. A retry already in flight at 1501 ms still accepted acknowledgement. The [`m_cancel_timer`](../../tu/networkinglibxbox/replication_event_manager_view.cpp#L129) check runs while requesting eligible work. One lost packet therefore does not establish a lost shot.
- Starting at trailing edge 100, feed 101, 108, 104, 104, 108, 101, 100 with range 8. [`handle_sequence_number`](../../tu/networkinglibxbox/network_connection.cpp#L95) admitted marked 104, 108 and 101 after [`notify_packet_received`](../../tu/networkinglibxbox/network_connection.cpp#L431) had set their received bits. It discarded 100. This tests one gate with a small substitute window. Acknowledgement validation, other channel clients and the full scheduler could affect acceptance. Duplicate, omitted and reordered handler inputs above are deliberate injections.
- [`notify_packet_acknowledged`](../../tu/networkinglibxbox/network_channel.cpp#L239) is packet feedback. Neither that signal nor the [`simulation_queue_event_apply`](../../tu/networkinglibxbox/simulation_world.cpp#L2342) tells the shooter that a projectile damaged anyone. The shot test supplies state updates independently.

## What the counter misses

Admission cases in [`transitions`](../../port/tools/tests/mp_network_shots.cpp#L240) reset the diagnostic per delivery. Assume a diagnostic should explain each predicted shot that did not launch on the host. [`PM_QUEUE_REJECTIONS`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1530) alone cannot do so.

| First divergence | Host outcome | Rejection increment |
| --- | --- | --- |
| Missing reference at send | No request | 0 |
| No queue allocation | Incoming payload relinquished, no apply | 0 |
| Stale owner, dead flag, wrong slot, drop, wrong definition, missing barrel | No interruption, no dispatch, no precision queue record | 0 |
| Recovery still active | Interrupt called, readiness refused, no launch | 1 |
| Reload interrupted too early, empty gun | Dispatch accepted, no launch | 0 |
| Repeated or old report while ready | Can debit and launch | 0 |

Before those checks, [`calculate_requirements`](../../tu/networkinglibxbox/simulation_event_handler.cpp#L106) can defer a report for an inactive reference. Fire [`reference_delays_entity_deletion`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1606) returns false. No eligible view, allocation failure at send, expiry, failed decode and queue encoding failure are additional source paths outside the metric. The precision record also depends on kind, mode and player eligibility. An accepted record reports the decision before [`weapon_fire_barrels`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1564). Count actual projectile creation separately.

## When ammo changes

Use [`reconcile`](../../port/tools/tests/mp_network_shots.cpp#L166) after a fresh predicted burst. While the prediction timer ran, applying the host counts through [`units_weapon_set_magazine_rounds`](../../tu/objectslibxbox/units.cpp#L2530) changed the saved counts. Active counts stayed at 33/72 through tick 29 or 59 after the last debit. At tick 30 or 60 [`prediction_ticks`](../../tu/objectslibxbox/weapons.cpp#L878) reached zero and copied both saved values. This measures idle ticks after the **last** shot with [`weapon_ticks_seconds`](../../tu/networkinglibxbox/network_configuration.cpp#L432) set to 1.

| Supplied state | Expected and observed change |
| --- | --- |
| Clean 33/72, missing middle 34/72, unchanged host 36/72 | No change, one round back or three back at expiry. No separate refund message |
| Accepted extra shot 32/72 | One further round removed at expiry |
| Clean update withheld past expiry | Old saved 36/72 returned first. Fresh 33/72 applied immediately with timer clear |
| 33/72 then stale 35/72 before expiry | Last supplied value won, 35/72. A fresh update restored 33/72 |

The reload comparison starts the host at **0/72**, reload amount 36. At 3 ticks remaining at 30 Hz or 6 at 60 Hz, interruption transferred 36. A ready barrel launched and left 35/36. A recovering barrel refused but still left 36/36. One tick earlier both left 0/72 and neither launched. Only the recovering case incremented the counter. The same saved-state test converged to each host pair. This pairs independently prepared states to exercise reconciliation, without simulating a full reload animation or proving how those states arose.

When reading a unit update, follow [`simulation_weapon_identifier`](../../tu/networkinglibxbox/simulation_game_units.cpp#L2124). Component 18 + slot carries identity. The field called `rounds_loaded` there is a 12-bit identifier. Component 22 + slot carries [`rounds_inventory`](../../tu/networkinglibxbox/simulation_game_units.cpp#L1710) and `rounds_total` as 8-bit loaded and 11-bit reserve. [`simulation_game_units_set_weapon_state`](../../tu/networkinglibxbox/simulation_game_units.cpp#L2612) passes them in that order. The test bridges those two counts directly into the setter. It does not test entity encoding or scheduling. A standalone weapon has a separate path for [`rounds_loaded`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L428).

## Moving targets

The [moving-patch replay](weapon-validation.md#battle-rifle) separates launch count from contact. Against a target moving laterally at 0.62 units/s, the remote host hit all three rounds without delay. Adding 100 ms left **two hits at 30 Hz and one at 60 Hz**, even though three rounds launched at both rates. The test samples the current target position with no rewind or aim correction. Its flat geometry and supplied motion limit that result to this example.

The [`moving`] case(../../port/tools/tests/mp_network_shots.cpp#L282) injects a local impact offset +2 and seed 125 into an otherwise generated first report. It repeats the case with object types 0 and 1 at send. [`simulation_game_action_fire_node_space`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2093) chooses the encoding. The scalar recorder preserves integers and does not model quantisation. [`prepare_event_data_for_gameworld`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L698) maps the target entity to a game-state handle. The receiver resolves the object and node at apply time.

- With node X=10, the shot pointed forward and a separately supplied object effect appeared at X=12. With 100 ms of idle time and the node moved to X=-6 before apply, the shot pointed backwards and the effect appeared at X=-4. The exaggerated crossing makes the sign unambiguous. [`impact_valid`](../../tu/objectslibxbox/weapons.cpp#L5301) can redirect the actual launch vector.
- With no target mapping or no node, the launch stayed forward, retained seed 125 and produced no attached effect. The [world effect control](shot-registration.md#what-an-impact-effect-proves) instead retained its original position.
- The sender normally needs a qualifying initial collision, a registered object and a valid node to set [`impact_valid`](../../tu/objectslibxbox/weapons.cpp#L5468). The fixture stops at projectile placement and the effect request. Collision, cover and damage remain separate. A vehicle reference and a rider reference can describe different nodes. In [`projectile_collision`](../../tu/objectslibxbox/projectiles.cpp#L2073), a registered collision object keeps its own node. An unregistered child can fall back to a registered **type-0** parent and [`parent_node_index`](../../tu/objectslibxbox/projectiles.cpp#L2136). A type-1 vehicle parent does not qualify for that fallback. The existing [flight cases](../../port/tools/tests/projectile_flight.cpp) include the type-0 fallback. The non-predicted [`object_cause_damage`](../../tu/objectslibxbox/projectiles.cpp#L2174) request uses the actual collision object. For a damage chain, [`object_determine_rider_damage_scale`](../../tu/objectslibxbox/damage.cpp#L3989) can scale body damage by seat transfer and [`rider_direct_damage_scale`](../../tu/objectslibxbox/damage.cpp#L761). These are source traces. Neither a type flag nor an effect identifies the damaged occupant. Seat transitions and actual rider damage remain open.

## Switches and respawn

Apply a first report at 0, 100 or 500 ms. Change state at 100 ms before applying any report at that time. Baseline dispatch spent one round. At and after the change, a swap to another selected slot, a drop, a changed definition or the death flag blocked dispatch. After simulated death the old reference resolved to no object at 500 ms and stayed silent. This is a stale-handle model of respawn. It does not allocate a new player.

Two edge cases distinguish the current occupant from the original shooter or weapon.

- A new weapon record in the same fixture slot, same definition, started at 17 and fell to 16. The [`weapon_definition_index`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1426) comparison has no instance token for this held-weapon route.
- Changing the owner fixture to a vehicle with gunner 4 at receipt directed [`unit_set_facing`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1502) to 4 and launched. This deliberately changes the receiver lookup. It does not prove that a live seat swap preserves that reference or transfers kill credit.

## Live scores and final results

[Score test](../../port/tools/tests/mp_network_scores.cpp) uses [Slayer awards](slayer-reviews.md), custom victim -2, helper +3, killer +1, then adds two points to the killer in round two. The round reset kept one overall point and cleared the killer's round score. At finish the host had killer 3, helper 3, blue 6, red -2. Complete delivery matched all five rows, positions, round values and tested kill, assist and death counters.

| Receiver experiment | Expected comparison | Actual |
| --- | --- | --- |
| Encode mask `0x1030007` with 210-bit recorder budget | Defer finalisation on overflow | Only victim bit 0 fit. Final stayed clear |
| Fresh receiver gets remaining mask first | Check whether final implies completeness | Final true, victim 0 instead of -2, no death. Supplying bit 0 twice restored -2 once |
| Apply old killer row after full final | Check if an older row can replace a locked row | Killer 1 instead of 3, team 6, final true and cumulative mask complete. Current row repaired it |
| Fresh receiver gets final bit alone, then rows with helper assigned red | Check late attachment and roster dependence | First zero scores, then correct numbers with wrong membership. Updating roster to blue restored the host board |

[`m_update_overflowed_mask`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L199) guards a single encode. [`apply_statborg_update`](../../tu/blamlibxbox/game_statborg.cpp#L356) copies selected rows, invalidates score caches and accumulates received bits. There is no per-row version check there. The GUI [`team_index`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1294) uses separate roster data.

On a new view, [`register_view`](../../tu/networkinglibxbox/simulation_view.cpp#L1319) requests creation and marks current differences from [`generate_current_entity_update_mask`](../../tu/networkinglibxbox/simulation_entity_database.cpp#L262). Statborg has [`initial_update_mask`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L314) zero and requires replication for activation. Creation alone does not supply the scores. Lost entity updates can requeue [`remaining_mask`](../../tu/networkinglibxbox/replication_entity_manager_view.cpp#L613) after excluding fields covered by later records. The tests manually supply the missing rows. They do not prove recovery timing or that an old row can reach a live client.

**Postgame results use a separate message.** [`handle_view_establishment`](../../tu/networkinglibxbox/simulation_view.cpp#L1041) resets incremental state and numbering. [`send_game_results_update`](../../tu/networkinglibxbox/simulation_view.cpp#L1232) calculates changes. The [results test](../../port/tools/tests/mp_network_results.cpp) feeds the extracted [`_network_message_type_distributed_game_results`](../../tu/networkinglibxbox/network_message_handler.cpp#L908) case real calculated deltas on reduced records. Messages 0, 1, 2 preserved a kill, assist, team change and final team score 6. A wrong establishment was ignored. Both 0, 2 and 0, 1, 1 set the fatal error flag. A fresh receiver given a complete update 0 reproduced the same result. A forced old zero after finalisation reset the incremental sequence, but [`game_results_set_incremental`](../../tu/blamlibxbox/game_results.cpp#L1257) preserved the final result. No persistence or real reconnect was tested.

## Priorities and live checks

1. **Separate network delay from simulation scheduling.** Compare report generation, packet write, retries, receipt, queue insertion and application for the same burst. Identify the role and match for every refusal. Log inactive references and expiry separately from readiness and projectile allocation. Keep the inherited weapon behaviour as the control.
2. **Correlate repeat deliveries before changing acceptance.** In an authorised three-machine session follow one burst through packet sequence, acknowledgement, event apply, host shot ID and observer launch. Check same-sequence repeats separately from a new packet after loss. Include a drop and same-type pickup, seat change and respawn. Avoid deduplicating by payload equality. Legitimate rounds may look identical.
3. **Verify score freshness independently of the final flag.** Compare sender row masks, packet retirement, receiver locks, roster identity, displayed rows and numbered results through a round switch, late join and rejoin. Check whether a current snapshot always follows a missing or stale row. Consider freshness checks only if stale delivery is confirmed.
4. **Check correction and moving contact in play.** Record ammo through sustained fire, both sides of the reload boundary and a full idle second. Compare a crossing biped, moving vehicle, seated rider and dismount with the same cover. Capture target generation, node transform, launch vector, authoritative collision, victim and vitality alongside effects.

The first priority addresses a confirmed diagnostic gap. The others need live evidence before proposing changes to timing, packet formats, damage, scoring or retail defaults.
