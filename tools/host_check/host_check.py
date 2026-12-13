# [DR-1.0.1 #43] [DR-1.0.1 #60] [DR-1.0.1 #379]
"""The platform on two hosts (TA-1.0.1.1 §10 T-2.7; coding plan CP_43 D-8, D-9, D-14, D-15), and
the sound on them (TA-1.0.1.12 §8 row T-4.3; coding plan CP_379 D-10, D-11).

  prepare [--vcruntime PATH] [--repo DIR] [--game-dir DIR]
      Rebuilds tmp/host_check/package/ from build/msvc-release/bin/ (sjport_probe.exe, sjport.exe,
      SDL3.dll, and since #379 nukedopl3.dll and nukedopl3-LICENSE.txt, which the release
      binaries import and whose licence travels with it) plus vcruntime140.dll,
      tools/host_check/run_host.ps1 and game/, the four original files the probe's sound mode
      reads (ST6_GR1.XMI, STDPATCH.AD, 6.VOC, 4.VOC: names matched ignoring case, copied under
      these names). The game folder is --game-dir, else SJPORT_GAME_DIR, else
      <repo>/../SJ_decomp/work/game/SPELLJAM, with no fallback past the one chosen; a missing
      file is "cannot run", naming every one missing (REQ-1.0.1 NFR-7: the originals stay under
      the gitignored tmp/, never committed or distributed). It also creates
      tmp/host_check/out/ (earlier passes kept); writes tmp/host_check/sjport_host_check.wsb, the
      Windows Sandbox configuration: vGPU, networking and audio input off, the package mapped
      read-only to C:\\sjport\\package, the out folder writable at C:\\sjport\\out, and a logon
      command that runs run_host.ps1 uncapped (no -Capped: the Sandbox is the host with another
      renderer and display, not the slower CPU). vcruntime140.dll comes from --vcruntime (a file
      or its folder), else %VCToolsRedistDir%\\x64\\Microsoft.VC142.CRT\\, else the highest
      <Program Files>\\Microsoft Visual Studio\\2019\\*\\VC\\Redist\\MSVC\\*\\x64\\Microsoft.VC14*.CRT\\.
      The release binaries import nothing else outside Windows (the UCRT is Windows'). The
      package and the .wsb (absolute host paths) stay in tmp/, never committed or distributed.

  summary <OUT\\LABEL> [--headless] [--baseline <OUT\\LABEL0>]
      Judges one host's run_host.ps1 folder: one line per gate on stdout and summary.md in the
      folder. Gates:
      (a) the self-test: exit_code 3; timeout 124 under 5 s and not alive; cal_uncapped share
          >= 0.8; with capped 1, cal_capped share within 0.5-1.15 x the cap and no cap error;
          with capped 0, "no job" (no cal_capped row, no cap row);
      (b) every run present and not timed out, each probe run with its env rows (refresh a
          number; unknown only with --headless), the cap state (capped 0: every run uncapped;
          capped 1: window-uncapped uncapped and every other run capped), done.txt (naming the
          power check's stop_reason when it stopped the run);
      (c) the exit follows the verdicts, the "<mode> exit" row equals runs.tsv's exit, every
          probe run exits 0 with its end row and no skip unless every failed verdict is
          reported: --headless reports fade's three bands and allows skips, a capped run
          reports its wall-clock timing verdicts (CAPPED_REPORTED, the stress test); every
          fade run's "fade out|in|in_timed" rows exist and each has "content pass"; the sound
          run (#379) as every probe run: a song_time or phases skip fails without --headless;
      (d) sjport, run under SDL_VIDEO_DRIVER=nosuchdriver, exits 1 with no "Internal error" on
          stderr: SDL cannot start and the run ends before start-up, which would read the
          host's GOG installation and create SJ_port_data beside it (TA-1.0.1.2 §6, AD-11;
          coding plan CP_60 D-12); a lost nosuchdriver lets start-up run, and the run then waits
          at the folder dialog or at SJ's title until the runner's 30 s (exit 124) or ends
          in an "Internal error" (#108), both failing the gate; a missing DLL is reported;
      (e) CPU against the same host's window run in the same cap state, its probe-only
          allowances scaled by the slowdown on a declared slowed pass;
      (f) power and speed: powercfg.txt parsed here by its last two 0x values equals env.tsv's
          proc_max_ac and proc_max_dc, ac_line_status present and not 0, proc_max_ac equals
          expect_proc_max (unknown passes only when 100 is expected); cal_work present with
          iterations > 0 and share >= 0.8; with expect_proc_max under 100, the slowdown
          (cal_work's cpu_ms against --baseline's) at least 1.5, the baseline itself passing
          its power and cal_work checks at a known 100 % with the same cpu, logical processors
          and iterations. With --baseline on an undeclared pass the slowdown is reported.

Exit codes: 0 done (prepare) or every gate passed (summary); 1 a gate failed; 2 cannot run (a
missing release build or runtime, a missing folder or baseline folder). Standard library only.
"""
from __future__ import annotations

import argparse
import os
import pathlib
import re
import shutil
import sys
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field
from xml.sax.saxutils import escape

# [DR-1.0.1 #379] The emulator and its licence join the release files (CP_379 D-10).
PACKAGE_BINARIES = ("sjport_probe.exe", "sjport.exe", "SDL3.dll", "nukedopl3.dll",
                    "nukedopl3-LICENSE.txt")
