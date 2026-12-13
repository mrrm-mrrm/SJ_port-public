// [DR-1.0.1 #39] tick.service (TA-1.0.1.1 §4.4, §8; coding plan CP_39 §4, D-10): the clocks on
// port time, GD:RL-6's 16-bit wraps, GD:PD-14's BIOS count, and the tick service of SJ_decomp
// src/common/timer.c and game_poll.c with TA §4.4's additions, all in virtual time. The test sees
// only public state: engine/tick's globals; the waits through virtual time's observer (one call
// per wait, recording the time; the test's own advances are not counted); kbd_poll through the
// ring's records of pushed key taps; mouse_idle_tick through g_mouse_activity; game_poll's calls
// through a hotkey whose handler counts them; exits through a landing (proc_begin_dispatch in a
// helper's frame, then proc_next and proc_last_fatal). Expected values are literals worked out from
// the TA and the original, never computed from tick.c. Cases run in file order: pause_default
// leaves g_paused set by its longjmp, and the next case's tick_reset must clear it (CP_39 R-7).
//
// [DR-1.0.1 #204] The suspended run's keyboard poll (TA-1.0.1.1 §4.4, §8, AD-19; GD:PD-74, AC-30;
// coding plan CP_204 §4): suspended's SR rows set the dropped run directly and check the poll made
// exactly when the run holds a multiple of 20 ticks, at most once a call, across the 16-bit wrap;
// suspended_phases sweeps §8's requester passes (1, 2, 5 and 13 retraces) over 100 start phases,
// each key read in the first pass whose count reaches its multiple of 20. Its anchors come from
// §4.4's clock formulas (tmp/plan204/sweep.py), not from tick.c.

// main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/tick/tick.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/proc/proc.h"
#include "host/host.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define MS 1000000ULL
#define SEC 1000000000ULL

// ORACLE BEGIN: the original's constants these cases use (SJ_decomp src/common/game_poll.c,
// timer.c), checked against those sources by tmp/oracle/cp39/check_tick.py.
#define ORACLE_F10_CODE (-0x44) /* input_find_event('\x01','\x06',-0x44) */
#define ORACLE_KEY_TYPE 6       /* the key event's type */
#define ORACLE_PAUSE_COLOR 0x0F /* gui_pause_box(str_paused,0xf,0,0) */
#define ORACLE_PAUSE_DX 0
#define ORACLE_PAUSE_DY 0
#define ORACLE_PAUSED "PAUSED..." /* str_paused */
#define ORACLE_ESC_CODE 0x1B      /* Ctrl+Shift+Esc: code 0x1b */
#define ORACLE_SHIFT_MASK 3       /* & 3: either Shift */
#define ORACLE_CTRL_MASK 4        /* & 4: Ctrl */
#define ORACLE_EXIT_CODE 2        /* exit(2) */
#define ORACLE_POLL_EVERY 10      /* (int16_t)uVar1 % 10 */
#define ORACLE_IDLE_EVERY 20      /* g_timer_ticks % 0x14 */
#define ORACLE_SET_TICKS 1        /* timer_set_tick_handler: g_timer_ticks = 1 */
#define ORACLE_SET_LAST 0         /* g_timer_last_tick = 0 */
// ORACLE END

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------- waits and advances

static uint32_t waits;        // observer calls from the code under test
static uint64_t last_wait_ns; // the time of the last one
static bool advancing;        // the test's own advance: not a wait

static void observe(uint64_t now_ns, void *ctx)
{
    (void)ctx;
    if (!advancing) {
        waits++;
        last_wait_ns = now_ns;
    }
}

static void advance_to(uint64_t t)
{
    advancing = true;
    host_advance_to_ns(t);
    advancing = false;
}

static void advance_by(uint64_t d) { advance_to(host_time_ns() + d); }

// ------------------------------------------------------------------------ handlers and records

static uint32_t calls;           // tick handler calls
static uint32_t hotkey_calls;    // hotkey handler calls
static uint16_t hotkey_hit_seen; // g_hotkeys_hit as the hotkey handler read it
static bool hotkey_waits;        // the hotkey handler waits for a retrace
static int rearm_slot = -1;      // the hotkey handler writes its record back there (-1: no)
static int16_t rearm_code;

static void put_record(int slot, int16_t type, int16_t code, uint16_t shift)
{
    INPUT_EVENT *ev = &g_input_queue[slot];
    memset(ev, 0, sizeof *ev);
    ev->type = type;
    ev->code = code;
    ev->shift = (int16_t)shift;
}

static void count_tick(void) { calls++; }

static void ticking_tick(void)
{
    calls++;
    g_timer_ticked = 7; // as OTC's combat_tick_handler
}

// A handler that reaches a wait once (as one that presents waits on the retrace):
// the clock moves during the catch-up.
static bool sleep_once; // the next call sleeps to the next 10-ms boundary

static void sleeping_tick(void)
{
    calls++;
    if (sleep_once) {
        sleep_once = false;
        tick_sleep_next_tick();
    }
}

static void hotkey_handler(void)
{
    hotkey_calls++;
    hotkey_hit_seen = g_hotkeys_hit;
    if (hotkey_waits) {
        tick_wait_retrace();
    }
    if (rearm_slot >= 0) {
        put_record(rearm_slot, ORACLE_KEY_TYPE, rearm_code, 0);
    }
}

