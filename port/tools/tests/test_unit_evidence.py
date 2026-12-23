"""Keep example-level evidence separate from behaviour reviews."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import engine_map
import unit_evidence as evidence


class UnitEvidence(unittest.TestCase):
    def test_definition_required_at_reviewed_line(self):
        row = dict(path="tu/a.cpp", line="1", symbol="jump")
        for text in ("// jump() {}", "void jump();", "void highjump() {}",
                     "if (jump()) {}", "jump == 0;", "\nvoid jump() {}"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                evidence.example(row, text)
        self.assertEqual(evidence.example(row, "void jump()\n{}"), "function")
        self.assertEqual(evidence.example(row, "int jump = 92;"), "data")

    def test_body_observations_are_local(self):
        code = "\nint jump() {\n  if (ready()) { x = go(); }\n  return x;\n}\nvoid next() {}"
        row = dict(path="tu/a.cpp", line="2", symbol="jump", kind="function")
        evidence.body_notes(code, row)
        self.assertEqual(row["body_calls"], "ready,go")
        self.assertEqual((row["assignment_line"], row["return_line"]), (3, 4))

    def test_reject_duplicate_examples(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "a.cpp").write_text("void jump() {}")
            ledger = root / "test.tsv"
            ledger.write_text("path\tline\tsymbol\tscope\n" + "a.cpp\t1\tjump\tJump\n" * 2)
            with self.assertRaisesRegex(ValueError, "duplicate"):
                evidence.scopes({"a.cpp"}, ledger, root)

    def test_current_inventory(self):
        paths = set(evidence.src.units(evidence.src.ROOT))
        scopes = evidence.scopes(paths)
        self.assertEqual(set(scopes), {a.path for a in evidence.src.annotations() if a.status == "named"})
        reviews = engine_map.reviews(paths)
        self.assertEqual(set(reviews), paths)
        for path, row in scopes.items():
            rating, scope, link = reviews[path]
            if rating == "Identified":
                self.assertEqual((scope, link), (row["scope"], row["review"]))
            else:
                self.assertIn("-reviews.md:", link)
        engine_map.references()


if __name__ == "__main__":
    unittest.main()
