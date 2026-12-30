#!/usr/bin/env python3
"""Translate a Xenos SPIR-V shader pack (H3SP v3, ABI 5) to Metal Shading Language and, optionally, a metallib.

Outputs:
  --msl-archive FILE   H3MS archive of per-module MSL source (what first-run setup produces; the game compiles
                       functions lazily with -[MTLDevice newLibraryWithSource:]). The macOS launcher writes the
                       same format natively (port/packaging/macos/launcher_macos.m); keep both in sync.
  --output FILE        offline metallib (developer/CI path; needs the Xcode Metal toolchain: xcrun metal).
  --library-dir DIR    separate small metallibs for local tests (needs the Xcode Metal toolchain).
  --msl-only DIR       loose <function>.metal files for inspection.
Every module function is named h3_module_<16 hex digits> = (hash_hi << 32 | hash_lo) of its pack record, which is
what port/sdk/d3d/metal_*.mm look up.

Runtime binding model (spirv-cross --msl-argument-buffers, tier 1; checked against the generated MSL):
  * Descriptor set 0 (6 uniform buffers, SPIR-V bindings 0-5: XeSystem 0, XeFloatVS 1 / XeFloatPS 2, XeBoolLoop 3,
    XeFetch 4, XeVertexFetch 5) -> argument buffer at [[buffer(0)]]:
        struct spvDescriptorSetBuffer0 { constant XeSystem* m_48 [[id(0)]]; ... constant XeVertexFetch* m_54 [[id(5)]]; };
  * Descriptor set 1 (textures at bindings 0-127, samplers at 128-319) -> argument buffer at [[buffer(1)]]:
        struct spvDescriptorSetBuffer1 { texture2d<float> tf0_2d [[id(0)]]; ... sampler ... [[id(128)]]; };
    --msl-decoration-binding makes [[id(n)]] equal the SPIR-V binding; --msl-force-active-argument-buffer-
    resources keeps every resource the module declares (used or not). A module omits bindings it never
    declares (e.g. id(2) in vertex shaders), so struct layouts differ between modules: encode with the
    function's -newArgumentEncoderWithBufferIndex: (or argument-descriptor layout) using index = SPIR-V binding.
  * Vertex shaders have no [[stage_in]]: `vertex h3_module_X_out h3_module_X(constant spvDescriptorSetBuffer0&
    [[buffer(0)]], [constant spvDescriptorSetBuffer1& [[buffer(1)]],] uint gl_VertexIndex [[vertex_id]])`;
    fetch reads XeVertexFetch.stream[i] (uint2 = 64-bit address). Fragment inputs are `[[user(locnN)]]`
    matching the vertex outputs; compute (memexport) modules are `kernel` with [[thread_position_in_grid]].
  * SPIR-V PhysicalStorageBuffer pointers (vertex fetch, memexport via XeSystem.memexport[].zw) become
        *(reinterpret_cast<const device uint4*>(as_type<ulong>(uint2(lo, hi))))
    i.e. raw GPU virtual addresses: the backend writes MTLBuffer.gpuAddress (+offset) into those uniforms and
    must make the buffers resident (useResource:usage:stages: or a residency set) for each draw/dispatch.
  * Specialization constant 0 -> `constant bool alpha_test_enable_tmp [[function_constant(0)]];` defaulting to
    false when undefined: newFunctionWithName: works; pass MTLFunctionConstantValues (index 0, MTLDataTypeBool)
    to enable alpha test.
  * Vertex `gl_Position [[position, invariant]]`: compile with MTLCompileOptions.preserveInvariance = YES
    (offline: -fpreserve-invariance) or invariance is silently dropped.
  * Tessellation-evaluation modules (Halo 3's water; archive stage 2) become post-tessellation vertex functions:
        [[ patch(triangle, 0) ]] vertex h3_module_X_out h3_module_X(..., float3 gl_TessCoord [[position_in_patch]],
                                                                   uint gl_PrimitiveID [[patch_id]])
    drawn with drawPatches after the backend's factor kernel (port/sdk/d3d/metal_commands.mm draw_patches).
  * Geometry (rect-list expansion) and tessellation-control modules are not translated: Metal has no such stage
    (the backend's factor kernel does the tessellation helpers' work).
"""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

