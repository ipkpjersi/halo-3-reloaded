# Multiplayer delivery in recorded matches

**The host processed some reports at different intervals from the firing client.** Three beta.14 matches have recordings on both sides. They show timing variation and a small difference in counts. They cannot tell us how many shots, if any, were lost in transit. The [Xbox comparison](br-retail.md) places remote spread reset and the pre-launch death check in the original disc and TU2 code. Neither diagnoses a transport failure.

## Client and host timing

The follow-up snapshot has 154 beta.14 recordings and 1,509 diagnostic pages from 51 game launches. We verified archive receipts and recording headers. Of 38 client and four host recordings with an established peer sample, 37 clients and three hosts linked to diagnostic pages across 27 match keys.

For each link, require an uninterrupted capture marker through the page end, agreement with its current recording key, a single session, match key and map across qualifying pages, and a matching participant marker with the expected simulation role. Reset attribution on a sequence gap, world or map change, or recording stop. Compare the [recorded launches and queue decisions](../../include/items/hit_evidence.h) by match, player slot and weapon kind. The three paired matches each supplied three distinct client slots and a host. None reported dropped evidence.

| Weapon | Local client launches | Remote reports logged by host |
| --- | ---: | ---: |
| Battle rifle | 449 | 447 |
| Carbine | 95 | 94 |
| Sniper rifle | 36 | 35 |

The 447 exclude 30 of the 477 host BR reports without a corresponding client recording in this comparison. Client launch precedes report generation. The host records a queue decision **after** reference and equipment checks. Neither observation is a packet receipt. Matching totals could also hide a missing and a repeated report.

For each slot, group consecutive BR records separated by at most six ticks and compare groups in order. All 298 short client intervals were two ticks. Of 296 host intervals, 236 were two ticks, 30 were one and 30 were three. That is **60 of 296 (20%)** outside the client's cadence. Of 149 client triples, 99 had a corresponding host triple at the same cadence, 48 had uneven spacing and two had only two host entries. There were two single-round groups on each side. No same-tick BR pair appeared in this matched sample. The [`simulation_queue_event_apply`](../../tu/networkinglibxbox/simulation_world.cpp#L2342) timestamp includes simulation scheduling. It cannot isolate wire jitter, batching or retries.

For each one-count deficit, omit one candidate client launch at a time and minimise the range of host minus client tick offsets, then the sum of successive absolute offset changes. Both BR candidates and the carbine candidate preceded a local death marker by four ticks, the sniper by six. All spent a round. One BR alignment still spanned 77 ticks, so its identity is particularly uncertain. This is a screening result only. A death marker records the first absent unit. There is no common shot ID, exact send time or early rejection reason.

## Packet loss and client refusals

Across all beta.14 diagnostic launches, take the page with the highest sequence for each launch. The counters recorded **621 packet losses** across eight launches, **147 reorder observations** across two, and **220 late delivery events** across seven. They include other channels and matches. They have no common packet denominator here.

- [`retire_packet`](../../tu/networkinglibxbox/network_connection.cpp#L185) can declare an outgoing packet lost on timeout or when later acknowledgements are far enough ahead. A [pending event can retry](multiplayer-network.md#delivery-and-acknowledgement). The archive lacks per-event resend and expiry counts.
- [`PM_PACKET_REORDERS`](../../tu/networkinglibxbox/network_connection.cpp#L107) counts a negative sequence delta before the discard check. [`_network_packet_event_delivered_late`](../../tu/networkinglibxbox/network_connection.cpp#L196) can mean a previously acknowledged packet reached its turn to retire. These categories can overlap with other symptoms. Do not count them as additional lost packets.
- Among the 38 client recordings, 3,015 [peer samples](../../tu/networkinglibxbox/simulation_netstats.cpp) taken about every five seconds had median smoothed round-trip latency 110 ms and 95th percentile 310 ms. The corresponding deviation values were 5 and 14 ms. Twelve samples across nine recordings showed nonzero [rolling loss](../../tu/networkinglibxbox/network_observer.cpp). That is a snapshot frequency, not a packet loss percentage. Sampling can miss short bursts.

The 727 refusals counted in five launches left 497 distinct diagnostic rows after deduplication by launch and sequence. We linked 476 to six client recordings, leaving 21 unattributed. **427 of the 476 came from three clients in one match** with no linked host. Their median pings were 138, 297 and 313 ms. A separate three-client match with medians of 136.5, 288 and 319.5 ms had no linked refusal rows. Only one linked refusal appeared across the three matches with both sides. Similar ping alone does not explain the concentration. The recorder for [`PD_REPLICATION`](../../port/sdk/runtime/diagnostics.c#L347) can coalesce these events. A client refusing to replay a shot says nothing definitive about whether the host accepted the shooter's original report. The rows lack shooter and weapon identifiers.

## Earlier weapon observations

The earlier snapshot below covers 666 shared recordings from 1.0.0-beta.12 through beta.14, including 110 host and 38 client recordings on beta.14. The two snapshots overlap. Counts describe observations, not unique players or all matches.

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

For 14,506 beta.14 host-local nonforced BR fire records, 14,483 matched a queue on the next tick. Of the 23 gaps, one recording reported drops. Of the other **22 gaps across 18 recordings**, 11 had a recorded death one tick later, seven had a death two ticks later and four ended at the final player sample with the recording footer by the next tick. No matching queue appeared within five ticks. In all seven cases with a comparable next player sample, one round had left the magazine. A death flag can [stop a queued shot](multiplayer-network.md#switches-and-respawn). The recordings do not identify the exact exit. Every no-drop gap in this host-local sample was near death or a recording boundary. These attempts use the local queue and do not traverse the network.

## Ammo, movement and scores

- **Ammo.** All 5,809 comparable beta.14 client BR launches spent one round by the next tick. One lacked a comparable sample. For a stricter check, require three launches two ticks apart, three rounds spent, no more BR launches for 35 ticks, contiguous on-foot samples, unchanged weapon definition, slot and reserve. None of 407 beta.14 bursts across 27 client recordings changed loaded count again through tick +35. Beta.13 had zero changes in 201 bursts. Beta.12 had two one-round increases at +31 in 270 bursts, both in one recording. That timing fits [prediction expiry](multiplayer-network.md#when-ammo-changes). The host decision is unknown.
- **Movement.** For remote beta.14 BR launches with a unique matching queue and launch at that tick and slot, screen complete human shot records for a visible enemy near the sights (encoded error at most 10). When relative lateral speed was at least 0.5 world units/s, 41 of 66 credited that enemy. There were no comparable zero-speed samples. A visible chest near the sights does not guarantee a hit. No movement penalty can be inferred.
- **Switches and duplicates.** The records lack a shared per-shot identity across machines. They cannot prove that a repeated event displaced a round or charged a replacement weapon.
- **Scoreboard.** Across the three builds, no retained score observations could be paired on both sides under an uninterrupted participant marker for the same distributed match. The score event reports a winner and score, without the per-player row history needed to detect stale assists or finalisation.

**Next capture.** In a paired match, correlate each fire report with the sender’s view and packet sequence, transmission attempt, acknowledgement or expiry, receiver decode time, simulation tick of application and rejection reason. Include the client observing another player’s shot. That would separate time spent in transit from time waiting for the next simulation tick and distinguish a lost report from a client playback refusal.
