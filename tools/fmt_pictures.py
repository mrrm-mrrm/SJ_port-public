# [DR-1.0.1 #70]
"""The pictures' oracle: dump every picture of the original's six picture formats as raw indices.

TA-1.0.1.3 §4.12, AD-11, coding plan CP_70. SJ_decomp's tools/fmt decoders are imported in process with
bytecode writing off, and <game dir>/ART is only read. Written under --out, for every file:
  msh/<NAME>.idx                   the unpacked indices
  pcx/<NAME>.idx, <NAME>.pal       the indices; 768 6-bit components
  mda/<NAME>_<nn>.idx              mda.pictures: the key frame as 00, then the picture after each delta frame
  bda/<NAME>_<nn>.idx, <NAME>.pal  bda.pictures; the file's palette
  fnt/<NAME>.idx                   fnt.render of the 96 characters 20h-7Fh in order; values 0 and 1
  btn/<NAME>.json                  btn.to_json
  index.json                       {"<path of an .idx file relative to --out>": {"width": W, "height": H}, ...},
                                   one member per line sorted by key, LF, ASCII; written last, so its
                                   presence means a complete dump
A rerun replaces these seven outputs and keeps anything else under --out.

Usage: python tools/fmt_pictures.py <game dir> --out DIR

--out must not be a drive root or an existing file, nor lie inside SJ_decomp, overlap <game dir>, or lie
inside SJ_port other than under build/ or tmp/; <game dir> must not lie inside SJ_decomp's GOG folder.

Exit codes: 0 written (one summary line on stdout); 1 a file failed to decode or write (one line on stderr,
no index.json); 2 a setup problem (one line on stderr, or argparse's usage). Standard library only.
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import shutil
import sys
import types
from collections.abc import Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
SJ_DECOMP = REPO.parent / "SJ_decomp"
GOG_FOLDER = "Spelljammer Pirates of Realmspace"
FONT_TEXT = bytes(range(0x20, 0x80))
FOLDERS = ("msh", "pcx", "mda", "bda", "fnt", "btn")
INDEX = "index.json"


class SetupError(Exception):
    """The run cannot be set up; main() prints one line on stderr and exits 2."""


# -- paths ---------------------------------------------------------------------------------------
def inside(path: pathlib.Path, parent: pathlib.Path) -> bool:
    """True when path is parent or lies inside it (path logic only, case ignored as on Windows)."""
    p, q = os.path.normcase(os.path.abspath(path)), os.path.normcase(os.path.abspath(parent))
    return p == q or p.startswith(q.rstrip("\\/") + os.sep)


def check_paths(game_dir: pathlib.Path, out: pathlib.Path) -> None:
    """Refuse by path logic alone, before anything is written or decoded (CP_70 D-4)."""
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


# -- SJ_decomp's decoders --------------------------------------------------------------------------
def load_decoders() -> types.SimpleNamespace:
    """The six decoders from <SJ_DECOMP>/tools/fmt, imported with bytecode writing off so nothing appears
    in SJ_decomp. The folder is checked first, so an already imported fmt cannot mask its absence."""
    tools = SJ_DECOMP / "tools"
    if not (tools / "fmt").is_dir():
        raise SetupError(f"SJ_decomp's decoders not found: {tools / 'fmt'}")
    sys.dont_write_bytecode = True
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    try:
        from fmt import bda, btn, fnt, mda, msh, pcx  # noqa: PLC0415 - found at run time
    except Exception as exc:  # noqa: BLE001 - any failure there is a setup error
        raise SetupError(f"cannot import SJ_decomp's decoders from {tools / 'fmt'}: "
                         f"{type(exc).__name__}: {exc}") from exc
    return types.SimpleNamespace(msh=msh, pcx=pcx, mda=mda, bda=bda, fnt=fnt, btn=btn)


def list_files(d: types.SimpleNamespace, game_dir: pathlib.Path) -> dict[str, list[str]]:
    """Each format's files in <game dir>/ART by its decoder's own listing; a format with none is an error,
    since a wrong game directory must not yield an empty dump that passes (CP_70 D-2)."""
    if not game_dir.is_dir():
        raise SetupError(f"game directory not found: {game_dir}")
    art = game_dir / "ART"
    if not art.is_dir():
        raise SetupError(f"no ART folder in the game directory: {art}")
    files = {}
    for folder in FOLDERS:
        try:
            files[folder] = getattr(getattr(d, folder), f"{folder}_files")(str(art))
        except OSError as exc:
            raise SetupError(f"cannot list {art}: {exc}") from exc
        if not files[folder]:
            raise SetupError(f"no .{folder.upper()} file in {art}")
    return files


def clear_outputs(out: pathlib.Path) -> None:
    """Remove this tool's seven outputs only, so a rerun leaves no stale frame (CP_70 D-5)."""
    try:
        for name in (*FOLDERS, INDEX):
            target = out / name
            if target.is_dir():
                shutil.rmtree(target)
            else:
                target.unlink(missing_ok=True)
        for folder in FOLDERS:
            (out / folder).mkdir(parents=True)
    except OSError as exc:
        raise SetupError(f"cannot prepare {out}: {exc}") from exc


