// [DR-1.0.1 #100] game/shared's inventory module (TA-1.0.1.4 §4.6, AD-1, AD-7, AD-9 (j); coding
// plan CP_100 D-1-D-5): SJ_decomp src/common/inventory.c (SJ OVL08, OTC OVL05, SF3 OVL21), its two
// functions in the original's order, their texts, the item type names and the geometry const data.
// Behaviour: SJ_decomp docs/game/inventory.md "The inventory screen", "Readying rules" and
// "Quirks", read with the disassembly (work/xmatch/disasm_sj.txt 0x3cbb0-0x3ec87), which fixes
// JOIN's direction and the controls' fields (TA-1.0.1.4 §4.6's clarification). TRADE's box gets the
// local di, which follows the original's DI (AD-7); the six accesses the original made outside
// what it addressed are FATAL_PORT before the access (AD-9 (j)). The texts are the binary's (SJ
// DGROUP 0E60-0ED1 and 0EDC-1138).
#include "game/shared/shared.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/world/world.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every copy below is of a text whose length is checked first into a buffer sized for it, as the
// original's strcpy; the analyzer asks for Annex K's _s functions, which are not portable C
// (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP:0E1C's 17 far pointers to DGROUP:0E60-0ED1, by item type 0-16.
static const char *const g_item_type_names[17] = {
    "NONE",        "GLOVES",    "BRACERS", "GIRDLE", "AMULET",    "HELMET",
    "BOOK",        "RING",      "CLOAK",   "ARMOUR", "WEAPON",    "BOOTS",
    "MISC. MAGIC", "FURNITURE", "POTION",  "SHIELD", "WAND / ROD"};

// SJ DGROUP:0EDC-1138: the refusals, the blocks' names, the rows' formats and the screen's texts.
static const char str_you_are_the_wrong_alignment[] = "YOU ARE THE WRONG ALIGNMENT.";
static const char str_you_are_the_wrong_class[] = "YOU ARE THE WRONG CLASS.";
static const char str_you_are_the_wrong_race[] = "YOU ARE THE WRONG RACE.";
static const char str_may_not_ready_another_s_fmt[] = "MAY NOT READY ANOTHER %s.";
static const char str_weapon_is_two_handed_may_not_ready[] =
    "WEAPON IS TWO HANDED, MAY NOT READY SHIELD.";
static const char str_may_not_ready_two_handed_weapon_unless[] =
    "MAY NOT READY TWO HANDED WEAPON UNLESS SHIELD IS PUT AWAY.";
static const char str_view_item[] = "view item";
static const char str_inventory_screen_s_x_d_fmt[] = "%-sx%d";
static const char str_inventory_screen_s_fmt[] = "%-s";
static const char str_no_items[] = "No Items.";
static const char str_itmlook[] = "itmlook";
static const char str_gold_pieces[] = "GOLD PIECES:";
static const char str_inventory_screen_ld_fmt[] = "%ld";
static const char str_select_character_to_pool_gold_to[] = "Select Character to Pool GOLD To";
static const char str_drop_s_fmt[] = "Drop %s?";
static const char str_no_items_left[] = "No Items Left.";
static const char str_enter_amount_of_gold_to_trade[] = "Enter amount of Gold to Trade:";
static const char str_select_character_to_trade_gold_to[] = "Select Character to Trade GOLD To";
static const char str_you_dont_have_that_much_gold[] = "You don't have that much gold.";
static const char str_select_item_to_pool_with[] = "SELECT ITEM TO POOL WITH";
static const char str_cant_pool_item_with_itself[] = "Can't pool item with itself.";
static const char str_not_the_same_type_of_item[] = "Not the same type of item.";
static const char str_cant_split_no_room[] = "CAN'T SPLIT, NO ROOM.";
static const char str_only_have_one_s_fmt[] = "Only have one %s.";
static const char str_select_character_to_give_to[] = "Select Character to Give To";
static const char str_inventory_screen_view_itm_mn[] = "view itm mn";
static const char str_s_has_no_place_to_put_it_fmt[] = "%s, HAS NO PLACE TO PUT IT.";

// item_can_ready's constants (0x3cbb0-0x3d056): the item slots, the types it names, the bits it
// tests and the race it checks.
enum {
    INV_SLOTS = 16,
    INV_TYPES = 17,
    INV_TYPE_RING = 0x07,
    INV_TYPE_WEAPON = 0x0A,
    INV_TYPE_FURNITURE = 0x0D,
    INV_TYPE_SHIELD = 0x0F,
    INV_RACE_MONSTER = 6
};

