"""Build Android per-map draw lists from portable identities and state only.

    python android_profiles.py --maps-dir DIR --shaderpack TOOL \
        --capture 400 PACK SANDTRAP_KEYS 8 --capture 3010 PACK SIERRA_KEYS 16 \
        --out port/data/pipeline_maps_android.bin

Capture each map with a clean key cache. The last argument is the number of
keys saved before entering the map. These come first in the startup profile,
followed by draws observed on multiple maps. Supply gameplay captures
with --history PACK KEYS to fill gaps. The map scan only suggests combinations
previously drawn together. Runtime still resolves and validates the entire key.
"""

import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess

from pipeline_seed import build

MAPS = {
    "005_intro": 3005, "010_jungle": 3010, "020_base": 3020, "030_outskirts": 3030,
    "040_voi": 3040, "050_floodvoi": 3050, "070_waste": 3070, "100_citadel": 3100,
    "110_hc": 3110, "120_halo": 3120, "130_epilogue": 3130,
    "zanzibar": 30, "construct": 300, "deadlock": 310, "guardian": 320, "isolation": 330,
    "riverworld": 340, "salvation": 350, "snowbound": 360, "chill": 380,
    "cyberdyne": 390, "shrine": 400,
}


def shader_ids(tool, directory, name):
    lines = subprocess.check_output([tool, "--maps-dir", directory, "--maps", name,
                                     "--dump-microcode", "\\"]).splitlines()
    return {int(line[:16], 16) for line in lines if line[16:20] in (b" vs ", b" ps ")} | {0}


def portable(seed):
    count, states = struct.unpack_from("<II", seed)
    start = 8 + 24 * count
    if count > 8192 or states > count or len(seed) != start + states * 308:
        raise ValueError("invalid portable seed")
    for i in range(count):
        vs, ps, kind, index = struct.unpack_from("<QQII", seed, 8 + i * 24)
        if index >= states or (kind & 0x7fffffff) > 3:
            raise ValueError("invalid portable key")
        offset = start + index * 308
        # Android dynamic Vulkan sets the cull/depth/stencil range on the draw.
        state = seed[offset:offset + 12] + bytes(92) + seed[offset + 104:offset + 308]
        yield vs, ps, kind & 0x7fffffff, state


def profiles(maps, captures, history):
    # Preserve each map's own first-use order. Never pull common menu/UI
    # combinations into every map just because both shaders are present.
    lists = {mid: {} for mid in maps}
    for mid, keys in captures:
        lists.setdefault(mid, {}).update(dict.fromkeys(keys))
    if 0 in lists:
        # Count distinct maps, not repeated captures of the same route. Keep
        # predictions out of startup and let a new map supersede the tail.
        shared = Counter(key for mid, draws in lists.items() if mid for key in draws)
        for key, count in shared.items():
            if count > 1:
                lists[0][key] = None
    for key in history:
        vs, ps = key[:2]
        matches = [mid for mid, shaders in maps.items() if vs in shaders and ps in shaders]
        if len(matches) <= len(maps) // 2:
            for mid in matches:
                lists[mid][key] = None
    entries, states = {}, {}
    order = bytearray()
    for mid, keys in lists.items():
        order.extend(struct.pack("<II", mid, len(keys)))
        for key in keys:
            order.extend(struct.pack("<I", entries.setdefault(key, len(entries))))
    if not 0 < len(entries) <= 8192:
        raise ValueError("expected 1 to 8192 unique pipelines")
    records = bytearray()
    for vs, ps, kind, state in entries:
        records.extend(struct.pack("<QQII", vs, ps, kind, states.setdefault(state, len(states))))
    return (struct.pack("<III", len(entries), len(states), len(lists)) + records +
            b"".join(states) + order)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--maps-dir", type=Path, required=True)
    parser.add_argument("--shaderpack", type=Path, required=True)
    parser.add_argument("--capture", nargs=4, action="append", default=[], metavar=("ID", "PACK", "KEYS", "SKIP"))
    parser.add_argument("--history", nargs=2, action="append", type=Path, default=[])
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    maps = {mid: shader_ids(args.shaderpack, args.maps_dir, name) for name, mid in MAPS.items()}
    captures = []
    for mid, pack, keys, skip in args.capture:
        rows = list(portable(build([(Path(pack), Path(keys))])))
        if not 0 <= int(skip) < len(rows):
            parser.error("capture has no gameplay keys after the specified prefix")
        if int(mid) not in maps:
            parser.error("unknown map ID")
        if int(skip):
            captures.append((0, rows[:int(skip)]))
        captures.append((int(mid), rows[int(skip):]))
    history = list(portable(build(args.history))) if args.history else []
    common = Path(__file__).resolve().parents[2] / "data" / "pipeline_seed.bin"
    history.extend(portable(common.read_bytes()))
    args.out.write_bytes(profiles(maps, captures, history))
