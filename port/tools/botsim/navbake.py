#!/usr/bin/env python3
"""Make the bots' maps that ship with the game (port/sdk/online/mp_bots_shipped.inl).

    python port/tools/botsim/navbake.py --exe <game exe>          survey every level, then write the .inl
    python port/tools/botsim/navbake.py --exe <exe> --maps 30,320  only these levels
    python port/tools/botsim/navbake.py --make-inl                 only write the .inl from the bakes kept

How: for each level the game is started on it (Slayer, one bot, no window, offline, its own data folder - see
botsim.py) with HALO3_BOT_NAV_BAKE=1. The bots' survey of the level runs as in any match; the moment it is finished
the game writes the map it made, before any play could change it, to <sim data>/bot_nav_bake/map<id>_t<terrain>.nav
and logs "botsim BAKE". The game is then closed. The bots' own map files in the sim data folder are put aside for the
run so nothing learned in earlier simulations goes in.

The .inl holds every bake file there is, newest per level and terrain, as arrays of 32-bit words.
"""
import argparse
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import paths  # noqa: E402

ALL_MAPS = [30, 300, 310, 320, 330, 340, 350, 360, 380, 390, 400, 410, 440, 470, 480, 490, 500, 520, 580, 590, 600,
            720, 730, 740]
INL = os.path.join(REPO, "port", "sdk", "online", "mp_bots_shipped.inl")


def game_running():
    try:
        out = subprocess.run(["tasklist"], capture_output=True, text=True).stdout.lower()
    except OSError:
        return False
    return "halo3" in out


def bake_one(args, map_id, out_dir):
    local = os.environ.get("LOCALAPPDATA", "")
    install_dir = os.path.join(local, "Programs", "Halo 3")
    main_data = os.path.join(local, "halo3")
    env = dict(os.environ)
    for name in ("HALO3_BOT_SIM_AB", "HALO3_BOT_SIM_TEAMS", "HALO3_BOT_SIM_ENGINE",
                 "HALO3_DUMP_FRAMES"):
        env.pop(name, None)
    env.update({
        "HALO3_DATA": paths.sim_data(),
        "HALO3_DISC": os.path.join(main_data, "disc"),
        "HALO3_SHADER_PACK": os.path.join(main_data, "shaders", "halo3_shaders.pack"),
        "PORT_STUB_CONTINUE": "1",
        "HALO3_SKIP_INTRO": "1",
        "HALO3_AUDIO_BACKEND": "null",
        "HALO3_LIVE_SERVER": "off",
        "HALO3_PROFILE_NAME": "BotSim",
        "HALO3_CUSTOM_BOTS": "1",
        "HALO3_BOT_LOG": "1",
        "HALO3_BOT_SIM": "1",
        "HALO3_BOT_SIM_MAPS": str(map_id),
        "HALO3_BOT_SIM_ENGINE": str(args.engine),
        "HALO3_BOT_NAV_BAKE": "0" if args.check else "1",
        # Nothing is pressed before the level is done. It keeps controller 0 signed in: with no pad on, the lobby
        # waits for one for good (as in botsim.py).
        "HALO3_INPUT_SCRIPT": "900000:space",
    })
    if args.window:
        env.update({"HALO3_VULKAN": "1", "HALO3_WINDOW_MODE": "windowed", "HALO3_RESOLUTION": "960x540",
                    "HALO3_FPS": "60"})
    else:
        env.update({"HALO3_VULKAN": "0", "HALO3_HEADLESS": "1", "HALO3_FAST_SIM": "1"})
    log_path = os.path.join(out_dir, "map%d.log" % map_id)
    want = b"botsim MS " if args.check else b"botsim BAKE"
    started = time.time()
    with open(log_path, "wb") as log:
        proc = subprocess.Popen([args.exe], cwd=install_dir, env=env, stdin=subprocess.DEVNULL, stdout=log,
                                stderr=subprocess.STDOUT, creationflags=0x08000000)
    result, line = "time limit", ""
    try:
        while time.time() - started < args.seconds:
            if proc.poll() is not None:
                result = "game exited (%s)" % proc.returncode
                break
            with open(log_path, "rb") as f:
                data = f.read()
            i = data.find(want)
            if i >= 0:
                j = data.find(b"\n", i)
                if j > 0:
                    result = "done"
                    line = data[i:j].decode("latin-1").strip()
                    break
            if time.time() - started > 45 and b"-> in game" not in data:
                result = "no match started"
                break
            time.sleep(0.5)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=20)
    with open(log_path, "rb") as f:
        text = f.read().decode("latin-1")
    extra = [l.strip() for l in text.splitlines() if l.startswith(("botsim PH", "botsim SV"))]
    print("map %d: %s after %.0f s  %s" % (map_id, result, time.time() - started, line), flush=True)
    for l in extra[-2:]:
        print("    " + l, flush=True)
    return result == "done"


