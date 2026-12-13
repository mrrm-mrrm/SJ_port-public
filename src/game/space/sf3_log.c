// [DR-1.0.1 #240] game/space: OVL18's captain's log screen (TA-1.0.1.8 §4.1, §4.6, AD-1, AD-12,
// AD-17, AD-18; GD-1.0.1 RL-1, RL-4, RL-16, PD-20, AC-27, AC-30, Q-15; IP-1.0.1.8 T-4.7; coding
// plan CP_240 D-1 to D-4): log_screen, log_entry_show and log_print with the strings only they
// read. GD:PD-20: the three moves at 300 lines move the entries the arrays hold and write none past
// them. SJ_decomp src/sf3/OVL18.c (OVL18:0000-0242 and on) and SF3's disassembly (linear
// 5DF60-5E95B); docs/game/sf3-crew.md "The captain's log", "Quirks"; docs/formats/GSF.md "The
// captain's log"; docs/platform/files.md (file_gets).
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
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL18's strings under their original names with their DGROUP offsets (SF3.bin; CP_240 F-9); the
// printer copy's 22C7 and 22CA are not ported (TA-1.0.1.8 AD-12). LOG.BTN's name is the tail of
// "caplog.log" (22D5).
SPACE_STRING(str_log_ready_printer, 15, "READY PRINTER.");                    /* 22B8 */
SPACE_STRING(str_log_caplog_log, 11, "caplog.log");                           /* 22CE */
SPACE_STRING(str_log_mode_r, 2, "r");                                         /* 22D9 */
SPACE_STRING(str_log_no_entries, 16, "NO LOG ENTRIES.");                      /* 22DB */
SPACE_STRING(str_mem_view_log_buff, 14, "view log buff");                     /* 22EB */
SPACE_STRING(str_mem_log_date, 9, "log date");                                /* 22F9 */
SPACE_STRING(str_log_title, 14, "CAPTAIN'S LOG");                             /* 2302 */
SPACE_STRING(str_log_mid_entry, 38, "MAY NOT DELETE LOG IN MIDDLE OF ENTRY"); /* 2310 */
SPACE_STRING(str_log_delete_all, 23, "DELETE ALL LOG ENTIES?");               /* 2336 */

// CP_240 F-1-F-7: the lines the arrays hold and the rows kept after a move (GD:PD-20); the buffer,
// file_gets' limit, a date block and its characters; the box's corner and colour, its marked area,
// panel and title; the list, the slider and their records; the ids; the error codes; the
// passthrough and the events the loop reads; a piece's length and width, the text window's last
// line and a line's colour; the walk's offset of LOG.BTN's name in "caplog.log"; the dispatcher's
// reset id.
enum {
    LG_LINES = 300,
    LG_KEPT = 299,
    LG_BUF = 0x7D0,
    LG_GETS = 0x7CF,
    LG_DATE = 0x1E,
    LG_DATE_MAX = 25,
    LG_X = 0xB0,
    LG_Y = 0x17,
    LG_COLOR = 0x20,
    LG_MARK_X2 = 0x8C,
    LG_MARK_Y2 = 0x78,
    LG_PANEL_D = 2,
    LG_PANEL_W = 0x87,
    LG_PANEL_H = 0x74,
    LG_PANEL_FLAGS = 0x40,
    LG_TITLE_W = 0x84,
    LG_TITLE_DY = 4,
    LG_TYPE_BUTTON = 1,
    LG_TYPE_SLIDER = 2,
    LG_TYPE_LIST = 4,
    LG_CONTROL_DY = 0x0E,
    LG_CONTROL_H = 0x53,
    LG_LIST_DX = 6,
    LG_LIST_W = 0x6C,
    LG_LIST_COLOR = 0x1E,
    LG_LIST_MARKED = 1,
    LG_LIST_CURRENT = 0x14,
    LG_LIST_CURRENT_MARKED = 4,
    LG_LIST_BAR = 0x1E,
    LG_LIST_FONT = 1,
    LG_LIST_BOX = 0x27,
    LG_ROW_PAD = 2,
    LG_SLIDER_DX = 0x76,
    LG_SLIDER_W = 0x0F,
    LG_SLIDER_MAX = 0x52,
    LG_SLIDER_PAGE = 10,
    LG_SLIDER_FLAGS = 5,
    LG_SLIDER_FACE = 2,
    LG_LIST_ID = 0x3E9,
    LG_SLIDER_ID = 0x3EA,
    LG_ID_PRINT = 0x14,
    LG_ID_DEL_ALL = 0x15,
    LG_ID_EXIT = 0x16,
    LG_DONE_EXIT = 1,
    LG_DONE_DELETED = 2,
    LG_ERR_BUF = 0xBF,
    LG_ERR_DATE = 0xC8,
    LG_ERR_BTN = 0xF8,
    LG_PASSTHROUGH = 7,
    LG_KEY_ESC = 0x1B,
    LG_EV_RIGHT_RELEASE = 4,
    LG_PIECE = 120,
    LG_WIDTH = 300,
    LG_TEXTWIN_LAST = 6,
    LG_LINE_COLOR = 0x0F,
    LG_BTN_NAME = 7
};

