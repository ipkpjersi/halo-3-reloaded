// Focused regression tests for shared SPIR-V + HLSL Xenos translation optimizations.
// Verifies bit-exact simplifications (mov/cnd passthrough, within-instruction operand dedup,
// self-product zero_rule, dead ps/scalar-result elision, identity fetch stores) and strict
// negative controls (signed zero, duplicate float defs, relative addressing, control flow).
#define TOOL_LIBRARY
#include "spirv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace xenos;

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            fprintf(stderr, "xenos_shared_opt FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                                     \
        }                                                                                \
    } while (0)

static u32 make_dst_swz(u32 x, u32 y, u32 z, u32 w) {
    return (x & 7u) | ((y & 7u) << 3) | ((z & 7u) << 6) | ((w & 7u) << 9);
}

static Operand make_op(bool is_temp, u32 reg, u8 s0, u8 s1, u8 s2, u8 s3, u32 rel = 0, bool abs_ = false,
                       bool neg = false) {
    Operand o = {};
    o.is_temp = is_temp;
    o.reg = reg;
    o.rel = rel;
    o.abs = abs_;
    o.negate = neg;
    o.swizzle[0] = s0;
    o.swizzle[1] = s1;
    o.swizzle[2] = s2;
    o.swizzle[3] = s3;
    return o;
}

static Operand reg_op(u32 reg, u8 s0 = 0, u8 s1 = 1, u8 s2 = 2, u8 s3 = 3, u32 rel = 0, bool abs_ = false,
                      bool neg = false) {
    return make_op(true, reg, s0, s1, s2, s3, rel, abs_, neg);
}

static Operand const_op(u32 reg, u8 s0 = 0, u8 s1 = 1, u8 s2 = 2, u8 s3 = 3, u32 rel = 0, bool abs_ = false,
                        bool neg = false) {
    return make_op(false, reg, s0, s1, s2, s3, rel, abs_, neg);
}

static Instr make_alu_vec(Vec_Op op, u32 dest, u32 mask, bool is_export = false) {
    Instr in = {};
    in.kind = Instr_Alu;
    in.alu.vec_op = op;
    in.alu.sca_op = Sca_Retain_Prev;
    in.alu.vec_dest = dest;
    in.alu.vec_mask = mask;
    in.alu.is_export = is_export;
    return in;
}

static Instr make_export_reg(u32 export_reg, u32 src_reg) {
    Instr in = make_alu_vec(Vec_Max, export_reg, 0xf, true);
    in.alu.vec_src[0] = reg_op(src_reg);
    in.alu.vec_src[1] = reg_op(src_reg);
    return in;
}

static void add_single_exec(Program *p) {
    Cf cf = {};
    cf.op = Cf_Exec_End;
    cf.count = (u32)p->instrs.len;
    p->cf.push(cf);
    p->exec_first.push(0);
}

static int count_substr(Str s, const char *sub) {
    isize n = (isize)strlen(sub);
    if (n <= 0 || s.n < n) return 0;
    int count = 0;
    for (isize i = 0; i + n <= s.n; i++) {
        if (memcmp(s.p + i, sub, (size_t)n) == 0) count++;
    }
    return count;
}

struct Spv_Stats {
    int op_select;
    int op_ge;
    int op_fadd;
    int op_fmul;
    int op_load;
    int op_extract;
    int op_construct;
    int op_demote;
    int op_ftos;
    int op_loop_merge;
    int ext_nmin;
    int ext_nclamp;
    bool has_name_ps;
};

static Spv_Stats inspect_spv(const Array<u32> &words) {
    Spv_Stats st = {};
    CHECK(words.len >= 5);
    CHECK(words[0] == 0x07230203u);
    u32 bound = words[3];
    CHECK(bound > 0);
    CHECK(words[4] == 0);
    for (isize i = 5; i < words.len;) {
        u32 wc = words[i] >> 16;
        u16 op = (u16)(words[i] & 0xffffu);
        CHECK(wc >= 1 && i + (isize)wc <= words.len);
        switch (op) {
        case OpSelect: st.op_select++; break;
        case OpFOrdGreaterThanEqual: st.op_ge++; break;
        case OpFAdd: st.op_fadd++; break;
        case OpFMul: st.op_fmul++; break;
        case OpLoad: st.op_load++; break;
        case OpCompositeExtract: st.op_extract++; break;
        case OpCompositeConstruct: st.op_construct++; break;
        case OpDemoteToHelperInvocation: st.op_demote++; break;
        case OpConvertFToS: st.op_ftos++; break;
        case OpLoopMerge: st.op_loop_merge++; break;
        case OpExtInst:
            if (wc >= 5) {
                if (words[i + 4] == GLSL_NMin) st.ext_nmin++;
                if (words[i + 4] == GLSL_NClamp) st.ext_nclamp++;
            }
            break;
        case OpName: {
            CHECK(wc >= 3);
            u32 id = words[i + 1];
            CHECK(id != 0 && id < bound);
            const char *name = (const char *)&words[i + 2];
            size_t max_bytes = (size_t)(wc - 2) * 4;
            CHECK(memchr(name, '\0', max_bytes) != nullptr);
            if (strcmp(name, "ps") == 0) st.has_name_ps = true;
            break;
        }
        default: break;
        }
        i += (isize)wc;
    }
    return st;
}

// The pixel entry point always generates position, facing and point coordinates.
// Measure its overhead with no guest operations, independent of the optimisations.
static Spv_Stats pixel_io;
static int pixel_ternaries;

static void measure_pixel_io() {
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Pixel;
    add_single_exec(&p);
    Result spv = translate(&c, &p, ABI_VERSION);
    HLSL_Result hl = translate_hlsl(&c, &p);
    CHECK(!spv.error.n && !hl.error.n && spv.meta.param_gen == 0);
    pixel_io = inspect_spv(spv.words);
    pixel_ternaries = count_substr(hl.text, " ? ");
    program_destroy(&p);
    container_destroy(&c);
}

static Spv_Stats inspect_guest_ops(const Array<u32> &words, Stage stage) {
    Spv_Stats st = inspect_spv(words);
    if (stage == Stage_Pixel) {
        st.op_select -= pixel_io.op_select;
        st.op_ge -= pixel_io.op_ge;
        st.op_fadd -= pixel_io.op_fadd;
        st.op_fmul -= pixel_io.op_fmul;
        st.ext_nclamp -= pixel_io.ext_nclamp;
    }
    return st;
}

static void assert_meta_parity(const Meta &a, const Meta &b) {
    CHECK(a.model == b.model);
    CHECK(a.registers == b.registers);
    CHECK(a.labels == b.labels);
    CHECK(a.vertex_elements == b.vertex_elements);
    CHECK(a.vs_outputs == b.vs_outputs);
    CHECK(a.ps_inputs == b.ps_inputs);
    CHECK(a.param_gen == b.param_gen);
    CHECK(a.color_outputs == b.color_outputs);
    CHECK(a.depth_output == b.depth_output);
    CHECK(a.kills == b.kills);
    CHECK(a.memexport == b.memexport);
    CHECK(a.uses_bda == b.uses_bda);
    CHECK(a.point_size == b.point_size);
    CHECK(a.float_defs == b.float_defs);
    CHECK(a.textures.len == b.textures.len);
    CHECK(a.memexport_streams.len == b.memexport_streams.len);
}

static void translate_both(Container *c, Program *p, Spv_Stats *out_spv, Str *out_hlsl, Spv_Stats *out_spv6 = nullptr) {
    Result spv = translate(c, p, ABI_VERSION);
    CHECK(spv.error.n == 0);
    HLSL_Result hl = translate_hlsl(c, p);
    CHECK(hl.error.n == 0 && hl.text.n > 0);
    assert_meta_parity(spv.meta, hl.meta);
    *out_spv = inspect_guest_ops(spv.words, c->stage);
    *out_hlsl = hl.text;
    if (out_spv6) {
        Result spv6 = translate(c, p, ABI_VERSION_BINDLESS);
        CHECK(spv6.error.n == 0);
        *out_spv6 = inspect_guest_ops(spv6.words, c->stage);
    }
}

static void test_unit_helpers() {
    // operand_eq_mask
    Operand a = reg_op(1, 0, 1, 2, 0);
    Operand b = reg_op(1, 0, 1, 2, 3);
    CHECK(operand_eq_mask(a, b, 0x7));
    CHECK(!operand_eq_mask(a, b, 0xf));
    CHECK(!operand_eq_mask(a, b, 0x0));
    CHECK(!operand_eq_mask(a, reg_op(1, 0, 1, 2, 0, 0, false, true), 0x7));  // negate
    CHECK(!operand_eq_mask(a, reg_op(1, 0, 1, 2, 0, 0, true, false), 0x7));  // abs
    CHECK(!operand_eq_mask(a, reg_op(1, 0, 1, 2, 0, 1, false, false), 0x7)); // rel
    CHECK(!operand_eq_mask(a, const_op(1, 0, 1, 2, 0), 0x7));                // is_temp

    // zero_rule: mask-aware self-product + signed-zero safety + duplicate Float_Def last-def-wins
    Array<Float_Def> defs = {};
    CHECK(!zero_rule(defs.slice(), &a, &b, 0x7));
    CHECK(zero_rule(defs.slice(), &a, &b, 0xf));
    Operand neg_a = reg_op(1, 0, 1, 2, 0, 0, false, true);
    Operand abs_a = reg_op(1, 0, 1, 2, 0, 0, true, false);
    Operand rel_a = reg_op(1, 0, 1, 2, 0, 1, false, false);
    CHECK(zero_rule(defs.slice(), &a, &neg_a, 0x7));
    CHECK(zero_rule(defs.slice(), &a, &abs_a, 0x7));
    CHECK(zero_rule(defs.slice(), &a, &rel_a, 0x7));

    Float_Def d_nz = {3, {f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f)}};
    Float_Def d_zero = {3, {f32_bits(0.0f), f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f)}};
    Operand c3 = const_op(3);
    defs.push(d_nz);
    defs.push(d_zero); // last def contains 0.0 -> must NOT skip zero_rule
    CHECK(zero_rule(defs.slice(), &a, &c3, 0xf));
    defs.len = 0;
    defs.push(d_zero);
    defs.push(d_nz); // last def is all finite non-zero -> existing literal rule applies
    CHECK(!zero_rule(defs.slice(), &a, &c3, 0xf));
    defs.free_all();

    // alu_vec_src_mask & alu_vec_passthrough
    Alu al = {};
    al.vec_op = Vec_Cube;
    CHECK(alu_vec_src_mask(&al, 0, 0xf) == 0xd);
    CHECK(alu_vec_src_mask(&al, 1, 0xf) == 0x0);
    al.vec_op = Vec_Dst;
    CHECK(alu_vec_src_mask(&al, 0, 0x1) == 0x6);
    CHECK(alu_vec_src_mask(&al, 1, 0x1) == 0xa);
    al.vec_op = Vec_Setp_Gt_Push;
    CHECK(alu_vec_src_mask(&al, 0, 0x0) == 0x8);
    CHECK(alu_vec_src_mask(&al, 0, 0x1) == 0x9);
    al.vec_op = Vec_Max_A;
    CHECK(alu_vec_src_mask(&al, 0, 0x0) == 0x8);
    CHECK(alu_vec_src_mask(&al, 1, 0x0) == 0x0);
    CHECK(alu_vec_src_mask(&al, 0, 0x3) == 0xb);
    CHECK(alu_vec_src_mask(&al, 1, 0x3) == 0x3);
    al.vec_src[0] = a;
    al.vec_src[1] = b;
    CHECK(alu_vec_passthrough(&al, 0x7) == -1); // Vec_Max_A has side effect (writes a0)
    al.vec_op = Vec_Max;
    CHECK(alu_vec_passthrough(&al, 0x7) == 0);
    CHECK(alu_vec_passthrough(&al, 0xf) == -1);
    CHECK(alu_vec_passthrough(&al, 0x0) == -1);
    al.vec_op = Vec_Cnd_Ge;
    al.vec_src[0] = reg_op(0);
    al.vec_src[1] = a;
    al.vec_src[2] = b;
    CHECK(alu_vec_passthrough(&al, 0x7) == 1);
    CHECK(alu_vec_passthrough(&al, 0xf) == -1);

    // sca_op_has_side_effect
    CHECK(sca_op_has_side_effect(Sca_Max_As));
    CHECK(sca_op_has_side_effect(Sca_Max_Asf));
    CHECK(sca_op_has_side_effect(Sca_Setp_Gt));
    CHECK(sca_op_has_side_effect(Sca_Setp_Clr));
    CHECK(sca_op_has_side_effect(Sca_Kills_One));
    CHECK(!sca_op_has_side_effect(Sca_Adds));
    CHECK(!sca_op_has_side_effect(Sca_Muls));
    CHECK(!sca_op_has_side_effect(Sca_Maxs));
    CHECK(!sca_op_has_side_effect(Sca_Rcp));
    CHECK(!sca_op_has_side_effect(Sca_Retain_Prev));
    CHECK(!sca_op_has_side_effect(Sca_Op41));

    // fetch_dst_is_identity
    u32 m = 0;
    CHECK(fetch_dst_is_identity(make_dst_swz(0, 1, 2, 3), &m) && m == 0xf);
    CHECK(fetch_dst_is_identity(make_dst_swz(0, 1, 2, 7), &m) && m == 0x7);
    CHECK(fetch_dst_is_identity(make_dst_swz(7, 7, 7, 7), &m) && m == 0x0);
    CHECK(!fetch_dst_is_identity(make_dst_swz(1, 0, 2, 3), &m));
    CHECK(!fetch_dst_is_identity(make_dst_swz(0, 1, 2, 5), &m));
    CHECK(!fetch_dst_is_identity(make_dst_swz(0, 1, 2, 4), &m));
}

