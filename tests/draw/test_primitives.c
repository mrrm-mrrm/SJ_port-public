// [DR-1.0.1 #68] draw.primitives (TA-1.0.1.3 §4.2, §4.3, AD-12 (a)-(c), §8; coding plan CP_68 §4):
// engine/draw's colour, pixel, line, span, rectangle, blits, areas, gfx_get_pixel,
// gfx_scroll_area, layers and the screen-update pair, against the reference C of SJ_decomp
// docs/asm/CODE_0614.md, CODE_065F.md, CODE_0689.md and docs/platform/video.md, gui.md. Expected
// values are literals worked from those sources (ORACLE block below, checked by
// tmp/oracle/cp68/check_constants.py), never computed by engine/draw. A helper points
// g_gfx_target_* at a test array with guard bytes on both sides, each case comparing the whole
// array (guards included) with the expected image; the rest use drawbuf_create. Deterministic,
// virtual time, host headless.
//
// Built a second time with PRIMITIVES_EXITS as test_draw_primitives_exits, whose primitives_exit
// cases end the process through error_exit; CTest runs each through tests/app/expect_exit.cmake
// and matches its stderr. Its main refuses to run without SDL's dummy video driver, which keeps
// the fatal's box on stderr.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/tick/tick.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ORACLE BEGIN: SJ_decomp src/common/gfx_layer.c's error codes and block names, the exits build's
// expected numbers (tests/CMakeLists.txt: "Error code 327.", "Error code 331.").
#define ORACLE_LAYER_ERROR_RECORD 0x147
#define ORACLE_LAYER_ERROR_PIXELS 0x14B
#define ORACLE_LAYER_NAME "layer"
#define ORACLE_LAYER_BUFFER_NAME "l buff"
// ORACLE END
_Static_assert(ORACLE_LAYER_ERROR_RECORD == 327, "tests/CMakeLists.txt: Error code 327.");
_Static_assert(ORACLE_LAYER_ERROR_PIXELS == 331, "tests/CMakeLists.txt: Error code 331.");

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ----------------------------------------------------------------------------- the test target

enum {
    TW = 16, // the test bitmap's stride
    TH = 10, // its rows
    TBYTES = TW * TH,
    GUARD = 2 * TW, // two whole rows: a row just outside the bitmap stays inside the array
    MEMORY = GUARD + TBYTES + GUARD,
    PRE = 0xAA,
    GUARD_BYTE = 0x5A,
    COLOR = 0x07, // the low byte of COLOR_WORD
    COLOR_WORD = 0x1207,
};

static uint8_t memory[MEMORY];
static uint8_t want[MEMORY];
static uint8_t prefill[MEMORY];

static uint8_t *bits(void) { return memory + GUARD; }

static void set_target(int16_t stride, int16_t rows, int16_t max_x, int16_t max_y, int16_t ox,
                       int16_t oy)
{
    g_gfx_target_bits = bits();
    g_gfx_target_stride = stride;
    g_gfx_target_rows = rows;
    g_gfx_target_max_x = max_x;
    g_gfx_target_max_y = max_y;
    g_gfx_target_origin_x = ox;
    g_gfx_target_origin_y = oy;
}

static void take_want(void)
{
    memcpy(want, memory, sizeof want);
    memcpy(prefill, memory, sizeof prefill);
}

// The array filled, guarded, the default target on it, g_gfx_color COLOR_WORD, no allocation
// failing.
static void fresh(void)
{
    draw_reset();
    mem_test_fail_alloc(0);
    memset(memory, GUARD_BYTE, sizeof memory);
    memset(bits(), PRE, TBYTES);
    take_want();
    set_target(TW, TH, TW - 1, TH - 1, 0, 0);
    gfx_set_color(COLOR_WORD);
}

// P(x, y) = 0x10 + y * 16 + x over the bitmap: every byte of the test's own making.
static uint8_t P(int x, int y) { return (uint8_t)(0x10 + y * 16 + x); }

static void fill_pattern(void)
{
    for (int y = 0; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            bits()[y * TW + x] = P(x, y);
        }
    }
    take_want();
}

static void want_v(int x, int y, uint8_t v) { want[GUARD + y * TW + x] = v; }

static void px(int x, int y) { want_v(x, y, COLOR); }

static bool want_changed(void) { return memcmp(want, prefill, sizeof want) != 0; }

static bool same(void) { return memcmp(memory, want, sizeof memory) == 0; }

static void fill_points(const int (*pts)[2], int n)
{
    for (int i = 0; i < n; i++) {
        px(pts[i][0], pts[i][1]);
    }
}

// ------------------------------------------------------------- colour, pixel, span, rectangle

UTEST(primitives, set_color_keeps_the_word)
{
    fresh();
    gfx_set_color(0x1234);
    EXPECT_EQ(0x1234, (int)g_gfx_color);
    gfx_put_pixel(5, 5);
    want_v(5, 5, 0x34);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, draw_reset_clears_the_colour)
{
    fresh();
    gfx_set_color(0x1234);
    ASSERT_EQ(0x1234, (int)g_gfx_color);
    draw_reset();
    EXPECT_EQ(0, (int)g_gfx_color);
}

