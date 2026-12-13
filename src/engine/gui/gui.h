// [DR-1.0.1 #27] [DR-1.0.1 #82] [DR-1.0.1 #83] [DR-1.0.1 #84] [DR-1.0.1 #220] Public header of
// module engine/gui: the GUI (TA-1.0.1 §3, §4.13). #82 fills it with TA-1.0.1.3 §4.8: controls,
// .BTN records and drawing, the bounds of §4.9 (coding plan CP_82 D-1) and gui_reset; #83 adds
// §4.9: the dispatcher's state, the dispatcher, the handlers and the editor's keys (CP_83 D-1); #84
// adds §4.10: the dialogs, the message box, the pager, the briefings and the button panel (CP_84
// D-1, D-2); #220 adds TA-1.0.1.8 §4.6's printer_check_ready (row F6). Field meanings: SJ_decomp
// docs/platform/gui.md "Structures".
#ifndef SJ_ENGINE_GUI_GUI_H
#define SJ_ENGINE_GUI_GUI_H

// [DR-1.0.1 #84] MDA_ANIM (CP_84 D-1).
#include "engine/anim/anim.h"
// [DR-1.0.1 #84] RECT and GFX_LAYER (CP_84 D-1).
#include "engine/draw/draw.h"
// [DR-1.0.1 #82] FILEOBJ.
#include "engine/files/files.h"
// [DR-1.0.1 #83] INPUT_EVENT (CP_83 D-1).
#include "engine/input/input.h"

// [DR-1.0.1 #82] The fixed-width types.
#include <stdint.h>

// [DR-1.0.1 #82] A control of a chain (TA-1.0.1.3 §4.8; host structs, AD-3): type 1 button, 2
// slider, 3 text input, 4 list; flags and state by type; data the type's record.
typedef struct GADGET {
    int16_t id, type, x, y, w, h, color;
    uint16_t flags, state;
    void *data;
    struct GADGET *next;
} GADGET;

// [DR-1.0.1 #82] A button's record: only a text-style button's look is kept (AD-12 (j)).
typedef struct GUI_BUTTON {
    int16_t nav_up, nav_down, nav_left, nav_right, hotkey, group;
    void *label; /* text with '^' before the hotkey, MSH bytes, or MDA_ANIM * */
    int16_t color, hot_color, font;
} GUI_BUTTON;

// [DR-1.0.1 #82] A slider's record.
typedef struct GUI_SLIDER {
    int16_t min, max, knob_start, knob_end;
    uint8_t unknown_8[4];
} GUI_SLIDER;

// [DR-1.0.1 #82] A text input's record.
typedef struct GUI_INPUT {
    int16_t scroll, cursor, maxlen, color, cursor_color[2], unknown_c;
    char *buf;
} GUI_INPUT;

// [DR-1.0.1 #82] A list's record.
// [DR-1.0.1 #275] count, top and current are int32_t (TA-1.0.1.3 §4.9, amended; TA-1.0.1.9
// AD-13; GD:PD-83), the fields' order kept; marks stays 16-bit words (CP_275 D-15 (a), (e)).
typedef struct GUI_LIST {
    int16_t color, color_marked, color_current, color_current_marked, bar_color, row_height;
    int32_t count, top, current;
    int16_t font;
    int16_t *marks;
    char **items;
} GUI_LIST;

// [DR-1.0.1 #82] A slider's scale, on its caller's stack.
typedef struct GUI_SCALE {
    uint8_t multiply, factor, coarse;
    int16_t page;
} GUI_SCALE;

// [DR-1.0.1 #82] What a control reports to the dispatcher's caller.
typedef struct GUI_RESULT {
    int16_t id;
    int32_t value;
} GUI_RESULT;

// [DR-1.0.1 #82] The bounding box gui_list_bounds sets (TA-1.0.1.3 §4.9).
extern int16_t g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2;

// [DR-1.0.1 #83] The control that gets every event while g_gui_state is set (CP_83 D-2).
extern GADGET *g_gui_active;

// [DR-1.0.1 #83] The default id latched at the first gui_dispatch after a reset; -1 when none.
extern int16_t g_gui_default_id;

