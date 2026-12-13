// [DR-1.0.1 #236] game/space: OVL34's two dialogs (TA-1.0.1.8 AD-1), SELECT WEAPONS first
// (TA-1.0.1.8 §4.1, §4.6, §12 seam 3, AD-17, AD-18; GD-1.0.1 RL-1, PD-21, PD-51, AC-30, AC-32,
// Q-15, Q-41; IP-1.0.1.8 T-4.2; coding plan CP_236 D-1 to D-5): weapons_select_dialog, a modal box
// over C3's list, slider and buttons, so it reads g_world and g_party (seam 3) and draws no number,
// with the twelve strings only it reads. GD:PD-21: the accept writes the listed weapons' bit 6 and
// small_arms_on, and nothing past the ten weapons; GD:PD-51: TARGET cycles the slot of the row's
// weapon, and every format of a weapon row reads that row's slot. SJ_decomp src/sf3/OVL34.c
// (OVL34:0DE7) and SF3's disassembly (linear 75F97-76DA3); docs/game/sf3-crew.md "SELECT WEAPONS",
// "Quirks"; docs/platform/gui.md "Lists: the handler", "Quirks". T-4.3 adds ASSIGN CREW here.
// [DR-1.0.1 #237] ASSIGN CREW follows SELECT WEAPONS (TA-1.0.1.8 §4.1, §4.6, §12 seam 3, AD-13,
// AD-17, AD-18; GD-1.0.1 RL-1, RL-5, Q-15, §13; IP-1.0.1.8 T-4.3; coding plan CP_237 D-1 to D-4):
// crew_assign_draw_counts and crew_assign_dialog, a modal box of two sliders, a bar and six buttons
// over g_party's crew, with the seven strings only they read. SJ_decomp src/sf3/OVL34.c
// (OVL34:0000, OVL34:0182) and SF3's disassembly (linear 751B0-75F8E); docs/game/sf3-crew.md
// "ASSIGN CREW", "Quirks".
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
// [DR-1.0.1 #237] g_sprintf_buf, which ASSIGN CREW's numbers and title are formatted in; g_prefs.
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

// OVL34's strings that SELECT WEAPONS reads, under their original names with their DGROUP offsets
// (SF3.bin; CP_236 F-10). The two row formats' unmarked forms are their tails (fmt + 1), as the
// original's.
SPACE_STRING(str_target_mode_letters, 5, "HCRW");            /* 45E0 */
SPACE_STRING(str_slct_wp, 8, "Slct Wp");                     /* 463A */
SPACE_STRING(str_weapon_row_fmt, 8, "* %c %s");              /* 4642 */
SPACE_STRING(str_select_damaged, 8, "DAMAGED");              /* 464A */
SPACE_STRING(str_small_arms_row_fmt, 16, "* Small Arms %d"); /* 4652 */
SPACE_STRING(str_select_weapons, 15, "Select Weapons");      /* 4662 */
SPACE_STRING(str_select_cancel, 8, "^CANCEL");               /* 4671 */
SPACE_STRING(str_select_ok, 4, "^OK");                       /* 4679 */
SPACE_STRING(str_select_guiup_msh, 11, "~guiup.msh");        /* 467D */
SPACE_STRING(str_select_guidown_msh, 13, "~guidown.msh");    /* 4688 */
SPACE_STRING(str_select_all, 5, "^ALL");                     /* 4695 */
SPACE_STRING(str_select_target, 8, "^TARGET");               /* 469A */

// CP_236 F-1, F-2 (D-1): the row block's 35 bytes, the original's 12 row words, the 10 slots, the
// 5 letters (index 4 the NUL), a name's copy; the passthrough, the op area saved (sysmenu_run's)
// and its buffer's bytes; the panel, its fill, frame, mark and title; the controls' ids, places,
// sizes, hotkeys and colours; the slider's range and page; the events and keys the loop reads.
enum {
    SW_ROW_BLOCK = 0x23,
    SW_ROWS = 12,
    SW_SLOTS = 10,
    SW_LETTERS = sizeof str_target_mode_letters,
    SW_NAME_COPY = sizeof g_world.game.weapons[0].name + 1,
    SW_PASSTHROUGH = 7,
    SW_OP_X1 = 0xAB,
    SW_OP_Y1 = 4,
    SW_OP_X2 = 0x13F,
    SW_OP_Y2 = 0x92,
    SW_SAVE_OP_BYTES = 22000,
    SW_BOX_X = 0xB5,
    SW_BOX_Y = 0x20,
    SW_BOX_X2 = 0x138,
    SW_BOX_Y2 = 0x8A,
    SW_BOX_W = 0x84,
    SW_BOX_H = 0x6B,
    SW_BOX_MARK = 2,
    SW_BOX_COLOR = 0x27,
    SW_FRAME_TOP_RIGHT = 0x3E,
    SW_FRAME_BOTTOM_LEFT = 0x24,
    SW_TITLE_W = 0x82,
    SW_TITLE_X = 0xB4,
    SW_TITLE_Y = 0x23,
    SW_ID_CANCEL = 0x14,
    SW_ID_OK = 0x15,
    SW_ID_UP = 0x16,
    SW_ID_DOWN = 0x17,
    SW_ID_ALL = 0x18,
    SW_ID_TARGET = 0x19,
    SW_ID_LIST = 0x3E9,
    SW_ID_SLIDER = 0x3EA,
    SW_GROUP = 0x3EB,
    SW_BUTTON_Y = 0x77,
    SW_BUTTON_H = 0x0F,
    SW_CANCEL_X = 0xB9,
    SW_CANCEL_W = 0x1E,
    SW_OK_X = 0x10E,
    SW_OK_W = 0x0F,
    SW_ARROW_X = 0x124,
    SW_UP_Y = 0x76,
    SW_DOWN_Y = 0x81,
    SW_ARROW_W = 0x0F,
    SW_ARROW_H = 7,
    SW_ALL_X = 0xDB,
    SW_ALL_W = 0x0F,
    SW_TARGET_X = 0xEE,
    SW_TARGET_W = 0x1D,
    SW_HOTKEY_CANCEL = 'C',
    SW_HOTKEY_OK = 'O',
    SW_HOTKEY_UP = 'U',
    SW_HOTKEY_DOWN = 'D',
    SW_HOTKEY_ALL = 'A',
    SW_HOTKEY_TARGET = 'T',
    SW_CONTROL_Y = 0x2A,
    SW_CONTROL_H = 0x48,
    SW_LIST_X = 0xB9,
    SW_LIST_W = 0x64,
    SW_SLIDER_X = 0x124,
    SW_SLIDER_W = 0x0F,
    SW_SLIDER_MAX = 0x47,
    SW_SLIDER_PAGE = 6,
    SW_SLIDER_FLAGS = 5,
    SW_TYPE_SLIDER = 2,
    SW_TYPE_LIST = 4,
    SW_LIST_COLOR = 0x1E,
    SW_LIST_MARKED = 1,
    SW_LIST_CURRENT = 0x14,
    SW_LIST_CURRENT_MARKED = 4,
    SW_LIST_BAR = 0x1E,
    SW_LIST_FONT = 1,
    SW_MODE_LAST_CYCLED = 3,
    SW_KEY_ESC = 0x1B,
    SW_KEY_UP = -0x48,
    SW_KEY_DOWN = -0x50,
    SW_EV_RIGHT_RELEASE = 4,
    SW_EV_KEY = 6
};
_Static_assert(sizeof g_world.game.weapons / sizeof g_world.game.weapons[0] == SW_SLOTS, "3D2");
_Static_assert(sizeof g_world.game.ship.slots / sizeof g_world.game.ship.slots[0] == SW_SLOTS,
               "D6");
