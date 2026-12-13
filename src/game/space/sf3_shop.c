// [DR-1.0.1 #272] game/space: the shops (TA-1.0.1.9 §2, §4.1, §4.2, §4.5, §4.11, §12 seams 1 and 3,
// AD-1, AD-4, AD-7, AD-10, AD-12; GD-1.0.1 RL-1, RL-4, RL-8, PD-46, §13; IP-1.0.1.9 T-4.1; coding
// plan CP_272 D-1 to D-7). T-4.1: the stock files and the restock, inv_header_read,
// inv_item_read, inv_item_write, inv_stock_update with GD:PD-46's port-only lines, the rule
// functions inv_restock and inv_stock_add, and list_name_strip_count. SJ_decomp src/sf3/OVL28.c
// and OVL29.c and SF3's disassembly (linear 6B8A0-6BA39, 6C268-6C4C8, 6D52D-6D646);
// docs/game/sf3-ports.md "The shops (OVL28, OVL29)", "Quirks"; docs/formats/LOCATIONS.md "INV: a
// shop's stock (6-byte header + 6-byte lines)". None of the seven reads a string or a table of its
// own (TA-1.0.1.9 §4.2); inv_header_write, which nothing calls, is not ported (TA-1.0.1.9 §4.5).
// None draws on the screen or pushes a save-under record (AD-12). The original's file_flush after
// a line's write is not called: the port's writes reach their store at their call (CP_272 F-3).
// [DR-1.0.1 #273] T-4.2 (TA-1.0.1.9 §4.1, §4.5, §6 C3, C4, C8, AD-1, AD-7, AD-10, AD-12, AD-15;
// GD-1.0.1 RL-1, RL-8, PD-46, PD-85, §13; IP-1.0.1.9 T-4.2; coding plan CP_273 D-1 to D-8, D-13):
// BUY, shop_buy with each listed line's file index (GD:PD-46) and GD:PD-85's empty list,
// shop_buy_items and store_action, with the strings they read. SJ_decomp src/sf3/OVL28.c and SF3's
// disassembly (linear 6C0DB-6C267, 6C4C9-6D240); docs/game/sf3-ports.md "Buying", "Quirks". None
// is a rule function (TA-1.0.1.9 §4.11, §12 seam 3): they read g_world, g_party, g_sf3 and
// g_rand. None pushes a save-under record (AD-12; CP_273 F-14).
// [DR-1.0.1 #274] T-4.3 (TA-1.0.1.9 §4.1, §4.5, §4.11, §6 C4, C8, §7, AD-4, AD-6, AD-10, AD-12;
// GD-1.0.1 RL-1, RL-8, PD-49, PD-50, PD-82, §13; IP-1.0.1.9 T-4.3; coding plan CP_274 D-1 to D-9):
// the cargo purchase, shop_buy_cargo with GD:PD-50's helm and GD:PD-82's refusal at the original's
// unreached hold test, the rule functions ship_weapon_install, ship_slot_template_read (GD:PD-49's
// record) and ship_hull_replace, the port-only space_hold_count, with the strings they read.
// SJ_decomp src/sf3/OVL28.c and SF3's disassembly (linear 6BA3A-6C0D0); docs/game/sf3-ports.md
// "Buying", "Quirks"; docs/formats/CRG.md, SHI.md. None pushes a save-under record (AD-12; CP_274
// F-7): the boxes push and pop their own.
// [DR-1.0.1 #275] T-4.4 (TA-1.0.1.9 §4.1, §4.5, §4.11, AD-4, AD-7, AD-10, AD-12, AD-13; GD-1.0.1
// RL-1, RL-4, PD-24, PD-47, PD-76, PD-83, §13; IP-1.0.1.9 T-4.4; coding plan CP_275 D-1 to D-11):
// SELL, shop_sell with GD:PD-83's list of every entry and GD:PD-24's closed file, and the rule
// functions sell_list_add_items and shop_sell_apply with GD:PD-47's restocks and GD:PD-76's
// removal, with the strings they read; BUY's cargo value and percent are shared (CP_275 D-2).
// SJ_decomp src/sf3/OVL29.c and SF3's disassembly (linear 6D250-6D52C, 6D647-6EC96);
// docs/game/sf3-ports.md "Selling", "Quirks". shop_sell reads g_world, g_party and g_rand (§12
// seam 3). None pushes a save-under record (AD-12; CP_275 F-15): the boxes keep their own.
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

// The constants of the seven (CP_272 D-1): the line's size and the header's, the stream's range,
// the draws' spans and bases, the dear price and the digit range of Borland's _ctype (C-6).
enum {
    SHOP_LINE = INV_ITEM_SIZE,
    SHOP_HEADER = INV_HEADER_SIZE,
    RAND_RANGE = 0x8000,
    PERCENT = 100,
    HALF = 50,
    CHEAP_SPAN = 30,
    CHEAP_BASE = 10,
    MINIMUM_SPAN = 10,
    ADD_CHANCE_SPAN = 75,
    ADD_CHANCE_BASE = 25,
    ADD_BYTE = 0xFF,
    SHOP_FROM_START = 0,
    SHOP_FROM_END = 2,
    COUNT_X = 'x',
    DIGIT_FIRST = '0',
    DIGIT_LAST = '9',
    CTYPE_LOW = 0x80,
    CTYPE_EOF = 0xFF
};
static const int32_t DEAR_PRICE = 10000;

_Static_assert(SHOP_LINE == 6 && SHOP_HEADER == 6, "LOCATIONS.md INV: 6-byte header and lines");

// rng's next draw scaled to 0..span - 1 (r x span / 8000h, as the original's LDIV of a positive
// product). A macro, so that a trace build records the draw under the ported function's name (as
// sf3_enemy.c's ENEMY_DRAW).
#define SHOP_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// A 16-bit word as the original's signed value, without an implementation-defined conversion
// (sf3_port.c's port_s16).
static int16_t shop_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }

// [DR-1.0.1 #273] A byte as the original's signed value, without an implementation-defined
// conversion (sf3_port.c's port_s8).
static int8_t shop_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1); }

// A line's file offset, 6 + 6 x index in 32 bits (the original's LXMUL of the sign-extended index).
static int32_t shop_line_offset(int16_t index) { return (int32_t)index * SHOP_LINE + SHOP_HEADER; }

// Original: SF3 inv_header_read (OVL28:0000). F-1: from offset 0, 6 bytes read over *hdr,
// unchecked: a short read keeps the record's other bytes (as cargo_read's "Keep"); returns 0.
int16_t inv_header_read(INV_HEADER *hdr, FILEOBJ *f)
{
    SJ_TRACE_FN();
    uint8_t rec[SHOP_HEADER];
    world_inv_header_write(hdr, rec);
    file_seek(f, 0, SHOP_FROM_START);
    (void)file_read(f, rec, SHOP_HEADER);
    world_inv_header_read(rec, hdr);
    return 0;
}

// Original: SF3 inv_item_read (OVL28:0078). F-2: line index at 6 + 6 x index; a read other than 6
// bytes zeroes *item and returns 1, else 0.
int16_t inv_item_read(INV_ITEM *item, int16_t index, FILEOBJ *f)
{
    SJ_TRACE_FN();
    uint8_t rec[SHOP_LINE];
    file_seek(f, shop_line_offset(index), SHOP_FROM_START);
    if (file_read(f, rec, SHOP_LINE) != SHOP_LINE) {
        memset(item, 0, sizeof *item);
        return 1;
    }
    world_inv_item_read(rec, item);
    return 0;
}

// Original: SF3 inv_item_write (OVL28:00F2). F-3: *item written at line index; returns 0.
int16_t inv_item_write(INV_ITEM *item, int16_t index, FILEOBJ *f)
{
    SJ_TRACE_FN();
    uint8_t rec[SHOP_LINE];
    world_inv_item_write(item, rec);
    file_seek(f, shop_line_offset(index), SHOP_FROM_START);
    (void)file_write(f, rec, SHOP_LINE);
    return 0;
}

// Original: SF3 list_name_strip_count (OVL28:015A). F-4, F-9: a name whose first byte is a digit
// (30h-39h, Borland's _ctype bit 2) loses everything up to its first 'x', that included; the rest
// is copied with its NUL into dst, which is returned. FATAL_PORT "list_name_strip_count" (C8:AD-17
// (c)) for a first byte 80h-FEh, whose _ctype read the original takes before the table, and for a
// digit-led name without 'x' before its NUL, which the original scans past (C-5: neither is
// formed).
char *list_name_strip_count(char *name, char *dst)
{
    SJ_TRACE_FN();
    uint8_t first = (uint8_t)name[0];
    if (first >= CTYPE_LOW && first < CTYPE_EOF) {
        proc_fatal(FATAL_PORT, 0, "list_name_strip_count");
    }
    if (first >= DIGIT_FIRST && first <= DIGIT_LAST) {
        while (name[0] != COUNT_X) {
            if (name[0] == '\0') {
                proc_fatal(FATAL_PORT, 0, "list_name_strip_count");
            }
            name++;
        }
        name++;
    }
    // The original's strcpy: the rest with its NUL.
    memcpy(dst, name, strlen(name) + 1u);
    return dst;
}

// Original: SF3 inv_stock_update (OVL28:09C8). F-5, F-8: for i from 0 while i < count (signed),
// line lines[i] (GD:PD-46, TA-1.0.1.9 §4.5, AD-7) read; then by the low byte of add, nonzero adds
// bought[i] to its count (16-bit; the kept branch the shipped game never takes, TA-1.0.1.9 §4.1),
// zero lowers it by bought[i] with the floor at 0 (bought[i] above the count, signed); the line is
// written back at its place. Returns 0. lines is not NULL when count is above 0 (T-4.2's
// contract). The original's leading seek, which the loop's own overwrites, is left out.
// [DR-1.0.1 #272] GD:PD-46: the original took line i for the i-th count, so a zero-count line
// before a bought one moved every later count to the line above its own; the port takes the
// file line shop_buy listed (TA-1.0.1.9 §4.5, AD-7).
int16_t inv_stock_update(int16_t count, uint8_t *bought, FILEOBJ *f, int16_t add,
                         const int16_t *lines)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; i < count; i++) {
        int16_t index = lines[i];
        INV_ITEM line;
        uint8_t rec[SHOP_LINE];
        // F-8 (C8:AD-17 (c), (d)): a line below 0, or one not read whole, would make the original
        // write a stale or an uninitialised record; shop_buy passes neither.
        if (index < 0) {
            proc_fatal(FATAL_PORT, 0, "inv_stock_update");
        }
        file_seek(f, shop_line_offset(index), SHOP_FROM_START);
        if (file_read(f, rec, SHOP_LINE) != SHOP_LINE) {
            proc_fatal(FATAL_PORT, 0, "inv_stock_update");
        }
        world_inv_item_read(rec, &line);
        if (((uint16_t)add & ADD_BYTE) != 0) {
            line.count = shop_s16((uint16_t)((uint16_t)line.count + bought[i]));
        } else if ((int16_t)bought[i] > line.count) {
            line.count = 0;
        } else {
            line.count = shop_s16((uint16_t)((uint16_t)line.count - bought[i]));
        }
        world_inv_item_write(&line, rec);
        file_seek(f, shop_line_offset(index), SHOP_FROM_START);
        (void)file_write(f, rec, SHOP_LINE);
    }
    return 0;
}

