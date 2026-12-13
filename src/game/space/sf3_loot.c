// [DR-1.0.1 #342] game/space: the loot's frame, the ship and the helm (TA-1.0.1.11 §4.1, §4.5,
// AD-1, AD-9, AD-12, AD-13; GD-1.0.1 PD-5, PD-47, PD-54, PD-86, RL-1, RL-4, RL-22, AC-21, AC-32,
// §13; IP-1.0.1.11 T-2.1; coding plan CP_342 D-1 to D-4, F-1 to F-15): loot_enemy_ship,
// loot_take_ship and loot_helm_offer, in the original's steps and order, with the strings only they
// read; the loot's other three (T-2.2) stay space_stubs.c's. SJ_decomp src/sf3/OVL32.c 257-300 and
// 1054-1424; SF3's disassembly linear 726EB-727E2, 73A52-73DFA, 73DFB-74221; docs/game/
// sf3-outcomes.md "Loot", "Quirks". GD:PD-54: the captured ship's air of fewer than 4 days is
// stored as 4 before the refill (F-7). AD-9: crew_census leaves crew_hp[10..119] as it was (F-9).
// AD-12: our helm of 14 or more (F-4), a picture of 12 or more (F-5, the enemy's tested first), a
// NULL save_op_buffer (F-11) and a captain's name without a NUL (F-14) are FATAL_PORT before the
// read they guard. AD-13: the boxes are C3's own layers, button_panel_redraw restores the erase
// stack and draws with saving off, textwin_print marks without a record; the three push no
// save-under record. The images and the MOTHER SHIP go through C8's shared functions (F-10, F-13).
// [DR-1.0.1 #343] T-2.2 (TA-1.0.1.11 §4.5, AD-10, AD-12, AD-13; GD-1.0.1 PD-42, PD-56, PD-57,
// PD-94, PD-96; IP-1.0.1.11 T-2.2; coding plan CP_343 D-1 to D-6, F-1 to F-13): loot_weapons_pick,
// loot_cargo_pick and loot_gold_and_items move here from space_stubs.c, in the original's steps and
// order (SJ_decomp src/sf3/OVL32.c 302-1052; SF3's disassembly, linear 727E3-72EBA, 72EBB-736FE,
// 736FF-73A51). Their two lists share WEAPON STATUS's box (F-3, F-4). GD:PD-56: TAKE installs the
// slot of the list's row through a map built with the rows. GD:PD-42: the marks are never read.
// GD:PD-57: OP.CRG is rewritten after TAKE with what was not taken. GD:PD-94: the rows' pointers
// at full width and the scale's multiply 0. GD:PD-96: an empty hold's list record's colour takes
// its colour_marked, 1 (F-11). AD-12: the cargo row's local holds its 44 bytes; the unchecked
// blocks, a negative count, a name without a NUL and a panel without its last button are
// FATAL_PORT before the access. AD-13: the lists draw after button_panel_redraw and the boxes are
// C3's own layers, so none of the three pushes a save-under record (F-13).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The strings the three read (GLOBALS.tsv; SF3.bin), this file their only reader. The loot's own
// "MOTHER SHIP", "citadel" and "shp%ds%d" (43F0-4404) are not declared: the shared functions'
// identical strings serve (F-10, F-13).
SPACE_STRING(str_loot_helm_take_fmt, 37, "YOU HAVE A %s, THEY HAVE A %s, TAKE?");        /* 41BD */
SPACE_STRING(str_loot_helm_replace_fmt, 29, "REPLACE YOUR %s WITH THE %s?");             /* 41E2 */
SPACE_STRING(str_loot_take_ship_fmt, 44, "You have a %s, they have a %s, TAKE THEIRS?"); /* 4312 */
SPACE_STRING(str_log_flag_transferred, 35, " TRANSFERED FLAG TO CAPTURED SHIP.");        /* 433E */
SPACE_STRING(str_mem_ts_weapon, 10, "ts weapon");                                        /* 4361 */
SPACE_STRING(str_mem_t_weapon, 9, "t weapon");                                           /* 436B */
SPACE_STRING(str_loot_air_quickly, 41, "OUR CREW WILL USE THIS AIR VERY QUICKLY.");      /* 4374 */
SPACE_STRING(str_flag_transferred, 17, "FLAG TRANSFERED!");                              /* 439D */
SPACE_STRING(str_loot_neogi_captain, 66,
             "WHILE SEARCHING THE NEOGI VESSEL YOU DISCOVER ITS CAPTAIN HIDING!"); /* 43AE */
SPACE_STRING(str_loot_sceptre_fmt, 24, "%s, YOU FIND A SCEPTRE.");                 /* 440D */
// [DR-1.0.1 #343] T-2.2's (CP_343 D-1). The row blocks of GET CARGO take str_loot_op_crg + 3,
// "crg", as the original; "r" (4198) is space_internal.h's; the dead "NO ROOM FOR MORE ITEMS"
// (42FB) is not declared (F-12).
SPACE_STRING(str_mem_loot_wepaon, 12, "view wepaon");                   /* 41FF */
SPACE_STRING(str_loot_weapon_row_fmt, 9, "%-30.30s");                   /* 420B */
SPACE_STRING(str_loot_none, 5, "NONE");                                 /* 4214 */
SPACE_STRING(str_swget, 6, "swget");                                    /* 4219 */
SPACE_STRING(str_get_ship_weapons, 17, "GET SHIP WEAPONS");             /* 421F */
SPACE_STRING(str_no_more_weapons, 30, "SHIP CANNOT HOLD MORE WEAPONS"); /* 4230 */
SPACE_STRING(str_loot_op_crg, 7, "op.crg");                             /* 424E */
SPACE_STRING(str_mem_loot_nm, 3, "nm");                                 /* 4255 */
SPACE_STRING(str_mem_loot_slct, 5, "slct");                             /* 4258 */
SPACE_STRING(str_mem_loot_selct, 6, "selct");                           /* 425D */
SPACE_STRING(str_loot_cargo_row_sep, 5, "~66~");                        /* 4263 */
SPACE_STRING(str_loot_tons_fmt, 11, "%d.%d TONS");                      /* 4268 */
SPACE_STRING(str_loot_tenth_tons_fmt, 10, "0.%d TONS");                 /* 4273 */
SPACE_STRING(str_loot_lbs_fmt, 7, "%d LBS");                            /* 427D */
SPACE_STRING(str_get_cargo_fmt, 24, "GET CARGO - MAX %d TONS");         /* 4284 */
SPACE_STRING(str_loot_default_crg, 12, "default.crg");                  /* 429C */
SPACE_STRING(str_loot_gold_fmt, 19, "YOU FIND %ld GOLD!");              /* 42A8 */
SPACE_STRING(str_loot_no_gold, 18, "YOU FIND NO GOLD.");                /* 42BB */
SPACE_STRING(str_loot_items_itm, 10, "items.itm");                      /* 42CD */
SPACE_STRING(str_loot_default_pim, 12, "default.pim");                  /* 42D7 */
SPACE_STRING(str_loot_item_keep_fmt, 24, "YOU FIND A %s! KEEP IT?");    /* 42E3 */