_Static_assert(SW_SLOTS + 1 <= SW_ROWS, "rows");
_Static_assert((SW_OP_X2 - SW_OP_X1 + 1) * (SW_OP_Y2 - SW_OP_Y1 + 1) <= SW_SAVE_OP_BYTES,
               "op area");

// A weapon's ready bit (flags bit 6, GD:PD-21's bit) and its clear mask (the original's FFBFh); a
// button's redraw-on-select bit cleared (flags & FFF7h); OK drawn as the default (state bit 1); the
// list markable (state bit 0); the slider's drag bit (state bit 0).
#define SW_READY 0x0040u
#define SW_READY_CLEAR 0xFFBFu
#define SW_BUTTON_FLAGS_KEEP 0xFFF7u
#define SW_OK_STATE 0x0002u
#define SW_LIST_MARKABLE 0x0001u
#define SW_SLIDER_DRAGGING 0x0001u

// The dialog on weapons_select_dialog's stack (D-1, filereq_run's FilereqBox): the row blocks,
// their marks and slots (the original's row-to-slot table), the count, the small-arms mark, the
// accept and done words, the row the last pass ended on, the layer, the scale, the records and
// controls, the button chain, one event and one result kept across the passes.
typedef struct SelectBox {
    char *rows[SW_ROWS];
    int16_t marks[SW_ROWS];
    int16_t map[SW_ROWS];
    int16_t count;
    uint8_t small;
    int16_t accepted, done;
    int32_t last; // [DR-1.0.1 #275] a row (CP_275 D-16)
    GFX_LAYER layer;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} SelectBox;

// What a branch of the dispatch loop does next: the next gui_dispatch with the event as the branch
// left it (the arrows' key), or the end of this pass's dispatches.
typedef enum { SW_AGAIN, SW_LEAVE } SelectNext;

// D-5 (AD-17 (a)): a row's 35-byte block under the original's name; a NULL block, which the
// original wrote through with sprintf, is FATAL_PORT (the port's mem_alloc fails only under
// mem_test_fail_alloc).
static char *select_block(void)
{
    char *row = mem_alloc(str_slct_wp, SW_ROW_BLOCK);
    if (row == NULL) {
        proc_fatal(FATAL_PORT, 0, "weapons_select_dialog");
    }
    return row;
}

// D-4 (GD:PD-51, widened; AC-32): weapon row r formatted from its own slot s = map[r]: "* %c %s"
// when marked, else its tail " %c %s", the letter "HCRW"[slots[s].mode] and weapons[s]'s name, or
// "DAMAGED" when its charges are 0. The original read slots[r] at its three later formats. D-5
// (AD-17 (c)): a mode of 5 or more, which read past the original's 5-byte copy, is FATAL_PORT
// before the read (mode 4 reads its NUL, which ends the row as the original's %c did); the name is
// copied NUL-ended first, so no read passes name[30]; a row of 35 characters or more, which the
// original wrote past its block, is FATAL_PORT. The shipped game forms neither.
// [DR-1.0.1 #275] r a row (CP_275 D-16).
static void select_weapon_row(SelectBox *b, int32_t r)
{
    int16_t s = b->map[r];
    const SHIP_SLOT *slot = &g_world.game.ship.slots[s];
    if (slot->mode >= SW_LETTERS) {
        proc_fatal(FATAL_PORT, 0, "weapons_select_dialog");
    }
    const ITEM *weapon = &g_world.game.weapons[s];
    char name[SW_NAME_COPY];
    memcpy(name, weapon->name, sizeof weapon->name);
    name[sizeof weapon->name] = '\0';
    const char *text = weapon->charges == 0 ? str_select_damaged : name;
    int letter = (int)(signed char)str_target_mode_letters[slot->mode];
    int n = b->marks[r] != 0
                ? snprintf(b->rows[r], SW_ROW_BLOCK, str_weapon_row_fmt, letter, text)
                : snprintf(b->rows[r], SW_ROW_BLOCK, str_weapon_row_fmt + 1, letter, text);
    if (n < 0 || n >= SW_ROW_BLOCK) {
        proc_fatal(FATAL_PORT, 0, "weapons_select_dialog");
    }
}

// The small-arms row, the last: "* Small Arms %d" when small is set, else its tail, of the spare
// crew (at most 21 characters).
static void select_small_row(SelectBox *b)
{
    char *row = b->rows[b->count - 1];
    if (b->small != 0) {
        snprintf(row, SW_ROW_BLOCK, str_small_arms_row_fmt, (int)g_party.spare_crew);
    } else {
        snprintf(row, SW_ROW_BLOCK, str_small_arms_row_fmt + 1, (int)g_party.spare_crew);
    }
}

