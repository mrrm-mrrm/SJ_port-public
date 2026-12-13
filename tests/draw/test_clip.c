// [DR-1.0.1 #68] draw.clip (TA-1.0.1.3 §4.2, §4.1's Traces, §8; coding plan CP_68 §4): swap_int,
// the two outcodes and both clippers of SJ_decomp src/common/clip_otc_sf3.c, each outcome with
// hand-worked ends, the private copy of clip_line_rect's rectangle (draw_test_clip_rect), and the
// trace counts (functions.tsv, whole). Every line is run through both clippers: clip_line against
// the target's limits 0..99, 0..79, and clip_line_rect against the same box moved by (10, 20).
// The arithmetic is translation-invariant, so the shifted ends are the same worked values.
// Deterministic, virtual time, host headless.
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The target's limits the target-based clipper reads, and the box the rect clipper gets.
enum { MAX_X = 99, MAX_Y = 79, SHIFT_X = 10, SHIFT_Y = 20 };

static void limits(void)
{
    draw_reset();
    g_gfx_target_max_x = MAX_X;
    g_gfx_target_max_y = MAX_Y;
}

typedef struct Case {
    int16_t x1, y1, x2, y2;
    int16_t visible;
    int16_t wx1, wy1, wx2, wy2;
} Case;

// The case through clip_line, then through clip_line_rect shifted by (10, 20): the same result.
static bool check_both(const Case *c)
{
    limits();
    int16_t x1 = c->x1;
    int16_t y1 = c->y1;
    int16_t x2 = c->x2;
    int16_t y2 = c->y2;
    int16_t r = clip_line(&x1, &y1, &x2, &y2);
    bool ok = r == c->visible && x1 == c->wx1 && y1 == c->wy1 && x2 == c->wx2 && y2 == c->wy2;
    if (!ok) {
        fprintf(stderr, "clip_line (%d,%d)-(%d,%d): %d (%d,%d)-(%d,%d)\n", c->x1, c->y1, c->x2,
                c->y2, r, x1, y1, x2, y2);
    }

    RECT box = {SHIFT_X, SHIFT_Y, SHIFT_X + MAX_X, SHIFT_Y + MAX_Y};
    x1 = (int16_t)(c->x1 + SHIFT_X);
    y1 = (int16_t)(c->y1 + SHIFT_Y);
    x2 = (int16_t)(c->x2 + SHIFT_X);
    y2 = (int16_t)(c->y2 + SHIFT_Y);
    r = clip_line_rect(&x1, &y1, &x2, &y2, &box);
    bool ok_rect = r == c->visible && x1 == c->wx1 + SHIFT_X && y1 == c->wy1 + SHIFT_Y &&
                   x2 == c->wx2 + SHIFT_X && y2 == c->wy2 + SHIFT_Y;
    if (!ok_rect) {
        fprintf(stderr, "clip_line_rect (%d,%d)-(%d,%d): %d (%d,%d)-(%d,%d)\n", c->x1, c->y1, c->x2,
                c->y2, r, x1, y1, x2, y2);
    }
    return ok && ok_rect;
}

UTEST(clip, swap_int_exchanges)
{
    int16_t a = 3;
    int16_t b = -7;
    swap_int(&a, &b);
    EXPECT_EQ(-7, (int)a);
    EXPECT_EQ(3, (int)b);
}

UTEST(clip, outcode_bits_against_the_target)
{
    limits();
    uint16_t code = 0xFFFF; // the word is written whole
    clip_outcode(&code, 5, 5);
    EXPECT_EQ(0, (int)code);
    clip_outcode(&code, -1, 5);
    EXPECT_EQ(1, (int)code);
    clip_outcode(&code, 5, -1);
    EXPECT_EQ(2, (int)code);
    clip_outcode(&code, MAX_X + 1, 5);
    EXPECT_EQ(4, (int)code);
    clip_outcode(&code, 5, MAX_Y + 1);
    EXPECT_EQ(8, (int)code);
    clip_outcode(&code, -1, MAX_Y + 1);
    EXPECT_EQ(9, (int)code);
    clip_outcode(&code, MAX_X, MAX_Y); // the limits are inclusive
    EXPECT_EQ(0, (int)code);
    clip_outcode(&code, 0, 0); // and so are the 0 edges
    EXPECT_EQ(0, (int)code);
    clip_outcode(&code, MAX_X + 1, -1); // right and above
    EXPECT_EQ(6, (int)code);
}

