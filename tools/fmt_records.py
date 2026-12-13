# [DR-1.0.1 #94] [DR-1.0.1 #125] [DR-1.0.1 #265] [DR-1.0.1 #300]
"""The records' oracle: dump every record file the C4 record tests compare with, one row per leaf field.

TA-1.0.1.4 §4.9, AD-10, coding plan CP_94; TA-1.0.1.5 §4.6, coding plan CP_125; TA-1.0.1.9 §4.2, coding plan
CP_265 D-9 (the .INV and .CYL rows); TA-1.0.1.10 §4.2, coding plan CP_300 D-9 (the .OML and .IPC rows).
SJ_decomp's tools/fmt decoders are imported in process with bytecode writing off, and <game dir> is only read. Written under --out:
  <FILE>.tsv   per file read (<FILE> its name upper-cased with its extension, without its folder): one line
               per leaf field, "<record>\\t<path>\\t<value>\\n", ASCII, LF, no header; records in order, fields
               in the decoder's layout order. <path> is the decoder's within its record as save.flatten forms
               it (keys joined by ".", array elements "[i]"); a file read as one structure is record 0
               (DEFAULT.PTY: header.<f>, records[<i>].<f>, trailer.<f>; a .GSF: dgroup.<f>, game.<f>,
               heading_dot.<f>, nav_blink_tick, enemy_crew.<f>; a shop's .INV: header.<f>, lines[<i>].<f>);
               a .CYL file is one record per palette-cycling record; an .IPC file one record per start
               position; a deck map's .OML one record per filled slot of its table, in file order, numbered
               by the slot (header.<f>, then cells[<i>].<f> with i = y * width + x, danims[<i>].<f>,
               dressings[<i>].<f>; header.unknown_7 and header.editor_pointers in hex). Values: integers in
               decimal, a far pointer as ssss:oooo, an unknown span as lower-case hex, a char[n] string as its
               n bytes in hex (stale bytes after the NUL included), a .RUM record as its 256 decoded bytes in
               hex (path "text"). A count word and OFFSET.DAT's and YOFFSET.DAT's zero padding have no row.
  index.tsv    one line per file, "<FILE>\\t<records>\\t<rows>\\n", sorted by <FILE>; written last, so its
               presence means a complete dump
The files read (names compared ignoring case; each entry must match a file): in ART, ITEMS.ITM,
MUSPELL.ITM, CLERICSP.ITM, MONSTERS.CHR, SHIPS.SHI, CARGO.CRG, *.PRT, OFFSET.DAT, YOFFSET.DAT, TEXT1.RUM,
TEXT2.RUM, *.INV, *.CYL, DNG*.OML, S*C*.IPC; at the top level PORT*.ROL, PREFS.DAT, DEFAULT.PTY, DEFAULT.CRW,
DEFAULT.PIM, CREW.PIM, DEFAULT.CRG, *.GSF. A rerun first removes index.tsv and every *.*.tsv directly under --out and keeps anything else.

Usage: python tools/fmt_records.py <game dir> --out DIR

--out must not be a drive root or an existing file, nor lie inside SJ_decomp, overlap <game dir>, or lie
inside SJ_port other than under build/ or tmp/; <game dir> must not lie inside SJ_decomp's GOG folder.

Exit codes: 0 written (one summary line on stdout); 1 a file failed to decode or write, an .INV or .CYL file
with bytes past its last whole line or record among them, or an .OML or .IPC file with bytes past its last level
or record (one line on stderr, no index.tsv); 2 a setup problem (one line on stderr, or argparse's usage). Standard library only.
"""
from __future__ import annotations

import argparse
import fnmatch
import os
import pathlib
import struct
import sys
import types
from collections.abc import Callable, Iterator, Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
SJ_DECOMP = REPO.parent / "SJ_decomp"
GOG_FOLDER = "Spelljammer Pirates of Realmspace"
INDEX = "index.tsv"
ART = "ART"