// CP_236 F-1 (TA-1.0.1.8 §4.1 Layers, AD-18): the keyboard to the BIOS, the cursor hidden, the
// erase stack emptied; the op area (ABh, 4)-(13Fh, 92h) into a layer over save_op_buffer of its
// 22,000 bytes (a NULL buffer, which the original wrote through at 0000:0000, is FATAL_PORT before
// the save: AD-17 (a)); a row for each slot 0-9 holding a weapon (id not 0), in slot order, marked
// by its bit 6, then the small-arms row marked by small_arms_on's raw byte (row-to-slot 10); then
// the panel redrawn, the box filled in 27h, framed in 3Eh/24h, marked 2 px wider, and its title.
static void select_open(SelectBox *b)
{
    (void)kbd_set_passthrough(SW_PASSTHROUGH);
    mouse_hide();
    drawbuf_erase_restore();
    if (g_sf3.save_op_buffer == NULL) {
        proc_fatal(FATAL_PORT, 0, "weapons_select_dialog");
    }
    b->layer.pixels = g_sf3.save_op_buffer;
    b->layer.size = SW_SAVE_OP_BYTES;
    (void)gfx_layer_save(SW_OP_X1, SW_OP_Y1, SW_OP_X2, SW_OP_Y2, &b->layer);
    int16_t n = 0;
    for (int16_t i = 0; i < SW_SLOTS; i++) {
        const ITEM *weapon = &g_world.game.weapons[i];
        if (weapon->id == 0) {
            continue;
        }
        b->rows[n] = select_block();
        b->map[n] = i;
        b->marks[n] = (int16_t)((weapon->flags & SW_READY) != 0);
        select_weapon_row(b, n);
        n++;
    }
    b->small = g_world.game.small_arms_on;
    b->rows[n] = select_block();
    b->map[n] = SW_SLOTS;
    b->marks[n] = (int16_t)(b->small != 0);
    b->count = (int16_t)(n + 1);
    select_small_row(b);

    button_panel_redraw();
    RECT r = {SW_BOX_X, SW_BOX_Y, SW_BOX_X2, SW_BOX_Y2};
    gfx_set_color(SW_BOX_COLOR);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = SW_BOX_X;
    frame.y = SW_BOX_Y;
    frame.w = SW_BOX_W;
    frame.h = SW_BOX_H;
    gui_draw_frame(&frame, SW_FRAME_TOP_RIGHT, SW_FRAME_BOTTOM_LEFT, 1);
    r.x1 = (int16_t)(r.x1 - SW_BOX_MARK);
    r.y1 = (int16_t)(r.y1 - SW_BOX_MARK);
    r.x2 = (int16_t)(r.x2 + SW_BOX_MARK);
    r.y2 = (int16_t)(r.y2 + SW_BOX_MARK);
    drawbuf_mark_dirty(&r);
    gui_draw_title(SW_TITLE_W, SW_TITLE_X, SW_TITLE_Y, str_select_weapons);
}

// A button of the group, its redraw-on-select bit cleared, chained after prev (NULL: the head).
static GADGET *select_button(GADGET *prev, int16_t id, int16_t x, int16_t y, int16_t w, int16_t h,
                             int16_t hotkey, const char *label)
{
    GADGET *g = gui_button_create(id, SW_GROUP, x, y, w, h, hotkey, label);
    if (prev != NULL) {
        prev->next = g;
    }
    g->flags &= SW_BUTTON_FLAGS_KEEP;
    return g;
}

