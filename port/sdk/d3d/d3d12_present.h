#pragma once
#include "gpu_backend.h"

// The copy shader can apply the display ramp at 1:1. Return zero to let
// the caller run the compute and scaling passes separately.
extern "C" uint32_t d3d12_gpu_present_gamma(s_gpu_backend *gpu, s_gpu_image *source,
                                             s_gpu_buffer *ramp, uint32_t offset);
