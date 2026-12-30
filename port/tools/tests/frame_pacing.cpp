// Standalone scheduling checks. No game files, window or GPU required.
#include "../../sdk/d3d/frame_pacing.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main()
{
    const long long frequencies[] = {10000000, 50000000};
    const unsigned rates[] = {30, 31, 60, 75, 120, 144, 180, 240, 500, 999, 1000};
    for (long long frequency : frequencies) {
        s_blank_clock clock = {};
        long long now = 12345;
        for (unsigned rate : rates) {
            const long long start = now;
            for (unsigned n = 1; n <= 3 * rate; ++n) {
                now = clock.advance(now, frequency, rate);
                CHECK(now == start + n * frequency / rate);
            }
            CHECK(clock.remainder == 0);
        }
        // A scheduled wake may be slightly late. Preserve phase until a stall.
        const long long first = clock.advance(now, frequency, 144);
        CHECK(clock.advance(first + frequency / 2000, frequency, 144) == now + 2 * frequency / 144);
        now += frequency;
        CHECK(clock.advance(now, frequency, 144) == now + frequency / 144);
        CHECK(clock.advance(now, frequency, 60) == now + frequency / 60);
    }

    // 1-deep sync JIT pacer: converges to G - C - target_slack at both 720p and 4K,
    // backs off quickly when arriving late, and clamps on sudden GPU drops.
    {
        s_jit_pacer jit = {};
        CHECK(jit.sleep_ns() == 0);
        // Simulate 720p: G = 8.0 ms, C = 2.0 ms -> ideal delay = 4.75 ms (sync_slack = 1.25 ms).
        for (int i = 0; i < 60; ++i) {
            const unsigned d = jit.sleep_ns();
            const unsigned wait = 8000000u > d + 2000000u ? 8000000u - d - 2000000u : 0u;
            jit.observe_sync(wait, 7500000u, 2000000u);
        }
        CHECK(jit.sleep_ns() >= 4550000u && jit.sleep_ns() <= 4950000u);
        // Split frame must not poison estimates.
        const unsigned before_split = jit.sleep_ns();
        jit.observe_sync(1500000u, 900000u, 14000000u, false);
        CHECK(jit.sleep_ns() == before_split);
        // Simulate 4K (>16 ms, no 16 ms cutoff!): G = 34.0 ms, C = 2.0 ms -> ideal ~30.75 ms.
        for (int i = 0; i < 80; ++i) {
            const unsigned d = jit.sleep_ns();
            const unsigned wait = 34000000u > d + 2000000u ? 34000000u - d - 2000000u : 0u;
            jit.observe_sync(wait, 30000000u, 2000000u);
        }
        CHECK(jit.sleep_ns() >= 30200000u && jit.sleep_ns() <= 31400000u);
        // Sudden drop to CPU-bound (G = 2.0 ms, C = 3.0 ms): delay drops cleanly to 0.
        for (int i = 0; i < 20; ++i)
            jit.observe_sync(0u, 2000000u, 3000000u);
        CHECK(jit.sleep_ns() == 0);
        jit.reset();
        CHECK(jit.sleep_ns() == 0 && !jit.valid);
    }

    // 2-deep async GPU JIT pacer (Windows/Linux): 0 delay when CPU-bound,
    // G - C - target_slack when GPU-bound, 0 when GPU timestamps unavailable.
    {
        s_jit_pacer jit = {};
        jit.observe_async(0u, 2500000u);
        CHECK(jit.sleep_ns() == 0);
        for (int i = 0; i < 20; ++i)
            jit.observe_async(2000000u, 3000000u);
        CHECK(jit.sleep_ns() == 0); // CPU-bound
        for (int i = 0; i < 30; ++i)
            jit.observe_async(16000000u, 2500000u);
        CHECK(jit.sleep_ns() >= 12700000u && jit.sleep_ns() <= 13000000u);
        // Persistent 1 ms frame-slot overhead must not accumulate into a
        // 50 ms sleep. Still allow a real wait to move the wake-up later.
        jit.reset();
        for (int i = 0; i < 1200; ++i)
            jit.observe_async(10000000u, 4000000u, 1000000u);
        CHECK(jit.sleep_ns() > 5250000u && jit.sleep_ns() <= 7750000u);
        for (int i = 0; i < 50; ++i)
            jit.observe_async(10000000u, 4000000u);
        CHECK(jit.sleep_ns() == 5250000u);
    }

    // A single multi-blank hitch must not switch the pacing source. Repeated
    // misses should, and a full-rate group should restore software pacing.
    s_frame_delivery delivery = {};
    unsigned blank = ~0u - 4u;
    CHECK(delivery.observe(60, blank) == 0);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(delivery.observe(60, blank += i == 5 ? 10 : 1) == 0);
    for (unsigned i = 0; i < 7; ++i)
        CHECK(delivery.observe(60, blank += 2) == 0);
    CHECK(delivery.observe(60, blank += 2) == 60);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(delivery.observe(60, blank += i == 1 ? 2 : 1) == 60);
    for (unsigned i = 0; i < 7; ++i)
        CHECK(delivery.observe(60, ++blank) == 60);
    CHECK(delivery.observe(60, ++blank) == 0);
    for (unsigned i = 0; i < 8; ++i)
        delivery.observe(60, blank += 3);
    CHECK(delivery.observe(144, ++blank) == 0);
    CHECK(delivery.observe(0, ++blank) == 0);

    // An external limiter can lose less than one blank per short group.
    // Sample both clocks, including integer counter rounding, for 8 seconds.
    for (unsigned actual = 58; actual <= 60; ++actual) {
        const long long frequency = 10000000;
        s_frame_delivery short_only = {}, combined = {};
        s_frame_cadence cadence = {};
        for (unsigned i = 0; i <= 8 * actual; ++i) {
            const long long now = i * frequency / actual;
            const unsigned blank_index = i * 60 / actual;
            const bool summary = cadence.observe(60, now, frequency);
            CHECK(summary == (i > 0 && i % 60 == 0));
            CHECK(short_only.observe(60, blank_index) == 0);
            const bool expected = actual < 60 && i >= 120;
            CHECK(combined.observe(60, blank_index, cadence.limited) == (expected ? 60u : 0u));
            if (summary) {
                CHECK(60.0 / cadence.mean > actual - 0.01 && 60.0 / cadence.mean < actual + 0.01);
                CHECK(cadence.worst >= cadence.mean - 0.00001);
            }
        }
        // A matched display already controls the clock.
        CHECK(combined.observe(0, 0, cadence.limited) == 0);
        // Finish any mixed window, then require recovery by the end of
        // the first full window at the cap.
        const unsigned recovery = (60 - cadence.samples) % 60 + 60;
        for (unsigned i = 1; i <= recovery; ++i)
            cadence.observe(60, 8 * frequency + i * frequency / 60, frequency);
        CHECK(!cadence.limited);
    }

    // One target interval = 1000 ticks. Separate a small steady deficit
    // from 59.94 Hz rounding, regular stalls and uneven delivery.
    {
        s_frame_cadence cadence = {};
        long long now = 0;
        cadence.observe(60, now, 60000);
        for (unsigned i = 0; i < 180; ++i) {
            cadence.observe(60, now += 1001, 60000);
            CHECK(!cadence.limited);
        }
        for (unsigned i = 0; i < 180; ++i) {
            cadence.observe(60, now += i % 60 ? 1000 : 3000, 60000);
            CHECK(!cadence.limited);
        }
        for (unsigned i = 0; i < 180; ++i) {
            cadence.observe(60, now += i % 2 ? 880 : 1190, 60000);
            CHECK(!cadence.limited);
        }
        for (unsigned i = 0; i < 120; ++i)
            cadence.observe(60, now += i % 2 ? 1010 : 1060, 60000);
        CHECK(cadence.limited);
        for (unsigned i = 0; i < 60; ++i)
            cadence.observe(60, now += i ? 1035 : 5000, 60000);
        CHECK(cadence.limited);
        cadence.observe(144, ++now, 144000);
        CHECK(!cadence.limited && !cadence.samples);
        for (unsigned i = 0; i < 288; ++i)
            cadence.observe(144, now += 1015, 144000);
        CHECK(cadence.limited);
        cadence.observe(144, now += 144000, 144000);
        CHECK(!cadence.limited && !cadence.samples);
        cadence.observe(144, now - 100, 144000);
        CHECK(!cadence.samples);
        cadence.observe(0, now, 144000);
        CHECK(!cadence.rate);
        cadence.observe(30, now, 144000);
        CHECK(!cadence.rate);
        cadence.observe(60, now, 0);
        CHECK(!cadence.rate);
    }

    CHECK(use_wall_clock(0, 0, false, 1));
    CHECK(!use_wall_clock(1000, 0, false, 1));
    CHECK(!use_wall_clock(30, 30, true, 2));
    CHECK(!use_wall_clock(60, 60, false, 1));
    CHECK(!use_wall_clock(60, 0, true, 1));
    CHECK(!use_wall_clock(60, 60, true, 2));
    CHECK(!use_wall_clock(60, 180, true, 1));
    CHECK(!use_wall_clock(144, 180, true, 1));
    CHECK(use_wall_clock(60, 59, true, 1));
    CHECK(use_wall_clock(60, 60, true, 1));
    CHECK(use_wall_clock(144, 145, true, 1));
    CHECK(!use_wall_clock(144, 146, true, 1));

    CHECK(needs_device_interval(30, 1, 2, true));
    CHECK(needs_device_interval(60, 1, 1, false));  // menu or loading screen
    CHECK(!needs_device_interval(60, 1, 1, true));  // game already paced
    CHECK(!needs_device_interval(144, 1, 1, true));
    CHECK(!needs_device_interval(1000, 1, 1, true));
    CHECK(!needs_device_interval(0, 1, 1, false));
    CHECK(!needs_device_interval(60, 0, 2, true));  // immediate
    CHECK(needs_device_interval(60, 2, 1, true));   // explicit interval
    CHECK(needs_device_interval(60, 1, 2, true));   // HALO3_FRAME_BLANKS
    return 0;
}
