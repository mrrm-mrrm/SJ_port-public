// [DR-1.0.1 #27] [DR-1.0.1 #42] [DR-1.0.1 #96] [DR-1.0.1 #98] [DR-1.0.1 #99] [DR-1.0.1 #100]
// [DR-1.0.1 #101] [DR-1.0.1 #103] [DR-1.0.1 #104] [DR-1.0.1 #142] [DR-1.0.1 #345]
// Public header of module game/shared: characters, inventory, preferences, scroller, game over,
// record readers (TA-1.0.1 §3), and from #42 the engine start-up lib_init (TA-1.0.1.1 §4.8, AD-1,
// AD-9). Game code includes it; from #96 it includes game/world's header for the record types
// (TA-1.0.1.4 §4.3), so a target that includes it links game/world too; #98 adds the character
// rules, names and rolls (§4.4); #99 the sheet's text, the spell names and the crew picker (§4.5);
// #100 the inventory screen and the readying rules (§4.6); #101 the sheet dialog and the spell and
// identification screens (§4.5); #103 the preferences and Ctrl+S's handler (§4.7); #104 the
// picture scroller (§4.7); #142 game_over's stub (TA-1.0.1.6 §4.8), #345 ports it (TA-1.0.1.11
// §4.6); later slices add their declarations (AD-7).
#ifndef SJ_GAME_SHARED_SHARED_H
#define SJ_GAME_SHARED_SHARED_H

#include <stdint.h>

// [DR-1.0.1 #96]
#include "game/world/world.h"

// [DR-1.0.1 #42] The engine start-up each main calls with 3, and game_over with -1 (C11): the ten
// shutdown slots cleared and filled in the original's order, engine/input, Mel, the mode set
// unless video_mode is -1, the mouse and the event clock; the later slices' steps join at their
// places (TA-1.0.1.1 §4.8).
void lib_init(int16_t video_mode);

// [DR-1.0.1 #96] [DR-1.0.1 #126] TA-1.0.1.4 §4.3 State (AD-4): the original's common globals
// (SJ_decomp src/common/GLOBALS.tsv), one copy for the running program, all zero and NULL at its
// image. g_save_buffer holds the 24,000 bytes SF3's start-up allocates (AD-8 in SJ and OTC). From
// C5 (#126) g_party, whose crew holds the 10 officers, is game/world's: world.h above declares it
// and world_reset restores it (TA-1.0.1.5 §4.2, §4.6; C4 AD-4, §12).
extern PREFS g_prefs;
extern uint8_t *g_save_buffer;
extern int16_t g_heal_days;
extern SHIP_OFFSET g_ship_offsets[16];
extern int8_t g_ship_yoffsets[16];
extern char *g_mage_spell_names[69], *g_cleric_spell_names[37];

// [DR-1.0.1 #96] Port-only: the program image of the globals above and of the record readers'
// private save-buffer depth. app_start adds it right after gui_reset (TA-1.0.1.4 §4.9); it frees
// nothing, as mem_reset runs before it.
void shared_reset(void);

// [DR-1.0.1 #96] TA-1.0.1.4 §4.3 Readers: SJ_decomp docs/game/characters.md's functions over the
// file layer and game/world's codecs. A reader whose original read into a record without clearing
// it first keeps the record's bytes a short read does not reach (GD-1.0.1 RL-5).
// rumor_read: buf holds 257 bytes; returns buf.
char *rumor_read(int16_t is_true, int16_t index, char *buf);
// The save buffer spilled to and read back from TEMP<depth>.SF (AD-8 allocates it when NULL).
void save_buffer_push(void);
void save_buffer_pop(void);
// The cargo database and cargo files (a count word, then records).
// [DR-1.0.1 #248] cargo_file_load reads every record of a count of 1-32,767 (GD:PD-76); a count
// word of 8000h or more is a negative count: a zeroed block and no record read (AD-9 (c)).
// [DR-1.0.1 #259] cargo_file_append adds no 32,768th record: a count word of 7FFFh leaves the file
// as it was (GD:PD-82).
void cargo_read(int16_t index, CARGO *cargo);
void cargo_file_append(const CARGO *cargo, const char *name);
CARGO *cargo_file_load(const char *name, int16_t *count);
void cargo_file_save(const CARGO *cargo, const char *name, int16_t count);
// The ship image offsets, the ship database and a ship with its weapons.
void ship_offsets_load(int16_t type);
void ship_yoffsets_load(int16_t type);
void ship_read(int16_t type, SHIP *ship);
void item_read(int16_t id, ITEM *item);
void ship_load(SHIP *ship, ITEM *weapons, int16_t type);
// The party block, the monsters and the officers' items (16 ITEMs each).
void party_read(PARTY *party, const char *name);
void party_write(const PARTY *party, const char *name);
void monster_read(int16_t index, CHARACTER *ch);
void crew_items_read(ITEM *items, int16_t index);
void crew_items_write(const ITEM *items, int16_t index);
// A port or building screen and a port's ledger.
int16_t port_file_load(PRT *dest, const char *name);
int16_t rol_file_read(ROL *rol, const char *name);
int16_t rol_file_write(const ROL *rol, const char *name);

