# [ai-tooling #85] [ai-tooling #86] [ai-tooling #110] [ai-tooling #112] [ai-tooling #384]
"""Unit tests for tools/mutate.py, the shared mutation tool (documents/process/TESTING.md §Mutation testing).

The module is loaded from $MUTATE_UNDER_TEST (default tools/mutate.py). Three tiers: pure checks of the
lexer, the structure, every operator, the ids, the scope, --base, the silent-stub and fatal-argument
exclusions, the sample, the classification, the raw gate, the report and its time lines, the command
rewriting, the time limit and its B, the controls, the stop at a first failing case, the harness-error
paths (a worker whose compiler, linker and tests are faked), the sanitizer pass and the audit (their runs
faked), which need nothing; stream_proc on real child processes of this Python; and a
clang tier, which compiles every mutant of a sample program, runs the loop mutants to check what they do and
proves the hook's unbuffered stdout. Without clang on PATH that tier skips with a message. Building mutants
of the port itself needs the presets' trees and is covered by a run of the tool (TESTING.md).
"""
from __future__ import annotations

import argparse
import collections
import contextlib
import importlib.util
import io
import json
import os
import pathlib
import queue
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import types
import unittest
from unittest import mock

REPO = pathlib.Path(__file__).resolve().parents[2]
UNDER_TEST = pathlib.Path(os.environ.get("MUTATE_UNDER_TEST") or REPO / "tools" / "mutate.py")


def load():
    spec = importlib.util.spec_from_file_location("mutate_under_test", UNDER_TEST)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


M = load()

SAMPLE = r"""#include <stdio.h>
#define FLAG_A 0x04
#define LIMIT (3 + 1)

typedef struct node {
    int v;
    unsigned flags;
    struct node *next;
} node;

static const int table[4] = {1, 2, 3, 4};

// Walks a list.
static int walk(const node *list)
{
    int seen = 0;
    for (; list != NULL; list = list->next) {
        printf("%d ", list->v);
        seen++;
    }
    return seen;
}

static void chars(const char *p)
{
    while (*p != '\0') {
        putchar(*p);
        p++;
    }
}

static void counted(void)
{
    for (int i = 0; i < 4; i++) {
        printf("%d ", i);
    }
}

static void freeing(node *list)
{
    while (list != NULL) {
        node *next = list->next;
        printf("%d ", list->v);
        list = next;
    }
}

static int pick(int item, const int *marks, int w, int x)
{
    int color = 1;
    char digits[LIMIT + 1];
    digits[0] = '\0';
    if (item >= 0 && marks[item] != 0) {
        color = 2;
    } else if (item < -1 || item == 7) {
        color = 3;
    }
    int right = x + w;
    int r2[2] = {x + w, x - 1};
    (void)r2;
    (void)digits;
    return color + (item > 2 ? right : table[item & 3]);
}

static unsigned flags(node *n)
{
    n->flags |= FLAG_A;
    n->flags &= 0xFFFEu;
    unsigned low = n->flags & 0xFF;
    do {
        low = low >> 1;
    } while (low > 8);
    switch (low) {
    case 1:
        low = low ^ 2;
        break;
    default:
        break;
    }
    return low;
}

int main(void)
{
    node c = {3, 0, NULL};
    node b = {2, 0, &c};
    node a = {1, 0, &b};
    int marks[4] = {1, 0, 1, 0};
    walk(&a);
    printf("|");
    chars("abc");
    printf("|");
    counted();
    printf("|");
    freeing(&a);
    printf("|%d %u\n", pick(0, marks, 3, 4), flags(&a));
    return 0;
}
"""


def sample(text: str = SAMPLE):
    return M.Source(text, "src/sample.c")


def mutants(text: str = SAMPLE):
    return M.enumerate_mutants(sample(text))


def by(ms, op, function=None):
    return [m for m in ms if m.op == op and (function is None or m.function == function)]


def changed(m, text: str = SAMPLE) -> str:
    """The mutated text of the lines the mutant touches."""
    out = m.apply(text).splitlines()
    return "\n".join(out[m.line - 1:m.end_line + 2])


class LexerAndStructure(unittest.TestCase):
    def test_lex_skips_comments_strings_and_directives(self):
        toks = M.lex('#define X 1 // c\nint a = 2; /* x > y */ char *s = "a > b"; // z < 3\n')
        texts = [t.text for t in toks]
        self.assertTrue(texts)
        self.assertEqual(["int", "a", "=", "2", ";", "char", "*", "s", "=", '"a > b"', ";"], texts)
        self.assertEqual("str", toks[9].kind)

    def test_lex_operators_longest_match(self):
        texts = [t.text for t in M.lex("a>>=b; c->d; e<=f; g>>h; i&&j; k|=l; m--;")]
        for op in (">>=", "->", "<=", ">>", "&&", "|=", "--"):
            self.assertIn(op, texts)

    def test_directive_continuation_lines_are_one_directive(self):
        toks = M.lex("#define F(x) \\\n    ((x) > 1)\nint y;\n")
        self.assertEqual(["int", "y", ";"], [t.text for t in toks])

    def test_unbalanced_brackets_are_a_setup_error(self):
        with self.assertRaises(M.SetupError):
            M.Source("int f(void) { return (1; }\n", "x.c")

    def test_functions_found_and_not_initializers_or_structs(self):
        src = sample()
        names = [f.name for f in src.functions]
        self.assertEqual(["walk", "chars", "counted", "freeing", "pick", "flags", "main"], names)

    def test_statement_kinds(self):
        src = sample()
        fn = next(f for f in src.functions if f.name == "flags")
        kinds = [st.kind for st in src.walk(fn.body)]
        for kind in ("block", "expr", "decl", "do", "switch", "label", "break", "return"):
            self.assertIn(kind, kinds)

    def test_declarations_and_expressions_told_apart(self):
        src = M.Source("void f(int x) { node *p = 0; T y; x = 1; g(x); a * b; }\n", "x.c")
        kinds = [st.kind for st in src.walk(src.functions[0].body)][1:]
        self.assertEqual(["decl", "decl", "expr", "expr", "decl"], kinds)


class Operators(unittest.TestCase):
    def setUp(self):
        self.ms = mutants()
        self.assertGreater(len(self.ms), 50)

    def test_every_operator_appears(self):
        ops = {m.op for m in self.ms}
        self.assertEqual(set(M.OPERATORS), ops)

    def test_mutants_only_inside_function_bodies(self):
        src = sample()
        spans = [(src.toks[f.open].start, src.toks[f.close].end) for f in src.functions]
        for m in self.ms:
            for s, e, _ in m.edits:
                self.assertTrue(any(a <= s and e <= b for a, b in spans), m)
        # Not the table's initializer, not the directives.
        self.assertFalse([m for m in self.ms if m.line in (2, 3, 11)])

    def test_lines_never_move(self):
        for m in self.ms:
            self.assertEqual(SAMPLE.count("\n"), m.apply(SAMPLE).count("\n"), m)

    def test_cmp_and_eq_both_ways(self):
        cmp_ = {(m.before, m.after) for m in by(self.ms, "CMP", "pick")}
        self.assertIn(("if (item >= 0 && marks[item] != 0) {", "if (item > 0 && marks[item] != 0) {"), cmp_)
        self.assertIn(("} else if (item < -1 || item == 7) {", "} else if (item <= -1 || item == 7) {"), cmp_)
        afters = [m.after for m in by(self.ms, "CMP", "pick")]
        self.assertIn("return color + (item >= 2 ? right : table[item & 3]);", afters)
        eq = [m.after for m in by(self.ms, "EQ", "pick")]
        self.assertIn("if (item >= 0 && marks[item] == 0) {", eq)
        self.assertIn("} else if (item < -1 || item != 7) {", eq)

    def test_const_plus_and_minus_one_but_not_array_sizes(self):
        afters = [m.after for m in by(self.ms, "CONST", "pick")]
        self.assertIn("if (item >= 1 && marks[item] != 0) {", afters)
        self.assertIn("if (item >= (-1) && marks[item] != 0) {", afters)
        self.assertFalse([a for a in afters if a.startswith("char digits[")])
        hexes = [m.after for m in by(self.ms, "CONST", "flags")]
        self.assertIn("n->flags &= 0xFFFFu;", hexes)
        self.assertIn("n->flags &= 0xFFFDu;", hexes)

    def test_format_int(self):
        self.assertEqual("0x41", M._format_int("0x40", 1))
        self.assertEqual("0x0FU", M._format_int("0x10U", -1))
        self.assertEqual("(-1)", M._format_int("0", -1))
        self.assertEqual("8", M._format_int("7", 1))
        self.assertEqual("010", M._format_int("07", 1))
        self.assertIsNone(M._format_int("1.5", 1))

    def test_off_on_index_and_sums_without_constant(self):
        afters = [m.after for m in by(self.ms, "OFF", "pick")]
        self.assertIn("if (item >= 0 && marks[(item) + 1] != 0) {", afters)
        self.assertIn("if (item >= 0 && marks[(item) - 1] != 0) {", afters)
        self.assertIn("int right = (x + w) + 1;", afters)
        self.assertIn("int r2[2] = {(x + w) - 1, x - 1};", afters)
        # x - 1 has a constant term: CONST's, not OFF's; digits[0] likewise.
        self.assertFalse([a for a in afters if "(x - 1)" in a or "digits[(0)" in a])

    def test_neg_whole_conditions_and_chain_operands(self):
        afters = [m.after for m in by(self.ms, "NEG", "pick")]
        self.assertIn("if (!(item >= 0 && marks[item] != 0)) {", afters)
        self.assertIn("if (!(item >= 0) && marks[item] != 0) {", afters)
        self.assertIn("if (item >= 0 && !(marks[item] != 0)) {", afters)
        self.assertIn("return color + (!(item > 2) ? right : table[item & 3]);", afters)

    def test_drop_each_operand(self):
        afters = [m.after for m in by(self.ms, "DROP", "pick")]
        self.assertIn("if (marks[item] != 0) {", afters)
        self.assertIn("if (item >= 0) {", afters)
        self.assertIn("} else if (item == 7) {", afters)
        self.assertIn("} else if (item < -1) {", afters)

    def test_del_calls_and_assignments_not_declarations(self):
        befores = [m.before for m in by(self.ms, "DEL")]
        self.assertIn('printf("%d ", list->v);', befores)
        self.assertIn("seen++;", befores)
        self.assertIn("color = 2;", befores)
        self.assertFalse([b for b in befores if b.startswith(("int ", "node ", "unsigned ", "(void)"))])
        for m in by(self.ms, "DEL"):
            self.assertEqual("(void)0;", m.after)

    def test_store_and_mask(self):
        stores = [m.after for m in by(self.ms, "STORE")]
        self.assertEqual(["n->flags = FLAG_A;", "n->flags = 0xFFFEu;"], stores)
        masks = [m.after for m in by(self.ms, "MASK")]
        self.assertIn("n->flags |= (~(FLAG_A));", masks)
        self.assertIn("n->flags |= ((FLAG_A) << 1);", masks)
        self.assertIn("unsigned low = n->flags & ((0xFF) << 1);", masks)
        self.assertIn("low = low ^ (~(2));", masks)
        # The address-of & is no mask; a variable operand is none either.
        self.assertFalse([m for m in by(self.ms, "MASK", "main")])

    def test_loop_operators_per_loop_shape(self):
        for fn in ("walk", "chars", "counted", "freeing"):
            ops = sorted(m.op for m in self.ms if m.function == fn and m.op.startswith("LOOP"))
            self.assertEqual(["LOOP1", "LOOPE", "LOOPS"], ops, fn)
        # The do loop's condition reads low, and its last statement advances low.
        ops = sorted(m.op for m in self.ms if m.function == "flags" and m.op.startswith("LOOP"))
        self.assertEqual(["LOOP1", "LOOPE", "LOOPS"], ops)

    def test_loope_lookahead_texts(self):
        texts = {m.function: m.apply(SAMPLE) for m in by(self.ms, "LOOPE")}
        self.assertIn("if (!(((list->next)) != NULL)) { break; }", texts["walk"])
        self.assertIn("if (!(*(p + 1) != '\\0')) { break; }", texts["chars"])
        self.assertIn("if (!((i + 1) < 4)) { break; }", texts["counted"])
        self.assertIn("node *next = list->next;if (!(((next)) != NULL)) { break; }", texts["freeing"])

    def test_no_loope_for_impure_or_missing_conditions(self):
        text = ("int f(int *p) { int n = 0; while (g(p) == 0) { p++; } for (;;) { n++; if (n > 3) break; } "
                "return n; }\n")
        ms = M.enumerate_mutants(M.Source(text, "x.c"))
        self.assertEqual([], by(ms, "LOOPE"))
        self.assertEqual(2, len(by(ms, "LOOP1")))
        self.assertEqual(2, len(by(ms, "LOOPS")))

    def test_ops_filter(self):
        ms = M.enumerate_mutants(sample(), {"CMP"})
        self.assertTrue(ms)
        self.assertEqual({"CMP"}, {m.op for m in ms})


class Ids(unittest.TestCase):
    def test_ids_are_well_formed_unique_and_deterministic(self):
        a, b = mutants(), mutants()
        self.assertTrue(a)
        self.assertEqual([m.id for m in a], [m.id for m in b])
        self.assertEqual(len(a), len({m.id for m in a}))
        for m in a:
            self.assertRegex(m.id, r"^[A-Z0-9]+-[0-9a-f]{8}$")
            self.assertTrue(M.ID_RE.fullmatch(m.id), m.id)

    def test_ids_survive_edits_elsewhere(self):
        before = {m.id: (m.function, m.before, m.after) for m in mutants()}
        moved = SAMPLE.replace("// Walks a list.\n", "// Walks a list.\n\nstatic int extra(int q)\n{\n    return q > 1;\n}\n\n")
        after = {m.id: (m.function, m.before, m.after) for m in mutants(moved)}
        self.assertTrue(before)
        for i, v in before.items():
            self.assertEqual(v, after.get(i), i)
        self.assertTrue(any(v[0] == "extra" for v in after.values()))

    def test_same_change_twice_in_a_function_gets_two_ids(self):
        text = "int f(int a) { if (a > 1) { a++; } if (a > 1) { a++; } return a; }\n"
        ms = by(M.enumerate_mutants(M.Source(text, "x.c")), "CMP")
        self.assertEqual(2, len(ms))
        self.assertNotEqual(ms[0].id, ms[1].id)


class Scope(unittest.TestCase):
    def test_parse_hunks(self):
        diff = "@@ -10,0 +11,2 @@\n+a\n+b\n@@ -20 +22 @@\n-x\n+y\n@@ -30,3 +33,0 @@\n"
        self.assertEqual({11, 12, 22, 33, 34}, M.parse_hunks(diff))

    def test_select_by_function_and_lines(self):
        src = sample()
        ms = M.select({"src/sample.c": src}, M.Scope(["src/sample.c"], functions={"pick"}))
        self.assertTrue(ms)
        self.assertEqual({"pick"}, {m.function for m in ms})
        line = next(m.line for m in ms if m.op == "DROP")
        ms2 = M.select({"src/sample.c": src}, M.Scope(["src/sample.c"], lines=[(line, line)]))
        self.assertTrue(ms2)
        self.assertEqual({line}, {m.line for m in ms2})


