# [DR-1.0.1 #47] [DR-1.0.1 #61] [DR-1.0.1 #289] [DR-1.0.1 #378]
"""Unit tests for tools/port_scenario.py (TA-1.0.1.1 §4.10, §8; coding plan CP_47 §4; TA-1.0.1.2 §4.6, AD-15:
coding plan CP_61 §4; [DR-1.0.1 #195] TA-1.0.1.7 §4.8, AD-11, save/'s empty folders: coding plan CP_195 §4,
SB-1-SB-5; [DR-1.0.1 #202] TA-1.0.1.1 §4.10 as amended for #199, #201 and #202, the start-up waits and U§4.11's
frame-count rule: coding plan CP_202 §4, WT, FR, EV, RG, SD, FN and RP rows; [DR-1.0.1 #289] TA-1.0.1.1 §4.10 as
amended for #289, the disagreeing waits, the mixed traced run, the main run's path and the order differences:
coding plan CP_289 §4, DW, MT, MP, OD and RR rows; [DR-1.0.1 #378] TA-1.0.1.12 §4.9, AD-13, the music comparison:
coding plan CP_378 §4, ME, PL, PF, MC and MX rows).

The module under test is loaded from $PORT_SCENARIO_UNDER_TEST (default tools/port_scenario.py) with its
REPO and SJ_DECOMP set to the real tree, so a mutant copy runs against the same inputs. Each case then
points SJ_DECOMP and run_game.ORIGINAL at fake roots in its own folder (review cycle 1), so that a path
check a mutant drops can never act on SJ_decomp, the GOG folder or a drive root. The oracle for the
schedule is SJ_decomp's own dosbox_trace.Tracer, stepped with its I/O faked (TracerModel). The tests read
SJ_decomp (tools, scenarios, work/game, traces) and the msvc-debug build; without them a case skips with
a message, and without SJ_decomp's tools, Pillow or numpy the whole module does.
"""
from __future__ import annotations

import gzip
import hashlib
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
import time
import unittest
from contextlib import redirect_stderr, redirect_stdout
from unittest import mock

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
SCENARIOS = SJD / "tools" / "scenarios"
UNDER_TEST = pathlib.Path(os.environ.get("PORT_SCENARIO_UNDER_TEST") or REPO / "tools" / "port_scenario.py")
BUILD = REPO / "build" / "msvc-debug" / "bin"
MAX_TICK = 4294967295

ps = dt = ctl = sd = rg = None
REAL_SEAMS: dict = {}
TracerModel = None
SJD_STATUS = None

# the ORACLE block (CP_47 §4): the original's --fast run of cp_esc, and play with outcomes (1, 2, 1, 3);
# [DR-1.0.1 #202] WT-8: each gets its start-up wait after its sync, its last until's tick less 9 and 3
# ([DR-1.0.1 #226] SF3's margin 3: TA-1.0.1.8 AD-16)
CP_ESC_UNTILS = [(157, 2000000, True), (237, 0, True), (259, 3295530, True), (268, 2000000, True),
                 (295, 6000000, True)]
PLAY_UNTILS = [(157, 2000000, True), (333, 4000000, True), (342, 2000000, True), (369, 6000000, True)]
SHA = {"intro": "c802478321a57f408c7790287d628fb1d24ddcb3e6925cacee38ad79dd0303f9",
       "cp_esc": "3fdb02fa21745ee46d3caef0c706a5210ca22eef6133f4171c8aae0c94917250",
       "play": "3a5adcc58dfd23fc17cd17a619fcf115698138f64a1dd497acd7c3df6306d6f0"}
CP_ESC_SCRIPT = """\
# scenario cp_esc, sha256 3fdb02fa21745ee46d3caef0c706a5210ca22eef6133f4171c8aae0c94917250
# untils: the original's --fast run
# GD:PD-8: 4 steps after key p left out
start SJ
clock 08:00:00 06-01-1993
at 55 keydown 39
at 57 keyup 39
at 98 keydown 39
at 100 keyup 39
at 141 keydown 39
at 143 keyup 39
at 157 shot title_menu
at 157 keydown 19
at 159 keyup 19
sync 1 259
wait 1 game_run 283
at 331 shot bow_view
end 331
"""
INTRO_SCRIPT = """\
# scenario intro, sha256 c802478321a57f408c7790287d628fb1d24ddcb3e6925cacee38ad79dd0303f9
# untils: provisional, each at its max (no original run)
start SJ
clock 08:00:00 06-01-1993
at 91 shot t05_start
at 273 shot t15_intro
at 455 shot t25_title_sequence
at 1175 shot title_menu
at 1175 keydown 01
at 1177 keyup 01
end 1546
"""
# review cycle 1: cp_esc without an original's run; each until at its max, the until-exe SF3 no switch
CP_ESC_PROVISIONAL = """\
# scenario cp_esc, sha256 3fdb02fa21745ee46d3caef0c706a5210ca22eef6133f4171c8aae0c94917250
# untils: provisional, each at its max (no original run)
# GD:PD-8: 4 steps after key p left out
start SJ
clock 08:00:00 06-01-1993
at 55 keydown 39
at 57 keyup 39
at 98 keydown 39
at 100 keyup 39
at 141 keydown 39
at 143 keyup 39
at 1228 shot title_menu
at 1228 keydown 19
at 1230 keyup 19
at 3161 shot bow_view
end 3161
"""
PLAY_SCRIPT = """\
# scenario play, sha256 3a5adcc58dfd23fc17cd17a619fcf115698138f64a1dd497acd7c3df6306d6f0
# untils: the original's --fast run
# GD:PD-8: 7 steps after key p left out
start SJ
clock 08:00:00 06-01-1993
at 55 keydown 39
at 57 keyup 39
at 98 keydown 39
at 100 keyup 39
at 141 keydown 39
at 143 keyup 39
at 157 shot title_menu
at 157 keydown 19
at 159 keyup 19
sync 1 333
wait 1 game_run 357
at 405 shot bow_view
end 405
"""

FAKE_PORT = r'''# a fake port for tools/tests/test_port_scenario.py: follows the JSON plan beside it
import hashlib, json, os, pathlib, shutil, sys, time
here = pathlib.Path(__file__)
plan = json.loads(here.with_suffix(".json").read_text(encoding="utf-8"))
argv = sys.argv[1:]
here.with_suffix(".record.json").write_text(json.dumps({"argv": argv, "cwd": os.getcwd(), "pid": os.getpid()}),
                                            encoding="utf-8")
def value(opt):
    return pathlib.Path(argv[argv.index(opt) + 1])
# [DR-1.0.1 #114] each call is logged with the --data tree it found; plan["calls"][n] overrides the plan's keys
# for the n-th call
log = here.with_suffix(".log.jsonl")
n = len(log.read_text(encoding="utf-8").splitlines()) if log.exists() else 0
calls = plan.get("calls", [])
plan.update(calls[n] if n < len(calls) else {})
# [DR-1.0.1 #202] a `frames <n>` line in the script applies plan["by_frames"][str(n)] after calls
for line in (value("--replay").read_text(encoding="ascii").splitlines() if value("--replay").is_file() else []):
    if line.startswith("frames "):
        plan.update(plan.get("by_frames", {}).get(line.split()[1], {}))
data = {p.relative_to(value("--data")).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted(value("--data").rglob("*")) if p.is_file()} if value("--data").is_dir() else None
with open(log, "a", encoding="utf-8") as f:
    f.write(json.dumps({"argv": argv, "data": data}) + "\n")
# [DR-1.0.1 #114] plan["pictures"]: each shot line's files are <pictures>/<tick>.{png,idx,pal} (or the stem
# plan["alt"][name] gives), less plan["skip"]; replay.json records each at its tick (plan["ticks"][name]), ok
# unless named in plan["not_ok"], and ends at the script's end tick, unless plan["no_replay"]; [DR-1.0.1 #202] its
# switches, flushes and end from the plan, waits []
if "pictures" in plan:
    shots, end = [], 0
    for line in value("--replay").read_text(encoding="ascii").splitlines():
        p = line.split()
        if p and p[0] == "end":
            end = int(p[1])
        if len(p) == 4 and p[0] == "at" and p[2] == "shot":
            stem = str(plan.get("alt", {}).get(p[3], p[1]))
            for ext in (".png", ".idx", ".pal"):
                src = pathlib.Path(plan["pictures"]) / (stem + ext)
                if p[3] + ext not in plan.get("skip", []) and src.is_file():
                    (value("--out") / "shots").mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(src, value("--out") / "shots" / (p[3] + ext))
            shots.append({"name": p[3], "tick": plan.get("ticks", {}).get(p[3], int(p[1])),
                          "ok": p[3] not in plan.get("not_ok", [])})
    if not plan.get("no_replay"):
        (value("--out") / "replay.json").write_text(json.dumps(
            {"end": plan.get("end", "end"), "tick": end, "exit_code": 0, "fatal": None,
             "switches": plan.get("switches", []), "waits": [], "flushes": plan.get("flushes", []), "shots": shots,
             "collects": []}) + "\n", encoding="ascii")
for base, files in (("--out", plan.get("files", {})), ("--data", plan.get("data_files", {}))):
    for rel, data in files.items():
        p = value(base) / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(bytes.fromhex(data))
for rel in plan.get("dirs", []):
    (value("--out") / rel).mkdir(parents=True, exist_ok=True)
# [DR-1.0.1 #61] a port that touches the installation
for rel, data in plan.get("install_files", {}).items():
    p = value("--install") / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_bytes(bytes.fromhex(data))
for rel in plan.get("install_remove", []):
    (value("--install") / rel).unlink()
sys.stdout.buffer.write(bytes.fromhex(plan.get("stdout", "")))
sys.stdout.buffer.flush()
sys.stderr.buffer.write(bytes.fromhex(plan.get("stderr", "")))
sys.stderr.buffer.flush()
time.sleep(plan.get("sleep", 0))
sys.exit(plan.get("exit", 1))
'''


# -- module setup ----------------------------------------------------------------------------------
def git_status() -> str:
    return subprocess.run(["git", "-C", str(SJD), "status", "--porcelain"], capture_output=True, check=True,
                          text=True).stdout


def setUpModule() -> None:  # noqa: N802 - unittest's name
    global ps, dt, ctl, sd, rg, TracerModel, SJD_STATUS
    if not (SJD / "tools" / "dosbox_trace.py").is_file():
        raise unittest.SkipTest(f"SJ_decomp's tools not found at {SJD / 'tools'}")
    try:
        import numpy  # noqa: F401, PLC0415
        import PIL  # noqa: F401, PLC0415
    except ImportError as exc:
        raise unittest.SkipTest(f"Pillow and numpy are needed: {exc}") from exc
    if shutil.which("git"):
        SJD_STATUS = git_status()
    spec = importlib.util.spec_from_file_location("port_scenario_under_test", UNDER_TEST)
    ps = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = ps  # dataclasses look their module up
    spec.loader.exec_module(ps)
    ps.REPO, ps.SJ_DECOMP = REPO, SJD
    REAL_SEAMS["trace_map_functions"] = ps.trace_map_functions
    d = ps.load_decomp()
    dt, ctl, sd, rg = d.dt, d.ctl, d.sd, d.rg
    TracerModel = model_class()


def tearDownModule() -> None:  # noqa: N802
    if SJD_STATUS is not None:
        assert git_status() == SJD_STATUS, "a tracked SJ_decomp file changed (TA-1.0.1.1 AD-15)"


# -- helpers ---------------------------------------------------------------------------------------
def sha(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


class FakeSession:
    """Tracer's DOSBox-X session: records codes and shots at the model's tick."""

    def __init__(self, model):
        self.model, self.proc = model, None

    def scancode(self, code):
        self.model.events.append((self.model.tick_count, self.model.cur, "code", code))

    def screenshot(self, name):
        self.model.events.append((self.model.tick_count, self.model.cur, "shot", name))
        return self.model.path(name + ".bin")

    def exec(self, command):
        return []

    def quit(self):
        pass


def model_class():
    class Model(dt.Tracer):
        """dosbox_trace.Tracer stepping a --fast run with its I/O faked: the i-th until is met after
        outcomes[i] checks (None: never), so Tracer.until itself writes the untils records."""

        def __init__(self, sc, outcomes, outdir):
            super().__init__(sc, str(outdir), log=lambda m: None, fast=True)
            self.session = FakeSession(self)
            self.outcomes, self.events, self.cur = list(outcomes), [], -1
            self.current_exe, self.ticks = sc["exe"], 0
            self._left, self._u = None, None

        def fast_ticks(self, n):
            self.tick_count += n
            return True

        def collect_now(self, name):
            self.events.append((self.tick_count, self.cur, "collect", name))

        def memdump(self, name):
            pass

        def until(self, u, exe_only=False):
            i = len(self.untils)
            self._left, self._u = (self.outcomes[i] if i < len(self.outcomes) else None), u
            super().until(u, exe_only)

        def which_exe(self):
            if self._left == 0:
                self.current_exe = self._u["exe"]
            else:
                self.current_exe = "NONE"
                if self._left:
                    self._left -= 1
            return self.current_exe

        def read_value(self, seg, off, size):
            v = self._u["value"]
            return {"==": v, ">=": v, "<=": v, "!=": v + 1, ">": v + 1, "<": v - 1}[self._u["op"]]

        def play(self):
            for i, (op, args) in enumerate(self.sc["steps"]):
                if self.exited and op != "mark":
                    continue
                self.cur = i
                self.step(op, args)
            self.events.append((self.tick_count, len(self.sc["steps"]), "end", None))
            return self

        def untils_records(self):
            return [(r["tick"], r["after"], r["ok"]) for r in self.untils]

        def lines(self, cut=None):
            out = []
            for tick, step, kind, value in self.events:
                if cut and cut[0] < step < cut[1]:
                    continue
                if kind == "code":
                    out.append(f"at {tick} " + (f"keyup {value & 0x7F:02X}" if value & 0x80
                                                else f"keydown {value:02X}"))
                elif kind in ("shot", "collect"):
                    out.append(f"at {tick} {kind} {value}")
                else:
                    out.append(f"end {tick}")
            return out

    return Model


def outcomes_of(sc, records):
    """The model's outcomes that reproduce recorded untils: the chunks to `after`, None when not met."""
    out, i = [], 0
    for op, args in sc["steps"]:
        if op not in ("until", "until-exe"):
            continue
        u = (dt.parse_until_exe if op == "until-exe" else dt.parse_until)(args)
        tick, after, ok = records[i]
        done = k = 0
        while done < after:
            done += min(u["step"], u["max"] - done)
            k += 1
        out.append(k if ok else None)
        i += 1
    return out


def at_end_lines(text):
    return [line for line in text.splitlines() if line.startswith(("at ", "end "))]


def validate_script(case, text):
    """An independent model of TA §4.9's grammar and §4.10's script bytes."""
    case.assertTrue(text.endswith("\n"))
    case.assertNotIn("\r", text)
    text.encode("ascii")
    lines = text[:-1].split("\n")
    i = 0
    while lines[i].startswith("#"):
        i += 1
    case.assertGreaterEqual(i, 2)
    start = lines[i].split()
    case.assertEqual(start[0], "start")
    if start[1] == "SJ":
        case.assertEqual(len(start), 2)
    elif start[1] == "SF3":
        case.assertEqual(len(start), 3)
        case.assertTrue(-32768 <= int(start[2]) <= 32767)
    else:
        case.assertEqual((start[1], len(start)), ("OTC", 5))
        case.assertTrue(all(0 <= int(v) <= 255 for v in start[2:]))
    m = re.fullmatch(r"clock ([0-9]{2}):([0-9]{2}):([0-9]{2}) ([0-9]{2})-([0-9]{2})-([0-9]{4})", lines[i + 1])
    case.assertIsNotNone(m, lines[i + 1])
    last, sync_n, collects = 0, 0, set()
    body = lines[i + 2:-1]
    if body and body[0].startswith("frames "):  # [DR-1.0.1 #202] at most once, right after clock, n 1-255
        case.assertRegex(body[0], r"^frames [0-9]{1,3}$")
        case.assertTrue(1 <= int(body[0].split()[1]) <= 255, body[0])
        body = body[1:]
    wait_n = -1
    for line in body:
        p = line.split()
        if p[0] == "wait":  # [DR-1.0.1 #202] wait <n> <function> <tick>: n increasing, the tick in order
            case.assertEqual(len(p), 4, line)
            case.assertRegex(p[2], r"^[A-Za-z0-9_]{1,64}$")
            case.assertGreater(int(p[1]), wait_n, line)
            wait_n, tick = int(p[1]), int(p[3])
            case.assertGreaterEqual(tick, last, line)
            last = tick
            continue
        if p[0] == "at":
            tick = int(p[1])
            if p[2] in ("keydown", "keyup"):
                case.assertRegex(p[3], r"^[0-9A-F]{2}$")
                case.assertTrue(1 <= int(p[3], 16) <= 0x53, line)
            else:
                case.assertIn(p[2], ("shot", "collect"))
                case.assertRegex(p[3], r"^[A-Za-z0-9_.-]{1,64}$")
                case.assertNotIn(p[3], (".", ".."))
                if p[2] == "collect":
                    case.assertNotIn(p[3].lower(), {"before", "after", "shots"} | collects)
                    collects.add(p[3].lower())
            case.assertEqual(len(p), 4)
        else:
            case.assertEqual((p[0], len(p)), ("sync", 3), line)
            case.assertGreater(int(p[1]), sync_n)
            sync_n, tick = int(p[1]), int(p[2])
        case.assertGreaterEqual(tick, last, line)
        last = tick
    end = lines[-1].split()
    case.assertEqual((end[0], len(end)), ("end", 2))
    case.assertGreaterEqual(int(end[1]), last)
    case.assertLessEqual(int(end[1]), MAX_TICK)


def write(path: pathlib.Path, data: bytes | str) -> pathlib.Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data.encode("utf-8") if isinstance(data, str) else data)
    return path


def tree(root: pathlib.Path) -> dict[str, bytes]:
    """{relative path as stored (case kept): bytes} of every file under root."""
    out = {}
    for dirpath, _, files in os.walk(root):
        for name in files:
            full = pathlib.Path(dirpath, name)
            out[full.relative_to(root).as_posix()] = full.read_bytes()
    return out


def snapshot(root: pathlib.Path) -> dict[str, bytes | None]:
    """{relative path: bytes, or None for a folder} of everything under root (review cycle 1)."""
    out: dict[str, bytes | None] = {}
    for dirpath, dirs, files in os.walk(root):
        for name in dirs:
            out[pathlib.Path(dirpath, name).relative_to(root).as_posix()] = None
        for name in files:
            full = pathlib.Path(dirpath, name)
            out[full.relative_to(root).as_posix()] = full.read_bytes()
    return out


def inside_path(path: pathlib.Path, parent: pathlib.Path) -> bool:
    """The test's own path logic: path is parent or lies inside it, case ignored as on Windows."""
    p, q = (os.path.normcase(os.path.abspath(x)) for x in (path, parent))
    return p == q or p.startswith(q.rstrip("\\/") + os.sep)


TINY_INSTALL = {"SJ.EXE": b"sj-exe", "DEFAULT.PTY": b"default-pty", "DEFAULT.NAM": b"n" * 60,
                "S3.GSF": b"s3-gsf", "S3.PTY": b"s3-pty", "S3.SFI": b"s3-sfi", "ART/STR6.INV": b"str6-inv"}
# what a replay that changed nothing collects from TINY_INSTALL's stores
AFTER_STATE = {"collect/after/save/DEFAULT.NAM": b"n" * 60, "collect/after/save/S3.GSF": b"s3-gsf",
               "collect/after/save/S3.PTY": b"s3-pty", "collect/after/save/S3.SFI": b"s3-sfi",
               "collect/after/current/DEFAULT.PTY": b"default-pty", "collect/after/current/STR6.INV": b"str6-inv"}


