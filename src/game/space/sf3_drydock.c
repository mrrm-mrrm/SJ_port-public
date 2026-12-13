// [DR-1.0.1 #276] game/space: OVL30, the shipyard (TA-1.0.1.9 §2, §4.1, §4.6, §12 seam 3, AD-1,
// AD-5, AD-10, AD-12, AD-16; GD-1.0.1 RL-1, RL-5, PD-38, PD-86, §13; IP-1.0.1.9 T-4.5; coding plan
// CP_276 D-1 to D-9, D-14): drydock_action, drydock_repair_weapons, drydock_modify_hull and
// drydock_hull_material_select, with the strings only they read. None is a rule function (seam 3):
// they read g_world, g_party and g_sf3, draw and show boxes. GD:PD-38: the weapons list's result
// with a value is priced at the marked rows' total; GD:PD-86: the weapons' repair with no row to
// list takes the path for a count of 0. SJ_decomp src/sf3/OVL30.c and SF3's disassembly (linear
// 70000-7143F; the jump tables at OVL30:0A71, OVL30:1148 and OVL30:1440);
// docs/game/sf3-ports.md "The shipyard (dry1-dry4, OVL30)", "Quirks"; docs/formats/SHI.md "Quirks";
// docs/platform/gui.md "Lists: the handler", "Quirks".
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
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

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL30's strings under their original names with their DGROUP offsets (SF3.bin; CP_276 C-4): this
// file is their only reader. 009C's materials are space_internal.h's (CP_276 D-2).
SPACE_STRING(str_no_weapons_damaged, 24, "NO SHIP WEAPONS DAMAGED");                     /* 3C3A */
SPACE_STRING(str_slt_wp_str, 11, "SLT WP STR");                                          /* 3C52 */
SPACE_STRING(str_dry_fmt_s, 3, "%s");                                                    /* 3C5D */
SPACE_STRING(str_dry_select_weapons, 15, "Select Weapons");                              /* 3C60 */
SPACE_STRING(str_dry_cancel, 8, "^CANCEL");                                              /* 3C6F */
SPACE_STRING(str_dry_ok, 4, "^OK");                                                      /* 3C77 */
SPACE_STRING(str_dry_guiup_msh, 11, "~guiup.msh");                                       /* 3C7B */
SPACE_STRING(str_dry_guidown_msh, 13, "~guidown.msh");                                   /* 3C86 */
SPACE_STRING(str_dry_all, 5, "^ALL");                                                    /* 3C93 */
SPACE_STRING(str_dry_cost, 6, "COST:");                                                  /* 3C98 */
SPACE_STRING(str_cannot_afford_repairs_fmt, 37, "%s, YOU CANNOT AFFORD THESE REPAIRS."); /* 3C9E */
SPACE_STRING(str_dry_ld_fmt, 4, "%ld");                                                  /* 3CC3 */
SPACE_STRING(str_repair_weapons_fmt, 24, "REPAIR WEAPONS? (%ldGP)");                     /* 3CC7 */
SPACE_STRING(str_shipmat, 8, "shipmat");                                                 /* 3CDF */
SPACE_STRING(str_rebuilt_with_fmt, 30, "YOUR SHIP IS REBUILT WITH %s.");                 /* 3CE7 */
SPACE_STRING(str_shipmod, 8, "shipmod");                                                 /* 3D05 */
SPACE_STRING(str_already_thickened, 30, "SHIPS HULL ALREADY THICKENED.");                /* 3D0D */
SPACE_STRING(str_thicken_fmt, 22, "THICKEN HULL? (%ldGP)");                              /* 3D2B */
SPACE_STRING(str_too_small, 38, "SHIP TOO SMALL TO INCREASE THICKNESS.");                /* 3D41 */
SPACE_STRING(str_cargo_not_fit, 39, "CARGO WOULD NOT FIT IF HULL THICKENED.");           /* 3D67 */
SPACE_STRING(str_already_plated, 27, "SHIPS HULL ALREADY PLATED.");                      /* 3D8E */
SPACE_STRING(str_plate_fmt, 20, "PLATE HULL? (%ldGP)");                                  /* 3DA9 */
SPACE_STRING(str_rebuild_fmt, 22, "REBUILD HULL? (%ldGP)");                              /* 3DBD */
SPACE_STRING(str_already_netting, 27, "NETTING ALREADY INSTALLED.");                     /* 3DD3 */
SPACE_STRING(str_netting_fmt, 21, "ADD NETTING? (%ldGP)");                               /* 3DEE */
SPACE_STRING(str_already_rigging, 33, "EXTRA RIGGING ALREADY INSTALLED.");               /* 3E03 */
SPACE_STRING(str_rigging_fmt, 27, "ADD EXTRA RIGGING? (%ldGP)");                         /* 3E24 */
SPACE_STRING(str_already_stripped, 29, "SHIPS HULL ALREADY STRIPPED.");                  /* 3E3F */
SPACE_STRING(str_strip_fmt, 20, "STRIP HULL? (%ldGP)");                                  /* 3E5C */
SPACE_STRING(str_cant_afford_that, 23, "YOU CAN'T AFFORD THAT.");                        /* 3E70 */
SPACE_STRING(str_modification_done, 24, "SHIP MODIFICATION DONE.");                      /* 3E87 */
SPACE_STRING(str_dry_not_damaged, 21, "SHIP IS NOT DAMAGED.");                           /* 3E9F */
SPACE_STRING(str_cannot_afford_hull_fmt, 43,
             "%s, YOU CANNOT AFFORD TO REPAIR YOUR SHIP.");                         /* 3EB4 */
SPACE_STRING(str_hull_points_fmt, 42, "%s, ENTER HULL POINTS TO REPAIR. (MAX %d)"); /* 3EDF */
SPACE_STRING(str_dry, 4, "dry");                                                    /* 3F09 */
SPACE_STRING(str_cannot_afford_name_fmt, 47,
             "%s, YOU CANNOT AFFORD TO CHANGE YOUR SHIP NAME");         /* 3F0D */
SPACE_STRING(str_change_name_prompt, 27, "CHANGE SHIPS NAME? (100GP)"); /* 3F3C */
SPACE_STRING(str_enter_new_name, 20, "ENTER NEW SHIP NAME");            /* 3F57 */

