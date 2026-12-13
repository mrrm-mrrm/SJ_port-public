// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #131] [DR-1.0.1 #142] [DR-1.0.1 #146] [DR-1.0.1 #152]
// [DR-1.0.1 #153] [DR-1.0.1 #155] [DR-1.0.1 #156] [DR-1.0.1 #157] [DR-1.0.1 #159] [DR-1.0.1 #160]
// [DR-1.0.1 #161] [DR-1.0.1 #162] [DR-1.0.1 #163] [DR-1.0.1 #164] [DR-1.0.1 #165]
// [DR-1.0.1 #188] [DR-1.0.1 #189] [DR-1.0.1 #191] [DR-1.0.1 #192] [DR-1.0.1 #219] Public header of
// module game/space: SF3: wildspace, travel, encounters, ship combat, ports, saving and loading
// (TA-1.0.1 §3). #37 declares SF3's module entry (TA-1.0.1 §4.2; TA-1.0.1.1 §4.8). #131 adds
// TA-1.0.1.5 §4.5: SF3's scene state g_sf3 with space_reset, and save_game and load_game (coding
// plan CP_131 D-1). #142 fills the scene state (TA-1.0.1.6 §4.2) and declares C6's functions and
// the later slices' that C6 calls, each a stub in space_stubs.c until its task ports it (TA-1.0.1.6
// §4.1, §4.6, §4.8, AD-1, AD-2; coding plan CP_142 D-2, D-3). #146 makes sf3_main the entry and
// declares space_calendar_init (TA-1.0.1.6 §4.3, §4.4; coding plan CP_146 D-7). #152 states
// wildspace_view_frame's contract (coding plan CP_152 D-7). #153 states T-3.4's three (coding plan
// CP_153 D-5). #155 states T-4.1's five (coding plan CP_155 D-7). #156 states T-4.2's six (coding
// plan CP_156 D-7). #157 states T-4.3's three (coding plan CP_157 D-4). #159 states T-5.1's nine
// (coding plan CP_159 D-11). #160 states T-5.2's five (coding plan CP_160 D-7). #161 states T-5.3's
// six (coding plan CP_161 D-8). #162 states T-5.4's seven (coding plan CP_162 D-6). #163 states
// T-5.5's ten (coding plan CP_163 D-4). #164 states shot_impacts_update's contract (coding plan
// CP_164 D-3). #165 states T-5.7's three (coding plan CP_165 D-5). #188 states T-3.1's nine
// (coding plan CP_188 D-7). #189 states filereq_run's contract (coding plan CP_189 D-12). #191
// states the two dialogs' contracts and declares C8's combat_panel_setup (coding plan CP_191 D-5).
// #192 states disk_menu's contract with the dialogs' (coding plan CP_192 D-5). #219 adds C8's
// scene state and PARLEY (TA-1.0.1.8 §4.2) and declares C8's 96 functions with their final
// prototypes and C9's four stubs (TA-1.0.1.8 §4.3-§4.9, AD-2; coding plan CP_219 D-1 to D-3).
// [DR-1.0.1 #221] #221 states T-1.3's five (coding plan CP_221 D-7). [DR-1.0.1 #223] #223 states
// T-2.1's six (coding plan CP_223 D-9). [DR-1.0.1 #224] #224 states T-2.2's seven (coding plan
// CP_224 D-10). [DR-1.0.1 #225] #225 states T-2.3's five (coding plan CP_225 D-8).
// [DR-1.0.1 #228] #228 states T-3.1's twelve (coding plan CP_228 D-9). [DR-1.0.1 #229] #229
// states T-3.2's seven (coding plan CP_229 D-6). [DR-1.0.1 #230] #230 states T-3.3's two (coding
// plan CP_230 D-3). [DR-1.0.1 #231] #231 states T-3.4's two with the AI seam's types and
// space_sailors_hp_store (coding plan CP_231 D-1). [DR-1.0.1 #232] #232 states T-3.5's four
// (coding plan CP_232 D-1). [DR-1.0.1 #233] #233 states T-3.6's five (coding plan CP_233 D-1).
// [DR-1.0.1 #235] #235 states T-4.1's three (coding plan CP_235 D-3).
// [DR-1.0.1 #236] #236 states T-4.2's weapons_select_dialog (coding plan CP_236 D-6).
// [DR-1.0.1 #237] #237 states T-4.3's two (coding plan CP_237 D-5).
// [DR-1.0.1 #238] #238 states T-4.4's six (coding plan CP_238 D-6).
// [DR-1.0.1 #239] #239 states T-4.5's six (coding plan CP_239 D-7).
// [DR-1.0.1 #243] #243 states T-5.1's four (coding plan CP_243 D-5).
// [DR-1.0.1 #244] #244 states T-5.2's four (coding plan CP_244 D-4).
// [DR-1.0.1 #265] #265 adds C9's scene state and STORY_TAGS (TA-1.0.1.9 §4.2) and declares C9's 63
// functions with their final prototypes in place of TA-1.0.1.8 §4.9's four stubs (TA-1.0.1.9
// §4.3-§4.10, AD-2; coding plan CP_265 D-1 to D-3). [DR-1.0.1 #267] #267 states T-2.1's eight
// (coding plan CP_267 D-10). [DR-1.0.1 #270] #270 states T-3.1's five (coding plan CP_270 D-9).
// [DR-1.0.1 #274] #274 states T-4.3's four (coding plan CP_274 D-11).
// [DR-1.0.1 #339] #339 declares TA-1.0.1.11 §4.1's eleven, states the exec, the branch and
// load_game's snapshot case (coding plan CP_339 D-2, D-4 to D-6).
// [DR-1.0.1 #340] #340 states board_result_apply's contract and declares board_member_merge
// (coding plan CP_340 D-4).
#ifndef SJ_GAME_SPACE_SPACE_H
#define SJ_GAME_SPACE_SPACE_H

// [DR-1.0.1 #340] bool, board_member_merge's officer flag (CP_340 D-4).
#include <stdbool.h>
#include <stdint.h>

// [DR-1.0.1 #142] The record types (World, PARTY, the SPACE_* records, PLANET, MAP_POI,
// CHARACTER, SHIP, ITEM, POINT, DRAWBUF, BorlandRand) and GADGET.
#include "engine/gui/gui.h"
#include "game/world/world.h"
// [DR-1.0.1 #219] FILEOBJ (coding plan CP_219 D-1).
#include "engine/files/files.h"
// [DR-1.0.1 #265] MDA_ANIM, until now only through gui.h (coding plan CP_265 D-1).
#include "engine/anim/anim.h"

// [DR-1.0.1 #37] [DR-1.0.1 #146] SF3's module entry, called by app's dispatcher with the start mode
// (3 from SJ, 2 and 4-9 from OTC): the engine started (lib_init(3)), the calendar's subscriptions,
// the mouse at (150, 100), the seed from brand_time, the cursor MOU2, then game_run; the cursor
// freed when the loop ends, and returning is X2 (TA-1.0.1.6 §4.4).
void sf3_main(int16_t start_mode);

// [DR-1.0.1 #146] Port-only (TA-1.0.1.6 §4.3): SF3's subscriptions, air_daily_update to
// CALENDAR_MINUTE and travel_day_update to CALENDAR_DAY; sf3_main calls it right after lib_init.
void space_calendar_init(void);

// [DR-1.0.1 #142] TA-1.0.1.6 §4.2, AD-5 (GD-1.0.1 PD-19): the view's sprite records, 20 shots,
// 12 debris and the enemy; the original had 25.
enum { VIEW_SPRITES_MAX = 33 };

// [DR-1.0.1 #142] An object projected into the view (SJ_decomp annotations/types/core.h
// VIEW_SPRITE): a host struct, no file holds it (TA-1.0.1.6 AD-3).
typedef struct VIEW_SPRITE {
    int16_t x, w, h, y;
    int32_t dist;
    int16_t mode;
    uint8_t *image;
} VIEW_SPRITE;

// [DR-1.0.1 #131] [DR-1.0.1 #142] TA-1.0.1.6 §4.2 (TA-1.0.1.5 §4.5 began it): SF3's variable
// globals outside the save image that a C6, C8 or C9 function reads or writes, in DGROUP order,
// each under its name less g_ (TA-1.0.1 AD-7; TA-1.0.1.6 AD-3; [DR-1.0.1 #219] TA-1.0.1.8 §4.2,
// AD-3; [DR-1.0.1 #265] TA-1.0.1.9 §4.2, AD-3). A later slice adds its globals at their DGROUP
// places.
typedef struct Sf3SceneState {
    int8_t nav_planet, nav_poi;                  /* 009A, 009B */
    uint8_t status_panel_redraw;                 /* 00E6 */
    int16_t nav_marker_color;                    /* 00E7 */
    int16_t quit_to_dos;                         /* 00F3 (C5) */
    int32_t weapon_blink_frame;                  /* 015E [DR-1.0.1 #219] */
    uint8_t ai_weave_side;                       /* 0162 [DR-1.0.1 #219] */
    int32_t ai_weave_time;                       /* 0163 [DR-1.0.1 #219] */
    int16_t dust_outward;                        /* 06E4 */
    uint8_t turn_rate;                           /* 0706 */
    uint8_t enemy_turn_rate;                     /* 0707 [DR-1.0.1 #219] */
    POINT wild_drawbuf_pos, wild_drawbuf_margin; /* 2198, 219C */
    int16_t dust_drift_input;                    /* 59AD: never written */
    int16_t start_mode;                          /* 6648 */
    uint8_t *mouse_cursor_image;                 /* 664A */
    ROL port_ledger;                             /* 674E [DR-1.0.1 #265]: the docked port's */
    VIEW_SPRITE view_sprites[VIEW_SPRITES_MAX];  /* 6778 */
    uint8_t *icon_weapon_ready[5], *icon_weapon_loading, *icon_weapon_broken; /* 693A-6952 */
    uint8_t *icon_enemy_ship[8], *icon_own_ship[8];                           /* 6956, 6976 */
    /* 69C6-6A36 */
    uint8_t *shot_images[18], *view_frame_images[5], *effect_images[5], *sun_images[5];
    uint8_t *debris_images[5], *planet_images[8], *enemy_ship_images[9]; /* 6A5A-6A8E */
    GADGET *panel_saved_chain;                                           /* 6AB2 */
    GADGET *parley_buttons;                                              /* 6AB6 [DR-1.0.1 #219] */
    uint8_t *status_panel_image2, *status_panel_image;                   /* 6ADC, 6AE0 */
    GADGET *combat_buttons, *nspace_buttons;                             /* 8B23, 8B27 */
    uint8_t *save_op_buffer;                                             /* 8B3B: 22,000 bytes */
    DRAWBUF *wild_drawbuf;                                               /* 8B3F */
    int16_t nav_marker_under;                                            /* 9FEE */
    // [DR-1.0.1 #219] Port-only (GD-1.0.1 PD-36, TA-1.0.1.8 AD-10): -1 until a parley sets
    // PARLEY.mode.
    int16_t parley_mode;
} Sf3SceneState;
extern Sf3SceneState g_sf3;

// [DR-1.0.1 #131] [DR-1.0.1 #142] Port-only: g_sf3 at SF3's program image (TA-1.0.1.6 §4.2): zero
// and NULL, but nav_planet -1, nav_poi -1, status_panel_redraw 1, nav_marker_color 0Fh,
// dust_outward 1 and turn_rate 1, the fields src/sf3/GLOBALS.tsv marks initialized, [DR-1.0.1 #219]
// and enemy_turn_rate 1 (GLOBALS.tsv init yes) and the port-only parley_mode -1 (TA-1.0.1.8
// §4.2); [DR-1.0.1 #265] port_ledger zero: GLOBALS.tsv no initializer (TA-1.0.1.9 §4.2). app_start
// adds it right after title_reset (TA-1.0.1.5 §4.6).
void space_reset(void);

// [DR-1.0.1 #131] Saves the game under name (TA-1.0.1.5 §4.5; GD-1.0.1 PD-25): 0 when saved, 7 when
// nothing was (DEFAULT.NAM and every file of that name as they were). "temp" is C11's snapshot into
// the hand-off store, without DEFAULT.NAM. name is the caller's writable buffer with the original's
// room (TA-1.0.1.5 AD-8): the extension cut, then .gsf, .pty and .sfi appended in turn, so it ends
// as the cut name + ".sfi", or, when it is g_sprintf_buf, as "port70.rol" laid over it by the
// .SFI's build. A current-game file that cannot be read is the original's error exit (AD-10).
// [DR-1.0.1 #184] The three files' bytes and g_world.owners become the save's one file (TA-1.0.1.7
// §4.4): DEFAULT.NAM and the file NAME_save.sav are written both or neither ("temp": the entry
// TEMP_SAVE.SAV alone). A .gsf name that does not resolve or lies in the root (A;B, A.B, C:\X,
// another drive, the empty name) is 7 with nothing written (GD-1.0.1 RL-20); CON and COM5 save.
int16_t save_game(char *name);

// [DR-1.0.1 #131] Loads the game of the .GSF name (TA-1.0.1.5 §4.5; GD-1.0.1 PD-25, RL-18): 0 when
// loaded, the World, the party and the current game's state files rewritten; 7 when not, nothing
// changed. name is left as given (TA-1.0.1.5 AD-8), except that g_sprintf_buf ends a load that
// succeeds as "port70.rol" laid over it. [DR-1.0.1 #226] A save with an enemy (enemy_present)
// rebuilds it (TA-1.0.1.8 §4.8): the citadel for the saved picture 'b', else ship_load of
// enemy_ship_type, its weapons_items the enemy's items and its weapons bytes the save's, then
// speed, maneuver, hull and maneuver_base from the game block's copies. One in combat (combat_state
// 1) redraws the panel with the combat buttons chained after it, resets the dispatcher, draws the
// buttons and runs combat_panel_setup; not docking, the enemy's nine images are freed and loaded
// for the rebuilt picture (CITADEL, NULL: error_exit(150h); else shp<picture>s0-8, NULL:
// error_exit(158h)). No panel there is FATAL_PORT "load_game"; neither branch writes a caller's
// buffer. [DR-1.0.1 #184] The save is the one file name reaches (NAME_save.sav:
// TA-1.0.1.7 §4.4), its owners loaded with the World; the .pty and .sfi names are still formed and
// one that does not fit fails the load. A missing or unreadable file, or a refused name (the empty
// one among them), is 7 with nothing changed. [DR-1.0.1 #339] C11's snapshot, a name whose cut is
// "temp" (save_game's test), leaves DEFAULT.CRW, DEFAULT.PIM and CREW.PIM as they are (TA-1.0.1.11
// §4.3, AD-6); a player's TEMP arrives with its path and loads as any save (GD-1.0.1 PD-7).
int16_t load_game(char *name);

// [DR-1.0.1 #142] TA-1.0.1.6 AD-2: C6's 77 game-logic functions but sf3_main, with their final
// prototypes (§4.1): the original's, with C3's type conversion. A rule function (§4.6's table;
// AD-6) takes World *w, PARTY *party and Sf3SceneState *s before the original's parameters and
// BorlandRand *rng after them, as far as its row marks; its callers pass &g_world, &g_party,
// &g_sf3 and &g_rand, a rule function its own. Each group is a stub until the task named, in the
// file named (AD-1; IP-1.0.1.6 §1).

// [DR-1.0.1 #142] [DR-1.0.1 #146] Ported by T-2.1 (#146): space.c (game_run, game_loop),
// sf3_screen.c (TA-1.0.1.6 §4.4, §4.5).
// The screen set up (wildspace_screen_open), the mouse shown, the screen presented, game_loop.
void game_run(void);
// Until quit_to_dos: the cursor erased, game_poll until a tick, then board_enemy_ship (combat_state
// 2 or more), travel_skip_to_destination (fast_travel) or wildspace_view_frame; apply_start_mode
// once, after the first pass, while start_mode is nonzero.
void game_loop(void);
// wildspace_screen_init, sysmenu_load, screen_buttons_show, the clock resumed, the input flushed.
void wildspace_screen_open(void);
// The draw buffer, SF.PCX, game_new, the two save buffers, the 63 images, the music, wildspace_tick
// installed, Ctrl+S, the ship's speed and maneuver rules; "sf" registered.
void wildspace_screen_init(void);
// Handler "sf": the tick stopped, the buffers, images and draw buffer freed, CAPLOG.TMP deleted.
void wildspace_screen_shutdown(void);
// STANDARD (F1-F5), NSPACE and COMBAT loaded and chained, the dispatcher reset; "sysmenu"
// registered. FATAL_PORT "sysmenu_load" when STANDARD does not start with five buttons.
void sysmenu_load(void);
// Handler "sysmenu": the three chains unchained and freed. FATAL_PORT "sysmenu_free" without a
// panel.
void sysmenu_free(void);
// Every control of g_screen_buttons marked for redraw, drawn, its animations started.
void screen_buttons_show(void);

