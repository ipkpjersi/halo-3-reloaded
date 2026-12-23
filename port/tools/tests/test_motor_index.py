"""Check the program and action table joins against the current PC sources."""

from pathlib import Path
import sys
import unittest

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
from motor_index import ROOT, tables  # noqa: E402


class MotorTables(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = tables(ROOT)

    def test_registration_sizes_and_lines(self):
        sources = {}
        for name, (header, rows) in self.data.items():
            for row in rows:
                self.assertEqual(len(header), len(row))
                if name == "tasks":
                    file, line = row[7].split(":")
                    marker = "s_motor_task_definition"
                else:
                    file = "motor_programs.cpp"
                    line = row[2] if name == "programs" else row[3]
                    marker = "c_motor_program_definition" if name == "programs" else row[2]
                if line:
                    if file not in sources:
                        sources[file] = (ROOT / "tu/objectslibxbox" / file).read_text(encoding="utf-8").splitlines()
                    self.assertIn(marker, sources[file][int(line) - 1])

    def test_ground_and_air_programs(self):
        programs = self.data["programs"][1]
        self.assertEqual(len(programs), 16)
        self.assertEqual(programs[0][7:9], ["biped_ground_update", "biped_ground_move"])
        self.assertEqual(programs[1][7:9], ["biped_airborne_update", "biped_airborne_move"])
        tasks = self.data["tasks"][1]
        self.assertEqual(len(tasks), 133)
        self.assertEqual(len({r[7] for r in tasks}), 68)
        self.assertTrue(all(r[6] for r in tasks))
        self.assertEqual({r[3] for r in tasks if not r[4]}, {21, 22, 25, 42})
        self.assertEqual([r[0] for r in tasks if r[8] == "biped_force_airborne_submit"], [0, 5, 6, 7, 9])
        self.assertTrue(any(r[0] == 1 and r[8] == "ping_task_submit" for r in tasks))

    def test_action_aliases(self):
        actions = self.data["actions"][1]
        self.assertEqual(len(actions), 84)
        self.assertEqual(actions[0][2:], actions[6][2:])
        self.assertEqual(actions[20][4], "unit_action_vehicle_exit_submit")
        self.assertEqual([r[1] for r in actions if r[2] == "0"], ["_action_token"])


if __name__ == "__main__":
    unittest.main()
