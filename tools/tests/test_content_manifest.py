# [DR-1.0.1 #54]
"""TA-1.0.1.2 AD-5 and AD-6 against src/engine/content/content_manifest.c (coding plan CP_54 §4, S7).

The table is parsed from the C file by a layout-independent regex. Three classes:
  Table     always runs: counts, order, 8.3 names, AD-6's kinds, no excluded name, names only
            (REQ-1.0.1 NFR-7);
  Sandbox   AD-6 applied to the sandbox's names gives the table, and every sandbox file is a
            manifest name or excluded; names resolve root-then-ART ignoring case (AD-5); the
            largest files (TA-1.0.1.2 §7, AD-5). The sandbox is SJPORT_GAME_DIR, else
            <repo>/../SJ_decomp/work/game/SPELLJAM (never the GOG folder: TA-1.0.1.2 AD-11);
            the class skips when it is absent;
  Traces    every installation name the ten SJ_decomp traces/p701 runs open (meta.json
            int21.opens) is a manifest name or excluded; skips without the traces or the sandbox.
Everything is only read. Standard library only.
"""
from __future__ import annotations

import json
import os
import pathlib
import re
import unittest

REPO = pathlib.Path(__file__).resolve().parents[2]
MANIFEST_C = REPO / "src" / "engine" / "content" / "content_manifest.c"
SJ_DECOMP = REPO.parent / "SJ_decomp"
TRACES = SJ_DECOMP / "traces" / "p701"

COUNT, REQUIRED, OPTIONAL = 714, 669, 45

ENTRY_RE = re.compile(r'\{\s*"([^"\\]*)"\s*,\s*(CONTENT_REQUIRED|CONTENT_OPTIONAL)\s*\}')
LITERAL_RE = re.compile(r'"(?:[^"\\\n]|\\.)*"')
DOS_CHAR = r"[A-Z0-9!#$%&'()\-@^_`{}~]"
NAME_83_RE = re.compile(DOS_CHAR + r"{1,8}\." + DOS_CHAR + r"{1,3}")

# AD-6's kinds.
OPTIONAL_RE = re.compile(r"ST\d+_GR1\.XMI|\d+\.VOC")  # the songs and the samples (RL-22)
LIBS = frozenset({  # the nine LIB archives (SJ:formats/LIB.md)
    "DRESS0.LIB", "DRESS1.LIB", "DRESS2.LIB", "ICON0.LIB", "SPELLANM.LIB", "STORY.LIB",
    "TILE0.LIB", "TILE1.LIB", "TNM0.LIB",
})
OTHER_REQUIRED = frozenset({  # the small files and C12's timbres
    "MUSPELLS.DAT", "CLSPELLS.DAT", "OFFSET.DAT", "YOFFSET.DAT", "MINENC.MNC", "STDPATCH.AD",
})
ART_EXTENSIONS = frozenset({  # ART's formats read by the game (SJ:formats/README.md)
    "MSH", "PCX", "MDA", "BDA", "ITM", "CHR", "SHI", "SWD", "CRG", "PRT", "IPC", "MPL", "OML",
    "CYL", "FNT", "BTN", "RUM", "TXT", "INV",
})

# What AD-6 leaves out, each with its source.
EXCLUSIONS = [
    (r"[^.]+\.EXE", "U§4.6 the EXEs; AD-6 SOUND.EXE"),
    (r"[^.]+\.BNK", "U§4.6 the .BNK banks"),
    (r"[^.]+\.ADV", "AD-6 the .ADV drivers"),
    (r"IBMSND\.COM", "AD-6"),
    (r"SAMPLE\.AD", "AD-6"),
    (r"SVVID\.DAT", "U§4.6"),
    (r"SOUND\.CFG", "U§4.6"),
    (r"STR\.DAT", "U§4.6"),
    (r"MEL_STD\.CAT", "U§4.6"),
    (r"\d+PC\.VOC", "AD-6 <n>PC.VOC"),
    (r"ST\d+_GR0\.XMI", "AD-6 ST<n>_GR0.XMI"),
    (r"ST\d+_GR3\.XMI", "AD-6 ST<n>_GR3.XMI"),
    (r"OHM[^.]*\.DMP", "AD-6 OHM*.DMP (SJ:formats/OML.md)"),
    (r"TITLE\.PCX", "AD-6 (SJ:formats/PCX.md)"),
    (r"POERT20\.PRT|DRY1\.INV|S0C0\.IPC|S0C1\.IPC|S98C0\.IPC|S98C1\.IPC|TAV1OLD\.MPL|WHR1\.MPL",
     "AD-6 nothing opens them (SJ:formats/LOCATIONS.md)"),
    (r"DEFAULT\.PTY|DEFAULT\.CRW|DEFAULT\.PIM|CREW\.PIM|DEFAULT\.CRG|OP\.CRG|OPCREW\.CRW|TEMP\.CRW"
     r"|PORT10\.ROL|PORT20\.ROL|PORT21\.ROL|PORT30\.ROL|PORT60\.ROL|PORT70\.ROL|CAPLOG\.LOG"
     r"|PREFS\.DAT", "U§4.3 rule 2, the current-game set but the shops' stock files"),
    (r"DEFAULT\.[^.]*", "U§4.3 rules 2 and 4: DEFAULT.* (AD-6 the current game)"),
    (r"TORIL_FN\.[^.]*", "U§4.3 rule 4"),
    (r"[^.]*\.(GSF|PTY|SFI)", "U§4.3 rule 1, AD-6 the saves <NAME>.GSF, .PTY, .SFI"),
]
EXCLUSION_RES = [(re.compile(pattern), source) for pattern, source in EXCLUSIONS]