// The error codes (TA-1.0.1.11 §7); the boxes' colour 20h and the air line's 0Eh; the four helms
// offered; the HIVEMOTHER's type and the citadel's kind; the story's stages and count; the
// leaving enemy's tactic and speed; EASY's speed and the reverse limit; the air's 4 days and fouled
// quality; the sprite's sizes (F-8); the sceptre, the space unit, the mission's bit, the looted
// flag, the reward; the sailors' crew_hp slots; the op area and its buffer (F-11).
enum {
    ERROR_TS_WEAPON = 0x390,
    ERROR_T_WEAPON = 0x395,
    ERROR_CITADEL = 0x46B,
    ERROR_SHP = 0x473,
    BOX_COLOR = 0x20,
    AIR_LINE_COLOR = 0x0E,
    HELM_MINOR = 3,
    HELM_MAJOR = 4,
    HELM_FURNACE = 0x0A,
    HELM_ARTIFURNACE = 0x0C,
    TYPE_HIVEMOTHER = 11,
    KIND_CITADEL = 6,
    STAGE_CITADEL = 3,
    STAGE_SCEPTRE = 4,
    STAGE_NEOGI = 6,
    STAGE_MOTHER = 7,
    STAGE_FINALE = 9,
    STORY_COUNT_MAX = 5,
    BRIEFING_NEOGI = 6,
    TACTIC_LEAVE = 4,
    LEAVE_SPEED = 5,
    EASY_SPEED = 8,
    REVERSE_MAX = 2,
    AIR_MIN = 4,
    AIR_FOULED = 1,
    SPRITE_BASE = 1500,
    SPRITE_TONS = 40,
    SPRITE_PER_TON = 33,
    SPRITE_OFFSET = 180,
    SPRITE_MIN = 1100,
    SPRITE_MAX = 3500,
    ITEM_SCEPTRE = 0x7D,
    SPACE_UNIT = 4000,
    MISSION_DONE = 0x08,
    FLAG_LOOTED = 0x01,
    XP_REWARD = 1000,
    SAILORS_FIRST = 10,
    CREW_HP_SLOTS = 120,
    OP_X1 = 0xAB,
    OP_Y1 = 4,
    OP_X2 = 0x13F,
    OP_Y2 = 0x92,
    OP_BYTES = 22000
};

_Static_assert(sizeof g_world.game.crew_hp / sizeof g_world.game.crew_hp[0] == CREW_HP_SLOTS,
               "01F2");
_Static_assert(sizeof g_world.enemy_crew_hp / sizeof g_world.enemy_crew_hp[0] ==
                   WORLD_ENEMY_CREW_HP_SLOTS,
               "GD-1.0.1 PD-69");
_Static_assert((OP_X2 - OP_X1 + 1) * (OP_Y2 - OP_Y1 + 1) <= OP_BYTES, "8B3B: 22,000 bytes");

// [DR-1.0.1 #343] T-2.2's numbers (CP_343 D-1): the error codes (TA-1.0.1.11 §7); the keyboard's
// passthrough; the box's corner, marked area, panel and title (F-3); the slider and the list with
// their ids, types and colours; SWGET's button type and EXIT and TAKE; ESC and a right release;
// the 50-byte rows and the 10 slots; the cargo row's local (30 + 4 + 9 + 1) and the weights; the
// item rolls; the captain's 16 item slots and the difficulties.
enum {
    ERROR_ROW = 0xFE,
    ERROR_NONE_ROW = 0x10A,
    ERROR_SWGET_WEAPONS = 0x120,
    ERROR_CARGO_NONE_ROW = 0x209,
    ERROR_SWGET_CARGO = 0x243,
    ERROR_ITEMS_ITM = 0x32E,
    ERROR_DEFAULT_PIM = 0x332,
    LIST_PASSTHROUGH = 7,
    BOX_X = 0xB0,
    BOX_Y = 0x17,
    MARK_X2 = 0x8C,
    MARK_Y2 = 0x78,
    PANEL_D = 2,
    PANEL_W = 0x87,
    PANEL_H = 0x74,
    PANEL_FLAGS = 0x40,
    TITLE_W = 0x84,
    TITLE_DY = 4,
    SLIDER_ID = 0x3EA,
    SLIDER_TYPE = 2,
    SLIDER_DX = 0x76,
    SLIDER_W = 0x0F,
    SLIDER_MAX = 0x52,
    SLIDER_PAGE = 10,
    SLIDER_FLAGS = 5,
    CONTROL_DY = 0x0E,
    CONTROL_H = 0x53,
    LIST_ID = 0x3E9,
    LIST_TYPE = 4,
    LIST_DX = 6,
    LIST_W = 0x6C,
    LIST_BOX = 0x27,
    LIST_COLOR = 0x1E,
    LIST_MARKED = 1,
    LIST_CURRENT = 0x14,
    LIST_CURRENT_MARKED = 4,
    LIST_BAR = 0x1E,
    LIST_FONT = 1,
    ROW_PAD = 2,
    BUTTON_TYPE = 1,
    ID_EXIT = 0x14,
    ID_TAKE = 0x15,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    DONE_EXIT = 1,
    DONE_TAKE = 2,
    ROW_BLOCK = 0x32,
    WEAPON_SLOTS = 10,
    ROW_LOCAL = 44,
    LBS_BELOW = 400,
    TENTHS = 10,
    ROLL_COUNT = 5,
    ROLL_DIFFICULTY = 3,
    ROLL_D100 = 100,
    D100_RARE = 20,
    ROLL_RARE = 60,
    RARE_FIRST = 63,
    ROLL_COMMON = 46,
    CAPTAIN_SLOTS = 16,
    DIFFICULTY_EASY = 0,
    DIFFICULTY_HARD = 2
};
_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == WEAPON_SLOTS, "3D2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == WEAPON_SLOTS,
               "D6");
