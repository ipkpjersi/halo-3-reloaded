# Game diagnostics and the operator archive

## What is collected

Game Diagnostics is independent of Bot Training Telemetry. Both controls are in Settings > Privacy.

| Game Diagnostics | Behaviour |
| --- | --- |
| Off (stable default) | No numeric recorder or diagnostic upload. A change away from Share revokes future sends and clears its pending queue. |
| Local | Numeric events and incident history in the game's private data directory. No diagnostic upload. |
| Share (beta default) | Local recording plus authenticated HTTPS reports to a compatible service while signed in. May link to a separately enabled Full Recording. |

The INI entry is `[network] diagnostics`. Its default, `auto`, means Share when the release version contains `-beta.` and Off otherwise. The environment override is `HALO3_DIAGNOSTICS=auto|off|local|share`. Restart to enable a new mode. A request already sent to the service cannot be recalled by turning off sharing. The diagnostic page is numeric. It excludes text input, chat, voice contents, raw packets, paths, account identifiers and persistent hardware identifiers. It includes gameplay inputs, motion, timings, hardware model and driver numbers, error codes and relative addresses within the executable. Treat these reports as private. A random launch key groups snapshots. An identifier derived from a game's nonce and map pairs participants. Neither is a player count.

Bot Training Telemetry has its own Off, Match Summary (stable default) and Full Recording (beta default) choices, also stored as `auto` until the player picks one. Summary and Full are linked to a server-side player hash. Full includes gameplay, input, movement, bot decision, projectile and timing data. A host can observe participants in that match, including other human shooters. An observer need not be the shooter. The server still applies its original client/build and skill metadata. Never publish raw recordings or player hashes. The private offline trainer is a separate development mode.

Sharing both streams enables a random per-recording key for exact joins. A recording marker repeats every 120 simulation ticks. A gap or map change ends the evidence window until another matching marker arrives. If a pending diagnostic cannot be removed during revocation, a subsequent Share launch must clear the old queue before it can start uploading. Local diagnostics can link to private trainer files only when public recording is off. Missing keys are never inferred from a player's identity, the map or a nearby timestamp. No historical link can be generated from older recordings.

## Reading the evidence

Use Python 3.11 or newer. The examples assume the working directory contains the scripts. The archive directory contains copies of the operator tools. Review is offline.

```powershell
python -B telemetry_audit.py D:\data\halo3-telemetry
python -B telemetry_review.py D:\data\halo3-telemetry --build 1.0.0-beta.11 --cache
python -B game_diagnostics.py D:\data\halo3-telemetry
python -B game_diagnostics.py active.h3d --session
python -B game_diagnostics.py active.h3d --coverage
python -B game_diagnostics.py report.h3d.gz --recording match.rec.gz
python -B game_diagnostics.py report.h3d.gz --export incident.json
python -B game_diagnostics.py incident.json --replay
python -B bot_reconstruction.py match.rec.gz --slot 4 --tick 2500 --trajectory
python -B hit_evidence.py match.rec.gz --details
python -B incident_clip.py match.rec.gz 2500 clip.rec.gz --radius 150
```

In a `--session` report, `analysis.teleports` links each recorded teleport to the next 20 seconds of complete movement samples for that player and unit. `preceding_sequences` points to the latest script, trigger volume, checkpoint and encounter events in the previous second. Sequence numbers refer to the retained timeline. A gap, map change, restore, death, respawn or another reposition ends the association.

The `ms` field is the teleport time since launch. Other times are milliseconds after that event. Initial still samples have the same rounded position and zero recorded velocity. Compare the first recorded movement input with the first lower height. Missing fields mean the event was not observed. Sparse samples cannot prove that a player was airborne, that motion stopped between samples or that input caused the descent.