// [DR-1.0.1 #82] A zeroed GADGET and, for types 1-4, its zeroed record; type is not stored.
GADGET *gui_control_alloc(int16_t type);

// [DR-1.0.1 #82] Frees a chain with its records, label texts and MDA animations.
void gui_controls_free(GADGET *list);

// [DR-1.0.1 #82] Reads one .BTN record into g field by field; nonzero at the end of the file or
// after a short read of the 26-byte GADGET (D-4).
int16_t gui_control_read(GADGET *g, FILEOBJ *file);

// [DR-1.0.1 #82] Reads <name>.btn (any length of name; the extension is always appended) into a
// chain; a file that cannot be opened or is empty gives one bare GADGET.
GADGET *btn_load(const char *name);

// [DR-1.0.1 #82] Does nothing, as the original.
void gui_init(void);

// [DR-1.0.1 #82] Sets the three GUI colours, which engine/text keeps (AD-1).
void gui_set_colors(int16_t light, int16_t face, int16_t dark);

// [DR-1.0.1 #82] The bounds to the union of the chain's rectangles; NULL gives (0,0)-(500,500).
void gui_list_bounds(GADGET *list);

// [DR-1.0.1 #82] width nested rectangles just outside g: top and right edges in color_top_right,
// bottom and left in color_bottom_left. Marks nothing dirty.
void gui_draw_frame(GADGET *g, int16_t color_top_right, int16_t color_bottom_left, int16_t width);

// [DR-1.0.1 #82] Draws every control of a chain by type, then gui_start_anims.
void gui_draw_controls(GADGET *list);

// [DR-1.0.1 #82] Style 0 raised with fill and label, 1 sunken frame, 2 raised frame, 4 sunken with
// fill and label; any other style draws nothing.
void gui_draw_panel(GADGET *g, int16_t style);

// [DR-1.0.1 #82] Draws a button by its flags and state; nothing when hidden (flags bit 7).
void gui_button_draw(GADGET *g);

// [DR-1.0.1 #82] Draws a button's label centred on it; an MDA label is not drawn here.
void gui_button_draw_label(GADGET *g);

// [DR-1.0.1 #82] Draws a slider: its track when flags bit 2 is set, then its knob or bar.
void gui_slider_draw(GADGET *g);

// [DR-1.0.1 #82] Restores the erase stack, then redraws an input whose flags bit 0 is set.
void gui_input_draw(GADGET *g);

// [DR-1.0.1 #82] [DR-1.0.1 #83] Applies one key to an input (0 only redraws) and redraws it;
// returns 7 when it redrew, 0 for a key it does not know, which draws nothing (CP_83 D-13).
int16_t gui_input_edit(GADGET *g, int16_t key);

// [DR-1.0.1 #82] Draws a list: fill, sunken frame and its visible rows.
void gui_list_draw(GADGET *g);

// [DR-1.0.1 #82] The text colour of item: current or not, marked or not (marks only when
// markable). [DR-1.0.1 #275] item is a 32-bit row (CP_275 D-15 (b)).
int16_t gui_list_item_color(GADGET *g, int32_t item);

// [DR-1.0.1 #82] Draws s at the pen; "~n~" moves the pen to the starting x + n on the same line.
void text_draw_tabbed(const char *s);

// [DR-1.0.1 #82] mda_start on every MDA-labelled button of the chain.
void gui_start_anims(GADGET *list);

// [DR-1.0.1 #82] mda_update on every MDA-labelled button of the chain.
void gui_update_anims(GADGET *list);

// [DR-1.0.1 #82] Sets the redraw bit of every control of the chain and draws the chain.
void gui_redraw_buttons(GADGET *list);

// [DR-1.0.1 #82] A new text-style button (flags 3, state 5), its label copied; "~name" loads an
// MSH label.
GADGET *gui_button_create(int16_t id, int16_t group, int16_t x, int16_t y, int16_t w, int16_t h,
                          int16_t hotkey, const char *label);

// [DR-1.0.1 #82] Enables the first control with id, redraws it whole and presents.
void gui_button_enable(GADGET *list, int16_t id);

// [DR-1.0.1 #82] Disables the first control with id, redraws it whole and presents.
void gui_button_disable(GADGET *list, int16_t id);

