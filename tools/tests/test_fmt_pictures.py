# [DR-1.0.1 #70]
"""Unit tests for tools/fmt_pictures.py and tests/fmt_pictures.cmake (TA-1.0.1.3 §4.12, §8; coding plan CP_70 §4).

One test method per row of the plan's §4, named after its id (MSH-2 is test_MSH_2_...). Two tiers: the
sandbox (SJPORT_GAME_DIR, else <SJ_decomp>/work/game/SPELLJAM), dumped once through the real command line
into a temporary folder, with raw checks that read the game files without their decoders; and synthetic
folders built by the decoders' own encoders at run time, so no game byte is committed (REQ-1.0.1 NFR-7).
Every committed number is a count or a size. Without SJ_decomp's tools the module skips, without the
sandbox its tier does, and without cmake the fixture's rows do, each with a message: a skip is no evidence.

$FMT_PICTURES_UNDER_TEST and $FMT_PICTURES_HELPER_UNDER_TEST name a mutant copy of the tool or the helper;
a copy of the tool finds SJ_decomp beside its own repository folder, as the tool does. The guards run on
fake roots and with the decoders' loading replaced, so a dropped guard can never act on a real folder.
"""
from __future__ import annotations

import hashlib
import importlib.util
import io
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from collections.abc import Callable
from contextlib import redirect_stderr, redirect_stdout
from unittest import mock

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
UNDER_TEST = pathlib.Path(os.environ.get("FMT_PICTURES_UNDER_TEST") or REPO / "tools" / "fmt_pictures.py")
HELPER = pathlib.Path(os.environ.get("FMT_PICTURES_HELPER_UNDER_TEST") or REPO / "tests" / "fmt_pictures.cmake")
FOLDERS = ("msh", "pcx", "mda", "bda", "fnt", "btn")
EXTENSIONS = tuple(folder.upper() for folder in FOLDERS)
FILES_IN_DUMP = 2750

fp = msh = pcx = mda = bda = fnt = btn = None
TOOL_ROOTS: tuple[pathlib.Path, pathlib.Path] | None = None


def setUpModule() -> None:  # noqa: N802 - unittest's name
    global fp, msh, pcx, mda, bda, fnt, btn, TOOL_ROOTS
    if not (SJD / "tools" / "fmt").is_dir():
        raise unittest.SkipTest(f"SJ_decomp's tools not found at {SJD / 'tools' / 'fmt'}")
    spec = importlib.util.spec_from_file_location("fmt_pictures_under_test", UNDER_TEST)
    fp = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = fp
    spec.loader.exec_module(fp)
    TOOL_ROOTS = (fp.REPO, fp.SJ_DECOMP)
    fp.REPO, fp.SJ_DECOMP = REPO, SJD
    d = fp.load_decoders()
    msh, pcx, mda, bda, fnt, btn = d.msh, d.pcx, d.mda, d.bda, d.fnt, d.btn


# -- helpers ---------------------------------------------------------------------------------------
def sandbox_dir() -> pathlib.Path | None:
    game = pathlib.Path(os.environ.get("SJPORT_GAME_DIR") or SJD / "work" / "game" / "SPELLJAM")
    return game if (game / "ART").is_dir() else None


def run_cli(game: pathlib.Path, out: pathlib.Path) -> subprocess.CompletedProcess:
    """The real command line, without -B."""
    return subprocess.run([sys.executable, str(UNDER_TEST), str(game), "--out", str(out)], capture_output=True,
                          text=True, check=False, timeout=300)


def git_status(repo: pathlib.Path) -> str:
    return subprocess.run(["git", "-C", str(repo), "status", "--porcelain"], capture_output=True, text=True,
                          check=True).stdout


def art_files(art: pathlib.Path, extension: str) -> dict[str, pathlib.Path]:
    """<STEM> -> file, by a listing of its own (not the decoders')."""
    return {p.stem.upper(): p for p in sorted(art.iterdir()) if p.is_file() and p.suffix.upper() == "." + extension}


def names(folder: pathlib.Path) -> list[str]:
    return sorted(p.name for p in folder.iterdir())


def tree_hashes(root: pathlib.Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.rglob("*") if p.is_file()}


def pcx_file(width: int, height: int, pixels: bytes, palette: bytes) -> bytes:
    header = {"manufacturer": 0x0A, "version": 5, "encoding": 1, "bits_per_pixel": 8, "xmin": 0, "ymin": 0,
              "xmax": width - 1, "ymax": height - 1, "hdpi": 0, "vdpi": 0, "ega_palette": bytes(48), "reserved": 0,
              "planes": 1, "bytes_per_line": width, "palette_info": 1, "hscreen": 0, "vscreen": 0,
              "filler": bytes(54)}
    return pcx.encode(pcx.Pcx(header, pixels, palette))


def font_file(height: int, widths: bytes, glyph: bytes) -> bytes:
    return fnt.encode(fnt.Font(height, 1, widths, [glyph] * 96))


