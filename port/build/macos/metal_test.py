"""Check, prepare or explicitly run a local Apple silicon Metal test."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
BUILD = ROOT / "build-pc/macos"
TEST = BUILD / "metal-test"
INSTALLED = Path.home() / "Library/Application Support/Halo 3 macOS"


def disc_path(requested):
    saved = INSTALLED / "disc-path"
    path = requested or os.environ.get("HALO3_DISC")
    if not path and saved.is_file():
        path = saved.read_text(encoding="utf-8").strip()
    if path:
        disc = Path(path).expanduser().resolve()
        if all((disc / name).is_file() for name in ("default.xex", "maps/mainmenu.map")):
            return disc
    raise ValueError("Supply the extracted disc folder after 'prepare' or set HALO3_DISC.")


def library_path(archive):
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    return TEST / "cache" / f"xenos-safe-{digest}"


def precompile(env):
    """Optional local build with the Xcode Metal toolchain. Keep the MSL path for variants."""
    shaders = TEST / "data/shaders"
    archive = shaders / "halo3_xenos.msl.pack"
    pack = shaders / "halo3_shaders_metal.pack"
    if not archive.is_file() or not pack.is_file():
        raise ValueError("Run 'prepare' before precompiling Metal shaders.")
    target = library_path(archive)
    if (target / "000000.metallib").is_file():
        print("Matching Metal libraries already present.")
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        check_archive = Path(tmp) / "check.msl.pack"
        output = Path(tmp) / "libraries"
        subprocess.run([sys.executable, ROOT / "port/tools/metal/shaders.py", "--pack", pack,
                        "--msl-archive", check_archive, "--library-dir", output,
                        "--cache", BUILD / "tools/metal-cache", "--progress", "-j", "1"],
                       check=True, cwd=ROOT, env=env)
        if library_path(check_archive) != target:
            raise ValueError("Shader sources differ from the prepared archive. Run 'prepare' again.")
        os.replace(output, target)
    print("Prepared local Metal libraries.", flush=True)


def environment():
    # Ignore launch overrides, including any pack, renderer or profile from another build.
    env = {k: v for k, v in os.environ.items()
           if not k.startswith("HALO3_") and k not in ("CLEAN", "OUT_DIR", "FORCE")}
    env.update(HALO3_DATA=str(TEST / "data"), HALO3_CONFIG=str(TEST / "data/halo3.ini"),
               HALO3_METAL_CACHE_DIR=str(TEST / "cache"), HALO3_RENDERER_FALLBACK="0")
    # Replay known keys ahead of time. A timing run must include every draw, even on a cache miss.
    env.update(HALO3_SKIP_INTRO="1", HALO3_LIVE_SERVER="", HALO3_LAN="0",
               HALO3_METAL_PIPELINE_THREADS="1", HALO3_METAL_KEY_PREWARM="1",
               HALO3_METAL_ASYNC_PIPELINES="0", HALO3_METAL_WARM_CACHE="0",
               HALO3_METAL_EARLY_SUBMIT="1")
    archive = TEST / "data/shaders/halo3_xenos.msl.pack"
    if archive.is_file():
        library = library_path(archive)
        if (library / "000000.metallib").is_file():
            env["HALO3_METAL_PRECOMPILED"] = str(library)
            env["HALO3_METAL_SEED"] = "1"
    if os.environ.get("HALO3_DLC"):
        env["HALO3_DLC"] = str(Path(os.environ["HALO3_DLC"]).expanduser().resolve())
    return env


def check(env):
    for tool in ("clang", "clang++", "xcrun"):
        if not shutil.which(tool):
            raise ValueError(f"Missing {tool}. Install the Xcode command line tools.")
    subprocess.run(["xcrun", "--sdk", "macosx", "--show-sdk-path"], check=True, env=env)
    subprocess.run(["bash", HERE / "build.sh", "--check-metal", "1"], check=True, cwd=ROOT, env=env)
    print("Metal source checks passed.", flush=True)


def prepare(env, requested):
    disc = disc_path(requested)
    if not shutil.which("spirv-cross"):
        raise ValueError("Install SPIRV-Cross first with brew install spirv-cross.")
    check(env)
    (TEST / "data").mkdir(parents=True, exist_ok=True)
    (TEST / "cache").mkdir(exist_ok=True)
    # A failed refresh must not let the next run combine old shaders with a new binary.
    ready = TEST / "disc-path"
    if ready.exists():
        ready.unlink()
    subprocess.run(["bash", HERE / "build.sh", "--arm64-metal", "1"], check=True, cwd=ROOT, env=env)
    subprocess.run(["bash", HERE / "setup.sh", "--arm64-metal", disc], check=True, cwd=ROOT, env=env)
    ready.write_text(str(disc), encoding="utf-8")
    print("Metal test prepared. Start it with python3 port/build/macos/metal_test.py run")


def verify(log, frames):
    started = False
    with log.open(encoding="utf-8", errors="replace") as source:
        for line in source:
            if re.search(r"metal: up on .+ \(Metal 3\.\d+\), Xenos shader pack \(version 3, ABI 5\)", line):
                started = True
            if re.search(r"metal: frame \d+ failed:|device lost|an immediate submission failed|"
                         r"no Xenos shader library|vulkan: up on ", line, re.IGNORECASE):
                raise ValueError(f"Renderer failure in {log.name}. {line.strip()[:180]}")
    if not started:
        raise ValueError("The runtime did not confirm native Metal with the ABI 5 pack.")
    if not frames.is_file():
        raise ValueError("The Metal renderer did not write a frame log.")
    with frames.open(newline="", encoding="utf-8") as source:
        count = sum(row.get("presented") == "1" for row in csv.DictReader(source))
    if not count:
        raise ValueError("Metal started but no presented frames were recorded.")
    return count


def run(env):
    saved = TEST / "disc-path"
    if not saved.is_file():
        raise ValueError("Run 'prepare' first.")
    env["HALO3_DISC"] = str(disc_path(saved.read_text(encoding="utf-8")))
    session = Path(tempfile.mkdtemp(prefix="run-", dir=TEST))
    frames = session / "frames.csv"
    log = session / "game.log"
    env["HALO3_METAL_STATS_FILE"] = str(frames)
    print(f"Native Metal only. Test logs are in {session}", flush=True)
    with log.open("wb") as output:
        subprocess.run(["bash", HERE / "run.sh", "--arm64-metal"], cwd=ROOT, env=env,
                       stdout=output, stderr=subprocess.STDOUT, check=True)
    print(f"Confirmed native Metal and {verify(log, frames)} presented frames. Check visual quality separately.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("check", "prepare", "precompile", "run"))
    parser.add_argument("disc", nargs="?", help="extracted Halo 3 disc directory for prepare")
    args = parser.parse_args()
    if args.disc and args.action != "prepare":
        parser.error("Only prepare takes a disc path.")
    if sys.platform != "darwin" or platform.machine() != "arm64":
        parser.error("Run this with native arm64 Python on an Apple silicon Mac.")
    env = environment()
    if args.action == "check":
        check(env)
    elif args.action == "prepare":
        prepare(env, args.disc)
    elif args.action == "precompile":
        precompile(env)
    elif args.action == "run":
        run(env)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"Metal test failed. {error}")
