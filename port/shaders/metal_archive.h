// H3MS v1. See port/tools/metal/shaders.py for the offline writer.
// The 64-byte header and sorted 32-byte records precede individual zlib streams.
#ifndef PORT_METAL_ARCHIVE_H
#define PORT_METAL_ARCHIVE_H

#include <stdint.h>
#include "xenos_spirv_abi.h"

enum { k_msl_magic = 0x534D3348, k_msl_version = 1, k_msl_revision = 3 }; // Includes tessellated water.

struct metal_archive_header {
    uint32_t magic, version, header_size, count, table_offset, entry_size, blob_offset, abi;
    uint64_t file_size;
    uint32_t pack_crc, table_crc, language, revision, reserved[2];
};

struct metal_archive_entry {
    uint64_t key;
    uint32_t offset, compressed_size, size, crc, stage, reserved;
};

enum { k_msl_header = sizeof(struct metal_archive_header), k_msl_entry = sizeof(struct metal_archive_entry) };
_Static_assert(k_msl_header == 64 && k_msl_entry == 32, "H3MS layout");

static inline int metal_archive_matches(const struct metal_archive_header *h, uint64_t size, uint32_t pack_crc)
{
    return size >= k_msl_header && h->magic == k_msl_magic && h->version == k_msl_version &&
           h->header_size == k_msl_header && h->count && h->table_offset == k_msl_header &&
           h->entry_size == k_msl_entry && k_msl_header + (uint64_t)h->count * k_msl_entry == h->blob_offset &&
           h->blob_offset < size && h->abi == XE_ABI_VERSION && h->file_size == size && h->pack_crc == pack_crc &&
           h->language == 30000 && h->revision == k_msl_revision;
}
#endif