// clip_outcode reads the target's limits, clip_outcode_rect only the copy: a point inside one and
// outside the other, each way.
UTEST(clip, outcodes_do_not_mix_limits_and_copy)
{
    limits();
    int16_t x1 = 115;
    int16_t y1 = 95;
    int16_t x2 = 116;
    int16_t y2 = 96;
    RECT box = {110, 90, 130, 100};
    ASSERT_EQ(1, (int)clip_line_rect(&x1, &y1, &x2, &y2, &box));

    uint16_t code = 0xFFFF;
    clip_outcode_rect(&code, 120, 95); // inside the copy, past the target's limits
    EXPECT_EQ(0, (int)code);
    clip_outcode(&code, 120, 95);
    EXPECT_EQ(12, (int)code);

    clip_outcode_rect(&code, 50, 60); // inside the target's limits, off the copy
    EXPECT_EQ(3, (int)code);
    clip_outcode(&code, 50, 60);
    EXPECT_EQ(0, (int)code);
}

UTEST(clip, outcode_rect_uses_the_copy)
{
    limits();
    RECT box = {10, 20, 30, 40};
    int16_t x1 = 12;
    int16_t y1 = 22;
    int16_t x2 = 14;
    int16_t y2 = 24;
    ASSERT_EQ(1, (int)clip_line_rect(&x1, &y1, &x2, &y2, &box)); // the copy taken
    RECT copy;
    draw_test_clip_rect(&copy);
    EXPECT_EQ(10, (int)copy.x1);
    EXPECT_EQ(20, (int)copy.y1);
    EXPECT_EQ(30, (int)copy.x2);
    EXPECT_EQ(40, (int)copy.y2);

    uint16_t code = 0xFFFF;
    clip_outcode_rect(&code, 15, 25);
    EXPECT_EQ(0, (int)code);
    clip_outcode_rect(&code, 9, 25);
    EXPECT_EQ(1, (int)code);
    clip_outcode_rect(&code, 15, 19);
    EXPECT_EQ(2, (int)code);
    clip_outcode_rect(&code, 31, 25);
    EXPECT_EQ(4, (int)code);
    clip_outcode_rect(&code, 15, 41);
    EXPECT_EQ(8, (int)code);
    clip_outcode_rect(&code, 9, 41); // two bits
    EXPECT_EQ(9, (int)code);
    clip_outcode_rect(&code, 31, 19);
    EXPECT_EQ(6, (int)code);
    clip_outcode_rect(&code, 10, 20); // the rectangle is inclusive
    EXPECT_EQ(0, (int)code);
    clip_outcode_rect(&code, 30, 40);
    EXPECT_EQ(0, (int)code);

    // The copy is not the target's limits, and draw_reset zeroes it.
    clip_outcode(&code, 15, 25);
    EXPECT_EQ(0, (int)code);
    draw_reset();
    draw_test_clip_rect(&copy);
    EXPECT_EQ(0, (int)copy.x1);
    EXPECT_EQ(0, (int)copy.y1);
    EXPECT_EQ(0, (int)copy.x2);
    EXPECT_EQ(0, (int)copy.y2);
}

UTEST(clip, inside_returns_one_unchanged)
{
    Case c = {1, 1, 50, 50, 1, 1, 1, 50, 50};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, trivially_outside_returns_zero_unchanged)
{
    Case c1 = {-5, -5, -1, -1, 0, -5, -5, -1, -1}; // both left and top of the box
    EXPECT_TRUE(check_both(&c1));
    Case c2 = {120, 10, 130, 10, 0, 120, 10, 130, 10}; // both right
    EXPECT_TRUE(check_both(&c2));
}

UTEST(clip, trivially_outside_each_single_side)
{
    Case left = {-5, 5, -1, 50, 0, -5, 5, -1, 50};
    EXPECT_TRUE(check_both(&left));
    Case top = {5, -5, 50, -1, 0, 5, -5, 50, -1};
    EXPECT_TRUE(check_both(&top));
    Case bottom = {5, 80, 50, 90, 0, 5, 80, 50, 90};
    EXPECT_TRUE(check_both(&bottom));
}

