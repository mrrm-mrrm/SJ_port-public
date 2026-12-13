// [DR-1.0.1 #74] util.maths (TA-1.0.1.3 §4.4, §8, AD-7, AD-8, AD-12 (i), (l); REQ-1.0.1 FR-4;
// GD-1.0.1 RL-8; coding plan CP_74 §4): one case per row of the plan's test matrix. Expected values
// are literals in ORACLE BEGIN <row> / ORACLE END blocks of integers, one C initializer each, which
// tmp/oracle/cp74/check_maths.py compares with models written from the original's disassemblies
// (CP_74 V3); engine/util never computes them. The sweeps' models are written from util.md's
// formulas over F-TAB, tables computed here in double, and 64-bit integers, never from the port.
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "host/host.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define FT_PI 3.14159265358979323846

// ------------------------------------------------------------------------------- the fixtures

// F-TAB: util.md's formulas in double; never read from engine/util.
static int ftab_sin[257];
static int ftab_asin[513];
static int ftab_tan[513];
static bool ftab_ready;

static void ftab_build(void)
{
    if (ftab_ready) {
        return;
    }
    for (int i = 0; i <= 256; i++) {
        ftab_sin[i] = (int)(4096.0 * sin((double)i * FT_PI / 512.0) + 0.5);
    }
    for (int i = 0; i <= 512; i++) {
        ftab_asin[i] = (int)(asin((double)i / 512.0) * 512.0 / FT_PI + 0.5);
    }
    for (int i = 0; i <= 512; i++) {
        double v = 4096.0 * tan((double)i * FT_PI / 512.0) + 0.5;
        if (v > 32767.0) {
            v = 32767.0;
        }
        if (v < -32768.0) {
            v = -32768.0;
        }
        ftab_tan[i] = i == 256 ? 0 : (int)v;
    }
    ftab_ready = true;
}

// A residue in [0, m) of any 64-bit value.
static int64_t mod64(int64_t v, int64_t m) { return ((v % m) + m) % m; }

// The low 16 or 32 bits of v as a signed value.
static int64_t low16(int64_t v)
{
    int64_t r = mod64(v, 65536);
    return r >= 32768 ? r - 65536 : r;
}

static int64_t low32(int64_t v)
{
    int64_t r = mod64(v, 4294967296LL);
    return r >= 2147483648LL ? r - 4294967296LL : r;
}

// F-MODEL: the functions from util.md, over F-TAB and 64-bit integers.
static int64_t model_sin(uint16_t u)
{
    int i = u & 0x1FF;
    if ((u & 0x100) != 0) {
        i = 0x200 - i;
    }
    return (u & 0x200) != 0 ? -(int64_t)ftab_sin[i] : (int64_t)ftab_sin[i];
}

static int64_t floor_div(int64_t v, int64_t d) { return (v - mod64(v, d)) / d; }

static int64_t model_mul(int64_t a, int64_t b) { return low16(floor_div(a * b, 4096)); }

static int64_t model_asin(uint16_t x)
{
    int i = (x >> 3) & 0x3FF;
    return i <= 512 ? ftab_asin[i] : ftab_tan[i - 513];
}

static int64_t model_negate(int64_t v) { return v < 0 ? low32(-v) : v; }

static int64_t model_dist(int64_t a, int64_t b)
{
    int64_t x = model_negate(a);
    int64_t y = model_negate(b);
    return low32(x >= y ? x + floor_div(y, 4) : y + floor_div(x, 4));
}

static int64_t model_dice(BorlandRand *copy, int64_t sides, int64_t count, int64_t bonus)
{
    int64_t sum = 0;
    for (int64_t i = 0; i < count; i++) {
        sum += sides * (int64_t)brand_rand(copy) / 32768 + 1;
    }
    return low16(sum + bonus);
}

// F-SEED: a stream whose next draw is r (0x2925141D is the inverse of 0x015A4E35 mod 2^32).
static BorlandRand seed_for(int r)
{
    BorlandRand s;
    s.seed = (((uint32_t)r << 16) - 1u) * 0x2925141Du;
    return s;
}

// A fixed LCG for the random sweeps, 32 bits a step.
static uint32_t lcg_next(uint32_t *x)
{
    *x = *x * 69069u + 1u;
    return *x;
}

static int16_t as_s16(uint32_t v)
{
    uint32_t u = v & 0xFFFFu;
    return (int16_t)(u < 0x8000u ? (int32_t)u : (int32_t)u - 0x10000);
}

// Reports a sweep or table row's mismatch, at most a few per check.
static void report(const char *row, int64_t a, int64_t b, int64_t got, int64_t want, int fails)
{
    if (fails < 8) {
        fprintf(stderr, "%s: (%lld, %lld) gives %lld, expected %lld\n", row, (long long)a,
                (long long)b, (long long)got, (long long)want);
    }
}

// The table-driven rows: {x, expected} and {a, b, expected}.
typedef int64_t (*F1)(int64_t);
typedef int64_t (*F2)(int64_t, int64_t);

static int check1(const char *row, F1 f, const int64_t (*t)[2], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        int64_t got = f(t[i][0]);
        if (got != t[i][1]) {
            report(row, t[i][0], 0, got, t[i][1], fails);
            fails++;
        }
    }
    return fails;
}

static int check2(const char *row, F2 f, const int64_t (*t)[3], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        int64_t got = f(t[i][0], t[i][1]);
        if (got != t[i][2]) {
            report(row, t[i][0], t[i][1], got, t[i][2], fails);
            fails++;
        }
    }
    return fails;
}

static int64_t w_sin(int64_t x) { return fix_sin((int16_t)x); }
static int64_t w_cos(int64_t x) { return fix_cos((int16_t)x); }
static int64_t w_asin(int64_t x) { return fix_asin((uint16_t)x); }
static int64_t w_isqrt(int64_t x) { return (int64_t)isqrt_long((uint32_t)x); }
static int64_t w_mul(int64_t a, int64_t b) { return fix_mul((int16_t)a, (int16_t)b); }
static int64_t w_dist(int64_t a, int64_t b) { return dist_approx((int32_t)a, (int32_t)b); }

// {index, expected} entries of one table.
static int check_entries(const char *row, const int16_t *table, const int64_t (*t)[2], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        int64_t got = table[t[i][0]];
        if (got != t[i][1]) {
            report(row, t[i][0], 0, got, t[i][1], fails);
            fails++;
        }
    }
    return fails;
}

