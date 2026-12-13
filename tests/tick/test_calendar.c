// [DR-1.0.1 #143] tick.calendar (TA-1.0.1.6 §4.3, §8; coding plan CP_143 §4): the in-world
// calendar's two subscriber lists in engine/tick. Ten updates u0-u9 each append their digit to a
// log, so a run's log names every call in order; the two lists' contents always differ, so a run of
// the wrong list fails. This source is two builds:
// - tick.calendar (suite calendar, plain): every case starts with cal_begin(), whose tick_reset
//   empties both lists, so every row that does not end the process runs here, in any order.
// - test_tick_calendar_exits (CALENDAR_EXITS, suite calendar_exit): each case is its own process
//   and one CTest tick.calendar_<case> through tests/app/expect_exit.cmake. It writes the marker
//   "<ID> ok" to stderr before its fatal call, and "returned" and exit 99 after it.
// The capacity and period boundaries are split across the two builds: the plain one proves the 8th
// and periods 0 and 1 are accepted, the exits one that the 9th, 2 and -1 are fatal.

// main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/tick/tick.h"
#include "engine/proc/proc.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------- the log

enum { LOG_BYTES = 64 };

static char cal_log[LOG_BYTES];
static size_t cal_log_len;

// One digit; calls past the capacity are only counted, so a case's log still fails.
static void log_digit(char digit)
{
    if (cal_log_len < LOG_BYTES - 1) {
        cal_log[cal_log_len] = digit;
        cal_log[cal_log_len + 1] = '\0';
    }
    cal_log_len++;
}

static void log_clear(void)
{
    cal_log[0] = '\0';
    cal_log_len = 0;
}

#define UPDATE(n)                                                                                  \
    static void u##n(void) { log_digit((char)('0' + (n))); }

UPDATE(0)
UPDATE(1)
UPDATE(2)
UPDATE(3)
UPDATE(4)
UPDATE(5)
UPDATE(6)
UPDATE(7)
UPDATE(8)
UPDATE(9)

static const CalendarUpdate u[10] = {u0, u1, u2, u3, u4, u5, u6, u7, u8, u9};

// Virtual time (no wall clock is read), the program image (both lists empty), the log cleared.
static void cal_begin(void)
{
    host_use_virtual_time(&clock_1993, NULL, NULL);
    tick_reset();
    log_clear();
}

// Subscribes u[from], u[from + step], ... count updates to period.
static void fill(CalendarPeriod period, int from, int step, int count)
{
    for (int i = 0; i < count; i++) {
        tick_calendar_subscribe(period, u[from + i * step]);
    }
}

#ifndef CALENDAR_EXITS

// ---------------------------------------------------------------------- suite calendar (plain)

// The log of one run of period, from an empty log.
static const char *run_log(CalendarPeriod period)
{
    log_clear();
    tick_calendar_run(period);
    return cal_log;
}

UTEST(calendar, CAL_1_order_and_occasions)
{
    cal_begin();
    fill(CALENDAR_MINUTE, 0, 1, 3);
    tick_calendar_run(CALENDAR_MINUTE);
    tick_calendar_run(CALENDAR_MINUTE);
    EXPECT_STREQ("012012", cal_log);
}

UTEST(calendar, CAL_2_repeats)
{
    cal_begin();
    fill(CALENDAR_MINUTE, 0, 1, 3);
    tick_calendar_subscribe(CALENDAR_MINUTE, u2);
    tick_calendar_subscribe(CALENDAR_MINUTE, u0);
    EXPECT_STREQ("012", run_log(CALENDAR_MINUTE));
}

UTEST(calendar, CAL_3_null)
{
    cal_begin();
    EXPECT_STREQ("", run_log(CALENDAR_MINUTE));
    tick_calendar_subscribe(CALENDAR_MINUTE, NULL);
    EXPECT_STREQ("", run_log(CALENDAR_MINUTE));
    fill(CALENDAR_MINUTE, 0, 1, 8);
    EXPECT_STREQ("01234567", run_log(CALENDAR_MINUTE));
}

UTEST(calendar, CAL_4_eight_fit_full_repeats)
{
    cal_begin();
    fill(CALENDAR_MINUTE, 0, 1, 8);
    tick_calendar_subscribe(CALENDAR_MINUTE, u7);
    tick_calendar_subscribe(CALENDAR_MINUTE, u0);
    tick_calendar_subscribe(CALENDAR_MINUTE, NULL);
    EXPECT_STREQ("01234567", run_log(CALENDAR_MINUTE));
}

