// [DR-1.0.1 #279] game/space: OVL07, trading with an enemy ship (TA-1.0.1.9 §2, §4.1, §4.2, §4.8,
// §12 seams 3 and 8, AD-1, AD-6, AD-10, AD-12; GD-1.0.1 RL-1, RL-8, PD-37, PD-76, PD-81, PD-82,
// §13; IP-1.0.1.9 T-5.2; coding plan CP_279 D-1 to D-9): trade_screen, LETS TRADE's menu,
// trade_say, the trader's words, and the two haggles, trade_sell and trade_buy, on the stream
// between DEFAULT.CRG and OP.CRG, with the strings only they read (TA-1.0.1.9 §4.2). The four read
// g_world, g_party, g_sf3 and g_rand (§12 seam 3); the trader's haggle is a rule of the trade,
// drawn in the order of its replies (seam 8). GD:PD-37: the menu's first choice is none; GD:PD-82:
// trade_buy refuses a purchase into a hold of 32,767 lines, trade_sell's append keeps C4's plain
// stop; GD:PD-76: both holds at full width; GD:PD-81: an emptied OP.CRG is the original's "no
// cargo". SJ_decomp src/sf3/OVL07.c and SF3's disassembly (linear 554B0-56948; the jump tables at
// OVL07:0A7E and OVL07:1273); docs/game/sf3-ports.md "Trading with an enemy ship (OVL07)",
// "Quirks". None pushes a save-under record (AD-12; CP_279 F-8): texts and fills go straight onto
// the target, the boxes keep their own.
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL07's strings under their original names with their DGROUP offsets (SF3.bin; CP_279 C-2): this
// file is their only reader. "OUT OF CARGO SPACE." (3A34), the shop's, is space_internal.h's.
SPACE_STRING(str_trade_more, 5, "MORE");                                      /* 179A */
SPACE_STRING(str_trade_default_crg, 12, "default.crg");                       /* 179F */
SPACE_STRING(str_trade_ok, 4, "OK.");                                         /* 17AB */
SPACE_STRING(str_trade_bit_more, 19, "I WANT A BIT MORE.");                   /* 17AF */
SPACE_STRING(str_trade_lot_more, 19, "I WANT A LOT MORE.");                   /* 17C2 */
SPACE_STRING(str_trade_forget_it, 11, "FORGET IT.");                          /* 17D5 */
SPACE_STRING(str_trade_offer_fmt, 36, "I'LL GIVE YOU %ld GOLD FOR YOUR %s."); /* 17E0 */
SPACE_STRING(str_trade_short_of_cash_fmt, 69,
             "HMM... I AM A BIT SHORT OF CASH. WILL YOU TAKE %ld GOLD FOR YOUR %s?"); /* 1804 */
SPACE_STRING(str_trade_op_crg, 7, "op.crg");                                          /* 1849 */
SPACE_STRING(str_trade_dont_want_fmt, 50,
             "I DON'T WANT IT THAT BAD, I'LL GIVE YOU %ld GOLD."); /* 1850 */
SPACE_STRING(str_trade_be_fair_higher, 47,
             "BE FAIR! THERE IS NO PROFIT IN A HIGHER PRICE!");                         /* 1882 */
SPACE_STRING(str_trade_bad_faith, 41, "YOU ARE BARGINING IN BAD FAITH, GOODBYE!");      /* 18B1 */
SPACE_STRING(str_trade_no_cargo, 25, "We have no cargo, Capt'n");                       /* 18DA */
SPACE_STRING(str_trade_bit_less, 22, "I'LL GIVE A BIT LESS.");                          /* 18F3 */
SPACE_STRING(str_trade_lot_less, 22, "I'LL GIVE A LOT LESS.");                          /* 1909 */
SPACE_STRING(str_trade_ask_fmt, 27, "I WANT %ld GOLD FOR MY %s.");                      /* 191F */
SPACE_STRING(str_trade_player_short_fmt, 39, "I SEE YOU ARE SHORT OF CASH! (MAX %ld)"); /* 193A */
SPACE_STRING(str_trade_worth_more_fmt, 33, "ITS WORTH MORE, I WANT %ld GOLD.");         /* 1961 */
SPACE_STRING(str_trade_be_fair_lower, 46,
             "BE FAIR! THERE IS NO PROFIT IN A LOWER PRICE!");                    /* 1982 */
