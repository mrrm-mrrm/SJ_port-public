# [DR-1.0.1 #109] [DR-1.0.1 #116]
"""TA-1.0.1.4 AD-12's port-side scenario files in tools/scenarios/ (coding plan CP_109 §4, rows PS-1-PS-4;
CP_116 §4, rows PS-5-PS-8).

PS-1: tools/scenarios/captain.txt is SJ_decomp's captain with the `collect` header and no step changed.
PS-2: intro.except holds AD-12's eight names, captain.except the eight and AD-12's amendment's three (#109,
owner decision B1), each once and nothing else. PS-3: captain.expect's `files` are the traced original's
own changes and its pairs every file the four globs collect that the run leaves, with no rule. PS-4: the
driver converts both captain files to the same schedule.

[#116] The C4 oracle sweep's captain variants (AD-12 as amended by #116). PS-5: the port-side scenarios are
captain and the seven variants; each variant's header is captain's but for its own clock, distinct and
not the default. PS-6: each variant keeps captain's first and last steps (its ESC 5 s after the story,
not 8 s; captain_mage without the story's shot, #116 classify), presses its own class, alignment, race and sex keys and types its name; P is pressed only on the
class screen; captain_seed's steps are SJ_decomp's captain's but that wait. PS-7: each variant's .expect lists its predicted changed files and pairs
the same eleven files as captain's, with no rule; no variant has an .except. PS-8: the driver converts
each variant with its shots in order.

[#168] C6's scenarios (TA-1.0.1.6 §4.9; CP_168 §4, rows PS-9-PS-13). PS-9: travel.except holds §4.9's
seven names. PS-10: play.except holds the seven, sj_main, gui_deinit, copy_protection_check, the eight
derived ones and #168's amendment, gui_controls_free (CP_168 Q-1 (A)). PS-11: the eight follow from the
traced play: SJ's game-layer functions first executed after copy_protection_check and before the exec,
less those the port's PLAY GAME run of SJ lists; PS-11b checks that rule's edges. PS-12: cp_esc has no
except file. PS-13: the driver converts travel, play and cp_esc (the last against its recorded run).

[#170] The C6 oracle sweep's port-side scenarios (TA-1.0.1.6 §8, §4.9 as amended by #170; CP_170 §4,
rows PS-14-PS-17). PS-14: tools/scenarios/travel.txt and play.txt are SJ_decomp's with the `collect`
header and no step changed, and convert to SJ_decomp's schedules. PS-15: the four variants' headers: SF3,
the start mode, the save, the clock and the fixtures of CP_170 §2; the S3 variants start with travel's two
start-mode untils. PS-16: each .expect lists its predicted changed files (travel's and play's the traced
originals' own) and pairs the thirteen collected files with no rule; no variant has an .except. PS-17:
the driver converts each with its shots in order (travel_stage5 without a shot while the ship turns, #170
classify).

[#195] C7's scenario (TA-1.0.1.7 §4.7, AD-11; CP_195 §4, rows PS-5, PS-18-PS-21). PS-5: the port-side
scenarios gain save_load. PS-18: tools/scenarios/save_load.txt is SJ_decomp's with the five-glob `collect`
header (C6's four and P701.*) and no step changed. PS-19: save_load.except holds travel.except's seven names.
PS-20: save_load.expect's `files` are the traced original's changes; its sixteen pairs are the collected
files (the sandbox's and the traced new ones), with GD:PD-13's rule on DEFAULT.NAM and the save and view
noise and C5:AD-9's two pointer fields on P701.GSF, no rule elsewhere. PS-21: the driver converts it to
SJ_decomp's schedule with its five shots.

[#197] The C7 oracle sweep (TA-1.0.1.7 §8 and TA-1.0.1.6 §8 as amended by #197 and #205; CP_197 §4, rows PS-5,
PS-14, PS-17, PS-22-PS-25). PS-5: the port-side scenarios gain C7's three variants. PS-14, PS-17: travel.txt is
SJ_decomp's without the three shots after the course's roll (#205), and converts to SJ_decomp's schedule
without their lines. PS-22: each variant's header is travel's start (SF3, start mode 3, S3, the default clock,
no fixture, the two start-mode untils) with its collect globs. PS-23: each variant's keys, no ESC (after a PATH
commit ESC returns the empty name), and 7 s or more before every shot taken under LOAD's paused timer
(GD:PD-74). PS-24: each .expect's files and pairs, save_load's rules on a new save; filereq_load's files follow
from S6.SFI against S3.SFI; no variant has an .except. PS-25: the driver converts each with its shots in order.

[DR-1.0.1 #249] C8's scenarios (TA-1.0.1.8 §4.9, §8, AD-20; CP_249 §4, rows PS-5, PS-26-PS-33). PS-5: the
port-side scenarios gain the variants combat_snapshot and crew_screens. PS-26: ship_combat.except holds main,
sf3_main and the four list functions; Table D's three run from SJ_decomp's files, and only ship_combat has an
.except. PS-27: that list follows from the traced ship_combat. PS-28: combat_snapshot's header: S3 copied as
P705, OPCREW.CRW from S3.PTY, 480 field lines and the collect with P706 and TEMP. PS-29: the fixture equals
at_otc's snapshot but for the seven string tails, and each file's last field line counts. PS-30: crew_screens'
header and its log line, S5's and S6's own. PS-31: both key lists exactly, no keypad key (CP_197 §6 R-3), LOAD's
wait, the ends. PS-32: the .expect files' files, pairs and rules. PS-33: the driver converts both with their shots.

[DR-1.0.1 #251] The C8 oracle sweep (TA-1.0.1.8 §8 as amended by #251; CP_251 §4, rows PS-5, PS-30, PS-34-PS-38).
PS-5: the port-side scenarios gain the sweep's five variants. PS-30: crew_screens runs the original without a
printer port. PS-34: each variant's header: its save, fixtures and collect; the two snapshot variants are
combat_snapshot's fixture renamed with their own values. PS-35: the fixtures' premises in the original's own
files: at_otc's snapshot but for the tails and the changed values; S3's hull and planks for repair_cargo; the
mage one pool share short of level 6 for travel_mage. PS-36: the inputs exactly; arrows only in travel_helm's bow
view (CP_197 §6 R-3); travel_mage is travel_levels with one more box. PS-37: the .expect files' files, pairs and
rules. PS-38: the driver converts each with its shots in order. Classify cycle 1 (CP_251 §7): the three saves made
in a fight's view allow enemy_sprite_top (GD:PD-75, F-2; PS-32, PS-37), and repair_cargo ends inside the SHIP
menu with no save, before the travel view counts the repairs' days (F-3; PS-34, PS-36-PS-38).

[DR-1.0.1 #285] C9's scenarios (TA-1.0.1.9 §4.12, §8, AD-11; CP_285 §4, rows PS-5, PS-39-PS-47). PS-5: the
port-side scenarios gain p704_stock and the variants port_town, port_yard and port_tavern. PS-39: port_shopping.except
holds main, sf3_main and the four list functions; port_shopping and four p704 scenarios run from SJ_decomp's files,
and no p704 scenario or variant has an .except. PS-40: that list follows from the traced port_shopping, and
list_name_strip_count, C9's own, stays compared. PS-41: p704_stock.txt is SJ_decomp's byte for byte, so its
recording's script_sha256 still matches (CP_285 D-3). PS-42: p704_stock.expect is SJ_decomp's with GD:PD-46's line.
PS-43: the variants' headers and fixtures. PS-44: the fixtures' premises in the sandbox. PS-45: the inputs exactly,
the ESCs, no keypad key (CP_197 §6 R-3), the ends. PS-46: the .expect files' files, pairs and rules (GD:PD-44,
GD:PD-46). PS-47: the driver converts each variant with its shots in order.

[DR-1.0.1 #287] The C9 oracle sweep (TA-1.0.1.9 §8 and AD-11 as amended by #287; CP_287 §4, rows PS-5, PS-39,
PS-43-PS-49). PS-5: the port-side scenarios gain SJ_decomp's p704_buy and p704_restock (byte copies) and the sweep's
variant port_refit. PS-39: p704_caplog and p704_travel alone still run from SJ_decomp's files. PS-43-PS-47 take
port_refit among C9_VARIANTS, with its own premises (PS-44) and GD:PD-46's and GD:PD-48's rules (PS-46). PS-48: the
two copies are SJ_decomp's bytes, so their recordings in traces/p704 still match. PS-49: p704_buy.expect is
SJ_decomp's but its run line and its two pairs against ../p704_restock, which p704_restock.expect checks from the
restock's run, after p704_buy's in --suite's order, at the folder the suite writes (CP_285 R-3).
[DR-1.0.1 #287] Classify (CP_287 §7 F-1-F-3). PS-5, PS-39, PS-50: port_shopping gains a port-side copy, SJ_decomp's
with p704_buy's navigator line, because the original's --fast recording at S3's level 5 missed TORIL (R-1).
PS-46: port_yard.expect takes GD:PD-49's slot template and gunners and the job line's catalogue fields.

[DR-1.0.1 #323] C10's scenarios (TA-1.0.1.10 §4.12, §8, AD-14; CP_323 §4, rows PS-5, PS-51-PS-55). PS-5: the port-side
scenarios gain boarding and dungeon. PS-51: boarding.except and dungeon.except hold main, otc_main, gui_deinit and C2's
five list functions in the traced OTC run's order, each once. PS-52: that list follows from the traced runs (OTC's game
layer lists main, gui_deinit and the five, SF3's main and four; neither otc_main nor sf3_main). PS-53: the port-side
.txt files are SJ_decomp's with the five-glob `collect` header (TTEMP.CRW for GD:PD-2's pair) and no step changed.
PS-54: the .expect files: the port's four changed files, the four pairs (the original's TTEMP.CRW against the port's
OPCREW.CRW) and GD:PD-6's two `change` rules on the PIMs. PS-55: the driver converts both with their start lines and
shots, no OTC start-up wait, and the port-side copies hide SJ_decomp's in the suite.

[DR-1.0.1 #325] The C10 oracle sweep's variants (TA-1.0.1.10 §8 and AD-14 as amended by #325; CP_325 §4, rows PS-5,
PS-56-PS-60). PS-5: the port-side scenarios gain otc_panels, otc_round, otc_items and boarding_paced. PS-56: the
first three's headers are boarding's without the collect, otc_items' fields the item fixtures alone, and none has
an .expect or an .except. PS-57: what otc_items' fixtures count on: each slot the first unused of its officer's
block, the four items the only usable ones and none lightning or frost (GD:PD-90, GD:PD-91). PS-58: the inputs: no
keypad key but the fight loop's arrows, in otc_panels alone and never inside a chooser; every END waits at least
3 s. PS-59: the driver converts each with its shots in order. PS-60: boarding_paced is boarding's file with the
variants' waits after each END and without the C11 shot, its .expect boarding's rule for rule, and it converts.

[DR-1.0.1 #348] C11's scenarios' files (TA-1.0.1.11 §4.8, §8, AD-5, AD-15; CP_348 §4, rows PS-5, PS-26, PS-51-PS-54,
PS-60-PS-65). PS-5: the port-side scenarios gain ending_hull, grapple_loot and loot_snapshot. PS-26: grapple_loot
has a port-side .txt (C11's), still no .except. PS-51-PS-54: boarding and dungeon run to their ends in SF3: the
collect gains DEFAULT.CRW, DEFAULT.PTY and TEMP.*, the .except files sf3_main, the .expect files the deleted TEMP.*
and board_result_apply's two files with GD:PD-3's fields allowed. PS-60: boarding_paced keeps boarding's last shot,
back_in_sf3. PS-61: loot_snapshot is combat_snapshot's header and start, one GRAPPLE, then SJ_decomp's grapple_loot
from its exec of OTC. PS-62: its .expect: the six changed files and 18 pairs over the three collects. PS-63:
ending_hull's header and schedule. PS-64: grapple_loot's port-side file is SJ_decomp's without the eight shots and two
collect-nows after the grapple. PS-65: loot_snapshot converts with its nine shots and two collects.

[DR-1.0.1 #350] The C11 oracle sweep's variants (TA-1.0.1.11 §8 and AD-15 as amended by #350; CP_350 §4, rows PS-5,
PS-63, PS-66-PS-70). PS-5: the port-side scenarios gain loot_taken, board_withdraw, ending_finale and ending_crew.
PS-63: ending_hull skips SJ's opening with captain's three Spaces. PS-66: each variant's header is loot_snapshot's or
boarding's but its own fixtures. PS-67: what the fixtures count on in SJ_decomp's sandbox: the one enemy is the
player's to move, our level sum is above 20 times his, the wounded are below S3's hit points, the copied hold has
three records. PS-68: the inputs: no keypad key, no P at SJ's title, the loot's answers, the save. PS-69: the .expect
files' pairs and rules. PS-70: each converts with its start line and its shots in order. At classify (CP_350 §7):
PS-61 and PS-68 gain the four Z keys before the loot's first answer, PS-69 loot_taken's crew AC and taken cargo.

[DR-1.0.1 #380] The C12 oracle sweep's variant (TA-1.0.1.12 §8 as amended by #380; CP_380 §4, rows PS-5,
PS-71-PS-74). PS-5: the port-side scenarios gain board_won. PS-71: its header is boarding's with board_withdraw's
clock and its own fixtures, listed exactly. PS-72: what the fixtures count on in SJ_decomp's sandbox: TESTER, figure
0, alive; the enemy's CREW 0 the player's to move, living, and no undead before the fixture; the dead below -15. At
classify (CP_380 §7 F-1): PS-71 and PS-72 gain our CREW 0 asleep, the first member of figure 10 on (24, 6). PS-73:
the inputs: ten E's 4 s apart from 8 s, then the walk's until, its two shots and the quit. PS-74: it converts with
its start line and its shots in order, and is the suite's file; no .expect, no .except.

SJ_decomp (its tools, scenarios, sandbox and traced run) is read only, with bytecode writing off; without
it a case skips with a message.
"""
from __future__ import annotations

import fnmatch
import importlib.util
import json
import pathlib
import struct
import sys
import tempfile
import unittest

REPO = pathlib.Path(__file__).resolve().parents[2]
SJD = REPO.parent / "SJ_decomp"
PORT_SCENARIOS = REPO / "tools" / "scenarios"
ORIG_CAPTAIN = SJD / "tools" / "scenarios" / "captain.txt"
TRACED_CAPTAIN = SJD / "traces" / "p701" / "captain" / "meta.json"
SANDBOX = SJD / "work" / "game" / "SPELLJAM"

COLLECT = ["DEFAULT.*", "CREW.PIM", "PORT*.ROL", "CAPLOG.*"]
AD12_NAMES = ["main", "sj_main", "gui_deinit", "list_init", "list_insert", "list_is_last", "list_find_name",
              "list_remove"]
B1_NAMES = ["title_credits", "title_menu_close", "decomp_buffer_free"]
# header fields that hold no step and may differ between the two files: where each lies and its hash
NOT_COMPARED = ("steps", "collect", "path", "sha256")


def _tools():
    """SJ_decomp's dosbox_trace and savediff, or None without them (bytecode writing off)."""
    tools = SJD / "tools"
    if not (tools / "dosbox_trace.py").is_file():
        return None
    sys.dont_write_bytecode = True
    if str(tools) not in sys.path:
        sys.path.insert(0, str(tools))
    import dosbox_trace  # noqa: PLC0415 - SJ_decomp's tools are found at run time
    import savediff  # noqa: PLC0415
    return dosbox_trace, savediff


def scenario_problems(port: dict, orig: dict, collect: list[str] = COLLECT) -> list[str]:
    """What breaks AD-12's "SJ_decomp's captain with a collect header, no step changed"; [#195] collect: the
    header's globs (save_load's five)."""
    problems = []
    if port["steps"] != orig["steps"]:
        n = next((i for i, (a, b) in enumerate(zip(port["steps"], orig["steps"])) if a != b),
                 min(len(port["steps"]), len(orig["steps"])))
        problems.append(f"steps differ at step {n + 1}")
    for key in sorted(set(port) | set(orig)):
        if key not in NOT_COMPARED and port.get(key) != orig.get(key):
            problems.append(f"header {key} differs")
    if port.get("collect") != collect:
        problems.append(f"collect is {port.get('collect')!r}, not {collect!r}")
    return problems


def except_names(path: pathlib.Path) -> list[str]:
    """The names of an --except file as port_scenario.read_except reads them, in file order."""
    lines = path.read_text(encoding="utf-8").splitlines()
    return [s for s in (line.strip() for line in lines) if s and not s.startswith("#")]


def except_problems(path: pathlib.Path, want: list[str]) -> list[str]:
    names = except_names(path)
    problems = [f"{n} twice" for n in sorted({n for n in names if names.count(n) > 1})]
    problems += [f"{n} missing" for n in want if n not in names]
    problems += [f"{n} not AD-12's" for n in names if n not in want]
    return problems


class Ps1Scenario(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not ORIG_CAPTAIN.is_file():
            self.skipTest(f"SJ_decomp's tools or {ORIG_CAPTAIN} not found")
        self.dt = tools[0]
        self.orig = self.dt.load_scenario(str(ORIG_CAPTAIN))

    def load_copy(self, edit) -> dict:
        text = (PORT_SCENARIOS / "captain.txt").read_text(encoding="utf-8")
        changed = edit(text)
        self.assertNotEqual(text, changed)
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp, "captain.txt")
            path.write_text(changed, encoding="utf-8")
            return self.dt.load_scenario(str(path))

    def test_ps1_same_steps_and_header(self):
        port = self.dt.load_scenario(str(PORT_SCENARIOS / "captain.txt"))
        self.assertEqual(41, len(port["steps"]))
        self.assertEqual(len(self.orig["steps"]), len(port["steps"]))
        self.assertEqual([], scenario_problems(port, self.orig))
        self.assertEqual([], self.orig["collect"])

    def test_ps1_a_changed_step_is_flagged(self):
        port = self.load_copy(lambda t: t.replace("run 8s\n", "run 7s\n", 1))
        self.assertEqual(["steps differ at step 37"], scenario_problems(port, self.orig))

    def test_ps1_the_last_step_changed_is_flagged(self):
        port = self.load_copy(lambda t: t.replace("exit 20s", "exit 21s"))
        self.assertEqual(["steps differ at step 41"], scenario_problems(port, self.orig))

    def test_ps1_an_extra_glob_is_flagged(self):
        port = self.load_copy(lambda t: t.replace("CAPLOG.*", "CAPLOG.* OP.CRG"))
        problems = scenario_problems(port, self.orig)
        self.assertEqual(1, len(problems))
        self.assertTrue(problems[0].startswith("collect is"))


class Ps2Except(unittest.TestCase):
    def test_ps2_intro(self):
        path = PORT_SCENARIOS / "intro.except"
        self.assertEqual(AD12_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, AD12_NAMES))

    def test_ps2_captain(self):
        path = PORT_SCENARIOS / "captain.except"
        self.assertEqual(AD12_NAMES + B1_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, AD12_NAMES + B1_NAMES))

    def test_ps2_a_missing_last_name_is_flagged(self):
        text = (PORT_SCENARIOS / "intro.except").read_text(encoding="utf-8")
        self.assertIn("list_remove\n", text)
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp, "intro.except")
            path.write_text(text.replace("list_remove\n", ""), encoding="utf-8")
            self.assertEqual(["list_remove missing"], except_problems(path, AD12_NAMES))

    def test_ps2_a_duplicate_or_stray_name_is_flagged(self):
        text = (PORT_SCENARIOS / "intro.except").read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp, "intro.except")
            path.write_text(text + "main\ntitle_credits\n", encoding="utf-8")
            self.assertEqual(["main twice", "title_credits not AD-12's"], except_problems(path, AD12_NAMES))


class Ps3Expect(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not TRACED_CAPTAIN.is_file() or not SANDBOX.is_dir():
            self.skipTest(f"SJ_decomp's tools, {TRACED_CAPTAIN} or {SANDBOX} not found")
        self.sd = tools[1]

    def test_ps3_files_and_pairs(self):
        spec = self.sd.load_spec(str(PORT_SCENARIOS / "captain.expect"))
        changes = json.loads(TRACED_CAPTAIN.read_text(encoding="utf-8"))["sandbox"]["changes"]
        self.assertEqual(4, len(changes))
        self.assertIsNone(spec["run"])
        self.assertEqual([c["path"] for c in changes], spec["files"])
        deleted = {c["path"] for c in changes if c["kind"] == "deleted"}
        collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                           if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT))
        left = [n for n in collected if n not in deleted]
        self.assertEqual(11, len(left))
        self.assertEqual("PORT70.ROL", left[-1])
        self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in left],
                         [(p["a"], p["b"]) for p in spec["pairs"]])
        self.assertEqual([[]] * 11, [p["rules"] for p in spec["pairs"]])


class Ps4Convert(unittest.TestCase):
    def setUp(self):
        if _tools() is None or not ORIG_CAPTAIN.is_file():
            self.skipTest(f"SJ_decomp's tools or {ORIG_CAPTAIN} not found")
        spec = importlib.util.spec_from_file_location("port_scenario_ps4", REPO / "tools" / "port_scenario.py")
        self.ps = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = self.ps  # dataclasses look their module up there
        self.addCleanup(sys.modules.pop, spec.name, None)
        spec.loader.exec_module(self.ps)

    def test_ps4_same_schedule(self):
        port = self.ps.convert(self.ps.load_scenario(PORT_SCENARIOS / "captain.txt"), None)
        orig = self.ps.convert(self.ps.load_scenario(ORIG_CAPTAIN), None)
        self.assertTrue(port.lines())
        self.assertEqual(orig.lines(), port.lines())
        self.assertEqual(orig.end, port.end)
        self.assertEqual(orig.end_kind, port.end_kind)
        self.assertEqual(10, len(port.shot_names()))
        self.assertEqual(orig.shot_names(), port.shot_names())
        a, b = port.text().splitlines(), orig.text().splitlines()
        self.assertEqual(a[1:], b[1:])
        self.assertNotEqual(a[0], b[0])  # the sha256 comment alone


# -- [DR-1.0.1 #116] the C4 oracle sweep's captain variants (CP_116 §2, §4 PS-5-PS-8) ---------------------------
DEFAULT_CLOCK = ("08:00:00", "06-01-1993")
CAPTAIN_FILES = ["CAPLOG.LOG", "DEFAULT.CRW", "DEFAULT.NAM", "DEFAULT.PTY"]
WITH_PIM = ["CAPLOG.LOG", "DEFAULT.CRW", "DEFAULT.NAM", "DEFAULT.PIM", "DEFAULT.PTY"]
SHEET_TAIL = ["story", "title_again"]
# name: clock; the single keys from the class screen to the name screen (class, alignment, race, sex, with the
# refused ones first); the typed name; the .expect's `files`; the shots in order
VARIANTS = {
    "captain_seed": (("21:13:07", "01-17-1994"), ["f", "1", "h", "m"], "tracer", CAPTAIN_FILES,
                     ["title_menu", "warning", "class", "alignment", "race", "sex", "name", "sheet"] + SHEET_TAIL),
    "captain_mage": (("06:45:30", "03-01-1996"), ["m", "9", "g", "e", "f"], "tracer", WITH_PIM,
                     ["title_menu", "warning", "class", "alignment", "race", "race_gnome", "sex", "name", "sheet",
                      "sheet_reroll", "cast", "cast_disabled", "study", "study_row1", "study_max", "study_sub",
                      "cast_memorized", "sheet_after_spells", "items", "drop_ask", "dropped", "drop_ask_again",
                      "drop_refused", "sheet_after_items", "title_again"]),
    "captain_cleric": (("12:00:00", "10-30-1994"), ["c", "5", "4", "g", "m"], "tracer", WITH_PIM,
                       ["title_menu", "warning", "class", "alignment", "alignment_tn", "race", "sex", "name", "sheet",
                        "cast", "study", "study_added", "study_sub", "study_row30", "study_too_high",
                        "cast_memorized", "sheet_after_spells", "items", "sheet_after_items"] + SHEET_TAIL),
    "captain_paladin": (("17:30:00", "04-03-1994"), ["p", "e", "h", "f"], "tracer", WITH_PIM,
                        ["title_menu", "credits_cybtext", "credits_ssitext", "title_after_credits", "warning",
                         "class", "race", "race_elf", "sex", "name", "sheet", "sheet_spells_disabled"] + SHEET_TAIL),
    "captain_ranger": (("09:15:00", "07-04-1995"), ["r", "9", "3", "d", "f", "m"], "tracer", WITH_PIM,
                       ["title_menu", "warning", "class", "alignment", "alignment_ce", "race", "race_dwarf", "sex",
                        "name", "sheet"] + SHEET_TAIL),
    "captain_thief": (("03:03:03", "03-15-2000"), ["t", "1", "5", "a", "f"], "ann bonny 2", WITH_PIM,
                      ["title_menu", "warning", "class", "alignment", "alignment_lg", "race", "sex", "name",
                       "sheet"] + SHEET_TAIL),
    "captain_dwarf": (("14:22:11", "02-29-1996"), ["f", "8", "d", "m"], "tracer", WITH_PIM,
                      ["title_menu", "warning", "class", "alignment", "race", "sex", "name", "sheet"] + SHEET_TAIL),
}
# captain's steps through the title menu's shot, and from the sheet's OK to the end (PS-6); a variant's ESC
# comes 5 s after the story's Enter, inside the title's next credits deadline (CP_116 D-4)
HEAD, TAIL = 8, 9
CAPTAIN_WAIT, VARIANT_WAIT = ("run", ["8s"]), ("run", ["5s"])
# [#116 classify] variants without captain's `shot story`: captain_mage's first recording caught the original
# mid-present of a scroller step (CP_116 §7 F-2), and --fast repeats it for the same script
NO_STORY_SHOT = ("captain_mage",)
# [DR-1.0.1 #119] captain_paladin's idle at the title between captain's head and its `mark create captain`
# (CP_119 §2.2, TA-1.0.1.4 §8): title_after_credits 10 s after credits_ssitext, one title-sphere loop past the
# credits' redraw
PALADIN_IDLE = [("mark", ["idle", "at", "the", "title", "until", "the", "credits"]), ("run", ["11s"]),
                ("shot", ["credits_cybtext"]), ("run", ["7s"]), ("shot", ["credits_ssitext"]), ("run", ["10s"]),
                ("shot", ["title_after_credits"])]