// Original: SF3 inv_restock (OVL28:0AAB). F-6, F-10: nothing while w's week_updated byte is 0;
// else every whole line in turn: a draw r100 below its chance reads its CARGO.CRG record (one
// record kept across the lines, zeroed before the first) and moves the count: a price above
// 10,000 (signed) by one (0 to 1 without a draw, else r100 below 50 down, else up), a cheaper one
// by delta = (the low word of count x (10 + r30)) / 100, truncating, 0 taken as 1 (r100 below 50
// down, else up); then a minimum above the count (signed) makes it minimum + r10. A changed line
// is written back; the byte is cleared at the end. Every sum is 16-bit.
void inv_restock(World *w, FILEOBJ *f, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (w->dgroup.week_updated == 0) {
        return;
    }
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    INV_ITEM line;
    for (int16_t index = 0; inv_item_read(&line, index, f) == 0;
         index = shop_s16((uint16_t)((uint16_t)index + 1u))) {
        bool changed = false;
        if (SHOP_DRAW(rng, PERCENT) < (int16_t)line.chance) {
            cargo_read(line.id, &rec);
            if (rec.price > DEAR_PRICE) {
                if (line.count != 0 && SHOP_DRAW(rng, PERCENT) < HALF) {
                    line.count = shop_s16((uint16_t)((uint16_t)line.count - 1u));
                } else {
                    line.count = shop_s16((uint16_t)((uint16_t)line.count + 1u));
                }
            } else {
                int16_t k = (int16_t)(SHOP_DRAW(rng, CHEAP_SPAN) + CHEAP_BASE);
                int16_t low = shop_s16((uint16_t)(uint32_t)((int32_t)line.count * k));
                int16_t delta = (int16_t)(low / PERCENT);
                if (delta == 0) {
                    delta = 1;
                }
                if (SHOP_DRAW(rng, PERCENT) < HALF) {
                    line.count = shop_s16((uint16_t)((uint16_t)line.count - (uint16_t)delta));
                } else {
                    line.count = shop_s16((uint16_t)((uint16_t)line.count + (uint16_t)delta));
                }
            }
            changed = true;
        }
        if ((int16_t)line.minimum > line.count) {
            line.count = (int16_t)(line.minimum + SHOP_DRAW(rng, MINIMUM_SPAN));
            changed = true;
        }
        if (changed) {
            (void)inv_item_write(&line, index, f);
        }
    }
    w->dgroup.week_updated = 0;
}

// Original: SF3 inv_stock_add (OVL29:02DD). F-7: the lines from offset 6 read in turn while a read
// gives 6 bytes, up to the first whose id is id: its count + count (16-bit) written back at its
// place, no draw. Else the line {id, count, chance the low byte of r75 + 25, minimum 0} written at
// the file's end: one draw.
void inv_stock_add(int16_t id, int16_t count, FILEOBJ *f, BorlandRand *rng)
{
    SJ_TRACE_FN();
    INV_ITEM line;
    memset(&line, 0, sizeof line);
    uint8_t rec[SHOP_LINE];
    int16_t index = 0;
    bool found = false;
    file_seek(f, SHOP_HEADER, SHOP_FROM_START);
    while (!found && file_read(f, rec, SHOP_LINE) == SHOP_LINE) {
        world_inv_item_read(rec, &line);
        if (line.id == id) {
            found = true;
        } else {
            index = shop_s16((uint16_t)((uint16_t)index + 1u));
        }
    }
    if (found) {
        line.count = shop_s16((uint16_t)((uint16_t)line.count + (uint16_t)count));
        world_inv_item_write(&line, rec);
        file_seek(f, shop_line_offset(index), SHOP_FROM_START);
        (void)file_write(f, rec, SHOP_LINE);
        return;
    }
    line.id = id;
    line.count = count;
    line.chance = (uint8_t)((uint16_t)SHOP_DRAW(rng, ADD_CHANCE_SPAN) + ADD_CHANCE_BASE);
    line.minimum = 0;
    world_inv_item_write(&line, rec);
    file_seek(f, 0, SHOP_FROM_END);
    (void)file_write(f, rec, SHOP_LINE);
}

// ------------------------------------------------------------------------------------- BUY

// [DR-1.0.1 #273] T-4.2's strings under their original names with their DGROUP offsets (SF3.bin;
// CP_273 D-1); "%ld" is the title's tail (3B18).
SPACE_STRING(str_shop_mode_r, 2, "r");                                             /* 3A32 */
SPACE_STRING(str_shop_items_block, 12, "view itm mn");                             /* 3AB4 */
SPACE_STRING(str_cannot_carry_fmt, 36, "%s, YOU CANNOT CARRY ANYTHING ELSE.");     /* 3AC0 */
SPACE_STRING(str_shop_buy_inv_fmt, 9, "%s%d.inv");                                 /* 3AE4 */
SPACE_STRING(str_store_out_of_stock, 19, "STORE OUT OF STOCK");                    /* 3AED */
SPACE_STRING(str_stock_line_block, 10, "Stock STR");                               /* 3B00 */
SPACE_STRING(str_shop_buy_fmt_s, 3, "%s");                                         /* 3B0A */
SPACE_STRING(str_buy_gold_fmt, 15, "BUY - GOLD %ld");                              /* 3B0D */
SPACE_STRING(str_buystuff_btn, 9, "buystuff");                                     /* 3B1C */
SPACE_STRING(str_buy_cost, 6, "COST:");                                            /* 3B25 */
SPACE_STRING(str_no_more_in_stock, 18, "NO MORE IN STOCK.");                       /* 3B2B */
SPACE_STRING(str_buy_count_fmt, 6, "%dx%s");                                       /* 3B3D */
SPACE_STRING(str_cannot_afford_buy_fmt, 35, "%s, YOU CANNOT AFFORD TO BUY THIS."); /* 3B43 */
SPACE_STRING(str_select_shopper, 30, "SELECT PLAYER TO GO SHOPPING.");             /* 3B66 */
SPACE_STRING(str_store_base, 4, "str");                                            /* 3B84 */
SPACE_STRING(str_select_seller, 23, "SELECT PLAYER TO SELL.");                     /* 3B88 */

// The cost's "%ld", the title's tail (the original's str_buy_gold_fmt + 0Bh).
enum { BUY_LD_AT = 11 };
_Static_assert(sizeof str_buy_gold_fmt - BUY_LD_AT == 4, "3B18: \"%ld\"");

// CP_273 F-2-F-12's literals: the lines' cap and the rows; the blocks' sizes; the box, its fill,
// frame and mark; the title; the slider and the list with their records; the controls' ids; the
// buttons' colour; COST's label, box and value; the prices' fixed point, the 1,000,000 split, the
// line of 4000 and the percent; the error codes; the passthrough, the events; the officers, the
// item slots, a name's bytes; the actions.
enum {
    BUY_LINES = 50,
    BUY_NAME_BLOCK = 0x23,
    BUY_ITEMS_BLOCK = 0x880,
    BUY_X = 0xB5,
    BUY_Y = 0x20,
    BUY_W = 0x84,
    BUY_H = 0x6B,
    BUY_FILL = 0x27,
    BUY_FRAME_TOP_RIGHT = 0x3E,
    BUY_FRAME_BOTTOM_LEFT = 0x24,
    BUY_MARK = 2,
    BUY_TITLE_W = 0x82,
    BUY_TITLE_DX = -1,
    BUY_TITLE_DY = 3,
    BUY_BOX_COLOR = 0x20,
    BUY_SLIDER_MAX = 0x3F,
    BUY_SLIDER_PAGE = 8,
    BUY_SLIDER_DX = 0x6F,
    BUY_CONTROL_DY = 0x0A,
    BUY_SLIDER_W = 0x0F,
    BUY_CONTROL_H = 0x40,
    BUY_SLIDER_FACE = 2,
    BUY_SLIDER_FLAGS = 5,
    BUY_TYPE_BUTTON = 1,
    BUY_TYPE_SLIDER = 2,
    BUY_TYPE_LIST = 4,
    BUY_LIST_DX = 4,
    BUY_LIST_W = 0x64,
    BUY_LIST_COLOR = 0x1E,
    BUY_LIST_MARKED = 1,
    BUY_LIST_CURRENT = 0x14,
    BUY_LIST_CURRENT_MARKED = 4,
    BUY_LIST_BAR = 0x1E,
    BUY_LIST_FONT = 1,
    BUY_ROW_PAD = 2,
    BUY_ID_ADD = 0x14,
    BUY_ID_SUB = 0x15,
    BUY_ID_EXIT = 0x16,
    BUY_ID_OK = 0x17,
    BUY_ID_LIST = 0x3E9,
    BUY_ID_SLIDER = 0x3EA,
    BUY_BUTTON_COLOR = 0x20,
    BUY_COST_DY = 0x50,
    BUY_COST_LABEL = 0x0F,
    BUY_COST_X1 = 0x1E,
    BUY_COST_X2 = 0x78,
    BUY_COST_Y1 = 0x4D,
    BUY_COST_Y2 = 0x54,
    BUY_COST_VALUE_DX = 0x22,
    BUY_COST_VALUE = 0x0B,
    BUY_FIX_SHIFT = 12,
    BUY_LINE = 4000,
    BUY_PERCENT = 100,
    BUY_ERR_NO_FILE = 0x1EA,
    BUY_ERR_BUYSTUFF = 0x28D,
    BUY_ERR_ITEMS_BLOCK = 0x13C,
    BUY_PASSTHROUGH = 7,
    BUY_KEY_ESC = 0x1B,
    BUY_EV_RIGHT_RELEASE = 4,
    BUY_OFFICERS = 10,
    BUY_ITEM_SLOTS = 16,
    BUY_ACTION_BUY = 1,
    BUY_ACTION_SELL = 2
};
static const int32_t BUY_DEAR = 1000000;
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == BUY_OFFICERS, "crew");
_Static_assert(BUY_ITEM_SLOTS *ITEM_SIZE == BUY_ITEMS_BLOCK, "880h: a member's 16 items");
_Static_assert(sizeof((CARGO *)NULL)->name == 31 && sizeof((ITEM *)NULL)->name == 31,
               "a name's 31 bytes");
_Static_assert(sizeof((CARGO *)NULL)->port_percent / sizeof((CARGO *)NULL)->port_percent[0] == 6,
               "port_percent: 6 words");

// The list markable (state bit 0); the slider's drag bit (state bit 0).
#define BUY_LIST_MARKABLE 0x0001u
#define BUY_SLIDER_DRAGGING 0x0001u

// BUY on shop_buy's stack (CP_273 D-2): the stock file, its header and its lines read (16-bit, at
// most 50), the rows listed (k, the original's DI); per row its id, kind, count chosen, stock (the
// count's low byte), price, mark word, name block and file line (GD:PD-46); the done word, the row
// the last pass ended on, the pass's code, the buy word (the original's SI at the end), the member;
// the CARGO and ITEM records kept across the lines (the original's one local each); the scale,
// the records and controls, BUYSTUFF, one event and one result kept across the passes.
typedef struct BuyBox {
    FILEOBJ *f;
    INV_HEADER header;
    int16_t lines, k;
    int16_t ids[BUY_LINES];
    uint8_t kinds[BUY_LINES];
    uint8_t counts[BUY_LINES];
    uint8_t stock[BUY_LINES];
    int32_t prices[BUY_LINES];
    int16_t marks[BUY_LINES];
    char *names[BUY_LINES];
    int16_t file_lines[BUY_LINES];
    int16_t done, code, buy, member;
    int32_t last; // [DR-1.0.1 #275] a row (CP_275 D-16)
    CARGO cargo;
    ITEM item;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
    RECT cost;
} BuyBox;

// CP_273 F-4 (sf3_cargo.c's helpers): a 32-bit pattern signed; LXMUL@ (the low 32 bits), LXLSH@ by
// 12, LDIV@ (truncating) and LXRSH@ by 12 (arithmetic); a 32-bit add (add/adc).
static int32_t shop_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t shop_mul(int32_t a, int32_t b) { return shop_s32((uint32_t)a * (uint32_t)b); }

static int32_t shop_add(int32_t a, int32_t b) { return shop_s32((uint32_t)a + (uint32_t)b); }

static int32_t shop_shl12(int32_t v) { return shop_s32((uint32_t)v << BUY_FIX_SHIFT); }