// {seed, sides, count, bonus, result, seed after}.
static int check_dice(const char *row, const int64_t (*t)[6], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        BorlandRand r = {(uint32_t)t[i][0]};
        DICE d = {(uint8_t)t[i][1], (uint8_t)t[i][2], (uint8_t)t[i][3]};
        int64_t got = dice_roll(&r, &d);
        if (got != t[i][4] || (int64_t)r.seed != t[i][5]) {
            report(row, t[i][0], t[i][1], got, t[i][4], fails);
            fails++;
        }
    }
    return fails;
}

// {seed, sides, count, bonus, result}.
static int check_dice_result(const char *row, const int64_t (*t)[5], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        BorlandRand r = {(uint32_t)t[i][0]};
        DICE d = {(uint8_t)t[i][1], (uint8_t)t[i][2], (uint8_t)t[i][3]};
        int64_t got = dice_roll(&r, &d);
        if (got != t[i][4]) {
            report(row, t[i][0], t[i][1], got, t[i][4], fails);
            fails++;
        }
    }
    return fails;
}

// One die on F-SEED: {sides, r, expected}. The stream is checked on a copy first.
static int check_die(const char *row, const int64_t (*t)[3], size_t n)
{
    int fails = 0;
    for (size_t i = 0; i < n; i++) {
        BorlandRand r = seed_for((int)t[i][1]);
        BorlandRand copy = r;
        if ((int64_t)brand_rand(&copy) != t[i][1]) {
            report(row, t[i][0], t[i][1], -1, t[i][1], fails);
            fails++;
            continue;
        }
        DICE d = {(uint8_t)t[i][0], 1, 0};
        int64_t got = dice_roll(&r, &d);
        if (got != t[i][2]) {
            report(row, t[i][0], t[i][1], got, t[i][2], fails);
            fails++;
        }
    }
    return fails;
}

// F-BLK: an exact-size malloced block. Tests that make one free it.
static unsigned char *block(size_t n)
{
    unsigned char *p = (unsigned char *)malloc(n);
    return p;
}

// ------------------------------------------------------------------------------------ tables

UTEST(maths, TBL_1_one_array)
{
    ASSERT_TRUE(g_sin_table != NULL);
    EXPECT_EQ(257, (int)(g_asin_table - g_sin_table));
    EXPECT_EQ(770, (int)(g_tan_table - g_sin_table));
}

// ORACLE BEGIN TBL-2
static const int64_t tbl_2[][2] = {{0, 0},      {1, 25},     {2, 50},    {128, 2896},
                                   {254, 4096}, {255, 4096}, {256, 4096}};
// ORACLE END

UTEST(maths, TBL_2_sine_entries)
{
    EXPECT_EQ(0, check_entries("TBL-2", g_sin_table, tbl_2, COUNT(tbl_2)));
}

// ORACLE BEGIN TBL-3
static const int64_t tbl_3[][2] = {{0, 0},    {1, 0},     {2, 1},    {3, 1},
                                   {256, 85}, {511, 246}, {512, 256}};
// ORACLE END

UTEST(maths, TBL_3_arc_sine_entries)
{
    EXPECT_EQ(0, check_entries("TBL-3", g_asin_table, tbl_3, COUNT(tbl_3)));
}

// ORACLE BEGIN TBL-4
static const int64_t tbl_4[][2] = {{235, 31612},  {236, 32767},  {255, 32767},  {256, 0},
                                   {257, -32768}, {276, -32768}, {277, -31611}, {278, -30157}};
// ORACLE END

UTEST(maths, TBL_4_tangent_saturated_edges)
{
    EXPECT_EQ(0, check_entries("TBL-4", g_tan_table, tbl_4, COUNT(tbl_4)));
}

// ORACLE BEGIN TBL-5
static const int64_t tbl_5[][2] = {{0, 0}, {1, 25}, {128, 4096}, {510, -49}, {511, -24}, {512, 0}};
// ORACLE END

UTEST(maths, TBL_5_tangent_ends)
{
    EXPECT_EQ(0, check_entries("TBL-5", g_tan_table, tbl_5, COUNT(tbl_5)));
}

UTEST(maths, TBL_6_all_entries_equal_the_formulas)
{
    ftab_build();
    int count = 0;
    int fails = 0;
    for (int i = 0; i <= 256; i++, count++) {
        fails += g_sin_table[i] != ftab_sin[i];
    }
    for (int i = 0; i <= 512; i++, count++) {
        fails += g_asin_table[i] != ftab_asin[i];
    }
    for (int i = 0; i <= 512; i++, count++) {
        fails += g_tan_table[i] != ftab_tan[i];
    }
    EXPECT_EQ(1283, count);
    EXPECT_EQ(0, fails);
}

// ORACLE BEGIN TBL-7
static const uint32_t tbl_7[] = {3070899628LL};
// ORACLE END

UTEST(maths, TBL_7_fnv_of_the_exe_bytes)
{
    uint32_t h = 2166136261u;
    int bytes = 0;
    for (int i = 0; i < 1283; i++) {
        uint16_t v = (uint16_t)g_sin_table[i];
        h = (h ^ (uint32_t)(v & 0xFFu)) * 16777619u;
        h = (h ^ (uint32_t)(v >> 8)) * 16777619u;
        bytes += 2;
    }
    EXPECT_EQ(2566, bytes);
    EXPECT_EQ(tbl_7[0], h);
}

// ----------------------------------------------------------------------------------- fix_sin

// ORACLE BEGIN SIN-1
static const int64_t sin_1[][2] = {{0, 0}, {1, 25}, {127, 2878}, {128, 2896}, {255, 4096}};
// ORACLE END

UTEST(maths, SIN_1_first_quarter) { EXPECT_EQ(0, check1("SIN-1", w_sin, sin_1, COUNT(sin_1))); }

// ORACLE BEGIN SIN-2
static const int64_t sin_2[][2] = {{256, 4096}, {257, 4096}, {383, 2914},
                                   {384, 2896}, {385, 2878}, {511, 25}};
// ORACLE END

UTEST(maths, SIN_2_bit8_mirrors) { EXPECT_EQ(0, check1("SIN-2", w_sin, sin_2, COUNT(sin_2))); }

// ORACLE BEGIN SIN-3
static const int64_t sin_3[][2] = {{512, 0}, {513, -25}, {639, -2878}, {640, -2896}, {767, -4096}};
// ORACLE END

UTEST(maths, SIN_3_bit9_negates) { EXPECT_EQ(0, check1("SIN-3", w_sin, sin_3, COUNT(sin_3))); }

// ORACLE BEGIN SIN-4
static const int64_t sin_4[][2] = {
    {768, -4096}, {769, -4096}, {895, -2914}, {896, -2896}, {1023, -25}};
// ORACLE END

UTEST(maths, SIN_4_bits8_and_9) { EXPECT_EQ(0, check1("SIN-4", w_sin, sin_4, COUNT(sin_4))); }

