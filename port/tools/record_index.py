"""Review legacy header RVAs separately from named TU2 annotations."""

import argparse
from collections import Counter, defaultdict
import csv
import re
import subprocess
import sys

import source_index as src


ROOT = src.ROOT
DISC_REV = "75ea12c838c7876401ef5eadd13b89ce72f3ed49"
MAP = ROOT / "docs/engine/record-map.tsv"
FIELDS = ("disc_rva", "tu2_rva", "path", "body", "method")
SPECIAL = {
    "tu/blamlibxbox/breakable_surface_crack.cpp": "placeholder",
    "tu/interfacelibxbox/start_menu_headquarters.cpp": "placeholder",
    "tu/blamlibxbox/hs_function_definitions.cpp": "pc",
    "tu/networkinglibxbox/online_session_search_xenon.cpp": "pc",
    "tu/networkinglibxbox/simulation_campaign_state.cpp": "pc",
    "tu/networkinglibxbox/simulation_netstats.cpp": "pc",
}


def headers(paths):
    records = {}
    for path in paths:
        source = (ROOT / path).read_text(encoding="utf-8")
        if path in SPECIAL:
            empty = not re.sub("//[^\n]*", "", source).strip()
            if empty != (SPECIAL[path] == "placeholder"):
                raise ValueError(f"Review changed unit {path}")
            continue
        match = re.fullmatch(r"// .*: from the records ((?:0x[0-9a-f]+ ?)+)", source.splitlines()[0])
        if not match:
            raise ValueError(f"Review unclassified unit {path}")
        for rva in match[1].split():
            if rva in records:
                raise ValueError(f"Repeated header address {rva}")
            records[rva] = path
    return records


def history(wanted):
    # Read only the historical symbol table, streaming it directly from Git.
    target = DISC_REV + ":" + src.TABLES["functions"]
    found = {}
    with subprocess.Popen(["git", "show", target], cwd=ROOT, stdout=subprocess.PIPE,
                          text=True, encoding="utf8") as process:
        for row in csv.DictReader(process.stdout, delimiter="\t", quoting=csv.QUOTE_NONE):
            if row["rva"] in wanted:
                if row["rva"] in found:
                    raise ValueError(f"Ambiguous disc record {row['rva']}")
                found[row["rva"]] = row
    if process.returncode or found.keys() != wanted.keys():
        raise ValueError(f"Need the complete disc metadata at {DISC_REV}")
    return found


def key(row):
    return row["lib"], row["obj"], row["name"], row["dev_va"]


def resolve(records, historical=False):
    old = history(records) if historical else {}
    if historical:
        wanted = {key(row) for row in old.values()}
    else:
        with MAP.open(encoding="utf8") as stream:
            saved = list(csv.DictReader(stream, delimiter="\t"))
        lookup = {r["disc_rva"]: r for r in saved}
        if len(lookup) != len(saved) or lookup.keys() != records.keys():
            raise ValueError("Review changed header inventory")
        wanted = {r["tu2_rva"] for r in saved}
    current = defaultdict(list)
    with (ROOT / src.TABLES["functions"]).open(encoding="utf8") as stream:
        for row in csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE):
            index = key(row) if historical else row["rva"]
            if index in wanted:
                current[index].append(row)
    seen = set()
    for disc, path in sorted(records.items(), key=lambda pair: (pair[1], pair[0])):
        index = key(old[disc]) if historical else lookup[disc]["tu2_rva"]
        if len(current[index]) != 1:
            raise ValueError(f"Expected a unique TU2 match for {disc}")
        row = current[index][0]
        owner = src.owner_path({"library": row["lib"], "object": row["obj"]})
        if path.casefold() != owner or row["rva"] in seen:
            raise ValueError(f"Conflicting TU2 record {row['rva']} in {path}")
        seen.add(row["rva"])
        name = src.source_name(row["name"])
        text = (ROOT / path).read_text(encoding="utf8")
        hits = list(src.matching_bodies(text, {name}))
        if name == "map_variant_value_pair_get_value_index":
            # Same printed name, distinct MSVC parameter types in the mangled key.
            param = {"YAJJJ@Z": "long", "YAJJM@Z": "float"}[row["name"].split("@@")[1]]
            hits = [(n, line) for n, line in hits if f", {param} search_value)" in text.splitlines()[line-1]]
        if len(hits) != 1:
            raise ValueError(f"Review source body for {name} in {path}")
        result = dict(zip(FIELDS, (disc, row["rva"], path, name, row["method"])))
        if not historical and result != lookup[disc]:
            raise ValueError(f"Saved metadata differs for {disc}")
        yield dict(result, line=hits[0][1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--history", action="store_true", help="recheck the complete historical join")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--find", help="disc or TU2 RVA, file or function substring")
    mode.add_argument("--tsv", action="store_true")
    args = parser.parse_args()
    paths = set(src.units(ROOT)) - {a.path for a in src.annotations() if a.status == "named"}
    if not SPECIAL.keys() <= paths:
        parser.error("Review changed special units")
    records = headers(paths)
    rows = list(resolve(records))
    if args.history and rows != list(resolve(records, True)):
        parser.error("Historical join differs from the saved mapping")
    if args.find is not None or args.tsv:
        writer = csv.DictWriter(sys.stdout, fieldnames=(*FIELDS, "line"), delimiter="\t", lineterminator="\n")
        writer.writeheader()
        for row in rows:
            if args.find is None or any(args.find.lower() in row[k].lower() for k in FIELDS[:-1]):
                writer.writerow(row)
    else:
        print(f"{len(paths)} files without named tags, {len(set(records.values()))} with header records")
        print(f"{len(rows)} source bodies checked, metadata methods", dict(Counter(r["method"] for r in rows)))
        print("Other files", dict(Counter(SPECIAL.values())))


if __name__ == "__main__":
    main()