def button(label: bytes) -> object:
    gadget = {"id": 1, "type": 1, "x": 0, "y": 0, "w": 10, "h": 10, "color": 0, "flags": btn.F_TEXT, "state": 0,
              "data": 0, "next": 0}
    return btn.Control(gadget, bytes(36), label)


PALETTE_8BIT = bytes(i % 256 for i in range(768))
PALETTE_6BIT = bytes(i % 64 for i in range(768))
PICTURE_0 = bytes(i % 7 for i in range(64000))
PICTURE_1 = bytes(7 if i < 50 else i % 7 for i in range(64000))
_synthetic: dict[str, bytes] = {}


def synthetic_files() -> dict[str, bytes]:
    """One file of each format, from the decoders' own encoders (the BDA's packing is the slow one)."""
    if not _synthetic:
        _synthetic.update({
            "MINI.MSH": msh.encode(msh.Msh(2, 2, 0, bytes([1, 2, 3, 4]))),
            "MINI.PCX": pcx_file(2, 2, bytes([5, 6, 7, 8]), PALETTE_8BIT),
            "MINI.MDA": mda.encode(mda.from_pictures(2, 1, 0, [bytes([1, 2]), bytes([1, 3])])),
            "MINI.BDA": bda.encode(bda.from_pictures(5, PALETTE_6BIT, [PICTURE_0, PICTURE_1])),
            "MINI.FNT": font_file(3, bytes([2]) * 96, b"\x80\x40\x80"),
            "MINI.BTN": btn.encode(btn.Btn([button(b"PLAY")])),
        })
    return _synthetic


