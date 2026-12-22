# What happens to each round?

[Weapon and mode matrix](weapon-matrix.md) · [Delivery, ammo and score checks](multiplayer-network.md) · [Combat guide](combat-guide.md)

**The BR spent three rounds and launched three projectiles at both rates. One deliberately marginal shot changed from a miss to a hit when the host received reports between idle weapon updates.** The first difference was the cone limit on round two. A separate replay found that accepting a fire event during reload can still leave an empty barrel. These are reproducible observations in the reconstructed source. No new port regression or retail equivalence was established.

The reference is the original 360 game's behaviour. The installed scenario caches establish selected authored inputs. They cannot tell us how the 2007 executable scheduled two systems, which definition was equipped, or what it displayed. No independent Xbox recording, original runtime execution, title update comparison, live session or rendered frames were used. The 60 Hz cases are sensitivity tests. Simulation frequency and rendering FPS are independent here.

## Battle rifle

The [BR follow-up](br-trace.md) traces the trigger bits, uses the game’s cone sampler, tests impact redirection and moves lethal damage across the queued shot. It compares the results with [match observations](multiplayer-network-telemetry.md).

[Driver](../../port/tools/tests/weapon_replay.py) · [Weapon and event scenarios](../../port/tools/tests/weapon_replay.cpp) · [Receiver adapters](../../port/tools/tests/weapon_receiver.h) · [Contact, vitality and counter replay](../../port/tools/tests/weapon_contacts.cpp)