// [DR-1.0.1 #142] [DR-1.0.1 #147] Ported by T-2.2 (#147): sf3_screen.c (TA-1.0.1.6 §4.5).
// g_world for a new game: the ship at TORIL, the 8 planets, 100 stars, the ship and party read.
void game_new(void);

// [DR-1.0.1 #142] [DR-1.0.1 #148] Ported by T-2.3 (#148): sf3_start.c (TA-1.0.1.6 §4.4).
// The panel's travel buttons back, then start mode 3 loads the save DEFAULT.NAM names (none: the
// current game; no name or a failed load: load_game_dialog), any other but 2 and 4-9
// load_game_dialog; the view redrawn, the input flushed. FATAL_PORT "apply_start_mode" without a
// panel. [DR-1.0.1 #339] Modes 2 and 4-9, C11's (TA-1.0.1.11 §4.3, AD-4, AD-5, AD-7; GD-1.0.1
// PD-1): the snapshot "temp.gsf" loaded (a failed load is FATAL_PORT "apply_start_mode"), the
// names temp.gsf and temp.sfi deleted, board_result_apply; mode 4 then enemy_tactic 6, the enemy's
// speed 0, the combat song stopped (travel_song 2 becomes 1) and loot_enemy_ship; modes 5-9
// enemy_tactic 4 and flags bit 1. No requester for any of them.
void apply_start_mode(void);

// [DR-1.0.1 #142] [DR-1.0.1 #150] Ported by T-3.1 (#150): sf3_clock.c (TA-1.0.1.6 §4.3, §4.6).
// w's clock_steps and clock_seconds from mode 0-4's rates; FATAL_PORT "clock_set_rate" for another.
void clock_set_rate(World *w, int16_t mode);
// g_world's step: frame_count + 1; every clock_steps-th, the seconds added and carried into the
// minute, hour, day and year (limits by >), CALENDAR_MINUTE run at each minute carry. FATAL_PORT
// "game_clock_tick" when clock_steps is 0.
void game_clock_tick(void);
// w's air date set, quality good, air = tonnage x 106 / party's crew_alive (1 when 0) days; a ship
// whose party is 0 stores its crew (or 1), and FATAL_PORT "air_replenish" when that crew is 0.
void air_replenish(World *w, PARTY *party);
// CALENDAR_MINUTE's update on g_world: the air less the days since its date, and at 0 or below the
// refill with the next quality (fouled, deadly), then none.
void air_daily_update(void);

// [DR-1.0.1 #142] [DR-1.0.1 #151] Ported by T-3.2 (#151): sf3_tick.c (TA-1.0.1.6 §4.6).
// The TICK_HANDLER: the event's type cleared and the count + 1 on every tick; on every 6th the
// step in sf3-travel.md's order. FATAL_PORT "wildspace_tick" for a route_leg above 1 with a course,
// and while a control holds the mouse for a g_gui_active that is NULL or not a button with its
// record.
void wildspace_tick(void);

// [DR-1.0.1 #142] [DR-1.0.1 #152] Ported by T-3.3 (#152): sf3_frame.c (TA-1.0.1.6 §4.6, AD-5).
// The frame in sf3-travel.md's order: the story's encounters, the GUI event and keys, the sky, the
// stars, the sun, a planet, the shots, debris and enemy in g_sf3.view_sprites, the reports and
// messages, the instruments, the asteroid field or the docking, our hull. FATAL_PORT
// "wildspace_view_frame" for a read the original made through NULL, past a table or with a zero
// divisor (CP_152 C-14).
void wildspace_view_frame(void);

// [DR-1.0.1 #142] [DR-1.0.1 #153] Ported by T-3.4 (#153): sf3_travel.c (TA-1.0.1.6 §4.3, §4.6).
// CALENDAR_DAY's update: once per new day out of combat and not docking, identify_used cleared,
// travel_days and encounter_day, the day's encounter rolls. FATAL_PORT "travel_day_update" for a
// planet walk past the 8 images while below planet_count.
void travel_day_update(void);
// eta_days day steps (1 for 0) to the course's last waypoint, CALENDAR_DAY and CALENDAR_MINUTE at
// each, stopping in combat or at an asteroid field; fast_travel 0. route_legs 0 takes the
// original's route[-1] from the World fields before route. FATAL_PORT "travel_skip_to_destination"
// for route_legs above 2.
void travel_skip_to_destination(void);
// Not docking: the asteroid field started, its warning, the debris spawned, the 5 % encounter.
void asteroid_field_enter(void);

// [DR-1.0.1 #142] [DR-1.0.1 #155] Ported by T-4.1 (#155): sf3_nav.c (nav_menu), sf3_navmap.c
// (TA-1.0.1.6 §4.6, §4.7).
// NAV chained after the panel; SPELLJAM TO DESTINATION (the line without a course), SPELLJAM
// MANUALLY, NAVIGATE (navmap_screen), EXIT; another panel button's id is returned, else 0; the
// panel's next left NULL. FATAL_PORT "nav_menu" without a panel.
int16_t nav_menu(void);
// The map: the planets moved, the palette and the panel's next saved, navwin and NAV2, the scales,
// SET NEW COURSE, the hotspots, the cycling and the blink; on closing the palette, the view, the
// panel's next and the course from the selection. Another panel button's id is returned, else 0.
// FATAL_PORT "navmap_screen" without a panel, for a name read outside the 8 planets or 15 points,
// and for a NULL scale picture.
int16_t navmap_screen(void);
// 1 when isqrt_long of w's ship's 32-bit wrapped sys_x^2 + sys_y^2 is below 2200, else 2.
int16_t navmap_default_scale(World *w);
// Colours 64-254 moved up one (into 65-255), the old 254 into 64; the palette set.
void navmap_cycle_palette(void);
// A negative scale reads the pixel under the marker; every 25th tick later than nav_blink_tick the
// marker within the window toggles white and that colour. FATAL_PORT "navmap_blink_ship" for a
// scale outside -3..3.
void navmap_blink_ship(int16_t scale);

// [DR-1.0.1 #142] [DR-1.0.1 #156] Ported by T-4.2 (#156): sf3_navmap.c (TA-1.0.1.6 §4.7).
// The planet's pixel at (58h + sys_x / s, 4Bh - sys_y / s), s = g_navmap_scales[scale] (32, 180,
// 256), in the current colour, marked dirty. FATAL_PORT "navmap_draw_planet" for a scale outside
// 0-2.
void navmap_draw_planet(PLANET *planet, int16_t scale);
// The sun (0Eh) at the centre, then in colour 9 each of the 15 points whose sys_x and sys_y are
// both nonzero, by 256.
void navmap_draw_pois(MAP_POI *pois);
// Scale 3 and up navmap_draw_pois(g_world.game.pois); else the sun and planets first to end - 1 in
// their colours. FATAL_PORT "navmap_draw_planets" for a planet outside 0-7.
void navmap_draw_planets(int16_t first, int16_t end, int16_t scale);
// The 5 x 5 outline around the ship (4) or the selected planet or point (0Eh) when the scale shows
// it and it lies within 73 x 60 of the centre. FATAL_PORT "navmap_draw_selection" for a scale
// outside 0-4 with no planet selected, a planet outside 0-7 or a point outside 0-14.
void navmap_draw_selection(int16_t scale);
// The controls after last freed, then one hidden 6 x 5 hotspot (ids 1Ah up, group 100) per object
// of the scale: 4 the 15 points, 1-3 the planets 0-3, 4-7, 0-7. FATAL_PORT
// "navmap_hotspots_create" for a scale outside 0-4.
void navmap_hotspots_create(GADGET *last, int16_t scale);
// Saving off, the status panel image and its SPEED, HEADING, DESTINATION and LOCATION lines from
// (x, y), saving on. FATAL_PORT "nav_status_panel_draw" for a NULL status_panel_image and a docked
// planet outside 0-7.
void nav_status_panel_draw(int16_t x, int16_t y);

// [DR-1.0.1 #142] [DR-1.0.1 #157] Ported by T-4.3 (#157): sf3_nav.c (TA-1.0.1.6 §4.6, §4.7).
// s's nav_planet -1: w's route_legs 0 and destination "None", nothing else; else one leg from
// waypoint 0 to that planet, its name, both waypoints its position, then course_apply_nav_error on
// party and rng. FATAL_PORT "course_set_to_planet" for a planet outside -1..7, before any write.
void course_set_to_planet(World *w, PARTY *party, Sf3SceneState *s, BorlandRand *rng);
// As course_set_to_planet with s's nav_poi and w's 15 points (not tested for being found);
// FATAL_PORT "course_set_to_poi" for a point outside -1..14.
void course_set_to_poi(World *w, PARTY *party, Sf3SceneState *s, BorlandRand *rng);
// The navigator's error on w's two waypoints from party's bridge skill, the ship's distance to
// route[0] and rng's roll: nothing, the cells jittered by up to 800 or 2000, or the sys by up to 4
// and then the cells by up to 800; 1, 5 or 9 draws.
void course_apply_nav_error(World *w, PARTY *party, BorlandRand *rng);

// [DR-1.0.1 #142] [DR-1.0.1 #159] Ported by T-5.1 (#159): sf3_move.c (TA-1.0.1.6 §4.6, AD-6,
// AD-8).
// a and b in one frame: the same system and cells their x, y; the same system and cells within 1
// a's x, y and b's moved a cell (b.x + 15536 or -15536 - b.x: the 50000 quirk); the same system
// the cells; else the sys.
void space_pos_common_frame(SPACE_POS *a, SPACE_POS *b, int32_t *ax, int32_t *ay, int32_t *bx,
                            int32_t *by);
// One step by the flight mode (0 x, y at speed + 1 away from 0; 1-2 cells; 3-4 sys; others none),
// then the carries at +-25000 into the next level.
void space_object_move(SPACE_OBJECT *obj);
// The orbit steps w's planet owes since its orbit date, by its unit and period, & 3FFh. FATAL_PORT
// "planet_orbit_steps_due" for a planet outside 0-7 or a unit outside 1-3; a period of 0 is the
// original's error_exit(3FCh).
int16_t planet_orbit_steps_due(World *w, int16_t planet);
// The planet steps along its orbit, its sys from orbit and angle, the clock its orbit date; our
// ship, the debris and a present enemy in its old system square go with it. FATAL_PORT
// "planet_orbit_advance" for a planet outside 0-7.
void planet_orbit_advance(World *w, int16_t planet, int16_t steps);
// 1 when w's ship is within the planet's docking range (dist_approx / divisor, less margin, below
// 32). FATAL_PORT "ship_at_planet" for a planet outside 0-7 and a divisor of 0 that is reached.
int16_t ship_at_planet(World *w, int16_t planet, int32_t divisor, int32_t margin);
// 1 when the planet's cell (0, 0) lies in the ship's step: within 16 cells across the heading and
// 1 to speed - 1 ahead. FATAL_PORT "planet_in_jam_path" for a planet outside 0-7.
int16_t planet_in_jam_path(World *w, int16_t planet);
// w's collision (1 the enemy, 2 a debris, 3 a planet; 0 none) and debris' active bytes; 0 on a
// collision, else 1. FATAL_PORT "ship_collision_test" for a debris walk past the 12.
int16_t ship_collision_test(World *w, int32_t range, int16_t min_size);
// w's ship put out of the planet's orbit beyond scale x 32 + extra cells, heading kept, stopped.
// FATAL_PORT "ship_leave_planet" for a planet outside 0-7.
void ship_leave_planet(World *w, int16_t planet, int32_t scale, int32_t extra);
// w's helm_frame the frame count, s's turn_rate 1.
void helm_idle(World *w, Sf3SceneState *s);

// [DR-1.0.1 #142] [DR-1.0.1 #160] Ported by T-5.2 (#160): sf3_jam.c (TA-1.0.1.6 §4.6, AD-6, AD-8;
// GD-1.0.1 PD-67).
// The flight mode (compared unsigned with 4): 0 normal flight (a spelljamming ship's speed back to
// game.ship.speed's byte, the 20 streaks cleared), 1-4 speed 15, 250, 2, 24; the clock's rate set;
// from normal flight sound 6 when the sound is on; 5 up and the negatives change nothing.
void spelljam_set_mode(int16_t mode);
// SPELLJAM: a helmsman and no collision within 5000 (else the box or the line), the view and dust
// cleared, the travel panel back from combat, then mode 4 (with a course the autopilot on, the
// course steered, the ETA and the view frame). FATAL_PORT "spelljam_start" for a NULL
// g_panel_last_button where it is read (without a course always; with one in combat).
void spelljam_start(void);
// w's ship turned toward course_heading: to port by 1 within 6, else 4, up to 200h; else to
// starboard by 4; & 3FFh.
void ship_turn_to_course(World *w);
// Our ship's step: on a course with the autopilot the jam mode or the turn; else a ram order's
// bearing to the enemy; then space_object_move. A ram distance of 0 after the doubling clears
// ram_order and steers nothing (GD-1.0.1 PD-67).
void ship_move_update(void);
// The autopilot: the sun's detour below 305, the jam mode by the waypoint's distance, the course
// steered when the distance grew by more than 2. FATAL_PORT "course_steer_update" for a route_leg
// outside 0-1.
void course_steer_update(void);

// [DR-1.0.1 #142] [DR-1.0.1 #161] Ported by T-5.3 (#161): sf3_crew.c (TA-1.0.1.6 §4.6, AD-6, AD-8;
// GD-1.0.1 RL-5, PD-68).
// party's officers alive and the crew file's living sailors counted (officers_alive, crew_alive),
// w's archers, crew_attack and crew_ac (16-bit averages), crew_hp (officers, then the living
// sailors), the gunners, sailing and spare crew and the ship's crew. FATAL_PORT "crew_census"
// without DEFAULT.CRW, with nobody alive and for a 111th living sailor; error_exit(30h) when the
// items' block cannot be allocated.
void crew_census(World *w, PARTY *party);
// ship's maneuver from party's sailing crew and the penalty (unknown_196 0 and a nonzero party:
// maneuver_base + 3, 2 or 1, capped at 5), then w's weapon timers from w's ship and party's
// gunners.
void ship_crew_update(World *w, PARTY *party, SHIP *ship, int16_t maneuver_penalty);
// ship's speed by its helm from party's helmsman's level (a ship whose party is 0: the penalty's
// or rng's), less the penalty's low byte, a negative byte 0.
void ship_speed_update(PARTY *party, SHIP *ship, int16_t penalty, BorlandRand *rng);
// w's travel_days of rest for party's officers and the crew file's sailors above -10 hit points
// (at most hp_max, conditions cleared; the officers' identify_used too); travel_days 0. FATAL_PORT
// "crew_heal_travel_days" without DEFAULT.CRW.
void crew_heal_travel_days(World *w, PARTY *party);
// One level for ch when its xp has earned it (not past 11, a cleric 10): the hit dice on rng with
// g_con_hp_bonus, the xp cut when it earns more; 1, else 0. level_for_experience's FATAL_PORT for a
// class outside the six; FATAL_PORT "char_level_up" for CON 20 or more.
int16_t char_level_up(CHARACTER *ch, BorlandRand *rng);
// The levels on docking: the crew file's living sailors and the living officers (hit points from
// game.crew_hp) on g_rand, the pool's xp, the boxes, DEFAULT.PTY written. FATAL_PORT
// "crew_advance_levels" without DEFAULT.CRW.
void crew_advance_levels(void);

// [DR-1.0.1 #142] [DR-1.0.1 #162] Ported by T-5.4 (#162): sf3_view.c (TA-1.0.1.6 §4.6, AD-5, AD-6,
// AD-8; GD-1.0.1 PD-67).
// obj in viewer's view, rotated by w's ship heading and view: sprite->dist always; 0 behind,
// beyond 80 columns or not past the threshold (165, 400 for kinds 2 and 3 and pushed objects);
// else the sprite (image by kind, scaled, x = 100 X / Z + 8, y = alt + 7, kind 0 moved by its
// offsets and w's view_last_yoffset set) and 1. FATAL_PORT "view_project_object" for a frame past
// its kind's table, an image NULL where its size is read and a kind-0 image of width or height 0.
int16_t view_project_object(World *w, SPACE_OBJECT *viewer, SPACE_OBJECT *obj, VIEW_SPRITE *sprite,
                            uint8_t **images);
