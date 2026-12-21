"""Remove match data that newer data has replaced. Offline, on the private archive only.

A set is everything one game version sent. The archive keeps the newest set and the one before it, for the stable and
the beta releases, so a change can be compared with what it replaced. An older set is removed once it is marked as
reviewed: analysed, and its fixes made. Its totals stay in history/. The collector runs this after each collection."""
import argparse
from collections import defaultdict
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import sys

from game_diagnostics import decode, read_raw
from telemetry_collect import NAMES, checksum, publish

KEEP = 2       # the latest set, and the last one to compare it with
ENOUGH = 20    # recordings. A smaller set cannot stand in for one of the two
PENDING = "retire.pending.json"


def version_key(name):
    """(channel, order), or None for a build that is not a release."""
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)(?:-([a-z]+)\.(\d+))?", name)
    if not m:
        return None
    number = tuple(int(x) for x in m.group(1, 2, 3))
    return ("beta", number + (m[4], int(m[5]))) if m[4] else ("stable", number)


def version_of(row):
    name = (row.get("client") or {}).get("version") if isinstance(row, dict) else None
    return name if isinstance(name, str) and re.fullmatch(r"[a-zA-Z0-9.+_-]{1,64}", name) else "unknown"


def write(path, data):
    tmp = path.with_name(path.name + ".partial")
    with tmp.open("wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    if path.exists():
        tmp.replace(path)
    else:
        publish(tmp, path)


def load(path, default):
    return json.loads(path.read_bytes()) if path.exists() else default


def scan(root):
    """version -> its files, recordings, bytes and time span. A summary file can hold several versions."""
    sets = defaultdict(lambda: dict(files=set(), recordings=0, bytes=0, first=float("inf"), last=0.0))

    def note(version, path, size, row=None, recording=False):
        s, at = sets[version], received(row, path)
        s["files"].add((path.parent.name, path.name))
        s["bytes"] += size
        s["recordings"] += recording
        s["first"], s["last"] = min(s["first"], at), max(s["last"], at)

    for folder in NAMES:
        if not (root / folder).is_dir():
            continue
        for path in sorted((root / folder).iterdir()):
            if path.is_symlink() or not re.fullmatch(NAMES[folder], path.name):
                continue
            if folder == "diagnostics":
                try:
                    version = decode(read_raw(path))["version"]
                except (OSError, ValueError, EOFError):
                    version = "unknown"
                note(version, path, path.stat().st_size)
            elif folder == "summaries":
                for line in path.read_bytes().splitlines(keepends=True):
                    row = parse(line)
                    note(version_of(row), path, len(line), row)
            elif path.name.endswith(".meta.json"):
                row = parse(path.read_bytes())
                version = version_of(row)
                note(version, path, path.stat().st_size, row, True)
                rec = path.with_name(path.name[:-10] + ".rec.gz")
                if rec.is_file():
                    note(version, rec, rec.stat().st_size, row)
    return dict(sets)


def parse(line):
    try:
        return json.loads(line)
    except ValueError:
        return None


def received(row, path):
    """When the server got it. The file's own date is when it was collected."""
    try:
        return datetime.fromisoformat(row["receivedAt"]).timestamp()
    except (TypeError, KeyError, ValueError):
        return path.stat().st_mtime


def decide(sets, reviewed):
    """version -> keep, remove or review (old, but not marked as reviewed yet)."""
    result, start = {}, float("inf")
    for channel in ("stable", "beta"):
        order = sorted((v for v in sets if (version_key(v) or [0])[0] == channel and sets[v]["recordings"]),
                       key=lambda v: version_key(v)[1], reverse=True)
        through = reviewed.get(channel, {}).get("through")
        full = 0
        for v in order:
            if full < KEEP:
                result[v] = "keep"
                full += sets[v]["recordings"] >= ENOUGH
            else:
                result[v] = "remove" if through and version_key(v)[1] <= version_key(through)[1] else "review"
            if result[v] != "remove" and channel == "beta":
                start = min(start, sets[v]["first"])
    # Development builds, tests and versions without a recording go with the sets of their time.
    for v in sets:
        if v not in result:
            result[v] = "remove" if start != float("inf") and sets[v]["last"] < start else "keep"
    return result


def receipts(root):
    for path in sorted((root / "receipts").glob("*.json")):
        raw = path.read_bytes()
        if path.is_symlink() or hashlib.sha256(raw).hexdigest() != path.stem:
            raise ValueError("damaged receipt, nothing removed")
        yield path, json.loads(raw)


def add_receipt(root, rows):
    raw = json.dumps(rows).encode() + b"\n"
    path = root / "receipts" / (hashlib.sha256(raw).hexdigest() + ".json")
    if not path.exists():
        write(path, raw)
    return path


def finish(root):
    """Carry out a written plan. Repeating it after an interruption gives the same result."""
    plan = load(root / PENDING, None)
    if plan is None:
        return
    gone = set()
    for folder, name in plan["remove"]:
        if folder not in NAMES or not re.fullmatch(NAMES[folder], name):
            raise ValueError("invalid plan")
        gone.add((folder, name))
    ledger = list(receipts(root))
    for folder, name in gone:
        (root / folder / name).unlink(missing_ok=True)
    if plan["add"]:
        add_receipt(root, plan["add"])
    # Receipts name the files, and so the players' hashes. They go too, and the audit stays exact.
    for path, rows in ledger:
        left = [row for row in rows if (row[0], row[1]) not in gone]
        if len(left) != len(rows):
            if left:
                add_receipt(root, left)
            path.unlink()
    (root / "review.sqlite3").unlink(missing_ok=True)  # derived counts, made again by the next review
    (root / PENDING).unlink()


def keep_totals(root, versions, sets):
    from telemetry_review import run
    history = root / "history"
    history.mkdir(exist_ok=True)
    for v in versions:
        path = history / (v + ".json")
        if not path.exists():
            result = run(root, build=v, cases=0)
            read = result["builds"][v]["recordings"] if v in result["builds"] else 0
            if read < sets[v]["recordings"] * 0.9:
                raise ValueError(f"only {read} of {sets[v]['recordings']} recordings of {v} could be reviewed")
            write(path, json.dumps({k: result[k] for k in ("builds", "diagnostics", "invalid")},
                                   sort_keys=True, allow_nan=False).encode())


def retire(root):
    """Remove every reviewed set that is no longer one of the two. Returns (sets, files, bytes)."""
    root = Path(root).resolve()
    if not (root / "receipts").is_dir():
        raise ValueError("no archive here")
    finish(root)
    sets = scan(root)
    states = decide(sets, load(root / "history" / "reviewed.json", {}))
    old = sorted(v for v in sets if states[v] == "remove")
    if not old:
        return 0, 0, 0
    list(receipts(root))  # all sound before anything goes
    keep_totals(root, old, sets)
    remove, add = set(), []
    for v in old:
        for folder, name in sets[v]["files"]:
            if (folder, name) in remove:
                continue
            remove.add((folder, name))
            if folder != "summaries":
                continue
            path = root / folder / name
            left = b"".join(line for line in path.read_bytes().splitlines(keepends=True)
                            if states.get(version_of(parse(line))) != "remove")
            if left:
                digest = hashlib.sha256(left).hexdigest()
                new = path.with_name(re.match(r"m-?\d+_e-?\d+", name)[0] + "_" + digest[:32] + ".ndjson")
                if new.name == name:
                    raise ValueError("unexpected summary name")
                write(new, left)
                os.utime(new, (path.stat().st_mtime,) * 2)
                add.append([folder, new.name, len(left), digest])
    write(root / PENDING, json.dumps(dict(remove=sorted(remove), add=add)).encode())
    finish(root)
    return len(old), len(remove), sum(sets[v]["bytes"] for v in old)


def mark(root, version, note):
    key = version_key(version)
    if key is None:
        raise ValueError("name a release, such as 1.0.0-beta.12")
    path = root / "history" / "reviewed.json"
    path.parent.mkdir(exist_ok=True)
    reviewed = load(path, {})
    entry = reviewed.setdefault(key[0], {})
    if entry.get("through") and version_key(entry["through"])[1] >= key[1]:
        raise ValueError("already reviewed through " + entry["through"])
    entry["through"] = version
    entry.setdefault("notes", []).append(
        dict(version=version, at=datetime.now(timezone.utc).date().isoformat(), note=note))
    write(path, json.dumps(reviewed, indent=1).encode())


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("root", type=Path)
    p.add_argument("--reviewed", metavar="VERSION", help="this release and all before it are analysed and acted on")
    p.add_argument("--note", help="with --reviewed: what was found, and what was changed because of it")
    p.add_argument("--apply", action="store_true", help="remove the sets shown as 'remove'")
    args = p.parse_args()
    root = args.root.resolve()
    if args.reviewed:
        if not args.note:
            p.error("--reviewed needs --note")
        mark(root, args.reviewed, args.note)
    if args.apply:
        print("removed %d sets, %d files, %.1f MB" % ((r := retire(root))[0], r[1], r[2] / 1e6))
    sets = scan(root)
    states = decide(sets, load(root / "history" / "reviewed.json", {}))
    for v in sorted(sets, key=lambda v: (states[v], sets[v]["last"])):
        s = sets[v]
        print(f"{states[v]:7} {v:22} {s['recordings']:5} recordings {s['bytes'] / 1e6:7.1f} MB  "
              f"last {datetime.fromtimestamp(s['last']).date()}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, EOFError) as exc:
        sys.exit(f"Clean-up stopped: {exc}")