def variant_tail(captain_steps: list, name: str = "") -> list:
    """captain's last TAIL steps with the variants' wait before `title_again`, without `shot story` for a
    variant of NO_STORY_SHOT."""
    tail = list(captain_steps[-TAIL:])
    at = tail.index(("shot", ["title_again"])) - 1
    assert tail[at] == CAPTAIN_WAIT
    tail[at] = VARIANT_WAIT
    if name in NO_STORY_SHOT:
        tail.remove(("shot", ["story"]))
    return tail
# header fields that may differ between a variant and captain: its clock, its description and where it lies
VARIANT_NOT_COMPARED = ("name", "steps", "clock", "description", "path", "sha256")


def class_to_name_keys(steps: list) -> list[str]:
    """The single keys pressed from the `class` shot up to the `name` shot, in order."""
    names = [args[0] for op, args in steps if op == "shot"]
    start = steps.index(("shot", ["class"]))
    end = steps.index(("shot", ["name"]))
    assert names.index("class") < names.index("name")
    return [k for op, args in steps[start:end] if op == "key" for k in args]


def p_problems(steps: list) -> list[str]:
    """Copy protection (dosbox_trace's rule: never P at the title menu): a `key` step holding p must be the
    one key right after the `class` shot."""
    problems = []
    for i, (op, args) in enumerate(steps):
        if op == "key" and "p" in args and (args != ["p"] or i == 0 or steps[i - 1] != ("shot", ["class"])):
            problems.append(f"step {i + 1}: key {' '.join(args)}")
    return problems


class Ps5Header(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt = tools[0]
        self.captain = self.dt.load_scenario(str(PORT_SCENARIOS / "captain.txt"))

    def test_ps5_the_port_side_scenarios(self):
        # [#170] with C6's sweep's six (C6_SCENARIOS, below); [DR-1.0.1 #195] and C7's save_load; [DR-1.0.1 #197]
        # and C7's sweep's three variants (C7_VARIANTS, below); [DR-1.0.1 #249] and C8's two (C8_VARIANTS, below);
        # [DR-1.0.1 #251] and C8's sweep's five (C8_SWEEP_VARIANTS, below); [DR-1.0.1 #285] and C9's p704_stock
        # (SJ_decomp's copy, CP_285 D-3) and three variants (C9_VARIANTS, below); [DR-1.0.1 #287] and SJ_decomp's
        # p704_buy and p704_restock (copies, CP_287 D-2) and the sweep's port_refit (in C9_VARIANTS); [DR-1.0.1 #287]
        # classify: and port_shopping with p704_buy's navigator (CP_287 R-1, §7 F-1); [DR-1.0.1 #323] and C10's
        # boarding and dungeon with their collect header (C10_SCENARIOS, below; CP_323 D-7); [DR-1.0.1 #325] and
        # C10's sweep's three variants (C10_VARIANTS, below; CP_325 D-4) and boarding_paced (C10_PACED; CP_325 D-1);
        # [DR-1.0.1 #348] and C11's ending_hull, grapple_loot and loot_snapshot (C11_SCENARIOS, below; CP_348 D-6-D-9)
        # [DR-1.0.1 #350] and C11's sweep's four (C11_VARIANTS, below; CP_350 D-4-D-7)
        # [DR-1.0.1 #380] and C12's sweep's one (C12_VARIANTS, below; CP_380 D-1-D-5)
        self.assertEqual(sorted(["captain"] + list(VARIANTS) + list(C6_SCENARIOS) + ["save_load"]
                                + list(C7_VARIANTS) + list(C8_VARIANTS) + list(C8_SWEEP_VARIANTS)
                                + ["p704_stock"] + list(C9_VARIANTS) + list(P704_PORT_COPIES) + ["port_shopping"]
                                + list(C10_SCENARIOS) + list(C10_VARIANTS) + [C10_PACED] + list(C11_SCENARIOS)
                                + list(C11_VARIANTS) + list(C12_VARIANTS)),
                         sorted(p.stem for p in PORT_SCENARIOS.glob("*.txt")))

    def test_ps5_each_header_is_captains_but_its_clock(self):
        clocks = []
        for name, (clock, *_rest) in VARIANTS.items():
            with self.subTest(name):
                sc = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))
                self.assertEqual(name, sc["name"])
                self.assertEqual(clock, sc["clock"])
                self.assertEqual(COLLECT, sc["collect"])
                for key in sorted(set(sc) | set(self.captain)):
                    if key not in VARIANT_NOT_COMPARED:
                        self.assertEqual(self.captain.get(key), sc.get(key), key)
                clocks.append(sc["clock"])
        self.assertEqual(len(clocks), len(set(clocks)))
        self.assertNotIn(DEFAULT_CLOCK, clocks)
        self.assertEqual(DEFAULT_CLOCK, self.captain["clock"])


class Ps6Steps(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not ORIG_CAPTAIN.is_file():
            self.skipTest(f"SJ_decomp's tools or {ORIG_CAPTAIN} not found")
        self.dt = tools[0]
        self.captain = self.dt.load_scenario(str(PORT_SCENARIOS / "captain.txt"))["steps"]

    def steps(self, name: str) -> list:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))["steps"]

    def test_ps6_captains_head_and_tail(self):
        self.assertEqual(("shot", ["title_menu"]), self.captain[HEAD - 1])
        self.assertEqual(("key", ["o"]), self.captain[-TAIL])
        tail = variant_tail(self.captain)
        self.assertEqual(1, sum(a != b for a, b in zip(tail, self.captain[-TAIL:])))
        no_story = variant_tail(self.captain, NO_STORY_SHOT[0])
        self.assertEqual(TAIL - 1, len(no_story))
        self.assertEqual([s for s in tail if s != ("shot", ["story"])], no_story)
        for name in VARIANTS:
            with self.subTest(name):
                steps = self.steps(name)
                self.assertEqual(self.captain[:HEAD], steps[:HEAD])
                expected = variant_tail(self.captain, name)
                self.assertEqual(expected, steps[-len(expected):])
                if name in NO_STORY_SHOT:
                    self.assertNotIn(("shot", ["story"]), steps)

    # [DR-1.0.1 #119] the paladin idles through the credits, then rejoins captain's steps (CP_119 §2.3 S1)
    def test_ps6_paladin_idles_through_the_credits(self):
        steps = self.steps("captain_paladin")
        self.assertEqual(PALADIN_IDLE, steps[HEAD:HEAD + len(PALADIN_IDLE)])
        self.assertEqual(self.captain[HEAD], steps[HEAD + len(PALADIN_IDLE)])

    def test_ps6_class_to_name_keys_and_the_name(self):
        self.assertEqual(["f", "1", "h", "m"], class_to_name_keys(self.captain))
        for name, (_clock, keys, typed, *_rest) in VARIANTS.items():
            with self.subTest(name):
                steps = self.steps(name)
                self.assertEqual(keys, class_to_name_keys(steps))
                at = steps.index(("shot", ["name"]))
                self.assertEqual([("ctrl", ["x"]), ("type", [typed]), ("key", ["enter"])], steps[at + 1:at + 4])

    def test_ps6_p_only_on_the_class_screen(self):
        self.assertEqual([], p_problems(self.captain))
        for name in VARIANTS:
            with self.subTest(name):
                self.assertEqual([], p_problems(self.steps(name)))
        flagged = list(self.captain)
        flagged[HEAD + 1] = ("key", ["p"])  # at the title menu, in place of key c
        self.assertEqual([f"step {HEAD + 2}: key p"], p_problems(flagged))
        self.assertEqual(["step 2: key space p"], p_problems([("run", ["3s"]), ("key", ["space", "p"])]))

    def test_ps6_seed_is_sj_decomps_captain_but_the_last_wait(self):
        orig = self.dt.load_scenario(str(ORIG_CAPTAIN))["steps"]
        self.assertEqual(orig[:-TAIL] + variant_tail(orig), self.steps("captain_seed"))


class Ps7Expect(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.sd = tools[1]

    def test_ps7_files_and_pairs(self):
        captain = self.sd.load_spec(str(PORT_SCENARIOS / "captain.expect"))
        self.assertEqual(CAPTAIN_FILES, captain["files"])
        for name, (_clock, _keys, _typed, files, _shots) in VARIANTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                self.assertEqual([(p["a"], p["b"]) for p in captain["pairs"]],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                self.assertEqual([[]] * 11, [p["rules"] for p in spec["pairs"]])

    def test_ps7_no_variant_has_an_except_file(self):
        # no traced original run exists for a variant, so the driver's functions comparison is unavailable
        for name in VARIANTS:
            with self.subTest(name):
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())


class Ps8Convert(unittest.TestCase):
    def setUp(self):
        if _tools() is None:
            self.skipTest("SJ_decomp's tools not found")
        spec = importlib.util.spec_from_file_location("port_scenario_ps8", REPO / "tools" / "port_scenario.py")
        self.ps = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = self.ps  # dataclasses look their module up there
        self.addCleanup(sys.modules.pop, spec.name, None)
        spec.loader.exec_module(self.ps)

    def test_ps8_each_variant_converts_with_its_shots(self):
        for name, (clock, _keys, _typed, _files, shots) in VARIANTS.items():
            with self.subTest(name):
                script = self.ps.convert(self.ps.load_scenario(PORT_SCENARIOS / f"{name}.txt"), None)
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("exit", script.end_kind)
                self.assertEqual("start SJ", script.start)
                self.assertEqual(f"clock {clock[0]} {clock[1]}", script.clock)
                self.assertEqual([], script.switches)
                self.assertIsNone(script.cut)


# -- [DR-1.0.1 #168] C6's scenarios (TA-1.0.1.6 §4.9; CP_168 §2 D-1-D-3, D-7, §4 PS-9-PS-13) ---------------
ORIG_SCENARIOS = SJD / "tools" / "scenarios"
TRACED_PLAY = SJD / "traces" / "p701" / "play"
RECORDED_CP_ESC = SJD / "traces" / "p707" / "cp_esc"
TRAVEL_NAMES = ["main", "sf3_main", "list_init", "list_insert", "list_is_last", "list_find_name", "list_remove"]
PLAY_FIXED = TRAVEL_NAMES + ["sj_main", "gui_deinit", "copy_protection_check"]
PLAY_DERIVED = ["xor_decode_record", "str_trim_right", "gui_input_box", "gui_button_create", "text_draw",
                "gui_input_draw", "gui_input_edit", "gui_input_handle"]
PLAY_AMENDED = ["gui_controls_free"]  # §4.9 as amended by #168 (CP_168 Q-1 (A), GD:PD-8)
PLAY_NAMES = PLAY_FIXED + PLAY_DERIVED + PLAY_AMENDED
# The port's PLAY GAME run of SJ (cp_esc's run 0, which app.sjport_reaches_sf3_main also runs: 54 functions
# at c5cefbe, tmp/plan168/cp_esc/functions.tsv) lists these three of the traced play's rows after
# copy_protection_check (CP_168 P-4); the rule leaves them in the comparison.
PORT_SJ_AFTER_CPC = {"gui_controls_free", "title_menu_close", "decomp_buffer_free"}


def _load_driver(test: unittest.TestCase, name: str):
    """tools/port_scenario.py as a fresh module (PS-8's way), removed again at the test's end."""
    spec = importlib.util.spec_from_file_location(name, REPO / "tools" / "port_scenario.py")
    ps = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = ps  # dataclasses look their module up there
    test.addCleanup(sys.modules.pop, spec.name, None)
    spec.loader.exec_module(ps)
    return ps


def game_rows(rows: list[dict], layers: dict) -> list[dict]:
    """trace_map rows of the game layer, in the order of first execution."""
    return [r for r in sorted(rows, key=lambda r: int(r["first"])) if layers.get((r["exe"], r["key"])) == "game"]


def cpc_window(game: list[dict]) -> tuple[list[str], dict]:
    """TA §4.9's window: SJ's game-layer names first executed after copy_protection_check's first execution
    and before the exec (the first row of another program), with that next row."""
    at = next(i for i, r in enumerate(game) if r["exe"] == "SJ" and r["name"] == "copy_protection_check")
    window = []
    for r in game[at + 1:]:
        if r["exe"] != "SJ":
            return window, r
        window.append(r["name"])
    raise AssertionError("no row after the exec")


class Ps9To12Except(unittest.TestCase):
    def test_ps9_travel(self):
        path = PORT_SCENARIOS / "travel.except"
        self.assertEqual(TRAVEL_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, TRAVEL_NAMES))

    def test_ps10_play(self):
        path = PORT_SCENARIOS / "play.except"
        self.assertEqual(19, len(PLAY_NAMES))
        self.assertEqual(PLAY_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, PLAY_NAMES))

    def _copy(self, edit) -> pathlib.Path:
        text = (PORT_SCENARIOS / "play.except").read_text(encoding="utf-8")
        changed = edit(text)
        self.assertNotEqual(text, changed)
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        path = pathlib.Path(tmp.name, "play.except")
        path.write_text(changed, encoding="utf-8")
        return path

    def test_ps10_a_missing_derived_or_last_name_is_flagged(self):
        path = self._copy(lambda t: t.replace("gui_input_handle\n", ""))
        self.assertEqual(["gui_input_handle missing"], except_problems(path, PLAY_NAMES))
        path = self._copy(lambda t: t.replace("gui_controls_free\n", ""))
        self.assertEqual(["gui_controls_free missing"], except_problems(path, PLAY_NAMES))

    def test_ps10_a_duplicate_or_stray_name_is_flagged(self):
        # title_menu_close: the port's own row after copy_protection_check, which stays compared
        path = self._copy(lambda t: t + "title_menu_close\nmain\n")
        self.assertEqual(["main twice", "title_menu_close not AD-12's"], except_problems(path, PLAY_NAMES))

    def test_ps12_cp_esc_has_no_except_file(self):
        # no traced run of cp_esc exists, so its functions comparison is unavailable (TA-1.0.1.1 §4.10)
        self.assertTrue((PORT_SCENARIOS / "intro.except").is_file())  # the folder is the right one
        self.assertFalse((PORT_SCENARIOS / "cp_esc.except").exists())


class Ps11Derivation(unittest.TestCase):
    rows: list[dict] | None = None
    layers: dict | None = None

    def setUp(self):
        if _tools() is None or not (TRACED_PLAY / "hits.tsv.gz").is_file():
            self.skipTest(f"SJ_decomp's tools or {TRACED_PLAY} not found")
        if Ps11Derivation.rows is None:  # trace_map.py takes a while: once for the class
            ps = _load_driver(self, "port_scenario_ps11")
            Ps11Derivation.rows = ps.trace_map_functions(TRACED_PLAY)
            Ps11Derivation.layers = ps.load_layers({r["exe"] for r in Ps11Derivation.rows})
        self.game = game_rows(self.rows, self.layers)

    def test_ps11_the_derived_names(self):
        window, _next = cpc_window(self.game)
        self.assertEqual(13, len(window))
        self.assertTrue(PORT_SJ_AFTER_CPC <= set(window))
        derived = [n for n in window if n not in PORT_SJ_AFTER_CPC]
        self.assertEqual(PLAY_DERIVED + ["gui_deinit", "list_find_name"], derived)
        names = except_names(PORT_SCENARIOS / "play.except")
        self.assertEqual([], [n for n in derived if n not in names])
        # the amendment is not the rule's: the port lists gui_controls_free after copy_protection_check
        self.assertIn("gui_controls_free", window)
        self.assertNotIn("gui_controls_free", derived)

    def test_ps11b_the_windows_edges(self):
        sj = [r["name"] for r in self.game if r["exe"] == "SJ"]
        at = sj.index("copy_protection_check")
        window, after = cpc_window(self.game)
        names = except_names(PORT_SCENARIOS / "play.except")
        # lower edge: the row before copy_protection_check / copy_protection_check / the row after it
        self.assertEqual("title_menu_on_button", sj[at - 1])
        self.assertNotIn("title_menu_on_button", names)
        self.assertNotIn("title_menu_on_button", TRAVEL_NAMES)
        self.assertIn("copy_protection_check", PLAY_FIXED)
        self.assertNotIn("copy_protection_check", window)
        self.assertEqual("xor_decode_record", window[0])
        self.assertIn("xor_decode_record", names)
        # upper edge: the last SJ row is the port's (left in), the one before it is not (left out)
        self.assertEqual(sj[-1], window[-1])
        self.assertEqual("decomp_buffer_free", window[-1])
        self.assertNotIn("decomp_buffer_free", names)
        self.assertEqual("list_find_name", window[-2])
        self.assertIn("list_find_name", names)
        # the exec: the next row is SF3's, and SF3's rows are no candidates
        self.assertEqual("SF3", after["exe"])
        sf3 = [r for r in self.game if r["exe"] == "SF3"]
        self.assertTrue(sf3)
        self.assertIs(after, sf3[0])
        self.assertEqual([], [n for n in window if n not in sj])


class Ps13Convert(unittest.TestCase):
    def setUp(self):
        if _tools() is None or not ORIG_SCENARIOS.is_dir():
            self.skipTest(f"SJ_decomp's tools or {ORIG_SCENARIOS} not found")
        self.ps = _load_driver(self, "port_scenario_ps13")

    def convert(self, name: str, orig: pathlib.Path | None = None):
        sc = self.ps.load_scenario(ORIG_SCENARIOS / f"{name}.txt")
        run = self.ps.load_orig(orig, sc) if orig else None
        script = self.ps.convert(sc, run.untils if run else None, self.ps.find_cut(sc))
        self.assertTrue(script.lines())
        return script, run

    def test_ps13_travel(self):
        script, _ = self.convert("travel")
        self.assertEqual("start SF3 3", script.start)
        self.assertTrue(script.provisional)
        self.assertEqual([], script.switches)
        self.assertIsNone(script.cut)
        self.assertEqual(["bow_view", "course_toril", "spelljamming", "orbit", "left_orbit"], script.shot_names())
        self.assertEqual(("quit", 2219), (script.end_kind, script.end))
        self.assertTrue(script.text().endswith("end 2219\n"))

    def test_ps13_play(self):
        script, _ = self.convert("play")
        self.assertEqual("start SJ", script.start)
        self.assertTrue(script.provisional)
        self.assertIsNotNone(script.cut)  # GD:PD-8
        self.assertIn("# GD:PD-8:", script.text())
        self.assertEqual([], script.switches)  # a provisional until-exe never switches
        self.assertEqual(["title_menu", "bow_view"], script.shot_names())
        self.assertEqual(("quit", 3222), (script.end_kind, script.end))

    def test_ps13_cp_esc_on_its_recorded_run(self):
        if not (RECORDED_CP_ESC / "meta.json").is_file():
            self.skipTest(f"{RECORDED_CP_ESC} not found")
        script, run = self.convert("cp_esc", RECORDED_CP_ESC)
        self.assertFalse(script.provisional)
        self.assertIsNotNone(script.cut)
        self.assertEqual([(1, "SF3", 259, True)], script.switches)
        text = script.text().splitlines()
        self.assertIn("sync 1 259", text)
        self.assertEqual("end 331", text[-1])
        self.assertEqual(["title_menu", "bow_view"], script.shot_names())
        self.ps.check_totals(script, run)  # raises SetupError on a mismatch


# -- [DR-1.0.1 #170] the C6 oracle sweep's port-side scenarios (CP_170 §2, §4 PS-14-PS-17) -----------------
S3_START = [("until", ["SF3", "word", "DGROUP:6648", "==", "3", "max", "20s", "step", "0.5s"]),
            ("until", ["SF3", "word", "DGROUP:6648", "==", "0", "max", "40s", "step", "0.5s"])]
# p704_travel's fixtures (SJ_decomp tools/scenarios/p704_travel.txt): TESTER 20 XP short of level 6, the
# navigator's bridge level 10, one sailor at level 3's XP
P704_XP = ("S3.PTY", "records[0].xp", 31980)
P704_NAV = ("S3.PTY", "trailer.position_level[4]", 10)
P704_SAILOR = ("S3.SFI", "fields.crew[0].xp", 4000)
STAGE5_FIELDS = [("S3.GSF", "fields.dgroup.story_stage", 5), ("S3.GSF", "fields.game.pois[0].pos.sys_x", 312),
                 ("S3.GSF", "fields.game.pois[0].pos.sys_y", 10617),
                 ("S3.GSF", "fields.game.pois[0].name", "NEOGI MEETING"),
                 ("S3.GSF", "fields.dgroup.ship_obj.pos.sys_x", 312),
                 ("S3.GSF", "fields.dgroup.ship_obj.pos.sys_y", 10617),
                 ("S3.GSF", "fields.dgroup.ship_obj.pos.cell_y", -1500), ("S3.SFI", "fields.party_items[7].id", 125),
                 P704_NAV]
# name: start mode; save (nam); clock; fixtures; the .expect's `files`; the shots in order
C6_SCENARIOS = {
    "travel": ("3", "S3", DEFAULT_CLOCK, [], [], ["bow_view", "course_toril"]),  # [#205] TRAVEL_DROPPED
    "play": (None, "S3", DEFAULT_CLOCK, [], [], ["title_menu", "bow_view"]),
    "sf3_new": ("0", None, ("19:45:12", "12-24-1994"), [], [],
                ["bow_view", "port_view", "starboard_view", "stern_view", "bow_again", "version"]),
    "travel_scales": ("3", "S3", DEFAULT_CLOCK, [], [],
                      ["bow_view", "nav_menu", "no_destination", "map_inner", "map_outer", "outer_chandos",
                       "map_system", "system_glyth", "map_points", "points_closed", "course_glyth",
                       "destination_glyth"]),
    "travel_levels": ("3", "S3", DEFAULT_CLOCK, [P704_XP, P704_NAV, P704_SAILOR], ["DEFAULT.CRW", "DEFAULT.PTY"],
                      ["bow_view", "course_toril", "spelljamming", "level_crew", "level_captain", "orbit",
                       "air_replenished", "left_orbit"]),
    "travel_stage5": ("3", "S3", DEFAULT_CLOCK, STAGE5_FIELDS, ["DEFAULT.PIM"],
                      ["bow_view", "map_opened", "map_points", "point_selected", "briefing", "briefing_end",
                       "after_briefing", "raid_point"]),  # no mid-turn shot (CP_170 §7 F-7)
}
C6_TABLE_D = ("travel", "play")
C6_VARIANTS = ("sf3_new", "travel_scales", "travel_levels", "travel_stage5")
# [DR-1.0.1 #205] travel's shots after X leaves the map, where the navigator's roll sets the course; the port-side
# travel.txt drops them and keeps every other step of SJ_decomp's (TA-1.0.1.6 §8 as amended, CP_197 §2 D-5)
TRAVEL_DROPPED = ("spelljamming", "orbit", "left_orbit")


def without_shots(sc: dict, names: tuple[str, ...]) -> dict:
    """A copy of a parsed scenario whose steps lack the `shot` steps of these names."""
    return {**sc, "steps": [(op, args) for op, args in sc["steps"] if not (op == "shot" and args[0] in names)]}


class Ps14TableD(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not ORIG_SCENARIOS.is_dir():
            self.skipTest(f"SJ_decomp's tools or {ORIG_SCENARIOS} not found")
        self.dt = tools[0]

    def orig(self, name: str) -> dict:
        """SJ_decomp's scenario as the port-side file must hold it: travel without TRAVEL_DROPPED (#205)."""
        orig = self.dt.load_scenario(str(ORIG_SCENARIOS / f"{name}.txt"))
        return without_shots(orig, TRAVEL_DROPPED) if name == "travel" else orig

    def test_ps14_same_steps_and_header(self):
        for name in C6_TABLE_D:
            with self.subTest(name):
                orig = self.orig(name)
                port = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))
                self.assertTrue(port["steps"])
                self.assertEqual([], orig["collect"])
                self.assertEqual([], scenario_problems(port, orig))

    def test_ps14_travel_drops_only_the_shots_after_the_roll(self):
        # [#205] SJ_decomp's travel has the three shots once each, the port-side file none of them and no other
        full = self.dt.load_scenario(str(ORIG_SCENARIOS / "travel.txt"))
        port = self.dt.load_scenario(str(PORT_SCENARIOS / "travel.txt"))
        orig_shots = [args[0] for op, args in full["steps"] if op == "shot"]
        port_shots = [args[0] for op, args in port["steps"] if op == "shot"]
        self.assertEqual(["bow_view", "course_toril", *TRAVEL_DROPPED], orig_shots)
        self.assertEqual(["bow_view", "course_toril"], port_shots)
        self.assertEqual(len(full["steps"]) - 3, len(port["steps"]))
        self.assertEqual(["steps differ at step 22"], scenario_problems(port, full))  # the first dropped shot
        # the course is set on X: every step after it is SJ_decomp's, the docking until and L among them
        at = port["steps"].index(("key", ["x"]))
        self.assertIn(("until", ["SF3", "DGROUP:8B1A", "!=", "0", "max", "40s", "step", "0.5s"]),
                      port["steps"][at:])
        self.assertIn(("key", ["l"]), port["steps"][at:])

    def test_ps14_a_changed_last_step_or_header_is_flagged(self):
        orig = self.orig("travel")
        text = (PORT_SCENARIOS / "travel.txt").read_text(encoding="utf-8")
        self.assertTrue(text.endswith("quit\n"))
        self.assertEqual(1, text.count("key l\nrun 4s\n"))
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp, "travel.txt")
            path.write_text(text.replace("key l\nrun 4s\n", "key l\nrun 5s\n"), encoding="utf-8")
            n = len(orig["steps"])
            self.assertEqual([f"steps differ at step {n - 1}"],
                             scenario_problems(self.dt.load_scenario(str(path)), orig))
            path.write_text(text.replace("nam S3\n", "nam S4\n"), encoding="utf-8")
            self.assertEqual(["header nam differs"], scenario_problems(self.dt.load_scenario(str(path)), orig))

    def test_ps14_the_same_schedule_as_sj_decomps(self):
        ps = _load_driver(self, "port_scenario_ps14")
        for name in C6_TABLE_D:
            with self.subTest(name):
                port_sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                orig_sc = ps.load_scenario(ORIG_SCENARIOS / f"{name}.txt")
                port = ps.convert(port_sc, None, ps.find_cut(port_sc))
                orig = ps.convert(orig_sc, None, ps.find_cut(orig_sc))
                # [#205] a shot takes no time, so travel's schedule is SJ_decomp's without the dropped shots' lines
                dropped = {f" shot {n}" for n in TRAVEL_DROPPED} if name == "travel" else set()

                def kept(lines: list[str]) -> list[str]:
                    return [s for s in lines if not any(s.endswith(d) for d in dropped)]  # noqa: B023

                self.assertTrue(port.lines())
                self.assertEqual(len(orig.lines()) - len(dropped), len(port.lines()))
                self.assertEqual(kept(orig.lines()), port.lines())
                self.assertEqual((orig.end, orig.end_kind, orig.cut), (port.end, port.end_kind, port.cut))
                self.assertEqual(kept(port.text().splitlines()[1:]), kept(orig.text().splitlines()[1:]))