// A slider's drag bit (state bit 0).
#define LG_SLIDER_DRAGGING 0x0001u

// The LOG screen on log_screen's stack (D-1). The first three members are the original's arrays in
// its stack order, without padding, so that a move past one lands on its neighbour's first entry
// (CP_240 R-4); then the file, the buffer and the count, the list's one mark word, the done word,
// the row the last pass ended on, the scale, the records and controls, LOG.BTN, one event and one
// result kept across the passes.
typedef struct LogBox {
    char *dates[LG_LINES];         /* BF2h */
    int16_t lengths[LG_LINES];     /* 742h */
    int32_t offsets[LG_LINES + 1]; /* 4EAh */
    FILEOBJ *f;
    char *buf;
    int16_t count, mark, done;
    int32_t last; // [DR-1.0.1 #275] a row (CP_275 D-16)
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET list, slider;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} LogBox;
_Static_assert(offsetof(LogBox, lengths) == sizeof(char *) * LG_LINES, "dates, lengths");
_Static_assert(offsetof(LogBox, offsets) == offsetof(LogBox, lengths) + sizeof(int16_t) * LG_LINES,
               "lengths, offsets");

// ------------------------------------------------------------------------------ log_entry_show

// CP_240 F-6, F-8 (e) (D-3): the cut of a piece wider than 300 px: back from p to the previous
// space (or the NUL a cut left), si with it, and a NUL there. The original's walk also stopped at
// si 0, which only the first piece's first character reaches. Reaching a piece's first character
// when it is no space is FATAL_PORT: at the first piece the original made it "" and repeated it
// forever, at a later one it walked on below g_sprintf_buf (AD-17 (e), a GD:RL-4 fault: the
// shipped game's lines hold no run of 51 characters without a space).
static int16_t log_cut(char **pp, int16_t si)
{
    char *p = *pp;
    while (*p != ' ') {
        if (p == g_sprintf_buf) {
            proc_fatal(FATAL_PORT, 0, "log_entry_show");
        }
        si--;
        p--;
    }
    *p = '\0';
    *pp = p;
    return si;
}

// TA-1.0.1.8 §4.6 (CP_240 F-6, F-8 (c), F-11; D-3): one line of the log. len bytes of f from pos
// read into buf and the last one (the newline) cut; the text window cleared (its last line 6) and
// the screen presented; then pieces of at most 120 characters through g_sprintf_buf, each cut back
// to a space while wider than 300 px (log_cut), printed in 0Fh, a space after it skipped. len
// outside 1-2000, whose cut or read the 2,000-byte buffer does not hold, is FATAL_PORT before the
// seek (log_screen's lengths are 1-1998).
// Original: SF3 log_entry_show (OVL18:0000)
void log_entry_show(FILEOBJ *f, int16_t len, int32_t pos, char *buf)
{
    SJ_TRACE_FN();
    if (len < 1 || len > LG_BUF) {
        proc_fatal(FATAL_PORT, 0, "log_entry_show");
    }
    (void)file_seek(f, pos, 0);
    (void)file_read(f, buf, (uint32_t)len);
    len--;
    buf[len] = '\0';
    textwin_print(NULL, LG_TEXTWIN_LAST);
    drawbuf_present();
    int16_t si = 0;
    while (si < len) {
        int16_t n = si + LG_PIECE > len ? (int16_t)(len - si) : (int16_t)LG_PIECE;
        memcpy(g_sprintf_buf, buf + si, (size_t)n);
        g_sprintf_buf[n] = '\0';
        si = (int16_t)(si + n);
        char *p = g_sprintf_buf + n;
        while (text_width(g_sprintf_buf) > LG_WIDTH) {
            si = log_cut(&p, si);
        }
        textwin_print(g_sprintf_buf, LG_LINE_COLOR);
        if (buf[si] == ' ') {
            si++;
        }
    }
}

