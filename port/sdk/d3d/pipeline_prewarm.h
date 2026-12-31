#ifndef PORT_D3D_PIPELINE_PREWARM_H
#define PORT_D3D_PIPELINE_PREWARM_H

#include "gpu_backend.h"

// The choices the pipeline workers and the drawing thread make (vulkan_device.cpp, "pipeline libraries and their
// prewarm"), apart from the queues themselves so port/tools/tests/pipeline_prewarm.cpp can check them without a GPU.

// Whether creating a pipeline reads a table that the image passes add to. Vulkan keeps its pipeline layouts in one. The
// others make theirs once with the device (or have none), so there a pass must not wait for a compile to end.
static inline bool prewarm_layouts_shared(uint32_t backend_kind)
{
    return backend_kind == k_gpu_backend_vulkan;
}

// What waits for a worker.
struct s_prewarm_pending {
    bool draw_key;     // a saved key a skipped draw asked for (HALO3_PIPELINE_ASYNC)
    bool skipped_draw; // a pipeline with no saved key that a skipped draw needs
    bool key_save;     // the observed keys, to be written
    bool draw_part;    // a shader part a skipped draw needs, or a memexport shader
    bool map_key;      // a saved key made of shaders the loading map registered
    bool map_part;     // a shader part the loading map registered
    bool cache_save;   // the driver's pipeline cache, to be written
    bool optimize;     // a pipeline in use that was only linked fast
    bool other_key;    // the remaining saved keys: other maps', which nothing on screen can use
};

// On the Android emulator, creating a pipeline blocks texture uploads on the
// same host driver. Leave large upload batches alone until the frame presents.
constexpr uint32_t k_emulator_upload_batch = 8;
static inline void prewarm_emulator(s_prewarm_pending &work, bool map_selected, uint32_t uploads)
{
    if (map_selected || uploads >= k_emulator_upload_batch)
        work.other_key = false;
    if (uploads >= k_emulator_upload_batch)
        work.map_key = false;
}

// gfxstream serializes the guest's next Vulkan call behind a slow compile.
// Keep a large map queue moving, then give the lobby a frame between jobs.
constexpr unsigned prewarm_emulator_delay(bool playing, uint32_t remaining)
{
    return playing ? 64u : remaining > 256u ? 6u : 16u;
}

enum e_prewarm_work {
    k_prewarm_idle,
    k_prewarm_draw_key,
    k_prewarm_skipped_draw,
    k_prewarm_key_save,
    k_prewarm_draw_part,
    k_prewarm_map_key,
    k_prewarm_map_part,
    k_prewarm_cache_save,
    k_prewarm_optimize,
    k_prewarm_other_key,
};

// The next work, most urgent first. Other maps' keys come last: there can be thousands, and a draw compiles whatever
// part of its own map is still behind them.
static inline e_prewarm_work prewarm_next(const s_prewarm_pending &p)
{
    return p.draw_key       ? k_prewarm_draw_key
           : p.skipped_draw ? k_prewarm_skipped_draw
           : p.key_save     ? k_prewarm_key_save
           : p.draw_part    ? k_prewarm_draw_part
           : p.map_key      ? k_prewarm_map_key
           : p.map_part     ? k_prewarm_map_part
           : p.cache_save   ? k_prewarm_cache_save
           : p.optimize     ? k_prewarm_optimize
           : p.other_key    ? k_prewarm_other_key
                            : k_prewarm_idle;
}

enum e_xe_replay_status {
    k_xe_replay_queued,
    k_xe_replay_building,
    k_xe_replay_done,
};

// What a draw does about its saved key.
enum e_prewarm_draw {
    k_prewarm_draw_use,   // done: the pipeline (or its failure) is there
    k_prewarm_draw_build, // no worker has it: built on the drawing thread
    k_prewarm_draw_wait,  // a worker is building it
    k_prewarm_draw_skip,  // the draw may be skipped (HALO3_PIPELINE_ASYNC): the workers take the key next
};

// A queued key is never waited for: every worker may be in the middle of another pipeline, and they run at a lower
// priority than the draw that would wait for them.
static inline e_prewarm_draw prewarm_draw(e_xe_replay_status status, bool may_skip)
{
    if (status == k_xe_replay_done)
        return k_prewarm_draw_use;
    if (may_skip)
        return k_prewarm_draw_skip;
    return status == k_xe_replay_queued ? k_prewarm_draw_build : k_prewarm_draw_wait;
}

#endif
