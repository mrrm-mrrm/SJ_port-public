// [DR-1.0.1 #35] host.clock (TA-1.0.1.1 §8; coding plan CP_35 §4): §4.1 Time: port time with
// stall compression, the sleeping wait, host_local_time, virtual time with its observer.
//
// utest runs the cases in file and line order, and virtual time is one-way for the process, so
// the real-time cases come first: every case after them may use virtual time. [DR-1.0.1 #381]
#include "host/host.h"
#include "host/host_test.h"

#include <stdio.h>
#include <time.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define MS 1000000ULL
#define S 1000000000ULL

// The C library's real-time clock, which host does not read.
static long long raw_ns(void)
{
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) == 0) {
        return 0;
    }
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// A busy wait of at least ms milliseconds with no host call.
static void busy_wait_ms(long long ms)
{
    long long start = raw_ns();
    while (raw_ns() - start < ms * 1000000LL) {
    }
}

// ----------------------------------------------------------------------------- real time first

UTEST(clock, real_time)
{
    ASSERT_TRUE(host_init(true));
    // 0 at host_init.
    uint64_t t0 = host_time_ns();
    EXPECT_LT(t0, 250 * MS);

    // Never decreasing.
    uint64_t last = host_time_ns();
    int reads = 0;
    for (int i = 0; i < 10000; i++) {
        uint64_t now = host_time_ns();
        ASSERT_GE(now, last);
        last = now;
        reads++;
    }
    ASSERT_EQ(reads, 10000);

    // The sleep reaches its target, and not far past it.
    uint64_t start = host_time_ns();
    host_sleep_until_ns(start + 30 * MS);
    uint64_t end = host_time_ns();
    EXPECT_GE(end, start + 30 * MS);
    EXPECT_LT(end, start + 280 * MS);

    // A 300-ms stall with no host read counts 10 ms.
    uint64_t before = host_time_ns();
    long long raw_before = raw_ns();
    busy_wait_ms(300);
    ASSERT_GE(raw_ns() - raw_before, 300 * 1000000LL);
    uint64_t after = host_time_ns();
    EXPECT_EQ(after - before, 10 * MS);

    // The host's local date and time.
    HostDateTime now = {0, 0, 0, 0, 0, 0, 0};
    host_local_time(&now);
    EXPECT_GE((int)now.year, 2026);
    EXPECT_LE((int)now.year, 2200);
    EXPECT_GE((int)now.month, 1);
    EXPECT_LE((int)now.month, 12);
    EXPECT_GE((int)now.day, 1);
    EXPECT_LE((int)now.day, 31);
    EXPECT_LT((int)now.hour, 24);
    EXPECT_LT((int)now.minute, 60);
    EXPECT_LT((int)now.second, 60);
    EXPECT_LT((int)now.hundredths, 100);
    host_shutdown();
}

// [DR-1.0.1 #381] Port time is 0 at each host_init (host.h): after 300 ms of port time and a
// shutdown, a new start's first reading is one delta, at most 250 ms (a stall counts 10 ms).
UTEST(clock, real_time_restarts_at_0)
{
    ASSERT_TRUE(host_init(true));
    host_sleep_until_ns(300 * MS);
    ASSERT_GE(host_time_ns(), 300 * MS);
    host_shutdown();
    ASSERT_TRUE(host_init(true));
    EXPECT_LE(host_time_ns(), 250 * MS);
    host_shutdown();
}

UTEST(clock, step)
{
    EXPECT_EQ(host_time_step_ns(0), 0ULL);
    EXPECT_EQ(host_time_step_ns(1), 1ULL);
    EXPECT_EQ(host_time_step_ns(10 * MS), 10 * MS);
    EXPECT_EQ(host_time_step_ns(250000000ULL), 250000000ULL);
    EXPECT_EQ(host_time_step_ns(250000001ULL), 10 * MS);
    EXPECT_EQ(host_time_step_ns(3600 * S), 10 * MS);
    EXPECT_EQ(host_time_step_ns(UINT64_MAX), 10 * MS);
}

// ------------------------------------------------------------------------------- virtual time

typedef struct Observed {
    int calls;
    uint64_t last;
    void *ctx;
    bool advance_inside; // advance to now + 1 ms from inside the call
} Observed;

static Observed observed;

static void observer(uint64_t now_ns, void *ctx)
{
    observed.calls++;
    observed.last = now_ns;
    observed.ctx = ctx;
    if (observed.advance_inside) {
        host_advance_to_ns(now_ns + 1 * MS);
    }
}

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 37};

