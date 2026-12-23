"""Inspect game lifecycle registrations and check source links in the engine map."""

import argparse
from collections import defaultdict
import csv
from pathlib import Path
import re
import subprocess
import sys

import unit_evidence

ROOT = Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs/engine"


def systems(root):
    header = (root / "include/game/game_system_types.h").read_text(encoding="utf-8")
    layout = header.split("struct s_game_system\n{", 1)[1].split("};", 1)[0]
    fields = re.findall(r"void \(\*(\w+)\)", layout)
    if len(fields) != 12 or len(set(fields)) != len(fields):
        raise ValueError("Review s_game_system callback layout")
    source = (root / "tu/blamlibxbox/game.cpp").read_text(encoding="utf-8")
    table, end, _ = source.split("const s_game_system g_game_systems[92] =", 1)[1].partition("};")
    if not end or not table.strip().startswith("{"):
        raise ValueError("Missing game system initializer")
    rows = []
    remaining = table.strip()[1:].strip()
    while remaining:
        match = re.match(r"\{([\w:,\s]+)\}\s*(?:,|$)", remaining)
        if not match:
            raise ValueError(f"Unexpected initializer in system {len(rows)}")
        remaining = remaining[match.end():].lstrip()
        values = [v.strip() for v in match[1].split(",")]
        if len(values) > len(fields) or not all(re.fullmatch(r"[\w:]+", v) for v in values):
            raise ValueError(f"Unexpected callback in system {len(rows)}")
        rows.append(values + ["NULL"] * (len(fields) - len(values)))
    if len(rows) != 92:
        raise ValueError(f"Expected 92 systems, got {len(rows)}")
    return fields, rows


def references():
    # Check only source files linked by the notes. The label must occur at the target.
    links = defaultdict(list)
    for page in sorted(DOCS.glob("*.md")):
        for label, path, number in re.findall(
                r"\[([^\]]+)\]\(\.\./\.\./((?:tu|include|port)/[^)#]+)#L(\d+)\)",
                page.read_text(encoding="utf-8")):
            links[path].append((int(number), label.strip("`"), page.name))
    if not links:
        raise ValueError("No engine map source links found")
    errors = []
    for path, targets in links.items():
        lines = (ROOT / path).read_text(encoding="utf-8").splitlines()
        for number, symbol, page in targets:
            if not 1 <= number <= len(lines) or symbol not in lines[number - 1]:
                errors.append(f"{page}: {symbol} moved from {path}:{number}")
    if errors:
        raise ValueError("\n".join(errors))
    return links


def reviews(paths):
    """Only explicit scope ratings count. A reference alone carries no rating."""
    result = {}
    levels = {"Unknown", "Identified", "Understood", "Verified", "Retail verified"}
    for page in sorted(DOCS.glob("*-reviews.md")):
        heading = ""
        for number, line in enumerate(page.read_text(encoding="utf-8").splitlines(), 1):
            if line.startswith("### "):
                heading = line[4:]
            if not line.startswith("**") or " · " not in line:
                continue
            m = re.fullmatch(r"\*\*([A-Za-z ]+)\*\* · \[[^\]]+\]\(\.\./\.\./(tu/[^#]+)#L\d+\)", line)
            if not m or not heading or m[1] not in levels or m[2] not in paths or m[2] in result:
                raise ValueError(f"Invalid or duplicate review in {page.name}:{number}")
            result[m[2]] = m[1], heading, f"docs/engine/{page.name}:{number}"
            heading = ""
    # A checked source example establishes a purpose. A more detailed review
    # of a different function in the same unit retains its own scope and rating.
    for path, row in unit_evidence.scopes(paths).items():
        result.setdefault(path, ("Identified", row["scope"], row["review"]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    output = parser.add_mutually_exclusive_group()
    output.add_argument("--systems", action="store_true", help="print the lifecycle table as TSV")
    output.add_argument("--units", action="store_true", help="print all tracked TU C++ files and map references")
    output.add_argument("--reviews", action="store_true", help="print scoped evidence ratings for all TU files")
    args = parser.parse_args()
    fields, rows = systems(ROOT)
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    if args.systems:
        writer.writerow(["system"] + fields)
        for i, row in enumerate(rows):
            writer.writerow([i] + row)
        return
    links = references()
    paths = subprocess.check_output(["git", "ls-files", "--", "tu/*.cpp"], cwd=ROOT, text=True).splitlines()
    ratings = reviews(set(paths))
    if args.reviews:
        writer.writerow(["path", "rating", "scope", "review", "source_links"])
        for path in paths:
            writer.writerow([path, *ratings.get(path, ("Unassessed", "", "")), len(links.get(path, []))])
        return
    if args.units:
        writer.writerow(["path", "map_references", "pages"])
        for path in paths:
            refs = links.get(path, [])
            writer.writerow([path, len(refs), ",".join(sorted({ref[2] for ref in refs}))])
        return
    print(f"{sum(map(len, links.values()))} checked source links. "
          f"{len(set(paths).intersection(links))} of {len(paths)} tracked TU C++ files referenced.")
    print(f"{len(ratings)} files with scoped reviews. {len(paths) - len(ratings)} without ratings.")
    for level in ("Unknown", "Identified", "Understood", "Verified", "Retail verified"):
        print(f"{level}: {sum(item[0] == level for item in ratings.values())}")
    print(f"{len(rows)} systems. Callback counts include explicit empty procedures.")
    for field, values in zip(fields, zip(*rows)):
        print(f"{field}: {len(values) - values.count('NULL')} present, "
              f"{values.count('game_system_empty_proc')} empty procedures")


if __name__ == "__main__":
    main()
