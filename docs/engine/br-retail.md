# What the Xbox 360 did with a BR burst

[PC investigation](br-trace.md) · [Match observations](multiplayer-network-telemetry.md) · [Disc-era replay](../../port/tools/tests/br_retail.py) · [Xbox instruction checks](../../port/tools/tests/br_retail_check.py)

**Both the remote spread mechanism and the last-shot death check were present on the 2007 disc.** The same decisions appear in Title Update 2. One relevant PC change is on the host's own burst. Reloaded skips an extra spread increment that the Xbox receiver applied. Giving remote reports the local burst's growing spread would change the tested retail behaviour.

## What was checked directly

I checked the PowerPC instructions in existing virtual images of 11855 (2007 disc) and 12070 (Title Update 2). The [metadata note](../../metadata/tu2-unplaced/README.md) distinguishes these layouts. The comparison used the disc addresses from repository history and the TU2 addresses in the current source. The build strings and relative call targets matched. Across 13 selected ranges, 277 instruction words were identical and nine relative calls resolved to their corresponding functions in each build. The test checks 18 call targets per build including the surrounding tick. It does not compare every instruction in the game.

| Decision | Disc RVA | TU2 RVA | Result |
| --- | --- | --- | --- |
| Build movement fire bits | `3d498c` | `3ed64c` | Trigger type 0 skips the branches that set fire. The BR can report each round independently. |
| Update local weapon | `100684` | `11054c` | A firing update calls the spread increment. The idle branch subtracts decay from the same field. |
| Commit magazine debit | `34d6a8` | `363580` | The inventory weapon stores the reduced count during barrel fire. |
| Defer creation | `34eda8` | `364c80` | For barrel type 2 the ordinary host pass generates a report and clears creation. |
| Send to local queue | `3aae60` | `3c1270` | The marked host event goes to the simulation queue. |
| Validate shooter | `438ef0` | `44fde8` | For a unit inventory event, bit 2 at unit offset `0x114` branches to the common return before equipment and launch. |
| Handle host's own report | `4391cc` | `4500c4` | The host-live branch bypasses the second ammo commit, then rejoins the successful path. |
| Handle a remote report | `439240` | `450138` | After readiness, call barrel fire directly and select recovery or a delay. |
| Add spread and dispatch | `43934c`, `439374` | `450244`, `45026c` | Both successful paths call the spread increment before forced dispatch. |
| Calculate cone | `34f964` | `36583c` | Read the barrel's error fraction for interpolation before drawing a direction. |

These are relative virtual addresses in hexadecimal. The meaning of the fields comes from the reconstructed source and installed disc definitions. The receiver's death branch and call targets are checked directly by the script. The rest of the selected instruction ranges were inspected and compared between builds. Identical instructions alone cannot establish identical live sessions, map definitions or scheduling.

## How much spread that produces

The [offline burst test](../../port/tools/tests/br_retail.cpp) ran ten selected reconstructed function bodies from commit `85cd9119`, before the PC spread change. The surrounding helpers and fixtures are from the current tree. The test used the installed BR, a fresh magazine, a single press, fixed aim, no impact redirect, 30 simulation ticks/s, rounds at ticks 0, 2 and 4, and host-local application before the next weapon update. Remote reports have two idle weapon updates between them. These are **maximum cone angles in the replay**, not measured Xbox impacts.

| Whose shot, where calculated | Round 1 | Round 2 | Round 3 |
| --- | ---: | ---: | ---: |
| Disc-era firing client's prediction | 0.20833° | 0.32500° | 0.44167° |
| Disc-era host firing its own BR | 0.26667° | 0.44167° | 0.50000° |
| Disc-era host processing remote BR | 0.20833° | 0.20833° | 0.20833° |
| Reloaded host firing its own BR | 0.20833° | 0.32500° | 0.44167° |
| Reloaded host processing remote BR | 0.20833° | 0.20833° | 0.20833° |

For the firing client the error grows by 1/6 per firing tick. Retail host-local fire takes another increment per accepted event, reaching the cap on round three. The PC multiplayer guard [barrel_already_updated](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1556) introduced in `000f2dad` suppresses that extra increment. For remote reports a single idle update can clear the previous 1/6 since decay is twice as fast as growth. Close-range reported contacts can [redirect the actual shot](br-trace.md#a-different-direction-can-look-like-a-blank). No advantage or hit-rate estimate follows from these limits alone.

**Bungie's published figures differ.** The [20 June 2008 Weekly Update](https://halo.bungie.org/bwu/index.html?item=182) explains individual round messages, close impacts versus longer-range aim reconstruction, and progressively wider spread. It gives 0.15° for the first bullet and 0.38° for the third. Applying the installed curve to the firing client's fraction immediately *before* each firing tick's increment gives 0.15000°, 0.26667° and 0.38333°. That numerical agreement is one possible explanation. The article does not document the sampling phase or separate the host's own queue from remote events. The code reads the fraction at creation. A paired original-console trace would be needed to settle the observed angles by role.

## Last shots near death

For a host firing an inventory BR, the tick builds and applies its update before object movement and post-update dispatch. The ordinary pass spends ammo and schedules the event. At application the Xbox receiver checks [damage_flags](../../tu/networkinglibxbox/simulation_game_weapons.cpp#L1403) before it can call forced dispatch. The code does not restore the spent round at this exit. A remote event reaches that check before its host-side debit.

| Replayed host shot from 36 rounds | Remaining | Allocation attempts | Launches |
| --- | ---: | ---: | ---: |
| No damage | 35 | 1 | 1 |
| 139 damage before application, 1 body left | 35 | 1 | 1 |
| 140 damage before application, body depleted | 35 | 0 | 0 |
| Same lethal damage after application | 35 | 1 | 1 |

The fixture transfers the damage flags from a 40-shield, 100-body test into the original receiver at the selected phase. It establishes that the death check can suppress an already committed shot. It does not show that an airborne projectile vanishes when its owner dies or that all near-death gaps took this branch. The [beta.14 observations](multiplayer-network-telemetry.md#missing-shots-and-deaths) lack an exact exit reason. Changing the check to allow more trades would alter a retail rule.

## Repeat the checks

Run from the repository root with Python, clang++, the original Git history and local maps. For the optional second command, supply existing virtual images indexed by RVA in disc then TU2 order.

```powershell
python -B port/tools/tests/br_retail.py "$env:LOCALAPPDATA/halo3/disc/maps"
python -B port/tools/tests/br_retail_check.py $discImage $tu2Image
```

The replay's `loss` rows use the [same cases and columns](br-trace.md#when-ammo-leaves-and-no-projectile-launches) as the PC test. The PC queue telemetry column is always zero for the historical receiver. The test checks dispatch separately. Neither check runs an Xbox session. No private image or extracted game data is part of the tests.
