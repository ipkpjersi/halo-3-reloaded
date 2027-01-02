"""Synthetic metadata only. Run with python -m unittest discover port/tools/shaderpack."""

from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest
import zlib

from pipeline_seed import build, fnv


def capture(directory, name, extra=False, version=3, abi=5):
    # Inserting an unrelated shader moves both table indices and module IDs.
    shaders = [(21, 0, 0), (42, 1, 4)]
    if extra:
        shaders.insert(0, (7, 1, 4))
    count = len(shaders)
    table = bytearray()
    mapping = bytearray(struct.pack("<6I", version, abi, count, count, 0, 0))
    for i, (identity, stage, model) in enumerate(shaders):
        table.extend(struct.pack("<IIIBBBBIIIII24x", identity, 1, i, stage, model, 0, 0, 0, 0, 0, 4, 0))
        mapping.extend(struct.pack("<7I", i, stage, model, 0, 0, 0, 4) + b"test\0")
    extension = struct.pack("<4sII", b"DXIL", 0xffffffff, 0xffffffff) if version == 4 else b""
    if abi == 6:
        extension = bytes(24)
    size = 104 + len(extension)
    header = [0] * 26
    header[:9] = [0x50533348, version, size, size + len(table) + 5, abi, count, 0, count, size]
    header[17:19] = [5, size + len(table)]
    table.extend(b"test\0")
    header[20:22] = [header[3], zlib.crc32(table)]
    if abi == 6:
        mapping[24:24] = struct.pack("<I", header[21])
    pack, keys = directory / (name + ".pack.tmp"), directory / (name + ".keys")
    pack.write_bytes(struct.pack("<26I", *header) + extension + table)
    # The same geometry helper and no-pixel-shader variant on the two packs.
    entries = b"".join(struct.pack("<4I308x", count - 2, pixel, 0x80000001, count + 11)
                       for pixel in (count - 1, 0xffffffff))
    keys.write_bytes(struct.pack("<6I", 0x4b503348, 2, 324, fnv(mapping), 2, fnv(entries)) + entries)
    return pack, keys


class PipelineSeedTest(unittest.TestCase):
    def test_android_pack_signature_includes_table_crc(self):
        with TemporaryDirectory() as tmp:
            base = capture(Path(tmp), "base")
            android = capture(Path(tmp), "android", abi=6)
            self.assertEqual(build([android]), build([base]))
            pack, keys = android
            raw = bytearray(pack.read_bytes())
            raw[128 + 14] ^= 1  # not part of the module mapping
            struct.pack_into("<I", raw, 84, zlib.crc32(raw[128:]))
            pack.write_bytes(raw)
            with self.assertRaisesRegex(ValueError, "requires pack"):
                build([(pack, keys)])

    def test_dxil_and_vulkan_share_portable_entries_but_not_pack_indices(self):
        with TemporaryDirectory() as tmp:
            vk = capture(Path(tmp), "vk")
            dx = capture(Path(tmp), "dx", version=4)
            remapped = capture(Path(tmp), "remapped", extra=True, version=4)
            self.assertEqual(build([dx]), build([vk]))
            self.assertEqual(build([vk, dx, remapped]), build([vk]))
            with self.assertRaisesRegex(ValueError, "requires pack"):
                build([(dx[0], vk[1])])

    def test_dxil_header_and_key_bounds(self):
        with TemporaryDirectory() as tmp:
            pack, keys = capture(Path(tmp), "dx", version=4)
            raw = pack.read_bytes()
            for invalid in (raw[:105], raw[:104] + b"DXBC" + raw[108:]):
                pack.write_bytes(invalid)
                with self.assertRaisesRegex(ValueError, "v4 DXIL"):
                    build([(pack, keys)])
            pack.write_bytes(raw)
            payload = bytearray(keys.read_bytes())
            struct.pack_into("<I", payload, 28, 2)
            struct.pack_into("<I", payload, 20, fnv(payload[24:]))
            keys.write_bytes(payload)
            with self.assertRaisesRegex(ValueError, "invalid shader indices"):
                build([(pack, keys)])

    def test_remaps_and_deduplicates(self):
        with TemporaryDirectory() as tmp:
            a = capture(Path(tmp), "base")
            b = capture(Path(tmp), "extended", extra=True)
            seed = build([a, b])
            self.assertEqual(seed, build([b]))
            self.assertEqual(struct.unpack_from("<2I", seed), (2, 1))
            self.assertEqual(struct.unpack_from("<6I", seed, 8), (21, 1, 42, 1, 0x80000001, 0))
            self.assertEqual(struct.unpack_from("<6I", seed, 32), (21, 1, 0, 0, 0x80000001, 0))
            self.assertEqual(len(seed), 8 + 48 + 308)
            previous = Path(tmp) / "previous.bin"
            previous.write_bytes(seed)
            self.assertEqual(build([a, b], previous), seed)
            previous.write_bytes(seed[:-1])
            with self.assertRaisesRegex(ValueError, "invalid seed size"):
                build([b], previous)

    def test_rejects_mismatched_and_damaged_inputs(self):
        with TemporaryDirectory() as tmp:
            pack, keys = capture(Path(tmp), "base")
            other, _ = capture(Path(tmp), "extended", extra=True)
            with self.assertRaisesRegex(ValueError, "requires pack"):
                build([(other, keys)])
            keys.write_bytes(keys.read_bytes()[:-1] + b"x")
            with self.assertRaisesRegex(ValueError, "invalid observed keys"):
                build([(pack, keys)])
            pack.write_bytes(pack.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, "corrupt shader table"):
                build([(pack, keys)])
