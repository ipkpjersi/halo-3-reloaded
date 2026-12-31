// The order pipeline workers take their work in, and what a draw does about a pipeline that is not ready
// (port/sdk/d3d/pipeline_prewarm.h). No GPU, no threads: a small model of one worker and the drawing thread.
#include "../../sdk/d3d/pipeline_prewarm.h"

#include <cstdio>
#include <vector>

static int failures;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

static void order()
{
    check(prewarm_next({}) == k_prewarm_idle, "a worker with nothing to do waits");
    // every subset of the waiting work: the most urgent of it is taken
    static bool s_prewarm_pending::*const urgency[] = {
        &s_prewarm_pending::draw_key, &s_prewarm_pending::skipped_draw, &s_prewarm_pending::key_save,
        &s_prewarm_pending::draw_part, &s_prewarm_pending::map_key, &s_prewarm_pending::map_part,
        &s_prewarm_pending::cache_save, &s_prewarm_pending::optimize, &s_prewarm_pending::other_key,
    };
    static const e_prewarm_work expected[] = {
        k_prewarm_draw_key, k_prewarm_skipped_draw, k_prewarm_key_save, k_prewarm_draw_part, k_prewarm_map_key,
        k_prewarm_map_part, k_prewarm_cache_save, k_prewarm_optimize, k_prewarm_other_key,
    };
    const unsigned kinds = sizeof(expected) / sizeof(expected[0]);
    for (unsigned mask = 1; mask < (1u << kinds); mask++) {
        s_prewarm_pending pending = {};
        unsigned first = kinds;
        for (unsigned i = kinds; i-- != 0;)
            if ((mask & (1u << i)) != 0)
                pending.*urgency[i] = true, first = i;
        check(prewarm_next(pending) == expected[first], "the most urgent work is taken first");
    }
}

// A map's 1,045 parts and 154 links behind the 1,849 keys of other maps, as in one first run on Vulkan: the map's own
// work must be finished before the first of the others is started, and nothing may be left out.
static void other_maps_last()
{
    unsigned keys = 574, parts = 1045, links = 154, others = 1849, taken = 0;
    const unsigned all = keys + parts + links + others;
    for (;;) {
        s_prewarm_pending pending = {};
        pending.map_key = keys != 0;
        pending.map_part = parts != 0;
        pending.optimize = links != 0;
        pending.other_key = others != 0;
        const e_prewarm_work work = prewarm_next(pending);
        if (work == k_prewarm_idle)
            break;
        if (work == k_prewarm_other_key)
            check(keys == 0 && parts == 0 && links == 0, "other maps' keys wait for the loading map");
        (work == k_prewarm_map_key ? keys : work == k_prewarm_map_part ? parts : work == k_prewarm_optimize ? links : others)--;
        taken++;
    }
    check(taken == all, "every piece of work is done once");
}

static void draws()
{
    check(prewarm_draw(k_xe_replay_done, false) == k_prewarm_draw_use, "a finished pipeline is used");
    check(prewarm_draw(k_xe_replay_done, true) == k_prewarm_draw_use, "a finished pipeline is used, not skipped");
    check(prewarm_draw(k_xe_replay_queued, false) == k_prewarm_draw_build, "a draw does not queue behind the workers");
    check(prewarm_draw(k_xe_replay_building, false) == k_prewarm_draw_wait, "a pipeline is not built twice");
    check(prewarm_draw(k_xe_replay_queued, true) == k_prewarm_draw_skip, "only a skippable draw is skipped");
    check(prewarm_draw(k_xe_replay_building, true) == k_prewarm_draw_skip, "only a skippable draw is skipped");
}

// Draws that each need the next of `count` pipelines (each `ms` to build) while one worker builds them from the front.
// Returns when the last draw has its pipeline; `built` counts every build.
static unsigned first_frame(unsigned count, unsigned ms, bool wait_when_queued, unsigned *built)
{
    std::vector<unsigned> done(count, 0); // when it is ready (0: nobody has started it)
    unsigned draw = 0, worker = 0, head = 0;
    *built = 0;
    const auto worker_until = [&](unsigned now) { // the worker's starts up to `now`
        while (worker <= now) {
            while (head < count && done[head] != 0)
                head++;
            if (head == count)
                return;
            worker += ms;
            done[head] = worker;
            (*built)++;
        }
    };
    for (unsigned i = count; i-- != 0;) { // the draws' order is not the workers'
        worker_until(draw);
        const e_xe_replay_status status = done[i] == 0      ? k_xe_replay_queued
                                          : done[i] <= draw ? k_xe_replay_done
                                                            : k_xe_replay_building;
        const e_prewarm_draw action = prewarm_draw(status, false);
        if (action == k_prewarm_draw_build) {
            if (wait_when_queued)
                worker += ms, done[i] = worker, draw = worker; // the worker's running build ends, then this one
            else
                draw += ms, done[i] = draw;
            (*built)++;
        } else if (action == k_prewarm_draw_wait) {
            draw = done[i];
        }
    }
    return draw;
}

static void drawing_helps()
{
    for (unsigned count = 1; count <= 64; count++) {
        unsigned built_before, built_after;
        const unsigned before = first_frame(count, 30, true, &built_before);
        const unsigned after = first_frame(count, 30, false, &built_after);
        check(after <= before, "a draw that builds is never later than one that waits");
        check(built_before == count && built_after == count, "no pipeline is built twice");
    }
}

int main()
{
    check(prewarm_layouts_shared(k_gpu_backend_vulkan), "Vulkan's layout table stays locked");
    for (uint32_t kind = 0; kind < 16; kind++)
        if (kind != k_gpu_backend_vulkan)
            check(!prewarm_layouts_shared(kind), "image passes elsewhere do not wait for a compile");
    s_prewarm_pending work = {};
    work.other_key = work.map_key = true;
    prewarm_emulator(work, true, 0);
    check(work.map_key && !work.other_key, "prepare the selected map without replaying unrelated history");
    work.other_key = work.draw_key = work.key_save = true;
    prewarm_emulator(work, false, k_emulator_upload_batch);
    check(!work.map_key && !work.other_key && work.draw_key && work.key_save, "uploads only pause speculative keys");
    work.map_key = work.other_key = true;
    prewarm_emulator(work, false, 0);
    check(work.map_key && work.other_key, "the menu resumes the remaining history");
    check(prewarm_emulator_delay(true, 0) == 64, "slow compiles yield longest during play");
    check(prewarm_emulator_delay(false, 40) > prewarm_emulator_delay(false, 600),
          "give the lobby more frames as the selected queue runs down");
    check(prewarm_emulator_delay(false, 600) == 6, "keep large first-use queues moving while loading");
    order();
    other_maps_last();
    draws();
    drawing_helps();
    if (failures == 0)
        std::puts("pipeline prewarm: ok");
    return failures != 0;
}
