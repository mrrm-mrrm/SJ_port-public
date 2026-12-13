// [DR-1.0.1 #248] game/space: OVL18's CARGO STATUS (TA-1.0.1.8 §4.1, §4.6, AD-1, AD-17, AD-18,
// AD-21, Q-4; GD-1.0.1 RL-1, RL-2, PD-76, AC-30, Q-15; IP-1.0.1.8 T-4.6; coding plan CP_248 D-2):
// cargo_status_screen with the strings only it reads. GD:PD-76: the hold's records are sized,
// copied and moved at full width, its row pointers hold every row SPLIT adds and the scale's
// multiply is 0 before each gui_slider_scale_init, so the hold keeps and lists every line.
// SJ_decomp src/sf3/OVL18.c (OVL18:09FC) and SF3's disassembly (linear 5E95C-5FD46);
// docs/game/sf3-crew.md "Cargo status", "Quirks"; docs/formats/CRG.md.
// [DR-1.0.1 #259] GD:PD-82, AD-25 (IP-1.0.1.8 T-4.9; CP_259 D-1): SPLIT adds no line at 32,000
// lines or more, so the hold's count never wraps.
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
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL18's CARGO STATUS strings under their original names with their DGROUP offsets (SF3.bin;
// CP_248 F-10); 2402 "No Items Left." is not ported (CP_248 F-12).
SPACE_STRING(str_cargo_no_ship, 23, "YOU DON'T HAVE A SHIP!");            /* 234D */
SPACE_STRING(str_cargo_view_default_crg, 12, "default.crg");              /* 2364 */
SPACE_STRING(str_cargo_no_cargo, 10, "NO CARGO.");                        /* 2370 */
SPACE_STRING(str_cargo_rows_block, 16, "view cargo name");                /* 237A */
SPACE_STRING(str_cargo_row_block, 11, "view cargo");                      /* 238A */
SPACE_STRING(str_cargo_tab, 5, "~66~");                                   /* 2395 */
SPACE_STRING(str_cargo_tons_fmt, 11, "%d.%d TONS");                       /* 239A */
SPACE_STRING(str_cargo_tenths_fmt, 10, "0.%d TONS");                      /* 23A5 */
SPACE_STRING(str_cargo_lbs_fmt, 7, "%d LBS");                             /* 23AF */
SPACE_STRING(str_cargo_none, 5, "NONE");                                  /* 23B6 */
SPACE_STRING(str_lookcrg_btn, 8, "lookcrg");                              /* 23BB */
SPACE_STRING(str_cargo_title, 13, "SHIP'S CARGO");                        /* 23C3 */
SPACE_STRING(str_cargo_label, 7, "CARGO:");                               /* 23D0 */
SPACE_STRING(str_cargo_slash, 2, "/");                                    /* 23D7 */
SPACE_STRING(str_cargo_int_fmt, 3, "%d");                                 /* 23D9 */
SPACE_STRING(str_cargo_split_block, 11, "cargo mn 2");                    /* 23DC */
SPACE_STRING(str_cargo_only_one_fmt, 18, "Only have one %s.");            /* 23E7 */
SPACE_STRING(str_cargo_drop_fmt, 9, "Drop %s?");                          /* 23F9 */
SPACE_STRING(str_cargo_none_left, 15, "NO CARGO LEFT.");                  /* 2411 */
SPACE_STRING(str_cargo_pool_select, 26, "SELECT CARGO TO POOL WITH");     /* 2420 */
SPACE_STRING(str_cargo_pool_itself, 30, "CAN'T POOL CARGO WITH ITSELF."); /* 243A */
SPACE_STRING(str_cargo_pool_too_large, 18, "TOO LARGE TO POOL");          /* 2458 */
SPACE_STRING(str_cargo_pool_not_same, 28, "NOT THE SAME TYPE OF CARGO."); /* 246A */