SPACE_STRING(str_trade_no_cargo_to_sell, 33, "We have no cargo to sell to you."); /* 19B0 */
SPACE_STRING(str_trade_want_buy, 15, "I WANT TO BUY.");                           /* 19D1 */
SPACE_STRING(str_trade_want_sell, 16, "I WANT TO SELL.");                         /* 19E0 */
SPACE_STRING(str_trade_lets_trade, 16, "OK, LETS TRADE.");                        /* 19F0 */

// The constants (CP_279 F-1 to F-7): the say box, its text and the MORE box; the choices' box,
// column, rows and colour; the buttons' bits, the menu's and the haggles' walks, the ids and the
// keys; the stream's range, the percent, the value's shift and ton, the markets; the sale's draws
// (L 90-109, o 30-79, the short-of-cash step 10-19, the floor 10), the purchase's (a 100-149, F
// 81-110), the haggles' chances and steps; the bad faith's bound; the menu's choice before any.
enum {
    TRADE_FILL = 0x27,
    SAY_X1 = 0xB9,
    SAY_Y1 = 0x72,
    SAY_X2 = 0x133,
    SAY_Y2 = 0x86,
    SAY_COLOR = 0x10,
    SAY_ROW0 = 1,
    SAY_ROW_STEP = 7,
    SAY_LINES = 3,
    LINE_BUF = 110,
    LINE_WIDTH = 110,
    MORE_COLOR = 0x20,
    MORE_DX = 0x5A,
    MORE_DY = -0x1E,
    CHOICE_X1 = 0xB7,
    CHOICE_Y1 = 0x29,
    CHOICE_X2 = 0x137,
    CHOICE_Y2 = 0x61,
    CHOICE_X = 0xD3,
    CHOICE_Y = 0x2F,
    CHOICE_STEP = 0x0E,
    TRADE_COLOR = 0x20,
    STATE_ENABLED = 0x0001,
    FLAG_DISABLED = 0x0080,
    FLAG_DRAW = 0x0001,
    SCREEN_ENABLED = 2,
    HAGGLE_BUTTONS = 4,
    ID_FIRST = 0x14,
    ID_SECOND = 0x15,
    ID_THIRD = 0x16,
    ID_FOURTH = 0x17,
    ID_EXIT = 0x18,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    RAND_RANGE = 0x8000,
    PERCENT = 100,
    FIX_SHIFT = 12,
    TRADE_TON = 4000,
    MARKETS = 6,
    SELL_L_SPAN = 20,
    SELL_L_BASE = 90,
    SELL_O_SPAN = 50,
    SELL_O_BASE = 30,
    SELL_O_MIN = 10,
    SHORT_SPAN = 10,
    SHORT_BASE = 10,
    BUY_A_SPAN = 50,
    BUY_A_BASE = 100,
    BUY_F_TOP = 110,
    BUY_F_SPAN = 30,
    BIT_CHANCE = 40,
    LOT_CHANCE = 75,
    BIT_SPAN = 10,
    LOT_GIVE_SPAN = 20,
    LOT_SELL_RAISE_SPAN = 35,
    LOT_BUY_LOWER_SPAN = 30,
    STEP_SMALL = 1,
    STEP_BIG = 5,
    BAD_FAITH = 2,
    TRADE_NO_CHOICE = -1,
    HOLD_MOST = 0x7FFF
};
_Static_assert(sizeof((CARGO *)NULL)->port_percent / sizeof((CARGO *)NULL)->port_percent[0] ==
                   MARKETS,
               "+0C: six market percents");
_Static_assert(sizeof((CARGO *)NULL)->name == 31, "+1E: a name's 31 bytes");

// rng's next draw scaled by span (r x span / 8000h, LXMUL@ and LDIV@ truncating, so a negative span
// gives 0 or less). A macro, so that a trace build records the draw under the ported function's
// name (sf3_shop.c's SHOP_DRAW).
#define TRADE_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// A long as the original's signed value, without an implementation-defined conversion; a + b, a - b
// and a * b in 32 bits, as add/adc, sub/sbb and LXMUL@ wrap; a / b as Borland's LDIV@, truncating;
// LXLSH@ and LXRSH@ (arithmetic) by 12 (sf3_jobs.c's, CP_279 D-1). No caller divides by 0 (F-7
// (b): the percent is tested, the other divisors are constants). The 16-bit counts and percents
// stay inside int16_t (trade_remove's count - 1 is checked first).
static int32_t trade_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }
static int32_t trade_add(int32_t a, int32_t b) { return trade_s32((uint32_t)a + (uint32_t)b); }
static int32_t trade_sub(int32_t a, int32_t b) { return trade_s32((uint32_t)a - (uint32_t)b); }
static int32_t trade_mul(int32_t a, int32_t b) { return trade_s32((uint32_t)a * (uint32_t)b); }
static int32_t trade_ldiv(int32_t a, int32_t b)
{
    return trade_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}