class Case(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = pathlib.Path(tempfile.mkdtemp(prefix="ps47_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.install = self.make_install(TINY_INSTALL)
        self.out, self.orig, self.traced = self.tmp / "out", self.tmp / "orig", self.tmp / "traced"
        self.port = self.tmp / "fake_port.py"
        self.run_original = self.patch("run_original", mock.Mock(side_effect=AssertionError("run_original")))
        self.trace_map = self.patch("trace_map_functions", mock.Mock(side_effect=AssertionError("trace_map")))
        self.patch("port_command", lambda port: [sys.executable, "-B", str(port)])
        # review cycle 1: SJ_decomp and the GOG folder are fake roots here (SJ_decomp's tools are loaded once, in
        # setUpModule), so a path check a mutant drops can only act inside this case's folder. The fake GOG folder
        # lies outside the fake SJ_decomp, so each of the two --out checks is seen on its own.
        self.fake_sjd = self.tmp / "Fake_SJD"
        self.fake_gog = self.tmp / "gog" / "Spelljammer Pirates of Realmspace"
        self.patch("SJ_DECOMP", self.fake_sjd)
        self.patch_obj(rg, "ORIGINAL", str(self.fake_gog))

    def patch(self, name, value):
        return self.patch_obj(ps, name, value)

    def patch_obj(self, target, name, value):
        patcher = mock.patch.object(target, name, value)
        self.addCleanup(patcher.stop)
        return patcher.start()

    def make_install(self, files, root=None) -> pathlib.Path:
        game = (root or self.tmp / "game") / "SPELLJAM"
        for rel, data in files.items():
            write(game / rel, data)
        return game

    def scenario(self, text: str, name="sc", expect: str | None = None) -> pathlib.Path:
        path = write(self.tmp / "scen" / f"{name}.txt", text)
        expect_path = self.tmp / "scen" / f"{name}.expect"
        if expect is not None:
            write(expect_path, expect)
        elif expect_path.exists():
            expect_path.unlink()
        return path

    def fake(self, **plan) -> pathlib.Path:
        def encode(part: dict) -> dict:
            for key in ("files", "data_files", "install_files"):  # [DR-1.0.1 #61] install_files
                if key in part:
                    part[key] = {k: v.hex() for k, v in part[key].items()}
            for key in ("stdout", "stderr"):
                if key in part:
                    part[key] = part[key].hex()
            return part

        plan = encode(plan)
        plan["calls"] = [encode(dict(c)) for c in plan.get("calls", [])]  # [DR-1.0.1 #114]
        plan["by_frames"] = {str(k): encode(dict(v)) for k, v in plan.get("by_frames", {}).items()}  # [DR-1.0.1 #202]
        write(self.port, FAKE_PORT)
        write(self.port.with_suffix(".json"), json.dumps(plan))
        self.port.with_suffix(".log.jsonl").unlink(missing_ok=True)
        return self.port

    def record(self) -> dict:
        return json.loads(self.port.with_suffix(".record.json").read_text(encoding="utf-8"))

    def calls(self) -> list[dict]:
        """[DR-1.0.1 #114] The fake port's calls since fake(): argv and the --data tree each found."""
        path = self.port.with_suffix(".log.jsonl")
        return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()] if path.exists() else []

    def cli(self, *argv) -> tuple[int, str, str]:
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = ps.main([str(a) for a in argv])
        return code, out.getvalue(), err.getvalue()

    def drive(self, scenario, *extra, **paths) -> tuple[int, str, str]:
        p = {"out": self.out, "orig": self.orig, "traced": self.traced, "install": self.install,
             "port": self.port, **paths}
        args = [scenario] + [x for k in ("out", "orig", "traced", "install", "port")
                             for x in (f"--{k}", p[k])]
        return self.cli(*args, *extra)

    def convert(self, text, untils=None, bios=None, execs=None, name="sc", shots=()) -> tuple[int, str, str]:
        """--no-run on a scenario text into an empty --out, with a fake original's run when untils are given."""
        scen = self.scenario(text, name)
        shutil.rmtree(self.out, ignore_errors=True)
        shutil.rmtree(self.orig, ignore_errors=True)
        if untils is not None:
            fake_orig(self.orig, text, untils, bios, execs, shots)
        code, out, err = self.drive(scen, "--no-run")
        script = (self.out / "replay.txt").read_text(encoding="ascii") if code == 0 else ""
        self.summary = out  # the --no-run summary line
        return code, script, err

    def compare(self) -> dict:
        return json.loads((self.out / "compare.json").read_text(encoding="utf-8"))

    def fake_traced(self, meta=()) -> None:
        """[DR-1.0.1 #289] A fake traced run: hits.tsv.gz and its meta.json: a list of until records, a whole
        object, the file's text, or None (no file)."""
        write(self.traced / "hits.tsv.gz", gzip.compress(b""))
        (self.traced / "meta.json").unlink(missing_ok=True)
        if meta is not None:
            write(self.traced / "meta.json", meta if isinstance(meta, str) else json.dumps(
                meta if isinstance(meta, dict) else {"untils": list(meta)}))

    def model(self, text, outcomes=()):
        sc = dt.parse_scenario(text, "sc")
        sc["sha256"] = sha(text)
        return TracerModel(sc, outcomes, self.tmp / "model").play()


def fake_orig(folder, text, untils, bios_ticks, execs=None, shots=(), **extra) -> None:
    """A meta.json as dosbox_trace.py --fast writes it, and the shots' PNGs."""
    meta = {"mode": "fast", "failed": None, "script_sha256": sha(text), "bios_ticks": bios_ticks,
            "untils": [u if isinstance(u, dict) else {"tick": u[0], "after": u[1], "ok": u[2]} for u in untils],
            "int21": None if execs is None else
            {"opens": ["C:\\SPELLJAM\\SJ.EXE"] + ["EXEC C:\\SPELLJAM\\SF3.EXE 3"] * execs}}
    meta.update(extra)
    write(folder / "meta.json", json.dumps(meta))
    for name, png in dict(shots).items():
        write(folder / "shots" / f"{name}.png", png)


def replay_json(end="fatal", tick=0, exit_code=1, shots=(), collects=(), switches=(), fatal=True, waits=(),
                flushes=()) -> bytes:
    """[DR-1.0.1 #202] with waits and flushes (TA-1.0.1.1 §4.9)."""
    obj = {"end": end, "tick": tick, "exit_code": exit_code,
           "fatal": {"kind": "port", "code": 0, "what": "sj_main"} if fatal and end == "fatal" else None,
           "switches": list(switches), "waits": list(waits), "flushes": list(flushes), "shots": list(shots),
           "collects": list(collects)}
    return (json.dumps(obj, separators=(",", ":")) + "\n").encode("ascii")


# [DR-1.0.1 #378] CP_378 D-1, MX: every run's two music entries; without music.tsv both are unavailable, places for the
# first reason D-5 gives (fake_orig's int21 null: the recording lists no file opens)
NO_OPENS = "the recording lists no file opens"


def no_music(places: str = NO_OPENS) -> list[dict]:
    return [{"kind": "music", "name": "events", "status": "unavailable", "reason": "no music.tsv", "segments": None},
            {"kind": "music", "name": "places", "status": "unavailable", "reason": places, "runs": None, "notes": []}]


def no_music_lines(places: str = NO_OPENS) -> str:
    return f"music events: unavailable (no music.tsv)\nmusic places: unavailable ({places})\n"


# -- 1-10: the conversion --------------------------------------------------------------------------
class ConversionTests(Case):
    def test_commands_vs_tracer(self) -> None:
        texts = {
            "a": "exe SJ\nrun 1\nrun 0x10\nrun 2.5s\nrun 3t\nrun 1M\nrun 500K\nkey a\nkey a b\nkey A\nkey !\n"
                 "key space\nkey f10\ntype Ab !\nctrl x\nshot s1\nmark m\nmemdump d\ntrace on\ntrace off\n"
                 "keydown up\nkeyup up\nkeydown left\nshot s2\nkeyup left\nquit\n",
            "b": "exe SJ\ncollect DEFAULT.*\ncollect-now c1\nkeydown down\n"
                 "until SJ word DGROUP:1234 == 5 max 2s step 0.5s\nkeyup down\n"
                 "until SJ DGROUP:10 >= 3 max 5s step 0.25s\nuntil SJ word DGROUP:20 != 7 max 1s step 0.5s\n"
                 "exit 2s\n",
            "c": "exe SJ\nrun 1s\nshot a\nkey b\n",
        }
        outcomes = {"a": [], "b": [0, 3, None], "c": []}
        lines = {}
        for key, text in texts.items():
            with self.subTest(key):
                model = self.model(text, outcomes[key])
                code, script, err = self.convert(text, model.untils_records(), model.tick_count)
                self.assertEqual(code, 0, err)
                expected = model.lines()
                self.assertGreater(len(expected), 3)
                self.assertEqual(at_end_lines(script), expected)
                kinds = {line.split()[2] for line in expected if line.startswith("at ")}
                self.assertTrue({"keydown", "keyup", "shot" if key != "b" else "collect"} <= kinds, kinds)
                validate_script(self, script)
                lines[key] = expected
        a, b = lines["a"], lines["b"]
        self.assertEqual(a[0], "at 58 keydown 1E")  # runs of 1 and 16 instructions take one tick each
        up = [int(x.split()[1]) for x in a if x.endswith(("keydown 48", "keyup 48"))]
        left = [int(x.split()[1]) for x in a if x.endswith(("keydown 4B", "shot s2", "keyup 4B"))]
        self.assertEqual((up[1] - up[0], left[1] - left[0], left[2] - left[0]), (1, 0, 1))  # the 8042 tick
        self.assertEqual(b[0].split()[2:], ["collect", "c1"])
        self.assertEqual(int(b[2].split()[1]) - int(b[1].split()[1]), 1)  # an until met at once runs nothing
        self.assertEqual(lines["c"][-1], "end %d" % self.model(texts["c"]).tick_count)
        self.assertEqual(self.convert(texts["c"])[1].splitlines()[-1], lines["c"][-1])

    def test_literal_scripts(self) -> None:
        orig = f"untils of {self.orig.as_posix()}"
        cases = (("cp_esc", CP_ESC_UNTILS, 331, 1, CP_ESC_SCRIPT, f"18 lines, 1 switch, {orig}, cut (GD:PD-8)"),
                 ("intro", None, None, None, INTRO_SCRIPT, "11 lines, 0 switches, provisional, not cut"),
                 ("play", PLAY_UNTILS, 405, 1, PLAY_SCRIPT, f"18 lines, 1 switch, {orig}, cut (GD:PD-8)"))
        for name, untils, bios, execs, expected, summary in cases:
            with self.subTest(name):
                text = (SCENARIOS / f"{name}.txt").read_text(encoding="utf-8")
                self.assertEqual(sha(text), SHA[name])
                code, script, err = self.convert(text, untils, bios, execs, name=name)
                self.assertEqual(code, 0, err)
                self.assertEqual(script, expected)
                self.assertEqual((self.out / "replay.txt").read_bytes(), expected.encode("ascii"))
                # [DR-1.0.1 #47] review cycle 1: the --no-run summary (TA Report and exit code)
                self.assertEqual(self.summary, f"replay.txt: start SJ, {summary}\n")

    def test_provisional_until_exe(self) -> None:
        """[DR-1.0.1 #47] review cycle 1: a provisional until is never met (TA Schedule), so an until-exe
        writes no sync and is no switch, and its tick is the one its chunks reach at max."""
        text = (SCENARIOS / "cp_esc.txt").read_text(encoding="utf-8")
        self.assertEqual(sha(text), SHA["cp_esc"])
        self.assertIn("until-exe SF3 max 40s step 1t\n", text)
        code, script, err = self.convert(text, name="cp_esc")
        self.assertEqual(code, 0, err)
        self.assertEqual(script, CP_ESC_PROVISIONAL)
        self.assertNotIn("sync", script)
        self.assertEqual(self.summary, "replay.txt: start SJ, 16 lines, 0 switches, provisional, cut (GD:PD-8)\n")
        sc = ps.load_scenario(self.tmp / "scen" / "cp_esc.txt")
        model = TracerModel(sc, [None] * 5, self.tmp / "model").play()
        self.assertEqual(at_end_lines(script), model.lines(ps.find_cut(sc)))
        untils = [(dt.parse_until_exe if op == "until-exe" else dt.parse_until)(args)
                  for op, args in sc["steps"] if op in ("until", "until-exe")]
        self.assertEqual([(after, ok) for _, after, ok in model.untils_records()], [(u["max"], False) for u in untils])
        # an until-exe whose tick shows: 1 s (18 ticks), then 2 s in 4 chunks of 0.5 s (9 ticks each)
        code, script, err = self.convert("exe SJ\nrun 1s\nuntil-exe SF3 max 2s step 0.5s\nshot s\nquit\n")
        self.assertEqual(code, 0, err)
        self.assertEqual(at_end_lines(script), ["at 54 shot s", "end 54"])
        self.assertNotIn("sync", script)
        self.assertEqual(self.summary, "replay.txt: start SJ, 6 lines, 0 switches, provisional, not cut\n")

    def test_cycles(self) -> None:
        for sets, end in (("", 5), ("set cpu cycles=8000\n", 2), ("set cpu cycles=max\n", 5),
                          ("set dos int33=true\n", 5)):
            with self.subTest(sets):
                code, script, err = self.convert(f"exe SJ\n{sets}run 1M\nquit\n")
                self.assertEqual(code, 0, err)
                self.assertEqual(at_end_lines(script), [f"end {end}"])

    def test_switches(self) -> None:
        text = ("exe OTC\nargs 6384548 1 1 0\nuntil-exe SF3 max 2s step 0.5s\nuntil-exe OTC max 2s step 0.5s\n"
                "until-exe OTC max 2s step 0.5s\nuntil-exe SF3 max 1s step 0.5s\n"
                "until SF3 word DGROUP:6648 == 2 max 1s step 0.5s\nuntil-exe SF3 max 2s step 0.5s\nquit\n")
        model = self.model(text, [0, 2, 0, None, 0, 1])
        records = model.untils_records()
        self.assertEqual([r[2] for r in records], [True, True, True, False, True, True])
        code, script, err = self.convert(text, records, model.tick_count, execs=3)
        self.assertEqual(code, 0, err)
        syncs = [line for line in script.splitlines() if line.startswith("sync")]
        self.assertEqual(syncs, [f"sync 2 {records[1][0]}", f"sync 3 {records[5][0]}"])
        self.assertEqual(at_end_lines(script), model.lines())
        validate_script(self, script)
        # [DR-1.0.1 #47] review cycle 1: the summary counts switch 1 too, which writes no sync line
        self.assertEqual(self.summary, f"replay.txt: start OTC 1 1 0, {len(script.splitlines())} lines, 3 switches, "
                                       f"untils of {self.orig.as_posix()}, not cut\n")

    def pd8_expected(self, text, model, syncs, cut) -> str:
        steps: dict[int, list[str]] = {}
        for tick, step, kind, value in model.events:
            if kind == "code":
                steps.setdefault(step, []).append(f"at {tick} " + (f"keyup {value & 0x7F:02X}" if value & 0x80
                                                                   else f"keydown {value:02X}"))
            elif kind == "shot":
                steps.setdefault(step, []).append(f"at {tick} shot {value}")
        for step, line in syncs:
            steps.setdefault(step, []).append(line)
        body = [line for s in sorted(steps) if not (cut and cut[0] < s < cut[1]) for line in steps[s]]
        head = [f"# scenario sc, sha256 {sha(text)}", "# untils: the original's --fast run"]
        if cut:
            head.append(f"# GD:PD-8: {cut[1] - cut[0] - 1} steps after key p left out")
        return "\n".join(head + ["start SJ", "clock 08:00:00 06-01-1993"] + body
                         + [f"end {model.tick_count}"]) + "\n"

    def test_pd8_cut(self) -> None:
        body = ("key p\nshot keep\nkey p\nshot gone\nuntil SJ word DGROUP:21D2 == 0 max 1t step 1t\nkey esc\n"
                "until-exe SF3 max 5s step 0.5s\nshot sf3\nuntil-exe OTC max 5s step 0.5s\nkey p\n"
                "until-exe SF3 max 5s step 0.5s\nquit\n")
        for copyprot in (True, False):
            with self.subTest(copyprot=copyprot):
                text = "exe SJ\n" + ("copyprot dummy\n" if copyprot else "") + body
                model = self.model(text, [0, 2, 1, 1])
                r = model.untils_records()
                code, script, err = self.convert(text, r, model.tick_count, execs=3)
                self.assertEqual(code, 0, err)
                syncs = [(6, f"sync 1 {r[1][0]}"), (8, f"sync 2 {r[2][0]}"), (10, f"sync 3 {r[3][0]}")]
                self.assertEqual(script, self.pd8_expected(text, model, syncs, (2, 6) if copyprot else None))
                self.assertEqual(("at 0 keydown 19" in script, "shot keep" in script), (True, True))
                self.assertEqual(("shot gone" in script, "keydown 01" in script), (not copyprot, not copyprot))
                self.assertEqual(script.count("keydown 19"), 3)
        for text in ("exe SJ\ncopyprot dummy\nkey esc\nuntil-exe SF3 max 1s\nkey p\nquit\n",
                     "exe SJ\ncopyprot dummy\nkey P\nuntil-exe SF3 max 1s\nquit\n",
                     "exe SJ\ncopyprot dummy\nkey p\nuntil-exe OTC max 1s\nquit\n"):
            with self.subTest(text=text):
                code, _, err = self.convert(text)
                self.assertEqual(code, 2)
                self.assertIn("GD:PD-8", err)
                self.assertFalse((self.out / "replay.txt").exists())

    def test_start_and_clock(self) -> None:
        accepted = (("exe SJ\nargs x\n", "start SJ", None), ("exe SF3\nargs 6384548 3\n", "start SF3 3", None),
                    ("exe SF3\nargs 6384548 -32768\n", "start SF3 -32768", None),
                    ("exe SF3\nargs 6384548 32767\n", "start SF3 32767", None),
                    # [DR-1.0.1 #47] review cycle 1: the numbers are written without leading zeros
                    ("exe SF3\nargs 6384548 03\n", "start SF3 3", None),
                    ("exe SF3\nargs 6384548 -03\n", "start SF3 -3", None),
                    ("exe OTC\nargs 6384548 007 01 0\n", "start OTC 7 1 0", None),
                    ("exe OTC\nargs 6384548 1 99 100\n", "start OTC 1 99 100", None),
                    ("exe OTC\nargs 6384548 0 0 0\n", "start OTC 0 0 0", None),
                    ("exe OTC\nargs 6384548 255 255 255\n", "start OTC 255 255 255", None),
                    ("exe SJ\n", "start SJ", "clock 08:00:00 06-01-1993"),
                    ("exe SJ\nclock 00:00:00 01-01-1980\n", "start SJ", "clock 00:00:00 01-01-1980"),
                    ("exe SJ\nclock 23:59:59 12-31-2099\n", "start SJ", "clock 23:59:59 12-31-2099"),
                    ("exe SJ\nclock 12:00:00 02-29-1992\n", "start SJ", "clock 12:00:00 02-29-1992"))
        for head, start, clock in accepted:
            with self.subTest(head):
                code, script, err = self.convert(head + "quit\n")
                self.assertEqual(code, 0, err)
                lines = script.splitlines()
                self.assertEqual(lines[2], start)
                self.assertRegex(lines[3], r"^clock ")
                if clock:
                    self.assertEqual(lines[3], clock)
        refused = ["exe SF3\nargs 6384549 3\n", "exe SF3\nargs 6384548\n", "exe SF3\nargs 6384548 3 4\n",
                   "exe SF3\nargs 6384548 32768\n", "exe SF3\nargs 6384548 -32769\n", "exe SF3\nargs 6384548 3x\n",
                   "exe OTC\nargs 6384548 256 1 0\n", "exe OTC\nargs 6384548 1 1\n", "exe OTC\nargs 6384549 1 1 0\n"]
        refused += [f"exe SJ\nclock {c}\n" for c in ("24:00:00 06-01-1993", "12:60:00 06-01-1993",
                                                     "12:00:60 06-01-1993", "12:00:00 02-29-1993",
                                                     "12:00:00 04-31-1993", "12:00:00 13-01-1993",
                                                     "12:00:00 12-31-1979", "12:00:00 01-01-2100")]
        for head in refused:
            with self.subTest(head):
                code, _, err = self.convert(head + "quit\n")
                self.assertEqual(code, 2, head)
                self.assertTrue(err.startswith("port_scenario: "), err)

    def test_names(self) -> None:
        n64 = "n" * 63 + "."
        code, script, err = self.convert(f"exe SJ\ncollect X.*\nshot {n64}\ncollect-now {n64}\nshot a\nshot a\nquit\n")
        self.assertEqual(code, 0, err)
        self.assertEqual(at_end_lines(script), [f"at 0 shot {n64}", f"at 0 collect {n64}", "at 0 shot a",
                                                "at 0 shot a", "end 0"])
        n65 = "n" * 65
        bad = [f"shot {n65}", f"collect-now {n65}", "shot .", "shot ..", "collect-now .", "collect-now ..",
               "collect-now after", "collect-now AFTER", "collect-now Shots", "collect-now Sandbox",
               "collect-now views", "collect-now META.JSON", "collect-now x.tsv", "collect-now c1\ncollect-now C1",
               "collect-now timing", "collect-now Timing",  # [DR-1.0.1 #114] TS-17
               "collect-now frames", "collect-now Frames"]  # [DR-1.0.1 #202] FR-5
        for step in bad:
            with self.subTest(step):
                code, _, err = self.convert(f"exe SJ\ncollect X.*\n{step}\nquit\n")
                self.assertEqual(code, 2, step)
                self.assertTrue(err.strip(), step)

    def test_refused_steps(self) -> None:
        for steps in ("ffwd 2\n", "quit\nshot x\n", "exit 1s\nrun 1s\n", "run 1000000000s\n"):
            with self.subTest(steps):
                code, _, err = self.convert("exe SJ\n" + steps)
                self.assertEqual(code, 2, steps)
                self.assertIn("port_scenario: ", err)
        code, script, err = self.convert("exe SJ\nrun 1s\nquit\nmark m\n")
        self.assertEqual((code, at_end_lines(script)), (0, ["end 18"]), err)

    def test_orig_validation(self) -> None:
        base = ("exe SJ\nrun 1s\nuntil SJ word DGROUP:10 == 1 max 2s step 0.5s\nuntil-exe SF3 max 2s step 0.5s\n"
                "shot s\n{end}\n")
        text = base.format(end="quit")
        model = self.model(text, [1, 2])
        good = model.untils_records()
        self.assertEqual([t for t, _, _ in good], [27, 45])
        bios = model.tick_count

        def check(field, text=text, untils=good, bios_ticks=bios, execs=1, refused=True, **extra):
            with self.subTest(field=field, extra=extra):
                shutil.rmtree(self.orig, ignore_errors=True)
                shutil.rmtree(self.out, ignore_errors=True)
                scen = self.scenario(text)
                fake_orig(self.orig, text, untils, bios_ticks, execs, **extra)
                if field == "script_sha256":
                    scen = self.scenario("# one more comment line\n" + text)
                code, _, err = self.drive(scen, "--no-run")
                if refused:
                    self.assertEqual(code, 2, field)
                    self.assertIn(field, err)
                    self.assertFalse((self.out / "replay.txt").exists())
                else:
                    self.assertEqual(code, 0, err)
                    self.assertIn("# untils: the original's --fast run",
                                  (self.out / "replay.txt").read_text(encoding="ascii"))

        check("accepted", refused=False)
        check("mode", mode="trace")
        check("mode", mode="mixed")
        check("failed", failed="STR.DAT was opened")
        check("script_sha256")
        check("untils", untils=good[:1])
        check("untils[1]", untils=[good[0], {"after": good[1][1], "ok": True}])
        check("untils[0].tick", untils=[(good[0][0] + 1,) + good[0][1:], good[1]])
        check("untils[1].tick", untils=[good[0], (good[1][0] - 1,) + good[1][1:]])
        # [DR-1.0.1 #47] review cycle 1: an after that no run of the chunks gives (step 2,000,000, max 8,000,000)
        # is exit 2, not a crash; ok must be a boolean
        self.assertEqual(good[0][1], 2000000)
        check("untils[0].after", untils=[(good[0][0], 3, True), good[1]])
        check("untils[0].after", untils=[(good[0][0], 10000000, True), good[1]])
        check("untils[0]", untils=[{"tick": good[0][0], "after": good[0][1], "ok": 1}, good[1]])
        check("bios_ticks", bios_ticks=bios + 1)
        check("int21.opens", execs=2)
        check("int21 null", execs=None, refused=False)
        exit_text = base.format(end="exit 2s")
        end = self.model(exit_text, [1, 2]).tick_count
        check("exit bios_ticks", text=exit_text, bios_ticks=end - 10, refused=False)
        check("bios_ticks", text=exit_text, bios_ticks=end + 1)

    def test_every_scenario(self) -> None:
        paths = sorted(SCENARIOS.glob("*.txt"))
        self.assertGreaterEqual(len(paths), 17)
        self.assertTrue({"intro", "play", "cp_esc"} <= {p.stem for p in paths})
        for path in paths:
            with self.subTest(path.stem):
                sc = ps.load_scenario(path)
                cut = ps.find_cut(sc)
                self.assertEqual(cut is not None, path.stem in ("play", "cp_esc"))
                validate_script(self, ps.convert(sc, None, cut).text())
                n = sum(1 for op, _ in sc["steps"] if op in ("until", "until-exe"))
                model = TracerModel(sc, [1] * n, self.tmp / "model").play()
                script = ps.convert(sc, [ps.Until(*r) for r in model.untils_records()], cut)
                ps.check_totals(script, ps.OrigRun(self.tmp, [], model.tick_count, None))
                self.assertEqual(at_end_lines(script.text()), model.lines(cut))
                validate_script(self, script.text())
        recorded = [SJD / "traces" / "p707" / "cp_esc"] + sorted((SJD / "traces" / "p704").glob("p704_*"))
        recorded = [r for r in recorded if (r / "meta.json").is_file()]
        if len(recorded) < 7:
            self.skipTest(f"the seven recorded --fast runs are not under {SJD / 'traces'}")
        bios = {}
        for run in recorded:
            with self.subTest(run.name):
                meta = json.loads((run / "meta.json").read_text(encoding="utf-8"))
                sc = ps.load_scenario(SCENARIOS / f"{run.name}.txt")
                records = [(u["tick"], u["after"], u["ok"]) for u in meta["untils"]]
                model = TracerModel(sc, outcomes_of(sc, records), self.tmp / "model").play()
                self.assertEqual(model.untils_records(), records)
                self.assertEqual(model.tick_count, meta["bios_ticks"])
                bios[run.name] = meta["bios_ticks"]
                orig = ps.load_orig(run, sc)
                cut = ps.find_cut(sc)
                script = ps.convert(sc, orig.untils, cut)
                ps.check_totals(script, orig)
                self.assertEqual(at_end_lines(script.text()), model.lines(cut))
        self.assertEqual(bios, {"cp_esc": 331, "p704_buy": 2035, "p704_caplog": 953, "p704_crew": 1196,
                                "p704_restock": 1286, "p704_stock": 1085, "p704_travel": 1918})

    def test_orig_run_seam(self) -> None:
        text = "exe SJ\nuntil SJ word DGROUP:10 == 1 max 2s step 0.5s\nquit\n"
        scen = self.scenario(text)
        self.fake(exit=1)
        os.chdir(self.tmp)
        self.addCleanup(os.chdir, REPO)

        def writes_meta(scenario, orig):
            fake_orig(orig, text, [(18, 4000000, True)], 18)
            return 0

        self.run_original.side_effect = writes_meta
        code, _, err = self.cli(scen.relative_to(self.tmp), "--out", "out", "--orig", "orig", "--traced",
                                self.traced, "--install", self.install, "--port", self.port)
        self.assertEqual(code, 1, err)
        self.assertEqual(self.run_original.call_count, 1)
        called = self.run_original.call_args.args
        self.assertTrue(all(pathlib.Path(p).is_absolute() for p in called))
        self.assertTrue(os.path.samefile(called[0], scen) and os.path.samefile(called[1], self.orig))
        script = (self.out / "replay.txt").read_text(encoding="ascii")
        self.assertIn("# untils: the original's --fast run\n", script)
        self.assertTrue(script.endswith("end 18\n"))
        shutil.rmtree(self.orig)
        self.run_original.reset_mock(side_effect=True)
        self.run_original.return_value = 1
        self.assertEqual(self.drive(scen)[0], 2)
        self.assertEqual(self.run_original.call_count, 1)
        self.run_original.reset_mock()
        for extra in (("--no-run",), ("--no-orig",)):
            self.assertIn(self.drive(scen, *extra)[0], (0, 1))
        fake_orig(self.orig, text, [(18, 4000000, True)], 18)
        self.assertEqual(self.drive(scen)[0], 1)
        self.run_original.assert_not_called()
        inside = self.fake_sjd / "traces" / "p701" / "_ps47_absent"  # the fake SJ_decomp (review cycle 1)
        code, _, err = self.drive(scen, orig=inside)
        self.assertEqual(code, 2)
        self.assertIn("--orig", err)
        self.assertFalse(inside.exists())
        self.run_original.assert_not_called()


# -- 12-16: the sandbox and the paths ----------------------------------------------------------------
class SandboxTests(Case):
    SOURCE = {"SJ.EXE": b"sj", "A.LIB": b"lib", "ART/PIC.MDA": b"mda", "ART/STR6.INV": b"str6",
              "ART/DRY1.INV": b"dry1", "ART/WRH2.INV": b"wrh2", "ART/ABC1.INV": b"abc1", "DEFAULT.PTY": b"dpty",
              "DEFAULT.CRW": b"dcrw", "DEFAULT.XYZ": b"dxyz", "DEFAULT.NAM": b"dnam", "CREW.PIM": b"crew",
              "PORT30.ROL": b"port30", "PREFS.DAT": b"prefs", "CAPLOG.LOG": b"caplog", "S3.GSF": b"s3gsf",
              "S3.PTY": b"s3pty", "S3.SFI": b"s3sfi", "TORIL_FN.001": b"toril", "SUB/S9.GSF": b"s9gsf"}

    def test_store_distribution(self) -> None:
        install = self.make_install(self.SOURCE, self.tmp / "src")
        # [DR-1.0.1 #184] CP_184 D-5: a TEMP.SJP the scenario makes, no longer a hand-off name
        scen = self.scenario("exe SJ\nnam S3\ncopy S3.GSF TEMP.GSF\ncopy DEFAULT.CRW OPCREW.CRW\n"
                             "copy S3.PTY NEW.DAT\ncopy S3.GSF TEMP7.SF\ncopy S3.SFI TTEMP.CRW\n"
                             "copy S3.SFI TEMP.SJP\nquit\n")
        code, _, err = self.drive(scen, "--no-run", install=install)
        self.assertEqual(code, 0, err)
        prepared = tree(self.out / "prepared" / "SPELLJAM")
        self.assertGreater(len(prepared), len(self.SOURCE))
        stores = {s: tree(self.out / "sandbox" / s) for s in ("current", "handoff", "save")}
        self.assertEqual(sorted(stores["current"]), sorted(
            ["DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.XYZ", "CREW.PIM", "PORT30.ROL", "PREFS.DAT", "CAPLOG.LOG",
             "OPCREW.CRW", "STR6.INV", "DRY1.INV", "WRH2.INV"]))
        # [DR-1.0.1 #184] TEMP.SJP is the save folder's (TA-1.0.1.7 §4.2; CP_184 D-5)
        self.assertEqual(sorted(stores["handoff"]), ["TEMP.GSF", "TEMP7.SF", "TTEMP.CRW"])
        self.assertEqual(sorted(stores["save"]), sorted(["DEFAULT.NAM", "S3.GSF", "S3.PTY", "S3.SFI",
                                                         "TORIL_FN.001", "SUB/S9.GSF", "NEW.DAT", "TEMP.SJP"]))
        self.assertEqual(stores["save"]["DEFAULT.NAM"], dt.nam_bytes("S3"))
        for store, files in stores.items():
            for rel, data in files.items():
                source = {"current": {"STR6.INV": "ART/STR6.INV", "DRY1.INV": "ART/DRY1.INV",
                                      "WRH2.INV": "ART/WRH2.INV"}}.get(store, {}).get(rel, rel)
                self.assertEqual(data, prepared[source], rel)
        self.assertEqual(stores["handoff"]["TEMP7.SF"], b"s3gsf")
        self.assertEqual(stores["save"]["TEMP.SJP"], b"s3sfi")  # [DR-1.0.1 #184]
        everything = {rel.rsplit("/", 1)[-1] for files in stores.values() for rel in files}
        self.assertFalse({"SJ.EXE", "A.LIB", "PIC.MDA", "ABC1.INV"} & everything)
        second = self.make_install({"SJ.EXE": b"sj", "ART/PIC.MDA": b"mda"}, self.tmp / "src2")
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run", install=second)
        self.assertEqual(code, 0, err)
        self.assertEqual(sorted(p.name for p in (self.out / "sandbox").iterdir()), ["current", "save"])
        self.assertEqual(tree(self.out / "sandbox"), {})
        # [DR-1.0.1 #195] CP_195 SB-3: the installation's ART/ gives save/ART, an empty folder (TA-1.0.1.7 §4.8)
        self.assertEqual(snapshot(self.out / "sandbox"), {"current": None, "save": None, "save/ART": None})
        # [DR-1.0.1 #61] TA-1.0.1.2 §6, CP_61 D-8: TEMP.CRW and a bare DEFAULT are the current game's, as a scenario's
        # copy and from the source itself, where neither is left behind; DEFAULT.NAM stays a save, the hand-off
        # list as it was
        code, _, err = self.drive(self.scenario("exe SJ\ncopy S3.GSF TEMP.CRW\ncopy S3.PTY DEFAULT\nquit\n"),
                                  "--no-run", install=install)
        self.assertEqual(code, 0, err)
        current, save, handoff = (tree(self.out / "sandbox" / s) for s in ("current", "save", "handoff"))
        self.assertEqual((current["TEMP.CRW"], current["DEFAULT"]), (b"s3gsf", b"s3pty"))
        self.assertIn("DEFAULT.NAM", save)
        self.assertFalse({"TEMP.CRW", "DEFAULT"} & set(save))
        # [DR-1.0.1 #184] CP_184 D-5: the hand-off list without TEMP.SJP
        self.assertEqual(handoff, {})
        self.assertEqual(ps.HANDOFF_NAMES, {"TEMP.GSF", "TEMP.PTY", "TEMP.SFI", "BOARD.CRW", "TTEMP.CRW",
                                            "CAPLOG.TMP"})
        source = self.make_install(dict(self.SOURCE, **{"TEMP.CRW": b"src-temp-crw"}), self.tmp / "src3")
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run", install=source)
        self.assertEqual(code, 0, err)
        self.assertEqual(tree(self.out / "sandbox" / "current")["TEMP.CRW"], b"src-temp-crw")
        self.assertNotIn("TEMP.CRW", tree(self.out / "sandbox" / "save"))

    # [DR-1.0.1 #195] TA-1.0.1.7 §4.8, AD-11 (CP_195 SB-1, SB-2)
    EMPTY_FOLDERS_SOURCE = {"SJ.EXE": b"sj", "A.LIB": b"lib", "S3.GSF": b"s3gsf", "S3.PTY": b"s3pty",
                            "S3.SFI": b"s3sfi", "ART/PIC.MDA": b"mda", "ART/STR6.INV": b"str6", "ART/DEEP/X.DAT": b"x",
                            "sub/S9.GSF": b"s9gsf", "zlast/Z.DAT": b"z"}

    def test_empty_folders(self) -> None:
        """[DR-1.0.1 #195] save/ holds an empty folder, under its upper-cased name, for each folder directly in the
        installation (a lower-case one, an empty one and one holding a save among them), and no other folder."""
        install = self.make_install(self.EMPTY_FOLDERS_SOURCE, self.tmp / "src")
        (install / "extra").mkdir()
        before = snapshot(install)
        self.assertEqual(sorted(rel for rel, data in before.items() if data is None and "/" not in rel),
                         ["ART", "extra", "sub", "zlast"])
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run", install=install)
        self.assertEqual(code, 0, err)
        save = snapshot(self.out / "sandbox" / "save")
        self.assertTrue(save)
        self.assertEqual(sorted(rel for rel, data in save.items() if data is None), ["ART", "EXTRA", "SUB", "ZLAST"])
        self.assertEqual(save, {"ART": None, "EXTRA": None, "SUB": None, "ZLAST": None, "SUB/S9.GSF": b"s9gsf",
                                "S3.GSF": b"s3gsf", "S3.PTY": b"s3pty", "S3.SFI": b"s3sfi"})
        self.assertFalse((self.out / "sandbox" / "save" / "ART" / "DEEP").exists())
        self.assertEqual(snapshot(self.out / "sandbox" / "current"), {"STR6.INV": b"str6"})
        self.assertFalse((self.out / "sandbox" / "handoff").exists())
        self.assertEqual(snapshot(install), before)

    def test_no_folder_in_the_installation(self) -> None:
        """[DR-1.0.1 #195] CP_195 SB-2: an installation of files only leaves save/ with files only; a folder listing
        that fails is a fixtures error before anything is placed."""
        install = self.make_install({"SJ.EXE": b"sj", "S3.GSF": b"s3gsf", "S3.PTY": b"s3pty", "S3.SFI": b"s3sfi"},
                                    self.tmp / "src")
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run", install=install)
        self.assertEqual(code, 0, err)
        self.assertEqual(snapshot(self.out / "sandbox" / "save"),
                         {"S3.GSF": b"s3gsf", "S3.PTY": b"s3pty", "S3.SFI": b"s3sfi"})
        real_iterdir = pathlib.Path.iterdir

        def iterdir(path):
            if inside_path(path, install) and inside_path(install, path):
                raise PermissionError(13, "denied", str(path))
            return real_iterdir(path)

        self.patch_obj(pathlib.Path, "iterdir", iterdir)
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run", install=install)
        self.assertEqual(code, 2)
        self.assertIn("port_scenario: fixtures: ", err)
        self.assertIn("denied", err)
        self.assertEqual(tree(self.out / "sandbox"), {})

    def test_rule2_names(self) -> None:
        """[DR-1.0.1 #61] CP_61 D-8: the driver's list is TA-1.0.1 §4.3 rule 2's listed names, as a literal."""
        rule2 = {"DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.PIM", "CREW.PIM", "DEFAULT.CRG", "OP.CRG", "OPCREW.CRW",
                 "TEMP.CRW", "PORT10.ROL", "PORT20.ROL", "PORT21.ROL", "PORT30.ROL", "PORT60.ROL", "PORT70.ROL",
                 "CAPLOG.LOG", "PREFS.DAT"}
        self.assertEqual(len(rule2), 16)
        self.assertEqual(ps.CURRENT_NAMES, rule2)

    def test_fixture_changes_installation(self) -> None:
        install = self.make_install(self.SOURCE, self.tmp / "src")
        for target in ("SJ.EXE", "A.LIB"):
            with self.subTest(target):
                code, _, err = self.drive(self.scenario(f"exe SJ\ncopy S3.GSF {target}\nquit\n"), "--no-run",
                                          install=install)
                self.assertEqual(code, 2)
                self.assertIn(target, err)
                self.assertEqual((install / target).read_bytes(), self.SOURCE[target])

    def test_real_fixtures(self) -> None:
        install = SJD / "work" / "game" / "SPELLJAM"
        if not install.is_dir():
            self.skipTest(f"no installation at {install}")
        before = dt.sandbox_manifest(str(install))
        self.assertGreater(len(before), 100)
        code, _, err = self.drive(SCENARIOS / "p704_stock.txt", "--no-run", install=install)
        self.assertEqual(code, 0, err)
        for store, rel, prepared in (("current", "STR6.INV", "ART/STR6.INV"), ("save", "S3.SFI", "S3.SFI")):
            data = (self.out / "sandbox" / store / rel).read_bytes()
            self.assertEqual(data, (self.out / "prepared" / "SPELLJAM" / prepared).read_bytes())
            self.assertNotEqual(data, (install / prepared).read_bytes())
        self.assertEqual(dt.sandbox_manifest(str(install)), before)

    def test_isolation_paths(self) -> None:
        """Each refusal exits 2 with nothing written, by path logic alone (TA §4.10 Sandbox and paths).
        [DR-1.0.1 #47] review cycle 1: on the fake SJ_decomp and GOG roots of Case.setUp, with sandbox_prepare
        stopped, so a check that a mutant drops neither acts on a real location nor copies <install>/.. into
        itself; a drive root is only ever given to check_paths itself."""
        scen = self.scenario("exe SJ\nquit\n")
        self.fake(exit=1)  # a run that got past a check would end with exit 1
        prepare = self.patch_obj(dt, "sandbox_prepare", mock.Mock(side_effect=AssertionError("sandbox_prepare")))
        gog, sjd, install = self.fake_gog, self.fake_sjd, self.install
        self.assertFalse(inside_path(gog, sjd) or inside_path(sjd, gog))
        game = self.make_install({"SJ.EXE": b"sj"}, self.tmp / "g2").parent / "GAME"  # a usable tree but GAME
        write(game / "SJ.EXE", b"sj")
        file = write(self.tmp / "file.txt", "x")
        rows = [("install in the original", {"install": gog / "GAME" / "SPELLJAM"}, (), "original game folder"),
                ("install not SPELLJAM", {"install": game}, (), "SPELLJAM folder"),
                ("out in the original", {"out": gog / "ps47"}, (), "inside the original game folder"),
                ("out in SJ_decomp", {"out": sjd / "traces" / "_ps47_out"}, (), "inside SJ_decomp"),
                ("out in SJ_decomp, / separators", {"out": sjd.as_posix() + "/x"}, (), "inside SJ_decomp"),
                ("out = install", {"out": install}, (), "overlaps"),
                ("out in install", {"out": install / "x"}, (), "overlaps"),
                ("out = install/..", {"out": install.parent}, (), "overlaps"),
                ("out beside install (finding 1)", {"out": install.parent / "out"}, (), "overlaps"),
                ("out deep beside install", {"out": install.parent / "a" / "b"}, (), "overlaps"),
                ("out holds install/..", {"out": self.tmp}, (), "overlaps"),
                ("out a file", {"out": file}, (), "existing file"),
                ("orig in out", {"orig": self.out / "orig"}, (), "--orig lies inside --out"),
                ("traced in out", {"traced": self.out / "traced"}, (), "--traced lies inside --out"),
                ("orig in the original", {"orig": gog / "o"}, ("--no-run",), "--orig lies inside the original"),
                ("traced in the original", {"traced": gog / "t"}, ("--no-run",), "--traced lies inside the original")]
        if os.name == "nt":  # another letter case names the same folder (normcase)
            def swap(path):
                return pathlib.Path(str(path).swapcase())

            rows += [("install in the original, case swapped", {"install": swap(gog / "GAME" / "SPELLJAM")}, (),
                      "original game folder"),
                     ("out in the original, case swapped", {"out": swap(gog / "ps47")}, (),
                      "inside the original game folder"),
                     ("out in SJ_decomp, case swapped", {"out": swap(sjd / "traces" / "_ps47_out")}, (),
                      "inside SJ_decomp"),
                     ("out beside install, case swapped", {"out": swap(install.parent / "out")}, (), "overlaps"),
                     ("orig in the original, case swapped", {"orig": swap(gog / "o")}, ("--no-run",),
                      "--orig lies inside the original")]
        for what, paths, flags, says in rows:
            with self.subTest(what):
                before = snapshot(self.tmp)
                code, _, err = self.drive(scen, *flags, **paths)
                self.assertEqual(code, 2, what)
                self.assertTrue(err.startswith("port_scenario: "), err)
                self.assertIn(says, err)
                self.assertEqual(snapshot(self.tmp), before, what)
        self.assertEqual(self.run_original.call_count + self.trace_map.call_count + prepare.call_count, 0)
        self.assertFalse(self.port.with_suffix(".record.json").exists())
        self.assertFalse(self.out.exists())
        self.assertEqual(tree(self.install), dict(TINY_INSTALL))
        # a drive root, given to check_paths alone; the other paths name another drive's letter, so only the
        # root check can refuse it (path logic: the root is only asked is_file)
        root = pathlib.Path(os.path.abspath(os.sep))
        other = pathlib.Path(("Y:" if root.drive.upper() == "X:" else "X:") + os.sep)
        with self.assertRaisesRegex(ps.SetupError, "drive root"):
            ps.check_paths(gog, other / "game" / "SPELLJAM", root, other / "orig", other / "traced")
        self.assertIsNone(ps.check_paths(gog, other / "game" / "SPELLJAM", self.out, other / "orig", other / "traced"))
        # siblings whose names start with a guarded folder's name are not inside it
        for what, out in (("SJ_decomp's", sjd.parent / (sjd.name + "2") / "x"),
                          ("the GOG folder's", gog.parent / (gog.name + "2") / "x"),
                          ("install/..'s", install.parent.parent / (install.parent.name + "2") / "out")):
            with self.subTest(sibling=what):
                self.assertIsNone(ps.check_paths(gog, install, out, self.orig, self.traced))
        self.assertFalse(self.out.exists())

    def test_bytecode_off(self) -> None:
        code = ("import importlib.util, pathlib, sys\n"
                "spec = importlib.util.spec_from_file_location('ps_bytecode', sys.argv[1])\n"
                "m = importlib.util.module_from_spec(spec)\nsys.modules[spec.name] = m\nspec.loader.exec_module(m)\n"
                "m.SJ_DECOMP = pathlib.Path(sys.argv[2])\nm.load_decomp()\n")
        control = "import sys\nsys.path.insert(0, sys.argv[1])\nimport run_game, dosbox_ctl\n"

        def compiled(script, *argv) -> list[str]:
            prefix = pathlib.Path(tempfile.mkdtemp(prefix="pyc_", dir=self.tmp))
            env = {k: v for k, v in os.environ.items() if k != "PYTHONDONTWRITEBYTECODE"}
            env["PYTHONPYCACHEPREFIX"] = str(prefix)
            proc = subprocess.run([sys.executable, "-c", script, *map(str, argv)], env=env, capture_output=True,
                                  text=True, check=False)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            return [p.relative_to(prefix).as_posix() for p in prefix.rglob("*.pyc")
                    if "sj_decomp/tools/" in p.relative_to(prefix).as_posix().lower()]

        self.assertEqual(compiled(code, UNDER_TEST, SJD), [])
        found = compiled(control, SJD / "tools")
        self.assertTrue({"run_game", "dosbox_ctl"} <= {p.rsplit("/", 1)[-1].split(".")[0] for p in found}, found)


# -- 17-23, 31, 32: clearing, the run, the layout ------------------------------------------------------
class RunTests(Case):
    SEEDED = ("replay.json", "functions.tsv", "rand.tsv", "events.tsv", "music.tsv", "Trace.TSV", "compare.json",
              "stdout.txt", "stderr.txt", "replay.txt", "shots/old.png", "collect/old/save/X", "before/X",
              "after/X", "views/after/X", "sandbox/save/stale", "prepared", "at_old/X", "c1/X", "timing/shots/t1.png")
    GONE = ("replay.json", "functions.tsv", "rand.tsv", "events.tsv", "music.tsv", "Trace.TSV", "shots",
            "collect", "before", "after", "views", "sandbox/save/stale", "at_old", "c1", "timing")  # [DR-1.0.1 #114]

    def seed(self) -> None:
        shutil.rmtree(self.out, ignore_errors=True)
        for rel in self.SEEDED:
            write(self.out / rel, "old " + rel)
        write(self.out / "meta.json", json.dumps({"collected": {"at_old": [], "..": [], "../keep": []}}))
        write(self.out / "keep.txt", "keep")
        write(self.out / "notes" / "n.txt", "notes")
        write(self.tmp / "keep" / "k.txt", "keep")
        self.assertEqual(len(list(self.out.iterdir())), 23)

    def assert_cleared(self, left: set[str]) -> None:
        for rel in self.GONE:
            self.assertFalse((self.out / rel).exists(), rel)
        for rel in self.SEEDED:
            path = self.out / rel
            self.assertFalse(path.is_file() and path.read_bytes() == b"old " + rel.encode(), rel)
        self.assertEqual({p.name for p in self.out.iterdir()}, left | {"keep.txt", "notes"})
        self.assertEqual((self.out / "keep.txt").read_text(encoding="utf-8"), "keep")
        self.assertTrue((self.out / "notes" / "n.txt").is_file())
        self.assertTrue((self.tmp / "keep" / "k.txt").is_file())

    def test_clearing(self) -> None:
        scen = self.scenario("exe SJ\ncollect X.*\ncollect-now c1\nquit\n")
        run_outputs = {"replay.txt", "prepared", "sandbox", "stdout.txt", "stderr.txt"}
        self.seed()
        self.fake(exit=1)
        code, _, err = self.drive(scen, "--no-orig")
        self.assertEqual(code, 1, err)
        self.assert_cleared(run_outputs | {"meta.json", "compare.json"})
        self.assertEqual(json.loads((self.out / "meta.json").read_text(encoding="utf-8"))["collected"],
                         {"before": []})
        self.assertFalse(self.compare()["replay"]["present"])
        self.seed()
        self.fake(exit=3, stderr=b"replay: x\n")
        self.assertEqual(self.drive(scen, "--no-orig")[0], 2)
        self.assert_cleared(run_outputs)
        self.seed()
        code, _, err = self.drive(scen, "--no-run")
        self.assertEqual(code, 0, err)
        self.assert_cleared({"replay.txt", "prepared", "sandbox"})
        self.seed()
        self.fake(exit=1, files={"replay.json": replay_json()})
        self.assertEqual(self.drive(scen, "--no-orig")[0], 1)
        self.assertEqual((self.out / "replay.json").read_bytes(), replay_json())
        self.assertTrue(self.compare()["replay"]["present"])

    def test_run_command(self) -> None:
        scen = self.scenario("exe SJ\nquit\n")
        out_bytes, err_bytes = b"out\r\nline \xe9\x00", b"err\rline \xff\n"
        self.fake(exit=1, stdout=out_bytes, stderr=err_bytes)
        os.chdir(self.tmp)
        self.addCleanup(os.chdir, REPO)
        code, _, err = self.cli(scen, "--out", "out", "--orig", "orig", "--traced", "traced", "--install",
                                self.install.relative_to(self.tmp), "--port", "fake_port.py", "--no-orig")
        self.assertEqual(code, 1, err)
        argv = self.record()["argv"]
        self.assertEqual(argv[0::2], ["--replay", "--install", "--data", "--out"])
        self.assertTrue(all(pathlib.Path(a).is_absolute() for a in argv[1::2]), argv)
        for got, want in zip(argv[1::2], (self.out / "replay.txt", self.install, self.out / "sandbox", self.out)):
            self.assertTrue(os.path.samefile(got, want), (got, want))
        self.assertTrue(os.path.samefile(self.record()["cwd"], self.out))
        self.assertEqual((self.out / "stdout.txt").read_bytes(), out_bytes)
        self.assertEqual((self.out / "stderr.txt").read_bytes(), err_bytes)

    def test_timeout(self) -> None:
        self.fake(sleep=60, exit=0)
        t0 = time.monotonic()
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig", "--timeout", "1")
        self.assertLess(time.monotonic() - t0, 20)
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertEqual(report["port"], {"exit_code": None, "timed_out": True})
        self.assertEqual(report["replay"], {"present": False, "end": None, "tick": None, "exit_code": None,
                                            "fatal": None})
        self.assertEqual(report["result"], "fail")
        pid = self.record()["pid"]
        listing = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"], capture_output=True, text=True,
                                 check=False).stdout
        self.assertNotIn(f" {pid} ", listing)

    def test_command_line_refusals(self) -> None:
        """[DR-1.0.1 #47] review cycle 1 (TA Command line): a missing --except file in a full run, and a --timeout
        that is no positive number of seconds, are setup errors before any write."""
        scen = self.scenario("exe SJ\nquit\n")
        self.fake(exit=1)
        rows = [("--except", ("--except", self.tmp / "absent.txt"))]
        rows += [("--timeout", ("--timeout", value)) for value in ("0", "-1", "nan", "inf", "x")]
        for says, extra in rows:
            with self.subTest(extra):
                code, _, err = self.drive(scen, "--no-orig", *extra)
                self.assertEqual(code, 2, extra)
                self.assertIn(says, err)
                self.assertFalse(self.out.exists())
                self.assertFalse(self.port.with_suffix(".record.json").exists())
        code, _, err = self.drive(scen, "--no-orig", "--timeout", "0.5e2")  # any float spelling of a positive number
        self.assertEqual(code, 1, err)
        self.assertTrue(self.port.with_suffix(".record.json").is_file())

    def test_port_errors(self) -> None:
        scen = self.scenario("exe SJ\nquit\n")
        self.fake(exit=3, stderr=b"replay: x\n")
        code, _, err = self.drive(scen, "--no-orig")
        self.assertEqual(code, 2)
        self.assertIn("replay: x", err)
        shutil.rmtree(self.out)
        code, _, err = self.drive(scen, "--no-orig", port=self.tmp / "absent.exe")
        self.assertEqual(code, 2)
        self.assertIn("--port", err)
        self.assertFalse(self.out.exists())

    LAYOUT_SOURCE = {"SJ.EXE": b"sj", "DEFAULT.PTY": b"prepared-pty", "DEFAULT.CRW": b"crw", "S3.GSF": b"s3gsf",
                     "SUB/S9.GSF": b"s9gsf", "CAPLOG.LOG": b"caplog", "ART/STR6.INV": b"str6", "TEMP.GSF": b"tempgsf"}
    LAYOUT_GLOBS = "collect DEFAULT.* ART/STR6.INV S3.* CAPLOG.* NONE.*\n"

    def layout_run(self, files, globs=LAYOUT_GLOBS, expect=None) -> dict:
        install = self.make_install(self.LAYOUT_SOURCE, self.tmp / "src")
        scen = self.scenario("exe SJ\n" + globs + "collect-now at_otc\nquit\n", expect=expect)
        self.fake(exit=1, files=files, data_files={"current/DEFAULT.PTY": b"changed-by-the-run"})
        code, _, err = self.drive(scen, "--no-orig", install=install)
        self.assertEqual(code, 1, err)
        return json.loads((self.out / "meta.json").read_text(encoding="utf-8"))

    def test_layout(self) -> None:
        shots = [{"name": "a", "tick": 0, "ok": True}, {"name": "b", "tick": 0, "ok": False},
                 {"name": "a", "tick": 0, "ok": True}]
        replay = replay_json(shots=shots, collects=[{"name": "after", "tick": 0, "ok": True}])
        files = {"collect/after/save/S3.GSF": b"s3gsf", "collect/after/save/sub/s9.gsf": b"s9gsf",
                 "collect/after/save/DEFAULT.PTY": b"A-bytes", "collect/after/save/P704BA.GSF": b"new-save",
                 "collect/after/current/default.pty": b"B-bytes-longer", "collect/after/current/STR6.INV": b"str6",
                 "collect/after/current/CAPLOG.LOG": b"caplog", "collect/at_otc/save/S3.GSF": b"otc-s3",
                 "collect/at_otc/current/DEFAULT.PTY": b"otc-pty", "shots/a.png": b"png", "replay.json": replay,
                 "collect/stray/save/S3.GSF": b"stray"}  # neither after nor a collect-now: never laid out
        meta = self.layout_run(files)
        self.assertEqual(sorted(p.name for p in (self.out / "views").iterdir()), ["after", "at_otc"])
        self.assertFalse((self.out / "stray").exists())
        after = tree(self.out / "after")
        self.assertEqual(after, {"DEFAULT.PTY": b"B-bytes-longer", "ART/STR6.INV": b"str6", "S3.GSF": b"s3gsf",
                                 "CAPLOG.LOG": b"caplog"})
        self.assertEqual(tree(self.out / "at_otc"), {"DEFAULT.PTY": b"otc-pty", "S3.GSF": b"otc-s3"})
        self.assertEqual(tree(self.out / "before"), {"DEFAULT.PTY": b"prepared-pty", "DEFAULT.CRW": b"crw",
                                                     "ART/STR6.INV": b"str6", "S3.GSF": b"s3gsf",
                                                     "CAPLOG.LOG": b"caplog"})
        self.assertIn("SUB/S9.GSF", tree(self.out / "views" / "after"))
        self.assertEqual(meta, {
            "scenario": "sc", "mode": "port", "shots": ["a", "a"],
            "collected": {"before": ["ART/STR6.INV", "CAPLOG.LOG", "DEFAULT.CRW", "DEFAULT.PTY", "S3.GSF"],
                          "after": ["ART/STR6.INV", "CAPLOG.LOG", "DEFAULT.PTY", "S3.GSF"],
                          "at_otc": ["DEFAULT.PTY", "S3.GSF"]},
            "sandbox": {"changes": [
                {"path": "DEFAULT.CRW", "kind": "deleted", "size_before": 3, "size_after": None},
                {"path": "DEFAULT.PTY", "kind": "changed", "size_before": 12, "size_after": 14},
                {"path": "P704BA.GSF", "kind": "new", "size_before": None, "size_after": 8}]},
            "replay": json.loads(replay)})
        self.assertEqual((self.out / "meta.json").read_text(encoding="utf-8"),
                         json.dumps(meta, indent=1, sort_keys=True) + "\n")

    def test_layout_handoff(self) -> None:
        base = {"collect/after/save/S3.GSF": b"s3gsf", "collect/after/save/SUB/S9.GSF": b"s9gsf",
                "collect/after/current/DEFAULT.PTY": b"prepared-pty", "collect/after/current/DEFAULT.CRW": b"crw",
                "collect/after/current/STR6.INV": b"str6", "collect/after/current/CAPLOG.LOG": b"caplog",
                "replay.json": replay_json()}
        globs = "collect DEFAULT.* TEMP.*\n"
        meta = self.layout_run(dict(base, **{"collect/after/handoff/TEMP.GSF": b"temp-changed"}), globs)
        self.assertEqual(tree(self.out / "after")["TEMP.GSF"], b"temp-changed")
        self.assertEqual(meta["sandbox"]["changes"], [{"path": "TEMP.GSF", "kind": "changed", "size_before": 7,
                                                       "size_after": 12}])
        meta = self.layout_run(base, globs)
        self.assertEqual(meta["sandbox"]["changes"], [])
        self.assertNotIn("TEMP.GSF", tree(self.out / "after"))
        # [DR-1.0.1 #61] the real port's usual case: an empty collect/after/handoff, so TEMP.GSF was deleted (AD-12)
        install = self.make_install(self.LAYOUT_SOURCE, self.tmp / "src")
        scen = self.scenario("exe SJ\n" + globs + "collect-now at_otc\nquit\n")
        self.fake(exit=1, files=base, dirs=["collect/after/handoff"],
                  data_files={"current/DEFAULT.PTY": b"changed-by-the-run"})
        code, _, err = self.drive(scen, "--no-orig", install=install)
        self.assertEqual(code, 1, err)
        self.assertEqual(list((self.out / "collect" / "after" / "handoff").iterdir()), [])
        meta = json.loads((self.out / "meta.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["sandbox"]["changes"], [{"path": "TEMP.GSF", "kind": "deleted", "size_before": 7,
                                                       "size_after": None}])

    def test_layout_empty_folder(self) -> None:
        """[DR-1.0.1 #195] CP_195 SB-4 (TA-1.0.1.7 §4.8, AD-11): the empty save/ART that LAYOUT_SOURCE's ART/ gives,
        kept in the collect, is no entry of the stores' manifest, the views, the collected lists or the changes."""
        install = self.make_install(self.LAYOUT_SOURCE, self.tmp / "src")
        scen = self.scenario("exe SJ\ncollect *\nquit\n")
        same = {"collect/after/save/S3.GSF": b"s3gsf", "collect/after/save/SUB/S9.GSF": b"s9gsf",
                "collect/after/current/DEFAULT.PTY": b"prepared-pty", "collect/after/current/DEFAULT.CRW": b"crw",
                "collect/after/current/STR6.INV": b"str6", "collect/after/current/CAPLOG.LOG": b"caplog",
                "collect/after/handoff/TEMP.GSF": b"tempgsf", "replay.json": replay_json()}
        self.fake(exit=1, files=same, dirs=["collect/after/save/ART"])
        code, _, err = self.drive(scen, "--no-orig", install=install)
        self.assertEqual(code, 1, err)
        self.assertTrue((self.out / "sandbox" / "save" / "ART").is_dir())
        self.assertTrue((self.out / "collect" / "after" / "save" / "ART").is_dir())
        self.assertEqual(sorted(self.calls()[0]["data"]), ["current/CAPLOG.LOG", "current/DEFAULT.CRW",
                                                            "current/DEFAULT.PTY", "current/STR6.INV",
                                                            "handoff/TEMP.GSF", "save/S3.GSF", "save/SUB/S9.GSF"])
        manifest = ps.stores_manifest(self.out / "sandbox")
        self.assertEqual(sorted(manifest["save"]), ["S3.GSF", "SUB/S9.GSF"])
        self.assertFalse(any("ART" in m for m in manifest.values()))
        meta = json.loads((self.out / "meta.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["sandbox"]["changes"], [])
        self.assertEqual(meta["collected"]["after"], ["ART/STR6.INV", "CAPLOG.LOG", "DEFAULT.CRW", "DEFAULT.PTY",
                                                      "S3.GSF", "SUB/S9.GSF", "TEMP.GSF"])
        self.assertTrue(meta["collected"]["before"])
        self.assertFalse(any("ART" in names for names in meta["collected"].values()))
        self.assertNotIn("ART", tree(self.out / "views" / "after"))

    def test_layout_without_globs(self) -> None:
        """[DR-1.0.1 #47] review cycle 1: without collect globs (so without collect-now: dosbox_trace needs the
        header), collected is {} and no folder is laid out, while the view of after is built and a stray
        collect/<x>/ is left alone."""
        install = self.make_install(self.LAYOUT_SOURCE, self.tmp / "src")
        scen = self.scenario("exe SJ\nquit\n")
        self.fake(exit=1, files={"collect/after/save/S3.GSF": b"s3gsf", "collect/after/current/default.pty": b"after",
                                 "collect/stray/save/S3.GSF": b"stray", "replay.json": replay_json()})
        code, _, err = self.drive(scen, "--no-orig", install=install)
        self.assertEqual(code, 1, err)
        meta = json.loads((self.out / "meta.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["collected"], {})
        self.assertEqual(sorted(p.name for p in (self.out / "views").iterdir()), ["after"])
        self.assertEqual(tree(self.out / "views" / "after"), {"S3.GSF": b"s3gsf", "DEFAULT.PTY": b"after"})
        for name in ("before", "after", "stray"):
            self.assertFalse((self.out / name).exists(), name)
        self.assertEqual(tree(self.out / "collect" / "stray"), {"save/S3.GSF": b"stray"})
        changes = {c["path"]: c["kind"] for c in meta["sandbox"]["changes"]}
        self.assertEqual(changes["DEFAULT.PTY"], "changed")
        self.assertNotIn("S3.GSF", changes)

    def test_layout_no_after(self) -> None:
        meta = self.layout_run({"collect/at_otc/save/S3.GSF": b"otc-s3"}, expect="files DEFAULT.PTY\n")
        self.assertFalse((self.out / "after").exists())
        self.assertEqual((meta["sandbox"], meta["replay"], meta["shots"]), ({}, None, []))
        self.assertEqual(tree(self.out / "at_otc"), {"S3.GSF": b"otc-s3"})
        savediff = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"]
        self.assertEqual(len(savediff), 1)
        self.assertEqual((savediff[0]["status"], savediff[0]["problems"]), ("fail", 1))
        self.assertTrue(any("no sandbox changes" in line for line in savediff[0]["report"]))

    def test_no_run_outputs(self) -> None:
        self.port = self.tmp / "absent_port.exe"
        self.patch("port_command", mock.Mock(side_effect=AssertionError("port_command")))
        code, out, err = self.drive(self.scenario("exe SJ\nrun 1s\nshot a\nquit\n"), "--no-run",
                                    "--except", self.tmp / "absent.txt")
        self.assertEqual(code, 0, err)
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), ["prepared", "replay.txt", "sandbox"])
        self.assertIn("start SJ", out)
        self.assertIn("6 lines", out)
        self.assertIn("provisional", out)

    def test_real_port(self) -> None:
        port = BUILD / "sjport.exe"
        if not port.is_file():
            self.skipTest(f"no msvc-debug build at {port}")
        self.patch("port_command", lambda p: [str(p)])
        # [DR-1.0.1 #184] TA-1.0.1.7 §4.8 (CP_184 D-9): TINY_INSTALL's S3.* are no save the take-in can read, so
        # the real port refuses the replay; without them it runs as before
        code, _, err = self.drive(self.scenario("exe SJ\nrun 1s\nshot a\nquit\n"), "--no-orig", port=port)
        self.assertEqual(code, 2, err)
        self.assertIn("replay: unreadable save", err)
        tiny = {rel: data for rel, data in TINY_INSTALL.items() if not rel.startswith("S3.")}
        self.assertEqual(len(tiny), len(TINY_INSTALL) - 3)
        self.install = self.make_install(tiny, self.tmp / "tiny")
        code, _, err = self.drive(self.scenario("exe SJ\nrun 1s\nshot a\nquit\n"), "--no-orig", port=port)
        self.assertEqual(code, 1, err)
        replay = json.loads((self.out / "replay.json").read_text(encoding="utf-8"))
        self.assertEqual(replay["end"], "fatal")
        meta = json.loads((self.out / "meta.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["replay"], replay)
        # [DR-1.0.1 #61] the real collect's hand-off part, and the real port left the installation alone
        self.assertTrue((self.out / "collect" / "after" / "handoff").is_dir())
        # [DR-1.0.1 #195] CP_195 SB-5: TINY_INSTALL's ART/ gives save/ART; the take-in and the collect keep it
        self.assertTrue((self.out / "sandbox" / "save" / "ART").is_dir())
        self.assertTrue((self.out / "collect" / "after" / "save" / "ART").is_dir())
        self.assertNotIn("ART", [c["path"] for c in meta["sandbox"]["changes"]])
        report = self.compare()
        self.assertGreater(report["install"]["files"], 0)
        self.assertEqual(report["install"], {"status": "pass", "files": len(tiny), "added": [], "removed": [],
                                             "changed": [], "reason": None})


# -- 24-30: the comparisons and the report ----------------------------------------------------------
def frame() -> tuple[bytes, bytes]:
    """An asymmetric frame (64,000 indices) and a 6-bit palette with R, G and B apart."""
    idx = bytes((x * 7 + y * 13 + (x * y) % 5) % 256 for y in range(200) for x in range(320))
    pal = bytes(v for i in range(256) for v in (i % 64, (i * 3 + 1) % 64, (i * 5 + 2) % 64))
    return idx, pal


def png_of(idx, pal, change=(), mode="RGB", size=(320, 200)) -> bytes:
    from PIL import Image  # noqa: PLC0415
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "f.png")
        assert ctl.render_mode13(idx, pal, path)
        with Image.open(path) as img:
            img = img.convert("RGB")
        for x, y in change:
            r, g, b = img.getpixel((x, y))
            img.putpixel((x, y), (255 - r, g, b))
        if size != (320, 200):
            img = img.crop((0, 0) + size)
        buf = io.BytesIO()
        img.convert(mode).save(buf, "PNG")
        return buf.getvalue()


class CompareTests(Case):
    def shots_run(self, *extra, orig=True) -> dict[str, dict]:
        idx, pal = frame()
        names = ["s_equal", "s_one", "s_two", "s_nopng", "s_notok", "s_off", "s_big", "s_noorig", "s_noidx", "s_nopal"]
        text = "exe SJ\n" + "".join(f"shot {n}\n" for n in names) + "quit\n"
        scen = self.scenario(text)
        good = png_of(idx, pal, mode="RGBA")
        files = {"replay.json": replay_json(shots=[{"name": n, "tick": 0, "ok": n != "s_notok"} for n in names])}
        for n in names:
            files[f"shots/{n}.idx"], files[f"shots/{n}.pal"] = idx, pal
            files[f"shots/{n}.png"] = good
        del files["shots/s_nopng.png"], files["shots/s_noidx.idx"], files["shots/s_nopal.pal"]  # review cycle 1
        # s_off: the PNG equals the original's, but its own .idx says otherwise at one pixel
        files["shots/s_off.idx"] = idx[:3210] + bytes([(idx[3210] + 1) % 256]) + idx[3211:]
        files["shots/s_big.png"] = png_of(idx, pal, size=(320, 201), mode="RGBA")
        self.fake(exit=1, files=files)
        orig_shots = {n: png_of(idx, pal) for n in names if n != "s_noorig"}
        orig_shots["s_one"] = png_of(idx, pal, change=[(300, 150)])
        orig_shots["s_two"] = png_of(idx, pal, change=[(319, 199), (7, 3)])
        shutil.rmtree(self.orig, ignore_errors=True)
        if orig:
            fake_orig(self.orig, text, [], 0, shots=orig_shots)
        code, _, err = self.drive(scen, *extra)
        self.assertEqual(code, 1, err)
        return {c["name"]: c for c in self.compare()["comparisons"] if c["kind"] == "shot"}

    def test_shots(self) -> None:
        idx, pal = frame()
        self.assertEqual(len(idx), 64000)
        self.assertGreater(len(set(idx)), 200)
        self.assertNotEqual(idx[:320], idx[320:640])
        shots = self.shots_run()
        self.assertEqual(len(shots), 10)
        self.assertEqual((shots["s_equal"]["status"], shots["s_equal"]["differing"], shots["s_equal"]["consistent"]),
                         ("pass", 0, True))
        one = shots["s_one"]
        self.assertEqual((one["status"], one["differing"]), ("fail", 1))
        r, g, b = png_pixel(png_of(idx, pal), 300, 150)
        self.assertEqual(one["first"], {"x": 300, "y": 150, "port": [r, g, b], "orig": [255 - r, g, b]})
        self.assertEqual((shots["s_two"]["differing"], shots["s_two"]["first"]["x"], shots["s_two"]["first"]["y"]),
                         (2, 7, 3))
        for name in ("s_nopng", "s_notok", "s_off", "s_big", "s_noidx", "s_nopal"):
            self.assertEqual(shots[name]["status"], "fail", name)
        self.assertEqual([shots[n]["reason"] for n in ("s_nopng", "s_noidx", "s_nopal")],
                         ["missing s_nopng.png", "missing s_noidx.idx", "missing s_nopal.pal"])
        self.assertIs(shots["s_off"]["consistent"], False)
        self.assertEqual(shots["s_noorig"]["status"], "unavailable")
        shots = self.shots_run("--no-orig", orig=False)
        self.assertEqual({c["status"] for c in shots.values()}, {"unavailable"})

    def test_repeated_shot(self) -> None:
        """[DR-1.0.1 #47] review cycle 1 (TA Comparisons): one entry per distinct shot name, judged by the last
        replay.json record of that name."""
        idx, pal = frame()
        text = "exe SJ\nshot s\nrun 1s\nshot s\nquit\n"
        for oks, status, code in (((True, False), "fail", 1), ((False, True), "pass", 0)):
            with self.subTest(oks=oks):
                records = [{"name": "s", "tick": t, "ok": ok} for t, ok in zip((0, 18), oks)]
                self.fake(exit=1, files={"shots/s.png": png_of(idx, pal, mode="RGBA"), "shots/s.idx": idx,
                                         "shots/s.pal": pal, "replay.json": replay_json(shots=records)})
                shutil.rmtree(self.orig, ignore_errors=True)
                fake_orig(self.orig, text, [], 18, shots={"s": png_of(idx, pal)})
                self.assertEqual(self.drive(self.scenario(text))[0], code)
                shots = [c for c in self.compare()["comparisons"] if c["kind"] == "shot"]
                self.assertEqual([(c["name"], c["status"]) for c in shots], [("s", status)])

    def test_report_fields(self) -> None:
        """[DR-1.0.1 #47] review cycle 1 (TA Command line, Report and exit code): an existing <orig>/meta.json is
        used with --no-orig too, and compare.json carries orig, port, replay, comparisons, counts and result."""
        idx, pal = frame()
        text = "exe SJ\nrun 1s\nuntil-exe SF3 max 2s step 0.5s\nshot a\nexit 2s\n"
        model = self.model(text, [1])
        records = model.untils_records()
        self.assertEqual(records, [(27, 2000000, True)])
        bios = model.tick_count - 5  # the program left before the end tick
        fake_orig(self.orig, text, records, bios, execs=1, shots={"a": png_of(idx, pal)})
        fatal = {"kind": "port", "code": 0, "what": "sj_main"}
        self.fake(exit=1, files={"shots/a.png": png_of(idx, pal, mode="RGBA"), "shots/a.idx": idx, "shots/a.pal": pal,
                                 "replay.json": replay_json(end="fatal", tick=123, exit_code=5,
                                                            shots=[{"name": "a", "tick": 27, "ok": True}])})
        code, out, err = self.drive(self.scenario(text), "--no-orig")
        self.assertEqual(code, 1, err)
        self.run_original.assert_not_called()
        script = (self.out / "replay.txt").read_text(encoding="ascii")
        self.assertIn("# untils: the original's --fast run\n", script)
        self.assertIn("\nsync 1 27\n", script)
        no_traced = f"no traced run at {self.traced.as_posix()}"
        report = {"scenario": "sc", "orig": self.orig.as_posix(), "port": {"exit_code": 1, "timed_out": False},
                  "replay": {"present": True, "end": "fatal", "tick": 123, "exit_code": 5, "fatal": fatal},
                  "comparisons": [
                      # [DR-1.0.1 #114] tick, window and offset (null: no timing check)
                      {"kind": "shot", "name": "a", "status": "pass", "reason": None, "consistent": True,
                       "differing": 0, "first": None, "tick": 27, "window": None, "offset": None},
                      {"kind": "functions", "run": None, "status": "unavailable", "reason": no_traced,
                       "waits": None},
                      *no_music("no music.tsv"),  # [DR-1.0.1 #378]
                      {"kind": "exit", "status": "fail", "end": "fatal", "tick": 123, "orig_bios_ticks": bios}],
                  "counts": {"pass": 1, "fail": 1, "unavailable": 3},
                  "install": {"status": "pass", "files": len(TINY_INSTALL), "added": [], "removed": [], "changed": [],
                              "reason": None},
                  "timing": None, "frames": None, "result": "fail"}  # [DR-1.0.1 #202] frames
        self.assertEqual(self.compare(), report)
        self.assertEqual((self.out / "compare.json").read_text(encoding="utf-8"),
                         json.dumps(report, indent=1, sort_keys=True) + "\n")
        self.assertEqual(out, "shot a: pass (0 pixels differ)\n"
                              f"functions: unavailable ({no_traced})\n" + no_music_lines("no music.tsv")
                              + f"exit: fail (end fatal, tick 123, original bios_ticks {bios})\n"
                              f"install: pass ({len(TINY_INSTALL)} files)\n"
                              "result fail: 1 pass, 1 fail, 3 unavailable\n")

    def test_png_matches_render_mode13(self) -> None:
        program = BUILD / "test_app_replay.exe"
        if not program.is_file():
            self.skipTest(f"no msvc-debug build at {program}")
        from PIL import Image  # noqa: PLC0415
        proc = subprocess.run([str(program), "--replay", str(REPO / "tests/app/replay_det.txt"), "--install",
                               "unused", "--data", str(REPO / "tests/app/replay_data"), "--out", str(self.out)],
                              capture_output=True, timeout=60, check=False)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        pngs = sorted((self.out / "shots").glob("*.png"))
        self.assertEqual(len(pngs), 6)
        pictures, colours = set(), []
        for png in pngs:
            own = png_of_raw(png.with_suffix(".idx").read_bytes(), png.with_suffix(".pal").read_bytes())
            with Image.open(png) as img:
                rgb = img.convert("RGB")
                self.assertEqual(rgb.tobytes(), own, png.name)
                pictures.add(rgb.tobytes())
                colours.append(len(set(rgb.getdata())))
        self.assertGreaterEqual(len(pictures), 3)
        self.assertGreater(max(colours), 16)

    def test_savediff(self) -> None:
        files = {"replay.json": replay_json(), "collect/after/current/DEFAULT.PTY": b"pty-changed",
                 "collect/after/current/CAPLOG.LOG": b"caplog-changed", "collect/after/save/S3.GSF": b"s3-gsf",
                 "collect/after/save/S3.PTY": b"s3-pty", "collect/after/save/S3.SFI": b"s3-sfi",
                 "collect/after/save/DEFAULT.NAM": b"n" * 60, "collect/after/current/STR6.INV": b"str6-inv"}
        self.install = self.make_install(dict(TINY_INSTALL, **{"CAPLOG.LOG": b"caplog"}), self.tmp / "src")
        for expect, extra, status, problems in (
                ("files DEFAULT.PTY CAPLOG.LOG\n", {}, "pass", 0),
                ("files DEFAULT.PTY CAPLOG.LOG\n", {"collect/after/save/X.DAT": b"x"}, "fail", 1)):
            with self.subTest(extra=extra):
                self.fake(exit=1, files=dict(files, **extra))
                scen = self.scenario("exe SJ\ncollect DEFAULT.*\nquit\n", expect=expect)
                self.assertEqual(self.drive(scen, "--no-orig")[0], 0 if status == "pass" else 1)
                entry = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"]
                self.assertEqual(len(entry), 1)
                self.assertEqual((entry[0]["status"], entry[0]["problems"]), (status, problems))
                self.assertEqual(any("UNEXPECTED FILE X.DAT" in line for line in entry[0]["report"]), bool(extra))
        rol = SJD / "work" / "game" / "SPELLJAM" / "PORT30.ROL"
        if not rol.is_file():
            self.skipTest(f"no {rol}")
        self.install = self.make_install({"SJ.EXE": b"sj", "PORT30.ROL": rol.read_bytes()}, self.tmp / "src_rol")
        changed = write(self.tmp / "rol" / "PORT30.ROL", rol.read_bytes())
        self.assertEqual(sd.set_field(str(changed), "fields.loan", 10), 0)
        self.fake(exit=1, files={"replay.json": replay_json(),
                                 "collect/after/current/PORT30.ROL": changed.read_bytes()})
        for rule, status in (("change fields.loan 0 -> 10", "pass"), ("change fields.loan 0 -> 11", "fail")):
            with self.subTest(rule):
                scen = self.scenario("exe SJ\ncollect PORT30.ROL\nquit\n",
                                     expect=f"pair before/PORT30.ROL after/PORT30.ROL\n{rule}\n")
                self.assertEqual(self.drive(scen, "--no-orig")[0], 0 if status == "pass" else 1)
                entry = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"][0]
                self.assertEqual(entry["status"], status)
                self.assertEqual(any("WRONG" in line for line in entry["report"]), status == "fail")
        self.fake(exit=1, files={"replay.json": replay_json()})
        for expect, kinds in (("bad line\n", ["unavailable"]), (None, [])):
            with self.subTest(expect=expect):
                scen = self.scenario("exe SJ\nquit\n", name=f"sc{len(kinds)}", expect=expect)
                self.assertEqual(self.drive(scen, "--no-orig")[0], 1)
                self.assertEqual([c["status"] for c in self.compare()["comparisons"] if c["kind"] == "savediff"],
                                 kinds)

    LAYERS = {("SJ", "k_a"): "game", ("SJ", "k_b"): "game", ("SJ", "k_c"): "game", ("SJ", "k_d"): "game",
              ("SJ", "k_p"): "platform", ("SJ", "k_n"): None, ("SF3", "k_a"): "game", ("SF3", "k_e"): "game",
              ("OTC", "k_o"): "game"}

    def functions(self, orig_rows, port_rows, replay=None, excepted=(), header=None, traced=True,
                  exe="SJ") -> list[dict]:
        if traced:
            self.fake_traced()  # [DR-1.0.1 #289]
        if port_rows is not None:
            write(self.out / "functions.tsv", (header or "run\tmodule\tfunction\tcalls\tfirst") + "\n"
                  + "".join("\t".join(map(str, r)) + "\n" for r in port_rows))
        self.trace_map.side_effect = None
        self.trace_map.return_value = [
            {"exe": exe, "run": run, "key": key, "name": name, "calls": str(calls), "executions": "9", "csips": "3",
             "first": str(first)} for exe, run, key, name, calls, first in orig_rows]
        self.patch("load_layers", lambda exes: dict(self.LAYERS))
        return ps.compare_functions({"exe": exe, "steps": []}, self.out, self.traced, replay, set(excepted))

    ORIG = [("SJ", "SJ", "k_a", "fa", 5, 10), ("SJ", "SJ", "k_p", "plat", 1, 11), ("SJ", "SJ", "k_b", "fb", 2, 12),
            ("SJ", "SJ", "k_n", "j_ovl", 1, 13), ("SJ", "SJ", "k_x", "STUB", 1, 14), ("SJ", "SJ", "k_c", "fc", 1, 15)]

    def test_functions(self) -> None:
        same = [(0, "SJ", "fa", 4, 1), (0, "SJ", "fb", 2, 2), (0, "SJ", "fc", 1, 3)]
        e = self.functions(self.ORIG, same, replay={"switches": []})
        self.assertEqual(len(e), 1)
        self.assertEqual((e[0]["run"], e[0]["status"], e[0]["missing"], e[0]["extra"], e[0]["first_difference"]),
                         ("SJ", "pass", [], [], None))
        self.assertEqual(e[0]["calls_differ"], [{"function": "fa", "port": 4, "orig": 5}])
        self.assertEqual((e[0]["unlayered"], e[0]["orig_functions"]), (2, 3))
        # [DR-1.0.1 #47] review cycle 1: the original's order is its rows' first, not the order they come in
        self.assertEqual(self.functions(list(reversed(self.ORIG)), same, replay={"switches": []}), e)
        e = self.functions(self.ORIG, same[:2], replay={"switches": []})[0]
        self.assertEqual((e["status"], e["missing"]), ("fail", ["fc"]))
        e = self.functions(self.ORIG, same + [(0, "SJ", "fz", 1, 4)], replay={"switches": []})[0]
        self.assertEqual((e["status"], e["extra"]), ("fail", ["fz"]))
        orig = self.ORIG + [("SJ", "SJ", "k_d", "fd", 1, 16)]
        e = self.functions(orig, [(0, "SJ", "fa", 5, 1), (0, "SJ", "fd", 1, 2), (0, "SJ", "fc", 1, 3)],
                           replay={"switches": []})[0]
        self.assertEqual((e["missing"], e["first_difference"]), (["fb"], {"position": 2, "orig": "fc", "port": "fd"}))
        e = self.functions(self.ORIG, [(0, "SJ", "fa", 5, 1), (0, "SJ", "fc", 1, 2)], replay={"switches": []},
                           excepted=["fb"])[0]
        self.assertEqual(e["status"], "pass")
        e = self.functions(self.ORIG, same, replay={"switches": []}, excepted=["fb"])[0]
        self.assertEqual((e["status"], e["missing"], e["extra"]), ("pass", [], []))
        orig = [("SF3", "SF3", "k_a", "ga", 1, 1), ("OTC", "OTC", "k_o", "oa", 1, 5),
                ("SF3", "SF3#2", "k_e", "ge", 1, 9)]
        port = [(0, "SF3", "ga", 1, 1), (1, "OTC", "oa", 1, 1), (2, "SF3", "ge", 1, 1)]
        switches = {"switches": [{"n": 1, "module": "OTC"}, {"n": 2, "module": "SF3"}]}
        for replay in (switches, None):
            e = self.functions(orig, port, replay=replay, exe="SF3")
            self.assertEqual([(x["run"], x["status"], x["orig_functions"]) for x in e],
                             [("SF3", "pass", 1), ("OTC", "pass", 1), ("SF3#2", "pass", 1)])
        e = self.functions(self.ORIG, [], replay={"switches": []})
        self.assertEqual((e[0]["run"], e[0]["status"], e[0]["missing"]), ("SJ", "fail", ["fa", "fb", "fc"]))
        (self.out / "functions.tsv").unlink()
        e = self.functions(self.ORIG, None, replay={"switches": []})
        self.assertEqual((len(e), e[0]["status"]), (1, "fail"))
        e = self.functions(self.ORIG, same, replay={"switches": []}, header="run\tmodule\tfunction\tcount\tfirst")
        self.assertEqual((len(e), e[0]["status"]), (1, "fail"))
        e = self.functions([("SJ", "SJ", "k_a", "f\tg", 1, 1)], [(0, "SJ", "f\\tg", 1, 1)], replay={"switches": []})
        self.assertEqual((e[0]["status"], e[0]["orig_functions"]), ("pass", 1))
        self.trace_map.reset_mock()
        shutil.rmtree(self.traced)
        e = self.functions(self.ORIG, same, replay={"switches": []}, traced=False)
        self.assertEqual((len(e), e[0]["status"]), (1, "unavailable"))
        self.trace_map.assert_not_called()

    def test_except_in_a_run(self) -> None:
        """[DR-1.0.1 #47] review cycle 1 (TA Command line): --except FILE in a full run, one name per line, `#`
        lines and blank lines skipped, the names left out on both sides."""
        orig = [("k_a", "fa", 10), ("k_b", "fb", 11), ("k_c", "fc", 12), ("k_d", "fd", 13), ("k_z", "#fz", 14)]
        self.trace_map.side_effect = None
        self.trace_map.return_value = [{"exe": "SJ", "run": "SJ", "key": k, "name": n, "calls": "1", "executions": "1",
                                        "csips": "1", "first": str(f)} for k, n, f in orig]
        self.patch("load_layers", lambda exes: {("SJ", k): "game" for k, _, _ in orig})
        self.fake_traced()  # [DR-1.0.1 #289]
        # the port: fb after fc, fd never, and a function whose name is the comment line #fz
        tsv = "run\tmodule\tfunction\tcalls\tfirst\n" + "".join(f"0\tSJ\t{n}\t1\t{i}\n"
                                                                 for i, n in enumerate(("fa", "fc", "fb", "#fz"), 1))
        self.fake(exit=1, files={"replay.json": replay_json(), "functions.tsv": tsv.encode("ascii")})
        names = write(self.tmp / "except.txt", "# fa and fc stay compared\n#fz\n\n  fb  \nfd\n")
        scen = self.scenario("exe SJ\nquit\n")
        code, out, err = self.drive(scen, "--no-orig", "--except", names)
        self.assertEqual(code, 0, err)
        self.trace_map.assert_called_once()
        self.assertEqual(self.compare()["comparisons"], [
            {"kind": "functions", "run": "SJ", "status": "pass", "missing": [], "extra": [], "first_difference": None,
             "differences": [], "waits": None,  # [DR-1.0.1 #289]
             "calls_differ": [], "unlayered": 0, "orig_functions": 3, "port_functions": 3},
            *no_music("no original run")])  # [DR-1.0.1 #378]
        code, out, err = self.drive(scen, "--no-orig")  # the control: without --except
        self.assertEqual(code, 1, err)
        e = self.compare()["comparisons"][0]
        self.assertEqual((e["status"], e["missing"], e["extra"], e["first_difference"], e["orig_functions"]),
                         ("fail", ["fd"], [], {"position": 2, "orig": "fb", "port": "fc"}, 5))

    def test_trace_map_seam(self) -> None:
        """[DR-1.0.1 #47] review cycle 1 (TA Comparisons): the real trace_map_functions, its subprocess faked;
        a non-zero exit or another header makes the comparison one unavailable entry."""
        self.patch("trace_map_functions", REAL_SEAMS["trace_map_functions"])
        self.patch("load_layers", lambda exes: dict(self.LAYERS))
        self.fake_traced()  # [DR-1.0.1 #289]
        write(self.out / "functions.tsv", "run\tmodule\tfunction\tcalls\tfirst\n0\tSJ\tfa\t1\t1\n0\tSJ\tfb\t1\t2\n")
        rows = "SJ\tSJ\tk_a\tfa\t1\t1\t1\t10\nSJ\tSJ\tk_b\tfb\t1\t1\t1\t11\n"
        good = "exe\trun\tkey\tname\tcalls\texecutions\tcsips\tfirst\n" + rows
        swapped = "exe\trun\tkey\tname\tcalls\texecutions\tfirst\tcsips\n" + rows  # first and csips change places
        calls = []
        for what, stdout, code, status, reason in (
                ("trace_map.py's rows", good, 0, "pass", None),
                ("a non-zero exit", good, 1, "unavailable", "RuntimeError: trace_map.py functions exited 1: boom"),
                ("another header", swapped, 0, "unavailable", "RuntimeError: trace_map.py functions printed the header")):
            def fake_run(cmd, **kwargs):
                calls.append((cmd, kwargs.get("cwd")))
                return subprocess.CompletedProcess(cmd, code, stdout=stdout.encode("utf-8"), stderr=b"warning\nboom\n")

            with self.subTest(what), mock.patch.object(ps.subprocess, "run", fake_run):
                e = ps.compare_functions({"exe": "SJ", "steps": []}, self.out, self.traced, {"switches": []}, set())
                self.assertEqual(len(e), 1)
                self.assertEqual(e[0]["status"], status)
                if reason:
                    self.assertTrue(e[0]["reason"].startswith(reason), e[0]["reason"])
                else:
                    self.assertEqual((e[0]["run"], e[0]["orig_functions"], e[0]["port_functions"]), ("SJ", 2, 2))
        self.assertEqual(calls, [([sys.executable, "-B", "tools/trace_map.py", "functions", str(self.traced)],
                                  self.fake_sjd)] * 3)

    def test_functions_live(self) -> None:
        traced = SJD / "traces" / "p701" / "intro"
        if not (traced / "hits.tsv.gz").is_file() or not (SJD / "work" / "xmatch").is_dir():
            self.skipTest(f"no traced intro run or work/ in {SJD}")
        self.patch("SJ_DECOMP", SJD)  # trace_map.py and the annotations: SJ_decomp itself, read only
        self.patch("trace_map_functions", REAL_SEAMS["trace_map_functions"])
        write(self.out / "functions.tsv", "run\tmodule\tfunction\tcalls\tfirst\n")
        e = ps.compare_functions({"exe": "SJ", "steps": []}, self.out, traced, {"switches": []}, set())
        self.assertEqual(len(e), 1)
        self.assertEqual((e[0]["run"], e[0]["status"], len(e[0]["missing"]), e[0]["unlayered"]), ("SJ", "fail", 62, 7))
        self.assertEqual(e[0]["missing"][:4], ["main", "decomp_buffer_init", "list_init", "list_insert"])

    def test_exit_check(self) -> None:
        sc = dt.parse_scenario("exe SJ\nrun 1s\nexit 20s\n", "sc")
        sc["sha256"] = "x"
        script = ps.convert(sc, None)
        orig = ps.OrigRun(self.tmp, [], 300, None)
        e = ps.compare_exit(script, orig, {"end": "quit", "tick": 77})
        self.assertEqual(e, [{"kind": "exit", "status": "pass", "end": "quit", "tick": 77, "orig_bios_ticks": 300}])
        self.assertEqual(ps.compare_exit(script, orig, {"end": "fatal", "tick": 0})[0]["status"], "fail")
        self.assertEqual(ps.compare_exit(script, orig, {"end": "end", "tick": 382})[0]["status"], "fail")
        self.assertEqual(ps.compare_exit(script, orig, None)[0]["status"], "fail")
        self.assertIsNone(ps.compare_exit(script, None, {"end": "quit", "tick": 1})[0]["orig_bios_ticks"])
        sc = dt.parse_scenario("exe SJ\nrun 1s\nquit\n", "sc")
        sc["sha256"] = "x"
        self.assertEqual(ps.compare_exit(ps.convert(sc, None), orig, {"end": "quit"}), [])

    def test_result_and_exit_code(self) -> None:
        idx, pal = frame()
        good, bad = png_of(idx, pal, mode="RGBA"), png_of(idx, pal, change=[(1, 1)])

        def run(names, orig_names, replay=True, expect=None, extra_files=None):
            shutil.rmtree(self.orig, ignore_errors=True)
            text = "exe SJ\n" + "".join(f"shot {n}\n" for n in names) + "quit\n"
            files = {f"shots/{n}{ext}": data for n in names for ext, data in
                     ((".png", good), (".idx", idx), (".pal", pal))}
            files.update(AFTER_STATE)
            files.update(extra_files or {})
            if replay:
                files["replay.json"] = replay_json(shots=[{"name": n, "tick": 0, "ok": True} for n in names])
            self.fake(exit=1, files=files)
            fake_orig(self.orig, text, [], 0, shots={n: (png_of(idx, pal) if ok else bad)
                                                     for n, ok in orig_names.items()})
            code, out, err = self.drive(self.scenario(text, expect=expect))
            report = self.compare()
            self.assertEqual(out.splitlines()[-1], "result %s: %d pass, %d fail, %d unavailable" % (
                report["result"], report["counts"]["pass"], report["counts"]["fail"],
                report["counts"]["unavailable"]))
            return code, report["counts"], report["result"]

        # every run also has one unavailable functions entry: no traced run at self.traced; [DR-1.0.1 #378] and the
        # two unavailable music entries: no music.tsv
        self.assertEqual(run(["a", "b"], {"a": True, "b": True}),
                         (0, {"pass": 2, "fail": 0, "unavailable": 3}, "pass"))
        self.assertEqual(run(["a", "b"], {"a": True, "b": False}),
                         (1, {"pass": 1, "fail": 1, "unavailable": 3}, "fail"))
        self.assertEqual(run(["a", "b"], {"a": False, "b": True}),
                         (1, {"pass": 1, "fail": 1, "unavailable": 3}, "fail"))
        self.assertEqual(run([], {}, replay=False, expect="files X.DAT\n",
                             extra_files={"collect/after/save/X.DAT": b"x"}),
                         (1, {"pass": 1, "fail": 0, "unavailable": 3}, "fail"))
        self.assertEqual(run(["a"], {}), (1, {"pass": 0, "fail": 0, "unavailable": 4}, "fail"))
        self.assertEqual(run(["a", "b"], {"a": True}), (0, {"pass": 1, "fail": 0, "unavailable": 4}, "pass"))


# -- [DR-1.0.1 #61] the installation check (TA-1.0.1.2 §4.6, AD-15; CP_61 §4) --------------------------------
class InstallTests(Case):
    def two_passing_shots(self, **plan) -> tuple[int, str, str]:
        """A run whose two shot comparisons pass; plan goes to the fake port."""
        idx, pal = frame()
        text = "exe SJ\nshot a\nshot b\nquit\n"
        records = [{"name": n, "tick": 0, "ok": True} for n in "ab"]
        files = {f"shots/{n}{ext}": data for n in "ab"
                 for ext, data in ((".png", png_of(idx, pal, mode="RGBA")), (".idx", idx), (".pal", pal))}
        self.fake(exit=1, files=dict(files, **{"replay.json": replay_json(shots=records)}, **AFTER_STATE), **plan)
        fake_orig(self.orig, text, [], 0, shots={n: png_of(idx, pal) for n in "ab"})
        return self.drive(self.scenario(text))

    def test_install_pass(self) -> None:
        self.fake(exit=1, files={"replay.json": replay_json()})
        code, out, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig")
        self.assertEqual(code, 1, err)
        install = self.compare()["install"]
        self.assertGreater(install["files"], 0)
        self.assertEqual(install, {"status": "pass", "files": 7, "added": [], "removed": [], "changed": [],
                                   "reason": None})
        lines = out.splitlines()
        self.assertEqual(lines[-2:], ["install: pass (7 files)", lines[-1]])
        self.assertTrue(lines[-1].startswith("result fail:"), lines[-1])

    def test_install_detects(self) -> None:
        # the same size with other bytes, another size, a new file at the root and in ART/, a removed file
        self.assertEqual(len(TINY_INSTALL["S3.GSF"]), len(b"S3-GSF"))
        self.assertNotEqual(TINY_INSTALL["S3.GSF"], b"S3-GSF")
        self.fake(exit=1, files={"replay.json": replay_json()},
                  install_files={"S3.GSF": b"S3-GSF", "S3.PTY": b"a longer party", "NEW.DAT": b"n",
                                 "ART/NEW.MDA": b"m"},
                  install_remove=["ART/STR6.INV"])
        code, out, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig")
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertEqual(report["install"], {"status": "fail", "files": 7, "added": ["ART/NEW.MDA", "NEW.DAT"],
                                             "removed": ["ART/STR6.INV"], "changed": ["S3.GSF", "S3.PTY"],
                                             "reason": None})
        self.assertEqual(report["result"], "fail")
        self.assertIn("install: fail (2 added, 1 removed, 2 changed; first ART/NEW.MDA)\n", out)

    def test_install_failure_fails_the_run(self) -> None:
        code, out, err = self.two_passing_shots(install_files={"S3.GSF": b"S3-GSF"})
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertEqual(report["counts"], {"pass": 2, "fail": 0, "unavailable": 3})  # [DR-1.0.1 #378] music's two
        self.assertEqual((report["install"]["status"], report["install"]["changed"]), ("fail", ["S3.GSF"]))
        self.assertEqual(report["result"], "fail")
        self.assertEqual(out.splitlines()[-1], "result fail: 2 pass, 0 fail, 3 unavailable")

    def test_install_control_passes(self) -> None:
        """The same run with the installation left alone passes, so the case above fails on the entry alone."""
        code, out, err = self.two_passing_shots()
        self.assertEqual(code, 0, err)
        report = self.compare()
        self.assertEqual((report["counts"]["pass"], report["install"]["status"], report["result"]),
                         (2, "pass", "pass"))

    def test_install_never_passes_empty_set(self) -> None:
        self.fake(exit=0, files={"replay.json": replay_json(end="quit", exit_code=0, fatal=False)})
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig")
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertTrue(report["replay"]["present"])
        self.assertEqual(report["install"]["status"], "pass")
        self.assertEqual(report["counts"], {"pass": 0, "fail": 0, "unavailable": 3})  # [DR-1.0.1 #378] music's two
        self.assertEqual(report["result"], "fail")

    def test_install_every_run(self) -> None:
        for what, plan, extra in (("killed", {"sleep": 60, "exit": 0}, ("--timeout", "1")),
                                  ("no replay.json", {"exit": 1}, ())):
            with self.subTest(what):
                self.fake(**plan)
                code, out, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig", *extra)
                self.assertEqual(code, 1, err)
                report = self.compare()
                self.assertFalse(report["replay"]["present"])
                self.assertEqual((report["install"]["status"], report["install"]["files"]), ("pass", 7))
                self.assertIn("install: pass (7 files)\n", out)

    def test_install_no_run(self) -> None:
        manifest = self.patch("install_manifest", mock.Mock(side_effect=AssertionError("install_manifest")))
        self.fake(exit=1)
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-run")
        self.assertEqual(code, 0, err)
        manifest.assert_not_called()
        self.assertFalse((self.out / "compare.json").exists())

    def test_install_read_errors(self) -> None:
        scen = self.scenario("exe SJ\nquit\n")
        self.fake(exit=1, files={"replay.json": replay_json()})
        # before the run: a setup error naming --install, and the port is not started
        manifest = self.patch("install_manifest", mock.Mock(side_effect=OSError("denied")))
        code, _, err = self.drive(scen, "--no-orig")
        self.assertEqual(code, 2)
        self.assertTrue(err.startswith("port_scenario: --install "), err)
        self.assertIn("denied", err)
        self.assertEqual(manifest.call_count, 1)
        self.assertFalse(self.port.with_suffix(".record.json").exists())
        self.assertFalse((self.out / "compare.json").exists())
        # after the run: the entry fails with a reason, never a traceback
        manifest.side_effect = [{"S3.GSF": (6, "x")}, OSError("gone")]
        manifest.reset_mock()
        code, out, err = self.drive(scen, "--no-orig")
        self.assertEqual(code, 1, err)
        self.assertEqual(manifest.call_count, 2)
        self.assertTrue(self.port.with_suffix(".record.json").is_file())
        install = self.compare()["install"]
        self.assertEqual((install["status"], install["files"], install["added"], install["removed"], install["changed"]),
                         ("fail", 1, [], [], []))
        self.assertIn("gone", install["reason"])
        self.assertIn("install: fail (", out)
        self.assertIn("gone", out)

    def test_install_refused_replay(self) -> None:
        """A port that refused the replay (exit 3) stays C1's setup error: no compare.json, so no entry."""
        self.fake(exit=3, stderr=b"replay: x\n")
        code, _, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig")
        self.assertEqual(code, 2)
        self.assertFalse((self.out / "compare.json").exists())
        self.assertIn("replay: x", err)


# -- [DR-1.0.1 #114] timing-only shots (TA-1.0.1.4 §8; TA-1.0.1.1 §4.10; CP_114 §4 TS-1-TS-19) ----------------
_PICTURES: dict = {}


def picture(stem) -> tuple[bytes, bytes, bytes]:
    """(idx, pal, png) of a distinct frame per stem: an int t changes index byte t, "x" byte 50000, "p<t>" is
    t's indices under another palette, [#202] "m<a>_<b>…" bytes a, b, …; the PNG is render_mode13's, so every
    picture is consistent."""
    if stem not in _PICTURES:
        idx, pal = frame()
        if isinstance(stem, int) or str(stem).isdigit() or stem == "x":
            n = 50000 if stem == "x" else int(stem)
            idx = idx[:n] + bytes([(idx[n] + 1) % 256]) + idx[n + 1:]
        elif str(stem).startswith("m"):  # [DR-1.0.1 #202] "m<a>_<b>…": index bytes a, b, … changed (y * 320 + x)
            for n in (int(v) for v in str(stem)[1:].split("_")):
                idx = idx[:n] + bytes([(idx[n] + 1) % 256]) + idx[n + 1:]
        else:
            idx = picture(int(str(stem)[1:]))[0]
            pal = bytes((v + 7) % 64 for v in pal)
        _PICTURES[stem] = (idx, pal, png_of(idx, pal))
    return _PICTURES[stem]


SCRIPT_A = "exe SJ\nrun 10t\nkeydown a\nkeyup a\nrun 6t\nshot s\nquit\n"  # keys at 10 and 11, the shot at 17


def script_windows(text: str) -> dict[str, tuple[int, int]]:
    """The test's own model of D-1: {name: (t, K)} of a replay.txt."""
    out, last = {}, None
    for line in text.splitlines():
        p = line.split()
        if p[:1] == ["at"] and p[2] in ("keydown", "keyup"):
            last = int(p[1])
        elif p[:1] == ["at"] and p[2] == "shot":
            out[p[3]] = (int(p[1]), int(p[1]) - (last or 0))
    return out


class TimingTests(Case):
    def timing(self, text, orig, *extra, calls=(), stems=(), **plan) -> tuple[int, str, str]:
        """A run of text whose shots the fake port draws by tick (pictures 0 … end and stems); the original's
        shot <name> is picture(orig[name])."""
        sc = dt.parse_scenario(text, "sc")
        sc["sha256"] = sha(text)
        end = ps.convert(sc, None).end
        folder = self.tmp / "pics"
        for stem in list(range(end + 1)) + ["x"] + list(stems):
            for ext, data in zip((".idx", ".pal", ".png"), picture(stem)):
                if not (folder / f"{stem}{ext}").is_file():
                    write(folder / f"{stem}{ext}", data)
        shutil.rmtree(self.orig, ignore_errors=True)
        fake_orig(self.orig, text, [], end, shots={n: picture(s)[2] for n, s in orig.items()})
        self.fake(exit=0, pictures=str(folder), calls=list(calls), **plan)
        return self.drive(self.scenario(text), *extra)

    def shot(self, name="s") -> dict:
        return next(c for c in self.compare()["comparisons"] if c["kind"] == "shot" and c["name"] == name)

    def timing_ticks(self) -> list[int]:
        text = (self.out / "timing" / "replay.txt").read_text(encoding="ascii")
        return [int(line.split()[1]) for line in text.splitlines() if " shot " in line]

    def test_pass_at_k(self) -> None:
        """TS-1, TS-18: a timing pass, field by field, its stdout line and exit 0."""
        code, out, err = self.timing(SCRIPT_A, {"s": 14})
        self.assertEqual(code, 0, err)
        self.assertEqual(len(self.calls()), 2)
        self.assertEqual(script_windows((self.out / "replay.txt").read_text(encoding="ascii")), {"s": (17, 6)})
        r, g, b = png_pixel(picture(17)[2], 14, 0)
        self.assertNotEqual((r, g, b), png_pixel(picture(14)[2], 14, 0))
        no_traced = f"no traced run at {self.traced.as_posix()}"
        report = {"scenario": "sc", "orig": self.orig.as_posix(), "port": {"exit_code": 0, "timed_out": False},
                  "replay": {"present": True, "end": "end", "tick": 17, "exit_code": 0, "fatal": None},
                  "comparisons": [
                      {"kind": "shot", "name": "s", "status": "pass",
                       "reason": "timing-only: equal to the original 3 ticks earlier", "consistent": True,
                       "differing": 2, "first": {"x": 14, "y": 0, "port": [r, g, b],
                                                 "orig": list(png_pixel(picture(14)[2], 14, 0))},
                       "tick": 17, "window": 6, "offset": 3},
                      {"kind": "functions", "run": None, "status": "unavailable", "reason": no_traced,
                       "waits": None}, *no_music()],  # [DR-1.0.1 #378]
                  "counts": {"pass": 1, "fail": 0, "unavailable": 3},
                  "install": {"status": "pass", "files": len(TINY_INSTALL), "added": [], "removed": [], "changed": [],
                              "reason": None},
                  "timing": {"shots": 7, "exit_code": 0, "timed_out": False, "replay": True, "end": "end"},
                  "frames": None, "result": "pass"}  # [DR-1.0.1 #202] RP-1: no frames run
        self.assertEqual(self.compare(), report)
        self.assertEqual(out, "shot s: pass (timing-only: 2 pixels differ at tick 17, the original's picture 3 ticks "
                              f"earlier)\nfunctions: unavailable ({no_traced})\n" + no_music_lines()
                         + f"install: pass ({len(TINY_INSTALL)} files)\nresult pass: 1 pass, 0 fail, 3 unavailable\n")

    def test_window_edge(self) -> None:
        """TS-2: equal only at k = K (the last input's tick) passes; only at K + 1 fails, with no shot there."""
        code, _, err = self.timing(SCRIPT_A, {"s": 11})
        self.assertEqual(code, 0, err)
        self.assertEqual((self.shot()["offset"], self.shot()["window"]), (6, 6))
        self.assertEqual(self.timing_ticks(), list(range(11, 18)))
        code, out, err = self.timing(SCRIPT_A, {"s": 10})
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["status"], e["offset"], e["window"]), ("fail", None, 6))
        self.assertEqual(self.timing_ticks(), list(range(11, 18)))
        self.assertNotIn(10, self.timing_ticks())
        # [DR-1.0.1 #202] CP_202 S5: the frames runs follow, and the fake port writes no presents.tsv
        self.assertIn("shot s: fail (2 pixels differ, first at 10,0; no picture 1-6 ticks earlier equals the "
                      "original; frame-count: presents.tsv is missing)\n", out)
        self.assertEqual(len(self.calls()), 5)

    def test_smallest_k(self) -> None:
        """TS-3: equal at k = 3 and k = 5 gives 3."""
        code, _, err = self.timing(SCRIPT_A, {"s": "x"}, calls=[{}, {"alt": {"t14": "x", "t12": "x"}}])
        self.assertEqual(code, 0, err)
        self.assertEqual(self.shot()["offset"], 3)
        code, _, err = self.timing(SCRIPT_A, {"s": "x"}, calls=[{}, {"alt": {"t12": "x"}}])
        self.assertEqual((code, self.shot()["offset"]), (0, 5), err)

    def test_no_k(self) -> None:
        """TS-4: no k matches."""
        code, out, err = self.timing(SCRIPT_A, {"s": "x"})
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["status"], e["offset"], e["reason"]),
                         ("fail", None, "no picture 1-6 ticks earlier equals the original; frame-count: presents.tsv "
                                        "is missing"))  # [DR-1.0.1 #202] then the frames runs
        self.assertEqual(self.compare()["result"], "fail")
        self.assertEqual((len(self.calls()), len(self.compare()["frames"])), (5, 3))

    def test_window_zero(self) -> None:
        """TS-5: an input at t before the shot line: window 0, fail, one port run, timing null."""
        text = "exe SJ\nrun 3t\nkeydown a\nshot s\nkeyup a\nquit\n"
        code, _, err = self.timing(text, {"s": 2})
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["tick"], e["window"], e["status"], e["offset"]), (3, 0, "fail", None))
        self.assertIn("no tick to check", e["reason"])
        self.assertEqual(len(self.calls()), 4)  # [DR-1.0.1 #202] no timing run, then the three frames runs
        self.assertIsNone(self.compare()["timing"])
        self.assertFalse((self.out / "timing").exists())
        self.assertTrue(e["reason"].endswith("; frame-count: presents.tsv is missing"), e["reason"])

    def test_from_the_start(self) -> None:
        """TS-6: no input before the shot: K = t, and a match at tick 0 passes."""
        code, _, err = self.timing("exe SJ\nrun 5t\nshot s\nquit\n", {"s": 0})
        self.assertEqual(code, 0, err)
        self.assertEqual((self.shot()["tick"], self.shot()["window"], self.shot()["offset"]), (5, 5, 5))
        self.assertEqual(self.timing_ticks(), list(range(0, 6)))

    def test_bounding_input(self) -> None:
        """TS-7: a key at t after the shot line does not bound the window; of two inputs the later bounds it."""
        text = "exe SJ\nrun 4t\nkeydown a\nrun 3t\nkeyup a\nrun 6t\nshot s\nkeydown b\nrun 1t\nkeyup b\nquit\n"
        code, _, err = self.timing(text, {"s": 7})
        self.assertEqual(code, 0, err)
        script = (self.out / "replay.txt").read_text(encoding="ascii")
        self.assertIn("at 4 keydown 1E\nat 7 keyup 1E\nat 13 shot s\nat 13 keydown 30\n", script)
        self.assertEqual((self.shot()["window"], self.shot()["offset"]), (6, 6))
        self.assertEqual(self.timing_ticks(), list(range(7, 14)))

    def test_guard(self) -> None:
        """TS-8: the timing picture at t is not this run's (.idx, then .pal alone): not reproducible."""
        for alt in ("x", "p17"):
            with self.subTest(alt=alt):
                code, _, err = self.timing(SCRIPT_A, {"s": 14}, calls=[{}, {"alt": {"t17": alt}}], stems=["p17"])
                self.assertEqual(code, 1, err)
                e = self.shot()
                self.assertEqual((e["status"], e["offset"]), ("fail", None))
                self.assertTrue(e["reason"].startswith("not reproducible"), e["reason"])
        self.assertEqual(picture("p17")[0], picture(17)[0])

    def test_skipped_candidates(self) -> None:
        """TS-9, TS-10: a candidate not ok, at another tick, lacking a file, or whose PNG is not its own .idx and
        .pal's, is skipped; the larger k that matches passes."""
        alt = {"t16": 13, "t15": 13, "t14": 13}
        code, _, err = self.timing(SCRIPT_A, {"s": 13}, calls=[{}, {
            "alt": alt, "not_ok": ["t16"], "ticks": {"t15": 999}, "skip": ["t14.pal"]}])
        self.assertEqual(code, 0, err)
        self.assertEqual(self.shot()["offset"], 4)
        code, _, err = self.timing(SCRIPT_A, {"s": 13}, calls=[{}, {"files": {"shots/t16.png": picture(13)[2]}}])
        self.assertEqual(code, 0, err)
        self.assertEqual((self.out / "timing" / "shots" / "t16.png").read_bytes(), picture(13)[2])
        self.assertEqual(self.shot()["offset"], 4)
        # the control: each of those candidates, made valid, is the match
        code, _, err = self.timing(SCRIPT_A, {"s": 13}, calls=[{}, {"alt": {"t16": 13}}])
        self.assertEqual((code, self.shot()["offset"]), (0, 1), err)

    def test_other_failures_unchecked(self) -> None:
        """TS-11: shots failing otherwise keep their entries, window null, and no timing run."""
        idx, pal = frame()
        text = "exe SJ\nrun 10t\nkeydown a\nkeyup a\nrun 6t\nshot a\nshot b\nshot c\nshot d\nquit\n"
        code, _, err = self.timing(text, {n: 14 for n in "abcd"}, skip=["a.pal"], not_ok=["b"],
                                   files={"shots/c.png": picture(5)[2],
                                          "shots/d.png": png_of(idx, pal, size=(320, 201))})
        self.assertEqual(code, 1, err)
        entries = {n: self.shot(n) for n in "abcd"}
        self.assertEqual({n: (e["status"], e["window"], e["offset"], e["tick"]) for n, e in entries.items()},
                         {n: ("fail", None, None, 17) for n in "abcd"})
        self.assertEqual(entries["a"]["reason"], "missing a.pal")
        self.assertEqual(entries["b"]["reason"], "replay.json's record is not ok")
        self.assertIs(entries["c"]["consistent"], False)
        self.assertIn("320x200", entries["d"]["reason"])
        self.assertEqual(len(self.calls()), 1)
        self.assertIsNone(self.compare()["timing"])

    def test_all_exact(self) -> None:
        """TS-12: every shot passes at t: one port run, timing null."""
        code, _, err = self.timing(SCRIPT_A, {"s": 17})
        self.assertEqual(code, 0, err)
        self.assertEqual((self.shot()["differing"], self.shot()["window"], self.shot()["offset"]), (0, None, None))
        self.assertEqual(len(self.calls()), 1)
        self.assertIsNone(self.compare()["timing"])

    def test_failed_timing_run(self) -> None:
        """TS-13: exit 3, no replay.json or a timeout: the shot fails with the reason, exit 1, the rest stands."""
        for call, extra, reason, timing in (
                ({"exit": 3}, (), "the timing run refused its script (exit 3)",
                 {"exit_code": 3, "timed_out": False, "replay": True, "end": "end"}),
                ({"no_replay": True}, (), "the timing run left no replay.json",
                 {"exit_code": 0, "timed_out": False, "replay": False, "end": None}),
                ({"sleep": 60, "no_replay": True}, ("--timeout", "4"), "the timing run timed out",
                 {"exit_code": None, "timed_out": True, "replay": False, "end": None})):
            with self.subTest(reason):
                code, _, err = self.timing(SCRIPT_A, {"s": 14}, *extra, calls=[{}, call])
                self.assertEqual(code, 1, err)
                report = self.compare()
                e = self.shot()
                # [DR-1.0.1 #202] then the frames runs, which find no presents.tsv
                self.assertEqual((e["status"], e["reason"], e["offset"], e["window"]),
                                 ("fail", reason + "; frame-count: presents.tsv is missing", None, 6))
                self.assertEqual(report["timing"], dict(timing, shots=7))
                self.assertEqual(report["comparisons"][1]["status"], "unavailable")
                self.assertTrue(report["replay"]["present"])
                self.assertEqual(report["install"]["status"], "pass")
                self.assertEqual(len(self.calls()), 5)

    def test_three_windows(self) -> None:
        """TS-14: three failing shots, each its own window and k, in one timing run over the union."""
        text = ("exe SJ\nrun 3t\nkeydown a\nkeyup a\nrun 5t\nshot s1\nrun 2t\nkeydown b\nkeyup b\nrun 4t\nshot s2\n"
                "run 3t\nshot s3\nquit\n")
        code, _, err = self.timing(text, {"s1": 7, "s2": 12, "s3": 14})
        self.assertEqual(code, 0, err)
        self.assertEqual({n: (self.shot(n)["tick"], self.shot(n)["window"], self.shot(n)["offset"])
                          for n in ("s1", "s2", "s3")}, {"s1": (9, 5, 2), "s2": (16, 4, 4), "s3": (19, 7, 5)})
        self.assertEqual(len(self.calls()), 2)
        self.assertEqual(self.timing_ticks(), list(range(4, 10)) + list(range(12, 20)))

    def test_timing_script_and_run(self) -> None:
        """TS-15: the timing script's lines, its command and its fresh stores."""
        text = "exe SJ\ncollect X.*\nrun 10t\nkeydown a\nkeyup a\nrun 6t\nshot s\ncollect-now c1\nrun 2t\nshot u\nquit\n"
        code, _, err = self.timing(text, {"s": 14, "u": 19}, data_files={"current/DEFAULT.PTY": b"changed"})
        self.assertEqual(code, 0, err)
        main = (self.out / "replay.txt").read_text(encoding="ascii")
        timing = (self.out / "timing" / "replay.txt").read_text(encoding="ascii")
        validate_script(self, timing)
        self.assertEqual([x for x in timing.splitlines() if " shot " not in x],
                         [x for x in main.splitlines() if " shot " not in x])
        self.assertIn("at 17 shot t17\nat 17 collect c1\n", timing)  # before the other lines of its tick
        names = [x.split()[3] for x in timing.splitlines() if " shot " in x]
        self.assertEqual(names, [f"t{t}" for t in range(11, 18)])  # u passed at its tick: not checked
        self.assertEqual(timing.splitlines()[-1], "end 19")
        self.assertEqual(timing.splitlines()[-1], main.splitlines()[-1])
        calls = self.calls()
        self.assertEqual(len(calls), 2)
        argv = calls[1]["argv"]
        self.assertEqual(argv[0::2], ["--replay", "--install", "--data", "--out"])
        timing_dir = self.out / "timing"
        for got, want in zip(argv[1::2], (timing_dir / "replay.txt", self.install, timing_dir / "sandbox", timing_dir)):
            self.assertTrue(os.path.samefile(got, want), (got, want))
        self.assertGreater(len(calls[0]["data"]), 3)
        self.assertEqual(calls[1]["data"], calls[0]["data"])  # fresh stores, though the main run changed its own
        self.assertEqual((self.out / "sandbox" / "current" / "DEFAULT.PTY").read_bytes(), b"changed")
        self.assertEqual(self.shot("u")["offset"], None)
        self.assertEqual(self.shot("u")["differing"], 0)

    def test_installation(self) -> None:
        """TS-16: a timing run that changes the installation fails install and the result; a main run that did:
        no timing run, and the shots fail with that reason."""
        code, out, err = self.timing(SCRIPT_A, {"s": 14}, calls=[{}, {"install_files": {"S3.GSF": b"S3-GSF"}}])
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertEqual((report["install"]["status"], report["install"]["changed"]), ("fail", ["S3.GSF"]))
        self.assertEqual((self.shot()["status"], report["result"]), ("pass", "fail"))
        self.install = self.make_install(TINY_INSTALL)  # restored
        code, out, err = self.timing(SCRIPT_A, {"s": 14}, calls=[{"install_files": {"S3.GSF": b"S3-GSF"}}])
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["status"], e["reason"], e["window"]), ("fail", "no timing run: the installation changed", 6))
        self.assertEqual(len(self.calls()), 1)
        self.assertIsNone(self.compare()["timing"])
        self.assertEqual(self.compare()["install"]["status"], "fail")

    def test_repeated_name(self) -> None:
        """TS-19: a repeated shot name: t is the last line's tick, its window from that line."""
        text = "exe SJ\nrun 2t\nkeydown a\nkeyup a\nrun 3t\nshot s\nrun 4t\nkeydown b\nkeyup b\nrun 5t\nshot s\nquit\n"
        code, _, err = self.timing(text, {"s": 14})
        self.assertEqual(code, 0, err)
        self.assertEqual((self.shot()["tick"], self.shot()["window"], self.shot()["offset"]), (16, 5, 2))
        self.assertEqual(self.timing_ticks(), list(range(11, 17)))
        self.assertEqual(ps.shot_windows((self.out / "replay.txt").read_text(encoding="ascii")),
                         script_windows((self.out / "replay.txt").read_text(encoding="ascii")))


