# Desktop engine checks

## Offline checks

The [desktop regression workflow](../../../.github/workflows/beta-regression.yml) runs the engine fixtures on Windows and the POSIX read queue on Linux. The Windows CMake step generates compiler flags. None of the fixtures needs a game installation.

| Check | Evidence |
| --- | --- |
| [Voice memory](native_audio.py) | The SDK creates one voice at a time. The test counts private and game allocations, exercises five allocation failures, releases each voice and checks PCM output. The pool total is a model based on the default channel counts. |
| [Streaming](native_streaming.c) and [POSIX queue](map_stream_queue.c) | Controlled completions and cancellation cover ownership, short reads and late results. Actual disk latency needs a separate measurement. |
| [Cache ownership](cache_ownership.py) | Selected engine methods run against synthetic resources and shutdown callbacks. |
| [Compatibility](platform_compatibility.py) | Saved variants, session envelopes and film layouts are checked offline. |
| [Determinism](determinism/README.md) | Synthetic observer traces catch missing updates and field differences. The round test checks eight fields for 2,101 ticks. Full simulation needs independent playback captures. |

## Live verification on a stable machine

Use a disposable offline profile with its own data directory. Keep saves, recordings and reports outside source control. Record the build, OS, GPU and driver, resolution, renderer, frame cap, sync mode, map, route and cache state with each result. Use the same hardware and settings for each comparison.

### Checkpoint and exit

1. Save at a known campaign checkpoint on the earlier build and exit. Keep an untouched copy of that test save.
2. Resume it on the candidate, play to the next checkpoint, revert once, return to the menu and quit. Verify the process exits normally and the new checkpoint can be reopened. Repeat with a save made by the candidate as a control.
3. Check menu, window and Guide exit separately while idle, loading and saving. Log exit status and any hang or exception. After an interrupted save, check whether the last complete checkpoint still opens.
4. Set **Settings > Network > Campaign Netcode (Beta)** to **Predicted**. Host a network campaign lobby alone, start a Legendary mission and let AI spawn after the first checkpoint. Choose **Save and Quit** before the next checkpoint. Verify the game returns to the menu and Resume loads the saved checkpoint. Restart the game and Resume again: use a checkpoint a few minutes in, because one from the start of a mission can pass by luck. Then change the netcode and Resume the same save. Repeat with **Lockstep (Original)**.

### Loading, frame timing and memory

Use [Game Diagnostics](../TELEMETRY.md) in Local mode on the test profile. Keep each launch separate and save its completed report before restarting. Decode the report from the repository root with `python -B port/tools/game_diagnostics.py <report.h3d> --session`.

* Compare Native Streaming off and on with a restart after each change. Alternate the order and separate first visits from repeat loads. Time the same action from confirming the mission to the first controllable frame. The `LOAD` event times a single read. Summing overlapping reads cannot give the load time.
* Compare a fixed route on both builds. Report the number of presentations, `frame_us` percentile upper bounds and `FRAME_WORST_US`. The histogram covers the launch, including menus. For gameplay-only numbers use a time-bounded presentation trace. Record missing samples and keep startup stalls separate.
* Sample private committed bytes and working set for the game process at the menu, after the map settles and after returning to the menu. Repeat the transition to check for growth. Record peak usage separately. `hardware.min_available_mb` describes the whole machine.

### Playback

Follow the [capture procedure](determinism/README.md) with a compatible local film. Compare two independent reference captures first, then compare the candidate against the reference. Report the first differing tick and field, the number of updates applied and each exit status. A failed or truncated capture cannot establish equivalence.