# [DR-1.0.1 #379] The originals the sound mode reads, in its order, and their folder (D-10).
GAME_FILES = ("ST6_GR1.XMI", "STDPATCH.AD", "6.VOC", "4.VOC")
GAME_FOLDER = "game"
RUNTIME = "vcruntime140.dll"
SCRIPT = "run_host.ps1"
SANDBOX_PACKAGE = r"C:\sjport\package"
SANDBOX_OUT = r"C:\sjport\out"
SANDBOX_LABEL = "sandbox"
SANDBOX_START_DELAY = 30
WSB_NAME = "sjport_host_check.wsb"

PROBE_RUNS = {  # run -> the probe mode and the end rows it may finish with
    "window": ("window", ("frames",)),
    "input-auto": ("input", ("closed",)),
    "clock": ("clock", ("done",)),
    "fade": ("fade", ("done",)),
    "modules": ("modules", ("4 entries",)),
    "sound": ("sound", ("done",)),  # [DR-1.0.1 #379] D-11
}
UNCAPPED_WINDOW = "window-uncapped"
FADE_BANDS = ("fade_out", "fade_in", "fade_in_timed")
FADE_ROWS = ("out", "in", "in_timed")
CAPPED_REPORTED = {  # D-14: a capped run's wall-clock timing verdicts, reported, not judged
    "input-auto": ("stall", "sleep"),
    "clock": ("busy_block", "stalls", "unfocused", "minimized"),
    "fade": FADE_BANDS,
    "sound": ("song_time", "phases"),  # [DR-1.0.1 #379] D-11
}
# [DR-1.0.1 #379] summary.md's rows of the sound run beside its verdicts (D-11).
SOUND_ROWS = ("device", "song")
CAP_ROWS = ("cap_percent", "cpu_rate", "cap_error")  # env.tsv's rows of a capped pass only
DLL_MISSING = (3221225781, -1073741515)  # STATUS_DLL_NOT_FOUND
# [DR-1.0.1 #60] Gate (d): sjport's stderr must not hold a fatal's text (coding plan CP_60 D-12).
SJPORT_FATAL = "Internal error"
ENV_KEYS = ("driver", "renderer", "display", "refresh", "cores")
POWERCFG = "powercfg.txt"
POWERCFG_HEX = re.compile(r"\b0x([0-9A-Fa-f]+)\b")
UNKNOWN = "unknown"
WORK_SHARE_MIN = 0.8
SLOWDOWN_MIN = 1.5  # D-15 (f3): 100 / 30 suggests about 3; a setting that did not take reads 1
AC_LINE = {"0": "on battery", "1": "plugged in", "255": "unknown"}


class CannotRun(Exception):
    """main() prints the message and exits 2."""


# ------------------------------------------------------------------------------------- prepare


def _version_key(name: str) -> tuple[int, ...]:
    return tuple(int(p) for p in re.findall(r"\d+", name))


def find_vcruntime(
    explicit: str | None,
    environ: Mapping[str, str],
    vs_roots: Sequence[pathlib.Path],
) -> pathlib.Path:
    """vcruntime140.dll: --vcruntime, else VCToolsRedistDir, else the highest VS 2019 redist."""
    if explicit is not None:
        path = pathlib.Path(explicit)
        if path.is_dir():
            path = path / RUNTIME
        if not path.is_file():
            raise CannotRun(f"--vcruntime: {path} not found")
        return path
    redist = environ.get("VCToolsRedistDir")
    if redist:
        path = pathlib.Path(redist) / "x64" / "Microsoft.VC142.CRT" / RUNTIME
        if path.is_file():
            return path
    found: list[tuple[tuple[int, ...], pathlib.Path]] = []
    for root in vs_roots:
        vs = root / "Microsoft Visual Studio" / "2019"
        for msvc in vs.glob("*/VC/Redist/MSVC/*"):
            for crt in (msvc / "x64").glob("Microsoft.VC14*.CRT"):
                dll = crt / RUNTIME
                if dll.is_file():
                    found.append((_version_key(msvc.name), dll))
    if not found:
        raise CannotRun(
            f"{RUNTIME} not found: pass --vcruntime, or set VCToolsRedistDir (the x64 developer "
            "prompt), or install the VS 2019 redistributables")
    found.sort(key=lambda item: item[0])
    return found[-1][1]


def default_vs_roots(environ: Mapping[str, str]) -> list[pathlib.Path]:
    roots = []
    for name in ("ProgramFiles(x86)", "ProgramFiles"):
        value = environ.get(name)
        if value:
            roots.append(pathlib.Path(value))
    return roots


