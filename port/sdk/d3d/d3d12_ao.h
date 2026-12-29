#pragma once
#include "gpu_backend.h"

// Only the current command list's untouched depth and raw AO pair can
// satisfy a later lighting pass. The frontend checks the projection too.
extern "C" bool d3d12_gpu_ao_current(s_gpu_backend *gpu, s_gpu_image *depth, s_gpu_image *raw);