// A hotkey that hits at every game_poll: its handler counts the polls and writes the record back.
static void rearming_hotkey(int16_t code, bool waits_retrace)
{
    static int16_t key[1];
    key[0] = code;
    hotkeys_set(hotkey_handler, 1, key);
    rearm_slot = 5;
    rearm_code = code;
    hotkey_waits = waits_retrace;
    put_record(rearm_slot, ORACLE_KEY_TYPE, code, 0);
}

// One tap of a key into host's queue: kbd_poll's next pump moves it into the BIOS buffer.
static void push_tap(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    host_push_input(&make);
    host_push_input(&brk);
}

// The catch-up's kbd_poll seen from the handler: at call c a record in the ring means the poll
// after call c - 1; the handler then empties the ring and queues the next tap. After the run the
// caller checks the last iteration (finish_polls).
enum { MAX_POLLS = 4000, TAP = 0x1E, TAP_CODE = 0x61 };
// [DR-1.0.1 #204] A second key, b (input.keyboard's table), told apart from a by its code.
enum { TAP_B = 0x30, TAP_B_CODE = 0x62 };
static uint32_t poll_at[MAX_POLLS];
static uint32_t polls;

static void record_poll(uint32_t iteration)
{
    if (polls < MAX_POLLS) {
        poll_at[polls] = iteration;
    }
    polls++;
}

static void polling_tick(void)
{
    bool polled = g_input_count > 0;
    if (polled && calls > 0) {
        record_poll(calls - 1);
    }
    if (calls == 0 || polled) {
        input_flush();
        push_tap(TAP);
    }
    calls++;
}

static void finish_polls(void)
{
    if (g_input_count > 0 && calls > 0) {
        record_poll(calls - 1);
    }
}

// The pause box's stand-in: records its arguments, and a second passes on the screen.
static uint32_t pause_calls;
static char pause_text[16];
static int16_t pause_color, pause_dx, pause_dy;

static void stand_in_pause(char *text, int16_t color, int16_t dx, int16_t dy)
{
    pause_calls++;
    snprintf(pause_text, sizeof pause_text, "%s", text != NULL ? text : "(null)");
    pause_color = color;
    pause_dx = dx;
    pause_dy = dy;
    advance_by(1 * SEC);
}

// ---------------------------------------------------------------------------- the landing

// Runs fn inside a dispatch with a landing in this frame: true when proc_exit or proc_fatal landed
// there, with the exit code in *code.
static bool run_landed(void (*fn)(void), int *code)
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        *code = proc_next()->exit_code;
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// ------------------------------------------------------------------------------- the start

static void zero_counters(void)
{
    waits = 0;
    last_wait_ns = 0;
    calls = 0;
    hotkey_calls = 0;
    hotkey_hit_seen = 0;
    hotkey_waits = false;
    sleep_once = false;
    rearm_slot = -1;
    polls = 0;
    pause_calls = 0;
    pause_text[0] = '\0';
    pause_color = pause_dx = pause_dy = -1;
}

// Virtual time again from 0 (then t), the program image, the counters 0.
static void restart_at(uint64_t t)
{
    advancing = false;
    host_use_virtual_time(&clock_1993, observe, NULL);
    advance_to(t);
    tick_reset();
    zero_counters();
}

// Host up in virtual time with its queue empty, the BIOS state as first created with Num Lock,
// engine/input's image and an empty ring, no shutdown handler, the stand-in pause box,
// engine/tick's image at time 0.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    advancing = false;
    host_use_virtual_time(&clock_1993, observe, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_test_observe(NULL, NULL);
    input_test_bios_init(0x20);
    input_reset();
    input_init();
    shutdown_init();
    tick_set_pause_box(stand_in_pause);
    tick_reset();
    zero_counters();
    return true;
}

// -------------------------------------------------------------------------------- the clocks