class Classification(unittest.TestCase):
    def test_both_line_forms(self):
        text = ("# comment CMP-0123abcd equivalent no\n"
                "CMP-0123abcd equivalent scroll is never negative\n"
                "  - `DEL-89abcdef` [no-seam: no public seam for file_close] src/x.c:3 f: `a` → `b`\n"
                "- `OFF-00112233` [unclassified] src/x.c:4 f: `a` → `b`\n"
                "NEG-44556677 blocking this is not a class\n"
                "- `LOOP1-8899aabb` [accepted] src/x.c:5 f: `a` → `b`\n")
        got = M.parse_classification(text)
        self.assertEqual({"CMP-0123abcd": ("equivalent", "scroll is never negative"),
                          "DEL-89abcdef": ("no-seam", "no public seam for file_close"),
                          "LOOP1-8899aabb": ("accepted", "")}, got)

    def _results(self):
        rows = []
        for i, status in enumerate(["killed"] * 17 + ["timeout", "survived", "survived", "build-error", "no-op"]):
            rows.append({"id": f"CMP-{i:08x}", "op": "CMP", "file": "src/x.c", "line": i + 1, "function": "f",
                         "before": "a >= 0", "after": "a > 0", "status": status, "killed_by": "", "detail": ""})
        return rows

    def test_rate_excludes_equivalent_build_errors_and_no_ops(self):
        rows = self._results()
        s = M.summarize(rows, {}, 90.0)
        self.assertEqual((22, 18, 1, 2, 1, 1), (s["total"], s["killed"], s["timeout"], s["survived"],
                                                  s["build_error"], s["no_op"]))
        self.assertAlmostEqual(90.0, s["rate"])
        self.assertFalse(s["gate"])  # two survivors unclassified
        classes = {"CMP-00000012": ("equivalent", "x"), "CMP-00000013": ("accepted", "y")}
        s = M.summarize(rows, classes, 90.0)
        self.assertAlmostEqual(100.0 * 18 / 19, s["rate"])
        self.assertTrue(s["gate"])
        self.assertFalse(M.summarize(rows, {"CMP-00000012": ("no-seam", "x"), "CMP-00000013": ("accepted", "y")},
                                     95.0)["gate"])

    def test_paste_block_round_trips(self):
        rows = self._results()
        classes = {"CMP-00000012": ("equivalent", "same value"), "CMP-00000013": ("no-seam", "no seam")}
        meta = {"preset": "msvc-debug", "selectors": ["gui\\."], "files": ["src/x.c"]}
        paste, full = M.render(meta, rows, classes, 90.0)
        self.assertIn("Kill rate 94.7 % (18 of 19 counted)", paste)
        self.assertIn("[equivalent: same value]", paste)
        self.assertEqual(classes, M.parse_classification(paste))
        self.assertIn("## By operator", full)
        self.assertIn("## Build errors (excluded)", full)


class AdHoc(unittest.TestCase):
    def write(self, tmp, data):
        path = pathlib.Path(tmp) / "extra.json"
        path.write_text(__import__("json").dumps(data), encoding="utf-8")
        return str(path)

    def test_extras_load_and_stay_out_of_the_rate(self):
        rel = "tools/tests/test_mutate_sample.c"
        sources = {rel: M.Source(SAMPLE, rel)}
        with tempfile.TemporaryDirectory() as tmp:
            path = self.write(tmp, [{"name": "k01", "file": rel, "old": "color = 2;", "new": "color = 3;"}])
            got = M.load_extras(path, sources)
        self.assertEqual(1, len(got))
        m = got[0]
        self.assertEqual(("ADHOC-k01", "ADHOC", "pick"), (m.id, m.op, m.function))
        self.assertIn("color = 3;", m.apply(SAMPLE))
        self.assertIsNone(M.ID_RE.search(m.id))  # never classified
        rows = [{"id": m.id, "op": "ADHOC", "file": rel, "line": m.line, "function": "pick", "before": m.before,
                 "after": m.after, "status": "survived", "killed_by": "", "detail": ""},
                {"id": "CMP-00000001", "op": "CMP", "file": rel, "line": 1, "function": "f", "before": "a",
                 "after": "b", "status": "killed", "killed_by": "t", "detail": ""}]
        s = M.summarize(rows, {}, 90.0)
        self.assertEqual((1, 1, 0, 100.0, True), (s["total"], s["killed"], s["survived"], s["rate"], s["gate"]))
        paste, _ = M.render({}, rows, {}, 90.0)
        self.assertIn("Ad-hoc mutants (notes, outside the gate and the rate):", paste)
        self.assertIn("`ADHOC-k01` survived", paste)

    def test_extras_must_match_once_and_be_well_formed(self):
        rel = "tools/tests/test_mutate_sample.c"
        sources = {rel: M.Source(SAMPLE, rel)}
        bad = [
            [{"name": "a", "file": rel, "old": "printf", "new": "puts"}],  # many times
            [{"name": "a", "file": rel, "old": "no such text", "new": "x"}],  # absent
            [{"name": "a b", "file": rel, "old": "color = 2;", "new": "x"}],  # bad name
            [{"name": "a", "file": rel, "old": "color = 2;", "new": "x"}, {"name": "a", "file": rel,
                                                                          "old": "color = 3;", "new": "y"}],
            {"name": "a"},
        ]
        with tempfile.TemporaryDirectory() as tmp:
            for data in bad:
                with self.assertRaises(M.SetupError, msg=data):
                    M.load_extras(self.write(tmp, data), sources)


class Commands(unittest.TestCase):
    MSVC = ('"C:\\VS\\cl.exe"  /nologo -DFMT=\\"C:/b/tests/scratch/fmt\\" -DSJPORT_TEST_SCRATCH=\\"C:/b/tests/'
            'scratch/gui_btn\\" -IC:\\b\\inc /Od -MDd -Zi /W4 /WX /utf-8 /showIncludes /Fotests\\x.c.obj '
            '/Fdtests\\x.pdb /FS -c C:\\src\\x.c')
    CLANG = ('"C:\\LLVM\\clang-cl.exe"  /nologo -IC:\\b\\inc /Od -MD -Zi /W4 /WX -fsanitize=address '
             '-clang:-MD -clang:-MTsrc\\x.c.obj -clang:-MFsrc\\x.c.obj.d /Fosrc\\x.c.obj /Fdsrc\\x.pdb -c -- C:\\src\\x.c')

    def test_win_split(self):
        toks = M.win_split(self.MSVC)
        self.assertEqual("C:\\VS\\cl.exe", toks[0])
        self.assertIn('-DSJPORT_TEST_SCRATCH="C:/b/tests/scratch/gui_btn"', toks)
        self.assertEqual(['a b', 'c"d', 'e\\\\f'], M.win_split('"a b" c\\"d e\\\\f'))

    def test_rewrite_compile_msvc(self):
        toks = M.rewrite_compile(M.win_split(self.MSVC), "C:\\src\\x.c", "C:\\w\\x.c", "C:\\w\\x.obj", "C:\\b",
                                 include="C:\\src", scratch=("C:/b/tests/scratch", "C:/w/scratch"))
        for gone in ("/showIncludes", "-Zi", "/FS", "/Fotests\\x.c.obj", "/Fdtests\\x.pdb"):
            self.assertNotIn(gone, toks)
        self.assertEqual("C:\\w\\x.c", toks[-1])
        tail = toks[toks.index("/WX"):]
        self.assertEqual(["/Brepro", "/WX-", "-IC:\\src", "/FoC:\\w\\x.obj", "C:\\w\\x.c"], tail[-5:])
        self.assertIn('-DSJPORT_TEST_SCRATCH="C:/w/scratch/gui_btn"', toks)
        self.assertIn('-DFMT="C:/b/tests/scratch/fmt"', toks)  # only the test's own scratch moves

    def test_rewrite_compile_clang_cl_keeps_options_before_the_separator(self):
        toks = M.rewrite_compile(M.win_split(self.CLANG), "C:\\src\\x.c", "C:\\w\\x.c", "C:\\w\\x.obj", "C:\\b")
        self.assertFalse([t for t in toks if t.startswith(("-clang:-M", "/Fd", "/Fosrc"))])
        sep = toks.index("--")
        self.assertEqual(["/Brepro", "/WX-", "/FoC:\\w\\x.obj"], toks[sep - 3:sep])
        self.assertEqual(["--", "C:\\w\\x.c"], toks[sep:])
        self.assertIn("-fsanitize=address", toks)

    # [ai-tooling #384] SJPORT_TEST_PROGRAM, placed after FMT and SJPORT_TEST_SCRATCH
    def program_cmd(self, define, other=""):
        return self.MSVC.replace(" -IC:", f" {other}-DSJPORT_TEST_PROGRAM=\\\"{define}\\\" -IC:")

    def rewrite(self, cmd, **kw):
        return M.rewrite_compile(M.win_split(cmd), "C:\\src\\x.c", "C:\\w\\x.c", "C:\\w\\x.obj", "C:\\b", **kw)

    def test_rewrite_compile_moves_the_program_path(self):  # C-1, C-2
        toks = self.rewrite(self.program_cmd("C:/b/bin/test_x.exe", "-DOTHER=\\\"C:/b/bin/y.exe\\\" "),
                            program=("C:/b/bin", "C:/w/bin"))
        self.assertIn('-DSJPORT_TEST_PROGRAM="C:/w/bin/test_x.exe"', toks)
        self.assertIn('-DOTHER="C:/b/bin/y.exe"', toks)

    def test_rewrite_compile_program_folder_boundary(self):  # C-3
        toks = self.rewrite(self.program_cmd("C:/b/bin2/test_x.exe"), program=("C:/b/bin", "C:/w/bin"))
        self.assertIn('-DSJPORT_TEST_PROGRAM="C:/b/bin2/test_x.exe"', toks)

    def test_rewrite_compile_program_spelling(self):  # C-4
        toks = self.rewrite(self.program_cmd("C:/b/bin/test_x.exe"), program=("c:/B/BIN", "C:\\w\\bin"))
        self.assertIn('-DSJPORT_TEST_PROGRAM="C:/w/bin/test_x.exe"', toks)

    def test_rewrite_compile_without_program_pair(self):  # C-5
        cmd = self.program_cmd("C:/b/bin/test_x.exe")
        self.assertIn('-DSJPORT_TEST_PROGRAM="C:/b/bin/test_x.exe"', self.rewrite(cmd))
        toks = self.rewrite(cmd, scratch=("C:/b/tests/scratch", "C:/w/scratch"))
        self.assertIn('-DSJPORT_TEST_PROGRAM="C:/b/bin/test_x.exe"', toks)
        self.assertIn('-DSJPORT_TEST_SCRATCH="C:/w/scratch/gui_btn"', toks)

    def test_bakes_test_paths(self):  # P-1
        self.assertEqual([True, True, True, False],
                         [M.bakes_test_paths(c) for c in ("cl -DSJPORT_TEST_PROGRAM=x", "cl -DSJPORT_TEST_SCRATCH=x",
                                                          "cl -DSJPORT_TEST_SCRATCH=x -DSJPORT_TEST_PROGRAM=y", "cl -DFMT=x")])

    def test_rewrite_compile_needs_the_source(self):
        with self.assertRaises(M.SetupError):
            M.rewrite_compile(M.win_split(self.MSVC), "C:\\src\\y.c", "a", "b", "C:\\b")

    NINJA = ('C:\\WINDOWS\\system32\\cmd.exe /C "cd . && "C:\\CMake\\bin\\cmake.exe" -E vs_link_exe --intdir=t '
             '--rc="C:\\K\\rc.exe" --mt="C:\\K\\mt.exe" --manifests  -- "C:\\VS\\link.exe" /nologo t\\a.c.obj  '
             '/out:bin\\a.exe /implib:t\\a.lib /pdb:bin\\a.pdb /version:0.0 /machine:x64 /debug /INCREMENTAL '
             '/subsystem:console /OPT:NOICF  src\\gui\\gui.lib  src\\x\\x.lib  kernel32.lib && cd ."')

    def test_link_tokens_and_rewrite(self):
        toks = M.link_tokens(self.NINJA)
        self.assertEqual("C:\\VS\\link.exe", toks[0])
        self.assertEqual(["t\\a.c.obj", "src\\gui\\gui.lib", "src\\x\\x.lib", "kernel32.lib"], M.link_inputs(toks))
        out = M.rewrite_link(toks, "C:\\w\\bin\\a.exe", {M.norm("t\\a.c.obj", "C:\\b"): "C:\\w\\a.obj"},
                             ["C:\\w\\m.obj", "C:\\w\\nodialog.obj"], "C:\\b")
        for gone in ("/debug", "/pdb:bin\\a.pdb", "/INCREMENTAL", "/out:bin\\a.exe", "t\\a.c.obj"):
            self.assertNotIn(gone, out)
        self.assertIn("/INCREMENTAL:NO", out)
        self.assertIn("/out:C:\\w\\bin\\a.exe", out)
        self.assertIn("/implib:C:\\w\\bin\\a.lib", out)
        tail = out[out.index("C:\\w\\m.obj"):]
        self.assertEqual(["C:\\w\\m.obj", "C:\\w\\nodialog.obj", "C:\\w\\a.obj", "src\\gui\\gui.lib"], tail[:4])
        dropped = M.rewrite_link(toks, "C:\\w\\p.exe", {}, ["C:\\w\\p.obj"], "C:\\b", drop_objects=True)
        self.assertNotIn("t\\a.c.obj", dropped)
        self.assertIn("src\\x\\x.lib", dropped)

    def test_test_outcomes_follow_ctest(self):
        spec = M.TestSpec("t", [], ".", {}, 30.0, {})
        self.assertEqual("pass", spec.outcome(0, "", False))
        self.assertEqual("fail", spec.outcome(1, "", False))
        self.assertEqual("fail", spec.outcome(None, "", False))
        self.assertEqual("timeout", spec.outcome(0, "", True))
        self.assertEqual("pass", M.TestSpec("t", [], ".", {}, 30.0, {"WILL_FAIL": True}).outcome(1, "", False))
        self.assertEqual("skip", M.TestSpec("t", [], ".", {}, 30.0, {"SKIP_REGULAR_EXPRESSION": ["SKIPPED:"]})
                         .outcome(0, "x SKIPPED: y", False))
        rx = M.TestSpec("t", [], ".", {}, 30.0, {"PASS_REGULAR_EXPRESSION": ["ok \\d"], "FAIL_REGULAR_EXPRESSION": "bad"})
        self.assertEqual("pass", rx.outcome(3, "ok 1", False))
        self.assertEqual("fail", rx.outcome(0, "no", False))
        self.assertEqual("fail", rx.outcome(0, "ok 1 bad", False))

    def test_out_folder_must_stay_out_of_the_tracked_tree(self):
        for bad in (M.REPO, M.REPO / "src" / "m", M.REPO / "build" / "m"):
            run = M.Run(argparse.Namespace(preset="msvc-debug", out=str(bad)), [], {})
            with self.assertRaises(M.SetupError):
                run.check_out()
        with tempfile.TemporaryDirectory() as tmp:
            run = M.Run(argparse.Namespace(preset="msvc-debug", out=str(pathlib.Path(tmp) / "m")), [], {})
            run.check_out()
            self.assertTrue((pathlib.Path(tmp) / "m").is_dir())

    def test_hook_source(self):
        text = M.HOOK_SOURCE.read_text(encoding="utf-8")
        self.assertTrue(text)
        for needle in ('".CRT$XIU"', "__attribute__((used))", "SetErrorMode", "_set_abort_behavior",
                       "_CALL_REPORTFAULT", "_CrtSetReportMode(_CRT_ASSERT", "_set_error_mode(_OUT_TO_STDERR)"):
            self.assertIn(needle, text)
        self.assertRegex(text, r"#if defined\(__clang__\)\s*__attribute__\(\(used\)\)\s*#endif")
        # HK-1 [ai-tooling #110]: stdout unbuffered inside the hook itself.
        body = re.search(r"static int __cdecl mutate_nodialog\(void\)\s*\{(.*?)\n\}", text, re.S)
        self.assertIsNotNone(body)
        self.assertIn("setvbuf(stdout, NULL, _IONBF, 0);", body.group(1))


