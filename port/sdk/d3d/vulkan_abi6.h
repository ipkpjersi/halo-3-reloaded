#ifndef PORT_D3D_VULKAN_ABI6_H
#define PORT_D3D_VULKAN_ABI6_H

#include "../../shaders/xenos_spirv_abi.h"

// Include after vulkan_mini.h or the NDK Vulkan header. The pack builder and
// renderer must agree about the features and size of the bindless layout.
static inline bool vulkan_abi6_fits(PFN_vkGetPhysicalDeviceProperties2 get_properties, VkPhysicalDevice device,
                                    const VkPhysicalDeviceFeatures &core, const VkPhysicalDeviceVulkan12Features &v12)
{
    if (!v12.bufferDeviceAddress || !core.shaderSampledImageArrayDynamicIndexing ||
        !v12.runtimeDescriptorArray || !v12.descriptorBindingSampledImageUpdateAfterBind ||
        !v12.descriptorBindingPartiallyBound || !v12.descriptorBindingUpdateUnusedWhilePending)
        return false;

    VkPhysicalDeviceDescriptorIndexingProperties indexing = {};
    indexing.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_PROPERTIES;
    VkPhysicalDeviceProperties2 query = {};
    query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    query.pNext = &indexing;
    get_properties(device, &query);
    const VkPhysicalDeviceLimits &limits = query.properties.limits;
    constexpr uint32_t constants = 4;
    return indexing.maxDescriptorSetUpdateAfterBindSampledImages >= XE_V6_IMAGES &&
           indexing.maxDescriptorSetUpdateAfterBindSamplers >= XE_V6_SAMPLERS &&
           indexing.maxPerStageDescriptorUpdateAfterBindSampledImages >= XE_V6_IMAGES &&
           indexing.maxPerStageDescriptorUpdateAfterBindSamplers >= XE_V6_SAMPLERS &&
           indexing.maxPerStageUpdateAfterBindResources >= XE_V6_IMAGES + XE_V6_SAMPLERS + constants &&
           indexing.maxUpdateAfterBindDescriptorsInAllPools >= XE_V6_IMAGES + XE_V6_SAMPLERS &&
           limits.maxBoundDescriptorSets >= 2 && limits.maxPerStageDescriptorUniformBuffers >= constants &&
           limits.maxDescriptorSetUniformBuffersDynamic >= constants && limits.maxPerStageResources >= constants &&
           limits.maxPushConstantsSize >= sizeof(xe_push_v6);
}

#endif
