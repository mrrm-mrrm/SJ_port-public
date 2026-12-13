// [DR-1.0.1 #39] [DR-1.0.1 #43] sjport_probe clock: engine/tick's clocks against the raw clock for
// 60 s (TA-1.0.1.1 §4.11, §8 row T-2.3; GD:AC-7, GD:RL-6, GD:RL-7; coding plans CP_39 D-9, CP_43
// D-5: from raw 20 s to raw 30 s the mode minimizes its own window, so a real driver measures
// unfocused and minimized frames with nobody at the machine, and only the dummy driver, which
// refuses the calls, may skip them). It runs as a
// game's frame loop: do game_poll(); while (!g_timer_ticked); the queued records read; a white bar
// along the bottom growing to the right edge at 60 s raw; tick_wait_retrace; host_present. A
// counting tick handler runs on every tick. Per frame it keeps the raw time (probe_now_ns), port
// time, the ticks and BIOS ticks added and the window's focus and minimized state; a row per raw
// second and per stall (a frame of 250 ms raw or more). The first frame after raw 5 s holds a 2-s
// busy block with no host call, which must count as a stall: port time 10 ms. At raw 60 s (or a
// close) the checks: the rates of frames without a stall, the handler's calls against the ticks
// counted, the stalls' port time, the rates of frames that end without focus or minimized (stalls
// included, the busy block's own frame excepted), each a row "check <name> pass|fail|skip <detail>"
// through probe_check. Exit 0 when not closed (a failed check: the exit rule), else 1. --frames has
// no effect.
#include "probe.h"

#include "engine/input/input.h"
#include "engine/tick/tick.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define CLOCK_MS 1000000LL
#define CLOCK_SEC 1000000000LL
#define CLOCK_RUN_SEC 60
#define CLOCK_BUSY_AT (5 * CLOCK_SEC)    /* the busy block: the first frame after raw 5 s */
#define CLOCK_BUSY_FOR (2 * CLOCK_SEC)   /* its spin */
#define CLOCK_STALL (250 * CLOCK_MS)     /* a frame this long raw is a stall */
#define CLOCK_STALL_PORT (50 * CLOCK_MS) /* the most port time a stall frame may take */
// [DR-1.0.1 #43] Unfocused or minimized for less: skip under the dummy driver, else fail; probe.h's
// threshold, shared with probe.rules (CP_43 D-5).
#define CLOCK_MIN_STATE PROBE_MIN_STATE_NS
// [DR-1.0.1 #43] CP_43 D-5: the scripted minimize and restore.
#define CLOCK_MINIMIZE_AT (20 * CLOCK_SEC)
#define CLOCK_RESTORE_AT (30 * CLOCK_SEC)

enum { CLOCK_BAR_TOP = 192, CLOCK_BAR_BOTTOM = 197, CLOCK_WHITE = 15 };

// [DR-1.0.1 #43] clock_fails went into probe.c's verdict path (CP_43 D-2).
static bool clock_closed;
static bool clock_write_failed;
static uint32_t clock_handler_calls;
static uint8_t clock_screen[64000];

static void clock_on_close(void) { clock_closed = true; }

static void clock_tick(void) { clock_handler_calls++; }

// A row of this mode; a failed write is remembered for the exit code.
static void clock_row(const char *key, const char *fmt, ...)
{
    char value[400];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(value, sizeof value, fmt, ap);
    va_end(ap);
    if (n < 0) {
        value[0] = '\0';
    }
    if (!probe_row("clock", key, "%s", value)) {
        clock_write_failed = true;
    }
}

// [DR-1.0.1 #43] ClockVerdict and clock_check became probe.h's ProbeVerdict and probe_check (CP_43
// D-2).

// Sums over a set of frames: raw nanoseconds, game ticks, BIOS ticks.
typedef struct ClockSum {
    long long raw;
    unsigned long long ticks;
    unsigned long long bios;
} ClockSum;

static void clock_add(ClockSum *sum, long long raw, unsigned ticks, uint32_t bios)
{
    sum->raw += raw;
    sum->ticks += ticks;
    sum->bios += bios;
}

static double clock_rate(unsigned long long count, long long raw)
{
    return raw > 0 ? (double)count * (double)CLOCK_SEC / (double)raw : 0.0;
}

// [DR-1.0.1 #43] A rate check: per second over the frames' raw time, within [low, high] (probe.h's
// probe_rate_verdict, CP_43 D-5). min_raw: under it the check is a fail when required (a real
// driver), else a skip; 0 judges any time.
static void clock_rate_check(const char *name, unsigned long long count, long long raw, double low,
                             double high, long long min_raw, bool required)
{
    double rate = clock_rate(count, raw);
    double seconds = (double)raw / (double)CLOCK_SEC;
    ProbeVerdict verdict = probe_rate_verdict(count, raw, low, high, min_raw, required);
    if (raw < min_raw) {
        probe_check(name, verdict, "%.1f s, under %lld s%s", seconds, min_raw / CLOCK_SEC,
                    required ? " with a real driver" : "");
        return;
    }
    probe_check(name, verdict, "%.2f per s over %.1f s", rate, seconds);
}

