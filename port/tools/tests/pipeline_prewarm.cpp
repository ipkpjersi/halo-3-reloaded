// Which graphics APIs share a table between pipeline creation and image passes (port/sdk/d3d/pipeline_prewarm.h).
#include "../../sdk/d3d/pipeline_prewarm.h"

#include <cstdio>

static int failures;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

int main()
{
    check(prewarm_layouts_shared(k_gpu_backend_vulkan), "Vulkan's layout table stays locked");
    for (uint32_t kind = 0; kind < 16; kind++)
        if (kind != k_gpu_backend_vulkan)
            check(!prewarm_layouts_shared(kind), "image passes elsewhere do not wait for a compile");
    if (failures == 0)
        std::puts("pipeline prewarm: ok");
    return failures != 0;
}