def wsb_text(package: pathlib.Path, out: pathlib.Path) -> str:
    command = (
        f"powershell.exe -NoExit -NoProfile -ExecutionPolicy Bypass -File {SANDBOX_PACKAGE}\\{SCRIPT} "
        f"-Out {SANDBOX_OUT} -Label {SANDBOX_LABEL} -StartDelay {SANDBOX_START_DELAY}")
    return (
        "<Configuration>\n"
        "  <vGPU>Disable</vGPU>\n"
        "  <Networking>Disable</Networking>\n"
        "  <AudioInput>Disable</AudioInput>\n"
        "  <MappedFolders>\n"
        "    <MappedFolder>\n"
        f"      <HostFolder>{escape(str(package))}</HostFolder>\n"
        f"      <SandboxFolder>{SANDBOX_PACKAGE}</SandboxFolder>\n"
        "      <ReadOnly>true</ReadOnly>\n"
        "    </MappedFolder>\n"
        "    <MappedFolder>\n"
        f"      <HostFolder>{escape(str(out))}</HostFolder>\n"
        f"      <SandboxFolder>{SANDBOX_OUT}</SandboxFolder>\n"
        "      <ReadOnly>false</ReadOnly>\n"
        "    </MappedFolder>\n"
        "  </MappedFolders>\n"
        "  <LogonCommand>\n"
        f"    <Command>{escape(command)}</Command>\n"
        "  </LogonCommand>\n"
        "</Configuration>\n")


# [DR-1.0.1 #379] D-10: the game folder, the first given of the three, and its four files.
def find_game_dir(explicit: str | None, environ: Mapping[str, str],
                  repo: pathlib.Path) -> pathlib.Path:
    """--game-dir, else SJPORT_GAME_DIR (when not empty), else SJ_decomp's sandbox beside the
    repository; no fallback past the one chosen."""
    if explicit is not None:
        return pathlib.Path(explicit)
    value = environ.get("SJPORT_GAME_DIR")
    if value:
        return pathlib.Path(value)
    return repo.parent / "SJ_decomp" / "work" / "game" / "SPELLJAM"


def find_game_files(folder: pathlib.Path) -> dict[str, pathlib.Path]:
    """GAME_FILES' name -> its file in folder's top level, names matched ignoring case;
    CannotRun naming every one missing."""
    found: dict[str, pathlib.Path] = {}
    if folder.is_dir():
        for item in sorted(folder.iterdir()):
            upper = item.name.upper()
            if upper in GAME_FILES and upper not in found and item.is_file():
                found[upper] = item
    missing = [name for name in GAME_FILES if name not in found]
    if missing:
        raise CannotRun(f"game files missing in {folder}: {', '.join(missing)} (pass --game-dir, "
                        "or set SJPORT_GAME_DIR)")
    return found


def prepare(
    repo: pathlib.Path,
    vcruntime: str | None = None,
    environ: Mapping[str, str] | None = None,
    vs_roots: Sequence[pathlib.Path] | None = None,
    game_dir: str | None = None,
) -> pathlib.Path:
    """Builds the package, the out folder and the .wsb; returns the .wsb's path."""
    environ = os.environ if environ is None else environ
    repo = repo.resolve()
    release = repo / "build" / "msvc-release" / "bin"
    missing = [name for name in PACKAGE_BINARIES if not (release / name).is_file()]
    if missing:
        raise CannotRun(f"no msvc-release build: {', '.join(missing)} missing in {release}")
    runtime = find_vcruntime(vcruntime, environ,
                             default_vs_roots(environ) if vs_roots is None else vs_roots)
    script = repo / "tools" / "host_check" / SCRIPT
    if not script.is_file():
        raise CannotRun(f"{script} not found")
    # [DR-1.0.1 #379] D-10: every check before the package is touched.
    game = find_game_dir(game_dir, environ, repo)
    game_files = find_game_files(game)
    base = repo / "tmp" / "host_check"
    package = base / "package"
    out = base / "out"
    if package.exists():
        shutil.rmtree(package)
    package.mkdir(parents=True)
    for name in PACKAGE_BINARIES:
        shutil.copy2(release / name, package / name)
    shutil.copy2(runtime, package / RUNTIME)
    shutil.copy2(script, package / SCRIPT)
    (package / GAME_FOLDER).mkdir()
    for name in GAME_FILES:
        shutil.copy2(game_files[name], package / GAME_FOLDER / name)
    out.mkdir(parents=True, exist_ok=True)
    wsb = base / WSB_NAME
    wsb.write_text(wsb_text(package, out), encoding="utf-8")
    print(f"package {package}:")
    for item in sorted(package.iterdir()):
        if item.is_dir():
            continue
        print(f"  {item.name}  {item.stat().st_size} bytes")
    for name in GAME_FILES:
        item = package / GAME_FOLDER / name
        print(f"  {GAME_FOLDER}/{name}  {item.stat().st_size} bytes")
    print(f"runtime from {runtime}")
    print(f"game files from {game}")
    print(f"out {out}")
    print(f"sandbox configuration {wsb}")
    return wsb


# ------------------------------------------------------------------------------------- summary


@dataclass
class Gate:
    gate: str  # a-f
    name: str
    ok: bool
    detail: str


@dataclass
class Run:
    name: str
    exit: int
    wall_ms: int
    cpu_ms: int
    timed_out: bool
    capped: bool
    rows: list[tuple[str, str, str]] = field(default_factory=list)
    stderr: str = ""

    @property
    def share(self) -> float:
        return self.cpu_ms / self.wall_ms if self.wall_ms > 0 else 0.0


def _read_text(path: pathlib.Path) -> str | None:
    try:
        return path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        return None


def _rows(text: str | None) -> list[list[str]]:
    if text is None:
        return []
    return [line.split("\t") for line in text.splitlines() if line.strip() != ""]