static int32_t trade_shl12(int32_t v) { return trade_s32((uint32_t)v << FIX_SHIFT); }
static int32_t trade_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t fill = (u & 0x80000000u) != 0u ? ~(0xFFFFFFFFu >> FIX_SHIFT) : 0u;
    return trade_s32((u >> FIX_SHIFT) | fill);
}

// CP_279 F-3, C-5 (D-1; R-3): the record's value, not the shops' or the jobs': ((amount
// zero-extended << 12) / 4000 x price) >> 12 for every price (no 1,000,000 path), then with the
// enemy market's percent (the byte zero-extended, the word signed) not 0, v + (v x 100) / pct (GD
// §13: the percent inverted). 32 bits wrapping. The market is checked by trade_pick.
static int32_t trade_value(const CARGO *rec)
{
    int32_t v = trade_sar12(
        trade_mul(trade_ldiv(trade_shl12((int32_t)rec->amount), TRADE_TON), rec->price));
    int32_t pct = rec->port_percent[g_world.enemy_crew.enemy_market];
    if (pct != 0) {
        v = trade_add(v, trade_ldiv(trade_mul(v, PERCENT), pct));
    }
    return v;
}

// (v x k) / 100 in 32 bits: the sale's offer at o, the purchase's ask at a.
static int32_t trade_price(int32_t v, int16_t k) { return trade_ldiv(trade_mul(v, k), PERCENT); }

// The sale's shown offer: the price at o capped at the enemy's gold (signed 32).
static int32_t trade_offer_capped(int32_t v, int16_t o)
{
    int32_t offer = trade_price(v, o);
    return offer > g_world.enemy_crew.enemy_gold ? g_world.enemy_crew.enemy_gold : offer;
}

// --------------------------------------------------------------------------------- trade_say

// The say box (B9h, 72h)-(133h, 86h) filled in 27h and marked, the colour 10h set for the text.
static void trade_say_clear(void)
{
    RECT r = {SAY_X1, SAY_Y1, SAY_X2, SAY_Y2};
    gfx_set_color(TRADE_FILL);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    gfx_set_color(SAY_COLOR);
}

// TA-1.0.1.9 §4.8 (CP_279 D-3; F-1, F-7 (c); R-2; GD:RL-1): the trader's words, parley_say's steps
// with OVL07's own "MORE": the say box cleared; in the current font and colour 10h at x BAh, rows
// 72h + 1 + 7k. A line: characters appended while the line, measured before each append, is
// narrower than 110 px; with text left, the line is cut back to its last space (kept at its end)
// and the text resumes after it, or, with no space, the line is its first character alone and the
// text resumes at the second. After the third line with text left: the cursor drawn, the screen
// presented, the box "MORE" in 20h at (5Ah, -1Eh), the dispatcher reset with parley_buttons, the
// cursor erased and the box cleared, the rows from the first. AD-17 (c): a write at the line's
// index 110 is FATAL_PORT "trade_say" before it.
// Original: SF3 trade_say (OVL07:0000)
void trade_say(char *text)
{
    SJ_TRACE_FN();
    trade_say_clear();
    int16_t row = SAY_ROW0;
    int16_t lines = 0;
    char line[LINE_BUF];
    while (*text != '\0') {
        int16_t j = 0;
        line[0] = '\0';
        while (text_width(line) < LINE_WIDTH && *text != '\0') {
            if (j + 1 >= LINE_BUF) {
                proc_fatal(FATAL_PORT, 0, "trade_say");
            }
            line[j] = *text;
            line[j + 1] = '\0';
            j++;
            text++;
        }
        if (*text != '\0') {
            while (line[j] != ' ' && j != 0) {
                j--;
                text--;
            }
            text++;
            line[j + 1] = '\0';
        }
        text_move_to(SAY_X1 + 1, (int16_t)(SAY_Y1 + row));
        text_draw(line);
        row = (int16_t)(row + SAY_ROW_STEP);
        lines++;
        if (lines == SAY_LINES && *text != '\0') {
            mouse_cursor_draw();
            drawbuf_present();
            gui_message_box(str_trade_more, MORE_COLOR, MORE_DX, MORE_DY);
            (void)gui_dispatch(g_sf3.parley_buttons, NULL, NULL, -1);
            mouse_cursor_erase();
            trade_say_clear();
            row = SAY_ROW0;
            lines = 0;
        }
    }
}

