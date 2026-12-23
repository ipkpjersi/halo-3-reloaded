"""Offline regression tests for the HS opcode and documentation join."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hs_crosswalk as hs  # noqa: E402


def sample(*codes):
    return list(hs.typed_entries("".join(
        f"  - slug: unrelated\n    ```hsc\n    {code}\n    ```\n" for code in codes
    ).encode()))


def table(*functions):
    return hs.opcodes(("<root>" + "".join(functions) + "</root>").encode())


FIRST = '<function opcode="0x0" name="a" returnType="void" argc="1"><arg type="short"/></function>'
SECOND = '<function opcode="0x1" name="b" returnType="void" argc="1"><arg type="short"/></function>'
SOURCE = [(i, "handler", "", "local", "void", "short_integer", "0", i + 1) for i in range(2)]


class CrosswalkTests(unittest.TestCase):
    def test_opcode_beats_order_and_repeated_signature(self):
        entries = sample("(<void> b <short>)", "(<void> a <short>)", "(<void> b <short>)")
        rows, unused = hs.compare(SOURCE, table(SECOND, FIRST), entries)
        self.assertEqual([(r[2], *r[-2:]) for r in rows],
                         [("a", "exact", "5"), ("b", "duplicate", "1,9")])
        self.assertEqual(unused, [])

    def test_conflict_absence_and_extra_opcodes(self):
        entries = sample("(<void> b <long>)", "(<void> b <short>)", "(<void> a <long>)")
        rows, unused = hs.compare(SOURCE, table(FIRST, SECOND), entries)
        self.assertEqual([r[-2] for r in rows], ["conflict", "exact"])
        self.assertEqual(unused, [entries[0], entries[2]])
        rows, _ = hs.compare(SOURCE[:1], table(FIRST, SECOND), [])
        self.assertEqual([r[-2] for r in rows], ["absent"])

    def test_operators_and_special_forms(self):
        entries = sample("(< <number> <number>)", "(<boolean> < <number> <number>)",
                         "(<passthrough> cond (<test> <value>) [...])")
        self.assertEqual([e[1] for e in entries], ["<", "cond"])
        source = [(0, "0", "", "", "passthrough", "", "0x200", 1)]
        xml = table('<function opcode="0" name="cond" group="Cond" flags="2" returnType="passthrough"/>')
        rows, unused = hs.compare(source, xml, entries)
        self.assertEqual((rows[0][3], rows[0][-2]), ("no_evaluator", "special"))
        self.assertEqual(unused, entries[:1])

    def test_invalid_alignment_is_fatal(self):
        with self.assertRaises(ValueError):
            table(FIRST, FIRST)
        with self.assertRaises(ValueError):
            table(FIRST.replace('argc="1"', 'argc="0"'))
        for xml in (SECOND, FIRST.replace("short", "long"), FIRST.replace("void", "real"),
                    FIRST.replace("argc", 'flags="1" argc'), FIRST.replace("argc", 'null="true" argc')):
            with self.subTest(xml=xml), self.assertRaises(ValueError):
                hs.compare(SOURCE[:1], table(xml), [])

    @unittest.skipUnless(all((hs.CACHE / spec[0]).exists() for spec in (hs.C20, hs.ASSEMBLY)),
                         "run hs_crosswalk.py --fetch to enable the full comparison")
    def test_pinned_tables_and_checkout(self):
        xml = hs.opcodes(hs.reference(hs.ASSEMBLY, False))
        entries = list(hs.typed_entries(hs.reference(hs.C20, False)))
        rows, unused = hs.compare(hs.hs_index.index(hs.ROOT), xml, entries)
        self.assertEqual(set(xml) - {r[0] for r in rows}, set(range(1465, 1473)))
        self.assertEqual((len(entries), len(unused)), (1489, 60))
        self.assertEqual(Counter(r[-2] for r in rows),
                         dict(exact=1396, duplicate=8, special=25, conflict=2, absent=34))
        self.assertEqual([r[0] for r in rows if r[-2] == "conflict"], [872, 873])
        self.assertEqual([rows[i][2] for i in (3, 345, 391, 392, 772)],
                         ["cond", "ai_flood_disperse", "ai_set_task", "ai_set_objective", "game_rate"])


if __name__ == "__main__":
    unittest.main()
