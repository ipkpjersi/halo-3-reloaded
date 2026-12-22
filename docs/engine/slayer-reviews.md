# How a Slayer death reaches the scoreboard

The [death credit pass](death-credit.md) identifies the killer and helpers. Slayer decides what each action is worth. The game stores kills, assists and points separately, combines scores according to team rules, then calculates places and orders the visible rows. A scoreboard investigation needs to check each of those decisions.

See the [two-shooter replay](trigger-to-score.md) for a case where moving only the finisher closer changes a teammate's assist and a custom team score while preserving the kill.

## From credit to points

### Starting Slayer values

**Verified** · [`c_game_engine_slayer_variant::initialize`](../../tu/blamlibxbox/game_engine_slayer_traits.cpp#L56)

The initializer sets 25 to win, +1 per kill, -1 for suicide or betrayal and zero for assists, deaths and special bonuses. The fixture supplies team rules and substitutes the base initializer and trait helpers. Individual playlists can override these values.

### Slayer kill and assist awards

**Verified** · [`c_slayer_engine::player_killed_player`](../../tu/blamlibxbox/game_engine_slayer.cpp#L142)

[`game_engine_notify_player_killed`](../../tu/blamlibxbox/game_statborg.cpp#L534) reaches the [`player_killed_player`](../../tu/blamlibxbox/game_engine_notifications.cpp#L1105) callback before [`record_player_death`](../../tu/blamlibxbox/game_statborg.cpp#L571) handles death counters. The base kill handler is intercepted. Slayer checks [`game_is_authoritative`](../../tu/blamlibxbox/game_engine_slayer.cpp#L146) before awarding points. Suicides use the suicide value alone. Betrayals charge the killer the betrayal value and give the victim the configured death value. Ordinary kills use kill and death values.

| Synthetic case | Counter outcome | Points with starting values and summed teams |
| --- | --- | --- |
| Enemy kill | One kill and one death | Killer and team +1 |
| No owner or recent attacker | One death | Unchanged |
| Self damage alone | One suicide and one death | Victim and team -1 |
| Recent enemy then self or unowned damage | One enemy kill and one death | Enemy and team +1 |
| Teammate kill | One betrayal and one death | Killer and team -1 |
| Same teammate kill with effect bit 18 | **Zero betrayals** and one death | Killer and team still -1 |
| Predicted damage in the replay | No death request | Unchanged |

The teammate case is possible because the mode receives a betrayal before the separate [death counter policy](death-credit.md) takes effect. It does not establish when a live weapon sets that bit.

After deduplication each helper gets an [`_statborg_entry_assists`](../../tu/blamlibxbox/game_statborg.cpp#L555) increment. [`c_slayer_engine::player_assisted_with_kill`](../../tu/blamlibxbox/game_engine_slayer.cpp#L80) skips predicted games, invalid helpers and zero awards. A driver also in the damage list received one assist. With +3 per kill, +4 per headshot, +2 per assist and -1 per death the killer earned 7, the helper 2, blue 9 and red -1.

In the bonus checks, assassination replaced melee, overlapping elimination flags paid once, and spree bonuses fired at five and ten. Killing the leading player added a configured 3 to the ordinary 1. The special bonus block has its own guard. Passing victim flags with bit 1 set suppressed the base award but still allowed a supplied headshot bonus. Whether a real departure generates that combination remains open.

## What gets stored

[`game_engine_adjust_player_score`](../../tu/blamlibxbox/game_engine.cpp#L1014) requires an in-round player. It writes player points separately from the team calculation. [`adjust_player_stat`](../../tu/blamlibxbox/game_statborg.cpp#L189) and [`adjust_team_stat`](../../tu/blamlibxbox/game_statborg.cpp#L205) clamp to +/-30,000 and request updates. The [stat slots](../../include/game/statborg_entry_types.h) and [result identifiers](../../include/game/game_results_types.h) use different orders.

| Value | Stat slot | Result ID |
| --- | ---: | ---: |
| Round points | 0 | 6 |
| Total points | 1 | 7 |
| Kills | 2 | 8 |
| Deaths | 3 | 10 |
| Suicides | 4 | 12 |
| Betrayals | 5 | 11 |
| Assists | 6 | 9 |

[`c_game_engine::recompute_team_score`](../../tu/blamlibxbox/game_engine_default.cpp#L216) produced three useful boundary cases.

- With team scoring disabled the team still recorded a kill. Its points stayed unchanged.
- Summed scoring used the requested delta. Starting with a capped player at 30,000 and team at zero, another +1 moved the team to 1 while the player stayed capped.
- For maximum scoring the previous team value must match the new extreme minus the requested change. A player jumping from 3 to 5 past a teammate on 4 left the team at 4. The mirrored minimum case left -4 after -3 became -5. A zero-delta call did not repair these examples. These are synthetic configurations. Playlist use and subsequent correction are open questions.

[`stats_reset_for_round_switch`](../../tu/blamlibxbox/game_statborg.cpp#L84) moves nonzero round points into totals. A new round clears the round value. Finishing keeps it visible and locks it against double counting. Rounds of 1 and 3 produced a total of 4 and a final round of 3 even after repeated finalisation. Compare [`game_engine_get_player_score`](../../tu/blamlibxbox/game_engine.cpp#L600) with the team reader [`game_engine_get_scores_player_score`](../../tu/blamlibxbox/game_engine.cpp#L580).

## How changed rows reach another scoreboard

[`simulation_action_game_statborg_update`](../../tu/networkinglibxbox/simulation_game_action.cpp#L704) requested updates in the tested non-cooperative simulation mode 5 with valid handles and entity. Bits 0-15 select players, 16-23 teams and 24 finalisation. [`build_statborg_update`](../../tu/blamlibxbox/game_statborg.cpp#L153) selects changed rows with 11 short values and the round lock. Changing only the lock mattered. Changing only killing spree did not.

### Component budget and rollback

**Verified** · [`c_entity_update_encode_helper::finish_component`](../../tu/networkinglibxbox/simulation_entity_definition.cpp#L52)

[`make_room_for_update`](../../tu/networkinglibxbox/simulation_entity_definition.cpp#L16) reserves space before writing. A component that exceeds the budget rolls back. With the test field recorder a 24-bit budget could not start, 25 yielded no usable rows and 210 carried the first player's -2 without finalising the scoreboard.

### Partial score updates and receiver state

**Verified** · [`c_simulation_game_statborg_entity_definition::entity_update_encode`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L167)

An earlier [`m_update_overflowed_mask`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L199) prevents sending the final flag prematurely. [`entity_update_decode`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L211) preserves signed values. [`update_game_entity`](../../tu/networkinglibxbox/simulation_game_statborg.cpp#L152) checks attachment before [`apply_statborg_update`](../../tu/blamlibxbox/game_statborg.cpp#L356) updates rows and invalidates cached scores. Manually supplying the remainder with a 2,048-bit budget brought all five numeric rows into agreement, including blue 4 and red -2. The recorder models field widths. This does not measure packet sizes, scheduling, retransmission or delivery.

## Place, row order and wins

### Ranking players and teams

**Verified** · [`game_engine_scoring_build_score_list`](../../tu/blamlibxbox/game_engine_scoring.cpp#L158)

The cached lists use [`k_game_engine_scoring_keys_mode0`](../../tu/blamlibxbox/game_engine_scoring.cpp#L102) and [`k_game_engine_scoring_keys_mode1`](../../tu/blamlibxbox/game_engine_scoring.cpp#L107). [`game_engine_scoring_compute_player_compound_rank`](../../tu/blamlibxbox/game_engine_scoring.cpp#L425) encodes twice the number ahead plus a tie bit. With free-for-all scores 4, 4, 3 the ranks were 1, 1, 4 and zero-based places 0, 0, 2. That means joint first and third.

[`game_engine_choose_winner_index`](../../tu/blamlibxbox/game_engine.cpp#L984) returned no unique winner for a top tie. At finish [`game_engine_update_score_and_standing`](../../tu/blamlibxbox/game_engine.cpp#L2807) requested wins for both leaders at 4, 4, 3. With everyone tied at 0, 0 it requested none. See [`game_engine_are_players_tied`](../../tu/blamlibxbox/game_engine.cpp#L895) and [`game_engine_use_final_scores`](../../tu/blamlibxbox/game_engine.cpp#L805).

### Scoreboard data rows

**Verified** · [`c_gui_scoreboard_data::update_for_scoreboard_mode`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1202)

A player row in a team game takes the [`game_engine_scoring_get_team_compound_rank`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L1264) result. Individual standing requests can differ from that team place. Rows carry overall and round scores. [`scoreboard_sort_proc`](../../tu/interfacelibxbox/gui_screen_scoreboard.cpp#L269) uses [`game_engine_compare_players`](../../tu/blamlibxbox/game_engine.cpp#L1470) and [`game_engine_compare_teams`](../../tu/blamlibxbox/game_engine.cpp#L1515). For tied players the fixture resolved order by more kills, fewer deaths, more assists and then handle while preserving equal place. A constructed finish sorted rounds won before total even when the rank calculation prioritised total. Real match reachability remains unverified.

## Reproduce offline

```sh
python -B port/tools/tests/slayer_scoring.py
python -B port/tools/tests/slayer_scoring.py --coverage
python -B port/tools/tests/death_replay.py --slayer
```

The [extractor](../../port/tools/tests/slayer_scoring.py) runs [scoring assertions](../../port/tools/tests/slayer_scoring.cpp) and [scoreboard cases](../../port/tools/tests/slayer_board_cases.h) against reconstructed C++ with [synthetic match state](../../port/tools/tests/slayer_world.h) and [scoreboard substitutes](../../port/tools/tests/scoreboard_world.h). The [replay](../../port/tools/tests/death_replay.py) passes the same 14 death cases between two serial executables using synthetic timing and teams. Original attribution results stayed unchanged. The [profile](fixture-coverage.md) excludes that extra run. Tests end at data rows and observed result requests. They do not exercise rendering, persistent results, live multiplayer or retail equivalence.
