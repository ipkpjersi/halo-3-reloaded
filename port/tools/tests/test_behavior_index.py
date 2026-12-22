"""Sanity checks for the PC registry and actor overrides."""

from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from behavior_index import CHILD_FIELDS, SLOT_FIELDS, merge, registry, tables  # noqa: E402


class BehaviorIndex(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.slots, cls.children = tables()

    def group(self, actor, parent):
        return [r["child"] for r in self.children if r["actor_type"] == actor and r["parent"] == parent]

    def test_slots_and_callbacks(self):
        self.assertEqual(len(self.slots), 197)
        self.assertEqual(Counter(s["kind"] for s in self.slots), {
            "empty": 28, "Behavior_impulse": 71, "Mutex_group": 23, "Joint_mutex_group": 1,
            "Primitive_behavior": 66, "Joint_primitive_behavior": 8,
        })
        self.assertEqual(self.slots[1]["decide"], "behavior_decide_prioritized")
        self.assertEqual(self.slots[46]["joint_type"], "_joint_type_blackboard")
        self.assertEqual(self.slots[196]["control"], "behavior_deploy_turret_control")
        self.assertTrue(all(set(row) <= set(SLOT_FIELDS) for row in self.slots))
        self.assertTrue(all(set(row) == set(CHILD_FIELDS) for row in self.children))

    def test_actor_order_and_disabled_child(self):
        self.assertEqual(len(self.children), 4200)
        self.assertEqual(self.group(3, 1)[:4], [188, 4, 194, 35])
        self.assertEqual(self.group(1, 1)[:5], [188, 4, 192, 194, 35])
        self.assertEqual(self.group(9, 1)[:5], [149, 188, 4, 194, 148])
        self.assertEqual(self.group(9, 46), [51, 50, 48, 47, 49, -1])
        self.assertEqual(self.group(20, 1)[3:11], [160, 163, 164, 170, 169, 159, 171, 161])
        self.assertEqual(self.group(3, 1).count(12), 2)

    def test_stale_sources_fail_closed(self):
        with self.assertRaisesRegex(ValueError, "constructor ID"):
            registry({"impulse": ("Behavior_impulse", "file:1", ["1", "0", "cb"])},
                     [("{ &impulse, 36, 0, false }", "file:2")])
        for op in (2, 3):
            with self.assertRaises(ValueError):
                list(merge([{"child": 1}], [(op, 2, {"child": 3, "source": "fixture"})]))


if __name__ == "__main__":
    unittest.main()
