// [DR-1.0.1 #300] [DR-1.0.1 #302] [DR-1.0.1 #305] [DR-1.0.1 #306] [DR-1.0.1 #309]
// [DR-1.0.1 #312] [DR-1.0.1 #313] [DR-1.0.1 #314] [DR-1.0.1 #317] [maintenance #389] Private to
// game/deck (not in its HEADERS): what its files share (TA-1.0.1.10 §4.1, AD-6; coding plan
// CP_300 D-6): deck_combat_panel_draw, the forwarder to otc_panel.c's static combat_panel_draw. A
// read-only table two otc_*.c files read joins this header with its second reader (IP-1.0.1.10 §1).
// #305 adds the cell accessor deck_oml_cell (coding plan CP_305 D-1). #306 defines the forwarder in
// otc_panel.c and shares str_combat_d_fmt (coding plan CP_306 D-1, D-10). #309 shares
// deck_figures_max (coding plan CP_309 D-3). #312 shares deck_order_side and deck_target_fits
// (coding plan CP_312 D-2). #313 shares deck_order_figure and g_disabling_conditions (coding plan
// CP_313 D-2). #317 deletes #314's deck_item_choice with the stub (coding plan CP_317 D-11).
#ifndef SJ_GAME_DECK_DECK_INTERNAL_H
#define SJ_GAME_DECK_DECK_INTERNAL_H

#include "engine/gui/gui.h"
// [DR-1.0.1 #302]
#include "engine/files/files.h"
#include "game/world/world.h"
// [DR-1.0.1 #305] OML_LEVEL.
#include "game/deck/deck.h"

// [DR-1.0.1 #312] deck_target_fits's result.
#include <stdbool.h>
#include <stdint.h>

// [maintenance #389] deck_unported and its hook are gone with the last stub (TA-1.0.1.10 §4.12).

// TA-1.0.1.10 AD-6: the other otc_*.c files draw OTC's panel through this port-only forwarder to
// otc_panel.c's static combat_panel_draw, which keeps the original's name apart from SF3's.
// [DR-1.0.1 #306] Defined in otc_panel.c (coding plan CP_306 D-4).
void deck_combat_panel_draw(GADGET *buttons);

// [DR-1.0.1 #302] Port-only (TA-1.0.1.10 §4.4; coding plan CP_302 D-6; otc_map.c): the header of
// level in the deck map f, which oml_level_read and oml_random_open_cell read alike. The slot is
// level, or 80h - level when negative; a slot past 255, an unused slot (FFFFFFFFh) or cells past
// FFFFh bytes is proc_fatal(FATAL_PORT, 0, fn) (AD-12 (c)). The 22 bytes are read over *h's own
// bytes through the codec; the position is left at the cells.
void deck_oml_level_header(FILEOBJ *f, int16_t level, OML_LEVEL_HEADER *h, const char *fn);

// [DR-1.0.1 #305] Port-only (TA-1.0.1.10 §4.4; coding plan CP_305 D-1; otc_map.c): the cell index
// of map, the linear y x width + x the caller forms in 32 bits, so that a negative stays negative
// and a neighbour's read into the next row stays the original's. Every cell access of game/deck
// goes through it. An index below 0 or at or past width x height is proc_fatal(FATAL_PORT, 0, fn)
// (AD-12 (c)), fn the caller's name.
OML_CELL *deck_oml_cell(const OML_LEVEL *map, int32_t index, const char *fn);

// [DR-1.0.1 #306] OTC DGROUP 01C1, "%d": read by otc_map.c (a group's count) and otc_panel.c (the
// status panel's numbers), so it leaves otc_map.c's statics (IP-1.0.1.10 §1; coding plan CP_306
// D-1).
extern const char str_combat_d_fmt[];

// [DR-1.0.1 #309] Port-only (TA-1.0.1.10 AD-12 (c); coding plan CP_309 C-4, D-3; otc_setup.c),
// untraced: the entries of the figures' and the initiative order's blocks, crew / 4 + enemy / 4 +
// 20, the original's 16-bit sum (combat_init's sizes), which combat_place_figures,
// combat_initiative_roll and otc_turn.c's order accessor bound their indices by.
int16_t deck_figures_max(const OtcState *s);

// [DR-1.0.1 #312] Port-only (TA-1.0.1.10 AD-12 (c); coding plan CP_312 D-2; otc_items.c),
// untraced: the side of s's order figure, the figure of entry order_pos, the entry and its figure
// byte bounded by deck_figures_max as CP_309 D-3's accessor (proc_fatal(FATAL_PORT, 0, fn)
// outside); and the targeting's fit test of target_figure_at, target_figure_present and
// target_search: f on level, alive (mode 5: or unconscious), of a side mode allows (2 the other
// side only, 3 and 5 side's own only).
uint8_t deck_order_side(const OtcState *s, const char *fn);
bool deck_target_fits(const FIGURE *f, int16_t mode, uint8_t side, int16_t level);

// [DR-1.0.1 #313] Port-only (TA-1.0.1.10 AD-12 (c); coding plan CP_313 D-2; otc_items.c),
// untraced: s's order figure, the figure of entry order_pos, under CP_312 D-2's bounds (the entry
// below 0 or at or past deck_figures_max, or its figure byte at or past it, is
// proc_fatal(FATAL_PORT, 0, fn)). deck_order_side is its side.
FIGURE *deck_order_figure(const OtcState *s, const char *fn);

// [DR-1.0.1 #313] OTC DGROUP 00BC, g_disabling_conditions: the conditions that keep a character
// from acting, ended by 0. Defined in otc_turn.c (combat_cell_effects, char_disabling_condition)
// and read by otc_hit.c (attack_resolve) (IP-1.0.1.10 §1; coding plan CP_313 D-2).
extern const uint8_t g_disabling_conditions[11];

#endif
