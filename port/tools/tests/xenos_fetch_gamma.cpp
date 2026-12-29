// Synthetic translation test. Link with xenos_spirv/{container,ucode,program,spirv,translate,io,hlsl,hlsl_io,hlsl_helpers}.cpp.
// An optional output directory receives the modules for spirv-val. No GPU or game data needed.
#define TOOL_LIBRARY
#include "../xenos_spirv/spirv.h"
#include "../../shaders/xenos_spirv_abi.h"

using namespace xenos;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "xenos_fetch_gamma line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static const u32 slot = 3;
static const char *out_dir;
static int modules;

static u32 swz(u32 x, u32 y, u32 z, u32 w) {
    return x | (y << 3) | (z << 6) | (w << 9);
}

static Texture_Fetch texture(u32 dst_swz) {
    Texture_Fetch f = {};
    f.op = Fetch_Texture_Fetch;
    f.dimension = 1;
    f.const_index = slot;
    f.use_comp_lod = true;
    f.src_swz = 0x24;
    f.dst_reg = 1;
    f.dst_swz = dst_swz;
    return f;
}

// Export all four destination lanes. Keep lanes come from a second interpolator.
static Result pixel(u32 abi, Texture_Fetch f, bool grid = false, HLSL_Result *validation = nullptr) {
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Pixel;
    c.interpolators.push({Usage_Texcoord, 0, 0, 15, 0});
    c.interpolators.push({Usage_Color, 0, 1, 15, 0});
    p.max_temp = 1;
    p.temp_rel = p.uses_aL = f.src_rel || f.dst_rel;
    p.uses_pred = f.predicated;
    p.exports = 1;
    if (grid) p.guest_grid.sampler_mask = 1u << slot;
    Instr in = {};
    in.kind = Instr_Tfetch;
    in.tf = f;
    if (f.use_reg_gradients) {
        in.tf.op = Fetch_Set_Grad_H;
        p.instrs.push(in);
        in.tf.op = Fetch_Set_Grad_V;
        p.instrs.push(in);
        in.tf = f;
    }
    p.instrs.push(in);
    p.tfetch_count = (int)p.instrs.len;
    Instr out = {};
    out.kind = Instr_Alu;
    out.alu.is_export = true;
    out.alu.vec_mask = 15;
    out.alu.vec_op = Vec_Max;
    out.alu.sca_op = Sca_Retain_Prev;
    for (int i = 0; i < 2; ++i) {
        Operand &src = out.alu.vec_src[i];
        src.is_temp = true;
        src.reg = 1;
        for (u8 k = 0; k < 4; ++k) src.swizzle[k] = k;
    }
    p.instrs.push(out);
    Cf cf = {};
    cf.op = Cf_Exec_End;
    cf.count = (u32)p.instrs.len;
    p.cf.push(cf);
    p.exec_first.push(0);
    // Mirror dxil_translate_worker (default comparison) and xenos_worker (Vulkan pack).
    Result r = validation ? translate(&c, &p, abi) : translate(&c, &p, abi, Spirv_Purpose::Vulkan_Pack);
    if (validation) {
        *validation = translate_hlsl(&c, &p);
        CHECK(!validation->error.n && validation->meta.textures.len == r.meta.textures.len);
        CHECK(validation->meta.color_outputs == r.meta.color_outputs);
    }
    program_destroy(&p);
    container_destroy(&c);
    CHECK(!r.error.n && r.meta.color_outputs == 1 && !r.meta.depth_output && !r.meta.memexport);
    ++modules;
    if (out_dir) {
        char path[512];
        int n = snprintf(path, sizeof(path), "%s/fetch_%u_%d.spv", out_dir, abi, modules);
        CHECK(n > 0 && n < (int)sizeof(path));
        FILE *file = fopen(path, "wb");
        CHECK(file && fwrite(r.words.data, sizeof(u32), r.words.len, file) == (size_t)r.words.len);
        CHECK(fclose(file) == 0);
    }
    return r;
}

struct Ops {
    int implicit, explicit_lod, gradients, scalar, vector;
    u32 branch_mask, extracted, inserted;
};

