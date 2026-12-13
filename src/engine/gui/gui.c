// [DR-1.0.1 #27] [DR-1.0.1 #82] [DR-1.0.1 #83] [DR-1.0.1 #84] [DR-1.0.1 #189] [DR-1.0.1 #220]
// Module engine/gui: the GUI (TA-1.0.1.3 §4.8, §4.9, §4.10; coding plans CP_82, CP_83, CP_84). The
// controls and their records, the .BTN reader, the drawing of buttons, sliders, inputs and lists,
// the input editor, the dispatcher and the handlers; #84 the dialogs, the message box, the pager,
// the briefings and the button panel. #189 (CP_189 D-13): the list handler's two port decisions, GD
// PD-72 (a double click ending off the list is no click) and PD-73 (PgUp stops at the first row).
// Every sum goes through gui_s16 (the original's 16-bit registers); every function of §4.8, §4.9
// and §4.10 is game layer (TA-1.0.1.3 §4.1, MANIFEST) and starts with SJ_TRACE_FN, the static
// helpers do not. #220 brings row F6's printer_check_ready (TA-1.0.1.8 §4.6): platform layer,
// without a trace.
// [DR-1.0.1 #275] Except a list's rows (TA-1.0.1.3 §4.9, amended; TA-1.0.1.9 AD-13; GD:PD-83;
// CP_275 D-15): count, top, current and every row or item number the list's functions and the
// slider's scale compute are int32_t at full width, so a list holds more than 32,767 rows; a list
// whose row arithmetic stays within 16 bits gets the original's results. Pixel coordinates, the
// page (h / row_height) and the scale's bytes stay 16-bit.
#include "engine/gui/gui.h"

// [DR-1.0.1 #82] D-14: the module's links (TA-1.0.1.3 §3).
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
// [DR-1.0.1 #84] D-17: EV_MESSAGE_BOX (TA-1.0.1.3 §4.5).
#include "engine/events/events.h"
// [DR-1.0.1 #84] D-13: the briefing's file.
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
// [DR-1.0.1 #83] D-15: the waits and the BIOS ticks.
#include "engine/tick/tick.h"
// [DR-1.0.1 #84] D-17: g_sprintf_buf and xor_decode_text.
#include "engine/util/util.h"

// [DR-1.0.1 #82] [DR-1.0.1 #84] The C library calls of gui.c (#84: snprintf).
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #82] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #82] The original's error codes (gui_controls.c) and the flag and state bits of
// SJ_decomp docs/platform/gui.md "Flags and state bits".
enum {
    GUI_ERROR_STRUCT = 0x4D,
    GUI_ERROR_SUBGADGET = 0x44,
    GUI_ERROR_TYPE = 0x149,
    GUI_ERROR_LABEL = 0x117,
    GUI_REDRAW = 0x01,
    GUI_TEXT_STYLE = 0x02,
    GUI_LABEL_MSH = 0x20,
    GUI_LABEL_MDA = 0x40,
    GUI_HIDDEN = 0x80,
    SLIDER_VERTICAL = 0x01,
    SLIDER_BAR = 0x02,
    SLIDER_TRACK = 0x04,
    SLIDER_ERASE = 0x08,
    GUI_STATE_ENABLED = 0x01,
    GUI_STATE_DOWN = 0x10,
    GADGET_BYTES = 26,
    BUTTON_BYTES = 36,
    SLIDER_BYTES = 12,
    INPUT_BYTES = 18,
    LIST_BYTES = 28,
    INPUT_REDRAWN = 7,
    TAB_DIGITS = 5
};

// [DR-1.0.1 #83] The event types and key codes of the ring (SJ_decomp docs/platform/input.md) that
// §4.9 reads, and the state bits of gui.md "Flags and state bits" and "The dispatcher".
enum {
    GUI_EV_RELEASE = 2,
    GUI_EV_PRESS = 3,
    GUI_EV_KEY = 6,
    GUI_KEY_ENTER = 0x0D,
    GUI_KEY_ESC = 0x1B,
    GUI_KEY_SPACE = 0x20,
    GUI_KEY_F1 = -0x3B,
    GUI_KEY_F10 = -0x44,
    GUI_KEY_HOME = -0x47,
    GUI_KEY_UP = -0x48,
    GUI_KEY_PGUP = -0x49,
    GUI_KEY_LEFT = -0x4B,
    GUI_KEY_RIGHT = -0x4D,
    GUI_KEY_END = -0x4F,
    GUI_KEY_DOWN = -0x50,
    GUI_KEY_PGDN = -0x51,
    GUI_KEY_INS = -0x52,
    GUI_KEY_DEL = -0x53,
    BUTTON_SELECTED = 0x02,
    BUTTON_SPRINGS = 0x04,
    BUTTON_REPEAT = 0x20,
    SLIDER_DRAGGING = 0x01,
    INPUT_OVERWRITE = 0x01,
    INPUT_EDITED = 0x02,
    LIST_MARKABLE = 0x01,
    GUI_HAS_KEYBOARD = 0x01,
    GUI_REPEATING = 0x02,
    GUI_PRESSED = 0x04
};

// [DR-1.0.1 #82] D-2: no initializer, as GLOBALS.tsv (the image is zero: gui_reset).
int16_t g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2;

// [DR-1.0.1 #83] D-2: g_gui_active has no initializer (GLOBALS.tsv init no); the default id is -1
// (SJ_decomp src/common/gui.c:41).
GADGET *g_gui_active;
int16_t g_gui_default_id = -1;

// [DR-1.0.1 #84] D-2: no initializers (GLOBALS.tsv init no; g_view_rect zero in the image).
GADGET *g_screen_buttons, *g_panel_last_button;
RECT g_gui_status_rect, g_view_rect;
GFX_LAYER *g_gui_status_layer;

// [DR-1.0.1 #82] D-1: the low 16 bits as signed, without C's implementation-defined conversion.
static int16_t gui_s16(int32_t v)
{
    uint16_t low = (uint16_t)((uint32_t)v & 0xFFFFu);
    return low < 0x8000u ? (int16_t)low : (int16_t)((int32_t)low - 0x10000);
}

// [DR-1.0.1 #82] D-1: the original's arithmetic shift by one, rounding down.
static int16_t gui_sar1(int16_t v)
{
    return v >= 0 ? (int16_t)(v / 2) : (int16_t)(-(((int32_t)1 - v) / 2));
}

// [DR-1.0.1 #275] CP_275 D-15 (e): a plain list's chosen row stored into its 16-bit mark word, as
// the word's low 16 bits (the row itself for every list of C3-C8, which count below 32,768 rows).
static int16_t gui_row_word(int32_t row) { return gui_s16(row); }

