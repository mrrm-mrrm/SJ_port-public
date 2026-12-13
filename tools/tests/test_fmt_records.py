# [DR-1.0.1 #94] [DR-1.0.1 #125] [DR-1.0.1 #265] [DR-1.0.1 #300]
"""Unit tests for tools/fmt_records.py and tests/fmt_records.cmake (TA-1.0.1.4 §4.9, §8; coding plan CP_94 §4;
TA-1.0.1.5 §4.6 and coding plan CP_125 §4 add the saves' rows; TA-1.0.1.9 §4.2 and coding plan CP_265 §4 the
.INV and .CYL rows; TA-1.0.1.10 §4.2 and coding plan CP_300 §4 the .OML and .IPC rows).

One test method per row of the plan's §4, named after its id (ROW-2 is test_ROW_2_...). Two tiers: the
sandbox (SJPORT_GAME_DIR, else <SJ_decomp>/work/game/SPELLJAM), dumped once through the real command line
into a temporary folder and checked against the raw files by this module's own walk of the decoders'
layout lists, and synthetic folders built from patterned bytes at run time, so no game byte is committed
(REQ-1.0.1 NFR-7). Every committed number is a count or a size; the current game's files' counts come from
their sizes. Without SJ_decomp's tools the module skips, without the sandbox its tier does, and without
cmake the fixture's rows do, each with a message: a skip is no evidence.

$FMT_RECORDS_UNDER_TEST and $FMT_RECORDS_HELPER_UNDER_TEST name a mutant copy of the tool or the helper;
a copy of the tool finds SJ_decomp beside its own repository folder, as the tool does. The guards run on
fake roots and with the decoders' loading replaced, so a dropped guard can never act on a real folder.
"""
from __future__ import annotations

import fnmatch
import hashlib
import importlib.util
import io
import itertools
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from collections.abc import Callable, Iterator
from contextlib import redirect_stderr, redirect_stdout
from unittest import mock

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
UNDER_TEST = pathlib.Path(os.environ.get("FMT_RECORDS_UNDER_TEST") or REPO / "tools" / "fmt_records.py")
HELPER = pathlib.Path(os.environ.get("FMT_RECORDS_HELPER_UNDER_TEST") or REPO / "tests" / "fmt_records.cmake")
# [DR-1.0.1 #125] 68 + S1.GSF-S7.GSF; [DR-1.0.1 #265] + 21 .INV and 5 .CYL; [DR-1.0.1 #300] + 12 .OML and 28 .IPC
FILES_IN_DUMP = 141
GSF_SIZE = 13329
SAVES = tuple(f"S{i}.GSF" for i in range(1, 8))
DECODERS = ("db", "loc", "oml", "save", "small", "text")  # [DR-1.0.1 #265] oml
# The files read, this module's own copy of CP_94 D-4's table: (folder, pattern).
TABLE = (("ART", "ITEMS.ITM"), ("ART", "MUSPELL.ITM"), ("ART", "CLERICSP.ITM"), ("ART", "MONSTERS.CHR"),
         ("ART", "SHIPS.SHI"), ("ART", "CARGO.CRG"), ("ART", "*.PRT"), ("ART", "OFFSET.DAT"), ("ART", "YOFFSET.DAT"),
         ("ART", "TEXT1.RUM"), ("ART", "TEXT2.RUM"), ("", "PORT*.ROL"), ("", "PREFS.DAT"), ("", "DEFAULT.PTY"),
         ("", "DEFAULT.CRW"), ("", "DEFAULT.PIM"), ("", "CREW.PIM"), ("", "DEFAULT.CRG"),
         ("", "*.GSF"),  # [DR-1.0.1 #125]
         ("ART", "*.INV"), ("ART", "*.CYL"),  # [DR-1.0.1 #265]
         ("ART", "DNG*.OML"), ("ART", "S*C*.IPC"))  # [DR-1.0.1 #300]
INV_COUNT, CYL_COUNT = 21, 5  # [DR-1.0.1 #265] the sandbox's ART\*.INV and ART\*.CYL
OML_COUNT, IPC_COUNT = 12, 28  # [DR-1.0.1 #300] the sandbox's ART\DNG*.OML and ART\S*C*.IPC
# [DR-1.0.1 #300] An .OML level's header as fmt_records.py's rows give it (CP_300 D-9): seven bytes, two spans.
OML_HEADER = [("tile_set", "B"), ("dress_set", "B"), ("tnm_set", "B"), ("danim_count", "B"), ("dressing_count", "B"),
              ("width", "B"), ("height", "B"), ("unknown_7", ("raw", 3)), ("editor_pointers", ("raw", 12))]
OML_CELL = [("tile", "B"), ("flags", "B"), ("area", "B")]
ART_NAMES = ("ITEMS.ITM", "MUSPELL.ITM", "CLERICSP.ITM", "MONSTERS.CHR", "SHIPS.SHI", "CARGO.CRG", "OFFSET.DAT",
             "YOFFSET.DAT", "TEXT1.RUM", "TEXT2.RUM")
RECORD_SIZES = {".ITM": 0x88, ".PIM": 0x88, ".CHR": 0x20C, ".CRW": 0x20C, ".SHI": 0x19E, ".CRG": 0x5D}
LINE = re.compile(r"(0|[1-9][0-9]*)\t[^\t\r\n]+\t[^\t\r\n]+")

fr = db = loc = oml = save = small = text = None
TOOL_ROOTS: tuple[pathlib.Path, pathlib.Path] | None = None


def setUpModule() -> None:  # noqa: N802 - unittest's name
    global fr, db, loc, oml, save, small, text, TOOL_ROOTS
    if not (SJD / "tools" / "fmt").is_dir():
        raise unittest.SkipTest(f"SJ_decomp's tools not found at {SJD / 'tools' / 'fmt'}")
    spec = importlib.util.spec_from_file_location("fmt_records_under_test", UNDER_TEST)
    fr = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = fr
    spec.loader.exec_module(fr)
    TOOL_ROOTS = (fr.REPO, fr.SJ_DECOMP)
    fr.REPO, fr.SJ_DECOMP = REPO, SJD
    d = fr.load_decoders()
    db, loc, oml, save, small, text = d.db, d.loc, d.oml, d.save, d.small, d.text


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


def names(folder: pathlib.Path) -> list[str]:
    return sorted(p.name for p in folder.iterdir())


def tree_hashes(root: pathlib.Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.rglob("*") if p.is_file()}


def game_snapshot(game: pathlib.Path) -> dict[str, tuple[int, str]]:
    """Names, sizes and SHA-256 of the top-level and ART files."""
    found = {}
    for folder in (game, game / "ART"):
        for p in sorted(folder.iterdir()):
            if p.is_file():
                data = p.read_bytes()
                found[p.relative_to(game).as_posix()] = (len(data), hashlib.sha256(data).hexdigest())
    return found


def own_listing(game: pathlib.Path) -> dict[str, pathlib.Path]:
    """<FILE> -> file by TABLE, listed without the tool."""
    found = {}
    for folder, pattern in TABLE:
        where = game / folder if folder else game
        for p in sorted(where.iterdir()):
            if p.is_file() and fnmatch.fnmatchcase(p.name.upper(), pattern):
                found[p.name.upper()] = p
    return found


def read_tsv(path: pathlib.Path) -> list[tuple[int, str, str]]:
    return [(int(r), p, v) for r, p, v in (line.split("\t") for line in path.read_text("ascii").splitlines())]


def leaf_size(t: object) -> int:
    if t == "P":
        return 4
    if isinstance(t, str):
        return struct.calcsize("<" + t)
    return t[1]  # ("raw", n), ("s", n)


def leaves(fields: list, prefix: str, offset: int) -> Iterator[tuple[str, object, int]]:
    """(path, leaf type, file offset) of every leaf of a layout list, by this module's own walk."""
    for name, t in fields:
        path = prefix + name
        if t == "dice":
            for k, key in enumerate(("sides", "count", "bonus")):
                yield f"{path}.{key}", "B", offset + k
            offset += 3
        elif isinstance(t, str) or t[0] in ("raw", "s"):
            yield path, t, offset
            offset += leaf_size(t)
        elif t[0] == "a":
            for i in range(t[2]):
                yield f"{path}[{i}]", t[1], offset
                offset += struct.calcsize("<" + t[1])
        elif t[0] in ("struct", "rec"):
            count = t[2] if t[0] == "struct" else 1
            for i in range(count):
                sub = f"{path}[{i}]." if t[0] == "struct" else path + "."
                for leaf in leaves(t[1], sub, offset):
                    yield leaf
                offset += db.record_size(t[1])
        else:
            raise ValueError(t)