// ORACLE BEGIN SIN-5
static const int64_t sin_5[][2] = {{1024, 0}, {1025, 25}, {-1, -25},    {-256, -4096},
                                   {-512, 0}, {-1024, 0}, {32767, -25}, {-32768, 0}};
// ORACLE END

UTEST(maths, SIN_5_wrap_and_negative_angles)
{
    EXPECT_EQ(0, check1("SIN-5", w_sin, sin_5, COUNT(sin_5)));
}

UTEST(maths, SIN_6_every_angle)
{
    ftab_build();
    int count = 0;
    int fails = 0;
    for (int32_t a = -32768; a <= 32767; a++, count++) {
        int64_t got = fix_sin((int16_t)a);
        int64_t want = model_sin((uint16_t)a);
        if (got != want) {
            report("SIN-6", a, 0, got, want, fails);
            fails++;
        }
    }
    EXPECT_EQ(65536, count);
    EXPECT_EQ(0, fails);
}

// ----------------------------------------------------------------------------------- fix_cos

// ORACLE BEGIN COS-1
static const int64_t cos_1[][2] = {{0, 4096},    {255, 25},    {256, 0},     {257, -25},
                                   {511, -4096}, {512, -4096}, {513, -4096}, {767, -25},
                                   {768, 0},     {769, 25},    {1023, 4096}, {1024, 4096}};
// ORACLE END

UTEST(maths, COS_1_quarter_edges) { EXPECT_EQ(0, check1("COS-1", w_cos, cos_1, COUNT(cos_1))); }

// ORACLE BEGIN COS-2
static const int64_t cos_2[][2] = {{1, 4096},    {127, 2914},  {128, 2896},
                                   {383, -2878}, {384, -2896}, {639, -2914},
                                   {640, -2896}, {895, 2878},  {896, 2896}};
// ORACLE END

UTEST(maths, COS_2_diagonals) { EXPECT_EQ(0, check1("COS-2", w_cos, cos_2, COUNT(cos_2))); }

// ORACLE BEGIN COS-3
static const int64_t cos_3[][2] = {{0x7EFF, -25},  {0x7F00, 0}, {0x7F01, 25}, {32767, 4096},
                                   {-32768, 4096}, {-1, 4096},  {-256, 0},    {-257, -25}};
// ORACLE END

UTEST(maths, COS_3_sum_wraps_at_16_bits)
{
    EXPECT_EQ(0, check1("COS-3", w_cos, cos_3, COUNT(cos_3)));
}

UTEST(maths, COS_4_every_angle)
{
    ftab_build();
    int count = 0;
    int fails = 0;
    for (int32_t a = -32768; a <= 32767; a++, count++) {
        int64_t got = fix_cos((int16_t)a);
        int64_t want = model_sin((uint16_t)(a + 0x100));
        if (got != want) {
            report("COS-4", a, 0, got, want, fails);
            fails++;
        }
    }
    EXPECT_EQ(65536, count);
    EXPECT_EQ(0, fails);
}

// ----------------------------------------------------------------------------------- fix_mul

// ORACLE BEGIN MUL-1
static const int64_t mul_1[][3] = {
    {1, 4095, 0}, {1, 4096, 1}, {2, 2047, 0}, {2, 2048, 1}, {3, 4095, 2}};
// ORACLE END

UTEST(maths, MUL_1_floor_at_4096) { EXPECT_EQ(0, check2("MUL-1", w_mul, mul_1, COUNT(mul_1))); }

// ORACLE BEGIN MUL-2
static const int64_t mul_2[][3] = {{-1, 1, -1},    {3, -4095, -3}, {-1, 4096, -1},
                                   {-1, 4097, -2}, {-2, 2048, -1}, {-2, 2049, -2}};
// ORACLE END

UTEST(maths, MUL_2_floor_toward_minus_infinity)
{
    EXPECT_EQ(0, check2("MUL-2", w_mul, mul_2, COUNT(mul_2)));
}

// ORACLE BEGIN MUL-3
static const int64_t mul_3[][3] = {
    {4096, 4096, 4096}, {4096, -32768, -32768}, {4096, -1, -1},         {4096, 0, 0},
    {4096, 1, 1},       {4096, 32767, 32767},   {-32768, 4096, -32768}, {-1, 4096, -1},
    {0, 4096, 0},       {1, 4096, 1},           {32767, 4096, 32767}};
// ORACLE END

UTEST(maths, MUL_3_one_is_the_identity)
{
    EXPECT_EQ(0, check2("MUL-3", w_mul, mul_3, COUNT(mul_3)));
}

// ORACLE BEGIN MUL-4
static const int64_t mul_4[][3] = {{4096, 32767, 32767},
                                   {16383, 8192, 32766},
                                   {16384, 8192, -32768},
                                   {32767, 4097, -32762},
                                   {32767, 32767, -16}};
// ORACLE END

UTEST(maths, MUL_4_product_at_2_to_the_27)
{
    EXPECT_EQ(0, check2("MUL-4", w_mul, mul_4, COUNT(mul_4)));
}

// ORACLE BEGIN MUL-5
static const int64_t mul_5[][3] = {
    {-16384, 8192, -32768}, {4096, -32768, -32768}, {4097, -32768, 32760}};
// ORACLE END

UTEST(maths, MUL_5_product_at_minus_2_to_the_27)
{
    EXPECT_EQ(0, check2("MUL-5", w_mul, mul_5, COUNT(mul_5)));
}

// ORACLE BEGIN MUL-6
static const int64_t mul_6[][3] = {{16384, 16384, 0}, {-32768, -32768, 0}, {-32768, 32767, 8}};
// ORACLE END

UTEST(maths, MUL_6_bits_above_27_dropped)
{
    EXPECT_EQ(0, check2("MUL-6", w_mul, mul_6, COUNT(mul_6)));
}

// ORACLE BEGIN MUL-7
static const int64_t mul_7[][3] = {{0, -32768, 0}, {-32768, 0, 0}, {0, 0, 0}};
// ORACLE END

UTEST(maths, MUL_7_zero) { EXPECT_EQ(0, check2("MUL-7", w_mul, mul_7, COUNT(mul_7))); }

