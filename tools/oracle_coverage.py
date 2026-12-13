# [DR-1.0.1 #114] [ai-tooling #333]
"""Set the port's traced functions against the scenario suite's passing runs (TA-1.0.1.1 §4.10 The coverage
report; coding plan CP_114 D-11).

A site is each `SJ_TRACE_FN();` statement in src/**/*.c outside comments, string and character literals and
preprocessor lines; its function is the identifier before the parameter list of the depth-0 `{` that holds
it. A function is covered when the functions.tsv of a suite run listed in <suite>/summary.json names it and
that run's own compare.json says `result` `pass` (read now, so a stale summary covers nothing). For each
site the report names the original scenarios that run its function (SJ_decomp work/trace_map/functions.tsv,
any EXE), or notes `never run` (never_run.tsv) or `not in the trace map`; without those files the column
says `unknown`.

Usage:
    python -B tools/oracle_coverage.py [--suite DIR] [--range A..B | --files F ...] [--out DIR]

Defaults: --suite tmp/oracle/suite (port_scenario.py --suite's folder), --out tmp/oracle/coverage.
--range A..B keeps the functions traced at B but not at A (an empty B is the working tree); --files keeps
the sites in those files. Writes <out>/coverage.tsv (function, file, line, covered_by, original, note; every
selected site in file and line order) and prints the totals and one row per function not covered.

Runs and original scenarios are matched by name only, so a row whose name has another site in the scanned
sources (selected or not) says `name shared with <file>:<line>` in note, and stdout ends with one
`shared name:` line per such name.

Exit codes: 0 when written; 2 for a setup error (no summary, a bad revision or range, a missing --files
path, a git failure). It is never a gate: an uncovered function changes no exit code.
"""
from __future__ import annotations

import argparse
import csv
import io
import json
import os
import pathlib
import re
import subprocess
import sys
from collections.abc import Iterable, Mapping, Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
SJ_DECOMP = REPO.parent / "SJ_decomp"