// view_project_object when obj is in viewer's system square within one cell each way, else 0.
int16_t view_project_nearby(World *w, SPACE_OBJECT *viewer, SPACE_OBJECT *obj, VIEW_SPRITE *sprite,
                            uint8_t **images);
// The sun (square 0, 0) as a kind-2 object of size 2000 with s's sun_images.
int16_t view_project_sun(World *w, Sf3SceneState *s, SPACE_OBJECT *viewer, VIEW_SPRITE *sprite);
// Another square: the planet's loaded image freed, 0. Its square: the image loaded on first use
// (w's day_update_forced 1, error_exit(76Fh) when NULL), then a kind-3 object projected.
// FATAL_PORT "view_project_planet" for an index past the 8 images or an unknown_24 past the 9
// sizes.
int16_t view_project_planet(World *w, SPACE_OBJECT *viewer, PLANET *planet, VIEW_SPRITE *sprite,
                            uint8_t **images);
// index into the 54-word order list before the first record not farther than dist (sign-extended),
// the rest moved up. FATAL_PORT "view_sort_insert" for no -1 in 54 words or an entry past the 33
// records.
void view_sort_insert(VIEW_SPRITE *sprites, int16_t dist, int16_t *order, int16_t index);
// One star's pixel when more than 165 ahead within the view's columns 8-A7h.
void view_draw_star(SPACE_OBJECT *viewer, SPACE_STAR *star);
// w's fire_arc, enemy_fire_arc and enemy_bearing from the ship's and the enemy's common frame; at a
// distance of 0 all three kept (GD-1.0.1 PD-67).
void combat_arcs_update(World *w);

// [DR-1.0.1 #142] [DR-1.0.1 #163] Ported by T-5.5 (#163): sf3_particles.c, sf3_frame.c
// (TA-1.0.1.6 §4.6, AD-6, AD-8).
// w's dust_shift toward s's dust_drift_input's sign (within -79..79), s's dust_outward from the
// ship's speed and view, then dust's 30: a free one starts (w's last_speed, 1 in 20) at its edge or
// pushed out, an active one moves by (dx, dy) or sideways by |dx|.
void space_dust_update(World *w, Sf3SceneState *s, SPACE_DUST *dust, BorlandRand *rng);
// dust's 30 as pixels at (57h + x + shift, 4Ah - y); a particle outside the drawn area, or within
// 20 x 17 of the centre in the inward flow, freed with g_world's record of the same index.
void space_dust_draw(SPACE_DUST *dust);
// w's 20 streaks: a free one starts below 7 of 10 in one of 8 directions, an active one moves,
// grows on odd frames and is freed beyond 80 x 68.
void jam_streaks_update(World *w, BorlandRand *rng);
// g_world's active streaks as lines clipped to g_view_rect; one wholly outside freed.
void jam_streaks_draw(void);
// A debris into w's first free slot below debris_max, dist ahead of the ship (aside when turning),
// moved once; 5 draws, 6 turning; none free, nothing. FATAL_PORT "debris_spawn" for a walk reaching
// index 12.
void debris_spawn(World *w, int16_t dist, BorlandRand *rng);
// w's moving debris moved; every |unknown_24| + 20 frames their alt drifts, beyond 68 freed.
void debris_drift_update(World *w);
// w's active debris turned away from the first later near one (drift within 7, distance below
// 40) and it from them; 2 draws a bounce. FATAL_PORT "debris_bounce_update" for a debris_max above
// 12.
void debris_bounce_update(World *w, BorlandRand *rng);
// clearvw at (2Ch, 0), then (not docking, spelljamming or with an event pending) the view
// direction's frame; saving left off. FATAL_PORT "view_frame_draw" for a NULL image it draws.
void view_frame_draw(void);
// "%d" of w's ship speed, or "SPELLJAM" spelljamming, into buf (at least 9 bytes); returns buf.
char *speed_text(World *w, char *buf);
// The status panel images (the second once, on status_panel_redraw) and its SPEED, HEADING,
// DESTINATION and LOCATION lines from (x, y). FATAL_PORT "status_panel_draw" for a NULL image it
// draws and a docked planet outside 0-7.
void status_panel_draw(int16_t x, int16_t y);

// [DR-1.0.1 #142] [DR-1.0.1 #164] Ported by T-5.6 (#164): sf3_particles.c (TA-1.0.1.6 §4.6, AD-8).
// The shots touching a ship (space_pos_within): ours on the enemy (the citadel's line, the flash,
// the damage by our slot's mode), our small arms stopped, the enemy's on us (the damage by its
// slot's mode), with the original's quirks (GD-1.0.1 §13). FATAL_PORT "shot_impacts_update" for
// an effect, weapon or crew index outside its array (GD-1.0.1 RL-4).
void shot_impacts_update(void);

// [DR-1.0.1 #142] [DR-1.0.1 #165] Ported by T-5.7 (#165): sf3_menus.c (TA-1.0.1.6 §4.3, §4.6,
// AD-8).
// Not docking the enemy's images freed; the view and the op area saved into g_save_buffer and
// save_op_buffer; button 1-5's menu (DISK and NAVIGATE refused docked; the crew menu's heal days
// with CALENDAR_MINUTE) while each returns another button below 6; the chain, the areas and the
// animations back, saving 1; in combat not docking the enemy's views reloaded. FATAL_PORT
// "sysmenu_run" without a panel and for a NULL save buffer.
void sysmenu_run(int16_t button);
// planet_images_free(0), the line, DOCK<planet> after the panel: the ports, REPLENISH AIR, LEAVE
// ORBIT (a ship and a helm), another panel button through sysmenu_run, ESC or a right release
// leaves; the panel, the picture and the palette back. FATAL_PORT "planet_orbit_menu" for a planet
// outside 0-7 and without a panel. [DR-1.0.1 #265] A port's port_screen gets the original's DI as
// its esc_result (TA-1.0.1.9 §4.1, AD-5): 30 from the entry, then the air's whole months (air / 30,
// signed) after REPLENISH AIR with a ship and after each port's refill; the refusals keep it.
void planet_orbit_menu(int16_t planet);
// keep 0: s's loaded planet images below w's planet_count freed and cleared; else nothing.
// FATAL_PORT "planet_images_free" for a walk reaching index 8.
void planet_images_free(World *w, Sf3SceneState *s, int16_t keep);

// [DR-1.0.1 #142] [DR-1.0.1 #167] Ported by T-6.1 (#167): sf3_frame.c, sf3_nav.c (TA-1.0.1.6 §4.6,
// §4.7, AD-8).
// (x1, y1)-(x2, y2) shown shifted 3 pixels right and down times times, a BIOS tick each, then put
// back; g_save_buffer and save_op_buffer hold the area. FATAL_PORT "view_shake" for a side below
// 4, an area above 22,000 bytes or a NULL buffer.
void view_shake(int16_t times, int16_t x1, int16_t y1, int16_t x2, int16_t y2);
// 7 when one of the captain's 16 items is the sceptre (id 7Dh), else 0.
int16_t captain_has_sceptre(void);
// Stage 5's arrival: without the sceptre an encounter (story_count 1 around it); with it stage + 1,
// briefing 5 and the NEOGI RAID point in the first free slot (else slot 14); story_arg 0.
void story_stage5_arrive(void);

// [DR-1.0.1 #219] The parley's state (SJ_decomp annotations/types/core.h PARLEY, 5 bytes):
// parley_run's local, a host struct; no file holds it (TA-1.0.1.8 §4.2, AD-3).
typedef struct PARLEY {
    uint8_t mode;
    int16_t choice;
    int8_t gold_pct, cargo_pct;
} PARLEY;

// [DR-1.0.1 #265] The tags of a STORY.LIB entry (SJ_decomp annotations/types/core.h STORY_TAGS, 19
// bytes; docs/formats/LIB.md "STORY"): story_read_tags builds it from the entry's text,
// mission_offer reads it; a host struct, never stored (TA-1.0.1.9 §4.2, AD-3; coding plan CP_265
// D-2).
typedef struct STORY_TAGS {
    int32_t reward_bonus, reward;
    uint8_t port_mission, delivery, ship_mission, port_ship_kind, planet_a, planet_b, port,
        not_planet, ship_type, ship_kind, prestige;
} STORY_TAGS;

// [DR-1.0.1 #142] [DR-1.0.1 #219] TA-1.0.1.8 AD-2: C8's 96 game-logic functions with their final
// prototypes (§4.3-§4.8): the original's, with C3's type conversion. A rule function (§4.4's
// table; AD-4) takes World *w, PARTY *party and Sf3SceneState *s before the original's parameters
// and BorlandRand *rng after them, as far as its row marks (TA-1.0.1.6 §4.6); its callers pass
// &g_world, &g_party, &g_sf3 and &g_rand, a rule function its own. Every other one keeps the
// original's prototype. Each group is a stub in space_stubs.c until the task named, in the file
// named (TA-1.0.1.8 AD-1; IP-1.0.1.8 §1; coding plan CP_219 D-3); that task states its contracts.

// [DR-1.0.1 #219] [DR-1.0.1 #221] Ported by T-1.3 (#221): sf3_caplog.c (TA-1.0.1.8 §4.5, AD-6,
// AD-17). CAPLOG.TMP is the hand-off store's, CAPLOG.LOG the current game's (TA-1.0.1 §4.3).
// w's date "%d%s of %s, %d" in buf (at least 22 bytes; returns buf), the month search's and the
// suffix's quirks kept ("31th of JAN" for day 30, "3nd"), the year + 1992 in 16 bits. FATAL_PORT
// "caplog_date_text" for a day outside 0-365.
char *caplog_date_text(World *w, char *buf);
// At log_depth 0 the date (in g_sprintf_buf) appended; log_depth + 1 in 16 bits; then
// EV_LOG_BEGIN with a NULL text.
void caplog_entry_begin(World *w);
// text appended at CAPLOG.TMP's end (opened "r", else "w"), then EV_LOG_APPEND with text.
// FATAL_PORT "caplog_append" when neither open gives an object.
void caplog_append(char *text);
// A nonzero log_depth less 1 in 16 bits; at 0 "\n" appended and CAPLOG.TMP, when it opens,
// appended to CAPLOG.LOG (created when missing; error_exit(118h) when it cannot be) in 200-byte
// chunks through g_sprintf_buf and removed. EV_LOG_END with a NULL text at every call.
void caplog_entry_end(World *w);
// The fight's lines: our hull's loss since encounter_hull (none; light, some above 30 %, heavy
// above 50 %), party's crew (" No crew lost." or " 9 crew lost in the battle.": GD-1.0.1 RL-5), the
// enemy's hull left (full none, 0 no line; heavy below 50 %, some below 60 %, else light), 16-bit
// products; then caplog_entry_end(w). Only w's log_depth changes. FATAL_PORT
// "caplog_encounter_summary" for a hull_max of 0 that is divided by.
void caplog_encounter_summary(World *w, PARTY *party);

// [DR-1.0.1 #219] [DR-1.0.1 #223] Ported by T-2.1 (#223): sf3_enemy.c (TA-1.0.1.8 §4.3, AD-4,
// AD-17). Each draws only from rng, in the original's order.
// The personality: the first planet below w's planet_count whose image s holds (none: deep space)
// picks the d100 table, then the asteroid field's, the mission's and the story's overrides and the
// re-roll of a 6, 7 or 9; writes nothing. FATAL_PORT "enemy_personality_roll" for a walk reaching
// index 8 still below planet_count.
int16_t enemy_personality_roll(World *w, Sf3SceneState *s, BorlandRand *rng);
// The ship type (returned) and crew kind (*kind) by personality, then the mission's and the
// story's overrides; only w's enemy_type is written; no roll gives kind 13. FATAL_PORT
// "enemy_ship_roll" for a personality outside 0-11 that no override gives a kind.
int16_t enemy_ship_roll(World *w, int16_t personality, int16_t *kind, BorlandRand *rng);
// ship's helm: hull_max below 50 by a d100 (illithids' series helm, neogi's life jammer), else a
// major helm; personalities 6 and 7 none.
void enemy_helm_roll(SHIP *ship, int16_t kind, int16_t personality, BorlandRand *rng);
// ship's options by the personality's chain (6, 7, 9: the hull damaged, then a drawn personality's
// chain); a personality outside 0-11 nothing.
void enemy_ship_options_roll(SHIP *ship, int16_t personality, int16_t kind, BorlandRand *rng);
// count records of cargo.crg's first..last appended to the open file, its count word + count, the
// amount from w's enemy cargo_capacity, percent and the price. FATAL_PORT "enemy_cargo_add" for a
// count of 0 and for w's enemy_market above 5.
void enemy_cargo_add(World *w, int16_t percent, int16_t count, int16_t first, int16_t last,
                     FILEOBJ *file, BorlandRand *rng);
// OP.CRG (the current game's) made anew, with the personality's cargo by g_cargo_chance (10 and 11
// always) or empty, w's enemy_market, then w's enemy_gold from treasure_level. error_exit(94h) or
// (E3h) when OP.CRG cannot be made; FATAL_PORT "enemy_cargo_generate" for a personality outside
// 0-11 but 6.
void enemy_cargo_generate(World *w, int16_t treasure_level, int16_t personality, BorlandRand *rng);

// [DR-1.0.1 #219] [DR-1.0.1 #224] Ported by T-2.2 (#224): sf3_enemy_crew.c (TA-1.0.1.8 §4.3, AD-4,
// AD-8, AD-17). Each draws only from rng, in the original's order.
// The crew of kind into OPCREW.CRW (the current game's) and w's enemy crew table, counts and
// averages; personality 6 none (enemy_crew_count untouched); the cut at crew_max + 10 only for a
// count of at most 120 (GD-1.0.1 PD-69). error_exit(1E7h) when OPCREW.CRW cannot be made, (267h)
// for kind 13; FATAL_PORT "enemy_crew_generate" for a MINENC.MNC record read short (kind 30 or
// more) and for a count of 0 before the averages.
void enemy_crew_generate(World *w, int16_t kind, int16_t personality, BorlandRand *rng);
// The six builders: members appended to crw, w's table entries and enemy_archers, the three sums
// added to; mnc's records re-read by offset, a short read keeping the fields it misses.
// FATAL_PORT "<builder>" before a member at index 144 or more (TA-1.0.1.8 AD-8).
// Kind 0: 9 leaders with the leaders' classes and icons, groups of kinds 0-4, then humans.
void enemy_crew_humans(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                       int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                       int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng);
// Kinds 1-5, 7-11 (10 as 8, 5 as 6): 5 leaders, groups of kinds 0-10, then the kind.
void enemy_crew_humanoids(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng);
// Kind 6: 5 leaders, groups of kinds 0-11 (10 as 8), then lizard men.
void enemy_crew_lizardmen(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng);
// Kind 12: 3d4 illithids, then groups of kinds 0-4 at levels 1-2 to the count.
void enemy_crew_illithids(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level,
                          int8_t ac, int8_t unused_21, int8_t level_range, int8_t archer_pct,
                          int16_t kind, int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum,
                          BorlandRand *rng);
// Kinds 14-16: 2d4 neogi with the kind's record, then umber hulks.
void enemy_crew_neogi(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                      int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                      int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng);
// Kinds 17-28: one of the kind, 2d4 of kind - 1, skeletons up to the target, zombies (ai 3).
void enemy_crew_undead(World *w, FILEOBJ *mnc, FILEOBJ *crw, int16_t count, int8_t level, int8_t ac,
                       int8_t unused_21, int8_t level_range, int8_t archer_pct, int16_t kind,
                       int16_t *ac_sum, int16_t *thac0_sum, int16_t *level_sum, BorlandRand *rng);