1. The weapon starts with 36 rounds. Arm for one update, press once, then release. The selected trigger behaviour is 4, trigger prediction 0, barrel prediction 2, burst 3–3, rate 15/s, recovery 0.28 s, report 11 and velocity 180. At 30 Hz the shots occurred on ticks 0, 2, 4. At 60 Hz they occurred on 0, 4, 8. Loaded ammo after each was 35, 34, 33. The notification code assigned IDs 701–703 independently in each world.
2. The host's ordinary pass debits and queues. The sender [`simulation_action_weapon_fire`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2105) hands off to the local queue. The receiver [`apply_game_event`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1382) forces that barrel without another debit. For client-originated reports the test captures the actual fire-mode byte and result entries, runs scalar encode/decode, inserts the incoming event, then runs the same queue application on a fresh host weapon. The receiver calls real interruption, readiness, commit, recovery, error and dispatch functions. It maps event slot 2 to weapon slot 1. This closes the previous gap between an observed call and creation in these cases.
3. Host-local and client-predicted cone limits matched. The local host requested a cone sample twice per round, once on the deferred pass and again at creation. The client requested one. The fixture pairs the **creation** sample across roles using seed 2007 and a planar draw, deliberately removing draw-order differences. This establishes neither shared RNG state nor actual retail dispersion. The launch observer supplies no impact hint. [Other tests](shot-registration.md#impact-hints-are-optional) exercise hints separately.
4. For remote reports, give the host idle controls through each arrival tick. The firing error added by [`weapon_barrel_add_fire_error`](../../tu/objectslibxbox/weapons.cpp#L1486) decays between events. The PC guard [`barrel_already_updated`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1556) skips the extra increment only for already updated local host BR and carbine fire. Suppressing intervening updates altogether gave fractions 1/6, 2/6, 3/6 at 30 Hz. This is a scheduling control, not a model of network latency.

| Simulation | Local host and predicted client cone maxima, radians | Host replay with idle controls |
| --- | --- | --- |
| 30 Hz | 0.003636, 0.005672, 0.007709 | 0.003636 each |
| 60 Hz | 0.003127, 0.005163, 0.007199 | 0.003127 each |

The output from 30 launches drives four scenes each. A point projectile travels along its measured forward vector to an X=5 patch. One sweep suffices at 30 Hz, two at 60. The wall is at X=1. The regular patch has half-width 0.1. The edge test deliberately sets it to 0.007. The moving patch starts centred and advances laterally at 0.62 units/s. The delay is 100 ms with no rewind. Contact uses the current patch position. There is no tracking or aim correction.

| Scene | Client contacts | Local host hits | Remote host hits | Remote with delay | Remote without intervening updates |
| --- | --- | --- | --- | --- | --- |
| Open | 3 | 3 | 3 | 3 | 3 |
| Wall | 3 wall | 0 | 0 | 0 | 0 |
| Narrow | 2 | 2 | 3 | 3 | 2 at 30, 3 at 60 |
| Moving | 3 | 3 | 3 | 2 at 30, 1 at 60 | 3 |

At 30 Hz the second round crossed X=5 at about Y=0.00910 on the client and 0.00584 on the idle host. The delayed case kept the same rays as the immediate remote case. Its first disagreement was the target position at contact. Prediction generated no direct damage requests. In the authority fixtures, each eligible request removed six points using the checked BR bounds and neutral material settings. The synthetic victim started at 12 shield and 100 body. Three hits left 0 and 94, two left 0 and 100, one left 6 and 100. The SDK counter credited each eligible ID once. The credit program reconstructs the firing record and delivers the measured callback in the firing tick. It does not model arrival-time races. This is not a retail shots-to-kill test.

## Where a shot disappears

| Minimal change from a ready BR | Earliest difference | Result at both rates |
| --- | --- | --- |
| Deny local queue allocation after commit | No insertion | 35 loaded, no ID, no allocation attempt |
| Change definition before local application | Inventory validation | Same debit, no ID or allocation attempt |
| Refuse projectile allocation after forced dispatch | Object allocation | 35 loaded, ID consumed, one attempt, zero updates |
| Deny inbound queue or change definition on remote host | Before readiness | 36 loaded, no launch |
| Deliver first remote event twice, immediately or after one third second | Both pass readiness | 34 loaded, two launches |
| Repeat last event immediately after full burst | Recovery gate | One rejection, still 33 loaded and three launches |

A 15/s firing interval is below the 0.1 s minimum set by [`weapon_ticks_minimum`](../../tu/objectslibxbox/weapons.cpp#L4384). The receiver has no shot-ID deduplication at this point. Each accepted creation assigns a fresh ID. The [network checks](multiplayer-network.md) distinguish injected duplicates from transport behaviour. Deduplicating identical payloads could suppress legitimate rounds.

For **blank shots**, compare the launch ID, first selected object, damage eligibility, callback, shield and body in that order. The [15-case replay](shot-registration.md) reproduced zero requests behind cover, one player hit but no enemy landing for blocked friendly fire, and an enemy landing with no loss for zero scale and a zero floor. A nonzero floor can still hurt. [Protection and immunity](vitality-reviews.md) and [presentation](shot-registration.md#what-an-impact-effect-proves) are independent decisions. No combined effects-to-damage causality was assumed.

## Two hands and reloads

Start a BR reload at 0 loaded and 36 reserve. Deliver the first client event with three ticks remaining to the supplied marker at 30 Hz or six at 60. The receiver interrupts, transfers and fires, leaving 35 loaded and 0 reserve. **One tick earlier**, interruption and dispatch still run but there is no transfer or launch. All 36 stay in reserve. A changed definition skips interruption and leaves the reload active. The [prediction timer test](weapon-firing.md#multiplayer-handoff) separately restores supplied saved counts. Neither test establishes live desync.

With two identical SMGs, Spikers, Magnums or Maulers reloading, one tick from transfer, the melee helper [`actions_unit_interrupt_reload`](../../tu/objectslibxbox/actions.cpp#L1597) interrupted both and reported both hands. Calling [`unit_action_weapon_put_away_end`](../../tu/objectslibxbox/weapon_actions.cpp#L185) on the primary cancelled its reload and left the secondary reloading. Neither transferred ammo. The helper uses a supplied inventory lookup. Stowing, visibility, melee initiation, motor priorities and animation playback are substitutes or omitted. See [shared interference and pooled reserves](weapon-firing.md#ammunition-and-reloads).

For all six dual-capable definitions the test supplies paired state and 0.3 s of opposite-hand error ticks for [`unit_get_weapon_dual_error_theta`](../../tu/objectslibxbox/units.cpp#L1023). The paired multipliers are in the [matrix](weapon-matrix.md). A plasma pistol tap launched at zero multiplier. Its checked 4–7 effect still removed four shield in a separate neutral-target test at that multiplier. The charged effect has equal lower and upper bounds. This does not quantify EMP, vehicle or material-specific damage.

## Wear and charge

Only the plasma rifle and plasma pistol supplied positive misfire chance in these profiles. At age 0.95, a draw of 0 suppressed a rifle or ordinary pistol launch, while 0.5 allowed it. Charged pistol barrel flag 14 bypassed the misfire branch even above [`misfire_start`](../../tu/objectslibxbox/weapons.cpp#L4568). The [generic ammo matrix](weapon-firing.md#ammunition-and-reloads) demonstrates a debit on a deliberately misfiring magazine weapon. Neither named plasma mode spends a loaded round here.

For the pistol, arm, apply full analog input for one tick, half a second or one second, then release. The first two used barrel 0. The third reached full charge and selected barrel 1. Holding slightly longer and calling weapon reset before release cancelled it. A conditional model with positive current and maximum shield was retained only for the charged shot. Empty shield removed the target. The test supplies the aim candidate, uses separate barrel projectile records and observes the selected definition and target. [Tracking expiry and eligibility](weapon-firing.md#what-can-stop-or-change-the-shot) have separate synthetic checks. The installed pistol has zero release delay. The earlier positive-delay state-4 suspicion does not explain this profile.

## Blast and cover

The [effect checks](../../port/tools/tests/weapon_contacts.cpp) separately applied the lower and upper bounds of **38 direct and 23 detonation entries**, including three thrown grenades, to a neutral 512-shield target. At scales 0, 0.5 and 1 and both rates, all 366 requests produced the expected lower bound, midpoint or upper bound. These cases isolate interpolation. They bypass hit selection and substitute other effect flags, materials, player traits and team rules. A barrel can have both references or neither. Charge beams, child explosions and alternate projectiles require their own tracing.

For 22 detonation entries with positive radius range, place a target halfway between inner and outer radii. Use the installed core radius, a synthetic detonation, one candidate and a halfway wall. At both rates the open and 0.05 half-width cases delivered half scale. Half-width 5 blocked all requests. For frag, plasma and spike, the separate half-scale amounts were 110, 150 and 37.5. The [fuse cases](weapon-matrix.md#thrown-grenades) start independently. [Repeated contacts and penetration](projectile-flight.md#what-a-contact-does) reproduced three requests for A, A, B, A and a ten-contact stop. Shipped penetration materials, shields, secondary blasts and real cover meshes remain open.

## Priorities

1. **Investigate before changing spread or hitboxes.** Capture remote control state, queue order, cone bounds and actual draws for all three rounds in paired evidence. The narrow case and injected duplicate demonstrate sensitivity. Neither proves the same delivery in a match.
2. **Improve diagnostics first.** A queue acceptance can coexist with no projectile. Separate pre-validation drops, interruption outcome, actual debit, allocation and initial update. Pair the request by owner, barrel, definition and tick before an ID exists. Label callback counts separately from vitality loss. Existing [PC diagnostics](../../port/tools/HIT_REGISTRATION.md) also include a precision-round entry correction via [`can_check_entry`](../../tu/objectslibxbox/projectiles.cpp#L1722). Its translated-shape tests passed separately. The patch scenes do not exercise it.
3. **Compare cadence against a reference before tuning.** The Needler and plasma rifle differed by one launch over the first second. Both use variable rates. The Laser emitted different charge counts but five discharge launches at both rates. The cadence gate [`weapon_barrel_can_fire_this_tick`](../../tu/objectslibxbox/weapons.cpp#L2145) compares an integer tick counter against a variable duration. Longer capture, charge effects and the retail scheduler are needed to classify these differences.

No gameplay fix is recommended as a confirmed port correction. Expected branches include deferral, misfire, protected targets and insufficient ammo. PC-specific instrumentation, precision entry recovery and the local host error guard are identified separately. The tests do not measure player-visible incident rates.

## Reproduce

Run one command at a time with Python and Clang++ from the checkout root. The first two use a local unmodified 360 scenario folder. They stream selected fields, write no cache data into the checkout and require the relevant scenario set. The remaining tests use synthetic inputs only.

```powershell
$maps = Join-Path $env:LOCALAPPDATA 'halo3/disc/maps'
python -B port/tools/tests/weapon_inventory.py $maps
python -B port/tools/tests/weapon_replay.py $maps
python -B port/tools/tests/weapon_firing.py
python -B port/tools/tests/shot_events.py
python -B port/tools/tests/projectile_flight.py
python -B port/tools/tests/vitality.py
python -B port/tools/tests/shot_credit.py --contacts
python -B port/tools/tests/impact_decisions.py
python -B port/tools/tests/combat_decisions.py
python -B port/tools/tests/trigger_score.py
```

Filter the second command with `Select-String '^round |^contact |^reload '` for the BR. Round fields are path, Hz, tick, loaded, launches, error fraction, cone maximum, ID, forward X/Y, speed and scale. Contact fields are path, Hz, tick, ID, scene (0 open, 1 wall, 2 narrow, 3 moving), selected contact (0 miss, 1 wall, 2 target), callbacks, shield, body and cumulative hits. Reload fields are Hz, changed definition, extra ticks before transfer, interruptions, dispatches, loaded, reserve and launches. The matrix explains the barrel rows, whose six debit/launch/event triples follow modes 1, 4, 5 at 30 then 60 Hz. See [Windows contact fixture](../../.github/workflows/beta-regression.yml) for the separate precision check.
