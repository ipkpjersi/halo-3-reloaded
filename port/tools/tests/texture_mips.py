"""Run the Win64 CPU test with python -B port/tools/tests/texture_mips.py build-pc/win64."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from cache_ownership import game_flags


def test_mips(build, tmp):
    test = Path(__file__).resolve().with_suffix(".cpp")
    flags = tmp / "sdk.rsp"
    flags.write_text(game_flags(build, "xgraphics.cpp"), encoding="utf-8")
    subprocess.run(["clang++", "@" + str(flags), "-g0", "-O1", "-c", test, "-o", tmp / "sdk.obj"],
                   cwd=build, check=True)
    subprocess.run(["clang++", "-DHALO3_64BIT=1", "-O1", "-c", test.parents[2] / "data/texture_convert.cpp",
                    "-o", "convert.obj"], cwd=tmp, check=True)
    subprocess.run(["clang++", "-fuse-ld=lld", "sdk.obj", "convert.obj", "-Wl,/threads:1",
                    "-Wl,/defaultlib:legacy_stdio_definitions.lib", "-o", "mips.exe"], cwd=tmp, check=True)
    subprocess.run([tmp / "mips.exe"], cwd=tmp, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="configured Win64 Ninja directory")
    with tempfile.TemporaryDirectory(prefix="texture-mips-") as directory:
        test_mips(parser.parse_args().build.resolve(), Path(directory))