static void test_mov_and_cnd_elision() {
    // 1. Vec_Max mov (partial mask with differing unused .w, vec_clamp, relative constant c[a0+2])
    Spv_Stats st_opt = {}, st_opt6 = {}, st_diff = {}, st_diff6 = {};
    Str hl_opt = {}, hl_diff = {};
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;
        p.const_rel = true;
        Instr mov = make_alu_vec(Vec_Max, 0, 0x7);
        mov.alu.vec_clamp = true;
        mov.alu.vec_src[0] = const_op(2, 0, 1, 2, 0, 2);
        mov.alu.vec_src[1] = const_op(2, 0, 1, 2, 3, 2);
        p.instrs.push(mov);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        translate_both(&c, &p, &st_opt, &hl_opt, &st_opt6);
        CHECK(st_opt.op_select == 0 && st_opt.op_ge == 0 && st_opt.ext_nclamp == 1);
        CHECK(st_opt6.op_select == 0 && st_opt6.op_ge == 0);
        CHECK(!str_contains(hl_opt, "select(") && str_contains(hl_opt, "saturate("));
        program_destroy(&p);
        container_destroy(&c);
    }
    {
        // Paired control: distinct sources on active lane (.z differs) -> must keep select & second load
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;
        p.const_rel = true;
        Instr mx = make_alu_vec(Vec_Max, 0, 0x7);
        mx.alu.vec_clamp = true;
        mx.alu.vec_src[0] = const_op(2, 0, 1, 2, 0, 2);
        mx.alu.vec_src[1] = const_op(2, 0, 1, 1, 3, 2);
        p.instrs.push(mx);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        translate_both(&c, &p, &st_diff, &hl_diff, &st_diff6);
        CHECK(st_diff.op_select == 1 && st_diff.op_ge == 1);
        CHECK(st_diff6.op_select == 1 && st_diff6.op_ge == 1);
        CHECK(str_contains(hl_diff, "select("));
        CHECK(st_opt.op_load < st_diff.op_load);
        CHECK(st_opt6.op_load < st_diff6.op_load);
        program_destroy(&p);
        container_destroy(&c);
    }

    // 2. Vec_Min mov & negative controls (negate / abs differ must NOT elide)
    for (int mode = 0; mode < 3; mode++) {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;
        Instr in = make_alu_vec(Vec_Min, 0, 0xf);
        in.alu.vec_src[0] = reg_op(1);
        in.alu.vec_src[1] = reg_op(1, 0, 1, 2, 3, 0, mode == 2, mode == 1);
        p.instrs.push(in);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        if (mode == 0) {
            CHECK(st.op_select == 0 && !str_contains(hl, "select("));
        } else {
            CHECK(st.op_select == 1 && str_contains(hl, "select("));
        }
        program_destroy(&p);
        container_destroy(&c);
    }

    // 3. Vec_Cnd_Ge passthrough when src[1] == src[2] on vm (also skips loading src[0])
    Spv_Stats cnd_opt = {}, cnd_diff = {};
    Str hl_cnd_opt = {}, hl_cnd_diff = {};
    for (int same = 0; same < 2; same++) {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;
        Instr in = make_alu_vec(Vec_Cnd_Ge, 0, 0x7);
        in.alu.vec_src[0] = const_op(5);
        in.alu.vec_src[1] = reg_op(1, 0, 1, 2, 0);
        in.alu.vec_src[2] = same ? reg_op(1, 0, 1, 2, 3) : reg_op(2, 0, 1, 2, 3);
        p.instrs.push(in);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        if (same) {
            translate_both(&c, &p, &cnd_opt, &hl_cnd_opt);
            CHECK(cnd_opt.op_select == 0 && cnd_opt.op_ge == 0 && !str_contains(hl_cnd_opt, "select("));
            CHECK(!str_contains(hl_cnd_opt, "xe_c[5]"));
        } else {
            translate_both(&c, &p, &cnd_diff, &hl_cnd_diff);
            CHECK(cnd_diff.op_select == 1 && cnd_diff.op_ge == 1 && str_contains(hl_cnd_diff, "select("));
            CHECK(str_contains(hl_cnd_diff, "xe_c[5]"));
        }
        program_destroy(&p);
        container_destroy(&c);
    }
    CHECK(cnd_opt.op_load < cnd_diff.op_load);
}