# -- [DR-1.0.1 #114] the suite (TA-1.0.1.1 §4.10; CP_114 §4 SU-1-SU-8) -------------------------------------------
EXIT_TEXT = "exe SJ\n# {name}\nexit 1t\n"  # one comparison, exit; the end tick 1
QUIT_JSON = replay_json(end="quit", tick=1, exit_code=0, fatal=False)
FATAL_JSON = replay_json(end="fatal", tick=1)


class SuiteTests(Case):
    def setUp(self) -> None:
        super().setUp()
        self.repo = self.tmp / "Fake_REPO"
        self.patch("REPO", self.repo)
        self.runs: list[dict] = []
        real = ps.run

        def spy(args, sink=None):
            self.runs.append(dict(vars(args)))
            return real(args, sink)

        self.patch("run", spy)

    def scen(self, name, where="sjd", text=None) -> str:
        text = text if text is not None else EXIT_TEXT.format(name=name + where)
        base = self.fake_sjd if where == "sjd" else self.repo
        write(base / "tools" / "scenarios" / f"{name}.txt", text)
        return text

    def recorded(self, folder, text, untils=(), bios=1, **extra) -> pathlib.Path:
        fake_orig(folder, text, list(untils), bios, **extra)
        return folder

    def local(self, name) -> pathlib.Path:
        return self.repo / "tmp" / "oracle" / name / "orig"

    def suite(self, *argv) -> tuple[int, str, str]:
        return self.cli("--suite", *argv, "--port", self.port, "--install", self.install)

    def summary(self, out=None) -> dict:
        return json.loads(((out or self.repo / "tmp" / "oracle" / "suite") / "summary.json").read_text(encoding="utf-8"))

    def test_scenarios(self) -> None:
        """SU-1: a port-side scenario hides SJ_decomp's; sorted; names limit the list; an unknown name exits 2."""
        for name in ("c", "a", "b"):
            self.recorded(self.local(name), self.scen(name))
        port_b = self.scen("b", "port")
        self.recorded(self.local("b"), port_b)
        found = ps.suite_scenarios()
        self.assertEqual(list(found), ["a", "b", "c"])
        self.assertEqual(found["b"], self.repo / "tools" / "scenarios" / "b.txt")
        self.assertEqual(found["a"], self.fake_sjd / "tools" / "scenarios" / "a.txt")
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        code, _, err = self.suite("c", "a")
        self.assertEqual(code, 0, err)
        self.assertEqual([pathlib.Path(r["scenario"]).stem for r in self.runs], ["a", "c"])
        self.assertEqual([r["name"] for r in self.summary()["scenarios"]], ["a", "c"])
        self.runs.clear()
        code, out, err = self.suite()
        self.assertEqual(code, 0, err)
        self.assertEqual([pathlib.Path(r["scenario"]) for r in self.runs],
                         [found["a"], self.repo / "tools" / "scenarios" / "b.txt", found["c"]])
        self.assertEqual(self.summary()["scenarios"][1]["scenario"], "tools/scenarios/b.txt")
        self.assertEqual(self.summary()["scenarios"][0]["scenario"], "SJ_decomp/tools/scenarios/a.txt")
        self.runs.clear()
        code, _, err = self.suite("a", "zz")
        self.assertEqual(code, 2)
        self.assertIn("zz", err)
        self.assertEqual(self.runs, [])

    def test_recordings(self) -> None:
        """SU-2: the port-local recording first, then SJ_decomp's traces/*/<name>; each refusal with its reason;
        the last candidate accepted after four refused."""
        a = self.scen("a")
        self.recorded(self.local("a"), a)
        self.recorded(self.fake_sjd / "traces" / "p1" / "a", a)
        b = self.scen("b")
        self.recorded(self.fake_sjd / "traces" / "p1" / "b", b, mode="trace")
        self.recorded(self.fake_sjd / "traces" / "p2" / "b", "another scenario\n")
        self.recorded(self.fake_sjd / "traces" / "p3" / "b", b, untils=[(0, 0, True)])
        self.recorded(self.fake_sjd / "traces" / "p4" / "b", b, bios=5)
        self.recorded(self.fake_sjd / "traces" / "p5" / "b", b)
        (self.fake_sjd / "traces" / "p0" / "b").mkdir(parents=True)  # no meta.json: no candidate
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        code, _, err = self.suite()
        self.assertEqual(code, 0, err)
        self.assertEqual([r["orig"] for r in self.runs],
                         [str(self.local("a")), str(self.fake_sjd / "traces" / "p5" / "b")])
        rows = {r["name"]: r for r in self.summary()["scenarios"]}
        self.assertEqual((rows["a"]["recording"], rows["a"]["refused"]), ("tmp/oracle/a/orig", []))
        self.assertEqual(rows["b"]["recording"], "SJ_decomp/traces/p5/b")
        refused = rows["b"]["refused"]
        self.assertEqual([r["folder"] for r in refused], [f"SJ_decomp/traces/p{i}/b" for i in (1, 2, 3, 4)])
        for r, field in zip(refused, ("mode", "script_sha256", "untils", "bios_ticks")):
            self.assertIn(field, r["reason"])

    def test_no_recording(self) -> None:
        """SU-3: a scenario without a recording is listed, never run, and fails the suite only when named;
        the original never runs and every run gets no_orig."""
        self.recorded(self.local("a"), self.scen("a"))
        self.scen("c")
        self.recorded(self.fake_sjd / "traces" / "p701" / "c", EXIT_TEXT.format(name="csjd"), mode="trace")
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        code, out, err = self.suite()
        self.assertEqual(code, 0, err)
        self.assertEqual(len(self.calls()), 1)
        self.assertEqual([pathlib.Path(r["scenario"]).stem for r in self.runs], ["a"])
        row = self.summary()["scenarios"][1]
        self.assertEqual((row["name"], row["result"], row["recording"], row["out"]), ("c", "no recording", None, None))
        self.assertIn("== c: no recording (1 refused)\n", out)
        self.assertTrue(out.endswith("suite pass: 1 of 1 pass, 1 without a recording\n"), out)
        code, out, err = self.suite("a", "c")
        self.assertEqual(code, 1, err)
        self.assertTrue(out.endswith("suite fail: 1 of 1 pass, 1 without a recording\n"), out)
        self.assertEqual(self.summary()["result"], "fail")
        self.assertEqual(self.run_original.call_count, 0)
        self.assertTrue(self.runs and all(r["no_orig"] and not r["no_run"] for r in self.runs))

    def test_exit_codes(self) -> None:
        """SU-4: both pass 0; the last fails 1; the first fails 1; a setup error is the row's, the next runs."""
        for name in ("a", "b"):
            self.recorded(self.local(name), self.scen(name))
        for calls, code_want, results in (
                ([{}, {}], 0, ["pass", "pass"]),
                ([{}, {"files": {"replay.json": FATAL_JSON}}], 1, ["pass", "fail"]),
                ([{"files": {"replay.json": FATAL_JSON}}, {}], 1, ["fail", "pass"]),
                ([{"exit": 3, "stderr": b"replay: x\n"}, {}], 1, ["error", "pass"])):
            with self.subTest(results=results):
                self.fake(exit=0, files={"replay.json": QUIT_JSON}, calls=calls)
                code, out, err = self.suite()
                self.assertEqual(code, code_want, err)
                rows = self.summary()["scenarios"]
                self.assertEqual([r["result"] for r in rows], results)
                self.assertEqual(len(self.calls()), 2)
                self.assertEqual(self.summary()["passed"], results.count("pass"))
                self.assertEqual(self.summary()["ran"], 2)
                if "error" in results:
                    self.assertIn("refused the replay", rows[0]["error"])
                    self.assertIn("port_scenario: a: ", err)
                    self.assertEqual(rows[0]["cells"]["exit"], "-")

    def test_run_arguments(self) -> None:
        """SU-5: each run's out, orig, except, port, install and timeout."""
        for name in ("a", "b"):
            self.recorded(self.local(name), self.scen(name))
        write(self.repo / "tools" / "scenarios" / "a.except", "fa\n")
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        code, _, err = self.suite("--timeout", "77")
        self.assertEqual(code, 0, err)
        self.assertEqual(len(self.runs), 2)
        for r, name in zip(self.runs, ("a", "b")):
            self.assertEqual((r["out"], r["traced"], r["orig"]), (None, None, str(self.local(name))))
            self.assertEqual((r["port"], r["install"], r["timeout"]), (str(self.port), str(self.install), 77.0))
            self.assertTrue((self.repo / "tmp" / "oracle" / name / "port" / "compare.json").is_file())
        self.assertEqual(self.runs[0]["except_file"], str(self.repo / "tools" / "scenarios" / "a.except"))
        self.assertIsNone(self.runs[1]["except_file"])
        self.assertEqual([r["out"] for r in self.summary()["scenarios"]], ["tmp/oracle/a/port", "tmp/oracle/b/port"])

    def test_report(self) -> None:
        """SU-6: one scenario passing with a timing-only shot, one without a recording: the exact table,
        summary.md and summary.json."""
        self.recorded(self.local("t"), self.scen("t", "port", text=SCRIPT_A), bios=17, shots={"s": picture(14)[2]})
        self.scen("u")
        folder = self.tmp / "pics"
        for stem in range(18):
            for ext, data in zip((".idx", ".pal", ".png"), picture(stem)):
                write(folder / f"{stem}{ext}", data)
        self.fake(exit=0, pictures=str(folder))
        code, out, err = self.suite()
        self.assertEqual(code, 0, err)
        traced = (self.fake_sjd / "traces" / "p701" / "t").as_posix()
        # [DR-1.0.1 #378] MC-2: the music column between functions and exit
        table = ("| scenario | recording | shots | savediff | functions | music | exit | install | result |\n"
                 "|---|---|---|---|---|---|---|---|---|\n"
                 "| t | tmp/oracle/t/orig | pass 1/1 (1 timing-only) | - | unavailable | unavailable | - | pass | pass |\n"
                 "| u | none | - | - | - | - | - | - | no recording |\n")
        line = "suite pass: 1 of 1 pass, 1 without a recording\n"
        self.assertEqual(out, "== t: tmp/oracle/t/orig\n"
                              "shot s: pass (timing-only: 2 pixels differ at tick 17, the original's picture 3 ticks "
                              f"earlier)\nfunctions: unavailable (no traced run at {traced})\n" + no_music_lines()
                              + f"install: pass ({len(TINY_INSTALL)} files)\n"
                              "result pass: 1 pass, 0 fail, 3 unavailable\n"
                              "== u: no recording (0 refused)\n" + table + line)
        suite = self.repo / "tmp" / "oracle" / "suite"
        self.assertEqual((suite / "summary.md").read_text(encoding="utf-8"), "# Scenario suite\n\n" + table + "\n" + line)
        dash = {"shots": "-", "savediff": "-", "functions": "-", "music": "-", "exit": "-", "install": "-"}
        expected = {"scenarios": [
            {"name": "t", "scenario": "tools/scenarios/t.txt", "recording": "tmp/oracle/t/orig", "refused": [],
             "out": "tmp/oracle/t/port", "result": "pass", "error": None,
             "cells": {"shots": "pass 1/1 (1 timing-only)", "savediff": "-", "functions": "unavailable",
                       "music": "unavailable", "exit": "-", "install": "pass"}},
            {"name": "u", "scenario": "SJ_decomp/tools/scenarios/u.txt", "recording": None, "refused": [],
             "out": None, "result": "no recording", "error": None, "cells": dash}],
            "ran": 1, "passed": 1, "result": "pass"}
        self.assertEqual(self.summary(), expected)
        self.assertEqual((suite / "summary.json").read_text(encoding="utf-8"),
                         json.dumps(expected, indent=1, sort_keys=True) + "\n")
        self.assertEqual(sorted(p.name for p in suite.iterdir()), ["summary.json", "summary.md"])

    def test_refusals(self) -> None:
        """SU-7: what --suite refuses, each exit 2 with nothing run or written."""
        self.recorded(self.local("a"), self.scen("a"))
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        scen = self.fake_sjd / "tools" / "scenarios" / "a.txt"
        file = write(self.tmp / "file.txt", "x")
        rows = [("a scenario", (scen, "--suite")), ("--orig", ("--suite", "--orig", self.tmp / "o")),
                ("--traced", ("--suite", "--traced", self.tmp / "t")),
                ("--except", ("--suite", "--except", self.tmp / "e")), ("--no-orig", ("--suite", "--no-orig")),
                ("--no-run", ("--suite", "--no-run")), ("give a scenario", ()),
                ("existing file", ("--suite", "--out", file)),
                ("inside SJ_decomp", ("--suite", "--out", self.fake_sjd / "suite")),
                ("inside the original game folder", ("--suite", "--out", self.fake_gog / "suite"))]
        for says, argv in rows:
            with self.subTest(says):
                code, out, err = self.cli(*argv, "--port", self.port, "--install", self.install)
                self.assertEqual(code, 2, says)
                self.assertIn(says, err)
                self.assertEqual(out, "")
        code, out, err = self.cli("--suite", "--port", self.tmp / "absent.exe", "--install", self.install)
        self.assertEqual(code, 2)
        self.assertEqual(err.count("\n"), 1)
        self.assertIn("--port", err)
        self.assertEqual((self.runs, self.calls()), ([], []))
        self.assertFalse((self.repo / "tmp" / "oracle" / "suite").exists())
        self.assertFalse((self.fake_sjd / "suite").exists() or (self.fake_gog / "suite").exists())
        root = pathlib.Path(os.path.abspath(os.sep))
        with self.assertRaisesRegex(ps.SetupError, "drive root"):
            ps.check_suite_out(self.fake_gog, root)
        self.assertIsNone(ps.check_suite_out(self.fake_gog, self.tmp / "s"))

    def test_nothing_runnable(self) -> None:
        """SU-8: no scenario with a recording, without names: exit 1."""
        self.scen("a")
        self.scen("b", "port")
        self.fake(exit=0, files={"replay.json": QUIT_JSON})
        code, out, err = self.suite()
        self.assertEqual(code, 1, err)
        self.assertTrue(out.endswith("suite fail: 0 of 0 pass, 2 without a recording\n"), out)
        self.assertEqual((self.summary()["ran"], self.summary()["result"]), (0, "fail"))
        self.assertEqual(self.calls(), [])


