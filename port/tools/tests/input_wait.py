"""Run the real main loop and frame wait against a simulated clock and check when input is read.

The functions are taken from the source files, so the order of the waits is the game's own. No game or device is used.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

import engine_names

root = Path(__file__).resolve().parents[3]
main = (root / "tu/blamlibxbox/main.cpp").read_text(encoding="utf-8")
time = (root / "tu/blamlibxbox/main_time.cpp").read_text(encoding="utf-8")


def cut(source, start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]


loop = cut(main, "static __forceinline bool main_loop_render_thread_requested()", "main_loop_exit();\n}") + "main_loop_exit();\n}\n"
throttled = cut(time, "bool main_time_is_throttled()", "void main_time_globals_post_copy_update(")
reset = cut(time, "void main_time_reset()", "// @address 0x1a24c0")
wait = cut(time, "static __int64 g_waited_vblank;", "#endif")
update = cut(time, "#define MAIN_TIME_MAX", "// @address 0x76b86c")

fixture = r"""
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
typedef __int64 i64;

// ---- the simulated clock: blanks every `period`, each setting two self-resetting events ----
static i64 now, period, next_blank;
static bool event_set;
struct { struct { __int64 value; __int64 peek() const { return value; } } vblank_index; } rasterizer_globals;
static void advance(i64 us)
{
    const i64 end = now + us;
    while (next_blank <= end) {
        now = next_blank; next_blank += period;
        ++rasterizer_globals.vblank_index.value;
        event_set = true;
    }
    now = end;
}
static unsigned long GetTickCount() { return (unsigned long)(now / 1000); }
struct _LARGE_INTEGER;
static void QueryPerformanceFrequency(_LARGE_INTEGER *v) { *(i64 *)v = 1000000; }
static void QueryPerformanceCounter(_LARGE_INTEGER *v) { *(i64 *)v = now; }
static void WaitForSingleObjectEx(void *, unsigned long, int)
{
    if (!event_set) advance(next_blank - now);
    event_set = false;
}

// ---- what the loop uses of the game ----
struct s_main_time_globals {
    bool temporary_throttle_control, temporary_throttle;
    __int64 last_input_timestamp;
    __int64 last_game_time, last_milliseconds, last_vblank_index, target_display_vblank_index, last_initial_vblank_index;
};
static s_main_time_globals time_globals, *g_main_time_globals = &time_globals;
struct s_event { void *handle; };
static struct { s_event sync_event[7]; } g_synch_globals;
struct s_flags { long value; long peek() const { return value; } void bitwise_and(long v) { value &= v; }
                 long set_if_equal(long, long) { return 0; } };
static s_flags g_single_thread_request_flags, g_render_thread_enabled = {1};
static struct { long exit_game; unsigned long main_loop_pregame_last_time; } main_globals;
static struct { long game_loaded_status; } main_game_globals;
static bool disable_main_loop_throttle;
static struct { long time; } game_time_globals;
static auto *tls_game_time_globals() { return &game_time_globals; }
static bool in_game, paused, wall;
static unsigned long rate;
static bool game_in_progress_inline() { return in_game; }
static __int64 rasterizer_get_vblank_index() { return rasterizer_globals.vblank_index.value; }
static __int64 main_time_get_absolute_milliseconds() { return now / 1000; }
static unsigned long main_time_get_vblank_rate() { return 60; }
static unsigned long port_d3d_vertical_blank_rate() { return rate <= 60 ? 60 : rate; }
static unsigned long port_d3d_frame_blanks() { return rate == 30 ? 2 : 1; }
static unsigned long port_d3d_frames_between_ticks() { return rate != 30; }
static bool port_d3d_latch_wall_clock() { return wall; }
static bool port_d3d_main_wall_clock() { return wall; }
static bool main_render_thread_enabled() { return true; }
static bool port_begin_game_exit() { return false; }
enum e_phase { _net_other, _net_publish, _net_render_wait };
static void simulation_netstats_phase(e_phase) {}
// The simulated clock excludes the profiler's own sampling overhead.
enum { pp_none, pp_wait_render };
struct port_profile_probe {};
static void port_profile_step(port_profile_probe *, unsigned) {}
static void main_loop_enter() {}
static void main_loop_exit() {}
static void restricted_region_unlock_primary(long) {}
static void restricted_region_lock_primary(long) {}
static void rasterizer_main_wake_render_thread() {}
static void port_game_loop_ready() {}
static void main_thread_process_pending_messages() {}
static bool rasterizer_main_render_busy() { return false; }
static void rasterizer_main_wait_for_render_completion(unsigned long) { advance(4000); }
struct c_rasterizer { static void dispose() {} };
static unsigned long _internal_halt_render_thread_and_lock_resources(const char *, long) { return 0; }
static void unlock_resources_and_resume_render_thread(unsigned long) {}

