// [DR-1.0.1 #27] [DR-1.0.1 #39] [DR-1.0.1 #45] [DR-1.0.1 #143] [DR-1.0.1 #204] Module engine/tick
// (TA-1.0.1 §3, §4.4; TA-1.0.1.1 §4.4, AD-1-AD-3, AD-18; coding plan CP_39 D-1-D-7): the boundary
// clocks on host's port time (g_timer_ticks, bios_ticks, the 10-ms and 1/70-s waits) in place of
// AIL's timer and mel_timer_callback's clock, and the tick service of SJ_decomp src/common/timer.c
// and game_poll.c with TA §4.4's additions: tick_update before the clock is read or written, the
// sleeps, the pause hook and the program image tick_reset restores. game_poll, hotkeys_set and
// hotkeys_call_handler are layer game (TA-1.0.1 §4.1): SJ_TRACE_FN() is their first statement (#45,
// coding plan CP_45 D-8). #143: the in-world calendar's subscriber lists (TA-1.0.1.6 §4.3, AD-4;
// coding plan CP_143 D-1-D-4), port-only: no original function and no trace. #204: the suspended
// run's keyboard poll (TA-1.0.1.1 §4.4, AD-19; GD:PD-74; coding plan CP_204 D-1).
#include "engine/tick/tick.h"

#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #39] The clocks' constants (TA-1.0.1.1 §4.4 Clocks): a 100-Hz tick, the 70-Hz
// retrace, the BIOS tick of 65,536 PIT counts at 1,193,182 Hz, here per millisecond.
#define TICK_NS 10000000ULL
#define TICK_NS_PER_S 1000000000ULL
#define TICK_NS_PER_MS 1000000ULL
#define TICK_RETRACE_HZ 70ULL
#define TICK_PIT_HZ 1193182ULL
#define TICK_BIOS_PER_MS_DIVISOR 65536000ULL

// [DR-1.0.1 #39] [DR-1.0.1 #204] The original's constants (SJ_decomp src/common/timer.c,
// game_poll.c); TICK_IDLE_EVERY also sets the suspended poll's multiple (AD-19).
enum {
    TICK_HOTKEYS = 16,       /* g_hotkeys' words */
    TICK_RING = 50,          /* g_input_queue's records */
    TICK_KEY_TYPE = 6,       /* a key event */
    TICK_F10_CODE = -0x44,   /* F10's event code */
    TICK_ESC_CODE = 0x1B,    /* Esc's event code */
    TICK_SHIFT_MASK = 3,     /* either Shift */
    TICK_CTRL_MASK = 4,      /* Ctrl */
    TICK_PAUSE_COLOR = 0x0F, /* gui_pause_box's colour */
    TICK_POLL_EVERY = 10,    /* kbd_poll at catch-up iterations 0, 10, ... */
    TICK_IDLE_EVERY = 20,    /* mouse_idle_tick's and the suspended poll's multiple */
};

// [DR-1.0.1 #143] D-1: a calendar list's capacity (TA-1.0.1.6 §4.3).
enum { TICK_CALENDAR_MAX = 8 };

// [DR-1.0.1 #39] The public globals: the program image is 0 (SJ_decomp src/common/lib_init.c gives
// them no initializer).
uint16_t g_timer_ticks, g_hotkeys_hit;
uint8_t g_timer_ticked, g_timer_suspended;
int16_t g_hotkey_count, g_hotkeys[TICK_HOTKEYS];

// [DR-1.0.1 #39] D-1: the original's private globals, by their names (timer.c, game_poll.c).
static uint8_t g_timer_handler_enabled;
static uint16_t g_timer_last_tick;
static HOTKEY_HANDLER g_hotkey_handler;
static TICK_HANDLER g_timer_tick_handler;
static uint16_t g_timer_pending;
static uint16_t g_paused;
static char str_paused[10] = "PAUSED...";

// [DR-1.0.1 #39] D-1: port-only state. T_last, the port time of the last tick_update; the waits
// made (each sleep counts one; compared only for equality) and their count at the last game_poll's
// check (D-4); the pause hook, process state (AD-2).
static void tick_default_pause_box(char *text, int16_t color, int16_t dx, int16_t dy);
static uint64_t tick_last_ns;
static uint32_t tick_waits, tick_waits_seen;
static PauseBoxFn tick_pause_box = tick_default_pause_box;

// [DR-1.0.1 #143] D-1: port-only state. The calendar's lists, one per period, and their counts;
// the program image is both empty, the zero of static storage. Entries past a count are never read.
static CalendarUpdate tick_calendar_lists[CALENDAR_PERIODS][TICK_CALENDAR_MAX];
static int tick_calendar_counts[CALENDAR_PERIODS];

// ------------------------------------------------------------------------------------ the clocks