// CP_236 F-2: the slider (0-47h, page 6, scaled to the rows) at (124h, 2Ah); the buttons CANCEL,
// OK (the default), the arrows, ALL and TARGET in that order; the markable list in the normal font
// at (B9h, 2Ah) in 27h, chained list, slider, buttons.
static void select_controls(SelectBox *b)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = SW_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = SW_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
    b->slider.id = SW_ID_SLIDER;
    b->slider.type = SW_TYPE_SLIDER;
    b->slider.x = SW_SLIDER_X;
    b->slider.y = SW_CONTROL_Y;
    b->slider.w = SW_SLIDER_W;
    b->slider.h = SW_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + 2);
    b->slider.flags |= SW_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    GADGET *cancel = select_button(NULL, SW_ID_CANCEL, SW_CANCEL_X, SW_BUTTON_Y, SW_CANCEL_W,
                                   SW_BUTTON_H, SW_HOTKEY_CANCEL, str_select_cancel);
    GADGET *ok = select_button(cancel, SW_ID_OK, SW_OK_X, SW_BUTTON_Y, SW_OK_W, SW_BUTTON_H,
                               SW_HOTKEY_OK, str_select_ok);
    ok->state |= SW_OK_STATE;
    GADGET *up = select_button(ok, SW_ID_UP, SW_ARROW_X, SW_UP_Y, SW_ARROW_W, SW_ARROW_H,
                               SW_HOTKEY_UP, str_select_guiup_msh);
    GADGET *down = select_button(up, SW_ID_DOWN, SW_ARROW_X, SW_DOWN_Y, SW_ARROW_W, SW_ARROW_H,
                                 SW_HOTKEY_DOWN, str_select_guidown_msh);
    GADGET *all = select_button(down, SW_ID_ALL, SW_ALL_X, SW_BUTTON_Y, SW_ALL_W, SW_BUTTON_H,
                                SW_HOTKEY_ALL, str_select_all);
    (void)select_button(all, SW_ID_TARGET, SW_TARGET_X, SW_BUTTON_Y, SW_TARGET_W, SW_BUTTON_H,
                        SW_HOTKEY_TARGET, str_select_target);
    b->buttons = cancel;

    b->list_rec.color = SW_LIST_COLOR;
    b->list_rec.color_marked = SW_LIST_MARKED;
    b->list_rec.color_current = SW_LIST_CURRENT;
    b->list_rec.color_current_marked = SW_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = SW_LIST_BAR;
    b->list_rec.font = SW_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + 2);
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = b->marks;
    b->list_rec.count = b->count;
    b->list_rec.items = b->rows;
    b->list.id = SW_ID_LIST;
    b->list.type = SW_TYPE_LIST;
    b->list.x = SW_LIST_X;
    b->list.y = SW_CONTROL_Y;
    b->list.w = SW_LIST_W;
    b->list.h = SW_CONTROL_H;
    b->list.state |= SW_LIST_MARKABLE;
    b->list.flags = 0;
    b->list.color = SW_BOX_COLOR;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_236 F-3: ALL: every row marked (the small-arms row's too), small 1, accepted.
static SelectNext select_all(SelectBox *b)
{
    for (int16_t i = 0; i < b->count; i++) {
        b->marks[i] = 1;
    }
    b->small = 1;
    b->done = 1;
    b->accepted = 1;
    return SW_LEAVE;
}

// CP_236 F-5 (GD:PD-51): TARGET, for a weapon row only (current below count - 1, signed): its own
// slot's mode below 3 (unsigned) counts on, else 0, written at once (CANCEL and ESC keep it); the
// row formatted again (D-4), the list drawn and presented. The original cycled slots[current].
static SelectNext select_target(SelectBox *b)
{
    int32_t current = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    if (current >= b->count - 1) {
        return SW_LEAVE;
    }
    SHIP_SLOT *slot = &g_world.game.ship.slots[b->map[current]];
    slot->mode = slot->mode < SW_MODE_LAST_CYCLED ? (uint8_t)(slot->mode + 1u) : 0;
    select_weapon_row(b, current);
    gui_list_draw(&b->list);
    drawbuf_present();
    return SW_LEAVE;
}

// CP_236 F-6: the list's result. Value not 0 (C3's Enter, which also stored -1 into marks[0]):
// done, accepted. Value 0 (C3's markable list: a double click toggled the clicked row and made it
// current; Space toggled the current row and moved down): the small-arms row current toggles small
// (small == 0) and formats that row alone with its mark small; a weapon row current formats it and,
// unless it is row 0, the row above it, each with its own mark, its own slot's weapon and, by D-4,
// its own slot's letter (GD:PD-51); then the list drawn and presented. Which rows are formatted is
// the original's (GD:RL-1): Space from the last weapon row also toggles the small arms and leaves
// that row's prefix stale.
static SelectNext select_list_result(SelectBox *b)
{
    if (b->res.value != 0) {
        b->done = 1;
        b->accepted = 1;
        return SW_LEAVE;
    }
    int32_t current = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    if (current == b->count - 1) {
        b->small = (uint8_t)(b->small == 0);
        select_small_row(b);
        b->marks[current] = b->small;
    } else {
        select_weapon_row(b, current);
        if (current != 0) {
            select_weapon_row(b, current - 1); // [DR-1.0.1 #275] a row
        }
    }
    gui_list_draw(&b->list);
    drawbuf_present();
    return SW_LEAVE;
}

// CP_236 F-3: the slider: not dragged, the list follows the knob; dragged, an event (its result
// unread), the slider's handler and the list following until the drag ends (no tick wait, as the
// original's), then the dispatcher reset.
static SelectNext select_slider(SelectBox *b)
{
    if ((b->slider.state & SW_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return SW_LEAVE;
    }
    while ((b->slider.state & SW_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
    return SW_LEAVE;
}

// CP_236 F-3: one dispatch's result by id, compared as the original's unsigned word: CANCEL done
// and not accepted, OK done and accepted, the arrows the event made Up or Down and dispatched again
// (the jump table at 76DA4), ALL, TARGET, the list and the slider; any other id nothing.
static SelectNext select_branch(SelectBox *b)
{
    switch ((uint16_t)b->res.id) {
    case SW_ID_CANCEL:
        b->done = 1;
        b->accepted = 0;
        return SW_LEAVE;
    case SW_ID_OK:
        b->done = 1;
        b->accepted = 1;
        return SW_LEAVE;
    case SW_ID_UP:
        b->ev.type = SW_EV_KEY;
        b->ev.code = SW_KEY_UP;
        return SW_AGAIN;
    case SW_ID_DOWN:
        b->ev.type = SW_EV_KEY;
        b->ev.code = SW_KEY_DOWN;
        return SW_AGAIN;
    case SW_ID_ALL:
        return select_all(b);
    case SW_ID_TARGET:
        return select_target(b);
    case SW_ID_LIST:
        return select_list_result(b);
    case SW_ID_SLIDER:
        return select_slider(b);
    default:
        return SW_LEAVE;
    }
}

// CP_236 F-4 (D-3, GD:PD-21, AC-30): accepted when (the accept word set and the last pass's code
// not ESC) or the shared event a right release: each weapon row's bit 6 from its mark (rows 0 to
// count - 2, the other bits kept), small_arms_on the small-arms mark; the original's walk also
// wrote the small-arms row's slot 10, past the ten weapons (World +948h). Then the rows and the
// buttons freed, the cursor erased, the dispatcher reset, the op area back and marked, saving 1,
// the keyboard back, the cursor drawn.
static void select_close(SelectBox *b, int16_t code)
{
    if ((b->accepted != 0 && code != SW_KEY_ESC) || b->ev.type == SW_EV_RIGHT_RELEASE) {
        for (int16_t i = 0; i < b->count - 1; i++) {
            ITEM *weapon = &g_world.game.weapons[b->map[i]];
            if (b->marks[i] == 0) {
                weapon->flags &= SW_READY_CLEAR;
            } else {
                weapon->flags |= SW_READY;
            }
        }
        g_world.game.small_arms_on = b->small;
    }
    for (int16_t i = 0; i < b->count; i++) {
        mem_free(b->rows[i], NULL);
    }
    gui_controls_free(b->buttons);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    gfx_layer_restore(&b->layer);
    RECT r = {SW_OP_X1, SW_OP_Y1, SW_OP_X2, SW_OP_Y2};
    drawbuf_mark_dirty(&r);
    g_drawbuf_erase_enabled = 1;
    (void)kbd_set_passthrough(0);
    mouse_cursor_draw();
}

// TA-1.0.1.8 §4.6 (CP_236 D-1 to D-5): SELECT WEAPONS on g_world and g_party, once per tick until
// OK, ALL, Enter, CANCEL, ESC or a right release: ESC and a right release leave at once, without
// that pass's screen_update_end; ESC and CANCEL write nothing but TARGET's modes, the others accept
// (a right release too: GD:RL-1). The event and the result are zeroed once and kept across the
// passes, which no read can tell from the original's unset words (crew_select's rule; CP_236 F-8).
// Original: SF3 weapons_select_dialog (OVL34:0DE7)
void weapons_select_dialog(void)
{
    SJ_TRACE_FN();
    SelectBox box;
    memset(&box, 0, sizeof box);
    SelectBox *b = &box;
    select_open(b);
    select_controls(b);
    gui_draw_controls(&b->list);
    mouse_show();
    screen_update_end();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);

    int16_t code = 0;
    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == SW_KEY_ESC || b->ev.type == SW_EV_RIGHT_RELEASE) {
                break; // straight to the end, without this pass's screen_update_end
            }
        }
        if (code != 0 || g_gui_state != 0) {
            while (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
                if (select_branch(b) == SW_LEAVE) {
                    break;
                }
            }
            if ((uint16_t)b->res.id != SW_ID_SLIDER && b->list_rec.current != b->last) {
                gui_slider_sync(&b->scale, &b->slider, &b->list);
            }
            b->last = b->list_rec.current;
        }
        screen_update_end();
    }
    select_close(b, code);
}

