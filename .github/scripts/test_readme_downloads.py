"""Offline checks for release selection and the two independent README updates."""
import base64
import os
import unittest
from unittest.mock import call, patch

import readme_downloads as downloads


def release(tag, *files, beta=False, draft=False):
    return {
        "tag_name": tag, "draft": draft, "prerelease": beta,
        "published_at": None if draft else "2026-12-01T00:00:00Z",
        "assets": [{"name": name, "state": "uploaded", "size": 1} for name in files],
    }


def document(branch, rows="old buttons"):
    return f"Launcher\n\n{downloads.START}\n\n{rows}\n\n{downloads.END}\n\n{branch} guide\n"


def file(branch, text):
    return {"sha": f"{branch}-blob", "content": base64.b64encode(text.encode()).decode()}


class DownloadTests(unittest.TestCase):
    def setUp(self):
        self.stable = release("v0.20.4", "Halo3-Setup.exe", "Halo3-x86_64.flatpak")
        self.beta = release("v1.0.0-beta.18", "Halo3-Windows-Portable.zip",
                            "Halo3-x86_64.AppImage", "Halo3-v1.0.0-beta.18-Linux-x86_64.tar.gz",
                            "Halo3-macos-arm64.dmg", "Halo3-macos-x86_64.dmg", beta=True)

    def test_selects_numbered_releases_and_actual_files(self):
        stable, beta = downloads.download_rows([
            release("v0.19.9", "Halo3-Setup.exe"),
            release("v1.0.0-beta.9", "Halo3-Setup.exe", beta=True),
            release("v1.0.0-beta.19", "Halo3-Setup.exe", beta=True, draft=True),
            release("v1.0.0-beta.20", "Halo3-Setup.exe"),
            release("v1.0.0", "Halo3-Setup.exe", beta=True),
            release("v2.0.0", "Halo3-Setup.exe.sha256"),
            release("halo-reloaded", "HaloReloaded-Setup.exe", beta=True),
            self.beta, self.stable,
        ])
        self.assertIn("/tag/v0.20.4", stable)
        self.assertIn("linux-flatpak.svg", stable)
        self.assertNotIn("macos-", stable)
        self.assertNotIn("flatpak", beta)
        self.assertIn("/tag/v1.0.0-beta.18", beta)
        self.assertIn("/download/v1.0.0-beta.18/Halo3-v1.0.0-beta.18-Linux-x86_64.tar.gz", beta)
        self.assertIn("macos-arm64.svg", beta)
        self.assertIn("macos-intel.svg", beta)
        self.assertEqual(beta.count("<img "), 5)

    def test_missing_channel_or_unfinished_assets(self):
        self.beta["assets"][0]["state"] = "starter"
        self.beta["assets"][1]["size"] = 0
        _, row = downloads.download_rows([self.stable, self.beta])
        self.assertNotIn("windows-zip.svg", row)
        self.assertNotIn("linux-appimage.svg", row)
        with self.assertRaises(ValueError):
            downloads.download_rows([self.stable])

    def test_stable_platform_change_keeps_beta_separate(self):
        new = release("v1.0.0", "Halo3-macos-arm64.dmg", "Halo3-v1.0.0-Linux-x86_64.tar.gz")
        stable, beta = downloads.download_rows([new, self.beta, self.stable])
        self.assertIn("/download/v1.0.0/Halo3-macos-arm64.dmg", stable)
        self.assertIn("/download/v1.0.0/Halo3-v1.0.0-Linux-x86_64.tar.gz", stable)
        self.assertNotIn("flatpak", stable)
        self.assertNotIn("macos-intel", stable)
        self.assertIn("/download/v1.0.0-beta.18/Halo3-macos-x86_64.dmg", beta)

    @patch.object(downloads, "api")
    def test_checks_all_pages(self, api):
        api.side_effect = [[self.beta] * 100, [self.stable]]
        self.assertEqual(downloads.download_rows(downloads.releases()),
                         downloads.download_rows([self.stable, self.beta]))
        self.assertEqual(api.call_args_list, [call("releases?per_page=100&page=1"),
                                             call("releases?per_page=100&page=2")])

    @patch.object(downloads, "update_master")
    @patch.object(downloads, "api")
    def test_keeps_each_branch_and_avoids_empty_commits(self, api, master):
        rows = downloads.download_rows([self.stable, self.beta])
        expected = "\n\n".join(rows)
        branches = ("master", "beta")
        api.side_effect = [file(b, document(b)) for b in branches] + [{}]
        downloads.refresh(rows)
        master.assert_called_once()
        path, method, beta = api.call_args_list[-1].args
        self.assertEqual((path, method), ("contents/README.md", "PUT"))
        for branch, body in zip(branches, (master.call_args.args[0], beta), strict=True):
            self.assertEqual(body["branch"], branch)
            self.assertEqual(body["sha"], f"{branch}-blob")
            self.assertEqual(base64.b64decode(body["content"]).decode(), document(branch, expected))
        api.reset_mock()
        master.reset_mock()
        api.side_effect = [file(b, document(b, expected)) for b in branches]
        downloads.refresh(rows)
        self.assertEqual(api.call_args_list, [call(f"contents/README.md?ref={b}") for b in branches])
        master.assert_not_called()

    @patch.dict(os.environ, GITHUB_RUN_ID="42", GITHUB_RUN_ATTEMPT="1")
    @patch.object(downloads, "api")
    def test_only_a_successful_checked_commit_can_advance_master(self, api):
        branch = "check/readme-42-1"
        change = {"branch": "master", **file("master", "new README")}
        for head, result in [("tested", "success"), ("tested", "failure"), ("other", "success")]:
            api.reset_mock()
            api.side_effect = [
                {"object": {"sha": "base"}}, {},
                {"commit": {"sha": "tested", "parents": [{"sha": "base"}]}},
                {"workflow_run_id": 7, "html_url": "CI"},
                {"status": "completed", "conclusion": result, "head_sha": head}, {}, {},
            ]
            advance = call("git/refs/heads/master", "PATCH", {"sha": "tested", "force": False})
            if head == "tested" and result == "success":
                downloads.update_master(change)
                self.assertEqual(api.call_args_list[-2], advance)
            else:
                with self.assertRaises(RuntimeError):
                    downloads.update_master(change)
                self.assertNotIn(advance, api.call_args_list)
            self.assertEqual(api.call_args_list[2], call("contents/README.md", "PUT", {**change, "branch": branch}))
            self.assertEqual(api.call_args_list[3], call("actions/workflows/ci.yml/dispatches", "POST", {"ref": branch}))
            self.assertEqual(api.call_args_list[-1], call(f"git/refs/heads/{branch}", "DELETE"))

    @patch.object(downloads, "api")
    def test_bad_markers_stop_both_writes(self, api):
        for invalid in ("", document("beta") * 2, downloads.END + downloads.START):
            api.side_effect = [file("master", document("master")), file("beta", invalid)]
            with self.assertRaises(ValueError):
                downloads.refresh(["new"])
            self.assertTrue(all(len(request.args) == 1 for request in api.call_args_list))


if __name__ == "__main__":
    unittest.main()