// The constants (CP_276 F-1 to F-10): the actions; the boxes' colour, the input boxes' lengths and
// text; the hull repair's rates; the name's price; the weapons' dialog: the pass-through, the row
// block, the slots, the box, its fill, frame, mark and title, the controls' ids, places, sizes,
// hotkeys and colours, the slider's range and page, COST's label, box and value, the price's
// divisor; the modifications' ids, rates, bits and limits; the materials' ids; the error codes;
// the events and keys the loops read.
enum {
    ACTION_HULL = 1,
    ACTION_WEAPONS = 2,
    ACTION_MODIFY = 3,
    ACTION_SELL = 4,
    ACTION_BUY = 5,
    ACTION_NAME = 11,
    DRY_COLOR = 0x20,
    DRY_TEXT = 32,
    HULL_LEN = 4,
    NAME_LEN = 0x1E,
    RATE_LOW = 1000,
    RATE_HIGH = 2000,
    NAME_PRICE = 100,
    CAPTAIN = 0,
    RW_PASSTHROUGH = 7,
    RW_BLOCK = 0x23,
    RW_SLOTS = 10,
    RW_X = 0xB5,
    RW_Y = 0x20,
    RW_W = 0x84,
    RW_H = 0x6B,
    RW_MARK = 2,
    RW_FILL = 0x27,
    RW_FRAME_TOP_RIGHT = 0x3E,
    RW_FRAME_BOTTOM_LEFT = 0x24,
    RW_TITLE_W = 0x82,
    RW_TITLE_X = 0xB4,
    RW_TITLE_Y = 0x23,
    RW_ID_CANCEL = 0x14,
    RW_ID_OK = 0x15,
    RW_ID_UP = 0x16,
    RW_ID_DOWN = 0x17,
    RW_ID_ALL = 0x18,
    RW_ID_LIST = 0x3E9,
    RW_ID_SLIDER = 0x3EA,
    RW_GROUP = 0x3EB,
    RW_BUTTON_Y = 0x77,
    RW_BUTTON_W = 0x1E,
    RW_BUTTON_H = 0x0F,
    RW_CANCEL_X = 0xB9,
    RW_OK_X = 0xFF,
    RW_ALL_X = 0xDC,
    RW_ARROW_X = 0x124,
    RW_UP_Y = 0x76,
    RW_DOWN_Y = 0x81,
    RW_ARROW_W = 0x0F,
    RW_ARROW_H = 7,
    RW_HOTKEY_CANCEL = 'C',
    RW_HOTKEY_OK = 'O',
    RW_HOTKEY_UP = 'U',
    RW_HOTKEY_DOWN = 'D',
    RW_HOTKEY_ALL = 'A',
    RW_CONTROL_Y = 0x2A,
    RW_CONTROL_H = 0x3E,
    RW_LIST_X = 0xB9,
    RW_LIST_W = 0x64,
    RW_SLIDER_X = 0x124,
    RW_SLIDER_W = 0x0F,
    RW_SLIDER_MAX = 0x3D,
    RW_SLIDER_PAGE = 5,
    RW_SLIDER_FACE = 2,
    RW_SLIDER_FLAGS = 5,
    RW_TYPE_SLIDER = 2,
    RW_TYPE_LIST = 4,
    RW_LIST_COLOR = 0x1E,
    RW_LIST_MARKED = 1,
    RW_LIST_CURRENT = 0x14,
    RW_LIST_CURRENT_MARKED = 4,
    RW_LIST_BAR = 0x1E,
    RW_LIST_FONT = 1,
    RW_ROW_PAD = 2,
    RW_COST_LABEL_Y = 0x70,
    RW_COST_LABEL = 0x0F,
    RW_COST_X1 = 0xD3,
    RW_COST_Y1 = 0x6D,
    RW_COST_X2 = 0x12D,
    RW_COST_Y2 = 0x74,
    RW_COST_VALUE_X = 0xD7,
    RW_COST_VALUE = 0x0B,
    RW_PRICE_DIV = 4,
    MOD_THICKEN = 0x14,
    MOD_PLATE = 0x15,
    MOD_REBUILD = 0x16,
    MOD_NETTING = 0x17,
    MOD_RIGGING = 0x18,
    MOD_STRIP = 0x19,
    MOD_EXIT = 0x1A,
    MOD_THICKEN_RATE = 100,
    MOD_PLATE_RATE = 300,
    MOD_REBUILD_RATE = 5000,
    MOD_NETTING_RATE = 3,
    MOD_RIGGING_RATE = 100,
    MOD_STRIP_RATE = 100,
    MOD_RIGGING_BIT = 0x01,
    MOD_PLATE_BIT = 0x02,
    MOD_THICKEN_BIT = 0x04,
    MOD_NETTING_BIT = 0x08,
    MOD_STRIP_BIT = 0x10,
    MOD_REBUILD_BIT = 0x20,
    MOD_THICK_MIN = 5,
    MOD_THICK_DIV = 5,
    MOD_MANEUVER_MAX = 5,
    MOD_STRIP_GUNNERY = 2,
    MAT_FIRST = 0x14,
    MAT_LAST = 0x18,
    MAT_EXIT = 0x19,
    MAT_BASE = 0x13,
    ERR_SHIPMOD = 0x1B8,
    ERR_SHIPMAT = 0x16A,
    KEY_ESC = 0x1B,
    KEY_UP = -0x48,
    KEY_DOWN = -0x50,
    EV_RIGHT_RELEASE = 4
};
_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == RW_SLOTS, "3D2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == RW_SLOTS,
               "D6");
_Static_assert(sizeof g_world.game.ship.name < DRY_TEXT, "the name's local");
_Static_assert(MAT_LAST - MAT_BASE < HULL_MATERIALS, "009C");

// A button's redraw-on-select bit cleared (flags & FFF7h); OK drawn as the default (state bit 1);
// the list markable (state bit 0); the slider's drag bit (state bit 0).
#define RW_BUTTON_FLAGS_KEEP 0xFFF7u
#define RW_OK_STATE 0x0002u
#define RW_LIST_MARKABLE 0x0001u
#define RW_SLIDER_DRAGGING 0x0001u