def read_env(folder: pathlib.Path) -> tuple[dict[str, str], list[list[str]]] | None:
    text = _read_text(folder / "env.tsv")
    if text is None:
        return None
    env: dict[str, str] = {}
    videos = []
    for row in _rows(text):
        if row[0] == "video":
            videos.append(row[1:])
        elif row[0] == "cap_error" and env.get("cap_error", "none") != "none":
            continue  # the first error stands
        else:
            env[row[0]] = "\t".join(row[1:])
    return env, videos


def read_selftest(folder: pathlib.Path) -> dict[str, dict[str, str]] | None:
    text = _read_text(folder / "selftest.tsv")
    if text is None:
        return None
    tests: dict[str, dict[str, str]] = {}
    for row in _rows(text):
        values = {}
        for item in row[1:]:
            key, _, value = item.partition("=")
            values[key] = value
        tests[row[0]] = values
    return tests


def read_probe_rows(path: pathlib.Path) -> list[tuple[str, str, str]]:
    """probe.tsv's rows after its header as (mode, key, value); none when it is missing."""
    rows = []
    for line in (_read_text(path) or "").splitlines()[1:]:
        if line == "":
            continue
        mode, _, rest = line.partition("\t")
        key, _, value = rest.partition("\t")
        rows.append((mode, key, value))
    return rows


def read_runs(folder: pathlib.Path) -> list[Run] | None:
    text = _read_text(folder / "runs.tsv")
    if text is None:
        return None
    runs = []
    for row in _rows(text)[1:]:
        if len(row) < 6:
            continue
        try:
            run = Run(row[0], int(row[1]), int(row[2]), int(row[3]), row[4] == "1", row[5] == "1")
        except ValueError:
            continue
        run.rows = read_probe_rows(folder / run.name / "probe.tsv")
        run.stderr = _read_text(folder / run.name / "stderr.txt") or ""
        runs.append(run)
    return runs


def _float(value: str | None) -> float | None:
    try:
        return float(value) if value is not None else None
    except ValueError:
        return None


def _int(value: str | None) -> int | None:
    try:
        return int(value) if value is not None else None
    except ValueError:
        return None


def _percent(value: str | None) -> str:
    return f"{value} %" if value is not None and value.isdigit() else str(value or "missing")


def _env_rows(run: Run) -> dict[str, str]:
    return {key: value for mode, key, value in run.rows if mode == "env"}


def _word_after(value: str, word: str) -> str | None:
    words = value.split(" ")
    return words[words.index(word) + 1] if word in words[:-1] else None


def _verdict_rows(run: Run) -> list[tuple[str, str]]:
    """(name, word) of every verdict: check rows and input's geometry and picture rows."""
    verdicts = []
    for mode, key, value in run.rows:
        words = value.split(" ")
        if mode == "check":
            verdicts.append((key, words[0]))
        elif mode == "input" and key == "geometry":
            verdicts.append((key, words[0]))
        elif mode == "input" and key == "picture" and len(words) > 1:
            verdicts.append((key, words[1]))
    return verdicts


# --------------------------------------------------------------------------- power and speed


def parse_powercfg(text: str) -> tuple[str, str]:
    """powercfg /q's AC and DC indexes: its last two 0x values (the labels are localized, the
    order is not), each "unknown" outside 0-100, both "unknown" when there are fewer than two.
    run_host.ps1 applies the same rule; gate (f) compares the two."""
    values = [int(v, 16) for v in POWERCFG_HEX.findall(text)]
    if len(values) < 2:
        return UNKNOWN, UNKNOWN
    ac, dc = (str(v) if 0 <= v <= 100 else UNKNOWN for v in values[-2:])
    return ac, dc


@dataclass
class Power:
    """One folder's power and speed records (D-13): env.tsv, powercfg.txt, cal_work."""
    label: str
    env: dict[str, str]
    parsed: tuple[str, str] | None  # powercfg.txt's (AC, DC); None without the file
    work: dict[str, str] | None  # selftest.tsv's cal_work

    @property
    def expect(self) -> int | None:
        value = _int(self.env.get("expect_proc_max"))
        return value if value is not None and 1 <= value <= 100 else None

    @property
    def state(self) -> tuple[str | None, str | None]:
        """The Maximum processor state (AC, DC) as read: powercfg.txt's, else env.tsv's."""
        if self.parsed is not None:
            return self.parsed
        return self.env.get("proc_max_ac"), self.env.get("proc_max_dc")

    @property
    def slowed(self) -> bool:
        """A declared slowed pass (-ExpectProcMax under 100)."""
        return self.expect is not None and self.expect < 100


def read_power(folder: pathlib.Path, env: dict[str, str],
               tests: dict[str, dict[str, str]] | None) -> Power:
    text = _read_text(folder / POWERCFG)
    return Power(env.get("label", folder.name), env,
                 parse_powercfg(text) if text is not None else None, (tests or {}).get("cal_work"))