# (folder, name or pattern, row builder): TA-1.0.1.4 §8's world.records list and shared.records' three files
# (CP_94 D-4). "" is the game directory itself; the builder names the decoder.
ENTRIES = (
    (ART, "ITEMS.ITM", "db"), (ART, "MUSPELL.ITM", "db"), (ART, "CLERICSP.ITM", "db"),
    (ART, "MONSTERS.CHR", "db"), (ART, "SHIPS.SHI", "db"), (ART, "CARGO.CRG", "db"),
    (ART, "*.PRT", "prt"), (ART, "OFFSET.DAT", "offsets"), (ART, "YOFFSET.DAT", "offsets"),
    (ART, "TEXT1.RUM", "rum"), (ART, "TEXT2.RUM", "rum"),
    ("", "PORT*.ROL", "rol"), ("", "PREFS.DAT", "prefs"), ("", "DEFAULT.PTY", "db"), ("", "DEFAULT.CRW", "db"),
    ("", "DEFAULT.PIM", "db"), ("", "CREW.PIM", "db"), ("", "DEFAULT.CRG", "db"),
    ("", "*.GSF", "gsf"),  # [DR-1.0.1 #125] the saves (TA-1.0.1.5 §4.6), top level only
    (ART, "*.INV", "inv"), (ART, "*.CYL", "cyl"),  # [DR-1.0.1 #265] TA-1.0.1.9 §4.2 (CP_265 D-9)
    (ART, "DNG*.OML", "oml"), (ART, "S*C*.IPC", "ipc"),  # [DR-1.0.1 #300] TA-1.0.1.10 §4.2 (CP_300 D-9)
)

Row = tuple[str, str]
Records = list[tuple[int, list[Row]]]


class SetupError(Exception):
    """The run cannot be set up; main() prints one line on stderr and exits 2."""


# -- paths (fmt_pictures' rules, CP_70 D-4; copied, CP_94 D-6) ---------------------------------------
def inside(path: pathlib.Path, parent: pathlib.Path) -> bool:
    """True when path is parent or lies inside it (path logic only, case ignored as on Windows)."""
    p, q = os.path.normcase(os.path.abspath(path)), os.path.normcase(os.path.abspath(parent))
    return p == q or p.startswith(q.rstrip("\\/") + os.sep)


def check_paths(game_dir: pathlib.Path, out: pathlib.Path) -> None:
    """Refuse by path logic alone, before anything is written or decoded."""
    if inside(game_dir, SJ_DECOMP / GOG_FOLDER):
        raise SetupError(f"the game directory lies inside the original game folder: {game_dir}")
    if out.parent == out:
        raise SetupError(f"--out is a drive root: {out}")
    if inside(out, SJ_DECOMP):
        raise SetupError(f"--out lies inside SJ_decomp: {out}")
    if inside(out, game_dir) or inside(game_dir, out):
        raise SetupError(f"--out overlaps the game directory: {out}")
    if inside(out, REPO) and not (inside(out, REPO / "build") or inside(out, REPO / "tmp")):
        raise SetupError(f"--out lies inside SJ_port, outside build/ and tmp/: {out}")
    if out.is_file():
        raise SetupError(f"--out is an existing file: {out}")


# -- SJ_decomp's decoders (CP_94 D-5) -----------------------------------------------------------------
def load_decoders() -> types.SimpleNamespace:
    """The six decoders from <SJ_DECOMP>/tools/fmt ([DR-1.0.1 #265] oml for .CYL), imported with bytecode writing off so nothing appears
    in SJ_decomp. The folder is checked first, so an already imported fmt cannot mask its absence."""
    tools = SJ_DECOMP / "tools"
    if not (tools / "fmt").is_dir():
        raise SetupError(f"SJ_decomp's decoders not found: {tools / 'fmt'}")
    sys.dont_write_bytecode = True
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    try:
        from fmt import db, loc, oml, save, small, text  # noqa: PLC0415 - found at run time
    except Exception as exc:  # noqa: BLE001 - any failure there is a setup error
        raise SetupError(f"cannot import SJ_decomp's decoders from {tools / 'fmt'}: "
                         f"{type(exc).__name__}: {exc}") from exc
    return types.SimpleNamespace(db=db, loc=loc, oml=oml, save=save, small=small, text=text)


