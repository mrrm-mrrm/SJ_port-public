# [ai-tooling #85] [ai-tooling #86] [ai-tooling #110] [ai-tooling #112] [ai-tooling #384]
"""The shared mutation tool: one fixed operator set over the C sources a scope changed.

documents/process/TESTING.md §Mutation testing states how the process uses it: test strength is measured
once per scope, after its tasks, by the mutation audit (audit MANIFEST), which runs a seeded sample of each
module's mutants against one base commit and writes one scope summary; no task, review or handoff waits for
it, and no rate gates it. A single run (run) stays available for one module, with or without a rate.

  python tools/mutate.py list   [scope] [--ops OP,...]
  python tools/mutate.py show   ID [scope]
  python tools/mutate.py run    --preset P (--ctest REGEX | --exe "NAME [ARGS]")... [scope]
                                [--jobs N] [--out DIR] [--classify FILE] [--ids ID,...] [--game-dir DIR]
                                [--extra FILE [--extra-only]] [--sample N [--seed S]] [--raw] [--smoke]
                                [--controls N] [--sanitizer-pass]
  python tools/mutate.py audit  MANIFEST [--base REV] [--preset P] [--sample N] [--jobs N] [--controls N]
                                [--out DIR] [--no-sanitizer-pass] [--game-dir DIR | --no-game-dir] [--no-build]
  python tools/mutate.py report DIR [--classify FILE] [--min-rate PCT] [--raw]

Scope (list, show, run): --files PATH... (default: the .c files under src/ that differ from --base,
untracked ones included), narrowed by --functions NAME,..., --changed-functions (functions that touch a
line changed against --base), --changed-lines (mutants on such lines), --lines A-B. --base REV (default
HEAD) is the revision the working tree is diffed against: after a task commit, --base <commit>^ measures
that commit; a file absent at REV is all changed. list and run then drop every mutant whose lines call a
silent stub, before --ids and sampling: a function in src/**/*.c whose definition sits directly under a //
comment block containing "silent stub" (any case); none is left since #374. No test can see such a
call, so its mutants cannot be killed; the counts per stub go into the output. After that they drop every
CONST mutant whose edit starts inside the parentheses of a call to a fatal function (nested calls
included): proc_fatal, and every _Noreturn function in src/**/*.c whose body's last statement calls a fatal
function (error_exit, files_fatal_port, files_fatal_file), found to a fixpoint. Such a constant only shapes
the fatal's code or text, which C4's samples left surviving in 25 of 30 cases; the counts per fatal
function go into the output too.

Operators (operator set 1; every mutant lies inside a function body, preprocessor lines are never
mutated, inserted text adds no line, so __LINE__ never moves):
  CMP    comparison boundary: >= <-> >, <= <-> <
  EQ     equality flip: == <-> !=
  CONST  an integer constant +1 and -1 (not an array size in a declaration)
  OFF    +1 and -1 on an array index, and on a call argument, initializer element, assigned, initial or
         returned value that is a sum or difference without a constant term (a constant term is CONST's)
  NEG    a negated condition: the condition of if, while, do, for and ?:, and each operand of an && / ||
         chain
  DROP   one operand of an && / || chain dropped
  DEL    a call or assignment statement deleted (replaced by (void)0;)
  LOOP1  a loop stops after its first iteration
  LOOPE  a loop stops one iteration early: it breaks when its condition, taken one advance ahead, fails
         (loops with a side-effect-free condition and an advance of one variable it reads)
  LOOPS  a loop skips its first iteration (for loops; while and do loops whose last statement is the
         advance)
  STORE  a whole-word store in place of a masked store: &= or |= -> =
  MASK   a replaced bit mask: the constant operand M of & | ^ &= |= ^= -> ~(M) and (M) << 1
A mutant id is <OP>-<8 hex digits>, a hash of the file, the function, the operator, the mutated line's
text and the change, so it is stable across runs and survives edits elsewhere in the file.

run: the preset's tree (build/<P>) must be configured; the targets the tests need are brought up to date
with ninja first (--no-build skips that). Then the unmodified code must be green: the selected tests through
ctest in build/<P>, which also runs their fixtures (tools.fmt_pictures_dump with SJPORT_GAME_DIR), and the
same tests through this tool's harness in every worker. Each mutant is compiled from a copy in
<out>/workers/w<N>/ with the preset's own compile command (warnings not fatal, no debug information,
/Brepro), linked with the preset's own link commands and tools/mutate_nodialog.c's hook, which keeps the
C runtime's modal dialogs and Windows Error Reporting off the desktop and makes stdout unbuffered, and run
beside copies of build/<P>/bin's DLLs (SDL3.dll), headless (SDL_VIDEO_DRIVER=dummy,
SDL_FILE_DIALOG_DRIVER=none, SDL_AUDIO_DRIVER=dummy: no music on the machine's device), with the test's own
scratch folder and program path (SJPORT_TEST_SCRATCH, SJPORT_TEST_PROGRAM) moved into the worker folder
([ai-tooling #384]). Every worker proves the hook with a probe:
linked with it, the probe starts with the dialogs off and its stdout line arrives before its stderr marker;
without it, neither. A mutant whose object equals the unmodified one is a no-op.

Time limit: a test's limit on a mutant is min(TIMEOUT, max(10 s, 1.25 x B + 5 s)), TIMEOUT its CTest
TIMEOUT and B its slowest run so far under the run's own load: the slowest worker baseline at first, raised
by every later run whose outcome equals the baseline (a survivor's tests, the tests before a kill, the
controls). Stop at the first failing case: a test whose command is one of its utest executables, whose
outcome is its exit code's (no PASS_REGULAR_EXPRESSION, SKIP_RETURN_CODE or SKIP_REGULAR_EXPRESSION, WILL_FAIL
off) and whose every worker baseline passed with utest's "Running N test cases." line and no "[  FAILED  ]"
line, is read line by line and its process tree killed at the first "[  FAILED  ]" line: utest prints it
after the case ends and exits with the number of failed cases, so that test fails and the mutant is killed.
Any other test runs whole. Controls (--controls N, default 2, 0 for none): N jobs spread over the queue, the
first at its head, link every test executable with the unmodified objects and run every selected test; a
control is green when every outcome equals the baseline. A control that is not green means the limits or
the tests do not hold under this load: the run writes its results and exits 3.

Results: killed (a test's outcome differs from the baseline), timeout (counted as killed), survived,
build-error and no-op (both excluded from the rate), and harness-error: the harness itself failed on the
mutant (a locked file, or a compiler, linker or test that does not start), which says nothing about the
mutant. Such a mutant is tried again up to 3 times after a growing pause; if it still fails it is excluded
from the rate, counted, listed in the report and printed as it happens. It is never a build error and never
a kill. results.json keeps every test run of a mutant (test, outcome, seconds, limit, stopped) and the
run's machine, setup, mutant-phase, worker and timeout minutes; the report adds the time limits per test.

Sampling (--sample N [--seed S]): N of the scope's mutants, one from every function that has any and the rest
spread over the functions in proportion to their mutant counts (when N is under the number of functions, the
largest ones get one each); all of them when N is not below their number. The seed defaults to a hash of the
scope's sorted mutant ids, so the same source gives the same sample. The sample's size, the population and
the seed go into results.json's meta and the report.

Raw rate (--raw): the gate is the raw kill rate alone, (killed + timeout) / (killed + timeout + survived). No
survivor needs a class and none is excluded as equivalent. --smoke is --sample 150 --raw --min-rate 70; an
explicit --sample or --min-rate beside it wins.

Classification (--classify FILE): one survivor per line, either "<ID> <class> <reason>" or the line this
tool prints, "- `<ID>` [<class>: <reason>] ...". Classes: equivalent (no input can tell it from the original;
excluded from the rate), no-seam (no test can reach it), accepted (an accepted risk). A reason has no "]".

Ad-hoc mutants (--extra FILE, a JSON list of {"name", "file", "old", "new"}, old occurring exactly once in
file): a reviewer's probes beyond the operator set, run through the same harness (baseline, hook, DLLs),
reported apart as ADHOC-<name> notes and never counted in the rate; --extra-only runs only them.

Sanitizer pass (run --sanitizer-pass; on in audit unless --no-sanitizer-pass): after a complete run whose
controls are green, in a preset other than clang-cl-asan-ubsan, its CMP, OFF, LOOP1, LOOPE and LOOPS
survivors (never an ADHOC mutant) are rerun under clang-cl-asan-ubsan into <out>/sanitizer, with the same
tests, no controls and at most 2 workers. A rerun kill counts as killed by the sanitizer pass (the kill
detail prefers a sanitizer report's line); a timeout under the slower build is listed and not counted. The
main counts and raw rate stay as they are; the paste block adds the pass's counts and the raw kill rate
with these kills, and results.json's meta its "sanitizer" entry. An inner baseline that is not green
makes the command exit 3, another inner setup error 2.

Audit (audit MANIFEST): a JSON object {"base": REV, "modules": [{"name", "files", "ctest" | "exe"}, ...]},
names of letters, digits, '_', '.' and '-', unique; files are .c files; ctest and exe non-empty lists.
--base overrides the manifest's base, which is resolved once. Each module is a run with --changed-functions
--base <that commit> --sample N (150) --raw, the sanitizer pass, --controls and --jobs as given, into
<out>/<name> (default out tmp/mutate/audit), in manifest order, with no rate gate. The scope summary,
<out>/summary.md (printed) and summary.json, has a row per module (tests, population, sample and seed,
killed and timeouts, survived, build errors, no-ops and harness errors, raw rate, sanitizer pass, controls,
machine minutes), up to ten weakest functions across the scope and each module's survivors. A module
without a mutant is a row "no mutant"; a module setup error is a row with its code and the audit goes on;
an interrupted module ends the audit.

Exit codes: 0 the mechanical gate holds (kill rate >= --min-rate, default 90, and no survivor unclassified;
with --raw the raw rate alone, and --smoke's default rate is 70);
1 it does not, or the run was incomplete (stderr "incomplete run"); 2 a setup problem (a scope without
mutants included, "the scope has no mutant"; a --base that names no commit); 3 the unmodified baseline or a
control is not green (report on such a run exits 3 too). audit exits with its modules' largest code: 3 a
baseline, control or sanitizer baseline that is not green, 2 a module setup error or a bad manifest, 1 an
incomplete or interrupted run, 0 otherwise; a low rate never changes it, and report on a module's folder
ignores the rate too. Standard library only.
"""
from __future__ import annotations

import argparse
import bisect
import collections
import concurrent.futures
import dataclasses
import difflib
import filecmp
import hashlib
import json
import os
import pathlib
import queue
import re
import shutil
import subprocess
import sys
import threading
import time
from collections.abc import Iterable, Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
HOOK_SOURCE = REPO / "tools" / "mutate_nodialog.c"
DEVPROMPT = REPO / ".claude" / "skills" / "sj-build" / "devprompt.cmd"
DEFAULT_GAME_DIR = REPO.parent / "SJ_decomp" / "work" / "game" / "SPELLJAM"
OPERATOR_SET = 1
OPERATORS = {
    "CMP": "comparison boundary: >= <-> >, <= <-> <",
    "EQ": "equality flip: == <-> !=",
    "CONST": "integer constant +1 and -1",
    "OFF": "+1 and -1 on an index, or on a sum or difference without a constant term",
    "NEG": "negated condition, or negated operand of an && / || chain",
    "DROP": "operand of an && / || chain dropped",
    "DEL": "call or assignment statement deleted",
    "LOOP1": "loop stops after its first iteration",
    "LOOPE": "loop stops one iteration early",
    "LOOPS": "loop skips its first iteration",
    "STORE": "whole-word store in place of a masked store (&= or |= -> =)",
    "MASK": "bit mask M replaced by ~(M) and by (M) << 1",
}
OP_ORDER = {name: i for i, name in enumerate(OPERATORS)}
CLASSES = ("equivalent", "no-seam", "accepted")
ID_RE = re.compile(r"\b((?:%s)-[0-9a-f]{8}(?:-\d+)?)\b" % "|".join(OPERATORS))
STATUSES = ("killed", "timeout", "survived", "build-error", "no-op", "harness-error")
DEFAULT_MIN_RATE = 90.0
SMOKE_SAMPLE, SMOKE_MIN_RATE = 150, 70.0  # --smoke: a single run's sampled check with a rate
DEFAULT_CONTROLS = 2  # [ai-tooling #110] control jobs of the unmodified code per run (--controls)
FATAL_ROOT = "proc_fatal"  # [ai-tooling #112] TA-1.0.1.1 §4.2's single fatal exit
SANITIZER_PRESET = "clang-cl-asan-ubsan"  # [ai-tooling #112] the sanitizer pass's preset (TA-1.0.1 AD-2)
SANITIZER_OPS = ("CMP", "OFF", "LOOP1", "LOOPE", "LOOPS")  # [ai-tooling #112] survivors the pass reruns
SANITIZER_JOBS = 2  # [ai-tooling #112] the pass's workers at most: sanitizer suites run about twice as slow
SANITIZER_LINE = re.compile(r"AddressSanitizer|UndefinedBehaviorSanitizer|runtime error:")  # a sanitizer report
UBSAN_PATH = re.compile(r"^\S*[\\/](?=[^\\/\s]+:\d+:\d+: runtime error:)")  # a UBSan line's folder
AUDIT_PRESET = "msvc-release"  # [ai-tooling #112] audit's default preset: CP_112 D-8, TESTING.md §Mutation testing
AUDIT_SAMPLE = 150  # [ai-tooling #112] audit's sample per module
MODULE_NAME = re.compile(r"[A-Za-z0-9_.-]+")  # [ai-tooling #112] an audit module's name
STOP_LINE = re.compile(r"^(?:\x1b\[[0-9;]*m)?\[  FAILED  \]", re.M)  # utest's failed-case line, colours or not
UTEST_HEADER = re.compile(r"\[==========\](?:\x1b\[[0-9;]*m)? Running \d+ test cases\.")
SILENT_STUB = re.compile(r"silent stub", re.I)  # the marker of a silent stub's comment block
HARNESS_RETRIES = 3  # tries of a mutant after the first, when the harness itself failed on it
HARNESS_PAUSE = 0.5  # seconds before a retry, times the retry's number
# [DR-1.0.1 #374] The dummy audio driver too: Mel plays through any device lib_init opens (a test's own
# ENVIRONMENT still wins, env.update(spec.env)).
HEADLESS = {"SDL_VIDEO_DRIVER": "dummy", "SDL_FILE_DIALOG_DRIVER": "none", "SDL_AUDIO_DRIVER": "dummy"}
SEM_FAILCRITICALERRORS, SEM_NOGPFAULTERRORBOX, SEM_NOOPENFILEERRORBOX = 0x1, 0x2, 0x8000
NO_DIALOG_MODE = SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX
CREATE_NO_WINDOW, CREATE_DEFAULT_ERROR_MODE = 0x08000000, 0x04000000
COUNTER = "sjmut_k"


class SetupError(Exception):
    """The run cannot be set up or its baseline is not green; main() prints it and exits 2 or 3."""

    def __init__(self, message: str, code: int = 2) -> None:
        super().__init__(message)
        self.code = code


class NoMutant(SetupError):
    """[ai-tooling #112] The scope has no mutant: run exits 2 on it, audit makes it a row "no mutant"."""


class HarnessFault(Exception):
    """The harness could not build or run a mutant (a process that does not start, a locked linker input).

    Like an OSError inside Worker.mutant it says nothing about the mutant: Worker.attempt tries the mutant
    again and then records harness-error.
    """


# == lexer =========================================================================================
@dataclasses.dataclass(frozen=True)
class Tok:
    kind: str  # id, num, str, chr, op
    text: str
    start: int
    end: int


_LEX = re.compile(
    r"""
    (?P<nl>\n)
  | (?P<ws>[ \t\f\v\r]+)
  | (?P<lc>//(?:[^\n\\]|\\.)*)
  | (?P<bc>/\*.*?\*/)
  | (?P<str>(?:u8|[uUL])?"(?:[^"\\\n]|\\.)*")
  | (?P<chr>[uUL]?'(?:[^'\\\n]|\\.)*')
  | (?P<num>\.?[0-9](?:[eEpP][+-]|[0-9A-Za-z_.'])*)
  | (?P<id>[A-Za-z_][A-Za-z0-9_]*)
  | (?P<op>>>=|<<=|\.\.\.|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&^|]=|\#\#|[-+*/%&^|~!<>=?:;,.()\[\]{}\#\\@$`])
    """,
    re.S | re.X,
)
_DIRECTIVE = re.compile(r"#(?:\\\r?\n|/\*.*?\*/|[^\n])*", re.S)
_INT = re.compile(r"^(0[xX][0-9a-fA-F']+|0[bB][01']+|[0-9][0-9']*)([uUlL]*)$")
OPEN = {"(", "[", "{"}
CLOSE = {")": "(", "]": "[", "}": "{"}
KEYWORDS = {
    "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum",
    "extern", "float", "for", "goto", "if", "inline", "int", "long", "register", "restrict", "return",
    "short", "signed", "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned", "void",
    "volatile", "while", "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic", "_Imaginary",
    "_Noreturn", "_Static_assert", "_Thread_local", "static_assert",
}
DECL_START = {
    "auto", "char", "const", "double", "enum", "extern", "float", "inline", "int", "long", "register",
    "short", "signed", "static", "struct", "typedef", "union", "unsigned", "void", "volatile", "_Alignas",
    "_Atomic", "_Bool", "_Complex", "_Static_assert", "_Thread_local", "static_assert",
}
ASSIGN = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="}


def lex(text: str, name: str = "<source>") -> list[Tok]:
    """C tokens without whitespace, comments and preprocessor directives."""
    toks: list[Tok] = []
    pos, n, line_start = 0, len(text), True
    while pos < n:
        if line_start and text[pos] == "#":
            m = _DIRECTIVE.match(text, pos)
            pos = m.end()
            continue
        m = _LEX.match(text, pos)
        if m is None:
            raise SetupError(f"{name}:{text.count(chr(10), 0, pos) + 1}: cannot read {text[pos]!r}")
        kind = m.lastgroup
        if kind == "nl":
            line_start = True
        elif kind not in ("ws", "lc", "bc"):
            line_start = False
            toks.append(Tok(kind, m.group(), m.start(), m.end()))
        pos = m.end()
    return toks


def match_brackets(toks: Sequence[Tok], name: str = "<source>") -> dict[int, int]:
    stack: list[int] = []
    match: dict[int, int] = {}
    for i, t in enumerate(toks):
        if t.kind != "op":
            continue
        if t.text in OPEN:
            stack.append(i)
        elif t.text in CLOSE:
            if not stack or toks[stack[-1]].text != CLOSE[t.text]:
                raise SetupError(f"{name}: unbalanced {t.text!r} at offset {t.start}")
            j = stack.pop()
            match[i], match[j] = j, i
    if stack:
        raise SetupError(f"{name}: unbalanced {toks[stack[-1]].text!r} at offset {toks[stack[-1]].start}")
    return match


# == structure =====================================================================================
@dataclasses.dataclass
class Stmt:
    kind: str  # block, if, for, while, do, switch, label, return, break, continue, goto, decl, expr, empty
    first: int  # token index
    last: int  # token index, inclusive (the ';' or '}' that ends it)
    cond: tuple[int, int] | None = None  # the parentheses of if, while, do, switch, for
    body: Stmt | None = None
    orelse: Stmt | None = None
    children: list[Stmt] = dataclasses.field(default_factory=list)
    clauses: tuple[tuple[int, int], ...] | None = None  # a for header's three token ranges [a, b)


