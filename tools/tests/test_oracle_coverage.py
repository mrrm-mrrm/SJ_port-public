# [DR-1.0.1 #114] [ai-tooling #333]
"""Unit tests for tools/oracle_coverage.py (TA-1.0.1.1 §4.10 The coverage report; coding plan CP_114 §4, rows
CV-1-CV-12 and CV-T; CP_333 §4, rows CV-13-CV-16).

Every case but CV-T runs on synthetic sources, a synthetic suite and trace map in its own folder, with the
module's REPO and SJ_DECOMP pointed there; CV-T scans the real src/. CV-8 builds a small git repository.
SJ_decomp is never written: its `git status` is the same after the module.
"""
from __future__ import annotations

import importlib.util
import io
import json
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

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
oc = None
SJD_STATUS = None

TM_HEADER = "scenario\texe\trun\tkey\tlinear\tname\tblock\tlayer\tcalls\texecutions\tcsips\tfirst\tphase\n"
NR_HEADER = "exe\tblock\tkey\tlinear\tname\tlayer\n"
TSV_HEADER = "run\tmodule\tfunction\tcalls\tfirst\n"


def git_status() -> str:
    return subprocess.run(["git", "-C", str(SJD), "status", "--porcelain"], capture_output=True, check=True,
                          text=True).stdout


def setUpModule() -> None:  # noqa: N802 - unittest's name
    global oc, SJD_STATUS
    if shutil.which("git") and (SJD / ".git").exists():
        SJD_STATUS = git_status()
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("oracle_coverage_under_test", REPO / "tools" / "oracle_coverage.py")
    oc = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = oc
    spec.loader.exec_module(oc)


def tearDownModule() -> None:  # noqa: N802
    if SJD_STATUS is not None:
        assert git_status() == SJD_STATUS, "a tracked SJ_decomp file changed"


def write(path: pathlib.Path, text: str) -> pathlib.Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.encode("utf-8"))
    return path


def snapshot(root: pathlib.Path) -> dict[str, bytes | None]:
    out: dict[str, bytes | None] = {}
    for dirpath, dirs, files in os.walk(root):
        for name in dirs:
            out[pathlib.Path(dirpath, name).relative_to(root).as_posix()] = None
        for name in files:
            full = pathlib.Path(dirpath, name)
            out[full.relative_to(root).as_posix()] = full.read_bytes()
    return out


SCANNED = """\
void f(void) { SJ_TRACE_FN(); }
static char *g(int a,
               int b)
{
    SJ_TRACE_FN();
    return 0;
}
int h(int x) {
    if (x) { while (x) { x--; } }
    { }
    SJ_TRACE_FN();
    return x;
}
void nosite(void) { int y = 0; (void)y; }
"""
NOT_SITES = """\
// SJ_TRACE_FN();
/* SJ_TRACE_FN();
   { */
#define TRACE_ALL() SJ_TRACE_FN();
#define OPEN() {
#define LONG() \\
    SJ_TRACE_FN();
void k(void)
{
    const char *s = "{ } SJ_TRACE_FN(); \\" {";
    char c = '{';
    char q = '\\'';
    SJ_TRACE_FN();
}
void m(void) { SJ_TRACE_FN(); }
"""


