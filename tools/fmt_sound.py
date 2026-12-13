# [DR-1.0.1 #370]
"""The sound files' oracle: dump every song, library entry and sound the C12 audio tests compare with.

TA-1.0.1.12 §4.10, §8, coding plan CP_370 D-1, D-2, on tools/fmt_records.py's pattern (TA-1.0.1.4 §4.9).
SJ_decomp's tools/fmt decoders xmi, adlib and voc are imported in process with bytecode writing off, and
<game dir> is only read. Written under --out, tab-separated, ASCII, LF, no header; integers in decimal,
bytes in lower-case hex; no value is empty or holds a tab:
  <FILE>.tsv   per file read (<FILE> its name upper-cased):
               a song (ST<n>_GR1.XMI), xmi.py's one sequence:
                 timb <patch> <bank>                               per TIMB entry, in file order
                 event <tick> <status> <data1> <data2> <duration>  per 9n, Bn and Cn event, in file order
                                                                   (data2 0 for Cn; duration 0 but for 9n)
                 end <tick>                                        the end of track's tick
                 peak <notes>                                      the most notes queued at once: at each
                                                                   note, the notes whose tick plus duration
                                                                   is later than its tick, with it
               the library (STDPATCH.AD), per header entry i:
                 timbre <i> <bank> <patch> <offset> <the 14 bytes from the length word>
                 level <i> <k> <vol> <11 values>                   k 0-15, vol = adlib.ail_volume(8k), the
                                                                   values of adlib.registers(t, 0, vol)
               a sound (<n>.VOC), from voc.pcm:
                 rate <hz>, count <samples>, pcm <samples>
  index.tsv    one line per file, "<FILE>\\t<kind>\\t<n>\\n", sorted by <FILE>; kind song (n: its event lines),
               library (n: its timbre lines) or sound (n: its samples); written last, so its presence
               means a complete dump
The files read, at the game directory's top level only (names compared ignoring case; each entry must
match a file, and two spellings of one name are refused): ST<digits>_GR1.XMI, STDPATCH.AD, <digits>.VOC.
So the _GR0 and _GR3 songs, the <n>PC.VOC samples and SAMPLE.AD, which the port never reads, are not
dumped. A rerun first removes index.tsv and every *.*.tsv directly under --out and keeps anything else.

Usage: python tools/fmt_sound.py <game dir> --out DIR

--out must not be a drive root or an existing file, nor lie inside SJ_decomp, overlap <game dir>, or lie
inside SJ_port other than under build/ or tmp/; <game dir> must not lie inside SJ_decomp's GOG folder.

Exit codes: 0 written (one summary line on stdout); 1 a file failed to decode or write, a song of other than
one sequence or with an event that has no line (a sysex, 8n, An, Dn, En), a timbre whose length word is
not 0Eh, or a value that would be empty (a sound without samples) (one line on stderr, no index.tsv);
2 a setup problem (one line on stderr, or argparse's usage). Standard library only.
"""
from __future__ import annotations

import argparse
import fnmatch
import os
import pathlib
import re
import struct
import sys
import types
from collections.abc import Callable, Sequence

REPO = pathlib.Path(__file__).resolve().parents[1]
SJ_DECOMP = REPO.parent / "SJ_decomp"
GOG_FOLDER = "Spelljammer Pirates of Realmspace"
INDEX = "index.tsv"

# (pattern of the upper-cased name, kind): CP_370 D-2's three entries, all at the top level.
ENTRIES = (
    (r"ST[0-9]+_GR1\.XMI", "song"),
    (r"STDPATCH\.AD", "library"),
    (r"[0-9]+\.VOC", "sound"),
)
TIMBRE_BYTES = 14  # the length word and a 2-operator timbre's 12 bytes (length word 0Eh)
LEVELS = 16        # the velocity curve's 16 steps: velocity >> 3

Lines = list[tuple[str, ...]]


class SetupError(Exception):
    """The run cannot be set up; main() prints one line on stderr and exits 2."""


# -- paths (fmt_records' rules, copied: CP_370 D-2) -----------------------------------------------------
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


# -- SJ_decomp's decoders --------------------------------------------------------------------------------
def load_decoders() -> types.SimpleNamespace:
    """xmi, adlib (which imports cat) and voc from <SJ_DECOMP>/tools/fmt, imported with bytecode writing off
    so nothing appears in SJ_decomp. The folder is checked first, so an already imported fmt cannot mask
    its absence."""
    tools = SJ_DECOMP / "tools"
    if not (tools / "fmt").is_dir():
        raise SetupError(f"SJ_decomp's decoders not found: {tools / 'fmt'}")
    sys.dont_write_bytecode = True
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    try:
        from fmt import adlib, voc, xmi  # noqa: PLC0415 - found at run time
    except Exception as exc:  # noqa: BLE001 - any failure there is a setup error
        raise SetupError(f"cannot import SJ_decomp's decoders from {tools / 'fmt'}: "
                         f"{type(exc).__name__}: {exc}") from exc
    return types.SimpleNamespace(adlib=adlib, voc=voc, xmi=xmi)


# -- the files -------------------------------------------------------------------------------------------
def list_folder(folder: pathlib.Path) -> list[str]:
    """The regular files' names in one folder, sorted (the tests patch this listing)."""
    try:
        with os.scandir(folder) as found:
            return sorted(e.name for e in found if e.is_file())
    except OSError as exc:
        raise SetupError(f"cannot list {folder}: {exc}") from exc


