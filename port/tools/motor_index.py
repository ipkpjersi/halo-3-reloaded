"""Index the PC program, task and action tables used by the motor system."""

import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]


def enum_names(header, enum):
    block = re.search(r"enum " + enum + r"\s*\{([^}]+)\}", header)[1]
    names = {}
    number = 0
    for field in re.sub(r"//[^\n]*", "", block).split(","):
        if not field.strip():
            continue
        name, _, value = field.strip().partition("=")
        if value:
            number = int(value)
        name = name.strip()
        if number in names or not re.fullmatch(r"\w+", name):
            raise ValueError(f"Ambiguous {enum} value: {field}")
        names[number] = name
        number += 1
    return names


def initializer(text, name):
    matches = re.findall(r"\b" + name + r"\s*\[[^\]]*\]\s*=\s*\{([^{}]+)\}", text)
    if len(matches) != 1:
        raise ValueError(f"Expected one {name} array")
    items = matches[0].strip().removesuffix(",").split(",")
    return [item.strip().removeprefix("&") for item in items]


def definitions(text, kind, fields):
    rows = {}
    for match in re.finditer(r"^(?:static )?" + kind + r" (\w+) = \{([^{}]+)\};", text, re.M):
        # Two programs cast functions to this signature, which contains an internal comma.
        raw = match[2].replace("reinterpret_cast<void (*)(long, real_matrix4x3 *)>", "")
        parts = [part.strip() for part in raw.split(",")]
        if len(parts) != fields or match[1] in rows:
            raise ValueError(f"Unexpected {kind}: {match[1]}")
        rows[match[1]] = [text.count("\n", 0, match.start()) + 1, *parts]
    return rows


def tables(root):
    source = (root / "tu/objectslibxbox/motor_programs.cpp").read_text(encoding="utf-8")
    # The alternate branch has raw address tables. Never mix those with PC entries.
    prefix, branch = source.split("#if !defined(_XBOX) || defined(__clang__)", 1)
    text = "\n" * prefix.count("\n") + branch.split("#else", 1)[0]
    enums = (root / "include/units/motor_enums.h").read_text(encoding="utf-8")
    programs = enum_names(enums, "e_motor_program")
    tasks = enum_names(enums, "e_motor_task")
    actions = enum_names(enums, "e_action")
    pdata = definitions(text, "c_motor_program_definition", 18)
    tdata = definitions(text, "s_motor_task_definition", 7)
    common = (root / "tu/objectslibxbox/motor_tasks_common.cpp").read_text(encoding="utf-8")
    tdata["g_ping_task"] = definitions(common, "s_motor_task_definition", 7)["g_ping_task"]
    task_ids = {name: number for number, name in tasks.items()}
    adata = definitions(text, "s_action_definition", 5)
    pkeys = initializer(text, "g_program_definition")
    akeys = initializer(text, "g_action_definitions")
    if len(pkeys) != len(programs) - 1 or set(pkeys) != pdata.keys():
        raise ValueError("Program table and definitions disagree")
    if actions[len(akeys)] != "k_action_count" or set(akeys) - {"0"} != adata.keys():
        raise ValueError("Action table and definitions disagree")

    prows, trows, arows = [], [], []
    for i, key in enumerate(pkeys):
        line, *callbacks, group, count = pdata[key]
        prows.append([i, programs[i], line, *callbacks, int(count)])
        members = initializer(text, group) if group != "0" else []
        if len(members) != int(count):
            raise ValueError(f"Task count mismatch for {key}")
        seen = set()
        for order, member in enumerate(members):
            line, task, label, *callbacks = tdata[member]
            value = task_ids[task] if task in task_ids else int(task.removeprefix("(e_motor_task)"))
            path = "motor_tasks_common.cpp" if member == "g_ping_task" else "motor_programs.cpp"
            # find_task_definition returns the first matching entry in this program.
            trows.append([i, programs[i], order, value, tasks.get(value, ""), label.strip('"'),
                          value not in seen, f"{path}:{line}", *callbacks])
            seen.add(value)
    for i, key in enumerate(akeys):
        arows.append([i, actions[i], key, *(adata[key] if key != "0" else ["", *["0"] * 5])])
    return {
        "programs": (("slot name line activate deactivate dispose submit update move handle_deleted_object "
                      "in_airborne_state relaxation_state fix_transform_to_physics fix_transform_from_physics "
                      "preprocess_node_orientations preprocess_root_node_matrix reset_program state_change "
                      "render_debug task_count").split(), prows),
        "tasks": (("program name order task enum label first_match source submit can_interrupt animation_event "
                   "interrupted finished").split(), trows),
        "actions": ("action name definition line submit update animation_event finished interrupted".split(), arows),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", nargs="?", choices=("programs", "tasks", "actions"))
    args = parser.parse_args()
    data = tables(ROOT)
    if args.table:
        columns, rows = data[args.table]
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(columns)
        writer.writerows(rows)
        return
    for name, (_, rows) in data.items():
        print(f"{name}: {len(rows)}")
    by_task = Counter(row[3] for row in data["tasks"][1])
    print("Distinct task IDs:", len(by_task))
    print("IDs absent from e_motor_task:", sorted({r[3] for r in data["tasks"][1] if not r[4]}))
    print("Later matches in the same program:", sum(not r[6] for r in data["tasks"][1]))
    print("Empty action slots:", [r[0] for r in data["actions"][1] if r[2] == "0"])


if __name__ == "__main__":
    main()
