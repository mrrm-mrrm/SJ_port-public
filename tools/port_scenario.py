# [DR-1.0.1 #47] [DR-1.0.1 #61] [DR-1.0.1 #114] [DR-1.0.1 #202] [DR-1.0.1 #289] [DR-1.0.1 #378]
"""Replay an SJ_decomp scenario through the port's replay mode and compare it with the original.

TA-1.0.1.1 §4.10 (clarified and amended by CP_47 S0), AD-13, AD-14, AD-15; TA-1.0.1.2 §4.6, AD-15 (#61):
  1. parse the scenario with SJ_decomp's dosbox_trace (imported in process, bytecode writing off);
  2. schedule it as Tracer steps a --fast run, the untils from the original's --fast run (<orig>/meta.json)
     or provisional (each at its max); 3. GD:PD-8's cut with `copyprot`; write <out>/replay.txt;
  4. prepare the fixtures (sandbox_prepare into <out>/prepared) and split them into the stores
     <out>/sandbox/save, current and handoff (TA-1.0.1 §4.3 rules 2-4, TEMP.CRW and a bare DEFAULT
     being rule 2's); [#195] sandbox/save also holds an empty folder, under its upper-cased name, for
     each folder directly in --install (TA-1.0.1.7 §4.8, AD-11);
  5. clear an earlier run's outputs, run `<port> --replay <out>/replay.txt --install <install>
     --data <out>/sandbox --out <out>` (stdout.txt, stderr.txt; killed after --timeout);
  6. lay the stores out under the original's names (before/, after/, each collect-now, meta.json);
  7. compare: the shots pixel by pixel with the original's, savediff.py's <name>.expect, functions.tsv
     against trace_map.py's traced run (game-layer names, minus --except), and an `exit N` scenario's own
     quit; compare.json and one stdout line per comparison.
  8. [#61] GD:AC-4: every file under --install is recorded (size, SHA-256) right before the port runs and
     compared after it, whatever it did; compare.json's top-level `install` entry and one stdout line. A
     failed entry fails the result, and the entry never counts as an available comparison.
  9. [#114] TA-1.0.1.4 §8's timing-only rule (CP_114 D-1-D-7): a shot that fails on pixels alone is
     checked in one more port run of the same script, <out>/timing/, with a shot at every tick of its
     window (back to the last key line before it, or the start); it passes when the picture k ticks
     earlier, 0 < k <= the window, equals the original's exactly, and its picture at its own tick is
     this run's (else "not reproducible"). The installation is compared again after that run.
 10. [#202] TA-1.0.1.1 §4.10 Start-up waits (CP_202 D-1-D-3): a module's start-up until (STARTUP_WAITS) that the
     original's run met after some chunks writes `wait <n> <function> <t>` in its step, t its last unmet tick
     less the margin, raised to the last line kept before it and to 0; one per module run.
 11. [#202] U§4.11's frame-count rule (CP_202 D-4-D-9): when a shot, the savediff entry or a functions entry
     still fails, three frames runs <out>/frames/<n>/ (the script with `frames <n>` after `clock`, n 2, 5, 13)
     are the evidence: a shot passes when its differences from the original, at t or k ticks earlier, lie in
     the rectangles (presents.tsv) where an evidential frames run's picture differs from the main run's; a
     save-diff problem when a frames run changes its field or file; a functions item when a frames run
     settles it. compare.json's `frames`; the installation is compared again after them.
 12. [#289] TA-1.0.1.1 §4.10 as amended for #289, AD-20 (CP_289): the functions comparison lists every order
     difference (`differences`), each settled on its own, and is one unavailable entry against a mixed traced
     run or one whose meta.json is faulty; a frames run is evidence only where it ran every function the main run
     ran, through the module run in question (compare.json's frames[].path); an entry that still fails becomes
     unavailable (`waits`) from the module run on in which the recording's untils and the traced run's first
     disagree.
 13. [#378] TA-1.0.1.12 §4.9, AD-13 (CP_378): two entries of kind `music`, after the functions entries. `events`
     checks each song segment of the port's music.tsv (play to stop, end or the run's last row) tick by tick against
     the song's file in --install as SJ_decomp's xmi.py decodes it (the Note Offs of a tick as a multiset, then its
     events in file order); `places` compares, per program run, the recording's opens of st<n>_gr1.xmi and <n>.voc
     (meta.json's int21.opens cut at each EXEC) with the port's play and effect rows, a song's repeated starts
     dropped and noted, each start named with its count; a failing `places` starts the frames runs, which settle
     each missing, extra or moved start on its own. The suite's `music` column is the worse of the two.

--suite [NAME ...] (#114, CP_114 D-8-D-10) replays every scenario of SJ_port's and SJ_decomp's
tools/scenarios/ (a port-side file hiding SJ_decomp's of the same name) that has a recorded --fast run
the --orig rules accept (tmp/oracle/<name>/orig, then <SJ_decomp>/traces/*/<name>), each as one run
with its defaults, --no-orig and SJ_port's tools/scenarios/<name>.except, and never starts DOSBox-X;
it prints one table and writes <out>/summary.json and summary.md (default --out tmp/oracle/suite).

Usage:
    python -B tools/port_scenario.py <scenario.txt> [--out DIR] [--orig DIR] [--no-orig] [--traced DIR]
        [--port EXE] [--install DIR] [--except FILE] [--no-run] [--timeout S]
    python -B tools/port_scenario.py --suite [NAME ...] [--out DIR] [--port EXE] [--install DIR] [--timeout S]

Defaults: --out tmp/oracle/<name>/port, --orig tmp/oracle/<name>/orig, --traced
<SJ_decomp>/traces/p701/<name>, --port build/msvc-debug/bin/sjport.exe, --install
<SJ_decomp>/work/game/SPELLJAM, --timeout 600. An existing <orig>/meta.json is used; without it, unless
--no-orig or --no-run, the original is first run into <orig> by SJ_decomp's runner, which opens
DOSBox-X's window (an agent passes --orig with a recorded run, or --no-orig). --no-run runs neither
program: replay.txt, prepared/ and sandbox/ only.

Exit codes: 0 when replay.json is present, at least one comparison is available and none fails, and
the installation is unchanged; 1 otherwise; 2 for a setup error (one line on stderr). A failed timing
run is no setup error: its shots fail; [#202] a failed frames run is no evidence, never a setup error.
--suite: 0 when at least one scenario ran and each that ran passed (and each named one had a recording); 1 otherwise; 2 for a setup error. Needs Python 3.12 with
Pillow and numpy (SJ_decomp's tools import them), so it runs with -B rather than -I.
"""
from __future__ import annotations

import argparse
import collections
import csv
import dataclasses
import datetime
import fnmatch
import io
import json
import math
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import types
from collections.abc import Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
SJ_DECOMP = REPO.parent / "SJ_decomp"

MAX_TICK = 0xFFFFFFFF
MAGIC = "6384548"
NAME = re.compile(r"[A-Za-z0-9_.-]{1,64}")
# [DR-1.0.1 #114] CP_114 D-7: `timing`, the timing run's folder; [DR-1.0.1 #202] CP_202 D-4: `frames`, the frames runs'
RESERVED = frozenset({"before", "after", "shots", "collect", "prepared", "sandbox", "views", "replay.txt",
                      "replay.json", "stdout.txt", "stderr.txt", "meta.json", "compare.json", "timing", "frames"})
CLEARED_FILES = ("replay.txt", "replay.json", "stdout.txt", "stderr.txt", "meta.json", "compare.json")
CLEARED_DIRS = ("shots", "collect", "prepared", "sandbox", "views", "before", "after", "timing", "frames")
# [DR-1.0.1 #202] TA-1.0.1.1 §4.10 Start-up waits (CP_202 D-1): parse_until's (exe, seg, off, size, op, value) of a
# module's start-up until -> (the function whose entry takes the wait, the margin in ticks)
# [DR-1.0.1 #226] SF3's margin 3: load_game's combat branch presents once more (TA-1.0.1.8 AD-16; TA-1.0.1.1 §4.10)
STARTUP_WAITS = {("SF3", "DGROUP", 0x6648, 2, "==", 0): ("game_run", 3)}
FRAME_TIMES = (2, 5, 13)  # [DR-1.0.1 #202] U§4.11's frame times, the frames runs' `frames <n>` (CP_202 D-4)
PRESENTS_HEADER = "run\tkind\tx\ty\tw\th\tname"  # [DR-1.0.1 #202] TA-1.0.1.1 §4.7's presents.tsv
# TA-1.0.1 §4.3 rule 2 (the current-game set) and rule 3 (the hand-off set); the shops' bases from
# SJ_decomp docs/formats/LOCATIONS.md
# [DR-1.0.1 #61] TEMP.CRW is rule 2's too (TA-1.0.1.2 §6; CP_61 D-8)
CURRENT_NAMES = frozenset({"DEFAULT.PTY", "DEFAULT.CRW", "DEFAULT.PIM", "CREW.PIM", "DEFAULT.CRG", "OP.CRG",
                           "OPCREW.CRW", "TEMP.CRW", "PORT10.ROL", "PORT20.ROL", "PORT21.ROL", "PORT30.ROL",
                           "PORT60.ROL", "PORT70.ROL", "CAPLOG.LOG", "PREFS.DAT"})
# [DR-1.0.1 #184] TEMP.SJP has left rule 3, a bare name of the save folder (TA-1.0.1.7 §4.2, §4.8; CP_184 D-5)
HANDOFF_NAMES = frozenset({"TEMP.GSF", "TEMP.PTY", "TEMP.SFI", "BOARD.CRW", "TTEMP.CRW", "CAPLOG.TMP"})
SHOP_INV = re.compile(r"(?:ART/)?((?:STR|DRY|WRH)[0-9]+\.INV)")
TEMP_SF = re.compile(r"TEMP[0-9]+\.SF")
SAVE_KINDS = ("GSF", "PTY", "SFI")
FUNCTIONS_HEADER = "run\tmodule\tfunction\tcalls\tfirst"
TRACE_MAP_FIELDS = ("exe", "run", "key", "name", "calls", "executions", "csips", "first")
STATUSES = ("pass", "fail", "unavailable")

_decomp: types.SimpleNamespace | None = None


class SetupError(Exception):
    """The run cannot be set up; main() prints one line on stderr and exits 2."""


# -- SJ_decomp's tools (AD-15) -------------------------------------------------------------------
def load_decomp() -> types.SimpleNamespace:
    """dosbox_trace, dosbox_ctl, run_game and savediff from <SJ_DECOMP>/tools, [#378] and fmt/xmi.py (CP_378 S1),
    imported with bytecode writing off so nothing appears in SJ_decomp."""
    global _decomp
    if _decomp is not None:
        return _decomp
    tools = SJ_DECOMP / "tools"
    if not (tools / "dosbox_trace.py").is_file():
        raise SetupError(f"SJ_decomp's tools not found: {tools}")
    sys.dont_write_bytecode = True
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    try:
        import dosbox_ctl  # noqa: PLC0415 - SJ_decomp's tools are found at run time
        import dosbox_trace  # noqa: PLC0415
        import run_game  # noqa: PLC0415
        import savediff  # noqa: PLC0415
        from fmt import xmi  # noqa: PLC0415 - [DR-1.0.1 #378] the songs' decoder (TA-1.0.1.12 §4.9)
    except Exception as exc:  # noqa: BLE001 - any failure there is a setup error
        raise SetupError(f"cannot import SJ_decomp's tools from {tools}: {type(exc).__name__}: {exc}") from exc
    _decomp = types.SimpleNamespace(dt=dosbox_trace, ctl=dosbox_ctl, rg=run_game, sd=savediff, xmi=xmi)  # [#378]
    return _decomp


def _child_env() -> dict[str, str]:
    env = dict(os.environ)
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    env["PYTHONIOENCODING"] = "utf-8"
    return env


def run_original(scenario: pathlib.Path, orig: pathlib.Path) -> int:
    """Seam: the original's --fast run into orig through SJ_decomp's runner (DOSBox-X opens a window)."""
    cmd = [sys.executable, "-B", "tools/dosbox_trace.py", "--fast", str(scenario), "--out", str(orig)]
    return subprocess.run(cmd, cwd=SJ_DECOMP, env=_child_env(), check=False).returncode


def trace_map_functions(traced: pathlib.Path) -> list[dict[str, str]]:
    """Seam: `trace_map.py functions <traced>`'s rows (exe, run, key, name, calls, executions, csips, first)."""
    cmd = [sys.executable, "-B", "tools/trace_map.py", "functions", str(traced)]
    proc = subprocess.run(cmd, cwd=SJ_DECOMP, env=_child_env(), capture_output=True, check=False)
    if proc.returncode != 0:
        tail = proc.stderr.decode("utf-8", "replace").strip().splitlines()
        raise RuntimeError("trace_map.py functions exited %d: %s" % (proc.returncode, tail[-1] if tail else ""))
    reader = csv.DictReader(io.StringIO(proc.stdout.decode("utf-8", "replace")), delimiter="\t")
    if tuple(reader.fieldnames or ()) != TRACE_MAP_FIELDS:
        raise RuntimeError(f"trace_map.py functions printed the header {reader.fieldnames}")
    return list(reader)


def port_command(port: pathlib.Path) -> list[str]:
    """Seam: the command that starts the port (the tests put a fake in front)."""
    return [str(port)]


# -- paths ---------------------------------------------------------------------------------------
def _abs(path: str | os.PathLike[str]) -> pathlib.Path:
    return pathlib.Path(os.path.abspath(path))


def inside(path: pathlib.Path, parent: pathlib.Path) -> bool:
    """True when path is parent or lies inside it (path logic only, case ignored as on Windows)."""
    p, q = os.path.normcase(os.path.abspath(path)), os.path.normcase(os.path.abspath(parent))
    return p == q or p.startswith(q.rstrip("\\/") + os.sep)


def check_paths(original: pathlib.Path, install: pathlib.Path, out: pathlib.Path, orig: pathlib.Path,
                traced: pathlib.Path) -> None:
    """TA §4.10 Sandbox and paths: refuse by path logic alone; the GOG folder (original) is never opened."""
    if install.name.upper() != "SPELLJAM":
        raise SetupError(f"--install must be a SPELLJAM folder: {install}")
    if inside(install, original):
        raise SetupError(f"--install lies inside the original game folder: {install}")
    if out.parent == out:
        raise SetupError(f"--out is a drive root: {out}")
    for parent, what in ((original, "the original game folder"), (SJ_DECOMP, "SJ_decomp")):
        if inside(out, parent):
            raise SetupError(f"--out lies inside {what}: {out}")
    # [DR-1.0.1 #47] review cycle 1: sandbox_prepare copies all of <install>/.. into <out>/prepared, so an
    # --out inside it would copy into itself without end; this also covers --out overlapping --install
    source = install.parent
    if inside(out, source) or inside(source, out):
        raise SetupError(f"--out overlaps {source}, --install's folder that the fixtures are copied from: {out}")
    for path, what in ((orig, "--orig"), (traced, "--traced")):
        if inside(path, out):
            raise SetupError(f"{what} lies inside --out: {path}")
        if inside(path, original):
            raise SetupError(f"{what} lies inside the original game folder: {path}")
    if out.is_file():
        raise SetupError(f"--out is an existing file: {out}")


# -- the scenario --------------------------------------------------------------------------------
def load_scenario(scenario: pathlib.Path) -> dict:
    d = load_decomp()
    try:
        return d.dt.load_scenario(str(scenario))
    except (d.dt.ScenarioError, ValueError, OSError) as exc:
        raise SetupError(f"scenario {scenario}: {exc}") from exc