@dataclasses.dataclass
class Function:
    name: str
    name_tok: int
    open: int
    close: int
    body: Stmt


class Source:
    """One C file: its tokens, functions and statements."""

    def __init__(self, text: str, rel: str) -> None:
        self.text, self.rel = text, rel
        self.toks = lex(text, rel)
        self.match = match_brackets(self.toks, rel)
        self.newlines = [i for i, c in enumerate(text) if c == "\n"]
        self.functions = [Function(name, k, o, c, self.block(o)) for name, k, o, c in self._function_spans()]

    # -- positions
    def line_of(self, offset: int) -> int:
        return bisect.bisect_left(self.newlines, offset) + 1

    def line_text(self, line: int) -> str:
        start = self.newlines[line - 2] + 1 if line > 1 else 0
        end = self.newlines[line - 1] if line - 1 < len(self.newlines) else len(self.text)
        return self.text[start:end]

    def span(self, a: int, b: int) -> tuple[int, int]:
        """Character offsets of tokens [a, b)."""
        return self.toks[a].start, self.toks[b - 1].end

    def tok_text(self, a: int, b: int) -> str:
        s, e = self.span(a, b)
        return self.text[s:e]

    # -- token walks
    def top(self, a: int, b: int) -> Iterable[int]:
        """Token indices in [a, b) at bracket depth 0 (an open bracket is yielded, its contents not)."""
        i = a
        while i < b:
            yield i
            if self.toks[i].text in OPEN and self.toks[i].kind == "op":
                i = self.match[i]
            i += 1

    def split(self, a: int, b: int, seps: set[str]) -> list[tuple[int, int]]:
        parts, start = [], a
        for k in self.top(a, b):
            if self.toks[k].kind == "op" and self.toks[k].text in seps:
                parts.append((start, k))
                start = k + 1
        parts.append((start, b))
        return parts

    def is_binary(self, k: int, a: int) -> bool:
        """True when the operator at k has a left operand (k > a)."""
        if k <= a:
            return False
        p = self.toks[k - 1]
        return p.kind in ("id", "num", "str", "chr") and p.text not in KEYWORDS or p.text in (")", "]", "++", "--")

    def looks_like_type(self, a: int, b: int) -> bool:
        """True when tokens [a, b) read as a type name (a cast's contents)."""
        words = [t for t in self.toks[a:b]]
        if not words or any(t.kind not in ("id", "op") for t in words):
            return False
        if any(t.kind == "op" and t.text != "*" for t in words):
            return False
        ids = [t for t in words if t.kind == "id"]
        if not ids:
            return False
        if all(t.text in DECL_START for t in ids):
            return True
        return len(ids) == 1 or all(t.text in DECL_START for t in ids[:-1]) or ids[0].text in ("struct", "union", "enum")

    # -- functions and statements
    def _function_spans(self) -> list[tuple[str, int, int, int]]:
        out, i, toks = [], 0, self.toks
        while i < len(toks):
            t = toks[i]
            if t.kind == "op" and t.text == "{":
                close = self.match[i]
                if i >= 1 and toks[i - 1].text == ")":
                    lp = self.match[i - 1]
                    if lp >= 1 and toks[lp - 1].kind == "id" and toks[lp - 1].text not in KEYWORDS:
                        out.append((toks[lp - 1].text, lp - 1, i, close))
                i = close + 1
                continue
            if t.kind == "op" and t.text in ("(", "["):
                i = self.match[i] + 1
                continue
            i += 1
        return out

    def block(self, open_i: int) -> Stmt:
        close = self.match[open_i]
        children, i = [], open_i + 1
        while i < close:
            st = self.stmt(i, close)
            children.append(st)
            i = st.last + 1
        return Stmt("block", open_i, close, children=children)

    def _semicolon(self, i: int, limit: int) -> int:
        for k in self.top(i, limit):
            if self.toks[k].kind == "op" and self.toks[k].text == ";":
                return k
        raise SetupError(f"{self.rel}:{self.line_of(self.toks[i].start)}: no ';' ends this statement")

    def stmt(self, i: int, limit: int) -> Stmt:
        toks, t = self.toks, self.toks[i]
        x = t.text
        if t.kind == "op" and x == "{":
            return self.block(i)
        if t.kind == "op" and x == ";":
            return Stmt("empty", i, i)
        if t.kind == "id":
            if x == "if":
                lp, rp = i + 1, self.match[i + 1]
                then = self.stmt(rp + 1, limit)
                k = then.last + 1
                if k < limit and toks[k].text == "else":
                    orelse = self.stmt(k + 1, limit)
                    return Stmt("if", i, orelse.last, cond=(lp, rp), body=then, orelse=orelse)
                return Stmt("if", i, then.last, cond=(lp, rp), body=then)
            if x in ("while", "switch"):
                lp, rp = i + 1, self.match[i + 1]
                body = self.stmt(rp + 1, limit)
                return Stmt(x, i, body.last, cond=(lp, rp), body=body)
            if x == "for":
                lp, rp = i + 1, self.match[i + 1]
                parts = self.split(lp + 1, rp, {";"})
                if len(parts) != 3:
                    raise SetupError(f"{self.rel}:{self.line_of(t.start)}: a for header without two ';'")
                body = self.stmt(rp + 1, limit)
                return Stmt("for", i, body.last, cond=(lp, rp), body=body, clauses=tuple(parts))
            if x == "do":
                body = self.stmt(i + 1, limit)
                k = body.last + 1
                if k >= limit or toks[k].text != "while":
                    raise SetupError(f"{self.rel}:{self.line_of(t.start)}: do without while")
                lp, rp = k + 1, self.match[k + 1]
                return Stmt("do", i, rp + 1, cond=(lp, rp), body=body)
            if x in ("case", "default"):
                k, depth = i + 1, 0
                while k < limit:
                    tx = toks[k]
                    if tx.kind == "op" and tx.text in OPEN:
                        k = self.match[k] + 1
                        continue
                    if tx.text == "?":
                        depth += 1
                    elif tx.text == ":":
                        if depth == 0:
                            break
                        depth -= 1
                    k += 1
                return Stmt("label", i, k)
            if x in ("return", "break", "continue", "goto"):
                return Stmt(x, i, self._semicolon(i, limit))
            if x not in KEYWORDS and i + 1 < limit and toks[i + 1].text == ":":
                return Stmt("label", i, i + 1)
        semi = self._semicolon(i, limit)
        return Stmt("decl" if self.is_decl(i, semi) else "expr", i, semi)

    def is_decl(self, i: int, semi: int) -> bool:
        t0 = self.toks[i]
        if t0.text in DECL_START:
            return True
        if t0.kind != "id" or t0.text in KEYWORDS:
            return False
        j = i + 1
        while j < semi and self.toks[j].text == "*":
            j += 1
        if j >= semi or self.toks[j].kind != "id" or self.toks[j].text in KEYWORDS:
            return False
        if j == i + 1:
            return True
        return self.toks[j + 1].text in ("=", ";", ",", "[")

    def walk(self, st: Stmt) -> Iterable[Stmt]:
        yield st
        for child in st.children:
            yield from self.walk(child)
        for sub in (st.body, st.orelse):
            if sub is not None:
                yield from self.walk(sub)


# == mutants =======================================================================================
@dataclasses.dataclass
class Mutant:
    id: str
    op: str
    file: str
    function: str
    line: int
    end_line: int
    before: str
    after: str
    edits: tuple[tuple[int, int, str], ...]

    def apply(self, text: str) -> str:
        for s, e, rep in sorted(self.edits, reverse=True):
            text = text[:s] + rep + text[e:]
        return text

    def describe(self) -> str:
        return f"{self.file}:{self.line} {self.function}: `{self.before}` → `{self.after}`"


@dataclasses.dataclass
class _Raw:
    op: str
    function: str
    edits: tuple[tuple[int, int, str], ...]
    primary: tuple[int, int]  # character offsets the id's context and the line come from
    before: str | None = None  # a display text for insertions
    after: str | None = None


def collapse(s: str) -> str:
    return " ".join(s.split())


def _keep_lines(removed: str, replacement: str) -> str:
    """The replacement plus the removed text's newlines, so every later line keeps its number."""
    return replacement + "\n" * removed.count("\n")


def _format_int(text: str, delta: int) -> str | None:
    m = _INT.match(text)
    if not m:
        return None
    digits, suffix = m.group(1).replace("'", ""), m.group(2)
    low = digits.lower()
    if low.startswith("0x"):
        value, base = int(digits[2:], 16), "x"
    elif low.startswith("0b"):
        value, base = int(digits[2:], 2), "b"
    elif len(digits) > 1 and digits.startswith("0"):
        value, base = int(digits, 8), "o"
    else:
        value, base = int(digits), "d"
    new = value + delta
    if new < 0:
        return "(-1)" if new == -1 else f"({new})"
    if base == "x":
        width = len(digits) - 2
        body = format(new, "X" if not any(c in "abcdef" for c in digits[2:]) else "x").rjust(width, "0")
        return digits[:2] + body + suffix
    if base == "b":
        return digits[:2] + format(new, "b") + suffix
    if base == "o":
        return "0" + format(new, "o") + suffix
    return str(new) + suffix


class Generator:
    """Every mutant of one function, in source order."""

    def __init__(self, src: Source, fn: Function) -> None:
        self.src, self.fn = src, fn
        self.toks = src.toks
        self.out: list[_Raw] = []
        self.excluded: set[int] = set()  # token indices inside a declaration's array size
        self.slots: list[tuple[int, int, str]] = []  # (a, b, kind): arg, init, rhs, return, index
        self.conditions: list[tuple[int, int]] = []  # control and ?: conditions
        self.groups: list[tuple[int, int]] = []  # grouping parentheses' contents
        self.loops: list[Stmt] = []
        self.statements = list(src.walk(fn.body))

    # -- collection
    def collect(self) -> None:
        src = self.src
        for st in self.statements:
            if st.kind in ("for", "while", "do"):
                self.loops.append(st)
            if st.kind in ("if", "while", "do") and st.cond:
                self.conditions.append((st.cond[0] + 1, st.cond[1]))
            if st.kind == "for" and st.clauses and st.clauses[1][0] < st.clauses[1][1]:
                self.conditions.append(st.clauses[1])
            if st.kind == "return" and st.first + 1 < st.last:
                self.slots.append((st.first + 1, st.last, "return"))
            if st.kind == "expr":
                for k in src.top(st.first, st.last):
                    if self.toks[k].kind == "op" and self.toks[k].text in ASSIGN:
                        self.slots.append((k + 1, st.last, "rhs"))
                        break
            if st.kind == "decl":
                for a, b in src.split(st.first, st.last, {","}):
                    eq = next((k for k in src.top(a, b) if self.toks[k].text == "="), None)
                    for k in src.top(a, eq if eq is not None else b):
                        if self.toks[k].text == "[":
                            self.excluded.update(range(k, src.match[k] + 1))
                    if eq is not None and eq + 1 < b:
                        if self.toks[eq + 1].text != "{":
                            self.slots.append((eq + 1, b, "init"))
        for k in range(self.fn.open + 1, self.fn.close):
            t = self.toks[k]
            if t.kind != "op" or t.text not in OPEN:
                continue
            end = src.match[k]
            if t.text == "[":
                if k not in self.excluded and k + 1 < end:
                    self.slots.append((k + 1, end, "index"))
            elif t.text == "{":
                if self.toks[k - 1].text == "=" and k not in self.excluded:
                    self._initializer(k)
            else:
                prev = self.toks[k - 1]
                if prev.kind == "id" and prev.text in ("if", "while", "for", "switch", "sizeof", "_Alignof"):
                    continue
                if self._is_call(k):
                    for a, b in src.split(k + 1, end, {","}):
                        if a < b:
                            self.slots.append((a, b, "arg"))
                elif k + 1 < end and not src.looks_like_type(k + 1, end):
                    self.groups.append((k + 1, end))
        for a, b in [(a, b) for a, b, _ in self.slots] + self.groups:
            q = next((k for k in src.top(a, b) if self.toks[k].text == "?"), None)
            if q is not None and q > a:
                self.conditions.append((a, q))

    def _initializer(self, k: int) -> None:
        """The elements of the brace initializer opening at k, nested ones included, as slots."""
        src, toks = self.src, self.toks
        for a, b in src.split(k + 1, src.match[k], {","}):
            if a >= b:
                continue
            if toks[a].text == "{":
                self._initializer(a)
                continue
            if toks[a].text in (".", "["):
                eq = next((j for j in src.top(a, b) if toks[j].text == "="), None)
                if eq is None or eq + 1 >= b:
                    continue
                if toks[eq + 1].text == "{":
                    self._initializer(eq + 1)
                    continue
                a = eq + 1
            self.slots.append((a, b, "init"))

    # -- emit helpers
    def add(self, op: str, edits: Sequence[tuple[int, int, str]], primary: tuple[int, int] | None = None,
            before: str | None = None, after: str | None = None) -> None:
        edits = tuple(sorted(edits))
        self.out.append(_Raw(op, self.fn.name, edits, primary or (edits[0][0], edits[0][1]), before, after))

    def replace(self, op: str, a: int, b: int, text: str) -> None:
        s, e = self.src.span(a, b)
        self.add(op, [(s, e, text)])

    # -- operators
    def run(self) -> list[_Raw]:
        self.collect()
        self.token_ops()
        self.offsets()
        self.chains()
        self.deletions()
        self.loop_ops()
        seen, unique = set(), []
        for r in self.out:
            key = (r.op, r.edits)
            if key not in seen:
                seen.add(key)
                unique.append(r)
        return unique

    def token_ops(self) -> None:
        toks, src = self.toks, self.src
        boundary = {">=": ">", ">": ">=", "<=": "<", "<": "<="}
        flip = {"==": "!=", "!=": "=="}
        for k in range(self.fn.open + 1, self.fn.close):
            t = toks[k]
            if t.kind == "op":
                if t.text in boundary:
                    self.replace("CMP", k, k + 1, boundary[t.text])
                elif t.text in flip:
                    self.replace("EQ", k, k + 1, flip[t.text])
                elif t.text in ("&=", "|="):
                    self.replace("STORE", k, k + 1, "=")
                if t.text in ("|", "^", "&=", "|=", "^=") or (t.text == "&" and src.is_binary(k, self.fn.open + 1)):
                    self.mask(k)
            elif t.kind == "num" and k not in self.excluded:
                for delta in (1, -1):
                    new = _format_int(t.text, delta)
                    if new is not None:
                        self.replace("CONST", k, k + 1, new)

    def mask(self, k: int) -> None:
        toks = self.toks
        a = k + 1
        b = a + 1 if toks[a].text == "~" else a
        operand = toks[b]
        constant = operand.kind == "num" and _INT.match(operand.text) or (
            operand.kind == "id" and re.fullmatch(r"[A-Z][A-Z0-9_]*", operand.text) is not None)
        if not constant or toks[b + 1].text in ("(", "[", "->", ".", "++", "--"):
            return
        m = self.src.tok_text(a, b + 1)
        self.replace("MASK", a, b + 1, f"(~({m}))")
        self.replace("MASK", a, b + 1, f"(({m}) << 1)")

    def _sum_without_constant(self, a: int, b: int, index: bool) -> bool:
        src, toks = self.src, self.toks
        if a >= b:
            return False
        additive = []
        for k in src.top(a, b):
            t = toks[k]
            if t.kind != "op" or t.text in OPEN:
                continue
            if t.text in ("+", "-"):
                if src.is_binary(k, a):
                    additive.append(k)
            elif t.text == "&":
                if src.is_binary(k, a):
                    return False
            elif t.text not in ("*", "/", "%", "->", ".", "!", "~", "++", "--"):
                return False
        if not additive and not index:
            return False
        for s, e in zip([a] + [k + 1 for k in additive], additive + [b]):
            if e - s == 1 and toks[s].kind == "num" and _INT.match(toks[s].text):
                return False
        return True

    def offsets(self) -> None:
        for a, b, kind in self.slots:
            if self._sum_without_constant(a, b, kind == "index"):
                inner = self.src.tok_text(a, b)
                self.replace("OFF", a, b, f"({inner}) + 1")
                self.replace("OFF", a, b, f"({inner}) - 1")

    def chains(self) -> None:
        src, toks = self.src, self.toks
        for a, b in self.conditions:
            self.replace("NEG", a, b, f"!({src.tok_text(a, b)})")
        candidates = list(dict.fromkeys(self.conditions + [(a, b) for a, b, _ in self.slots] + self.groups))
        for a, b in candidates:
            tops = [k for k in src.top(a, b) if toks[k].kind == "op"]
            if any(toks[k].text in ("?", ",") or toks[k].text in ASSIGN for k in tops):
                continue
            ors = [k for k in tops if toks[k].text == "||"]
            seps = ors or [k for k in tops if toks[k].text == "&&"]
            if not seps:
                continue
            operands = list(zip([a] + [k + 1 for k in seps], seps + [b]))
            for i, (s, e) in enumerate(operands):
                self.replace("NEG", s, e, f"!({src.tok_text(s, e)})")
                if i + 1 < len(operands):
                    cs, ce = toks[s].start, toks[operands[i + 1][0]].start
                else:
                    cs, ce = toks[operands[i - 1][1] - 1].end, toks[e - 1].end
                self.add("DROP", [(cs, ce, _keep_lines(src.text[cs:ce], ""))], primary=src.span(s, e))

    def _is_call(self, k: int) -> bool:
        """True when the '(' at k opens a call's arguments."""
        src, toks = self.src, self.toks
        prev = toks[k - 1]
        if prev.kind == "id":
            return prev.text not in KEYWORDS
        if prev.text == "]":
            return True
        if prev.text == ")":
            return not src.looks_like_type(src.match[k - 1] + 1, k - 1)
        return False

    def deletions(self) -> None:
        src, toks = self.src, self.toks
        for st in self.statements:
            if st.kind != "expr":
                continue
            tops = list(src.top(st.first, st.last))
            effect = any(toks[k].kind == "op" and (toks[k].text in ASSIGN or toks[k].text in ("++", "--")) for k in tops)
            call = any(toks[k].kind == "op" and toks[k].text == "(" and k > st.first and self._is_call(k) for k in tops)
            if not (effect or call):
                continue
            s, e = src.span(st.first, st.last + 1)
            self.add("DEL", [(s, e, _keep_lines(src.text[s:e], "(void)0;"))])

    # -- loops
    def _advance(self, a: int, b: int) -> tuple[str, str] | None:
        """(variable, its value after the advance) for tokens [a, b) of one advance, or None."""
        toks = self.toks
        texts = [t.text for t in toks[a:b]]
        if not texts:
            return None
        if len(texts) == 2 and toks[a].kind == "id" and texts[1] in ("++", "--"):
            return texts[0], f"{texts[0]} {'+' if texts[1] == '++' else '-'} 1"
        if len(texts) == 2 and toks[a + 1].kind == "id" and texts[0] in ("++", "--"):
            return texts[1], f"{texts[1]} {'+' if texts[0] == '++' else '-'} 1"
        if len(texts) >= 3 and toks[a].kind == "id" and texts[1] in ("=", "+=", "-="):
            if any(toks[k].text in ASSIGN or toks[k].text in ("++", "--", ",") for k in self.src.top(a + 2, b)):
                return None
            value = self.src.tok_text(a + 2, b)
            if texts[1] == "=":
                return texts[0], f"({value})"
            return texts[0], f"{texts[0]} {texts[1][0]} ({value})"
        return None

    def _pure(self, a: int, b: int) -> bool:
        for k in range(a, b):
            t = self.toks[k]
            if t.kind == "op" and (t.text in ASSIGN or t.text in ("++", "--")):
                return False
            if t.text == "(" and k > a and self.toks[k - 1].kind == "id" and self.toks[k - 1].text not in KEYWORDS:
                return False
        return True

    def _ahead(self, a: int, b: int, var: str, value: str) -> str | None:
        """The condition [a, b) with var replaced by its advanced value, or None when var is absent."""
        src, toks = self.src, self.toks
        pieces, cursor, found = [], toks[a].start, False
        for k in range(a, b):
            t = toks[k]
            if t.kind == "id" and t.text == var and not (k > a and toks[k - 1].text in (".", "->")):
                pieces.append(src.text[cursor:t.start])
                pieces.append(f"({value})")
                cursor, found = t.end, True
        pieces.append(src.text[cursor:toks[b - 1].end])
        return "".join(pieces) if found else None

    def loop_ops(self) -> None:
        src, toks = self.src, self.toks
        for loop in self.loops:
            body = loop.body
            assert body is not None and loop.cond is not None
            header = src.span(loop.first, loop.cond[1] + 1)
            if loop.kind == "do":
                header = src.span(loop.cond[0] - 1, loop.cond[1] + 1)
            wrap_s, wrap_e = toks[loop.first].start, toks[loop.last].end
            if body.kind == "block":
                start_at = toks[body.first].end
                decls = start_at
                for child in body.children:
                    if child.kind != "decl":
                        break
                    decls = toks[child.last].end
                close_body: list[tuple[int, int, str]] = []
                open_text = ""
            else:
                start_at = decls = toks[body.first].start
                close_body = [(toks[body.last].end, toks[body.last].end, " }")]
                open_text = "{ "
            counter = [(wrap_s, wrap_s, f"{{ int {COUNTER} = 0; "), (wrap_e, wrap_e, " }")]
            what = collapse(src.text[header[0]:header[1]])
            # LOOP1: every loop.
            guard = f"{open_text}if ({COUNTER} != 0) {{ break; }} {COUNTER} = 1; "
            self.add("LOOP1", counter + [(start_at, start_at, guard)] + close_body, primary=header,
                     before=what, after=f"{what} — stops after its first iteration")
            # Advance and condition.
            if loop.kind == "for":
                assert loop.clauses is not None
                cond = loop.clauses[1]
                advance = self._advance(*loop.clauses[2])
                advance_text = None
            else:
                cond = (loop.cond[0] + 1, loop.cond[1])
                last = body.children[-1] if body.kind == "block" and body.children else (
                    body if body.kind != "block" else None)
                advance, advance_text = None, None
                if last is not None and last.kind == "expr":
                    advance = self._advance(last.first, last.last)
                    advance_text = src.tok_text(last.first, last.last + 1)
            ahead = None
            if advance is not None and cond[0] < cond[1] and self._pure(*cond):
                ahead = self._ahead(cond[0], cond[1], *advance)
            # LOOPE: the condition one advance ahead.
            if ahead is not None:
                guard = f"{open_text}if (!({collapse(ahead)})) {{ break; }} "
                self.add("LOOPE", [(decls, decls, guard)] + close_body, primary=header,
                         before=what, after=f"{what} — stops one iteration early")
            # LOOPS: skip the first iteration.
            if loop.kind == "for" or (advance is not None and advance_text is not None
                                      and self._ahead(cond[0], cond[1], advance[0], advance[1]) is not None):
                step = "" if loop.kind == "for" else f"{collapse(advance_text or '')} "
                guard = f"{open_text}if ({COUNTER} == 0) {{ {COUNTER} = 1; {step}continue; }} "
                self.add("LOOPS", counter + [(decls, decls, guard)] + close_body, primary=header,
                         before=what, after=f"{what} — skips its first iteration")