def power_problems(p: Power) -> list[str]:
    """(f1): what is wrong with a folder's power records; none when they pass."""
    problems = []
    rows = (p.env.get("proc_max_ac"), p.env.get("proc_max_dc"))
    if p.parsed is None:
        problems.append(f"{POWERCFG} missing")
    elif rows != p.parsed:
        problems.append(f"env.tsv's proc_max_ac and proc_max_dc {rows[0]}, {rows[1]}, but "
                        f"{POWERCFG} reads {p.parsed[0]}, {p.parsed[1]}")
    line = p.env.get("ac_line_status")
    if line is None:
        problems.append("ac_line_status missing")
    elif line == "0":
        problems.append("on battery: plug the machine in")
    if p.expect is None:
        problems.append(f"expect_proc_max {p.env.get('expect_proc_max', 'missing')} (want 1-100)")
    else:
        ac = p.state[0]
        if ac is None or ac == UNKNOWN:
            if p.expect != 100:
                problems.append(f"the state unknown, want {p.expect}")
        elif _int(ac) != p.expect:
            problems.append(f"{ac}, want {p.expect}")
    return problems


def work_problems(work: dict[str, str] | None) -> list[str]:
    """(f2): what is wrong with a cal_work row; none when it passes."""
    if work is None:
        return ["cal_work missing"]
    if "error" in work:
        return [f"cal_work error: {work['error']}"]
    problems = []
    iterations = _int(work.get("iterations"))
    if iterations is None or iterations <= 0:
        problems.append(f"cal_work iterations {work.get('iterations')} (want > 0)")
    share = _float(work.get("share"))
    if share is None or share < WORK_SHARE_MIN:
        problems.append(f"cal_work share {work.get('share')} (want >= {WORK_SHARE_MIN})")
    return problems


def slowdown(p: Power, base: Power) -> tuple[float | None, list[str]]:
    """(f3): this pass's cal_work CPU time over the baseline's, and what keeps it from being a
    measure of the same CPU at full speed."""
    problems = []
    base_power = power_problems(base)
    if base_power:
        problems.append(f"the baseline's power: {'; '.join(base_power)}")
    if base.expect != 100 or base.state[0] != "100":
        problems.append(f"the baseline is not at a known 100 % (expected {base.expect}, read "
                        f"{base.state[0]})")
    problems += [f"the baseline's {text}" for text in work_problems(base.work)]
    for key in ("cpu", "logical_processors"):
        if p.env.get(key) != base.env.get(key):
            problems.append(f"{key} {p.env.get(key)}, the baseline's {base.env.get(key)}")
    mine, theirs = p.work or {}, base.work or {}
    if mine.get("iterations") != theirs.get("iterations"):
        problems.append(f"iterations {mine.get('iterations')}, the baseline's "
                        f"{theirs.get('iterations')}")
    cpu, base_cpu = _float(mine.get("cpu_ms")), _float(theirs.get("cpu_ms"))
    ratio = cpu / base_cpu if cpu is not None and base_cpu is not None and base_cpu > 0 else None
    if ratio is None:
        problems.append(f"no ratio: cpu_ms {mine.get('cpu_ms')}, the baseline's "
                        f"{theirs.get('cpu_ms')}")
    return ratio, problems


def _gates_power(power: Power, base: Power | None) -> tuple[list[Gate], float, str]:
    """Gate (f); the slowdown s that scales (e)'s probe-only allowances; summary.md's line."""
    gates = []
    problems = power_problems(power)
    ac, dc = power.state
    line = power.env.get("ac_line_status")
    state = (f"AC {_percent(ac)}, DC {_percent(dc)} ({POWERCFG}), expected "
             f"{_percent(power.env.get('expect_proc_max'))}, "
             f"{AC_LINE.get(line or '', line or 'missing')} (ac_line_status {line or 'missing'})")
    if not problems and ac == UNKNOWN:
        state += "; the state unknown, accepted at 100 %"
    gates.append(Gate("f", "power", not problems,
                      f"{'; '.join(problems)} ({state})" if problems else state))
    work = work_problems(power.work)
    w = power.work or {}
    gates.append(Gate("f", "cal_work", not work, "; ".join(work) if work else
                      f"iterations {w.get('iterations')}, cpu {w.get('cpu_ms')} ms, wall "
                      f"{w.get('wall_ms')} ms, share {w.get('share')}, cpu_mhz {w.get('cpu_mhz')}"))
    s = 1.0
    text = "not measured (no --baseline)"
    if base is None and power.slowed:
        text = f"expected {power.expect} %: --baseline <the same display's 100 % pass> required"
        gates.append(Gate("f", "slowdown", False, text))
    elif base is not None:
        ratio, why = slowdown(power, base)
        measured = f"slowdown {ratio:.2f}" if ratio is not None else "slowdown unknown"
        text = f"{measured} against {base.label}"
        reasons = f"; {'; '.join(why)}" if why else ""
        if power.slowed:
            ok = not why and ratio is not None and ratio >= SLOWDOWN_MIN
            gates.append(Gate("f", "slowdown", ok, f"{text} (want >= {SLOWDOWN_MIN:.2f}){reasons}"))
            text += " (judged)"
            if ratio is not None:
                s = ratio
        else:
            gates.append(Gate("f", "slowdown", True,
                              f"reported, not judged (expected 100 %): {text}{reasons}"))
            text += " (reported)"
    return gates, s, text


# --------------------------------------------------------------------------- the other gates