sys.dont_write_bytecode = True
if str(pathlib.Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import port_scenario  # noqa: E402 - the functions.tsv reader (TA-1.0.1.1 §4.7) is the driver's

SITE = re.compile(r"\bSJ_TRACE_FN\s*\(\s*\)\s*;")
IDENT = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
HEADER = ("function", "file", "line", "covered_by", "original", "note")


class SetupError(Exception):
    """One line on stderr and exit 2."""


# -- the sites -------------------------------------------------------------------------------------------------
def blank_c(text: str) -> str:
    """text with comments, string and character literals and preprocessor lines turned into spaces, newlines
    kept, so positions and line numbers stay."""
    out = list(text)
    i, n, line_start = 0, len(text), True

    def blank(a: int, b: int) -> None:
        for j in range(a, b):
            if out[j] != "\n":
                out[j] = " "

    while i < n:
        ch = text[i]
        if ch == "\n":
            line_start = True
            i += 1
            continue
        if line_start and ch in " \t":
            i += 1
            continue
        if line_start and ch == "#":  # a preprocessor line, with its continuations
            j = i
            while j < n and not (text[j] == "\n" and text[j - 1] != "\\"):
                j += 1
            blank(i, j)
            i = j
            continue
        line_start = False
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            blank(i, j)
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            blank(i, j)
            i = j
        elif ch in "\"'":
            j = i + 1
            while j < n and text[j] != ch and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            blank(i, j)
            i = j
        else:
            i += 1
    return "".join(out)


def function_before(clean: str, brace: int) -> str | None:
    """The identifier before the parameter list that ends right before the `{` at brace, or None."""
    j = brace - 1
    while j >= 0 and clean[j].isspace():
        j -= 1
    if j < 0 or clean[j] != ")":
        return None
    depth = 0
    while j >= 0:
        if clean[j] == ")":
            depth += 1
        elif clean[j] == "(":
            depth -= 1
            if depth == 0:
                break
        j -= 1
    j -= 1
    while j >= 0 and clean[j].isspace():
        j -= 1
    end = j + 1
    while j >= 0 and (clean[j].isalnum() or clean[j] == "_"):
        j -= 1
    name = clean[j + 1:end]
    return name if IDENT.fullmatch(name) else None


def scan(text: str) -> list[tuple[str, int]]:
    """(function, line) of each site in one C file's text."""
    clean = blank_c(text)
    sites: list[tuple[str, int]] = []
    starts = [m.start() for m in SITE.finditer(clean)]
    if not starts:
        return sites
    depth, opener, k = 0, None, 0
    for i, ch in enumerate(clean):
        while k < len(starts) and starts[k] == i:
            name = function_before(clean, opener) if depth > 0 and opener is not None else None
            if name is not None:
                sites.append((name, clean.count("\n", 0, i) + 1))
            k += 1
        if ch == "{":
            if depth == 0:
                opener = i
            depth += 1
        elif ch == "}" and depth > 0:
            depth -= 1
    return sites


def tree_sources(root: pathlib.Path) -> dict[str, str]:
    """{'src/…/x.c': text} of the working tree."""
    out: dict[str, str] = {}
    for path in sorted((root / "src").rglob("*.c")):
        out[path.relative_to(root).as_posix()] = path.read_text(encoding="utf-8", errors="replace")
    return out


def git(*args: str) -> str:
    try:
        proc = subprocess.run(["git", "-C", str(REPO), *args], capture_output=True, check=False)
    except OSError as exc:
        raise SetupError(f"git: {exc}") from exc
    if proc.returncode != 0:
        tail = proc.stderr.decode("utf-8", "replace").strip().splitlines()
        raise SetupError(f"git {' '.join(args)} exited {proc.returncode}: {tail[-1] if tail else ''}")
    return proc.stdout.decode("utf-8", "replace")


def revision_sources(rev: str) -> dict[str, str]:
    """{'src/…/x.c': text} of the .c files under src that mention SJ_TRACE_FN() at a revision."""
    try:
        subprocess.run(["git", "-C", str(REPO), "rev-parse", "--verify", "--quiet", f"{rev}^{{commit}}"],
                       capture_output=True, check=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        raise SetupError(f"--range: {rev!r} is not a revision") from exc
    proc = subprocess.run(["git", "-C", str(REPO), "grep", "-l", "-F", "SJ_TRACE_FN()", rev, "--", "src"],
                          capture_output=True, check=False)
    if proc.returncode not in (0, 1):  # 1: no match
        raise SetupError(f"git grep at {rev} exited {proc.returncode}")
    out: dict[str, str] = {}
    for line in proc.stdout.decode("utf-8", "replace").splitlines():
        path = line.split(":", 1)[1] if line.startswith(rev + ":") else line
        if path.endswith(".c"):
            out[path] = git("show", f"{rev}:{path}")
    return dict(sorted(out.items()))


def sites_of(sources: dict[str, str]) -> list[tuple[str, str, int]]:
    """(function, file, line) of every site, in file and line order."""
    return [(name, rel, line) for rel, text in sorted(sources.items()) for name, line in scan(text)]


# -- the suite's runs and the trace map --------------------------------------------------------------------------
def covered_names(suite: pathlib.Path) -> dict[str, list[str]]:
    """{function: [suite scenario, …]} from every listed run whose compare.json says pass now."""
    path = suite / "summary.json"
    try:
        summary = json.loads(path.read_text(encoding="utf-8"))
        rows = summary["scenarios"]
        if not isinstance(rows, list):
            raise TypeError("scenarios is not a list")
    except (OSError, ValueError, KeyError, TypeError) as exc:
        raise SetupError(f"no suite summary at {path}: {exc}") from exc
    covered: dict[str, list[str]] = {}
    for row in rows:
        if not isinstance(row, dict) or not isinstance(row.get("out"), str):
            continue
        name = str(row.get("name"))
        out = pathlib.Path(row["out"])
        out = out if out.is_absolute() else REPO / out
        try:
            result = json.loads((out / "compare.json").read_text(encoding="utf-8")).get("result")
        except (OSError, ValueError, AttributeError) as exc:
            print(f"oracle_coverage: {name}: no readable compare.json in {out.as_posix()} ({exc})", file=sys.stderr)
            continue
        if result != "pass":
            continue
        try:
            rows_tsv = port_scenario.read_functions_tsv(out / "functions.tsv")
        except (OSError, ValueError) as exc:
            print(f"oracle_coverage: {name}: no readable functions.tsv in {out.as_posix()} ({exc})", file=sys.stderr)
            continue
        for function in sorted({r[2] for r in rows_tsv}):
            covered.setdefault(function, []).append(name)
    return covered


def trace_map() -> tuple[dict[str, list[str]], set[str]] | None:
    """({function: sorted original scenarios}, never-run names) from SJ_decomp's trace map, or None."""
    folder = SJ_DECOMP / "work" / "trace_map"
    try:
        runs: dict[str, set[str]] = {}
        for row in _tsv(folder / "functions.tsv", ("scenario", "name")):
            runs.setdefault(row["name"], set()).add(row["scenario"])
        never = {row["name"] for row in _tsv(folder / "never_run.tsv", ("name",))}
    except (OSError, ValueError) as exc:
        print(f"oracle_coverage: no trace map in {folder.as_posix()} ({exc}): original scenarios unknown",
              file=sys.stderr)
        return None
    return {k: sorted(v) for k, v in runs.items()}, never


def _tsv(path: pathlib.Path, needed: Iterable[str]) -> list[dict[str, str]]:
    reader = csv.DictReader(io.StringIO(path.read_text(encoding="utf-8")), delimiter="\t")
    missing = [k for k in needed if k not in (reader.fieldnames or ())]
    if missing:
        raise ValueError(f"{path.name} has no column {', '.join(missing)}")
    return list(reader)


# -- the report ----------------------------------------------------------------------------------------------------
# [ai-tooling #333]
def shared_names(sites: list[tuple[str, str, int]]) -> dict[str, list[str]]:
    """{function: ['file:line', …]} of every name with two sites or more."""
    places: dict[str, list[str]] = {}
    for name, rel, line in sites:
        places.setdefault(name, []).append(f"{rel}:{line}")
    return {name: where for name, where in places.items() if len(where) > 1}


# [ai-tooling #333] the shared names
def select(args: argparse.Namespace) -> tuple[list[tuple[str, str, int]], dict[str, list[str]]]:
    """The selected sites, and the shared names of all the sources scanned for them."""
    if args.range is not None:
        a, sep, b = args.range.partition("..")
        if not sep or not a or ".." in b:
            raise SetupError(f"--range takes A..B (B may be empty: the working tree), not {args.range!r}")
        before = {name for name, _, _ in sites_of(revision_sources(a))}
        after = sites_of(revision_sources(b) if b else tree_sources(REPO))
        return [s for s in after if s[0] not in before], shared_names(after)
    sites = sites_of(tree_sources(REPO))
    shared = shared_names(sites)
    if args.files:
        wanted = set()
        for f in args.files:
            path = pathlib.Path(os.path.abspath(f))
            if not path.is_file():
                raise SetupError(f"--files: no file {f}")
            wanted.add(os.path.normcase(str(path)))
        sites = [s for s in sites if os.path.normcase(str(REPO / s[1])) in wanted]
    return sites, shared


# [ai-tooling #333] the shared names
def report(sites: list[tuple[str, str, int]], covered: dict[str, list[str]],
           tmap: tuple[dict[str, list[str]], set[str]] | None,
           shared: Mapping[str, list[str]]) -> tuple[list[list[str]], list[str]]:
    """coverage.tsv's rows and the stdout lines."""
    rows: list[list[str]] = []
    uncovered: dict[str, list[str]] = {}
    for name, rel, line in sites:
        if tmap is None:
            original, note = "unknown", "-"
        else:
            runs = tmap[0].get(name, [])
            original = ",".join(runs) if runs else "-"
            note = "-" if runs else "never run" if name in tmap[1] else "not in the trace map"
        by = covered.get(name, [])
        flagged = note
        others = [place for place in shared.get(name, []) if place != f"{rel}:{line}"]
        if others:
            flag = "name shared with " + ", ".join(others)
            flagged = flag if note == "-" else f"{note}; {flag}"
        rows.append([name, rel, str(line), ",".join(by) if by else "-", original, flagged])
        if not by and name not in uncovered:
            uncovered[name] = [f"{rel}:{line}", original if original != "-" else note]
    names = {s[0] for s in sites}
    hit = sum(1 for n in names if covered.get(n))
    lines = [f"traced functions {len(names)} ({len(sites)} sites): {hit} covered, {len(names) - hit} not covered"]
    for name, (where, what) in uncovered.items():
        lines.append(f"not covered: {name} at {where}; original: {what}")
    for name in dict.fromkeys(s[0] for s in sites):
        if name in shared:
            lines.append(f"shared name: {name} at {', '.join(shared[name])}; matched by name only")
    return rows, lines


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="oracle_coverage", description=__doc__.split("\n\n")[0])
    p.add_argument("--suite", help="the suite's folder (default tmp/oracle/suite)")
    group = p.add_mutually_exclusive_group()
    group.add_argument("--range", help="A..B: the functions traced at B but not at A (empty B: the working tree)")
    group.add_argument("--files", nargs="+", metavar="F", help="only the sites in these files")
    p.add_argument("--out", help="output folder (default tmp/oracle/coverage)")
    return p


def main(argv: Sequence[str] | None = None) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        args = build_parser().parse_args(argv)
    except SystemExit as exc:
        return 0 if exc.code == 0 else 2
    try:
        suite = pathlib.Path(os.path.abspath(args.suite)) if args.suite else REPO / "tmp" / "oracle" / "suite"
        out = pathlib.Path(os.path.abspath(args.out)) if args.out else REPO / "tmp" / "oracle" / "coverage"
        if port_scenario.inside(out, SJ_DECOMP):
            raise SetupError(f"--out lies inside SJ_decomp: {out}")
        if out.is_file():
            raise SetupError(f"--out is an existing file: {out}")
        covered = covered_names(suite)
        sites, shared = select(args)
    except SetupError as exc:
        print("oracle_coverage: " + " ".join(str(exc).split()), file=sys.stderr)
        return 2
    rows, lines = report(sites, covered, trace_map(), shared)
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "coverage.tsv", "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(HEADER) + "\n" + "".join("\t".join(r) + "\n" for r in rows))
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