- `telemetry_audit.py` checks receipts, missing files, gzip integrity, chunk order and sidecar metadata. It performs a streaming inventory. A nonzero exit warrants investigation. `--baseline` is only for an independently verified pre-ledger import.
- `telemetry_review.py` checks file digests, decodes legacy recordings, groups by build and separates authoritative and client observations. It includes summary movement counts, shot denominators, graph coverage, matching pages and omissions. The optional local SQLite cache holds derived counts and metadata indexed by content digest. A cache hit requires verifying the original bytes again. The operator can discard this cache without losing source data. A missing diagnostic page or detailed chunk means unknown coverage.
- Use an ID in `case_examples` with `telemetry_review.py <archive> --extract <id> --out <new-folder>`. Override the representative tick with `--tick`. Run `telemetry_review.py <new-folder> --check-case` to verify the compressed clip and repeat the recorded analysis. Keep derived files outside the archive. Use `--check-case --details` for linked decisions, shots and movements. A new case carries its own compressed numeric context, with up to 16,384 deduplicated rows closest to the incident. Extraction checks overlapping observations for agreement. Replay checks the clip, context and regenerated analysis. Older cases can verify only the clip. Zero context rows means there was no proven link in that interval. The shot example based on a visible chest within one degree of the sights is a screening rule. It cannot establish a collision, damage or a registration fault.
- `game_diagnostics.py --coverage` groups reports by build, platform and consent mode. For each area, `retained` lists event types with at least one row. `counter_only` lists those counted without a surviving row. `unseen` lists supplied types with no evidence. `unsupported` lists types missing from the writer schema. Calls include coalesced activity. Rows count unique sequences, even across overlapping pages. A supplied counter can be zero. These are measures of evidence availability, and cannot establish that a feature works.
- `game_diagnostics.py` accepts a page, a diagnostics directory or the archive root. Run the review first to get group names. Pass `--baseline <version/build/platform> --current <version/build/platform>` for a same-platform comparison. Only non-active launches enter the comparison. It uses Wilson intervals, requires 30 final reports per group and reports an association only for non-overlapping intervals. Check exposure time, build, diagnostic mode, hardware, case mix, gaps and selection before interpreting a change. A session can span several matches.
- For one page, use `--symbols <file> --symbol-version <exact-version-string>`. Use a matching Windows LLD map or the `nm -n` text listing from the unstripped Linux or macOS executable. With a listing, specify `--image-base` using the linked address of the first ELF load segment or Mach-O `__TEXT` in the matching architecture. Preserve these files per build. The version check alone cannot identify symbols from a different build with the same release string. A preceding symbol or stack scan is a lead, especially for an external crash. Reports exclude foreign module addresses, raw memory and dumps.
- `--export` saves a pinned incident window, or up to 964 recent records if no incident is pinned. `--replay` reruns the observer and compares against the expected finding. This tests interpretation of the recorded sequence. The initial world, full server state, GPU and unobserved events cannot be reconstructed from a diagnostic page.

## Scope and evidence quality

`diagnostic_schema.py` is the field dictionary. Sequence order is per launch. Tick numbers are simulation ticks and reset on world changes. Wall times are milliseconds since recording began, except explicitly named microsecond measurements. A capture from an accelerated headless test is unsuitable for player performance comparisons.