# -- the sandbox tier ------------------------------------------------------------------------------
class SandboxDump(unittest.TestCase):
    """The rows of tier S: the shipped game's 469 picture files, dumped once."""

    @classmethod
    def setUpClass(cls) -> None:  # noqa: N802
        game = sandbox_dir()
        if game is None:
            raise unittest.SkipTest("the sandbox was not found (SJPORT_GAME_DIR, or SJ_decomp's work/game/SPELLJAM)")
        cls.game, cls.art = game, game / "ART"
        cls.art_before = tree_hashes(cls.art)
        cls.status_before = {SJD: git_status(SJD), REPO: git_status(REPO)}
        cls.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_pictures_"))
        cls.addClassCleanup(shutil.rmtree, cls.tmp, ignore_errors=True)
        cls.out = cls.tmp / "first"
        done = run_cli(cls.game, cls.out)
        if done.returncode != 0:
            raise AssertionError(f"fmt_pictures.py exited {done.returncode}: {done.stderr}")
        cls.index = json.loads((cls.out / "index.json").read_bytes())
        cls.cache: dict[str, object] = {}

    def files(self, extension: str, count: int) -> dict[str, pathlib.Path]:
        found = art_files(self.art, extension)
        self.assertEqual(len(found), count)
        return found

    def read(self, rel: str) -> bytes:
        return (self.out / rel).read_bytes()

    def cached(self, key: str, make: Callable[[], object]) -> object:
        if key not in self.cache:
            self.cache[key] = make()
        return self.cache[key]

    def msh_files(self) -> dict[str, bytes]:
        return self.cached("msh_raw", lambda: {n: p.read_bytes() for n, p in self.files("MSH", 275).items()})

    def msh_decoded(self) -> dict[str, object]:
        return self.cached("msh", lambda: {n: msh.decode(str(p)) for n, p in self.files("MSH", 275).items()})

    def mda_decoded(self) -> dict[str, tuple[object, list[bytes]]]:
        def make() -> dict[str, tuple[object, list[bytes]]]:
            decoded = {n: mda.decode(str(p)) for n, p in self.files("MDA", 85).items()}
            return {n: (m, mda.pictures(m)) for n, m in decoded.items()}
        return self.cached("mda", make)

    def bda_decoded(self) -> dict[str, tuple[object, list[bytes]]]:
        def make() -> dict[str, tuple[object, list[bytes]]]:
            decoded = {n: bda.decode(str(p)) for n, p in self.files("BDA", 3).items()}
            return {n: (b, bda.pictures(b)) for n, b in decoded.items()}
        return self.cached("bda", make)

    def btn_parsed(self) -> dict[str, dict]:
        return self.cached("btn", lambda: {n: json.loads(self.read(f"btn/{n}.json"))
                                           for n in self.files("BTN", 97)})

    # -- MSH -------------------------------------------------------------------------------------
    def test_MSH_1_every_file(self) -> None:
        files = self.files("MSH", 275)
        self.assertEqual(names(self.out / "msh"), sorted(f"{n}.idx" for n in files))

    def test_MSH_2_size_from_the_raw_header(self) -> None:
        files = self.msh_files()
        self.assertTrue(files)
        for name, data in files.items():
            with self.subTest(name):
                w, h = struct.unpack_from("<HH", data, 4)
                self.assertEqual(len(self.read(f"msh/{name}.idx")), w * h)
                self.assertEqual(self.index[f"msh/{name}.idx"], {"width": w, "height": h})

    def test_MSH_3_content_is_the_decoders(self) -> None:
        decoded = self.msh_decoded()
        self.assertTrue(decoded)
        for name, m in decoded.items():
            with self.subTest(name):
                self.assertEqual(self.read(f"msh/{name}.idx"), m.pixels)

    def test_MSH_4_raw_files_are_their_bytes_from_offset_9(self) -> None:
        files = self.msh_files()
        self.assertEqual(Counter(d[8] for d in files.values() if d[8] in (0, 1)), {0: 92, 1: 71})
        for name, data in files.items():
            if data[8] in (0, 1):
                with self.subTest(name):
                    self.assertEqual(self.read(f"msh/{name}.idx"), data[9:])

    def test_MSH_5_packed_files_unpack_to_their_stated_size(self) -> None:
        files = self.msh_files()
        self.assertEqual(Counter(d[8] for d in files.values() if d[8] in (8, 9)), {8: 100, 9: 12})
        for name, data in files.items():
            if data[8] in (8, 9):
                with self.subTest(name):
                    size = struct.unpack_from("<I", data, 9)[0]
                    w, h = struct.unpack_from("<HH", data, 4)
                    self.assertEqual(size, w * h)
                    self.assertEqual(len(self.read(f"msh/{name}.idx")), size)

    def test_MSH_6_smallest_and_largest(self) -> None:
        self.assertEqual(self.index["msh/FLASH0.idx"], {"width": 3, "height": 3})
        self.assertEqual(len(self.read("msh/FLASH0.idx")), 9)
        self.assertEqual(self.index["msh/SJINTRO1.idx"], {"width": 306, "height": 199})
        self.assertEqual(len(self.read("msh/SJINTRO1.idx")), 60894)
        sizes = [v["width"] * v["height"] for k, v in self.index.items() if k.startswith("msh/")]
        self.assertEqual((len(sizes), min(sizes), max(sizes)), (275, 9, 60894))

    def test_MSH_7_transparent_key_stays_a_pixel(self) -> None:
        keyed = {n: m for n, m in self.msh_decoded().items() if m.transparent}
        self.assertEqual(len(keyed), 71 + 12)
        for name, m in keyed.items():
            with self.subTest(name):
                data = self.read(f"msh/{name}.idx")
                self.assertEqual(data[0], m.key)
                self.assertEqual(len(data), m.width * m.height)

    # -- PCX -------------------------------------------------------------------------------------
    PCX_NAMES = ("MTITLE", "NEBULA1", "OH", "OPTION", "SF", "TITLE")

    def test_PCX_1_every_file_has_both_outputs(self) -> None:
        self.assertEqual(sorted(self.files("PCX", 6)), sorted(self.PCX_NAMES))
        self.assertEqual(names(self.out / "pcx"), sorted(f"{n}{e}" for n in self.PCX_NAMES for e in (".idx", ".pal")))

    def test_PCX_2_size_and_content(self) -> None:
        files = self.files("PCX", 6)
        for name, path in files.items():
            with self.subTest(name):
                data = self.read(f"pcx/{name}.idx")
                self.assertEqual(len(data), 64000)
                self.assertEqual(self.index[f"pcx/{name}.idx"], {"width": 320, "height": 200})
                self.assertEqual(data, pcx.decode(str(path)).pixels)

    def test_PCX_3_palette_is_6_bit_and_flat(self) -> None:
        files = self.files("PCX", 6)
        for name, path in files.items():
            with self.subTest(name):
                pal = self.read(f"pcx/{name}.pal")
                self.assertEqual(len(pal), 768)
                self.assertLessEqual(max(pal), 63)
                self.assertEqual(pal, bytes(b >> 2 for b in path.read_bytes()[-768:]))

    # -- MDA -------------------------------------------------------------------------------------
    def test_MDA_1_every_file_every_frame(self) -> None:
        files = self.files("MDA", 85)
        counts = {n: struct.unpack_from("<H", p.read_bytes(), 8)[0] for n, p in files.items()}
        self.assertEqual(sum(counts.values()), 2200)
        expected = sorted(f"{n}_{k:02d}.idx" for n, c in counts.items() for k in range(c))
        self.assertEqual(names(self.out / "mda"), expected)

    def test_MDA_2_size_from_the_raw_header(self) -> None:
        files = self.files("MDA", 85)
        total = 0
        for name, path in files.items():
            w, h, count = struct.unpack_from("<HHH", path.read_bytes(), 4)
            with self.subTest(name):
                for k in range(count):
                    total += 1
                    self.assertEqual(len(self.read(f"mda/{name}_{k:02d}.idx")), w * h)
                    self.assertEqual(self.index[f"mda/{name}_{k:02d}.idx"], {"width": w, "height": h})
        self.assertEqual(total, 2200)

    def test_MDA_3_content_is_the_decoders_pictures(self) -> None:
        decoded = self.mda_decoded()
        self.assertEqual(sum(len(pics) for _, pics in decoded.values()), 2200)
        for name, (_, pics) in decoded.items():
            with self.subTest(name):
                for k, picture in enumerate(pics):
                    self.assertEqual(self.read(f"mda/{name}_{k:02d}.idx"), picture, k)

    def test_MDA_4_frame_00_is_the_key_frame(self) -> None:
        decoded = self.mda_decoded()
        self.assertEqual(len(decoded), 85)
        for name, (m, _) in decoded.items():
            with self.subTest(name):
                self.assertEqual(self.read(f"mda/{name}_00.idx"), m.key)

    def test_MDA_5_the_loop_returns_to_the_key_frame(self) -> None:
        decoded = self.mda_decoded()
        self.assertEqual(len(decoded), 85)
        for name, (m, _) in decoded.items():
            with self.subTest(name):
                last = self.read(f"mda/{name}_{m.frame_count - 1:02d}.idx")
                self.assertEqual(last, self.read(f"mda/{name}_00.idx"))

    def test_MDA_6_delta_frame_without_a_record(self) -> None:
        decoded = self.mda_decoded()
        same = 0
        for name, (m, _) in decoded.items():
            for k, records in enumerate(m.frames, 1):
                if not records:
                    same += 1
                    with self.subTest(name, frame=k):
                        self.assertEqual(self.read(f"mda/{name}_{k:02d}.idx"), self.read(f"mda/{name}_{k - 1:02d}.idx"))
        self.assertEqual(same, 1069)

    # -- BDA -------------------------------------------------------------------------------------
    BDA_FRAMES = {"FINALE": 50, "INTRO": 79, "SPINN": 30}

    def test_BDA_1_every_file_every_frame(self) -> None:
        files = self.files("BDA", 3)
        counts = {n: struct.unpack_from("<H", p.read_bytes(), 0)[0] for n, p in files.items()}
        self.assertEqual(counts, self.BDA_FRAMES)
        self.assertEqual(sum(counts.values()), 159)
        expected = [f"{n}_{k:02d}.idx" for n, c in counts.items() for k in range(c)] + [f"{n}.pal" for n in counts]
        self.assertEqual(names(self.out / "bda"), sorted(expected))

    def test_BDA_2_every_frame_is_a_screen(self) -> None:
        keys = [k for k in self.index if k.startswith("bda/")]
        self.assertEqual(len(keys), 159)
        for key in keys:
            with self.subTest(key):
                self.assertEqual(len(self.read(key)), 64000)
                self.assertEqual(self.index[key], {"width": 320, "height": 200})

    def test_BDA_3_content_is_the_decoders_pictures(self) -> None:
        decoded = self.bda_decoded()
        self.assertEqual(sum(len(pics) for _, pics in decoded.values()), 159)
        for name, (_, pics) in decoded.items():
            with self.subTest(name):
                for k, picture in enumerate(pics):
                    self.assertEqual(self.read(f"bda/{name}_{k:02d}.idx"), picture, k)

    def test_BDA_4_the_files_own_palette(self) -> None:
        files = self.files("BDA", 3)
        for name, path in files.items():
            with self.subTest(name):
                pal = self.read(f"bda/{name}.pal")
                self.assertEqual(len(pal), 768)
                self.assertLessEqual(max(pal), 63)
                self.assertEqual(pal, path.read_bytes()[4:772])

    def test_BDA_5_frame_00_is_the_key_frame(self) -> None:
        decoded = self.bda_decoded()
        self.assertEqual(len(decoded), 3)
        for name, (b, _) in decoded.items():
            with self.subTest(name):
                self.assertEqual((b.key.width, b.key.height, b.x, b.y), (320, 200, 0, 0))
                self.assertEqual(self.read(f"bda/{name}_00.idx"), b.key.pixels)

    def test_BDA_6_frame_without_change(self) -> None:
        decoded = self.bda_decoded()
        same = dict.fromkeys(decoded, 0)
        for name, (b, _) in decoded.items():
            for k, frame in enumerate(b.frames, 1):
                if not frame.rects:
                    same[name] += 1
                    with self.subTest(name, frame=k):
                        self.assertEqual(self.read(f"bda/{name}_{k:02d}.idx"), self.read(f"bda/{name}_{k - 1:02d}.idx"))
        self.assertEqual(same, {"FINALE": 0, "INTRO": 19, "SPINN": 0})

    # -- FNT -------------------------------------------------------------------------------------
    FNT_EXPECTED = {"LARGE": (441, 6, 796), "NORMAL": (441, 6, 796), "TINY": (378, 5, 604)}

    def test_FNT_1_every_file(self) -> None:
        self.assertEqual(sorted(self.files("FNT", 3)), sorted(self.FNT_EXPECTED))
        self.assertEqual(names(self.out / "fnt"), sorted(f"{n}.idx" for n in self.FNT_EXPECTED))

    def test_FNT_2_content_is_the_render_of_the_96_characters(self) -> None:
        files = self.files("FNT", 3)
        for name, path in files.items():
            with self.subTest(name):
                self.assertEqual(self.read(f"fnt/{name}.idx"), fnt.render(fnt.decode(str(path)), bytes(range(0x20, 0x80)))[2])

    def test_FNT_3_all_96_characters_are_in_the_width(self) -> None:
        files = self.files("FNT", 3)
        for name, path in files.items():
            with self.subTest(name):
                width, height, _ = self.FNT_EXPECTED[name]
                self.assertEqual(sum(path.read_bytes()[2:98]) + 95, width)
                self.assertEqual(self.index[f"fnt/{name}.idx"], {"width": width, "height": height})
                self.assertEqual(len(self.read(f"fnt/{name}.idx")), width * height)

    def test_FNT_4_glyph_bits(self) -> None:
        files = self.files("FNT", 3)
        for name, path in files.items():
            with self.subTest(name):
                raw = path.read_bytes()
                bits = sum(b.bit_count() for b in raw[0x62:0x62 + 96 * raw[0] * raw[1]])
                data = self.read(f"fnt/{name}.idx")
                self.assertEqual(set(data), {0, 1})
                self.assertEqual(sum(data), bits)
                self.assertEqual(bits, self.FNT_EXPECTED[name][2])

    # -- BTN -------------------------------------------------------------------------------------
    def test_BTN_1_every_file(self) -> None:
        files = self.files("BTN", 97)
        self.assertEqual(names(self.out / "btn"), sorted(f"{n}.json" for n in files))

    def test_BTN_2_content_is_to_json(self) -> None:
        parsed = self.btn_parsed()
        files = self.files("BTN", 97)
        for name, path in files.items():
            with self.subTest(name):
                self.assertEqual(parsed[name], btn.to_json(btn.decode(str(path))))

    def test_BTN_3_every_field_is_kept(self) -> None:
        parsed = self.btn_parsed()
        files = self.files("BTN", 97)
        for name, path in files.items():
            with self.subTest(name):
                self.assertEqual(btn.encode(btn.from_json(parsed[name])), path.read_bytes())

    def test_BTN_4_empty_files_and_controls(self) -> None:
        parsed = self.btn_parsed()
        files = self.files("BTN", 97)
        for name in ("GETSPELL", "OTARGET"):
            with self.subTest(name):
                self.assertEqual(parsed[name]["controls"], [])
                self.assertEqual(parsed[name]["file"], files[name].name)
                self.assertEqual(files[name].stat().st_size, 0)
        controls = [c for one in parsed.values() for c in one["controls"]]
        self.assertEqual(len(controls), 479)
        self.assertEqual({c["type"] for c in controls}, {1})

    def test_BTN_5_label_kinds(self) -> None:
        labels = [c["label"] for one in self.btn_parsed().values() for c in one["controls"]]
        self.assertEqual(len(labels), 479)
        kinds = Counter(label[:1] if label[:1] in ("~", "`") else "text" for label in labels)
        self.assertEqual(kinds, {"text": 404, "~": 55, "`": 20})
        self.assertTrue(all(len(label) > 1 for label in labels if label[:1] in ("~", "`")))

    # -- index.json --------------------------------------------------------------------------------
    def test_IDX_1_exact_key_set(self) -> None:
        found = sorted(p.relative_to(self.out).as_posix() for p in self.out.rglob("*.idx"))
        self.assertEqual(len(found), 2643)
        self.assertEqual(sorted(self.index), found)
        self.assertEqual(Counter(k.split("/")[0] for k in self.index),
                         {"msh": 275, "pcx": 6, "mda": 2200, "bda": 159, "fnt": 3})
        self.assertFalse([k for k in self.index if k.endswith(".pal") or k.startswith("btn/")])

    def test_IDX_2_values(self) -> None:
        self.assertTrue(self.index)
        for key, value in self.index.items():
            with self.subTest(key):
                self.assertEqual(list(value), ["width", "height"])
                self.assertIs(type(value["width"]), int)
                self.assertIs(type(value["height"]), int)
                self.assertGreater(value["width"], 0)
                self.assertGreater(value["height"], 0)
                self.assertEqual(value["width"] * value["height"], (self.out / key).stat().st_size)

    def test_IDX_3_bytes(self) -> None:
        data = (self.out / "index.json").read_bytes()
        self.assertNotIn(b"\r", data)
        text = data.decode("ascii")
        self.assertTrue(text.endswith("}\n"))
        lines = text.split("\n")[:-1]
        self.assertEqual((lines[0], lines[-1]), ("{", "}"))
        members = lines[1:-1]
        self.assertEqual(len(members), 2643)
        keys = []
        for i, line in enumerate(members):
            comma = "" if i == len(members) - 1 else ","
            found = re.fullmatch(r'"([^"\\]+)": \{"width": [1-9][0-9]*, "height": [1-9][0-9]*\}' + comma, line)
            self.assertIsNotNone(found, line)
            keys.append(found.group(1))
        self.assertEqual(keys, sorted(keys))
        self.assertTrue(all("/" in key for key in keys))

    # -- the whole dump ----------------------------------------------------------------------------
    def test_TOOL_1_a_second_run_gives_the_same_bytes(self) -> None:
        second = self.tmp / "second"
        done = run_cli(self.game, second)
        self.assertEqual(done.returncode, 0, done.stderr)
        first_tree = tree_hashes(self.out)
        self.assertEqual(len(first_tree), FILES_IN_DUMP)
        self.assertEqual(tree_hashes(second), first_tree)

    def test_TOOL_2_nothing_else_is_written(self) -> None:
        self.assertEqual(names(self.out), sorted((*FOLDERS, "index.json")))
        self.assertEqual(sum(1 for p in self.out.rglob("*") if p.is_file()), FILES_IN_DUMP)

    # -- isolation ---------------------------------------------------------------------------------
    def test_ISO_1_SJ_decomp_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(SJD), self.status_before[SJD])

    def test_ISO_2_SJ_port_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(REPO), self.status_before[REPO])

    def test_ISO_4_the_sandbox_is_only_read(self) -> None:
        self.assertTrue(self.art_before)
        self.assertEqual(tree_hashes(self.art), self.art_before)

    def test_NFR_1_no_game_file_is_tracked(self) -> None:
        spec = importlib.util.spec_from_file_location("check_no_game_files_for_70", REPO / "tools" / "check_no_game_files.py")
        check = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = check  # dataclasses look their module up
        spec.loader.exec_module(check)
        with redirect_stdout(io.StringIO()) as printed:
            code = check.main(["--game-dir", str(self.game)])
        self.assertEqual(code, 0, printed.getvalue())
        self.assertIn("findings=0", printed.getvalue())


