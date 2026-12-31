// Android entry point for the desktop shaderpack tool. Run in a fresh process so
// all translator allocations disappear before the game starts.
#define TOOL_LIBRARY
#include "../../tools/shaderpack/shaderpack.h"
#include <sys/prctl.h>
#include <sys/system_properties.h>
#include <vulkan/vulkan.h>
#include "../../sdk/d3d/vulkan_abi6.h"
#include "../../shaders/managed_shader_abi.h"

int tool_main(Slice<Str> args);

static int rank_gpu(VkPhysicalDeviceType type) {
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 4;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 3;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return 2;
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return 1;
    default: return 0;
    }
}

static int probe(bool *rect_tess) {
    uint32_t version = 0;
    if (vkEnumerateInstanceVersion(&version) != VK_SUCCESS || version < VK_API_VERSION_1_1)
        return 0;
    version = tmin(version, VK_API_VERSION_1_3);
    char cap[PROP_VALUE_MAX] = {};
    __system_property_get("debug.halo3.vulkan_max", cap);
    if (!strcmp(cap, "1.1")) version = VK_API_VERSION_1_1;
    if (!strcmp(cap, "1.2")) version = tmin(version, VK_API_VERSION_1_2);

    VkApplicationInfo info = {};
    info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    info.pApplicationName = "halo3";
    info.apiVersion = version;
    VkInstanceCreateInfo create = {};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo = &info;
    VkInstance instance;
    if (vkCreateInstance(&create, nullptr, &instance) != VK_SUCCESS) return 0;
    VkPhysicalDevice devices[16];
    uint32_t count = sizeof(devices) / sizeof(devices[0]);
    VkResult result = vkEnumeratePhysicalDevices(instance, &count, devices);
    int best = -1, abi = 0;
    for (uint32_t i = 0; (result == VK_SUCCESS || result == VK_INCOMPLETE) && i < count; ++i) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(devices[i], &props);
        uint32_t api = tmin(version, props.apiVersion);
        int rank = rank_gpu(props.deviceType);
        if (api < VK_API_VERSION_1_1 || rank <= best) continue;
        VkPhysicalDeviceVulkan12Features v12 = {};
        v12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
        VkPhysicalDeviceFeatures2 features = {};
        features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
        if (api >= VK_API_VERSION_1_2) features.pNext = &v12;
        vkGetPhysicalDeviceFeatures2(devices[i], &features);
        const auto &f = features.features;
        const auto &l = props.limits;
        if (!f.shaderClipDistance || (api >= VK_API_VERSION_1_2 && !v12.scalarBlockLayout)) continue;
        if (vulkan_abi6_fits(vkGetPhysicalDeviceProperties2, devices[i], f, v12)) {
            abi = XE_ABI_VERSION_BINDLESS;
        } else {
            if (!h3_legacy_layout_fits(tmin(l.maxPerStageDescriptorSamplers, l.maxDescriptorSetSamplers),
                    tmin(l.maxPerStageDescriptorSampledImages, l.maxDescriptorSetSampledImages),
                    l.maxPerStageDescriptorUniformBuffers, l.maxDescriptorSetUniformBuffersDynamic,
                    l.maxBoundDescriptorSets)) continue;
            if (!v12.bufferDeviceAddress && (!f.shaderStorageBufferArrayDynamicIndexing ||
                    l.maxBoundDescriptorSets < 3 || l.maxPerStageDescriptorStorageBuffers < 20 ||
                    l.maxDescriptorSetStorageBuffers < 20)) continue;
            abi = v12.bufferDeviceAddress ? XE_ABI_VERSION : XE_ABI_VERSION_VIEWS;
        }
        *rect_tess = !f.geometryShader && f.tessellationShader;
        best = rank;
    }
    vkDestroyInstance(instance, nullptr);
    return abi;
}

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    // Do not leave a worker writing into app storage if Android kills the launcher.
    pid_t parent = getppid();
    if (parent == 1 || prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent) return 2;
    bool tess = false;
    int abi = probe(&tess);
    if (!abi) {
        errfln("No compatible Vulkan shader layout on this device.");
        return 3;
    }
    Str args[] = {S(argv[0]), S("--xenos"), S("--xenos-abi"), afmt("%d", abi),
                  S("--no-opt"), S("--all"), S("--progress"), S("-j"), S("1"),
                  S("--maps-dir"), S(argv[1]), S("--game"), S(argv[2]), S("--out"), S(argv[3]),
                  S("--rect-tess")};
    return tool_main({args, (isize)(sizeof(args) / sizeof(args[0])) - (tess ? 0 : 1)});
}