static void test_self_product_and_signed_zero() {
    // 1. Self-products that ARE bit-exact across all IEEE floats (including -0.0, NaNs, subnormals):
    //    Vec_Mul (vm=0x7), Vec_Mad (vm=0x7), Vec_Dp3 (0x7), Vec_Dp2_Add (0x3 + src2 reuse), Vec_Dst (.y), Sca_Muls
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;

        Instr mul = make_alu_vec(Vec_Mul, 0, 0x7);
        mul.alu.vec_src[0] = reg_op(1, 0, 1, 2, 0);
        mul.alu.vec_src[1] = reg_op(1, 0, 1, 2, 3);
        p.instrs.push(mul);

        Instr mad = make_alu_vec(Vec_Mad, 0, 0x7);
        mad.alu.vec_src[0] = reg_op(1, 0, 1, 2, 0);
        mad.alu.vec_src[1] = reg_op(1, 0, 1, 2, 3);
        mad.alu.vec_src[2] = reg_op(1, 0, 1, 2, 2);
        p.instrs.push(mad);

        Instr dp3 = make_alu_vec(Vec_Dp3, 0, 0x1);
        dp3.alu.vec_src[0] = reg_op(1, 0, 1, 2, 0);
        dp3.alu.vec_src[1] = reg_op(1, 0, 1, 2, 3);
        p.instrs.push(dp3);

        Instr dp2 = make_alu_vec(Vec_Dp2_Add, 0, 0x2);
        dp2.alu.vec_src[0] = reg_op(1, 0, 1, 2, 2);
        dp2.alu.vec_src[1] = reg_op(1, 0, 1, 3, 3);
        dp2.alu.vec_src[2] = reg_op(1, 0, 3, 3, 3);
        p.instrs.push(dp2);

        Instr dst = make_alu_vec(Vec_Dst, 0, 0xf);
        dst.alu.vec_src[0] = reg_op(1, 0, 1, 2, 0);
        dst.alu.vec_src[1] = reg_op(1, 0, 1, 0, 3); // same reg & matching .y; differing .z/.w
        p.instrs.push(dst);

        Instr smul = make_alu_vec(Vec_Op30, 0, 0);
        smul.alu.sca_op = Sca_Muls;
        smul.alu.sca_dest = 0;
        smul.alu.sca_mask = 0x8;
        smul.alu.sca_src_count = 1;
        smul.alu.sca_src[0] = reg_op(1, 2, 2, 0, 0);
        p.instrs.push(smul);

        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);

        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(st.ext_nmin == 0 && st.op_select == 0 && st.op_fmul == 6);
        CHECK(!str_contains(hl, " = or(") && !str_contains(hl, "select(") && !str_contains(hl, "== 0.0"));
        program_destroy(&p);
        container_destroy(&c);
    }

    // 2. Signed-zero negative control: x * (-x) MUST keep xmul (because (+0.0)*(-0.0) = -0.0 in IEEE vs +0.0 in Xenos)
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;
        Instr mul = make_alu_vec(Vec_Mul, 0, 0xf);
        mul.alu.vec_src[0] = reg_op(1);
        mul.alu.vec_src[1] = reg_op(1, 0, 1, 2, 3, 0, false, true);
        p.instrs.push(mul);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(st.ext_nmin == 1 && st.op_select == 1);
        CHECK(str_contains(hl, " = or(") && str_contains(hl, "select("));
        program_destroy(&p);
        container_destroy(&c);
    }

    // 3. Negative control: Sca_Muls with differing swizzles MUST keep xmul
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;
        Instr smul = make_alu_vec(Vec_Op30, 0, 0);
        smul.alu.sca_op = Sca_Muls;
        smul.alu.sca_dest = 0;
        smul.alu.sca_mask = 0x1;
        smul.alu.sca_src_count = 1;
        smul.alu.sca_src[0] = reg_op(1, 0, 1, 0, 0);
        p.instrs.push(smul);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(st.ext_nmin == 1 && st.op_select == 1 && str_contains(hl, "== 0.0"));
        program_destroy(&p);
        container_destroy(&c);
    }

    // 4. Duplicate Float_Def regression: first def is 2.0, last def contains 0.0 -> MUST keep xmul
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;
        c.float_defs.push(Float_Def{4, {f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f)}});
        c.float_defs.push(Float_Def{4, {f32_bits(0.0f), f32_bits(2.0f), f32_bits(2.0f), f32_bits(2.0f)}});
        Instr mul = make_alu_vec(Vec_Mul, 0, 0xf);
        mul.alu.vec_src[0] = reg_op(1);
        mul.alu.vec_src[1] = const_op(4);
        p.instrs.push(mul);
        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);
        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(st.ext_nmin == 1 && st.op_select == 1);
        CHECK(str_contains(hl, " = or(") && str_contains(hl, "select("));
        program_destroy(&p);
        container_destroy(&c);
    }
}