_Static_assert(sizeof g_party.crew[0].item_ids / sizeof g_party.crew[0].item_ids[0] ==
                   CAPTAIN_SLOTS,
               "+62");
_Static_assert(ROW_LOCAL == 30 + 4 + 9 + 1, "TA-1.0.1.11 §4.5: the row's 44 bytes");
_Static_assert(sizeof((CARGO *)NULL)->name < ROW_LOCAL, "CARGO.name: 31 bytes");
_Static_assert(ROW_LOCAL <= ROW_BLOCK, "a row fits its block");

// The 8- and 16-bit wraps the original's registers make (CODE_GUIDELINE; as sf3_board.c's).
static int16_t loot_w16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int8_t loot_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)((int16_t)v - 0x100); }

// The 32-bit add with carry (CP_342 F-12), without a signed overflow.
static int32_t loot_add32(int32_t a, int32_t b)
{
    uint32_t u = (uint32_t)a + (uint32_t)b;
    return u < 0x80000000u ? (int32_t)u : -(int32_t)~u - 1;
}

// TA-1.0.1.11 §4.5 (CP_342 D-2, F-4; GD §13): only an enemy helm of 3, 4, 0Ah or 0Ch is offered;
// our helm of HELM_NAMES or more, an index past g_helm_names, is FATAL_PORT before the format (C8:
// AD-17 (c)). "YOU HAVE A %s, THEY HAVE A %s, TAKE?", then "REPLACE YOUR %s WITH THE %s?", each in
// g_sprintf_buf and a confirm box (20h); two yeses install theirs (ours lost) and theirs becomes 0.
// After a swap it offers our old ship's helm; space is passed and never read (F-3).
// Original: SF3 loot_helm_offer (OVL32:039B)
void loot_helm_offer(uint32_t *space)
{
    SJ_TRACE_FN();
    (void)space;
    SF3_GAME *g = &g_world.game;
    uint8_t theirs = g->enemy.helm;
    if (theirs != HELM_MINOR && theirs != HELM_MAJOR && theirs != HELM_FURNACE &&
        theirs != HELM_ARTIFURNACE) {
        return;
    }
    if (g->ship.helm >= HELM_NAMES) {
        proc_fatal(FATAL_PORT, 0, "loot_helm_offer");
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_helm_take_fmt,
             g_helm_names[g->ship.helm], g_helm_names[g->enemy.helm]);
    if (gui_confirm_box(g_sprintf_buf, BOX_COLOR) == 0) {
        return;
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_helm_replace_fmt,
             g_helm_names[g->ship.helm], g_helm_names[g->enemy.helm]);
    if (gui_confirm_box(g_sprintf_buf, BOX_COLOR) == 0) {
        return;
    }
    g->ship.helm = g->enemy.helm;
    g->enemy.helm = 0;
}

// ------------------------------------------------------------------ [DR-1.0.1 #343] the two lists

// GET SHIP WEAPONS and GET CARGO on their functions' stacks (CP_343 D-2, on WEAPON STATUS's
// model): the rows (the weapons' ten, or GET CARGO's block) and their count, GD:PD-56's slot of
// each weapon row, the marks (a weapon list's one word, or GET CARGO's block), the done word, the
// row the last pass ended on, the scale, the records and controls, SWGET, one event and one result
// kept across the passes.
typedef struct LootList {
    char *weapon_rows[WEAPON_SLOTS];
    int16_t map[WEAPON_SLOTS];
    char **rows;
    int16_t count, mark, done;
    int16_t *marks;
    int32_t last;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} LootList;

