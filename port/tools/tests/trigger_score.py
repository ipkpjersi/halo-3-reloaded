"""Replay two teammates' trigger inputs through impact, damage, credit and Slayer."""

from pathlib import Path
import subprocess
import tempfile

import projectile_flight
import shot_credit
import slayer_scoring
import vitality
import weapon_firing
from source_fixture import compile_fixture, source


def scoring():
    return "\n".join((
        slayer_scoring.declarations(),
        *source(slayer_scoring.FUNCTIONS),
        "struct real_vector3d { float i,j,k; }; struct real_point3d { float x,y,z; };",
        vitality.block("include/objects/object_types.h", "struct s_damage_owner {", "typedef char obj_types_size_object_id"),
        vitality.block("include/objects/damage_aftermath_types.h", "struct s_damage_aftermath_result_data", "#endif"),
        '#include "trigger_aftermath.h"',
        *source({"blamlibxbox/game_engine_notifications.cpp": ("game_engine_player_damaged_player",)}),
        "namespace aftermath {",
        *source({"objectslibxbox/units.cpp": ("unit_damage_aftermath_apply",)}),
        "}",
    ))


def stages():
    yield "FIRE", "\n".join((weapon_firing.declarations(), *source(shot_credit.FUNCTIONS),
                             *source(weapon_firing.FUNCTIONS)))
    yield "FLIGHT", projectile_flight.declarations()
    yield "DAMAGE", vitality.declarations()
    yield "SCORE", scoring()


def main():
    # Each stage consumes just the preceding numeric rows. Do not retain executables.
    rows = b""
    for stage, bodies in stages():
        with tempfile.TemporaryDirectory() as folder:
            exe = compile_fixture("trigger_score.cpp", Path(folder), bodies, [f"-DCHAIN_{stage}", "-I", str(Path(__file__).resolve().parent)])
            rows = subprocess.run([str(exe)], cwd=folder, input=rows, stdout=subprocess.PIPE, check=True).stdout
    print(rows.decode("ascii").replace("\r\n", "\n"), end="")


if __name__ == "__main__":
    main()