// Follow the scalar AND through the comparison to the actual branch. The correction
// truncation identifies the width of the piecewise conversion, independent of IDs.
static Ops inspect(const Result &r) {
    Ops o = {};
    const Array<u32> &w = r.words;
    u32 flt = 0, uint_ty = 0, and_id = 0, mask = 0, cond = 0, image = 0;
    u32 constants[1024] = {};
    CHECK(w[3] <= 1024);
    for (isize i = 5; i < w.len;) {
        const u32 *a = w.data + i;
        u32 size = a[0] >> 16;
        CHECK(size && i + size <= w.len);
        switch ((Op)(a[0] & 0xffff)) {
        case OpTypeFloat: flt = a[1]; break;
        case OpTypeInt: if (!a[3]) uint_ty = a[1]; break;
        case OpConstant: if (a[1] == uint_ty) constants[a[2]] = a[3]; break;
        case OpImageSampleImplicitLod: image = a[2]; ++o.implicit; break;
        case OpImageSampleExplicitLod:
            image = a[2];
            ++o.explicit_lod;
            if (a[5] == 4) ++o.gradients;
            break;
        case OpBitwiseAnd:
            if (a[1] == uint_ty) {
                and_id = a[2];
                mask = constants[a[4]];
            }
            break;
        case OpINotEqual: if (a[3] == and_id && !constants[a[4]]) cond = a[2]; break;
        case OpBranchConditional: if (a[1] == cond) o.branch_mask = mask; break;
        case OpCompositeExtract: if (a[3] == image) o.extracted |= 1u << a[4]; break;
        case OpCompositeInsert: if (a[4] == image) o.inserted |= 1u << a[5]; break;
        case OpExtInst:
            if (a[4] == GLSL_Trunc) {
                if (a[1] == flt) ++o.scalar;
                else ++o.vector;
            }
            break;
        default: break;
        }
        i += size;
    }
    return o;
}

// For (one, zero, keep, one), check that the third lane is loaded from the same
// register that receives the constants. No image value can enter this store.
static void check_constant_store(const Array<u32> &w) {
    u32 flt = 0, zero = 0, one = 0, values = 0, old = 0, reg = 0, merged = 0;
    for (isize i = 5; i < w.len; i += w[i] >> 16) {
        const u32 *a = w.data + i;
        switch ((Op)(a[0] & 0xffff)) {
        case OpTypeFloat: flt = a[1]; break;
        case OpConstant:
            if (a[1] == flt && a[3] == 0) zero = a[2];
            if (a[1] == flt && a[3] == 0x3f800000) one = a[2];
            break;
        case OpCompositeConstruct:
            if (a[0] >> 16 == 7 && a[3] == one && a[4] == zero && a[5] == zero && a[6] == one) values = a[2];
            break;
        case OpLoad: old = a[2]; reg = a[3]; break;
        case OpVectorShuffle:
            if (a[0] >> 16 == 9 && a[3] == old && a[4] == values && a[5] == 4 && a[6] == 5 && a[7] == 2 && a[8] == 7)
                merged = a[2];
            break;
        case OpStore: if (a[1] == reg && a[2] == merged) return; break;
        default: break;
        }
    }
    CHECK(false);
}

static void ordinary(u32 abi, u32 dst, u32 expected) {
    Texture_Fetch f = texture(dst);
    Result r = pixel(abi, f);
    Ops o = inspect(r);
    CHECK(o.implicit == (expected != 0) && !o.explicit_lod);
    bool single = expected && !(expected & (expected - 1));
    CHECK(o.branch_mask == (single ? expected : 0));
    CHECK(o.scalar == single && o.vector == (expected && !single));
    CHECK(o.extracted == (single ? expected : 0) && o.inserted == o.extracted);
    if (dst == swz(5, 4, 7, 5)) check_constant_store(r.words);
    // Retaining declarations matters even when the image operation goes away.
    const Meta &m = r.meta;
    CHECK(m.textures.len == 1 && m.textures[0].fetch == slot && m.textures[0].dim == TEX_2D);
    CHECK(m.textures[0].sampler == sampler_variant(&f));
    if (abi == ABI_VERSION_BINDLESS) {
        CHECK(m.image_keys.len == 1 && m.image_keys[0] == slot);
        CHECK(m.sampler_keys.len == 1 && m.sampler_keys[0] == (sampler_variant(&f) << 5 | slot));
        CHECK(m.module_meta.fetch_rows[0] == (1u << ((slot * 6 + 2) / 4)));
        CHECK(m.module_meta.fetch_rows[1] == (1u << (16 + slot)));
    }
    if (expected == 8 && dst == swz(7, 7, 7, 3)) {
        // Gamma RGB, linear alpha. The host view can swizzle a gamma channel into W.
        u32 fc[6] = {0xfc}, derived[4] = {};
        fc[3] = swz(0, 1, 2, 3) << 1;
        xe_fetch_derive(fc, derived);
        CHECK(derived[0] == 7 && !(derived[0] & o.branch_mask));
        fc[3] = swz(3, 3, 4, 0) << 1;
        xe_fetch_derive(fc, derived);
        CHECK(derived[0] == 8 && (derived[0] & o.branch_mask));
    }
}

