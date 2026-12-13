# [DR-1.0.1 #370]
"""Unit tests for tools/fmt_sound.py and tests/fmt_sound.cmake (TA-1.0.1.12 §4.10, §8; coding plan CP_370 §4).

One test method per row of the plan's §4, named after its id (P-SONG-2 is test_SONG_2_...). Two tiers: the
sandbox (SJPORT_GAME_DIR, else <SJ_decomp>/work/game/SPELLJAM), dumped once through the real command line
into a temporary folder and checked against the raw files by this module's own reading (its own IFF and EVNT
walk, header parse and fixed VOC layout), not by the decoders; and synthetic folders built at run time
through the decoders' own encoders from patterned bytes, so no game byte is committed (REQ-1.0.1 NFR-7).
Every committed number is a count, a size or a single value. Without SJ_decomp's tools the module skips,
without the sandbox its tier does, and without cmake the fixture's rows do, each with a message: a skip is
no evidence.

$FMT_SOUND_UNDER_TEST and $FMT_SOUND_HELPER_UNDER_TEST name a mutant copy of the tool or the helper; a copy
of the tool finds SJ_decomp beside its own repository folder, as the tool does. The guards run on fake roots
and with the decoders' loading replaced, so a dropped guard can never act on a real folder.
"""
from __future__ import annotations

import hashlib
import importlib.util
import io
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from unittest import mock

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
UNDER_TEST = pathlib.Path(os.environ.get("FMT_SOUND_UNDER_TEST") or REPO / "tools" / "fmt_sound.py")
HELPER = pathlib.Path(os.environ.get("FMT_SOUND_HELPER_UNDER_TEST") or REPO / "tests" / "fmt_sound.cmake")
DECODERS = ("xmi", "adlib", "voc")
# The files read, this module's own copy of CP_370 D-2's table: (pattern of the upper-cased name, kind).
TABLE = ((r"ST[0-9]+_GR1\.XMI", "song"), (r"STDPATCH\.AD", "library"), (r"[0-9]+\.VOC", "sound"))
SONGS = tuple(f"ST{n}_GR1.XMI" for n in range(1, 10))
SOUNDS = tuple(f"{n}.VOC" for n in range(1, 38) if n != 9)
FILES_IN_DUMP = 46
# The nine songs' pinned values, songs 0-8 (CP_370 §1, measured at plan time).
TIMB_COUNTS = (7, 8, 9, 9, 4, 3, 4, 3, 8)
END_TICKS = (10824, 10799, 7253, 9855, 3063, 5759, 552, 433, 10839)
PEAKS = (7, 7, 7, 5, 6, 4, 6, 4, 8)
SOUNDS_AT_11111 = {8, 28, 30, 31, 32, 33, 36}
NUM = r"(0|[1-9][0-9]*)"
PATTERNS = {
    "song": {"timb": rf"timb\t{NUM}\t{NUM}", "event": rf"event(\t{NUM}){{5}}", "end": rf"end\t{NUM}",
             "peak": rf"peak\t{NUM}"},
    "library": {"timbre": rf"timbre(\t{NUM}){{4}}\t[0-9a-f]{{28}}", "level": rf"level(\t{NUM}){{14}}"},
    "sound": {"rate": rf"rate\t{NUM}", "count": rf"count\t{NUM}", "pcm": r"pcm\t([0-9a-f]{2})+"},
}
ORDER = {"song": r"(timb )*(event )*end peak ", "library": r"(timbre (level ){16})+", "sound": r"rate count pcm "}

fs = xmi = adlib = voc = None
TOOL_ROOTS: tuple[pathlib.Path, pathlib.Path] | None = None


def setUpModule() -> None:  # noqa: N802 - unittest's name
    global fs, xmi, adlib, voc, TOOL_ROOTS
    if not (SJD / "tools" / "fmt").is_dir():
        raise unittest.SkipTest(f"SJ_decomp's tools not found at {SJD / 'tools' / 'fmt'}")
    spec = importlib.util.spec_from_file_location("fmt_sound_under_test", UNDER_TEST)
    fs = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = fs
    spec.loader.exec_module(fs)
    TOOL_ROOTS = (fs.REPO, fs.SJ_DECOMP)
    fs.REPO, fs.SJ_DECOMP = REPO, SJD
    d = fs.load_decoders()
    xmi, adlib, voc = d.xmi, d.adlib, d.voc


# -- helpers ---------------------------------------------------------------------------------------
def sandbox_dir() -> pathlib.Path | None:
    game = pathlib.Path(os.environ.get("SJPORT_GAME_DIR") or SJD / "work" / "game" / "SPELLJAM")
    return game if (game / "STDPATCH.AD").is_file() else None


def run_cli(game: pathlib.Path, out: pathlib.Path) -> subprocess.CompletedProcess:
    """The real command line, without -B."""
    return subprocess.run([sys.executable, str(UNDER_TEST), str(game), "--out", str(out)], capture_output=True,
                          text=True, check=False, timeout=300)


def git_status(repo: pathlib.Path) -> str:
    return subprocess.run(["git", "-C", str(repo), "status", "--porcelain"], capture_output=True, text=True,
                          check=True).stdout


def names(folder: pathlib.Path) -> list[str]:
    return sorted(p.name for p in folder.iterdir())


def tree_hashes(root: pathlib.Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.rglob("*") if p.is_file()}


def game_snapshot(game: pathlib.Path) -> dict[str, tuple[int, str]]:
    """Names, sizes and SHA-256 of the top-level files."""
    found = {}
    for p in sorted(game.iterdir()):
        if p.is_file():
            data = p.read_bytes()
            found[p.name] = (len(data), hashlib.sha256(data).hexdigest())
    return found