// The ITEM bits: flags bit 0 identified, bit 6 readied, bit 7 cleared on a split-off copy; the
// traits' bit 6 two-handed.
#define INV_ITEM_IDENTIFIED 0x0001u
#define INV_ITEM_READIED 0x0040u
#define INV_ITEM_KEEP_SPLIT 0xFF7Fu
#define INV_ITEM_KEEP_GIVE 0xFFBFu
#define INV_TRAIT_TWO_HANDED 0x40u

// inventory_screen's constants (0x3d057-0x3ec87), offsets from (x, y): the panel (x + 2, y + 2)
// 135 x 116 with flags 40h; the title band 84h wide at (x, y + 4) and its rectangle; the list and
// slider with their records; "GOLD PIECES:", the gold and its rectangle; the panel's dirty
// rectangle; the blocks and buffers; the ids; the events and the slider's bits.
enum {
    INV_PASSTHROUGH = 7,
    INV_PANEL_X = 2,
    INV_PANEL_Y = 2,
    INV_PANEL_W = 0x87,
    INV_PANEL_H = 0x74,
    INV_PANEL_FLAGS = 0x40,
    INV_TITLE_W = 0x84,
    INV_TITLE_Y = 4,
    INV_BAND_X1 = 4,
    INV_BAND_Y1 = 2,
    INV_BAND_X2 = 0x82,
    INV_BAND_Y2 = 9,
    INV_LIST_X = 6,
    INV_LIST_Y = 0x0E,
    INV_LIST_W = 0x6C,
    INV_LIST_H = 0x39,
    INV_SLIDER_X = 0x76,
    INV_SLIDER_W = 0x0F,
    INV_SLIDER_FLAGS = 5,
    INV_SLIDER_MAX = 0x38,
    INV_SLIDER_PAGE = 7,
    INV_LIST_COLOR = 0x1E,
    INV_LIST_MARKED = 1,
    INV_LIST_CURRENT = 0x14,
    INV_LIST_CURRENT_MARKED = 4,
    INV_LIST_BAR = 0x1E,
    INV_LIST_FONT = 1,
    INV_LIST_STATE = 1,
    INV_GOLD_LABEL_X = 9,
    INV_GOLD_Y = 0x4C,
    INV_GOLD_X = 0x45,
    INV_GOLD_COLOR = 15,
    INV_GOLD_X1 = 0x43,
    INV_GOLD_Y1 = 0x48,
    INV_GOLD_X2 = 0x82,
    INV_GOLD_Y2 = 0x51,
    INV_DIRTY_X2 = 0x8C,
    INV_DIRTY_Y2 = 0x78,
    INV_ROW_BLOCK = 0x28,
    INV_TEXT_BUF = 32,
    INV_NAME_FIELD = 31,
    INV_CREW = 10,
    INV_CREW_NAME = 26,
    INV_AMOUNT_MAX = 9,
    INV_TYPE_BUTTON = 1,
    INV_TYPE_SLIDER = 2,
    INV_TYPE_LIST = 4,
    INV_ID_READY = 0x14,
    INV_ID_POOL = 0x15,
    INV_ID_DROP = 0x16,
    INV_ID_TRADE = 0x17,
    INV_ID_JOIN = 0x18,
    INV_ID_SPLIT = 0x19,
    INV_ID_GIVE = 0x1A,
    INV_ID_EXIT = 0x1B,
    INV_ID_LIST = 0x3E9,
    INV_ID_SLIDER = 0x3EA,
    INV_EV_RIGHT_RELEASE = 4,
    INV_KEY_ESC = 0x1B,
    INV_ERROR_ROW = 0x102,
    INV_ERROR_MEMBER_ITEMS = 0x369
};

// The sheet's flags: bit 2 leaves DROP and EXIT, bit 4 READY, DROP and EXIT; the slider's redraw
// (erase) bit and its dragging state bit.
#define INV_FLAGS_DROP_EXIT 0x04u
#define INV_FLAGS_READY_DROP_EXIT 0x10u
#define INV_SLIDER_ERASE 0x0008u
#define INV_SLIDER_DRAGGING 0x0001u

// A 16-bit word read as signed without C's implementation-defined conversion (char_sheet.c's
// sheet_s16).
static int16_t inv_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// A 32-bit word read as signed in the same way (CODE_GUIDELINE §Data).
static int32_t inv_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)((int64_t)v - 0x100000000LL);
}