// CP_343 D-2: a block; NULL is the original's error_exit, or, for a block the original did not
// check (error 0), FATAL_PORT fn before its first write (C8:AD-17 (a)).
static void *loot_block(const char *name, uint32_t size, int16_t error, const char *fn)
{
    void *block = mem_alloc(name, size);
    if (block == NULL) {
        if (error != 0) {
            error_exit(error);
        }
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return block;
}

// CP_343 F-3 (D-2): the area (B0h, 17h)-(13Ch, 128h) marked (the original's bottom from x, kept;
// the drawbuf clips it), the zeroed panel at (B2h, 19h) 87h x 74h, flags 40h, drawn raised; SWGET
// (none: the error, which btn_load never gives) placed by (B0h, 17h) in colour 20h. The original
// also zeroed each button's word +12h, which GUI_BUTTON has no field for (CP_237 F-2); a control
// that is no button or has no record, through which the original wrote, is FATAL_PORT fn first.
static void loot_list_open(LootList *b, int16_t error, const char *fn)
{
    RECT r = {BOX_X, BOX_Y, BOX_X + MARK_X2, BOX_X + MARK_Y2};
    drawbuf_mark_dirty(&r);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = BOX_X + PANEL_D;
    panel.y = BOX_Y + PANEL_D;
    panel.w = PANEL_W;
    panel.h = PANEL_H;
    panel.flags = PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    b->buttons = btn_load(str_swget);
    if (b->buttons == NULL) {
        error_exit(error);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != BUTTON_TYPE || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        ((GUI_BUTTON *)g->data)->color = BOX_COLOR;
        g->x = loot_w16((int32_t)g->x + BOX_X);
        g->y = loot_w16((int32_t)g->y + BOX_Y);
    }
}

// CP_343 F-3, F-9 (D-2): the slider (0-52h, page 10, scaled to the count) at (126h, 25h) 0Fh x 53h
// in the face colour + 2, flags 5; GD:PD-94 (TA-1.0.1.11 AD-10): the scale's multiply 0 before
// gui_slider_scale_init. The list in the normal font at (B6h, 25h) 6Ch x 53h in 27h, its colours
// 1Eh, 1, 14h, 4, bar 1Eh, font 1, current and top 0, markable (state bit 0) for GET CARGO;
// chained list, slider, SWGET. Nothing drawn.
static void loot_list_controls(LootList *b, bool markable)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = SLIDER_PAGE;
    b->scale.multiply = 0;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
    b->slider.id = SLIDER_ID;
    b->slider.type = SLIDER_TYPE;
    b->slider.x = BOX_X + SLIDER_DX;
    b->slider.y = BOX_Y + CONTROL_DY;
    b->slider.color = (int16_t)(g_gui_color_face + 2);
    b->slider.w = SLIDER_W;
    b->slider.h = CONTROL_H;
    b->slider.flags |= SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    b->list_rec.color = LIST_COLOR;
    b->list_rec.color_marked = LIST_MARKED;
    b->list_rec.color_current = LIST_CURRENT;
    b->list_rec.color_current_marked = LIST_CURRENT_MARKED;
    b->list_rec.bar_color = LIST_BAR;
    b->list_rec.font = LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + ROW_PAD);
    b->list_rec.current = 0;
    b->list_rec.top = 0;
    b->list_rec.marks = b->marks;
    b->list_rec.items = b->rows;
    b->list_rec.count = b->count;
    b->list.id = LIST_ID;
    b->list.type = LIST_TYPE;
    b->list.x = BOX_X + LIST_DX;
    b->list.y = BOX_Y + CONTROL_DY;
    b->list.w = LIST_W;
    b->list.h = CONTROL_H;
    b->list.flags = 0;
    b->list.state = (uint16_t)(markable ? 1u : 0u);
    b->list.color = LIST_BOX;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_343 F-4 (WEAPON STATUS's status_slider): not dragged, the list follows the knob; dragged, an
// event (its result unread), the slider's handler and the list following until the drag ends, then
// the dispatcher reset with the list.
static void loot_list_slider(LootList *b)
{
    if ((b->slider.state & 1u) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & 1u) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_343 F-4 (D-2): the chain drawn, the cursor shown, the screen presented and the dispatcher
// reset with the list (OVL32.c 478-481, 811-815). Once per tick until EXIT (14h: done 1), TAKE
// (15h: done 2), ESC or a right release (those two at once, without the pass's cursor and
// present: done 0): the slider moves the list, the list's own results do nothing; after each
// dispatching pass the slider follows the list when the result was not the slider's and the
// current row changed. Returns done.
static int16_t loot_list_run(LootList *b)
{
    gui_draw_controls(&b->list);
    mouse_show();
    drawbuf_present();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
    b->done = 0;
    b->last = 0;
    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == KEY_ESC || b->ev.type == EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
                switch ((uint16_t)b->res.id) {
                case ID_EXIT:
                    b->done = DONE_EXIT;
                    break;
                case ID_TAKE:
                    b->done = DONE_TAKE;
                    break;
                case SLIDER_ID:
                    loot_list_slider(b);
                    break;
                default:
                    break;
                }
            }
            if ((uint16_t)b->res.id != SLIDER_ID && b->list_rec.current != b->last) {
                gui_slider_sync(&b->scale, &b->slider, &b->list);
            }
            b->last = b->list_rec.current;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    return b->done;
}

// CP_343 F-5.4 (D-2): the panel redrawn, then its buttons after its last one; no last button,
// which the original read through at 0000:0000, is FATAL_PORT fn before the read (C8:AD-17 (a)).
// No mouse_show (kept).
static void loot_panel_next(const char *fn)
{
    button_panel_redraw();
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    gui_redraw_buttons(g_panel_last_button->next);
}

// TA-1.0.1.11 §4.5, AD-10, AD-12, AD-13 (GD:PD-56, AC-32, §13; CP_343 D-3, F-1 to F-5, F-11, F-13).
// The keyboard to the BIOS (7); with more than 4000 of space (unsigned 32-bit: an overfull hold's
// wrapped space passes) the cursor hidden and the panel redrawn; a 50-byte "view wepaon" row
// "%-30.30s" of the name for each slot 0-9 whose weapon has an id (NULL: error_exit(FEh)),
// GD:PD-56's map holding each row's slot; none: one block (10Ah) holding "NONE", the count staying
// 0, drawn in the list's colour 1Eh (AD-13: the code fixes it). The box, "GET SHIP WEAPONS", the
// controls and the loop (F-3, F-4). Then the rows and SWGET freed, the cursor erased, the
// dispatcher reset. TAKE with a row: our first slot whose weapon id is 0 takes weapons[map[row]]
// and the enemy's slots[map[row]] (GD:PD-56; the original's [row]); space - 4000 whatever it weighs
// (GD §13), gunners + the slot's crew (16-bit), weapon_count + 1 (8-bit), spare_crew - the crew, 0
// for a crew above it (signed); none free: "SHIP CANNOT HOLD MORE WEAPONS" (20h). Then the panel
// and its next buttons (loot_panel_next). The keyboard back (0) in either case. Original: SF3
// loot_weapons_pick (OVL32:0493)
void loot_weapons_pick(uint32_t *space, ITEM *weapons)
{
    SJ_TRACE_FN();
    static const char fn[] = "loot_weapons_pick";
    (void)kbd_set_passthrough(LIST_PASSTHROUGH);
    if (*space > SPACE_UNIT) {
        mouse_hide();
        button_panel_redraw();
        LootList box;
        memset(&box, 0, sizeof box);
        LootList *b = &box;
        for (int16_t i = 0; i < WEAPON_SLOTS; i++) {
            if (weapons[i].id == 0) {
                continue;
            }
            char *row = loot_block(str_mem_loot_wepaon, ROW_BLOCK, ERROR_ROW, fn);
            snprintf(row, ROW_BLOCK, str_loot_weapon_row_fmt, weapons[i].name);
            b->weapon_rows[b->count] = row;
            b->map[b->count] = i;
            b->count++;
        }
        if (b->count == 0) {
            b->weapon_rows[0] = loot_block(str_mem_loot_wepaon, ROW_BLOCK, ERROR_NONE_ROW, fn);
            snprintf(b->weapon_rows[0], ROW_BLOCK, "%s", str_loot_none);
        }
        b->rows = b->weapon_rows;
        b->marks = &b->mark;
        loot_list_open(b, ERROR_SWGET_WEAPONS, fn);
        gui_draw_title(TITLE_W, BOX_X, BOX_Y + TITLE_DY, str_get_ship_weapons);
        loot_list_controls(b, false);
        int16_t done = loot_list_run(b);
        int16_t blocks = b->count == 0 ? 1 : b->count;
        for (int16_t i = 0; i < blocks; i++) {
            mem_free(b->weapon_rows[i], NULL);
        }
        gui_controls_free(b->buttons);
        mouse_cursor_erase();
        (void)gui_dispatch(NULL, NULL, NULL, -1);
        if (done == DONE_TAKE && b->count != 0) {
            SF3_GAME *g = &g_world.game;
            int16_t slot = b->map[b->list_rec.current];
            int16_t s = 0;
            while (s < WEAPON_SLOTS && g->weapons[s].id != 0) {
                s++;
            }
            if (s == WEAPON_SLOTS) {
                gui_message_box(str_no_more_weapons, BOX_COLOR, 0, 0);
            } else {
                *space -= SPACE_UNIT;
                g->weapons[s] = weapons[slot];
                g->ship.slots[s] = g->enemy.slots[slot];
                int16_t crew = g->ship.slots[s].crew;
                g_party.gunners = loot_w16((int32_t)g_party.gunners + crew);
                g->weapon_count = (uint8_t)(g->weapon_count + 1u);
                g_party.spare_crew =
                    g_party.spare_crew < crew ? 0 : loot_w16((int32_t)g_party.spare_crew - crew);
            }
        }
        loot_panel_next(fn);
    }
    (void)kbd_set_passthrough(0);
}

// CP_343 F-7 (AD-12; C8:AD-17 (c)): one GET CARGO row in local: the name (+1Eh; without a NUL in
// its 31 bytes, which the original's strcpy read past, FATAL_PORT before the copy) trimmed right,
// "~66~", then the weight, all unsigned: from 4000 "%d.%d TONS" of amount / 4000 and ((amount -
// tons x 4000) x 10, its low word) / 4000; from 400 "0.%d TONS" of (amount x 10, its low word) /
// 4000; below "%d LBS". The name is not cut by width. The weight's text is left in g_sprintf_buf.
// The longest row, 43 characters, fills the 44-byte local, where the original's 32 bytes spilled.
static void loot_cargo_row(char local[ROW_LOCAL], const CARGO *c)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "loot_cargo_pick");
    }
    memcpy(local, c->name, sizeof c->name);
    local[sizeof c->name] = '\0';
    (void)str_trim_right(local);
    const size_t n = sizeof g_sprintf_buf;
    uint16_t amount = c->amount;
    if (amount < SPACE_UNIT) {
        if (amount < LBS_BELOW) {
            snprintf(g_sprintf_buf, n, str_loot_lbs_fmt, (int)amount);
        } else {
            snprintf(g_sprintf_buf, n, str_loot_tenth_tons_fmt,
                     (int)((uint16_t)(amount * TENTHS) / SPACE_UNIT));
        }
    } else {
        uint16_t tons = (uint16_t)(amount / SPACE_UNIT);
        uint16_t rest = (uint16_t)((uint16_t)(amount - tons * SPACE_UNIT) * TENTHS);
        snprintf(g_sprintf_buf, n, str_loot_tons_fmt, (int)tons, (int)(rest / SPACE_UNIT));
    }
    size_t len = strlen(local);
    snprintf(local + len, ROW_LOCAL - len, "%s%s", str_loot_cargo_row_sep, g_sprintf_buf);
}