static bool same_words(const Result &a, const Result &b) {
    return a.words.len == b.words.len && !memcmp(a.words.data, b.words.data, (size_t)a.words.len * sizeof(u32));
}

// HLSL still emits the sample even if all channels are ignored. Conversely it writes
// the same zero for selectors 4 and 6, where Vulkan keeps 6 on its conservative path.
static void check_grouping(Texture_Fetch f, Texture_Fetch g, bool hlsl_equal, bool vulkan_equal) {
    HLSL_Result a = {}, b = {};
    Result va = pixel(ABI_VERSION, f, false, &a);
    Result vb = pixel(ABI_VERSION, g, false, &b);
    CHECK((str_eq(a.text, b.text) && str_eq(a.profile, b.profile)) == hlsl_equal);
    CHECK(same_words(va, vb) == hlsl_equal);
    Result pack_a = pixel(ABI_VERSION, f);
    Result pack_b = pixel(ABI_VERSION, g);
    CHECK(same_words(pack_a, pack_b) == vulkan_equal);
}

static void test_grouping() {
    Texture_Fetch f = texture(swz(4, 5, 7, 7));
    Texture_Fetch g = f;
    g.lod_bias = 1;
    check_grouping(f, g, false, true);
    g = f;
    g.use_comp_lod = false;
    check_grouping(f, g, false, true);
    g = f;
    g.use_reg_lod = true;
    check_grouping(f, g, false, true);
    g = texture(swz(6, 5, 7, 7));
    check_grouping(f, g, true, false);
    check_grouping(texture(swz(4, 5, 1, 7)), texture(swz(6, 5, 1, 7)), true, false);
    f = g = texture(swz(3, 7, 7, 7));
    g.lod_bias = 1;
    check_grouping(f, g, false, false);
    check_grouping(f, f, true, true);
}

int main(int argc, char **argv) {
    if (argc == 2) out_dir = argv[1];
    const u32 abis[] = {ABI_VERSION, ABI_VERSION_BINDLESS, ABI_VERSION_VIEWS};
    for (u32 abi : abis) {
        for (u32 m = 0; m < 16; ++m)
            ordinary(abi, swz(m & 1 ? 0 : 7, m & 2 ? 1 : 7, m & 4 ? 2 : 7, m & 8 ? 3 : 7), m);
        ordinary(abi, swz(5, 4, 7, 5), 0);
        ordinary(abi, swz(2, 7, 2, 2), 4);
        ordinary(abi, swz(3, 5, 7, 0), 9);
        ordinary(abi, swz(4, 5, 6, 7), 15); // reserved selector

        Texture_Fetch f = texture(swz(7, 1, 7, 7));
        f.predicated = f.src_rel = f.dst_rel = f.use_reg_gradients = true;
        Ops grad = inspect(pixel(abi, f));
        CHECK(grad.gradients == 1 && grad.scalar == 1 && grad.inserted == 2);
        f = texture(swz(0, 0, 5, 7));
        f.dimension = 0;
        f.use_comp_lod = false;
        f.use_reg_lod = true;
        Ops lod = inspect(pixel(abi, f));
        CHECK(lod.explicit_lod == 1 && !lod.gradients && lod.scalar == 1 && lod.inserted == 1);
        f.dst_swz = swz(7, 5, 4, 7);
        CHECK(!inspect(pixel(abi, f)).explicit_lod);
        f = texture(swz(7, 5, 4, 7));
        CHECK(inspect(pixel(abi, f, true)).gradients == 4);
        f.dimension = 3;
        CHECK(inspect(pixel(abi, f)).implicit == 1);
        f.dimension = 2;
        CHECK(inspect(pixel(abi, f)).implicit == 2);
        f = texture(swz(0, 1, 2, 3));
        f.op = Fetch_Get_Weights;
        Result weights = pixel(abi, f);
        CHECK(!weights.meta.textures.len && !inspect(weights).vector);
        f.op = Fetch_Get_Gradients;
        Result gradients = pixel(abi, f);
        CHECK(!gradients.meta.textures.len && !inspect(gradients).vector);
    }
    test_grouping();
    printf("xenos_fetch_gamma: %d synthetic SPIR-V modules and HLSL grouping passed\n", modules);
    return 0;
}
