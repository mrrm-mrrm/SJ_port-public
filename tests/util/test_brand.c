// [DR-1.0.1 #41] util.brand (TA-1.0.1.1 §4.6, §8; TA-1.0.1 §4.5; GD-1.0.1 RL-5, RL-8; coding plan
// CP_41 §4): Borland's rand and srand, dos_time and brand_time, brand_qsort and util_reset.
//
// The expected values are literals in ORACLE BEGIN <name> / ORACLE END blocks, one C initializer
// of integers each, which tmp/oracle/cp41/check_brand.py compares with the static model written
// from the original's disassembly and with P0's capture of the original (CP_41 V3); util.c never
// computes them. The cases run in file order: `image` must see the program image first. Time is
// host's virtual time only (no host_init, no window, no box).
#include "engine/util/brand.h"
#include "engine/util/util.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define S 1000000000ULL
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

// ------------------------------------------------------------------------------- the generator

// image: g_rand's seed before anything, and the first draw from it.
// ORACLE BEGIN image
static const uint32_t image_vec[2] = {1u, 346u};
// ORACLE END

UTEST(brand, image)
{
    EXPECT_EQ(g_rand.seed, image_vec[0]);
    EXPECT_EQ((int)brand_rand(&g_rand), (int)image_vec[1]);
}

// rand_seed1: the 20 draws from seed 1, then the seed after them. Bit 31 of the seed is set after
// the second draw, so the mask matters.
// ORACLE BEGIN rand_seed1
static const uint32_t rand_seed1[21] = {
    346u,   130u,  10982u, 1090u,  11656u, 7117u, 17595u, 6415u,  22948u, 31126u,     9004u,
    14558u, 3571u, 22879u, 18492u, 1360u,  5412u, 26721u, 22463u, 25047u, 1641484573u};
// ORACLE END

UTEST(brand, rand_seed1)
{
    BorlandRand r = {1u};
    bool high_bit_seen = false;
    for (int i = 0; i < 20; i++) {
        int16_t d = brand_rand(&r);
        EXPECT_EQ((uint32_t)d, rand_seed1[i]);
        EXPECT_GE((int)d, 0);
        high_bit_seen = high_bit_seen || (r.seed & 0x80000000u) != 0u;
    }
    EXPECT_EQ(r.seed, rand_seed1[20]);
    EXPECT_TRUE(high_bit_seen);
}

// rand_high: from seed 80000000h five draws, from FFFFFFFFh five draws.
// ORACLE BEGIN rand_high
static const uint32_t rand_high[12] = {2147483648u, 0u,     346u, 130u,   10982u, 1090u,
                                       4294967295u, 32421u, 561u, 22046u, 20874u, 23292u};
// ORACLE END

UTEST(brand, rand_high)
{
    for (int part = 0; part < 2; part++) {
        const uint32_t *v = rand_high + part * 6;
        BorlandRand r = {v[0]};
        ASSERT_NE(r.seed & 0x80000000u, 0u);
        for (int i = 1; i <= 5; i++) {
            EXPECT_EQ((uint32_t)brand_rand(&r), v[i]);
        }
    }
}

// srand: the seed before, srand's argument, the seed after it, ten draws; srand's argument again
// and the seed after it.
// ORACLE BEGIN srand
static const uint32_t srand_vec[15] = {3735928559u, 17600u, 17600u, 128u,   5813u,
                                       21195u,      12442u, 863u,   12792u, 512u,
                                       17405u,      14737u, 31085u, 65535u, 65535u};
// ORACLE END

UTEST(brand, srand)
{
    BorlandRand r = {srand_vec[0]};
    ASSERT_NE(r.seed >> 16, 0u);
    brand_srand(&r, (uint16_t)srand_vec[1]);
    EXPECT_EQ(r.seed, srand_vec[2]);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ((uint32_t)brand_rand(&r), srand_vec[3 + i]);
    }
    ASSERT_NE(r.seed >> 16, 0u);
    brand_srand(&r, (uint16_t)srand_vec[13]);
    EXPECT_EQ(r.seed, srand_vec[14]);
}

// streams: stream A from seed 1 and stream B from 44C0h, drawn alternately: A, B, A, B, A, B.
// ORACLE BEGIN streams
static const uint32_t streams[6] = {346u, 128u, 130u, 5813u, 10982u, 21195u};
// ORACLE END

UTEST(brand, streams)
{
    g_rand.seed = 777u;
    BorlandRand a = {1u};
    BorlandRand b = {0u};
    brand_srand(&b, 0x44C0u);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ((uint32_t)brand_rand(&a), streams[2 * i]);
        EXPECT_EQ((uint32_t)brand_rand(&b), streams[2 * i + 1]);
    }
    EXPECT_EQ(g_rand.seed, 777u);
}

UTEST(brand, reset)
{
    g_rand.seed = 0xDEADBEEFu;
    BorlandRand other = {5u};
    util_reset();
    EXPECT_EQ(g_rand.seed, image_vec[0]);
    EXPECT_EQ(other.seed, 5u);
    EXPECT_EQ((uint32_t)brand_rand(&g_rand), image_vec[1]);
    EXPECT_EQ(other.seed, 5u);
    util_reset();
}

