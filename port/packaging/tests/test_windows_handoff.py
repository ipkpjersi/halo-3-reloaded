"""Run the Windows upgrade worker and handoff in an offline portable install."""
import hashlib
import http.server
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
import uuid

import windows_updater


PACKAGING = Path(__file__).resolve().parents[1]


@unittest.skipUnless(os.name == "nt" and shutil.which("gcc"), "Windows with MinGW required")
class WindowsHandoff(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name) / "Test install"
        (cls.root / "bin").mkdir(parents=True)
        (cls.root / "portable.txt").touch()
        cls.driver = cls.root / "Halo3.exe"
        subprocess.run(["gcc", "-std=gnu11", "-DHALO3_RELEASE_BUILD", "-Wall", "-Wextra",
                        str(PACKAGING / "tests/launcher_handoff_windows.c"), "-o", str(cls.driver)] + windows_updater.LIBS, check=True)
        (cls.root / "bin/update.ps1").touch()
        app = cls.root / "Programs/Halo Reloaded/launcher"
        app.mkdir(parents=True)
        os.link(cls.driver, app / "HaloReloaded.exe")
        (app / ".halo-reloaded").write_bytes(b"Halo Reloaded launcher 1")
        (app / ".launcher-version").write_bytes(b"1.4.0")

    def probe(self, **options):
        env = {k: v for k, v in os.environ.items()
               if not k.startswith(("HALO3_", "RECOMPLAUNCHER", "TEST_"))}
        key = "Local\\Halo3Test-" + uuid.uuid4().hex
        env.update(TEST_STANDALONE_CLOSED=key, TEST_HANDOFF_CONFIRMED=key + "-ack", **options)
        return subprocess.run([str(self.driver)], cwd=self.root, env=env, check=True,
                              text=True, capture_output=True, timeout=20).stdout.strip()

    def test_close_while_reloaded_is_open(self):
        self.assertEqual(self.probe(), "exit=23 progress=96 close=1 handoff=1 error=0")

    def test_rejected(self):
        self.assertEqual(self.probe(TEST_REJECT="1"), "exit=12 progress=96 close=0 handoff=0 error=1")

    def test_cancelled(self):
        self.assertEqual(self.probe(TEST_CANCEL="1"), "exit=14 progress=0 close=0 handoff=0 error=0")

    def test_download(self):
        blob = self.driver.read_bytes()
        pages = {"/setup.exe": blob}

        class Pages(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                body = pages[self.path]
                self.send_response(200)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Pages)
        threading.Thread(target=server.serve_forever, args=(0.05,), daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        temp = self.root.parent / "temp"
        temp.mkdir()
        env = dict(TEST_DOWNLOAD=f"http://127.0.0.1:{server.server_port}/setup.exe", TEMP=str(temp), TMP=str(temp))
        good = f"1.5.0 {len(blob)} {hashlib.sha256(blob).hexdigest()}"
        pages["/setup.exe.update"] = good.encode()
        self.assertEqual(self.probe(**env), "exit=23 progress=96 close=1 handoff=1 error=0")
        # Changed on the disk after it arrived whole: it is never started.
        self.assertIn("exit=12", self.probe(TEST_TAMPER="1", **env))
        self.assertIn("handoff=0", self.probe(TEST_TAMPER="1", **env))
        for bad in (good[:-1] + ("0" if good[-1] != "0" else "1"), good.replace(str(len(blob)), str(len(blob) - 1)), "1.5.0"):
            pages["/setup.exe.update"] = bad.encode()
            self.assertIn("exit=12", self.probe(**env))


if __name__ == "__main__":
    unittest.main()