static const char *clock_state(const HostTestWindow *w)
{
    return w->fullscreen  ? "fullscreen"
           : w->maximized ? "maximized"
           : w->minimized ? "minimized"
                          : "windowed";
}

// The busy block: 2 s raw with no host call between two reads of port time, which must count the
// gap as 10 ms (TA-1.0.1.1 §4.1 Time) and add one or two ticks.
static void clock_busy_block(void)
{
    tick_update();
    uint16_t ticks_before = g_timer_ticks;
    long long raw_before = probe_now_ns();
    uint64_t p0 = host_time_ns();
    while (probe_now_ns() - raw_before < CLOCK_BUSY_FOR) {
    }
    uint64_t p1 = host_time_ns();
    long long raw_after = probe_now_ns();
    tick_update();
    unsigned added = (uint16_t)(g_timer_ticks - ticks_before);
    bool ok = p1 - p0 == 10000000ULL && added >= 1 && added <= 2;
    // [DR-1.0.1 #43] probe_check (CP_43 D-2).
    probe_check("busy_block", ok ? PROBE_PASS : PROBE_FAIL, "raw %lld ms, port %llu ms, ticks %u",
                (raw_after - raw_before) / CLOCK_MS, (unsigned long long)((p1 - p0) / CLOCK_MS),
                added);
}