# -- [DR-1.0.1 #202] start-up waits and the frame-count rule (U§4.11, AD-26; TA-1.0.1.1 §4.10; CP_202 §4) -----------
SF3_HEAD = "exe SF3\nargs 6384548 3\n"
MODE3 = "until SF3 word DGROUP:6648 == 3 max 20s step 0.5s\n"
CLEARED = "until SF3 word DGROUP:6648 == 0 max 40s step {step}\n"


def wait_lines(script: str) -> list[str]:
    return [line for line in script.splitlines() if line.startswith("wait ")]


class StartupWaitTests(Case):
    """WT-1-WT-9 (CP_202 D-1-D-3): the model's untils, the driver's wait lines."""

    def waits(self, text, outcomes, execs=None) -> tuple[str, list]:
        model = self.model(text, outcomes)
        records = model.untils_records()
        code, script, err = self.convert(text, records, model.tick_count, execs=execs)
        self.assertEqual(code, 0, err)
        validate_script(self, script)
        self.assertEqual(at_end_lines(script), model.lines())  # the wait moves no other line
        return script, records

    def test_wait_line(self) -> None:
        """WT-1: the start mode cleared after 4 chunks of 0.5 s (9 ticks each): its tick less 9 and 3, in its step."""
        text = SF3_HEAD + MODE3 + CLEARED.format(step="0.5s") + "run 2s\nshot s\nquit\n"
        script, r = self.waits(text, (1, 4))
        self.assertEqual(r[1][0] - r[0][0], 4 * 9)
        lines = script.splitlines()
        self.assertEqual(lines[4], f"wait 0 game_run {r[1][0] - 9 - 3}")
        self.assertRegex(lines[5], r"^at [0-9]+ shot s$")  # the step after the until's
        self.assertEqual(wait_lines(script), [lines[4]])  # none for `== 3`
        self.assertEqual(lines[2:4], ["start SF3 3", "clock 08:00:00 06-01-1993"])

    def test_the_key(self) -> None:
        """WT-2: each field of the key off by one writes nothing; the exact key writes the line."""
        for until, written in (("until SF3 word DGROUP:6648 == 1", False), ("until SF3 word DGROUP:6649 == 0", False),
                               ("until SF3 byte DGROUP:6648 == 0", False), ("until SJ word DGROUP:6648 == 0", False),
                               ("until SF3 word DGROUP:6648 != 0", False), ("until SF3 word DGROUP:6648 == 0", True)):
            with self.subTest(until):
                script, r = self.waits(SF3_HEAD + MODE3 + until + " max 4s step 0.5s\nquit\n", (1, 3))
                self.assertEqual(wait_lines(script), [f"wait 0 game_run {r[1][0] - 12}"] if written else [])

    def test_unmet_at_once_provisional(self) -> None:
        """WT-3: not met, met at once and provisional write nothing; met after one chunk writes the line."""
        text = SF3_HEAD + MODE3 + CLEARED.format(step="0.5s") + "quit\n"
        for outcomes, written in (((1, None), False), ((1, 0), False), ((1, 1), True)):
            with self.subTest(outcomes=outcomes):
                script, r = self.waits(text, outcomes)
                self.assertEqual(wait_lines(script), [f"wait 0 game_run {r[1][0] - 12}"] if written else [])
        code, script, err = self.convert(text)
        self.assertEqual(code, 0, err)
        self.assertIn("provisional", script)
        self.assertEqual(wait_lines(script), [])

    def test_step_ticks(self) -> None:
        """WT-4: t takes the until's own last chunk: 5 ticks for 0.25 s, 1 for 1t, not 9."""
        for step, chunk in (("0.25s", 5), ("1t", 1)):
            with self.subTest(step):
                text = SF3_HEAD + MODE3 + CLEARED.format(step=step) + "quit\n"
                script, r = self.waits(text, (1, 4))
                three = self.model(text, (1, 3)).untils_records()
                self.assertEqual(r[1][0] - three[1][0], chunk)  # the model's own last chunk
                self.assertEqual(wait_lines(script), [f"wait 0 game_run {r[1][0] - chunk - 3}"])

    def test_after_switches(self) -> None:
        """WT-5: OTC -> SF3 -> OTC -> SF3, a start-up until after switches 1 and 3: each wait its n and tick."""
        text = ("exe OTC\nargs 6384548 1 1 0\nuntil-exe SF3 max 2s step 0.5s\n" + CLEARED.format(step="0.5s")
                + "until-exe OTC max 2s step 0.5s\nuntil-exe SF3 max 2s step 0.5s\n" + CLEARED.format(step="0.5s")
                + "quit\n")
        script, r = self.waits(text, (1, 2, 1, 1, 3), execs=3)
        self.assertEqual(wait_lines(script), [f"wait 1 game_run {r[1][0] - 12}", f"wait 3 game_run {r[4][0] - 12}"])
        self.assertIn(f"sync 3 {r[3][0]}\nwait 3 game_run {r[4][0] - 12}\n", script)

    def test_clamp(self) -> None:
        """WT-6: never before the last line kept (the sync at S), never below 0."""
        text = "exe SJ\nrun 1s\nuntil-exe SF3 max 2s step 0.5s\n" + CLEARED.format(step="1t") + "shot s\nquit\n"
        for chunks, delta in ((3, 0), (4, 0), (5, 1)):  # [DR-1.0.1 #226] margin 3
            with self.subTest(chunks=chunks):
                script, r = self.waits(text, (1, chunks), execs=1)
                s = r[0][0]
                self.assertEqual(r[1][0], s + chunks)  # unclamped t = S + chunks - 4
                self.assertEqual(wait_lines(script), [f"wait 1 game_run {s + delta}"])
                self.assertIn(f"sync 1 {s}\nwait 1 game_run {s + delta}\n", script)
        script, r = self.waits(SF3_HEAD + CLEARED.format(step="0.5s") + "shot s\nquit\n", (1,))
        self.assertEqual(r[0][0], 9)  # unclamped t = 9 - 9 - 3 = -3
        self.assertEqual(wait_lines(script), ["wait 0 game_run 0"])

    def test_one_per_run(self) -> None:
        """WT-7: two matching untils in run 0 write one wait; the run after switch 2 gets its own."""
        until = CLEARED.format(step="0.5s")
        text = (SF3_HEAD + until + until + "until-exe OTC max 2s step 0.5s\nuntil-exe SF3 max 2s step 0.5s\n" + until
                + "quit\n")
        script, r = self.waits(text, (2, 2, 1, 1, 2), execs=2)
        self.assertEqual(wait_lines(script), [f"wait 0 game_run {r[0][0] - 12}", f"wait 2 game_run {r[4][0] - 12}"])

    def test_timing_script_wait(self) -> None:
        """WT-9: timing shots at W - 1 and W go before the wait line at W, W + 1 after it."""
        text = ("# c\n# d\nstart SF3 3\nclock 08:00:00 06-01-1993\nat 3 keydown 1E\nwait 0 game_run 10\nat 12 shot s\n"
                "end 12\n")
        timing = ps.timing_script(text, {9, 10, 11})
        self.assertEqual(timing.splitlines()[4:], ["at 3 keydown 1E", "at 9 shot t9", "at 10 shot t10",
                                                   "wait 0 game_run 10", "at 11 shot t11", "end 12"])
        validate_script(self, timing)


