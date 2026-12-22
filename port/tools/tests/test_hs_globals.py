"""Offline tests for external global identity, storage and campaign relay."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hs_globals as hs  # noqa: E402


SOURCE = """
hs_global_external *hs_external_globals[] = {
    &retail_73ff10[(0x73ff18 - 0x73ff10) / 8], // deliberately reversed
    (hs_global_external *)&g_ai_debug_throttled_global,
    &retail_73ff10[(0x73ff10 - 0x73ff10) / 8],
};
static hs_global_external s_hs_global_external_records[2] = {
    { _hs_type_boolean, 0 },
    { _hs_type_real, &scale },
};
hs_global_external *hs_external_globals[] = {
    &s_hs_global_external_records[1], (hs_global_external *)&g_ai_debug_throttled_global,
    &s_hs_global_external_records[0],
};
"""
XML = b"""<root>
<global opcode="0x2" name="last" type="long"/>
<global opcode="0x0" name="first" type="boolean"/>
<global opcode="0x1" name="" type="real" null="true"/>
</root>"""
C20 = {"first": ("boolean", 1), "guess": ("real", 5), "last": ("long_integer", 9)}
ROWS = [(0, "", "boolean", "&b"), (1, "", "real", "0"), (2, "", "long_integer", "&n")]


class GlobalsTests(unittest.TestCase):
    def test_pointer_order_and_special_record(self):
        first, middle, last = hs.records(SOURCE)
        self.assertEqual(first[:2], ("real", "&scale"))
        self.assertIsNone(middle)
        self.assertEqual(last[:2], ("boolean", "0"))

    def test_invalid_tables_fail(self):
        for source in (SOURCE.replace("0x73ff18", "0x73ff17"),
                       SOURCE.replace("records[1]", "records[0]"),
                       SOURCE.replace("records[2]", "records[3]"),
                       SOURCE.replace("0x73ff18", "0x73ff10").replace("records[1]", "records[0]"),
                       SOURCE.replace("&scale", "unparsed()")):
            with self.subTest(source=source), self.assertRaises(ValueError):
                hs.records(source)

    def test_only_complete_matching_gaps_get_candidates(self):
        result = hs.compare(ROWS, XML, C20)
        self.assertEqual(result[1][-5:], ("", "true", "positional", "guess", 5))
        for refs in (dict(C20, guess=("boolean", 5)), {"first": C20["first"]},
                     {"first": C20["first"], "last": C20["last"]}):
            self.assertEqual(hs.compare(ROWS, XML, refs)[1][-3], "unknown")
        backed = [ROWS[0], (1, "", "real", "&scale"), ROWS[2]]
        self.assertEqual(hs.compare(backed, XML, C20)[1][-3], "unknown")

    def test_bad_reference_data_fails(self):
        for xml in (XML.replace(b"0x2", b"0x1"), XML.replace(b"real", b"boolean"),
                    XML.replace(b"0x0", b"0x3")):
            with self.assertRaises(ValueError):
                hs.compare(ROWS, xml, C20)
        with self.assertRaises(ValueError):
            hs.compare(ROWS, XML, dict(C20, first=("short_integer", 1)))

    def test_source_policy_and_aliases(self):
        rows = hs.index(hs.ROOT)
        self.assertEqual(len(rows), 1262)
        self.assertEqual(Counter(r[6] for r in rows),
                         dict(no_storage=1038, past_limit=1, eligible=220, check_tls=1, excluded_type=2))
        self.assertEqual([r[0] for r in rows if r[6] == "excluded_type"], [707, 708])
        self.assertEqual(rows[1238][1:4], ("0x84D6", "boolean", "&tls_actor_globals()->throttled"))
        self.assertEqual(rows[1238][6], "check_tls")
        self.assertEqual(rows[1239][3], "&g_rasterizer_requested_buffer_2_frames")
        self.assertEqual(rows[-1][3], "0")
        self.assertEqual(rows[-1][6], "past_limit")
        self.assertEqual(rows[715][5], "725,730,733,784,805")
        self.assertEqual(len({r[3] for r in rows if r[5]}), 35)
        self.assertEqual(sum(bool(r[5]) for r in rows), 109)
        for slot, _, _, address, _, aliases, _ in rows:
            if aliases:
                self.assertNotEqual(address, "0")
                for other in map(int, aliases.split(",")):
                    self.assertEqual(rows[other][3], address)
                    self.assertIn(str(slot), rows[other][5].split(","))

    @unittest.skipUnless(all((hs.refs.CACHE / spec[0]).exists()
                             for spec in (hs.refs.ASSEMBLY, hs.C20_GLOBALS)), "requires --fetch")
    def test_pinned_references(self):
        c20 = hs.prototypes(hs.refs.reference(hs.C20_GLOBALS, False))
        self.assertEqual(len(c20), 1307)
        rows = hs.compare(hs.index(hs.ROOT), hs.refs.reference(hs.refs.ASSEMBLY, False), c20)
        self.assertEqual(Counter(r[9] for r in rows),
                         dict(unknown=354, named=220, assembly_only=5, positional=683))
        self.assertEqual([r[0] for r in rows if r[3] != "0" and not r[7]], [1238])
        self.assertEqual([r[0] for r in rows if r[3] == "0" and r[7]], [40, 1025, 1043])
        self.assertEqual([r[0] for r in rows if (r[3] == "0") != (r[8] == "true")], [1238])


if __name__ == "__main__":
    unittest.main()