def fake_mutants(counts, file="src/x.c"):
    """counts[function] mutants per function, in file order, with distinct ids."""
    out = []
    for function, n in counts.items():
        for _ in range(n):
            k = len(out)
            out.append(M.Mutant(f"CMP-{k:08x}", "CMP", file, function, k + 1, k + 1, "a >= 0", "a > 0", ()))
    return out


def rows_of(statuses):
    return [{"id": f"CMP-{i:08x}", "op": "CMP", "file": "src/x.c", "line": i + 1, "function": "f",
             "before": "a >= 0", "after": "a > 0", "status": status, "killed_by": "", "detail": ""}
            for i, status in enumerate(statuses)]


class Sampling(unittest.TestCase):
    COUNTS = {"big": 60, "mid": 30, "small": 9, "one": 1}

    def test_the_same_ids_give_the_same_sample(self):
        ms = fake_mutants(self.COUNTS)
        a, seed_a = M.sample_mutants(ms, 20)
        b, seed_b = M.sample_mutants(list(reversed(ms)), 20)  # the seed and the choice come from the ids alone
        self.assertEqual(20, len(a))
        self.assertEqual((M.sample_seed(ms), seed_a), (seed_a, seed_b))
        self.assertEqual({m.id for m in a}, {m.id for m in b})
        self.assertEqual([m.id for m in ms if m.id in {x.id for x in a}], [m.id for m in a])  # their own order
        real, again = M.sample_mutants(mutants(), 12), M.sample_mutants(mutants(), 12)  # the same source twice
        self.assertEqual(12, len(real[0]))
        self.assertEqual(([m.id for m in real[0]], real[1]), ([m.id for m in again[0]], again[1]))

    def test_other_ids_give_another_default_seed(self):
        self.assertNotEqual(M.sample_seed(fake_mutants({"f": 5})), M.sample_seed(fake_mutants({"f": 6})))

    def test_seed_overrides_the_default_and_changes_the_choice(self):
        ms = fake_mutants(self.COUNTS)
        a, seed = M.sample_mutants(ms, 20, seed=1)
        self.assertEqual(1, seed)
        self.assertEqual([m.id for m in a], [m.id for m in M.sample_mutants(ms, 20, seed=1)[0]])
        b, _ = M.sample_mutants(ms, 20, seed=2)
        self.assertNotEqual([m.id for m in a], [m.id for m in b])
        self.assertEqual(20, len(b))

    def test_spread_over_the_functions_in_proportion_with_one_from_each(self):
        got, _ = M.sample_mutants(fake_mutants(self.COUNTS), 20)
        # One each, then the other 16 in proportion to the remaining 59, 29, 8 and 0 of 96.
        self.assertEqual({"big": 11, "mid": 6, "small": 2, "one": 1}, dict(collections.Counter(m.function for m in got)))

    def test_functions_of_the_same_name_in_two_files_are_two_strata(self):
        ms = fake_mutants({"f": 10}, "src/a.c") + [
            M.Mutant(f"EQ-{k:08x}", "EQ", "src/b.c", "f", k + 1, k + 1, "a", "b", ()) for k in range(10)]
        got, _ = M.sample_mutants(ms, 4)
        self.assertEqual({"src/a.c": 2, "src/b.c": 2}, dict(collections.Counter(m.file for m in got)))

    def test_fewer_than_the_functions_takes_one_from_each_of_the_largest(self):
        got, _ = M.sample_mutants(fake_mutants(self.COUNTS), 2)
        self.assertEqual(["big", "mid"], sorted(m.function for m in got))

    def test_every_size_is_exact_and_no_function_is_overdrawn(self):
        counts = {"a": 7, "b": 3, "c": 1, "d": 1, "e": 2}
        ms = fake_mutants(counts)
        for n in range(1, len(ms)):
            got, _ = M.sample_mutants(ms, n, seed=7)
            per = collections.Counter(m.function for m in got)
            self.assertEqual((n, n), (len(got), len({m.id for m in got})), n)
            self.assertTrue(all(per[f] <= counts[f] for f in per), n)
            if n >= len(counts):
                self.assertEqual(set(counts), set(per), n)

    def test_n_at_or_over_the_population_runs_every_mutant(self):
        ms = fake_mutants(self.COUNTS)
        for n in (100, 150):
            got, seed = M.sample_mutants(ms, n)
            self.assertEqual([m.id for m in ms], [m.id for m in got])
            self.assertEqual(M.sample_seed(ms), seed)
        self.assertEqual(99, len(M.sample_mutants(ms, 99)[0]))


class RawGate(unittest.TestCase):
    STATUSES = ["killed"] * 6 + ["timeout"] + ["survived"] * 3 + ["build-error", "no-op", "harness-error"]
    META = {"preset": "msvc-debug", "selectors": ["gui\\.dialogs"], "files": ["src/x.c"]}

    def test_raw_gate_holds_with_unclassified_survivors(self):
        rows = rows_of(self.STATUSES)
        s = M.summarize(rows, {}, 70.0, raw=True)
        self.assertEqual((13, 7, 3, 10, 3), (s["total"], s["killed"], s["survived"], s["counted"], s["unclassified"]))
        self.assertAlmostEqual(70.0, s["rate"])  # (killed + timeout) / (killed + timeout + survived)
        self.assertTrue(s["gate"])
        self.assertFalse(M.summarize(rows, {}, 70.0)["gate"])  # the full gate fails on the same rows
        self.assertFalse(M.summarize(rows, {}, 70.1, raw=True)["gate"])  # and the raw one under its rate

    def test_raw_gate_without_survivors(self):
        s = M.summarize(rows_of(["killed", "timeout", "no-op"]), {}, 70.0, raw=True)
        self.assertEqual((100.0, True, 0), (s["rate"], s["gate"], s["unclassified"]))

    def test_raw_rate_excludes_no_equivalent(self):
        rows = rows_of(self.STATUSES)
        classes = {"CMP-00000007": ("equivalent", "same value"), "CMP-00000008": ("accepted", "off every path")}
        s = M.summarize(rows, classes, 70.0, raw=True)
        self.assertEqual((0, 10), (s["equivalent"], s["counted"]))
        self.assertAlmostEqual(70.0, s["rate"])
        self.assertAlmostEqual(100.0 * 7 / 9, M.summarize(rows, classes, 70.0)["rate"])  # the full gate's rate

    def test_paste_block_and_report_say_raw_and_sampled(self):
        meta = dict(self.META, raw=True, sample={"requested": 150, "size": 13, "population": 400, "seed": 123})
        paste, full = M.render(meta, rows_of(self.STATUSES), {}, 70.0)
        self.assertIn("- Sample: 13 of the scope's 400 mutants, spread over the functions in proportion to their "
                      "mutant counts (seed 123)", paste)
        self.assertIn("- Raw kill rate 70.0 % (7 of the 10 sampled mutants that were killed or survived; raw: no "
                      "survivor is classified and none is excluded as equivalent); gate ≥ 70 %: met", paste)
        self.assertIn("build error 1, no-op 1, harness error 1\n", paste)
        self.assertIn("- Survivors (not classified: the rate is raw):", paste)
        self.assertIn("  - `CMP-00000007` src/x.c:8 f:", paste)
        for absent in ("[unclassified]", "classified equivalent", "unclassified survivors"):
            self.assertNotIn(absent, paste)
        self.assertEqual({}, M.parse_classification(paste))
        self.assertTrue(full.startswith(paste))

    def test_a_sample_that_is_the_whole_scope_says_so(self):
        meta = dict(self.META, raw=True, sample={"requested": 150, "size": 13, "population": 13, "seed": 5})
        paste, _ = M.render(meta, rows_of(self.STATUSES), {}, 70.0)
        self.assertIn("- Sample: all 13 mutants of the scope, which has no more than the 150 asked for (seed 5)", paste)
        self.assertIn("(7 of the 10 mutants that were killed or survived;", paste)

    def test_the_full_gates_block_is_as_before_and_names_a_sample(self):
        paste, _ = M.render(self.META, rows_of(self.STATUSES), {}, 90.0)
        self.assertIn("harness error 1; classified equivalent 0", paste)
        self.assertIn("- Kill rate 70.0 % (7 of 10 counted); gate ≥ 90 %: not met; unclassified survivors 3", paste)
        self.assertIn("`CMP-00000007` [unclassified] src/x.c:8", paste)
        self.assertNotIn("Sample", paste)
        meta = dict(self.META, sample={"requested": 13, "size": 13, "population": 400, "seed": 9})
        self.assertIn("- Kill rate 70.0 % of the sample (7 of 10 counted)", M.render(meta, rows_of(self.STATUSES), {}, 90.0)[0])

    def test_report_keeps_a_runs_raw_mode_and_rate(self):
        def report(meta, *argv):
            with tempfile.TemporaryDirectory() as tmp:
                data = {"meta": dict(self.META, complete=True, **meta), "mutants": rows_of(self.STATUSES)}
                (pathlib.Path(tmp) / "results.json").write_text(json.dumps(data), encoding="utf-8")
                with contextlib.redirect_stdout(io.StringIO()):
                    code = M.main(["report", tmp, *argv])
                return code, (pathlib.Path(tmp) / "survivors.md").read_text(encoding="utf-8")

        code, paste = report({"raw": True, "min_rate": 70.0})
        self.assertEqual(0, code)
        self.assertIn("Raw kill rate 70.0 %", paste)
        self.assertIn("gate ≥ 70 %: met", paste)
        self.assertEqual(1, report({"raw": True, "min_rate": 70.0}, "--min-rate", "75")[0])
        code, paste = report({})  # a run of the full gate: 90 %, every survivor classified
        self.assertEqual(1, code)
        self.assertIn("gate ≥ 90 %: not met; unclassified survivors 3", paste)
        self.assertEqual(0, report({}, "--raw", "--min-rate", "70")[0])


class Smoke(unittest.TestCase):
    def gate(self, *argv):
        args = M.build_parser().parse_args(["run", "--ctest", "gui\\.dialogs", *argv])
        M.resolve_gate(args)
        return args.sample, args.raw, args.min_rate, args.seed

    def test_smoke_is_sample_150_raw_min_rate_70(self):
        self.assertEqual((150, True, 70.0, None), self.gate("--smoke"))
        self.assertEqual(self.gate("--sample", "150", "--raw", "--min-rate", "70"), self.gate("--smoke"))

    def test_without_it_the_full_gate(self):
        self.assertEqual((None, False, 90.0, None), self.gate())
        self.assertEqual((12, False, 90.0, None), self.gate("--sample", "12"))
        self.assertEqual((None, True, 90.0, None), self.gate("--raw"))

    def test_explicit_options_beside_smoke_win(self):
        self.assertEqual((12, True, 80.0, 16), self.gate("--smoke", "--sample", "12", "--min-rate", "80", "--seed", "0x10"))


class Timeout(unittest.TestCase):
    """[ai-tooling #110] D-1: min(T, max(10 s, 1.25 x B + 5 s))."""

    def test_tl1_the_floor(self):
        self.assertEqual([10.0, 10.0, 10.0, 10.5], [M.mutant_timeout(30.0, b) for b in (0.5, 3.9, 4.0, 4.4)])

    def test_tl2_the_cap(self):
        self.assertEqual([29.875, 30.0, 30.0], [M.mutant_timeout(30.0, b) for b in (19.9, 20.0, 20.1)])

    def test_tl3_a_ctest_timeout_under_the_floor_still_caps(self):
        self.assertEqual(5.0, M.mutant_timeout(5.0, 1.0))

    def test_tl4_never_longer_than_the_86_rule_and_shorter_somewhere_at_every_t_over_10(self):
        def old(t, b):
            return min(t, max(10.0, 2.0 * b + 5.0))

        bs = [k * 0.25 for k in range(1601)]
        self.assertEqual(400.0, bs[-1])
        for t in (5.0, 30.0, 120.0, 300.0, 1500.0):
            self.assertTrue(all(M.mutant_timeout(t, b) <= old(t, b) for b in bs), t)
            if t > 10:
                self.assertTrue(any(M.mutant_timeout(t, b) < old(t, b) for b in bs), t)

    def test_tl5_title_menu(self):
        self.assertEqual(198.75, M.mutant_timeout(300.0, 155.0))