// ------------------------------------------------------------------------------------ dos_time

// A date and time with dos_time's expected value.
typedef struct TimeRow {
    uint16_t year;
    uint8_t month, day, hour, minute, second, hundredths;
    uint32_t value;
} TimeRow;

static uint32_t row_time(const TimeRow *row)
{
    DosDateTime d = {row->year,   row->month,  row->day,       row->hour,
                     row->minute, row->second, row->hundredths};
    return dos_time(&d);
}

// The rows whose dos_time differs from the expected value, each printed.
static int bad_rows(const TimeRow *rows, int n)
{
    int bad = 0;
    for (int i = 0; i < n; i++) {
        uint32_t got = row_time(&rows[i]);
        if (got != rows[i].value) {
            printf("  %u-%u-%u %u:%u:%u.%u: dos_time %lu, expected %lu\n", (unsigned)rows[i].year,
                   (unsigned)rows[i].month, (unsigned)rows[i].day, (unsigned)rows[i].hour,
                   (unsigned)rows[i].minute, (unsigned)rows[i].second, (unsigned)rows[i].hundredths,
                   (unsigned long)got, (unsigned long)rows[i].value);
            bad++;
        }
    }
    return bad;
}

// The row of `rows` with this date and time, or NULL.
static const TimeRow *find_row(const TimeRow *rows, int n, int year, int month, int day, int hour,
                               int minute, int second)
{
    for (int i = 0; i < n; i++) {
        const TimeRow *r = &rows[i];
        if (r->year == year && r->month == month && r->day == day && r->hour == hour &&
            r->minute == minute && r->second == second) {
            return r;
        }
    }
    return NULL;
}

// dos_time_ta: TA-1.0.1.1 §8's date (daylight time), with hundredths 99, at 08:07:13; month and
// day swapped (1993-01-06) against 06-01, both at 12:00.
// ORACLE BEGIN dos_time_ta
static const TimeRow dos_time_ta[] = {
    {1993, 6, 1, 8, 0, 0, 0, 738936000u},  {1993, 6, 1, 8, 0, 0, 99, 738936000u},
    {1993, 6, 1, 8, 7, 13, 0, 738936433u}, {1993, 1, 6, 12, 0, 0, 0, 726339600u},
    {1993, 6, 1, 12, 0, 0, 0, 738950400u},
};
// ORACLE END

UTEST(brand, dos_time_ta)
{
    ASSERT_EQ(COUNT(dos_time_ta), 5);
    EXPECT_EQ(bad_rows(dos_time_ta, COUNT(dos_time_ta)), 0);
    // The seed the original's start takes from it: the low word.
    EXPECT_EQ(dos_time_ta[0].value & 0xFFFFu, 0x44C0u);
    EXPECT_NE(dos_time_ta[3].value, dos_time_ta[4].value);
}

// dos_time_dst: each pair crosses a boundary of __isDST's rule (the last Sunday of April before
// 1987, the first from 1987, the last Sunday of October), the leap adjust (2004), the rule the
// original keeps after 2007 (2026), the unsigned weekday (2065) and the 16-bit 365 * year (2200).
// April and October of 1960, where the year since 1970 is negative as a 16-bit value: April's rule
// from 1987 (a signed compare) and the leap count (a floor, as `sar`) read it signed.
// ORACLE BEGIN dos_time_dst
static const TimeRow dos_time_dst[] = {
    {1993, 4, 3, 23, 59, 59, 0, 733899599u},  {1993, 4, 4, 1, 59, 59, 0, 733906799u},
    {1993, 4, 4, 2, 0, 0, 0, 733903200u},     {1993, 10, 30, 12, 0, 0, 0, 751996800u},
    {1993, 10, 31, 1, 59, 59, 0, 752047199u}, {1993, 10, 31, 2, 0, 0, 0, 752050800u},
    {1993, 11, 1, 0, 0, 0, 0, 752130000u},    {1986, 4, 6, 12, 0, 0, 0, 513190800u},
    {1986, 4, 27, 1, 59, 59, 0, 514969199u},  {1986, 4, 27, 2, 0, 0, 0, 514965600u},
    {1987, 4, 4, 12, 0, 0, 0, 544554000u},    {1987, 4, 5, 1, 59, 59, 0, 544604399u},
    {1987, 4, 5, 2, 0, 0, 0, 544600800u},     {1992, 4, 5, 1, 0, 0, 0, 702453600u},
    {1992, 4, 5, 2, 0, 0, 0, 702453600u},     {1992, 10, 25, 1, 0, 0, 0, 719989200u},
    {1992, 10, 25, 2, 0, 0, 0, 719996400u},   {2004, 10, 31, 1, 0, 0, 0, 1099198800u},
    {2026, 3, 8, 12, 0, 0, 0, 1772989200u},   {2026, 4, 5, 2, 0, 0, 0, 1775368800u},
    {2026, 10, 25, 1, 0, 0, 0, 1792904400u},  {2026, 11, 1, 1, 0, 0, 0, 1793512800u},
    {2065, 10, 26, 12, 0, 0, 0, 3023802000u}, {2200, 10, 20, 12, 0, 0, 0, 2988610304u},
    {2200, 10, 26, 12, 0, 0, 0, 2989132304u}, {1960, 4, 15, 12, 0, 0, 0, 3988481296u},
    {1960, 10, 27, 1, 0, 0, 0, 4005286096u},  {1960, 10, 28, 1, 0, 0, 0, 4005372496u},
};
// ORACLE END

