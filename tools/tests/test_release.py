# [maintenance #391]
"""Unit tests for tools/release.py: the snapshot's path filter and the zip's contents."""
from __future__ import annotations

import pathlib
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import release  # noqa: E402


class SnapshotFilter(unittest.TestCase):
    def test_private_paths_stay_out(self):
        for p in ("CLAUDE.md", ".mcp.json", ".claude/settings.json", "documents/GAME_DESIGN.md",
                  "documents/process/RELEASING.md", "tools/doc_registry.py",
                  "tools/tests/test_doc_registry.py", "DEVELOPMENT.md"):
            self.assertFalse(release.is_public(p), p)

    def test_public_paths_go_in(self):
        for p in ("README.md", "LICENSE", "NOTICE.md", "CONTRIBUTING.md", "DEVIATIONS.md",
                  "CMakeLists.txt", "src/app/app.c", "third_party/nuked-opl3/opl3.c",
                  "tools/release.py", "tools/tests/test_release.py", "documents.md", ".claude_x"):
            self.assertTrue(release.is_public(p), p)


class Zip(unittest.TestCase):
    def test_contents(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = pathlib.Path(tmp) / "build"
            (build / "bin").mkdir(parents=True)
            (build / "_deps" / "sdl3-src").mkdir(parents=True)
            for n in release.ZIP_FROM_BIN:
                (build / "bin" / n).write_bytes(n.encode())
            (build / "bin" / "sjport_probe.exe").write_bytes(b"never shipped")
            (build / "_deps" / "sdl3-src" / "LICENSE.txt").write_bytes(b"zlib")
            out = release.make_zip("9.9.9", build, pathlib.Path(tmp) / "out")
            with zipfile.ZipFile(out) as z:
                self.assertEqual(z.namelist(), release.zip_members("9.9.9"))
                readme = z.read("SJ_port-9.9.9/README.txt").decode()
                self.assertEqual(z.read("SJ_port-9.9.9/SDL3-LICENSE.txt"), b"zlib")
            self.assertIn("SJ_port 9.9.9", readme)
            self.assertIn(release.PUBLIC_URL, readme)
            self.assertNotIn("{", readme)
            self.assertNotIn("\n", readme.replace("\r\n", ""))

    def test_missing_build_file_stops(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(SystemExit):
                release.make_zip("9.9.9", pathlib.Path(tmp), pathlib.Path(tmp) / "out")


if __name__ == "__main__":
    unittest.main()