UTEST(service, clocks)
{
    ASSERT_TRUE(start());
    // tick_update counts the boundaries in (T_last, T]: (5 ms, 14 ms] holds 10 ms.
    advance_to(5 * MS);
    tick_update();
    ASSERT_EQ(g_timer_ticks, 0);
    advance_to(14 * MS);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 1);

    // bios_ticks: floor(floor(T / 1 ms) * 1193182 / 65536000).
    advance_to(54999999ULL);
    EXPECT_EQ(bios_ticks(), 0u);
    advance_to(55 * MS);
    EXPECT_EQ(bios_ticks(), 1u);
    advance_to(1 * SEC);
    EXPECT_EQ(bios_ticks(), 18u);
    advance_to(60 * SEC);
    EXPECT_EQ(bios_ticks(), 1092u);

    // tick_sleep_next_tick: one wait to the next 10-ms boundary, then tick_update.
    static const uint64_t sleep_from[3] = {0, 10 * MS, 15 * MS};
    static const uint64_t sleep_to[3] = {10 * MS, 20 * MS, 20 * MS};
    for (int i = 0; i < 3; i++) {
        restart_at(sleep_from[i]);
        tick_sleep_next_tick();
        EXPECT_EQ(waits, 1u);
        EXPECT_EQ(last_wait_ns, sleep_to[i]);
        EXPECT_EQ(host_time_ns(), sleep_to[i]);
        EXPECT_EQ(g_timer_ticks, 1);
    }

    // tick_wait_retrace: one wait to the first floor(k * 10^9 / 70) strictly after T.
    static const uint64_t retrace_from[4] = {0, 14285714ULL, 99999999ULL, 100000000ULL};
    static const uint64_t retrace_to[4] = {14285714ULL, 28571428ULL, 100000000ULL, 114285714ULL};
    static const uint16_t retrace_ticks[4] = {1, 1, 1, 1};
    for (int i = 0; i < 4; i++) {
        restart_at(retrace_from[i]);
        tick_wait_retrace();
        EXPECT_EQ(waits, 1u);
        EXPECT_EQ(last_wait_ns, retrace_to[i]);
        EXPECT_EQ(g_timer_ticks, retrace_ticks[i]);
    }

    // Rates: 63 retraces end at 0.9 s (a fade), 70 at 1 s with 100 ticks.
    restart_at(0);
    for (int i = 0; i < 63; i++) {
        tick_wait_retrace();
    }
    EXPECT_EQ(host_time_ns(), 900000000ULL);
    for (int i = 63; i < 70; i++) {
        tick_wait_retrace();
    }
    EXPECT_EQ(host_time_ns(), 1000000000ULL);
    EXPECT_EQ(g_timer_ticks, 100);
    EXPECT_EQ(waits, 70u);

    // 1 s and 60 s of 10-ms sleeps.
    restart_at(0);
    for (int i = 0; i < 100; i++) {
        tick_sleep_next_tick();
    }
    EXPECT_EQ(host_time_ns(), 1 * SEC);
    EXPECT_EQ(g_timer_ticks, 100);
    for (int i = 100; i < 6000; i++) {
        tick_sleep_next_tick();
    }
    EXPECT_EQ(host_time_ns(), 60 * SEC);
    EXPECT_EQ(g_timer_ticks, 6000);
    EXPECT_EQ(waits, 6000u);

    // A restart of virtual time puts T behind T_last: nothing added, then counting from there.
    restart_at(0);
    advance_to(50 * MS);
    tick_update();
    ASSERT_EQ(g_timer_ticks, 5);
    host_use_virtual_time(&clock_1993, observe, NULL);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 5);
    advance_to(10 * MS);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 6);
}

UTEST(service, wrap)
{
    // GD:RL-6: the 16-bit clock wraps at 65,536, however many ticks one update adds.
    ASSERT_TRUE(start());
    advance_to(655350 * MS);
    tick_update();
    ASSERT_EQ(g_timer_ticks, 65535);
    advance_by(10 * MS);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 0);

    restart_at(0);
    advance_to(655360ULL * SEC); // 65,536,000 ticks in one update
    tick_update();
    EXPECT_EQ(g_timer_ticks, 0);
    advance_by(10 * MS);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 1);

    // timer_run_ticks' pending is the 16-bit difference: from 65,530 to 4 is 10 ticks.
    timer_set_tick_handler(count_tick);
    timer_run_ticks();
    ASSERT_EQ(calls, 1u);
    tick_update();
    g_timer_ticks = 65530;
    timer_resync();
    advance_by(100 * MS);
    calls = 0;
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticks, 4);
    EXPECT_EQ(calls, 10u);
    EXPECT_EQ(g_timer_ticked, 1);
}

UTEST(service, bios_no_midnight)
{
    // GD:PD-14: the count runs on past 0x1800B0 = 1,573,040, where the BIOS wrapped at midnight.
    ASSERT_TRUE(start());
    advance_to(86400ULL * SEC);
    EXPECT_EQ(bios_ticks(), 1573042u);
    advance_to(90000ULL * SEC);
    EXPECT_EQ(bios_ticks(), 1638586u);
}

// --------------------------------------------------------------------------- timer_run_ticks

UTEST(service, set_handler)
{
    // At 35 ms with no update since tick_reset: the set's own tick_update drops the 3 ticks.
    ASSERT_TRUE(start());
    advance_to(35 * MS);
    g_timer_suspended = 1;
    g_timer_ticked = 1;
    timer_set_tick_handler(count_tick);
    EXPECT_EQ(g_timer_ticks, ORACLE_SET_TICKS);
    EXPECT_EQ(g_timer_ticked, 0);
    EXPECT_EQ(g_timer_suspended, 0);
    // g_timer_last_tick 0: one tick pending at once.
    timer_run_ticks();
    EXPECT_EQ(calls, (uint32_t)(ORACLE_SET_TICKS - ORACLE_SET_LAST));
    EXPECT_EQ(g_timer_ticked, 1);
    EXPECT_EQ(waits, 0u);
    // No new tick: a sleep to the next boundary, nothing run, ticked 0.
    timer_run_ticks();
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(g_timer_ticked, 0);
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(last_wait_ns, 40 * MS);
    EXPECT_EQ(g_timer_ticks, 2);
    timer_run_ticks();
    EXPECT_EQ(calls, 2u);
    EXPECT_EQ(g_timer_ticked, 1);
    EXPECT_EQ(waits, 1u);
}

