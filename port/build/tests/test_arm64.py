"""CPU-only checks for the ARM64 compiler and Android game ABI."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

BUILD = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(BUILD))
import arm64_fp
from macos import ir2macho

CLANG = os.environ.get('HALO3_ANDROID_GAME_CLANG', 'clang')


def transform(text):
    return '\n'.join(new for i, old in enumerate(text.splitlines()) for new in arm64_fp.rewrite(old, i))


class Arm64FloatingPoint(unittest.TestCase):
    def test_windows_conversions(self):
        # Fold small constant cases in LLVM. This checks the emitted instructions
        # including the poison-masking selects, without executing a game binary.
        cases = [
            ('signed_nan', 'fptosi', 'double 0x7FF8000000000000', 'i32', '-2147483648'),
            ('signed_overflow', 'fptosi', 'float 0x41E0000000000000', 'i32', '-2147483648'),
            ('infinity', 'fptosi', 'double 0x7FF0000000000000', 'i64', '-9223372036854775808'),
            ('negative', 'fptosi', 'float -2.750000e+00', 'i16', '-2'),
            ('unsigned_scalar', 'fptoui', 'double 0x41F0000000000000', 'i32', '0'),
            ('high_bit', 'fptoui', 'double 0x43E0000000000000', 'i64', '-9223372036854775808'),
            ('packed_u32', 'fptoui', '<2 x double> <double 0x41E0000000200000, double 0x41F0000000000000>',
             '<2 x i32>', '<i32 2147483649, i32 2147483648>'),
            ('packed_i16', 'fptosi', '<4 x float> <float -4.0e+04, float 4.0e+04, float 1.5, float -1.5>',
             '<4 x i16>', '<i16 -32768, i16 32767, i16 1, i16 -1>'),
            ('pair_i16', 'fptosi', '<2 x float> <float 4.0e+04, float -4.0e+04>',
             '<2 x i16>', '<i16 -25536, i16 25536>'),
            ('packed_i8', 'fptosi', '<2 x float> <float -1.3e+02, float 6.5537e+04>',
             '<2 x i8>', '<i8 -128, i8 1>'),
            ('packed_u8', 'fptoui', '<4 x float> <float -1.0, float 3.0e+02, float 6.5536e+04, float 0x4160000000000000>',
             '<4 x i8>', '<i8 0, i8 255, i8 255, i8 0>'),
        ]
        functions = []
        for name, op, value, ty, expected in cases:
            result = '  ret i1 %same'
            if ty.startswith('<'):
                lanes = int(ty[1])
                result = (f'  %bits = bitcast <{lanes} x i1> %same to i{lanes}\n'
                          f'  %all = icmp eq i{lanes} %bits, -1\n  ret i1 %all')
            functions.append(f'define i1 @{name}() {{\n  %r = {op} {value} to {ty}\n'
                             f'  %same = icmp eq {ty} %r, {expected}\n{result}\n}}\n')
        ir = transform(''.join(functions))
        folded = subprocess.check_output([CLANG, '-x', 'ir', '-O1', '-S', '-emit-llvm', '-Wno-override-module',
                                          '-', '-o', '-'], input=ir, text=True)
        for name, *_ in cases:
            with self.subTest(name=name):
                self.assertRegex(folded, rf'@{name}\(\)[^}}]*ret i1 true')

    def test_contraction_and_metadata(self):
        raw = ('  %v = tail call fast float @llvm.fmuladd.f32(float %x, float %y, float %z), !dbg !7\n'
               '  %w = fmul contract float %x, %y\n'
               '  %r = fptosi float %w to i32, !dbg !8')
        converted = transform(raw)
        self.assertIn('fmul float %x, %y, !dbg !7', converted)
        self.assertIn('fadd float %port.fmul.0, %z, !dbg !7', converted)
        self.assertNotIn('contract', converted)
        self.assertRegex(converted, r'%r = select .*, !dbg !8$')
        self.assertEqual(ir2macho.convert('target triple = "arm64-pc-windows-msvc"\n' + raw),
                         transform('\n' + raw).lstrip('\n'))
        self.assertEqual(ir2macho.convert('target triple = "x86_64-pc-windows-msvc-elf"\n' + raw), raw)
        with self.assertRaises(ValueError):
            arm64_fp.rewrite('  %r = fptosi half %v to i32', 0)

    def test_android_object(self):
        with tempfile.TemporaryDirectory(prefix='arm64 test ') as directory:
            folder = Path(directory)
            src = folder / 'sample.cpp'
            obj = src.with_suffix('.o')
            dep = src.with_suffix('.d')
            src.write_text("""extern "C" __declspec(thread) int level;