// [DR-1.0.1 #82] Replaces the label text and hotkey of the first control with id; no redraw.
void gui_button_set_label(GADGET *list, int16_t id, const char *label, int16_t hotkey);

// [DR-1.0.1 #82] [DR-1.0.1 #83] [DR-1.0.1 #84] Port-only: the program image of the bounds,
// g_gui_active, g_gui_default_id, the status box's rectangle and layer, g_screen_buttons,
// g_panel_last_button and g_view_rect (CP_84 D-2).
void gui_reset(void);

// [DR-1.0.1 #83] One event to the control it concerns and its handler's result; default_id -1 or
// a NULL res resets the dispatcher with list (state 0, no active control, the bounds, no default).
int16_t gui_dispatch(GADGET *list, GUI_RESULT *res, INPUT_EVENT *ev, int16_t default_id);

// [DR-1.0.1 #83] The control an event goes to: with default_id 0 the one under the event's point,
// else by key; an input found takes the keyboard, a button found gives its group's first button.
GADGET *gui_find_target(GADGET *list, int16_t default_id, INPUT_EVENT *ev);

// [DR-1.0.1 #83] A button group's press, release, auto-repeat and hotkey; 1 when a button fired.
int16_t gui_button_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev);

// [DR-1.0.1 #83] A slider's press (click, double click, drag) and drag; always 1.
int16_t gui_slider_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev);

// [DR-1.0.1 #83] An input's keys: Enter or ESC end the edit (1), others go to gui_input_edit (0).
int16_t gui_input_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev);

// [DR-1.0.1 #83] A list's keys, clicks, double clicks and held rows; 1 when an item was chosen or
// marked.
int16_t gui_list_handle(GADGET *g, GUI_RESULT *res, INPUT_EVENT *ev);

// [DR-1.0.1 #83] Reads events into ev after a left press, in BIOS-tick windows: 1 held, 2 click,
// 3 double click.
int16_t gui_click_classify(INPUT_EVENT *ev);

// [DR-1.0.1 #83] Where the event's point lies: 0 off the slider, 1 before the knob, 2 on it, 3
// after it.
int16_t gui_slider_hit(GADGET *g, INPUT_EVENT *ev);

// [DR-1.0.1 #83] Centres the knob on the event's point, kept inside min..max; no draw.
void gui_slider_knob_to(GADGET *g, INPUT_EVENT *ev);

// [DR-1.0.1 #83] The knob follows the mouse for 3 BIOS ticks or until the release: 0 released, 6
// still held.
int16_t gui_slider_drag(GADGET *g, INPUT_EVENT *ev);

// [DR-1.0.1 #83] The item under the event's point, or -1. [DR-1.0.1 #275] A 32-bit row.
int32_t gui_list_row_at(INPUT_EVENT *ev, GADGET *g);

// [DR-1.0.1 #83] Fits a slider and its scale to count items. [DR-1.0.1 #275] count in 32 bits;
// the scale's byte fields keep the original's byte stores (CP_275 D-15 (b), (f)).
void gui_slider_scale_init(GUI_SCALE *scale, int32_t count, GUI_SLIDER *slider);

// [DR-1.0.1 #83] Moves the knob to the list's current item and redraws the slider.
void gui_slider_sync(GUI_SCALE *scale, GADGET *slider, GADGET *list);

// [DR-1.0.1 #83] Turns the knob's position into key events to the list's handler.
void gui_slider_scroll_list(GUI_SCALE *scale, GUI_SLIDER *slider, GADGET *list);

// [DR-1.0.1 #83] Removes from..to-1 of an input's text (clamped); nothing when from < 0.
void gui_input_delete(GADGET *g, int16_t from, int16_t to);

// [DR-1.0.1 #83] The last space at or before pos above index 0, else 0.
int16_t gui_input_find_space_left(const char *s, int16_t pos);

// [DR-1.0.1 #83] The last non-space at or before pos above index 0, else 0.
int16_t gui_input_skip_spaces_left(const char *s, int16_t pos);

// [DR-1.0.1 #83] The first space at or after pos, else strlen(s).
int16_t gui_input_find_space_right(const char *s, int16_t pos);