UTEST(service, catch_up)
{
    // 25 ticks pending: 25 calls, kbd_poll after calls 0, 10 and 20.
    ASSERT_TRUE(start());
    timer_set_tick_handler(polling_tick);
    advance_to(240 * MS);
    timer_run_ticks();
    finish_polls();
    EXPECT_EQ(calls, 25u);
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(polls, 3u);
    EXPECT_EQ(poll_at[0], 0u);
    EXPECT_EQ(poll_at[1], (uint32_t)ORACLE_POLL_EVERY);
    EXPECT_EQ(poll_at[2], 2u * ORACLE_POLL_EVERY);

    // mouse_idle_tick once per handled tick while g_timer_ticks % 20 == 0.
    input_flush();
    timer_set_tick_handler(count_tick);
    calls = 0;
    timer_run_ticks();
    ASSERT_EQ(calls, 1u);
    ASSERT_EQ(g_timer_ticks, 1);
    g_mouse_activity = 1;
    advance_by(390 * MS); // 39 ticks: the clock reads 40 = 2 * 20 through the whole run
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticks, 2 * ORACLE_IDLE_EVERY);
    EXPECT_EQ(calls, 40u);
    EXPECT_EQ(g_mouse_activity, 40);
    advance_by(10 * MS);
    timer_run_ticks();
    EXPECT_EQ(calls, 41u);
    EXPECT_EQ(g_mouse_activity, 40);

    // The clock read at each iteration: from a fresh set and its first run (ticks 1,
    // at 640 ms), 38 ticks pending with the clock at 39; the first call sleeps to 1,030 ms, which
    // takes it to 40, so every one of the 38 iterations finds a multiple of 20.
    timer_set_tick_handler(sleeping_tick);
    calls = 0;
    timer_run_ticks();
    ASSERT_EQ(calls, 1u);
    ASSERT_EQ(g_timer_ticks, 1);
    g_mouse_activity = 1;
    advance_by(380 * MS);
    sleep_once = true;
    waits = 0;
    timer_run_ticks();
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(last_wait_ns, 1030 * MS);
    EXPECT_EQ(calls, 39u);
    EXPECT_EQ(g_timer_ticks, 2 * ORACLE_IDLE_EVERY);
    EXPECT_EQ(g_mouse_activity, 39);
    // [DR-1.0.1 #42] #39's review cycle 2, note 1 (CP_42 D-7): the last tick is the clock as the
    // loop left it (40, after the handler's sleep), not as it stood before (39), so the next run
    // finds no new tick and sleeps.
    waits = 0;
    timer_run_ticks();
    EXPECT_EQ(calls, 39u);
    EXPECT_EQ(waits, 1u);
}

UTEST(service, catch_up_signed)
{
    // The original's remainder is a signed 16-bit IDIV: from call 32,768 the counter reads
    // i - 65,536, so kbd_poll comes after calls 32,776, 32,786 and 32,796.
    ASSERT_TRUE(start());
    timer_set_tick_handler(polling_tick);
    advance_to(327990 * MS); // 32,799 ticks: 32,800 pending
    timer_run_ticks();
    finish_polls();
    ASSERT_EQ(calls, 32800u);
    ASSERT_EQ(polls, 3280u);
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < 3277; i++) {
        wrong += poll_at[i] != i * ORACLE_POLL_EVERY;
    }
    EXPECT_EQ(wrong, 0u);
    EXPECT_EQ(poll_at[3276], 32760u);
    EXPECT_EQ(poll_at[3277], 32776u);
    EXPECT_EQ(poll_at[3278], 32786u);
    EXPECT_EQ(poll_at[3279], 32796u);
}

UTEST(service, handler_ticked)
{
    // A handler that sets g_timer_ticked ends the catch-up: the other ticks are dropped.
    ASSERT_TRUE(start());
    timer_set_tick_handler(ticking_tick);
    advance_to(40 * MS);
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticks, 5);
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(g_timer_ticked, 1);
    timer_run_ticks();
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(g_timer_ticked, 0);
    EXPECT_EQ(waits, 1u);
}

// [DR-1.0.1 #204] The ring and the BIOS buffer emptied, then taps keys queued: a, then b.
static void queue_taps(int taps)
{
    input_flush();
    if (taps > 0) {
        push_tap(TAP);
    }
    if (taps > 1) {
        push_tap(TAP_B);
    }
}

// [DR-1.0.1 #204] One timer_run_ticks after a run of n ticks from last (service.wrap's pattern: the
// resync's update adds nothing, and n 10-ms steps cross exactly n boundaries).
static void run_from(uint16_t last, uint16_t n)
{
    tick_update();
    g_timer_ticks = last;
    timer_resync();
    advance_by((uint64_t)n * 10 * MS);
    timer_run_ticks();
}

