"""Check local shot resolution, optionally replaying the projectile and damage fixtures."""

import argparse
import csv
import io
import subprocess
import sys
import tempfile
from pathlib import Path

from source_fixture import HERE, ROOT, compile_fixture, selections

FUNCTIONS = {"blamlibxbox/game_engine_notifications.cpp": (
    "notifications_next_shot_identifier", "game_engine_notify_shot_fired",
)}


def section(text, start, end):
    if text.count(start) != 1 or text.count(end) != 1:
        raise ValueError(f"Check SDK boundaries {start} .. {end}")
    return text[text.index(start):text.index(end, text.index(start))]


def sdk():
    folder = ROOT / "port/sdk/online"
    bots = (folder / "mp_bots.cpp").read_text(encoding="utf-8")
    shots = (folder / "mp_bots_shots.inl").read_text(encoding="utf-8")
    return "\n".join((
        section(bots, "static int obj_side_of(", "static void obj_update_roster("),
        section(shots, "#define BOT_SHOT_OPEN ", "static void bot_shots_log("),
        section(shots, "static void bot_shot_mark_landed(", "// What the firer was doing"),
        section(shots, "static void bot_shot_landed(", "// ---- The hand"),
        section(bots, 'extern "C" void port_bot_shot_landed(', "// The game's own aim assist, for a bot."),
    ))


def contacts():
    text = subprocess.check_output([sys.executable, "-B", str(HERE / "projectile_damage.py")])
    rows = list(csv.DictReader(io.StringIO(text.decode("ascii")), delimiter="\t"))
    if len(rows) != 15 or len({r["case"] for r in rows}) != len(rows):
        raise ValueError("Check projectile case set")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--coverage", action="store_true")
    mode.add_argument("--contacts", action="store_true", help="run projectile_damage.py first and relay landing counts")
    args = parser.parse_args()
    selected = list(selections(FUNCTIONS))
    content = "\n".join(b for _, _, _, b in selected) + "\n" + sdk()
    if args.coverage:
        from fixture_coverage import report
        report("shot_credit.cpp", content, selected)
        return
    rows = contacts() if args.contacts else []
    events = "".join(f"{int(r['shot_id'])} {int(r['landed_calls'])} {int(r['same_team'])}\n"
                     for r in rows)
    with tempfile.TemporaryDirectory() as folder:
        exe = compile_fixture("shot_credit.cpp", Path(folder), content)
        result = subprocess.run([str(exe)] + (["--contacts"] if rows else []), cwd=folder, input=events, text=True, check=True, stdout=subprocess.PIPE)
    if rows:
        print("case\tcallbacks\tshield_left\tbody_left\tplayer_hits\tenemy_landings")
        results = result.stdout.splitlines()
        if len(results) != len(rows):
            raise ValueError("Expected one credit result per contact case")
        for row, counts in zip(rows, results):
            print(row["case"], row["landed_calls"], row["shield_left"], row["body_left"], counts, sep="\t")


if __name__ == "__main__":
    main()