UTEST(maths, MUL_8_grid_and_random)
{
    static const int16_t grid[22] = {0,      1,     -1,     2,     -2,     4095,  -4095, 4096,
                                     -4096,  4097,  -4097,  8191,  -8191,  8192,  -8192, 16383,
                                     -16383, 16384, -16384, 32767, -32767, -32768};
    int count = 0;
    int fails = 0;
    for (size_t i = 0; i < COUNT(grid); i++) {
        for (size_t j = 0; j < COUNT(grid); j++, count++) {
            int64_t got = fix_mul(grid[i], grid[j]);
            int64_t want = model_mul(grid[i], grid[j]);
            if (got != want) {
                report("MUL-8 grid", grid[i], grid[j], got, want, fails);
                fails++;
            }
        }
    }
    EXPECT_EQ(484, count);
    int randoms = 0;
    uint32_t x = 1u;
    for (int i = 0; i < 300000; i++, randoms++) {
        int16_t a = as_s16(lcg_next(&x) >> 16);
        int16_t b = as_s16(lcg_next(&x) >> 16);
        int64_t got = fix_mul(a, b);
        int64_t want = model_mul(a, b);
        if (got != want) {
            report("MUL-8 random", a, b, got, want, fails);
            fails++;
        }
    }
    EXPECT_EQ(300000, randoms);
    EXPECT_EQ(0, fails);
}

// ---------------------------------------------------------------------------------- fix_asin

// ORACLE BEGIN ASN-1
static const int64_t asn_1[][2] = {{0, 0}, {7, 0}, {8, 0}, {15, 0}, {16, 1}, {23, 1}, {2048, 85}};
// ORACLE END

UTEST(maths, ASN_1_eight_step_index) { EXPECT_EQ(0, check1("ASN-1", w_asin, asn_1, COUNT(asn_1))); }

// ORACLE BEGIN ASN-2
static const int64_t asn_2[][2] = {{4088, 246}, {4095, 246}, {4096, 256}, {4103, 256}};
// ORACLE END

UTEST(maths, ASN_2_table_end) { EXPECT_EQ(0, check1("ASN-2", w_asin, asn_2, COUNT(asn_2))); }

// ORACLE BEGIN ASN-3
static const int64_t asn_3[][2] = {{4104, 0},   {4111, 0},   {4112, 25}, {4119, 25},
                                   {8183, -74}, {8184, -49}, {8191, -49}};
// ORACLE END

UTEST(maths, ASN_3_past_the_table) { EXPECT_EQ(0, check1("ASN-3", w_asin, asn_3, COUNT(asn_3))); }

// ORACLE BEGIN ASN-4
static const int64_t asn_4[][2] = {{8192, 0},  {8207, 0},    {8208, 1},   {32767, -49},
                                   {32768, 0}, {65528, -49}, {65535, -49}};
// ORACLE END

UTEST(maths, ASN_4_wrap_and_unsigned_x)
{
    EXPECT_EQ(0, check1("ASN-4", w_asin, asn_4, COUNT(asn_4)));
}

UTEST(maths, ASN_5_every_x)
{
    ftab_build();
    int count = 0;
    int fails = 0;
    for (int32_t x = 0; x <= 65535; x++, count++) {
        int64_t got = fix_asin((uint16_t)x);
        int64_t want = model_asin((uint16_t)x);
        if (got != want) {
            report("ASN-5", x, 0, got, want, fails);
            fails++;
        }
    }
    EXPECT_EQ(65536, count);
    EXPECT_EQ(0, fails);
}

// -------------------------------------------------------------------------------- isqrt_long

// ORACLE BEGIN SQR-1
static const int64_t sqr_1[][2] = {{0, 0}, {1, 1}, {2, 1}, {3, 1}, {4, 2}};
// ORACLE END

UTEST(maths, SQR_1_small) { EXPECT_EQ(0, check1("SQR-1", w_isqrt, sqr_1, COUNT(sqr_1))); }

// ORACLE BEGIN SQR-2
static const int64_t sqr_2[][2] = {{8, 2},  {9, 3},  {15, 3}, {16, 4},   {17, 4},
                                   {24, 4}, {25, 5}, {99, 9}, {100, 10}, {101, 10}};
// ORACLE END

UTEST(maths, SQR_2_around_squares) { EXPECT_EQ(0, check1("SQR-2", w_isqrt, sqr_2, COUNT(sqr_2))); }

// ORACLE BEGIN SQR-3
static const int64_t sqr_3[][2] = {{0xFFFF, 255}, {0x10000, 256}, {0x10001, 256}};
// ORACLE END

UTEST(maths, SQR_3_sixteen_bit_edge)
{
    EXPECT_EQ(0, check1("SQR-3", w_isqrt, sqr_3, COUNT(sqr_3)));
}

// ORACLE BEGIN SQR-4
static const int64_t sqr_4[][2] = {{0x3FFF0000LL, 32766}, {0x3FFF0001LL, 32767},
                                   {0x7FFFFFFFLL, 46340}, {0x80000000LL, 46340},
                                   {0x80001218LL, 46340}, {0x80001219LL, 46341}};
// ORACLE END

UTEST(maths, SQR_4_around_2_to_the_30_and_31)
{
    EXPECT_EQ(0, check1("SQR-4", w_isqrt, sqr_4, COUNT(sqr_4)));
}

// ORACLE BEGIN SQR-5
static const int64_t sqr_5[][2] = {{0xFFFE0000LL, 65534},
                                   {0xFFFE0001LL, 65535},
                                   {0xFFFE0002LL, 65535},
                                   {0xFFFFFFFELL, 65535},
                                   {0xFFFFFFFFLL, 65535}};
// ORACLE END

UTEST(maths, SQR_5_top_of_uint32) { EXPECT_EQ(0, check1("SQR-5", w_isqrt, sqr_5, COUNT(sqr_5))); }

// True when r = isqrt_long(n) is the exact floor of the root, in 64 bits.
static bool isqrt_exact(uint32_t n)
{
    uint64_t r = isqrt_long(n);
    return r * r <= n && n < (r + 1u) * (r + 1u);
}

UTEST(maths, SQR_6_verified_set)
{
    int count = 0;
    int fails = 0;
    for (uint32_t n = 0; n < (1u << 20); n++, count++) {
        fails += !isqrt_exact(n);
    }
    for (uint32_t k = 1; k <= 65535u; k++) {
        uint32_t square = k * k;
        fails += !isqrt_exact(square - 1u);
        fails += !isqrt_exact(square);
        fails += !isqrt_exact(square + 1u);
        count += 3;
    }
    for (uint32_t i = 0; i <= 70000u; i++, count++) {
        fails += !isqrt_exact(0xFFFFFFFFu - i);
    }
    uint32_t x = 1u;
    for (int i = 0; i < 500000; i++, count++) {
        fails += !isqrt_exact(lcg_next(&x));
    }
    EXPECT_EQ(1815182, count);
    EXPECT_EQ(0, fails);
}

// ------------------------------------------------------------------------------- dist_approx

