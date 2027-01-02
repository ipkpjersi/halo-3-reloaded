#pragma once
#include "vulkan_mini.h"

// B5G6R5 is optional. The emulator can crash in vkCreateImage instead of returning an error.
inline VkFormat vulkan_565_format(PFN_vkGetPhysicalDeviceFormatProperties properties, VkPhysicalDevice device)
{
    constexpr VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    constexpr VkFormat formats[] = { VK_FORMAT_B5G6R5_UNORM_PACK16, VK_FORMAT_R5G6B5_UNORM_PACK16 };
    for (VkFormat format : formats) {
        VkFormatProperties p = {};
        properties(device, format, &p);
        if ((p.optimalTilingFeatures & needed) == needed)
            return format;
    }
    return VK_FORMAT_UNDEFINED;
}

// Keep the original 16-bit upload. Swap the source channels in each view, including
// explicit component selectors in the game's swizzle (e.g. replicated red).
inline void vulkan_swap_565(VkComponentMapping &map)
{
    auto swap = [](VkComponentSwizzle channel) {
        return channel == VK_COMPONENT_SWIZZLE_R ? VK_COMPONENT_SWIZZLE_B :
               channel == VK_COMPONENT_SWIZZLE_B ? VK_COMPONENT_SWIZZLE_R : channel;
    };
    map.r = map.r == VK_COMPONENT_SWIZZLE_IDENTITY ? VK_COMPONENT_SWIZZLE_B : swap(map.r);
    map.g = swap(map.g);
    map.b = map.b == VK_COMPONENT_SWIZZLE_IDENTITY ? VK_COMPONENT_SWIZZLE_R : swap(map.b);
    map.a = swap(map.a);
}