D3D = Path(__file__).resolve().parents[2] / "sdk" / "d3d"
STAGES = {0: "vert", 1: "tesc", 2: "tese", 3: "geom", 4: "frag", 5: "comp"}
SKIPPED_STAGES = {"geom": "geometry (rect-list)", "tesc": "tessellation control"}
XENOS_ABI = 5
HELPERS = ("depth_gather", "depth_pack", "display_gamma", "edram_7e3", "edram_decode_7e3",
           "pwl_convert", "resolve_downscale", "resolve_scale")
# Keep identical to kSpirvCrossFlags in port/packaging/macos/launcher_macos.m.
SPIRV_CROSS_FLAGS = ("--msl", "--msl-version", "30000", "--msl-argument-buffers", "--msl-argument-buffer-tier", "1",
                     "--msl-decoration-binding", "--msl-force-active-argument-buffer-resources")
METAL_FLAGS = ("-std=metal3.0", "-mmacosx-version-min=13.0", "-fpreserve-invariance", "-fno-fast-math")
CACHE_TAG = "msl3"  # bump when flags or post-processing change
# Archive content revision (header reserved[0]): 3 = the tessellation-evaluation modules are included. The launcher
# re-translates an older archive before launching (launcher_macos.m kMslArchiveRevision).
MSL_CONTENT_REVISION = 3

# H3MS archive (little endian). Mirrors the comment in port/packaging/macos/launcher_macos.m.
MSL_MAGIC, MSL_VERSION, MSL_HEADER, MSL_ENTRY = 0x534D3348, 1, 64, 32


def modules(path, selection):
    data = path.read_bytes()
    h = struct.unpack_from("<22I", data)
    if (h[0], h[1]) != (0x50533348, 3):
        raise ValueError("expected an H3SP v3 SPIR-V pack (rebuild DXIL packs as SPIR-V)")
    if h[4] != XENOS_ABI:
        raise ValueError(f"Xenos ABI {h[4]} is not supported by Metal (need ABI {XENOS_ABI}: shaderpack --xenos-abi 5)")
    header, length, count, table, blob = h[2], h[3], h[5], h[6], h[20]
    if length != len(data) or not (88 <= header <= table <= table + count * 24 <= blob <= length):
        raise ValueError("invalid pack offsets")
    if h[19] != length - blob or zlib.crc32(memoryview(data)[header:blob]) != h[21]:
        raise ValueError("invalid pack table CRC or blob length")
    for i in range(count) if selection is None else dict.fromkeys(selection):
        if not 0 <= i < count:
            raise ValueError(f"module {i} outside 0..{count - 1}")
        start, compressed, size, crc, lo, hi = struct.unpack_from("<6I", data, table + i * 24)
        if start + compressed > length - blob:
            raise ValueError(f"module {i} exceeds pack")
        spv = zlib.decompress(data[blob + start:blob + start + compressed])
        if len(spv) != size or zlib.crc32(spv) != crc or spv[:4] != b'\x03\x02\x23\x07':
            raise ValueError(f"invalid SPIR-V module {i}")
        yield i, (hi << 32) | lo, spv


def entry_point(spv):
    words = memoryview(spv).cast("B")
    offset = 20
    while offset + 4 <= len(words):
        word, = struct.unpack_from("<I", words, offset)
        end = offset + (word >> 16) * 4
        if not offset < end <= len(words):
            break
        if word & 0xffff == 15:  # OpEntryPoint
            model, = struct.unpack_from("<I", words, offset + 4)
            name = bytes(words[offset + 12:end]).split(b'\0', 1)[0].decode()
            return STAGES[model], name
        offset = end
    raise ValueError("SPIR-V has no supported entry point")


def postprocess(msl):
    """Text fix-ups applied to spirv-cross output (keep in sync with the launcher).

    SPIRV-Cross emits its NoContraction helpers (spvFMul/spvFAdd/spvFSub, ...) as [[clang::optnone]] functions so the
    compiler cannot fuse them. optnone also forces a real call and register spills for every multiply/add, which made
    the Xenos fragment shaders ~5x slower on Apple GPUs. The helpers already spell the exact operation (fma(l, r, 0),
    etc.), which the compiler may not contract or fold without fast math, so plain inline keeps the same results.
    """
    return msl.replace("[[clang::optnone]]", "inline")


