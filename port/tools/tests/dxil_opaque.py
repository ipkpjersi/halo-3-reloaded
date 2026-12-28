"""Check DX12 memory policy, bloom coverage, pack selection and synthetic DXIL shaders without game files or a GPU."""
from pathlib import Path
import subprocess
import tempfile

TOOLS = Path(__file__).resolve().parents[1]
DRIVER = r"""
#define TOOL_LIBRARY
#include "xenos.h"
#include <assert.h>
using namespace xenos;

int main() {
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
    p.instrs[0].tf.offset_x = -3;
    p.instrs[0].tf.unnormalized = true;
    auto offset = translate_hlsl(&c, &p, true);
    assert(!offset.error.n && write_entire_file(S("offset.hlsl"), offset.opaque_text));
}
"""


def main():
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        src = TOOLS / "xenos_spirv"
        exe = tmp / "test.exe"
        for test in ("d3d12_memory.cpp", "xenos_bloom.cpp", "dxil_pack.cpp"):
            subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-I", TOOLS.parents[1] / "include",
                            TOOLS / "tests" / test, "-o", exe], cwd=tmp, check=True)
            subprocess.run([exe], cwd=tmp, check=True)
        (tmp / "test.cpp").write_text(DRIVER)
        subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-fno-exceptions",
                        "-fno-rtti", "-I", src, "test.cpp", *sorted(src.glob("*.cpp")), "-o", exe],
                       cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
        for name in ("tested", "opaque", "sample", "offset", "product"):
            subprocess.run(["dxc", "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                            "-Fo", name + ".dxil", "-Fc", name + ".asm", name + ".hlsl"], cwd=tmp, check=True)
            asm = (tmp / (name + ".asm")).read_text()
            assert ("call void @dx.op.discard" in asm) == (name == "tested")
            assert "call void @dx.op.storeOutput" in asm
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
        subprocess.run(["dxc", "-T", "vs_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                        "-Fo", "fork.dxil", "-Fc", "fork.asm", "fork.hlsl"], cwd=tmp, check=True)
        assert "switch i32" not in (tmp / "fork.asm").read_text()
    print("DX12 memory, bloom, DXIL shader and pack checks passed")


if __name__ == "__main__":
    main()