UTEST(brand, dos_time_dst)
{
    ASSERT_EQ(COUNT(dos_time_dst), 28);
    EXPECT_EQ(bad_rows(dos_time_dst, COUNT(dos_time_dst)), 0);
}

// dos_time_months: the 1st of each month of 1993 at 12:00, which crosses every table entry, then
// the edges of years, leap days and the original's leap rule (2100).
// ORACLE BEGIN dos_time_months
static const TimeRow dos_time_months[] = {
    {1993, 1, 1, 12, 0, 0, 0, 725907600u},     {1993, 2, 1, 12, 0, 0, 0, 728586000u},
    {1993, 3, 1, 12, 0, 0, 0, 731005200u},     {1993, 4, 1, 12, 0, 0, 0, 733683600u},
    {1993, 5, 1, 12, 0, 0, 0, 736272000u},     {1993, 6, 1, 12, 0, 0, 0, 738950400u},
    {1993, 7, 1, 12, 0, 0, 0, 741542400u},     {1993, 8, 1, 12, 0, 0, 0, 744220800u},
    {1993, 9, 1, 12, 0, 0, 0, 746899200u},     {1993, 10, 1, 12, 0, 0, 0, 749491200u},
    {1993, 11, 1, 12, 0, 0, 0, 752173200u},    {1993, 12, 1, 12, 0, 0, 0, 754765200u},
    {1993, 1, 1, 0, 0, 0, 0, 725864400u},      {1993, 2, 28, 12, 0, 0, 0, 730918800u},
    {1993, 12, 31, 23, 59, 59, 0, 757400399u}, {1994, 1, 1, 0, 0, 0, 0, 757400400u},
    {1992, 2, 29, 12, 0, 0, 0, 699382800u},    {1992, 3, 1, 0, 0, 0, 0, 699426000u},
    {1992, 12, 31, 12, 0, 0, 0, 725821200u},   {1992, 12, 31, 23, 59, 59, 0, 725864399u},
    {1992, 11, 5, 12, 0, 0, 0, 720982800u},    {1984, 2, 29, 0, 0, 0, 0, 446878800u},
    {2000, 2, 29, 12, 0, 0, 0, 951843600u},    {2100, 2, 29, 12, 0, 0, 0, 4107603600u},
    {2100, 3, 1, 12, 0, 0, 0, 4107690000u},
};
// ORACLE END

UTEST(brand, dos_time_months)
{
    ASSERT_EQ(COUNT(dos_time_months), 25);
    EXPECT_EQ(bad_rows(dos_time_months, COUNT(dos_time_months)), 0);
    // Twelve distinct firsts of the month, rising.
    for (int m = 1; m < 12; m++) {
        EXPECT_LT(dos_time_months[m - 1].value, dos_time_months[m].value);
    }
}

// dos_time_years: 1980's edges, the floor of the 4-year blocks before 1980, 1970, year 0 and
// 65535, 2038's edge of int32_t, DOS's last second, bytes at 255 and a month of 0.
// A month byte of 200, which cbw reads as -56: no month is summed and no leap day added (an
// unsigned month would give 726,685,200).
// ORACLE BEGIN dos_time_years
static const TimeRow dos_time_years[] = {
    {1980, 1, 1, 0, 0, 0, 0, 315550800u},       {1980, 12, 31, 23, 59, 59, 0, 347173199u},
    {1981, 1, 1, 0, 0, 0, 0, 347173200u},       {1979, 12, 31, 23, 59, 59, 0, 315550799u},
    {1970, 1, 1, 0, 0, 0, 0, 18000u},           {0, 1, 1, 0, 0, 0, 0, 2256012240u},
    {65535, 7, 1, 12, 0, 0, 0, 2240154240u},    {2038, 1, 18, 22, 14, 7, 0, 2147483647u},
    {2038, 1, 18, 22, 14, 8, 0, 2147483648u},   {2107, 12, 31, 23, 59, 59, 0, 59956303u},
    {1993, 6, 1, 255, 255, 255, 0, 739840755u}, {1993, 0, 15, 12, 0, 0, 0, 727117200u},
    {1992, 200, 10, 12, 0, 0, 0, 695062800u},
};
// ORACLE END

UTEST(brand, dos_time_years)
{
    ASSERT_EQ(COUNT(dos_time_years), 13);
    EXPECT_EQ(bad_rows(dos_time_years, COUNT(dos_time_years)), 0);
}

