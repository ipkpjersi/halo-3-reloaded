# Reading a frame profile

Use **Settings → Display → Performance Profiling**, reproduce the hitch, then choose **Save Last 30 Seconds**. The game writes `performance.txt` locally. Save before the event leaves the window. The clipboard summary and the last-match report serve different purposes.

On Direct3D 11, automatic beta profiling collects whole-frame GPU time. For individual passes, explicitly turn profiling on. If the menu already shows On because of diagnostics, switch it off and back on before recording. For a scripted run, set `HALO3_PERFORMANCE_PROFILING=1` before launch. Each sampled pass needs two driver queries, so measure any speedup again with profiling disabled.

## Find what held up the frame

Join the frame times and **Profiled presents** tables by `age_us` within the same save. Zero marks the newest present. Times are in microseconds. Start with the slow frame and a nearby ordinary frame from the same view.

| Question | Fields to check |
| --- | --- |
| Did the GPU take longer? | Use `gpu_us` for the whole frame. A value of -1 means the result is unavailable, pending or split across submissions. |
| Was the CPU waiting? | Check `gpu_fence_us`, `acquire_us`, `pacing_us` and `command_wait_us`. Compare with `submit_present_us` for time inside submission and presentation. |
| Was the game preparing new content? | Compare `pipeline_us`, `pipeline_events`, `pipeline_wait_us` and `textures_us` on the first and second visits. Pipeline time can include waiting for another thread. |
| Was the view expensive to prepare? | Compare `interpolation_us`, `visibility_us`, `submit_visibility_us` and `view_draw_us`. The last three are inside rendering. |
| Which GPU work changed? | Compare draw and dispatch counts and the sampled render, depth, dispatch, copy and other pass durations. The slowest frames also have individual pass details where available. |

CPU spans are charged when they finish. Threads and nested spans can overlap. GPU results are matched by submission number, even if the CPU has moved on. Only compare sampled pass totals when `sampled_submissions` equals `submissions` and `truncated` is zero. Even then the backend can overlap passes, omit uploads or place a wait inside a later pass. Adding pass times cannot reconstruct the whole frame. A missing sample says nothing about how much work the GPU did.

## Comparing capped and uncapped play

Start each recording from the same checkpoint. Keep the game build, actual renderer, graphics settings, party and input route fixed. Record a capped pass and a separate uncapped pass with VSync off for both. Check the renderer and cap in each saved report. A renderer fallback invalidates that pair.

Use the same simulation tick range for both passes. Each profiled present includes the active cap in FPS (0 for uncapped), the latest simulation tick, allocated objects, actors and active physics bodies, plus a render-thread particle count. Missing observations are -1. Several presents can share a tick. Keep them all when computing frame rates, and check for pauses, checkpoint reverts and differences in scene activity before comparing timings. Report frame-time percentiles and late frames for the capped pass, then throughput and GPU time for the uncapped pass.

## Developer trace

With frame statistics enabled, `HALO3_FRAME_TRACE` sets the minimum frame interval to log in milliseconds. Use zero for all frames. The CPU line starts with `ftrace: frame` and now carries a submission serial. Look for the later `ftrace-gpu: frame` line with the same frame and serial. A split frame uses serial zero. If the GPU result is missing, leave the frame unmeasured. Never pair lines by proximity or a fixed offset.