class Case(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = pathlib.Path(tempfile.mkdtemp(prefix="oc114_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.repo, self.sjd = self.tmp / "repo", self.tmp / "sjd"
        for target, value in (("REPO", self.repo), ("SJ_DECOMP", self.sjd)):
            patcher = mock.patch.object(oc, target, value)
            patcher.start()
            self.addCleanup(patcher.stop)
        self.out = self.tmp / "cov"

    def source(self, rel: str, text: str) -> None:
        write(self.repo / rel, text)

    def suite(self, runs: list[tuple[str, str, list[str] | None]]) -> pathlib.Path:
        """Runs (name, compare.json result, functions or None for no functions.tsv) and a summary listing them."""
        rows = []
        for name, result, functions in runs:
            out = self.repo / "tmp" / "oracle" / name / "port"
            write(out / "compare.json", json.dumps({"result": result}))
            if functions is not None:
                write(out / "functions.tsv", TSV_HEADER + "".join(f"0\tSJ\t{fn}\t1\t{i}\n"
                                                                  for i, fn in enumerate(functions, 1)))
            rows.append({"name": name, "out": f"tmp/oracle/{name}/port", "result": "pass"})
        rows.append({"name": "none", "out": None, "result": "no recording"})
        suite = self.repo / "tmp" / "oracle" / "suite"
        write(suite / "summary.json", json.dumps({"scenarios": rows}))
        return suite

    def trace_map(self, rows: list[tuple[str, str, str]], never: list[str]) -> None:
        folder = self.sjd / "work" / "trace_map"
        write(folder / "functions.tsv", TM_HEADER + "".join(f"{s}\t{e}\t{e}\tK\t0x1\t{n}\tB\tgame\t1\t1\t1\t0\tp\n"
                                                           for s, e, n in rows))
        write(folder / "never_run.tsv", NR_HEADER + "".join(f"SJ\tB\tK\t0x1\t{n}\tgame\n" for n in never))

    def cli(self, *argv) -> tuple[int, str, str]:
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = oc.main([str(a) for a in argv])
        return code, out.getvalue(), err.getvalue()

    def rows(self) -> list[list[str]]:
        lines = (self.out / "coverage.tsv").read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines[0], "function\tfile\tline\tcovered_by\toriginal\tnote")
        return [line.split("\t") for line in lines[1:]]

    def run_cov(self, *argv) -> dict[str, list[str]]:
        code, _, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.out, *argv)
        self.assertEqual(code, 0, err)
        return {r[0]: r for r in self.rows()}


class ScannerTests(Case):
    def test_sites(self) -> None:
        """CV-1: one-line, multi-line parameters, a pointer return, after nested blocks, the last function's
        name and line; no site, no row."""
        self.assertEqual(oc.scan(SCANNED), [("f", 1), ("g", 5), ("h", 11)])
        self.assertEqual(oc.scan("int x(void) { return 1; }\n"), [])
        self.assertEqual(oc.scan(""), [])

    def test_not_sites(self) -> None:
        """CV-2: comments, strings, a character literal and preprocessor lines hold no site and no brace."""
        self.assertEqual(oc.scan(NOT_SITES), [("k", 13), ("m", 15)])

    # [ai-tooling #333] a name may be in two files
    def test_real_tree(self) -> None:
        """CV-T: the real src/: the total equals an independent count, and every site's function differs from the
        others of its file."""
        if not (REPO / "src").is_dir():
            self.skipTest("no src/")
        sites = oc.sites_of(oc.tree_sources(REPO))
        count = sum(len(re.findall(r"SJ_TRACE_FN\(\)\s*;", p.read_text(encoding="utf-8", errors="replace")))
                    for p in (REPO / "src").rglob("*.c"))
        self.assertGreaterEqual(count, 1)
        self.assertEqual(len(sites), count)
        self.assertEqual(len({s[:2] for s in sites}), count)
        self.assertTrue(all(re.fullmatch(r"[A-Za-z_]\w*", s[0]) for s in sites))


class ReportTests(Case):
    def test_covered(self) -> None:
        """CV-3: a name only in the last passing run is covered; one only in a failing run is not; one in both
        passing runs lists both."""
        self.source("src/a.c", "void f_last(void) { SJ_TRACE_FN(); }\nvoid f_fail(void) { SJ_TRACE_FN(); }\n"
                               "void f_both(void) { SJ_TRACE_FN(); }\n")
        self.suite([("r1", "pass", ["f_both"]), ("r2", "fail", ["f_fail", "f_both"]),
                    ("r3", "pass", ["f_both", "f_last"])])
        self.trace_map([], [])
        rows = self.run_cov()
        self.assertEqual({n: r[3] for n, r in rows.items()}, {"f_last": "r3", "f_fail": "-", "f_both": "r1,r3"})

    def test_stale_and_missing(self) -> None:
        """CV-4: a run listed pass whose compare.json now fails covers nothing; a missing functions.tsv is noted."""
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\nvoid g(void) { SJ_TRACE_FN(); }\n")
        self.suite([("stale", "fail", ["f"]), ("bare", "pass", None), ("good", "pass", ["g"])])
        self.trace_map([], [])
        code, out, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual({r[0]: r[3] for r in self.rows()}, {"f": "-", "g": "good"})
        self.assertIn("bare: no readable functions.tsv", err)
        self.assertNotIn("stale", err)

    def test_original_and_notes(self) -> None:
        """CV-5, CV-6: a name in two scenarios and both EXEs, sorted and once; the trace map's last row; notes."""
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\nvoid g(void) { SJ_TRACE_FN(); }\n"
                               "void h(void) { SJ_TRACE_FN(); }\nvoid i(void) { SJ_TRACE_FN(); }\n")
        self.suite([])
        self.trace_map([("zeta", "SJ", "f"), ("alpha", "SF3", "f"), ("zeta", "OTC", "f"), ("beta", "SJ", "g")],
                       ["h", "other"])
        rows = self.run_cov()
        self.assertEqual({n: (r[4], r[5]) for n, r in rows.items()},
                         {"f": ("alpha,zeta", "-"), "g": ("beta", "-"), "h": ("-", "never run"),
                          "i": ("-", "not in the trace map")})

    def test_without_trace_map(self) -> None:
        """CV-7: without SJ_decomp's trace map: a message, `unknown`, exit 0."""
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\n")
        self.suite([])
        code, out, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertIn("no trace map", err)
        self.assertEqual(self.rows(), [["f", "src/a.c", "1", "-", "unknown", "-"]])
        self.assertIn("not covered: f at src/a.c:1; original: unknown", out)

    def test_exact_output(self) -> None:
        """CV-10: coverage.tsv's bytes and stdout on a small case."""
        self.source("src/b/z.c", "void z(void) { SJ_TRACE_FN(); }\n")
        self.source("src/a.c", "void y(void)\n{\n    SJ_TRACE_FN();\n}\nvoid x(void) { SJ_TRACE_FN(); }\n")
        self.suite([("captain", "pass", ["x"])])
        self.trace_map([("captain", "SJ", "x"), ("intro", "SJ", "y")], ["z"])
        code, out, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual((self.out / "coverage.tsv").read_bytes(),
                         b"function\tfile\tline\tcovered_by\toriginal\tnote\n"
                         b"y\tsrc/a.c\t3\t-\tintro\t-\n"
                         b"x\tsrc/a.c\t5\tcaptain\tcaptain\t-\n"
                         b"z\tsrc/b/z.c\t1\t-\t-\tnever run\n")
        self.assertEqual(out, "traced functions 3 (3 sites): 1 covered, 2 not covered\n"
                              "not covered: y at src/a.c:3; original: intro\n"
                              "not covered: z at src/b/z.c:1; original: never run\n")

    # [ai-tooling #333]
    def shared_lines(self, *argv) -> list[str]:
        """Runs the tool; the `shared name` lines of its stdout, which must be its last ones."""
        code, out, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.out, *argv)
        self.assertEqual(code, 0, err)
        lines = out.splitlines()
        shared = [line for line in lines if line.startswith("shared name")]
        self.assertEqual(lines[len(lines) - len(shared):], shared)
        return shared

    # [ai-tooling #333]
    def two_files(self) -> None:
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\nvoid g(void) { SJ_TRACE_FN(); }\n")
        self.source("src/b.c", "\nvoid f(void) { SJ_TRACE_FN(); }\n")
        self.source("src/c.c", "void h(void) { SJ_TRACE_FN(); }\n")
        self.suite([("r", "pass", ["f", "g"])])
        self.trace_map([("r", "SJ", "f"), ("r", "SJ", "g"), ("r", "SJ", "h")], [])

    # [ai-tooling #333]
    def test_shared_name(self) -> None:
        """CV-13: a name in two files: both rows are covered and name the other; the other rows are not flagged."""
        self.two_files()
        self.assertEqual(self.shared_lines(), ["shared name: f at src/a.c:1, src/b.c:2; matched by name only"])
        self.assertEqual(self.rows(), [["f", "src/a.c", "1", "r", "r", "name shared with src/b.c:2"],
                                       ["g", "src/a.c", "2", "r", "r", "-"],
                                       ["f", "src/b.c", "2", "r", "r", "name shared with src/a.c:1"],
                                       ["h", "src/c.c", "1", "-", "r", "-"]])

    # [ai-tooling #333]
    def test_shared_by_three(self) -> None:
        """CV-14: three sites, covered by nothing: the flag follows the note and names the other two in order."""
        for rel in ("src/a.c", "src/b.c", "src/c.c"):
            self.source(rel, "void f(void) { SJ_TRACE_FN(); }\n")
        self.suite([])
        self.trace_map([], ["f"])
        self.assertEqual(self.shared_lines(),
                         ["shared name: f at src/a.c:1, src/b.c:1, src/c.c:1; matched by name only"])
        self.assertEqual([r[3:] for r in self.rows()],
                         [["-", "-", "never run; name shared with src/b.c:1, src/c.c:1"],
                          ["-", "-", "never run; name shared with src/a.c:1, src/c.c:1"],
                          ["-", "-", "never run; name shared with src/a.c:1, src/b.c:1"]])

    # [ai-tooling #333]
    def test_shared_name_files(self) -> None:
        """CV-15: --files flags a name shared with a file it leaves out, and only a name it selects."""
        self.two_files()
        self.assertEqual(self.shared_lines("--files", self.repo / "src" / "b.c"),
                         ["shared name: f at src/a.c:1, src/b.c:2; matched by name only"])
        self.assertEqual(self.rows(), [["f", "src/b.c", "2", "r", "r", "name shared with src/a.c:1"]])
        self.assertEqual(self.shared_lines("--files", self.repo / "src" / "c.c"), [])
        self.assertEqual(self.rows(), [["h", "src/c.c", "1", "-", "r", "-"]])

    def test_summary(self) -> None:
        """CV-11: no summary exits 2; a summary with no passing run leaves everything uncovered, exit 0."""
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\n")
        self.trace_map([], [])
        code, _, err = self.cli("--suite", self.tmp / "nosuite", "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn("no suite summary", err)
        self.assertFalse(self.out.exists())
        self.suite([("a", "fail", ["f"])])
        rows = self.run_cov()
        self.assertEqual(rows["f"][3], "-")

    def test_writes_only_out(self) -> None:
        """CV-12: nothing is written outside --out."""
        self.source("src/a.c", "void f(void) { SJ_TRACE_FN(); }\n")
        self.suite([("a", "pass", ["f"])])
        self.trace_map([("a", "SJ", "f")], [])
        before = snapshot(self.tmp)
        self.run_cov()
        after = {k: v for k, v in snapshot(self.tmp).items() if not (k == "cov" or k.startswith("cov/"))}
        self.assertEqual(after, before)
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), ["coverage.tsv"])


