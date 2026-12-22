"""Cross-reference TU address annotations with the checkout's retail metadata."""

import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path
import re
import subprocess
import sys
from typing import NamedTuple


ROOT = Path(__file__).resolve().parents[2]
IMAGE_BASE = 0x82000000  # port/tools/datagen/datagen.cpp
TABLES = {
    "functions": "metadata/judge-inputs/retail-names.tsv",
    "data": "metadata/matching/data-owners.tsv",
    "libraries": "metadata/matching/library-functions.tsv",
}
TAG = re.compile(rb"^[ \t]*//[ \t]+@(address|tu0-address)\b([^\r\n]*)", re.M)
COLUMNS = ("kind rva metadata_line library object symbol alternate method state "
           "library_states owner_annotations other_annotations notes").split()


class Annotation(NamedTuple):
    path: str
    line: int
    tag: str
    value: str
    symbol: str
    status: str

    def label(self):
        return f"{self.path}:{self.line}"


def rva(value):
    address = int(value, 16)
    return address - IMAGE_BASE if address >= IMAGE_BASE else address


def units(root):
    return subprocess.check_output(["git", "ls-files", "--", "tu/*.cpp"], cwd=root, text=True).splitlines()


def annotations(root=ROOT):
    for path in units(root):
        raw = (root / path).read_bytes()
        start, line = 0, 1
        for m in TAG.finditer(raw):
            line += raw.count(b"\n", start, m.start())
            start = m.start()
            tag = m[1].decode()
            parts = m[2].decode("utf-8", errors="replace").split()
            value, symbol = (parts + ["", ""])[:2]
            if tag == "tu0-address":
                status = "old-build"
            elif not re.fullmatch("0x[0-9a-fA-F]+", value):
                status = "malformed"
            elif not symbol:
                status = "unnamed"
            elif not m[0].lstrip().startswith(b"// @address 0x"):
                status = "spacing"
            else:
                status = "named"
            yield Annotation(path, line, tag, value, symbol, status)


def metadata(root, kind):
    with (root / TABLES[kind]).open(encoding="utf-8", newline="") as f:
        reader = csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE, restkey="extra")
        for line, row in enumerate(reader, 2):
            if None in row.values():
                raise ValueError(f"Short row in {kind} at line {line}")
            if kind == "functions":
                lib, obj = row["lib"], row["obj"]
                symbol, alternate, method = row["name"], row["demangled"], row["method"]
                notes = row["aliases"]
            elif kind == "data":
                lib, _, obj = row["owner"].partition(":")
                symbol, alternate, method = row["symbol"], "", ""
                notes = " ".join([f"offset={row['offset']}", *row.get("extra", [])])
            else:
                lib, _, obj = row["obj"].partition("/")
                symbol, alternate, method = "", "", row["state"]
                notes = ""
            address = rva(row["retail_va"] if kind == "data" else row["rva"])
            yield dict(kind=kind, rva=hex(address), metadata_line=line, library=lib, object=obj,
                       symbol=symbol, alternate=alternate, method=method, notes=notes)


def owner_path(row):
    # Compare the recorded library/object spelling. This does not infer a link owner.
    lib = row["library"].partition(" ")[0]
    obj = row["object"]
    if not lib or not obj.lower().endswith(".obj"):
        return ""
    return f"tu/{lib}/{obj[:-4]}.cpp".casefold()


def classify(row, candidates):
    owner = owner_path(row)
    same, other = [], []
    for a in candidates:
        (same if a.path.casefold() == owner else other).append(a)
    aliases = set(row["notes"].split()) if row["kind"] == "functions" else set()
    for label, group in (("owner", same), ("other", other)):
        symbols = {a.symbol for a in group if a.status == "named"}
        if row["symbol"] in symbols:
            state = label + "+symbol"
            break
        if symbols & aliases:
            state = label + "+alias"
            break
        if symbols:
            state = label
            break
    else:
        state = "unnamed" if candidates else "no-tag"
    return dict(row, state=state, owner_annotations=" ".join(a.label() for a in same),
                other_annotations=" ".join(a.label() for a in other))


def index(tags):
    by_address = defaultdict(list)
    for a in tags:
        if a.status in ("named", "unnamed"):
            by_address[rva(a.value)].append(a)
    return by_address


def rows(root, by_address, kinds):
    states = defaultdict(set)
    for lib in metadata(root, "libraries"):
        states[lib["rva"]].add(lib["method"])
    for kind in kinds:
        for row in metadata(root, kind):
            row["library_states"] = " ".join(sorted(states.get(row["rva"], ())))
            yield classify(row, by_address.get(int(row["rva"], 16), ()))


