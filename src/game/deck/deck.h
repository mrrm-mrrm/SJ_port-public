// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #300] [DR-1.0.1 #306] [DR-1.0.1 #308] [DR-1.0.1 #309]
// [DR-1.0.1 #310] [DR-1.0.1 #312] [DR-1.0.1 #313] [DR-1.0.1 #314] [DR-1.0.1 #316] [DR-1.0.1 #317]
// [DR-1.0.1 #319] [DR-1.0.1 #320] [DR-1.0.1 #321]
// Public header of module game/deck: OTC: the boarding fight (TA-1.0.1 §3). #37 declares OTC's
// module entry (TA-1.0.1 §4.2; TA-1.0.1.1 §4.8). #300 adds TA-1.0.1.10 §4.2: OTC's scene state
// g_otc with deck_reset and the host types, and declares every C10 function under its final
// prototype (§4.1, §4.9, §4.11), each a stub in deck_stubs.c until its task ports it (§4.12, AD-2;
// coding plan CP_300 D-1 to D-4). #306 marks T-3.2's group ported (coding plan CP_306 D-10), #308
// T-4.1's (coding plan CP_308 D-10), #309 T-4.2's (coding plan CP_309 D-10), #310 T-4.3's (coding
// plan CP_310 D-10), #312 T-5.1's (coding plan CP_312 D-9), #313 T-5.2's (coding plan CP_313
// D-11), #314 T-5.3's (coding plan CP_314 D-14), #316 T-6.1's (coding plan CP_316 D-12), #317
// T-6.2's (coding plan CP_317 D-12), #319 T-7.1's (coding plan CP_319 D-10), #320 T-7.2's with
// GD-1.0.1 PD-15's two start fields (coding plan CP_320 D-9, D-10), #321 T-7.3's (coding plan
// CP_321 D-5).
#ifndef SJ_GAME_DECK_DECK_H
#define SJ_GAME_DECK_DECK_H

// [DR-1.0.1 #300] CP_300 D-1: bool (the AI decision), the fixed-width types; POINT, RECT and
// DRAWBUF; FILEOBJ; GADGET and GUI_RESULT; INPUT_EVENT; BorlandRand; CHARACTER, ITEM, PARTY and
// the OML records.
#include <stdbool.h>
#include <stdint.h>

#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/util/util.h"
#include "game/world/world.h"

// [DR-1.0.1 #300] TA-1.0.1.10 §4.2 (CP_300 D-3): the host types, memory only, never stored, no
// codec: SJ_decomp annotations/types/core.h's fields, widths and order under TA-1.0.1 AD-7.

// An item in a fight (26 bytes in the original): the copy of an ITEM board_crew_build and
// enemy_items_load make for each combatant, count of them per crew record.
typedef struct COMBAT_ITEM {
    int16_t id;             /* +00 ITEM.id */
    uint16_t flags;         /* +02 ITEM.flags; 40h readied */
    int8_t quantity;        /* +04 ITEM.quantity */
    uint8_t charges;        /* +05 ITEM.charges */
    ITEM_EFFECT effects[5]; /* +06 ITEM.effects */
} COMBAT_ITEM;

// Where a figure stands and how it looks (14): FIGURE.pos, and the walker of a fight without an
// enemy crew.
typedef struct FIGURE_POS {
    uint8_t facing; /* +0 0-3, the ICON0.LIB frame */
    int16_t deck;   /* +1 the deck map: 0 the enemy's ship */
    int16_t level;  /* +3 the map's level (the citadel's defenders -1) */
    int16_t x;      /* +5 map column */
    int16_t y;      /* +7 map row */
    int16_t width;  /* +9 size in cells (figure_size_from_icon) */
    int16_t height; /* +B */
    uint8_t icon;   /* +D slot in the icon library */
} FIGURE_POS;