static int32_t shop_ldiv(int32_t a, int32_t b)
{
    return shop_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

static int32_t shop_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t fill = (u & 0x80000000u) != 0u ? ~(0xFFFFFFFFu >> BUY_FIX_SHIFT) : 0u;
    return shop_s32((u >> BUY_FIX_SHIFT) | fill);
}

// x + d in 16 bits, as the original's coordinates.
static int16_t shop_at(int16_t x, int32_t d)
{
    return shop_s16((uint16_t)(uint32_t)((int32_t)x + d));
}

// CP_273 F-13 (c): the member's record; a member outside 0-9, which the original read past the
// crew, is FATAL_PORT before the read (the callers give 0-9).
static CHARACTER *shop_member(int16_t member, const char *fn)
{
    if (member < 0 || member >= BUY_OFFICERS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &g_party.crew[member];
}

// g_sprintf_buf formatted with the member's name (its 26 bytes NUL-ended, sf3_town.c's) and shown
// in 20h.
static void shop_box_name(const char *fmt, const CHARACTER *c)
{
    char name[sizeof c->name + 1];
    memcpy(name, c->name, sizeof c->name);
    name[sizeof c->name] = '\0';
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, name);
    gui_message_box(g_sprintf_buf, BUY_BOX_COLOR, 0, 0);
}

// Original: SF3 shop_buy_items (OVL28:083B). CP_273 F-12: the member's 16 items read into a block
// "view itm mn" (error_exit 13Ch for none); for i from 0 while i < lines (signed) with counts[i]
// not 0: the first of the 16 with id 0; none: "%s, YOU CANNOT CARRY ANYTHING ELSE." in 20h, the
// counts of this line and every later one 0, the loop's end; else the gold less prices[i] x
// counts[i] (32 bits, wrapping), item_read(ids[i]) into one record kept across the lines, its
// quantity the low byte of quantity x counts[i] (one stack, GD:RL-1), flags bit 0, the slot the
// item. Then the items written back and the block freed. FATAL_PORT "shop_buy_items" for a member
// outside 0-9 before its items' read (CP_273 F-13 (c)).
void shop_buy_items(int16_t *ids, uint8_t *counts, int32_t *prices, int16_t member, int16_t lines)
{
    SJ_TRACE_FN();
    ITEM *items = mem_alloc(str_shop_items_block, BUY_ITEMS_BLOCK);
    if (items == NULL) {
        error_exit(BUY_ERR_ITEMS_BLOCK);
    }
    // [DR-1.0.1 #273] The member checked before its items' read, which the original made at
    // member x 880h of DEFAULT.PIM for any member (review cycle 1, note 4).
    CHARACTER *c = shop_member(member, "shop_buy_items");
    crew_items_read(items, member);
    ITEM item;
    memset(&item, 0, sizeof item);
    for (int16_t i = 0; i < lines; i++) {
        if (counts[i] == 0) {
            continue;
        }
        ITEM *slot = NULL;
        for (int16_t s = 0; s < BUY_ITEM_SLOTS; s++) {
            if (items[s].id == 0) {
                slot = &items[s];
                break;
            }
        }
        if (slot == NULL) {
            shop_box_name(str_cannot_carry_fmt, c);
            for (; i < lines; i++) {
                counts[i] = 0;
            }
            break;
        }
        c->gold = shop_s32((uint32_t)c->gold - (uint32_t)shop_mul(prices[i], counts[i]));
        item_read(ids[i], &item);
        item.quantity = shop_s8((uint8_t)((uint32_t)(uint8_t)item.quantity * counts[i]));
        item.flags |= 1u;
        *slot = item;
    }
    crew_items_write(items, member);
    mem_free(items, NULL);
}

// [DR-1.0.1 #274] ------------------------------------------------------------- the cargo purchase

// T-4.3's strings under their original names with their DGROUP offsets (SF3.bin; CP_274 D-1); the
// mode "r" (3A32) is str_shop_mode_r. [DR-1.0.1 #279] "OUT OF CARGO SPACE." (3A34) is
// space_internal.h's: sf3_trade.c reads it too (CP_279 D-2).
SPACE_STRING(str_shipw_swd, 10, "shipw.swd");                                   /* 3A28 */
SPACE_STRING(str_shop_buy_default_crg, 12, "default.crg");                      /* 3A48 */
SPACE_STRING(str_helm_to_hold, 32, "PUTTING NEW HELM IN CARGO HOLD.");          /* 3A54 */
SPACE_STRING(str_weapon_to_hold, 39, "PUTTING NEW SHIP WEAPON IN CARGO HOLD."); /* 3A74 */
SPACE_STRING(str_sell_old_hull_first, 25, "MUST SELL OLD HULL FIRST");          /* 3A9B */

// CP_274 F-1-F-6's literals: the kinds, the weapon slots, the sold hull's type, EASY's speed and
// the reverse cap, the first ship weapon (GD:PD-49), the coordinates' span, a count word's most
// lines (GD:PD-82), the boxes' colour, the template's error code and the weapon's "fire" flag.
enum {
    CARGO_GOODS = 1,
    CARGO_CRATED = 2,
    CARGO_HELM = 3,
    CARGO_WEAPON = 4,
    CARGO_HULL = 5,
    CARGO_SLOTS = 10,
    CARGO_HULL_SOLD = 0xFF,
    CARGO_EASY_SPEED = 8,
    CARGO_REVERSE_MAX = 2,
    CARGO_FIRST_WEAPON = 50,
    CARGO_SLOT_SPAN = 15,
    CARGO_HOLD_MOST = 0x7FFF,
    CARGO_BOX_COLOR = 0x20,
    CARGO_ERR_SHIPW = 0x96,
    CARGO_FLAG_FIRE = 0x40
};
_Static_assert(sizeof((SHIP *)NULL)->slots / sizeof((SHIP *)NULL)->slots[0] == CARGO_SLOTS,
               "ten weapon slots");
_Static_assert(sizeof((SF3_GAME *)NULL)->weapons / sizeof((SF3_GAME *)NULL)->weapons[0] ==
                   CARGO_SLOTS,
               "ten weapons");
_Static_assert(sizeof((SHIP *)NULL)->name == 31, "a ship's name: 31 bytes");

// TA-1.0.1.9 §4.5, AD-6 (CP_274 D-2), port-only, no trace: DEFAULT.CRG's count word, signed; 0
// for a missing file or a read of fewer than 2 bytes.
int16_t space_hold_count(void)
{
    FILEOBJ *f = file_open(str_shop_buy_default_crg, str_shop_mode_r);
    if (f == NULL) {
        return 0;
    }
    uint8_t word[2];
    int16_t count = 0;
    if (file_read(f, word, sizeof word) == sizeof word) {
        count = shop_s16((uint16_t)((uint32_t)word[0] | (uint32_t)word[1] << 8));
    }
    file_close(f);
    return count;
}

// The first of the World's ship's slots 0-9 whose item is 0; 10 for none (the original's scan).
static int16_t cargo_free_slot(void)
{
    int16_t slot = 0;
    while (slot < CARGO_SLOTS && g_world.game.ship.slots[slot].item != 0) {
        slot++;
    }
    return slot;
}

// [DR-1.0.1 #274] GD:PD-82, TA-1.0.1.9 §4.5, AD-6: a line of kind would append a hold record:
// goods and crated (1, 2), a helm with one installed (3), a weapon with no empty slot (4).
static bool cargo_appends(uint8_t kind)
{
    switch (kind) {
    case CARGO_GOODS:
    case CARGO_CRATED:
        return true;
    case CARGO_HELM:
        return g_world.game.ship.helm != 0;
    case CARGO_WEAPON:
        return cargo_free_slot() == CARGO_SLOTS;
    default:
        return false;
    }
}

// The member's gold less v, 32 bits wrapping (sub/sbb). FATAL_PORT "shop_buy_cargo" for a member
// outside 0-9, whose gold the original wrote past the crew, before the write (CP_274 F-6 (c)).
static void cargo_pay(int16_t member, int32_t v)
{
    CHARACTER *c = shop_member(member, "shop_buy_cargo");
    c->gold = shop_s32((uint32_t)c->gold - (uint32_t)v);
}

// CP_274 F-2: after a new helm or hull, the World's ship rated with penalty 0 (EASY: speed at least
// 8, signed); a hull's crew rated too (EASY: maneuver 0); reverse_speed_max the speed up to 2
// (signed bytes).
static void cargo_ship_update(bool hull)
{
    SHIP *ship = &g_world.game.ship;
    ship_speed_update(&g_party, ship, 0, &g_rand);
    if (g_prefs.difficulty == 0 && shop_s8(ship->speed) < CARGO_EASY_SPEED) {
        ship->speed = CARGO_EASY_SPEED;
    }
    if (hull) {
        ship_crew_update(&g_world, &g_party, ship, 0);
        if (g_prefs.difficulty == 0) {
            ship->maneuver = 0;
        }
    }
    int8_t speed = shop_s8(ship->speed);
    g_world.dgroup.reverse_speed_max =
        (int16_t)(speed > CARGO_REVERSE_MAX ? CARGO_REVERSE_MAX : speed);
}

// Original: SF3 ship_hull_replace (OVL28:019A). CP_274 F-5, D-8: SHIPS.SHI record type + 1
// (16-bit) read into a zeroed ship, OFFSET.DAT and YOFFSET.DAT loaded for it; hull = hull_max,
// maneuver_base = maneuver; the old name copied over the record's up to and with its NUL (the
// record's bytes after it stay); helm, crew, the ten slots, party, cargo_load, weapons and the
// port-only weapons_items kept from w's ship; then w's ship is the record. No draw. FATAL_PORT
// "ship_hull_replace" for a name without a NUL in its 31 bytes, which the original's strcpy read
// past, before the read (CP_274 F-6 (c)).
void ship_hull_replace(World *w, int16_t type)
{
    SJ_TRACE_FN();
    SHIP *old = &w->game.ship;
    const char *nul = memchr(old->name, '\0', sizeof old->name);
    if (nul == NULL) {
        proc_fatal(FATAL_PORT, 0, "ship_hull_replace");
    }
    int16_t t = shop_s16((uint16_t)((uint16_t)type + 1u));
    SHIP ship;
    memset(&ship, 0, sizeof ship);
    ship_read(t, &ship);
    ship_offsets_load(t);
    ship_yoffsets_load(t);
    ship.hull = ship.hull_max;
    ship.maneuver_base = ship.maneuver;
    memcpy(ship.name, old->name, (size_t)(nul - old->name) + 1u);
    ship.helm = old->helm;
    ship.crew = old->crew;
    memcpy(ship.slots, old->slots, sizeof ship.slots);
    ship.party = old->party;
    ship.cargo_load = old->cargo_load;
    ship.weapons = old->weapons;
    ship.weapons_items = old->weapons_items;
    *old = ship;
}

// Original: SF3 ship_slot_template_read (OVL28:0274). CP_274 F-4, D-7: SHIPW.SWD opened "r"
// (error_exit 96h for none, behind C2's FATAL_FILE), its record read over *slot (a short read keeps
// the rest); then x and y in turn, each r15 when r100 is below 50 (signed), else -r15: four draws
// on rng. Returns 0. FATAL_PORT "ship_slot_template_read" for an id below 50, before the open
// (CP_274 F-6 (c)); an id past the file reads nothing, as the original's for every id.
// [DR-1.0.1 #274] GD:PD-49, TA-1.0.1.9 §4.5: the record is id - 50, the bought weapon's own; the
// original read record id, past the file's ten.
int16_t ship_slot_template_read(SHIP_SLOT *slot, int16_t id, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (id < CARGO_FIRST_WEAPON) {
        proc_fatal(FATAL_PORT, 0, "ship_slot_template_read");
    }
    FILEOBJ *f = file_open(str_shipw_swd, str_shop_mode_r);
    if (f == NULL) {
        error_exit(CARGO_ERR_SHIPW);
    }
    file_seek(f, ((int32_t)id - CARGO_FIRST_WEAPON) * SHIP_SLOT_SIZE, SHOP_FROM_START);
    uint8_t rec[SHIP_SLOT_SIZE];
    world_ship_slot_write(slot, rec);
    (void)file_read(f, rec, SHIP_SLOT_SIZE);
    world_ship_slot_read(rec, slot);
    if (SHOP_DRAW(rng, PERCENT) < HALF) {
        slot->x = SHOP_DRAW(rng, CARGO_SLOT_SPAN);
    } else {
        slot->x = shop_s16((uint16_t)(0u - (uint16_t)SHOP_DRAW(rng, CARGO_SLOT_SPAN)));
    }
    if (SHOP_DRAW(rng, PERCENT) < HALF) {
        slot->y = SHOP_DRAW(rng, CARGO_SLOT_SPAN);
    } else {
        slot->y = shop_s16((uint16_t)(0u - (uint16_t)SHOP_DRAW(rng, CARGO_SLOT_SPAN)));
    }
    file_close(f);
    return 0;
}