extern "C" int slot;
extern "C" int read_slot(float x) { return (int)x + slot + level; }
extern "C" float multiply(float x, float y, float z) {
#pragma clang fp contract(fast)
    return x * y + z;
}
""", encoding='utf-8')
            subprocess.run([
                sys.executable, '-I', '-B', str(BUILD / 'android/game_compiler.py'), CLANG, 'ndk-driver',
                '--target=aarch64-linux-android28', '--target=aarch64-pc-windows-msvc-elf',
                '-fms-compatibility-version=14', '-femulated-tls', '-ffixed-x18', '-ffp-contract=off',
                '-Xclang', '-mrelocation-model', '-Xclang', 'pic', '-Xclang', '-pic-level', '-Xclang', '2',
                '-fno-vectorize', '-fno-slp-vectorize', '-O2', '-MD', '-MT', 'sample.o', '-MF', str(dep),
                '-o', str(obj), '-c', str(src),
            ], check=True)
            self.assertIn('sample.o:', dep.read_text())
            self.assertIn('sample.cpp', dep.read_text())
            dump = subprocess.check_output(['llvm-objdump', '-dr', str(obj)], text=True)
            self.assertIn('elf64-littleaarch64', dump)
            self.assertIn('__emutls_get_address', dump)
            self.assertRegex(dump, r'R_AARCH64_ADR_GOT_PAGE\s+slot')
            self.assertNotRegex(dump, r'\b(?:fmadd|fmla|[wx]18)\b')
            for opcode in ('fcvtzs', 'fcmp', 'fmul', 'fadd'):
                self.assertRegex(dump, rf'\b{opcode}\b')


class AndroidAddresses(unittest.TestCase):
    def test_wheel_contact(self):
        # The two temporary scales in static_closest_point must stay independent.
        # A wheel of radius 1/4 penetrating by 1/32 touches a plane at zero.
        ir = subprocess.check_output([
            CLANG, '--target=aarch64-pc-windows-msvc-elf', '-std=c++17', '-O3',
            '-nostdinc', '-Iinclude', '-Iport/sdk/include', '-Iport/sdk/xdk-compat/include/xbox',
            '-Iport/sdk/xbox-api/include', '-DHALO3_64BIT=1', '-fno-exceptions', '-fno-rtti',
            '-Wno-microsoft-enum-forward-reference', '-S', '-emit-llvm', '-x', 'c++', '-', '-o', '-',
        ], cwd=BUILD.parents[1], text=True, input="""
#include "phys/phys_math_value_types.h"
extern "C" int check_contact() {
    phys_vec4 normal, point, ground;
    normal.set(0, 0, 1, 0);
    point.set(0, 0, 0.21875f, 0);
    point.add_scaled4(-0.25f, normal);
    ground.set_add_mul4(point, normal, 0.03125f);
    return ground(2) != 0.0f;
}
""")
        self.assertRegex(ir, r'@check_contact\(\)[^}]*ret i32 0')

    def test_game_fields(self):
        # Under the same LLP64 model as the game, Clang can evaluate the
        # round trips through the real texture, tag and Bink headers.
        repo = BUILD.parents[1]
        ir = subprocess.check_output([
            CLANG, '--target=aarch64-pc-windows-msvc-elf', '-std=c++17', '-O2',
            '-nostdinc', '-Iinclude', '-Iport/sdk/include', '-Iport/sdk/xbox-api/include',
            '-DPORT_ANDROID=1', '-DHALO3_64BIT=1', '-fno-exceptions', '-fno-rtti',
            '-Wno-microsoft-enum-forward-reference', '-S', '-emit-llvm',
            str(BUILD / 'tests/android_addresses.cpp'), '-o', '-',
        ], cwd=repo, text=True)
        self.assertRegex(ir, r'@check_addresses\(\)[^}]*ret i32 0')
        self.assertNotIn('llvm.trap', ir)


if __name__ == '__main__':
    unittest.main()