def _gates_selftest(env: dict[str, str], tests: dict[str, dict[str, str]]) -> list[Gate]:
    gates = []
    exit_code = tests.get("exit_code", {}).get("exit")
    gates.append(Gate("a", "exit_code", exit_code == "3", f"exit {exit_code} (want 3)"))
    timeout = tests.get("timeout", {})
    elapsed = _float(timeout.get("elapsed_ms"))
    ok = timeout.get("exit") == "124" and elapsed is not None and elapsed < 5000 and \
        timeout.get("alive") == "0"
    gates.append(Gate("a", "timeout", ok,
                      f"exit {timeout.get('exit')} after {timeout.get('elapsed_ms')} ms, alive "
                      f"{timeout.get('alive')} (want 124, under 5000 ms, 0)"))
    uncapped = _float(tests.get("cal_uncapped", {}).get("share"))
    gates.append(Gate("a", "cal_uncapped", uncapped is not None and uncapped >= 0.8,
                      f"share {uncapped} (want >= 0.8); "
                      f"{tests.get('cal_uncapped', {}).get('error', '')}".rstrip("; ")))
    if env.get("capped") != "1":
        job = [key for key in CAP_ROWS if key in env] + \
            (["cal_capped"] if "cal_capped" in tests else [])
        gates.append(Gate("a", "no job", not job,
                          f"a job in an uncapped pass: {' '.join(job)}" if job else
                          "uncapped: no cal_capped row, no cap row"))
        return gates
    cap = (_float(env.get("cap_percent")) or 0.0) / 100.0
    capped = tests.get("cal_capped", {})
    share = _float(capped.get("share"))
    ok = share is not None and cap > 0 and 0.5 * cap <= share <= 1.15 * cap
    gates.append(Gate("a", "cal_capped", ok,
                      f"share {share}, longest gap {capped.get('gap_ms')} ms (want "
                      f"{0.5 * cap:.4f}-{1.15 * cap:.4f}, the cap {cap:.2f}); "
                      f"{capped.get('error', '')}".rstrip("; ")))
    cap_error = env.get("cap_error", "missing")
    gates.append(Gate("a", "cap_error", cap_error == "none", cap_error))
    return gates


def _expected_runs(env: dict[str, str]) -> list[str]:
    names = list(PROBE_RUNS) + ["sjport"]
    if env.get("capped") == "1":
        names.insert(0, UNCAPPED_WINDOW)
    return names


def _gate_cap_state(env: dict[str, str], runs: list[Run]) -> Gate:
    """(b): capped 0, every run uncapped; capped 1, window-uncapped uncapped, every other capped."""
    capped = env.get("capped")
    if capped not in ("0", "1"):
        return Gate("b", "cap state", False, f"env.tsv's capped {capped or 'missing'}")
    wrong = [f"{r.name} capped {int(r.capped)}" for r in runs
             if r.capped != (capped == "1" and r.name != UNCAPPED_WINDOW)]
    return Gate("b", "cap state", not wrong,
                f"capped {capped}: {', '.join(wrong)} (want "
                f"{'window-uncapped 0, every other run 1' if capped == '1' else 'every run 0'})"
                if wrong else f"capped {capped}, every run as it should be")


def _gate_fade_content(run: Run) -> Gate:
    """(c): a reported band keeps its content judged: every fade row with content pass."""
    fades = [(key, value) for mode, key, value in run.rows if mode == "fade" and key in FADE_ROWS]
    wrong = [f"{key} {value.split(' ')[0]}" for key, value in fades
             if _word_after(value, "content") != "pass"]
    return Gate("c", f"{run.name} content", bool(fades) and not wrong,
                f"{len(fades)} fades, content wrong: {' '.join(wrong) or 'none'}" if fades else
                "no fade out|in|in_timed row")


