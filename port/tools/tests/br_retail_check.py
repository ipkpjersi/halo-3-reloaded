"""Compare BR decision sites in two already installed Xbox 360 virtual images.

Read-only. Supply existing files indexed by RVA, not XEX or raw-section PE files.
No code, hashes or game data are exported. Addresses refer to the two specific
builds in the repository's matching metadata.
"""
import argparse
from pathlib import Path
import struct

# Name, disc function RVA, TU2 function RVA, disc start and end (exclusive).
WINDOWS = [
    ('movement', 0x3d47a8, 0x3ed468, 0x3d498c, 0x3d4a10),
    ('barrel firing', 0xfe428, 0x10e2f0, 0x1003b8, 0x100428),
    ('idle decay', 0xfe428, 0x10e2f0, 0x100674, 0x1006d0),
    ('increment', 0x34a1d8, 0x3600b0, 0x34a2cc, 0x34a300),
    ('debit', 0x34d410, 0x3632e8, 0x34d684, 0x34d6d0),
    ('defer', 0x34eba0, 0x364a78, 0x34eda8, 0x34ee4c),
    ('cone', 0x34eba0, 0x364a78, 0x34f958, 0x34f9b0),
    ('report', 0x34eba0, 0x364a78, 0x350190, 0x35023c),
    ('queue', 0x3aaa10, 0x3c0e20, 0x3aae3c, 0x3aae64),
    ('depleted', 0x438e60, 0x44fd58, 0x438eec, 0x438f3c),
    ('host bypass', 0x438e60, 0x44fd58, 0x4391c4, 0x4391d0),
    ('remote fire', 0x438e60, 0x44fd58, 0x439224, 0x439250),
    ('dispatch', 0x438e60, 0x44fd58, 0x439330, 0x439380),
]


# Relative call sites and targets in each image. The first nine occur in
# the windows above. The remaining calls establish the surrounding tick order.
CALLS = (
    (0x1003c4, 0x34d410, 0x11028c, 0x3632e8),  # local commit
    (0x100684, 0x34a1d8, 0x11054c, 0x3600b0),  # local increment
    (0x350238, 0x3aaa10, 0x366110, 0x3c0e20),  # fire report
    (0x3aae60, 0x40a638, 0x3c1270, 0x421128),  # local queue
    (0x439224, 0x34bcf0, 0x45011c, 0x361bc8),  # readiness
    (0x439240, 0x34d410, 0x450138, 0x3632e8),  # remote commit
    (0x439330, 0x100858, 0x450228, 0x110720),  # recovery
    (0x43934c, 0x34a1d8, 0x450244, 0x3600b0),  # receiver increment
    (0x439374, 0x349888, 0x45026c, 0x35f760),  # forced dispatch
    (0x0a3a7c, 0x0a4098, 0x0b385c, 0x0b3e78),  # build update
    (0x0a3ad8, 0x0a6830, 0x0b38b8, 0x0b6610),  # apply before game
    (0x0a3c20, 0x0d6028, 0x0b3a00, 0x0e5e78),  # objects update
    (0x0a3c34, 0x107688, 0x0b3a14, 0x117550),  # objects move
    (0x0a3c38, 0x1108a8, 0x0b3a18, 0x120770),  # objects post update
    (0x1077a8, 0x110800, 0x117670, 0x1206c8),  # move to barrel loop
    (0x110980, 0x110800, 0x120848, 0x1206c8),  # post update to barrel loop
    (0x11087c, 0x349888, 0x120744, 0x35f760),  # ordinary dispatch
    (0x34991c, 0x34eba0, 0x35f7f4, 0x364a78),  # projectile routine
)


def require(ok, address):
    if not ok:
        raise ValueError(f"Unexpected build or decision at RVA {address:#x}")


def word(image, address):
    image.seek(address)
    return struct.unpack(">I", image.read(4))[0]


def check_call(image, address, target):
    instruction = word(image, address)
    require(instruction >> 26 == 18 and instruction & 3 == 1, address)
    offset = instruction & 0x03fffffc
    if offset & 0x02000000:
        offset -= 0x04000000
    require(address + offset == target, address)


def check_gate(image, base):
    # Load damage flags at unit+0x114. Rotate left 30, keep low bit,
    # compare with zero and jump to the common return if nonzero.
    load, rotate, compare, branch = (word(image, base + i) for i in range(0, 16, 4))
    require((load >> 26, load >> 21 & 31, load >> 16 & 31, load & 65535)
            == (32, 11, 9, 0x114), base)
    require(rotate >> 26 == 21 and tuple(rotate >> s & 31 for s in (21, 16, 11, 6, 1))
            == (11, 11, 30, 31, 31), base+4)
    require((compare >> 26, compare >> 23 & 7, compare >> 16 & 31, compare & 65535)
            == (10, 6, 11, 0), base+8)
    require((branch >> 26, branch >> 21 & 31, branch >> 16 & 31, branch & 65535)
            == (16, 4, 26, 0x480), base+12)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("tu2", type=Path)
    args = parser.parse_args()
    with args.disc.open("rb") as disc, args.tu2.open("rb") as tu2:
        for image, offset, version, gate in ((disc, 0x212ba, b"11855.", 0x438ef0),
                                             (tu2, 0x2131a, b"12070.", 0x44fde8)):
            image.seek(offset)
            require(image.read(len(version)) == version, offset)
            check_gate(image, gate)
        for a, b, c, d in CALLS:
            check_call(disc, a, b)
            check_call(tu2, c, d)
        relocated = {(a, c) for a, _, c, _ in CALLS}
        same = moved = 0
        for _, old, new, start, end in WINDOWS:
            for a in range(start, end, 4):
                c = a + new - old
                if (a, c) in relocated:
                    moved += 1
                else:
                    require(word(disc, a) == word(tu2, c), a)
                    same += 1
        print(f"{len(WINDOWS)} windows, {same} identical words, {moved} mapped calls, "
              f"{len(CALLS)} call targets per build, both death branches checked")


if __name__ == "__main__":
    main()
