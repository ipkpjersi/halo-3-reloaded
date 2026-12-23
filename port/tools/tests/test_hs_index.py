"""Offline checks for the script slot index. Run directly with Python 3.9+."""

from pathlib import Path
import sys
import unittest

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
from hs_index import index, parse_tables  # noqa: E402


SAMPLE = """
static const s_hs_function_definition_storage<1> k_hs_fn_a = { _hs_type_void, 0, shared, 0, 1, { _hs_type_short } };
static const s_hs_function_definition_storage<1> k_hs_fn_b = { _hs_type_boolean, 0, shared, 0, 0, { 0 } };
const hs_function_definition *hs_function_table[] = {
    (const hs_function_definition *)&k_hs_fn_b, (const hs_function_definition *)&k_hs_fn_a,
};
const s_campaign_relay_function k_campaign_relay_functions[] = {
    { shared, _campaign_relay_local }, // shared by two slots
    { 0, 0 }
};
"""


class ScriptIndex(unittest.TestCase):
    def test_slot_order_and_aliases(self):
        entries, relay = parse_tables(SAMPLE)
        self.assertEqual([(r[1], r[2], relay[r[0]]) for r in entries],
                         [("boolean", "", "local"), ("void", "short", "local")])

    def test_reject_incomplete_tables(self):
        for old, new in [("&k_hs_fn_b", "&k_hs_fn_x"), ("1, { _hs_type_short", "2, { _hs_type_short"),
                         ("{ shared,", "{ missing,"), ("{ 0, 0 }", ""), ("&k_hs_fn_b", "nullptr")]:
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                parse_tables(SAMPLE.replace(old, new))

    def test_checked_in_table(self):
        rows = list(index(TOOLS.parents[1]))
        self.assertEqual(len(rows), 1465)
        self.assertEqual([r[0] for r in rows if not r[2]], [3])
        self.assertEqual(sum(r[1] == "main_noop_evaluate" for r in rows), 493)
        self.assertEqual(rows[42][1], "hs_teleport_players_not_in_trigger_volume_evaluate")
        self.assertEqual(rows[42][3:6], ("unlisted", "void", "trigger_volume,cutscene_flag"))
        self.assertEqual(rows[127][3], "local")
        self.assertEqual(rows[800][3], "state")
        self.assertEqual(rows[971][3], "transient")
        self.assertEqual(rows[917][3], "unlisted")


if __name__ == "__main__":
    unittest.main()
