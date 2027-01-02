"""Exercise the Android shader converter with built-ins and optional --xenos-modules directories."""
import argparse
import ctypes
from pathlib import Path
import re
import struct
import subprocess
import tempfile

D3D = Path(__file__).resolve().parents[3] / "sdk" / "d3d"
WRAPPER = """
#include "vulkan_spirv_11.h"
extern "C" size_t convert(const uint32_t *in, size_t size, uint32_t *out) {
    size_t bytes = 0;
    return vulkan_spirv_11(in, size, out, &bytes) ? bytes : 0;
}
"""


def words(*values):
    return struct.pack("<%dI" % len(values), *values)


def builtins():
    for header in sorted(D3D.glob("*_spirv.h")):
        for name, body in re.findall(r"uint32_t\s+(\w+_spirv)\[\]\s*=\s*\{(.*?)\};", header.read_text(), re.S):
            yield name, words(*(int(n, 16) for n in re.findall("0x[0-9a-fA-F]+", body)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", nargs="*", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        lib = Path(temp) / "convert.so"
        subprocess.run(["c++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        "-I", str(D3D), "-x", "c++", "-", "-o", str(lib)], input=WRAPPER.encode(), check=True)
        convert = ctypes.CDLL(str(lib)).convert
        convert.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
        convert.restype = ctypes.c_size_t
        header = words(0x07230203, 0x10500, 0, 3, 0)
        for invalid in [b"", header[:-1], header + words(0), header + words(0x4000f),
                        header + words(0x4003b, 1, 3, 1), header + words(0x10000 | 5380),
                        header + words(0x4000f, 4, 1, 0xffffffff), header + words(0x5000f, 4, 1, 0, 4)]:
            if convert(invalid, len(invalid), ctypes.create_string_buffer(len(invalid))):
                raise ValueError("Accepted a malformed shader")

        def validate(modules, label):
            count = 0
            for name, data in modules:
                out = ctypes.create_string_buffer(len(data))
                size = convert(data, len(data), out)
                if not 20 <= size <= len(data) or out[4:8] != words(0x10300):
                    raise ValueError("Cannot convert " + name)
                result = subprocess.run(["spirv-val", "--target-env", "vulkan1.1", "-"], input=out[:size])
                if result.returncode:
                    raise ValueError("Invalid Vulkan 1.1 module " + name)
                count += 1
            if not count:
                raise ValueError("No modules in " + label)
            print("Validated %d Vulkan 1.1 modules from %s" % (count, label), flush=True)

        validate(builtins(), "built-in shaders")
        for path in args.modules:
            validate(((f.name, f.read_bytes()) for f in sorted(path.glob("*.spv"))), path.name)


if __name__ == "__main__":
    main()
