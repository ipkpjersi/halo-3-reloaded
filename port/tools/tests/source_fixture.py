"""Extract selected TU functions and run a small, standalone CPU fixture."""

from pathlib import Path
import os
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def source(functions):
    for unit, names in functions.items():
        text = (ROOT / "tu" / unit).read_text(encoding="utf-8")
        for name in names:
            # A wrapped call in an if condition can begin a line with just indentation.
            # Require a return type before the function name.
            signature = (r'^ *\w[\w "]* (?:\* *)?' + re.escape(name)
                         + r'\([^;{}]*\)\s*(?:const\s*)?\{')
            starts = list(re.finditer(signature, text, re.M))
            if len(starts) != 1:
                raise ValueError(f"Expected one body for {name} in {unit}")
            start = starts[0].start()
            body = text[start:text.index("\n}", start) + 2]
            if body.count("{") != body.count("}"):
                raise ValueError(f"Check block boundaries for {name}")
            yield body


def run(name, functions, declarations=""):
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        (tmp / "decisions.inc").write_text(declarations + "\n\n".join(source(functions)), encoding="utf-8")
        exe = tmp / ("fixture.exe" if os.name == "nt" else "fixture")
        subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-Wno-multichar",
                        "-I", str(tmp), "-I", str(ROOT / "include"), str(HERE / name), "-o", str(exe)],
                       check=True, cwd=tmp)
        subprocess.run([str(exe)], check=True, cwd=tmp)
