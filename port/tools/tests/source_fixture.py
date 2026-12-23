"""Extract selected TU functions and run a small, standalone CPU fixture."""

from pathlib import Path
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def selections(functions, *, read_unit=None):
    """Yield source coordinates and the exact body copied into a fixture."""
    for unit, names in functions.items():
        text = (read_unit(unit) if read_unit else
                (ROOT / "tu" / unit).read_text(encoding="utf-8"))
        for name in names:
            # A wrapped call in an if condition can begin a line with just indentation.
            # Require a return type before the function name.
            signature = (r'^ *\w[\w "]* (?:\* *)?' + re.escape(name)
                         + r'\((?:[^;{}/]|//[^\n]*)*\)\s*(?:const\s*)?\{')
            starts = list(re.finditer(signature, text, re.M))
            if len(starts) != 1:
                raise ValueError(f"Expected one body for {name} in {unit}")
            start = starts[0].start()
            body = text[start:text.index("\n}", start) + 2]
            if body.count("{") != body.count("}"):
                raise ValueError(f"Check block boundaries for {name}")
            yield unit, name, text.count("\n", 0, start) + 1, body


def source(functions):
    for _, _, _, body in selections(functions):
        yield body


def compile_fixture(name, tmp, content, flags=()):
    (tmp / "decisions.inc").write_text(content, encoding="utf-8")
    exe = tmp / ("fixture.exe" if os.name == "nt" else "fixture")
    subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-Wno-multichar",
                    *flags, "-I", str(tmp), "-I", str(ROOT / "include"), str(HERE / name), "-o", str(exe)],
                   check=True, cwd=tmp)
    return exe


def run(name, functions, declarations=""):
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        exe = compile_fixture(name, tmp, declarations + "\n\n".join(source(functions)))
        subprocess.run([str(exe)], check=True, cwd=tmp)


def run_cli(name, functions, declarations="", *, description=None):
    """Opt in to a coverage report for a single fixture with no other options."""
    import argparse
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("--coverage", action="store_true", help="report TU function calls and branch outcomes")
    if parser.parse_args().coverage:
        from fixture_coverage import report_functions
        report_functions(name, functions, declarations)
    else:
        run(name, functions, declarations)
