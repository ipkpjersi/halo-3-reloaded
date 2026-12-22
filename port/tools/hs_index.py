"""Index the mission script dispatch table from a source checkout. No game data needed."""

import argparse
from collections import Counter
import csv
from pathlib import Path
import re
import sys


# Limit definition searches to the translation units that supply evaluators.
# A new handler outside this set must be reviewed before it is indexed.
SOURCES = (
    "blamlibxbox/hs_function.cpp", "blamlibxbox/hs_runtime.cpp",
    "blamlibxbox/campaign_metagame.cpp", "blamlibxbox/game_sound.cpp",
    "ailibxbox/ai_script.cpp", "interfacelibxbox/first_person_weapons.cpp",
    "objectslibxbox/unit_scripting.cpp",
)
DEFINITION = re.compile(
    r"static const s_hs_function_definition_storage<(\d+)> (k_hs_fn_\w+) = "
    r"\{ _hs_type_(\w+), (\w+), (\w+), .*?, (\d+), \{ ([\w, ]+) \} \};"
)
BODY = re.compile(r'^(?:extern "C" )?void (\w+)\([^;{}]*\)\s*\{', re.M)
FIELDS = ("slot", "evaluator", "source", "relay", "result", "parameters", "flags", "definition_line")


def array(text, name):
    marker = name + "[] = {"
    if text.count(marker) != 1:
        raise ValueError(f"Expected one initializer for {name}")
    contents, end, _ = text.split(marker, 1)[1].partition("};")
    if not end:
        raise ValueError(f"Unterminated {name}")
    return re.sub(r"//[^\n]*", "", contents).strip()


def parse_tables(text):
    definitions = {}
    for number, line in enumerate(text.splitlines(), 1):
        if not line.lstrip().startswith("static const s_hs_function_definition_storage"):
            continue
        match = DEFINITION.fullmatch(line.strip())
        if not match:
            raise ValueError(f"Unknown HS definition at line {number}")
        capacity, key, result, flags, handler, count, raw = match.groups()
        params = [] if raw == "0" else raw.split(", ")
        if (key in definitions or len(params) != int(count) or int(capacity) < len(params)
                or any(not p.startswith("_hs_type_") for p in params)):
            raise ValueError(f"Duplicate or malformed definition {key}")
        definitions[key] = handler, result, ",".join(p[9:] for p in params), flags, number

    # The array order, not the definition order or the suffix of a key, is the opcode.
    table = array(text, "hs_function_table")
    entries = []
    for item in table.removesuffix(",").split(","):
        match = re.fullmatch(r"\(const hs_function_definition \*\)&(k_hs_fn_\w+)", item.strip())
        if not match or match[1] not in definitions:
            raise ValueError(f"Unknown HS slot {len(entries)}: {item.strip()}")
        entries.append(match[1])
    if set(entries) != definitions.keys():
        raise ValueError("Unreferenced HS definitions")

    # relay_flags() compares evaluator pointers, so aliases share a policy.
    relay = {}
    policies = array(text, "k_campaign_relay_functions")
    if not policies.endswith("{ 0, 0 }"):
        raise ValueError("Missing relay sentinel")
    handlers = {value[0] for value in definitions.values()}
    for line in policies.splitlines()[:-1]:
        if not line.strip():
            continue
        match = re.fullmatch(r"\{ (\w+), _campaign_relay_(\w+) \},", line.strip())
        if not match or match[1] not in handlers or match[1] in relay:
            raise ValueError(f"Unknown or duplicate relay entry: {line.strip()}")
        relay[match[1]] = match[2]
    return [definitions[key] for key in entries], relay


def index(root):
    source = root / "tu/blamlibxbox/hs_function_definitions.cpp"
    entries, relay = parse_tables(source.read_text(encoding="utf-8"))
    handlers = {entry[0] for entry in entries} - {"0"}
    locations = {}
    for path in SOURCES:
        text = (root / "tu" / path).read_text(encoding="utf-8")
        line, offset = 1, 0
        for match in BODY.finditer(text):
            name = match[1]
            if name not in handlers:
                continue
            if name in locations:
                raise ValueError(f"Ambiguous evaluator body: {name}")
            line += text.count("\n", offset, match.start())
            offset = match.start()
            locations[name] = f"tu/{path}:{line}"
    missing = handlers - locations.keys()
    if missing:
        raise ValueError(f"Unlocated evaluators: {sorted(missing)}")
    for slot, (handler, result, params, flags, line) in enumerate(entries):
        yield (slot, handler, locations.get(handler, ""), relay.get(handler, "unlisted"),
               result, params, flags, line)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--tsv", action="store_true", help="print all rows")
    output.add_argument("--find", help="exact decimal slot or evaluator name substring")
    args = parser.parse_args()
    rows = list(index(args.root))
    if args.tsv or args.find is not None:
        if args.find is not None:
            if args.find.isdecimal():
                rows = [r for r in rows if r[0] == int(args.find)]
            else:
                rows = [r for r in rows if args.find.lower() in r[1].lower()]
            if not rows:
                parser.error("No matching HS slots")
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(FIELDS)
        writer.writerows(rows)
    else:
        counts = Counter(r[1] for r in rows)
        print(f"{len(rows)} slots, {len(counts.keys() - {'0'})} distinct named evaluators")
        print(f"Null: {counts['0']}, main_noop_evaluate: {counts['main_noop_evaluate']}, "
              f"hs_print_evaluate: {counts['hs_print_evaluate']}")
        print("Relay by slot:", dict(sorted(Counter(r[3] for r in rows).items())))


if __name__ == "__main__":
    main()
