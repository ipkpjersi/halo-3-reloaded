"""Translate a small synthetic pixel shader and inspect both DXIL programs. No game files or GPU."""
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
}
"""


def main():
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        src = TOOLS / "xenos_spirv"
        exe = tmp / "test.exe"
        subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-I", TOOLS.parents[1] / "include",
                        TOOLS / "tests/dxil_pack.cpp", "-o", exe], cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
        (tmp / "test.cpp").write_text(DRIVER)
        subprocess.run(["clang++", "-std=c++17", "-D_CRT_SECURE_NO_WARNINGS", "-fno-exceptions",
                        "-fno-rtti", "-I", src, "test.cpp", *sorted(src.glob("*.cpp")), "-o", exe],
                       cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
        for name in ("tested", "opaque"):
            subprocess.run(["dxc", "-T", "ps_6_0", "-E", "main", "-HV", "2021", "-Gis", "-O3", "-WX",
                            "-Fo", name + ".dxil", "-Fc", name + ".asm", name + ".hlsl"], cwd=tmp, check=True)
            asm = (tmp / (name + ".asm")).read_text()
            assert ("call void @dx.op.discard" in asm) == (name == "tested")
            assert "call void @dx.op.storeOutput" in asm
    print("DXIL alpha test and opaque shader checks passed")


if __name__ == "__main__":
    main()