// A figure on the deck map (21): an officer, one of the first eight enemies, or up to five sailors.
typedef struct FIGURE {
    uint8_t side;        /* +00 0 ours (BOARD.CRW), 1 the enemy's (OPCREW.CRW) */
    uint8_t first;       /* +01 the record of its first member in that crew file */
    uint8_t members;     /* +02 crew records it stands for */
    uint8_t alive;       /* +03 members with hp > 0 */
    uint8_t able;        /* +04 members that can act */
    uint8_t unconscious; /* +05 members below 0 hp but above -10 */
    uint8_t flags;       /* +06 1 invisible, 2 fire shield, 4 guarding, 8 the guard has attacked */
    FIGURE_POS pos;      /* +07 */
} FIGURE;

// One entry of the turn order (3), sorted by initiative, lowest first.
typedef struct COMBAT_ORDER {
    uint8_t figure;     /* +0 index into the figures */
    uint8_t initiative; /* +1 rand(100) */
    uint8_t flags;      /* +2 bit 0 delayed */
} COMBAT_ORDER;

// One lasting cloud on a cell (7).
typedef struct COMBAT_EFFECT {
    int16_t x, y;   /* +0, +2 cell */
    uint8_t kind;   /* +4 0 free, 39h a cloud that incapacitates, 3Ah a poison gas */
    uint8_t rounds; /* +5 rounds left */
    int8_t level;   /* +6 the level it lies on */
} COMBAT_EFFECT;

// The outcome of one combatant's attacks on a figure (34).
typedef struct ATTACK_RESULT {
    int16_t killed;     /* +00 */
    int16_t injured;    /* +02 */
    int16_t unaffected; /* +04 */
    int16_t damage;     /* +06 */
    int16_t hits;       /* +08 */
    int16_t animate;    /* +0A nonzero: the sounds and the missile animation */
    int16_t report;     /* +0C nonzero: the messages */
    char verb[20];      /* +0E "SWINGS", "SHOOTS", "ATTACKS" or a natural attack's word */
} ATTACK_RESULT;

// OTC's line stepper (30): a Bresenham line between two points, on the caller's stack.
typedef struct LINE_STEP {
    int16_t x1, y1, x2, y2;         /* +00-+06 start and end */
    int16_t x, y;                   /* +08, +0A current point */
    int16_t speed;                  /* +0C points per call */
    int16_t dir_x, dir_y;           /* +0E, +10 direction */
    int16_t err_diag, err_straight; /* +12, +14 the error's change on a diagonal, straight step */
    int16_t octant;                 /* +16 0-7 */
    int16_t err;                    /* +18 */
    int16_t vertical, horizontal;   /* +1A, +1C */
} LINE_STEP;

// The level as read (the original's 22-byte map struct): the header, then the port's buffers in
// place of the editor's pointers (TA-1.0.1.10 §4.2).
typedef struct OML_LEVEL {
    OML_LEVEL_HEADER h;
    OML_DANIM *danims;
    OML_DRESSING *dressings;
    OML_CELL *cells;
} OML_LEVEL;

