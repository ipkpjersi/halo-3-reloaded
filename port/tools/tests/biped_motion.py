"""Run selected biped motor decisions against small CPU-only fixtures using Clang."""

from pathlib import Path
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
FUNCTIONS = {
    "objectslibxbox/biped_ground_motor_program.cpp": ("biped_ground_can_fall", "biped_ground_move"),
    "objectslibxbox/biped_airborne_motor_program.cpp": ("biped_airborne_physics_move", "biped_airborne_move"),
    "blamlibxbox/character_physics_mode_ground.cpp": ("character_physics_mode_ground_clamp_velocity_change",),
    "objectslibxbox/bipeds.cpp": ("biped_should_remain_active",),
    "blamlibxbox/havok.cpp": ("havok_object_set_velocities",),
    "objectslibxbox/motor_system_biped.cpp": ("motor_system_biped_set_desired_velocities",),
    "objectslibxbox/objects.cpp": ("objects_havok_controlling_body", "object_get_velocities"),
}


def source(functions):
    for unit, names in functions.items():
        text = (ROOT / "tu" / unit).read_text(encoding="utf-8")
        for name in names:
            starts = list(re.finditer(r'^[\w "]+ ' + name + r'\([^;{}]*\)\s*\{', text, re.M))
            if len(starts) != 1:
                raise ValueError(f"Expected one body for {name} in {unit}")
            start = starts[0].start()
            body = text[start:text.index("\n}", start) + 2]
            if body.count("{") != body.count("}"):
                raise ValueError(f"Check block boundaries for {name}")
            yield body


def run(name, functions):
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        (tmp / "decisions.inc").write_text("\n\n".join(source(functions)), encoding="utf-8")
        exe = tmp / ("motion.exe" if os.name == "nt" else "motion")
        subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-Wno-multichar",
                        "-I", str(tmp), "-I", str(ROOT / "include"), str(HERE / name), "-o", str(exe)],
                       check=True, cwd=tmp)
        subprocess.run([str(exe)], check=True, cwd=tmp)


if __name__ == "__main__":
    run("biped_motion.cpp", FUNCTIONS)
    run("position_corrections.cpp", {
        "networkinglibxbox/simulation_game_internal.cpp": ("simulation_evaluate_position_update",),
    })