// [DR-1.0.1 #219] [DR-1.0.1 #225] Ported by T-2.3 (#225): sf3_encounter.c, sf3_panels.c
// (TA-1.0.1.8 §4.3, §4.4, AD-4, AD-9, AD-17, AD-18).
// The enemy of a new encounter on g_world and g_rand: personality, ship (the citadel at story
// stage 3 with its argument), crew, helm, cargo, air, size, speed, morale, hostility, tactic, the
// placement 2000-3999 away and the lookout's lines. error_exit(B6h) for a view that does not load;
// FATAL_PORT "encounter_generate" for a crew half-sum of 0 and a hostility index past its table.
void encounter_generate(void);
// The citadel in place of ship_load: ship zeroed with hull 2000, the weapons' ids 0 and
// weapons_items, CITADEL into the enemy's image 0 (error_exit(64h)), and g_world's enemy record
// set whatever ship is.
void citadel_ship_load(SHIP *ship, ITEM *weapons);
// w's crew_hp from party's officers (the helmsman's spells and each officer's conditions cleared:
// GD-1.0.1 PD-52) and DEFAULT.CRW's records (their conditions cleared in the file).
// error_exit(235h) without DEFAULT.CRW; FATAL_PORT "combat_crew_hp_load" for a slot past crew_hp's
// 120 words (GD-1.0.1 PD-68).
void combat_crew_hp_load(World *w, PARTY *party);
// Not docking: the enemy crew table cleared, the box, the encounter built, the combat fields reset,
// the log's entry, the combat song and buttons, combat_panel_setup. FATAL_PORT "encounter_start"
// for an enemy picture past the 12 class names and without a panel.
void encounter_start(void);
// [DR-1.0.1 #191] load_game_dialog's call in combat (TA-1.0.1.7 §4.7; coding plan CP_191 D-5).
// [DR-1.0.1 #225] The radar (error_exit(8Eh)), SPEED and HEADING, both ships' icon 0 and the
// heading dot (E1h, 1Eh), saving left off. FATAL_PORT "combat_panel_setup" for a NULL icon.
void combat_panel_setup(void);

// [DR-1.0.1 #219] [DR-1.0.1 #228] Ported by T-3.1 (#228): sf3_helm.c (TA-1.0.1.8 §4.4, AD-4,
// AD-17). A turn moves the heading by the ramp's rate within the class's frames of the helm frame,
// then by the class's full rate (13, 11, 9, 7, 5, 3); a speed change waits the class's frames (4 to
// 24; 4 with helm 4). FATAL_PORT "<function>" for a maneuver class outside 0-5 where its table is
// read (never with helm 4 in a speed change). Each draws only from rng (helm_slower from g_rand),
// a d20 per spare crew member while lines hold and no fire burns.
// Our speed up on w: no helmsman nav_message 4; spelljamming nothing; our lines on the enemy hold
// it (nav_message 5) unless cut, both 0 when released; capped at game.ship.speed's byte.
void helm_faster(World *w, PARTY *party, BorlandRand *rng);
// Our speed down on g_world and g_rand: helm_faster's lines; spelljamming: mode 0, the autopilot
// off, nav_message 6; floored at -reverse_speed_max; a change breaks off a ram order (the line).
void helm_slower(void);
// Our turns on g_world: no helmsman nav_message 4; spelljamming mode 0 and the autopilot off; a
// turn breaks off a ram order ("BREAKING OFF RAM ATTEMPT, <captain>." in 14h).
void helm_turn_left(void);
void helm_turn_right(void);
// Our turn toward w's course: starboard above 200h off, port above 13, else helm_idle(w, s); a
// turn needs party's helmsman (else nav_message 4).
void helm_turn_to_course(World *w, PARTY *party, Sf3SceneState *s);
// w's enemy_helm_frame the frame count, s's enemy_turn_rate 1.
void enemy_helm_idle(World *w, Sf3SceneState *s);
// The enemy's speed changes on w (capped at enemy.speed's byte, floored at -2), its lines on us
// cut by its spare crew; faster enters on enemy_grapple_lines but cuts grapple_lines (GD-1.0.1
// §13).
void enemy_helm_faster(World *w, BorlandRand *rng);
void enemy_helm_slower(World *w, BorlandRand *rng);
// The enemy's turns on w with s's enemy_turn_rate; no refusal.
void enemy_helm_turn_left(World *w, Sf3SceneState *s);
void enemy_helm_turn_right(World *w, Sf3SceneState *s);
// The jam mode by the nearest planet on g_world (the sun's warning: 3), set with
// spelljam_set_mode. FATAL_PORT "jam_mode_auto_select" for a planet_count above 8.
void jam_mode_auto_select(void);
// w's ship put at the edge of route[route_leg]'s system square by the course's quadrant, which
// becomes the course. FATAL_PORT "course_align_to_waypoint" for a route_leg outside 0-1.
void course_align_to_waypoint(World *w);

// [DR-1.0.1 #219] [DR-1.0.1 #229] Ported by T-3.2 (#229): sf3_combat.c, sf3_collide.c
// (enemy_debris_collide), sf3_panels.c (combat_panel_draw) (TA-1.0.1.8 §4.4, AD-4, AD-17, AD-18,
// AD-19).
// The fight's step on w: the shots beyond 4700 stopped, else moved; the small arms moved (the
// enemy's toward enemy_sprite_top, ours toward y_end by up to 2); the effects aged on odd frames;
// the enemy's fire every 10 seconds; last the enemy's helm order (s's turn rate, rng's draws).
void combat_tick(World *w, Sf3SceneState *s, BorlandRand *rng);
// Each of the 10 weapons with an id and charges ready (flags | 80h) once reload + timers[i] is
// below the seconds since it fired, w's minutes and seconds without the hour (GD-1.0.1 RL-1).
void weapons_reload_update(World *w, ITEM *weapons, uint8_t *timers);
// 1 when pos's x and y are strictly within radius + 2 of center's, the cells not compared.
int16_t space_pos_within(SPACE_POS *pos, SPACE_POS *center, int16_t radius);
// w's debris in the enemy's cell nearer than range removed, one above min_size first costing the
// enemy's hull 1-2 (one draw). FATAL_PORT "enemy_debris_collide" for a walk reaching index 12.
void enemy_debris_collide(World *w, int32_t range, int16_t min_size, BorlandRand *rng);
// Our (enemy's) 25 small arms as pixels in the view of g_world's ship; beyond 1000 stopped.
void small_arms_draw(void);
void enemy_small_arms_draw(void);
// The combat instruments: the speed, the heading, the hull bars, the weapon icons, the radar and
// the heading dot. FATAL_PORT "combat_panel_draw" for a hull_max of 0, a NULL icon it draws and a
// weapon_blink above 4 at a ready weapon.
void combat_panel_draw(void);

// [DR-1.0.1 #219] [DR-1.0.1 #230] Ported by T-3.3 (#230): sf3_combat.c (TA-1.0.1.8 §4.4, AD-17).
// FIRE on g_world, g_party and g_rand: the fight's start; each ready weapon of the arc fires a shot
// from the slot of the shot's index (GD-1.0.1 §13), its d20 a hit or a turned miss; the small arms
// within 1000 when ready, each hitting a random enemy crew member on the inverted test; the lines
// in 14h. FATAL_PORT "fire_weapons" for a small arm's hit index outside the enemy crew table.
void fire_weapons(void);
// GRAPPLE on g_world, g_party and g_rand: a looted ship's box; else the fight's start, the refusals
// (no spare crew, a fire, beyond 225), one d20 a spare member for a line; with the lines the
// smaller tonnage / 10 needs "GRAPPLED!!" and combat_state 2, else the lines kept.
void grapple_enemy(void);

// [DR-1.0.1 #219] [DR-1.0.1 #231] Ported by T-3.4 (#231): sf3_combat.c, sf3_ends.c
// (space_sailors_hp_store) (TA-1.0.1.8 §4.4, §4.7, AD-5, AD-7, AD-17).
// The AI seam (TA-1.0.1.8 §4.4, AD-5; TA-1.0.1 §4.5): what combat_ai_update_decide reads, and the
// decision combat_ai_update stores.
typedef struct CombatAiUpdateView {
    const World *w;
    const PARTY *party;
    const Sf3SceneState *s;
} CombatAiUpdateView;
typedef struct CombatAiUpdateDecision {
    uint8_t enemy_tactic; /* as the steering leaves it */
    uint32_t enemy_tactic_time;
    uint8_t ai_weave_side;
    int32_t ai_weave_time;
    int16_t enemy_helm;  /* 0, -48h, -4Bh, -4Dh, -50h */
    int16_t enemy_speed; /* g_enemy_obj.speed: as it was, or 0 where the stop zeroes it */
    uint8_t in_range;    /* 1: the slots' modes and the weave below are set, and the enemy fires */
    uint8_t slot_mode[10];
    uint8_t enemy_weave;
} CombatAiUpdateDecision;
// The enemy's steering and targets from view (the tactic, its time, the weave's side and time, the
// helm, the speed, the range, the slots' modes, the weave), out written whole and nothing through
// view; draws from rng only where the original's code does (personalities 2, 3 and 10: the target
// roll and the weave's; 4: the crew roll). FATAL_PORT "combat_ai_update_decide" in range for a
// weapon_count or enemy_weapon_count above 10 and for an enemy crew of 0 at the crew ratio.
void combat_ai_update_decide(const CombatAiUpdateView *view, BorlandRand *rng,
                             CombatAiUpdateDecision *out);
// The AI on g_world, g_party, g_sf3 and g_rand: the decision stored; in range enemy_fire_weapons,
// the tactic back to 0 unless fleeing, the intent's roll; both crews recounted (the deaths, the
// promotions, the split, the speeds), the morale, the flee test, the hail; at story stage 9 the
// finale (the store, the save, DEFAULT.NAM, game_over(5)). FATAL_PORT "combat_ai_update" for a
// crew of 0 at the intent's ratio, a hull_max of 0, an enemy crew count above 144, a position id
// above 10 and an empty position's name without a NUL; error_exit(938h) when DEFAULT.NAM cannot be
// made.
void combat_ai_update(void);
// The enemy's volley on g_world, g_party and g_rand: each ready weapon of its arc fires a shot from
// the slot of the shot's index, its d20 a hit or a turned miss, the placed shot moved; its small
// arms within 1000 when ready, one per our spare crew member whose small arm rests, each hitting a
// random member of our crew; "%d CREW KILLED BY SMALL ARMS." in 04h. FATAL_PORT
// "enemy_fire_weapons" for a hit index outside crew_hp's 120 words.
void enemy_fire_weapons(void);
// GD-1.0.1 PD-53 (TA-1.0.1.8 AD-7), port-only: each sailor's record i of DEFAULT.CRW given hp
// crew_hp[10 + i] where that is below its hp_max, every record written back. error_exit(816h)
// without DEFAULT.CRW; FATAL_PORT "space_sailors_hp_store" for a record past crew_hp's 120 words.
void space_sailors_hp_store(World *w);

// [DR-1.0.1 #219] [DR-1.0.1 #232] Ported by T-3.5 (#232): sf3_collide.c (TA-1.0.1.8 §4.4, AD-17,
// AD-18, AD-21, AD-22). Each prints, so each reads g_world, g_party and g_prefs and draws from
// g_rand (TA-1.0.1.8 §12 seam 3).
// Our ship touching the enemy's: the ram speeds by the arcs; a shear slides the moving ship clear
// (GD-1.0.1 PD-79: both stopped, no slide and no test), anything else bounces the ship in front
// back and stops both; view_shake and air_mix_grappled; our ram or shear, the enemy's ram back, its
// grapple, ram or shear, else the crash; enemy_intent and ram_order 0. FATAL_PORT
// "ship_collision_resolve" for the crash's crew loop reaching crew_hp's 120 words and for a slide
// or bounce round that leaves its mover where it was still touching.
void ship_collision_resolve(void);
// The two ships' air mixed: the pool shared by tonnage, each share against its need (GD-1.0.1
// PD-77: ship.crew 0 is a need of 1); the lookout's two lines. FATAL_PORT "air_mix_grappled" for
// the enemy's crew half-sum or both tonnages' sum of 0.
void air_mix_grappled(void);
// A debris hit: sound 1, the line, our hull less 1-2, asteroid_hits + 1, the shake, the piece's
// view 0 (its speed kept). FATAL_PORT "debris_hit_ship" for collision_debris past the 12.
void debris_hit_ship(void);
// Critical effect roll (0-9, else nothing) on our ship (enemy 0) or the enemy's; 5 and 8 refused
// draw again. Effect 2 with encounter_crew below 3 makes one draw and nothing else (GD-1.0.1
// PD-78); effect 3's lost cargo moves DEFAULT.CRG's later records at full width (GD-1.0.1 PD-76).
// FATAL_PORT "ship_critical_damage" for a crew index outside its table and an officer index of 10
// or more.
void ship_critical_damage(int16_t roll, int16_t enemy);

// [DR-1.0.1 #219] [DR-1.0.1 #233] Ported by T-3.6 (#233): sf3_ends.c, sf3_collide.c (TA-1.0.1.8
// §4.4, §4.8, AD-4, AD-7, AD-9, AD-15, AD-17, AD-23).
// The captain's reward on w and party only (no draw, no file): outcome 0 the enemy destroyed, 1
// disengaged, 2 and 3 the outcomes' own terms, any other nothing; the prestige then clamped to
// -110..110.
void encounter_award_captain(World *w, PARTY *party, int16_t outcome);
// One frame of the wreck on g_world, g_party and g_sf3: its images from frame 1 (BREAK0-8,
// error_exit(5C1h)), image enemy_destroyed / 4 drawn with saving off; at frame 36 the fight's end
// with GD-1.0.1 PD-53's store first (error_exit(816h)), the travel panel, the log and the story's
// stage 7. FATAL_PORT "enemy_destroyed_update" for a frame of 40 or more, a NULL image it draws and
// no panel at the end.
void enemy_destroyed_update(void);
// Leaving the fight on g_world and g_party: the award (1), the line, the shots and the first ten
// small arms stopped, the images freed, the log's summary; GD-1.0.1 PD-53's store
// (error_exit(816h)) right before crew_hp_reload_split.
void combat_disengage(void);
// DEFAULT.CRW's sailors' hit points into w's crew_hp[10..] (error_exit(314h)), then party's split
// without a recount and ship.crew. FATAL_PORT "crew_hp_reload_split" for a record past crew_hp's
// 120 words (GD-1.0.1 PD-68).
void crew_hp_reload_split(World *w, PARTY *party);
// Boarding up to the exec on g_world and g_party: story stage 6's hail, else the log's line,
// combat_state 1, GD-1.0.1 PD-4's move of an open log entry (error_exit(22Ch)), the snapshot
// (save_game "temp.gsf"), the officers' hit points and DEFAULT.PTY, GD-1.0.1 PD-53's store
// (error_exit(816h)), OPCREW.CRW's hit points (error_exit(832h)), each record at its own place
// (GD-1.0.1 PD-80). FATAL_PORT "board_enemy_ship" for an OPCREW.CRW record past the enemy crew
// table's 144. [DR-1.0.1 #339] A snapshot save_game does not write is error_exit(4Dh) before any
// write-back (TA-1.0.1.11 AD-4); then C11's exec (AD-3): g_timer_suspended 1, sysmenu_free,
// wildspace_screen_shutdown, video_shutdown unregistered, shutdown_run_all, and proc_exec of
// MODULE_OTC with our and the enemy's ship types and the refusal 100 for flags bit 1, else 0, all
// read before combat_state 1. It returns only after story stage 6's hail.
void board_enemy_ship(void);

// [DR-1.0.1 #219] [DR-1.0.1 #235] Ported by T-4.1 (#235): sf3_panels.c (TA-1.0.1.8 §4.4, §4.6,
// AD-4, AD-17).
// The combat panel's twelve buttons on g_world, g_party and g_rand (14h FIRE, 15h RAM, 16h SHEAR,
// 17h SPELLJAM, 18h faster, 19h stop, 1Ah weapons, 1Bh GRAPPLE, 1Ch HAIL, 1Dh port, 1Eh slower, 1Fh
// starboard); RAM, SHEAR, GRAPPLE and HAIL set enemy_tactic_time, 14h-17h and 1Ah-1Ch clear
// gui_event_pending. RAM: no ram, too small, then the enemy within a cell and 626-2999 away,
// ram_order 1 and the aim's roll (GD-1.0.1 §13); SHEAR: no rigging left, then the same reach,
// ram_order 2. Every press ends with the dispatcher's reset. FATAL_PORT "combat_button_press" for
// our tonnage 0 at RAM's size test.
void combat_button_press(int16_t id);
// The travel panel's six (14h SPELLJAM, 15h faster, 16h stop, 17h port, 18h slower, 19h
// starboard), then the dispatcher's reset.
void nspace_button_press(int16_t id);
// The rumour's record from w and rng: a d100 below 10 gives rumor_next, which counts on and wraps
// at 10; else 10-79 by a second draw.
int16_t rumor_pick_index(World *w, BorlandRand *rng);

