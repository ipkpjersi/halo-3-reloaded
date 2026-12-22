"""Pass measured death requests and prior damage to the attribution test."""

from pathlib import Path
import subprocess
import sys
import tempfile

import death_credit
import vitality
from source_fixture import compile_fixture, source


def main():
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        content = "#define EXPORT_DEATHS 1\n" + vitality.declarations()
        content += next(source({"objectslibxbox/damage.cpp": ("object_cause_default_damage",)}))
        exe = compile_fixture("vitality.cpp", tmp, content)
        hits = subprocess.check_output([str(exe)], cwd=tmp)
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        content = "#define IMPORT_DEATHS 1\n" + death_credit.declarations()
        exe = compile_fixture("death_credit.cpp", tmp, content + "\n\n".join(source(death_credit.FUNCTIONS)))
        result = subprocess.run([str(exe)], cwd=tmp, input=hits, stdout=subprocess.PIPE, check=True)
        sys.stdout.write(result.stdout.decode("ascii").replace("\r\n", "\n"))


if __name__ == "__main__":
    main()
