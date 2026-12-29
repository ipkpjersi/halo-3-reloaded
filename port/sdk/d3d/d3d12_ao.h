#pragma once
#include "gpu_backend.h"

// Returns zero if the caller should use the single-dispatch implementation.
extern "C" uint32_t d3d12_gpu_cached_ao(s_gpu_backend *gpu, s_gpu_image *depth, s_gpu_image *linear,
                                         s_gpu_image *visibility, s_gpu_buffer *parameters, uint32_t offset);
