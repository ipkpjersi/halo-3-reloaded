"""Whole trips on every level, without the game: does a bot get there, and how long does it take?

    python -B port/tools/botsim/trips.py --out D:/data/trips [--maps 350,720] [--trips folder] [--joined 0|1|both]

A trip file (map<id>_*.trips) has a line per trip: from x y z, to x y z, and optionally the seconds a person took.
With none, trips between spots spread over the level are made up. The route planner, the crossings and the floor
search are the game's own code (trip_fixture.h). Only the level's own collision is loaded, so what is placed on it is
not tested here. Compare --joined 0 with 1 to see what a change to the map is worth; the same trips are walked in both.
"""
import argparse
import hashlib
import math
import os
import subprocess
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from collision_audit import PHYSICS, check_memory, installed
from collision_map import polygons
from lab import SDK, compile_lab, graph_data
from mapinfo import MAPS


def spread(g, count):
    """Spots all over the level, far apart, the same every time."""
    spots = [g["nodes"][i] for i in sorted(g["links"])]
    trips = []
    step = 7919
    for i in range(count*20):
        a, b = spots[(i*step) % len(spots)], spots[(i*step*31+17) % len(spots)]
        if math.dist(a, b) > 8:
            trips.append((*a, *b))
        if len(trips) == count:
            break
    return trips


def read_trips(folder, mid, count):
    for path in sorted(folder.glob(f"map{mid}_base.trips")):
        rows = [tuple(map(float, line.split())) for line in path.open()]
        return rows[:count]
    return []


def runner(tmp, work, compiler):
    """The compiled test. With a work folder it is only built again when something it is made of has changed."""
    if not work:
        return compile_lab(tmp, compiler, optimize=True)
    here = Path(__file__).parent
    parts = [*here.glob("*.h"), here/"lab.py", *SDK.glob("*.inl"), SDK/"mp_bots.cpp"]
    key = hashlib.sha256(b"".join(p.read_bytes() for p in sorted(parts))).hexdigest()[:12]
    folder = work/key
    exe = folder/("routes.exe" if os.name == "nt" else "routes")
    if not exe.exists():
        folder.mkdir(parents=True, exist_ok=True)
        compile_lab(folder, compiler, optimize=True)
    return exe


def walk(exe, tmp, g, shape, trips, joined, name):
    floor = tmp/f"{name}.floor"
    floor.write_bytes(g["surface"])
    graph = g["stdin"].partition("\nL")[0].rstrip()+"\n" if not g["lanes"] else g["stdin"]
    rows = "".join(" ".join("%.4f" % v for v in t[:6])+"\n" for t in trips)
    run = subprocess.run([exe, "trips", floor, str(joined)], text=True, capture_output=True, timeout=900,
                         input=graph+shape+"0\n"+" ".join(map(str, PHYSICS))+"\n"+rows)
    if run.returncode:
        raise ValueError(f"{name}: trip runner failed with status {run.returncode} {run.stderr[-300:]}")
    out = []
    note = ""
    for line in run.stdout.splitlines():
        kind, *v = line.split()
        if kind == "joined":
            note = line
        elif kind == "trip":
            out.append(dict(result=v[1], ticks=int(v[2]), planned=float(v[4]), tries=int(v[5]),
                            end=tuple(map(float, v[6:9])), leg=(int(v[9]), int(v[10]))))
    if len(out) != len(trips):
        raise ValueError(f"{name}: {len(out)} results for {len(trips)} trips")
    return out, note


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    home = Path(os.environ.get("LOCALAPPDATA", "."))/"halo3"
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--maps", default="all")
    p.add_argument("--trips", type=Path)
    p.add_argument("--count", type=int, default=60)
    p.add_argument("--joined", choices=["0", "1", "both"], default="both")
    p.add_argument("--surveys", type=Path)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--work", type=Path, help="keep the compiled test here between runs")
    p.add_argument("--disc", type=Path, default=Path(os.environ.get("HALO3_DISC", home/"disc")))
    p.add_argument("--dlc", type=Path, default=Path(os.environ.get("HALO3_DLC", home/"dlc")))
    p.add_argument("--compiler", default="clang++")
    args = p.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    wanted = None if args.maps == "all" else set(map(int, args.maps.split(",")))
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        if not args.surveys:
            from live_profiles import unpack
            args.surveys = tmp/"survey"
            unpack(args.surveys, wanted)
        files = {int(f.stem[3:].split("_")[0]): f for f in sorted(args.surveys.glob("map*_*.bin"))}
        levels = installed(args.disc, args.dlc, wanted)
        maps = sorted(m for m in files if m in levels and (wanted is None or m in wanted))
        exe = runner(tmp, args.work, args.compiler)
        modes = [0, 1] if args.joined == "both" else [int(args.joined)]

        def load(mid):
            check_memory()
            g = graph_data(files[mid])
            trips = read_trips(args.trips, mid, args.count) if args.trips else spread(g, args.count)
            return g, trips, "".join(str(len(poly))+" "+" ".join("%.7f %.7f %.7f" % v for v in poly)+"\n"
                                     for poly in polygons(levels[mid]))

        parts = 3   # (each map in three goes, so that one slow level does not hold up the rest)

        def one(mid, m, part):
            g, trips, shape = levels_read[mid].result()
            return walk(exe, tmp, g, shape, trips[part::parts], m, f"{mid}_{m}_{part}")

        def gather(mid, m):
            got = [walks[mid, m, part].result() for part in range(parts)]
            rows = [None]*sum(len(rows) for rows, _ in got)
            for part, (some, _) in enumerate(got):
                rows[part::parts] = some
            return rows, got[0][1]

        total = [Counter() for _ in modes]
        with ThreadPoolExecutor(args.jobs) as pool, (args.out/"trips.csv").open("w") as csv:
            csv.write("map,trip,joined,result,ticks,planned,tries,ex,ey,ez,from,to,person\n")
            levels_read = {mid: pool.submit(load, mid) for mid in maps}
            walks = {(mid, m, part): pool.submit(one, mid, m, part)
                     for mid in maps for m in modes for part in range(parts)}
            for mid in maps:
                trips = levels_read[mid].result()[1]
                runs = [gather(mid, m) for m in modes]
                text = []
                for m, count, (rows, note) in zip(modes, total, runs):
                    c = Counter(r["result"] for r in rows)
                    count.update(c)
                    text.append(f"{c['arrived']:3} ({sum(r['tries'] > 0 for r in rows):2} with a retry) "
                                f"{dict((k, v) for k, v in c.items() if k != 'arrived')}")
                    for i, (t, r) in enumerate(zip(trips, rows)):
                        csv.write(",".join(map(str, (mid, i, m, r["result"], r["ticks"], r["planned"], r["tries"], *r["end"],
                                                     *r["leg"], t[6] if len(t) > 6 else "")))+"\n")
                print(f"{MAPS[mid]:14} {len(trips):3} trips | "+" | ".join(text), runs[-1][1], flush=True)
        for m, count in zip(modes, total):
            n = sum(count.values())
            print(f"joined={m}: {count['arrived']} of {n} arrived ({100*count['arrived']/max(1, n):.0f}%)", dict(count))


if __name__ == "__main__":
    main()