def presents_tsv(*rows) -> bytes:
    """presents.tsv (TA-1.0.1.1 §4.7): ("rect", x, y, w, h[, run]) and ("shot", name[, run]) rows."""
    out = "run\tkind\tx\ty\tw\th\tname\n"
    for r in rows:
        if r[0] == "shot":
            out += f"{r[2] if len(r) > 2 else 0}\tshot\t\t\t\t\t{r[1]}\n"
        else:
            out += f"{r[5] if len(r) > 5 else 0}\trect\t{r[1]}\t{r[2]}\t{r[3]}\t{r[4]}\t\n"
    return out.encode("ascii")


P40 = presents_tsv(("rect", 0, 0, 40, 1), ("shot", "s"))  # one rectangle: pixels 0-39 of row 0
P_AB = presents_tsv(("rect", 0, 0, 17, 1), ("rect", 17, 0, 15, 1), ("shot", "s"))  # A: 0-16, B: 17-31
STEMS = ("m25", "m20", "m15_20", "m17_20", "m17_25", "m17_22", "m17_3", "m5", "m17_2_318", "m17_4_319",
         "m17_100", "m17_200", "m17_5", "m17_10", "m17_45", "m17_70", "m3_25", "m3_20", "m3_5")


def all_frames(**part) -> dict:
    return {n: dict(part) for n in (2, 5, 13)}


