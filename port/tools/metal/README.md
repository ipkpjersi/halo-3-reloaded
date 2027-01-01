# Native Metal renderer checks

These checks cover the vertex and render-pass optimisations adapted from
[carrapido’s Metal branch](https://github.com/carrapido/halo-3/tree/c4c94ada8ed4b6e26a83068c41723109197b84d8).
Reloaded uses the version 3 pack, ABI 5 and safe shader maths by default.

## Run the tests

On an Apple silicon Mac with Metal 3 and the Apple command line tools, run these from the repository root.

```sh
bash port/build/macos/build.sh --check-metal 1
bash port/tools/metal/test_optimizations.sh
```

The second command uses a temporary cache. It checks recovery from interrupted cache writes and both forms of
SPIRV-Cross vertex reads. It then compares the bytes produced by ordinary colour copies and gamma conversions
with the corresponding in-pass loads on the GPU, with and without tracing. It also checks that aliases,
partial attachments and half-float targets stay on the existing path.

For the vertex GPU test on macOS 15 or newer, pass the directory of loose `h3_module_*.metal` sources generated
by `shaders.py --msl-only` from the matching local Metal pack.

```sh
bash port/tools/metal/test_optimizations.sh /path/to/loose-msl
```

It compares the vertex output of the generic shader with specialised and native-input variants for random
layouts and short streams. Keep generated files outside the repository.

## Compare rendering paths

Set these variables before launching the game. Change one at a time and use the same scene and resolution.
Give the first run time to compile. Compare cold starts separately from warmed runs.

| Variable | Effect |
| --- | --- |
| `HALO3_METAL_VERTEX_FETCH=generic` | Use translated vertex reads. Set `fixed` for specialised constants only, or `native` for the default that also uses hardware vertex input when the draw fits. |
| `HALO3_METAL_SINGLE_TILE=0` | Restore the four-tile menu path. |
| `HALO3_METAL_RESOLVE_HANDOFF=0` | Copy resolved images instead of exchanging compatible backings. |
| `HALO3_METAL_COLOR_LOAD=0` | Restore or convert a target before its pass. |
| `HALO3_METAL_STATS=1` | Include native, fixed and generic draw counts in periodic renderer logs. |
| `HALO3_METAL_PASS_TRACE=120` | Record GPU timings every 120th frame on devices with stage counters. A value of 1 also selects 120. Other positive values set the period. Leave unset for ordinary runs. |
| `HALO3_METAL_CACHE_DIR` | Choose a separate cache directory for testing. Each maths mode has its own pipeline files. |

A generic draw during background compilation is expected. Verify the menu, translucent effects, water,
split-screen views and antialiasing in game as well. Offscreen tests cover individual rendering operations.
