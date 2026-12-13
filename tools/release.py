"""Release kit: the players' zip and the public repository's snapshot commit (#391).

    python tools/release.py zip --version 1.0.0
    python tools/release.py snapshot --version 1.0.0 [--rev HEAD] [--parent <public commit>]
        [--co-author "Name <email>"]...

zip packs the msvc-release build (static C runtime: TA-1.0.1 AD-4) with the licence texts and the
players' read-me into tmp/release/SJ_port-<version>-win64.zip, every file under SJ_port-<version>/.

snapshot writes, without touching the working tree, the index or any branch, one commit whose tree
is the revision's tree less what stays private (SNAPSHOT_PRIVATE), parented on the public repository's
previous release (none for the first), and an annotated tag v<version> on it, kept under
refs/public/tags/. The commit and
the tag carry the public identity (PUBLIC_NAME, PUBLIC_EMAIL), never the development repository's.
It prints the commands that push them. documents/process/RELEASING.md is the procedure.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUBLIC_REPO = "mrrm-mrrm/SJ_port-public"
PUBLIC_URL = f"https://github.com/{PUBLIC_REPO}"
PUBLIC_NAME = "mrrm-mrrm"
PUBLIC_EMAIL = "215220000+mrrm-mrrm@users.noreply.github.com"

# Paths that stay in the development repository: a top-level name covers everything below it.
SNAPSHOT_PRIVATE = (
    ".claude/",
    ".env.example",
    ".mcp.json",
    "CLAUDE.md",
    "DEVELOPMENT.md",
    "SJ_port.code-workspace",
    "documents/",
    "tools/agent_cost.py",
    "tools/doc_registry.py",
    "tools/tests/test_agent_cost.py",
    "tools/tests/test_doc_registry.py",
)

# (path in the build's bin folder or the repository, name in the zip); SDL3's licence is added
# from the build's SDL source.
ZIP_FROM_BIN = ("sjport.exe", "SDL3.dll", "nukedopl3.dll", "nukedopl3-LICENSE.txt")
ZIP_FROM_REPO = ("LICENSE", "NOTICE.md", "DEVIATIONS.md")


def is_public(path: str) -> bool:
    """Whether a repository path (forward slashes) goes into the public snapshot."""
    for p in SNAPSHOT_PRIVATE:
        if path == p or (p.endswith("/") and path.startswith(p)):
            return False
    return True


def zip_members(version: str) -> list[str]:
    """The zip's member names, in order."""
    names = list(ZIP_FROM_BIN) + ["SDL3-LICENSE.txt"] + list(ZIP_FROM_REPO) + ["README.txt"]
    return [f"SJ_port-{version}/{n}" for n in names]


def make_zip(version: str, build: Path, out_dir: Path) -> Path:
    bin_dir = build / "bin"
    sources = [bin_dir / n for n in ZIP_FROM_BIN]
    sources.append(build / "_deps" / "sdl3-src" / "LICENSE.txt")
    sources += [ROOT / n for n in ZIP_FROM_REPO]
    missing = [str(s) for s in sources if not s.is_file()]
    if missing:
        raise SystemExit("release: missing " + ", ".join(missing))
    readme = (ROOT / "tools" / "release" / "README.txt").read_text(encoding="utf-8")
    readme = readme.replace("{version}", version).replace("{repo_url}", PUBLIC_URL)
    out_dir.mkdir(parents=True, exist_ok=True)
    out = out_dir / f"SJ_port-{version}-win64.zip"
    names = zip_members(version)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for src, name in zip(sources, names):
            z.write(src, name)
        z.writestr(names[-1], readme.replace("\r\n", "\n").replace("\n", "\r\n"))
    return out


def git(*args: str, env: dict | None = None, stdin: str | None = None) -> str:
    # Bytes, not text mode: on Windows text mode would turn the LF of a commit message or a tag
    # object into CRLF, which git mktag refuses.
    r = subprocess.run(["git", *args], cwd=ROOT, env=env,
                       input=stdin.encode("utf-8") if stdin is not None else None, capture_output=True)
    if r.returncode != 0:
        raise SystemExit(f"release: git {' '.join(args)}: {r.stderr.decode('utf-8', 'replace').strip()}")
    return r.stdout.decode("utf-8").strip()


def make_snapshot(version: str, rev: str, parent: str | None, co_authors: list[str]) -> tuple[str, str]:
    commit = git("rev-parse", "--verify", f"{rev}^{{commit}}")
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(tmp) / "index"))
        git("read-tree", commit, env=env)
        private = [p for p in git("ls-files", "-z", env=env).split("\0") if p and not is_public(p)]
        if private:
            git("update-index", "--force-remove", "-z", "--stdin", env=env, stdin="\0".join(private) + "\0")
        tree = git("write-tree", env=env)
    ident = dict(os.environ, GIT_AUTHOR_NAME=PUBLIC_NAME, GIT_AUTHOR_EMAIL=PUBLIC_EMAIL,
                 GIT_COMMITTER_NAME=PUBLIC_NAME, GIT_COMMITTER_EMAIL=PUBLIC_EMAIL)
    message = f"SJ_port v{version}\n\nRelease snapshot of the development repository's {commit[:7]}.\n"
    trailers = [f"Co-authored-by: {a}" for a in co_authors]
    if trailers:
        message += "\n" + "\n".join(trailers) + "\n"
    args = ["commit-tree", tree, "-F", "-"]
    if parent:
        args[2:2] = ["-p", git("rev-parse", "--verify", f"{parent}^{{commit}}")]
    snap = git(*args, env=ident, stdin=message)
    # The tag object is named v<version>, as it will be in the public repository, and kept under
    # refs/public/tags/ so that it never meets the development repository's own tag of that name.
    tagger = git("var", "GIT_COMMITTER_IDENT", env=ident)
    tag_obj = git("mktag", stdin=f"object {snap}\ntype commit\ntag v{version}\ntagger {tagger}\n\n"
                  f"SJ_port v{version}\n")
    ref = f"refs/public/tags/v{version}"
    git("update-ref", ref, tag_obj)
    return snap, ref


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    z = sub.add_parser("zip")
    z.add_argument("--version", required=True)
    z.add_argument("--build", default=str(ROOT / "build" / "msvc-release"))
    z.add_argument("--out", default=str(ROOT / "tmp" / "release"))
    s = sub.add_parser("snapshot")
    s.add_argument("--version", required=True)
    s.add_argument("--rev", default="HEAD")
    s.add_argument("--parent", help="the public repository's previous release commit; none for the first")
    s.add_argument("--co-author", action="append", default=[], help='"Name <email>", once per contributor')
    a = ap.parse_args(argv)
    if a.cmd == "zip":
        out = make_zip(a.version, Path(a.build), Path(a.out))
        print(out)
        for n in zip_members(a.version):
            print("  " + n)
        return 0
    snap, tag = make_snapshot(a.version, a.rev, a.parent, a.co_author)
    print(f"snapshot {snap}, tag {tag}")
    print("push (owner):")
    print(f"  git push {PUBLIC_URL}.git {snap}:refs/heads/main {tag}:refs/tags/v{a.version}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