def own_listing(game: pathlib.Path) -> dict[str, tuple[pathlib.Path, str]]:
    """<FILE> -> (file, kind) by TABLE, listed without the tool."""
    found = {}
    for p in sorted(game.iterdir()):
        for pattern, kind in TABLE:
            if p.is_file() and re.fullmatch(pattern, p.name.upper()):
                found[p.name.upper()] = (p, kind)
    return found


def read_lines(path: pathlib.Path) -> list[list[str]]:
    return [line.split("\t") for line in path.read_text("ascii").splitlines()]


def of_kind(lines: list[list[str]], kind: str) -> list[list[str]]:
    return [line[1:] for line in lines if line[0] == kind]


# -- this module's own reading of the files ----------------------------------------------------------
def own_chunks(data: bytes, pos: int, end: int) -> list[tuple[bytes, int, int]]:
    """(tag, body, size) of every chunk at one IFF level."""
    out = []
    while pos < end:
        n = int.from_bytes(data[pos + 4:pos + 8], "big")
        out.append((data[pos:pos + 4], pos + 8, n))
        pos += 8 + n
    return out


def own_song(raw: bytes) -> tuple[list[tuple[int, int]], bytes]:
    """(TIMB's (patch, bank) entries, EVNT's bytes) of the first FORM XMID inside CAT XMID."""
    cat = next((b, n) for t, b, n in own_chunks(raw, 0, len(raw)) if t == b"CAT " and raw[b:b + 4] == b"XMID")
    form = next((b, n) for t, b, n in own_chunks(raw, cat[0] + 4, cat[0] + cat[1])
                if t == b"FORM" and raw[b:b + 4] == b"XMID")
    timb, evnt = [], None
    for t, b, n in own_chunks(raw, form[0] + 4, form[0] + form[1]):
        if t == b"TIMB":
            count = raw[b] | raw[b + 1] << 8
            timb = [(raw[b + 2 + 2 * i], raw[b + 3 + 2 * i]) for i in range(count)]
        elif t == b"EVNT":
            evnt = raw[b:b + n]
            break
    return timb, evnt


def own_vlq(ev: bytes, pos: int) -> tuple[int, int]:
    v = 0
    while True:
        b = ev[pos]
        pos += 1
        v = v << 7 | b & 0x7F
        if b < 0x80:
            return v, pos


def own_events(ev: bytes) -> tuple[list[tuple[int, int, int, int, int]], int]:
    """(9n, Bn and Cn events as (tick, status, data1, data2, duration), the end of track's tick)."""
    out, pos, tick = [], 0, 0
    while True:
        b = ev[pos]
        pos += 1
        if b < 0x80:
            tick += b
        elif b == 0xFF:
            kind = ev[pos]
            n, pos = own_vlq(ev, pos + 1)
            pos += n
            if kind == 0x2F:
                return out, tick
        elif b & 0xF0 == 0x90:
            dur, after = own_vlq(ev, pos + 2)
            out.append((tick, b, ev[pos], ev[pos + 1], dur))
            pos = after
        elif b & 0xF0 == 0xB0:
            out.append((tick, b, ev[pos], ev[pos + 1], 0))
            pos += 2
        elif b & 0xF0 == 0xC0:
            out.append((tick, b, ev[pos], 0, 0))
            pos += 1
        else:
            raise AssertionError(f"status {b:02X} in a shipped song")


def own_peak(events: list[tuple[int, int, int, int, int]]) -> int:
    """TA-1.0.1.12 §4.4's rule: at each note, the earlier notes still queued (tick + duration later than its
    tick), with it."""
    notes = [(t, d) for t, s, _, _, d in events if s & 0xF0 == 0x90]
    return max((sum(1 for u, e in notes[:i] if u + e > t) + 1 for i, (t, _) in enumerate(notes)), default=0)


def own_levels(timbre: bytes, vol: int) -> list[int]:
    """SJ:formats/ADLIB.md's values from a timbre's 14 bytes (the length word first): 20h, 40h, 60h, 80h, E0h
    of the modulator, then of the carrier, then C0h; a 40h keeps its KSL and scales TL to
    63 - (63 - TL) x vol / 127 for the carrier, and for the modulator only when C0h's bit 0 is set."""
    c0 = timbre[8]

    def op(regs: bytes, scaled: bool) -> list[int]:
        tl = regs[1] & 0x3F
        level = 63 - (63 - tl) * vol // 127 if scaled else tl
        return [regs[0], regs[1] & 0xC0 | level, regs[2], regs[3], regs[4]]
    return op(timbre[3:8], bool(c0 & 1)) + op(timbre[9:14], True) + [c0]


def own_header(raw: bytes) -> list[tuple[int, int, int]]:
    """(bank, patch, offset) of every .AD header entry before the bank byte FFh."""
    found, at = [], 0
    while raw[at + 1] != 0xFF:
        found.append((raw[at + 1], raw[at], struct.unpack_from("<I", raw, at + 2)[0]))
        at += 6
    return found


