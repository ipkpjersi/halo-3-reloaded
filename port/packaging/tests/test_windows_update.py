"""Updates a test install from a release on loopback, and breaks it in every way that must leave the old copy alone."""
import contextlib
import ctypes
import hashlib
import http.server
import io
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import threading
import time
import unittest
import zipfile

import windows_updater

ZIP, SETUP = "Halo3-Windows-Portable.zip", "Halo3-Setup.exe"
OLD, NEW = "v1.2.3", "v1.3.0"


def program_files(version):
    names = ["Halo3.exe", "SHADER_ABI", "bin/halo3.exe", "bin/xiso.exe", "bin/xex2pe.exe", "bin/shaderpack.exe",
             "bin/extract-odst-dlc.exe", "bin/dxc/dxc.exe"]
    files = {name: (name + " " + version + " ").encode() * 3000 for name in names}
    files["bin/random.bin"] = os.urandom(300000)
    files["VERSION"] = (version + "\n").encode()
    files["bin/update.ps1"] = windows_updater.PLACEHOLDER.read_bytes()
    files["bin/files.sha256"] = ("".join(
        f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items()) + "END\n").encode()
    return files


def pack(files, prefix="", method=zipfile.ZIP_DEFLATED, level=9):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", method, compresslevel=level) as archive:
        archive.writestr(prefix + "portable.txt", b"portable")
        for name, data in files.items():
            archive.writestr(prefix + name, data)
        archive.writestr(prefix + "README.txt", b"not installed")
        archive.writestr(prefix + "data/halo3.ini", b"never installed")
    return out.getvalue()