// ---------------------------------------------------------------------------------- ASSIGN CREW

// [DR-1.0.1 #237] [DR-1.0.1 #239] OVL34's strings that ASSIGN CREW reads, under their names with
// their DGROUP offsets (SF3.bin; CP_237 F-10); 45E5 ("%d") is space_internal.h's
// str_crew_count_fmt, which ship_repair reads too (CP_239 D-6).
SPACE_STRING(str_no_crew_to_assign, 28, "YOU HAVE NO CREW TO ASSIGN."); /* 45E8 */
SPACE_STRING(str_setcrew, 8, "setcrew");                                /* 4604 */
SPACE_STRING(str_assign_title_fmt, 22, "ASSIGN CREW  TOTAL %d");        /* 460C */
SPACE_STRING(str_assign_weapon, 8, "WEAPON:");                          /* 4622 */
SPACE_STRING(str_assign_rigging, 9, "RIGGING:");                        /* 462A */
SPACE_STRING(str_assign_spare, 7, "SPARE:");                            /* 4633 */

// [DR-1.0.1 #237] CP_237 F-1, F-2 (D-1): the box's corner and, from it, the three numbers' rows,
// boxes and text column, the panel, the sliders, the bar, the marked area, the title and the
// labels; the label and number colour; the controls' ids and types; the slider's range, its knob's
// length, the clamp and the - 10; the scales; btn_load's error; the events the loop reads.
enum {
    CA_X = 0xB0,
    CA_Y = 0x17,
    CA_ROW_GUNNERS = 0x24,
    CA_ROW_RIGGING = 0x44,
    CA_ROW_SPARE = 0x65,
    CA_NUM_X1 = 0x4D,
    CA_NUM_X2 = 0x5F,
    CA_NUM_TEXT_X = 0x4E,
    CA_NUM_H = 8,
    CA_COLOR = 0x20,
    CA_PANEL_D = 2,
    CA_PANEL_W = 0x87,
    CA_PANEL_H = 0x74,
    CA_PANEL_FLAGS = 0x40,
    CA_SLIDER_DX = 4,
    CA_GUNNERS_DY = 0x12,
    CA_RIGGING_DY = 0x32,
    CA_SLIDER_W = 0x82,
    CA_SLIDER_H = 8,
    CA_SLIDER_MAX = 0x81,
    CA_KNOB = 10,
    CA_KNOB_MAX = 0x80,
    CA_STAND_IN = 0x80,
    CA_BAR_DY = 0x55,
    CA_BAR_COLOR = 2,
    CA_BAR_W = 0x82,
    CA_BAR_X2 = 0x8A,
    CA_BAR_Y2 = 0x5F,
    CA_AREA_X2 = 0x8C,
    CA_AREA_Y2 = 0x76,
    CA_TITLE_W = 0x82,
    CA_TITLE_DX = 1,
    CA_TITLE_DY = 5,
    CA_LABEL_DX = 0x28,
    CA_LABEL_GUNNERS = 0x25,
    CA_LABEL_RIGGING = 0x45,
    CA_LABEL_SPARE = 0x66,
    CA_ID_LESS_W = 0x14,
    CA_ID_MORE_W = 0x15,
    CA_ID_LESS_R = 0x16,
    CA_ID_MORE_R = 0x17,
    CA_ID_CANCEL = 0x18,
    CA_ID_EXIT = 0x19,
    CA_ID_GUNNERS = 0x3EA,
    CA_ID_RIGGING = 0x3EB,
    CA_TYPE_BUTTON = 1,
    CA_TYPE_SLIDER = 2,
    CA_KNOB_SHIFT = 19,
    CA_FIX_SHIFT = 12,
    CA_VALUE_SCALE = 0x77000,
    CA_BAR_SCALE = 0x82,
    CA_NO_SETCREW = 0x83,
    CA_KEY_ESC = 0x1B,
    CA_EV_RIGHT_RELEASE = 4
};

// [DR-1.0.1 #237] A slider's track drawn (flags bit 2) and its knob erased (flags bit 3); its drag
// bit (state bit 0).
#define CA_TRACK 0x0004u
#define CA_ERASE 0x0008u
#define CA_DRAGGING 0x0001u

// [DR-1.0.1 #237] The dialog on crew_assign_dialog's stack (D-1): the gunners, rigging and spare
// counts, their total, the gunners needed and the ship's minimum crew; reg, the original's DI
// (TA-1.0.1.8 AD-13, D-3); the done word; the two sliders' records and controls, the panel, the
// buttons; one event and one result kept across the passes.
typedef struct CrewBox {
    int16_t g, r, s, total, need, cmin;
    int16_t reg, done;
    GUI_SLIDER gunners_rec, rigging_rec;
    GADGET gunners, rigging, panel;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} CrewBox;

// [DR-1.0.1 #237] Where a number's box is marked dirty: not at all (the open's), after its fill or
// after its text (crew_assign_draw_counts' rows).
typedef enum { CA_MARK_NONE, CA_MARK_FILL, CA_MARK_TEXT } CountMark;

// [DR-1.0.1 #237] CP_237 F-8 (D-2): the original's words without UB: a value's low 16 bits and a
// 32-bit pattern, signed; LXLSH@ (the bits shifted out lost), LXMUL@ (the low 32 bits), LDIV@
// (truncating; -2^31 / -1 is -2^31, the quotient's low 32 bits) and LXRSH@ by 12 (arithmetic).
static int16_t crew_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

static int32_t crew_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t crew_shl(int32_t v, int n) { return crew_s32((uint32_t)v << n); }

static int32_t crew_mul(int32_t a, int32_t b) { return crew_s32((uint32_t)a * (uint32_t)b); }

static int32_t crew_ldiv(int32_t a, int32_t b)
{
    return crew_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}

static int32_t crew_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    return crew_s32((u >> CA_FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u));
}

// [DR-1.0.1 #237] A knob's start for n of m before the - 10: (n << 19) / m >> 12, its low word.
// m is never 0 here (the callers test it).
static int16_t crew_knob_raw(int16_t n, int16_t m)
{
    return crew_s16(crew_sar12(crew_ldiv(crew_shl(n, CA_KNOB_SHIFT), m)));
}

