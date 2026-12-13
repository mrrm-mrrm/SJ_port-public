# [DR-1.0.1 #27]
"""Repository check of REQ-1.0.1 NFR-7: no file of the original's installation is tracked.

Every tracked file (`git ls-files --cached`, so staged files count) is compared with every file
of the game directory, recursively:
  name and size   the same file name, ignoring case (DOS names), and the same size, in any
                  directory;
  content         the same size and SHA-256 as a non-empty game file (a renamed copy).
A tracked file's bytes come from the working tree (core.autocrlf would change a text file's size
in the index), or from the index when the working-tree copy is gone.

The game directory is --game-dir, else SJPORT_GAME_DIR (TA-1.0.1 AD-5), else
<repo>/../SJ_decomp/work/game/SPELLJAM. It is only read.

Usage: python tools/check_no_game_files.py [--game-dir DIR] [--repo DIR]

Exit codes: 0 clean, 1 findings, 2 cannot check (a missing or empty game directory, no tracked
file, or a failing git). Standard library only. TA-1.0.1 §8 (NFR-7 row), coding plan CP_27 S9.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import pathlib
import subprocess
import sys
from collections.abc import Sequence
from dataclasses import dataclass

GAME_DIR_ENV = "SJPORT_GAME_DIR"
DEFAULT_GAME_DIR = pathlib.PurePosixPath("..", "SJ_decomp", "work", "game", "SPELLJAM")
GITLINK_MODE = "160000"


class CannotCheck(Exception):
    """The check cannot run; main() exits 2 with this message."""


@dataclass(frozen=True)
class GameFile:
    path: str  # relative to the game directory, '/'-separated
    name: str  # lower-case file name
    size: int
    sha256: str


@dataclass(frozen=True)
class TrackedFile:
    path: str  # relative to the repository root, as git lists it
    oid: str  # the index blob, read when the working-tree copy is gone


def sha256_of(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def game_files(game_dir: pathlib.Path) -> list[GameFile]:
    if not game_dir.is_dir():
        raise CannotCheck(f"game directory not found: {game_dir}")
    found = []
    for dirpath, dirnames, filenames in os.walk(game_dir):
        dirnames.sort()
        for filename in sorted(filenames):
            path = pathlib.Path(dirpath, filename)
            data = path.read_bytes()
            found.append(GameFile(path.relative_to(game_dir).as_posix(), filename.lower(),
                                  len(data), sha256_of(data)))
    if not found:
        raise CannotCheck(f"game directory is empty: {game_dir}")
    return found


def git(repo: pathlib.Path, *args: str) -> bytes:
    try:
        result = subprocess.run(["git", "-C", str(repo), *args], capture_output=True, check=False)
    except OSError as exc:
        raise CannotCheck(f"cannot run git: {exc}") from exc
    if result.returncode != 0:
        message = result.stderr.decode("utf-8", "replace").strip()
        raise CannotCheck(f"git {' '.join(args)} failed: {message}")
    return result.stdout


def tracked_files(top: pathlib.Path) -> list[TrackedFile]:
    """Index entries (`ls-files --cached --stage`), one per path; submodules are skipped."""
    seen: dict[str, TrackedFile] = {}
    for entry in git(top, "ls-files", "-z", "--cached", "--stage").split(b"\0"):
        if not entry:
            continue
        meta, _, raw_path = entry.partition(b"\t")
        mode, oid, _stage = meta.decode("ascii").split(" ")
        path = raw_path.decode("utf-8", "surrogateescape")
        if mode != GITLINK_MODE and path not in seen:
            seen[path] = TrackedFile(path, oid)
    if not seen:
        raise CannotCheck(f"no tracked file in {top}")
    return list(seen.values())


def tracked_bytes(top: pathlib.Path, tracked: TrackedFile) -> bytes:
    path = top / tracked.path
    if path.is_file():
        return path.read_bytes()
    return git(top, "cat-file", "blob", tracked.oid)


def find_matches(top: pathlib.Path, games: list[GameFile],
                 tracked: list[TrackedFile]) -> list[tuple[str, int, str, str]]:
    by_name_size: dict[tuple[str, int], list[GameFile]] = {}
    by_content: dict[tuple[int, str], list[GameFile]] = {}
    for game in games:
        by_name_size.setdefault((game.name, game.size), []).append(game)
        if game.size > 0:  # an empty game file would match every empty tracked file
            by_content.setdefault((game.size, game.sha256), []).append(game)
    content_sizes = {size for size, _ in by_content}

    findings = []
    for entry in tracked:
        data = tracked_bytes(top, entry)
        size = len(data)
        name = pathlib.PurePosixPath(entry.path).name.lower()
        matched: dict[str, str] = {}
        for game in by_name_size.get((name, size), []):
            matched[game.path] = "name and size"
        if size in content_sizes:
            for game in by_content.get((size, sha256_of(data)), []):
                matched.setdefault(game.path, "content")
        for game_path, kind in sorted(matched.items()):
            findings.append((entry.path, size, game_path, kind))
    return findings


def resolve_game_dir(arg: str | None, repo: pathlib.Path) -> pathlib.Path:
    if arg:
        return pathlib.Path(arg)
    env = os.environ.get(GAME_DIR_ENV)
    if env:
        return pathlib.Path(env)
    return repo / DEFAULT_GAME_DIR


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="check_no_game_files",
                                     description=__doc__.split("\n\n")[0])
    parser.add_argument("--game-dir", help=f"the original's installation to compare with (default: "
                        f"${GAME_DIR_ENV}, else <repo>/{DEFAULT_GAME_DIR})")
    parser.add_argument("--repo", help="the repository to check (default: parent of tools/)")
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        args = build_parser().parse_args(argv)
    except SystemExit as exc:
        return 0 if exc.code == 0 else 2
    default_repo = pathlib.Path(__file__).resolve().parents[1]
    repo = pathlib.Path(args.repo).resolve() if args.repo else default_repo
    game_dir = resolve_game_dir(args.game_dir, repo)
    try:
        games = game_files(game_dir)
        top = pathlib.Path(git(repo, "rev-parse", "--show-toplevel").decode("utf-8").strip())
        tracked = tracked_files(top)
        findings = find_matches(top, games, tracked)
    except CannotCheck as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    for repo_path, size, game_path, kind in findings:
        print(f"{repo_path} ({size} bytes) matches {game_path} ({kind})")
    print(f"tracked={len(tracked)} game_files={len(games)} findings={len(findings)} "
          f"game_dir={game_dir}")
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