static void test_dead_ps_and_side_effect_results() {
    // 1. Dead ps + dead pure scalar op (Sca_Adds with sm=0) + Sca_Maxs passthrough + dead result selects
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;
        p.kills = true;

        // Dead Sca_Adds (sm == 0, no ps reader -> skipped completely)
        Instr dead_add = make_alu_vec(Vec_Op30, 0, 0);
        dead_add.alu.sca_op = Sca_Adds;
        dead_add.alu.sca_mask = 0;
        dead_add.alu.sca_src_count = 1;
        dead_add.alu.sca_src[0] = reg_op(1, 0, 1, 0, 0);
        p.instrs.push(dead_add);

        // Sca_Maxs passthrough (swizzle[0] == swizzle[1], writes r0.x -> no select)
        Instr smax = make_alu_vec(Vec_Op30, 0, 0);
        smax.alu.sca_op = Sca_Maxs;
        smax.alu.sca_dest = 0;
        smax.alu.sca_mask = 0x1;
        smax.alu.sca_src_count = 1;
        smax.alu.sca_src[0] = reg_op(1, 2, 2, 0, 0);
        p.instrs.push(smax);

        // Side-effect-only ops with unused results: Sca_Setp_Gt (sm=0), Vec_Setp_Gt_Push (vm=0), Vec_Kill_Gt (vm=0)
        Instr sp = make_alu_vec(Vec_Setp_Gt_Push, 0, 0);
        sp.alu.vec_src[0] = reg_op(1);
        sp.alu.vec_src[1] = reg_op(2);
        sp.alu.sca_op = Sca_Setp_Gt;
        sp.alu.sca_mask = 0;
        sp.alu.sca_src_count = 1;
        sp.alu.sca_src[0] = reg_op(1, 0, 0, 0, 0);
        p.instrs.push(sp);

        Instr vk = make_alu_vec(Vec_Kill_Gt, 0, 0);
        vk.alu.vec_src[0] = reg_op(1);
        vk.alu.vec_src[1] = reg_op(2);
        vk.alu.sca_op = Sca_Kills_Gt;
        vk.alu.sca_mask = 0;
        vk.alu.sca_src_count = 1;
        vk.alu.sca_src[0] = reg_op(1, 1, 0, 0, 0);
        p.instrs.push(vk);

        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);

        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(!program_reads_ps(&p));
        CHECK(!st.has_name_ps);
        CHECK(st.op_select == 0);
        CHECK(st.op_fadd == 0);  // dead Sca_Adds completely skipped
        CHECK(st.op_demote == 3); // 1 alpha test + Vec_Kill_Gt + Sca_Kills_Gt
        CHECK(!str_contains(hl, "xe_ps"));
        CHECK(!str_contains(hl, "select("));
        CHECK(count_substr(hl, " ? ") == pixel_ternaries);
        CHECK(count_substr(hl, "\txe_p0 =") == 2);
        CHECK(count_substr(hl, "discard;") == 3);
        program_destroy(&p);
        container_destroy(&c);
    }

    // 2. Vec_Max_A (vm=0 and vm=0x7 identical) & Sca_Max_As (sm=0 and sm=0x1 identical): update a0, zero selects
    {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 2;
        p.uses_a0 = true;

        Instr ma0 = make_alu_vec(Vec_Max_A, 0, 0);
        ma0.alu.vec_src[0] = reg_op(1);
        ma0.alu.vec_src[1] = const_op(9); // dead when vm == 0
        ma0.alu.sca_op = Sca_Max_As;
        ma0.alu.sca_mask = 0;
        ma0.alu.sca_src_count = 1;
        ma0.alu.sca_src[0] = reg_op(1, 0, 1, 0, 0);
        p.instrs.push(ma0);

        Instr ma1 = make_alu_vec(Vec_Max_A, 0, 0x7);
        ma1.alu.vec_src[0] = reg_op(1, 0, 1, 2, 3);
        ma1.alu.vec_src[1] = reg_op(1, 0, 1, 2, 0);
        ma1.alu.sca_op = Sca_Max_Asf;
        ma1.alu.sca_dest = 0;
        ma1.alu.sca_mask = 0x8;
        ma1.alu.sca_src_count = 1;
        ma1.alu.sca_src[0] = reg_op(1, 3, 3, 0, 0);
        p.instrs.push(ma1);

        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);

        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(!st.has_name_ps && st.op_select == 0 && st.op_ftos == 4);
        CHECK(!str_contains(hl, "xe_ps") && !str_contains(hl, "select(") && count_substr(hl, " ? ") == pixel_ternaries);
        CHECK(!str_contains(hl, "xe_c[9]"));
        CHECK(count_substr(hl, "\txe_a0 =") == 4);
        program_destroy(&p);
        container_destroy(&c);
    }

    // 3. Positive control: Sca_Adds_Prev / Sca_Retain_Prev with sm != 0 MUST keep ps and write it from Sca_Setp_Gt
    for (int kind = 0; kind < 2; kind++) {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;

        Instr setp = make_alu_vec(Vec_Op30, 0, 0);
        setp.alu.sca_op = Sca_Setp_Gt;
        setp.alu.sca_mask = 0; // result still needed for ps!
        setp.alu.sca_src_count = 1;
        setp.alu.sca_src[0] = reg_op(1, 0, 0, 0, 0);
        p.instrs.push(setp);

        Instr use_ps = make_alu_vec(Vec_Op30, 0, 0);
        use_ps.alu.sca_op = kind == 0 ? Sca_Adds_Prev : Sca_Retain_Prev;
        use_ps.alu.sca_dest = 0;
        use_ps.alu.sca_mask = 0x1;
        use_ps.alu.sca_src_count = kind == 0 ? 1 : 0;
        if (kind == 0) use_ps.alu.sca_src[0] = reg_op(1, 1, 0, 0, 0);
        p.instrs.push(use_ps);

        p.instrs.push(make_export_reg(0, 0));
        add_single_exec(&p);

        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(program_reads_ps(&p));
        CHECK(st.has_name_ps && st.op_select == 1);
        CHECK(str_contains(hl, "\tfloat xe_ps = 0.0;") && str_contains(hl, "\txe_ps =") && count_substr(hl, " ? ") > pixel_ternaries);
        program_destroy(&p);
        container_destroy(&c);
    }
}