// [DR-1.0.1 #300] TA-1.0.1.10 §4.2, AD-3 (CP_300 D-2): OTC's written globals, SJ_decomp
// src/otc/GLOBALS.tsv's, as named fields: first the g_combat cluster (DGROUP:3D0A, 12Eh bytes) in
// address order, each under its name less g_combat_, then the other globals OTC writes or that its
// fields' blocks hang from, in address order, each less g_, then the three port-only fields. Each
// carries its DGROUP address. The cluster's unlabelled bytes 3D4C-3D4F, 3D52-3D53, 3D56-3D57 and
// 3DA2-3DA5 get no field. The tables OTC only reads are no fields: each is static const in the file
// that reads it, or in deck_internal.h when two files do (IP-1.0.1.10 §1).
typedef struct OtcState {
    uint8_t loot; /* 3D0A g_combat (+0): LOOT sets it; `main` then passes start mode 4 */
    uint8_t enemy_talks, negotiated, talk_result, refusal;     /* 3D0B-3D0E */
    uint8_t weapon_missile, can_attack, phase, ai_state;       /* 3D0F-3D12 */
    uint8_t target_mode, can_delay, song;                      /* 3D13-3D15 */
    int16_t enemy_levels, crew_levels, target_x, target_y;     /* 3D16-3D1C */
    int16_t deck, level, order_pos, undo_x, undo_y;            /* 3D1E-3D26 */
    int16_t moves, undo_moves, undo_level, undo_deck;          /* 3D28-3D2E */
    int16_t view_cell, view_row, view_col, margin, over;       /* 3D30-3D38 */
    int16_t enemy_count, crew_count, officer_count;            /* 3D3A-3D3E */
    int16_t figure_count, ship_type, enemy_ship_type;          /* 3D40-3D44 */
    int16_t effect_count, effect_max, round;                   /* 3D46-3D4A */
    uint16_t pause_until;                                      /* 3D50 */
    uint16_t ticks;                                            /* 3D54 */
    COMBAT_ITEM **crew_items, **enemy_items;                   /* 3D58, 3D5C */
    OML_LEVEL *map;                                            /* 3D60 */
    GADGET *panel;                                             /* 3D64 */
    void *dress_lib, *tnm_lib, *icon_lib;                      /* 3D68, 3D6C, 3D70 */
    void *spellanm10, *spellanm11;                             /* 3D74, 3D78 */
    FILEOBJ *spellanm_file;                                    /* 3D7C */
    void *tile_lib;                                            /* 3D80 */
    FIGURE_POS *active_pos;                                    /* 3D84 */
    CHARACTER *active;                                         /* 3D88 */
    FIGURE_POS walker;                                         /* 3D8C */
    FILEOBJ *map_file, *enemy_map_file;                        /* 3D9A, 3D9E */
    FILEOBJ *items_file, *board_file, *opcrew_file;            /* 3DA6, 3DAA, 3DAE */
    FIGURE *figures;                                           /* 3DB2 */
    COMBAT_ORDER *init_order;                                  /* 3DB6 */
    OML_DANIM spell_anim, anim10, anim11;                      /* 3DBA, 3DC7, 3DD4 */
    COMBAT_EFFECT *effects;                                    /* 3DE1 */
    uint8_t *bwood;                                            /* 3DE5 */
    char weapon_name[31];                                      /* 3DE9 */
    uint8_t icon_slots[48];                                    /* 3E08 */
    int16_t ai_door_side;                                      /* 0098 */
    int16_t msg_line, msg_lines;                               /* 00C7, 00C9 (init 4) */
    uint16_t oml_cells_max, oml_dressings_max, oml_danims_max; /* 00CB, 00CD, 00CF */
    uint8_t icon_id_count;                                     /* 055C */
    POINT drawbuf_pos, drawbuf_margin;                         /* 055D, 0561 */
    uint8_t *mouse_cursor_image;                               /* 3E48 */
    int16_t quit;                                              /* 3F4C */
    DRAWBUF *drawbuf;                                          /* 3F62 */
    int32_t msg_until;                                         /* 5410 */
    uint16_t danim_ticks[50], anim_ticks[2], spell_anim_tick;  /* 5414, 5478, 547C */
    int16_t vis_y_max, vis_y_min, vis_x_max, vis_x_min;        /* 547E-5484 */
    RECT view_rect;                                            /* 5486 */
    int16_t ai_start_x, ai_start_y;                            /* 548E, 5490 */
    int16_t adjacent_x, adjacent_y;                            /* 5496, 5498 */
    uint8_t ai_tactic, ai_action, ai_turn_reset_byte;          /* 549A-549C */
    uint8_t ai_path_step, ai_path_len, ai_next_state;          /* 549D-549F */
    uint16_t ai_pause_until;                                   /* 54A0 */
    ITEM ai_item;                                              /* 54A2 */
    COMBAT_ITEM *ai_item_slot;                                 /* 552A */
    uint8_t ai_path[24];                                       /* 552E */
    void *mask_shape;                                          /* 5546 */
    GADGET *target_buttons, *walk_buttons;                     /* 554A, 554E */
    GADGET *parley_buttons, *main_buttons;                     /* 5552, 5556 */
    // Port-only (TA-1.0.1.10 AD-8, AD-9, AD-10): each crew member's DEFAULT.CRW index, filled by
    // board_crew_build; g_combat_active as last read or written; the slot g_ai_item was filled
    // from, or NULL.
    uint16_t *sailor_index;
    CHARACTER active_base;
    COMBAT_ITEM *ai_item_source;
    // [DR-1.0.1 #320] Port-only (TA-1.0.1.10 §4.2, AD-22; GD-1.0.1 PD-15; coding plan CP_320
    // D-9): g_timer_ticks when phase 3 set pause_until, and when ai_turn's state 1 set
    // ai_pause_until.
    uint16_t pause_start;
    uint16_t ai_pause_start;
} OtcState;
extern OtcState g_otc;