// The low byte of v read as a signed char: the original's 8-bit quantities.
static int8_t inv_s8(unsigned v)
{
    v &= 0xFFu;
    return v < 0x80u ? (int8_t)v : (int8_t)((int)v - 0x100);
}

// The original's 16-bit add of a coordinate and an offset, its wrap explicit.
static int16_t inv_add(int16_t a, int16_t b)
{
    return inv_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// Original: SJ item_can_ready (OVL08:0000). The checks in the original's order with its quirks:
// a wrong alignment also shows WRONG CLASS (the class test starts from the failed flag); only race
// 6 can fail the race mask; a type above 16, whose name the original read past its 68-byte stack
// copy of g_item_type_names, is AD-9 (j)'s FATAL_PORT before the message.
int16_t item_can_ready(CHARACTER *ch, int16_t index, ITEM *items, int16_t color)
{
    SJ_TRACE_FN();
    const ITEM *it = &items[index];
    if (it->type == INV_TYPE_FURNITURE) {
        return 0;
    }
    int16_t ok = 1;
    if (it->alignment_mask != 0 &&
        (it->alignment_mask & (uint16_t)ch->alignment) != it->alignment_mask) {
        ok = 0;
        gui_message_box(str_you_are_the_wrong_alignment, color, 0, 0);
    }
    if (it->class_mask != 0) {
        uint16_t bit = 0;
        switch (ch->class_bits) {
        case 0x04:
        case 0x08:
        case 0x10:
            bit = 0x01;
            break;
        case 0x01:
        case 0x02:
            bit = 0x04;
            break;
        case 0x20:
            bit = 0x02;
            break;
        case 0x40:
            bit = 0x08;
            break;
        default:
            break;
        }
        if (bit != 0 && (it->class_mask & bit) == 0) {
            ok = 0;
        }
    }
    if (ok == 0) {
        gui_message_box(str_you_are_the_wrong_class, color, 0, 0);
        return ok;
    }
    if (it->race_mask != 0 && ch->race == INV_RACE_MONSTER &&
        (ch->creature_bits & it->race_mask) == it->race_mask) {
        gui_message_box(str_you_are_the_wrong_race, color, 0, 0);
        return 0;
    }
    int16_t readied = 0;
    for (int i = 0; i < INV_SLOTS; i++) {
        if (items[i].id != 0 && items[i].type == it->type &&
            (items[i].flags & INV_ITEM_READIED) != 0) {
            readied++;
        }
    }
    if (it->type == INV_TYPE_RING ? readied >= 2 : readied != 0) {
        ok = 0;
        if (it->type >= INV_TYPES) {
            proc_fatal(FATAL_PORT, 0, "item_can_ready");
        }
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_may_not_ready_another_s_fmt,
                 g_item_type_names[it->type]);
        gui_message_box(g_sprintf_buf, color, 0, 0);
    }
    if (ok != 0 && it->type == INV_TYPE_SHIELD) {
        int i = 0;
        while (i < INV_SLOTS && (items[i].id == 0 || items[i].type != INV_TYPE_WEAPON ||
                                 (items[i].flags & INV_ITEM_READIED) == 0)) {
            i++;
        }
        if (i < INV_SLOTS && (items[i].traits & INV_TRAIT_TWO_HANDED) != 0) {
            ok = 0;
            gui_message_box(str_weapon_is_two_handed_may_not_ready, color, 0, 0);
        }
    }
    if (ok != 0 && it->type == INV_TYPE_WEAPON && (it->traits & INV_TRAIT_TWO_HANDED) != 0) {
        int i = 0;
        while (i < INV_SLOTS && (items[i].id == 0 || items[i].type != INV_TYPE_SHIELD ||
                                 (items[i].flags & INV_ITEM_READIED) == 0)) {
            i++;
        }
        if (i < INV_SLOTS) {
            ok = 0;
            gui_message_box(str_may_not_ready_two_handed_weapon_unless, color, 0, 0);
        }
    }
    return ok;
}

// inventory_screen's frame: the original's locals that its branches share.
typedef struct InvScreen {
    CHARACTER *ch;
    ITEM *items;
    const char *title;
    int16_t x, y, color;
    int16_t count, done, join, di;
    int32_t first; // [DR-1.0.1 #275] a row (CP_275 D-16)
    uint8_t slots[INV_SLOTS];
    char *names[INV_SLOTS];
    int16_t marks[INV_SLOTS];
    GUI_SLIDER slider_rec;
    GUI_SCALE scale;
    GADGET slider;
    GUI_LIST list_rec;
    GADGET list;
} InvScreen;

