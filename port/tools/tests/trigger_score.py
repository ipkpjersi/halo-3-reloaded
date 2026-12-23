"""Replay two teammates' trigger inputs through impact, damage, credit and Slayer."""

import argparse
from pathlib import Path
import subprocess
import tempfile

import projectile_flight
import shot_credit
import slayer_scoring
import vitality
import weapon_firing
from source_fixture import HERE, compile_fixture, selections

NOTIFY = {"blamlibxbox/game_engine_notifications.cpp": ("game_engine_player_damaged_player",)}
AFTERMATH = {"objectslibxbox/units.cpp": ("unit_damage_aftermath_apply",)}


def stages():
    # Select the exact bodies in each translation unit separately. In particular
    # the launch observer and the real projectile update have the same name.
    fire = list(selections({**shot_credit.FUNCTIONS, **weapon_firing.FUNCTIONS}))
    yield "FIRE", "\n".join([weapon_firing.declarations(), *(row[3] for row in fire)]), fire

    flight = selections({**projectile_flight.FUNCTIONS, **projectile_flight.BLAST})
    yield "FLIGHT", projectile_flight.declarations(), flight
    yield "DAMAGE", vitality.declarations(), vitality.selected_bodies()

    scoring = list(selections(slayer_scoring.FUNCTIONS))
    notify, = selections(NOTIFY)
    aftermath, = selections(AFTERMATH)
    content = "\n".join((
        slayer_scoring.declarations(),
        *(row[3] for row in scoring),
        "struct real_vector3d { float i,j,k; }; struct real_point3d { float x,y,z; };",
        vitality.block("include/objects/object_types.h", "struct s_damage_owner {", "typedef char obj_types_size_object_id"),
        vitality.block("include/objects/damage_aftermath_types.h", "struct s_damage_aftermath_result_data", "#endif"),
        '#include "trigger_aftermath.h"',
        notify[3],
        "namespace aftermath {",
        aftermath[3],
        "}",
    ))
    yield "SCORE", content, [*scoring, notify, aftermath]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--coverage", action="store_true", help="report calls within the joined cases alone")
    coverage = parser.parse_args().coverage
    if coverage:
        from fixture_coverage import measures, profile_stage, write_report

    # Each stage consumes just the preceding numeric rows. Do not retain executables.
    rows = b""
    report = []
    for stage, bodies, selected in stages():
        flags = (f"-DCHAIN_{stage}", "-I", str(HERE))
        if coverage:
            rows, functions = profile_stage("trigger_score.cpp", bodies, flags, rows)
            report.extend((stage, *row) for row in measures(bodies, selected, functions))
            del functions
        else:
            with tempfile.TemporaryDirectory() as folder:
                exe = compile_fixture("trigger_score.cpp", Path(folder), bodies, flags)
                rows = subprocess.run([str(exe)], cwd=folder, input=rows, stdout=subprocess.PIPE, check=True).stdout
    if coverage:
        write_report(report)
    else:
        print(rows.decode("ascii").replace("\r\n", "\n"), end="")


if __name__ == "__main__":
    main()