UTEST(clip, left_move)
{
    // y = 0 + ((0 + 10) * 20) / 20 = 10.
    Case c = {-10, 0, 10, 20, 1, 0, 10, 10, 20};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, truncation_toward_zero_on_a_negative_quotient)
{
    // Left: (3 * -10) / 11 = -30 / 11 = -2 (C's truncation, LDIV@'s), y = 10 - 2 = 8. A floor
    // division would give -3 and y = 7.
    Case c = {-3, 10, 8, 0, 1, 0, 8, 8, 0};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, left_move_rounds_a_positive_quotient_down)
{
    // y = 1 + (3 * 9) / 11 = 1 + 2 = 3.
    Case c = {-3, 1, 8, 10, 1, 0, 3, 8, 10};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, top_move_truncates_a_negative_quotient)
{
    // x = 5 + (10 * -5) / 15 = 5 - 3 = 2; a floor division would give x = 1.
    Case c = {5, -10, 0, 5, 1, 2, 0, 0, 5};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, top_move)
{
    // x = 5 + ((0 + 10) * 10) / 20 = 10.
    Case c = {5, -10, 15, 10, 1, 10, 0, 15, 10};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, right_move)
{
    // Right edge 99: y = 0 + (-11 * 20) / -20 = 11.
    Case c = {110, 0, 90, 20, 1, 99, 11, 90, 20};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, bottom_move)
{
    // Bottom edge 79: x = 0 + (-11 * 20) / -20 = 11.
    Case c = {0, 90, 20, 70, 1, 11, 79, 20, 70};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, right_move_uneven_slope)
{
    // y = 3 + (-11 * 17) / -20 = 3 + 9 = 12; across and along swapped would give 3 + 12.
    Case c = {110, 3, 90, 20, 1, 99, 12, 90, 20};
    EXPECT_TRUE(check_both(&c));
    // y = 20 + (-11 * -17) / -20 = 20 - 9 = 11: truncated toward 0 (a floor division gives 10).
    Case d = {110, 20, 90, 3, 1, 99, 11, 90, 3};
    EXPECT_TRUE(check_both(&d));
}

UTEST(clip, bottom_move_uneven_slope)
{
    // x = 3 + (-11 * 17) / -20 = 3 + 9 = 12.
    Case c = {3, 90, 20, 70, 1, 12, 79, 20, 70};
    EXPECT_TRUE(check_both(&c));
    // x = 20 + (-11 * -17) / -20 = 20 - 9 = 11: truncated toward 0.
    Case d = {20, 90, 3, 70, 1, 11, 79, 3, 70};
    EXPECT_TRUE(check_both(&d));
}

UTEST(clip, both_ends_outside_on_opposite_sides)
{
    // Left first; then the first point is inside, so the ends swap and the right side is moved.
    Case c = {-10, 10, 110, 10, 1, 99, 10, 0, 10};
    EXPECT_TRUE(check_both(&c));
    // Worked with clip_otc_sf3.c's order: left, then the swap, right.
    Case d = {-10, -5, 110, 75, 1, 99, 68, 0, 1};
    EXPECT_TRUE(check_both(&d));
    // Top, then the swap, bottom.
    Case e = {5, -10, 70, 90, 1, 63, 79, 11, 0};
    EXPECT_TRUE(check_both(&e));
}

// One point with two outcode bits: the original tests left, top, right, bottom in that order, and
// each of these lines ends differently the other way (literals from clip_otc_sf3.c).
UTEST(clip, move_order_of_a_corner_point)
{
    Case top_before_right = {110, -16, 73, 50, 1, 99, 5, 73, 50};
    EXPECT_TRUE(check_both(&top_before_right));
    Case right_before_bottom = {119, 138, 75, -9, 1, 77, 0, 99, 72};
    EXPECT_TRUE(check_both(&right_before_bottom));
    Case left_before_bottom = {-37, 81, 45, -16, 1, 32, 0, 0, 38};
    EXPECT_TRUE(check_both(&left_before_bottom));
    Case left_before_top = {-54, -58, 55, 72, 1, 0, 6, 55, 72};
    EXPECT_TRUE(check_both(&left_before_top));
}

UTEST(clip, differences_wrap_at_sixteen_bits)
{
    // dx = 40,000 wraps to -25,536: the left move lands on y = -78, the top move then on x = 8,764,
    // and the line ends outside, where the true difference would have clipped it to a visible line.
    Case c = {-20000, 0, 20000, 100, 0, 8764, 0, 20000, 100};
    EXPECT_TRUE(check_both(&c));
    // dy = 40,000, likewise through the top move.
    Case d = {0, -20000, 10, 20000, 0, 0, 8235, 10, 20000};
    EXPECT_TRUE(check_both(&d));
}