| Area | Evidence and interpretation |
| --- | --- |
| Results and statistics | Round, mode, score, winner, spawns and deaths. Final score events require the round to finish. |
| Bot navigation | Route, cursor, topology, crossings and failure reasons. The Full host recording adds a graph and directed edits. |
| Bot combat | Subject, report source and age, combat state, trigger and focus reasons. |
| Bot decisions | Chosen and highest-ranked alternatives, base and adjusted scores, interruptions and commitments. The compact page samples decisions. |
| Bot personality and teamwork | Temperament, role, advice, support and contribution to candidate scores. |
| Hit registration | Human host shot identifiers link firing, damage credit and resolution, even within one burst. Projectiles, collision candidates and vitality changes for precision weapons require the Full evidence chunk. |
| Player movement | Position, velocity, requested stick, movement traits, jump requests, takeoff, landing and teleport. Sampled remote movement can be less frequent than local movement. |
| Weapons | Firing, barrel, spread, zoom, targeting, weapon pickup approval masks and replication status. Approval does not guarantee pickup. |
| Objectives and game modes | Mode, scoring, interaction attempts, bot task and objective weights. |
| Vehicles | Boarding and exit requests, seat, suspension, friction points, impacts and gravity support. |
| Physics | Contacts, friction, normal, moving support, impulses and collision outcomes. |
| Networking and replication | Latency, jitter, loss, packet order, update age, correction size, warp, input arrival, relay use, migration and disconnect. Time between local updates is not a one-way network transit time. |
| Matchmaking and sessions | Search, join, invite, sign-in, connection state, HTTP status and teardown. |
| Campaign and co-op | Mission, volume state transitions, squads, scripts, checkpoint, save/restore and update verification. Input checks and sampled world comparisons are separate. |
| Rendering | Backend, graphics settings, present result, allocation and device failures, pipeline stalls and pass timings when supported. A missing GPU timing is not a zero-cost pass. |
| Frame pacing | Inter-present histogram, exact worst duration, tick gaps, streaming and startup or first-tick phases. Percentile labels give histogram upper bounds. |
| Audio and voice | Open, device loss and recovery, underruns and packet counts. No sound samples or user speech. |
| Controller and KBM | Poll, submit and present delays, input rejection, settings conflicts, device state, response and aim-assist changes. Submit to present is not input-to-photon latency. |
| UI and menus | Screen IDs, window and settings transitions. |
| Saves and progression | Storage operations, byte counts, restore status and achievement decisions. |
| Stability | Fault, watchdog, explicit exit, ordinary return, interrupted process and recovery. Interrupted alone is not a crash diagnosis. |
| Hardware | Platform, architecture, memory headroom, GPU family, available driver ID and display settings. |
| Collection | Eligibility, retained sequences, observed versus coalesced events, drops, retries, status, overflow, sampled recorder cost and archive receipts. |

`COOP` stage 4 records fingerprints of the map a machine loaded: its header, then its tag data, then the map ID. The game hashes the bytes it loaded and refuses a map that fails its signature, unless modded maps are allowed, so equal data fingerprints mean equal tag data. They do not cover geometry, sound and other resources read later. Two machines in one Lockstep match with different data fingerprints were not playing the same map. A difference in the header alone can come from another release of the same map. Stage 5 is recorded by the host: the peer slot and channel of the first machine that reported being out of sync. Stage 6 records how many machines the match started with. Each of these follows a match marker, and stages 4 and 6 are repeated when a machine finds itself out of sync, when the host is told of it, and when the game ends for it (abort reason 7). The review lists them per match under `machines`, with the platform and version from each report. `machines_missing` names matches where fewer machines shared a report than played.

`VERIFY` flags 1, 2 and 4 indicate differences in update, game time and random state. Bit 8 identifies the authority. For synchronous sessions only, bit 16 labels a sampled motion digest and bit 32 labels position and vitality. These digests include units, items, projectiles, crates and devices, sampled at the pre-update check. They are order-independent, quantised and collision-prone. They do not cover AI memory, scripts or every physics variable. Only compare participants with a retained match marker and matching update. An unmatched update is unknown. A sampled difference does not trigger a simulation change.

### Lockstep update rejection

With game diagnostics enabled, look in the local game log for `lockstep update rejected`. The line records the expected and received update numbers, world state, queue reset value and queued count. The receiving machine reports the first rejection before the failure flag is set. A peer that only hears about the failure may have no such line.

| Reason | What the receiver observed |
| --- | --- |
| `gamestate-write` | A synchronous game state write was in progress. |
| `update-number` | The incoming sequence differed from the expected update. This alone cannot establish packet loss. |
| `queue-insert` | The server update could not be queued. The engine takes its fatal error path. |
| `inactive-world` | The world was inactive and immediate updates were disabled. |

These checks precede simulation of the received update. Use `VERIFY` to investigate divergence after an update was accepted.

## Retention and transport