# -- the synthetic tier ----------------------------------------------------------------------------
class SyntheticCase(unittest.TestCase):
    """A folder with one file of each format, and a --out that does not exist yet."""

    def setUp(self) -> None:  # noqa: N802
        self.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_pictures_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.game, self.art, self.out = self.tmp / "game", self.tmp / "game" / "ART", self.tmp / "out"
        self.art.mkdir(parents=True)
        for name, data in synthetic_files().items():
            (self.art / name).write_bytes(data)

    def run_main(self, *argv: object) -> tuple[int, str, str]:
        stdout, stderr = io.StringIO(), io.StringIO()
        with redirect_stdout(stdout), redirect_stderr(stderr):
            code = fp.main([str(a) for a in argv])
        return code, stdout.getvalue(), stderr.getvalue()

    def dump(self) -> dict[str, dict[str, int]]:
        """A run that must succeed; returns index.json."""
        code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        return json.loads((self.out / "index.json").read_bytes())


class SyntheticFormats(SyntheticCase):
    def test_SYN_1_msh_raw_packed_and_a_lower_case_name(self) -> None:
        raw_pixels, packed_pixels = bytes([1, 2, 3, 4, 5, 6]), bytes([7]) * 20 + bytes(range(8, 20))
        (self.art / "foo.msh").write_bytes(msh.encode(msh.Msh(3, 2, 0, raw_pixels)))
        (self.art / "BAR.MSH").write_bytes(msh.encode(msh.Msh(4, 8, msh.FLAG_PACKED, packed_pixels)))
        index = self.dump()
        self.assertIn("FOO.idx", names(self.out / "msh"))
        self.assertEqual((self.out / "msh" / "FOO.idx").read_bytes(), raw_pixels)
        self.assertEqual(index["msh/FOO.idx"], {"width": 3, "height": 2})
        self.assertEqual((self.out / "msh" / "BAR.idx").read_bytes(), packed_pixels)
        self.assertEqual(index["msh/BAR.idx"], {"width": 4, "height": 8})

    def test_SYN_2_pcx_of_another_size(self) -> None:
        pixels = bytes(range(1, 9))
        (self.art / "SMALL.PCX").write_bytes(pcx_file(4, 2, pixels, PALETTE_8BIT))
        index = self.dump()
        self.assertEqual((self.out / "pcx" / "SMALL.idx").read_bytes(), pixels)
        self.assertEqual(index["pcx/SMALL.idx"], {"width": 4, "height": 2})
        self.assertEqual((self.out / "pcx" / "SMALL.pal").read_bytes(), bytes(b >> 2 for b in PALETTE_8BIT))

    def test_SYN_3_mda_one_frame_and_key_plus_delta(self) -> None:
        (self.art / "ONE.MDA").write_bytes(mda.encode(mda.from_pictures(2, 1, 0, [bytes([1, 2])])))
        (self.art / "TWO.MDA").write_bytes(mda.encode(mda.from_pictures(2, 1, 0, [bytes([1, 2]), bytes([3, 4])])))
        self.dump()
        listed = names(self.out / "mda")
        self.assertEqual([n for n in listed if n.startswith("ONE")], ["ONE_00.idx"])
        self.assertEqual([n for n in listed if n.startswith("TWO")], ["TWO_00.idx", "TWO_01.idx"])
        self.assertEqual((self.out / "mda" / "ONE_00.idx").read_bytes(), bytes([1, 2]))
        self.assertEqual((self.out / "mda" / "TWO_00.idx").read_bytes(), bytes([1, 2]))
        self.assertEqual((self.out / "mda" / "TWO_01.idx").read_bytes(), bytes([3, 4]))

    def test_SYN_4_bda_pictures_and_palette(self) -> None:
        index = self.dump()
        self.assertEqual((self.out / "bda" / "MINI_00.idx").read_bytes(), PICTURE_0)
        self.assertEqual((self.out / "bda" / "MINI_01.idx").read_bytes(), PICTURE_1)
        self.assertNotEqual(PICTURE_0, PICTURE_1)
        self.assertEqual((self.out / "bda" / "MINI.pal").read_bytes(), PALETTE_6BIT)
        self.assertEqual(index["bda/MINI_01.idx"], {"width": 320, "height": 200})

    def test_SYN_5_fnt_constant_width(self) -> None:
        (self.art / "CONST.FNT").write_bytes(font_file(4, bytes([5]) * 96, b"\x80\x80\x80\x80"))
        index = self.dump()
        width = 95 + 5 * 96
        self.assertEqual(index["fnt/CONST.idx"], {"width": width, "height": 4})
        self.assertEqual(len((self.out / "fnt" / "CONST.idx").read_bytes()), width * 4)

    def test_SYN_6_btn_latin_1_label_and_an_empty_file(self) -> None:
        raw = btn.encode(btn.Btn([button(b"caf\xe9")]))
        self.assertTrue(raw)
        (self.art / "LATIN.BTN").write_bytes(raw)
        (self.art / "EMPTY.BTN").write_bytes(b"")
        self.dump()
        data = (self.out / "btn" / "LATIN.json").read_bytes()
        text = data.decode("ascii")
        self.assertIn("\\u00e9", text)
        self.assertNotIn(b"\r", data)
        self.assertEqual(btn.encode(btn.from_json(json.loads(text))), raw)
        self.assertEqual(text, json.dumps(json.loads(text), indent=1) + "\n")  # the layout T-4.1's reader takes
        empty = (self.out / "btn" / "EMPTY.json").read_bytes()
        self.assertEqual(empty, b'{\n "file": "EMPTY.BTN",\n "controls": []\n}\n')