// CP_343 F-10 (GD:PD-42, PD-57, PD-81, PD-82; TA-1.0.1.11 §4.5, AD-10): TAKE. For each record in
// the file's order while space is left (the marks unread: GD:PD-42): space below its amount
// (unsigned) cuts the amount to space's low word and makes space 0, else space - the amount; then
// cargo_file_append to DEFAULT.CRG, whose GD:PD-82 refusal still costs the space. GD:PD-57: a cut
// record keeps its rest (what it had less what was taken), and the rest of the hold starts there,
// else at the first record not reached; cargo_file_save writes it over OP.CRG, the bare count word
// for none (GD:PD-81's form).
static void loot_cargo_take(uint32_t *space, CARGO *cargo, int16_t count)
{
    int16_t i = 0;
    bool cut = false;
    while (i < count && *space != 0) {
        uint16_t amount = cargo[i].amount;
        if (*space < amount) {
            cargo[i].amount = (uint16_t)*space;
            *space = 0;
            cut = true;
        } else {
            *space -= amount;
        }
        cargo_file_append(&cargo[i], str_loot_default_crg);
        if (cut) {
            cargo[i].amount = (uint16_t)(amount - cargo[i].amount);
            break;
        }
        i++;
    }
    int16_t left = (int16_t)(count - i);
    cargo_file_save(left > 0 ? &cargo[i] : NULL, str_loot_op_crg, left);
}

// TA-1.0.1.11 §4.5, AD-10, AD-12, AD-13 (GD:PD-42, PD-57, PD-76, PD-94, PD-96, AC-30, AC-31, AC-32;
// CP_343 D-4, F-3, F-4, F-6 to F-11, F-13). The keyboard to the BIOS (7), the cursor hidden, the
// panel redrawn; OP.CRG through cargo_file_load from a count of 0 (a missing file: 0; GD:PD-76); a
// negative count is FATAL_PORT before the blocks (R-1). Count 0: "nm" of one pointer, a 50-byte
// "crg" holding "NONE" (NULL: error_exit(209h)), the 2-byte "slct" marks. Above: the "selct" marks
// and the "nm" pointers at full width (GD:PD-94), a 50-byte "crg" row per record (loot_cargo_row).
// The unchecked blocks are FATAL_PORT before their first write. The box (SWGET: 243h), "GET CARGO -
// MAX %d TONS" of the low word of space / 4000 (unsigned 32-bit), the controls, markable, the
// marks' count the file's; GD:PD-96 (AD-10): for a count of 0 the list record's colour takes its
// colour_marked, 1; the loop (F-4). Then the cursor erased, the dispatcher reset; TAKE with a
// record: loot_cargo_take. SWGET, the marks, the rows, their blocks and the hold freed; the panel
// and its next buttons (loot_panel_next); the keyboard back (0).
// Original: SF3 loot_cargo_pick (OVL32:0B6B)
void loot_cargo_pick(uint32_t *space)
{
    SJ_TRACE_FN();
    static const char fn[] = "loot_cargo_pick";
    (void)kbd_set_passthrough(LIST_PASSTHROUGH);
    mouse_hide();
    button_panel_redraw();
    LootList box;
    memset(&box, 0, sizeof box);
    LootList *b = &box;
    int16_t count = 0;
    CARGO *cargo = cargo_file_load(str_loot_op_crg, &count);
    if (count < 0) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    if (count == 0) {
        b->rows = loot_block(str_mem_loot_nm, (uint32_t)sizeof(char *), 0, fn);
        b->rows[0] = loot_block(str_loot_op_crg + 3, ROW_BLOCK, ERROR_CARGO_NONE_ROW, fn);
        snprintf(b->rows[0], ROW_BLOCK, "%s", str_loot_none);
        b->marks = loot_block(str_mem_loot_slct, (uint32_t)sizeof(int16_t), 0, fn);
    } else {
        b->marks =
            loot_block(str_mem_loot_selct, (uint32_t)count * (uint32_t)sizeof(int16_t), 0, fn);
        b->rows = loot_block(str_mem_loot_nm, (uint32_t)count * (uint32_t)sizeof(char *), 0, fn);
        char local[ROW_LOCAL];
        for (int16_t i = 0; i < count; i++) {
            b->rows[i] = loot_block(str_loot_op_crg + 3, ROW_BLOCK, 0, fn);
            loot_cargo_row(local, &cargo[i]);
            snprintf(b->rows[i], ROW_BLOCK, "%s", local);
        }
    }
    loot_list_open(b, ERROR_SWGET_CARGO, fn);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_get_cargo_fmt,
             (int)loot_w16((int32_t)(*space / SPACE_UNIT)));
    gui_draw_title(TITLE_W, BOX_X, BOX_Y + TITLE_DY, g_sprintf_buf);
    b->count = count;
    loot_list_controls(b, true);
    if (count == 0) {
        // [DR-1.0.1 #343] GD:PD-96 (TA-1.0.1.11 §4.5, AD-10; CP_343 F-11, D-4.3): an empty hold's
        // "NONE" in colour 1, the record's colour_marked, where the original's 1Eh drew it in 1 or
        // 1Eh by a heap word past the marks; C3 untouched, no mark word set or read.
        b->list_rec.color = b->list_rec.color_marked;
    }
    int16_t done = loot_list_run(b);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    if (done == DONE_TAKE && count != 0) {
        loot_cargo_take(space, cargo, count);
    }
    gui_controls_free(b->buttons);
    mem_free(b->marks, NULL);
    int16_t blocks = count == 0 ? 1 : count;
    for (int16_t i = 0; i < blocks; i++) {
        mem_free(b->rows[i], NULL);
    }
    mem_free(b->rows, NULL);
    mem_free(cargo, NULL);
    loot_panel_next(fn);
    (void)kbd_set_passthrough(0);
}