def excluded(name: str) -> str | None:
    """The source of the first exclusion name matches, or None."""
    for pattern, source in EXCLUSION_RES:
        if pattern.fullmatch(name):
            return source
    return None


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.DOTALL)
    return re.sub(r"//[^\n]*", "", text)


def parse_table(text: str) -> list[tuple[str, str]]:
    return [(m.group(1), m.group(2)) for m in ENTRY_RE.finditer(strip_comments(text))]


def ad6(root: set[str], art: set[str]) -> tuple[set[str], set[str]]:
    """AD-6's rule applied to the upper-case file names of a game directory and its ART folder."""
    required, optional = set(), set()
    for name in root | art:
        if name in LIBS or name in OTHER_REQUIRED:
            required.add(name)
        elif OPTIONAL_RE.fullmatch(name):
            optional.add(name)
    for name in art:
        ext = name.rpartition(".")[2]
        if ext in ART_EXTENSIONS and excluded(name) is None:
            required.add(name)
    return required, optional


def game_dir() -> pathlib.Path:
    env = os.environ.get("SJPORT_GAME_DIR")
    return pathlib.Path(env) if env else SJ_DECOMP / "work" / "game" / "SPELLJAM"


def files_of(folder: pathlib.Path) -> dict[str, list[pathlib.Path]]:
    """The folder's files by upper-case name (a list, to see names equal ignoring case)."""
    found: dict[str, list[pathlib.Path]] = {}
    for path in sorted(folder.iterdir()):
        if path.is_file():
            found.setdefault(path.name.upper(), []).append(path)
    return found


def art_of(game: pathlib.Path) -> pathlib.Path | None:
    for path in sorted(game.iterdir()):
        if path.is_dir() and path.name.upper() == "ART":
            return path
    return None


TABLE = parse_table(MANIFEST_C.read_text(encoding="utf-8"))
NAMES = [name for name, _ in TABLE]
REQUIRED_NAMES = {name for name, need in TABLE if need == "CONTENT_REQUIRED"}
OPTIONAL_NAMES = {name for name, need in TABLE if need == "CONTENT_OPTIONAL"}


class Table(unittest.TestCase):
    def test_counts(self) -> None:
        self.assertEqual(COUNT, len(TABLE))
        self.assertEqual(REQUIRED, len(REQUIRED_NAMES))
        self.assertEqual(OPTIONAL, len(OPTIONAL_NAMES))

    def test_sorted_unique_83(self) -> None:
        self.assertTrue(NAMES)
        for previous, name in zip(NAMES, NAMES[1:]):
            self.assertLess(previous.encode("ascii"), name.encode("ascii"), name)
        for name in NAMES:
            self.assertRegex(name, NAME_83_RE)
            self.assertIsNotNone(NAME_83_RE.fullmatch(name), name)

    def test_optional_kinds(self) -> None:
        self.assertTrue(OPTIONAL_NAMES)
        for name in OPTIONAL_NAMES:
            self.assertIsNotNone(OPTIONAL_RE.fullmatch(name), name)

    def test_required_kinds(self) -> None:
        self.assertTrue(REQUIRED_NAMES)
        self.assertLessEqual(LIBS | OTHER_REQUIRED, REQUIRED_NAMES)
        for name in REQUIRED_NAMES:
            ok = (name in LIBS or name in OTHER_REQUIRED
                  or name.rpartition(".")[2] in ART_EXTENSIONS)
            self.assertTrue(ok, name)
            self.assertIsNone(OPTIONAL_RE.fullmatch(name), name)

    def test_nothing_excluded(self) -> None:
        self.assertTrue(NAMES)
        for name in NAMES:
            self.assertIsNone(excluded(name), name)

    def test_exclusions_match(self) -> None:
        # Each exclusion catches what it names, so the test above cannot pass vacuously.
        for name in ("SJ.EXE", "SOUND.EXE", "FXV1.BNK", "SBPFM.ADV", "IBMSND.COM", "SAMPLE.AD",
                     "SVVID.DAT", "SOUND.CFG", "STR.DAT", "MEL_STD.CAT", "12PC.VOC",
                     "ST3_GR0.XMI", "ST3_GR3.XMI", "OHMP7.DMP", "TITLE.PCX", "WHR1.MPL",
                     "PORT30.ROL", "CAPLOG.LOG", "PREFS.DAT", "TEMP.CRW", "DEFAULT.NAM",
                     "DEFAULT.GSF", "TORIL_FN.DAT", "S1.GSF", ".PTY"):
            self.assertIsNotNone(excluded(name), name)
        for name in ("STR6.INV", "ITEMS.ITM", "ST3_GR1.XMI", "12.VOC", "CARGO.CRG"):
            self.assertIsNone(excluded(name), name)

    def test_names_only(self) -> None:
        # NFR-7: every string literal of the file (comments and #include lines aside) is an entry.
        text = strip_comments(MANIFEST_C.read_text(encoding="utf-8"))
        code = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))
        literals = [lit[1:-1] for lit in LITERAL_RE.findall(code)]
        self.assertEqual(COUNT, len(literals))
        self.assertEqual(NAMES, literals)