// [DR-1.0.1 #219] [DR-1.0.1 #236] Ported by T-4.2 (#236): sf3_assign.c (TA-1.0.1.8 §4.1, §4.6,
// AD-17, AD-18).
// SELECT WEAPONS on g_world and g_party: a row for each slot 0-9 holding a weapon, in slot order,
// "* " when its bit 6 is set, its slot's target letter ("HCRW"[mode]) and its name or "DAMAGED",
// then "Small Arms <spare crew>" marked by small_arms_on; every weapon row's letter is its own
// slot's whenever it is formatted (GD-1.0.1 PD-51). TARGET cycles the highlighted weapon row's own
// slot's mode 0-3 at once (PD-51). OK, ALL, Enter and a right release accept: bit 6 of each listed
// weapon from its mark and small_arms_on from the small-arms row, nothing else (PD-21); ESC and
// CANCEL discard the marks. The op area is kept in save_op_buffer while open. FATAL_PORT
// "weapons_select_dialog" for a NULL save_op_buffer, a NULL row block, a listed slot's mode of 5
// or more and a row of 35 characters or more, each before its access.
void weapons_select_dialog(void);

// [DR-1.0.1 #219] [DR-1.0.1 #237] Ported by T-4.3 (#237): sf3_assign.c (TA-1.0.1.8 §4.1, §4.6,
// AD-13, AD-17, AD-18).
// The three numbers of ASSIGN CREW's box at (x, y): gunners at row y + 24h, rigging at y + 44h,
// spare at y + 65h, each in its box (x + 4Dh)-(x + 5Fh), 8 px high, filled in the face colour and
// drawn in 20h, each box marked dirty.
void crew_assign_draw_counts(int16_t gunners, int16_t spare, int16_t rigging, int16_t x, int16_t y);
// ASSIGN CREW on g_party and g_world: without crew (gunners, rigging and spare 0) the box "YOU HAVE
// NO CREW TO ASSIGN." and nothing else. Else a panel of the gunners' and rigging's sliders, the
// spare crew's bar and setcrew.btn's six buttons: -W and -R while not 0, +W below the gunners
// needed and +R below the ship's minimum crew, each with a spare man; a slider sets its count from
// its knob, the spare crew taking up the rest. EXIT stores the three counts, calls ship_crew_update
// with the maneuver penalty and at difficulty 0 sets the maneuver 0; CANCEL discards them; ESC and
// a right release leave through the original's register, keeping the changes when it is not 0
// (GD-1.0.1 §13). FATAL_PORT "crew_assign_dialog" for a setcrew control that is no button or has
// no record, and for no panel button at the close, each before its access.
void crew_assign_dialog(void);

// [DR-1.0.1 #219] [DR-1.0.1 #238] Ported by T-4.4 (#238): sf3_shipmenu.c (TA-1.0.1.8 §4.1, §4.2,
// §4.6, AD-17, AD-18).
// The panel's SHIP menu: SHIP.BTN (ids 20-26, group 100) chained after the panel's last button
// until it leaves. SPECIFICATIONS FOR VESSEL, CARGO STATUS, WEAPON STATUS, REPAIRS, REVIEW
// CAPTAIN'S LOG and CHECK SHIP'S MANIFEST (the box "NO CURRENT DELIVERY." without an active cargo
// job) run and the menu stays open; EXIT, ESC and a right release leave and return 0; another
// panel button leaves and returns its id. FATAL_PORT "ship_menu" for no panel button; error_exit
// 3F9h for no SHIP.BTN.
int16_t ship_menu(void);
// SPECIFICATIONS FOR VESSEL for ship, labels in color: without a ship of ours (type FFh) the box
// "YOU DON'T HAVE A SHIP!" alone. Page 1 (ship_specs_draw_main) and, by MORE, page 2
// (ship_specs_draw_more) in turn; EXIT, ESC and a right release leave. Not docking: SFWIN's
// palette, and our ship's nine SHP images in the enemy's slots with its OFFSET.DAT record shown in
// the view, image 0 first, then every 15 ticks the next of 16 bearings; on leaving the palette
// and the view (from g_save_buffer) come back and the nine images are freed and cleared, the
// offsets staying ours. FATAL_PORT "ship_specs_screen" for a SHOWSHP control that is no button,
// a missing or oversized image at a frame, no panel button or no g_save_buffer at the close;
// error_exit 2E6h (no SHOWSHP.BTN) and 30Ch (a missing SHP image).
void ship_specs_screen(SHIP *ship, int16_t color);
// Page 1 at (x, y): the name; TYPE, CREW, HULL, DAYS OF AIR (or with g_prefs.hp_bars the CREW,
// HULL and AIR bars), AIR QUALITY, POWER SOURCE, RAM (empty for ram_type 4: GD-1.0.1 PD-40),
// MANEUVERABILITY, SHIPS RATING, LANDING. FATAL_PORT "ship_specs_draw_main" for a name without a
// NUL, an index past its table (picture 12, air_quality 4, helm 14, ram_type 5, landing 4 or more)
// and a bar's division by 0.
void ship_specs_draw_main(int16_t x, int16_t y, SHIP *ship, int16_t color);
// Page 2 at (x, y), the title kept: KEEL LENGTH, BEAM LENGTH, TONNAGE, CARGO CAPACITY, CARGO SPACE
// REMAINING (less the weights of the weapons in filled slots), SHIP MATERIAL (our ship's), OPTIONS.
// FATAL_PORT "ship_specs_draw_more" for a filled slot without weapons_items and our hull_material
// 6 or more.
void ship_specs_draw_more(int16_t x, int16_t y, SHIP *ship, int16_t color);
// WEAPON STATUS, labels in color: without a ship of ours the box alone. A list of the weapons
// with an id in slot order ("NONE" when there is none) with its slider and SWLOOK's INFO and EXIT;
// INFO and a double click show weapon_info_show of weapons[row], the list's row, not the slot of
// its weapon (GD-1.0.1 §13). The keyboard goes to the BIOS (7) while open. FATAL_PORT
// "weapon_status_screen" for a SWLOOK control that is no button and no panel button at the close;
// error_exit F6h (no SWLOOK.BTN), D4h and E0h (a row block not allocated).
void weapon_status_screen(ITEM *weapons, int16_t color);
// INFO of one weapon: NAME, RANGE SHORT/MEDIUM/LONG, RELOAD TIME, DAMAGE (one die), STATUS
// (DAMAGED for charges 0) with an EXIT button; EXIT, ESC and a right release close it and clear
// its area. FATAL_PORT "weapon_info_show" for a name without a NUL.
void weapon_info_show(ITEM *weapon, int16_t color);

// [DR-1.0.1 #219] [DR-1.0.1 #239] Ported by T-4.5 (#239): sf3_shipmenu.c (TA-1.0.1.8 §4.1, §4.4,
// §4.6, AD-4, AD-13, AD-17, AD-21).
// REPAIRS on g_world and g_party: refused, each by its box, in a fight (combat_state 1), with no
// damage (hull_max - hull, 16-bit, of 0) and with fewer than 5 crew alive; DEFAULT.CRG's records
// of kind 1 matching our hull_material summed: none "NO REPAIR MATERIAL IN CARGO.", below 4000
// "NOT ENOUGH MATERIALS TO REPAIR SHIP.". Else "Enter amount to Repair:" over the default, the
// damage or the points (sum / 4000) when fewer; ESC repairs that default (TA-1.0.1.8 AD-13), CANCEL
// nothing; an amount below 1 or above the points "Can't Repair that much.", else cut to the
// damage, added to the hull, amount x 4000 consumed, DEFAULT.CRG saved, "%d Hull Points
// Repaired.", and amount x 7 / (crew_alive / 5) days (at least 2) passed on the day, past 365 a
// year on.
void ship_repair(void);
// 1 when cargo's item is a repair material of material, reading only its arguments: 0 and 1
// (wood) items 134-143, 2 (metal) 147-1150, 3 (stone) 171; any other material 0.
int16_t repair_material_match(CARGO *cargo, int16_t material);
// amount (4000 a line) taken from the *count records of kind 1 matching material, in order: a
// record above the rest loses it and the walk ends; else the record is used up and removed, the
// later ones moved down at full width (GD-1.0.1 PD-76), and the walk goes on past the record moved
// in. *count is the records left. Reads only its arguments.
void repair_material_consume(CARGO *cargo, int32_t amount, int16_t material, int16_t *count);
// The free space of w's ship's hold, reading and writing only w and DEFAULT.CRG: cargo_load set to
// the records' summed amount / 4000; cargo_capacity - cargo_load - the weights (weapons_items) of
// the weapons in the slots whose item is not 0, 16-bit. FATAL_PORT "ship_cargo_space_free" for a
// filled slot without weapons_items.
int16_t ship_cargo_space_free(World *w);
// The value of w's ship's assets, at least 1000: DEFAULT.CRG's records, the CARGO.CRG record item +
// 11 of each filled slot whose weapon (w's array) has charges and the CARGO.CRG record of the helm
// (3, 4, 10, 11, 12: records 181-185), each by its amount and price, in 32 bits. Reads only w and
// the files. FATAL_PORT "ship_assets_value" for helm 14 or more.
int32_t ship_assets_value(World *w);
// The captain's gold 0, DEFAULT.CRG saved empty, then "YOUR GOLD AND CARGO ARE CONFISCATED FOR
// TAXES OWING!".
void cargo_confiscate(void);

// [DR-1.0.1 #219] [DR-1.0.1 #248] Ported by T-4.6 (#248): sf3_cargo.c (TA-1.0.1.8 §4.1, §4.6,
// AD-17, AD-18, AD-21).
// CARGO STATUS: DEFAULT.CRG's lines listed with POOL, SPLIT, DROP and EXIT, the hold kept and
// listed at full width however many lines it holds (GD-1.0.1 PD-76), saved and cargo_load set on
// leaving.
void cargo_status_screen(int16_t color);

// [DR-1.0.1 #219] [DR-1.0.1 #240] Ported by T-4.7 (#240): sf3_log.c (TA-1.0.1.8 §4.1, §4.6, AD-12,
// AD-17, AD-18).
// REVIEW CAPTAIN'S LOG: the keyboard to the BIOS (7) while it runs. Without CAPLOG.LOG in the
// current game, or with it empty, the box "NO LOG ENTRIES." alone. Else a 2,000-byte buffer and a
// list of the lines up to the first empty one, each row its line's date (the text before its first
// ':', at most 25 characters); from the 300th line on the arrays move up by one, so the list holds
// 299 rows, the first lines repeated and the newest dropped (GD-1.0.1 PD-20). The current row's
// line is shown in the text window (log_entry_show) at the open and after each pass that moved the
// row. PRINT runs log_print; DEL ALL refuses mid-entry ("MAY NOT DELETE LOG IN MIDDLE OF ENTRY"),
// else asks "DELETE ALL LOG ENTIES?" and on OK deletes CAPLOG.LOG and leaves; EXIT, ESC and a right
// release leave. FATAL_PORT "log_screen" for a LOG control that is no button or has no record, a
// non-empty log whose first line is empty and no panel button at the close; error_exit BFh (no
// buffer), C8h (no date block) and F8h (no LOG.BTN).
void log_screen(void);
// One line: len bytes of f at pos read into buf, the last (the newline) cut; the text window
// cleared, then the line in pieces of at most 120 characters, each cut back to a space while wider
// than 300 px, the space after a cut skipped. FATAL_PORT "log_entry_show" for len outside 1-2000
// and for a piece wider than 300 px with no space to cut at.
void log_entry_show(FILEOBJ *f, int16_t len, int32_t pos, char *buf);
// PRINT: the box "READY PRINTER.", then printer_check_ready's box; nothing is printed and f is not
// read (TA-1.0.1.8 AD-12; GD-1.0.1 RL-16, AC-27).
void log_print(FILEOBJ *f);

// [DR-1.0.1 #219] [DR-1.0.1 #241] Ported by T-4.8 (#241): sf3_crewmenu.c (TA-1.0.1.8 §4.1, §4.4,
// §4.6, AD-4, AD-17, AD-18).
// The panel's CREW menu: STAT.BTN (ids 20-24, group 100) chained after the panel's last button
// until it leaves. VIEW CREWMEMBER shows the picked member's sheet at (176, 23) until the picker
// is left, the member's spell_lock 1 in a fight (combat_state not 0), else 0; ASSIGN OFFICERS
// bridge_crew_screen("Select Bridge Crew", 0); ASSIGN CREW crew_assign_dialog; VIEW JOB the box
// "DO NOT HAVE A JOB." without an active mission, else mission_text_show with the unpack buffer
// on g_save_buffer (22000 bytes), its size left 14000 after. EXIT, ESC and a right release leave
// and return 0; another panel button leaves and returns its id. FATAL_PORT "crew_menu" for no
// panel button; error_exit 1D5h for no STAT.BTN.
int16_t crew_menu(void);
// ASSIGN OFFICERS titled title (unused is never read): the six positions' rows ("%-s %-22.22s" of
// the position and position_holder_name; a '~' in a name draws nothing past its row: GD-1.0.1
// PD-62) in a list with its slider, EXIT, CHANGE and the up and down arrows; CHANGE, Enter or a
// double click assign the current row's position (bridge_position_assign), stored at once. EXIT,
// ESC and a right release leave; then, in combat (1), the enemy's images reloaded, and our ship's
// maneuver, speed (EASY: maneuver 0, speed at least 8) and reverse_speed_max (the speed up to 2)
// recomputed. The keyboard goes to the BIOS (7) while open. error_exit B1h (a row block), 1B0h
// (no CITADEL) and 1B8h (a missing SHP image).
void bridge_crew_screen(char *title, int16_t unused);
// Position pos (0-5) of g_party from the picker: none chosen nothing; positions 2 and 3 refuse a
// member whose class_bits is not exactly 1 or 20h ("The Helmsman must be a Spellcaster"); the
// member's other position vacated ("The <word>'s job is now vacant."), else spare_crew - 1 (also
// when pos had an officer: GD-1.0.1 RL-1); pos takes the member's THAC0, level and id (low bytes)
// and rows[pos] (and a vacated position's row) is rewritten. FATAL_PORT "bridge_position_assign"
// for pos outside 0-5.
void bridge_position_assign(int16_t pos, char **rows);
// The name of party's officer at position pos (the first record whose id equals the position's
// byte), "UNASSIGNED" for an empty position or no such record; reads only party. FATAL_PORT
// "position_holder_name" for pos outside 0-5.
char *position_holder_name(PARTY *party, int16_t pos);

// [DR-1.0.1 #219] [DR-1.0.1 #243] Ported by T-5.1 (#243): sf3_parley.c (TA-1.0.1.8 §4.1, §4.7,
// AD-7, AD-10, AD-14, AD-17, AD-18).
// HAIL: the tick handler suspended, enemy_tactic_time the frame count; beyond 2000 "TOO FAR AWAY
// TO HAIL." in 07h. Else the enemy's images freed, the view and the op area saved into
// g_save_buffer and save_op_buffer, the panel redrawn; story stage 1 with story_trigger: briefing
// 1, the stage + 1, the captain's gold + 1000, tactic 4; stage 6 with story_arg: briefing 6, the
// stage + 1, tactic 4, the enemy's speed 5, intent 0, story_arg 0, story_trigger 1, story_count 0,
// "MOTHER SHIP" at sys (-4834, -7925) in the first free POI slot (else slot 14); stage 9 the
// finale (it does not return); else the NEGOTIATION panel with SFNEG.BTN in g_sf3.parley_buttons
// (NULL after), PARLEY's mode from g_sf3.parley_mode (0 while -1), menu 0 shown, a press setting
// the choice and running the menu's handler (0 parley_reply, the menu becoming the action; 1 and
// 2 the haggles; 4 the talk's and 5 the trade's reply) until one returns nonzero, after which the
// next press closes; EXIT, ESC and a right release close at once. Then the areas back, the
// animations, saving 1, in combat (1) the enemy's images reloaded; the timer resumed. FATAL_PORT
// "parley_run" for a NULL save buffer or an SFNEG control that is no button; error_exit 354h (no
// SFNEG.BTN), 403h (no CITADEL), 40Bh (a missing SHP image), 33Fh (the finale's DEFAULT.NAM).
void parley_run(void);
// The other captain's words in the say box (B9h, 72h)-(133h, 86h), cleared in 27h, in 10h, lines
// narrower than 110 px cut after their last space (kept), a word without one a character a line;
// after three lines with more to come the box "MORE", the dispatcher reset with parley_buttons and
// the box cleared. FATAL_PORT "parley_say" for a line write at index 110 or past.
void parley_say(char *text);
// The choices of menu (0 the opening by enemy_fired and hostility; 1 and 2 the haggles; 4 the talk
// by state->mode 0-5; 5 the trade; 7 none) cleared, drawn and their actions stored; the first n
// buttons enabled and drawn, the others but the last disabled. FATAL_PORT "parley_choices_show"
// for menus 3, 6 and above 7, menu 4 with a mode above 5, and a chain too short for the walks.
void parley_choices_show(int16_t menu, GADGET *buttons, char *actions, PARLEY *state);
// Our reply action from the opening (1-6), after OPCREW.CRW's undead bit: NO RESPONSE. (fleeing,
// closing beyond 400, flags bit 1); else on r = d100 + hostility / 5 the surrender and its pay or
// take haggle (0), the threats and refusals (menu 7, 1), the farewells (1), the talk or the trade
// (their result; the second-chance talk's two orders by g_sf3.parley_mode, its result taken:
// GD-1.0.1 PD-36); actions outside 1-6 return 0. Every mode store also sets g_sf3.parley_mode.
// error_exit 1C0h without OPCREW.CRW.
int16_t parley_reply(int16_t action, GADGET *buttons, char *actions, PARLEY *state);

