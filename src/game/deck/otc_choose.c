// [DR-1.0.1 #317] game/deck's OVL13 (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.8, AD-12, AD-13, AD-20;
// GD-1.0.1 RL-1, PD-39, §13; coding plan CP_317 C-2, C-5 to C-7, D-1, D-2, D-5, D-6): the USE and
// SPELLS choosers, combat_item_choose and combat_spell_choose (SJ_decomp src/otc/OVL13.c;
// docs/game/otc-spells.md "USE: combat_item_choose", "SPELLS: combat_cast_spell,
// combat_spell_choose", "Quirks"), as the originals in their offset order, with the strings they
// read. The dialogs' shapes are game/shared/spells.c's identification and cast screens', whose
// helpers stay static there (CP_317 D-5).
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf and memset are bounded here; the analyzer asks for Annex K's _s forms, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The dialogs' geometry and ids (CP_317 D-5, D-6; spells.c's SPL_* values): the box (x + 8Ch,
// y + 78h); the panel (x + 2, y + 2) 87h x 74h with flags 40h; the title band 84h wide at y + 4;
// the list at (x + 6, y + 0Eh) 6Ch wide with its colours and font; the slider at (x + 76h, y + 0Eh)
// 0Fh wide, colour face + 2, flags 5; the USE dialog's place (B5h, 0), list height, slider maximum
// and page; the SPELLS list's; the labels at y + 5Ch; the controls' types and ids, the events, the
// pass-through, the line block, the rows and the error codes.
enum {
    CH_BOX_W = 0x8C,
    CH_BOX_H = 0x78,
    CH_PANEL_X = 2,
    CH_PANEL_Y = 2,
    CH_PANEL_W = 0x87,
    CH_PANEL_H = 0x74,
    CH_PANEL_FLAGS = 0x40,
    CH_TITLE_W = 0x84,
    CH_TITLE_Y = 4,
    CH_LIST_X = 6,
    CH_LIST_Y = 0x0E,
    CH_LIST_W = 0x6C,
    CH_SLIDER_X = 0x76,
    CH_SLIDER_W = 0x0F,
    CH_SLIDER_FLAGS = 5,
    CH_LIST_COLOR = 0x1E,
    CH_LIST_MARKED = 1,
    CH_LIST_CURRENT = 0x14,
    CH_LIST_CURRENT_MARKED = 4,
    CH_LIST_BAR = 0x1E,
    CH_LIST_FONT = 1,
    CH_ITEM_X = 0xB5,
    CH_ITEM_Y = 0,
    CH_ITEM_COLOR = 0xB0,
    CH_ITEM_LIST_H = 0x39,
    CH_ITEM_SLIDER_MAX = 0x38,
    CH_ITEM_PAGE = 7,
    CH_SPELL_LIST_H = 0x48,
    CH_SPELL_SLIDER_MAX = 0x47,
    CH_SPELL_PAGE = 9,
    CH_LABEL_X = 9,
    CH_LABEL_Y = 0x5C,
    CH_SUMMARY_X = 0x45,
    CH_SUMMARY_COLOR = 0x0F,
    CH_TYPE_BUTTON = 1,
    CH_TYPE_SLIDER = 2,
    CH_TYPE_LIST = 4,
    CH_ID_CANCEL = 0x14,
    CH_ID_OK = 0x15,
    CH_ID_CAST = 0x14,
    CH_ID_EXIT = 0x15,
    CH_ID_LIST = 0x3E9,
    CH_ID_SLIDER = 0x3EA,
    CH_EV_RIGHT_RELEASE = 4,
    CH_KEY_ESC = 0x1B,
    CH_PASSTHROUGH = 7,
    CH_ITEM_IDS = 16,
    CH_LINE_BLOCK = 0x1E,
    CH_ITEM_NAMED = 0x01,
    CH_ITEM_USABLE = 0x01,
    CH_SPELL_LINES = 81,
    CH_SPELL_IDS = 82,
    CH_SPELL_SUMMARY = 50,
    CH_ID_HEADER = 0xFF,
    CH_ERROR_ITEMGET = 0x74,
    CH_ERROR_SPELLGET = 0x18D,
};

// The flags bit that saves and restores the background; the slider's dragging state bit.
#define CH_FLAGS_LAYER 0x02u
#define CH_SLIDER_DRAGGING 0x0001u

static const char str_use_itm[] = "use itm";                 /* 175A */
static const char str_item_line_fmt[] = "%-25.25s";          /* 1762 */
static const char str_btn_itemget[] = "itemget";             /* 176B */
static const char str_select_item[] = "SELECT ITEM";         /* 1773 */
static const char str_btn_spellget[] = "spellget";           /* 177F */
static const char str_combat_spells_cast[] = "SPELLS CAST:"; /* 1788 */

// ------------------------------------------------------------------------------ helpers

// a + b in the original's 16 bits.
static int16_t ch_add(int16_t a, int16_t b)
{
    uint16_t u = (uint16_t)((uint16_t)a + (uint16_t)b);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A dialog's controls: the slider's record, scale and control, the list's record and control, the
// buttons of its .BTN file (spells.c's SplDialog).
typedef struct ChDialog {
    GUI_SLIDER slider_rec;
    GUI_SCALE scale;
    GADGET slider;
    GUI_LIST list_rec;
    GADGET list;
    GADGET *buttons;
} ChDialog;

// The dialog at (x, y) in the original's order (spells.c's spl_dialog_open): the panel; the
// buttons of btn (its error_exit on NULL, behind C2's FATAL_FILE: CP_317 C-5 (a)) moved to (x, y)
// and coloured color (the original's zero at the record's +12h has no port field: CP_109 F-1); the
// title; the slider; the list over lines, chained list, slider, buttons; then drawn. A control
// without a button record is proc_fatal(FATAL_PORT, 0, fn) (spells.c's rule).
static void ch_dialog_open(ChDialog *d, const char *fn, const char *btn, int16_t error, int16_t x,
                           int16_t y, int16_t color, const char *title, int16_t list_h,
                           int16_t slider_max, int16_t page, int16_t count, char **lines,
                           int16_t *mark)
{
    memset(d, 0, sizeof *d);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = ch_add(x, CH_PANEL_X);
    panel.y = ch_add(y, CH_PANEL_Y);
    panel.w = CH_PANEL_W;
    panel.h = CH_PANEL_H;
    panel.flags = CH_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    d->buttons = btn_load(btn);
    if (d->buttons == NULL) {
        error_exit(error);
    }
    for (GADGET *g = d->buttons; g != NULL; g = g->next) {
        if (g->type != CH_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        GUI_BUTTON *b = g->data;
        b->color = color;
        g->x = ch_add(g->x, x);
        g->y = ch_add(g->y, y);
    }
    gui_draw_title(CH_TITLE_W, x, ch_add(y, CH_TITLE_Y), title);
    d->slider_rec.min = 0;
    d->slider_rec.max = slider_max;
    d->slider_rec.knob_start = 0;
    d->scale.page = page;
    gui_slider_scale_init(&d->scale, count, &d->slider_rec);
    d->slider.id = CH_ID_SLIDER;
    d->slider.type = CH_TYPE_SLIDER;
    d->slider.x = ch_add(x, CH_SLIDER_X);
    d->slider.y = ch_add(y, CH_LIST_Y);
    d->slider.w = CH_SLIDER_W;
    d->slider.h = list_h;
    d->slider.color = ch_add(g_gui_color_face, 2);
    d->slider.flags |= CH_SLIDER_FLAGS;
    d->slider.data = &d->slider_rec;
    d->list_rec.color = CH_LIST_COLOR;
    d->list_rec.color_marked = CH_LIST_MARKED;
    d->list_rec.color_current = CH_LIST_CURRENT;
    d->list_rec.color_current_marked = CH_LIST_CURRENT_MARKED;
    d->list_rec.bar_color = CH_LIST_BAR;
    d->list_rec.font = CH_LIST_FONT;
    font_set(g_font_normal);
    d->list_rec.row_height = (int16_t)(g_font->height + 2);
    d->list_rec.count = count;
    d->list_rec.top = 0;
    d->list_rec.current = 0;
    d->list_rec.marks = mark;
    d->list_rec.items = lines;
    d->list.id = CH_ID_LIST;
    d->list.type = CH_TYPE_LIST;
    d->list.x = ch_add(x, CH_LIST_X);
    d->list.y = ch_add(y, CH_LIST_Y);
    d->list.w = CH_LIST_W;
    d->list.h = list_h;
    d->list.flags = 0;
    d->list.color = g_gui_color_face;
    d->list.data = &d->list_rec;
    d->list.next = &d->slider;
    d->slider.next = d->buttons;
    gui_draw_controls(&d->list);
}

// The slider (3EAh): a click scrolls the list; a drag first resets the dispatcher, then follows the
// knob until the release, then dispatches the list again (spells.c's spl_slider).
static void ch_slider(ChDialog *d, GUI_RESULT *res, INPUT_EVENT *ev)
{
    if ((d->slider.state & CH_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&d->scale, &d->slider_rec, &d->list);
        return;
    }
    gui_dispatch(NULL, NULL, NULL, -1);
    while ((d->slider.state & CH_SLIDER_DRAGGING) != 0) {
        input_get(ev);
        gui_slider_handle(&d->slider, res, ev);
        gui_slider_scroll_list(&d->scale, &d->slider_rec, &d->list);
    }
    gui_dispatch(&d->list, NULL, NULL, -1);
}

// The knob synced after any result but the slider's when the current row moved (spells.c's
// spl_sync).
static void ch_sync(ChDialog *d, const GUI_RESULT *res, int32_t *last)
{
    if ((uint16_t)res->id != CH_ID_SLIDER && d->list_rec.current != *last) {
        gui_slider_sync(&d->scale, &d->slider, &d->list);
    }
    *last = d->list_rec.current;
}

// The COMBAT_ITEM block of fig->first, crew or enemy by fig->side. A NULL block list, a first at
// or past the side's count, or a NULL block is proc_fatal(FATAL_PORT, 0, fn) (CP_313's
// combat_weapon_get rule; AD-12 (c)).
static COMBAT_ITEM *ch_block(const FIGURE *fig, const char *fn)
{
    COMBAT_ITEM **lists = fig->side == 0 ? g_otc.crew_items : g_otc.enemy_items;
    int16_t count = fig->side == 0 ? g_otc.crew_count : g_otc.enemy_count;
    if (lists == NULL || fig->first >= count || lists[fig->first] == NULL) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return lists[fig->first];
}

// ------------------------------------------------------------------------------ OVL13

// USE's chooser (CP_317 D-5; TA-1.0.1.10 §4.7 amended, AD-20; otc-spells.md "USE"):
// kbd_set_passthrough(7); no nonzero item id: 2 (the pass-through left at 7: §13, kept). The
// block of fig->first is walked over that count of entries, each nonzero id read into item
// (combat_item_read) and, with traits bit 0, listed: a 1Eh-byte "use itm" line of "%-25.25s" of the
// name (COMBAT_ITEM.flags bit 0) or the generic name (C3:Q-2), its entry index kept; none listed:
// the pass-through reset, 2. The dialog at (B5h, 0): "SELECT ITEM", ITEMGET.BTN in B0h, a list of 7
// rows with a slider of maximum 38h (Q-4). ESC or a right release leaves with the event's code
// (1Bh, 1); CANCEL (14h): 1 with *slot NULL; OK (15h) or a double click: the current row's entry
// re-read into item, *slot the entry, 0. The lines and controls freed, the pass-through reset. A
// "use itm" allocation failing is proc_fatal(FATAL_PORT, 0, "combat_item_choose") (AD-12 (a)), as
// is a missing block (ch_block). Original: OTC combat_item_choose (OVL13:0000)
int16_t combat_item_choose(FIGURE *fig, CHARACTER *c, ITEM *item, COMBAT_ITEM **slot)
{
    SJ_TRACE_FN();
    const char *fn = "combat_item_choose";
    kbd_set_passthrough(CH_PASSTHROUGH);
    COMBAT_ITEM *block = ch_block(fig, fn);
    int16_t ids = 0;
    for (int16_t i = 0; i < CH_ITEM_IDS; i++) {
        if (c->item_ids[i] != 0) {
            ids++;
        }
    }
    if (ids == 0) {
        return 2;
    }
    char *lines[CH_ITEM_IDS];
    uint8_t entries[CH_ITEM_IDS];
    memset(lines, 0, sizeof lines);
    memset(entries, 0, sizeof entries);
    int16_t count = 0;
    for (int16_t i = 0; i < ids; i++) {
        const COMBAT_ITEM *entry = &block[i];
        if (entry->id == 0) {
            continue;
        }
        (void)combat_item_read(&g_otc, entry->id, item);
        if ((item->traits & CH_ITEM_USABLE) == 0) {
            continue;
        }
        lines[count] = mem_alloc(str_use_itm, CH_LINE_BLOCK);
        if (lines[count] == NULL) {
            proc_fatal(FATAL_PORT, 0, fn);
        }
        entries[count] = (uint8_t)i;
        snprintf(lines[count], CH_LINE_BLOCK, str_item_line_fmt,
                 (entry->flags & CH_ITEM_NAMED) == 0 ? item->generic_name : item->name);
        count++;
    }
    if (count == 0) {
        kbd_set_passthrough(0);
        return 2;
    }
    mouse_hide();
    RECT box = {CH_ITEM_X, CH_ITEM_Y, CH_ITEM_X + CH_BOX_W, CH_ITEM_Y + CH_BOX_H};
    drawbuf_mark_dirty(&box);
    ChDialog d;
    int16_t mark = 0; // the list's one mark word: the list is not markable
    ch_dialog_open(&d, fn, str_btn_itemget, CH_ERROR_ITEMGET, CH_ITEM_X, CH_ITEM_Y, CH_ITEM_COLOR,
                   str_select_item, CH_ITEM_LIST_H, CH_ITEM_SLIDER_MAX, CH_ITEM_PAGE, count, lines,
                   &mark);
    mouse_show();
    drawbuf_present();
    gui_dispatch(&d.list, NULL, NULL, -1);

    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    int16_t done = 0;
    int16_t result = 0;
    int32_t last = 0;
    while (done == 0) {
        game_poll();
        mouse_cursor_erase();
        result = 0;
        if (input_get(&ev) != 0) {
            result = ev.code;
            if (ev.code == CH_KEY_ESC || ev.type == CH_EV_RIGHT_RELEASE) {
                break; // straight to the exit, the event's code the result
            }
        }
        if (result != 0 || g_gui_state != 0) {
            if (gui_dispatch(&d.list, &res, &ev, d.list.id) != 0) {
                switch ((uint16_t)res.id) {
                case CH_ID_LIST:
                    if (res.value == 0) {
                        break;
                    }
                    // fall through: a double click chooses as OK
                case CH_ID_OK: {
                    COMBAT_ITEM *chosen = &ch_block(fig, fn)[entries[d.list_rec.current]];
                    (void)combat_item_read(&g_otc, chosen->id, item);
                    *slot = chosen;
                    done = 1;
                    result = 0;
                    break;
                }
                case CH_ID_CANCEL:
                    done = 1;
                    result = 1;
                    *slot = NULL;
                    break;
                case CH_ID_SLIDER:
                    ch_slider(&d, &res, &ev);
                    break;
                default:
                    break;
                }
            }
            ch_sync(&d, &res, &last);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    for (int16_t i = 0; i < count; i++) {
        mem_free(lines[i], NULL);
    }
    mouse_hide();
    gui_controls_free(d.buttons);
    drawbuf_mark_dirty(&box);
    mouse_show();
    drawbuf_present();
    kbd_set_passthrough(0);
    return result;
}

// SPELLS' chooser (CP_317 D-6; otc-spells.md "SPELLS"): kbd_set_passthrough(7), spell_names_load,
// spell_list_memorized(caster) into 81 line pointers, 82 ids and a 50-byte summary (C4's lines:
// a header row first, its id FFh; C3:Q-3, Q-4); with flags bit 1 the box (x, y)-(x + 8Ch, y + 78h)
// saved; the first dirty rectangle's bottom x + 78h (the original's, kept: §13); the dialog with
// SPELLGET.BTN in color, title, a list of 9 rows with a slider of maximum 47h, "SPELLS CAST:" at
// (x + 9, y + 5Ch) in color and the summary at x + 45h in 0Fh. CAST (14h) or a double click on a
// row whose id is not FFh returns the id; EXIT (15h), ESC or a right release -1. The lines freed
// (a count of 0: the first), the controls freed, the dispatcher reset, the box restored with flags
// bit 1, spell_names_free, the pass-through reset. Original: OTC combat_spell_choose (OVL13:077D)
int16_t combat_spell_choose(CHARACTER *caster, char *title, int16_t flags, int16_t x, int16_t y,
                            int16_t color)
{
    SJ_TRACE_FN();
    const char *fn = "combat_spell_choose";
    kbd_set_passthrough(CH_PASSTHROUGH);
    mouse_hide();
    spell_names_load();
    char *lines[CH_SPELL_LINES];
    uint8_t ids[CH_SPELL_IDS];
    char summary[CH_SPELL_SUMMARY];
    memset(lines, 0, sizeof lines);
    memset(ids, 0, sizeof ids);
    memset(summary, 0, sizeof summary);
    int16_t count = spell_list_memorized(caster, lines, ids, summary);
    GFX_LAYER *layer = NULL;
    if (((uint16_t)flags & CH_FLAGS_LAYER) != 0) {
        layer = gfx_layer_save(x, y, ch_add(x, CH_BOX_W), ch_add(y, CH_BOX_H), NULL);
    }
    RECT box = {x, y, ch_add(x, CH_BOX_W), ch_add(x, CH_BOX_H)}; // x + 78h, kept (§13)
    drawbuf_mark_dirty(&box);
    ChDialog d;
    int16_t mark = 0; // the list's one mark word: the list is not markable
    ch_dialog_open(&d, fn, str_btn_spellget, CH_ERROR_SPELLGET, x, y, color, title, CH_SPELL_LIST_H,
                   CH_SPELL_SLIDER_MAX, CH_SPELL_PAGE, count, lines, &mark);
    text_draw_shadowed(ch_add(x, CH_LABEL_X), ch_add(y, CH_LABEL_Y), color, str_combat_spells_cast);
    text_draw_shadowed(ch_add(x, CH_SUMMARY_X), ch_add(y, CH_LABEL_Y), CH_SUMMARY_COLOR, summary);
    mouse_show();
    drawbuf_present();
    gui_dispatch(&d.list, NULL, NULL, -1);

    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    int16_t done = 0;
    int16_t result = 0;
    int32_t last = 0;
    while (done == 0) {
        game_poll();
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (ev.code == CH_KEY_ESC || ev.type == CH_EV_RIGHT_RELEASE) {
                result = -1;
                break; // straight to the exit
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(&d.list, &res, &ev, d.list.id) != 0) {
                switch ((uint16_t)res.id) {
                case CH_ID_LIST:
                    if (res.value == 0) {
                        break;
                    }
                    // fall through: a double click casts as CAST
                case CH_ID_CAST:
                    result = ids[d.list_rec.current];
                    if (result != CH_ID_HEADER) {
                        done = 1;
                    }
                    break;
                case CH_ID_EXIT:
                    done = 1;
                    result = -1;
                    break;
                case CH_ID_SLIDER:
                    ch_slider(&d, &res, &ev);
                    break;
                default:
                    break;
                }
            }
            ch_sync(&d, &res, &last);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    for (int16_t i = 0; i < (count == 0 ? 1 : count); i++) {
        mem_free(lines[i], NULL);
    }
    gui_controls_free(d.buttons);
    mouse_cursor_erase();
    gui_dispatch(NULL, NULL, NULL, -1);
    if (((uint16_t)flags & CH_FLAGS_LAYER) != 0) {
        gfx_layer_restore(layer);
        gfx_layer_free(layer);
        box.x1 = x;
        box.y1 = y;
        box.x2 = ch_add(x, CH_BOX_W);
        box.y2 = ch_add(y, CH_BOX_H);
        drawbuf_mark_dirty(&box);
    }
    spell_names_free();
    kbd_set_passthrough(0);
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
