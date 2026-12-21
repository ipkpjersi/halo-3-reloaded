"""Synthetic archive: which sets stay, which go, mixed summary files, exact receipts, and an interrupted removal."""
import gzip
import hashlib
import json
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import telemetry_retire as t
from recording_trace import OTHER, WORLD
from telemetry_audit import audit

HEADER = struct.Struct("<4sHHiIiiHBBiIB5BBx")


def build(root):
    rows, n = [], 0
    for d in ("recordings", "summaries", "receipts"):
        (root / d).mkdir()

    def add(folder, name, data):
        (root / folder / name).write_bytes(data)
        rows.append([folder, name, len(data), hashlib.sha256(data).hexdigest()])

    def row(version, day):
        return dict(client=dict(version=version), receivedAt=f"2026-12-{day:02}T10:00:00.000Z", playerHash="ab" * 8)

    for version, count, day in (("0.20.3", 20, 1), ("0.20.4", 20, 2), ("1.0.0-beta.9", 25, 3), ("dev-abc1234", 2, 4),
                                ("1.0.0-beta.10", 20, 5), ("1.0.0-beta.11", 4, 6), ("1.0.0-beta.12", 20, 7),
                                ("dev-abc9999", 1, 8)):
        for _ in range(count):
            n += 1
            raw = HEADER.pack(b"BREC", 1, HEADER.size, 380, 5, 1, n, 0, 1, 1, 0, WORLD.size, 0,
                              0, WORLD.size, OTHER.size, 0, 0, 0) + bytes([2]) + bytes(WORLD.size - 1)
            gz = gzip.compress(raw, mtime=0)
            meta = dict(row(version, day), mapId=380, layoutHash=5, engine=1, started=n, teamGame=True, authority=True,
                        compressedBytes=len(gz), uncompressedBytes=len(raw), chunks=1,
                        uncompressedSha256=hashlib.sha256(raw).hexdigest())
            add("recordings", f"r{n}.rec.gz", gz)
            add("recordings", f"r{n}.meta.json", json.dumps(meta).encode())
    line = lambda v, d: json.dumps(row(v, d)).encode() + b"\n"
    add("summaries", "m380_e1_" + "0" * 32 + ".ndjson", line("1.0.0-beta.9", 3) + line("1.0.0-beta.12", 7))
    add("summaries", "m380_e1_" + "1" * 32 + ".ndjson", line("1.0.0-beta.9", 3))
    for i in range(0, len(rows), 50):
        t.add_receipt(root, rows[i:i + 50])


def clean(root):
    total = audit(root)["total"]
    return not any(v for k, v in total.items() if k not in ("files", "bytes", "recordings", "summaries", "diagnostics"))


def states(root):
    return t.decide(t.scan(root), t.load(root / "history/reviewed.json", {}))


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder).resolve()
    build(root)
    assert clean(root)
    s = states(root)
    # beta.11 is too small to compare with, so beta.10 stays. beta.9 waits for its review.
    assert s == {"0.20.3": "keep", "0.20.4": "keep", "1.0.0-beta.12": "keep", "1.0.0-beta.11": "keep",
                 "1.0.0-beta.10": "keep", "1.0.0-beta.9": "review", "dev-abc1234": "keep", "dev-abc9999": "keep"}, s
    before = sorted(p.name for p in root.rglob("*") if p.is_file())
    assert t.retire(root) == (0, 0, 0)
    assert before == sorted(p.name for p in root.rglob("*") if p.is_file()), "nothing goes before its review"

    t.mark(root, "1.0.0-beta.12", "note")  # marking the newest removes neither it nor the one before
    s = states(root)
    assert sorted(v for v in s if s[v] == "remove") == ["1.0.0-beta.9", "dev-abc1234"], s
    try:
        t.mark(root, "1.0.0-beta.9", "again")
    except ValueError:
        pass
    else:
        raise AssertionError("a review went backwards")

    # Stop halfway through the deletions, then run again.
    real, calls = Path.unlink, [0]

    def failing(self, *a, **k):
        calls[0] += 1
        if calls[0] == 10:
            raise OSError("power cut")
        return real(self, *a, **k)
    Path.unlink = failing
    try:
        t.retire(root)
    except OSError:
        pass
    else:
        raise AssertionError("not interrupted")
    finally:
        Path.unlink = real
    assert (root / t.PENDING).exists() and not clean(root)
    t.retire(root)
    assert not (root / t.PENDING).exists() and clean(root), audit(root)["total"]

    s = t.scan(root)
    assert "1.0.0-beta.9" not in s and "dev-abc1234" not in s and s["1.0.0-beta.10"]["recordings"] == 20
    kept = list((root / "summaries").iterdir())
    assert len(kept) == 1 and b"beta.12" in kept[0].read_bytes() and b"beta.9" not in kept[0].read_bytes()
    totals = json.loads((root / "history/1.0.0-beta.9.json").read_bytes())
    assert totals["builds"]["1.0.0-beta.9"]["recordings"] == 25 and totals["builds"]["1.0.0-beta.9"]["summaries"] == 2
    assert "abababab" not in json.dumps(totals)
    assert t.retire(root) == (0, 0, 0)

    # Totals that could not be made stop it too.
    t.KEEP = 1
    count = len(list((root / "recordings").iterdir()))
    import recording_trace
    kept_records, recording_trace.RECORDS = recording_trace.RECORDS, (None,)
    try:
        t.retire(root)
    except ValueError as exc:
        assert "could be reviewed" in str(exc)
    else:
        raise AssertionError("removed without totals")
    recording_trace.RECORDS = kept_records
    assert count == len(list((root / "recordings").iterdir()))

    # A damaged receipt stops everything before a file goes.
    bad = next((root / "receipts").glob("*.json"))
    bad.write_bytes(b"[]")
    try:
        t.retire(root)
    except ValueError:
        pass
    else:
        raise AssertionError("removed with a damaged receipt")
    assert count == len(list((root / "recordings").iterdir()))
print("Kept sets, review gate, mixed summaries, receipts and interrupted removal checks passed")
