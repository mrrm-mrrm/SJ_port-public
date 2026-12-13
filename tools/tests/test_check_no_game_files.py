# [DR-1.0.1 #27]
"""Unit tests for tools/check_no_game_files.py: a fake game directory and a temporary git index."""
from __future__ import annotations

import io
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import check_no_game_files  # noqa: E402

DEFAULT_NAM = b"captain-name-file"  # 17 bytes
X_MSH = bytes(range(40))
COUNTS_RE = re.compile(r"tracked=(\d+) game_files=(\d+) findings=(\d+)")


def write(root: pathlib.Path, rel: str, data: bytes) -> None:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


@unittest.skipIf(shutil.which("git") is None, "git is not on PATH")
class Fixture(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        base = pathlib.Path(self._tmp.name)
        self.game = base / "game"
        write(self.game, "DEFAULT.NAM", DEFAULT_NAM)
        write(self.game, "ART/X.MSH", X_MSH)
        write(self.game, "CAPLOG.LOG", b"")
        self.repo = base / "repo"
        self.repo.mkdir()
        self.git("init", "-q")
        self.git("config", "core.autocrlf", "false")
        self.add("README.md", b"# fixture\n")

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def git(self, *args: str) -> None:
        subprocess.run(["git", "-C", str(self.repo), *args], check=True, capture_output=True)

    def add(self, rel: str, data: bytes) -> None:
        """Writes a file into the fixture repository and stages it (no commit needed)."""
        write(self.repo, rel, data)
        self.git("add", "--", rel)

    def run_check(self, *extra: str, game_dir: pathlib.Path | None = None) -> tuple[int, str, str]:
        argv = ["--repo", str(self.repo), *extra]
        if game_dir is not None:
            argv += ["--game-dir", str(game_dir)]
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = check_no_game_files.main(argv)
        return code, out.getvalue(), err.getvalue()

    def assert_counts(self, out: str, findings: int) -> None:
        match = COUNTS_RE.search(out)
        self.assertIsNotNone(match, out)
        tracked, games, found = (int(g) for g in match.groups())
        self.assertGreater(tracked, 0)
        self.assertEqual(games, 3)
        self.assertEqual(found, findings)


class FindingTests(Fixture):
    def test_same_name_ignoring_case_and_same_size_fails(self) -> None:
        self.add("assets/default.nam", b"x" * len(DEFAULT_NAM))  # other bytes, same size
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 1)
        self.assertIn(f"assets/default.nam ({len(DEFAULT_NAM)} bytes) matches DEFAULT.NAM "
                      "(name and size)", out)
        self.assert_counts(out, 1)

    def test_nested_game_file_matches_by_name_and_size(self) -> None:
        self.add("data/X.MSH", b"y" * len(X_MSH))
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 1)
        self.assertIn("data/X.MSH (40 bytes) matches ART/X.MSH (name and size)", out)

    def test_renamed_identical_copy_fails_by_content(self) -> None:
        self.add("docs/notes.bin", DEFAULT_NAM)
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 1)
        self.assertIn("docs/notes.bin (17 bytes) matches DEFAULT.NAM (content)", out)

    def test_staged_file_deleted_from_working_tree_is_read_from_the_index(self) -> None:
        self.add("old/DEFAULT.NAM", DEFAULT_NAM)
        (self.repo / "old/DEFAULT.NAM").unlink()
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 1)
        self.assertIn("old/DEFAULT.NAM (17 bytes) matches DEFAULT.NAM (name and size)", out)


class PassTests(Fixture):
    def test_same_name_with_another_size_passes(self) -> None:
        self.add("assets/DEFAULT.NAM", DEFAULT_NAM + b"!")
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 0, out)
        self.assert_counts(out, 0)

    def test_empty_file_beside_an_empty_game_file_passes(self) -> None:
        self.add("pkg/__init__.py", b"")
        code, out, _ = self.run_check(game_dir=self.game)
        self.assertEqual(code, 0, out)
        self.assert_counts(out, 0)


class CannotCheckTests(Fixture):
    def test_missing_game_directory_exits_2(self) -> None:
        code, _, err = self.run_check(game_dir=self.game.parent / "absent")
        self.assertEqual(code, 2)
        self.assertIn("not found", err)

    def test_empty_game_directory_exits_2(self) -> None:
        empty = self.game.parent / "empty"
        empty.mkdir()
        code, _, err = self.run_check(game_dir=empty)
        self.assertEqual(code, 2)
        self.assertIn("empty", err)


class GameDirectoryLookupTests(Fixture):
    def test_environment_variable_is_used_without_game_dir(self) -> None:
        self.add("copy/default.nam", DEFAULT_NAM)
        with mock.patch.dict(os.environ, {check_no_game_files.GAME_DIR_ENV: str(self.game)}):
            code, out, _ = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn(f"game_dir={self.game}", out)

    def test_sibling_sj_decomp_sandbox_is_the_default(self) -> None:
        sandbox = self.repo.parent / "SJ_decomp/work/game/SPELLJAM"
        shutil.copytree(self.game, sandbox)
        self.add("copy/default.nam", DEFAULT_NAM)
        env = {k: v for k, v in os.environ.items() if k != check_no_game_files.GAME_DIR_ENV}
        with mock.patch.dict(os.environ, env, clear=True):
            code, out, _ = self.run_check()
        self.assertEqual(code, 1)
        self.assertIn("copy/default.nam (17 bytes) matches DEFAULT.NAM (name and size)", out)


if __name__ == "__main__":
    unittest.main()