def tail(text, lines=6):
    return "\n".join(line for line in text.strip().splitlines() if line.strip())[-2000:].splitlines()[-lines:]


class Job:
    def __init__(self, index, key, stage, name, spv):
        self.index, self.key, self.stage, self.name, self.spv = index, key, stage, name, spv


def translate(args, job, work):
    """spirv-cross one module (cached by hash). Returns (msl path, error lines)."""
    cached = args.cache / f"{job.name}.metal" if args.cache else None
    if cached and cached.is_file():
        return cached, None
    spv = work / f"{job.name}.spv"
    raw = work / f"{job.name}.raw.metal"
    spv.write_bytes(job.spv)
    stage, original = entry_point(job.spv)
    r = subprocess.run([args.spirv_cross, str(spv), *SPIRV_CROSS_FLAGS, "--rename-entry-point", original, job.name,
                        stage, "--output", str(raw)], capture_output=True, text=True)
    spv.unlink()
    if r.returncode != 0 or not raw.is_file():
        return None, ["spirv-cross: " + line for line in tail(r.stderr + r.stdout) or [f"exit {r.returncode}"]]
    out = (cached or work / f"{job.name}.metal")
    tmp = out.with_suffix(".tmp")
    tmp.write_text(postprocess(raw.read_text()))
    raw.unlink()
    os.replace(tmp, out)
    return out, None