// [DR-1.0.1 #343] A roll of 0 to k - 1 from a draw: r x k / 8000h, C's truncating division as
// LDIV@'s (sf3_tribute.c's). Every draw is written in the function's own body, so that a trace
// build's rand.tsv names it (TA-1.0.1.1 §4.6; GD:RL-8; CP_343 D-5).
static int16_t loot_scale(int16_t r, int32_t k) { return (int16_t)((int32_t)r * k / 0x8000); }

#define LOOT_ROLL(k) loot_scale(brand_rand(&g_rand), (k))

// TA-1.0.1.11 §4.5 (GD:RL-1, RL-8, §13; CP_343 D-5, F-12), in the original's order. The enemy's
// gold not 0 (32-bit): "YOU FIND %ld GOLD!" in g_sprintf_buf and its box (20h), the captain's gold
// + it (32-bit with carry), the enemy's 0; else "YOU FIND NO GOLD.". ITEMS.ITM opened "r" (NULL:
// error_exit(32Eh), unreachable behind C2's FATAL_FILE), DEFAULT.PIM "r" (332h). The count 1 +
// r x 5 / 8000h, EASY + r x 3 / 8000h, HARD - it; only a negative count becomes 1 (HARD can give
// none). Each item: d100 below 20 (signed) gives id 63 + r x 60 / 8000h, else 1 + r x 46 / 8000h;
// item_read into the one item kept across the items (zeroed once: C8:AD-17 (d)); a generic_name
// without a NUL is FATAL_PORT before "YOU FIND A %s! KEEP IT?" and its confirm box (20h). Yes: the
// captain's first item slot of id 0 (the search never leaves the captain, and with none free the
// item is lost without a message: GD §13) takes the item's id; ITEMS.ITM's 88h bytes at that id x
// 88h (16-bit), zeroed when short, are written raw to DEFAULT.PIM's record of that slot (the file's
// fired counters, not item_read's). Both files closed.
// Original: SF3 loot_gold_and_items (OVL32:13AF)
void loot_gold_and_items(void)
{
    SJ_TRACE_FN();
    CHARACTER *captain = &g_party.crew[0];
    int32_t *enemy_gold = &g_world.enemy_crew.enemy_gold;
    if (*enemy_gold == 0) {
        gui_message_box(str_loot_no_gold, BOX_COLOR, 0, 0);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_gold_fmt, (long)*enemy_gold);
        gui_message_box(g_sprintf_buf, BOX_COLOR, 0, 0);
        captain->gold = loot_add32(captain->gold, *enemy_gold);
        *enemy_gold = 0;
    }
    FILEOBJ *items = file_open(str_loot_items_itm, str_board_result_mode_r);
    if (items == NULL) {
        error_exit(ERROR_ITEMS_ITM);
    }
    FILEOBJ *pim = file_open(str_loot_default_pim, str_board_result_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_DEFAULT_PIM);
    }
    int16_t n = loot_w16((int32_t)LOOT_ROLL(ROLL_COUNT) + 1);
    if (g_prefs.difficulty == DIFFICULTY_EASY) {
        n = loot_w16((int32_t)n + LOOT_ROLL(ROLL_DIFFICULTY));
    } else if (g_prefs.difficulty == DIFFICULTY_HARD) {
        n = loot_w16((int32_t)n - LOOT_ROLL(ROLL_DIFFICULTY));
    }
    if (n < 0) {
        n = 1;
    }
    ITEM item;
    memset(&item, 0, sizeof item);
    uint8_t raw[ITEM_SIZE];
    for (int16_t k = 0; k < n; k++) {
        int16_t id = 0;
        if (LOOT_ROLL(ROLL_D100) < D100_RARE) {
            id = loot_w16((int32_t)LOOT_ROLL(ROLL_RARE) + RARE_FIRST);
        } else {
            id = loot_w16((int32_t)LOOT_ROLL(ROLL_COMMON) + 1);
        }
        item_read(id, &item);
        if (memchr(item.generic_name, '\0', sizeof item.generic_name) == NULL) {
            proc_fatal(FATAL_PORT, 0, "loot_gold_and_items");
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_item_keep_fmt, item.generic_name);
        if (gui_confirm_box(g_sprintf_buf, BOX_COLOR) == 0) {
            continue;
        }
        int16_t s = 0;
        while (s < CAPTAIN_SLOTS && captain->item_ids[s] != 0) {
            s++;
        }
        if (s == CAPTAIN_SLOTS) {
            continue;
        }
        captain->item_ids[s] = item.id;
        uint16_t at = (uint16_t)((uint16_t)captain->item_ids[s] * ITEM_SIZE);
        int32_t pos = file_seek(items, (int32_t)at, 0);
        uint16_t got = file_read(items, raw, ITEM_SIZE);
        if (((uint32_t)pos >> 16) != 0 || got != ITEM_SIZE) {
            memset(raw, 0, sizeof raw);
        }
        world_item_read(raw, &item);
        (void)file_seek(pim, (int32_t)s * ITEM_SIZE, 0);
        (void)file_write(pim, raw, ITEM_SIZE);
    }
    file_close(pim);
    file_close(items);
}