// CP_248 F-1-F-8: the no-ship box's colour; the box's corner, its marked area, panel and title, the
// title's fill; the slider and the list with their records; the ids; the CARGO line's row, columns,
// value colour and bar; the row block, the name's local and its width; the amounts' bounds and the
// line; SPLIT's and POOL's bounds; the pointers a record (count x 40 bytes); the error codes; the
// passthrough, the events the loop reads, the ship type of no ship, the weapon slots; the bar's
// scale and the fixed point's shift.
enum {
    CG_COLOR = 0x20,
    CG_X = 0xB0,
    CG_Y = 0x17,
    CG_MARK_X2 = 0x8C,
    CG_MARK_Y2 = 0x78,
    CG_PANEL_D = 2,
    CG_PANEL_W = 0x87,
    CG_PANEL_H = 0x74,
    CG_PANEL_FLAGS = 0x40,
    CG_TITLE_W = 0x84,
    CG_TITLE_DY = 4,
    CG_TITLE_FILL_X1 = 4,
    CG_TITLE_FILL_Y1 = 2,
    CG_TITLE_FILL_X2 = 0x82,
    CG_TITLE_FILL_Y2 = 9,
    CG_TYPE_BUTTON = 1,
    CG_TYPE_SLIDER = 2,
    CG_TYPE_LIST = 4,
    CG_CONTROL_DY = 0x0E,
    CG_CONTROL_H = 0x49,
    CG_SLIDER_DX = 0x76,
    CG_SLIDER_W = 0x0F,
    CG_SLIDER_MAX = 0x48,
    CG_SLIDER_PAGE = 10,
    CG_SLIDER_FLAGS = 5,
    CG_SLIDER_FACE = 2,
    CG_LIST_DX = 6,
    CG_LIST_W = 0x6C,
    CG_LIST_COLOR = 0x1E,
    CG_LIST_MARKED = 1,
    CG_LIST_CURRENT = 0x14,
    CG_LIST_CURRENT_MARKED = 4,
    CG_LIST_BAR = 0x1E,
    CG_LIST_FONT = 1,
    CG_LIST_BOX = 0x27,
    CG_ROW_PAD = 2,
    CG_ID_POOL = 0x14,
    CG_ID_SPLIT = 0x15,
    CG_ID_DROP = 0x16,
    CG_ID_EXIT = 0x17,
    CG_LIST_ID = 0x3E9,
    CG_SLIDER_ID = 0x3EA,
    CG_LINE_DY = 0x5D,
    CG_LABEL_DX = 5,
    CG_SLASH_DX = 0x3C,
    CG_LOAD_DX = 0x2D,
    CG_CAPACITY_DX = 0x4B,
    CG_BAR_DX = 0x22,
    CG_VALUE = 0x0F,
    CG_BAR_COLOR = 2,
    CG_BAR_W = 100,
    CG_BAR_SCALE = 100,
    CG_BAR_FULL = 100,
    CG_FIX_SHIFT = 12,
    CG_ROW_BLOCK = 0x32,
    CG_LOCAL = 32,
    CG_NAME_W = 0x3E,
    CG_LBS_BELOW = 400,
    CG_LINE = 4000,
    CG_TENTHS = 10,
    CG_SPLIT_QUANTITY = 2,
    CG_SPLIT_AMOUNT = 0x227,
    CG_POOL_BELOW = 0xFA00,
    CG_ROWS_PER_RECORD = 10,
    CG_ERR_ROWS = 0x1F4,
    CG_ERR_ROW = 0x1FB,
    CG_ERR_NONE_ROW = 0x223,
    CG_ERR_LOOKCRG = 0x239,
    CG_ERR_SPLIT = 0x2F0,
    CG_PASSTHROUGH = 7,
    CG_KEY_ESC = 0x1B,
    CG_EV_RIGHT_RELEASE = 4,
    CG_NO_SHIP = 0xFF,
    CG_SLOTS = 10,
    CG_SPLIT_LIMIT = 32000 // [DR-1.0.1 #259] GD:PD-82
};
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == CG_SLOTS,
               "D6");
_Static_assert(sizeof((CARGO *)NULL)->name == CG_LOCAL - 1, "CARGO.name: 31 bytes");

// A slider's erase bit (flags bit 3) and drag bit (state bit 0).
#define CG_SLIDER_ERASE 0x0008u
#define CG_SLIDER_DRAGGING 0x0001u

// CARGO STATUS on cargo_status_screen's stack (D-2): the hold and its count (16-bit, F-12), the row
// pointers, the rows listed (16-bit) and the pointers' room (GD:PD-76), the list's one mark word,
// POOL's pending flag and its row, the done word, the row the last pass ended on, the colour, the
// scale, the records and controls, LOOKCRG, one event and one result kept across the passes.
typedef struct CargoBox {
    CARGO *cargo;
    int16_t count;
    char **rows;
    int16_t row_count;
    int32_t room;
    int16_t mark, pool, done, color;
    int32_t pool_row, last; // [DR-1.0.1 #275] rows (CP_275 D-16)
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} CargoBox;