// A word and a long as the original's signed values, without an implementation-defined
// conversion; a + b, a - b and a * b in 32 bits, as add/adc, sub/sbb and LXMUL@ wrap; a / b as
// Borland's LDIV@, truncating (sf3_town.c's, CP_276 D-1). No caller divides by 0.
static int16_t dry_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }
static int32_t dry_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }
static int32_t dry_add(int32_t a, int32_t b) { return dry_s32((uint32_t)a + (uint32_t)b); }
static int32_t dry_sub(int32_t a, int32_t b) { return dry_s32((uint32_t)a - (uint32_t)b); }
static int32_t dry_mul(int32_t a, int32_t b) { return dry_s32((uint32_t)a * (uint32_t)b); }
static int32_t dry_ldiv(int32_t a, int32_t b)
{
    return dry_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

// The captain's name copied NUL-ended (CP_276 F-11 (c); CP_270 F-15).
enum { NAME_SIZE = sizeof g_party.crew[0].name };

static void dry_name(char out[NAME_SIZE + 1])
{
    memcpy(out, g_party.crew[CAPTAIN].name, NAME_SIZE);
    out[NAME_SIZE] = '\0';
}

// g_sprintf_buf formatted with the captain's name and shown in 20h.
static void dry_box_name(const char *fmt)
{
    char name[NAME_SIZE + 1];
    dry_name(name);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, name);
    gui_message_box(g_sprintf_buf, DRY_COLOR, 0, 0);
}

// ------------------------------------------------------------------------------ drydock_action

// CP_276 F-2: the rate of a point, 2000 while half of hull_max (sar: rounding down) is below the
// damage (signed), else 1000.
static int32_t dry_rate(const SHIP *ship, int16_t damage)
{
    int32_t max = ship->hull_max;
    int32_t half = (max - (int32_t)((uint16_t)max & 1u)) / 2;
    return half < damage ? RATE_HIGH : RATE_LOW;
}

// CP_276 F-2 (D-3; TA:§4.1, AD-5): REPAIR HULL. The damage hull_max - hull in 16 bits; 0 "SHIP IS
// NOT DAMAGED."; the rate (D-3), the points the gold buys (LDIV@), none the refusal; the box
// prefilled with the smaller (signed 32) of the damage and those points, its prompt's %d that
// long's low word; ESC on the untouched box returns number (GD:RL-5). The amount the low word of
// the text's long; 0 or less nothing; above the points "YOU CAN'T AFFORD THAT."; only then capped
// at the damage; the rate again from the same damage (GD §13: chosen once), the gold less amount x
// rate (wrapping) and the hull plus the amount (16-bit).
static void dry_hull_repair(int16_t number)
{
    SHIP *ship = &g_world.game.ship;
    CHARACTER *capt = &g_party.crew[CAPTAIN];
    int16_t damage = dry_s16((uint16_t)((uint16_t)ship->hull_max - (uint16_t)ship->hull));
    if (damage == 0) {
        gui_message_box(str_dry_not_damaged, DRY_COLOR, 0, 0);
        return;
    }
    int32_t afford = dry_ldiv(capt->gold, dry_rate(ship, damage));
    if (afford == 0) {
        dry_box_name(str_cannot_afford_hull_fmt);
        return;
    }
    int32_t pre = damage <= afford ? damage : afford;
    char name[NAME_SIZE + 1];
    dry_name(name);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_hull_points_fmt, name,
             (int)dry_s16((uint16_t)(uint32_t)pre));
    char text[DRY_TEXT];
    snprintf(text, sizeof text, str_dry_ld_fmt, (long)pre);
    if (gui_input_box(text, DRY_COLOR, g_sprintf_buf, HULL_LEN, number) == 0) {
        return;
    }
    int32_t amount = dry_s16((uint16_t)(uint32_t)atol(text));
    if (amount <= 0) {
        return;
    }
    if (amount > afford) {
        gui_message_box(str_cant_afford_that, DRY_COLOR, 0, 0);
        return;
    }
    if (damage < amount) {
        amount = damage;
    }
    capt->gold = dry_sub(capt->gold, dry_mul(amount, dry_rate(ship, damage)));
    ship->hull = dry_s16((uint16_t)((uint16_t)ship->hull + (uint16_t)amount));
}

// CP_276 F-3 (D-3; TA:§4.1, AD-5): CHANGE SHIPS NAME. Gold below 100 (signed 32) the refusal; NO
// nothing; the name copied into the 32-byte local, the box (length 30; ESC on the untouched box
// returns number, GD:RL-5: it pays and upper-cases the old name); CANCEL nothing; else 100 paid,
// the text upper-cased (Borland's strupr) and copied with its NUL over the name, the name's bytes
// after it kept. F-11 (c): a name without a NUL in its 31 bytes, which the original's strcpy read
// and wrote past the local, is FATAL_PORT before the copy; the shipped game forms none.
static void dry_rename(int16_t number)
{
    CHARACTER *capt = &g_party.crew[CAPTAIN];
    if (capt->gold < NAME_PRICE) {
        dry_box_name(str_cannot_afford_name_fmt);
        return;
    }
    if (gui_confirm_box(str_change_name_prompt, DRY_COLOR) == 0) {
        return;
    }
    SHIP *ship = &g_world.game.ship;
    const char *nul = memchr(ship->name, '\0', sizeof ship->name);
    if (nul == NULL) {
        proc_fatal(FATAL_PORT, 0, "drydock_action");
    }
    char text[DRY_TEXT];
    memcpy(text, ship->name, (size_t)(nul - ship->name) + 1u);
    if (gui_input_box(text, DRY_COLOR, str_enter_new_name, NAME_LEN, number) == 0) {
        return;
    }
    capt->gold = dry_sub(capt->gold, NAME_PRICE);
    (void)brand_strupr(text);
    // At most 30 characters: the box's length, over the old name's at most 30.
    memcpy(ship->name, text, strlen(text) + 1u);
}

