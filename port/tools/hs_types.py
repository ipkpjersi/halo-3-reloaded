"""Index script value types, source usage and ordered hs_cast dispatch paths."""

import argparse
from collections import Counter, defaultdict
import csv
import re
import sys
from xml.etree import ElementTree

import hs_crosswalk as refs
import hs_globals
import hs_index


ROOT = refs.ROOT
RUNTIME = "tu/blamlibxbox/hs_runtime.cpp"
TYPE_FIELDS = ("id", "type", "enum_line", "inspector", "results", "parameters",
               "globals", "backed_globals", "assembly_bytes")
CAST_FIELDS = ("actual_id", "actual", "desired_id", "desired", "route", "handler",
               "dispatch_line", "registration_line", "assembly_rule")
ENUM_FIELDS = ("id", "type", "ordinal", "identifier", "real_value", "source_line", "assembly_label")


def types(header):
    body = header.split("enum e_hs_type\n{", 1)[-1].partition("};")[0]
    values = {}
    names = []
    for line in body.strip().splitlines():
        m = re.fullmatch(r"(_hs_type_\w+|k_hs_type_count) = (\w+),?", line.strip())
        if not m or m[1] in values:
            raise ValueError(f"Unexpected HS type: {line}")
        key, value = m.groups()
        if value.isdecimal():
            values[key] = int(value)
            if key != "k_hs_type_count":
                if int(value) != len(names):
                    raise ValueError(f"Non-contiguous HS type {key}")
                names.append(key.removeprefix("_hs_type_"))
        elif value in values:
            values[key] = values[value]
        else:
            raise ValueError(f"Unresolved HS type {value}")
    if values.get("k_hs_type_count") != len(names):
        raise ValueError("HS type count mismatch")
    return names, values


def registrations(text, values):
    """Expand the scalar assignments and the four ranges in the initializer."""
    start = text.index('extern "C" void hs_initialize_type_conversion_table()\n{')
    end = text.index("\n}", start)
    lines = text[start:end].splitlines()
    if lines[2].strip() != "long type;":
        raise ValueError("Review conversion table initializer")
    result = {}
    pending = None
    for number, raw in enumerate(lines[3:], text.count("\n", 0, start) + 4):
        line = raw.strip()
        loop = re.fullmatch(r"for \(type = (\w+)( \+ 1)?; type (<=?) (\w+); type\+\+\)", line)
        if loop and pending is None:
            first = values[loop[1]] + bool(loop[2])
            stop = values[loop[4]] + (loop[3] == "<=")
            pending = range(first, stop)
            if not pending:
                raise ValueError(f"Empty conversion range at {number}")
            continue
        m = re.fullmatch(r"g_hs_typecasting_table\[(\w+)\]\[(\w+)\] = (\w+);", line)
        if not m or (m[2] == "type") != (pending is not None):
            raise ValueError(f"Unknown conversion assignment at {number}")
        desired = values[m[1]]
        for actual in pending or [values[m[2]]]:
            pair = actual, desired
            if pair in result or not (0 <= actual < values["k_hs_type_count"] and
                                      0 <= desired < values["k_hs_type_count"]):
                raise ValueError(f"Duplicate or out-of-range conversion at {number}")
            result[pair] = m[3], number
        pending = None
    if pending is not None:
        raise ValueError("Unfinished conversion range")
    return result