def source_name(symbol):
    """Recognize simple scopes and key restricted allocators by their final callback."""
    if re.fullmatch(r"[a-zA-Z_]\w*", symbol):
        return symbol
    alloc = re.match(r"\?(allocate|deallocate|reserve_memory)@\?\$t_restricted_allocation_manager@", symbol)
    if alloc:
        callbacks = re.findall(r"\$1\?(\w+)@@", symbol)
        if callbacks:
            return f"t_restricted_allocation_manager<{callbacks[-1]}>::{alloc[1]}"
    m = re.match(r"\?([a-zA-Z_]\w*(?:@[a-zA-Z_]\w*)*)@@", symbol)
    if m:
        return "::".join(reversed(m[1].split("@")))
    return ""


COMMENTS = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:[^"\\\n]|\\.)*"', re.S)
SIGNATURE = re.compile(r"(?<![\w.>:])((?:[a-zA-Z_]\w*::)*[a-zA-Z_]\w*)\s*\(")
BODY = re.compile(r"\((?:[^(){};]|\([^(){};]*\))*\)\s*(?:(?:const|noexcept|override|final|throw\(\))\s*)*(?:#endif\s+)?\{")
ALLOCATOR = re.compile(
    r"\bt_restricted_allocation_manager\s*<[^;{}]*?,\s*&?(\w+)\s*>\s*::\s*(allocate|deallocate|reserve_memory)\s*\(")


def matching_bodies(text, names):
    # This is a shortlist for inspection. No macro expansion, type or overload resolution.
    text = COMMENTS.sub(lambda m: " " + "\n" * m[0].count("\n"), text)
    start, line = 0, 1
    for m in SIGNATURE.finditer(text):
        if m[1] in names and BODY.match(text, m.end() - 1):
            line += text.count("\n", start, m.start())
            start = m.start()
            yield m[1], line
    for m in ALLOCATOR.finditer(text):
        name = f"t_restricted_allocation_manager<{m[1]}>::{m[2]}"
        if name in names and BODY.match(text, m.end() - 1):
            yield name, text.count("\n", 0, m.start(2)) + 1


def candidates(root, output):
    # Group by spelling so all unresolved rows can be checked in one serial source scan.
    pending = [r for r in output if r["state"] == "no-tag" and not r["library_states"]]
    names = {source_name(r["symbol"]) for r in pending} - {""}
    found = defaultdict(list)
    for path in units(root):
        text = (root / path).read_text(encoding="utf-8", errors="replace")
        for name, line in matching_bodies(text, names):
            found[name].append((path, line))
    for row in pending:
        name = source_name(row["symbol"])
        hits = found.get(name, [])
        where = " ".join(f"{p}:{line}" for p, line in hits)
        if not name:
            result = "unsupported"
        elif not hits:
            result = "none"
        elif len(hits) > 1:
            result = "multiple"
        else:
            result = "owner" if hits[0][0].casefold() == owner_path(row) else "other"
        yield dict(row, source_name=name, candidate=result, locations=where)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("table", nargs="?", choices=(*TABLES, "annotations", "candidates", "all"))
    parser.add_argument("--havok", action="store_true", help="restrict owners to hk* libraries")
    key = parser.add_mutually_exclusive_group()
    key.add_argument("--find", help="case-insensitive substring in the output fields")
    key.add_argument("--address", type=rva, help="hexadecimal RVA or retail image VA")
    args = parser.parse_args()
    tags = list(annotations())
    if args.table == "annotations":
        fields = Annotation._fields
        output = (a._asdict() for a in tags if not args.havok or a.path.startswith("tu/hk"))
    else:
        fields = COLUMNS
        kind = "functions" if args.table == "candidates" else args.table
        kinds = [kind] if kind in TABLES else TABLES
        output = (row for row in rows(ROOT, index(tags), kinds)
                  if not args.havok or row["library"].startswith("hk"))
        if args.table == "candidates":
            fields = [*COLUMNS, "source_name", "candidate", "locations"]
            output = candidates(ROOT, output)
    if args.table or args.find is not None or args.address is not None:
        writer = csv.DictWriter(sys.stdout, fields, delimiter="\t", lineterminator="\n")
        writer.writeheader()
        for row in output:
            if args.find and not any(args.find.casefold() in str(v).casefold() for v in row.values()):
                continue
            if args.address is not None:
                if args.table == "annotations" and row["status"] not in ("named", "unnamed"):
                    continue
                if rva(row["value"] if args.table == "annotations" else row["rva"]) != args.address:
                    continue
            writer.writerow(row)
    else:
        print("Annotations:", dict(Counter(a.status for a in tags if not args.havok or a.path.startswith("tu/hk"))))
        stats = defaultdict(Counter)
        for row in output:
            stats[row["kind"]][row["state"]] += 1
        for kind, counts in stats.items():
            print(f"{kind}: {sum(counts.values())} metadata rows", dict(counts))


if __name__ == "__main__":
    main()