// [DR-1.0.1 #219] [DR-1.0.1 #244] Ported by T-5.2 (#244): sf3_parley.c, sf3_tribute.c
// (TA-1.0.1.8 §4.1, §4.7, AD-10, AD-17). Every mode store also sets g_sf3.parley_mode.
// The talk's opening on talked_out: set, a d100 below 10 mode 2 and "HELLO." (0), else the
// told-all farewell and tactic 4 (1); clear, a d100 below 25 the nothing-to-say farewell, tactic 4
// and talked_out 1 (1), else below 75 a rumour of TEXT1.RUM (mode 1) or TEXT2.RUM (mode 0) by a
// d100 below 50 (0), else mode 2 and "HELLO." (0). No menu; a farewell stores no mode.
int16_t parley_talk_open(PARLEY *state);
// The talk's reply: talked out, whatever the choice, a d100 below 45 mode 2 and "HELLO.", else the
// told-all farewell, tactic 4, talked_out 1 (1); else choice 1 THATS ALL I KNOW. (tactic 4,
// talked_out 1, 1), a rumour or HELLO.; 2 by mode 1 or not the insult (tactic 4, 1), IT IS TRUE.
// or "I WAS KIDDING, <rumour>" in g_sprintf_buf, its mode stored after; 3 GOODBYE. (tactic 4, 1);
// any other nothing. Then menu 4 for 0, else menu 7; the result returned. FATAL_PORT
// "parley_talk_reply" for a kidding rumour above 240 characters, before the format.
int16_t parley_talk_reply(GADGET *buttons, char *actions, PARLEY *state);
// The trade's offer: "WOULD YOU LIKE TO TRADE?", 0; no draw.
int16_t parley_trade_offer(void);
// The trade's reply: choice 0 (YES) trade_screen(buttons) ([DR-1.0.1 #279] C9's, sf3_trade.c),
// then "OK, GOODBYE.", menu 7 and tactic 4; any other tactic 4, then the words and menu 7. Returns
// 1; no draw of its own.
int16_t parley_trade_reply(GADGET *buttons, char *actions, PARLEY *state);

// [DR-1.0.1 #219] [DR-1.0.1 #245] Ported by T-5.3 (#245): sf3_tribute.c (TA-1.0.1.8 §4.1,
// §4.4, §4.7, AD-10, AD-17, AD-21, AD-24). Every mode store also sets g_sf3.parley_mode.
// The demand after I SURRENDER: AGREED (choice below 0) menu 7, "THANK YOU.", intent 0, tactic 4,
// gold_pct of the captain's gold to enemy_gold, the box "ENEMY HAS NO CARGO" or "CARGO TRANSFERED"
// by OP.CRG's count, cargo_transfer(cargo_pct, op.crg, default.crg), 1, no draw; else the nudges
// by (d100 + choice) / 67, the demand by (roll(50) + choice) / 25 (gold, gold and cargo, all, or
// at morale above 20 "FOOL, DIE!": menu 7, hostility + roll(10), tactic 0, 1), menu 1 for 0.
int16_t tribute_pay_haggle(GADGET *buttons, char *actions, PARLEY *state);
// The offer after SURRENDER NOW: AGREED menu 7, "BYE.", intent 0, tactic 4, gold_pct of enemy_gold
// (above 5000 halved on a d100 below 30) to the captain, cargo_transfer(cargo_pct, default.crg,
// op.crg), encounter_award_captain 3 (hostility below 66) or 2, the calm song, 1; else the nudges
// by roll(3), the offer quoted from the captain's gold by (roll(75) + choice) / 50 (gold, gold and
// cargo, all, or at morale above 10 "GREEDY SWINE, DIE!": menu 7, hostility + roll(10), tactic 0,
// 1), menu 2 for 0.
int16_t tribute_take_haggle(GADGET *buttons, char *actions, PARLEY *state);
// percent of from's cargo file appended to to's, the dearest record first (a price of 0 or less
// never moves); the last moved record with the amount the quota covers, which it loses (GD:PD-45);
// from rewritten with the records that keep an amount, or, keeping none, as the empty cargo file
// (count 0, 2 bytes: GD:PD-81). A count of 0 (a missing from included) writes nothing.
void cargo_transfer(int16_t percent, char *to, char *from);

// [DR-1.0.1 #219] [DR-1.0.1 #247] Ported by T-6.1 (#247): sf3_crew.c (the two spell functions),
// sf3_menus.c (port_slot_index), sf3_encounter.c (captain_add_item).
// For each spell level below the level's count, up to three picks on rng from the level's range
// (an unlearnable pick drawn again, uncounted); an unknown pick is learned and ends the level, a
// known one is a failed pick. A level of 12 or more is FATAL_PORT before any read or draw (AD-17
// (c)).
// spell itself when it is one of the 14 unlearnable spells, else 0 (0, negative or above 255: 0).
// port's slot (0-5) among the six orbit ports 10, 20, 21, 30, 60, 70 by its byte; 0 when absent.
// Item id into the captain's first empty slot, slot 15 overwritten when none is empty (GD:RL-1);
// no block is error_exit(31h); an id past ITEMS.ITM's end gives a zero item, fired -10 (AD-17 (d)).
void mage_learn_level_spells(CHARACTER *ch, BorlandRand *rng);
int16_t spell_is_unlearnable(int16_t spell);
uint8_t port_slot_index(int8_t port);
void captain_add_item(int16_t id);

// [DR-1.0.1 #142] [DR-1.0.1 #219] [DR-1.0.1 #265] TA-1.0.1.9 AD-2: C9's 63 game-logic functions
// with their final prototypes (§4.3-§4.10), in place of TA-1.0.1.8 §4.9's four stubs: the
// original's, with C3's type conversion, and AD-5's esc_result. A rule function (§4.11's table;
// AD-4) takes World *w, PARTY *party and Sf3SceneState *s before the original's parameters and
// BorlandRand *rng after them, as far as its row marks (TA-1.0.1.6 §4.6); its callers pass
// &g_world, &g_party, &g_sf3 and &g_rand, a rule function its own. esc_result is the DI the
// original's caller holds (§4.1). Each group is a stub in space_stubs.c until the task named, in
// the file named (TA-1.0.1.9 AD-1; IP-1.0.1.9 §1; coding plan CP_265 D-3); that task states its
// contracts. game_over, C11's, is game/shared's (shared.h).

// [DR-1.0.1 #265] [DR-1.0.1 #267] Ported by T-2.1 (#267): sf3_port.c (TA-1.0.1.9 §4.3, §4.11,
// AD-4, AD-5, AD-10; coding plan CP_267 D-2 to D-7).
// PORT<n>.PRT (none: returns at once); PORT<n>.ROL into port_ledger; a debt taxes_pay(esc_result);
// taxes_assess; port_ledger_update; story stage 0 with prestige above 22 the first briefing; the
// screen's animation, palette, cycling and buttons after the panel; mission_port_check. Each frame:
// ESC, a right release or a leave slot pays the wages (a nonzero result leaves), another slot
// building_screen(number, action), another group sysmenu_run. Leaving: PORT<n>.ROL written.
// FATAL_PORT "port_screen" without a panel and for an animation that does not load.
void port_screen(int16_t port, int16_t esc_result);
// <type's name><number>.PRT (none, type 0's among them: returns at once); the animation, palette,
// cycling and buttons; each frame ESC or a right release leaves, a leave slot leaves, another slot
// building_action(type, action, number, anim). FATAL_PORT "building_screen" for a type outside
// 0-7, without a panel and for an animation that does not load.
void building_screen(int16_t number, int16_t type);
// Types 1-7 the town's handlers, number their esc_result or number; any other error_exit(209h).
void building_action(int16_t type, int16_t action, int16_t number, MDA_ANIM *anim);
// The ledger's week (7 days, or a date ahead: the counters from base, week_updated 1 and
// week_mission_pick; else week_updated 0) and month (30 days, or ahead: loan_months + 1, the loan +
// its interest, at least 10), the original's 16- and 32-bit wraps; port is not read.
void port_ledger_update(World *w, Sf3SceneState *s, int16_t port, BorlandRand *rng);
// The 36 done marks cleared when all are set; (rand x 36) / 8000h until an unmarked one, into
// port_ledger.sailor_dice.bonus.
void week_mission_pick(World *w, Sf3SceneState *s, BorlandRand *rng);
// A port mission docked at: state bit 3 (done), or for a delivery the box and bit 1 first.
void mission_port_check(void);
// name's first 6 bytes into *cycle: 0; no file: *cycle zeroed, 1.
int16_t pal_cycle_load(const char *name, PAL_CYCLE *cycle);
// One step once next is below g_timer_ticks: g_palette's first..last rotated (mode 1 up, else down;
// mode 0 never), the DAC set. FATAL_PORT "pal_cycle_step" for last below first.
void pal_cycle_step(PAL_CYCLE *cycle);

// [DR-1.0.1 #265] [DR-1.0.1 #268] Ported by T-2.2 (#268): sf3_port.c (TA-1.0.1.9 §4.1, §4.3,
// AD-5, AD-9, AD-10, AD-12, AD-14; coding plan CP_268 D-2 to D-4, D-11).
// A debt of 0: "YOU OWE NO TAXES."; else the input box (ESC: esc_result) prefilled with the gold
// or the smaller debt: CANCEL, 0 or less, or under 40 % of the debt after the caps at the gold and
// the debt cargo_confiscate() (the debt stays); else paid, the thanks or the debt left shown.
void taxes_pay(int16_t esc_result);
// port_ledger's debt + moorage + air (a 16-bit product) + cargo (per 1000 of the assets above
// 50000) + a tenth of the debt; a debt then not 0 shows the TAXES box until EXIT, ESC or a right
// release. error_exit D4h without MANIFEST.BTN; FATAL_PORT "taxes_assess" for a MANIFEST control
// that is no button or has no record.
void taxes_assess(void);
// No sailors: 1. Else the wages' input box (ESC: 0): CANCEL 0; else 1, the amount paid (at most
// the gold and the wages), short pay prestige - 1 and n sailors leaving (crew_sailors_change(-n),
// the ship's speed, crew and reverse speed updated); prestige at least -110. GD:PD-84: wages of 0
// send nobody away; GD:PD-68: a join (n below 0) is capped at space_sailor_room(), at least 0.
int16_t crew_wages_pay(void);

// [DR-1.0.1 #265] [DR-1.0.1 #270] Ported by T-3.1 (#270): sf3_town.c (TA-1.0.1.9 §4.1, §4.4,
// §4.11, AD-4, AD-5, AD-10, AD-12; GD:PD-48; coding plan CP_270 D-2 to D-6).
// 1 a loan up to ship_assets_value() / 15, 2 a loan's payment then (none made) a deposit, 3 a
// withdrawal, through input boxes whose ESC gives esc_result; any other action nothing.
void bank_action(int16_t action, int16_t esc_result);
// 1 BLESS, 2 HEAL WOUNDS (the box's ESC: esc_result), 3-6 the cures, 7 RESTORE LOST LEVELS, 8 RAISE
// DEAD, through crew_select; then crew_hp[0..9] the officers' hp and DEFAULT.PTY written.
void temple_action(int16_t action, int16_t esc_result);
// 7 when w is docked at planet 6 in story stage 2 or 4, else 0; reads only w.
int16_t governor_invitation(World *w);
// Stage 2: briefing 2, stage 3 and the point DWARVEN CITADEL; then stage 4: briefing 4, stage 5 and
// the point NEOGI MEETING; each restarts anim.
void governor_audience(MDA_ANIM *anim);
// 1 taxes_pay(esc_result), 2 the audience with an invitation, 3 and 6 mission_offer(1) and (2), 4
// COLLECT REWARD (GD:PD-48: done[active - 1] marked), 5 the letter of marque; any other nothing.
// FATAL_PORT "hall_action" for a reward's active 0 or above 36.
void hall_action(int16_t action, MDA_ANIM *anim, int16_t esc_result);

// [DR-1.0.1 #265] [DR-1.0.1 #272] Ported by T-4.1 (#272): sf3_shop.c (TA-1.0.1.9 §4.1, §4.5,
// §4.11, AD-4, AD-7, AD-10; GD:PD-46; coding plan CP_272 D-2 to D-6).
// The header's 6 bytes read from offset 0 over *hdr, unchecked (a short read keeps the rest); 0.
int16_t inv_header_read(INV_HEADER *hdr, FILEOBJ *f);
// Line index (at 6 + 6 x index) into *item: 0; a read other than 6 bytes zeroes *item: 1.
int16_t inv_item_read(INV_ITEM *item, int16_t index, FILEOBJ *f);
// *item written at line index; 0.
int16_t inv_item_write(INV_ITEM *item, int16_t index, FILEOBJ *f);
// For i from 0 while i < count: line lines[i] (GD:PD-46) by bought[i], added when add's low byte
// is nonzero (16-bit), else lowered with the floor at 0; 0. lines is not NULL for a count above 0.
// FATAL_PORT "inv_stock_update" for a line below 0 or one not read whole, before its write.
int16_t inv_stock_update(int16_t count, uint8_t *bought, FILEOBJ *f, int16_t add,
                         const int16_t *lines);
// w's week_updated 0: nothing. Else LOCATIONS.md's weekly restock of every whole line on rng
// (CARGO.CRG's price above 10,000 one piece, else a share of the count; then the minimum), the
// changed lines written, week_updated cleared.
void inv_restock(World *w, FILEOBJ *f, BorlandRand *rng);
// The first line of id gains count (16-bit), no draw; with none, {id, count, 25 + r75, 0} is
// written at the file's end (one draw on rng).
void inv_stock_add(int16_t id, int16_t count, FILEOBJ *f, BorlandRand *rng);
// name past its "<digits>x" count when it starts with a digit, copied into dst; dst. FATAL_PORT
// "list_name_strip_count" for a first byte 80h-FEh and for a digit-led name without 'x'.
char *list_name_strip_count(char *name, char *dst);

// [DR-1.0.1 #265] [DR-1.0.1 #273] Ported by T-4.2 (#273): sf3_shop.c (TA-1.0.1.9 §4.1, §4.5, AD-7,
// AD-10, AD-12, AD-15; GD:PD-46, GD:PD-85; coding plan CP_273 D-2 to D-6, D-13).
// BUY at <base><number>.inv for member (restocked first): a file without a whole line "STORE OUT
// OF STOCK"; else the panel lists the lines with a count (at most 50 read) until OK buys
// (shop_buy_cargo or shop_buy_items, then each listed file line lowered: GD:PD-46) or EXIT, ESC or
// a right release leaves; a file whose lines are all at 0 opens the panel on the empty list
// ("None", COST 0: GD:PD-85). error_exit 1EAh without the file; FATAL_PORT "shop_buy" for a member
// outside 0-9, a dock_port_slot above 5, a name without a NUL, a refused name block and a BUYSTUFF
// control that is no button or has no record.
void shop_buy(int16_t number, char *base, int16_t member);
// Each line with counts[i] not 0 into the member's first empty item slot as one stack (quantity x
// count, a byte; identified), paid at prices[i] x counts[i]; no slot: "CANNOT CARRY" and the counts
// from that line on 0. error_exit 13Ch for no block; FATAL_PORT "shop_buy_items" for a member
// outside 0-9 before its items' read.
void shop_buy_items(int16_t *ids, uint8_t *counts, int32_t *prices, int16_t member, int16_t lines);
// 1 BUY and 2 SELL through crew_select (ESC nothing) at the store str<number>; any other nothing.
void store_action(int16_t action, int16_t number);

