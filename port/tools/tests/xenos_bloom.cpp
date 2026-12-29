// Run from dxil_opaque.py. Cover Guardian at 960x540 and Sierra 117 at 2560x1440.
#include "../../sdk/runtime/port_abi.h"
#include "../../sdk/d3d/xenos_bloom.h"
#include "../../sdk/d3d/d3d12_stipple.h"
#include <assert.h>
#include <initializer_list>

static void check_level(uint32_t target, uint32_t width, uint32_t height)
{
    assert(xe_bloom_overwrite_target(target, true, 0));
    assert(xe_bloom_overwrite_target(target, false, 0x83ec0290ab022a49ull));
    assert(xe_bloom_overwrite_target(target, false, 0xa945c48bb5adbdebull));
    s_port_vk_draw draw = {};
    draw.state.color_write_enable[0] = 15;
    draw.state.blend_control[0] = 0x10001;
    draw.viewport[2] = float(width);
    draw.viewport[3] = float(height);
    draw.pixel_center_offset = 0.5f;
    s_xenos_d3d_vertex_element position = {};
    position.type = k_xenos_decltype_float2;

    const float x = -1.f / width, y = 1.f / height;
    float vertices[3][5] = {{-1 + x, 1 + y}, {1 + x, 1 + y}, {-1 + x, -1 + y}};
    s_port_vk_stream stream = {nullptr, vertices, sizeof(vertices), 0, sizeof(vertices[0]), 0};
    auto covers = [&] { return xe_bloom_fullscreen(draw, stream, &position, width, height); };
    assert(covers());
    draw.viewport[3] -= 1;
    assert(!covers());
    draw.viewport[3] += 1;
    draw.state.scissor_test_enable = 1;
    assert(!covers());
    draw.state.scissor_test_enable = 0;
    draw.state.alpha_test_enable = 1;
    assert(!covers());
    draw.state.alpha_test_enable = 0;
    draw.fragment_offset[0] = 1;
    assert(!covers());
    draw.fragment_offset[0] = 0;
    draw.state.color_write_enable[0] = 7;
    assert(!covers());
    assert(!xe_bloom_fullscreen(draw, stream, &position, width, height, 1));
    draw.state.color_write_enable[0] = 1;
    assert(!covers());
    assert(xe_bloom_fullscreen(draw, stream, &position, width, height, 1));
    draw.state.color_write_enable[0] = 15;
    stream.size -= 4;
    assert(!covers());
    stream.size += 4;
    assert(covers());
    vertices[1][0] += 2 * x; // Leave the last column untouched.
    assert(!covers());
}

static void check_displacement()
{
    float vertices[300][5] = {};
    for (unsigned y = 0; y < 10; ++y)
        for (unsigned x = 0; x < 10; ++x) {
            auto *cell = vertices + (10 * y + x) * 3;
            cell[0][0] = cell[2][0] = x * .1f * 2 - 1;
            cell[1][0] = (x + 1) * .1f * 2 - 1;
            cell[0][1] = cell[1][1] = 1 - y * .1f * 2;
            cell[2][1] = 1 - (y + 1) * .1f * 2;
        }
    s_port_vk_stream v = {nullptr, vertices, sizeof(vertices), 0, sizeof(vertices[0]), 0};
    s_xenos_d3d_vertex_element e = {};
    e.type = k_xenos_decltype_float2;
    s_port_vk_draw draw = {};
    draw.state.color_write_enable[0] = 7;
    draw.state.blend_control[0] = 0x10001;
    draw.state.scissor_test_enable = 1;
    draw.viewport[2] = float(draw.scissor[2] = 2560);
    draw.viewport[3] = float(draw.scissor[3] = 1440);
    draw.pixel_center_offset = 0.5f;
    auto covers = [&] { return xe_displacement_fullscreen(draw, v, &e, 2560, 1440); };
    assert(covers());
    for (auto &vertex : vertices)
        for (unsigned i = 0; i < 2; ++i) {
            float save = vertex[i];
            vertex[i] += .01f;
            assert(!covers());
            vertex[i] = save;
        }
    --draw.scissor[2];
    assert(!covers());
    ++draw.scissor[2];
    --v.size;
    assert(!covers());
    ++v.size;
    draw.state.z_enable = 1;
    assert(!covers());
    draw.state.z_enable = 0;
    assert(covers());
    draw.state.color_write_enable[0] = 15;
    assert(!covers());
}

int main()
{
    check_displacement();
    int a, b, other;
    s_stipple_contents stamp{&a, &b, false};
    stamp.write();
    stamp.invalidate(&other);
    assert(stamp.target == &b);
    stamp.attached = true;
    stamp.write();
    assert(!stamp.target && !stamp.attached);
    for (auto *image : {&a, &b}) {
        stamp = {&a, &b, true};
        stamp.invalidate(image);
        assert(!stamp.source && !stamp.target && !stamp.attached);
    }
    check_level(26, 2560, 1440);
    check_level(26, 640, 360);
    check_level(30, 284, 160);
    check_level(30, 240, 135);
    check_level(34, 60, 34);
    check_level(38, 15, 8);
    for (unsigned base : {30u, 34u, 38u}) {
        for (unsigned layout = 0; layout < 4; ++layout) {
            assert(xe_bloom_target(base + layout));
        }
    }
    assert(!xe_bloom_target(29)); // aux_star
    for (unsigned target = 0; target < 64; ++target) {
        assert(xe_bloom_overwrite_target(target, false, 0x83ec0290ab022a48ull) == xe_bloom_target(target));
        assert(xe_bloom_overwrite_target(target, false, 0x83ec0290ab022a49ull) == (target >= 26 && target <= 41));
        assert(xe_bloom_overwrite_target(target, false, 0xa945c48bb5adbdebull) == (target >= 26 && target <= 41));
        assert(xe_bloom_overwrite_target(target, true, 0) == (target >= 26 && target <= 41));
    }
    assert(!xe_bloom_target(42)); // exposure
    assert(!xe_bloom_target(~0u));
}
