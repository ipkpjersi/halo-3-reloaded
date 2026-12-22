# Who gets credit for a death?

**An enemy who deals the fatal hit normally keeps the kill.** When the final damage has no owner, or comes from the victim or a teammate, an earlier enemy can get credit. The game also makes separate decisions about assists, the death message, respawn penalties and mode points.

These are offline checks of the reconstructed PC source, with the default multiplayer team relationship. Start with [what counted as a landed shot](shot-registration.md) and [what depleted the body](vitality-reviews.md#death-and-statistics).

## From a lethal hit to statistics

The [damage replay](../../port/tools/tests/death_replay.py) passes measured calls from the vitality test into a separate player and statistics test. The first program executes [`object_cause_damage`](../../tu/objectslibxbox/damage.cpp#L3825), [`object_kill`](../../tu/objectslibxbox/damage.cpp#L1041) and the aftermath code on a player with 40 shield and 100 body points. The second executes the statistics and notification functions. The table reports requested counter changes and mode callback arguments. It does not predict a scoreboard score.

| Selected cases from the 14 replays | Responsible player sent to mode | Counter requests besides one death | Other observations |
| --- | --- | --- | --- |
| Enemy deals fatal damage | Enemy | Kill | Ordinary kill message |
| No owner or earlier damage | None | None | Message 13 |
| Self-inflicted | Victim | Suicide | 90 penalty ticks |
| Teammate, friendly fire enabled | Teammate | Betrayal | Message 2 and 210 penalty ticks |
| Same teammate hit, effect flag bit 18 | Teammate | None | Still message 2 and 210 penalty ticks |
| Earlier enemy hit, then self-inflicted | Earlier enemy | Kill | No suicide penalty |
| Earlier enemy hit, then unowned default damage | Earlier enemy | Kill | Generic reporting byte 0 |

The penalties use synthetic three- and seven-second settings at 30 Hz. The earlier hit dealt 20 shield points one tick before the lethal request. For an actual [`object_cause_default_damage`](../../tu/objectslibxbox/damage.cpp#L1825) call we supplied a lethal effect in the [`falling_damage`](../../tu/objectslibxbox/damage.cpp#L1831) slot with no owner. Without history it produced an uncredited death. Supplying the arguments used by [`game_engine_player_prepare_to_change_team`](../../tu/blamlibxbox/game_engine_notifications.cpp#L296) instead suppressed the statistics request. The test did not run team switching, falling physics, a map volume or a particular retail effect.

Four replays depleted the object without a death counter request. Forced predicted damage cleared the outgoing death bit. Inactive statistics, damage bit 7 and the team-change [`object_cause_default_damage`](../../tu/blamlibxbox/game_engine_notifications.cpp#L305) arguments retained that bit but made no request. The earlier [damage checks](vitality-reviews.md) also verify that repeating the kill on an already depleted target does not send another depletion update.

## The fatal hit has not joined the history yet

[`record_kill`](../../tu/objectslibxbox/damage.cpp#L2334) runs before [`unit_damage_aftermath_apply`](../../tu/objectslibxbox/damage.cpp#L2344). We observed the order at both call boundaries. The unit path computes [`total_damage`](../../tu/objectslibxbox/units.cpp#L4719) and calls [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L4821) when there is a player or object owner. The [exporter](../../port/tools/tests/death_requests.h) captures the unit arguments at that call and checks the selected fields against the later simulation callback. The second test reproduces that history write after the statistics request and runs the real [`unit_record_damage`](../../tu/objectslibxbox/units.cpp#L1891) function. The intervening unit reactions in that test are a source trace. The [joined replay](trigger-to-score.md) now runs the unit aftermath body for direct player shots, including the write that supplies the next hit's assist history.

* Four [`damage_records`](../../tu/objectslibxbox/units.cpp#L4612) start empty. Matching a nonempty player ID **or** object ID adds damage and refreshes time and reporting flags. It keeps the original player and object IDs. A synthetic cross-match updated two slots. Refreshing a seven-second-old 100 with 1 made the full 101 eligible again.
* When full, the [`maximum_damage_index`](../../tu/objectslibxbox/units.cpp#L1919) slot survives. The oldest of the other three gets replaced. In the test a 100 survived and an older 30 was removed while newer 10 and 5 entries remained.
* These amounts use the damage response fields. A 20-point shield hit contributed 0.5 in this world. A fresh 160-point lethal input sent about 5.2 to statistics. The threshold calculation uses those units, so raw health points alone cannot explain an assist.

## Selecting the responsible player

1. [`c_game_statborg::record_kill`](../../tu/blamlibxbox/game_statborg.cpp#L420) obtains the player from the dead unit. A unit without a player produced no player death notification or kill counter. A supplied enemy owner switches off [`consider_enemies`](../../tu/blamlibxbox/game_statborg.cpp#L439) for other players. A bigger hit by a different enemy did not steal that kill.
2. Otherwise the scan can consider a matching final owner and valid enemies. The [`best_value`](../../tu/blamlibxbox/game_statborg.cpp#L454) comparison requires strictly more recorded damage and a timestamp strictly newer than six seconds ago. Equal amounts kept the first slot, even with a later hit in the second. A self or teammate record can win too. A stale player generation failed [`statborg_datum_try_and_get`](../../tu/blamlibxbox/game_statborg.cpp#L389).
3. No eligible recent record falls back to [`killer_recent_index`](../../tu/blamlibxbox/game_statborg.cpp#L461), even if old, then to a valid supplied player if necessary. An enemy with no history received credit with source object -1. With prior history the second notification argument was the selected record's object index. Despite the name [`dead_unit`](../../tu/blamlibxbox/game_engine_notifications.cpp#L839), this argument need not identify the victim.
4. Matching the supplied player preserves the fatal reporting byte. Reassignment sets [`final_damage_reporting_info`](../../tu/blamlibxbox/game_statborg.cpp#L478) to zero. A prior enemy credited for an unowned death therefore received the kill without the synthetic fatal weapon's headshot credit.

At both 30 and 60 Hz, an unowned death credited the enemy one tick inside the six-second boundary and stopped at equality. One edge case needs live context. If the supplied game clock is only five seconds old, casting a negative [`assist_window`](../../tu/blamlibxbox/game_statborg.cpp#L454) to unsigned makes even a one-tick-old record miss this comparison. At six seconds of clock time it qualified. The test does not establish the starting tick of a real round.

## Assists and streaks

The [`score`](../../tu/blamlibxbox/game_statborg.cpp#L472) threshold is 40% of the selected history amount. With no matching record, the [`damage`](../../tu/blamlibxbox/game_statborg.cpp#L482) fallback uses 40% of the fatal request, floored to one **before** multiplying. With a positive threshold the [`assist->damage`](../../tu/blamlibxbox/game_statborg.cpp#L501) loop checks the other valid enemies. It accepts the supplied killer or a value strictly above the threshold. There is no second age test in this loop.

* Against 100, 40 failed and 40.01 passed. When the killer had already contributed 10 and then supplied a fatal 90, a different enemy's 5 qualified. A selected zero-damage record kept this assist loop closed.
* A retained hit aged 20 seconds still qualified in the synthetic history. This is conditional on that entry surviving. An enemy could also earn an assist when a larger self or teammate record won.
* A separate [`driver_object_index`](../../tu/blamlibxbox/game_statborg.cpp#L513) check followed the killer's parent chain. A distinct enemy driver could get credit without damage. A driver already included for damage got only one [`_statborg_entry_assists`](../../tu/blamlibxbox/game_statborg.cpp#L555) request and one mode callback after [`already_credited`](../../tu/blamlibxbox/game_statborg.cpp#L546) filtering.
* The four-second [`kill_window`](../../tu/blamlibxbox/game_statborg.cpp#L433) goes to [`record_player_kill`](../../tu/blamlibxbox/game_statborg.cpp#L489). [`last_kill_time`](../../tu/blamlibxbox/game_statborg.cpp#L253) exactly four seconds earlier extended a multikill. One tick later restarted it. The separate [`killing_spree_count`](../../tu/objectslibxbox/units.cpp#L1962) update selected a driver for damage category 9 and a gunner for the control category. It did not request a player kill.

## Messages, penalties and the scoring boundary

The observed order was enemy kill adjustment if applicable, [`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_statborg.cpp#L534) including the mode callback, [`game_results_player_vs_player_statistic_increment`](../../tu/blamlibxbox/game_statborg.cpp#L540) requests for a resolved pair, unique assists and finally [`record_player_death`](../../tu/blamlibxbox/game_statborg.cpp#L571). Pair requests occurred even for a suicide or betrayal. They do not establish an enemy kill.

* Self credit reached the mode with the betrayal Boolean set. [`suicide`](../../tu/blamlibxbox/game_statborg.cpp#L563) took precedence in death statistics. No betrayal counter was requested.
* Damage definition bit 18 supplies [`friendly_fire`](../../tu/objectslibxbox/damage.cpp#L2324). The later [`if(!flag)`](../../tu/blamlibxbox/game_statborg.cpp#L565) gate suppressed the betrayal counter in the test. [`notifications_kill_apply_penalties`](../../tu/blamlibxbox/game_engine_notifications.cpp#L817) had already judged the team relationship. A running victim respawn timer suppressed the teammate penalty even with a betrayal counter. A locally mapped betrayer also requested grief tracking. An existing [`respawn_player_index`](../../tu/blamlibxbox/game_statborg.cpp#L327) survived.
* [`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_engine_notifications.cpp#L838) requested different messages and flags for sniper headshot, assassination, sticky grenade and vehicle impact inputs. We also checked a mode message override and a last life replenished from [`notifications_kill_use_shared_life`](../../tu/blamlibxbox/game_engine_notifications.cpp#L805). Direct predicted notification skipped the life debit and message but reached the mode callback. This deliberate bypass does not imply normal predicted kills reach it.
* The PC [`k_kill_notification_airborne_time`](../../tu/blamlibxbox/game_engine_notifications.cpp#L787) threshold is 0.05 seconds. With a missing killer unit, matching owner and the [`tick_length`](../../tu/blamlibxbox/game_time.cpp#L236) float reciprocal, [`airborne_ticks`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1038) first produced message 51 at 2 ticks at 30 Hz and 3 ticks at 60 Hz. Three times the rounded 60 Hz interval is slightly above 0.05f. Reassigned credit failed the matching-owner condition.

## Reproduce

```sh
python -B port/tools/tests/death_credit.py
python -B port/tools/tests/death_replay.py
python -B port/tools/tests/death_credit.py --coverage
```

The [focused tests](../../port/tools/tests/death_credit.cpp) use [player and unit substitutes](../../port/tools/tests/death_world.h) and [event observers](../../port/tools/tests/death_notice.h). The [exporter](../../port/tools/tests/death_requests.h) and [receiver](../../port/tools/tests/death_receipts.h) exchange numeric records serially. The replay maps player slots to synthetic handles and supplies the tick gap, team configuration and generic unit damage category. It assumes the measured history write occurs and cannot feed changes back into the original object. See [measured coverage](fixture-coverage.md).

The original death tests stop at stat adjustment requests, mode callbacks, respawn setup and event requests. Follow [`player_killed_player`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1105) into [`c_slayer_engine::player_killed_player`](../../tu/blamlibxbox/game_engine_slayer.cpp#L142) for scoring. Variant points, special team rules, replication, message display, medal delivery and retail equivalence are outside this pass.

The [Slayer replay](slayer-reviews.md) continues all 14 cases into player and team scores and scoreboard rows. Run `python -B port/tools/tests/death_replay.py --slayer`.