def compile_air(args, src, work):
    obj = (args.cache or work) / (src.stem + ".safe.air")
    if obj.is_file() and obj.stat().st_mtime >= src.stat().st_mtime:
        return obj, None
    tmp = work / (src.stem + ".air.tmp")
    r = subprocess.run(["xcrun", "-sdk", "macosx", "metal", *METAL_FLAGS, "-c", str(src), "-o", str(tmp)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        errors = [line for line in (r.stderr + r.stdout).splitlines() if "error:" in line] or tail(r.stderr)
        return None, ["metal: " + line.replace(str(src.parent) + "/", "") for line in errors[:6]]
    os.replace(tmp, obj)
    return obj, None


def write_archive(path, entries, source_crc):
    """entries: list of (key, stage_model, msl_text). Sorted by key for binary search."""
    entries = sorted(entries)
    table, blob = bytearray(), bytearray()
    for key, model, text in entries:
        raw = text.encode()
        packed = zlib.compress(raw, 6)
        table += struct.pack("<QIIIIII", key, len(blob), len(packed), len(raw), zlib.crc32(raw), model, 0)
        blob += packed
    blob_offset = MSL_HEADER + len(table)
    size = blob_offset + len(blob)
    head = struct.pack("<IIIIIIIIQIIIIII", MSL_MAGIC, MSL_VERSION, MSL_HEADER, len(entries), MSL_HEADER, MSL_ENTRY,
                       blob_offset, XENOS_ABI, size, source_crc, zlib.crc32(table), 30000, MSL_CONTENT_REVISION, 0, 0)
    assert len(head) == MSL_HEADER
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_bytes(head + table + blob)
    os.replace(tmp, path)


def build(args, work):
    started = time.monotonic()
    failures, skipped, jobs = [], {}, []
    sources = []  # (name, path) for the metallib

    if args.helpers:
        dxc = shutil.which(args.dxc)
        if not dxc:
            print(f"warning: {args.dxc} not found; HLSL helper passes skipped", file=sys.stderr)
        else:
            helpers = [(name, ()) for name in HELPERS]
            helpers.append(("resolve_scale", ("RESOLVE_SCALE_ANY_FORMAT",)))
            helpers.extend(("aa_post", (f"AA_PASS_{v}",)) for v in ("FXAA", "SMAA_EDGE", "SMAA_WEIGHT", "SMAA_BLEND"))
            for helper, defines in helpers:
                spv = work / "helper.spv"
                subprocess.run([dxc, "-spirv", "-T", "cs_6_0", "-E", "main", "-fspv-target-env=vulkan1.3", "-O3",
                                *("-D" + d for d in defines), str(D3D / f"{helper}.hlsl"), "-Fo", str(spv)], check=True)
                jobs.append(Job(-1, 0, "comp", "_".join(("h3", helper, *defines)), spv.read_bytes()))

    source_crc = 0
    if args.pack:
        source_crc = struct.unpack_from("<22I", args.pack.open("rb").read(88))[21]
        seen = set()
        for index, key, spv in modules(args.pack, args.module):
            stage, _ = entry_point(spv)
            if stage in SKIPPED_STAGES:
                skipped.setdefault(stage, []).append(index)
                continue
            if key in seen:
                continue
            seen.add(key)
            jobs.append(Job(index, key, stage, f"h3_module_{key:016x}", spv))

    total = len(jobs)
    done = 0
    results = {}

    def progress(step):
        if args.progress and total:
            print(f"PROGRESS {done * 100 // total} {step} {done}/{total}", flush=True)

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = {pool.submit(translate, args, job, work): job for job in jobs}
        for future in as_completed(futures):
            job = futures[future]
            path, error = future.result()
            done += 1
            if error:
                failures.append((job, "translate", error))
            else:
                results[job.name] = path
            progress("Translating shaders")
    translated = time.monotonic()

    ok = [job for job in jobs if job.name in results]
    if args.msl_archive:
        model = {v: k for k, v in STAGES.items()}
        write_archive(args.msl_archive, [(job.key, model[job.stage], results[job.name].read_text())
                                         for job in ok if job.index >= 0], source_crc)
    if args.validate or args.output:
        sources += [(job.name, results[job.name]) for job in ok]
        done = 0
        air = {}
        by_name = {job.name: job for job in ok}
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = {pool.submit(compile_air, args, path, work): name for name, path in dict(sources).items()}
            for future in as_completed(futures):
                name = futures[future]
                obj, error = future.result()
                done += 1
                if error:
                    failures.append((by_name.get(name) or Job(-1, 0, "?", name, b""), "compile", error))
                else:
                    air[name] = obj
                progress("Compiling Metal shaders")
        if args.library_dir and not failures:
            # Linking the entire campaign at once can exhaust unified memory on Apple silicon.
            # Each entry point is self-contained, so bound the linker's working set.
            parts = work / "parts"
            parts.mkdir()
            objects = [str(air[name]) for name in sorted(air)]
            for start in range(0, len(objects), 64):
                out = parts / f"{start:06d}.metallib"
                subprocess.run(["xcrun", "-sdk", "macosx", "metallib", *objects[start:start + 64],
                                "-o", str(out)], check=True)
            os.replace(parts, args.library_dir)
        if args.output:
            archive = work / "halo3.metalar"
            objs = [str(air[name]) for name, _ in dict(sources).items() if name in air]
            for start in range(0, len(objs), 128):
                subprocess.run(["xcrun", "-sdk", "macosx", "metal-ar", "rcs", str(archive), *objs[start:start + 128]],
                               check=True)
            # Keep a previous good library intact on a linker failure.
            subprocess.run(["xcrun", "-sdk", "macosx", "metallib", str(archive), "-o", str(work / "out.metallib")],
                           check=True)
            os.replace(work / "out.metallib", args.output)
    if args.msl_only:
        args.msl_only.mkdir(parents=True, exist_ok=True)
        for job in ok:
            shutil.copyfile(results[job.name], args.msl_only / f"{job.name}.metal")

    elapsed = time.monotonic() - started
    skipped_total = sum(len(v) for v in skipped.values())
    report = args.failures_report
    lines = [f"# {len(failures)} failures of {total} unique modules"]
    for job, step, error in sorted(failures, key=lambda f: f[0].name):
        lines.append(f"{job.name}\tindex={job.index}\tstage={job.stage}\tstep={step}")
        lines += [f"    {line}" for line in error]
    if report:
        report.parent.mkdir(parents=True, exist_ok=True)
        report.write_text("\n".join(lines) + "\n")
    for stage, indices in skipped.items():
        print(f"skipped {len(indices)} {SKIPPED_STAGES[stage]} modules: {indices}", file=sys.stderr)
    print(f"modules: {total} unique translated-target, {len(ok)} translated, "
          f"{sum(1 for f in failures if f[1] == 'translate')} spirv-cross failures, "
          f"{sum(1 for f in failures if f[1] == 'compile')} metal compile failures, {skipped_total} skipped; "
          f"translate {translated - started:.1f}s, total {elapsed:.1f}s" + (f"; report {report}" if report else ""))
    for line in lines[1:12]:
        print(line, file=sys.stderr)
    for path in (args.msl_archive, args.output):
        if path:
            print(path)
    if len(failures) > args.max_failures:
        print(f"error: {len(failures)} failures exceed --max-failures {args.max_failures}", file=sys.stderr)
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", type=Path, help="write a metallib (needs xcrun metal)")
    parser.add_argument("--library-dir", type=Path, help="link small libraries into a new directory")
    parser.add_argument("--msl-archive", type=Path, help="write an H3MS archive of MSL sources")
    parser.add_argument("--msl-only", type=Path, help="write loose .metal sources into a directory")
    parser.add_argument("--validate", action="store_true", help="compile every module with xcrun metal (no metallib)")
    parser.add_argument("--helpers", action="store_true", help="translate the renderer HLSL compute passes (needs dxc)")
    parser.add_argument("--pack", type=Path, help="translate Xenos shader modules from an H3SP v3 ABI 5 pack")
    parser.add_argument("--module", type=int, action="append", help="select a module index; repeatable (default: all)")
    parser.add_argument("--cache", type=Path, help="per-module cache directory (incremental re-runs)")
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 1)
    parser.add_argument("--max-failures", type=int, default=0, help="exit non-zero when failures exceed this")
    parser.add_argument("--failures-report", type=Path, help="failure report (default: <output>.failures.txt)")
    parser.add_argument("--progress", action="store_true", help="print PROGRESS <pct> lines")
    parser.add_argument("--spirv-cross", default="spirv-cross")
    parser.add_argument("--dxc", default="dxc")
    args = parser.parse_args()
    if args.module and not args.pack:
        parser.error("--module requires --pack")
    if args.library_dir:
        if args.output or args.library_dir.exists():
            parser.error("--library-dir requires a new directory and cannot be combined with --output")
        args.validate = True
    target = args.output or args.library_dir or args.msl_archive or args.msl_only
    if not target:
        parser.error("one of --output, --library-dir, --msl-archive or --msl-only is required")
    for name in ("output", "library_dir", "msl_archive", "msl_only", "cache", "failures_report"):
        if getattr(args, name):
            setattr(args, name, getattr(args, name).resolve())
    if args.cache:
        args.cache = args.cache / CACHE_TAG
        args.cache.mkdir(parents=True, exist_ok=True)
    if not args.failures_report and (args.output or args.msl_archive):
        args.failures_report = (args.output or args.msl_archive).with_name(
            (args.output or args.msl_archive).name + ".failures.txt")
    scratch = target.resolve().parent
    scratch.mkdir(parents=True, exist_ok=True)
    args.jobs = max(1, args.jobs)
    spirv_cross = shutil.which(args.spirv_cross)
    if not spirv_cross:
        parser.exit(2, f"error: spirv-cross not found: {args.spirv_cross} (brew install spirv-cross)\n")
    args.spirv_cross = spirv_cross
    if args.output or args.validate:
        r = subprocess.run(["xcrun", "-sdk", "macosx", "metal", "--version"], capture_output=True, text=True)
        if r.returncode != 0:
            parser.exit(2, "error: xcrun metal is unavailable (install Xcode and run "
                           "`xcodebuild -downloadComponent MetalToolchain`); --msl-archive needs only spirv-cross\n"
                           + "".join(tail(r.stderr, 2)) + "\n")
    try:
        with tempfile.TemporaryDirectory(dir=scratch) as work:
            return build(args, Path(work))
    except (OSError, ValueError, zlib.error) as error:
        parser.exit(1, f"error: {error}\n")


if __name__ == "__main__":
    sys.exit(main())