// [DR-1.0.1 #82] D-1: a little-endian word at byte offset off.
static uint16_t gui_u16(const uint8_t *p, int off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// [DR-1.0.1 #82] D-4: a word of a record's bytes as signed.
static int16_t gui_word(const uint8_t *p, int off) { return gui_s16(gui_u16(p, off)); }

// [DR-1.0.1 #82] D-3. Original: SJ gui_control_alloc (CODE_1400:0017)
GADGET *gui_control_alloc(int16_t type)
{
    SJ_TRACE_FN();
    GADGET *g = mem_alloc("DIA struct", sizeof(GADGET));
    if (g == NULL) {
        error_exit(GUI_ERROR_STRUCT);
    }
    uint32_t size = 0;
    switch ((uint16_t)(type - 1)) {
    case 0:
        size = sizeof(GUI_BUTTON);
        break;
    case 1:
        size = sizeof(GUI_SLIDER);
        break;
    case 2:
        size = sizeof(GUI_INPUT);
        break;
    case 3:
        size = sizeof(GUI_LIST);
        break;
    default:
        break;
    }
    if (size != 0) {
        g->data = mem_alloc("DIA Subgadget", size);
        if (g->data == NULL) {
            error_exit(GUI_ERROR_SUBGADGET);
        }
    }
    return g;
}

// [DR-1.0.1 #82] The test order of the original (asm 250ce): next first, a label only with a
// record and on a button. Original: SJ gui_controls_free (CODE_1400:00DE)
void gui_controls_free(GADGET *list)
{
    SJ_TRACE_FN();
    while (list != NULL) {
        GADGET *next = list->next;
        if (list->data != NULL) {
            if (list->type == 1) {
                GUI_BUTTON *rec = list->data;
                if ((list->flags & GUI_LABEL_MDA) != 0 && rec->label != NULL) {
                    mda_free(rec->label);
                } else if ((list->flags & GUI_TEXT_STYLE) != 0 && rec->label != NULL) {
                    mem_free(rec->label, NULL);
                }
            }
            mem_free(list->data, NULL);
        }
        mem_free(list, NULL);
        list = next;
    }
}

// [DR-1.0.1 #82] D-4: a record block the original wrote through unchecked is FATAL_PORT (D-12).
static void *gui_record_alloc(const char *name, uint32_t size)
{
    void *block = mem_alloc(name, size);
    if (block == NULL) {
        proc_fatal(FATAL_PORT, 0, "gui_control_read");
    }
    return block;
}

// [DR-1.0.1 #82] D-4, D-5, D-6: a button's record and its label. A label's file is loaded before
// its text block is freed; nothing observes the order (R-6) and no fixed name buffer is needed.
static void gui_read_button(GADGET *g, FILEOBJ *file)
{
    uint8_t b[BUTTON_BYTES] = {0};
    GUI_BUTTON *rec = gui_record_alloc("GUI butt", sizeof(GUI_BUTTON));
    g->data = rec;
    file_read(file, b, BUTTON_BYTES);
    rec->nav_up = gui_word(b, 0);
    rec->nav_down = gui_word(b, 2);
    rec->nav_left = gui_word(b, 4);
    rec->nav_right = gui_word(b, 6);
    rec->hotkey = gui_word(b, 8);
    rec->group = gui_word(b, 0x0A);
    rec->color = gui_word(b, 0x10);
    rec->hot_color = gui_word(b, 0x14);
    rec->font = gui_word(b, 0x18);
    if ((g->flags & GUI_TEXT_STYLE) == 0) {
        return;
    }
    uint8_t length[2] = {0};
    file_read(file, length, 2);
    int16_t len = gui_word(length, 0);
    if (len < 0) {
        error_exit(GUI_ERROR_LABEL);
    }
    // The + 3 stays: a read past a trailing '^' needs it (gui_button_draw_label).
    char *text = mem_alloc("GUI Sys text", (uint32_t)len + 3);
    if (text == NULL) {
        error_exit(GUI_ERROR_LABEL);
    }
    rec->label = text;
    file_read(file, text, (uint32_t)len);
    text[len] = '\0';
    if (text[0] == '~') {
        g->flags |= GUI_LABEL_MSH;
        rec->label = msh_load(text + 1);
        mem_free(text, NULL);
    } else if (text[0] == '`') {
        g->flags |= GUI_LABEL_MDA;
        MDA_ANIM *anim = mda_load(text + 1, gui_s16((int32_t)g->x + gui_sar1(g->w)),
                                  gui_s16((int32_t)g->y + gui_sar1(g->h)));
        rec->label = anim;
        if (anim != NULL) {
            anim->x = gui_s16((int32_t)anim->x - (gui_u16(anim->data, 4) >> 1));
            anim->y = gui_s16((int32_t)anim->y - (gui_u16(anim->data, 6) >> 1));
        }
        mem_free(text, NULL);
    }
}

// [DR-1.0.1 #82] D-5: types 2-4; a record's own pointers start NULL (mem_alloc zeroes them).
static void gui_read_slider(GADGET *g, FILEOBJ *file)
{
    uint8_t b[SLIDER_BYTES] = {0};
    GUI_SLIDER *rec = gui_record_alloc("GUI slider", sizeof(GUI_SLIDER));
    g->data = rec;
    file_read(file, b, SLIDER_BYTES);
    rec->min = gui_word(b, 0);
    rec->max = gui_word(b, 2);
    rec->knob_start = gui_word(b, 4);
    rec->knob_end = gui_word(b, 6);
    memcpy(rec->unknown_8, b + 8, sizeof rec->unknown_8);
}

// [DR-1.0.1 #82] D-5.
static void gui_read_input(GADGET *g, FILEOBJ *file)
{
    uint8_t b[INPUT_BYTES] = {0};
    GUI_INPUT *rec = gui_record_alloc("GUI input", sizeof(GUI_INPUT));
    g->data = rec;
    file_read(file, b, INPUT_BYTES);
    rec->scroll = gui_word(b, 0);
    rec->cursor = gui_word(b, 2);
    rec->maxlen = gui_word(b, 4);
    rec->color = gui_word(b, 6);
    rec->cursor_color[0] = gui_word(b, 8);
    rec->cursor_color[1] = gui_word(b, 0x0A);
    rec->unknown_c = gui_word(b, 0x0C);
}

// [DR-1.0.1 #82] D-5.
static void gui_read_list(GADGET *g, FILEOBJ *file)
{
    uint8_t b[LIST_BYTES] = {0};
    GUI_LIST *rec = gui_record_alloc("GUI plist", sizeof(GUI_LIST));
    g->data = rec;
    file_read(file, b, LIST_BYTES);
    rec->color = gui_word(b, 0);
    rec->color_marked = gui_word(b, 2);
    rec->color_current = gui_word(b, 4);
    rec->color_current_marked = gui_word(b, 6);
    rec->bar_color = gui_word(b, 8);
    rec->row_height = gui_word(b, 0x0A);
    rec->count = gui_word(b, 0x0C);
    rec->top = gui_word(b, 0x0E);
    rec->current = gui_word(b, 0x10);
    rec->font = gui_word(b, 0x12);
}

// [DR-1.0.1 #82] D-4: the asm's order: g's words as bytes, overlaid by what the file gives, so a
// short read keeps the byte overlay and returns 1 with the pointers untouched.
// Original: SJ gui_control_read (CODE_1400:0324)
int16_t gui_control_read(GADGET *g, FILEOBJ *file)
{
    SJ_TRACE_FN();
    uint8_t raw[GADGET_BYTES] = {0};
    const uint16_t words[9] = {(uint16_t)g->id,    (uint16_t)g->type, (uint16_t)g->x,
                               (uint16_t)g->y,     (uint16_t)g->w,    (uint16_t)g->h,
                               (uint16_t)g->color, g->flags,          g->state};
    for (int i = 0; i < 9; i++) {
        raw[i * 2] = (uint8_t)(words[i] & 0xFF);
        raw[i * 2 + 1] = (uint8_t)(words[i] >> 8);
    }
    uint16_t got = file_read(file, raw, GADGET_BYTES);
    g->id = gui_word(raw, 0);
    g->type = gui_word(raw, 2);
    g->x = gui_word(raw, 4);
    g->y = gui_word(raw, 6);
    g->w = gui_word(raw, 8);
    g->h = gui_word(raw, 0x0A);
    g->color = gui_word(raw, 0x0C);
    g->flags = gui_u16(raw, 0x0E);
    g->state = gui_u16(raw, 0x10);
    if (got != GADGET_BYTES) {
        return 1;
    }
    g->data = NULL;
    g->next = NULL;
    switch ((uint16_t)(g->type - 1)) {
    case 0:
        gui_read_button(g, file);
        break;
    case 1:
        gui_read_slider(g, file);
        break;
    case 2:
        gui_read_input(g, file);
        break;
    case 3:
        gui_read_list(g, file);
        break;
    default:
        error_exit(GUI_ERROR_TYPE);
    }
    uint8_t c = file_getc(file);
    if (c == 0xFF) {
        return 1;
    }
    file_ungetc((char)c, file);
    return 0;
}

// [DR-1.0.1 #82] D-7: the name built on the C library's heap, so it leaves no block; a NULL file
// reads nothing (TA-1.0.1.2 AD-13 (d)). Original: SJ btn_load (CODE_15E1:295F)
GADGET *btn_load(const char *name)
{
    SJ_TRACE_FN();
    size_t len = strlen(name);
    char *full = malloc(len + 5);
    FILEOBJ *file = NULL;
    if (full != NULL) {
        memcpy(full, name, len);
        memcpy(full + len, ".btn", 5);
        file = file_open(full, "r");
        free(full);
    }
    GADGET *head = gui_control_alloc(5);
    GADGET *g = head;
    while (gui_control_read(g, file) == 0) {
        GADGET *next = gui_control_alloc(5);
        g->next = next;
        g = next;
    }
    file_close(file);
    return head;
}

// [DR-1.0.1 #82] Original: SJ gui_init (CODE_0F02:055A)
void gui_init(void) { SJ_TRACE_FN(); }

// [DR-1.0.1 #82] Original: SJ gui_set_colors (CODE_0F02:0541)
void gui_set_colors(int16_t light, int16_t face, int16_t dark)
{
    SJ_TRACE_FN();
    g_gui_color_light = light;
    g_gui_color_face = face;
    g_gui_color_dark = dark;
}

// [DR-1.0.1 #82] Original: SJ gui_list_bounds (CODE_0F02:0092)
void gui_list_bounds(GADGET *list)
{
    SJ_TRACE_FN();
    if (list == NULL) {
        g_gui_bounds_x1 = 0;
        g_gui_bounds_y1 = 0;
        g_gui_bounds_x2 = 500;
        g_gui_bounds_y2 = 500;
        return;
    }
    g_gui_bounds_x1 = 0x4E20;
    g_gui_bounds_y1 = 0x4E20;
    g_gui_bounds_x2 = 0;
    g_gui_bounds_y2 = 0;
    for (; list != NULL; list = list->next) {
        if (list->x < g_gui_bounds_x1) {
            g_gui_bounds_x1 = list->x;
        }
        int16_t x2 = gui_s16((int32_t)list->x + list->w);
        if (g_gui_bounds_x2 < x2) {
            g_gui_bounds_x2 = x2;
        }
        if (list->y < g_gui_bounds_y1) {
            g_gui_bounds_y1 = list->y;
        }
        int16_t y2 = gui_s16((int32_t)list->y + list->h);
        if (g_gui_bounds_y2 < y2) {
            g_gui_bounds_y2 = y2;
        }
    }
}

// [DR-1.0.1 #82] D-8: a reversed gfx_hline or gfx_line argument stays as the original's.
// Original: SJ gui_draw_frame (CODE_0F02:1CF2)
void gui_draw_frame(GADGET *g, int16_t color_top_right, int16_t color_bottom_left, int16_t width)
{
    SJ_TRACE_FN();
    int16_t x1 = g->x;
    int16_t x2 = gui_s16((int32_t)x1 + g->w);
    int16_t y1 = g->y;
    int16_t y2 = gui_s16((int32_t)y1 + g->h);
    for (int16_t i = 0;; i++) {
        y1 = gui_s16((int32_t)y1 - 1);
        x1 = gui_s16((int32_t)x1 - 1);
        if (i >= width) {
            break;
        }
        gfx_set_color(color_top_right);
        gfx_hline(x1, x2, y1);
        gfx_line(x2, y1, x2, y2);
        gfx_set_color(color_bottom_left);
        gfx_hline(x1, x2, y2);
        gfx_line(x1, y1, x1, y2);
        x2 = gui_s16((int32_t)x2 + 1);
        y2 = gui_s16((int32_t)y2 + 1);
    }
}

// [DR-1.0.1 #82] D-8. Original: SJ gui_update_anims (CODE_0F02:28E8)
void gui_update_anims(GADGET *list)
{
    SJ_TRACE_FN();
    for (; list != NULL; list = list->next) {
        if (list->type == 1 && (list->flags & GUI_LABEL_MDA) != 0) {
            const GUI_BUTTON *rec = list->data;
            // D-12: no record or a failed load animates nothing.
            if (rec != NULL && rec->label != NULL) {
                mda_update(rec->label);
            }
        }
    }
}

// [DR-1.0.1 #82] D-8. Original: SJ gui_start_anims (CODE_0F02:2933)
void gui_start_anims(GADGET *list)
{
    SJ_TRACE_FN();
    for (; list != NULL; list = list->next) {
        if (list->type == 1 && (list->flags & GUI_LABEL_MDA) != 0) {
            const GUI_BUTTON *rec = list->data;
            // D-12.
            if (rec != NULL && rec->label != NULL) {
                mda_start(rec->label);
            }
        }
    }
}

// [DR-1.0.1 #82] D-8: the shadow pass of a text label ('^' skipped, the letter drawn).
static void gui_label_shadow(const char *p)
{
    while (*p != '\0') {
        if (*p == '^') {
            p++;
        }
        font_draw_char(*p);
        p++;
    }
}

// [DR-1.0.1 #82] D-8: the text pass, the letter after '^' in hot_color.
static void gui_label_text(const char *p, const GUI_BUTTON *rec)
{
    gfx_set_color(rec->color);
    while (*p != '\0') {
        if (*p == '^') {
            gfx_set_color(rec->hot_color);
            font_draw_char(p[1]);
            p += 2;
            gfx_set_color(rec->color);
        } else {
            font_draw_char(*p);
            p++;
        }
    }
}

// [DR-1.0.1 #82] D-8: data is read only inside the MSH and text paths, in that order, so a dialog's
// stack panel with flags 40h and a garbage data is never read through; a control with no record
// draws nothing (AD-12 (n)). Original: SJ gui_button_draw_label (CODE_0F02:297E)
void gui_button_draw_label(GADGET *g)
{
    SJ_TRACE_FN();
    if ((g->flags & GUI_LABEL_MSH) != 0) {
        const GUI_BUTTON *rec = g->data;
        if (rec == NULL || rec->label == NULL) {
            return;
        }
        g_drawbuf_erase_enabled = 0;
        const uint8_t *img = rec->label;
        msh_draw(
            rec->label,
            gui_s16((int32_t)gui_s16((int32_t)g->x + gui_sar1(g->w)) - (gui_u16(img, 4) >> 1)),
            gui_s16((int32_t)gui_s16((int32_t)g->y + gui_sar1(g->h)) - (gui_u16(img, 6) >> 1)));
        return;
    }
    if ((g->flags & GUI_LABEL_MDA) != 0) {
        return;
    }
    const GUI_BUTTON *rec = g->data;
    if (rec == NULL) {
        return;
    }
    font_set(text_font(rec->font));
    const char *label = rec->label;
    int16_t width = gui_s16((int32_t)text_width(label) - text_width("^"));
    int16_t x = gui_s16((int32_t)gui_sar1(gui_s16((int32_t)g->w - width)) + g->x);
    int16_t y = gui_s16((int32_t)gui_sar1(gui_s16((int32_t)g->h - g_font->height)) + g->y);
    text_move_to(gui_s16((int32_t)x + 1), gui_s16((int32_t)y + 1));
    gfx_set_color(g_gui_color_dark);
    gui_label_shadow(label);
    text_move_to(x, y);
    gui_label_text(label, rec);
}

// [DR-1.0.1 #82] The panel's rectangle: the control's own, inclusive.
static void gui_panel_fill(GADGET *g)
{
    RECT r = {g->x, g->y, gui_s16((int32_t)g->x + g->w - 1), gui_s16((int32_t)g->y + g->h - 1)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
}

// [DR-1.0.1 #82] Original: SJ gui_draw_panel (CODE_0F02:2B5C)
void gui_draw_panel(GADGET *g, int16_t style)
{
    SJ_TRACE_FN();
    switch (style) {
    case 0:
        gui_panel_fill(g);
        gui_draw_frame(g, g_gui_color_light, g_gui_color_dark, 1);
        gui_button_draw_label(g);
        break;
    case 1:
        gui_draw_frame(g, g_gui_color_dark, g_gui_color_light, 1);
        break;
    case 2:
        gui_draw_frame(g, g_gui_color_light, g_gui_color_dark, 1);
        break;
    case 4:
        gui_panel_fill(g);
        gui_draw_frame(g, g_gui_color_dark, g_gui_color_light, 1);
        gui_button_draw_label(g);
        break;
    default:
        break;
    }
}

// [DR-1.0.1 #82] D-6, D-12: a copy of the label, "~name" an MSH label with no fixed name buffer.
// Original: SJ gui_button_create (CODE_0F02:2C9C)
GADGET *gui_button_create(int16_t id, int16_t group, int16_t x, int16_t y, int16_t w, int16_t h,
                          int16_t hotkey, const char *label)
{
    SJ_TRACE_FN();
    GADGET *g = gui_control_alloc(1);
    GUI_BUTTON *rec = g->data;
    g->type = 1;
    g->x = x;
    g->y = y;
    g->w = w;
    g->h = h;
    g->id = id;
    g->color = g_gui_color_face;
    g->state |= GUI_STATE_ENABLED | 0x04;
    g->flags |= GUI_REDRAW | GUI_TEXT_STYLE;
    rec->group = group;
    rec->hotkey = hotkey;
    size_t len = strlen(label);
    char *text = mem_alloc("Sys butt", (uint32_t)len + 3);
    if (text == NULL) {
        proc_fatal(FATAL_PORT, 0, "gui_button_create");
    }
    memcpy(text, label, len + 1);
    rec->label = text;
    rec->color = g_gui_color_light;
    rec->hot_color = 0x10;
    rec->font = 1;
    if (text[0] == '~') {
        g->flags |= GUI_LABEL_MSH;
        rec->label = msh_load(text + 1);
        mem_free(text, NULL);
    }
    return g;
}

// [DR-1.0.1 #82] D-8: an image-style button's redraw draws its label image and no state image
// (AD-12 (j), R-3). Original: SJ gui_button_draw (CODE_0F02:2E26)
void gui_button_draw(GADGET *g)
{
    SJ_TRACE_FN();
    if ((g->flags & GUI_HIDDEN) != 0) {
        return;
    }
    if ((g->flags & GUI_TEXT_STYLE) == 0) {
        if ((g->flags & GUI_REDRAW) != 0) {
            const GUI_BUTTON *rec = g->data;
            if (rec != NULL && rec->label != NULL) {
                msh_draw(rec->label, g->x, g->y);
            }
            g->flags &= (uint16_t)~GUI_REDRAW;
        }
        return;
    }
    if ((g->flags & GUI_REDRAW) != 0) {
        gui_draw_panel(g, 0);
        g->flags &= (uint16_t)~GUI_REDRAW;
    }
    if ((g->state & GUI_STATE_ENABLED) == 0) {
        gui_draw_panel(g, 4);
    } else if ((g->state & GUI_STATE_DOWN) == 0) {
        gui_draw_panel(g, 2);
    } else {
        gui_draw_panel(g, 1);
    }
    RECT r = {gui_s16((int32_t)g->x - 2), gui_s16((int32_t)g->y - 2),
              gui_s16((int32_t)g->x + g->w + 2), gui_s16((int32_t)g->y + g->h + 2)};
    drawbuf_mark_dirty(&r);
}

// [DR-1.0.1 #82] D-8. Original: SJ gui_slider_draw (CODE_0F02:3002)
void gui_slider_draw(GADGET *g)
{
    SJ_TRACE_FN();
    const GUI_SLIDER *rec = g->data;
    mouse_cursor_erase();
    if ((g->flags & SLIDER_TRACK) != 0) {
        RECT track = {gui_s16((int32_t)g->x - 1), gui_s16((int32_t)g->y - 1),
                      gui_s16((int32_t)g->x + g->w), gui_s16((int32_t)g->y + g->h)};
        gfx_set_color(g->color);
        gfx_fill_rect(&track);
        drawbuf_mark_dirty(&track);
        gui_draw_frame(g, g_gui_color_dark, g_gui_color_light, 1);
        g->flags &= (uint16_t)~SLIDER_TRACK;
    }
    RECT r;
    GADGET box;
    memset(&box, 0, sizeof box);
    bool vertical = (g->flags & SLIDER_VERTICAL) != 0;
    if ((g->flags & SLIDER_BAR) == 0) {
        if (!vertical) {
            r.x1 = gui_s16((int32_t)g->x + rec->knob_start);
            r.y1 = g->y;
            box.w = gui_s16((int32_t)rec->knob_end - rec->knob_start - 1);
            box.h = gui_s16((int32_t)g->h - 2);
        } else {
            r.x1 = g->x;
            r.y1 = gui_s16((int32_t)rec->knob_start + g->y);
            box.w = gui_s16((int32_t)g->w - 2);
            box.h = gui_s16((int32_t)rec->knob_end - rec->knob_start - 1);
        }
    } else {
        if (!vertical) {
            r.x1 = g->x;
            r.y1 = g->y;
            box.w = gui_s16((int32_t)g->w - rec->knob_end - 2);
            box.h = gui_s16((int32_t)g->h - 2);
        } else {
            r.x1 = g->x;
            r.y1 = gui_s16((int32_t)rec->knob_start + g->y);
            box.w = gui_s16((int32_t)g->w - 2);
            box.h = gui_s16((int32_t)g->h - rec->knob_start - 3);
        }
    }
    box.y = gui_s16((int32_t)r.y1 + 1);
    box.x = gui_s16((int32_t)r.x1 + 1);
    r.x2 = gui_s16((int32_t)box.x + box.w);
    r.y2 = gui_s16((int32_t)box.y + box.h);
    if ((g->flags & SLIDER_ERASE) == 0) {
        gfx_set_color(g_gui_color_face);
        gfx_fill_rect(&r);
        gui_draw_frame(&box, g_gui_color_light, g_gui_color_dark, 1);
    } else {
        gfx_set_color(g->color);
        g->flags &= (uint16_t)~SLIDER_ERASE;
        gfx_fill_rect(&r);
    }
    drawbuf_mark_dirty(&r);
    mouse_cursor_draw();
}

// [DR-1.0.1 #82] D-9: the erase restore is guarded as screen_update_begin (CP_68 D-8).
// Original: SJ gui_input_draw (CODE_0F02:32D2)
void gui_input_draw(GADGET *g)
{
    SJ_TRACE_FN();
    if (g_drawbuf_current != NULL && g_drawbuf_current->erase_buf != NULL) {
        drawbuf_erase_restore();
    }
    if ((g->flags & 1) != 0) {
        mouse_cursor_erase();
        gui_input_edit(g, 0);
        g->flags &= 0xFFFEu;
        mouse_cursor_draw();
    }
}

// [DR-1.0.1 #82] D-9: the box, the visible text over a temporary NUL and the underline.
static int16_t gui_input_redraw(GADGET *g, GUI_INPUT *rec, int16_t underline_x)
{
    g->x = gui_s16((int32_t)g->x - 2);
    g->y = gui_s16((int32_t)g->y - 2);
    g->w = gui_s16((int32_t)g->w + 4);
    gfx_set_color(g->color);
    RECT r = {g->x, g->y, gui_s16((int32_t)g->x + g->w - 1), gui_s16((int32_t)g->y + g->h - 1)};
    gfx_fill_rect(&r);
    gui_draw_frame(g, g_gui_color_dark, g_gui_color_light, 1);
    r.x1 = gui_s16((int32_t)g->x - 1);
    r.y1 = gui_s16((int32_t)g->y - 1);
    r.x2 = gui_s16((int32_t)g->x + g->w + 1);
    r.y2 = gui_s16((int32_t)g->y + g->h + 1);
    g->x = gui_s16((int32_t)g->x + 2);
    g->y = gui_s16((int32_t)g->y + 2);
    g->w = gui_s16((int32_t)g->w - 4);
    gfx_set_color(rec->color);
    char *end = rec->buf + rec->scroll;
    int16_t used = 0;
    while (*end != '\0') {
        int16_t advance = font_char_width(*end);
        if (gui_s16((int32_t)used + advance) > g->w) {
            break;
        }
        used = gui_s16((int32_t)used + advance);
        end++;
    }
    char cut = *end;
    *end = '\0';
    text_move_to(g->x, g->y);
    text_draw(rec->buf + rec->scroll);
    *end = cut;
    if ((g_gui_state & 1) == 0) {
        gfx_set_color(g_gui_color_face);
    } else {
        gfx_set_color(rec->cursor_color[g->state & 1]);
    }
    char under = rec->buf[rec->cursor];
    int16_t cell = under == '\0' ? font_char_width(' ') : font_char_width(under);
    int16_t x1 = gui_s16((int32_t)g->x + underline_x);
    gfx_hline(x1, gui_s16((int32_t)x1 + cell - 1), gui_s16((int32_t)g->y + g_font->height));
    drawbuf_mark_dirty(&r);
    return INPUT_REDRAWN;
}

// [DR-1.0.1 #83] Original: SJ gui_input_find_space_left (CODE_0F02:1D97)
int16_t gui_input_find_space_left(const char *s, int16_t pos)
{
    SJ_TRACE_FN();
    while (pos >= 1) {
        if (s[pos] == ' ') {
            return pos;
        }
        pos = gui_s16((int32_t)pos - 1);
    }
    return 0;
}

// [DR-1.0.1 #83] Original: SJ gui_input_skip_spaces_left (CODE_0F02:1DBB)
int16_t gui_input_skip_spaces_left(const char *s, int16_t pos)
{
    SJ_TRACE_FN();
    while (pos >= 1) {
        if (s[pos] != ' ') {
            return pos;
        }
        pos = gui_s16((int32_t)pos - 1);
    }
    return 0;
}

// [DR-1.0.1 #83] R-9: s[pos] is read for a negative pos, as the original; gui_input_edit clamps
// the cursor first. Original: SJ gui_input_find_space_right (CODE_0F02:1DDF)
int16_t gui_input_find_space_right(const char *s, int16_t pos)
{
    SJ_TRACE_FN();
    int16_t len = gui_s16((int32_t)strlen(s));
    while (pos < len) {
        if (s[pos] == ' ') {
            return pos;
        }
        pos = gui_s16((int32_t)pos + 1);
    }
    return len;
}

// [DR-1.0.1 #83] R-9. Original: SJ gui_input_skip_spaces_right (CODE_0F02:1E25)
int16_t gui_input_skip_spaces_right(const char *s, int16_t pos)
{
    SJ_TRACE_FN();
    int16_t len = gui_s16((int32_t)strlen(s));
    while (pos < len) {
        if (s[pos] != ' ') {
            return pos;
        }
        pos = gui_s16((int32_t)pos + 1);
    }
    return len;
}

// [DR-1.0.1 #83] Over the spaces before the cursor first; 0 when no space precedes and the text
// does not start with one. Original: SJ gui_input_word_left (CODE_0F02:1E6B)
void gui_input_word_left(GUI_INPUT *in)
{
    SJ_TRACE_FN();
    int16_t pos = in->cursor;
    if (pos != 0 && in->buf[pos - 1] == ' ') {
        pos = gui_input_find_space_left(in->buf, pos);
        pos = gui_input_skip_spaces_left(in->buf, pos);
    }
    pos = gui_input_find_space_left(in->buf, pos);
    in->cursor = pos != 0 || in->buf[0] == ' ' ? gui_s16((int32_t)pos + 1) : 0;
}

// [DR-1.0.1 #83] Past the word and the spaces after it; a result of 0 becomes the end, as the
// original. Original: SJ gui_input_word_right (CODE_0F02:1ED9)
void gui_input_word_right(GUI_INPUT *in)
{
    SJ_TRACE_FN();
    int16_t pos = gui_input_skip_spaces_right(in->buf, in->cursor);
    pos = gui_input_find_space_right(in->buf, pos);
    pos = gui_input_skip_spaces_right(in->buf, pos);
    if (pos == 0) {
        pos = gui_s16((int32_t)strlen(in->buf));
    }
    in->cursor = pos;
}

// [DR-1.0.1 #83] The tail copied down over from..to-1. Original: SJ gui_input_delete
// (CODE_0F02:1F3B)
void gui_input_delete(GADGET *g, int16_t from, int16_t to)
{
    SJ_TRACE_FN();
    if (from < 0) {
        return;
    }
    GUI_INPUT *rec = g->data;
    int16_t len = gui_s16((int32_t)strlen(rec->buf));
    if (len < from) {
        from = len;
    }
    if (to < from) {
        to = from;
    }
    if (len < to) {
        to = len;
    }
    char *dst = rec->buf + from;
    const char *src = rec->buf + to;
    while (*src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
}

// [DR-1.0.1 #83] D-13: a printable key 20h-7Eh (the whole word). An unedited input loses its text
// first; overwrite while the cursor is inside the text; otherwise insert while the text is shorter
// than maxlen, the key at the cursor, or after the NUL when the cleared text left the cursor past
// its end (the original's lost character). The original's pointer walk is indexes here, so it
// forms no pointer before buf.
static bool gui_input_type(GADGET *g, GUI_INPUT *rec, int16_t key)
{
    if ((uint16_t)key < 0x20u || (uint16_t)key >= 0x7Fu) {
        return false;
    }
    if ((g->state & INPUT_EDITED) == 0) {
        rec->buf[0] = '\0';
    }
    int16_t len = gui_s16((int32_t)strlen(rec->buf));
    if ((g->state & INPUT_OVERWRITE) != 0 && rec->cursor < len) {
        rec->buf[rec->cursor] = (char)key;
        rec->cursor = gui_s16((int32_t)rec->cursor + 1);
        return true;
    }
    if (len < rec->maxlen) {
        rec->buf[len + 1] = '\0';
        for (int16_t i = len; i >= rec->cursor; i--) {
            rec->buf[i + 1] = rec->buf[i];
        }
        rec->buf[rec->cursor <= len ? rec->cursor : len + 1] = (char)key;
        rec->cursor = gui_s16((int32_t)rec->cursor + 1);
    }
    return true;
}

// [DR-1.0.1 #83] D-13: the asm's dispatch (22049-220a0; tables 22683, 2265d): true for a key it
// knows and for a printable one, false for any other and for Backspace at the start.
static bool gui_input_key(GADGET *g, GUI_INPUT *rec, int16_t key)
{
    switch (key) {
    case 0x00:
        return true;
    case 0x01:
        gui_input_word_left(rec);
        return true;
    case 0x06:
        gui_input_word_right(rec);
        return true;
    case GUI_KEY_LEFT:
    case 0x13:
        if (rec->cursor != 0) {
            rec->cursor = gui_s16((int32_t)rec->cursor - 1);
        }
        return true;
    case GUI_KEY_RIGHT:
    case 0x04:
        if (rec->buf[rec->cursor] != '\0') {
            rec->cursor = gui_s16((int32_t)rec->cursor + 1);
        }
        return true;
    case GUI_KEY_HOME:
        rec->cursor = 0;
        return true;
    case GUI_KEY_END:
        rec->cursor = gui_s16((int32_t)strlen(rec->buf));
        return true;
    case GUI_KEY_DEL:
    case 0x07:
        gui_input_delete(g, rec->cursor, gui_s16((int32_t)rec->cursor + 1));
        return true;
    case 0x08:
        if (rec->cursor == 0) {
            return false;
        }
        rec->cursor = gui_s16((int32_t)rec->cursor - 1);
        gui_input_delete(g, rec->cursor, gui_s16((int32_t)rec->cursor + 1));
        return true;
    case GUI_KEY_INS:
    case 0x09:
        g->state ^= INPUT_OVERWRITE;
        return true;
    case 0x0B:
        rec->buf[rec->cursor] = '\0';
        return true;
    case 0x14: {
        int16_t at = rec->cursor;
        gui_input_word_right(rec);
        gui_input_delete(g, at, rec->cursor);
        rec->cursor = at;
        return true;
    }
    case 0x17: {
        int16_t at = rec->cursor;
        gui_input_word_left(rec);
        gui_input_delete(g, rec->cursor, at);
        return true;
    }
    case 0x18:
    case 0x19:
        rec->cursor = 0;
        rec->buf[0] = '\0';
        return true;
    default:
        return gui_input_type(g, rec, key);
    }
}

// [DR-1.0.1 #82] [DR-1.0.1 #83] D-9 (CP_82), D-13 (CP_83): the prelude's clamps, the key, the
// edited bit for any nonzero key, the scroll clamp, then the redraw, which a result of 0 skips.
// Original: SJ gui_input_edit (CODE_0F02:1FDA)
int16_t gui_input_edit(GADGET *g, int16_t key)
{
    SJ_TRACE_FN();
    GUI_INPUT *rec = g->data;
    int16_t result = 0;
    if (rec->cursor < 0) {
        rec->cursor = 0;
        rec->scroll = 0;
        result = INPUT_REDRAWN;
    }
    int16_t len = gui_s16((int32_t)strlen(rec->buf));
    if (len < rec->cursor) {
        rec->cursor = len;
        result = INPUT_REDRAWN;
    }
    if (gui_input_key(g, rec, key)) {
        result = INPUT_REDRAWN;
    }
    if (key != 0) {
        g->state |= INPUT_EDITED;
    }
    if (rec->cursor < rec->scroll) {
        rec->scroll = rec->cursor;
        result = INPUT_REDRAWN;
    }
    if (result == 0) {
        return 0;
    }
    for (;;) {
        int16_t underline_x = 0;
        int16_t index = rec->scroll;
        const char *p = rec->buf + index;
        int16_t pen = 0;
        for (;;) {
            if (rec->cursor < index) {
                return gui_input_redraw(g, rec, underline_x);
            }
            if (rec->cursor == index) {
                underline_x = pen;
            }
            int16_t advance;
            if (*p == '\0') {
                advance = font_char_width(' ');
            } else {
                advance = font_char_width(*p);
                p++;
            }
            pen = gui_s16((int32_t)pen + advance);
            if (g->w <= pen) {
                break;
            }
            index = gui_s16((int32_t)index + 1);
        }
        rec->scroll = gui_s16((int32_t)rec->scroll + 1);
    }
}

// [DR-1.0.1 #82] D-10: marks are read only for an item at or above 0, so the -1 of an empty list
// (Q-3) reads no mark word. [DR-1.0.1 #275] item a 32-bit row (CP_275 D-15 (b)).
// Original: SJ gui_list_item_color (CODE_0F02:331E)
int16_t gui_list_item_color(GADGET *g, int32_t item)
{
    SJ_TRACE_FN();
    const GUI_LIST *rec = g->data;
    int16_t color = rec->color;
    if ((g->state & 1) == 0) {
        if (rec->current == item) {
            color = rec->color_current;
        }
    } else if (rec->current == item) {
        color = rec->color_current;
        if (item >= 0 && rec->marks[item] != 0) {
            color = rec->color_current_marked;
        }
    } else if (item >= 0 && rec->marks[item] != 0) {
        color = rec->color_marked;
    }
    return color;
}

// [DR-1.0.1 #82] D-11: AD-12 (h) as the original's loop with two tests added: the number also stops
// at the NUL and, after the pen moves, a NUL ends the string. The pen's start is the bitmap
// coordinates read at entry and text_move_to adds the margins again (kept quirk).
// Original: SJ text_draw_tabbed (CODE_0F02:33AD)
void text_draw_tabbed(const char *s)
{
    SJ_TRACE_FN();
    int16_t start_x = g_text_x;
    int16_t start_y = g_text_y;
    while (*s != '\0') {
        if (*s == '~') {
            char digits[TAB_DIGITS + 1];
            int n = 0;
            s++;
            while (*s != '~' && *s != '\0' && n < TAB_DIGITS) {
                digits[n++] = *s++;
            }
            digits[n] = '\0';
            text_move_to(gui_s16((int32_t)start_x + gui_s16((int32_t)atol(digits))), start_y);
            if (*s != '\0') {
                s++;
            }
            if (*s == '\0') {
                return;
            }
        }
        font_draw_char(*s);
        s++;
    }
}

// [DR-1.0.1 #82] D-10: an empty list colours its text with item -1 (Q-3, the caller's SI in the
// original); the font is set only on the non-empty path, as the asm; row_height 0 draws no rows
// (AD-12 (n)). Original: SJ gui_list_draw (CODE_0F02:3431)
void gui_list_draw(GADGET *g)
{
    SJ_TRACE_FN();
    mouse_cursor_erase();
    RECT r = {g->x, g->y, gui_s16((int32_t)g->x + g->w - 1), gui_s16((int32_t)g->y + g->h - 1)};
    gfx_set_color(g->color);
    gfx_fill_rect(&r);
    gui_draw_frame(g, g_gui_color_dark, g_gui_color_light, 1);
    const GUI_LIST *rec = g->data;
    if (rec->count == 0) {
        gfx_set_color(gui_list_item_color(g, -1));
        text_move_to(gui_s16((int32_t)g->x + 2), gui_s16((int32_t)g->y + 1));
        text_draw_tabbed(rec->items[0] == NULL ? "None" : rec->items[0]);
    } else {
        // [DR-1.0.1 #275] The rows at full width (CP_275 D-15 (c)); visible stays 16-bit.
        int32_t item = rec->top;
        int16_t visible = rec->row_height != 0 ? gui_s16((int32_t)g->h / rec->row_height) : 0;
        int32_t end = item + visible;
        font_set(text_font(rec->font));
        int16_t y = g->y;
        for (; item < end && item < rec->count; item++) {
            if (rec->current == item) {
                RECT bar = {gui_s16((int32_t)g->x + 1), y, gui_s16((int32_t)g->x + g->w - 2),
                            gui_s16((int32_t)y + rec->row_height - 2)};
                gfx_set_color(rec->bar_color);
                gfx_fill_rect(&bar);
            }
            gfx_set_color(gui_list_item_color(g, item));
            text_move_to(gui_s16((int32_t)g->x + 2), gui_s16((int32_t)y + 1));
            text_draw_tabbed(rec->items[item]);
            y = gui_s16((int32_t)y + rec->row_height);
        }
    }
    r.x1 = gui_s16((int32_t)g->x - 1);
    r.y1 = gui_s16((int32_t)g->y - 1);
    r.x2 = gui_s16((int32_t)g->x + g->w + 1);
    r.y2 = gui_s16((int32_t)g->y + g->h + 1);
    drawbuf_mark_dirty(&r);
    mouse_cursor_draw();
}

// [DR-1.0.1 #82] Original: SJ gui_draw_controls (CODE_0F02:3670)
void gui_draw_controls(GADGET *list)
{
    SJ_TRACE_FN();
    GADGET *head = list;
    for (; list != NULL; list = list->next) {
        switch ((uint16_t)(list->type - 1)) {
        case 0:
            gui_button_draw(list);
            break;
        case 1:
            gui_slider_draw(list);
            break;
        case 2:
            gui_input_draw(list);
            break;
        case 3:
            gui_list_draw(list);
            break;
        default:
            break;
        }
    }
    gui_start_anims(head);
}

// [DR-1.0.1 #82] Original: SJ gui_redraw_buttons (CODE_0520:011D)
void gui_redraw_buttons(GADGET *list)
{
    SJ_TRACE_FN();
    for (GADGET *g = list; g != NULL; g = g->next) {
        g->flags |= GUI_REDRAW;
    }
    gui_draw_controls(list);
}

// [DR-1.0.1 #82] The walk of enable and disable tests NULL, then the id (asm 24e93-24ea4).
static GADGET *gui_find_id(GADGET *list, int16_t id)
{
    while (list != NULL && list->id != id) {
        list = list->next;
    }
    return list;
}

// [DR-1.0.1 #82] Shared by enable and disable: the whole redraw and the present.
static void gui_button_redraw_shown(GADGET *g)
{
    g->flags |= GUI_REDRAW;
    mouse_cursor_erase();
    gui_button_draw(g);
    mouse_cursor_draw();
    drawbuf_present();
}

// [DR-1.0.1 #82] Original: SJ gui_button_enable (CODE_0F02:4E7D)
void gui_button_enable(GADGET *list, int16_t id)
{
    SJ_TRACE_FN();
    GADGET *g = gui_find_id(list, id);
    if (g != NULL) {
        g->state |= GUI_STATE_ENABLED;
        gui_button_redraw_shown(g);
    }
}

// [DR-1.0.1 #82] Original: SJ gui_button_disable (CODE_0F02:4ED9)
void gui_button_disable(GADGET *list, int16_t id)
{
    SJ_TRACE_FN();
    GADGET *g = gui_find_id(list, id);
    if (g != NULL) {
        g->state &= (uint16_t)~GUI_STATE_ENABLED;
        gui_button_redraw_shown(g);
    }
}

// [DR-1.0.1 #82] D-12: the new block's NULL is FATAL_PORT. No redraw, no '~' handling, as the
// original. Original: SJ gui_button_set_label (CODE_0F02:4F35)
void gui_button_set_label(GADGET *list, int16_t id, const char *label, int16_t hotkey)
{
    SJ_TRACE_FN();
    GADGET *g = gui_find_id(list, id);
    if (g == NULL) {
        return;
    }
    size_t len = strlen(label);
    GUI_BUTTON *rec = g->data;
    mem_free(rec->label, NULL);
    char *text = mem_alloc("Change GUI str", (uint32_t)len + 3);
    if (text == NULL) {
        proc_fatal(FATAL_PORT, 0, "gui_button_set_label");
    }
    memcpy(text, label, len + 1);
    rec->label = text;
    rec->hotkey = hotkey;
}

// [DR-1.0.1 #82] [DR-1.0.1 #83] [DR-1.0.1 #84] D-13 (CP_82): the program image: the bounds have
// no initializer, so zero; D-2 (CP_83): no active control and no default id; D-2 (CP_84): the two
// rectangles zero and the three pointers NULL (pointers only: mem_reset frees the blocks).
void gui_reset(void)
{
    g_gui_bounds_x1 = 0;
    g_gui_bounds_y1 = 0;
    g_gui_bounds_x2 = 0;
    g_gui_bounds_y2 = 0;
    g_gui_active = NULL;
    g_gui_default_id = -1;
    // [DR-1.0.1 #84]
    g_gui_status_rect = (RECT){0, 0, 0, 0};
    g_view_rect = (RECT){0, 0, 0, 0};
    g_gui_status_layer = NULL;
    g_screen_buttons = NULL;
    g_panel_last_button = NULL;
}

// [DR-1.0.1 #83] D-4: Borland's toupper (SJ CODE_0000:13EC): -1 stays -1; any other code becomes
// its low byte, less 20h when that byte is 61h-7Ah, the 26 codes SJ's _ctype marks lower case.
static int16_t gui_toupper(int16_t c)
{
    if (c == -1) {
        return -1;
    }
    uint16_t low = (uint16_t)((uint16_t)c & 0xFFu);
    return (int16_t)(low >= 0x61u && low <= 0x7Au ? low - 0x20u : low);
}

// [DR-1.0.1 #83] D-4: F1-F10 (-3Bh to -44h) are matched as they are (asm 24996-249a1).
static int16_t gui_key_case(int16_t code)
{
    return code < GUI_KEY_F10 || code > GUI_KEY_F1 ? gui_toupper(code) : code;
}

// [DR-1.0.1 #83] D-5, AD-12 (k): the record word at +8 by type; false, no key match, for a type
// outside 1-4 or a control without a record.
static bool gui_hotkey_word(const GADGET *g, int16_t *w)
{
    if (g->data == NULL) {
        return false;
    }
    switch ((uint16_t)(g->type - 1)) {
    case 0:
        *w = ((const GUI_BUTTON *)g->data)->hotkey;
        return true;
    case 1: {
        const uint8_t *b = ((const GUI_SLIDER *)g->data)->unknown_8;
        *w = gui_s16((int32_t)b[0] | (int32_t)b[1] << 8);
        return true;
    }
    case 2:
        *w = ((const GUI_INPUT *)g->data)->cursor_color[0];
        return true;
    case 3:
        *w = ((const GUI_LIST *)g->data)->bar_color;
        return true;
    default:
        return false;
    }
}

// [DR-1.0.1 #83] D-5, AD-12 (k): a group is a button's own, so only a type-1 control with a record
// is in one.
static bool gui_group(const GADGET *g, int16_t *group)
{
    if (g->type != 1 || g->data == NULL) {
        return false;
    }
    *group = ((const GUI_BUTTON *)g->data)->group;
    return true;
}

// [DR-1.0.1 #83] D-5: g is a member of group.
static bool gui_in_group(const GADGET *g, int16_t group)
{
    int16_t own = 0;
    return gui_group(g, &own) && own == group;
}

// [DR-1.0.1 #83] D-6: the control's rectangle plus the current buffer's pos holds (x, y), edges
// included; g_drawbuf_current is read unguarded, as the original (R-6).
static bool gui_holds(const GADGET *g, int16_t x, int16_t y)
{
    int16_t x0 = gui_s16((int32_t)g->x + g_drawbuf_current->pos.x);
    int16_t y0 = gui_s16((int32_t)g->y + g_drawbuf_current->pos.y);
    return x0 <= x && x <= gui_s16((int32_t)x0 + g->w) && y0 <= y &&
           y <= gui_s16((int32_t)y0 + g->h);
}

// [DR-1.0.1 #83] The redraw and present a handler makes of one button.
static void gui_button_redraw(GADGET *g)
{
    mouse_cursor_erase();
    gui_button_draw(g);
    mouse_cursor_draw();
    drawbuf_present();
}

// [DR-1.0.1 #83] The result of a fired button: its id and its group, sign-extended.
static void gui_button_result(GUI_RESULT *res, const GADGET *g)
{
    res->id = g->id;
    res->value = ((const GUI_BUTTON *)g->data)->group;
}

// [DR-1.0.1 #83] D-7: the release of a pressed button (g_gui_state bit 2), tested against the
// mouse's position, not the event's. On a fire, the walk from g over members without the selected
// bit, then the bit cleared on the member it stopped at unless that is the active (23844-23874).
static int16_t gui_button_release(GADGET *g, int16_t group, GUI_RESULT *res, uint8_t type)
{
    GADGET *active = g_gui_active;
    int16_t fired = 0;
    if (!gui_holds(active, g_mouse_x, g_mouse_y)) {
        g_gui_state = 0;
    } else if (type == GUI_EV_RELEASE) {
        fired = 1;
        g_gui_state = 0;
    }
    if (g_gui_state != 0) {
        return fired;
    }
    if (fired != 0) {
        GADGET *p = g;
        while (p != NULL && (p->state & BUTTON_SELECTED) == 0 && gui_in_group(p, group)) {
            p = p->next;
        }
        if (p != NULL && p != active && gui_in_group(p, group)) {
            p->state &= (uint16_t)~BUTTON_SELECTED;
        }
        active->state |= BUTTON_SELECTED;
        gui_button_result(res, active);
    }
    if ((active->state & BUTTON_SPRINGS) != 0) {
        active->state ^= GUI_STATE_DOWN;
    }
    gui_button_redraw(active);
    return fired;
}

// [DR-1.0.1 #83] D-7: a hotkey (Enter ignored) from g; a walk that ends at NULL is GD:RL-5's 0. A
// springing button flashes down and up; the group's earlier choice keeps its bit.
static int16_t gui_button_key(GADGET *g, GUI_RESULT *res, int16_t code)
{
    if (code == GUI_KEY_ENTER) {
        return 0;
    }
    code = gui_key_case(code);
    GADGET *p = g;
    int16_t w = 0;
    while (p != NULL && !(gui_hotkey_word(p, &w) && w == code)) {
        p = p->next;
    }
    if (p == NULL || (p->state & BUTTON_REPEAT) != 0) {
        return 0;
    }
    if (p->type != 1 || (p->state & GUI_STATE_ENABLED) == 0 || w != code) {
        return 0;
    }
    gui_button_result(res, p);
    p->state ^= GUI_STATE_DOWN;
    mouse_cursor_erase();
    gui_button_draw(p);
    p->state |= BUTTON_SELECTED;
    mouse_cursor_draw();
    drawbuf_present();
    if ((p->state & BUTTON_SPRINGS) != 0) {
        p->state ^= GUI_STATE_DOWN;
        gui_button_redraw(p);
    }
    return 1;
}

// [DR-1.0.1 #83] D-7: a left press on a member from g: an auto-repeat one fires at once (enabled
// or not, kept), an enabled one goes down until the release.
static int16_t gui_button_press(GADGET *g, int16_t group, GUI_RESULT *res, const INPUT_EVENT *ev)
{
    GADGET *p = g;
    bool found = false;
    while (p != NULL && !found && gui_in_group(p, group)) {
        if (gui_holds(p, ev->x, ev->y)) {
            found = true;
        } else {
            p = p->next;
        }
    }
    if (!found) {
        return 0;
    }
    if ((p->state & BUTTON_REPEAT) != 0) {
        g_gui_state |= GUI_REPEATING;
        g_gui_active = p;
        p->state |= GUI_STATE_DOWN;
        gui_button_redraw(p);
        gui_button_result(res, p);
        return 1;
    }
    if ((p->state & GUI_STATE_ENABLED) != 0) {
        g_gui_state |= GUI_PRESSED;
        g_gui_active = p;
        p->state ^= GUI_STATE_DOWN;
        gui_button_redraw(p);
    }
    return 0;
}

// [DR-1.0.1 #83] D-5, D-7: the asm's order (236f5-23963): res cleared, g's group (none: 0), then
// the release, the auto-repeat, the key and the press. Original: SJ gui_button_handle
// (CODE_0F02:36F5)
int16_t gui_button_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    uint8_t type = (uint8_t)ev->type;
    res->id = 0;
    res->value = 0;
    int16_t group = 0;
    if (!gui_group(g, &group)) {
        return 0;
    }
    if ((g_gui_state & GUI_PRESSED) != 0) {
        return gui_button_release(g, group, res, type);
    }
    if ((g_gui_state & GUI_REPEATING) != 0) {
        GADGET *active = g_gui_active;
        if (type != GUI_EV_RELEASE) {
            gui_button_result(res, active);
            return 1;
        }
        g_gui_state = 0;
        active->state &= (uint16_t)~GUI_STATE_DOWN;
        gui_button_redraw(active);
        return 0;
    }
    if (type == GUI_EV_KEY) {
        return gui_button_key(g, res, ev->code);
    }
    if (type == GUI_EV_PRESS) {
        return gui_button_press(g, group, res, ev);
    }
    return 0;
}

// [DR-1.0.1 #83] D-11: the coordinate along the track less the control's and pos's, less 1.
// Original: SJ gui_slider_hit (CODE_0F02:3C5F)
int16_t gui_slider_hit(GADGET *g, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    if (!gui_holds(g, ev->x, ev->y)) {
        return 0;
    }
    const GUI_SLIDER *rec = g->data;
    int16_t p = (g->flags & SLIDER_VERTICAL) == 0
                    ? gui_s16((int32_t)ev->x - g->x - g_drawbuf_current->pos.x - 1)
                    : gui_s16((int32_t)ev->y - g->y - g_drawbuf_current->pos.y - 1);
    if (rec->knob_start < p && p <= rec->knob_end) {
        return 2;
    }
    if (rec->knob_start < p) {
        return 3;
    }
    return 1;
}

// [DR-1.0.1 #83] D-3, D-11: the knob length as the uint16_t difference, halved as a signed word and
// tested for its low bit; the draw buffer's pos is not added (kept quirk).
// Original: SJ gui_slider_knob_to (CODE_0F02:3D59)
void gui_slider_knob_to(GADGET *g, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    GUI_SLIDER *rec = g->data;
    int16_t at = (g->flags & SLIDER_VERTICAL) == 0 ? gui_s16((int32_t)ev->x - g->x)
                                                   : gui_s16((int32_t)ev->y - g->y);
    uint16_t length = (uint16_t)(rec->knob_end - rec->knob_start);
    int16_t half = gui_sar1(gui_s16(length));
    rec->knob_start = gui_s16((int32_t)at - 1 - half);
    rec->knob_end = gui_s16((int32_t)at - 1 + half);
    if ((length & 1u) != 0) {
        rec->knob_end = gui_s16((int32_t)rec->knob_end + 1);
    }
    if (rec->knob_start < rec->min) {
        rec->knob_start = rec->min;
        rec->knob_end = gui_s16((int32_t)rec->min + length);
    }
    if (rec->max < rec->knob_end) {
        rec->knob_end = rec->max;
        rec->knob_start = gui_s16((int32_t)rec->knob_end - length);
    }
}

// [DR-1.0.1 #83] D-9: one loop of gui_click_classify. Each pass reads the BIOS ticks before and
// after input_get and keeps the low byte of a got event's type; it goes on while fewer than 4 ticks
// have passed since *start at the before-read and the kept type is not awaited, with a sleep to
// the next 10-ms tick between passes (AD-9; the original spun on 0040:006C). *start becomes the
// last pass's after-read, where the next loop's window starts.
static uint8_t gui_classify_loop(INPUT_EVENT *ev, uint32_t *start, uint8_t awaited)
{
    uint8_t kept = 0;
    for (;;) {
        uint32_t before = bios_ticks();
        int16_t got = input_get(ev);
        uint32_t after = bios_ticks();
        if (got != 0) {
            kept = (uint8_t)ev->type;
        }
        if ((uint32_t)(before - *start) >= 4u || kept == awaited) {
            *start = after;
            return kept;
        }
        tick_sleep_next_tick();
    }
}

// [DR-1.0.1 #83] D-9, AD-9: the start tick read at entry; a release, then a press, then a release,
// each within its window. ev is left as the last input_get wrote it.
// Original: SJ gui_click_classify (CODE_0F02:1B93)
int16_t gui_click_classify(INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    uint32_t start = bios_ticks();
    if (gui_classify_loop(ev, &start, GUI_EV_RELEASE) != GUI_EV_RELEASE) {
        return 1;
    }
    if (gui_classify_loop(ev, &start, GUI_EV_PRESS) != GUI_EV_PRESS) {
        return 2;
    }
    return gui_classify_loop(ev, &start, GUI_EV_RELEASE) == GUI_EV_RELEASE ? 3 : 2;
}

// [DR-1.0.1 #83] D-9: per 10-ms tick (game_poll, so no added sleep) the knob erased, moved to the
// mouse through a zeroed local event, drawn and presented, then the tick read and one event got,
// for 3 BIOS ticks from entry or until a left release. Original: SJ gui_slider_drag
// (CODE_0F02:3E43)
int16_t gui_slider_drag(GADGET *g, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    uint32_t start = bios_ticks();
    uint8_t kept = 0;
    for (;;) {
        mouse_cursor_erase();
        g->flags |= SLIDER_ERASE;
        gui_slider_draw(g);
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        INPUT_EVENT at;
        memset(&at, 0, sizeof at);
        at.x = g_mouse_x;
        at.y = g_mouse_y;
        gui_slider_knob_to(g, &at);
        gui_slider_draw(g);
        mouse_cursor_draw();
        drawbuf_present();
        uint32_t tick = bios_ticks();
        if (input_get(ev) != 0) {
            kept = (uint8_t)ev->type;
        }
        if ((uint32_t)(tick - start) >= 3u || kept == GUI_EV_RELEASE) {
            break;
        }
    }
    if (kept == GUI_EV_RELEASE) {
        g->state &= (uint16_t)~SLIDER_DRAGGING;
        g_gui_state = 0;
        g_gui_active = NULL;
        return 0;
    }
    g->state |= SLIDER_DRAGGING;
    return 6;
}

// [DR-1.0.1 #83] The redraw and present after a knob move.
static void gui_slider_redraw(GADGET *g)
{
    mouse_cursor_erase();
    gui_slider_draw(g);
    mouse_cursor_draw();
    drawbuf_present();
}

// [DR-1.0.1 #83] D-8: a press off the knob, classified as a click (moves by the knob's length,
// clamped to min or max) or a double click (to the mouse); the erase draw first, the length read
// after it. A click or double on the knob does nothing.
static void gui_slider_click(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev, int16_t hit,
                             int16_t click)
{
    GUI_SLIDER *rec = g->data;
    int16_t length = 0;
    if (hit != 2) {
        g->flags |= SLIDER_ERASE;
        gui_slider_draw(g);
        length = gui_s16((int32_t)rec->knob_end - rec->knob_start);
    }
    if ((hit == 1 || hit == 3) && click == 3) {
        res->value = 1;
        gui_slider_knob_to(g, ev);
        gui_slider_redraw(g);
    } else if (hit == 1 && click == 2) {
        res->value = 2;
        rec->knob_start = gui_s16((int32_t)rec->knob_start - length);
        rec->knob_end = gui_s16((int32_t)rec->knob_end - length);
        if (rec->knob_start < rec->min) {
            rec->knob_start = rec->min;
            rec->knob_end = gui_s16((int32_t)rec->min + length);
        }
        gui_slider_redraw(g);
    } else if (hit == 3 && click == 2) {
        res->value = 3;
        rec->knob_start = gui_s16((int32_t)rec->knob_start + length);
        rec->knob_end = gui_s16((int32_t)rec->knob_end + length);
        if (rec->max < rec->knob_end) {
            rec->knob_end = rec->max;
            rec->knob_start = gui_s16((int32_t)rec->max - length);
        }
        gui_slider_redraw(g);
    }
}

// [DR-1.0.1 #83] D-8 (23f3a-241f7): a held press on the knob drags, then sets g_gui_state bit 1
// and makes the slider active whatever the drag returned (241df-241ed: a release inside the drag
// leaves state 2 with the drag bit clear, kept). Original: SJ gui_slider_handle (CODE_0F02:3F3A)
int16_t gui_slider_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    res->id = g->id;
    res->value = 0;
    uint8_t type = (uint8_t)ev->type;
    if ((g->state & SLIDER_DRAGGING) != 0) {
        if (type == GUI_EV_RELEASE) {
            g->state &= (uint16_t)~SLIDER_DRAGGING;
            g_gui_state = 0;
            g_gui_active = NULL;
        } else {
            mouse_cursor_erase();
            res->value = 6;
            gui_slider_drag(g, ev);
            mouse_cursor_draw();
        }
        return 1;
    }
    int16_t hit = gui_slider_hit(g, ev);
    if (hit == 0 || (g->flags & SLIDER_BAR) != 0 || type != GUI_EV_PRESS) {
        return 1;
    }
    int16_t click = gui_click_classify(ev);
    if (click != 1) {
        gui_slider_click(g, res, ev, hit, click);
    } else if (hit == 2) {
        res->value = 6;
        gui_slider_drag(g, ev);
        g_gui_state |= GUI_REPEATING;
        g_gui_active = g;
    }
    return 1;
}

// [DR-1.0.1 #83] D-14: keys only. Original: SJ gui_input_handle (CODE_0F02:41FA)
int16_t gui_input_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    res->id = g->id;
    res->value = 0;
    if (ev->type != GUI_EV_KEY) {
        return 0;
    }
    if (ev->code == GUI_KEY_ENTER || ev->code == GUI_KEY_ESC) {
        g_gui_state = 0;
        g_gui_active = NULL;
        res->value = (uint16_t)ev->code;
        return 1;
    }
    mouse_cursor_erase();
    gui_input_edit(g, ev->code);
    mouse_cursor_draw();
    drawbuf_present();
    return 0;
}