// Original: SF3 ship_weapon_install (OVL28:03F3). CP_274 F-3, D-6: ITEMS.ITM record item read into
// w's weapons[slot] (fired -10), the slot's item set, the weapon's flags bit 6, its ac_magic its
// durability's byte; the slot's template read on rng (4 draws); weapon_count + 1 (a byte);
// party's gunners + the slot's crew (16-bit), spare_crew less it, 0 when the crew is above it
// (signed). FATAL_PORT "ship_weapon_install" for a slot outside 0-9 before its access (CP_274 F-6
// (c)).
void ship_weapon_install(World *w, PARTY *party, int16_t item, int16_t slot, BorlandRand *rng)
{
    SJ_TRACE_FN();
    if (slot < 0 || slot >= CARGO_SLOTS) {
        proc_fatal(FATAL_PORT, 0, "ship_weapon_install");
    }
    ITEM *weapon = &w->game.weapons[slot];
    SHIP_SLOT *s = &w->game.ship.slots[slot];
    item_read(item, weapon);
    s->item = item;
    weapon->flags |= CARGO_FLAG_FIRE;
    weapon->ac_magic = shop_s8(weapon->durability);
    (void)ship_slot_template_read(s, item, rng);
    w->game.weapon_count = (uint8_t)(w->game.weapon_count + 1u);
    party->gunners = shop_s16((uint16_t)((uint16_t)party->gunners + (uint16_t)s->crew));
    if (s->crew > party->spare_crew) {
        party->spare_crew = 0;
    } else {
        party->spare_crew = shop_s16((uint16_t)((uint16_t)party->spare_crew - (uint16_t)s->crew));
    }
}

// Original: SF3 shop_buy_cargo (OVL28:04E1). CP_274 F-1, F-2, D-3: ship_cargo_space_free first
// (cargo_load; the space the original computed from it is never read). For i from 0 while i <
// lines (signed), a line with counts[i] not 0: CARGO.CRG record ids[i] into one record kept across
// the lines (zeroed once: CP_274 F-6 (d)); a record of a kind other than 5 weighs amount x
// counts[i] (16-bit), the record's amount. Then by kinds[i]: 1, 2 pay prices[i] x counts[i] (32-bit
// wrap) and the record to DEFAULT.CRG; 3 pays the same, then a helm installed puts the record in
// the hold ("PUTTING NEW HELM IN CARGO HOLD."), else the helm is the record's (GD:PD-50) and the
// ship rated; 4 pays prices[i] once, then the first empty slot gets the weapon, none the hold
// ("PUTTING NEW SHIP WEAPON IN CARGO HOLD."); 5 with our hull sold (type FFh) pays once, replaces
// the hull by the record's id and rates the ship, else "MUST SELL OLD HULL FIRST", unpaid; any
// other kind nothing. The boxes 20h at (0, 0).
void shop_buy_cargo(int16_t *ids, uint8_t *kinds, uint8_t *counts, int32_t *prices, int16_t member,
                    int16_t lines)
{
    SJ_TRACE_FN();
    (void)ship_cargo_space_free(&g_world);
    SHIP *ship = &g_world.game.ship;
    CARGO cargo;
    memset(&cargo, 0, sizeof cargo);
    for (int16_t i = 0; i < lines; i++) {
        if (counts[i] == 0) {
            continue;
        }
        cargo_read(ids[i], &cargo);
        if (cargo.kind != CARGO_HULL) {
            uint16_t weight = (uint16_t)((uint32_t)cargo.amount * counts[i]);
            // [DR-1.0.1 #274] GD:PD-82, TA-1.0.1.9 §4.5, AD-6: at the original's hold test, which
            // never failed, a line that would append to a hold of 32,767 lines takes the
            // original's unreached branch: the box, the counts from this line on 0, the return.
            if (cargo_appends(kinds[i]) && space_hold_count() == CARGO_HOLD_MOST) {
                gui_message_box(str_shop_out_of_space, CARGO_BOX_COLOR, 0, 0);
                for (int16_t j = i; j < lines; j++) {
                    counts[j] = 0;
                }
                return;
            }
            cargo.amount = weight;
        }
        switch (kinds[i]) {
        case CARGO_GOODS:
        case CARGO_CRATED:
            cargo_pay(member, shop_mul(prices[i], counts[i]));
            cargo_file_append(&cargo, str_shop_buy_default_crg);
            break;
        case CARGO_HELM:
            cargo_pay(member, shop_mul(prices[i], counts[i]));
            if (ship->helm != 0) {
                cargo_file_append(&cargo, str_shop_buy_default_crg);
                gui_message_box(str_helm_to_hold, CARGO_BOX_COLOR, 0, 0);
            } else {
                // [DR-1.0.1 #274] GD:PD-50, TA-1.0.1.9 §4.5: the helm type is the record's id;
                // the original stored its item (181-185), no helm type.
                ship->helm = (uint8_t)(uint16_t)cargo.id;
                cargo_ship_update(false);
            }
            break;
        case CARGO_WEAPON: {
            cargo_pay(member, prices[i]);
            int16_t slot = cargo_free_slot();
            if (slot == CARGO_SLOTS) {
                cargo_file_append(&cargo, str_shop_buy_default_crg);
                gui_message_box(str_weapon_to_hold, CARGO_BOX_COLOR, 0, 0);
            } else {
                ship_weapon_install(&g_world, &g_party, cargo.item, slot, &g_rand);
            }
            break;
        }
        case CARGO_HULL:
            if (ship->type == CARGO_HULL_SOLD) {
                cargo_pay(member, prices[i]);
                ship_hull_replace(&g_world, cargo.id);
                cargo_ship_update(true);
            } else {
                gui_message_box(str_sell_old_hull_first, CARGO_BOX_COLOR, 0, 0);
            }
            break;
        default:
            break;
        }
    }
}

// CP_273 F-13 (c): a name of 31 bytes copied with "%s" into its 35-byte block; a name without a
// NUL, which the original's "%s" read past into the next field, is FATAL_PORT before the write.
static void buy_name(char *block, const char name[31])
{
    if (memchr(name, '\0', 31) == NULL) {
        proc_fatal(FATAL_PORT, 0, "shop_buy");
    }
    snprintf(block, BUY_NAME_BLOCK, str_shop_buy_fmt_s, name);
}

// CP_273 F-4: a line's price. Cargo: below 1,000,000 (signed) (((amount << 12) / 4000) x price) >>
// 12, else (price / 4000) x amount (the amount zero-extended); items: price x the quantity's signed
// byte. Then the port's percent (the CARGO record of the id, the word of dock_port_slot, signed)
// when not 0: + (v x pct) / 100. 32 bits wrapping, the divisions truncating. FATAL_PORT "shop_buy"
// for a dock_port_slot above 5, which read past port_percent, before the read (CP_273 F-13 (c)).
// [DR-1.0.1 #275] The cargo value and the percent are shop_cargo_value and shop_percent, which
// SELL shares (CP_275 D-2).
static int32_t shop_cargo_value(const CARGO *rec)
{
    if (rec->price < BUY_DEAR) {
        return shop_sar12(
            shop_mul(shop_ldiv(shop_shl12((int32_t)rec->amount), BUY_LINE), rec->price));
    }
    return shop_mul(shop_ldiv(rec->price, BUY_LINE), (int32_t)rec->amount);
}

// [DR-1.0.1 #275] v with rec's percent at the port slot slot (signed word) when not 0: + (v x pct)
// / 100, 32 bits wrapping. FATAL_PORT fn for a slot above 5, before the read (CP_275 D-2).
static int32_t shop_percent(int32_t v, const CARGO *rec, uint8_t slot, const char *fn)
{
    if (slot >= sizeof rec->port_percent / sizeof rec->port_percent[0]) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t pct = rec->port_percent[slot];
    if (pct != 0) {
        v = shop_add(v, shop_ldiv(shop_mul(v, pct), BUY_PERCENT));
    }
    return v;
}

static int32_t buy_price(const BuyBox *b)
{
    int32_t v;
    if (b->header.items != 0) {
        v = shop_mul(b->item.price, (int32_t)b->item.quantity);
    } else {
        v = shop_cargo_value(&b->cargo); // [DR-1.0.1 #275] CP_275 D-2
    }
    return shop_percent(v, &b->cargo, g_world.dgroup.dock_port_slot, "shop_buy");
}

// CP_273 F-3: the list from the lines 0 to lines - 1: each read whole (inv_item_read's result
// unread), its CARGO.CRG record read for both kinds; a count not 0 (signed: a negative count is
// listed) lists the line: an items shop reads the item first; the id, a 35-byte block "Stock STR"
// (FATAL_PORT "shop_buy" for none, CP_273 F-13 (a)), the price, the kind (items 0), the stock (the
// count's low byte), the count 0, the name ("%s" of the cargo's or the item's), the mark 0 and
// the file line (GD:PD-46).
static void buy_list(BuyBox *b)
{
    INV_ITEM line;
    for (int16_t i = 0; i < b->lines; i++) {
        (void)inv_item_read(&line, i, b->f);
        cargo_read(line.id, &b->cargo);
        if (line.count == 0) {
            continue;
        }
        int16_t k = b->k;
        if (b->header.items != 0) {
            item_read(line.id, &b->item);
        }
        b->ids[k] = line.id;
        b->names[k] = mem_alloc(str_stock_line_block, BUY_NAME_BLOCK);
        if (b->names[k] == NULL) {
            proc_fatal(FATAL_PORT, 0, "shop_buy");
        }
        b->prices[k] = buy_price(b);
        b->kinds[k] = b->header.items != 0 ? 0 : b->cargo.kind;
        b->stock[k] = (uint8_t)(uint16_t)line.count;
        b->counts[k] = 0;
        buy_name(b->names[k], b->header.items != 0 ? b->item.name : b->cargo.name);
        b->marks[k] = 0;
        // [DR-1.0.1 #273] GD:PD-46, TA-1.0.1.9 §4.5, AD-7: the listed line's file index.
        b->file_lines[k] = i;
        b->k = (int16_t)(k + 1);
    }
}