// [DR-1.0.1 #237] The - 10 in 16 bits, clamped to 0..80h (signed).
static int16_t crew_knob_clamp(int16_t v)
{
    v = crew_s16((int32_t)v - CA_KNOB);
    if (v < 0) {
        return 0;
    }
    return v > CA_KNOB_MAX ? CA_KNOB_MAX : v;
}

// [DR-1.0.1 #237] CP_237 F-2: the open's knob: 80h for m 0, without the - 10.
static int16_t crew_knob_open(int16_t n, int16_t m)
{
    return m != 0 ? crew_knob_clamp(crew_knob_raw(n, m)) : CA_STAND_IN;
}

// [DR-1.0.1 #237] CP_237 F-4: an accepted button's knob: 80h for m 0, then the - 10 (76h).
static int16_t crew_knob_after(int16_t n, int16_t m)
{
    return crew_knob_clamp(m != 0 ? crew_knob_raw(n, m) : CA_STAND_IN);
}

// [DR-1.0.1 #237] CP_237 F-2 (D-2): the bar's fill (s x 82h << 12) / total >> 12, its low word;
// zero for a total of 0 (0 at the open and in the gunners' drag, 80h after a button and in the
// rigging's drag).
static int16_t crew_bar(int16_t s, int16_t total, int16_t zero)
{
    if (total == 0) {
        return zero;
    }
    return crew_s16(
        crew_sar12(crew_ldiv(crew_shl(crew_mul(s, CA_BAR_SCALE), CA_FIX_SHIFT), total)));
}

// [DR-1.0.1 #237] CP_237 F-5 (D-2): a slider's count (knob << 12) / (77000h / m), its low word;
// zero for m 0 (80h for a click and the rigging's drag, 0 for the gunners' drag). 77000h / m is
// never 0 (14 or more for a 16-bit m).
static int16_t crew_value(int16_t knob, int16_t m, int16_t zero)
{
    if (m == 0) {
        return zero;
    }
    return crew_s16(crew_ldiv(crew_shl(knob, CA_FIX_SHIFT), crew_ldiv(CA_VALUE_SCALE, m)));
}

// [DR-1.0.1 #237] [DR-1.0.1 #239] CP_237 F-1: one number: "%d" in g_sprintf_buf, its box (x + 4Dh,
// y + row)-(x + 5Fh, y + row + 8) filled in the face colour, the text at (x + 4Eh, y + row) in 20h;
// the box marked where mark says.
static void crew_count(int16_t v, int16_t x, int16_t y, int16_t row, CountMark mark)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_crew_count_fmt, (int)v);
    int16_t top = crew_s16((int32_t)y + row);
    RECT r = {crew_s16((int32_t)x + CA_NUM_X1), top, crew_s16((int32_t)x + CA_NUM_X2),
              crew_s16((int32_t)top + CA_NUM_H)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    if (mark == CA_MARK_FILL) {
        drawbuf_mark_dirty(&r);
    }
    text_move_to(crew_s16((int32_t)x + CA_NUM_TEXT_X), top);
    gfx_set_color(CA_COLOR);
    text_draw(g_sprintf_buf);
    if (mark == CA_MARK_TEXT) {
        drawbuf_mark_dirty(&r);
    }
}

// [DR-1.0.1 #237] TA-1.0.1.8 §4.6 (CP_237 F-1): the gunners at row y + 24h, the rigging at y + 44h
// and the spare crew at y + 65h, each "%d" in its box (x + 4Dh)-(x + 5Fh), 8 px high, filled in the
// face colour and drawn in 20h at x + 4Eh; the gunners' and the spare's boxes marked after the
// fill, the rigging's after the text. g_sprintf_buf is left holding the spare's text.
// Original: SF3 crew_assign_draw_counts (OVL34:0000)
void crew_assign_draw_counts(int16_t gunners, int16_t spare, int16_t rigging, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    crew_count(gunners, x, y, CA_ROW_GUNNERS, CA_MARK_FILL);
    crew_count(rigging, x, y, CA_ROW_RIGGING, CA_MARK_TEXT);
    crew_count(spare, x, y, CA_ROW_SPARE, CA_MARK_FILL);
}

// [DR-1.0.1 #237] The bar at (B4h, 6Ch), 82h wide, filled to reg in colour 2.
static void crew_bar_draw(const CrewBox *b)
{
    gui_draw_bar(CA_X + CA_SLIDER_DX, CA_Y + CA_BAR_DY, CA_BAR_COLOR, CA_BAR_W, b->reg);
}

