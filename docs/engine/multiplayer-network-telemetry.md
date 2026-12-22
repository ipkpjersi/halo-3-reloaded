# What the match recordings show

**The BR spread difference appears in real play.** The latest sample also shows shots interrupted around death. It does not establish frequent lost bullets during ordinary play. Compare the [offline network tests](multiplayer-network.md) and [BR replay](weapon-validation.md#battle-rifle).

This snapshot covers 666 shared recordings from 1.0.0-beta.12 through beta.14, including 110 host and 38 client recordings on beta.14. The counts are observations, not unique players or an estimate of all matches. Receipt checks and recording headers identified the inputs. Only aggregate results are retained here.

## Spread and launches

Use the [precision records](../../port/tools/hit_evidence.py) for report 11 on authority, simulation 5. Separate the host's own queued pass from remote reports by the host-live flag. Match an accepted queue to the following forced fire at the same tick, weapon handle, slot and kind, then to the launch by those fields and shot ID. Require a valid projectile handle. The first host pass intentionally defers creation. Counting that pass as a lost projectile would be misleading.

| Build | Host-live queues / matched launches | Remote queues / refused / matched launches | Remote recordings with BR queues |
| --- | --- | --- | --- |
| beta.12 | 20,110 / 20,108 | 12,220 / 29 / 12,190 | 50 |
| beta.13 | 10,841 / 10,841 | 5,851 / 0 / 5,850 | 26 |
| beta.14 | 14,483 / 14,483 | 477 / 0 / 477 | 3 |

All four accepted queues without a full chain were in recordings reporting dropped evidence. The 29 refusals were concentrated in three beta.12 recordings, including 25 in one. This sample cannot establish a fix between releases. Early exits happen before queue evidence.

- The 477 remote beta.14 reports came from seven recording-and-slot combinations across just **three** recordings, none reporting drops. All had firing error fraction 0.167 rounded to three decimals and a 0.20833° cone. Among consecutive same-slot, same-weapon launch triples spaced two ticks apart, all 104 remote triples stayed at 0.167. On the host-live path 4,774 of 4,781 rose from 0.167 to 0.500 to 0.833. All 3,267 comparable remote triples on beta.12 and 1,596 on beta.13 stayed flat. This measures the host's reconstruction. It does not pair a remote player's actual view with the same shot on the host.
- On beta.14, 121 remote reports had both prediction and impact counts above zero. The median angle between recorded aim and launch direction was 0.234°, the maximum 4.909° and 69 exceeded 0.20834°. For the other 356, the median was 0.105° and none exceeded that threshold. An [impact hint can redirect a projectile](multiplayer-network.md#moving-targets). These angles do not establish damage or an advantage.

## Missing shots and deaths

For 14,506 beta.14 host-local nonforced BR fire records, 14,483 matched a queue on the next tick. Of the 23 gaps, one recording reported drops. Of the other **22 gaps across 18 recordings**, 11 had a recorded death one tick later, seven had a death two ticks later and four ended at the final player sample with the recording footer by the next tick. No matching queue appeared within five ticks. In all seven cases with a comparable next player sample, one round had left the magazine. A death flag can [stop a queued shot](multiplayer-network.md#switches-and-respawn). The recordings do not identify the exact exit. Death timing and the sample boundary account for every no-drop gap in this build.

Game Diagnostics counted **727 weapon queue refusals across five beta.14 game launches**, taking one latest sequence per launch across 1,473 pages. Of 497 distinct retained refusal rows, 476 had an uninterrupted recording marker link to six client recordings. These are client-side decisions. The [diagnostic event](../../port/sdk/runtime/diagnostics.c) lacks a weapon and shooter ID and can be rate limited. Do not add these to host BR refusals or use them to calculate a lost-shot rate.

## Ammo, movement and scores

- **Ammo.** All 5,809 comparable beta.14 client BR launches spent one round by the next tick. One lacked a comparable sample. For a stricter check, require three launches two ticks apart, three rounds spent, no more BR launches for 35 ticks, contiguous on-foot samples, unchanged weapon definition, slot and reserve. None of 407 beta.14 bursts across 27 client recordings changed loaded count again through tick +35. Beta.13 had zero changes in 201 bursts. Beta.12 had two one-round increases at +31 in 270 bursts, both in one recording. That timing fits [prediction expiry](multiplayer-network.md#when-ammo-changes). The host decision is unknown.
- **Movement.** For remote beta.14 BR launches with a unique matching queue and launch at that tick and slot, screen complete human shot records for a visible enemy near the sights (encoded error at most 10). When relative lateral speed was at least 0.5 world units/s, 41 of 66 credited that enemy. There were no comparable zero-speed samples. A visible chest near the sights does not guarantee a hit. No movement penalty can be inferred.
- **Switches and duplicates.** The records lack a shared per-shot identity across machines. They cannot prove that a repeated event displaced a round or charged a replacement weapon.
- **Scoreboard.** Across the three builds, no retained score observations could be paired on both sides under an uninterrupted participant marker for the same distributed match. The score event reports a winner and score, without the per-player row history needed to detect stale assists or finalisation.

The next useful capture would follow the same burst across sender, host and observer, including queue exit reason, death and weapon instance, then compare the final player rows with the host. Keep packet acknowledgements separate from shot acceptance.