// ------------------------------------------------------------------------ the shared steps

// Port-only, drawing nothing of their own beyond what the original's inline steps draw.

// The choices' box (B7h, 29h)-(137h, 61h) filled in 27h and marked.
static void trade_choices_box(void)
{
    RECT r = {CHOICE_X1, CHOICE_Y1, CHOICE_X2, CHOICE_Y2};
    gfx_set_color(TRADE_FILL);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
}

// The texts shadowed in 20h at (D3h, 2Fh + 0Eh i).
static void trade_choices_texts(const char *const *texts, int n)
{
    for (int i = 0; i < n; i++) {
        text_draw_shadowed(CHOICE_X, (int16_t)(CHOICE_Y + CHOICE_STEP * i), TRADE_COLOR, texts[i]);
    }
}

// The first n buttons of the chain enabled (state | 1, flags & ~80h | 1) and drawn; returns the
// button after them. F-7 (c): a chain shorter than n, whose NULL the original wrote through, is
// FATAL_PORT fn before the write.
static GADGET *trade_buttons_enable(GADGET *buttons, int n, const char *fn)
{
    GADGET *g = buttons;
    for (int i = 0; i < n; i++) {
        if (g == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        g->state |= STATE_ENABLED;
        g->flags = (uint16_t)((g->flags & ~(unsigned)FLAG_DISABLED) | FLAG_DRAW);
        gui_button_draw(g);
        g = g->next;
    }
    return g;
}

// One input pass (CP_279 F-2, F-4): a tick waited, the cursor erased, the code 0; on an event its
// code, and ESC or a right release (tested on a new event only) leave the pass at once; with a code
// or g_gui_state the dispatch with the chain's first id, which reports or not.
typedef enum { TRADE_PASS_NONE, TRADE_PASS_LEAVE, TRADE_PASS_REPORT } TradePass;

static TradePass trade_input(GADGET *buttons, INPUT_EVENT *ev, GUI_RESULT *res)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
    mouse_cursor_erase();
    int16_t code = 0;
    if (input_get(ev) != 0) {
        code = ev->code;
        if (code == KEY_ESC || ev->type == EV_RIGHT_RELEASE) {
            return TRADE_PASS_LEAVE;
        }
    }
    if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, res, ev, buttons->id) != 0) {
        return TRADE_PASS_REPORT;
    }
    return TRADE_PASS_NONE;
}

// The cursor drawn and the screen presented: a pass's end.
static void trade_pass_end(void)
{
    mouse_cursor_draw();
    drawbuf_present();
}

// A haggle's file loaded (CP_279 F-3, F-5; F-7 (d): count 0 for a missing file, TA-1.0.1.8 §4.4,
// AD-24). A count of 0 shows empty_text in 20h at (0, 0) and resets the dispatcher with
// parley_buttons (GD:PD-81 for OP.CRG): NULL, nothing saved or freed.
static CARGO *trade_load(const char *name, int16_t *count, const char *empty_text)
{
    *count = 0;
    CARGO *block = cargo_file_load(name, count);
    if (*count == 0) {
        gui_message_box(empty_text, TRADE_COLOR, 0, 0);
        (void)gui_dispatch(g_sf3.parley_buttons, NULL, NULL, -1);
    }
    return block;
}

