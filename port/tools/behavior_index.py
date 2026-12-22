"""Index PC AI behavior constructors and ordered child lists by actor type."""

import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]
CONSTRUCTOR = re.compile(
    r"^(Behavior_impulse|Primitive_behavior|Joint_primitive_behavior|Mutex_group|Joint_mutex_group)"
    r"\s+(\w+)\s*=\s*\1\(([^;]*)\);", re.M)
ARRAY = re.compile(
    r"^(?:static )?(child_entry|custom_child_entry|custom_child_list|behavior_info)"
    r"\s+(\w+)\[(\d*)\]\s*=\s*\{\n([^;]+?)^\};", re.M)
CHILD = re.compile(
    r"\{\s*(-?\d+),\s*(\w+),\s*(true|false),\s*(\d+),\s*(-?\d+),\s*([\d.]+f)"
    r"(?:,\s*(true|false),\s*\{([^{}]*)\})?\s*\}")
SLOT_FIELDS = ("slot name state_size inhibit_flags flag table_line kind source conditions desire next "
               "activate deactivate layer impulse decide perform control count children joint_type").split()
CHILD_FIELDS = ("actor_type custom_list parent parent_name ordinal child child_name setup interruptible "
                "test_type test_index seconds has_arguments arguments origin source").split()


def read_arrays(folder):
    definitions, arrays = {}, {}
    for file in sorted(folder.glob("*.cpp")):
        text = file.read_text(encoding="utf-8")
        for m in CONSTRUCTOR.finditer(text):
            args = [v.strip() for v in m[3].split(",")]
            if m[2] in definitions or not all(re.fullmatch(r"[-\w.]+", v) for v in args):
                raise ValueError(f"Unexpected constructor for {m[2]}")
            line = text.count("\n", 0, m.start()) + 1
            definitions[m[2]] = m[1], f"{file.name}:{line}", args
        for m in ARRAY.finditer(text):
            line = text.count("\n", 0, m.start(4)) + 1
            items = []
            for i, raw in enumerate(m[4].splitlines(), line):
                row = raw.partition("//")[0].strip().removesuffix(",")
                if row:
                    items.append((row, f"{file.name}:{i}"))
            if m[2] in arrays or (m[3] and int(m[3]) != len(items)):
                raise ValueError(f"Duplicate or incomplete array {m[2]}")
            arrays[m[2]] = items
    return definitions, arrays


def registry(definitions, rows):
    slots = []
    for slot, (row, location) in enumerate(rows):
        m = re.fullmatch(r"\{\s*(0|&\w+),\s*(-?\d+),\s*(\w+),\s*(true|false)\s*\}", row)
        if not m:
            raise ValueError(f"Unknown behavior row at {location}")
        name = m[1].removeprefix("&")
        item = dict(slot=slot, name=name, state_size=m[2], inhibit_flags=m[3], flag=m[4],
                    table_line=location, kind="empty")
        if name != "0":
            kind, source, args = definitions[name]
            if int(args[0]) != slot:
                raise ValueError(f"{name} has constructor ID {args[0]} at slot {slot}")
            item.update(kind=kind, source=source, conditions=args[1])
            if kind == "Behavior_impulse":
                item["impulse"] = args[2]
            else:
                item.update(zip(("desire", "next", "activate", "deactivate", "layer"), args[2:7]))
                if kind.endswith("group"):
                    item.update(decide=args[7], count=int(args[8]), children=args[9])
                else:
                    item.update(perform=args[7], control=args[8])
                if kind.startswith("Joint_"):
                    item["joint_type"] = args[10 if kind.endswith("group") else 9]
        slots.append(item)
    return slots


def child(raw, location, origin):
    m = CHILD.fullmatch(raw.replace("static_cast<unsigned short>(NONE)", "-1").replace("NONE", "-1"))
    if not m:
        raise ValueError(f"Unknown child entry at {location}")
    return dict(child=int(m[1]), setup=m[2], interruptible=m[3], test_type=m[4], test_index=m[5],
                seconds=m[6], has_arguments=m[7] or "false", arguments=(m[8] or "").strip(),
                origin=origin, source=location)