class FramesShotTests(Case):
    """FR, EV and RG rows (CP_202 D-4-D-6): SCRIPT_A's shot s at tick 17 (window 6), its main picture 17 (pixel
    17,0 changed), the timing run's pictures by tick, the frames runs' through by_frames."""
    timing = TimingTests.timing
    shot = TimingTests.shot

    def run_shot(self, orig, presents=P40, frames=None, *extra, calls=(), **plan) -> tuple[int, str, str]:
        # [DR-1.0.1 #289] every run's functions.tsv: without one no frames run is evidence (None: left out)
        files = dict({"functions.tsv": sj_rows("fa")}, **plan.pop("files", {}),
                     **({"presents.tsv": presents} if presents is not None else {}))
        files = {k: v for k, v in files.items() if v is not None}
        return self.timing(SCRIPT_A, {"s": orig}, *extra, calls=calls, stems=STEMS, files=files,
                           by_frames=frames if frames is not None else all_frames(alt={"s": "m20"}), **plan)

    def test_frames_runs(self) -> None:
        """FR-1, RG-1, RP-1: calls 3-5 run frames/2, /5, /13 on the main script with `frames <n>` after `clock`, with
        fresh stores, each laid out; one rectangle over both differences passes at k 0, compare.json exact."""
        code, out, err = self.run_shot("m25", data_files={"current/DEFAULT.PTY": b"changed"})
        self.assertEqual(code, 0, err)
        calls = self.calls()
        self.assertEqual(len(calls), 5)
        main = (self.out / "replay.txt").read_text(encoding="ascii")
        for call, n in zip(calls[2:], (2, 5, 13)):
            folder = self.out / "frames" / str(n)
            want = main.replace("clock 08:00:00 06-01-1993\n", f"clock 08:00:00 06-01-1993\nframes {n}\n")
            self.assertNotEqual(want, main)
            self.assertEqual((folder / "replay.txt").read_text(encoding="ascii"), want)
            validate_script(self, want)
            self.assertEqual(call["argv"][0::2], ["--replay", "--install", "--data", "--out"])
            for got, path in zip(call["argv"][1::2], (folder / "replay.txt", self.install, folder / "sandbox", folder)):
                self.assertTrue(os.path.samefile(got, path), (got, path))
            self.assertGreater(len(call["data"]), 3)
            self.assertEqual(call["data"], calls[0]["data"])  # fresh stores
            meta = json.loads((folder / "meta.json").read_text(encoding="utf-8"))
            self.assertEqual((meta["mode"], meta["shots"]), ("port", ["s"]))
        r, g, b = png_pixel(picture(17)[2], 17, 0)
        no_traced = f"no traced run at {self.traced.as_posix()}"
        reason = ("frame-count-only: 2 pixels of the picture 0 ticks earlier differ, all in the frame-dependent region "
                  "of 40 pixels")
        report = {"scenario": "sc", "orig": self.orig.as_posix(), "port": {"exit_code": 0, "timed_out": False},
                  "replay": {"present": True, "end": "end", "tick": 17, "exit_code": 0, "fatal": None},
                  "comparisons": [
                      {"kind": "shot", "name": "s", "status": "pass", "reason": reason, "consistent": True,
                       "differing": 2, "first": {"x": 17, "y": 0, "port": [r, g, b],
                                                 "orig": list(png_pixel(picture("m25")[2], 17, 0))},
                       "tick": 17, "window": 6, "offset": None, "frames": {"k": 0, "pixels": 2, "region": 40}},
                      {"kind": "functions", "run": None, "status": "unavailable", "reason": no_traced,
                       "waits": None}, *no_music()],  # [DR-1.0.1 #378]
                  "counts": {"pass": 1, "fail": 0, "unavailable": 3},
                  "install": {"status": "pass", "files": len(TINY_INSTALL), "added": [], "removed": [], "changed": [],
                              "reason": None},
                  "timing": {"shots": 7, "exit_code": 0, "timed_out": False, "replay": True, "end": "end"},
                  "frames": [{"n": n, "exit_code": 0, "timed_out": False, "replay": True, "end": "end", "path": None}
                             for n in (2, 5, 13)],
                  "result": "pass"}
        self.assertEqual(self.compare(), report)
        self.assertEqual(out, f"shot s: pass ({reason})\nfunctions: unavailable ({no_traced})\n" + no_music_lines()
                         + f"install: pass ({len(TINY_INSTALL)} files)\nresult pass: 1 pass, 0 fail, 3 unavailable\n")

    def test_no_frames_run(self) -> None:
        """FR-2 (shots): every shot exact, or a timing pass: no frames run, `frames` null."""
        for orig, calls in ((17, 1), (14, 2)):
            with self.subTest(orig=orig):
                code, _, err = self.run_shot(orig)
                self.assertEqual(code, 0, err)
                self.assertEqual((len(self.calls()), self.compare()["frames"]), (calls, None))
                self.assertNotIn("frames", self.shot())
                self.assertFalse((self.out / "frames").exists())

    def test_install(self) -> None:
        """FR-3, FR-4: the main run changed the installation: no frames run; the 13-run did: install fails."""
        code, _, err = self.run_shot("m25", calls=[{"install_files": {"S3.GSF": b"S3-GSF"}}])
        self.assertEqual(code, 1, err)
        self.assertEqual((len(self.calls()), self.compare()["frames"]), (1, None))
        self.assertNotIn("frame-count", self.shot()["reason"])
        self.install = self.make_install(TINY_INSTALL)  # restored
        code, _, err = self.run_shot("m25", frames={**all_frames(alt={"s": "m20"}),
                                                   13: {"alt": {"s": "m20"}, "install_files": {"S3.GSF": b"S3-GSF"}}})
        self.assertEqual(code, 1, err)
        report = self.compare()
        self.assertEqual((self.shot()["status"], report["install"]["status"], report["install"]["changed"],
                          report["result"]), ("pass", "fail", ["S3.GSF"], "fail"))

    def test_main_without_replay(self) -> None:
        """FR-3: the main run left no replay.json: no frames run, the entries unchanged."""
        code, _, err = self.run_shot("m25", calls=[{"no_replay": True}])
        self.assertEqual(code, 1, err)
        self.assertEqual(self.compare()["frames"], None)
        self.assertEqual(self.shot()["reason"], "no replay.json record")

    def test_cleared(self) -> None:
        """FR-5: an old frames/ is removed by a --no-run and by a run that needs no frames run."""
        scen = self.scenario("exe SJ\nquit\n")
        for extra in (("--no-run",), ("--no-orig",)):
            with self.subTest(extra):
                write(self.out / "frames" / "2" / "replay.txt", "old")
                self.fake(exit=1)
                code, _, err = self.drive(scen, *extra)
                self.assertIn(code, (0, 1), err)
                self.assertTrue((self.out / "replay.txt").is_file())
                self.assertFalse((self.out / "frames").exists())

    def test_failed_frames_runs(self) -> None:
        """EV-1: exit 3, no replay.json and a timeout are no evidence and no setup error; each named."""
        code, out, err = self.run_shot("m25", P40, {2: {"exit": 3}, 5: {"no_replay": True},
                                                     13: {"sleep": 60, "alt": {"s": "m20"}}}, "--timeout", "4")
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["status"], e["reason"]), ("fail", (
            "no picture 1-6 ticks earlier equals the original; frame-count: no frames run's picture (2: exited 3; "
            "5: left no replay.json; 13: timed out)")))
        self.assertEqual(self.compare()["frames"], [
            # [DR-1.0.1 #289] path: the path test alone (CP_289 D-2)
            {"n": 2, "exit_code": 3, "timed_out": False, "replay": True, "end": "end", "path": None},
            {"n": 5, "exit_code": 0, "timed_out": False, "replay": False, "end": None, "path": None},
            {"n": 13, "exit_code": None, "timed_out": True, "replay": True, "end": "end",  # written before it slept
             "path": None}])
        self.assertIn("; frame-count: no frames run's picture (2: exited 3;", out)
        self.assertTrue((self.out / "frames" / "13" / "meta.json").is_file())  # laid out whatever the exit

    def evidence(self, main=None, frames=None) -> dict:
        """The RG-1 shot with main's and every frames run's plan parts: it passes exactly when a run is evidence."""
        code, _, err = self.run_shot("m25", P40, all_frames(alt={"s": "m20"}, **(frames or {})), **(main or {}))
        self.assertIn(code, (0, 1), err)
        return self.shot()

    def assert_evidence(self, rows) -> None:
        for main, frames, evidential, why in rows:
            with self.subTest(main=main, frames=frames):
                e = self.evidence(main, frames)
                self.assertEqual(e["status"], "pass" if evidential else "fail", e["reason"])
                if not evidential:
                    self.assertIn(f"(2: {why}; 5: {why}; 13: {why})", e["reason"])

    def test_switches(self) -> None:
        """EV-2, EV-3: the modules before t in order, each run filtered by its own ticks."""
        sw = [{"n": 1, "module": "SF3", "tick": 5, "sync": None}]
        self.assert_evidence((
            ({"switches": sw}, {"switches": sw}, True, None),
            ({"switches": sw}, {"switches": [dict(sw[0], module="OTC")]}, False, "switches to OTC against SF3"),
            ({"switches": sw}, {"switches": sw + [{"n": 2, "module": "OTC", "tick": 8, "sync": None}]}, False,
             "switches to SF3, OTC against SF3"),
            ({"switches": [dict(sw[0], tick=16)]}, {"switches": [dict(sw[0], tick=16)]}, True, None),
            ({"switches": [dict(sw[0], tick=17)]}, {"switches": [dict(sw[0], tick=17)]}, True, None),
            ({"switches": [dict(sw[0], tick=16)]}, {"switches": [dict(sw[0], tick=17)]}, False,
             "switches to none against SF3")))

    def test_sync(self) -> None:
        """EV-4: a switch whose main tick is at most its sync must be at most its sync in the frames run."""
        def sw(tick, sync):
            return {"switches": [{"n": 1, "module": "SF3", "tick": tick, "sync": sync}]}
        self.assert_evidence(((sw(10, 10), sw(10, 10), True, None),
                              (sw(10, 10), sw(11, 10), False, "switch 1 at 11 after its sync 10"),
                              (sw(11, 10), sw(15, 10), True, None),
                              (sw(5, None), sw(15, None), True, None)))

    def test_flushes(self) -> None:
        """EV-5, EV-9: the keys flushed up to t; a record without integer keys."""
        def fl(*records):
            return {"flushes": [{"tick": t, "keys": k} for t, k in records]}
        self.assert_evidence(((fl((14, 1)), fl((17, 1)), True, None),
                              (fl((14, 1)), fl((18, 1)), False, "flushes removed 0 keys, the main run 1"),
                              (fl((5, 1), (6, 2)), fl((5, 1), (6, 3)), False, "flushes removed 4 keys, the main run 3"),
                              ({}, fl((3, "1")), False, "a flushes record lacks an integer tick or keys")))

    def test_frames_picture(self) -> None:
        """EV-8: the frames run's record ok at t and its picture consistent, else no evidence."""
        self.assert_evidence(((None, {"ticks": {"s": 18}}, False, "no ok record at tick 17"),
                              (None, {"not_ok": ["s"]}, False, "no ok record at tick 17"),
                              (None, {"skip": ["s.pal"]}, False, "its picture is not consistent"),
                              (None, {"files": {"shots/s.png": picture(5)[2]}}, False, "its picture is not consistent"),
                              (None, None, True, None)))

    def test_region_rows(self) -> None:
        """RG-2, RG-3, RG-6: a later row over part of an earlier one owns its pixels; rows after the shot row do not
        count; run 0's rows do; a rectangle off the screen is cut; a row between two shot rows of the name counts."""
        rg2 = presents_tsv(("rect", 0, 0, 40, 1, 0), ("rect", 20, 0, 20, 1, 1), ("shot", "s", 1),
                           ("rect", 0, 0, 320, 200, 1))
        for orig, presents, frames, status, region in (
                ("m17_3", rg2, "m5", "pass", 20), ("m17_22", rg2, "m5", "fail", 20),
                ("m17_4_319", presents_tsv(("rect", -5, 0, 10, 1), ("rect", 318, 0, 10, 1), ("shot", "s")),
                 "m17_2_318", "pass", 7),
                ("m17_25", presents_tsv(("shot", "s"), ("rect", 0, 0, 30, 1), ("shot", "s")), "m17_20", "pass", 30)):
            with self.subTest(orig=orig, region=region):
                self.run_shot(orig, presents, all_frames(alt={"s": frames}))
                e = self.shot()
                self.assertEqual(e["status"], status, e["reason"])
                self.assertIn(f"region of {region} pixels", e["reason"])

    def test_none_rectangle(self) -> None:
        """RG-4, RG-5: "none" is one rectangle; a box presented over a varying view stays compared."""
        p10 = presents_tsv(("rect", 0, 0, 10, 1), ("shot", "s"))
        box = presents_tsv(("rect", 0, 0, 100, 1), ("rect", 40, 0, 20, 1), ("shot", "s"))
        for orig, presents, frames, status, region in (("m17_200", p10, "m17_100", "pass", 63990),
                                                       ("m17_5", p10, "m17_100", "fail", 63990),
                                                       ("m17_45", box, "m17_10", "fail", 80),
                                                       ("m17_70", box, "m17_10", "pass", 80)):
            with self.subTest(orig=orig, presents=presents):
                self.run_shot(orig, presents, all_frames(alt={"s": frames}))
                e = self.shot()
                self.assertEqual(e["status"], status, e["reason"])
                self.assertIn(f"region of {region} pixels", e["reason"])

    def test_one_run(self) -> None:
        """RG-7: a difference in one frames run's picture alone makes the region."""
        for n in (13, 2):
            with self.subTest(n=n):
                self.run_shot("m17_25", P_AB, {n: {"alt": {"s": "m17_20"}}})
                e = self.shot()
                self.assertEqual((e["status"], e["frames"]), ("pass", {"k": 0, "pixels": 1, "region": 15}))

    def test_earlier_ticks(self) -> None:
        """RG-8, RG-9: k 0 fails; the first k whose picture lies in the region passes; a broken guard leaves k 0."""
        for calls, k in (([], 2), ([{}, {"alt": {"t16": 15}}], 1), ([{}, {"alt": {"t16": 15}, "not_ok": ["t16"]}], 2)):
            with self.subTest(calls=calls):
                code, out, err = self.run_shot("m15_20", P_AB, calls=calls)
                self.assertEqual(code, 0, err)
                self.assertEqual(self.shot()["frames"], {"k": k, "pixels": 1, "region": 15})
                self.assertIn(f"shot s: pass (frame-count-only: 1 pixels of the picture {k} ticks earlier differ, all "
                              "in the frame-dependent region of 15 pixels)\n", out)
        code, _, err = self.run_shot("m15_20", P_AB, calls=[{}, {"alt": {"t17": "x"}}])
        self.assertEqual(code, 1, err)
        self.assertTrue(self.shot()["reason"].startswith("not reproducible"))
        self.assertTrue(self.shot()["reason"].endswith("; frame-count: no picture 0-0 ticks earlier differs only in "
                                                       "the frame-dependent region of 15 pixels"), self.shot()["reason"])
        code, out, err = self.run_shot("m3_25", P_AB)
        self.assertEqual(code, 1, err)
        e = self.shot()
        self.assertEqual((e["status"], e["offset"]), ("fail", None))
        self.assertNotIn("frames", e)
        self.assertEqual(e["reason"], "no picture 1-6 ticks earlier equals the original; frame-count: no picture 0-6 "
                                      "ticks earlier differs only in the frame-dependent region of 15 pixels")
        self.assertIn(f"shot s: fail (3 pixels differ, first at 3,0; {e['reason']})\n", out)

    def test_shot_failures(self) -> None:
        """RG-10: no shot row, no presents.tsv, a malformed row, no evidential picture: each reason."""
        for presents, frames, why in (
                (presents_tsv(("rect", 0, 0, 40, 1)), None, "no shot row for s"),
                (None, None, "presents.tsv is missing"),
                (b"run\tkind\tx\ty\tw\th\tname\n0\trect\t1\t2\n", None,
                 "presents.tsv is malformed: line 2: '0\\trect\\t1\\t2'"),
                (P40, {2: {"exit": 3}, 5: {"no_replay": True}, 13: {"not_ok": ["s"]}},
                 "no frames run's picture (2: exited 3; 5: left no replay.json; 13: no ok record at tick 17)")):
            with self.subTest(why):
                code, _, err = self.run_shot("m25", presents, frames)
                self.assertEqual(code, 1, err)
                self.assertEqual(self.shot()["reason"], f"no picture 1-6 ticks earlier equals the original; "
                                                        f"frame-count: {why}")

    def test_partial_evidence(self) -> None:
        """An unsettled shot names the frames runs that were no evidence after its reason (the TA's #202 block)."""
        code, out, err = self.run_shot("m3_25", P_AB, {2: {"exit": 3}, 5: {"alt": {"s": "m20"}},
                                                       13: {"alt": {"s": "m20"}, "not_ok": ["s"]}})
        self.assertEqual(code, 1, err)
        self.assertTrue(self.shot()["reason"].endswith(
            "; frame-count: no picture 0-6 ticks earlier differs only in the frame-dependent region of 15 pixels; "
            "no evidence: 2: exited 3; 13: no ok record at tick 17"), self.shot()["reason"])

    def test_window_zero(self) -> None:
        """RG-11: a window-0 shot: k 0 only, no timing run, three frames runs."""
        text = "exe SJ\nrun 3t\nkeydown a\nshot s\nkeyup a\nquit\n"
        files = {"presents.tsv": P40, "functions.tsv": sj_rows("fa")}  # [DR-1.0.1 #289]
        code, _, err = self.timing(text, {"s": "m3_25"}, stems=STEMS, files=files,
                                   by_frames=all_frames(alt={"s": "m3_20"}))
        self.assertEqual(code, 0, err)
        e = self.shot()
        self.assertEqual((e["window"], e["frames"], e["status"]), (0, {"k": 0, "pixels": 1, "region": 40}, "pass"))
        self.assertEqual((len(self.calls()), self.compare()["timing"]), (4, None))


def rol(tmp: pathlib.Path, **fields) -> bytes:
    """SJ_decomp's sandbox PORT30.ROL with fields set (savediff.set_field), as bytes."""
    path = tmp / "rol" / f"{len(list((tmp / 'rol').glob('*'))) if (tmp / 'rol').is_dir() else 0}.ROL"
    write(path, (SJD / "work" / "game" / "SPELLJAM" / "PORT30.ROL").read_bytes())
    for field, v in fields.items():
        sd.set_field(str(path), f"fields.{field}", v)
    return path.read_bytes()


ROL_PAIR = "pair before/PORT30.ROL after/PORT30.ROL\n"
QUIT0 = replay_json(end="quit", tick=0, exit_code=0, fatal=False)


class FramesSaveDiffTests(Case):
    """SD-1-SD-6 (CP_202 D-7): `exe SJ`, PORT30.ROL in the current store, the frames runs' files by_frames."""

    def setUp(self) -> None:
        super().setUp()
        if not (SJD / "work" / "game" / "SPELLJAM" / "PORT30.ROL").is_file():
            self.skipTest("no PORT30.ROL in SJ_decomp's sandbox")
        self.install = self.make_install({"SJ.EXE": b"sj", "PORT30.ROL": rol(self.tmp), "DEFAULT.PTY": b"pty"},
                                         self.tmp / "src_sd")

    def sd_run(self, expect, main, frames=None, *extra, orig=True) -> tuple[dict, str]:
        """main and frames ({n: files}): {name under collect/after/: bytes}; replay.json is QUIT0 in every run."""
        text = "exe SJ\ncollect PORT30.ROL DEFAULT.PTY\nquit\n"
        shutil.rmtree(self.orig, ignore_errors=True)
        if orig:
            fake_orig(self.orig, text, [], 0)

        def files(part):
            return dict({f"collect/after/{k}": v for k, v in part.items()},
                        **{"replay.json": QUIT0, "functions.tsv": sj_rows("fa")})  # [DR-1.0.1 #289]
        self.fake(exit=0, files=files(main), by_frames={n: {"files": files(f)} for n, f in (frames or {}).items()})
        code, out, err = self.drive(self.scenario(text, expect=expect), *extra)
        self.assertIn(code, (0, 1), err)
        entries = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"]
        self.assertEqual(len(entries), 1)
        self.assertEqual(code, 0 if entries[0]["status"] == "pass" else 1)
        return entries[0], out

    def test_unexpected_field(self) -> None:
        """SD-1, RP-2: the field the 13-run changes settles the problem; no run changing it fails."""
        e, out = self.sd_run(ROL_PAIR, {"current/PORT30.ROL": rol(self.tmp, loan=10)},
                             {13: {"current/PORT30.ROL": rol(self.tmp, loan=11)}})
        self.assertEqual((e["status"], e["problems"]), ("pass", 1))
        self.assertEqual(e["frames"], [{"problem": "unexpected", "pair": "before/PORT30.ROL after/PORT30.ROL",
                                        "item": "fields.loan", "n": 13}])
        self.assertIn("savediff sc.expect: pass (frame-count-only: 1 problems, each differing in a frames run)\n", out)
        self.assertEqual(len(self.calls()), 4)
        e, out = self.sd_run(ROL_PAIR, {"current/PORT30.ROL": rol(self.tmp, loan=10)})
        self.assertEqual((e["status"], e["reason"]),
                         ("fail", "frame-count: 1 of 1 problems differ in no frames run, first unexpected fields.loan"))
        self.assertNotIn("frames", e)
        self.assertIn(f"savediff sc.expect: fail (1 problems; {e['reason']})\n", out)

    def test_field_rules(self) -> None:
        """SD-2: wrong, changed and missing (its pattern), each with its field differing in a frames run or not."""
        for rule, main, changed, problem in (
                ("change fields.loan 0 -> 11", {"loan": 10}, {"loan": 12}, "wrong"),
                ("same fields.loan", {"loan": 10}, {"loan": 11}, "changed"),
                ("change fields.rum*", {}, {"rumors": 86}, "missing")):
            for differs in (True, False):
                with self.subTest(problem=problem, differs=differs):
                    e, _ = self.sd_run(ROL_PAIR + rule + "\n", {"current/PORT30.ROL": rol(self.tmp, **main)},
                                       {5: {"current/PORT30.ROL": rol(self.tmp, **(changed if differs else main))}})
                    self.assertEqual(e["problems"], 1)
                    self.assertEqual(e["status"], "pass" if differs else "fail", e["reason"])
                    if differs:
                        self.assertEqual([(f["problem"], f["n"]) for f in e["frames"]], [(problem, 5)])

    def test_files(self) -> None:
        """SD-3: a stray file absent from a frames run's changes or of another kind there settles; the same kind
        does not; an unused pattern settles when a frames run lists a path it matches."""
        changed = rol(self.tmp, loan=10)
        for frames_pty, status in ((b"pty", "pass"), (None, "pass"), (b"pty3", "fail")):
            with self.subTest(frames_pty=frames_pty):
                part = {"current/PORT30.ROL": changed}
                if frames_pty is not None:
                    part["current/DEFAULT.PTY"] = frames_pty
                e, _ = self.sd_run("files PORT30.ROL\n", {"current/PORT30.ROL": changed, "current/DEFAULT.PTY": b"pty2"},
                                   all_frames(**part))
                self.assertEqual((e["problems"], e["status"]), (1, status), e["reason"])
                if status == "pass":
                    self.assertEqual(e["frames"][0], {"problem": "unexpected file", "pair": None, "item": "DEFAULT.PTY",
                                                      "n": 2})
        base = {"current/PORT30.ROL": changed, "current/DEFAULT.PTY": b"pty"}
        for frames_part, status in ((dict(base, **{"save/NEW.DAT": b"n"}), "pass"), (base, "fail")):
            with self.subTest(status=status):
                e, _ = self.sd_run("files PORT30.ROL NEW.*\n", base, {13: frames_part})
                self.assertEqual((e["problems"], e["status"]), (1, status), e["reason"])
                if status == "pass":
                    self.assertEqual(e["frames"], [{"problem": "missing file", "pair": None, "item": "NEW.*", "n": 13}])

    def test_orig_pair(self) -> None:
        """SD-4: a ../orig pair: only after/PORT30.ROL is read in the frames run."""
        write(self.orig / "after" / "PORT30.ROL", rol(self.tmp))
        seen = []
        real = sd.diff

        def spy(a, b):
            seen.append((a, b))
            return real(a, b)
        with mock.patch.object(sd, "diff", spy):
            text = "exe SJ\ncollect PORT30.ROL DEFAULT.PTY\nquit\n"
            fake_orig(self.orig, text, [], 0)
            both = {"replay.json": QUIT0, "functions.tsv": sj_rows("fa")}  # [DR-1.0.1 #289]
            self.fake(exit=0, files={"collect/after/current/PORT30.ROL": rol(self.tmp, loan=10), **both},
                      by_frames={5: {"files": {"collect/after/current/PORT30.ROL": rol(self.tmp, loan=11), **both}}})
            code, _, err = self.drive(self.scenario(text, expect="pair ../orig/after/PORT30.ROL after/PORT30.ROL\n"))
        self.assertEqual(code, 0, err)
        e = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"][0]
        self.assertEqual(e["frames"], [{"problem": "unexpected", "pair": "../orig/after/PORT30.ROL after/PORT30.ROL",
                                        "item": "fields.loan", "n": 5}])
        frames_reads = [(a, b) for a, b in seen if "frames" in b]
        self.assertEqual(len(frames_reads), 3)
        for a, b in frames_reads:
            self.assertTrue(pathlib.Path(b).as_posix().endswith("after/PORT30.ROL"), b)
            self.assertNotIn("orig", pathlib.Path(a).as_posix().replace(self.tmp.as_posix(), ""))

    def test_every_problem(self) -> None:
        """SD-5: two problems, the last never differing, fail; both differing pass."""
        main = {"current/PORT30.ROL": rol(self.tmp, loan=10, rumors=86)}
        e, _ = self.sd_run(ROL_PAIR, main, {2: {"current/PORT30.ROL": rol(self.tmp, loan=10, rumors=87)}})
        self.assertEqual((e["problems"], e["status"]), (2, "fail"))
        self.assertEqual(e["reason"], "frame-count: 1 of 2 problems differ in no frames run, first unexpected fields.loan")
        e, _ = self.sd_run(ROL_PAIR, main, {2: {"current/PORT30.ROL": rol(self.tmp, loan=11, rumors=87)}})
        self.assertEqual((e["problems"], e["status"]), (2, "pass"))
        self.assertEqual(sorted(f["item"] for f in e["frames"]), ["fields.loan", "fields.rumors"])

    def test_unreadable(self) -> None:
        """SD-6: an unreadable main-run pair and a files line without sandbox.changes fail; an unreadable frames-run
        file shows nothing."""
        e, _ = self.sd_run("pair before/NONE.ROL after/NONE.ROL\n", {"current/PORT30.ROL": rol(self.tmp)})
        self.assertEqual((e["problems"], e["status"]), (1, "fail"))
        self.assertTrue(e["reason"].startswith("frame-count: cannot re-derive the problems: the pair before/NONE.ROL "
                                               "after/NONE.ROL cannot be read ("), e["reason"])
        text = "exe SJ\nquit\n"
        fake_orig(self.orig, text, [], 0)
        self.fake(exit=0, files={"replay.json": QUIT0, "functions.tsv": sj_rows("fa")})  # [DR-1.0.1 #289]
        code, _, err = self.drive(self.scenario(text, expect="files PORT30.ROL\n"))
        self.assertEqual(code, 1, err)
        e = [c for c in self.compare()["comparisons"] if c["kind"] == "savediff"][0]
        self.assertEqual((e["problems"], e["reason"]),
                         (1, "frame-count: cannot re-derive the problems: no sandbox.changes in the main run's meta.json"))
        self.assertEqual(len(self.calls()), 4)
        main = {"current/PORT30.ROL": rol(self.tmp, loan=10)}
        for last, status in (({"current/PORT30.ROL": rol(self.tmp, loan=11)}, "pass"), (main, "fail")):
            with self.subTest(status=status):
                e, _ = self.sd_run(ROL_PAIR, main, {2: {"current/PORT30.ROL": b"garbage"}, 13: last})
                self.assertEqual(e["status"], status, e["reason"])

    def test_no_orig(self) -> None:
        """FR-2, FR-3: --no-orig with a failing savediff, or a savediff unavailable: no frames run."""
        e, _ = self.sd_run(ROL_PAIR, {"current/PORT30.ROL": rol(self.tmp, loan=10)}, None, "--no-orig", orig=False)
        self.assertEqual(e["status"], "fail")
        self.assertEqual((len(self.calls()), self.compare()["frames"]), (1, None))
        e, _ = self.sd_run("bad line\n", {"current/PORT30.ROL": rol(self.tmp, loan=10)})
        self.assertEqual(e["status"], "unavailable")
        self.assertEqual((len(self.calls()), self.compare()["frames"]), (1, None))


def functions_tsv(*rows) -> bytes:
    """functions.tsv of (run, module, function) rows, first execution in row order."""
    return ("run\tmodule\tfunction\tcalls\tfirst\n"
            + "".join(f"{r}\t{m}\t{f}\t1\t{i}\n" for i, (r, m, f) in enumerate(rows, 1))).encode("ascii")


def sj_rows(*names) -> bytes:
    return functions_tsv(*((0, "SJ", n) for n in names))


class FramesFunctionsTests(Case):
    """FN-1-FN-6 (CP_202 D-8): the original runs fa, fb, fc, fd in run SJ."""
    ORIG = (("SJ", "SJ", "k_a", "fa", 10), ("SJ", "SJ", "k_b", "fb", 11), ("SJ", "SJ", "k_c", "fc", 12),
            ("SJ", "SJ", "k_d", "fd", 13))

    def fn_run(self, main, frames=None, orig=ORIG, switches=(), *extra, text="exe SJ\nquit\n", recorded=None,
               traced=()) -> tuple[list[dict], str, int]:
        """(the functions entries, stdout, the exit code) of a run whose main functions.tsv is main and whose frames
        runs' are frames[n]. [DR-1.0.1 #289] recorded: the Tracer model of text, whose untils are the recording's;
        traced: the traced run's meta.json as fake_traced takes it. With --no-orig there is no recording."""
        shutil.rmtree(self.orig, ignore_errors=True)
        if "--no-orig" not in extra:
            fake_orig(self.orig, text, recorded.untils if recorded else [], recorded.tick_count if recorded else 0)
        self.fake_traced(traced)
        self.trace_map.reset_mock()
        self.trace_map.side_effect = None
        self.trace_map.return_value = [{"exe": exe, "run": run, "key": key, "name": name, "calls": "1",
                                        "executions": "1", "csips": "1", "first": str(first)}
                                       for exe, run, key, name, first in orig]
        self.patch("load_layers", lambda exes: {(r[0], r[2]): "game" for r in orig})
        rj = replay_json(end="quit", exit_code=0, fatal=False, switches=switches)

        def files(tsv):
            return {"replay.json": rj, **({"functions.tsv": tsv} if tsv is not None else {})}
        self.fake(exit=0, files=files(main), by_frames={n: {"files": files(t)} for n, t in (frames or {}).items()})
        code, out, err = self.drive(self.scenario(text), *extra)
        self.assertIn(code, (0, 1), err)
        entries = [c for c in self.compare()["comparisons"] if c["kind"] == "functions"]
        # the functions entries are the run's only comparisons
        states = {c["status"] for c in entries}
        self.assertEqual(code, 0 if "pass" in states and "fail" not in states else 1)
        return entries, out, code

    def test_missing(self) -> None:
        """FN-1: a missing name in the 13-run only settles (n 13); in none it fails."""
        e, _, _ = self.fn_run(sj_rows("fa", "fb", "fd"), {13: sj_rows("fa", "fb", "fc", "fd")})
        self.assertEqual((e[0]["status"], e[0]["frames"]),
                         ("pass", {"missing": [{"name": "fc", "n": 13}], "extra": []}))
        e, out, _ = self.fn_run(sj_rows("fa", "fb", "fd"))
        self.assertEqual((e[0]["status"], e[0]["reason"]), ("fail", "frame-count: no frames run settles missing fc"))
        self.assertNotIn("frames", e[0])
        self.assertIn("unlayered; frame-count: no frames run settles missing fc)\n", out)

    def test_extra(self) -> None:
        """FN-2: an extra name absent from the 5-run settles (n 5); present in all it fails."""
        main = sj_rows("fa", "fb", "fc", "fd", "fz")
        e, _, _ = self.fn_run(main, {5: sj_rows("fa", "fb", "fc", "fd")})
        self.assertEqual((e[0]["status"], e[0]["frames"]["extra"]), ("pass", [{"name": "fz", "n": 5}]))
        e, _, _ = self.fn_run(main)
        self.assertEqual((e[0]["status"], e[0]["reason"]), ("fail", "frame-count: no frames run settles extra fz"))

    def test_each_by_another_run(self) -> None:
        """FN-4, RP-2: missing, extra and order each settled by another run."""
        e, out, _ = self.fn_run(sj_rows("fa", "fc", "fb", "fz"), {2: sj_rows("fa", "fc", "fb", "fz", "fd"),
                                                                  5: sj_rows("fa", "fc", "fb"),
                                                                  13: sj_rows("fa", "fb", "fc", "fz")})
        # [DR-1.0.1 #289] the order's settlement is its difference's n
        self.assertEqual((e[0]["status"], e[0]["frames"]),
                         ("pass", {"missing": [{"name": "fd", "n": 2}], "extra": [{"name": "fz", "n": 5}]}))
        self.assertEqual(e[0]["differences"], [{"position": 2, "orig": "fb", "port": "fc", "name": "fb", "n": 13}])
        self.assertIn("functions SJ: pass (frame-count-only: 1 missing, 1 extra, 1 order differences; each settled by "
                      "a frames run)\n  order 2 fb: frames run 13\n", out)
        self.assertEqual(self.compare()["counts"], {"pass": 1, "fail": 0, "unavailable": 2})  # [DR-1.0.1 #378]

    def test_runs(self) -> None:
        """FN-5: runs SJ (passing) and SF3 (failing), named from replay.json: only SF3 checked and settled."""
        orig = (("SJ", "SJ", "k_a", "fa", 1), ("SF3", "SF3", "k_g", "ga", 2), ("SF3", "SF3", "k_h", "gb", 3))
        sw = [{"n": 1, "module": "SF3", "tick": 0, "sync": None}]
        e, _, _ = self.fn_run(functions_tsv((0, "SJ", "fa"), (1, "SF3", "ga")),
                           {2: functions_tsv((0, "SJ", "fa"), (1, "SF3", "ga"), (1, "SF3", "gb"))}, orig, sw)
        self.assertEqual([(x["run"], x["status"], "frames" in x) for x in e], [("SJ", "pass", False),
                                                                             ("SF3", "pass", True)])
        self.assertEqual(e[1]["frames"]["missing"], [{"name": "gb", "n": 2}])

    def test_frames_tsv(self) -> None:
        """FN-6: a frames run's functions.tsv missing or malformed is no evidence; excepted names are left out of a
        frames run's lists too."""
        main = sj_rows("fa", "fb", "fd")
        for frames, why in ((None, "functions.tsv is missing"),
                            (b"run\tmodule\tfunction\tcount\tfirst\n", "functions.tsv is malformed: header ")):
            with self.subTest(why):
                e, _, _ = self.fn_run(main, {n: frames for n in (2, 5, 13)})
                self.assertEqual(e[0]["status"], "fail")
                self.assertTrue(e[0]["reason"].startswith(f"frame-count: no frames run is evidence (2: {why}"),
                                e[0]["reason"])
                self.assertEqual(e[0]["reason"].count(why), 3)
        folder = self.tmp / "excepted"
        write(folder / "functions.tsv", sj_rows("fa", "fx", "fb"))
        self.assertEqual(ps.port_run_names({"exe": "SJ"}, folder, {"switches": []}, {"fx"}), {"SJ": ["fa", "fb"]})
        self.assertEqual(ps.port_run_names({"exe": "SJ"}, folder, {"switches": []}, set()), {"SJ": ["fa", "fx", "fb"]})

    def test_single_entry(self) -> None:
        """FR-2: a functions comparison that is one failing entry (no functions.tsv) runs no frames run; a failing
        run entry does."""
        e, _, _ = self.fn_run(None)
        self.assertEqual((e[0]["run"], e[0]["status"]), (None, "fail"))
        self.assertEqual((len(self.calls()), self.compare()["frames"]), (1, None))
        e, _, _ = self.fn_run(sj_rows("fa", "fb", "fd"))
        self.assertEqual((len(self.calls()), len(self.compare()["frames"])), (4, 3))


class FramesScopeTests(Case):
    """EV-6, EV-7, RP-2: one run with a shot, a save diff and functions; a frames run's flushes after the shot or its
    end are evidence for the shot alone. [DR-1.0.1 #289] MP-4, MP-7: the main run's path in all three."""

    def scope_run(self, main, frames, by_frames=None, orig=FramesFunctionsTests.ORIG, **plan) -> tuple[dict, str, int]:
        """({kind, or a functions entry's run: entry}, stdout, the exit code): main and frames are the runs'
        functions.tsv; by_frames adds to each frames run's plan; plan goes to every run."""
        if not (SJD / "work" / "game" / "SPELLJAM" / "PORT30.ROL").is_file():
            self.skipTest("no PORT30.ROL in SJ_decomp's sandbox")
        self.install = self.make_install({"SJ.EXE": b"sj", "PORT30.ROL": rol(self.tmp)}, self.tmp / "src_scope")
        text = "exe SJ\ncollect PORT30.ROL\nrun 10t\nkeydown a\nkeyup a\nrun 6t\nshot s\nquit\n"
        self.fake_traced()  # [DR-1.0.1 #289]
        self.trace_map.side_effect = None
        self.trace_map.return_value = [{"exe": x, "run": r, "key": k, "name": n, "calls": "1", "executions": "1",
                                        "csips": "1", "first": str(f)} for x, r, k, n, f in orig]
        self.patch("load_layers", lambda exes: {(r[0], r[2]): "game" for r in orig})
        folder = self.tmp / "pics"
        for stem in list(range(18)) + ["m25", "m20"]:
            for ext, data in zip((".idx", ".pal", ".png"), picture(stem)):
                write(folder / f"{stem}{ext}", data)

        def files(tsv, loan):
            return {"functions.tsv": tsv, "collect/after/current/PORT30.ROL": rol(self.tmp, loan=loan)}
        shutil.rmtree(self.orig, ignore_errors=True)
        fake_orig(self.orig, text, [], 17, shots={"s": picture("m25")[2]})
        self.fake(exit=0, pictures=str(folder), files={"presents.tsv": P40, **files(main, 10)},
                  by_frames={n: dict(alt={"s": "m20"}, files=files(frames[n] if isinstance(frames, dict) else frames, 11),
                                     **(by_frames or {})) for n in (2, 5, 13)}, **plan)
        code, out, err = self.drive(self.scenario(text, expect=ROL_PAIR))
        self.assertIn(code, (0, 1), err)
        comparisons = self.compare()["comparisons"]
        # [DR-1.0.1 #378] a music entry by its name
        entries = {c["run"] if c["kind"] == "functions" else c["name"] if c["kind"] == "music" else c["kind"]: c
                   for c in comparisons}
        self.assertEqual(len(entries), len(comparisons))
        return entries, out, code

    def test_scope(self) -> None:
        for part, settles, why in (({}, True, None),
                                   ({"flushes": [{"tick": 18, "keys": 1}]}, False, "flushes removed 1 keys, the main run 0"),
                                   ({"end": "quit"}, False, "end quit against end")):
            with self.subTest(part=part):
                kinds, out, code = self.scope_run(sj_rows("fa", "fb", "fd"), sj_rows("fa", "fb", "fc", "fd"), part)
                self.assertEqual(set(kinds), {"shot", "savediff", "SJ", "events", "places"})  # [DR-1.0.1 #378]
                self.assertEqual(kinds["shot"]["status"], "pass", kinds["shot"]["reason"])
                for kind in ("savediff", "SJ"):
                    self.assertEqual(kinds[kind]["status"], "pass" if settles else "fail", kinds[kind].get("reason"))
                    if not settles:
                        self.assertEqual(kinds[kind]["reason"], f"frame-count: no frames run is evidence (2: {why}; "
                                                                f"5: {why}; 13: {why})")
                self.assertEqual(code, 0 if settles else 1)
                if settles:
                    self.assertIn("savediff sc.expect: pass (frame-count-only: 1 problems, each differing in a frames "
                                  "run)\nfunctions SJ: pass (frame-count-only: 1 missing, 0 extra, 0 order differences; "
                                  "each settled by a frames run)\n", out)

    def test_path_scope(self) -> None:
        """[DR-1.0.1 #289] MP-4: a switch at the shot's tick; the frames runs lack a name of run 1: the shot and run
        0's entry are judged through run 0, the save diff and run 1's entry through run 1."""
        orig = FramesFunctionsTests.ORIG + (("SF3", "SF3", "k_g", "ga", 20), ("SF3", "SF3", "k_h", "gb", 21))
        kinds, _, code = self.scope_run(
            functions_tsv((0, "SJ", "fa"), (0, "SJ", "fb"), (0, "SJ", "fd"), (1, "SF3", "ga")),
            functions_tsv((0, "SJ", "fa"), (0, "SJ", "fb"), (0, "SJ", "fc"), (0, "SJ", "fd"), (1, "SF3", "gb")),
            orig=orig, switches=[{"n": 1, "module": "SF3", "tick": 17, "sync": None}])
        self.assertEqual(code, 1)
        self.assertEqual({k: e["status"] for k, e in kinds.items()},
                         {"shot": "pass", "savediff": "fail", "SJ": "pass", "SF3": "fail", "events": "unavailable",
                          "places": "unavailable"})  # [DR-1.0.1 #378]
        why = "left the main run's path: SF3 never ran ga"
        for kind in ("savediff", "SF3"):
            self.assertEqual(kinds[kind]["reason"], f"frame-count: no frames run is evidence (2: {why}; 5: {why}; "
                                                    f"13: {why})")

    def test_path_one_run(self) -> None:
        """[DR-1.0.1 #289] MP-7: frames run 13 off the path: each kind passes on the others and names it."""
        full = sj_rows("fa", "fb", "fc", "fd")
        kinds, out, code = self.scope_run(sj_rows("fa", "fb", "fd"), {2: full, 5: full, 13: sj_rows("fb", "fc", "fd")})
        why = "left the main run's path: SJ never ran fa"
        self.assertEqual(code, 0)
        self.assertEqual({k: e["reason"] for k, e in kinds.items() if k not in ("events", "places")}, {  # [#378]
            "shot": "frame-count-only: 2 pixels of the picture 0 ticks earlier differ, all in the frame-dependent region "
                    f"of 40 pixels; no evidence: 13: {why}",
            "savediff": f"frame-count-only: 1 problems, each differing in a frames run; no evidence: 13: {why}",
            "SJ": "frame-count-only: 1 missing, 0 extra, 0 order differences; each settled by a frames run; no evidence: "
                  f"13: {why}"})
        for what in ("shot s", "savediff sc.expect", "functions SJ"):
            kind = what.split()[0] if "SJ" not in what else "SJ"
            self.assertIn(f"{what}: pass ({kinds[kind]['reason']})\n", out)
        self.assertEqual([(f["n"], f["path"]) for f in self.compare()["frames"]], [(2, None), (5, None), (13, why)])