// TA-1.0.1.9 §4.1, §4.6 (CP_276 D-3; F-1 to F-3, F-11, F-12): the shipyard's button by the
// original's jump table (actions 1-11): 1 REPAIR HULL (F-2), 2 drydock_repair_weapons, 3
// drydock_modify_hull, 4 SELL shop_sell(number, "dry", 0) and 5 BUY shop_buy(number, "dry", 0)
// (the captain's), 11 CHANGE SHIPS NAME (F-3); 6-10 and any other action nothing. Both input boxes
// take number as their ESC value, the DI the original holds (AD-5). Every path ends with the
// dispatcher reset with the screen's buttons. Every box is 20h at (0, 0), "%s" the captain's name
// copied NUL-ended. FATAL_PORT "drydock_action" for a ship name without a NUL at CHANGE SHIPS
// NAME, before the copy. It pushes no save-under record (AD-12).
// Original: SF3 drydock_action (OVL30:1156)
void drydock_action(int16_t action, int16_t number)
{
    SJ_TRACE_FN();
    switch (action) {
    case ACTION_HULL:
        dry_hull_repair(number);
        break;
    case ACTION_WEAPONS:
        drydock_repair_weapons();
        break;
    case ACTION_MODIFY:
        drydock_modify_hull();
        break;
    case ACTION_SELL:
        shop_sell(number, (char *)str_dry, CAPTAIN);
        break;
    case ACTION_BUY:
        shop_buy(number, (char *)str_dry, CAPTAIN);
        break;
    case ACTION_NAME:
        dry_rename(number);
        break;
    default:
        break;
    }
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// --------------------------------------------------------------------- drydock_repair_weapons

// The dialog on drydock_repair_weapons' stack (CP_276 D-4; sf3_assign.c's SelectBox): the row
// blocks, their marks and slots (the row-to-slot table), the rows, the total, the done and repair
// words, the last pass's code, the row the last pass ended on, the scale, the records and controls,
// the button chain, one event and one result kept across the passes, COST's box.
typedef struct RepairBox {
    char *names[RW_SLOTS];
    int16_t marks[RW_SLOTS];
    int16_t map[RW_SLOTS];
    int16_t rows;
    int32_t total;
    int16_t done, repair, code;
    int32_t last;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
    RECT cost;
} RepairBox;

// What a branch of the dispatch loop does next: the next gui_dispatch with the event as the branch
// left it (the arrows' code), or the end of this pass's dispatches.
typedef enum { RW_AGAIN, RW_LEAVE } RepairNext;

// CP_276 F-4, C-8: the original's count, the slots 0-9 whose item is not 0 and whose weapon's
// charges is 0.
static int16_t repair_count(void)
{
    int16_t n = 0;
    for (int16_t i = 0; i < RW_SLOTS; i++) {
        if (g_world.game.ship.slots[i].item != 0 && g_world.game.weapons[i].charges == 0) {
            n++;
        }
    }
    return n;
}

// [DR-1.0.1 #276] GD:PD-86, TA-1.0.1.9 §4.6, AD-16 (CP_276 D-14): whether a row can be listed,
// a slot 0-9 whose weapon's id is not 0 and whose charges is 0: the rows' own test, reading what
// repair_rows reads and writing nothing.
static int16_t repair_listable(void)
{
    for (int16_t i = 0; i < RW_SLOTS; i++) {
        const ITEM *weapon = &g_world.game.weapons[i];
        if (weapon->id != 0 && weapon->charges == 0) {
            return 1;
        }
    }
    return 0;
}

// CP_276 F-4, F-11: the rows: each slot 0-9 whose weapon's id is not 0 and whose charges is 0, in
// slot order: a 35-byte block "SLT WP STR" (a NULL block, which the original wrote through, is
// FATAL_PORT after the call: F-11 (a)), the slot, "%s" of the weapon's name (a name without a NUL
// in its 31 bytes, which the original read into generic_name and wrote past the block, is
// FATAL_PORT before the write: F-11 (c)), the mark 0.
static void repair_rows(RepairBox *b)
{
    int16_t k = 0;
    for (int16_t i = 0; i < RW_SLOTS; i++) {
        const ITEM *weapon = &g_world.game.weapons[i];
        if (weapon->id == 0 || weapon->charges != 0) {
            continue;
        }
        b->names[k] = mem_alloc(str_slt_wp_str, RW_BLOCK);
        if (b->names[k] == NULL) {
            proc_fatal(FATAL_PORT, 0, "drydock_repair_weapons");
        }
        b->map[k] = i;
        if (memchr(weapon->name, '\0', sizeof weapon->name) == NULL) {
            proc_fatal(FATAL_PORT, 0, "drydock_repair_weapons");
        }
        snprintf(b->names[k], RW_BLOCK, str_dry_fmt_s, weapon->name);
        b->marks[k] = 0;
        k++;
    }
    b->rows = k;
}

// A button of the group, its redraw-on-select bit cleared, chained after prev (NULL: the head).
static GADGET *repair_button(GADGET *prev, int16_t id, int16_t x, int16_t y, int16_t w, int16_t h,
                             int16_t hotkey, const char *label)
{
    GADGET *g = gui_button_create(id, RW_GROUP, x, y, w, h, hotkey, label);
    if (prev != NULL) {
        prev->next = g;
    }
    g->flags &= RW_BUTTON_FLAGS_KEEP;
    return g;
}

// CP_276 F-5: the panel redrawn, the box (B5h, 20h)-(138h, 8Ah) filled in 27h, framed in 3Eh/24h,
// marked 2 px wider, "Select Weapons" titled 82h wide at (B4h, 23h); the slider (0-3Dh, page 5,
// scaled to the rows) at (124h, 2Ah) 0Fh x 3Eh in the face colour + 2, flags 5; the buttons of
// group 3EBh CANCEL, OK (the default), the arrows and ALL in that order; the markable list in the
// normal font at (B9h, 2Ah) 64h x 3Eh in 27h, its colours 1Eh, 1, 14h, 4, bar 1Eh, font 1; chained
// list, slider, buttons; the controls drawn, "COST:" at (B9h, 70h) in 0Fh; COST's box (D3h,
// 6Dh)-(12Dh, 74h).
static void repair_panel(RepairBox *b)
{
    button_panel_redraw();
    RECT r = {RW_X, RW_Y, RW_X + RW_W - 1, RW_Y + RW_H - 1};
    gfx_set_color(RW_FILL);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = RW_X;
    frame.y = RW_Y;
    frame.w = RW_W;
    frame.h = RW_H;
    gui_draw_frame(&frame, RW_FRAME_TOP_RIGHT, RW_FRAME_BOTTOM_LEFT, 1);
    r.x1 = (int16_t)(r.x1 - RW_MARK);
    r.y1 = (int16_t)(r.y1 - RW_MARK);
    r.x2 = (int16_t)(r.x2 + RW_MARK);
    r.y2 = (int16_t)(r.y2 + RW_MARK);
    drawbuf_mark_dirty(&r);
    gui_draw_title(RW_TITLE_W, RW_TITLE_X, RW_TITLE_Y, str_dry_select_weapons);

    b->slider_rec.min = 0;
    b->slider_rec.max = RW_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = RW_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->rows, &b->slider_rec);
    b->slider.id = RW_ID_SLIDER;
    b->slider.type = RW_TYPE_SLIDER;
    b->slider.x = RW_SLIDER_X;
    b->slider.y = RW_CONTROL_Y;
    b->slider.color = (int16_t)(g_gui_color_face + RW_SLIDER_FACE);
    b->slider.w = RW_SLIDER_W;
    b->slider.h = RW_CONTROL_H;
    b->slider.flags |= RW_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    GADGET *cancel = repair_button(NULL, RW_ID_CANCEL, RW_CANCEL_X, RW_BUTTON_Y, RW_BUTTON_W,
                                   RW_BUTTON_H, RW_HOTKEY_CANCEL, str_dry_cancel);
    GADGET *ok = repair_button(cancel, RW_ID_OK, RW_OK_X, RW_BUTTON_Y, RW_BUTTON_W, RW_BUTTON_H,
                               RW_HOTKEY_OK, str_dry_ok);
    ok->state |= RW_OK_STATE;
    GADGET *up = repair_button(ok, RW_ID_UP, RW_ARROW_X, RW_UP_Y, RW_ARROW_W, RW_ARROW_H,
                               RW_HOTKEY_UP, str_dry_guiup_msh);
    GADGET *down = repair_button(up, RW_ID_DOWN, RW_ARROW_X, RW_DOWN_Y, RW_ARROW_W, RW_ARROW_H,
                                 RW_HOTKEY_DOWN, str_dry_guidown_msh);
    (void)repair_button(down, RW_ID_ALL, RW_ALL_X, RW_BUTTON_Y, RW_BUTTON_W, RW_BUTTON_H,
                        RW_HOTKEY_ALL, str_dry_all);
    b->buttons = cancel;

    b->list_rec.color = RW_LIST_COLOR;
    b->list_rec.color_marked = RW_LIST_MARKED;
    b->list_rec.color_current = RW_LIST_CURRENT;
    b->list_rec.color_current_marked = RW_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = RW_LIST_BAR;
    b->list_rec.font = RW_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + RW_ROW_PAD);
    b->list_rec.count = b->rows;
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = b->marks;
    b->list_rec.items = b->names;
    b->list.id = RW_ID_LIST;
    b->list.type = RW_TYPE_LIST;
    b->list.x = RW_LIST_X;
    b->list.y = RW_CONTROL_Y;
    b->list.w = RW_LIST_W;
    b->list.h = RW_CONTROL_H;
    b->list.state |= RW_LIST_MARKABLE;
    b->list.flags = 0;
    b->list.color = RW_FILL;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
    gui_draw_controls(&b->list);
    text_draw_shadowed(RW_LIST_X, RW_COST_LABEL_Y, RW_COST_LABEL, str_dry_cost);
    b->cost.x1 = RW_COST_X1;
    b->cost.y1 = RW_COST_Y1;
    b->cost.x2 = RW_COST_X2;
    b->cost.y2 = RW_COST_Y2;
}

