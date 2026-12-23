"""Check the actor-specific index against C++ list construction and exercise child selection."""

from pathlib import Path
import re
import sys

from source_fixture import ROOT, run

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from behavior_index import ARRAY, tables  # noqa: E402


def declarations():
    slots, children = tables()
    folder = ROOT / "tu/ailibxbox"
    # Keep the C++ initializers, including custom operations and arguments, intact.
    for file in sorted(folder.glob("*.cpp")):
        text = file.read_text(encoding="utf-8")
        for match in ARRAY.finditer(text):
            if match[1] != "behavior_info":
                yield match[0]
    text = (folder / "behavior.cpp").read_text(encoding="utf-8")
    yield re.search(r"custom_child_list \*global_custom_behavior_list\[\d+\] = \{[^;]+;", text)[0]
    # Only groups are consulted during initialization. No need for the other callbacks.
    for s in slots:
        if "children" in s:
            yield f"Mutex_group {s['name']} = {{{{1}}, {s['count']}, {s['children']}}};"
    yield "behavior_info global_behavior_info[197] = {"
    for s in slots:
        yield "{&" + s["name"] + "}," if "children" in s else "{nullptr},"
    yield "};"
    # Check the boundaries of every actor/group list, including empty ones.
    expected = {}
    for entry in children:
        expected.setdefault((entry["actor_type"], entry["parent"]), []).append(entry["child"])
    yield "static const short expected[] = {"
    for actor in range(25):
        for slot in slots:
            if "children" in slot:
                ids = expected.get((actor, slot["slot"]), [])
                yield ", ".join(map(str, [len(ids)] + ids)) + ","
    yield "};"


if __name__ == "__main__":
    run("behavior_decisions.cpp", {
        "ailibxbox/behavior.cpp": (
            "construct_child_list_internal", "behaviors_initialize",
            "test_child_entry", "behavior_decide_internal",
        ),
    }, "\n".join(declarations()) + "\n")