def dispatch(text, names, registered):
    # hs_cast uses numeric IDs. Guard those IDs and locate branches in order.
    # tests/hs_cast.py also checks this model against the extracted C++ body.
    if (names[3], names[19], names[65:72], names[72:79]) != (
            "passthrough", "ai", ["object", "unit", "vehicle", "weapon", "device",
                                  "scenery", "effect_scenery"], [n + "_name" for n in names[65:72]]):
        raise ValueError("Review hs_cast numeric ranges")
    cursor = text.index("long hs_cast(long thread,")
    end = text.index("\n}", cursor)
    lines = {}
    for key, fragment in (
        ("identity", "actual_type == desired_type || actual_type == 3"),
        ("name_target", "desired_type >= 72 && desired_type <= 78"),
        ("object", "desired_type >= 65 && desired_type <= 71"),
        ("resolve_name", "actual_type >= 72 && actual_type <= 78"),
        ("resolve_ai", "actual_type == 19"),
        ("object_fallback", "result = value;"),
        ("table", "g_hs_typecasting_table[desired_type][actual_type](value)"),
    ):
        cursor = text.index(fragment, cursor, end)
        lines[key] = text.count("\n", 0, cursor) + 1
    for a, actual in enumerate(names):
        for d, desired in enumerate(names):
            handler, reg_line = registered.get((a, d), ("", ""))
            if a == d or a == 3:
                route = "identity" if a == d else "passthrough"
            elif 72 <= d <= 78:
                route = "name_target"
            elif 65 <= d <= 71:
                if 72 <= a <= 78:
                    route, handler = "resolve_name", "hs_runtime_object_name_to_object"
                elif a == 19:
                    route, handler = "resolve_ai", "object_index_from_ai"
                else:
                    route = "object_fallback"
            else:
                route = "registered" if handler else "unregistered"
            if reg_line and route != "registered":
                raise ValueError(f"Shadowed registration {actual} to {desired}")
            branch = {"passthrough": "identity", "registered": "table",
                      "unregistered": "table"}.get(route, route)
            yield a, actual, d, desired, route, handler, lines[branch], reg_line


def reference(data, names):
    xml = ElementTree.fromstring(data)
    sizes = {}
    for node in xml.findall("./valueTypes/type"):
        i = int(node.attrib["opcode"], 16)
        if (i in sizes or not 0 <= i < len(names)
                or names[i] != refs.normalize(node.attrib["name"])):
            raise ValueError(f"Assembly type mismatch at {i}")
        sizes[i] = int(node.attrib["size"])
    if len(sizes) != len(names):
        raise ValueError("Incomplete Assembly type inventory")
    rules = defaultdict(list)
    for target in xml.findall("./typecasting/to"):
        desired = refs.normalize(target.attrib["name"])
        for source in target.findall("from"):
            actual = refs.normalize(source.text)
            if actual not in names or desired not in names:
                raise ValueError(f"Unknown Assembly rule {actual} to {desired}")
            rules[actual, desired].append("castOnly" if target.get("castOnly") == "true" else "listed")
    return sizes, {k: ",".join(v) for k, v in rules.items()}


def identifiers(source, names, data=None):
    """Follow hs_enum_table order, including the Xbox record counts and address annotations."""
    arrays = {}
    for m in re.finditer(r"static const char \*(\w+)\[(\d+)\] = \{ // (0x\w+), [^\n]+\n"
                         r"([^}]+)\};", source):
        labels = list(re.finditer(r'"([^"]+)"', m[4]))
        if len(labels) != int(m[2]) or m[1] in arrays:
            raise ValueError(f"Review identifier array {m[1]}")
        arrays[m[1]] = (m[3], [(label[1], source.count("\n", 0, m.start(4) + label.start()) + 1)
                               for label in labels])
    body = source.split("const hs_enum_definition hs_enum_table[] = {", 1)[1].partition("};")[0]
    xbox, _, pc = body.partition("#else")
    addresses = re.findall(r"\{ (\d+), \(const char \*\*\)(0x\w+) \}", xbox)
    records = re.findall(r"\{ (\d+), (\w+) \}", pc)
    first, last = names.index("game_difficulty"), names.index("character_physics")
    if len(addresses) != last - first + 1 or len(records) != len(addresses):
        raise ValueError("Review the HS enum table")
    xml = {} if data is None else {
        int(node.attrib["opcode"], 16): [e.text for e in node.findall("enum")]
        for node in ElementTree.fromstring(data).findall("./valueTypes/type")
    }
    for i, (count, symbol) in enumerate(records, first):
        address, labels = arrays[symbol]
        if addresses[i - first] != (count, address) or len(labels) != int(count):
            raise ValueError(f"Enum count or address mismatch for {symbol}")
        if data is not None and len(xml[i]) != len(labels):
            raise ValueError(f"Assembly enum length mismatch for {symbol}")
        for ordinal, (label, line) in enumerate(labels):
            yield (i, names[i], ordinal, label, ordinal + 1, line,
                   xml[i][ordinal] if data is not None else "")