def summarize(folder: pathlib.Path, headless: bool,
              baseline: pathlib.Path | None = None) -> tuple[list[Gate], str]:
    """The gates and summary.md's text; CannotRun for a missing folder or baseline folder."""
    if not folder.is_dir():
        raise CannotRun(f"{folder}: not a folder")
    base: Power | None = None
    if baseline is not None:
        if not baseline.is_dir():
            raise CannotRun(f"--baseline {baseline}: not a folder")
        base_read = read_env(baseline)
        base_env = base_read[0] if base_read is not None else {}
        base = read_power(baseline, base_env, read_selftest(baseline))
    gates: list[Gate] = []
    read = read_env(folder)
    env, videos = read if read is not None else ({}, [])
    tests = read_selftest(folder)
    runs = read_runs(folder)
    gates.append(Gate("b", "env.tsv", read is not None, "present" if read else "missing"))
    gates.append(Gate("b", "selftest.tsv", tests is not None, "present" if tests else "missing"))
    gates.append(Gate("b", "runs.tsv", runs is not None, "present" if runs is not None else
                      "missing"))
    done = (folder / "done.txt").is_file()
    stop = env.get("stop_reason")
    gates.append(Gate("b", "done.txt", done, "present" if done else
                      f"missing: stopped by the power check: {stop}" if stop else
                      "missing: unfinished"))
    gates += _gates_selftest(env, tests or {})
    by_name = {run.name: run for run in runs or []}

    # (b) every run present and not timed out, its env rows; the cap state.
    for name in _expected_runs(env):
        run = by_name.get(name)
        if run is None:
            gates.append(Gate("b", name, False, "missing"))
            continue
        gates.append(Gate("b", name, not run.timed_out,
                          "timed out" if run.timed_out else f"exit {run.exit}"))
        if name == "sjport":
            continue
        rows = _env_rows(run)
        missing = [key for key in ENV_KEYS if key not in rows]
        refresh = rows.get("refresh")
        refresh_ok = _float(refresh) is not None or (headless and refresh == "unknown")
        gates.append(Gate("b", f"{name} env", not missing and refresh_ok,
                          f"missing {' '.join(missing)}" if missing else
                          f"driver {rows['driver']}, renderer {rows['renderer']}, display "
                          f"{rows['display']}, refresh {refresh}, cores {rows['cores']}"))
    gates.append(_gate_cap_state(env, runs or []))

    # (c) the exit follows the verdicts; a capped run's timing reported (D-14).
    for name in [UNCAPPED_WINDOW] + list(PROBE_RUNS):
        run = by_name.get(name)
        if run is None:
            continue
        mode, ends = PROBE_RUNS["window" if name == UNCAPPED_WINDOW else name]
        verdicts = _verdict_rows(run)
        fails = [n for n, word in verdicts if word == "fail"]
        skips = [n for n, word in verdicts if word == "skip"]
        by_headless = [n for n in fails if headless and name == "fade" and n in FADE_BANDS]
        by_cap = [n for n in fails if run.capped and n in CAPPED_REPORTED.get(name, ())
                  and n not in by_headless]
        reported = by_headless + by_cap
        judged = [n for n in fails if n not in reported]
        want = 1 if fails else 0
        gates.append(Gate("c", f"{name} exit follows verdicts", run.exit == want,
                          f"exit {run.exit}, {len(verdicts)} verdicts, failed: "
                          f"{' '.join(fails) or 'none'}"))
        exit_rows = [value for m, key, value in run.rows if m == mode and key == "exit"]
        gates.append(Gate("c", f"{name} exit row", exit_rows == [str(run.exit)],
                          f"rows {exit_rows}, runs.tsv {run.exit}"))
        end_rows = [value for m, key, value in run.rows if m == mode and key == "end"]
        end_ok = bool(end_rows) and end_rows[-1] in ends
        clean = not judged and (headless or not skips) and (run.exit == 0 or bool(reported))
        detail = f"end {end_rows[-1] if end_rows else 'missing'}"
        if judged:
            detail += f"; failed {' '.join(judged)}"
        if skips:
            detail += f"; skipped {' '.join(skips)}{' (headless)' if headless else ''}"
        if by_headless:
            detail += f"; reported (headless) {' '.join(by_headless)}"
        if by_cap:
            detail += f"; reported (capped) {' '.join(by_cap)}"
        gates.append(Gate("c", f"{name} passes", end_ok and clean, detail))
        if name == "fade":
            gates.append(_gate_fade_content(run))

    # (d) sjport.
    run = by_name.get("sjport")
    if run is not None:
        if run.exit in DLL_MISSING:
            gates.append(Gate("d", "sjport", False, f"exit {run.exit}: a DLL is missing"))
        else:
            # [DR-1.0.1 #60] nosuchdriver: exit 1 in app_start, before start-up (CP_60 D-12).
            fatal = SJPORT_FATAL in run.stderr
            ok = run.exit == 1 and not fatal
            gates.append(Gate("d", "sjport", ok, f"exit {run.exit}, stderr "
                              f"{'has' if fatal else 'lacks'} '{SJPORT_FATAL}'"))

    # (f) first, for (e)'s slowdown; listed after (e).
    power = read_power(folder, env, tests)
    power_gates, s, slowdown_text = _gates_power(power, base)

    # (e) CPU against the window run in the same cap state; the probe-only allowances (fade's
    # read-backs, clock's slack) scaled by s on a declared slowed pass, the busy block not.
    cap = (_float(env.get("cap_percent")) or 0.0) / 100.0
    for name in [UNCAPPED_WINDOW] + list(PROBE_RUNS):
        run = by_name.get(name)
        if run is None:
            continue
        ceiling = cap if run.capped else 1.0
        gates.append(Gate("e", f"{name} share", run.share < 0.9 * ceiling,
                          f"{run.share:.3f} of {run.wall_ms} ms (want under {0.9 * ceiling:.3f})"))
        if name not in ("clock", "fade"):
            continue
        base_run = next((r for r in runs or [] if r.name in ("window", UNCAPPED_WINDOW)
                         and r.capped == run.capped), None)
        if base_run is None:
            gates.append(Gate("e", f"{name} CPU", False, "no window run in the same cap state"))
            continue
        allowed = base_run.share * run.wall_ms + (2000.0 * ceiling + 1000.0 * s
                                                  if name == "clock" else 2000.0 * s)
        terms = (f"2000 x {ceiling:.2f} + 1000 x {s:.2f}" if name == "clock" else
                 f"2000 x {s:.2f}")
        gates.append(Gate("e", f"{name} CPU", run.cpu_ms <= allowed,
                          f"{run.cpu_ms} ms (want at most {allowed:.0f}: {base_run.name}'s share "
                          f"{base_run.share:.3f} x {run.wall_ms} ms + {terms})"))
    gates += power_gates
    return gates, _markdown(folder, env, videos, runs or [], gates, headless, power,
                            slowdown_text)