// One list text into its 40-byte block: the identified name with flags bit 0, else the generic
// name, "%-s" below a quantity of 2 (untrimmed), else the name trimmed in a 32-byte copy and
// "%-sx%d". AD-9 (j): a field with no NUL in its 31 bytes, which the original read on past, is
// FATAL_PORT first.
static void inv_row_format(char *block, const ITEM *it)
{
    const char *field = (it->flags & INV_ITEM_IDENTIFIED) != 0 ? it->name : it->generic_name;
    if (memchr(field, '\0', INV_NAME_FIELD) == NULL) {
        proc_fatal(FATAL_PORT, 0, "inventory_screen");
    }
    if (it->quantity < 2) {
        snprintf(block, INV_ROW_BLOCK, str_inventory_screen_s_fmt, field);
    } else {
        char text[INV_TEXT_BUF];
        memcpy(text, field, strlen(field) + 1);
        str_trim_right(text);
        snprintf(block, INV_ROW_BLOCK, str_inventory_screen_s_x_d_fmt, text, (int)it->quantity);
    }
}

// The slot walk: each carried item's slot, text and mark (flags bit 6) in slot order; the count.
// With alloc each row's block is allocated first (the entry's build; NULL is error_exit(102h)),
// else the blocks held are written again (the rebuilds).
static int16_t inv_rows_build(InvScreen *s, int alloc)
{
    int16_t count = 0;
    for (int i = 0; i < INV_SLOTS; i++) {
        const ITEM *it = &s->items[i];
        if (it->id == 0) {
            continue;
        }
        s->slots[count] = (uint8_t)i;
        if (alloc != 0) {
            s->names[count] = mem_alloc(str_view_item, INV_ROW_BLOCK);
            if (s->names[count] == NULL) {
                error_exit(INV_ERROR_ROW);
            }
        }
        inv_row_format(s->names[count], it);
        s->marks[count] = (it->flags & INV_ITEM_READIED) != 0 ? 1 : 0;
        count++;
    }
    return count;
}

// DROP's and SPLIT's copy of a list text into the original's 32-byte buffer, trimmed. AD-9 (j): a
// text of 32 characters or more, which overran the buffer, is FATAL_PORT first.
static void inv_text_copy(char buf[INV_TEXT_BUF], const char *row)
{
    size_t n = strlen(row);
    if (n > INV_TEXT_BUF - 1) {
        proc_fatal(FATAL_PORT, 0, "inventory_screen");
    }
    memcpy(buf, row, n + 1);
    str_trim_right(buf);
}

// A new empty block for a row (SPLIT's new row, the emptied list's block). AD-9 (j): the original
// wrote through it unchecked, so NULL is FATAL_PORT.
static char *inv_empty_row(void)
{
    char *row = mem_alloc(str_view_item, INV_ROW_BLOCK);
    if (row == NULL) {
        proc_fatal(FATAL_PORT, 0, "inventory_screen");
    }
    row[0] = '\0';
    return row;
}

// The title band filled in the face colour and text drawn in it (JOIN's prompt or the title).
static void inv_band(const InvScreen *s, const char *text)
{
    gfx_set_color(g_gui_color_face);
    RECT r = {inv_add(s->x, INV_BAND_X1), inv_add(s->y, INV_BAND_Y1), inv_add(s->x, INV_BAND_X2),
              inv_add(s->y, INV_BAND_Y2)};
    gfx_fill_rect(&r);
    gui_draw_title(INV_TITLE_W, s->x, inv_add(s->y, INV_TITLE_Y), text);
    drawbuf_mark_dirty(&r);
}

// A pending JOIN cleared, its band back to the title, as each other button does first.
static void inv_join_clear(InvScreen *s)
{
    if (s->join != 0) {
        s->join = 0;
        inv_band(s, s->title);
    }
}