# -- the sandbox tier ------------------------------------------------------------------------------
class SandboxDump(unittest.TestCase):
    """The sandbox's sound files, dumped once."""

    @classmethod
    def setUpClass(cls) -> None:  # noqa: N802
        game = sandbox_dir()
        if game is None:
            raise unittest.SkipTest("the sandbox was not found (SJPORT_GAME_DIR, or SJ_decomp's work/game/SPELLJAM)")
        cls.game = game
        cls.game_before = game_snapshot(game)
        cls.status_before = {SJD: git_status(SJD), REPO: git_status(REPO)}
        cls.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_sound_"))
        cls.addClassCleanup(shutil.rmtree, cls.tmp, ignore_errors=True)
        cls.out = cls.tmp / "first"
        done = run_cli(cls.game, cls.out)
        if done.returncode != 0:
            raise AssertionError(f"fmt_sound.py exited {done.returncode}: {done.stderr}")
        cls.files = own_listing(game)
        cls.raw = {key: p.read_bytes() for key, (p, _) in cls.files.items()}
        cls.lines = {key: read_lines(cls.out / f"{key}.tsv") for key in cls.files}

    def songs(self) -> list[tuple[int, str]]:
        found = [(i, key) for i, key in enumerate(SONGS)]
        self.assertEqual([k for _, k in found], sorted(k for k, (_, kind) in self.files.items() if kind == "song"))
        return found

    # -- files -----------------------------------------------------------------------------------
    def test_FILE_1_every_file_named(self) -> None:
        expected = sorted([*SONGS, "STDPATCH.AD", *SOUNDS])
        self.assertEqual(len(expected), FILES_IN_DUMP)
        self.assertEqual(sorted(self.files), expected)
        self.assertEqual(sorted(n for n in names(self.out) if n != "index.tsv"), sorted(f"{k}.tsv" for k in expected))
        present = {n.upper() for n in os.listdir(self.game)}
        for other in ("ST1_GR0.XMI", "ST1_GR3.XMI", "1PC.VOC", "SAMPLE.AD"):
            with self.subTest(other):
                self.assertIn(other, present)
                self.assertFalse((self.out / f"{other}.tsv").exists())
        self.assertFalse(any("_GR0" in n or "_GR3" in n or "PC.VOC" in n for n in names(self.out)))

    # -- lines -----------------------------------------------------------------------------------
    def test_ROW_1_bytes(self) -> None:
        self.assertEqual(len(self.files), FILES_IN_DUMP)
        for key, (_, kind) in self.files.items():
            with self.subTest(key):
                data = (self.out / f"{key}.tsv").read_bytes()
                self.assertTrue(data)
                self.assertNotIn(b"\r", data)
                self.assertTrue(data.endswith(b"\n"))
                lines = data.decode("ascii").split("\n")[:-1]
                for line in lines:
                    tag = line.split("\t", 1)[0]
                    self.assertIn(tag, PATTERNS[kind], line[:60])
                    self.assertTrue(re.fullmatch(PATTERNS[kind][tag], line), line[:60])
                self.assertTrue(re.fullmatch(ORDER[kind], "".join(line.split("\t", 1)[0] + " " for line in lines)))

    def test_SONG_1_timb(self) -> None:
        for i, key in self.songs():
            with self.subTest(key):
                timb, _ = own_song(self.raw[key])
                self.assertEqual(len(timb), TIMB_COUNTS[i])
                self.assertEqual(of_kind(self.lines[key], "timb"), [[str(p), str(b)] for p, b in timb])

    def test_SONG_2_events(self) -> None:
        seen_b = seen_c = 0
        for i, key in self.songs():
            with self.subTest(key):
                events, _ = own_events(own_song(self.raw[key])[1])
                dumped = of_kind(self.lines[key], "event")
                self.assertTrue(events)
                self.assertEqual(dumped, [[str(v) for v in e] for e in events])
                self.assertEqual(dumped[-1], [str(v) for v in events[-1]])
                if i in (0, 2):
                    self.assertEqual(len(dumped), {0: 826, 2: 3782}[i])
                for line in dumped:
                    status = int(line[1])
                    if status & 0xF0 == 0xB0:
                        self.assertEqual((line[2], line[4]), ("1", "0"))
                        seen_b += 1
                    elif status & 0xF0 == 0xC0:
                        self.assertEqual((line[3], line[4]), ("0", "0"))
                        seen_c += 1
        self.assertGreater(seen_b, 0)
        self.assertGreater(seen_c, 0)

    def test_SONG_3_end(self) -> None:
        for i, key in self.songs():
            with self.subTest(key):
                _, end = own_events(own_song(self.raw[key])[1])
                self.assertEqual(end, END_TICKS[i])
                self.assertEqual(of_kind(self.lines[key], "end"), [[str(END_TICKS[i])]])
        # A song is done at the service after its end's tick (TA-1.0.1.12 §4.5): song 5 at 5,760, song 7 at 434.
        self.assertEqual((END_TICKS[5] + 1, END_TICKS[7] + 1), (5760, 434))

    def test_SONG_4_peak(self) -> None:
        for i, key in self.songs():
            with self.subTest(key):
                events, _ = own_events(own_song(self.raw[key])[1])
                self.assertEqual(own_peak(events), PEAKS[i])
                self.assertEqual(of_kind(self.lines[key], "peak"), [[str(PEAKS[i])]])
                self.assertTrue(4 <= PEAKS[i] <= 8)

    def test_LIB_1_timbres(self) -> None:
        raw = self.raw["STDPATCH.AD"]
        header = own_header(raw)
        dumped = of_kind(self.lines["STDPATCH.AD"], "timbre")
        self.assertEqual(len(header), 258)
        self.assertEqual(len(dumped), 258)
        banks: dict[int, int] = {}
        for i, (line, (bank, patch, off)) in enumerate(zip(dumped, header)):
            self.assertEqual(line, [str(i), str(bank), str(patch), str(off), raw[off:off + 14].hex()])
            banks[bank] = banks.get(bank, 0) + 1
        self.assertEqual(banks, {0: 126, 1: 52, 127: 80})

    def test_LIB_2_levels(self) -> None:
        raw = self.raw["STDPATCH.AD"]
        lines = self.lines["STDPATCH.AD"]
        header = own_header(raw)
        self.assertEqual(len(lines), 258 * 17)
        additive = fm = 0
        for i, (_, _, off) in enumerate(header):
            block = lines[17 * i:17 * i + 17]
            self.assertEqual(block[0][:2], ["timbre", str(i)])
            timbre = raw[off:off + 14]
            additive += timbre[8] & 1
            fm += not timbre[8] & 1
            for k, line in enumerate(block[1:]):
                vol = 82 + 3 * k
                self.assertEqual(line, ["level", str(i), str(k), str(vol), *map(str, own_levels(timbre, vol))])
        self.assertGreater(additive, 0)
        self.assertGreater(fm, 0)

    def test_SND_1_sounds(self) -> None:
        sounds = [k for k, (_, kind) in self.files.items() if kind == "sound"]
        self.assertEqual(sorted(sounds), sorted(SOUNDS))
        for key in sounds:
            with self.subTest(key):
                raw = self.raw[key]
                count = len(raw) - 33
                rate = 11111 if int(key[:-4]) in SOUNDS_AT_11111 else 8000
                self.assertEqual(raw[len(raw) - 1], 0)
                self.assertEqual(self.lines[key], [["rate", str(rate)], ["count", str(count)],
                                                   ["pcm", raw[32:32 + count].hex()]])
        self.assertEqual(self.lines["6.VOC"][1], ["count", "22961"])
        self.assertEqual(self.lines["10.VOC"][1], ["count", "635"])

    def test_IDX_1_index(self) -> None:
        data = (self.out / "index.tsv").read_bytes()
        self.assertNotIn(b"\r", data)
        self.assertTrue(data.endswith(b"\n"))
        lines = data.decode("ascii").split("\n")[:-1]
        self.assertEqual(len(lines), FILES_IN_DUMP)
        keys = []
        for line in lines:
            key, kind, n = line.split("\t")
            keys.append(key)
            self.assertEqual(kind, self.files[key][1])
            expected = {"song": lambda: len(of_kind(self.lines[key], "event")),
                        "library": lambda: len(of_kind(self.lines[key], "timbre")),
                        "sound": lambda: int(self.lines[key][1][1])}[kind]()
            self.assertEqual(int(n), expected, key)
            self.assertEqual(line, f"{key}\t{kind}\t{int(n)}")
        self.assertEqual(keys, sorted(keys))
        self.assertEqual(sorted(keys), sorted(self.files))

    # -- the whole dump ----------------------------------------------------------------------------
    def test_TOOL_1_a_second_run_gives_the_same_bytes(self) -> None:
        second = self.tmp / "second"
        done = run_cli(self.game, second)
        self.assertEqual(done.returncode, 0, done.stderr)
        first_tree = tree_hashes(self.out)
        self.assertEqual(len(first_tree), FILES_IN_DUMP + 1)
        self.assertEqual(tree_hashes(second), first_tree)

    def test_TOOL_2_nothing_else_is_written(self) -> None:
        self.assertEqual(names(self.out), sorted([f"{key}.tsv" for key in self.files] + ["index.tsv"]))
        self.assertEqual(sum(1 for p in self.out.rglob("*") if p.is_file()), FILES_IN_DUMP + 1)

    # -- isolation ---------------------------------------------------------------------------------
    def test_ISO_1_SJ_decomp_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(SJD), self.status_before[SJD])

    def test_ISO_2_SJ_port_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(REPO), self.status_before[REPO])

    def test_ISO_4_the_sandbox_is_only_read(self) -> None:
        self.assertTrue(self.game_before)
        self.assertEqual(game_snapshot(self.game), self.game_before)

    def test_NFR_1_no_game_file_is_tracked(self) -> None:
        spec = importlib.util.spec_from_file_location("check_no_game_files_for_370",
                                                      REPO / "tools" / "check_no_game_files.py")
        check = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = check  # dataclasses look their module up
        spec.loader.exec_module(check)
        with redirect_stdout(io.StringIO()) as printed:
            code = check.main(["--game-dir", str(self.game)])
        self.assertEqual(code, 0, printed.getvalue())
        self.assertIn("findings=0", printed.getvalue())


