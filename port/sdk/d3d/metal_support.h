// Both the launcher and the renderer must agree before using Metal 3 GPU addresses.
#pragma once
#import <Metal/Metal.h>

static inline BOOL metal_device_supported(id<MTLDevice> device)
{
    if (@available(macOS 13.0, *))
        return device && device.hasUnifiedMemory && device.argumentBuffersSupport >= MTLArgumentBuffersTier2 &&
               [device supportsFamily:MTLGPUFamilyMetal3];
    return NO;
}
