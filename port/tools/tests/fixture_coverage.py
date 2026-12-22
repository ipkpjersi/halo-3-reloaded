"""Measure extracted TU bodies in a small CPU fixture, independently of the stubs."""

import csv
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from source_fixture import compile_fixture, selections


def profile_stage(name, content, flags=(), inputs=None):
    """Use the local LLVM runtime and keep all intermediate profiles temporary."""
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        exe = compile_fixture(name, tmp, content, (*flags, "-fprofile-instr-generate", "-fcoverage-mapping"))
        env = dict(os.environ, LLVM_PROFILE_FILE=str(tmp / "test.profraw"))
        stream = sys.stderr if inputs is None else subprocess.PIPE
        run = subprocess.run([str(exe)], cwd=tmp, env=env, input=inputs, stdout=stream, check=True)
        subprocess.run(["llvm-profdata", "merge", "-sparse", "test.profraw", "-o", "test.profdata"],
                       cwd=tmp, check=True)
        raw = subprocess.check_output(
            ["llvm-cov", "export", str(exe), "-instr-profile=test.profdata", "-skip-expansions"], cwd=tmp)
        return run.stdout, json.loads(raw)["data"][0]["functions"]


def profile(name, content):
    return profile_stage(name, content)[1]


def measures(content, selected, functions):
    # LLVM reports physical coordinates in decisions.inc, including regions for
    # stand-ins. Require an exact source copy and matching outer function braces.
    locations = {}
    for fn in functions:
        if not fn["regions"]:
            continue
        region = fn["regions"][0]
        file_id = region[5]
        if Path(fn["filenames"][file_id]).name != "decisions.inc":
            continue
        key = (region[0], region[2])
        locations.setdefault(key, []).append(fn)
    for unit, symbol, line, body in selected:
        if content.count(body) != 1:
            raise ValueError(f"Expected one exact copy of {unit} {symbol}")
        start = content.count("\n", 0, content.index(body)) + 1
        first = start + body.count("\n", 0, body.index("{"))
        end = start + body.count("\n")
        matches = locations.get((first, end), [])
        if len(matches) != 1:
            raise ValueError(f"Expected one profile for {unit} {symbol}, got {len(matches)}")
        fn = matches[0]
        # Count the two possible outcomes of each reported condition in the
        # original body. Exclude expansions in test macros and other files.
        outcomes = hit = 0
        gaps = []
        for branch in fn["branches"]:
            if branch[6] != fn["regions"][0][5] or not first <= branch[0] <= end:
                continue
            for label, count in zip(("T", "F"), branch[4:6]):
                outcomes += 1
                if count:
                    hit += 1
                else:
                    gaps.append(f"{line + branch[0] - start}:{branch[1]}:{label}")
        yield ("tu/" + unit, line, symbol, fn["count"], hit, outcomes, ",".join(gaps))


def report(name, content, selected):
    rows = list(measures(content, selected, profile(name, content)))
    write_report((name, *row) for row in rows)


def write_report(rows):
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(["fixture", "path", "line", "symbol", "calls", "observed_outcomes",
                     "reported_outcomes", "unseen_line_column_outcome"])
    writer.writerows(rows)


def report_functions(name, functions, declarations=""):
    selected = list(selections(functions))
    report(name, declarations + "\n\n".join(body for _, _, _, body in selected), selected)
