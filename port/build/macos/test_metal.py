"""Exercise the Metal test runner without a Mac SDK, a disc or a GPU."""
import contextlib
import io
import os
from pathlib import Path
import subprocess
import tempfile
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


if __name__ == "__main__":
    unittest.main()