// [DR-1.0.1 #39] D-2: the 10-ms boundaries in (T_last, T], added mod 2^16 however many (GD:RL-6);
// none when T is behind T_last, which only a test's restart of virtual time makes. Replaces the
// clock part of mel_timer_callback (SJ CODE_18B4:0A59); its g_timer_ms and three unread counters
// are dropped: nothing reads them.
void tick_update(void)
{
    uint64_t now = host_time_ns();
    if (now >= tick_last_ns) {
        uint64_t passed = now / TICK_NS - tick_last_ns / TICK_NS;
        g_timer_ticks = (uint16_t)(g_timer_ticks + (passed & 0xFFFFu));
    }
    tick_last_ns = now;
}

// [DR-1.0.1 #39] D-2: floor(floor(T / 1 ms) * 1193182 / 65536000) in 64-bit arithmetic, with no
// midnight wrap (GD:PD-14). Replaces the BIOS tick count at 0040:006C.
uint32_t bios_ticks(void)
{
    uint64_t ms = host_time_ns() / TICK_NS_PER_MS;
    return (uint32_t)(ms * TICK_PIT_HZ / TICK_BIOS_PER_MS_DIVISOR);
}

// [DR-1.0.1 #39] D-2: one wait to the next 10-ms boundary (AD-3: a sleep, never a spin).
void tick_sleep_next_tick(void)
{
    uint64_t now = host_time_ns();
    tick_waits++;
    host_sleep_until_ns((now / TICK_NS + 1) * TICK_NS);
    tick_update();
}

// [DR-1.0.1 #39] D-2: one wait to the first retrace boundary floor(k * 10^9 / 70) strictly after
// T. k = floor(T * 70 / 10^9) + 1 is the least candidate; its floored boundary can equal T, and
// then the next one is taken.
void tick_wait_retrace(void)
{
    uint64_t now = host_time_ns();
    uint64_t k = now * TICK_RETRACE_HZ / TICK_NS_PER_S + 1;
    uint64_t at = k * TICK_NS_PER_S / TICK_RETRACE_HZ;
    if (at <= now) {
        k++;
        at = k * TICK_NS_PER_S / TICK_RETRACE_HZ;
    }
    tick_waits++;
    host_sleep_until_ns(at);
    tick_update();
}

// ------------------------------------------------------------------------------ the tick service

// [DR-1.0.1 #39] D-3: the clock read first, so the ticks before the call are the ones dropped.
// Original: SJ timer_resync (CODE_15A7:000E).
void timer_resync(void)
{
    tick_update();
    g_timer_last_tick = g_timer_ticks;
}

// [DR-1.0.1 #39] D-3: tick_update first, so the restart at 1 drops the ticks before it; then the
// original's writes. Original: SJ timer_set_tick_handler (CODE_15A7:001F).
void timer_set_tick_handler(TICK_HANDLER handler)
{
    tick_update();
    g_timer_tick_handler = handler;
    g_timer_handler_enabled = 1;
    g_timer_last_tick = 0;
    g_timer_ticks = 1;
    g_timer_suspended = 0;
    g_timer_pending = 0;
    g_timer_ticked = 0;
}

// [DR-1.0.1 #39] [DR-1.0.1 #45] D-3, AD-18: the original copied count words unchecked; here at most
// 16, a negative count or NULL keys as 0, and the codes past the count keep their values.
// SJ_TRACE_FN() is the first statement (CP_45 D-8). Original: SJ hotkeys_set (CODE_15A7:0058).
void hotkeys_set(HOTKEY_HANDLER handler, int16_t count, const int16_t *keys)
{
    SJ_TRACE_FN();
    int16_t n = (int16_t)(keys == NULL || count < 0 ? 0
                          : count > TICK_HOTKEYS    ? TICK_HOTKEYS
                                                    : count);
    g_hotkey_count = n;
    g_hotkey_handler = handler;
    for (int16_t i = 0; i < n; i++) {
        g_hotkeys[i] = keys[i];
    }
}

// [DR-1.0.1 #39] [DR-1.0.1 #45] D-3. SJ_TRACE_FN() is the first statement (CP_45 D-8). Original:
// SJ hotkeys_call_handler (CODE_15A7:008A).
void hotkeys_call_handler(void)
{
    SJ_TRACE_FN();
    if (g_hotkey_handler != NULL) {
        g_hotkey_handler();
    }
}

// [DR-1.0.1 #39] D-3. Original: SJ timer_disable_tick_handler (CODE_15A7:009C).
void timer_disable_tick_handler(void) { g_timer_handler_enabled = 0; }