// --------------------------------------------------------------------------------- log_print

// TA-1.0.1.8 §4.6 (CP_240 F-7; D-4; AD-12; GD:RL-16, AC-27): PRINT. The box "READY PRINTER." in
// 20h, then printer_check_ready's box; it returns 0 (no printer answers), so the original's copy
// of f to the printer stream never runs and is not ported, and f is not read.
// Original: SF3 log_print (OVL18:00E4)
void log_print(FILEOBJ *f)
{
    SJ_TRACE_FN();
    (void)f;
    gui_message_box(str_log_ready_printer, LG_COLOR, 0, 0);
    (void)printer_check_ready(LG_COLOR);
}

// -------------------------------------------------------------------------------- log_screen

// CP_240 F-1, F-2 (D-2; GD:PD-20): the buffer, then a row per line file_gets gives (it gives NULL
// at the end and at an empty line): its length with the newline, its date block holding the text
// before the first ':', at most 25 characters (the copy tests ':' first and may run past the
// line's NUL inside the buffer, as the original's), and the next line's offset. At 300 lines the
// arrays move up by one: 300 offsets (inside their 301), 299 lengths and 299 dates, so line 0
// repeats and the newest line drops, and the count is 299 again. The original moved 300 of each,
// writing past the lengths and the dates into the offsets' and the lengths' first entries.
static void log_read(LogBox *b)
{
    b->buf = mem_alloc(str_mem_view_log_buff, LG_BUF);
    if (b->buf == NULL) {
        error_exit(LG_ERR_BUF);
    }
    b->count = 0;
    b->offsets[0] = file_tell(b->f);
    while (file_gets(b->f, b->buf, LG_GETS) != NULL) {
        b->lengths[b->count] = (int16_t)strlen(b->buf);
        char *date = mem_alloc(str_mem_log_date, LG_DATE);
        b->dates[b->count] = date;
        if (date == NULL) {
            error_exit(LG_ERR_DATE);
        }
        const char *p = b->buf;
        int16_t di = 0;
        while (*p != ':' && di < LG_DATE_MAX) {
            date[di] = *p;
            di++;
            p++;
        }
        date[di] = '\0';
        b->count++;
        b->offsets[b->count] = file_tell(b->f);
        if (b->count >= LG_LINES) {
            memmove(&b->offsets[1], &b->offsets[0], LG_LINES * sizeof b->offsets[0]);
            memmove(&b->lengths[1], &b->lengths[0], LG_KEPT * sizeof b->lengths[0]);
            memmove(&b->dates[1], &b->dates[0], LG_KEPT * sizeof b->dates[0]);
            b->count = LG_KEPT;
        }
    }
}

// CP_240 F-3, F-8 (a), F-10: the area (B0h, 17h)-(13Ch, 128h) marked (the original's bottom from
// x, kept; the drawbuf clips it), the zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised,
// LOG.BTN placed by (B0h, 17h) with its colour 20h (the record's word +10h; the original also
// zeroed its word +12h, which GUI_BUTTON has no field for: CP_237 F-2), and the title. A LOG
// control that is no button or has no record, through which the original wrote that colour, is
// FATAL_PORT first.
static void log_box(LogBox *b)
{
    RECT r = {LG_X, LG_Y, LG_X + LG_MARK_X2, LG_X + LG_MARK_Y2};
    drawbuf_mark_dirty(&r);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = LG_X + LG_PANEL_D;
    panel.y = LG_Y + LG_PANEL_D;
    panel.w = LG_PANEL_W;
    panel.h = LG_PANEL_H;
    panel.flags = LG_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    b->buttons = btn_load(str_log_caplog_log + LG_BTN_NAME);
    if (b->buttons == NULL) {
        error_exit(LG_ERR_BTN);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        if (g->type != LG_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "log_screen");
        }
        ((GUI_BUTTON *)g->data)->color = LG_COLOR;
        g->x = (int16_t)(g->x + LG_X);
        g->y = (int16_t)(g->y + LG_Y);
    }
    gui_draw_title(LG_TITLE_W, LG_X, LG_Y + LG_TITLE_DY, str_log_title);
}

