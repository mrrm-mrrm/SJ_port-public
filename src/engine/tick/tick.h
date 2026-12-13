// [DR-1.0.1 #27] [DR-1.0.1 #39] [DR-1.0.1 #45] [DR-1.0.1 #143] Public header of module engine/tick:
// the clocks and the tick service (TA-1.0.1 §3, §4.4; TA-1.0.1.1 §4.4, AD-1-AD-3, AD-18). Game code
// includes it, so it needs nothing but <stdint.h>. The original's names and 16-bit widths (TA-1.0.1
// AD-7); the clocks count boundaries of host's port time (AD-3). #45: game_poll, hotkeys_set and
// hotkeys_call_handler start with SJ_TRACE_FN() (coding plan CP_45 D-8). #143: the in-world
// calendar's two subscriber lists (TA-1.0.1.6 §4.3, AD-4; coding plan CP_143 D-5), port-only.
#ifndef SJ_ENGINE_TICK_TICK_H
#define SJ_ENGINE_TICK_TICK_H

#include <stdint.h>

// [DR-1.0.1 #39] A screen's per-tick handler, the hotkey handler, and the pause box's form
// (gui_pause_box: the text, its colour, an offset).
typedef void (*TICK_HANDLER)(void);
typedef void (*HOTKEY_HANDLER)(void);
typedef void (*PauseBoxFn)(char *text, int16_t color, int16_t dx, int16_t dy);

// [DR-1.0.1 #39] The 100-Hz game clock (wraps at 65,536), the hotkeys hit in this poll (bit i:
// g_hotkeys[i]), a tick handled in this poll, ticks dropped while a GUI box is up, the hotkey
// codes.
extern uint16_t g_timer_ticks, g_hotkeys_hit;
extern uint8_t g_timer_ticked, g_timer_suspended;
extern int16_t g_hotkey_count, g_hotkeys[16];

// [DR-1.0.1 #39] Installs and enables the handler and restarts the clock at 1 (after a
// tick_update).
void timer_set_tick_handler(TICK_HANDLER handler);

// [DR-1.0.1 #39] Disables the handler: timer_run_ticks then polls a key and reports a tick.
void timer_disable_tick_handler(void);

// [DR-1.0.1 #39] Drops the ticks since they were last run (after a tick_update).
void timer_resync(void);

// [DR-1.0.1 #39] The tick dispatcher: the handler once per new tick (catch-up), with kbd_poll and
// mouse_idle_tick between; with no new tick it sleeps to the next 10-ms boundary.
void timer_run_ticks(void);

// [DR-1.0.1 #39] [DR-1.0.1 #45] The handler and at most 16 codes (a count clamped to 0-16, 0 for
// NULL keys). Starts with SJ_TRACE_FN().
void hotkeys_set(HOTKEY_HANDLER handler, int16_t count, const int16_t *keys);

// [DR-1.0.1 #39] [DR-1.0.1 #45] Calls the hotkey handler unless it is NULL. Starts with
// SJ_TRACE_FN().
void hotkeys_call_handler(void);

// [DR-1.0.1 #39] [DR-1.0.1 #45] The engine's poll: the idle sleep, timer_run_ticks, F10's pause,
// the hotkeys, Ctrl+Shift+Esc (proc_exit(2)), the hotkey handler. Starts with SJ_TRACE_FN().
void game_poll(void);

// [DR-1.0.1 #39] Polls until bios_ticks() has advanced by ticks, sleeping after a poll that waited
// on nothing.
void timer_wait_bios_ticks(uint16_t ticks);

// [DR-1.0.1 #39] The 18.2-Hz BIOS tick count of port time, with no midnight wrap (GD:PD-14).
uint32_t bios_ticks(void);

// [DR-1.0.1 #39] g_timer_ticks += the 10-ms boundaries passed since the last update.
void tick_update(void);

// [DR-1.0.1 #39] Sleeps until the next 10-ms boundary, then tick_update.
void tick_sleep_next_tick(void);

// [DR-1.0.1 #39] Sleeps until the next 1/70-s boundary (strictly after now), then tick_update.
void tick_wait_retrace(void);

// [DR-1.0.1 #39] The pause box F10 calls (process state); NULL restores the default, which ends
// the run with proc_fatal(FATAL_PORT, 0, "gui_pause_box") until C3 sets gui_pause_box.
void tick_set_pause_box(PauseBoxFn fn);

// [DR-1.0.1 #143] The in-world calendar's periods (TA-1.0.1 §4.4, seam 2; TA-1.0.1.6 §4.3): one
// subscriber list each. CALENDAR_PERIODS counts them and is no period. An update takes nothing and
// computes the time passed itself (AD-4).
typedef enum { CALENDAR_MINUTE, CALENDAR_DAY, CALENDAR_PERIODS } CalendarPeriod;
typedef void (*CalendarUpdate)(void);

// [DR-1.0.1 #143] Appends update to period's list, which holds at most 8. An update already in
// that list, or NULL, adds nothing; a ninth, or a period outside the enum (checked first, even with
// a NULL update), is proc_fatal(FATAL_PORT, 0, "tick_calendar_subscribe").
void tick_calendar_subscribe(CalendarPeriod period, CalendarUpdate update);

// [DR-1.0.1 #143] Calls period's updates at once, in subscription order. A run consumes nothing: it
// is an occasion, so every run calls every update. A period outside the enum is
// proc_fatal(FATAL_PORT, 0, "tick_calendar_run").
void tick_calendar_run(CalendarPeriod period);

// [DR-1.0.1 #39] [DR-1.0.1 #143] The program image: no tick crosses a switch; the pause box is
// kept; the calendar's lists are emptied, so they are per program (TA-1.0.1 §4.2 step 3).
void tick_reset(void);

#endif
