"""Check that each untagged file has an evidence trail, without needing Git history."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import engine_map  # noqa: E402
import record_index as records  # noqa: E402


class RecordTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.paths = set(records.src.units(records.ROOT))
        cls.untagged = cls.paths - {a.path for a in records.src.annotations() if a.status == "named"}
        cls.headers = records.headers(cls.untagged)
        cls.rows = list(records.resolve(cls.headers))

    def test_original_headers(self):
        self.assertEqual(len(set(self.headers.values())), 15)
        self.assertEqual(len(self.rows), 25)
        self.assertEqual(len({(r["path"], r["line"]) for r in self.rows}), 25)
        self.assertEqual(sum(r["method"] == "exact" for r in self.rows), 8)
        by_disc = {r["disc_rva"]: r for r in self.rows}
        self.assertEqual(by_disc["0x577aa8"]["tu2_rva"], "0x591870")
        # These two switch order across the builds.
        self.assertEqual(by_disc["0x4132a8"]["tu2_rva"], "0x429eb8")
        self.assertEqual(by_disc["0x4132f8"]["tu2_rva"], "0x429db0")
        for rva, arg in (("0x580128", "long"), ("0x580270", "float")):
            r = by_disc[rva]
            line = (records.ROOT / r["path"]).read_text(encoding="utf8").splitlines()[r["line"]-1]
            self.assertIn(f"{arg} search_value", line)

    def test_changed_inventory_rejected(self):
        incomplete = self.headers.copy()
        incomplete.pop("0x577aa8")
        with self.assertRaises(ValueError):
            list(records.resolve(incomplete))
        swapped = dict(self.headers, **{"0x577aa8": self.headers["0x4132a8"]})
        with self.assertRaises(ValueError):
            list(records.resolve(swapped))

    def test_scope_and_evidence(self):
        ratings = engine_map.reviews(self.paths)
        self.assertEqual(self.untagged, set(self.headers.values()) | records.SPECIAL.keys())
        self.assertEqual(Counter(ratings[path][0] for path in self.untagged),
                         {"Verified": 19, "Understood": 2})
        links = engine_map.references()
        for path in self.untagged:
            self.assertTrue(any(page == "unit-reviews.md" for _, _, page in links[path]))


if __name__ == "__main__":
    unittest.main()