class Harness(unittest.TestCase):
    """Worker.attempt, Worker.mutant and Worker.loop with the compiler, the linker and the tests faked: no build."""

    REL = "src/sample.c"

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        out = pathlib.Path(tmp.name) / "m"
        out.mkdir()
        src = sample()
        self.m = by(M.enumerate_mutants(src), "CMP", "pick")[0]
        self.mrun = M.Run(argparse.Namespace(preset="msvc-debug", out=str(out)), [self.m], {self.REL: src})
        self.mrun.t0 = time.monotonic()
        self.mrun.game_dir = None
        self.mrun.env = {}
        self.spec = M.TestSpec("t.sample", ["test_sample.exe"], str(out), {}, 1500.0, {}, ["exe"])
        self.mrun.tests = [self.spec]
        self.mrun.files = {self.REL: M.FileInfo(self.REL, 0, SAMPLE, [], "obj", set(), {"exe"}, ["t.sample"])}
        self.mrun.baseline = {"t.sample": "pass"}
        self.mrun.durations = {"t.sample": 17.0}
        self.worker = M.Worker(self.mrun, 0)
        folder = self.worker.dir / "src" / "0"
        folder.mkdir(parents=True)
        (folder / "baseline.obj").write_bytes(b"baseline")
        self.addCleanup(setattr, M, "HARNESS_PAUSE", M.HARNESS_PAUSE)
        M.HARNESS_PAUSE = 0.0

    def test_compile_moves_the_test_paths(self):  # [ai-tooling #384] W-1
        prog = f"{self.mrun.bin.as_posix()}/test_x.exe"
        scr = f"{(self.mrun.build / 'tests' / 'scratch').as_posix()}/x"
        tokens = ["cl", f'-DSJPORT_TEST_SCRATCH="{scr}"', f'-DSJPORT_TEST_PROGRAM="{prog}"', "-c", "C:/src/x.c"]
        for scratch, want in ((True, (f"{self.worker.bin.as_posix()}/test_x.exe", f"{self.worker.scratch.as_posix()}/x")),
                              (False, (prog, scr))):
            with mock.patch.object(M, "run_proc", return_value=(0, "", 0.1, False)) as rp:
                self.worker.compile(tokens, "C:/src/x.c", "C:/src/x.c", pathlib.Path("C:/w/x.obj"), scratch=scratch)
            argv = rp.call_args[0][0]
            self.assertTrue(argv)
            self.assertIn(f'-DSJPORT_TEST_PROGRAM="{want[0]}"', argv)
            self.assertIn(f'-DSJPORT_TEST_SCRATCH="{want[1]}"', argv)

    def fake_mutant(self, *outcomes):
        """Worker.mutant replaced: each call raises or returns the next outcome, the last one from then on."""
        calls = []

        def mutant(m):
            outcome = outcomes[min(len(calls), len(outcomes) - 1)]
            calls.append(m.id)
            if isinstance(outcome, Exception):
                raise outcome
            return outcome

        self.worker.mutant = mutant
        return calls

    def fake_build(self, compile_rc=0, link_rc=0, link_out=""):
        """The compiler and the linker replaced: the compiler writes an object that differs from the baseline."""
        calls = collections.Counter()

        def compile_(tokens, source, new_source, obj, include=None, scratch=False):
            calls["compile"] += 1
            if compile_rc == 0:
                pathlib.Path(obj).write_bytes(b"mutant")
            return compile_rc, "cannot start cl.exe: [WinError 5]" if compile_rc is None else "x.c(1): error C2065: 'q'"

        def link(exe, objs, out_exe=None, drop_objects=False, hook=True, extra=()):
            calls["link"] += 1
            return link_rc, link_out, "test_sample.exe"

        self.worker.compile, self.worker.link = compile_, link
        return calls

    def log(self):
        return (self.mrun.out / "run.log").read_text(encoding="utf-8")

    def test_a_locked_file_is_retried_and_the_mutant_then_measured(self):
        lock = PermissionError(13, "Permission denied")
        calls = self.fake_mutant(lock, lock, ("killed", "t.sample", ""))
        self.assertEqual(("killed", "t.sample", ""), self.worker.attempt(self.m))
        self.assertEqual(3, len(calls))
        self.assertIn(f"w0: {self.m.id} harness fault, retry 2 of 3: PermissionError(13, 'Permission denied')", self.log())

    def test_a_lock_that_stays_is_a_harness_error_never_a_build_error(self):
        calls = self.fake_mutant(PermissionError(13, "Permission denied"))
        status, killed_by, detail = self.worker.attempt(self.m)
        self.assertEqual(("harness-error", ""), (status, killed_by))
        self.assertEqual(1 + M.HARNESS_RETRIES, len(calls))
        self.assertEqual(3, M.HARNESS_RETRIES)
        self.assertIn("after 3 retries: PermissionError(13, 'Permission denied')", detail)

    def test_the_pause_grows_with_each_retry(self):
        M.HARNESS_PAUSE = 0.5
        self.fake_mutant(OSError("sharing violation"))
        with mock.patch.object(M.time, "sleep") as sleep:
            self.worker.attempt(self.m)
        self.assertEqual([0.5, 1.0, 1.5], [c.args[0] for c in sleep.call_args_list])

    def test_any_other_harness_exception_is_a_harness_error_at_once(self):
        calls = self.fake_mutant(ValueError("bad state"))
        self.assertEqual(("harness-error", "", "harness: ValueError('bad state')"), self.worker.attempt(self.m))
        self.assertEqual(1, len(calls))

    def test_the_loop_records_counts_and_echoes_it(self):
        self.fake_mutant(PermissionError(13, "Permission denied"))
        jobs = queue.Queue()
        jobs.put(self.m)
        console = io.StringIO()
        with contextlib.redirect_stdout(console):
            self.worker.loop(jobs)
        row = self.mrun.results[self.m.id]
        self.assertEqual("harness-error", row["status"])
        self.assertIn(f"[1/1] {self.m.id} HARNESS ERROR (not measured)", console.getvalue())
        self.assertIn("harness error 1;", console.getvalue())  # the progress line
        s = M.summarize([row], {}, 70.0, raw=True)
        self.assertEqual((1, 1, 0, 0, 0), (s["total"], s["harness_error"], s["counted"], s["killed"], s["build_error"]))

    def test_a_test_that_cannot_start_is_a_harness_error_never_a_kill(self):
        calls = self.fake_build()
        no_start = (None, "cannot start test_sample.exe: [WinError 32] in use", 0.0, False)
        with mock.patch.object(M, "run_proc", return_value=no_start) as run_proc:
            status, killed_by, detail = self.worker.attempt(self.m)
        self.assertEqual(("harness-error", ""), (status, killed_by))
        self.assertIn("t.sample: cannot start test_sample.exe", detail)
        self.assertEqual((4, 4, 4), (run_proc.call_count, calls["compile"], calls["link"]))  # the whole mutant again

    def test_no_start_is_no_outcome_even_for_a_test_that_must_fail(self):
        spec = M.TestSpec("t.fails", ["x.exe"], ".", {}, 30.0, {"WILL_FAIL": True}, ["exe"])
        self.assertEqual("pass", spec.outcome(None, "", False))  # what CTest's rule alone would say
        with mock.patch.object(M, "run_proc", return_value=(None, "cannot start x.exe", 0.0, False)):
            self.assertEqual("no-start", self.worker.run_test(spec, {}, 10.0)[0])
        with mock.patch.object(M, "run_proc", return_value=(None, "", 12.0, True)):
            self.assertEqual("timeout", self.worker.run_test(spec, {}, 10.0)[0])

    def test_a_test_that_starts_on_a_retry_gives_the_mutants_own_result(self):
        self.fake_build()
        no_start = (None, "cannot start test_sample.exe", 0.0, False)
        with mock.patch.object(M, "run_proc", side_effect=[no_start, (1, "[  FAILED  ] pick.high", 0.2, False)]) as run_proc:
            self.assertEqual(("killed", "t.sample", "[  FAILED  ] pick.high"), self.worker.attempt(self.m))
        self.assertEqual(26.25, run_proc.call_args.args[3])  # 1.25 x the 17 s baseline + 5 s
        with mock.patch.object(M, "run_proc", side_effect=[no_start, (0, "", 0.2, False)]):
            self.assertEqual(("survived", "", ""), self.worker.attempt(self.m))

    def test_a_compiler_that_cannot_start_is_a_harness_error_and_a_compile_error_a_build_error(self):
        calls = self.fake_build(compile_rc=None)
        status, _, detail = self.worker.attempt(self.m)
        self.assertEqual(("harness-error", 4), (status, calls["compile"]))
        self.assertIn("compile: cannot start cl.exe", detail)
        calls = self.fake_build(compile_rc=2)
        self.assertEqual(("build-error", "", "x.c(1): error C2065: 'q'"), self.worker.attempt(self.m))
        self.assertEqual(1, calls["compile"])

    def test_a_locked_link_is_a_harness_error_and_a_link_error_a_build_error(self):
        for rc, out in ((None, "cannot start link.exe: [WinError 5]"),
                        (1104, "LINK : fatal error LNK1104: cannot open file 'test_sample.exe'"),
                        (1168, "LINK : fatal error LNK1168: cannot open test_sample.exe for writing")):
            calls = self.fake_build(link_rc=rc, link_out=out)
            self.assertEqual("harness-error", self.worker.attempt(self.m)[0], out)
            self.assertEqual(4, calls["link"], out)
        calls = self.fake_build(link_rc=1120, link_out="x.obj : error LNK2019: unresolved external symbol f")
        status, _, detail = self.worker.attempt(self.m)
        self.assertEqual(("build-error", 1), (status, calls["link"]))
        self.assertIn("link: x.obj : error LNK2019", detail)

    def test_harness_errors_are_counted_listed_and_out_of_the_rate(self):
        rows = rows_of(["killed", "killed", "survived", "harness-error", "harness-error"])
        rows[3]["detail"] = "harness, after 3 retries: PermissionError(13, 'Permission denied')"
        s = M.summarize(rows, {}, 60.0, raw=True)
        self.assertEqual((5, 2, 3), (s["total"], s["harness_error"], s["counted"]))
        self.assertAlmostEqual(100.0 * 2 / 3, s["rate"])
        paste, full = M.render({"raw": True}, rows, {}, 60.0)
        self.assertIn("no-op 0, harness error 2\n", paste)
        self.assertIn("| Operator | Mutants | Killed | Survived | Build error | No-op | Harness error |", full)
        self.assertIn("| CMP | 5 | 2 | 1 | 0 | 0 | 2 |", full)
        self.assertIn("## Harness errors (excluded: the harness failed, the mutant was not measured)", full)
        self.assertIn("`CMP-00000003` src/x.c:4 f: `a >= 0` → `a > 0` — harness, after 3 retries: PermissionError", full)
        self.assertIn("harness-error", M.STATUSES)


# == [ai-tooling #110] ===============================================================================
EXE1, EXE2 = r"C:\b\bin\test_one.exe", r"C:\b\bin\test_two.exe"
HEADER = "[==========] Running 2 test cases.\n[ RUN      ] a.one\n[       OK ] a.one (1ms)\n"
FAILED = "[  FAILED  ] pick.high (3ms)"


def utest_spec(name="t.sample", exe=EXE1, argv=None, props=None, timeout=1500.0):
    """A test whose command is its utest executable (unless argv says otherwise)."""
    return M.TestSpec(name, argv or [exe], ".", {}, timeout, dict(props or {}), [M.norm(exe)])


def make_run(tc, specs=None, files=None):
    """(run, worker, mutant): a Run of one CMP mutant of SAMPLE with faked tests, B 17 s, every file's baseline.obj."""
    tmp = tempfile.TemporaryDirectory()
    tc.addCleanup(tmp.cleanup)
    out = pathlib.Path(tmp.name) / "m"
    out.mkdir()
    src = sample()
    m = by(M.enumerate_mutants(src), "CMP", "pick")[0]
    run = M.Run(argparse.Namespace(preset="msvc-debug", out=str(out)), [m], {"src/sample.c": src})
    run.game_dir, run.env = None, {}
    specs = specs or [M.TestSpec("t.sample", ["test_sample.exe"], str(out), {}, 1500.0, {}, ["exe"])]
    exes = {e for s in specs for e in s.exes}
    run.tests = specs
    run.files = files or {"src/sample.c": M.FileInfo("src/sample.c", 0, SAMPLE, [], "obj", set(), exes,
                                                     [s.name for s in specs])}
    run.baseline = {s.name: "pass" for s in specs}
    run.durations = {s.name: 17.0 for s in specs}
    worker = M.Worker(run, 0)
    for info in run.files.values():
        folder = worker.dir / "src" / str(info.index)
        folder.mkdir(parents=True)
        (folder / "baseline.obj").write_bytes(b"baseline")
    return run, worker, m


def fake_build(worker):
    """The worker's compiler and linker faked; calls["link"] holds (exe, objs, hook) per link."""
    calls = collections.defaultdict(list)

    def compile_(tokens, source, new_source, obj, include=None, scratch=False):
        calls["compile"].append(str(obj))
        pathlib.Path(obj).write_bytes(b"mutant")
        return 0, ""

    def link(exe, objs, out_exe=None, drop_objects=False, hook=True, extra=()):
        calls["link"].append((exe, dict(objs), hook))
        return 0, "", str(out_exe or f"{exe}.linked")

    worker.compile, worker.link = compile_, link
    return calls


def by_argv(table):
    """A run_proc / stream_proc fake answering by the command's first word."""
    return lambda argv, *a, **k: table[argv[0]]


class AdaptiveB(unittest.TestCase):
    """D-2: B rises with every slower run whose outcome equals the baseline, and the next limit follows."""

    def test_ab1_a_survivors_slower_run_raises_b_and_the_next_limit(self):
        run, w, m = make_run(self)
        fake_build(w)
        with mock.patch.object(M, "run_proc", return_value=(0, "", 30.0, False)):
            self.assertEqual(("survived", "", ""), w.attempt(m))
        self.assertEqual(30.0, run.durations["t.sample"])
        with mock.patch.object(M, "run_proc", return_value=(0, "", 1.0, False)) as rp:
            w.attempt(m)
        self.assertEqual(42.5, rp.call_args.args[3])

    def test_ab2_a_faster_passing_run_keeps_b(self):
        run, w, m = make_run(self)
        fake_build(w)
        with mock.patch.object(M, "run_proc", return_value=(0, "", 10.0, False)) as rp:
            w.attempt(m)
        self.assertEqual((17.0, 26.25), (run.durations["t.sample"], rp.call_args.args[3]))

    def test_ab3_kills_and_timeouts_never_raise_b(self):
        run, w, m = make_run(self)
        fake_build(w)
        with mock.patch.object(M, "run_proc", return_value=(1, FAILED, 50.0, False)):
            self.assertEqual("killed", w.attempt(m)[0])
        self.assertEqual(17.0, run.durations["t.sample"])
        with mock.patch.object(M, "run_proc", return_value=(None, "", 60.0, True)):
            self.assertEqual("timeout", w.attempt(m)[0])
        self.assertEqual(17.0, run.durations["t.sample"])

    def two_tests(self):
        specs = [M.TestSpec("t1", ["t1.exe"], ".", {}, 1500.0, {}, ["exe"]),
                 M.TestSpec("t2", ["t2.exe"], ".", {}, 1500.0, {}, ["exe"])]
        run, w, m = make_run(self, specs)
        run.durations = {"t1": 17.0, "t2": 30.0}
        fake_build(w)
        return run, w, m

    def test_ab4_every_test_of_a_survivor_raises_its_own_b(self):
        run, w, m = self.two_tests()
        table = {"t1.exe": (0, "", 20.0, False), "t2.exe": (0, "", 40.0, False)}
        with mock.patch.object(M, "run_proc", side_effect=by_argv(table)):
            self.assertEqual("survived", w.attempt(m)[0])
        self.assertEqual({"t1": 20.0, "t2": 40.0}, run.durations)

    def test_ab5_a_rows_runs_one_entry_per_test_run_in_order(self):
        run, w, m = self.two_tests()
        table = {"t1.exe": (0, "", 20.0, False), "t2.exe": (0, "", 40.0, False)}
        jobs = queue.Queue()
        jobs.put(m)
        with mock.patch.object(M, "run_proc", side_effect=by_argv(table)), contextlib.redirect_stdout(io.StringIO()):
            w.loop(jobs)
        runs = run.results[m.id]["runs"]
        self.assertEqual(2, len(runs))
        self.assertEqual({"test": "t1", "outcome": "pass", "seconds": 20.0, "limit": 26.25, "stopped": False}, runs[0])
        self.assertEqual({"test": "t2", "outcome": "pass", "seconds": 40.0, "limit": 42.5, "stopped": False}, runs[-1])


class Hook(unittest.TestCase):
    """D-11: check_hook also requires the values line before the stderr marker with the hook, after it without."""

    ON, OFF, END = f"mutate-probe {0x8003} 1\n", "mutate-probe 0 0\n", "mutate-probe-end\n"

    def check(self, with_hook, without):
        run, w, _ = make_run(self)
        fake_build(w)
        outs = [(0, with_hook, 0.1, False), (0, without, 0.1, False)]
        with mock.patch.object(M, "run_proc", side_effect=outs), contextlib.redirect_stdout(io.StringIO()):
            w.check_hook(run.files["src/sample.c"])

    def test_hk2_values_first_only_with_the_hook(self):
        self.check(self.ON + self.END, self.END + self.OFF)
        with self.assertRaisesRegex(M.SetupError, "stdout's buffering"):
            self.check(self.END + self.ON, self.END + self.OFF)
        with self.assertRaisesRegex(M.SetupError, "stdout's buffering"):
            self.check(self.ON + self.END, self.OFF + self.END)
        with self.assertRaisesRegex(M.SetupError, "did not run"):
            self.check(self.ON, self.END + self.OFF)  # no end marker

    def test_probe_prints_the_end_marker_to_stderr_after_its_values(self):
        self.assertIn('fprintf(stderr, "mutate-probe-end\\n");', M.PROBE_C)
        self.assertLess(M.PROBE_C.index("printf(\"mutate-probe %u"), M.PROBE_C.index("mutate-probe-end"))
        self.assertEqual((32771, 1, True), M.probe_values(self.ON + self.END))
        self.assertEqual((0, 0, False), M.probe_values(self.END + self.OFF))
        self.assertIsNone(M.probe_values(self.ON))


def child(code, *args):
    return [sys.executable, "-c", code, *args]