// [DR-1.0.1 #265] [DR-1.0.1 #274] Ported by T-4.3 (#274): sf3_shop.c (TA-1.0.1.9 §4.1, §4.5,
// §4.11, AD-4, AD-6, AD-10, AD-12; GD:PD-49, GD:PD-50, GD:PD-82; coding plan CP_274 D-3 to D-8).
// The cargo purchase of each line with counts[i] not 0 (CARGO.CRG record ids[i], by kinds[i]):
// goods and crated paid price x count into DEFAULT.CRG; a helm paid price x count, installed in an
// empty helm slot (the record's id: GD:PD-50) else into the hold; a weapon paid once, into the
// first empty slot else the hold; a hull paid once with ours sold (type FFh), else "MUST SELL OLD
// HULL FIRST". GD:PD-82: a line that would append to a hold of 32,767 lines shows "OUT OF CARGO
// SPACE." and zeroes its count and every later one, unpaid. FATAL_PORT "shop_buy_cargo" for a
// paying member outside 0-9.
void shop_buy_cargo(int16_t *ids, uint8_t *kinds, uint8_t *counts, int32_t *prices, int16_t member,
                    int16_t lines);
// ITEMS.ITM record item into w's weapons[slot] (fire flag, ac_magic its durability), the slot's
// item and template (4 draws on rng), weapon_count + 1, party's gunners + its crew and spare_crew
// less it (at least 0). FATAL_PORT "ship_weapon_install" for a slot outside 0-9.
void ship_weapon_install(World *w, PARTY *party, int16_t item, int16_t slot, BorlandRand *rng);
// SHIPW.SWD record id - 50 (GD:PD-49) over *slot, then x and y each +-r15 on rng (4 draws); 0.
// FATAL_PORT "ship_slot_template_read" for an id below 50.
int16_t ship_slot_template_read(SHIP_SLOT *slot, int16_t id, BorlandRand *rng);
// w's ship becomes SHIPS.SHI record type + 1 at full hull, its offsets loaded, keeping the name,
// helm, crew, slots, party, cargo_load and weapons. FATAL_PORT "ship_hull_replace" for a name
// without a NUL in its 31 bytes.
void ship_hull_replace(World *w, int16_t type);

// [DR-1.0.1 #265] [DR-1.0.1 #275] Ported by T-4.4 (#275): sf3_shop.c (TA-1.0.1.9 §4.1, §4.5,
// §4.11, AD-4, AD-7, AD-10, AD-12, AD-13; GD:PD-24, GD:PD-47, GD:PD-76, GD:PD-83; coding plan
// CP_275 D-4 to D-10).
// SELL at <base><number>.inv for member: the hull, the weapons, the hold and the member's items by
// the header's sells, every entry listed (GD:PD-83), until OK sells the marked ones
// (shop_sell_apply) or EXIT, ESC or a right release leaves; no entry: "YOU HAVE NOTHING I WISH TO
// BUY." and the file closed (GD:PD-24). error_exit 15Bh for no items block, 162h without the file,
// 2ACh without BUYSTUFF; FATAL_PORT "shop_sell" for a refused name block or array, a picture of 12
// or more, a dock_port_slot above 5, a name without a NUL and a BUYSTUFF control that is no button
// or has no record.
void shop_sell(int16_t number, char *base, int16_t member);
// The member's items of category 0-3 (any other: none) added from *count (GD:PD-83: 32-bit) with
// their names, types, slots and prices (half the value with w's port percent, at least 1); 0.
// FATAL_PORT "sell_list_add_items" for a refused name block, a name without a NUL and a
// dock_port_slot above 5.
int16_t sell_list_add_items(World *w, int16_t category, int32_t *count, char **names,
                            uint8_t *types, int16_t *slots, int32_t *prices, ITEM *items);
// Each marked line of lines pays the member its price and restocks f on rng: an item its slot's
// id and quantity (the slot cleared), our hull its own record (GD:PD-47; types 11, 12 none, type
// FFh), a weapon its item (the slot cleared, weapon_count - 1), a helm, a hold record its item by
// the original's ratio (amount 0). The hold's amount-0 records removed at full width (GD:PD-76),
// DEFAULT.CRG saved, w's cargo_load recomputed. FATAL_PORT "shop_sell_apply" for a paying member
// outside 0-9, an item slot outside 0-15, a weapon slot outside 0-9, a hold slot outside the hold.
void shop_sell_apply(World *w, PARTY *party, int32_t lines, int16_t *marks, int16_t *slots,
                     uint8_t *types, int32_t *prices, ITEM *items, INV_HEADER *hdr, FILEOBJ *f,
                     CARGO *cargo, int16_t *cargo_count, int16_t member, BorlandRand *rng);

// [DR-1.0.1 #265] [DR-1.0.1 #276] Ported by T-4.5 (#276): sf3_drydock.c (TA-1.0.1.9 §4.1, §4.6,
// AD-5, AD-10, AD-12, AD-16; GD:PD-38, GD:PD-86; coding plan CP_276 D-3 to D-8, D-14).
// The shipyard's button: 1 REPAIR HULL (1000 GP a point, 2000 while the damage exceeds half of
// hull_max; the box's ESC returns number), 2 drydock_repair_weapons, 3 drydock_modify_hull, 4 SELL
// and 5 BUY at dry<number> for the captain, 11 CHANGE SHIPS NAME (100 GP; ESC returns number); any
// other nothing; then the dispatcher reset with the screen's buttons. FATAL_PORT "drydock_action"
// for a ship name without a NUL at CHANGE SHIPS NAME.
void drydock_action(int16_t action, int16_t number);
// REPAIR SHIP'S ARMAMENT: the damaged slots counted by item; none, or none listable by weapon id
// (GD:PD-86), "NO SHIP WEAPONS DAMAGED"; else the list of the weapons of id not 0 and charges 0, a
// quarter of each price, until CANCEL, OK or ALL within the gold, Enter's list result (GD:PD-38:
// the marked rows' total, no gold check), ESC or a right release; a repair asked for and confirmed
// pays and sets each marked weapon's charges 1. FATAL_PORT "drydock_repair_weapons" for a refused
// row block and a weapon name without a NUL.
void drydock_repair_weapons(void);
// MODIFY SHIP'S HULL over SHIPMOD (error_exit 1B8h without it): THICKEN, PLATE, REBUILD, NETTING,
// RIGGING, STRIP, each priced by tonnage and confirmed, until EXIT, ESC, a right release or a quit;
// then ship_crew_update with penalty 0 and, at EASY, maneuver 0. SHIPMOD stays allocated.
void drydock_modify_hull(void);
// REBUILD's material over SHIPMAT (error_exit 16Ah without it): THICK WOOD to CRYSTAL set
// hull_material 1-5 with "YOUR SHIP IS REBUILT WITH %s.", EXIT, ESC, a right release or a quit
// nothing. SHIPMAT stays allocated.
void drydock_hull_material_select(void);

// [DR-1.0.1 #265] [DR-1.0.1 #278] Ported by T-5.1 (#278): sf3_jobs.c (TA-1.0.1.9 §4.1, §4.7,
// §4.11, AD-4, AD-10, AD-12, AD-17; GD:PD-76, GD:PD-82, GD:PD-87; coding plan CP_278 D-2 to D-7).
// The warehouse's button: 1 BUY and 2 SELL at wrh<number> for the captain; 3 the manifest and 4 the
// delivery of an active job, else "NO CURRENT DELIVERY."; 5 with an active job "YOU HAVEN'T
// DELIVERED YOUR CURRENT CARGO.", else the offer (the ledger's cargo_jobs by prestige, at least 7,
// against a d100): the job generated, its manifest, "DO YOU ACCEPT THIS JOB?" (OK loads it, NO
// zeroes it and lowers cargo_jobs by 20) or "NO JOBS AVAILABLE NOW."; any other action nothing.
void warehouse_action(int16_t action, int16_t number);
// w's job drawn on rng from party's captain's prestige and w's free hold space (its cargo_load set
// by ship_cargo_space_free): a job planet other than the dock planet, a port, the lines from
// CARGO.CRG within a price limit, the fee (at least 1000). FATAL_PORT "cargo_job_generate" for a
// record priced 0, before its division.
void cargo_job_generate(World *w, PARTY *party, BorlandRand *rng);
// The job's MANIFEST box on the panel until EXIT, ESC or a right release; then the panel and the
// chain after g_panel_last_button redrawn. error_exit 94h without MANIFEST.BTN (behind C2's
// FATAL_FILE); FATAL_PORT "cargo_job_manifest" for a MANIFEST control that is no button or has no
// record, and for a NULL g_panel_last_button at the close.
void cargo_job_manifest(void);
// g_world's job from (x, y): its destination, port, fee and lines in tons or pounds. FATAL_PORT
// "cargo_job_draw" for a job planet above 7 or a port name index above 15 (before any draw) and for
// a line's name without a NUL.
void cargo_job_draw(int16_t x, int16_t y);
// w's job lines appended to DEFAULT.CRG at their amounts (GD:PD-82: C4's stop at 32,767 lines, no
// refusal); the hold not tested, cargo_load not recomputed.
void cargo_job_load(World *w);
// g_world's job delivered at the dock: the wrong planet or port refused; else the lines taken from
// the hold's records (GD:PD-76: at full width), paid, fined or partly paid by the missing value,
// prestige moved, the job zeroed, the emptied lines removed and DEFAULT.CRG saved. GD:PD-87: in the
// removal, an emptied copy past the lines left lowers the count only while the last line left is
// emptied too.
void cargo_job_deliver(void);

// [DR-1.0.1 #265] [DR-1.0.1 #279] Ported by T-5.2 (#279): sf3_trade.c (TA-1.0.1.9 §4.1, §4.8,
// AD-6, AD-10, AD-12; GD:PD-37, GD:PD-76, GD:PD-81, GD:PD-82; coding plan CP_279 D-3 to D-7).
// LETS TRADE's menu until EXIT: BUY trade_buy, SELL trade_sell, the menu again; ESC or a right
// release before any choice runs neither (GD:PD-37), after one repeats it. FATAL_PORT
// "trade_screen" for a chain under three buttons.
void trade_screen(GADGET *buttons);
// The trader's words in the say box, three lines a page with OVL07's "MORE" box between pages.
// FATAL_PORT "trade_say" for a line's write at index 110.
void trade_say(char *text);
// Our cargo offered to the trader from DEFAULT.CRG ("We have no cargo, Capt'n" for none): the
// haggle by OK, A BIT MORE, A LOT MORE and FORGET IT on g_rand; a sale pays the captain, appends
// the record to OP.CRG (GD:PD-82: C4's plain stop) and removes it from the hold (GD:PD-76: at full
// width); bad faith above 2 ends it. FATAL_PORT "trade_sell" for a chain under four buttons, an
// enemy market above 5, a record name without a NUL, a drawn index below 0 and a sale from a count
// of 8000h (before the move).
void trade_sell(GADGET *buttons);
// The trader's cargo bought from OP.CRG ("We have no cargo to sell to you." for none: GD:PD-81):
// the haggle by OK, A BIT LESS, A LOT LESS and FORGET IT; a purchase the gold covers into a hold of
// 32,767 lines shows "OUT OF CARGO SPACE." and ends unpaid (GD:PD-82, AD-6), else pays the trader,
// appends the record to DEFAULT.CRG and removes it from OP.CRG (GD:PD-76). FATAL_PORT "trade_buy"
// as trade_sell's.
void trade_buy(GADGET *buttons);

// [DR-1.0.1 #265] [DR-1.0.1 #281] Ported by T-6.1 (#281): sf3_tavern.c (TA-1.0.1.9 §4.1, §4.9,
// §4.11, AD-4, AD-5, AD-8, AD-9, AD-10, AD-12; GD:PD-44, GD:PD-68; coding plan CP_281 D-2 to D-7).
// A tavern's button: 1 a rumour by the ledger's rumors (a page at a time) or "YOU HEAR NOTHING OF
// INTEREST.", 2 mission_offer(0), 3 tavern_recruit(number), 4 an ale for 1 gold, 5 a round for
// 20-49 gold with a rumour by chance; any other action nothing.
void tavern_action(int16_t action, int16_t number);
// The rumour's record on rng: one of 0-9 in turn by w's rumor_next with 10 %, else 10-79.
int16_t tavern_rumor_pick_index(World *w, BorlandRand *rng);
// Record index of the tavern's R<number>T.RUM (is_true not 0) or R<number>F.RUM into buf (257
// bytes), decoded and trimmed; returns buf. error_exit(43h) without the file (behind C2's
// FATAL_FILE for a manifest name).
char *tavern_rumor_read(int16_t is_true, int16_t index, char *buf, int16_t number);
// base and party's captain's prestige band, at least 5.
int16_t recruit_chance(PARTY *party, int16_t base);
// LOOK FOR NEW RECRUITS: an officer for a dead slot, then sailors (GD:PD-68: at most the room under
// 110 sailors); esc_result is the HOW MANY box's ESC value, 16 after an accepted officer.
// error_exit(18Ah) or (18Eh) without ITEMS.ITM or DEFAULT.PIM at an accepted officer.
void tavern_recruit(int16_t esc_result);
// DEFAULT.CRW's living sailors kept, count added (above 0, rolled on rng) or the last -count
// dropped, DEFAULT.PTY and CREW.PIM rewritten (GD:PD-44: each sailor's own items) and party's
// split on w's ship. error_exit(5Fh), (63h), (7Bh), (9Eh), (C2h) at the original's places;
// FATAL_PORT "crew_sailors_change" when CREW.PIM cannot be created or a "crew keep" block refused.
void crew_sailors_change(World *w, PARTY *party, int16_t count, BorlandRand *rng);

// [DR-1.0.1 #265] [DR-1.0.1 #282] Ported by T-6.2 (#282): sf3_mission.c (TA-1.0.1.9 §4.10,
// §4.11, AD-4, AD-10, AD-12; coding plan CP_282 D-2 to D-5). scroll is SCROLL.MSH's image, the
// uint8_t * of msh_load and msh_draw (TA-1.0.1.9 §4.10's MSH *; CP_265 D-1).
// Story entry mission->story of STORY.LIB into dst, a zeroed 1,800-byte block, its tags filled from
// w's mission and planets (~REWARD~ the reward, ~PLANETA~ planet's name, every other planet tag
// planet2's); no terminator written. error_exit(139h), (13Fh) at the original's places;
// FATAL_PORT "story_load_text" for a length outside 0-1,799, a read or a write past 1,800 bytes, a
// tag of 256 characters or more and a planet tag's planet above 7.
void story_load_text(World *w, char *dst, MISSION *mission);
// w's mission's text in dst, a zeroed 1,800-byte block: the story, then the pay, the pay port and
// planet; returns dst. FATAL_PORT "mission_text_build" for a text past the block and a port name
// index above 15.
char *mission_text_build(World *w, char *dst);
// scroll at (x, y) and up to 11 lines of text in 2Fh; returns the rest, NULL after the last line;
// the text unchanged. FATAL_PORT "scroll_text_page" for a back-up below text.
char *scroll_text_page(char *text, int16_t x, int16_t y, uint8_t *scroll);
// g_world's mission's text on the scroll, a page at a time by More, until the last page's More,
// ESC or a right release. error_exit(24Bh), (251h) at the original's places; FATAL_PORT
// "mission_text_show" for a NULL g_panel_last_button at the close.
void mission_text_show(void);