// [DR-1.0.1 #83] D-11, AD-12 (o): row_height 0 gives -1 (the original divided by zero).
// [DR-1.0.1 #275] The row dy / row_height + top at full width (CP_275 D-15 (b), (c)).
// Original: SJ gui_list_row_at (CODE_0F02:428B)
int32_t gui_list_row_at(INPUT_EVENT *ev, GADGET *g)
{
    SJ_TRACE_FN();
    const GUI_LIST *rec = g->data;
    if (!gui_holds(g, ev->x, ev->y) || rec->row_height == 0) {
        return -1;
    }
    int16_t dy = gui_s16((int32_t)ev->y - g->y - g_drawbuf_current->pos.y);
    return (int32_t)dy / rec->row_height + rec->top;
}

// [DR-1.0.1 #83] D-10, AD-12 (o): the rows a page holds, h / row_height; 0 for a row_height of 0.
static int16_t gui_list_page(const GADGET *g, const GUI_LIST *rec)
{
    return rec->row_height != 0 ? gui_s16((int32_t)g->h / rec->row_height) : 0;
}

// [DR-1.0.1 #83] The redraw and present after a list moves.
static void gui_list_redraw(GADGET *g)
{
    mouse_cursor_erase();
    gui_list_draw(g);
    mouse_cursor_draw();
    drawbuf_present();
}