// CP_273 F-5: the panel: redrawn, the box (B5h, 20h)-(138h, 8Ah) filled in 27h, framed in 3Eh/24h,
// marked 2 px wider; "BUY - GOLD %ld" of the member's gold titled 82h wide at (B4h, 23h); the
// slider (0-3Fh, page 8, scaled to the rows) at (124h, 2Ah) 0Fh x 40h in the face colour + 2, flags
// 5; BUYSTUFF placed by (B5h, 20h) with its colour 20h (the original also zeroed the record's word
// +12h, which GUI_BUTTON has no field for: CP_237 F-2); the markable list in the normal font at
// (B9h, 2Ah) 64h x 40h in 27h, its colours 1Eh, 1, 14h, 4, bar 1Eh, font 1; chained list, slider,
// BUYSTUFF; the controls drawn, "COST:" at (B9h, 70h) in 0Fh. FATAL_PORT "shop_buy" for a member
// outside 0-9 before its gold's read, and for a BUYSTUFF control that is no button or has no
// record, through which the original wrote its colour, before the write (cargo_box's rule).
// error_exit 28Dh for no BUYSTUFF (btn_load never gives NULL).
static void buy_panel(BuyBox *b)
{
    button_panel_redraw();
    RECT r = {BUY_X, BUY_Y, BUY_X + BUY_W - 1, BUY_Y + BUY_H - 1};
    gfx_set_color(BUY_FILL);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = BUY_X;
    frame.y = BUY_Y;
    frame.w = BUY_W;
    frame.h = BUY_H;
    gui_draw_frame(&frame, BUY_FRAME_TOP_RIGHT, BUY_FRAME_BOTTOM_LEFT, 1);
    r.x1 = (int16_t)(r.x1 - BUY_MARK);
    r.y1 = (int16_t)(r.y1 - BUY_MARK);
    r.x2 = (int16_t)(r.x2 + BUY_MARK);
    r.y2 = (int16_t)(r.y2 + BUY_MARK);
    drawbuf_mark_dirty(&r);
    const CHARACTER *c = shop_member(b->member, "shop_buy");
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_buy_gold_fmt, (long)c->gold);
    gui_draw_title(BUY_TITLE_W, BUY_X + BUY_TITLE_DX, BUY_Y + BUY_TITLE_DY, g_sprintf_buf);

    b->slider_rec.min = 0;
    b->slider_rec.max = BUY_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = BUY_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->k, &b->slider_rec);
    b->slider.id = BUY_ID_SLIDER;
    b->slider.type = BUY_TYPE_SLIDER;
    b->slider.x = BUY_X + BUY_SLIDER_DX;
    b->slider.y = BUY_Y + BUY_CONTROL_DY;
    b->slider.w = BUY_SLIDER_W;
    b->slider.h = BUY_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + BUY_SLIDER_FACE);
    b->slider.flags |= BUY_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;
    b->buttons = btn_load(str_buystuff_btn);
    if (b->buttons == NULL) {
        error_exit(BUY_ERR_BUYSTUFF);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != BUY_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "shop_buy");
        }
        ((GUI_BUTTON *)g->data)->color = BUY_BUTTON_COLOR;
        g->x = shop_at(g->x, BUY_X);
        g->y = shop_at(g->y, BUY_Y);
    }

    b->list_rec.color = BUY_LIST_COLOR;
    b->list_rec.color_marked = BUY_LIST_MARKED;
    b->list_rec.color_current = BUY_LIST_CURRENT;
    b->list_rec.color_current_marked = BUY_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = BUY_LIST_BAR;
    b->list_rec.font = BUY_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + BUY_ROW_PAD);
    b->list_rec.count = b->k;
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = b->marks;
    b->list_rec.items = b->names;
    b->list.id = BUY_ID_LIST;
    b->list.type = BUY_TYPE_LIST;
    b->list.x = BUY_X + BUY_LIST_DX;
    b->list.y = BUY_Y + BUY_CONTROL_DY;
    b->list.w = BUY_LIST_W;
    b->list.h = BUY_CONTROL_H;
    b->list.state |= BUY_LIST_MARKABLE;
    b->list.flags = 0;
    b->list.color = BUY_FILL;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
    gui_draw_controls(&b->list);
    text_draw_shadowed(BUY_X + BUY_LIST_DX, BUY_Y + BUY_COST_DY, BUY_COST_LABEL, str_buy_cost);
    b->cost.x1 = BUY_X + BUY_COST_X1;
    b->cost.x2 = BUY_X + BUY_COST_X2;
    b->cost.y1 = BUY_Y + BUY_COST_Y1;
    b->cost.y2 = BUY_Y + BUY_COST_Y2;
}

// CP_273 F-8, F-9: row r's name again from its stripped text in g_sprintf_buf: "%dx%s" of its count
// when above 1 (unsigned), else "%s"; then the list drawn.
// [DR-1.0.1 #275] r a row (CP_275 D-16).
static void buy_rename(BuyBox *b, int32_t r)
{
    if (b->counts[r] > 1) {
        snprintf(b->names[r], BUY_NAME_BLOCK, str_buy_count_fmt, (int)b->counts[r], g_sprintf_buf);
    } else {
        snprintf(b->names[r], BUY_NAME_BLOCK, str_shop_buy_fmt_s, g_sprintf_buf);
    }
    gui_list_draw(&b->list);
}

// CP_273 F-7: OK: the sum (32 bits, wrapping) over the rows with a mark of price x count (zero-
// extended); gold (signed) at least the sum: done, bought; else "%s, YOU CANNOT AFFORD TO BUY
// THIS." of the member's name in 20h and the dispatcher reset with the list.
static void buy_ok(BuyBox *b)
{
    int32_t sum = 0;
    for (int16_t i = 0; i < b->k; i++) {
        if (b->marks[i] != 0) {
            sum = shop_add(sum, shop_mul(b->prices[i], b->counts[i]));
        }
    }
    const CHARACTER *c = shop_member(b->member, "shop_buy");
    if (c->gold >= sum) {
        b->done = 1;
        b->buy = 1;
        return;
    }
    shop_box_name(str_cannot_afford_buy_fmt, c);
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_273 F-8: ADD on the current row: its count at its stock (bytes): "NO MORE IN STOCK." in 20h
// and the dispatcher reset with the list; else the name stripped, the count one more (a byte), the
// row marked, the name again.
static void buy_add(BuyBox *b)
{
    int32_t r = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    if (b->counts[r] == b->stock[r]) {
        gui_message_box(str_no_more_in_stock, BUY_BOX_COLOR, 0, 0);
        (void)gui_dispatch(&b->list, NULL, NULL, -1);
        return;
    }
    (void)list_name_strip_count(b->names[r], g_sprintf_buf);
    b->counts[r] = (uint8_t)(b->counts[r] + 1u);
    b->marks[r] = 1;
    buy_rename(b, r);
}

// CP_273 F-9: SUB on the current row: the name stripped first; a count of 0 nothing more; else the
// count one less, the mark the count not 0, the name again.
static void buy_sub(BuyBox *b)
{
    int32_t r = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    // [DR-1.0.1 #273] GD:PD-85, TA-1.0.1.9 §4.5, AD-15 (CP_273 D-13): SUB acts only on a listed row
    // (current below the rows listed); on the empty list, where the original stripped names[0],
    // never written, it does nothing at all.
    if (r >= b->k) {
        return;
    }
    (void)list_name_strip_count(b->names[r], g_sprintf_buf);
    if (b->counts[r] == 0) {
        return;
    }
    b->counts[r] = (uint8_t)(b->counts[r] - 1u);
    b->marks[r] = (int16_t)(b->counts[r] != 0);
    buy_rename(b, r);
}

// CP_273 F-10: the list's result: the current row's mark its count not 0, and the row above's too
// unless current is 0; the list drawn.
static void buy_list_result(BuyBox *b)
{
    int32_t r = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    b->marks[r] = (int16_t)(b->counts[r] != 0);
    if (r != 0) {
        b->marks[r - 1] = (int16_t)(b->counts[r - 1] != 0);
    }
    gui_list_draw(&b->list);
}

// CP_273 F-10: the slider, cargo_slider's path: not dragged, the list follows the knob; dragged, an
// event (its result unread), the slider's handler and the list following until the drag ends, then
// the dispatcher reset with the list.
static void buy_slider(BuyBox *b)
{
    if ((b->slider.state & BUY_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & BUY_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_273 F-6: one dispatching pass: a nonzero return takes the result by id (OK, ADD, SUB, EXIT,
// the list, the slider; any other nothing), compared as the original's unsigned word; then, the
// result not the slider's and the current row changed, the slider follows the list.
static void buy_pass(BuyBox *b)
{
    if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        switch ((uint16_t)b->res.id) {
        case BUY_ID_OK:
            buy_ok(b);
            break;
        case BUY_ID_ADD:
            buy_add(b);
            break;
        case BUY_ID_SUB:
            buy_sub(b);
            break;
        case BUY_ID_EXIT:
            b->done = 1;
            b->buy = 0;
            break;
        case BUY_ID_LIST:
            buy_list_result(b);
            break;
        case BUY_ID_SLIDER:
            buy_slider(b);
            break;
        default:
            break;
        }
    }
    if ((uint16_t)b->res.id != BUY_ID_SLIDER && b->list_rec.current != b->last) {
        gui_slider_sync(&b->scale, &b->slider, &b->list);
    }
    b->last = b->list_rec.current;
}

// CP_273 F-11: the end: bought (OK) and neither ESC nor a right release last: a cargo shop
// shop_buy_cargo, an items shop shop_buy_items, then the stock lowered at each row's file line
// (GD:PD-46). The file closed, the name blocks and BUYSTUFF freed, the panel and the screen's
// buttons redrawn.
static void buy_end(BuyBox *b)
{
    if (b->buy != 0 && b->code != BUY_KEY_ESC && b->ev.type != BUY_EV_RIGHT_RELEASE) {
        if (b->header.items == 0) {
            shop_buy_cargo(b->ids, b->kinds, b->counts, b->prices, b->member, b->k);
        } else {
            shop_buy_items(b->ids, b->counts, b->prices, b->member, b->k);
        }
        // [DR-1.0.1 #273] GD:PD-46, TA-1.0.1.9 §4.5, AD-7: each count lowers its own file line.
        (void)inv_stock_update(b->k, b->counts, b->f, 0, b->file_lines);
    }
    file_close(b->f);
    for (int16_t i = 0; i < b->k; i++) {
        mem_free(b->names[i], NULL);
    }
    gui_controls_free(b->buttons);
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
}

// CP_273 F-2: the stock file <base><number>.inv opened "r" (error_exit 1EAh for none), restocked on
// g_world and g_rand, its lines (size - 6) / 6 in 32 bits, none for a negative size, the low word.
static void buy_open(BuyBox *b, int16_t number, const char *base)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_shop_buy_inv_fmt, base, (int)number);
    b->f = file_open(g_sprintf_buf, str_shop_mode_r);
    if (b->f == NULL) {
        error_exit(BUY_ERR_NO_FILE);
    }
    inv_restock(&g_world, b->f, &g_rand);
    (void)file_seek(b->f, 0, SHOP_FROM_END);
    int32_t n = shop_s32((uint32_t)file_tell(b->f) - SHOP_HEADER);
    b->lines = n < 0 ? 0 : shop_s16((uint16_t)(uint32_t)(n / SHOP_LINE));
}

// TA-1.0.1.9 §4.5 (CP_273 F-1-F-15; D-2 to D-4, D-13): BUY for member at <base><number>.inv. The
// keyboard to the BIOS (7); the file opened and restocked; no whole line: "STORE OUT OF STOCK" in
// 20h, the file closed, the keyboard back. Else the cursor hidden, at most 50 lines, the header
// read, the list (buy_list), the panel (buy_panel), the cursor shown, the screen presented and the
// dispatcher reset with the list. Once per tick until OK buys or EXIT, ESC or a right release
// leaves (those two at once, without that pass's screen_update_end): a pass with an event or a
// held control dispatches (buy_pass); every pass that does not leave fills COST's box in 27h and
// writes the current row's price "%ld" at (D7h, 70h) in 0Bh. Then the end (buy_end) and the
// keyboard back. FATAL_PORT "shop_buy", none of which the shipped game forms, each before its
// access: a name block refused; a dock_port_slot above 5; a name without a NUL in its 31 bytes; a
// member outside 0-9; a BUYSTUFF control that is no button or has no record. error_exit 1EAh for
// no stock file, 28Dh for no BUYSTUFF. The event and the result are zeroed once (CP_273 F-13).
// Original: SF3 shop_buy (OVL28:0C29)
void shop_buy(int16_t number, char *base, int16_t member)
{
    SJ_TRACE_FN();
    BuyBox box;
    // [DR-1.0.1 #273] GD:PD-85, TA-1.0.1.9 §4.5, AD-15 (CP_273 D-2, D-13): the list arrays are
    // zero before the list loop, so the empty list's steps meet names[0] NULL ("None" in the list's
    // colour), prices[0] 0 (COST "0") and counts[0] equal to stock[0] (ADD's box).
    memset(&box, 0, sizeof box);
    BuyBox *b = &box;
    b->member = member;
    (void)kbd_set_passthrough(BUY_PASSTHROUGH);
    buy_open(b, number, base);
    if (b->lines == 0) {
        gui_message_box(str_store_out_of_stock, BUY_BOX_COLOR, 0, 0);
        file_close(b->f);
        (void)kbd_set_passthrough(0);
        return;
    }
    mouse_hide();
    if (b->lines > BUY_LINES) {
        b->lines = BUY_LINES;
    }
    (void)inv_header_read(&b->header, b->f);
    buy_list(b);
    buy_panel(b);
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
            if (b->code == BUY_KEY_ESC || b->ev.type == BUY_EV_RIGHT_RELEASE) {
                break; // straight to the end, without this pass's screen_update_end
            }
        }
        if (b->code != 0 || g_gui_state != 0) {
            buy_pass(b);
        }
        gfx_set_color(BUY_FILL);
        gfx_fill_rect(&b->cost);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_buy_gold_fmt + BUY_LD_AT,
                 (long)b->prices[b->list_rec.current]);
        text_draw_shadowed(BUY_X + BUY_COST_VALUE_DX, BUY_Y + BUY_COST_DY, BUY_COST_VALUE,
                           g_sprintf_buf);
        drawbuf_mark_dirty(&b->cost);
        screen_update_end();
    }
    buy_end(b);
    (void)kbd_set_passthrough(0);
}