// ORACLE BEGIN DST-1
static const int64_t dst_1[][3] = {{0, 0, 0},     {1, 1, 1},     {7, 7, 8},    {100, 3, 100},
                                   {3, 100, 100}, {4, 100, 101}, {100, 4, 101}};
// ORACLE END

UTEST(maths, DST_1_both_branches) { EXPECT_EQ(0, check2("DST-1", w_dist, dst_1, COUNT(dst_1))); }

// ORACLE BEGIN DST-2
static const int64_t dst_2[][3] = {{3, 0, 3}, {0, 3, 3}, {4, 0, 4}, {0, 4, 4}, {4, 3, 4},
                                   {3, 4, 4}, {4, 4, 5}, {5, 4, 6}, {4, 5, 6}, {8, 8, 10}};
// ORACLE END

UTEST(maths, DST_2_floor_of_min_over_4)
{
    EXPECT_EQ(0, check2("DST-2", w_dist, dst_2, COUNT(dst_2)));
}

// ORACLE BEGIN DST-3
static const int64_t dst_3[][3] = {{-1, 0, 1},
                                   {0, -1, 1},
                                   {-4, -100, 101},
                                   {-2147483647, 0, 2147483647},
                                   {0, -2147483647, 2147483647}};
// ORACLE END

UTEST(maths, DST_3_negation) { EXPECT_EQ(0, check2("DST-3", w_dist, dst_3, COUNT(dst_3))); }

// ORACLE BEGIN DST-4
static const int64_t dst_4[][3] = {
    {2147483647, 3, 2147483647},           {2147483647, 4, -2147483648LL},
    {3, 2147483647, 2147483647},           {4, 2147483647, -2147483648LL},
    {2147483647, 2147483647, -1610612738}, {-2147483647, -2147483647, -1610612738}};
// ORACLE END

UTEST(maths, DST_4_sum_wraps) { EXPECT_EQ(0, check2("DST-4", w_dist, dst_4, COUNT(dst_4))); }

// ORACLE BEGIN DST-5
static const int64_t dst_5[][3] = {{-2147483648LL, 0, -536870912}, {0, -2147483648LL, -536870912},
                                   {-2147483648LL, 1, -536870911}, {1, -2147483648LL, -536870911},
                                   {-2147483648LL, 3, -536870909}, {-2147483648LL, 4, -536870908},
                                   {4, -2147483648LL, -536870908}};
// ORACLE END

UTEST(maths, DST_5_minus_2_to_the_31_stays_negative)
{
    EXPECT_EQ(0, check2("DST-5", w_dist, dst_5, COUNT(dst_5)));
}

// ORACLE BEGIN DST-6
static const int64_t dst_6[][3] = {{-2147483648LL, -1, -536870911},
                                   {-1, -2147483648LL, -536870911},
                                   {-2147483648LL, -2147483648LL, 1610612736},
                                   {-2147483648LL, 2147483647, 1610612735},
                                   {2147483647, -2147483648LL, 1610612735}};
// ORACLE END

UTEST(maths, DST_6_second_extreme) { EXPECT_EQ(0, check2("DST-6", w_dist, dst_6, COUNT(dst_6))); }

UTEST(maths, DST_7_grid)
{
    static const int64_t values[17] = {
        -2147483648LL, -2147483647, -2147483644, -4,         -3,        -2, -1, 0, 1, 2, 3, 4,
        2147483643,    2147483644,  2147483645,  2147483646, 2147483647};
    int count = 0;
    int fails = 0;
    for (size_t i = 0; i < COUNT(values); i++) {
        for (size_t j = 0; j < COUNT(values); j++, count++) {
            int64_t got = dist_approx((int32_t)values[i], (int32_t)values[j]);
            int64_t want = model_dist(values[i], values[j]);
            if (got != want) {
                report("DST-7", values[i], values[j], got, want, fails);
                fails++;
            }
        }
    }
    EXPECT_EQ(289, count);
    EXPECT_EQ(0, fails);
}

// --------------------------------------------------------------------------------- dice_roll

// ORACLE BEGIN DIC-1
static const int64_t dic_1[][6] = {{1, 6, 3, 2, 7, 2867233980LL}};
// ORACLE END
// ORACLE BEGIN DIC-1-draws
static const int64_t dic_1_draws[3] = {346, 130, 10982};
// ORACLE END

UTEST(maths, DIC_1_draws_in_order)
{
    BorlandRand copy = {1u};
    for (size_t i = 0; i < COUNT(dic_1_draws); i++) {
        EXPECT_EQ((int)dic_1_draws[i], (int)brand_rand(&copy));
    }
    EXPECT_EQ(0, check_dice("DIC-1", dic_1, COUNT(dic_1)));
    EXPECT_EQ((uint32_t)dic_1[0][5], copy.seed);
}

// ORACLE BEGIN DIC-2
static const int64_t dic_2[][6] = {{0x44C0, 8, 2, 1, 4, 381005046},
                                   {1, 20, 10, 0, 72, 4187371143LL}};
// ORACLE END

UTEST(maths, DIC_2_two_more_streams) { EXPECT_EQ(0, check_dice("DIC-2", dic_2, COUNT(dic_2))); }

// ORACLE BEGIN DIC-3
static const int64_t dic_3[][3] = {{2, 16383, 1}, {2, 16384, 2}, {2, 32767, 2}};
// ORACLE END

UTEST(maths, DIC_3_d2_face_edge) { EXPECT_EQ(0, check_die("DIC-3", dic_3, COUNT(dic_3))); }

// ORACLE BEGIN DIC-4
static const int64_t dic_4[][3] = {
    {6, 5461, 1}, {6, 5462, 2}, {6, 27306, 5}, {6, 27307, 6}, {6, 32767, 6}};
// ORACLE END

UTEST(maths, DIC_4_d6_face_edges) { EXPECT_EQ(0, check_die("DIC-4", dic_4, COUNT(dic_4))); }

// ORACLE BEGIN DIC-5
static const int64_t dic_5[][3] = {{100, 327, 1},     {100, 328, 2}, {100, 32767, 100},
                                   {255, 0, 1},       {255, 128, 1}, {255, 129, 2},
                                   {255, 32767, 255}, {1, 0, 1},     {1, 32767, 1}};
// ORACLE END

UTEST(maths, DIC_5_d100_d255_d1) { EXPECT_EQ(0, check_die("DIC-5", dic_5, COUNT(dic_5))); }

// ORACLE BEGIN DIC-6
static const int64_t dic_6[][3] = {{0, 0, 1}, {0, 32767, 1}};
// ORACLE END
// ORACLE BEGIN DIC-6-stream
static const int64_t dic_6_stream[][6] = {{1, 0, 5, 3, 8, 2911408402LL}};
// ORACLE END

