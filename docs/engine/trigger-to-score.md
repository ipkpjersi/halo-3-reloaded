# How the finishing shot can change a teammate's assist

**Moving the finisher slightly closer cost a teammate an assist, even though that teammate landed exactly the same hit in both runs.** Both runs produced a kill. With a two-point assist bonus, blue scored three points in one run and one in the other. These are offline results for the reconstructed source with synthetic settings.

See the [trigger-to-score guide](combat-guide.md) for the source, tests and gaps at each step.

The earlier tests started flight with a supplied shot identifier and started death tests with supplied damage. This [joined replay](../../port/tools/tests/trigger_score.py) carries the weapon's placement and generated identifier into flight, the measured impact into damage, and the actual statistics and unit requests into [Slayer scoring](slayer-reviews.md). Neither shooter has prior damage on this victim. Both are on blue, the victim is on red, and there is no vehicle or driver.

## Holding the helper's hit fixed

Player 2 fires from 3.125 units at a target with 100 shield and 100 body. The hit leaves 2.5 shield and full body. Player 1 finishes the target one tick later. The only input change is the distance of that second shot. The helper's history value stays at 0.975. The engine compares that value with a cutoff that depends on the finishing damage in this case.

| Finisher range | Incoming damage | Fatal request amount | Assist cutoff | Helper awarded | Blue points |
| ---: | ---: | ---: | ---: | --- | ---: |
| 2 | 120 | 2.375 | 0.95 | One assist | 3 |
| 1.75 | 125 | 2.475 | 0.99 | None | 1 |

Here 0.975 beats 0.95 and falls short of 0.99. The helper can earn an assist with shield remaining. For a disputed assist, capture the finishing hit and the victim's earlier damage records as well as the helper's hit.

## Holding the finishing shot fixed

In the next six cases the victim starts with 40 shield and 100 body. At 30 Hz, player 2 shoots first and player 1 fires one tick later. The damage effect has a zero lower bound and a fixed upper value of 160. For the tested direct hit, a range of 6 out of 8 scales the first shot to 40. The second shot in this group always travels 2 units and supplies 120 before shields. Distances are synthetic world units.

| First shot | Shield left | Helper's history value | Fatal request amount | Assist cutoff | Assist | Blue points |
| --- | ---: | ---: | ---: | ---: | --- | ---: |
| Range 6 | 0 | 1 | 1.2 | 0.48 | Yes | 1 |
| Range 6 + 1/1024 | 0.01953125 | 0.99951 | 4.19980 | 1.67992 | No | 1 |
| Range 6.125 | 2.5 | 0.9375 | 4.175 | 1.67 | No | 1 |
| Range 6, +2 per assist | 0 | 1 | 1.2 | 0.48 | Yes | 3 |
| Range 6.125, +2 per assist | 2.5 | 0.9375 | 4.175 | 1.67 | No | 1 |
| Range 6, paired weapon at 93.75% power, +2 per assist | 2.5 | 0.9375 | 4.175 | 1.67 | No | 1 |

