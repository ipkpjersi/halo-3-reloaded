#!/usr/bin/env python3
"""Rebuild the generated headers of the enhanced-graphics helper shaders in port/sdk/d3d.

    python port/tools/helper_shaders.py            every header below
    python port/tools/helper_shaders.py ao cas     only those whose name contains one of the words

Needs dxc, spirv-opt and spirv-val on PATH (the Vulkan SDK's Bin folder has all three). Each shader is compiled
twice: to SPIR-V for the Vulkan renderer (optimised, then validated) and to DXIL for the Direct3D 12 renderer.
A header is only rewritten when every one of its shaders compiled.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
D3D = os.path.normpath(os.path.join(HERE, "..", "sdk", "d3d"))

# header stem -> (comment, [(array stem, source, profile, entry, defines)]); a SPIR-V array is <stem>_spirv and a
# DXIL one <stem>_dxil unless the entry gives its own DXIL name (None: no DXIL array for it)
SHADERS = {
    "deferred_ao_shadow": ("deferred_ao_raw.hlsl and deferred_ao_shadow.hlsl", [
        ("k_ao_raw_cs", "deferred_ao_raw.hlsl", "cs_6_0", "main", [], "k_ao_raw_cs"),
        ("k_ao_raw_rg16_cs", "deferred_ao_raw.hlsl", "cs_6_0", "main", ["AO_RG16=1"], None),
        ("k_ao_shadow_vs", "deferred_ao_shadow.hlsl", "vs_6_0", "vs_main", [], "k_ao_shadow_vs"),
        ("k_ao_shadow_ps", "deferred_ao_shadow.hlsl", "ps_6_0", "ps_main", [], "k_ao_shadow_ps"),
    ]),
    "pcss_shadow": ("port/sdk/d3d/pcss_shadow.hlsl", [
        ("k_pcss_shadow_vs", "pcss_shadow.hlsl", "vs_6_0", "vs_main", [], "k_pcss_shadow_vs"),
        ("k_pcss_shadow_ps", "pcss_shadow.hlsl", "ps_6_0", "ps_main", [], "k_pcss_shadow_ps"),
    ]),
    "aa": ("aa_post.hlsl", [
        ("k_aa_fxaa_f16", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_FXAA"], None),
        ("k_aa_fxaa_u8", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_FXAA", 'AA_DST_FORMAT="rgba8"'], None),
        ("k_aa_smaa_edge", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_SMAA_EDGE"], None),
        ("k_aa_smaa_weight", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_SMAA_WEIGHT"], None),
        ("k_aa_smaa_blend_f16", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_SMAA_BLEND"], None),
        ("k_aa_smaa_blend_u8", "aa_post.hlsl", "cs_6_0", "main", ["AA_PASS_SMAA_BLEND", 'AA_DST_FORMAT="rgba8"'], None),
    ]),
    "cas_post": ("cas_post.hlsl", [
        ("k_cas_f16", "cas_post.hlsl", "cs_6_0", "main", [], "k_cas"),
        ("k_cas_u8", "cas_post.hlsl", "cs_6_0", "main", ["CAS_DST_U8"], None),
    ]),
}


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(" ".join(cmd) + "\n" + r.stdout + r.stderr + "\n")
        raise SystemExit(1)
    if r.stderr.strip():
        sys.stderr.write(r.stderr)


def words(data, kind):
    out = []
    if kind == "spirv":
        vals = ["0x%08xu" % int.from_bytes(data[i:i + 4], "little") for i in range(0, len(data), 4)]
        per = 8
    else:
        vals = ["0x%02xu" % b for b in data]
        per = 16
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(vals[i:i + per]) + ",")
    return "\n".join(out)


def build(stem, tmp):
    comment, entries = SHADERS[stem]
    spirv = ["// Generated from %s -- do not edit by hand." % comment, "#pragma once", "#include <stdint.h>", ""]
    dxil = list(spirv)
    for name, source, profile, entry, defines, dxil_name in entries:
        src = os.path.join(D3D, source)
        dflags = [f for d in defines for f in ("-D", d)]
        raw = os.path.join(tmp, name + ".raw.spv")
        opt = os.path.join(tmp, name + ".spv")
        # AO uses discard after its derivatives. Target 1.2 so DXC emits
        # OpKill even on devices without shaderDemoteToHelperInvocation.
        target = {"deferred_ao_shadow": "vulkan1.2", "aa": "vulkan1.1"}.get(stem, "vulkan1.3")
        run(["dxc", "-spirv", "-T", profile, "-E", entry, "-fspv-target-env=" + target, "-O3", "-WX", "-I", D3D] + dflags +
            [src, "-Fo", raw])
        run(["spirv-opt", "-O", raw, "-o", opt])
        run(["spirv-val", "--target-env", target, opt])
        with open(opt, "rb") as f:
            spirv += ["static const uint32_t %s_spirv[] = {" % name, words(f.read(), "spirv"), "};", ""]
        if dxil_name:
            out = os.path.join(tmp, name + ".dxil")
            run(["dxc", "-T", profile, "-E", entry, "-HV", "2021", "-O3", "-WX", "-I", D3D] + dflags + [src, "-Fo", out])
            with open(out, "rb") as f:
                dxil += ["static const uint8_t %s_dxil[] = {" % dxil_name, words(f.read(), "dxil"), "};", ""]
    for suffix, lines in (("_spirv.h", spirv), ("_dxil.h", dxil)):
        if suffix == "_dxil.h" and not any(entry[5] for entry in entries):
            continue  # anti-aliasing is for Vulkan (and Metal) only
        with open(os.path.join(D3D, stem + suffix), "w", newline="\n") as f:
            f.write("\n".join(lines).rstrip("\n") + "\n")
    print("built", stem)


def main():
    want = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        for stem in SHADERS:
            if not want or any(w in stem for w in want):
                build(stem, tmp)


if __name__ == "__main__":
    main()