class Ps15Variants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt = tools[0]

    def test_ps15_headers(self):
        clocks = []
        for name in C6_VARIANTS:
            mode, nam, clock, fields, _files, _shots = C6_SCENARIOS[name]
            with self.subTest(name):
                sc = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))
                self.assertEqual((name, "SF3", f"6384548 {mode}", nam, clock),
                                 (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
                self.assertEqual(fields, sc["fields"])
                self.assertEqual(COLLECT, sc["collect"])
                self.assertIsNone(sc["copyprot"])
                self.assertEqual([], sc["copies"])
                if nam == "S3":
                    self.assertEqual(S3_START, sc["steps"][:2])
                else:
                    self.assertNotIn("until", [op for op, _ in sc["steps"]])
                clocks.append(sc["clock"])
        # sf3_new alone draws its own stars (game_new): its own seed
        self.assertEqual([DEFAULT_CLOCK] * 3, [c for c in clocks if c == DEFAULT_CLOCK])
        self.assertEqual(4, len(clocks))

    def test_ps15_the_fixtures_last_lines(self):
        # the last fixture of each list is the one a loop that stops early would drop
        self.assertEqual(P704_SAILOR, C6_SCENARIOS["travel_levels"][3][-1])
        self.assertEqual(P704_NAV, STAGE5_FIELDS[-1])
        self.assertEqual(9, len(STAGE5_FIELDS))
        # the sceptre in the captain's eighth slot (party_items[7]): captain_has_sceptre reads all 16
        self.assertIn(("S3.SFI", "fields.party_items[7].id", 125), STAGE5_FIELDS)


class Ps16Expect(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not SANDBOX.is_dir():
            self.skipTest(f"SJ_decomp's tools or {SANDBOX} not found")
        self.sd = tools[1]
        self.collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                                if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT))

    def test_ps16_files_and_pairs(self):
        self.assertEqual(13, len(self.collected))
        self.assertEqual(("CAPLOG.LOG", "PORT70.ROL"), (self.collected[0], self.collected[-1]))
        want = [(f"../orig/after/{n}", f"after/{n}") for n in self.collected]
        for name, (*_head, files, _shots) in C6_SCENARIOS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                self.assertEqual(want, [(p["a"], p["b"]) for p in spec["pairs"]])
                self.assertEqual([[]] * 13, [p["rules"] for p in spec["pairs"]])

    def test_ps16_table_ds_files_are_the_traced_originals(self):
        for name in C6_TABLE_D:
            meta = SJD / "traces" / "p701" / name / "meta.json"
            with self.subTest(name):
                if not meta.is_file():
                    self.skipTest(f"{meta} not found")
                changes = json.loads(meta.read_text(encoding="utf-8"))["sandbox"]["changes"]
                self.assertEqual([c["path"] for c in changes], C6_SCENARIOS[name][4])

    def test_ps16_an_empty_files_line_still_checks(self):
        # `files` with no name is [] (every change unexpected), not None (no file check)
        spec = self.sd.load_spec(str(PORT_SCENARIOS / "travel.expect"))
        self.assertEqual([], spec["files"])
        self.assertIsNotNone(spec["files"])

    def test_ps16_no_variant_has_an_except_file(self):
        for name in C6_VARIANTS:
            with self.subTest(name):
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())
        for name in C6_TABLE_D:
            self.assertTrue((PORT_SCENARIOS / f"{name}.except").is_file())


class Ps17Convert(unittest.TestCase):
    def setUp(self):
        if _tools() is None:
            self.skipTest("SJ_decomp's tools not found")
        self.ps = _load_driver(self, "port_scenario_ps17")

    def test_ps17_each_converts_with_its_shots(self):
        for name, (mode, _nam, clock, _fields, _files, shots) in C6_SCENARIOS.items():
            with self.subTest(name):
                sc = self.ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = self.ps.convert(sc, None, self.ps.find_cut(sc))
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("quit", script.end_kind)
                self.assertEqual("start SJ" if mode is None else f"start SF3 {mode}", script.start)
                self.assertEqual(f"clock {clock[0]} {clock[1]}", script.clock)
                self.assertEqual([], script.switches)  # provisional: an until-exe never switches
                self.assertEqual(name == "play", script.cut is not None)  # GD:PD-8


# -- [DR-1.0.1 #195] C7's scenario (TA-1.0.1.7 §4.7, AD-11; CP_195 §2 D-1-D-3, §4 PS-18-PS-21) -------------------
SAVE_LOAD_COLLECT = COLLECT + ["P701.*"]
TRACED_SAVE_LOAD = SJD / "traces" / "p701" / "save_load" / "meta.json"
SAVE_LOAD_FILES = ["DEFAULT.NAM", "P701.GSF", "P701.PTY", "P701.SFI"]
SAVE_LOAD_SHOTS = ["bow_view", "save_dialog", "saved", "load_dialog", "loaded"]
POINTER_FIELDS = [("allow", "fields.game.ship.party"), ("allow", "fields.game.ship.weapons")]  # C5:AD-9


class Ps18To21SaveLoad(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not (ORIG_SCENARIOS / "save_load.txt").is_file():
            self.skipTest(f"SJ_decomp's tools or {ORIG_SCENARIOS / 'save_load.txt'} not found")
        self.dt, self.sd = tools
        self.orig = self.dt.load_scenario(str(ORIG_SCENARIOS / "save_load.txt"))

    def load_copy(self, edit) -> dict:
        text = (PORT_SCENARIOS / "save_load.txt").read_text(encoding="utf-8")
        changed = edit(text)
        self.assertNotEqual(text, changed)
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp, "save_load.txt")
            path.write_text(changed, encoding="utf-8")
            return self.dt.load_scenario(str(path))

    def test_ps18_same_steps_and_header(self):
        port = self.dt.load_scenario(str(PORT_SCENARIOS / "save_load.txt"))
        self.assertTrue(port["steps"])
        self.assertEqual(len(self.orig["steps"]), len(port["steps"]))
        self.assertEqual([], self.orig["collect"])
        self.assertEqual(SAVE_LOAD_COLLECT, port["collect"])
        self.assertEqual([], scenario_problems(port, self.orig, SAVE_LOAD_COLLECT))

    def test_ps18_a_dropped_glob_or_changed_step_is_flagged(self):
        port = self.load_copy(lambda t: t.replace(" P701.*", ""))
        problems = scenario_problems(port, self.orig, SAVE_LOAD_COLLECT)
        self.assertEqual(1, len(problems))
        self.assertTrue(problems[0].startswith("collect is"))
        text = (PORT_SCENARIOS / "save_load.txt").read_text(encoding="utf-8")
        self.assertEqual(1, text.count("run 8s\n"))
        self.assertTrue(text.endswith("run 8s\nshot loaded\nquit\n"))
        port = self.load_copy(lambda t: t.replace("run 8s\n", "run 9s\n"))
        self.assertEqual([f"steps differ at step {len(self.orig['steps']) - 2}"],
                         scenario_problems(port, self.orig, SAVE_LOAD_COLLECT))

    def test_ps19_except(self):
        path = PORT_SCENARIOS / "save_load.except"
        self.assertEqual(TRAVEL_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, TRAVEL_NAMES))

    def test_ps20_files_pairs_and_rules(self):
        spec = self.sd.load_spec(str(PORT_SCENARIOS / "save_load.expect"))
        self.assertIsNone(spec["run"])
        self.assertEqual(SAVE_LOAD_FILES, spec["files"])
        names = [p["b"].removeprefix("after/") for p in spec["pairs"]]
        self.assertEqual(16, len(names))
        self.assertEqual(("CAPLOG.LOG", "P701.SFI", "PORT70.ROL"), (names[0], names[9], names[-1]))
        self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in names],
                         [(p["a"], p["b"]) for p in spec["pairs"]])
        rules = {n: [(r[0], r[1]) for r in p["rules"]] for n, p in zip(names, spec["pairs"])}
        self.assertEqual([("allow", "fields.name_tail")], rules["DEFAULT.NAM"])
        noise = [("noise", path) for path in self.sd.NOISE["save"] + self.sd.NOISE["view"]]
        self.assertTrue(noise)
        self.assertEqual(noise + POINTER_FIELDS, rules["P701.GSF"])
        self.assertEqual("P701.PTY", names[names.index("P701.GSF") + 1])
        self.assertEqual([], rules["P701.PTY"])
        self.assertEqual({n: [] for n in names if n not in ("DEFAULT.NAM", "P701.GSF")},
                         {n: r for n, r in rules.items() if n not in ("DEFAULT.NAM", "P701.GSF")})

    def test_ps20_against_the_traced_original(self):
        if not TRACED_SAVE_LOAD.is_file() or not SANDBOX.is_dir():
            self.skipTest(f"{TRACED_SAVE_LOAD} or {SANDBOX} not found")
        spec = self.sd.load_spec(str(PORT_SCENARIOS / "save_load.expect"))
        changes = json.loads(TRACED_SAVE_LOAD.read_text(encoding="utf-8"))["sandbox"]["changes"]
        self.assertEqual(4, len(changes))
        self.assertEqual([c["path"] for c in changes], spec["files"])

        def collected(name: str) -> bool:
            return any(fnmatch.fnmatchcase(name.upper(), g) for g in SAVE_LOAD_COLLECT)

        sandbox = {p.name.upper() for p in SANDBOX.iterdir() if p.is_file() and collected(p.name)}
        new = {c["path"].upper() for c in changes if c["kind"] == "new" and collected(c["path"])}
        self.assertEqual({"P701.GSF", "P701.PTY", "P701.SFI"}, new)
        self.assertEqual(13, len(sandbox))
        want = sorted(sandbox | new)
        self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in want],
                         [(p["a"], p["b"]) for p in spec["pairs"]])

    def test_ps21_converts_to_sj_decomps_schedule(self):
        ps = _load_driver(self, "port_scenario_ps21")
        sc = ps.load_scenario(PORT_SCENARIOS / "save_load.txt")
        script = ps.convert(sc, None, ps.find_cut(sc))
        self.assertTrue(script.lines())
        self.assertEqual("start SF3 3", script.start)
        self.assertTrue(script.provisional)
        self.assertEqual([], script.switches)
        self.assertIsNone(script.cut)
        self.assertEqual(SAVE_LOAD_SHOTS, script.shot_names())
        self.assertEqual(("quit", 1791), (script.end_kind, script.end))
        text = script.text()
        self.assertTrue(text.endswith("end 1791\n"))
        self.assertEqual(54, text.count("\n"))
        orig_sc = ps.load_scenario(ORIG_SCENARIOS / "save_load.txt")
        orig = ps.convert(orig_sc, None, ps.find_cut(orig_sc))
        a, b = text.splitlines(), orig.text().splitlines()
        self.assertEqual(b[1:], a[1:])
        self.assertNotEqual(b[0], a[0])  # the sha256 comment alone


# -- [DR-1.0.1 #197] the C7 oracle sweep's variants (TA-1.0.1.7 §8 as amended; CP_197 §2, §4 PS-22-PS-25) ------
# name: the save it writes (None: none); the .expect's `files`; the end; the shots in order; its keys, ctrl
# keys and typed text in order (PS-23)
C7_VARIANTS = {
    "disk_buttons": ("P702", ["DEFAULT.NAM", "P702.GSF", "P702.PTY", "P702.SFI"], "exit",
                     ["bow_view", "disk_menu", "load_requester", "load_cancelled", "save_requester", "save_cancelled",
                      "quit_question", "quit_no", "save_quit_cancelled", "disk_exited", "save_quit_dialog"],
                     [("key", ["f1"]), ("key", ["l"]), ("key", ["q"]), ("key", ["f1"]), ("key", ["s"]),
                      ("key", ["q"]), ("key", ["f1"]), ("key", ["q"]), ("key", ["n"]), ("key", ["n"]),
                      ("key", ["q"]), ("key", ["x"]),
                      ("key", ["f1"]), ("key", ["n"]), ("key", ["f"]), ("ctrl", ["x"]), ("type", ["p702"]),
                      ("key", ["enter"]), ("key", ["o"])]),
    "filereq_keys": ("P703", ["DEFAULT.NAM", "P703.GSF", "P703.PTY", "P703.SFI"], "quit",
                     # CP_197 §7 F-1: no visit to the root, whose listing differs under DOSBox-X
                     ["bow_view", "overwrite_question", "overwrite_no", "invalid_name",
                      "file_p703", "invalid_path", "path_not_found", "path_art", "path_parent", "saved"],
                     [("key", ["f1"]), ("key", ["s"]),
                      ("key", ["o"]), ("key", ["n"]), ("key", ["f"]), ("ctrl", ["x"]), ("type", ["toolongname"]),
                      ("key", ["enter"]), ("key", ["enter"]), ("ctrl", ["x"]), ("type", ["p703"]),
                      ("key", ["enter"]), ("key", ["p"]), ("ctrl", ["x"]), ("type", ["c:\\spelljammer"]),
                      ("key", ["enter"]), ("key", ["enter"]), ("ctrl", ["x"]), ("type", ["c:\\spelljam\\nosuch"]),
                      ("key", ["enter"]), ("key", ["enter"]), ("ctrl", ["x"]), ("type", ["c:\\spelljam\\art"]),
                      ("key", ["enter"]), ("key", ["enter"]), ("key", ["o"])]),
    "filereq_load": (None, ["CAPLOG.LOG", "DEFAULT.PIM", "PORT30.ROL"], "quit",
                     ["bow_view", "not_found", "not_found_closed", "s6_typed", "loaded_s6"],
                     [("key", ["f1"]), ("key", ["l"]), ("key", ["f"]), ("ctrl", ["x"]), ("type", ["p799"]),
                      ("key", ["enter"]), ("key", ["o"]), ("key", ["enter"]), ("key", ["f"]), ("ctrl", ["x"]),
                      ("type", ["s6"]), ("key", ["enter"]), ("key", ["o"])]),
}
# CP_197 §2 D-3: inside the requester (kbd_set_passthrough) these come through the BIOS, and without E0 (which
# a scenario cannot send) the keypad's: Num Lock, as each program finds it, makes them digits
KEYPAD_KEYS = ("up", "down", "left", "right", "home", "end", "pgup", "pgdn", "ins", "del")
# GD:PD-74: under LOAD's paused timer the original may hold a key for up to about 5 s; each shot taken after a
# key pressed while LOAD's requester (or its box) is up waits this long after it (CP_197 §2 D-4)
PAUSED_TIMER_WAIT = 7.0
PAUSED_TIMER_SHOTS = {"disk_buttons": ["load_cancelled"],
                      "filereq_load": ["not_found", "not_found_closed", "s6_typed", "loaded_s6"]}
# the .SFI's parts as load_game writes them back (SJ:formats/GSF.md "Saving and loading", step 4); the six
# .rol files in g_port_numbers' order
SFI_PART_FILES = {"crew": "DEFAULT.CRW", "opcrew": "OPCREW.CRW", "cargo": "DEFAULT.CRG",
                  "party_items": "DEFAULT.PIM", "crew_items": "CREW.PIM", "caplog": "CAPLOG.LOG"}
PORT_NUMBERS = (10, 20, 21, 30, 60, 70)


def variant_collect(save: str | None) -> list[str]:
    return COLLECT + [f"{save}.*"] if save else list(COLLECT)


def inputs(steps: list) -> list:
    return [(op, args) for op, args in steps if op in ("key", "ctrl", "type")]


def shot_waits(steps: list) -> dict[str, float]:
    """{shot: the seconds of the `run` step right before it (marks skipped), 0 when another step is}."""
    out, last_run = {}, 0.0
    for op, args in steps:
        if op == "run":
            last_run = float(args[0].rstrip("s"))
        elif op == "shot":
            out[args[0]] = last_run
        elif op != "mark":
            last_run = 0.0
    return out


class Ps22To25C7Variants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def test_ps22_headers(self):
        for name, (save, _files, _end, _shots, _inputs) in C7_VARIANTS.items():
            with self.subTest(name):
                sc = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))
                self.assertEqual((name, "SF3", "6384548 3", "S3", DEFAULT_CLOCK),
                                 (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
                self.assertEqual([], sc["fields"])
                self.assertEqual([], sc["copies"])
                self.assertIsNone(sc["copyprot"])
                self.assertEqual(variant_collect(save), sc["collect"])
                self.assertEqual(S3_START, sc["steps"][:2])

    def test_ps23_inputs(self):
        for name, (*_head, keys) in C7_VARIANTS.items():
            with self.subTest(name):
                steps = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))["steps"]
                self.assertEqual(keys, inputs(steps))
                self.assertNotIn(("key", ["esc"]), steps)  # SJ:game/sf3-disk.md#Quirks: ESC after a PATH commit
                pressed = {k for op, args in steps if op in ("key", "keydown", "keyup") for k in args}
                self.assertEqual(set(), pressed & set(KEYPAD_KEYS))

    def test_ps23_the_paused_timers_waits(self):
        for name, shots in PAUSED_TIMER_SHOTS.items():
            with self.subTest(name):
                steps = self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))["steps"]
                waits = shot_waits(steps)
                self.assertEqual([], [s for s in shots if waits[s] < PAUSED_TIMER_WAIT])
                # every shot after LOAD's L but the requester's first picture (no key under the paused timer yet)
                at = steps.index(("key", ["l"]))
                after = [args[0] for op, args in steps[at:] if op == "shot"]
                self.assertEqual(shots, [s for s in after if s != "load_requester"][:len(shots)])

    def test_ps24_files_pairs_and_rules(self):
        collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                           if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT)) \
            if SANDBOX.is_dir() else None
        if collected is None:
            self.skipTest(f"{SANDBOX} not found")
        self.assertEqual(13, len(collected))
        noise = [("noise", path) for path in self.sd.NOISE["save"] + self.sd.NOISE["view"]]
        for name, (save, files, *_rest) in C7_VARIANTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                names = sorted(collected + ([f"{save}.{e}" for e in ("GSF", "PTY", "SFI")] if save else []))
                self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in names],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                rules = {p["b"].removeprefix("after/"): [(r[0], r[1]) for r in p["rules"]] for p in spec["pairs"]}
                want = {n: [] for n in names}
                if save:  # save_load.expect's rules (TA-1.0.1.7 §4.7)
                    want["DEFAULT.NAM"] = [("allow", "fields.name_tail")]
                    want[f"{save}.GSF"] = noise + POINTER_FIELDS
                self.assertEqual(want, rules)
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())

    def test_ps24_filereq_loads_files_follow_from_s6(self):
        fmt = SJD / "tools" / "fmt"
        if not (fmt / "save.py").is_file() or not SANDBOX.is_dir():
            self.skipTest(f"{fmt / 'save.py'} or {SANDBOX} not found")
        if str(fmt) not in sys.path:
            sys.path.insert(0, str(fmt))
        import save  # noqa: PLC0415 - SJ_decomp's decoder, found at run time

        def part_file(path: str) -> str:
            part = path.split(".")[1].split("[")[0]  # fields.<part>[i]...
            if part == "ports":
                return f"PORT{PORT_NUMBERS[int(path.split('[')[1].split(']')[0])]}.ROL"
            return SFI_PART_FILES[part]

        changes = save.diff(save.decode(str(SANDBOX / "S6.SFI")), save.decode(str(SANDBOX / "S3.SFI")))
        self.assertTrue(changes)
        self.assertEqual(C7_VARIANTS["filereq_load"][1], sorted({part_file(p) for p, _a, _b in changes}))
        # travel's recording changes no file after loading S3, so the sandbox's state files are S3.SFI's copies
        self.assertEqual([], C6_SCENARIOS["travel"][4])

    def test_ps25_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps25")
        for name, (_save, _files, end, shots, _inputs) in C7_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertEqual(shots, script.shot_names())
                self.assertEqual(end, script.end_kind)
                self.assertEqual("start SF3 3", script.start)
                self.assertEqual(f"clock {DEFAULT_CLOCK[0]} {DEFAULT_CLOCK[1]}", script.clock)
                self.assertTrue(script.provisional)
                self.assertEqual([], script.switches)
                self.assertIsNone(script.cut)


# -- [DR-1.0.1 #249] C8's scenarios (TA-1.0.1.8 §4.9, §8, AD-20; CP_249 §2 D-2-D-9, §4 PS-26-PS-33) ------------
TRACED_SHIP_COMBAT = SJD / "traces" / "p701" / "ship_combat"
AT_OTC = SJD / "traces" / "p701" / "grapple_loot" / "at_otc"
SHIP_COMBAT_LISTS = ["list_init", "list_insert", "list_is_last", "list_remove"]
SHIP_COMBAT_NAMES = ["main", "sf3_main"] + SHIP_COMBAT_LISTS  # TA-1.0.1.8 §4.9 (CP_249 D-2)
TABLE_D_C8 = ("ship_combat", "grapple_loot", "p704_crew")
# S5's and S6's own log line, which crew_screens gives S3 (CP_249 D-7)
S5_LOG = "1st of JAN, 1992: DOCKED AT TORIL.\n"
# [DR-1.0.1 #251] DOSBox-X's own default is parallel1=printer, a virtual printer that reports ready (CP_251 D-3)
NO_PRINTER = "parallel parallel1=disabled"
# the seven string tails set_field cannot create: P705.GSF's only difference from at_otc's TEMP.GSF (CP_249 P-3)
AT_OTC_TAILS = ["fields.game.enemy.name_tail",
                "fields.game.enemy_weapons[0].name_tail", "fields.game.enemy_weapons[0].generic_name_tail",
                "fields.game.enemy_weapons[1].name_tail", "fields.game.enemy_weapons[1].generic_name_tail",
                "fields.game.enemy_weapons[2].name_tail", "fields.game.enemy_weapons[2].generic_name_tail"]
CS_SAVE_KEYS = [("key", ["f1"]), ("key", ["s"]), ("key", ["f"]), ("ctrl", ["x"])]
# [DR-1.0.1 #251] CP_251 F-2: a save made in a fight's view, which draws neither the sun nor a planet, holds the
# original's undefined enemy_sprite_top (GD:PD-75)
PD75_SPRITE_TOP = ("allow", "fields.dgroup.enemy_sprite_top")
# name: (the save it writes, the collect's extra globs, the .expect's `files`, the shots in order, the inputs)
C8_VARIANTS = {
    "combat_snapshot": (
        "P706", ["P706.*", "TEMP.*"],
        ["CAPLOG.LOG", "DEFAULT.NAM", "DEFAULT.PTY", "P706.GSF", "P706.PTY", "P706.SFI", "TEMP.GSF", "TEMP.PTY",
         "TEMP.SFI"],
        ["combat_panel", "select_weapons", "target_c", "target_h", "weapons_accepted", "hail", "no_response",
         "hail_closed", "ship_menu", "specs", "specs_more", "specs_closed", "cargo", "weapons", "weapon_info",
         "repair_refused", "log_empty", "manifest", "ship_menu_closed", "saved", "loaded", "fired"],
        [("key", [k]) for k in ("w", "t", "t", "t", "t", "o", "h", "a", "x",
                                "f2", "v", "m", "x", "c", "x", "w", "i", "x", "x", "r", "enter", "l", "enter",
                                "m", "enter", "x")]
        + CS_SAVE_KEYS + [("type", ["p706"]), ("key", ["enter"]), ("key", ["o"])]
        + [("key", ["f1"]), ("key", ["l"]), ("key", ["f"]), ("ctrl", ["x"]), ("type", ["p706"]),
           ("key", ["enter"]), ("key", ["o"]), ("key", ["space"]), ("key", ["g"])]),
    "crew_screens": (
        "P707", ["P707.*"],
        ["CAPLOG.LOG", "DEFAULT.NAM", "DEFAULT.PTY", "P707.GSF", "P707.PTY", "P707.SFI"],
        ["bow_view", "crew_menu", "view_select", "sheet", "view_select_again", "view_left", "officers",
         "officer_select", "officer_changed", "officers_closed", "ship_menu", "cargo", "weapons", "weapon_info",
         "repair_refused", "log", "ready_printer", "printer_not_ready", "after_print", "specs", "specs_more",
         "ship_menu_closed", "saved"],
        [("key", [k]) for k in ("f3", "v", "enter", "x", "x", "o", "c", "enter", "x", "x",
                                "f2", "c", "x", "w", "i", "x", "x", "r", "enter", "l", "p", "enter", "enter", "x",
                                "v", "m", "x", "x")]
        + CS_SAVE_KEYS + [("type", ["p707"]), ("key", ["enter"]), ("key", ["o"])]),
}


def save_rules(sd) -> list[tuple[str, str]]:
    """save_load.expect's rules on a save's .GSF: the save and view noise and C5:AD-9's pointers."""
    return [("noise", path) for path in sd.NOISE["save"] + sd.NOISE["view"]] + POINTER_FIELDS


class Ps26To27ShipCombat(unittest.TestCase):
    rows: list[dict] | None = None
    layers: dict | None = None

    def test_ps26_the_except_list(self):
        path = PORT_SCENARIOS / "ship_combat.except"
        self.assertEqual(6, len(SHIP_COMBAT_NAMES))
        self.assertEqual(SHIP_COMBAT_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, SHIP_COMBAT_NAMES))
        text = path.read_text(encoding="utf-8")
        self.assertTrue(text.endswith("list_remove\n"))
        with tempfile.TemporaryDirectory() as tmp:
            copy = pathlib.Path(tmp, "ship_combat.except")
            copy.write_text(text.replace("list_remove\n", ""), encoding="utf-8")
            self.assertEqual(["list_remove missing"], except_problems(copy, SHIP_COMBAT_NAMES))
            copy.write_text(text + "list_find_name\n", encoding="utf-8")
            self.assertEqual(["list_find_name not AD-12's"], except_problems(copy, SHIP_COMBAT_NAMES))

    def test_ps26_table_d_runs_from_sj_decomps_files(self):
        self.assertTrue((PORT_SCENARIOS / "travel.except").is_file())  # the folder is the right one
        # [DR-1.0.1 #348] grapple_loot has a port-side file since C11 (CP_348 D-9; PS-64); the other two have none
        for name in TABLE_D_C8:
            with self.subTest(name):
                self.assertEqual(name == "grapple_loot", (PORT_SCENARIOS / f"{name}.txt").exists())
        for name in ("p704_crew", "grapple_loot", *C8_VARIANTS):
            with self.subTest(name):
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())
        if ORIG_SCENARIOS.is_dir():
            for name in TABLE_D_C8:
                self.assertTrue((ORIG_SCENARIOS / f"{name}.txt").is_file(), name)

    def _rows(self):
        if _tools() is None or not (TRACED_SHIP_COMBAT / "hits.tsv.gz").is_file():
            self.skipTest(f"SJ_decomp's tools or {TRACED_SHIP_COMBAT} not found")
        if Ps26To27ShipCombat.rows is None:  # trace_map.py takes a while: once for the class
            ps = _load_driver(self, "port_scenario_ps27")
            Ps26To27ShipCombat.rows = ps.trace_map_functions(TRACED_SHIP_COMBAT)
            Ps26To27ShipCombat.layers = ps.load_layers({r["exe"] for r in Ps26To27ShipCombat.rows})
        return game_rows(self.rows, self.layers)

    def test_ps27_derived_from_the_traced_run(self):
        game = self._rows()
        names = [r["name"] for r in game]
        self.assertTrue(names)
        self.assertIn("main", names)
        self.assertNotIn("sf3_main", names)
        lists = [n for n in names if n.startswith("list_")]
        self.assertEqual(SHIP_COMBAT_LISTS, lists)
        self.assertNotIn("list_find_name", lists)
        self.assertEqual(["main", "sf3_main"] + lists, except_names(PORT_SCENARIOS / "ship_combat.except"))