// [DR-1.0.1 #83] D-10: one item up, the window following; nothing at item 0.
// [DR-1.0.1 #275] The rows at full width (CP_275 D-15 (c)).
static void gui_list_up(GADGET *g, GUI_LIST *rec)
{
    if (rec->current == 0) {
        return;
    }
    rec->current--;
    if (rec->current < rec->top) {
        rec->top--;
    }
    gui_list_redraw(g);
}

// [DR-1.0.1 #83] D-10: one item down, the window following; nothing at the last item.
// [DR-1.0.1 #275] The rows at full width (CP_275 D-15 (c)).
static void gui_list_down(GADGET *g, GUI_LIST *rec)
{
    if (rec->current >= rec->count - 1) {
        return;
    }
    rec->current++;
    if (gui_list_page(g, rec) + rec->top - 1 < rec->current) {
        rec->top++;
    }
    gui_list_redraw(g);
}

// [DR-1.0.1 #83] D-10, AD-12 (o): the mark of item toggled (== 0); an item below 0 changes no word
// (the original toggled the word before marks). [DR-1.0.1 #275] item a 32-bit row.
static void gui_list_toggle(GUI_LIST *rec, int32_t item)
{
    if (item >= 0) {
        rec->marks[item] = (int16_t)(rec->marks[item] == 0);
    }
}

