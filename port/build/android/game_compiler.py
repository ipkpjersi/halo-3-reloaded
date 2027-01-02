#!/usr/bin/env python3
"""CMake compiler launcher for the ARM64 Microsoft-ABI game and SDK objects."""

import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import arm64_fp


def compile_unit(compiler, args):
    # Ninja keeps -o and -c outside the response file. Preserve all includes,
    # per-unit language switches, and dependency options for the front end.
    output_index = args.index('-o') + 1
    output = Path(args[output_index])
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        raw = Path(temp) / 'game.ll'
        fixed = Path(temp) / 'fixed.ll'
        args[output_index] = str(raw)
        args[args.index('-c')] = '-S'
        subprocess.run([compiler, *args, '-emit-llvm'], check=True)

        triple = None
        with raw.open(encoding='utf-8', errors='surrogateescape') as src, \
                fixed.open('w', encoding='utf-8', errors='surrogateescape') as dst:
            for index, line in enumerate(src):
                if line.startswith('target triple'):
                    triple = line.split('"')[1]
                for replacement in arm64_fp.rewrite(line.rstrip('\n'), index):
                    dst.write(replacement + '\n')

        if not triple or not re.fullmatch(r'aarch64-pc-windows-msvc[0-9.]*-elf', triple):
            raise ValueError(f'Expected ARM64 MS-ABI ELF from Clang, got {triple!r}')

        # Preserve the MS ABI and ELF COMDATs. Run optimised machine code generation
        # without a second IR optimisation pass undoing the Windows conversion rules.
        subprocess.run([
            compiler, '--target=' + triple, '-Werror=override-module', '-x', 'ir', '-c', str(fixed),
            '-O2', '-Xclang', '-disable-llvm-passes', '-ffp-contract=off',
            '-ffixed-x18', '-femulated-tls',
            '-Xclang', '-mrelocation-model', '-Xclang', 'pic', '-Xclang', '-pic-level', '-Xclang', '2',
            '-o', str(output),
        ], check=True)


if __name__ == '__main__':
    # CMake appends the NDK driver after our selected Clang.
    try:
        compile_unit(sys.argv[1], sys.argv[3:])
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