# -- the synthetic tier ----------------------------------------------------------------------------
def pattern(size: int, seed: int) -> bytes:
    """Patterned bytes, none zero."""
    return bytes((seed * 31 + i * 7) % 255 + 1 for i in range(size))


def ev(time: int, status: int, data: bytes = b"", dur: int | None = None, meta: int | None = None) -> object:
    return xmi.Event(time, status, data, dur=dur, meta=meta)


def end_at(time: int) -> object:
    return ev(time, 0xFF, b"", meta=0x2F)


def song_file(events: list, timb: tuple = ((5, 0),), tail: bytes = b"\x00", forms: int = 1,
              evnt: bool = True) -> bytes:
    """FORM XDIR { INFO }, CAT XMID { forms x FORM XMID { TIMB, EVNT } }, through xmi.py's own encoders."""
    children = [xmi.Chunk(b"TIMB", xmi.encode_timb(list(timb)))]
    if evnt:
        children.append(xmi.Chunk(b"EVNT", xmi.encode_events(events, tail)))
    return xmi.write_chunks([
        xmi.Chunk(b"FORM", kind=b"XDIR", children=[xmi.Chunk(b"INFO", struct.pack("<H", forms))]),
        xmi.Chunk(b"CAT ", kind=b"XMID", children=[xmi.Chunk(b"FORM", kind=b"XMID", children=list(children))
                                                    for _ in range(forms)])])


# P-SYN-1's song: a program, controller 1, a tempo meta whose data holds bytes of 80h or more, a note of a
# two-byte duration (200: 81 48), 7F 05 (132 ticks), a second note overlapping the first, the end, the pad.
SYN_LINES = [["timb", "5", "0"], ["event", "0", "192", "5", "0", "0"], ["event", "0", "176", "1", "64", "0"],
             ["event", "0", "144", "60", "100", "200"], ["event", "132", "145", "64", "80", "5"], ["end", "140"],
             ["peak", "2"]]