UTEST(primitives, put_pixel_bitmap_coordinates)
{
    fresh();
    set_target(TW, TH, TW - 1, TH - 1, 2, 3);
    gfx_put_pixel(3, 2);
    px(3, 2);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, hline_order_clip_margins)
{
    fresh();
    gfx_hline(5, 2, 3); // reversed ends
    for (int x = 2; x <= 5; x++) {
        px(x, 3);
    }
    gfx_hline(-3, 2, 1); // left side clipped
    px(0, 1);
    px(1, 1);
    px(2, 1);
    gfx_hline(13, 20, 2); // right side clipped
    px(13, 2);
    px(14, 2);
    px(15, 2);
    gfx_hline(1, 2, -1); // y out
    gfx_hline(1, 2, 10);
    gfx_hline(-5, -1, 4); // x wholly out
    gfx_hline(16, 20, 4);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, 11, 5, 2, 2); // drawable 12 x 6, margins added
    gfx_hline(1, 2, 1);
    px(3, 3);
    px(4, 3);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, hline_clips_to_the_limits_before_the_margins)
{
    fresh();
    set_target(TW, TH, 11, 5, 2, 1); // drawable 12 x 6, margins (2, 1)
    gfx_hline(-3, 20, 1);            // cut to 0..11, then the margins: row 2, columns 2..13
    gfx_hline(20, -3, 5);            // reversed; the last row: row 6
    for (int x = 2; x <= 13; x++) {
        px(x, 2);
        px(x, 6);
    }
    gfx_hline(0, 3, 6);   // y = max_y + 1: inside the bitmap, dropped by the limit
    gfx_hline(0, 3, -1);  // y = -1: dropped, though y + margin is row 0
    gfx_hline(12, 13, 0); // x1 = max_x + 1: dropped by the limit
    gfx_hline(-2, -1, 0); // x2 < 0: dropped, though x + margin is on the bitmap
    gfx_hline(11, 11, 0); // the limit is inclusive: column 13, row 1
    gfx_hline(0, 0, 0);   // and so is 0: column 2, row 1
    px(13, 1);
    px(2, 1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, fill_rect_margins_and_limits)
{
    // Margins (2, 1), each added twice (CODE_0614.md Quirks): columns 1 + 4, 2 + 4 and rows
    // 1 + 2, 2 + 2.
    fresh();
    set_target(TW, TH, 11, 5, 2, 1);
    RECT r = {1, 1, 2, 2};
    gfx_fill_rect(&r);
    for (int y = 3; y <= 4; y++) {
        px(5, y);
        px(6, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Clipped by gfx_hline to the limits, not to the bitmap.
    fresh();
    set_target(TW, TH, 11, 5, 0, 0);
    RECT r2 = {-2, 4, 20, 8};
    gfx_fill_rect(&r2);
    for (int y = 4; y <= 5; y++) {
        for (int x = 0; x <= 11; x++) {
            px(x, y);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, fill_rect_rows_and_double_margin)
{
    fresh();
    RECT r = {1, 1, 3, 2};
    gfx_fill_rect(&r);
    for (int y = 1; y <= 2; y++) {
        for (int x = 1; x <= 3; x++) {
            px(x, y);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Margin 2: gfx_fill_rect adds it, gfx_hline adds it again (CODE_0614.md Quirks).
    fresh();
    set_target(TW, TH, 11, 5, 2, 2);
    RECT r2 = {1, 1, 2, 2};
    gfx_fill_rect(&r2);
    for (int y = 5; y <= 6; y++) {
        px(5, y);
        px(6, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, fill_rect_inverted_runs_the_loop)
{
    // y2 < y1: 65,536 + (y2 - y1 + 1) rows: every row outside y2 + 1 ... y1 - 1 (CODE_0614.md).
    fresh();
    RECT r = {2, 7, 4, 3};
    gfx_fill_rect(&r);
    for (int y = 0; y < TH; y++) {
        if (y >= 4 && y <= 6) {
            continue;
        }
        for (int x = 2; x <= 4; x++) {
            px(x, y);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // y2 = y1 - 1: n = 0, 65,536 rows: every row.
    fresh();
    RECT r2 = {1, 5, 2, 4};
    gfx_fill_rect(&r2);
    for (int y = 0; y < TH; y++) {
        px(1, y);
        px(2, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// ------------------------------------------------------------------------------------ gfx_line

UTEST(primitives, line_octants)
{
    // dx = 5, dy = 2, x-major: worked from CODE_065F.md's reference C.
    static const int down_x[][2] = {{1, 1}, {2, 1}, {3, 2}, {4, 2}, {5, 3}, {6, 3}};
    static const int up_x[][2] = {{1, 3}, {2, 3}, {3, 2}, {4, 2}, {5, 1}, {6, 1}};
    static const int down_y[][2] = {{1, 1}, {1, 2}, {2, 3}, {2, 4}, {3, 5}, {3, 6}};
    static const int up_y[][2] = {{1, 6}, {1, 5}, {2, 4}, {2, 3}, {3, 2}, {3, 1}};

    fresh();
    gfx_line(1, 1, 6, 3); // x-major, down
    fill_points(down_x, 6);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    gfx_line(6, 3, 1, 1); // the same line, ends swapped first
    fill_points(down_x, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(1, 3, 6, 1); // x-major, up
    fill_points(up_x, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(6, 1, 1, 3); // swapped
    fill_points(up_x, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(1, 1, 3, 6); // y-major, down
    fill_points(down_y, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(3, 6, 1, 1); // swapped
    fill_points(down_y, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(1, 6, 3, 1); // y-major, up
    fill_points(up_y, 6);
    EXPECT_TRUE(same());

    fresh();
    gfx_line(3, 1, 1, 6); // swapped
    fill_points(up_y, 6);
    EXPECT_TRUE(same());
}

UTEST(primitives, line_straight_diagonal_point)
{
    fresh();
    gfx_line(2, 4, 5, 4); // horizontal
    for (int x = 2; x <= 5; x++) {
        px(x, 4);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    gfx_line(5, 4, 2, 4); // horizontal, reversed
    for (int x = 2; x <= 5; x++) {
        px(x, 4);
    }
    EXPECT_TRUE(same());

    fresh();
    gfx_line(4, 2, 4, 5); // vertical
    for (int y = 2; y <= 5; y++) {
        px(4, y);
    }
    EXPECT_TRUE(same());

    fresh();
    gfx_line(4, 5, 4, 2); // vertical, reversed: starts at the signed minimum
    for (int y = 2; y <= 5; y++) {
        px(4, y);
    }
    EXPECT_TRUE(same());

    fresh();
    gfx_line(0, 0, 3, 3); // dx = dy: x-major
    for (int i = 0; i <= 3; i++) {
        px(i, i);
    }
    EXPECT_TRUE(same());

    fresh();
    gfx_line(7, 7, 7, 7); // a point: vertical, n = 1
    px(7, 7);
    EXPECT_TRUE(same());
}

UTEST(primitives, line_no_margins)
{
    fresh();
    set_target(TW, TH, 11, 5, 2, 2);
    gfx_line(1, 1, 3, 1);
    px(1, 1);
    px(2, 1);
    px(3, 1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Each other branch, at unequal margins and limits smaller than the line.
    static const int down_x[][2] = {{1, 1}, {2, 1}, {3, 2}, {4, 2}, {5, 3}, {6, 3}};
    static const int down_y[][2] = {{1, 1}, {1, 2}, {2, 3}, {2, 4}, {3, 5}, {3, 6}};
    fresh();
    set_target(TW, TH, 2, 1, 2, 3);
    gfx_line(4, 2, 4, 5); // vertical
    for (int y = 2; y <= 5; y++) {
        px(4, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, 2, 1, 2, 3);
    gfx_line(1, 1, 6, 3); // x-major
    fill_points(down_x, 6);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, 2, 1, 2, 3);
    gfx_line(1, 1, 3, 6); // y-major
    fill_points(down_y, 6);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, 2, 1, 2, 3);
    gfx_line(1, 8, 6, 8); // horizontal, on a row past max_y
    for (int x = 1; x <= 6; x++) {
        px(x, 8);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// A transcription of CODE_065F.md's reference C over the test bitmap: it plots at the same offsets
// and drops what lies outside the bitmap, AD-12 (a)'s rule.
static uint8_t ref_img[TBYTES];
static uint32_t ref_plots;

static void ref_plot(int x, int y, uint8_t color)
{
    long off = (long)y * TW + x;
    if (off >= 0 && off < TBYTES) {
        ref_img[off] = color;
        ref_plots++;
    }
}

static void ref_line(int x1, int y1, int x2, int y2, uint8_t color)
{
    int dx;
    int dy;
    int ystep = 1;
    int major;
    int minor;
    int e;
    int n;
    bool xmajor;
    if (x1 == x2) {
        int y = y1 < y2 ? y1 : y2;
        n = (y1 < y2 ? y2 - y1 : y1 - y2) + 1;
        while (n--) {
            ref_plot(x1, y++, color);
        }
        return;
    }
    if (x2 < x1) {
        int t = x1;
        x1 = x2;
        x2 = t;
        t = y1;
        y1 = y2;
        y2 = t;
    }
    dx = x2 - x1;
    dy = y2 - y1;
    if (dy == 0) {
        for (n = 0; n <= dx; n++) {
            ref_plot(x1 + n, y1, color);
        }
        return;
    }
    if (dy < 0) {
        dy = -dy;
        ystep = -1;
    }
    xmajor = dy <= dx;
    major = xmajor ? dx : dy;
    minor = xmajor ? dy : dx;
    e = 2 * minor - major;
    for (n = major + 1; n; n--) {
        ref_plot(x1, y1, color);
        if (xmajor) {
            x1++;
            if (e < 0) {
                e += 2 * minor;
            } else {
                e += 2 * (minor - major);
                y1 += ystep;
            }
        } else {
            y1 += ystep;
            if (e < 0) {
                e += 2 * minor;
            } else {
                e += 2 * (minor - major);
                x1++;
            }
        }
    }
}

UTEST(primitives, line_sweep_against_reference)
{
    fresh();
    // gfx_line takes bitmap coordinates: the margins and limits must change nothing, on any branch.
    set_target(TW, TH, 11, 5, 2, 3);
    ref_plots = 0;
    for (int y1 = -2; y1 < TH + 2; y1++) {
        for (int x1 = -2; x1 < TW + 2; x1++) {
            for (int y2 = -2; y2 < TH + 2; y2++) {
                for (int x2 = -2; x2 < TW + 2; x2++) {
                    memset(bits(), 0, TBYTES);
                    memset(ref_img, 0, sizeof ref_img);
                    gfx_set_color(COLOR);
                    gfx_line((int16_t)x1, (int16_t)y1, (int16_t)x2, (int16_t)y2);
                    ref_line(x1, y1, x2, y2, COLOR);
                    ASSERT_EQ(0, memcmp(bits(), ref_img, TBYTES));
                }
            }
        }
    }
    EXPECT_GT(ref_plots, (uint32_t)1000);
    // The guards stayed.
    memset(bits(), PRE, TBYTES);
    take_want();
    EXPECT_TRUE(same());
}

UTEST(primitives, line_sixteen_bit_quirks)
{
    // Coordinates too far apart: x2 - x1 is 40,000, whose 16-bit value is negative, so the line
    // swaps its ends and runs 25,537 pixels from x = 20,000 to the right: nothing on the bitmap.
    fresh();
    gfx_line(-20000, 0, 20000, 0);
    EXPECT_TRUE(same());
    // A positive control.
    gfx_line(0, 0, 1, 0);
    px(0, 0);
    px(1, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Vertical over 60,001 rows from the signed minimum: the bitmap's rows of column 3.
    fresh();
    gfx_line(3, -30000, 3, 30000);
    for (int y = 0; y < TH; y++) {
        px(3, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // The same reversed: the true signed minimum, whatever the 16-bit difference says.
    fresh();
    gfx_line(3, 30000, 3, -30000);
    for (int y = 0; y < TH; y++) {
        px(3, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // |y2 - y1| = 65,535: a count of 0, which the LOOP runs 65,536 times, from y = -32,768.
    fresh();
    gfx_line(3, -32768, 3, 32767);
    for (int y = 0; y < TH; y++) {
        px(3, y);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // y2 - y1 is 40,000, whose 16-bit value is negative: the line steps up from y = -20,000 and
    // never reaches the bitmap.
    fresh();
    gfx_line(3, -20000, 4, 20000);
    EXPECT_TRUE(same());
    gfx_line(0, 0, 0, 0); // a positive control
    px(0, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// The error term is 16-bit: 2 x minor wraps here, and the path differs from a 32-bit one from the
// first step. Literals worked from the disassembly (work/xmatch/disasm_sj.txt, 1667a-16836):
// dx = 26,481, dy = 26,311, x-major; and dx = 16,437, dy = 18,531, y-major.
static void want_offsets(const int *offsets, int n)
{
    for (int i = 0; i < n; i++) {
        want[GUARD + offsets[i]] = COLOR;
    }
}

UTEST(primitives, line_error_term_wraps_at_sixteen_bits)
{
    static const int x_major[] = {1, 18, 35, 52, 69, 86, 103, 120, 137, 154};
    fresh();
    gfx_line(-26460, -15513, 21, 10798);
    want_offsets(x_major, 10);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    static const int y_major[] = {11, 28, 45, 62, 79, 96, 113, 129, 146};
    fresh();
    gfx_line(7688, -11497, 24125, 7034);
    want_offsets(y_major, 9);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// --------------------------------------------------------------------------- AD-12 (a), the bound

UTEST(primitives, bound_put_pixel_edges)
{
    fresh();
    gfx_put_pixel(0, -1);  // y * stride + x = -16
    gfx_put_pixel(-1, 0);  // -1
    gfx_put_pixel(0, 10);  // 160: stride * rows
    gfx_put_pixel(16, 9);  // 160
    gfx_put_pixel(-16, 0); // -16
    EXPECT_TRUE(same());
    gfx_put_pixel(16, 0); // past the row's end: lands on the next row
    px(0, 1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, bound_hline_and_fill_rect)
{
    fresh();
    // Limits larger than the bitmap: the span runs through the bound.
    set_target(TW, TH, 40, 40, 0, 0);
    gfx_hline(0, 40, 9); // from 144, 41 bytes, cut at 160: row 9 whole
    for (int x = 0; x < TW; x++) {
        px(x, 9);
    }
    gfx_hline(0, 3, 12); // off the bitmap's end
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, 40, 40, 0, 0);
    RECT r = {0, 8, 40, 12};
    gfx_fill_rect(&r); // rows 8 and 9 whole (row 8's span ends inside row 10), 10 to 12 dropped
    for (int y = 8; y < TH; y++) {
        for (int x = 0; x < TW; x++) {
            px(x, y);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// gfx_hline clips x and y to the limits before it adds the margins, so only a negative margin takes
// it, and gfx_fill_rect through it, below byte 0.
UTEST(primitives, bound_hline_below_zero)
{
    fresh();
    set_target(TW, TH, TW - 1, TH - 1, -2, 0);
    gfx_hline(0, 3, 0); // bytes -2 to 1: the first two dropped
    px(0, 0);
    px(1, 0);
    gfx_hline(0, 1, 0); // bytes -2 and -1: wholly dropped
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    set_target(TW, TH, TW - 1, TH - 1, 0, -1);
    gfx_hline(13, 15, 0); // row -1: bytes -3 to -1
    gfx_hline(0, 1, 1);   // row 1 with the margin: bytes 0 and 1
    px(0, 0);
    px(1, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, bound_fill_rect_below_zero)
{
    // Margin -2, added twice: columns 0 to 5 into gfx_hline, then bytes -2 to 3 and 14 to 19.
    fresh();
    set_target(TW, TH, TW - 1, TH - 1, -2, 0);
    RECT r = {2, 0, 7, 1};
    gfx_fill_rect(&r);
    for (int x = 0; x <= 3; x++) {
        px(x, 0);
        px(x, 1);
    }
    px(14, 0);
    px(15, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Margin -1, added twice: row 0 at bytes -3 to -1 is dropped, row 1 lands on row 0.
    fresh();
    set_target(TW, TH, TW - 1, TH - 1, 0, -1);
    RECT r2 = {13, 1, 15, 2};
    gfx_fill_rect(&r2);
    px(13, 0);
    px(14, 0);
    px(15, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, bound_hline_past_the_row_end)
{
    // Limits past the row's end: the span runs onto the next row by the offset's arithmetic.
    fresh();
    set_target(TW, TH, 40, 40, 0, 0);
    gfx_hline(14, 17, 3); // bytes 62 to 65
    px(14, 3);
    px(15, 3);
    px(0, 4);
    px(1, 4);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, bound_line_edges)
{
    fresh();
    gfx_line(-2, 0, 3, 0); // horizontal, starting before the bitmap
    px(0, 0);
    px(1, 0);
    px(2, 0);
    px(3, 0);
    gfx_line(14, 9, 20, 9); // horizontal, running past its end
    px(14, 9);
    px(15, 9);
    gfx_line(3, -2, 3, 1); // vertical, starting above
    px(3, 0);
    px(3, 1);
    gfx_line(8, 8, 8, 12); // vertical, running past the last row
    px(8, 8);
    px(8, 9);
    gfx_line(-1, -1, 1, 1); // a diagonal crossing the first byte
    px(0, 0);
    px(1, 1);
    gfx_line(16, 2, 16, 3); // a column past the row's end lands on the next row
    px(0, 3);
    px(0, 4);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, bound_get_pixel)
{
    fresh();
    fill_pattern();
    EXPECT_EQ((int)P(3, 2), (int)gfx_get_pixel(3, 2));
    EXPECT_EQ(0, (int)gfx_get_pixel(0, -1));
    EXPECT_EQ(0, (int)gfx_get_pixel(-1, 0));
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 10));
    EXPECT_EQ(0, (int)gfx_get_pixel(16, 9));
    EXPECT_EQ((int)P(0, 1), (int)gfx_get_pixel(16, 0)); // past the row's end: the next row
    EXPECT_TRUE(same());                                // reads wrote nothing
}

UTEST(primitives, cleared_target_drops_everything)
{
    fresh();
    fill_pattern();
    draw_reset(); // no target
    gfx_set_color(COLOR_WORD);
    gfx_put_pixel(0, 0);
    gfx_line(0, 0, 3, 3);
    gfx_hline(0, 3, 0);
    RECT r = {0, 0, 3, 3};
    gfx_fill_rect(&r);
    gfx_fill_area(1, 0, 0, 3, 3);
    uint8_t buf[16] = {0x77};
    gfx_put_area(buf, 0, 0, 3, 0);
    gfx_get_area(buf, 0, 0, 3, 0);
    EXPECT_EQ(0, (int)buf[0]);
    gfx_scroll_area(-1, 0, 0, 3, 3);
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 0));
    EXPECT_TRUE(same()); // the array the target pointed at stays
    gfx_set_color(COLOR_WORD);
    set_target(TW, TH, TW - 1, TH - 1, 0, 0);
    gfx_put_pixel(0, 0);
    want_v(0, 0, COLOR);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// AD-12 (a): the other forms of "no target": a NULL bitmap under a live shape, a stride or a row
// count of 0, and both negative, whose product would be positive.
UTEST(primitives, no_target_shapes_write_and_read_nothing)
{
    fresh();
    fill_pattern();
    set_target(TW, TH, TW - 1, TH - 1, 0, 0);
    g_gfx_target_bits = NULL;
    gfx_put_pixel(0, 0);
    gfx_hline(0, 3, 0);
    gfx_fill_area(1, 0, 0, 3, 0);
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 0));
    EXPECT_TRUE(same());

    set_target(TW, 0, TW - 1, TH - 1, 0, 0);
    gfx_put_pixel(0, 0);
    gfx_hline(0, 3, 0);
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 0));
    EXPECT_TRUE(same());

    set_target(0, TH, TW - 1, TH - 1, 0, 0);
    gfx_put_pixel(0, 0);
    gfx_hline(0, 3, 0);
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 0));
    EXPECT_TRUE(same());

    set_target(-TW, -TH, TW - 1, TH - 1, 0, 0);
    gfx_put_pixel(0, 0);
    gfx_hline(0, 3, 0);
    EXPECT_EQ(0, (int)gfx_get_pixel(0, 0));
    EXPECT_TRUE(same());

    set_target(TW, TH, TW - 1, TH - 1, 0, 0); // a positive control
    gfx_put_pixel(0, 0);
    want_v(0, 0, COLOR);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

// ----------------------------------------------------------------------------------------- blits

enum { SW = 8, SH = 4 };
static uint8_t src8[SW * SH];

static uint8_t S(int x, int y) { return (uint8_t)(0x40 + y * SW + x); }

static void fill_src(void)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            src8[y * SW + x] = S(x, y);
        }
    }
}

UTEST(primitives, blit_width_and_strides)
{
    fresh();
    fill_src();
    draw_reset(); // the bitmap is not the target: the caller's to stay inside
    gfx_blit(src8, 2, 1, SW, bits(), 3, 4, TW, 3, 2);
    for (int j = 0; j < 2; j++) {
        for (int i = 0; i < 3; i++) {
            want_v(3 + i, 4 + j, S(2 + i, 1 + j));
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    gfx_blit(src8, 0, 0, SW, bits(), 8, 1, TW, 4, 1); // an even width
    for (int i = 0; i < 4; i++) {
        want_v(8 + i, 1, S(i, 0));
    }
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_transparent_low_byte_of_key)
{
    fresh();
    fill_src();
    draw_reset();
    // S(3, 1) = 0x4B; the key's high byte is ignored.
    gfx_blit_transparent(src8, 2, 1, SW, bits(), 3, 4, TW, 3, 2, 0x014B);
    for (int j = 0; j < 2; j++) {
        for (int i = 0; i < 3; i++) {
            if (S(2 + i, 1 + j) != 0x4B) {
                want_v(3 + i, 4 + j, S(2 + i, 1 + j));
            }
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_size_zero_or_negative)
{
    fresh();
    fill_src();
    draw_reset();
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, 0, 1);
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, 1, 0);
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, -1, 1);
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, 1, -1);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 0, 0, TW, 0, 1, 0);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 0, 0, TW, 1, 0, 0);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 0, 0, TW, -1, 1, 0);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 0, 0, TW, 1, -1, 0);
    EXPECT_TRUE(same());
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, 1, 1); // a positive control
    want_v(0, 0, S(0, 0));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_and_layers_with_no_target)
{
    fresh();
    fill_pattern();
    fill_src();
    draw_reset(); // the target's bits are NULL: a blit's NULL bitmap is the target
    uint8_t out[3];
    memset(out, 0x33, sizeof out);
    gfx_blit(NULL, 0, 0, TW, out, 0, 0, 4, 2, 1); // reads 0
    EXPECT_EQ(0, (int)out[0]);
    EXPECT_EQ(0, (int)out[1]);
    EXPECT_EQ(0x33, (int)out[2]);
    memset(out, 0x33, sizeof out);
    gfx_blit_transparent(NULL, 0, 0, TW, out, 0, 0, 4, 2, 1, 0xFF);
    EXPECT_EQ(0, (int)out[0]);
    EXPECT_EQ(0x33, (int)out[2]);
    gfx_blit(src8, 0, 0, SW, NULL, 0, 0, TW, 2, 1); // writes dropped, no fault
    gfx_blit_transparent(src8, 0, 0, SW, NULL, 0, 0, TW, 2, 1, 0xFF);

    uint8_t store[4];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store;
    l.size = sizeof store;
    gfx_layer_save(0, 0, 1, 1, &l); // reads 0
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(0, (int)store[i]);
    }
    memset(store, 0x77, sizeof store);
    gfx_layer_restore(&l); // writes dropped
    EXPECT_TRUE(same());   // the array the target pointed at stays
}

UTEST(primitives, blit_transparent_skip_keeps_the_target)
{
    fresh();
    fill_src();
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 3, 1, TW, 4, 1, S(1, 0));
    want_v(3, 1, S(0, 0));
    want_v(5, 1, S(2, 0)); // column 4 is the key's: the target's byte stays
    want_v(6, 1, S(3, 0));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_target_with_another_stride)
{
    // Row offsets dy x 8 + dx: bytes 17, 18 and 25, 26 of the bitmap, not the target's rows.
    fresh();
    fill_src();
    gfx_blit(src8, 0, 0, SW, bits(), 1, 2, 8, 2, 2);
    want_v(1, 1, S(0, 0));
    want_v(2, 1, S(1, 0));
    want_v(9, 1, S(0, 1));
    want_v(10, 1, S(1, 1));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    fill_pattern();
    uint8_t out[5];
    memset(out, 0x33, sizeof out);
    gfx_blit(bits(), 1, 2, 8, out, 0, 0, 2, 2, 2);
    EXPECT_EQ((int)P(1, 1), (int)out[0]);
    EXPECT_EQ((int)P(2, 1), (int)out[1]);
    EXPECT_EQ((int)P(9, 1), (int)out[2]);
    EXPECT_EQ((int)P(10, 1), (int)out[3]);
    EXPECT_EQ(0x33, (int)out[4]);
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_row_offset_is_unsigned)
{
    // sy = -1 is row 65,535 of the unsigned product (gfx_blit.c), past the bitmap's end, so the
    // bytes read 0 even with sx = TW, where a signed product would land on byte 0.
    fresh();
    fill_pattern();
    uint8_t out[3];
    memset(out, 0x33, sizeof out);
    gfx_blit(bits(), TW, -1, TW, out, 0, 0, 4, 2, 1);
    EXPECT_EQ(0, (int)out[0]);
    EXPECT_EQ(0, (int)out[1]);
    EXPECT_EQ(0x33, (int)out[2]);
    EXPECT_TRUE(same());

    // As the destination, dx = TW, dy = -1: dropped likewise, not written to byte 0.
    fresh();
    fill_src();
    gfx_blit(src8, 0, 0, SW, bits(), TW, -1, TW, 2, 1);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), TW, -1, TW, 2, 1, 0xFF);
    EXPECT_TRUE(same());
    gfx_blit(src8, 0, 0, SW, bits(), 0, 0, TW, 1, 1); // a positive control
    want_v(0, 0, S(0, 0));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_row_offset_past_sixteen_bits)
{
    // 180 x 400 = 72,000: the unsigned product is 32-bit, as gfx_blit.c's (CODE_0689.md).
    enum { BW = 400, BH = 200 };
    static uint8_t big[BW * BH];
    fresh();
    memset(big, 0, sizeof big);
    big[72000 + 5] = 0xC1;
    big[72000 + 6] = 0xC2;
    gfx_blit(big, 5, 180, BW, bits(), 0, 0, TW, 2, 1);
    want_v(0, 0, 0xC1);
    want_v(1, 0, 0xC2);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fill_src();
    memset(big, 0, sizeof big);
    gfx_blit(src8, 0, 0, SW, big, 5, 180, BW, 2, 1);
    EXPECT_EQ((int)S(0, 0), (int)big[72000 + 5]);
    EXPECT_EQ((int)S(1, 0), (int)big[72000 + 6]);
    EXPECT_EQ(0, (int)big[72000 + 7]);
}

UTEST(primitives, blit_target_as_destination_is_bounded)
{
    fresh();
    fill_src();
    // Row 9, x = 14: bytes 158, 159 written, 160 and 161 dropped; the next row wholly dropped.
    gfx_blit(src8, 0, 0, SW, bits(), 14, 9, TW, 4, 2);
    want_v(14, 9, S(0, 0));
    want_v(15, 9, S(1, 0));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    fill_src();
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 14, 9, TW, 4, 2, 0xFF);
    want_v(14, 9, S(0, 0));
    want_v(15, 9, S(1, 0));
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_target_as_source_reads_zero_outside)
{
    fresh();
    fill_pattern();
    uint8_t out[4 * 2 + 2];
    memset(out, 0x33, sizeof out);
    gfx_blit(bits(), 14, 9, TW, out, 0, 0, 4, 4, 2);
    EXPECT_EQ((int)P(14, 9), (int)out[0]);
    EXPECT_EQ((int)P(15, 9), (int)out[1]);
    EXPECT_EQ(0, (int)out[2]); // bytes 160, 161
    EXPECT_EQ(0, (int)out[3]);
    for (int i = 4; i < 8; i++) {
        EXPECT_EQ(0, (int)out[i]);
    }
    EXPECT_EQ(0x33, (int)out[8]); // the row's guard
}

// The rows of a 4 x 2 blit from the target at sx = -2, sy = 0: bytes -2 to 1, then 14 to 17.
static void want_below_zero_rows(const uint8_t *out, uint8_t outside, int *mismatches)
{
    *mismatches += out[0] != outside;
    *mismatches += out[1] != outside;
    *mismatches += out[2] != P(0, 0);
    *mismatches += out[3] != P(1, 0);
    *mismatches += out[4] != P(14, 0);
    *mismatches += out[5] != P(15, 0);
    *mismatches += out[6] != P(0, 1);
    *mismatches += out[7] != P(1, 1);
    *mismatches += out[8] != 0x33; // the row's guard
}

UTEST(primitives, blit_target_as_source_below_zero)
{
    uint8_t out[4 * 2 + 2];
    int mismatches = 0;

    fresh();
    fill_pattern();
    memset(out, 0x33, sizeof out);
    gfx_blit(bits(), -2, 0, TW, out, 0, 0, 4, 4, 2);
    want_below_zero_rows(out, 0, &mismatches);
    EXPECT_EQ(0, mismatches);
    EXPECT_TRUE(same());

    // Transparent, a key no byte has: the bytes outside read 0 and are copied.
    memset(out, 0x33, sizeof out);
    gfx_blit_transparent(bits(), -2, 0, TW, out, 0, 0, 4, 4, 2, 0xFF);
    want_below_zero_rows(out, 0, &mismatches);
    EXPECT_EQ(0, mismatches);

    // Transparent, key 0: the bytes outside read 0, so they are skipped.
    memset(out, 0x33, sizeof out);
    gfx_blit_transparent(bits(), -2, 0, TW, out, 0, 0, 4, 4, 2, 0);
    want_below_zero_rows(out, 0x33, &mismatches);
    EXPECT_EQ(0, mismatches);

    // sy = -1: the unsigned product is far past the bitmap's end, so the row reads 0.
    memset(out, 0x33, sizeof out);
    gfx_blit(bits(), 0, -1, TW, out, 0, 0, 4, 2, 1);
    EXPECT_EQ(0, (int)out[0]);
    EXPECT_EQ(0, (int)out[1]);
    EXPECT_EQ(0x33, (int)out[2]);
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_transparent_target_as_source_past_the_end)
{
    fresh();
    fill_pattern();
    uint8_t out[4 * 2 + 2];
    memset(out, 0x33, sizeof out);
    gfx_blit_transparent(bits(), 14, 9, TW, out, 0, 0, 4, 4, 2, 0xFF);
    EXPECT_EQ((int)P(14, 9), (int)out[0]);
    EXPECT_EQ((int)P(15, 9), (int)out[1]);
    for (int i = 2; i < 8; i++) {
        EXPECT_EQ(0, (int)out[i]); // bytes 160 and up
    }
    EXPECT_EQ(0x33, (int)out[8]); // the row's guard
    EXPECT_TRUE(same());
}

UTEST(primitives, blit_target_as_destination_below_zero)
{
    // dx = -2, dy = 0: row 0 at bytes -2 to 1, row 1 at 14 to 17.
    fresh();
    fill_src();
    gfx_blit(src8, 0, 0, SW, bits(), -2, 0, TW, 4, 2);
    want_v(0, 0, S(2, 0));
    want_v(1, 0, S(3, 0));
    want_v(14, 0, S(0, 1));
    want_v(15, 0, S(1, 1));
    want_v(0, 1, S(2, 1));
    want_v(1, 1, S(3, 1));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    fill_src();
    gfx_blit_transparent(src8, 0, 0, SW, bits(), -2, 0, TW, 4, 2, 0xFF);
    want_v(0, 0, S(2, 0));
    want_v(1, 0, S(3, 0));
    want_v(14, 0, S(0, 1));
    want_v(15, 0, S(1, 1));
    want_v(0, 1, S(2, 1));
    want_v(1, 1, S(3, 1));
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // dy = -1: the unsigned product is far past the bitmap's end, so the row is dropped.
    fresh();
    fill_src();
    gfx_blit(src8, 0, 0, SW, bits(), 0, -1, TW, 2, 1);
    gfx_blit_transparent(src8, 0, 0, SW, bits(), 0, -1, TW, 2, 1, 0xFF);
    EXPECT_TRUE(same());
}

// ----------------------------------------------------------------------- areas and helpers

UTEST(primitives, get_area_rectangle_no_margins)
{
    fresh();
    fill_pattern();
    set_target(TW, TH, 11, 5, 2, 2);
    uint8_t buf[8];
    memset(buf, 0x33, sizeof buf);
    gfx_get_area(buf, 2, 1, 4, 2);
    EXPECT_EQ((int)P(2, 1), (int)buf[0]);
    EXPECT_EQ((int)P(3, 1), (int)buf[1]);
    EXPECT_EQ((int)P(4, 1), (int)buf[2]);
    EXPECT_EQ((int)P(2, 2), (int)buf[3]);
    EXPECT_EQ((int)P(3, 2), (int)buf[4]);
    EXPECT_EQ((int)P(4, 2), (int)buf[5]);
    EXPECT_EQ(0x33, (int)buf[6]);
    EXPECT_EQ(0x33, (int)buf[7]);
    EXPECT_TRUE(same());
}

UTEST(primitives, put_area_rectangle_no_margins)
{
    fresh();
    set_target(TW, TH, 11, 5, 2, 2);
    const uint8_t buf[6] = {1, 2, 3, 4, 5, 6};
    gfx_put_area(buf, 2, 1, 4, 2);
    want_v(2, 1, 1);
    want_v(3, 1, 2);
    want_v(4, 1, 3);
    want_v(2, 2, 4);
    want_v(3, 2, 5);
    want_v(4, 2, 6);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, fill_area_low_byte)
{
    fresh();
    set_target(TW, TH, 11, 5, 2, 2);
    gfx_fill_area(0x0109, 1, 1, 2, 2);
    for (int y = 1; y <= 2; y++) {
        for (int x = 1; x <= 2; x++) {
            want_v(x, y, 0x09);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, area_width_zero_draws_nothing)
{
    fresh();
    gfx_fill_area(1, 5, 2, 4, 3); // x2 = x1 - 1
    gfx_fill_area(1, 5, 2, 6, 2); // a width of 2 as a control
    want_v(5, 2, 1);
    want_v(6, 2, 1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, area_edges_bound)
{
    fresh();
    fill_pattern();
    uint8_t buf[4 * 2 + 1];
    memset(buf, 0x33, sizeof buf);
    gfx_get_area(buf, 14, 9, 17, 10); // bytes 160 and up read 0
    EXPECT_EQ((int)P(14, 9), (int)buf[0]);
    EXPECT_EQ((int)P(15, 9), (int)buf[1]);
    EXPECT_EQ(0, (int)buf[2]);
    EXPECT_EQ(0, (int)buf[3]);
    for (int i = 4; i < 8; i++) {
        EXPECT_EQ(0, (int)buf[i]);
    }
    EXPECT_EQ(0x33, (int)buf[8]); // no more than w x h bytes

    fresh();
    const uint8_t in[4 * 2] = {1, 2, 3, 4, 5, 6, 7, 8};
    gfx_put_area(in, 14, 9, 17, 10);
    want_v(14, 9, 1);
    want_v(15, 9, 2);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    gfx_fill_area(9, 14, 9, 17, 10);
    want_v(14, 9, 9);
    want_v(15, 9, 9);
    EXPECT_TRUE(same());
}

UTEST(primitives, area_below_zero)
{
    // x1 = -2, 4 x 2: row 0 at bytes -2 to 1, row 1 at 14 to 17.
    fresh();
    fill_pattern();
    uint8_t buf[4 * 2 + 1];
    memset(buf, 0x33, sizeof buf);
    gfx_get_area(buf, -2, 0, 1, 1);
    EXPECT_EQ(0, (int)buf[0]);
    EXPECT_EQ(0, (int)buf[1]);
    EXPECT_EQ((int)P(0, 0), (int)buf[2]);
    EXPECT_EQ((int)P(1, 0), (int)buf[3]);
    EXPECT_EQ((int)P(14, 0), (int)buf[4]);
    EXPECT_EQ((int)P(15, 0), (int)buf[5]);
    EXPECT_EQ((int)P(0, 1), (int)buf[6]);
    EXPECT_EQ((int)P(1, 1), (int)buf[7]);
    EXPECT_EQ(0x33, (int)buf[8]);
    EXPECT_TRUE(same());

    // y1 = -1: bytes -2 and -1.
    memset(buf, 0x33, sizeof buf);
    gfx_get_area(buf, 14, -1, 15, -1);
    EXPECT_EQ(0, (int)buf[0]);
    EXPECT_EQ(0, (int)buf[1]);
    EXPECT_EQ(0x33, (int)buf[2]);
    EXPECT_TRUE(same());

    fresh();
    const uint8_t in[4 * 2] = {1, 2, 3, 4, 5, 6, 7, 8};
    gfx_put_area(in, -2, 0, 1, 1);
    want_v(0, 0, 3);
    want_v(1, 0, 4);
    want_v(14, 0, 5);
    want_v(15, 0, 6);
    want_v(0, 1, 7);
    want_v(1, 1, 8);
    gfx_put_area(in, 14, -1, 15, -1); // bytes -2 and -1: dropped
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    gfx_fill_area(9, -2, 0, 1, 1);
    want_v(0, 0, 9);
    want_v(1, 0, 9);
    want_v(14, 0, 9);
    want_v(15, 0, 9);
    want_v(0, 1, 9);
    want_v(1, 1, 9);
    gfx_fill_area(9, 14, -1, 15, -1); // bytes -2 and -1: dropped
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, area_height_zero_runs_to_the_end)
{
    // y2 = y1 - 1: 65,536 rows from y1: the target's rows from y1 on, the rest dropped.
    fresh();
    gfx_fill_area(9, 2, 3, 2, 2);
    for (int y = 3; y < TH; y++) {
        want_v(2, y, 9);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    static uint8_t tall[65536 + 2];
    memset(tall, 0x77, sizeof tall);
    gfx_put_area(tall, 2, 3, 2, 2);
    for (int y = 3; y < TH; y++) {
        want_v(2, y, 0x77);
    }
    EXPECT_TRUE(same());

    fresh();
    fill_pattern();
    memset(tall, 0x77, sizeof tall);
    gfx_get_area(tall, 2, 3, 2, 2);
    EXPECT_EQ((int)P(2, 3), (int)tall[0]);
    EXPECT_EQ((int)P(2, 9), (int)tall[6]);
    EXPECT_EQ(0, (int)tall[7]);     // the first row past the bitmap
    EXPECT_EQ(0, (int)tall[65535]); // the 65,536th row
    EXPECT_EQ(0x77, (int)tall[65536]);
}

UTEST(primitives, area_width_zero_for_get_and_put)
{
    fresh();
    fill_pattern();
    uint8_t buf[3];
    memset(buf, 0x33, sizeof buf);
    gfx_get_area(buf, 5, 2, 4, 3); // x2 = x1 - 1: no byte taken from either row
    EXPECT_EQ(0x33, (int)buf[0]);
    EXPECT_EQ(0x33, (int)buf[2]);
    gfx_put_area(buf, 5, 2, 4, 3);
    EXPECT_TRUE(same());
    gfx_put_area(buf, 5, 2, 5, 2); // a width of 1 as a control
    want_v(5, 2, 0x33);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, area_inverted_width_is_sixty_five_thousand_bytes)
{
    // x2 = x1 - 2: w = 65,535 bytes in the one row, from byte 37 to the bitmap's end.
    fresh();
    gfx_fill_area(9, 5, 2, 3, 2);
    for (int off = 37; off < TBYTES; off++) {
        want[GUARD + off] = 9;
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    static uint8_t tall[65536 + 2];
    fresh();
    memset(tall, 0x77, sizeof tall);
    gfx_put_area(tall, 5, 2, 3, 2);
    for (int off = 37; off < TBYTES; off++) {
        want[GUARD + off] = 0x77;
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    fresh();
    fill_pattern();
    memset(tall, 0x77, sizeof tall);
    gfx_get_area(tall, 5, 2, 3, 2);
    EXPECT_EQ((int)P(5, 2), (int)tall[0]);
    EXPECT_EQ((int)P(15, 9), (int)tall[TBYTES - 37 - 1]);
    EXPECT_EQ(0, (int)tall[TBYTES - 37]); // past the bitmap: reads 0
    EXPECT_EQ(0, (int)tall[65534]);       // the 65,535th byte
    EXPECT_EQ(0x77, (int)tall[65535]);    // no more
    EXPECT_TRUE(same());
}

UTEST(primitives, area_inverted_height_wraps)
{
    // y2 = y1 - 2: 65,535 rows from y1: the rest of the bitmap, the others dropped.
    fresh();
    gfx_fill_area(9, 2, 5, 2, 3);
    for (int y = 5; y < TH; y++) {
        want_v(2, y, 9);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, get_pixel_no_margins_and_the_whole_byte)
{
    fresh();
    fill_pattern();
    set_target(TW, TH, 11, 5, 2, 3);
    EXPECT_EQ((int)P(3, 2), (int)gfx_get_pixel(3, 2)); // with margins it would read P(5, 5)
    EXPECT_GT((int)P(3, 9), 0x7F);                     // a byte above 7Fh, returned unsigned
    EXPECT_EQ((int)P(3, 9), (int)gfx_get_pixel(3, 9));
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_no_margins)
{
    // Up: rows 1 and 2 of columns 1 to 3 take rows 2 and 3, then rows 2 and 3 are cleared.
    fresh();
    fill_pattern();
    set_target(TW, TH, 11, 5, 2, 3);
    gfx_scroll_area(-1, 1, 1, 3, 3);
    for (int x = 1; x <= 3; x++) {
        want_v(x, 1, P(x, 2));
        want_v(x, 2, 0);
        want_v(x, 3, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Down: rows 3 and 2 take rows 2 and 1, then rows 1 and 2 are cleared.
    fresh();
    fill_pattern();
    set_target(TW, TH, 11, 5, 2, 3);
    gfx_scroll_area(1, 1, 1, 3, 3);
    for (int x = 1; x <= 3; x++) {
        want_v(x, 3, P(x, 2));
        want_v(x, 1, 0);
        want_v(x, 2, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_row_count_wraps)
{
    // dy = -20 on a height of 4: (uint16_t)(4 - 20) = 65,520 rows. Row 2 onward reads row 22 onward
    // (0, past the end), the rows past the end are dropped; the clear (rows -15..5) ends at row 5.
    fresh();
    fill_pattern();
    gfx_scroll_area(-20, 1, 2, 3, 5);
    for (int y = 0; y < TH; y++) {
        for (int x = 1; x <= 3; x++) {
            want_v(x, y, 0);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // dy = 20: the same count from row 5 up, reading row -15 down (0); the clear is rows 2..22.
    fresh();
    fill_pattern();
    gfx_scroll_area(20, 1, 2, 3, 5);
    for (int y = 0; y < TH; y++) {
        for (int x = 1; x <= 3; x++) {
            want_v(x, y, 0);
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_width_zero_copies_nothing)
{
    fresh();
    fill_pattern();
    gfx_scroll_area(-1, 5, 1, 4, 3); // x2 = x1 - 1: nothing copied, nothing cleared
    gfx_scroll_area(1, 5, 1, 4, 3);
    EXPECT_TRUE(same());
    gfx_scroll_area(0, 5, 1, 5, 3); // a width of 1 as a control: row 3 of column 5 cleared
    want_v(5, 3, 0);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_wider_than_the_stride_copies_forward)
{
    // n = 32 on a stride of 16, dy = 1: the copies overlap their own destination, and a forward
    // byte copy (Borland's memcpy) repeats what it has just written. Worked from gui.c: rows 3
    // and 4 end as rows 1 and 2 (a memmove would give rows 2 and 3); the clear takes rows 0 to 2.
    fresh();
    fill_pattern();
    gfx_scroll_area(1, 0, 0, 31, 3);
    for (int x = 0; x < TW; x++) {
        want_v(x, 0, 0);
        want_v(x, 1, 0);
        want_v(x, 2, 0);
        want_v(x, 3, P(x, 1));
        want_v(x, 4, P(x, 2));
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_width_past_sixteen_bits)
{
    // x2 = x1 - 2: n = 65,535 bytes from row 5, column 5 (byte 85), dy = -2, 3 rows, forward. The
    // first row leaves bytes 85..127 = bytes 117..159 of the bitmap, 128..159 = 0; the second and
    // third rows and the clear (from byte 117) leave 0 from byte 101 on.
    fresh();
    fill_pattern();
    for (int k = 0; k < 16; k++) {
        want[GUARD + 85 + k] = (uint8_t)(0x10 + 117 + k);
    }
    for (int off = 101; off < TBYTES; off++) {
        want[GUARD + off] = 0;
    }
    gfx_scroll_area(-2, 5, 5, 3, 9);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_up)
{
    fresh();
    fill_pattern();
    gfx_scroll_area(-2, 1, 1, 3, 6);
    for (int x = 1; x <= 3; x++) {
        want_v(x, 1, P(x, 3));
        want_v(x, 2, P(x, 4));
        want_v(x, 3, P(x, 5));
        want_v(x, 4, 0); // |dy| + 1 rows cleared: 4, 5, 6
        want_v(x, 5, 0);
        want_v(x, 6, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_down)
{
    fresh();
    fill_pattern();
    gfx_scroll_area(2, 1, 1, 3, 6);
    for (int x = 1; x <= 3; x++) {
        want_v(x, 1, 0); // |dy| + 1 rows cleared: 1, 2, 3
        want_v(x, 2, 0);
        want_v(x, 3, 0);
        want_v(x, 4, P(x, 2));
        want_v(x, 5, P(x, 3));
        want_v(x, 6, P(x, 4));
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_zero_clears_the_last_row)
{
    fresh();
    fill_pattern();
    gfx_scroll_area(0, 1, 1, 3, 6);
    for (int x = 1; x <= 3; x++) {
        want_v(x, 6, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_past_the_end)
{
    // Up, reading past the end: dst 128, src 144, three rows. Row 8 takes row 9, row 9 reads 0,
    // the third copy is dropped; the clear (rows 10, 11) is dropped too.
    fresh();
    fill_pattern();
    gfx_scroll_area(-1, 0, 8, 3, 11);
    for (int x = 0; x <= 3; x++) {
        want_v(x, 8, P(x, 9));
        want_v(x, 9, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Down, writing past the end: dst 176, then 160, both dropped; row 9 takes row 8; the clear
    // (rows 8, 9) wins.
    fresh();
    fill_pattern();
    gfx_scroll_area(1, 0, 8, 3, 11);
    for (int x = 0; x <= 3; x++) {
        want_v(x, 8, 0);
        want_v(x, 9, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, scroll_area_below_zero)
{
    // Down, reading below 0: dst 16, src 0, three rows. Row 1 takes row 0, row 0 reads 0, the third
    // copy is dropped; the clear (rows -2, -1) is dropped too.
    fresh();
    fill_pattern();
    gfx_scroll_area(1, 0, -2, 3, 1);
    for (int x = 0; x <= 3; x++) {
        want_v(x, 1, P(x, 0));
        want_v(x, 0, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());

    // Up, writing below 0: dst -32, then -16, both dropped; row 0 takes row 1; the clear (rows 0,
    // 1) wins.
    fresh();
    fill_pattern();
    gfx_scroll_area(-1, 0, -2, 3, 1);
    for (int x = 0; x <= 3; x++) {
        want_v(x, 0, 0);
        want_v(x, 1, 0);
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

static uint32_t waits;

static void observe(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    waits++;
}

// Host up headless in virtual time, its queue empty; the program images; no allocation failing.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, observe, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    mem_test_fail_alloc(0);
    waits = 0;
    return true;
}

static int pending(const DRAWBUF *db)
{
    int n = 0;
    for (int i = 0; i < db->n_update; i++) {
        n += db->update[i].flag != 0;
    }
    return n;
}

static DRAWBUF *make_buffer(int16_t w, int16_t h, int32_t erase_size, int16_t n_erase)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    return drawbuf_create(w, h, 0, 10, erase_size, n_erase, &pos, &margin);
}

UTEST(primitives, scroll_area_marks_nothing_dirty)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = make_buffer(20, 10, 0, 0);
    ASSERT_TRUE(db != NULL);
    drawbuf_present();
    ASSERT_EQ(0, pending(db));
    gfx_scroll_area(-1, 0, 0, 19, 9);
    EXPECT_EQ(0, pending(db));
    drawbuf_free(db);
}

// ---------------------------------------------------------------------------------------- layers

UTEST(primitives, layer_allocated_and_round_trip)
{
    fresh();
    fill_pattern();
    size_t base = mem_test_live();
    GFX_LAYER *l = gfx_layer_save(2, 1, 4, 2, NULL);
    ASSERT_TRUE(l != NULL);
    ASSERT_TRUE(l->pixels != NULL);
    EXPECT_EQ(base + 2, mem_test_live());
    EXPECT_EQ(3, (int)l->width);
    EXPECT_EQ(2, (int)l->height);
    EXPECT_EQ((uint32_t)6, l->size);
    EXPECT_EQ(2, (int)l->r.x1);
    EXPECT_EQ(1, (int)l->r.y1);
    EXPECT_EQ(4, (int)l->r.x2);
    EXPECT_EQ(2, (int)l->r.y2);
    EXPECT_EQ((int)P(2, 1), (int)l->pixels[0]);
    EXPECT_EQ((int)P(4, 2), (int)l->pixels[5]);

    // Overwritten, then put back through the current target.
    gfx_fill_area(0x55, 2, 1, 4, 2);
    gfx_layer_restore(l);
    EXPECT_TRUE(same());

    gfx_layer_free(l);
    EXPECT_EQ(base, mem_test_live());
}

UTEST(primitives, layer_large_round_trip_past_16_bits)
{
    // 400 x 200: 80,000 bytes, past the original's 16-bit product.
    enum { BW = 400, BH = 200 };
    static uint8_t big[BW * BH];
    fresh();
    for (int i = 0; i < BW * BH; i++) {
        big[i] = (uint8_t)(i * 7 + 1);
    }
    g_gfx_target_bits = big;
    g_gfx_target_stride = BW;
    g_gfx_target_rows = BH;
    g_gfx_target_max_x = BW - 1;
    g_gfx_target_max_y = BH - 1;
    size_t base = mem_test_live();
    GFX_LAYER *l = gfx_layer_save(0, 0, BW - 1, BH - 1, NULL);
    ASSERT_TRUE(l != NULL);
    EXPECT_EQ((uint32_t)80000, l->size);
    memset(big, 0, sizeof big);
    gfx_layer_restore(l);
    int mismatches = 0;
    for (int i = 0; i < BW * BH; i++) {
        mismatches += big[i] != (uint8_t)(i * 7 + 1);
    }
    EXPECT_EQ(0, mismatches);
    gfx_layer_free(l);
    EXPECT_EQ(base, mem_test_live());
}

UTEST(primitives, layer_restored_into_another_target)
{
    fresh();
    fill_pattern();
    GFX_LAYER *l = gfx_layer_save(0, 0, 1, 0, NULL);
    ASSERT_TRUE(l != NULL);
    uint8_t other[TW * TH];
    memset(other, 0x33, sizeof other);
    g_gfx_target_bits = other; // a different target of the same shape
    gfx_layer_restore(l);
    EXPECT_EQ((int)P(0, 0), (int)other[0]);
    EXPECT_EQ((int)P(1, 0), (int)other[1]);
    EXPECT_EQ(0x33, (int)other[2]);
    gfx_layer_free(l);
}

UTEST(primitives, layer_passed_in_holds_fewer_rows)
{
    fresh();
    fill_pattern();
    uint8_t store[7 + 2];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store + 1;
    l.size = 7; // 7 / 3 = 2 whole rows of a 3-wide rectangle; no partial row
    GFX_LAYER *out = gfx_layer_save(2, 1, 4, 3, &l);
    EXPECT_TRUE(out == &l);
    EXPECT_EQ(3, (int)l.width);
    EXPECT_EQ(3, (int)l.height);
    EXPECT_TRUE(l.pixels == store + 1); // the caller's, untouched
    EXPECT_EQ(7u, l.size);
    EXPECT_EQ((int)P(2, 1), (int)store[1]);
    EXPECT_EQ((int)P(4, 2), (int)store[6]);
    EXPECT_EQ(0x33, (int)store[7]); // the seventh byte: no partial row
    EXPECT_EQ(0x33, (int)store[0]); // the front guard
    EXPECT_EQ(0x33, (int)store[8]); // the back guard

    // Restored: only those two rows.
    memset(bits(), PRE, TBYTES);
    take_want();
    gfx_layer_restore(&l);
    for (int y = 1; y <= 2; y++) {
        for (int x = 2; x <= 4; x++) {
            want_v(x, y, P(x, y));
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, layer_bound_edges)
{
    fresh();
    fill_pattern();
    uint8_t store[16];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store;
    l.size = sizeof store;
    gfx_layer_save(14, 8, 17, 11, &l); // 4 x 4, past the bitmap's end
    EXPECT_EQ((int)P(14, 8), (int)store[0]);
    EXPECT_EQ((int)P(15, 8), (int)store[1]);
    EXPECT_EQ((int)P(0, 9), (int)store[2]); // past the row's end: the next row
    EXPECT_EQ((int)P(1, 9), (int)store[3]);
    EXPECT_EQ((int)P(14, 9), (int)store[4]);
    EXPECT_EQ((int)P(15, 9), (int)store[5]);
    EXPECT_EQ(0, (int)store[6]); // bytes 160 and up read 0
    EXPECT_EQ(0, (int)store[7]);
    for (int i = 8; i < 16; i++) {
        EXPECT_EQ(0, (int)store[i]);
    }

    // Restored from 0x77 bytes: written inside, dropped outside.
    memset(store, 0x77, sizeof store);
    fresh();
    gfx_layer_restore(&l);
    want_v(14, 8, 0x77);
    want_v(15, 8, 0x77);
    want_v(0, 9, 0x77);
    want_v(1, 9, 0x77);
    want_v(14, 9, 0x77);
    want_v(15, 9, 0x77);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, layer_below_zero)
{
    // 4 x 2 at x1 = -2, y1 = -1: row 0 at bytes -18 to -15, row 1 at -2 to 1.
    fresh();
    fill_pattern();
    uint8_t store[8];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store;
    l.size = sizeof store;
    gfx_layer_save(-2, -1, 1, 0, &l);
    for (int i = 0; i < 6; i++) {
        EXPECT_EQ(0, (int)store[i]); // below byte 0: read 0
    }
    EXPECT_EQ((int)P(0, 0), (int)store[6]);
    EXPECT_EQ((int)P(1, 0), (int)store[7]);
    EXPECT_TRUE(same());

    // Restored from 0x77 bytes: written inside, dropped below 0.
    memset(store, 0x77, sizeof store);
    fresh();
    gfx_layer_restore(&l);
    want_v(0, 0, 0x77);
    want_v(1, 0, 0x77);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, layer_no_margins)
{
    fresh();
    fill_pattern();
    set_target(TW, TH, 11, 5, 2, 3);
    GFX_LAYER *l = gfx_layer_save(2, 1, 4, 2, NULL);
    ASSERT_TRUE(l != NULL);
    EXPECT_EQ((int)P(2, 1), (int)l->pixels[0]);
    EXPECT_EQ((int)P(4, 2), (int)l->pixels[5]);

    gfx_fill_area(0x55, 2, 1, 4, 2);
    gfx_layer_restore(l);
    EXPECT_TRUE(same());
    gfx_layer_free(l);
}

UTEST(primitives, layer_passed_in_holds_more_than_it_needs)
{
    fresh();
    fill_pattern();
    uint8_t store[12];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store;
    l.size = sizeof store; // 6 rows of a 2-wide rectangle, but it has 2
    gfx_layer_save(2, 1, 3, 2, &l);
    EXPECT_EQ((int)P(2, 1), (int)store[0]);
    EXPECT_EQ((int)P(3, 2), (int)store[3]);
    EXPECT_EQ(0x33, (int)store[4]); // the rectangle's rows only

    memset(bits(), PRE, TBYTES);
    take_want();
    gfx_layer_restore(&l);
    for (int y = 1; y <= 2; y++) {
        for (int x = 2; x <= 3; x++) {
            want_v(x, y, P(x, y));
        }
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(same());
}

UTEST(primitives, layer_passed_in_empty_rectangle_copies_nothing)
{
    fresh();
    fill_pattern();
    uint8_t store[8];
    memset(store, 0x33, sizeof store);
    GFX_LAYER l;
    memset(&l, 0, sizeof l);
    l.pixels = store;
    l.size = sizeof store;

    static const struct {
        int16_t x1, y1, x2, y2, w, h;
    } cases[] = {
        {3, 1, 2, 2, 0, 2},  // width 0
        {3, 2, 4, 1, 2, 0},  // height 0
        {4, 1, 2, 2, -1, 2}, // width negative
        {3, 3, 4, 1, 2, -1}, // height negative
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        GFX_LAYER *out = gfx_layer_save(cases[i].x1, cases[i].y1, cases[i].x2, cases[i].y2, &l);
        EXPECT_TRUE(out == &l);
        EXPECT_EQ((int)cases[i].x1, (int)l.r.x1);
        EXPECT_EQ((int)cases[i].y1, (int)l.r.y1);
        EXPECT_EQ((int)cases[i].x2, (int)l.r.x2);
        EXPECT_EQ((int)cases[i].y2, (int)l.r.y2);
        EXPECT_EQ((int)cases[i].w, (int)l.width);
        EXPECT_EQ((int)cases[i].h, (int)l.height);
        gfx_layer_restore(&l);
    }
    for (size_t i = 0; i < sizeof store; i++) {
        EXPECT_EQ(0x33, (int)store[i]);
    }
    EXPECT_TRUE(same());

    // A size of 0 holds no row: only the record is written.
    l.size = 0;
    gfx_layer_save(2, 1, 3, 2, &l);
    EXPECT_EQ(2, (int)l.width);
    gfx_layer_restore(&l);
    EXPECT_EQ(0x33, (int)store[0]);
    EXPECT_TRUE(same());
}

UTEST(primitives, layer_free_null_does_nothing)
{
    size_t base = mem_test_live();
    gfx_layer_free(NULL);
    EXPECT_EQ(base, mem_test_live());
}

// ----------------------------------------------------------------------------------- screen
// updates

UTEST(primitives, screen_update_cursor_and_present)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = make_buffer(20, 20, 0, 0);
    ASSERT_TRUE(db != NULL);
    for (int i = 0; i < 400; i++) {
        db->bits[i] = (uint8_t)(0x20 + i % 150);
    }
    drawbuf_present();
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 2;
    g_mouse_y = 3;
    mouse_cursor_draw();
    DrawTestCursor c;
    draw_test_cursor(&c);
    ASSERT_EQ(1, (int)c.save_valid);
    ASSERT_NE(db->bits[3 * 20 + 2],
              (uint8_t)(0x20 + (3 * 20 + 2) % 150)); // the arrow's first pixel

    uint32_t waits_before = waits;
    screen_update_begin();
    draw_test_cursor(&c);
    EXPECT_EQ(0, (int)c.save_valid);                                         // erased
    EXPECT_EQ((int)(uint8_t)(0x20 + (3 * 20 + 2) % 150), (int)db->bits[62]); // and put back
    EXPECT_EQ(waits_before, waits);                                          // no wait here

    screen_update_end();
    draw_test_cursor(&c);
    EXPECT_EQ(1, (int)c.save_valid);          // drawn again
    EXPECT_EQ(0, (int)db->bits[62]);          // the arrow's outline
    EXPECT_EQ(waits_before + 1, waits);       // one retrace wait, one present
    EXPECT_EQ(0, (int)g_screen[3 * 320 + 2]); // the present reached g_screen
    g_mouse_present = 0;
    drawbuf_free(db);
}

UTEST(primitives, screen_update_begin_restores_the_erase_stack)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = make_buffer(20, 10, 100, 5);
    ASSERT_TRUE(db != NULL);
    for (int i = 0; i < 200; i++) {
        db->bits[i] = (uint8_t)(0x30 + i);
    }
    RECT r = {1, 1, 2, 2};
    drawbuf_erase_save(&r);
    ASSERT_EQ(1, (int)db->n_erase);
    db->bits[20 + 1] = 0xEE; // painted over
    screen_update_begin();
    EXPECT_EQ(0, (int)db->n_erase);
    EXPECT_EQ(0x30 + 21, (int)db->bits[20 + 1]);
    drawbuf_free(db);

    // Without an erase buffer: nothing happens to the bitmap.
    db = make_buffer(20, 10, 0, 0);
    ASSERT_TRUE(db != NULL);
    db->bits[5] = 0xEE;
    screen_update_begin();
    EXPECT_EQ(0xEE, (int)db->bits[5]);
    drawbuf_free(db);
}

// The cursor comes off before the erase stack goes back: otherwise the cursor's save-under (the
// sprite under it) would land on the restored background.
UTEST(primitives, screen_update_begin_erases_the_cursor_first)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = make_buffer(20, 20, 100, 5);
    ASSERT_TRUE(db != NULL);
    for (int i = 0; i < 400; i++) {
        db->bits[i] = (uint8_t)(0x20 + i % 150);
    }
    RECT r = {2, 3, 4, 5}; // saves the background under the cursor's first pixel
    drawbuf_erase_save(&r);
    ASSERT_EQ(1, (int)db->n_erase);
    db->bits[3 * 20 + 2] = 0xEE; // a sprite painted over it
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 2;
    g_mouse_y = 3;
    mouse_cursor_draw();
    DrawTestCursor c;
    draw_test_cursor(&c);
    ASSERT_EQ(1, (int)c.save_valid);

    screen_update_begin();
    EXPECT_EQ((int)(uint8_t)(0x20 + (3 * 20 + 2) % 150), (int)db->bits[62]);
    g_mouse_present = 0;
    drawbuf_free(db);
}

UTEST(primitives, screen_update_no_current_buffer_no_fault)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = make_buffer(10, 10, 0, 0);
    ASSERT_TRUE(db != NULL);
    drawbuf_free(db);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    uint32_t waits_before = waits;
    screen_update_begin();
    screen_update_end();
    EXPECT_EQ(waits_before + 1, waits);
}

// ---------------------------------------------------------------------------- the exits build

#ifdef PRIMITIVES_EXITS

// Each case ends the process through error_exit: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
static void exit_case_setup(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    draw_reset();
    mem_test_fail_alloc(0);
}

UTEST(primitives_exit, layer_no_record)
{
    (void)utest_result;
    exit_case_setup();
    mem_test_fail_alloc(1);
    gfx_layer_save(0, 0, 1, 1, NULL);
    exit(99);
}

UTEST(primitives_exit, layer_no_buffer)
{
    (void)utest_result;
    exit_case_setup();
    mem_test_fail_alloc(2);
    gfx_layer_save(0, 0, 1, 1, NULL);
    exit(99);
}

UTEST(primitives_exit, layer_empty)
{
    (void)utest_result;
    exit_case_setup();
    gfx_layer_save(4, 0, 3, 1, NULL); // x2 = x1 - 1: nothing to hold
    exit(99);
}

UTEST(primitives_exit, layer_empty_height)
{
    (void)utest_result;
    exit_case_setup();
    gfx_layer_save(0, 4, 1, 3, NULL); // y2 = y1 - 1: nothing to hold
    exit(99);
}

UTEST(primitives_exit, layer_both_negative)
{
    (void)utest_result;
    exit_case_setup();
    gfx_layer_save(4, 4, 2, 2, NULL); // w = h = -1: a positive product of negatives holds nothing
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_draw_primitives_exits: run with SDL_VIDEO_DRIVER=dummy, so that no "
                        "real message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