class Server(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        s = self.server
        s.requests.append(self.path)
        name = self.path.rsplit("/", 1)[-1]
        if self.path == "/release":
            sizes = {n: s.stated.get(n, len(b)) for n, b in s.assets.items()}
            url = f"http://127.0.0.1:{s.server_port}/go/"
            body = json.dumps(dict(tag_name=s.tag, draft=False, prerelease=False, body=s.notes, assets=[
                dict(name=n, size=size, browser_download_url=url + n) for n, size in sizes.items()])).encode()
        elif self.path.startswith("/go/"):  # as GitHub does: the address forwards to where the file is
            self.send_response(302)
            self.send_header("Location", "/file/" + name)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        elif name in s.assets:
            body = s.assets[name]
        else:
            self.send_error(404)
            return
        self.send_response(200)
        if not (s.no_length and name == ZIP):
            self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if s.cut and name == ZIP:
            self.wfile.write(body[:len(body) // 2])
            self.wfile.flush()
            if s.cut == "stall":
                s.release.wait(20)
            return
        self.wfile.write(body)

    def log_message(self, *args):
        pass

    def handle(self):
        try:
            super().handle()
        except ConnectionError:
            pass


@unittest.skipUnless(windows_updater.CAN_BUILD, "Windows with MinGW required")
class WindowsUpdate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.updater = windows_updater.build(tmp.name)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "My Halo é"
        (self.root / "bin").mkdir(parents=True)
        self.old, self.new = program_files(OLD), program_files(NEW)
        for name, data in self.old.items():
            path = self.root / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(data)
        (self.root / "portable.txt").touch()
        (self.root / "bin/mine.txt").write_bytes(b"a player's own file")
        (self.root / "data").mkdir()
        (self.root / "data/halo3.ini").write_bytes(b"settings")
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Server)
        self.server.daemon_threads = True
        self.server.tag, self.server.notes, self.server.requests = NEW, "- one\n- two", []
        self.server.stated = {}
        self.server.cut, self.server.no_length, self.server.release = None, False, threading.Event()
        self.publish(pack(self.new))
        threading.Thread(target=self.server.serve_forever, args=(0.05,), daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.addCleanup(self.server.release.set)
        self.before = self.snapshot()

    def publish(self, blob, name=ZIP):
        self.server.assets = {name: blob, name + ".sha256": (hashlib.sha256(blob).hexdigest() + "  " + name + "\n").encode()}

    def snapshot(self):
        return {str(p.relative_to(self.root)).replace("\\", "/"): p.read_bytes() for p in self.root.rglob("*") if p.is_file()}

    def run_updater(self, *extra, version=OLD, api=None, **options):
        env = {k: v for k, v in os.environ.items() if not k.startswith(("HALO3_", "RECOMPLAUNCHER"))}
        env["HALO3_UPDATE_API_URL"] = api or f"http://127.0.0.1:{self.server.server_port}/release"
        env.update(options)
        done = subprocess.run([str(self.updater), "-InstallDir", str(self.root), "-CurrentVersion", version, *extra],
                              env=env, timeout=60, capture_output=True)
        return done.returncode, done.stdout.decode("utf-8")

    def blocked(self):
        done = subprocess.run([str(self.updater), "-InstallDir", str(self.root), "-Blocked"], timeout=20, capture_output=True)
        self.assertEqual(done.returncode, 1 if done.stdout else 0)
        return done.stdout.decode()

    def refused(self, issue, code=12, *extra, **options):
        got, said = self.run_updater("-Report", "-Force", *extra, **options)
        self.assertEqual(got, code, said)
        if issue:
            self.assertIn("ISSUE " + issue, said)
        self.assertEqual(self.snapshot(), self.before)
        self.assertFalse(list(self.root.glob(".halo3-update*")))
        self.assertNotIn("BLOCKED", said)  # the old copy is whole, and can be played
        return said

    def updated(self, said=""):
        now = self.snapshot()
        for name, data in self.new.items():
            self.assertEqual(now.pop(name), data, name)
        self.assertEqual(now.pop("bin/mine.txt"), b"a player's own file")
        self.assertEqual(now.pop("data/halo3.ini"), b"settings")
        self.assertFalse(list(self.root.glob(".halo3-update*")))
        return now

    def test_update(self):
        code, said = self.run_updater("-Report", "-Force", "-CheckOnly")
        self.assertEqual((code, said.replace("\r\n", "\n")), (20, f"LATEST {NEW}\nNOTES \u2022 one\n\u2022 two\n"))
        self.assertEqual(self.snapshot(), self.before)
        code, said = self.run_updater("-Report", "-Force")
        self.assertEqual(code, 10, said)
        steps = [said.index(s) for s in ("LATEST", "PROGRESS 0 Downloading", "PROGRESS 90", "PROGRESS 92", "INSTALLING", "PROGRESS 96")]
        self.assertEqual(steps, sorted(steps))
        left = self.updated()
        self.assertEqual(left, {"portable.txt": b"", "Halo3.exe.old": self.old["Halo3.exe"]})
        # The copy is current now, and the next release replaces it again.
        self.assertEqual(self.run_updater("-Report", version=NEW)[0], 0)
        self.new = program_files("v1.4.0")
        self.server.tag = "v1.4.0"
        self.publish(pack(self.new))
        self.assertEqual(self.run_updater("-Report", version=NEW)[0], 10)
        self.updated()

    def test_quiet_update(self):
        code, said = self.run_updater()
        self.assertEqual((code, said), (10, ""))
        self.updated()

    def test_package_shapes(self):
        for kind in (dict(prefix="Halo3-Windows-Portable/"), dict(prefix="Halo3-Windows/", level=1),
                     dict(method=zipfile.ZIP_STORED)):
            with self.subTest(**kind):
                (self.root / "VERSION").write_bytes(self.old["VERSION"])
                self.publish(pack(self.new, **kind))
                self.assertEqual(self.run_updater("-Report")[0], 10)
                self.updated()

    def test_no_length(self):
        self.server.no_length = True
        self.assertEqual(self.run_updater("-Report")[0], 10)
        self.updated()

    def test_not_portable_stays_so(self):
        (self.root / "portable.txt").unlink()
        self.assertEqual(self.run_updater("-Report")[0], 10)
        self.assertNotIn("portable.txt", self.updated())

    def test_running_launcher(self):
        # The player's launcher is running while it is replaced.
        shutil.copyfile(self.updater, self.root / "Halo3.exe")
        updater, self.updater = self.updater, self.root / "Halo3.exe"
        code, said = self.run_updater("-Report")
        self.assertEqual(code, 10, said)
        self.assertEqual((self.root / "Halo3.exe.old").read_bytes(), updater.read_bytes())
        self.updated()

    def test_no_swap_in_one_step(self):
        # As on a drive or a Windows that refuses it: the update then does it in two.
        code, said = self.run_updater("-Report", TEST_FAIL_MOVE="1")
        self.assertEqual(code, 10, said)
        self.assertEqual((self.root / "Halo3.exe.old").read_bytes(), self.old["Halo3.exe"])
        self.updated()

    def test_offline(self):
        dead = "http://127.0.0.1:1/release"
        started = time.monotonic()
        self.assertEqual(self.run_updater("-Report", api=dead), (11, "ISSUE feed\n"))
        self.assertEqual(self.run_updater(api=dead), (0, ""))  # and the game may start
        self.assertEqual(self.run_updater("-Report", api="http://no-such-host.invalid/release")[0], 11)
        self.assertLess(time.monotonic() - started, 12)
        self.assertEqual(self.snapshot(), self.before)

    def test_silent_server(self):
        with socket.create_server(("127.0.0.1", 0)) as deaf:
            started = time.monotonic()
            code = self.run_updater("-Report", api=f"http://127.0.0.1:{deaf.getsockname()[1]}/release")[0]
            self.assertEqual(code, 11)
            self.assertLess(time.monotonic() - started, 5)

    def test_download_breaks_off(self):
        self.server.cut = "close"
        self.refused("download")
        self.assertEqual(self.run_updater()[0], 0)  # the game then starts as it is
        self.server.no_length = True                # nothing says how much is missing but the checksum
        self.refused("checksum")
        self.server.cut, self.server.no_length = None, False
        self.assertEqual(self.run_updater("-Report")[0], 10)
        self.updated()

    def test_cancel_stalled_download(self):
        self.server.cut = "stall"
        started = time.monotonic()
        said = self.refused(None, 14, "-CancelAt", "PROGRESS")
        self.assertNotIn("INSTALLING", said)
        self.assertLess(time.monotonic() - started, 5)

    def test_missing_or_wrong_files(self):
        good = dict(self.server.assets)
        self.server.assets = {**good, ZIP + ".sha256": b"0" * 64}
        self.refused("checksum")
        self.server.assets = {**good, ZIP + ".sha256": b"<html>error</html>"}
        self.refused("checksum")
        self.server.assets = {ZIP: good[ZIP]}
        self.refused("package")
        self.server.assets = {}
        self.refused("package")

    def test_bad_packages(self):
        self.publish(b"not a zip")
        self.refused("unpack")
        blob = pack(self.new)
        self.publish(blob[:len(blob) // 2])
        self.refused("unpack")
        for at in (200, len(blob) // 3, len(blob) // 2):
            self.publish(blob[:at] + bytes([blob[at] ^ 0x55]) + blob[at + 1:])
            self.refused("")
        self.publish(pack({**self.new, "bin/../../escaped.exe": b"x"}))
        self.refused("unpack")
        self.assertFalse((self.root.parent / "escaped.exe").exists())
        self.publish(pack({**self.new, "bin/halo3.exe": b"changed"}))
        self.refused("verify")
        self.publish(pack({k: v for k, v in self.new.items() if k != "bin/files.sha256"}))
        self.refused("verify")
        self.publish(pack(program_files("v1.2.9")))
        self.refused("version")

    @contextlib.contextmanager
    def held(self, name, access, share, how):
        create = ctypes.windll.kernel32.CreateFileW
        create.restype = ctypes.c_void_p
        handle = create(str(self.root / name), access, share, None, how, 0, None)
        self.assertNotEqual(handle, ctypes.c_void_p(-1).value)
        try:
            yield
        finally:
            ctypes.windll.kernel32.CloseHandle(ctypes.c_void_p(handle))

    def test_file_in_use(self):
        for name in ("bin/halo3.exe", "SHADER_ABI", "VERSION"):
            with self.subTest(name), self.held(name, 0x80000000, 1, 3):  # shared for reading only
                self.refused("replace")
        self.assertEqual(self.run_updater("-Report")[0], 10)
        self.updated()

    def test_installed_copy(self):
        (self.root / "portable.txt").unlink()
        (self.root / "Uninstall.exe").write_bytes(b"old uninstaller")
        self.before = self.snapshot()
        setup = self.updater.read_bytes()
        self.server.assets = {**self.server.assets, SETUP: setup,
                              SETUP + ".sha256": hashlib.sha256(setup).hexdigest().encode()}
        self.refused("installer")  # it finds no files to install, and fails after everything was moved aside
        written = self.root.parent / "setup-files"
        for name, data in {**self.new, "Uninstall.exe": b"new uninstaller"}.items():
            (written / name).parent.mkdir(parents=True, exist_ok=True)
            (written / name).write_bytes(data)
        (written / "bin/halo3.exe").write_bytes(b"damaged")
        self.refused("verify")
        (written / "bin/halo3.exe").write_bytes(self.new["bin/halo3.exe"])
        self.server.requests.clear()
        code, said = self.run_updater("-Report")
        self.assertEqual(code, 10, said)
        self.assertNotIn("/file/" + ZIP, self.server.requests)
        self.assertEqual(self.updated(), {"Uninstall.exe": b"new uninstaller", "Halo3.exe.old": self.old["Halo3.exe"]})

    def test_changed_after_download(self):
        self.refused("checksum", 12, "-TamperAt", "PROGRESS 90")
        file, other = self.root.parent / "file", self.root.parent / "other"
        file.write_bytes(b"checked")
        other.write_bytes(b"swapped in")
        digest = hashlib.sha256(b"checked").hexdigest()
        hold = lambda want: subprocess.run([str(self.updater), "-Hold", str(file), want, str(other)], timeout=20).returncode
        self.assertEqual(hold("0" * 64), 1)
        # A virus scanner has it: for longer than is worth waiting, and then for a moment.
        with self.held(file, 0x80000000, 0, 3):
            self.assertEqual(hold(digest), 5)
        with self.held(file, 0x80000000, 0, 3):
            scan = subprocess.Popen([str(self.updater), "-Hold", str(file), digest, str(other)])
            time.sleep(1)
            self.assertIsNone(scan.poll())
        self.assertEqual(scan.wait(20), 0)
        self.assertEqual(file.read_bytes(), b"swapped in")  # only once it was let go

    def test_marker_and_cancel_in_unpacking(self):
        zipped = self.root.parent / "package.zip"
        zipped.write_bytes(pack(self.new))
        for cancelled in (0, 1):
            to = self.root.parent / f"stage{cancelled}"
            to.mkdir()
            code = subprocess.run([str(self.updater), "-Unpack", str(zipped), str(to), str(cancelled)], timeout=20).returncode
            self.assertEqual(code, cancelled)
            self.assertFalse((to / "portable.txt").exists())
            self.assertEqual(any(to.iterdir()), not cancelled)
        said = self.refused(None, 14, "-CancelAt", "PROGRESS 92")
        self.assertNotIn("INSTALLING", said)

    def test_scanner_holds_a_program_file(self):
        held = self.held("SHADER_ABI", 0x80000000, 1, 3)
        with held:
            env = dict(os.environ, HALO3_UPDATE_API_URL=f"http://127.0.0.1:{self.server.server_port}/release")
            run = subprocess.Popen([str(self.updater), "-InstallDir", str(self.root), "-CurrentVersion", OLD, "-Report"],
                                   env=env, stdout=subprocess.DEVNULL)
            for _ in range(100):
                if (self.root / "Halo3.exe.old").exists():
                    break
                time.sleep(0.05)
            time.sleep(0.5)
        self.assertEqual(run.wait(30), 10)
        self.updated()

    def test_folder_not_read_to_its_end(self):
        self.refused("unpack", TEST_FAIL_SCAN="mine.txt")

    def test_sizes(self):
        self.server.stated = {ZIP: len(self.server.assets[ZIP]) - 1}
        self.refused("download")
        self.server.no_length = True  # it does not say so, and just keeps coming
        self.refused("download")
        self.server.stated = {ZIP: 0}  # not stated at all: the general limit holds
        self.publish(pack({**self.new, "bin/zeros.bin": bytes(80 << 20)}))  # a few kB that would fill the disk
        self.refused("unpack")
        blob = bytearray(pack(self.new))
        entry = blob.index(b"PK\x01\x02")
        blob[entry + 24:entry + 28] = b"\xff" * 4  # the first file says that it is 4 GB
        self.publish(bytes(blob).replace(b"portable.txt", b"SHADER_ABI\0\0"))  # and that it is one of ours
        self.refused("unpack")
        self.publish(pack(self.new))
        self.assertEqual(self.run_updater("-Report")[0], 10)
        self.updated()

    def test_another_launcher_is_updating(self):
        with self.held(".halo3-update.lock", 0xC0000000, 0, 4):
            code, said = self.run_updater()
            self.assertEqual(code, 0)
            self.assertIn("launcher is updating", said)
            code, said = self.run_updater(api="http://127.0.0.1:1/release")  # also when there was nothing to install
            self.assertIn("launcher is updating", said)
            self.assertIn("ISSUE busy", self.run_updater("-Report")[1])

    def test_cannot_put_back(self):
        code, said = self.run_updater(TEST_FAIL_FROM_MOVE="5")
        self.assertEqual(code, 0)
        self.assertIn("update stopped halfway", said)
        self.assertTrue(list(self.root.glob(".halo3-update-*/backup/*")))  # the old files are kept
        self.assertTrue((self.root / "Halo3.exe").exists())                # and a launcher that can repair the rest
        self.server.tag = OLD
        self.publish(pack(self.old))
        self.assertIn("update stopped halfway", self.blocked())  # and so says every later start
        code, said = self.run_updater("-Report", "-Repair")
        self.assertEqual(code, 10, said)
        self.assertNotIn("BLOCKED", said)
        self.assertFalse((self.root / ".halo3-update.unfinished").exists())
        for name, data in self.old.items():
            self.assertEqual((self.root / name).read_bytes(), data, name)

    def power_cuts(self):
        """Stops the update at every rename in turn. A launcher must be there each time, and a repair must work."""
        whole, at, blocks = self.root, 0, []
        while True:
            at += 1
            self.root = whole.parent / f"cut {at}"
            shutil.copytree(whole, self.root)
            self.server.tag = NEW
            self.publish_all(self.new)
            code, said = self.run_updater("-Report", TEST_DIE_AT_MOVE=str(at))
            if code == 10:
                break
            self.assertEqual(code, 77, said)
            self.assertEqual((self.root / "portable.txt").exists(), (whole / "portable.txt").exists())
            launcher = (self.root / "Halo3.exe").read_bytes()
            left = self.old if launcher == self.old["Halo3.exe"] else self.new
            self.assertEqual(launcher, left["Halo3.exe"])
            # The next start, before anything is repaired: only a whole set of files may be played.
            whole_set = all((self.root / name).exists() and (self.root / name).read_bytes() == data for name, data in left.items())
            blocks.append(bool(self.blocked()))
            self.assertEqual(blocks[-1], not whole_set, at)
            self.server.tag = OLD if left is self.old else NEW
            self.publish_all(left)
            code, said = self.run_updater("-Report", "-Repair", version=self.server.tag)
            self.assertIn(code, (10, 21), said)
            for name, data in left.items():
                self.assertEqual((self.root / name).read_bytes(), data, (at, name))
            self.assertEqual(self.blocked(), "")
            self.assertFalse((self.root / ".halo3-update.unfinished").exists())
        self.root = whole
        self.assertGreater(sum(blocks), 3)
        return at

    def publish_all(self, files):
        self.publish(pack(files))

    def test_power_cut(self):
        self.assertGreater(self.power_cuts(), 7)

    def test_power_cut_installed(self):
        (self.root / "portable.txt").unlink()
        (self.root / "Uninstall.exe").write_bytes(b"old uninstaller")
        written, setup = self.root.parent / "setup-files", self.updater.read_bytes()
        for name, data in self.new.items():
            (written / name).parent.mkdir(parents=True, exist_ok=True)
            (written / name).write_bytes(data)

        def publish_all(files):
            self.publish(pack(files))
            self.server.assets.update({SETUP: setup, SETUP + ".sha256": hashlib.sha256(setup).hexdigest().encode()})

        self.publish_all = publish_all
        self.assertGreater(self.power_cuts(), 7)

    def test_setup_cut_off(self):
        # Setup writes VERSION before the bin folder, so that VERSION alone would say that all is well.
        (self.root / "VERSION").write_bytes(self.new["VERSION"])
        self.assertEqual(self.blocked(), "")
        (self.root / ".halo3-update.unfinished").touch()
        self.assertIn("update stopped halfway", self.blocked())
        for name, data in self.new.items():  # installed again by hand
            (self.root / name).write_bytes(data)
        self.assertEqual(self.blocked(), "")

    def test_going_back(self):
        self.new = program_files("v1.1.0")
        del self.new["bin/files.sha256"]  # older releases have none, and the one there must not stay
        self.server.tag = "v1.1.0"
        self.publish(pack(self.new))
        self.assertEqual(self.run_updater("-Report")[0], 0)  # a release is never replaced by an older one
        (self.root / "VERSION").write_bytes(b"v1.3.0-beta.2\n")
        self.assertEqual(self.run_updater("-Report", version="v1.3.0-beta.2")[0], 10)
        self.updated()
        self.assertFalse((self.root / "bin/files.sha256").exists())

    def test_left_alone(self):
        self.assertEqual(self.run_updater("-Report", version="dev")[0], 13)
        (self.root / "bin/update.ps1").unlink()  # something else keeps this copy up to date
        self.before = self.snapshot()
        self.assertEqual(self.run_updater()[0], 0)
        self.assertEqual(self.server.requests, [])
        self.assertEqual(self.snapshot(), self.before)


if __name__ == "__main__":
    unittest.main()