# -- the files (CP_94 D-4) ----------------------------------------------------------------------------
def list_folder(folder: pathlib.Path) -> list[str]:
    """The regular files' names in one folder, sorted (the tests patch this listing)."""
    try:
        with os.scandir(folder) as found:
            return sorted(e.name for e in found if e.is_file())
    except OSError as exc:
        raise SetupError(f"cannot list {folder}: {exc}") from exc


def list_files(game_dir: pathlib.Path) -> list[tuple[str, pathlib.Path, str]]:
    """(<FILE>, path, builder) for every file of ENTRIES, in ENTRIES' order. An entry without a file, or
    two files giving one <FILE>, is refused: a wrong game directory must not yield a dump that passes."""
    if not game_dir.is_dir():
        raise SetupError(f"game directory not found: {game_dir}")
    art = game_dir / ART
    if not art.is_dir():
        raise SetupError(f"no ART folder in the game directory: {art}")
    listings = {folder: list_folder(game_dir / folder if folder else game_dir) for folder in {f for f, _, _ in ENTRIES}}
    files, seen = [], set()
    for folder, pattern, builder in ENTRIES:
        where = game_dir / folder if folder else game_dir
        matched = [n for n in listings[folder] if fnmatch.fnmatchcase(n.upper(), pattern)]
        if not matched:
            raise SetupError(f"no {pattern} in {where}")
        for name in matched:
            key = name.upper()
            if key in seen:
                raise SetupError(f"two files give {key} in {where}")
            seen.add(key)
            files.append((key, where / name, builder))
    return files


def clear_outputs(out: pathlib.Path) -> None:
    """Remove index.tsv and every *.*.tsv directly under --out, keep anything else (CP_94 D-7)."""
    try:
        if out.is_dir():
            for entry in out.iterdir():
                lower = entry.name.lower()
                if entry.is_file() and (lower == INDEX or fnmatch.fnmatchcase(lower, "*.*.tsv")):
                    entry.unlink()
        out.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        raise SetupError(f"cannot prepare {out}: {exc}") from exc


# -- the rows (CP_94 D-1-D-3) ---------------------------------------------------------------------------
def walk(d: types.SimpleNamespace, fields: list, rec: dict, prefix: str) -> Iterator[Row]:
    """The leaf rows of one decoded record by its decoder's layout list (a string's size is in the layout,
    not the JSON); "<name>_tail" keys give no row of their own."""
    for name, t in fields:
        path = prefix + name
        if t == "dice":
            for key in ("sides", "count", "bonus"):
                yield f"{path}.{key}", str(rec[name][key])
        elif t == "P":
            yield path, rec[name]
        elif isinstance(t, str):
            yield path, str(rec[name])
        elif t[0] == "raw":
            yield path, rec[name]
        elif t[0] == "s":
            # The decoder's own packing gives the n bytes back: text, the NUL and the stale bytes after it.
            one = {name: rec[name]}
            if name + "_tail" in rec:
                one[name + "_tail"] = rec[name + "_tail"]
            yield path, d.db.pack_record([(name, t)], one).hex()
        elif t[0] == "a":
            for i, v in enumerate(rec[name]):
                yield f"{path}[{i}]", str(v)
        elif t[0] == "struct":
            for i, sub in enumerate(rec[name]):
                yield from walk(d, t[1], sub, f"{path}[{i}].")
        elif t[0] == "rec":
            yield from walk(d, t[1], rec[name], path + ".")
        else:
            raise ValueError(f"field {name}: unknown layout type {t!r}")


def rows_db(d: types.SimpleNamespace, path: str) -> Records:
    f = d.db.decode(path)
    if f.kind == "pty":
        rows = list(walk(d, d.db.PARTY_HEADER_FIELDS, f.header, "header."))
        for i, member in enumerate(f.records):
            rows += walk(d, d.db.CHARACTER, member, f"records[{i}].")
        rows += walk(d, d.db.PARTY_TRAILER_FIELDS, f.trailer, "trailer.")
        return [(0, rows)]
    fields = d.db.KINDS[f.kind][1]
    return [(i, list(walk(d, fields, rec, ""))) for i, rec in enumerate(f.records)]


