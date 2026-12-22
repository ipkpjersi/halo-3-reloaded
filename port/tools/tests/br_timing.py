"""Vary only remote BR application ticks, with a fixed 30 Hz world timeline."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import br_trace
import trigger_score
import weapon_replay
from source_fixture import HERE, compile_fixture, source
from weapon_inventory import checked

SCHEDULES = ("024", "025", "023", "014", "034", "135")
# Cover occupies y >= edge at x=4. The target at x=5 starts moving after tick 4.
SCENES = (("still", .16), ("late", .16), ("early", .096), ("middle", .032), ("open", 0))


def lines(exe, rows):
    out = br_trace.run(exe, "".join(row + "\n" for row in rows)).splitlines()
    checked(len(out) == len(rows), "missing stage output")
    return out


def compare(config, fire, flight, damage, verbose):
    windows = subprocess.check_output([fire, "--cutoff"], text=True).splitlines()
    checked(windows == ["024", "024", "025", "025"], "unexpected queue transfers")
    print("Queue snapshots (regular, earlier insertion, later insertion, earlier snapshot)", *windows)
    rays = br_trace.run(fire, config).splitlines()
    checked(len(rays) == 3, "expected three predicted rounds")
    # Even the closest wall edge leaves all predicted impacts unobstructed.
    contacts = lines(flight, [f"1 {701+i} {2*i} {ray} 0 .032" for i, ray in enumerate(rays)])
    cases, requests = [], []
    for name, edge in SCENES:
        for hint in (1, 0):
            for schedule in SCHEDULES:
                for i, offset in enumerate(schedule):
                    tick = 2 + int(offset)
                    centre = 0 if name == "still" else .08 * max(0, tick-4)
                    cases.append((name, edge, hint, schedule, i, tick, centre))
                    requests.append(f"{tick} {hint} {centre} {contacts[i]}")

    host = br_trace.run(fire, config + "\n".join(requests) + "\n").splitlines()
    checked(host[:3] == rays and len(host) == 3+len(cases), "changed prediction or missing launch")
    shots, seeds = [], {}
    for case, line in zip(cases, host[3:]):
        name, edge, hint, schedule, i, tick, centre = case
        x, y, z, idle, used, seed, cone = line.split()
        previous = 2 + int(schedule[i-1]) if i else 0
        checked(int(idle) == tick-previous and int(used) == hint, "update or hint mismatch")
        checked(seed == seeds.setdefault(i, seed) and abs(float(cone)-.20833333) < .00001,
                "changed random stream or spread")
        shots.append(f"0 {701+i} {tick} {x} {y} {z} {centre} {edge}")
    checked(len(set(seeds.values())) == 3, "cone draws did not advance")
    impacts = lines(flight, shots)
    deltas = lines(damage, [f"{701+case[4]} {case[5]} {hit}" for case, hit in zip(cases, impacts)])

    results = {}
    for case, launch, impact, delta in zip(cases, host[3:], impacts, deltas):
        name, edge, hint, schedule, i, tick, centre = case
        contact = impact.split()[0]
        expected = "target"
        if hint and edge and centre*.8 > edge:
            expected = "cover"
        if not hint and centre > .2:
            expected = "clear"
        checked(contact == expected and (float(delta) > 0) == (contact == "target"),
                f"{case} got {contact}, shield change {delta}")
        key = name, hint, schedule
        results[key] = results.get(key, "") + {"target": "T", "cover": "C", "clear": "-"}[contact]
        if verbose:
            x, y, z, idle, used, seed, cone = launch.split()
            print(name, schedule, i+1, "tick", tick, "idle", idle, "hint", used, "cone", cone,
                  "centre", centre, "ray_y_at_wall", round(4*float(y)/float(x), 6), contact, "shield_loss", delta)
    print("First contact per round (T target, C cover, - clear)")
    print("scene   hint", *SCHEDULES)
    for name, _ in SCENES:
        for hint in (1, 0):
            print(f"{name:7} {hint:4}", *(results[name, hint, s] for s in SCHEDULES))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    config = br_trace.profile(args.maps)
    stages = trigger_score.stages()
    with TemporaryDirectory() as tmp, TemporaryDirectory() as air, TemporaryDirectory() as life:
        br_trace.prepare(Path(tmp))
        transfer = {"networkinglibxbox/simulation_world.cpp": (
            "c_simulation_world::build_player_actions", "simulation_world_build_move_queue")}
        (Path(tmp) / "cutoff.inc").write_text("\n".join(source(transfer)), encoding="utf-8")
        fire = weapon_replay.compile_weapon(Path(tmp), next(stages)[1], "br_timing.cpp")
        flight = compile_fixture("br_timing.cpp", Path(air), next(stages)[1], ("-DCHAIN_FLIGHT", "-I", str(HERE)))
        damage = compile_fixture("br_timing.cpp", Path(life), next(stages)[1], ("-DCHAIN_DAMAGE", "-I", str(HERE)))
        compare(config, fire, flight, damage, args.verbose)


if __name__ == "__main__":
    main()