An H3DX v1 report has a 32 KiB base page. It holds the header, 96 metrics, 32 histogram counters, 708 recent events, one latest example per type, a 128-event incident window, observed counts and per-weapon totals. The incident window covers up to 80 preceding and 47 subsequent events. A higher-priority incident can replace an earlier one. Coalescing and replacement counters make this visible.

There are 10,620 additional local history slots. The mapped launch file is 372,608 bytes. A shared upload appends only older events outside the base ring that have not been acknowledged, in ascending sequence order. The wire form is gzip with a 416 KiB limit. Older 32 KiB pages remain readable. A full ring evicts its oldest records. The review unions retained sequences across snapshots, counts gaps and uses cumulative counters once per launch. The recorder does not guarantee one sample per tick. A skipped sample, a repeated trigger query and a missing sequence have different meanings.

Within the retained range, each live snapshot acknowledges only the events before the first missing sequence. A writer still filling a row can publish it for a later transfer. A row that ages out of both buffers before a successful transfer can still be lost. Frame intervals saturate at 2,147,483,647 microseconds. Longer input delays are unknown.

The Live worker polls at most once every 65 seconds. A new snapshot becomes eligible after 30 seconds, after five minutes since the last one, under ring pressure or following a pinned incident. A previous process's last report, including an early crash or interrupted launch, is recovered on a subsequent launch with Share still enabled. Four prior reports can queue locally. The newest overflow stays local. An offline machine may never send its last report. Refused reports do not block every live snapshot. The worker checks consent, sign-in generation, TLS and the service's acknowledgement of the uncompressed bytes. The older summary and BREC endpoints retry explicit 429 or 503 refusals twice at most, with one deferred buffer per category. A lost legacy response is ambiguous.

The service authenticates `POST /xlive/v1/diagnostics` without putting the account in a diagnostic filename. The spool is content-addressed by SHA-256 of the uncompressed page and optional history. The service validates sizes, consent, versions, indices, duplicate event agreement and history order. Diagnostics may use at most half of the total configured telemetry limit (2 GiB by default, up to 65,536 files), and no report is accepted while the disk has less than 1 GiB free. Invalid or nonpositive size settings use the bounded default. Full queues refuse new uploads. No accepted report in this server version is retired for disk pressure. Deployment of the compatible client and server is needed for new field reports. Earlier servers can have different retention behaviour.

## Full match recording limits

The existing playback chunk layout remains compatible. Each recording may append a precision and timing chunk (384 KiB for fire and 112 KiB for the timeline) and a separate bot graph chunk of up to 512 KiB. The uploader preserves the original recording in preference to extra detail. When compression exceeds 1,500,000 bytes the graph is omitted first, then the evidence chunk. The client reads up to 6 MiB uncompressed. The service and readers also enforce size limits. The writer stops on a failed base write and excludes the incomplete recording from upload. An intact base survives a failed optional write. Capture stages 9 to 12 record buffer exhaustion, the 64-file share limit, storage failure and failed optional writes respectively. Stage 13 identifies an invalid chunk on read. The explicit local trainer keeps its original files. The server validates the entire chain and stages both the compressed recording and its metadata before publishing the pair. New metadata includes a chunk count and SHA-256 of the uncompressed stream. The archive audit checks both and keeps support for earlier recordings.

Event 11 describes about five seconds of runtime. Timing gaps refer to CPU simulation updates. Negative connection readings indicate unknown values. Event 12 samples bot state about every 150 ticks on the host. Event 13 captures selected incidents at most once per slot per 30 ticks. Events 14 to 18 describe a directed graph, special crossings, changes and scored choices. Event 19 is the optional random recording key. A snapshot pins the first captured navigation failure, falling back to the final graph if necessary. The history retains up to 1,280 significant decisions with up to 13 candidates and 192 link edits. Choices before the snapshot do not establish the topology at their own tick. A path search counts edges. It does not simulate collision or per-player reach.