def rows_prt(d: types.SimpleNamespace, path: str) -> Records:
    return [(0, list(walk(d, d.loc.PRT, d.loc.decode(path).fields, "")))]


def rows_rol(d: types.SimpleNamespace, path: str) -> Records:
    return [(0, list(walk(d, d.save.ROL, d.save.decode(path).fields, "")))]


# [DR-1.0.1 #125]
def rows_gsf(d: types.SimpleNamespace, path: str) -> Records:
    """A .GSF save: one record of save.flatten's paths (the decoder refuses any size but 13,329)."""
    return [(0, list(walk(d, d.save.GSF, d.save.decode(path).fields, "")))]


def rows_prefs(d: types.SimpleNamespace, path: str) -> Records:
    return [(0, list(walk(d, d.small.PREFS, d.small.decode(path).fields, "")))]


def rows_offsets(d: types.SimpleNamespace, path: str) -> Records:
    """OFFSET.DAT ([bearing][0|1]) or YOFFSET.DAT ([bearing]): the decoder's records only."""
    records = d.small.decode(path).fields["records"]
    return [(i, [(p, str(v)) for p, v in d.save.flatten(rec).items()]) for i, rec in enumerate(records)]


def rows_rum(d: types.SimpleNamespace, path: str) -> Records:
    """Each record's 256 decoded bytes, back from the decoder's text by its own encode_rum and xor."""
    records = d.text.decode(path).fields["records"]
    return [(i, [("text", d.text.xor(d.text.encode_rum({"records": [r]})).hex())]) for i, r in enumerate(records)]


# [DR-1.0.1 #265] TA-1.0.1.9 §4.2 (CP_265 D-9): the codecs' rows describe whole lines and records only.
def rows_inv(d: types.SimpleNamespace, path: str) -> Records:
    """A shop's .INV: one structure, record 0, the header's rows then each line's (save.flatten's paths). Bytes
    past the last whole line are refused; a file shorter than the header is loc.py's own refusal."""
    fields = d.loc.decode(path).fields
    if "tail" in fields:
        raise ValueError(f"{len(fields['tail']) // 2} bytes after the last whole line")
    rows = list(walk(d, d.loc.INV_HEADER, fields["header"], "header."))
    for i, line in enumerate(fields["lines"]):
        rows += walk(d, d.loc.INV_ITEM, line, f"lines[{i}].")
    return [(0, rows)]


def rows_cyl(d: types.SimpleNamespace, path: str) -> Records:
    """A .CYL: one record per PAL_CYCLE. Bytes past the last whole record are refused."""
    f = d.oml.decode(path)
    if f.tail:
        raise ValueError(f"{len(f.tail) // 2} bytes after the last whole record")
    return [(i, list(walk(d, d.oml.CYL_FIELDS, rec, ""))) for i, rec in enumerate(f.records)]


