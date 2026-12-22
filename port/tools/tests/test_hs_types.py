"""Offline regression checks for type IDs, registration ranges and conversion order."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hs_types as hs  # noqa: E402


class TypeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.header, cls.runtime, cls.names, cls.handlers = hs.load()
        cls.pairs = {(a, d): row for a, _, d, _, *row in
                     hs.dispatch(cls.runtime, cls.names, cls.handlers)}

    def test_usage(self):
        rows = list(hs.catalog(self.header, self.runtime, self.names, {}))
        self.assertEqual(len(rows), 83)
        self.assertEqual([sum(r[i] for r in rows) for i in range(4, 8)], [1465, 2239, 1262, 223])
        self.assertEqual([r[0] for r in rows if r[3] != "0"], [*range(5, 10), *range(50, 65)])
        self.assertEqual(sum(any(r[4:7]) for r in rows), 65)

    def test_coverage_and_registration_order(self):
        self.assertEqual(len(self.pairs), 83 * 83)
        self.assertEqual(Counter(r[0] for r in self.pairs.values()),
                         dict(identity=83, passthrough=82, name_target=567, resolve_name=49,
                              resolve_ai=7, object_fallback=511, registered=118, unregistered=5472))
        self.assertEqual(len({h for h, line in self.handlers.values()}), 14)
        self.assertEqual(self.pairs[6, 5][:2], ["registered", "hs_long_to_boolean"])
        self.assertEqual(self.pairs[5, 6][0], "unregistered")
        self.assertEqual(self.pairs[3, 72][0], "passthrough")
        self.assertEqual(self.pairs[72, 72][0], "identity")
        self.assertEqual(self.pairs[19, 31][1], "object_list_from_ai_reference")
        self.assertEqual(self.pairs[19, 67][1], "object_index_from_ai")
        self.assertEqual(self.pairs[67, 65][0], "object_fallback")
        self.assertEqual(self.pairs[72, 65][0], "resolve_name")
        self.assertEqual(self.pairs[65, 72][0], "name_target")

    def test_loop_bounds(self):
        for handler, expected in (("hs_data_to_void", range(5, 83)),
                                  ("hs_enum_to_real", range(50, 65)),
                                  ("hs_object_to_object_list", range(65, 72)),
                                  ("hs_object_name_to_object_list", range(72, 79))):
            self.assertEqual([a for (a, _), (h, _) in self.handlers.items() if h == handler],
                             list(expected))

    def test_identifier_order(self):
        source = (hs.ROOT / "tu/blamlibxbox/hs.cpp").read_text(encoding="utf8")
        rows = list(hs.identifiers(source, self.names))
        self.assertEqual(len(rows), 127)
        self.assertEqual(rows[0][1:5], ("game_difficulty", 0, "easy", 1))
        self.assertEqual(rows[-1][1:5], ("character_physics", 2, "biped", 3))
        for row in rows:
            self.assertIn(f'"{row[3]}"', source.splitlines()[row[5] - 1])
        changed = source.replace("{ 4, global_campaign_difficulty_level_names }",
                                 "{ 4, global_controller_index_names }")
        with self.assertRaises(ValueError):
            list(hs.identifiers(changed, self.names))

    def test_changed_source_fails_closed(self):
        with self.assertRaises(ValueError):
            hs.types(self.header.replace("_hs_type_ai = 19", "_hs_type_ai = 20"))
        _, values = hs.types(self.header)
        altered = self.runtime.replace("type < k_hs_type_count", "type <= k_hs_type_count")
        with self.assertRaises(ValueError):
            hs.registrations(altered, values)
        with self.assertRaises(ValueError):
            hs.registrations(self.runtime.replace("[_hs_type_boolean][_hs_type_real]",
                                                  "[_hs_type_boolean][_hs_type_short_integer]"), values)
        with self.assertRaises(ValueError):
            list(hs.dispatch(self.runtime.replace("actual_type == 19", "actual_type == 20"),
                             self.names, self.handlers))

    @unittest.skipUnless((hs.refs.CACHE / hs.refs.ASSEMBLY[0]).exists(), "requires --fetch")
    def test_reference_metadata(self):
        data = hs.refs.reference(hs.refs.ASSEMBLY, False)
        sizes, rules = hs.reference(data, self.names)
        source = (hs.ROOT / "tu/blamlibxbox/hs.cpp").read_text(encoding="utf8")
        differences = [(r[0], r[2]) for r in hs.identifiers(source, self.names, data) if r[3] != r[6]]
        self.assertEqual(differences, [(57, 4), (62, 1), (62, 2), (62, 3), (64, 0)])
        self.assertEqual(Counter(sizes.values()), {0: 5, 1: 1, 2: 37, 4: 40})
        self.assertEqual(len(rules), 19)
        self.assertEqual(rules["ai", "vehicle"], "listed,castOnly")
        for a, d in rules:
            self.assertNotEqual(self.pairs[self.names.index(a), self.names.index(d)][0], "unregistered")


if __name__ == "__main__":
    unittest.main()
