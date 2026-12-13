// [DR-1.0.1 #233] [DR-1.0.1 #238] [DR-1.0.1 #239] [DR-1.0.1 #241] [DR-1.0.1 #243] [DR-1.0.1 #244]
// [DR-1.0.1 #265] [DR-1.0.1 #267] [DR-1.0.1 #268] [DR-1.0.1 #270] [DR-1.0.1 #274] [DR-1.0.1 #276]
// [DR-1.0.1 #281] [DR-1.0.1 #339] [DR-1.0.1 #342] [DR-1.0.1 #343]
// [DR-1.0.1 #142] [DR-1.0.1 #163] [DR-1.0.1 #164] [DR-1.0.1 #165] [maintenance #389] Private to
// game/space (not in its HEADERS): what its files share (TA-1.0.1.6 §4.2, AD-3; coding plan CP_142
// D-5): the tables SF3 never writes, each static const under its original name with its DGROUP
// offset and the values src/sf3 gives it. The task that creates a table's only reader moves the
// table into that file (IP-1.0.1.6 §1); the tables only C8's functions read, and which TA-1.0.1.6
// does not name, are C8's to add.
//
// Not tables: the uses of str_ and g_ labels in src/sf3 that stand for a number or a field of the
// game block rather than text (str_citadel_immune, str_enemy_netting_destroyed + poi * 2Ch: the
// POI records; str_sir + scale * 4 and str_haha - scale * 4: the two scale tables, g_navmap_scales
// ([DR-1.0.1 #156] now sf3_navmap.c's) and [DR-1.0.1 #155] g_nav_blink_scales, sf3_navmap.c's;
// str_repair_cannot_afford_fmt + 12h;
// str_enter_amount_of_gold_to_trade + 9; str_may_not_ready_two_handed_weapon_unless + 35h;
// str_outcome_helm_taken_rescued + 51h; g_hostility_table + A2h; [DR-1.0.1 #161]
// str_census_default_crw in OVL27, a number table there, [DR-1.0.1 #270] sf3_town.c's
// g_temple_cure_conditions (3430; CP_270 D-8)): their readers' tasks use the
// value or field each names. A string below of the same name serves that label's text uses only
// ([DR-1.0.1 #164] str_citadel_immune's and str_enemy_netting_destroyed's are sf3_particles.c's).
// g_asin_table is engine/util's, g_drawbuf_erase_enabled engine/draw's.
//
// Every string is a text SF3 never writes, so each is const char[]. textwin_print writes a NUL
// only into a text of 301 px or more (TA-1.0.1.3 AD-12 (g)); every glyph of the three fonts is at
// most 6 px with its advance, and the longest string a C6 function prints, str_sun_charring (51
// characters), renders 230 px. A reader passing one to a char * parameter (textwin_print,
// caplog_append) casts the const away, which nothing then writes through.
#ifndef SJ_GAME_SPACE_SPACE_INTERNAL_H
#define SJ_GAME_SPACE_SPACE_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

// [maintenance #389] space_unported and its hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9).

// [DR-1.0.1 #268] TA-1.0.1.9 §4.3, AD-9 (coding plan CP_268 D-12), port-only, sf3_port.c's: the
// room under 110 sailors, 110 less the records crew_sailors_change keeps: those among the number
// DEFAULT.CRW's count word states (signed: a negative count keeps none) whose hit points are
// above -10 (signed); a short read ends the count; no DEFAULT.CRW counts none (110). Reads only
// DEFAULT.CRW. Its callers: crew_wages_pay's GD:PD-68 branch (CP_268 D-11 (b)); [DR-1.0.1 #281]
// tavern_recruit's limit on the hire (sf3_tavern.c; CP_281 D-6).
int16_t space_sailor_room(void);