UTEST(maths, DIC_6_sides_zero)
{
    EXPECT_EQ(0, check_die("DIC-6", dic_6, COUNT(dic_6)));
    EXPECT_EQ(0, check_dice("DIC-6 stream", dic_6_stream, COUNT(dic_6_stream)));
}

// ORACLE BEGIN DIC-7
static const int64_t dic_7[][6] = {
    {0x1234, 6, 0, 0, 0, 0x1234}, {0x1234, 6, 0, 7, 7, 0x1234}, {0x1234, 6, 0, 255, 255, 0x1234}};
// ORACLE END

UTEST(maths, DIC_7_count_zero) { EXPECT_EQ(0, check_dice("DIC-7", dic_7, COUNT(dic_7))); }

UTEST(maths, DIC_8_count_255)
{
    BorlandRand r = {0x12345678u};
    BorlandRand copy = r;
    BorlandRand copy2 = r;
    DICE d = {6, 255, 0};
    int64_t got = dice_roll(&r, &d);
    for (int i = 0; i < 255; i++) {
        (void)brand_rand(&copy);
    }
    EXPECT_EQ(copy.seed, r.seed);
    EXPECT_NE(0x12345678u, r.seed);
    int64_t want = model_dice(&copy2, 6, 255, 0);
    EXPECT_EQ((int)want, (int)got);
    EXPECT_GE((int)want, 255);
}

// ORACLE BEGIN DIC-9
static const int64_t dic_9[][5] = {{1, 1, 1, 127, 128}, {1, 1, 1, 128, 129}, {1, 1, 1, 255, 256}};
// ORACLE END

UTEST(maths, DIC_9_bonus_is_unsigned)
{
    EXPECT_EQ(0, check_dice_result("DIC-9", dic_9, COUNT(dic_9)));
}

// ORACLE BEGIN DIC-10
static const int64_t dic_10[][5] = {{35, 255, 255, 177, 32767},
                                    {35, 255, 255, 178, -32768},
                                    {2, 255, 255, 0, -31167},
                                    {2, 255, 255, 255, -30912}};
// ORACLE END

UTEST(maths, DIC_10_sixteen_bit_sum)
{
    EXPECT_EQ(0, check_dice_result("DIC-10", dic_10, COUNT(dic_10)));
}

UTEST(maths, DIC_11_the_stream_is_the_parameter)
{
    const DICE d = {6, 3, 2};
    // A local stream leaves g_rand as set.
    g_rand.seed = 0x1111u;
    BorlandRand local = {0x2222u};
    (void)dice_roll(&local, &d);
    EXPECT_EQ(0x1111u, g_rand.seed);
    EXPECT_NE(0x2222u, local.seed);
    // &g_rand moves only g_rand.
    uint32_t local_after = local.seed;
    (void)dice_roll(&g_rand, &d);
    EXPECT_NE(0x1111u, g_rand.seed);
    EXPECT_EQ(local_after, local.seed);

    // Two streams alternated give each its own sequence.
    int16_t solo_a[4];
    int16_t solo_b[4];
    BorlandRand a = {1u};
    BorlandRand b = {0x44C0u};
    for (int i = 0; i < 4; i++) {
        solo_a[i] = dice_roll(&a, &d);
    }
    for (int i = 0; i < 4; i++) {
        solo_b[i] = dice_roll(&b, &d);
    }
    BorlandRand c = {1u};
    BorlandRand e = {0x44C0u};
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ((int)solo_a[i], (int)dice_roll(&c, &d));
        EXPECT_EQ((int)solo_b[i], (int)dice_roll(&e, &d));
    }
    EXPECT_EQ(a.seed, c.seed);
    EXPECT_EQ(b.seed, e.seed);

    // The same seed twice.
    BorlandRand f = {0x77u};
    BorlandRand g = {0x77u};
    EXPECT_EQ((int)dice_roll(&f, &d), (int)dice_roll(&g, &d));
    EXPECT_EQ(f.seed, g.seed);
}

// ORACLE BEGIN DIC-12
static const int64_t dic_12[] = {3, 0, 1, 2};
// ORACLE END

UTEST(maths, DIC_12_layout)
{
    EXPECT_EQ((int)dic_12[0], (int)sizeof(DICE));
    EXPECT_EQ((int)dic_12[1], (int)offsetof(DICE, sides));
    EXPECT_EQ((int)dic_12[2], (int)offsetof(DICE, count));
    EXPECT_EQ((int)dic_12[3], (int)offsetof(DICE, bonus));
}

UTEST(maths, DIC_13_every_sides)
{
    static const int draws[6] = {0, 1, 16383, 16384, 32766, 32767};
    int count = 0;
    int fails = 0;
    for (int sides = 0; sides <= 255; sides++) {
        for (size_t k = 0; k < COUNT(draws); k++, count++) {
            BorlandRand r = seed_for(draws[k]);
            BorlandRand copy = r;
            if ((int)brand_rand(&copy) != draws[k]) {
                fails++;
                continue;
            }
            DICE d = {(uint8_t)sides, 1, 0};
            int64_t got = dice_roll(&r, &d);
            int64_t want = ((sides * draws[k]) >> 15) + 1;
            if (got != want) {
                report("DIC-13", sides, draws[k], got, want, fails);
                fails++;
            }
        }
    }
    EXPECT_EQ(1536, count);
    EXPECT_EQ(0, fails);
}

// ------------------------------------------------------------------------- the XOR decoders

// ORACLE BEGIN XRR-1
static const unsigned char xrr_key[8] = {0xA1, 0x09, 0x1A, 0xFB, 0x6B, 0x55, 0x1C, 0x9A};
// ORACLE END

static unsigned char ramp_byte(size_t i) { return (unsigned char)(i & 0xFFu); }

UTEST(maths, XRR_1_key_wrap_and_last_byte)
{
    unsigned char buf[256] = {0};
    char *ret = xor_decode_record((char *)buf);
    EXPECT_TRUE(ret == (char *)buf);
    for (size_t i = 0; i < 8; i++) {
        EXPECT_EQ((int)xrr_key[i], (int)buf[i]);
    }
    EXPECT_EQ((int)xrr_key[0], (int)buf[8]);
    EXPECT_EQ((int)xrr_key[7], (int)buf[255]);
}

UTEST(maths, XRR_2_every_byte)
{
    unsigned char buf[256];
    for (size_t i = 0; i < 256; i++) {
        buf[i] = ramp_byte(i);
    }
    char *ret = xor_decode_record((char *)buf);
    EXPECT_TRUE(ret == (char *)buf);
    int fails = 0;
    for (size_t i = 0; i < 256; i++) {
        fails += buf[i] != (unsigned char)(ramp_byte(i) ^ xrr_key[i % 8]);
    }
    EXPECT_EQ(0, fails);
}