// The sprite's size by the abandoned ship's tonnage (CP_342 F-8; as encounter_generate): 1500;
// at 40 tons or fewer (signed) 1500 less 33 a ton under 40, at least 1100; above, 33 a ton + 180,
// at most 3500. 16-bit products and signed tests: a tonnage of 988 or more wraps negative, kept.
static int16_t loot_sprite_size(int16_t tonnage)
{
    int16_t size = SPRITE_BASE;
    if (tonnage < SPRITE_TONS + 1) {
        if (tonnage < SPRITE_TONS) {
            size = loot_w16((int32_t)(SPRITE_TONS - tonnage) * -SPRITE_PER_TON + SPRITE_BASE);
        }
        if (size < SPRITE_MIN) {
            size = SPRITE_MIN;
        }
    } else {
        size = loot_w16((int32_t)tonnage * SPRITE_PER_TON + SPRITE_OFFSET);
        if (size > SPRITE_MAX) {
            size = SPRITE_MAX;
        }
    }
    return size;
}

// TA-1.0.1.11 §4.5, AD-9, AD-12 (GD:PD-5, PD-47, PD-54, PD-86; CP_342 D-3, F-5 to F-9), in the
// original's order. A picture of 12 or more, the enemy's tested first, is FATAL_PORT before the
// format; "You have a %s, they have a %s, TAKE THEIRS?" (g_ship_class_names) and a confirm box
// (20h); no returns. Yes: the log line; "ts weapon" (NULL: error_exit(390h)) and "t weapon"
// (395h), the port's sizes of the blocks the original asked 550h and 8Ch for; our SHIP, weapons,
// slots and count saved, ours take the enemy's, the enemy's the saved ones (the slots copied again
// with each record, as the original's); enemy_ship_type the old ship's type; ship.weapons,
// ship.party and enemy.weapons keep their bytes, ship.crew the old crew, each weapons_items its
// side's items. An air below 4 (signed) is stored as 4 (GD:PD-54), refilled fouled from good
// (air_replenish, quality 1), and "OUR CREW WILL USE THIS AIR VERY QUICKLY." (0Eh) for every
// quality. The old ship's sprite size; the blocks freed; the census with crew_hp[10..119] put back
// (AD-9); ship_speed_update (penalty 0, g_rand; EASY at least 8), ship_crew_update (penalty 0;
// EASY maneuver 0), reverse_speed_max the speed up to 2 (signed); "FLAG TRANSFERED!".
// Original: SF3 loot_take_ship (OVL32:1702)
void loot_take_ship(void)
{
    SJ_TRACE_FN();
    SF3_GAME *g = &g_world.game;
    if (g->enemy.picture >= SHIP_CLASSES || g->ship.picture >= SHIP_CLASSES) {
        proc_fatal(FATAL_PORT, 0, "loot_take_ship");
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_take_ship_fmt,
             g_ship_class_names[g->ship.picture], g_ship_class_names[g->enemy.picture]);
    if (gui_confirm_box(g_sprintf_buf, BOX_COLOR) == 0) {
        return;
    }
    caplog_append((char *)str_log_flag_transferred);
    ITEM *weapons = mem_alloc(str_mem_ts_weapon, (uint32_t)sizeof g->weapons);
    if (weapons == NULL) {
        error_exit(ERROR_TS_WEAPON);
    }
    SHIP_SLOT *slots = mem_alloc(str_mem_t_weapon, (uint32_t)sizeof g->ship.slots);
    if (slots == NULL) {
        error_exit(ERROR_T_WEAPON);
    }
    SHIP old = g->ship;
    memcpy(weapons, g->weapons, sizeof g->weapons);
    memcpy(slots, g->ship.slots, sizeof g->ship.slots);
    uint8_t old_count = g->weapon_count;
    uint32_t ship_weapons = g->ship.weapons;
    uint32_t ship_party = g->ship.party;
    uint32_t enemy_weapons = g->enemy.weapons;

    g->ship = g->enemy;
    memcpy(g->weapons, g->enemy_weapons, sizeof g->weapons);
    memcpy(g->ship.slots, g->enemy.slots, sizeof g->ship.slots);
    g->weapon_count = g->enemy_weapon_count;
    g->ship.weapons = ship_weapons;
    g->enemy = old;
    memcpy(g->enemy_weapons, weapons, sizeof g->enemy_weapons);
    memcpy(g->enemy.slots, slots, sizeof g->enemy.slots);
    g->enemy_weapon_count = old_count;
    g_world.dgroup.enemy_ship_type = g->enemy.type;
    g->enemy.weapons = enemy_weapons;
    g->ship.crew = old.crew;
    g->ship.party = ship_party;
    g->ship.weapons_items = g->weapons;
    g->enemy.weapons_items = g->enemy_weapons;

    if (g->ship.air < AIR_MIN) {
        g->ship.air = AIR_MIN;
        if (g->ship.air_quality == 0) {
            air_replenish(&g_world, &g_party);
            g->ship.air_quality = AIR_FOULED;
        }
        textwin_print((char *)str_loot_air_quickly, AIR_LINE_COLOR);
    }
    g_world.dgroup.enemy_obj.size = loot_sprite_size(g->enemy.tonnage);
    mem_free(weapons, NULL);
    mem_free(slots, NULL);

    int16_t sailors[CREW_HP_SLOTS - SAILORS_FIRST];
    memcpy(sailors, g->crew_hp + SAILORS_FIRST, sizeof sailors);
    crew_census(&g_world, &g_party);
    memcpy(g->crew_hp + SAILORS_FIRST, sailors, sizeof sailors);

    ship_speed_update(&g_party, &g->ship, 0, &g_rand);
    if (g_prefs.difficulty == 0 && loot_s8(g->ship.speed) < EASY_SPEED) {
        g->ship.speed = EASY_SPEED;
    }
    ship_crew_update(&g_world, &g_party, &g->ship, 0);
    if (g_prefs.difficulty == 0) {
        g->ship.maneuver = 0;
    }
    int16_t speed = loot_s8(g->ship.speed);
    g_world.dgroup.reverse_speed_max = (int16_t)(speed < REVERSE_MAX + 1 ? speed : REVERSE_MAX);
    gui_message_box(str_flag_transferred, BOX_COLOR, 0, 0);
}