def catalog(header, runtime, names, sizes):
    m = re.search(r"k_hs_inspect_functions\[(\d+)\] =\s*\{([^}]+)\};", runtime)
    if not m or int(m[1]) != len(names):
        raise ValueError("Inspect table size mismatch")
    inspectors = [s.strip() for s in m[2].strip().removesuffix(",").split(",")]
    if len(inspectors) != len(names):
        raise ValueError("Inspect table entry count mismatch")
    results, parameters, globals_, backed = Counter(), Counter(), Counter(), Counter()
    for row in hs_index.index(ROOT):
        results[row[4]] += 1
        if row[5]:
            parameters.update(row[5].split(","))
    for row in hs_globals.index(ROOT):
        globals_[row[2]] += 1
        backed[row[2]] += row[3] != "0"
    unexpected = (results.keys() | parameters.keys() | globals_.keys()) - set(names)
    if unexpected:
        raise ValueError(f"Unknown types: {unexpected}")
    for i, name in enumerate(names):
        line = header.count("\n", 0, header.index(f"_hs_type_{name} = ")) + 1
        yield (i, name, line, inspectors[i], results[name], parameters[name],
               globals_[name], backed[name], sizes.get(i, ""))


def load():
    header = (ROOT / "include/hs/hs_types.h").read_text(encoding="utf8")
    runtime = (ROOT / RUNTIME).read_text(encoding="utf8")
    names, values = types(header)
    if f"g_hs_typecasting_table[{len(names)}][{len(names)}]" not in runtime:
        raise ValueError("Conversion table dimensions changed")
    return header, runtime, names, registrations(runtime, values)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assembly", action="store_true", help="compare cached Xbox metadata")
    parser.add_argument("--fetch", action="store_true", help="fetch missing pinned Assembly metadata")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--types", action="store_true", help="print usage and inspection table")
    mode.add_argument("--enums", action="store_true", help="print enum labels by ordinal")
    mode.add_argument("--tsv", action="store_true", help="print every pair")
    parser.add_argument("--from", dest="actual", help="actual type name or decimal ID")
    parser.add_argument("--to", dest="desired", help="desired type name or decimal ID")
    args = parser.parse_args()
    if (args.types or args.enums) and (args.actual or args.desired):
        parser.error("Use --from and --to for conversion pairs only")
    try:
        header, runtime, names, registered = load()
        data, sizes, rules = None, {}, {}
        if args.assembly or args.fetch:
            data = refs.reference(refs.ASSEMBLY, args.fetch)
            sizes, rules = reference(data, names)
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        if args.enums:
            source = (ROOT / "tu/blamlibxbox/hs.cpp").read_text(encoding="utf8")
            writer.writerow(ENUM_FIELDS)
            writer.writerows(identifiers(source, names, data))
            return
        if args.types:
            writer.writerow(TYPE_FIELDS)
            writer.writerows(catalog(header, runtime, names, sizes))
            return
        keys = []
        for key in (args.actual, args.desired):
            if key is not None:
                key = names[int(key)] if key.isdecimal() and int(key) < len(names) else refs.normalize(key)
                if key not in names:
                    parser.error(f"Unknown type {key}")
            keys.append(key)
        output = args.tsv or any(keys)
        if output:
            writer.writerow(CAST_FIELDS)
        counts = Counter()
        for row in dispatch(runtime, names, registered):
            if (keys[0] and keys[0] != row[1]) or (keys[1] and keys[1] != row[3]):
                continue
            counts[row[4]] += 1
            if output:
                writer.writerow((*row, rules.get((row[1], row[3]), "")))
        if not output:
            print(f"{len(names)} types, {sum(counts.values())} ordered pairs")
            print(dict(counts))
            if sizes:
                print(f"{len(sizes)} matching Assembly types, {len(rules)} explicit pairs")
    except (OSError, ValueError, KeyError, ElementTree.ParseError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