UTEST(maths, XRR_3_exactly_256_bytes)
{
    unsigned char g[258];
    memset(g, 0xCC, sizeof g);
    xor_decode_record((char *)g + 1);
    EXPECT_EQ(0xCC, (int)g[0]);
    EXPECT_EQ(0xCC, (int)g[257]);
    EXPECT_NE(0xCC, (int)g[1]);
    unsigned char *exact = block(256);
    ASSERT_TRUE(exact != NULL);
    memset(exact, 0, 256);
    xor_decode_record((char *)exact);
    EXPECT_EQ((int)xrr_key[7], (int)exact[255]);
    free(exact);
}

UTEST(maths, XRR_4_own_inverse_no_state)
{
    unsigned char buf[256];
    unsigned char orig[256];
    for (size_t i = 0; i < 256; i++) {
        buf[i] = (unsigned char)(i * 3u + 7u);
        orig[i] = buf[i];
    }
    xor_decode_record((char *)buf);
    EXPECT_NE(0, memcmp(buf, orig, 256));
    xor_decode_record((char *)buf);
    EXPECT_EQ(0, memcmp(buf, orig, 256));
    unsigned char fresh[256] = {0};
    xor_decode_record((char *)fresh);
    EXPECT_EQ((int)xrr_key[0], (int)fresh[0]);
}

UTEST(maths, XTX_1_len_zero)
{
    unsigned char b[2] = {0x41, 0x42};
    char *ret = xor_decode_text((char *)b, 0);
    EXPECT_TRUE(ret == (char *)b);
    EXPECT_EQ(0, (int)b[0]);
    EXPECT_EQ(0x42, (int)b[1]);
}

UTEST(maths, XTX_2_len_around_the_wrap)
{
    static const int16_t lens[4] = {1, 7, 8, 9};
    for (size_t k = 0; k < COUNT(lens); k++) {
        size_t len = (size_t)lens[k];
        unsigned char b[16];
        memset(b, 0x55, sizeof b);
        ASSERT_TRUE(len + 1 < sizeof b);
        char *ret = xor_decode_text((char *)b, lens[k]);
        EXPECT_TRUE(ret == (char *)b);
        for (size_t i = 0; i < len; i++) {
            EXPECT_EQ((int)(0x55 ^ xrr_key[i % 8]), (int)b[i]);
        }
        EXPECT_EQ(0, (int)b[len]);
        EXPECT_EQ(0x55, (int)b[len + 1]);
    }
}

UTEST(maths, XTX_3_past_one_record)
{
    unsigned char b[257];
    for (size_t i = 0; i < 256; i++) {
        b[i] = ramp_byte(i);
    }
    b[256] = 0x77;
    xor_decode_text((char *)b, 256);
    int fails = 0;
    for (size_t i = 0; i < 256; i++) {
        fails += b[i] != (unsigned char)(ramp_byte(i) ^ xrr_key[i % 8]);
    }
    EXPECT_EQ(0, fails);
    EXPECT_EQ(0, (int)b[256]);

    unsigned char c[301];
    memset(c, 0, sizeof c);
    xor_decode_text((char *)c, 300);
    EXPECT_EQ((int)xrr_key[3], (int)c[299]);
    EXPECT_EQ(0, (int)c[300]);
}

UTEST(maths, XTX_4_largest_len)
{
    unsigned char *b = block(32768);
    ASSERT_TRUE(b != NULL);
    memset(b, 0, 32768);
    xor_decode_text((char *)b, 32767);
    EXPECT_EQ(0x1C, (int)b[32766]);
    EXPECT_EQ(0, (int)b[32767]);
    free(b);
}

UTEST(maths, XTX_5_negative_len_writes_nothing)
{
    static const int16_t lens[2] = {-1, -32768};
    for (size_t k = 0; k < COUNT(lens); k++) {
        unsigned char *g = block(65);
        ASSERT_TRUE(g != NULL);
        memset(g, 0xCC, 65);
        char *buf = (char *)g + 32;
        char *ret = xor_decode_text(buf, lens[k]);
        EXPECT_TRUE(ret == buf);
        int fails = 0;
        for (size_t i = 0; i < 65; i++) {
            fails += g[i] != 0xCC;
        }
        EXPECT_EQ(0, fails);
        free(g);
    }
}

UTEST(maths, XTX_6_own_inverse_same_key_as_the_record)
{
    unsigned char a[257];
    unsigned char orig[257];
    for (size_t i = 0; i < 257; i++) {
        a[i] = (unsigned char)(i * 5u + 2u);
        orig[i] = a[i];
    }
    xor_decode_text((char *)a, 40);
    xor_decode_text((char *)a, 40);
    EXPECT_EQ(0, memcmp(a, orig, 40));

    // The same key as the record, and each call starts at key[0].
    unsigned char rec[256];
    unsigned char txt[257];
    memset(rec, 0, sizeof rec);
    memset(txt, 0, sizeof txt);
    xor_decode_record((char *)rec);
    xor_decode_text((char *)txt, 256);
    EXPECT_EQ(0, memcmp(rec, txt, 256));
}

// ----------------------------------------------------------------------------- str_trim_right

// Copies text into an exact-size block; TRM rows free it.
static char *trm_block(const char *text)
{
    size_t n = strlen(text) + 1;
    char *p = (char *)malloc(n);
    if (p != NULL) {
        memcpy(p, text, n);
    }
    return p;
}

UTEST(maths, TRM_1_no_trailing_space)
{
    static const char *const texts[3] = {"abc", "x", "a b"};
    for (size_t k = 0; k < COUNT(texts); k++) {
        char *s = trm_block(texts[k]);
        ASSERT_TRUE(s != NULL);
        char *ret = str_trim_right(s);
        EXPECT_TRUE(ret == s);
        EXPECT_STREQ(texts[k], s);
        free(s);
    }
}

UTEST(maths, TRM_2_one_or_several_each_cleared)
{
    char *s = trm_block("abc  ");
    ASSERT_TRUE(s != NULL);
    str_trim_right(s);
    EXPECT_EQ(3, (int)strlen(s));
    EXPECT_EQ(0, (int)s[3]);
    EXPECT_EQ(0, (int)s[4]);
    free(s);
    char *t = trm_block("a ");
    ASSERT_TRUE(t != NULL);
    str_trim_right(t);
    EXPECT_STREQ("a", t);
    free(t);
}