// The gold redrawn after POOL or TRADE: its rectangle filled in the face colour, then "%ld".
static void inv_gold(const InvScreen *s)
{
    RECT r = {inv_add(s->x, INV_GOLD_X1), inv_add(s->y, INV_GOLD_Y1), inv_add(s->x, INV_GOLD_X2),
              inv_add(s->y, INV_GOLD_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    drawbuf_mark_dirty(&r);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_inventory_screen_ld_fmt, (long)s->ch->gold);
    text_draw_shadowed(inv_add(s->x, INV_GOLD_X), inv_add(s->y, INV_GOLD_Y), INV_GOLD_COLOR,
                       g_sprintf_buf);
}

// The list rebuilt after a change of rows: current and top 0, the new count and scale.
static void inv_list_reset(InvScreen *s)
{
    s->list_rec.current = 0;
    s->list_rec.top = 0;
    s->list_rec.count = s->count;
    gui_slider_scale_init(&s->scale, s->count, &s->slider_rec);
}

// DROP's removal of row's item (0x3dc75), which JOIN and GIVE share: the slider erased, the slot's
// id and the member's item id cleared, the last block freed and the rows rebuilt; with no row left
// "No Items Left.", the end and a new empty block in names[0], else the controls redrawn.
// [DR-1.0.1 #275] row a row (CP_275 D-16).
static void inv_remove(InvScreen *s, int32_t row)
{
    s->slider.flags |= INV_SLIDER_ERASE;
    gui_slider_draw(&s->slider);
    uint8_t slot = s->slots[row];
    s->ch->item_ids[slot] = 0;
    s->items[slot].id = 0;
    mem_free(s->names[s->count - 1], NULL);
    s->count = inv_rows_build(s, 0);
    inv_list_reset(s);
    if (s->count == 0) {
        gui_message_box(str_no_items_left, s->color, 0, 0);
        s->done = 1;
        s->names[0] = inv_empty_row();
    } else {
        gui_draw_controls(&s->list);
    }
}

// SPLIT (19h): half a stack of two or more into the first free slot, the copy's flags bit 7
// cleared; di leaves the free slot or 16 (AD-7).
static void inv_split(InvScreen *s)
{
    inv_join_clear(s);
    int32_t cur = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    ITEM *src = &s->items[s->slots[cur]];
    if (src->quantity < 2) {
        char text[INV_TEXT_BUF];
        inv_text_copy(text, s->names[cur]);
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_only_have_one_s_fmt, text);
        gui_message_box(g_sprintf_buf, s->color, 0, 0);
    } else {
        for (s->di = 0; s->di < INV_SLOTS && s->items[s->di].id != 0; s->di++) {
        }
        if (s->di < INV_SLOTS) {
            int16_t half = (int16_t)(src->quantity >> 1);
            src->quantity = inv_s8((unsigned)(uint8_t)src->quantity - (unsigned)half);
            ITEM *copy = &s->items[s->di];
            *copy = *src;
            copy->quantity = inv_s8((unsigned)half);
            copy->flags &= INV_ITEM_KEEP_SPLIT;
            s->names[s->count] = inv_empty_row();
            s->count = inv_rows_build(s, 0);
            s->slider.flags |= INV_SLIDER_ERASE;
            gui_slider_draw(&s->slider);
            inv_list_reset(s);
            gui_draw_controls(&s->list);
        } else {
            gui_message_box(str_cant_split_no_room, s->color, 0, 0);
        }
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// READY (14h): a readied item unreadied (no AC update), else readied when item_can_ready allows.
static void inv_ready(InvScreen *s)
{
    inv_join_clear(s);
    int32_t row = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    ITEM *it = &s->items[s->slots[row]];
    if ((it->flags & INV_ITEM_READIED) == 0) {
        if (item_can_ready(s->ch, s->slots[row], s->items, s->color) == 0) {
            s->marks[row] = 0;
        } else {
            it->flags |= INV_ITEM_READIED;
            s->marks[row] = 1;
            char_update_ac(s->ch, s->items);
        }
        gui_dispatch(&s->list, NULL, NULL, -1);
    } else {
        it->flags &= INV_ITEM_KEEP_GIVE;
        s->marks[row] = 0;
    }
    gui_draw_controls(&s->list);
}

// POOL (15h): every other member's gold to the chosen one in 32 bits; di leaves 10 (AD-7). No
// dispatcher reset after it, as the original.
static void inv_pool(InvScreen *s)
{
    inv_join_clear(s);
    int16_t m = crew_select(g_party.crew, str_select_character_to_pool_gold_to, 0);
    if (m == -1) {
        return;
    }
    for (s->di = 0; s->di < INV_CREW; s->di++) {
        if (s->di != m) {
            CHARACTER *to = &g_party.crew[m];
            CHARACTER *from = &g_party.crew[s->di];
            to->gold = inv_s32((uint32_t)to->gold + (uint32_t)from->gold);
            from->gold = 0;
        }
    }
    inv_gold(s);
}

// DROP (16h): "Drop %s?" of the row's text, then the removal on OK.
static void inv_drop(InvScreen *s)
{
    inv_join_clear(s);
    int32_t row = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    char text[INV_TEXT_BUF];
    inv_text_copy(text, s->names[row]);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_drop_s_fmt, text);
    if (gui_confirm_box(g_sprintf_buf, s->color) != 0) {
        inv_remove(s, row);
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// TRADE (17h): an amount of gold to another member. The box's ESC value is di, the local that
// follows the original's DI (AD-7): gui_input_box at 0x3dfe9 returned DI on an ESC, and DI is set
// only at POOL's loop, TRADE's picker, SPLIT's search and GIVE's picker (CP_100 C-1).
static void inv_trade(InvScreen *s, int16_t own)
{
    inv_join_clear(s);
    char amount[INV_TEXT_BUF];
    snprintf(amount, sizeof amount, str_inventory_screen_ld_fmt, (long)s->ch->gold);
    if (gui_input_box(amount, s->color, str_enter_amount_of_gold_to_trade, INV_AMOUNT_MAX, s->di) !=
        0) {
        s->di = crew_select(g_party.crew, str_select_character_to_trade_gold_to, 0);
        if (s->di != -1 && s->di != own) {
            int32_t a = (int32_t)atol(amount);
            if (a < 1 || s->ch->gold < a) {
                gui_message_box(str_you_dont_have_that_much_gold, s->color, 0, 0);
            } else {
                s->ch->gold = inv_s32((uint32_t)s->ch->gold - (uint32_t)a);
                CHARACTER *to = &g_party.crew[s->di];
                to->gold = inv_s32((uint32_t)to->gold + (uint32_t)a);
                inv_gold(s);
            }
        }
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// JOIN (18h), and a list result while JOIN is pending: the first press keeps the current row and
// shows the prompt; the second choice's quantity is added to the first's in 8 bits and the second
// row is removed as DROP removes (CP_100 C-2), else a message with JOIN still pending.
static void inv_join(InvScreen *s)
{
    if (s->join == 0) {
        s->join = 1;
        s->first = s->list_rec.current;
        inv_band(s, str_select_item_to_pool_with);
        return;
    }
    int32_t row = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    const ITEM *second = &s->items[s->slots[row]];
    ITEM *first = &s->items[s->slots[s->first]];
    if (second->id == first->id && row != s->first) {
        first->quantity =
            inv_s8((unsigned)(uint8_t)first->quantity + (unsigned)(uint8_t)second->quantity);
        s->join = 0;
        inv_band(s, s->title);
        inv_remove(s, row);
    } else if (row == s->first) {
        gui_message_box(str_cant_pool_item_with_itself, s->color, 0, 0);
    } else {
        gui_message_box(str_not_the_same_type_of_item, s->color, 0, 0);
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// The list (3E9h): the marks of the current row and the next refreshed with the row and the slot
// index swapped (the quirk: marks[slot[row]] from items[row]), the list redrawn.
static void inv_list_result(InvScreen *s)
{
    int32_t cur = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    s->marks[s->slots[cur]] = (s->items[cur].flags & INV_ITEM_READIED) != 0 ? 1 : 0;
    if (cur + 1 < s->count) {
        s->marks[s->slots[cur + 1]] = (s->items[cur + 1].flags & INV_ITEM_READIED) != 0 ? 1 : 0;
    }
    gui_list_draw(&s->list);
}

// GIVE (1Ah): the item unreadied into the chosen member's first free slot, written back, and
// removed here; di is the picker's result (AD-7). AD-9 (j): a full member's name with no NUL in
// its 26 bytes, which the message read on past, is FATAL_PORT first.
static void inv_give(InvScreen *s, int16_t own)
{
    inv_join_clear(s);
    int32_t row = s->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    s->di = crew_select(g_party.crew, str_select_character_to_give_to, 0);
    if (s->di != -1 && s->di != own) {
        ITEM *member =
            mem_alloc(str_inventory_screen_view_itm_mn, (uint32_t)(INV_SLOTS * sizeof(ITEM)));
        if (member == NULL) {
            error_exit(INV_ERROR_MEMBER_ITEMS);
        }
        crew_items_read(member, s->di);
        int c = 0;
        while (c < INV_SLOTS && member[c].id != 0) {
            c++;
        }
        if (c < INV_SLOTS) {
            member[c] = s->items[s->slots[row]];
            member[c].flags &= INV_ITEM_KEEP_GIVE;
            inv_remove(s, row);
            crew_items_write(member, s->di);
        } else {
            const char *name = g_party.crew[s->di].name;
            if (memchr(name, '\0', INV_CREW_NAME) == NULL) {
                proc_fatal(FATAL_PORT, 0, "inventory_screen");
            }
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_s_has_no_place_to_put_it_fmt, name);
            gui_message_box(g_sprintf_buf, s->color, 0, 0);
        }
        mem_free(member, NULL);
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// The slider (3EAh): a click scrolls the list; a drag first resets the dispatcher (0x3d874), then
// follows the knob until the release.
static void inv_slider(InvScreen *s, GUI_RESULT *res, INPUT_EVENT *ev)
{
    if ((s->slider.state & INV_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&s->scale, &s->slider_rec, &s->list);
        return;
    }
    gui_dispatch(NULL, NULL, NULL, -1);
    while ((s->slider.state & INV_SLIDER_DRAGGING) != 0) {
        input_get(ev);
        gui_slider_handle(&s->slider, res, ev);
        gui_slider_scroll_list(&s->scale, &s->slider_rec, &s->list);
    }
    gui_dispatch(&s->list, NULL, NULL, -1);
}

// The panel, the buttons of itmlook.btn moved to (x, y) in color, the title, the list and slider,
// the disabled buttons and the gold. AD-9 (j): a control without a button record, whose colour
// the original wrote through its data pointer, is FATAL_PORT first (C-4: btn_load never returns
// NULL, so the original's error_exit(13Ch) is dead and dropped).
static GADGET *inv_open(InvScreen *s, uint8_t flags)
{
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = inv_add(s->x, INV_PANEL_X);
    panel.y = inv_add(s->y, INV_PANEL_Y);
    panel.w = INV_PANEL_W;
    panel.h = INV_PANEL_H;
    panel.flags = INV_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    GADGET *buttons = btn_load(str_itmlook);
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        if (g->type != INV_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "inventory_screen");
        }
        ((GUI_BUTTON *)g->data)->color = s->color;
        g->x = inv_add(g->x, s->x);
        g->y = inv_add(g->y, s->y);
    }
    gui_draw_title(INV_TITLE_W, s->x, inv_add(s->y, INV_TITLE_Y), s->title);

    memset(&s->slider_rec, 0, sizeof s->slider_rec);
    s->slider_rec.min = 0;
    s->slider_rec.max = INV_SLIDER_MAX;
    s->slider_rec.knob_start = 0;
    memset(&s->scale, 0, sizeof s->scale);
    s->scale.page = INV_SLIDER_PAGE;
    gui_slider_scale_init(&s->scale, s->count, &s->slider_rec);
    memset(&s->slider, 0, sizeof s->slider);
    s->slider.id = INV_ID_SLIDER;
    s->slider.type = INV_TYPE_SLIDER;
    s->slider.x = inv_add(s->x, INV_SLIDER_X);
    s->slider.y = inv_add(s->y, INV_LIST_Y);
    s->slider.w = INV_SLIDER_W;
    s->slider.h = INV_LIST_H;
    s->slider.color = inv_add(g_gui_color_face, 2);
    s->slider.flags |= INV_SLIDER_FLAGS;
    s->slider.data = &s->slider_rec;
    memset(&s->list_rec, 0, sizeof s->list_rec);
    s->list_rec.color = INV_LIST_COLOR;
    s->list_rec.color_marked = INV_LIST_MARKED;
    s->list_rec.color_current = INV_LIST_CURRENT;
    s->list_rec.color_current_marked = INV_LIST_CURRENT_MARKED;
    s->list_rec.bar_color = INV_LIST_BAR;
    s->list_rec.font = INV_LIST_FONT;
    font_set(g_font_normal);
    s->list_rec.row_height = (int16_t)(g_font->height + 2);
    s->list_rec.count = s->count;
    s->list_rec.top = 0;
    s->list_rec.current = 0;
    s->list_rec.marks = s->marks;
    s->list_rec.items = s->names;
    memset(&s->list, 0, sizeof s->list);
    s->list.id = INV_ID_LIST;
    s->list.type = INV_TYPE_LIST;
    s->list.x = inv_add(s->x, INV_LIST_X);
    s->list.y = inv_add(s->y, INV_LIST_Y);
    s->list.w = INV_LIST_W;
    s->list.h = INV_LIST_H;
    s->list.flags = 0;
    s->list.state |= INV_LIST_STATE;
    s->list.color = g_gui_color_face;
    s->list.data = &s->list_rec;
    s->list.next = &s->slider;
    s->slider.next = buttons;
    gui_draw_controls(&s->list);

    if ((flags & INV_FLAGS_DROP_EXIT) != 0) {
        gui_button_disable(buttons, INV_ID_READY);
        gui_button_disable(buttons, INV_ID_POOL);
        gui_button_disable(buttons, INV_ID_TRADE);
        gui_button_disable(buttons, INV_ID_JOIN);
        gui_button_disable(buttons, INV_ID_SPLIT);
        gui_button_disable(buttons, INV_ID_GIVE);
    }
    if ((flags & INV_FLAGS_READY_DROP_EXIT) != 0) {
        gui_button_disable(buttons, INV_ID_POOL);
        gui_button_disable(buttons, INV_ID_TRADE);
        gui_button_disable(buttons, INV_ID_JOIN);
        gui_button_disable(buttons, INV_ID_SPLIT);
        gui_button_disable(buttons, INV_ID_GIVE);
    }
    text_draw_shadowed(inv_add(s->x, INV_GOLD_LABEL_X), inv_add(s->y, INV_GOLD_Y), s->color,
                       str_gold_pieces);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_inventory_screen_ld_fmt, (long)s->ch->gold);
    text_draw_shadowed(inv_add(s->x, INV_GOLD_X), inv_add(s->y, INV_GOLD_Y), INV_GOLD_COLOR,
                       g_sprintf_buf);
    RECT r = {s->x, s->y, inv_add(s->x, INV_DIRTY_X2), inv_add(s->y, INV_DIRTY_Y2)};
    drawbuf_mark_dirty(&r);
    return buttons;
}

// Original: SJ inventory_screen (OVL08:04A7). "No Items." returns with the pass-through still 7
// (CP_100 C-3). ESC or a right release first clears a pending JOIN, else leaves at once, without
// the pass's cursor and present. The control ids are compared as the original's unsigned words;
// the GUI_RESULT starts zeroed, which no read can tell from the original's unset words (C-6).
void inventory_screen(CHARACTER *ch, const char *title, uint8_t flags, int16_t x, int16_t y,
                      int16_t color, ITEM *items)
{
    SJ_TRACE_FN();
    kbd_set_passthrough(INV_PASSTHROUGH);
    mouse_hide();
    InvScreen s;
    memset(&s, 0, sizeof s);
    s.ch = ch;
    s.items = items;
    s.title = title;
    s.x = x;
    s.y = y;
    s.color = color;
    int16_t own = inv_add(ch->id, -1);
    s.di = y; // AD-7: DI enters as char_sheet_screen's y (0x3a762, 0x3aa15)
    s.count = inv_rows_build(&s, 1);
    if (s.count == 0) {
        mouse_show();
        gui_message_box(str_no_items, color, 0, 0);
        return;
    }
    GADGET *buttons = inv_open(&s, flags);
    mouse_show();
    drawbuf_present();
    gui_dispatch(&s.list, NULL, NULL, -1);

    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    int32_t last = 0; // [DR-1.0.1 #275] a row (CP_275 D-16)
    while (s.done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == INV_KEY_ESC || ev.type == INV_EV_RIGHT_RELEASE) {
                if (s.join == 0) {
                    break; // straight to the exit, without this pass's cursor and present
                }
                s.join = 0;
                inv_band(&s, title);
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(&s.list, &res, &ev, s.list.id) != 0) {
                int pending = 0;
                switch ((uint16_t)res.id) {
                case INV_ID_SPLIT:
                    inv_split(&s);
                    break;
                case INV_ID_READY:
                    inv_ready(&s);
                    break;
                case INV_ID_POOL:
                    inv_pool(&s);
                    break;
                case INV_ID_DROP:
                    inv_drop(&s);
                    break;
                case INV_ID_TRADE:
                    inv_trade(&s, own);
                    break;
                case INV_ID_JOIN:
                    pending = 1;
                    break;
                case INV_ID_LIST:
                    inv_list_result(&s);
                    pending = s.join;
                    break;
                case INV_ID_GIVE:
                    inv_give(&s, own);
                    break;
                case INV_ID_EXIT:
                    s.done = 1;
                    break;
                case INV_ID_SLIDER:
                    inv_slider(&s, &res, &ev);
                    break;
                default:
                    break;
                }
                if (pending != 0) {
                    inv_join(&s);
                }
            }
            if ((uint16_t)res.id != INV_ID_SLIDER && s.list_rec.current != last) {
                gui_slider_sync(&s.scale, &s.slider, &s.list);
            }
            last = s.list_rec.current;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }

    if (s.count == 0) {
        mem_free(s.names[0], NULL);
    } else {
        for (int i = 0; i < s.count; i++) {
            mem_free(s.names[i], NULL);
        }
    }
    gui_controls_free(buttons);
    mouse_cursor_erase();
    gui_dispatch(NULL, NULL, NULL, -1);
    kbd_set_passthrough(0);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