// dos_time_tables (TA-1.0.1.1 AD-18 (h)): inputs whose table reads leave the tables. Each value is
// the original's value of a calendar-equal date that stays inside them (1994-01-01, 1992-12-31
// 12:00, 1992-11-05 12:00; for year 0, month 0, day 0, 0000-01-01 less 86,400); the first two are
// the original's own values too.
// ORACLE BEGIN dos_time_tables
static const TimeRow dos_time_tables[] = {
    {1993, 13, 1, 0, 0, 0, 0, 757400400u},   {1993, 12, 32, 0, 0, 0, 0, 757400400u},
    {1993, 20, 1, 0, 0, 0, 0, 757400400u},   {1993, 1, 0, 12, 0, 0, 0, 725821200u},
    {1993, 1, 200, 12, 0, 0, 0, 720982800u}, {0, 0, 0, 0, 0, 0, 0, 2255925840u},
};
// ORACLE END

UTEST(brand, dos_time_tables)
{
    ASSERT_EQ(COUNT(dos_time_tables), 6);
    EXPECT_EQ(bad_rows(dos_time_tables, COUNT(dos_time_tables)), 0);
    // The calendar-equal dates, through the port too.
    const TimeRow *jan1 = find_row(dos_time_months, COUNT(dos_time_months), 1994, 1, 1, 0, 0, 0);
    const TimeRow *dec31 =
        find_row(dos_time_months, COUNT(dos_time_months), 1992, 12, 31, 12, 0, 0);
    const TimeRow *nov5 = find_row(dos_time_months, COUNT(dos_time_months), 1992, 11, 5, 12, 0, 0);
    const TimeRow *year0 = find_row(dos_time_years, COUNT(dos_time_years), 0, 1, 1, 0, 0, 0);
    ASSERT_TRUE(jan1 != NULL && dec31 != NULL && nov5 != NULL && year0 != NULL);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(row_time(&dos_time_tables[i]), row_time(jan1));
    }
    EXPECT_EQ(row_time(&dos_time_tables[3]), row_time(dec31));
    EXPECT_EQ(row_time(&dos_time_tables[4]), row_time(nov5));
    EXPECT_EQ(row_time(&dos_time_tables[5]), row_time(year0) - 86400u);
}

// ---------------------------------------------------------------------------------- brand_time

// time_virtual: brand_time at 08:07:13, 08:07:14 and 08:07:15 on 1993-06-01; the seed TA-1.0.1.1
// §4.6's start takes at 08:00:00, and its first two draws.
// ORACLE BEGIN time_virtual
static const uint32_t time_virtual[6] = {738936433u, 738936434u, 738936435u, 17600u, 128u, 5813u};
// ORACLE END

UTEST(brand, time_virtual)
{
    static const HostDateTime clock = {1993, 6, 1, 8, 7, 13, 99};
    host_use_virtual_time(&clock, NULL, NULL);
    HostDateTime now = {0, 0, 0, 0, 0, 0, 0};
    host_local_time(&now);
    ASSERT_EQ((int)now.year, 1993);
    ASSERT_EQ((int)now.hundredths, 99);

    EXPECT_EQ((uint32_t)brand_time(NULL), time_virtual[0]);
    int32_t t = 5;
    int32_t got = brand_time(&t);
    EXPECT_EQ(got, t);
    EXPECT_EQ((uint32_t)t, time_virtual[0]);

    // A live read: each call reads host's clock.
    host_advance_to_ns(3 * S / 2);
    EXPECT_EQ((uint32_t)brand_time(NULL), time_virtual[1]);
    host_advance_to_ns(2 * S);
    EXPECT_EQ((uint32_t)brand_time(NULL), time_virtual[2]);

    // A main's srand(time(NULL)).
    static const HostDateTime clock_0800 = {1993, 6, 1, 8, 0, 0, 0};
    host_use_virtual_time(&clock_0800, NULL, NULL);
    brand_srand(&g_rand, (uint16_t)brand_time(NULL));
    EXPECT_EQ(g_rand.seed, time_virtual[3]);
    EXPECT_EQ((uint32_t)brand_rand(&g_rand), time_virtual[4]);
    EXPECT_EQ((uint32_t)brand_rand(&g_rand), time_virtual[5]);
    util_reset();
}

// time_2038: 2038-01-18 22:14:07 and one second later.
// ORACLE BEGIN time_2038
static const uint32_t time_2038[2] = {2147483647u, 2147483648u};
// ORACLE END

UTEST(brand, time_2038)
{
    static const HostDateTime clock = {2038, 1, 18, 22, 14, 7, 0};
    host_use_virtual_time(&clock, NULL, NULL);
    int32_t before = brand_time(NULL);
    EXPECT_EQ((uint32_t)before, time_2038[0]);
    EXPECT_EQ(before, INT32_MAX);
    host_advance_to_ns(1 * S);
    int32_t after = brand_time(NULL);
    EXPECT_EQ((uint32_t)after, time_2038[1]);
    EXPECT_EQ(after, INT32_MIN);
    EXPECT_EQ((uint16_t)after, 0u);
}

