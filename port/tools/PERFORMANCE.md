# Reading a performance report

Check **Settings → Display → Performance Profiling** before playing. Beta and dev builds enable it by default when Game Diagnostics is set to Local or Share. Stable builds default to Off. An explicit On or Off overrides the default, even with the overlay hidden. The detailed report stays local until you share the file yourself.

Use **Save Last Match Report** after multiplayer or **Save Last 30 Seconds** for recent frames in any mode. The two files are separate. Only the multiplayer report survives a restart without a manual save. The most recent recorded match can be older than the last game played if recording was off.

## Finding the cause of a slowdown

Start with the worst frame and the busiest CPU sample in the summary. They often happen at different times. For a sustained slowdown, look for several adjacent windows with high CPU use or long GPU times. Compare against a normal stretch on the same map with the same frame cap and settings.

| Question | Where to look | Limits |
| --- | --- | --- |
| What used the CPU? | Stage totals and CPU columns cover the simulation, AI, objects, physics, effects, bots, networking, game audio, mixer, rendering, commands and textures. The host records multiplayer bot decisions under bots. | Some stages nest or run concurrently. Bot decisions can overlap simulation time. Windows thread time advances in coarse increments. Use aggregate CPU time and, where available, cycles for short regions. |
| Was one thread busy? | Anonymous thread table with coverage, mean and peak CPU, observed roles and the busiest thread in each window. | A thread at 100% used one logical processor. The whole game and system percentages use the capacity of all logical processors. Short-lived threads can be missed. The table flags overflow beyond 128 entries. A thread can perform several roles. |
| Was work blocked? | Compare CPU and wall time for render handoff, command queue, GPU fences, image acquisition, frame pacing and observed lock contention. | A long wait can be intentional at the frame cap. Wall time also includes time when the OS did not schedule the thread. These counters cannot identify every lock owner. |
| What was the GPU doing? | Slow-frame lists contain ordered pass timings, draw counts, dimensions, format and submission numbers when Vulkan or Direct3D 12 timestamps are supported. | The report keeps the slowest frame from each of up to five distinct seconds, with up to 500 passes per frame. Passes can overlap. A split submission can have pass timings even when a single frame GPU time is unavailable. Missing submissions and truncation are labelled. |
| Was the hardware limited? | Check clock, temperature, thermal state and limit columns across several windows. | A clock drop alone does not prove throttling. An OS cap, a thermal warning and a driver-reported thermal slowdown are different signals. |
| Was the whole machine busy? | Compare the paired game and system CPU percentages over the same approximate sample window, and compare device GPU activity with the game's measured GPU time. | GPU activity is device-wide or the busiest available engine. The adapter may differ on multi-GPU machines. Other programs are never listed. |
| What changed in the scene? | At a slow frame, check draw requests, submitted vertices and indices, pipeline events, simulation tick, snapshot age, allocated objects, actors, particles and active physics island entities. | Simulation and rendering run asynchronously. Objects, actors and physics come from the latest simulation snapshot. Particles are the sum of counts reported by active particle systems on the render thread. Counts do not imply everything was drawn. |

Direct3D 12 measures work on the graphics list, including rendering, depth copies, compute helpers and the final blit. Its separate upload list and the wait for presentation are outside these timestamps. A depth copy with draws uses a shader. A copy with no draws uses a transfer. The renderer reads results when a frame slot becomes available again. If the larger query heap is unavailable, whole-frame timing still works.

Compare the same camera and settings after the pipeline cache has warmed. Record startup hitches separately. Check frame rates with profiling off too, since extra timestamps can affect GPU scheduling.

### Isolating Direct3D 12 changes

For a developer comparison, use the same save, camera, display settings and GPU for each run. Disable the frame cap and VSync. Warm each configuration separately by repeating the route until pipeline creation settles. Keep the first pass as a separate cold sample.