static void test_vec_cube_and_fetch_store() {
    // 1. Vec_Cube skips unused vec_src[1]
    {
        Spv_Stats st_a = {}, st_b = {};
        Str hl_a = {}, hl_b = {};
        for (int k = 0; k < 2; k++) {
            Container c = {};
            Program p = {};
            c.stage = p.stage = Stage_Pixel;
            p.max_temp = 2;
            Instr cb = make_alu_vec(Vec_Cube, 0, 0xf);
            cb.alu.vec_src[0] = reg_op(1);
            cb.alu.vec_src[1] = k == 0 ? const_op(7) : reg_op(2);
            p.instrs.push(cb);
            p.instrs.push(make_export_reg(0, 0));
            add_single_exec(&p);
            translate_both(&c, &p, k == 0 ? &st_a : &st_b, k == 0 ? &hl_a : &hl_b);
            program_destroy(&p);
            container_destroy(&c);
        }
        CHECK(st_a.op_load == st_b.op_load);
        CHECK(!str_contains(hl_a, "xe_c[7]"));
        CHECK(str_eq(hl_a, hl_b));
    }

    // 2. Identity vs partial-identity vs swizzled vfetch store_fetch_result
    Spv_Stats vf_id = {}, vf_xyz = {}, vf_swz = {};
    Str hl_id = {}, hl_xyz = {}, hl_swz = {};
    const u32 swzs[3] = {make_dst_swz(0, 1, 2, 3), make_dst_swz(0, 1, 2, 7), make_dst_swz(1, 0, 2, 3)};
    for (int k = 0; k < 3; k++) {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Vertex;
        c.vertex_elements.push(Vertex_Element{});
        p.max_temp = 1;
        p.vfetch_count = 1;
        Instr vf = {};
        vf.kind = Instr_Vfetch;
        vf.vf.dst_reg = 1;
        vf.vf.dst_swz = swzs[k];
        p.instrs.push(vf);
        p.instrs.push(make_export_reg(EXPORT_VS_POSITION, 1));
        add_single_exec(&p);
        Spv_Stats *st = k == 0 ? &vf_id : (k == 1 ? &vf_xyz : &vf_swz);
        Str *hl = k == 0 ? &hl_id : (k == 1 ? &hl_xyz : &hl_swz);
        translate_both(&c, &p, st, hl);
        program_destroy(&p);
        container_destroy(&c);
    }
    CHECK(vf_id.op_construct == vf_swz.op_construct - 1);
    CHECK(vf_id.op_extract == vf_swz.op_extract - 4);
    CHECK(vf_xyz.op_construct == vf_swz.op_construct - 1);
    CHECK(vf_xyz.op_extract == vf_swz.op_extract - 4);
    CHECK(count_substr(hl_id, "float4(") == count_substr(hl_swz, "float4(") - 1);
    CHECK(count_substr(hl_xyz, "float4(") == count_substr(hl_swz, "float4(") - 1);

    // 3. Non-temp value (zero4 from Fetch_Get_Border_Frac) with identity / partial-identity dst_swz
    for (int k = 0; k < 2; k++) {
        Container c = {};
        Program p = {};
        c.stage = p.stage = Stage_Pixel;
        p.max_temp = 1;
        p.tfetch_count = 1;
        Instr tf = {};
        tf.kind = Instr_Tfetch;
        tf.tf.op = Fetch_Get_Border_Frac;
        tf.tf.dst_reg = 1;
        tf.tf.dst_swz = k == 0 ? make_dst_swz(0, 1, 2, 3) : make_dst_swz(0, 1, 2, 7);
        p.instrs.push(tf);
        p.instrs.push(make_export_reg(0, 1));
        add_single_exec(&p);
        Spv_Stats st = {};
        Str hl = {};
        translate_both(&c, &p, &st, &hl);
        CHECK(!str_contains(hl, "((float4)0.0)."));
        program_destroy(&p);
        container_destroy(&c);
    }
}

