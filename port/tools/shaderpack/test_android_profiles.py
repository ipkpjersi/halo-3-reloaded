"""Portable draw lists contain identities and state, never module indices or shader code."""

from pathlib import Path
import struct
import unittest

from android_profiles import MAPS, portable, profiles


def decode(data):
    count, states, maps = struct.unpack_from("<III", data)
    pos = 12 + 24 * count + 308 * states
    table = list(portable(struct.pack("<II", count, states) + data[12:pos]))
    lists = {}
    for _ in range(maps):
        mid, n = struct.unpack_from("<II", data, pos)
        lists[mid] = [table[i] for i in struct.unpack_from(f"<{n}I", data, pos + 8)]
        pos += 8 + n * 4
    if pos != len(data):
        raise ValueError("trailing data")
    return table, lists


class AndroidProfilesTest(unittest.TestCase):
    def test_first_use_beats_predictions_and_maps_share_storage(self):
        a, b, c, common = [(1, i, 0, bytes(308)) for i in (2, 3, 4, 5)]
        maps = {400: {1, 2, 3, 4, 5}, 3010: {1, 2, 3, 5}}
        data = profiles(maps, [(400, [b, a, b]), (3010, [a, b])], [common, c, a])
        table, lists = decode(data)
        self.assertEqual(table, [b, a, c])
        self.assertEqual(lists, {400: [b, a, c], 3010: [a, b]})

    def test_startup_uses_repeated_draws_only_after_the_menu(self):
        menu, a, b, c, guess = [(1, i, 0, bytes(308)) for i in range(2, 7)]
        maps = {330: {1, 2, 3, 4, 5, 6}, 340: {1, 2, 3, 4}, 400: {1, 3, 4}}
        captures = [(0, [menu]), (330, [a, b, c]), (330, [c]), (340, [b, a])]
        _, lists = decode(profiles(maps, captures, [guess]))
        self.assertEqual(lists[0], [menu, a, b])
        self.assertEqual(lists[330], [a, b, c, guess])
        self.assertEqual(lists[340], [b, a])

    def test_dynamic_state_and_bounds(self):
        data = struct.pack("<IIQQII", 1, 1, 1, 2, 0x80000001, 0) + bytes([1]) * 308
        vs, ps, kind, state = next(portable(data))
        self.assertEqual((vs, ps, kind), (1, 2, 1))
        self.assertEqual(state, bytes([1]) * 12 + bytes(92) + bytes([1]) * 204)
        with self.assertRaises(ValueError):
            list(portable(data[:-1]))

    def test_installed_profiles(self):
        path = Path(__file__).resolve().parents[2] / "data" / "pipeline_maps_android.bin"
        table, lists = decode(path.read_bytes())
        self.assertLessEqual(len(table), 8192)
        self.assertTrue(set(MAPS.values()).issubset(lists))
        for mid, keys in lists.items():
            self.assertTrue(keys, mid)
            self.assertEqual(len(keys), len(set(keys)), mid)