// [DR-1.0.1 #300] Port-only: g_otc at OTC's program image (TA-1.0.1.10 §4.2): msg_lines 4, the one
// field GLOBALS.tsv marks initialized, the rest 0 and NULL. app_start adds it to proc's resets
// right after space_reset, so every entry starts from the image (TA-1.0.1.1 §4.2).
void deck_reset(void);

// [DR-1.0.1 #300] TA-1.0.1.10 §4.1, §4.9, §4.11 (CP_300 D-4): every C10 function but OTC's
// combat_panel_draw (AD-6), one group per porting task in TA-1.0.1.10 §10's order, each the
// original's prototype under TA-1.0.1 AD-7 (SJ_decomp include/otc_*.h); the original's main is
// otc_main (C1). A rule function (§4.11's table; AD-4) takes PARTY *party and OtcState *s before
// the original's parameters and BorlandRand *rng after them; s is const unless the function, or a
// callee, writes a field or a block a field points to. init_order_cmp takes brand_qsort's
// BrandCompare pair. Two are port-only: deck_member_write_merged (AD-9) and
// ai_action_choose_decide (§4.9); ai_move_plan takes the condition (§4.9).

// [DR-1.0.1 #300] stub until T-2.1; `otc_main.c`, `otc_setup.c`, `otc_map.c`. [DR-1.0.1 #302]
// Ported by T-2.1 (coding plan CP_302): otc_main up to combat_loop's call, then the port-only
// marker "otc_main end" (deck_unported) until T-2.2. [DR-1.0.1 #303] T-2.2 ported otc_main's end
// and the exec (coding plan CP_303 D-1).
// [DR-1.0.1 #37] OTC's module entry, called by app's dispatcher with our ship type, the enemy's
// (99 the citadel) and the refusal (0 or 100). [DR-1.0.1 #300] A stub until T-2.1, its fatal's
// name otc_main still (TA-1.0.1.1 §4.8; TA-1.0.1.10 §6).
void otc_main(uint8_t our_type, uint8_t enemy_type, uint8_t refusal);
void combat_init(uint8_t ship_type, uint8_t enemy_ship_type, uint8_t refusal);
void icon_lib_load(uint8_t *icon_ids, int16_t count);
int16_t crew_icons_collect(char *name, int16_t count, uint8_t *icon_ids, int32_t offset);
void board_crew_build(PARTY *party, OtcState *s, BorlandRand *rng);
int16_t enemy_items_load(OtcState *s, char *name, BorlandRand *rng);
void item_lists_free(COMBAT_ITEM **lists, int16_t count);
void *spellanm_load(int16_t index);
void figure_size_from_icon(FIGURE_POS *pos, void *icon_lib);
int16_t ipc_pos_read(FIGURE_POS *pos, int16_t index, FILEOBJ *f);
int16_t oml_random_open_cell(FILEOBJ *map, int16_t level, int16_t *x, int16_t *y, BorlandRand *rng);
void citadel_defenders_scatter(OtcState *s, BorlandRand *rng);
void combat_place_figures(PARTY *party, OtcState *s, BorlandRand *rng);
int16_t oml_level_read(OtcState *s, int16_t deck, int16_t level, OML_LEVEL *map);
void oml_level_free(OML_LEVEL *map);