// time_fallback (AD-18 (h)): host's zero date and time, year 0, month 0, day 0.
// ORACLE BEGIN time_fallback
static const uint32_t time_fallback[1] = {2255925840u};
// ORACLE END

UTEST(brand, time_fallback)
{
    // Month 13 is no date: host_local_time gives its zero fallback.
    static const HostDateTime clock = {1993, 13, 1, 8, 0, 0, 0};
    host_use_virtual_time(&clock, NULL, NULL);
    HostDateTime now = {1, 1, 1, 1, 1, 1, 1};
    host_local_time(&now);
    ASSERT_EQ((int)now.year, 0);
    ASSERT_EQ((int)now.month, 0);
    ASSERT_EQ((int)now.day, 0);
    int32_t t = brand_time(NULL);
    EXPECT_EQ((uint32_t)t, time_fallback[0]);
    EXPECT_EQ(t, -2039041456);
}

// ------------------------------------------------------------------------------------- qsort

#define MAX_RECORDS 24
#define LOG_MAX 256

// The comparator's log: the tag bytes (byte 0) of each call's two records.
static uint8_t cmp_log[LOG_MAX][2];
static int cmp_calls;
static bool cmp_overflow;

static void log_clear(void)
{
    memset(cmp_log, 0, sizeof cmp_log);
    cmp_calls = 0;
    cmp_overflow = false;
}

// Shaped like OTC's init_order_cmp: the difference of the key bytes (byte 1), lowest first.
static int16_t key_cmp(const void *a, const void *b)
{
    const uint8_t *pa = a;
    const uint8_t *pb = b;
    if (cmp_calls < LOG_MAX) {
        cmp_log[cmp_calls][0] = pa[0];
        cmp_log[cmp_calls][1] = pb[0];
    } else {
        cmp_overflow = true;
    }
    cmp_calls++;
    return (int16_t)(pa[1] - pb[1]);
}

// Record i of width bytes: {i, key, 80h | i, 40h | i, 20h | i}, cut to the width.
static void make_record(uint8_t *out, int i, uint8_t key, int width)
{
    const uint8_t full[5] = {(uint8_t)i, key, (uint8_t)(0x80 | i), (uint8_t)(0x40 | i),
                             (uint8_t)(0x20 | i)};
    memcpy(out, full, (size_t)width);
}

static void make_records(uint8_t *buf, const uint8_t *keys, int n, int width)
{
    for (int i = 0; i < n; i++) {
        make_record(buf + i * width, i, keys[i], width);
    }
}

// The tags in sorted order; false when a record's bytes were split or a tag is no record's.
static bool sorted_tags(const uint8_t *buf, const uint8_t *keys, int n, int width, uint8_t *tags)
{
    for (int j = 0; j < n; j++) {
        uint8_t tag = buf[j * width];
        if (tag >= n) {
            return false;
        }
        uint8_t rec[5];
        make_record(rec, tag, keys[tag], width);
        if (memcmp(buf + j * width, rec, (size_t)width) != 0) {
            return false;
        }
        tags[j] = tag;
    }
    return true;
}

// A stable sort's order of the keys (insertion sort), to show an expected order differs from it.
static void stable_order(const uint8_t *keys, int n, uint8_t *out)
{
    for (int i = 0; i < n; i++) {
        int j = i;
        while (j > 0 && keys[out[j - 1]] > keys[i]) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = (uint8_t)i;
    }
}

static bool has_equal_keys(const uint8_t *keys, int n)
{
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (keys[i] == keys[j]) {
                return true;
            }
        }
    }
    return false;
}

// Sorts keys' records at width: the tags in order, and the log in cmp_log. False when the records
// came apart.
static bool sort_records(const uint8_t *keys, int n, int width, uint8_t *tags)
{
    uint8_t buf[MAX_RECORDS * 5];
    make_records(buf, keys, n, width);
    log_clear();
    brand_qsort(buf, (uint16_t)n, (uint16_t)width, key_cmp);
    return sorted_tags(buf, keys, n, width, tags);
}

// qsort_q1: ten records of width 3 with repeated keys.
// ORACLE BEGIN qsort_q1_keys
static const uint8_t qsort_q1_keys[10] = {0, 2, 2, 3, 1, 3, 3, 1, 0, 1};
// ORACLE END
// ORACLE BEGIN qsort_q1_order
static const uint8_t qsort_q1_order[10] = {0, 8, 4, 7, 9, 2, 1, 5, 6, 3};
// ORACLE END
// ORACLE BEGIN qsort_q1_log
static const uint8_t qsort_q1_log[50] = {5, 9, 9, 0, 1, 9, 9, 5, 9, 8, 2, 9, 9, 7, 7, 9, 3,
                                         9, 9, 2, 9, 6, 9, 0, 4, 9, 0, 8, 0, 4, 4, 8, 2, 5,
                                         2, 3, 3, 5, 6, 3, 2, 3, 1, 3, 5, 3, 2, 3, 2, 1};
