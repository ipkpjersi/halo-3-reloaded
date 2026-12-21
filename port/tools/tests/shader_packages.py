"""Check that setup finds the maps inside marketplace packages, with no game data.

Builds the shader tool's package reader and gives it packages made here: one large enough for a second level of hash
tables, a console-signed one with two copies of every table, a damaged one, and files that are not Halo 3 map packs.
"""

import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

REPO = Path(__file__).resolve().parents[3]
BLOCK = 4096
FAN = 170

DRIVER = r"""
#define TOOL_LIBRARY
#include "packages.cpp"
#undef TOOL_LIBRARY
Options opts;
int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        Array<Map_Source> maps = {};
        package_list_maps(str_until_nul(argv[i], 4096), &maps);
        for (Map_Source &m : maps) {
            Array<u8> bytes = {};
            bool ok = package_read_map(&m, &bytes);
            u8 digest[20];
            XeCryptSha(bytes.data, (unsigned int)bytes.len, 0, 0, 0, 0, digest, 20);
            printf("%s %d %d ", str_cstr(m.path), ok, (int)bytes.len);
            for (int k = 0; ok && k < 20; k++) printf("%02x", digest[k]);
            printf("\n");
        }
    }
    return 0;
}
"""


def package(files, magic=b"LIVE", title=0x4D5307E6, kind=2, identity=b"\x5a" * 20):
    """An STFS package of `files` ({name: bytes}) in its root, with up to two levels of hash tables."""
    copies = 2 if magic == b"CON " else 1
    blocks, following, directory = [b""], [0xFFFFFF], bytearray()
    for name, data in files.items():
        count, first = (len(data) + BLOCK - 1) // BLOCK, len(blocks)
        entry = bytearray(64)
        struct.pack_into("40sB", entry, 0, name.encode(), len(name) | (0x40 if copies == 1 else 0))
        entry[0x29:0x2C] = entry[0x2C:0x2F] = count.to_bytes(3, "little")
        entry[0x2F:0x32] = first.to_bytes(3, "little")
        struct.pack_into(">HI", entry, 0x32, 0xFFFF, len(data))
        directory += entry
        for i in range(count):
            blocks.append(data[i * BLOCK:(i + 1) * BLOCK].ljust(BLOCK, b"\0"))
            following.append(first + i + 1 if i + 1 < count else 0xFFFFFF)
    blocks[0] = bytes(directory).ljust(BLOCK, b"\0")
    assert len(directory) <= BLOCK and len(blocks) <= FAN * FAN

    def table(entries):
        return b"".join(digest + struct.pack(">I", 0x80000000 | word) for digest, word in entries).ljust(BLOCK, b"\0")

    leaves = [table([(hashlib.sha1(b).digest(), n) for b, n in
                     zip(blocks[i:i + FAN], following[i:i + FAN])]) for i in range(0, len(blocks), FAN)]
    top = table([(hashlib.sha1(leaf).digest(), 0) for leaf in leaves]) if len(leaves) > 1 else leaves[0]
    body = bytearray()
    for i, leaf in enumerate(leaves):
        # the higher table is written once the first group is full
        if i == 1:
            body += top * copies
        body += leaf * copies + b"".join(blocks[i * FAN:(i + 1) * FAN])
    header = bytearray(0xB000)
    header[:4] = magic
    header[0x32C:0x340] = identity
    struct.pack_into(">II", header, 0x340, 0xAD0E, kind)
    struct.pack_into(">I", header, 0x360, title)
    struct.pack_into("<BBBH", header, 0x379, 0x24, 0, 2 - copies, 1)
    header[0x381:0x395] = hashlib.sha1(top).digest()
    struct.pack_into(">I", header, 0x395, len(blocks))
    return bytes(header + body)


def sample(size, seed):
    return b"".join(hashlib.sha256(b"%d %d" % (seed, i)).digest() for i in range(size // 32 + 1))[:size]


def main():
    clang = shutil.which("clang++") or shutil.which("clang")
    assert clang, "clang is required"
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        (tmp / "driver.cpp").write_text(DRIVER)
        exe = tmp / "driver.exe"
        subprocess.run([clang, "-std=c++17", "-O2", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-Wno-unused-parameter", "-Wno-deprecated-declarations",
                        "-I", str(REPO / "port/tools/shaderpack"), str(tmp / "driver.cpp"), "-o", str(exe),
                        *([] if shutil.which("cmd.exe") else ["-lm", "-lpthread"])], check=True)

        small, large = sample(5000, 1), sample(FAN * 3 * BLOCK + 123, 2)
        damaged = bytearray(package({"damaged.map": large}))
        damaged[-BLOCK] ^= 1
        cases = {
            "large": package({"chillout.map": large, "chillout.mapinfo": b"info", "second.map": small}),
            "console": package({"lockout.map": large}, magic=b"CON "),
            "one block": package({"tiny.map": small}, magic=b"PIRS"),
            "damaged": bytes(damaged),
            "cut short": package({"short.map": large})[:-3 * BLOCK],
            "another game": package({"other.map": small}, title=0x4D530877),
            "a save": package({"save.map": small}, kind=1),
            "notes.txt": b"LIVE is not enough",
            "empty": b"",
        }
        paths = []
        for name, data in cases.items():
            (tmp / name).write_bytes(data)
            paths.append(str(tmp / name))
        run = subprocess.run([str(exe), *paths], check=True, capture_output=True, text=True)
        found = {}
        for line in run.stdout.splitlines():
            path, ok, size, *digest = line.rsplit(" ", 3)
            found[Path(path).name] = (ok, int(size), digest[0] if digest else "")

        def whole(data):
            return "1", len(data), hashlib.sha1(data).hexdigest()

        assert found.pop("chillout.map") == whole(large)
        assert found.pop("second.map") == whole(small)
        assert found.pop("lockout.map") == whole(large)
        assert found.pop("tiny.map") == whole(small)
        assert {name: got[:2] for name, got in found.items()} in (
            {"damaged.map": ("0", 0), "short.map": ("0", 0)}, {"damaged.map": ("0", 0)}), found
        assert "damaged" in run.stderr
    print("Passed: maps inside marketplace packages are found, and damaged or unrelated files are left out")


if __name__ == "__main__":
    main()
