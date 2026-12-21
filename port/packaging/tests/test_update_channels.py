"""Exercise both packaged update checks with synthetic releases on loopback."""
import hashlib
import http.server
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest

import windows_updater


PACKAGING = Path(__file__).resolve().parents[1]
GIT_BASH = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe"
BASH = str(GIT_BASH) if os.name == "nt" and GIT_BASH.exists() else shutil.which("bash")


def release(tag, *, draft=False, complete=True):
    names = ["Halo3-Windows-Portable.zip", "Halo3-x86_64.AppImage"]
    if complete:
        names += [name + ".sha256" for name in names]
    return dict(tag_name=tag, draft=draft, prerelease="-beta." in tag,
                assets=[dict(name=n, browser_download_url="https://invalid.example/" + n) for n in names])


class Feed(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.server.requests.append(self.path)
        body = json.dumps(self.server.pages.get(self.path)).encode()
        self.send_response(200 if self.path in self.server.pages else 404)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


class Channels(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.server = http.server.HTTPServer(("127.0.0.1", 0), Feed)
        self.server.requests = []
        self.server.pages = {
            "/stable": release("v0.20.4"),
            "/list": [release("v0.21.0-beta.25", draft=True),
                      release("v0.21.0-beta.26", complete=False),
                      release("v0.21.0-beta.9"), release("v0.21.0-beta.24")],
        }
        self.addCleanup(self.server.server_close)
        worker = threading.Thread(target=self.server.serve_forever, args=(0.05,))
        worker.start()
        self.addCleanup(worker.join)
        self.addCleanup(self.server.shutdown)
        base = "http://127.0.0.1:%s" % self.server.server_port
        self.env = dict(os.environ, HALO3_UPDATE_API_URL=base + "/stable",
                        HALO3_UPDATE_BETA_API_URL=base + "/list", HALO3_UPDATE_WEB_URL="",
                        HALO3_NO_UPDATE="1", RECOMPLAUNCHER="0", FLATPAK_ID="")

    def check(self, command, code, expect=""):
        self.server.requests.clear()
        result = subprocess.run(command, cwd=self.root, env=self.env, timeout=20, text=True, capture_output=True)
        self.assertEqual(result.returncode, code, (result.stdout, result.stderr))
        self.assertIn(expect, result.stdout)
        self.assertTrue(set(self.server.requests) <= {"/stable", "/list"})

    @unittest.skipUnless(windows_updater.CAN_BUILD, "Windows with MinGW required")
    def test_windows(self):
        built = tempfile.TemporaryDirectory()
        self.addCleanup(built.cleanup)
        (self.root / "bin").mkdir()
        (self.root / "bin/update.ps1").touch()
        cmd = [str(windows_updater.build(built.name)), "-InstallDir", str(self.root),
               "-Report", "-CheckOnly", "-CurrentVersion", "v0.20.4"]
        self.check(cmd, 0, "CURRENT v0.20.4")
        self.assertEqual(self.server.requests, ["/stable"])
        cmd += ["-Force"]
        self.check(cmd, 0, "BETA v0.21.0-beta.24")
        self.check(cmd + ["-Channel", "beta"], 20, "LATEST v0.21.0-beta.24")
        self.server.pages["/stable"] = release("v0.20.5")
        self.check(cmd, 20, "LATEST v0.20.5")
        self.assertEqual(self.server.requests, ["/stable"])
        self.server.pages["/stable"] = release("v0.20.4")
        current_beta = cmd[:-2] + ["v0.21.0-beta.24", "-Force", "-Channel", "beta"]
        self.check(current_beta, 0, "CURRENT v0.21.0-beta.24")
        self.server.pages["/list"] = []
        self.check(current_beta, 11, "ISSUE beta")
        self.server.pages["/stable"] = release("v0.21.0")
        self.check(current_beta, 20, "LATEST v0.21.0")
        self.server.pages["/stable"] = release("v0.20.4")
        self.server.pages.pop("/list")
        self.check(cmd, 0, "BETA_UNAVAILABLE")
        self.check(cmd + ["-Channel", "beta"], 11)
        self.server.pages["/stable"] = release("v0.21.4")
        self.check(cmd, 20, "LATEST v0.21.4")
        self.server.pages["/stable"] = {"tag_name": "oops"}
        self.check(cmd, 11)
        self.assertEqual([p.name for p in self.root.rglob("*")], ["bin", "update.ps1"])

    @unittest.skipUnless(os.name == "nt" and shutil.which("windres") and shutil.which("gcc"),
                         "Windows with MinGW required")
    def test_launcher_repair(self):
        root = self.root / "portable copy"
        (root / "bin").mkdir(parents=True)
        (root / ".halo3-update-interrupted").mkdir()
        (root / "portable.txt").touch()
        version = b"v0.21.0-beta.23"
        (root / "tag.txt").write_bytes(version)
        updater = (PACKAGING / "update-windows.ps1").read_bytes()
        (root / "embedded.ps1").write_bytes(updater)
        (root / "test.rc").write_text('102 RCDATA "embedded.ps1"\n103 RCDATA "tag.txt"\n')
        subprocess.run(["windres", "test.rc", "test.o"], cwd=root, check=True)
        subprocess.run(["gcc", "-std=gnu11", "-DHALO3_RELEASE_BUILD", "-Wall", "-Wextra",
                        str(PACKAGING / "tests/launcher_health_windows.c"), "test.o",
                        "-o", "Halo3.exe"] + windows_updater.LIBS,
                       cwd=root, check=True)
        files = {"Halo3.exe": (root / "Halo3.exe").read_bytes(), "VERSION": version + b"\n",
                 "bin/update.ps1": updater}
        for name in ["SHADER_ABI", "bin/halo3.exe", "bin/xiso.exe", "bin/xex2pe.exe",
                     "bin/shaderpack.exe", "bin/extract-odst-dlc.exe"]:
            files[name] = b"stub"
            (root / name).write_bytes(files[name])
        (root / "bin/files.sha256").write_text("".join(
            f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in files.items()) + "END\n")
        (root / "bin/update.ps1").write_bytes(b"exit 0")
        self.env["RECOMPLAUNCHER_DATA"] = str(root / "data")
        self.env["TEST_MISSING_FEED"] = self.env["HALO3_UPDATE_BETA_API_URL"] + "/missing"
        subprocess.run([str(root / "Halo3.exe")], cwd=root, env=self.env, check=True, timeout=30)
        self.assertEqual(self.server.requests, ["/stable", "/list", "/stable", "/list/missing"])
        self.assertEqual((root / "data/launcher.ini").read_bytes(), b"channel=beta\n")
        self.assertEqual((root / "VERSION").read_bytes(), version + b"\n")
        self.assertEqual((root / "bin/update.ps1").read_bytes(), updater)
        self.assertFalse(list(root.glob(".halo3-repair-*")))
        self.assertTrue((root / ".halo3-update-interrupted").exists())

    @unittest.skipUnless(BASH, "Bash required")
    def test_appimage(self):
        share = self.root / "usr/share/halo3"
        share.mkdir(parents=True)
        version = share / "VERSION"
        version.write_text("v0.20.4")
        app = self.root / "Halo3.AppImage"
        app.write_bytes(b"unchanged")
        self.env["APPIMAGE"] = "./Halo3.AppImage"
        (self.root / "AppRun").write_bytes((PACKAGING / "AppRun").read_bytes().replace(b"\r\n", b"\n"))
        cmd = [BASH, "./AppRun", "--check-channel"]
        self.check(cmd + ["release"], 22, "v0.21.0-beta.24")
        self.check(cmd + ["beta"], 20, "v0.21.0-beta.24")
        version.write_text("v0.20.3")
        self.check(cmd + ["release"], 20, "v0.20.4")
        version.write_text("v0.21.0-beta.24")
        self.check(cmd + ["beta"], 0)
        self.server.pages["/stable"] = release("v0.21.0")
        self.check(cmd + ["beta"], 20, "v0.21.0")
        self.server.pages["/stable"] = release("v0.20.4")
        version.write_text("v0.20.4")
        if shutil.which("flock"):
            self.check([BASH, "./AppRun", "--follow", "release"], 0)
            self.assertEqual(self.server.requests, ["/stable"])
        self.server.pages.pop("/list")
        self.check(cmd + ["release"], 23)
        self.check(cmd + ["beta"], 1)
        self.server.pages["/stable"] = release("v0.21.4")
        self.check(cmd + ["release"], 20, "v0.21.4")
        self.assertEqual(app.read_bytes(), b"unchanged")
        self.assertFalse((self.root / "launcher.ini").exists())


if __name__ == "__main__":
    unittest.main()