def leaf_count(fields: list) -> int:
    return sum(1 for _ in leaves(fields, "", 0))


def pack_value(t: object, value: str) -> bytes:
    """A row's value back to its bytes, by its leaf type."""
    if t == "P":
        if not re.fullmatch(r"[0-9a-f]{4}:[0-9a-f]{4}", value):
            raise ValueError(f"pointer text {value!r}")
        seg, off = value.split(":")
        return struct.pack("<I", int(seg, 16) << 16 | int(off, 16))
    if isinstance(t, str):
        if str(int(value)) != value:
            raise ValueError(f"integer text {value!r}")
        return struct.pack("<" + t, int(value))
    if not re.fullmatch(r"([0-9a-f]{2})+", value) or len(value) != 2 * t[1]:
        raise ValueError(f"hex text {value!r} for {t!r}")
    return bytes.fromhex(value)


def record_fields(ext: str) -> list:
    return {".ITM": db.ITEM, ".PIM": db.ITEM, ".CHR": db.CHARACTER, ".CRW": db.CHARACTER, ".SHI": db.SHIP,
            ".CRG": db.CARGO}[ext]


def layout(key: str, raw: bytes) -> tuple[list[tuple[int, str, object, int]], int | None]:
    """(record, path, leaf type, offset) of every row a layout file must have, from its size alone, and
    the count word's value (None without one). OFFSET.DAT, YOFFSET.DAT and .RUM files are not layout files."""
    ext = os.path.splitext(key)[1]
    count = None
    if ext in RECORD_SIZES:
        size, fields = RECORD_SIZES[ext], record_fields(ext)
        base = 0
        if len(raw) % size:
            count, base = (len(raw) - 2) // size, 2
        segments = [(i, fields, "", base + i * size) for i in range(count if count is not None else len(raw) // size)]
    elif ext == ".PTY":
        segments = [(0, db.PARTY_HEADER_FIELDS, "header.", 0)]
        segments += [(0, db.CHARACTER, f"records[{i}].", 0x1E + i * 0x20C) for i in range(10)]
        segments += [(0, db.PARTY_TRAILER_FIELDS, "trailer.", 5290 - 0x14)]
    elif ext == ".PRT":
        segments = [(0, loc.PRT, "", 0)]
    elif ext == ".ROL":
        segments = [(0, save.ROL, "", 0)]
    elif ext == ".GSF":  # [DR-1.0.1 #125]
        segments = [(0, save.GSF, "", 0)]
    elif key == "PREFS.DAT":
        segments = [(0, small.PREFS, "", 0)]
    elif ext == ".INV":  # [DR-1.0.1 #265] one structure: the header, then a line at 6 + 6i
        segments = [(0, loc.INV_HEADER, "header.", 0)]
        segments += [(0, loc.INV_ITEM, f"lines[{i}].", 6 + 6 * i) for i in range((len(raw) - 6) // 6)]
    elif ext == ".CYL":  # [DR-1.0.1 #265] a record at 6i
        segments = [(i, oml.CYL_FIELDS, "", 6 * i) for i in range(len(raw) // 6)]
    elif ext == ".OML":  # [DR-1.0.1 #300] a record per filled slot: the header, cells, danims, dressings
        segments = []
        for slot, off, w, h, danims, dressings in oml_levels(raw):
            segments.append((slot, OML_HEADER, "header.", off))
            at = off + 22
            segments += [(slot, OML_CELL, f"cells[{i}].", at + 3 * i) for i in range(w * h)]
            at += 3 * w * h
            segments += [(slot, oml.DANIM_FIELDS, f"danims[{i}].", at + 13 * i) for i in range(danims)]
            at += 13 * danims
            segments += [(slot, oml.DRESSING_FIELDS, f"dressings[{i}].", at + 9 * i) for i in range(dressings)]
    elif ext == ".IPC":  # [DR-1.0.1 #300] a record at 6i
        segments = [(i, loc.IPC_POS, "", 6 * i) for i in range(len(raw) // 6)]
    else:
        raise ValueError(key)
    rows = [(record, path, t, at) for record, fields, prefix, base in segments for path, t, at in leaves(fields, prefix, base)]
    return rows, count


# [DR-1.0.1 #300]
def oml_levels(raw: bytes) -> list[tuple[int, int, int, int, int, int]]:
    """(slot, offset, width, height, danims, dressings) of an .OML's filled slots in offset order, from its bytes
    alone."""
    found = []
    for slot, (off,) in enumerate(struct.iter_unpack("<I", raw[:1024])):
        if off != 0xFFFFFFFF:
            danims, dressings, w, h = raw[off + 3:off + 7]
            found.append((slot, off, w, h, danims, dressings))
    return sorted(found, key=lambda lv: lv[1])


def oml_level_size(w: int, h: int, danims: int, dressings: int) -> int:
    return 22 + 3 * w * h + 13 * danims + 9 * dressings


def is_layout_file(key: str) -> bool:
    return key not in ("OFFSET.DAT", "YOFFSET.DAT") and not key.endswith(".RUM")


def decoded_records(key: str, path: pathlib.Path) -> list[object]:
    """The decoder's records of one file, in order (a one-structure file: one record)."""
    ext = os.path.splitext(key)[1]
    if ext in RECORD_SIZES:
        return db.decode(str(path)).records
    if ext == ".PTY":
        f = db.decode(str(path))
        return [{"header": f.header, "records": f.records, "trailer": f.trailer}]
    if ext in (".PRT", ".INV"):  # [DR-1.0.1 #265] .INV
        return [loc.decode(str(path)).fields]
    if ext == ".CYL":  # [DR-1.0.1 #265]
        return oml.decode(str(path)).records
    if ext == ".OML":  # [DR-1.0.1 #300] per level, in save.flatten's shape of fmt_records.py's rows
        found = []
        for lv in oml.decode(str(path)).levels:
            h, w = len(lv["tiles"]), len(lv["tiles"][0]) if lv["tiles"] else 0
            header = {"tile_set": lv["tile_set"], "dress_set": lv["dress_set"], "tnm_set": lv["tnm_set"],
                      "danim_count": len(lv["danims"]), "dressing_count": len(lv["dressings"]), "width": w,
                      "height": h, "unknown_7": lv["unknown_7"],
                      "editor_pointers": struct.pack("<3I", *(db.ptr_value(p) for p in lv["pointers"])).hex()}
            cells = [{"tile": lv["tiles"][y][x], "flags": lv["flags"][y][x], "area": lv["areas"][y][x]}
                     for y in range(h) for x in range(w)]
            found.append({"header": header, "cells": cells, "danims": lv["danims"], "dressings": lv["dressings"]})
        return found
    if ext == ".IPC":  # [DR-1.0.1 #300]
        return loc.decode(str(path)).fields["records"]
    if ext in (".ROL", ".GSF"):  # [DR-1.0.1 #125] .GSF
        return [save.decode(str(path)).fields]
    if ext == ".RUM":
        return text.decode(str(path)).fields["records"]
    fields = small.decode(str(path)).fields
    return [fields] if key == "PREFS.DAT" else fields["records"]


def without_tails(flat: dict[str, object]) -> dict[str, object]:
    return {k: v for k, v in flat.items() if not k.rsplit(".", 1)[-1].endswith("_tail")}


# -- the sandbox tier ------------------------------------------------------------------------------
class SandboxDump(unittest.TestCase):
    """The rows of tier S: the sandbox's record files, dumped once."""

    @classmethod
    def setUpClass(cls) -> None:  # noqa: N802
        game = sandbox_dir()
        if game is None:
            raise unittest.SkipTest("the sandbox was not found (SJPORT_GAME_DIR, or SJ_decomp's work/game/SPELLJAM)")
        cls.game = game
        cls.game_before = game_snapshot(game)
        cls.status_before = {SJD: git_status(SJD), REPO: git_status(REPO)}
        cls.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_records_"))
        cls.addClassCleanup(shutil.rmtree, cls.tmp, ignore_errors=True)
        cls.out = cls.tmp / "first"
        done = run_cli(cls.game, cls.out)
        if done.returncode != 0:
            raise AssertionError(f"fmt_records.py exited {done.returncode}: {done.stderr}")
        cls.files = own_listing(game)
        cls.raw = {key: p.read_bytes() for key, p in cls.files.items()}
        cls.rows = {key: read_tsv(cls.out / f"{key}.tsv") for key in cls.files}
        cls.cache: dict[str, object] = {}

    def decoded(self) -> dict[str, list[object]]:
        if "decoded" not in self.cache:
            self.cache["decoded"] = {key: decoded_records(key, p) for key, p in self.files.items()}
        return self.cache["decoded"]

    def by_record(self, key: str) -> list[tuple[int, list[tuple[str, str]]]]:
        return [(r, [(p, v) for _, p, v in group]) for r, group in itertools.groupby(self.rows[key], lambda x: x[0])]

    def layout_files(self) -> list[str]:
        found = [key for key in self.files if is_layout_file(key)]
        self.assertTrue(found)
        return found

    # -- files -----------------------------------------------------------------------------------
    def test_FILE_1_every_file_named(self) -> None:
        self.assertEqual(len(self.files), FILES_IN_DUMP)
        dumped = sorted(n for n in names(self.out) if n != "index.tsv")
        self.assertEqual(dumped, sorted(f"{key}.tsv" for key in self.files))
        art = {key for key, p in self.files.items() if p.parent.name.upper() == "ART"}
        self.assertEqual(sorted(k for k in art if not k.endswith((".PRT", ".INV", ".CYL", ".OML", ".IPC"))),
                         sorted(ART_NAMES))  # [DR-1.0.1 #300] .OML, .IPC
        self.assertEqual(len([k for k in art if k.endswith(".PRT")]), 46)
        # [DR-1.0.1 #265] the shops' stock and the palette-cycling files, all in ART
        self.assertEqual(len([k for k in art if k.endswith(".INV")]), INV_COUNT)
        self.assertEqual(len([k for k in art if k.endswith(".CYL")]), CYL_COUNT)
        self.assertEqual(len([k for k in self.files if k.endswith((".INV", ".CYL"))]), INV_COUNT + CYL_COUNT)
        # [DR-1.0.1 #300] the deck maps and their start positions, all in ART
        self.assertEqual(len([k for k in art if k.endswith(".OML")]), OML_COUNT)
        self.assertEqual(len([k for k in art if k.endswith(".IPC")]), IPC_COUNT)
        self.assertEqual(len([k for k in self.files if k.endswith((".OML", ".IPC"))]), OML_COUNT + IPC_COUNT)
        # [DR-1.0.1 #125] the top-level saves
        top = sorted(k for k, p in self.files.items() if k.endswith(".GSF") and p.parent == self.game)
        self.assertEqual(top, list(SAVES))

    def test_FILE_2_names(self) -> None:
        dumped = [n for n in names(self.out) if n != "index.tsv"]
        self.assertEqual(len(dumped), FILES_IN_DUMP)
        for name in ("PORT10.ROL.tsv", "PORT10.PRT.tsv", "POERT20.PRT.tsv", "DEFAULT.PTY.tsv"):
            self.assertIn(name, dumped)
        for name in dumped:
            with self.subTest(name):
                self.assertEqual(name[:-4], name[:-4].upper())
                self.assertRegex(name, r"^[^\\/]+\.[A-Z0-9]+\.tsv$")

    # -- rows ------------------------------------------------------------------------------------
    def test_ROW_1_bytes(self) -> None:
        self.assertEqual(len(self.files), FILES_IN_DUMP)
        for key in self.files:
            with self.subTest(key):
                data = (self.out / f"{key}.tsv").read_bytes()
                self.assertTrue(data)
                self.assertNotIn(b"\r", data)
                self.assertTrue(data.endswith(b"\n"))
                for line in data.decode("ascii").split("\n")[:-1]:
                    self.assertTrue(LINE.fullmatch(line), line)

    def test_ROW_2_records(self) -> None:
        pinned = {"ITEMS.ITM": 212, "MUSPELL.ITM": 69, "CLERICSP.ITM": 69, "MONSTERS.CHR": 31, "SHIPS.SHI": 13,
                  "CARGO.CRG": 213, "TEXT1.RUM": 80, "TEXT2.RUM": 80,
                  "PORT30.CYL": 2, "DRY4.CYL": 1,  # [DR-1.0.1 #265]
                  "S0C0.IPC": 3, "S10C0.IPC": 32}  # [DR-1.0.1 #300]
        slots = {}
        for key, raw in self.raw.items():
            with self.subTest(key):
                ext = os.path.splitext(key)[1]
                if ext in RECORD_SIZES:
                    size = RECORD_SIZES[ext]
                    self.assertEqual(db.record_size(record_fields(ext)), size)
                    if len(raw) % size:
                        self.assertEqual((len(raw) - 2) % size, 0)
                        n = (len(raw) - 2) // size
                        self.assertEqual(struct.unpack_from("<H", raw)[0], n)
                    else:
                        n = len(raw) // size
                elif ext == ".RUM":
                    self.assertEqual(len(raw) % 256, 0)
                    n = len(raw) // 256
                elif key in ("OFFSET.DAT", "YOFFSET.DAT"):
                    record = 32 if key == "OFFSET.DAT" else 16
                    n = -(-len(raw.rstrip(b"\0")) // record)
                    self.assertEqual(n, 10)
                elif ext == ".INV":  # [DR-1.0.1 #265] one structure, whole lines after the header
                    self.assertGreater(len(raw), 6)
                    self.assertEqual((len(raw) - 6) % 6, 0)
                    n = 1
                elif ext == ".CYL":  # [DR-1.0.1 #265]
                    self.assertEqual(len(raw) % 6, 0)
                    n = len(raw) // 6
                elif ext == ".OML":  # [DR-1.0.1 #300] the filled slots in offset order, each a record
                    slots[key] = [lv[0] for lv in oml_levels(raw)]
                    self.assertEqual([r for r, _ in self.by_record(key)], slots[key])
                    continue
                elif ext == ".IPC":  # [DR-1.0.1 #300]
                    self.assertEqual(len(raw) % 6, 0)
                    n = len(raw) // 6
                else:
                    self.assertEqual(len(raw), {".PTY": 5290, ".PRT": 152, ".ROL": 42, ".DAT": 8,
                                                     ".GSF": GSF_SIZE}[ext])  # [DR-1.0.1 #125]
                    if ext == ".GSF":
                        self.assertEqual(db.record_size(save.GSF), GSF_SIZE)
                    n = 1
                self.assertGreater(n, 0)
                if key in pinned:
                    self.assertEqual(n, pinned[key])
                self.assertEqual([r for r, _ in self.by_record(key)], list(range(n)))
        # [DR-1.0.1 #300] DNG98's two levels, slots 0 and 129; every other deck map's one, slot 0.
        self.assertEqual(len(slots), OML_COUNT)
        for key, found in slots.items():
            self.assertEqual(found, [0, 129] if key == "DNG98.OML" else [0], key)

    def test_ROW_3_paths(self) -> None:
        decoded = self.decoded()
        self.assertEqual(len(decoded), FILES_IN_DUMP)
        for key, records in decoded.items():
            with self.subTest(key):
                grouped = self.by_record(key)
                self.assertEqual(len(grouped), len(records))
                self.assertTrue(records)
                for (_, rows), rec in zip(grouped, records):
                    paths = [p for p, _ in rows]
                    if key.endswith(".RUM"):
                        self.assertEqual(paths, ["text"])
                    else:
                        self.assertEqual(paths, list(without_tails(save.flatten(rec))))

    def test_ROW_4_numbers(self) -> None:
        decoded = self.decoded()
        checked = 0
        for key in [k for k in self.files if is_layout_file(k) or k.endswith(".DAT")]:
            with self.subTest(key):
                if is_layout_file(key):
                    types_ = {(r, p): t for r, p, t, _ in layout(key, self.raw[key])[0]}
                else:
                    types_ = {}
                for (record, rows), rec in zip(self.by_record(key), decoded[key]):
                    flat = save.flatten(rec)
                    for path, value in rows:
                        t = types_.get((record, path), "b")
                        if isinstance(t, tuple) and t[0] == "s":
                            continue
                        self.assertEqual(value, str(flat[path]), (record, path))
                        checked += 1
        self.assertGreater(checked, 80000)

    def test_ROW_5_strings(self) -> None:
        strings = stale = gsf_stale = 0
        for key in self.layout_files():
            with self.subTest(key):
                raw = self.raw[key]
                expected, _ = layout(key, raw)
                values = {(r, p): v for r, p, v in self.rows[key]}
                for record, path, t, at in expected:
                    if isinstance(t, tuple) and t[0] == "s":
                        n = t[1]
                        value = values[(record, path)]
                        self.assertRegex(value, f"^[0-9a-f]{{{2 * n}}}$")
                        self.assertEqual(value, raw[at:at + n].hex(), (record, path))
                        strings += 1
                        field = raw[at:at + n]
                        if b"\0" in field and any(field[field.index(b"\0") + 1:]):
                            stale += 1
                            gsf_stale += key.endswith(".GSF")  # [DR-1.0.1 #125]
        self.assertGreater(strings, 0)
        self.assertGreater(stale, 0)
        self.assertGreater(gsf_stale, 0)

    def test_ROW_6_complete(self) -> None:
        self.assertEqual(len(self.raw), FILES_IN_DUMP)
        for key, raw in self.raw.items():
            with self.subTest(key):
                rows = self.rows[key]
                self.assertTrue(rows)
                if key.endswith(".RUM"):
                    self.assertEqual(text.xor(b"".join(bytes.fromhex(v) for _, _, v in rows)), raw)
                    continue
                built, covered = bytearray(len(raw)), bytearray(len(raw))
                if key in ("OFFSET.DAT", "YOFFSET.DAT"):
                    record = 32 if key == "OFFSET.DAT" else 16
                    wanted = [f"[{b}][{c}]" for b in range(16) for c in range(2)] if record == 32 else \
                        [f"[{b}]" for b in range(16)]
                    for r, group in itertools.groupby(rows, lambda x: x[0]):
                        group = list(group)
                        self.assertEqual([p for _, p, _ in group], wanted)
                        data = struct.pack(f"<{record}b", *(int(v) for _, _, v in group))
                        built[r * record:(r + 1) * record] = data
                    self.assertEqual(bytes(built), raw)
                    used = len(raw.rstrip(b"\0"))
                    self.assertFalse(any(raw[(-(-used // record)) * record:]))
                    continue
                expected, count = layout(key, raw)
                self.assertEqual([(r, p) for r, p, _, _ in expected], [(r, p) for r, p, _ in rows])
                if count is not None:
                    built[0:2] = struct.pack("<H", count)
                    covered[0:2] = b"\1\1"
                if key.endswith(".OML"):  # [DR-1.0.1 #300] the slot table from the rows' records and sizes
                    table, at = [0xFFFFFFFF] * 256, 1024
                    for r, group in itertools.groupby(rows, lambda x: x[0]):
                        header = {p: int(v) for _, p, v in group if p in (
                            "header.width", "header.height", "header.danim_count", "header.dressing_count")}
                        table[r] = at
                        at += oml_level_size(header["header.width"], header["header.height"],
                                             header["header.danim_count"], header["header.dressing_count"])
                    built[0:1024] = struct.pack("<256I", *table)
                    covered[0:1024] = b"\1" * 1024
                for (_, _, t, at), (_, _, value) in zip(expected, rows):
                    data = pack_value(t, value)
                    built[at:at + len(data)] = data
                    covered[at:at + len(data)] = b"\1" * len(data)
                self.assertEqual(bytes(built), raw)
                self.assertEqual(covered.count(0), 0)

    def test_ROW_7_party(self) -> None:
        rows = self.rows["DEFAULT.PTY"]
        self.assertEqual(len(rows), 2572)
        self.assertEqual({r for r, _, _ in rows}, {0})
        self.assertEqual(sum(1 for _, p, _ in rows if p.startswith("header.")), 12)
        self.assertEqual(sum(1 for _, p, _ in rows if p.startswith("trailer.")), 20)
        for i in range(10):
            self.assertEqual(sum(1 for _, p, _ in rows if p.startswith(f"records[{i}].")), 254, i)

    # [DR-1.0.1 #125]
    def test_ROW_8_the_saves_rows(self) -> None:
        self.assertEqual(leaf_count(save.GSF), 4782)
        parts = [("dgroup", 2793), ("game", 1974), ("heading_dot", 2), ("nav_blink_tick", 1), ("enemy_crew", 12)]
        for key in SAVES:
            with self.subTest(key):
                rows = self.rows[key]
                self.assertTrue(rows)
                self.assertEqual(len(rows), 4782)
                self.assertEqual({r for r, _, _ in rows}, {0})
                order = [p.split(".", 1)[0] for _, p, _ in rows]
                self.assertEqual([(part, len(list(group))) for part, group in itertools.groupby(order)], parts)
                self.assertEqual((rows[0][1], rows[-1][1]), ("dgroup.wild_event.x", "enemy_crew.unknown_6ad7"))
                values = {p: v for _, p, v in rows}
                self.assertIn("game.cargo_job_fee", values)
                self.assertIn("game.mission_reward", values)
                self.assertFalse([p for p in values if p.startswith(("game.cargo_job.", "game.mission."))])
                for path in ("game.ship.party", "game.ship.weapons", "game.enemy.party", "game.enemy.weapons"):
                    self.assertRegex(values[path], r"^[0-9a-f]{4}:[0-9a-f]{4}$", path)

    # [DR-1.0.1 #265] CP_265 ROW-9
    def test_ROW_9_the_stock_and_cycling_rows(self) -> None:
        invs = [k for k in self.files if k.endswith(".INV")]
        cyls = [k for k in self.files if k.endswith(".CYL")]
        self.assertEqual((len(invs), len(cyls)), (INV_COUNT, CYL_COUNT))
        lines_of = {}
        for key in invs:
            with self.subTest(key):
                rows = self.rows[key]
                n = (len(self.raw[key]) - 6) // 6
                self.assertGreater(n, 0)
                lines_of[key] = n
                self.assertEqual(len(rows), 3 + 4 * n)
                self.assertEqual({r for r, _, _ in rows}, {0})
                self.assertEqual(rows[0][1], "header.unused_00")
                self.assertEqual(rows[-1][1], f"lines[{n - 1}].minimum")
        self.assertEqual(lines_of["STR10.INV"], 39)
        self.assertEqual(max(lines_of.values()), 39)
        for key in cyls:
            with self.subTest(key):
                rows = self.rows[key]
                n = len(self.raw[key]) // 6
                self.assertGreater(n, 0)
                self.assertEqual(len(rows), 5 * n)
                for r, group in itertools.groupby(rows, lambda x: x[0]):
                    self.assertEqual([p for _, p, _ in group], ["mode", "first", "last", "delay", "next"], r)

    # [DR-1.0.1 #300] CP_300 ROW-10
    def test_ROW_10_the_deck_map_and_start_position_rows(self) -> None:
        omls = [k for k in self.files if k.endswith(".OML")]
        ipcs = [k for k in self.files if k.endswith(".IPC")]
        self.assertEqual((len(omls), len(ipcs)), (OML_COUNT, IPC_COUNT))
        for key in omls:
            with self.subTest(key):
                levels = {lv[0]: lv for lv in oml_levels(self.raw[key])}
                for r, rows in self.by_record(key):
                    _, _, w, h, danims, dressings = levels[r]
                    self.assertEqual(len(rows), 9 + 3 * w * h + 9 * danims + 5 * dressings)
                    paths = [p for p, _ in rows]
                    self.assertEqual((paths[0], paths[8], paths[9]),
                                     ("header.tile_set", "header.editor_pointers", "cells[0].tile"))
                    last = f"dressings[{dressings - 1}].entry" if dressings else \
                        (f"danims[{danims - 1}].entry" if danims else f"cells[{w * h - 1}].area")
                    self.assertEqual(paths[-1], last)
        self.assertEqual(self.rows["DNG5.OML"][-1][1], "dressings[51].entry")
        dng3 = oml_levels(self.raw["DNG3.OML"])[0]
        self.assertEqual(dng3[5], 0)
        self.assertEqual(self.rows["DNG3.OML"][-1][1], f"cells[{dng3[2] * dng3[3] - 1}].area")
        self.assertEqual(len(self.rows["DNG0.OML"]), 2923)
        for key in ipcs:
            with self.subTest(key):
                for r, rows in self.by_record(key):
                    self.assertEqual([p for p, _ in rows], ["x", "y", "unused_4"], r)
        self.assertEqual(self.rows["S10C0.IPC"][2], (0, "unused_4", "-127"))

    # -- index.tsv ---------------------------------------------------------------------------------
    def test_IDX_1_index(self) -> None:
        data = (self.out / "index.tsv").read_bytes()
        self.assertNotIn(b"\r", data)
        self.assertTrue(data.endswith(b"\n"))
        lines = data.decode("ascii").split("\n")[:-1]
        self.assertEqual(len(lines), FILES_IN_DUMP)
        keys = []
        for line in lines:
            key, records, count = line.split("\t")
            keys.append(key)
            rows = self.rows[key]
            self.assertEqual(int(records), len({r for r, _, _ in rows}), key)
            self.assertEqual(int(count), len(rows), key)
            self.assertEqual(line, f"{key}\t{int(records)}\t{int(count)}")
            if key.endswith(".GSF"):  # [DR-1.0.1 #125]
                self.assertEqual((int(records), int(count)), (1, leaf_count(save.GSF)), key)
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

    # [DR-1.0.1 #125]
    def test_OTH_1_the_other_files_are_unchanged(self) -> None:
        other = self.tmp / "without_saves"
        entries = tuple(e for e in fr.ENTRIES if e[1] != "*.GSF")
        self.assertEqual(len(entries), len(fr.ENTRIES) - 1)
        with mock.patch.object(fr, "ENTRIES", entries), redirect_stdout(io.StringIO()):
            self.assertEqual(fr.main([str(self.game), "--out", str(other)]), 0)
        first, second = tree_hashes(self.out), tree_hashes(other)
        self.assertEqual(len(second), FILES_IN_DUMP - len(SAVES) + 1)
        for name, digest in second.items():
            if name != "index.tsv":
                self.assertEqual(digest, first[name], name)
        lines = (self.out / "index.tsv").read_text("ascii").splitlines()
        self.assertEqual((other / "index.tsv").read_text("ascii").splitlines(),
                         [line for line in lines if not line.split("\t")[0].endswith(".GSF")])

    # -- isolation ---------------------------------------------------------------------------------
    def test_ISO_1_SJ_decomp_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(SJD), self.status_before[SJD])

    def test_ISO_2_SJ_port_status_is_unchanged(self) -> None:
        self.assertEqual(git_status(REPO), self.status_before[REPO])

    def test_ISO_4_the_sandbox_is_only_read(self) -> None:
        self.assertTrue(self.game_before)
        self.assertEqual(game_snapshot(self.game), self.game_before)

    def test_NFR_1_no_game_file_is_tracked(self) -> None:
        spec = importlib.util.spec_from_file_location("check_no_game_files_for_94", REPO / "tools" / "check_no_game_files.py")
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


def record(fields: list, seed: int, edit: Callable[[dict], None] | None = None) -> bytes:
    """A record from patterned bytes through the decoder's own unpack and pack, optionally edited."""
    rec = db.unpack_record(fields, pattern(db.record_size(fields), seed))
    if edit is not None:
        edit(rec)
    return db.pack_record(fields, rec)


def named(name: str) -> Callable[[dict], None]:
    def edit(rec: dict) -> None:
        rec["name"] = name
        rec.pop("name_tail", None)
    return edit


def offsets_file(record_size: int, seed: int, last: int, padding: int) -> bytes:
    data = bytearray(pattern(2 * record_size, seed))
    data[-1] = last & 0xFF
    return bytes(data) + bytes(padding)


RUM_PLAIN = (b" " * 256, bytes(range(256)))


# [DR-1.0.1 #265] CP_265 SYN-11, SYN-12: a shop's stock of two lines (sells 91h; the second line id 777, count -2,
# chance 250) and a .CYL of two records (the second's next 65535, its mode not the first's).
def inv_file() -> bytes:
    header = record(loc.INV_HEADER, 37, lambda r: r.update(sells=0x91))
    second = record(loc.INV_ITEM, 39, lambda r: r.update(id=777, count=-2, chance=250))
    return header + record(loc.INV_ITEM, 38, lambda r: r.update(id=12)) + second


def cyl_file() -> bytes:
    return (record(oml.CYL_FIELDS, 40, lambda r: r.update(mode=1)) +
            record(oml.CYL_FIELDS, 41, lambda r: r.update(mode=2, next=65535)))


# [DR-1.0.1 #300] CP_300 SYN-14, SYN-15: a deck map of two levels, slots 0 and 129 (level 0 2 x 1 with one danim,
# frame -1 and x -2, and two dressings, the second's y 300 and entry 200; level 129 1 x 1, tile 9), built through
# oml.py's own encoder; a start-position file of two records, the second (-1, 300, -127).
def oml_level(seed: int, w: int, tiles: list[int], danims: list[dict], dressings: list[dict]) -> dict:
    head = pattern(3, seed)
    return {"tile_set": head[0], "dress_set": head[1], "tnm_set": head[2], "unknown_7": pattern(3, seed + 1).hex(),
            "pointers": [db.ptr_text(v) for v in struct.unpack("<3I", pattern(12, seed + 2))],
            "tiles": [tiles[y * w:(y + 1) * w] for y in range(len(tiles) // w)],
            "flags": [list(pattern(w, seed + 3 + y)) for y in range(len(tiles) // w)],
            "areas": [list(pattern(w, seed + 5 + y)) for y in range(len(tiles) // w)],
            "danims": danims, "dressings": dressings}


def oml_file() -> bytes:
    danim = db.unpack_record(oml.DANIM_FIELDS, pattern(13, 42))
    danim.update(frame=-1, x=-2)
    first = db.unpack_record(oml.DRESSING_FIELDS, pattern(9, 43))
    second = db.unpack_record(oml.DRESSING_FIELDS, pattern(9, 44))
    second.update(y=300, entry=200)
    level0 = dict(slot=0, **oml_level(45, 2, [3, 4], [danim], [first, second]))
    level129 = dict(slot=129, **oml_level(52, 1, [9], [], []))
    return oml.encode_oml(oml.MapFile("oml", name="DNG1.OML", levels=[level0, level129], tail=""))


def ipc_file() -> bytes:
    return record(loc.IPC_POS, 46) + record(loc.IPC_POS, 47, lambda r: r.update(x=-1, y=300, unused_4=-127))
_synthetic: dict[tuple[str, str], bytes] = {}


def synthetic_files() -> dict[tuple[str, str], bytes]:
    """One file per entry of D-4's table, (folder, name) -> bytes."""
    if not _synthetic:
        def item(i: int) -> bytes:
            def edit(rec: dict) -> None:
                rec["effects"][4]["effect"] = 40 + i
                rec["range"][2] = 300 + i
                rec["id"] = 1000 + i
            return record(db.ITEM, 10 + i, edit)

        member = [record(db.CHARACTER, 50 + i, named(f"MEMBER{i}")) for i in range(10)]
        pty = (record(db.PARTY_HEADER_FIELDS, 1, lambda r: r.update(sailor_count=7)) + b"".join(member)
               + record(db.PARTY_TRAILER_FIELDS, 2, lambda r: r.update(avg_level=9)))
        rum = text.encode_rum({"records": ["", {"raw": RUM_PLAIN[1].hex()}]})
        _synthetic.update({
            ("ART", "ITEMS.ITM"): item(0) + item(1) + item(2),
            ("ART", "MUSPELL.ITM"): record(db.ITEM, 20),
            ("ART", "CLERICSP.ITM"): record(db.ITEM, 21),
            ("ART", "MONSTERS.CHR"): record(db.CHARACTER, 22),
            ("ART", "SHIPS.SHI"): record(db.SHIP, 23),
            ("ART", "CARGO.CRG"): record(db.CARGO, 24),
            ("ART", "TPL1.PRT"): record(loc.PRT, 25),
            ("ART", "OFFSET.DAT"): offsets_file(32, 26, -3, 20),
            ("ART", "YOFFSET.DAT"): offsets_file(16, 27, -5, 7),
            ("ART", "TEXT1.RUM"): rum,
            ("ART", "TEXT2.RUM"): rum,
            ("", "PORT10.ROL"): record(save.ROL, 28),
            ("", "PREFS.DAT"): record(small.PREFS, 29),
            ("", "DEFAULT.PTY"): pty,
            ("", "DEFAULT.CRW"): struct.pack("<H", 2) + record(db.CHARACTER, 30) +
                                 record(db.CHARACTER, 31, lambda r: r.update(id=4321)),
            ("", "DEFAULT.PIM"): record(db.ITEM, 32),
            ("", "CREW.PIM"): record(db.ITEM, 33),
            ("", "DEFAULT.CRG"): struct.pack("<H", 2) + record(db.CARGO, 34) +
                                 record(db.CARGO, 35, lambda r: r.update(id=777)),
            ("", "S1.GSF"): record(save.GSF, 36),  # [DR-1.0.1 #125]
            ("ART", "STR1.INV"): inv_file(),  # [DR-1.0.1 #265]
            ("ART", "PORT30.CYL"): cyl_file(),  # [DR-1.0.1 #265]
            ("ART", "DNG1.OML"): oml_file(),  # [DR-1.0.1 #300]
            ("ART", "S1C0.IPC"): ipc_file(),  # [DR-1.0.1 #300]
        })
    return _synthetic


class SyntheticCase(unittest.TestCase):
    """A folder with one file per entry of D-4's table, and a --out that does not exist yet."""

    def setUp(self) -> None:  # noqa: N802
        self.tmp = pathlib.Path(tempfile.mkdtemp(prefix="fmt_records_"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.game, self.art, self.out = self.tmp / "game", self.tmp / "game" / "ART", self.tmp / "out"
        self.art.mkdir(parents=True)
        for (folder, name), data in synthetic_files().items():
            self.place(folder, name).write_bytes(data)

    def place(self, folder: str, name: str) -> pathlib.Path:
        return (self.game / folder if folder else self.game) / name

    def run_main(self, *argv: object) -> tuple[int, str, str]:
        stdout, stderr = io.StringIO(), io.StringIO()
        with redirect_stdout(stdout), redirect_stderr(stderr):
            code = fr.main([str(a) for a in argv])
        return code, stdout.getvalue(), stderr.getvalue()

    def dump(self) -> None:
        code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertTrue((self.out / "index.tsv").is_file())

    def rows(self, key: str) -> dict[int, dict[str, str]]:
        """record -> {path: value} of one dumped file, keeping the row order within a record."""
        found: dict[int, dict[str, str]] = {}
        for r, p, v in read_tsv(self.out / f"{key}.tsv"):
            found.setdefault(r, {})[p] = v
        self.assertTrue(found)
        return found


class SyntheticRows(SyntheticCase):
    def test_SYN_1_strings_keep_every_byte(self) -> None:
        at = dict((n, o) for n, o, _ in db.offsets(db.ITEM))["name"]
        names_ = (b"ABCDEFGHIJKLMNOPQRSTUVWXYZ01234", b"ABC\0" + bytes(27), b"ABC\0" + b"\0\x07\0\x09" + bytes(23))
        self.assertTrue(all(len(n) == 31 for n in names_))
        data = bytearray(synthetic_files()[("ART", "ITEMS.ITM")])
        for i, name in enumerate(names_):
            data[i * 0x88 + at:i * 0x88 + at + 31] = name
        (self.art / "ITEMS.ITM").write_bytes(bytes(data))
        decoded = db.decode(str(self.art / "ITEMS.ITM")).records
        self.assertIsNone(decoded[0]["name_tail"])
        self.assertNotIn("name_tail", decoded[1])
        self.assertEqual(decoded[2]["name_tail"], (b"\0\x07\0\x09" + bytes(23)).hex())
        self.dump()
        rows = self.rows("ITEMS.ITM")
        for i, name in enumerate(names_):
            with self.subTest(record=i):
                self.assertEqual(rows[i]["name"], name.hex())

    def test_SYN_2_numbers(self) -> None:
        def edit(rec: dict) -> None:
            rec["range"] = [-1, 0, -32768]
            rec["xp_value"] = 65535
            rec["ship_hit"] = -128
            rec["price"] = -2
            rec["damage_sm"] = {"sides": 6, "count": 2, "bonus": 255}
            rec["unknown_3d"] = "ab01"
        (self.art / "MUSPELL.ITM").write_bytes(record(db.ITEM, 40, edit))
        (self.art / "MONSTERS.CHR").write_bytes(record(db.CHARACTER, 41, lambda r: r.update(next="1234:abcd")))
        self.dump()
        item = self.rows("MUSPELL.ITM")[0]
        self.assertEqual([item[f"range[{i}]"] for i in range(3)], ["-1", "0", "-32768"])
        self.assertEqual((item["xp_value"], item["ship_hit"], item["price"]), ("65535", "-128", "-2"))
        self.assertEqual([item[f"damage_sm.{k}"] for k in ("sides", "count", "bonus")], ["6", "2", "255"])
        self.assertEqual(item["unknown_3d"], "ab01")
        self.assertEqual(self.rows("MONSTERS.CHR")[0]["next"], "1234:abcd")

    def test_SYN_3_records_and_their_arrays(self) -> None:
        def edit(rec: dict) -> None:
            rec["attacks"][2]["chance"] = 77
            rec["conditions"][9]["duration"] = 99
            rec["exc_str"][2] = 55
        (self.art / "MONSTERS.CHR").write_bytes(record(db.CHARACTER, 42, edit))
        self.dump()
        items = self.rows("ITEMS.ITM")
        self.assertEqual(sorted(items), [0, 1, 2])
        for i, rows in items.items():
            with self.subTest(record=i):
                self.assertEqual(list(rows)[-1], "generic_name")
                self.assertEqual(rows["effects[4].effect"], str(40 + i))
                self.assertEqual(rows["range[2]"], str(300 + i))
                self.assertEqual(rows["id"], str(1000 + i))
                self.assertEqual(len(rows), leaf_count(db.ITEM))
        monster = self.rows("MONSTERS.CHR")[0]
        self.assertEqual((monster["attacks[2].chance"], monster["conditions[9].duration"], monster["exc_str[2]"]),
                         ("77", "99", "55"))
        self.assertNotIn("attacks[3].chance", monster)
        self.assertEqual(list(monster)[-1], "exc_str[2]")

    def test_SYN_4_counted_files(self) -> None:
        self.dump()
        for key, fields, field, value in (("DEFAULT.CRG", db.CARGO, "id", "777"),
                                          ("DEFAULT.CRW", db.CHARACTER, "id", "4321")):
            with self.subTest(key):
                rows = self.rows(key)
                self.assertEqual(sorted(rows), [0, 1])
                self.assertEqual(rows[1][field], value)
                self.assertNotEqual(rows[0][field], value)
                self.assertEqual(sum(len(r) for r in rows.values()), 2 * leaf_count(fields))
                self.assertEqual(len(read_tsv(self.out / f"{key}.tsv")), 2 * leaf_count(fields))

    def test_SYN_5_party(self) -> None:
        self.dump()
        rows = self.rows("DEFAULT.PTY")
        self.assertEqual(list(rows), [0])
        party = rows[0]
        self.assertEqual(party["records[9].name"], (b"MEMBER9" + bytes(26 - 7)).hex())
        self.assertEqual(party["records[0].name"], (b"MEMBER0" + bytes(26 - 7)).hex())
        self.assertEqual((party["header.sailor_count"], party["trailer.avg_level"]), ("7", "9"))
        self.assertEqual(list(party)[0], "header.unknown_00")
        self.assertEqual(list(party)[-1], "trailer.unknown_14a9")

    def test_SYN_6_offsets(self) -> None:
        self.dump()
        offset, yoffset = self.rows("OFFSET.DAT"), self.rows("YOFFSET.DAT")
        self.assertEqual((sorted(offset), sorted(yoffset)), ([0, 1], [0, 1]))
        self.assertEqual((len(offset[1]), len(yoffset[1])), (32, 16))
        self.assertEqual(offset[1]["[15][1]"], "-3")
        self.assertEqual(yoffset[1]["[15]"], "-5")
        self.assertEqual(len(read_tsv(self.out / "OFFSET.DAT.tsv")), 64)
        self.assertEqual(len(read_tsv(self.out / "YOFFSET.DAT.tsv")), 32)

    def test_SYN_7_rumours(self) -> None:
        records = text.decode(str(self.art / "TEXT1.RUM")).fields["records"]
        self.assertEqual(records[0], "")
        self.assertIsInstance(records[1], dict)
        self.dump()
        for key in ("TEXT1.RUM", "TEXT2.RUM"):
            with self.subTest(key):
                rows = self.rows(key)
                self.assertEqual(sorted(rows), [0, 1])
                for i, plain in enumerate(RUM_PLAIN):
                    self.assertEqual(list(rows[i]), ["text"])
                    self.assertEqual(len(rows[i]["text"]), 512)
                    self.assertEqual(rows[i]["text"], plain.hex())

    def test_SYN_8_lower_case_names(self) -> None:
        for folder, old, new in (("ART", "ITEMS.ITM", "items.itm"), ("", "PORT10.ROL", "port10.rol"),
                                 ("ART", "TPL1.PRT", "bnk0.prt")):
            self.place(folder, old).rename(self.place(folder, new))
        self.dump()
        dumped = names(self.out)
        for name in ("ITEMS.ITM.tsv", "PORT10.ROL.tsv", "BNK0.PRT.tsv"):
            self.assertIn(name, dumped)
        self.assertNotIn("TPL1.PRT.tsv", dumped)
        self.assertEqual(sorted(self.rows("ITEMS.ITM")), [0, 1, 2])

    def test_SYN_9_globs(self) -> None:
        (self.art / "TPL2.PRT").write_bytes(record(loc.PRT, 60, lambda r: r.update(port=2222)))
        (self.game / "PORT20.ROL").write_bytes(record(save.ROL, 61, lambda r: r.update(loan=-55)))
        (self.art / "EXTRA.PRT").mkdir()
        self.dump()
        dumped = names(self.out)
        for name in ("TPL1.PRT.tsv", "TPL2.PRT.tsv", "PORT10.ROL.tsv", "PORT20.ROL.tsv"):
            self.assertIn(name, dumped)
        self.assertNotIn("EXTRA.PRT.tsv", dumped)
        self.assertEqual(self.rows("TPL2.PRT")[0]["port"], "2222")
        self.assertNotEqual(self.rows("TPL1.PRT")[0]["port"], "2222")
        self.assertEqual(self.rows("PORT20.ROL")[0]["loan"], "-55")
        self.assertNotEqual(self.rows("PORT10.ROL")[0]["loan"], "-55")

    # [DR-1.0.1 #265] CP_265 SYN-11
    def test_SYN_11_stock(self) -> None:
        self.assertEqual(len(synthetic_files()[("ART", "STR1.INV")]), 18)
        self.dump()
        rows = self.rows("STR1.INV")
        self.assertEqual(list(rows), [0])
        inv = rows[0]
        paths = ["header.unused_00", "header.sells", "header.items"]
        paths += [f"lines[{i}].{f}" for i in range(2) for f in ("id", "count", "chance", "minimum")]
        self.assertEqual(list(inv), paths)
        self.assertRegex(inv["header.unused_00"], r"^[0-9a-f]{8}$")
        self.assertEqual(inv["header.sells"], "145")
        self.assertEqual((inv["lines[1].id"], inv["lines[1].count"], inv["lines[1].chance"]), ("777", "-2", "250"))
        self.assertNotEqual(inv["lines[0].id"], "777")

    # [DR-1.0.1 #265] CP_265 SYN-12
    def test_SYN_12_cycling(self) -> None:
        self.dump()
        rows = self.rows("PORT30.CYL")
        self.assertEqual(sorted(rows), [0, 1])
        self.assertEqual(list(rows[1]), ["mode", "first", "last", "delay", "next"])
        self.assertEqual(rows[1]["next"], "65535")
        self.assertNotEqual(rows[1]["mode"], rows[0]["mode"])

    # [DR-1.0.1 #265] CP_265 SYN-13: a header alone is a stock of no lines (the other side of loc.py's refusal).
    def test_SYN_13_header_only(self) -> None:
        (self.art / "STR1.INV").write_bytes(synthetic_files()[("ART", "STR1.INV")][:6])
        self.dump()
        rows = self.rows("STR1.INV")
        self.assertEqual(list(rows), [0])
        self.assertEqual(list(rows[0]), ["header.unused_00", "header.sells", "header.items"])

    # [DR-1.0.1 #300] CP_300 SYN-14
    def test_SYN_14_deck_map(self) -> None:
        self.assertEqual(len(synthetic_files()[("ART", "DNG1.OML")]), 1024 + 22 + 6 + 13 + 18 + 22 + 3)
        self.dump()
        rows = self.rows("DNG1.OML")
        self.assertEqual(list(rows), [0, 129])
        header = [f"header.{f}" for f, _ in OML_HEADER]
        paths = header + [f"cells[{i}].{f}" for i in range(2) for f in ("tile", "flags", "area")]
        paths += [f"danims[0].{f}" for f, _ in oml.DANIM_FIELDS]
        paths += [f"dressings[{i}].{f}" for i in range(2) for f, _ in oml.DRESSING_FIELDS]
        self.assertEqual(list(rows[0]), paths)
        self.assertEqual(list(rows[129]), header + ["cells[0].tile", "cells[0].flags", "cells[0].area"])
        level = rows[0]
        self.assertRegex(level["header.unknown_7"], r"^[0-9a-f]{6}$")
        self.assertRegex(level["header.editor_pointers"], r"^[0-9a-f]{24}$")
        self.assertEqual((level["header.width"], level["header.height"]), ("2", "1"))
        self.assertEqual((level["header.danim_count"], level["header.dressing_count"]), ("1", "2"))
        self.assertEqual((level["danims[0].frame"], level["danims[0].x"]), ("-1", "-2"))
        self.assertEqual((level["dressings[1].y"], level["dressings[1].entry"]), ("300", "200"))
        self.assertNotEqual(level["dressings[0].y"], "300")
        self.assertEqual(rows[129]["cells[0].tile"], "9")
        self.assertNotEqual(level["cells[0].tile"], "9")

    # [DR-1.0.1 #300] CP_300 SYN-15
    def test_SYN_15_start_positions(self) -> None:
        self.assertEqual(len(synthetic_files()[("ART", "S1C0.IPC")]), 12)
        self.dump()
        rows = self.rows("S1C0.IPC")
        self.assertEqual(sorted(rows), [0, 1])
        self.assertEqual(rows[1], {"x": "-1", "y": "300", "unused_4": "-127"})
        self.assertNotEqual((rows[0]["x"], rows[0]["y"], rows[0]["unused_4"]), ("-1", "300", "-127"))
        self.assertTrue(all(rows[0][k] != rows[1][k] for k in ("x", "y", "unused_4")))

    # [DR-1.0.1 #125]
    def test_SYN_10_saves(self) -> None:
        def edit(rec: dict) -> None:
            dg, game = rec["dgroup"], rec["game"]
            dg["planets"][7]["name"] = "PLANET7"
            dg["planets"][7].pop("name_tail", None)
            dg["stars"][99]["color"] = 13
            game["pois"][14]["name"] = "POI14"
            game["pois"][14].pop("name_tail", None)
            game["weapons"][9]["id"] = 99
            game["ship"]["weapons"] = "1234:abcd"
            game["cargo_job_fee"] = -2
            rec["heading_dot"]["y"] = -1
            rec["nav_blink_tick"] = 4294967295
            rec["enemy_crew"]["enemy_gold"] = -5
            rec["enemy_crew"]["unknown_6ad7"] = 7
        (self.game / "s2.gsf").write_bytes(record(save.GSF, 70, edit))
        (self.art / "S9.GSF").write_bytes(record(save.GSF, 71))
        (self.game / "X.GSF").mkdir()
        self.dump()
        self.assertEqual([n for n in names(self.out) if ".GSF" in n], ["S1.GSF.tsv", "S2.GSF.tsv"])
        s1, s2 = self.rows("S1.GSF"), self.rows("S2.GSF")
        self.assertEqual((list(s1), list(s2)), ([0], [0]))
        self.assertEqual((len(s1[0]), len(s2[0])), (leaf_count(save.GSF), leaf_count(save.GSF)))
        self.assertEqual(len(read_tsv(self.out / "S2.GSF.tsv")), leaf_count(save.GSF))
        wanted = {"dgroup.planets[7].name": (b"PLANET7" + bytes(13)).hex(), "dgroup.stars[99].color": "13",
                  "game.pois[14].name": (b"POI14" + bytes(15)).hex(), "game.weapons[9].id": "99",
                  "game.ship.weapons": "1234:abcd", "game.cargo_job_fee": "-2", "heading_dot.y": "-1",
                  "nav_blink_tick": "4294967295", "enemy_crew.enemy_gold": "-5", "enemy_crew.unknown_6ad7": "7"}
        for path, value in wanted.items():
            with self.subTest(path):
                self.assertEqual(s2[0][path], value)
                self.assertNotEqual(s1[0][path], value)
        self.assertEqual(list(s2[0])[-1], "enemy_crew.unknown_6ad7")


class ToolBehaviour(SyntheticCase):
    def test_TOOL_3_summary_line(self) -> None:
        item, char = leaf_count(db.ITEM), leaf_count(db.CHARACTER)
        party = leaf_count(db.PARTY_HEADER_FIELDS) + 10 * char + leaf_count(db.PARTY_TRAILER_FIELDS)
        self.assertEqual(party, 2572)
        rows = (7 * item + 3 * char + leaf_count(db.SHIP) + 3 * leaf_count(db.CARGO) + leaf_count(loc.PRT)
                + leaf_count(save.ROL) + leaf_count(small.PREFS) + party + 2 * 32 + 2 * 16 + 4
                + leaf_count(save.GSF))  # [DR-1.0.1 #125]
        # [DR-1.0.1 #265] STR1.INV: record 0, 3 + 4 x 2 rows; PORT30.CYL: 2 records of 5 rows.
        stock = leaf_count(loc.INV_HEADER) + 2 * leaf_count(loc.INV_ITEM) + 2 * leaf_count(oml.CYL_FIELDS)
        self.assertEqual(stock, 21)
        # [DR-1.0.1 #300] DNG1.OML: records 0 and 129, 9 + 3 x 2 + 9 + 5 x 2 and 9 + 3 rows; S1C0.IPC: 2 records of 3.
        deck = 2 * leaf_count(OML_HEADER) + 3 * leaf_count(OML_CELL) + leaf_count(oml.DANIM_FIELDS) \
            + 2 * leaf_count(oml.DRESSING_FIELDS) + 2 * leaf_count(loc.IPC_POS)
        self.assertEqual(deck, 52)
        code, stdout, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 0, err)
        self.assertEqual(stdout, f"files=23 records=34 rows={rows + stock + deck}\n")
        self.assertEqual(len((self.out / "index.tsv").read_text("ascii").splitlines()), 23)

    def test_TOOL_4_a_rerun_removes_only_its_own_outputs(self) -> None:
        self.dump()
        stale, index = self.out / "OLD.ITM.tsv", self.out / "index.tsv"
        kept = {self.out / "keep.txt": b"keep", self.out / "notes.tsv": b"notes"}
        stale.write_bytes(b"stale")
        index.write_bytes(b"stale index\n")
        for path, data in kept.items():
            path.write_bytes(data)
        self.dump()
        self.assertFalse(stale.exists())
        self.assertNotIn(b"stale", index.read_bytes())
        self.assertIn(b"ITEMS.ITM\t3\t", index.read_bytes())
        for path, data in kept.items():
            self.assertEqual(path.read_bytes(), data)
        self.assertTrue((self.out / "ITEMS.ITM.tsv").is_file())

    def test_TOOL_5_a_corrupt_file_of_each_kind(self) -> None:
        cases = (("ART", "ITEMS.ITM", 1), ("ART", "TPL1.PRT", 151), ("", "PORT10.ROL", 41), ("", "PREFS.DAT", 7),
                 ("", "DEFAULT.PTY", 5289), ("ART", "TEXT1.RUM", 255),
                 ("", "S1.GSF", GSF_SIZE - 1),  # [DR-1.0.1 #125]
                 # [DR-1.0.1 #265] no header; a 1-byte tail after a whole line; after a whole record
                 ("ART", "STR1.INV", 5), ("ART", "STR1.INV", 13), ("ART", "PORT30.CYL", 7),
                 # [DR-1.0.1 #300] a byte after the last level; a cut table; a cut record and a tail
                 ("ART", "DNG1.OML", len(synthetic_files()[("ART", "DNG1.OML")]) + 1), ("ART", "DNG1.OML", 1023),
                 ("ART", "S1C0.IPC", 7), ("ART", "S1C0.IPC", 13))
        for folder, name, size in cases:
            with self.subTest(name):
                # A rerun over a complete dump: the old index.tsv must go, or a failed dump reads as complete.
                self.dump()
                path = self.place(folder, name)
                good = path.read_bytes()
                path.write_bytes(good[:size] + b"\1" * (size - len(good)))  # [DR-1.0.1 #300] or one byte more
                self.assertEqual(path.stat().st_size, size)
                try:
                    code, _, err = self.run_main(self.game, "--out", self.out)
                finally:
                    path.write_bytes(good)
                self.assertEqual(code, 1, err)
                self.assertTrue(err.startswith("fmt_records: "), err)
                self.assertIn(name, err)
                self.assertEqual(err.count("\n"), 1, err)
                self.assertFalse((self.out / "index.tsv").exists())

    # [DR-1.0.1 #125]
    def test_TOOL_6_a_long_save(self) -> None:
        self.dump()
        path = self.place("", "S1.GSF")
        path.write_bytes(path.read_bytes() + b"\1")
        self.assertEqual(path.stat().st_size, GSF_SIZE + 1)
        code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 1, err)
        self.assertTrue(err.startswith("fmt_records: "), err)
        self.assertIn("S1.GSF", err)
        self.assertEqual(err.count("\n"), 1, err)
        self.assertFalse((self.out / "index.tsv").exists())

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

    def test_INP_3_each_entry_absent(self) -> None:
        by_entry = {}
        for folder, name in synthetic_files():
            pattern_ = next(p for f, p in TABLE if f == folder and fnmatch.fnmatchcase(name, p))
            by_entry[(folder, pattern_)] = name
        self.assertEqual(len(by_entry), 23)  # [DR-1.0.1 #125] [DR-1.0.1 #265] [DR-1.0.1 #300]
        for (folder, pattern_), name in by_entry.items():
            with self.subTest(pattern_):
                held, moved = self.place(folder, name), self.tmp / f"held_{name}"
                held.rename(moved)
                try:
                    code, _, err = self.run_main(self.game, "--out", self.out)
                finally:
                    moved.rename(held)
                self.assertEqual(code, 2, err)
                self.assertIn(pattern_, err)
                self.assertIn(str(self.game / folder if folder else self.game), err)
                self.assertFalse((self.out / "index.tsv").exists())

    def test_INP_4_decoders_absent(self) -> None:
        fake = self.tmp / "no_sj_decomp"
        with mock.patch.object(fr, "SJ_DECOMP", fake):
            code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn(str(fake / "tools" / "fmt"), err)
        self.assertFalse(self.out.exists())
        with self.subTest("present, but its import fails"):
            # With the real fmt off sys.modules, the broken one is found only when its tools folder comes first.
            broken = self.tmp / "broken_sj_decomp"
            (broken / "tools" / "fmt").mkdir(parents=True)
            (broken / "tools" / "fmt" / "__init__.py").write_text('raise RuntimeError("broken decoder")\n')
            with mock.patch.object(fr, "SJ_DECOMP", broken), mock.patch.object(sys, "path", list(sys.path)), \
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
        real = fr.list_folder

        def listing(folder: pathlib.Path) -> list[str]:
            found = real(folder)
            return sorted(found + ["port10.rol"]) if pathlib.Path(folder) == self.game else found

        self.assertIn("PORT10.ROL", real(self.game))
        with mock.patch.object(fr, "list_folder", side_effect=listing):
            code, _, err = self.run_main(self.game, "--out", self.out)
        self.assertEqual(code, 2, err)
        self.assertIn("PORT10.ROL", err)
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
        control = "import sys\nsys.path.insert(0, sys.argv[1])\nfrom fmt import db, loc, oml, save, small, text\n"
        written = {p.rsplit("/", 1)[-1].split(".")[0] for p in compiled("-c", control, str(SJD / "tools"))}
        self.assertTrue(set(DECODERS) <= written, written)


class Guards(SyntheticCase):
    """On fake roots; a run that passes a guard stops at the replaced load_decoders."""

    def setUp(self) -> None:  # noqa: N802
        super().setUp()
        self.fake_sjd, self.fake_repo = self.tmp / "fake" / "SJ_decomp", self.tmp / "fake" / "SJ_port"
        patcher = mock.patch.multiple(fr, SJ_DECOMP=self.fake_sjd, REPO=self.fake_repo)
        patcher.start()
        self.addCleanup(patcher.stop)

    @staticmethod
    def absolute(path: object) -> pathlib.Path:
        return pathlib.Path(os.path.abspath(path))

    def refused(self, game: object, out: object, words: str) -> None:
        with self.assertRaises(fr.SetupError) as caught:
            fr.check_paths(self.absolute(game), self.absolute(out))
        self.assertIn(words, str(caught.exception))
        with mock.patch.object(fr, "load_decoders", side_effect=AssertionError("a run passed the guards")):
            code, _, err = self.run_main(game, "--out", out)
        self.assertEqual(code, 2)
        self.assertTrue(err.startswith("fmt_records: "), err)
        self.assertIn(words, err)

    def accepted(self, game: object, out: object) -> None:
        self.assertIsNone(fr.check_paths(self.absolute(game), self.absolute(out)))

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
        if "FMT_RECORDS_UNDER_TEST" not in os.environ:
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
    """tests/fmt_records.cmake through cmake -P, as CTest runs it."""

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
        expected = sorted([f"{name.upper()}.tsv" for _, name in synthetic_files()] + ["index.tsv"])
        self.assertEqual(len(expected), 24)  # [DR-1.0.1 #125] [DR-1.0.1 #265] [DR-1.0.1 #300]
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
        self.assertIn("fmt_records:", output)
        self.assertFalse((self.out / "index.tsv").exists())
        # Each of the helper's own checks alone, against a stand-in tool in a fake repository.
        writes_index = ("import os, sys\nos.makedirs(sys.argv[3])\n"
                        "open(os.path.join(sys.argv[3], 'index.tsv'), 'w').close()\n")
        cases = (("the tool is missing", None, "fmt_records.py not found."),
                 ("exit 3 although index.tsv is there", writes_index + "sys.exit(3)\n", "fmt_records.py exited 3"),
                 ("exit 0 without index.tsv", "", "the tool wrote no"))
        for i, (case, source, message) in enumerate(cases):
            with self.subTest(case):
                repo = self.tmp / f"fake_repo{i}"
                (repo / "tools").mkdir(parents=True)
                if source is not None:
                    (repo / "tools" / "fmt_records.py").write_text(source)
                code, output = self.helper(self.game, repo=repo)
                self.assertNotEqual(code, 0, output)
                self.assertIn(message, " ".join(output.split()))  # CMake wraps a long message


if __name__ == "__main__":
    unittest.main()
