"""Builds the launcher's updater as a small command line program for the Windows tests."""
import os
from pathlib import Path
import shutil
import subprocess

PACKAGING = Path(__file__).resolve().parents[1]
PLACEHOLDER = PACKAGING / "update-windows.ps1"  # shipped as bin/update.ps1, for older updaters
LIBS = ["-lgdi32", "-lshell32", "-lcomdlg32", "-lole32", "-ladvapi32", "-lwinhttp", "-lbcrypt"]
CAN_BUILD = os.name == "nt" and shutil.which("gcc") and shutil.which("windres")


def build(folder):
    folder = Path(folder)
    shutil.copyfile(PLACEHOLDER, folder / "embedded.ps1")
    (folder / "updater.rc").write_text('102 RCDATA "embedded.ps1"\n')
    subprocess.run(["windres", "updater.rc", "updater.o"], cwd=folder, check=True)
    program = folder / "updater.exe"
    subprocess.run(["gcc", "-std=gnu11", "-Wall", "-Wextra", "-DHALO3_RELEASE_BUILD",
                    str(PACKAGING / "tests/launcher_update_driver.c"), "updater.o", "-o", str(program)] + LIBS,
                   cwd=folder, check=True)
    return program
