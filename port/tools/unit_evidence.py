"""Inspect reviewed source examples without inferring coverage from address tags."""

import argparse
from collections import Counter, defaultdict
import csv
import re
import sys

import source_index as src

SCOPES = src.ROOT / "docs/engine/source-scopes.tsv"
CALL = re.compile(r"\b([a-zA-Z_]\w*)\s*\(")
SKIP = {"if", "while", "for", "switch", "return", "sizeof", "catch", "alignof",
        "static_cast", "assert", "decltype", "defined", "__assume"}
FIELDS = ("path", "scope", "symbol", "line", "kind", "tag_rvas", "metadata_rvas",
          "call_site_candidate", "body_calls", "return_line", "assignment_line")


def example(row, text):
    """Require a definition at the reviewed line, never just a tag or prototype."""
    start = int(row["line"])
    lines = text.splitlines()
    pos = start - 1
    if not 0 <= pos < len(lines):
        raise ValueError(f"Invalid review line {row['path']}:{start}")
    symbol = row["symbol"]
    sample = "\n".join(lines[pos:pos + 24])
    clean = src.COMMENTS.sub(lambda m: " " + "\n" * m[0].count("\n"), sample)
    found = re.search(r"(?<!\w)" + re.escape(symbol) + r"(?!\w)", clean.split("\n", 1)[0])
    if found:
        tail = clean[found.end():].lstrip()
        if src.BODY.match(tail):
            return "function"
        if re.match(r"=(?!=)", tail) and ";" in tail:
            return "data"
    raise ValueError(f"Review {symbol} at {row['path']}:{start}")


def scopes(paths, file=SCOPES, root=src.ROOT):
    result = {}
    with file.open(encoding="utf-8") as stream:
        for number, row in enumerate(csv.DictReader(stream, delimiter="\t"), 2):
            path = row["path"]
            if (not row.get("scope") or not row.get("symbol") or not row.get("line") or path not in paths
                    or path in result or None in row):
                raise ValueError(f"Invalid or duplicate scope at {file}:{number}")
            row["kind"] = example(row, (root / path).read_text(encoding="utf-8"))
            row["review"] = f"docs/engine/{file.name}:{number}"
            result[path] = row
    return result


def body_notes(code, row):
    """Lexical observations inside a balanced body, without preprocessing."""
    line = int(row["line"])
    start = code.index(row["symbol"], sum(len(l) for l in code.splitlines(True)[:line - 1]))
    if row["kind"] == "data":
        start = code.index("=", start)
        end = code.index(";", start)
    else:
        start = code.index("{", start)
        depth = 1
        for m in re.finditer(r"[{}]", code[start+1:]):
            depth += 1 if m[0] == "{" else -1
            if not depth:
                end = start + 1 + m.start()
                break
        else:
            raise ValueError(f"Unbalanced body in {row['path']}")
    body = code[start:end]
    calls = dict.fromkeys(m[1] for m in CALL.finditer(body) if m[1] not in SKIP)
    row["body_calls"] = ",".join(list(calls)[:5])
    for field, pattern in (("return_line", r"\breturn\b"), ("assignment_line", r"(?<![=<>!])=(?!=)")):
        hit = re.search(pattern, body)
        if hit:
            row[field] = code.count("\n", 0, start + hit.start()) + 1


def inspect(paths):
    reviewed = scopes(set(paths))
    names = defaultdict(list)
    for row in reviewed.values():
        names[row["symbol"].split("::")[-1]].append(row)
    # Never attach an address to a body just because both occur in a unit.
    tags, metadata = defaultdict(set), defaultdict(set)
    for entry in src.annotations():
        if entry.status == "named":
            tags[entry.path, src.source_name(entry.symbol)].add(hex(src.rva(entry.value)))
    for entry in src.metadata(src.ROOT, "functions"):
        metadata[src.owner_path(entry), src.source_name(entry["symbol"])].add(entry["rva"])
    for path in paths:
        code = (src.ROOT / path).read_text(encoding="utf-8", errors="replace")
        code = src.COMMENTS.sub(lambda m: " " + "\n" * m[0].count("\n"), code)
        if path in reviewed:
            row = reviewed[path]
            body_notes(code, row)
            symbol = row["symbol"]
            row["tag_rvas"] = ",".join(sorted(tags[path, symbol]))
            row["metadata_rvas"] = ",".join(sorted(metadata[path.casefold(), symbol]))
        # A scoped member call cannot be resolved from its last word alone.
        # Report only a single external lead for distinctive free function names.
        for m in CALL.finditer(code):
            candidates = names.get(m[1])
            if not candidates or len(candidates) != 1:
                continue
            target = candidates[0]
            if (target["path"] == path or "call_site_candidate" in target or
                    target["symbol"] != m[1] or "_" not in m[1] or target["kind"] != "function"):
                continue
            before = code[code.rfind("\n", 0, m.start()) + 1:m.start()].rstrip()
            if (before.endswith((".", "->")) or
                    re.fullmatch(r"(?:[\w*&]+\s+)*(?:void|long|bool|float|int|short|double|extern)", before)
                    or src.BODY.match(code, m.end()-1)):
                continue
            target["call_site_candidate"] = f"{path}:{code.count(chr(10), 0, m.start())+1}"
    return reviewed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tsv", action="store_true")
    parser.add_argument("--find", help="file, scope or symbol substring")
    args = parser.parse_args()
    rows = inspect(src.units(src.ROOT))
    if args.tsv or args.find:
        writer = csv.DictWriter(sys.stdout, fieldnames=FIELDS, extrasaction="ignore",
                                delimiter="\t", lineterminator="\n")
        writer.writeheader()
        for row in rows.values():
            if not args.find or any(args.find.lower() in row[k].lower() for k in ("path", "symbol", "scope")):
                writer.writerow(row)
    else:
        print(len(rows), "reviewed examples", dict(Counter(r["kind"] for r in rows.values())))
        for key in FIELDS[5:]:
            print(key, sum(bool(row.get(key)) for row in rows.values()))


if __name__ == "__main__":
    main()