def syn_events() -> list:
    return [ev(0, 0xC0, b"\x05"), ev(0, 0xB0, b"\x01\x40"), ev(0, 0xFF, b"\x0b\x71\xb0", meta=0x51),
            ev(0, 0x90, b"\x3c\x64", dur=200), ev(132, 0x91, b"\x40\x50", dur=5), end_at(140)]


# P-SYN-3's library: (0, 5) additive (C0h bit 0 set), (127, 36) FM, (1, 0) FM, distinct bytes.
def timbre_data(seed: int, additive: bool) -> bytes:
    data = bytearray(pattern(12, seed))
    data[6] = data[6] & 0xFE | int(additive)
    data[2] &= 0xDF  # the modulator's TL below 63, so a scaled 40h differs from the stored one
    data[8] &= 0xDF
    return bytes(data)


LIBRARY = ((0, 5, timbre_data(60, True)), (127, 36, timbre_data(61, False)), (1, 0, timbre_data(62, False)))


def library_file(entries: tuple = LIBRARY) -> bytes:
    return adlib.encode_ad(adlib.Gtl([adlib.Timbre(bank, patch, data) for bank, patch, data in entries]))


SAMPLES = {"1.VOC": (bytes((0x10, 0x80, 0xF0)), 8000), "2.VOC": (bytes((0x01, 0x7F, 0x81, 0xFE)), 11111)}


def sound_file(samples: bytes, rate: int) -> bytes:
    return voc.encode(voc.build(samples, rate))


def synthetic_files() -> dict[str, bytes]:
    files = {"ST1_GR1.XMI": song_file(syn_events()), "ST2_GR1.XMI": song_file([end_at(0)], timb=()),
             "STDPATCH.AD": library_file()}
    files.update({name: sound_file(s, r) for name, (s, r) in SAMPLES.items()})
    return files


class SyntheticCase(unittest.TestCase):
    """A folder with the synthetic files, and a --out that does not exist yet."""

    def setUp(self) -> None:  # noqa: N802
        self.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_sound_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.game, self.out = self.tmp / "game", self.tmp / "out"
        self.game.mkdir()
        for name, data in synthetic_files().items():
            (self.game / name).write_bytes(data)

    def run_main(self, *argv: object) -> tuple[int, str, str]:
        stdout, stderr = io.StringIO(), io.StringIO()
        with redirect_stdout(stdout), redirect_stderr(stderr):
            code = fs.main([str(a) for a in argv])
        return code, stdout.getvalue(), stderr.getvalue()

    def dump(self) -> None:
        code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertTrue((self.out / "index.tsv").is_file())

    def lines(self, key: str) -> list[list[str]]:
        found = read_lines(self.out / f"{key}.tsv")
        self.assertTrue(found)
        return found

    def song_lines(self, events: list) -> list[list[str]]:
        (self.game / "ST1_GR1.XMI").write_bytes(song_file(events))
        self.dump()
        return self.lines("ST1_GR1.XMI")