class Stream(unittest.TestCase):
    """stream_proc on real child processes of this Python (D-12's runner)."""

    def test_st1_the_first_failed_line_stops_and_kills_the_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            sentinel = pathlib.Path(tmp) / "sentinel"
            grandchild = f"import time, pathlib; time.sleep(3); pathlib.Path({str(sentinel)!r}).write_text('x')"
            code = ("import subprocess, sys, time\n"
                    f"subprocess.Popen([sys.executable, '-c', {grandchild!r}])\n"
                    "print('[       OK ] a.one (1ms)', flush=True)\n"
                    "print('[  FAILED  ] a.two (2ms)', flush=True)\n"
                    "time.sleep(60)\n")
            t0 = time.monotonic()
            rc, out, seconds, timed_out, stopped = M.stream_proc(child(code), tmp, None, 30.0, M.STOP_LINE)
            self.assertLess(time.monotonic() - t0, 10)
            self.assertEqual("[  FAILED  ] a.two (2ms)", stopped)
            self.assertFalse(timed_out)
            self.assertIn("[       OK ] a.one (1ms)", out)
            self.assertLess(seconds, 10)
            time.sleep(4)
            self.assertFalse(sentinel.exists())  # the grandchild went with the tree

    def test_st2_a_line_in_two_writes_is_read_whole(self):
        code = ("import sys, time\nsys.stdout.write('[  FAI'); sys.stdout.flush(); time.sleep(0.2)\n"
                "sys.stdout.write('LED  ] a.two (1ms)\\n'); sys.stdout.flush(); time.sleep(30)\n")
        self.assertEqual("[  FAILED  ] a.two (1ms)", M.stream_proc(child(code), ".", None, 20.0, M.STOP_LINE)[4])

    def test_st3_the_first_of_two_failed_lines(self):
        code = ("import time\nprint('[  FAILED  ] a.one (1ms)\\n[  FAILED  ] a.two (1ms)', flush=True)\n"
                "time.sleep(30)\n")
        self.assertEqual("[  FAILED  ] a.one (1ms)", M.stream_proc(child(code), ".", None, 20.0, M.STOP_LINE)[4])

    def test_st4_no_output_times_out(self):
        rc, out, seconds, timed_out, stopped = M.stream_proc(child("import time\ntime.sleep(30)\n"), ".", None, 1.0,
                                                             M.STOP_LINE)
        self.assertTrue(timed_out)
        self.assertEqual("", stopped)
        self.assertTrue(1.0 <= seconds < 10.0, seconds)

    def test_st5_without_a_failed_line_the_whole_run_and_its_exit_code(self):
        code = ("import sys\nfor s in ('[ RUN      ] a.one', '[       OK ] a.one (1ms)', 'the last line'):\n"
                "    print(s, flush=True)\nsys.exit(3)\n")
        rc, out, _, timed_out, stopped = M.stream_proc(child(code), ".", None, 20.0, M.STOP_LINE)
        self.assertEqual((3, False, ""), (rc, timed_out, stopped))
        for line in ("[ RUN      ] a.one", "[       OK ] a.one (1ms)", "the last line"):
            self.assertIn(line, out)

    def test_st6_a_command_that_does_not_start(self):
        missing = str(REPO / "tmp" / "no_such_dir" / "no_such.exe")
        rc, out, seconds, timed_out, stopped = M.stream_proc([missing], ".", None, 5.0, M.STOP_LINE)
        self.assertEqual((None, 0.0, False, ""), (rc, seconds, timed_out, stopped))
        self.assertTrue(out.startswith("cannot start"))
        run, w, _ = make_run(self)
        self.assertEqual("no-start", w.run_test(utest_spec(argv=[missing]), {}, 5.0, True)[0])

    def test_stop_line_tolerates_colours_and_only_matches_a_line_start(self):
        self.assertIsNotNone(M.STOP_LINE.search("\x1b[31m[  FAILED  ]\x1b[0m a.b (1ms)"))
        self.assertIsNotNone(M.STOP_LINE.search("[  FAILED  ] a.b (1ms)"))
        self.assertIsNone(M.STOP_LINE.search("x [  FAILED  ] a.b"))
        self.assertIsNone(M.STOP_LINE.search("[       OK ] a.b (1ms)"))
        self.assertIsNotNone(M.UTEST_HEADER.search("[==========]\x1b[0m Running 39 test cases."))


class FailFast(unittest.TestCase):
    """D-12: which tests stop at their first failing case, and what a stop records."""

    def eligibility(self, spec, *outputs):
        run, w, _ = make_run(self, [spec])
        fake_build(w)
        run.baseline, run.durations = {}, {}
        with mock.patch.object(M, "run_proc", side_effect=list(outputs)):
            for _ in outputs:
                w.baseline(run.files["src/sample.c"], "obj")
        self.assertIn(spec.name, run.stop_early)
        return run.stop_early[spec.name]

    def test_ff1_eligibility_from_the_worker_baselines(self):
        good = (0, HEADER, 1.0, False)
        self.assertTrue(self.eligibility(utest_spec(), good))
        cmake = utest_spec(argv=["C:/cmake/bin/cmake.exe", f"-DPROGRAM={EXE1}", "-P", "expect_exit.cmake"])
        self.assertFalse(self.eligibility(cmake, good))
        self.assertFalse(self.eligibility(utest_spec(props={"PASS_REGULAR_EXPRESSION": ["Running"]}), good))
        self.assertFalse(self.eligibility(utest_spec(props={"WILL_FAIL": True}), (1, HEADER, 1.0, False)))
        self.assertFalse(self.eligibility(utest_spec(props={"SKIP_RETURN_CODE": "77"}), (77, HEADER, 1.0, False)))
        self.assertFalse(self.eligibility(utest_spec(props={"SKIP_REGULAR_EXPRESSION": ["SKIPPED:"]}), good))
        self.assertFalse(self.eligibility(utest_spec(), (0, "all fine\n", 1.0, False)))  # no header
        self.assertFalse(self.eligibility(utest_spec(), (0, HEADER + FAILED + "\n", 1.0, False)))
        self.assertFalse(self.eligibility(utest_spec(), good, (0, "no header\n", 1.0, False)))  # the last run counts

    def eligible_run(self, specs=None):
        specs = specs or [utest_spec()]
        run, w, m = make_run(self, specs)
        run.stop_early = {s.name: True for s in specs}
        fake_build(w)
        return run, w, m

    def test_ff2_a_stop_is_a_kill_by_that_test(self):
        run, w, m = self.eligible_run()
        with mock.patch.object(M, "stream_proc", return_value=(1, "x\n" + FAILED, 3.0, False, FAILED)) as sp, \
                mock.patch.object(M, "run_proc") as rp:
            result = w.attempt(m)
        rp.assert_not_called()
        self.assertIs(M.STOP_LINE, sp.call_args.args[4])
        self.assertEqual(26.25, sp.call_args.args[3])
        self.assertEqual(("killed", "t.sample", f"{FAILED} (stopped at its first failing case)"), result)
        self.assertEqual([{"test": "t.sample", "outcome": "fail", "seconds": 3.0, "limit": 26.25, "stopped": True}],
                         w.runs)
        self.assertEqual(17.0, run.durations["t.sample"])

    def test_ff3_an_ineligible_test_runs_whole(self):
        run, w, m = self.eligible_run()
        run.stop_early = {"t.sample": False}
        with mock.patch.object(M, "stream_proc") as sp, \
                mock.patch.object(M, "run_proc", return_value=(1, FAILED, 3.0, False)) as rp:
            self.assertEqual("killed", w.attempt(m)[0])
        sp.assert_not_called()
        self.assertEqual(1, rp.call_count)

    def test_ff4_the_second_test_stops_after_the_first_passed(self):
        run, w, m = self.eligible_run([utest_spec("t1", EXE1), utest_spec("t2", EXE2)])
        run.durations = {"t1": 17.0, "t2": 30.0}
        table = {EXE1: (0, HEADER, 30.0, False, ""), EXE2: (1, FAILED, 2.0, False, FAILED)}
        with mock.patch.object(M, "stream_proc", side_effect=by_argv(table)):
            self.assertEqual(("killed", "t2"), w.attempt(m)[:2])
        self.assertEqual(30.0, run.durations["t1"])
        self.assertEqual(["t1", "t2"], [x["test"] for x in w.runs])
        self.assertEqual([False, True], [x["stopped"] for x in w.runs])

    def test_ff5_a_timeout_stays_a_timeout(self):
        run, w, m = self.eligible_run()
        with mock.patch.object(M, "stream_proc", return_value=(None, "", 26.3, True, "")):
            self.assertEqual(("timeout", "t.sample", "over 26 s"), w.attempt(m))

    def test_ff6_a_control_whose_second_test_stops_is_not_green(self):
        run, w, _ = self.eligible_run([utest_spec("t1", EXE1), utest_spec("t2", EXE2)])
        table = {EXE1: (0, HEADER, 10.0, False, ""), EXE2: (1, FAILED, 2.0, False, FAILED)}
        with mock.patch.object(M, "stream_proc", side_effect=by_argv(table)):
            green, detail = w.control()
        self.assertFalse(green)
        self.assertIn("t2", detail)
        self.assertIn(FAILED, detail)


class Controls(unittest.TestCase):
    """D-3: control jobs of the unmodified code; a control that is not green makes the run exit 3."""

    def test_ct1_positions_and_queue_order(self):
        self.assertEqual([0, 75], M.control_positions(2, 150))
        self.assertEqual([0], M.control_positions(1, 150))
        self.assertEqual([], M.control_positions(0, 150))
        ms = fake_mutants({"f": 4})
        run = M.Run(argparse.Namespace(preset="msvc-debug", out="x", controls=2), ms, {})
        order = run.job_order()
        self.assertEqual(6, len(order))
        self.assertEqual(["C0", ms[0].id, ms[1].id, "C1", ms[2].id, ms[3].id],
                         [f"C{j.index}" if isinstance(j, M.Control) else j.id for j in order])
        run.args.controls = 0
        self.assertEqual([m.id for m in ms], [j.id for j in run.job_order()])

    def two_tests(self):
        specs = [M.TestSpec("t1", ["t1.exe"], ".", {}, 1500.0, {}, ["exe"]),
                 M.TestSpec("t2", ["t2.exe"], ".", {}, 1500.0, {}, ["exe"])]
        run, w, m = make_run(self, specs)
        run.durations = {"t1": 17.0, "t2": 30.0}
        fake_build(w)
        return run, w

    def test_ct2_a_green_control_raises_b(self):
        run, w = self.two_tests()
        table = {"t1.exe": (0, "", 20.0, False), "t2.exe": (0, "", 35.0, False)}
        with mock.patch.object(M, "run_proc", side_effect=by_argv(table)):
            self.assertEqual((True, ""), w.control())
        self.assertEqual({"t1": 20.0, "t2": 35.0}, run.durations)
        self.assertEqual(["t1", "t2"], [x["test"] for x in w.runs])

    def test_ct3_a_control_whose_last_test_times_out(self):
        run, w = self.two_tests()
        table = {"t1.exe": (0, "", 20.0, False), "t2.exe": (None, "", 42.6, True)}
        with mock.patch.object(M, "run_proc", side_effect=by_argv(table)):
            green, detail = w.control()
        self.assertFalse(green)
        self.assertIn("t2: timeout", detail)
        self.assertIn("limit 42.5 s", detail)

    def test_ct6_a_controls_links_use_every_files_baseline(self):
        files = {rel: M.FileInfo(rel, i, SAMPLE, [], f"obj{i}", set(), {"exe"}, ["t.sample"])
                 for i, rel in enumerate(("src/a.c", "src/b.c"))}
        run, w, _ = make_run(self, files=files)
        calls = fake_build(w)
        with mock.patch.object(M, "run_proc", return_value=(0, "", 1.0, False)):
            self.assertTrue(w.control()[0])
        self.assertEqual(1, len(calls["link"]))
        exe, objs, hook = calls["link"][0]
        self.assertEqual({"src/a.c": str(w.dir / "src" / "0" / "baseline.obj"),
                          "src/b.c": str(w.dir / "src" / "1" / "baseline.obj")}, objs)
        self.assertTrue(hook)

    @staticmethod
    def meta(complete=True, green=(True, True), **extra):
        return dict(RawGate.META, raw=True, min_rate=70.0, complete=complete, controls={
            "requested": 2, "results": [{"index": i, "green": g, "detail": "" if g else "t1: timeout (limit 10.0 s)"}
                                        for i, g in enumerate(green)]}, **extra)

    def test_ct4_exit_codes_of_run_and_report(self):
        cases = [(self.meta(), 70.0, 0), (self.meta(green=(True, False)), 70.0, 3), (self.meta(), 75.0, 1),
                 (self.meta(complete=False), 70.0, 1)]
        rows = rows_of(RawGate.STATUSES)  # raw rate 70 %
        for meta, rate, code in cases:
            self.assertEqual(code, M.exit_code(meta, M.summarize(rows, {}, rate, True)["gate"]), meta)
            with tempfile.TemporaryDirectory() as tmp:
                data = {"meta": dict(meta, min_rate=rate), "mutants": rows}
                (pathlib.Path(tmp) / "results.json").write_text(json.dumps(data), encoding="utf-8")
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(code, M.main(["report", tmp]), meta)

    def test_ct5_the_head_line(self):
        rows = rows_of(RawGate.STATUSES)
        paste = M.render(self.meta(), rows, {}, 70.0)[0]
        self.assertIn("- Controls: 2 of 2 green", paste)
        paste = M.render(self.meta(green=(True, False)), rows, {}, 70.0)[0]
        self.assertRegex(paste, r"- Controls: 1 of 2 green; not green: t1: timeout \(limit 10\.0 s\): .*the rate is "
                                r"not evidence")
        paste = M.render(dict(RawGate.META, controls={"requested": 0, "results": []}), rows, {}, 70.0)[0]
        self.assertIn("- Controls: none (--controls 0)", paste)


class Base(unittest.TestCase):
    """D-5: --base REV."""

    def test_bs1_changed_lines_against_a_base(self):
        with mock.patch.object(M, "exists_at", return_value=True), \
                mock.patch.object(M, "git", return_value="@@ -1 +1 @@\n") as g:
            self.assertEqual({1}, M.changed_lines("src/x.c"))
            g.assert_called_with("diff", "-U0", "HEAD", "--", "src/x.c")
            self.assertEqual({1}, M.changed_lines("src/x.c", "X^"))
            g.assert_called_with("diff", "-U0", "X^", "--", "src/x.c")
        with mock.patch.object(M, "exists_at", return_value=False), mock.patch.object(M, "git") as g:
            self.assertIsNone(M.changed_lines("src/x.c", "X^"))
            g.assert_not_called()
        self.assertTrue(M.exists_at("HEAD", "src/audio/mel.c"))
        self.assertFalse(M.exists_at("HEAD", "src/no_such_file.c"))

    def test_bs2_changed_sources_against_a_base(self):
        with mock.patch.object(M, "git", side_effect=["src/audio/mel.c\nsrc/audio/audio.h\n", ""]) as g:
            self.assertEqual(["src/audio/mel.c"], M.changed_sources("X^"))
        self.assertEqual(mock.call("diff", "--name-only", "X^", "--", "src"), g.call_args_list[0])
        self.assertEqual("ls-files", g.call_args_list[1].args[0])

    def test_bs3_a_base_that_names_no_commit_is_a_setup_error(self):
        for argv in (["run", "--ctest", "x", "--base", "nosuchrev", "--files", "src/audio/mel.c"],
                     ["list", "--base", "nosuchrev", "--files", "src/audio/mel.c"]):
            err = io.StringIO()
            with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(2, M.main(argv), argv)
            self.assertIn("nosuchrev", err.getvalue())
        self.assertEqual(40, len(M.resolve_base("HEAD")))

    def test_bs4_the_head_names_the_base_and_its_sha(self):
        meta = dict(RawGate.META, base="50b2db2^", base_sha="a" * 40)
        self.assertIn("; base `50b2db2^` (aaaaaaaaaaaa))", M.render(meta, rows_of(["killed"]), {}, 70.0)[0])


STUB_SOURCE = """int f(int x)
{
    mel_music_play(x);
    if (mel_music_is_playing() == 0) {
        x++;
    }
    my_mel_music_play(x);
    g(1,
      mel_music_play(x));
    return x;
}
"""