UTEST(service, suspended)
{
    ASSERT_TRUE(start());
    timer_set_tick_handler(count_tick);
    timer_run_ticks();
    ASSERT_EQ(calls, 1u);
    // Suspended (a modal box up): the ticks are dropped, not caught up.
    g_timer_suspended = 1;
    advance_by(70 * MS);
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticks, 8);
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(g_timer_ticked, 1);
    EXPECT_EQ(waits, 0u);

    // [DR-1.0.1 #204] kbd_poll once when the dropped run (last, ticks] holds a multiple of 20
    // (TA-1.0.1.1 §4.4, AD-19; CP_204 §4's SR rows): g_timer_ticks % 20 < run. The original's
    // g_timer_ticks % 20 == 0 is the run ending on the multiple (SR-1, SR-9).
    static const struct {
        const char *row;
        uint16_t last, run;
        int taps;
        uint16_t ticks; // after the run
        int16_t count;  // records moved into the ring (a's, the first queued)
    } rows[11] = {
        {"SR-1", 35, 5, 1, 40, 1},         // ends on a multiple
        {"SR-2", 19, 6, 1, 25, 1},         // holds 20; 25 % 20 = 5 = run - 1
        {"SR-3", 20, 5, 1, 25, 0},         // starts on 20; 5 = run
        {"SR-4", 41, 4, 1, 45, 0},         // holds none
        {"SR-5", 40, 19, 1, 59, 0},        // 19 ticks from a multiple: none
        {"SR-6", 41, 20, 1, 61, 1},        // 20 ticks always hold one
        {"SR-8", 65530, 10, 1, 4, 1},      // across the wrap (holds 0)
        {"SR-9", 65535, 1, 1, 0, 1},       // ends on 0 at the wrap
        {"SR-10", 65520, 15, 1, 65535, 0}, // 65,521-65,535 hold none
        {"SR-11", 65519, 2, 1, 65521, 1},  // holds 65,520
        {"SR-12", 65000, 600, 2, 64, 1},   // long, across the wrap: a alone
    };
    for (int i = 0; i < 11; i++) {
        printf("%s\n", rows[i].row);
        queue_taps(rows[i].taps);
        run_from(rows[i].last, rows[i].run);
        EXPECT_EQ(g_timer_ticks, rows[i].ticks);
        EXPECT_EQ(g_timer_ticked, 1);
        EXPECT_EQ(calls, 1u);
        EXPECT_EQ(g_input_count, rows[i].count);
        if (rows[i].count == 1) {
            EXPECT_EQ(g_input_queue[0].type, ORACLE_KEY_TYPE);
            EXPECT_EQ(g_input_queue[0].code, TAP_CODE);
        }
    }

    // SR-7: at most one poll a call. 19 -> 40 (21) holds two multiples: a alone, b waits in the
    // BIOS buffer; then 40 -> 60 (20) moves b.
    queue_taps(2);
    run_from(19, 21);
    EXPECT_EQ(g_timer_ticks, 2 * ORACLE_IDLE_EVERY);
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(g_input_count, 1);
    EXPECT_EQ(g_input_queue[0].type, ORACLE_KEY_TYPE);
    EXPECT_EQ(g_input_queue[0].code, TAP_CODE);
    run_from(40, 20);
    EXPECT_EQ(g_timer_ticks, 3 * ORACLE_IDLE_EVERY);
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(g_input_count, 2);
    EXPECT_EQ(g_input_queue[1].type, ORACLE_KEY_TYPE);
    EXPECT_EQ(g_input_queue[1].code, TAP_B_CODE);
    EXPECT_EQ(calls, 1u);

    // SR-13: 40 -> 40, no new tick: the sleep to the next boundary, no poll, ticked 0.
    queue_taps(1);
    waits = 0;
    tick_update();
    g_timer_ticks = 2 * ORACLE_IDLE_EVERY;
    timer_resync();
    timer_run_ticks();
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(g_timer_ticks, 41);
    EXPECT_EQ(g_timer_ticked, 0);
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(calls, 1u);
    // The next call drops the slept tick, 40 -> 41 (1), which holds no multiple: still no poll.
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticks, 41);
    EXPECT_EQ(g_timer_ticked, 1);
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(calls, 1u);

    // Resumed: only the ticks after the last suspended run.
    g_timer_suspended = 0;
    advance_by(20 * MS);
    timer_run_ticks();
    EXPECT_EQ(calls, 3u);
}

// [DR-1.0.1 #204] One start of suspended_phases' walk (CP_204 D-3): per key (a, b) the pass it was
// read in and the count then, and the first pass whose count reaches 20 and 40 (-1: none); reads
// other than a then b; the tick handler's calls.
typedef struct {
    int read_pass[2], read_count[2], first_pass[2];
    int extra;
    uint32_t handler_calls;
} PhaseWalk;

// The requester's pass as TA-1.0.1.1 §8 models it (SJ_decomp src/sf3/OVL16.c filereq_run): from a
// restart at m ms, with the handler set and the timer suspended, game_poll until a tick is
// reported, the count, one input_get, then n retraces; the walk ends after the first pass whose
// count is 40 or more (a guard of 200 passes).
static void walk_phase(int n, int m, PhaseWalk *w)
{
    static const int16_t codes[2] = {TAP_CODE, TAP_B_CODE};
    restart_at((uint64_t)m * MS);
    input_flush();
    timer_set_tick_handler(count_tick);
    g_timer_suspended = 1;
    push_tap(TAP);
    push_tap(TAP_B);
    int reads = 0;
    w->extra = 0;
    for (int k = 0; k < 2; k++) {
        w->read_pass[k] = w->read_count[k] = w->first_pass[k] = -1;
    }
    for (int pass = 0; pass < 200; pass++) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        int count = g_timer_ticks;
        for (int k = 0; k < 2; k++) {
            if (w->first_pass[k] < 0 && count >= (k + 1) * ORACLE_IDLE_EVERY) {
                w->first_pass[k] = pass;
            }
        }
        INPUT_EVENT ev;
        if (input_get(&ev) != 0) {
            if (reads < 2 && ev.type == ORACLE_KEY_TYPE && ev.code == codes[reads]) {
                w->read_pass[reads] = pass;
                w->read_count[reads] = count;
            } else {
                w->extra++;
            }
            reads++;
        }
        if (count >= 2 * ORACLE_IDLE_EVERY) {
            break;
        }
        for (int r = 0; r < n; r++) {
            tick_wait_retrace();
        }
    }
    w->handler_calls = calls;
}

// A start passes when each key is read in the first pass whose count reaches its multiple of 20,
// nothing else is read and the handler is never called.
static bool phase_ok(const PhaseWalk *w)
{
    return w->first_pass[0] >= 0 && w->first_pass[1] >= 0 && w->read_pass[0] == w->first_pass[0] &&
           w->read_pass[1] == w->first_pass[1] && w->extra == 0 && w->handler_calls == 0;
}

