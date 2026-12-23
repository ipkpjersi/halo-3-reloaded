"""Drive the reconstructed weapon code with selected fields from local 360 maps."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

import shot_events
import shot_credit
import trigger_score
from source_fixture import HERE, ROOT, compile_fixture, source
from weapon_inventory import inventory, block, checked


def profile(c, d, indices):
    # Only numeric inputs used by the fixture. Never dump a tag or reuse
    # cache pointers in the test process. See weapon_definitions.h.
    magazines = block(c, d+0x444, 128)
    triggers = block(c, d+0x450, 144)
    barrels = block(c, d+0x45c, 308)
    if not barrels:
        return
    checked(len(magazines) <= 1 and triggers, "unsupported controls")
    yield len(magazines)
    yield from c.unpack(magazines[0]+10, "h8xh") if magazines else (0, 0)
    yield from c.unpack(d+0x1ac, "I")
    yield from c.unpack(d+0x1e4, "5f")
    yield from c.unpack(d+0x3b0, "4f")
    yield from c.unpack(d+0x406, "h")
    yield len(triggers)
    for t in triggers:
        yield from c.unpack(t, "I5h2x2f2h2f2h4xf")
        yield from c.unpack(t+132, "3f")
    yield len(barrels)
    for b in barrels:
        yield from c.unpack(b, "I2f16x2h2f4h4xh")
        yield from c.unpack(b+0x40, "2f")
        yield from c.unpack(b+0x5c, "6f2h4f")
        yield from c.unpack(b+0x94, "B")
        yield from c.unpack(b+0xe4, "3f")
        yield from c.unpack(b+0x108, "8f")
        projectile, = c.unpack(b+0xa4, "i")
        yield int(projectile != -1)
        if projectile != -1:
            checked(c.read(b+0x98, 4) == b"proj", "expected projectile")
            p = reference(c, indices, b+0xa4)
            yield from c.unpack(p+0xf8, "I")
            yield from c.unpack(p+0x1a8, "B")
            yield from c.unpack(p+0x23c, "f")
            if c.read(b+0x94, 1) == b"\x06":
                j = reference(c, indices, p+0x1fc)
                checked(j is not None, "expected pistol impact")
                expected = (4., 7., 7.) if b == barrels[0] else (400., 400., 400.)
                checked(c.unpack(j+28, "3f") == expected, "pistol bounds")
            if c.read(b+0x94, 1) == b"\x0b":
                checked(c.unpack(p+0xf8, "I")[0] == 32 and c.read(p+0x1a8, 1) == b"\x0b", "BR projectile")
                j = reference(c, indices, p+0x1fc)
                checked(j is not None and c.read(p+0x1f0, 4) == b"jpt!", "expected BR damage")
                checked(c.unpack(j+28, "3f") == (0., 6., 6.), "different BR damage bounds")


def reference(c, indices, at):
    index, = c.unpack(at, "i")
    if index != -1:
        return c.va(struct.unpack_from(">I", indices, (index & 65535)*8+4)[0])


def sample(c, indices, p, key, effects):
    for label, offset in (("direct", 0x1fc), ("blast", 0x164)):
        j = reference(c, indices, p+offset)
        if j:
            checked(c.read(p+offset-12, 4) == b"jpt!", "damage group")
            lower, upper, maximum = c.unpack(j+28, "3f")
            checked(upper == maximum, "variable damage range")
            effects.add((label, key, lower, upper, *c.unpack(j, "2f"), *c.unpack(j+24, "f")))


def controls(folder, timers, effects):
    profiles = {}
    for level, kind, name, c, d, indices in inventory(folder):
        key = name.split("\\")[-1]
        if kind == b"proj" and key in ("frag_grenade", "claymore_grenade", "plasma_grenade", "firebomb_grenade"):
            start, = c.unpack(d+0xfc, "h")
            lo, hi = c.unpack(d+0x10c, "2f")
            area = int(c.unpack(d+0x164, "i")[0] != -1)
            timers.add((key, start, lo, hi, area))
            sample(c, indices, d, key, effects)
        if kind != b"weap":
            continue
        data = tuple(profile(c, d, indices))
        for i, b in enumerate(block(c, d+0x45c, 308)):
            p = reference(c, indices, b+0xa4)
            if p:
                sample(c, indices, p, f"{key}.{i}", effects)
        if data:
            profiles.setdefault((name.split("\\")[-1], data), []).append(level)
    checked(profiles, "no barrel definitions")
    for (name, data), levels in sorted(profiles.items()):
        yield " ".join(map(str, (name, levels[0], *data))) + "\n"


def contacts(stages, rows, timers, effects):
    shots = [line.split() for line in rows.splitlines() if line.startswith("round ")]
    checked(len(shots) == 30, "expected one BR profile")
    checked(len(timers) == 4, "expected four grenade profiles")
    rays = {(s[1], s[2], s[8]): s[6:] for s in shots}
    for hz in ("30", "60"):
        for ident in ("701", "702", "703"):
            checked(rays["host", hz, ident] == rays["client", hz, ident], "paired placement")
            checked(rays["remote", hz, ident] == rays["delayed", hz, ident], "delay changed placement")
    data = []
    for label, key, lo, hi, inner, outer, core in sorted(effects):
        if label == "blast" and outer > inner:
            for hz in (30, 60):
                data.append(f"radius {hz} {key} {inner} {outer} {core}")
    for name, start, lo, hi, area in sorted(timers):
        for hz in (30, 60):
            data.append(f"{name} {hz} {start} {lo} {hi} {area}")
    for scene in range(4):
        for _, path, hz, at, ammo, launches, fraction, cone, ident, x, y, speed, power in shots:
            data.append(f"{path} {hz} {at} {ident} {scene} {x} {y} {speed} {power}")
    scales = [line.split() for line in rows.splitlines() if line.startswith("paired plasma_pistol ")]
    checked(len(scales) == 2, "expected paired pistol scales")
    for stage in ("FLIGHT", "DAMAGE", "CREDIT"):
        if stage == "CREDIT":
            bodies = "\n".join(source(shot_credit.FUNCTIONS)) + "\n" + shot_credit.sdk()
        else:
            label, bodies, _ = next(stages)
            checked(stage == label, "stage order")
        if stage == "DAMAGE":
            data.extend(f"pistol {hz} {scale}" for _, _, hz, scale in scales)
            for label, key, lo, hi, *_ in sorted(effects):
                for hz in (30, 60):
                    data.append(f"bounds {hz} {label} {key} {lo} {hi}")
        with tempfile.TemporaryDirectory() as folder:
            exe = compile_fixture("weapon_contacts.cpp", Path(folder), bodies, ("-D"+stage, "-I", str(HERE)))
            rows = subprocess.run([exe], input=("\n".join(data)+"\n").encode("ascii"),
                                  stdout=subprocess.PIPE, check=True).stdout
        data = []
        for line in rows.decode("ascii").splitlines():
            if line.startswith(("fuse ", "floor ", "bounds ", "radius ")):
                print(line)
            else:
                data.append(line)
        checked(len(data) == 120, "missing burst records")
    hits = 0
    for row in data:
        path, hz, at, ident, scene, contact, calls, shield, body, count = row.split()
        if ident == "701":
            hits = 0
        expected = "222"
        if scene == "1":
            expected = "111"
        elif scene == "2" and (path in ("client", "host") or (path == "no_update" and hz == "30")):
            expected = "202"
        elif scene == "3" and path == "delayed":
            expected = "220" if hz == "30" else "200"
        checked(contact == expected[int(ident)-701], row)
        hit = int(contact == "2" and path != "client")
        hits += hit
        checked((int(calls), int(count)) == (hit, hits), row)
        checked(abs(float(shield)-max(0, 12-6*hits)) < .001 and
                abs(float(body)-(100-max(0, 6*hits-12))) < .001, row)
        print("contact", row)


def compile_weapon(tmp, bodies, name="weapon_replay.cpp", *, events=None):
    weapons = (ROOT / "tu/objectslibxbox/weapons.cpp").read_text(encoding="utf-8")
    macros = weapons[weapons.index("#define WEAPONS_UPDATE_TRIGGER_SET_STATE("):
                     weapons.index("static __forceinline void weapons_update_trigger_overcharged(")]
    extra = {"objectslibxbox/weapons.cpp": ("weapons_barrel_idle", "weapons_inl_reload_clear_empty_click_bit")}
    theta = next(source({"objectslibxbox/units.cpp": ("unit_get_weapon_dual_error_theta",)}))
    additions = ("#undef WEAPONS_UPDATE_TRIGGER_SET_STATE\n#undef WEAPONS_UPDATE_TRIGGER_SET_STATE_H\n"
                 + macros + "\n".join(source(extra)) + "\n")
    pos = bodies.index("bool weapon_update(long weapon_index)")
    additions += theta + "\n"
    bodies = bodies[:pos] + additions + bodies[pos:]
    helpers = {"networkinglibxbox/simulation_game_weapons.cpp": (
        "simulation_game_weapons_barrel_has_maximum_shots", "simulation_game_weapons_barrel_set_recovery_delay"),
        "objectslibxbox/actions.cpp": ("actions_unit_interrupt_reload",),
        "objectslibxbox/weapon_actions.cpp": ("weapon_actions_inventory_get_weapon",
                                            "weapon_actions_weapon_unready", "unit_action_weapon_put_away_end")}
    if events is None:
        events = "\n".join(source(shot_events.FUNCTIONS))
    (tmp / "events.inc").write_text(shot_events.records() + events, encoding="utf-8")
    (tmp / "recovery.inc").write_text("\n".join(source(helpers)), encoding="utf-8")
    return compile_fixture(name, tmp, bodies, ("-I", str(HERE)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    args = parser.parse_args()
    timers = set()
    effects = set()
    inputs = "".join(controls(args.maps, timers, effects)).encode("ascii")
    stages = trigger_score.stages()
    _, bodies, _ = next(stages)
    with tempfile.TemporaryDirectory() as folder:
        exe = compile_weapon(Path(folder), bodies)
        rows = subprocess.run([exe], input=inputs, stdout=subprocess.PIPE, check=True).stdout
    print(rows.decode("ascii").replace("\r\n", "\n"), end="")
    contacts(stages, rows.decode("ascii"), timers, effects)


if __name__ == "__main__":
    main()