// ---- drawing: takes a published frame only when it has finished the last one ----
static i64 draw_cost, drawn_until, ready_poll;
static bool pending;
static std::vector<i64> ages, drawn_ages, update_starts;
static void publish_waiting_gamestate()
{
    if (!pending || drawn_until > now) return;
    pending = false;
    drawn_ages.push_back(now - ready_poll);
    drawn_until = std::max(now + draw_cost, next_blank);
}

float main_time_update();
static i64 poll, work, setup, stop_at, hitch_every, hitch, updates, passes;
static double elapsed_total;
static void main_loop_body_single_threaded() {}
static void main_loop_body()
{
    poll = now; ++passes;
    advance(setup);
    if (!paused) {
        elapsed_total += main_time_update();
        ages.push_back(now - poll);
        update_starts.push_back(now);
        ++updates;
        advance(hitch_every && updates % hitch_every == 0 ? hitch : work);
        ready_poll = poll; pending = true;
    }
    if (now >= stop_at) main_globals.exit_game = 1;
}
""" + throttled + reset + wait + update + loop + r"""
struct result { double fps, p50, p99, drawn, draws, lost; };
static double at(std::vector<i64> v, double p)
{ if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[(size_t)((v.size() - 1) * p)] / 1000.; }
static void start(unsigned long cap)
{
    rate = cap; period = 1000000 / port_d3d_vertical_blank_rate(); now = 5000000; next_blank = now + period;
    rasterizer_globals.vblank_index.value = 1000; time_globals = {}; time_globals.last_vblank_index = 1000;
    event_set = false; in_game = true; paused = wall = disable_main_loop_throttle = false; pending = false;
    drawn_until = updates = passes = 0; hitch_every = 0; hitch = 0; setup = 100; work = period / 4; draw_cost = period / 2;
}
static result run(double seconds)
{
    ages.clear(); drawn_ages.clear(); update_starts.clear(); elapsed_total = 0;
    main_globals.exit_game = 0;
    const i64 begin = now, count = updates; stop_at = now + (i64)(seconds * 1e6);
    main_loop();
    const double took = (now - begin) / 1e6;
    return {(updates - count) / took, at(ages, .5), at(ages, .99), at(drawn_ages, .5), drawn_ages.size() / took, took - elapsed_total};
}

