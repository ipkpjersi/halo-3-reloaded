"""Check DX12 memory policy, bloom coverage, pack selection and synthetic DXIL shaders without game files or a GPU."""
from pathlib import Path
import subprocess
import tempfile

TOOLS = Path(__file__).resolve().parents[1]
DRIVER = r"""
#define TOOL_LIBRARY
#include "xenos.h"
#include "../../shaders/xenos_spirv_abi.h"
#include <assert.h>
#include <initializer_list>
using namespace xenos;

// Compare which arm executes with the original jump program. One loop
// iteration suffices because every arm must reach the same loop end.
struct Path {
    Program *p;
    Str err;
    unsigned inputs, visited;
    bool active;
    Sw_Token sw_if_not_begin(Cf *cf) {
        Sw_Token saved = {};
        saved.v[0] = active;
        active = active && !(inputs & (1u << cf->bool_index));
        return saved;
    }
    void sw_if_end(Sw_Token s) { active = s.v[0]; }
    Sw_Token sw_if_not_else_begin(Cf *cf) { return sw_if_not_begin(cf); }
    void sw_if_else_middle(Sw_Token s) { active = s.v[0] && !active; }
    void sw_if_else_end(Sw_Token s) { sw_if_end(s); }
    Sw_Token sw_loop_begin(Cf *) { return {}; }
    void sw_loop_end(Cf *, Sw_Token) { assert(active); }
    void sw_emit_cf(Cf *, isize i) { if (active) visited |= 1u << i; }
};

static void shared_loop_exit() {
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Vertex;
    p.has_labels = p.memexport = true;
    for (unsigned i = 0; i <= 10; ++i) {
        Cf f = {};
        f.op = Cf_Nop;
        if (i == 0) { f.op = Cf_Loop_Start; f.address = 10; }
        if (i == 1 || i == 2 || i == 5 || i == 7) {
            f.op = Cf_Cond_Jmp;
            f.address = i == 1 ? 8 : i == 2 ? 6 : 9;
            f.bool_index = i == 2;
            f.condition = true;
            f.unconditional = i >= 5;
        }
        if (i == 9) { f.op = Cf_Loop_End; f.address = 1; }
        if (i == 10) f.op = Cf_Exec_End;
        p.cf.push(f);
        p.exec_first.push(0);
        p.labels.push(i == 1 || i == 6 || i == 8 || i == 9 || i == 10);
    }
    for (unsigned inputs = 0; inputs < 4; ++inputs) {
        Path path = {&p, {}, inputs, 0, true};
        unsigned expected = 1u << 10;
        for (unsigned pc = 1; pc < 9;) {
            const auto &f = p.cf[pc];
            if (f.op != Cf_Cond_Jmp) expected |= 1u << pc;
            if (f.op == Cf_Cond_Jmp && (f.unconditional || (inputs & (1u << f.bool_index)))) pc = f.address;
            else ++pc;
        }
        assert(!structure_walk(&path, 0, p.cf.len, false));
        assert(structure_walk(&path, 0, p.cf.len, true, true) && path.visited == expected);
    }
    auto loop = translate_hlsl(&c, &p, true);
    assert(!loop.error.n && !str_contains(loop.text, "xe_pc") && str_contains(loop.text, "[loop]"));
    auto legacy = translate_hlsl(&c, &p);
    assert(str_contains(legacy.text, "switch (xe_pc)"));
    assert(str_contains(loop.text, "uint4 words = bits;") && !str_contains(loop.text, "p2101010"));
    assert(str_contains(legacy.text, "p2101010"));
    assert(write_entire_file(S("pack-dxil.hlsl"), loop.text));
    assert(write_entire_file(S("pack-reference.hlsl"), legacy.text));
    const u64 update_hash = 0x9b47717aa6a9df19ull;
    assert(!translate_hlsl(&c, &p, true, update_hash).layout_text.n);
    c.vertex_elements.resize(11);
    assert(translate_hlsl(&c, &p, true, update_hash).layout_text.n);
    assert(!translate_hlsl(&c, &p, true, update_hash + 1).layout_text.n);
    assert(!translate_hlsl(&c, &p, false, update_hash).layout_text.n);
    Float_Def def = {};
    def.reg = 180;
    c.float_defs.push(def);
    assert(!translate_hlsl(&c, &p, true, update_hash).layout_text.n);
    c.float_defs.len = c.vertex_elements.len = 0;
    p.cf[5].address = 10; // exits the loop
    assert(str_contains(translate_hlsl(&c, &p, true).text, "switch (xe_pc)"));
    p.cf[5].address = 9;
    p.cf[7].unconditional = false;
    assert(str_contains(translate_hlsl(&c, &p, true).text, "switch (xe_pc)"));
}

int main() {
    shared_loop_exit();
    Container c = {};
    Program p = {};
    c.stage = p.stage = Stage_Pixel;
    Cf cf = {};
    cf.op = Cf_Exec_End;
    cf.count = 1;
    p.cf.push(cf);
    p.exec_first.push(0);
    Instr out = {};
    out.kind = Instr_Alu;
    out.alu.is_export = true;
    out.alu.vec_op = Vec_Add;
    out.alu.sca_op = Sca_Retain_Prev;
    out.alu.vec_mask = 15;
    p.instrs.push(out);

    auto normal = translate_hlsl(&c, &p);
    auto pair = translate_hlsl(&c, &p, true);
    assert(!normal.error.n && !pair.error.n && !normal.opaque_text.n);
    assert(str_eq(normal.text, pair.text) && pair.opaque_text.n);
    assert(write_entire_file(S("tested.hlsl"), pair.text));
    assert(write_entire_file(S("opaque.hlsl"), pair.opaque_text));
    p.instrs[0].alu.vec_op = Vec_Mul;
    p.instrs[0].alu.vec_src[1].reg = 1;
    auto product = translate_hlsl(&c, &p, true);
    assert(!product.error.n && str_contains(product.text, "select(min(abs("));
    assert(!str_contains(translate_hlsl(&c, &p).text, "select(min(abs("));
    assert(write_entire_file(S("product.hlsl"), product.opaque_text));
    assert(product.meta.module_meta.direct_float_mask[0] == 3u);
    for (int i = 1; i < 8; ++i) assert(!product.meta.module_meta.direct_float_mask[i]);
    p.instrs[0].alu.vec_src[1].rel = 2;
    auto varying = translate_hlsl(&c, &p, true);
    assert(!varying.error.n && str_contains(varying.text, "xe_c[clamp("));
    for (auto bits : varying.meta.module_meta.direct_float_mask) assert(bits == ~0u);
    p.instrs[0].alu.vec_src[1].rel = 0;
    {
        Container vc = {};
        vc.stage = p.stage = Stage_Vertex;
        vc.vertex_elements.resize(11);
        p.memexport = true;
        auto &addr = p.instrs[0].alu;
        addr.vec_op = Vec_Mad;
        addr.vec_dest = EXPORT_ADDRESS;
        addr.vec_src[2].reg = 160;
        for (unsigned j = 0; j < 4; ++j) addr.vec_src[2].swizzle[j] = j;
        auto update = translate_hlsl(&vc, &p, true, 0x9b47717aa6a9df19ull);
        assert(!update.error.n && str_contains(update.layout_text, "asfloat(0x4B072602u)"));
        assert(str_contains(update.layout_text, " = or(") && !str_contains(update.text, " = or("));
        assert(str_contains(update.text, "select(min(abs("));
        p.stage = Stage_Pixel;
        p.memexport = false;
    }
    p.instrs[0] = out;
    auto original_only = [&] {
        auto r = translate_hlsl(&c, &p, true);
        assert(!r.error.n && r.text.n && !r.opaque_text.n);
    };
    p.kills = true;
    original_only();
    p.kills = false;
    p.memexport = true;
    original_only();
    p.memexport = false;
    p.instrs[0].alu.vec_dest = 1;
    original_only();
    p.instrs[0] = out;
    out.alu.vec_dest = EXPORT_PS_DEPTH;
    p.instrs.push(out);
    p.cf[0].count = 2;
    original_only();

    c.stage = p.stage = Stage_Vertex;
    c.vertex_elements.push(Vertex_Element{});
    p.max_temp = 1;
    p.vfetch_count = 1;
    Instr read = {};
    read.kind = Instr_Vfetch;
    read.vf.dst_reg = 1;
    read.vf.dst_swz = 0x688;
    out.alu.vec_dest = EXPORT_VS_POSITION;
    out.alu.vec_src[0].is_temp = true;
    out.alu.vec_src[0].reg = 1;
    for (int i = 0; i < 4; ++i) out.alu.vec_src[0].swizzle[i] = i;
    p.instrs[0] = read;
    p.instrs[1] = out;
    p.instrs[0].address = 31; // no patch list entry, generic fetch only
    auto vertex = translate_hlsl(&c, &p, true);
    assert(!vertex.error.n && write_entire_file(S("vertex.hlsl"), vertex.text));
    assert(!str_contains(translate_hlsl(&c, &p).text, "xe_load_element"));
    // Common mesh declarations must retain the generic path for the same
    // shader bound to a different type, endian, or partial last vertex.
    c.vertex_elements.push(Vertex_Element{1, Usage_Texcoord, 0, 0});
    c.vertex_elements.push(Vertex_Element{2, Usage_Normal, 0, 0});
    for (u32 i = 0; i < 3; ++i) {
        p.instrs[0].address = i;
        auto mesh = translate_hlsl(&c, &p, true);
        assert(!mesh.error.n && str_contains(mesh.text, "xe_load_element("));
        assert(str_contains(mesh.text, i == 0 ? ".z == 26u" : i == 1 ? ".z == 25u" : ".z == 17u"));
        assert(str_contains(mesh.text, i == 0 ? ".z - 8u" : ".z - 4u"));
        assert(str_contains(mesh.text, "xe_endian_swap("));
        assert(write_entire_file(tfmt("mesh%d.hlsl", i), mesh.text));
        auto foliage = translate_hlsl(&c, &p, true, 0xa718e9393e8cc4fdull);
        assert(!foliage.error.n && str_eq(foliage.text, mesh.text) && foliage.layout_text.n);
        assert(!str_contains(foliage.layout_text, " = xe_element["));
        assert(str_contains(foliage.text, "SV_ClipDistance") && str_contains(foliage.text, "dot(xe_position, xe_clip_planes"));
        assert(!str_contains(foliage.layout_text, "SV_ClipDistance") && !str_contains(foliage.layout_text, "dot(xe_position, xe_clip_planes"));
        assert(str_contains(foliage.layout_text, "xe_load_element("));
        assert(str_contains(foliage.layout_text, "words >= 2u && n == 2u"));
        assert(!str_contains(foliage.layout_text, ", xe_denominator["));
        assert(!str_contains(foliage.text, "words >= 2u && n == 2u"));
        assert(write_entire_file(tfmt("fixed%d.hlsl", i), foliage.layout_text));
        assert(!translate_hlsl(&c, &p, true, 0xa718e9393e8cc4fcull).layout_text.n);
        assert(!translate_hlsl(&c, &p, false, 0xa718e9393e8cc4fdull).layout_text.n);
    }
    c.vertex_elements.len = 1;
    p.instrs[0].address = 0;
    c.vertex_elements[0].usage = Usage_Color;
    auto renamed = translate_hlsl(&c, &p, true);
    c.vertex_elements[0].usage = Usage_Position;
    assert(str_eq(renamed.text, translate_hlsl(&c, &p, true).text));

    // A single jump chooses between two exits. The first arm fetches
    // a vertex, the other exports its input directly.
    Program split = {};
    split.stage = Stage_Vertex;
    split.max_temp = 1;
    split.vfetch_count = 1;
    split.has_labels = true;
    Cf jump = {};
    jump.op = Cf_Cond_Jmp;
    jump.address = 2;
    jump.condition = true;
    split.cf.push(jump);
    split.cf.push(p.cf[0]);
    split.cf.push(cf);
    split.instrs.push(read);
    split.instrs.push(out);
    out.alu.vec_src[0].reg = 0;
    split.instrs.push(out);
    split.exec_first.push(-1);
    split.exec_first.push(0);
    split.exec_first.push(2);
    split.labels.push(false);
    split.labels.push(false);
    split.labels.push(true);
    auto fork = translate_hlsl(&c, &split, true);
    assert(!fork.error.n && !str_contains(fork.text, "xe_pc") && str_contains(fork.text, "} else {"));
    assert(write_entire_file(S("fork.hlsl"), fork.text));
    assert(str_contains(translate_hlsl(&c, &split).text, "switch (xe_pc)"));
    split.cf[1].op = Cf_Cond_Exec_End;
    assert(str_contains(translate_hlsl(&c, &split, true).text, "switch (xe_pc)"));
    split.cf[1].op = Cf_Exec_End;
    split.cf[2] = jump;
    split.cf[2].address = 1;
    split.labels[1] = true;
    assert(str_contains(translate_hlsl(&c, &split, true).text, "switch (xe_pc)"));

    c.stage = p.stage = Stage_Pixel;
    p.vfetch_count = 0;
    p.tfetch_count = 1;
    read.kind = Instr_Tfetch;
    read.tf.op = Fetch_Texture_Fetch;
    read.tf.use_comp_lod = true;
    read.tf.dimension = 1;
    read.tf.src_swz = 4;
    read.tf.dst_reg = 1;
    read.tf.dst_swz = 0x688;
    p.instrs[0] = read;
    p.instrs[1].alu.vec_dest = 0;
    assert(!str_contains(translate_hlsl(&c, &p).text, "xe_fetch_derived[0].zw"));
    auto sample = translate_hlsl(&c, &p, true);
    assert(!sample.error.n && write_entire_file(S("sample.hlsl"), sample.opaque_text));
    const char *zero = "xe_out.oC0.w = 0.0;";
    assert(!sample.layout_text.n && !str_contains(sample.text, zero));
    for (auto hash : {0x7bcdaa495e6914d5ull, 0xa7d978f08a6f13f8ull, 0xef37fa07505be607ull}) {
        auto cutout = translate_hlsl(&c, &p, true, hash);
        assert(str_eq(cutout.text, sample.text) && str_eq(cutout.opaque_text, sample.opaque_text));
        assert(str_contains(cutout.layout_text, zero) && str_contains(cutout.layout_text, "discard;"));
        assert(str_index(cutout.layout_text, "discard;") < str_index(cutout.layout_text, zero));
        assert(!str_contains(cutout.layout_text, "abs(r1.w)"));
        assert(!translate_hlsl(&c, &p, false, hash).layout_text.n);
    }
    p.max_temp = 2;
    p.instrs[0].tf.src_reg = 2;
    p.instrs[0].tf.dst_reg = 0;
    for (auto hash : {0xa7d978f08a6f13f8ull, 0xef37fa07505be607ull}) {
        auto grass = translate_hlsl(&c, &p, true, hash);
        Str s = grass.layout_text;
        assert(!grass.error.n && str_contains(s, "abs(r1.w)") && str_contains(s, " + r2.w) * asfloat(0x3FD55555u)"));
        assert(str_index(s, "xe_fetch_derived[0].x & 8u") >= 0);
        assert(str_index(s, "xe_fetch_derived[0].x & 8u") < str_index(s, "discard;"));
        assert(str_index(s, "discard;") < str_index(s, "r0 = t"));
        assert(str_contains(s, "xe_alpha_test.x == 6u") && str_contains(s, "xe_fetch_derived[0].y == 0x3f800000u"));
        assert(str_contains(s, "xe_fetch_derived[0].x == 0u || xe_fetch_derived[0].x == 7u"));
        assert(str_contains(s, "xe_cutout(xe_in, xe_front_face, false)"));
        assert(!str_contains(grass.text, "abs(r1.w)"));
    }
    p.max_temp = 1;
    p.instrs[0] = read;
    p.instrs[0].tf.offset_x = -3;
    p.instrs[0].tf.unnormalized = true;
    auto offset = translate_hlsl(&c, &p, true);
    assert(!offset.error.n && write_entire_file(S("offset.hlsl"), offset.opaque_text));

    uint32_t slots[] = {0, 128, 1, 129, 2, 130};
    uint64_t handles[] = {21, 31, 22, 32, 21, 31};
    assert(xe_shared_sample_flags(6, slots, handles) == XE_SYS_FLAG_SHARED_SAMPLE_02);
    assert(!xe_shared_sample_flags(5, slots, handles));
    for (unsigned i = 0; i < 6; ++i) {
        ++slots[i];
        assert(!xe_shared_sample_flags(6, slots, handles));
        --slots[i];
        if (i == 2 || i == 3) continue;
        ++handles[i];
        assert(!xe_shared_sample_flags(6, slots, handles));
        --handles[i];
    }
    // Model the two plain reads in the known straight-line program. A
    // different shader, bias, or texture coordinate mode cannot opt in.
    const u64 foliage = 0xd61978a5de8e3932ull;
    read.tf.min_filter = read.tf.mag_filter = 3;
    read.tf.aniso_filter = 7;
    p.instrs[0] = read;
    read.tf.const_index = 2;
    p.instrs[1] = read;
    p.tfetch_count = 2;
    p.cf[0].count = 3;
    out.alu.vec_dest = 0;
    out.alu.vec_src[0].is_temp = true;
    out.alu.vec_src[0].reg = 1;
    p.instrs.push(out);
    auto paired = translate_hlsl(&c, &p, true, foliage);
    assert(!paired.error.n && str_contains(paired.text, "asuint(xe_c[235])"));
    assert(str_contains(paired.text, "xe_f[0].z != xe_f[3].z"));
    assert(paired.meta.module_meta.direct_float_mask[99 / 32] & (1u << (99 % 32)));
    assert(paired.meta.module_meta.direct_float_mask[235 / 32] & (1u << (235 % 32)));
    assert((paired.meta.module_meta.fetch_rows[0] & 27u) == 27u);
    assert((paired.meta.module_meta.fetch_rows[1] & (5u << 16)) == (5u << 16));
    assert(write_entire_file(S("paired.hlsl"), paired.opaque_text));
    assert(!str_contains(translate_hlsl(&c, &p, true).text, "asuint(xe_c[235])"));
    assert(!str_contains(translate_hlsl(&c, &p, false, foliage).text, "asuint(xe_c[235])"));
    p.instrs[1].tf.lod_bias = 1;
    assert(!str_contains(translate_hlsl(&c, &p, true, foliage).text, "asuint(xe_c[235])"));
    p.instrs[1].tf.lod_bias = 0;
    p.instrs[0].tf.unnormalized = true;
    assert(!str_contains(translate_hlsl(&c, &p, true, foliage).text, "asuint(xe_c[235])"));

    // Independent normal and opacity fetches. Only the recognised DXIL
    // shader with alpha testing may move the normal past the discard.
    p.instrs[0].tf.unnormalized = false;
    p.tfetch_count = 3;
    p.cf[0].count = 4;
    read.tf.const_index = 1;
    read.tf.src_reg = read.tf.dst_reg = 3;
    read.tf.dst_swz = 0xe88;
    p.instrs[1] = read;
    read.tf.const_index = 2;
    read.tf.src_reg = read.tf.dst_reg = 0;
    read.tf.dst_swz = 0x7ff;
    p.instrs[2] = read;
    out.alu.vec_op = Vec_Max;
    out.alu.vec_src[0].reg = 0;
    out.alu.vec_src[1] = out.alu.vec_src[0];
    p.instrs.push(out);
    auto early = translate_hlsl(&c, &p, true, foliage);
    const char *normal_read = "xe_tf1_2d.Sample(";
    const char *opacity_read = "xe_tf2_2d.Sample(";
    assert(!early.error.n && str_index(early.text, opacity_read) >= 0);
    assert(str_index(early.text, opacity_read) < str_index(early.text, "discard;"));
    assert(str_index(early.text, "discard;") < str_index(early.text, normal_read));
    assert(str_contains(early.text, "xe_fetch_derived[2].x & 8u"));
    assert(str_contains(early.text, "xe_fetch_derived[1].x & 7u"));
    assert(str_contains(early.text, "precise float4 c = g * 255.0"));
    assert(!str_contains(translate_hlsl(&c, &p).text, "precise float4 c = g * 255.0"));
    assert(str_index(early.opaque_text, normal_read) < str_index(early.opaque_text, opacity_read));
    for (auto hash : {0x04986fedc59de34bull, 0x774257f4dcbfb340ull, 0x777ca432a8fff519ull}) {
        assert(str_eq(translate_hlsl(&c, &p, true, hash).text, early.text));
        assert(!str_contains(translate_hlsl(&c, &p, false, hash).text, "asuint(xe_c[235])"));
    }
    p.instrs[0].tf.dst_reg = 2;
    p.instrs[0].tf.dst_swz = 0xe88;
    auto albedo = translate_hlsl(&c, &p, true, foliage);
    assert(str_index(albedo.text, "xe_tf0_2d.Sample(") < str_index(albedo.text, "discard;"));
    assert(str_index(albedo.text, "discard;") < str_index(albedo.text, "xe_fetch_derived[0].x & 7u"));
    assert(str_index(albedo.opaque_text, "xe_fetch_derived[0].x & 7u") < str_index(albedo.opaque_text, normal_read));
    p.instrs[0].tf.dst_reg = 1;
    p.instrs[0].tf.dst_swz = 0x688;
    assert(!str_contains(early.opaque_text, "discard;"));
    assert(write_entire_file(S("early.hlsl"), early.text));
    auto late = [&](const HLSL_Result &s) {
        assert(!s.error.n && str_index(s.text, normal_read) >= 0);
        assert(str_index(s.text, normal_read) < str_index(s.text, "discard;"));
    };
    late(translate_hlsl(&c, &p, false, foliage));
    late(translate_hlsl(&c, &p, true));
    p.instrs[2].tf.src_reg = 3;
    late(translate_hlsl(&c, &p, true, foliage));
}
"""