// ORACLE END

// Sorts Q1's keys at width and checks the order and the log against Q1's.
static void check_q1(int *utest_result, int width)
{
    const int n = COUNT(qsort_q1_keys);
    uint8_t tags[MAX_RECORDS];
    ASSERT_TRUE(sort_records(qsort_q1_keys, n, width, tags));
    EXPECT_EQ(memcmp(tags, qsort_q1_order, (size_t)n), 0);
    EXPECT_FALSE(cmp_overflow);
    ASSERT_EQ(cmp_calls, COUNT(qsort_q1_log) / 2);
    EXPECT_EQ(memcmp(cmp_log, qsort_q1_log, sizeof qsort_q1_log), 0);
}

UTEST(brand, qsort_q1)
{
    const int n = COUNT(qsort_q1_keys);
    ASSERT_EQ(n, 10);
    ASSERT_TRUE(has_equal_keys(qsort_q1_keys, n));
    uint8_t stable[MAX_RECORDS];
    stable_order(qsort_q1_keys, n, stable);
    ASSERT_NE(memcmp(stable, qsort_q1_order, (size_t)n), 0);
    check_q1(utest_result, 3);
}

// qsort_widths: Q1's keys at widths 2, 4 and 5 give Q1's order and log, every byte carried along.
// ORACLE BEGIN qsort_widths
static const int qsort_widths[3] = {2, 4, 5};
// ORACLE END

UTEST(brand, qsort_widths)
{
    for (int i = 0; i < COUNT(qsort_widths); i++) {
        check_q1(utest_result, qsort_widths[i]);
    }
}

// qsort_equal: seven equal keys.
// ORACLE BEGIN qsort_equal_order
static const uint8_t qsort_equal_order[7] = {0, 1, 2, 3, 4, 5, 6};
// ORACLE END
// ORACLE BEGIN qsort_equal_log
static const uint8_t qsort_equal_log[20] = {3, 6, 3, 0, 0, 6, 1, 0, 2, 0,
                                            3, 0, 4, 0, 5, 0, 6, 0, 6, 0};
// ORACLE END

UTEST(brand, qsort_equal)
{
    const uint8_t keys[7] = {7, 7, 7, 7, 7, 7, 7};
    uint8_t tags[MAX_RECORDS];
    ASSERT_TRUE(sort_records(keys, 7, 3, tags));
    EXPECT_EQ(memcmp(tags, qsort_equal_order, 7), 0);
    ASSERT_EQ(cmp_calls, COUNT(qsort_equal_log) / 2);
    EXPECT_EQ(memcmp(cmp_log, qsort_equal_log, sizeof qsort_equal_log), 0);
}

// qsort_initiatives: OTC's turn order of 24 figures, initiative = rand * 100 / 32768 for the first
// 24 draws after srand(44C0h) (combat_initiative_roll).
// ORACLE BEGIN qsort_initiatives_keys
static const uint8_t qsort_initiatives_keys[24] = {0,  17, 64, 37, 2,  39, 1,  53, 44, 94, 12, 52,
                                                   99, 81, 19, 3,  26, 19, 86, 54, 82, 38, 32, 13};
// ORACLE END
// ORACLE BEGIN qsort_initiatives_order
static const uint8_t qsort_initiatives_order[24] = {0,  6, 4, 15, 10, 23, 1, 17, 14, 16, 22, 3,
                                                    21, 5, 8, 11, 7,  19, 2, 13, 20, 18, 9,  12};
// ORACLE END
// ORACLE BEGIN qsort_initiatives_log
static const uint8_t qsort_initiatives_log[218] = {
    12, 23, 23, 0,  1,  23, 23, 12, 23, 22, 23, 21, 23, 20, 23, 19, 23, 18, 23, 17, 23, 16,
    23, 15, 2,  23, 23, 14, 23, 13, 23, 0,  3,  23, 23, 11, 23, 10, 4,  23, 5,  23, 23, 9,
    23, 8,  23, 7,  23, 6,  5,  23, 0,  4,  0,  6,  6,  4,  15, 6,  6,  4,  6,  10, 6,  0,
    15, 6,  10, 4,  4,  15, 15, 10, 1,  12, 1,  5,  5,  12, 7,  5,  5,  12, 5,  22, 8,  5,
    5,  21, 9,  5,  5,  20, 5,  19, 5,  18, 5,  17, 3,  5,  11, 5,  5,  16, 2,  5,  5,  1,
    13, 5,  5,  14, 13, 5,  17, 1,  1,  14, 14, 17, 22, 14, 14, 17, 17, 14, 21, 14, 14, 22,
    14, 16, 14, 3,  14, 1,  21, 14, 16, 22, 16, 21, 21, 22, 3,  22, 22, 21, 22, 16, 3,  22,
    3,  21, 19, 12, 19, 13, 13, 12, 2,  13, 11, 13, 9,  13, 13, 12, 13, 7,  18, 13, 13, 8,
    19, 13, 20, 13, 20, 13, 9,  12, 9,  20, 18, 9,  20, 9,  12, 9,  12, 9,  20, 18, 11, 8,
    8,  19, 19, 11, 2,  11, 11, 19, 11, 7,  11, 8,  2,  11, 7,  19, 7,  2,  2,  19};