def start_line(sc: dict) -> str:
    """`start …` from the header's exe and args (TA §4.10 Start, clock and names)."""
    exe, parts = sc["exe"], sc["args"].split()
    if exe == "SJ":
        return "start SJ"
    if exe == "SF3":
        if len(parts) == 2 and parts[0] == MAGIC and re.fullmatch(r"-?[0-9]+", parts[1]) \
                and -32768 <= int(parts[1]) <= 32767:
            return f"start SF3 {int(parts[1])}"
        raise SetupError(f"SF3 takes the arguments {MAGIC} <mode> (-32768 to 32767), not {sc['args']!r}")
    if exe == "OTC":
        if len(parts) == 4 and parts[0] == MAGIC and all(re.fullmatch(r"[0-9]+", p) and int(p) <= 255
                                                          for p in parts[1:]):
            return "start OTC " + " ".join(str(int(p)) for p in parts[1:])
        raise SetupError(f"OTC takes the arguments {MAGIC} <our> <enemy> <refusal> (0 to 255), "
                         f"not {sc['args']!r}")
    raise SetupError(f"exe {exe} has no start line")


def clock_line(sc: dict) -> str:
    """`clock HH:MM:SS MM-DD-YYYY`: the scenario's or DEFAULT_CLOCK, a real time and date, 1980-2099."""
    t, d = sc["clock"]
    tm = re.fullmatch(r"([0-9]{2}):([0-9]{2}):([0-9]{2})", t)
    dm = re.fullmatch(r"([0-9]{2})-([0-9]{2})-([0-9]{4})", d)
    ok = bool(tm and dm)
    if ok:
        h, m, s = (int(x) for x in tm.groups())
        month, day, year = (int(x) for x in dm.groups())
        ok = h <= 23 and m <= 59 and s <= 59 and 1980 <= year <= 2099
        try:
            datetime.date(year, month, day)
        except ValueError:
            ok = False
    if not ok:
        raise SetupError(f"clock {t} {d} is not a real time and date from 01-01-1980 to 12-31-2099")
    return f"clock {t} {d}"


def name_ok(name: str) -> bool:
    return bool(NAME.fullmatch(name)) and name not in (".", "..")


def check_names(sc: dict) -> None:
    """Shot and collect-now names (TA §4.10 Start, clock and names)."""
    seen: set[str] = set()
    for op, args in sc["steps"]:
        if op not in ("shot", "collect-now"):
            continue
        name = args[0]
        if not name_ok(name):
            raise SetupError(f"{op} {name}: a name is 1 to 64 of A-Z a-z 0-9 _ . - and not . or ..")
        if op == "collect-now":
            low = name.lower()
            if low in RESERVED or low.endswith(".tsv"):
                raise SetupError(f"collect-now {name}: the name is one of the driver's outputs")
            if low in seen:
                raise SetupError(f"collect-now {name}: given twice (case ignored)")
            seen.add(low)


def find_cut(sc: dict) -> tuple[int, int] | None:
    """GD:PD-8 (step 3): (k, u), the last `key p` before the first `until-exe SF3` and that step."""
    if not sc["copyprot"]:
        return None
    dt = load_decomp().dt
    steps = sc["steps"]
    u = next((i for i, (op, args) in enumerate(steps)
              if op == "until-exe" and dt.parse_until_exe(args)["exe"] == "SF3"), None)
    k = None if u is None else next((i for i in range(u - 1, -1, -1)
                                     if steps[i][0] == "key" and steps[i][1] == ["p"]), None)
    if k is None:
        raise SetupError("GD:PD-8: a copyprot scenario needs a `key p` before its first `until-exe SF3`")
    return k, u


# -- the original's run (TA §4.10 The original's run) ---------------------------------------------
@dataclasses.dataclass(frozen=True)
class Until:
    tick: int
    after: int
    ok: bool
    # [DR-1.0.1 #289] what *Disagreeing waits* compares: the condition's fields the record holds, the value it read
    condition: dict = dataclasses.field(default_factory=dict)
    value: object = None


@dataclasses.dataclass(frozen=True)
class OrigRun:
    folder: pathlib.Path
    untils: list[Until]
    bios_ticks: int
    execs: int | None
    opens: list[str] | None = None  # [DR-1.0.1 #378] int21.opens (CP_378 S1), None when int21 is null


def _is_int(v: object) -> bool:
    return type(v) is int  # noqa: E721 - a bool is not a count


# [DR-1.0.1 #289] TA-1.0.1.1 §4.10 Disagreeing waits: an until record's condition
CONDITION_FIELDS = ("exe", "seg", "off", "size", "op", "value")


def _condition(record: dict) -> dict:
    """[DR-1.0.1 #289] The condition's fields an until record of Tracer.until holds ({} without an `until` object)."""
    until = record.get("until")
    return {f: until[f] for f in CONDITION_FIELDS if f in until} if isinstance(until, dict) else {}


def load_orig(folder: pathlib.Path, sc: dict) -> OrigRun:
    path = folder / "meta.json"
    try:
        meta = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        raise SetupError(f"{path}: unreadable ({exc})") from exc
    if not isinstance(meta, dict):
        raise SetupError(f"{path}: not an object")

    def bad(field: str, why: str) -> SetupError:
        return SetupError(f"{path}: {field} {why}")

    if meta.get("mode") != "fast":
        raise bad("mode", f"is {meta.get('mode')!r}, not 'fast' (a --fast run)")
    if meta.get("failed") is not None:
        raise bad("failed", f"is {meta.get('failed')!r}")
    if meta.get("script_sha256") != sc["sha256"]:
        raise bad("script_sha256", f"is {meta.get('script_sha256')!r}, the scenario's is {sc['sha256']}")
    want = sum(1 for op, _ in sc["steps"] if op in ("until", "until-exe"))
    records = meta.get("untils")
    if not isinstance(records, list) or len(records) != want:
        raise bad("untils", f"holds {len(records) if isinstance(records, list) else records!r} records, "
                            f"the scenario has {want} untils")
    untils = []
    for i, r in enumerate(records):
        if not isinstance(r, dict) or not _is_int(r.get("tick")) or not _is_int(r.get("after")) \
                or not isinstance(r.get("ok"), bool):
            raise bad(f"untils[{i}]", "needs an integer tick and after and a boolean ok")
        untils.append(Until(r["tick"], r["after"], r["ok"], _condition(r), r.get("value")))  # [DR-1.0.1 #289]
    if not _is_int(meta.get("bios_ticks")):
        raise bad("bios_ticks", f"is {meta.get('bios_ticks')!r}")
    int21 = meta.get("int21")
    execs = opens = None
    if int21 is not None:
        opens = int21.get("opens") if isinstance(int21, dict) else None
        if not isinstance(opens, list):
            raise bad("int21.opens", "is not a list")
        opens = [o for o in opens if isinstance(o, str)]  # [DR-1.0.1 #378] kept for `places`
        execs = sum(1 for o in opens if o.startswith("EXEC "))
    return OrigRun(folder, untils, meta["bios_ticks"], execs, opens)


# -- the schedule (TA §4.10 Schedule) --------------------------------------------------------------
@dataclasses.dataclass
class Script:
    name: str
    sha256: str
    start: str
    clock: str
    steps: list[list[str]]                         # each uncut step's lines
    end: int
    end_kind: str                                  # "exit", "quit" or "last"
    provisional: bool
    switches: list[tuple[int, str, int, bool]]     # (n, module, tick, sync line written)
    cut: tuple[int, int] | None
    until_runs: list[int] = dataclasses.field(default_factory=list)  # [DR-1.0.1 #289] each until's module run

    def lines(self) -> list[str]:
        """The script's command lines after the cut, in step order (no comments, start, clock or end)."""
        out = []
        for i, lines in enumerate(self.steps):
            if self.cut and self.cut[0] < i < self.cut[1]:
                continue
            out += lines
        return out

    def text(self) -> str:
        out = [f"# scenario {self.name}, sha256 {self.sha256}",
               "# untils: provisional, each at its max (no original run)" if self.provisional
               else "# untils: the original's --fast run"]
        if self.cut:
            out.append(f"# GD:PD-8: {self.cut[1] - self.cut[0] - 1} steps after key p left out")
        out += [self.start, self.clock]
        body = self.lines() + [f"end {self.end}"]
        last = 0
        for line in body:
            parts = line.split()
            tick = int(parts[1] if parts[0] == "at" else parts[-1])
            if tick < last:
                raise AssertionError(f"ticks decrease at {line!r}")
            last = tick
        return "\n".join(out + body) + "\n"

    def shot_names(self) -> list[str]:
        names: list[str] = []
        for line in self.lines():
            parts = line.split()
            if parts[0] == "at" and parts[2] == "shot" and parts[3] not in names:
                names.append(parts[3])
        return names


def scenario_cycles(sc: dict) -> int:
    """The `cycles` Tracer.__init__ reads from a `set cpu cycles=V` header."""
    d = load_decomp()
    cycles = d.dt.DEFAULT_CYCLES
    for s in sc["sets"]:
        sec, key, val = d.rg.parse_set(s)
        if (sec, key.lower()) == ("cpu", "cycles"):
            cycles = int(re.sub(r"\D", "", val) or d.dt.DEFAULT_CYCLES)
    return cycles


def convert(sc: dict, untils: list[Until] | None, cut: tuple[int, int] | None = None) -> Script:
    """The replay script of a scenario (TA §4.10 steps 2-3), over the uncut steps. With untils (the
    original's run) each until's tick is checked against the schedule; without, they are provisional."""
    dt = load_decomp().dt
    cycles = scenario_cycles(sc)
    tracer = types.SimpleNamespace(cycles=cycles)

    def ticks_for(n: int) -> int:
        return dt.Tracer.ticks_for(tracer, n)

    hold, gap = dt.Tracer.seconds(tracer, dt.KEY_HOLD), dt.Tracer.seconds(tracer, dt.KEY_GAP)
    kbd_wait = ticks_for(int(round(cycles * 1000 / dt.TICK_HZ)))
    state = {"tick": 0, "fresh": False}
    steps: list[list[str]] = []
    switches: list[tuple[int, str, int, bool]] = []
    running, n_switch, n_until = sc["exe"], 0, 0
    end, end_kind = None, None
    waited: set[int] = set()  # [DR-1.0.1 #202] the module runs that have their wait line
    until_runs: list[int] = []  # [DR-1.0.1 #289] each until's module run: the switches scheduled before its step

    def advance(ticks: int, where: int) -> None:
        state["tick"] += ticks
        if state["tick"] > MAX_TICK:
            raise SetupError(f"step {where + 1}: tick {state['tick']} is above {MAX_TICK}")

    def run(n: int, where: int) -> None:
        advance(ticks_for(n), where)
        state["fresh"] = False

    def code(c: int, lines: list[str], where: int) -> None:
        if state["fresh"]:  # the 8042 holds one byte: a tick's worth runs first
            advance(kbd_wait, where)
        word = f"keyup {c & 0x7F:02X}" if c & 0x80 else f"keydown {c:02X}"
        lines.append(f"at {state['tick']} {word}")
        state["fresh"] = True

    for where, (op, args) in enumerate(sc["steps"]):
        lines: list[str] = []
        steps.append(lines)
        if end_kind is not None and op != "mark":
            raise SetupError(f"step {where + 1} ({op}) follows `{end_kind}`")
        if op == "run":
            run(dt.parse_count(args[0], cycles), where)
        elif op in ("key", "type", "ctrl"):
            keys = list(args[0]) if op == "type" else args
            for k in keys:
                schedule = (dt.ctrl_schedule if op == "ctrl" else dt.key_schedule)(k, hold, gap)
                for c, after in schedule:
                    code(c, lines, where)
                    run(after, where)
        elif op in ("keydown", "keyup"):
            code(dt.held_key_code(args[0]) | (0x80 if op == "keyup" else 0), lines, where)
        elif op in ("until", "until-exe"):
            exe_only = op == "until-exe"
            until_runs.append(n_switch)  # [DR-1.0.1 #289]
            u = dt.parse_until_exe(args, cycles) if exe_only else dt.parse_until(args, cycles)
            start = state["tick"]
            if untils is None:
                after, ok = u["max"], False
                ticks = chunk_ticks(ticks_for, u, after)
            else:
                rec = untils[n_until]
                after, ok = rec.after, rec.ok
                ticks = chunk_ticks(ticks_for, u, after)
                if ticks is None:
                    raise SetupError(f"orig meta.json: untils[{n_until}].after {after} is not a run of the "
                                     f"until's steps (step {u['step']}, max {u['max']})")
                if rec.tick != start + ticks:
                    raise SetupError(f"orig meta.json: untils[{n_until}].tick {rec.tick}, the schedule gives "
                                     f"{start + ticks}")
                # [DR-1.0.1 #202] TA-1.0.1.1 §4.10 Start-up waits (CP_202 D-1, D-2): the original's run met the
                # module's start-up until after some chunks; one wait per module run
                row = None if exe_only else STARTUP_WAITS.get(
                    (u["exe"], u["seg"], u["off"], u["size"], u["op"], u["value"]))
                if row is not None and ok and after > 0 and n_switch not in waited:
                    t = rec.tick - ticks_for(chunk_list(u, after)[-1]) - row[1]
                    kept = [_line_tick(line) for i, ls in enumerate(steps[:-1])
                            if not (cut and cut[0] < i < cut[1]) for line in ls]
                    t = max([t, 0] + kept[-1:])  # the clamp: never before the last line kept, never below 0
                    lines.append(f"wait {n_switch} {row[0]} {t}")
                    waited.add(n_switch)
            advance(ticks, where)
            if after > 0:
                state["fresh"] = False
            if exe_only and ok and u["exe"] != running:
                n_switch += 1
                running = u["exe"]
                switches.append((n_switch, running, state["tick"], after > 0))
                if after > 0:
                    lines.append(f"sync {n_switch} {state['tick']}")
            n_until += 1
        elif op == "shot":
            lines.append(f"at {state['tick']} shot {args[0]}")
        elif op == "collect-now":
            lines.append(f"at {state['tick']} collect {args[0]}")
        elif op == "exit":
            end = state["tick"] + ticks_for(dt.parse_count(args[0], cycles))
            end_kind = "exit"
        elif op == "quit":
            end, end_kind = state["tick"], "quit"
        elif op == "ffwd":
            raise SetupError(f"step {where + 1}: ffwd runs wall time, which a replay cannot schedule")
        # mark, memdump and trace add nothing
    if end is None:
        end, end_kind = state["tick"], "last"
    if end > MAX_TICK:
        raise SetupError(f"end tick {end} is above {MAX_TICK}")
    return Script(sc["name"], sc["sha256"], start_line(sc), clock_line(sc), steps, end, end_kind,
                  untils is None, switches, cut, until_runs)


def chunk_list(u: dict, after: int) -> list[int] | None:
    """[DR-1.0.1 #202] The instructions of each of Tracer.until's chunks (each min(step, max - done)) that run
    `after` instructions, or None when no run of them is exactly `after` (CP_202 D-2: the walk factored out)."""
    done, chunks = 0, []
    while done < after:
        n = min(u["step"], u["max"] - done)
        if n <= 0:
            return None
        done += n
        chunks.append(n)
    return chunks if done == after else None


def chunk_ticks(ticks_for, u: dict, after: int) -> int | None:
    """The ticks Tracer.until's chunks take to run `after` instructions, or None when no run of its
    chunks (each min(step, max - done)) is exactly `after`."""
    chunks = chunk_list(u, after)  # [DR-1.0.1 #202]
    return None if chunks is None else sum(ticks_for(n) for n in chunks)


def _line_tick(line: str) -> int:
    """[DR-1.0.1 #202] A script line's tick: an `at` line's second field, any other line's last."""
    parts = line.split()
    return int(parts[1] if parts[0] == "at" else parts[-1])


