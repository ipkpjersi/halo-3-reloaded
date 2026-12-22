"""BR control, spread, first-sweep correction and pre-launch loss probes."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from source_fixture import HERE, ROOT, compile_fixture, source
import trigger_score
import weapon_replay
from weapon_inventory import inventory, checked


def region(path, begin, end="\n}"):
    text = (ROOT / path).read_text(encoding="utf-8")
    start = text.index(begin)
    return text[start:text.index(end, start)+len(end)] + "\n"


def prepare(tmp):
    # Use the original direction table and random draws. The fixture supplies
    # sin/cos, normalization and a 32-bit unsigned long like the Windows TU.
    rng = "tu/blamlibxbox/random_math.cpp"
    draws = "include/math/random_math_range.h"
    content = (
        region(rng, "const real_vector3d k_random_direction_table[1026]", "\n};") +
        "const real_vector3d *const global_random_directions = k_random_direction_table;\n" +
        region("include/math/random_math.h", "static __forceinline unsigned long random_seed_next(") +
        region(draws, "static __forceinline short _random_range(") +
        region(draws, "static __forceinline real_vector3d *_random_direction3d(") +
        region(draws, "static __forceinline float _real_random_range(") +
        region("include/math/real_math.h", "static __forceinline real_vector3d *cross_product3d(") +
        region("include/math/real_math_functions.h", "real_vector3d *rotate_vector_about_axis(") +
        region(rng, "union real_vector3d *_random_vector_in_cone3d("))
    (tmp / "cone.inc").write_text(content, encoding="utf-8")
    actions = {"networkinglibxbox/simulation_game_interface.cpp": (
        "simulation_game_build_predicted_weapon", "simulation_game_reconstruct_simulated_action")}
    memory = {"networkinglibxbox/simulation_queue.cpp": ("c_simulation_queue::allocate",),
              "networkinglibxbox/simulation_world.cpp": ("c_simulation_world::simulation_queue_allocate",)}
    for name, functions in (("motion", actions), ("admission", memory)):
        (tmp / (name+".inc")).write_text("\n".join(source(functions)), encoding="utf-8")


def profile(folder):
    data = set()
    for level, kind, path, c, tag, indices in inventory(folder):
        if kind == b"weap" and path.endswith("\\battle_rifle"):
            data.add(tuple(weapon_replay.profile(c, tag, indices)))
    checked(len(data) == 1, "expected exactly one BR configuration")
    return "battle_rifle local " + " ".join(map(str, data.pop())) + "\n"


def run(exe, data):
    return subprocess.run([exe], input=data, text=True, stdout=subprocess.PIPE, check=True).stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    args = parser.parse_args()
    config = profile(args.maps)
    stages = trigger_score.stages()
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        prepare(tmp)
        fire, flight, damage = (next(stages)[1] for _ in range(3))
        with tempfile.TemporaryDirectory() as other:
            vitality = compile_fixture("br_trace_flight.cpp", Path(other), damage, ("-DDEPLETION", "-I", str(HERE)))
            config += run(vitality, "")
        exe = weapon_replay.compile_weapon(tmp, fire, "br_trace.cpp")
        first = run(exe, config)
        rays = []
        for line in first.splitlines():
            if line.startswith("ray "):
                rays.append(line[4:])
            else:
                print(line)
        checked(len(rays) == 6, "missing predicted shots")
        with tempfile.TemporaryDirectory() as other:
            flight = compile_fixture("br_trace_flight.cpp", Path(other), flight, ("-I", str(HERE)))
            impacts = run(flight, "\n".join(rays)+"\n")
            checked(len(impacts.splitlines()) == 18, "missing first-sweep probes")
            follow = run(exe, config+impacts)
            checked(len(follow.splitlines()) == 84, "missing host placements")
            print(run(flight, follow), end="")


if __name__ == "__main__":
    main()
