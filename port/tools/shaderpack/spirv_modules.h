// Temporary SPIR-V grouping for the Vulkan pack and the HLSL backend cross-check.
#ifndef PORT_TOOLS_SHADERPACK_SPIRV_MODULES_H
#define PORT_TOOLS_SHADERPACK_SPIRV_MODULES_H

#include "../xenos_spirv/xenos.h"

struct Spirv_Code {
    Slice<u8> bytes;
    u64 hash;
};

static inline Spirv_Code spirv_code(Slice<u32> words) {
    Slice<u8> bytes = {(u8 *)words.data, words.len * 4};
    return {bytes, fnv64a(bytes.data, (size_t)bytes.len)};
}

// The worker owns each fresh translation. Only the byte storage is shared here.
// Retain the hash alongside the immutable bytes for final grouping across workers.
static inline Spirv_Code share_spirv(Map<u64, Slice<u8>> *shared, Array<u32> *words) {
    Spirv_Code code = spirv_code(words->slice());
    if (code.bytes.len == 0) return code;
    Slice<u8> *prior = shared->find(code.hash);
    if (!prior) {
        shared->set(code.hash, code.bytes);
    } else if (prior->data != code.bytes.data && slice_equal(prior->data, prior->len, code.bytes.data, code.bytes.len)) {
        words->free_all();
        code.bytes = *prior;
    }
    return code;
}

// Each bucket head and link holds a one-based module index (zero ends the chain).
// Keep one link per module instead of allocating an array for every distinct hash.
struct Spirv_Index {
    Map<u64, isize> heads;
    Array<isize> links;

    template <typename Matches> isize find_or_add(u64 hash, Matches matches) {
        isize &head = heads[hash];
        for (isize i = head; i; i = links[i - 1])
            if (matches(i - 1)) return i - 1;
        links.push(head);
        head = links.len;
        return head - 1;
    }

    void free_all() {
        heads.free_all();
        links.free_all();
    }
};

// HLSL and SPIR-V groups must agree at every step. For a repeated HLSL
// group, comparing the expected SPIR-V directly avoids another hash pass.
// On mismatch still find the actual group for the original error diagnostic.
struct Spirv_Validation {
    Spirv_Index index;
    Array<Slice<u32>> codes;

    isize add(Slice<u32> words, isize expected) {
        auto matches = [&](isize i) { return slice_equal(codes[i].data, codes[i].len, words.data, words.len); };
        if (expected >= 0 && expected < codes.len && matches(expected)) return expected;
        isize mi = index.find_or_add(spirv_code(words).hash, matches);
        if (mi == codes.len) codes.push(words);
        return mi;
    }

    void free_all() {
        index.free_all();
        codes.free_all();
    }
};

static inline void union_module_reads(xenos::Module_Meta *a, const xenos::Module_Meta &b) {
    for (int i = 0; i < 8; i++) a->direct_float_mask[i] |= b.direct_float_mask[i];
    if (b.relative_hi_exclusive != 0) {
        a->relative_lo = a->relative_hi_exclusive == 0 ? b.relative_lo : tmin(a->relative_lo, b.relative_lo);
        a->relative_hi_exclusive = tmax(a->relative_hi_exclusive, b.relative_hi_exclusive);
    }
    for (int i = 0; i < 8; i++) a->bool_mask[i] |= b.bool_mask[i];
    a->loop_mask |= b.loop_mask;
    a->system_rows |= b.system_rows;
    for (int i = 0; i < 3; i++) a->fetch_rows[i] |= b.fetch_rows[i];
    for (int i = 0; i < 4; i++) a->vertex_fetch_rows[i] |= b.vertex_fetch_rows[i];
}

struct Spirv_Module {
    Slice<u8> code;
    u64 hash;
    Slice<u8> compressed;
    xenos::Module_Meta meta;
    Slice<u32> image_keys;
    Slice<u32> sampler_keys;
};

struct Spirv_Modules {
    Array<Spirv_Module> list;
    Spirv_Index index;

    isize add(Spirv_Code code, const xenos::Module_Meta &meta = {}, Slice<u32> image_keys = {}, Slice<u32> sampler_keys = {}) {
        isize mi = index.find_or_add(code.hash, [&](isize i) {
            const Spirv_Module &m = list[i];
            return m.code.len == code.bytes.len &&
                   (m.code.data == code.bytes.data || slice_equal(m.code.data, m.code.len, code.bytes.data, code.bytes.len)) &&
                   slice_equal(m.image_keys.data, m.image_keys.len, image_keys.data, image_keys.len) &&
                   slice_equal(m.sampler_keys.data, m.sampler_keys.len, sampler_keys.data, sampler_keys.len);
        });
        if (mi == list.len) {
            list.push({code.bytes, code.hash, {}, meta, image_keys, sampler_keys});
        } else {
            union_module_reads(&list[mi].meta, meta);
        }
        return mi;
    }
};

#endif