def check_totals(script: Script, orig: OrigRun) -> None:
    """The original's run against the uncut schedule's end and switches."""
    where = orig.folder / "meta.json"
    if script.end_kind == "exit":
        if orig.bios_ticks > script.end:
            raise SetupError(f"{where}: bios_ticks {orig.bios_ticks} is past the schedule's end {script.end}")
    elif orig.bios_ticks != script.end:
        raise SetupError(f"{where}: bios_ticks {orig.bios_ticks}, the schedule ends at {script.end}")
    if orig.execs is not None and orig.execs != len(script.switches):
        raise SetupError(f"{where}: int21.opens holds {orig.execs} EXEC entries, the schedule has "
                         f"{len(script.switches)} switches")


# -- the stores (TA §4.10 Sandbox and paths, Layout) ----------------------------------------------
def store_of(rel: str) -> tuple[str, str] | None:
    """(store, path in it) of a prepared file by its upper-cased path, or None (the installation's)."""
    root = "/" not in rel
    shop = SHOP_INV.fullmatch(rel)
    if shop:
        return "current", shop.group(1)
    if root:
        # [DR-1.0.1 #61] CP_61 D-8: a bare DEFAULT, as engine/files and the first start read DEFAULT.*
        if rel in CURRENT_NAMES or rel == "DEFAULT" or (rel.startswith("DEFAULT.") and rel != "DEFAULT.NAM"):
            return "current", rel
        if rel in HANDOFF_NAMES or TEMP_SF.fullmatch(rel):
            return "handoff", rel
        if rel == "DEFAULT.NAM" or rel.startswith("TORIL_FN."):
            return "save", rel
    stem, dot, kind = rel.rsplit("/", 1)[-1].rpartition(".")
    if dot and kind in SAVE_KINDS and stem not in ("DEFAULT", "TEMP"):
        return "save", rel
    return None


def _files(base: pathlib.Path) -> list[tuple[str, pathlib.Path]]:
    """(relative '/' path, file) of every file under base, sorted."""
    out = []
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames.sort()
        for name in sorted(filenames):
            full = pathlib.Path(dirpath, name)
            out.append((full.relative_to(base).as_posix(), full))
    return out


def _copy(src: pathlib.Path, dst: pathlib.Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)


def prepare_sandbox(sc: dict, install: pathlib.Path, out: pathlib.Path) -> None:
    """sandbox_prepare into <out>/prepared, then the stores <out>/sandbox/save, current, handoff; [#195] save/
    with an empty folder for each folder directly in install."""
    d = load_decomp()
    prepared = out / "prepared"
    try:
        _, manifest = d.dt.sandbox_prepare(sc, str(prepared), src=str(install.parent))
        source = {rel.upper(): v for rel, v in d.dt.sandbox_manifest(str(install)).items()}
    except (d.dt.ScenarioError, ValueError, OSError) as exc:
        raise SetupError(f"fixtures: {exc}") from exc
    sandbox = out / "sandbox"
    placed: list[tuple[pathlib.Path, pathlib.Path]] = []
    for rel in sorted(manifest):
        up = rel.upper()
        store = store_of(up)
        if store is not None:
            placed.append((prepared / "SPELLJAM" / rel, sandbox / store[0] / store[1]))
        elif up not in source:
            placed.append((prepared / "SPELLJAM" / rel, sandbox / "save" / up))
        elif source[up] != manifest[rel]:
            raise SetupError(f"fixtures: the scenario changes the installation file {rel}")
    for name in ("save", "current"):
        (sandbox / name).mkdir(parents=True, exist_ok=True)
    # [DR-1.0.1 #195] TA-1.0.1.7 §4.8, AD-11: an empty folder in save/ for each folder directly in the
    # installation's game directory, under its upper-cased name (ART), as the original's C:\SPELLJAM holds
    # them; an empty folder is no file of a store, manifest, view or comparison
    try:
        folders = sorted(entry.name for entry in install.iterdir() if entry.is_dir())
    except OSError as exc:
        raise SetupError(f"fixtures: {exc}") from exc
    for name in folders:
        (sandbox / "save" / name.upper()).mkdir(exist_ok=True)
    for src, dst in placed:
        _copy(src, dst)


def store_entries(base: pathlib.Path, current: bool = False) -> dict[str, pathlib.Path]:
    """{name under the original's layout: file} of one store's folder (current: a shop INV under ART/)."""
    out: dict[str, pathlib.Path] = {}
    if not base.is_dir():
        return out
    for rel, full in _files(base):
        up = rel.upper()
        if current and SHOP_INV.fullmatch(up) and "/" not in up:
            up = "ART/" + up
        out[up] = full
    return out


def layered(*parts: dict) -> dict:
    """The stores' entries, each later part over the earlier (save, hand-off, current)."""
    out: dict = {}
    for part in parts:
        out.update(part)
    return out


def manifest_of(entries: dict[str, pathlib.Path]) -> dict[str, tuple[int, str]]:
    rg = load_decomp().rg
    return {rel: (path.stat().st_size, rg.file_sha256(str(path))) for rel, path in entries.items()}


def stores_manifest(sandbox: pathlib.Path) -> dict[str, dict[str, tuple[int, str]]]:
    """Each prepared store's files under the original's names, recorded before the run."""
    return {"save": manifest_of(store_entries(sandbox / "save")),
            "handoff": manifest_of(store_entries(sandbox / "handoff")),
            "current": manifest_of(store_entries(sandbox / "current", current=True))}


# -- clearing and the run (TA §4.10 Clearing, Run) -------------------------------------------------
def _remove(path: pathlib.Path) -> None:
    if path.is_dir() and not path.is_symlink():
        shutil.rmtree(path)
    elif path.exists() or path.is_symlink():
        path.unlink()


def clear_out(out: pathlib.Path, sc: dict) -> None:
    """Removes an earlier run's outputs from <out>, and nothing else."""
    if not out.is_dir():
        return
    names = list(CLEARED_FILES) + list(CLEARED_DIRS)
    names += [args[0] for op, args in sc["steps"] if op == "collect-now"]
    try:
        collected = json.loads((out / "meta.json").read_text(encoding="utf-8")).get("collected")
    except (OSError, ValueError, AttributeError):
        collected = None
    if isinstance(collected, dict):
        names += [k for k in collected if isinstance(k, str) and name_ok(k)]
    names += [p.name for p in out.iterdir() if p.is_file() and p.suffix.lower() == ".tsv"]
    for name in names:
        _remove(out / name)


@dataclasses.dataclass(frozen=True)
class PortRun:
    exit_code: int | None
    timed_out: bool


def run_port(port: pathlib.Path, out: pathlib.Path, install: pathlib.Path, timeout: float) -> PortRun:
    cmd = port_command(port) + ["--replay", str(out / "replay.txt"), "--install", str(install),
                                "--data", str(out / "sandbox"), "--out", str(out)]
    try:
        proc = subprocess.run(cmd, cwd=out, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=timeout, check=False)
        result, stdout, stderr = PortRun(proc.returncode, False), proc.stdout, proc.stderr
    except subprocess.TimeoutExpired as exc:  # run() has killed the port
        result, stdout, stderr = PortRun(None, True), exc.stdout or b"", exc.stderr or b""
    except OSError as exc:
        raise SetupError(f"cannot run the port {port}: {exc}") from exc
    (out / "stdout.txt").write_bytes(stdout)
    (out / "stderr.txt").write_bytes(stderr)
    return result