1. Record the original Direct3D 12 build with its original DXIL pack.
2. Repeat with the updated renderer and the same pack to measure the runtime changes, including image reuse, barriers, clears and memory management.
3. Repeat with the updated renderer and a regenerated DXIL pack. This adds narrower vertex loads, cached 2D texture scales and opaque shader variants. The variants also let the renderer skip restoring the previous image for known full-screen bloom draws.
4. Run Vulkan on the same route as a reference. Compare cutout foliage, moving geometry, shadows, scope edges, water, particles and bright bloom transitions against the original image. Include a non-power-of-two resolution.

Take baseline measurements with Performance Profiling off. Then repeat with it on and use **Save Last 30 Seconds** after each warm pass. Compare GPU times across several windows, then look at the busiest passes and their draw counts. Upload work can fall outside the timed passes.

For a separate diagnostic run, set `HALO3_FRAME_STATS=300`. Check how many floating-point images changed hands, how many needed a copy back and how many bloom draws replaced the entire image. When DXGI supplies a local memory budget, the log also shows usage, retired buffer space and the number of frame rings allocated in GPU upload memory. Zero GPU upload rings is expected on integrated GPUs. Leave frame tracing and resolve dumps off when measuring reuse because they can disable the optimisation.

A handoff can still cost a copy if the next draw needs the previous pixels. If copy-backs track handoffs, use `HALO3_BLOOM_TRACE_FRAME=120` to inspect floating-point draws in a single frame. The log includes the target, snapshot, shader pair, render state, rectangle and overwrite decision. Choose a frame inside gameplay and leave `HALO3_TRACE_FRAME` and resolve dumping off for that frame.

Restart the process for each comparison and change one variable at a time. Use `HALO3_BLOOM_DISCARD=0` to keep the restore before a bloom draw, `HALO3_D3D12_FLOAT_REUSE=0` to disable the floating-point handoff and its bloom shortcut, or `HALO3_D3D12_UPLOAD_VRAM=0` to keep frame uploads in the ordinary upload heap.

The CPU-only checks in `python port/tools/tests/dxil_opaque.py` use Clang and DXC to exercise the memory policy, shader pack selection and generated shaders. They do not measure rendering time or verify the final image.

## Sampling and availability

System readings are collected on a low-priority worker about once per second. A new baseline is needed at match start. Measurements that the platform cannot supply are marked unavailable. A missing GPU timing must never be treated as zero work. The report uses relative times and anonymous game-thread numbers. These additional sections stay local unless you share the report. The separate Game Diagnostics setting controls the existing automatic diagnostics.

- **Windows** uses processor power information, system and thread clocks, and available NVIDIA or Windows graphics driver counters. The CPU limit flag indicates a frequency cap. There is no general CPU temperature reading in this path.
- **Linux** uses process and system counters, CPU0 frequency, package throttle counter changes and available hardware monitors, including AMD GPU readings on supported handhelds. NVIDIA readings require the driver library. A sandbox can hide hardware monitor files.
- **macOS** uses Mach CPU counters, system thermal pressure and available accelerator statistics. Thermal pressure ranges from nominal (0) to critical (3). CPU temperature and live CPU frequency are unavailable through this path.

The timeline starts with approximately one-second windows. Longer matches merge adjacent windows while keeping totals, peaks and the latest available sensor reading in each combined window. Stage totals charge each measured call when it finishes. The rolling frame report includes menus. The multiplayer report freezes at game end or map departure. Save the latter before another recorded match replaces it.

## Verification

The recorder test in `port/tools/tests/performance.c` uses synthetic frames, clocks and sensors. It checks delayed and split GPU results, missing and truncated samples, CPU work versus waits, thread aliases, scene counts, a long match, opt-out and independent exports. For live verification, play a multiplayer match with profiling on and the overlay off. Leave the game, wait more than 30 seconds in the lobby, restart and export the match. Compare the exported bytes with the automatic file. Check that the frame counts and durations reconcile, that the activity is from gameplay, and that the reported sensors are supported by that machine. Repeat with profiling off to check that the extra sections disappear. Measure overhead separately on representative hardware before using profiling runs to judge baseline performance.