// ORACLE END

UTEST(brand, qsort_initiatives)
{
    const int n = COUNT(qsort_initiatives_keys);
    ASSERT_EQ(n, 24);
    // The keys are the generator's.
    BorlandRand r = {0u};
    brand_srand(&r, 0x44C0u);
    for (int i = 0; i < n; i++) {
        EXPECT_EQ((int)brand_rand(&r) * 100 / 32768, (int)qsort_initiatives_keys[i]);
    }
    ASSERT_TRUE(has_equal_keys(qsort_initiatives_keys, n));
    uint8_t stable[MAX_RECORDS];
    stable_order(qsort_initiatives_keys, n, stable);
    ASSERT_NE(memcmp(stable, qsort_initiatives_order, (size_t)n), 0);

    uint8_t tags[MAX_RECORDS];
    ASSERT_TRUE(sort_records(qsort_initiatives_keys, n, 3, tags));
    EXPECT_EQ(memcmp(tags, qsort_initiatives_order, (size_t)n), 0);
    EXPECT_FALSE(cmp_overflow);
    ASSERT_EQ(cmp_calls, COUNT(qsort_initiatives_log) / 2);
    EXPECT_EQ(memcmp(cmp_log, qsort_initiatives_log, sizeof qsort_initiatives_log), 0);
}

// One small sort: records of 3 bytes sorted with n elements at `width`; the tags after, the
// comparator's calls and their log (each padded with 0).
typedef struct SmallCase {
    uint16_t n, width;
    uint8_t keys[5], order[5];
    uint8_t calls;
    uint8_t log[6];
} SmallCase;

