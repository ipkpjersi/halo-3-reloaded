"""Build the portable prewarm seed from Vulkan and Direct3D 12 observations.

    python pipeline_seed.py --extend port/data/pipeline_seed.bin --capture PACK KEYS --out updated.bin

Capture with a clean data directory and prewarming enabled. Pair each key file
with the exact pack used for that capture. Include a DX12 run or a Vulkan run
with HALO3_PIPELINE_LIBRARY=0 for drivers without graphics pipeline libraries. Existing
seeds cover some draws before the game records new observations. Pass --extend
to preserve those entries. Only shader identities and graphics state are exported.
"""

import argparse
from pathlib import Path
import struct
import zlib


def fnv(data):
    value = 2166136261
    for byte in data:
        value = (value ^ byte) * 16777619 & 0xffffffff
    return value


def shader_table(path):
    # The v4 DXIL header extends the v3 header. Both use the ABI 5 Xenos table,
    # but xe_key_pack_signature includes the version even for identical tables.
    with path.open("rb") as src:
        raw = src.read(104)
        if len(raw) != 104:
            raise ValueError(f"{path}: truncated pack header")
        header = struct.unpack("<26I", raw)
        magic, version, header_size, length, abi = header[:5]
        if magic != 0x50533348 or (version, header_size, abi) not in ((3, 104, 5), (3, 128, 6), (4, 116, 5)):
            raise ValueError(f"{path}: expected a v3 ABI 5/6 or DXIL v4 ABI 5 pack")
        if version == 4:
            tail = src.read(12)
            if len(tail) != 12 or tail[:4] != b"DXIL":
                raise ValueError(f"{path}: expected a v4 DXIL pack")
        strings, names, end = header[17], header[18], header[20]
        if (length != path.stat().st_size or not header_size <= end <= length or
                not header_size <= header[8] <= end - 60 * header[7] or
                not header_size <= names <= end - strings):
            raise ValueError(f"{path}: corrupt shader table")
        src.seek(0)
        data = src.read(end)
    if len(data) != end or zlib.crc32(memoryview(data)[header_size:]) != header[21]:
        raise ValueError(f"{path}: corrupt shader table")
    mapping = bytearray(struct.pack("<6I", version, abi, header[5], header[7], header[22], header[23]))
    if abi == 6:
        mapping.extend(struct.pack("<I", header[21]))  # xe_key_pack_signature
    table = []
    for i in range(header[7]):
        row = struct.unpack_from("<IIIBBBBIIIII", data, header[8] + i * 60)
        lo, hi, module, stage, model, _, _, flags, outputs, inputs, size, name = row
        start = names + name
        stop = data.find(0, start, names + strings)
        if stop < 0 or module >= header[5]:
            raise ValueError(f"{path}: invalid shader entry {i}")
        mapping.extend(struct.pack("<7I", module, stage, model, flags, outputs, inputs, size))
        mapping.extend(data[start:stop + 1])
        table.append((lo, hi, stage, model))
    return fnv(mapping), table


def build(captures, extend=None):
    states, entries = {}, {}
    if extend:
        seed = extend.read_bytes()
        count, nstates = struct.unpack_from("<2I", seed)
        start = 8 + count * 24
        if count > 8192 or nstates > count or len(seed) != start + nstates * 308:
            raise ValueError(f"{extend}: invalid seed size")
        for i in range(nstates):
            states[seed[start + i * 308:start + (i + 1) * 308]] = i
        if len(states) != nstates:
            raise ValueError(f"{extend}: duplicate states")
        for offset in range(8, start, 24):
            kind, index = struct.unpack_from("<2I", seed, offset + 16)
            if (kind & 0x7fffffff) > 3 or index >= nstates:
                raise ValueError(f"{extend}: invalid entry at {offset}")
            entries[seed[offset:offset + 24]] = None
    for pack, keys in captures:
        signature, table = shader_table(pack)
        data = keys.read_bytes()
        if len(data) < 24:
            raise ValueError(f"{keys}: invalid observed keys")
        magic, version, stride, expected, count, checksum = struct.unpack_from("<6I", data)
        if (magic, version, stride) != (0x4b503348, 2, 324) or count > 8192 or \
                len(data) != 24 + count * stride or fnv(data[24:]) != checksum:
            raise ValueError(f"{keys}: invalid observed keys")
        if expected != signature:
            raise ValueError(f"{keys}: requires pack {expected:08x}, got {signature:08x}")
        for offset in range(24, len(data), stride):
            vertex, pixel, kind, _ = struct.unpack_from("<4I", data, offset)
            mode = kind & 0x7fffffff
            if vertex >= len(table) or (pixel != 0xffffffff and pixel >= len(table)):
                raise ValueError(f"{keys}: invalid shader indices at {offset}")
            vs = table[vertex]
            ps = table[pixel] if pixel != 0xffffffff else (0, 0, 1, 4)
            if mode > 3 or vs[2:] != (0, 2 if mode == 2 else 0) or ps[2:] != (1, 4):
                raise ValueError(f"{keys}: invalid shader stages at {offset}")
            state = data[offset + 16:offset + stride]
            index = states.setdefault(state, len(states))
            # Geometry helpers are chosen by the destination pack, never copied.
            entries[struct.pack("<6I", *vs[:2], *ps[:2], kind, index)] = None
    if not 0 < len(entries) <= 8192:
        raise ValueError("expected 1 to 8192 distinct pipelines")
    return struct.pack("<2I", len(entries), len(states)) + b"".join(entries) + b"".join(states)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture", nargs=2, action="append", type=Path, required=True)
    parser.add_argument("--extend", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    args.out.write_bytes(build(args.capture, args.extend))