// CP_276 F-6: the marked rows' total, each weapon's price / 4 (LDIV@) summed in 32 bits
// (add/adc).
static int32_t repair_total(const RepairBox *b)
{
    int32_t sum = 0;
    for (int16_t i = 0; i < b->rows; i++) {
        if (b->marks[i] != 0) {
            sum = dry_add(sum, dry_ldiv(g_world.game.weapons[b->map[i]].price, RW_PRICE_DIV));
        }
    }
    return sum;
}

// CP_276 F-6: OK (and ALL after its marks): the total; above the captain's gold (signed 32) "%s,
// YOU CANNOT AFFORD THESE REPAIRS." and the dispatcher reset with the list; else done, repair.
static RepairNext repair_ok(RepairBox *b)
{
    b->total = repair_total(b);
    if (b->total > g_party.crew[CAPTAIN].gold) {
        dry_box_name(str_cannot_afford_repairs_fmt);
        (void)gui_dispatch(&b->list, NULL, NULL, -1);
        return RW_LEAVE;
    }
    b->done = 1;
    b->repair = 1;
    return RW_LEAVE;
}

// CP_276 F-6: the slider, BUY's path: not dragged, the list follows the knob; dragged, an event
// (its result unread), the slider's handler and the list following until the drag ends, then the
// dispatcher reset with the list.
static RepairNext repair_slider(RepairBox *b)
{
    if ((b->slider.state & RW_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return RW_LEAVE;
    }
    while ((b->slider.state & RW_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
    return RW_LEAVE;
}

// CP_276 F-6: one dispatch's result by id, compared as the original's unsigned word: CANCEL done
// without a repair; OK; the arrows the event's code alone made Up or Down (its type kept: OVL30
// sets no type, so a mouse click on them moves nothing, R-3) and dispatched again; ALL every mark
// 1, then OK; the list with a value; the slider; any other id nothing.
static RepairNext repair_branch(RepairBox *b)
{
    switch ((uint16_t)b->res.id) {
    case RW_ID_CANCEL:
        b->done = 1;
        b->repair = 0;
        return RW_LEAVE;
    case RW_ID_OK:
        return repair_ok(b);
    case RW_ID_UP:
        b->ev.code = KEY_UP;
        return RW_AGAIN;
    case RW_ID_DOWN:
        b->ev.code = KEY_DOWN;
        return RW_AGAIN;
    case RW_ID_ALL:
        for (int16_t i = 0; i < b->rows; i++) {
            b->marks[i] = 1;
        }
        return repair_ok(b);
    case RW_ID_LIST:
        if (b->res.value != 0) {
            // [DR-1.0.1 #276] GD:PD-38, TA-1.0.1.9 §4.6 (CP_276 D-5): the result with a value
            // (C3's markable Enter, which stored -1 into marks[0] first) is priced at the rows
            // marked now, OK's sum, where the original left the total unset; no gold check.
            b->total = repair_total(b);
            b->done = 1;
            b->repair = 1;
        }
        return RW_LEAVE;
    case RW_ID_SLIDER:
        return repair_slider(b);
    default:
        return RW_LEAVE;
    }
}

// CP_276 F-6: one dispatching pass: the dispatches while a branch asks for another; then, the
// result not the slider's and the current row changed, the slider follows the list.
static void repair_pass(RepairBox *b)
{
    while (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        if (repair_branch(b) == RW_LEAVE) {
            break;
        }
    }
    if ((uint16_t)b->res.id != RW_ID_SLIDER && b->list_rec.current != b->last) {
        gui_slider_sync(&b->scale, &b->slider, &b->list);
    }
    b->last = b->list_rec.current;
}

// CP_276 F-6: COST's box filled in 27h, "%ld" of the current row's weapon's price / 4 (LDIV@) at
// (D7h, 70h) in 0Bh, the box marked.
static void repair_cost(RepairBox *b)
{
    gfx_set_color(RW_FILL);
    gfx_fill_rect(&b->cost);
    const ITEM *weapon = &g_world.game.weapons[b->map[b->list_rec.current]];
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_dry_ld_fmt,
             (long)dry_ldiv(weapon->price, RW_PRICE_DIV));
    text_draw_shadowed(RW_COST_VALUE_X, RW_COST_LABEL_Y, RW_COST_VALUE, g_sprintf_buf);
    drawbuf_mark_dirty(&b->cost);
}

// CP_276 F-7: a repair asked for and neither ESC nor a right release last: "REPAIR WEAPONS?
// (%ldGP)" of the total in 20h; yes: the captain's gold less the total (wrapping), each marked
// row's weapon charges 1 (no gold check: GD:RL-1). Then the row blocks and the buttons freed, the
// panel and the screen's buttons redrawn, the keyboard back.
static void repair_end(RepairBox *b)
{
    if (b->repair != 0 && b->code != KEY_ESC && b->ev.type != EV_RIGHT_RELEASE) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_repair_weapons_fmt, (long)b->total);
        if (gui_confirm_box(g_sprintf_buf, DRY_COLOR) != 0) {
            CHARACTER *capt = &g_party.crew[CAPTAIN];
            capt->gold = dry_sub(capt->gold, b->total);
            for (int16_t i = 0; i < b->rows; i++) {
                if (b->marks[i] != 0) {
                    g_world.game.weapons[b->map[i]].charges = 1;
                }
            }
        }
    }
    for (int16_t i = 0; i < b->rows; i++) {
        mem_free(b->names[i], NULL);
    }
    gui_controls_free(b->buttons);
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
    (void)kbd_set_passthrough(0);
}