// qsort_small: n = 0, 1, 2 (twice), 3 (twice), and width 0 with n = 5.
// ORACLE BEGIN qsort_small
static const SmallCase qsort_small[7] = {
    {0, 3, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {0, 0, 0, 0, 0, 0}},
    {1, 3, {5, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, 0, {0, 0, 0, 0, 0, 0}},
    {2, 3, {1, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, 1, {0, 1, 0, 0, 0, 0}},
    {2, 3, {0, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, 1, {0, 1, 0, 0, 0, 0}},
    {3, 3, {1, 1, 1, 0, 0}, {1, 0, 2, 0, 0}, 3, {1, 2, 1, 0, 0, 2}},
    {3, 3, {0, 1, 0, 0, 0}, {2, 0, 1, 0, 0}, 3, {1, 2, 2, 0, 0, 1}},
    {5, 0, {4, 3, 2, 1, 0}, {0, 1, 2, 3, 4}, 0, {0, 0, 0, 0, 0, 0}},
};
// ORACLE END

UTEST(brand, qsort_small)
{
    for (int c = 0; c < COUNT(qsort_small); c++) {
        const SmallCase *sc = &qsort_small[c];
        uint8_t buf[5 * 3];
        memset(buf, 0xEE, sizeof buf);
        make_records(buf, sc->keys, sc->n, 3);
        log_clear();
        brand_qsort(buf, sc->n, sc->width, key_cmp);
        uint8_t tags[5] = {0, 0, 0, 0, 0};
        char msg[32];
        snprintf(msg, sizeof msg, "case %d", c);
        ASSERT_TRUE_MSG(sorted_tags(buf, sc->keys, sc->n, 3, tags), msg);
        EXPECT_EQ_MSG(memcmp(tags, sc->order, sc->n), 0, msg);
        ASSERT_EQ_MSG(cmp_calls, (int)sc->calls, msg);
        EXPECT_EQ_MSG(memcmp(cmp_log, sc->log, (size_t)sc->calls * 2u), 0, msg);
        // Nothing past the n records changed.
        for (int i = sc->n * 3; i < (int)sizeof buf; i++) {
            EXPECT_EQ_MSG((int)buf[i], 0xEE, msg);
        }
    }
}

// qsort_bounds: Q1 and the initiatives sorted inside a buffer with 8 guard bytes of A5h on each
// side; the last element ends just before the upper guard.
UTEST(brand, qsort_bounds)
{
    static const struct {
        const uint8_t *keys;
        int n;
        const uint8_t *order;
    } sorts[2] = {{qsort_q1_keys, 10, qsort_q1_order},
                  {qsort_initiatives_keys, 24, qsort_initiatives_order}};
    for (int s = 0; s < 2; s++) {
        uint8_t buf[8 + MAX_RECORDS * 3 + 8];
        const int n = sorts[s].n;
        const int end = 8 + n * 3;
        memset(buf, 0xA5, sizeof buf);
        make_records(buf + 8, sorts[s].keys, n, 3);
        log_clear();
        brand_qsort(buf + 8, (uint16_t)n, 3, key_cmp);
        uint8_t tags[MAX_RECORDS];
        ASSERT_TRUE(sorted_tags(buf + 8, sorts[s].keys, n, 3, tags));
        EXPECT_EQ(memcmp(tags, sorts[s].order, (size_t)n), 0);
        for (int i = 0; i < 8; i++) {
            EXPECT_EQ((int)buf[i], 0xA5);
            EXPECT_EQ((int)buf[end + i], 0xA5);
        }
    }
}

// qsort_large (TA-1.0.1.1 AD-18 (i)): n records of 3 bytes {i & FFh, key, i >> 8}, whose keys are
// OTC's initiatives of the first n draws after srand(seed): more than 255 elements and more than
// 65,535 bytes, so the top level's offsets of the last element, the middle and the end all pass
// the 16 bits at which the original's wrapped. The keys must come out non-decreasing and every
// record whole. The original cannot sort an array this large, so the comparator's calls and the
// array's FNV-1a hash after the sort are the static model's under AD-18 (i): {n, width, seed,
// calls, hash}.
// ORACLE BEGIN qsort_large
static const uint32_t qsort_large[5] = {45000u, 3u, 17600u, 342298u, 4148586705u};
// ORACLE END

#define LARGE_MAX 45000
#define LARGE_GUARD 8

// FNV-1a, 32-bit.
static uint32_t large_hash(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

UTEST(brand, qsort_large)
{
    static uint8_t keys[LARGE_MAX];
    static uint8_t buf[LARGE_GUARD + LARGE_MAX * 3 + LARGE_GUARD];
    static bool seen[LARGE_MAX];
    const int n = (int)qsort_large[0];
    const int width = (int)qsort_large[1];
    ASSERT_EQ(width, 3);
    ASSERT_LE(n, LARGE_MAX);
    ASSERT_GT(n, 0xFF);
    ASSERT_GT(n * width, 0xFFFF);
    ASSERT_GT((n >> 1) * width, 0xFFFF);
    uint8_t *const arr = buf + LARGE_GUARD;
    const size_t bytes = (size_t)n * (size_t)width;

    // The inputs: unsorted, with equal keys, each record's index in its bytes 0 and 2.
    BorlandRand r = {0u};
    brand_srand(&r, (uint16_t)qsort_large[2]);
    int count[256] = {0};
    int descents = 0;
    for (int i = 0; i < n; i++) {
        keys[i] = (uint8_t)((int)brand_rand(&r) * 100 / 32768);
        count[keys[i]]++;
        descents += i > 0 && keys[i - 1] > keys[i];
    }
    int distinct = 0;
    for (int k = 0; k < 256; k++) {
        distinct += count[k] != 0;
    }
    ASSERT_GT(descents, 0);
    ASSERT_GT(distinct, 1);
    ASSERT_LT(distinct, n);
    memset(buf, 0xA5, sizeof buf);
    for (int i = 0; i < n; i++) {
        uint8_t *rec = arr + (size_t)i * 3u;
        rec[0] = (uint8_t)i;
        rec[1] = keys[i];
        rec[2] = (uint8_t)(i >> 8);
    }

    log_clear();
    brand_qsort(arr, (uint16_t)n, (uint16_t)width, key_cmp);

    // Non-decreasing keys; each record whole, its index once, its key its own.
    memset(seen, 0, sizeof seen);
    int out_of_order = 0;
    int broken = 0;
    for (int j = 0; j < n; j++) {
        const uint8_t *rec = arr + (size_t)j * 3u;
        out_of_order += j > 0 && arr[(size_t)(j - 1) * 3u + 1u] > rec[1];
        const int i = rec[0] | (rec[2] << 8);
        if (i >= n || seen[i] || rec[1] != keys[i]) {
            broken++;
        } else {
            seen[i] = true;
        }
    }
    EXPECT_EQ(out_of_order, 0);
    EXPECT_EQ(broken, 0);
    for (int i = 0; i < LARGE_GUARD; i++) {
        EXPECT_EQ((int)buf[i], 0xA5);
        EXPECT_EQ((int)arr[bytes + (size_t)i], 0xA5);
    }
    // Borland's own order of the equal keys, through the comparator's calls and the array.
    EXPECT_EQ((uint32_t)cmp_calls, qsort_large[3]);
    EXPECT_EQ(large_hash(arr, bytes), qsort_large[4]);
}

// Byte 0 compared: records of one byte.
static int16_t byte_cmp(const void *a, const void *b)
{
    return (int16_t)(*(const uint8_t *)a - *(const uint8_t *)b);
}

// qsort_width1: Exchange of one byte, the original's odd byte with no word after it. Distinct
// keys have one sorted order, so any sort's result is the original's.
UTEST(brand, qsort_width1)
{
    uint8_t bytes[8] = {5, 3, 7, 1, 6, 0, 4, 2};
    ASSERT_GT((int)bytes[0], (int)bytes[1]);
    brand_qsort(bytes, 8, 1, byte_cmp);
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ((int)bytes[i], i);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