// [DR-1.0.1 #274] TA-1.0.1.9 §4.5, AD-6 (coding plan CP_274 D-2), port-only, sf3_shop.c's: the
// hold's lines, DEFAULT.CRG's count word read signed; 0 for a missing file or a read of fewer than
// 2 bytes. Reads only DEFAULT.CRG, no trace. Its callers: shop_buy_cargo's GD:PD-82 refusal (a
// line that would append, at 7FFFh); T-5.2's trade_buy.
int16_t space_hold_count(void);

// A string of the original's char [size]: the text with its NUL, the size checked.
#define SPACE_STRING(name, size, text)                                                             \
    static const char name[] = text;                                                               \
    _Static_assert(sizeof(name) == (size), #name)

// The number tables.
// [DR-1.0.1 #159] g_dock_range_table (012D) is sf3_move.c's, its only reader (CP_159 D-1).
// [DR-1.0.1 #162] g_view_kind4_images (0155) and g_planet_view_sizes (0DBC) are sf3_view.c's,
// their only reader (CP_162 D-1).
// [DR-1.0.1 #150] g_clock_rate_steps (0794) and g_clock_rate_seconds (079E) are sf3_clock.c's.
// [DR-1.0.1 #247] g_spells_per_level (1051) is sf3_crew.c's, its only reader (CP_247 D-1).
// [DR-1.0.1 #161] g_con_hp_bonus (105D) is sf3_crew.c's, its only reader (CP_161 D-1).
// [DR-1.0.1 #165] g_planet_first_port (1075) and g_planet_port_count (107D) are sf3_menus.c's,
// their only reader (CP_165 C-6).
// [DR-1.0.1 #155] [DR-1.0.1 #156] OVL11's copy of the map's divisors, g_navmap_scales (1CDA), and
// OVL10's, g_nav_blink_scales (1C36), are sf3_navmap.c's, their only reader (CP_155 D-1, CP_156
// D-1).

// The string tables and their strings. [DR-1.0.1 #152] g_sun_warnings (0167), g_air_messages
// (0173) and g_hit_location_names (0183) with their 11 strings are sf3_frame.c's, their only reader
// (CP_152 D-1).
// [DR-1.0.1 #160] g_collision_names (0770) and its five strings (0845-0866) are sf3_jam.c's,
// their only reader (CP_160 D-1).
SPACE_STRING(str_air_quality_good, 5, "GOOD");           /* 0A1E */
SPACE_STRING(str_air_quality_fouled, 7, "FOULED");       /* 0A23 */
SPACE_STRING(str_air_quality_deadly, 7, "DEADLY");       /* 0A2A */
SPACE_STRING(str_air_quality_depleted, 10, "DEPLETED!"); /* 0A31 */

static const char *const g_air_quality_names[4] = {str_air_quality_good, str_air_quality_fouled,
                                                   str_air_quality_deadly,
                                                   str_air_quality_depleted}; /* 0784 */
_Static_assert(sizeof g_air_quality_names / sizeof g_air_quality_names[0] == 4, "0784");

// [DR-1.0.1 #238] [DR-1.0.1 #275] 00F5 and its 12 strings (0193-0209), CODE_2BDC's class names by
// a ship's picture: three readers, sf3_encounter.c's log line (the enemy's), sf3_shipmenu.c's TYPE
// row (TA-1.0.1.8 §4.2; CP_238 D-5) and sf3_shop.c's SELL hull row (CP_275 D-14). [DR-1.0.1 #342]
// A fourth, sf3_loot.c's TAKE THEIRS? (TA-1.0.1.11 §4.5; CP_342 D-5, F-5).
enum { SHIP_CLASSES = 12 };
SPACE_STRING(str_galleon, 8, "GALLEON");                  /* 0193 */
SPACE_STRING(str_nautiloid, 10, "NAUTILOID");             /* 019B */
SPACE_STRING(str_man_o_war, 10, "MAN-O-WAR");             /* 01A5 */
SPACE_STRING(str_mind_spider, 12, "MIND SPIDER");         /* 01AF */
SPACE_STRING(str_tradesman, 10, "TRADESMAN");             /* 01BB */
SPACE_STRING(str_hammership, 11, "HAMMERSHIP");           /* 01C5 */
SPACE_STRING(str_deathspider, 12, "DEATHSPIDER");         /* 01D0 */
SPACE_STRING(str_squid_ship, 11, "SQUID-SHIP");           /* 01DC */
SPACE_STRING(str_war_galley, 11, "WAR GALLEY");           /* 01E7 */
SPACE_STRING(str_dragonfly, 10, "DRAGONFLY");             /* 01F2 */
SPACE_STRING(str_queen_spider, 13, "QUEEN SPIDER");       /* 01FC */
SPACE_STRING(str_sho_lung_trader, 16, "SHO LUNG TRADER"); /* 0209 */
static const char *const g_ship_class_names[SHIP_CLASSES] = {
    str_galleon,    str_nautiloid,  str_man_o_war,    str_mind_spider,
    str_tradesman,  str_hammership, str_deathspider,  str_squid_ship,
    str_war_galley, str_dragonfly,  str_queen_spider, str_sho_lung_trader};
_Static_assert(sizeof g_ship_class_names / sizeof g_ship_class_names[0] == SHIP_CLASSES, "00F5");

// [DR-1.0.1 #343] 4198, the file mode "r" (OVL32's): two readers, sf3_board.c's board_result_apply
// (CP_340) and sf3_loot.c's loot_gold_and_items (TA-1.0.1.11 §4.5; CP_343 D-6, F-12), so it moved
// here under its first reader's name (IP-1.0.1.11 §1; CP_342 D-5's precedent).
SPACE_STRING(str_board_result_mode_r, 2, "r"); /* 4198 */

// [DR-1.0.1 #342] 2492 and its 14 strings (2502-259C, OVL20's), the power sources by a ship's helm:
// two readers, sf3_shipmenu.c's POWER SOURCE row (TA-1.0.1.8 §4.2; CP_238 D-5) and sf3_loot.c's
// helm offer (TA-1.0.1.11 §4.5; CP_342 D-5, F-4), so it moved here with str_none_specs, which
// sf3_shipmenu.c's other rows also read (IP-1.0.1.11 §1; CP_276's precedent).
enum { HELM_NAMES = 14 };
SPACE_STRING(str_none_specs, 5, "NONE");                         /* 2502 */
SPACE_STRING(str_helm_created_minor, 14, "CREATED MINOR");       /* 2507 */
SPACE_STRING(str_helm_created_major, 14, "CREATED MAJOR");       /* 2515 */
SPACE_STRING(str_helm_minor, 11, "MINOR HELM");                  /* 2523 */
SPACE_STRING(str_helm_major, 11, "MAJOR HELM");                  /* 252E */
SPACE_STRING(str_helm_gnomish, 13, "GNOMISH HELM");              /* 2539 */
SPACE_STRING(str_helm_series, 12, "SERIES HELM");                /* 2546 */
SPACE_STRING(str_helm_life_jammer, 12, "LIFE JAMMER");           /* 2552 */
SPACE_STRING(str_helm_forge, 6, "FORGE");                        /* 255E */
SPACE_STRING(str_helm_pool, 10, "POOL HELM");                    /* 2564 */
SPACE_STRING(str_helm_furnace, 14, "FURNANCE HELM");             /* 256E */
SPACE_STRING(str_helm_crown_of_stars, 19, "CROWN OF THE STARS"); /* 257C */
SPACE_STRING(str_helm_artifurnace, 13, "ARTIFURNACE ");          /* 258F */
SPACE_STRING(str_helm_orbus, 6, "ORBUS");                        /* 259C */
static const char *const g_helm_names[HELM_NAMES] = {
    str_none_specs,       str_helm_created_minor, str_helm_created_major, str_helm_minor,
    str_helm_major,       str_helm_gnomish,       str_helm_series,        str_helm_life_jammer,
    str_helm_forge,       str_helm_pool,          str_helm_furnace,       str_helm_crown_of_stars,
    str_helm_artifurnace, str_helm_orbus};
_Static_assert(sizeof g_helm_names / sizeof g_helm_names[0] == HELM_NAMES, "2492");

// [DR-1.0.1 #276] 009C and its six strings (00B4-00D7), CODE_0000's hull materials by our ship's
// hull_material: two readers, sf3_shipmenu.c's SHIP MATERIAL row (TA-1.0.1.8 §4.2; CP_238 F-10) and
// sf3_drydock.c's "YOUR SHIP IS REBUILT WITH %s." (TA-1.0.1.9 §4.2; CP_276 D-2).
enum { HULL_MATERIALS = 6 };
SPACE_STRING(str_material_wd, 3, "WD");                  /* 00B4 */
SPACE_STRING(str_material_thick_wood, 11, "THICK WOOD"); /* 00B7 */
SPACE_STRING(str_material_metal, 6, "METAL");            /* 00C2 */
SPACE_STRING(str_material_stone, 6, "STONE");            /* 00C8 */
SPACE_STRING(str_material_ceramics, 9, "CERAMICS");      /* 00CE */
SPACE_STRING(str_material_crystal, 8, "CRYSTAL");        /* 00D7 */
static const char *const g_hull_material_names[HULL_MATERIALS] = {
    str_material_wd,    str_material_thick_wood, str_material_metal,
    str_material_stone, str_material_ceramics,   str_material_crystal};
_Static_assert(sizeof g_hull_material_names / sizeof g_hull_material_names[0] == HULL_MATERIALS,
               "009C");

// [DR-1.0.1 #241] 2DD8 and its six strings (2E76-2EC7, space-padded as char_sheet.c's), the bridge
// positions' names: two readers, sf3_combat.c's promotions and sf3_crewmenu.c's ASSIGN OFFICERS
// (TA-1.0.1.8 §4.2; CP_231 D-2, CP_241 D-3).
enum { BRIDGE_POSITIONS = 6 };
SPACE_STRING(str_position_captain, 17, "CAPTAIN         ");       /* 2E76 */
SPACE_STRING(str_position_first_mate, 17, "1ST MATE        ");    /* 2E87 */
SPACE_STRING(str_position_helmsman, 16, "HELMSMAN       ");       /* 2E98 */
SPACE_STRING(str_position_second_helmsman, 15, "2nd HELMSMAN  "); /* 2EA8 */
SPACE_STRING(str_position_navigator, 16, "NAVIGATOR      ");      /* 2EB7 */
SPACE_STRING(str_position_lookout, 17, "LOOKOUT         ");       /* 2EC7 */
static const char *const g_position_names[BRIDGE_POSITIONS] = {
    str_position_captain,         str_position_first_mate, str_position_helmsman,
    str_position_second_helmsman, str_position_navigator,  str_position_lookout};
_Static_assert(sizeof g_position_names / sizeof g_position_names[0] == BRIDGE_POSITIONS, "2DD8");

// The text strings the 77 functions of TA-1.0.1.6 AD-2 read, by the task that ports their reader.

// [DR-1.0.1 #146] T-2.1's strings are sf3_screen.c's, their only reader (CP_146 D-6).

// [DR-1.0.1 #147] T-2.2's strings are sf3_screen.c's, their only reader (CP_147 D-4).

// [DR-1.0.1 #221] The mode "r" (0818) has two readers, sf3_start.c's DEFAULT.NAM open and
// sf3_caplog.c's opens (C8's board_enemy_ship later), so it is here (TA-1.0.1.8 §4.2; CP_221 D-6).
SPACE_STRING(str_caplog_mode_r, 2, "r"); /* 0818 */

// [DR-1.0.1 #233] The open log entry's move (TA-1.0.1.8 §4.8; GD-1.0.1 PD-4, AD-15; CP_233 D-2),
// port-only, sf3_caplog.c's: CAPLOG.TMP, when it opens, appended to CAPLOG.LOG (opened "r", else
// created "w", else error_exit(error_code)) in 200-byte chunks through g_sprintf_buf, both closed,
// CAPLOG.TMP removed. Its callers: caplog_entry_end (118h), save_game_dialog and board_enemy_ship
// (22Ch, the dialog's).
void caplog_entry_move(int16_t error_code);

// [DR-1.0.1 #243] The finale (TA-1.0.1.8 §4.7, AD-7, AD-14; GD-1.0.1 RL-19, PD-13, PD-25, PD-53;
// CP_231 F-11, CP_243 D-3), port-only, sf3_combat.c's: story stage + 1, our ship out of planet 2's
// orbit, space_sailors_hp_store, combat_state and enemy_present 0, save_game("toril_fn.gsf"); its 7
// the box "SAVE FAILED.", else DEFAULT.NAM opened "w" (NULL: error_exit(nam_error)) and the 60
// bytes of persist_nam_encode("toril_fn") written; then combat_state and enemy_present 1 and
// game_over(5). Its callers: combat_ai_update's hail (938h) and parley_run (33Fh), in stage 9.
void space_finale(int16_t nam_error);

// [DR-1.0.1 #243] [DR-1.0.1 #244] [DR-1.0.1 #245] The parley stubs' result
// (space_unported_parley_result, CP_243 D-4) went with the last two of those stubs, T-5.3's haggles
// (CP_245 D-2; TA-1.0.1.8 §4.9).

// [DR-1.0.1 #244] TA-1.0.1.8 AD-10's store (CP_243 R-4, CP_244 D-3), port-only, sf3_parley.c's:
// state->mode = mode and g_sf3.parley_mode = mode. Its callers: sf3_parley.c's and sf3_tribute.c's
// mode stores, [DR-1.0.1 #245] the talk's reply and both haggles among them (CP_245 F-6).
struct PARLEY;
void parley_mode_set(struct PARLEY *state, uint8_t mode);

// [DR-1.0.1 #339] C8's enemy-image helpers and the parley's MOTHER SHIP write, shared with the loot
// (TA-1.0.1.11 §4.5; CP_339 D-3), each unchanged.
//
// sf3_disk.c's (CP_191 D-4): the enemy's nine images, each loaded one freed and its pointer
// cleared. Its callers: load_game, load_game_dialog; T-2.1's loot_enemy_ship.
void dialog_free_enemy_images(void);

// sf3_disk.c's (CP_191 D-4, CP_226 D-4): the enemy's views reloaded for its picture, the citadel's
// 'b' into [0] (NULL: error_exit(err_citadel)), else shp<picture>s<i> for i 0-8 formed in buf of
// size bytes (NULL: error_exit(err_shp)). Its callers: load_game (150h, 158h), load_game_dialog
// (277h, 27Fh); T-2.1's loot_enemy_ship (46Bh, 473h).
void dialog_reload_enemy_images(char *buf, size_t size, int16_t err_citadel, int16_t err_shp);

// sf3_parley.c's (CP_243 F-5): "MOTHER SHIP" at sys (-4834, -7925) in the first of the 15 POI
// slots whose sys_x or sys_y is 0, else slot 14. Its callers: parley_run's story stage 6; T-2.1's
// loot_enemy_ship, story stage 6's branch.
void parley_mother_ship(void);

// [DR-1.0.1 #231] The port's save-failure text (GD-1.0.1 §7, PD-25; TA-1.0.1.7 AD-8), not the
// original's: two readers, sf3_disk.c's save_game_dialog and sf3_combat.c's finale (TA-1.0.1.8
// §4.2, §4.7; CP_231 D-8).
SPACE_STRING(str_save_failed, 13, "SAVE FAILED.");

// [DR-1.0.1 #148] T-2.3's two strings are sf3_start.c's, their only reader; the floppy prompt's
// format has none (GD-1.0.1 PD-9; CP_148 D-6).
// Read by C11's branch of apply_start_mode.
SPACE_STRING(str_temp_gsf, 9, "temp.gsf"); /* 0A9C */
SPACE_STRING(str_temp_sfi, 9, "temp.sfi"); /* 0AA5 */

// [DR-1.0.1 #151] T-3.2's str_fire_extinguished (0220) and str_none_route (0248) are sf3_tick.c's,
// their only reader (CP_151 D-1, D-4). Read by wildspace_tick, also by C8's combat_ai_update.
SPACE_STRING(str_hailing_us, 21, "THEY ARE HAILING US."); /* 0233 */

// [DR-1.0.1 #152] T-3.3's 25 strings are sf3_frame.c's, their only reader (CP_152 D-1).

// [DR-1.0.1 #153] T-3.4's str_asteroid_field_ahead (02DE) is sf3_travel.c's, its only reader
// (CP_153 D-1).

// [DR-1.0.1 #155] T-4.1's strings are their readers': str_nav, str_no_destination_fmt, str_maam
// and str_sir sf3_nav.c's, the other eight sf3_navmap.c's (CP_155 D-1, D-6).

// [DR-1.0.1 #156] T-4.2's five strings are sf3_navmap.c's, their only reader (CP_156 D-1).

// [DR-1.0.1 #157] T-4.3's str_nav_none (1C59) is sf3_nav.c's, its only reader (CP_157 D-1).

// [DR-1.0.1 #160] T-5.2's str_no_helmsman_jam (0893) and str_too_close_to_jam_fmt (086C) are
// sf3_jam.c's, their only reader (CP_160 D-1).

// [DR-1.0.1 #161] T-5.3's ten strings are sf3_crew.c's, their only reader (CP_161 D-1).
// str_radar stays: crew_heal_travel_days reads its tail "r", C8's radar loader the whole.
SPACE_STRING(str_radar, 6, "radar"); /* 06E6 */

// [DR-1.0.1 #162] T-5.4's str_planet0 (0FFA) is sf3_view.c's, its only reader (CP_162 D-1).

// [DR-1.0.1 #163] T-5.5's str_spelljam, str_speed_fmt, str_heading_fmt, str_destination_fmt and
// str_location_fmt are sf3_frame.c's, their only reader, with str_wildspace (CP_163 C-12).
// str_panel_number_fmt stays: speed_text reads it, and C8's combat_panel_draw (CODE_04E5:154E).
SPACE_STRING(str_panel_number_fmt, 3, "%d"); /* 024D */

// [DR-1.0.1 #164] T-5.6's str_citadel_immune (101B) and str_enemy_netting_destroyed (1002) are
// sf3_particles.c's, their only reader (CP_164 C-7).

// [DR-1.0.1 #165] T-5.7's ten strings are sf3_menus.c's, their only reader (CP_165 C-6).

// [DR-1.0.1 #167] T-6.1's str_neogi_raid (1C4E) and str_view_itm_mn (1C42) are sf3_nav.c's, their
// only reader (CP_167 D-4).

// [DR-1.0.1 #279] "OUT OF CARGO SPACE." (3A34) has two readers, sf3_shop.c's GD:PD-82 refusal and
// sf3_trade.c's (TA-1.0.1.9 §4.2, §4.8, AD-6; IP-1.0.1.9 §1; CP_279 D-2), so it is here.
SPACE_STRING(str_shop_out_of_space, 20, "OUT OF CARGO SPACE."); /* 3A34 */

// [DR-1.0.1 #239] OVL34's "%d" (45E5) has two readers, sf3_assign.c's ASSIGN CREW counts and
// sf3_shipmenu.c's ship_repair default, so it is here (TA-1.0.1.8 §4.2; CP_239 D-6).
SPACE_STRING(str_crew_count_fmt, 3, "%d"); /* 45E5 */

#endif