// [DR-1.0.1 #300] stub until T-2.2; `otc_setup.c`. [DR-1.0.1 #303] Ported by T-2.2 (coding plan
// CP_303 D-2 to D-4).
void combat_cleanup(void);
void combat_items_write_back(const OtcState *s);
void crew_file_purge_dead(char *name);

// [DR-1.0.1 #300] stub until T-3.1; `otc_map.c`. [DR-1.0.1 #305] Ported by T-3.1 (coding plan
// CP_305).
void map_draw_target_mark(int16_t color, int16_t x, int16_t y);
void combat_view_center(int16_t x, int16_t y);
void combat_view_follow(FIGURE_POS *pos);
void combat_anims_step(void);
void combat_tick_handler(void);
int16_t oml_flags_opaque(uint8_t flags);
void combat_vis_flood(OtcState *s, int16_t x, int16_t y);
void combat_vis_walls(OtcState *s);
void combat_vis_update(OtcState *s);
void map_draw_tiles(OML_LEVEL *map, uint8_t *tiles, int16_t view_cell);
void map_draw_dressings(OML_LEVEL *map, uint8_t *dress, int16_t view_cell);
void map_draw_danims(OML_LEVEL *map, uint8_t *tnm, int16_t view_cell);
void figure_draw_active_frame(void);
void figure_draw_overlay(FIGURE *fig, int16_t x, int16_t y);
void icon_mask_with_tile(uint8_t *shape, uint8_t *mask);
void figures_draw_pass(uint8_t *icons, int16_t all, int16_t dead, int16_t view_x, int16_t view_y);
void figures_draw(uint8_t *icons, int16_t view_cell);
void walker_draw(uint8_t *icons, int16_t view_cell);

// [DR-1.0.1 #300] stub until T-3.2; `otc_panel.c`. [DR-1.0.1 #306] Ported by T-3.2 (coding plan
// CP_306).
void combat_death_sound(CHARACTER *c);
void combat_message_line(char *text, int16_t color);
void combat_message(char *text, int16_t color);
int16_t door_locked_dialog(int16_t cell);
char *char_status_text(CHARACTER *c, char *buf);
void combat_status_draw(void);
void combat_buttons_update(void);
void combat_click_to_key(const OtcState *s, INPUT_EVENT *ev);
void enemy_figure_info(CHARACTER *c, FIGURE *fig);
void squad_status_screen(FIGURE *fig);
void spell_result_report(int16_t killed, int16_t injured, int16_t resisted, int16_t damage,
                         CHARACTER *c, FIGURE *fig);

// [DR-1.0.1 #300] stub until T-4.1; `otc_move.c`. [DR-1.0.1 #308] Ported by T-4.1 (coding plan
// CP_308).
int16_t combat_enemy_adjacent(OtcState *s);
int16_t figure_step_check_ne(FIGURE_POS *pos);
int16_t figure_step_check_nw(FIGURE_POS *pos);
int16_t figure_step_check_se(FIGURE_POS *pos);
int16_t figure_step_check_sw(FIGURE_POS *pos);
int16_t figure_step_check_n(FIGURE_POS *pos);
int16_t figure_step_check_s(FIGURE_POS *pos);
int16_t figure_step_check_w(FIGURE_POS *pos);
int16_t figure_step_check_e(FIGURE_POS *pos);
void figure_move_n(FIGURE_POS *pos);
void figure_move_s(FIGURE_POS *pos);
void figure_move_w(FIGURE_POS *pos);
void figure_move_e(FIGURE_POS *pos);
void figure_move_ne(FIGURE_POS *pos);
void figure_move_nw(FIGURE_POS *pos);
void figure_move_se(FIGURE_POS *pos);
void figure_move_sw(FIGURE_POS *pos);
void figure_cell_enter(FIGURE_POS *pos);
CHARACTER *figure_member_read(const OtcState *s, FIGURE *fig, int16_t member);
void figure_member_write(const OtcState *s, CHARACTER *c, FIGURE *fig, int16_t member);
// Port-only (AD-9): figure_member_write's, merged against base: active_base or the caller's copy.
// [DR-1.0.1 #308] (coding plan CP_308 D-10)
void deck_member_write_merged(OtcState *s, const CHARACTER *c, const CHARACTER *base, FIGURE *fig,
                              int16_t member);
