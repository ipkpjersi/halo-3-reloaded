#ifndef PORT_RUNTIME_DIAGNOSTIC_ELF_H
#define PORT_RUNTIME_DIAGNOSTIC_ELF_H

#include <stddef.h>
#include <string.h>

#ifdef __ANDROID__
#include <link.h>
#include "../include/port_xbox_address.h"

// A NativeActivity runs in app_process. Identify our ELF by its mapped
// header, even when loaded directly from inside an APK.
static inline int port_android_game_module(const struct dl_phdr_info *module)
{
    for (unsigned i = 0; i < module->dlpi_phnum; ++i) {
        const ElfW(Phdr) *p = &module->dlpi_phdr[i];
        if (p->p_type == PT_LOAD && !p->p_offset && p->p_memsz &&
            module->dlpi_addr + p->p_vaddr == port_xbox_image_base)
            return 1;
    }
    return 0;
}
#endif

// Linux x64: 4-byte aligned ELF notes, with three little-endian words before
// the name and descriptor. Keep the first eight hex digits as readelf prints them.
static inline unsigned port_elf_build_prefix(const unsigned char *p, size_t remaining)
{
    while (remaining >= 12) {
        unsigned header[3];
        memcpy(header, p, sizeof(header));
        p += sizeof(header);
        remaining -= sizeof(header);
        size_t name = ((size_t)header[0] + 3) & ~(size_t)3;
        size_t data = ((size_t)header[1] + 3) & ~(size_t)3;
        if (name < header[0] || data < header[1] || name > remaining || data > remaining - name)
            break;
        if (header[2] == 3 && header[0] == 4 && header[1] >= 4 && !memcmp(p, "GNU", 4)) {
            p += name;
            return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
        }
        p += name + data;
        remaining -= name + data;
    }
    return 0;
}

#endif