// [DR-1.0.1 #83] The first non-space at or after pos, else strlen(s).
int16_t gui_input_skip_spaces_right(const char *s, int16_t pos);

// [DR-1.0.1 #83] The cursor to the start of the word before it.
void gui_input_word_left(GUI_INPUT *in);

// [DR-1.0.1 #83] The cursor to the start of the next word, or to the end.
void gui_input_word_right(GUI_INPUT *in);

// [DR-1.0.1 #84] TA-1.0.1.3 §4.10 (CP_84 D-2): the current screen's buttons and the right-hand
// panel's last button (set by the screens, C4 on), the status box's rectangle and saved pixels,
// and the briefing picture's rectangle.
extern GADGET *g_screen_buttons, *g_panel_last_button;
extern RECT g_gui_status_rect, g_view_rect;
extern GFX_LAYER *g_gui_status_layer;

// [DR-1.0.1 #84] A modal box with the text and ^OK, centred and moved by (dx, dy); closed by ESC,
// Enter, a right release or OK; then emits EV_MESSAGE_BOX (TA-1.0.1.3 §4.5).
void gui_message_box(const char *text, int16_t color, int16_t dx, int16_t dy);

// [DR-1.0.1 #84] A long text a page at a time in a 45-px box (MORE, QUIT, OK); Enter acts as MORE.
void gui_message_paged(const char *text, int16_t color, int16_t dx, int16_t dy);

// [DR-1.0.1 #84] One page in the saved box r: 1 for MORE (or Enter when more is nonzero: GD:PD-41),
// else 0. Splits a wide text into two lines by writing a NUL into it; leaves the box drawn.
int16_t gui_message_page(char *text, int16_t color, int16_t more, const RECT *r);

// [DR-1.0.1 #84] C1's PauseBoxFn: the message box with the clock suspended, polling the keyboard
// itself (a sleep to the next tick per pass: AD-9); Enter does not close it.
void gui_pause_box(char *text, int16_t color, int16_t dx, int16_t dy);

// [DR-1.0.1 #84] ^NO / ^OK: 1 for OK or Enter, 0 for NO or ESC.
int16_t gui_confirm_box(const char *text, int16_t color);

// [DR-1.0.1 #84] U§4.13: the prompt, a text input over a copy of buf, ^OK and ^CANCEL. OK or Enter
// copies the text to buf and returns 1, CANCEL returns 0; ESC while the input does not hold the
// keyboard returns esc_result and copies nothing (GD:RL-5).
int16_t gui_input_box(char *buf, int16_t color, const char *prompt, int16_t maxlen,
                      int16_t esc_result);

// [DR-1.0.1 #220] Row F6, TA-1.0.1.8 §4.6, AD-12: no printer is ported, so the "PRINTER NOT
// READY. TRY AGAIN?" box in color, once; the result is 0 (no printer answers), after OK and NO.
int16_t printer_check_ready(int16_t color);

// [DR-1.0.1 #84] A non-modal notice (the clock suspended, the mouse left hidden); NULL removes it.
void gui_status_box(const char *text, int16_t color, int16_t dx, int16_t dy);

// [DR-1.0.1 #84] gui_message_box's box running anim (NULL: none) each pass; emits nothing.
void message_box(const char *text, int16_t color, int16_t dx, int16_t dy, MDA_ANIM *anim);

// [DR-1.0.1 #84] Prints text into the text window a line at a time, MORE after every six lines
// with more to come, EXIT at the end; runs anim between lines.
void text_pager(const char *text, MDA_ANIM *anim);

// [DR-1.0.1 #84] Clears the briefing picture (8, 7)-(167, 142) to 0, marks g_view_rect, presents.
void briefing_clear_picture(void);

// [DR-1.0.1 #84] [DR-1.0.1 #144] Mission briefing miss<mission>.txt with miss<n>.mpl and
// miss<n>.mda, run to its end. FATAL_PORT "briefing_show": the "oldpal" block NULL, a file under 3
// bytes, a length word outside 0 .. length - 3, a NULL animation.
void briefing_show(int16_t mission);

// [DR-1.0.1 #84] Redraws the right-hand panel (opsf.msh at (170, 4)) and the screen's buttons up to
// g_panel_last_button.
void button_panel_redraw(void);

#endif