// These eight pixel shaders share one SPIR-V module. A DX12 optimisation
// applied to just the aliases seen in one map splits the full shader pack.
static void test_dxil_foliage_aliases() {
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Pixel;
    p.max_temp = 1;
    p.tfetch_count = 2;
    Instr read = {};
    read.kind = Instr_Tfetch;
    read.tf.op = Fetch_Texture_Fetch;
    read.tf.use_comp_lod = true;
    read.tf.dimension = 1;
    read.tf.src_swz = 4;
    read.tf.dst_reg = 1;
    read.tf.dst_swz = 0x688;
    read.tf.min_filter = read.tf.mag_filter = 3;
    read.tf.aniso_filter = 7;
    p.instrs.push(read);
    read.tf.const_index = 2;
    p.instrs.push(read);
    p.instrs.push(make_export_reg(0, 1));
    add_single_exec(&p);

    const u64 aliases[] = {0x04986fedc59de34bull, 0x0f0676fa673434daull, 0x268c2b11f03d3969ull, 0x27f5531a7019e79aull,
                           0x48281e2ba87b57deull, 0x774257f4dcbfb340ull, 0x777ca432a8fff519ull, 0x85d0fabbc5663b3cull};
    HLSL_Result first = translate_hlsl(&c, &p, true, aliases[0]);
    CHECK(!first.error.n && first.opaque_text.n);
    CHECK(!str_eq(first.text, translate_hlsl(&c, &p, true).text));
    for (u64 hash : aliases) {
        HLSL_Result alias = translate_hlsl(&c, &p, true, hash);
        CHECK(!alias.error.n && str_eq(alias.text, first.text));
        CHECK(str_eq(alias.opaque_text, first.opaque_text));
    }
    program_destroy(&p);
    container_destroy(&c);
}

