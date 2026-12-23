"""Map both HS external global arrays to PC storage and campaign relay policy."""

import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path
import re
import sys
from xml.etree import ElementTree

import hs_crosswalk as refs


ROOT = Path(__file__).resolve().parents[2]
C20_GLOBALS = (
    "c20-globals.yml",
    "https://raw.githubusercontent.com/Sigmmma/c20/"
    "35395a006ebfa9f04dc99bc1fd6090225679d18c/src/data/hsc/h3/globals.yml",
    "d06e5d86aebd3785159867e3ee8a17fb398ad15f8735915d546e11a539020838",
)
SPECIAL = "(hs_global_external *)&g_ai_debug_throttled_global"
FIELDS = ("slot", "encoded", "type", "storage", "definition", "aliases", "relay_filter")
NAMES = ("assembly_name", "assembly_null", "c20_status", "c20_candidate", "c20_line")


def pointer_tables(text):
    """Decode the actual Xbox and PC pointer order independently."""
    tables = text.split("hs_global_external *hs_external_globals[] = {")[1:]
    if len(tables) != 2:
        raise ValueError("Expected Xbox and PC global tables")
    decoded = []
    for branch, table in enumerate(tables):
        body, end, _ = table.partition("};")
        if not end:
            raise ValueError("Unterminated external global table")
        items = re.sub(r"//[^\n]*", "", body).strip().removesuffix(",").split(",")
        order = []
        for raw in items:
            item = raw.strip()
            if item == SPECIAL:
                order.append(None)
            elif branch == 0 and (m := re.fullmatch(
                    r"&retail_73ff10\[\((0x\w+) - 0x73ff10\) / 8\]", item)):
                index, remainder = divmod(int(m[1], 16) - 0x73ff10, 8)
                if remainder:
                    raise ValueError(f"Misaligned Xbox record {item}")
                order.append(index)
            elif branch == 1 and (m := re.fullmatch(r"&s_hs_global_external_records\[(\d+)\]", item)):
                order.append(int(m[1]))
            else:
                raise ValueError(f"Unrecognised pointer in slot {len(order)}: {item}")
        decoded.append(order)
    if decoded[0] != decoded[1]:
        raise ValueError("Xbox and PC global pointer orders differ")
    return decoded[1]


def records(text):
    start = re.search(r"static hs_global_external s_hs_global_external_records\[(\d+)\] = \{\n", text)
    if not start:
        raise ValueError("Missing PC records")
    body, end, _ = text[start.end():].partition("};")
    result = []
    for line, raw in enumerate(body.splitlines(), text.count("\n", 0, start.end()) + 1):
        m = re.fullmatch(r"    \{ _hs_type_(\w+), (0|&[\w:.\[\]]+) \},", raw)
        if not m:
            raise ValueError(f"Unknown global record at hs.cpp:{line}")
        result.append((m[1], m[2], f"tu/blamlibxbox/hs.cpp:{line}"))
    if not end or len(result) != int(start[1]):
        raise ValueError("PC record count mismatch")
    order = pointer_tables(text)
    if order.count(None) != 1 or sorted(i for i in order if i is not None) != list(range(len(result))):
        raise ValueError("Missing, duplicated or out-of-range global record")
    return [result[i] if i is not None else None for i in order]


def special_record(root):
    header = (root / "include/ai/ai_debug_throttled_global.h").read_text(encoding="utf8")
    path = "tu/ailibxbox/ai.cpp"
    source = (root / path).read_text(encoding="utf8")
    m = re.search(r"^s_ai_debug_throttled_global g_ai_debug_throttled_global\{ "
                  r"(&tls_actor_globals\(\)->throttled) \};$", source, re.M)
    if not m or "hs_global_external{ _hs_type_boolean, throttled }" not in header:
        raise ValueError("Review the separate AI global and constructor")
    line = source.count("\n", 0, m.start()) + 1
    return "boolean", m[1], f"{path}:{line}"


def relay_policy(text):
    # Require the full predicate so that a new exclusion cannot silently pass.
    m = re.search(r"bool hs_global_is_relayed\(short global_index\)\s*\{([^{}]+)\}", text)
    body = " ".join(m[1].split()) if m else ""
    match = re.fullmatch(
        r"if \(!\(global_index & 0x8000\) \|\| \(global_index & 0x7fff\) >= (\d+)\) return false; "
        r"const hs_global_external \*definition = hs_external_globals\[global_index & 0x7fff\]; "
        r"const short type = \(short\)definition->type; return definition->value && "
        r"\((type == _hs_type_\w+(?: \|\| type == _hs_type_\w+)*)\);", body)
    if not match:
        raise ValueError("Review the campaign global relay filter")
    return int(match[1]), set(re.findall(r"_hs_type_(\w+)", match[2]))


