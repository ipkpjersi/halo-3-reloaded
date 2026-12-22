"""Drive the reconstructed weapon code with selected fields from local 360 maps."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

import shot_events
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
    yield len(triggers)
    for t in triggers:
        yield from c.unpack(t, "I4h4x2f2h2f2h4xf")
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
            p = c.va(struct.unpack_from(">I", indices, (projectile & 65535)*8+4)[0])
            yield from c.unpack(p+0xf8, "I")
            yield from c.unpack(p+0x1a8, "B")
            yield from c.unpack(p+0x23c, "f")
            if c.read(b+0x94, 1) == b"\x0b":
                effect, = c.unpack(p+0x1fc, "i")
                checked(effect != -1 and c.read(p+0x1f0, 4) == b"jpt!", "expected BR damage")
                j = c.va(struct.unpack_from(">I", indices, (effect & 65535)*8+4)[0])
                checked(c.unpack(j+28, "3f") == (0., 6., 6.), "different BR damage bounds")


def controls(folder):
    profiles = {}
    for level, kind, name, c, d, indices in inventory(folder):
        if kind != b"weap":
            continue
        data = tuple(profile(c, d, indices))
        if data:
            profiles.setdefault((name.split("\\")[-1], data), []).append(level)
    checked(profiles, "no barrel definitions")
    for (name, data), levels in sorted(profiles.items()):
        yield " ".join(map(str, (name, levels[0], *data))) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("maps", type=Path)
    args = parser.parse_args()
    inputs = "".join(controls(args.maps)).encode("ascii")
    stages = trigger_score.stages()
    _, bodies, _ = next(stages)
    weapons = (ROOT / "tu/objectslibxbox/weapons.cpp").read_text(encoding="utf-8")
    macros = weapons[weapons.index("#define WEAPONS_UPDATE_TRIGGER_SET_STATE("):
                     weapons.index("static __forceinline void weapons_update_trigger_overcharged(")]
    extra = {"objectslibxbox/weapons.cpp": ("weapons_barrel_idle", "weapons_inl_reload_clear_empty_click_bit")}
    additions = ("#undef WEAPONS_UPDATE_TRIGGER_SET_STATE\n#undef WEAPONS_UPDATE_TRIGGER_SET_STATE_H\n"
                 + macros + "\n".join(source(extra)) + "\n")
    pos = bodies.index("bool weapon_update(long weapon_index)")
    bodies = bodies[:pos] + additions + bodies[pos:]
    helpers = {"networkinglibxbox/simulation_game_weapons.cpp": (
        "simulation_game_weapons_barrel_has_maximum_shots", "simulation_game_weapons_barrel_set_recovery_delay")}
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        (tmp / "events.inc").write_text(shot_events.records() + "\n".join(source(shot_events.FUNCTIONS)),
                                        encoding="utf-8")
        (tmp / "recovery.inc").write_text("\n".join(source(helpers)), encoding="utf-8")
        exe = compile_fixture("weapon_replay.cpp", tmp, bodies, ("-I", str(HERE)))
        rows = subprocess.run([exe], input=inputs, stdout=subprocess.PIPE, check=True).stdout
    print(rows.decode("ascii").replace("\r\n", "\n"), end="")


if __name__ == "__main__":
    main()
