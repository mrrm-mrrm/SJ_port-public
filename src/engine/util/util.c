// [DR-1.0.1 #27] [DR-1.0.1 #41] [DR-1.0.1 #45] [DR-1.0.1 #107] Module engine/util: Borland's rand,
// srand, time and qsort, ported step for step from the original's machine code (TA-1.0.1.1 §4.6,
// AD-11, AD-18 (h) and (i); TA-1.0.1 §4.5; GD-1.0.1 RL-5, RL-8; coding plan CP_41 D-1 to D-7). #45
// adds the traced forms of rand and srand under SJPORT_TRACE (TA-1.0.1.1 §4.6, AD-16; coding plan
// CP_45 D-7). #107 adds Borland's strupr (TA-1.0.1.4 AD-11). The #27 anchor's check of AD-1's
// standard stays.
#include "engine/util/util.h"
#include "engine/util/brand.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h> // [DR-1.0.1 #74] memset

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #41] The process's stream: the original's g_rand_seed (SJ DGROUP:278C, OTC 39DE, SF3
// 631C), image {1}.
BorlandRand g_rand = {1};

// [DR-1.0.1 #41] The original's date tables as its DGROUP holds them (SJ DGROUP:28B8 and 28C4, OTC
// 3A98 and 3AA4, SF3 63D6 and 63E2): the days of each month of a common year, and the days before
// each month.
static const uint8_t g_days_in_month[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static const uint16_t g_days_before_month[13] = {0,   31,  59,  90,  120, 151, 181,
                                                 212, 243, 273, 304, 334, 365};

// [DR-1.0.1 #41] tzset's default without TZ, which the game never sets: 18000 seconds west of UTC
// (US Eastern time); its daylight 1 means dostounix always asks brand_is_dst. tzname is never read
// (CP_41 D-1).
#define BRAND_TIMEZONE 18000u

// [DR-1.0.1 #41] [DR-1.0.1 #45] srand: the seed's high word becomes 0. The name is parenthesized
// because a function-like macro does not expand before ')': in trace builds brand.h's brand_srand
// macro would otherwise rename this definition (CP_45 D-7).
// Original: SJ srand (CODE_0000:0B1B)
void(brand_srand)(BorlandRand *r, uint16_t seed) { r->seed = seed; }

// [DR-1.0.1 #41] [DR-1.0.1 #45] rand: N_LXMUL@'s product is the low 32 bits, as uint32_t arithmetic
// wraps; the result is the high word's low 15 bits. Parenthesized as brand_srand.
// Original: SJ rand (CODE_0000:0B2C)
int16_t(brand_rand)(BorlandRand *r)
{
    r->seed = r->seed * 0x015A4E35u + 1u;
    return (int16_t)((r->seed >> 16) & 0x7FFFu);
}

#ifdef SJPORT_TRACE
// [DR-1.0.1 #45] TA-1.0.1.1 §4.6's traced rand (CP_45 D-7): one plain draw on r, then its value as
// a draw row under the caller's name.
int16_t brand_rand_traced(BorlandRand *r, const char *caller)
{
    int16_t v = (brand_rand)(r);
    trace_draw(caller, false, v);
    return v;
}

// [DR-1.0.1 #45] TA-1.0.1.1 §4.6's traced srand (CP_45 D-7): the plain seeding of r, then the
// 16-bit seed as a seed row under the caller's name.
void brand_srand_traced(BorlandRand *r, uint16_t seed, const char *caller)
{
    (brand_srand)(r, seed);
    trace_draw(caller, true, seed);
}
#endif

// [DR-1.0.1 #41] A 16-bit register read as signed, and a byte as cbw reads it, without C's
// implementation-defined conversion of an out-of-range value to a signed type (CODE_GUIDELINE
// §Data).
static int32_t brand_s16(uint16_t v) { return v < 0x8000u ? (int32_t)v : (int32_t)v - 0x10000; }
static int32_t brand_s8(uint8_t v) { return v < 0x80u ? (int32_t)v : (int32_t)v - 0x100; }

// [DR-1.0.1 #41] ⌊v / 4⌋, as `sar` shifts a signed register twice (C's `/` truncates toward 0, and
// `>>` of a negative value is implementation-defined).
static int32_t brand_floor4(int32_t v) { return v >= 0 ? v / 4 : -((-v + 3) / 4); }

// [DR-1.0.1 #41] g_days_in_month[i] as dostounix's loop reads it; an entry past the table counts 0
// days (AD-18 (h)), where the original read DGROUP's next bytes.
static uint16_t brand_days_in_month(int32_t i) { return i < 12 ? g_days_in_month[i] : 0u; }

// [DR-1.0.1 #41] __isDST's path with month 0, the one dostounix takes (its other path, with a
// month argument, serves only unixtodos, which the game never calls). yday is the 0-based day of
// the year, year counts from 1970, both as 16-bit registers: the US rule of 1987 (from hour 2 of
// the first Sunday of April, the last Sunday of April before 1987, until hour 2 of the last Sunday
// of October), with the original's 16-bit sums and unsigned tests. The month search ends after
// the 13 entries of g_days_before_month, which means no daylight time (AD-18 (h)): the original
// read on past the table and, for a day count of -1 in a common year, looped forever.
// Original: SJ __isDST (CODE_0000:456C)
static bool brand_is_dst(uint8_t hour, uint16_t yday, uint16_t year)
{
    uint16_t u = yday;
    if (yday >= 59u && ((uint16_t)(year + 70u) & 3u) == 0u) {
        u = (uint16_t)(u - 1u);
    }
    uint16_t month = 0;
    while (month < 13u && g_days_before_month[month] <= u) {
        month++;
    }
    if (month < 4u || month > 10u) {
        return false;
    }
    if (month != 4u && month != 10u) {
        return true;
    }
    // April's or October's last day of the week to count back from: from year 17 (1987, the year
    // read as signed) April ends its search at the 7th, for the first Sunday.
    uint16_t w = brand_s16(year) > 16 && month == 4u ? (uint16_t)(g_days_before_month[3] + 7u)
                                                     : g_days_before_month[month];
    if (((uint16_t)(year + 1970u) & 3u) != 0u) {
        w = (uint16_t)(w - 1u);
    }
    // The day count since 1970-01-01 (a Thursday) as `mul` and `div` compute it: unsigned 16-bit.
    uint16_t days = (uint16_t)(365u * year);
    days = (uint16_t)(days + (uint16_t)brand_floor4(brand_s16((uint16_t)(year + 1u))) + w + 4u);
    uint16_t sunday = (uint16_t)(w - days % 7u);
    if (month == 4u) {
        return yday > sunday || (yday == sunday && hour >= 2u);
    }
    return yday < sunday || (yday == sunday && hour <= 1u);
}

// [DR-1.0.1 #41] dostounix with timezone 18000 and daylight 1. Sums are uint32_t mod 2^32 and the
// day and hour counts uint16_t, as the original's registers; month and day are signed bytes (cbw),
// the 4-year blocks a floor (sar), the hours sign-extended (cwd). Every input gives a defined
// result; the table reads stay inside the tables (AD-18 (h)).
// Original: SJ dostounix (CODE_0000:4052)
uint32_t dos_time(const DosDateTime *local)
{
    uint16_t y = (uint16_t)(local->year - 1980u);
    uint32_t t = 315532800u + BRAND_TIMEZONE + (uint32_t)brand_floor4(brand_s16(y)) * 126230400u +
                 (uint32_t)(y & 3u) * 31536000u;
    if ((y & 3u) != 0u) {
        t += 86400u;
    }
    int32_t month = brand_s8(local->month);
    uint16_t days = 0;
    for (int32_t i = 0; i < month - 1; i++) {
        days = (uint16_t)(days + brand_days_in_month(i));
    }
    days = (uint16_t)(days + brand_s8(local->day) - 1);
    if (month > 2 && (local->year & 3u) == 0u) {
        days = (uint16_t)(days + 1u);
    }
    uint16_t hours = (uint16_t)(days * 24u + local->hour);
    if (brand_is_dst(local->hour, days, (uint16_t)(local->year - 1970u))) {
        hours = (uint16_t)(hours - 1u);
    }
    t += (uint32_t)(brand_s16(hours) * 3600);
    t += (uint32_t)local->minute * 60u + local->second;
    return t;
}

// [DR-1.0.1 #41] time(): host's local date and time (a live read, never cached) through dos_time.
// The uint32_t becomes int32_t by two's complement: values from 2^31 become v - 2^32, written
// without C's implementation-defined conversion.
// Original: SJ time (CODE_0000:137C)
int32_t brand_time(int32_t *timer)
{
    HostDateTime now;
    host_local_time(&now);
    DosDateTime local = {now.year,   now.month,  now.day,       now.hour,
                         now.minute, now.second, now.hundredths};
    uint32_t v = dos_time(&local);
    int32_t t = v <= (uint32_t)INT32_MAX ? (int32_t)v : (int32_t)(v - 0x80000000u) + INT32_MIN;
    if (timer != NULL) {
        *timer = t;
    }
    return t;
}

// [DR-1.0.1 #41] Swaps the width bytes of two elements (the original swaps an odd byte first, then
// words: the same bytes).
// Original: OTC Exchange (CODE_0000:32CA)
static void Exchange(unsigned char *leftP, unsigned char *rightP, uint16_t width)
{
    for (uint16_t i = 0; i < width; i++) {
        unsigned char b = leftP[i];
        leftP[i] = rightP[i];
        rightP[i] = b;
    }
}

// [DR-1.0.1 #41] Borland's quicksort step for step, as its disassembly runs: a pair compared and
// swapped; three or more get a median of three, and three end there; then Hoare's partition with
// Borland's block of keys equal to the pivot, swapped to the middle; the smaller part recursed,
// the other looped. The width and comparator are parameters (g_qsort_width, g_qsort_fcmp in the
// original), so no state outlives a call. Addresses are host pointers plus size_t offsets, which
// do not wrap at 64 KB (AD-18 (i)).
// Original: OTC qSortHelp (CODE_0000:32F8)
static void qSortHelp(unsigned char *pivotP, uint16_t nElem, uint16_t width, BrandCompare fcmp)
{
    const size_t w = width;
    while (nElem > 2u) {
        unsigned char *rightP = pivotP + (size_t)(nElem - 1u) * w;
        unsigned char *leftP = pivotP + (size_t)(nElem >> 1) * w; // the middle, first
        if (fcmp(leftP, rightP) > 0) {
            Exchange(leftP, rightP, width);
        }
        if (fcmp(leftP, pivotP) > 0) {
            Exchange(leftP, pivotP, width);
        } else if (fcmp(pivotP, rightP) > 0) {
            Exchange(pivotP, rightP, width);
        }
        if (nElem == 3u) {
            // The median is at pivotP: move it to the middle (two equal keys swap too).
            Exchange(pivotP, leftP, width);
            return;
        }
        unsigned char *pivotEnd = pivotP + w;
        leftP = pivotEnd;
        int16_t r;
        do {
            while ((r = fcmp(leftP, pivotP)) <= 0) {
                if (r == 0) {
                    Exchange(leftP, pivotEnd, width);
                    pivotEnd += w;
                }
                if (leftP >= rightP) {
                    goto qBreak;
                }
                leftP += w;
            }
            while (leftP < rightP) {
                r = fcmp(pivotP, rightP);
                if (r < 0) {
                    rightP -= w;
                } else {
                    Exchange(leftP, rightP, width);
                    if (r != 0) {
                        leftP += w;
                        rightP -= w;
                    }
                    break;
                }
            }
        } while (leftP < rightP);
    qBreak:
        if (fcmp(leftP, pivotP) <= 0) {
            leftP += w;
        }
        // The keys equal to the pivot, at [pivotP, pivotEnd), go just before leftP.
        unsigned char *pivotTemp = pivotP;
        unsigned char *leftTemp = leftP - w;
        while (pivotTemp < pivotEnd && leftTemp >= pivotEnd) {
            Exchange(pivotTemp, leftTemp, width);
            pivotTemp += w;
            leftTemp -= w;
        }
        // N_LDIV@'s signed quotients, their low words.
        uint16_t lNum = (uint16_t)((leftP - pivotEnd) / (ptrdiff_t)w);
        uint16_t nRight = (uint16_t)((pivotP + (size_t)nElem * w - leftP) / (ptrdiff_t)w);
        if (nRight < lNum) {
            qSortHelp(leftP, nRight, width, fcmp);
            nElem = lNum;
        } else {
            qSortHelp(pivotP, lNum, width, fcmp);
            pivotP = leftP;
            nElem = nRight;
        }
    }
    if (nElem == 2u) {
        unsigned char *rightP = pivotP + w;
        if (fcmp(pivotP, rightP) > 0) {
            Exchange(pivotP, rightP, width);
        }
    }
}

// [DR-1.0.1 #41] qsort: width 0 returns with no call.
// Original: OTC qsort (CODE_0000:3580)
void brand_qsort(void *base, uint16_t nelem, uint16_t width, BrandCompare fcmp)
{
    if (width == 0u) {
        return;
    }
    qSortHelp((unsigned char *)base, nelem, width, fcmp);
}

// [DR-1.0.1 #74] The games' shared formatting buffer, zero in the program image (TA-1.0.1.3 §4.4,
// §4.11).
char g_sprintf_buf[256];

// [DR-1.0.1 #107] Borland's strupr (TA-1.0.1.4 §4.9, AD-11; coding plan CP_107 D-2): only a-z,
// compared as unsigned bytes, so 80h-FFh stay as Borland's _ctype leaves them (not lower case).
// Port-only in the trace: no SJ_TRACE_FN (TA-1.0.1.4 §4.1).
// Original: SJ strupr (CODE_0000:402E)
char *brand_strupr(char *s)
{
    for (unsigned char *p = (unsigned char *)s; *p != 0u; p++) {
        if (*p >= (unsigned char)'a' && *p <= (unsigned char)'z') {
            *p = (unsigned char)(*p - ('a' - 'A'));
        }
    }
    return s;
}

// [DR-1.0.1 #41] [DR-1.0.1 #74] engine/util's program image: g_rand's seed 1 and g_sprintf_buf's
// 256 zero bytes (coding plan CP_74 D-10), nothing else.
void util_reset(void)
{
    g_rand.seed = 1u;
    // The buffer's whole size; the analyzer asks for Annex K's _s form (TA-1.0.1 AD-24).
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memset(g_sprintf_buf, 0, sizeof g_sprintf_buf);
}