// [DR-1.0.1 #98] TA-1.0.1.4 §4.4: SJ_decomp docs/game/characters.md's name helpers, rules and
// rolls, their tables const data. The name helpers (char_sheet.c): a returned name is a constant
// text no caller writes through; position_name reads g_party.crew_positions, prestige_name writes
// g_sprintf_buf, and the two taking buf return it.
char *class_name(uint8_t class_bits);
char *position_name(int16_t crew_id);
char *char_condition_text(const CHARACTER *ch, char *buf);
char *prestige_name(int8_t prestige);
char *alignment_text(uint8_t alignment, char *buf);
// The rules (char_stats.c): DEX above 18 takes GD-1.0.1 PD-63's value; a class outside the six is
// level_for_experience's FATAL_PORT (AD-9 (a)), and a THAC0 level whose place in the original's
// frame was never set is char_update_thac0's (AD-9 (h)).
void char_update_ac(CHARACTER *ch, const ITEM *items);
void char_update_thac0(CHARACTER *ch);
void char_condition_clear(CHARACTER *ch, int16_t condition);
int16_t char_has_condition(const CHARACTER *ch, int16_t condition);
int16_t level_for_experience(int16_t class_bits, int32_t xp);
// The rolls (char_roll.c, AD-5): each draws only from rng, through brand_rand and dice_roll, in
// the original's order; cleric_spells_init draws nothing.
int16_t ability_score_roll(BorlandRand *rng);
void mage_spellbook_init(CHARACTER *ch, BorlandRand *rng);
void cleric_spells_init(CHARACTER *ch);
void char_roll(CHARACTER *ch, BorlandRand *rng);

// [DR-1.0.1 #99] TA-1.0.1.4 §4.5 (char_sheet.c; coding plan CP_99 D-1): SJ_decomp
// docs/game/characters.md "The character sheet" and SMALL.md "Spell lists".
// The sheet's text in the 135 x 98 panel at (x, y); a race above 5 or a name without a NUL is
// AD-9 (i)'s FATAL_PORT, a maximum of 0 with hit-point bars GD-1.0.1 PD-64's bar.
void char_sheet_draw(int16_t x, int16_t y, CHARACTER *ch, int16_t label_color, ITEM *items);
// The 69 mage and 37 cleric names into 35-byte blocks; a block without a CR is AD-9 (f)'s
// FATAL_PORT.
void spell_names_load(void);
// Frees the 106 blocks; the pointers keep their values, as the original's.
void spell_names_free(void);
// The 10 officers of crew in a list box over the save buffer (AD-8, GD-1.0.1 PD-23): the chosen
// index, or -1 for EXIT, ESC or a right release; unused is never read.
int16_t crew_select(CHARACTER *crew, const char *title, int16_t unused);

// [DR-1.0.1 #100] TA-1.0.1.4 §4.6 (inventory.c; coding plan CP_100 D-1): SJ_decomp
// docs/game/inventory.md, its quirks kept.
// 1 when ch may ready items[index], else 0 after the refusal's message box in color; a refused
// type above 16 is AD-9 (j)'s FATAL_PORT.
int16_t item_can_ready(CHARACTER *ch, int16_t index, ITEM *items, int16_t color);
// The ITEMS dialog of the sheet at (x, y) with POOL, TRADE and GIVE on g_party.crew; TRADE's ESC
// value follows the original's DI from y (AD-7); "No Items." when nothing is carried.
void inventory_screen(CHARACTER *ch, const char *title, uint8_t flags, int16_t x, int16_t y,
                      int16_t color, ITEM *items);