// Original: SF3 store_action (OVL28:1931). CP_273 F-1: action 1 BUY: crew_select("SELECT PLAYER TO
// GO SHOPPING.") and, unless ESC (-1), shop_buy(number, "str", member); 2 SELL: crew_select("SELECT
// PLAYER TO SELL.") and shop_sell alike; any other action nothing.
void store_action(int16_t action, int16_t number)
{
    SJ_TRACE_FN();
    if (action == BUY_ACTION_BUY) {
        int16_t m = crew_select(g_party.crew, str_select_shopper, 0);
        if (m != -1) {
            shop_buy(number, (char *)str_store_base, m);
        }
    } else if (action == BUY_ACTION_SELL) {
        int16_t m = crew_select(g_party.crew, str_select_seller, 0);
        if (m != -1) {
            shop_sell(number, (char *)str_store_base, m);
        }
    }
}

// [DR-1.0.1 #275] ------------------------------------------------------------------------- SELL

// T-4.4's strings under their original names with their DGROUP offsets (SF3.bin; CP_275 D-1); the
// open's mode "r" is str_sell_line_block + 7, and the port-only arrays' block is "sell list".
SPACE_STRING(str_sell_line_block, 9, "SELL str");                        /* 3BAE */
SPACE_STRING(str_sell_count_fmt, 7, "%dx%-s");                           /* 3BB7 */
SPACE_STRING(str_shop_sell_default_crg, 12, "default.crg");              /* 3BBE */
SPACE_STRING(str_shop_sell_items_block, 12, "view itm mn");              /* 3BCA */
SPACE_STRING(str_shop_sell_inv_fmt, 9, "%s%d.inv");                      /* 3BD6 */
SPACE_STRING(str_sell_hull_block, 9, "Sell str");                        /* 3BDF */
SPACE_STRING(str_sell_cargo_block, 9, "SEll str");                       /* 3BE8 */
SPACE_STRING(str_nothing_to_buy, 32, "YOU HAVE NOTHING I WISH TO BUY."); /* 3BF1 */
SPACE_STRING(str_select_items_to_sell, 21, "SELECT ITEMS TO SELL");      /* 3C11 */
SPACE_STRING(str_sell_buystuff_btn, 9, "buystuff");                      /* 3C26 */
SPACE_STRING(str_sell_cost, 6, "COST:");                                 /* 3C2F */
SPACE_STRING(str_sell_ld_fmt, 4, "%ld");                                 /* 3C35 */
SPACE_STRING(str_sell_list_block, 10, "sell list");                      /* port-only */

// The open's mode, "r" (the original's str_sell_line_block + 7).
enum { SELL_MODE_AT = 7 };
_Static_assert(sizeof str_sell_line_block - SELL_MODE_AT == 2, "3BB5: \"r\"");

// CP_275 F-1-F-13's literals: the sells bits; the line types; the hull's CARGO.CRG offset; the
// hold items of 10h and 80h; the item categories; the hull records (GD:PD-47); the error codes.
// BUY's panel constants serve the panel (F-9).
enum {
    SELL_HULL_BIT = 0x01,
    SELL_HOLD_10 = 0x10,
    SELL_ALL_ITEMS = 0x20,
    SELL_HOLD_40 = 0x40,
    SELL_WEAPONS_BIT = 0x80,
    SELL_TYPE_HULL = 0x11,
    SELL_TYPE_WEAPON = 0x12,
    SELL_TYPE_HELM = 0x13,
    SELL_TYPE_HOLD = 0x14,
    SELL_HULL_CARGO = 0x46,
    SELL_HOLD10_FIRST = 56,
    SELL_HOLD10_LAST = 60,
    SELL_HOLD80_FIRST = 51,
    SELL_HOLD80_LAST = 59,
    SELL_CATEGORIES = 4,
    SELL_HULL_TYPE_LOW = 8,
    SELL_HULL_TYPE_HIGH = 10,
    SELL_HULL_RECORDS_LOW = 185,
    SELL_HULL_RECORDS_HIGH = 196,
    SELL_HALF = 2,
    SELL_ERR_ITEMS_BLOCK = 0x15B,
    SELL_ERR_NO_FILE = 0x162,
    SELL_ERR_BUYSTUFF = 0x2AC
};
_Static_assert(sizeof((ITEM *)NULL)->generic_name == 31, "a generic name's 31 bytes");

// F-6: the sells bits that call sell_list_add_items with category 0-3 (20h calls all four).
static const uint8_t SELL_CATEGORY_BITS[SELL_CATEGORIES] = {
    0x02 | SELL_ALL_ITEMS, 0x04 | SELL_ALL_ITEMS, 0x08 | SELL_ALL_ITEMS, SELL_ALL_ITEMS};

// SELL on shop_sell's stack (CP_275 D-3), zeroed: the stock file and its header; the hold (its
// count word, signed, 0 for a missing file) and the member's 16 items; the five arrays (GD:PD-83:
// blocks of capacity entries) and the entries listed (k, 32-bit); the CARGO record the hull and
// the weapons share (the original's one local); the done word, the pass's code, the sell word (the
// original's SI), the member, the row the last pass ended on; the scale, the records and controls,
// BUYSTUFF, one event and one result kept across the passes, COST's box.
typedef struct SellBox {
    FILEOBJ *f;
    INV_HEADER header;
    int16_t count;
    CARGO *cargo;
    ITEM *items;
    char **names;
    uint8_t *types;
    int16_t *slots;
    int32_t *prices;
    int16_t *marks;
    int32_t capacity, k;
    CARGO rec;
    int16_t done, code, member;
    int32_t sell, last;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
    RECT cost;
} SellBox;

// F-2-F-6: v halved (LDIV, truncating), below 1 taken as 1.
static int32_t sell_half(int32_t v)
{
    int32_t h = shop_ldiv(v, SELL_HALF);
    return h < 1 ? 1 : h;
}

