#pragma once

#include <stdint.h>

struct s_gpu_backend;

// The pattern shader uses only screen position, sampler 0, its fetch
// constant and the target's colour exponent. Other constants can change
// every frame without changing a single output pixel.
struct s_stipple_inputs {
    float scale[4], offset[4], pixel[4], exponent;
    uint32_t fetch[6], linear;
};
extern "C" void d3d12_gpu_draw_stipple(s_gpu_backend *gpu, const s_stipple_inputs *inputs);

// A clear, upload, different writer or image destruction invalidates the
// physical pixels even when the guest still names the same logical target.
struct s_stipple_contents {
    const void *source, *target;
    bool attached;

    void invalidate(const void *image) {
        if (target && (target == image || source == image)) *this = {};
    }
    void write() {
        if (attached) *this = {};
    }
};