# -- [DR-1.0.1 #289] the functions and frames comparisons (TA-1.0.1.1 §4.10 as amended for #289; CP_289 §4) ---------
UNTIL = "until SJ DGROUP:0010 == 1 max 1s step 0.5s\n"


class DisagreeingWaitsTests(Case):
    """DW rows: both sides' untils are Tracer.until's own records, from the model."""
    ORIG = FramesFunctionsTests.ORIG
    fn_run = FramesFunctionsTests.fn_run
    MISSING = staticmethod(lambda: sj_rows("fa", "fb", "fd"))  # fc missing: the entry fails

    def records(self, text, outcomes) -> list[dict]:
        """A traced run's untils: the model's records without the tick only a --fast run has."""
        records = [{k: v for k, v in r.items() if k != "tick"} for r in self.model(text, outcomes).untils]
        self.assertEqual(len(records), len(outcomes))
        return records

    def one(self, until, outcome, traced, main=None) -> tuple[dict, str]:
        """The single entry of a scenario with one until, the recording's outcome given."""
        text = f"exe SJ\n{until}quit\n"
        e, out, code = self.fn_run(main or self.MISSING(), text=text, recorded=self.model(text, [outcome]),
                                   traced=traced)
        self.assertEqual((len(e), code), (1, 1))
        return e[0], out

    def assert_entry(self, e, why, i=1) -> None:
        """Unavailable at until i for why, or still the failure it was (why None)."""
        self.assertEqual(e["missing"], ["fc"])
        self.assertNotIn("frames", e)
        self.assertEqual((e["status"], e["waits"], e["reason"]),
                         ("fail", None, "frame-count: no frames run settles missing fc") if why is None
                         else ("unavailable", i, f"waits disagree at until {i}: {why}"))

    def test_met_and_timed_out(self) -> None:
        """DW-1."""
        text = f"exe SJ\n{UNTIL}quit\n"
        for recorded, traced, why in ((None, 1, "the recording timed out, the traced run was met"),
                                      (1, None, "the recording was met, the traced run timed out"),
                                      (1, 1, None), (None, None, None)):
            with self.subTest(recorded=recorded, traced=traced):
                records = self.records(text, [traced])
                self.assertEqual(records[0]["ok"], traced is not None)
                self.assert_entry(self.one(UNTIL, recorded, records)[0], why)

    def test_values(self) -> None:
        """DW-2: two values count on `!=` alone, and only when both runs met it."""
        for op, ok, traced_value, why in (("!=", True, 7, "the recording read 6, the traced run 7"),
                                          ("!=", True, 6, None), ("!=", False, 6, None), (">=", True, 6, None)):
            with self.subTest(op=op, ok=ok, traced_value=traced_value):
                until = UNTIL.replace("== 1", f"{op} 5")
                text = f"exe SJ\n{until}quit\n"
                recorded = self.model(text, [1 if ok else None])
                self.assertEqual(recorded.untils[0]["value"], (6 if op == "!=" else 5) if ok else None)
                records = self.records(text, [1 if ok else None])
                recorded.untils[0]["value"] = 5 if op == ">=" or not ok else 6
                records[0]["value"] = traced_value
                e, _, _ = self.fn_run(self.MISSING(), text=text, recorded=recorded, traced=records)
                self.assert_entry(e[0], why)

    def test_conditions(self) -> None:
        """DW-3: each of the condition's six fields, max and step alone, an until-exe, a condition and ok."""
        record = self.records(f"exe SJ\n{UNTIL}quit\n", [1])[0]
        u = record["until"]
        other = {"exe": "SF3", "seg": "0010", "off": 17, "size": 2, "op": ">=", "value": 2}
        self.assertEqual({f for f in other if u[f] != other[f]}, set(other))
        another = "the traced run waited on another condition"
        for until, changes, why in [(dict(u, **{f: v}), {}, another) for f, v in other.items()] + [
                (dict(u, max=u["max"] + 1, step=u["step"] + 1), {}, None),
                ({"exe": "SJ", "max": u["max"], "step": u["step"]}, {}, another),
                (dict(u, off=17), {"ok": False}, another)]:
            with self.subTest(until=until, changes=changes):
                self.assert_entry(self.one(UNTIL, 1, [dict(record, until=until, **changes)])[0], why)

    def test_the_first_until(self) -> None:
        """DW-4: the first disagreement over the records both runs hold."""
        text = f"exe SJ\n{UNTIL * 3}quit\n"
        good = self.records(text, [1, 1, 1])
        bad = [dict(r, ok=False) for r in good]
        for traced, i in ((good[:1] + bad[1:], 2), (good[:2] + bad[2:], 3), (good[:2], None), (good + bad[:1], None)):
            with self.subTest(traced=[r["ok"] for r in traced]):
                e, _, _ = self.fn_run(self.MISSING(), text=text, recorded=self.model(text, [1, 1, 1]), traced=traced)
                self.assert_entry(e[0], None if i is None else "the recording was met, the traced run timed out", i)

    RUNS_TEXT = (f"exe SJ\n{UNTIL}until-exe SF3 max 1s step 0.5s\n{UNTIL.replace('SJ', 'SF3')}"
                 "until-exe SJ max 1s step 0.5s\nquit\n")
    RUNS_ORIG = (("SJ", "SJ", "k_a", "fa", 1), ("SJ", "SJ", "k_b", "fb", 2), ("SF3", "SF3", "k_g", "ga", 3),
                 ("SF3", "SF3", "k_h", "gb", 4), ("SJ", "SJ#2", "k_a", "fa", 5), ("SJ", "SJ#2", "k_b", "fb", 6))
    RUNS_SWITCHES = ({"n": 1, "module": "SF3", "tick": 0, "sync": None}, {"n": 2, "module": "SJ", "tick": 0, "sync": None})

    def runs(self, at, main, orig=RUNS_ORIG, switches=RUNS_SWITCHES) -> tuple[dict, int]:
        """{run: (status, waits)} and the exit code, the traced run's until at (from 1) timed out."""
        records = self.records(self.RUNS_TEXT, [1, 1, 1, 1])
        records[at - 1]["ok"] = False
        e, _, code = self.fn_run(main, None, orig, switches, text=self.RUNS_TEXT,
                                 recorded=self.model(self.RUNS_TEXT, [1, 1, 1, 1]), traced=records)
        return {x["run"]: (x["status"], x["waits"]) for x in e}, code

    def test_module_runs(self) -> None:
        """DW-5: the until's own run and the later ones; an until-exe's step lies in the run before its switch."""
        main = functions_tsv((0, "SJ", "fa"), (1, "SF3", "ga"), (2, "SJ", "fa"))
        for at, first in ((3, 1), (1, 0), (2, 0)):
            with self.subTest(at=at):
                got, _ = self.runs(at, main)
                self.assertEqual(list(got.items()), [(run, ("unavailable", at) if i >= first else ("fail", None))
                                                     for i, run in enumerate(("SJ", "SF3", "SJ#2"))])

    def test_the_traced_run_alone(self) -> None:
        """DW-6: a run the traced run alone has comes after the port's."""
        got, _ = self.runs(3, sj_rows("fa"), self.RUNS_ORIG[:4], ())
        self.assertEqual(got, {"SJ": ("fail", None), "SF3": ("unavailable", 3)})

    def test_result(self) -> None:
        """DW-7: a passing entry past the disagreement stays a pass; unavailable entries alone are no pass."""
        got, code = self.runs(1, functions_tsv((0, "SJ", "fa"), (0, "SJ", "fb"), (1, "SF3", "ga")), self.RUNS_ORIG[:4],
                              self.RUNS_SWITCHES[:1])
        self.assertEqual((got, code), ({"SJ": ("pass", None), "SF3": ("unavailable", 1)}, 0))
        self.assertEqual(self.compare()["counts"], {"pass": 1, "fail": 0, "unavailable": 3})  # [DR-1.0.1 #378]
        self.assertEqual(self.compare()["result"], "pass")
        got, code = self.runs(1, sj_rows("fa"), self.RUNS_ORIG[:2], ())
        self.assertEqual((got, code), ({"SJ": ("unavailable", 1)}, 1))
        self.assertEqual(self.compare()["counts"], {"pass": 0, "fail": 0, "unavailable": 3})  # [DR-1.0.1 #378]

    def test_settled(self) -> None:
        """DW-8: the frame-count rule comes first: what it settles stays a pass."""
        text = f"exe SJ\n{UNTIL}quit\n"
        e, _, code = self.fn_run(self.MISSING(), {13: sj_rows("fa", "fb", "fc", "fd")}, text=text,
                                 recorded=self.model(text, [1]), traced=self.records(text, [None]))
        self.assertEqual((e[0]["status"], e[0]["waits"], code), ("pass", None, 0))
        self.assertEqual(e[0]["frames"], {"missing": [{"name": "fc", "n": 13}], "extra": []})

    def test_no_recording(self) -> None:
        """DW-9: without a recording nothing is set against the traced run's waits."""
        text = f"exe SJ\n{UNTIL}quit\n"
        e, _, code = self.fn_run(self.MISSING(), None, self.ORIG, (), "--no-orig", text=text,
                                 traced=self.records(text, [None]))
        self.assertEqual((e[0]["status"], e[0]["waits"], e[0]["missing"], code), ("fail", None, ["fc"], 1))
        self.assertNotIn("reason", e[0])

    def test_lines(self) -> None:
        """RR-1 (unavailable): the lists' counts and the reason, and no order line."""
        text = f"exe SJ\n{UNTIL}quit\n"
        e, out = self.one(UNTIL, 1, self.records(text, [None]), sj_rows("fa", "fd", "fb"))
        self.assertEqual([d["name"] for d in e["differences"]], ["fb"])
        self.assertIn("functions SJ: unavailable (1 missing, 0 extra, 1 order differences; 0 call counts differ, 0 "
                      "unlayered; waits disagree at until 1: the recording was met, the traced run timed out)\n"
                      + no_music_lines() + "install: ", out)  # [DR-1.0.1 #378]


class TracedMetaTests(Case):
    """MT rows: the traced run's meta.json."""
    ORIG = FramesFunctionsTests.ORIG
    fn_run = FramesFunctionsTests.fn_run
    SAME = staticmethod(lambda: sj_rows("fa", "fb", "fc", "fd"))

    def test_mixed(self) -> None:
        """MT-1: one unavailable entry before trace_map.py and functions.tsv are read."""
        for tsv in (self.SAME(), None):
            for extra in ((), ("--no-orig",)):
                with self.subTest(tsv=tsv is not None, extra=extra):
                    e, out, code = self.fn_run(tsv, None, self.ORIG, (), *extra, traced={"mode": "mixed", "untils": []})
                    reason = "the traced run is mixed: traced only from its trace on step"
                    self.assertEqual(e, [{"kind": "functions", "run": None, "status": "unavailable", "reason": reason,
                                          "waits": None}])
                    self.assertIn(f"functions: unavailable ({reason})\n", out)
                    self.assertEqual(code, 1)
                    self.trace_map.assert_not_called()
        e, _, code = self.fn_run(self.SAME(), traced={"untils": []})
        self.assertEqual((e[0]["run"], e[0]["status"], code), ("SJ", "pass", 0))
        self.trace_map.assert_called_once()

    def test_faulty(self) -> None:
        """MT-2: a missing or faulty meta.json, each reason; the controls are compared."""
        good = {"ok": True, "until": {"exe": "SJ"}}
        for meta, why in ((None, "unreadable ("), ("{", "unreadable ("), ("[]", "not an object"),
                          ({"mode": "full"}, "untils is not a list"), ({"untils": {}}, "untils is not a list"),
                          ([good, {"until": {}}], "untils[1] needs a boolean ok"),
                          ([good, {"ok": 1}], "untils[1] needs a boolean ok"),
                          ([good, "ok"], "untils[1] needs a boolean ok")):
            with self.subTest(meta=meta):
                e, _, code = self.fn_run(None, traced=meta)
                self.assertEqual((len(e), e[0]["run"], e[0]["status"], e[0]["waits"], code),
                                 (1, None, "unavailable", None, 1))
                want = f"the traced run's meta.json: {why}"
                self.assertTrue(e[0]["reason"].startswith(want) if why.endswith("(") else e[0]["reason"] == want,
                                e[0]["reason"])
                self.trace_map.assert_not_called()
        for meta in ([], [good, good]):
            with self.subTest(meta=meta):
                e, _, code = self.fn_run(self.SAME(), traced=meta)
                self.assertEqual((e[0]["run"], e[0]["status"], code), ("SJ", "pass", 0))


class PathTests(Case):
    """MP rows: a frames run is evidence only on the main run's path (MP-4 and MP-7: FramesScopeTests)."""
    ORIG = FramesFunctionsTests.ORIG
    fn_run = FramesFunctionsTests.fn_run
    run_shot = FramesShotTests.run_shot
    timing = TimingTests.timing
    shot = TimingTests.shot

    def path_run(self, main, frames, *ticks) -> dict:
        """The shot at tick 17, a frame-count pass where a frames run is evidence: main and frames (one for all, or
        {n: …}) are functions.tsv, or None for a run without one; ticks are the switches' (to SF3, SJ, …)."""
        switches = [{"n": i, "module": ("SJ", "SF3")[i % 2], "tick": t, "sync": None} for i, t in enumerate(ticks, 1)]
        if not isinstance(frames, dict):
            frames = {n: frames for n in (2, 5, 13)}
        self.run_shot("m25", P40, {n: {"alt": {"s": "m20"}, "files": {} if t is None else {"functions.tsv": t}}
                                   for n, t in frames.items()}, files={"functions.tsv": main}, switches=switches)
        return self.shot()

    def assert_left(self, e, why) -> None:
        """No frames run is evidence for the shot, each for why; or it passes (why None)."""
        self.assertEqual(e["status"], "pass" if why is None else "fail", e["reason"])
        if why is not None:
            self.assertTrue(e["reason"].endswith(f"frame-count: no frames run's picture (2: {why}; 5: {why}; 13: {why})"),
                            e["reason"])

    def test_names(self) -> None:
        """MP-1: none, one or two names lacking, the first by its `first`, not by the rows' order; one more."""
        names = ("fa", "fb", "fc")
        main = ("run\tmodule\tfunction\tcalls\tfirst\n" + "".join(
            f"0\tSJ\t{n}\t1\t{names.index(n) + 1}\n" for n in ("fc", "fb", "fa"))).encode("ascii")
        left = "left the main run's path: SJ never ran "
        for frames, why in ((names, None), (("fa", "fc"), left + "fb"), (("fc",), left + "fa and 1 more"),
                            ((), left + "fa and 2 more"), (names + ("fz",), None)):
            with self.subTest(frames=frames):
                self.assert_left(self.path_run(main, sj_rows(*frames)), why)

    def test_through_the_shot(self) -> None:
        """MP-2, MP-3: through the shot's module run, the main run's switches below its tick."""
        left = "left the main run's path: "
        two = ((0, "SJ", "fa"), (1, "SF3", "ga"))
        three = ((0, "SJ", "fa"), (0, "SJ", "fb"), (1, "SF3", "fa"), (1, "SF3", "ga"), (2, "SJ", "fz"))
        for rows, lacking, ticks, why in ((two, two[1], (16,), left + "SF3 never ran ga"), (two, two[1], (17,), None),
                                          (two, two[0], (16,), left + "SJ never ran fa"),
                                          (two, two[0], (17,), left + "SJ never ran fa"),
                                          (three, three[3], (5, 8), left + "SF3 never ran ga"),
                                          (three, three[4], (5, 8), left + "SJ#2 never ran fz"),
                                          (three, three[2], (5, 8), left + "SF3 never ran fa")):
            with self.subTest(lacking=lacking, ticks=ticks):
                self.assert_left(self.path_run(functions_tsv(*rows), functions_tsv(*(r for r in rows if r != lacking)),
                                               *ticks), why)

    def test_unreadable(self) -> None:
        """MP-6: either run's functions.tsv missing or malformed."""
        good, bad = sj_rows("fa"), b"run\tmodule\tfunction\tcount\tfirst\n"
        malformed = "functions.tsv is malformed: header 'run\\tmodule\\tfunction\\tcount\\tfirst'"
        for main, frames, why in ((good, None, "functions.tsv is missing"), (good, bad, malformed),
                                  (None, good, "the main run's functions.tsv is missing"),
                                  (bad, good, "the main run's " + malformed)):
            with self.subTest(why):
                self.assert_left(self.path_run(main, frames), why)

    def test_after_the_shot(self) -> None:
        """MP-8: a name lacking only after the shot's run: the shot rests on the run, whose `path` names it."""
        rows = ((0, "SJ", "fa"), (1, "SF3", "ga"))
        full = functions_tsv(*rows)
        e = self.path_run(full, {2: full, 5: full, 13: functions_tsv(rows[0])}, 17)
        self.assertEqual(e["status"], "pass")
        self.assertNotIn("no evidence", e["reason"])
        self.assertEqual([f["path"] for f in self.compare()["frames"]],
                         [None, None, "left the main run's path: SF3 never ran ga"])

    def test_own_extra(self) -> None:
        """MP-5: a functions entry's own extra names may be absent in its run alone (FN-2: they settle); an earlier
        run's may not, nor an excepted name."""
        sf3 = (("SF3", "SF3", "k_g", "ga", 20),)
        sw = [{"n": 1, "module": "SF3", "tick": 0, "sync": None}]
        orig = self.ORIG[:1] + (("SJ", "SJ", "k_z", "fz", 15),) + sf3
        rows = ((0, "SJ", "fa"), (0, "SJ", "fz"), (1, "SF3", "ga"), (1, "SF3", "fz"))
        e, _, _ = self.fn_run(functions_tsv(*rows), {5: functions_tsv(*rows[:3])}, orig, sw)
        self.assertEqual([(x["run"], x["status"]) for x in e], [("SJ", "pass"), ("SF3", "pass")])
        self.assertEqual(e[1]["frames"], {"missing": [], "extra": [{"name": "fz", "n": 5}]})
        e, _, _ = self.fn_run(functions_tsv(*rows), {5: functions_tsv(rows[0], rows[2])}, orig, sw)
        self.assertEqual([x["status"] for x in e], ["pass", "fail"])
        self.assertEqual(e[1]["reason"], "frame-count: no frames run settles extra fz; no evidence: 5: left the main "
                                         "run's path: SJ never ran fz")
        names = write(self.tmp / "except.txt", "fx\n")
        full = sj_rows("fa", "fb", "fc", "fd")
        e, _, _ = self.fn_run(sj_rows("fa", "fb", "fd", "fx"), {n: full for n in (2, 5, 13)}, self.ORIG, (), "--except",
                              names)
        why = "left the main run's path: SJ never ran fx"
        self.assertEqual((e[0]["status"], e[0]["missing"], e[0]["extra"], e[0]["reason"]), (
            "fail", ["fc"], [], f"frame-count: no frames run is evidence (2: {why}; 5: {why}; 13: {why})"))

    def test_run_the_port_lacks(self) -> None:
        """MP-5: an entry of the traced run alone is judged through the main run's last run."""
        orig = self.ORIG[:1] + (("SF3", "SF3", "k_g", "ga", 20), ("OTC", "OTC", "k_o", "oa", 30))
        sw = [{"n": 1, "module": "SF3", "tick": 0, "sync": None}]
        rows = ((0, "SJ", "fa"), (1, "SF3", "ga"))
        e, _, _ = self.fn_run(functions_tsv(*rows), {2: functions_tsv(rows[0])}, orig, sw)
        self.assertEqual([(x["run"], x["status"]) for x in e], [("SJ", "pass"), ("SF3", "pass"), ("OTC", "fail")])
        self.assertEqual(e[2]["reason"], "frame-count: no frames run settles missing oa; no evidence: 2: left the main "
                                         "run's path: SF3 never ran ga")


class OrderTests(Case):
    """OD and RR-1 rows: the order walk and its settlements, on hand-worked lists."""
    ORIG = FramesFunctionsTests.ORIG
    fn_run = FramesFunctionsTests.fn_run

    def test_walk(self) -> None:
        """OD-1-OD-4."""
        for orig, port, want in (("", "", []), ("abcd", "abcd", []),
                                 ("abcd", "acdb", [(2, "b", "c", "b")]),
                                 ("abcd", "adbc", [(2, "b", "d", "d")]),  # the port's head is the farther
                                 ("abcd", "bacd", [(1, "a", "b", "a")]),  # a tie: the original's
                                 ("abcdef", "bacdfe", [(1, "a", "b", "a"), (5, "e", "f", "e")]),
                                 ("abcd", "cdba", [(1, "a", "c", "a"), (2, "b", "c", "b")])):
            with self.subTest(orig=orig, port=port):
                got = ps.order_differences(list(orig), list(port))
                self.assertEqual(got, [{"position": p, "orig": a, "port": b, "name": n, "n": None}
                                       for p, a, b, n in want])

    def rows(self, names) -> tuple:
        return tuple(("SJ", "SJ", f"k_{n}", n, i) for i, n in enumerate(names, 1))

    def order_run(self, orig, main, frames=None, *extra) -> tuple[dict, str]:
        """The one entry of a run; orig, main and frames[n] are strings, a letter x the function fx."""
        def names(letters):
            return [f"f{c}" for c in letters]
        e, out, _ = self.fn_run(sj_rows(*names(main)), {n: sj_rows(*names(f)) for n, f in (frames or {}).items()},
                                self.rows(names(orig)), (), *extra)
        self.assertEqual(len(e), 1)
        return e[0], out

    def test_shared_names(self) -> None:
        """OD-5: names one side alone ran, and excepted ones, are not walked and not counted."""
        names = write(self.tmp / "except.txt", "fe\n")
        e, _ = self.order_run("aoebc", "aezcb", None, "--no-orig", "--except", names)
        self.assertEqual((e["missing"], e["extra"]), (["fo"], ["fz"]))
        self.assertEqual(e["first_difference"], {"position": 2, "orig": "fb", "port": "fc"})
        self.assertEqual(e["differences"], [{"position": 2, "orig": "fb", "port": "fc", "name": "fb", "n": None}])
        e, _ = self.order_run("abc", "abc", None, "--no-orig")
        self.assertEqual((e["status"], e["first_difference"], e["differences"]), ("pass", None, []))

    def test_settled(self) -> None:
        """OD-6: the moved name on the other side of a name it passed, than in the main run."""
        for frames, settles in (("abcd", True), ("cabd", False), ("acdb", False), ("acbd", False)):
            with self.subTest(frames=frames):
                e, _ = self.order_run("abcd", "acbd", {2: frames})
                self.assertEqual(e["first_difference"], {"position": 2, "orig": "fb", "port": "fc"})
                self.assertEqual(e["differences"], [{"position": 2, "orig": "fb", "port": "fc", "name": "fb",
                                                     "n": 2 if settles else None}])
                if settles:
                    self.assertEqual((e["status"], e["frames"]), ("pass", {"missing": [], "extra": []}))
                else:
                    self.assertEqual((e["status"], e["reason"]),
                                     ("fail", "frame-count: no frames run settles the order of fb at 2"))
                    self.assertNotIn("frames", e)

    def test_one_passed_name(self) -> None:
        """OD-7: b passed c and d; a frames run that moves it across one of them is enough."""
        for frames in ("acbde", "abcde"):
            with self.subTest(frames=frames):
                e, _ = self.order_run("abcde", "acdbe", {2: frames})
                self.assertEqual([(d["name"], d["n"]) for d in e["differences"]], [("fb", 2)])
                self.assertEqual(e["status"], "pass")

    def test_first_run(self) -> None:
        """OD-8."""
        e, _ = self.order_run("abcd", "acbd", {5: "abcd", 13: "abcd"})
        self.assertEqual([d["n"] for d in e["differences"]], [5])

    def test_each_difference(self) -> None:
        """OD-9, RR-1: a frames run that settles the first difference leaves the second failing."""
        e, out = self.order_run("abcdef", "bacdfe", {2: "abcdfe"})
        self.assertEqual((e["status"], e["reason"]), ("fail", "frame-count: no frames run settles the order of fe at 5"))
        self.assertEqual([(d["name"], d["n"]) for d in e["differences"]], [("fa", 2), ("fe", None)])
        self.assertIn("functions SJ: fail (0 missing, 0 extra, 2 order differences; 0 call counts differ, 0 unlayered; "
                      "frame-count: no frames run settles the order of fe at 5)\n  order 1 fa: frames run 2\n"
                      "  order 5 fe: not settled\n" + no_music_lines() + "install: ", out)  # [DR-1.0.1 #378]
        e, out = self.order_run("abcdef", "bacdfe", {2: "abcdfe", 13: "bacdef"})
        self.assertEqual((e["status"], [(d["name"], d["n"]) for d in e["differences"]]),
                         ("pass", [("fa", 2), ("fe", 13)]))
        self.assertIn("functions SJ: pass (frame-count-only: 0 missing, 0 extra, 2 order differences; each settled by a "
                      "frames run)\n  order 1 fa: frames run 2\n  order 5 fe: frames run 13\n" + no_music_lines()
                      + "install: ", out)  # [DR-1.0.1 #378]

    def test_never_ran(self) -> None:
        """OD-10: a frames run that never ran the moved name left the path."""
        e, _ = self.order_run("abcd", "acbd", {2: "acd"})
        self.assertEqual((e["status"], e["differences"][0]["n"]), ("fail", None))
        self.assertEqual(e["reason"], "frame-count: no frames run settles the order of fb at 2; no evidence: 2: left the "
                                      "main run's path: SJ never ran fb")
        self.assertFalse(ps.moves_across("b", (list("abc"), list("acb")), list("ac")))

    def test_no_evidence(self) -> None:
        """OD-11 (CP_289 D-4): no frames run is evidence: each difference is named."""
        e, _ = self.order_run("abcdef", "bacdfe", {n: "abcde" for n in (2, 5, 13)})
        why = "left the main run's path: SJ never ran ff"
        self.assertEqual((e["status"], e["reason"]), (
            "fail", f"frame-count: no frames run is evidence (2: {why}; 5: {why}; 13: {why}) for the order of fa at 1, "
                    "the order of fe at 5"))

    def test_lines(self) -> None:
        """RR-1: a passing entry, and a failing one with no recording."""
        _, out = self.order_run("abc", "abc", None, "--no-orig")
        self.assertIn("functions SJ: pass (0 missing, 0 extra, 0 order differences; 0 call counts differ, 0 unlayered)\n"
                      + no_music_lines("no original run") + "install: ", out)  # [DR-1.0.1 #378]
        e, out = self.order_run("abcdef", "bacdfe", None, "--no-orig")
        self.assertNotIn("reason", e)
        self.assertIn("functions SJ: fail (0 missing, 0 extra, 2 order differences; 0 call counts differ, 0 unlayered)\n"
                      "  order 1 fa: not settled\n  order 5 fe: not settled\n" + no_music_lines("no original run")
                      + "install: ", out)  # [DR-1.0.1 #378]


class FramesCellTests(unittest.TestCase):
    """RP-3 (CP_202 D-9): the suite's cells with frame-count passes."""

    def test_cells(self) -> None:
        def shot(**extra):
            return dict({"kind": "shot", "status": "pass", "offset": None}, **extra)

        def fn(status, waits):  # [DR-1.0.1 #289]
            return {"kind": "functions", "run": "SJ", "status": status, "waits": waits}
        fc = {"k": 0, "pixels": 1, "region": 2}
        for entries, column, want in (
                ([shot(offset=1), shot(frames=fc)], "shots", "pass 2/2 (1 timing-only, 1 frame-count)"),
                ([shot(frames=fc)], "shots", "pass 1/1 (0 timing-only, 1 frame-count)"),
                ([shot(offset=1)], "shots", "pass 1/1 (1 timing-only)"),
                ([{"kind": "savediff", "status": "pass", "frames": []}], "savediff", "pass (frame-count)"),
                ([{"kind": "savediff", "status": "pass"}], "savediff", "pass"),
                ([{"kind": "functions", "status": "pass"}, {"kind": "functions", "status": "pass", "frames": {}}],
                 "functions", "pass (frame-count)"),
                ([{"kind": "functions", "status": "fail"}, {"kind": "functions", "status": "pass", "frames": {}}],
                 "functions", "fail"),
                # [DR-1.0.1 #289] RR-2 (CP_289 §4)
                ([fn("unavailable", 3)], "functions", "unavailable (waits)"),
                ([fn("unavailable", None)], "functions", "unavailable"),
                ([fn("pass", None), fn("unavailable", 3)], "functions", "unavailable (waits)"),
                ([fn("fail", None), fn("unavailable", 3)], "functions", "fail")):
            with self.subTest(want=want):
                cells = ps.suite_cells({"comparisons": entries, "install": {"status": "pass"}})
                self.assertEqual(cells[column], want)


# -- [DR-1.0.1 #378] the music comparison (TA-1.0.1.12 §4.9, AD-13; CP_378 §4 ME, PL, PF and MC rows) ----------------
def music_tsv(*rows) -> bytes:
    """music.tsv of (run, kind, number, tick, status, data1, data2) rows, absent trailing fields empty."""
    lines = ["run\tkind\tnumber\ttick\tstatus\tdata1\tdata2"]
    for r in rows:
        r = list(r) + [None] * (7 - len(r))
        lines.append("\t".join("" if v is None else str(v) for v in r))
    return ("\n".join(lines) + "\n").encode("ascii")


def xmi_bytes(*parts: bytes) -> bytes:
    """CAT XMID { FORM XMID { EVNT } } of the EVNT bytes (intervals and events as given), built by hand with IFF's
    big-endian lengths, independent of xmi.py's encoder."""
    def chunk(tag: bytes, body: bytes) -> bytes:
        return tag + len(body).to_bytes(4, "big") + body
    return chunk(b"CAT ", b"XMID" + chunk(b"FORM", b"XMID" + chunk(b"EVNT", b"".join(parts))))


# song X (ST1_GR1.XMI, song 0): tick 0 a Program Change, Note On A (channel 0, key 60, 3 ticks), a controller; tick 2
# Note On B (channel 1, key 64, 1 tick); tick 3 both Note Offs, then Note On C (key 67, a two-byte duration of 300) and
# a tempo meta; tick 7 a controller; the end of track at E = 8 (C still sounding)
SONG_X = xmi_bytes(b"\xc0\x05", b"\x90\x3c\x64\x03", b"\xb0\x07\x50", b"\x02", b"\x91\x40\x50\x01", b"\x01",
                   b"\x90\x43\x46\x82\x2c", b"\xff\x51\x03\x07\xa1\x20", b"\x04", b"\xb0\x0a\x40", b"\x01",
                   b"\xff\x2f\x00")
X_ROWS = {0: [(192, 5, 0), (144, 60, 100), (176, 7, 80)], 2: [(145, 64, 80)],
          3: [(128, 60, 0), (129, 64, 0), (144, 67, 70)], 7: [(176, 10, 64)]}
X_END = 8
# song Y (ST2_GR1.XMI, song 1): notes from 0 to 5 (key 60), 1 to 7 (channel 1, key 62), 2 to 4 (channel 2, key 64),
# 2 to 7 (key 72) and 5 to 6 (channel 3, key 67); the end of track at 15
SONG_Y = xmi_bytes(b"\x90\x3c\x64\x05", b"\x01", b"\x91\x3e\x64\x06", b"\x01", b"\x92\x40\x64\x02", b"\x90\x48\x64\x05",
                   b"\x03", b"\x93\x43\x64\x01", b"\x0a", b"\xff\x2f\x00")
Y_ROWS = {0: [(144, 60, 100)], 1: [(145, 62, 100)], 2: [(146, 64, 100), (144, 72, 100)], 4: [(130, 64, 0)],
          5: [(128, 60, 0), (147, 67, 100)], 6: [(131, 67, 0)], 7: [(129, 62, 0), (128, 72, 0)]}
Y_STOP5 = [(128, 60, 0), (129, 62, 0), (128, 72, 0)]  # the three notes sounding at tick 5
# song Z (ST3_GR1.XMI, song 2): intervals 7F 7F 05 before a controller at 259; the end at 260
SONG_Z = xmi_bytes(b"\xc0\x01", b"\x7f\x7f\x05", b"\xb0\x07\x10", b"\x01", b"\xff\x2f\x00")
SONGS = {"ST1_GR1.XMI": SONG_X, "ST2_GR1.XMI": SONG_Y, "ST3_GR1.XMI": SONG_Z}


def events_of(song: int, by_tick: dict, through: int | None = None, run: int = 0) -> list[tuple]:
    """The event rows of a song's {tick: rows}, the ticks up to through."""
    return [(run, "event", song, t, *row) for t in sorted(by_tick) if through is None or t <= through
            for row in by_tick[t]]