// [DR-1.0.1 #39] D-3: the original tests (int16_t)i % 10 == 0, a signed 16-bit IDIV: from
// i = 32,768 the counter reads i - 65,536, so the remainder is 0 at i = 6 (mod 10) there. The
// signed value is formed without an implementation-defined conversion (CODE_GUIDELINE §Data).
static int tick_signed_remainder(uint16_t i, int divisor)
{
    int32_t value = i < 0x8000u ? (int32_t)i : (int32_t)i - 0x10000;
    return (int)(value % divisor);
}

// [DR-1.0.1 #39] [DR-1.0.1 #204] D-3: timer.c step for step, with TA-1.0.1.1 §4.4's additions:
// tick_update first on every path, and with the handler enabled and no new tick, the sleep to the
// next boundary (the original returned at once and its caller spun). pending, ticked and
// g_timer_ticks are read each iteration: the handler may poll (ending the loop) or reach a wait
// (moving the clock). #204 (AD-19, GD:PD-74; coding plan CP_204 D-1): the suspended branch polls
// when its dropped run holds a multiple of 20, not only when it ends on one. Original: SJ
// timer_run_ticks (CODE_15A7:00A6).
void timer_run_ticks(void)
{
    tick_update();
    if (g_timer_handler_enabled == 0) {
        kbd_poll();
        g_timer_ticked = 1;
        return;
    }
    g_timer_ticked = 0;
    if (g_timer_ticks == g_timer_last_tick) {
        tick_sleep_next_tick();
        return;
    }
    if (g_timer_suspended != 0) {
        // A modal box is up: the ticks are dropped, not caught up. [DR-1.0.1 #204] kbd_poll once
        // when the dropped run (last, ticks] holds a multiple of 20 (TA-1.0.1.1 §4.4, AD-19;
        // GD:PD-74): ticks % 20 < run, the run its 16-bit difference, so a run across the wrap
        // counts too. The original's ticks % 20 == 0 is the case of a run ending on the multiple;
        // under the port's lock of seven retraces to ten ticks a pass could miss every multiple.
        uint16_t run = (uint16_t)(g_timer_ticks - g_timer_last_tick);
        g_timer_pending = 0;
        g_timer_ticked = 1;
        if (g_timer_ticks % TICK_IDLE_EVERY < run) {
            kbd_poll();
        }
        g_timer_last_tick = g_timer_ticks;
        return;
    }
    // Wrap-safe: the 16-bit difference.
    g_timer_pending = (uint16_t)(g_timer_ticks - g_timer_last_tick);
    for (uint16_t i = 0; i < g_timer_pending && g_timer_ticked == 0; i++) {
        g_timer_tick_handler();
        if (tick_signed_remainder(i, TICK_POLL_EVERY) == 0) {
            kbd_poll();
        }
        if (g_timer_ticks % TICK_IDLE_EVERY == 0) {
            mouse_idle_tick();
        }
    }
    g_timer_last_tick = g_timer_ticks;
    g_timer_ticked = 1;
}

// --------------------------------------------------------------------------------- game_poll

// [DR-1.0.1 #39] D-6, AD-2: the pause box until C3 sets gui_pause_box (TA-1.0.1 §4.1's stub).
static void tick_default_pause_box(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    proc_fatal(FATAL_PORT, 0, "gui_pause_box");
}

// [DR-1.0.1 #39] [DR-1.0.1 #45] D-4: (1) AD-3's idle sleep: with no handler enabled and no wait
// since the previous game_poll's check (a wait inside that call, a hotkey handler's or the pause
// box's, or one after it), a sleep to the next 10-ms boundary, so a loop that polls without
// presenting passes time; (2) game_poll.c as written: timer_run_ticks; while paused only kbd_poll
// (a pause box that called game_poll would loop here, as the original: CP_39 R-3); F10: the pause
// hook between g_paused set and cleared, then timer_resync; a bit per hotkey found; Ctrl+Shift+Esc
// in any of the 50 records, read or not: proc_exit(2); the hotkey handler. SJ_TRACE_FN() is the
// first statement (CP_45 D-8). Original: SJ game_poll (CODE_0803:0005).
void game_poll(void)
{
    SJ_TRACE_FN();
    if (g_timer_handler_enabled == 0 && tick_waits == tick_waits_seen) {
        tick_sleep_next_tick();
    }
    tick_waits_seen = tick_waits;
    timer_run_ticks();
    g_hotkeys_hit = 0;
    for (;;) {
        if (g_paused != 0) {
            kbd_poll();
        }
        if (g_paused == 0) {
            if (input_find_event(1, TICK_KEY_TYPE, TICK_F10_CODE) != 0) {
                g_paused = 1;
                tick_pause_box(str_paused, TICK_PAUSE_COLOR, 0, 0);
                g_paused = 0;
                timer_resync();
            }
            uint16_t bit = 1;
            for (uint16_t i = 0; i < (uint16_t)g_hotkey_count; i++) {
                if (input_find_event(1, TICK_KEY_TYPE, g_hotkeys[i]) != 0) {
                    g_hotkeys_hit = (uint16_t)(g_hotkeys_hit | bit);
                }
                bit = (uint16_t)(bit << 1);
            }
            for (int i = 0; i < TICK_RING; i++) {
                const INPUT_EVENT *ev = &g_input_queue[i];
                uint16_t shift = (uint16_t)ev->shift;
                if (ev->type == TICK_KEY_TYPE && ev->code == TICK_ESC_CODE &&
                    (shift & TICK_SHIFT_MASK) != 0 && (shift & TICK_CTRL_MASK) != 0) {
                    proc_exit(2);
                }
            }
        }
        if (g_paused == 0) {
            if (g_hotkeys_hit != 0) {
                hotkeys_call_handler();
            }
            return;
        }
    }
}