def _display(src: Source, raw: _Raw) -> tuple[str, str, int, int]:
    s, e = raw.primary
    line, end_line = src.line_of(s), src.line_of(max(s, e - 1))
    if raw.before is not None:
        return raw.before, raw.after or "", line, end_line
    es, ee, rep = raw.edits[0]
    eline = src.line_of(es)
    if len(raw.edits) == 1 and eline == src.line_of(max(es, ee - 1)) and "\n" not in rep:
        lstart = src.newlines[eline - 2] + 1 if eline > 1 else 0
        text = src.line_text(eline)
        before = collapse(text)
        after = collapse(text[: es - lstart] + rep + text[ee - lstart:])
        return _clip(before, after), _clip(after, before), line, end_line
    return collapse(src.text[es:ee])[:120], collapse(rep)[:120] or "(removed)", line, end_line


def _clip(s: str, other: str, width: int = 110) -> str:
    """s cut to width around where it first differs from other."""
    if len(s) <= width:
        return s
    i = next((k for k, (x, y) in enumerate(zip(s, other)) if x != y), min(len(s), len(other)))
    start = max(0, min(i - width // 2, len(s) - width))
    return ("…" if start else "") + s[start:start + width] + ("…" if start + width < len(s) else "")


def enumerate_mutants(src: Source, ops: set[str] | None = None) -> list[Mutant]:
    raws: list[_Raw] = []
    for fn in src.functions:
        raws.extend(Generator(src, fn).run())
    if ops is not None:
        raws = [r for r in raws if r.op in ops]
    raws.sort(key=lambda r: (r.primary[0], OP_ORDER[r.op], r.edits))
    seen: collections.Counter[str] = collections.Counter()
    out = []
    for r in raws:
        before, after, line, end_line = _display(src, r)
        context = collapse(" ".join(src.line_text(n) for n in range(line, end_line + 1)))
        change = "|".join(f"{collapse(src.text[s:e])}=>{collapse(rep)}" for s, e, rep in r.edits)
        key = "\x1f".join((src.rel, r.function, r.op, context, change))
        n = seen[key]
        seen[key] += 1
        digest = hashlib.sha1(f"{key}\x1f{n}".encode("utf-8")).hexdigest()[:8]
        out.append(Mutant(f"{r.op}-{digest}", r.op, src.rel, r.function, line, end_line, before, after, r.edits))
    return out


# == scope =========================================================================================
def git(*args: str) -> str:
    r = subprocess.run(["git", *args], cwd=REPO, capture_output=True, text=True, encoding="utf-8",
                       errors="replace")
    if r.returncode != 0:
        raise SetupError(f"git {' '.join(args)}: {r.stderr.strip()}")
    return r.stdout


def rel_path(path: str | os.PathLike[str]) -> str:
    p = pathlib.Path(path)
    if not p.is_absolute():
        p = REPO / p
    try:
        return p.resolve().relative_to(REPO.resolve()).as_posix()
    except ValueError:
        raise SetupError(f"{path} is not inside {REPO}") from None


def resolve_base(base: str) -> str:
    """[ai-tooling #110] The commit --base names, as a full SHA; a setup error (exit 2) when it names none."""
    r = subprocess.run(["git", "rev-parse", "--verify", "--quiet", f"{base}^{{commit}}"], cwd=REPO,
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode != 0 or not r.stdout.strip():
        raise SetupError(f"--base {base}: no such revision (git rev-parse --verify {base}^{{commit}} failed)")
    return r.stdout.strip()


def exists_at(base: str, rel: str) -> bool:
    """[ai-tooling #110] True when rel is a file of revision base."""
    return subprocess.run(["git", "cat-file", "-e", f"{base}:{rel}"], cwd=REPO, capture_output=True).returncode == 0


def changed_sources(base: str = "HEAD") -> list[str]:
    names = git("diff", "--name-only", base, "--", "src").splitlines()
    names += git("ls-files", "--others", "--exclude-standard", "--", "src").splitlines()
    return sorted({n for n in names if n.endswith(".c") and (REPO / n).is_file()})


def parse_hunks(diff: str) -> set[int]:
    """New-file line numbers a unified diff with -U0 changes (a pure deletion marks its neighbours)."""
    lines: set[int] = set()
    for m in re.finditer(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", diff, re.M):
        start, count = int(m.group(1)), int(m.group(2) if m.group(2) is not None else 1)
        lines.update({start, start + 1} if count == 0 else range(start, start + count))
    return lines


def changed_lines(rel: str, base: str = "HEAD") -> set[int] | None:
    """Lines of rel changed against base; None when the file is absent at base (untracked: every line)."""
    if not exists_at(base, rel):
        return None
    return parse_hunks(git("diff", "-U0", base, "--", rel))


@dataclasses.dataclass
class Scope:
    files: list[str]
    functions: set[str] | None = None
    changed_functions: bool = False
    changed_lines: bool = False
    lines: list[tuple[int, int]] | None = None
    ops: set[str] | None = None
    base: str = "HEAD"  # [ai-tooling #110] the revision changed lines are taken against


def load_sources(files: Sequence[str]) -> dict[str, Source]:
    out = {}
    for rel in files:
        path = REPO / rel
        if not path.is_file():
            raise SetupError(f"no such file: {rel}")
        if path.suffix != ".c":
            raise SetupError(f"only .c files are mutated: {rel}")
        out[rel] = Source(path.read_text(encoding="utf-8", errors="surrogateescape"), rel)
    return out


def select(sources: dict[str, Source], scope: Scope) -> list[Mutant]:
    result: list[Mutant] = []
    for rel, src in sources.items():
        mutants = enumerate_mutants(src, scope.ops)
        changed = changed_lines(rel, scope.base) if (scope.changed_functions or scope.changed_lines) else None
        keep_fn = None
        if scope.changed_functions and changed is not None:
            keep_fn = {fn.name for fn in src.functions
                       if any(line in changed for line in range(src.line_of(src.toks[fn.name_tok].start),
                                                                src.line_of(src.toks[fn.close].end) + 1))}
        for m in mutants:
            if scope.functions is not None and m.function not in scope.functions:
                continue
            if keep_fn is not None and m.function not in keep_fn:
                continue
            if scope.changed_lines and changed is not None and not any(
                    n in changed for n in range(m.line, m.end_line + 1)):
                continue
            if scope.lines is not None and not any(a <= m.line <= b for a, b in scope.lines):
                continue
            result.append(m)
    ids = collections.Counter(m.id for m in result)
    seen: collections.Counter[str] = collections.Counter()
    for m in result:
        if ids[m.id] > 1:
            seen[m.id] += 1
            if seen[m.id] > 1:
                m.id = f"{m.id}-{seen[m.id]}"
    return result


def _definition_line(src: Source, fn: Function) -> int:
    """The line of a function definition's first token (its return type or storage class)."""
    j = fn.name_tok
    while j > 0 and src.toks[j - 1].text not in (";", "}"):
        j -= 1
    return src.line_of(src.toks[j].start)


def silent_stubs(root: pathlib.Path | None = None) -> list[str]:
    """[ai-tooling #110] The silent stubs under root (default src/): functions in *.c files whose definition sits
    directly under a // comment block containing "silent stub", in any case. A file without the words is not
    parsed."""
    root = root if root is not None else REPO / "src"
    names: set[str] = set()
    for path in sorted(root.rglob("*.c")):
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        if not SILENT_STUB.search(text):
            continue
        src = Source(text, path.as_posix())
        lines = text.split("\n")
        for fn in src.functions:
            k = _definition_line(src, fn) - 1  # the line above, 1-based
            block = []
            while k >= 1 and lines[k - 1].lstrip().startswith("//"):
                block.append(lines[k - 1].lstrip()[2:])
                k -= 1
            if SILENT_STUB.search(" ".join(reversed(block))):
                names.add(fn.name)
    return sorted(names)


def exclude_stub_calls(mutants: Sequence[Mutant], sources: dict[str, Source],
                       stubs: Sequence[str]) -> tuple[list[Mutant], dict[str, int]]:
    """[ai-tooling #110] (the mutants none of whose lines, line to end_line, calls a stub; {stub: mutants dropped}).
    A dropped mutant counts for the first stub its lines call."""
    if not stubs:
        return list(mutants), {}
    call = re.compile(r"\b(%s)\s*\(" % "|".join(re.escape(s) for s in stubs))
    kept, counts = [], collections.Counter()
    for m in mutants:
        src = sources[m.file]
        hit = next((h.group(1) for n in range(m.line, m.end_line + 1) for h in [call.search(src.line_text(n))] if h),
                   None)
        if hit is None:
            kept.append(m)
        else:
            counts[hit] += 1
    return kept, dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def _is_noreturn(src: Source, fn: Function) -> bool:
    """[ai-tooling #112] True when _Noreturn stands between the previous ';' or '}' and the function's name."""
    j = fn.name_tok - 1
    while j >= 0 and src.toks[j].text not in (";", "}"):
        if src.toks[j].text == "_Noreturn":
            return True
        j -= 1
    return False


def _last_call(src: Source, fn: Function) -> str | None:
    """[ai-tooling #112] The name the body's last statement calls when that statement is `name(...);`, else None."""
    if not fn.body.children:
        return None
    last = fn.body.children[-1]
    toks = src.toks
    if last.kind != "expr" or toks[last.first].kind != "id" or last.first + 1 >= last.last:
        return None
    lp = last.first + 1
    if toks[lp].text != "(" or src.match.get(lp) != last.last - 1:
        return None
    return toks[last.first].text


def fatal_functions(root: pathlib.Path | None = None) -> list[str]:
    """[ai-tooling #112] FATAL_ROOT and every _Noreturn function in root's *.c files (default src/) whose body's last
    statement is an expression statement calling a fatal function, to a fixpoint. A file without _Noreturn is
    not parsed."""
    root = root if root is not None else REPO / "src"
    tails: dict[str, str] = {}  # _Noreturn function: the function its last statement calls
    for path in sorted(root.rglob("*.c")):
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        if "_Noreturn" not in text:
            continue
        src = Source(text, path.as_posix())
        for fn in src.functions:
            callee = _last_call(src, fn) if _is_noreturn(src, fn) else None
            if callee is not None:
                tails[fn.name] = callee
    fatal = {FATAL_ROOT}
    grown = True
    while grown:
        new = {name for name, callee in tails.items() if callee in fatal and name not in fatal}
        fatal |= new
        grown = bool(new)
    return sorted(fatal)


def exclude_fatal_args(mutants: Sequence[Mutant], sources: dict[str, Source],
                       fatal: Sequence[str]) -> tuple[list[Mutant], dict[str, int]]:
    """[ai-tooling #112] (the mutants without the CONST mutants whose edit starts strictly inside the parentheses of
    a call to a fatal function, nested calls included; {fatal function: mutants dropped}, most first). By
    token, not by line: `if (n == 9) error_exit(7);` keeps the 9."""
    names = set(fatal)
    spans: dict[str, list[tuple[str, int, int]]] = {}
    for rel, src in sources.items():
        found = []
        for k, t in enumerate(src.toks[:-1]):
            if t.kind == "id" and t.text in names and src.toks[k + 1].text == "(":
                found.append((t.text, src.toks[k + 1].start, src.toks[src.match[k + 1]].start))
        spans[rel] = found
    kept, counts = [], collections.Counter()
    for m in mutants:
        hit = None
        if m.op == "CONST" and m.edits:
            s = m.edits[0][0]
            hit = next((name for name, a, b in spans.get(m.file, []) if a < s < b), None)
        if hit is None:
            kept.append(m)
        else:
            counts[hit] += 1
    return kept, dict(sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def _counts_text(counts: dict[str, int]) -> str:
    return ", ".join(f"{name} {n}" for name, n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def excluded_text(by_stub: dict[str, int], by_fatal: dict[str, int] | None = None) -> str:
    """"7 excluded on silent-stub call sites (mel_music_is_playing 4, ...)", "6 CONST mutants excluded on fatal-call
    arguments (proc_fatal 6)", both joined by "; ", or "" when none was ([ai-tooling #112] the second part)."""
    parts = []
    if sum(by_stub.values()):
        parts.append(f"{sum(by_stub.values())} excluded on silent-stub call sites ({_counts_text(by_stub)})")
    if by_fatal and sum(by_fatal.values()):
        parts.append(f"{sum(by_fatal.values())} CONST mutants excluded on fatal-call arguments "
                     f"({_counts_text(by_fatal)})")
    return "; ".join(parts)


def sample_seed(mutants: Sequence[Mutant]) -> int:
    """A sample's default seed: a hash of the scope's sorted mutant ids, so the same source gives the same one."""
    return int(hashlib.sha1("\n".join(sorted(m.id for m in mutants)).encode("utf-8")).hexdigest()[:8], 16)


def sample_mutants(mutants: Sequence[Mutant], n: int, seed: int | None = None) -> tuple[list[Mutant], int]:
    """(n of the mutants, in their own order; the seed used): a sample stratified by function.

    Every function with a mutant gets one; the rest of n is shared out in proportion to the functions'
    remaining mutants, largest remainders first. When n is under the number of functions, the functions with
    the most mutants get one each. All mutants when n is not below their number. Within a function the
    mutants are ranked by a hash of the seed and the id, so the same ids and seed give the same sample under
    any Python, and nothing depends on a library's random generator.
    """
    if seed is None:
        seed = sample_seed(mutants)
    if n >= len(mutants):
        return list(mutants), seed

    def rank(text: str) -> str:
        return hashlib.sha1(f"{seed}\x1f{text}".encode("utf-8")).hexdigest()

    strata: dict[tuple[str, str], list[Mutant]] = {}
    for m in mutants:
        strata.setdefault((m.file, m.function), []).append(m)
    keys = sorted(strata, key=lambda k: (-len(strata[k]), rank("\x1f".join(k))))
    if n < len(keys):
        take = {k: 1 for k in keys[:n]}
    else:
        spare, rest = n - len(keys), len(mutants) - len(keys)  # rest > spare >= 0, so no function is overdrawn
        shares = {k: divmod(spare * (len(strata[k]) - 1), rest) for k in keys}
        take = {k: 1 + shares[k][0] for k in keys}
        short = n - sum(take.values())
        for k in sorted(keys, key=lambda k: (-shares[k][1], rank("\x1f".join(k))))[:short]:
            take[k] += 1
    chosen: set[str] = set()
    for k, count in take.items():
        chosen.update(m.id for m in sorted(strata[k], key=lambda m: rank(m.id))[:count])
    return [m for m in mutants if m.id in chosen], seed


# == classification and report ======================================================================
def parse_classification(text: str) -> dict[str, tuple[str, str]]:
    """{id: (class, reason)} from "<ID> <class> <reason>" lines or this tool's "- `<ID>` [<class>: <reason>]"."""
    out: dict[str, tuple[str, str]] = {}
    for line in text.splitlines():
        m = ID_RE.search(line)
        if not m or line.lstrip().startswith("#"):
            continue
        rest = line[m.end():].lstrip("` \t")
        if rest.startswith("["):
            inner = rest[1:rest.find("]")] if "]" in rest else rest[1:]
            cls, _, reason = inner.partition(":")
        else:
            cls, _, reason = rest.partition(" ")
        cls = cls.strip().lower()
        if cls in CLASSES:
            out[m.group(1)] = (cls, reason.strip())
    return out


def load_extras(path: str, sources: dict[str, Source]) -> list[Mutant]:
    """Ad-hoc mutants from a JSON list of {"name", "file", "old", "new"}: outside the gate, reported as notes."""
    p = pathlib.Path(path)
    if not p.is_file():
        raise SetupError(f"no ad-hoc mutant file: {path}")
    try:
        data = json.loads(p.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        raise SetupError(f"{path}: not JSON: {e}") from None
    if not isinstance(data, list):
        raise SetupError(f"{path}: expected a JSON list of {{name, file, old, new}}")
    out, names = [], set()
    for item in data:
        fields = [item.get(k) if isinstance(item, dict) else None for k in ("name", "file", "old", "new")]
        if not all(isinstance(f, str) for f in fields) or not fields[2]:
            raise SetupError(f"{path}: every entry needs string name, file, old (not empty) and new: {item!r}")
        name, rel, old, new = fields
        if not re.fullmatch(r"[A-Za-z0-9_.]+", name) or name in names:
            raise SetupError(f"{path}: ad-hoc names are unique and use letters, digits, '_' and '.': {name!r}")
        names.add(name)
        rel = rel_path(rel)
        if rel not in sources:
            sources.update(load_sources([rel]))
        src = sources[rel]
        count = src.text.count(old)
        if count != 1:
            raise SetupError(f"{path}: {name}: its old text occurs {count} times in {rel}; it must occur once")
        s = src.text.index(old)
        fn = next((f.name for f in src.functions if src.toks[f.open].start <= s < src.toks[f.close].end), "(file scope)")
        out.append(Mutant(f"ADHOC-{name}", "ADHOC", rel, fn, src.line_of(s), src.line_of(s + len(old) - 1),
                          collapse(old)[:120], collapse(new)[:120] or "(removed)", ((s, s + len(old), new),)))
    return out


def summarize(results: Sequence[dict], classes: dict[str, tuple[str, str]], min_rate: float,
              raw: bool = False) -> dict:
    """The counts, the rate and the gate. raw: the raw rate alone gates, and no class is required or applied."""
    results = [r for r in results if r["op"] in OPERATORS]  # ad-hoc mutants are notes, outside the gate
    counts = collections.Counter(r["status"] for r in results)
    survivors = [r for r in results if r["status"] == "survived"]
    equivalent = [] if raw else [r for r in survivors if classes.get(r["id"], ("",))[0] == "equivalent"]
    unclassified = [r for r in survivors if r["id"] not in classes]
    killed = counts["killed"] + counts["timeout"]
    counted = killed + len(survivors) - len(equivalent)
    rate = 100.0 * killed / counted if counted else 100.0
    stray = sorted(i for i in classes if i not in {r["id"] for r in survivors})
    return {
        "total": len(results), "killed": killed, "timeout": counts["timeout"], "survived": len(survivors),
        "build_error": counts["build-error"], "no_op": counts["no-op"], "harness_error": counts["harness-error"],
        "equivalent": len(equivalent), "counted": counted, "rate": rate, "unclassified": len(unclassified),
        "min_rate": min_rate, "raw": raw, "gate": rate >= min_rate and (raw or not unclassified),
        "stray_classifications": stray,
    }


def controls_green(meta: dict) -> bool | None:
    """[ai-tooling #110] True when every control the run asked for ran green, False when one did not or did not
    run, None when the run had none (--controls 0, or a run made before controls existed)."""
    c = meta.get("controls")
    if not c or not c.get("requested"):
        return None
    results = c.get("results", [])
    return len(results) == c["requested"] and all(r.get("green") for r in results)


def exit_code(meta: dict, gate: bool) -> int:
    """[ai-tooling #110] 1 for an incomplete run; 3 when a control is not green (the rate is not evidence);
    else 0 when the gate holds and 1 when it does not ([ai-tooling #112] an audit's module has no gate: 0)."""
    if not meta.get("complete", True):
        return 1
    if controls_green(meta) is False:
        return 3
    return 0 if gate or meta.get("audit") else 1


def weakest_functions(results: Sequence[dict], limit: int = 5) -> list[tuple[str, str, int, float]]:
    """[ai-tooling #110] Up to limit (file, function, survivors, kill rate %) of the functions with survivors: most
    survivors first, then the lower kill rate, then the name."""
    per: dict[tuple[str, str], list[int]] = {}
    for r in results:
        if r["op"] not in OPERATORS or r["status"] not in ("killed", "timeout", "survived"):
            continue
        k = per.setdefault((r["file"], r["function"]), [0, 0])
        k[0 if r["status"] == "survived" else 1] += 1
    rows = [(f, fn, s, 100.0 * k / (s + k)) for (f, fn), (s, k) in per.items() if s]
    rows.sort(key=lambda x: (-x[2], x[3], x[1], x[0]))
    return rows[:limit]


def _median(values: Sequence[float]) -> float:
    v = sorted(values)
    if not v:
        return 0.0
    mid = len(v) // 2
    return v[mid] if len(v) % 2 else (v[mid - 1] + v[mid]) / 2


def stopped_kills(results: Sequence[dict]) -> list[dict]:
    """[ai-tooling #110] The killed rows whose kill was a test stopped at its first failing case."""
    return [r for r in results if r["status"] == "killed" and any(x.get("stopped") for x in r.get("runs", []))]


def sanitizer_line(san: dict, s: dict) -> str:
    """[ai-tooling #112] The paste block's sanitizer-pass line: the pass's counts and the raw kill rate with its kills
    (s: the main run's summary, which stays as it is), or its status when it did not run."""
    if san.get("status") != "ran":
        return f"- Sanitizer pass: {san.get('status', '?')}"
    killed = len(san.get("killed", {}))
    rate = 100.0 * (s["killed"] + killed) / s["counted"] if s["counted"] else 100.0
    other = len(san.get("other", {}))
    return (f"- Sanitizer pass (`{san.get('preset', SANITIZER_PRESET)}`, the CMP, OFF and LOOP* survivors): "
            f"{len(san.get('rerun', []))} rerun, {killed} killed ({san.get('with_report', 0)} with a sanitizer "
            f"report), {len(san.get('timeout', []))} timed out, {len(san.get('survived', []))} still survive"
            + (f", {other} not measured (build error, no-op or harness error)" if other else "")
            + f"; raw kill rate with these kills {rate:.1f} % ({s['killed'] + killed} of {s['counted']}); "
              f"{san.get('machine_minutes', 0):g} machine minutes; timeouts are not counted")


def sanitizer_candidates(rows: Sequence[dict]) -> list[str]:
    """[ai-tooling #112] The ids of the survivors the sanitizer pass reruns, in results order: SANITIZER_OPS only,
    never an ADHOC mutant."""
    return [r["id"] for r in rows if r["status"] == "survived" and r["op"] in SANITIZER_OPS]


def render(meta: dict, results: Sequence[dict], classes: dict[str, tuple[str, str]], min_rate: float) -> tuple[str, str]:
    """(the paste block, the full report). meta's "raw" and "sample" say how the rate was taken."""
    raw = bool(meta.get("raw"))
    s = summarize(results, classes, min_rate, raw)
    sample = meta.get("sample") or {}
    sampled = bool(sample) and sample["size"] < sample["population"]
    met = "met" if s["rate"] >= min_rate else "not met"
    base = (f"; base `{meta['base']}` ({meta.get('base_sha', '?')[:12]})" if meta.get("base") else "")
    head = [
        f"**Mutation** (`tools/mutate.py`, operator set {meta.get('operator_set', OPERATOR_SET)}; "
        f"preset `{meta.get('preset', '?')}`; tests {', '.join(f'`{t}`' for t in meta.get('selectors', []))}; "
        f"files {', '.join(f'`{f}`' for f in meta.get('files', []))}"
        + (f"; scope {meta['scope']}" if meta.get("scope") else "") + base + ")",
    ]
    if sampled:
        head.append(f"- Sample: {sample['size']} of the scope's {sample['population']} mutants, spread over the "
                    f"functions in proportion to their mutant counts (seed {sample['seed']})")
    elif sample:
        head.append(f"- Sample: all {sample['population']} mutants of the scope, which has no more than the "
                    f"{sample['requested']} asked for (seed {sample['seed']})")
    by_stub = (meta.get("excluded") or {}).get("by_stub", {})
    by_fatal = (meta.get("excluded") or {}).get("by_fatal", {})  # [ai-tooling #112] absent before #112
    parts, reasons = [], []
    if sum(by_stub.values()):
        parts.append(f"{sum(by_stub.values())} mutants on silent-stub call sites ({_counts_text(by_stub)})")
        reasons.append("no test can see a silent stub's call")
    if sum(by_fatal.values()):
        parts.append(f"{sum(by_fatal.values())} CONST mutants on fatal-call arguments ({_counts_text(by_fatal)})")
        reasons.append("such a constant only shapes the fatal's code or text")
    if parts:
        head.append(f"- Excluded: {' and '.join(parts)}, before `--ids` and sampling ({'; '.join(reasons)})")
    head.append(f"- Mutants {s['total']}: killed {s['killed']} ({s['timeout']} by timeout), survived {s['survived']}, "
                f"build error {s['build_error']}, no-op {s['no_op']}, harness error {s['harness_error']}"
                + ("" if raw else f"; classified equivalent {s['equivalent']}"))
    audit = bool(meta.get("audit"))  # [ai-tooling #112] an audit's module: no gate clause
    gate = "" if audit else f"; gate ≥ {min_rate:g} %: {met}"
    if raw:
        head.append(f"- Raw kill rate {s['rate']:.1f} % ({s['killed']} of the {s['counted']} "
                    f"{'sampled ' if sampled else ''}mutants that were killed or survived; raw: no survivor is "
                    f"classified and none is excluded as equivalent){gate}")
    else:
        head.append(f"- Kill rate {s['rate']:.1f} % {'of the sample ' if sampled else ''}({s['killed']} of "
                    f"{s['counted']} counted){gate}; unclassified survivors {s['unclassified']}")
    san = meta.get("sanitizer")  # [ai-tooling #112] D-6
    if san:
        head.append(sanitizer_line(san, s))
    controls = meta.get("controls")
    if controls is not None:
        n = controls.get("requested", 0)
        done = controls.get("results", [])
        green = sum(1 for r in done if r.get("green"))
        if not n:
            head.append("- Controls: none (--controls 0)")
        elif controls_green(meta):
            head.append(f"- Controls: {green} of {n} green (the unmodified code under this run's load and limits)")
        else:
            bad = "; ".join(r.get("detail", "") for r in done if not r.get("green")) or "not run"
            head.append(f"- Controls: {green} of {n} green; not green: {bad}: the limits or the tests do not hold "
                        f"under this load, so the rate is not evidence")
    if "machine_minutes" in meta:
        head.append(f"- Time: {meta['machine_minutes']:g} machine minutes (setup {meta.get('setup_minutes', 0):g}, "
                    f"mutants {meta.get('minutes', 0):g}) with {meta.get('jobs', '?')} workers; timeouts took "
                    f"{meta.get('timeout_minutes', 0):g} of {meta.get('worker_minutes', 0):g} worker minutes; "
                    f"{len(stopped_kills(results))} kills stopped at a test's first failing case")
    weak = weakest_functions([r for r in results if r["op"] in OPERATORS]) if "machine_minutes" in meta else []
    if weak:  # a run made before #110 renders as it did
        head.append("- Weakest functions: " + ", ".join(
            f"`{fn}` ({os.path.basename(f)}: {n} survived, {rate:.0f} % killed)" for f, fn, n, rate in weak))
    if not s["survived"]:
        head.append("- Survivors: none")
    else:
        head.append("- Survivors (not classified: the rate is raw):" if raw else "- Survivors:")
    lines = []
    adhoc = [r for r in results if r["op"] not in OPERATORS]
    gate_rows = [r for r in results if r["op"] in OPERATORS]
    san_killed = (san or {}).get("killed", {})
    san_timeout = set((san or {}).get("timeout", []))
    for r in sorted((r for r in gate_rows if r["status"] == "survived"), key=lambda r: (r["file"], r["line"], r["id"])):
        cls, reason = classes.get(r["id"], ("" if raw else "unclassified", ""))
        tag = f"{cls}: {reason}" if reason else cls
        mark = ""
        if r["id"] in san_killed:
            mark = f" — sanitizer pass: killed (`{san_killed[r['id']].replace('`', chr(39))[:160]}`)"
        elif r["id"] in san_timeout:
            mark = " — sanitizer pass: timed out (not counted)"
        lines.append(f"  - `{r['id']}` " + (f"[{tag}] " if tag else "") + f"{r['file']}:{r['line']} {r['function']}: "
                     f"`{r['before']}` → `{r['after']}`" + mark)
    if adhoc:
        lines.append("- Ad-hoc mutants (notes, outside the gate and the rate):")
        lines += [f"  - `{r['id']}` {r['status']}{' by ' + r['killed_by'] if r.get('killed_by') else ''} "
                  f"{r['file']}:{r['line']} {r['function']}: `{r['before']}` → `{r['after']}`" for r in adhoc]
    paste = "\n".join(head + lines) + "\n"
    full = [paste, "", "## By operator", "",
            "| Operator | Mutants | Killed | Survived | Build error | No-op | Harness error |", "|---|---|---|---|---|---|---|"]
    for op in OPERATORS:
        rows = [r for r in results if r["op"] == op]
        if rows:
            c = collections.Counter(r["status"] for r in rows)
            full.append(f"| {op} | {len(rows)} | {c['killed'] + c['timeout']} | {c['survived']} | "
                        f"{c['build-error']} | {c['no-op']} | {c['harness-error']} |")
    for title, status in (("Build errors (excluded)", "build-error"), ("No-ops (excluded)", "no-op"),
                          ("Harness errors (excluded: the harness failed, the mutant was not measured)", "harness-error")):
        rows = [r for r in results if r["status"] == status]
        if rows:
            full += ["", f"## {title}", ""]
            full += [f"- `{r['id']}` {r['file']}:{r['line']} {r['function']}: `{r['before']}` → `{r['after']}`"
                     + (f" — {r['detail']}" if r.get("detail") else "") for r in rows]
    if s["stray_classifications"]:
        full += ["", "## Classified ids that did not survive this run", ""]
        full += [f"- `{i}`" for i in s["stray_classifications"]]
    if meta.get("baseline_skips"):
        full += ["", "## Baseline cases skipped (not evidence)", ""] + [f"- {x}" for x in meta["baseline_skips"]]
    if meta.get("time_limits"):
        full += time_limits_table(meta["time_limits"], results)
    if controls:
        full += ["", "## Controls", ""]
        full += [f"- control {i + 1} (queue position {r.get('position', '?')}, w{r.get('worker', '?')}): "
                 f"{'green' if r.get('green') else 'NOT GREEN: ' + r.get('detail', '')} in {r.get('seconds', 0):.0f} s"
                 for i, r in enumerate(controls.get("results", []))]
    return paste, "\n".join(full) + "\n"


def time_limits_table(limits: dict, results: Sequence[dict]) -> list[str]:
    """[ai-tooling #110] report.md's "## Time limits": per test its setup B, the slowest passing run, B at the
    end and the last limit, the CTest TIMEOUT, the timeouts, and the runs stopped at a first failing case."""
    out = ["", "## Time limits", "",
           "Limit = min(TIMEOUT, max(10 s, 1.25 × B + 5 s)); B starts as the slowest worker baseline and rises with "
           "every slower run whose outcome equals the baseline.", "",
           "| Test | Setup B (s) | Slowest passing run (s) | B at the end (s) | Last limit (s) | CTest TIMEOUT (s) "
           "| Timeouts | Stops at first failure | Stopped runs (median s) |",
           "|---|---|---|---|---|---|---|---|---|"]
    for name, t in limits.items():
        runs = [x for r in results for x in r.get("runs", []) if x.get("test") == name]
        passing = [x["seconds"] for x in runs if x.get("outcome") == "pass"]
        stopped = [x["seconds"] for x in runs if x.get("stopped")]
        out.append(f"| {name} | {t.get('setup_b', 0):.1f} | {max(passing) if passing else 0:.1f} | {t.get('b', 0):.1f} | "
                   f"{t.get('last_limit', 0):.2f} | {t.get('ctest_timeout', 0):g} | "
                   f"{sum(1 for x in runs if x.get('outcome') == 'timeout')} | {'yes' if t.get('stops_early') else 'no'} | "
                   f"{len(stopped)} ({_median(stopped):.1f}) |")
    return out


# == build tree ====================================================================================
def win_split(s: str) -> list[str]:
    """A Windows command line split as the C runtime splits it."""
    args, i, n = [], 0, len(s)
    while i < n:
        while i < n and s[i] in " \t":
            i += 1
        if i >= n:
            break
        arg, quoted = [], False
        while i < n and (quoted or s[i] not in " \t"):
            c = s[i]
            if c == "\\":
                j = i
                while j < n and s[j] == "\\":
                    j += 1
                if j < n and s[j] == '"':
                    arg.append("\\" * ((j - i) // 2))
                    if (j - i) % 2:
                        arg.append('"')
                        i = j + 1
                    else:
                        i = j
                else:
                    arg.append("\\" * (j - i))
                    i = j
            elif c == '"':
                if quoted and i + 1 < n and s[i + 1] == '"':
                    arg.append('"')
                    i += 2
                else:
                    quoted = not quoted
                    i += 1
            else:
                arg.append(c)
                i += 1
        args.append("".join(arg))
    return args


def norm(path: str, base: str | os.PathLike[str] | None = None) -> str:
    p = pathlib.Path(path)
    if base is not None and not p.is_absolute():
        p = pathlib.Path(base) / p
    return os.path.normcase(os.path.normpath(str(p)))


COMPILE_DROP = {"/showIncludes", "-showIncludes", "/FS", "-FS", "/Zi", "-Zi", "/Z7", "-Z7", "/ZI", "-ZI",
                "-clang:-MD", "/Brepro", "-Brepro"}
COMPILE_DROP_PREFIX = ("/Fo", "-Fo", "/Fd", "-Fd", "-clang:-MT", "-clang:-MF")
# [ai-tooling #384] defines naming a path into the build tree: an object holding one compiles again per worker
TEST_PATH_DEFINES = ("SJPORT_TEST_SCRATCH=", "SJPORT_TEST_PROGRAM=")


def bakes_test_paths(command: str) -> bool:
    """[ai-tooling #384] True when a compile command defines a test path a worker moves (TEST_PATH_DEFINES)."""
    return any(d in command for d in TEST_PATH_DEFINES)


def rewrite_compile(tokens: Sequence[str], source: str, new_source: str, new_obj: str, build_dir: str,
                    include: str | None = None, scratch: tuple[str, str] | None = None,
                    program: tuple[str, str] | None = None) -> list[str]:
    """The preset's compile command for new_source into new_obj: no debug information, no dependency
    output, warnings not fatal, deterministic object (/Brepro); scratch=(old, new) moves the
    SJPORT_TEST_SCRATCH folder; program=(old bin, new bin) moves the SJPORT_TEST_PROGRAM path's folder
    ([ai-tooling #384]: only '<old>/' with its slash, ASCII case ignored, the new one in forward slashes)."""
    out = [t for t in tokens if t not in COMPILE_DROP and not t.startswith(COMPILE_DROP_PREFIX)]
    want = norm(source, build_dir)
    where = next((i for i, t in enumerate(out) if i > 0 and norm(t, build_dir) == want), None)
    if where is None:
        raise SetupError(f"the compile command does not name {source}")
    out[where] = new_source
    if scratch is not None:
        old, new = scratch
        out = [re.sub(re.escape(old), new.replace("\\", "/"), t, flags=re.I)
               if t.lstrip("-/").startswith("DSJPORT_TEST_SCRATCH=") else t for t in out]
    if program is not None:  # [ai-tooling #384]
        old, new = (p.replace("\\", "/").rstrip("/") + "/" for p in program)
        out = [re.sub(re.escape(old), lambda _m: new, t, flags=re.I | re.A)
               if t.lstrip("-/").startswith("DSJPORT_TEST_PROGRAM=") else t for t in out]
    extra = ["/Brepro", "/WX-"] + ([f"-I{include}"] if include else []) + [f"/Fo{new_obj}"]
    at = out.index("--") if "--" in out else where
    return out[:at] + extra + out[at:]


def link_tokens(command: str) -> list[str]:
    """The linker's own command line inside ninja's command for an executable."""
    s = command.strip()
    m = re.match(r'(?is)^\S*cmd(?:\.exe)?\s+/C\s+"(.*)"\s*$', s)
    if m:
        s = m.group(1)
    for part in s.split(" && "):
        toks = win_split(part.strip())
        if "--" in toks and any("vs_link_exe" in t or "vs_link_dll" in t for t in toks[:4]):
            toks = toks[toks.index("--") + 1:]
        if toks and os.path.basename(toks[0]).lower() in ("link.exe", "lld-link.exe", "link", "lld-link"):
            return toks
    raise SetupError(f"no link.exe or lld-link.exe in: {command[:200]}")


def link_inputs(tokens: Sequence[str]) -> list[str]:
    return [t for t in tokens[1:] if not t.startswith(("/", "-")) and not t.startswith("@")]


def rewrite_link(tokens: Sequence[str], out_exe: str, replace: dict[str, str], prepend: Sequence[str],
                 build_dir: str, drop_objects: bool = False) -> list[str]:
    """The preset's link command into out_exe: without debug information or incremental linking, the
    objects in replace (normalized paths) swapped, prepend's objects first."""
    if any(t.startswith("@") for t in tokens[1:]):
        raise SetupError("link commands with response files are not supported")
    opts, inputs = [tokens[0]], []
    stem = os.path.splitext(out_exe)[0]
    for t in tokens[1:]:
        low = t.lower()
        if t.startswith(("/", "-")):
            if low in ("/debug", "-debug") or low.startswith(("/debug:", "-debug:", "/pdb:", "-pdb:", "/ilk:", "-ilk:")):
                continue
            if low in ("/incremental", "-incremental"):
                opts.append("/INCREMENTAL:NO")
            elif low.startswith(("/out:", "-out:")):
                opts.append(f"/out:{out_exe}")
            elif low.startswith(("/implib:", "-implib:")):
                opts.append(f"/implib:{stem}.lib")
            else:
                opts.append(t)
            continue
        key = norm(t, build_dir)
        if drop_objects and low.endswith(".obj"):
            continue
        inputs.append(replace.get(key, t))
    return opts + list(prepend) + inputs


@dataclasses.dataclass
class TestSpec:
    name: str
    argv: list[str]
    cwd: str
    env: dict[str, str]
    timeout: float
    props: dict
    exes: list[str] = dataclasses.field(default_factory=list)  # normalized build/bin exe paths

    def outcome(self, rc: int | None, output: str, timed_out: bool) -> str:
        if timed_out:
            return "timeout"
        p = self.props
        if "SKIP_RETURN_CODE" in p and rc == int(p["SKIP_RETURN_CODE"]):
            return "skip"
        if any(re.search(rx, output) for rx in _as_list(p.get("SKIP_REGULAR_EXPRESSION"))):
            return "skip"
        if "PASS_REGULAR_EXPRESSION" in p:
            ok = any(re.search(rx, output) for rx in _as_list(p["PASS_REGULAR_EXPRESSION"]))
        else:
            ok = rc == 0
        if any(re.search(rx, output) for rx in _as_list(p.get("FAIL_REGULAR_EXPRESSION"))):
            ok = False
        if str(p.get("WILL_FAIL", "")).upper() in ("1", "ON", "TRUE", "YES"):
            ok = not ok
        return "pass" if ok else "fail"

    def may_stop_early(self) -> bool:
        """[ai-tooling #110] The command is one of the test's utest executables and the outcome its exit code's alone,
        so a failed case fails the test (the worker baselines decide the rest: Worker.baseline)."""
        p = self.props
        if any(k in p for k in ("PASS_REGULAR_EXPRESSION", "SKIP_RETURN_CODE", "SKIP_REGULAR_EXPRESSION")):
            return False
        if str(p.get("WILL_FAIL", "")).upper() in ("1", "ON", "TRUE", "YES"):
            return False
        return bool(self.argv) and norm(self.argv[0]) in self.exes


def _as_list(v: object) -> list[str]:
    if v is None:
        return []
    return [str(x) for x in v] if isinstance(v, list) else [str(v)]


def devenv() -> dict[str, str]:
    """The x64 developer prompt's environment (TA-1.0.1 T-1.1), through sj-build's devprompt.cmd."""
    if shutil.which("cl") and shutil.which("ninja"):
        return {k.upper(): v for k, v in os.environ.items()}
    if not DEVPROMPT.is_file():
        raise SetupError(f"no developer prompt: {DEVPROMPT} is missing and cl is not on PATH")
    r = subprocess.run(["cmd", "/c", str(DEVPROMPT), "set"], capture_output=True, text=True, cwd=REPO,
                       errors="replace")
    env = {}
    for line in r.stdout.splitlines():
        m = re.match(r"^([A-Za-z_][A-Za-z0-9_()]*)=(.*)$", line)
        if m:
            env[m.group(1).upper()] = m.group(2)
    if r.returncode != 0 or "PATH" not in env or not shutil.which("cl", path=env["PATH"]):
        raise SetupError(f"devprompt.cmd did not set up the developer prompt: {r.stderr.strip()[:300]}")
    return env


def run_proc(argv: Sequence[str], cwd: str | os.PathLike[str], env: dict[str, str] | None, timeout: float,
             flags: int = CREATE_NO_WINDOW) -> tuple[int | None, str, float, bool]:
    """(exit code, output, seconds, timed out); a timed-out process tree is killed."""
    t0 = time.monotonic()
    try:
        p = subprocess.Popen(list(argv), cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, creationflags=flags if os.name == "nt" else 0)
    except OSError as e:
        return None, f"cannot start {argv[0]}: {e}", 0.0, False
    try:
        out, _ = p.communicate(timeout=timeout)
        return p.returncode, out.decode("utf-8", "replace"), time.monotonic() - t0, False
    except subprocess.TimeoutExpired:
        if os.name == "nt":
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
        else:
            p.kill()
        try:
            out, _ = p.communicate(timeout=30)
        except subprocess.TimeoutExpired:
            out = b""
        return p.returncode, out.decode("utf-8", "replace"), time.monotonic() - t0, True


def _kill_tree(p: subprocess.Popen) -> None:
    if os.name == "nt":
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
    else:
        p.kill()


class _Job:
    """[ai-tooling #110] A Windows job object holding a started process and every process it starts, so a stop
    kills the whole tree at once: taskkill /F /T took about 1.7 s per stopped test under four workers, longer
    than a fast suite's whole run. Off Windows, or when the job cannot be made, kill() falls back to
    _kill_tree."""

    def __init__(self, p: subprocess.Popen) -> None:
        self.p, self.handle, self.k32 = p, None, None
        if os.name != "nt":
            return
        import ctypes
        k32 = ctypes.WinDLL("kernel32", use_last_error=True)
        k32.CreateJobObjectW.restype = ctypes.c_void_p
        k32.CreateJobObjectW.argtypes = (ctypes.c_void_p, ctypes.c_wchar_p)
        k32.AssignProcessToJobObject.argtypes = (ctypes.c_void_p, ctypes.c_void_p)
        k32.TerminateJobObject.argtypes = (ctypes.c_void_p, ctypes.c_uint)
        k32.CloseHandle.argtypes = (ctypes.c_void_p,)
        handle = k32.CreateJobObjectW(None, None)
        if handle and k32.AssignProcessToJobObject(handle, int(p._handle)):
            self.handle, self.k32 = handle, k32
        elif handle:
            k32.CloseHandle(handle)

    def kill(self) -> None:
        if self.handle is None or not self.k32.TerminateJobObject(self.handle, 1):
            _kill_tree(self.p)

    def close(self) -> None:
        if self.handle is not None:
            self.k32.CloseHandle(self.handle)
            self.handle = None


def stream_proc(argv: Sequence[str], cwd: str | os.PathLike[str], env: dict[str, str] | None, timeout: float,
                stop: re.Pattern[str], flags: int = CREATE_NO_WINDOW) -> tuple[int | None, str, float, bool, str]:
    """[ai-tooling #110] (exit code, output, seconds, timed out, stop line): run_proc that reads the merged output
    line by line and kills the process tree at the first line stop matches.

    On a stop line the seconds are those at which it was read, and the call returns once the process has exited
    and the reader has ended (at most 30 s each), so the next link finds the executable free. When the limit
    passes first the run is a timeout, even if a stop line arrives while the tree is killed.
    """
    t0 = time.monotonic()
    try:
        p = subprocess.Popen(list(argv), cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, creationflags=flags if os.name == "nt" else 0)
    except OSError as e:
        return None, f"cannot start {argv[0]}: {e}", 0.0, False, ""
    job = _Job(p)
    chunks: list[bytes] = []
    lock = threading.Lock()
    marked = threading.Event()  # a stop line was read, or the output ended
    found: list[tuple[str, float]] = []
    ended = threading.Event()

    def reader() -> None:
        try:
            for raw in iter(p.stdout.readline, b""):
                with lock:
                    chunks.append(raw)
                    if not found:
                        line = raw.decode("utf-8", "replace").rstrip("\r\n")
                        if stop.search(line):
                            found.append((line, time.monotonic() - t0))
                            marked.set()
        except (OSError, ValueError):
            pass
        finally:
            ended.set()
            marked.set()

    thread = threading.Thread(target=reader, daemon=True)
    thread.start()
    deadline = t0 + timeout

    def output() -> str:
        with lock:
            return b"".join(chunks).decode("utf-8", "replace")

    def finish(kill: bool) -> None:
        if kill:
            job.kill()
        try:
            p.wait(timeout=30)
        except subprocess.TimeoutExpired:
            pass
        thread.join(30)
        job.close()
        try:
            p.stdout.close()
        except OSError:
            pass

    marked.wait(max(0.0, deadline - time.monotonic()))
    with lock:
        hit = found[0] if found else None
    if hit is not None and hit[1] <= timeout:
        finish(kill=True)
        return p.returncode, output(), hit[1], False, hit[0]
    if ended.is_set():
        try:
            p.wait(timeout=max(0.0, deadline - time.monotonic()))
            finish(kill=False)
            return p.returncode, output(), time.monotonic() - t0, False, ""
        except subprocess.TimeoutExpired:
            pass
    finish(kill=True)
    return p.returncode, output(), time.monotonic() - t0, True, ""


def mutant_timeout(ctest_timeout: float, baseline_seconds: float) -> float:
    """A test's time limit on a mutant: 1.25 times its B plus 5 s, at least 10 s, at most CTest's TIMEOUT
    ([ai-tooling #110]; B: the slowest run of the unmodified test so far, Run.durations)."""
    return min(ctest_timeout, max(10.0, 1.25 * baseline_seconds + 5.0))


def _rmtree(path: pathlib.Path) -> None:
    for _ in range(5):
        if not path.exists():
            return
        shutil.rmtree(path, ignore_errors=True)
        if path.exists():
            time.sleep(0.2)


PROBE_C = r"""#include <crtdbg.h>
#include <stdio.h>
#include <windows.h>

int main(void)
{
    printf("mutate-probe %u %d\n", (unsigned)GetErrorMode(), _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_REPORT_MODE));
    fprintf(stderr, "mutate-probe-end\n");
    return 0;
}
"""
PROBE_END = "mutate-probe-end"  # [ai-tooling #110] on stderr after the values line: their order shows stdout's buffering


def probe_values(out: str) -> tuple[int, int, bool] | None:
    """[ai-tooling #110] (error mode, assert report mode, the values line came before the stderr marker) from a
    probe's merged output; None without both lines."""
    m = re.search(r"mutate-probe (\d+) (-?\d+)", out)
    end = out.find(PROBE_END)
    if not m or end < 0:
        return None
    return int(m.group(1)), int(m.group(2)), m.start() < end


@dataclasses.dataclass
class FileInfo:
    rel: str
    index: int
    text: str
    compile: list[str]
    obj: str  # normalized absolute path of the preset's object
    consumers: set[str]  # normalized absolute paths of libraries holding it
    exes: set[str] = dataclasses.field(default_factory=set)
    tests: list[str] = dataclasses.field(default_factory=list)


@dataclasses.dataclass(frozen=True)
class Control:
    """[ai-tooling #110] A control job: the unmodified code through every selected test, under the limits then in
    force."""
    index: int
    position: int  # the queue position of the mutant it runs before


def check_out_dir(out: pathlib.Path) -> None:
    """An output folder lies under tmp/ or outside the repository, and is no drive root ([ai-tooling #112] shared by
    run and audit)."""
    if out.parent == out:
        raise SetupError(f"--out is a drive root: {out}")
    repo = REPO.resolve()
    if out == repo or (repo in out.parents and (repo / "tmp") not in [out, *out.parents]):
        raise SetupError(f"--out must lie under {repo / 'tmp'} or outside the repository: {out}")


def control_positions(n: int, m: int) -> list[int]:
    """[ai-tooling #110] The queue positions of n controls among m mutants, floor(i * m / n): the first at the head."""
    return [i * m // n for i in range(n)] if n > 0 else []


class Run:
    """One mutation run: the preset's tree, the tests, the workers and the results."""

    def __init__(self, args: argparse.Namespace, mutants: list[Mutant], sources: dict[str, Source]) -> None:
        self.args, self.mutants, self.sources = args, mutants, sources
        self.preset = args.preset
        self.build = (REPO / "build" / args.preset).resolve()
        self.bin = self.build / "bin"
        self.out = pathlib.Path(args.out or REPO / "tmp" / "mutate" / args.preset).resolve()
        self.log_lock = threading.Lock()
        self.results: dict[str, dict] = {}
        self.kills: collections.Counter[str] = collections.Counter()
        self.durations: dict[str, float] = {}  # B per test: its slowest run that equalled the baseline so far
        self.setup_durations: dict[str, float] = {}  # [ai-tooling #110] B after the worker baselines
        self.stop_early: dict[str, bool] = {}  # [ai-tooling #110] tests stopped at their first failing case
        self.controls: list[dict] = []  # [ai-tooling #110] the control jobs' results
        self.cases: dict[str, int] = {}
        self.baseline: dict[str, str] = {}
        self.baseline_skips: list[str] = []
        self.stop = threading.Event()
        self.t_start = time.monotonic()  # [ai-tooling #110] the command's start (cmd_run sets it)
        self.t0 = self.t_start

    # -- logging
    def log(self, message: str, echo: bool = True) -> None:
        with self.log_lock:
            with open(self.out / "run.log", "a", encoding="utf-8") as f:
                f.write(message + "\n")
            if echo:
                print(message, flush=True)

    # -- setup
    def check_out(self) -> None:
        out = self.out
        check_out_dir(out)
        out.mkdir(parents=True, exist_ok=True)
        _rmtree(out / "workers")
        for name in ("run.log", "results.json", "report.md", "survivors.md"):
            (out / name).unlink(missing_ok=True)
        _rmtree(out / "survivors")
        _rmtree(out / "sanitizer")  # [ai-tooling #112] an earlier run's sanitizer pass

    def game_env(self) -> dict[str, str]:
        env = {k: v for k, v in os.environ.items()}
        env.update(HEADLESS)
        if self.game_dir:
            env["SJPORT_GAME_DIR"] = str(self.game_dir)
        else:
            env.pop("SJPORT_GAME_DIR", None)
        return env

    def tool(self, name: str) -> str:
        path = shutil.which(name, path=self.env["PATH"])
        if path is None:
            raise SetupError(f"{name} not found on the developer prompt's PATH")
        return path

    def ninja(self, *args: str) -> str:
        r = subprocess.run([self.tool("ninja"), "-C", str(self.build), *args], capture_output=True, text=True,
                           env=self.env, errors="replace")
        if r.returncode != 0:
            raise SetupError(f"ninja {' '.join(args)[:200]} failed:\n{(r.stdout + r.stderr)[-2000:]}")
        return r.stdout

    def setup(self) -> None:
        args = self.args
        self.check_out()
        if not (self.build / "build.ninja").is_file():
            raise SetupError(f"{self.build} is not configured: run cmake --preset {self.preset} first (sj-build)")
        if args.no_game_dir:
            self.game_dir = None
        else:
            g = pathlib.Path(args.game_dir or os.environ.get("SJPORT_GAME_DIR") or DEFAULT_GAME_DIR)
            self.game_dir = g.resolve() if g.is_dir() else None
            if self.game_dir is None:
                self.log(f"warning: no game folder at {g}: tests that need SJPORT_GAME_DIR skip, and a skip is not evidence")
        self.log(f"mutate: preset {self.preset}, {len(self.mutants)} mutants in {', '.join(self.sources)}; "
                 f"SJPORT_GAME_DIR={self.game_dir or '(unset)'}; out {self.out}; base {getattr(args, 'base', 'HEAD')} "
                 f"({getattr(args, 'base_sha', '?')[:12]})")
        ex = getattr(args, "excluded", None) or {}
        excluded = excluded_text(ex.get("by_stub", {}), ex.get("by_fatal", {}))
        if excluded:
            self.log(f"scope: {excluded}")
        sample = getattr(args, "sample_meta", None)
        if sample:
            self.log(f"sample: {sample['size']} of the scope's {sample['population']} mutants, seed {sample['seed']}")
        self.env = devenv()
        self.tests = self.select_tests()
        if not self.tests:
            raise SetupError("no test selected")
        exes = sorted({e for t in self.tests for e in t.exes})
        # The tests name their executables with the tree's own spelling; ninja's targets are case-sensitive.
        spelled = {norm(a): a for t in self.tests for a in self._exe_spellings(t)}
        targets = [os.path.relpath(spelled.get(e, e), self.build).replace("\\", "/") for e in exes]
        if not args.no_build and targets:
            self.log(f"building {len(targets)} targets in {self.build.name}")
            self.ninja(*targets)
        compdb = json.loads(self.ninja("-t", "compdb"))
        self.compdb = {norm(e["output"], e["directory"]): e for e in compdb}
        by_file = {norm(e["file"], e["directory"]): e for e in compdb if e["file"].endswith(".c")}
        self.link = {}
        for exe, rel in zip(exes, targets):
            lines = [x for x in self.ninja("-t", "commands", "-s", rel).splitlines() if x.strip()]
            if not lines:
                raise SetupError(f"ninja has no command for {rel}")
            self.link[exe] = link_tokens(lines[-1])
        self.files: dict[str, FileInfo] = {}
        for i, (rel, src) in enumerate(self.sources.items()):
            entry = by_file.get(norm(str(REPO / rel)))
            if entry is None:
                raise SetupError(f"{rel} is not compiled in {self.preset} (no compile command)")
            obj = norm(entry["output"], entry["directory"])
            query = self.ninja("-t", "query", entry["output"].replace("\\", "/"))
            consumers = set()
            if "outputs:" in query:
                for line in query.split("outputs:", 1)[1].splitlines():
                    if line.strip():
                        consumers.add(norm(line.strip(), self.build))
            info = FileInfo(rel, i, src.text, win_split(entry["command"]), obj, consumers)
            for exe, toks in self.link.items():
                inputs = {norm(t, self.build) for t in link_inputs(toks)}
                if obj in inputs or inputs & consumers:
                    info.exes.add(exe)
            info.tests = [t.name for t in self.tests if set(t.exes) & info.exes]
            if not info.tests:
                self.log(f"warning: no selected test runs code from {rel}; all its mutants survive")
            self.files[rel] = info
        self.scratch_objs = {}
        for exe, toks in self.link.items():
            for t in link_inputs(toks):
                key = norm(t, self.build)
                entry = self.compdb.get(key)
                if entry and bakes_test_paths(entry["command"]) and key not in self.scratch_objs:  # [ai-tooling #384]
                    self.scratch_objs[key] = entry
        self.fixtures_and_baseline()

    def select_tests(self) -> list[TestSpec]:
        args = self.args
        specs: list[TestSpec] = []
        bin_re = re.compile(re.escape(self.bin.as_posix()) + r"/([^/\"';]+?\.exe)", re.I)
        default_cwd = str(self.build / "tests") if (self.build / "tests").is_dir() else str(self.build)
        if args.ctest:
            regex = "|".join(f"({r})" for r in args.ctest)
            data = self.ctest_json(regex)
            for t in data.get("tests", []):
                props = {p["name"]: p["value"] for p in t.get("properties", [])}
                if "FIXTURES_SETUP" in props or "FIXTURES_CLEANUP" in props:
                    continue
                if not t.get("command"):
                    continue
                env = {}
                for kv in _as_list(props.get("ENVIRONMENT")):
                    k, _, v = kv.partition("=")
                    env[k] = v
                exes = []
                for a in t["command"]:
                    for m in bin_re.finditer(a.replace("\\", "/")):
                        exes.append(norm(str(self.bin / m.group(1))))
                specs.append(TestSpec(t["name"], list(t["command"]), props.get("WORKING_DIRECTORY", default_cwd),
                                      env, float(props.get("TIMEOUT", 1500)), props, list(dict.fromkeys(exes))))
        for item in args.exe or []:
            parts = win_split(item)
            name = parts[0] if parts[0].lower().endswith(".exe") else parts[0] + ".exe"
            path = self.bin / os.path.basename(name)
            specs.append(TestSpec(item, [str(path), *parts[1:]], default_cwd, {}, 300.0, {}, [norm(str(path))]))
        return specs

    def _exe_spellings(self, spec: TestSpec) -> list[str]:
        """The build/<P>/bin executables a test names, spelled as it spells them (forward slashes)."""
        bin_re = re.compile(re.escape(self.bin.as_posix()) + r"/([^/\"';]+?\.exe)", re.I)
        found = []
        for a in spec.argv:
            for m in bin_re.finditer(a.replace("\\", "/")):
                found.append(a.replace("\\", "/")[m.start():m.end()])
        return found

    def ctest_json(self, regex: str | None) -> dict:
        argv = [self.tool("ctest"), "--test-dir", str(self.build), "-N", "--show-only=json-v1"]
        if regex:
            argv += ["-R", regex]
        r = subprocess.run(argv, capture_output=True, text=True, env=self.env, errors="replace")
        try:
            return json.loads(r.stdout)
        except json.JSONDecodeError:
            raise SetupError(f"ctest --show-only failed: {(r.stdout + r.stderr)[-500:]}") from None

    def fixtures_and_baseline(self) -> None:
        """The unmodified tree's tests through ctest (their fixtures first), before any worker exists."""
        env = self.game_env()
        ctest = self.tool("ctest")
        if self.args.ctest:
            regex = "|".join(f"({r})" for r in self.args.ctest)
            argv = [ctest, "--test-dir", str(self.build), "-R", regex, "--output-on-failure", "--no-tests=error"]
            what = "baseline (ctest with its fixtures)"
        else:
            names = [t["name"] for t in self.ctest_json(None).get("tests", [])
                     if any(p["name"] == "FIXTURES_SETUP" for p in t.get("properties", []))]
            if not names:
                return
            regex = "^(" + "|".join(re.escape(n) for n in names) + ")$"
            argv = [ctest, "--test-dir", str(self.build), "-R", regex, "--output-on-failure"]
            what = "fixtures"
        self.log(f"{what}: {' '.join(argv[1:])}")
        rc, output, seconds, _ = run_proc(argv, self.build, env, 3600)
        (self.out / "baseline_ctest.log").write_text(output, encoding="utf-8")
        if rc != 0:
            raise SetupError(f"the unmodified {what} is not green (exit {rc}); see {self.out / 'baseline_ctest.log'}", 3)
        self.log(f"{what}: green in {seconds:.0f} s")

    # -- per-test arguments in a worker
    def worker_argv(self, spec: TestSpec, wdir: pathlib.Path, linked: dict[str, str]) -> list[str]:
        out = []
        scratch_old = (self.build / "tests" / "scratch").as_posix()
        scratch_new = (wdir / "scratch").as_posix()
        bin_re = re.compile(re.escape(self.bin.as_posix()) + r"/([^/\"';]+?\.exe)", re.I)
        for a in spec.argv:
            f = a.replace("\\", "/")
            if not bin_re.search(f) and scratch_old.lower() not in f.lower():
                out.append(a)
                continue
            f = bin_re.sub(lambda m: linked.get(norm(str(self.bin / m.group(1))), m.group(0)).replace("\\", "/"), f)
            f = re.sub(re.escape(scratch_old), scratch_new, f, flags=re.I)
            out.append(f)
        return out

    def test_env(self, spec: TestSpec) -> dict[str, str]:
        env = self.game_env()
        env.update(spec.env)
        return env

    # -- the run
    def execute(self) -> int:
        workers = [Worker(self, i) for i in range(max(1, self.args.jobs))]
        with concurrent.futures.ThreadPoolExecutor(len(workers)) as pool:
            for f in [pool.submit(w.setup) for w in workers]:
                f.result()
        self.log(f"baseline: green in {len(workers)} workers; tests {', '.join(t.name for t in self.tests)}")
        if self.baseline_skips:
            self.log(f"warning: {len(self.baseline_skips)} baseline cases skipped (not evidence): "
                     + ", ".join(self.baseline_skips[:10]))
        self.setup_durations = dict(self.durations)
        self.log("time limits: " + "; ".join(
            f"{t.name} B {self.durations.get(t.name, 0.0):.1f} s, limit "
            f"{mutant_timeout(t.timeout, self.durations.get(t.name, 2.0)):.1f} s"
            f"{', stops at its first failing case' if self.stop_early.get(t.name) else ''}" for t in self.tests
            if t.name in self.durations))
        jobs: queue.Queue[Mutant | Control] = queue.Queue()
        for job in self.job_order():
            jobs.put(job)
        self.t0 = time.monotonic()
        threads = [threading.Thread(target=w.loop, args=(jobs,), daemon=True) for w in workers]
        for t in threads:
            t.start()
        try:
            for t in threads:
                while t.is_alive():
                    t.join(0.5)
        except KeyboardInterrupt:
            self.stop.set()
            self.log("interrupted: writing the results so far")
        return self.finish()

    def n_controls(self) -> int:
        return max(0, int(getattr(self.args, "controls", DEFAULT_CONTROLS)))

    def job_order(self) -> list[Mutant | Control]:
        """[ai-tooling #110] The mutants in order, each control before the mutant at its position."""
        positions = control_positions(self.n_controls(), len(self.mutants))
        jobs: list[Mutant | Control] = []
        for i, m in enumerate(self.mutants):
            jobs += [Control(k, p) for k, p in enumerate(positions) if p == i]
            jobs.append(m)
        jobs += [Control(k, p) for k, p in enumerate(positions) if p >= len(self.mutants)]
        return jobs

    def raise_b(self, name: str, seconds: float) -> None:
        """[ai-tooling #110] A run whose outcome equalled the baseline raises the test's B when it was slower."""
        with self.log_lock:
            if seconds > self.durations.get(name, 0.0):
                self.durations[name] = seconds

    def limit(self, spec: TestSpec) -> tuple[float, bool]:
        """[ai-tooling #110] (the test's limit now, whether it stops at its first failing case)."""
        with self.log_lock:
            return mutant_timeout(spec.timeout, self.durations.get(spec.name, 2.0)), self.stop_early.get(spec.name, False)

    def record_control(self, c: Control, worker: int, green: bool, detail: str, seconds: float, runs: list[dict]) -> None:
        with self.log_lock:
            self.controls.append({"index": c.index, "position": c.position, "worker": worker, "green": green,
                                  "detail": detail, "seconds": round(seconds, 2), "runs": runs})
        n = self.n_controls()
        if green:
            self.log(f"control {c.index + 1}/{n} (queue position {c.position}, w{worker}): green in {seconds:.0f} s")
        else:
            self.log(f"control {c.index + 1}/{n} (queue position {c.position}, w{worker}): NOT GREEN: {detail}")

    def record(self, m: Mutant, status: str, killed_by: str = "", detail: str = "", seconds: float = 0.0,
               runs: list[dict] | None = None) -> None:
        with self.log_lock:
            self.results[m.id] = {
                "id": m.id, "op": m.op, "file": m.file, "line": m.line, "function": m.function,
                "before": m.before, "after": m.after, "status": status, "killed_by": killed_by,
                "detail": detail, "seconds": round(seconds, 2), "runs": list(runs or [])}
            if killed_by:
                self.kills[killed_by] += 1
            done = len(self.results)
        if status == "survived":
            self.log(f"[{done}/{len(self.mutants)}] {m.id} SURVIVED {m.describe()}")
            diff = self.diff(m)
            (self.out / "survivors").mkdir(exist_ok=True)
            (self.out / "survivors" / f"{m.id}.diff").write_text(diff, encoding="utf-8")
        elif status == "build-error":
            self.log(f"[{done}/{len(self.mutants)}] {m.id} build error {m.describe()}", echo=False)
        elif status == "harness-error":
            self.log(f"[{done}/{len(self.mutants)}] {m.id} HARNESS ERROR (not measured) {m.describe()}: {detail}")
        else:
            self.log(f"[{done}/{len(self.mutants)}] {m.id} {status} {killed_by} {seconds:.1f}s", echo=False)
        if done % 25 == 0 or done == len(self.mutants):
            c = collections.Counter(r["status"] for r in self.results.values())
            rate = time.monotonic() - self.t0
            self.log(f"progress {done}/{len(self.mutants)}: killed {c['killed'] + c['timeout']}, survived "
                     f"{c['survived']}, build error {c['build-error']}, no-op {c['no-op']}, harness error "
                     f"{c['harness-error']}; {rate / 60:.1f} min")

    def diff(self, m: Mutant) -> str:
        text = self.sources[m.file].text
        return "".join(difflib.unified_diff(text.splitlines(True), m.apply(text).splitlines(True),
                                            f"a/{m.file}", f"b/{m.file}", n=2))

    def finish(self) -> int:
        order = {m.id: i for i, m in enumerate(self.mutants)}
        results = sorted(self.results.values(), key=lambda r: order[r["id"]])
        now = time.monotonic()
        controls = sorted(self.controls, key=lambda r: r["index"])
        meta = {
            "tool": "tools/mutate.py", "operator_set": OPERATOR_SET, "preset": self.preset,
            "selectors": list(self.args.ctest or []) + list(self.args.exe or []), "files": list(self.sources),
            "scope": self.args.scope_text, "game_dir": str(self.game_dir or ""), "jobs": self.args.jobs,
            "complete": len(results) == len(self.mutants) and len(controls) == self.n_controls(),
            "machine_minutes": round((now - self.t_start) / 60, 1),
            "setup_minutes": round((self.t0 - self.t_start) / 60, 1),
            "minutes": round((now - self.t0) / 60, 1),
            "worker_minutes": round(sum(r["seconds"] for r in results) / 60, 1),
            "timeout_minutes": round(sum(r["seconds"] for r in results if r["status"] == "timeout") / 60, 1),
            "baseline_skips": self.baseline_skips, "tests": [t.name for t in self.tests],
            "raw": bool(getattr(self.args, "raw", False)), "min_rate": self.args.min_rate,
            "sample": getattr(self.args, "sample_meta", None),
            "base": getattr(self.args, "base", "HEAD"), "base_sha": getattr(self.args, "base_sha", ""),
            "excluded": getattr(self.args, "excluded", None) or {"silent_stub_calls": 0, "by_stub": {}},
            "controls": {"requested": self.n_controls(), "results": controls},
            "time_limits": {
                t.name: {"setup_b": round(self.setup_durations.get(t.name, 0.0), 2),
                         "b": round(self.durations.get(t.name, 0.0), 2),
                         "last_limit": round(mutant_timeout(t.timeout, self.durations.get(t.name, 2.0)), 2),
                         "ctest_timeout": t.timeout, "stops_early": bool(self.stop_early.get(t.name))}
                for t in self.tests if t.name in self.durations},
        }
        if getattr(self.args, "audit", None):  # [ai-tooling #112] an audit's module: no gate
            meta["audit"] = self.args.audit
        self.meta, self.rows = meta, results
        classes = self.write(meta, results)
        if not meta["complete"]:
            print("incomplete run: not every mutant or control ran", file=sys.stderr)
        elif controls_green(meta) is False:
            print("a control is not green: the limits or the tests do not hold under this load, so the rate is not "
                  "evidence (exit 3)", file=sys.stderr)
        return exit_code(meta, summarize(results, classes, self.args.min_rate, meta["raw"])["gate"])

    def write(self, meta: dict, rows: list[dict]) -> dict[str, tuple[str, str]]:
        """results.json, survivors.md and report.md from meta and rows, the paste block printed; the classes used
        ([ai-tooling #112] the sanitizer pass writes them again with its meta)."""
        (self.out / "results.json").write_text(json.dumps({"meta": meta, "mutants": rows}, indent=1),
                                               encoding="utf-8")
        classes = load_classes(self.args.classify)
        paste, full = render(meta, rows, classes, self.args.min_rate)
        (self.out / "survivors.md").write_text(paste, encoding="utf-8")
        (self.out / "report.md").write_text(full, encoding="utf-8")
        print(paste)
        print(f"results: {self.out / 'results.json'}; report: {self.out / 'report.md'}; "
              f"paste block: {self.out / 'survivors.md'}; survivor diffs: {self.out / 'survivors'}")
        return classes


def sanitizer_pass(run: Run) -> int:
    """[ai-tooling #112] D-6: the main run's CMP, OFF and LOOP* survivors rerun under SANITIZER_PRESET into
    <out>/sanitizer, after a complete run with green controls in another preset. Its result goes into the
    main meta's "sanitizer" entry and the main outputs are written again; the main counts stay as they are.
    Returns 3 for an inner baseline that is not green, 2 for another inner setup error, 1 for an incomplete
    pass, else 0."""
    meta, rows = run.meta, run.rows
    t0 = time.monotonic()
    info: dict = {"status": "", "preset": SANITIZER_PRESET, "rerun": [], "killed": {}, "with_report": 0,
                  "timeout": [], "survived": [], "other": {}, "machine_minutes": 0.0}
    code = 0
    ids = sanitizer_candidates(rows)
    if run.preset == SANITIZER_PRESET:
        status = f"skipped: the run's own preset is {SANITIZER_PRESET}"
    elif not meta.get("complete", True) or run.stop.is_set():
        status = "skipped: the main run is incomplete"
    elif controls_green(meta) is False:
        status = "skipped: a control of the main run is not green"
    elif not ids:
        status = "none to rerun"
    else:
        by_id = {m.id: m for m in run.mutants}
        mutants = [by_id[i] for i in ids]
        files = {m.file for m in mutants}
        args = argparse.Namespace(**vars(run.args))
        args.preset, args.out, args.controls = SANITIZER_PRESET, str(run.out / "sanitizer"), 0
        args.jobs = max(1, min(int(getattr(run.args, "jobs", 1)), len(mutants), SANITIZER_JOBS))
        args.raw, args.min_rate, args.classify, args.audit = True, 0.0, None, "sanitizer pass"  # no gate
        args.sanitizer_pass, args.extra, args.extra_only, args.sample_meta = False, None, False, None
        args.ids = ",".join(ids)
        args.scope_text = "; ".join(x for x in (getattr(run.args, "scope_text", ""),
                                                f"sanitizer pass of {len(ids)} survivors") if x)
        info["rerun"] = ids
        run.log(f"sanitizer pass: {len(ids)} CMP, OFF and LOOP* survivors rerun in {SANITIZER_PRESET} with "
                f"{args.jobs} workers into {args.out}")
        inner = Run(args, mutants, {rel: src for rel, src in run.sources.items() if rel in files})
        inner.t_start = inner.t0 = time.monotonic()
        try:
            inner.setup()
            inner.execute()
        except SetupError as e:
            status, code = ("not green: " if e.code == 3 else "setup error: ") + str(e), e.code
        else:
            results = inner.results
            for i in ids:
                r = results.get(i)
                if r is None:
                    continue
                if r["status"] == "killed":
                    info["killed"][i] = r.get("detail") or r.get("killed_by", "")
                elif r["status"] == "timeout":
                    info["timeout"].append(i)
                elif r["status"] == "survived":
                    info["survived"].append(i)
                else:
                    info["other"][i] = r["status"]
            info["with_report"] = sum(1 for d in info["killed"].values() if SANITIZER_LINE.search(d))
            if inner.stop.is_set() or any(i not in results for i in ids):
                status, code = "incomplete", 1
                if inner.stop.is_set():
                    run.stop.set()
            else:
                status = "ran"
    info["status"] = status
    info["machine_minutes"] = round((time.monotonic() - t0) / 60, 1)
    meta["sanitizer"] = info
    run.log(f"sanitizer pass: {status}")
    run.write(meta, rows)
    return code


class Worker:
    """One throwaway build folder: its objects, executables, DLL copies and test scratch."""

    def __init__(self, run: Run, index: int) -> None:
        self.run, self.index = run, index
        self.dir = run.out / "workers" / f"w{index}"
        self.bin = self.dir / "bin"
        self.scratch = self.dir / "scratch"
        self.objs: dict[str, str] = {}
        self.runs: list[dict] = []  # [ai-tooling #110] the test runs of the current job

    def compile(self, tokens: Sequence[str], source: str, new_source: str, obj: pathlib.Path,
                include: str | None = None, scratch: bool = False) -> tuple[int | None, str]:
        run = self.run
        argv = rewrite_compile(tokens, source, new_source, str(obj), str(run.build), include,
                               ((run.build / "tests" / "scratch").as_posix(), self.scratch.as_posix()) if scratch else None,
                               (run.bin.as_posix(), self.bin.as_posix()) if scratch else None)  # [ai-tooling #384]
        rc, out, _, _ = run_proc(argv, run.build, run.env, 600)
        return rc, out

    def link(self, exe: str, objs: dict[str, str], out_exe: pathlib.Path | None = None,
             drop_objects: bool = False, hook: bool = True, extra: Sequence[str] = ()) -> tuple[int | None, str, str]:
        run = self.run
        replace = dict(self.objs)
        prepend = list(extra) + ([str(self.dir / "nodialog.obj")] if hook else [])
        for rel, obj in objs.items():
            info = run.files[rel]
            inputs = {norm(t, run.build) for t in link_inputs(run.link[exe])}
            if info.obj in inputs:
                replace[info.obj] = obj
            else:
                prepend.insert(0, obj)
        target = out_exe or self.bin / os.path.basename(exe)
        argv = rewrite_link(run.link[exe], str(target), replace, prepend, str(run.build), drop_objects)
        for attempt in range(5):
            rc, out, _, _ = run_proc(argv, run.build, run.env, 600)
            if rc == 0 or "LNK1104" not in out and "LNK1168" not in out:
                break
            time.sleep(0.5 * (attempt + 1))
        return rc, out, str(target)

    def setup(self) -> None:
        run = self.run
        _rmtree(self.dir)
        self.bin.mkdir(parents=True)
        (self.dir / "src").mkdir()
        for dll in run.bin.glob("*.dll"):
            shutil.copy2(dll, self.bin / dll.name)
        first = next(iter(run.files.values()))
        rc, out = self.compile(first.compile, str(REPO / first.rel), str(HOOK_SOURCE), self.dir / "nodialog.obj")
        if rc != 0:
            raise SetupError(f"w{self.index}: the no-dialog hook does not compile:\n{out[-1500:]}")
        self.check_hook(first)
        for key, entry in run.scratch_objs.items():
            obj = self.dir / "objs" / (hashlib.sha1(key.encode()).hexdigest()[:12] + ".obj")
            obj.parent.mkdir(exist_ok=True)
            rc, out = self.compile(win_split(entry["command"]), norm(entry["file"], entry["directory"]),
                                   norm(entry["file"], entry["directory"]), obj, scratch=True)
            if rc != 0:
                raise SetupError(f"w{self.index}: {entry['file']} does not compile with this worker's folders:\n{out[-1500:]}")
            self.objs[key] = str(obj)
        for info in run.files.values():
            folder = self.dir / "src" / str(info.index)
            folder.mkdir()
            copy = folder / pathlib.Path(info.rel).name
            copy.write_text(info.text, encoding="utf-8", errors="surrogateescape", newline="")
            obj = folder / (copy.stem + ".obj")
            rc, out = self.compile(info.compile, str(REPO / info.rel), str(copy), obj,
                                   include=str((REPO / info.rel).parent))
            if rc != 0:
                raise SetupError(f"w{self.index}: the unmodified copy of {info.rel} does not compile:\n{out[-1500:]}", 3)
            shutil.copyfile(obj, folder / "baseline.obj")
            self.baseline(info, str(obj))

    def check_hook(self, first: FileInfo) -> None:
        """A probe linked with the hook must start with the dialogs off and an unbuffered stdout, and one without it
        must not: its stdout line arrives before its stderr marker with the hook and after it without
        ([ai-tooling #110]; stderr is unbuffered, stdout to a pipe fully buffered unless the hook changes it)."""
        run = self.run
        exes = sorted(e for info in run.files.values() for e in info.exes)
        if not exes:
            return
        probe = self.dir / "probe.c"
        probe.write_text(PROBE_C, encoding="utf-8")
        rc, out = self.compile(first.compile, str(REPO / first.rel), str(probe), self.dir / "probe.obj")
        if rc != 0:
            raise SetupError(f"w{self.index}: the hook probe does not compile:\n{out[-1500:]}")
        values = []
        for hook in (True, False):
            target = self.bin / ("probe.exe" if hook else "probe0.exe")
            rc, out, _ = self.link(exes[0], {}, target, drop_objects=True, hook=hook,
                                   extra=[str(self.dir / "probe.obj")])
            if rc != 0:
                raise SetupError(f"w{self.index}: the hook probe does not link:\n{out[-1500:]}")
            rc, out, _, _ = run_proc([str(target)], self.dir, None, 60, CREATE_NO_WINDOW | CREATE_DEFAULT_ERROR_MODE)
            got = probe_values(out)
            if rc != 0 or got is None:
                raise SetupError(f"w{self.index}: the hook probe did not run: exit {rc}: {out[-500:]}")
            values.append(got)
        (mode, report, first_with), (mode0, _, first_without) = values
        debug_runtime = any(t in ("/MDd", "-MDd", "/MTd", "-MTd") for t in first.compile)
        if mode & NO_DIALOG_MODE != NO_DIALOG_MODE or mode0 & NO_DIALOG_MODE == NO_DIALOG_MODE or (
                debug_runtime and report != 1):
            raise SetupError(f"w{self.index}: the no-dialog hook does not run before main "
                             f"(error mode {mode:#x} with it, {mode0:#x} without; assert report mode {report})")
        if not first_with or first_without:
            raise SetupError(f"w{self.index}: the hook does not make stdout unbuffered: the probe's stdout line came "
                             f"{'before' if first_with else 'after'} its stderr marker with the hook and "
                             f"{'before' if first_without else 'after'} it without (stdout's buffering: expected "
                             f"before with the hook, after without)")
        if self.index == 0:
            run.log(f"no-dialog hook: error mode {mode:#x} with it, {mode0:#x} without"
                    + (f"; assert reports to stderr (mode {report})" if debug_runtime else "")
                    + "; stdout unbuffered with it, buffered without")

    def run_test(self, spec: TestSpec, linked: dict[str, str], timeout: float,
                 stop_early: bool = False) -> tuple[str, str, float, str]:
        """(outcome, output, seconds, stop line). stop_early: read the output through stream_proc and stop the test
        at its first failing case, whose line makes the outcome fail ([ai-tooling #110])."""
        run = self.run
        argv = run.worker_argv(spec, self.dir, linked)
        cwd = spec.cwd
        stopped = ""
        if stop_early:
            rc, out, seconds, timed_out, stopped = stream_proc(argv, cwd, run.test_env(spec), timeout, STOP_LINE)
        else:
            rc, out, seconds, timed_out = run_proc(argv, cwd, run.test_env(spec), timeout)
        if rc is None and not timed_out and not stopped:
            return "no-start", out, seconds, ""  # the process did not start: no outcome of the test, whatever its properties
        if stopped:
            return "fail", out, seconds, stopped  # utest exits with the number of failed cases: it cannot pass
        return spec.outcome(rc, out, timed_out), out, seconds, ""

    def baseline(self, info: FileInfo, obj: str) -> None:
        run = self.run
        linked: dict[str, str] = {}
        for exe in sorted(info.exes):
            rc, out, target = self.link(exe, {info.rel: obj})
            if rc != 0:
                raise SetupError(f"w{self.index}: the unmodified {os.path.basename(exe)} does not link:\n{out[-1500:]}", 3)
            linked[exe] = target
        _rmtree(self.scratch)
        for spec in run.tests:
            if spec.name not in info.tests:
                continue
            oc, out, seconds, _ = self.run_test(spec, linked, spec.timeout)
            log = self.dir / "baseline.log"
            with open(log, "a", encoding="utf-8") as f:
                f.write(f"==== {spec.name}: {oc} in {seconds:.2f} s\n{out}\n")
            if oc not in ("pass", "skip"):
                raise SetupError(f"w{self.index}: {spec.name} is not green on the unmodified {info.rel} "
                                 f"({oc}); see {log}", 3)
            # [ai-tooling #110] D-12: stopped at its first failing case only when every baseline run of every
            # worker passed as a plain utest run with its header and no failed case.
            eligible = (spec.may_stop_early() and oc == "pass" and UTEST_HEADER.search(out) is not None
                        and STOP_LINE.search(out) is None)
            with run.log_lock:
                previous = run.baseline.get(spec.name)
                if previous is not None and previous != oc:
                    raise SetupError(f"{spec.name}: the baseline is {previous} in one worker and {oc} in another", 3)
                run.baseline[spec.name] = oc
                run.durations[spec.name] = max(run.durations.get(spec.name, 0.0), seconds)
                run.stop_early[spec.name] = run.stop_early.get(spec.name, True) and eligible
                cases = re.search(r"Running (\d+) test cases", out)
                run.cases[spec.name] = max(run.cases.get(spec.name, 1), int(cases.group(1)) if cases else 1)
                if self.index == 0:
                    for m in re.finditer(r"\[  SKIPPED \] (?!\d+ tests)(\S+)", out):
                        item = f"{spec.name}: {m.group(1)}"
                        if item not in run.baseline_skips:
                            run.baseline_skips.append(item)

    def loop(self, jobs: queue.Queue[Mutant | Control]) -> None:
        run = self.run
        while not run.stop.is_set():
            try:
                job = jobs.get_nowait()
            except queue.Empty:
                return
            t0 = time.monotonic()
            self.runs = []
            if isinstance(job, Control):
                green, detail = self._retry(self.control, f"control {job.index + 1}", lambda d: (False, d))
                run.record_control(job, self.index, green, detail, time.monotonic() - t0, self.runs)
                continue
            status, killed_by, detail = self.attempt(job)
            run.record(job, status, killed_by, detail, time.monotonic() - t0, self.runs)

    def attempt(self, m: Mutant) -> tuple[str, str, str]:
        """One mutant's result, with the harness's own failures kept apart from the mutant's.

        A locked file or a process that does not start (OSError, PermissionError included, and HarnessFault)
        says nothing about the mutant: it is tried again up to HARNESS_RETRIES times, after a growing pause,
        and then recorded as harness-error, as is any other exception of the harness at once. Never a build
        error, which would silently leave the rate, and never a kill.
        """
        return self._retry(lambda: self.mutant(m), m.id, lambda d: ("harness-error", "", d))

    def _retry(self, job, label: str, failed):
        """job() with HARNESS_RETRIES retries on a harness fault; failed(detail) when the harness keeps failing."""
        fault: Exception | None = None
        for retry in range(HARNESS_RETRIES + 1):
            if retry:
                self.run.log(f"w{self.index}: {label} harness fault, retry {retry} of {HARNESS_RETRIES}: {fault!r}",
                             echo=False)
                time.sleep(HARNESS_PAUSE * retry)
            self.runs = []
            try:
                return job()
            except (OSError, HarnessFault) as e:
                fault = e
            except Exception as e:  # noqa: BLE001  (one job's harness failure must not end the run)
                return failed(f"harness: {e!r}"[:300])
        return failed(f"harness, after {HARNESS_RETRIES} retries: {fault!r}"[:300])

    def test_run(self, spec: TestSpec, linked: dict[str, str]) -> tuple[str, str, float, str, float]:
        """[ai-tooling #110] One test run of a job under the limit now in force: (outcome, output, seconds, stop line,
        limit). It is added to the job's runs, and raises the test's B when its outcome equals the baseline."""
        run = self.run
        limit, stop_early = run.limit(spec)
        oc, out, seconds, stopped = self.run_test(spec, linked, limit, stop_early)
        self.runs.append({"test": spec.name, "outcome": oc, "seconds": round(seconds, 2), "limit": round(limit, 2),
                          "stopped": bool(stopped)})
        if oc == "no-start":
            raise HarnessFault(f"{spec.name}: {out.strip()[:200]}")
        if oc == run.baseline.get(spec.name) and not stopped:
            run.raise_b(spec.name, seconds)
        return oc, out, seconds, stopped, limit

    def control(self) -> tuple[bool, str]:
        """[ai-tooling #110] D-3: every test executable linked with every in-scope file's unmodified object (this
        worker's baseline.obj), every selected test run under the limits in force; (green, detail of the first
        test whose outcome differs from the baseline)."""
        run = self.run
        files = list(run.files.values())
        tests = [t for t in run.tests if any(t.name in info.tests for info in files)]
        linked: dict[str, str] = {}
        _rmtree(self.scratch)
        for spec in tests:
            for exe in spec.exes:
                objs = {info.rel: str(self.dir / "src" / str(info.index) / "baseline.obj")
                        for info in files if exe in info.exes}
                if exe in linked or not objs:
                    continue
                rc, out, target = self.link(exe, objs)
                if rc != 0:
                    first = next((x.strip() for x in out.splitlines() if "error" in x.lower()), out.strip()[:200])
                    raise HarnessFault(f"control link of {os.path.basename(exe)}: {first[:200]}")
                linked[exe] = target
            oc, out, _, stopped, limit = self.test_run(spec, linked)
            if oc != run.baseline.get(spec.name):
                what = f"`{stopped.strip()[:160]}`" if stopped else oc
                return False, f"{spec.name}: {what} (baseline {run.baseline.get(spec.name)}; limit {limit:.1f} s)"
        return True, ""

    def mutant(self, m: Mutant) -> tuple[str, str, str]:
        run = self.run
        info = run.files[m.file]
        folder = self.dir / "src" / str(info.index)
        copy = folder / pathlib.Path(info.rel).name
        obj = folder / (copy.stem + ".obj")
        obj.unlink(missing_ok=True)
        copy.write_text(m.apply(info.text), encoding="utf-8", errors="surrogateescape", newline="")
        rc, out = self.compile(info.compile, str(REPO / info.rel), str(copy), obj,
                               include=str((REPO / info.rel).parent))
        if rc is None:
            raise HarnessFault(f"compile: {out.strip()[:200]}")
        if rc != 0 or not obj.exists():
            first = next((x.strip() for x in out.splitlines() if "error" in x.lower()), out.strip()[:200])
            return "build-error", "", first[:200]
        if filecmp.cmp(obj, folder / "baseline.obj", shallow=False):
            return "no-op", "", "object identical to the unmodified one"
        with run.log_lock:  # the tests most likely to kill per second first: kills so far, then case counts
            tests = sorted((t for t in run.tests if t.name in info.tests),
                           key=lambda t: (-(run.kills[t.name] + 1) * run.cases.get(t.name, 1)
                                          / (run.durations.get(t.name, 1.0) + 0.05), t.name))
        linked: dict[str, str] = {}
        _rmtree(self.scratch)
        for spec in tests:
            for exe in spec.exes:
                if exe in info.exes and exe not in linked:
                    rc, out, target = self.link(exe, {info.rel: str(obj)})
                    if rc != 0:
                        first = next((x.strip() for x in out.splitlines() if "error" in x.lower()), out.strip()[:200])
                        # No mutant changes what is linked: a linker that does not start, or one that cannot
                        # open a file after its own retries (LNK1104, LNK1168), is a lock, not a build error.
                        if rc is None or "LNK1104" in out or "LNK1168" in out:
                            raise HarnessFault(f"link: {first[:200]}")
                        return "build-error", "", f"link: {first[:200]}"
                    linked[exe] = target
            oc, out, _, stopped, timeout = self.test_run(spec, linked)
            if oc != run.baseline.get(spec.name):
                if oc == "timeout":
                    return "timeout", spec.name, f"over {timeout:.0f} s"
                if stopped:
                    return "killed", spec.name, f"{stopped.strip()[:160]} (stopped at its first failing case)"
                # [ai-tooling #112] A sanitizer report's first line first, in every preset (the sanitizer pass counts it).
                tail = next((x.strip() for x in out.splitlines() if SANITIZER_LINE.search(x)), "") or next(
                    (x.strip() for x in reversed(out.splitlines()) if "FAILED" in x or "error" in x.lower()), "")
                tail = UBSAN_PATH.sub("", tail)  # the worker copy's folder would crowd out the report
                return "killed", spec.name, tail[:160]
        return "survived", "", ""


def load_classes(path: str | None) -> dict[str, tuple[str, str]]:
    if not path:
        return {}
    p = pathlib.Path(path)
    if not p.is_file():
        raise SetupError(f"no classification file: {path}")
    return parse_classification(p.read_text(encoding="utf-8"))


# == command line ==================================================================================
def _scope(args: argparse.Namespace) -> tuple[Scope, dict[str, Source]]:
    base = getattr(args, "base", None) or "HEAD"
    args.base, args.base_sha = base, resolve_base(base)
    files = [rel_path(f) for f in args.files] if args.files else changed_sources(base)
    if not files:
        raise SetupError(f"no file in scope: no .c file under src/ differs from {base}; name them with --files")
    lines = None
    if args.lines:
        lines = []
        for part in args.lines.split(","):
            a, _, b = part.partition("-")
            lines.append((int(a), int(b or a)))
    ops = None
    if args.ops:
        ops = {o.strip().upper() for o in args.ops.split(",") if o.strip()}
        unknown = ops - set(OPERATORS)
        if unknown:
            raise SetupError(f"unknown operators: {', '.join(sorted(unknown))}")
    scope = Scope(files, {f.strip() for f in args.functions.split(",")} if args.functions else None,
                  args.changed_functions, args.changed_lines, lines, ops, base)
    parts = []
    if scope.functions:
        parts.append("functions " + ",".join(sorted(scope.functions)))
    if scope.changed_functions:
        parts.append("changed functions")
    if scope.changed_lines:
        parts.append("changed lines")
    if args.lines:
        parts.append("lines " + args.lines)
    if ops:
        parts.append("operators " + ",".join(sorted(ops)))
    if getattr(args, "ids", None):
        parts.append("ids " + args.ids)
    args.scope_text = "; ".join(parts)
    return scope, load_sources(files)


def scope_mutants(args: argparse.Namespace) -> tuple[list[Mutant], dict[str, Source]]:
    """[ai-tooling #110] The scope's mutants without those on silent-stub call sites ([ai-tooling #112] then without the
    CONST mutants on fatal-call arguments); the counts go to args.excluded."""
    scope, sources = _scope(args)
    mutants, by_stub = exclude_stub_calls(select(sources, scope), sources, silent_stubs())
    mutants, by_fatal = exclude_fatal_args(mutants, sources, fatal_functions())
    args.excluded = {"silent_stub_calls": sum(by_stub.values()), "by_stub": by_stub,
                     "fatal_args": sum(by_fatal.values()), "by_fatal": by_fatal}
    return mutants, sources


def cmd_list(args: argparse.Namespace) -> int:
    mutants, _ = scope_mutants(args)
    for m in mutants:
        print(f"{m.id}\t{m.describe()}")
    counts = collections.Counter(m.op for m in mutants)
    excluded = excluded_text(args.excluded["by_stub"], args.excluded["by_fatal"])
    print(f"{len(mutants)} mutants: " + ", ".join(f"{op} {counts[op]}" for op in OPERATORS if counts[op])
          + (f"; {excluded}" if excluded else ""))
    return 0


def cmd_show(args: argparse.Namespace) -> int:
    scope, sources = _scope(args)
    for m in select(sources, scope):
        if m.id == args.id:
            text = sources[m.file].text
            print(m.describe())
            print("".join(difflib.unified_diff(text.splitlines(True), m.apply(text).splitlines(True),
                                               f"a/{m.file}", f"b/{m.file}", n=3)))
            return 0
    raise SetupError(f"no mutant {args.id} in the scope")


def resolve_gate(args: argparse.Namespace) -> None:
    """--smoke is --sample 150 --raw --min-rate 70; an explicit --sample or --min-rate beside it wins."""
    if args.smoke:
        args.raw = True
        if args.sample is None:
            args.sample = SMOKE_SAMPLE
        if args.min_rate is None:
            args.min_rate = SMOKE_MIN_RATE
    if args.min_rate is None:
        args.min_rate = DEFAULT_MIN_RATE


def cmd_run(args: argparse.Namespace) -> int:
    return run_module(args)[0]


def run_module(args: argparse.Namespace) -> tuple[int, Run | None]:
    """[ai-tooling #112] One run (cmd_run's body, also an audit's module): (exit code, the Run). A setup error
    raises SetupError, a scope without a mutant NoMutant; the sanitizer pass follows when args asks for it."""
    t_start = time.monotonic()
    if not args.ctest and not args.exe:
        raise SetupError("name the tests: --ctest REGEX or --exe \"NAME [ARGS]\"")
    resolve_gate(args)
    if args.sample is not None and args.sample < 1:
        raise SetupError("--sample takes a number of mutants, 1 or more")
    if args.controls < 0:
        raise SetupError("--controls takes a number of control jobs, 0 or more")
    mutants, sources = scope_mutants(args)
    if args.ids:
        wanted = {i.strip() for i in args.ids.split(",") if i.strip()}
        missing = wanted - {m.id for m in mutants}
        if missing:
            raise SetupError(f"no such mutants in the scope: {', '.join(sorted(missing))} (mutants on silent-stub "
                             "call sites and CONST mutants on fatal-call arguments are not in it)")
        mutants = [m for m in mutants if m.id in wanted]
    args.sample_meta = None
    if args.sample is not None and mutants and not args.extra_only:
        population = len(mutants)
        mutants, seed = sample_mutants(mutants, args.sample, args.seed)
        args.sample_meta = {"requested": args.sample, "size": len(mutants), "population": population, "seed": seed}
    if args.extra_only:
        if not args.extra:
            raise SetupError("--extra-only needs --extra FILE")
        mutants = []
    if args.extra:
        mutants += load_extras(args.extra, sources)
        args.scope_text = "; ".join(x for x in (args.scope_text, "ad-hoc " + args.extra
                                                 + (" only" if args.extra_only else "")) if x)
    if not mutants:
        raise NoMutant("the scope has no mutant (no function body of the files in scope changes, or every mutant "
                       "lies on a silent-stub call site or is a CONST mutant on a fatal-call argument)")
    load_classes(args.classify)
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetErrorMode(NO_DIALOG_MODE)  # inherited by every child process
    run = Run(args, mutants, sources)
    run.t_start = run.t0 = t_start
    run.setup()
    code = run.execute()
    if getattr(args, "sanitizer_pass", False):
        code = max(code, sanitizer_pass(run))
    return code, run


# == audit ([ai-tooling #112] D-7) =================================================================
def load_manifest(path: str) -> dict:
    """{"base": REV | None, "modules": [{"name", "files", "ctest", "exe"}, ...]} from an audit manifest; a
    SetupError (exit 2) naming the first problem."""
    p = pathlib.Path(path)
    if not p.is_file():
        raise SetupError(f"no manifest: {path}")
    try:
        data = json.loads(p.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        raise SetupError(f"{path}: not JSON: {e}") from None
    if not isinstance(data, dict):
        raise SetupError(f'{path}: the manifest is a JSON object {{"base", "modules"}}')
    unknown = sorted(set(data) - {"base", "modules"})
    if unknown:
        raise SetupError(f"{path}: unknown keys {', '.join(unknown)} (the manifest has base and modules)")
    base = data.get("base")
    if base is not None and (not isinstance(base, str) or not base.strip()):
        raise SetupError(f"{path}: base is a revision, a non-empty string")
    modules = data.get("modules")
    if not isinstance(modules, list) or not modules:
        raise SetupError(f"{path}: modules is missing or empty (a list of {{name, files, ctest | exe}})")
    out, names = [], set()
    for i, mod in enumerate(modules):
        where = f"{path}: module {i + 1}"
        if not isinstance(mod, dict):
            raise SetupError(f"{where}: a module is a JSON object {{name, files, ctest | exe}}")
        unknown = sorted(set(mod) - {"name", "files", "ctest", "exe"})
        if unknown:
            raise SetupError(f"{where}: unknown key {', '.join(unknown)} (a module has name, files, ctest and exe)")
        name = mod.get("name")
        if not isinstance(name, str) or not MODULE_NAME.fullmatch(name) or name in (".", ".."):
            raise SetupError(f"{where}: no name, or one that is not letters, digits, '_', '.' and '-': {name!r}")
        if name in names:
            raise SetupError(f"{where}: a duplicate name {name!r}")
        names.add(name)
        files = mod.get("files")
        if not isinstance(files, list) or not files or not all(isinstance(f, str) and f for f in files):
            raise SetupError(f"{where} ({name}): no files (a non-empty list of .c files)")
        rels = []
        for f in files:
            if not f.endswith(".c"):
                raise SetupError(f"{where} ({name}): only .c files are mutated: {f}")
            rel = rel_path(f)
            if not (REPO / rel).is_file():
                raise SetupError(f"{where} ({name}): no such file: {f}")
            rels.append(rel)
        selectors = {}
        for key in ("ctest", "exe"):
            if key in mod:
                v = mod[key]
                if not isinstance(v, list) or not v or not all(isinstance(x, str) and x for x in v):
                    raise SetupError(f"{where} ({name}): {key} is a non-empty list of strings")
                selectors[key] = list(v)
        if not selectors:
            raise SetupError(f"{where} ({name}): neither ctest nor exe names its tests")
        out.append({"name": name, "files": rels, "ctest": selectors.get("ctest"), "exe": selectors.get("exe")})
    return {"base": base, "modules": out}


def module_args(args: argparse.Namespace, mod: dict, sha: str, out: pathlib.Path) -> argparse.Namespace:
    """The run's namespace for one audit module: --changed-functions --base <sha> --sample N --raw, no gate."""
    return argparse.Namespace(
        files=list(mod["files"]), functions=None, changed_functions=True, changed_lines=False, lines=None, ops=None,
        base=sha, preset=args.preset, ctest=mod["ctest"], exe=mod["exe"], jobs=args.jobs, out=str(out / mod["name"]),
        classify=None, ids=None, extra=None, extra_only=False, game_dir=args.game_dir, no_game_dir=args.no_game_dir,
        no_build=args.no_build, min_rate=None, sample=args.sample, seed=None, raw=True, smoke=False,
        controls=args.controls, sanitizer_pass=not args.no_sanitizer_pass, audit=mod["name"])


def cmd_audit(args: argparse.Namespace) -> int:
    t_start = time.monotonic()
    if args.sample < 1:
        raise SetupError("--sample takes a number of mutants, 1 or more")
    if args.controls < 0:
        raise SetupError("--controls takes a number of control jobs, 0 or more")
    manifest = load_manifest(args.manifest)
    base = args.base or manifest["base"]
    if not base:
        raise SetupError("no base: the manifest names none and --base is not given")
    sha = resolve_base(base)
    out = pathlib.Path(args.out or REPO / "tmp" / "mutate" / "audit").resolve()
    check_out_dir(out)
    out.mkdir(parents=True, exist_ok=True)
    for name in ("summary.md", "summary.json"):
        (out / name).unlink(missing_ok=True)
    rows: list[dict] = []
    stopped = False
    for mod in manifest["modules"]:
        row = {"name": mod["name"], "files": mod["files"],
               "selectors": list(mod["ctest"] or []) + list(mod["exe"] or []), "out": str(out / mod["name"])}
        if stopped:
            rows.append(dict(row, outcome="not run", code=None, minutes=0.0))
            continue
        print(f"audit: module {mod['name']} ({len(rows) + 1} of {len(manifest['modules'])})", flush=True)
        t0 = time.monotonic()
        try:
            code, run = run_module(module_args(args, mod, sha, out))
            outcome = "ran"
            if run is not None and run.stop.is_set():
                stopped, outcome, code = True, "interrupted", max(code, 1)
        except NoMutant:
            code, outcome = 0, "no mutant"
        except SetupError as e:
            code, outcome = e.code, f"setup error (exit {e.code}): {e}"
        rows.append(dict(row, outcome=outcome, code=code, minutes=round((time.monotonic() - t0) / 60, 1)))
    code = max([r["code"] for r in rows if r["code"] is not None] + [1 if stopped else 0])
    minutes = round((time.monotonic() - t_start) / 60, 1)
    md, data = render_audit(args, base, sha, rows, minutes, code)
    (out / "summary.md").write_text(md, encoding="utf-8")
    (out / "summary.json").write_text(json.dumps(data, indent=1), encoding="utf-8")
    print(md)
    print(f"summary: {out / 'summary.md'}; {out / 'summary.json'}")
    if stopped:
        print("interrupted: the audit stopped at an interrupted module (exit 1)", file=sys.stderr)
    return code


def _module_results(row: dict) -> tuple[dict, list[dict]] | None:
    path = pathlib.Path(row["out"]) / "results.json"
    if row["outcome"] not in ("ran", "interrupted") or not path.is_file():
        return None
    data = json.loads(path.read_text(encoding="utf-8"))
    return data["meta"], data["mutants"]


def _sanitizer_cell(san: dict | None) -> str:
    if not san:
        return "off"
    if san.get("status") != "ran":
        return str(san.get("status", "?"))
    return (f"{len(san.get('killed', {}))} of {len(san.get('rerun', []))} killed ({san.get('with_report', 0)} with "
            f"a report), {len(san.get('timeout', []))} timed out; {san.get('machine_minutes', 0):g} min")


def _controls_cell(meta: dict) -> str:
    c = meta.get("controls") or {}
    n = c.get("requested", 0)
    if not n:
        return "none"
    green = sum(1 for r in c.get("results", []) if r.get("green"))
    return f"{green} of {n} green"


def render_audit(args: argparse.Namespace, base: str, sha: str, rows: list[dict], minutes: float,
                 code: int) -> tuple[str, dict]:
    """(summary.md, summary.json) of an audit from its modules' results.json files."""
    head = [f"**Mutation audit** (`tools/mutate.py audit`, operator set {OPERATOR_SET}; preset `{args.preset}`; base "
            f"`{base}` ({sha[:12]}); scope: per module, the functions of its files that touch a line changed against "
            f"the base, a seeded sample of {args.sample} of their mutants, raw kill rate, nothing classified; "
            f"sanitizer pass {'off' if args.no_sanitizer_pass else 'on'}; the rate decides no exit)",
            f"- Time: {minutes:g} machine minutes for the whole command (its modules and their sanitizer passes)",
            f"- Exit: {code}", "",
            "| Module | Outcome | Tests | Population | Sample (seed) | Killed (timeouts) | Survived | "
            "Build error / no-op / harness error | Raw rate | Sanitizer pass | Controls | Machine minutes |",
            "|---|---|---|---|---|---|---|---|---|---|---|---|"]
    modules, every_row, sections = [], [], []
    for row in rows:
        got = _module_results(row)
        tests = ", ".join(f"`{t}`" for t in row["selectors"])
        entry = {"name": row["name"], "files": row["files"], "selectors": row["selectors"], "outcome": row["outcome"],
                 "code": row["code"], "out": row["out"], "minutes": row["minutes"]}
        if got is None:
            note = row["outcome"] if row["outcome"] != "ran" else "ran (no results.json)"
            head.append(f"| {row['name']} | {note} | {tests} | — | — | — | — | — | — | — | — | {row['minutes']:g} |")
            sections += ["", f"## {row['name']}", "", f"- {note}"]
            modules.append(entry)
            continue
        meta, results = got
        every_row += [r for r in results if r["op"] in OPERATORS]
        s = summarize(results, {}, 0.0, raw=True)
        sample = meta.get("sample") or {}
        san = meta.get("sanitizer")
        entry.update(population=sample.get("population"), sample=sample.get("size"), seed=sample.get("seed"),
                     killed=s["killed"], timeout=s["timeout"], survived=s["survived"], build_error=s["build_error"],
                     no_op=s["no_op"], harness_error=s["harness_error"], counted=s["counted"],
                     rate=round(s["rate"], 1), controls=_controls_cell(meta), controls_green=controls_green(meta),
                     complete=meta.get("complete", True), sanitizer=san,
                     machine_minutes=meta.get("machine_minutes"))
        modules.append(entry)
        outcome = row["outcome"] if meta.get("complete", True) else f"{row['outcome']}, incomplete"
        head.append(f"| {row['name']} | {outcome} | {tests} | {sample.get('population', '?')} | "
                    f"{sample.get('size', '?')} ({sample.get('seed', '?')}) | {s['killed']} ({s['timeout']}) | "
                    f"{s['survived']} | {s['build_error']} / {s['no_op']} / {s['harness_error']} | {s['rate']:.1f} % | "
                    f"{_sanitizer_cell(san)} | {_controls_cell(meta)} | {row['minutes']:g} |")
        paste = (pathlib.Path(row["out"]) / "survivors.md")
        sections += ["", f"## {row['name']}", "", paste.read_text(encoding="utf-8").rstrip("\n") if paste.is_file()
                     else render(meta, results, {}, 0.0)[0].rstrip("\n")]
    weak = weakest_functions(every_row, limit=10)
    lines = head + ["", "### Weakest functions across the scope", ""]
    lines += [f"- `{fn}` ({f}: {n} survived, {rate:.0f} % killed)" for f, fn, n, rate in weak] or ["- none"]
    md = "\n".join(lines + sections) + "\n"
    data = {"tool": "tools/mutate.py audit", "operator_set": OPERATOR_SET, "preset": args.preset, "base": base,
            "base_sha": sha, "sample": args.sample, "sanitizer_pass": not args.no_sanitizer_pass,
            "machine_minutes": minutes, "exit": code, "modules": modules,
            "weakest": [{"file": f, "function": fn, "survived": n, "rate": round(rate, 1)} for f, fn, n, rate in weak]}
    return md, data


def cmd_report(args: argparse.Namespace) -> int:
    path = pathlib.Path(args.dir)
    if path.is_dir():
        path = path / "results.json"
    if not path.is_file():
        raise SetupError(f"no results: {path}")
    data = json.loads(path.read_text(encoding="utf-8"))
    classes = load_classes(args.classify)
    meta = data["meta"]  # the run's own rate and mode, unless the command line names others
    raw = meta["raw"] = bool(args.raw or meta.get("raw"))
    min_rate = args.min_rate if args.min_rate is not None else float(meta.get("min_rate", DEFAULT_MIN_RATE))
    paste, full = render(meta, data["mutants"], classes, min_rate)
    (path.parent / "survivors.md").write_text(paste, encoding="utf-8")
    (path.parent / "report.md").write_text(full, encoding="utf-8")
    print(paste)
    return exit_code(meta, summarize(data["mutants"], classes, min_rate, raw)["gate"])


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="tools/mutate.py", description=__doc__.split("\n\n")[0],
                                formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    sub = p.add_subparsers(dest="command", required=True)

    def scope_args(q: argparse.ArgumentParser) -> None:
        q.add_argument("--files", nargs="+", metavar="PATH", help="the .c files (default: changed against HEAD)")
        q.add_argument("--functions", metavar="NAME,...", help="only these functions")
        q.add_argument("--changed-functions", action="store_true", help="only functions touching a changed line")
        q.add_argument("--changed-lines", action="store_true", help="only mutants on a changed line")
        q.add_argument("--lines", metavar="A-B,...", help="only mutants starting on these lines")
        q.add_argument("--ops", metavar="OP,...", help="only these operators (the gate uses all)")
        q.add_argument("--base", default="HEAD", metavar="REV",
                       help="the revision changed files and lines are taken against (default HEAD; after a task "
                            "commit, <commit>^)")

    q = sub.add_parser("list", help="list the scope's mutants")
    scope_args(q)
    q.set_defaults(func=cmd_list)
    q = sub.add_parser("show", help="print one mutant's change")
    q.add_argument("id")
    scope_args(q)
    q.set_defaults(func=cmd_show)
    q = sub.add_parser("run", help="build and test the scope's mutants")
    scope_args(q)
    q.add_argument("--preset", default="msvc-debug", choices=("msvc-debug", "clang-cl-asan-ubsan", "msvc-release"))
    q.add_argument("--ctest", action="append", metavar="REGEX", help="CTest name regex (repeatable)")
    q.add_argument("--exe", action="append", metavar='"NAME [ARGS]"', help="a test executable of build/<P>/bin")
    q.add_argument("--jobs", type=int, default=4, help="parallel workers (default 4)")
    q.add_argument("--out", help="output folder (default tmp/mutate/<preset>)")
    q.add_argument("--classify", metavar="FILE", help="survivor classification")
    q.add_argument("--ids", metavar="ID,...", help="only these mutants (a recheck; not a gate run)")
    q.add_argument("--extra", metavar="FILE", help='ad-hoc mutants, a JSON list of {"name", "file", "old", "new"}: '
                   "run through the same harness, reported apart as notes, never in the rate")
    q.add_argument("--extra-only", action="store_true", help="run only the --extra mutants")
    q.add_argument("--game-dir", help="SJPORT_GAME_DIR (default: the variable, else SJ_decomp's sandbox)")
    q.add_argument("--no-game-dir", action="store_true", help="run without SJPORT_GAME_DIR")
    q.add_argument("--no-build", action="store_true", help="do not bring the preset's targets up to date")
    q.add_argument("--min-rate", type=float, default=None,
                   help="the gate's kill rate in percent (default 90; 70 with --smoke)")
    q.add_argument("--sample", type=int, metavar="N", help="run N of the scope's mutants, spread over its functions "
                   "in proportion to their mutant counts (all of them when N is not below their number)")
    q.add_argument("--seed", type=lambda s: int(s, 0), metavar="S",
                   help="the sample's seed (default: a hash of the scope's sorted mutant ids)")
    q.add_argument("--raw", action="store_true", help="gate on the raw kill rate, (killed + timeout) / (killed + "
                   "timeout + survived): no survivor needs a class, none is excluded as equivalent")
    q.add_argument("--smoke", action="store_true",
                   help="--sample 150 --raw --min-rate 70: a single run's sampled check with a rate")
    q.add_argument("--controls", type=int, default=DEFAULT_CONTROLS, metavar="N",
                   help="control jobs of the unmodified code spread over the queue, the first at its head (default "
                        "2; 0 for none); one that is not green makes the run exit 3")
    q.add_argument("--sanitizer-pass", action="store_true",
                   help=f"after a complete run with green controls, rerun its {', '.join(SANITIZER_OPS)} survivors "
                        f"under {SANITIZER_PRESET} into <out>/sanitizer, reported apart")
    q.set_defaults(func=cmd_run)
    q = sub.add_parser("audit", help="a scope's mutation audit: a manifest of module runs against one base, no gate")
    q.add_argument("manifest", help='a JSON file {"base": REV, "modules": [{"name", "files", "ctest" | "exe"}, ...]}')
    q.add_argument("--base", default=None, metavar="REV", help="the base commit (default: the manifest's)")
    q.add_argument("--preset", default=AUDIT_PRESET, choices=("msvc-debug", "clang-cl-asan-ubsan", "msvc-release"),
                   help=f"default {AUDIT_PRESET}")
    q.add_argument("--sample", type=int, default=AUDIT_SAMPLE, metavar="N",
                   help=f"mutants sampled per module (default {AUDIT_SAMPLE})")
    q.add_argument("--jobs", type=int, default=4, help="parallel workers per module (default 4)")
    q.add_argument("--controls", type=int, default=DEFAULT_CONTROLS, metavar="N",
                   help="control jobs per module (default 2; 0 for none)")
    q.add_argument("--out", help="output folder (default tmp/mutate/audit); each module goes to <out>/<name>")
    q.add_argument("--no-sanitizer-pass", action="store_true", help="run no sanitizer pass after the modules' runs")
    q.add_argument("--game-dir", help="SJPORT_GAME_DIR (default: the variable, else SJ_decomp's sandbox)")
    q.add_argument("--no-game-dir", action="store_true", help="run without SJPORT_GAME_DIR")
    q.add_argument("--no-build", action="store_true", help="do not bring the preset's targets up to date")
    q.set_defaults(func=cmd_audit)
    q = sub.add_parser("report", help="rebuild the report of a run with a classification")
    q.add_argument("dir", help="the run's --out folder or its results.json")
    q.add_argument("--classify", metavar="FILE")
    q.add_argument("--min-rate", type=float, default=None, help="default: the run's own, else 90")
    q.add_argument("--raw", action="store_true", help="render with the raw rate (default: as the run was made)")
    q.set_defaults(func=cmd_report)
    return p


def main(argv: Sequence[str] | None = None) -> int:
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    args = build_parser().parse_args(argv)
    try:
        return args.func(args)
    except SetupError as e:
        print(f"mutate: {e}", file=sys.stderr)
        return e.code


if __name__ == "__main__":
    sys.exit(main())