// Story stage 6's branch (CP_342 D-4, F-1, F-13, F-15; GD:AC-21): the panel redrawn, the NEOGI box
// and briefing 6; stage 7, tactic 4, the enemy's speed 5, intent, argument and count 0, trigger 1;
// the MOTHER SHIP (parley_mother_ship, the parley's same write).
static void loot_neogi_captain(void)
{
    WorldDgroup *d = &g_world.dgroup;
    button_panel_redraw();
    gui_message_box(str_loot_neogi_captain, BOX_COLOR, 0, 0);
    briefing_show(BRIEFING_NEOGI);
    d->story_stage = (int16_t)(d->story_stage + 1);
    g_world.game.enemy_tactic = TACTIC_LEAVE;
    d->enemy_obj.speed = LEAVE_SPEED;
    g_world.game.enemy_intent = 0;
    d->story_arg = 0;
    d->story_trigger = 1;
    d->story_count = 0;
    parley_mother_ship();
}

// The loot proper (CP_342 D-4, F-3, F-12): a mission encounter's reward (mission bit 3, prestige
// + 1 in 8 bits, xp + 1000 in 32, mission_encounter 0); the enemy table cleared whole (C5§4.2:
// the original's 78h words); space the free space x 4000 (signed, before any swap); not a
// HIVEMOTHER: loot_take_ship, then with space left the helm and the weapons; then with space left
// the cargo, and the gold and items.
static void loot_ship(void)
{
    SF3_GAME *g = &g_world.game;
    if (g->mission_encounter != 0) {
        g->mission.state = (uint8_t)(g->mission.state | MISSION_DONE);
        CHARACTER *captain = &g_party.crew[0];
        captain->prestige = loot_s8((uint8_t)((uint8_t)captain->prestige + 1u));
        captain->xp = loot_add32(captain->xp, XP_REWARD);
        g->mission_encounter = 0;
    }
    for (int k = 0; k < WORLD_ENEMY_CREW_HP_SLOTS; k++) {
        g_world.enemy_crew_hp[k] = 0;
    }
    uint32_t space = (uint32_t)((int32_t)ship_cargo_space_free(&g_world) * SPACE_UNIT);
    if (g->enemy.type != TYPE_HIVEMOTHER) {
        loot_take_ship();
        if (space != 0) {
            loot_helm_offer(&space);
        }
        if (space != 0) {
            loot_weapons_pick(&space, g->enemy_weapons);
        }
    }
    if (space != 0) {
        loot_cargo_pick(&space);
    }
    loot_gold_and_items();
}

// The sceptre (CP_342 F-14): a captain's name without a NUL, which the format would read past, is
// FATAL_PORT before it (C8:AD-17 (c)); "%s, YOU FIND A SCEPTRE." in g_sprintf_buf, then its box.
static void loot_sceptre_box(void)
{
    const char *name = g_party.crew[0].name;
    if (memchr(name, '\0', sizeof g_party.crew[0].name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "loot_enemy_ship");
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_loot_sceptre_fmt, name);
    gui_message_box(g_sprintf_buf, BOX_COLOR, 0, 0);
}

// TA-1.0.1.11 §4.5, AD-12, AD-13 (GD:AC-21, §13; CP_342 D-4, F-1 to F-3, F-10 to F-15), in the
// original's order. Not docking, the enemy's images freed (dialog_free_enemy_images). The op area
// (ABh, 4)-(13Fh, 92h) saved into a layer over save_op_buffer of size 22000 (C3§4.2); a NULL buffer
// is FATAL_PORT first. Story stage 6: the NEOGI captain (loot_neogi_captain); else, not the
// citadel (kind 6), the loot (loot_ship). Then flags bit 0, intent, ram_order and both objects'
// speeds 0 (the branch's speed 5 too: F-1); with combat_state 1 and not docking the images
// reloaded through g_sprintf_buf (dialog_reload_enemy_images: 46Bh, 473h); the area restored,
// marked and presented. Story stage 7: trigger 1, and a count above 5 (signed) gives stage 9,
// argument and count 0, trigger 1. Story stage 3 with the citadel: argument 0, trigger 1, stage 4,
// captain_add_item(7Dh) and "%s, YOU FIND A SCEPTRE.". Original: SF3 loot_enemy_ship (OVL32:1AAB)
void loot_enemy_ship(void)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    if (d->docking == 0) {
        dialog_free_enemy_images();
    }
    if (g_sf3.save_op_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "loot_enemy_ship");
    }
    GFX_LAYER layer;
    memset(&layer, 0, sizeof layer);
    layer.pixels = g_sf3.save_op_buffer;
    layer.size = OP_BYTES;
    gfx_layer_save(OP_X1, OP_Y1, OP_X2, OP_Y2, &layer);
    if (d->story_stage == STAGE_NEOGI) {
        loot_neogi_captain();
    } else if (d->enemy_obj.kind != KIND_CITADEL) {
        loot_ship();
    }
    g->flags = (uint8_t)(g->flags | FLAG_LOOTED);
    g->enemy_intent = 0;
    g->ram_order = 0;
    d->ship_obj.speed = 0;
    d->enemy_obj.speed = 0;
    if (d->combat_state == 1 && d->docking == 0) {
        dialog_reload_enemy_images(g_sprintf_buf, sizeof g_sprintf_buf, ERROR_CITADEL, ERROR_SHP);
    }
    gfx_layer_restore(&layer);
    RECT area = {OP_X1, OP_Y1, OP_X2, OP_Y2};
    drawbuf_mark_dirty(&area);
    drawbuf_present();
    if (d->story_stage == STAGE_MOTHER) {
        d->story_trigger = 1;
        if (d->story_count > STORY_COUNT_MAX) {
            d->story_stage = STAGE_FINALE;
            d->story_arg = 0;
            d->story_trigger = 1;
            d->story_count = 0;
        }
    }
    if (d->story_stage == STAGE_CITADEL && d->enemy_obj.kind == KIND_CITADEL) {
        d->story_arg = 0;
        d->story_trigger = 1;
        d->story_stage = STAGE_SCEPTRE;
        captain_add_item(ITEM_SCEPTRE);
        loot_sceptre_box();
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