UTEST(clip, clip_line_reads_the_targets_limits)
{
    limits();
    g_gfx_target_max_x = 9;
    g_gfx_target_max_y = 5;
    int16_t x1 = -5;
    int16_t y1 = 2;
    int16_t x2 = 20;
    int16_t y2 = 2;
    EXPECT_EQ(1, (int)clip_line(&x1, &y1, &x2, &y2));
    EXPECT_EQ(9, (int)x1); // swapped: left, then the right end
    EXPECT_EQ(2, (int)y1);
    EXPECT_EQ(0, (int)x2);
    EXPECT_EQ(2, (int)y2);

    x1 = 2;
    y1 = -3;
    x2 = 2;
    y2 = 20;
    EXPECT_EQ(1, (int)clip_line(&x1, &y1, &x2, &y2));
    EXPECT_EQ(2, (int)x1); // swapped: top, then the bottom end
    EXPECT_EQ(5, (int)y1);
    EXPECT_EQ(2, (int)x2);
    EXPECT_EQ(0, (int)y2);
}

UTEST(clip, first_point_inside_comes_back_swapped)
{
    // c1 = 0, c2 = left: swapped, then y = 30 + (10 * -20) / 20 = 20 at the left edge.
    Case c = {10, 10, -10, 30, 1, 0, 20, 10, 10};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, corner_needs_two_moves)
{
    // Left: y = -10 + (10 * 20) / 30 = -10 + 6 = -4; then top: x = 0 + (4 * 20) / 14 = 5.
    Case c = {-10, -10, 20, 10, 1, 5, 0, 20, 10};
    EXPECT_TRUE(check_both(&c));
}

UTEST(clip, outside_after_moving_writes_the_moved_points_back)
{
    // Left: y = 1 + (10 * -11) / 11 = -9 at x = 0; both ends now above the box.
    Case c = {-10, 1, 1, -10, 0, 0, -9, 1, -10};
    EXPECT_TRUE(check_both(&c));
}

#ifdef SJPORT_TRACE

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// The whole of functions.tsv for one crafted clip_line (a swap, one move), one crafted
// clip_line_rect (the same), the screen-update pair and some platform calls: the seven game-layer
// names at their exact counts, no gfx_* row (TA-1.0.1.3 §4.1's Traces).
UTEST(clip, trace)
{
    ASSERT_TRUE(host_init(true));
    host_use_virtual_time(&clock_1993, NULL, NULL);
    draw_reset();
    g_gfx_target_max_x = MAX_X;
    g_gfx_target_max_y = MAX_Y;
    char dir[600];
    snprintf(dir, sizeof dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(dir));

    trace_enable(dir);
    trace_begin_run("SJ");
    int16_t x1 = 10;
    int16_t y1 = 10;
    int16_t x2 = -10;
    int16_t y2 = 30;
    ASSERT_EQ(1, (int)clip_line(&x1, &y1, &x2, &y2));
    RECT box = {SHIFT_X, SHIFT_Y, SHIFT_X + MAX_X, SHIFT_Y + MAX_Y};
    x1 = 20;
    y1 = 30;
    x2 = 0;
    y2 = 50;
    ASSERT_EQ(1, (int)clip_line_rect(&x1, &y1, &x2, &y2, &box));
    gfx_set_color(1);
    gfx_hline(0, 1, 0);
    gfx_fill_area(1, 0, 0, 1, 0);
    screen_update_begin();
    screen_update_end();
    ASSERT_TRUE(trace_finish());

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tclip_line\t1\t1\n"
                                   "0\tSJ\tclip_outcode\t3\t2\n"
                                   "0\tSJ\tswap_int\t6\t3\n"
                                   "0\tSJ\tclip_line_rect\t1\t4\n"
                                   "0\tSJ\tclip_outcode_rect\t3\t5\n"
                                   "0\tSJ\tscreen_update_begin\t1\t6\n"
                                   "0\tSJ\tscreen_update_end\t1\t7\n";
    char path[700];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    bool same = size == sizeof expected - 1 && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    EXPECT_TRUE(same);
}

#endif

UTEST_MAIN();

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
