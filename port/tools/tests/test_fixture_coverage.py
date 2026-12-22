"""Check profile attribution without running a compiler or loading game data."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fixture_coverage import measures
from source_fixture import selections


class FixtureCoverage(unittest.TestCase):
    body = "bool can_fire(int n)\n{\n    return n > 1;\n}"
    content = "int stub() { return 1; }\n" + body
    selected = [("example.cpp", "can_fire", 51, body)]

    def profile(self):
        return {
            "count": 3,
            "filenames": ["decisions.inc", "standin.h"],
            "regions": [[3, 1, 5, 2, 3, 0, 0, 0]],
            "branches": [[4, 12, 4, 17, 3, 0, 0, 0, 4], [4, 2, 4, 5, 0, 0, 1, 0, 4]],
        }

    def test_coordinates_and_exclusions(self):
        other = self.profile()
        other["filenames"][0] = "stubs.inc"
        rows = list(measures(self.content, self.selected, [other, self.profile()]))
        self.assertEqual(rows, [("tu/example.cpp", 51, "can_fire", 3, 1, 2, "53:12:F")])

    def test_missing_and_ambiguous(self):
        for functions in ([], [self.profile(), self.profile()]):
            with self.assertRaises(ValueError):
                list(measures(self.content, self.selected, functions))
        with self.assertRaises(ValueError):
            list(measures(self.content + self.body, self.selected, [self.profile()]))

    def test_never_called_is_preserved(self):
        fn = self.profile()
        fn["count"] = 0
        fn["branches"][0][4] = 0
        row, = measures(self.content, self.selected, [fn])
        self.assertEqual(row[3:], (0, 0, 2, "53:12:T,53:12:F"))

    def test_line_comment_in_wrapped_signature(self):
        selected, = selections({"objectslibxbox/weapons.cpp": ("weapon_barrel_is_ready_to_fire",)})
        self.assertIn("long *__restrict recovery_ticks", selected[-1])
        self.assertTrue(selected[-1].startswith('extern "C" bool weapon_barrel_is_ready_to_fire('))

    def test_pointer_and_const_bodies(self):
        selected = list(selections({
            "blamlibxbox/game_engine.cpp": ("get_current_entry",),
            "blamlibxbox/game_engine_default.cpp": ("c_game_engine::team_is_enemy",),
        }))
        self.assertIn("*get_current_entry(", selected[0][-1])
        self.assertIn(") const\n{", selected[1][-1])


if __name__ == "__main__":
    unittest.main()