# -- the dump --------------------------------------------------------------------------------------
class Dump:
    """The output folder and the index of what has been written to it."""

    def __init__(self, out: pathlib.Path) -> None:
        self.out = out
        self.index: dict[str, tuple[int, int]] = {}

    def write_file(self, rel: str, data: bytes) -> None:
        (self.out / rel).write_bytes(data)

    def write_picture(self, rel: str, data: bytes, width: int, height: int) -> None:
        self.write_file(rel, data)
        self.index[rel] = (width, height)

    def write_index(self) -> None:
        """Written by hand (CP_70 D-1): two runs are byte-identical and C finds a picture with strstr."""
        members = [f'{json.dumps(key)}: {{"width": {w}, "height": {h}}}' for key, (w, h) in sorted(self.index.items())]
        text = "{\n" + ",\n".join(members) + "\n}\n"
        self.write_file(INDEX, text.encode("ascii"))

    def pictures(self, folder: str) -> int:
        return sum(1 for key in self.index if key.startswith(folder + "/"))


def write_msh(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    m = d.msh.decode(path)
    dump.write_picture(f"msh/{name}.idx", m.pixels, m.width, m.height)


def write_pcx(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    p = d.pcx.decode(path)
    dump.write_picture(f"pcx/{name}.idx", p.pixels, p.width, p.height)
    dump.write_file(f"pcx/{name}.pal", bytes(c for rgb in p.palette6 for c in rgb))


def write_mda(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    m = d.mda.decode(path)
    for k, picture in enumerate(d.mda.pictures(m)):
        dump.write_picture(f"mda/{name}_{k:02d}.idx", picture, m.width, m.height)


def write_bda(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    b = d.bda.decode(path)
    for k, picture in enumerate(d.bda.pictures(b)):
        dump.write_picture(f"bda/{name}_{k:02d}.idx", picture, d.bda.SCREEN_W, d.bda.SCREEN_H)
    dump.write_file(f"bda/{name}.pal", b.palette)


def write_fnt(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    width, height, pixels = d.fnt.render(d.fnt.decode(path), FONT_TEXT)
    dump.write_picture(f"fnt/{name}.idx", pixels, width, height)


def write_btn(d: types.SimpleNamespace, dump: Dump, path: str, name: str) -> None:
    """btn.py --out's text, without Windows' newline translation."""
    text = json.dumps(d.btn.to_json(d.btn.decode(path)), indent=1) + "\n"
    dump.write_file(f"btn/{name}.json", text.encode("ascii"))


WRITERS = {"msh": write_msh, "pcx": write_pcx, "mda": write_mda, "bda": write_bda, "fnt": write_fnt, "btn": write_btn}


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="fmt_pictures", description=__doc__.split("\n")[0])
    parser.add_argument("game_dir", help="the original's installation (its ART folder is read)")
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
        files = list_files(decoders, game_dir)
        clear_outputs(out)
    except SetupError as exc:
        print(f"fmt_pictures: {exc}", file=sys.stderr)
        return 2
    dump = Dump(out)
    try:
        for folder in FOLDERS:
            for current in files[folder]:
                name = os.path.splitext(os.path.basename(current))[0].upper()
                WRITERS[folder](decoders, dump, current, name)
        current = str(out / INDEX)
        dump.write_index()
    except Exception as exc:  # noqa: BLE001 - any failure of one file ends the run with its name
        print(f"fmt_pictures: {current}: {exc}", file=sys.stderr)
        return 1
    print(f"msh={len(files['msh'])} pcx={len(files['pcx'])} mda={len(files['mda'])} "
          f"mda_pictures={dump.pictures('mda')} bda={len(files['bda'])} bda_pictures={dump.pictures('bda')} "
          f"fnt={len(files['fnt'])} btn={len(files['btn'])}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