def index(root):
    runtime = (root / "tu/blamlibxbox/hs_runtime.cpp").read_text(encoding="utf8")
    limit, types = relay_policy(runtime)
    slots = records((root / "tu/blamlibxbox/hs.cpp").read_text(encoding="utf8"))
    ai_slot = slots.index(None)
    slots[ai_slot] = special_record(root)
    aliases = defaultdict(list)
    for slot, (_, pointer, _) in enumerate(slots):
        if pointer != "0":
            aliases[pointer].append(slot)
    rows = []
    for slot, (kind, pointer, location) in enumerate(slots):
        shared = ",".join(str(i) for i in aliases[pointer] if i != slot)
        if slot >= limit:
            policy = "past_limit"
        elif pointer == "0":
            policy = "no_storage"
        elif kind not in types:
            policy = "excluded_type"
        elif slot == ai_slot:
            # A static initializer takes a member address through a TLS pointer.
            # The source alone cannot verify the captured address at runtime.
            policy = "check_tls"
        else:
            policy = "eligible"
        rows.append((slot, f"0x{slot | 0x8000:04X}", kind, pointer, location, shared, policy))
    return rows


def prototypes(data):
    text = data.decode("utf8")
    starts = [m.start() for m in re.finditer("^  - slug: ", text, re.M)]
    result = {}
    line, previous = 1, 0
    for start, end in zip(starts, starts[1:] + [len(text)]):
        line += text.count("\n", previous, start)
        previous = start
        code = text[start:end].partition("```hsc")[2].partition("```")[0].strip()
        m = re.fullmatch(r"\((\w+) \[(\w+)\]\)", code)
        if not m or m[1] in result:
            raise ValueError(f"Unexpected C20 global at line {line}")
        result[m[1]] = (refs.normalize(m[2]), line)
    if not result:
        raise ValueError("No C20 globals")
    return result


def compare(rows, assembly, c20):
    table = {}
    for node in ElementTree.fromstring(assembly).iter("global"):
        i = int(node.attrib["opcode"], 16)
        if i in table:
            raise ValueError(f"Duplicate global opcode {i}")
        table[i] = node.attrib
    if set(table) != set(range(len(rows))):
        raise ValueError("Assembly global coverage differs")
    names = list(c20)
    positions = {name: i for i, name in enumerate(names)}
    anchors, labels = [], []
    for i, row in enumerate(rows):
        name = table[i]["name"]
        if row[0] != i or refs.normalize(table[i]["type"]) != row[2]:
            raise ValueError(f"Assembly type/order mismatch at slot {i}")
        status, line = ("assembly_only" if name else "unknown"), ""
        if name in c20:
            if c20[name][0] != row[2]:
                raise ValueError(f"C20 type mismatch for {name}")
            anchors.append((i, positions[name]))
            status, line = "named", c20[name][1]
        labels.append((name, table[i].get("null", "false"), status, "", line))

    # Only suggest a spelling inside two named anchors with identical intervening
    # type sequences. Never assign one to live storage or replace an explicit name.
    for (left, a), (right, b) in zip(anchors, anchors[1:]):
        if b <= a:
            raise ValueError("C20 anchors change order")
        gap = names[a + 1:b]
        if [c20[n][0] for n in gap] != [row[2] for row in rows[left + 1:right]]:
            continue
        for i, name in enumerate(gap, left + 1):
            if not labels[i][0] and rows[i][3] == "0":
                labels[i] = ("", labels[i][1], "positional", name, c20[name][1])
    return [row + label for row, label in zip(rows, labels)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true", help="download missing pinned references")
    parser.add_argument("--names", action="store_true", help="use cached Assembly and C20 references")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--tsv", action="store_true")
    mode.add_argument("--find", help="slot, encoded index, storage or name substring")
    mode.add_argument("--aliases", action="store_true", help="only shared storage")
    args = parser.parse_args()
    fields = FIELDS
    try:
        rows = index(ROOT)
        if args.names or args.fetch:
            rows = compare(rows, refs.reference(refs.ASSEMBLY, args.fetch),
                           prototypes(refs.reference(C20_GLOBALS, args.fetch)))
            fields += NAMES
    except (OSError, ValueError, ElementTree.ParseError) as exc:
        parser.error(str(exc))
    if args.find is not None or args.tsv or args.aliases:
        if args.find is not None:
            key = args.find.lower()
            if re.fullmatch(r"0x[0-9a-f]+|[0-9]+", key):
                value = int(key, 16 if key.startswith("0x") else 10)
                rows = [r for r in rows if value in (r[0], int(r[1], 16))]
            else:
                rows = [r for r in rows if key in r[3].lower() or
                        (len(r) > len(FIELDS) and (key in r[7].lower() or key in r[10].lower()))]
        elif args.aliases:
            rows = [r for r in rows if r[5]]
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(rows)
    else:
        storage = Counter(r[3] for r in rows if r[3] != "0")
        print(f"{len(rows)} slots, {sum(storage.values())} address initializers, {len(storage)} storage expressions")
        print(f"{sum(n > 1 for n in storage.values())} shared by {sum(bool(r[5]) for r in rows)} slots")
        print("Relay filter:", dict(Counter(r[6] for r in rows)))
        if fields != FIELDS:
            print("Name evidence:", dict(Counter(r[9] for r in rows)))


if __name__ == "__main__":
    main()