// The drawn record (CP_279 F-7 (c), each FATAL_PORT fn before its access): an index below 0, which
// a count word of 8000h or more draws; the enemy market above 5, read past port_percent; a name
// without a NUL in its 31 bytes, which "%s" reads past.
static CARGO *trade_pick(CARGO *block, int16_t index, const char *fn)
{
    if (index < 0 || g_world.enemy_crew.enemy_market >= MARKETS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    CARGO *rec = &block[index];
    if (memchr(rec->name, '\0', sizeof rec->name) == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return rec;
}

// A haggle's screen (CP_279 F-3, F-5): the cursor erased, the choices' box with the four texts,
// the words (formatted by the caller), the first four buttons enabled and drawn (the fifth
// untouched; FATAL_PORT fn for a chain under four), the cursor drawn, the screen presented, the
// dispatcher reset with the chain.
static void trade_haggle_show(GADGET *buttons, const char *const *texts, char *words,
                              const char *fn)
{
    mouse_cursor_erase();
    trade_choices_box();
    trade_choices_texts(texts, HAGGLE_BUTTONS);
    trade_say(words);
    (void)trade_buttons_enable(buttons, HAGGLE_BUTTONS, fn);
    trade_pass_end();
    (void)gui_dispatch(buttons, NULL, NULL, -1);
}

// The sold or bought record removed (CP_279 F-4, F-5): below the count's last line the records
// after it move down one place (GD:PD-76, TA-1.0.1.9 §4.8: as CARGO records, memmove of size_t
// bytes; the original's 16-bit size), the count one less in 16 bits. F-7 (c): a count of 8000h,
// whose count - 1 wraps to 7FFFh past the block, is FATAL_PORT fn before the move; any other
// negative count moves nothing.
static void trade_remove(CARGO *block, int16_t index, int16_t *count, const char *fn)
{
    if (*count == INT16_MIN) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    int16_t last = (int16_t)(*count - 1);
    if (index < last) {
        memmove(&block[index], &block[index + 1], (size_t)(last - index) * sizeof *block);
    }
    *count = last;
}

// CP_279 F-6: after a pass with bad faith shown more than twice: the cursor erased, "YOU ARE
// BARGINING IN BAD FAITH, GOODBYE!", the choices' box filled and marked, the pass's end; then while
// not done, passes until one reports (done); ESC or a right release leaves the wait not done, into
// one more main pass (GD:RL-1: kept). Returns done.
static bool trade_bad_faith(GADGET *buttons, INPUT_EVENT *ev, GUI_RESULT *res, bool done)
{
    mouse_cursor_erase();
    trade_say((char *)str_trade_bad_faith);
    trade_choices_box();
    trade_pass_end();
    while (!done) {
        TradePass p = trade_input(buttons, ev, res);
        if (p == TRADE_PASS_LEAVE) {
            return false;
        }
        if (p == TRADE_PASS_REPORT) {
            done = true;
        }
        trade_pass_end();
    }
    return true;
}

// A haggle's end: the hold saved with the count (a negative count its word alone) and freed.
static void trade_end(CARGO *block, const char *name, int16_t count)
{
    cargo_file_save(block, name, count);
    mem_free(block, NULL);
}

// --------------------------------------------------------------------------------- trade_sell

static const char *const g_trade_sell_texts[HAGGLE_BUTTONS] = {
    str_trade_ok, str_trade_bit_more, str_trade_lot_more, str_trade_forget_it};

// TA-1.0.1.9 §4.8 (CP_279 D-5; F-3, F-4, F-6, F-7): our cargo offered to the trader. DEFAULT.CRG
// loaded; none: "We have no cargo, Capt'n", the dispatcher reset with parley_buttons, the return.
// Draws: the record (count x r) / 8000h, the limit L = (r x 20) / 8000h + 90 and the offer's
// percent o = (r x 50) / 8000h + 30; the record's value (trade_value). The screen: OK., I WANT A
// BIT MORE., I WANT A LOT MORE., FORGET IT. and "I'LL GIVE YOU %ld GOLD FOR YOUR %s." of the offer
// (v x o) / 100 capped at the enemy's gold. Each pass (ESC or a right release ends the haggle): OK
// takes the uncapped offer; above the enemy's gold o falls by (r x 10) / 8000h + 10 (at least 10)
// and "HMM... WILL YOU TAKE %ld GOLD FOR YOUR %s?" of the new uncapped offer; else sold: the
// enemy's gold less it, the captain's more, the record appended to OP.CRG (GD:PD-82: C4's plain
// stop at 32,767 lines, no refusal), removed from the hold (GD:PD-76: at full width), done. BIT
// MORE below L: a d100 below 40 lowers o by (r x 10) / 8000h + 1 (at least 10) with "I DON'T WANT
// IT THAT BAD, I'LL GIVE YOU %ld GOLD.", else raises it by (r x 10) / 8000h + 5 (at most L) with
// the offer; at L or more bad faith + 1, "BE FAIR! ... HIGHER PRICE!". LOT MORE the same with 75,
// (r x 20) / 8000h + 1 and (r x 35) / 8000h + 5. 17h and 18h done. Bad faith above 2: F-6's wait.
// The end: DEFAULT.CRG saved with the count, the block freed. GD §13: the percent inverted.
// Original: SF3 trade_sell (OVL07:016E)
void trade_sell(GADGET *buttons)
{
    SJ_TRACE_FN();
    int16_t count = 0;
    CARGO *block = trade_load(str_trade_default_crg, &count, str_trade_no_cargo);
    if (count == 0) {
        return;
    }
    int16_t index = TRADE_DRAW(&g_rand, count);
    int16_t bad = 0;
    int16_t limit = (int16_t)(TRADE_DRAW(&g_rand, SELL_L_SPAN) + SELL_L_BASE);
    int16_t o = (int16_t)(TRADE_DRAW(&g_rand, SELL_O_SPAN) + SELL_O_BASE);
    CARGO *rec = trade_pick(block, index, "trade_sell");
    int32_t v = trade_value(rec);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_offer_fmt,
             (long)trade_offer_capped(v, o), rec->name);
    trade_haggle_show(buttons, g_trade_sell_texts, g_sprintf_buf, "trade_sell");
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    bool done = false;
    while (!done) {
        TradePass p = trade_input(buttons, &ev, &res);
        if (p == TRADE_PASS_LEAVE) {
            break; // straight to the end, without this pass's cursor and present
        }
        if (p == TRADE_PASS_REPORT) {
            switch (res.id) {
            case ID_FIRST: {
                int32_t offer = trade_price(v, o);
                if (offer > g_world.enemy_crew.enemy_gold) {
                    o = (int16_t)(o - (TRADE_DRAW(&g_rand, SHORT_SPAN) + SHORT_BASE));
                    if (o < SELL_O_MIN) {
                        o = SELL_O_MIN;
                    }
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_short_of_cash_fmt,
                             (long)trade_price(v, o), rec->name);
                    trade_say(g_sprintf_buf);
                    break;
                }
                done = true;
                g_world.enemy_crew.enemy_gold = trade_sub(g_world.enemy_crew.enemy_gold, offer);
                g_party.crew[0].gold = trade_add(g_party.crew[0].gold, offer);
                // [DR-1.0.1 #279] GD:PD-82, TA-1.0.1.9 §4.8: OP.CRG's append keeps C4's plain stop
                // at 32,767 lines; the sale is paid, no refusal.
                cargo_file_append(rec, str_trade_op_crg);
                // [DR-1.0.1 #279] GD:PD-76, TA-1.0.1.9 §4.8: the hold moved at full width.
                trade_remove(block, index, &count, "trade_sell");
                if (count == 0) {
                    done = true;
                }
                break;
            }
            case ID_SECOND:
            case ID_THIRD: {
                if (o >= limit) {
                    bad++;
                    trade_say((char *)str_trade_be_fair_higher);
                    break;
                }
                bool lot = res.id == ID_THIRD;
                if (TRADE_DRAW(&g_rand, PERCENT) < (lot ? LOT_CHANCE : BIT_CHANCE)) {
                    o = (int16_t)(o - (TRADE_DRAW(&g_rand, lot ? LOT_GIVE_SPAN : BIT_SPAN) +
                                       STEP_SMALL));
                    if (o < SELL_O_MIN) {
                        o = SELL_O_MIN;
                    }
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_dont_want_fmt,
                             (long)trade_offer_capped(v, o));
                } else {
                    o = (int16_t)(o + (TRADE_DRAW(&g_rand, lot ? LOT_SELL_RAISE_SPAN : BIT_SPAN) +
                                       STEP_BIG));
                    if (o > limit) {
                        o = limit;
                    }
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_offer_fmt,
                             (long)trade_offer_capped(v, o), rec->name);
                }
                trade_say(g_sprintf_buf);
                break;
            }
            case ID_FOURTH:
            case ID_EXIT:
                done = true;
                break;
            default:
                break;
            }
        }
        trade_pass_end();
        if (bad > BAD_FAITH) {
            done = trade_bad_faith(buttons, &ev, &res, done);
        }
    }
    trade_end(block, str_trade_default_crg, count);
}