def overrides(arrays, name):
    if name == "0":
        return {}
    result = {}
    *entries, last = arrays[name]
    if not re.fullmatch(r"\{\s*NONE,\s*0,\s*0\s*\}", last[0]):
        raise ValueError(f"Missing custom list terminator for {name}")
    for row, location in entries:
        spec = re.fullmatch(r"\{\s*(\d+),\s*(\w+),\s*(\d+)\s*\}", row)
        if not spec or len(arrays[spec[2]]) != int(spec[3]) or int(spec[1]) in result:
            raise ValueError(f"Check custom child list at {location}")
        changes = []
        for entry, source in arrays[spec[2]]:
            m = re.fullmatch(r"\{\s*([0234]),\s*(NONE|\d+),\s*(\{.*\})\s*\}", entry)
            if not m:
                raise ValueError(f"Unexpected child override at {source}")
            changes.append((int(m[1]), -1 if m[2] == "NONE" else int(m[2]), child(m[3], source, spec[2])))
        result[int(spec[1])] = changes
    return result


def merge(defaults, changes):
    """Mirror construct_child_list_internal. Only a copied default updates last."""
    remaining = iter(changes)
    pending = next(remaining, None)
    pos, last = 0, -1
    while pending or pos < len(defaults):
        if pending:
            op, target, entry = pending
            if op == 2 and pos == len(defaults):
                raise ValueError(f"Missing replacement target {target} at {entry['source']}")
            if (op == 0 or (op == 2 and defaults[pos]["child"] == target)
                    or (op == 3 and last == target) or (op == 4 and pos == len(defaults))):
                if op == 2:
                    pos += 1
                yield entry
                pending = next(remaining, None)
                continue
        if pos == len(defaults):
            raise ValueError(f"Unconsumed override at {pending[2]['source']}")
        last = defaults[pos]["child"]
        yield defaults[pos]
        pos += 1


def tables(root=ROOT):
    folder = root / "tu/ailibxbox"
    definitions, arrays = read_arrays(folder)
    slots = registry(definitions, arrays["global_behavior_info"])
    text = (folder / "behavior.cpp").read_text(encoding="utf-8")
    table = re.findall(r"global_custom_behavior_list\[(\d+)\]\s*=\s*\{([^{}]+)\};", text)
    if len(table) != 1:
        raise ValueError("Expected one PC actor override table")
    lists = [s.strip() for s in table[0][1].strip().removesuffix(",").split(",")]
    if len(lists) != int(table[0][0]):
        raise ValueError("Actor type count changed")
    defaults = {}
    for slot in slots:
        if "children" in slot:
            key = slot["children"]
            rows = arrays[key] if key != "0" else []
            if len(rows) != slot["count"]:
                raise ValueError(f"Child count mismatch for {slot['name']}")
            defaults[slot["slot"]] = [child(r, loc, key) for r, loc in rows]
    children = []
    for actor_type, name in enumerate(lists):
        custom = overrides(arrays, name)
        if custom.keys() - defaults.keys():
            raise ValueError(f"Overrides outside groups in {name}")
        for parent, entries in defaults.items():
            for ordinal, entry in enumerate(merge(entries, custom.get(parent, []))):
                index = entry["child"]
                if ordinal >= 100 or len(children) >= 5120:
                    raise ValueError("Check behavior child storage limits")
                if index != -1 and (not 0 <= index < len(slots) or slots[index]["kind"] == "empty"):
                    raise ValueError(f"Invalid child {index} at {entry['source']}")
                children.append(dict(actor_type=actor_type, custom_list=name, parent=parent,
                                     parent_name=slots[parent]["name"], ordinal=ordinal,
                                     child_name="NONE" if index == -1 else slots[index]["name"], **entry))
    return slots, children


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", nargs="?", choices=("slots", "children"))
    parser.add_argument("--actor", type=int, help="restrict children to one actor type")
    parser.add_argument("--parent", type=int, help="restrict children to one group ID")
    args = parser.parse_args()
    slots, children = tables()
    if args.actor is not None or args.parent is not None:
        if args.table != "children":
            parser.error("filters require the children table")
        children = [row for row in children if (args.actor is None or args.actor == row["actor_type"])
                    and (args.parent is None or args.parent == row["parent"])]
    if args.table:
        fields, rows = (SLOT_FIELDS, slots) if args.table == "slots" else (CHILD_FIELDS, children)
        writer = csv.DictWriter(sys.stdout, fields, delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    else:
        print(f"{len(slots)} registry slots, {len(children)} ordered entries across "
              f"{len(set(c['actor_type'] for c in children))} actor types.")
        for kind, count in sorted(Counter(s["kind"] for s in slots).items()):
            print(kind, count)


if __name__ == "__main__":
    main()