// [DR-1.0.1 #83] D-9, D-10: a held row scrolls every 2 BIOS ticks until a left release: per pass
// game_poll to the tick, the move when it can, timer_wait_bios_ticks(2), one event.
static void gui_list_hold(GADGET *g, GUI_LIST *rec, INPUT_EVENT *ev, bool down)
{
    uint8_t kept = 0;
    do {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (down) {
            gui_list_down(g, rec);
        } else {
            gui_list_up(g, rec);
        }
        timer_wait_bios_ticks(2);
        if (input_get(ev) != 0) {
            kept = (uint8_t)ev->type;
        }
    } while (kept != GUI_EV_RELEASE);
}

// [DR-1.0.1 #83] D-10: a left press, classified. A double click takes the row of the event classify
// left; a click reads the row twice from one event (as the original); a held press on the first or
// last visible row scrolls.
static int16_t gui_list_mouse(GADGET *g, GUI_LIST *rec, GUI_RESULT *res, INPUT_EVENT *ev)
{
    if ((uint8_t)ev->type != GUI_EV_PRESS) {
        return 0;
    }
    int16_t click = gui_click_classify(ev);
    // [DR-1.0.1 #275] The rows at full width; a plain list's chosen row into marks[0] as its low
    // word (CP_275 D-15 (c), (e)).
    if (click == 3) {
        int32_t row = gui_list_row_at(ev, g);
        // [DR-1.0.1 #189] D-13, GD PD-72 (TA-1.0.1.3 §4.9): a double click whose last event lies
        // off the list (row -1) is no click: 0 before anything is written, res {id, 0}, current,
        // the marks, g_gui_state and the picture as they were. The original made -1 current, stored
        // it through marks with value 1 (or toggled the word before marks), drew and returned 1.
        if (row == -1 || row >= rec->count) {
            return 0;
        }
        rec->current = row;
        if ((g->state & LIST_MARKABLE) == 0) {
            rec->marks[0] = gui_row_word(row);
            res->value = 1;
        } else {
            gui_list_toggle(rec, row);
        }
        gui_list_redraw(g);
        return 1;
    }
    int32_t row = gui_list_row_at(ev, g);
    if (row == -1) {
        return 0;
    }
    if (click == 2) {
        if (row != gui_list_row_at(ev, g) || row >= rec->count) {
            return 0;
        }
        rec->current = row;
        gui_list_redraw(g);
        return 0;
    }
    if (rec->top == row) {
        gui_list_hold(g, rec, ev, false);
    } else if (rec->top + gui_list_page(g, rec) - 1 == row) {
        gui_list_hold(g, rec, ev, true);
    }
    return 0;
}

// [DR-1.0.1 #83] D-10: End: the last item, the window at the end.
// [DR-1.0.1 #275] The rows at full width (CP_275 D-15 (c)).
static void gui_list_end(GADGET *g, GUI_LIST *rec)
{
    rec->current = rec->count - 1;
    int16_t page = gui_list_page(g, rec);
    rec->top = rec->current < page ? 0 : rec->current - page + 1;
    gui_list_redraw(g);
}