// [DR-1.0.1 #101] TA-1.0.1.4 §4.5 (char_sheet.c, spells.c; coding plan CP_101 D-1): SJ_decomp
// docs/game/characters.md "The character sheet" and items-spells.md, as §4.5's clarification of
// 2026-11-11 states; the accesses the original made outside what it addressed are AD-9 (k)'s
// FATAL_PORT, the unset sixth count GD-1.0.1 PD-65's 0.
// The sheet dialog at (x, y): 1 for RE-ROLL (flags bit 0), else 0; no dispatcher reset at exit.
int16_t char_sheet_screen(int16_t x, int16_t y, CHARACTER *ch, int16_t flags, int16_t label_color);
// "HEAL ALL OFFICERS?", then rounds of the level's pool until one heals nobody (g_heal_days).
void spell_heal_all(CHARACTER *caster);
// [DR-1.0.1 #103] The officer's unidentified items: 0 after an identification, 1 for CANCEL or
// none, else the ESC's 27 or the right release's 1.
int16_t item_identify_screen(int16_t officer);
// Class 20h's once-a-day identification through the crew picker.
void spell_identify(CHARACTER *caster);
// The memorized spells' lines and ids, the slots left per level in summary; the line count.
int16_t spell_list_memorized(CHARACTER *caster, char **lines, uint8_t *ids, char *summary);
// The book's spells' lines, ids, counts and levels, the counts per level; the line count.
int16_t spell_list_studyable(CHARACTER *caster, char **lines, uint8_t *ids, uint8_t *spells,
                             uint8_t *levels, char *counts);
// bonus[0..9]: a cleric's extra spells per level for WIS above 12, else zeros.
void spell_wisdom_bonus(CHARACTER *caster, char *bonus);
// The study dialog (splbook.btn) at (x, y); EXIT writes the memorized counts.
void spell_study_screen(CHARACTER *caster, const char *title, int16_t flags, int16_t x, int16_t y,
                        int16_t color);
// The cast dialog (spllook.btn) at (x, y): CAST, STUDY and EXIT.
void spell_cast_screen(CHARACTER *caster, const char *title, int16_t flags, int16_t x, int16_t y,
                       int16_t color);

// [DR-1.0.1 #103] TA-1.0.1.4 §4.7 (prefs.c; coding plan CP_103 D-1): SJ_decomp
// docs/game/preferences.md and docs/platform/util.md, as §4.7's clarification of 2026-11-11
// states; a name or link the original read or wrote outside what it addressed is AD-9 (l)'s
// FATAL_PORT.
// prefs.dat of the current game into prefs: zeros where the file gives no byte.
void prefs_load(PREFS *prefs);
// prefs into prefs.dat of the current game; error_exit(37h) when it cannot be created.
void prefs_save(const PREFS *prefs);
// The SET DIFFICULTY LEVEL dialog over g_prefs.difficulty.
void prefs_difficulty_screen(void);
// The COMBAT SPEED dialog over g_prefs.combat_delay.
void prefs_combat_speed_screen(void);
// The preferences menu chained after g_panel_last_button: 0, or the other panel button's id.
int16_t prefs_screen(void);
// Ctrl+S's hotkey handler: the music toggled; turned off, the music stops and the effects too.
void music_toggle_hotkey(void);

// [DR-1.0.1 #104] TA-1.0.1.4 §4.7 (scroller.c; coding plan CP_104 D-1): SJ_decomp
// docs/game/scroller.md, as §4.7's clarification of 2026-11-11 states; a NULL picture's height is
// AD-9 (m)'s 0070h, a name over 90 bytes its FATAL_PORT.
// The tick handler: every delay ticks a step of both pictures up, the redraw set, the song
// restarted when no music plays.
void scroller_tick(void);
// The handler off and the shutdown entry "scrolling" removed.
void scroller_stop(void);
// The pictures at (4, 199) and (4, first's height + 200), the delay (0: 25) and the song (-1:
// none), scroller_tick installed and scroller_stop registered as "scrolling".
void scroller_start(uint8_t *first, int16_t song, int16_t delay);
// <base>0.msh to <base><count - 1>.msh up the screen over pcx (NULL: the screen as it is) until
// the last has gone or the first input event.
void scroller_run(const char *pcx, const char *base, int16_t count, int16_t song, int16_t delay);

// [DR-1.0.1 #142] [DR-1.0.1 #345] TA-1.0.1.11 §4.6 (game_over.c; coding plan CP_345 D-2): the end
// of the game, under the original's prototype. The music stopped, the module's handlers but Mel's
// and video's run, lib_init(-1), a screen-sized draw buffer; reasons 0-4 scroll DEFSF0, DEFNA0,
// DEFEN0, DEFOH0 or DEFSN0 over NEBULA1.PCX with song 5; reason 5, the finale, fades to black,
// plays FINALE.BDA and scrolls FINALE0 with song 0; then the request MODULE_SJ, which does not
// return. Writes no file. A reason outside 0-5 is FATAL_PORT "game_over" (TA-1.0.1.11 AD-12).
void game_over(int16_t reason);

#endif