// TA-1.0.1.9 §4.6 (CP_276 D-4, D-5, D-14; F-4 to F-7, F-11, F-12): REPAIR SHIP'S ARMAMENT. The
// keyboard to the BIOS (7); the original's count; a count of 0, or (GD:PD-86) no row to list, "NO
// SHIP WEAPONS DAMAGED" in 20h, the keyboard back and the return. Else the cursor hidden, the rows
// (repair_rows), the panel (repair_panel), the cursor shown, the screen presented and the
// dispatcher reset with the list. Once per tick until CANCEL, OK or ALL within the gold, Enter's
// list result, ESC or a right release (those two at once, without that pass's screen_update_end):
// a pass with an event or a held control dispatches (repair_pass); every pass that does not leave
// draws COST (repair_cost). Then the end (repair_end). FATAL_PORT "drydock_repair_weapons", none of
// which the shipped game forms: a row block refused, after the call; a weapon name without a NUL,
// before the write. The event and the result are zeroed once (CP_236 F-8's rule). It pushes no
// save-under record (AD-12).
// Original: SF3 drydock_repair_weapons (OVL30:0000)
void drydock_repair_weapons(void)
{
    SJ_TRACE_FN();
    RepairBox box;
    memset(&box, 0, sizeof box);
    RepairBox *b = &box;
    (void)kbd_set_passthrough(RW_PASSTHROUGH);
    // [DR-1.0.1 #276] GD:PD-86, TA-1.0.1.9 §4.6, AD-16 (CP_276 D-14): no row to list takes the
    // path for a count of 0, where the original opened the dialog on an empty list drawn from
    // names[0] and map[0], never written. The count stays by the slot's item.
    if (repair_count() == 0 || repair_listable() == 0) {
        gui_message_box(str_no_weapons_damaged, DRY_COLOR, 0, 0);
        (void)kbd_set_passthrough(0);
        return;
    }
    mouse_hide();
    repair_rows(b);
    repair_panel(b);
    mouse_show();
    drawbuf_present();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);

    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        b->code = 0;
        if (input_get(&b->ev) != 0) {
            b->code = b->ev.code;
            if (b->code == KEY_ESC || b->ev.type == EV_RIGHT_RELEASE) {
                break; // straight to the end, without this pass's screen_update_end
            }
        }
        if (b->code != 0 || g_gui_state != 0) {
            repair_pass(b);
        }
        repair_cost(b);
        screen_update_end();
    }
    repair_end(b);
}

// ------------------------------------------------------------------------ drydock_modify_hull

// What an option leaves for the loop's outcome step (CP_276 F-8): 0 paid (with a nonzero price
// other than REBUILD's "SHIP MODIFICATION DONE."), 1 "YOU CAN'T AFFORD THAT.", 2 nothing.
typedef enum { MOD_PAID = 0, MOD_POOR = 1, MOD_NONE = 2 } ModOutcome;

typedef struct ModResult {
    ModOutcome outcome;
    int32_t price;
} ModResult;

// CP_276 F-9: an option's price, the tonnage (signed) x k (LXMUL@); the question "... ? (%ldGP)"
// in 20h: NO nothing (the price kept, unpaid), the price above the captain's gold (signed 32) the
// refusal at price 0, else paid.
static ModResult mod_ask(const char *fmt, int32_t k)
{
    ModResult r = {MOD_PAID, dry_mul(g_world.game.ship.tonnage, k)};
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, (long)r.price);
    if (gui_confirm_box(g_sprintf_buf, DRY_COLOR) == 0) {
        r.outcome = MOD_NONE;
        return r;
    }
    if (r.price > g_party.crew[CAPTAIN].gold) {
        r.outcome = MOD_POOR;
        r.price = 0;
    }
    return r;
}

// The options' result for a box with nothing to pay: outcome 0 at price 0.
static const ModResult mod_nothing = {MOD_PAID, 0};

