# Why BR rounds diverge

[Xbox 360 comparison](br-retail.md) · [Weapon checks](weapon-validation.md#battle-rifle) · [Match observations](multiplayer-network-telemetry.md) · [Offline test](../../port/tools/tests/br_trace.py)

**Two different things can look like a lost BR round.** On a remote burst the host can launch all three rounds with a different spread and miss an edge the client would hit. On the host's own burst a lethal hit can stop a round after the magazine count falls before it launches. The first difference is visible in match records. The second is reproducible in code and consistent with the timing of missing records. The records cannot identify the exact exit for an individual attempt.

## Why remote spread stays flat

The installed BR has trigger prediction **0**, barrel prediction **2**, a three-round burst at 15 rounds/s and zero authored misfire chance. The two prediction fields control different stages.

1. The motion builder [simulation_game_build_predicted_weapon](../../tu/networkinglibxbox/simulation_game_interface.cpp#L249) clears the fire bits. Only [prediction_type](../../tu/networkinglibxbox/simulation_game_interface.cpp#L302) 1 or 2 can set them here. The extracted builder and action reconstruction left the primary [motion->fire](../../tu/networkinglibxbox/simulation_game_interface.cpp#L127) bit clear throughout the burst. A type 1 positive control set action bit 20. The BR still sends individual [simulation_action_weapon_fire](../../tu/objectslibxbox/weapons.cpp#L5518) events.
2. Locally, the barrel enters [state_1](../../tu/objectslibxbox/weapons.cpp#L1399) equal to 1. The [barrel_firing](../../tu/objectslibxbox/weapons.cpp#L1427) flag stays set between shots even after release. Each update adds [rate * game_tick_length()](../../tu/objectslibxbox/weapons.cpp#L2968) to its error fraction. Starting at zero this gives 1, 3 and 5 increments on ticks 0, 2 and 4 at 30 Hz.
3. A remote report calls [weapon_barrel_fire](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1518) directly. The shot count rises, but the first two reports leave the barrel in state 0. Each accepted report adds one increment. With the reconstructed trigger idle, the next update subtracts [decay_rate * game_tick_length()](../../tu/objectslibxbox/weapons.cpp#L1490). Growth is 5/s and decay is 10/s. One idle tick clears a single increment. The last report enters recovery.
4. With single-wield inputs the cone limit [error](../../tu/objectslibxbox/weapons.cpp#L5242) in degrees is `0.15 + 0.35 × fraction`. The limit sets the range of the draw, not the actual angle of a particular bullet.

| Simulation and intervening updates | Local prediction and own host launch | Host processing remote reports |
| --- | --- | --- |
| 30 Hz, two updates | 0.20833°, 0.32500°, 0.44167° | 0.20833° each |
| 60 Hz, four updates | 0.17917°, 0.29583°, 0.41250° | 0.17917° each |
| Either rate, one idle update between reports | Same local timing as above | Same flat values as above |
| 30 Hz, zero updates between reports | Same local timing as above | 0.20833°, 0.26667°, 0.32500° |

For both scheduling controls only the remote update count changes. They isolate the decay without modelling live latency. The PC multiplayer [barrel_already_updated](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1556) guard skips an extra increment on the host's **own** BR. Taking the non-MP branch on that receiver alone gave 0.26667°, 0.44167°, 0.50000° at 30 Hz. It also disables MP logging there. This checks the extra increment, not Xbox behaviour. Removing that guard would widen local spread and leave the cause of flat remote spread in place.

The [recording review](multiplayer-network-telemetry.md#spread-and-launches) found the first-round limit on **477 of 477** remote beta.14 launches in only three host recordings. All 104 regularly spaced remote triples stayed flat. 4,774 of 4,781 host-local triples followed the ramp. This agreement supports the mechanism on PC. It does not measure a win-rate advantage or pair a client's sight picture to a host launch.

## A different direction can look like a blank

The [replay](../../port/tools/tests/br_trace.cpp) uses the game's [_random_vector_in_cone3d](../../tu/blamlibxbox/random_math.cpp#L1113), direction table and seed advances. With an isolated starting seed of 2007, fixed forward aim and no impact hints, 30 Hz round two deviated 0.31191° on the client and 0.19994° on remote replay. Those paths took the same draw with different limits. The local host took two cone samples per round including the deferred pass. Its second launch deviated 0.11668° even though its limit matched the client. The test does not assume synchronized random streams in play.

A close predicted hit can override that sample. The first projectile sweep can set [_projectile_collision_recorded_bit](../../tu/objectslibxbox/projectiles.cpp#L2141). With the BR [targeting_flags](../../tu/objectslibxbox/weapons.cpp#L5449), a valid object and node can supply a local impact point. The receiver rebuilds a point on the current node and points the projectile at [impact_position](../../tu/objectslibxbox/weapons.cpp#L5303) after the draw. In beta.14, 69 of 121 remote launches with prediction and impact counts exceeded 0.20834°, compared with zero of the other 356. An angle above the limit alone does not show broken randomness.

The [flight test](../../port/tools/tests/br_trace_flight.cpp) fires all three rounds at 30 and 60 Hz. At speed 180 the first sweep covers 6 or 3 world units respectively. Planes at 2.5, 5 and 8.5 gave 9 recorded contacts in 18 predicted first sweeps. Each valid contact supplies a synthetic node centred on it with zero local offset. The event passes through scalar encoding, target resolution and forced dispatch. Each row below starts with the same predicted rays.

| Host scene | Redirected | Damage requests |
| --- | ---: | ---: |
| Stationary patch, half-width 0.1 | 9/18 | 18/18 |
| Patch and node move sideways 0.2 | 9/18 | 9/18 |
| Same move, target reference lost | 0/18 | 0/18 |
| Same move, wall at 1 | 9/18 | 0/18 |
| Stationary patch at 8.5, half-width 0.004 centred on predicted ray | 0/6 | 2/6 |
| Same narrow patch, substitute predicted ray at launch | 0/6 | 6/6 |

On the narrow patch all six remote projectiles launched. Only round one at each rate connected. Substituting just the direction restored all four missing contacts. This deliberately marginal geometry isolates spread sensitivity. It is not a player hitbox or an estimate of miss frequency. A damage request is still subject to [eligibility and vitality](weapon-validation.md#where-a-shot-disappears).

## Can one tick change a hit?

**Yes, in a controlled crossing.** All 180 remote rounds passed readiness and launched. The cone stayed at 0.20833 degrees with identical random draws per round. On a stationary target every shot did damage. With a moving target, shifting one application by a tick could put cover in the way. Even delaying the whole burst with its spacing intact could do this.

Run the [timing replay](../../port/tools/tests/br_timing.py) on Windows with Python and clang++. Omit `--verbose` for the summary.

```powershell
python -B port/tools/tests/br_timing.py "$env:LOCALAPPDATA/halo3/disc/maps" --verbose
```

The client fires at 0/2/4 at 30 Hz. Add two ticks to every schedule below for the host world ticks. Even the early cases follow transmission. The target patch at x=5 stays centred at y=0 through world tick 4, then moves 0.08 units sideways per tick in the moving cases. Its half-width is 0.20. Cover starts at the listed y coordinate at x=4. Each column holds that scene fixed. Counts are rounds that reduced the synthetic target's shield **with valid first-sweep hints**.

| Relative host ticks | Stationary, 0.16 | Moving, 0.16 | Moving, 0.096 | Moving, 0.032 | Moving, open |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0/2/4 | 3 | 3 | 2 | 2 | 3 |
| 0/2/5 | 3 | 2 | 2 | 2 | 3 |
| 0/2/3 | 3 | 3 | 3 | 2 | 3 |
| 0/1/4 | 3 | 3 | 2 | 2 | 3 |
| 0/3/4 | 3 | 3 | 2 | 1 | 3 |
| 1/3/5 | 3 | 2 | 2 | 1 | 3 |

At edge 0.16, round three had two idle updates on the baseline and three when late. Both cleared the previous spread increment. The client recorded the same contact. On world tick 6 the host aimed at the moved node and crossed the wall plane at y=0.135945, hitting the target. On tick 7 the same hint put the ray at y=0.199945, hitting cover first. Removing cover restored the hit. At edge 0.096, moving round three one tick earlier reversed a block. At edge 0.032, delaying just round two changed its first contact.

With hints withheld, round three crossed the wall plane at y=0.003748 in both schedules. On tick 7 the patch had moved clear of the ray, even in the open. This distinction matters when interpreting an apparent miss. The [fixture](../../port/tools/tests/br_timing.cpp) passes direct hits into extracted damage code with a fixed synthetic amount of 10 and checks for shield loss. It uses flat patches, contact-centred nodes, one seed and a single weapon update per tick. It does not measure retail damage values, live hit frequency or observer playback.

### Where the extra tick could enter

A separate control uses [the queue transfer loop](../../tu/networkinglibxbox/simulation_world.cpp#L854) and [update snapshot helper](../../tu/networkinglibxbox/simulation_world.cpp#L1932) with three event markers. Inserting at 1.75/3.75/5.75 before integer snapshots produced 0/2/4 relative spacing. Moving the last insertion to 5.25 made no difference. Moving it to 6.25 produced 0/2/5. Keeping all insertions regular and moving only snapshot 6 to 5.5 **also** produced 0/2/5. These are imposed phase changes. Neither the socket nor a live scheduler ran.

The [paired recordings](multiplayer-network-telemetry.md#client-and-host-timing) cannot distinguish these causes. For a known burst, match each round to send attempt, earliest receive, decode, insertion, queue snapshot, application, first collision and damage. Compare intervals locally on each machine and trace observer display separately. Without those boundaries, the replay supports no change to transport, buffering or weapon rules.

## When ammo leaves and no projectile launches

On the host's own burst, the weapon decrements [rounds_loaded](../../tu/objectslibxbox/weapons.cpp#L4515) before the normal distributed pass sets [create_projectiles = false](../../tu/objectslibxbox/weapons.cpp#L4958). The current update already took its queue in [simulation_world_build_move_queue](../../tu/networkinglibxbox/simulation_world.cpp#L1983) before [objects_move](../../tu/blamlibxbox/game.cpp#L2311) and [objects_post_update](../../tu/blamlibxbox/game.cpp#L2312) call [weapons_fire_barrels](../../tu/objectslibxbox/objects.cpp#L6433). The next update can process the event in [apply_simulation_queue](../../tu/networkinglibxbox/simulation.cpp#L1429). That window matters.

Lethal damage sets bit 2 via [damage_flags](../../tu/objectslibxbox/damage.cpp#L1060). The receiver checks [damage_flags](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1403) **before** looking up the equipped weapon and before [PM_QUEUE_REJECTIONS](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1530) or queue evidence. A depleted shooter never reaches forced fire here. The wrapper calls [apply_game_event](../../tu/networkinglibxbox/simulation_world.cpp#L2350) without acting on its return value. This path does not refund the round.

For both rates, fire once from 36 as host, then apply the event one tick later. The extracted damage routine supplies the actual flags from a synthetic damage target used as the shooter with 40 shield and 100 body. The test transfers those flags at the selected boundary. It does not simulate a whole death animation or respawn.

| Test case in loss output | Inserted | Queue record | Allocation attempts | Launches | Loaded |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 healthy, 1 damage 139 before, 9 damage 140 after application | 1 | 1 | 1 | 1 | 35 |
| 2 damage 140 before application | 1 | 0 | 0 | 0 | 35 |
| 3 unequipped, 4 definition changed, 8 weapon gone | 1 | 0 | 0 | 0 | 35 |
| 5 force projectile allocation failure | 1 | 1 | 1 | 0 | 35 |
| 6 deny queue allocation, 7 missing reference | 0 | 0 | 0 | 0 | 35 |

All cases left the rejection counter at zero. Only case 5 consumed a [shot_id](../../tu/objectslibxbox/weapons.cpp#L4987) without a launch. Case 6 uses [simulation_queue_allocate](../../tu/networkinglibxbox/simulation_world.cpp#L795) with synthetic counters and passes the denial to the sender. With 100 entries and a 64-byte control payload, 62,346 allocated bytes passed and 62,347 failed on Win64. This is a boundary test with no queue pressure or measured BR payload size.

Of [14,506 beta.14 host attempts](multiplayer-network-telemetry.md#missing-shots-and-deaths), 14,483 matched the next queue and all those launched. One unmatched attempt had dropped evidence. Eleven had a death marker at +1 tick, seven at +2, and four reached the recording boundary. All seven comparable next samples showed the debit. The recorder samples before queue application in [port_bot_record_tick](../../tu/networkinglibxbox/simulation.cpp#L224) and records the first absent unit via [!my_unit](../../port/sdk/online/mp_bots.cpp#L8571) after previously seeing it alive. [player_handle_death](../../tu/objectslibxbox/units.cpp#L6707) clears the player's unit index via [player_set_unit_index](../../tu/blamlibxbox/players.cpp#L3088). A marker is not a timestamp for lethal damage. In particular, +2 does not establish the shooter was already depleted at +1. Equipment and reference loss also fit a missing queue record. No ordinary unexplained gap survived these filters, and no accepted beta.14 BR queue demonstrated projectile allocation loss.

## Reproduce and decide

From the repository root on Windows with Python, clang++ and local maps, run

```powershell
python -B port/tools/tests/br_trace.py "$env:LOCALAPPDATA/halo3/disc/maps"
```

The driver requires a single unique configuration across the selected BR fields. Each `spread` row gives Hz, intervening updates, round, before and after remote fraction, client and remote limits, then client, local-host and remote angles in degrees. Each `loss` row gives Hz, case and the five result columns above. The assertions also check ammo, shot IDs, event order within each replay and first contact.

The fixtures use synthetic aim, transforms, scalar transport, simple collision planes, host math helpers and an isolated random stream. They connect extracted source decisions with explicit transfers. They do not run packet packing, the full object scheduler, Havok, the PC precision entry query, live peers or the 2007 executable. The 60 Hz comparison changes simulation ticks only. The [retail comparison](br-retail.md) now checks the original instructions separately. Design intent for the asymmetry remains open.

1. **Trace the missing interval first.** Give each pre-debit attempt a diagnostic identity that survives deferral. Record insertion, application order, body depletion, equipment and reference failures, forced shot ID and allocation result. Keep it outside gameplay state. This distinguishes a lost final round from a recording boundary.
2. **Compare burst history against a running Xbox before changing spread.** Measure the same remote and host rounds with and without a valid impact point. If matching local growth is required, target how the receiver reconstructs the burst between events. Changing the shared cone or random seed would leave the idle decay in place.
3. **Check trade rules before changing death handling.** Establish whether a committed last shot should survive lethal damage in that interval. Bypassing the gate globally could also let stale events fire after a weapon or life change. No gameplay change is justified by the present evidence alone.
