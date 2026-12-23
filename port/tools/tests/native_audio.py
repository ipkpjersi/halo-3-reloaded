"""Small serial Win64 CPU fixtures. No game, worker thread, sound device or GPU."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

from cache_ownership import game_flags

TESTS = Path(__file__).resolve().parent
SDK = TESTS.parents[1] / "sdk"
ROOT = SDK.parents[1]


def run(*args, cwd):
    subprocess.run(args, cwd=cwd, timeout=45, check=True)


def default_voices(tmp):
    # Use the title's exact format/rate/pitch setup and population, one voice
    # at a time. No title callbacks, effects, output devices or asset data.
    tu = ROOT / "tu/blamlibxbox"
    manager = (tu / "sound_xaudio_xenon_source_manager.cpp").read_text(encoding="utf-8")
    sound = (tu / "sound_manager.cpp").read_text(encoding="utf-8")
    channels = re.search(r"channel_counts\[5\] = (\{[^}]+\})", manager)[1]
    counts = re.search(r"s_sound_preferences g_sound_preferences = \{ (\{[^}]+\})", sound)[1]
    setup = manager[manager.index("init.Format.SampleType ="):manager.index("init.pEffectChain =")]
    pitch = re.search(r"init.MaxPitchShift = [^;]+;", manager)[0]
    (tmp / "voice_defaults.inl").write_text(
        f"static const unsigned default_counts[5] = {counts};\n"
        f"static const unsigned default_channels[5] = {channels};\n"
        "static void default_format(XAUDIOSOURCEVOICEINIT &init, unsigned char channel_count) {\n"
        + setup + pitch + "\n}\n", encoding="utf-8")


def audio_test(tmp, build):
    # Keep the voice implementation including error unwind and the actual decoder.
    # Skip only device/thread initialization. The fixture calls render_source directly.
    default_voices(tmp)
    src = (SDK / "audio/xaudio_engine.cpp").read_text(encoding="utf-8")
    start = src.index("void ensure_initialized()\n{")
    end = src.index("\n}", start) + 2
    (tmp / "voice.inl").write_text(src[:start] + "void ensure_initialized() {}" + src[end:], encoding="utf-8")
    rsp = tmp / "sdk.rsp"
    rsp.write_text(game_flags(build, "xaudio_engine.cpp"), encoding="utf-8")
    run("clang++", "@" + str(rsp), "-g0", "-O1", "-ffunction-sections", "-fdata-sections",
        "-I", tmp, "-I", SDK / "audio", "-c", TESTS / "native_audio.cpp", "-o", tmp / "voice.obj", cwd=build)
    for src in [SDK / "audio/xma_decoder.c", SDK / "audio/audio_buffers.c"]:
        extra = ["-Dcalloc=fixture_calloc", "-Dfree=fixture_free"] if src.name == "audio_buffers.c" else []
        run("clang", "-Wall", "-Wextra", "-Werror", "-include", SDK / "runtime/port_abi.h", "-O1",
            *extra, "-c", src, "-o", src.stem + ".obj", cwd=tmp)
    run("clang++", "-fuse-ld=lld", "voice.obj", "xma_decoder.obj", "audio_buffers.obj",
        "-Wl,/defaultlib:legacy_stdio_definitions.lib",
        "-Wl,/opt:ref,/threads:1", "-o", "audio_test.exe", cwd=tmp)
    run(tmp / "audio_test.exe", cwd=tmp)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="configured Win64 Ninja directory")
    with tempfile.TemporaryDirectory(prefix="native-audio-") as directory:
        audio_test(Path(directory), parser.parse_args().build.resolve())
