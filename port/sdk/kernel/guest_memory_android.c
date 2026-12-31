// The NativeActivity library can load above 4 GiB. Encode its static objects
// in the same 32-bit guest range as the Apple Silicon port.
#include "../include/port_xbox_address.h"
#include "pc_memory.h"
#include <android/log.h>
#include <stdint.h>
#include <unistd.h>

_Static_assert(PORT_XBOX_ADDRESS_MIN == PORT_LOW4G_LO, "Image and game allocations must be disjoint");

// LLD resolves both symbols locally, including the zero-filled end of .bss.
extern const char __ehdr_start[] __attribute__((visibility("hidden")));
extern const char _end[] __attribute__((visibility("hidden")));

uintptr_t port_xbox_memory_base; // Ordinary guest pages are mapped at their Xbox addresses.
uintptr_t port_xbox_image_base;
uintptr_t port_xbox_image_size;

// Game constructors can store pointers before NativeActivity starts.
__attribute__((constructor(101))) static void port_android_init_image(void)
{
    port_xbox_image_base = (uintptr_t)__ehdr_start;
    port_xbox_image_size = (uintptr_t)_end - port_xbox_image_base;
    if (!port_xbox_image_size || port_xbox_image_size > PORT_XBOX_ADDRESS_MIN - PORT_XBOX_IMAGE_ADDRESS) {
        __android_log_print(ANDROID_LOG_ERROR, "Halo3", "Game image of %zu bytes exceeds the Xbox address window",
                            (size_t)port_xbox_image_size);
        _exit(7);
    }
    __android_log_print(ANDROID_LOG_INFO, "Halo3", "Game image at %p, %zu bytes",
                        (const void *)__ehdr_start, (size_t)port_xbox_image_size);
}