# [DR-1.0.1 #300] TA-1.0.1.10 §4.2 (CP_300 D-9): the codecs' rows describe whole levels and records only.
def rows_oml(d: types.SimpleNamespace, path: str) -> Records:
    """A deck map's .OML: one record per level, in file order, numbered by its slot (the level oml_level_read
    seeks). The header's seven bytes (the counts and the size from the lists), its two spans in hex, then each
    cell (i = y * width + x), danim and dressing. Bytes past the last level are refused; a gap, a cut level and a
    file shorter than its table are oml.py's own refusals."""
    f = d.oml.decode(path)
    if f.tail:
        raise ValueError(f"{len(f.tail) // 2} bytes after the last level")
    records = []
    for lv in f.levels:
        h, w = len(lv["tiles"]), len(lv["tiles"][0]) if lv["tiles"] else 0
        rows = [("header.tile_set", str(lv["tile_set"])), ("header.dress_set", str(lv["dress_set"])),
                ("header.tnm_set", str(lv["tnm_set"])), ("header.danim_count", str(len(lv["danims"]))),
                ("header.dressing_count", str(len(lv["dressings"]))), ("header.width", str(w)),
                ("header.height", str(h)), ("header.unknown_7", lv["unknown_7"]),
                ("header.editor_pointers",
                 struct.pack("<3I", *(d.db.ptr_value(p) for p in lv["pointers"])).hex())]
        for y in range(h):
            for x in range(w):
                i = y * w + x
                rows += [(f"cells[{i}].tile", str(lv["tiles"][y][x])), (f"cells[{i}].flags", str(lv["flags"][y][x])),
                         (f"cells[{i}].area", str(lv["areas"][y][x]))]
        for i, rec in enumerate(lv["danims"]):
            rows += walk(d, d.oml.DANIM_FIELDS, rec, f"danims[{i}].")
        for i, rec in enumerate(lv["dressings"]):
            rows += walk(d, d.oml.DRESSING_FIELDS, rec, f"dressings[{i}].")
        records.append((lv["slot"], rows))
    return records


def rows_ipc(d: types.SimpleNamespace, path: str) -> Records:
    """An .IPC: one record per IPC_POS. Bytes past the last whole record are refused."""
    fields = d.loc.decode(path).fields
    if "tail" in fields:
        raise ValueError(f"{len(fields['tail']) // 2} bytes after the last whole record")
    return [(i, list(walk(d, d.loc.IPC_POS, rec, ""))) for i, rec in enumerate(fields["records"])]


BUILDERS: dict[str, Callable[[types.SimpleNamespace, str], Records]] = {
    "db": rows_db, "prt": rows_prt, "rol": rows_rol, "prefs": rows_prefs, "offsets": rows_offsets, "rum": rows_rum,
    "gsf": rows_gsf,  # [DR-1.0.1 #125]
    "inv": rows_inv, "cyl": rows_cyl,  # [DR-1.0.1 #265]
    "oml": rows_oml, "ipc": rows_ipc,  # [DR-1.0.1 #300]
}


def tsv(records: Records) -> bytes:
    lines = []
    for record, rows in records:
        for path, value in rows:
            if not value or "\t" in value or "\n" in value or "\t" in path:
                raise ValueError(f"record {record}: {path}: no row for an empty value or one with a tab")
            lines.append(f"{record}\t{path}\t{value}\n")
    return "".join(lines).encode("ascii")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="fmt_records", description=__doc__.split("\n")[0])
    parser.add_argument("game_dir", help="the original's installation (it and its ART folder are read)")
    parser.add_argument("--out", required=True, help="the folder to write the dump into")
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    try:
        args = build_parser().parse_args(argv)
    except SystemExit as exc:
        return 0 if exc.code == 0 else 2
    game_dir, out = pathlib.Path(os.path.abspath(args.game_dir)), pathlib.Path(os.path.abspath(args.out))
    try:
        check_paths(game_dir, out)
        decoders = load_decoders()
        files = list_files(game_dir)
        clear_outputs(out)
    except SetupError as exc:
        print(f"fmt_records: {exc}", file=sys.stderr)
        return 2
    index = []
    current = ""
    try:
        for key, path, builder in files:
            current = str(path)
            records = BUILDERS[builder](decoders, str(path))
            (out / f"{key}.tsv").write_bytes(tsv(records))
            index.append((key, len(records), sum(len(rows) for _, rows in records)))
        current = str(out / INDEX)
        text = "".join(f"{key}\t{n}\t{rows}\n" for key, n, rows in sorted(index))
        (out / INDEX).write_bytes(text.encode("ascii"))
    except Exception as exc:  # noqa: BLE001 - any failure of one file ends the run with its name
        print(f"fmt_records: {current}: {exc}", file=sys.stderr)
        return 1
    print(f"files={len(index)} records={sum(n for _, n, _ in index)} rows={sum(r for _, _, r in index)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