The baseline recording contains local samples when the recording character is alive and world observations about every third tick. The trajectory reader breaks on absent samples and never fills a death or unknown interval. It compares the selected route with positions and matches traversal starts to landings only in a contiguous, linked recording window. The full graph is retained as one unit in an extracted clip. Do not interpret a player-credit count as projectile accuracy. Bit 128 in new shot state marks an observation that closed before its full window.

The default minimum bot telemetry duration is 90 seconds. An explicit `HALO3_BOT_TELEMETRY_MIN_SEC` between 60 and 600 overrides it. Summary eligibility also checks player count and alive time. The separate diagnostic page can retain a short match without making it eligible for a Full upload.

## Operator handoff

The operator's Windows task runs at sign-in and every 15 minutes with the interactive user. `telemetry_collect.py` needs the matching `telemetry_sender.py` beside it, the existing SSH key, a pinned host and the service-account permission. It installs no listener. The archive lives at `D:\data\halo3-telemetry`. See `collection.log` and the task result. A manual run uses `python -B telemetry_collect.py --archive <existing-private-directory> --host <SSH-destination>`.

The sender serialises transfers, rotates legacy summary logs, accepts new immutable summaries and drains completed recording pairs and diagnostics. Fresh sidecars settle for ten seconds. It waits an hour for an unpaired recording or metadata file. The collector stages batches, flushes the local files, requests write-through moves on Windows, rereads SHA-256 at the final paths and verifies a durable receipt before acknowledging. The sender rechecks the source hashes, unlinks acknowledged files, syncs their directories and returns removal and backlog counts. A lost acknowledgement leaves a safe retry. A conflict, damaged receipt, insufficient space or unverifiable transfer stops the batch. Previously verified files can be received again. New or incomplete files can remain until a later run.

The operator archive is the working copy. The collector also removes sets that have been reviewed and replaced, as described below. Preserve its receipts and protect local access and backups. The collector reserves 5 GiB locally and rotates its status log at 1 MiB. Its remit is the telemetry spool. Separate service records, player accounts, logs and existing backups are outside that scope. A zero backlog is a point-in-time observation.

## Removing replaced data

The archive holds two sets for the beta releases and two for the stable releases: the newest one, and the one before it to compare with. A set is everything one version sent. A version with fewer than 20 recordings stays but does not count as one of the two.

```powershell
python -B telemetry_retire.py D:\data\halo3-telemetry
python -B telemetry_retire.py D:\data\halo3-telemetry --reviewed 1.0.0-beta.12 --note "what was found, and what was changed"
python -B telemetry_retire.py D:\data\halo3-telemetry --apply
```

1. Review the newest set against the one before it, and make the changes it calls for.
2. Mark the version with `--reviewed`. This covers every release before it on the same channel. `review` in the list means old, but not marked yet.
3. The next collection removes marked sets that are no longer one of the two. `--apply` does it at once. Data that arrives late from a removed version goes the same way.

The totals of each removed set stay in `history/<version>.json`, without player hashes, and the notes in `history/reviewed.json`. Recordings, summaries, diagnostics and their receipts are deleted, not moved. Development builds and versions without a recording go once they are older than the oldest beta set kept. An interrupted removal is completed by the next run.

## Reproducible checks

From the repository root, run the following serially.

```powershell
python -B port/tools/tests/game_diagnostics.py --server
python -B port/tools/tests/telemetry_collect.py
python -B port/tools/tests/telemetry_retire.py
python -B port/tools/tests/hit_evidence.py
python -B port/tools/tests/bot_reconstruction.py
```

The first test runs the native recorder, the production compression and acknowledgement path with a test transport, the authenticated local Node smoke test and an archive round trip. It also passes a linked recording with a shot outcome and 1,280 scored bot choices through the local service. After the verified transfer clears the temporary spool, it reopens the operator archive, joins the numeric report and replays an incident. It checks the event dictionary against producer sites and exercises named fields in each area. Fixture coverage proves that these supplied values survive the tested paths. Measure real event presence, missing intervals, consent selection, delivery and producer accuracy separately.
