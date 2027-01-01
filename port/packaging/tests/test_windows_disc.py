"""Exercise Windows setup, discovery and repair without starting Halo 3."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(os.name == "nt" and shutil.which("gcc"), "Windows with MinGW required")
class DiscLocation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.driver = Path(tmp.name) / "test.exe"
        subprocess.run(["gcc", "-std=gnu11", "-municode", "-DHALO3_RELEASE_BUILD", "-Wall", "-Wextra",
                        str(Path(__file__).with_name("launcher_disc_windows.c")), "-o", str(cls.driver),
                        "-lgdi32", "-lshell32", "-lcomdlg32", "-lole32", "-ladvapi32", "-lwinhttp", "-lbcrypt"], check=True)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.root = self.base / "Test install"
        self.user = self.base / "Local" / "halo3"
        self.disc = self.root / "data" / "disc"
        (self.root / "bin").mkdir(parents=True)
        self.user.mkdir(parents=True)
        for tool in ("test.exe", "bin/xiso.exe", "bin/xex2pe.exe", "bin/shaderpack.exe"):
            os.link(self.driver, self.root / tool)
        (self.root / "source").touch()
        self.env = {k: v for k, v in os.environ.items()
                    if not k.startswith(("HALO3_", "RECOMPLAUNCHER", "TEST_"))}
        self.env.update(HALO3_XENOS_ABI="5", LOCALAPPDATA=str(self.user.parent), APPDATA=str(self.base / "Roaming"))

    def check(self, expected, *flags, **options):
        env = dict(self.env, TEST_DISC_ROOT=str(expected), **options)
        subprocess.run([str(self.root / "test.exe"), *flags], cwd=self.root, env=env, check=True, timeout=15)

    def extract(self, expected, *flags, **options):
        self.check(expected, "--iso", "source", *flags, TEST_SETUP="1", **options)

    def test_graphics_exit_messages_and_recovery(self):
        os.link(self.driver, self.root / "bin/halo3.exe")
        self.extract(self.disc)
        saved = self.user / "last-failed-halo3.log"
        for code, message in [(88, "could not start graphics"), (89, "device stopped responding"),
                              (6, "during startup"), (0, "")]:
            result = subprocess.run([str(self.root / "test.exe"), "--play"], cwd=self.root,
                                    env=dict(self.env, TEST_DISC_ROOT=str(self.disc), TEST_GAME_EXIT=str(code)),
                                    capture_output=True, text=True, timeout=15)
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertIn(message, result.stdout)
            self.assertEqual(saved.read_text(), f"fixture graphics result {code or 6}")

    def test_no_game_during_an_update(self):
        import ctypes
        os.link(self.driver, self.root / "bin/halo3.exe")
        self.extract(self.disc)
        saved = self.user / "last-failed-halo3.log"

        def play():
            return subprocess.run([str(self.root / "test.exe"), "--play"], cwd=self.root, capture_output=True, text=True,
                                  env=dict(self.env, TEST_DISC_ROOT=str(self.disc), TEST_GAME_EXIT="1"), timeout=15)

        mark = self.root / ".halo3-update.unfinished"  # and no list of files that would show they are all right
        mark.touch()
        self.assertIn("update stopped halfway", play().stdout)
        self.assertFalse(saved.exists())  # the game never ran
        mark.unlink()
        lock = self.root / ".halo3-update.lock"
        create = ctypes.windll.kernel32.CreateFileW
        create.restype = ctypes.c_void_p
        held = create(str(lock), 0xC0000000, 0, None, 4, 0, None)
        self.assertNotEqual(held, ctypes.c_void_p(-1).value)
        try:
            self.assertIn("launcher is updating", play().stdout)
            self.assertFalse(saved.exists())
        finally:
            ctypes.windll.kernel32.CloseHandle(ctypes.c_void_p(held))
        # The file alone, left by a power cut, blocks nothing.
        self.assertTrue(lock.exists())
        self.assertNotIn("updat", play().stdout)
        self.assertTrue(saved.exists())

    def test_prepare_reuses_existing_dlc(self):
        disc = self.user / "disc"
        (disc / "maps").mkdir(parents=True)
        for name in ("default.xex", "maps/mainmenu.map", "maps/005_intro.map"):
            (disc / name).write_bytes(b"disc")
        dlc = self.base / "Old DLC"
        maps = dlc / "odst_mythic"
        maps.mkdir(parents=True)
        for name in ("midship.map", "armory.map", "sandbox.map"):
            (maps / name).write_bytes(b"keep")
        self.check(disc, "--prepare", "--disc", str(disc), "--dlc", str(dlc), TEST_SETUP="1")
        self.assertEqual((self.user / "shaders/dlc.txt").read_text().strip(), "1")
        self.assertEqual((maps / "midship.map").read_bytes(), b"keep")
        self.assertFalse((self.user / "launcher-dlc").exists())

    def test_prepare_upgrades_disc_two_menu_once(self):
        os.link(self.driver, self.root / "bin/extract-odst-dlc.exe")
        disc = self.user / "disc"
        (disc / "maps").mkdir(parents=True)
        for name in ("default.xex", "maps/mainmenu.map", "maps/005_intro.map"):
            (disc / name).write_bytes(b"disc")
        args = ("--prepare", "--disc", str(disc), "--odst-dlc", "source")
        menu = self.user / "launcher-dlc/odst_mythic/mythic_menu.map"
        self.check(disc, *args, TEST_SETUP="1")
        menu.unlink()  # Same source stamp as a pre-menu installation.
        self.check(disc, *args, TEST_SETUP="1")
        self.assertEqual(menu.read_bytes(), b"menu")
        self.assertEqual((disc / "maps/mainmenu.map").read_bytes(), b"disc")
        (self.root / "bin/extract-odst-dlc.exe").unlink()
        self.check(disc, *args, TEST_SETUP="1")

    def test_partial_helper_diagnostic(self):
        self.extract(self.disc, TEST_PARTIAL="1")

    def test_compatible_shader_retry(self):
        os.link(self.driver, self.root / "bin/halo3.exe")
        self.extract(self.disc)
        self.check(self.disc, "--play", TEST_ABI="6", TEST_BAD_SHADER="1")
        self.check(self.disc, "--play", TEST_ABI="6")
        pack = self.user / "shaders/halo3_shaders.pack"
        stamp = pack.stat().st_mtime_ns
        self.check(self.disc, "--play", TEST_ABI="6")
        self.assertEqual(pack.stat().st_mtime_ns, stamp)
        self.check(self.disc, "--play", TEST_ABI="5")

    def renderer_install(self):
        os.link(self.driver, self.root / "bin/halo3.exe")
        (self.root / "bin/dxc").mkdir()
        (self.root / "bin/dxc/dxc.exe").touch()
        self.extract(self.disc)
        return self.user / "shaders"

    def test_renderer_switch(self):
        shaders = self.renderer_install()
        config = self.user / "halo3.ini"
        config.write_text("[display]\nrenderer = d3d11\n[other]\nrenderer=auto\n", encoding="utf-8-sig")
        self.check(self.disc, "--play", "--config", str(config), TEST_RENDERER="d3d11", TEST_DXBC="1",
                   TEST_MANAGED_RENDERER="1")
        stamp = (shaders / "halo3_shaders_dxbc.pack").stat().st_mtime_ns
        self.check(self.disc, "--play", "--config", str(config), "--renderer", "d3d12",
                   TEST_RENDERER="d3d12", TEST_DXIL="1", TEST_DXBC="1", TEST_OVERRIDE="1")
        self.assertEqual(stamp, (shaders / "halo3_shaders_dxbc.pack").stat().st_mtime_ns)

    def test_failed_dxil_is_retried_on_explicit_launch(self):
        shaders = self.renderer_install()
        config = self.user / "halo3.ini"
        config.write_text("[display]\nrenderer = d3d12\n")
        args = ("--play", "--config", str(config))
        self.check(self.disc, *args, TEST_RENDERER="d3d12", TEST_DX_FAIL="1")
        self.assertTrue((shaders / "dxil.txt").read_text().startswith("failed|"))
        self.check(self.disc, *args, TEST_RENDERER="d3d12", TEST_DXIL="1", TEST_MANAGED_RENDERER="1")
        self.assertTrue((shaders / "dxil.txt").read_text().startswith("ok|"))

    def test_repair_rejected_dxil_once(self):
        shaders = self.renderer_install()
        args = ("--play", "--renderer", "d3d12")
        self.check(self.disc, *args, TEST_RENDERER="d3d12", TEST_DXIL="1")
        pack = shaders / "halo3_shaders_dxil.pack"
        stamp = pack.stat().st_mtime_ns
        self.check(self.disc, *args, TEST_RENDERER="d3d12", TEST_DXIL="1", TEST_REPAIR_DXIL="1")
        self.assertGreater(pack.stat().st_mtime_ns, stamp)
        self.check(self.disc, *args, TEST_RENDERER="d3d12", TEST_REPAIR_DXIL="1", TEST_DX_FAIL="1")
        self.assertTrue((shaders / "dxil.txt").read_text().startswith("failed|"))

    def test_renderer_opengl(self):
        shaders = self.renderer_install()
        self.check(self.disc, "--play", "--renderer", "opengl", TEST_RENDERER="opengl", TEST_GLSL="1")
        self.assertTrue((shaders / "glsl.txt").read_text().startswith("ok|"))
        stamp = (shaders / "halo3_shaders_glsl.pack").stat().st_mtime_ns
        self.check(self.disc, "--play", "--renderer", "opengl", TEST_RENDERER="opengl", TEST_GLSL="1")
        self.assertEqual(stamp, (shaders / "halo3_shaders_glsl.pack").stat().st_mtime_ns)

    def test_renderer_d3d10(self):
        shaders = self.renderer_install()
        self.check(self.disc, "--play", "--renderer", "d3d10", TEST_RENDERER="d3d10", TEST_DX10="1")
        self.assertTrue((shaders / "dx10.txt").read_text().startswith("ok|"))
        stamp = (shaders / "halo3_shaders_dx10.pack").stat().st_mtime_ns
        self.check(self.disc, "--play", "--renderer", "d3d10", TEST_RENDERER="d3d10", TEST_DX10="1")
        self.assertEqual(stamp, (shaders / "halo3_shaders_dx10.pack").stat().st_mtime_ns)

    def test_renderer_auto_request(self):
        shaders = self.renderer_install()
        self.assertFalse((shaders / "halo3_shaders_dxbc.pack").exists())
        self.check(self.disc, "--play", TEST_RENDERER="auto", TEST_DXIL="1", TEST_DXBC="1")

    def test_failed_direct_pack_keeps_vulkan(self):
        shaders = self.renderer_install()
        self.check(self.disc, "--play", "--renderer", "d3d11", TEST_RENDERER="d3d11", TEST_DX_FAIL="1")
        self.assertTrue((shaders / "dxbc.txt").read_text().startswith("failed|"))
        self.check(self.disc, "--play", "--renderer", "d3d11", TEST_RENDERER="d3d11")

    def test_views_pack(self):
        self.env["HALO3_XENOS_ABI"] = "7"
        self.renderer_install()
        self.check(self.disc, "--play", TEST_ABI="7")

    def test_repair_clears_only_active_web_cache(self):
        def populate(root):
            web = root / "cache1/webcache"
            web.mkdir(parents=True)
            (web / "dir_001").write_bytes(b"index")
            (web / ("1" * 40)).write_bytes(b"playlist")
            (web.parent / "autosave").write_bytes(b"keep")
            return web

        installed = populate(self.user)
        portable = populate(self.disc.parent)
        with (installed / "dir_001").open("rb"):
            self.check(self.user, TEST_WEB_CACHE="-1")
        self.check(self.user, TEST_WEB_CACHE="1")
        self.assertFalse(installed.exists())
        self.assertTrue(portable.exists())
        self.assertEqual((installed.parent / "autosave").read_bytes(), b"keep")
        self.check(self.user, TEST_WEB_CACHE="0")
        (self.root / "portable.txt").touch()
        self.check(self.disc.parent, TEST_WEB_CACHE="1", TEST_CHANGED="1")
        self.assertFalse(portable.exists())
        self.assertEqual((portable.parent / "autosave").read_bytes(), b"keep")

    def test_repair_skips_linked_cache(self):
        outside = self.base / "Outside"
        (outside / "webcache").mkdir(parents=True)
        index = outside / "webcache/dir_001"
        index.write_bytes(b"keep")
        cache = self.user / "cache1"
        for link, target in ((cache, outside), (cache / "webcache", outside / "webcache")):
            link.parent.mkdir(exist_ok=True)
            subprocess.run(["cmd.exe", "/d", "/c", "mklink", "/J", str(link), str(target)],
                           check=True, stdout=subprocess.DEVNULL)
            self.check(self.user, TEST_WEB_CACHE="-1")
            self.assertEqual(index.read_bytes(), b"keep")
            link.rmdir()

    def test_installed(self):
        profile = self.user / "profiles" / "player"
        profile.parent.mkdir()
        profile.write_bytes(b"keep")
        self.extract(self.disc)
        self.assertFalse((self.user / "disc").exists())
        self.assertTrue((self.user / "default.pe").exists())
        self.assertFalse((self.disc.parent / "launcher.ini").exists())
        self.check(self.disc, "--play")
        # A different extraction must not displace the one chosen by setup.
        shutil.copytree(self.disc, self.user / "disc")
        self.disc.rename(self.disc.with_suffix(".bak"))
        index = self.user / "cache1/webcache/dir_001"
        index.parent.mkdir(parents=True)
        index.write_bytes(b"keep")
        self.check(self.disc, TEST_RECOVER="1")
        self.assertEqual(index.read_bytes(), b"keep")  # still waiting for the repair disc
        self.check(self.disc, "--play")
        self.assertEqual(profile.read_bytes(), b"keep")

    def test_existing_and_external(self):
        legacy = self.user / "disc"
        (legacy / "maps").mkdir(parents=True)
        (legacy / "maps/mainmenu.map").touch()
        (legacy / "default.xex").touch()
        (legacy / "keep").touch()
        self.check(legacy, TEST_SETUP="1")
        self.assertTrue((legacy / "keep").exists())
        self.assertFalse(self.disc.exists())
        self.check(legacy, "--play")
        legacy.rename(legacy.with_suffix(".bak"))
        self.check(legacy, TEST_RECOVER="1")
        shutil.copytree(legacy, self.disc)
        self.check(legacy)
        other = self.base / "External"
        shutil.copytree(legacy, other)
        self.check(other, "--disc", str(other / "maps"))
        self.check(other, HALO3_DISC=str(other))
        (self.user / "launcher.ini").write_text(f"disc_path={other}\n", encoding="utf-8")
        self.check(other)
        self.check(legacy, "--disc", str(legacy))

    def test_fallback(self):
        self.disc.parent.write_bytes(b"occupied")
        self.extract(self.user / "disc", TEST_FALLBACK="1")
        self.disc.parent.unlink()
        self.check(self.user / "disc", "--play")

    def test_conflict_and_failed_publish(self):
        self.disc.mkdir(parents=True)
        (self.disc / "unrelated").touch()
        self.extract(self.disc, TEST_FAIL="1")
        self.assertTrue((self.disc / "unrelated").exists())
        self.disc.rename(self.root / "unrelated")
        self.extract(self.disc)
        (self.disc / "keep").touch()
        # Prevent the executable data replacement after the new disc was staged.
        with (self.user / "default.pe").open("rb"):
            self.extract(self.disc, TEST_FAIL="1")
        self.assertTrue((self.disc / "keep").exists())
        self.assertFalse(self.disc.with_suffix(".bak").exists())
        self.assertFalse((self.disc.parent / ".halo3-disc.tmp").exists())
        self.check(self.disc, "--play")

    def test_marketplace_folder(self):
        for name, header in [("live", b"LIVE"), ("pirs", b"PIRS"), ("con-package", b"CON "), ("unknown", b"test")]:
            (self.root / name).write_bytes(header)
        self.check(self.disc, TEST_DLC_ROOT=str(self.user / "dlc"))
        custom = self.base / "Custom DLC"
        self.check(self.disc, "--dlc", str(custom), TEST_DLC_ROOT=str(custom))
        self.check(self.disc, RECOMPLAUNCHER_DATA=str(custom), TEST_DLC_ROOT=str(custom / "dlc"))
        (self.root / "portable.txt").touch()
        self.check(self.disc, TEST_DLC_ROOT=str(self.disc.parent / "dlc"))
        self.assertFalse(custom.exists())
        (custom / "odst_mythic").mkdir(parents=True)
        for name in ("midship.map", "armory.map", "sandbox.map"):
            (custom / "odst_mythic" / name).touch()
        self.check(self.disc, HALO3_DLC=str(custom), TEST_DLC_ROOT=str(custom), TEST_DISC_TWO="1")

    def test_marketplace_maps_rebuild_shaders(self):
        def package(identity, title=0x4D5307E6, kind=2):
            data = bytearray(0x600)
            data[:4] = b"LIVE"
            data[0x32C:0x340] = bytes([identity]) * 20
            data[0x344:0x348] = kind.to_bytes(4, "big")
            data[0x360:0x364] = title.to_bytes(4, "big")
            data[0x381:0x395] = bytes([identity]) * 20
            return bytes(data)

        shaders = self.renderer_install()
        pack, stamp, dlc = shaders / "halo3_shaders.pack", shaders / "packages.txt", self.user / "dlc"
        built = pack.stat().st_mtime_ns

        def play(rebuilds, **options):
            nonlocal built
            self.check(self.disc, "--play", "--renderer", "vulkan", TEST_RENDERER="vulkan", **options)
            before, built = built, pack.stat().st_mtime_ns
            self.assertEqual(built != before, rebuilds)

        play(False)
        dlc.mkdir(exist_ok=True)
        (dlc / "readme.txt").write_text("not a package")
        (dlc / "another game").write_bytes(package(1, title=0x4D530877))
        (dlc / "a save").write_bytes(package(2, kind=1))
        play(False)
        self.assertFalse(stamp.exists())
        (dlc / "first").write_bytes(package(3))
        # The game still starts when the shaders cannot be built, and the next Play tries again.
        play(False, TEST_BAD_SHADER="1")
        self.assertFalse(stamp.exists())
        play(True)
        self.assertTrue(stamp.read_text().startswith("1|"))
        play(False)
        (dlc / "first").rename(dlc / "renamed")
        play(False)
        console = self.user / "content/0000000000000000/4D5307E6/00000002"
        console.mkdir(parents=True)
        (console / "second").write_bytes(package(4))
        play(True)
        (dlc / "unpacked").mkdir()
        (dlc / "unpacked/lockout.map").write_bytes(b"map")
        play(True)
        self.assertTrue(stamp.read_text().startswith("3|"))
        # A setup that could not see the packages published its own pack.
        (self.user / "setup.hashes").write_bytes(bytes(16))
        play(True)
        play(False)
        for path in (dlc / "renamed", console / "second", dlc / "unpacked/lockout.map"):
            path.unlink()
        play(False)

    def test_overrides_and_portable(self):
        for name in ("HALO3_DATA", "RECOMPLAUNCHER_DATA"):
            custom = self.base / name
            self.extract(custom / "disc", **{name: str(custom)})
            self.check(custom / "disc", "--play", **{name: str(custom)})
        self.extract(self.base / "custom/disc", "--data", str(self.base / "custom"))
        self.assertFalse(self.disc.exists())
        (self.root / "portable.txt").touch()
        self.extract(self.disc)
        self.check(self.disc, "--play")
        self.assertTrue((self.disc.parent / "default.pe").exists())
        self.assertFalse((self.user / "default.pe").exists())


if __name__ == "__main__":
    unittest.main()