// --------------------------------------------------------------------------------- trade_buy

static const char *const g_trade_buy_texts[HAGGLE_BUTTONS] = {
    str_trade_ok, str_trade_bit_less, str_trade_lot_less, str_trade_forget_it};

// TA-1.0.1.9 §4.8, AD-6 (CP_279 D-6; F-5, F-6, F-7): the trader's cargo bought. OP.CRG loaded; none
// (GD:PD-81: a tribute's empty file too): "We have no cargo to sell to you.", the dispatcher reset
// with parley_buttons, the return. Draws: the record (count x r) / 8000h, the ask's percent a =
// (r x 50) / 8000h + 100 and its floor F = 110 - (r x 30) / 8000h; the record's value. The screen:
// OK., I'LL GIVE A BIT LESS., I'LL GIVE A LOT LESS., FORGET IT. and "I WANT %ld GOLD FOR MY %s."
// of the ask (v x a) / 100, never capped. Each pass (ESC or a right release ends the haggle): OK
// above the captain's gold (signed 32) "I SEE YOU ARE SHORT OF CASH! (MAX %ld)" of the gold; else
// done, then GD:PD-82's refusal, else bought: the enemy's gold more, the captain's less, the record
// appended to DEFAULT.CRG, removed from OP.CRG (GD:PD-76: at full width). BIT LESS above F: a d100
// below 40 raises a by (r x 10) / 8000h + 1 with "ITS WORTH MORE, I WANT %ld GOLD.", else lowers it
// by (r x 10) / 8000h + 5 (at least F) with the ask; at F or less bad faith + 1, "BE FAIR! ...
// LOWER PRICE!". LOT LESS the same with 75, (r x 20) / 8000h + 1 and (r x 30) / 8000h + 1. 17h and
// 18h done. Bad faith above 2: F-6's wait. The end: OP.CRG saved with the count, the block freed.
// GD §13: the hold's capacity is not tested and cargo_load is not recomputed.
// Original: SF3 trade_buy (OVL07:0A88)
void trade_buy(GADGET *buttons)
{
    SJ_TRACE_FN();
    int16_t count = 0;
    CARGO *block = trade_load(str_trade_op_crg, &count, str_trade_no_cargo_to_sell);
    if (count == 0) {
        return;
    }
    int16_t index = TRADE_DRAW(&g_rand, count);
    int16_t bad = 0;
    int16_t a = (int16_t)(TRADE_DRAW(&g_rand, BUY_A_SPAN) + BUY_A_BASE);
    int16_t least = (int16_t)(BUY_F_TOP - TRADE_DRAW(&g_rand, BUY_F_SPAN));
    CARGO *rec = trade_pick(block, index, "trade_buy");
    int32_t v = trade_value(rec);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_ask_fmt, (long)trade_price(v, a),
             rec->name);
    trade_haggle_show(buttons, g_trade_buy_texts, g_sprintf_buf, "trade_buy");
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    bool done = false;
    while (!done) {
        TradePass p = trade_input(buttons, &ev, &res);
        if (p == TRADE_PASS_LEAVE) {
            break; // straight to the end, without this pass's cursor and present
        }
        if (p == TRADE_PASS_REPORT) {
            switch (res.id) {
            case ID_FIRST: {
                int32_t price = trade_price(v, a);
                if (price > g_party.crew[0].gold) {
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_player_short_fmt,
                             (long)g_party.crew[0].gold);
                    trade_say(g_sprintf_buf);
                    break;
                }
                done = true;
                // [DR-1.0.1 #279] GD:PD-82, TA-1.0.1.9 §4.8, AD-6: the gold covers the price, but a
                // hold of 32,767 lines takes no line: the shop's box, and the purchase ends unpaid;
                // the end path writes OP.CRG back as loaded and the menu comes back.
                if (space_hold_count() == HOLD_MOST) {
                    gui_message_box(str_shop_out_of_space, TRADE_COLOR, 0, 0);
                    break;
                }
                g_world.enemy_crew.enemy_gold = trade_add(g_world.enemy_crew.enemy_gold, price);
                g_party.crew[0].gold = trade_sub(g_party.crew[0].gold, price);
                cargo_file_append(rec, str_trade_default_crg);
                // [DR-1.0.1 #279] GD:PD-76, TA-1.0.1.9 §4.8: OP.CRG moved at full width.
                trade_remove(block, index, &count, "trade_buy");
                if (count == 0) {
                    done = true;
                }
                break;
            }
            case ID_SECOND:
            case ID_THIRD: {
                if (a <= least) {
                    bad++;
                    trade_say((char *)str_trade_be_fair_lower);
                    break;
                }
                bool lot = res.id == ID_THIRD;
                if (TRADE_DRAW(&g_rand, PERCENT) < (lot ? LOT_CHANCE : BIT_CHANCE)) {
                    a = (int16_t)(a + (TRADE_DRAW(&g_rand, lot ? LOT_GIVE_SPAN : BIT_SPAN) +
                                       STEP_SMALL));
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_worth_more_fmt,
                             (long)trade_price(v, a));
                } else {
                    a = (int16_t)(a - (lot ? TRADE_DRAW(&g_rand, LOT_BUY_LOWER_SPAN) + STEP_SMALL
                                           : TRADE_DRAW(&g_rand, BIT_SPAN) + STEP_BIG));
                    if (a < least) {
                        a = least;
                    }
                    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_trade_ask_fmt,
                             (long)trade_price(v, a), rec->name);
                }
                trade_say(g_sprintf_buf);
                break;
            }
            case ID_FOURTH:
            case ID_EXIT:
                done = true;
                break;
            default:
                break;
            }
        }
        trade_pass_end();
        if (bad > BAD_FAITH) {
            done = trade_bad_faith(buttons, &ev, &res, done);
        }
    }
    trade_end(block, str_trade_op_crg, count);
}

