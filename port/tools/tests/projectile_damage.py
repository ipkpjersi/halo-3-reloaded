"""Replay direct and area projectile requests in the independently compiled vitality fixture."""

import subprocess
import sys
import tempfile
from pathlib import Path

import projectile_flight
import vitality
from source_fixture import compile_fixture, source


def main():
    # Only small numeric rows cross this boundary. The worlds have different
    # object indices and structure layouts and never share native memory.
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        content = "#define EXPORT_CONTACTS 1\n" + projectile_flight.declarations()
        exe = compile_fixture("projectile_flight.cpp", tmp, content)
        rows = subprocess.run([str(exe)], cwd=tmp, check=True, stdout=subprocess.PIPE).stdout
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        content = "#define IMPORT_CONTACTS 1\n" + vitality.declarations()
        content += next(source({"objectslibxbox/damage.cpp": ("area_of_effect_cause_damage_to_object_targets",)}))
        exe = compile_fixture("vitality.cpp", tmp, content)
        result = subprocess.run([str(exe)], cwd=tmp, input=rows, check=True, stdout=subprocess.PIPE)
        sys.stdout.write(result.stdout.decode("ascii").replace("\r\n", "\n"))


if __name__ == "__main__":
    main()