def read_replay(out: pathlib.Path) -> dict | None:
    try:
        replay = json.loads((out / "replay.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return replay if isinstance(replay, dict) else None


def _records(replay: dict | None, key: str) -> list[dict]:
    items = replay.get(key) if replay else None
    return [r for r in items if isinstance(r, dict)] if isinstance(items, list) else []


# -- the layout (TA §4.10 Layout) ------------------------------------------------------------------
def write_json(path: pathlib.Path, obj: object) -> None:
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(obj, f, indent=1, sort_keys=True)
        f.write("\n")


def lay_out(sc: dict, out: pathlib.Path, before: dict, replay: dict | None) -> dict:
    """before/, the views, each collect's folder and meta.json; returns the meta."""
    d = load_decomp()
    globs = sc["collect"]
    collected: dict[str, list[str]] = {}
    if globs:
        collected["before"] = d.dt.collect_files(str(out / "prepared" / "SPELLJAM"), globs, str(out / "before"))
    wanted = {"after"} | {args[0].lower() for op, args in sc["steps"] if op == "collect-now"}
    root = out / "collect"
    dirs = sorted(p for p in root.iterdir() if p.is_dir() and p.name.lower() in wanted) if root.is_dir() else []
    for c in dirs:
        handoff = store_entries(c / "handoff") if (c / "handoff").is_dir() else {}
        view = out / "views" / c.name
        view.mkdir(parents=True, exist_ok=True)
        for rel, src in layered(store_entries(c / "save"), handoff,
                                store_entries(c / "current", current=True)).items():
            _copy(src, view / rel)
        if globs:
            collected[c.name] = d.dt.collect_files(str(view), globs, str(out / c.name))
    sandbox: dict = {}
    if (root / "after").is_dir():
        handoff_before = before["handoff"] if (root / "after" / "handoff").is_dir() else {}
        changes = d.dt.sandbox_diff(layered(before["save"], handoff_before, before["current"]),
                                    d.dt.sandbox_manifest(str(out / "views" / "after")))
        sandbox = {"changes": [{"path": p, "kind": k, "size_before": a, "size_after": b}
                               for p, k, a, b in changes]}
    meta = {"scenario": sc["name"], "mode": "port",
            "shots": [r.get("name") for r in _records(replay, "shots") if r.get("ok") is True],
            "collected": collected, "sandbox": sandbox, "replay": replay}
    write_json(out / "meta.json", meta)
    return meta


# -- the installation check (TA-1.0.1.2 §4.6, AD-15) -----------------------------------------------
def install_manifest(install: pathlib.Path) -> dict[str, tuple[int, str]]:
    """[DR-1.0.1 #61] Seam: {relative path: (size, sha256)} of every file under --install, at any depth."""
    return load_decomp().dt.sandbox_manifest(str(install))


def compare_install(before: dict[str, tuple[int, str]], install: pathlib.Path) -> dict:
    """[DR-1.0.1 #61] compare.json's `install` entry (CP_61 D-5, D-7): the tree against the record made before
    the run. An empty tree that stayed empty passes (`files` 0): TA-1.0.1.2 §4.6's "the same"."""
    entry = {"status": "fail", "files": len(before), "added": [], "removed": [], "changed": [], "reason": None}
    try:
        after = install_manifest(install)
    except OSError as exc:
        entry["reason"] = f"cannot read {install} after the run: {exc}"
        return entry
    lists = {"new": entry["added"], "deleted": entry["removed"], "changed": entry["changed"]}
    for path, kind, _, _ in load_decomp().dt.sandbox_diff(before, after):
        lists[kind].append(path)
    if not (entry["added"] or entry["removed"] or entry["changed"]):
        entry["status"] = "pass"
    return entry


def describe_install(e: dict) -> str:
    """[DR-1.0.1 #61] The entry's stdout line."""
    if e["status"] == "pass":
        return f"install: pass ({e['files']} files)"
    if e["reason"] is not None:
        return f"install: fail ({e['reason']})"
    first = min(e["added"] + e["removed"] + e["changed"])
    return (f"install: fail ({len(e['added'])} added, {len(e['removed'])} removed, {len(e['changed'])} changed; "
            f"first {first})")


# -- the comparisons (TA §4.10 Comparisons) --------------------------------------------------------
def compare_shots(script: Script, out: pathlib.Path, orig: OrigRun | None, replay: dict | None,
                  windows: dict[str, tuple[int, int]] | None = None) -> list[dict]:
    """[DR-1.0.1 #114] Each entry also carries `tick` (t), `window` (K for a shot that fails on pixels alone,
    which check_timing then settles; else null) and `offset` (k of a timing pass, else null)."""
    d = load_decomp()
    records = {r.get("name"): r for r in _records(replay, "shots")}  # the last of a name
    windows = windows if windows is not None else shot_windows(script.text())
    entries = []
    for name in script.shot_names():
        e = {"kind": "shot", "name": name, "status": "fail", "reason": None, "consistent": None,
             "differing": None, "first": None, "tick": windows[name][0], "window": None, "offset": None}
        entries.append(e)
        if orig is None:
            e.update(status="unavailable", reason="no original run")
            continue
        orig_png = orig.folder / "shots" / f"{name}.png"
        if not orig_png.is_file():
            e.update(status="unavailable", reason=f"no original shot {orig_png.as_posix()}")
            continue
        files = [out / "shots" / f"{name}{ext}" for ext in (".png", ".idx", ".pal")]
        missing = [f.name for f in files if not f.is_file()]
        if missing:
            e["reason"] = "missing " + ", ".join(missing)
            continue
        if records.get(name, {}).get("ok") is not True:
            e["reason"] = "replay.json's record is not ok" if name in records else "no replay.json record"
            continue
        try:
            import numpy as np  # noqa: PLC0415 - Pillow and numpy come with SJ_decomp's tools
            from PIL import Image  # noqa: PLC0415
        except ImportError as exc:
            e.update(status="unavailable", reason=f"cannot compare pictures: {exc}")
            continue
        with Image.open(files[0]) as img:
            port = np.asarray(img.convert("RGB"))
        if port.shape[:2] != (200, 320):
            e["reason"] = f"the picture is {port.shape[1]}x{port.shape[0]}, not 320x200"
            continue
        with tempfile.TemporaryDirectory() as tmp:
            own_png = pathlib.Path(tmp, "own.png")
            rendered = d.ctl.render_mode13(files[1].read_bytes(), files[2].read_bytes(), str(own_png))
            own = None
            if rendered:
                with Image.open(own_png) as img:
                    own = np.asarray(img.convert("RGB"))
        e["consistent"] = own is not None and bool(np.array_equal(own, port))
        if not e["consistent"]:
            e["reason"] = "the PNG is not render_mode13 of its .idx and .pal"
            continue
        with Image.open(orig_png) as img:
            original = np.asarray(img.convert("RGB"))
        if original.shape != port.shape:
            e["reason"] = f"the original's picture is {original.shape[1]}x{original.shape[0]}"
            continue
        diff = np.argwhere((port != original).any(axis=2))
        e["differing"] = int(len(diff))
        if len(diff):
            y, x = (int(v) for v in diff[0])
            e["first"] = {"x": x, "y": y, "port": [int(v) for v in port[y, x]],
                          "orig": [int(v) for v in original[y, x]]}
            e["window"] = windows[name][1]  # [DR-1.0.1 #114] fails on pixels alone: checked (D-3)
        e["status"] = "pass" if not len(diff) else "fail"
    return entries


# -- [DR-1.0.1 #114] timing-only shots (TA-1.0.1.4 §8; TA-1.0.1.1 §4.10 Timing-only shots, CP_114 D-1-D-7) -----
def shot_windows(text: str) -> dict[str, tuple[int, int]]:
    """{name: (t, K)} of replay.txt (after GD:PD-8's cut): t the tick of the name's last shot line, K the ticks
    from the last keydown or keyup line before that line, or t when there is none (D-1). A sync is no input,
    and a key at t after the shot line does not bound it."""
    last_input: int | None = None
    out: dict[str, tuple[int, int]] = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) != 4 or parts[0] != "at":
            continue
        tick = int(parts[1])
        if parts[2] in ("keydown", "keyup"):
            last_input = tick
        elif parts[2] == "shot":
            out[parts[3]] = (tick, tick - (0 if last_input is None else last_input))
    return out


def timing_script(text: str, ticks: set[int]) -> str:
    """replay.txt without its shot lines, with `at <T> shot t<T>` for each T before the other lines of its tick
    (D-2); comments, start, clock, keys, sync, [#202] wait, collect and end stay as they are."""
    pending = sorted(ticks)
    lines: list[str] = []
    i = 0
    for line in text.splitlines():
        parts = line.split()
        # [DR-1.0.1 #202] CP_202 D-3: a timing shot at T <= W goes before a `wait` line at W, as before a sync
        if parts and parts[0] in ("at", "sync", "end", "wait"):
            tick = int(parts[1] if parts[0] == "at" else parts[-1])
            while i < len(pending) and pending[i] <= tick:
                lines.append(f"at {pending[i]} shot t{pending[i]}")
                i += 1
            if parts[0] == "at" and parts[2] == "shot":
                continue
        lines.append(line)
    if i != len(pending):
        raise AssertionError(f"timing shots after the end: {pending[i:]}")
    return "\n".join(lines) + "\n"


def _rgb(path: pathlib.Path):
    import numpy as np  # noqa: PLC0415 - Pillow and numpy come with SJ_decomp's tools
    from PIL import Image  # noqa: PLC0415
    with Image.open(path) as img:
        return np.asarray(img.convert("RGB"))


def _consistent(rgb, idx: pathlib.Path, pal: pathlib.Path) -> bool:
    """The picture's RGB equals render_mode13 of its own .idx and .pal."""
    import numpy as np  # noqa: PLC0415
    with tempfile.TemporaryDirectory() as tmp:
        own_png = pathlib.Path(tmp, "own.png")
        if not load_decomp().ctl.render_mode13(idx.read_bytes(), pal.read_bytes(), str(own_png)):
            return False
        return bool(np.array_equal(_rgb(own_png), rgb))


def timing_guard(e: dict, out: pathlib.Path, timing: pathlib.Path) -> bool:
    """[DR-1.0.1 #202] D-3's guard, shared with the frame-count rule (CP_202 D-6): the timing run's t<t>.idx and
    .pal equal the main run's <name>.idx and .pal."""
    for ext in (".idx", ".pal"):
        own = timing / "shots" / f"t{e['tick']}{ext}"
        if not own.is_file() or own.read_bytes() != (out / "shots" / f"{e['name']}{ext}").read_bytes():
            return False
    return True


def timing_candidate(timing: pathlib.Path, records: dict, tick: int, wanted) -> bool:
    """[DR-1.0.1 #202] True when the timing run's picture at tick counts (its last record ok at exactly that tick,
    its three files, its PNG render_mode13 of its own .idx and .pal) and wanted(its RGB) holds; the cheap test
    first, the render last (D-3; CP_202 D-6)."""
    stem = f"t{tick}"
    rec = records.get(stem)
    if not rec or rec.get("ok") is not True or rec.get("tick") != tick:
        return False
    png, idx, pal = (timing / "shots" / f"{stem}{ext}" for ext in (".png", ".idx", ".pal"))
    if not (png.is_file() and idx.is_file() and pal.is_file()):
        return False
    rgb = _rgb(png)
    return rgb.shape == (200, 320, 3) and wanted(rgb) and _consistent(rgb, idx, pal)


def settle_shot(e: dict, out: pathlib.Path, timing: pathlib.Path, records: dict, orig: OrigRun) -> None:
    """One checked shot against the timing run (D-3): the guard at t, then k = 1 ... K, the first exact match."""
    import numpy as np  # noqa: PLC0415
    name, t, window = e["name"], e["tick"], e["window"]
    if not timing_guard(e, out, timing):  # [DR-1.0.1 #202] factored out
        e["reason"] = f"not reproducible: the timing run's picture at tick {t} is not this run's"
        return
    original = _rgb(orig.folder / "shots" / f"{name}.png")
    for k in range(1, window + 1):
        # [DR-1.0.1 #202] factored out
        if not timing_candidate(timing, records, t - k, lambda rgb: bool(np.array_equal(rgb, original))):
            continue
        e.update(status="pass", offset=k, reason=f"timing-only: equal to the original {k} ticks earlier")
        return
    e["reason"] = f"no picture 1-{window} ticks earlier equals the original"


def check_timing(sc: dict, shots: list[dict], text: str, out: pathlib.Path, orig: OrigRun | None,
                 port: pathlib.Path, install: pathlib.Path, timeout: float, install_ok: bool) -> dict | None:
    """Settles every shot that fails on pixels alone through one timing run in <out>/timing (D-2-D-6); returns
    compare.json's `timing`, or None when no timing run ran."""
    checked = [e for e in shots if e["window"] is not None]
    if not checked or orig is None:
        return None
    if not install_ok:  # D-5: another installation would prepare other stores
        for e in checked:
            e["reason"] = "no timing run: the installation changed"
        return None
    for e in checked:
        if e["window"] == 0:
            e["reason"] = f"no tick to check: an input at tick {e['tick']}, before the shot"
    live = [e for e in checked if e["window"] > 0]
    if not live:
        return None
    ticks: set[int] = set()
    for e in live:
        ticks.update(range(e["tick"] - e["window"], e["tick"] + 1))
    timing = out / "timing"
    _remove(timing)
    timing.mkdir(parents=True)
    (timing / "replay.txt").write_bytes(timing_script(text, ticks).encode("ascii"))
    prepare_sandbox(sc, install, timing)  # fresh stores: the main run has written into <out>/sandbox
    result = run_port(port, timing, install, timeout)
    replay = read_replay(timing)
    info = {"shots": len(ticks), "exit_code": result.exit_code, "timed_out": result.timed_out,
            "replay": replay is not None, "end": replay.get("end") if replay else None}
    failed = ("the timing run timed out" if result.timed_out
              else "the timing run refused its script (exit 3)" if result.exit_code == 3
              else "the timing run left no replay.json" if replay is None else None)
    records = {r.get("name"): r for r in _records(replay, "shots")}  # the last of a name
    for e in live:
        if failed:
            e["reason"] = failed
        else:
            settle_shot(e, out, timing, records, orig)
    return info


def compare_savediff(scenario: pathlib.Path, sc: dict, out: pathlib.Path) -> list[dict]:
    expect = scenario.parent / f"{sc['name']}.expect"
    if not expect.is_file():
        return []
    sd = load_decomp().sd
    lines: list[str] = []
    e = {"kind": "savediff", "name": expect.name, "status": "unavailable", "problems": None, "report": lines,
         "reason": None}
    try:
        problems = sd.check(sd.load_spec(str(expect)), run_dir=str(out), out=lines.append)
    except Exception as exc:  # noqa: BLE001 - a SpecError or any decoder's exception: unavailable
        e["reason"] = f"{type(exc).__name__}: {exc}"
    else:
        e.update(status="pass" if problems == 0 else "fail", problems=problems)
    return [e]


_ESCAPES = {"\\": "\\", "t": "\t", "n": "\n", "r": "\r"}


def unescape(field: str) -> str:
    """A text field of the trace files (TA §4.7): \\\\, \\t, \\n, \\r and \\xHH."""
    out, i = [], 0
    while i < len(field):
        ch = field[i]
        if ch != "\\":
            out.append(ch)
            i += 1
            continue
        nxt = field[i + 1:i + 2]
        if nxt in _ESCAPES:
            out.append(_ESCAPES[nxt])
            i += 2
        elif nxt == "x" and re.fullmatch(r"[0-9A-F]{2}", field[i + 2:i + 4]):
            out.append(chr(int(field[i + 2:i + 4], 16)))
            i += 4
        else:
            raise ValueError(f"bad escape in {field!r}")
    return "".join(out)


def read_functions_tsv(path: pathlib.Path) -> list[tuple[int, str, str, int, int]]:
    """(run, module, function, calls, first) of the port's functions.tsv; ValueError when malformed."""
    text = path.read_bytes().decode("ascii")
    if not text.endswith("\n"):
        raise ValueError("no LF after the last line")
    lines = text[:-1].split("\n")
    if lines[0] != FUNCTIONS_HEADER:
        raise ValueError(f"header {lines[0]!r}")
    rows = []
    for n, line in enumerate(lines[1:], 2):
        fields = line.split("\t")
        if len(fields) != 5 or not all(re.fullmatch(r"[0-9]+", fields[i]) for i in (0, 3, 4)):
            raise ValueError(f"line {n}: {line!r}")
        rows.append((int(fields[0]), unescape(fields[1]), unescape(fields[2]), int(fields[3]), int(fields[4])))
    return rows


def run_names(modules: Sequence[str]) -> list[str]:
    """trace_map.py's run_name: a module's second run is `SF3#2`."""
    return [m if modules[:k].count(m) == 0 else f"{m}#{modules[:k].count(m) + 1}"
            for k, m in enumerate(modules)]


def load_layers(exes: set[str]) -> dict[tuple[str, str], str | None]:
    """{(EXE, key): layer} of the annotation store's function entries."""
    out: dict[tuple[str, str], str | None] = {}
    for exe in sorted(exes):
        for path in sorted((SJ_DECOMP / "annotations" / exe.lower()).glob("*.json")):
            for key, entry in json.loads(path.read_text(encoding="utf-8")).items():
                if isinstance(entry, dict) and entry.get("kind") == "function":
                    out[(exe, key)] = entry.get("layer")
    return out


# [DR-1.0.1 #289] TA-1.0.1.1 §4.10 A mixed traced run, Order differences and Disagreeing waits (CP_289 S1, S4)
def read_traced(traced: pathlib.Path) -> tuple[list[Until], str | None]:
    """(the traced run's untils, None), or ([], why its meta.json makes the functions comparison unavailable): a
    mixed run first, then a faulty meta.json (CP_289 D-5, D-6). A traced run records no ticks: tick and after are 0."""
    def bad(why: str) -> tuple[list[Until], str]:
        return [], f"the traced run's meta.json: {why}"

    try:
        meta = json.loads((traced / "meta.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        return bad(f"unreadable ({exc})")
    if not isinstance(meta, dict):
        return bad("not an object")
    if meta.get("mode") == "mixed":
        return [], "the traced run is mixed: traced only from its trace on step"
    records = meta.get("untils")
    if not isinstance(records, list):
        return bad("untils is not a list")
    for i, r in enumerate(records):
        if not isinstance(r, dict) or not isinstance(r.get("ok"), bool):
            return bad(f"untils[{i}] needs a boolean ok")
    return [Until(0, 0, r["ok"], _condition(r), r.get("value")) for r in records], None


def order_differences(orig: list[str], port: list[str]) -> list[dict]:
    """Order differences: the walk over the two shared orders (the same names), each unequal pair of heads one
    difference whose moved name leaves both copies: the head farther from the other copy's head, the original's on
    a tie."""
    o, p = list(orig), list(port)
    out: list[dict] = []
    while o and p:
        a, b = o[0], p[0]
        name = b if o.index(b) > p.index(a) else a
        if a != b:
            out.append({"position": orig.index(a) + 1, "orig": a, "port": b, "name": name, "n": None})
        o.remove(name)
        p.remove(name)
    return out


def waits_disagree(recording: Until, traced: Until) -> str | None:
    """Why the recording and the traced run disagree at one until, or None."""
    if recording.condition != traced.condition:
        return "the traced run waited on another condition"
    if recording.ok != traced.ok:
        return ("the recording was met, the traced run timed out" if recording.ok
                else "the recording timed out, the traced run was met")
    if recording.ok and recording.condition.get("op") == "!=" and recording.value != traced.value:
        return f"the recording read {recording.value}, the traced run {traced.value}"
    return None


def withdraw_waits(entries: list[dict], until_runs: list[int], recording: list[Until], traced: list[Until]) -> None:
    """Disagreeing waits: from the first until at which the two runs of the original disagree, each failing functions
    entry of its module run or a later one becomes unavailable. An entry's run is its place among the entries: the
    port's runs, then the traced run's alone (CP_289 D-3)."""
    for i, (a, b) in enumerate(zip(recording, traced), 1):
        why = waits_disagree(a, b)
        if why is None:
            continue
        for e in entries[until_runs[i - 1]:]:
            if e["status"] == "fail":
                e.update(status="unavailable", waits=i, reason=f"waits disagree at until {i}: {why}")
        return


def compare_functions(sc: dict, out: pathlib.Path, traced: pathlib.Path, replay: dict | None,
                      excepted: set[str], known: dict | None = None) -> list[dict]:
    """One entry per program run, or one entry alone. [DR-1.0.1 #289] known, when given, receives what the later
    rules need: `untils`, the traced run's, and `orders`, {run: (the original's shared order, the port's)}."""
    def one(status: str, reason: str) -> list[dict]:
        return [{"kind": "functions", "run": None, "status": status, "reason": reason, "waits": None}]

    if not (traced / "hits.tsv.gz").is_file():
        return one("unavailable", f"no traced run at {traced.as_posix()}")
    untils, unusable = read_traced(traced)  # [DR-1.0.1 #289]
    if unusable is not None:
        return one("unavailable", unusable)
    try:
        rows = trace_map_functions(traced)
        layers = load_layers({r["exe"] for r in rows})
    except Exception as exc:  # noqa: BLE001 - a failed trace_map.py makes the comparison unavailable
        return one("unavailable", f"{type(exc).__name__}: {exc}")
    try:
        port_rows = read_functions_tsv(out / "functions.tsv")
    except OSError:
        return one("fail", "functions.tsv is missing")
    except ValueError as exc:
        return one("fail", f"functions.tsv is malformed: {exc}")

    orig: dict[str, list[tuple[str, int]]] = {}
    unlayered: dict[str, int] = {}
    for r in sorted(rows, key=lambda r: int(r["first"])):
        layer = layers.get((r["exe"], r["key"]))
        if layer is None:
            unlayered[r["run"]] = unlayered.get(r["run"], 0) + 1
        elif layer == "game" and r["name"] not in excepted:
            orig.setdefault(r["run"], []).append((r["name"], int(r["calls"])))
    port = port_functions(sc, port_rows, replay, excepted)  # [DR-1.0.1 #202] factored out (CP_202 D-8)
    order = list(port) + [n for n in orig if n not in port]
    entries = []
    orders: dict[str, tuple[list[str], list[str]]] = {}
    for run in order:
        o = _first_of(orig.get(run, []))
        p = _first_of(port.get(run, []))
        missing = [n for n in o if n not in p]
        extra = [n for n in p if n not in o]
        shared_o = [n for n in o if n in p]
        shared_p = [n for n in p if n in o]
        first = next(({"position": i + 1, "orig": a, "port": b}
                      for i, (a, b) in enumerate(zip(shared_o, shared_p)) if a != b), None)
        orders[run] = (shared_o, shared_p)
        differences = order_differences(shared_o, shared_p)  # [DR-1.0.1 #289]
        entries.append({"kind": "functions", "run": run,
                        "status": "pass" if not (missing or extra or differences) else "fail",
                        "missing": missing, "extra": extra, "first_difference": first, "differences": differences,
                        "waits": None,
                        "calls_differ": [{"function": n, "port": p[n], "orig": o[n]} for n in shared_o
                                         if p[n] != o[n]],
                        "unlayered": unlayered.get(run, 0), "orig_functions": len(o), "port_functions": len(p)})
    if known is not None:
        known.update(untils=untils, orders=orders)
    return entries


def port_functions(sc: dict, port_rows: list[tuple[int, str, str, int, int]], replay: dict | None,
                   excepted: set[str]) -> dict[str, list[tuple[str, int]]]:
    """[DR-1.0.1 #202] {run name: [(function, calls)] in first-execution order} of a port run's functions.tsv rows,
    the runs named from its replay.json's switches (or the rows' own modules without one), excepted names out."""
    if replay is not None:
        modules = [sc["exe"]] + [str(s.get("module")) for s in _records(replay, "switches")]
    else:
        by_run = {}
        for run, module, *_ in port_rows:
            by_run.setdefault(run, module)
        modules = [by_run[k] for k in sorted(by_run)]
    names = run_names(modules)
    index = {k: names[k] for k in range(len(names))} if replay is not None \
        else dict(zip(sorted({r[0] for r in port_rows}), names))
    port: dict[str, list[tuple[str, int]]] = {n: [] for n in names}
    for run, module, function, calls, first in sorted(port_rows, key=lambda r: (r[0], r[4])):
        name = index.get(run, f"{module}@{run}")
        if function not in excepted:
            port.setdefault(name, []).append((function, calls))
    return port


def port_run_names(sc: dict, folder: pathlib.Path, replay: dict | None, excepted: set[str]) -> dict[str, list[str]]:
    """[DR-1.0.1 #202] {run name: names in first-execution order} of <folder>/functions.tsv (CP_202 D-8); OSError
    when it is missing, ValueError when it is malformed."""
    return {run: list(_first_of(rows)) for run, rows in
            port_functions(sc, read_functions_tsv(folder / "functions.tsv"), replay, excepted).items()}


def _first_of(rows: list[tuple[str, int]]) -> dict[str, int]:
    """{name: calls} in the order of first execution, a repeated name keeping its first place."""
    out: dict[str, int] = {}
    for name, calls in rows:
        out.setdefault(name, calls)
    return out


def compare_exit(script: Script, orig: OrigRun | None, replay: dict | None) -> list[dict]:
    if script.end_kind != "exit":
        return []
    end = replay.get("end") if replay else None
    return [{"kind": "exit", "status": "pass" if end == "quit" else "fail", "end": end,
             "tick": replay.get("tick") if replay else None,
             "orig_bios_ticks": orig.bios_ticks if orig else None}]


# -- [DR-1.0.1 #378] the music comparison (TA-1.0.1.12 §4.8, §4.9, AD-13; CP_378 S2-S4, D-1-D-9) --------------------
MUSIC_HEADER = "run\tkind\tnumber\ttick\tstatus\tdata1\tdata2"
# which of number, tick, status, data1 and data2 each kind fills (TA-1.0.1.12 §4.8; CP_378 D-5)
MUSIC_FILLED = {"play": (True, False, False, False, False), "effect": (True, False, False, False, False),
                "event": (True, True, True, True, True), "end": (True, True, False, False, False),
                "stop": (True, True, False, False, False)}
SONG_FILE = re.compile(r"st([0-9]+)_gr1\.xmi")  # CP_378 D-7: song n - 1
SOUND_FILE = re.compile(r"([0-9]+)\.voc")       # sound n


@dataclasses.dataclass(frozen=True)
class MusicRow:
    """A row of music.tsv: its line number, run and kind, and its fields (None: empty)."""
    line: int
    run: int
    kind: str
    number: int | None
    tick: int | None
    status: int | None
    data1: int | None
    data2: int | None


def read_music_tsv(path: pathlib.Path) -> list[MusicRow]:
    """S2: the rows of a music.tsv; OSError when it is missing, ValueError (`line <n>: …`) when it is malformed."""
    data = path.read_bytes()
    bad = next((i for i, b in enumerate(data) if b >= 0x80 or b == 0x0D), None)
    if bad is not None:
        raise ValueError(f"line {data[:bad].count(10) + 1}: {'a CR' if data[bad] == 0x0D else 'not ASCII'}")
    text = data.decode("ascii")
    if not text.endswith("\n"):
        raise ValueError("no LF after the last line")
    lines = text[:-1].split("\n")
    if lines[0] != MUSIC_HEADER:
        raise ValueError(f"line 1: header {lines[0]!r}")
    rows, last = [], 0
    for n, line in enumerate(lines[1:], 2):
        f = line.split("\t")
        if len(f) != 7 or not re.fullmatch(r"[0-9]+", f[0]) or int(f[0]) < last or f[1] not in MUSIC_FILLED \
                or any(want != (v != "") or (v and not re.fullmatch(r"[0-9]+", v))
                       for want, v in zip(MUSIC_FILLED[f[1]], f[2:])):
            raise ValueError(f"line {n}: {line!r}")
        last = int(f[0])
        rows.append(MusicRow(n, last, f[1], *(int(v) if v else None for v in f[2:])))
    return rows


def _music_rows(rows) -> str:
    """Rows as `status data1 data2`, at most eight, or `none`."""
    rows = list(rows)
    if not rows:
        return "none"
    text = ", ".join(f"{s} {a} {b}" for s, a, b in rows[:8])
    return text + (f" and {len(rows) - 8} more" if len(rows) > 8 else "")


@dataclasses.dataclass
class SongExpect:
    """D-6: a song as xmi.py decodes it: each tick's Note Offs (a multiset) and its events in file order, its notes
    (start, end, Note Off row) and its end tick."""
    offs: dict
    events: dict
    notes: list
    end: int


def song_expect(install: pathlib.Path, song: int) -> SongExpect | str:
    """D-6: ST<song + 1>_GR1.XMI at --install's top level (case ignored), its first sequence; or why there is none."""
    name = f"ST{song + 1}_GR1.XMI"
    try:
        path = next((p for p in sorted(install.iterdir()) if p.name.upper() == name and p.is_file()), None)
    except OSError:
        path = None
    if path is None:
        return f"{name} is not in the installation"
    xmi = load_decomp().xmi
    try:
        seq = xmi.decode(str(path)).sequences[0]
    except Exception as exc:  # noqa: BLE001 - whatever xmi.py raises, the oracle cannot give the song
        return f"xmi.py refuses {name}: {exc}"
    offs: dict[int, collections.Counter] = {}
    events: dict[int, list[tuple[int, int, int]]] = {}
    notes: list[tuple[int, int, tuple[int, int, int]]] = []
    for ev in seq.events:
        if ev.status >= 0xF0:  # metas; a sysex never passes the port's xmi_parse
            continue
        data = bytes(ev.data)
        events.setdefault(ev.time, []).append((ev.status, data[0] if data else 0, data[1] if len(data) > 1 else 0))
        if ev.status & 0xF0 == 0x90:
            off = (0x80 | ev.status & 0x0F, data[0], 0)  # D-2
            offs.setdefault(ev.time + ev.dur, collections.Counter())[off] += 1
            notes.append((ev.time, ev.time + ev.dur, off))
    return SongExpect(offs, events, notes, xmi.end_time(seq))


def music_segments(rows: list[MusicRow]) -> list[dict]:
    """D-4: the segments of music.tsv's rows: each from its `play` to the first `stop` or `end` of its song, or to its
    run's last row (a run change cuts too). A row out of place fails the segment with its line: an `event`, `end` or
    `stop` row outside a segment is a failed segment of its own (close None), which takes the rows after it up to the
    next play or run."""
    segments: list[dict] = []
    cur: dict | None = None

    def new(r: MusicRow, problem: str | None = None) -> dict:
        return {"run": r.run, "song": r.number, "line": r.line, "close": None, "tick": None, "events": [], "last": 0,
                "problem": problem, "orphan": problem is not None, "stop_line": None}

    def finish(how: str | None) -> None:
        nonlocal cur
        if cur is not None:
            if cur["close"] is None and not cur["orphan"]:
                cur["close"] = how
                cur["tick"] = cur["events"][-1][0] if cur["events"] else None
            segments.append(cur)
        cur = None

    for r in rows:
        if cur is not None and r.run != cur["run"]:
            finish("cut")
        if r.kind == "effect":
            continue
        if r.kind == "play":
            if cur is not None and not cur["orphan"] and cur["problem"] is None:
                cur["problem"] = f"line {r.line}: play of song {r.number} before the segment's stop or end"
            finish("cut")
            cur = new(r)
            continue
        if cur is None:
            cur = new(r, f"line {r.line}: {r.kind} row outside a segment")
        if cur["orphan"]:
            if r.kind == "event":
                cur["events"].append((r.tick, (r.status, r.data1, r.data2), r.line))
            continue
        if r.number != cur["song"]:
            cur["problem"] = cur["problem"] or f"line {r.line}: {r.kind} row of song {r.number}"
            continue
        if r.tick < cur["last"]:
            cur["problem"] = cur["problem"] or f"line {r.line}: tick {r.tick} after tick {cur['last']}"
        cur["last"] = max(cur["last"], r.tick)
        if r.kind == "event":
            cur["events"].append((r.tick, (r.status, r.data1, r.data2), r.line))
        else:
            cur.update(close=r.kind, tick=r.tick, stop_line=r.line)
            finish(None)
    finish("cut")
    return segments


def check_segment(seg: dict, exp: SongExpect) -> str | None:
    """D-3: None when the segment's event rows are the song's through its close, else the first problem."""
    by_tick: dict[int, list[tuple[tuple[int, int, int], int]]] = {}
    for tick, row, line in seg["events"]:
        by_tick.setdefault(tick, []).append((row, line))
    how, close_tick, at = seg["close"], seg["tick"], seg["stop_line"]
    if how == "end":
        if close_tick != exp.end:
            return f"end at tick {close_tick} (line {at}), the song's end tick {exp.end}"
        through = exp.end
    elif how == "stop":
        if close_tick > exp.end:
            return f"stop at tick {close_tick} (line {at}), after the song's end tick {exp.end}: its end row is missing"
        through = close_tick - 1
    else:
        through = seg["events"][-1][0] if seg["events"] else -1
        if through >= exp.end:
            return (f"rows at tick {through} (line {seg['events'][-1][2]}), not before the song's end tick {exp.end}, "
                    "and no end row")
    ticks = sorted(t for t in set(by_tick) | set(exp.offs) | set(exp.events) if t <= through)
    for t in ticks:
        got = by_tick.get(t, [])
        offs = exp.offs.get(t, collections.Counter())
        events = exp.events.get(t, [])
        n = sum(offs.values())
        rows = [row for row, _ in got]
        if collections.Counter(rows[:n]) != offs or rows[n:] != events:
            where = f" (line {got[0][1]})" if got else ""
            want = _music_rows(sorted(offs.elements()))
            return f"tick {t}: rows {_music_rows(rows)}{where}; the song: Note Offs {want}, then {_music_rows(events)}"
    if how == "stop":
        want = collections.Counter(off for start, end, off in exp.notes if start < close_tick <= end)
        got_rows = [row for row, _ in by_tick.get(close_tick, [])]
        if collections.Counter(got_rows) != want:
            return (f"stop at tick {close_tick} (line {at}): rows {_music_rows(got_rows)}; the song's notes sounding: "
                    f"Note Offs {_music_rows(sorted(want.elements()))}")
    return None


def _run_modules(sc: dict, replay: dict | None, opens: list[str] | None) -> list[str]:
    """D-9: the runs' modules: the script's and the port's switches', then past them the recording's exec'd programs."""
    modules = [sc["exe"]] + ([str(s.get("module")) for s in _records(replay, "switches")] if replay is not None else [])
    programs = [sc["exe"]] + [re.split(r"[\\/]", (o[5:].split() or [""])[0])[-1].rsplit(".", 1)[0].upper()
                              for o in opens or [] if o.startswith("EXEC ")]
    return modules + programs[len(modules):]


def music_run_name(names: list[str], i: int) -> str:
    return names[i] if i < len(names) else f"run {i}"


def orig_starts(opens: list[str]) -> list[list[tuple[str, int]]]:
    """D-7: per program run (cut at each EXEC entry), the songs and sounds the recording opened; CREATE is no read."""
    runs: list[list[tuple[str, int]]] = [[]]
    for o in opens:
        if o.startswith("EXEC "):
            runs.append([])
            continue
        if o.startswith("CREATE "):
            continue
        base = re.split(r"[\\/]", o)[-1].lower()
        song, sound = SONG_FILE.fullmatch(base), SOUND_FILE.fullmatch(base)
        if song:
            runs[-1].append(("song", int(song.group(1)) - 1))
        elif sound:
            runs[-1].append(("sound", int(sound.group(1))))
    return runs


def port_starts(rows: list[MusicRow], run: int) -> list[tuple[str, int]]:
    """The port's play and effect rows of one run."""
    return [("song" if r.kind == "play" else "sound", r.number) for r in rows
            if r.run == run and r.kind in ("play", "effect")]


def named_starts(starts: list[tuple[str, int]]) -> tuple[list[str], dict[str, int]]:
    """D-8: a song start repeating the song started before it (effects between ignored) dropped and counted per
    song; each start then named `song <n>` or `sound <n>`, `#<c>` from its second start."""
    names: list[str] = []
    repeats: dict[str, int] = {}
    seen: dict[str, int] = {}
    last_song = None
    for kind, n in starts:
        if kind == "song":
            if n == last_song:
                repeats[str(n)] = repeats.get(str(n), 0) + 1
                continue
            last_song = n
        base = f"{kind} {n}"
        seen[base] = seen.get(base, 0) + 1
        names.append(base if seen[base] == 1 else f"{base} #{seen[base]}")
    return names, repeats


def compare_music(sc: dict, out: pathlib.Path, install: pathlib.Path, orig: OrigRun | None,
                  replay: dict | None) -> list[dict]:
    """D-1: the `events` and `places` entries of kind `music`."""
    events = {"kind": "music", "name": "events", "status": "unavailable", "reason": None, "segments": None}
    places = {"kind": "music", "name": "places", "status": "unavailable", "reason": None, "runs": None, "notes": []}
    rows: list[MusicRow] | None = None
    malformed = None
    try:
        rows = read_music_tsv(out / "music.tsv")
    except OSError:
        events["reason"] = "no music.tsv"
    except ValueError as exc:
        malformed = f"music.tsv is malformed: {exc}"
        events.update(status="fail", reason=malformed)
    opens = orig.opens if orig is not None else None
    names = run_names(_run_modules(sc, replay, opens))
    if rows is not None:
        check_events(events, rows, install, names)
    if orig is None:
        places["reason"] = "no original run"
    elif opens is None:
        places["reason"] = "the recording lists no file opens"
    elif malformed is not None:
        places.update(status="fail", reason=malformed)
    elif rows is None:
        places["reason"] = "no music.tsv"
    else:
        recorded = orig_starts(opens)
        count = 1 + len(_records(replay, "switches")) if replay is not None else max([0] + [r.run for r in rows]) + 1
        check_places(places, recorded, rows, max(count, len(recorded)), names)
    return [events, places]


def check_events(e: dict, rows: list[MusicRow], install: pathlib.Path, names: list[str]) -> None:
    """S3, D-3-D-6: each segment against its song; `unavailable` when no song started (D-5)."""
    found = music_segments(rows)
    if not found:
        e["reason"] = "no song started"
        return
    expects: dict[int, SongExpect | str] = {}
    segments = []
    for seg in found:
        problem = seg["problem"]
        if problem is None:
            if seg["song"] not in expects:
                expects[seg["song"]] = song_expect(install, seg["song"])
            exp = expects[seg["song"]]
            problem = exp if isinstance(exp, str) else check_segment(seg, exp)
        segments.append({"run": music_run_name(names, seg["run"]), "song": seg["song"], "line": seg["line"],
                         "close": seg["close"], "tick": seg["tick"], "rows": len(seg["events"]),
                         "status": "fail" if problem else "pass", "problem": problem})
    e.update(status="fail" if any(s["status"] == "fail" for s in segments) else "pass", segments=segments)


def check_places(e: dict, orig_runs: list[list[tuple[str, int]]], rows: list[MusicRow], count: int,
                 names: list[str]) -> None:
    """S4, D-7-D-9: per program run, by index, the recording's starts against the port's."""
    runs = []
    for i in range(count):
        name = music_run_name(names, i)
        o, o_repeats = named_starts(orig_runs[i] if i < len(orig_runs) else [])
        p, p_repeats = named_starts(port_starts(rows, i))
        for song in sorted(set(o_repeats) | set(p_repeats), key=int):
            if o_repeats.get(song, 0) != p_repeats.get(song, 0):
                e["notes"].append(f"{name}: song {song} restarted {p_repeats.get(song, 0)} times, the original "
                                  f"{o_repeats.get(song, 0)}")
        missing = [n for n in o if n not in p]
        extra = [n for n in p if n not in o]
        differences = order_differences([n for n in o if n in p], [n for n in p if n in o])
        runs.append({"run": name, "status": "fail" if missing or extra or differences else "pass", "orig": o,
                     "port": p, "missing": missing, "extra": extra, "differences": differences,
                     "repeats": {"orig": o_repeats, "port": p_repeats}})
    e.update(status="fail" if any(r["status"] == "fail" for r in runs) else "pass", runs=runs)


# -- [DR-1.0.1 #202] frame-count differences (U§4.11, AD-26; TA-1.0.1.1 §4.10; CP_202 D-4-D-9) ----------------------
def frames_candidates(comparisons: list[dict]) -> list[dict]:
    """D-4: a shot still failing on pixels alone (window not null, window 0 included), the savediff entry failing
    on its problems, a functions entry with a run failing; [#378] the music `places` entry failing with its runs
    (CP_378 D-10; `events` never: it does not depend on frames)."""
    return [e for e in comparisons
            if (e["kind"] == "shot" and e["window"] is not None and e["status"] == "fail")
            or (e["kind"] == "savediff" and e["status"] == "fail" and e["problems"] is not None)
            or (e["kind"] == "functions" and e["run"] is not None and e["status"] == "fail")
            or (e["kind"] == "music" and e["name"] == "places" and e["status"] == "fail"
                and e.get("runs") is not None)]  # [DR-1.0.1 #378]


def frames_script(text: str, n: int) -> str:
    """The main replay.txt with `frames <n>` right after its `clock` line."""
    lines: list[str] = []
    for line in text.splitlines():
        lines.append(line)
        if line.startswith("clock "):
            lines.append(f"frames {n}")
    return "\n".join(lines) + "\n"


def run_frames(sc: dict, text: str, out: pathlib.Path, port: pathlib.Path, install: pathlib.Path,
               timeout: float) -> list[dict]:
    """D-4: <out>/frames/ removed, then for each n of FRAME_TIMES <out>/frames/<n>/ with its script, fresh stores,
    the port run as step 5 and step 6's layout whatever its exit; [{n, dir, result, replay}]."""
    root = out / "frames"
    _remove(root)
    runs = []
    for n in FRAME_TIMES:
        folder = root / str(n)
        folder.mkdir(parents=True)
        (folder / "replay.txt").write_bytes(frames_script(text, n).encode("ascii"))
        prepare_sandbox(sc, install, folder)
        before = stores_manifest(folder / "sandbox")
        result = run_port(port, folder, install, timeout)
        replay = read_replay(folder)
        lay_out(sc, folder, before, replay)
        runs.append({"n": n, "dir": folder, "result": result, "replay": replay})
    return runs


def _flush_sum(replay: dict, t: int | None) -> int | None:
    """The keys replay.json's `flushes` removed (records at tick <= t when t is given); None for a malformed record."""
    items = replay.get("flushes")
    total = 0
    for r in items if isinstance(items, list) else []:
        if not (isinstance(r, dict) and _is_int(r.get("tick")) and _is_int(r.get("keys"))):
            return None
        if t is None or r["tick"] <= t:
            total += r["keys"]
    return total


def switches_before(replay: dict, t: int | None) -> list[dict]:
    """[DR-1.0.1 #289] replay.json's switches below tick t (all of them when t is None), as frames_evidence counts
    them: for the main run, their number is a shot's module run."""
    return [s for s in _records(replay, "switches") if t is None or (_is_int(s.get("tick")) and s["tick"] < t)]


# [DR-1.0.1 #289] TA-1.0.1.1 §4.10 The main run's path (CP_289 S2, D-1, D-2)
def read_run_functions(path: pathlib.Path) -> dict[int, list[str]] | str:
    """{run: every function of its rows in first-execution order} of a functions.tsv, or why it cannot be read."""
    try:
        rows = read_functions_tsv(path)
    except OSError:
        return "functions.tsv is missing"
    except ValueError as exc:
        return f"functions.tsv is malformed: {exc}"
    out: dict[int, list[str]] = {}
    for run, _, function, _, _ in sorted(rows, key=lambda r: (r[0], r[4])):
        out.setdefault(run, []).append(function)
    return out


def left_path(main: dict[int, list[str]] | str, other: dict[int, list[str]] | str, k: int, names: list[str],
              allowed: Sequence[str] = ()) -> str | None:
    """None when a frames run (other) kept the main run's path through module run k: in each run 0 ... k it ran every
    function the main run ran, but for the allowed names in run k; else why not. names: the main run's run names."""
    if isinstance(main, str):
        return f"the main run's {main}"
    if isinstance(other, str):
        return other
    lost = [(run, f) for run in range(k + 1) for f in dict.fromkeys(main.get(run, []))
            if f not in other.get(run, []) and not (run == k and f in allowed)]
    if not lost:
        return None
    run, first = lost[0]
    return (f"left the main run's path: {names[run]} never ran {first}"
            + (f" and {len(lost) - 1} more" if len(lost) > 1 else ""))


def frames_evidence(main: dict, run: dict, t: int | None) -> str | None:
    """D-5: None when the frames run is evidence for a shot at tick t (or for the files and functions, t None),
    else why not. [DR-1.0.1 #289] The main run's path, left_path, is the callers' last test."""
    result, replay = run["result"], run["replay"]
    if result.timed_out:
        return "timed out"
    if result.exit_code == 3:
        return "exited 3"
    if replay is None:
        return "left no replay.json"
    ms, fs = switches_before(main, t), switches_before(replay, t)
    mm, fm = [str(s.get("module")) for s in ms], [str(s.get("module")) for s in fs]
    if mm != fm:
        return f"switches to {', '.join(fm) or 'none'} against {', '.join(mm) or 'none'}"
    for i, (a, b) in enumerate(zip(ms, fs), 1):  # TA-1.0.1.1 §4.10 Frames runs as amended for #202 (review F2)
        sync, tick = a.get("sync"), a.get("tick")
        if _is_int(sync) and _is_int(tick) and tick <= sync and not (_is_int(b.get("tick")) and b["tick"] <= sync):
            return f"switch {a.get('n', i)} at {b.get('tick')} after its sync {sync}"
    a, b = _flush_sum(main, t), _flush_sum(replay, t)  # TA-1.0.1.1 §4.10 Frames runs as amended for #201
    if a is None or b is None:
        return "a flushes record lacks an integer tick or keys"
    if a != b:
        return f"flushes removed {b} keys, the main run {a}"
    if t is None and replay.get("end") != main.get("end"):
        return f"end {replay.get('end')} against {main.get('end')}"
    return None


def frames_picture(run: dict, name: str, t: int):
    """D-5: (RGB, None) of a frames run's picture of the shot, or (None, why it is no evidence)."""
    rec = {r.get("name"): r for r in _records(run["replay"], "shots")}.get(name)  # the last of a name
    if not rec or rec.get("ok") is not True or rec.get("tick") != t:
        return None, f"no ok record at tick {t}"
    png, idx, pal = (run["dir"] / "shots" / f"{name}{ext}" for ext in (".png", ".idx", ".pal"))
    if not (png.is_file() and idx.is_file() and pal.is_file()):
        return None, "its picture is not consistent"
    rgb = _rgb(png)
    if rgb.shape != (200, 320, 3) or not _consistent(rgb, idx, pal):
        return None, "its picture is not consistent"
    return rgb, None


def read_presents(path: pathlib.Path) -> list[tuple[str, object]]:
    """TA-1.0.1.1 §4.7's presents.tsv as [("rect", (x, y, w, h)) | ("shot", name)] in file order; ValueError when
    malformed, OSError when unreadable."""
    lines = path.read_bytes().decode("ascii").splitlines()
    if not lines or lines[0] != PRESENTS_HEADER:
        raise ValueError(f"header {lines[0] if lines else ''!r}")
    rows: list[tuple[str, object]] = []
    for n, line in enumerate(lines[1:], 2):
        f = line.split("\t")
        if len(f) == 7 and re.fullmatch(r"[0-9]+", f[0]) and f[1] == "rect" and f[6] == "" \
                and all(re.fullmatch(r"-?[0-9]+", v) for v in f[2:6]):
            rows.append(("rect", tuple(int(v) for v in f[2:6])))
        elif len(f) == 7 and re.fullmatch(r"[0-9]+", f[0]) and f[1] == "shot" and f[2:6] == ["", "", "", ""]:
            rows.append(("shot", unescape(f[6])))
        else:
            raise ValueError(f"line {n}: {line!r}")
    return rows


def shot_labels(rows: list[tuple[str, object]], name: str):
    """D-6: each pixel's rectangle, the index of the last `rect` row over it before the name's last `shot` row
    (-1: "none"), or None without a `shot` row of the name."""
    import numpy as np  # noqa: PLC0415
    last = max((i for i, (kind, v) in enumerate(rows) if kind == "shot" and v == name), default=None)
    if last is None:
        return None
    labels = np.full((200, 320), -1, dtype=np.int64)
    for i, (kind, v) in enumerate(rows[:last]):
        if kind == "rect":
            x, y, w, h = v
            x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, 320), min(y + h, 200)
            if x1 > x0 and y1 > y0:
                labels[y0:y1, x0:x1] = i
    return labels


def _no_evidence(why: list[str]) -> str:
    return f"; no evidence: {'; '.join(why)}" if why else ""


def _unsettled(e: dict, why: str) -> None:
    """D-6, D-9: an entry the rule does not settle keeps its status; its reason gains `frame-count: <why>`."""
    e["reason"] = f"{e['reason']}; frame-count: {why}" if e.get("reason") else f"frame-count: {why}"


def settle_frames_shot(e: dict, out: pathlib.Path, orig: OrigRun, runs: list[dict], main: dict, presents,
                       timing: pathlib.Path | None, timing_records: dict, path) -> None:
    """D-6: the region from the evidential frames runs' pictures, then k = 0 (the main picture) and, when the timing
    run ran for the shot and its guard held, k = 1 ... K; the first k whose differences all lie in it passes.
    [DR-1.0.1 #289] path(run, module run): check_frames' test of the main run's path, after the picture's."""
    import numpy as np  # noqa: PLC0415
    name, t = e["name"], e["tick"]
    if isinstance(presents, str):
        _unsettled(e, presents)
        return
    labels = shot_labels(presents, name)
    if labels is None:
        _unsettled(e, f"no shot row for {name}")
        return
    picture = _rgb(out / "shots" / f"{name}.png")
    changed = np.zeros((200, 320), dtype=bool)
    why: list[str] = []
    for run in runs:
        reason = frames_evidence(main, run, t)
        rgb = None
        if reason is None:
            rgb, reason = frames_picture(run, name, t)
        if reason is None:  # [DR-1.0.1 #289] through the shot's module run
            reason = path(run, len(switches_before(main, t)))
        if reason is not None:
            why.append(f"{run['n']}: {reason}")
            continue
        changed |= (rgb != picture).any(axis=2)
    if len(why) == len(runs):
        _unsettled(e, f"no frames run's picture ({'; '.join(why)})")
        return
    region = np.isin(labels, np.unique(labels[changed]))
    size = int(region.sum())
    original = _rgb(orig.folder / "shots" / f"{name}.png")
    window = e["window"] if timing is not None and e["window"] > 0 and timing_guard(e, out, timing) else 0
    pixels: list[int] = []

    def inside_region(rgb) -> bool:
        differs = (rgb != original).any(axis=2)
        pixels[:] = [int(differs.sum())]
        return not (differs & ~region).any()

    for k in range(window + 1):
        if not (inside_region(picture) if k == 0 else timing_candidate(timing, timing_records, t - k, inside_region)):
            continue
        d = pixels[0]
        e.update(status="pass", frames={"k": k, "pixels": d, "region": size},
                 reason=f"frame-count-only: {d} pixels of the picture {k} ticks earlier differ, all in the "
                        f"frame-dependent region of {size} pixels" + _no_evidence(why))  # [DR-1.0.1 #289]
        return
    _unsettled(e, f"no picture 0-{window} ticks earlier differs only in the frame-dependent region of {size} pixels"
                  + _no_evidence(why))


def _sandbox_changes(folder: pathlib.Path) -> list[dict] | None:
    """meta.json's sandbox.changes as savediff.check reads them, or None."""
    try:
        changes = json.loads((folder / "meta.json").read_text(encoding="utf-8"))["sandbox"]["changes"]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    return [c for c in changes if isinstance(c, dict)] if isinstance(changes, list) else None


def _field_pattern(path: str) -> re.Pattern:
    """savediff's `*` rule for a field path (its _pattern)."""
    return re.compile("^" + re.escape(path).replace(r"\*", ".*") + "$")


def savediff_problems(spec: dict, out: pathlib.Path) -> list[tuple[str, int | None, str]]:
    """D-7: (problem, pair index or None, the field, file or pattern) of each problem savediff.check counts; ValueError
    when they cannot be re-derived."""
    sd = load_decomp().sd
    problems: list[tuple[str, int | None, str]] = []
    if spec["files"] is not None:
        changes = _sandbox_changes(out)
        if changes is None:
            raise ValueError("no sandbox.changes in the main run's meta.json")
        stray, unused = sd.files_check(spec["files"], changes)
        problems += [("unexpected file", None, n) for n in stray] + [("missing file", None, p) for p in unused]
    for i, pair in enumerate(spec["pairs"]):
        try:
            changes = sd.diff(str(out / pair["a"]), str(out / pair["b"]))
        except Exception as exc:  # noqa: BLE001 - any decoder's exception: not re-derivable
            raise ValueError(f"the pair {pair['a']} {pair['b']} cannot be read ({type(exc).__name__}: {exc})") from exc
        r = sd.check_pair(pair["rules"], changes)
        for problem, key in (("unexpected", "unexpected"), ("wrong", "wrong"), ("changed", "same_broken"),
                             ("missing", "missing")):
            problems += [(problem, i, item[0]) for item in r[key]]
    return problems


def settle_frames_savediff(e: dict, expect: pathlib.Path, out: pathlib.Path, runs: list[dict], main: dict,
                           path) -> None:
    """D-7: the entry passes when each problem differs between the main run and an evidential frames run.
    [DR-1.0.1 #289] path: as settle_frames_shot's, through the main run's last module run."""
    sd = load_decomp().sd
    try:
        spec = sd.load_spec(str(expect))
        problems = savediff_problems(spec, out)
    except Exception as exc:  # noqa: BLE001 - a SpecError or any decoder's exception
        _unsettled(e, f"cannot re-derive the problems: {exc}")
        return
    if len(problems) != e["problems"]:
        _unsettled(e, f"cannot re-derive the problems: {len(problems)} against {e['problems']}")
        return
    kinds = {c.get("path"): c.get("kind") for c in _sandbox_changes(out) or []}
    shown: dict[int, int] = {}
    why: list[str] = []
    for run in runs:
        reason = frames_evidence(main, run, None) or path(run, len(switches_before(main, None)))  # [DR-1.0.1 #289]
        if reason is not None:
            why.append(f"{run['n']}: {reason}")
            continue
        listed: list[set[str]] = []
        for pair in spec["pairs"]:
            paths: set[str] = set()
            for p in (pair["a"], pair["b"]):
                if not inside(out / p, out):  # a ../orig/ file is never port-side
                    continue
                rel = os.path.relpath(os.path.abspath(out / p), os.path.abspath(out))
                try:
                    paths |= {c[0] for c in sd.diff(str(out / rel), str(run["dir"] / rel))}
                except Exception:  # noqa: BLE001, S112 - an unreadable frames-run file shows nothing
                    continue
            listed.append(paths)
        changes = _sandbox_changes(run["dir"])
        frames_kinds = None if changes is None else {c.get("path"): c.get("kind") for c in changes}
        for i, (problem, pair, item) in enumerate(problems):
            if i in shown:
                continue
            if problem == "unexpected file":
                differs = frames_kinds is not None and frames_kinds.get(item) != kinds.get(item)
            elif problem == "missing file":
                differs = frames_kinds is not None and any(
                    isinstance(p, str) and fnmatch.fnmatchcase(p.upper(), item.upper()) for p in frames_kinds)
            elif problem == "missing":
                differs = any(_field_pattern(item).match(p) for p in listed[pair])
            else:
                differs = item in listed[pair]
            if differs:
                shown[i] = run["n"]
    if len(why) == len(runs):
        _unsettled(e, f"no frames run is evidence ({'; '.join(why)})")
        return
    left = [p for i, p in enumerate(problems) if i not in shown]
    if left:
        _unsettled(e, f"{len(left)} of {len(problems)} problems differ in no frames run, first {left[0][0]} "
                      f"{left[0][2]}" + _no_evidence(why))
        return
    e.update(status="pass", reason=f"frame-count-only: {len(problems)} problems, each differing in a frames run"
                                   + _no_evidence(why),  # [DR-1.0.1 #289]
             frames=[{"problem": problem, "pair": None if pair is None else
                      f"{spec['pairs'][pair]['a']} {spec['pairs'][pair]['b']}", "item": item, "n": shown[i]}
                     for i, (problem, pair, item) in enumerate(problems)])


# [DR-1.0.1 #289] TA-1.0.1.1 §4.10 Order differences, Report (CP_289 S3): the order difference by difference
def moves_across(name: str, shared: tuple[list[str], list[str]], other: list[str]) -> bool:
    """True when a frames run's order (other) settles the difference whose moved name is name: it ran name and has it
    on the other side of one of its passed names, which it ran too, than the main run has."""
    if name not in other:
        return False
    before_orig, before_main = (set(order[:order.index(name)]) for order in shared)
    before = set(other[:other.index(name)])
    return any(x in other and (x in before) != (x in before_main) for x in before_orig ^ before_main)


def _order_of(differences: list[dict]) -> list[str]:
    return [f"the order of {d['name']} at {d['position']}" for d in differences if d["n"] is None]


def settle_frames_functions(entries: list[dict], sc: dict, runs: list[dict], main: dict, excepted: set[str],
                            orders: dict[str, tuple[list[str], list[str]]], names: list[str], path) -> None:
    """D-8: each missing name, extra name and order difference settled by any evidential frames run. [DR-1.0.1 #289]
    orders: compare_functions' shared orders; names: the main run's run names; path: as settle_frames_shot's, through
    the entry's module run (the last one for a run the port lacks), its extra names allowed there."""
    for e in entries:
        k = names.index(e["run"]) if e["run"] in names else len(names) - 1
        lists: list[tuple[int, list[str]]] = []
        why: list[str] = []
        for run in runs:
            reason = frames_evidence(main, run, None) or path(run, k, e["extra"])
            if reason is not None:
                why.append(f"{run['n']}: {reason}")
                continue
            lists.append((run["n"], port_run_names(sc, run["dir"], run["replay"], excepted).get(e["run"], [])))
        missing = [{"name": m, "n": next((n for n, ls in lists if m in ls), None)} for m in e["missing"]]
        extra = [{"name": x, "n": next((n for n, ls in lists if x not in ls), None)} for x in e["extra"]]
        for d in e["differences"]:
            d["n"] = next((n for n, ls in lists if moves_across(d["name"], orders[e["run"]], ls)), None)
        unordered = _order_of(e["differences"])
        if not lists:
            _unsettled(e, f"no frames run is evidence ({'; '.join(why)})"
                       + (f" for {', '.join(unordered)}" if unordered else ""))
            continue
        left = [f"missing {m['name']}" for m in missing if m["n"] is None]
        left += [f"extra {x['name']}" for x in extra if x["n"] is None]
        left += unordered
        if left:
            _unsettled(e, f"no frames run settles {', '.join(left)}" + _no_evidence(why))
            continue
        e.update(status="pass", frames={"missing": missing, "extra": extra},
                 reason=f"frame-count-only: {len(missing)} missing, {len(extra)} extra, {len(e['differences'])} order "
                        "differences; each settled by a frames run" + _no_evidence(why))


# [DR-1.0.1 #378] TA-1.0.1.12 §4.9 Frame counts (CP_378 S6, D-10)
def frames_starts(folder: pathlib.Path, i: int) -> list[str] | str:
    """A frames run's named starts of program run i (D-8), or why its music.tsv is no evidence."""
    try:
        rows = read_music_tsv(folder / "music.tsv")
    except OSError:
        return "music.tsv is missing"
    except ValueError as exc:
        return f"music.tsv is malformed: {exc}"
    return named_starts(port_starts(rows, i))[0]


def settle_frames_places(e: dict, runs: list[dict], main: dict, names: list[str], path) -> None:
    """D-10: per failing program run i, each frames run's evidence as a functions entry's (frames_evidence, then the
    main run's path through module run i, the main run's last when the port lacks run i; no names allowed), its
    starts of run i from its music.tsv; each missing start settled by a run that has it, each extra one by a run that
    lacks it, each order difference by moves_across over run i's shared orders. e["frames"] holds each item's n."""
    frames: dict[str, list[dict]] = {"missing": [], "extra": []}
    why: list[str] = []
    left: list[str] = []
    evidential = False
    for i, r in enumerate(e["runs"]):
        if r["status"] != "fail":
            continue
        k = i if i < len(names) else len(names) - 1
        lists: list[tuple[int, list[str]]] = []
        for run in runs:
            reason = frames_evidence(main, run, None) or path(run, k)
            starts = frames_starts(run["dir"], i) if reason is None else reason
            if isinstance(starts, str):
                why.append(f"{run['n']}: {starts}")
                continue
            lists.append((run["n"], starts))
        evidential = evidential or bool(lists)
        shared = ([n for n in r["orig"] if n in r["port"]], [n for n in r["port"] if n in r["orig"]])
        for m in r["missing"]:
            frames["missing"].append({"run": r["run"], "name": m, "n": next((n for n, ls in lists if m in ls), None)})
        for x in r["extra"]:
            frames["extra"].append({"run": r["run"], "name": x, "n": next((n for n, ls in lists if x not in ls), None)})
        for d in r["differences"]:
            d["n"] = next((n for n, ls in lists if moves_across(d["name"], shared, ls)), None)
        for kind in ("missing", "extra"):
            left += [f"{r['run']} {kind} {x['name']}" for x in frames[kind] if x["run"] == r["run"] and x["n"] is None]
        left += [f"{r['run']} {o}" for o in _order_of(r["differences"])]
    why = list(dict.fromkeys(why))
    e["frames"] = frames
    if not evidential:
        _unsettled(e, f"no frames run is evidence ({'; '.join(why)})")
        return
    if left:
        _unsettled(e, f"no frames run settles {', '.join(left)}" + _no_evidence(why))
        return
    count = sum(len(r["differences"]) for r in e["runs"])
    e.update(status="pass", reason=f"frame-count-only: {len(frames['missing'])} missing, {len(frames['extra'])} extra, "
                                   f"{count} order differences; each settled by a frames run" + _no_evidence(why))


def check_frames(sc: dict, expect: pathlib.Path, comparisons: list[dict], text: str, out: pathlib.Path,
                 orig: OrigRun | None, replay: dict | None, port: pathlib.Path, install: pathlib.Path, timeout: float,
                 install_ok: bool, timing: dict | None, excepted: set[str],
                 orders: dict[str, tuple[list[str], list[str]]]) -> list[dict] | None:
    """D-4: the frames runs when an entry is a candidate, the original's run is used, the main run left its
    replay.json and the installation is unchanged; each candidate settled or given its reason. Returns
    compare.json's `frames`, or None when no frames run ran. [DR-1.0.1 #289] orders: compare_functions'."""
    candidates = frames_candidates(comparisons)
    if not candidates or orig is None or replay is None or not install_ok:
        return None
    runs = run_frames(sc, text, out, port, install, timeout)
    timing_dir, timing_records = None, {}
    if timing is not None and not timing["timed_out"] and timing["exit_code"] != 3 and timing["replay"]:
        timing_dir = out / "timing"
        timing_records = {r.get("name"): r for r in _records(read_replay(timing_dir), "shots")}
    # [DR-1.0.1 #289] the main run's path
    names = run_names([sc["exe"]] + [str(s.get("module")) for s in switches_before(replay, None)])
    own = read_run_functions(out / "functions.tsv")
    ran = {r["n"]: read_run_functions(r["dir"] / "functions.tsv") for r in runs}

    def path(run: dict, k: int, allowed: Sequence[str] = ()) -> str | None:
        return left_path(own, ran[run["n"]], k, names, allowed)

    presents = None
    functions = []
    for e in candidates:
        if e["kind"] == "shot":
            if presents is None:
                try:
                    presents = read_presents(out / "presents.tsv")
                except OSError:
                    presents = "presents.tsv is missing"
                except ValueError as exc:
                    presents = f"presents.tsv is malformed: {exc}"
            settle_frames_shot(e, out, orig, runs, replay, presents, timing_dir, timing_records, path)
        elif e["kind"] == "savediff":
            settle_frames_savediff(e, expect, out, runs, replay, path)
        elif e["kind"] == "music":  # [DR-1.0.1 #378] CP_378 D-10
            settle_frames_places(e, runs, replay, names, path)
        else:
            functions.append(e)
    if functions:
        settle_frames_functions(functions, sc, runs, replay, excepted, orders, names, path)
    return [{"n": r["n"], "exit_code": r["result"].exit_code, "timed_out": r["result"].timed_out,
             "replay": r["replay"] is not None, "end": r["replay"].get("end") if r["replay"] else None,
             "path": path(r, len(names) - 1)} for r in runs]  # [DR-1.0.1 #289] path


def describe_order(e: dict) -> str:
    """[DR-1.0.1 #289] A functions entry's order lines, after its own line; none for an unavailable entry, whose
    reason stands for each."""
    if e["status"] == "unavailable":
        return ""
    return "".join(f"\n  order {d['position']} {d['name']}: "
                   + ("not settled" if d["n"] is None else f"frames run {d['n']}") for d in e["differences"])


# [DR-1.0.1 #378] CP_378 D-11: the music entries' lines
def describe_music(e: dict) -> str:
    name, status = e["name"], e["status"]
    if name == "events":
        segments = e["segments"]
        if segments is None:
            return f"music events: {status} ({e['reason']})"
        if status == "pass":
            closes = [s["close"] for s in segments]
            return (f"music events: pass ({len(segments)} segments: {closes.count('end')} ended, "
                    f"{closes.count('stop')} stopped, {closes.count('cut')} cut; "
                    f"{sum(s['rows'] for s in segments)} event rows)")
        failing = [s for s in segments if s["status"] == "fail"]
        return f"music events: fail ({len(failing)} of {len(segments)} segments differ)" + "".join(
            f"\n  {s['run']} song {s['song']} (line {s['line']}): {s['problem']}" for s in failing)
    runs = e["runs"]
    if runs is None:
        return f"music places: {status} ({e['reason']})"
    notes = "".join(f"; note: {n}" for n in e["notes"])
    if status == "pass" and e.get("frames") is None:
        return f"music places: pass ({len(runs)} runs, {sum(len(r['port']) for r in runs)} starts{notes})"
    if status == "pass":
        head = f"music places: pass ({e['reason']}{notes})"
    else:
        why = f"; {e['reason']}" if e.get("reason") else ""
        head = (f"music places: fail ({sum(len(r['missing']) for r in runs)} missing, "
                f"{sum(len(r['extra']) for r in runs)} extra, {sum(len(r['differences']) for r in runs)} order "
                f"differences in {sum(1 for r in runs if r['status'] == 'fail')} of {len(runs)} runs{notes}{why})")
    settled = {(kind, x["run"], x["name"]): x["n"] for kind in ("missing", "extra")
               for x in (e.get("frames") or {}).get(kind, [])}

    def verdict(n: int | None) -> str:
        return "not settled" if n is None else f"frames run {n}"

    lines = []
    for r in runs:
        lines += [f"  {r['run']} {kind} {x}: {verdict(settled.get((kind, r['run'], x)))}"
                  for kind in ("missing", "extra") for x in r[kind]]
        lines += [f"  {r['run']} order {d['position']} {d['name']}: {verdict(d['n'])}" for d in r["differences"]]
    return "\n".join([head] + lines)


def describe(e: dict) -> str:
    kind, status = e["kind"], e["status"]
    if kind == "music":  # [DR-1.0.1 #378]
        return describe_music(e)
    if e.get("frames") is not None:  # [DR-1.0.1 #202] CP_202 D-9: a frame-count pass, its reason the evidence
        if kind == "functions":  # [DR-1.0.1 #289] its order lines
            return f"functions {e['run']}: {status} ({e['reason']})" + describe_order(e)
        return f"{kind} {e['name']}: {status} ({e['reason']})"
    if kind == "shot":
        if e["differing"] is not None:
            # [DR-1.0.1 #114] D-4: a timing pass, or a checked failure with its reason after the pixels
            if e.get("offset") is not None:
                return (f"shot {e['name']}: {status} (timing-only: {e['differing']} pixels differ at tick "
                        f"{e['tick']}, the original's picture {e['offset']} ticks earlier)")
            where = f", first at {e['first']['x']},{e['first']['y']}" if e["first"] else ""
            why = f"; {e['reason']}" if e["reason"] else ""
            return f"shot {e['name']}: {status} ({e['differing']} pixels differ{where}{why})"
        return f"shot {e['name']}: {status} ({e['reason']})"
    if kind == "savediff":
        if e["problems"] is None:
            return f"savediff {e['name']}: {status} ({e['reason']})"
        why = f"; {e['reason']}" if e["reason"] else ""  # [DR-1.0.1 #202] D-9: an unsettled entry's reason
        return f"savediff {e['name']}: {status} ({e['problems']} problems{why})"
    if kind == "functions":
        if e["run"] is None:
            return f"functions: {status} ({e['reason']})"
        why = f"; {e['reason']}" if e.get("reason") else ""  # [DR-1.0.1 #202] D-9
        return (f"functions {e['run']}: {status} ({len(e['missing'])} missing, {len(e['extra'])} extra, "
                f"{len(e['differences'])} order differences; "  # [DR-1.0.1 #289] and its order lines
                f"{len(e['calls_differ'])} call counts differ, {e['unlayered']} unlayered{why})" + describe_order(e))
    orig = "none" if e["orig_bios_ticks"] is None else e["orig_bios_ticks"]
    return f"exit: {status} (end {e['end']}, tick {e['tick']}, original bios_ticks {orig})"


# -- the command line --------------------------------------------------------------------------------
def _seconds(text: str) -> float:
    try:
        v = float(text)
    except ValueError:
        v = math.nan
    if not (math.isfinite(v) and v > 0):
        raise argparse.ArgumentTypeError(f"not a positive number of seconds: {text!r}")
    return v


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="port_scenario", description=__doc__.split("\n\n")[0])
    # [DR-1.0.1 #114] CP_114 D-10: exactly one of a scenario and --suite
    p.add_argument("scenario", nargs="?", help="an SJ_decomp scenario file (tools/scenarios/<name>.txt)")
    p.add_argument("--suite", nargs="*", metavar="NAME",
                   help="replay every scenario with an accepted recording (or the named ones)")
    p.add_argument("--out", help="output folder (default tmp/oracle/<name>/port; with --suite tmp/oracle/suite)")
    p.add_argument("--orig", help="the original's --fast run (default tmp/oracle/<name>/orig)")
    p.add_argument("--no-orig", action="store_true", help="never run the original")
    p.add_argument("--traced", help="the original's traced run (default <SJ_decomp>/traces/p701/<name>)")
    p.add_argument("--port", help="the port (default build/msvc-debug/bin/sjport.exe)")
    p.add_argument("--install", help="the installation (default <SJ_decomp>/work/game/SPELLJAM)")
    p.add_argument("--except", dest="except_file", help="function names left out of the functions comparison")
    p.add_argument("--no-run", action="store_true", help="convert and prepare only: run neither program")
    p.add_argument("--timeout", type=_seconds, default=600.0, help="seconds before the port is killed (600)")
    return p


def read_except(path: pathlib.Path) -> set[str]:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as exc:
        raise SetupError(f"--except {path}: {exc}") from exc
    return {s for s in (line.strip() for line in text.splitlines()) if s and not s.startswith("#")}


def run(args: argparse.Namespace, sink: dict | None = None) -> int:
    """One scenario; [DR-1.0.1 #114] sink, when given, receives `out` and the `report` (the suite's)."""
    d = load_decomp()
    scenario = _abs(args.scenario)
    sc = load_scenario(scenario)
    name = sc["name"]
    out = _abs(args.out) if args.out else REPO / "tmp" / "oracle" / name / "port"
    orig = _abs(args.orig) if args.orig else REPO / "tmp" / "oracle" / name / "orig"
    traced = _abs(args.traced) if args.traced else SJ_DECOMP / "traces" / "p701" / name
    port = _abs(args.port) if args.port else REPO / "build" / "msvc-debug" / "bin" / "sjport.exe"
    install = _abs(args.install) if args.install else SJ_DECOMP / "work" / "game" / "SPELLJAM"
    original = _abs(d.rg.ORIGINAL)
    check_paths(original, install, out, orig, traced)
    check_names(sc)
    cut = find_cut(sc)

    orig_run = None
    if (orig / "meta.json").is_file():
        orig_run = load_orig(orig, sc)
    elif not (args.no_run or args.no_orig):
        if inside(orig, SJ_DECOMP) or inside(orig, original):
            raise SetupError(f"--orig must lie outside SJ_decomp to run the original into it: {orig}")
        code = run_original(scenario, orig)
        if code != 0:
            raise SetupError(f"the original's --fast run into {orig} exited {code}")
        if not (orig / "meta.json").is_file():
            raise SetupError(f"the original's --fast run wrote no {orig / 'meta.json'}")
        orig_run = load_orig(orig, sc)
    script = convert(sc, orig_run.untils if orig_run else None, cut)
    if orig_run:
        check_totals(script, orig_run)
    excepted: set[str] = set()
    if not args.no_run:
        if not port.is_file():
            raise SetupError(f"--port is not a file: {port}")
        if args.except_file:
            excepted = read_except(_abs(args.except_file))

    clear_out(out, sc)
    if sink is not None:
        sink["out"] = out
    out.mkdir(parents=True, exist_ok=True)
    text = script.text()
    (out / "replay.txt").write_bytes(text.encode("ascii"))
    prepare_sandbox(sc, install, out)
    if args.no_run:
        n = len(script.switches)
        print(f"replay.txt: {script.start}, {text.count(chr(10))} lines, {n} switch{'' if n == 1 else 'es'}, "
              f"{'provisional' if script.provisional else 'untils of ' + orig.as_posix()}, "
              f"{'cut (GD:PD-8)' if script.cut else 'not cut'}")
        return 0
    before = stores_manifest(out / "sandbox")
    # [DR-1.0.1 #61] TA-1.0.1.2 §4.6, AD-15 (CP_61 D-6, D-7): recorded after --no-run's return and right before
    # the port, compared after it whatever it did; a port that refused the replay touched nothing
    try:
        install_before = install_manifest(install)
    except OSError as exc:
        raise SetupError(f"--install {install}: {exc}") from exc
    result = run_port(port, out, install, args.timeout)
    if result.exit_code == 3:
        sys.stderr.write((out / "stderr.txt").read_bytes().decode("utf-8", "replace"))
        raise SetupError(f"the port refused the replay (exit 3); see {out / 'stderr.txt'}")
    install_entry = compare_install(install_before, install)
    replay = read_replay(out)
    lay_out(sc, out, before, replay)
    shots = compare_shots(script, out, orig_run, replay, shot_windows(text))
    # [DR-1.0.1 #114] D-2, D-5: one timing run settles the shots that fail on pixels alone, only while the
    # installation is unchanged; the entry is then the tree after both runs against the record made before
    timing = check_timing(sc, shots, text, out, orig_run, port, install, args.timeout,
                          install_entry["status"] == "pass")
    if timing is not None:
        install_entry = compare_install(install_before, install)
    known: dict = {}  # [DR-1.0.1 #289] the traced run's untils and the shared orders
    functions = compare_functions(sc, out, traced, replay, excepted, known)
    music = compare_music(sc, out, install, orig_run, replay)  # [DR-1.0.1 #378] CP_378 D-1: always the two entries
    comparisons = (shots + compare_savediff(scenario, sc, out) + functions + music
                   + compare_exit(script, orig_run, replay))
    # [DR-1.0.1 #202] CP_202 D-4: the frames runs settle what still fails, while the installation as it stands after
    # the timing run is unchanged; the entry is then the tree after every run against the record made before
    frames = check_frames(sc, scenario.parent / f"{name}.expect", comparisons, text, out, orig_run, replay, port,
                          install, args.timeout, install_entry["status"] == "pass", timing, excepted,
                          known.get("orders", {}))
    if frames is not None:
        install_entry = compare_install(install_before, install)
    # [DR-1.0.1 #289] TA-1.0.1.1 §4.10 Disagreeing waits: after the frames runs, with a used recording
    if orig_run and "untils" in known:
        withdraw_waits(functions, script.until_runs, orig_run.untils, known["untils"])
    counts = {s: sum(1 for c in comparisons if c["status"] == s) for s in STATUSES}
    # [DR-1.0.1 #61] CP_61 D-5: `install` is no comparison: it can fail the result, never make one available
    passed = replay is not None and counts["pass"] > 0 and counts["fail"] == 0 and install_entry["status"] == "pass"
    report = {"scenario": name, "orig": orig.as_posix() if orig_run else None,
              "port": {"exit_code": result.exit_code, "timed_out": result.timed_out},
              "replay": {"present": replay is not None, "end": replay.get("end") if replay else None,
                         "tick": replay.get("tick") if replay else None,
                         "exit_code": replay.get("exit_code") if replay else None,
                         "fatal": replay.get("fatal") if replay else None},
              "comparisons": comparisons, "counts": counts, "install": install_entry, "timing": timing,
              "frames": frames, "result": "pass" if passed else "fail"}  # [DR-1.0.1 #202] frames
    write_json(out / "compare.json", report)
    if sink is not None:
        sink["report"] = report
    for c in comparisons:
        print(describe(c))
    print(describe_install(install_entry))  # [DR-1.0.1 #61]
    print(f"result {report['result']}: {counts['pass']} pass, {counts['fail']} fail, "
          f"{counts['unavailable']} unavailable")
    return 0 if passed else 1


# -- [DR-1.0.1 #114] the suite (TA-1.0.1.1 §4.10 The suite; CP_114 D-8-D-10) ---------------------------------
# [DR-1.0.1 #378] CP_378 D-12: the music column, the worse of the two entries
SUITE_KINDS = (("shots", "shot"), ("savediff", "savediff"), ("functions", "functions"), ("music", "music"),
               ("exit", "exit"))
SUITE_COLUMNS = ("scenario", "recording", "shots", "savediff", "functions", "music", "exit", "install", "result")


def shown(path: pathlib.Path) -> str:
    """A path as the suite reports it: relative to SJ_port, `SJ_decomp/…` inside SJ_decomp, else absolute."""
    for base, prefix in ((REPO, ""), (SJ_DECOMP, "SJ_decomp/")):
        if inside(path, base):
            return prefix + pathlib.Path(os.path.relpath(path, base)).as_posix()
    return _abs(path).as_posix()


def suite_scenarios() -> dict[str, pathlib.Path]:
    """{name: file} of SJ_decomp's tools/scenarios/*.txt, then SJ_port's, a port-side file hiding SJ_decomp's
    of the same name (TA-1.0.1.4 AD-12), sorted by name (D-8)."""
    found: dict[str, pathlib.Path] = {}
    for base in (SJ_DECOMP / "tools" / "scenarios", REPO / "tools" / "scenarios"):
        for path in sorted(base.glob("*.txt")):
            found[path.stem] = path
    return dict(sorted(found.items()))


def find_recording(name: str, sc: dict) -> tuple[pathlib.Path | None, list[dict]]:
    """The first candidate the --orig rules accept (load_orig, convert with find_cut, check_totals), from
    <REPO>/tmp/oracle/<name>/orig, then <SJ_decomp>/traces/*/<name> in path order, each with a meta.json;
    and the refused ones with their reasons (D-8)."""
    candidates = [REPO / "tmp" / "oracle" / name / "orig"] + sorted(SJ_DECOMP.glob(f"traces/*/{name}"))
    cut = find_cut(sc)
    refused: list[dict] = []
    for folder in candidates:
        if not (folder / "meta.json").is_file():
            continue
        try:
            orig = load_orig(folder, sc)
            check_totals(convert(sc, orig.untils, cut), orig)
        except SetupError as exc:
            refused.append({"folder": shown(folder), "reason": " ".join(str(exc).split())})
            continue
        return folder, refused
    return None, refused


def suite_cells(report: dict) -> dict[str, str]:
    """Each kind's worst status (fail, unavailable, pass) or `-`; shots with <passing>/<total> and the timing
    passes; install's status (D-10). [#202] With frame-count passes, the shots' ` (<n> timing-only, <m>
    frame-count)` and another kind's `pass (frame-count)` (CP_202 D-9). [#289] The functions'
    `unavailable (waits)` when that is their worst status and an entry holds `waits`. [#378] music's two entries are
    one column, `pass (frame-count)` when `places` passes with `frames` (CP_378 D-12)."""
    cells: dict[str, str] = {}
    for column, kind in SUITE_KINDS:
        entries = [c for c in report["comparisons"] if c["kind"] == kind]
        worst = next((s for s in ("fail", "unavailable", "pass") if any(c["status"] == s for c in entries)), None)
        if worst is None:
            cells[column] = "-"
            continue
        cells[column] = worst
        counted = sum(1 for c in entries if c.get("frames") is not None)  # [DR-1.0.1 #202] CP_202 D-9
        if kind == "shot":
            timed = sum(1 for c in entries if c.get("offset") is not None)
            cells[column] += f" {sum(1 for c in entries if c['status'] == 'pass')}/{len(entries)}"
            if counted:  # [DR-1.0.1 #202]
                cells[column] += f" ({timed} timing-only, {counted} frame-count)"
            else:
                cells[column] += f" ({timed} timing-only)" if timed else ""
        elif worst == "pass" and counted:  # [DR-1.0.1 #202]
            cells[column] += " (frame-count)"
        elif worst == "unavailable" and any(c.get("waits") is not None for c in entries):  # [DR-1.0.1 #289]
            cells[column] += " (waits)"
    cells["install"] = report["install"]["status"]
    return cells


def check_suite_out(original: pathlib.Path, out: pathlib.Path) -> None:
    """The suite's --out, by path logic alone, as a run's --out (D-10)."""
    if out.parent == out:
        raise SetupError(f"--out is a drive root: {out}")
    for parent, what in ((original, "the original game folder"), (SJ_DECOMP, "SJ_decomp")):
        if inside(out, parent):
            raise SetupError(f"--out lies inside {what}: {out}")
    if out.is_file():
        raise SetupError(f"--out is an existing file: {out}")


def suite_table(rows: list[dict]) -> list[str]:
    lines = ["| " + " | ".join(SUITE_COLUMNS) + " |", "|" + "---|" * len(SUITE_COLUMNS)]
    for r in rows:
        cells = [r["name"], r["recording"] or "none"] + [r["cells"][c] for c in SUITE_COLUMNS[2:-1]] + [r["result"]]
        lines.append("| " + " | ".join(cells) + " |")
    return lines


def run_suite(args: argparse.Namespace) -> int:
    for what, given in (("a scenario", args.scenario), ("--orig", args.orig), ("--traced", args.traced),
                        ("--except", args.except_file), ("--no-orig", args.no_orig), ("--no-run", args.no_run)):
        if given:
            raise SetupError(f"--suite takes no {what}")
    d = load_decomp()
    out = _abs(args.out) if args.out else REPO / "tmp" / "oracle" / "suite"
    check_suite_out(_abs(d.rg.ORIGINAL), out)
    port = _abs(args.port) if args.port else REPO / "build" / "msvc-debug" / "bin" / "sjport.exe"
    if not port.is_file():
        raise SetupError(f"--port is not a file: {port}")
    found = suite_scenarios()
    named = list(dict.fromkeys(args.suite))
    unknown = [n for n in named if n not in found]
    if unknown:
        raise SetupError(f"--suite: no scenario named {', '.join(unknown)}")
    rows: list[dict] = []
    for name in (sorted(named) if named else list(found)):
        path = found[name]
        row = {"name": name, "scenario": shown(path), "recording": None, "refused": [], "out": None,
               "result": "no recording", "error": None, "cells": {c: "-" for c in SUITE_COLUMNS[2:-1]}}  # [#378]
        rows.append(row)
        try:
            folder, row["refused"] = find_recording(name, load_scenario(path))
            if folder is None:
                print(f"== {name}: no recording ({len(row['refused'])} refused)")
                continue
            row["recording"] = shown(folder)
            print(f"== {name}: {row['recording']}")
            except_file = REPO / "tools" / "scenarios" / f"{name}.except"
            sink: dict = {}
            code = run(argparse.Namespace(
                scenario=str(path), out=None, orig=str(folder), traced=None, port=str(port), install=args.install,
                except_file=str(except_file) if except_file.is_file() else None, no_orig=True, no_run=False,
                timeout=args.timeout), sink)
        except SetupError as exc:
            row.update(result="error", error=" ".join(str(exc).split()))
            print(f"port_scenario: {name}: {row['error']}", file=sys.stderr)
            continue
        row.update(out=shown(sink["out"]), result="pass" if code == 0 else "fail", cells=suite_cells(sink["report"]))
    ran = [r for r in rows if r["result"] != "no recording"]
    passed = sum(1 for r in ran if r["result"] == "pass")
    missing = len(rows) - len(ran)
    ok = bool(ran) and passed == len(ran) and not (named and missing)
    result = "pass" if ok else "fail"
    line = f"suite {result}: {passed} of {len(ran)} pass, {missing} without a recording"
    table = suite_table(rows)
    out.mkdir(parents=True, exist_ok=True)
    write_json(out / "summary.json", {"scenarios": rows, "ran": len(ran), "passed": passed, "result": result})
    with open(out / "summary.md", "w", encoding="utf-8", newline="\n") as f:
        f.write("# Scenario suite\n\n" + "\n".join(table) + "\n\n" + line + "\n")
    print("\n".join(table))
    print(line)
    return 0 if ok else 1


def main(argv: Sequence[str] | None = None) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    try:
        args = build_parser().parse_args(argv)
    except SystemExit as exc:
        return 0 if exc.code == 0 else 2
    try:
        if args.suite is not None:  # [DR-1.0.1 #114] D-10
            return run_suite(args)
        if args.scenario is None:
            raise SetupError("give a scenario file or --suite")
        return run(args)
    except SetupError as exc:
        print("port_scenario: " + " ".join(str(exc).split()), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
