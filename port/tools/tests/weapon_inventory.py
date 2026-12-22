"""List weapon and grenade candidates in installed 360 scenario caches, read-only."""
import argparse
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "botsim"))
from collision_map import Cache, checked


def inventory(folder):
    for path in sorted(folder.glob("*.map")):
        if path.stem in ("shared", "campaign", "mainmenu"):
            continue
        with path.open("rb") as stream:
            c = Cache(stream)
            ng, groups, n, table = c.unpack(c.va(c.unpack(16, "I")[0]), "4I")
            kinds = c.read(c.va(groups), ng * 16)
            count, buf, size, index = c.unpack(0x2b4, "4I")
            bias, = c.unpack(0x46c, "I")
            checked(count == n, "missing debug names")
            indices = c.read(c.va(table), n * 8)
            for i, (group, _, addr) in enumerate(struct.iter_unpack(">HHI", indices)):
                kind = kinds[group*16:group*16+4]
                if not addr or kind not in (b"weap", b"proj", b"vehi"):
                    continue
                offset, = c.unpack((index + bias + i*4) & 0xffffffff, "I")
                checked(offset < size, "name offset")
                name = c.read((buf + bias + offset) & 0xffffffff, min(256, size-offset))
                name = name.split(b"\0", 1)[0].decode("ascii")
                yield path.stem, kind, name, c, c.va(addr), indices


def block(c, at, stride):
    count, addr = c.unpack(at, "II")
    checked(count <= 2, "unexpected weapon block")
    return [c.va(addr+i*stride) for i in range(count)]


def summary(c, d):
    # Offsets from include/items/weapon_definitions.h. Distinguish trigger
    # selection from barrel prediction and from the weapon's dual flag.
    triggers = [c.unpack(t+6, "3h") for t in block(c, d+0x450, 144)]
    barrels = [(c.read(b+148, 1)[0], c.unpack(b+52, "h")[0]) for b in block(c, d+0x45c, 308)]
    flags, = c.unpack(d+0x1ac, "I")
    return str(triggers), str(barrels), "dual" if flags & (1 << 22) else "-"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    args = parser.parse_args()
    rows = {}
    for level, kind, name, cache, tag, _ in inventory(args.maps):
        if kind == b"proj" and "grenade" not in name:
            continue
        spec = summary(cache, tag) if kind == b"weap" else ()
        rows.setdefault((kind.decode(), name, *spec), []).append(level)
    checked(rows, "no scenarios")
    for key, levels in sorted(rows.items()):
        print(*key, ",".join(levels), sep="\t")
