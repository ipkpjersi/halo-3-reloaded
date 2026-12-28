#ifndef PORT_D3D_PIPELINE_PREWARM_H
#define PORT_D3D_PIPELINE_PREWARM_H

#include "gpu_backend.h"

// The choices the pipeline workers and the drawing thread make (vulkan_device.cpp, "pipeline libraries and their
// prewarm"), apart from the queues themselves so port/tools/tests/pipeline_prewarm.cpp can check them without a GPU.

// Whether creating a pipeline reads a table that the image passes add to. Vulkan keeps its pipeline layouts in one. The
// others make theirs once with the device (or have none), so there a pass must not wait for a compile to end.
static inline bool prewarm_layouts_shared(uint32_t backend_kind)
{
    return backend_kind == k_gpu_backend_vulkan;
}

#endif