// [DR-1.0.1 #237] The bar's area (B4h, 6Ch)-(13Ah, 76h) marked.
static void crew_bar_mark(void)
{
    RECT r = {CA_X + CA_SLIDER_DX, CA_Y + CA_BAR_DY, CA_X + CA_BAR_X2, CA_Y + CA_BAR_Y2};
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #237] A slider's knob from reg: knob_start reg, knob_end reg + 10.
static void crew_knob_set(GUI_SLIDER *rec, int16_t reg)
{
    rec->knob_start = reg;
    rec->knob_end = crew_s16((int32_t)reg + CA_KNOB);
}

// [DR-1.0.1 #237] One slider of the box, 0-81h, its knob reg: at (B4h, y) 82h x 8, colour 0, its
// track drawn.
static void crew_slider(GADGET *g, GUI_SLIDER *rec, int16_t id, int16_t dy, int16_t reg)
{
    rec->min = 0;
    rec->max = CA_SLIDER_MAX;
    crew_knob_set(rec, reg);
    g->id = id;
    g->type = CA_TYPE_SLIDER;
    g->x = CA_X + CA_SLIDER_DX;
    g->y = crew_s16((int32_t)CA_Y + dy);
    g->w = CA_SLIDER_W;
    g->h = CA_SLIDER_H;
    g->flags |= CA_TRACK;
    g->data = rec;
}

// [DR-1.0.1 #237] CP_237 F-2 (D-4, AD-17 (a)): the cursor hidden, the erase stack emptied, the
// panel redrawn (saving left 0: AD-18); the counts, their 16-bit total, the gunners needed and the
// ship's minimum crew (a byte); the zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised;
// setcrew.btn (NULL: error_exit(83h), which the port's btn_load never gives), each control's
// colour 20h (the original also zeroed the record's word +12h, which the port's GUI_BUTTON has no
// field for: spells.c's F-1 note) and its place moved by (B0h, 17h); a control that is no button
// or has no record, through which the original wrote that colour, is FATAL_PORT first. Then the
// two sliders (knobs at the open: the gunners' of need, the rigging's of cmin), chained rigging,
// gunners, buttons; reg the bar's fill (0 for a total of 0) and the bar; the controls, the area
// (B0h, 17h)-(13Ch, 8Dh) marked, the title, the labels and the three numbers drawn in place without
// marks (not a call: crew_assign_draw_counts runs only after a change); the cursor shown, the
// screen presented, the dispatcher reset with the gunners' chain.
static void crew_open(CrewBox *b)
{
    mouse_hide();
    drawbuf_erase_restore();
    button_panel_redraw();
    b->g = g_party.gunners;
    b->r = g_party.sailing_crew;
    b->s = g_party.spare_crew;
    b->total = crew_s16((int32_t)crew_s16((int32_t)b->g + b->r) + b->s);
    b->need = g_party.gunners_needed;
    b->cmin = g_world.game.ship.crew_min;

    b->panel.x = CA_X + CA_PANEL_D;
    b->panel.y = CA_Y + CA_PANEL_D;
    b->panel.w = CA_PANEL_W;
    b->panel.h = CA_PANEL_H;
    b->panel.flags = CA_PANEL_FLAGS;
    gui_draw_panel(&b->panel, 0);
    b->buttons = btn_load(str_setcrew);
    if (b->buttons == NULL) {
        error_exit(CA_NO_SETCREW);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != CA_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "crew_assign_dialog");
        }
        ((GUI_BUTTON *)g->data)->color = CA_COLOR;
        g->x = crew_s16((int32_t)g->x + CA_X);
        g->y = crew_s16((int32_t)g->y + CA_Y);
    }

    b->reg = crew_knob_open(b->g, b->need);
    crew_slider(&b->gunners, &b->gunners_rec, CA_ID_GUNNERS, CA_GUNNERS_DY, b->reg);
    b->reg = crew_knob_open(b->r, b->cmin);
    crew_slider(&b->rigging, &b->rigging_rec, CA_ID_RIGGING, CA_RIGGING_DY, b->reg);
    b->rigging.next = &b->gunners;
    b->gunners.next = b->buttons;
    b->reg = crew_bar(b->s, b->total, 0);
    crew_bar_draw(b);
    gui_draw_controls(&b->rigging);
    RECT area = {CA_X, CA_Y, CA_X + CA_AREA_X2, CA_Y + CA_AREA_Y2};
    drawbuf_mark_dirty(&area);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_assign_title_fmt, (int)b->total);
    gui_draw_title(CA_TITLE_W, CA_X + CA_TITLE_DX, CA_Y + CA_TITLE_DY, g_sprintf_buf);
    text_draw_shadowed(CA_X + CA_LABEL_DX, CA_Y + CA_LABEL_GUNNERS, CA_COLOR, str_assign_weapon);
    text_draw_shadowed(CA_X + CA_LABEL_DX, CA_Y + CA_LABEL_RIGGING, CA_COLOR, str_assign_rigging);
    text_draw_shadowed(CA_X + CA_LABEL_DX, CA_Y + CA_LABEL_SPARE, CA_COLOR, str_assign_spare);
    crew_count(b->g, CA_X, CA_Y, CA_ROW_GUNNERS, CA_MARK_NONE);
    crew_count(b->r, CA_X, CA_Y, CA_ROW_RIGGING, CA_MARK_NONE);
    crew_count(b->s, CA_X, CA_Y, CA_ROW_SPARE, CA_MARK_NONE);
    mouse_show();
    drawbuf_present();
    (void)gui_dispatch(&b->gunners, NULL, NULL, -1);
}

// [DR-1.0.1 #237] CP_237 F-4 (75CF6): an accepted button: the spare crew total - gunners - rigging
// (16-bit, not clamped); reg the bar's fill (80h for a total of 0), the bar drawn and marked; both
// knobs erased; reg each knob in turn (80h - 10 for a divisor of 0), each slider drawn, so reg ends
// as the rigging's knob; the numbers drawn.
static void crew_accept(CrewBox *b)
{
    b->s = crew_s16((int32_t)crew_s16((int32_t)b->total - b->g) - b->r);
    b->reg = crew_bar(b->s, b->total, CA_STAND_IN);
    crew_bar_draw(b);
    crew_bar_mark();
    b->gunners.flags |= CA_ERASE;
    gui_slider_draw(&b->gunners);
    b->rigging.flags |= CA_ERASE;
    gui_slider_draw(&b->rigging);
    b->reg = crew_knob_after(b->g, b->need);
    crew_knob_set(&b->gunners_rec, b->reg);
    gui_slider_draw(&b->gunners);
    b->reg = crew_knob_after(b->r, b->cmin);
    crew_knob_set(&b->rigging_rec, b->reg);
    gui_slider_draw(&b->rigging);
    crew_assign_draw_counts(b->g, b->s, b->r, CA_X, CA_Y);
}

// [DR-1.0.1 #237] CP_237 F-5, F-6: the spare crew total - gunners - rigging; below 0, the count
// the slider set (*n) takes it back and the spare is 0.
static void crew_rebalance(CrewBox *b, int16_t *n)
{
    b->s = crew_s16((int32_t)crew_s16((int32_t)b->total - b->g) - b->r);
    if (b->s < 0) {
        *n = crew_s16((int32_t)*n + b->s);
        b->s = 0;
    }
}

// [DR-1.0.1 #237] One drag step's redraw: reg the bar's fill, the bar drawn and marked, the
// numbers drawn, the screen presented.
static void crew_drag_step(CrewBox *b, int16_t zero)
{
    b->reg = crew_bar(b->s, b->total, zero);
    crew_bar_draw(b);
    crew_bar_mark();
    crew_assign_draw_counts(b->g, b->s, b->r, CA_X, CA_Y);
    drawbuf_present();
}