// CP_240 F-3, F-10: the slider (0-52h, page 10, scaled to the rows; the scale's other bytes zeroed
// with the box, which no path reads: count <= 299 keeps it off the coarse path, TA-1.0.1.8 Q-4) at
// (126h, 25h) 0Fh x 53h in the face colour + 2, flags 5; the list of the dates in the normal font
// at (B6h, 25h) 6Ch x 53h in 27h, its colours 1Eh, 1, 14h, 4, bar 1Eh, font 1, its marks one word;
// chained list, slider, LOG.
static void log_controls(LogBox *b)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = LG_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = LG_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
    b->slider.id = LG_SLIDER_ID;
    b->slider.type = LG_TYPE_SLIDER;
    b->slider.x = LG_X + LG_SLIDER_DX;
    b->slider.y = LG_Y + LG_CONTROL_DY;
    b->slider.w = LG_SLIDER_W;
    b->slider.h = LG_CONTROL_H;
    b->slider.color = (int16_t)(g_gui_color_face + LG_SLIDER_FACE);
    b->slider.flags |= LG_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    b->list_rec.color = LG_LIST_COLOR;
    b->list_rec.color_marked = LG_LIST_MARKED;
    b->list_rec.color_current = LG_LIST_CURRENT;
    b->list_rec.color_current_marked = LG_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = LG_LIST_BAR;
    b->list_rec.font = LG_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + LG_ROW_PAD);
    b->list_rec.count = b->count;
    b->list_rec.current = 0;
    b->list_rec.top = 0;
    b->list_rec.marks = &b->mark;
    b->list_rec.items = b->dates;
    b->list.id = LG_LIST_ID;
    b->list.type = LG_TYPE_LIST;
    b->list.x = LG_X + LG_LIST_DX;
    b->list.y = LG_Y + LG_CONTROL_DY;
    b->list.w = LG_LIST_W;
    b->list.h = LG_CONTROL_H;
    b->list.flags = 0;
    b->list.color = LG_LIST_BOX;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_240 F-4: the slider: not dragged, the list follows the knob; dragged, an event (its result
// unread), the slider's handler and the list following until the drag ends, then the dispatcher
// reset with the list.
static void log_slider(LogBox *b)
{
    if ((b->slider.state & LG_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & LG_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_240 F-4: DEL ALL. Mid-entry (log_depth not 0) the box "MAY NOT DELETE LOG IN MIDDLE OF ENTRY";
// else "DELETE ALL LOG ENTIES?" (GD:RL-1), whose OK closes the file, deletes CAPLOG.LOG and leaves
// (done 2: the file's only close on this path); either way the dispatcher reset with the list.
static void log_delete_all(LogBox *b)
{
    if (g_world.game.log_depth != 0) {
        gui_message_box(str_log_mid_entry, LG_COLOR, 0, 0);
    } else if (gui_confirm_box(str_log_delete_all, LG_COLOR) != 0) {
        file_close(b->f);
        (void)files_unlink(str_log_caplog_log);
        b->done = LG_DONE_DELETED;
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_240 F-4: one dispatching pass: EXIT leaves (done 1), PRINT runs log_print, DEL ALL
// log_delete_all, the slider log_slider (PRINT's and the slider's drag reset the dispatcher), any
// other id (the list's) nothing. After every dispatching pass the mark word takes the current row;
// a row other than the last pass's has the slider synced and its line shown (the slider's result
// too). DEL ALL leaves the row as it was, so no line is read from the closed file.
static void log_pass(LogBox *b)
{
    if (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        switch ((uint16_t)b->res.id) {
        case LG_ID_EXIT:
            b->done = LG_DONE_EXIT;
            break;
        case LG_ID_PRINT:
            log_print(b->f);
            (void)gui_dispatch(&b->list, NULL, NULL, -1);
            break;
        case LG_ID_DEL_ALL:
            log_delete_all(b);
            break;
        case LG_SLIDER_ID:
            log_slider(b);
            break;
        default:
            break;
        }
    }
    // [DR-1.0.1 #275] The list's 16-bit mark word takes the row of a list of at most 1000 entries:
    // lossless (CP_275 D-15 (e), D-16).
    b->mark = (int16_t)b->list_rec.current;
    if (b->mark != b->last) {
        gui_slider_sync(&b->scale, &b->slider, &b->list);
        log_entry_show(b->f, b->lengths[b->mark], b->offsets[b->mark], b->buf);
    }
    b->last = b->mark;
}

// CP_240 F-5, F-8 (a): the close: the file (unless DEL ALL closed it), the buffer and the dates
// date[0..count-1] freed (GD:PD-20: a date repeated by the moves is freed again, a non-live pointer
// mem_free leaves, TA-1.0.1.2 AD-13 (c); the dropped lines' blocks stay until the module's reset,
// as the original lost them), LOG freed, the cursor erased, the dispatcher reset, the panel and its
// following buttons redrawn (no panel button, which the original read through at 0000:0000, is
// FATAL_PORT before the read: sysmenu_run refuses it first), the text window cleared.
static void log_close(LogBox *b)
{
    if (b->done != LG_DONE_DELETED) {
        file_close(b->f);
    }
    mem_free(b->buf, NULL);
    for (int16_t i = 0; i < b->count; i++) {
        mem_free(b->dates[i], NULL);
    }
    gui_controls_free(b->buttons);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    button_panel_redraw();
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "log_screen");
    }
    gui_redraw_buttons(g_panel_last_button->next);
    textwin_print(NULL, LG_TEXTWIN_LAST);
}

// TA-1.0.1.8 §4.6 (CP_240 F-1-F-5, F-8, F-10; D-1-D-3): REVIEW CAPTAIN'S LOG. The keyboard to the
// BIOS (7); CAPLOG.LOG opened "r": none, or empty at its open, gives the box "NO LOG ENTRIES." in
// 20h, the file closed when there is one, and nothing else. Else the rows (log_read); a non-empty
// log whose first line is empty gives none, over which the original drew the empty list and showed
// unset entries: FATAL_PORT "log_screen" before any draw (AD-17 (d): every entry starts with its
// date at depth 0, and DEL ALL is refused mid-entry, so the game never writes it; the log's list is
// never drawn empty, TA-1.0.1.8 §11). The cursor hidden, the panel redrawn (saving left 0: AD-18),
// the box and its controls drawn, the cursor shown, line 0 shown, the screen presented and the
// dispatcher reset with the list. Once per tick until EXIT, DEL ALL's OK, ESC or a right release
// (those two at once, without the pass's cursor and present): a pass with an event or a held
// control dispatches (log_pass). Then the close (log_close) and the keyboard back (0).
// Original: SF3 log_screen (OVL18:0242)
void log_screen(void)
{
    SJ_TRACE_FN();
    (void)kbd_set_passthrough(LG_PASSTHROUGH);
    FILEOBJ *f = file_open(str_log_caplog_log, str_log_mode_r);
    if (f == NULL || files_open_length(f) == 0) {
        gui_message_box(str_log_no_entries, LG_COLOR, 0, 0);
        if (f != NULL) {
            file_close(f);
        }
        (void)kbd_set_passthrough(0);
        return;
    }
    LogBox box;
    memset(&box, 0, sizeof box);
    LogBox *b = &box;
    b->f = f;
    log_read(b);
    if (b->count == 0) {
        proc_fatal(FATAL_PORT, 0, "log_screen");
    }
    mouse_hide();
    button_panel_redraw();
    log_box(b);
    log_controls(b);
    gui_draw_controls(&b->list);
    mouse_show();
    log_entry_show(b->f, b->lengths[0], b->offsets[0], b->buf);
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
            if (code == LG_KEY_ESC || b->ev.type == LG_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if (code != 0 || g_gui_state != 0) {
            log_pass(b);
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    log_close(b);
    (void)kbd_set_passthrough(0);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