// The refusals' result: outcome 2 at price 0.
static ModResult mod_refused(const char *text)
{
    gui_message_box(text, DRY_COLOR, 0, 0);
    ModResult r = {MOD_NONE, 0};
    return r;
}

// CP_276 F-9: THICKEN (x100, bit 04h): set "SHIPS HULL ALREADY THICKENED."; paid and capacity below
// 5 (signed) "SHIP TOO SMALL TO INCREASE THICKNESS."; else the bit set and gunnery - 1 (a byte),
// then capacity / 5 (idiv) below the free space as unsigned words "CARGO WOULD NOT FIT IF HULL
// THICKENED." unpaid, the bit and gunnery kept (GD §13: free when it refuses), else capacity less
// it (16-bit). No dispatcher reset of its own.
static ModResult mod_thicken(int16_t free_space)
{
    SHIP *ship = &g_world.game.ship;
    if ((ship->options & MOD_THICKEN_BIT) != 0) {
        gui_message_box(str_already_thickened, DRY_COLOR, 0, 0);
        return mod_nothing;
    }
    ModResult r = mod_ask(str_thicken_fmt, MOD_THICKEN_RATE);
    if (r.outcome != MOD_PAID) {
        return r;
    }
    if (ship->cargo_capacity < MOD_THICK_MIN) {
        return mod_refused(str_too_small);
    }
    ship->options = (uint8_t)(ship->options | MOD_THICKEN_BIT);
    ship->gunnery = (uint8_t)(ship->gunnery - 1u);
    int16_t q = (int16_t)(ship->cargo_capacity / MOD_THICK_DIV);
    if ((uint16_t)q < (uint16_t)free_space) {
        return mod_refused(str_cargo_not_fit);
    }
    ship->cargo_capacity = dry_s16((uint16_t)((uint16_t)ship->cargo_capacity - (uint16_t)q));
    return r;
}

// CP_276 F-9: PLATE (x300, bit 02h): set "SHIPS HULL ALREADY PLATED."; paid the bit, gunnery - 1,
// maneuver_base + 1, then above 5 (unsigned byte) 5. No dispatcher reset of its own.
static ModResult mod_plate(void)
{
    SHIP *ship = &g_world.game.ship;
    if ((ship->options & MOD_PLATE_BIT) != 0) {
        gui_message_box(str_already_plated, DRY_COLOR, 0, 0);
        return mod_nothing;
    }
    ModResult r = mod_ask(str_plate_fmt, MOD_PLATE_RATE);
    if (r.outcome != MOD_PAID) {
        return r;
    }
    ship->options = (uint8_t)(ship->options | MOD_PLATE_BIT);
    ship->gunnery = (uint8_t)(ship->gunnery - 1u);
    ship->maneuver_base = (uint8_t)(ship->maneuver_base + 1u);
    if (ship->maneuver_base > MOD_MANEUVER_MAX) {
        ship->maneuver_base = MOD_MANEUVER_MAX;
    }
    return r;
}

// CP_276 F-9: REBUILD (x5000, no check): paid bit 20h and drydock_hull_material_select (the old
// material paid when it is kept: GD §13). The dispatcher reset with SHIPMOD on every path.
static ModResult mod_rebuild(GADGET *mod)
{
    ModResult r = mod_ask(str_rebuild_fmt, MOD_REBUILD_RATE);
    if (r.outcome == MOD_PAID) {
        SHIP *ship = &g_world.game.ship;
        ship->options = (uint8_t)(ship->options | MOD_REBUILD_BIT);
        drydock_hull_material_select();
    }
    (void)gui_dispatch(mod, NULL, NULL, -1);
    return r;
}

// CP_276 F-9: NETTING (x3, bit 08h): set "NETTING ALREADY INSTALLED."; paid the bit. The
// dispatcher reset with SHIPMOD on every path.
static ModResult mod_netting(GADGET *mod)
{
    SHIP *ship = &g_world.game.ship;
    ModResult r = mod_nothing;
    if ((ship->options & MOD_NETTING_BIT) != 0) {
        gui_message_box(str_already_netting, DRY_COLOR, 0, 0);
    } else {
        r = mod_ask(str_netting_fmt, MOD_NETTING_RATE);
        if (r.outcome == MOD_PAID) {
            ship->options = (uint8_t)(ship->options | MOD_NETTING_BIT);
        }
    }
    (void)gui_dispatch(mod, NULL, NULL, -1);
    return r;
}

// CP_276 F-9: maneuver_base - 1 unless 0 (RIGGING's and STRIP's).
static void mod_maneuver_down(SHIP *ship)
{
    if (ship->maneuver_base != 0) {
        ship->maneuver_base = (uint8_t)(ship->maneuver_base - 1u);
    }
}

// CP_276 F-9: RIGGING (x100, bit 01h): set "EXTRA RIGGING ALREADY INSTALLED."; paid the bit,
// crew_min + crew_min / 2 (bytes), maneuver_base - 1 unless 0. The dispatcher reset with SHIPMOD
// on every path.
static ModResult mod_rigging(GADGET *mod)
{
    SHIP *ship = &g_world.game.ship;
    ModResult r = mod_nothing;
    if ((ship->options & MOD_RIGGING_BIT) != 0) {
        gui_message_box(str_already_rigging, DRY_COLOR, 0, 0);
    } else {
        r = mod_ask(str_rigging_fmt, MOD_RIGGING_RATE);
        if (r.outcome == MOD_PAID) {
            ship->options = (uint8_t)(ship->options | MOD_RIGGING_BIT);
            ship->crew_min = (uint8_t)(ship->crew_min + ship->crew_min / 2u);
            mod_maneuver_down(ship);
        }
    }
    (void)gui_dispatch(mod, NULL, NULL, -1);
    return r;
}

// CP_276 F-9: STRIP (x100, bit 10h): set "SHIPS HULL ALREADY STRIPPED."; paid the bit, gunnery + 2
// (a byte), maneuver_base - 1 unless 0. The dispatcher reset with SHIPMOD on every path.
static ModResult mod_strip(GADGET *mod)
{
    SHIP *ship = &g_world.game.ship;
    ModResult r = mod_nothing;
    if ((ship->options & MOD_STRIP_BIT) != 0) {
        gui_message_box(str_already_stripped, DRY_COLOR, 0, 0);
    } else {
        r = mod_ask(str_strip_fmt, MOD_STRIP_RATE);
        if (r.outcome == MOD_PAID) {
            ship->options = (uint8_t)(ship->options | MOD_STRIP_BIT);
            ship->gunnery = (uint8_t)(ship->gunnery + MOD_STRIP_GUNNERY);
            mod_maneuver_down(ship);
        }
    }
    (void)gui_dispatch(mod, NULL, NULL, -1);
    return r;
}