static void test_loop_relative_and_control_flow() {
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Pixel;
    p.max_temp = 2;
    p.temp_rel = true;
    p.const_rel = true;
    p.uses_aL = true;
    p.uses_pred = true;
    p.has_labels = true;

    // cf[0]: loop_start (loop_id=0, address=3)
    // cf[1]: exec (predicated mov on r[aL] + self-product mul on c[aL])
    // cf[2]: loop_end (loop_id=0, address=1)
    // cf[3]: exec_end (export oC0)
    Instr mov = make_alu_vec(Vec_Max, 0, 0xf);
    mov.alu.vec_dest_rel = true;
    mov.alu.predicated = true;
    mov.alu.pred_condition = true;
    mov.alu.vec_src[0] = reg_op(0, 0, 1, 2, 3, 1);
    mov.alu.vec_src[1] = reg_op(0, 0, 1, 2, 3, 1);
    p.instrs.push(mov);

    Instr sq = make_alu_vec(Vec_Mul, 1, 0x7);
    sq.alu.vec_src[0] = const_op(0, 0, 1, 2, 0, 1);
    sq.alu.vec_src[1] = const_op(0, 0, 1, 2, 3, 1);
    p.instrs.push(sq);

    p.instrs.push(make_export_reg(0, 1));

    Cf cf0 = {};
    cf0.op = Cf_Loop_Start;
    cf0.loop_id = 16;
    cf0.address = 3;
    Cf cf1 = {};
    cf1.op = Cf_Exec;
    cf1.count = 2;
    Cf cf2 = {};
    cf2.op = Cf_Loop_End;
    cf2.loop_id = 16;
    cf2.address = 1;
    Cf cf3 = {};
    cf3.op = Cf_Exec_End;
    cf3.count = 1;

    p.cf.push(cf0);
    p.cf.push(cf1);
    p.cf.push(cf2);
    p.cf.push(cf3);
    p.exec_first.push(-1);
    p.exec_first.push(0);
    p.exec_first.push(-1);
    p.exec_first.push(2);
    p.labels.push(false);
    p.labels.push(true);
    p.labels.push(false);
    p.labels.push(true);

    Spv_Stats st5 = {}, st6 = {};
    Str hl = {};
    translate_both(&c, &p, &st5, &hl, &st6);
    Result spv7 = translate(&c, &p, ABI_VERSION_VIEWS);
    CHECK(spv7.error.n == 0);
    Spv_Stats st7 = inspect_guest_ops(spv7.words, c.stage);

    CHECK(st5.op_loop_merge == 1 && st6.op_loop_merge == 1 && st7.op_loop_merge == 1);
    CHECK(st5.op_select == 0 && st5.ext_nmin == 0 && !st5.has_name_ps);
    CHECK(st6.op_select == 0 && st6.ext_nmin == 0 && !st6.has_name_ps);
    CHECK(st7.op_select == 0 && st7.ext_nmin == 0 && !st7.has_name_ps);
    CHECK(str_contains(hl, "[loop] while (true) {") && str_contains(hl, "if (xe_p0) {"));
    CHECK(str_contains(hl, "float4 r[") && !str_contains(hl, "select(") && !str_contains(hl, "xe_ps"));

    program_destroy(&p);
    container_destroy(&c);
}

int main() {
    measure_pixel_io();
    temp_reset();
    test_unit_helpers();
    temp_reset();
    test_mov_and_cnd_elision();
    temp_reset();
    test_self_product_and_signed_zero();
    temp_reset();
    test_dead_ps_and_side_effect_results();
    temp_reset();
    test_vec_cube_and_fetch_store();
    temp_reset();
    test_dxil_foliage_aliases();
    temp_reset();
    test_loop_relative_and_control_flow();
    temp_reset();
    printf("xenos_shared_opt: all checks passed\n");
    return 0;
}