// [DR-1.0.1 #83] D-10: Home: the first item at the top.
static void gui_list_home(GADGET *g, GUI_LIST *rec)
{
    rec->top = 0;
    rec->current = 0;
    gui_list_redraw(g);
}

// [DR-1.0.1 #83] D-10: the keys by the asm (table 24928): PgDn falls into End when the page does
// not fit, PgUp into Home; Enter chooses; Space marks (a markable list) and moves down.
// [DR-1.0.1 #275] The rows at full width; a plain list's Enter stores current's low word (CP_275
// D-15 (c), (e)).
static int16_t gui_list_key(GADGET *g, GUI_LIST *rec, GUI_RESULT *res, int16_t code)
{
    int16_t page = gui_list_page(g, rec);
    switch (code) {
    case GUI_KEY_UP:
        gui_list_up(g, rec);
        return 0;
    case GUI_KEY_DOWN:
        gui_list_down(g, rec);
        return 0;
    case GUI_KEY_PGDN:
        if (page < rec->count - rec->current) {
            rec->top += page;
            rec->current += page;
            gui_list_redraw(g);
        } else {
            gui_list_end(g, rec);
        }
        return 0;
    case GUI_KEY_END:
        gui_list_end(g, rec);
        return 0;
    case GUI_KEY_PGUP:
        // [DR-1.0.1 #189] D-13, GD PD-73 (TA-1.0.1.3 §4.9): a page is taken only when it fits
        // above both top and current, else Home. The original tested top alone, so a top above
        // current (SF3's requester after a relist by the mouse) took current below 0.
        if (page <= rec->top && page <= rec->current) {
            rec->top -= page;
            rec->current -= page;
            gui_list_redraw(g);
        } else {
            gui_list_home(g, rec);
        }
        return 0;
    case GUI_KEY_HOME:
        gui_list_home(g, rec);
        return 0;
    case GUI_KEY_ENTER:
        res->value = 1;
        if ((g->state & LIST_MARKABLE) == 0) {
            g_gui_state = 0;
            rec->marks[0] = gui_row_word(rec->current);
        } else {
            rec->marks[0] = -1;
        }
        return 1;
    case GUI_KEY_SPACE: {
        int16_t result = 0;
        if ((g->state & LIST_MARKABLE) != 0) {
            result = 1;
            gui_list_toggle(rec, rec->current);
            gui_list_redraw(g);
        }
        gui_list_down(g, rec);
        return result;
    }
    default:
        return 0;
    }
}

// [DR-1.0.1 #83] D-10 (2432f-24925): an empty list takes Enter's value (whatever the type), clears
// g_gui_state and returns 0. Original: SJ gui_list_handle (CODE_0F02:432F)
int16_t gui_list_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    GUI_LIST *rec = g->data;
    res->id = g->id;
    res->value = 0;
    if (rec->count == 0) {
        if (ev->code == GUI_KEY_ENTER) {
            res->value = 1;
        }
        g_gui_state = 0;
        return 0;
    }
    if (ev->type != GUI_EV_KEY) {
        return gui_list_mouse(g, rec, res, ev);
    }
    return gui_list_key(g, rec, res, ev->code);
}

// [DR-1.0.1 #83] D-6 (2493a): id 0 by position, inside the bounds (without pos); Home, End, PgDn
// and PgUp by the default id; other keys by the hotkey walk (D-4, D-5), else by the default id. An
// input found takes the keyboard; a button found gives the first member of its group from the
// head, and one in no group gives NULL. Original: SJ gui_find_target (CODE_0F02:493A)
GADGET *gui_find_target(GADGET *list, int16_t default_id, INPUT_EVENT *ev)
{
    SJ_TRACE_FN();
    GADGET *g = NULL;
    if (default_id == 0) {
        if (g_gui_bounds_x1 <= ev->x && ev->x <= g_gui_bounds_x2 && g_gui_bounds_y1 <= ev->y &&
            ev->y <= g_gui_bounds_y2) {
            g = list;
            while (g != NULL && !gui_holds(g, ev->x, ev->y)) {
                g = g->next;
            }
        }
    } else {
        int16_t code = ev->code;
        if (code == GUI_KEY_HOME || code == GUI_KEY_END || code == GUI_KEY_PGDN ||
            code == GUI_KEY_PGUP) {
            g = gui_find_id(list, default_id);
        } else {
            code = gui_key_case(code);
            g = list;
            int16_t w = 0;
            while (g != NULL && !(gui_hotkey_word(g, &w) && w == code)) {
                g = g->next;
            }
            if (g == NULL) {
                g = gui_find_id(list, default_id);
            }
        }
    }
    if (g != NULL && g->type == 3) {
        g_gui_state = GUI_HAS_KEYBOARD;
        g_gui_active = g;
        g->flags |= GUI_REDRAW;
        gui_input_draw(g);
    }
    if (g != NULL && g->type == 1) {
        int16_t group = 0;
        g = gui_group(g, &group) ? list : NULL;
        while (g != NULL && !gui_in_group(g, group)) {
            g = g->next;
        }
    }
    return g;
}

// [DR-1.0.1 #83] D-6 (24d3c): a reset when default_id is -1 or res is NULL (ev unread); else the
// default id latched, the target the active control while g_gui_state is set, and a handler only
// for types 1-4. Original: SJ gui_dispatch (CODE_0F02:4D3C)
int16_t gui_dispatch(GADGET *list, GUI_RESULT *res, INPUT_EVENT *ev, int16_t default_id)
{
    SJ_TRACE_FN();
    if (default_id == -1 || res == NULL) {
        g_gui_state = 0;
        g_gui_active = NULL;
        gui_list_bounds(list);
        g_gui_default_id = -1;
        return 0;
    }
    if (g_gui_default_id == -1) {
        g_gui_default_id = default_id;
    }
    GADGET *target = g_gui_active;
    if (g_gui_state == 0) {
        target = gui_find_target(list, ev->type == GUI_EV_PRESS ? 0 : g_gui_default_id, ev);
    }
    if (target == NULL) {
        return 0;
    }
    switch ((uint16_t)(target->type - 1)) {
    case 0:
        return gui_button_handle(target, res, ev);
    case 1:
        return gui_slider_handle(target, res, ev);
    case 2:
        return gui_input_handle(target, res, ev);
    case 3:
        return gui_list_handle(target, res, ev);
    default:
        return 0;
    }
}

// [DR-1.0.1 #83] D-3, D-12, AD-12 (o): exactly the original's writes per path; the coarse path
// leaves multiply as the caller holds it (2022a-2024b; Q-4); a division by zero is FATAL_PORT.
// [DR-1.0.1 #275] count in 32 bits, its quotients at full width, each stored as the original's
// byte (CP_275 D-15 (b), (f)). Original: SJ gui_slider_scale_init (CODE_0F02:0161)
void gui_slider_scale_init(GUI_SCALE *scale, int32_t count, GUI_SLIDER *slider)
{
    SJ_TRACE_FN();
    slider->knob_start = 0;
    if (count == 0) {
        scale->multiply = 1;
        scale->coarse = 0;
        scale->factor = 1;
        slider->knob_end = gui_s16((int32_t)slider->max - 1);
        return;
    }
    if (count <= slider->max / 10) {
        scale->multiply = 1;
        scale->coarse = 0;
        scale->factor = (uint8_t)((int32_t)slider->max / count);
        slider->knob_end = scale->factor;
        return;
    }
    slider->knob_end = 10;
    if (count <= slider->max) {
        scale->factor = (uint8_t)((int32_t)slider->max / count);
        scale->multiply = 1;
        scale->coarse = 0;
        return;
    }
    if (slider->max == 0) {
        proc_fatal(FATAL_PORT, 0, "gui_slider_scale_init");
    }
    scale->factor = (uint8_t)(count / slider->max);
    if (scale->factor == 0) {
        scale->factor = 1;
    }
    if (scale->page < scale->factor) {
        if (scale->page == 0) {
            proc_fatal(FATAL_PORT, 0, "gui_slider_scale_init");
        }
        scale->coarse = 1;
        scale->factor = (uint8_t)((int32_t)scale->factor / scale->page);
        return;
    }
    scale->multiply = 0;
    scale->coarse = 0;
}

// [DR-1.0.1 #83] D-3, D-12, AD-12 (o): the product or quotient, the upper clamp only, the erase
// draw, the knob moved, the draw; current / 0 is FATAL_PORT. [DR-1.0.1 #275] CP_275 D-15 (d): the
// position in 64 bits (a 32-bit row times a byte cannot wrap), clamped at full width, the knob
// stored as its low words (the position itself whenever clamped or within 16 bits).
// Original: SJ gui_slider_sync (CODE_0F02:0289)
void gui_slider_sync(GUI_SCALE *scale, GADGET *slider, GADGET *list)
{
    SJ_TRACE_FN();
    GUI_SLIDER *rec = slider->data;
    const GUI_LIST *items = list->data;
    int16_t length = gui_s16((int32_t)rec->knob_end - rec->knob_start);
    int64_t at;
    if (scale->multiply == 0) {
        if (scale->factor == 0) {
            proc_fatal(FATAL_PORT, 0, "gui_slider_sync");
        }
        at = (int64_t)items->current / scale->factor;
    } else {
        at = (int64_t)items->current * scale->factor;
    }
    if (rec->max < at + length) {
        at = (int64_t)rec->max - length;
    }
    slider->flags |= SLIDER_ERASE;
    gui_slider_draw(slider);
    rec->knob_start = gui_s16((int32_t)((uint64_t)at & 0xFFFFu));
    rec->knob_end = gui_s16((int32_t)((uint64_t)(at + length) & 0xFFFFu));
    gui_slider_draw(slider);
}

// [DR-1.0.1 #83] D-12: n key events of one code to the list's handler, a present after each.
// [DR-1.0.1 #275] n a 32-bit count of rows (CP_275 D-15 (c)).
static void gui_scroll_send(GADGET *list, int16_t code, int32_t n)
{
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    ev.type = GUI_EV_KEY;
    ev.code = code;
    GUI_RESULT res;
    for (int32_t i = 0; i < n; i++) {
        gui_list_handle(list, &res, &ev);
        drawbuf_present();
    }
}

// [DR-1.0.1 #83] D-3, D-12, AD-12 (o): the knob at the track's start sends Home, at its end End;
// else the knob's start, end or middle by the half of the track it lies in maps to an item, and
// the difference from current goes as PgDn/PgUp per page or Down/Up per item. A division by a
// factor or page of 0 is FATAL_PORT. [DR-1.0.1 #275] The item, the difference, its size and the
// pages at full width; the knob's positions stay 16-bit (CP_275 D-15 (c)).
// Original: SJ gui_slider_scroll_list (CODE_0F02:033E)
void gui_slider_scroll_list(GUI_SCALE *scale, GUI_SLIDER *slider, GADGET *list)
{
    SJ_TRACE_FN();
    if (slider->knob_start <= slider->min) {
        gui_scroll_send(list, GUI_KEY_HOME, 1);
        return;
    }
    if (slider->max <= slider->knob_end) {
        gui_scroll_send(list, GUI_KEY_END, 1);
        return;
    }
    int16_t middle = gui_sar1(gui_s16((int32_t)slider->min + slider->max));
    int16_t at;
    if (slider->knob_end < middle) {
        at = slider->knob_start;
    } else if (middle < slider->knob_start) {
        at = slider->knob_end;
    } else {
        at = gui_sar1(gui_s16((int32_t)slider->knob_start + slider->knob_end));
    }
    int32_t item;
    if (scale->multiply == 0) {
        item = (int32_t)scale->factor * at;
    } else {
        if (scale->factor == 0) {
            proc_fatal(FATAL_PORT, 0, "gui_slider_scroll_list");
        }
        item = (int32_t)at / scale->factor;
    }
    int32_t diff = item - ((const GUI_LIST *)list->data)->current;
    int32_t size = diff < 0 ? -diff : diff;
    if (scale->page < size) {
        if (scale->page == 0) {
            proc_fatal(FATAL_PORT, 0, "gui_slider_scroll_list");
        }
        int32_t pages = diff / scale->page;
        if (pages > 0) {
            gui_scroll_send(list, GUI_KEY_PGDN, pages);
        } else {
            gui_scroll_send(list, GUI_KEY_PGUP, -pages);
        }
        return;
    }
    if (diff > 0) {
        gui_scroll_send(list, GUI_KEY_DOWN, diff);
    } else {
        gui_scroll_send(list, GUI_KEY_UP, -diff);
    }
}

// [DR-1.0.1 #84] --------------------------------------------------------- dialogs and screens

// [DR-1.0.1 #84] The dialogs' constants (SJ_decomp src/common/gui.c 494-1338, gui_text.c 121-344,
// game_util.c 214-274): the controls' ids and group, the buttons' size, the boxes' heights, the
// input's record, the stack buffers (AD-12 (p)), the right release's type and the error codes.
enum {
    BOX_ID_FIRST = 0x14,
    BOX_ID_SECOND = 0x15,
    BOX_ID_THIRD = 0x16,
    BOX_GROUP = 0x3EB,
    BOX_BUTTON_W = 30,
    BOX_BUTTON_H = 15,
    BOX_PANEL_FLAGS = 0x40,
    BOX_NO_SELECT = 0xFFF7,
    BOX_HEIGHT = 45,
    BOX_STATUS_HEIGHT = 20,
    BOX_RIGHT_RELEASE = 4,
    INPUT_BOX_W = 134,
    INPUT_BOX_H = 11,
    INPUT_BOX_WORK = 90,
    PAGE_BUFFER = 200,
    PAGER_LINE = 201,
    PAGER_WIDTH = 292,
    PAGER_LINES = 6,
    PAGER_COLOR = 0x0F,
    PAGER_BOX_COLOR = 0x20,
    BACKUP_MAX = 12,
    SPLIT_BACK_MAX = 18,
    PALETTE_BYTES = 0x300,
    BRIEFING_NO_FILE = 0x139,
    PANEL_NO_MSH = 0xEE
};

// [DR-1.0.1 #84] D-3: the panel of a box r, a zeroed stack GADGET 2 inside it with flags 40h, whose
// label gui_draw_panel never draws.
static void gui_box_panel(const RECT *r)
{
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = gui_s16((int32_t)r->x1 + 2);
    panel.y = gui_s16((int32_t)r->y1 + 2);
    panel.w = gui_s16((int32_t)r->x2 - r->x1 - 4);
    panel.h = gui_s16((int32_t)r->y2 - r->y1 - 4);
    panel.flags = BOX_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
}