// [DR-1.0.1 #43] probe_entry opened probe.tsv (CP_43 D-2).
int probe_clock(const ProbeOptions *options)
{
    (void)options;
    clock_row("start", "%d s", CLOCK_RUN_SEC);
    HostTestWindow w;
    // [DR-1.0.1 #43] The rate checks under 3 s fail on any driver but dummy (CP_43 D-5).
    memset(&w, 0, sizeof w);
    bool real_driver = host_test_window(&w) && strcmp(w.driver, "dummy") != 0;
    clock_row("driver", "%s", w.driver[0] != '\0' ? w.driver : "(no window)");
    // The host is up: app_start ran before the entry (CP_37 D-13).
    host_set_quit_handler(clock_on_close);
    static uint8_t pal[768];
    static uint8_t ramp[PROBE_RAMP * 3];
    probe_pattern(clock_screen);
    probe_palette(pal, ramp);
    host_set_dac(0, 256, pal);
    host_present(clock_screen);
    host_show_window();
    // A program's start: the ring, the program image (T-2.6 registers tick_reset with app_start),
    // a screen's handler.
    input_init();
    tick_reset();
    timer_set_tick_handler(clock_tick);
    clock_handler_calls = 0;

    ClockSum steady = {0, 0, 0};    // frames without a stall
    ClockSum unfocused = {0, 0, 0}; // frames ending without focus (stalls included)
    ClockSum minimized = {0, 0, 0}; // frames ending minimized (stalls included)
    ClockSum second = {0, 0, 0};    // the current raw second
    unsigned long long counted = 1; // the ticks since the set: 1 at the set, then each frame's
    long frames_in_second = 0;
    int second_no = 1;
    int stalls = 0;
    long long longest_stall = 0;
    long long largest_stall_port = 0;
    bool stall_port_ok = true;
    bool busy_done = false;
    bool busy_frame = false;
    // [DR-1.0.1 #43] CP_43 D-5.
    bool minimize_done = false;
    bool restore_done = false;
    int bar = 0;

    long long raw_start = probe_now_ns();
    long long raw_prev = raw_start;
    uint64_t port_prev = host_time_ns();
    uint16_t ticks_prev = g_timer_ticks;
    uint32_t bios_prev = bios_ticks();
    for (;;) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        INPUT_EVENT ev;
        while (input_get(&ev) != 0) {
        }

        // The frame's measurements, taken where the catch-up has run every tick counted.
        long long raw_now = probe_now_ns();
        uint64_t port_now = host_time_ns();
        uint16_t ticks_now = g_timer_ticks;
        uint32_t bios_now = bios_ticks();
        long long d_raw = raw_now - raw_prev;
        long long d_port = (long long)(port_now - port_prev);
        unsigned d_ticks = (uint16_t)(ticks_now - ticks_prev);
        uint32_t d_bios = bios_now - bios_prev;
        raw_prev = raw_now;
        port_prev = port_now;
        ticks_prev = ticks_now;
        bios_prev = bios_now;
        counted += d_ticks;
        bool focus = true;
        bool is_minimized = false;
        const char *state = "windowed";
        if (host_test_window(&w)) {
            focus = w.input_focus;
            is_minimized = w.minimized;
            state = clock_state(&w);
        }
        if (d_raw >= CLOCK_STALL) {
            stalls++;
            if (d_raw > longest_stall) {
                longest_stall = d_raw;
            }
            if (d_port > largest_stall_port) {
                largest_stall_port = d_port;
            }
            stall_port_ok = stall_port_ok && d_port <= CLOCK_STALL_PORT;
            clock_row("stall", "%lld %lld %u", d_raw / CLOCK_MS, d_port / CLOCK_MS, d_ticks);
        } else {
            clock_add(&steady, d_raw, d_ticks, d_bios);
        }
        // CP_39 deviation: the busy block's own frame is the probe's stall, not the window's.
        if (!busy_frame) {
            if (!focus) {
                clock_add(&unfocused, d_raw, d_ticks, d_bios);
            }
            if (is_minimized) {
                clock_add(&minimized, d_raw, d_ticks, d_bios);
            }
        }
        busy_frame = false;
        clock_add(&second, d_raw, d_ticks, d_bios);
        frames_in_second++;
        long long elapsed = raw_now - raw_start;
        while (second_no <= CLOCK_RUN_SEC && elapsed >= (long long)second_no * CLOCK_SEC) {
            clock_row("second", "%d ticks %llu bios %llu frames %ld focus %s %s", second_no,
                      second.ticks, second.bios, frames_in_second, focus ? "gained" : "lost",
                      state);
            second = (ClockSum){0, 0, 0};
            frames_in_second = 0;
            second_no++;
        }
        if (clock_closed || elapsed >= (long long)CLOCK_RUN_SEC * CLOCK_SEC) {
            break;
        }

        if (!busy_done && elapsed >= CLOCK_BUSY_AT) {
            busy_done = true;
            busy_frame = true;
            clock_busy_block();
        }
        // [DR-1.0.1 #43] CP_43 D-5: the window minimized at the first frame after raw 20 s and
        // restored at the first after raw 30 s; the dummy driver refuses both.
        if (!minimize_done && elapsed >= CLOCK_MINIMIZE_AT) {
            minimize_done = true;
            clock_row("minimize", "%s", host_test_minimize() ? "done" : "refused");
        }
        if (minimize_done && !restore_done && elapsed >= CLOCK_RESTORE_AT) {
            restore_done = true;
            clock_row("restore", "%s", host_test_restore() ? "done" : "refused");
        }
        // The bar reaches the right edge at raw 60 s.
        long long width = elapsed * PROBE_W / ((long long)CLOCK_RUN_SEC * CLOCK_SEC);
        for (; bar < width && bar < PROBE_W; bar++) {
            for (int y = CLOCK_BAR_TOP; y <= CLOCK_BAR_BOTTOM; y++) {
                clock_screen[y * PROBE_W + bar] = CLOCK_WHITE;
            }
        }
        tick_wait_retrace();
        host_present(clock_screen);
        if (!probe_tsv_flush(false)) {
            clock_write_failed = true;
        }
    }

    // [DR-1.0.1 #43] probe_check and the shared rate verdict (CP_43 D-2, D-5).
    if (!busy_done) {
        probe_check("busy_block", PROBE_SKIP, "not reached");
    }
    clock_rate_check("rate_game", steady.ticks, steady.raw, 99.0, 101.0, 0, true);
    clock_rate_check("rate_bios", steady.bios, steady.raw, 18.1, 18.3, 0, true);
    clock_row("ratio", "%.2f", steady.bios > 0 ? (double)steady.ticks / (double)steady.bios : 0.0);
    probe_check("catch_up", clock_handler_calls == counted ? PROBE_PASS : PROBE_FAIL,
                "calls %lu, ticks counted %llu", (unsigned long)clock_handler_calls, counted);
    bool stalls_ok = stall_port_ok && (stalls > 0 || !busy_done);
    probe_check("stalls", stalls_ok ? PROBE_PASS : PROBE_FAIL,
                "%d, longest %lld ms raw, largest port %lld ms", stalls, longest_stall / CLOCK_MS,
                largest_stall_port / CLOCK_MS);
    clock_rate_check("unfocused", unfocused.ticks, unfocused.raw, 99.0, 101.0, CLOCK_MIN_STATE,
                     real_driver);
    clock_rate_check("minimized", minimized.ticks, minimized.raw, 99.0, 101.0, CLOCK_MIN_STATE,
                     real_driver);
    clock_row("end", "%s", clock_closed ? "closed" : "done");
    if (!probe_tsv_flush(true)) {
        clock_write_failed = true;
    }
    timer_disable_tick_handler();
    // [DR-1.0.1 #43] The mode's own code; a failed check: the exit rule (CP_43 D-2).
    return clock_closed || clock_write_failed ? 1 : 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