class ToolBehaviour(SyntheticCase):
    def test_TOOL_3_summary_line(self) -> None:
        wanted = {"MSH": 6, "PCX": 5, "MDA": 4, "BDA": 3, "FNT": 2, "BTN": 1}
        for extension, count in wanted.items():
            for i in range(1, count):
                shutil.copy(self.art / f"MINI.{extension}", self.art / f"COPY{i}.{extension}")
        code, stdout, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual(stdout, "msh=6 pcx=5 mda=4 mda_pictures=8 bda=3 bda_pictures=6 fnt=2 btn=1\n")

    def test_TOOL_4_a_rerun_removes_only_its_own_outputs(self) -> None:
        self.dump()
        stale, kept = self.out / "msh" / "OLD.idx", self.out / "keep.txt"
        stale.write_bytes(b"stale")
        kept.write_bytes(b"keep")
        self.dump()
        self.assertFalse(stale.exists())
        self.assertEqual(kept.read_bytes(), b"keep")
        self.assertTrue((self.out / "msh" / "MINI.idx").is_file())

    def test_TOOL_5_a_corrupt_file_of_each_format(self) -> None:
        for extension in EXTENSIONS:
            with self.subTest(extension):
                # A rerun over a complete dump: the old index.json must go, or a failed dump reads as complete.
                self.dump()
                self.assertTrue((self.out / "index.json").is_file())
                bad = self.art / f"ZBAD.{extension}"
                bad.write_bytes(b"\x00")
                self.addCleanup(bad.unlink, missing_ok=True)
                code, _, err = self.run_main(self.game, "--out", self.out)
                bad.unlink()
                self.assertEqual(code, 1, err)
                self.assertTrue(err.startswith("fmt_pictures: "), err)
                self.assertIn(bad.name, err)
                self.assertEqual(err.count("\n"), 1, err)
                self.assertFalse((self.out / "index.json").exists())

    def test_INP_1_game_dir_missing(self) -> None:
        missing = self.tmp / "no_such_game"
        code, _, err = self.run_main(missing, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(missing), err)
        self.assertFalse(self.out.exists())

    def test_INP_2_game_dir_without_art(self) -> None:
        bare = self.tmp / "bare"
        bare.mkdir()
        code, _, err = self.run_main(bare, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(bare / "ART"), err)
        self.assertFalse(self.out.exists())

    def test_INP_3_each_format_absent(self) -> None:
        for extension in EXTENSIONS:
            with self.subTest(extension):
                held = self.art / f"MINI.{extension}"
                moved = self.tmp / f"held.{extension}"
                held.rename(moved)
                code, _, err = self.run_main(self.game, "--out", self.out)
                moved.rename(held)
                self.assertEqual(code, 2)
                self.assertIn(f".{extension}", err)
                self.assertFalse((self.out / "index.json").exists())

    def test_INP_4_decoders_absent(self) -> None:
        fake = self.tmp / "no_sj_decomp"
        with mock.patch.object(fp, "SJ_DECOMP", fake):
            code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(fake / "tools" / "fmt"), err)
        self.assertFalse(self.out.exists())
        with self.subTest("present, but its import fails"):
            # With the real fmt off sys.modules, the broken one is found only when its tools folder comes first.
            broken = self.tmp / "broken_sj_decomp"
            (broken / "tools" / "fmt").mkdir(parents=True)
            (broken / "tools" / "fmt" / "__init__.py").write_text('raise RuntimeError("broken decoder")\n')
            with mock.patch.object(fp, "SJ_DECOMP", broken), mock.patch.object(sys, "path", list(sys.path)), \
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
        self.assertTrue((self.out / "index.json").is_file())
        control = "import sys\nsys.path.insert(0, sys.argv[1])\nfrom fmt import bda, btn, fnt, mda, msh, pcx\n"
        written = {p.rsplit("/", 1)[-1].split(".")[0] for p in compiled("-c", control, str(SJD / "tools"))}
        self.assertTrue(set(FOLDERS) <= written, written)