UTEST(service, suspended_phases)
{
    // TA-1.0.1.1 §8 (GD:AC-30): at n = 1 the old test never polled from the 30 starts 0-9, 40-49
    // and 70-79 ms, whose counts never read a multiple of 20.
    ASSERT_TRUE(start());
    for (int i = 0; i < 50; i++) {
        put_record(i, 0, 0, 0); // no record left by an earlier case matches game_poll's scans
    }
    static const int ns[4] = {1, 2, 5, 13};
    // The anchors (SP-2, SP-3): a's pass and count, then b's, at m = 0 and m = 99.
    static const int anchor[2][4][4] = {
        {{14, 21, 28, 41}, {7, 21, 14, 41}, {3, 22, 6, 43}, {2, 38, 3, 56}},
        {{14, 20, 28, 40}, {7, 20, 14, 40}, {3, 22, 6, 43}, {2, 37, 3, 56}},
    };
    int runs = 0, vacuous = 0;
    for (int k = 0; k < 4; k++) {
        int failing = 0;
        for (int m = 0; m < 100; m++) {
            PhaseWalk w;
            walk_phase(ns[k], m, &w);
            runs++;
            vacuous += w.first_pass[0] < 0 || w.first_pass[1] < 0;
            failing += !phase_ok(&w);
            if (m == 0 || m == 99) {
                const int *a = anchor[m == 0 ? 0 : 1][k];
                printf("n=%d m=%d: a (%d, %d), b (%d, %d)\n", ns[k], m, w.read_pass[0],
                       w.read_count[0], w.read_pass[1], w.read_count[1]);
                EXPECT_EQ(w.read_pass[0], a[0]);
                EXPECT_EQ(w.read_count[0], a[1]);
                EXPECT_EQ(w.read_pass[1], a[2]);
                EXPECT_EQ(w.read_count[1], a[3]);
            }
        }
        printf("n=%d: %d failing starts of 100\n", ns[k], failing);
        EXPECT_EQ(failing, 0);
    }
    EXPECT_EQ(runs, 400);
    EXPECT_EQ(vacuous, 0);
}

UTEST(service, disabled)
{
    // No handler: one kbd_poll and a tick reported, no wait.
    ASSERT_TRUE(start());
    push_tap(TAP);
    timer_run_ticks();
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(g_input_count, 1);
    EXPECT_EQ(g_input_queue[0].code, TAP_CODE);
    EXPECT_EQ(waits, 0u);
    // A handler set, then disabled: the same, and the handler never called.
    input_flush();
    timer_set_tick_handler(count_tick);
    timer_disable_tick_handler();
    push_tap(TAP);
    advance_by(50 * MS);
    timer_run_ticks();
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(g_input_count, 1);
    EXPECT_EQ(g_input_queue[0].code, TAP_CODE);
    EXPECT_EQ(waits, 0u);
}

// --------------------------------------------------------------------------------- game_poll

UTEST(service, idle_poll)
{
    // AD-3: with no handler, a game_poll after no wait sleeps to the next 10-ms boundary.
    ASSERT_TRUE(start());
    for (int i = 0; i < 10; i++) {
        game_poll();
    }
    EXPECT_EQ(host_time_ns(), 100 * MS);
    EXPECT_EQ(waits, 10u);

    // A frame loop that presents waits on the retrace: only the first poll sleeps.
    restart_at(0);
    for (int i = 0; i < 10; i++) {
        game_poll();
        tick_wait_retrace();
    }
    EXPECT_EQ(waits, 11u);
    EXPECT_EQ(host_time_ns(), 142857142ULL);

    // Each game_poll takes its snapshot, slept or not: a retrace between the first
    // two polls spares the second; the third, with no wait since the second, sleeps from 1/70 s
    // (14,285,714 ns) to 20 ms.
    restart_at(0);
    game_poll();
    tick_wait_retrace();
    game_poll();
    ASSERT_EQ(waits, 2u);
    ASSERT_EQ(host_time_ns(), 14285714ULL);
    game_poll();
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(host_time_ns(), 20 * MS);

    // A wait inside the previous game_poll (its hotkey handler's) counts as one since its check.
    restart_at(0);
    rearming_hotkey(0x13, true);
    for (int i = 0; i < 10; i++) {
        game_poll();
    }
    EXPECT_EQ(hotkey_calls, 10u);
    EXPECT_EQ(waits, 11u);

    // A handler enabled: no idle sleep.
    restart_at(0);
    timer_set_tick_handler(count_tick);
    game_poll();
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(waits, 0u);
}

UTEST(service, hotkeys)
{
    ASSERT_TRUE(start());
    static const int16_t keys[3] = {0x13, 0x61, 0x13};
    hotkeys_set(hotkey_handler, 3, keys);
    ASSERT_EQ(g_hotkey_count, 3);
    put_record(3, ORACLE_KEY_TYPE, 0x13, 0x0204);
    put_record(7, ORACLE_KEY_TYPE, 0x61, 0x0220);
    // Bit i per code found and consumed: the second 13h finds its record gone.
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 3);
    EXPECT_EQ(g_input_queue[3].type, 0);
    EXPECT_EQ(g_input_queue[7].type, 0);
    EXPECT_EQ(hotkey_calls, 1u);
    EXPECT_EQ(hotkey_hit_seen, 3);
    // Nothing found: no bit, no call.
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 0);
    EXPECT_EQ(hotkey_calls, 1u);
    // A NULL handler with a hit: the bit, no call.
    hotkeys_set(NULL, 3, keys);
    put_record(3, ORACLE_KEY_TYPE, 0x61, 0);
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 2);
    EXPECT_EQ(g_input_queue[3].type, 0);
    EXPECT_EQ(hotkey_calls, 1u);
    hotkeys_call_handler();
    EXPECT_EQ(hotkey_calls, 1u);
    // hotkeys_call_handler calls the handler.
    hotkeys_set(hotkey_handler, 0, keys);
    hotkeys_call_handler();
    EXPECT_EQ(hotkey_calls, 2u);
}