// [DR-1.0.1 #39] D-5: the original polled while the BIOS count had advanced by less than ticks and
// ended at a midnight rollover, which port time does not have (GD:PD-14). A poll that waited on
// nothing is followed by a sleep to the next 10-ms boundary (AD-3). Original: SJ
// timer_wait_bios_ticks (CODE_0803:00F5).
void timer_wait_bios_ticks(uint16_t ticks)
{
    uint32_t start = bios_ticks();
    while ((uint32_t)(bios_ticks() - start) < ticks) {
        uint32_t waits = tick_waits;
        game_poll();
        if (tick_waits == waits) {
            tick_sleep_next_tick();
        }
    }
}

// --------------------------------------------------------------------------------- the calendar

// [DR-1.0.1 #143] D-1: the period as a list index; a period outside the enum is FATAL_PORT naming
// the caller (TA-1.0.1 §4.10). The unsigned comparison rejects -1 whatever integer type the
// compiler gives the enum.
static int tick_calendar_index(CalendarPeriod period, const char *caller)
{
    if ((unsigned)period >= (unsigned)CALENDAR_PERIODS) {
        proc_fatal(FATAL_PORT, 0, caller);
    }
    return (int)period;
}

// [DR-1.0.1 #143] D-2: the period first (a bad one names no list, so it is fatal even with a NULL
// update); then events_subscribe's order: NULL and a repeat return before the capacity test, so
// neither is ever a ninth, even in a full list.
void tick_calendar_subscribe(CalendarPeriod period, CalendarUpdate update)
{
    int p = tick_calendar_index(period, "tick_calendar_subscribe");
    if (update == NULL) {
        return;
    }
    for (int i = 0; i < tick_calendar_counts[p]; i++) {
        if (tick_calendar_lists[p][i] == update) {
            return;
        }
    }
    if (tick_calendar_counts[p] == TICK_CALENDAR_MAX) {
        proc_fatal(FATAL_PORT, 0, "tick_calendar_subscribe");
    }
    tick_calendar_lists[p][tick_calendar_counts[p]] = update;
    tick_calendar_counts[p]++;
}

// [DR-1.0.1 #143] D-3: every update of the period, at once, in subscription order; nothing is
// consumed. The count is read on every iteration (CP_143 R-1).
void tick_calendar_run(CalendarPeriod period)
{
    int p = tick_calendar_index(period, "tick_calendar_run");
    for (int i = 0; i < tick_calendar_counts[p]; i++) {
        tick_calendar_lists[p][i]();
    }
}

// -------------------------------------------------------------------------- hook and reset

// [DR-1.0.1 #39] D-6: process state; NULL restores the default.
void tick_set_pause_box(PauseBoxFn fn)
{
    tick_pause_box = fn != NULL ? fn : tick_default_pause_box;
}

// [DR-1.0.1 #39] [DR-1.0.1 #143] D-7: T_last = now, so no tick crosses a switch; the program image
// (every global 0, no handler) with g_paused cleared, which a longjmp out of the pause hook leaves
// set, and the wait count, so a program's first game_poll without a handler sleeps. The pause hook
// stays. #143 (CP_143 D-4): both calendar lists emptied (their counts 0).
void tick_reset(void)
{
    // [DR-1.0.1 #143]
    for (int p = 0; p < CALENDAR_PERIODS; p++) {
        tick_calendar_counts[p] = 0;
    }
    tick_last_ns = host_time_ns();
    g_timer_ticks = 0;
    g_hotkeys_hit = 0;
    g_timer_ticked = 0;
    g_timer_suspended = 0;
    g_hotkey_count = 0;
    for (int i = 0; i < TICK_HOTKEYS; i++) {
        g_hotkeys[i] = 0;
    }
    g_timer_handler_enabled = 0;
    g_timer_last_tick = 0;
    g_hotkey_handler = NULL;
    g_timer_tick_handler = NULL;
    g_timer_pending = 0;
    g_paused = 0;
    tick_waits = 0;
    tick_waits_seen = 0;
}
