"""Check source lookup boundaries and the manually reviewed function queue."""

from collections import Counter
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import source_index as si  # noqa: E402


class SourceIndex(unittest.TestCase):
    def test_address_spaces_and_invalid_markers(self):
        def marker(line, value, status):
            return si.Annotation("tu/hkbase/test.cpp", line, "address", value, "name", status)

        tags = [marker(1, "0x82123456", "named"), marker(2, "0x123456", "unnamed"),
                marker(3, "0x123456", "old-build"), marker(4, "0x123456?joined", "malformed")]
        self.assertEqual(si.index(tags), {0x123456: tags[:2]})

    def test_aliases_and_duplicate_locations(self):
        row = dict(kind="functions", library="hkcollide", object="Example.obj",
                   symbol="primary", notes="second alias")
        same = si.Annotation("tu/hkcollide/example.cpp", 2, "address", "0x1", "alias", "named")
        other = same._replace(path="tu/other/blah.cpp", symbol="primary")
        found = si.classify(row, [other, same])
        self.assertEqual(found["state"], "owner+alias")
        self.assertEqual(found["owner_annotations"], "tu/hkcollide/example.cpp:2")
        self.assertEqual(found["other_annotations"], "tu/other/blah.cpp:2")
        self.assertEqual(si.classify(row, [other])["state"], "other+symbol")
        self.assertEqual(si.classify(row, [])["state"], "no-tag")

    def test_declarations_and_comments_are_not_bodies(self):
        sample = '''// void draw() {}
/* void draw() {}
   void draw() {} */
const char *s = "void draw() {}";
void draw(int);
void draw(int i) { draw(); }
long Example::read() const throw()
#endif
{ return 1; }'''
        self.assertEqual(list(si.matching_bodies(sample, {"draw", "Example::read"})),
                         [("draw", 6), ("Example::read", 7)])
        self.assertEqual(si.source_name("?read@Example@@QBAJXZ"), "Example::read")
        self.assertEqual(si.source_name("??__EhkNullAgentInstance@@YAXXZ"), "")

    def test_current_havok_and_manual_review(self):
        index = si.index(si.annotations())
        hits = [r for r in si.rows(si.ROOT, index, si.TABLES) if r["rva"] == "0x63d8f8"]
        self.assertCountEqual([(r["kind"], r["state"]) for r in hits],
                              [("functions", "owner"), ("data", "other")])
        functions = si.rows(si.ROOT, index, ["functions"])
        havok = Counter()

        def collect():
            for row in functions:
                if row["library"].startswith("hk"):
                    havok[row["state"], row["library_states"]] += 1
                yield row

        cases = list(si.candidates(si.ROOT, collect()))
        self.assertEqual(sum(havok.values()), 2653)
        self.assertEqual(havok["no-tag", "generated"], 31)
        self.assertEqual(havok["no-tag", ""], 2)
        self.assertEqual(len(cases), 904)
        by_rva = {r["rva"]: r for r in cases}
        self.assertIn("hkSolverTimeDate.cpp:9", by_rva["0x68db18"]["locations"])
        self.assertIn("game.cpp:1973", by_rva["0x1c9d88"]["locations"])
        self.assertEqual(by_rva["0x1ae788"]["candidate"], "multiple")
        unresolved = [r["rva"] for r in cases if r["candidate"] not in ("owner", "other")]
        notes = (si.ROOT / "docs/engine/source-candidates.md").read_text(encoding="utf-8")
        self.assertCountEqual(unresolved, re.findall(r"^\| \x60(0x[0-9a-f]+)\x60 \|", notes, re.M))


if __name__ == "__main__":
    unittest.main()