int16_t combat_active_read(OtcState *s, FIGURE *fig);
void combat_turn_begin(void);

// [DR-1.0.1 #300] stub until T-4.2; `otc_turn.c`. [DR-1.0.1 #309] Ported by T-4.2 (coding plan
// CP_309).
int16_t init_order_cmp(const void *a, const void *b);
void init_order_sort(OtcState *s);
void combat_initiative_roll(OtcState *s, BorlandRand *rng);
int16_t combat_cell_effects(FIGURE_POS *pos);
uint8_t char_disabling_condition(CHARACTER *c);
void combat_confused_move(void);
void combat_turn_next(void);
void combat_guards_react(void);
void combat_loop(void);

// [DR-1.0.1 #300] stub until T-4.3; `otc_round.c`. [DR-1.0.1 #310] Ported by T-4.3 (coding plan
// CP_310).
void combat_negotiate(void);
void combat_prefs_screen(void);
int16_t combat_disengage_roll(const OtcState *s, BorlandRand *rng);
void combat_main_button(GUI_RESULT *r);
void combat_walk_button(GUI_RESULT *r);
int16_t condition_times_out(int16_t code);
void char_combat_ac_update(const OtcState *s, CHARACTER *c, COMBAT_ITEM *items);
void crew_file_ac_update(const OtcState *s, FILEOBJ *f, int16_t count, COMBAT_ITEM **items,
                         int32_t offset);
void crew_file_round_update(const OtcState *s, FILEOBJ *f, int32_t offset, COMBAT_ITEM **items,
                            int16_t count);
void combat_figures_recount(void);
void combat_round_end(void);

// [DR-1.0.1 #300] stub until T-5.1; `otc_target.c`, `otc_items.c`. [DR-1.0.1 #312] Ported by T-5.1
// (coding plan CP_312).
void target_click_to_cell(const OtcState *s, int16_t *x, int16_t *y, INPUT_EVENT *ev,
                          int16_t range);
void active_face_cell(OtcState *s, int16_t x, int16_t y);
CHARACTER *target_figure_at(const OtcState *s, FIGURE **fig, int16_t x, int16_t y, int16_t mode);
int16_t combat_line_of_sight(const OtcState *s, int16_t x1, int16_t y1, int16_t x2, int16_t y2);
void target_info_draw(int16_t mode);
void target_cursor_ne(int16_t *x, int16_t *y);
void target_cursor_nw(int16_t *x, int16_t *y);
void target_cursor_se(int16_t *x, int16_t *y);
void target_cursor_sw(int16_t *x, int16_t *y);
int16_t target_cursor_n(int16_t y);
int16_t target_cursor_s(int16_t y);
int16_t target_cursor_w(int16_t x);
int16_t target_cursor_e(int16_t x);
int16_t combat_target_select(int16_t mode, int16_t range, CHARACTER **target, FIGURE **figure);
void attack_result_report(ATTACK_RESULT *r, ITEM *weapon, FIGURE *attacker, FIGURE *target);
int16_t target_figure_present(const OtcState *s, int16_t mode, int16_t x, int16_t y);
int16_t target_search(const OtcState *s, int16_t mode, int16_t *x, int16_t *y, int16_t facing,
                      int16_t range, int16_t level);