The first three rows in this group use the Slayer initializer's zero assist award. All cases use summed teams. The tables round measured response values and show the cutoffs calculated from the source rule. The game code makes the actual assist decision. The paired case changes the weapon's [`dual_damage_scale`](../../tu/objectslibxbox/weapons.cpp#L5358) input through a synthetic paired state. The launch multiplier reaches the same impact scale as the longer shot.

Four controls remove either hit. Blocking the first shot with a wall leaves 20 body after the second hit. Blocking the second shot leaves 100 body and no shield. Leaving the corresponding trigger idle produces the same health and zero points in each pair. A blocked shot uses one round and one ID. An idle input uses neither.

## Why the difference is so large

1. [`object_damage_shield`](../../tu/objectslibxbox/damage.cpp#L3444) sets the shield input to zero for [`clamped_shield == 0.0f`](../../tu/objectslibxbox/damage.cpp#L3472). With no shield left, the second shot contributes only its body response, 120 / 100 = 1.2.
2. With 2.5 shield left out of 40, the same shot produces a [`shield_response`](../../tu/objectslibxbox/damage.cpp#L3517) of 120 / 40 = 3 before the excess returns to body damage through [`inverse_factor`](../../tu/objectslibxbox/damage.cpp#L3595). The body response is (120 - 2.5) / 100 = 1.175. The response record stores `shield_response` and [`body_damage_scale`](../../include/objects/damage_response_data.h#L22) in the same field. [`object_compute_damage_aftermath`](../../tu/objectslibxbox/damage.cpp#L3650) copies that field to shield damage. These numbers describe responses. They do not mean the victim lost three full shields.
3. Statistics receive the [`total_damage`](../../tu/objectslibxbox/damage.cpp#L2323) sum of 3 + 1.175 = 4.175. The [`record_kill`](../../tu/objectslibxbox/damage.cpp#L2334) call precedes [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/damage.cpp#L2344). The helper already has a history entry. The finisher has none when their kill is evaluated.
4. For this enemy finisher, [`c_game_statborg::record_kill`](../../tu/blamlibxbox/game_statborg.cpp#L420) therefore uses 40% of the fatal [`damage`](../../tu/blamlibxbox/game_statborg.cpp#L482) with a minimum input of one. The helper's [`assist->damage`](../../tu/blamlibxbox/game_statborg.cpp#L501) must be strictly greater. A history value of 1 clears 0.48. A value of 0.9375 misses 1.67. A matching earlier hit by the finisher can change the basis of this comparison. See [other attribution routes](death-credit.md).

For the first pair, the larger shield capacity changes the denominator. The two sums are 120 / 100 + 117.5 / 100 and 125 / 100 + 122.5 / 100. The player loses the same remaining vitality both times. The computed responses differ.

## What the replay exercises

| Measured boundary | Calls in twelve two-input cases |
| --- | ---: |
| [`weapon_owner_update`](../../tu/objectslibxbox/weapons.cpp#L568) and [`weapon_update`](../../tu/objectslibxbox/weapons.cpp#L698) | 24 each |
| [`game_engine_notify_shot_fired`](../../tu/blamlibxbox/game_engine_notifications.cpp#L159), [`projectile_new`](../../tu/objectslibxbox/projectiles.cpp#L1532), [`projectile_initial_update`](../../tu/objectslibxbox/projectiles.cpp#L3114) and [`projectile_collision`](../../tu/objectslibxbox/projectiles.cpp#L2073) | 22 each |
| [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825), [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/units.cpp#L4713), [`game_engine_player_damaged_player`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1126) and [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L1891) | 20 each |
| [`object_kill`](../../tu/objectslibxbox/damage.cpp#L1041), [`record_kill`](../../tu/blamlibxbox/game_statborg.cpp#L420) and [`player_killed_player`](../../tu/blamlibxbox/game_engine_slayer.cpp#L142) | 8 each |
| [`player_assisted_with_kill`](../../tu/blamlibxbox/game_engine_slayer.cpp#L80) | 3 |
| [`update_for_scoreboard_mode`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1202) | 24 |

Run from the checkout root. The first command prints one TSV row per input. The second prints a [separate execution profile](fixture-coverage.md#joined-replay).

```sh
python -B port/tools/tests/trigger_score.py
python -B port/tools/tests/trigger_score.py --coverage
```

The [cases and field transfers](../../port/tools/tests/trigger_score.cpp) use four short-lived programs in sequence. Each runs only the joined cases. The fixtures exchange numeric fields as text with round-trip float precision. They check case order, input order, IDs, shooter, damage reporting byte, scales, remaining vitality, kill and assist statistics, and player and team row scores.

* **[Firing](weapon-firing.md)** starts at weapon controls. Each shooter has a fresh weapon. Mode 5 with prediction type 1 creates locally. The shot counter starts at 701. Actual notification code writes the player ring. Allocation and aiming are substitutes. The launch observer captures placement, ownership and the [`shot_id`](../../tu/objectslibxbox/weapons.cpp#L5408) assigned before [`projectile_initial_update`](../../tu/objectslibxbox/weapons.cpp#L5431).
* **[Flight](projectile-flight.md)** reconstructs the projectile at the supplied origin, with straight aim, zero inherited velocity and speed 300. The test maps tag 20 to the flight definition, calls the constructor and restores the weapon's ID and power before the initial update. Synthetic planes supply intersections. The [`damage_scale`](../../tu/objectslibxbox/projectiles.cpp#L2116) and the impact request come from source.
* **[Damage](vitality-reviews.md)** maps one target, material and damage effect to local slots. A single attacker object slot represents the current shooter. The target persists. The test counts the [`port_bot_shot_landed`](../../tu/objectslibxbox/damage.cpp#L3889) callback, records each statistics request and captures the actual unit call arguments. The separate [SDK accounting tests](shot-registration.md) cover resolution of that callback.
* **[Attribution and scoring](slayer-reviews.md)** restore each player's distinct unit and handle. The receiver applies the statistics call before the corresponding unit response. The [unit services](../../port/tools/tests/trigger_aftermath.h) supply a generic damage category and observe the mode notification and [`unit_died`](../../tu/objectslibxbox/units.cpp#L4925) call. History, kill selection, assist decisions, score aggregation and numeric scoreboard rows run in the same program.

This establishes a repeatable dependency in the reconstructed source under these inputs. There is no shared engine memory or feedback from later programs to earlier ones. The cases do not determine which shipped weapons, maps or variants reproduce it. They do not exercise input devices, live collision geometry, network transport, predicted reconciliation, UI rendering, persistence or retail parity.