// [DR-1.0.1 #84] D-3: a box's text button, 30 x 15 in group 3EBh; flags bit 3 cleared as the
// original does, though gui_button_create never sets it.
static GADGET *gui_box_button(int16_t id, int16_t x, int16_t y, int16_t hotkey, const char *label)
{
    GADGET *g = gui_button_create(id, BOX_GROUP, x, y, BOX_BUTTON_W, BOX_BUTTON_H, hotkey, label);
    g->flags &= BOX_NO_SELECT;
    return g;
}

// [DR-1.0.1 #84] D-3: the original's two passes of a box's text: g_gui_color_dark at (x, y), then
// color one pixel up and left (not text_draw_shadowed, a traced function it does not call here).
static void gui_box_text(int16_t x, int16_t y, int16_t color, const char *text)
{
    gfx_set_color(g_gui_color_dark);
    text_move_to(x, y);
    text_draw(text);
    gfx_set_color(color);
    text_move_to(gui_s16((int32_t)x - 1), gui_s16((int32_t)y - 1));
    text_draw(text);
}

// [DR-1.0.1 #84] D-3, D-4: a game_poll loop's read: polls to a tick, erases the cursor, gets one
// event.
static int16_t gui_box_poll(INPUT_EVENT *ev)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
    mouse_cursor_erase();
    return input_get(ev);
}

// [DR-1.0.1 #84] D-3: the end of a pass.
static void gui_box_frame(void)
{
    mouse_cursor_draw();
    drawbuf_present();
}

// [DR-1.0.1 #84] D-3: a closed box's buttons freed and its pixels restored and shown.
static void gui_box_close(GADGET *buttons, GFX_LAYER *layer, const RECT *r)
{
    mouse_hide();
    gui_controls_free(buttons);
    gfx_layer_restore(layer);
    gfx_layer_free(layer);
    drawbuf_mark_dirty(r);
    mouse_show();
    drawbuf_present();
}

// [DR-1.0.1 #84] D-5: the message box's (and the pause box's) box drawn: 45 px high, 65 wide for a
// text under 56 px, else the text's width + 20, centred and moved by (dx, dy); its pixels saved
// into *layer, ^OK made, the text drawn, presented, the dispatcher reset with the button.
static GADGET *gui_box_open(const char *text, int16_t color, int16_t dx, int16_t dy, RECT *r,
                            GFX_LAYER **layer)
{
    mouse_hide();
    int16_t w = text_width(text);
    int16_t width = w < 0x38 ? 0x41 : gui_s16((int32_t)w + 0x14);
    int16_t half = gui_sar1(width);
    r->x1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_x) - half + dx);
    r->y1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) - 0x16 + dy);
    r->x2 = gui_s16((int32_t)r->x1 + width);
    r->y2 = gui_s16((int32_t)r->y1 + BOX_HEIGHT);
    *layer = gfx_layer_save(r->x1, r->y1, r->x2, r->y2, NULL);
    gui_box_panel(r);
    GADGET *buttons = gui_box_button(BOX_ID_FIRST, gui_s16((int32_t)r->x1 + half - 0x0F),
                                     gui_s16((int32_t)r->y1 + 0x17), 'O', "^OK");
    gui_box_text(gui_s16((int32_t)r->x1 + half - gui_sar1(w)), gui_s16((int32_t)r->y1 + 10), color,
                 text);
    gui_draw_controls(buttons);
    drawbuf_mark_dirty(r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(buttons, NULL, NULL, -1);
    return buttons;
}

// [DR-1.0.1 #84] D-4, D-5: gui_message_box's and message_box's loop: per pass one event; ESC,
// Enter or a right release closes at once, a fired button after the pass; anim runs each pass.
static void gui_box_modal(const char *text, int16_t color, int16_t dx, int16_t dy, MDA_ANIM *anim)
{
    RECT r;
    GFX_LAYER *layer = NULL;
    GADGET *buttons = gui_box_open(text, color, dx, dy, &r, &layer);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    while (done == 0) {
        int16_t got = gui_box_poll(&ev);
        int16_t code = got != 0 ? ev.code : 0;
        if (got != 0 &&
            (ev.code == GUI_KEY_ESC || ev.code == GUI_KEY_ENTER || ev.type == BOX_RIGHT_RELEASE)) {
            break;
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
                done = 1;
            }
        }
        if (anim != NULL) {
            mda_update(anim);
        }
        gui_box_frame();
    }
    gui_box_close(buttons, layer, &r);
}

// [DR-1.0.1 #84] D-5, AD-10: the box, then EV_MESSAGE_BOX with the caller's text (TA-1.0.1.3
// §4.5). Original: SJ gui_message_box (CODE_0F02:076C)
void gui_message_box(const char *text, int16_t color, int16_t dx, int16_t dy)
{
    SJ_TRACE_FN();
    gui_box_modal(text, color, dx, dy, NULL);
    DomainEvent ev = {EV_MESSAGE_BOX, text};
    events_emit(&ev);
}

// [DR-1.0.1 #84] D-5: gui_message_box's box with anim, no event (AD-10). Original: SJ message_box
// (CODE_0520:0161)
void message_box(const char *text, int16_t color, int16_t dx, int16_t dy, MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    gui_box_modal(text, color, dx, dy, anim);
}

// [DR-1.0.1 #84] D-7, AD-12 (p): a space at index i of text; an index below 0 is no space.
static bool gui_page_space(const char *text, int32_t i) { return i >= 0 && text[i] == ' '; }

// [DR-1.0.1 #84] D-7 (209da-20e53): the two lines of a text wider than the box less 12, split at a
// space near its middle. k is the first length whose prefix reaches w / 2 - 8; f the distance
// forward to a space or the end, b back to a space, at most 18 (the original's 19th read never
// changes it); the nearer wins, the backward one only when strictly nearer. AD-12 (p): no byte
// before the text is read, a backward split before it takes the forward one, and a split at the
// end leaves the second line empty there.
static void gui_page_two_lines(char *text, int16_t w, int16_t cx, int16_t y, int16_t color)
{
    // The search stops at the terminator, whose prefix is the whole text (w >= t), so no byte past
    // it is read (an empty text: k 0).
    int16_t t = gui_s16((int32_t)w / 2 - 8);
    int32_t k = 0;
    while (text[k] != '\0') {
        k++;
        char c = text[k];
        text[k] = '\0';
        int16_t wk = text_width(text);
        text[k] = c;
        if (wk >= t) {
            break;
        }
    }
    int32_t f = 0;
    while (text[k + f] != ' ' && text[k + f] != '\0') {
        f++;
    }
    int32_t b = 0;
    while (!gui_page_space(text, k - b) && b < SPLIT_BACK_MAX) {
        b++;
    }
    int32_t split = b < f ? k - b : k + f;
    if (split < 0) {
        split = k + f;
    }
    char *second = text + split;
    if (*second != '\0') {
        *second = '\0';
        second++;
    }
    int16_t w1 = text_width(text);
    int16_t w2 = text_width(second);
    if (w1 < w2) {
        w1 = w2;
    }
    int16_t x = gui_s16((int32_t)cx - gui_sar1(w1));
    gui_box_text(x, gui_s16((int32_t)y + 4), color, text);
    gui_box_text(x, gui_s16((int32_t)y + 13), color, second);
}

// [DR-1.0.1 #84] D-4, D-7: the page drawn in r (already saved): ^OK, or ^QUIT and ^MORE; ESC or a
// right release returns 0; Enter or a fired button returns 0 with more 0, else 1 for Enter
// (GD:PD-41: the original returned the stale res.id - 14h, 20e0f-20e25) and res.id - 14h for a
// button. The buttons are freed, the box stays drawn. Original: SJ gui_message_page
// (CODE_0F02:09DA)
int16_t gui_message_page(char *text, int16_t color, int16_t more, const RECT *r)
{
    SJ_TRACE_FN();
    mouse_hide();
    int16_t bw = gui_s16((int32_t)r->x2 - r->x1 + 1);
    gui_box_panel(r);
    int16_t cx = gui_s16((int32_t)r->x1 + gui_sar1(bw));
    int16_t by = gui_s16((int32_t)r->y1 + 0x1A);
    GADGET *buttons;
    if (more == 0) {
        buttons = gui_box_button(BOX_ID_FIRST, gui_s16((int32_t)cx - 0x0F), by, 'O', "^OK");
    } else {
        buttons = gui_box_button(BOX_ID_FIRST, gui_s16((int32_t)cx - 0x20), by, 'Q', "^QUIT");
        buttons->next = gui_box_button(BOX_ID_SECOND, gui_s16((int32_t)cx + 2), by, 'M', "^MORE");
    }
    int16_t w = text_width(text);
    if (gui_s16((int32_t)bw - 12) < w) {
        gui_page_two_lines(text, w, cx, r->y1, color);
    } else {
        gui_box_text(gui_s16((int32_t)cx - gui_sar1(w)), gui_s16((int32_t)r->y1 + 0x0B), color,
                     text);
    }
    gui_draw_controls(buttons);
    drawbuf_mark_dirty(r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(buttons, NULL, NULL, -1);
    input_flush();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t result = 0;
    int16_t done = 0;
    while (done == 0) {
        int16_t got = gui_box_poll(&ev);
        int16_t code = got != 0 ? ev.code : 0;
        if (got != 0 && (ev.code == GUI_KEY_ESC || ev.type == BOX_RIGHT_RELEASE)) {
            result = 0;
            break;
        }
        if ((code != 0 || g_gui_state != 0) &&
            (code == GUI_KEY_ENTER || gui_dispatch(buttons, &res, &ev, buttons->id) != 0)) {
            done = 1;
            if (more == 0) {
                result = 0;
            } else if (code == GUI_KEY_ENTER) {
                result = 1;
            } else {
                result = gui_s16((int32_t)res.id - BOX_ID_FIRST);
            }
        }
        gui_box_frame();
    }
    gui_controls_free(buttons);
    return result;
}

// [DR-1.0.1 #84] D-6, AD-12 (p): a back-up of at most 12 bytes to a space from n (the terminator's
// place), the source moving back in step, stopping at the buffer's first byte; returns the new n,
// where the caller writes the NUL. The original's following test for a space reads that NUL, so
// the next part starts with the space (20f93-20fa3).
static size_t gui_back_up(const char *buf, size_t n, const char **src)
{
    int16_t i = 0;
    while (buf[n] != ' ' && i < BACKUP_MAX && n > 0) {
        n--;
        (*src)--;
        i++;
    }
    return n;
}

// [DR-1.0.1 #84] D-6 (20e54-2101c): the box 45 px high, the text's width + 12 up to 287 px, else
// half of it + 24 and at most 300, centred and moved by (dx, dy), its pixels saved; pages of as
// many characters as stay under the limit (the box, or two lines' worth when the text is wider than
// the box less 12), backed up to a space; MORE while text remains. Then the pixels restored and the
// dispatcher reset. Original: SJ gui_message_paged (CODE_0F02:0E54)
void gui_message_paged(const char *text, int16_t color, int16_t dx, int16_t dy)
{
    SJ_TRACE_FN();
    int16_t w = text_width(text);
    int16_t box;
    if (w < 0x3D) {
        box = gui_s16((int32_t)w + 0x0C);
    } else if (w < 0x120) {
        box = gui_s16((int32_t)w + 0x0C);
    } else {
        box = gui_s16((int32_t)w / 2 + 0x18);
        if (300 < box) {
            box = 300;
        }
    }
    mouse_hide();
    RECT r;
    r.x1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_x) - gui_sar1(box) + dx);
    r.y1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) - gui_sar1(BOX_HEIGHT) + dy);
    r.x2 = gui_s16((int32_t)r.x1 + box);
    r.y2 = gui_s16((int32_t)r.y1 + BOX_HEIGHT);
    GFX_LAYER *layer = gfx_layer_save(r.x1, r.y1, r.x2, r.y2, NULL);
    mouse_show();
    int16_t limit = box;
    if (gui_s16((int32_t)box - 0x0C) < w) {
        limit = gui_s16(((int32_t)box - 0x18) * 2 + 2);
    }
    char page[PAGE_BUFFER];
    const char *src = text;
    int16_t more;
    do {
        size_t n = 0;
        page[0] = '\0';
        while (text_width(page) < limit && *src != '\0' && n < PAGE_BUFFER - 1) {
            page[n] = *src;
            src++;
            n++;
            page[n] = '\0';
        }
        if (*src != '\0') {
            n = gui_back_up(page, n, &src);
            page[n] = '\0';
        }
        uint8_t next = (uint8_t)*src;
        more = next < 0x80 ? (int16_t)next : (int16_t)((int32_t)next - 0x100);
        more = gui_message_page(page, color, more, &r);
    } while (more != 0);
    mouse_hide();
    gfx_layer_restore(layer);
    gfx_layer_free(layer);
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    gui_dispatch(NULL, NULL, NULL, -1);
    mouse_show();
}

// [DR-1.0.1 #84] D-8, AD-9: the clock suspended, D-5's box; each pass sleeps to the next tick, then
// kbd_poll (no game_poll: no nested pause, no hotkey handler); ESC or a right release closes, Enter
// does not. Then the dispatcher reset, whose bounds (0, 0)-(500, 500) overwrite the original's
// whole-screen ones (dead stores, not ported: S0). Original: SJ gui_pause_box (CODE_0F02:101F)
void gui_pause_box(char *text, int16_t color, int16_t dx, int16_t dy)
{
    SJ_TRACE_FN();
    g_timer_suspended = 1;
    RECT r;
    GFX_LAYER *layer = NULL;
    GADGET *buttons = gui_box_open(text, color, dx, dy, &r, &layer);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t done = 0;
    while (done == 0) {
        tick_sleep_next_tick();
        kbd_poll();
        mouse_cursor_erase();
        int16_t got = input_get(&ev);
        int16_t code = got != 0 ? ev.code : 0;
        if (got != 0 && (ev.code == GUI_KEY_ESC || ev.type == BOX_RIGHT_RELEASE)) {
            break;
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
                done = 1;
            }
        }
        gui_box_frame();
    }
    gui_box_close(buttons, layer, &r);
    gui_dispatch(NULL, NULL, NULL, -1);
    g_timer_suspended = 0;
}