// CP_276 F-8, F-9: SHIPMOD's button by the original's jump table (14h-1Ah, the id as an unsigned
// word); 1Ah done; any other id nothing.
static ModResult mod_option(GADGET *mod, int16_t id, int16_t free_space, int16_t *done)
{
    switch ((uint16_t)id) {
    case MOD_THICKEN:
        return mod_thicken(free_space);
    case MOD_PLATE:
        return mod_plate();
    case MOD_REBUILD:
        return mod_rebuild(mod);
    case MOD_NETTING:
        return mod_netting(mod);
    case MOD_RIGGING:
        return mod_rigging(mod);
    case MOD_STRIP:
        return mod_strip(mod);
    case MOD_EXIT:
        *done = 1;
        return mod_nothing;
    default:
        return mod_nothing;
    }
}

// CP_276 F-8: the outcome step: 0 the captain's gold less the price (wrapping), then a nonzero
// price for any button but REBUILD "SHIP MODIFICATION DONE." and the dispatcher reset; 1 "YOU
// CAN'T AFFORD THAT." and the reset; 2 nothing.
static void mod_outcome(GADGET *mod, ModResult r, int16_t id)
{
    if (r.outcome == MOD_PAID) {
        CHARACTER *capt = &g_party.crew[CAPTAIN];
        capt->gold = dry_sub(capt->gold, r.price);
        if (r.price != 0 && id != MOD_REBUILD) {
            gui_message_box(str_modification_done, DRY_COLOR, 0, 0);
            (void)gui_dispatch(mod, NULL, NULL, -1);
        }
    } else if (r.outcome == MOD_POOR) {
        gui_message_box(str_cant_afford_that, DRY_COLOR, 0, 0);
        (void)gui_dispatch(mod, NULL, NULL, -1);
    }
}

// TA-1.0.1.9 §4.6 (CP_276 D-6; F-8, F-9, F-12, F-13): MODIFY SHIP'S HULL. The hold's free space
// once (ship_cargo_space_free, which sets cargo_load); SHIPMOD loaded (NULL error_exit 1B8h, behind
// C2's FATAL_FILE), the cursor hidden, the panel and SHIPMOD drawn, the dispatcher reset with it,
// the cursor shown. Once per tick until EXIT, ESC, a right release (those two at once) or a quit:
// a pass with an event or a held control dispatches to SHIPMOD and runs the button's option (F-9)
// and the outcome step; every pass not left draws the cursor and presents, without
// screen_update_end. Then ship_crew_update with penalty 0, EASY (difficulty 0) maneuver 0, the
// panel and the screen's buttons redrawn and the dispatcher reset with them. SHIPMOD stays
// allocated, as the original's (F-13). The event and the result are zeroed once. It pushes no
// save-under record (AD-12).
// Original: SF3 drydock_modify_hull (OVL30:0A7D)
void drydock_modify_hull(void)
{
    SJ_TRACE_FN();
    int16_t free_space = ship_cargo_space_free(&g_world);
    GADGET *mod = btn_load(str_shipmod);
    if (mod == NULL) {
        error_exit(ERR_SHIPMOD);
    }
    mouse_hide();
    button_panel_redraw();
    gui_redraw_buttons(mod);
    (void)gui_dispatch(mod, NULL, NULL, -1);
    mouse_show();
    INPUT_EVENT ev;
    GUI_RESULT res;
    memset(&ev, 0, sizeof ev);
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    while (done == 0 && g_sf3.quit_to_dos == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(mod, &res, &ev, mod->id) != 0) {
            ModResult r = mod_option(mod, res.id, free_space, &done);
            mod_outcome(mod, r, res.id);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    ship_crew_update(&g_world, &g_party, &g_world.game.ship, 0);
    if (g_prefs.difficulty == 0) {
        g_world.game.ship.maneuver = 0;
    }
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// TA-1.0.1.9 §4.6 (CP_276 D-7; F-10, F-13): the material REBUILD buys. SHIPMAT loaded (NULL
// error_exit 16Ah, behind C2's FATAL_FILE), drawn as SHIPMOD is; once per tick until a choice,
// EXIT, ESC, a right release (those two at once) or a quit: a pass with an event or a held control
// dispatches to SHIPMAT, each pass not left ends with screen_update_end. 14h-18h: hull_material
// the id - 13h (1-5) and "YOUR SHIP IS REBUILT WITH %s." of its name (g_hull_material_names) in
// 20h; 19h EXIT; any other nothing. Then the panel and the screen's buttons redrawn and the
// dispatcher reset with them. SHIPMAT stays allocated, as the original's (F-13). It pushes no
// save-under record (AD-12).
// Original: SF3 drydock_hull_material_select (OVL30:0905)
void drydock_hull_material_select(void)
{
    SJ_TRACE_FN();
    GADGET *mat = btn_load(str_shipmat);
    if (mat == NULL) {
        error_exit(ERR_SHIPMAT);
    }
    mouse_hide();
    button_panel_redraw();
    gui_redraw_buttons(mat);
    (void)gui_dispatch(mat, NULL, NULL, -1);
    mouse_show();
    INPUT_EVENT ev;
    GUI_RESULT res;
    memset(&ev, 0, sizeof ev);
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    while (done == 0 && g_sf3.quit_to_dos == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(mat, &res, &ev, mat->id) != 0) {
            uint16_t id = (uint16_t)res.id;
            if (id >= MAT_FIRST && id <= MAT_LAST) {
                done = 1;
                uint8_t material = (uint8_t)(id - MAT_BASE);
                g_world.game.ship.hull_material = material;
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_rebuilt_with_fmt,
                         g_hull_material_names[material]);
                gui_message_box(g_sprintf_buf, DRY_COLOR, 0, 0);
            } else if (id == MAT_EXIT) {
                done = 1;
            }
        }
        screen_update_end();
    }
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
