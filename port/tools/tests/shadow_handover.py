"""Handing the shadow map over must leave its texture as a copy would have, texel for texel.

The functions and the resolve's own choice between the two are taken from the renderer's source and run on small
images in memory, beside a model that always copies. No game or graphics device is used.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[3]
source = (root / "port/sdk/d3d/vulkan_device.cpp").read_text(encoding="utf-8")


def cut(start, end):
    first = source.index(start)
    return source[first:source.index(end, first)]


exchange = cut("void exchange_resolve_images(", "// Releasing or fully replacing the texture")
hand_over = cut("constexpr uint32_t k_shadow_map_logical_target", "void PORT_MS_ABI port_vk_resolve(")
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
struct s_gpu_image_desc { uint32_t width, height, usage; };
struct s_gpu_image { s_gpu_image_desc desc; int layout; uint32_t texels[k_side][k_side]; };
struct s_target_entry { s_gpu_image *image; uint32_t logical_target; };
struct s_texture_entry { s_gpu_image *image; uint32_t cpu_read; };
static int device; static int *g_vk = &device, *g_gpu = &device;
static bool in_pass;
static unsigned copies;
static void gpu_image_get_desc(int *, const s_gpu_image *image, s_gpu_image_desc *out) { *out = image->desc; }
static bool gpu_fp_image_layout_is_undefined(const s_gpu_image *image) { return image->layout == k_undefined; }
static void end_pass() { in_pass = false; }
static void gpu_fp_flush_memexports(int *) { CHECK(!in_pass); }
static void gpu_fp_snapshot_sampleable(int *, s_gpu_image *image) { CHECK(!in_pass); image->layout = k_sampled; }
static void gpu_cmd_copy_depth(int *, s_gpu_image *from, int x, int y, uint32_t w, uint32_t h, s_gpu_image *to, int dx, int dy)
{
    in_pass = false;
    ++copies;
    for (uint32_t j = 0; j < h; ++j)
        for (uint32_t i = 0; i < w; ++i)
            to->texels[dy + j][dx + i] = from->texels[y + j][x + i];
    to->layout = k_sampled;
}
""" + exchange + hand_over + r"""
static void resolve(s_target_entry *source, s_texture_entry *entry, int x0, int y0, uint32_t hw, uint32_t hh,
                    uint32_t dest_x, uint32_t dest_y, uint32_t fill)
{
    const int n = 1;
    """ + choice + r"""
}

int main()
{
    std::mt19937 random(1);
    auto pick = [&](uint32_t n) { return (uint32_t)(random() % n); };
    // variants: 0 the shadow map; 1 another surface; 2 a texture the processor reads; 3 images of different kinds;
    // 4 no fast path (Direct3D); 5 the half-pixel fill of a scaled resolve
    for (uint32_t variant = 0; variant < 6; ++variant) {
        for (uint32_t run = 0; run < 200; ++run) {
            s_gpu_image images[2] = {}, model_surface = {}, model_texture = {};
            for (s_gpu_image &image : images)
                image.desc = {k_side, k_side, variant == 3 ? (uint32_t)(&image - images) : 7u};
            s_target_entry surface = {&images[0], variant == 1 ? 3u : 2u};
            s_texture_entry texture = {&images[1], variant == 2};
            g_vk = variant == 4 ? nullptr : &device;
            unsigned whole = 0, resolves = 0;
            copies = 0;
            for (uint32_t use = 0; use < 40; ++use) {
                // render_occlusions_setup_depth_target, the casters, then the resolve of the same area. A surface that
                // is not the shadow map is sometimes drawn into again without a clear.
                const uint32_t size = pick(2) ? k_side : 1 + pick(k_side);
                if (variant != 1 || pick(2))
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
                resolve(&surface, &texture, 0, 0, size, size, 0, 0, variant == 5 ? 1u : 0u);
                ++resolves;
                whole += size == k_side;
                CHECK(surface.image != texture.image && texture.image->layout == k_sampled && !in_pass);
                CHECK(memcmp(texture.image->texels, model_texture.texels, sizeof(model_texture.texels)) == 0);
            }
            CHECK(copies == resolves - (variant == 0 ? whole : 0u)); // whole shadow maps are the only ones not copied
        }
    }

    // a surface nothing was drawn into has nothing to hand over; an area away from the corner is copied
    s_gpu_image images[2] = {};
    images[0].desc = images[1].desc = {k_side, k_side, 7u};
    s_target_entry surface = {&images[0], 2};
    s_texture_entry texture = {&images[1], 0};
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
                    str(program), "-o", str(binary)], check=True)
    sys.exit(subprocess.run([str(binary)]).returncode)