int main(int argc, char **)
{
    const bool show = argc > 1;
    g_synch_globals.sync_event[3].handle = &g_synch_globals;
    // Short resource publications can reset the clock after the pre-input
    // wait. Preserve exactly one interval, even with two resets in a row.
    for (unsigned cap : {60u, 120u, 144u}) {
        start(cap);
        CHECK(main_time_wait_for_frame());
        advance(100);
        main_time_reset();
        main_time_reset();
        const i64 ready = now;
        CHECK(main_time_update() == 1.0f / cap && now == ready);
        // The wait cannot be used again.
        main_time_reset();
        CHECK(main_time_update() == 1.0f / cap && now > ready);
        // A longer operation crossed a blank. Resume after the reset.
        CHECK(main_time_wait_for_frame());
        advance(period + 100);
        main_time_reset();
        const i64 resume = next_blank;
        CHECK(main_time_update() == 1.0f / cap && now == resume);
        // An ordinary overrun still advances by all elapsed blanks.
        CHECK(main_time_wait_for_frame());
        advance(period);
        CHECK(main_time_update() == 2.0f / cap);
    }
    start(30);
    CHECK(!main_time_wait_for_frame());
    main_time_reset();
    const i64 first_blank = next_blank;
    CHECK(main_time_update() == 1.0f / 60 && now == first_blank);
    const unsigned long caps[] = {30, 60, 75, 120, 144, 165, 240};
    for (unsigned long cap : caps) for (int kind = 0; kind < 5; ++kind) {
        start(cap);
        if (kind == 1 || kind == 4) { hitch_every = 97; hitch = period * 3 / 2; }        // one frame in 97 runs past its blank
        if (kind == 2) advance(period / 3), time_globals.last_vblank_index = 1000; // joined part way through a frame
        if (kind >= 3) draw_cost = period * 5 / 4;                            // drawing is slower than the cap
        const result r = run(20);
        const double frame = period / 1000.;
        if (show) std::printf("cap %3lu case %d: updates/s %6.1f  read-to-used ms p50 %5.2f p99 %5.2f  read-to-drawing p50 %5.2f  drawn/s %5.1f  clock lost %.4f s\n",
            cap, kind, r.fps, r.p50, r.p99, r.drawn, r.draws, r.lost);
        else {
            // The wait never costs a frame, and game time still follows the clock.
            CHECK(r.fps > .985 * port_d3d_vertical_blank_rate() && r.fps < 1.01 * port_d3d_vertical_blank_rate());
            CHECK(r.lost > -.05 && r.lost < .05);
            if (cap != 30) CHECK(r.p50 < .15 && r.p99 < frame / 2);
            // Slow drawing still starts its next frame at the blank after it finishes.
            if (cap != 30 && kind >= 3) CHECK(r.draws > .6 * port_d3d_vertical_blank_rate());
        }
    }
    // Leaving an unpaced clock part way through a frame must not leave input waiting either.
    start(60); wall = true; work = 3000; run(2); wall = false; work = period / 4;
    result r = run(5);
    if (show) std::printf("after an unpaced clock: %.1f/s p50 %.2f\n", r.fps, r.p50); else CHECK(r.p50 < .15 && r.fps > 59);
    // Unpaced: the loop never waits for a blank.
    start(240); wall = true; work = 1000; r = run(2);
    if (show) std::printf("unpaced: %.1f/s p50 %.2f\n", r.fps, r.p50); else CHECK(r.p50 < .15 && r.fps > 190 && r.fps < 200);
    // Menus without a game and a paused shell keep one pass a blank and never spin or stall.
    for (int kind = 0; kind < 2; ++kind) {
        start(60); if (kind) paused = true; else in_game = false;
        const i64 before = rasterizer_globals.vblank_index.value;
        run(5);
        const i64 blanks = rasterizer_globals.vblank_index.value - before;
        if (show) std::printf("%s: %.1f/s over %lld blanks\n", kind ? "paused shell" : "menus", passes / 5., (long long)blanks);
        else CHECK(passes > blanks * 98 / 100 && passes <= blanks + 2);
    }
    // A saved game from another run can carry any frame number. It must not hold the loop.
    start(60); time_globals.last_vblank_index = 900; r = run(1);
    if (!show) CHECK(r.fps > 58);
    if (!show) std::puts("input wait: ok");
}
"""
with tempfile.TemporaryDirectory() as directory:
    code = Path(directory) / "input_wait.cpp"
    code.write_text(fixture, encoding="utf-8")
    exe = code.with_suffix(".exe")
    command = ["clang++", "-std=c++17", "-O1", "-fms-extensions", "-Wall", "-Wextra", "-Werror",
               "-Wno-unused-function", "-Wno-unused-variable", code]
    subprocess.run([*command, *engine_names.arguments(command, directory), "-o", exe], check=True)
    subprocess.run([exe, *sys.argv[1:]], check=True)
