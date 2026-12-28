// Test the actual 32-bit game fields under the Microsoft ABI. No Android runtime needed.
#include "bink/binkxa.h"
#include "rasterizer/rasterizer_textures_cache.h"

__UINTPTR_TYPE__ port_xbox_memory_base;
__UINTPTR_TYPE__ port_xbox_image_base;
__UINTPTR_TYPE__ port_xbox_image_size;

extern "C" int check_addresses()
{
    port_xbox_memory_base = 0;
    port_xbox_image_base = 0x71a4000000ull;
    port_xbox_image_size = 0x1000000;

    auto *atlas = reinterpret_cast<D3DBaseTexture *>(port_xbox_image_base + 0x12000);
    c_rasterizer_texture_ref texture(atlas);
    if (texture.get_datum_ref() != 0x10012000 || texture.get_d3d_texture() != atlas)
        return 1;

    TAG_POINTER(void) tag;
    tag = atlas;
    if (tag.value != 0x10012000 || tag.get() != atlas || static_cast<char *>(tag) != (char *)atlas)
        return 2;

    XAUDIOSOURCEVOICE voice = {address_from_pointer(atlas)};
    if (voice.handle != 0x10012000 || bink_source_voice_arg(voice) != atlas)
        return 3;

    if (pointer_from_address(0) || pointer_from_address(0xffffffffu) != (void *)0xffffffffull ||
        pointer_from_address(0xa5470000u) != (void *)0xa5470000ull ||
        pointer_from_address(0xc5470000u) != (void *)0xc5470000ull ||
        pointer_from_address(0x10ffffff) != (void *)0x71a4ffffffull ||
        pointer_from_address(0x11000000) != (void *)0x11000000ull)
        return 4;

    tag = (void *)0xa5470000ull;
    if (tag.value != 0xa5470000u || tag.get() != (void *)0xa5470000ull)
        return 5;
    tag = nullptr;
    return tag.get() ? 6 : 0;
}