class SilentStubs(unittest.TestCase):
    """D-4: silent stubs and the mutants on their call sites."""

    def test_ss1_detection(self):
        files = {
            "a.c": "// Original: X. Silent STUB until C12.\nvoid stub_a(void) {}\n",
            "b.c": "// A silent stub.\n\nvoid not_b(void) {}\n",
            "c.c": "void not_c(void)\n{\n    // silent stub\n    g();\n}\n",
            "d.c": "// Draws the frame.\nvoid not_d(void) {}\n",
            "e.c": ("#include <x.h>\n\n// Silent stub.\nvoid stub_e1(void) {}\n\n// Original: Y. Silent stub until C12:\n"
                    "// nothing plays.\nint stub_e2(void) { return 0; }\n"),
        }
        with tempfile.TemporaryDirectory() as tmp:
            for name, text in files.items():
                (pathlib.Path(tmp) / "sub" / name).parent.mkdir(exist_ok=True)
                (pathlib.Path(tmp) / "sub" / name).write_text(text, encoding="utf-8")
            self.assertEqual(["stub_a", "stub_e1", "stub_e2"], M.silent_stubs(pathlib.Path(tmp)))
        # [DR-1.0.1 #374] Mel's six calls lost the marker: no silent stub is left in src/.
        self.assertEqual([], M.silent_stubs())

    def split(self):
        src = M.Source(STUB_SOURCE, "src/s.c")
        ms = M.enumerate_mutants(src)
        kept, counts = M.exclude_stub_calls(ms, {"src/s.c": src}, ["mel_music_play", "mel_music_is_playing"])
        return ms, kept, counts

    def test_ss2_the_lines_of_a_mutant(self):
        ms, kept, counts = self.split()
        self.assertTrue(ms)
        out = [m for m in ms if m not in kept]
        self.assertEqual({3, 4, 8}, {m.line for m in out})
        self.assertEqual({"DEL"}, {m.op for m in out if m.line == 3})
        self.assertTrue({"NEG", "EQ", "CONST"} <= {m.op for m in out if m.line == 4})
        self.assertEqual([9], [m.end_line for m in out if m.line == 8])  # the call on its second line
        self.assertTrue([m for m in kept if m.line == 5])  # the line after a stub call
        self.assertTrue([m for m in kept if m.line == 7 and m.op == "DEL"])  # my_mel_music_play
        self.assertTrue([m for m in kept if m.line == 8 and m.end_line == 8])  # g(1, on its own line
        self.assertEqual(len(out), sum(counts.values()))
        self.assertEqual(["mel_music_is_playing", "mel_music_play"], list(counts))  # most first

    def run_cmd(self, *argv):
        sources = {"src/s.c": M.Source(STUB_SOURCE, "src/s.c")}
        captured = {}

        def fake_scope(args):
            args.base, args.base_sha, args.scope_text = "HEAD", "0" * 40, ""
            return M.Scope(["src/s.c"]), sources

        class FakeRun:
            def __init__(self, args, mutants, srcs):
                captured.update(args=args, mutants=mutants)

            def setup(self):
                pass

            def execute(self):
                return 0

        out, err = io.StringIO(), io.StringIO()
        with mock.patch.object(M, "_scope", fake_scope), \
                mock.patch.object(M, "silent_stubs", return_value=["mel_music_play", "mel_music_is_playing"]), \
                mock.patch.object(M, "Run", FakeRun), contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = M.main(list(argv))
        return code, captured, out.getvalue(), err.getvalue()

    def test_ss3_before_ids_and_sampling(self):
        _, kept, counts = self.split()
        code, got, _, _ = self.run_cmd("run", "--ctest", "x", "--sample", "3")
        self.assertEqual(0, code)
        self.assertEqual(len(kept), got["args"].sample_meta["population"])
        self.assertEqual(M.sample_seed(kept), got["args"].sample_meta["seed"])
        self.assertTrue(set(m.id for m in got["mutants"]) <= {m.id for m in kept})
        self.assertEqual(counts, got["args"].excluded["by_stub"])
        ms, _, _ = self.split()
        dropped = next(m.id for m in ms if m.line == 3)
        code, _, _, err = self.run_cmd("run", "--ctest", "x", "--ids", dropped)
        self.assertEqual(2, code)
        self.assertIn(dropped, err)
        code, _, out, _ = self.run_cmd("list")
        self.assertEqual(0, code)
        self.assertIn(f"{sum(counts.values())} excluded on silent-stub call sites (mel_music_is_playing "
                      f"{counts['mel_music_is_playing']}, mel_music_play {counts['mel_music_play']})", out)
        rows = rows_of(["killed"])
        paste = M.render(dict(RawGate.META, excluded={"by_stub": {"mel_music_is_playing": 4, "mel_music_play": 2,
                                                                   "mel_music_stop": 1}}), rows, {}, 70.0)[0]
        self.assertIn("- Excluded: 7 mutants on silent-stub call sites (mel_music_is_playing 4, mel_music_play 2, "
                      "mel_music_stop 1)", paste)
        paste = M.render(dict(RawGate.META, excluded={"by_stub": {}}), rows, {}, 70.0)[0]
        self.assertNotIn("Excluded", paste)


class Weakest(unittest.TestCase):
    def test_wf1_five_functions_by_survivors_rate_and_name(self):
        plan = {"a3": (3, 1), "b3": (3, 3), "c2": (2, 0), "beta": (1, 1), "alpha": (1, 1), "z1": (1, 4), "clean": (0, 5)}
        rows = []
        for fn, (s, k) in plan.items():
            for status in ["survived"] * s + ["killed"] * k:
                rows += rows_of([status])
                rows[-1].update(id=f"CMP-{len(rows):08x}", function=fn)
        got = M.weakest_functions(rows)
        self.assertEqual(["a3", "b3", "c2", "alpha", "beta"], [fn for _, fn, _, _ in got])
        self.assertEqual(("src/x.c", "a3", 3, 25.0), got[0])
        paste = M.render(dict(RawGate.META, machine_minutes=1.0), rows, {}, 70.0)[0]
        self.assertIn("- Weakest functions: `a3` (x.c: 3 survived, 25 % killed), `b3` (x.c: 3 survived, 50 % killed)",
                      paste)
        self.assertNotIn("`z1`", paste.split("- Survivors")[0])
        self.assertNotIn("`clean`", paste)


class TimeFields(unittest.TestCase):
    """D-6: the time in results.json, the paste head and report.md."""

    def test_tm1_a_finished_runs_meta(self):
        run, w, m = make_run(self)
        ms = by(M.enumerate_mutants(sample()), "CMP", "pick")[:2]
        run.mutants = ms
        run.args = argparse.Namespace(preset="msvc-debug", out=str(run.out), ctest=["t\\."], exe=None, scope_text="",
                                      jobs=4, raw=True, min_rate=70.0, sample_meta=None, classify=None, base="X^",
                                      base_sha="b" * 40, excluded=None, controls=0)
        now = time.monotonic()
        run.t_start, run.t0 = now - 300, now - 120
        run.results = {}
        stopped = [{"test": "t.sample", "outcome": "fail", "seconds": 2.0, "limit": 26.25, "stopped": True}]
        with contextlib.redirect_stdout(io.StringIO()):
            run.record(ms[0], "timeout", "t.sample", "over 26 s", 90.0, [])
            run.record(ms[1], "killed", "t.sample", FAILED, 30.0, stopped)
            code = run.finish()
        self.assertEqual(0, code)
        meta = json.loads((run.out / "results.json").read_text(encoding="utf-8"))["meta"]
        self.assertGreaterEqual(meta["machine_minutes"], meta["setup_minutes"] + meta["minutes"] - 0.1)
        self.assertEqual((5.0, 3.0, 2.0), (meta["machine_minutes"], meta["setup_minutes"], meta["minutes"]))
        self.assertEqual((2.0, 1.5), (meta["worker_minutes"], meta["timeout_minutes"]))
        self.assertEqual(("X^", "b" * 40), (meta["base"], meta["base_sha"]))
        self.assertEqual({"requested": 0, "results": []}, meta["controls"])
        self.assertEqual({"t.sample"}, set(meta["time_limits"]))
        rows = json.loads((run.out / "results.json").read_text(encoding="utf-8"))["mutants"]
        self.assertEqual(stopped, rows[-1]["runs"])

    def test_tm2_the_time_line(self):
        meta = dict(RawGate.META, machine_minutes=5.0, setup_minutes=3.0, minutes=2.0, jobs=4, worker_minutes=2.0,
                    timeout_minutes=1.5)
        rows = rows_of(["killed", "timeout"])
        rows[0]["runs"] = [{"test": "t", "outcome": "fail", "seconds": 2.0, "limit": 10.0, "stopped": True}]
        self.assertIn("- Time: 5 machine minutes (setup 3, mutants 2) with 4 workers; timeouts took 1.5 of 2 worker "
                      "minutes; 1 kills stopped at a test's first failing case\n", M.render(meta, rows, {}, 70.0)[0])

    def test_tm3_a_run_made_before_110_renders_as_before(self):
        rows = rows_of(RawGate.STATUSES)
        paste, full = M.render(dict(RawGate.META, raw=True, complete=True), rows, {}, 70.0)
        for absent in ("- Time:", "- Controls:", "- Excluded:", "Weakest functions", "; base `", "## Time limits"):
            self.assertNotIn(absent, full)
        self.assertEqual(0, M.exit_code(dict(RawGate.META, complete=True), True))

    def test_tm4_the_time_limits_table(self):
        meta = dict(RawGate.META, time_limits={"t.sample": {"setup_b": 17.0, "b": 30.0, "last_limit": 42.5,
                                                            "ctest_timeout": 300.0, "stops_early": True}})
        rows = rows_of(["survived", "survived", "timeout", "killed", "killed"])
        for r, (oc, s, st) in zip(rows, [("pass", 25.0, False), ("pass", 30.0, False), ("timeout", 42.5, False),
                                         ("fail", 2.0, True), ("fail", 4.0, True)]):
            r["runs"] = [{"test": "t.sample", "outcome": oc, "seconds": s, "limit": 42.5, "stopped": st}]
        full = M.render(meta, rows, {}, 70.0)[1]
        self.assertIn("## Time limits", full)
        self.assertIn("| t.sample | 17.0 | 30.0 | 30.0 | 42.50 | 300 | 1 | yes | 2 (3.0) |", full)


class Parser(unittest.TestCase):
    def test_pa1_defaults(self):
        args = M.build_parser().parse_args(["run", "--ctest", "x"])
        self.assertEqual((2, "HEAD"), (args.controls, args.base))
        self.assertEqual("HEAD", M.build_parser().parse_args(["list"]).base)
        self.assertEqual(("X^", 0), (lambda a: (a.base, a.controls))(
            M.build_parser().parse_args(["run", "--ctest", "x", "--base", "X^", "--controls", "0"])))
        err = io.StringIO()
        with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(2, M.main(["run", "--ctest", "x", "--controls", "-1"]))
        self.assertIn("--controls", err.getvalue())

    def test_au7_audit_and_run_defaults(self):
        """[ai-tooling #112] AU-7."""
        a = M.build_parser().parse_args(["audit", "m.json"])
        self.assertEqual(("m.json", M.AUDIT_PRESET, 150, 4, 2, None, False, False, False),
                         (a.manifest, a.preset, a.sample, a.jobs, a.controls, a.base, a.no_sanitizer_pass,
                          a.no_game_dir, a.no_build))
        self.assertTrue(M.build_parser().parse_args(["audit", "m.json", "--no-sanitizer-pass"]).no_sanitizer_pass)
        for argv, word in ((["audit", "m.json", "--sample", "0"], "--sample"),
                           (["audit", "m.json", "--controls", "-1"], "--controls")):
            err = io.StringIO()
            with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(2, M.main(argv), argv)
            self.assertIn(word, err.getvalue())
        r = M.build_parser().parse_args(["run", "--ctest", "x"])
        self.assertEqual(("msvc-debug", 2, "HEAD", False), (r.preset, r.controls, r.base, r.sanitizer_pass))
        self.assertTrue(M.build_parser().parse_args(["run", "--ctest", "x", "--sanitizer-pass"]).sanitizer_pass)


# == [ai-tooling #112] ===============================================================================
FATAL_TREE = {
    "a_wrap.c": "_Noreturn void wrap2(int c)\n{\n    error_exit(3);\n}\n",  # sorted before error_exit's file
    "b_proc.c": ("_Noreturn void error_exit(int code) { proc_fatal(1, (unsigned)code, 0); }\n\n"
                 "_Noreturn void leave(int c)\n{\n    if (c) {\n        proc_fatal(2, 0, \"x\");\n    }\n"
                 "    finish(c);\n}\n\n"
                 "void report(int c)\n{\n    proc_fatal(3, c, 0);\n}\n\n"
                 "static _Noreturn void tail(int c)\n{\n    proc_fatal(3, c, 0);\n    log_it();\n}\n"),
    "c_plain.c": "void nothing(void)\n{\n    error_exit(4);\n}\n",
}

EX_SOURCE = """void f(int n, int a, int b)
{
    error_exit(0x10);
    if (n > 3) {
        n++;
    }
    proc_fatal(FATAL_PORT, 1, "x");
    if (n == 9) error_exit(7);
    error_exit(g(2));
    my_error_exit(5);
    proc_fatal(FATAL_PORT,
               4, "y");
    error_exit(a + b);
    h(6);
}
"""

FATAL_SOURCE = """int f(int x)
{
    mel_music_play(x);
    if (x > 2) {
        error_exit(5);
    }
    proc_fatal(1, 7, "x");
    x += 3;
    return x;
}
"""


def const_value(src, m):
    s, e, _ = m.edits[0]
    return src.text[s:e]