class Sandbox(unittest.TestCase):
    def setUp(self) -> None:
        self.game = game_dir()
        if not self.game.is_dir():
            self.skipTest(f"no sandbox at {self.game}")
        self.art = art_of(self.game)
        self.assertIsNotNone(self.art)
        self.root_files = files_of(self.game)
        self.art_files = files_of(self.art)

    def test_ad6_gives_the_table(self) -> None:
        required, optional = ad6(set(self.root_files), set(self.art_files))
        self.assertEqual(REQUIRED, len(required))
        self.assertEqual(OPTIONAL, len(optional))
        self.assertEqual(sorted(REQUIRED_NAMES), sorted(required))
        self.assertEqual(sorted(OPTIONAL_NAMES), sorted(optional))

    def test_every_file_named_or_excluded(self) -> None:
        names = set(self.root_files) | set(self.art_files)
        self.assertGreater(len(names), COUNT)
        for name in sorted(names):
            self.assertTrue(name in REQUIRED_NAMES or name in OPTIONAL_NAMES
                            or excluded(name) is not None, name)

    def test_resolves_root_then_art(self) -> None:
        # AD-5: no folder holds two names equal ignoring case, so the lookup is unambiguous.
        for files in (self.root_files, self.art_files):
            self.assertTrue(files)
            for name, paths in files.items():
                self.assertEqual(1, len(paths), name)
        for name in NAMES:
            self.assertTrue(name in self.root_files or name in self.art_files, name)

    def resolve(self, name: str) -> pathlib.Path:
        return (self.root_files.get(name) or self.art_files[name])[0]

    def test_largest_files(self) -> None:
        sizes = {name: self.resolve(name).stat().st_size for name in NAMES}
        largest = max(sizes, key=lambda n: sizes[n])
        self.assertEqual(("INTRO.BDA", 373024), (largest, sizes[largest]))
        lib = max(LIBS, key=lambda n: sizes[n])
        self.assertEqual(("ICON0.LIB", 71344), (lib, sizes[lib]))


def normalize(record: str) -> str:
    """An int21.opens record as an installation name, or a name with '\\' or ':' (none)."""
    for prefix in ("CREATE ", "EXEC "):
        if record.startswith(prefix):
            record = record[len(prefix):]
    name = record.split(" ", 1)[0].upper()
    for prefix in ("C:\\SPELLJAM\\", "ART\\"):
        if name.startswith(prefix):
            name = name[len(prefix):]
    return name


class Traces(unittest.TestCase):
    def setUp(self) -> None:
        if not TRACES.is_dir():
            self.skipTest(f"no traced runs at {TRACES}")
        game = game_dir()
        if not game.is_dir():
            self.skipTest(f"no sandbox at {game}")
        art = art_of(game)
        self.assertIsNotNone(art)
        self.installation = set(files_of(game)) | set(files_of(art))

    def test_opens_named_or_excluded(self) -> None:
        metas = sorted(TRACES.glob("*/meta.json"))
        self.assertEqual(10, len(metas))
        found: set[str] = set()
        for meta in metas:
            opens = json.loads(meta.read_text(encoding="utf-8"))["int21"]["opens"]
            self.assertTrue(opens, meta)
            for record in opens:
                name = normalize(record)
                if "\\" in name or ":" in name:
                    continue  # another drive or folder: no installation name
                if name in self.installation:
                    found.add(name)
        self.assertGreaterEqual(len(found), 200)
        for name in sorted(found):
            self.assertTrue(name in REQUIRED_NAMES or name in OPTIONAL_NAMES
                            or excluded(name) is not None, name)


if __name__ == "__main__":
    unittest.main()