int16_t target_step_ok_ne(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_nw(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_se(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_sw(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_n(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_s(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_w(const OtcState *s, int16_t x, int16_t y, int16_t range);
int16_t target_step_ok_e(const OtcState *s, int16_t x, int16_t y, int16_t range);

// [DR-1.0.1 #300] stub until T-5.2; `otc_items.c`, `otc_hit.c`. [DR-1.0.1 #313] Ported by T-5.2
// (coding plan CP_313).
int16_t combat_item_read(const OtcState *s, int16_t id, ITEM *item);
CHARACTER *figure_target_member(const OtcState *s, FIGURE *fig, int16_t *member, BorlandRand *rng);
int16_t ammo_fits_weapon(ITEM *weapon, ITEM *ammo);
int16_t combat_weapon_get(FIGURE *fig, CHARACTER *c, ITEM *weapon, COMBAT_ITEM **slot,
                          int16_t shoot);
void natural_attack_item(ITEM *item, CHARACTER *c, int16_t slot);
void combat_defend(const OtcState *s);
void char_condition_tick(CHARACTER *c, int16_t code);
int16_t char_condition_duration(CHARACTER *c, int16_t code);
void char_condition_add(CHARACTER *c, int16_t code, uint8_t rounds);
void combat_effect_add(OtcState *s, int16_t x, int16_t y, uint8_t kind, uint8_t rounds);
void combat_effect_remove(OtcState *s, int16_t x, int16_t y, int16_t level, uint8_t kind);
int16_t combat_effect_at(const OtcState *s, int16_t x, int16_t y, int16_t level, uint8_t kind);
int16_t str_damage_bonus(CHARACTER *c);
int16_t str_hit_bonus(CHARACTER *c);
void char_level_drain(CHARACTER *c, int16_t levels);
int16_t attack_resolve(CHARACTER *attacker, CHARACTER *target, ITEM *weapon,
                       FIGURE_POS *attacker_pos, FIGURE_POS *target_pos, ATTACK_RESULT *r,
                       int16_t target_side, int16_t slot);

// [DR-1.0.1 #300] stub until T-5.3; `otc_actions.c`. [DR-1.0.1 #314] Ported by T-5.3 (coding plan
// CP_314).
void combat_attack_member(CHARACTER *attacker, FIGURE *target, ITEM *weapon,
                          FIGURE_POS *attacker_pos, FIGURE_POS *target_pos, ATTACK_RESULT *r);
int16_t combat_attack(void);
int16_t turn_undead(void);
int16_t combat_heal(void);
void walk_render_aid(void);
void combat_view_control(int16_t mode);
int16_t item_target_mode(ITEM *item);
int16_t save_number_base(int16_t level, int16_t class_group, int16_t category);
int16_t char_save_number(CHARACTER *c, int16_t category, int16_t kind, int16_t spell_level);
int16_t item_use(void);

// [DR-1.0.1 #300] stub until T-6.1; `otc_figures.c`, `otc_lines.c`, `otc_bolts.c`. [DR-1.0.1 #316]
// Ported by T-6.1 (coding plan CP_316).
int32_t figure_spell_damage(FIGURE *fig, int16_t damage, int16_t category, int16_t kind,
                            uint16_t flags, int16_t spell_level);
void figure_hp_adjust(FIGURE *fig, int16_t amount, uint16_t flags);
void figure_condition_add(const OtcState *s, FIGURE *fig, int16_t condition, int16_t rounds);
void figure_condition_remove(const OtcState *s, FIGURE *fig, int16_t condition);
char *char_alignment_name(CHARACTER *c, char *buf);
void line_step_init(LINE_STEP *line);
int16_t line_step(LINE_STEP *line);
void line_step_unbounded(LINE_STEP *line);
int16_t projectile_anim_play(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t kind);
void lightning_segment_draw(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t view_cell);
void lightning_bounce(LINE_STEP *line, int16_t wall_x, int16_t wall_y, int16_t x, int16_t y);
int32_t lightning_bolt(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t damage);
void explosion_draw(int16_t x, int16_t y, uint8_t *image, int16_t radius, int16_t spacing);
int16_t explosion_anim_play(int16_t x, int16_t y, uint8_t *image, int16_t radius, int16_t delay);
void cone_trail_draw(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t view_cell, int16_t dx,
                     int16_t dy, int16_t step_x, int16_t step_y, uint8_t *image);
int32_t cone_of_cold(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t damage,
                     int16_t length);

// [DR-1.0.1 #300] stub until T-6.2; `otc_effects.c`, `otc_choose.c`, `otc_cast.c`. [DR-1.0.1 #317]
// Ported by T-6.2 (coding plan CP_317).
CHARACTER *spell_effect_apply(CHARACTER *caster, CHARACTER *target, FIGURE *target_fig, ITEM *item,
                              FIGURE_POS *caster_pos, FIGURE_POS *target_pos, int16_t side,
                              int16_t slot);
void item_effects_apply(CHARACTER *user, CHARACTER *target, FIGURE *target_fig, ITEM *item,
                        FIGURE_POS *user_pos, int16_t side);
int16_t combat_item_choose(FIGURE *fig, CHARACTER *c, ITEM *item, COMBAT_ITEM **slot);
int16_t combat_spell_choose(CHARACTER *caster, char *title, int16_t flags, int16_t x, int16_t y,
                            int16_t color);
void spell_read(int16_t is_mage, int16_t index, ITEM *spell);
void spiritual_hammer_strike(void);
int16_t combat_cast_spell(void);

// [DR-1.0.1 #300] stub until T-7.1; `otc_ai_move.c`. [DR-1.0.1 #319] Ported by T-7.1 (coding plan
// CP_319).
void ai_path_step(void);
int16_t char_badly_hurt(CHARACTER *c);
void ai_goal_scatter(const OtcState *s, int16_t *x, int16_t *y, int16_t door_side,
                     BorlandRand *rng);
void ai_goal_find(OtcState *s, int16_t *x, int16_t *y, int16_t mode);
int16_t ai_cloud_at(const OtcState *s, FIGURE_POS *pos);
void ai_path_build(int16_t x, int16_t y, int16_t mode);
int16_t char_has_disabling_attack(CHARACTER *c);
// The original reads the condition from its caller's frame; the port passes it (§4.9).
void ai_move_plan(uint8_t condition);
int16_t ai_target_at(const OtcState *s, int16_t x, int16_t y, CHARACTER **target, FIGURE **figure);
void ai_face_goal(void);
void ai_spell_cast(CHARACTER *c, FIGURE *target, FIGURE *fig, int16_t member);

// [DR-1.0.1 #300] stub until T-7.2; `otc_ai.c`. [DR-1.0.1 #320] Ported by T-7.2 (coding plan
// CP_320); ai_spell_count takes const CHARACTER *, as it only reads (CP_320 D-10).
void ai_action_run(void);
void ai_weapon_choose(OtcState *s);
int16_t ai_spell_count(const CHARACTER *c);
int16_t ai_is_attack_spell(int16_t index);
void ai_spell_choose(OtcState *s);
void ai_action_choose(void);
// Port-only (TA-1.0.1.10 §4.9; TA-1.0.1 §4.5's AI seam): ai_action_choose's tactic, action and
// cast, decided over the view; ai_action_choose applies the decision.
typedef struct AiActionChooseView {
    const OtcState *s;
    const CHARACTER *active;
    const FIGURE_POS *active_pos;
    const ITEM *ai_item;
} AiActionChooseView;
typedef struct AiActionChooseDecision {
    uint8_t tactic, action;
    bool cast;
} AiActionChooseDecision;
void ai_action_choose_decide(const AiActionChooseView *view, BorlandRand *rng,
                             AiActionChooseDecision *out);
void ai_turn(void);

// [DR-1.0.1 #300] stub until T-7.3; `otc_parley.c`. [DR-1.0.1 #321] Ported by T-7.3 (coding plan
// CP_321).
void parley_demand_surrender(void);
void parley_offer_quarter(void);
void parley_suggest_withdraw(void);
void parley_ask_quarter(void);
void parley_beg_mercy(void);
int16_t combat_strength_ratio(const OtcState *s);

#endif