class FatalArgs(unittest.TestCase):
    """D-4, D-5: the fatal functions and the CONST mutants on their call arguments."""

    def test_fa1_the_chain_and_what_stays_out(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name, text in FATAL_TREE.items():
                (pathlib.Path(tmp) / name).write_text(text, encoding="utf-8")
            self.assertEqual(["error_exit", "proc_fatal", "wrap2"], M.fatal_functions(pathlib.Path(tmp)))

    def test_fa2_the_real_tree(self):
        self.assertEqual(["error_exit", "files_fatal_file", "files_fatal_port", "frame_fault", "particle_fault",
                          "proc_fatal", "view_fault"], M.fatal_functions())

    def split(self, text=EX_SOURCE):
        src = M.Source(text, "src/e.c")
        ms = M.enumerate_mutants(src)
        kept, counts = M.exclude_fatal_args(ms, {"src/e.c": src}, ["error_exit", "proc_fatal"])
        return src, ms, kept, counts

    def test_ex1_by_token_inside_the_parentheses(self):
        src, ms, kept, counts = self.split()
        self.assertTrue(ms)
        dropped = [m for m in ms if m not in kept]
        self.assertEqual({"CONST"}, {m.op for m in dropped})
        self.assertEqual({"0x10": 2, "1": 2, "7": 2, "2": 2, "4": 2},
                         dict(collections.Counter(const_value(src, m) for m in dropped)))
        self.assertEqual({"3": 2, "9": 2, "5": 2, "6": 2},
                         dict(collections.Counter(const_value(src, m) for m in kept if m.op == "CONST")))
        self.assertTrue([m for m in kept if m.op == "DEL" and m.line == 3])  # error_exit(0x10); deleted
        self.assertTrue([m for m in kept if m.op == "OFF" and "a + b" in m.before])
        self.assertEqual([12, 12], [m.line for m in dropped if const_value(src, m) == "4"])  # the call's second line
        self.assertEqual({"error_exit": 6, "proc_fatal": 4}, counts)
        self.assertEqual(["error_exit", "proc_fatal"], list(counts))  # most first

    def test_ex2_a_stub_line_counts_for_the_stub(self):
        text = "void f(void)\n{\n    if (mel_music_play(1) == 0) error_exit(2);\n}\n"
        src = M.Source(text, "src/e.c")
        ms = M.enumerate_mutants(src)
        self.assertTrue(ms)
        after_stubs, by_stub = M.exclude_stub_calls(ms, {"src/e.c": src}, ["mel_music_play"])
        kept, by_fatal = M.exclude_fatal_args(after_stubs, {"src/e.c": src}, ["error_exit", "proc_fatal"])
        self.assertEqual({"mel_music_play": len(ms)}, by_stub)
        self.assertEqual(([], {}), (kept, by_fatal))

    def run_cmd(self, *argv):
        sources = {"src/s.c": M.Source(FATAL_SOURCE, "src/s.c")}
        captured = {}

        def fake_scope(args):
            args.base, args.base_sha, args.scope_text = "HEAD", "0" * 40, ""
            return M.Scope(["src/s.c"]), sources

        class FakeRun:
            def __init__(self, args, mutants, srcs):
                captured.update(args=args, mutants=mutants)

            def setup(self):
                pass

            def execute(self):
                return 0

        out, err = io.StringIO(), io.StringIO()
        with mock.patch.object(M, "_scope", fake_scope), \
                mock.patch.object(M, "silent_stubs", return_value=["mel_music_play"]), \
                mock.patch.object(M, "fatal_functions", return_value=["error_exit", "proc_fatal"]), \
                mock.patch.object(M, "Run", FakeRun), contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = M.main(list(argv))
        return code, captured, out.getvalue(), err.getvalue()

    def test_ex3_run_list_and_the_excluded_line(self):
        src = M.Source(FATAL_SOURCE, "src/s.c")
        ms = M.enumerate_mutants(src)
        after, by_stub = M.exclude_stub_calls(ms, {"src/s.c": src}, ["mel_music_play"])
        kept, by_fatal = M.exclude_fatal_args(after, {"src/s.c": src}, ["error_exit", "proc_fatal"])
        self.assertEqual({"proc_fatal": 4, "error_exit": 2}, by_fatal)
        self.assertTrue(by_stub)
        code, got, _, _ = self.run_cmd("run", "--ctest", "x", "--sample", "3")
        self.assertEqual(0, code)
        self.assertEqual((len(kept), M.sample_seed(kept)),
                         (got["args"].sample_meta["population"], got["args"].sample_meta["seed"]))
        self.assertEqual((6, by_fatal, by_stub), (got["args"].excluded["fatal_args"], got["args"].excluded["by_fatal"],
                                                  got["args"].excluded["by_stub"]))
        dropped = next(m.id for m in after if m not in kept)
        code, _, _, err = self.run_cmd("run", "--ctest", "x", "--ids", dropped)
        self.assertEqual(2, code)
        self.assertIn(dropped, err)
        code, _, out, _ = self.run_cmd("list")
        self.assertEqual(0, code)
        n = sum(by_stub.values())
        self.assertIn(f"; {n} excluded on silent-stub call sites (mel_music_play {n}); 6 CONST mutants excluded on "
                      f"fatal-call arguments (proc_fatal 4, error_exit 2)", out)
        rows = rows_of(["killed"])

        def excluded(**ex):
            return [x for x in M.render(dict(RawGate.META, excluded=ex), rows, {}, 70.0)[0].splitlines()
                    if x.startswith("- Excluded")]

        self.assertEqual(["- Excluded: 7 mutants on silent-stub call sites (mel_music_play 7) and 6 CONST mutants on "
                          "fatal-call arguments (proc_fatal 6), before `--ids` and sampling (no test can see a silent "
                          "stub's call; such a constant only shapes the fatal's code or text)"],
                         excluded(by_stub={"mel_music_play": 7}, by_fatal={"proc_fatal": 6}))
        self.assertEqual(["- Excluded: 6 CONST mutants on fatal-call arguments (proc_fatal 6), before `--ids` and "
                          "sampling (such a constant only shapes the fatal's code or text)"],
                         excluded(by_stub={}, by_fatal={"proc_fatal": 6}))
        self.assertEqual([], excluded(by_stub={}, by_fatal={}))
        self.assertEqual(["- Excluded: 7 mutants on silent-stub call sites (mel_music_is_playing 4, mel_music_play 2, "
                          "mel_music_stop 1), before `--ids` and sampling (no test can see a silent stub's call)"],
                         excluded(by_stub={"mel_music_is_playing": 4, "mel_music_play": 2, "mel_music_stop": 1}))


def op_rows(spec, file="src/sample.c"):
    """Result rows from (op, status) pairs, ids <OP>-<index>."""
    return [{"id": f"{op}-{i:08x}" if op != "ADHOC" else f"ADHOC-p{i}", "op": op, "file": file, "line": i + 1,
             "function": "pick", "before": "a >= 0", "after": "a > 0", "status": status, "killed_by": "",
             "detail": "", "runs": []} for i, (op, status) in enumerate(spec)]


def rows_mutants(rows):
    return [M.Mutant(r["id"], r["op"], r["file"], r["function"], r["line"], r["line"], r["before"], r["after"], ())
            for r in rows]


class FakeInner:
    """A sanitizer pass's inner Run: captured, its setup may raise, execute sets the results it is given."""
    made: list = []
    raise_on_setup: Exception | None = None
    statuses: dict = {}

    def __init__(self, args, mutants, sources):
        self.args, self.mutants, self.sources = args, mutants, sources
        self.results, self.stop = {}, threading.Event()
        self.t_start = self.t0 = 0.0
        FakeInner.made.append(self)

    def setup(self):
        if FakeInner.raise_on_setup is not None:
            raise FakeInner.raise_on_setup

    def execute(self):
        for m in self.mutants:
            status, detail = FakeInner.statuses.get(m.id, ("survived", ""))
            self.results[m.id] = {"id": m.id, "status": status, "detail": detail, "killed_by": ""}
        return 0


class SanitizerPass(unittest.TestCase):
    """D-6: the sanitizer pass after a run."""

    def setUp(self):
        FakeInner.made, FakeInner.raise_on_setup, FakeInner.statuses = [], None, {}

    def main_run(self, rows, jobs=4, preset="msvc-debug", complete=True, green=(True, True), sources=None):
        run, _, _ = make_run(self)
        run.preset = preset
        run.args = argparse.Namespace(preset=preset, out=str(run.out), ctest=["t\\."], exe=None, scope_text="", jobs=jobs,
                                      raw=True, min_rate=70.0, sample_meta=None, classify=None, base="X^",
                                      base_sha="b" * 40, excluded=None, controls=2, ids=None, extra=None,
                                      extra_only=False, sanitizer_pass=True)
        run.mutants = rows_mutants(rows)
        if sources is not None:
            run.sources = sources
        run.rows = rows
        run.meta = dict(RawGate.META, raw=True, min_rate=70.0, complete=complete, controls={
            "requested": 2, "results": [{"index": i, "green": g, "detail": "" if g else "t: timeout"}
                                        for i, g in enumerate(green)]})
        return run

    def pass_(self, run):
        with mock.patch.object(M, "Run", FakeInner), contextlib.redirect_stdout(io.StringIO()):
            return M.sanitizer_pass(run)

    def test_sp1_what_reruns(self):
        ops = [op for op in M.OPERATORS if op != "LOOPS"]
        spec = [(op, "survived") for op in ops] + [("ADHOC", "survived"), ("CMP", "killed"), ("OFF", "timeout"),
                                                   ("LOOPS", "survived")]
        rows = op_rows(spec)
        want = [r["id"] for r in rows if r["status"] == "survived" and r["op"] in ("CMP", "OFF", "LOOP1", "LOOPE", "LOOPS")]
        self.assertEqual(5, len(want))
        self.assertEqual(want, M.sanitizer_candidates(rows))
        self.assertTrue(want[-1].startswith("LOOPS-"))
        run = self.main_run(rows)
        self.assertEqual(0, self.pass_(run))
        self.assertEqual(1, len(FakeInner.made))
        self.assertEqual(want, [m.id for m in FakeInner.made[0].mutants])

    def test_sp2_the_inner_run(self):
        src = sample()
        rows = op_rows([("CMP", "killed"), ("CMP", "survived"), ("OFF", "survived")], file="src/b.c")
        run = self.main_run(rows, sources={"src/a.c": src, "src/b.c": src})
        self.assertEqual(0, self.pass_(run))
        inner = FakeInner.made[0]
        self.assertEqual((M.SANITIZER_PRESET, str(run.out / "sanitizer"), 0, ["src/b.c"], ["t\\."]),
                         (inner.args.preset, inner.args.out, inner.args.controls, list(inner.sources),
                          inner.args.ctest))
        self.assertEqual([rows[1]["id"], rows[2]["id"]], [m.id for m in inner.mutants])
        self.assertEqual(f"{rows[1]['id']},{rows[2]['id']}", inner.args.ids)
        for (jobs, n), want in (((4, 1), 1), ((4, 2), 2), ((4, 3), 2), ((1, 3), 1)):
            FakeInner.made = []
            rows = op_rows([("CMP", "survived")] * n)
            self.pass_(self.main_run(rows, jobs=jobs))
            self.assertEqual(want, FakeInner.made[0].args.jobs, (jobs, n))

    def test_sp3_counting_marks_and_rates(self):
        rows = op_rows([("CMP", "killed")] * 6 + [("CMP", "survived"), ("OFF", "survived"), ("LOOP1", "survived"),
                                                    ("LOOPS", "survived")])
        a, b, c, d = (r["id"] for r in rows[6:])
        asan = "==4242==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x00a1 at pc 0x7ff"
        FakeInner.statuses = {a: ("killed", asan), b: ("killed", "[  FAILED  ] a.b (1ms)"), c: ("timeout", "over 30 s")}
        run = self.main_run(rows)
        self.assertEqual(0, self.pass_(run))
        san = run.meta["sanitizer"]
        self.assertEqual(("ran", [a, b, c, d], {a: asan, b: "[  FAILED  ] a.b (1ms)"}, 1, [c], [d]),
                         (san["status"], san["rerun"], san["killed"], san["with_report"], san["timeout"],
                          san["survived"]))
        data = json.loads((run.out / "results.json").read_text(encoding="utf-8"))
        self.assertEqual(san, data["meta"]["sanitizer"])
        self.assertEqual(rows, data["mutants"])
        paste = (run.out / "survivors.md").read_text(encoding="utf-8")
        self.assertIn("- Raw kill rate 60.0 % (6 of the 10 mutants", paste)  # the main rate stays
        self.assertIn("4 rerun, 2 killed (1 with a sanitizer report), 1 timed out, 1 still survive; raw kill rate "
                      "with these kills 80.0 % (8 of 10)", paste)
        line = {r: next(x for x in paste.splitlines() if f"`{r}`" in x) for r in (a, b, c, d)}
        self.assertTrue(line[a].endswith(f" — sanitizer pass: killed (`{asan}`)"))
        self.assertTrue(line[b].endswith(" — sanitizer pass: killed (`[  FAILED  ] a.b (1ms)`)"))
        self.assertTrue(line[c].endswith(" — sanitizer pass: timed out (not counted)"))
        self.assertNotIn("sanitizer pass", line[d])

    def test_sp4_skips_build_no_inner_run(self):
        survivor = op_rows([("CMP", "killed"), ("CMP", "survived")])
        cases = [(self.main_run(survivor, preset=M.SANITIZER_PRESET), "skipped: the run's own preset is clang-cl-asan-ubsan"),
                 (self.main_run(op_rows([("CMP", "killed"), ("EQ", "survived"), ("ADHOC", "survived")])), "none to rerun"),
                 (self.main_run(survivor, complete=False), "skipped: "),
                 (self.main_run(survivor, green=(True, False)), "skipped: ")]
        for run, status in cases:
            self.assertEqual(0, self.pass_(run))
            self.assertTrue(run.meta["sanitizer"]["status"].startswith(status), run.meta["sanitizer"]["status"])
            self.assertIn(f"- Sanitizer pass: {status}", (run.out / "survivors.md").read_text(encoding="utf-8"))
        self.assertEqual([], FakeInner.made)

    def test_sp5_inner_setup_errors(self):
        rows = op_rows([("CMP", "killed"), ("CMP", "survived")])
        for error, code, status in ((M.SetupError("the unmodified baseline is not green", 3), 3,
                                     "not green: the unmodified baseline is not green"),
                                    (M.SetupError("no compile command", 2), 2, "setup error: no compile command")):
            FakeInner.raise_on_setup = error
            run = self.main_run(rows)
            self.assertEqual(code, self.pass_(run))
            self.assertEqual(status, run.meta["sanitizer"]["status"])
            data = json.loads((run.out / "results.json").read_text(encoding="utf-8"))
            self.assertEqual(rows, data["mutants"])
            self.assertEqual(status, data["meta"]["sanitizer"]["status"])

    def test_sp6_the_kill_detail_prefers_a_sanitizer_line(self):
        asan = ("[==========] Running 2 test cases.\n=================================================================\n"
                "==4242==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x00a1 at pc 0x7ff\n"
                "WRITE of size 1 at 0x00a1 thread T0\nShadow byte legend (one shadow byte represents 8 application "
                "bytes):\n  Addressable:           00\n  Heap left redzone:       fa\n"
                "SUMMARY: AddressSanitizer: stack-buffer-overflow x.c:3 in f\n")
        ubsan = "[ RUN      ] a.b\nx.c:3:5: runtime error: signed integer overflow: 2147483647 + 1\n[  FAILED  ] a.b\n"
        ubsan_path = ("C:\\s\\tmp\\o\\sanitizer\\workers\\w1\\src\\0\\world.c:503:26: runtime error: index 6 out of "
                      "bounds for type 'const uint8_t[6]'\n")
        for out, want in ((asan, "==4242==ERROR: AddressSanitizer: stack-buffer-overflow on address 0x00a1 at pc 0x7ff"),
                          (ubsan, "x.c:3:5: runtime error: signed integer overflow: 2147483647 + 1"),
                          (ubsan_path, "world.c:503:26: runtime error: index 6 out of bounds for type 'const uint8_t[6]'"),
                          ("[ RUN      ] a.b\n[  FAILED  ] a.b\n", "[  FAILED  ] a.b")):
            run, w, m = make_run(self)
            fake_build(w)
            with mock.patch.object(M, "run_proc", return_value=(1, out, 1.0, False)):
                self.assertEqual(("killed", "t.sample", want), w.attempt(m))

    def test_sp7_off_without_the_option(self):
        code, got, out, _ = FatalArgs.run_cmd(self, "run", "--ctest", "x")
        self.assertEqual(0, code)
        self.assertFalse(got["args"].sanitizer_pass)
        with mock.patch.object(M, "sanitizer_pass", return_value=0) as sp:
            FatalArgs.run_cmd(self, "run", "--ctest", "x")
            sp.assert_not_called()
            FatalArgs.run_cmd(self, "run", "--ctest", "x", "--sanitizer-pass")
            self.assertEqual(1, sp.call_count)
        run, _, m = make_run(self)
        run.args = argparse.Namespace(preset="msvc-debug", out=str(run.out), ctest=["t\\."], exe=None, scope_text="",
                                      jobs=4, raw=True, min_rate=70.0, sample_meta=None, classify=None, base="X^",
                                      base_sha="b" * 40, excluded=None, controls=0)
        run.t_start = run.t0 = time.monotonic()
        with contextlib.redirect_stdout(io.StringIO()):
            run.record(m, "survived", "", "", 1.0, [])
            run.finish()
        meta = json.loads((run.out / "results.json").read_text(encoding="utf-8"))["meta"]
        self.assertNotIn("sanitizer", meta)
        self.assertNotIn("audit", meta)
        self.assertNotIn("Sanitizer pass", (run.out / "survivors.md").read_text(encoding="utf-8"))


AUDIT_MODULES = [{"name": "world.records", "files": ["src/game/world/world.c"], "ctest": ["world\\.records"]},
                 {"name": "title.menu", "files": ["src/game/title/title_menu.c", "src/game/title/title.c"],
                  "ctest": ["title\\.menu"]}]


def module_meta(name, **extra):
    return dict(RawGate.META, raw=True, min_rate=90.0, complete=True, audit=name, machine_minutes=3.5,
                controls={"requested": 2, "results": [{"index": 0, "green": True}, {"index": 1, "green": True}]},
                **extra)


def write_module(ns, meta, rows):
    """What a module's run leaves in its --out: results.json and survivors.md (returned)."""
    out = pathlib.Path(ns.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / "results.json").write_text(json.dumps({"meta": meta, "mutants": rows}), encoding="utf-8")
    paste = M.render(meta, rows, {}, meta["min_rate"])[0]
    (out / "survivors.md").write_text(paste, encoding="utf-8")
    return paste


def fake_module(code, stopped=False):
    stop = threading.Event()
    if stopped:
        stop.set()
    return code, types.SimpleNamespace(stop=stop)


class Audit(unittest.TestCase):
    """D-7: the audit."""

    def audit(self, data, outcomes=(), *argv, raw_manifest=None):
        """(exit, run_module's namespaces, stderr, summary.md or None, summary.json or None)."""
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "m.json"
            path.write_text(raw_manifest if raw_manifest is not None else json.dumps(data), encoding="utf-8")
            out = pathlib.Path(tmp) / "audit"
            calls = []

            def run_module(ns):
                calls.append(ns)
                o = outcomes[len(calls) - 1]
                if isinstance(o, Exception):
                    raise o
                return o(ns) if callable(o) else o

            err = io.StringIO()
            argv = list(argv) if "--out" in argv else ["--out", str(out), *argv]
            with mock.patch.object(M, "run_module", run_module), contextlib.redirect_stdout(io.StringIO()), \
                    contextlib.redirect_stderr(err):
                code = M.main(["audit", str(path), *argv])
            md = (out / "summary.md").read_text(encoding="utf-8") if (out / "summary.md").is_file() else None
            js = json.loads((out / "summary.json").read_text(encoding="utf-8")) if (out / "summary.json").is_file() else None
            return code, calls, err.getvalue(), md, js, out

    def test_au1_manifest_errors(self):
        good = {"base": "HEAD", "modules": AUDIT_MODULES}
        mod = dict(AUDIT_MODULES[0])
        cases = [
            (None, "[1, 2", "not JSON"),
            ([1, 2], None, "JSON object"),
            ({"base": "HEAD"}, None, "modules is missing or empty"),
            ({"base": "HEAD", "modules": []}, None, "modules is missing or empty"),
            ({"base": "HEAD", "modules": [{k: v for k, v in mod.items() if k != "name"}]}, None, "no name"),
            ({"base": "HEAD", "modules": [{k: v for k, v in mod.items() if k != "files"}]}, None, "no files"),
            ({"base": "HEAD", "modules": [{"name": "a", "files": mod["files"]}]}, None, "neither ctest nor exe"),
            ({"base": "HEAD", "modules": [mod, mod]}, None, "duplicate name 'world.records'"),
            ({"base": "HEAD", "modules": [dict(mod, name="a/b")]}, None, "'a/b'"),
            ({"base": "HEAD", "modules": [dict(mod, file=["x.c"])]}, None, "unknown key file"),
            ({"base": "HEAD", "modules": [dict(mod, files=["src/engine/proc/proc.h"])]}, None, "only .c files"),
            ({"base": "HEAD", "modules": [dict(mod, files=["src/no_such.c"])]}, None, "no such file: src/no_such.c"),
            ({"modules": AUDIT_MODULES}, None, "no base"),
        ]
        for data, raw, word in cases:
            code, calls, err, md, _, _ = self.audit(data, raw_manifest=raw)
            self.assertEqual((2, []), (code, calls), word)
            self.assertIn(word, err, word)
            self.assertIsNone(md)
        code, calls, err, _, _, _ = self.audit(good, (), "--out", str(REPO / "tools" / "audit_out"))
        self.assertEqual((2, []), (code, calls))
        self.assertIn("--out must lie under", err)
        code, calls, _, md, js, _ = self.audit(good, [fake_module(0), fake_module(0)], "--base", "HEAD~1")
        self.assertEqual(0, code)
        self.assertEqual(("HEAD~1", M.resolve_base("HEAD~1")), (js["base"], js["base_sha"]))
        self.assertEqual([M.resolve_base("HEAD~1")] * 2, [ns.base for ns in calls])
        self.assertIn(f"base `HEAD~1` ({M.resolve_base('HEAD~1')[:12]})", md)

    def test_au2_the_module_runs(self):
        code, calls, _, _, _, out = self.audit({"base": "HEAD", "modules": AUDIT_MODULES},
                                               [fake_module(0), fake_module(0)])
        self.assertEqual((0, 2), (code, len(calls)))
        sha = M.resolve_base("HEAD")
        for ns, mod in zip(calls, AUDIT_MODULES):
            self.assertEqual((M.AUDIT_PRESET, 150, True, mod["name"], True, sha, str(out.resolve() / mod["name"]), 2, 4,
                              True, mod["files"], mod["ctest"], None),
                             (ns.preset, ns.sample, ns.raw, ns.audit, ns.changed_functions, ns.base, ns.out, ns.controls,
                              ns.jobs, ns.sanitizer_pass, ns.files, ns.ctest, ns.exe))
        _, calls, _, _, _, _ = self.audit({"base": "HEAD", "modules": AUDIT_MODULES}, [fake_module(0), fake_module(0)],
                                          "--no-sanitizer-pass", "--preset", "msvc-release", "--sample", "20")
        self.assertEqual([(False, "msvc-release", 20)] * 2, [(ns.sanitizer_pass, ns.preset, ns.sample) for ns in calls])

    def test_au3_module_outcomes_and_the_exit(self):
        def low_rate(ns):  # a module's real exit at a raw rate of 10 %: no gate
            meta = module_meta(ns.audit)
            rows = rows_of(["killed"] + ["survived"] * 9)
            write_module(ns, meta, rows)
            return M.exit_code(meta, M.summarize(rows, {}, 90.0, True)["gate"]), types.SimpleNamespace(stop=threading.Event())

        data = {"base": "HEAD", "modules": AUDIT_MODULES}
        cases = [
            ([fake_module(0), fake_module(0)], 0),
            ([fake_module(0), low_rate], 0),
            ([fake_module(3), fake_module(0)], 3),
            ([M.SetupError("baseline red", 3), fake_module(0)], 3),
            ([M.SetupError("no compile command", 2), fake_module(0)], 2),
            ([fake_module(1), fake_module(0)], 1),
            ([fake_module(1), M.SetupError("x", 2)], 2),
            ([fake_module(1), fake_module(3)], 3),
            ([M.NoMutant("the scope has no mutant"), fake_module(0)], 0),
        ]
        for outcomes, want in cases:
            code, calls, _, md, js, _ = self.audit(data, outcomes)
            self.assertEqual((want, 2), (code, len(calls)), outcomes)
            self.assertEqual(want, js["exit"])
        _, _, _, md, js, _ = self.audit(data, [M.NoMutant("the scope has no mutant"), fake_module(0)])
        self.assertEqual("no mutant", js["modules"][0]["outcome"])
        self.assertIn("| world.records | no mutant |", md)
        _, _, _, md, js, _ = self.audit(data, [M.SetupError("no compile command", 2), fake_module(0)])
        self.assertIn("no compile command", js["modules"][0]["outcome"])

    def test_au4_an_interrupted_module_ends_the_audit(self):
        code, calls, err, md, js, _ = self.audit({"base": "HEAD", "modules": AUDIT_MODULES},
                                                 [fake_module(1, stopped=True), fake_module(0)])
        self.assertEqual((1, 1), (code, len(calls)))
        self.assertEqual(["interrupted", "not run"], [m["outcome"] for m in js["modules"]])
        self.assertIn("| title.menu | not run |", md)
        self.assertIn("interrupted", err)

    def test_au5_the_summary(self):
        pastes = {}

        def module_a(ns):  # ten functions with one survivor each, the last one's kill rate the highest
            rows = []
            for k in range(10):
                for status in ["survived"] + ["killed"] * (k + 1):
                    rows += rows_of([status])
                    rows[-1].update(id=f"CMP-{len(rows):08x}", function=f"fa{k}", file="src/game/world/world.c")
            meta = module_meta(ns.audit, sample={"requested": 150, "size": len(rows), "population": 1687,
                                                 "seed": 3760089387})
            pastes[ns.audit] = write_module(ns, meta, rows)
            return 0, types.SimpleNamespace(stop=threading.Event())

        def module_b(ns):
            rows = rows_of(["survived", "survived", "survived", "killed", "timeout"])
            for r in rows:
                r.update(function="only_b", file="src/game/title/title.c")
            meta = module_meta(ns.audit, sample={"requested": 150, "size": 5, "population": 5, "seed": 7},
                               sanitizer={"status": "ran", "preset": M.SANITIZER_PRESET, "rerun": [r["id"] for r in rows[:3]],
                                          "killed": {rows[0]["id"]: "==1==ERROR: AddressSanitizer: x"}, "with_report": 1,
                                          "timeout": [], "survived": [r["id"] for r in rows[1:3]], "other": {},
                                          "machine_minutes": 1.5})
            pastes[ns.audit] = write_module(ns, meta, rows)
            return 0, types.SimpleNamespace(stop=threading.Event())

        code, _, _, md, js, _ = self.audit({"base": "HEAD", "modules": AUDIT_MODULES}, [module_a, module_b])
        self.assertEqual(0, code)
        sha = M.resolve_base("HEAD")
        self.assertIn(f"preset `{M.AUDIT_PRESET}`; base `HEAD` ({sha[:12]})", md)
        self.assertIn(f"- Time: {js['machine_minutes']:g} machine minutes for the whole command", md)
        self.assertRegex(md, r"\| world\.records \| ran \| `world\\\.records` \| 1687 \| 65 \(3760089387\) \| 55 \(0\) \| "
                             r"10 \| 0 / 0 / 0 \| 84\.6 % \| off \| 2 of 2 green \| [0-9.]+ \|")
        self.assertRegex(md, r"\| title\.menu \| ran \| `title\\\.menu` \| 5 \| 5 \(7\) \| 2 \(1\) \| 3 \| 0 / 0 / 0 \| "
                             r"40\.0 % \| 1 of 3 killed \(1 with a report\), 0 timed out; 1\.5 min \| 2 of 2 green \| [0-9.]+ \|")
        weak = md.split("### Weakest functions across the scope")[1].split("\n## ")[0]
        listed = re.findall(r"- `(\w+)`", weak)
        self.assertEqual(10, len(listed))
        self.assertEqual("only_b", listed[0])  # a function of the second module only
        self.assertNotIn("fa9", listed)  # the 11th: one survivor and the highest kill rate
        for name in ("world.records", "title.menu"):
            section = md.split(f"\n## {name}\n")[1].split("\n## ")[0]
            self.assertTrue(pastes[name].startswith("**Mutation**"))
            self.assertEqual(pastes[name].rstrip("\n"), section.strip("\n"))
        self.assertNotIn("gate", md.lower())
        self.assertEqual((M.AUDIT_PRESET, "HEAD", sha, 0), (js["preset"], js["base"], js["base_sha"], js["exit"]))
        a, b = js["modules"]
        self.assertEqual((1687, 65, 3760089387, 55, 10, 84.6, "2 of 2 green"),
                         (a["population"], a["sample"], a["seed"], a["killed"], a["survived"], a["rate"], a["controls"]))
        self.assertEqual((5, 2, 1, 3, 40.0, "ran"), (b["population"], b["killed"], b["timeout"], b["survived"], b["rate"],
                                                      b["sanitizer"]["status"]))
        self.assertEqual(listed, [w["function"] for w in js["weakest"]])

    def test_au6_a_modules_meta_has_no_gate(self):
        meta = module_meta("world.records")
        rows = rows_of(["killed"] + ["survived"] * 9)
        paste = M.render(meta, rows, {}, 90.0)[0]
        self.assertIn("- Raw kill rate 10.0 % (1 of the 10 mutants that were killed or survived; raw: no survivor is "
                      "classified and none is excluded as equivalent)\n", paste)
        self.assertNotIn("gate", paste)
        self.assertEqual(0, M.exit_code(meta, M.summarize(rows, {}, 90.0, True)["gate"]))
        with tempfile.TemporaryDirectory() as tmp:
            (pathlib.Path(tmp) / "results.json").write_text(json.dumps({"meta": meta, "mutants": rows}), encoding="utf-8")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(0, M.main(["report", tmp]))
        self.assertEqual(1, M.exit_code(dict(meta, audit=None), False))  # the same rows of a run with a gate


@unittest.skipUnless(shutil.which("clang"), "clang is not on PATH: the clang tier skips (no evidence)")
class Clang(unittest.TestCase):
    """Every mutant of SAMPLE compiles; the loop mutants do what their names say."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.dir = pathlib.Path(cls.tmp.name)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def build_run(self, text: str, name: str) -> str:
        c = self.dir / f"{name}.c"
        exe = self.dir / f"{name}.exe"
        c.write_text(text, encoding="utf-8")
        r = subprocess.run(["clang", "-std=c17", "-w", str(c), "-o", str(exe)], capture_output=True, text=True)
        self.assertEqual(0, r.returncode, r.stderr)
        r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
        self.assertEqual(0, r.returncode)
        return r.stdout

    def test_original_output(self):
        self.assertEqual("1 2 3 |abc|0 1 2 3 |1 2 3 |3 2\n", self.build_run(SAMPLE, "original"))

    @unittest.skipUnless(os.name == "nt", "the hook is Windows-only")
    def test_hk3_the_hook_makes_stdout_unbuffered(self):
        """[ai-tooling #110] D-11: the probe, piped, prints its values before its stderr marker only with the hook."""
        probe = self.dir / "probe.c"
        probe.write_text(M.PROBE_C, encoding="utf-8")
        got = {}
        for hook in (True, False):
            exe = self.dir / f"probe{int(hook)}.exe"
            sources = [str(probe)] + ([str(M.HOOK_SOURCE)] if hook else [])
            r = subprocess.run(["clang", "-w", *sources, "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(0, r.returncode, r.stderr)
            r = subprocess.run([str(exe)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
            got[hook] = M.probe_values(r.stdout.decode("utf-8", "replace"))
            self.assertIsNotNone(got[hook], r.stdout)
        self.assertEqual(M.NO_DIALOG_MODE, got[True][0] & M.NO_DIALOG_MODE)
        self.assertEqual((True, False), (got[True][2], got[False][2]))

    def test_every_mutant_compiles(self):
        ms = mutants()
        self.assertTrue(ms)
        failures = []
        for m in ms:
            c = self.dir / "m.c"
            c.write_text(m.apply(SAMPLE), encoding="utf-8")
            r = subprocess.run(["clang", "-std=c17", "-fsyntax-only", "-w", str(c)], capture_output=True, text=True)
            if r.returncode != 0:
                failures.append(f"{m.id} {m.describe()}: {r.stderr.strip()[:200]}")
        self.assertEqual([], failures)

    def test_loop_mutants_do_what_they_say(self):
        expect = {  # function: (LOOP1, LOOPE, LOOPS) segments of the output
            "walk": ("1 ", "1 2 ", "2 3 "),
            "chars": ("a", "ab", "bc"),
            "counted": ("0 ", "0 1 2 ", "1 2 3 "),
            "freeing": ("1 ", "1 2 ", "2 3 "),
        }
        order = ["walk", "chars", "counted", "freeing"]
        ms = mutants()
        for fn, segments in expect.items():
            for op, segment in zip(("LOOP1", "LOOPE", "LOOPS"), segments):
                found = by(ms, op, fn)
                self.assertEqual(1, len(found), (fn, op))
                out = self.build_run(found[0].apply(SAMPLE), f"{fn}_{op}")
                self.assertEqual(segment, out.split("|")[order.index(fn)], (fn, op, out))


if __name__ == "__main__":
    unittest.main()
