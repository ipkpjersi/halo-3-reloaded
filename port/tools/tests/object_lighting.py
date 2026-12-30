"""Run the Win64 object lighting code with a simulated clock and a single shadow boundary."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[3]
source = (root / "tu/graphicslibxbox/render_objects_static_lighting.cpp").read_text(encoding="utf-8")


def cut(first, after):
    start = source.index(first)
    return source[start:source.index(after, start)]


# Keep the actual cache layout, sampling decisions, probe interpolation and clock.
# The fixture only moves along X and has no sky geometry or change in light direction.
fixture = r"""
#include <assert.h>
#include <initializer_list>
#include <math.h>
#define HALO3_64BIT 1
#include "render/render_visibility_cached_state_types.h"
#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))
#define PIN(v,lo,hi) MIN(MAX((v),(lo)),(hi))

static long frame;
static unsigned long now;
static int samples, clock_reads;
static float velocity, level;
static bool blend;
struct c_render_globals { static long get_frame_index() { return frame; } };
static unsigned long GetTickCount() { ++clock_reads; return now; }
struct { float speed; } game_time, *game_time_globals = &game_time;
struct { float playback_game_speed; } saved_film_manager_globals;
static bool game_in_progress() { return true; }
static bool game_is_playback() { return game_time.speed != 1.f; }
enum { _object_cinematic_visibility_bit = 0 };
struct object_datum { real_point3d bounding_sphere_center; float bounding_sphere_radius; long flags; };
static object_datum item;
static object_render_state cache;
static object_render_state *render_objects_static_lighting_cached_get(long) { return &cache; }
static object_datum *object_get(long) { return &item; }
static void object_get_velocities(long, real_vector3d *v, real_vector3d *) { *v = {}; v->i = velocity; }
static void vector_from_points3d(const real_point3d *a, const real_point3d *b, real_vector3d *v) {
    *v = {};
    v->i = b->x - a->x;
}
static const real_vector3d down = {{0, 0, -1}}, *global_down3d = &down;
static float magnitude3d(const real_vector3d *v) { return fabsf(v->k); }
static void normalize3d(real_vector3d *v) { assert(magnitude3d(v) == 1); }
static void interpolate_vector(real_vector3d *a, const real_vector3d *b, float) { assert(a->k == b->k); }
bool c_dynamic_cubemap_sample::search_for_cubemap_sample(const real_point3d *, float) { return false; }
static bool lights_prepare_for_object_static_new(long, bool, s_geometry_sample *s, long) {
    ++samples;
    s->light_probe_r[0] = s->light_probe_g[0] = s->light_probe_b[0] = level;
    s->dominant_light_intensity.red = level;
    s->m_dominant_light_dir.k = 1;
    s->needs_interpolation = blend;
    return true;
}
"""
fixture += cut("float interpolate_value_perceptual(", "void render_object_update_change_colors(")
fixture += cut('extern "C" bool interpoloate_lighting_sample(', "// @address 0x595158")
fixture += cut("static const float k_render_objects_static_lighting_refresh_epsilon", "    bool is_sky = false;")
fixture += cut("    else if (frames_since_sample)", "\ntypedef t_restricted_allocation_manager<").replace("else if", "if", 1)
fixture += r"""
static float draw(int dt, float x, float speed, float light, float pixels = 500.f) {
    ++frame;
    now += dt;
    item.bounding_sphere_center.x = x;
    velocity = speed;
    level = light;
    clock_reads = 0;
    object_refresh_lighting(0, 0, pixels);
    assert(clock_reads == 1);
    return cache.render_info.lightprobe_sample.light_probe_r[0];
}
static void start(float playback = 1.f, bool interpolate = true) {
    game_time.speed = saved_film_manager_globals.playback_game_speed = playback;
    cache = {};
    cache.render_frame_index = cache.refresh_frame_index = -1;
    item.bounding_sphere_radius = .2f;
    samples = 0;
    blend = interpolate;
    assert(draw(100, 0, 0, 1) == 1 && samples == 1);
}
int main() {
    // Ordinary movement at 30 or 20 FPS still uses the retail 20% blend for a fast object.
    for (int gap : {33, 50}) {
        start();
        draw(gap, 1, 10, .25f);
        draw(gap, 2, 10, .25f);
        assert(samples == 1);
        assert(fabsf(draw(gap, 3, 10, .25f) - powf(.25f, .2f)) < 1e-5f);
        assert(samples == 2);
    }

    // At 3x, the unbounded probe rate would be 1.8. Test both sides of the full-frame cutoff.
    for (int gap : {29, 30, 33, 50}) {
        for (float target : {.25f, 2.f}) {
            start(3);
            draw(33, 1, 10, 1);
            draw(34, 2, 10, 1);
            assert(fabsf(draw(gap, 3, 10, target) - target) < 1e-5f);
            assert(cache.render_info.lightprobe_sample.dominant_light_intensity.red == target);
            assert(fabsf(draw(33, 4, 10, target) - target) < 1e-5f);
        }
    }

    // Cross the boundary and stop in two game ticks, before a scheduled sample.
    for (int fps : {30, 60, 120, 144, 240}) {
        for (float pixels : {5.f, 500.f}) {
            for (bool interpolate : {false, true}) {
                start(1, interpolate);
                for (int i = 1; i <= fps; ++i) {
                    int tick = i * 30 / fps;
                    float x = .2f * MIN(tick, 2);
                    float value = draw(i * 1000 / fps - (i - 1) * 1000 / fps, x, tick < 2 ? 6 : 0,
                                       tick ? .25f : 1.f, pixels);
                    if (tick >= 2) assert(value == .25f);
                }
                assert(samples == 2 && cache.refresh_sample_position.x == .4f);
                draw(4, .5f, 6, 1, 5);
                assert(draw(4, .6f, 0, 1) == 1 && samples == 3);
            }
        }
    }

    // Still moving at high FPS. The time limit continues to apply across a clock wrap.
    now = ~0UL - 150;
    start();
    for (int i = 1; i <= 20; ++i) draw(4, i * .024f, 6, .25f);
    assert(samples == 1);
    float quick = draw(4, .504f, 6, .25f);
    assert(samples == 2 && quick < 1.f && quick > .95f);

    // Stop on a sample that is still blending. Settle it without another lookup.
    start();
    draw(33, .2f, 6, .25f);
    draw(34, .4f, 6, .25f);
    float partial = draw(33, .6f, 6, .25f);
    assert(partial > .25f && partial < 1.f && samples == 2);
    assert(draw(4, .6f, 0, .25f) == .25f && samples == 2);
}
"""
with tempfile.TemporaryDirectory() as folder:
    program = Path(folder) / "object_lighting.cpp"
    program.write_text(fixture, encoding="utf-8")
    exe = program.with_suffix(".exe")
    subprocess.run(["clang++", "-std=c++17", "-fms-extensions", "-Wall", "-Wextra", "-Werror",
                    "-Wno-unused-parameter", "-I", root / "include", program, "-o", exe], check=True)
    subprocess.run([exe], check=True)