UTEST(service, hotkeys_set_limits)
{
    // AD-18: at most 16 codes and a count of at most 16; a negative count or NULL keys as 0. The
    // clang-cl-asan-ubsan build sees any access past g_hotkeys.
    ASSERT_TRUE(start());
    int16_t many[20];
    for (int i = 0; i < 20; i++) {
        many[i] = (int16_t)(0x100 + i);
    }
    hotkeys_set(hotkey_handler, 20, many);
    EXPECT_EQ(g_hotkey_count, 16);
    uint32_t wrong = 0;
    for (int i = 0; i < 16; i++) {
        wrong += g_hotkeys[i] != 0x100 + i;
    }
    EXPECT_EQ(wrong, 0u);
    // Code 16 was not kept: its record never hits.
    put_record(4, ORACLE_KEY_TYPE, 0x110, 0);
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 0);
    EXPECT_EQ(g_input_queue[4].type, ORACLE_KEY_TYPE);
    EXPECT_EQ(hotkey_calls, 0u);
    // A negative count, then NULL keys: no code, and game_poll ends.
    hotkeys_set(hotkey_handler, -1, many);
    EXPECT_EQ(g_hotkey_count, 0);
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 0);
    hotkeys_set(hotkey_handler, 2, NULL);
    EXPECT_EQ(g_hotkey_count, 0);
    game_poll();
    EXPECT_EQ(g_hotkeys_hit, 0);
    EXPECT_EQ(hotkey_calls, 0u);
    // The codes past the count keep their values.
    static const int16_t five[5] = {1, 2, 3, 4, 5};
    static const int16_t two[2] = {7, 8};
    hotkeys_set(hotkey_handler, 5, five);
    hotkeys_set(hotkey_handler, 2, two);
    EXPECT_EQ(g_hotkey_count, 2);
    EXPECT_EQ(g_hotkeys[0], 7);
    EXPECT_EQ(g_hotkeys[1], 8);
    EXPECT_EQ(g_hotkeys[2], 3);
    EXPECT_EQ(g_hotkeys[4], 5);
    EXPECT_EQ(g_hotkeys[5], 0x105);
}

UTEST(service, pause)
{
    // F10: the pause box with the original's arguments; its ticks are dropped (timer_resync).
    ASSERT_TRUE(start());
    timer_set_tick_handler(count_tick);
    put_record(9, ORACLE_KEY_TYPE, ORACLE_F10_CODE, 0);
    game_poll();
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(pause_calls, 1u);
    EXPECT_STREQ(pause_text, ORACLE_PAUSED);
    EXPECT_EQ(pause_color, ORACLE_PAUSE_COLOR);
    EXPECT_EQ(pause_dx, ORACLE_PAUSE_DX);
    EXPECT_EQ(pause_dy, ORACLE_PAUSE_DY);
    EXPECT_EQ(g_input_queue[9].type, 0);
    EXPECT_EQ(host_time_ns(), 1 * SEC);
    timer_run_ticks();
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(waits, 1u);
    timer_run_ticks();
    EXPECT_EQ(calls, 2u);

    // F10 as a hotkey's code: the pause takes the record first.
    static const int16_t f10[1] = {ORACLE_F10_CODE};
    hotkeys_set(hotkey_handler, 1, f10);
    put_record(9, ORACLE_KEY_TYPE, ORACLE_F10_CODE, 0);
    game_poll();
    EXPECT_EQ(pause_calls, 2u);
    EXPECT_EQ(g_hotkeys_hit, 0);
    EXPECT_EQ(hotkey_calls, 0u);

    // F10 and a hotkey in one poll: the pause, then bit 0 and the handler.
    static const int16_t ctrl_s[1] = {0x13};
    hotkeys_set(hotkey_handler, 1, ctrl_s);
    put_record(9, ORACLE_KEY_TYPE, ORACLE_F10_CODE, 0);
    put_record(10, ORACLE_KEY_TYPE, 0x13, 0x0204);
    game_poll();
    EXPECT_EQ(pause_calls, 3u);
    EXPECT_EQ(g_hotkeys_hit, 1);
    EXPECT_EQ(hotkey_calls, 1u);
    EXPECT_EQ(hotkey_hit_seen, 1);
}

UTEST(service, pause_default)
{
    // AD-2: until C3 sets gui_pause_box, F10 ends the run with its stub's fatal.
    ASSERT_TRUE(start());
    tick_set_pause_box(NULL);
    put_record(9, ORACLE_KEY_TYPE, ORACLE_F10_CODE, 0);
    int code = -1;
    EXPECT_TRUE(run_landed(game_poll, &code));
    EXPECT_EQ(code, 1);
    const ProcFatal *fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_EQ(fatal->kind, FATAL_PORT);
    EXPECT_EQ(fatal->code, 0u);
    EXPECT_STREQ(fatal->what, "gui_pause_box");
    // g_paused stays set from the longjmp: the next case's tick_reset clears it.
}