UTEST(clock, virtual_jumps)
{
    static int ctx;
    Observed zero = {0, 0, NULL, false};
    observed = zero;
    host_use_virtual_time(&clock_1993, observer, &ctx);
    EXPECT_EQ(host_time_ns(), 0ULL);
    EXPECT_EQ(observed.calls, 0);

    host_advance_to_ns(5 * MS);
    EXPECT_EQ(host_time_ns(), 5 * MS);
    EXPECT_EQ(observed.calls, 1);
    EXPECT_EQ(observed.last, 5 * MS);
    EXPECT_TRUE(observed.ctx == &ctx);

    host_sleep_until_ns(20 * MS);
    EXPECT_EQ(host_time_ns(), 20 * MS);
    EXPECT_EQ(observed.calls, 2);
    EXPECT_EQ(observed.last, 20 * MS);

    // Never back; the observer still runs, with the time as it is.
    host_advance_to_ns(10 * MS);
    EXPECT_EQ(host_time_ns(), 20 * MS);
    EXPECT_EQ(observed.calls, 3);
    EXPECT_EQ(observed.last, 20 * MS);

    // An hour passes at once: no stall rule, no wall time.
    long long wall = raw_ns();
    host_sleep_until_ns(3600 * S);
    EXPECT_LT(raw_ns() - wall, 1000000000LL);
    EXPECT_EQ(host_time_ns(), 3600 * S);
    EXPECT_EQ(observed.calls, 4);

    // Reading the time never calls the observer.
    for (int i = 0; i < 10; i++) {
        (void)host_time_ns();
    }
    EXPECT_EQ(observed.calls, 4);

    // An advance from inside the observer moves time but does not re-enter it.
    observed.advance_inside = true;
    host_advance_to_ns(3601 * S);
    EXPECT_EQ(observed.calls, 5);
    EXPECT_EQ(observed.last, 3601 * S);
    EXPECT_EQ(host_time_ns(), 3601 * S + 1 * MS);
    observed.advance_inside = false;

    // A NULL observer: time moves, nothing is called.
    host_use_virtual_time(&clock_1993, NULL, NULL);
    host_advance_to_ns(7 * MS);
    EXPECT_EQ(host_time_ns(), 7 * MS);
    EXPECT_EQ(observed.calls, 5);
}

static void expect_date_time(int *utest_result, HostDateTime got, int year, int month, int day,
                             int hour, int minute, int second, int hundredths)
{
    char msg[96];
    snprintf(msg, sizeof msg, "%04d-%02d-%02d %02d:%02d:%02d.%02d", year, month, day, hour, minute,
             second, hundredths);
    EXPECT_EQ_MSG((int)got.year, year, msg);
    EXPECT_EQ_MSG((int)got.month, month, msg);
    EXPECT_EQ_MSG((int)got.day, day, msg);
    EXPECT_EQ_MSG((int)got.hour, hour, msg);
    EXPECT_EQ_MSG((int)got.minute, minute, msg);
    EXPECT_EQ_MSG((int)got.second, second, msg);
    EXPECT_EQ_MSG((int)got.hundredths, hundredths, msg);
}

// The local time after one second past a clock.
static HostDateTime one_second_after(HostDateTime clock)
{
    host_use_virtual_time(&clock, NULL, NULL);
    host_advance_to_ns(1 * S);
    HostDateTime t = {0, 0, 0, 0, 0, 0, 0};
    host_local_time(&t);
    return t;
}

UTEST(clock, virtual_local_time)
{
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostDateTime t = {0, 0, 0, 0, 0, 0, 0};
    host_local_time(&t);
    expect_date_time(utest_result, t, 1993, 6, 1, 8, 0, 0, 37);

    // Whole seconds only; the hundredths stay the clock's.
    host_advance_to_ns(59999999999ULL);
    host_local_time(&t);
    expect_date_time(utest_result, t, 1993, 6, 1, 8, 0, 59, 37);
    host_advance_to_ns(3600 * S);
    host_local_time(&t);
    expect_date_time(utest_result, t, 1993, 6, 1, 9, 0, 0, 37);
    host_advance_to_ns(16 * 3600 * S);
    host_local_time(&t);
    expect_date_time(utest_result, t, 1993, 6, 2, 0, 0, 0, 37);

    // Year, leap day and month ends, without a daylight shift.
    HostDateTime year_end = {1993, 12, 31, 23, 59, 59, 0};
    expect_date_time(utest_result, one_second_after(year_end), 1994, 1, 1, 0, 0, 0, 0);
    HostDateTime leap = {1992, 2, 28, 23, 59, 59, 5};
    expect_date_time(utest_result, one_second_after(leap), 1992, 2, 29, 0, 0, 0, 5);
    HostDateTime no_leap = {1993, 2, 28, 23, 59, 59, 99};
    expect_date_time(utest_result, one_second_after(no_leap), 1993, 3, 1, 0, 0, 0, 99);
}

static int old_calls;
static int new_calls;

static void old_observer(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    old_calls++;
}

static void new_observer(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    new_calls++;
}

UTEST(clock, virtual_restart)
{
    old_calls = new_calls = 0;
    host_use_virtual_time(&clock_1993, old_observer, NULL);
    host_advance_to_ns(5 * S);
    ASSERT_EQ(old_calls, 1);
    EXPECT_EQ(host_time_ns(), 5 * S);

    // A second call restarts at 0 with the new clock and observer.
    HostDateTime clock_2000 = {2000, 1, 1, 12, 0, 0, 0};
    host_use_virtual_time(&clock_2000, new_observer, NULL);
    EXPECT_EQ(host_time_ns(), 0ULL);
    host_advance_to_ns(2 * S);
    EXPECT_EQ(new_calls, 1);
    EXPECT_EQ(old_calls, 1);
    HostDateTime t = {0, 0, 0, 0, 0, 0, 0};
    host_local_time(&t);
    expect_date_time(utest_result, t, 2000, 1, 1, 12, 0, 2, 0);

    // A NULL clock changes nothing.
    host_use_virtual_time(NULL, old_observer, NULL);
    EXPECT_EQ(host_time_ns(), 2 * S);
    host_advance_to_ns(3 * S);
    EXPECT_EQ(new_calls, 2);
    EXPECT_EQ(old_calls, 1);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