def check_packing(tmp):
    # Specialise each packer for every legal format and an arbitrary input.
    # Require DXC to simplify the XOR of all four packed words to zero,
    # including lanes a later endian permutation can move to the first word.
    code = ["RWByteAddressBuffer result : register(u0);",
            "cbuffer Inputs : register(b0) { float4 value; };"]
    for variant in ("reference", "dxil"):
        body = (tmp / f"pack-{variant}.hlsl").read_text()
        begin = body.index("uint4 bits = asuint(vv);")
        end = body.index("uint e32 = (endian", begin)
        code += [f"uint4 pack_{variant}(uint format, uint numfmt, float4 vv) {{",
                 body[begin:end], "return words;", "}"]
    code += ["[numthreads(1,1,1)] void main() {"]
    n = 0
    for fmt in (6, 7, 25, 26, 31, 32, 36, 37, 38):
        for mode in range(4 if fmt < 31 else 1):
            args = f"({fmt}u, {mode}u, value)"
            code.append(f"result.Store4({n * 16}, pack_reference{args} ^ pack_dxil{args});")
            n += 1
    (tmp / "packer.hlsl").write_text("\n".join(code + ["}"]))
    subprocess.run(["dxc", "-T", "cs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                    "-Fo", "packer.dxil", "-Fc", "packer.asm", "packer.hlsl"], cwd=tmp, check=True)
    body = (tmp / "packer.asm").read_text().split("define void @main()")[1].split("ret void")[0]
    stores = [line for line in body.splitlines() if "call void @dx.op.bufferStore" in line]
    assert len(stores) == n
    assert all("i32 0, i32 0, i32 0, i32 0, i8 15" in s for s in stores)

    # The same packed words must reach one raw UAV store of the selected
    # width. Keep the address dynamic and only four-byte aligned.
    source = (tmp / "pack-dxil.hlsl").read_text()
    helper = source[source.index("void xe_memexport_write"):source.index("void xe_memexport_store")]
    (tmp / "writes.hlsl").write_text(helper + """
RWByteAddressBuffer dst : register(u0);
cbuffer Inputs : register(b0) { uint4 data; uint address; };
[numthreads(1,1,1)] void main() {
    xe_memexport_write(dst, address, 1u, data);
    xe_memexport_write(dst, address + 4u, 2u, data);
    xe_memexport_write(dst, address + 12u, 4u, data);
}
""")
    subprocess.run(["dxc", "-T", "cs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                    "-Fo", "writes.dxil", "-Fc", "writes.asm", "writes.hlsl"], cwd=tmp, check=True)
    stores = [s for s in (tmp / "writes.asm").read_text().splitlines() if "call void @dx.op.bufferStore" in s]
    assert len(stores) == 3 and all(f"i8 {mask})" in s for s, mask in zip(stores, (1, 3, 15)))


def main():
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        src = TOOLS / "xenos_spirv"
        exe = tmp / "test.exe"
        for test in ("d3d12_memory.cpp", "d3d12_particles.cpp", "xenos_bloom.cpp", "dxil_pack.cpp"):
            subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-I", TOOLS.parents[1] / "include",
                            TOOLS / "tests" / test, "-o", exe], cwd=tmp, check=True)
            subprocess.run([exe], cwd=tmp, check=True)
        (tmp / "test.cpp").write_text(DRIVER)
        subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-fno-exceptions",
                        "-fno-rtti", "-I", src, "test.cpp", *sorted(src.glob("*.cpp")), "-o", exe],
                       cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
        check_packing(tmp)
        for name in ("tested", "opaque", "sample", "offset", "product", "paired", "early"):
            subprocess.run(["dxc", "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                            "-Fo", name + ".dxil", "-Fc", name + ".asm", name + ".hlsl"], cwd=tmp, check=True)
            asm = (tmp / (name + ".asm")).read_text()
            assert ("call void @dx.op.discard" in asm) == (name in ("tested", "early"))
            assert "call void @dx.op.storeOutput" in asm
            if name == "paired":
                body = asm.split("define void @main()")[1].split("ret void")[0]
                samples = body.split("call %dx.types.ResRet.f32 @dx.op.sample.f32")
                assert len(samples) == 3 and "br i1" in samples[1] and "phi float" in samples[2]
            if name == "product":
                assert "FMin" in asm and "fmul" in asm
            if name in ("sample", "offset"):
                assert "xe_fetch_derived[0].zw" in (tmp / (name + ".hlsl")).read_text()
                body = asm.split("define void @main()")[1]
                assert body.index("br i1") < body.index("fdiv") < body.index("@dx.op.sample")
        subprocess.run(["dxc", "-T", "vs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                        "-Fo", "vertex.dxil", "-Fc", "vertex.asm", "vertex.hlsl"], cwd=tmp, check=True)
        asm = (tmp / "vertex.asm").read_text().split("define void @main()")[1].split("ret void")[0]
        # Each LoadN has its own branch. No vertex runs the old four consecutive loads.
        loads = asm.split("@dx.op.bufferLoad.i32")
        assert len(loads) == 5 and all("br " in block for block in loads[1:-1])
        assert "legacyF16ToF32" in asm and "dx.controlflow.hints" in asm
        assert "alloca " not in asm
        assert "ashr i32" in asm and "lshr i32" in asm
        for i in range(3):
            name = f"mesh{i}"
            subprocess.run(["dxc", "-T", "vs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                            "-Fo", name + ".dxil", "-Fc", name + ".asm", name + ".hlsl"], cwd=tmp, check=True)
            mesh = (tmp / (name + ".asm")).read_text().split("define void @main()")[1].split("ret void")[0]
            assert mesh.count("@dx.op.bufferLoad.i32") == 5 and "alloca " not in mesh
            assert "legacyF16ToF32" in mesh and "dx.controlflow.hints" in mesh
            name = f"fixed{i}"
            subprocess.run(["dxc", "-T", "vs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                            "-Fo", name + ".dxil", "-Fc", name + ".asm", name + ".hlsl"], cwd=tmp, check=True)
            fixed = (tmp / (name + ".asm")).read_text().split("define void @main()")[1].split("ret void")[0]
            assert "legacyF16ToF32" not in fixed and "alloca " not in fixed
            # A position can end on one or two complete words. UV and
            # normal are one-word fields even on a truncated last vertex.
            assert fixed.count("@dx.op.bufferLoad.i32") == (2 if i == 0 else 1)
            assert len(fixed) < len(mesh)
        subprocess.run(["dxc", "-T", "vs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                        "-Fo", "fork.dxil", "-Fc", "fork.asm", "fork.hlsl"], cwd=tmp, check=True)
        assert "switch i32" not in (tmp / "fork.asm").read_text()
    print("DX12 memory, bloom, DXIL shader and pack checks passed")


if __name__ == "__main__":
    main()