class Guards(SyntheticCase):
    """On fake roots; a run that passes a guard stops at the replaced load_decoders."""

    def setUp(self) -> None:  # noqa: N802
        super().setUp()
        self.fake_sjd, self.fake_repo = self.tmp / "fake" / "SJ_decomp", self.tmp / "fake" / "SJ_port"
        patcher = mock.patch.multiple(fp, SJ_DECOMP=self.fake_sjd, REPO=self.fake_repo)
        patcher.start()
        self.addCleanup(patcher.stop)

    @staticmethod
    def absolute(path: object) -> pathlib.Path:
        return pathlib.Path(os.path.abspath(path))

    def refused(self, game: object, out: object, words: str) -> None:
        with self.assertRaises(fp.SetupError) as caught:
            fp.check_paths(self.absolute(game), self.absolute(out))
        self.assertIn(words, str(caught.exception))
        with mock.patch.object(fp, "load_decoders", side_effect=AssertionError("a run passed the guards")):
            code, _, err = self.run_main(game, "--out", out)
        self.assertEqual(code, 2)
        self.assertTrue(err.startswith("fmt_pictures: "), err)
        self.assertIn(words, err)

    def accepted(self, game: object, out: object) -> None:
        self.assertIsNone(fp.check_paths(self.absolute(game), self.absolute(out)))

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
        if "FMT_PICTURES_UNDER_TEST" not in os.environ:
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
    """tests/fmt_pictures.cmake through cmake -P, as CTest runs it."""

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
        self.assertEqual(names(self.out), sorted((*FOLDERS, "index.json")))
        self.assertTrue((self.out / "index.json").is_file())

    def test_FIX_5_a_stale_file_is_removed(self) -> None:
        stale = self.out / "stale.txt"
        self.out.mkdir()
        stale.write_bytes(b"stale")
        code, output = self.helper(self.game)
        self.assertEqual(code, 0, output)
        self.assertFalse(stale.exists())
        self.assertTrue((self.out / "index.json").is_file())

    def test_FIX_6_the_tools_failure_fails_it(self) -> None:
        bare = self.tmp / "bare"
        bare.mkdir()
        code, output = self.helper(bare)
        self.assertNotEqual(code, 0)
        self.assertIn("fmt_pictures:", output)
        self.assertFalse((self.out / "index.json").exists())
        # Each of the helper's own checks alone, against a stand-in tool in a fake repository.
        writes_index = ("import os, sys\nos.makedirs(sys.argv[3])\n"
                        "open(os.path.join(sys.argv[3], 'index.json'), 'w').close()\n")
        cases =(("the tool is missing", None, "fmt_pictures.py not found."),
                 ("exit 3 although index.json is there", writes_index + "sys.exit(3)\n", "fmt_pictures.py exited 3"),
                 ("exit 0 without index.json", "", "the tool wrote no"))
        for i, (case, source, message) in enumerate(cases):
            with self.subTest(case):
                repo = self.tmp / f"fake_repo{i}"
                (repo / "tools").mkdir(parents=True)
                if source is not None:
                    (repo / "tools" / "fmt_pictures.py").write_text(source)
                code, output = self.helper(self.game, repo=repo)
                self.assertNotEqual(code, 0, output)
                self.assertIn(message, " ".join(output.split()))  # CMake wraps a long message


if __name__ == "__main__":
    unittest.main()