// ------------------------------------------------------------------------------ trade_screen

static const char *const g_trade_menu_texts[SCREEN_ENABLED] = {str_trade_want_buy,
                                                               str_trade_want_sell};

// TA-1.0.1.9 §4.8 (CP_279 D-4; F-2, F-7): LETS TRADE's menu until EXIT. Each round: the cursor
// erased, the choices' box with "I WANT TO BUY." and "I WANT TO SELL.", "OK, LETS TRADE." said, the
// first two buttons enabled and drawn, from the third each that has a next disabled (state & ~1,
// flags | 80h) and not drawn, the last untouched; the dispatcher reset with the chain, the cursor
// drawn, the screen presented. Passes until a pick: 14h BUY (choice 0), 15h SELL (choice 1), 18h
// EXIT (leave); ESC or a right release leave the wait with no pick. Then EXIT returns (the cursor
// erased); else choice 1 trade_sell, choice 0 trade_buy, and the menu again. FATAL_PORT
// "trade_screen" for a chain under three buttons, before the write or the read through its NULL.
// Original: SF3 trade_screen (OVL07:127D)
void trade_screen(GADGET *buttons)
{
    SJ_TRACE_FN();
    // [DR-1.0.1 #279] GD:PD-37, TA-1.0.1.9 §4.8: the last choice starts as none (the original's
    // unset word), so ESC before any choice runs neither haggle and the menu comes back; after a
    // choice ESC repeats it, as the original.
    int16_t choice = TRADE_NO_CHOICE;
    bool leave = false;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!leave) {
        mouse_cursor_erase();
        trade_choices_box();
        trade_choices_texts(g_trade_menu_texts, SCREEN_ENABLED);
        trade_say((char *)str_trade_lets_trade);
        GADGET *g = trade_buttons_enable(buttons, SCREEN_ENABLED, "trade_screen");
        if (g == NULL) {
            proc_fatal(FATAL_PORT, 0, "trade_screen");
        }
        while (g->next != NULL) {
            g->state = (uint16_t)(g->state & ~(unsigned)STATE_ENABLED);
            g->flags |= FLAG_DISABLED;
            g = g->next;
        }
        (void)gui_dispatch(buttons, NULL, NULL, -1);
        trade_pass_end();
        bool picked = false;
        while (!picked) {
            TradePass p = trade_input(buttons, &ev, &res);
            if (p == TRADE_PASS_LEAVE) {
                break; // out of the wait, without this pass's cursor and present
            }
            if (p == TRADE_PASS_REPORT) {
                if (res.id == ID_FIRST) {
                    picked = true;
                    choice = 0;
                } else if (res.id == ID_SECOND) {
                    picked = true;
                    choice = 1;
                } else if (res.id == ID_EXIT) {
                    picked = true;
                    leave = true;
                }
            }
            trade_pass_end();
        }
        if (leave || choice == TRADE_NO_CHOICE) {
            continue;
        }
        if (choice != 0) {
            trade_sell(buttons);
        } else {
            trade_buy(buttons);
        }
    }
    mouse_cursor_erase();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