@unittest.skipUnless(shutil.which("git"), "git is needed")
class LimitTests(Case):
    def git(self, *args) -> str:
        return subprocess.run(["git", "-C", str(self.repo), "-c", "user.name=t", "-c", "user.email=t@example.com",
                               "-c", "commit.gpgsign=false", *args], capture_output=True, check=True,
                              text=True).stdout.strip()

    def setUp(self) -> None:
        super().setUp()
        self.repo.mkdir(parents=True)
        self.git("init", "-q")
        self.source("src/a.c", "void f1(void) { SJ_TRACE_FN(); }\n")
        self.source("src/n.c", "void untraced(void) { }\n")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "A")
        self.a = self.git("rev-parse", "HEAD")
        self.source("src/b.c", "void f2(void) { SJ_TRACE_FN(); }\n")
        self.source("src/a.c", "void f1(void) { SJ_TRACE_FN(); }\nvoid f3(void) { SJ_TRACE_FN(); }\n")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "B")
        self.b = self.git("rev-parse", "HEAD")
        self.suite([("s", "pass", ["f2"])])
        self.trace_map([], [])

    def test_range(self) -> None:
        """CV-8: A..B gives the functions B adds; A.. adds the working tree's; a bad revision exits 2."""
        rows = self.run_cov("--range", f"{self.a}..{self.b}")
        self.assertEqual({n: r[1:4] for n, r in rows.items()},
                         {"f3": ["src/a.c", "2", "-"], "f2": ["src/b.c", "1", "s"]})
        self.source("src/c.c", "void f4(void) { SJ_TRACE_FN(); }\n")
        rows = self.run_cov("--range", f"{self.a}..")
        self.assertEqual(sorted(rows), ["f2", "f3", "f4"])
        rows = self.run_cov("--range", f"{self.b}^..{self.b}")
        self.assertEqual(sorted(rows), ["f2", "f3"])
        for bad in ("nope..", f"{self.a}..nope", self.a, f"..{self.b}"):
            with self.subTest(bad=bad):
                code, _, err = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.tmp / "x",
                                        "--range", bad)
                self.assertEqual(code, 2, bad)
                self.assertTrue(err.startswith("oracle_coverage: "), err)
                self.assertFalse((self.tmp / "x").exists())

    # [ai-tooling #333]
    def test_shared_name_range(self) -> None:
        """CV-16: A..B takes the shared names from B, A.. from the working tree."""
        self.source("src/d.c", "void f5(void) { SJ_TRACE_FN(); }\n")
        self.source("src/e.c", "void f5(void) { SJ_TRACE_FN(); }\n")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "C")
        c = self.git("rev-parse", "HEAD")
        self.source("src/g.c", "void f5(void) { SJ_TRACE_FN(); }\n")
        note = "not in the trace map; name shared with "
        self.run_cov("--range", f"{self.b}..{c}")
        self.assertEqual([(r[1], r[5]) for r in self.rows()],
                         [("src/d.c", note + "src/e.c:1"), ("src/e.c", note + "src/d.c:1")])
        self.run_cov("--range", f"{self.b}..")
        self.assertEqual([(r[1], r[5]) for r in self.rows()],
                         [("src/d.c", note + "src/e.c:1, src/g.c:1"), ("src/e.c", note + "src/d.c:1, src/g.c:1"),
                          ("src/g.c", note + "src/d.c:1, src/e.c:1")])

    def test_files(self) -> None:
        """CV-9: --files keeps that file's sites; a missing path exits 2; --range with --files exits 2."""
        rows = self.run_cov("--files", self.repo / "src" / "a.c")
        self.assertEqual(sorted(rows), ["f1", "f3"])
        rows = self.run_cov("--files", self.repo / "src" / "a.c", self.repo / "src" / "b.c")
        self.assertEqual(sorted(rows), ["f1", "f2", "f3"])
        for argv in (("--files", self.repo / "src" / "absent.c"),
                     ("--files", self.repo / "src" / "a.c", "--range", f"{self.a}..")):
            with self.subTest(argv=argv):
                code, _, _ = self.cli("--suite", self.repo / "tmp" / "oracle" / "suite", "--out", self.tmp / "x", *argv)
                self.assertEqual(code, 2)
                self.assertFalse((self.tmp / "x").exists())


if __name__ == "__main__":
    unittest.main()