// F-14 (c): a name of 31 bytes without a NUL, which the original's strcpy or sprintf copied past
// its field into the 35-byte block, is FATAL_PORT fn before the read.
static void sell_name_check(const char name[31], const char *fn)
{
    if (memchr(name, '\0', 31) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// F-14 (a): a 35-byte name block; a refused one, which the original wrote through unchecked, is
// FATAL_PORT fn right after the call.
static char *sell_block(const char *name, const char *fn)
{
    char *block = mem_alloc(name, BUY_NAME_BLOCK);
    if (block == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return block;
}

// F-6: ITEM.type t is in category c (0 4, 6, 7, 0Ch, 0Eh, 10h; 1 1, 2, 3, 5, 8, 9, 0Fh; 2 0Ah; 3
// 0Bh, 0Eh, 0Dh; any other category none: the original's unsigned test against 3).
static bool sell_in_category(uint16_t c, uint8_t t)
{
    switch (c) {
    case 0:
        return t == 0x04 || t == 0x06 || t == 0x07 || t == 0x0C || t == 0x0E || t == 0x10;
    case 1:
        return t == 0x01 || t == 0x02 || t == 0x03 || t == 0x05 || t == 0x08 || t == 0x09 ||
               t == 0x0F;
    case 2:
        return t == 0x0A;
    case 3:
        return t == 0x0B || t == 0x0E || t == 0x0D;
    default:
        return false;
    }
}

// Original: SF3 sell_list_add_items (OVL29:0000). CP_275 F-6, D-9: the member's items of category
// added to the list from *count: each of the 16 with id and type not 0 whose type is in the
// category; its block "SELL str" holds its name (flags bit 0) or generic name, "%dx%-s" from a
// quantity (signed byte) of 2; types, slots the item's type and slot; the price (price x quantity,
// 32 bits) + the percent of its id's CARGO.CRG record (one record, zeroed once, which a short read
// keeps) at w's dock_port_slot, halved, at least 1. *count the entries after; returns 0.
// [DR-1.0.1 #275] GD:PD-83 (TA-1.0.1.9 §4.5, AD-13): *count and the index are 32-bit; the
// original's were 16-bit words. FATAL_PORT "sell_list_add_items" (C8:AD-17), none of which the
// shipped game forms: a refused block, a name without a NUL in its 31 bytes, a dock_port_slot
// above 5, each before its access.
int16_t sell_list_add_items(World *w, int16_t category, int32_t *count, char **names,
                            uint8_t *types, int16_t *slots, int32_t *prices, ITEM *items)
{
    SJ_TRACE_FN();
    int32_t k = *count;
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    for (int16_t s = 0; s < BUY_ITEM_SLOTS; s++) {
        const ITEM *it = &items[s];
        if (it->id == 0 || it->type == 0 || !sell_in_category((uint16_t)category, it->type)) {
            continue;
        }
        names[k] = sell_block(str_sell_line_block, "sell_list_add_items");
        const char *name = (it->flags & 1u) != 0 ? it->name : it->generic_name;
        sell_name_check(name, "sell_list_add_items");
        if (it->quantity < 2) {
            memcpy(names[k], name, strlen(name) + 1u);
        } else {
            snprintf(names[k], BUY_NAME_BLOCK, str_sell_count_fmt, (int)it->quantity, name);
        }
        types[k] = it->type;
        slots[k] = s;
        int32_t v = shop_mul(it->price, (int32_t)it->quantity);
        cargo_read(it->id, &rec);
        v = shop_percent(v, &rec, w->dgroup.dock_port_slot, "sell_list_add_items");
        prices[k] = sell_half(v);
        k++;
    }
    *count = k;
    return 0;
}

// CP_275 F-12: the member's gold + v (add/adc, 32 bits wrapping). FATAL_PORT "shop_sell_apply" for
// a member outside 0-9, whose gold the original wrote past the crew, before the write (F-14 (c)).
static void sell_pay(PARTY *party, int16_t member, int32_t v)
{
    if (member < 0 || member >= BUY_OFFICERS) {
        proc_fatal(FATAL_PORT, 0, "shop_sell_apply");
    }
    CHARACTER *c = &party->crew[member];
    c->gold = shop_add(c->gold, v);
}

// [DR-1.0.1 #275] GD:PD-47 (TA-1.0.1.9 §4.5, AD-7; GD:Q-46): the CARGO.CRG hull record whose id +
// 1 is the ship type: 186-193 for types 1-8, 205 and 206 for 9 and 10; 0 for every other type
// (11 and 12, HIVEMOTHER and GOLLY WASHER, have none: no restock). The original restocked type +
// B9h below 8, else type + C5h: off by one from type 8.
static int16_t sell_hull_record(int16_t type)
{
    if (type >= 1 && type <= SELL_HULL_TYPE_LOW) {
        return (int16_t)(SELL_HULL_RECORDS_LOW + type);
    }
    if (type > SELL_HULL_TYPE_LOW && type <= SELL_HULL_TYPE_HIGH) {
        return (int16_t)(SELL_HULL_RECORDS_HIGH + type);
    }
    return 0;
}

// F-12: one sold hold record s of cargo (cnt records): CARGO.CRG record rec.id read into base (one
// record, zeroed once by the caller), the pieces its amount / the record's (unsigned 16-bit; the
// base amount for a record amount of 0), below 1 (signed) taken as 1; the record's amount 0.
// [DR-1.0.1 #275] GD:PD-47 (TA-1.0.1.9 §4.5, AD-7): the stock line restocked is the record's item,
// the record number; the original restocked its id. GD:PD-76: the record indexed at full width.
static void sell_hold(CARGO *cargo, int16_t cnt, int16_t s, CARGO *base, FILEOBJ *f,
                      BorlandRand *rng)
{
    if (s < 0 || s >= cnt) {
        proc_fatal(FATAL_PORT, 0, "shop_sell_apply");
    }
    CARGO *rec = &cargo[(size_t)s];
    cargo_read(rec->id, base);
    uint16_t n = rec->amount != 0 ? (uint16_t)(base->amount / rec->amount) : base->amount;
    if (shop_s16(n) < 1) {
        n = 1;
    }
    inv_stock_add(rec->item, shop_s16(n), f, rng);
    rec->amount = 0;
}

// Original: SF3 shop_sell_apply (OVL29:03F7). CP_275 F-12, F-13, D-10: for i from 0 while i < lines
// (signed), a line with a mark not 0 pays the member prices[i] (sell_pay); by types[i]: below 11h
// an item: inv_stock_add of the slot's id and quantity (signed byte), its id 0; 11h our hull: type
// FFh, its record restocked by 1 (GD:PD-47); 12h a ship weapon: its item restocked by 1 (GD:PD-47),
// the slot's item and the weapon's id 0, weapon_count - 1 (a byte); 13h a helm (GD:RL-4's line,
// which shop_sell never lists): helm 0, the slot word restocked by 1; 14h a hold record
// (sell_hold); above 14h the gold only. Then every hold record with amount 0 removed (the later
// ones moved down), *cargo_count the records kept, DEFAULT.CRG saved and w's cargo_load
// recomputed (ship_cargo_space_free). FATAL_PORT "shop_sell_apply" (C8:AD-17 (c)), none of which
// the shipped game forms, each before its access: a paying member outside 0-9, an item slot
// outside 0-15, a weapon slot outside 0-9, a hold slot outside 0..cnt-1.
// [DR-1.0.1 #275] GD:PD-83 (TA-1.0.1.9 §4.5, AD-13): lines is 32-bit. GD:PD-76 (TA-1.0.1.8
// AD-21): the removal's move is sized at full width; the original's size was a 16-bit product.
void shop_sell_apply(World *w, PARTY *party, int32_t lines, int16_t *marks, int16_t *slots,
                     uint8_t *types, int32_t *prices, ITEM *items, INV_HEADER *hdr, FILEOBJ *f,
                     CARGO *cargo, int16_t *cargo_count, int16_t member, BorlandRand *rng)
{
    SJ_TRACE_FN();
    // [DR-1.0.1 #275] GD:PD-47: a weapon restocks its own item at a cargo shop too, so the
    // header's items byte, which chose item + 11 there, is no longer read (the prototype keeps it).
    (void)hdr;
    SHIP *ship = &w->game.ship;
    int16_t cnt = *cargo_count;
    CARGO base;
    memset(&base, 0, sizeof base);
    for (int32_t i = 0; i < lines; i++) {
        if (marks[i] == 0) {
            continue;
        }
        sell_pay(party, member, prices[i]);
        int16_t s = slots[i];
        if (types[i] < SELL_TYPE_HULL) {
            if (s < 0 || s >= BUY_ITEM_SLOTS) {
                proc_fatal(FATAL_PORT, 0, "shop_sell_apply");
            }
            inv_stock_add(items[s].id, (int16_t)items[s].quantity, f, rng);
            items[s].id = 0;
            continue;
        }
        switch (types[i]) {
        case SELL_TYPE_HULL: {
            ship->type = CARGO_HULL_SOLD;
            // [DR-1.0.1 #275] GD:PD-47: the hull's own record; types without one restock nothing.
            int16_t record = sell_hull_record(s);
            if (record != 0) {
                inv_stock_add(record, 1, f, rng);
            }
            break;
        }
        case SELL_TYPE_WEAPON:
            if (s < 0 || s >= CARGO_SLOTS) {
                proc_fatal(FATAL_PORT, 0, "shop_sell_apply");
            }
            // [DR-1.0.1 #275] GD:PD-47: the weapon's own item at both shop kinds; the original
            // restocked item + 11 at a cargo shop.
            inv_stock_add(ship->slots[s].item, 1, f, rng);
            ship->slots[s].item = 0;
            w->game.weapons[s].id = 0;
            w->game.weapon_count = (uint8_t)(w->game.weapon_count - 1u);
            break;
        case SELL_TYPE_HELM:
            ship->helm = 0;
            inv_stock_add(s, 1, f, rng);
            break;
        case SELL_TYPE_HOLD:
            sell_hold(cargo, cnt, s, &base, f, rng);
            break;
        default:
            break;
        }
    }
    int16_t entry = cnt;
    int16_t kept = 0;
    for (int16_t j = 0; j < entry; j++) {
        if (cargo[kept].amount != 0) {
            kept++;
            continue;
        }
        if (kept < cnt - 1) {
            // [DR-1.0.1 #275] GD:PD-76: the move at full width.
            memmove(&cargo[kept], &cargo[kept + 1], (size_t)(cnt - kept - 1) * sizeof(CARGO));
        }
        cnt--;
    }
    *cargo_count = cnt;
    cargo_file_save(cargo, str_shop_sell_default_crg, cnt);
    (void)ship_cargo_space_free(w);
}

// [DR-1.0.1 #275] GD:PD-83 (TA-1.0.1.9 §4.5, AD-13; GD:Q-45; CP_275 D-4): the entries the list can
// hold: our hull (01h), the ten weapon slots (80h), the hold's records once for each hold category
// sells names (10h, 40h, 80h; none for a negative count) and the 16 items once for each item
// category F-6 calls.
static int32_t sell_capacity(uint8_t sells, int16_t count)
{
    int32_t hold = count > 0 ? count : 0;
    int32_t n = 0;
    if ((sells & SELL_HULL_BIT) != 0) {
        n += 1;
    }
    if ((sells & SELL_WEAPONS_BIT) != 0) {
        n += CARGO_SLOTS + hold;
    }
    if ((sells & SELL_HOLD_10) != 0) {
        n += hold;
    }
    if ((sells & SELL_HOLD_40) != 0) {
        n += hold;
    }
    for (int c = 0; c < SELL_CATEGORIES; c++) {
        if ((sells & SELL_CATEGORY_BITS[c]) != 0) {
            n += BUY_ITEM_SLOTS;
        }
    }
    return n;
}

// [DR-1.0.1 #275] GD:PD-83 (CP_275 D-4): a block of n entries of size bytes, "sell list"; a refused
// one is FATAL_PORT "shop_sell".
static void *sell_array(int32_t n, size_t size)
{
    void *p = mem_alloc(str_sell_list_block, (uint32_t)((size_t)n * size));
    if (p == NULL) {
        proc_fatal(FATAL_PORT, 0, "shop_sell");
    }
    return p;
}

// [DR-1.0.1 #275] GD:PD-83 (CP_275 D-4): the five arrays, each of max(capacity, 1) entries.
static void sell_arrays_alloc(SellBox *b)
{
    int32_t n = sell_capacity(b->header.sells, b->count);
    b->capacity = n < 1 ? 1 : n;
    b->names = sell_array(b->capacity, sizeof *b->names);
    b->types = sell_array(b->capacity, sizeof *b->types);
    b->slots = sell_array(b->capacity, sizeof *b->slots);
    b->prices = sell_array(b->capacity, sizeof *b->prices);
    b->marks = sell_array(b->capacity, sizeof *b->marks);
}

static void sell_arrays_free(SellBox *b)
{
    mem_free(b->names, NULL);
    mem_free(b->types, NULL);
    mem_free(b->slots, NULL);
    mem_free(b->prices, NULL);
    mem_free(b->marks, NULL);
}

// F-2-F-5: one entry at k: its name block (block, F-14 (a)) with name copied (NUL-ended: checked
// by the caller), its type and slot; returns k.
static int32_t sell_entry(SellBox *b, const char *block, const char *name, uint8_t type,
                          int16_t slot)
{
    int32_t k = b->k;
    b->names[k] = sell_block(block, "shop_sell");
    memcpy(b->names[k], name, strlen(name) + 1u);
    b->types[k] = type;
    b->slots[k] = slot;
    return k;
}

// F-3-F-5: a hold record's or a weapon's price: its value + the percent at g_world's
// dock_port_slot, halved, at least 1.
static int32_t sell_cargo_price(const CARGO *rec)
{
    return sell_half(
        shop_percent(shop_cargo_value(rec), rec, g_world.dgroup.dock_port_slot, "shop_sell"));
}

// F-2: our hull (ship type not FFh): its class name by picture (FATAL_PORT "shop_sell" from 12,
// before the read), type 11h, the slot its type; CARGO.CRG record type + 46h into the shared
// record, its value halved, at least 1, and only then + the percent.
static void sell_list_hull(SellBox *b)
{
    const SHIP *ship = &g_world.game.ship;
    if (ship->type == CARGO_HULL_SOLD) {
        return;
    }
    if (ship->picture >= SHIP_CLASSES) {
        proc_fatal(FATAL_PORT, 0, "shop_sell");
    }
    int32_t k = sell_entry(b, str_sell_hull_block, g_ship_class_names[ship->picture],
                           SELL_TYPE_HULL, (int16_t)ship->type);
    cargo_read((int16_t)(ship->type + SELL_HULL_CARGO), &b->rec);
    b->prices[k] = shop_percent(sell_half(shop_cargo_value(&b->rec)), &b->rec,
                                g_world.dgroup.dock_port_slot, "shop_sell");
    b->k++;
}

// F-3-F-5: the hold records whose item lies in first..last (signed), each in block, type 14h, the
// slot its index.
static void sell_list_hold(SellBox *b, const char *block, int16_t first, int16_t last)
{
    for (int16_t si = 0; si < b->count; si++) {
        const CARGO *rec = &b->cargo[si];
        if (rec->item < first || rec->item > last) {
            continue;
        }
        sell_name_check(rec->name, "shop_sell");
        int32_t k = sell_entry(b, block, rec->name, SELL_TYPE_HOLD, si);
        b->prices[k] = sell_cargo_price(rec);
        b->k++;
    }
}

// F-4: the installed ship weapons with charges: slots 0-9 with item not 0 and the weapon's charges
// not 0, the slot's CARGO.CRG record into the shared record, "SELL str", type 12h, the slot.
static void sell_list_weapons(SellBox *b)
{
    for (int16_t s = 0; s < CARGO_SLOTS; s++) {
        const SHIP_SLOT *slot = &g_world.game.ship.slots[s];
        if (slot->item == 0 || g_world.game.weapons[s].charges == 0) {
            continue;
        }
        cargo_read(slot->item, &b->rec);
        sell_name_check(b->rec.name, "shop_sell");
        int32_t k = sell_entry(b, str_sell_line_block, b->rec.name, SELL_TYPE_WEAPON, s);
        b->prices[k] = sell_cargo_price(&b->rec);
        b->k++;
    }
}

// F-2-F-6: the list in the original's order by the header's sells: 01h our hull; 10h the hold's
// items 56-60; 80h the weapons, then the hold's items 51-59; 40h every hold record; the item
// categories 0-3 (02h, 04h, 08h each with 20h; 3 with 20h alone).
static void sell_list(SellBox *b)
{
    uint8_t sells = b->header.sells;
    if ((sells & SELL_HULL_BIT) != 0) {
        sell_list_hull(b);
    }
    if ((sells & SELL_HOLD_10) != 0) {
        sell_list_hold(b, str_sell_cargo_block, SELL_HOLD10_FIRST, SELL_HOLD10_LAST);
    }
    if ((sells & SELL_WEAPONS_BIT) != 0) {
        sell_list_weapons(b);
        sell_list_hold(b, str_sell_hull_block, SELL_HOLD80_FIRST, SELL_HOLD80_LAST);
    }
    if ((sells & SELL_HOLD_40) != 0) {
        sell_list_hold(b, str_sell_line_block, INT16_MIN, INT16_MAX);
    }
    for (int16_t c = 0; c < SELL_CATEGORIES; c++) {
        if ((sells & SELL_CATEGORY_BITS[c]) != 0) {
            (void)sell_list_add_items(&g_world, c, &b->k, b->names, b->types, b->slots, b->prices,
                                      b->items);
        }
    }
}

// F-9: the panel, buy_panel's with the title "SELECT ITEMS TO SELL", the k entries and the marks
// zeroed. FATAL_PORT "shop_sell" for a BUYSTUFF control that is no button or has no record, before
// the write (BUY's rule); error_exit 2ACh for no BUYSTUFF.
static void sell_panel(SellBox *b)
{
    for (int32_t i = 0; i < b->k; i++) {
        b->marks[i] = 0;
    }
    button_panel_redraw();
    RECT r = {BUY_X, BUY_Y, BUY_X + BUY_W - 1, BUY_Y + BUY_H - 1};
    gfx_set_color(BUY_FILL);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = BUY_X;
    frame.y = BUY_Y;
    frame.w = BUY_W;
    frame.h = BUY_H;
    gui_draw_frame(&frame, BUY_FRAME_TOP_RIGHT, BUY_FRAME_BOTTOM_LEFT, 1);
    r.x1 = (int16_t)(r.x1 - BUY_MARK);
    r.y1 = (int16_t)(r.y1 - BUY_MARK);
    r.x2 = (int16_t)(r.x2 + BUY_MARK);
    r.y2 = (int16_t)(r.y2 + BUY_MARK);
    drawbuf_mark_dirty(&r);
    gui_draw_title(BUY_TITLE_W, BUY_X + BUY_TITLE_DX, BUY_Y + BUY_TITLE_DY,
                   str_select_items_to_sell);

    b->slider_rec.min = 0;
    b->slider_rec.max = BUY_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = BUY_SLIDER_PAGE;
    // [DR-1.0.1 #275] GD:PD-83 (TA-1.0.1.9 §4.5, AD-13; C3:Q-4): multiply 0, which the original
    // left unset for the coarse path to read.
    b->scale.multiply = 0;
    gui_slider_scale_init(&b->scale, b->k, &b->slider_rec);
    b->slider.id = BUY_ID_SLIDER;
    b->slider.type = BUY_TYPE_SLIDER;
    b->slider.x = BUY_X + BUY_SLIDER_DX;
    b->slider.y = BUY_Y + BUY_CONTROL_DY;
    b->slider.w = BUY_SLIDER_W;
    b->slider.h = BUY_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + BUY_SLIDER_FACE);
    b->slider.flags |= BUY_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;
    b->buttons = btn_load(str_sell_buystuff_btn);
    if (b->buttons == NULL) {
        error_exit(SELL_ERR_BUYSTUFF);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != BUY_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "shop_sell");
        }
        ((GUI_BUTTON *)g->data)->color = BUY_BUTTON_COLOR;
        g->x = shop_at(g->x, BUY_X);
        g->y = shop_at(g->y, BUY_Y);
    }

    b->list_rec.color = BUY_LIST_COLOR;
    b->list_rec.color_marked = BUY_LIST_MARKED;
    b->list_rec.color_current = BUY_LIST_CURRENT;
    b->list_rec.color_current_marked = BUY_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = BUY_LIST_BAR;
    b->list_rec.font = BUY_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + BUY_ROW_PAD);
    b->list_rec.count = b->k;
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = b->marks;
    b->list_rec.items = b->names;
    b->list.id = BUY_ID_LIST;
    b->list.type = BUY_TYPE_LIST;
    b->list.x = BUY_X + BUY_LIST_DX;
    b->list.y = BUY_Y + BUY_CONTROL_DY;
    b->list.w = BUY_LIST_W;
    b->list.h = BUY_CONTROL_H;
    b->list.state |= BUY_LIST_MARKABLE;
    b->list.flags = 0;
    b->list.color = BUY_FILL;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
    gui_draw_controls(&b->list);
    text_draw_shadowed(BUY_X + BUY_LIST_DX, BUY_Y + BUY_COST_DY, BUY_COST_LABEL, str_sell_cost);
    b->cost.x1 = BUY_X + BUY_COST_X1;
    b->cost.x2 = BUY_X + BUY_COST_X2;
    b->cost.y1 = BUY_Y + BUY_COST_Y1;
    b->cost.y2 = BUY_Y + BUY_COST_Y2;
}

