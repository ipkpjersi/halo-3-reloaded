"""Handing the shadow map over must leave its texture as a copy would have, texel for texel.

The functions and the resolve's own choice between the two are taken from the renderer's source and run on small
images in memory, beside a model that always copies. No game or graphics device is used.
"""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[3]
source = (root / "port/sdk/d3d/vulkan_device.cpp").read_text(encoding="utf-8")


def cut(start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]


def function(signature):
    # Top-level functions end at column zero. Adjacent colour resolve helpers
    # use the full renderer and must not become part of this CPU fixture.
    return cut(signature, "\n}") + "\n}\n"


hand_over = cut("constexpr uint32_t k_shadow_map_logical_target", ";") + ";\n"
hand_over += "".join(function(sig) for sig in (
    "void exchange_resolve_images(", "static bool using_native_metal(",
    "bool metal_option(", "bool can_exchange_resolve_images(",
    "bool can_exchange_shadow_maps(", "void snapshot_sampleable(",
    "static bool hand_over_shadow_map("))
choice = cut("const bool at_origin = ", "for (uint32_t i = 0; i < fill; i++) {")

fixture = r"""
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

constexpr uint32_t k_side = 8;
enum { k_undefined, k_attachment, k_sampled };
enum { k_gpu_backend_vulkan, k_gpu_backend_d3d11, k_gpu_backend_d3d12, k_gpu_backend_metal, k_gpu_backend_other };
struct s_gpu_backend { struct { int kind; } caps; };
struct s_gpu_image_desc { uint32_t width, height, usage; };
struct s_gpu_image { s_gpu_image_desc desc; int layout; uint32_t texels[k_side][k_side]; };
struct s_target_entry { s_gpu_image *image; uint32_t logical_target; bool content; };
struct s_texture_entry { s_gpu_image *image; uint32_t cpu_read; };
static s_gpu_backend device, *g_gpu = &device, *g_vk = &device;
static bool g_frame_stats_window = true;
static struct { unsigned shadow_exchanges; } g_frame_stats;
static bool in_pass;
static unsigned copies;
static void gpu_image_get_desc(s_gpu_backend *, const s_gpu_image *image, s_gpu_image_desc *out) { *out = image->desc; }
static bool gpu_fp_image_layout_is_undefined(const s_gpu_image *image) { return image->layout == k_undefined; }
static void end_pass() { in_pass = false; }
static void gpu_fp_flush_memexports(s_gpu_backend *vk) { CHECK(vk && !in_pass); }
static void gpu_fp_snapshot_sampleable(s_gpu_backend *vk, s_gpu_image *image) { CHECK(vk && !in_pass); image->layout = k_sampled; }
static void gpu_cmd_copy_depth(s_gpu_backend *, s_gpu_image *from, int x, int y, uint32_t w, uint32_t h, s_gpu_image *to, int dx, int dy)
{
    in_pass = false;
    ++copies;
    for (uint32_t j = 0; j < h; ++j)
        for (uint32_t i = 0; i < w; ++i)
            to->texels[dy + j][dx + i] = from->texels[y + j][x + i];
    to->layout = k_sampled;
}
""" + hand_over + r"""
static void resolve(s_target_entry *source, s_texture_entry *entry, int x0, int y0, uint32_t hw, uint32_t hh,
                    uint32_t dest_x, uint32_t dest_y, uint32_t fill)
{
    const int n = 1;
    """ + choice + r"""
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    const bool metal_handoff = std::strcmp(argv[1], "enabled") == 0;
    std::mt19937 random(1);
    auto pick = [&](uint32_t n) { return (uint32_t)(random() % n); };
    enum { shadow, other_surface, cpu_read, different_images, scaled_fill, no_content };
    struct Case { int backend, variant; bool eligible; };
    const Case cases[] = {
        {k_gpu_backend_vulkan, shadow, true},
        {k_gpu_backend_vulkan, other_surface, false},
        {k_gpu_backend_vulkan, cpu_read, false},
        {k_gpu_backend_vulkan, different_images, false},
        {k_gpu_backend_vulkan, scaled_fill, false},
        {k_gpu_backend_other, shadow, false},
        {k_gpu_backend_d3d11, shadow, true},
        {k_gpu_backend_d3d12, shadow, true},
        {k_gpu_backend_d3d11, no_content, false},
        {k_gpu_backend_d3d12, no_content, false},
        {k_gpu_backend_metal, shadow, false},
    };
    for (const auto &[backend, variant, eligible] : cases) {
        device.caps.kind = backend;
        g_vk = device.caps.kind == k_gpu_backend_vulkan ? &device : nullptr;
        // Metal can hand over colour resolves, but its shadow maps must still be copied.
        if (backend == k_gpu_backend_metal)
            CHECK(can_exchange_resolve_images() == metal_handoff);
        for (uint32_t run = 0; run < 200; ++run) {
            s_gpu_image images[2] = {}, model_surface = {}, model_texture = {};
            for (s_gpu_image &image : images)
                image.desc = {k_side, k_side, variant == different_images ? (uint32_t)(&image - images) : 7u};
            s_target_entry surface = {&images[0], variant == other_surface ? 3u : 2u, variant != no_content};
            s_texture_entry texture = {&images[1], variant == cpu_read};
            unsigned whole = 0, resolves = 0;
            copies = 0;
            g_frame_stats.shadow_exchanges = 0;
            for (uint32_t use = 0; use < 40; ++use) {
                // rasterizer_setup_targets_shadow_generate, the casters, then the resolve of the same area. A surface that
                // is not the shadow map is sometimes drawn into again without a clear.
                const uint32_t size = pick(2) ? k_side : 1 + pick(k_side);
                if (variant != other_surface || pick(2))
                    for (uint32_t y = 0; y < size; ++y)
                        for (uint32_t x = 0; x < size; ++x)
                            surface.image->texels[y][x] = model_surface.texels[y][x] = 0xffffffffu;
                in_pass = true;
                surface.image->layout = k_attachment;
                for (uint32_t draw = pick(20); draw != 0; --draw) {
                    const uint32_t x = pick(size), y = pick(size);
                    surface.image->texels[y][x] = model_surface.texels[y][x] = random();
                }
                for (uint32_t y = 0; y < size; ++y)
                    for (uint32_t x = 0; x < size; ++x)
                        model_texture.texels[y][x] = model_surface.texels[y][x];
                resolve(&surface, &texture, 0, 0, size, size, 0, 0, variant == scaled_fill ? 1u : 0u);
                ++resolves;
                whole += size == k_side;
                CHECK(surface.image != texture.image && !in_pass);
                // Direct3D transitions an exchanged image on its next use.
                if (g_vk || !eligible || size != k_side) CHECK(texture.image->layout == k_sampled);
                CHECK(memcmp(texture.image->texels, model_texture.texels, sizeof(model_texture.texels)) == 0);
            }
            CHECK(copies == resolves - (eligible ? whole : 0u));
            CHECK(g_frame_stats.shadow_exchanges == resolves - copies);
        }
    }

    // a surface nothing was drawn into has nothing to hand over; an area away from the corner is copied
    s_gpu_image images[2] = {};
    images[0].desc = images[1].desc = {k_side, k_side, 7u};
    s_target_entry surface = {&images[0], 2, true};
    s_texture_entry texture = {&images[1], 0};
    device.caps.kind = k_gpu_backend_vulkan;
    g_vk = &device;
    copies = 0;
    resolve(&surface, &texture, 0, 0, k_side, k_side, 0, 0, 0);
    CHECK(copies == 1 && texture.image == &images[1]);
    surface.image->layout = k_attachment;
    resolve(&surface, &texture, 1, 0, 4, 4, 0, 0, 0);
    resolve(&surface, &texture, 0, 0, 4, 4, 0, 1, 0);
    CHECK(copies == 3 && texture.image == &images[1]);
    std::puts("shadow map hand-over: ok");
}
"""

with tempfile.TemporaryDirectory() as folder:
    program = Path(folder) / "shadow_handover.cpp"
    program.write_text(fixture, encoding="utf-8")
    binary = program.with_suffix(".exe")
    subprocess.run(["clang++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                    "-DHALO3_NATIVE_METAL", "-D_CRT_SECURE_NO_WARNINGS", str(program), "-o", str(binary)], check=True)
    # The renderer caches the Metal option on first use. Give each setting a fresh process.
    env = os.environ.copy()
    env.pop("HALO3_METAL_RESOLVE_HANDOFF", None)
    subprocess.run([str(binary), "enabled"], env=env, check=True)
    for value, expected in (("0", "disabled"), ("1", "enabled")):
        env["HALO3_METAL_RESOLVE_HANDOFF"] = value
        subprocess.run([str(binary), expected], env=env, check=True)
