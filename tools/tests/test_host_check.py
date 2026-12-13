# [DR-1.0.1 #43] [DR-1.0.1 #60] [DR-1.0.1 #379]
"""Unit tests for tools/host_check/host_check.py (coding plan CP_43 §4, its amendment included;
#379: CP_379 HC-1 to HC-9): prepare on fake build trees and game folders, summary on fake
run_host.ps1 folders, one fault per gate, and run_host.ps1 read as text. No SJ_decomp, no build,
no PowerShell."""
from __future__ import annotations

import importlib.util
import io
import pathlib
import re
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from contextlib import redirect_stderr, redirect_stdout

_PATH = pathlib.Path(__file__).resolve().parents[1] / "host_check" / "host_check.py"
_SPEC = importlib.util.spec_from_file_location("host_check", _PATH)
assert _SPEC is not None and _SPEC.loader is not None
host_check = importlib.util.module_from_spec(_SPEC)
sys.modules["host_check"] = host_check
_SPEC.loader.exec_module(host_check)


def write(path: pathlib.Path, data: bytes | str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(data, str):
        data = data.encode("utf-8")
    path.write_bytes(data)


def run_main(*argv: str) -> tuple[int, str, str]:
    out, err = io.StringIO(), io.StringIO()
    with redirect_stdout(out), redirect_stderr(err):
        code = host_check.main(list(argv))
    return code, out.getvalue(), err.getvalue()


# ------------------------------------------------------------------------------------- prepare


class Prepare(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.base = pathlib.Path(self._tmp.name).resolve()  # prepare resolves the repository
        self.repo = self.base / "repo"
        for preset in ("msvc-release", "msvc-debug"):
            for name in host_check.PACKAGE_BINARIES:
                write(self.repo / "build" / preset / "bin" / name, f"{preset} {name}")
        write(self.repo / "tools" / "host_check" / "run_host.ps1", "# the script\n")
        self.runtime = self.base / "given" / "vcruntime140.dll"
        write(self.runtime, b"given runtime")
        self.vs = self.base / "pf86"
        # [DR-1.0.1 #379] The default game folder, SJ_decomp's sandbox beside the repository.
        self.default_game = self.game("default", self.base / "SJ_decomp" / "work" / "game" /
                                      "SPELLJAM")
        self.package = self.repo / "tmp" / "host_check" / "package"

    # [DR-1.0.1 #379] A game folder with the four files, each holding "<tag> <its name>".
    def game(self, tag: str, folder: pathlib.Path | None = None,
             names: tuple[str, ...] = host_check.GAME_FILES) -> pathlib.Path:
        folder = self.base / f"game-{tag}" if folder is None else folder
        folder.mkdir(parents=True, exist_ok=True)
        for name in names:
            write(folder / name, f"{tag} {name.upper()}")
        return folder

    def game_bytes(self) -> dict[str, bytes]:
        return {p.name: p.read_bytes() for p in (self.package / "game").iterdir()}

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def redist(self, version: str, data: str) -> pathlib.Path:
        path = (self.vs / "Microsoft Visual Studio" / "2019" / "BuildTools" / "VC" / "Redist" /
                "MSVC" / version / "x64" / "Microsoft.VC142.CRT" / "vcruntime140.dll")
        write(path, data)
        return path

    def prepare(self, vcruntime: str | None = None, environ: dict | None = None,
                roots: list | None = None, game_dir: str | None = None) -> pathlib.Path:
        with redirect_stdout(io.StringIO()):
            return host_check.prepare(self.repo, vcruntime, {} if environ is None else environ,
                                      [] if roots is None else roots, game_dir)

    def test_package_holds_exactly_the_release_files(self) -> None:
        # [DR-1.0.1 #379] HC-1: the emulator, its licence and game/ with the four originals.
        self.prepare(str(self.runtime))
        package = self.package
        names = sorted(p.name for p in package.iterdir())
        self.assertEqual(sorted(["sjport_probe.exe", "sjport.exe", "SDL3.dll", "nukedopl3.dll",
                                 "nukedopl3-LICENSE.txt", "vcruntime140.dll", "run_host.ps1",
                                 "game"]), names)
        for name in ("sjport_probe.exe", "sjport.exe", "SDL3.dll", "nukedopl3.dll",
                     "nukedopl3-LICENSE.txt"):
            self.assertEqual(f"msvc-release {name}".encode(), (package / name).read_bytes())
        self.assertEqual(b"given runtime", (package / "vcruntime140.dll").read_bytes())
        self.assertEqual(b"# the script\n", (package / "run_host.ps1").read_bytes())
        self.assertEqual({"ST6_GR1.XMI": b"default ST6_GR1.XMI", "STDPATCH.AD": b"default STDPATCH.AD",
                          "6.VOC": b"default 6.VOC", "4.VOC": b"default 4.VOC"}, self.game_bytes())

    def test_listing_names_the_game_files(self) -> None:
        out = io.StringIO()
        with redirect_stdout(out):
            host_check.prepare(self.repo, str(self.runtime), {}, [])
        for name in ("game/ST6_GR1.XMI", "game/STDPATCH.AD", "game/6.VOC", "game/4.VOC",
                     "nukedopl3.dll"):
            self.assertIn(name, out.getvalue())
        self.assertIn(f"game files from {self.default_game}", out.getvalue())

    # [DR-1.0.1 #379] HC-2: --game-dir, else SJPORT_GAME_DIR, else the default.
    def test_game_dir_option_first(self) -> None:
        given = self.game("given")
        env = self.game("env")
        self.prepare(str(self.runtime), {"SJPORT_GAME_DIR": str(env)}, game_dir=str(given))
        self.assertEqual(b"given 6.VOC", self.game_bytes()["6.VOC"])

    def test_game_dir_from_the_environment(self) -> None:
        env = self.game("env")
        self.prepare(str(self.runtime), {"SJPORT_GAME_DIR": str(env)})
        self.assertEqual(b"env 4.VOC", self.game_bytes()["4.VOC"])

    def test_game_dir_default_beside_the_repository(self) -> None:
        self.prepare(str(self.runtime), {"SJPORT_GAME_DIR": ""})
        self.assertEqual(b"default ST6_GR1.XMI", self.game_bytes()["ST6_GR1.XMI"])

    # [DR-1.0.1 #379] HC-3: a missing file is cannot-run, naming it; no fallback past a choice.
    def test_game_file_missing(self) -> None:
        for missing in ("ST6_GR1.XMI", "4.VOC"):
            with self.subTest(missing=missing):
                names = tuple(n for n in host_check.GAME_FILES if n != missing)
                folder = self.game(f"lacks-{missing}", names=names)
                with self.assertRaises(host_check.CannotRun) as caught:
                    self.prepare(str(self.runtime), game_dir=str(folder))
                self.assertIn(missing, str(caught.exception))
                for name in names:
                    self.assertNotIn(name, str(caught.exception))
                code, _, err = run_main("prepare", "--repo", str(self.repo), "--vcruntime",
                                        str(self.runtime), "--game-dir", str(folder))
                self.assertEqual(2, code)
                self.assertIn(missing, err)

    def test_no_fallback_past_the_option(self) -> None:
        lacking = self.game("lacking", names=("ST6_GR1.XMI", "STDPATCH.AD", "6.VOC"))
        env = self.game("env")
        with self.assertRaises(host_check.CannotRun) as caught:
            self.prepare(str(self.runtime), {"SJPORT_GAME_DIR": str(env)}, game_dir=str(lacking))
        self.assertIn("4.VOC", str(caught.exception))
        self.assertFalse(self.package.exists())

    def test_no_fallback_past_the_environment(self) -> None:
        with self.assertRaises(host_check.CannotRun):
            self.prepare(str(self.runtime), {"SJPORT_GAME_DIR": str(self.base / "nowhere")})

    # [DR-1.0.1 #379] HC-4: the emulator and its licence are required.
    def test_no_emulator_exits_2(self) -> None:
        for name in ("nukedopl3.dll", "nukedopl3-LICENSE.txt"):
            with self.subTest(name=name):
                path = self.repo / "build" / "msvc-release" / "bin" / name
                path.unlink()
                code, _, err = run_main("prepare", "--repo", str(self.repo), "--vcruntime",
                                        str(self.runtime), "--game-dir", str(self.default_game))
                self.assertEqual(2, code)
                self.assertIn(name, err)
                self.assertFalse(self.package.exists())
                write(path, f"msvc-release {name}")

    # [DR-1.0.1 #379] HC-5: names matched ignoring case, copied under the mode's names.
    def test_game_names_ignore_case(self) -> None:
        folder = self.base / "game-lower"
        write(folder / "st6_gr1.xmi", "lower st6")
        write(folder / "STDPATCH.AD", "upper patch")
        write(folder / "6.voc", "lower 6")
        write(folder / "4.VOC", "upper 4")
        self.prepare(str(self.runtime), game_dir=str(folder))
        self.assertEqual({"ST6_GR1.XMI": b"lower st6", "STDPATCH.AD": b"upper patch",
                          "6.VOC": b"lower 6", "4.VOC": b"upper 4"}, self.game_bytes())

    def test_wsb(self) -> None:
        wsb = self.prepare(str(self.runtime))
        self.assertEqual(self.repo / "tmp" / "host_check" / "sjport_host_check.wsb", wsb)
        root = ET.parse(wsb).getroot()
        self.assertEqual("Configuration", root.tag)
        self.assertEqual("Disable", root.findtext("vGPU"))
        self.assertEqual("Disable", root.findtext("Networking"))
        self.assertEqual("Disable", root.findtext("AudioInput"))
        folders = root.findall("MappedFolders/MappedFolder")
        self.assertEqual(2, len(folders))
        mapped = {f.findtext("SandboxFolder"): f for f in folders}
        self.assertEqual({r"C:\sjport\package", r"C:\sjport\out"}, set(mapped))
        package = mapped[r"C:\sjport\package"]
        out = mapped[r"C:\sjport\out"]
        self.assertEqual("true", package.findtext("ReadOnly"))
        self.assertEqual("false", out.findtext("ReadOnly"))
        for folder, want in ((package, "package"), (out, "out")):
            host = pathlib.Path(folder.findtext("HostFolder") or "")
            self.assertTrue(host.is_absolute(), host)
            self.assertTrue(host.is_dir(), host)
            self.assertEqual((self.repo / "tmp" / "host_check" / want).resolve(), host.resolve())
        command = root.findtext("LogonCommand/Command") or ""
        self.assertNotEqual("", command)
        self.assertIn(r"-File C:\sjport\package\run_host.ps1", command)
        self.assertIn(r"-Out C:\sjport\out", command)
        self.assertIn("-NoExit", command)
        self.assertIn("-Label sandbox", command)
        self.assertIn("-StartDelay 30", command)
        # The Sandbox runs uncapped (CP_43 D-8 Rev 2): the host with another renderer and display.
        self.assertNotIn("-Capped", command)
        self.assertNotIn("-CapPercent", command)
        self.assertNotIn("-ExpectProcMax", command)
        self.assertNotIn("-Headless", command)
        self.assertNotIn(str(self.repo.resolve()), command)

    def test_out_created_and_earlier_passes_kept(self) -> None:
        earlier = self.repo / "tmp" / "host_check" / "out" / "dev-laptop-59.9" / "done.txt"
        write(earlier, "done\n")
        self.prepare(str(self.runtime))
        self.assertTrue(earlier.is_file())

    def test_stale_package_file_removed(self) -> None:
        stale = self.repo / "tmp" / "host_check" / "package" / "old.dll"
        write(stale, "stale")
        self.prepare(str(self.runtime))
        self.assertTrue((self.repo / "tmp" / "host_check" / "package" / "sjport_probe.exe")
                        .is_file())
        self.assertFalse(stale.exists())

    def test_no_release_probe_exits_2(self) -> None:
        (self.repo / "build" / "msvc-release" / "bin" / "sjport_probe.exe").unlink()
        code, _, err = run_main("prepare", "--repo", str(self.repo), "--vcruntime",
                                str(self.runtime))
        self.assertEqual(2, code)
        self.assertIn("sjport_probe.exe", err)
        self.assertFalse((self.repo / "tmp" / "host_check" / "package").exists())

    def test_no_runtime_exits_2(self) -> None:
        with self.assertRaises(host_check.CannotRun):
            self.prepare(None, {}, [self.vs])
        missing = str(self.base / "nowhere" / "vcruntime140.dll")
        code, _, err = run_main("prepare", "--repo", str(self.repo), "--vcruntime", missing)
        self.assertEqual(2, code)
        self.assertIn("--vcruntime", err)

    def test_vcruntime_option_first(self) -> None:
        redist = self.base / "redist"
        write(redist / "x64" / "Microsoft.VC142.CRT" / "vcruntime140.dll", "from the variable")
        self.redist("14.29.30133", "from the roots")
        self.prepare(str(self.runtime.parent), {"VCToolsRedistDir": str(redist)}, [self.vs])
        package = self.repo / "tmp" / "host_check" / "package"
        self.assertEqual(b"given runtime", (package / "vcruntime140.dll").read_bytes())

    def test_redist_variable_before_the_search(self) -> None:
        redist = self.base / "redist"
        write(redist / "x64" / "Microsoft.VC142.CRT" / "vcruntime140.dll", "from the variable")
        self.redist("14.29.30133", "from the roots")
        self.prepare(None, {"VCToolsRedistDir": str(redist)}, [self.vs])
        package = self.repo / "tmp" / "host_check" / "package"
        self.assertEqual(b"from the variable", (package / "vcruntime140.dll").read_bytes())

    def test_highest_msvc_version_picked(self) -> None:
        self.redist("14.29.30133", "14.29")
        self.redist("14.28.29910", "14.28")
        self.redist("14.9.1", "14.9")
        self.prepare(None, {}, [self.vs])
        package = self.repo / "tmp" / "host_check" / "package"
        self.assertEqual(b"14.29", (package / "vcruntime140.dll").read_bytes())


# ------------------------------------------------------------------------------------- summary

ENV_ROWS = ("env\tdriver\twindows\nenv\trenderer\tdirect3d11\nenv\tdisplay\t1920x1200 "
            "Built-in Display\nenv\trefresh\t59.94\nenv\tcores\t8\n")

FADE_ROWS = ("fade\tin\t1 raw 920 ms port 920 ms content pass picture pass 960x720 ok\n"
             "fade\tout\t1 raw 890 ms port 890 ms content pass picture pass 960x720 ok\n"
             "fade\tin_timed\t1 raw 1840 ms port 1840 ms content pass picture pass 960x720 ok\n")

# Each probe run's verdict and end rows (its env rows and exit row are added).
PROBE_BODY = {
    "window": "window\tstart\t700 steps\nwindow\tsteps\t700\nwindow\tend\tframes\n",
    "input-auto": ("input\tstart\tauto\ncheck\tgeometry\tpass ok\ncheck\tmaximize\tpass ok\n"
                   "check\tkeys\tpass ok\ncheck\tstall\tpass raw 300 ms\n"
                   "check\tsleep\tpass 100 ms of port time\ninput\tend\tclosed\n"),
    "clock": ("clock\tstart\t60 s\ncheck\tbusy_block\tpass ok\nclock\tminimize\tdone\n"
              "clock\trestore\tdone\ncheck\trate_game\tpass 100.00 per s\n"
              "check\trate_bios\tpass 18.21 per s\nclock\tratio\t5.49\n"
              "check\tcatch_up\tpass calls 5802, ticks counted 5802\n"
              "check\tstalls\tpass 1, longest 2004 ms raw\n"
              "check\tunfocused\tpass 100.00 per s over 10.0 s\n"
              "check\tminimized\tpass 99.99 per s over 10.0 s\nclock\tend\tdone\n"),
    "fade": ("fade\tstart\t4 cycles\ncheck\tmode_set\tpass ok\n" + FADE_ROWS +
             "check\tfade_out\tpass ok\ncheck\tfade_in\tpass ok\ncheck\tfade_in_timed\tpass ok\n"
             "check\tpictures\tpass ok\nfade\tend\tdone\n"),
    "modules": ("modules\tstart\t4 entries\ncheck\timage\tpass ok\ncheck\tslots\tpass ok\n"
                "modules\tend\t4 entries\n"),
    # [DR-1.0.1 #379] The sound run on a real device (CP_379 D-5).
    "sound": ("sound\tstart\tsong 5, at most 60 s\n"
              "check\tinstallation\tpass ST6_GR1.XMI STDPATCH.AD 6.VOC 4.VOC\n"
              "sound\tdriver\twindows\nsound\taudio\t(default)\nsound\tdevice\tsounding\n"
              "sound\tbusy\t2000\nsound\tminimize\tdone\nsound\trestore\tdone\n"
              "sound\tsong\t48012 ended\n"
              "check\tsong_time\tpass 48012 ms ended (want 47520-48480)\n"
              "check\tphases\tpass unfocused 10.0 s, minimized 10.0 s, busy block done\n"
              "sound\teffect\t6 48020\nsound\teffect\t4 49030\nsound\tend\tdone\n"),
}
MODES = {"window": "window", "window-uncapped": "window", "input-auto": "input",
         "clock": "clock", "fade": "fade", "modules": "modules", "sound": "sound"}

# CP_43 D-14's nine wall-clock timing verdicts, listed here rather than read from host_check, so
# that a name dropped from its set is caught; [DR-1.0.1 #379] and the sound run's two (CP_379
# D-11).
CAPPED_TIMING = (("input-auto", "stall"), ("input-auto", "sleep"), ("clock", "busy_block"),
                 ("clock", "stalls"), ("clock", "unfocused"), ("clock", "minimized"),
                 ("fade", "fade_out"), ("fade", "fade_in"), ("fade", "fade_in_timed"),
                 ("sound", "song_time"), ("sound", "phases"))


def powercfg_en(ac: int = 100, dc: int = 100) -> bytes:
    """powercfg /q SCHEME_CURRENT SUB_PROCESSOR PROCTHROTTLEMAX as an English Windows writes it."""
    return ("Power Scheme GUID: 381b4222-f694-41f0-9685-ff5bb260df2e  (Balanced)\r\n"
            "  Subgroup GUID: 54533251-82be-4824-96c1-47b60b740d00  (Processor power management)\r\n"
            "    GUID Alias: SUB_PROCESSOR\r\n"
            "    Power Setting GUID: bc5038f7-23e0-4960-96da-33abaf5935ec  (Maximum processor "
            "state)\r\n"
            "      GUID Alias: PROCTHROTTLEMAX\r\n"
            "      Minimum Possible Setting: 0x00000000\r\n"
            "      Maximum Possible Setting: 0x00000064\r\n"
            "      Possible Settings increment: 0x00000001\r\n"
            "      Possible Settings units: %\r\n"
            f"    Current AC Power Setting Index: 0x{ac:08x}\r\n"
            f"    Current DC Power Setting Index: 0x{dc:08x}\r\n").encode("ascii")


def powercfg_de(ac: int, dc: int) -> bytes:
    """The same in German, in the console's OEM code page as powercfg writes it when redirected."""
    return ("GUID des Energieschemas: 381b4222-f694-41f0-9685-ff5bb260df2e  (Ausbalanciert)\r\n"
            "  GUID der Untergruppe: 54533251-82be-4824-96c1-47b60b740d00  "
            "(Prozessorenergieverwaltung)\r\n"
            "    GUID-Alias: SUB_PROCESSOR\r\n"
            "    GUID der Energieeinstellung: bc5038f7-23e0-4960-96da-33abaf5935ec  (Maximaler "
            "Leistungszustand des Prozessors)\r\n"
            "      GUID-Alias: PROCTHROTTLEMAX\r\n"
            "      Minimale mögliche Einstellung: 0x00000000\r\n"
            "      Maximale mögliche Einstellung: 0x00000064\r\n"
            "      Mögliche Einstellungen in Schritten von: 0x00000001\r\n"
            "      Einheiten der möglichen Einstellungen: %\r\n"
            f"    Index der aktuellen Wechselstromeinstellung: 0x{ac:08x}\r\n"
            f"    Index der aktuellen Gleichstromeinstellung: 0x{dc:08x}\r\n").encode("cp850")


class Host:
    """A fake run_host.ps1 folder that passes every gate; tests then change one thing."""

    def __init__(self, folder: pathlib.Path, capped: bool = False) -> None:
        self.folder = folder
        self.capped = capped
        self.env = {"label": folder.name, "date": "2026-11-04T18:00:00",
                    "os": "Microsoft Windows 11 Enterprise 10.0.26100",
                    "cpu": "Fake Core i7-1185G7 @ 3.00GHz", "cpu_mhz_max": "3000",
                    "logical_processors": "8", "ram_mb": "32000"}
        if capped:
            self.env.update({"cap_percent": "25", "cpu_rate": "312"})
        self.env.update({"capped": "1" if capped else "0", "headless": "0"})
        if capped:
            self.env["cap_error"] = "none"
        self.env.update({"expect_proc_max": "100", "proc_max_ac": "100", "proc_max_dc": "100",
                         "ac_line_status": "1"})
        self.powercfg: bytes | None = powercfg_en(100, 100)
        self.selftest = {"exit_code": "exit=3",
                         "timeout": "exit=124\telapsed_ms=2010\talive=0",
                         "cal_uncapped": "share=0.9900\tcpu_ms=2970\twall_ms=3000\tgap_ms=0.50",
                         "cal_work": "iterations=1000000\tcpu_ms=1000\twall_ms=1010\tshare=0.99\t"
                                     "cpu_mhz=4500"}
        if capped:
            self.selftest["cal_capped"] = "share=0.2490\tcpu_ms=747\twall_ms=3000\tgap_ms=45.00"
        # run -> [exit, wall_ms, cpu_ms, timed_out, capped]
        c = 1 if capped else 0
        self.runs = {"window": [0, 10000, 500 if capped else 1000, 0, c],
                     "input-auto": [0, 4000, 400, 0, c],
                     "clock": [0, 62000, 3000 if capped else 9000, 0, c],
                     "fade": [0, 25000, 1500 if capped else 4000, 0, c],
                     "modules": [0, 3000, 300, 0, c],
                     "sound": [0, 53000, 2000, 0, c],  # [DR-1.0.1 #379]
                     "sjport": [1, 500, 100, 0, c]}
        if capped:
            self.runs = {"window-uncapped": [0, 10000, 1000, 0, 0], **self.runs}
        self.probe = {name: ENV_ROWS + body for name, body in PROBE_BODY.items()}
        if capped:
            self.probe["window-uncapped"] = ENV_ROWS + PROBE_BODY["window"]
        # [DR-1.0.1 #60] sjport runs under nosuchdriver: exit 1, nothing on stderr (CP_60 D-12).
        self.stderr = {"sjport": ""}
        self.done = True
        self.stopped = False  # only env.tsv and powercfg.txt, as the power check leaves them

    def power(self, ac: int, dc: int, expect: int) -> Host:
        """The Maximum processor state read (the file and env.tsv agreeing) and declared."""
        self.powercfg = powercfg_en(ac, dc)
        self.env.update({"proc_max_ac": str(ac), "proc_max_dc": str(dc),
                         "expect_proc_max": str(expect)})
        return self

    def work_cpu(self, cpu_ms: int) -> Host:
        self.selftest["cal_work"] = (f"iterations=1000000\tcpu_ms={cpu_ms}\twall_ms={cpu_ms + 10}"
                                     f"\tshare=0.99\tcpu_mhz=1400")
        return self

    def write(self) -> pathlib.Path:
        self.folder.mkdir(parents=True, exist_ok=True)
        write(self.folder / "env.tsv",
              "".join(f"{k}\t{v}\n" for k, v in self.env.items()) +
              "video\tFake Graphics\t1920x1200\t59\n")
        if self.powercfg is not None:
            write(self.folder / "powercfg.txt", self.powercfg)
        if self.stopped:
            return self.folder
        write(self.folder / "selftest.tsv",
              "".join(f"{k}\t{v}\n" for k, v in self.selftest.items()))
        lines = ["run\texit\twall_ms\tcpu_ms\ttimed_out\tcapped"]
        for name, fields in self.runs.items():
            lines.append("\t".join([name] + [str(f) for f in fields]))
            if name in self.probe:
                exit_row = f"{MODES[name]}\texit\t{fields[0]}\n" if fields[3] == 0 else ""
                write(self.folder / name / "probe.tsv",
                      "mode\tkey\tvalue\n" + self.probe[name] + exit_row)
            write(self.folder / name / "stderr.txt", self.stderr.get(name, ""))
        write(self.folder / "runs.tsv", "\n".join(lines) + "\n")
        if self.done:
            write(self.folder / "done.txt", "done\n")
        return self.folder


class Summary(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.base = pathlib.Path(self._tmp.name)

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def host(self, capped: bool = False, label: str | None = None) -> Host:
        name = label or ("capped" if capped else "dev-laptop-59.9")
        return Host(self.base / name, capped)

    def baseline(self) -> pathlib.Path:
        """The full-speed pass the slowed one is measured against: cal_work 1000 ms of CPU."""
        return self.host(label="dev-laptop-59.9").write()

    def slowed(self, cpu_ms: int = 3200) -> Host:
        return self.host(label="dev-laptop-59.9-cpu30").power(30, 30, 30).work_cpu(cpu_ms)

    def summarize(self, host: Host, *flags: str) -> tuple[int, str]:
        code, out, _ = run_main("summary", str(host.write()), *flags)
        self.assertIn("result ", out)
        return code, out

    def assert_fails(self, host: Host, gate: str, *flags: str) -> str:
        code, out = self.summarize(host, *flags)
        self.assertEqual(1, code, out)
        failed = [line for line in out.splitlines() if line.startswith("FAIL")]
        self.assertTrue(failed, out)
        self.assertTrue(any(gate in line for line in failed), out)
        return "\n".join(failed)

    def assert_passes(self, host: Host, *flags: str) -> str:
        code, out = self.summarize(host, *flags)
        self.assertEqual(0, code, out)
        self.assertNotIn("FAIL", out)
        return out

    def fail_check(self, host: Host, run: str, name: str, exit_code: int = 1) -> Host:
        before = host.probe[run]
        host.probe[run] = before.replace(f"check\t{name}\tpass", f"check\t{name}\tfail")
        self.assertNotEqual(before, host.probe[run], f"{run} has no passing {name} check")
        host.runs[run][0] = exit_code
        return host

    # ----------------------------------------------------------------------------- passing

    def test_passing_host(self) -> None:
        host = self.host()
        out = self.assert_passes(host)
        # Every gate letter judged something.
        for gate in "abcdef":
            self.assertIn(f"pass ({gate})", out)
        self.assertIn("pass (a) no job", out)
        self.assertIn("pass (b) cap state", out)
        self.assertIn("pass (c) fade content: 3 fades", out)
        self.assertIn("pass (f) power: AC 100 %, DC 100 %", out)
        self.assertIn("pass (f) cal_work: iterations 1000000", out)
        self.assertNotIn("slowdown", out)  # neither declared nor given a baseline
        md = (host.folder / "summary.md").read_text(encoding="utf-8")
        self.assertIn("Result: pass", md)
        self.assertIn("refresh 59.94", md)
        self.assertIn("Fake Core i7-1185G7", md)
        self.assertIn("cpu_mhz_max: 3000", md)
        self.assertNotIn("cap_percent", md)
        self.assertIn("Maximum processor state 100 % plugged in, 100 % on battery", md)
        self.assertIn("power source: plugged in (ac_line_status 1)", md)
        self.assertIn("cal_work: iterations 1000000 cpu_ms 1000", md)
        self.assertIn("slowdown: not measured (no --baseline)", md)
        self.assertIn("check\tminimized\tpass", md)

    def test_passing_capped_host(self) -> None:
        host = self.host(capped=True)
        out = self.assert_passes(host)
        self.assertIn("pass (b) window-uncapped", out)
        self.assertIn("pass (a) cal_capped", out)
        self.assertIn("pass (a) cap_error", out)
        self.assertIn("cap_percent: 25", (host.folder / "summary.md").read_text(encoding="utf-8"))

    def test_missing_folder_exits_2(self) -> None:
        code, _, err = run_main("summary", str(self.base / "nothing"))
        self.assertEqual(2, code)
        self.assertIn("not a folder", err)

    # ------------------------------------------------------------------------ (c) verdicts

    def test_check_fail_with_exit_0(self) -> None:
        host = self.fail_check(self.host(), "clock", "rate_game", exit_code=0)
        self.assert_fails(host, "clock exit follows verdicts")

    def test_input_picture_fail_with_exit_0(self) -> None:
        host = self.host()
        host.probe["input-auto"] += "input\tpicture\t03 fail windowed 1280x960 rect …\n"
        self.assert_fails(host, "input-auto exit follows verdicts")

    def test_input_geometry_fail_with_exit_0(self) -> None:
        host = self.host()
        host.probe["input-auto"] += "input\tgeometry\tfail client 960x720\n"
        self.assert_fails(host, "input-auto exit follows verdicts")

    def test_exit_row_unequal_to_runs_tsv(self) -> None:
        host = self.host()
        host.probe["modules"] += "modules\texit\t1\n"
        self.assert_fails(host, "modules exit row")

    def test_failed_run_that_exits_1_still_fails(self) -> None:
        host = self.fail_check(self.host(), "fade", "pictures")
        code, out = self.summarize(host)
        self.assertEqual(1, code)
        self.assertIn("pass (c) fade exit follows verdicts", out)
        self.assertIn("FAIL (c) fade passes", out)

    def test_exit_1_without_a_failed_verdict(self) -> None:
        # A probe run that ended badly on its own (closed, a row not written): both gates name it.
        host = self.host()
        host.runs["modules"][0] = 1
        code, out = self.summarize(host)
        self.assertEqual(1, code, out)
        self.assertIn("FAIL (c) modules exit follows verdicts", out)
        self.assertIn("FAIL (c) modules passes", out)

    def test_skip(self) -> None:
        host = self.host()
        host.probe["clock"] = host.probe["clock"].replace("minimized\tpass", "minimized\tskip")
        self.assert_fails(host, "clock passes")

    def test_wrong_end_row(self) -> None:
        host = self.host()
        host.probe["modules"] = host.probe["modules"].replace("end\t4 entries", "end\t2 entries")
        self.assert_fails(host, "modules passes")

    # ----------------------------------------------------- (c) the stress test (D-14)

    def test_capped_timing_reported(self) -> None:
        host = self.fail_check(self.host(capped=True), "input-auto", "sleep")
        out = self.assert_passes(host)
        self.assertIn("reported (capped) sleep", out)
        self.assertIn("pass (c) input-auto exit follows verdicts: exit 1", out)

    def test_capped_reported_set(self) -> None:
        self.assertEqual(11, len(CAPPED_TIMING))  # [DR-1.0.1 #379] nine and sound's two
        for run, name in CAPPED_TIMING:
            with self.subTest(run=run, name=name):
                host = self.fail_check(self.host(capped=True, label=f"c-{run}-{name}"), run, name)
                out = self.assert_passes(host)
                self.assertIn(f"reported (capped) {name}", out)

    def test_capped_clock_rate_judged(self) -> None:
        for name in ("rate_game", "rate_bios", "catch_up"):
            with self.subTest(name=name):
                host = self.fail_check(self.host(capped=True, label=f"c-{name}"), "clock", name)
                failed = self.assert_fails(host, "clock passes")
                self.assertIn(f"failed {name}", failed)

    def test_capped_functional_judged(self) -> None:
        for run, name in (("input-auto", "keys"), ("fade", "mode_set"), ("fade", "pictures"),
                          ("modules", "slots")):
            with self.subTest(run=run, name=name):
                host = self.fail_check(self.host(capped=True, label=f"c-{name}"), run, name)
                self.assert_fails(host, f"{run} passes")

    def test_uncapped_timing_judged(self) -> None:
        for run, name in (("input-auto", "sleep"), ("fade", "fade_in")):
            with self.subTest(run=run, name=name):
                host = self.fail_check(self.host(label=f"u-{name}"), run, name)
                failed = self.assert_fails(host, f"{run} passes")
                self.assertNotIn("reported", failed)

    def test_capped_timed_out(self) -> None:
        host = self.host(capped=True)
        host.runs["clock"] = [124, 180000, 3000, 1, 1]
        self.assert_fails(host, "(b) clock")

    def test_capped_reported_with_exit_0(self) -> None:
        host = self.fail_check(self.host(capped=True), "input-auto", "sleep", exit_code=0)
        self.assert_fails(host, "input-auto exit follows verdicts")

    def test_fade_content(self) -> None:
        # A reported band keeps its content judged, capped and --headless alike.
        host = self.fail_check(self.host(capped=True), "fade", "fade_in")
        host.probe["fade"] = host.probe["fade"].replace(
            "in\t1 raw 920 ms port 920 ms content pass", "in\t1 raw 920 ms port 920 ms content fail")
        failed = self.assert_fails(host, "fade content", "--headless")
        self.assertIn("content wrong: in 1", failed)
        self.assertNotIn("fade passes", failed)
        host = self.host(capped=True, label="no-fade-rows")
        host.probe["fade"] = host.probe["fade"].replace(FADE_ROWS, "")
        failed = self.assert_fails(host, "fade content", "--headless")
        self.assertIn("no fade out|in|in_timed row", failed)

    # ----------------------------------------------------------------------- (b) runs, env

    def test_missing_run(self) -> None:
        host = self.host()
        del host.runs["fade"]
        self.assert_fails(host, "(b) fade")

    def test_timed_out_run(self) -> None:
        host = self.host()
        host.runs["clock"] = [124, 180000, 9000, 1, 0]
        self.assert_fails(host, "(b) clock")

    def test_no_refresh_row(self) -> None:
        host = self.host()
        host.probe["window"] = host.probe["window"].replace("env\trefresh\t59.94\n", "")
        self.assert_fails(host, "window env")

    def test_refresh_unknown(self) -> None:
        host = self.host()
        host.probe["fade"] = host.probe["fade"].replace("refresh\t59.94", "refresh\tunknown")
        self.assert_fails(host, "fade env")

    def test_not_done(self) -> None:
        host = self.host()
        host.done = False
        failed = self.assert_fails(host, "done.txt")
        self.assertIn("missing: unfinished", failed)

    def test_stopped_folder(self) -> None:
        host = self.host(label="stopcheck").power(100, 100, 30)
        host.env["stop_reason"] = "Maximum processor state 100 % (plugged in), expected 30 %"
        host.stopped = True
        failed = self.assert_fails(host, "done.txt")
        self.assertIn("FAIL (b) done.txt: missing: stopped by the power check: Maximum processor "
                      "state 100 % (plugged in), expected 30 %", failed)
        self.assertIn("FAIL (f) power: 100, want 30", failed)
        self.assertFalse((host.folder / "selftest.tsv").exists())

    # ------------------------------------------------------------------- (a), (b) cap state

    def test_uncapped_with_cal_capped(self) -> None:
        host = self.host()
        host.selftest["cal_capped"] = "share=0.2490\tcpu_ms=747\twall_ms=3000\tgap_ms=45.00"
        failed = self.assert_fails(host, "(a) no job")
        self.assertIn("cal_capped", failed)

    def test_uncapped_with_cap_rows(self) -> None:
        host = self.host()
        host.env["cap_percent"] = "25"
        self.assert_fails(host, "(a) no job")

    def test_capped_without_cal_capped(self) -> None:
        host = self.host(capped=True)
        del host.selftest["cal_capped"]
        self.assert_fails(host, "(a) cal_capped")

    def test_cap_state(self) -> None:
        cases = {"uncapped pass, clock capped": (False, "clock", 1),
                 "capped pass, clock uncapped": (True, "clock", 0),
                 "window-uncapped capped": (True, "window-uncapped", 1)}
        for case, (capped, run, value) in cases.items():
            with self.subTest(case):
                host = self.host(capped=capped, label=case.replace(" ", "-").replace(",", ""))
                host.runs[run][4] = value
                failed = self.assert_fails(host, "(b) cap state")
                self.assertIn(f"{run} capped {value}", failed)

    def test_cap_state_missing(self) -> None:
        host = self.host()
        del host.env["capped"]
        self.assert_fails(host, "(b) cap state")

    # ---------------------------------------------------------------------- (a) self-test

    def test_exit_code_lost(self) -> None:
        host = self.host()
        host.selftest["exit_code"] = "exit=0"
        self.assert_fails(host, "exit_code")

    def test_timeout_alive(self) -> None:
        host = self.host()
        host.selftest["timeout"] = "exit=124\telapsed_ms=2010\talive=1"
        self.assert_fails(host, "timeout")

    def test_timeout_slow(self) -> None:
        host = self.host()
        host.selftest["timeout"] = "exit=124\telapsed_ms=30010\talive=0"
        self.assert_fails(host, "timeout")

    def test_cal_capped_too_high(self) -> None:
        host = self.host(capped=True)
        host.selftest["cal_capped"] = "share=0.9500\tgap_ms=0.50"
        self.assert_fails(host, "cal_capped")

    def test_cal_capped_too_low(self) -> None:
        host = self.host(capped=True)
        host.selftest["cal_capped"] = "share=0.1000\tgap_ms=80.00"
        self.assert_fails(host, "cal_capped")

    def test_cal_capped_edges(self) -> None:
        for share, ok in (("0.1250", True), ("0.2875", True), ("0.1240", False),
                          ("0.2880", False)):
            with self.subTest(share=share):
                host = self.host(capped=True)
                host.selftest["cal_capped"] = f"share={share}\tgap_ms=40.00"
                code, out = self.summarize(host)
                self.assertEqual(0 if ok else 1, code, out)

    def test_cal_uncapped_low(self) -> None:
        host = self.host()
        host.selftest["cal_uncapped"] = "share=0.5000\tgap_ms=0.50"
        self.assert_fails(host, "cal_uncapped")

    def test_cap_error(self) -> None:
        host = self.host(capped=True)
        host.env["cap_error"] = "SetInformationJobObject: The request is not supported."
        self.assert_fails(host, "cap_error")

    # --------------------------------------------------------------------------- (d) sjport
    # [DR-1.0.1 #60] sjport runs under nosuchdriver and ends before start-up (CP_60 D-12).

    def test_sjport_passes_with_exit_1_and_no_fatal(self) -> None:
        out = self.assert_passes(self.host())
        self.assertIn("pass (d) sjport: exit 1, stderr lacks 'Internal error'", out)

    def test_sjport_exit_0(self) -> None:
        host = self.host()
        host.runs["sjport"][0] = 0
        self.assert_fails(host, "(d) sjport")

    def test_sjport_start_up_ran(self) -> None:
        # The runner lost nosuchdriver: start-up ran and the dispatcher reached sj_main.
        host = self.host()
        host.stderr["sjport"] = "Internal error: sj_main.\n"
        failed = self.assert_fails(host, "(d) sjport")
        self.assertIn("stderr has 'Internal error'", failed)

    def test_sjport_dll_missing(self) -> None:
        host = self.host()
        host.runs["sjport"][0] = 3221225781
        code, out = self.summarize(host)
        self.assertEqual(1, code)
        self.assertIn("a DLL is missing", out)

    # ------------------------------------------------------------------------------ (e) CPU

    def test_clock_cpu_bound(self) -> None:
        # window's share 0.1 x 62000 ms + 2000 x 1.0 + 1000 = 9200 ms.
        host = self.host()
        host.runs["clock"][2] = 9200
        self.assert_passes(host)
        host.runs["clock"][2] = 9201
        self.assert_fails(host, "clock CPU")

    def test_fade_cpu_bound(self) -> None:
        # window's share 0.1 x 25000 ms + 2000 = 4500 ms.
        host = self.host()
        host.runs["fade"][2] = 4500
        self.assert_passes(host)
        host.runs["fade"][2] = 4501
        self.assert_fails(host, "fade CPU")

    def test_share_near_the_ceiling(self) -> None:
        host = self.host()
        host.runs["modules"][2] = int(0.92 * 3000)  # 0.92 of an uncapped ceiling
        self.assert_fails(host, "modules share")

    def test_capped_share_near_the_ceiling(self) -> None:
        host = self.host(capped=True)
        host.runs["input-auto"][2] = int(0.92 * 0.25 * 4000)  # 0.92 of the 0.25 ceiling
        self.assert_fails(host, "input-auto share")

    def test_capped_run_judged_by_the_capped_window(self) -> None:
        # The uncapped window's share (0.1) would allow 0.1 x 62000 + 2000 x 0.25 + 1000 = 7700
        # ms; the capped window's (0.05) allows 4600.
        host = self.host(capped=True)
        host.runs["clock"][2] = 5000
        self.assert_fails(host, "clock CPU")

    def test_slowed_cpu_allowance_scaled(self) -> None:
        # s = 3200 / 1000 = 3.2: fade 0.1 x 25000 + 2000 x 3.2 = 8900 ms; clock 0.1 x 62000 +
        # 2000 x 1.0 (the busy block spins wall time: not scaled) + 1000 x 3.2 = 11400 ms.
        base = self.baseline()
        for run, allowed in (("fade", 8900), ("clock", 11400)):
            with self.subTest(run=run):
                host = self.slowed()
                host.runs[run][2] = allowed
                self.assert_passes(host, "--baseline", str(base))
                host.runs[run][2] = allowed + 1
                self.assert_fails(host, f"{run} CPU", "--baseline", str(base))

    # ------------------------------------------------------------------- (f1) power

    def test_parse_powercfg(self) -> None:
        parse = host_check.parse_powercfg
        self.assertEqual(("100", "100"), parse(powercfg_en().decode("ascii")))
        self.assertEqual(("30", "100"), parse(powercfg_en(30, 100).decode("ascii")))
        german = powercfg_de(30, 100).decode("utf-8", errors="replace")
        self.assertIn("Wechselstromeinstellung", german)
        self.assertEqual(("30", "100"), parse(german))
        self.assertEqual(("unknown", "unknown"), parse("0x00000064\r\n"))
        self.assertEqual(("unknown", "unknown"), parse("no values\r\n"))
        self.assertEqual(("unknown", "30"), parse("0x65 0x1e"))
        self.assertEqual(("0", "unknown"), parse("0x0 0xffffffff"))

    def test_power_rows_missing(self) -> None:
        cases = {"powercfg.txt": (lambda h: setattr(h, "powercfg", None), "(f) power"),
                 "ac_line_status": (lambda h: h.env.pop("ac_line_status"), "(f) power"),
                 "expect_proc_max": (lambda h: h.env.pop("expect_proc_max"), "(f) power"),
                 "cal_work": (lambda h: h.selftest.pop("cal_work"), "(f) cal_work")}
        for missing, (change, gate) in cases.items():
            with self.subTest(missing):
                host = self.host(label=f"no-{missing}")
                change(host)
                failed = self.assert_fails(host, gate)
                self.assertIn(f"{missing} missing", failed)

    def test_forgotten_slowdown(self) -> None:
        host = self.host().power(30, 30, 100)
        failed = self.assert_fails(host, "(f) power")
        self.assertIn("30, want 100", failed)

    def test_on_battery(self) -> None:
        host = self.host()
        host.env["ac_line_status"] = "0"
        failed = self.assert_fails(host, "(f) power")
        self.assertIn("on battery: plug the machine in", failed)

    def test_powercfg_localized(self) -> None:
        # German labels; AC 30 and DC 100 tell the two apart.
        base = self.baseline()
        host = self.slowed(3000)
        host.powercfg = powercfg_de(30, 100)
        host.env.update({"proc_max_ac": "30", "proc_max_dc": "100"})
        out = self.assert_passes(host, "--baseline", str(base))
        self.assertIn("pass (f) power: AC 30 %, DC 100 %", out)
        self.assertIn("pass (f) slowdown: slowdown 3.00 against dev-laptop-59.9", out)

    def test_runner_parse_disagrees(self) -> None:
        host = self.host()
        host.env["proc_max_ac"] = "30"
        failed = self.assert_fails(host, "(f) power")
        self.assertIn("but powercfg.txt reads 100, 100", failed)

    def test_unknown_power_default(self) -> None:
        host = self.host()
        host.powercfg = b"The power scheme, subgroup or setting specified does not exist.\r\n"
        host.env.update({"proc_max_ac": "unknown", "proc_max_dc": "unknown"})
        out = self.assert_passes(host)
        self.assertIn("the state unknown, accepted at 100 %", out)

    # ------------------------------------------------------------ (f2), (f3) speed

    def test_slowed_pass(self) -> None:
        base = self.baseline()
        host = self.slowed(3200)
        out = self.assert_passes(host, "--baseline", str(base))
        self.assertIn("pass (f) power: AC 30 %, DC 30 %", out)
        self.assertIn("pass (f) slowdown: slowdown 3.20 against dev-laptop-59.9 (want >= 1.50)",
                      out)
        md = (host.folder / "summary.md").read_text(encoding="utf-8")
        self.assertIn("slowdown: slowdown 3.20 against dev-laptop-59.9 (judged)", md)

    def test_slowed_without_baseline(self) -> None:
        failed = self.assert_fails(self.slowed(), "(f) slowdown")
        self.assertIn("--baseline", failed)

    def test_slowdown_edges(self) -> None:
        base = self.baseline()
        for cpu_ms, ok in ((1500, True), (1490, False)):
            with self.subTest(cpu_ms=cpu_ms):
                host = self.slowed(cpu_ms)
                code, out = self.summarize(host, "--baseline", str(base))
                self.assertEqual(0 if ok else 1, code, out)
                self.assertIn(f"slowdown {cpu_ms / 1000:.2f} against", out)

    def test_slowed_unknown_state(self) -> None:
        base = self.baseline()
        host = self.slowed()
        host.powercfg = b"no values here\r\n"
        host.env.update({"proc_max_ac": "unknown", "proc_max_dc": "unknown"})
        failed = self.assert_fails(host, "(f) power", "--baseline", str(base))
        self.assertIn("the state unknown, want 30", failed)

    def test_baseline_checks(self) -> None:
        cases = {"read at 30": lambda h: h.power(30, 30, 30),
                 "on battery": lambda h: h.env.__setitem__("ac_line_status", "0"),
                 "another cpu": lambda h: h.env.__setitem__("cpu", "Another CPU"),
                 "other logical processors": lambda h: h.env.__setitem__("logical_processors",
                                                                          "4"),
                 "other iterations": lambda h: h.selftest.__setitem__(
                     "cal_work", "iterations=2000000\tcpu_ms=1000\twall_ms=1010\tshare=0.99"),
                 "contended": lambda h: h.selftest.__setitem__(
                     "cal_work", "iterations=1000000\tcpu_ms=1000\twall_ms=2000\tshare=0.50"),
                 "no cal_work": lambda h: h.selftest.pop("cal_work")}
        for case, change in cases.items():
            with self.subTest(case):
                base = self.host(label=f"base-{case.replace(' ', '-')}")
                change(base)
                base.write()
                host = self.slowed()
                self.assert_fails(host, "(f) slowdown", "--baseline", str(base.folder))

    def test_missing_baseline_folder(self) -> None:
        host = self.slowed()
        code, _, err = run_main("summary", str(host.write()), "--baseline",
                                str(self.base / "nothing"))
        self.assertEqual(2, code)
        self.assertIn("--baseline", err)
        self.assertFalse((host.folder / "summary.md").exists())

    def test_baseline_reported_undeclared(self) -> None:
        # A 100 % pass (the Sandbox, another rate) with --baseline: reported, never judged.
        base = self.baseline()
        host = self.host(label="sandbox").work_cpu(3000)
        host.env["cpu"] = "Virtual CPU"
        out = self.assert_passes(host, "--baseline", str(base))
        self.assertIn("pass (f) slowdown: reported, not judged (expected 100 %): slowdown 3.00 "
                      "against dev-laptop-59.9", out)

    def test_cal_work_contended(self) -> None:
        host = self.host()
        host.selftest["cal_work"] = "iterations=1000000\tcpu_ms=500\twall_ms=1000\tshare=0.50"
        failed = self.assert_fails(host, "(f) cal_work")
        self.assertIn("share 0.50", failed)

    def test_cal_work_without_iterations(self) -> None:
        host = self.host()
        host.selftest["cal_work"] = "iterations=0\tcpu_ms=1000\twall_ms=1010\tshare=0.99"
        self.assert_fails(host, "(f) cal_work")

    # ----------------------------------------------------------------------------- headless

    def headless_host(self) -> Host:
        host = self.host()
        host.env["headless"] = "1"
        for name in host.probe:
            host.probe[name] = host.probe[name].replace("refresh\t59.94", "refresh\tunknown")
        host.probe["clock"] = host.probe["clock"].replace("minimized\tpass", "minimized\tskip")
        # [DR-1.0.1 #379] The sound run under dummy: both timing verdicts skipped.
        host.probe["sound"] = host.probe["sound"].replace(
            "song_time\tpass 48012 ms ended (want 47520-48480)",
            "song_time\tskip 50232 ms ended (paced by dummy)").replace(
            "phases\tpass", "phases\tskip")
        host.probe["fade"] = host.probe["fade"].replace("fade_in\tpass", "fade_in\tfail")
        host.runs["fade"][0] = 1
        return host

    def test_headless_allows_unknown_refresh_skip_and_fade_bands(self) -> None:
        host = self.headless_host()
        out = self.assert_passes(host, "--headless")
        self.assertIn("reported (headless) fade_in", out)
        self.assertIn("skipped minimized (headless)", out)

    def test_the_same_without_headless_fails(self) -> None:
        code, out = self.summarize(self.headless_host())
        self.assertEqual(1, code, out)
        failed = "\n".join(line for line in out.splitlines() if line.startswith("FAIL"))
        self.assertIn("window env", failed)
        self.assertIn("clock passes", failed)
        self.assertIn("fade passes", failed)
        self.assertIn("sound passes", failed)  # [DR-1.0.1 #379]

    def test_headless_allows_nothing_else(self) -> None:
        cases = {
            "fade pictures": lambda h: h.probe.__setitem__(
                "fade", h.probe["fade"].replace("pictures\tpass", "pictures\tfail")),
            "input check": lambda h: (h.probe.__setitem__(
                "input-auto", h.probe["input-auto"].replace("keys\tpass", "keys\tfail")),
                h.runs["input-auto"].__setitem__(0, 1)),
            "input timing uncapped": lambda h: (h.probe.__setitem__(
                "input-auto", h.probe["input-auto"].replace("sleep\tpass", "sleep\tfail")),
                h.runs["input-auto"].__setitem__(0, 1)),
            "fade band with exit 0": lambda h: h.runs["fade"].__setitem__(0, 0),
            "no refresh row": lambda h: h.probe.__setitem__(
                "window", h.probe["window"].replace("env\trefresh\tunknown\n", "")),
            "cal_capped row uncapped": lambda h: h.selftest.__setitem__("cal_capped",
                                                                         "share=0.2\tgap_ms=1"),
            "power": lambda h: h.env.__setitem__("ac_line_status", "0"),
        }
        for name, change in cases.items():
            with self.subTest(name):
                host = self.headless_host()
                change(host)
                code, out = self.summarize(host, "--headless")
                self.assertEqual(1, code, out)

    # ------------------------------------------------------- [DR-1.0.1 #379] the sound run

    def test_sound_passes(self) -> None:
        # HC-6: a host whose sound run passes.
        out = self.assert_passes(self.host())
        self.assertIn("pass (b) sound: exit 0", out)
        self.assertIn("pass (b) sound env", out)
        self.assertIn("pass (c) sound exit follows verdicts: exit 0", out)
        self.assertIn("pass (c) sound passes: end done", out)
        self.assertIn("pass (e) sound share", out)
        self.assertNotIn("sound CPU", out)  # the share rule only

    def test_sound_missing(self) -> None:
        host = self.host()
        del host.runs["sound"]
        failed = self.assert_fails(host, "(b) sound")
        self.assertIn("missing", failed)

    def test_sound_song_time_fail(self) -> None:
        host = self.fail_check(self.host(), "sound", "song_time")
        failed = self.assert_fails(host, "sound passes")
        self.assertIn("failed song_time", failed)

    def test_sound_skip_fails_unless_headless(self) -> None:
        for name in ("song_time", "phases"):
            with self.subTest(name=name):
                host = self.host(label=f"skip-{name}")
                host.probe["sound"] = host.probe["sound"].replace(f"{name}\tpass",
                                                                  f"{name}\tskip")
                failed = self.assert_fails(host, "sound passes")
                self.assertIn(f"skipped {name}", failed)
                host.env["headless"] = "1"
                for run in host.probe:
                    host.probe[run] = host.probe[run].replace("refresh\t59.94",
                                                              "refresh\tunknown")
                self.assert_passes(host, "--headless")

    def test_sound_closed(self) -> None:
        host = self.host()
        host.probe["sound"] = host.probe["sound"].replace("sound\tend\tdone",
                                                          "sound\tend\tclosed")
        host.runs["sound"][0] = 1
        failed = self.assert_fails(host, "sound passes")
        self.assertIn("end closed", failed)

    def test_sound_capped_reported(self) -> None:
        host = self.fail_check(self.host(capped=True), "sound", "song_time")
        out = self.assert_passes(host)
        self.assertIn("reported (capped) song_time", out)

    def test_sound_rows_in_summary_md(self) -> None:
        # HC-7: the song and device rows beside the verdicts.
        host = self.host()
        self.assert_passes(host)
        md = (host.folder / "summary.md").read_text(encoding="utf-8")
        self.assertIn("### sound", md)
        self.assertIn("sound\tdevice\tsounding", md)
        self.assertIn("sound\tsong\t48012 ended", md)
        self.assertIn("check\tsong_time\tpass", md)
        self.assertNotIn("sound\teffect", md)


# ------------------------------------------------------- [DR-1.0.1 #379] run_host.ps1 as text


class RunHostText(unittest.TestCase):
    """HC-8: run_host.ps1's runs, environment and headless rule, read as text (CP_379 D-12)."""

    def setUp(self) -> None:
        self.text = (_PATH.parent / "run_host.ps1").read_text(encoding="utf-8")
        self.assertNotEqual("", self.text)

    def function(self, name: str) -> str:
        start = self.text.index(f"function {name}")
        end = self.text.index("\n}", start)
        return self.text[start:end]

    def test_runs_equal_the_summary_runs(self) -> None:
        names = set(re.findall(r"Invoke-Run '([^']+)'", self.text))
        self.assertEqual(set(host_check.PROBE_RUNS) | {"sjport", host_check.UNCAPPED_WINDOW},
                         names)

    def test_sound_run_passes_the_game_folder(self) -> None:
        lines = [line for line in self.text.splitlines() if "Invoke-Run 'sound'" in line]
        self.assertEqual(1, len(lines))
        self.assertIn("@('sound')", lines[0])
        self.assertIn("Join-Path $PSScriptRoot 'game'", lines[0])
        runs = self.function("Invoke-Runs")
        self.assertLess(runs.index("Invoke-Run 'modules'"), runs.index("Invoke-Run 'sound'"))
        self.assertLess(runs.index("Invoke-Run 'sound'"), runs.index("Invoke-Run 'sjport'"))

    def test_start_child_sets_and_removes_the_variables(self) -> None:
        body = self.function("Start-Child")
        for variable, parameter in (("SDL_AUDIO_DRIVER", "$Audio"), ("SJPORT_GAME_DIR", "$Game")):
            with self.subTest(variable=variable):
                self.assertIn(f"$psi.EnvironmentVariables['{variable}'] = {parameter}", body)
                self.assertIn(f"$psi.EnvironmentVariables.Remove('{variable}')", body)
        run = self.function("Invoke-Run(")
        self.assertIn("Start-Child $File $argText $Driver $Audio $Game", run)

    def test_headless_sets_audio_dummy(self) -> None:
        runs = self.function("Invoke-Runs")
        self.assertIn("$a = $(if ($Headless) { 'dummy' } else { '' })", runs)
        probe_lines = [line for line in runs.splitlines() if "Invoke-Run '" in line
                       and "$Probe" in line]
        self.assertEqual(len(host_check.PROBE_RUNS), len(probe_lines))
        for line in probe_lines:
            with self.subTest(line=line.strip()):
                self.assertRegex(line, r" \$d \$a( |$)")


if __name__ == "__main__":
    unittest.main()