// CP_248 F-8: the original's words without UB, as sf3_shipmenu.c's: a value's low 16 bits and a
// 32-bit pattern, signed; LXMUL@ (the low 32 bits), LXLSH@ by 12, LDIV@ (truncating) and LXRSH@ by
// 12 (arithmetic).
static int16_t cargo_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t cargo_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t cargo_mul(int32_t a, int32_t b) { return cargo_s32((uint32_t)a * (uint32_t)b); }

static int32_t cargo_shl12(int32_t v) { return cargo_s32((uint32_t)v << CG_FIX_SHIFT); }

static int32_t cargo_ldiv(int32_t a, int32_t b)
{
    return cargo_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

static int32_t cargo_sar(int32_t v, int n)
{
    uint32_t u = (uint32_t)v;
    uint32_t fill = (u & 0x80000000u) != 0u ? ~(0xFFFFFFFFu >> n) : 0u;
    return cargo_s32((u >> n) | fill);
}

// x + d in 16 bits, as the original's coordinates.
static int16_t cargo_at(int16_t x, int32_t d) { return cargo_s16((int32_t)x + d); }

// A 50-byte row block under the original's name.
static char *cargo_row_alloc(void) { return mem_alloc(str_cargo_row_block, CG_ROW_BLOCK); }

// CP_248 F-9 (c) (AD-17 (c)): a record's name copied into the original's 32-byte local and trimmed
// right; a name without a NUL in its 31 bytes, which the original's strcpy read past, is FATAL_PORT
// before the copy (the shipped CARGO.CRG's names reach 21 characters: tmp/plan248/rows.py).
static void cargo_name_copy(char local[CG_LOCAL], const CARGO *c)
{
    if (memchr(c->name, '\0', sizeof c->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
    }
    memcpy(local, c->name, sizeof c->name);
    local[sizeof c->name] = '\0';
    (void)str_trim_right(local);
}

// CP_248 F-2: one row in local: the trimmed name cut from its end while wider than 62 px (signed,
// in the current font), "~66~", then the amount: below 4000 (unsigned) and below 400 "%d LBS",
// else "0.%d TONS" of (amount x 10, its low word) / 4000; from 4000 "%d.%d TONS" of amount / 4000
// and ((amount - tons x 4000) x 10, its low word) / 4000, all unsigned (65,535: "16.3 TONS"). The
// amount's text is left in g_sprintf_buf. A row of 32 characters or more, which the original wrote
// past its local, is FATAL_PORT before the copy (AD-17 (c); the shipped game's rows reach 30).
static void cargo_row_text(char local[CG_LOCAL], const CARGO *c)
{
    cargo_name_copy(local, c);
    char *p = local + strlen(local);
    while (text_width(local) > CG_NAME_W) {
        p--;
        *p = '\0';
    }
    const size_t n = sizeof g_sprintf_buf;
    uint16_t amount = c->amount;
    if (amount < CG_LINE) {
        if (amount < CG_LBS_BELOW) {
            snprintf(g_sprintf_buf, n, str_cargo_lbs_fmt, (int)amount);
        } else {
            snprintf(g_sprintf_buf, n, str_cargo_tenths_fmt,
                     (int)((uint16_t)(amount * CG_TENTHS) / CG_LINE));
        }
    } else {
        uint16_t tons = (uint16_t)(amount / CG_LINE);
        uint16_t rest = (uint16_t)((uint16_t)(amount - tons * CG_LINE) * CG_TENTHS);
        snprintf(g_sprintf_buf, n, str_cargo_tons_fmt, (int)tons, (int)(rest / CG_LINE));
    }
    if (strlen(local) + strlen(str_cargo_tab) + strlen(g_sprintf_buf) >= CG_LOCAL) {
        proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
    }
    size_t len = strlen(local);
    snprintf(local + len, CG_LOCAL - len, "%s%s", str_cargo_tab, g_sprintf_buf);
}

// CP_248 F-2: the rows rebuilt from row 0 into the blocks already there, one per record of the
// count (none for a negative count), the row count with them (16-bit); then the list's count, its
// current row and top 0.
static void cargo_rows_rebuild(CargoBox *b)
{
    char local[CG_LOCAL];
    b->row_count = 0;
    for (int16_t i = 0; i < b->count; i++) {
        cargo_row_text(local, &b->cargo[i]);
        snprintf(b->rows[b->row_count], CG_ROW_BLOCK, "%s", local);
        b->row_count = cargo_s16((int32_t)b->row_count + 1);
    }
    b->list_rec.count = b->row_count;
    b->list_rec.current = 0;
    b->list_rec.top = 0;
}

// CP_248 F-11 (GD:PD-76; TA-1.0.1.8 Q-4): the scale's multiply 0, then C3's init on the rows, so
// the coarse path (from 792 rows) divides where the original's unset byte decided.
static void cargo_scale_init(CargoBox *b)
{
    b->scale.multiply = 0;
    gui_slider_scale_init(&b->scale, b->row_count, &b->slider_rec);
}

// CP_248 F-4: the title area (B4h, 19h)-(132h, 20h) filled in the face colour, text titled 84h wide
// at (B0h, 1Bh), the area marked.
static void cargo_title(const char *text)
{
    gfx_set_color(g_gui_color_face);
    RECT r = {CG_X + CG_TITLE_FILL_X1, CG_Y + CG_TITLE_FILL_Y1, CG_X + CG_TITLE_FILL_X2,
              CG_Y + CG_TITLE_FILL_Y2};
    gfx_fill_rect(&r);
    gui_draw_title(CG_TITLE_W, CG_X, CG_Y + CG_TITLE_DY, text);
    drawbuf_mark_dirty(&r);
}

// CP_248 F-5, F-6: a pending POOL mark cleared and the title "SHIP'S CARGO" back.
static void cargo_pool_clear(CargoBox *b)
{
    if (b->pool != 0) {
        b->pool = 0;
        cargo_title(str_cargo_title);
    }
}

// The slider's erase draw (flags bit 3).
static void cargo_slider_erase(CargoBox *b)
{
    b->slider.flags |= CG_SLIDER_ERASE;
    gui_slider_draw(&b->slider);
}

// CP_248 F-6 (F-8, F-11, F-12): the removal of record r (DROP's OK, POOL's join): the slider's
// erase draw; a count word of 8000h or more is FATAL_PORT here, where the original freed rows[-1]
// (and, for -32,768, first moved 32,767 records of a smaller block); the later records moved down
// at full width (GD:PD-76, AD-21); the count one less (16-bit). None left: "NO CARGO LEFT." and
// done. Else the last row block freed, the rows rebuilt, current and top 0, the scale init and the
// controls drawn (a count above 0 always leaves a row, so the original's "No Items Left." branch,
// behind the negative count, is not ported). Then the dispatcher reset with the list.
// [DR-1.0.1 #275] r a row (CP_275 D-16).
static void cargo_remove(CargoBox *b, int32_t r)
{
    cargo_slider_erase(b);
    if (b->count < 0) {
        proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
    }
    if (b->count - 1 > r) {
        memmove(&b->cargo[r], &b->cargo[r + 1], (size_t)(b->count - r - 1) * sizeof(CARGO));
    }
    b->count = cargo_s16((int32_t)b->count - 1);
    if (b->count == 0) {
        b->done = 1;
        gui_message_box(str_cargo_none_left, b->color, 0, 0);
    } else {
        mem_free(b->rows[b->row_count - 1], NULL);
        cargo_rows_rebuild(b);
        cargo_scale_init(b);
        gui_draw_controls(&b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_248 F-4: POOL (the button, or the list's choice with a mark pending). No mark: the current row
// marked and "SELECT CARGO TO POOL WITH" titled. A mark m and the current row c: kind (byte) and id
// equal, c not m and amount[m] + amount[c] below 64,000 as a 32-bit sum: m takes c's quantity
// (16-bit) and amount, the mark goes, "SHIP'S CARGO" back, and c is removed (cargo_remove). Else,
// the mark kept: c = m "CAN'T POOL CARGO WITH ITSELF."; a sum of 64,000 or more "NOT THE SAME TYPE
// OF CARGO."; different cargo "TOO LARGE TO POOL" (the swapped messages, GD:RL-1); then the
// dispatcher reset with the list.
static void cargo_pool(CargoBox *b)
{
    if (b->pool == 0) {
        b->pool = 1;
        b->pool_row = b->list_rec.current;
        cargo_title(str_cargo_pool_select);
        return;
    }
    int32_t c = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    int32_t m = b->pool_row;         // [DR-1.0.1 #275] a row (CP_275 D-16)
    CARGO *rc = &b->cargo[c];
    CARGO *rm = &b->cargo[m];
    uint32_t sum = (uint32_t)rm->amount + rc->amount;
    if (rc->kind == rm->kind && rc->id == rm->id && c != m && sum < CG_POOL_BELOW) {
        rm->quantity = (uint16_t)(rm->quantity + rc->quantity);
        rm->amount = (uint16_t)sum;
        b->pool = 0;
        cargo_title(str_cargo_title);
        cargo_remove(b, c);
        return;
    }
    if (c == m) {
        gui_message_box(str_cargo_pool_itself, b->color, 0, 0);
    } else if (sum >= CG_POOL_BELOW) {
        gui_message_box(str_cargo_pool_not_same, b->color, 0, 0);
    } else {
        gui_message_box(str_cargo_pool_too_large, b->color, 0, 0);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_248 F-11 (GD:PD-76): the row pointers' room for SPLIT's new row: at the room the block doubles
// (a new block, the rows copied, the old freed, the list's items re-pointed). Port-only: the
// original's count x 40 bytes held ten pointers a loaded line and wrote past them; a refused block
// is the pointers' own error_exit (1F4h).
static void cargo_rows_room(CargoBox *b)
{
    if ((int32_t)b->row_count < b->room) {
        return;
    }
    int32_t room = b->room * 2;
    char **rows = mem_alloc(str_cargo_rows_block, (uint32_t)room * (uint32_t)sizeof(char *));
    if (rows == NULL) {
        error_exit(CG_ERR_ROWS);
    }
    memcpy(rows, b->rows, (size_t)b->room * sizeof(char *));
    mem_free(b->rows, NULL);
    b->rows = rows;
    b->room = room;
    b->list_rec.items = rows;
}

// CP_248 F-5 (F-8, F-9, F-11, F-12): SPLIT. [DR-1.0.1 #259] GD:PD-82, AD-25: at a count of 32,000
// or more (signed) nothing, not even the reset. A pending mark cleared first. The current record
// with a quantity (signed) of 2 or more and an amount (unsigned) of 551 or more: a block of
// count + 1 records (32-bit; error_exit 2F0h for none), the count copied, the old block freed;
// the current record copied to the end, the copy taking quantity >> 1 (signed) and amount >> 1, the
// current keeping the rest; the count one more, 32,000 at most;
// the slider's erase draw, a 50-byte row block at the rows' end (none is FATAL_PORT: the original's
// block is unchecked), the rows rebuilt, current and top 0, the scale init, the controls drawn.
// Else "Only have one %s." of the trimmed name. Then the dispatcher reset with the list.
static void cargo_split(CargoBox *b)
{
    if (b->count >= CG_SPLIT_LIMIT) { // [DR-1.0.1 #259]
        return;
    }
    cargo_pool_clear(b);
    int32_t cur = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    const CARGO *rc = &b->cargo[cur];
    if ((int16_t)rc->quantity < CG_SPLIT_QUANTITY || rc->amount < CG_SPLIT_AMOUNT) {
        char local[CG_LOCAL];
        cargo_name_copy(local, rc);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_cargo_only_one_fmt, local);
        gui_message_box(g_sprintf_buf, b->color, 0, 0);
    } else {
        int32_t grown = (int32_t)b->count + 1;
        CARGO *dest = mem_alloc(str_cargo_split_block, (uint32_t)grown * (uint32_t)sizeof(CARGO));
        if (dest == NULL) {
            error_exit(CG_ERR_SPLIT);
        }
        memcpy(dest, b->cargo, (size_t)b->count * sizeof(CARGO));
        mem_free(b->cargo, NULL);
        b->cargo = dest;
        CARGO *last = &dest[b->count];
        CARGO *src = &dest[cur];
        *last = *src;
        uint16_t q = (uint16_t)((int16_t)src->quantity >> 1);
        last->quantity = q;
        src->quantity = (uint16_t)(src->quantity - q);
        uint16_t a = (uint16_t)(src->amount >> 1);
        last->amount = a;
        src->amount = (uint16_t)(src->amount - a);
        b->count = cargo_s16(grown);
        cargo_slider_erase(b);
        cargo_rows_room(b);
        char *row = cargo_row_alloc();
        if (row == NULL) {
            proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
        }
        b->rows[b->row_count] = row;
        cargo_rows_rebuild(b);
        cargo_scale_init(b);
        gui_draw_controls(&b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_248 F-6: DROP. A pending mark cleared first; "Drop %s?" of the current record's trimmed name
// in the colour; OK removes it (cargo_remove), NO resets the dispatcher with the list.
static void cargo_drop(CargoBox *b)
{
    cargo_pool_clear(b);
    int32_t cur = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    char local[CG_LOCAL];
    cargo_name_copy(local, &b->cargo[cur]);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_cargo_drop_fmt, local);
    if (gui_confirm_box(g_sprintf_buf, b->color) != 0) {
        cargo_remove(b, cur);
    } else {
        (void)gui_dispatch(&b->list, NULL, NULL, -1);
    }
}

// CP_248 F-3: the slider: not dragged, the list follows the knob; dragged, an event (its result
// unread), the slider's handler and the list following until the drag ends, then the dispatcher
// reset with the list.
static void cargo_slider(CargoBox *b)
{
    if ((b->slider.state & CG_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & CG_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_248 F-1, F-11: the row pointers (count x 10 at full width, one for a negative count's NONE;
// error_exit 1F4h for none), a 50-byte block and a row per record (error_exit 1FBh), in the font
// current at the call; no row: one block holding "NONE" (error_exit 223h), the row count staying 0
// (C3's list then draws it in its colour, C3:Q-3: TA-1.0.1.8 §11).
static void cargo_rows_open(CargoBox *b)
{
    b->room = b->count > 0 ? (int32_t)b->count * CG_ROWS_PER_RECORD : 1;
    b->rows = mem_alloc(str_cargo_rows_block, (uint32_t)b->room * (uint32_t)sizeof(char *));
    if (b->rows == NULL) {
        error_exit(CG_ERR_ROWS);
    }
    char local[CG_LOCAL];
    b->row_count = 0;
    for (int16_t i = 0; i < b->count; i++) {
        char *row = cargo_row_alloc();
        b->rows[b->row_count] = row;
        if (row == NULL) {
            error_exit(CG_ERR_ROW);
        }
        cargo_row_text(local, &b->cargo[i]);
        snprintf(row, CG_ROW_BLOCK, "%s", local);
        b->row_count = cargo_s16((int32_t)b->row_count + 1);
    }
    if (b->row_count == 0) {
        b->rows[0] = cargo_row_alloc();
        if (b->rows[0] == NULL) {
            error_exit(CG_ERR_NONE_ROW);
        }
        memcpy(b->rows[0], str_cargo_none, sizeof str_cargo_none);
    }
}

// CP_248 F-1 (AD-17 (a)): the area (B0h, 17h)-(13Ch, 128h) marked (the original's bottom from x,
// kept; the drawbuf clips it), the zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised,
// LOOKCRG placed by (B0h, 17h) with its colour (the record's word +10h; the original also zeroed
// its word +12h, which GUI_BUTTON has no field for: CP_237 F-2), and the title. A LOOKCRG control
// that is no button or has no record, through which the original wrote that colour, is FATAL_PORT
// first; error_exit 239h for no LOOKCRG (btn_load never gives NULL).
static void cargo_box(CargoBox *b)
{
    RECT r = {CG_X, CG_Y, CG_X + CG_MARK_X2, CG_X + CG_MARK_Y2};
    drawbuf_mark_dirty(&r);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = CG_X + CG_PANEL_D;
    panel.y = CG_Y + CG_PANEL_D;
    panel.w = CG_PANEL_W;
    panel.h = CG_PANEL_H;
    panel.flags = CG_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    b->buttons = btn_load(str_lookcrg_btn);
    if (b->buttons == NULL) {
        error_exit(CG_ERR_LOOKCRG);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != CG_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
        }
        ((GUI_BUTTON *)g->data)->color = b->color;
        g->x = cargo_at(g->x, CG_X);
        g->y = cargo_at(g->y, CG_Y);
    }
    gui_draw_title(CG_TITLE_W, CG_X, CG_Y + CG_TITLE_DY, str_cargo_title);
}

// CP_248 F-1: the slider (0-48h, page 10, scaled to the rows) at (126h, 25h) 0Fh x 49h in the face
// colour + 2, flags 5; the list in the normal font at (B6h, 25h) 6Ch x 49h in 27h, its colours 1Eh,
// 1, 14h, 4, bar 1Eh, font 1, its marks one word; chained list, slider, LOOKCRG.
static void cargo_controls(CargoBox *b)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = CG_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = CG_SLIDER_PAGE;
    cargo_scale_init(b);
    b->slider.id = CG_SLIDER_ID;
    b->slider.type = CG_TYPE_SLIDER;
    b->slider.x = CG_X + CG_SLIDER_DX;
    b->slider.y = CG_Y + CG_CONTROL_DY;
    b->slider.w = CG_SLIDER_W;
    b->slider.h = CG_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + CG_SLIDER_FACE);
    b->slider.flags |= CG_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    b->list_rec.color = CG_LIST_COLOR;
    b->list_rec.color_marked = CG_LIST_MARKED;
    b->list_rec.color_current = CG_LIST_CURRENT;
    b->list_rec.color_current_marked = CG_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = CG_LIST_BAR;
    b->list_rec.font = CG_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + CG_ROW_PAD);
    b->list_rec.count = b->row_count;
    b->list_rec.current = 0;
    b->list_rec.top = 0;
    b->list_rec.marks = &b->mark;
    b->list_rec.items = b->rows;
    b->list.id = CG_LIST_ID;
    b->list.type = CG_TYPE_LIST;
    b->list.x = CG_X + CG_LIST_DX;
    b->list.y = CG_Y + CG_CONTROL_DY;
    b->list.w = CG_LIST_W;
    b->list.h = CG_CONTROL_H;
    b->list.flags = 0;
    b->list.color = CG_LIST_BOX;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_248 F-1 (AD-17 (a), (b)): the CARGO line at y 74h. The load: cargo_load + the weight of
// weapons_items[i] for each slot 0-9 whose item is not 0 (16-bit; a filled slot without
// weapons_items is FATAL_PORT before the read: CP_239 F-8's rule). Bars off: "CARGO:" (x + 5) and
// "/" (x + 3Ch) in the colour, the load (x + 2Dh) and cargo_capacity (x + 4Bh) "%d" in 0Fh. Bars
// on: "CARGO:" and a bar at (D2h, 74h) in 2, 100 px, filled 1 for a load or a capacity of 0, else
// (load x 100 << 12) / capacity >> 12 (signed 32), above 100 cut to 100, a negative fill kept.
static void cargo_line(CargoBox *b)
{
    const SHIP *ship = &g_world.game.ship;
    int16_t load = ship->cargo_load;
    for (int i = 0; i < CG_SLOTS; i++) {
        if (ship->slots[i].item != 0) {
            if (ship->weapons_items == NULL) {
                proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
            }
            load = cargo_s16((int32_t)load + ship->weapons_items[i].weight);
        }
    }
    int16_t row = CG_Y + CG_LINE_DY;
    text_draw_shadowed(CG_X + CG_LABEL_DX, row, b->color, str_cargo_label);
    if (g_prefs.hp_bars == 0) {
        text_draw_shadowed(CG_X + CG_SLASH_DX, row, b->color, str_cargo_slash);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_cargo_int_fmt, (int)load);
        text_draw_shadowed(CG_X + CG_LOAD_DX, row, CG_VALUE, g_sprintf_buf);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_cargo_int_fmt, (int)ship->cargo_capacity);
        text_draw_shadowed(CG_X + CG_CAPACITY_DX, row, CG_VALUE, g_sprintf_buf);
        return;
    }
    int32_t fill = 1;
    if (load != 0 && ship->cargo_capacity != 0) {
        fill =
            cargo_sar(cargo_ldiv(cargo_shl12(cargo_mul(load, CG_BAR_SCALE)), ship->cargo_capacity),
                      CG_FIX_SHIFT);
        if (fill > CG_BAR_FULL) {
            fill = CG_BAR_FULL;
        }
    }
    gui_draw_bar(CG_X + CG_BAR_DX, row, CG_BAR_COLOR, CG_BAR_W, cargo_s16(fill));
}

// CP_248 F-3: one dispatching pass: EXIT leaves (done 1), POOL, SPLIT and DROP their actions, the
// list's choice POOL's join while a mark is pending (else nothing), the slider cargo_slider. After
// every dispatching pass the slider follows the list when the result was not the slider's and the
// current row changed.
static void cargo_pass(CargoBox *b)
{
    if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        switch ((uint16_t)b->res.id) {
        case CG_ID_EXIT:
            b->done = 1;
            break;
        case CG_ID_POOL:
            cargo_pool(b);
            break;
        case CG_ID_SPLIT:
            cargo_split(b);
            break;
        case CG_ID_DROP:
            cargo_drop(b);
            break;
        case CG_LIST_ID:
            if (b->pool != 0) {
                cargo_pool(b);
            }
            break;
        case CG_SLIDER_ID:
            cargo_slider(b);
            break;
        default:
            break;
        }
    }
    if ((uint16_t)b->res.id != CG_SLIDER_ID && b->list_rec.current != b->last) {
        gui_slider_sync(&b->scale, &b->slider, &b->list);
    }
    b->last = b->list_rec.current;
}

// The panel's buttons after its last one redrawn; no panel button, which the original read
// through at 0000:0000, is FATAL_PORT before the read (AD-17 (a); sysmenu_run refuses it first).
static void cargo_panel_next_redraw(void)
{
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "cargo_status_screen");
    }
    gui_redraw_buttons(g_panel_last_button->next);
}

// CP_248 F-7: the leave: cargo_load the amounts' sum (32-bit) / 4000, its low word (the hold
// rounded down, GD:RL-1); DEFAULT.CRG saved with the count; the row blocks freed (the row count of
// them, or rows[0] for none); LOOKCRG freed, the cursor erased, the dispatcher reset, the panel and
// its following buttons redrawn; the pointers freed, the keyboard back (0), the hold freed.
static void cargo_close(CargoBox *b)
{
    uint32_t sum = 0;
    for (int16_t i = 0; i < b->count; i++) {
        sum += b->cargo[i].amount;
    }
    g_world.game.ship.cargo_load = cargo_s16(cargo_ldiv(cargo_s32(sum), CG_LINE));
    cargo_file_save(b->cargo, str_cargo_view_default_crg, b->count);
    if (b->row_count == 0) {
        mem_free(b->rows[0], NULL);
    } else {
        for (int16_t i = 0; i < b->row_count; i++) {
            mem_free(b->rows[i], NULL);
        }
    }
    gui_controls_free(b->buttons);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    button_panel_redraw();
    cargo_panel_next_redraw();
    mem_free(b->rows, NULL);
    (void)kbd_set_passthrough(0);
    mem_free(b->cargo, NULL);
}

// TA-1.0.1.8 §4.6 (CP_248 F-1-F-12; D-2): CARGO STATUS. Without a ship (our type FFh) the box
// "YOU DON'T HAVE A SHIP!" in 20h and nothing else. Else the keyboard to the BIOS (7), the cursor
// hidden, the panel redrawn (saving left 0: AD-18), DEFAULT.CRG loaded; no record (a missing file
// too: the loaders' count 0, AD-17 (d)): the cursor shown, "NO CARGO." in the colour, the cursor
// erased, the dispatcher reset, the panel and its following buttons redrawn, the keyboard back.
// Else the rows, the box, its controls and the CARGO line drawn, the cursor shown, the screen
// presented and the dispatcher reset with the list. Once per tick until EXIT, the last line
// dropped, ESC or a right release (those two at once, without the pass's cursor and present): a
// pass with an event or a held control dispatches (cargo_pass). Then the close (cargo_close).
// FATAL_PORT "cargo_status_screen", none of which the shipped game forms, each before its access:
// a LOOKCRG control that is no button or has no record; a name without a NUL in its 31 bytes and a
// row of 32 characters or more; a filled slot without weapons_items; SPLIT's row block refused; a
// removal with a count word of 8000h or more (F-12; [DR-1.0.1 #259]); no panel button. error_exit
// 1F4h, 1FBh, 223h, 2F0h for a refused block, 239h for no LOOKCRG. The event and the result are
// zeroed once (CP_238 F-9 (d)).
// Original: SF3 cargo_status_screen (OVL18:09FC)
void cargo_status_screen(int16_t color)
{
    SJ_TRACE_FN();
    if (g_world.game.ship.type == CG_NO_SHIP) {
        gui_message_box(str_cargo_no_ship, CG_COLOR, 0, 0);
        return;
    }
    (void)kbd_set_passthrough(CG_PASSTHROUGH);
    mouse_hide();
    button_panel_redraw();
    int16_t count = 0;
    CARGO *cargo = cargo_file_load(str_cargo_view_default_crg, &count);
    if (count == 0) {
        mouse_show();
        gui_message_box(str_cargo_no_cargo, color, 0, 0);
        mouse_cursor_erase();
        (void)gui_dispatch(NULL, NULL, NULL, -1);
        button_panel_redraw();
        cargo_panel_next_redraw();
        (void)kbd_set_passthrough(0);
        return;
    }
    CargoBox box;
    memset(&box, 0, sizeof box);
    CargoBox *b = &box;
    b->cargo = cargo;
    b->count = count;
    b->color = color;
    cargo_rows_open(b);
    cargo_box(b);
    cargo_controls(b);
    cargo_line(b);
    gui_draw_controls(&b->list);
    mouse_show();
    drawbuf_present();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);

    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == CG_KEY_ESC || b->ev.type == CG_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            cargo_pass(b);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    cargo_close(b);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