def list_files(game_dir: pathlib.Path) -> list[tuple[str, pathlib.Path, str]]:
    """(<FILE>, path, kind) for every file of ENTRIES, in ENTRIES' order. An entry without a file, or two
    files giving one <FILE>, is refused: a wrong game directory must not yield a dump that passes."""
    if not game_dir.is_dir():
        raise SetupError(f"game directory not found: {game_dir}")
    listing = list_folder(game_dir)
    files, seen = [], set()
    for pattern, kind in ENTRIES:
        matched = [n for n in listing if re.fullmatch(pattern, n.upper())]
        if not matched:
            raise SetupError(f"no {pattern} in {game_dir}")
        for name in matched:
            key = name.upper()
            if key in seen:
                raise SetupError(f"two files give {key} in {game_dir}")
            seen.add(key)
            files.append((key, game_dir / name, kind))
    return files


def clear_outputs(out: pathlib.Path) -> None:
    """Remove index.tsv and every *.*.tsv directly under --out, keep anything else."""
    try:
        if out.is_dir():
            for entry in out.iterdir():
                lower = entry.name.lower()
                if entry.is_file() and (lower == INDEX or fnmatch.fnmatchcase(lower, "*.*.tsv")):
                    entry.unlink()
        out.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        raise SetupError(f"cannot prepare {out}: {exc}") from exc


# -- the lines (CP_370 D-1) --------------------------------------------------------------------------------
def peak_notes(notes: list[tuple[int, int]]) -> int:
    """TA-1.0.1.12 §4.4's count over (tick, duration) in file order: at each note, the notes before it whose
    tick plus duration is later than its tick, with it; the largest such count."""
    peak, ends = 0, []
    for tick, dur in notes:
        ends = [e for e in ends if e > tick]
        ends.append(tick + dur)
        peak = max(peak, len(ends))
    return peak


def lines_song(d: types.SimpleNamespace, path: str) -> tuple[Lines, int]:
    x = d.xmi.decode(path)
    if len(x.sequences) != 1:
        raise ValueError(f"{len(x.sequences)} sequences, not one")
    s = x.sequences[0]
    lines: Lines = [("timb", str(patch), str(bank)) for patch, bank in (s.timb or [])]
    events, notes = 0, []
    for e in s.events:
        hi = e.status & 0xF0
        if e.status == 0xFF:
            continue
        if hi not in (0x90, 0xB0, 0xC0):
            raise ValueError(f"event {e.status:02X} at tick {e.time} has no line")
        data2 = e.data[1] if hi != 0xC0 else 0
        dur = e.dur if hi == 0x90 else 0
        lines.append(("event", str(e.time), str(e.status), str(e.data[0]), str(data2), str(dur)))
        events += 1
        if hi == 0x90:
            notes.append((e.time, e.dur))
    lines.append(("end", str(d.xmi.end_time(s))))
    lines.append(("peak", str(peak_notes(notes))))
    return lines, events


def lines_library(d: types.SimpleNamespace, path: str) -> tuple[Lines, int]:
    raw = pathlib.Path(path).read_bytes()
    g = d.adlib.decode_ad(path, raw)
    lines: Lines = []
    for i, (t, off) in enumerate(zip(g.timbres, g.offsets)):
        length = struct.unpack_from("<H", raw, off)[0]
        if length != d.adlib.OPL2_TIMBRE:
            raise ValueError(f"timbre {i} ({t.bank}, {t.patch}) at {off}: length word {length:02X}h, not 0Eh")
        lines.append(("timbre", str(i), str(t.bank), str(t.patch), str(off), raw[off:off + TIMBRE_BYTES].hex()))
        for k in range(LEVELS):
            vol = d.adlib.ail_volume(8 * k)
            values = [str(v) for _, v in d.adlib.registers(t, 0, vol)]
            lines.append(("level", str(i), str(k), str(vol), *values))
    return lines, len(g.timbres)


def lines_sound(d: types.SimpleNamespace, path: str) -> tuple[Lines, int]:
    hz, samples = d.voc.pcm(d.voc.decode(path))
    return [("rate", str(hz)), ("count", str(len(samples))), ("pcm", samples.hex())], len(samples)


BUILDERS: dict[str, Callable[[types.SimpleNamespace, str], tuple[Lines, int]]] = {
    "song": lines_song, "library": lines_library, "sound": lines_sound,
}


def tsv(lines: Lines) -> bytes:
    for line in lines:
        for value in line:
            if not value or "\t" in value or "\n" in value:
                raise ValueError(f"{line[0]}: no line for an empty value or one with a tab")
    return "".join("\t".join(line) + "\n" for line in lines).encode("ascii")


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="fmt_sound", description=__doc__.split("\n")[0])
    parser.add_argument("game_dir", help="the original's installation (its top level is read)")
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
        print(f"fmt_sound: {exc}", file=sys.stderr)
        return 2
    index = []
    totals = {"song": 0, "library": 0, "sound": 0}
    current = ""
    try:
        for key, path, kind in files:
            current = str(path)
            lines, n = BUILDERS[kind](decoders, str(path))
            (out / f"{key}.tsv").write_bytes(tsv(lines))
            index.append((key, kind, n))
            totals[kind] += n
        current = str(out / INDEX)
        text = "".join(f"{key}\t{kind}\t{n}\n" for key, kind, n in sorted(index))
        (out / INDEX).write_bytes(text.encode("ascii"))
    except Exception as exc:  # noqa: BLE001 - any failure of one file ends the run with its name
        print(f"fmt_sound: {current}: {exc}", file=sys.stderr)
        return 1
    print(f"files={len(index)} events={totals['song']} timbres={totals['library']} samples={totals['sound']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