// F-10: the slider, buy_slider's path.
static void sell_slider(SellBox *b)
{
    if ((b->slider.state & BUY_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & BUY_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// F-10: one dispatching pass: a nonzero return takes the result by id: EXIT (16h) done, sell 0;
// OK (17h) done, sell 1; ADD (14h) the current row marked, SUB (15h) unmarked, each the list drawn
// and sell the current row (the original's SI, read only after EXIT or OK); the slider; any other
// (the list's) nothing. Then, the result not the slider's and the current row changed, the slider
// follows the list.
static void sell_pass(SellBox *b)
{
    if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        int32_t cur = b->list_rec.current;
        switch ((uint16_t)b->res.id) {
        case BUY_ID_EXIT:
            b->done = 1;
            b->sell = 0;
            break;
        case BUY_ID_OK:
            b->done = 1;
            b->sell = 1;
            break;
        case BUY_ID_ADD:
            b->marks[cur] = 1;
            gui_list_draw(&b->list);
            b->sell = cur;
            break;
        case BUY_ID_SUB:
            b->marks[cur] = 0;
            gui_list_draw(&b->list);
            b->sell = cur;
            break;
        case BUY_ID_SLIDER:
            sell_slider(b);
            break;
        default:
            break;
        }
    }
    if ((uint16_t)b->res.id != BUY_ID_SLIDER && b->list_rec.current != b->last) {
        gui_slider_sync(&b->scale, &b->slider, &b->list);
    }
    b->last = b->list_rec.current;
}

// F-11: the end: sold (sell not 0) and neither ESC nor a right release last: shop_sell_apply on
// g_world, g_party and g_rand. The file closed, the hold and the items freed (the items written
// back first), the name blocks, BUYSTUFF and the five arrays freed, the panel and the screen's
// buttons redrawn.
static void sell_end(SellBox *b)
{
    if (b->sell != 0 && b->code != BUY_KEY_ESC && b->ev.type != BUY_EV_RIGHT_RELEASE) {
        shop_sell_apply(&g_world, &g_party, b->k, b->marks, b->slots, b->types, b->prices, b->items,
                        &b->header, b->f, b->cargo, &b->count, b->member, &g_rand);
    }
    file_close(b->f);
    mem_free(b->cargo, NULL);
    crew_items_write(b->items, b->member);
    mem_free(b->items, NULL);
    for (int32_t i = 0; i < b->k; i++) {
        mem_free(b->names[i], NULL);
    }
    gui_controls_free(b->buttons);
    sell_arrays_free(b);
    button_panel_redraw();
    gui_redraw_buttons(g_screen_buttons);
}

// TA-1.0.1.9 §4.5 (CP_275 F-1-F-15; D-3 to D-8): SELL for member at <base><number>.inv. The
// keyboard to the BIOS (7); the member's items read (error_exit 15Bh for no block); the file
// opened "r" (error_exit 162h for none); the cursor hidden; the header and DEFAULT.CRG read; the
// five arrays sized (GD:PD-83) and the list built (sell_list). No entry: the cursor shown, "YOU
// HAVE NOTHING I WISH TO BUY." in 20h, the blocks freed and the file closed (GD:PD-24), the
// keyboard left with the BIOS. Else the panel (sell_panel), the cursor shown, the screen presented
// and the dispatcher reset with the list; once per tick until OK or EXIT, or ESC or a right
// release leaves (those two at once, without that pass's screen_update_end): a pass with an event
// or a held control dispatches (sell_pass); every pass that does not leave fills COST's box in 27h
// and writes the current entry's price "%ld" at (D7h, 70h) in 0Bh. Then the end (sell_end) and the
// keyboard back. FATAL_PORT "shop_sell" (C8:AD-17), none of which the shipped game forms, each
// before its access: a refused name block or array; a picture of 12 or more; a dock_port_slot
// above 5; a name without a NUL in its 31 bytes; a BUYSTUFF control that is no button or has no
// record. The hold's count is 0 for a missing DEFAULT.CRG; the event and the result are zeroed
// once (F-14 (d)). None pushes a save-under record (AD-12).
// Original: SF3 shop_sell (OVL29:06F9)
void shop_sell(int16_t number, char *base, int16_t member)
{
    SJ_TRACE_FN();
    SellBox box;
    memset(&box, 0, sizeof box);
    SellBox *b = &box;
    b->member = member;
    (void)kbd_set_passthrough(BUY_PASSTHROUGH);
    b->items = mem_alloc(str_shop_sell_items_block, BUY_ITEMS_BLOCK);
    if (b->items == NULL) {
        error_exit(SELL_ERR_ITEMS_BLOCK);
    }
    crew_items_read(b->items, member);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_shop_sell_inv_fmt, base, (int)number);
    b->f = file_open(g_sprintf_buf, str_sell_line_block + SELL_MODE_AT);
    if (b->f == NULL) {
        error_exit(SELL_ERR_NO_FILE);
    }
    mouse_hide();
    (void)inv_header_read(&b->header, b->f);
    b->cargo = cargo_file_load(str_shop_sell_default_crg, &b->count);
    sell_arrays_alloc(b);
    sell_list(b);
    if (b->k == 0) {
        mouse_show();
        gui_message_box(str_nothing_to_buy, BUY_BOX_COLOR, 0, 0);
        mem_free(b->items, NULL);
        mem_free(b->cargo, NULL);
        sell_arrays_free(b);
        // [DR-1.0.1 #275] GD:PD-24 (TA-1.0.1.9 §4.5): the stock file closed; the original
        // returned with it open. The pass-through stays on, as the original's.
        file_close(b->f);
        return;
    }
    sell_panel(b);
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
            if (b->code == BUY_KEY_ESC || b->ev.type == BUY_EV_RIGHT_RELEASE) {
                break; // straight to the end, without this pass's screen_update_end
            }
        }
        if (b->code != 0 || g_gui_state != 0) {
            sell_pass(b);
        }
        gfx_set_color(BUY_FILL);
        gfx_fill_rect(&b->cost);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_sell_ld_fmt,
                 (long)b->prices[b->list_rec.current]);
        text_draw_shadowed(BUY_X + BUY_COST_VALUE_DX, BUY_Y + BUY_COST_DY, BUY_COST_VALUE,
                           g_sprintf_buf);
        drawbuf_mark_dirty(&b->cost);
        screen_update_end();
    }
    sell_end(b);
    (void)kbd_set_passthrough(0);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