class MusicEventsTests(Case):
    """ME rows: `events`, through compare_music on a music.tsv in --out and the songs in the installation."""

    def setUp(self) -> None:
        super().setUp()
        self.install = self.make_install(dict(TINY_INSTALL, **SONGS), self.tmp / "songs")
        self.sc = {"exe": "SJ", "steps": []}

    def events(self, *rows, data=None, replay=None) -> dict:
        self.out.mkdir(parents=True, exist_ok=True)
        (self.out / "music.tsv").write_bytes(data if data is not None else music_tsv(*rows))
        entries = ps.compare_music(self.sc, self.out, self.install, None, replay)
        self.assertEqual([(e["kind"], e["name"]) for e in entries], [("music", "events"), ("music", "places")])
        return entries[0]

    def assert_pass(self, e: dict, segments: int = 1) -> None:
        self.assertEqual(len(e["segments"]), segments)
        self.assertEqual((e["status"], [s["problem"] for s in e["segments"]]), ("pass", [None] * segments))

    def assert_fail(self, e: dict, *words: str) -> str:
        self.assertEqual(e["status"], "fail")
        problems = [s["problem"] for s in e["segments"] or [] if s["problem"]]
        self.assertEqual(len(problems), 1, e)
        for w in words:
            self.assertIn(w, problems[0])
        return problems[0]

    X = staticmethod(lambda **kw: [(0, "play", 0)] + events_of(0, X_ROWS, **kw))

    def test_end(self) -> None:
        """ME-1: rows as decoded with `end` at E pass; at E - 1 or E + 1 they fail."""
        e = self.events(*self.X(), (0, "end", 0, X_END))
        self.assert_pass(e)
        self.assertEqual(e["segments"][0], {"run": "SJ", "song": 0, "line": 2, "close": "end", "tick": X_END,
                                            "rows": 8, "status": "pass", "problem": None})
        self.assertEqual(ps.describe(e), "music events: pass (1 segments: 1 ended, 0 stopped, 0 cut; 8 event rows)")
        for tick in (X_END - 1, X_END + 1):
            with self.subTest(tick=tick):
                self.assert_fail(self.events(*self.X(), (0, "end", 0, tick)), f"end at tick {tick} (line 11)",
                                 "end tick 8")

    def test_note_offs(self) -> None:
        """ME-2: tick 3's Note Offs as a multiset, before the tick's events."""
        a, b = (128, 60, 0), (129, 64, 0)

        def with_offs(at3, at2=(), at4=()):
            rows = {**X_ROWS, 2: X_ROWS[2] + list(at2), 3: list(at3)}
            if at4:
                rows[4] = list(at4)
            return self.events((0, "play", 0), *events_of(0, rows), (0, "end", 0, X_END))
        self.assert_pass(with_offs([b, a, (144, 67, 70)]))
        for what, e in (("one missing", with_offs([b, (144, 67, 70)])),
                        ("one twice", with_offs([a, b, b, (144, 67, 70)])),
                        ("one after the Note On", with_offs([a, (144, 67, 70), b])),
                        ("A's at tick 2", with_offs([b, (144, 67, 70)], at2=[a])),
                        ("A's at tick 4", with_offs([b, (144, 67, 70)], at4=[a]))):
            with self.subTest(what):
                problem = self.assert_fail(e, "tick ")
                self.assertIn("Note Offs", problem)

    def test_events_in_order(self) -> None:
        """ME-3: each event row exactly, in the file's order; a meta is no row."""
        cases = {"program and controller swapped": {0: [(176, 7, 80), (144, 60, 100), (192, 5, 0)]},
                 "the program's data2 1": {0: [(192, 5, 1), (144, 60, 100), (176, 7, 80)]},
                 "the controller's value + 1": {0: [(192, 5, 0), (144, 60, 100), (176, 7, 81)]},
                 "a velocity - 1": {2: [(145, 64, 79)]},
                 "a row for the tempo meta": {3: X_ROWS[3] + [(255, 81, 3)]}}
        for what, change in cases.items():
            with self.subTest(what):
                e = self.events((0, "play", 0), *events_of(0, {**X_ROWS, **change}), (0, "end", 0, X_END))
                tick = next(iter(change))
                problem = self.assert_fail(e, f"tick {tick}: rows ")
                self.assertIn(", ".join(f"{s} {d1} {d2}" for s, d1, d2 in change[tick]), problem)

    def test_intervals(self) -> None:
        """ME-4: 7F 7F 05 add up to 259."""
        for tick, ok in ((259, True), (258, False), (260, False)):
            with self.subTest(tick=tick):
                e = self.events((0, "play", 2), (0, "event", 2, 0, 192, 1, 0), (0, "event", 2, tick, 176, 7, 16),
                                (0, "end", 2, 260))
                if ok:
                    self.assert_pass(e)
                else:
                    self.assert_fail(e, "tick ")

    def test_stop(self) -> None:
        """ME-5: a stop at T: every tick before T, then exactly the Note Offs of the notes sounding at T."""
        def stop(t, at_t, rows=Y_ROWS):
            return self.events((0, "play", 1), *events_of(1, rows, through=t - 1),
                               *[(0, "event", 1, t, *r) for r in at_t], (0, "stop", 1, t))
        e = stop(5, list(reversed(Y_STOP5)))
        self.assert_pass(e)
        self.assertEqual((e["segments"][0]["close"], e["segments"][0]["tick"]), ("stop", 5))
        for what, got in (("with the Note On at 5", stop(5, Y_STOP5 + [(147, 67, 100)])),
                          ("one Note Off missing", stop(5, Y_STOP5[:2])),
                          ("the ended note's again", stop(5, Y_STOP5 + [(130, 64, 0)])),
                          ("tick 4 missing", stop(5, Y_STOP5, rows={k: v for k, v in Y_ROWS.items() if k != 4}))):
            with self.subTest(what):
                self.assert_fail(got, "tick ")
        self.assert_pass(stop(0, []))
        self.assert_pass(stop(15, []))
        self.assert_fail(stop(16, []), "stop at tick 16", "end tick 15", "end row is missing")

    def test_cut(self) -> None:
        """ME-6: a segment the run's end or a run change cuts is complete through its last row's tick, before E."""
        e = self.events(*self.X(through=3))
        self.assert_pass(e)
        self.assertEqual((e["segments"][0]["close"], e["segments"][0]["tick"]), ("cut", 3))
        short = [(0, "play", 0)] + events_of(0, {0: X_ROWS[0][:2]})
        self.assert_fail(self.events(*short), "tick 0: rows 192 5 0, 144 60 100 (line 3)")
        e = self.events(*self.X(through=7))
        self.assert_pass(e)
        self.assertEqual(e["segments"][0]["tick"], X_END - 1)
        self.assert_fail(self.events(*self.X(), (0, "event", 0, X_END, 176, 1, 1)), f"rows at tick {X_END}",
                         "no end row")
        e = self.events((0, "play", 0))
        self.assert_pass(e)
        self.assertEqual((e["segments"][0]["close"], e["segments"][0]["tick"], e["segments"][0]["rows"]),
                         ("cut", None, 0))
        e = self.events(*self.X(through=2), (1, "play", 1), *events_of(1, Y_ROWS, through=1, run=1))
        self.assert_pass(e, 2)
        self.assertEqual([(s["run"], s["close"]) for s in e["segments"]], [("SJ", "cut"), ("run 1", "cut")])

    def test_segments(self) -> None:
        """ME-7: three segments in two runs; a wrong tick in the last fails it alone, named with its line."""
        rows = [*self.X(), (0, "end", 0, X_END), (0, "play", 1), *events_of(1, Y_ROWS, through=4),
                *[(0, "event", 1, 5, *r) for r in Y_STOP5], (0, "stop", 1, 5), (1, "play", 0),
                *events_of(0, X_ROWS, through=2, run=1)]
        replay = {"switches": [{"n": 1, "module": "SF3"}]}
        e = self.events(*rows, replay=replay)
        self.assert_pass(e, 3)
        self.assertEqual([(s["run"], s["song"], s["close"]) for s in e["segments"]],
                         [("SJ", 0, "end"), ("SJ", 1, "stop"), ("SF3", 0, "cut")])
        self.assertEqual(ps.describe(e), "music events: pass (3 segments: 1 ended, 1 stopped, 1 cut; 20 event rows)")
        bad = rows[:-1] + [(1, "event", 0, 1, *X_ROWS[2][0])]
        e = self.events(*bad, replay=replay)
        self.assert_fail(e, "tick 1")
        self.assertEqual([s["status"] for s in e["segments"]], ["pass", "pass", "fail"])
        line = rows.index((1, "play", 0)) + 2  # the run 1 play row's line
        self.assertEqual(e["segments"][2]["line"], line)
        self.assertTrue(ps.describe(e).startswith(
            f"music events: fail (1 of 3 segments differ)\n  SF3 song 0 (line {line}): tick 1: "), ps.describe(e))

    def test_structure(self) -> None:
        """ME-8: rows out of place fail with their line; effect rows inside a segment are not the segment's."""
        whole = [*self.X(), (0, "end", 0, X_END)]
        for what, rows, line in (
                ("an event after end", whole + [(0, "event", 0, X_END, 176, 1, 1)], 12),
                ("song 1's row in song 0's", self.X(through=2) + [(0, "event", 1, 3, 128, 60, 0)], 7),
                ("a tick going back", self.X(through=2) + [(0, "event", 0, 1, 176, 1, 1)], 7),
                ("a play inside", self.X(through=2) + [(0, "play", 1)], 7)):
            with self.subTest(what):
                e = self.events(*rows)
                self.assertEqual(e["status"], "fail")
                failed = [s for s in e["segments"] if s["status"] == "fail"]
                self.assertEqual(len(failed), 1, e)
                self.assertTrue(failed[0]["problem"].startswith(f"line {line}: "), failed[0]["problem"])
        rows = whole[:3] + [(0, "effect", 6)] + whole[3:7] + [(0, "effect", 28)] + whole[7:]
        self.assert_pass(self.events(*rows))

    def test_status(self) -> None:
        """ME-9: unavailable without music.tsv or a play row; malformed files fail; the song's file in the
        installation."""
        self.out.mkdir(parents=True, exist_ok=True)
        (self.out / "music.tsv").unlink(missing_ok=True)
        e = ps.compare_music(self.sc, self.out, self.install, None, None)[0]
        self.assertEqual((e["status"], e["reason"], e["segments"]), ("unavailable", "no music.tsv", None))
        self.assertEqual(ps.describe(e), "music events: unavailable (no music.tsv)")
        e = self.events()
        self.assertEqual((e["status"], e["reason"], e["segments"]), ("unavailable", "no song started", None))
        e = self.events((0, "effect", 6))
        self.assertEqual((e["status"], e["reason"]), ("unavailable", "no song started"))
        good = music_tsv((0, "play", 0), *events_of(0, {0: X_ROWS[0]}))  # a cut segment, complete
        self.assert_pass(self.events(data=good))
        for what, data, line in (
                ("not ASCII", good.replace(b"play", b"pl\xe9y"), 2), ("a CR", good.replace(b"\n", b"\r\n", 2), 1),
                ("no final LF", good[:-1], None), ("another header", good.replace(b"data2", b"value"), 1),
                ("six fields", good.replace(b"\t0\t192", b"\t192"), 3),
                ("run not digits", good.replace(b"\n0\tplay", b"\nx\tplay"), 2),
                ("run -1", good.replace(b"\n0\tevent", b"\n-1\tevent"), 3),
                ("a run going back", music_tsv((1, "play", 0), (0, "event", 0, 0, 192, 5, 0)), 3),
                ("an unknown kind", good.replace(b"play", b"song"), 2),
                ("a play with a tick", music_tsv((0, "play", 0, 3)), 2),
                ("an event without data2", music_tsv((0, "play", 0), (0, "event", 0, 0, 192, 5)), 3),
                ("an end without a tick", music_tsv((0, "play", 0), (0, "end", 0)), 3),
                ("a negative field", music_tsv((0, "play", 0), (0, "event", 0, 0, 192, -5, 0)), 3),
                ("a hex field", music_tsv((0, "play", 0), (0, "event", 0, 0, "0xC0", 5, 0)), 3),
                ("a spaced field", music_tsv((0, "play", " 0")), 2)):
            with self.subTest(what):
                e = self.events(data=data)
                self.assertEqual((e["status"], e["segments"]), ("fail", None))
                self.assertTrue(e["reason"].startswith("music.tsv is malformed: "), e["reason"])
                if line is not None:
                    self.assertTrue(e["reason"].startswith(f"music.tsv is malformed: line {line}: "), e["reason"])
                self.assertEqual(ps.describe(e), f"music events: fail ({e['reason']})")
        self.assertEqual(self.events(data=good[:-1])["reason"], "music.tsv is malformed: no LF after the last line")
        self.assert_fail(self.events((0, "play", 3)), "ST4_GR1.XMI is not in the installation")
        write(self.install / "ST4_GR1.XMI", SONG_X[:-3])  # the chunks cut short
        self.assert_fail(self.events((0, "play", 3)), "xmi.py refuses ST4_GR1.XMI: ")
        (self.install / "ST1_GR1.XMI").rename(self.install / "st1_gr1.xmi")
        self.assert_pass(self.events(*self.X(), (0, "end", 0, X_END)))
        (self.install / "st1_gr1.xmi").unlink()
        write(self.install / "ART" / "ST1_GR1.XMI", SONG_X)  # not at the top level
        self.assert_fail(self.events(*self.X(), (0, "end", 0, X_END)), "ST1_GR1.XMI is not in the installation")

    def test_no_orig_run(self) -> None:
        """ME-10: --no-orig with events passing and nothing else available: places unavailable, the run passes."""
        self.fake(exit=0, files={"replay.json": replay_json(end="quit", exit_code=0, fatal=False),
                                 "music.tsv": music_tsv(*self.X(), (0, "end", 0, X_END))})
        code, out, err = self.drive(self.scenario("exe SJ\nquit\n"), "--no-orig")
        self.assertEqual(code, 0, err)
        music = [c for c in self.compare()["comparisons"] if c["kind"] == "music"]
        self.assertEqual([(c["name"], c["status"], c["reason"]) for c in music],
                         [("events", "pass", None), ("places", "unavailable", "no original run")])
        self.assertEqual(self.compare()["counts"], {"pass": 1, "fail": 0, "unavailable": 2})
        self.assertIn("music events: pass (1 segments: 1 ended, 0 stopped, 0 cut; 8 event rows)\n"
                      "music places: unavailable (no original run)\n", out)

    def test_no_frames_run(self) -> None:
        """ME-11: events failing alone with a recording starts no frames run."""
        text = "exe SJ\nquit\n"
        fake_orig(self.orig, text, [], 0, int21={"opens": ["st1_gr1.xmi"]})
        self.fake(exit=0, files={"replay.json": replay_json(end="quit", exit_code=0, fatal=False),
                                 "music.tsv": music_tsv(*self.X(), (0, "end", 0, X_END - 1))})
        code, _, err = self.drive(self.scenario(text))
        self.assertEqual(code, 1, err)
        music = {c["name"]: c["status"] for c in self.compare()["comparisons"] if c["kind"] == "music"}
        self.assertEqual(music, {"events": "fail", "places": "pass"})
        self.assertEqual((len(self.calls()), self.compare()["frames"]), (1, None))


def rows_of(*runs) -> list[tuple]:
    """music.tsv rows of runs of starts: `s<n>` a song's play, `<n>` an effect."""
    return [(i, "play", int(x[1:])) if str(x).startswith("s") else (i, "effect", int(x))
            for i, starts in enumerate(runs) for x in starts]


def opens_of(*runs) -> list[str]:
    """int21.opens of runs of starts (`s<n>` song n, `<n>` sound n), each later run after an EXEC of SF3."""
    out = ["C:\\SPELLJAM\\SJ.EXE", "sound.cfg"]
    for i, starts in enumerate(runs):
        if i:
            out.append("EXEC C:\\SPELLJAM\\SF3.EXE 3")
        out += [f"st{int(x[1:]) + 1}_gr1.xmi" if str(x).startswith("s") else f"{x}.VOC" for x in starts]
    return out


class MusicPlacesTests(Case):
    """PL rows: `places`, through compare_music with an OrigRun's opens."""

    def places(self, opens, rows, replay=None, exe="SJ", data=None) -> dict:
        self.out.mkdir(parents=True, exist_ok=True)
        if data is not None or rows is not None:
            (self.out / "music.tsv").write_bytes(data if data is not None else music_tsv(*rows))
        else:
            (self.out / "music.tsv").unlink(missing_ok=True)
        orig = ps.OrigRun(self.tmp, [], 0, None if opens is None else 0, opens)
        return ps.compare_music({"exe": exe, "steps": []}, self.out, self.install, orig, replay)[1]

    def test_one_run(self) -> None:
        """PL-1: only the songs and sounds count."""
        e = self.places(["sound.cfg", "st4_gr1.xmi", "stdpatch.ad", "10.VOC", "art\\x.msh", "28.voc"],
                        [(0, "play", 3), (0, "effect", 10), (0, "effect", 28)])
        self.assertEqual((e["status"], e["reason"], e["notes"]), ("pass", None, []))
        self.assertEqual(e["runs"], [{"run": "SJ", "status": "pass", "orig": ["song 3", "sound 10", "sound 28"],
                                      "port": ["song 3", "sound 10", "sound 28"], "missing": [], "extra": [],
                                      "differences": [], "repeats": {"orig": {}, "port": {}}}])
        self.assertEqual(ps.describe(e), "music places: pass (1 runs, 3 starts)")

    def test_names(self) -> None:
        """PL-2: base names whatever the case and folder; full matches only; CREATE is no read."""
        self.assertEqual(ps.orig_starts(["C:\\SPELLJAM\\ST4_GR1.XMI", "art/10.voc", "10PC.VOC", "st4_gr0.xmi",
                                         "st4_gr3.xmi", "CREATE 6.voc", "x10.voc", "st4_gr1.xmi.bak", "ST12_GR1.XMI"]),
                         [[("song", 3), ("sound", 10), ("song", 11)]])

    def test_runs(self) -> None:
        """PL-3: runs by index, named from the port's switches."""
        opens = ["st4_gr1.xmi", "10.voc", "EXEC C:\\SPELLJAM\\SF3.EXE 3", "st2_gr1.xmi"]
        replay = {"switches": [{"n": 1, "module": "SF3"}]}
        e = self.places(opens, rows_of(["s3", 10], ["s1"]), replay, exe="OTC")
        self.assertEqual((e["status"], [(r["run"], r["status"]) for r in e["runs"]]),
                         ("pass", [("OTC", "pass"), ("SF3", "pass")]))
        e = self.places(opens, rows_of(["s3", 10, "s1"], []), replay, exe="OTC")
        self.assertEqual([(r["run"], r["missing"], r["extra"]) for r in e["runs"]],
                         [("OTC", [], ["song 1"]), ("SF3", ["song 1"], [])])
        self.assertEqual(e["status"], "fail")

    def test_run_counts(self) -> None:
        """PL-4: a run one side lacks is all missing or all extra, named from the exec or the switch."""
        e = self.places(opens_of([28], [31, "s1"]), rows_of([28]), {"switches": []})
        self.assertEqual([(r["run"], r["missing"], r["extra"]) for r in e["runs"]],
                         [("SJ", [], []), ("SF3", ["sound 31", "song 1"], [])])
        e = self.places(opens_of([28]), rows_of([28], [6]), {"switches": [{"n": 1, "module": "OTC"}]})
        self.assertEqual([(r["run"], r["missing"], r["extra"]) for r in e["runs"]],
                         [("SJ", [], []), ("OTC", [], ["sound 6"])])
        e = self.places(opens_of([28]), rows_of([28], [6]), None)  # no replay.json: music.tsv's runs
        self.assertEqual([(r["run"], r["extra"]) for r in e["runs"]], [("SJ", []), ("run 1", ["sound 6"])])

    def test_repeats(self) -> None:
        """PL-5: a song's repeated starts dropped and noted; a song after another is no repeat."""
        e = self.places(opens_of(["s4", "s4", 6, "s4"]), rows_of(["s4", 6]))
        self.assertEqual((e["status"], e["notes"]), ("pass", ["SJ: song 4 restarted 0 times, the original 2"]))
        self.assertEqual(e["runs"][0]["repeats"], {"orig": {"4": 2}, "port": {}})
        self.assertEqual(ps.describe(e), "music places: pass (1 runs, 2 starts; note: SJ: song 4 restarted 0 times, "
                                         "the original 2)")
        e = self.places(opens_of(["s4", "s4", 6]), rows_of(["s4", 6, "s4"]))
        self.assertEqual((e["status"], e["notes"]), ("pass", []))
        e = self.places(opens_of(["s4", "s1", "s4"]), rows_of(["s4", "s1", "s4"]))
        self.assertEqual((e["status"], e["runs"][0]["port"]), ("pass", ["song 4", "song 1", "song 4 #2"]))

    def test_counts(self) -> None:
        """PL-6: a start's count is its name's."""
        e = self.places(opens_of([28, 28]), rows_of([28, 28, 28]))
        self.assertEqual((e["status"], e["runs"][0]["extra"], e["runs"][0]["missing"]), ("fail", ["sound 28 #3"], []))
        self.assertEqual(ps.describe(e), "music places: fail (0 missing, 1 extra, 0 order differences in 1 of 1 runs)\n"
                                         "  SJ extra sound 28 #3: not settled")
        e = self.places(opens_of([28, 31]), rows_of([28]))
        self.assertEqual((e["status"], e["runs"][0]["missing"]), ("fail", ["sound 31"]))
        self.assertEqual(ps.describe(e), "music places: fail (1 missing, 0 extra, 0 order differences in 1 of 1 runs)\n"
                                         "  SJ missing sound 31: not settled")

    def test_order(self) -> None:
        """PL-7: a moved start is one order difference, as order_differences gives it."""
        e = self.places(opens_of([10, 28, 33]), rows_of([10, 33, 28]))
        self.assertEqual((e["status"], e["runs"][0]["differences"]),
                         ("fail", [{"position": 2, "orig": "sound 28", "port": "sound 33", "name": "sound 28",
                                    "n": None}]))
        self.assertEqual(ps.describe(e), "music places: fail (0 missing, 0 extra, 1 order differences in 1 of 1 runs)\n"
                                         "  SJ order 2 sound 28: not settled")

    def test_last_run(self) -> None:
        """PL-8: a difference in the last of three runs fails that run and the entry."""
        replay = {"switches": [{"n": 1, "module": "SF3"}, {"n": 2, "module": "OTC"}]}
        e = self.places(opens_of(["s0"], ["s1", 6], [10, 28]), rows_of(["s0"], ["s1", 6], [10]), replay)
        self.assertEqual([(r["run"], r["status"]) for r in e["runs"]], [("SJ", "pass"), ("SF3", "pass"),
                                                                       ("OTC", "fail")])
        self.assertEqual(e["status"], "fail")
        self.assertIn("in 1 of 3 runs)\n  OTC missing sound 28: not settled", ps.describe(e))

    def test_status(self) -> None:
        """PL-9: unavailable without a recording, its list or music.tsv; malformed fails."""
        self.out.mkdir(parents=True, exist_ok=True)
        (self.out / "music.tsv").write_bytes(music_tsv((0, "effect", 6)))
        e = ps.compare_music({"exe": "SJ", "steps": []}, self.out, self.install, None, None)[1]
        self.assertEqual((e["status"], e["reason"], e["runs"]), ("unavailable", "no original run", None))
        e = self.places(None, [(0, "effect", 6)])
        self.assertEqual((e["status"], e["reason"]), ("unavailable", "the recording lists no file opens"))
        e = self.places(["6.voc"], None)
        self.assertEqual((e["status"], e["reason"]), ("unavailable", "no music.tsv"))
        self.assertEqual(ps.describe(e), "music places: unavailable (no music.tsv)")
        e = self.places(["6.voc"], None, data=b"run\tkind\n")
        self.assertEqual((e["status"], e["runs"]), ("fail", None))
        self.assertEqual(ps.describe(e), "music places: fail (music.tsv is malformed: line 1: header 'run\\tkind')")
        e = self.places([], [])
        self.assertEqual((e["status"], ps.describe(e)), ("pass", "music places: pass (1 runs, 0 starts)"))

    def test_lines(self) -> None:
        """PL-10: the items of two runs, a note among them."""
        e = self.places(opens_of([10, 28, 33], ["s4", "s4", 31]), rows_of([10, 33, 28, 28], ["s4"]),
                        {"switches": [{"n": 1, "module": "SF3"}]})
        self.assertEqual(ps.describe(e), "music places: fail (1 missing, 1 extra, 1 order differences in 2 of 2 runs; "
                                         "note: SF3: song 4 restarted 0 times, the original 1)\n"
                                         "  SJ extra sound 28 #2: not settled\n"
                                         "  SJ order 2 sound 28: not settled\n"
                                         "  SF3 missing sound 31: not settled")


class MusicFramesTests(Case):
    """PF rows: a failing `places` settled by the frames runs (CP_378 D-10); every run has functions.tsv."""
    SWITCH_TEXT = "exe SJ\nrun 1s\nuntil-exe SF3 max 2s step 0.5s\nquit\n"

    def pf_run(self, opens, main, frames=None, text="exe SJ\nquit\n", switches=(), by_frames=None,
               recorded=None) -> tuple[dict, str, int]:
        """(the places entry, stdout, the exit code): main and frames[n] are runs of starts (rows_of) or music.tsv's
        bytes (None: no file); a frames run not given repeats the main run's; by_frames[n] adds to its plan."""
        shutil.rmtree(self.orig, ignore_errors=True)
        fake_orig(self.orig, text, recorded.untils if recorded else [], recorded.tick_count if recorded else 0,
                  int21={"opens": opens})
        rj = replay_json(end="quit", exit_code=0, fatal=False, switches=switches)

        def files(starts) -> dict:
            out = {"replay.json": rj, "functions.tsv": functions_tsv((0, "SJ", "fa"), (len(switches), "SF3", "ga"))
                   if switches else sj_rows("fa")}
            if starts is not None:
                out["music.tsv"] = starts if isinstance(starts, bytes) else music_tsv(*rows_of(*starts))
            return out
        frames = frames or {}
        self.fake(exit=0, files=files(main), by_frames={
            n: dict({"files": files(frames.get(n, main))}, **(by_frames or {}).get(n, {})) for n in ps.FRAME_TIMES})
        code, out, err = self.drive(self.scenario(text))
        self.assertIn(code, (0, 1), err)
        places = [c for c in self.compare()["comparisons"] if c["kind"] == "music" and c["name"] == "places"]
        self.assertEqual(len(places), 1)
        return places[0], out, code

    def test_missing(self) -> None:
        """PF-1: a missing start in frames run 13 only settles (n 13); in none it fails."""
        e, _, code = self.pf_run(opens_of([28, 31]), [[28]], {13: [[28, 31]]})
        self.assertEqual((e["status"], e["frames"], code),
                         ("pass", {"missing": [{"run": "SJ", "name": "sound 31", "n": 13}], "extra": []}, 0))
        e, out, code = self.pf_run(opens_of([28, 31]), [[28]])
        self.assertEqual((e["status"], e["reason"], code),
                         ("fail", "frame-count: no frames run settles SJ missing sound 31", 1))
        self.assertIn("music places: fail (1 missing, 0 extra, 0 order differences in 1 of 1 runs; frame-count: no "
                      "frames run settles SJ missing sound 31)\n  SJ missing sound 31: not settled\n", out)

    def test_extra(self) -> None:
        """PF-2: an extra start absent from frames run 5 settles (n 5); present in all it fails."""
        e, _, _ = self.pf_run(opens_of([28, 28]), [[28, 28, 28]], {5: [[28, 28]]})
        self.assertEqual((e["status"], e["frames"]["extra"]), ("pass", [{"run": "SJ", "name": "sound 28 #3", "n": 5}]))
        e, _, _ = self.pf_run(opens_of([28, 28]), [[28, 28, 28]])
        self.assertEqual((e["status"], e["reason"]), ("fail", "frame-count: no frames run settles SJ extra sound 28 #3"))

    def test_order(self) -> None:
        """PF-3: a frames run with 28 back before 33 settles the order difference; the main run's order does not."""
        e, out, _ = self.pf_run(opens_of([10, 28, 33]), [[10, 33, 28]], {2: [[10, 28, 33]]})
        self.assertEqual((e["status"], [d["n"] for d in e["runs"][0]["differences"]]), ("pass", [2]))
        self.assertIn("music places: pass (frame-count-only: 0 missing, 0 extra, 1 order differences; each settled by a "
                      "frames run)\n  SJ order 2 sound 28: frames run 2\n", out)
        e, _, _ = self.pf_run(opens_of([10, 28, 33]), [[10, 33, 28]])
        self.assertEqual((e["status"], e["reason"]),
                         ("fail", "frame-count: no frames run settles SJ the order of sound 28 at 2"))

    def test_evidence(self) -> None:
        """PF-4: a frames run's music.tsv missing or malformed, a run off the path or with another end is no
        evidence; a start in run 0 settles nothing in run 1."""
        def plan(replay, functions):
            return {n: {"files": {"replay.json": replay, "functions.tsv": functions,
                                  "music.tsv": music_tsv(*rows_of([28, 31]))}} for n in ps.FRAME_TIMES}
        quit_json = replay_json(end="quit", exit_code=0, fatal=False)
        for what, frames, by_frames, why in (
                ("missing", {2: None, 5: None, 13: None}, None, "music.tsv is missing"),
                ("malformed", {2: b"run\n", 5: b"run\n", 13: b"run\n"}, None, "music.tsv is malformed: line 1: header"),
                ("off the path", None, plan(quit_json, sj_rows("fb")), "left the main run's path: SJ never ran fa"),
                ("another end", None, plan(replay_json(end="end", exit_code=0, fatal=False), sj_rows("fa")),
                 "end end against quit")):
            with self.subTest(what):
                e, _, _ = self.pf_run(opens_of([28, 31]), [[28]], frames, by_frames=by_frames)
                self.assertEqual(e["status"], "fail")
                self.assertTrue(e["reason"].startswith(f"frame-count: no frames run is evidence (2: {why}"), e["reason"])
                self.assertEqual(e["reason"].count(why), 3, e["reason"])
                self.assertEqual(e["frames"]["missing"], [{"run": "SJ", "name": "sound 31", "n": None}])
        # the control: the same frames runs on the path, with the main run's end, settle it
        e, _, _ = self.pf_run(opens_of([28, 31]), [[28]], by_frames=plan(quit_json, sj_rows("fa")))
        self.assertEqual(e["status"], "pass")
        model = self.model(self.SWITCH_TEXT, [1])
        tick = model.untils[0]["tick"]
        switches = [{"n": 1, "module": "SF3", "tick": tick, "sync": tick}]
        e, _, _ = self.pf_run(opens_of([28], [31]), [[28], []], {n: [[28, 31], []] for n in ps.FRAME_TIMES},
                              text=self.SWITCH_TEXT, switches=switches, recorded=model)
        self.assertEqual([(r["run"], r["status"]) for r in e["runs"]], [("SJ", "pass"), ("SF3", "fail")])
        self.assertEqual((e["status"], e["reason"]), ("fail", "frame-count: no frames run settles SF3 missing sound 31"))
        e, _, _ = self.pf_run(opens_of([28], [31]), [[28], []], {5: [[28], [31]]}, text=self.SWITCH_TEXT,
                              switches=switches, recorded=model)
        self.assertEqual((e["status"], e["frames"]["missing"]), ("pass", [{"run": "SF3", "name": "sound 31", "n": 5}]))

    def test_port_calls(self) -> None:
        """PF-5: the frames runs start only for a failing places entry."""
        for what, opens, main, calls in (("passing", opens_of([28]), [[28]], 1),
                                         ("unavailable", opens_of([28]), None, 1),
                                         ("failing", opens_of([28, 31]), [[28]], 4)):
            with self.subTest(what):
                e, _, _ = self.pf_run(opens, main)
                self.assertEqual(e["status"], what[:4] if what != "unavailable" else what)
                self.assertEqual(len(self.calls()), calls)
                self.assertEqual(self.compare()["frames"] is None, calls == 1)

    def test_report(self) -> None:
        """PF-6: the frame-count line with its items, `frames`, and the suite's cell."""
        self.install = self.make_install(dict(TINY_INSTALL, **SONGS), self.tmp / "songs")
        e, out, code = self.pf_run(opens_of(["s0", 10, 28, 33, 31]), [["s0", 10, 33, 28, 28]],
                                   {2: [["s0", 10, 28, 33]], 5: [["s0", 10, 28, 33, 28, 31]]},
                                   by_frames={13: {"files": {"replay.json": replay_json(end="end", exit_code=0,
                                                                                        fatal=False),
                                                             "functions.tsv": sj_rows("fa")}}})
        self.assertEqual(code, 0)
        self.assertEqual(e["frames"], {"missing": [{"run": "SJ", "name": "sound 31", "n": 5}],
                                       "extra": [{"run": "SJ", "name": "sound 28 #2", "n": 2}]})
        self.assertIn("music events: pass (1 segments: 0 ended, 0 stopped, 1 cut; 0 event rows)\n"
                      "music places: pass (frame-count-only: 1 missing, 1 extra, 1 order differences; each settled by a "
                      "frames run; no evidence: 13: end end against quit)\n"
                      "  SJ missing sound 31: frames run 5\n  SJ extra sound 28 #2: frames run 2\n"
                      "  SJ order 3 sound 28: frames run 2\n", out)
        self.assertEqual(ps.suite_cells(self.compare())["music"], "pass (frame-count)")


class MusicCellTests(unittest.TestCase):
    """MC-1 (CP_378 D-12): the suite's music cell."""

    def test_cells(self) -> None:
        def music(name, status, **extra):
            return dict({"kind": "music", "name": name, "status": status}, **extra)
        for entries, want in (([music("events", "pass"), music("places", "pass")], "pass"),
                              ([music("events", "pass"), music("places", "unavailable")], "unavailable"),
                              ([music("events", "fail"), music("places", "pass")], "fail"),
                              ([music("events", "unavailable"), music("places", "fail")], "fail"),
                              ([music("events", "pass"), music("places", "pass", frames={})], "pass (frame-count)"),
                              ([music("events", "fail"), music("places", "fail", frames={})], "fail"),
                              ([], "-")):
            with self.subTest(want=want):
                cells = ps.suite_cells({"comparisons": entries, "install": {"status": "pass"}})
                self.assertEqual(cells["music"], want)
        self.assertEqual(ps.SUITE_COLUMNS[4:7], ("functions", "music", "exit"))



def png_pixel(png: bytes, x: int, y: int) -> tuple[int, int, int]:
    from PIL import Image  # noqa: PLC0415
    with Image.open(io.BytesIO(png)) as img:
        return img.convert("RGB").getpixel((x, y))


def png_of_raw(idx: bytes, pal: bytes) -> bytes:
    """render_mode13's RGB bytes of a frame."""
    from PIL import Image  # noqa: PLC0415
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "f.png")
        assert ctl.render_mode13(idx, pal, path)
        with Image.open(path) as img:
            return img.convert("RGB").tobytes()


if __name__ == "__main__":
    unittest.main()