class SyntheticLines(SyntheticCase):
    def test_SYN_1_a_song(self) -> None:
        raw = (self.game / "ST1_GR1.XMI").read_bytes()
        self.assertIn(b"\x90\x3c\x64\x81\x48\x7f\x05\x91", raw)  # the two-byte duration, then 7F 05
        self.assertIn(b"\xff\x51\x03\x0b\x71\xb0", raw)
        self.assertTrue(raw.endswith(b"\xff\x2f\x00\x00"))
        self.dump()
        self.assertEqual(self.lines("ST1_GR1.XMI"), SYN_LINES)
        self.assertEqual(self.lines("ST2_GR1.XMI"), [["end", "0"], ["peak", "0"]])

    def test_SYN_2_peak(self) -> None:
        def peak(events: list) -> str:
            found = [line for line in self.song_lines(events) if line[0] == "peak"]
            self.assertEqual(len(found), 1)
            return found[0][1]

        note = (b"\x3c\x40", b"\x3e\x40", b"\x40\x40")
        self.assertEqual(peak([ev(0, 0x90, note[0], dur=5), ev(5, 0x90, note[1], dur=1), end_at(9)]), "1")
        self.assertEqual(peak([ev(0, 0x90, note[0], dur=6), ev(5, 0x90, note[1], dur=1), end_at(9)]), "2")
        self.assertEqual(peak([ev(0, 0x90, note[0], dur=10), ev(1, 0x90, note[1], dur=10),
                               ev(2, 0x90, note[2], dur=1), end_at(12)]), "3")

    def test_SYN_3_a_library(self) -> None:
        raw = (self.game / "STDPATCH.AD").read_bytes()
        self.dump()
        lines = self.lines("STDPATCH.AD")
        self.assertEqual(len(lines), 3 * 17)
        scaled_differs = 0
        for i, (bank, patch, data) in enumerate(LIBRARY):
            off = 20 + 14 * i  # three 6-byte entries and FF FF, then the timbres in order
            self.assertEqual(raw[off:off + 14], b"\x0e\x00" + data)
            self.assertEqual(lines[17 * i], ["timbre", str(i), str(bank), str(patch), str(off), raw[off:off + 14].hex()])
            for k in range(16):
                vol = 82 + 3 * k
                values = lines[17 * i + 1 + k][4:]
                self.assertEqual(values, [str(v) for v in own_levels(raw[off:off + 14], vol)])
                # A scaled TL below 63 differs from the stored one at every level but vol 127 (k 15).
                stored_mod_40h = data[2]
                if i == 0:
                    scaled_differs += int(values[1]) != stored_mod_40h
                else:
                    self.assertEqual(int(values[1]), stored_mod_40h)
                self.assertEqual(int(values[6]) != data[8], k < 15)  # the carrier's 40h is always scaled
        self.assertEqual(scaled_differs, 15)

    def test_SYN_4_sounds(self) -> None:
        self.dump()
        for name, (samples, rate) in SAMPLES.items():
            with self.subTest(name):
                self.assertEqual(self.lines(name), [["rate", str(rate)], ["count", str(len(samples))],
                                                    ["pcm", samples.hex()]])

    def test_SYN_5_lower_case_names(self) -> None:
        lower = self.tmp / "lower"
        lower.mkdir()
        for name, data in synthetic_files().items():
            (lower / name.lower()).write_bytes(data)
        code, _, err = self.run_main(lower, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual(names(self.out), sorted([f"{n}.tsv" for n in synthetic_files()] + ["index.tsv"]))
        self.assertEqual(read_lines(self.out / "ST1_GR1.XMI.tsv"), SYN_LINES)

    def test_SYN_6_the_other_files_are_not_dumped(self) -> None:
        for other, source in (("ST1_GR0.XMI", "ST1_GR1.XMI"), ("ST1_GR3.XMI", "ST1_GR1.XMI"), ("1PC.VOC", "1.VOC"),
                              ("SAMPLE.AD", "STDPATCH.AD")):
            shutil.copyfile(self.game / source, self.game / other)
        self.dump()
        self.assertEqual(names(self.out), sorted([f"{n}.tsv" for n in synthetic_files()] + ["index.tsv"]))


class ToolBehaviour(SyntheticCase):
    def test_TOOL_3_summary_line(self) -> None:
        code, stdout, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual(stdout, "files=5 events=4 timbres=3 samples=7\n")
        self.assertEqual((self.out / "index.tsv").read_text("ascii"),
                         "1.VOC\tsound\t3\n2.VOC\tsound\t4\nST1_GR1.XMI\tsong\t4\nST2_GR1.XMI\tsong\t0\n"
                         "STDPATCH.AD\tlibrary\t3\n")

    def test_TOOL_4_a_rerun_removes_only_its_own_outputs(self) -> None:
        self.dump()
        stale, index = self.out / "OLD.VOC.tsv", self.out / "index.tsv"
        kept = {self.out / "keep.txt": b"keep", self.out / "notes.tsv": b"notes"}
        stale.write_bytes(b"stale")
        index.write_bytes(b"stale index\n")
        for path, data in kept.items():
            path.write_bytes(data)
        self.dump()
        self.assertFalse(stale.exists())
        self.assertNotIn(b"stale", index.read_bytes())
        self.assertIn(b"STDPATCH.AD\tlibrary\t3\n", index.read_bytes())
        for path, data in kept.items():
            self.assertEqual(path.read_bytes(), data)
        self.assertTrue((self.out / "ST1_GR1.XMI.tsv").is_file())

    def test_TOOL_5_a_file_with_no_lines_for_it(self) -> None:
        long_timbre = adlib.encode_ad(adlib.Gtl([adlib.Timbre(0, 5, pattern(23, 70))]))
        self.assertEqual(long_timbre[8:10], b"\x19\x00")
        codec_1 = voc.encode(voc.Voc(0x010A, voc.check_word(0x010A), [voc.Block(1, bytes((131, 1)) + b"\x10\x20"),
                                                                      voc.Block(0)]))
        empty = voc.encode(voc.Voc(0x010A, voc.check_word(0x010A), [voc.Block(1, bytes((131, 0))), voc.Block(0)]))
        cases = (("no EVNT", "ST1_GR1.XMI", song_file([end_at(0)], evnt=False)),
                 ("a sysex", "ST1_GR1.XMI", song_file([ev(0, 0xF0, b"\x01\x02"), end_at(1)])),
                 ("two sequences", "ST1_GR1.XMI", song_file([end_at(0)], forms=2)),
                 ("an An event", "ST1_GR1.XMI", song_file([ev(0, 0xA0, b"\x3c\x10"), end_at(1)])),
                 ("a timbre of length 19h", "STDPATCH.AD", long_timbre),
                 ("a codec-1 sound", "2.VOC", codec_1),
                 ("a sound without samples", "2.VOC", empty))
        for case, name, data in cases:
            with self.subTest(case):
                # A rerun over a complete dump: the old index.tsv must go, or a failed dump reads as complete.
                self.dump()
                path = self.game / name
                good = path.read_bytes()
                path.write_bytes(data)
                try:
                    code, _, err = self.run_main(self.game, "--out", self.out)
                finally:
                    path.write_bytes(good)
                self.assertEqual(code, 1, err)
                self.assertTrue(err.startswith(f"fmt_sound: {path}: "), err)
                self.assertEqual(err.count("\n"), 1, err)
                self.assertFalse((self.out / "index.tsv").exists())

    def test_INP_1_game_dir_missing(self) -> None:
        missing = self.tmp / "no_such_game"
        code, _, err = self.run_main(missing, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(missing), err)
        self.assertFalse(self.out.exists())

    def test_INP_2_game_dir_is_a_file(self) -> None:
        taken = self.tmp / "a_file"
        taken.write_bytes(b"not a folder")
        code, _, err = self.run_main(taken, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(taken), err)
        self.assertFalse(self.out.exists())

    def test_INP_3_each_entry_absent(self) -> None:
        by_entry: dict[str, list[str]] = {}
        for name in synthetic_files():
            by_entry.setdefault(next(p for p, _ in TABLE if re.fullmatch(p, name)), []).append(name)
        self.assertEqual(len(by_entry), 3)
        for pattern_, held in by_entry.items():
            with self.subTest(pattern_):
                for name in held:
                    (self.game / name).rename(self.tmp / f"held_{name}")
                try:
                    code, _, err = self.run_main(self.game, "--out", self.out)
                finally:
                    for name in held:
                        (self.tmp / f"held_{name}").rename(self.game / name)
                self.assertEqual(code, 2, err)
                self.assertIn(pattern_, err)
                self.assertIn(str(self.game), err)
                self.assertFalse(self.out.exists())

    def test_INP_4_decoders_absent(self) -> None:
        fake = self.tmp / "no_sj_decomp"
        with mock.patch.object(fs, "SJ_DECOMP", fake):
            code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(fake / "tools" / "fmt"), err)
        self.assertFalse(self.out.exists())
        with self.subTest("present, but its import fails"):
            # With the real fmt off sys.modules, the broken one is found only when its tools folder comes first.
            broken = self.tmp / "broken_sj_decomp"
            (broken / "tools" / "fmt").mkdir(parents=True)
            (broken / "tools" / "fmt" / "__init__.py").write_text('raise RuntimeError("broken decoder")\n')
            with mock.patch.object(fs, "SJ_DECOMP", broken), mock.patch.object(sys, "path", list(sys.path)), \
                    mock.patch.dict(sys.modules):
                for name in [n for n in sys.modules if n == "fmt" or n.startswith("fmt.")]:
                    del sys.modules[name]
                code, _, err = self.run_main(self.game, "--out", self.out)
            self.assertEqual(code, 2, err)
            self.assertIn(str(broken / "tools" / "fmt"), err)
            self.assertIn("broken decoder", err)
            self.assertFalse(self.out.exists())

    def test_INP_5_arguments_missing(self) -> None:
        for argv in (["--out", self.out], [self.game]):
            with self.subTest(argv=argv):
                code, _, err = self.run_main(*argv)
                self.assertEqual(code, 2)
                self.assertIn("usage:", err)
                self.assertFalse(self.out.exists())

    def test_INP_6_two_spellings_of_one_file(self) -> None:
        real = fs.list_folder

        def listing(folder: pathlib.Path) -> list[str]:
            found = real(folder)
            return sorted(found + ["stdpatch.ad"]) if pathlib.Path(folder) == self.game else found

        self.assertIn("STDPATCH.AD", real(self.game))
        with mock.patch.object(fs, "list_folder", side_effect=listing):
            code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 2, err)
        self.assertIn("STDPATCH.AD", err)
        self.assertEqual(err.count("\n"), 1, err)
        self.assertFalse(self.out.exists())

    def test_ISO_3_the_tools_own_switch_keeps_bytecode_out(self) -> None:
        def compiled(*argv: str) -> list[str]:
            prefix = pathlib.Path(tempfile.mkdtemp(prefix="pyc_", dir=self.tmp))
            env = {k: v for k, v in os.environ.items() if k != "PYTHONDONTWRITEBYTECODE"}
            env["PYTHONPYCACHEPREFIX"] = str(prefix)
            done = subprocess.run([sys.executable, *argv], env=env, capture_output=True, text=True, check=False,
                                  timeout=120)
            self.assertEqual(done.returncode, 0, done.stderr)
            found = (p.relative_to(prefix).as_posix() for p in prefix.rglob("*.pyc"))
            return [p for p in found if "sj_decomp/tools/" in p.lower()]

        self.assertEqual(compiled(str(UNDER_TEST), str(self.game), "--out", str(self.out)), [])
        self.assertTrue((self.out / "index.tsv").is_file())
        control = "import sys\nsys.path.insert(0, sys.argv[1])\nfrom fmt import xmi, adlib, voc\n"
        written = {p.rsplit("/", 1)[-1].split(".")[0] for p in compiled("-c", control, str(SJD / "tools"))}
        self.assertTrue(set(DECODERS) <= written, written)


