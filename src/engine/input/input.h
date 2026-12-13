// [DR-1.0.1 #27] [DR-1.0.1 #38] Public header of module engine/input: the input ring, the
// keyboard model and the mouse's state and events (TA-1.0.1 §3; TA-1.0.1.1 §4.3, AD-1, AD-4).
// Game code includes it, so it needs nothing but <stdint.h>; tests and the probe also see
// engine/input/input_test.h. The original's names and 16-bit widths (TA-1.0.1 AD-7).
#ifndef SJ_ENGINE_INPUT_INPUT_H
#define SJ_ENGINE_INPUT_INPUT_H

#include <stdint.h>

// [DR-1.0.1 #38] One ring record (SJ_decomp docs/platform/input.md "Data"): the mouse position when
// queued, the event clock, the BIOS shift word (keys from kbd_poll), the scan code, the code
// (ASCII, or the negated scan code; 1 for a button), the type (2-5 buttons, 6 key, 8-13 arrow
// directions).
typedef struct INPUT_EVENT {
    int16_t x, y, sec, ms, shift, scan, code, type;
} INPUT_EVENT;
_Static_assert(sizeof(INPUT_EVENT) == 16, "TA-1.0.1.1 §4.3: INPUT_EVENT is 16 bytes");

// [DR-1.0.1 #38] The ring and its indices, the mouse's variables, the GUI word.
extern INPUT_EVENT g_input_queue[50];
extern int16_t g_input_tail, g_input_head, g_input_count;
extern uint16_t g_mouse_present;
extern int16_t g_mouse_x, g_mouse_y, g_mouse_hide_count;
extern uint8_t g_mouse_activity;
extern uint16_t g_gui_state; /* written by engine/gui (C3); read by the arrow filter */

// [DR-1.0.1 #38] Clears passthrough, then input_flush.
void input_init(void);

// [DR-1.0.1 #38] Pumps, empties the BIOS buffer and the ring's indices (count, head, tail 0); the
// records stay. [DR-1.0.1 #201] In a replay build, with a flush hook set, the keys it removes are
// counted first and reported.
void input_flush(void);

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] TA-1.0.1.1 §4.3 (amended 2026-11-28): input_flush, after its pump and before it
// empties anything, calls hook with the BIOS buffer's words plus the ring's unread records whose
// type is not 0, when that count is 1 or more. NULL clears it. Replay builds only.
void input_set_flush_hook(void (*hook)(uint16_t keys));
#endif

// [DR-1.0.1 #38] The event clock starts at port time now.
void input_clock_reset(void);

// [DR-1.0.1 #38] The seconds (16-bit wrap) and milliseconds (0-999) of port time since
// input_clock_reset.
void input_timestamp(int16_t *sec, int16_t *ms);

// [DR-1.0.1 #38] Pumps; removes the oldest record into ev and returns 1, or, with nothing queued,
// sets ev's x and y to the mouse position and its type to 0 and returns 0.
int16_t input_get(INPUT_EVENT *ev);

// [DR-1.0.1 #38] Pumps; scans all 50 records, read or not, for this type and code: 1 when found
// (with consume, that record's type becomes 0), else 0.
int16_t input_find_event(char consume, uint8_t type, int16_t code);

// [DR-1.0.1 #38] Pumps; moves at most one key from the BIOS buffer into the ring (dropped with 49
// queued). Returns 0.
int16_t kbd_poll(void);

// [DR-1.0.1 #38] Sets passthrough unless mode is -1; returns it. Nonzero: every key goes to the
// BIOS, E0 kept.
int16_t kbd_set_passthrough(int16_t mode);

// [DR-1.0.1 #38] g_mouse_activity + 1 unless it is 0 (wraps to 0 after 255).
void mouse_idle_tick(void);

// [DR-1.0.1 #38] Moves every event host has queued into the model (TA-1.0.1.1 AD-4): keys, the
// mouse, and each focus gain's Scroll, Num and Caps Lock into the BIOS flags.
void input_pump(void);

// [DR-1.0.1 #38] The program image: ring, passthrough, arrow axes, mouse variables, g_gui_state and
// the clock; the BIOS keyboard state lives for the process and stays.
void input_reset(void);

#endif