class Ps28To33C8Variants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps28_combat_snapshots_header(self):
        sc = self.scenario("combat_snapshot")
        self.assertEqual(("combat_snapshot", "SF3", "6384548 3", "P705", DEFAULT_CLOCK),
                         (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
        self.assertEqual([("S3.GSF", "P705.GSF"), ("S3.PTY", "P705.PTY"), ("S3.SFI", "P705.SFI"),
                          ("S3.PTY", "OPCREW.CRW")], sc["copies"])
        self.assertIsNone(sc["copyprot"])
        self.assertEqual(COLLECT + ["P706.*", "TEMP.*"], sc["collect"])
        self.assertEqual(S3_START, sc["steps"][:2])
        fields = sc["fields"]
        self.assertEqual(480, len(fields))
        self.assertEqual(480, len({(f, p) for f, p, _v in fields}))
        self.assertEqual({"P705.GSF": 479, "P705.PTY": 1},
                         {f: sum(1 for g, _p, _v in fields if g == f) for f in {g for g, _p, _v in fields}})
        self.assertEqual([], [p for _f, p, _v in fields if p.endswith("_tail")])
        self.assertEqual(("P705.PTY", "header.encounter_crew", 40), fields[-1])
        self.assertEqual(("P705.GSF", "fields.enemy_crew.enemy_gold", 2000), fields[-2])

    def test_ps29_the_fixture_is_at_otcs_snapshot(self):
        if not SANDBOX.is_dir() or not (AT_OTC / "TEMP.GSF").is_file():
            self.skipTest(f"{SANDBOX} or {AT_OTC} not found")
        sc = self.scenario("combat_snapshot")
        with tempfile.TemporaryDirectory() as tmp:
            game = pathlib.Path(tmp, "game", "SPELLJAM")
            self.dt.sandbox_prepare(sc, str(game.parent), src=str(SANDBOX.parent))
            for ext in ("PTY", "SFI"):
                data = (game / f"P705.{ext}").read_bytes()
                self.assertTrue(data, ext)
                self.assertEqual((AT_OTC / f"TEMP.{ext}").read_bytes(), data, ext)
            gsf = self.sd.diff(str(game / "P705.GSF"), str(AT_OTC / "TEMP.GSF"))
            self.assertEqual(AT_OTC_TAILS, [p for p, _a, _b in gsf])
            crw = (game / "OPCREW.CRW").read_bytes()
            self.assertEqual((SANDBOX / "S3.PTY").read_bytes(), crw)
            orig_crw = (AT_OTC / "OPCREW.CRW").read_bytes()
            self.assertEqual(0, int.from_bytes(orig_crw[:2], "little"))
            self.assertEqual(0, int.from_bytes(crw[:2], "little"))
            # each file's last field line counts: without them, its field differs from at_otc's
            dropped = {**sc, "fields": [f for f in sc["fields"]
                                        if f[1] not in ("fields.enemy_crew.enemy_gold", "header.encounter_crew")]}
            self.assertEqual(478, len(dropped["fields"]))
            self.dt.sandbox_prepare(dropped, str(game.parent), src=str(SANDBOX.parent))
            gsf = self.sd.diff(str(game / "P705.GSF"), str(AT_OTC / "TEMP.GSF"))
            self.assertEqual(sorted(AT_OTC_TAILS + ["fields.enemy_crew.enemy_gold"]), sorted(p for p, _a, _b in gsf))
            pty = self.sd.diff(str(game / "P705.PTY"), str(AT_OTC / "TEMP.PTY"))
            self.assertEqual([("header.encounter_crew", 0, 40)], [tuple(d) for d in pty])

    def test_ps30_crew_screens_header_and_log(self):
        sc = self.scenario("crew_screens")
        self.assertEqual(("crew_screens", "SF3", "6384548 3", "S3", DEFAULT_CLOCK),
                         (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
        self.assertEqual([], sc["copies"])
        self.assertIsNone(sc["copyprot"])
        self.assertEqual([("S3.SFI", "fields.caplog", S5_LOG)], sc["fields"])
        self.assertEqual(COLLECT + ["P707.*"], sc["collect"])
        self.assertEqual(S3_START, sc["steps"][:2])
        # [DR-1.0.1 #251] CP_251 D-3: the original's run has no LPT1, as GD:RL-16 has no printer; combat_snapshot
        # prints nothing and keeps DOSBox-X's own configuration
        self.assertEqual([NO_PRINTER], sc["sets"])
        self.assertEqual([], self.scenario("combat_snapshot")["sets"])
        import run_game  # noqa: PLC0415 - SJ_decomp's, on the path _tools() set
        template = SJD / "tools" / "dosbox" / "spelljam.conf"
        if template.is_file():  # the run's conf gains the section DOSBox-X would otherwise default
            conf = run_game.render_conf(template.read_text(encoding="utf-8"), "C:/x",
                                        [run_game.parse_set(s) for s in sc["sets"]])
            self.assertIn("[parallel]\nparallel1=disabled\n", conf)
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        logs = {n: self.sd.fields(str(SANDBOX / f"{n}.SFI"))["fields.caplog"] for n in ("S3", "S5", "S6")}
        self.assertEqual({"S3": "", "S5": S5_LOG, "S6": S5_LOG}, logs)

    def test_ps31_inputs_and_ends(self):
        for name, (*_head, keys) in C8_VARIANTS.items():
            with self.subTest(name):
                steps = self.scenario(name)["steps"]
                self.assertEqual(keys, inputs(steps))
                pressed = {k for op, args in steps if op in ("key", "keydown", "keyup") for k in args}
                self.assertTrue(pressed)
                self.assertEqual(set(), pressed & set(KEYPAD_KEYS))
        self.assertEqual(("key", ["g"]), C8_VARIANTS["combat_snapshot"][4][-1])
        self.assertEqual(("key", ["o"]), C8_VARIANTS["crew_screens"][4][-1])
        cs = self.scenario("combat_snapshot")["steps"]
        self.assertGreaterEqual(shot_waits(cs)["loaded"], PAUSED_TIMER_WAIT)  # GD:PD-74
        self.assertEqual([("key", ["g"]), ("until-exe", ["OTC", "max", "30s", "step", "0.25s"]), ("quit", [])],
                         cs[-3:])
        self.assertEqual([("shot", ["saved"]), ("quit", [])], self.scenario("crew_screens")["steps"][-2:])

    def test_ps32_files_pairs_and_rules(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                           if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT))
        self.assertEqual(13, len(collected))
        saves = {"combat_snapshot": ["P706", "TEMP"], "crew_screens": ["P707"]}
        ends = {"combat_snapshot": (19, "CAPLOG.LOG", "TEMP.SFI"), "crew_screens": (16, "CAPLOG.LOG", "PORT70.ROL")}
        for name, (save, _globs, files, _shots, _keys) in C8_VARIANTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                names = sorted(collected + [f"{s}.{e}" for s in saves[name] for e in ("GSF", "PTY", "SFI")])
                self.assertEqual(ends[name], (len(names), names[0], names[-1]))
                self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in names],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                rules = {p["b"].removeprefix("after/"): [(r[0], r[1]) for r in p["rules"]] for p in spec["pairs"]}
                want = {n: [] for n in names}
                want["DEFAULT.NAM"] = [("allow", "fields.name_tail")]  # GD:PD-13
                want[f"{save}.GSF"] = save_rules(self.sd)
                if name == "combat_snapshot":
                    enemy_weapons = ("allow", "fields.game.enemy.weapons")  # TA-1.0.1.8 §4.8
                    want["CAPLOG.LOG"] = [("allow", "fields.text")]  # GD:PD-4
                    want["P706.GSF"] += [enemy_weapons, ("allow", "fields.game.enemy.unknown_0c"),  # GD:PD-21
                                         PD75_SPRITE_TOP]
                    want["TEMP.GSF"] = save_rules(self.sd) + [enemy_weapons, PD75_SPRITE_TOP]
                    want["TEMP.SFI"] = [("allow", "fields.caplog")]  # GD:PD-4
                self.assertTrue(want[f"{save}.GSF"])
                self.assertEqual(want, rules)
                self.assertEqual(f"{save}.PTY", names[names.index(f"{save}.GSF") + 1])
                self.assertEqual([], rules[f"{save}.PTY"])

    def test_ps33_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps33")
        self.assertEqual((22, 23), tuple(len(v[3]) for v in C8_VARIANTS.values()))
        for name, (_save, _globs, _files, shots, _keys) in C8_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertTrue(script.lines())
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("start SF3 3", script.start)
                self.assertTrue(script.provisional)
                self.assertEqual([], script.switches)
                self.assertIsNone(script.cut)
                self.assertEqual("quit", script.end_kind)
                self.assertEqual(f"clock {DEFAULT_CLOCK[0]} {DEFAULT_CLOCK[1]}", script.clock)


# -- [DR-1.0.1 #251] the C8 oracle sweep's variants (TA-1.0.1.8 §8 as amended; CP_251 §2, §4 PS-34-PS-38) ---------
def save_keys(name: str) -> list:
    """SAVE CURRENT GAME as NAME: F1, S, FILE, Ctrl+X, the name, Enter, OK (C7's pattern)."""
    return CS_SAVE_KEYS + [("type", [name]), ("key", ["enter"]), ("key", ["o"])]


def held(*names: str) -> list:
    return [(op, [k]) for k in names for op in ("keydown", "keyup")]


# name: (the save it starts on, the save it writes or None, its field lines (file, path, value) or None for the
# snapshot's, the .expect's `files`, the shots in order, its key, ctrl and typed inputs)
C8_SWEEP_VARIANTS = {
    "travel_helm": (
        "S3", "P708", [], ["DEFAULT.NAM", "P708.GSF", "P708.PTY", "P708.SFI"],
        ["bow_view", "turned_right", "turned_left", "faster", "slower", "jamming", "jam_stopped", "jam_left",
         "saved"],
        [("key", ["j"]), ("key", ["a"]), ("key", ["j"]), ("key", ["down"])] + save_keys("p708")),
    # CP_251 F-3: it ends inside the SHIP menu on SPECIFICATIONS, with no save, before the travel view counts the
    # repairs' days and rolls an encounter for each
    "repair_cargo": (
        "S3", None, [("S3.GSF", "fields.game.ship.hull", 36)], ["DEFAULT.CRG"],
        ["bow_view", "ship_menu", "repair_amount", "repaired", "repair_rest", "repaired_rest", "no_material", "cargo",
         "split", "split_again", "pool_marked", "pool_itself", "drop_question", "dropped", "specs"],
        [("key", [k]) for k in ("f2", "r", "esc", "enter", "r", "enter", "enter", "r", "enter",
                                "c", "s", "s", "p", "p", "enter", "d", "o", "x", "v")]),
    "combat_wreck": (
        "P710", "P711", None, ["CAPLOG.LOG", "DEFAULT.NAM", "DEFAULT.PTY", "P711.GSF", "P711.PTY", "P711.SFI"],
        ["combat_panel", "ram_refused", "wrecked", "saved"],
        [("key", ["r"]), ("key", ["space"])] + save_keys("p711")),
    "combat_disengaged": (
        "P712", "P713", None, ["CAPLOG.LOG", "DEFAULT.NAM", "DEFAULT.PTY", "P713.GSF", "P713.PTY", "P713.SFI"],
        ["disengaged", "saved"], save_keys("p713")),
    "travel_mage": (
        "S3", None, None, ["DEFAULT.CRW", "DEFAULT.PTY"],
        ["bow_view", "course_toril", "spelljamming", "level_crew", "level_captain", "level_mage", "orbit",
         "air_replenished", "left_orbit"],
        [("key", [k]) for k in ("f4", "n", "n", "n", "n", "x", "s", "enter", "enter", "enter", "r", "l")]),
}
# travel_helm's helm: each arrow held and released in the bow view, where kbd_isr takes it (CP_251 D-2)
TRAVEL_HELM_HELD = held("right", "left", "up", "down")
# the snapshot variants: combat_snapshot's field lines but these (at_otc's value, the variant's)
SNAPSHOT_CHANGES = {"combat_wreck": {("P710.GSF", "fields.game.enemy_hull"): (15, 1),
                                     ("P710.GSF", "fields.game.enemy.hull"): (15, 1)},
                    "combat_disengaged": {("P712.GSF", "fields.dgroup.enemy_obj.pos.x"): (-642, -9323),
                                          ("P712.GSF", "fields.dgroup.enemy_obj.pos.y"): (220, 1519)}}
MAGE = 3                 # S3.PTY's record of MORAN SILVERLEAF, a mage (class bit 20h) at level 5
MAGE_LEVEL_6 = 40000     # AD&D 2nd edition's mage table (SJ:game/characters.md); the pool gives him 10
WOOD = range(134, 144)   # the planks that repair a wooden hull (SJ:game/sf3-crew.md "REPAIR")


class Ps34To38C8SweepVariants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps34_headers(self):
        snapshot = self.scenario("combat_snapshot")
        for name, (start, save, fields, *_rest) in C8_SWEEP_VARIANTS.items():
            with self.subTest(name):
                sc = self.scenario(name)
                self.assertEqual((name, "SF3", "6384548 3", start, DEFAULT_CLOCK),
                                 (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
                self.assertIsNone(sc["copyprot"])
                self.assertEqual([], sc["sets"])
                self.assertEqual(variant_collect(save), sc["collect"])
                self.assertEqual(S3_START, sc["steps"][:2])
                if name in SNAPSHOT_CHANGES:
                    self.assertEqual([("S3.GSF", f"{start}.GSF"), ("S3.PTY", f"{start}.PTY"),
                                      ("S3.SFI", f"{start}.SFI"), ("S3.PTY", "OPCREW.CRW")], sc["copies"])
                    want = []
                    for f, p, v in snapshot["fields"]:
                        f = f.replace("P705", start)
                        old, new = SNAPSHOT_CHANGES[name].get((f, p), (v, v))
                        self.assertEqual(old, v, p)
                        want.append((f, p, new))
                    self.assertEqual(want, sc["fields"])
                    self.assertEqual(len(SNAPSHOT_CHANGES[name]),
                                     sum(1 for a, b in zip(snapshot["fields"], sc["fields"]) if a[2] != b[2]))
                elif name == "travel_mage":
                    levels = self.scenario("travel_levels")
                    self.assertEqual([], sc["copies"])
                    self.assertEqual(levels["fields"] + [("S3.PTY", f"records[{MAGE}].xp", MAGE_LEVEL_6 - 10)],
                                     sc["fields"])
                else:
                    self.assertEqual([], sc["copies"])
                    self.assertEqual(fields, sc["fields"])

    def test_ps35_the_snapshot_fixtures_are_at_otcs(self):
        if not SANDBOX.is_dir() or not (AT_OTC / "TEMP.GSF").is_file():
            self.skipTest(f"{SANDBOX} or {AT_OTC} not found")
        for name, changes in SNAPSHOT_CHANGES.items():
            with self.subTest(name):
                start = C8_SWEEP_VARIANTS[name][0]
                with tempfile.TemporaryDirectory() as tmp:
                    game = pathlib.Path(tmp, "game", "SPELLJAM")
                    self.dt.sandbox_prepare(self.scenario(name), str(game.parent), src=str(SANDBOX.parent))
                    for ext in ("PTY", "SFI"):
                        self.assertEqual((AT_OTC / f"TEMP.{ext}").read_bytes(),
                                         (game / f"{start}.{ext}").read_bytes(), ext)
                    gsf = {p: (a, b) for p, a, b in self.sd.diff(str(game / f"{start}.GSF"), str(AT_OTC / "TEMP.GSF"))}
                    self.assertEqual(sorted(AT_OTC_TAILS + [p for _f, p in changes]), sorted(gsf))
                    for (_f, p), (orig, new) in changes.items():
                        self.assertEqual((new, orig), gsf[p], p)
                    self.assertEqual((SANDBOX / "S3.PTY").read_bytes(), (game / "OPCREW.CRW").read_bytes())

    def test_ps35_the_disengage_keeps_the_bearing(self):
        # the derelict moved out along its own bearing from our ship, so it stays in view (CP_251 D-6)
        if not (AT_OTC / "TEMP.GSF").is_file():
            self.skipTest(f"{AT_OTC} not found")
        snap = self.sd.fields(str(AT_OTC / "TEMP.GSF"))
        ours = (snap["fields.dgroup.ship_obj.pos.x"], snap["fields.dgroup.ship_obj.pos.y"])
        theirs = (snap["fields.dgroup.enemy_obj.pos.x"], snap["fields.dgroup.enemy_obj.pos.y"])
        moved = tuple(SNAPSHOT_CHANGES["combat_disengaged"][("P712.GSF", f"fields.dgroup.enemy_obj.pos.{a}")][1]
                      for a in ("x", "y"))
        near = (theirs[0] - ours[0], theirs[1] - ours[1])
        far = (moved[0] - ours[0], moved[1] - ours[1])
        length = (far[0] ** 2 + far[1] ** 2) ** 0.5
        self.assertEqual(222, snap["fields.dgroup.enemy_dist"])
        self.assertAlmostEqual(9000, length, delta=5)  # above wildspace_view_frame's 7000
        sine = (near[0] * far[1] - near[1] * far[0]) / ((near[0] ** 2 + near[1] ** 2) ** 0.5 * length)
        self.assertLess(abs(sine), 0.01)  # one bearing, within about half a degree
        self.assertGreater(near[0] * far[0] + near[1] * far[1], 0)  # on the same side
        self.assertTrue(all(-25000 <= v <= 25000 for v in moved))  # the same cell

    def test_ps35_repair_and_mage_premises(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        gsf = self.sd.fields(str(SANDBOX / "S3.GSF"))
        self.assertEqual((40, 40, 1), (gsf["fields.game.ship.hull"], gsf["fields.game.ship.hull_max"],
                                       gsf["fields.game.ship.hull_material"]))
        sfi = self.sd.fields(str(SANDBOX / "S3.SFI"))
        cargo = [tuple(sfi[f"fields.cargo[{i}].{k}"] for k in ("item", "kind", "quantity", "amount"))
                 for i in range(3)]
        self.assertNotIn("fields.cargo[3].item", sfi)
        # two adjacent wooden records of 4000 pounds (2 points; consume skips the second), then LIMESTONE
        self.assertEqual([True, True, False], [item in WOOD for item, *_r in cargo])
        self.assertEqual([(1, 4000), (1, 4000), (1, 4000)], [(k, a) for _i, k, _q, a in cargo])
        self.assertEqual((171, 10), (cargo[2][0], cargo[2][2]))  # SPLIT needs quantity 2+ and amount 551+
        pty = self.sd.fields(str(SANDBOX / "S3.PTY"))
        self.assertEqual((0x20, 5), (pty[f"records[{MAGE}].class_bits"], pty[f"records[{MAGE}].level"]))
        self.assertLess(pty[f"records[{MAGE}].xp"], MAGE_LEVEL_6 - 10)

    def test_ps36_inputs(self):
        levels = self.scenario("travel_levels")["steps"]
        for name, (*_head, keys) in C8_SWEEP_VARIANTS.items():
            with self.subTest(name):
                steps = self.scenario(name)["steps"]
                self.assertEqual(keys, inputs(steps))
                pressed = [(op, args[0]) for op, args in steps if op in ("key", "keydown", "keyup")]
                arrows = [(op, k) for op, k in pressed if k in KEYPAD_KEYS]
                if name == "travel_helm":
                    # CP_197 §6 R-3: only in the bow view, before the DISK menu's F1
                    self.assertEqual([(op, args[0]) for op, args in TRAVEL_HELM_HELD] + [("key", "down")], arrows)
                    first_f1 = pressed.index(("key", "f1"))
                    self.assertEqual([], [p for p in pressed[first_f1:] if p[1] in KEYPAD_KEYS])
                    self.assertEqual(TRAVEL_HELM_HELD, [s for s in steps if s[0] in ("keydown", "keyup")])
                else:
                    self.assertEqual([], arrows)
                self.assertEqual(1 if name == "repair_cargo" else 0, pressed.count(("key", "esc")))
                shots, save = C8_SWEEP_VARIANTS[name][4], C8_SWEEP_VARIANTS[name][1]
                self.assertEqual([("shot", [shots[-1]]), ("quit", [])], steps[-2:])
                self.assertEqual(save is not None, shots[-1] == "saved")
                if name == "repair_cargo":  # CP_251 F-3: no F1, so the SHIP menu never closes onto the view
                    self.assertNotIn(("key", "f1"), pressed)
                    self.assertEqual(("key", "x"), pressed[-2])  # CARGO STATUS's EXIT, then SPECIFICATIONS
        self.assertEqual("left_orbit", C8_SWEEP_VARIANTS["travel_mage"][4][-1])
        # travel_mage is travel_levels with one more level box: its Enter and shot, after level_captain's Enter
        mage = [s for s in self.scenario("travel_mage")["steps"] if s[0] != "mark"]
        at = mage.index(("shot", ["level_mage"]))
        self.assertEqual([s for s in levels if s[0] != "mark"], mage[:at] + mage[at + 3:])
        self.assertEqual([("key", ["enter"]), ("run", ["2s"])], mage[at + 1:at + 3])

    def test_ps37_files_pairs_and_rules(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                           if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT))
        self.assertEqual(13, len(collected))
        for name, (_start, save, _fields, files, _shots, _keys) in C8_SWEEP_VARIANTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                names = sorted(collected + ([f"{save}.{e}" for e in ("GSF", "PTY", "SFI")] if save else []))
                self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in names],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                rules = {p["b"].removeprefix("after/"): [(r[0], r[1]) for r in p["rules"]] for p in spec["pairs"]}
                want = {n: [] for n in names}
                if save:
                    want["DEFAULT.NAM"] = [("allow", "fields.name_tail")]  # GD:PD-13
                    want[f"{save}.GSF"] = save_rules(self.sd)
                    if name in SNAPSHOT_CHANGES:  # TA-1.0.1.8 §4.8 and GD:PD-75, as combat_snapshot's TEMP.GSF
                        want[f"{save}.GSF"] += [("allow", "fields.game.enemy.weapons"), PD75_SPRITE_TOP]
                self.assertEqual(want, rules)
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())

    def test_ps38_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps38")
        for name, (_start, _save, _fields, _files, shots, _keys) in C8_SWEEP_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("start SF3 3", script.start)
                self.assertTrue(script.provisional)
                self.assertEqual([], script.switches)
                self.assertIsNone(script.cut)
                self.assertEqual("quit", script.end_kind)
                self.assertEqual(f"clock {DEFAULT_CLOCK[0]} {DEFAULT_CLOCK[1]}", script.clock)


# -- [DR-1.0.1 #285] C9's scenarios (TA-1.0.1.9 §4.12, §8, AD-11; CP_285 §2 D-2-D-10, §4 PS-39-PS-47) -----------
TRACED_PORT_SHOPPING = SJD / "traces" / "p701" / "port_shopping"
RECORDED_P704_STOCK = SJD / "traces" / "p704" / "p704_stock"
PORT_SHOPPING_NAMES = ["main", "sf3_main"] + SHIP_COMBAT_LISTS  # TA-1.0.1.9 §4.12 (CP_285 D-2)
C2_LIST_NAMES = ["list_init", "list_insert", "list_is_last", "list_find_name", "list_remove"]  # C2:AD-14's five
# CP_285 D-4; [DR-1.0.1 #287] p704_buy and p704_restock have port-side copies since CP_287 D-2 (P704_PORT_COPIES)
P704_FROM_SJ_DECOMP = ("p704_caplog", "p704_travel")
P704_PORT_COPIES = ("p704_buy", "p704_restock")  # [DR-1.0.1 #287] SJ_decomp's .txt byte for byte (CP_287 D-2)
C9_SIX = ("port_shopping", "p704_buy", "p704_restock", "p704_stock", "p704_caplog", "p704_travel")
STR6 = "ART/STR6.INV"
PD46_STOCK_LINE = ("change", "fields.lines[1].count", ("values", 4, 3))  # GD:PD-46: the line bought


def keys(*names: str) -> list:
    return [("key", [k]) for k in names]


# port_shopping's course to TORIL (F4, N four times, X, S), before the docking's until
C9_COURSE = keys("f4", "n", "n", "n", "n", "x", "s")
C9_NAV = ("S3.PTY", "trailer.position_level[4]", 10)  # p704_buy's navigator (CP_285 D-5, R-1)
C9_DATES = [("S3.SFI", "fields.ports[3].week_day", 0), ("S3.SFI", "fields.ports[3].month_day", 0)]
# name: (the save it writes, the collect's extra globs before the save's, its field lines, the .expect's `files`,
# the shots in order, its key, ctrl and typed inputs) (CP_285 D-6-D-8)
C9_VARIANTS = {
    "port_town": (
        "P720", [],
        [C9_NAV, ("S3.PTY", "records[0].hp", 30), ("S3.GSF", "fields.game.crew_hp[0]", 30), *C9_DATES,
         ("S3.SFI", "fields.ports[3].taxes_owed", 100)],
        ["CAPLOG.LOG", "DEFAULT.NAM", "DEFAULT.PTY", "P720.GSF", "P720.PTY", "P720.SFI", "PORT30.ROL"],
        ["bow_view", "orbit", "debt_box", "debt_paid", "taxes", "port", "hall", "hall_taxes_box", "hall_taxes_paid",
         "temple", "heal_select", "heal_box", "healed", "bank", "loan_box", "loan_cancelled", "deposit_box",
         "deposit_typed", "deposited", "port_after", "wages", "wages_cancelled", "wages_again", "boarded",
         "orbit_again", "left_orbit", "saved"],
        C9_COURSE + keys("w", "esc", "enter", "x", "l", "p", "esc", "enter", "x", "t", "h", "o", "esc", "x",
                         "o", "l", "esc", "d")
        + [("ctrl", ["x"]), ("type", ["100"])]
        + keys("enter", "o", "enter", "x", "x", "esc", "x", "o", "enter", "l") + save_keys("p720")),
    "port_yard": (
        "P721", ["ART/DRY4.INV", "ART/WRH4.INV"],
        [C9_NAV, ("S3.PTY", "records[0].gold", 20000), ("S3.GSF", "fields.game.ship.hull", 36), *C9_DATES,
         ("S3.SFI", "fields.ports[3].cargo_jobs", 100)]
        + [("ART/DRY4.INV", f"fields.lines[{i}].count", 0) for i in range(1, 5)],
        ["ART/DRY4.INV", "ART/WRH4.INV", "CAPLOG.LOG", "DEFAULT.CRG", "DEFAULT.NAM", "DEFAULT.PTY", "P721.GSF",
         "P721.PTY", "P721.SFI", "PORT30.ROL"],
        ["bow_view", "orbit", "taxes", "port", "shipyard", "repair_box", "repaired", "buy_list", "buy_added", "bought",
         "name_question", "name_box", "named", "warehouse", "sell_list", "sell_marked", "sold", "job_manifest",
         "job_question", "job_loaded", "job_check", "wages", "boarded", "orbit_again", "left_orbit", "ship_menu",
         "ship_manifest", "saved"],
        C9_COURSE + keys("w", "x", "h", "r", "esc", "b", "a", "o", "c", "enter")
        + [("ctrl", ["x"]), ("type", ["jammer"])]
        + keys("enter", "o", "x", "d", "s", "a", "o", "p", "x", "enter", "m", "x", "x",
               "x", "o", "enter", "l", "f2", "m", "x", "x") + save_keys("p721")),
    "port_tavern": (
        "P722", [],
        [C9_NAV, *C9_DATES, ("S3.SFI", "fields.ports[3].rumors", 100), ("S3.SFI", "fields.ports[3].sailors", 100),
         ("S3.SFI", "fields.ports[3].sailor_dice.sides", 1), ("S3.SFI", "fields.ports[3].sailor_dice.bonus", 12)],
        ["CAPLOG.LOG", "CREW.PIM", "DEFAULT.CRW", "DEFAULT.NAM", "DEFAULT.PTY", "P722.GSF", "P722.PTY", "P722.SFI",
         "PORT30.ROL"],
        ["bow_view", "orbit", "taxes", "port", "tavern", "rumour", "after_rumour", "sailors_offer", "hire_box",
         "hired", "scroll", "scroll_2", "accept_question", "accepted", "wages", "boarded", "orbit_again", "left_orbit",
         "crew_menu", "view_job", "view_job_2", "view_job_closed", "saved"],
        C9_COURSE + keys("w", "x", "a", "l", "esc", "n", "enter", "esc", "w", "m", "m", "enter", "x",
                         "x", "o", "enter", "l", "f3", "j", "m", "m", "x") + save_keys("p722")),
    # [DR-1.0.1 #287] the sweep's variant (CP_287 D-3)
    "port_refit": (
        "P723", ["ART/DRY4.INV", "ART/STR6.INV"],
        [C9_NAV, ("S3.PTY", "records[0].gold", 300000), ("S3.GSF", "fields.game.weapons[0].charges", 0),
         ("S3.GSF", "fields.game.cargo_job_active", 1), ("S3.GSF", "fields.game.cargo_job_planet", 2),
         ("S3.GSF", "fields.game.cargo_job_fee", 1000), ("S3.GSF", "fields.game.cargo_job_cargo_ids[0]", 138),
         ("S3.GSF", "fields.game.cargo_job_amounts[0]", 4000), ("S3.GSF", "fields.game.mission_active", 13),
         ("S3.GSF", "fields.game.mission_flags", 0xA3), ("S3.GSF", "fields.game.mission_planet", 2),
         ("S3.GSF", "fields.game.mission_reward", 3000), ("S3.GSF", "fields.game.mission_pay_planet", 2),
         *C9_DATES, ("ART/DRY4.INV", "fields.lines[1].count", 0)],
        ["ART/STR6.INV", "CAPLOG.LOG", "DEFAULT.CRG", "DEFAULT.NAM", "DEFAULT.PIM", "DEFAULT.PTY", "P723.GSF",
         "P723.PTY", "P723.SFI", "PORT30.ROL"],
        ["bow_view", "orbit", "taxes", "port", "hall", "reward", "no_invitation", "warehouse", "delivered", "store",
         "seller", "sell_list", "sell_marked", "sold", "shipyard", "hull_list", "hull_marked", "hull_sold",
         "buy_list", "buy_added", "hull_bought", "modify", "rebuild_question", "material", "rebuilt", "modified",
         "repair_list", "repair_question", "repaired", "wages", "boarded", "orbit_again", "left_orbit", "saved"],
        C9_COURSE + keys("w", "x", "l", "r", "enter", "s", "enter", "x", "d", "d", "enter", "x",
                         "w", "s", "o", "a", "o", "x", "h", "s", "a", "o", "b", "a", "o",
                         "m", "m", "enter", "m", "enter", "x", "a", "a", "enter", "x",
                         "x", "o", "enter", "l") + save_keys("p723")),
}
# TA-1.0.1.9 §4.1's ESC rows each variant answers (CP_285 D-6-D-8); port_refit answers none (CP_287 D-3)
C9_ESCS = {"port_town": 5, "port_yard": 1, "port_tavern": 2, "port_refit": 0}
# [DR-1.0.1 #287] port_refit's premises (CP_287 D-3)
REFIT_MISSION = 12          # STORY.LIB entry 12, a port mission (type 0): mission_active 13 = the entry + 1
REFIT_FLAGS = 0x01 | 0x02 | 0x20 | 0x80  # mission_offer's flags for a type 0 (SJ:game/sf3-missions.md step 6)
TORIL, WATERDEEP_BUTTON = 2, 0  # dock_planet and dock_port_button at Waterdeep (p704_buy.expect: dock_planet 0 -> 2)
GALLEON, MAJOR_HELM = 186, 182  # ART/DRY4.INV lines 2 and 1; S3's ship type 1 sells as record 1 + 185 = 186
REBUILD_PER_TON = 5000      # STRONGER MATERIALS: tonnage x 5000 (SJ:game/sf3-ports.md "The shipyard")
# GD:PD-48 on the save's marks: the port's at the entry used, the original's one entry too far (CP_287 D-4)
PD48_RULES = [("change", f"fields.game.mission_done[{REFIT_MISSION}]"),
              ("change", f"fields.game.mission_done[{REFIT_MISSION + 1}]")]
# [DR-1.0.1 #287] classify (CP_287 §7 F-2): GD:PD-49 on port_yard's MEDIUM BALLISTA (item 50) bought into S3's fresh
# slot 3: the port's slot takes SHIPW.SWD record 0 (crew 3, unknown_b 14h, unknown_d 83h), the original's keeps
# S3's (0, 0, C4h); ship_weapon_install moves the slot's crew from the spare crew to the gunners
PD49_SLOT = {"crew": (0, 3), "unknown_b": (0, 20), "unknown_d": (196, 131)}
PD49_PARTY = {"gunners": (4, 7), "spare_crew": (18, 15)}
PD49_SLOT_RULES = [("change", f"fields.game.ship.slots[3].{k}") for k in PD49_SLOT]
PD49_PARTY_RULES = [("change", f"header.{k}") for k in PD49_PARTY]
# (F-3) the job line's fields its drawn CARGO.CRG id fixes; the id, item and amount stay under the frame-count rule
JOB_CATALOGUE = ("quantity", "price", "port_percent[*]", "name*", "container*", "kind")
# the docking's until, as port_shopping's (CP_285 D-5)
C9_DOCKED = ("until", ["SF3", "DGROUP:8B1A", "!=", "0", "max", "60s", "step", "0.5s"])
D100 = 100        # a d100 draws 0-99 (TAVERN_ROLL, JOBS_DRAW): a chance of 100 meets every draw (CP_285 D-5)
SAILORS_DOUBLED = 150  # recruit_chance doubles a sailor chance above this (CP_285 D-8)
WEEK_MISSION = 12  # port_tavern's sailor_dice.bonus: the ledger's week mission (week_mission_pick's store)


def pd44_rules(prefix: str) -> list[tuple[str, str]]:
    """GD:PD-44's rules on CREW.PIM or the save's copy of it: the kept sailors keep their items (CP_285 D-9)."""
    return [("change", f"{prefix}[*].id"), ("allow", f"{prefix}[*]*")]


def job_rules(prefix: str) -> list[tuple[str, str]]:
    """[DR-1.0.1 #287] port_yard.expect's rules on the job's line, the hold's third record (DEFAULT.CRG, the
    save's .SFI): the fields its drawn id fixes (CP_287 §7 F-3)."""
    return [("allow", f"{prefix}[2].{k}") for k in JOB_CATALOGUE]


class Ps39To42C9Files(unittest.TestCase):
    rows: list[dict] | None = None
    layers: dict | None = None

    def test_ps39_the_except_list(self):
        path = PORT_SCENARIOS / "port_shopping.except"
        self.assertEqual(6, len(PORT_SHOPPING_NAMES))
        self.assertEqual(PORT_SHOPPING_NAMES, except_names(path))
        self.assertEqual([], except_problems(path, PORT_SHOPPING_NAMES))
        text = path.read_text(encoding="utf-8")
        self.assertTrue(text.endswith("list_remove\n"))
        with tempfile.TemporaryDirectory() as tmp:
            copy = pathlib.Path(tmp, "port_shopping.except")
            copy.write_text(text.replace("list_remove\n", ""), encoding="utf-8")
            self.assertEqual(["list_remove missing"], except_problems(copy, PORT_SHOPPING_NAMES))
            copy.write_text(text + "list_name_strip_count\n", encoding="utf-8")
            self.assertEqual(["list_name_strip_count not AD-12's"], except_problems(copy, PORT_SHOPPING_NAMES))

    def test_ps39_the_six_run_from_sj_decomps_files(self):
        self.assertTrue((PORT_SCENARIOS / "travel.except").is_file())  # the folder is the right one
        # [DR-1.0.1 #287] port_shopping.txt has a port-side copy since CP_287 §7 F-1 (PS-50); no .expect
        self.assertFalse((PORT_SCENARIOS / "port_shopping.expect").exists())
        for name in P704_FROM_SJ_DECOMP:
            with self.subTest(name):
                self.assertFalse((PORT_SCENARIOS / f"{name}.txt").exists())
                self.assertFalse((PORT_SCENARIOS / f"{name}.expect").exists())
        for name in ("p704_stock", *P704_FROM_SJ_DECOMP, *P704_PORT_COPIES, *C9_VARIANTS):
            with self.subTest(name):
                self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists())
        if not ORIG_SCENARIOS.is_dir():
            self.skipTest(f"{ORIG_SCENARIOS} not found")
        for name in C9_SIX:
            self.assertTrue((ORIG_SCENARIOS / f"{name}.txt").is_file(), name)

    def _rows(self):
        if _tools() is None or not (TRACED_PORT_SHOPPING / "hits.tsv.gz").is_file():
            self.skipTest(f"SJ_decomp's tools or {TRACED_PORT_SHOPPING} not found")
        if Ps39To42C9Files.rows is None:  # trace_map.py takes a while: once for the class
            ps = _load_driver(self, "port_scenario_ps40")
            Ps39To42C9Files.rows = ps.trace_map_functions(TRACED_PORT_SHOPPING)
            Ps39To42C9Files.layers = ps.load_layers({r["exe"] for r in Ps39To42C9Files.rows})
        return game_rows(self.rows, self.layers)

    def test_ps40_derived_from_the_traced_run(self):
        game = self._rows()
        names = [r["name"] for r in game]
        self.assertTrue(names)
        self.assertIn("main", names)
        self.assertNotIn("sf3_main", names)
        lists = [n for n in names if n in C2_LIST_NAMES]
        self.assertEqual(SHIP_COMBAT_LISTS, lists)
        self.assertNotIn("list_find_name", lists)
        self.assertEqual(["main", "sf3_main"] + lists, except_names(PORT_SCENARIOS / "port_shopping.except"))
        # list_ is no module test: C9's own shop function, which the port has, stays compared
        self.assertIn("list_name_strip_count", names)
        self.assertNotIn("list_name_strip_count", except_names(PORT_SCENARIOS / "port_shopping.except"))
        shop = (REPO / "src" / "game" / "space" / "sf3_shop.c").read_text(encoding="utf-8")
        self.assertIn("char *list_name_strip_count(char *name, char *dst)", shop.splitlines())

    def test_ps41_p704_stock_txt_is_sj_decomps(self):
        port = (PORT_SCENARIOS / "p704_stock.txt").read_bytes()
        self.assertTrue(port)
        orig = ORIG_SCENARIOS / "p704_stock.txt"
        if not orig.is_file():
            self.skipTest(f"{orig} not found")
        self.assertEqual(orig.read_bytes(), port)
        if _tools() is None or not (RECORDED_P704_STOCK / "meta.json").is_file():
            self.skipTest(f"SJ_decomp's tools or {RECORDED_P704_STOCK} not found")
        ps = _load_driver(self, "port_scenario_ps41")
        sc = ps.load_scenario(PORT_SCENARIOS / "p704_stock.txt")
        meta = json.loads((RECORDED_P704_STOCK / "meta.json").read_text(encoding="utf-8"))
        self.assertEqual(meta["script_sha256"], sc["sha256"])
        self.assertEqual(RECORDED_P704_STOCK, ps.load_orig(RECORDED_P704_STOCK, sc).folder)
        text = port.decode("utf-8")
        self.assertEqual("run 4s\nshot port\nquit\n", text[-len("run 4s\nshot port\nquit\n"):])
        with tempfile.TemporaryDirectory() as tmp:
            copy = pathlib.Path(tmp, "p704_stock.txt")
            head, _sep, tail = text.rpartition("run 4s\n")
            copy.write_bytes((head + "run 5s\n" + tail).encode("utf-8"))
            changed = ps.load_scenario(copy)
            self.assertNotEqual(sc["sha256"], changed["sha256"])
            with self.assertRaises(ps.SetupError) as caught:
                ps.load_orig(RECORDED_P704_STOCK, changed)
            self.assertIn("script_sha256", str(caught.exception))

    def test_ps42_p704_stock_expect(self):
        tools = _tools()
        if tools is None or not (ORIG_SCENARIOS / "p704_stock.expect").is_file():
            self.skipTest("SJ_decomp's tools or its p704_stock.expect not found")
        sd = tools[1]
        port = sd.load_spec(str(PORT_SCENARIOS / "p704_stock.expect"))
        orig = sd.load_spec(str(ORIG_SCENARIOS / "p704_stock.expect"))
        self.assertIsNone(port["run"])
        self.assertEqual(orig["files"] + [STR6], port["files"])
        self.assertEqual(3, len(port["pairs"]))
        self.assertEqual([(p["a"], p["b"]) for p in orig["pairs"]], [(p["a"], p["b"]) for p in port["pairs"]])

        def rules(pair: dict) -> list[tuple]:
            return [(kind, path, spec, reason) for kind, path, spec, reason, _line in pair["rules"]]

        by_b = {p["b"]: p for p in port["pairs"]}
        orig_by_b = {p["b"]: p for p in orig["pairs"]}
        for name in ("after/DEFAULT.PIM", "after/PORT30.ROL"):
            self.assertTrue(rules(orig_by_b[name]), name)
            self.assertEqual(rules(orig_by_b[name]), rules(by_b[name]), name)
        stock = by_b[f"after/{STR6}"]["rules"]
        self.assertEqual([("same", "fields.lines[0].count", None), PD46_STOCK_LINE],
                         [(kind, path, spec) for kind, path, spec, _reason, _line in stock])

        def problems(r: dict) -> dict:
            return {k: len(v) for k, v in r.items() if v and k in ("unexpected", "missing", "wrong", "same_broken")}

        bought = sd.check_pair(stock, [("fields.lines[1].count", 4, 3)])
        self.assertEqual(1, len(bought["ok"]))
        self.assertEqual({}, problems(bought))
        self.assertEqual({"wrong": 1}, problems(sd.check_pair(stock, [("fields.lines[1].count", 4, 2)])))
        self.assertEqual({"same_broken": 1, "missing": 1},
                         problems(sd.check_pair(stock, [("fields.lines[0].count", 0, -1)])))
        self.assertEqual({"unexpected": 1, "missing": 1},
                         problems(sd.check_pair(stock, [("fields.lines[2].count", 8, 7)])))
        self.assertEqual({"missing": 1}, problems(sd.check_pair(stock, [])))
        # SJ_decomp's own rules break on the port's purchase: the wildcard `same` could not stay
        self.assertEqual({"same_broken": 1},
                         problems(sd.check_pair(orig_by_b[f"after/{STR6}"]["rules"], [("fields.lines[1].count", 4, 3)])))
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        inv = sd.fields(str(SANDBOX / STR6))
        self.assertEqual([(25, 25), (8, 4)], [(inv[f"fields.lines[{i}].id"], inv[f"fields.lines[{i}].count"])
                                             for i in (0, 1)])


class Ps43To47C9Variants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps43_headers(self):
        self.assertEqual([6, 10, 7, 16], [len(v[2]) for v in C9_VARIANTS.values()])
        last = {"port_town": ("S3.SFI", "fields.ports[3].taxes_owed", 100),
                "port_yard": ("ART/DRY4.INV", "fields.lines[4].count", 0),
                "port_tavern": ("S3.SFI", "fields.ports[3].sailor_dice.bonus", WEEK_MISSION),
                "port_refit": ("ART/DRY4.INV", "fields.lines[1].count", 0)}  # [DR-1.0.1 #287]
        for name, (save, globs, fields, *_rest) in C9_VARIANTS.items():
            with self.subTest(name):
                sc = self.scenario(name)
                self.assertEqual((name, "SF3", "6384548 3", "S3", DEFAULT_CLOCK),
                                 (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
                self.assertEqual([], sc["copies"])
                self.assertIsNone(sc["copyprot"])
                self.assertEqual([], sc["sets"])
                self.assertEqual(COLLECT + globs + [f"{save}.*"], sc["collect"])
                self.assertEqual(S3_START, sc["steps"][:2])
                self.assertEqual(fields, sc["fields"])
                self.assertEqual(len(fields), len({(f, p) for f, p, _v in sc["fields"]}))
                self.assertEqual(last[name], sc["fields"][-1])
                for common in (C9_NAV, *C9_DATES):
                    self.assertIn(common, sc["fields"])

    def test_ps44_the_fixtures_premises(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        sfi = self.sd.fields(str(SANDBOX / "S3.SFI"))
        port = {k: sfi[f"fields.ports[3].{k}"] for k in ("week_day", "month_day", "taxes_owed", "loan", "deposit",
                                                         "jobs")}
        self.assertEqual({"week_day": 56, "month_day": 56, "taxes_owed": 0, "loan": 0, "deposit": 0, "jobs": 3},
                         port)
        self.assertEqual((4, 4, 1), tuple(sfi[f"fields.ports[3].sailor_dice.{k}"] for k in ("sides", "count", "bonus")))
        gsf = self.sd.fields(str(SANDBOX / "S3.GSF"))
        self.assertEqual(0, gsf["fields.dgroup.day"])  # the fixtures' dates are S3's day: no update runs
        self.assertEqual(42, gsf["fields.game.crew_hp[0]"])
        self.assertEqual((40, 40), (gsf["fields.game.ship.hull"], gsf["fields.game.ship.hull_max"]))
        self.assertEqual(0, gsf["fields.game.ship.slots[3].item"])
        self.assertEqual((0, 0), (gsf["fields.game.mission_active"], gsf["fields.game.cargo_job_active"]))
        pty = self.sd.fields(str(SANDBOX / "S3.PTY"))
        self.assertEqual((42, 42, 0, 4783), tuple(pty[f"records[0].{k}"] for k in ("hp", "hp_max", "prestige", "gold")))
        self.assertEqual([], [i for i in range(1, 10) if pty[f"records[{i}].hp"] <= -10])  # no officer dead
        alive, crew_max = pty["header.crew_alive"], gsf["fields.game.ship.crew_max"]
        self.assertEqual((40, 40), (alive, crew_max))
        self.assertLessEqual(alive + 4, crew_max * 3 // 2)  # 4d1: the four hired stay within the cap
        self.assertGreater(alive + 21, crew_max * 3 // 2)
        dry4 = self.sd.fields(str(SANDBOX / "ART" / "DRY4.INV"))
        self.assertEqual([0, 1, 2, 5, 1, 0, 0, 0, 6], [dry4[f"fields.lines[{i}].count"] for i in range(9)])
        self.assertEqual(50, dry4["fields.lines[8].id"])
        crg = self.sd.fields(str(SANDBOX / "ART" / "CARGO.CRG"))
        self.assertEqual(("MEDIUM BALLISTA", 4), (crg["records[50].name"], crg["records[50].kind"]))
        lib_py = SJD / "tools" / "fmt" / "lib.py"
        if not lib_py.is_file():
            self.skipTest(f"{lib_py} not found")
        if str(lib_py.parent) not in sys.path:
            sys.path.insert(0, str(lib_py.parent))
        import lib  # noqa: PLC0415 - SJ_decomp's decoder, found at run time
        story = next(e for e in lib.decode(str(SANDBOX / "STORY.LIB")).entries if e.index == WEEK_MISSION)
        kind, tags, _body = lib.story_fields(story.text)
        self.assertEqual(0, kind)  # a port mission
        self.assertEqual({("PA", "0"), ("NP", "0")}, set(tags))
        # the fixtures' chances meet every d100; the sailors' is not doubled
        chances = {p: v for f, p, v in C9_VARIANTS["port_yard"][2] + C9_VARIANTS["port_tavern"][2]
                   if p.split(".")[-1] in ("cargo_jobs", "rumors", "sailors")}
        self.assertEqual(3, len(chances))
        self.assertEqual([], [p for p, v in chances.items() if v < D100])
        self.assertLessEqual(chances["fields.ports[3].sailors"], SAILORS_DOUBLED)

    def test_ps44_port_refit_premises(self):
        # [DR-1.0.1 #287] CP_287 D-3: what port_refit's fixtures count on in the sandbox and SJ_decomp's files
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        fixed = {(f, p): v for f, p, v in C9_VARIANTS["port_refit"][2]}
        gsf = self.sd.fields(str(SANDBOX / "S3.GSF"))
        # the one damaged row: slot 0's LIGHT CATAPULT; slots 1 and 2 hold working weapons, 3-9 none
        self.assertEqual([53, 50, 50] + [0] * 7, [gsf[f"fields.game.ship.slots[{i}].item"] for i in range(10)])
        self.assertEqual([(53, 1), (50, 1), (50, 1)],
                         [(gsf[f"fields.game.weapons[{i}].id"], gsf[f"fields.game.weapons[{i}].charges"]) for i in range(3)])
        self.assertEqual(0, fixed[("S3.GSF", "fields.game.weapons[0].charges")])
        # the hull sold restocks GALLEON (type 1); the rebuild's price; the options and material it changes
        ship = {k: gsf[f"fields.game.ship.{k}"] for k in ("type", "tonnage", "hull_material", "options")}
        self.assertEqual({"type": 1, "tonnage": 40, "hull_material": 1, "options": 0}, ship)
        # no job and no mission before the fixtures; their ports and the marks are S3's zeros
        self.assertEqual((0, 0, 0, 0, 0, 0),
                         tuple(gsf[f"fields.game.{k}"] for k in ("cargo_job_active", "cargo_job_port", "mission_active",
                                                                 "mission_port", "mission_pay_port", "mission_state")))
        self.assertEqual([0] * 36, [gsf[f"fields.game.mission_done[{i}]"] for i in range(36)])
        self.assertEqual((0, 0), (gsf["fields.dgroup.dock_planet"], gsf["fields.dgroup.dock_port_button"]))
        # the job's line: ELM, held whole (4000 pounds) in the hold's first record
        sfi = self.sd.fields(str(SANDBOX / "S3.SFI"))
        self.assertEqual((138, 4000), (sfi["fields.cargo[0].id"], sfi["fields.cargo[0].amount"]))
        self.assertEqual((138, 4000), (fixed[("S3.GSF", "fields.game.cargo_job_cargo_ids[0]")],
                                       fixed[("S3.GSF", "fields.game.cargo_job_amounts[0]")]))
        # the mission: entry 12's port mission, flags bit 0 set and bit 2 (a delivery) clear, at TORIL's one port
        self.assertEqual(REFIT_MISSION + 1, fixed[("S3.GSF", "fields.game.mission_active")])
        self.assertEqual(REFIT_FLAGS, fixed[("S3.GSF", "fields.game.mission_flags")])
        self.assertEqual((1, 0), (REFIT_FLAGS & 1, REFIT_FLAGS & 4))
        self.assertEqual((TORIL, TORIL, TORIL), (fixed[("S3.GSF", "fields.game.mission_planet")],
                                                 fixed[("S3.GSF", "fields.game.mission_pay_planet")],
                                                 fixed[("S3.GSF", "fields.game.cargo_job_planet")]))
        # Waterdeep is TORIL's port 0: the original's own docking there changes dock_planet to 2 and leaves the
        # button, which its checked p704_buy.expect would otherwise report as unexpected
        spec = self.sd.load_spec(str(ORIG_SCENARIOS / "p704_buy.expect"))
        gsf_rules = next(p for p in spec["pairs"] if p["b"] == "after/P704BB.GSF")["rules"]
        self.assertIn(("change", "fields.dgroup.dock_planet", ("values", 0, TORIL)), [r[:3] for r in gsf_rules])
        self.assertEqual([], [r for r in gsf_rules if "dock_port_button" in r[1]])
        self.assertEqual(0, WATERDEEP_BUTTON)
        # the shipyard: line 0 already 0, line 1 the MAJOR HELM the fixture zeroes, line 2 the GALLEON
        dry4 = self.sd.fields(str(SANDBOX / "ART" / "DRY4.INV"))
        self.assertEqual([(181, 0), (MAJOR_HELM, 1), (GALLEON, 2)],
                         [(dry4[f"fields.lines[{i}].id"], dry4[f"fields.lines[{i}].count"]) for i in range(3)])
        crg = self.sd.fields(str(SANDBOX / "ART" / "CARGO.CRG"))
        self.assertEqual(("GALLEON", 5, 0, 50000, 4000),
                         tuple(crg[f"records[{GALLEON}].{k}"] for k in ("name", "kind", "id", "price", "amount")))
        self.assertEqual(GALLEON, ship["type"] + 185)  # the sale's restock (types 1-7: type + 185, GD:PD-47 agrees)
        self.assertEqual(ship["type"], crg[f"records[{GALLEON}].id"] + 1)
        self.assertEqual(3, crg[f"records[{MAJOR_HELM}].kind"])  # a helm, which BUY would list first
        # the gold covers the GALLEON and the rebuild, before the sales and the pay
        pty = self.sd.fields(str(SANDBOX / "S3.PTY"))
        self.assertEqual(4783, pty["records[0].gold"])
        gold = fixed[("S3.PTY", "records[0].gold")]
        self.assertGreater(gold, crg[f"records[{GALLEON}].price"] + ship["tonnage"] * REBUILD_PER_TON)
        self.assertLess(pty["records[0].gold"], ship["tonnage"] * REBUILD_PER_TON)
        # the store buys items (its SELL lists TESTER's): ALDUR'S QUALITY WEAPONS' STR6.INV
        str6 = self.sd.fields(str(SANDBOX / STR6))
        self.assertEqual((8, 1), (str6["fields.header.sells"], str6["fields.header.items"]))

    def test_ps45_inputs(self):
        for name, (save, *_mid, shots, want) in C9_VARIANTS.items():
            with self.subTest(name):
                steps = self.scenario(name)["steps"]
                self.assertEqual(want, inputs(steps))
                self.assertEqual(save_keys(save.lower()), want[-len(save_keys(save.lower())):])
                pressed = [(op, args[0]) for op, args in steps if op in ("key", "keydown", "keyup")]
                self.assertTrue(pressed)
                self.assertEqual([], [p for p in pressed if p[1] in KEYPAD_KEYS])
                self.assertEqual(C9_ESCS[name], pressed.count(("key", "esc")))
                self.assertEqual([("shot", ["saved"]), ("quit", [])], steps[-2:])
                self.assertEqual("saved", shots[-1])
                dock = steps.index(("key", ["w"]))
                self.assertEqual([C9_DOCKED, ("run", ["3s"]), ("shot", ["orbit"]), ("mark", ["dock"])],
                                 steps[dock - 4:dock])
                self.assertEqual(C9_COURSE, inputs(steps[:dock]))

    def test_ps46_files_pairs_and_rules(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        collected = sorted(p.name.upper() for p in SANDBOX.iterdir()
                           if p.is_file() and any(fnmatch.fnmatchcase(p.name.upper(), g) for g in COLLECT))
        self.assertEqual(13, len(collected))
        ends = {"port_town": (16, "CAPLOG.LOG", "PORT70.ROL"), "port_yard": (18, "ART/DRY4.INV", "PORT70.ROL"),
                "port_tavern": (16, "CAPLOG.LOG", "PORT70.ROL"),
                "port_refit": (18, "ART/DRY4.INV", "PORT70.ROL")}  # [DR-1.0.1 #287]
        dry4_rule = None
        refit_rules: dict[str, list] = {}
        yard_rules: dict[str, list] = {}
        for name, (save, globs, _fields, files, _shots, _keys) in C9_VARIANTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(files, spec["files"])
                names = sorted(collected + globs + [f"{save}.{e}" for e in ("GSF", "PTY", "SFI")])
                self.assertEqual(ends[name], (len(names), names[0], names[-1]))
                self.assertEqual([(f"../orig/after/{n}", f"after/{n}") for n in names],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                rules = {p["b"].removeprefix("after/"): [(r[0], r[1]) for r in p["rules"]] for p in spec["pairs"]}
                want = {n: [] for n in names}
                want["DEFAULT.NAM"] = [("allow", "fields.name_tail")]  # GD:PD-13
                want[f"{save}.GSF"] = save_rules(self.sd)
                if name == "port_yard":
                    want["ART/DRY4.INV"] = [("change", "fields.lines[8].count")]  # GD:PD-46
                    dry4_rule = next(p for p in spec["pairs"] if p["b"] == "after/ART/DRY4.INV")["rules"]
                    # [DR-1.0.1 #287] classify (CP_287 §7 F-2, F-3): GD:PD-49 and the job line's catalogue fields
                    want["DEFAULT.CRG"] = job_rules("records")
                    want["DEFAULT.PTY"] = PD49_PARTY_RULES
                    want[f"{save}.GSF"] = save_rules(self.sd) + PD49_SLOT_RULES
                    want[f"{save}.PTY"] = PD49_PARTY_RULES
                    want[f"{save}.SFI"] = job_rules("fields.cargo")
                    yard_rules = {p["b"]: p["rules"] for p in spec["pairs"]}
                if name == "port_tavern":
                    want["CREW.PIM"] = pd44_rules("records")
                    want[f"{save}.SFI"] = pd44_rules("fields.crew_items")
                if name == "port_refit":  # [DR-1.0.1 #287] CP_287 D-4
                    want["ART/DRY4.INV"] = [("change", "fields.lines[2].count")]  # GD:PD-46
                    want[f"{save}.GSF"] = save_rules(self.sd) + PD48_RULES
                    refit_rules = {p["b"]: p["rules"] for p in spec["pairs"]}
                self.assertEqual(want, rules)
                self.assertEqual(f"{save}.PTY", names[names.index(f"{save}.GSF") + 1])
                self.assertEqual(PD49_PARTY_RULES if name == "port_yard" else [], rules[f"{save}.PTY"])
        self.assertEqual([("change", "fields.lines[8].count", ("values", 6, 5))], [r[:3] for r in dry4_rule])
        self.assertEqual(1, len(self.sd.check_pair(dry4_rule, [("fields.lines[8].count", 6, 5)])["ok"]))
        self.assertEqual(1, len(self.sd.check_pair(dry4_rule, [("fields.lines[8].count", 6, 4)])["wrong"]))
        self.assertEqual(1, len(self.sd.check_pair(dry4_rule, [])["missing"]))
        # [DR-1.0.1 #287] port_refit: the GALLEON's line, restocked by the sale to 3, lowered by the port alone
        refit_dry4 = refit_rules["after/ART/DRY4.INV"]
        self.assertEqual([("change", "fields.lines[2].count", ("values", 3, 2))], [r[:3] for r in refit_dry4])
        self.assertEqual(1, len(self.sd.check_pair(refit_dry4, [("fields.lines[2].count", 3, 2)])["ok"]))
        self.assertEqual(1, len(self.sd.check_pair(refit_dry4, [("fields.lines[0].count", 0, -1)])["unexpected"]))
        # GD:PD-48: the port's mark at done[12] and the original's at done[13], each both ways
        refit_gsf = refit_rules["after/P723.GSF"]
        self.assertEqual([("change", f"fields.game.mission_done[{REFIT_MISSION}]", ("values", 0, 7)),
                          ("change", f"fields.game.mission_done[{REFIT_MISSION + 1}]", ("values", 7, 0))],
                         [r[:3] for r in refit_gsf if r[0] == "change"])
        marks = [(f"fields.game.mission_done[{REFIT_MISSION}]", 0, 7),
                 (f"fields.game.mission_done[{REFIT_MISSION + 1}]", 7, 0)]
        self.assertEqual(2, len(self.sd.check_pair(refit_gsf, marks)["ok"]))
        self.assertEqual(1, len(self.sd.check_pair(refit_gsf, marks[:1])["missing"]))  # the original marked done[12]
        self.assertEqual(1, len(self.sd.check_pair(
            refit_gsf, marks + [(f"fields.game.mission_done[{REFIT_MISSION - 1}]", 0, 7)])["unexpected"]))
        # [DR-1.0.1 #287] classify (CP_287 §7 F-2): GD:PD-49's slot and gunners, each value exact, both ways
        yard_gsf, yard_pty = yard_rules["after/P721.GSF"], yard_rules["after/DEFAULT.PTY"]
        self.assertEqual([("change", f"fields.game.ship.slots[3].{k}", ("values", *v)) for k, v in PD49_SLOT.items()],
                         [r[:3] for r in yard_gsf if r[0] == "change"])
        self.assertEqual([r[:3] for r in yard_pty], [r[:3] for r in yard_rules["after/P721.PTY"]])
        self.assertEqual([("change", f"header.{k}", ("values", *v)) for k, v in PD49_PARTY.items()],
                         [r[:3] for r in yard_pty])
        slot = [(f"fields.game.ship.slots[3].{k}", a, b) for k, (a, b) in PD49_SLOT.items()]
        self.assertEqual(3, len(self.sd.check_pair(yard_gsf, slot)["ok"]))
        self.assertEqual(1, len(self.sd.check_pair(yard_gsf, slot[1:])["missing"]))  # the original's crew taken
        self.assertEqual(1, len(self.sd.check_pair(yard_gsf, [("fields.game.ship.slots[3].crew", 0, 4)] + slot[1:])
                                ["wrong"]))  # another record's crew
        self.assertEqual(1, len(self.sd.check_pair(yard_gsf, slot + [("fields.game.ship.slots[3].lob", 0, 1)])
                                ["unexpected"]))
        party = [(f"header.{k}", a, b) for k, (a, b) in PD49_PARTY.items()]
        self.assertEqual(2, len(self.sd.check_pair(yard_pty, party)["ok"]))
        self.assertEqual(1, len(self.sd.check_pair(yard_pty, [("header.gunners", 4, 8), party[1]])["wrong"]))
        # (F-3) the job's catalogue fields are allowed; its drawn id, item and amount stay unexpected
        for b, prefix in (("after/DEFAULT.CRG", "records"), ("after/P721.SFI", "fields.cargo")):
            job = yard_rules[b]
            r = self.sd.check_pair(job, [(f"{prefix}[2].kind", 4, 2), (f"{prefix}[2].container_tail", "a", "b"),
                                         (f"{prefix}[2].port_percent[5]", 0, -50), (f"{prefix}[2].name", "x", "y")])
            self.assertEqual((4, 0), (len(r["allowed"]), len(r["unexpected"])))
            r = self.sd.check_pair(job, [(f"{prefix}[2].{k}", 51, 26) for k in ("id", "item", "amount")]
                                   + [(f"{prefix}[1].kind", 4, 2)])
            self.assertEqual((0, 4), (len(r["allowed"]), len(r["unexpected"])))
        if not SANDBOX.is_dir():
            return
        gsf = self.sd.fields(str(SANDBOX / "S3.GSF"))
        pty = self.sd.fields(str(SANDBOX / "S3.PTY"))
        self.assertEqual([a for a, _b in PD49_SLOT.values()],
                         [gsf[f"fields.game.ship.slots[3].{k}"] for k in PD49_SLOT])  # the original keeps S3's
        self.assertEqual([a for a, _b in PD49_PARTY.values()], [pty[f"header.{k}"] for k in PD49_PARTY])
        swd = (SANDBOX / "ART" / "SHIPW.SWD").read_bytes()  # record 0: SJ:formats/SHI.md's SLOT, item 50
        self.assertEqual((50, 3, 20, 131), (int.from_bytes(swd[0:2], "little"), int.from_bytes(swd[8:10], "little"),
                                            swd[0xB], swd[0xD]))
        self.assertEqual([b - a for a, b in PD49_PARTY.values()], [3, -3])  # the slot's crew moves to the gunners

    def test_ps47_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps47")
        self.assertEqual((27, 28, 23, 34), tuple(len(v[4]) for v in C9_VARIANTS.values()))
        for name, (_save, _globs, _fields, _files, shots, _keys) in C9_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertTrue(script.lines())
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("start SF3 3", script.start)
                self.assertTrue(script.provisional)
                self.assertEqual([], script.switches)
                self.assertIsNone(script.cut)
                self.assertEqual("quit", script.end_kind)
                self.assertEqual(f"clock {DEFAULT_CLOCK[0]} {DEFAULT_CLOCK[1]}", script.clock)


# -- [DR-1.0.1 #287] the C9 oracle sweep's p704 pairs (TA-1.0.1.9 §8, AD-11; CP_287 D-2, §4 PS-48-PS-49) -------------
RECORDED_P704 = SJD / "traces" / "p704"
# SJ_decomp's p704_buy.expect: its two pairs against the control run, which resolve in traces/p704's layout only
RESTOCK_PAIRS = [("../p704_restock/after/ART/STR6.INV", "after/ART/STR6.INV"),
                 ("before/ART/STR6.INV", "../p704_restock/after/ART/STR6.INV")]
# the same two from p704_restock's run folder, p704_buy's beside it as the suite writes them
RESTOCK_SIDE = [("after/ART/STR6.INV", "../../p704_buy/port/after/ART/STR6.INV"),
                ("before/ART/STR6.INV", "after/ART/STR6.INV")]


def spec_rules(pair: dict) -> list[tuple]:
    return [(kind, path, spec, reason) for kind, path, spec, reason, _line in pair["rules"]]


class Ps48To49P704Pairs(unittest.TestCase):
    def test_ps48_the_copies_are_sj_decomps(self):
        for name in P704_PORT_COPIES:
            with self.subTest(name):
                port = (PORT_SCENARIOS / f"{name}.txt").read_bytes()
                self.assertTrue(port)
                orig = ORIG_SCENARIOS / f"{name}.txt"
                if not orig.is_file():
                    self.skipTest(f"{orig} not found")
                self.assertEqual(orig.read_bytes(), port)
                recorded = RECORDED_P704 / name
                if _tools() is None or not (recorded / "meta.json").is_file():
                    self.skipTest(f"SJ_decomp's tools or {recorded} not found")
                ps = _load_driver(self, f"port_scenario_ps48_{name}")
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                meta = json.loads((recorded / "meta.json").read_text(encoding="utf-8"))
                self.assertEqual(meta["script_sha256"], sc["sha256"])
                self.assertEqual(recorded, ps.load_orig(recorded, sc).folder)
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", ps.suite_scenarios()[name])  # the copy hides SJ_decomp's

    def test_ps49_the_restock_pairs_are_checked_from_the_restocks_run(self):
        tools = _tools()
        if tools is None or not (ORIG_SCENARIOS / "p704_buy.expect").is_file():
            self.skipTest("SJ_decomp's tools or its p704_buy.expect not found")
        sd = tools[1]
        orig = sd.load_spec(str(ORIG_SCENARIOS / "p704_buy.expect"))
        buy = sd.load_spec(str(PORT_SCENARIOS / "p704_buy.expect"))
        restock = sd.load_spec(str(PORT_SCENARIOS / "p704_restock.expect"))
        self.assertFalse((ORIG_SCENARIOS / "p704_restock.expect").exists())
        self.assertEqual(("traces/p704/p704_buy", None, None), (orig["run"], buy["run"], restock["run"]))
        self.assertEqual(orig["files"], buy["files"])
        moved = [p for p in orig["pairs"] if "../p704_restock/" in p["a"] + p["b"]]
        kept = [p for p in orig["pairs"] if p not in moved]
        self.assertEqual(RESTOCK_PAIRS, [(p["a"], p["b"]) for p in moved])
        self.assertEqual(3, len(kept))
        # p704_buy keeps SJ_decomp's other pairs, rule for rule
        self.assertEqual([(p["a"], p["b"], spec_rules(p)) for p in kept],
                         [(p["a"], p["b"], spec_rules(p)) for p in buy["pairs"]])
        # p704_restock checks the two moved ones, rule for rule, from its own run folder
        self.assertEqual(RESTOCK_SIDE, [(p["a"], p["b"]) for p in restock["pairs"]])
        self.assertEqual([spec_rules(p) for p in moved], [spec_rules(p) for p in restock["pairs"]])
        ps = _load_driver(self, "port_scenario_ps49")
        # port_scenario.run's default --out, which --suite uses: <REPO>/tmp/oracle/<name>/port
        restock_dir = ps.REPO / "tmp" / "oracle" / "p704_restock" / "port"
        self.assertEqual((ps.REPO / "tmp" / "oracle" / "p704_buy" / "port").resolve(),
                         (restock_dir / "../../p704_buy/port").resolve())
        names = list(ps.suite_scenarios())  # --suite's order: p704_buy's run is written first
        self.assertLess(names.index("p704_buy"), names.index("p704_restock"))
        # files: the original's own changes, every one matched and every pattern used
        recorded = RECORDED_P704 / "p704_restock" / "meta.json"
        if not recorded.is_file():
            self.skipTest(f"{recorded} not found")
        changes = json.loads(recorded.read_text(encoding="utf-8"))["sandbox"]["changes"]
        self.assertEqual(([], []), sd.files_check(restock["files"], changes))
        self.assertEqual((["DEFAULT.PIM"], []), sd.files_check(restock["files"], changes + [{"path": "DEFAULT.PIM"}]))
        # the purchase alone between the two runs, both ways
        purchase = restock["pairs"][0]["rules"]
        self.assertEqual(1, len(sd.check_pair(purchase, [("fields.lines[0].count", 26, 25)])["ok"]))
        self.assertEqual(1, len(sd.check_pair(purchase, [("fields.lines[0].count", 26, 24)])["wrong"]))
        self.assertEqual(1, len(sd.check_pair(purchase, [("fields.lines[1].count", 4, 3)])["unexpected"]))


# -- [DR-1.0.1 #287] the C9 oracle sweep's classify: port_shopping's navigator (CP_287 R-1, §7 F-1, row PS-50) --------
OLD_PORT_SHOPPING_SHA = "805e24c2eeb473d0ea0741b99e80a8fe68448e9a663816bc152f2bffd0c73495"  # the recording that missed


class Ps50PortShopping(unittest.TestCase):
    def test_ps50_sj_decomps_with_the_navigator(self):
        tools = _tools()
        orig_path = ORIG_SCENARIOS / "port_shopping.txt"
        if tools is None or not orig_path.is_file():
            self.skipTest(f"SJ_decomp's tools or {orig_path} not found")
        dt = tools[0]
        port_path = PORT_SCENARIOS / "port_shopping.txt"
        port, orig = dt.load_scenario(str(port_path)), dt.load_scenario(str(orig_path))
        self.assertEqual(orig["steps"], port["steps"])  # SJ_decomp's keys and waits, the docking's until included
        self.assertEqual([], orig["fields"])
        self.assertEqual([C9_NAV], port["fields"])  # p704_buy's navigator line alone
        self.assertEqual(P704_NAV, C9_NAV)
        for key in sorted(set(port) | set(orig)):
            if key not in NOT_COMPARED + ("fields",):
                self.assertEqual(orig.get(key), port.get(key), key)
        self.assertEqual([], port["collect"])
        pressed = [args[0] for op, args in port["steps"] if op in ("key", "keydown", "keyup")]
        self.assertEqual([], [k for k in pressed if k in KEYPAD_KEYS])  # CP_197 §6 R-3
        # its lines are SJ_decomp's but comments and the navigator's two lines
        code = [ln for ln in port_path.read_text(encoding="utf-8").splitlines() if not ln.startswith("#")]
        orig_code = [ln for ln in orig_path.read_text(encoding="utf-8").splitlines() if not ln.startswith("#")]
        self.assertEqual(orig_code, [ln for ln in code if not ln.startswith("field ")])
        self.assertEqual(["field S3.PTY trailer.position_level[4] 10"], [ln for ln in code if ln.startswith("field ")])
        ps = _load_driver(self, "port_scenario_ps50")
        sc = ps.load_scenario(port_path)
        self.assertNotEqual(OLD_PORT_SHOPPING_SHA, sc["sha256"])  # a new recording is needed (CP_197 R-6)
        self.assertEqual(OLD_PORT_SHOPPING_SHA, ps.load_scenario(orig_path)["sha256"])
        self.assertEqual(port_path, ps.suite_scenarios()["port_shopping"])  # the copy hides SJ_decomp's
        self.assertTrue((PORT_SCENARIOS / "port_shopping.except").is_file())  # the suite's --except stays
        script = ps.convert(sc, None, ps.find_cut(sc))
        self.assertEqual(["orbit", "taxes", "port", "shopper", "buy_list", "bought", "wages", "orbit_again",
                          "left_orbit"], script.shot_names())
        self.assertEqual("start SF3 3", script.start)


# -- [DR-1.0.1 #323] C10's scenarios (TA-1.0.1.10 §4.12, §8, AD-14; CP_323 §2 D-6-D-10, §4 PS-5, PS-51-PS-55) --------
C10_SCENARIOS = ("boarding", "dungeon")
TRACED_BOARDING = SJD / "traces" / "p701" / "boarding"
TRACED_DUNGEON = SJD / "traces" / "p701" / "dungeon"
C10_TRACED = {"boarding": TRACED_BOARDING, "dungeon": TRACED_DUNGEON}
# the collect header's five globs, in order: GD:PD-2's pair takes the original's TTEMP.CRW (CP_323 D-7);
# [DR-1.0.1 #348] then what SF3 writes after the exec: board_result_apply's two files and start mode 2's TEMP.*
# (TA-1.0.1.11 §4.8; CP_348 D-2)
C10_COLLECT = ["BOARD.CRW", "OPCREW.CRW", "TTEMP.CRW", "DEFAULT.PIM", "CREW.PIM", "DEFAULT.CRW", "DEFAULT.PTY",
               "TEMP.*"]
# C2:AD-14's five in the traced OTC run's first-execution order (CP_323 P-2)
C10_LISTS = ["list_init", "list_insert", "list_is_last", "list_remove", "list_find_name"]
# TA-1.0.1.10 §4.12 (CP_323 D-6); [DR-1.0.1 #348] sf3_main, the SF3 run's entry (CP_348 D-3)
C10_EXCEPT_NAMES = ["main", "otc_main", "sf3_main", "gui_deinit"] + C10_LISTS
# the port's changes (CP_323 P-1, D-9); [DR-1.0.1 #348] and start mode 2's deletes (TA-1.0.1.11 AD-5; CP_348 D-4)
C10_FILES = ["BOARD.CRW", "CREW.PIM", "DEFAULT.PIM", "OPCREW.CRW", "TEMP.GSF", "TEMP.PTY", "TEMP.SFI"]
C10_PAIRS = [("../orig/after/BOARD.CRW", "after/BOARD.CRW"), ("../orig/after/CREW.PIM", "after/CREW.PIM"),
             ("../orig/after/DEFAULT.PIM", "after/DEFAULT.PIM"), ("../orig/after/TTEMP.CRW", "after/OPCREW.CRW"),
             ("../orig/after/DEFAULT.CRW", "after/DEFAULT.CRW"), ("../orig/after/DEFAULT.PTY", "after/DEFAULT.PTY")]
# [DR-1.0.1 #348] GD:PD-3's fields (D3's list), each allowed: a sailor's record (DEFAULT.CRW) and an officer's
# (DEFAULT.PTY) (CP_348 D-4)
PD3_FIELDS = ["spell_lock", "ai", "ac_bonus", "save_bonus[*]", "thac0"]
PD3_SAILOR = [("allow", f"records[*].{f}", None) for f in PD3_FIELDS + ["hp_max"]]
PD3_OFFICER = [("allow", f"records[*].{f}", None) for f in PD3_FIELDS + ["item_ids[*]"]]
PD6_FLAGS = [("change", "records[*].flags", ("values", 0, 64))]
PD6_QUANTITY = [("change", "records[*].quantity", ("delta", 1, 9))]
C10_STARTS = {"boarding": "start OTC 1 1 0", "dungeon": "start OTC 1 99 100"}
C10_STEPS = {"boarding": 32, "dungeon": 38}
C10_SHOTS = {"boarding": ["deck", "turns", "more_turns", "disengage", "back_in_sf3"],
             "dungeon": ["citadel", "turns", "more_turns", "back_in_sf3"]}


class Ps51To55C10Scenarios(unittest.TestCase):
    rows: dict[str, list[dict]] = {}
    layers: dict[str, dict] = {}

    def test_ps51_the_except_lists(self):
        self.assertEqual(9, len(C10_EXCEPT_NAMES))  # [DR-1.0.1 #348] with sf3_main
        for name in C10_SCENARIOS:
            with self.subTest(name):
                path = PORT_SCENARIOS / f"{name}.except"
                self.assertEqual(C10_EXCEPT_NAMES, except_names(path))
                self.assertEqual([], except_problems(path, C10_EXCEPT_NAMES))
                text = path.read_text(encoding="utf-8")
                self.assertTrue(text.endswith("list_find_name\n"))
                with tempfile.TemporaryDirectory() as tmp:
                    copy = pathlib.Path(tmp, f"{name}.except")
                    copy.write_text(text.replace("list_find_name\n", ""), encoding="utf-8")
                    self.assertEqual(["list_find_name missing"], except_problems(copy, C10_EXCEPT_NAMES))
                    # [DR-1.0.1 #348] sf3_main is listed now (CP_348 D-3): dropped it is missing, game_run stray
                    self.assertEqual(1, text.count("\nsf3_main\n"))
                    copy.write_text(text.replace("\nsf3_main\n", "\n"), encoding="utf-8")
                    self.assertEqual(["sf3_main missing"], except_problems(copy, C10_EXCEPT_NAMES))
                    copy.write_text(text + "game_run\n", encoding="utf-8")
                    self.assertEqual(["game_run not AD-12's"], except_problems(copy, C10_EXCEPT_NAMES))

    def _rows(self, name: str) -> dict[str, list[str]]:
        """{exe: the traced run's game-layer names in first-execution order}."""
        traced = C10_TRACED[name]
        if _tools() is None or not (traced / "hits.tsv.gz").is_file():
            self.skipTest(f"SJ_decomp's tools or {traced} not found")
        if name not in Ps51To55C10Scenarios.rows:  # trace_map.py takes a while: once for the class
            ps = _load_driver(self, f"port_scenario_ps52_{name}")
            rows = ps.trace_map_functions(traced)
            Ps51To55C10Scenarios.rows[name] = rows
            Ps51To55C10Scenarios.layers[name] = ps.load_layers({r["exe"] for r in rows})
        by_exe: dict[str, list[str]] = {}
        for r in game_rows(self.rows[name], self.layers[name]):
            by_exe.setdefault(r["exe"], []).append(r["name"])
        return by_exe

    def test_ps52_derived_from_the_traced_runs(self):
        for name in C10_SCENARIOS:
            with self.subTest(name):
                by_exe = self._rows(name)
                self.assertEqual(["OTC", "SF3"], sorted(by_exe))
                otc, sf3 = by_exe["OTC"], by_exe["SF3"]
                self.assertIn("main", otc)
                self.assertIn("gui_deinit", otc)
                self.assertEqual(C10_LISTS, [n for n in otc if n in C10_LISTS])
                self.assertEqual(["main"] + C10_LISTS[:4], [n for n in sf3 if n == "main" or n in C10_LISTS])
                self.assertNotIn("gui_deinit", sf3)
                for run in (otc, sf3):
                    self.assertNotIn("otc_main", run)
                    self.assertNotIn("sf3_main", run)
                # [DR-1.0.1 #348] the port's two entries, OTC's and SF3's, follow the original's main (CP_348 D-3)
                self.assertEqual(["main", "otc_main", "sf3_main", "gui_deinit"] + [n for n in otc if n in C10_LISTS],
                                 except_names(PORT_SCENARIOS / f"{name}.except"))

    def test_ps53_sj_decomps_steps_with_the_collect(self):
        tools = _tools()
        if tools is None or not ORIG_SCENARIOS.is_dir():
            self.skipTest(f"SJ_decomp's tools or {ORIG_SCENARIOS} not found")
        dt = tools[0]
        for name in C10_SCENARIOS:
            with self.subTest(name):
                port_path = PORT_SCENARIOS / f"{name}.txt"
                port = dt.load_scenario(str(port_path))
                orig = dt.load_scenario(str(ORIG_SCENARIOS / f"{name}.txt"))
                self.assertEqual(C10_STEPS[name], len(port["steps"]))
                self.assertEqual([], orig["collect"])
                self.assertEqual(8, len(C10_COLLECT))  # [DR-1.0.1 #348] C10's five and SF3's three (CP_348 D-2)
                self.assertEqual(C10_COLLECT, port["collect"])
                self.assertEqual([], scenario_problems(port, orig, C10_COLLECT))
                self.assertEqual(("quit", []), port["steps"][-1])
                text = port_path.read_text(encoding="utf-8")
                self.assertTrue(text.endswith("\nquit\n"))
                with tempfile.TemporaryDirectory() as tmp:
                    copy = pathlib.Path(tmp, f"{name}.txt")
                    copy.write_text(text[:-len("quit\n")], encoding="utf-8")
                    self.assertEqual([f"steps differ at step {C10_STEPS[name]}"],
                                     scenario_problems(dt.load_scenario(str(copy)), orig, C10_COLLECT))
                    self.assertEqual(1, text.count(" TEMP.*\n"))  # [DR-1.0.1 #348] the collect's last glob
                    copy.write_text(text.replace(" TEMP.*\n", "\n"), encoding="utf-8")
                    problems = scenario_problems(dt.load_scenario(str(copy)), orig, C10_COLLECT)
                    self.assertEqual(1, len(problems))
                    self.assertTrue(problems[0].startswith("collect is"))
                # its lines are SJ_decomp's but comments and the collect line
                code = [ln for ln in text.splitlines() if not ln.startswith("#")]
                orig_text = (ORIG_SCENARIOS / f"{name}.txt").read_text(encoding="utf-8")
                self.assertEqual([ln for ln in orig_text.splitlines() if not ln.startswith("#")],
                                 [ln for ln in code if not ln.startswith("collect ")])

    def test_ps54_the_expect_files(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        sd = tools[1]
        for name in C10_SCENARIOS:
            with self.subTest(name):
                spec = sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(C10_FILES, spec["files"])
                self.assertEqual(C10_PAIRS, [(p["a"], p["b"]) for p in spec["pairs"]])
                # [DR-1.0.1 #348] six pairs, the last board_result_apply's DEFAULT.PTY (CP_348 D-4)
                self.assertEqual(6, len(spec["pairs"]))
                self.assertEqual(("../orig/after/TTEMP.CRW", "after/OPCREW.CRW"),
                                 (spec["pairs"][3]["a"], spec["pairs"][3]["b"]))
                self.assertEqual(("../orig/after/DEFAULT.PTY", "after/DEFAULT.PTY"),
                                 (spec["pairs"][-1]["a"], spec["pairs"][-1]["b"]))
                rules = [[(kind, path, value) for kind, path, value, _reason, _line in p["rules"]]
                         for p in spec["pairs"]]
                self.assertEqual([[], PD6_FLAGS, PD6_QUANTITY, [], PD3_SAILOR, PD3_OFFICER], rules)
                self.assertEqual(6, len(PD3_SAILOR))
                crw, pty = spec["pairs"][4]["rules"], spec["pairs"][5]["rules"]
                for pd3 in (crw, pty):  # a field of D3's list is allowed, a fight result is not
                    self.assertEqual(1, len(sd.check_pair(pd3, [("records[2].thac0", 18, 20)])["allowed"]))
                    self.assertEqual(1, len(sd.check_pair(pd3, [("records[0].save_bonus[4]", 0, 2)])["allowed"]))
                    self.assertEqual(1, len(sd.check_pair(pd3, [("records[0].hp", 9, 4)])["unexpected"]))
                    self.assertEqual([], sd.check_pair(pd3, [])["missing"])  # allow: equal in both is no problem
                self.assertEqual(1, len(sd.check_pair(crw, [("records[5].hp_max", 0, 7)])["allowed"]))
                self.assertEqual(1, len(sd.check_pair(pty, [("records[5].hp_max", 0, 7)])["unexpected"]))
                self.assertEqual(1, len(sd.check_pair(pty, [("records[0].item_ids[3]", 0, 52)])["allowed"]))
                self.assertEqual(1, len(sd.check_pair(crw, [("records[0].item_ids[3]", 0, 52)])["unexpected"]))
                flags, quantity = spec["pairs"][1]["rules"], spec["pairs"][2]["rules"]
                self.assertEqual(1, len(sd.check_pair(flags, [("records[3].flags", 0, 64)])["ok"]))
                self.assertEqual(1, len(sd.check_pair(flags, [("records[3].flags", 0, 65)])["wrong"]))
                self.assertEqual(1, len(sd.check_pair(flags, [])["missing"]))
                self.assertEqual(1, len(sd.check_pair(quantity, [("records[0].quantity", 10, 19)])["ok"]))
                self.assertEqual(1, len(sd.check_pair(quantity, [("records[0].quantity", 10, 20)])["wrong"]))
                self.assertEqual(1, len(sd.check_pair(quantity, [("records[0].quantity", 10, 10)])["wrong"]))
                self.assertEqual(1, len(sd.check_pair(quantity, [("records[0].charges", 1, 0)])["unexpected"]))
                self.assertEqual(1, len(sd.check_pair(spec["pairs"][3]["rules"],
                                                      [("records[0].hp", 9, 0)])["unexpected"]))
                # files: the port's seven, exactly ([DR-1.0.1 #348] with the deleted TEMP.*); a write of DEFAULT.CRW
                # (the port's board_result_apply leaves it as it was: CP_348 P-3) or a TTEMP.CRW left over is a problem
                port = [{"path": n} for n in C10_FILES]
                self.assertEqual(7, len(port))
                self.assertEqual(([], []), sd.files_check(spec["files"], port))
                self.assertEqual((["DEFAULT.CRW"], []), sd.files_check(spec["files"], port + [{"path": "DEFAULT.CRW"}]))
                self.assertEqual((["TTEMP.CRW"], []), sd.files_check(spec["files"], port + [{"path": "TTEMP.CRW"}]))
                self.assertEqual(([], ["TEMP.SFI"]), sd.files_check(spec["files"], port[:-1]))

    def test_ps55_the_driver_converts_both(self):
        if _tools() is None or not ORIG_SCENARIOS.is_dir():
            self.skipTest("SJ_decomp's tools not found")
        ps = _load_driver(self, "port_scenario_ps55")
        self.assertFalse(any(key[0] == "OTC" for key in ps.STARTUP_WAITS))  # AD-14: no OTC start-up wait
        for name in C10_SCENARIOS:
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None)
                self.assertTrue(script.lines())
                self.assertEqual(C10_STARTS[name], script.start)
                self.assertEqual(C10_SHOTS[name], script.shot_names())
                self.assertEqual("back_in_sf3", script.shot_names()[-1])
                ops = {line.split()[2] for line in script.lines() if line.startswith("at ")}
                self.assertNotIn("wait", ops)
                self.assertNotIn("collect", ops)
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", ps.suite_scenarios()[name])  # the copy hides SJ_decomp's


# -- [DR-1.0.1 #325] the C10 oracle sweep's variants (TA-1.0.1.10 §8, AD-14; CP_325 D-4-D-8, §4 PS-56-PS-59) ----------
# name: its step count; its shots in order
C10_VARIANTS = {
    "otc_panels": (143, ["deck", "enemy_info", "walked", "back", "nory", "prefs", "parley", "demand", "sheet",
                         "squad", "no_items", "spells", "cursor", "no_target", "quick", "moved", "bump", "blow",
                         "moran"]),
    "otc_round": (76, ["deck", "nory", "moran", "loric", "loric_turn", "sopa", "sopa_heal", "grog", "grendal",
                       "tester", "aeron", "lay_on_hands", "crew0", "r1", "r2", "r3", "r4", "r5"]),
    "otc_items": (50, ["deck", "nory", "nory_items", "nory_target", "missile", "moran", "moran_items", "potion",
                       "melcar_items", "melcar_target", "fireball", "loric", "loric_items", "haste"]),
}
# otc_items' item fixtures (D-8): (officer, slot, ITEMS.ITM id, charges or None, effects[0].effect); the PIM record
# is officer x 16 + slot (SJ:formats/PIM.md's 16 per officer)
C10_ITEMS = [(5, 5, 83, 40, 4), (3, 5, 88, 1, 1), (4, 5, 63, 40, 2), (2, 8, 93, None, 14)]
LIGHTNING_FROST = (120, 121, 123)  # WAND OF FROST (GD:PD-91), WAND OF LIGHTNING, JAVELIN OF LIGHTNING (GD:PD-90)
FIGHT_ARROWS = ("up", "down", "left", "right")  # kbd_isr's own with passthrough 0 (SJ:platform/input.md)
CHOOSERS = {"u": "enter", "c": "x"}  # USE's "NO USABLE ITEMS" box and CAST's list, each closed (passthrough 7 inside)


def c10_item_fields() -> list[tuple]:
    out = []
    for officer, slot, item, charges, _effect in C10_ITEMS:
        rec = officer * 16 + slot
        out.append(("DEFAULT.PIM", f"records[{rec}].id", item))
        if charges is not None:
            out.append(("DEFAULT.PIM", f"records[{rec}].charges", charges))
        out.append(("DEFAULT.PTY", f"records[{officer}].item_ids[{slot}]", item))
    return out


class Ps56To59C10Variants(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps56_headers(self):
        boarding = self.scenario("boarding")
        for name, (steps, _shots) in C10_VARIANTS.items():
            with self.subTest(name):
                sc = self.scenario(name)
                self.assertEqual(name, sc["name"])
                self.assertEqual(steps, len(sc["steps"]))
                for key in ("exe", "args", "copies", "clock", "nam", "copyprot", "sets"):
                    self.assertEqual(boarding[key], sc[key], key)
                self.assertEqual([], sc["collect"])  # D-5: a quit mid-fight leaves the crew files open
                self.assertEqual(c10_item_fields() if name == "otc_items" else [], sc["fields"])
                self.assertEqual(("run", ["8s"]), sc["steps"][0])
                self.assertEqual(("shot", ["deck"]), sc["steps"][1])
                for ext in ("expect", "except"):
                    self.assertFalse((PORT_SCENARIOS / f"{name}.{ext}").exists(), ext)

    def test_ps57_the_item_fixtures_premises(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        pim = self.sd.fields(str(SANDBOX / "DEFAULT.PIM"))
        pty = self.sd.fields(str(SANDBOX / "DEFAULT.PTY"))
        itm = self.sd.fields(str(SANDBOX / "ART" / "ITEMS.ITM"))
        usable = [i for i in range(256) if f"records[{i}].traits" in itm and itm[f"records[{i}].traits"] & 1]
        self.assertEqual(sorted([item for *_a, item, _c, _e in C10_ITEMS] + list(LIGHTNING_FROST)), usable)
        for officer, slot, item, charges, effect in C10_ITEMS:
            with self.subTest(item):
                rec = officer * 16 + slot
                # the slot is its block's first unused one, after the officer's own items
                self.assertEqual(0, pim[f"records[{rec}].id"])
                self.assertEqual(0, pty[f"records[{officer}].item_ids[{slot}]"])
                self.assertTrue(all(pim[f"records[{officer * 16 + s}].id"] for s in range(slot)))
                own = [pty[f"records[{officer}].item_ids[{s}]"] for s in range(slot)]
                self.assertEqual(own, [pim[f"records[{officer * 16 + s}].id"] for s in range(slot)])
                self.assertEqual([], [i for i in own if i in usable])  # USE lists the fixture's item alone
                self.assertEqual(item, itm[f"records[{item}].id"])
                self.assertEqual(effect, itm[f"records[{item}].effects[0].effect"])
                self.assertEqual(charges or 0, itm[f"records[{item}].charges"])  # the item's own charges
                self.assertNotIn(item, LIGHTNING_FROST)
        # three mages (class_bits 20h) and a cleric (1), each player-controlled in the fight (board_crew_build)
        self.assertEqual([1, 32, 32, 32], [pty[f"records[{o}].class_bits"] for o in (2, 3, 4, 5)])

    def test_ps58_inputs(self):
        for name in C10_VARIANTS:
            with self.subTest(name):
                steps = self.scenario(name)["steps"]
                pressed = [args[0] for op, args in steps if op in ("key", "keydown", "keyup")]
                self.assertTrue(pressed)
                self.assertEqual([], [op for op, _args in steps if op in ("keydown", "keyup", "ctrl", "type")])
                arrows = [k for k in pressed if k in KEYPAD_KEYS]
                self.assertEqual([], [k for k in arrows if k not in FIGHT_ARROWS])
                if name != "otc_panels":
                    self.assertEqual([], arrows)
                # no arrow inside a chooser: each opener's next key closes it
                for opener, closer in CHOOSERS.items():
                    for i, k in enumerate(pressed):
                        if k == opener and name != "otc_items":
                            self.assertEqual(closer, pressed[i + 1], f"{opener} at key {i}")
                # D-6: every END waits at least 3 s: 3 s or 6 s, and otc_round's tail 10 s or 8 s
                for i, (op, args) in enumerate(steps):
                    if (op, args) == ("key", ["e"]):
                        self.assertIn(steps[i + 1], [("run", [f"{t}s"]) for t in (3, 6, 8, 10)], f"step {i + 1}")
                self.assertEqual(("quit", []), steps[-1])
                self.assertEqual("shot", steps[-2][0])

    def test_ps59_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps59")
        for name, (_steps, shots) in C10_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None)
                self.assertTrue(script.lines())
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("start OTC 1 1 0", script.start)
                self.assertTrue(script.provisional)
                self.assertEqual([], script.switches)
                self.assertEqual("quit", script.end_kind)
                ops = {line.split()[2] for line in script.lines() if line.startswith("at ")}
                self.assertNotIn("wait", ops)
                self.assertNotIn("collect", ops)
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", ps.suite_scenarios()[name])


# boarding_paced (CP_325 D-1): boarding's file, each END's wait the variants' (6 s while our squads act, 3 s before a
# waiting figure); [DR-1.0.1 #348] with boarding's back_in_sf3 since C11 (CP_348 D-5)
C10_PACED = "boarding_paced"
C10_PACED_WAITS = ["6s", "3s", "6s", "3s", "3s", "3s", "6s", "3s"]


class Ps60BoardingPaced(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def test_ps60_boardings_steps_paced(self):
        boarding = self.dt.load_scenario(str(PORT_SCENARIOS / "boarding.txt"))
        paced = self.dt.load_scenario(str(PORT_SCENARIOS / f"{C10_PACED}.txt"))
        for key in ("exe", "args", "copies", "clock", "nam", "copyprot", "sets", "collect", "fields"):
            self.assertEqual(boarding[key], paced[key], key)
        self.assertEqual(C10_COLLECT, paced["collect"])
        # boarding's steps but the ENDs' waits; [DR-1.0.1 #348] with its last run and shot, back_in_sf3 (CP_348 D-5)
        tail = [("run", ["3s"]), ("shot", ["back_in_sf3"]), ("quit", [])]
        self.assertEqual(tail, boarding["steps"][-3:])
        self.assertEqual(tail, paced["steps"][-3:])
        expected, ends = [], iter(C10_PACED_WAITS)
        steps = boarding["steps"]
        for i, step in enumerate(steps):
            expected.append(("run", [next(ends)]) if i and steps[i - 1] == ("key", ["e"]) else step)
        self.assertEqual(expected, paced["steps"])
        self.assertIsNone(next(ends, None))  # eight ENDs, each paced
        self.assertFalse((PORT_SCENARIOS / f"{C10_PACED}.except").exists())

    def test_ps60_the_expect_is_boardings(self):
        a = self.sd.load_spec(str(PORT_SCENARIOS / "boarding.expect"))
        b = self.sd.load_spec(str(PORT_SCENARIOS / f"{C10_PACED}.expect"))
        self.assertEqual(a["run"], b["run"])
        self.assertEqual(a["files"], b["files"])
        self.assertEqual([(p["a"], p["b"], [r[:3] for r in p["rules"]]) for p in a["pairs"]],
                         [(p["a"], p["b"], [r[:3] for r in p["rules"]]) for p in b["pairs"]])

    def test_ps60_it_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps60")
        sc = ps.load_scenario(PORT_SCENARIOS / f"{C10_PACED}.txt")
        script = ps.convert(sc, None)
        self.assertEqual("start OTC 1 1 0", script.start)
        # [DR-1.0.1 #348] boarding's five, back_in_sf3 last (CP_348 D-5)
        self.assertEqual(C10_SHOTS["boarding"], script.shot_names())
        self.assertEqual("back_in_sf3", script.shot_names()[-1])
        ops = {line.split()[2] for line in script.lines() if line.startswith("at ")}
        self.assertNotIn("wait", ops)
        self.assertNotIn("collect", ops)
        self.assertEqual(PORT_SCENARIOS / f"{C10_PACED}.txt", ps.suite_scenarios()[C10_PACED])


# -- [DR-1.0.1 #348] C11's scenarios' files (TA-1.0.1.11 §4.8, §8, AD-5, AD-15; CP_348 §2 D-6-D-9, §4 PS-61-PS-65) ------
C11_SCENARIOS = ("ending_hull", "grapple_loot", "loot_snapshot")
# grapple_loot's collect with GD:PD-6's CREW.PIM and every CAPLOG file (GD:AC-8) (CP_348 D-6)
LOOT_COLLECT = ["TEMP.*", "DEFAULT.*", "*.CRW", "CREW.PIM", "OP.CRG", "CAPLOG.*"]
LOOT_FILES = ["BOARD.CRW", "CAPLOG.LOG", "CREW.PIM", "DEFAULT.PIM", "DEFAULT.PTY", "OPCREW.CRW"]  # CP_348 P-1
LOOT_SHOTS = ["combat_panel", "walk", "take_ship", "take_helm", "get_weapons", "get_cargo", "gold", "item", "looted"]
PD4_LOG = [("allow", "fields.text", None)]
# the 18 pairs in order with their rules (CP_348 D-7); None: combat_snapshot.expect's TEMP.GSF rules
LOOT_PAIRS = [
    ("../orig/at_otc/TEMP.GSF", "at_otc/TEMP.GSF", None),
    ("../orig/at_otc/TEMP.PTY", "at_otc/TEMP.PTY", []),
    ("../orig/at_otc/TEMP.SFI", "at_otc/TEMP.SFI", [("allow", "fields.caplog", None)]),
    ("../orig/at_otc/CAPLOG.LOG", "at_otc/CAPLOG.LOG", PD4_LOG),
    ("../orig/at_otc/DEFAULT.CRW", "at_otc/DEFAULT.CRW", []),
    ("../orig/at_otc/DEFAULT.PTY", "at_otc/DEFAULT.PTY", []),
    ("../orig/at_sf3/BOARD.CRW", "at_sf3/BOARD.CRW", []),
    ("../orig/at_sf3/TTEMP.CRW", "at_sf3/OPCREW.CRW", []),
    ("../orig/at_sf3/CREW.PIM", "at_sf3/CREW.PIM", PD6_FLAGS),
    ("../orig/at_sf3/DEFAULT.PIM", "at_sf3/DEFAULT.PIM", PD6_QUANTITY),
    ("../orig/after/BOARD.CRW", "after/BOARD.CRW", []),
    ("../orig/after/TTEMP.CRW", "after/OPCREW.CRW", []),
    ("../orig/after/DEFAULT.CRW", "after/DEFAULT.CRW", PD3_SAILOR),
    ("../orig/after/DEFAULT.PTY", "after/DEFAULT.PTY", PD3_OFFICER),
    ("../orig/after/DEFAULT.PIM", "after/DEFAULT.PIM", PD6_QUANTITY),
    ("../orig/after/CREW.PIM", "after/CREW.PIM", PD6_FLAGS),
    ("../orig/after/DEFAULT.CRG", "after/DEFAULT.CRG", []),
    ("../orig/after/CAPLOG.LOG", "after/CAPLOG.LOG", PD4_LOG),
]
# what the port-side grapple_loot drops after its grapple: loot_snapshot's (TA-1.0.1.11 AD-15; CP_348 D-9)
GRAPPLE_LOOT_SHOTS = ("walk", "take_ship", "take_helm", "get_weapons", "get_cargo", "gold", "item", "looted")
GRAPPLE_LOOT_DROPPED = ([("shot", [n]) for n in GRAPPLE_LOOT_SHOTS]
                        + [("collect-now", ["at_otc"]), ("collect-now", ["at_sf3"])])
# loot_snapshot's header may differ from combat_snapshot's in these alone (CP_348 D-6)
LOOT_NOT_COMPARED = ("name", "steps", "collect", "description", "path", "sha256")
OTC_EXEC = ("until-exe", ["OTC", "max", "30s", "step", "0.25s"])
MODE_4 = ("until", ["SF3", "word", "DGROUP:6648", "==", "4", "max", "20s", "step", "0.25s"])


def loot_wait(step: str, last: str) -> list:
    """[DR-1.0.1 #350] The wait before the loot's first answer: four Z keys, one of which SF3's tick handler may take
    from under the box in place of an answer (CP_350 F-3)."""
    return [("run", [step]), ("key", ["z"])] * 4 + [("run", [last])]


# [DR-1.0.1 #350] SJ's title menu is open: title_menu_tick's count (captain.txt's until)
SJ_TITLE = ("until", ["SJ", "word", "DGROUP:2C84", ">=", "30", "max", "60s", "step", "0.5s"])
# [DR-1.0.1 #350] the sweep's variants (CP_350 D-4-D-7): their start line and shots
C11_VARIANTS = {
    "loot_taken": ("start SF3 3", ["take_ship", "transferred", "take_helm", "replace_helm", "get_weapons", "get_cargo",
                                   "gold", "item", "looted", "saved"]),
    "board_withdraw": ("start OTC 1 1 0", ["deck", "parley", "accepted", "back_in_sf3", "saved"]),
    "ending_finale": ("start SF3 3", ["finale", "finale_scroll", "finale_text"]),
    "ending_crew": ("start OTC 1 1 0", ["deck", "ending", "ending_scroll", "warning"]),
}
DEAD = {"ending_crew": -20, "board_withdraw": 0}  # the dead's hit points: below -15 no round's end bleeds them
# board_withdraw's wounded (record, hp), in DEFAULT.PTY and DEFAULT.CRW and not in S3's
WOUNDED = {"DEFAULT.PTY": [(0, 30), (1, 9), (6, 20)], "DEFAULT.CRW": [(2, 3), (17, 5), (29, 7)]}
P706_SAVE = [("mark", ["save"]), ("key", ["f1"]), ("run", ["1.5s"]), ("key", ["s"]), ("run", ["3s"]),
             ("key", ["f"]), ("run", ["1s"]), ("ctrl", ["x"]), ("type", ["p706"]), ("run", ["1s"]),
             ("key", ["enter"]), ("run", ["1s"]), ("key", ["o"]), ("run", ["6s"]), ("shot", ["saved"]), ("quit", [])]
SFI_SAILOR = [(k, p.replace("records", "fields.crew"), v) for k, p, v in PD3_SAILOR]
SFI_PIMS = [("change", "fields.crew_items[*].flags", ("values", 0, 64)),
            ("change", "fields.party_items[*].quantity", ("delta", 1, 9))]
GSF_POINTERS = [("allow", "fields.game.ship.party", None), ("allow", "fields.game.ship.weapons", None)]
GSF_ENEMY = [("allow", "fields.game.enemy.weapons", None), (*PD75_SPRITE_TOP, None)]
# [DR-1.0.1 #350] classify, CP_350 F-1, F-2: the crew's AC, and the enemy's cargo taken (OP.CRG's three records)
TAKEN_AC = [("change", "fields.game.crew_ac", ("values", 3, 7))]
TAKEN = [("ELM", 80), ("PINE", 80), ("LIMESTONE", 10)]
TAKEN_CARGO = ([("change", f"fields.cargo[{i}].{field}", ("values", None, v)) for i, record in enumerate(TAKEN, 3)
                for field, v in zip(("name", "quantity"), record)]
               + [("allow", f"fields.cargo[{i}].*", None) for i in (3, 4, 5)])
NAM_TAIL = ("DEFAULT.NAM", "DEFAULT.NAM", [("allow", "fields.name_tail", None)])
# each .expect: its changed files, then its pairs (the original's, the port's, the rules but the noise sets)
C11_EXPECTS = {
    "loot_taken": (LOOT_FILES + ["DEFAULT.CRG", "DEFAULT.NAM", "OP.CRG", "P706.GSF", "P706.PTY", "P706.SFI"], [
        NAM_TAIL,
        ("OP.CRG", "OP.CRG", [("change", "count", ("values", 3, 0)), ("allow", "records[*]*", None)]),  # GD:PD-57
        ("P706.GSF", "P706.GSF", GSF_POINTERS + [("allow", "fields.game.enemy.party", None)] + GSF_ENEMY
         + TAKEN_AC),
        ("P706.PTY", "P706.PTY", PD3_OFFICER),
        ("P706.SFI", "P706.SFI", SFI_SAILOR + SFI_PIMS + [("allow", "fields.caplog", None)] + TAKEN_CARGO)]),
    "board_withdraw": (C10_FILES + ["DEFAULT.NAM", "DEFAULT.PTY", "P706.GSF", "P706.PTY", "P706.SFI"], [
        NAM_TAIL,
        ("TTEMP.CRW", "OPCREW.CRW", []),  # GD:PD-2
        ("P706.GSF", "P706.GSF", GSF_POINTERS),
        ("P706.PTY", "P706.PTY", PD3_OFFICER),
        ("P706.SFI", "P706.SFI", SFI_SAILOR + [("allow", "fields.opcrew*", None)] + SFI_PIMS)]),
    "ending_finale": (["DEFAULT.NAM", "TORIL_FN.GSF", "TORIL_FN.PTY", "TORIL_FN.SFI"], [
        NAM_TAIL,
        ("TORIL_FN.GSF", "TORIL_FN.GSF", GSF_POINTERS + GSF_ENEMY),
        ("TORIL_FN.PTY", "TORIL_FN.PTY", []),
        ("TORIL_FN.SFI", "TORIL_FN.SFI", [])]),
}


def rules_of(pair: dict) -> list[tuple]:
    return [(kind, path, value) for kind, path, value, _reason, _line in pair["rules"]]


def loot_steps(combat_snapshot: dict, grapple_loot: dict) -> list:
    """loot_snapshot's steps as CP_348 D-6 builds them: combat_snapshot's start and first shot, one GRAPPLE, then
    SJ_decomp's grapple_loot from its exec of OTC on. [DR-1.0.1 #350] The wait after mode 4 is loot_wait's."""
    head = combat_snapshot["steps"][:4]
    assert head == S3_START + [("run", ["2s"]), ("shot", ["combat_panel"])], head
    tail = grapple_loot["steps"][grapple_loot["steps"].index(OTC_EXEC):]
    at = tail.index(MODE_4) + 1
    assert tail[at] == ("run", ["4s"]), tail[at]
    tail[at:at + 1] = loot_wait("0.5s", "1s")
    return head + [("mark", ["grapple"]), ("key", ["g"])] + tail


class Ps61To65C11Scenarios(unittest.TestCase):
    def setUp(self):
        tools = _tools()
        if tools is None or not ORIG_SCENARIOS.is_dir():
            self.skipTest(f"SJ_decomp's tools or {ORIG_SCENARIOS} not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps61_loot_snapshots_header_and_steps(self):
        sc, cs = self.scenario("loot_snapshot"), self.scenario("combat_snapshot")
        self.assertEqual("loot_snapshot", sc["name"])
        for key in sorted(set(sc) | set(cs)):
            if key not in LOOT_NOT_COMPARED:
                self.assertEqual(cs[key], sc[key], key)
        self.assertEqual(480, len(sc["fields"]))
        self.assertEqual(("P705.PTY", "header.encounter_crew", 40), sc["fields"][-1])
        self.assertEqual(LOOT_COLLECT, sc["collect"])
        self.assertNotEqual(cs["description"], sc["description"])
        gl = self.dt.load_scenario(str(ORIG_SCENARIOS / "grapple_loot.txt"))
        want = loot_steps(cs, gl)
        self.assertEqual(want, sc["steps"])
        self.assertEqual(1, sc["steps"].count(("key", ["g"])))
        self.assertEqual([("shot", ["looted"]), ("quit", [])], sc["steps"][-2:])
        self.assertEqual(["at_otc", "at_sf3"], [args[0] for op, args in sc["steps"] if op == "collect-now"])
        self.assertEqual(len(gl["steps"]) - gl["steps"].index(OTC_EXEC) + 6 + 8, len(sc["steps"]))
        # a second GRAPPLE, or a dropped collect-now, breaks the equality
        text = (PORT_SCENARIOS / "loot_snapshot.txt").read_text(encoding="utf-8")
        self.assertEqual(1, text.count("\nkey g\n"))
        self.assertEqual(1, text.count("\ncollect-now at_sf3\n"))
        with tempfile.TemporaryDirectory() as tmp:
            copy = pathlib.Path(tmp, "loot_snapshot.txt")
            for changed in (text.replace("\nkey g\n", "\nkey g\nkey g\n"),
                            text.replace("\ncollect-now at_sf3\n", "\n")):
                copy.write_text(changed, encoding="utf-8")
                self.assertNotEqual(want, self.dt.load_scenario(str(copy))["steps"])

    def test_ps62_loot_snapshots_expect(self):
        spec = self.sd.load_spec(str(PORT_SCENARIOS / "loot_snapshot.expect"))
        cs = self.sd.load_spec(str(PORT_SCENARIOS / "combat_snapshot.expect"))
        self.assertIsNone(spec["run"])
        self.assertEqual(LOOT_FILES, spec["files"])
        self.assertEqual(18, len(spec["pairs"]))
        self.assertEqual([(a, b) for a, b, _r in LOOT_PAIRS], [(p["a"], p["b"]) for p in spec["pairs"]])
        self.assertEqual(("../orig/at_otc/TEMP.GSF", "at_otc/TEMP.GSF"), (spec["pairs"][0]["a"], spec["pairs"][0]["b"]))
        self.assertEqual("after/CAPLOG.LOG", spec["pairs"][-1]["b"])
        # GD:PD-2: the original's TTEMP.CRW against the port's OPCREW.CRW at at_sf3 and after; none at at_otc
        self.assertEqual(["at_sf3/OPCREW.CRW", "after/OPCREW.CRW"],
                         [p["b"] for p in spec["pairs"] if p["a"].endswith("/TTEMP.CRW")])
        self.assertEqual([], [p for p in spec["pairs"] if "OPCREW.CRW" in p["b"] and p["b"].startswith("at_otc/")])
        gsf = next(rules_of(p) for p in cs["pairs"] if p["b"] == "after/TEMP.GSF")
        self.assertTrue(gsf)
        want = [gsf if rules is None else rules for _a, _b, rules in LOOT_PAIRS]
        self.assertEqual(want, [rules_of(p) for p in spec["pairs"]])
        # files: the port's six; the original's leftovers or a CAPLOG.TMP left over are problems
        port = [{"path": n} for n in LOOT_FILES]
        self.assertEqual(([], []), self.sd.files_check(spec["files"], port))
        for stray in ("TEMP.GSF", "TTEMP.CRW", "CAPLOG.TMP"):
            with self.subTest(stray):
                self.assertEqual(([stray], []), self.sd.files_check(spec["files"], port + [{"path": stray}]))
        self.assertEqual(([], ["BOARD.CRW"]), self.sd.files_check(spec["files"], port[1:]))

    def test_ps63_ending_hull(self):
        sc = self.scenario("ending_hull")
        self.assertEqual(("ending_hull", "SF3", "6384548 3", "S3", DEFAULT_CLOCK),
                         (sc["name"], sc["exe"], sc["args"], sc["nam"], sc["clock"]))
        self.assertEqual([], sc["copies"])
        self.assertEqual([("S3.GSF", "fields.game.ship.hull", 0)], sc["fields"])
        self.assertEqual([], sc["collect"])
        self.assertIsNone(sc["copyprot"])
        self.assertEqual(S3_START, sc["steps"][:2])
        for ext in ("expect", "except"):
            self.assertFalse((PORT_SCENARIOS / f"ending_hull.{ext}").exists(), ext)
        ps = _load_driver(self, "port_scenario_ps63")
        script = ps.convert(ps.load_scenario(PORT_SCENARIOS / "ending_hull.txt"), None)
        self.assertTrue(script.lines())
        self.assertEqual("start SF3 3", script.start)
        self.assertEqual(["ending", "ending_scroll", "title_menu"], script.shot_names())
        self.assertEqual([["SJ", "max", "120s", "step", "0.5s"]], [a for op, a in sc["steps"] if op == "until-exe"])
        # [DR-1.0.1 #350] SJ's opening skipped, as captain.txt skips it (CP_350 D-2)
        captain = self.scenario("captain")["steps"]
        skip = captain[:captain.index(("shot", ["title_menu"])) + 1]
        self.assertEqual(3, skip.count(("key", ["space"])))
        self.assertEqual(SJ_TITLE, skip[-2])
        at = sc["steps"].index(("until-exe", ["SJ", "max", "120s", "step", "0.5s"]))
        self.assertEqual(skip + [("quit", [])], sc["steps"][at + 1:])
        self.assertEqual("quit", script.end_kind)

    def test_ps64_grapple_loots_port_side_file(self):
        full = self.dt.load_scenario(str(ORIG_SCENARIOS / "grapple_loot.txt"))
        port = self.scenario("grapple_loot")
        self.assertTrue(port["steps"])
        orig = {**full, "steps": [s for s in full["steps"] if s not in GRAPPLE_LOOT_DROPPED]}
        self.assertEqual([], scenario_problems(port, orig, full["collect"]))
        self.assertEqual(len(full["steps"]) - 10, len(port["steps"]))
        traced_from = full["steps"].index(("trace", ["on"]))
        for step in GRAPPLE_LOOT_DROPPED:
            with self.subTest(step):
                self.assertEqual(1, full["steps"].count(step))
                self.assertGreater(full["steps"].index(step), traced_from)
        self.assertEqual(["encounter", "stopped", "in_range"], [a[0] for op, a in port["steps"] if op == "shot"])
        self.assertEqual([], [op for op, _a in port["steps"] if op == "collect-now"])
        # the schedule is SJ_decomp's without the dropped lines: a shot or a collect takes no time
        ps = _load_driver(self, "port_scenario_ps64")
        port_sc = ps.load_scenario(PORT_SCENARIOS / "grapple_loot.txt")
        orig_sc = ps.load_scenario(ORIG_SCENARIOS / "grapple_loot.txt")
        a = ps.convert(port_sc, None, ps.find_cut(port_sc))
        b = ps.convert(orig_sc, None, ps.find_cut(orig_sc))
        dropped = {f" shot {n}" for n in GRAPPLE_LOOT_SHOTS} | {" collect at_otc", " collect at_sf3"}

        def kept(lines: list[str]) -> list[str]:
            return [s for s in lines if not any(s.endswith(d) for d in dropped)]

        self.assertTrue(a.lines())
        self.assertEqual(len(b.lines()) - 10, len(a.lines()))
        self.assertEqual(kept(b.lines()), a.lines())
        self.assertEqual((b.end, b.end_kind, b.cut), (a.end, a.end_kind, a.cut))
        self.assertEqual(PORT_SCENARIOS / "grapple_loot.txt", ps.suite_scenarios()["grapple_loot"])
        for ext in ("expect", "except"):
            self.assertFalse((PORT_SCENARIOS / f"grapple_loot.{ext}").exists(), ext)

    def test_ps65_loot_snapshot_converts(self):
        ps = _load_driver(self, "port_scenario_ps65")
        sc = ps.load_scenario(PORT_SCENARIOS / "loot_snapshot.txt")
        script = ps.convert(sc, None, ps.find_cut(sc))
        self.assertTrue(script.lines())
        self.assertEqual("start SF3 3", script.start)
        self.assertEqual(LOOT_SHOTS, script.shot_names())
        self.assertEqual("looted", script.shot_names()[-1])
        ops = [line.split()[2:] for line in script.lines() if line.startswith("at ")]
        self.assertEqual([["collect", "at_otc"], ["collect", "at_sf3"]], [o for o in ops if o[0] == "collect"])
        self.assertEqual([], [s for s in script.lines() if s.startswith("wait ") or " wait " in s])  # no orig
        self.assertEqual("quit", script.end_kind)
        suite = ps.suite_scenarios()
        for name in C11_SCENARIOS:
            with self.subTest(name):
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", suite[name])


class Ps66To70C11Variants(unittest.TestCase):
    """[DR-1.0.1 #350]"""

    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def same_header(self, name: str, base: dict, *but: str) -> None:
        sc = self.scenario(name)
        self.assertEqual(name, sc["name"])
        for key in sorted(set(base) | set(sc)):
            if key not in ("name", "steps", "description", "path", "sha256", *but):
                self.assertEqual(base[key], sc[key], f"{name}: {key}")

    def test_ps66_headers(self):
        loot, boarding = self.scenario("loot_snapshot"), self.scenario("boarding")
        self.assertEqual(480, len(loot["fields"]))
        sc = self.scenario("loot_taken")
        self.same_header("loot_taken", loot, "collect", "copies", "fields")
        self.assertEqual([tuple(c) for c in loot["copies"]] + [("DEFAULT.CRG", "OP.CRG")],
                         [tuple(c) for c in sc["copies"]])
        self.assertEqual(loot["fields"] + [("P705.GSF", "fields.game.enemy_hull", 60),
                                           ("P705.GSF", "fields.game.enemy.hull", 60)], sc["fields"])
        self.assertIn(("P705.GSF", "fields.game.enemy.hull_max", 60), loot["fields"])
        self.assertEqual(["P706.*", "DEFAULT.NAM", "OP.CRG"], sc["collect"])

        sc = self.scenario("ending_finale")
        self.same_header("ending_finale", loot, "collect", "fields")
        self.assertEqual(loot["fields"] + [("P705.GSF", "fields.dgroup.story_stage", 9)], sc["fields"])
        self.assertEqual(["TORIL_FN.*", "DEFAULT.NAM"], sc["collect"])

        sc = self.scenario("board_withdraw")
        self.same_header("board_withdraw", boarding, "collect", "fields", "clock")
        self.assertEqual(("08:01:00", "06-01-1993"), sc["clock"])
        self.assertEqual(["P706.*", "DEFAULT.NAM", "OPCREW.CRW", "TTEMP.CRW"], sc["collect"])
        want = [(f, f"records[{i}].hp", hp) for f, ws in WOUNDED.items() for i, hp in ws]
        want += [("OPCREW.CRW", "records[0].hp", 120), ("OPCREW.CRW", "records[0].hp_max", 120)]
        dead = [("OPCREW.CRW", f"records[{i}].hp", DEAD["board_withdraw"]) for i in range(1, 30)]
        self.assertEqual(want + dead, sc["fields"])

        sc = self.scenario("ending_crew")
        self.same_header("ending_crew", boarding, "collect", "fields")
        self.assertEqual([], sc["collect"])
        dead = [(f, f"records[{i}].hp", DEAD["ending_crew"]) for f, records in
                (("DEFAULT.PTY", range(10)), ("DEFAULT.CRW", range(30)), ("OPCREW.CRW", range(1, 30))) for i in records]
        self.assertEqual(dead, sc["fields"])

    def test_ps67_the_fixtures_premises(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        pty = self.sd.fields(str(SANDBOX / "DEFAULT.PTY"))
        crw = self.sd.fields(str(SANDBOX / "DEFAULT.CRW"))
        crg = self.sd.fields(str(SANDBOX / "DEFAULT.CRG"))
        saved = {"DEFAULT.PTY": (self.sd.fields(str(SANDBOX / "S3.PTY")), "records"),
                 "DEFAULT.CRW": (self.sd.fields(str(SANDBOX / "S3.SFI")), "fields.crew")}
        self.assertEqual(3, crg["count"])
        self.assertEqual(30, crw["count"])
        # the one enemy left is the player's to move, and no undead (the parley: SJ:game/otc-negotiation.md)
        self.assertEqual((0, 0), (crw["records[0].ai"], crw["records[0].creature_bits"]))
        ours = (sum(pty[f"records[{i}].level"] for i in range(10)) + sum(crw[f"records[{i}].level"] for i in range(30)))
        theirs = crw["records[0].level"]
        self.assertGreater(theirs, 0)
        self.assertGreater(ours // theirs, 20)  # parley_suggest_withdraw's third branch
        for f, wounded in WOUNDED.items():
            fields, prefix = saved[f]
            for i, hp in wounded:
                with self.subTest(f, record=i):
                    self.assertGreater(hp, 0)  # none downed (GD:PD-5)
                    self.assertLess(hp, {"DEFAULT.PTY": pty, "DEFAULT.CRW": crw}[f][f"records[{i}].hp"])
                    self.assertLess(hp, fields[f"{prefix}[{i}].hp"])  # TEMP.*'s value, so a lost result shows

    def test_ps68_inputs(self):
        for name in C11_VARIANTS:
            with self.subTest(name):
                steps = self.scenario(name)["steps"]
                self.assertEqual([], [op for op, _a in steps if op in ("keydown", "keyup", "collect-now")])
                self.assertEqual([], [a[0] for op, a in steps if op == "key" and a[0] in KEYPAD_KEYS])
                self.assertEqual(("quit", []), steps[-1])
                # SJ's title: never P (copy protection)
                in_sj = [i for i, (op, a) in enumerate(steps) if op == "until-exe" and a[0] == "SJ"]
                for i in in_sj:
                    self.assertNotIn(("key", ["p"]), steps[i:])
                self.assertEqual(name.startswith("ending"), bool(in_sj))
        for name in ("loot_taken", "board_withdraw"):
            self.assertEqual(P706_SAVE, self.scenario(name)["steps"][-len(P706_SAVE):])
        loot = self.scenario("loot_taken")["steps"]
        answers = [loot[i + 1][1][0] for i, (op, _a) in enumerate(loot) if op == "shot" and loot[i + 1][0] == "key"]
        self.assertEqual(["o", "o", "o", "o", "t", "t", "o", "o"], answers)  # each shot but looted and saved
        first = loot.index(("shot", ["take_ship"]))
        self.assertEqual([MODE_4] + loot_wait("1s", "1.5s"), loot[first - 10:first])
        self.assertEqual(4, loot.count(("key", ["z"])))
        self.assertEqual(S3_START, loot[:2])
        # gold, then up to seven items (1-5 and EASY's 0-2: SJ:game/sf3-outcomes.md#Loot)
        tail = loot[loot.index(("shot", ["gold"])):loot.index(("shot", ["looted"]))]
        self.assertEqual(1 + 7, tail.count(("key", ["o"])))
        crew = self.scenario("ending_crew")["steps"]
        self.assertEqual([("until", ["SJ", "word", "DGROUP:2C84", ">=", "1", "max", "60s", "step", "1t"]),
                          ("key", ["c"]), ("run", ["3s"]), ("shot", ["warning"]), ("quit", [])], crew[-5:])
        self.assertEqual(1, crew.count(("key", ["e"])))
        self.assertEqual(S3_START, self.scenario("ending_finale")["steps"][:2])
        self.assertEqual(1, self.scenario("ending_finale")["steps"].count(("key", ["h"])))

    def test_ps69_the_expects(self):
        self.assertFalse((PORT_SCENARIOS / "ending_crew.expect").exists())
        for name in C11_VARIANTS:
            self.assertFalse((PORT_SCENARIOS / f"{name}.except").exists(), name)
        for name, (files, pairs) in C11_EXPECTS.items():
            with self.subTest(name):
                spec = self.sd.load_spec(str(PORT_SCENARIOS / f"{name}.expect"))
                self.assertIsNone(spec["run"])
                self.assertEqual(sorted(files), spec["files"])
                self.assertEqual([(f"../orig/after/{a}", f"after/{b}") for a, b, _r in pairs],
                                 [(p["a"], p["b"]) for p in spec["pairs"]])
                for pair, (_a, b, rules) in zip(spec["pairs"], pairs):
                    noise = [("noise", p, None) for k in ("save", "view") for p in self.sd.NOISE[k]]
                    self.assertEqual((noise if b.endswith(".GSF") else []) + rules, rules_of(pair), b)

    def test_ps70_each_converts_with_its_shots(self):
        ps = _load_driver(self, "port_scenario_ps70")
        suite = ps.suite_scenarios()
        for name, (start, shots) in C11_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertTrue(script.lines())
                self.assertEqual(start, script.start)
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("quit", script.end_kind)
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", suite[name])


# -- [DR-1.0.1 #380] the C12 oracle sweep's variant (CP_380 §2 D-1-D-5) ---------------------------------------------
# its start line and shots
C12_VARIANTS = {"board_won": ("start OTC 1 1 0", ["won", "walk"])}
WON_CLOCK = ("08:01:00", "06-01-1993")  # board_withdraw's: our squads shoot before TESTER's turn (CP_380 D-2)
WON_DEAD = -20  # below -15, where a round's end would bleed the dead (SJ:game/otc-fight.md, the round's end)
UNDEAD = 0x200  # CHARACTER.creature_bits: combat_death_sound plays 17 (SJ:formats/CHR.md, VOC.md)
ASLEEP = 0x0A  # a disabling condition (SJ:game/otc-fight.md, g_disabling_conditions): ai_turn's INCAPACITATED end
# [classify cycle 1] our first sailor asleep: his squad, figure 10 on (24, 6), never runs the door search that reads
# above DNG0's cells (GD:PD-93; CP_380 §7 F-1)
WON_FIELDS = ([("DEFAULT.PTY", f"records[{i}].hp", WON_DEAD) for i in range(1, 10)]
              + [("DEFAULT.CRW", "records[0].conditions[0].code", ASLEEP),
                 ("DEFAULT.CRW", "records[0].conditions[0].duration", 99)]
              + [("OPCREW.CRW", "records[0].hp", 1), ("OPCREW.CRW", "records[0].creature_bits", UNDEAD)]
              + [("OPCREW.CRW", f"records[{i}].hp", WON_DEAD) for i in range(1, 30)])
# the walk panel: g_combat_phase (OTC DGROUP:3D11) 32h (combat_figures_recount; loot_snapshot's until)
WON_WALK = ("until", ["OTC", "DGROUP:3D11", "==", "0x32", "max", "30s", "step", "0.25s"])
WON_ENDS, WON_GAP = 10, "4s"
WON_STEPS = ([("run", ["8s"]), ("mark", ["end", "turn"])] + [("key", ["e"]), ("run", [WON_GAP])] * WON_ENDS
             + [WON_WALK, ("run", ["1s"]), ("shot", ["won"]), ("run", ["6s"]), ("shot", ["walk"]), ("quit", [])])
WALK_PANEL = SANDBOX / "ART" / "OWALK.BTN"


class Ps71To74C12Variant(unittest.TestCase):
    """[DR-1.0.1 #380]"""

    def setUp(self):
        tools = _tools()
        if tools is None:
            self.skipTest("SJ_decomp's tools not found")
        self.dt, self.sd = tools

    def scenario(self, name: str) -> dict:
        return self.dt.load_scenario(str(PORT_SCENARIOS / f"{name}.txt"))

    def test_ps71_header(self):
        sc, boarding = self.scenario("board_won"), self.scenario("boarding")
        self.assertEqual("board_won", sc["name"])
        for key in sorted(set(boarding) | set(sc)):
            if key not in ("name", "steps", "description", "path", "sha256", "collect", "fields", "clock"):
                self.assertEqual(boarding[key], sc[key], key)
        self.assertEqual(WON_CLOCK, sc["clock"])
        self.assertEqual(self.scenario("board_withdraw")["clock"], sc["clock"])
        self.assertEqual([], sc["collect"])
        self.assertEqual(WON_FIELDS, sc["fields"])

    def test_ps72_the_fixtures_premises(self):
        if not SANDBOX.is_dir():
            self.skipTest(f"{SANDBOX} not found")
        pty = self.sd.fields(str(SANDBOX / "DEFAULT.PTY"))
        crw = self.sd.fields(str(SANDBOX / "DEFAULT.CRW"))  # OPCREW.CRW is its copy (the header's copies)
        self.assertIn(("DEFAULT.CRW", "OPCREW.CRW"), [tuple(c) for c in self.scenario("board_won")["copies"]])
        self.assertEqual(30, crw["count"])
        # TESTER, figure 0, lives: the one officer the player moves, and the walker (combat_figures_recount)
        self.assertGreater(pty["records[0].hp"], 0)
        self.assertEqual(0, pty["records[0].ai"])
        # the enemy's CREW 0: the player's to move, alive, and no undead but by the fixture
        self.assertEqual((0, 0), (crw["records[0].ai"], crw["records[0].creature_bits"]))
        self.assertGreaterEqual(crw["records[0].hp_max"], 1)
        self.assertLess(WON_DEAD, -15)
        # our CREW 0 (DEFAULT.CRW record 0, copied to OPCREW.CRW before the fields) is living, so he is the first
        # member of our first squad, figure 10, whose start cell is S1C0.IPC's record 11 (otc-combat.md: figure n of
        # a side takes record n + 1); he holds no condition before the fixture
        self.assertGreater(crw["records[0].hp"], 0)
        self.assertEqual((0, 0), (crw["records[0].conditions[0].code"], crw["records[0].conditions[0].duration"]))
        ipc = (SANDBOX / "ART" / "S1C0.IPC").read_bytes()
        self.assertEqual((24, 6), struct.unpack_from("<hh", ipc, 11 * 6))
        # E is no key of the walk panel (F, H, L), so a spare END does nothing there
        if WALK_PANEL.is_file():
            if str(SJD / "tools") not in sys.path:
                sys.path.insert(0, str(SJD / "tools"))
            from fmt import btn  # noqa: PLC0415 - SJ_decomp's decoder
            keys = sorted(chr(c.button["hotkey"]) for c in btn.decode(str(WALK_PANEL)).controls)
            self.assertEqual(["F", "H", "L"], keys)

    def test_ps73_inputs(self):
        steps = self.scenario("board_won")["steps"]
        self.assertEqual(WON_STEPS, steps)
        self.assertEqual([], [a[0] for op, a in steps if op == "key" and a[0] in KEYPAD_KEYS])
        self.assertEqual([], [op for op, _a in steps if op in ("keydown", "keyup", "collect-now", "until-exe")])
        # the ENDs from 8 s to 44 s, 4 s apart (CP_380 D-3)
        at, times = 0.0, []
        for op, a in steps[:steps.index(WON_WALK)]:
            if op == "run":
                at += float(a[0].rstrip("s"))
            elif op == "key":
                times.append(at)
        self.assertEqual([8.0 + 4.0 * i for i in range(WON_ENDS)], times)

    def test_ps74_converts_with_its_shots(self):
        for ext in ("expect", "except"):
            self.assertFalse((PORT_SCENARIOS / f"board_won.{ext}").exists(), ext)
        ps = _load_driver(self, "port_scenario_ps74")
        suite = ps.suite_scenarios()
        for name, (start, shots) in C12_VARIANTS.items():
            with self.subTest(name):
                sc = ps.load_scenario(PORT_SCENARIOS / f"{name}.txt")
                script = ps.convert(sc, None, ps.find_cut(sc))
                self.assertTrue(script.lines())
                self.assertEqual(start, script.start)
                self.assertEqual(shots, script.shot_names())
                self.assertEqual("quit", script.end_kind)
                self.assertEqual([], script.switches)
                self.assertEqual(PORT_SCENARIOS / f"{name}.txt", suite[name])


if __name__ == "__main__":
    unittest.main()