class Guards(SyntheticCase):
    """On fake roots; a run that passes a guard stops at the replaced load_decoders."""

    def setUp(self) -> None:  # noqa: N802
        super().setUp()
        self.fake_sjd, self.fake_repo = self.tmp / "fake" / "SJ_decomp", self.tmp / "fake" / "SJ_port"
        patcher = mock.patch.multiple(fs, SJ_DECOMP=self.fake_sjd, REPO=self.fake_repo)
        patcher.start()
        self.addCleanup(patcher.stop)

    @staticmethod
    def absolute(path: object) -> pathlib.Path:
        return pathlib.Path(os.path.abspath(path))

    def refused(self, game: object, out: object, words: str) -> None:
        with self.assertRaises(fs.SetupError) as caught:
            fs.check_paths(self.absolute(game), self.absolute(out))
        self.assertIn(words, str(caught.exception))
        with mock.patch.object(fs, "load_decoders", side_effect=AssertionError("a run passed the guards")):
            code, _, err = self.run_main(game, "--out", out)
        self.assertEqual(code, 2)
        self.assertTrue(err.startswith("fmt_sound: "), err)
        self.assertIn(words, err)

    def accepted(self, game: object, out: object) -> None:
        self.assertIsNone(fs.check_paths(self.absolute(game), self.absolute(out)))

    def test_GRD_1_out_is_a_drive_root(self) -> None:
        root = pathlib.Path(self.tmp.anchor)
        before = names(root)
        self.refused(self.game, root, "drive root")
        self.assertEqual(names(root), before)

    def test_GRD_2_out_inside_SJ_decomp(self) -> None:
        plain = self.fake_sjd / "x"
        for out in (plain, plain.as_posix(), str(self.fake_sjd).swapcase() + "\\x"):
            with self.subTest(out=str(out)):
                self.refused(self.game, out, "inside SJ_decomp")
                self.assertFalse(plain.exists())

    def test_GRD_3_out_overlaps_the_game_dir(self) -> None:
        self.refused(self.game, self.game / "x", "overlaps")
        self.assertFalse((self.game / "x").exists())
        out = self.tmp / "o"
        self.refused(out / "game", out, "overlaps")
        self.assertFalse(out.exists())

    def test_GRD_4_out_in_the_repository(self) -> None:
        if "FMT_SOUND_UNDER_TEST" not in os.environ:
            self.assertEqual(TOOL_ROOTS, (REPO, SJD))
        for out in (self.fake_repo, self.fake_repo / "tools" / "x"):
            with self.subTest(out=str(out)):
                self.refused(self.game, out, "inside SJ_port")
                self.assertFalse(out.exists())
        for out in (self.fake_repo / "build" / "x", self.fake_repo / "tmp" / "x"):
            with self.subTest(out=str(out)):
                self.accepted(self.game, out)

    def test_GRD_5_out_is_an_existing_file(self) -> None:
        taken = self.tmp / "taken"
        taken.write_bytes(b"mine")
        self.refused(self.game, taken, "existing file")
        self.assertEqual(taken.read_bytes(), b"mine")

    def test_GRD_6_game_dir_inside_the_GOG_folder(self) -> None:
        game = self.fake_sjd / "Spelljammer Pirates of Realmspace" / "GAME" / "SPELLJAM"
        self.refused(game, self.tmp / "o", "original game folder")
        self.assertFalse((self.tmp / "o").exists())

    def test_GRD_7_sibling_names_are_not_inside(self) -> None:
        for sibling in (self.fake_sjd, self.fake_repo):
            with self.subTest(sibling=sibling.name):
                self.accepted(self.game, sibling.parent / (sibling.name + "2") / "x")


