"""Join source HS slots to Assembly opcodes, then check C20 by name and type."""

import argparse
from collections import Counter, defaultdict
import csv
from hashlib import sha256
from pathlib import Path
import re
import sys
from urllib.request import urlopen
from xml.etree import ElementTree

import hs_index


ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / "build-pc/engine-map"
ASSEMBLY = (
    "assembly-h3.xml",
    "https://raw.githubusercontent.com/XboxChaos/Assembly/"
    "456801a893aff4a3108ce5cb43f2526cd347c597/src/Blamite/Formats/Halo3/H3_Scripting.xml",
    "26d770549acea30760a1a6018d64c5eda7736198418d219805e6190d145646d2",
)
C20 = (
    "c20-fns.yml",
    "https://raw.githubusercontent.com/Sigmmma/c20/"
    "35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/functions.yml",
    "2df4a970ace8f600706f9611d0335d1145cb0ee05c5e6cb6aa14e0f22fea685d",
)
KINDS = {"0": "no_evaluator", "hs_print_evaluate": "shared_print",
         "main_noop_evaluate": "shared_noop"}
FIELDS = ("slot", "opcode", "script_name", "handler_kind", *hs_index.FIELDS[1:],
          "c20_status", "c20_lines")


def reference(spec, fetch):
    filename, url, digest = spec
    path = CACHE / filename
    missing = not path.exists()
    if missing and not fetch:
        raise ValueError(f"Missing {path}. Run with --fetch to cache pinned references.")
    with (urlopen(url, timeout=20) if missing else path.open("rb")) as stream:
        data = stream.read(1024 * 1024)
    if sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected reference content for {filename}")
    if missing:
        CACHE.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as stream:
            stream.write(data)
    return data


def normalize(label):
    label = label.lower().replace(" ", "_")
    return {"short": "short_integer", "long": "long_integer"}.get(label, label)


def opcodes(data):
    table = {}
    for fn in ElementTree.fromstring(data).iter("function"):
        slot = int(fn.attrib["opcode"], 16)
        args = fn.findall("arg")
        if slot in table or len(args) != int(fn.get("argc", "0")):
            raise ValueError(f"Duplicate opcode or malformed argument count at slot {slot}")
        table[slot] = fn
    return table


def typed_entries(data):
    # Only parse the fenced HSC prototypes of this pinned YAML layout. Slugs
    # can differ from the expression name, especially for symbolic operators.
    lines = data.decode("utf-8").splitlines()
    starts = [i for i, line in enumerate(lines) if line.startswith("  - slug: ")]
    if not starts:
        raise ValueError("Missing C20 function list")
    for start, end in zip(starts, starts[1:] + [len(lines)]):
        block = "\n".join(lines[start:end])
        _, opening, rest = block.partition("```hsc")
        raw, closing, _ = rest.partition("```")
        code = " ".join(raw.split())
        if not opening or not closing or not code.startswith("(") or not code.endswith(")"):
            raise ValueError(f"Malformed C20 entry at line {start + 1}")
        if not re.match(r"^\(<[a-zA-Z]", code):
            continue  # Untyped examples include the less-than operators.
        header = re.fullmatch(r"\(<([^>]+)>\s+([^\s()]+)(.*?)\)", code)
        if not header:
            raise ValueError(f"Malformed C20 prototype at line {start + 1}")
        result, name, tail = header.groups()
        params = None  # Special forms may accept optional or nested expressions.
        if re.fullmatch(r"(?: <[^>]+>)*", tail):
            params = ",".join(map(normalize, re.findall(r"<([^>]+)>", tail)))
        yield start + 1, name, normalize(result), params


def compare(source, table, entries):
    by_name = defaultdict(list)
    for entry in entries:
        by_name[entry[1]].append(entry)
    used = set()
    rows = []
    for row in source:
        slot, evaluator, _, _, result, params, flags, _ = row
        fn = table.get(slot)
        if fn is None:
            raise ValueError(f"Missing Assembly opcode at slot {slot}")
        name = fn.attrib["name"]
        kind = KINDS.get(evaluator, "evaluator")
        xml_params = ",".join(normalize(p.attrib["type"]) for p in fn.findall("arg"))
        expected = (normalize(fn.attrib["returnType"]), xml_params,
                    int(fn.get("flags", "0")) << 8, fn.get("null") == "true")
        actual = (result, params, int(flags, 0), kind in ("shared_noop", "shared_print"))
        if expected != actual:
            raise ValueError(f"Slot {slot} ({name}): Assembly {expected} vs source {actual}")

        special = "group" in fn.attrib
        candidates = by_name[name]
        matches = [line for line, _, ret, args in candidates
                   if result == ret and (special or params == args)]
        used.update(matches)
        if not candidates:
            status = "absent"
        elif not matches:
            status = "conflict"
        elif special:
            status = "special"
        else:
            status = "exact" if len(matches) == 1 else "duplicate"
        lines = matches or [entry[0] for entry in candidates]
        rows.append((slot, f"0x{slot:03X}", name, kind, *row[1:], status,
                     ",".join(map(str, lines))))
    return rows, [entry for entry in entries if entry[0] not in used]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true", help="download missing pinned inputs")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--tsv", action="store_true", help="emit every source slot")
    mode.add_argument("--find", help="decimal or hex slot, name or evaluator substring")
    mode.add_argument("--exceptions", action="store_true", help="duplicates, conflicts and gaps")
    mode.add_argument("--unmatched", action="store_true", help="unused typed C20 entries")
    args = parser.parse_args()
    try:
        table = opcodes(reference(ASSEMBLY, args.fetch))
        entries = list(typed_entries(reference(C20, args.fetch)))
        rows, unused = compare(hs_index.index(ROOT), table, entries)
    except (OSError, ValueError, ElementTree.ParseError) as error:
        parser.error(str(error))

    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    if args.unmatched:
        writer.writerow(("c20_line", "name", "result", "parameters"))
        for line, name, result, params in unused:
            writer.writerow((line, name, result, params if params is not None else "expression"))
    elif args.tsv or args.exceptions or args.find is not None:
        if args.exceptions:
            rows = [r for r in rows if r[-2] not in ("exact", "special")]
        if args.find is not None:
            key = args.find.lower()
            if re.fullmatch(r"0x[0-9a-f]+|[0-9]+", key):
                slot = int(key, 16 if key.startswith("0x") else 10)
                rows = [r for r in rows if r[0] == slot]
            else:
                rows = [r for r in rows if key in r[2].lower() or key in r[4].lower()]
        writer.writerow(FIELDS)
        writer.writerows(rows)
    else:
        print(f"{len(rows)} source signatures verified, {len(table) - len(rows)} extra Assembly opcodes")
        print("Handlers:", dict(Counter(r[3] for r in rows)))
        print("C20:", dict(Counter(r[-2] for r in rows)))
        print(f"{len(unused)} of {len(entries)} typed C20 entries unused")


if __name__ == "__main__":
    main()