// [DR-1.0.1 #265] [DR-1.0.1 #283] Ported by T-6.3 (#283): sf3_mission.c (TA-1.0.1.9 §4.10,
// §4.11, AD-4, AD-10, AD-12; GD:PD-55; coding plan CP_283 D-2 to D-7).
// The offer (0 the tavern's, 1 and 2 the hall's): an active mission's "DO YOU WISH TO CANCEL YOUR
// CURRENT JOB?", no jobs "NO JOBS AVAILABLE.", else a job less and story entry sailor_dice.bonus's
// mission drawn on g_rand (GD:PD-55: a ship mission keeps its planet), shown on the scroll and
// accepted or zeroed, under g_unpack_buf on g_save_buffer (22,000 bytes, 14,000 after).
// FATAL_PORT "mission_offer" for a ports read of a planet above 7 and a not_planet loop that has
// read every entry 0-35 with the dock's planet.
void mission_offer(int16_t mode);
// w's mission's chance (party's captain's prestige, a draw, g_prefs.difficulty), story and
// reward: a ship's type and reward, or a port mission's travel days and planet rewards, + bonus, at
// least 1,000. FATAL_PORT "mission_reward_compute" for a ship type above 11 and a port mission's
// planet above 7.
int32_t mission_reward_compute(World *w, PARTY *party, int32_t bonus, BorlandRand *rng);
// The days of travel between (x1, y1) and (x2, y2): dist_approx x 4096 / 1AAABh's low word / 24.
int16_t sys_travel_days(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
// One of planets 0, 1, 2, 5 and 6 drawn on rng, neither w's dock planet nor except (FFh: none).
int16_t mission_planet_pick(World *w, int16_t except, BorlandRand *rng);
// STORY.LIB entry index's type and tags into tags (FFh where absent), through g_sprintf_buf.
// error_exit(2DDh) without the file; FATAL_PORT "story_read_tags" for an access past the 250-byte
// window's bytes read (story entry 36) and a value of 10 characters or more.
void story_read_tags(STORY_TAGS *tags, int16_t index);
// src's characters to the next '~' into dst, NUL-ended; returns one past the '~'.
char *story_tag_value(char *src, char *dst);

// [DR-1.0.1 #339] TA-1.0.1.11 §4.1, §4.8: C11's eleven game/space functions under the originals'
// prototypes (their callers pass nothing else), each a stub in space_stubs.c until the task named
// ports it (TA-1.0.1.11 AD-1, §10; coding plan CP_339 D-4); that task states its contract.
// [DR-1.0.1 #340] Ported by T-1.2 (#340): sf3_board.c (TA-1.0.1.11 §4.4, AD-8, AD-12; CP_340
// D-4). OTC's results applied after E3, in the original's order: BOARD.CRW (error_exit(2Ch))
// gives the 10 officers, each merged into g_party.crew[i] (board_member_merge) with crew_hp[i] the
// fight's hp; DEFAULT.CRW (error_exit(3Ch)) walked to its first short read, each record above 0 hp
// taking BOARD.CRW's next record, merged as a sailor and written at its own place with crew_hp[10 +
// r] the fight's hp, a downed record kept with its crew_hp, the count word not written (GD:PD-5);
// crew_alive the living officers and sailors; DEFAULT.PTY written, then the split and ship.crew;
// the enemy crew table cleared whole and filled from OPCREW.CRW by its count word
// (error_exit(79h)); ship_crew_update and ship_speed_update (EASY: maneuver 0, speed at least 8),
// reverse_speed_max the speed up to 2; no living enemy: enemy_tactic 6, the enemy's speed 0, the
// combat song stopped. FATAL_PORT "board_result_apply" for a crew_hp slot of 120 or more, a
// BOARD.CRW sailor with no record left and an enemy record past WORLD_ENEMY_CREW_HP_SLOTS (AD-8,
// AD-12).
void board_result_apply(void);
// [DR-1.0.1 #340] Port-only, a rule function for GD:PD-3 (TA-1.0.1.11 §4.1, §4.4): out is fight
// with before's spell_lock, ai, ac_bonus, save_bonus[0..4] and thac0; an officer also takes
// before's item_ids, a sailor whose before has hp_max 0 gets hp_max 0. out may alias fight or
// before.
void board_member_merge(CHARACTER *out, const CHARACTER *fight, const CHARACTER *before,
                        bool officer);
// [DR-1.0.1 #342] Ported by T-2.1 (#342): sf3_loot.c (TA-1.0.1.11 §4.5, AD-9, AD-12, AD-13;
// CP_342 D-6). The loot after start mode 4, in the original's order: not docking, the enemy's
// images freed; the op area saved over save_op_buffer (22000 bytes). Story stage 6: the panel
// redrawn, "WHILE SEARCHING THE NEOGI VESSEL ...", briefing 6, stage 7, enemy_tactic 4, the enemy's
// speed 5, intent, argument and count 0, trigger 1, the MOTHER SHIP point of interest. Else, not
// the citadel (enemy_obj.kind 6): a mission encounter's reward (mission bit 3, prestige + 1, xp +
// 1000), the enemy crew table cleared whole, space = ship_cargo_space_free x 4000; not a
// HIVEMOTHER (type 11) loot_take_ship, then with space left loot_helm_offer and loot_weapons_pick;
// with space left loot_cargo_pick; loot_gold_and_items. Then flags bit 0, intent, ram_order and
// both speeds 0; with combat_state 1 and not docking the images reloaded (error_exit(46Bh),
// (473h)); the area restored and presented. Story stage 7: trigger 1, above 5 counts stage 9;
// stage 3 with the citadel: stage 4, captain_add_item(7Dh), "%s, YOU FIND A SCEPTRE.". FATAL_PORT
// "loot_enemy_ship" for a NULL save_op_buffer and a captain's name without a NUL.
void loot_enemy_ship(void);
// [DR-1.0.1 #342] TAKE THEIRS? (g_ship_class_names by picture); yes: the log line, the two SHIPs,
// weapon blocks, slots and counts swapped (error_exit(390h), (395h) for the blocks), ship.weapons,
// ship.party and enemy.weapons kept, ship.crew the old one, each weapons_items its side's;
// enemy_ship_type the old ship's; GD:PD-54: an air below 4 stored as 4, good air refilled fouled
// (air_replenish, quality 1), "OUR CREW WILL USE THIS AIR VERY QUICKLY."; the enemy sprite's size
// by the old ship's tonnage; crew_census with crew_hp[10..119] put back (AD-9); ship_speed_update
// and ship_crew_update with penalty 0 (EASY: speed at least 8, maneuver 0), reverse_speed_max the
// speed up to 2; "FLAG TRANSFERED!". FATAL_PORT "loot_take_ship" for a picture of 12 or more.
void loot_take_ship(void);
// [DR-1.0.1 #342] An enemy helm of 3, 4, 0Ah or 0Ch offered by TAKE? and REPLACE? (g_helm_names);
// two yeses: ours the enemy's, the enemy's 0. space is not read. FATAL_PORT "loot_helm_offer" for
// our helm of 14 or more.
void loot_helm_offer(uint32_t *space);
// [DR-1.0.1 #343] Ported by T-2.2 (#343): sf3_loot.c (TA-1.0.1.11 §4.5, AD-10, AD-12, AD-13;
// CP_343 D-7). GET SHIP WEAPONS, with more than 4000 of *space (unsigned): a row per weapon with an
// id ("NONE" for none), EXIT and TAKE (SWGET); TAKE installs the row's slot's weapon and SHIP_SLOT
// (GD:PD-56) in our first free slot, space - 4000, gunners + its crew, spare_crew - it (at least
// 0), weapon_count + 1; none free: "SHIP CANNOT HOLD MORE WEAPONS". error_exit FEh, 10Ah, 120h;
// FATAL_PORT "loot_weapons_pick" for a SWGET control that is no button and a panel without its last
// button.
void loot_weapons_pick(uint32_t *space, ITEM *weapons);
// [DR-1.0.1 #343] GET CARGO - MAX %d TONS over OP.CRG (cargo_file_load; GD:PD-76, PD-94: every
// record listed); TAKE appends every record in the file's order to DEFAULT.CRG while space lasts,
// the last cut to it (GD:PD-42), then rewrites OP.CRG with what was not taken (GD:PD-57, PD-81);
// an empty hold's "NONE" in colour 1 (GD:PD-96). error_exit 209h, 243h; FATAL_PORT
// "loot_cargo_pick" for a refused unchecked block, a negative count, a name without a NUL, a SWGET
// control that is no button and a panel without its last button.
void loot_cargo_pick(uint32_t *space);
// [DR-1.0.1 #343] The enemy's gold to the captain ("YOU FIND %ld GOLD!" or "YOU FIND NO GOLD."),
// then 1 + r x 5 / 8000h items (EASY more, HARD fewer) on g_rand, each offered by "YOU FIND A %s!
// KEEP IT?" and kept in the captain's first free item slot with ITEMS.ITM's record in DEFAULT.PIM
// (none free: lost silently, GD §13). error_exit 32Eh, 332h; FATAL_PORT "loot_gold_and_items" for
// a generic_name without a NUL.
void loot_gold_and_items(void);
// [DR-1.0.1 #346] Ported by T-3.2 (#346): sf3_outcome.c, OVL08's four, which nothing calls
// (GD:PD-1; TA-1.0.1.11 §4.7, AD-7; CP_346 D-1). The box of "YOU RECIEVE %ld GP AND CARGO."
// unformatted (kept), enemy_gold to the captain and 0, cargo_transfer(100, default.crg, op.crg),
// the log " ENEMY SURRENDERED.".
void outcome_enemy_surrender_cargo(void);
// [DR-1.0.1 #346] "YOU RECIEVE %ld GP." with enemy_gold (32-bit), enemy_gold to the captain and 0,
// the log " ENEMY SURRENDERED."; no cargo moves.
void outcome_enemy_surrender_gold(void);
// [DR-1.0.1 #346] A d100 below 10: "YOU AND YOUR CREW ARE ENSLAVED." and game_over(2); below 60:
// outcome_cargo_taken; else a d100 below 50: the die text paged and game_over(1); else crew[0..3]'s
// gold to enemy_gold, cargo_transfer(100, op.crg, default.crg), the rescue text paged, a ship below
// 60 tons helm 3, and the two logs.
void outcome_player_surrender(void);
// [DR-1.0.1 #346] "YOUR GOLD AND CARGO ARE TAKEN.", crew[0..3]'s gold to enemy_gold,
// cargo_transfer(100, op.crg, default.crg), the log " ENEMY FORCED US TO SURRENDER.".
void outcome_cargo_taken(void);

// [DR-1.0.1 #188] TA-1.0.1.7 §4.5: the file requester's checks, listing and drives, in
// sf3_filereq.c (TA-1.0.1.7 AD-1; coding plan CP_188 D-2 to D-10). The checks and the listing take
// all they read as parameters and call no presentation (TA-1.0.1.7 §12 seam 3).

// The size of the requester's path buffers and of the caller's path, its NUL included
// (TA-1.0.1.7 §4.5 Buffers, AD-7).
enum { FILEREQ_PATH_SIZE = 128 };

// 1 when Borland's toupper of c (-1 stays -1; any other code its low byte, less 20h for 61h-7Ah)
// equals a byte of set, else 0.
int16_t char_in_set(int16_t c, const char *set);
// A BrandCompare over char * elements: -1, 0 or 1 by the sign of strcmp of the two strings.
int16_t filereq_name_cmp(const void *a, const void *b);
// count > 1: names' first count pointers sorted by filereq_name_cmp (brand_qsort); the strings
// stay where they are. Otherwise nothing.
void filereq_sort_names(char **names, int16_t count);
// 7 when name is a DOS name: not empty, none of * ? \ space : (char_in_set), at most 8 characters
// before the first '.' and at most 3 after it (a later '.' one of the 3); else 0.
int16_t filereq_name_valid(const char *name);
// 7 when every '\'-separated component of path, after a drive "X:" and one leading '\', is
// filereq_name_valid (the empty path and a bare drive included); else 0, at the first that fails.
int16_t filereq_path_valid(const char *path);
// 1 when the drive of letter (letter - 'A' as a byte) can be selected, files_setdisk and
// files_getdisk with the current drive set back: C: alone (GD-1.0.1 PD-11), else 0.
int16_t filereq_drive_exists(char letter);
// filereq_drive_exists(letter): no drive is a floppy to read (TA-1.0.1.7 AD-4).
int16_t filereq_drive_ready(char letter);
// The rows of path's directory: an empty path is the current one ("C:\SPELLJAM"); at most 75 files
// of pattern and 75 directories of attribute exactly 10h, each list sorted, a first "." dropped and
// the ".." after it made "..PARENT"; names and kinds (150 entries each) get the directories (kind
// 0) then the files (kind 1), nothing past the count, and a count of 0 sets names[0] to NULL alone.
// Each row is a mem_alloc block the caller frees with mem_free. path (FILEREQ_PATH_SIZE bytes)
// ends cut at its last '\'. Returns the count. A first block of either list that cannot be had is
// FATAL_PORT "filereq_list_dir"; a later one error_exit(16Ah) for files, (18Bh) for directories.
int16_t filereq_list_dir(char *path, char **names, uint8_t *kinds, const char *pattern);
// path (FILEREQ_PATH_SIZE bytes) cut at a '.' after its last '\' and given pattern's extension (the
// copy from its first '.' of its first 7 characters; none without one), bounded; returns path.
char *filereq_set_ext(char *path, const char *pattern);

// [DR-1.0.1 #189] TA-1.0.1.7 §4.5: the modal file requester, a 160 x 140 box at (x, y) over the
// rows of pattern (coding plan CP_189 D-12). path holds FILEREQ_PATH_SIZE bytes: read at the open
// ("" the current directory, "C:\SPELLJAM") and written only on a result of 1, with the full
// name (the path, a backslash, FILE and pattern's extension). flags bit 0: the file must exist
// ("FILE NOT FOUND"); bit 1: an existing file asks "FILE EXISTS, OVERWRITE?". Returns 1 for a file,
// else 0, except that ESC or a right release outside an edit returns the result word as the last
// PATH commit or OK left it: 1 after a committed PATH entry, with path unchanged (the kept quirk).
// Coordinates are 16-bit sums. FILEREQ.BTN missing is C2's FATAL_FILE inside btn_load.
int16_t filereq_run(char *path, const char *pattern, const char *title, uint16_t flags, int16_t x,
                    int16_t y);

// [DR-1.0.1 #191] TA-1.0.1.7 §4.6: the SAVE GAME and LOAD GAME dialogs, in sf3_disk.c (coding plan
// CP_191 D-2, D-3; GD-1.0.1 PD-25).
// The requester ("*.gsf", flags 2: an existing file asks) at (75, 16); cancelled, 0 with nothing
// else done. Else the timer suspended, an open log entry's CAPLOG.TMP appended to CAPLOG.LOG
// (error_exit(22Ch) when CAPLOG.LOG can be neither opened nor created) and removed, DEFAULT.PTY
// written, save_game of the chosen name (the requester's empty name, after a committed PATH entry,
// among them), the timer resumed; save_game's 7 shows "SAVE FAILED." and returns 0, its 0
// returns 1.
int16_t save_game_dialog(void);
// The timer suspended; not docking, the enemy's nine images freed and cleared; the requester
// ("*.gsf", flags 1: the file must exist) at (75, 16) and on a file load_game. Cancelled, or
// load_game's 7 (nothing loaded), in combat (combat_state 1): the panel redrawn, the combat buttons
// chained after it and drawn, combat_panel_setup and, not docking, the enemy's images reloaded
// (CITADEL for picture 'b', else SHP<picture>S0-8; error_exit(277h) or (27Fh) for one that does
// not load); no panel there is FATAL_PORT "load_game_dialog". Then the timer resumed.
void load_game_dialog(void);

// [DR-1.0.1 #192] TA-1.0.1.7 §4.6: the panel's DISK menu, in sf3_disk.c (coding plan CP_192 D-2,
// D-3, D-5; GD-1.0.1 PD-25). DISK.BTN chained after the panel's last button and drawn, then a loop
// per tick until ESC, a right release or a button ends it. Group 100: LOAD sets g_sf3.start_mode 1;
// SAVE runs save_game_dialog, then DEFAULT.PTY and PREFS.DAT whatever it returned; QUIT asks "QUIT
// WITHOUT SAVING?" and on OK quits; SAVE AND QUIT writes both files and quits only when the dialog
// returned 1, else the menu stays; EXIT leaves. A quit sets g_sf3.quit_to_dos 7 and clears
// ram_order and enemy_intent when either is 3. A button outside group 100 ends the menu and is
// returned, else 0. Leaving: DISK unchained (the panel's next NULL), freed, the panel redrawn. No
// panel is FATAL_PORT "disk_menu"; DISK.BTN missing is C2's FATAL_FILE inside btn_load.
int16_t disk_menu(void);

#endif
