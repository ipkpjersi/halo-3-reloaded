"""Nothing in a bot's turn looks at the match as it is this very tick (port/sdk/online/mp_bots_moment.inl).

Bots play on the match as it was one reaction ago, handed to them under the plain names (g_obj_players, g_hazards...).
The compiler stops a turn from writing to those. This stops it from going round them: the `..._live` tables, and other
players' shields read straight from the game, are for the shared work done once a tick, before any bot's turn.
"""
import pathlib
import re
import unittest

ONLINE = pathlib.Path(__file__).resolve().parents[2] / "sdk" / "online"
TABLES = ["g_obj_players", "g_action_spots", "g_hazards", "g_hazard_count", "g_world", "g_vehicles", "g_plan_seen",
          "g_plan_fights", "g_plan_aims", "g_reason_read", "g_pic_player_place", "g_director"]
# The shared work of a tick, and what writes to a table when something happens.
SHARED = {"record_action_spot", "update_live_action_spots", "nav_ensure_built", "obj_update_roster", "update_hazards",
          "veh_scan", "game_world_tick", "picture_reset", "picture_shared_tick", "plan_note_sighting",
          "plan_scan_fights", "reason_tick", "reason_take_advice", "team_player_tick", "team_strategy",
          "director_broadcast", "director_send", "director_evidence", "director_coach", "director_tick"}
# A bot's own notes, kept in the same table.
OWN = {"director_observe", "director_contact", "director_map", "port_bot_ai_generate_action"}
# (Its own body, or a line for the simulation log.)
SHIELDS = {"obj_update_roster", "update_hazards", "veh_scan", "plan_scan_fights", "team_player_tick", "game_world_log",
           "record_tick", "record_poll", "rec_header", "rec_frame"}
START = re.compile(r"^(?!typedef|struct|enum|namespace|return|else|if|for|while|switch|do\b)[A-Za-z_][\w:<>,\*&\s\"]*?[\*&\s](\w+)\(")


def functions():
    """(file, line number, function it is in, line without comments and text), for all the bot code."""
    for path in sorted(ONLINE.glob("mp_bots*")):
        if path.name == "mp_bots_moment.inl" or path.suffix not in (".inl", ".cpp"):
            continue
        where = ""
        for number, line in enumerate(path.read_text(encoding="latin-1").splitlines(), 1):
            m = START.match(line)
            if m and not line.rstrip().endswith(";"):
                where = m.group(1)
            elif line.startswith("static ") or line.startswith("#define"):
                where = ""  # (a table being set up)
            code = re.sub(r'"(\\.|[^"\\])*"', '""', line).split("//")[0]
            yield path.name, number, where, code
            if line.startswith("}"):
                where = ""


class Senses(unittest.TestCase):
    def test_the_match_as_it_is_belongs_to_the_shared_tick(self):
        live = re.compile(r"\b(%s)_live\b" % "|".join(TABLES))
        found = set()
        for name, number, where, code in functions():
            for table in live.findall(code):
                found.add(table)
                if where:
                    self.assertIn(where, SHARED | OWN, f"{name}:{number} {where} reads {table}_live. In a bot's turn "
                                  f"use {table}: it is what the bot has had time to take in")
        self.assertEqual(found, set(TABLES), "a table was renamed: this test no longer looks for it")

    def test_a_shield_is_read_as_the_bot_saw_it(self):
        read = re.compile(r"(\w+)(?:->object|)(?:->|\.)(?:object\.)?(?:shield|body)_vitality\b")
        for name, number, where, code in functions():
            for who in read.findall(code):
                if "telemetry" in name or where in SHIELDS or who in ("my_unit", "u", "tu", "old_unit"):
                    continue
                if "tele_event" in code or "(long)(best_enemy_unit" in code or "rec_unit_byte" in code:
                    continue
                self.fail(f"{name}:{number} {where} reads {who}'s shield this very tick: use g_obj_players[...].shield")


if __name__ == "__main__":
    unittest.main()
