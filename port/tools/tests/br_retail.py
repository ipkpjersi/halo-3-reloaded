"""Run the BR timing fixture with selected pre-port-fix bodies from repository history."""
import argparse
from pathlib import Path
import subprocess
import tempfile

import br_trace
import shot_events
import trigger_score
import weapon_replay
from source_fixture import HERE, ROOT, compile_fixture, selections, source

DISC_SOURCE = "85cd911927547bfcaa37e8c0ca6f956efb156e56"


def historical(unit):
    return subprocess.check_output(["git", "show", DISC_SOURCE + ":tu/" + unit],
                                   cwd=ROOT, encoding="utf-8")


def substitute(text, functions):
    for unit, name, _, body in selections(functions, read_unit=historical):
        current = next(source({unit: (name,)}))
        if text.count(current) != 1:
            raise ValueError("missing or ambiguous selection " + name)
        text = text.replace(current, body)
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    args = parser.parse_args()
    profile = br_trace.profile(args.maps)
    stages = trigger_score.stages()
    fire, _, damage = (next(stages)[1] for _ in range(3))
    fire = substitute(fire, {"objectslibxbox/weapons.cpp": (
        "weapon_update", "weapon_barrel_fire", "weapon_barrel_recover", "weapon_barrel_add_fire_error",
        "weapon_fire_barrels", "weapon_barrel_create_projectiles")})
    events = substitute("\n".join(source(shot_events.FUNCTIONS)), {
        "networkinglibxbox/simulation_game_action.cpp": ("simulation_action_weapon_fire",),
        "networkinglibxbox/simulation_game_weapons.cpp": (
            "c_simulation_weapon_fire_event_definition::apply_game_event",)})
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        vitality = compile_fixture("br_trace_flight.cpp", tmp, damage, ("-DDEPLETION", "-I", str(HERE)))
        profile += br_trace.run(vitality, "")
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        br_trace.prepare(tmp)
        motion = tmp / "motion.inc"
        motion.write_text(substitute(motion.read_text(encoding="utf-8"), {
            "networkinglibxbox/simulation_game_interface.cpp": (
                "simulation_game_build_predicted_weapon", "simulation_game_reconstruct_simulated_action")}),
            encoding="utf-8")
        exe = weapon_replay.compile_weapon(tmp, fire, "br_retail.cpp", events=events)
        print(br_trace.run(exe, profile), end="")


if __name__ == "__main__":
    main()
