"""Check the Python dispatch map against the extracted C++ code on a little-endian host."""

import sys
from pathlib import Path

from source_fixture import run

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import hs_types as hs  # noqa: E402


def check():
    _, runtime, names, registered = hs.load()
    handlers = sorted({handler for handler, _ in registered.values()})
    functions = {
        "ailibxbox/ai_script.cpp": ("object_index_from_ai", "object_list_from_ai_reference"),
        "blamlibxbox/hs_runtime.cpp": (
            "hs_runtime_long_to_boolean", "hs_runtime_object_name_to_object",
            "hs_runtime_object_index_from_name",
            *(name for name in handlers if name.startswith("hs_")),
            "hs_initialize_type_conversion_table", "hs_cast",
        ),
    }
    routes = [""] * len(names)
    for a, _, d, _, route, *_ in hs.dispatch(runtime, names, registered):
        routes[a] += {"resolve_name": "N", "resolve_ai": "A", "registered": "T",
                      "unregistered": "T"}.get(route, "P")
    declarations = 'static const char *routes[] = {\n'
    declarations += "".join(f'    "{row}",\n' for row in routes)
    declarations += "};\n"
    for handler in handlers:
        declarations += f"long {handler}(long);\n"
    declarations += "static void populate_expected() {\n"
    for (a, d), (handler, _) in registered.items():
        declarations += f"    expected[{d}][{a}] = {handler};\n"
    declarations += "}\n"
    run("hs_cast.cpp", functions, declarations)


if __name__ == "__main__":
    check()