UTEST(calendar, CAL_5_two_lists)
{
    cal_begin();
    EXPECT_STREQ("", run_log(CALENDAR_DAY));
    tick_calendar_subscribe(CALENDAR_MINUTE, u0);
    tick_calendar_subscribe(CALENDAR_MINUTE, u1);
    tick_calendar_subscribe(CALENDAR_DAY, u2);
    tick_calendar_subscribe(CALENDAR_MINUTE, u3);
    tick_calendar_subscribe(CALENDAR_DAY, u0);
    EXPECT_STREQ("013", run_log(CALENDAR_MINUTE));
    EXPECT_STREQ("20", run_log(CALENDAR_DAY));
}

UTEST(calendar, CAL_6_both_full)
{
    cal_begin();
    fill(CALENDAR_MINUTE, 0, 1, 8);
    fill(CALENDAR_DAY, 9, -1, 8);
    EXPECT_STREQ("01234567", run_log(CALENDAR_MINUTE));
    EXPECT_STREQ("98765432", run_log(CALENDAR_DAY));
}

UTEST(calendar, CAL_7_tick_reset)
{
    cal_begin();
    fill(CALENDAR_MINUTE, 0, 1, 8);
    fill(CALENDAR_DAY, 9, -1, 8);
    tick_reset();
    EXPECT_STREQ("", run_log(CALENDAR_MINUTE));
    EXPECT_STREQ("", run_log(CALENDAR_DAY));
    fill(CALENDAR_MINUTE, 7, -1, 8);
    fill(CALENDAR_DAY, 2, 1, 8);
    EXPECT_STREQ("76543210", run_log(CALENDAR_MINUTE));
    EXPECT_STREQ("23456789", run_log(CALENDAR_DAY));
}

#else

// ------------------------------------------------- suite calendar_exit: one process for each case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

// The fatal rows' start: the program image and empty shutdown slots, so the fatal's exit runs
// nothing but its own steps.
static void exit_begin(void)
{
    cal_begin();
    shutdown_init();
}

UTEST(calendar_exit, X_1_ninth_minute)
{
    (void)utest_result;
    exit_begin();
    fill(CALENDAR_MINUTE, 0, 1, 8);
    mark("X-1");
    tick_calendar_subscribe(CALENDAR_MINUTE, u8);
    fatal_returned();
}

UTEST(calendar_exit, X_2_ninth_day)
{
    (void)utest_result;
    exit_begin();
    fill(CALENDAR_MINUTE, 0, 1, 8);
    fill(CALENDAR_DAY, 9, -1, 8);
    mark("X-2");
    tick_calendar_subscribe(CALENDAR_DAY, u1);
    fatal_returned();
}

UTEST(calendar_exit, X_3_period_past_the_last)
{
    (void)utest_result;
    exit_begin();
    mark("X-3");
    tick_calendar_subscribe(CALENDAR_PERIODS, u0);
    fatal_returned();
}

UTEST(calendar_exit, X_4_negative_period)
{
    (void)utest_result;
    exit_begin();
    mark("X-4");
    // A period outside the enum on purpose: the guard rejects it.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    tick_calendar_subscribe((CalendarPeriod)-1, u0);
    fatal_returned();
}

UTEST(calendar_exit, X_5_bad_period_null)
{
    (void)utest_result;
    exit_begin();
    mark("X-5");
    tick_calendar_subscribe(CALENDAR_PERIODS, NULL);
    fatal_returned();
}

UTEST(calendar_exit, X_6_run_past_the_last)
{
    (void)utest_result;
    exit_begin();
    mark("X-6");
    tick_calendar_run(CALENDAR_PERIODS);
    fatal_returned();
}

UTEST(calendar_exit, X_7_run_negative)
{
    (void)utest_result;
    exit_begin();
    mark("X-7");
    // A period outside the enum on purpose: the guard rejects it.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    tick_calendar_run((CalendarPeriod)-1);
    fatal_returned();
}

#endif

UTEST_STATE();

// A fatal shows a box, which SDL's dummy video driver keeps on stderr: main refuses to run without
// it (CTest sets it), so a mutant that makes a plain case fatal prints instead of opening a box.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_tick_calendar: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