// [DR-1.0.1 #237] CP_237 F-5: the gunners' slider. Not dragged, or no spare crew: the gunners from
// the knob (80h for need 0), rebalanced, the numbers drawn; reg kept, the bar not drawn. Dragged
// with a spare count not 0 (-1 drags too): until the drag ends, an event (its result unread), the
// slider's handler, the gunners from the knob (0 for need 0), rebalanced, the step's redraw (the
// bar 0 for a total of 0); then the dispatcher reset with the gunners' chain.
static void crew_gunners_slider(CrewBox *b)
{
    if ((b->gunners.state & CA_DRAGGING) == 0 || b->s == 0) {
        b->g = crew_value(b->gunners_rec.knob_start, b->need, CA_STAND_IN);
        crew_rebalance(b, &b->g);
        crew_assign_draw_counts(b->g, b->s, b->r, CA_X, CA_Y);
        return;
    }
    while ((b->gunners.state & CA_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->gunners, &b->res, &b->ev);
        b->g = crew_value(b->gunners_rec.knob_start, b->need, 0);
        crew_rebalance(b, &b->g);
        crew_drag_step(b, 0);
    }
    (void)gui_dispatch(&b->gunners, NULL, NULL, -1);
}

// [DR-1.0.1 #237] CP_237 F-6: the rigging's slider, as the gunners' with the rigging, cmin and its
// knob, except: the drag needs a spare count above 0; the drag's rigging for cmin 0 is 80h and its
// bar for a total of 0 80h; the reset after it is the gunners' chain's (the original's).
static void crew_rigging_slider(CrewBox *b)
{
    if ((b->rigging.state & CA_DRAGGING) == 0 || b->s <= 0) {
        b->r = crew_value(b->rigging_rec.knob_start, b->cmin, CA_STAND_IN);
        crew_rebalance(b, &b->r);
        crew_assign_draw_counts(b->g, b->s, b->r, CA_X, CA_Y);
        return;
    }
    while ((b->rigging.state & CA_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->rigging, &b->res, &b->ev);
        b->r = crew_value(b->rigging_rec.knob_start, b->cmin, CA_STAND_IN);
        crew_rebalance(b, &b->r);
        crew_drag_step(b, CA_STAND_IN);
    }
    (void)gui_dispatch(&b->gunners, NULL, NULL, -1);
}

// [DR-1.0.1 #237] CP_237 F-3, F-4: one result by id, compared as the original's unsigned word (the
// jump table at 75F8F for 14h-17h): CANCEL reg 0 and done; EXIT done and reg 1; -W while gunners
// are not 0; +W below need (signed) with a spare count above 0; -R while rigging is not 0; +R below
// cmin with a spare count above 0, each accepted change redrawn (a refused one draws nothing and
// keeps reg); the two sliders; any other id nothing.
static void crew_branch(CrewBox *b)
{
    switch ((uint16_t)b->res.id) {
    case CA_ID_CANCEL:
        b->reg = 0;
        b->done = 1;
        break;
    case CA_ID_EXIT:
        b->done = 1;
        b->reg = 1;
        break;
    case CA_ID_LESS_W:
        if (b->g != 0) {
            b->g = crew_s16((int32_t)b->g - 1);
            crew_accept(b);
        }
        break;
    case CA_ID_MORE_W:
        if (b->g < b->need && b->s > 0) {
            b->g = crew_s16((int32_t)b->g + 1);
            crew_accept(b);
        }
        break;
    case CA_ID_LESS_R:
        if (b->r != 0) {
            b->r = crew_s16((int32_t)b->r - 1);
            crew_accept(b);
        }
        break;
    case CA_ID_MORE_R:
        if (b->r < b->cmin && b->s > 0) {
            b->r = crew_s16((int32_t)b->r + 1);
            crew_accept(b);
        }
        break;
    case CA_ID_GUNNERS:
        crew_gunners_slider(b);
        break;
    case CA_ID_RIGGING:
        crew_rigging_slider(b);
        break;
    default:
        break;
    }
}

// [DR-1.0.1 #237] CP_237 F-7 (D-3, D-4; TA-1.0.1.8 AD-13, GD §13): reg not 0 stores the three
// counts into g_party, ship_crew_update with the World's maneuver penalty (its byte signed), and
// at difficulty 0 the ship's maneuver 0. Then the buttons freed, the panel redrawn (saving left 0:
// no layer, AD-18), the buttons after the panel's last one redrawn, the dispatcher reset. No panel
// at the close, which the original read through at 0000:0000, is FATAL_PORT before the read.
static void crew_close(CrewBox *b)
{
    if (b->reg != 0) {
        g_party.gunners = b->g;
        g_party.sailing_crew = b->r;
        g_party.spare_crew = b->s;
        ship_crew_update(&g_world, &g_party, &g_world.game.ship, g_world.game.maneuver_penalty);
        if (g_prefs.difficulty == 0) {
            g_world.game.ship.maneuver = 0;
        }
    }
    gui_controls_free(b->buttons);
    button_panel_redraw();
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_assign_dialog");
    }
    gui_redraw_buttons(g_panel_last_button->next);
    (void)gui_dispatch(NULL, NULL, NULL, -1);
}

// [DR-1.0.1 #237] TA-1.0.1.8 §4.6 (CP_237 F-2-F-9; AD-13, GD:RL-1, RL-5, §13): ASSIGN CREW on
// g_party and g_world. No crew at all (spare, rigging and gunners 0): "YOU HAVE NO CREW TO
// ASSIGN." in 20h and nothing else. Else the box, then once per tick until EXIT or CANCEL, ESC or
// a right release: ESC and a right release leave at once, without that pass's screen_update_end,
// through EXIT's test of reg, so they keep the change whenever reg is not 0: the open's bar fill,
// the rigging knob after an accepted button, the fill after a drag step (a refused button and a
// slider click leave it). A right click's press comes first and is dispatched: C3's dispatcher
// gives it, as no hotkey, to the default id's control, the rigging slider, whose click path sets
// the rigging from its knob (GD:RL-1). CANCEL sets reg 0 and EXIT 1. The event and the result are
// zeroed once and kept across the passes, which no read can tell from the original's unset words
// (CP_236 F-8).
// Original: SF3 crew_assign_dialog (OVL34:0182)
void crew_assign_dialog(void)
{
    SJ_TRACE_FN();
    if (g_party.spare_crew == 0 && g_party.sailing_crew == 0 && g_party.gunners == 0) {
        gui_message_box(str_no_crew_to_assign, CA_COLOR, 0, 0);
        return;
    }
    CrewBox box;
    memset(&box, 0, sizeof box);
    CrewBox *b = &box;
    crew_open(b);
    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == CA_KEY_ESC || b->ev.type == CA_EV_RIGHT_RELEASE) {
                break; // straight to EXIT's test, without this pass's screen_update_end
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(&b->rigging, &b->res, &b->ev, b->rigging.id) != 0) {
            crew_branch(b);
        }
        screen_update_end();
    }
    crew_close(b);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
