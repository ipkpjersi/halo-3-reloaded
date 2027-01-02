"""Metal runner unit tests and an opt-in cold start on a prepared Mac."""
import contextlib
import io
import os
import re
from pathlib import Path
import subprocess
import tempfile
import time
import unittest
from unittest.mock import patch

import metal_test as runner


START = "metal: up on Apple M4 (Metal 3.0), Xenos shader pack (version 3, ABI 5) 12 translated shaders\n"


class MetalTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        base = Path(tmp.name)
        self.test = base / "test data"
        self.installed = base / "installed"
        self.installed.mkdir()
        self.disc = base / "disc path"
        for p in (self.disc / "default.xex", self.disc / "maps/mainmenu.map"):
            p.parent.mkdir(parents=True, exist_ok=True)
            p.touch()
        (self.installed / "disc-path").write_text(str(self.disc), encoding="utf-8")
        for change in (patch.object(runner, "TEST", self.test), patch.object(runner, "INSTALLED", self.installed),
                       patch.dict(os.environ, {"HALO3_DATA": str(self.installed), "HALO3_RENDERER": "vulkan",
                                               "HALO3_SHADER_PACK_METAL": "other", "CLEAN": "1"}, clear=True)):
            change.start()
            self.addCleanup(change.stop)

    @patch("metal_test.shutil.which", return_value="mock")
    @patch("metal_test.subprocess.run")
    def test_prepare_never_launches(self, execute, _which):
        env = runner.environment()
        self.assertEqual(Path(env["HALO3_DATA"]), self.test / "data")
        self.assertEqual(env["HALO3_RENDERER_FALLBACK"], "0")
        self.assertFalse({"HALO3_RENDERER", "HALO3_SHADER_PACK_METAL", "CLEAN"} & env.keys())
        with contextlib.redirect_stdout(io.StringIO()):
            runner.prepare(env, None)
            commands = [c.args[0] for c in execute.call_args_list]
            self.assertEqual(commands[1:], [
                ["bash", runner.HERE / "build.sh", "--check-metal", "1"],
                ["bash", runner.HERE / "build.sh", "--arm64-metal", "1"],
                ["bash", runner.HERE / "setup.sh", "--arm64-metal", self.disc.resolve()]])
            # Let both preflight calls succeed, then simulate the game build failing.
            execute.side_effect = [None, None, subprocess.CalledProcessError(1, "build")]
            with self.assertRaises(subprocess.CalledProcessError):
                runner.prepare(env, None)
            with self.assertRaises(ValueError):
                runner.run(env)

    def test_precompiled_library_follows_the_exact_shader_archive(self):
        shaders = self.test / "data/shaders"
        shaders.mkdir(parents=True)
        archive = shaders / "halo3_xenos.msl.pack"
        archive.write_bytes(b"first")
        (shaders / "halo3_shaders_metal.pack").touch()
        (self.test / "cache").mkdir()
        env = runner.environment()
        self.assertNotIn("HALO3_METAL_PRECOMPILED", env)
        self.assertNotIn("HALO3_METAL_SEED", env)
        self.assertEqual(env["HALO3_METAL_ASYNC_PIPELINES"], "0")
        self.assertEqual(env["HALO3_METAL_EARLY_SUBMIT"], "1")
        self.assertEqual(env["HALO3_METAL_PIPELINE_THREADS"], "1")
        def compile_shaders(cmd, **kwargs):
            self.assertEqual(cmd[cmd.index("-j") + 1], "1")
            Path(cmd[cmd.index("--msl-archive") + 1]).write_bytes(b"first")
            out = Path(cmd[cmd.index("--library-dir") + 1])
            out.mkdir()
            (out / "000000.metallib").write_bytes(b"compiled")
        with patch("metal_test.subprocess.run", side_effect=compile_shaders):
            runner.precompile(env)
            self.assertEqual(runner.environment()["HALO3_METAL_SEED"], "1")
            library = Path(runner.environment()["HALO3_METAL_PRECOMPILED"])
            self.assertEqual((library / "000000.metallib").read_bytes(), b"compiled")
            archive.write_bytes(b"second")
            self.assertNotIn("HALO3_METAL_SEED", runner.environment())
            self.assertNotIn("HALO3_METAL_PRECOMPILED", runner.environment())
            with self.assertRaises(ValueError):
                runner.precompile(env)
            self.assertNotIn("HALO3_METAL_PRECOMPILED", runner.environment())

    @patch("metal_test.sys.platform", "darwin")
    @patch("metal_test.platform.machine", return_value="arm64")
    @patch("metal_test.sys.argv", ["metal_test.py", "precompile"])
    @patch("metal_test.precompile")
    @patch("metal_test.run")
    def test_precompile_cli_never_launches(self, launch, prepare_library, _arch):
        runner.main()
        launch.assert_not_called()
        prepare_library.assert_called_once()

    def test_frame_evidence(self):
        log = self.test.with_suffix(".log")
        frames = self.test.with_suffix(".csv")
        frames.write_text("frame,presented\n1,1\n2,-1\n3,0\n", encoding="utf-8")
        for text in ("", START.replace("ABI 5", "ABI 6"), START.replace("metal:", "vulkan:"),
                     START + "metal: frame 15 failed: error", START + "vulkan: up on another device"):
            log.write_text(text, encoding="utf-8")
            with self.assertRaises(ValueError):
                runner.verify(log, frames)
        log.write_text(START, encoding="utf-8")
        self.assertEqual(runner.verify(log, frames), 1)
        frames.write_text("frame,presented\n1,0\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            runner.verify(log, frames)


@unittest.skipUnless(os.environ.get("HALO3_TEST_MENU_STARTUP") == "1", "requires metal_test.py prepare")
class MetalMenuStartupTest(unittest.TestCase):
    def test_cold_menu_draws(self):
        # Force new shader compilations without clearing the system or player caches.
        env = runner.environment()
        for name in ("HALO3_SKIP_INTRO", "HALO3_METAL_PRECOMPILED", "HALO3_METAL_SEED"):
            env.pop(name, None)
        env["HALO3_DISC"] = (runner.TEST / "disc-path").read_text().strip()
        with tempfile.TemporaryDirectory(dir=runner.TEST) as tmp:
            log = Path(tmp) / "game.log"
            env.update(HALO3_METAL_CACHE_DIR=tmp, HALO3_METAL_SHADER_SALT=Path(tmp).name,
                       HALO3_WINDOW="0", HALO3_HEADLESS="1", HALO3_VULKAN="1", HALO3_FPS="60",
                       HALO3_AUDIO_BACKEND="null", HALO3_FRAME_STATS="30", HALO3_BINK_TRACE="1",
                       HALO3_INPUT_SCRIPT="6000:space:200")
            # The first group after the movie may contain only its last swap.
            pattern = r"pipeline creations and waits on the draw thread: (\d+) \(([\d.]+) ms,"
            with log.open("wb") as out, subprocess.Popen(
                    ["bash", runner.HERE / "run.sh", "--arm64-metal"], cwd=runner.ROOT, env=env,
                    stdout=out, stderr=subprocess.STDOUT) as game:
                try:
                    deadline = time.monotonic() + 45
                    while time.monotonic() < deadline:
                        text = log.read_text(errors="replace")
                        groups = re.findall(pattern, text.partition("bink: close")[2])
                        if len(groups) >= 2 or game.poll() is not None:
                            break
                        time.sleep(0.1)
                    self.assertIn("metal: up on ", text, text[-1000:])
                    self.assertGreaterEqual(len(groups), 2, text[-1000:])
                    self.assertGreater(sum(int(n) for n, _ in groups[:2]), 0, "no menu pipelines")
                    self.assertLess(sum(float(ms) for _, ms in groups[:2]), 500, "menu blocked on compilation")
                finally:
                    if game.poll() is None:
                        game.terminate()


if __name__ == "__main__":
    unittest.main()
