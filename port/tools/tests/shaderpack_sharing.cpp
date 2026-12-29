// Standalone host check. From the repository root:
// g++ -std=c++17 -O0 port/tools/tests/shaderpack_sharing.cpp -o shaderpack_sharing
#define TOOL_LIBRARY
#include "../xenos_spirv/xenos.h"
#include <assert.h>

// Count only the production grouping passes. A constant hash exercises the
// worker and global collision paths without relying on a particular digest.
static size_t hashed;
static bool collide;
static u64 test_hash(const void *data, size_t size) {
    hashed += size;
    return collide ? 0 : fnv64a(data, size);
}
#define fnv64a test_hash
#include "../shaderpack/spirv_modules.h"
#undef fnv64a

// Opaque synthetic words. The first group has repeated code with both
// identical and different bindings. The other two differ by one word.
static u32 input[8][3] = {
    {1, 2, 3}, {1, 2, 3}, {1, 2, 3}, {1, 2, 3},
    {1, 2, 4}, {1, 2, 3}, {1, 5, 3}, {1, 2, 4},
};

static void vulkan(int workers) {
    u32 images[] = {4, 4, 5, 4, 4, 4, 4, 4};
    u32 samplers[] = {9, 9, 9, 10, 9, 9, 9, 9};
    const isize expected[] = {0, 0, 1, 2, 3, 0, 4, 3};
    Map<u64, Slice<u8>> shared[2] = {};
    Array<u32> owned[8] = {};
    Spirv_Code codes[8] = {};
    hashed = 0;
    for (int i = 0; i < 8; ++i) {
        owned[i].append(input[i], 3);
        codes[i] = share_spirv(&shared[(i / 3) % workers], &owned[i]);
    }
    for (auto &map : shared) map.free_all();
    assert(!owned[1].data && codes[1].bytes.data == codes[0].bytes.data);
    assert((codes[3].bytes.data == codes[0].bytes.data) == (workers == 1));

    Spirv_Modules modules = {};
    for (int i = 0; i < 8; ++i) {
        xenos::Module_Meta meta = {};
        meta.direct_float_mask[0] = meta.bool_mask[1] = meta.loop_mask = meta.system_rows = 1u << i;
        meta.fetch_rows[1] = meta.vertex_fetch_rows[2] = 1u << i;
        meta.relative_lo = 10 - i;
        meta.relative_hi_exclusive = 20 + i;
        isize id = modules.add(codes[i], meta, {images + i, 1}, {samplers + i, 1});
        assert(id == expected[i]);
        const Spirv_Module &m = modules.list[id];
        assert(m.image_keys[0] == images[i] && m.sampler_keys[0] == samplers[i]);
        assert(m.code.len == sizeof(input[i]) && !memcmp(m.code.data, input[i], sizeof(input[i])));
        assert(m.hash == (collide ? 0 : fnv64a(input[i], sizeof(input[i]))));
    }
    assert(modules.list.len == 5 && hashed == sizeof(input));
    modules.index.free_all();
    const xenos::Module_Meta &m = modules.list[0].meta;
    const u32 reads = (1u << 0) | (1u << 1) | (1u << 5);
    assert(m.direct_float_mask[0] == reads && m.bool_mask[1] == reads && m.loop_mask == reads);
    assert(m.system_rows == reads && m.fetch_rows[1] == reads && m.vertex_fetch_rows[2] == reads);
    assert(m.relative_lo == 5 && m.relative_hi_exclusive == 25);
    assert(modules.list[1].meta.direct_float_mask[0] == (1u << 2));
    modules.list.free_all();
    for (auto &a : owned) a.free_all();
}

static void validation() {
    const isize expected[] = {0, 0, 0, 0, 1, 0, 2, 1};
    Spirv_Validation groups = {};
    hashed = 0;
    for (int i = 0; i < 8; ++i)
        assert(groups.add({input[i], 3}, expected[i]) == expected[i]);
    assert(groups.codes.len == 3 && hashed == 3 * sizeof(input[0]));
    // A disagreement must report the true SPIR-V index, both for an existing
    // group and for a new group that merely shares a prefix with an old one.
    assert(groups.add({input[4], 3}, 0) == 1);
    assert(groups.add({input[0], 3}, 3) == 0);
    assert(groups.add({input[0], 2}, 0) == 3);
    groups.free_all();
    assert(!groups.codes.data && !groups.index.heads.slots && !groups.index.links.data);
}

static void unique_only() {
    // Exercise both array and map growth. Compare allocated element storage
    // with the old bucket representation, excluding allocator bookkeeping.
    u32 unique[16] = {};
    Map<u64, Array<isize>> old = {};
    Spirv_Validation groups = {};
    hashed = 0;
    for (isize i = 0; i < 16; ++i) {
        unique[i] = (u32)i;
        old[fnv64a(&unique[i], sizeof(u32))].push(i);
        assert(groups.add({&unique[i], 1}, i) == i);
    }
    assert(hashed == sizeof(unique));
    size_t before = old.cap * sizeof(*old.slots);
    old.each([&](u64, Array<isize> &bucket) {
        before += bucket.cap * sizeof(isize);
        bucket.free_all();
    });
    old.free_all();
    const auto &index = groups.index;
    size_t after = index.heads.cap * sizeof(*index.heads.slots) + index.links.cap * sizeof(isize);
    assert(after < before);
    printf("16 unique groups: %zu -> %zu bytes of index storage, %zu validation bytes hashed\n", before, after, hashed);
    groups.free_all();
}

int main() {
    for (int pass = 0; pass < 2; ++pass) {
        collide = pass != 0;
        vulkan(1);
        vulkan(2);
        validation();
    }
    collide = false;
    Spirv_Code empty = spirv_code({});
    assert(empty.bytes.len == 0 && empty.hash == fnv64a(nullptr, 0));
    unique_only();
    printf("8 inputs: Vulkan grouping %zu -> %zu bytes hashed, HLSL validation %zu -> %zu\n",
           2 * sizeof(input), sizeof(input), sizeof(input), 3 * sizeof(input[0]));
    return 0;
}