def make_inl(bake_dir):
    files = sorted(glob.glob(os.path.join(bake_dir, "map*_t*.nav")))
    rows, arrays = [], []
    total = 0
    for path in files:
        m = re.match(r"map(\d+)_t([0-9a-f]{8})\.nav$", os.path.basename(path))
        if not m:
            continue
        data = open(path, "rb").read()
        if len(data) % 4:
            data += b"\0" * (4 - len(data) % 4)
        size = os.path.getsize(path)
        words = struct.unpack("<%dI" % (len(data) // 4), data)
        name = "k_bot_shipped_map%s_%s" % (m.group(1), m.group(2))
        body = []
        for k in range(0, len(words), 12):
            body.append("    " + ",".join("0x%x" % w for w in words[k:k + 12]) + ",")
        arrays.append("static const unsigned int %s[%d] = {\n%s\n};\n" % (name, len(words), "\n".join(body)))
        rows.append("    {%s, 0x%sul, %du, %s}," % (m.group(1), m.group(2), size, name))
        total += size
    with open(INL, "w", newline="\n") as f:
        f.write("// The bots' maps shipped with the game. Made by port/tools/botsim/navbake.py; do not edit by hand.\n")
        f.write("// %d maps, %d bytes. Each: map file header, waypoints, special links (see bot_map_shipped_fill).\n"
                % (len(rows), total))
        if not rows:
            f.write("static const s_bot_shipped_map k_bot_shipped_maps[1] = {{0, 0, 0, 0}};\n")
            f.write("static const int k_bot_shipped_map_count = 0;\n")
        else:
            f.write("\n".join(arrays))
            f.write("static const s_bot_shipped_map k_bot_shipped_maps[] = {\n%s\n};\n" % "\n".join(rows))
            f.write("static const int k_bot_shipped_map_count = %d;\n" % len(rows))
    print("wrote %s: %d maps, %d bytes" % (INL, len(rows), total))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", default="", help="game executable built with this source")
    ap.add_argument("--maps", default="", help="map ids, e.g. 30,320 (default: all %d)" % len(ALL_MAPS))
    ap.add_argument("--engine", type=int, default=2, help="game type number (2 Slayer, 1 CTF, 3 Oddball, 4 KotH, ...)")
    ap.add_argument("--seconds", type=int, default=300, help="longest one level may take")
    ap.add_argument("--window", action="store_true", help="run in a window instead of headless")
    ap.add_argument("--check", action="store_true",
                    help="no bake: start each level and report where the bots' map came from (shipped or not)")
    ap.add_argument("--make-inl", action="store_true", help="only write the .inl from the bake files there are")
    args = ap.parse_args()

    bake_dir = os.path.join(paths.sim_data(), "bot_nav_bake")
    if args.make_inl:
        make_inl(bake_dir)
        return
    if not args.exe:
        sys.exit("--exe is needed")
    if game_running():
        sys.exit("a copy of the game is running already; not starting another")
    maps = [int(m) for m in args.maps.split(",")] if args.maps else ALL_MAPS
    out_dir = os.path.join(paths.runs(), "navbake" + ("_check" if args.check else ""))
    os.makedirs(out_dir, exist_ok=True)

    maps_dir = os.path.join(paths.sim_data(), "bot_maps")
    aside = maps_dir + ".navbake_aside"
    if os.path.isdir(maps_dir):
        if os.path.exists(aside):
            sys.exit("%s is there from an earlier run; put it back first" % aside)
        os.rename(maps_dir, aside)
    try:
        failed = []
        for map_id in maps:
            if not bake_one(args, map_id, out_dir):
                failed.append(map_id)
            if os.path.isdir(maps_dir):
                shutil.rmtree(maps_dir)
    finally:
        if os.path.isdir(aside):
            if os.path.isdir(maps_dir):
                shutil.rmtree(maps_dir)
            os.rename(aside, maps_dir)
    if failed:
        print("failed: %s" % ",".join(str(m) for m in failed))
    if not args.check:
        make_inl(bake_dir)


if __name__ == "__main__":
    main()
