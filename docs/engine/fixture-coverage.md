# What actually ran in the combat checks?

The [profile reader](../../port/tools/tests/fixture_coverage.py) matches each selected source function to LLVM execution counts. Use this to choose the next missing cases. The [file review](gameplay-reviews.md) separately states which outcomes have assertions and why they matter.

## Reproduce

Run these independently from the checkout root with Clang, its profiling runtime, `llvm-profdata` and `llvm-cov` available. Each command compiles a single temporary CPU test, runs its assertions, prints a TSV report to standard output and removes its intermediate files. The normal test without `--coverage` needs only Clang.

```sh
python -B port/tools/tests/vitality.py --coverage
python -B port/tools/tests/combat_decisions.py --coverage
python -B port/tools/tests/weapon_firing.py --coverage
python -B port/tools/tests/projectile_flight.py --coverage
python -B port/tools/tests/shot_events.py --coverage
python -B port/tools/tests/shot_credit.py --coverage
python -B port/tools/tests/death_credit.py --coverage
python -B port/tools/tests/slayer_scoring.py --coverage
python -B port/tools/tests/vehicle_handling.py --coverage
python -B port/tools/tests/impact_decisions.py --coverage
```

## What changed since `d7882f3c`

The [trigger-to-score guide](combat-guide.md) separates the joined path from independent controls. The audit uses the offline cases through `0e12c1ed`. No engine source changed in that interval.

| Question | Count | How to count it |
| --- | ---: | --- |
| How many selected functions ran in the joined cases? | 168 in 18 files | Use the four stages of `trigger_score.py --coverage`. |
| How many ran across all the new combat tests? | 355 in 30 files | Combine the joined profile with vitality, weapon firing, projectile flight, shot events, shot credit, death credit and Slayer scoring. |
| How many ran including earlier checks? | 409 in 39 files | Add combat decisions, vehicle handling and impact decisions. They entered 56 functions, two of which also ran in the new suites. |

To reproduce each count, keep rows with `calls` above zero and count distinct (`path`, `symbol`) pairs across the named reports. File counts use distinct `path` values. These sets overlap. The comparison is limited to the suites listed here. In particular, 355 does not mean 355 functions had never been tested anywhere before.