class FixtureHelper(SyntheticCase):
    """tests/fmt_sound.cmake through cmake -P, as CTest runs it."""

    def setUp(self) -> None:  # noqa: N802
        if shutil.which("cmake") is None:
            self.skipTest("cmake is not on PATH")
        super().setUp()

    def helper(self, game: object, python: str | None = None, repo: pathlib.Path = REPO) -> tuple[int, str]:
        env = {k: v for k, v in os.environ.items() if k != "SJPORT_GAME_DIR"}
        if game is not None:
            env["SJPORT_GAME_DIR"] = pathlib.Path(game).as_posix() if game else ""
        interpreter = pathlib.Path(sys.executable).as_posix() if python is None else python
        done = subprocess.run(["cmake", f"-DPYTHON={interpreter}", f"-DREPO={repo.as_posix()}",
                               f"-DOUT={self.out.as_posix()}", "-P", HELPER.as_posix()],
                              env=env, capture_output=True, text=True, check=False, timeout=120)
        return done.returncode, done.stdout + done.stderr

    def test_FIX_1_without_the_variable_nothing_happens(self) -> None:
        code, output = self.helper(None, python="")
        self.assertEqual(code, 0, output)
        self.assertIn("SJPORT_GAME_DIR is not set", output)
        self.assertFalse(self.out.exists())

    def test_FIX_2_an_empty_variable_is_not_set(self) -> None:
        code, output = self.helper("", python="")
        self.assertEqual(code, 0, output)
        self.assertIn("SJPORT_GAME_DIR is not set", output)
        self.assertFalse(self.out.exists())

    def test_FIX_3_no_python_fails(self) -> None:
        code, output = self.helper(self.game, python="")
        self.assertNotEqual(code, 0)
        self.assertIn("Python", output)
        self.assertFalse(self.out.exists())

    def test_FIX_4_dumps_a_synthetic_game(self) -> None:
        code, output = self.helper(self.game)
        self.assertEqual(code, 0, output)
        expected = sorted([f"{name}.tsv" for name in synthetic_files()] + ["index.tsv"])
        self.assertEqual(len(expected), 6)
        self.assertEqual(names(self.out), expected)
        self.assertTrue((self.out / "index.tsv").is_file())

    def test_FIX_5_a_stale_file_is_removed(self) -> None:
        stale = self.out / "stale.txt"
        self.out.mkdir()
        stale.write_bytes(b"stale")
        code, output = self.helper(self.game)
        self.assertEqual(code, 0, output)
        self.assertFalse(stale.exists())
        self.assertTrue((self.out / "index.tsv").is_file())

    def test_FIX_6_the_tools_failure_fails_it(self) -> None:
        bare = self.tmp / "bare"
        bare.mkdir()
        code, output = self.helper(bare)
        self.assertNotEqual(code, 0)
        self.assertIn("fmt_sound:", output)
        self.assertFalse((self.out / "index.tsv").exists())
        # Each of the helper's own checks alone, against a stand-in tool in a fake repository.
        writes_index = ("import os, sys\nos.makedirs(sys.argv[3])\n"
                        "open(os.path.join(sys.argv[3], 'index.tsv'), 'w').close()\n")
        cases = (("the tool is missing", None, "fmt_sound.py not found."),
                 ("exit 3 although index.tsv is there", writes_index + "sys.exit(3)\n", "fmt_sound.py exited 3"),
                 ("exit 0 without index.tsv", "", "the tool wrote no"))
        for i, (case, source, message) in enumerate(cases):
            with self.subTest(case):
                repo = self.tmp / f"fake_repo{i}"
                (repo / "tools").mkdir(parents=True)
                if source is not None:
                    (repo / "tools" / "fmt_sound.py").write_text(source)
                code, output = self.helper(self.game, repo=repo)
                self.assertNotEqual(code, 0, output)
                self.assertIn(message, " ".join(output.split()))  # CMake wraps a long message


if __name__ == "__main__":
    unittest.main()
