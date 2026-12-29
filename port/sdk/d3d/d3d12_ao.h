#pragma once
#include "gpu_backend.h"

// Returns zero to keep the original pixel shader filter.
extern "C" uint32_t d3d12_gpu_filter_ao(s_gpu_backend *gpu, s_gpu_image *depth, s_gpu_image *visibility,
                                         s_gpu_image *filtered, s_gpu_buffer *parameters, uint32_t offset);