The [file ledger](unit-reviews.md#how-to-read-the-ratings) still has one rating per tracked TU C++ file. Comparing the two revisions, 22 files moved from Identified to Verified and one from Understood to Verified. The latter now has a [fire reporting check](gameplay-reviews.md#fire-and-impact-reporting-with-a-separate-actor-creation-trace). Its actor creation path remains a source trace. For each of the 23 changes, the function at the cited source file and line ran in a measured test. The count of files with a verified example grew from 56 to 79 out of 1,099. No file has a Retail verified rating.

## Measured snapshot

The ten individual tests produced these results on the reconstructed source. Fresh output takes precedence when cases, code or LLVM change.

| Test | Files supplying selected bodies | Selected functions entered | Condition outcomes seen / reported |
| --- | ---: | ---: | ---: |
| [Shields, health and team rules](vitality-reviews.md) | 13 | 69 of 69 | 774 / 1,190 |
| [Barrel, aim and inherited acceleration](gameplay-reviews.md#firing-aiming-and-damage) | 3 | 3 of 3 | 61 / 88 |
| [Trigger, ammunition and projectile creation](weapon-firing.md) | 2 | 96 of 96 | 1,224 / 2,072 |
| [Flight, contact and blast](projectile-flight.md) | 2 | 67 of 67 | 700 / 1,104 |
| [Fire events, queue and effects](shot-registration.md) | 7 | 34 of 34 | 341 / 434 |
| [Player shot notification and identifier](shot-registration.md#local-shot-accounting) | 1 | 2 of 2 | 12 / 12 |
| [Death, assists and notifications](death-credit.md) | 6 | 24 of 24 | 360 / 532 |
| [Slayer scores, updates and scoreboard rows](slayer-reviews.md) | 14 | 91 of 91 | 940 / 1,318 |
| [Vehicle control and physics](vehicle-reviews.md) | 5 | 24 of 24 | 187 / 268 |
| [Contacts, damage credit and melee](impact-reviews.md) | 6 | 29 of 29 | 210 / 370 |

Across ten runs there are 407 distinct selected functions in 39 files. Of those, 379 appear in one suite, 24 in two and 4 in three. Shared bodies include [`weapon_barrel_can_fire`](../../tu/objectslibxbox/weapons.cpp#L4294) and [`damage_compute_amount`](../../tu/objectslibxbox/damage.cpp#L1720) as well as the death attribution path. Do not add the outcome counts to calculate a global coverage percentage. Conditions can overlap between tests.

The [Slayer fixture](slayer-reviews.md) observed 43 of 44 outcomes in [`player_killed_player`](../../tu/blamlibxbox/game_engine_slayer.cpp#L142), 6 of 6 in [`player_assisted_with_kill`](../../tu/blamlibxbox/game_engine_slayer.cpp#L80), 20 of 20 in [`recompute_team_score`](../../tu/blamlibxbox/game_engine_default.cpp#L216), 57 of 64 in [`update_for_scoreboard_mode`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1202) and 45 of 74 in [`scoreboard_sort_proc`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L269). Two sorting templates from [sort.cpp](../../tu/blamlibxbox/sort.cpp) and the separate 14-case Slayer replay are outside these counts.

The death fixture observed 104 of 118 outcomes in [`record_kill`](../../tu/blamlibxbox/game_statborg.cpp#L420), 49 of 58 in [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L1891) and 127 of 230 in [`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_engine_notifications.cpp#L838). The [14-case replay](death-credit.md) runs separately and is excluded.

The event fixture observed 89 of 104 outcomes in the fire [`apply_game_event`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1382) handler. It records field calls with stand-ins for packet encoding. The two notification functions cover the player ring and identifier generator. The SDK shot accounting code and incoming handler from a header run in these tests but are excluded from the TU counts, as is the [15-case credit replay](shot-registration.md).

The projectile fixture observed 127 of 178 outcomes in [`projectile_translate`](../../tu/objectslibxbox/projectiles.cpp#L2831), 205 of 318 in [`projectile_collision`](../../tu/objectslibxbox/projectiles.cpp#L2073) and 61 of 86 in [`projectile_detonate`](../../tu/objectslibxbox/projectiles.cpp#L2523). The separate 15-case [damage replay](projectile-flight.md) is excluded from the profile totals.

The firing fixture observed 308 of 630 reported outcomes in [`weapon_update`](../../tu/objectslibxbox/weapons.cpp#L698), 114 of 192 in [`weapon_barrel_fire`](../../tu/objectslibxbox/weapons.cpp#L4470) and 214 of 322 in [`weapon_barrel_create_projectiles`](../../tu/objectslibxbox/weapons.cpp#L4907). Animation callbacks were invoked directly. Actual animation playback, object allocation and initial projectile movement remain outside this test.

The vitality fixture entered [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) 655 times and observed 84 of 150 reported outcomes in its body. Examples of gaps include assassination eligibility, named parent regions and live passenger transfer. The tests use synthetic data and substitute calls into other systems. Entering every selected function says nothing about the unselected functions, actual maps, Xbox parity or how often a path runs in play.

## Joined replay

Run `python -B port/tools/tests/trigger_score.py --coverage` for the [two-shooter replay](trigger-to-score.md). Four temporary executables pass observed values forward. The report's first column identifies the stage. The ordinary fixture test cases never run in this profile.

| Stage | Selected functions entered | Condition outcomes seen / reported |
| --- | ---: | ---: |
| FIRE | 33 of 98 | 357 / 2,084 |
| FLIGHT | 31 of 67 | 214 / 1,104 |
| DAMAGE | 39 of 69 | 315 / 1,190 |
| SCORE | 69 of 93 | 549 / 1,502 |

Across those stages 168 distinct functions ran in 18 source files. Four functions appeared in two stages. Two entered functions were absent from the ten separate suites above. [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/units.cpp#L4713) reached 60 of 176 condition outcomes and [`game_engine_player_damaged_player`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1126) reached 4 of 8. Each ran 20 times. The combined distinct count is 409 functions in 39 files. Both additional functions belong to files with existing scoped ratings.

## Read a row

* `path`, `line` and `symbol` identify the original definition. `calls` counts function entries, including repeated calls in a single case.
* The reader requires one exact copy in the generated include and one LLVM function with the same opening and closing brace lines. Missing and ambiguous matches fail the report. Test drivers and supporting stand-ins are excluded from the selection.
* `observed_outcomes` counts true and false sides with nonzero LLVM counters. `reported_outcomes` counts both sides for each reported condition in the function's source file. Switch cases, short-circuit expressions and compiler folding affect these counts. Macro expansions in separate files are excluded. The tool makes no reachability claim.
* `unseen_line_column_outcome` contains original source line, column and missing side (`T` or `F`). Read the guard first. A zero counter may be explained by a deliberate stand-in, a platform constant or an impossible combination. Add a reproducible assertion for a player-visible decision before increasing a review rating.

Use [the fixture helper](../../port/tools/tests/source_fixture.py) with `run_cli` for another ordinary single-fixture driver. For a composite driver such as [vitality](../../port/tools/tests/vitality.py), pass the complete generated include and the selected source locations to `report`. Fragments like tag layouts, constants and hand-supplied helper expressions are outside the measured set.