// [DR-1.0.1 #84] D-9: 45 px high, 110 wide for a text under 91 px, else its width + 20, centred;
// ^NO (14h) and ^OK (15h); ESC returns 0 and Enter 1 at once, a fired button res.id - 14h after
// the pass; a right release does not close it. Original: SJ gui_confirm_box (CODE_0F02:12B6)
int16_t gui_confirm_box(const char *text, int16_t color)
{
    SJ_TRACE_FN();
    mouse_hide();
    int16_t w = text_width(text);
    int16_t width = w < 0x5B ? 0x6E : gui_s16((int32_t)w + 0x14);
    int16_t half = gui_sar1(width);
    RECT r;
    r.x1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_x) - half);
    r.y1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) - 0x16);
    r.x2 = gui_s16((int32_t)r.x1 + width);
    r.y2 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) + 0x17);
    GFX_LAYER *layer = gfx_layer_save(r.x1, r.y1, r.x2, r.y2, NULL);
    gui_box_panel(&r);
    int16_t by = gui_s16((int32_t)r.y1 + 0x17);
    GADGET *buttons =
        gui_box_button(BOX_ID_FIRST, gui_s16((int32_t)r.x1 + half - 0x20), by, 'N', "^NO");
    buttons->next =
        gui_box_button(BOX_ID_SECOND, gui_s16((int32_t)r.x1 + half + 2), by, 'O', "^OK");
    gui_box_text(gui_s16((int32_t)r.x1 + half - gui_sar1(w)), gui_s16((int32_t)r.y1 + 10), color,
                 text);
    gui_draw_controls(buttons);
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(buttons, NULL, NULL, -1);
    input_flush();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t result = 0;
    int16_t done = 0;
    while (done == 0) {
        int16_t got = gui_box_poll(&ev);
        int16_t code = 0;
        if (got != 0) {
            if (ev.code == GUI_KEY_ESC) {
                result = 0;
                break;
            }
            code = ev.code;
            if (ev.code == GUI_KEY_ENTER) {
                result = 1;
                break;
            }
        }
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
                done = 1;
                result = gui_s16((int32_t)res.id - BOX_ID_FIRST);
            }
        }
        gui_box_frame();
    }
    gui_box_close(buttons, layer, &r);
    input_flush();
    return result;
}

// [DR-1.0.1 #84] D-10, AD-12 (p): the edited text back into the caller's buffer.
static void gui_input_box_copy(char *buf, const char *work) { memcpy(buf, work, strlen(work) + 1); }

// [DR-1.0.1 #84] D-10, U§4.13, GD:RL-5: the prompt (its width + 10, at least 150 px), the input
// (14h) over a 90-byte copy of buf (at most 89 characters, maxlen at most 89: AD-12 (p)), ^OK (16h)
// and ^CANCEL (15h). ESC while the input does not hold the keyboard returns esc_result with nothing
// copied; Enter then copies and returns 1. A dispatch only for a nonzero code: the input's end of
// edit redraws the chain and resets the dispatcher, CANCEL returns 0, OK copies and returns 1.
// Original: SJ gui_input_box (CODE_0F02:1575)
int16_t gui_input_box(char *buf, int16_t color, const char *prompt, int16_t maxlen,
                      int16_t esc_result)
{
    SJ_TRACE_FN();
    mouse_hide();
    char work[INPUT_BOX_WORK];
    size_t n = 0;
    while (n < INPUT_BOX_WORK - 1 && buf[n] != '\0') {
        work[n] = buf[n];
        n++;
    }
    work[n] = '\0';
    int16_t w = gui_s16((int32_t)text_width(prompt) + 10);
    if (w < 0x96) {
        w = 0x96;
    }
    int16_t half = gui_sar1(w);
    RECT r;
    r.x1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_x) - half);
    r.y1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) - 0x2D);
    r.x2 = gui_s16((int32_t)r.x1 + w);
    r.y2 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) + 6);
    GFX_LAYER *layer = gfx_layer_save(r.x1, r.y1, r.x2, r.y2, NULL);
    gui_box_panel(&r);
    GADGET input;
    memset(&input, 0, sizeof input);
    GUI_INPUT rec;
    memset(&rec, 0, sizeof rec);
    input.id = BOX_ID_FIRST;
    input.type = 3;
    input.x = gui_s16((int32_t)r.x1 + 8);
    input.y = gui_s16((int32_t)r.y1 + 0x0F);
    input.flags |= GUI_REDRAW;
    input.w = INPUT_BOX_W;
    input.h = INPUT_BOX_H;
    input.color = g_gui_color_face;
    rec.maxlen = maxlen > INPUT_BOX_WORK - 1 ? INPUT_BOX_WORK - 1 : maxlen;
    rec.color = 1;
    rec.cursor_color[0] = 2;
    rec.cursor_color[1] = 4;
    rec.unknown_c = 1;
    rec.buf = work;
    input.data = &rec;
    int16_t by = gui_s16((int32_t)r.y1 + 0x1D);
    GADGET *buttons =
        gui_box_button(BOX_ID_THIRD, gui_s16((int32_t)r.x1 + half + 4), by, 'O', "^OK");
    buttons->next =
        gui_box_button(BOX_ID_SECOND, gui_s16((int32_t)r.x1 + half - 0x22), by, 'C', "^CANCEL");
    input.next = buttons;
    gui_box_text(gui_s16((int32_t)r.x1 + 7), gui_s16((int32_t)r.y1 + 5), color, prompt);
    gui_draw_controls(&input);
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    mouse_show();
    gui_dispatch(&input, NULL, NULL, -1);
    input_flush();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t result = 0;
    int16_t done = 0;
    while (done == 0) {
        int16_t got = gui_box_poll(&ev);
        int16_t code = 0;
        if (got != 0) {
            if (ev.code == GUI_KEY_ESC && (g_gui_state & GUI_HAS_KEYBOARD) == 0) {
                result = esc_result;
                break;
            }
            code = ev.code;
            if (ev.code == GUI_KEY_ENTER && (g_gui_state & GUI_HAS_KEYBOARD) == 0) {
                result = 1;
                gui_input_box_copy(buf, work);
                break;
            }
        }
        if (code != 0 && gui_dispatch(&input, &res, &ev, input.id) != 0) {
            if (res.id == BOX_ID_FIRST) {
                input.flags |= GUI_REDRAW;
                gui_draw_controls(&input);
                gui_dispatch(&input, NULL, NULL, -1);
            } else if (res.id == BOX_ID_SECOND) {
                done = 1;
                result = 0;
            } else if (res.id == BOX_ID_THIRD) {
                result = 1;
                done = 1;
                gui_input_box_copy(buf, work);
            }
        }
        gui_box_frame();
    }
    gui_box_close(buttons, layer, &r);
    input_flush();
    return result;
}

// [DR-1.0.1 #220] AD-12: no printer, so the box once and 0, also after OK (where the original read
// the status again). Platform layer: no trace. Only SF3 calls it (log_print, CODE_1DED:191C).
// Original: SJ printer_check_ready (CODE_0F02:1923)
int16_t printer_check_ready(int16_t color)
{
    gui_confirm_box("PRINTER NOT READY. TRY AGAIN?", color);
    return 0;
}

// [DR-1.0.1 #84] D-11, AD-12 (p): with a text, the clock suspended, the mouse hidden and a 20-px
// box saved into g_gui_status_layer, drawn and presented (the mouse stays hidden); with NULL, the
// saved pixels restored (only when a box is up) and the clock resynced. Original: SJ gui_status_box
// (CODE_0F02:19AC)
void gui_status_box(const char *text, int16_t color, int16_t dx, int16_t dy)
{
    SJ_TRACE_FN();
    if (text == NULL) {
        if (g_gui_status_layer != NULL) {
            gfx_layer_restore(g_gui_status_layer);
            gfx_layer_free(g_gui_status_layer);
        }
        g_gui_status_layer = NULL;
        drawbuf_mark_dirty(&g_gui_status_rect);
        mouse_show();
        drawbuf_present();
        timer_resync();
        g_timer_suspended = 0;
        return;
    }
    g_timer_suspended = 1;
    mouse_hide();
    int16_t w = text_width(text);
    int16_t width = w < 0x38 ? 0x41 : gui_s16((int32_t)w + 0x14);
    int16_t half = gui_sar1(width);
    g_gui_status_rect.x1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_x) - half + dx);
    g_gui_status_rect.y1 = gui_s16((int32_t)gui_sar1(g_gfx_target_max_y) - 10 + dy);
    g_gui_status_rect.x2 = gui_s16((int32_t)g_gui_status_rect.x1 + width);
    g_gui_status_rect.y2 = gui_s16((int32_t)g_gui_status_rect.y1 + BOX_STATUS_HEIGHT);
    g_gui_status_layer = gfx_layer_save(g_gui_status_rect.x1, g_gui_status_rect.y1,
                                        g_gui_status_rect.x2, g_gui_status_rect.y2, NULL);
    gui_box_panel(&g_gui_status_rect);
    gui_box_text(gui_s16((int32_t)g_gui_status_rect.x1 + half - gui_sar1(w)),
                 gui_s16((int32_t)g_gui_status_rect.y1 + 7), color, text);
    drawbuf_mark_dirty(&g_gui_status_rect);
    drawbuf_present();
}

// [DR-1.0.1 #84] D-12, AD-12 (p): per line a game_poll to the tick, the cursor erased, anim run,
// one leading space dropped, the characters narrower than 292 px (at most 200) backed up to a
// space, the line printed in white and presented; MORE after every sixth line with more to come,
// EXIT after the last. Original: SJ text_pager (CODE_0520:03E6)
void text_pager(const char *text, MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    int16_t lines = 0;
    char line[PAGER_LINE];
    const char *src = text;
    char next;
    do {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        if (anim != NULL) {
            mda_update(anim);
        }
        size_t n = 0;
        line[0] = '\0';
        if (*src == ' ') {
            src++;
        }
        while (text_width(line) < PAGER_WIDTH && *src != '\0' && n < PAGER_LINE - 1) {
            line[n] = *src;
            src++;
            n++;
            line[n] = '\0';
        }
        if (*src != '\0') {
            n = gui_back_up(line, n, &src);
            line[n] = '\0';
        }
        next = *src;
        textwin_print(line, PAGER_COLOR);
        gui_box_frame();
        if (next != '\0') {
            lines++;
            if (lines == PAGER_LINES) {
                message_box("MORE", PAGER_BOX_COLOR, 0x3C, 10, anim);
                lines = 0;
            }
        }
        if (next == '\0') {
            message_box("EXIT", PAGER_BOX_COLOR, 0x3C, 10, anim);
        }
    } while (next != '\0');
}

// [DR-1.0.1 #84] D-13. Original: SJ briefing_clear_picture (CODE_0520:0507)
void briefing_clear_picture(void)
{
    SJ_TRACE_FN();
    gfx_fill_area(0, 8, 7, 0xA7, 0x8E);
    drawbuf_mark_dirty(&g_view_rect);
    drawbuf_present();
}

// [DR-1.0.1 #84] D-13, AD-12 (p): the palette saved ("oldpal": NULL is FATAL_PORT); miss<n>.txt's
// length taken through file_open, files_open_length and file_close, then the original's file_load
// (NULL: error_exit(0x139)); a length word outside 0 .. length - 3 is FATAL_PORT; the text decoded
// and terminated, the picture cleared, then mpl_load. [DR-1.0.1 #144] CP_144 D-3, D-4: a file under
// 3 bytes is FATAL_PORT before the length word is read (owner answer 3); a NULL animation is
// FATAL_PORT right after mda_load (TA-1.0.1.6 AD-8 (a)). Original: SJ briefing_show
// (CODE_0520:052B)
void briefing_show(int16_t mission)
{
    SJ_TRACE_FN();
    uint8_t *dest = mem_alloc("oldpal", PALETTE_BYTES);
    if (dest == NULL) {
        proc_fatal(FATAL_PORT, 0, "briefing_show");
    }
    memcpy(dest, g_palette, PALETTE_BYTES);
    mouse_hide();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "miss%d.txt", mission);
    FILEOBJ *f = file_open(g_sprintf_buf, "r");
    uint32_t length = files_open_length(f);
    file_close(f);
    uint8_t *src = file_load(g_sprintf_buf);
    if (src == NULL) {
        error_exit(BRIEFING_NO_FILE);
    }
    // [DR-1.0.1 #144] D-3.
    if (length < 3) {
        proc_fatal(FATAL_PORT, 0, "briefing_show");
    }
    int16_t len = gui_word(src, 0);
    if (len < 0 || (uint32_t)len + 3 > length) {
        proc_fatal(FATAL_PORT, 0, "briefing_show");
    }
    xor_decode_text((char *)src + 2, len);
    src[len + 2] = 0;
    briefing_clear_picture();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "miss%d", mission);
    mpl_load(g_sprintf_buf);
    video_set_palette(g_palette);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "miss%d", mission);
    MDA_ANIM *anim = mda_load(g_sprintf_buf, 8, 7);
    // [DR-1.0.1 #144] D-4.
    if (anim == NULL) {
        proc_fatal(FATAL_PORT, 0, "briefing_show");
    }
    mouse_show();
    text_pager((const char *)src + 2, anim);
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    mem_free(src, NULL);
    mda_free(anim);
    briefing_clear_picture();
    memcpy(g_palette, dest, PALETTE_BYTES);
    video_set_palette(g_palette);
    mem_free(dest, NULL);
}

// [DR-1.0.1 #84] D-14, AD-12 (p), TA-1.0.1.1 AD-18 (a): the erase stack restored only with a
// current buffer that has one; opsf.msh at (170, 4) (NULL: error_exit(0xEE), the non-DOS-4 branch),
// the save-under left off; the chain cut after g_panel_last_button (none: no cut) while its
// controls are marked and drawn. Original: SJ button_panel_redraw (CODE_058B:0371)
void button_panel_redraw(void)
{
    SJ_TRACE_FN();
    if (g_drawbuf_current != NULL && g_drawbuf_current->erase_buf != NULL) {
        drawbuf_erase_restore();
    }
    mouse_cursor_erase();
    uint8_t *img = msh_load("opsf");
    if (img == NULL) {
        error_exit(PANEL_NO_MSH);
    }
    g_drawbuf_erase_enabled = 0;
    msh_draw(img, 0xAA, 4);
    mem_free(img, NULL);
    GADGET *last = g_panel_last_button;
    GADGET *rest = NULL;
    if (last != NULL) {
        rest = last->next;
        last->next = NULL;
    }
    for (GADGET *g = g_screen_buttons; g != NULL; g = g->next) {
        g->flags |= GUI_REDRAW;
    }
    gui_draw_controls(g_screen_buttons);
    drawbuf_present();
    if (last != NULL) {
        last->next = rest;
    }
}

// [DR-1.0.1 #82]
// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