UTEST(service, ctrl_shift_esc)
{
    // A key event with code 1Bh, a Shift and Ctrl anywhere in the 50 records, read or not:
    // proc_exit(2). Slot 37 with nothing queued.
    ASSERT_TRUE(start());
    static const uint16_t exits[2] = {0x0226, 0x0225};
    for (int i = 0; i < 2; i++) {
        put_record(37, ORACLE_KEY_TYPE, ORACLE_ESC_CODE, exits[i]);
        ASSERT_EQ(g_input_count, 0);
        ASSERT_TRUE((exits[i] & ORACLE_SHIFT_MASK) != 0 && (exits[i] & ORACLE_CTRL_MASK) != 0);
        int code = -1;
        EXPECT_TRUE(run_landed(game_poll, &code));
        EXPECT_EQ(code, ORACLE_EXIT_CODE);
        EXPECT_TRUE(proc_last_fatal() == NULL);
    }
    static const struct {
        int16_t type, code;
        uint16_t shift;
    } stays[4] = {{ORACLE_KEY_TYPE, ORACLE_ESC_CODE, 0x0224},
                  {ORACLE_KEY_TYPE, ORACLE_ESC_CODE, 0x0222},
                  {0, ORACLE_ESC_CODE, 0x0226},
                  {ORACLE_KEY_TYPE, 0x1C, 0x0226}};
    for (int i = 0; i < 4; i++) {
        put_record(37, stays[i].type, stays[i].code, stays[i].shift);
        int code = -1;
        EXPECT_FALSE(run_landed(game_poll, &code));
        EXPECT_EQ(code, -1);
    }
}

UTEST(service, wait_bios)
{
    ASSERT_TRUE(start());
    rearming_hotkey(0x13, false);
    timer_wait_bios_ticks(0);
    EXPECT_EQ(hotkey_calls, 0u);
    EXPECT_EQ(waits, 0u);
    // No handler: each game_poll sleeps 10 ms; 3 BIOS ticks are reached at 165 ms.
    timer_wait_bios_ticks(3);
    EXPECT_EQ(host_time_ns(), 170 * MS);
    EXPECT_EQ(hotkey_calls, 17u);
    EXPECT_EQ(waits, 17u);
    // A handler: game_poll runs a tick and waits on nothing, then the loop's own sleep.
    restart_at(0);
    rearming_hotkey(0x13, false);
    timer_set_tick_handler(count_tick);
    timer_wait_bios_ticks(3);
    EXPECT_EQ(host_time_ns(), 170 * MS);
    EXPECT_EQ(hotkey_calls, 17u);
    EXPECT_EQ(calls, 17u);
    EXPECT_EQ(waits, 17u);
}

// ------------------------------------------------------------------------------ tick_reset

UTEST(service, reset)
{
    ASSERT_TRUE(start());
    timer_set_tick_handler(count_tick);
    static const int16_t keys[2] = {0x13, 0x14};
    hotkeys_set(hotkey_handler, 2, keys);
    for (int i = 2; i < 16; i++) {
        g_hotkeys[i] = 0x55;
    }
    game_poll();
    ASSERT_EQ(calls, 1u);
    // A wait after the last game_poll's check, then the last update at 100 ms.
    tick_wait_retrace();
    advance_to(100 * MS);
    tick_update();
    ASSERT_EQ(g_timer_ticks, 11);
    g_timer_suspended = 1;
    g_timer_ticked = 1;
    g_hotkeys_hit = 5;
    advance_to(125 * MS);

    tick_reset();
    EXPECT_EQ(g_timer_ticks, 0);
    EXPECT_EQ(g_hotkeys_hit, 0);
    EXPECT_EQ(g_timer_ticked, 0);
    EXPECT_EQ(g_timer_suspended, 0);
    EXPECT_EQ(g_hotkey_count, 0);
    uint32_t nonzero = 0;
    for (int i = 0; i < 16; i++) {
        nonzero += g_hotkeys[i] != 0;
    }
    EXPECT_EQ(nonzero, 0u);
    // No handler: timer_run_ticks polls a key and calls nothing; no hotkey handler.
    zero_counters();
    push_tap(TAP);
    timer_run_ticks();
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(g_timer_ticked, 1);
    ASSERT_EQ(g_input_count, 1);
    EXPECT_EQ(g_input_queue[0].code, TAP_CODE);
    EXPECT_EQ(waits, 0u);
    hotkeys_call_handler();
    EXPECT_EQ(hotkey_calls, 0u);
    // T_last is the reset's time: (125 ms, 135 ms] holds one boundary, not (100 ms, 135 ms]'s 3.
    advance_to(135 * MS);
    tick_update();
    EXPECT_EQ(g_timer_ticks, 1);
    // The wait count restarts: the program's first game_poll without a handler sleeps.
    input_flush();
    game_poll();
    EXPECT_EQ(waits, 1u);
    // The pause hook is process state: the stand-in still answers F10.
    put_record(9, ORACLE_KEY_TYPE, ORACLE_F10_CODE, 0);
    int code = -1;
    EXPECT_FALSE(run_landed(game_poll, &code));
    EXPECT_EQ(pause_calls, 1u);
}

UTEST_STATE();

// The default pause box's fatal shows a box: SDL's dummy video driver keeps its text on stderr,
// which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_tick_service: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