UTEST(maths, TRM_3_stops_at_the_first_non_space)
{
    char *s = trm_block("a b  ");
    ASSERT_TRUE(s != NULL);
    str_trim_right(s);
    EXPECT_STREQ("a b", s);
    free(s);
}

UTEST(maths, TRM_4_only_20h_counts)
{
    static const char *const texts[4] = {"a\t", "a\n", "a\x1F", "a\x21"};
    for (size_t k = 0; k < COUNT(texts); k++) {
        char *s = trm_block(texts[k]);
        ASSERT_TRUE(s != NULL);
        str_trim_right(s);
        EXPECT_STREQ(texts[k], s);
        free(s);
    }
}

UTEST(maths, TRM_5_leading_spaces_stay)
{
    char *s = trm_block(" a ");
    ASSERT_TRUE(s != NULL);
    str_trim_right(s);
    EXPECT_STREQ(" a", s);
    free(s);
}

UTEST(maths, TRM_6_all_spaces)
{
    // F-BLK with a space before the string: the byte the original would have cleared.
    unsigned char *g = block(5);
    ASSERT_TRUE(g != NULL);
    memcpy(g, "    \0", 5);
    char *s = (char *)g + 1;
    char *ret = str_trim_right(s);
    EXPECT_TRUE(ret == s);
    EXPECT_EQ(' ', (int)g[0]);
    EXPECT_EQ(0, (int)g[1]);
    EXPECT_EQ(0, (int)g[2]);
    EXPECT_EQ(0, (int)g[3]);
    EXPECT_EQ(0, (int)g[4]);
    free(g);
}

UTEST(maths, TRM_7_empty_string)
{
    unsigned char *g = block(1);
    ASSERT_TRUE(g != NULL);
    g[0] = 0;
    char *ret = str_trim_right((char *)g);
    EXPECT_TRUE(ret == (char *)g);
    EXPECT_EQ(0, (int)g[0]);
    free(g);
}

UTEST(maths, TRM_8_record_length)
{
    unsigned char *g = block(256);
    ASSERT_TRUE(g != NULL);
    memset(g, 'x', 200);
    memset(g + 200, ' ', 55);
    g[255] = 0;
    str_trim_right((char *)g);
    EXPECT_EQ(200, (int)strlen((char *)g));
    EXPECT_EQ((int)'x', (int)g[199]);
    int fails = 0;
    int count = 0;
    for (size_t i = 200; i <= 254; i++, count++) {
        fails += g[i] != 0;
    }
    EXPECT_EQ(55, count);
    EXPECT_EQ(0, fails);
    free(g);
}

// -------------------------------------------------------------------------- state and traces

UTEST(maths, RST_1_sprintf_buf_reset)
{
    memset(g_sprintf_buf, 0xFF, sizeof g_sprintf_buf);
    ASSERT_EQ(0xFF, (int)(unsigned char)g_sprintf_buf[0]);
    util_reset();
    EXPECT_EQ(0, (int)g_sprintf_buf[0]);
    EXPECT_EQ(0, (int)g_sprintf_buf[255]);
    int fails = 0;
    int count = 0;
    for (size_t i = 0; i < sizeof g_sprintf_buf; i++, count++) {
        fails += g_sprintf_buf[i] != 0;
    }
    EXPECT_EQ(256, count);
    EXPECT_EQ(0, fails);
}

UTEST(maths, RST_2_stream_still_resets)
{
    g_rand.seed = 0x1234u;
    BorlandRand other = {0x77u};
    util_reset();
    EXPECT_EQ(1u, g_rand.seed);
    EXPECT_EQ(0x77u, other.seed);
    g_rand.seed = 0x4321u;
    util_reset();
    EXPECT_EQ(1u, g_rand.seed);
}

#ifdef SJPORT_TRACE

// F-TRACE: a session and one run; the files written whole, then compared. fn makes the calls.
static bool trace_run(const char *leaf, void (*fn)(void), char *dir, size_t dir_size)
{
    if (!host_init(true)) {
        return false;
    }
    snprintf(dir, dir_size, "%s/%s", SJPORT_TEST_SCRATCH, leaf);
    if (!host_make_dirs(dir)) {
        return false;
    }
    trace_enable(dir);
    trace_begin_run("SJ");
    fn();
    return trace_finish();
}

static bool trace_file_is(const char *dir, const char *name, const char *expected)
{
    char path[800];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    if (data == NULL) {
        fprintf(stderr, "cannot read %s\n", path);
        return false;
    }
    bool same = size == strlen(expected) && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    return same;
}

static void trc_1_calls(void)
{
    BorlandRand r = {1u};
    DICE d = {6, 1, 0};
    char rec[256] = {0};
    char text[8] = {0};
    char trim[8] = "x ";
    (void)fix_sin(0);
    (void)fix_cos(0);
    (void)fix_mul(1, 1);
    (void)fix_asin(0);
    (void)isqrt_long(4);
    (void)dist_approx(1, 1);
    (void)dice_roll(&r, &d);
    (void)xor_decode_record(rec);
    (void)xor_decode_text(text, 1);
    (void)str_trim_right(trim);
}

UTEST(maths, TRC_1_function_counts)
{
    char dir[700];
    ASSERT_TRUE(trace_run("trace", trc_1_calls, dir, sizeof dir));
    EXPECT_TRUE(trace_file_is(dir, "functions.tsv",
                              "run\tmodule\tfunction\tcalls\tfirst\n"
                              "0\tSJ\tfix_sin\t2\t1\n"
                              "0\tSJ\tfix_cos\t1\t2\n"
                              "0\tSJ\tfix_mul\t1\t3\n"
                              "0\tSJ\tfix_asin\t1\t4\n"
                              "0\tSJ\tisqrt_long\t1\t5\n"
                              "0\tSJ\tdist_approx\t1\t6\n"
                              "0\tSJ\tdice_roll\t1\t7\n"
                              "0\tSJ\txor_decode_record\t1\t8\n"
                              "0\tSJ\txor_decode_text\t1\t9\n"
                              "0\tSJ\tstr_trim_right\t1\t10\n"));
}

static void trc_2_calls(void)
{
    BorlandRand r = {1u};
    DICE d = {6, 3, 2};
    (void)dice_roll(&r, &d);
}

UTEST(maths, TRC_2_dice_draws_in_rand_tsv)
{
    char dir[700];
    ASSERT_TRUE(trace_run("trace_rand", trc_2_calls, dir, sizeof dir));
    EXPECT_TRUE(trace_file_is(dir, "rand.tsv",
                              "run\tkind\tfunction\tvalue\n"
                              "0\tdraw\tdice_roll\t346\n"
                              "0\tdraw\tdice_roll\t130\n"
                              "0\tdraw\tdice_roll\t10982\n"));
}

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
