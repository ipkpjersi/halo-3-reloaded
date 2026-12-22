# From trigger input to the Slayer scoreboard

**Start with the first result that differs from what the player expected.** A round can leave the magazine without a projectile. A recorded player hit can leave health unchanged. A kill can be correct while an assist, a point award or a displayed place needs a separate explanation.

The [two-shooter replay](trigger-to-score.md) follows one narrow path through the reconstructed C++ code. It uses an authoritative game with local projectile creation, two teammates shooting a stationary opponent one tick apart, straight shots, synthetic targets and summed team scores. Twelve scenarios include a wall or an idle trigger on either shot. No game session or captured match is involved.

## Follow one shot

The **Joined** column describes decisions exercised with values passed forward in that replay. The last column distinguishes other tests and remaining gaps. Source links go to the relevant decision or call site.

| Step | Joined | Other evidence and limits |
| --- | --- | --- |
| 1. Request fire | [`weapon_owner_update`](../../tu/objectslibxbox/weapons.cpp#L568) takes the weapon controls. [`weapon_update`](../../tu/objectslibxbox/weapons.cpp#L698) checks the trigger and barrel. | The [controls and timing tests](weapon-firing.md) vary ammo, cadence, charge and lock. The caller [`unit_update_weapons`](../../tu/objectslibxbox/units.cpp#L5914) is a source trace. Device input and animation scheduling are outside the replay. |
| 2. Spend ammo | [`weapon_barrel_fire`](../../tu/objectslibxbox/weapons.cpp#L4470) commits a round. The test then calls [`weapons_fire_barrels`](../../tu/objectslibxbox/weapons.cpp#L2853) to process pending fire. | The [misfire control](../../port/tools/tests/weapon_firing.cpp) spent a round and added heat with both launch requests clear. Check the magazine and the requests separately. |
| 3. Create a shot | [`game_engine_notify_shot_fired`](../../tu/blamlibxbox/game_engine_notifications.cpp#L159) writes the shooter record. The test observes the ID and damage multiplier at [`projectile_initial_update`](../../tu/objectslibxbox/weapons.cpp#L5431). | The test supplies allocation and aim. A separate allocation failure still produced a firing notification. The joined cases use prediction type 1, which bypasses the [fire event route](shot-registration.md#how-a-fire-report-reaches-the-weapon). |
| 4. Choose the contact | [`projectile_new`](../../tu/objectslibxbox/projectiles.cpp#L1532) and [`projectile_initial_update`](../../tu/objectslibxbox/projectiles.cpp#L3114) use the reconstructed placement. [`projectile_collision`](../../tu/objectslibxbox/projectiles.cpp#L2073) produces a target request only when the wall does not intervene. | [Flight and blast tests](projectile-flight.md) separately exercise misses, penetration, deflection, detonation and cover. Flat test surfaces and supplied candidates replace map and physics queries. |
| 5. Change vitality | [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825) calls the landed-shot hook before [`object_damage_shield`](../../tu/objectslibxbox/damage.cpp#L4006) and [`object_damage_body`](../../tu/objectslibxbox/damage.cpp#L4022). The victim's state persists across the pair. | [Damage tests](vitality-reviews.md) cover team rules, protection, spillover and recovery. The [counter replay](shot-registration.md#local-shot-accounting) separately checks how the local statistics consumer resolves a hit. |
| 6. Identify killer and helpers | On a qualifying death, [`record_kill`](../../tu/objectslibxbox/damage.cpp#L2334) reads the victim's prior history before [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/damage.cpp#L2344) adds the latest hit through [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L4821). | [Death credit tests](death-credit.md) vary prior enemies, self damage, unowned damage, teammates and drivers. Death reactions stop at the [`unit_died`](../../tu/objectslibxbox/units.cpp#L4925) call. |
| 7. Award points | [`player_killed_player`](../../tu/blamlibxbox/game_engine_slayer.cpp#L142) and [`player_assisted_with_kill`](../../tu/blamlibxbox/game_engine_slayer.cpp#L80) apply Slayer values. [`recompute_team_score`](../../tu/blamlibxbox/game_engine_default.cpp#L216) updates the team. | [Slayer tests](slayer-reviews.md) separate counters, personal points and team rules. The starting assist award is zero. The two-point bonus is an explicit test setting. Shipped playlists were not inspected. |
| 8. Build the scoreboard | [`update_for_scoreboard_mode`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1202) produces numeric player and team rows after each input. | [Independent scoreboard cases](../../port/tools/tests/slayer_board_cases.h) check ties, row order and win requests. The [partial update test](../../port/tools/tests/slayer_scoring.cpp) manually delivers the remaining rows. Rendering, live delivery and saved results remain open. |

## When the observations disagree

- **A hit registered but health stayed full.** In the [15 contact cases](shot-registration.md#evidence-from-the-same-damage-cases), blocked friendly fire reached the unit handler with zero damage. The local [`PM_HITS`](../../port/sdk/online/mp_bots_shots.inl#L138) counter advanced, while [`landed_all`](../../port/sdk/online/mp_bots_shots.inl#L142) did not. A zero-scale enemy hit with a zero minimum advanced both. These counters describe the port's local diagnostics.
- **The same player hit earned different assists.** With 2.5 shield remaining in [two controlled runs](trigger-to-score.md), both finishing shots killed the target. Moving only the finisher closer raised the assist cutoff above the helper's earlier contribution. Blue received three points with the assist and one without it under the custom bonus. The threshold can use a different history entry if the finisher has hit the victim before.
- **The team lost a point without a betrayal counter.** In the [teammate replay](slayer-reviews.md#slayer-kill-and-assist-awards), Slayer received the betrayal at [`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_statborg.cpp#L534) before [`record_player_death`](../../tu/blamlibxbox/game_statborg.cpp#L571) applied the effect flag policy. Whether a specific retail weapon supplies that flag is unknown.

## What is still separate

The largest remaining gap for an online hit dispute is the connection between a reported shot and the projectile the host actually creates. The [event cases](../../port/tools/tests/shot_events.cpp) run [`simulation_action_weapon_fire`](../../tu/networkinglibxbox/simulation_game_action.cpp#L2105) and [`apply_game_event`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1382) with synthetic services. They observe the call to [`weapon_fire_barrels`](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1564). The separate [weapon cases](weapon-firing.md#multiplayer-handoff) supply a forced dispatch. The joined test does not transport that event, reconcile prediction or measure client and host agreement.

## Reproduce and interpret

Run from the checkout root. The first command needs Python and Clang++. The second also needs LLVM profiling tools.

```sh
python -B port/tools/tests/trigger_score.py
python -B port/tools/tests/trigger_score.py --coverage
```

The [driver](../../port/tools/tests/trigger_score.py) runs four short-lived programs in sequence. The [cases](../../port/tools/tests/trigger_score.cpp) pass selected numeric fields between them, remap local object slots to known players and check results at each stage. The phase boundaries are after launch, after the impact request and after the damage calls. Later stages cannot change earlier ones. A new scene represents each shot. A persistent victim, history and scoreboard represent the same engagement.

In the [joined profile](fixture-coverage.md#joined-replay), 24 weapon inputs yielded 22 projectiles, 20 player damage calls, eight recorded kills and three assist callbacks. The two idle inputs and two wall contacts explain the first two drops. These are test counts. They say nothing about rates in real matches. The [coverage audit](fixture-coverage.md#what-changed-since-d7882f3c) separates this run from the new combat tests and the wider set of checks. The [per-file ratings](unit-reviews.md#how-to-read-the-ratings) describe individual examples.
