// The Android emulator on Apple silicon supports RGB565, but not BGR565.
#include "../../../sdk/d3d/vulkan_565.h"
#include <assert.h>
#include <stdio.h>

static VkFormatFeatureFlags bgr, rgb;

static void VKAPI_CALL properties(VkPhysicalDevice, VkFormat format, VkFormatProperties *out)
{
    *out = {};
    out->optimalTilingFeatures = format == VK_FORMAT_B5G6R5_UNORM_PACK16 ? bgr : rgb;
}

int main()
{
    rgb = 0xdd81; // optimal tiling features reported by the emulator
    assert(vulkan_565_format(properties, nullptr) == VK_FORMAT_R5G6B5_UNORM_PACK16);
    bgr = rgb;
    assert(vulkan_565_format(properties, nullptr) == VK_FORMAT_B5G6R5_UNORM_PACK16);
    bgr = rgb & ~VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    assert(vulkan_565_format(properties, nullptr) == VK_FORMAT_R5G6B5_UNORM_PACK16);
    bgr = rgb & ~VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    assert(vulkan_565_format(properties, nullptr) == VK_FORMAT_R5G6B5_UNORM_PACK16);
    rgb &= ~VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
    assert(vulkan_565_format(properties, nullptr) == VK_FORMAT_UNDEFINED);

    VkComponentMapping identity = {};
    vulkan_swap_565(identity);
    assert(identity.r == VK_COMPONENT_SWIZZLE_B && identity.b == VK_COMPONENT_SWIZZLE_R);
    assert(identity.g == VK_COMPONENT_SWIZZLE_IDENTITY && identity.a == VK_COMPONENT_SWIZZLE_IDENTITY);
    VkComponentMapping map = {VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_B,
                              VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R};
    vulkan_swap_565(map);
    assert(map.r == VK_COMPONENT_SWIZZLE_ZERO && map.g == VK_COMPONENT_SWIZZLE_R);
    assert(map.b == VK_COMPONENT_SWIZZLE_ONE && map.a == VK_COMPONENT_SWIZZLE_B);
    puts("Android Vulkan 565 format and channel checks passed");
}
