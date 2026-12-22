"""Exercise the Windows launcher's checkpoint importer in a disposable directory."""
from pathlib import Path
import struct
import subprocess
import tempfile

packaging = Path(__file__).resolve().parents[2] / "packaging"
launcher = (packaging / "launcher_windows.c").read_text(encoding="utf-8")
fixture = r"""
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>
#define PATH_CAP 2048
typedef struct { int changed, checkpoints; } SavesCopy;
#define saves_log(...) ((void)0)
"""
for name in ("file_exists", "join_path", "format_wide"):
    start = launcher.index("static int " + name + "(")
    fixture += launcher[start:launcher.index("\n}", start) + 2] + "\n"
fixture += r"""
#include "launcher_checkpoint_import.h"
int main(void) {
    SavesCopy copy = {0};
    saves_copy_checkpoints(&copy, L"source", L"dest");
    printf("%d %d\n", copy.checkpoints, copy.changed);
}
"""

with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    src, dst = tmp / "source", tmp / "dest"
    dst.mkdir()
    (tmp / "test.c").write_text(fixture, encoding="utf-8")
    exe = tmp / "import.exe"
    subprocess.run(["clang", "-D_CRT_SECURE_NO_WARNINGS", "-Wall", "-Wextra", "-Werror",
                    "-I", packaging, "test.c", "-o", exe], cwd=tmp, check=True)

    def run():
        return subprocess.check_output([exe], cwd=tmp, text=True, timeout=10).strip()

    owner = "0000000000000001"
    name = "personal00000000000000011"
    rel = Path("content", owner, "4D5307E6", "00000001", name)
    folder = src / rel
    folder.mkdir(parents=True)
    (src / "console.txt").write_bytes(b"source")
    (dst / "console.txt").write_bytes(b"dest")
    meta = bytearray(336)
    struct.pack_into("<4sIIQII", meta, 0, b"H3CH", 1, 0, 1, 0x4D5307E6, 1)
    meta[28:28 + len(name)] = name.encode()
    checksum = 0x811c9dc5
    for b in meta[12:]:
        checksum = ((checksum ^ b) * 0x01000193) & 0xffffffff
    struct.pack_into("<I", meta, 8, checksum)
    folder.with_suffix(".header").write_bytes(meta)
    (folder / "extra.txt").write_bytes(b"ignored")
    header = folder / "gamestate.hdr"
    header.write_bytes(bytes(0xf998))
    assert run() == "0 0" and not (dst / rel).exists()
    with (folder / "mmiof.bmf").open("wb") as state:
        state.write(b"A")
        state.truncate(0x7e0000)
    assert run() == "0 0" and not (dst / rel).exists()
    header.write_bytes(b"A" + bytes(0xf997))
    assert run() == "1 3"
    assert (dst / rel).with_suffix(".header").read_bytes() == meta
    assert (dst / rel / "mmiof.bmf").stat().st_size == 0x7e0000
    assert not (dst / rel / "extra.txt").exists()
    assert (dst / "console.txt").read_bytes() == b"dest"
    (dst / rel / "gamestate.hdr").write_bytes(b"local")
    assert run() == "0 0" and (dst / rel / "gamestate.hdr").read_bytes() == b"local"
    print("Checkpoint import passed for missing, mismatched, complete and existing saves.")