def _markdown(folder: pathlib.Path, env: dict[str, str], videos: list[list[str]], runs: list[Run],
              gates: list[Gate], headless: bool, power: Power, slowdown_text: str) -> str:
    passed = sum(g.ok for g in gates)
    lines = [f"# Host check: {env.get('label', folder.name)}", ""]
    lines.append(f"Result: {'pass' if passed == len(gates) else 'fail'} ({passed} of {len(gates)} "
                 f"gates){' (headless)' if headless else ''}")
    lines.append("")
    lines.append("## Host")
    lines.append("")
    keys = ["date", "os", "cpu", "cpu_mhz_max", "logical_processors", "ram_mb", "capped",
            "headless"]
    if env.get("capped") == "1":
        keys += list(CAP_ROWS)
    for key in keys:
        lines.append(f"- {key}: {env.get(key, 'missing')}")
    ac, dc = power.state
    line = env.get("ac_line_status")
    lines.append(f"- power: Maximum processor state {_percent(ac)} plugged in, {_percent(dc)} on "
                 f"battery ({POWERCFG}; env.tsv {env.get('proc_max_ac', 'missing')}, "
                 f"{env.get('proc_max_dc', 'missing')}), expected "
                 f"{_percent(env.get('expect_proc_max'))}")
    lines.append(f"- power source: {AC_LINE.get(line or '', line or 'missing')} (ac_line_status "
                 f"{line or 'missing'})")
    if "stop_reason" in env:
        lines.append(f"- stop_reason: {env['stop_reason']}")
    w = power.work
    lines.append(f"- cal_work: {' '.join(f'{k} {v}' for k, v in w.items()) if w else 'missing'}")
    lines.append(f"- slowdown: {slowdown_text}")
    for video in videos:
        lines.append(f"- video (WMI): {' '.join(video)} Hz")
    window = next((r for r in runs if r.name == "window"), None)
    if window is not None:
        rows = _env_rows(window)
        lines.append(f"- probe (SDL, window run): driver {rows.get('driver')}, renderer "
                     f"{rows.get('renderer')}, display {rows.get('display')}, refresh "
                     f"{rows.get('refresh')} Hz, cores {rows.get('cores')}")
    lines += ["", "## Gates", "", "| Gate | Check | Result | Detail |", "|---|---|---|---|"]
    for g in gates:
        lines.append(f"| ({g.gate}) | {g.name} | {'pass' if g.ok else 'FAIL'} | "
                     f"{g.detail.replace('|', '/')} |")
    lines += ["", "## Runs", "", "| Run | Exit | Wall ms | CPU ms | Share | Capped | Timed out |",
              "|---|---|---|---|---|---|---|"]
    for r in runs:
        lines.append(f"| {r.name} | {r.exit} | {r.wall_ms} | {r.cpu_ms} | {r.share:.3f} | "
                     f"{int(r.capped)} | {int(r.timed_out)} |")
    lines += ["", "## Verdict rows", ""]
    for r in runs:
        # [DR-1.0.1 #379] The sound run's device and song rows too (D-11).
        verdict_rows = [(m, k, v) for m, k, v in r.rows
                        if m == "check" or (m == "input" and k in ("geometry", "picture"))
                        or (m == "sound" and k in SOUND_ROWS)
                        or k in ("exit", "end", "minimize", "restore", "ratio")]
        if not verdict_rows:
            continue
        lines += [f"### {r.name}", "", "```text"]
        lines += [f"{m}\t{k}\t{v}" for m, k, v in verdict_rows]
        lines += ["```", ""]
    return "\n".join(lines).rstrip() + "\n"


def summary(folder: pathlib.Path, headless: bool, baseline: pathlib.Path | None = None) -> int:
    gates, text = summarize(folder, headless, baseline)
    for g in gates:
        print(f"{'pass' if g.ok else 'FAIL'} ({g.gate}) {g.name}: {g.detail}")
    failed = sum(not g.ok for g in gates)
    print(f"result {'pass' if failed == 0 else 'fail'}: {len(gates) - failed} pass, {failed} fail")
    (folder / "summary.md").write_text(text, encoding="utf-8")
    return 0 if failed == 0 else 1


# ----------------------------------------------------------------------------------------- main


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="host_check.py", description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("prepare", help="the Sandbox package and its .wsb")
    p.add_argument("--vcruntime", help="vcruntime140.dll, or its folder")
    p.add_argument("--repo", default=str(pathlib.Path(__file__).resolve().parents[2]),
                   help="the repository root (default: this script's)")
    # [DR-1.0.1 #379] D-10.
    p.add_argument("--game-dir", help="the folder of the four original files the sound run reads "
                                      "(default: SJPORT_GAME_DIR, else SJ_decomp's sandbox)")
    s = sub.add_parser("summary", help="judge one host's run_host.ps1 folder")
    s.add_argument("folder", help="<out>/<label>")
    s.add_argument("--headless", action="store_true",
                   help="a -Headless rehearsal: refresh unknown, skips and fade's bands allowed")
    s.add_argument("--baseline", metavar="FOLDER",
                   help="<out>/<label> of the same display's 100 %% pass: the slowdown against "
                        "it (judged when expect_proc_max is under 100, else reported)")
    args = parser.parse_args(argv)
    try:
        if args.command == "prepare":
            prepare(pathlib.Path(args.repo), args.vcruntime, game_dir=args.game_dir)
            return 0
        return summary(pathlib.Path(args.folder), args.headless,
                       pathlib.Path(args.baseline) if args.baseline is not None else None)
    except CannotRun as e:
        print(f"host_check: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
