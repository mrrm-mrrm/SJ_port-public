// [DR-1.0.1 #316] deck.lines (TA-1.0.1.10 §4.1, §4.8, §4.11, §8, AD-4; GD-1.0.1 RL-1; coding plan
// CP_316 §4, C-3, D-7): game/deck's OVL16, the line stepper line_step_init, line_step and
// line_step_unbounded (SJ_decomp src/otc/OVL16.c; docs/game/otc-spells.md "The line stepper"), a
// plain unit test of the three on LINE_STEPs of its own (LN-1-LN-6). The expected values come from
// the test's own model of the stepper (lines_model.py's rules: Bresenham's error 2 minor - major, a
// diagonal step at an error of 0 or more, equal distances x-major, x1 = x2 vertical; the end test
// on the major coordinate only) and the plan's 16-bit arithmetic; nothing expected is computed by
// src/game/deck.
#include "game/deck/deck.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

// ------------------------------------------------------------------------------ the model

typedef struct LModel {
    int x, y, x2, y2, sx, sy, minor, major, err;
    bool xmaj, straight;
} LModel;

static void lm_init(LModel *m, int x1, int y1, int x2, int y2)
{
    int dx = abs(x2 - x1);
    int dy = abs(y2 - y1);
    m->x = x1;
    m->y = y1;
    m->x2 = x2;
    m->y2 = y2;
    m->sx = x2 > x1 ? 1 : -1;
    m->sy = y2 > y1 ? 1 : -1;
    m->xmaj = dx != 0 && dx >= dy;
    m->straight = dx == 0 || dy == 0;
    m->major = m->xmaj ? dx : dy;
    m->minor = m->xmaj ? dy : dx;
    m->err = 2 * m->minor - m->major;
}

// One step past any end.
static void lm_step(LModel *m)
{
    if (!m->straight) {
        if (m->err < 0) {
            m->err += 2 * m->minor;
        } else {
            if (m->xmaj) {
                m->y += m->sy;
            } else {
                m->x += m->sx;
            }
            m->err += 2 * (m->minor - m->major);
        }
    }
    if (m->xmaj) {
        m->x += m->sx;
    } else {
        m->y += m->sy;
    }
}

static bool lm_end(const LModel *m)
{
    if (m->straight) {
        return m->xmaj ? m->x == m->x2 : m->y == m->y2;
    }
    if (m->xmaj) {
        return m->sx > 0 ? m->x >= m->x2 : m->x <= m->x2;
    }
    return m->sy > 0 ? m->y >= m->y2 : m->y <= m->y2;
}

// line_step at speed: 1 when the end test fails before a step.
static int lm_call(LModel *m, int speed)
{
    for (int i = 0; i < speed; i++) {
        if (lm_end(m)) {
            return 1;
        }
        lm_step(m);
    }
    return 0;
}

// A zeroed LINE_STEP from (x1, y1) to (x2, y2) at speed, initialised.
static LINE_STEP line_of(int x1, int y1, int x2, int y2, int speed)
{
    LINE_STEP l;
    memset(&l, 0, sizeof l);
    l.x1 = (int16_t)x1;
    l.y1 = (int16_t)y1;
    l.x2 = (int16_t)x2;
    l.y2 = (int16_t)y2;
    l.speed = (int16_t)speed;
    line_step_init(&l);
    return l;
}

// ------------------------------------------------------------------------------ LN-1, LN-2

// LN-1: the straight lines at speed 3: (5, 5)-(5, 9), (5, 9)-(5, 5), (5, 5)-(5, 5) vertical,
// (2, 7)-(9, 7), (9, 7)-(2, 7) horizontal; err_diag 1, -1, -1, 1, -1; dir (0, 8), (0, -8),
// (0, -8), (8, 0), (-8, 0); the point at the start; speed 3 kept.
UTEST(lines, LN_1_straight)
{
    static const int ends[5][4] = {
        {5, 5, 5, 9}, {5, 9, 5, 5}, {5, 5, 5, 5}, {2, 7, 9, 7}, {9, 7, 2, 7}};
    static const int want[5][5] = {
        {1, 1, 0, 0, 8}, {1, -1, 0, 0, -8}, {1, -1, 0, 0, -8}, {0, 1, 1, 8, 0}, {0, -1, 1, -8, 0}};
    for (int k = 0; k < 5; k++) {
        LINE_STEP l = line_of(ends[k][0], ends[k][1], ends[k][2], ends[k][3], 3);
        EXPECT_EQ(N(want[k][0]), N(l.vertical));
        EXPECT_EQ(N(want[k][2]), N(l.horizontal));
        EXPECT_EQ(N(want[k][1]), N(l.err_diag));
        EXPECT_EQ(N(want[k][3]), N(l.dir_x));
        EXPECT_EQ(N(want[k][4]), N(l.dir_y));
        EXPECT_EQ(N(ends[k][0]), N(l.x));
        EXPECT_EQ(N(ends[k][1]), N(l.y));
        EXPECT_EQ(N(3), N(l.speed));
    }
}

// The eight octant ends from (100, 100) (LN-2) and their octants and directions.
static const int oct_end[8][2] = {{172, 124}, {124, 172}, {76, 172}, {28, 124},
                                  {28, 76},   {76, 28},   {124, 28}, {172, 76}};
static const int oct_dir[8][2] = {{8, 2},   {2, 8},   {-2, 8}, {-8, 2},
                                  {-8, -2}, {-2, -8}, {2, -8}, {8, -2}};

// LN-2: from (100, 100) to the eight ends: octants 0-7 in turn, dir (8, 2) ... (8, -2) (-2, not
// -3: 24 x 8 / 72 truncated), err -24, err_diag -96, err_straight 48. The four diagonals (48, 48)
// away: x-major, octants 0, 3, 4, 7, dir (+-8, +-8), err 48, err_diag 0. Beside each diagonal, dy =
// dx - 1 and dx: the x-major octant; dy = dx + 1: the y-major one.
UTEST(lines, LN_2_octants)
{
    for (int k = 0; k < 8; k++) {
        LINE_STEP l = line_of(100, 100, oct_end[k][0], oct_end[k][1], 1);
        EXPECT_EQ(N(k), N(l.octant));
        EXPECT_EQ(N(oct_dir[k][0]), N(l.dir_x));
        EXPECT_EQ(N(oct_dir[k][1]), N(l.dir_y));
        EXPECT_EQ(N(-24), N(l.err));
        EXPECT_EQ(N(-96), N(l.err_diag));
        EXPECT_EQ(N(48), N(l.err_straight));
        EXPECT_EQ(N(0), N(l.vertical));
        EXPECT_EQ(N(0), N(l.horizontal));
    }
    // (sx, sy), the x-major octant, the y-major one.
    static const int quad[4][4] = {{1, 1, 0, 1}, {-1, 1, 3, 2}, {-1, -1, 4, 5}, {1, -1, 7, 6}};
    for (int q = 0; q < 4; q++) {
        int sx = quad[q][0];
        int sy = quad[q][1];
        LINE_STEP l = line_of(100, 100, 100 + 48 * sx, 100 + 48 * sy, 1);
        EXPECT_EQ(N(quad[q][2]), N(l.octant));
        EXPECT_EQ(N(8 * sx), N(l.dir_x));
        EXPECT_EQ(N(8 * sy), N(l.dir_y));
        EXPECT_EQ(N(48), N(l.err));
        EXPECT_EQ(N(0), N(l.err_diag));
        for (int d = -1; d <= 1; d++) {
            LINE_STEP b = line_of(100, 100, 100 + 48 * sx, 100 + (48 + d) * sy, 1);
            EXPECT_EQ(N(d <= 0 ? quad[q][2] : quad[q][3]), N(b.octant));
        }
    }
}

// ------------------------------------------------------------------------------ LN-3, LN-4

// line_step on l at its speed against the model m to the end: each call's result and point; then
// the call after the end returns 1 with the point unmoved, and a further one 1 again.
static bool steps_match(LINE_STEP *l, LModel *m, int speed)
{
    for (int i = 0; i < 4096; i++) {
        int want = lm_call(m, speed);
        int16_t got = line_step(l);
        if (got != want || l->x != m->x || l->y != m->y) {
            fprintf(stderr, "call %d: %d at (%d, %d), want %d at (%d, %d)\n", i, got, l->x, l->y,
                    want, m->x, m->y);
            return false;
        }
        if (want == 1) {
            int16_t x = l->x;
            int16_t y = l->y;
            return line_step(l) == 1 && l->x == x && l->y == y;
        }
    }
    return false;
}

// LN-3: line_step at speed 1 over each LN-2 line, the diagonals and their neighbours, and
// (100, 100)-(148, 124) (err 0 at the first step: the minor step taken): each point the model's,
// 0 on the call landing on the end, 1 on the next with the point unmoved, 1 again on a further
// call.
UTEST(lines, LN_3_points)
{
    int ends[8 + 12 + 1][2];
    int n = 0;
    for (int k = 0; k < 8; k++) {
        ends[n][0] = oct_end[k][0];
        ends[n][1] = oct_end[k][1];
        n++;
    }
    static const int quad[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
    for (int q = 0; q < 4; q++) {
        for (int d = -1; d <= 1; d++) {
            ends[n][0] = 100 + 48 * quad[q][0];
            ends[n][1] = 100 + (48 + d) * quad[q][1];
            n++;
        }
    }
    ends[n][0] = 148;
    ends[n][1] = 124;
    n++;
    for (int k = 0; k < n; k++) {
        LINE_STEP l = line_of(100, 100, ends[k][0], ends[k][1], 1);
        LModel m;
        lm_init(&m, 100, 100, ends[k][0], ends[k][1]);
        EXPECT_TRUE(steps_match(&l, &m, 1));
    }
    LINE_STEP l = line_of(100, 100, 148, 124, 1);
    EXPECT_EQ(N(0), N(l.err));
    EXPECT_EQ(N(0), N(line_step(&l)));
    EXPECT_EQ(N(101), N(l.x));
    EXPECT_EQ(N(101), N(l.y));
}

// LN-4: speed 8 on (0, 0)-(m, 0), m = 15, 16, 17: the calls give (0, 8), (1, 15) / (0, 8),
// (0, 16), (1, 16) / (0, 8), (0, 16), (1, 17) (the end found mid-call stops it); on (0, 0)-(m, 5),
// octant 0, the same x with y 3, 5 / 3, 5, 5 / 2, 5, 5 (the model's). Speed 0 and -1: 0, nothing
// moved.
UTEST(lines, LN_4_speed)
{
    static const int want[3][3][2] = {
        {{0, 8}, {1, 15}, {-1, 0}}, {{0, 8}, {0, 16}, {1, 16}}, {{0, 8}, {0, 16}, {1, 17}}};
    static const int want_y[3][3] = {{3, 5, -1}, {3, 5, 5}, {2, 5, 5}};
    for (int k = 0; k < 3; k++) {
        int m = 15 + k;
        LINE_STEP h = line_of(0, 0, m, 0, 8);
        LINE_STEP o = line_of(0, 0, m, 5, 8);
        LModel mo;
        lm_init(&mo, 0, 0, m, 5);
        EXPECT_EQ(N(0), N(o.octant));
        for (int c = 0; c < 3 && want[k][c][0] >= 0; c++) {
            EXPECT_EQ(N(want[k][c][0]), N(line_step(&h)));
            EXPECT_EQ(N(want[k][c][1]), N(h.x));
            EXPECT_EQ(N(0), N(h.y));
            EXPECT_EQ(N(want[k][c][0]), N(line_step(&o)));
            EXPECT_EQ(N(want[k][c][0]), N(lm_call(&mo, 8)));
            EXPECT_EQ(N(want[k][c][1]), N(o.x));
            EXPECT_EQ(N(want_y[k][c]), N(o.y));
            EXPECT_EQ(N(mo.y), N(o.y));
        }
    }
    for (int s = 0; s >= -1; s--) {
        LINE_STEP l = line_of(0, 0, 15, 5, s);
        LINE_STEP v = line_of(3, 0, 3, 9, s);
        EXPECT_EQ(N(0), N(line_step(&l)));
        EXPECT_EQ(N(0), N(line_step(&v)));
        EXPECT_EQ(N(0), N(l.x));
        EXPECT_EQ(N(0), N(l.y));
        EXPECT_EQ(N(0), N(v.y));
    }
}

// ------------------------------------------------------------------------------ LN-5, LN-6

// LN-5: line_step_unbounded (the miss's extension): from the end of (96, 96)-(168, 120) on the
// same error term, 24 calls at speed 1 give the model's 24 points past the end, and one call at
// speed 24 the last of them; x2, y2 unchanged. A vertical and a horizontal line at speed 3: three
// err_diag steps, past the end too. Speed 0: nothing.
UTEST(lines, LN_5_unbounded)
{
    LINE_STEP l = line_of(96, 96, 168, 120, 1);
    LModel m;
    lm_init(&m, 96, 96, 168, 120);
    while (lm_call(&m, 1) == 0) {
        (void)line_step(&l);
    }
    (void)line_step(&l);
    LINE_STEP once = l;
    once.speed = 24;
    for (int i = 0; i < 24; i++) {
        line_step_unbounded(&l);
        lm_step(&m);
        EXPECT_EQ(N(m.x), N(l.x));
        EXPECT_EQ(N(m.y), N(l.y));
    }
    line_step_unbounded(&once);
    EXPECT_EQ(N(m.x), N(once.x));
    EXPECT_EQ(N(m.y), N(once.y));
    EXPECT_EQ(N(168), N(l.x2));
    EXPECT_EQ(N(120), N(l.y2));
    LINE_STEP v = line_of(5, 5, 5, 6, 3);
    LINE_STEP h = line_of(9, 7, 2, 7, 3);
    line_step_unbounded(&v);
    line_step_unbounded(&h);
    EXPECT_EQ(N(8), N(v.y));
    EXPECT_EQ(N(5), N(v.x));
    EXPECT_EQ(N(6), N(h.x));
    LINE_STEP z = line_of(0, 0, 15, 5, 0);
    line_step_unbounded(&z);
    EXPECT_EQ(N(0), N(z.x));
    EXPECT_EQ(N(0), N(z.y));
}

// LN-6: 16 bits: (0, 0)-(1272, 0) and (0, 0)-(1272, 840) (DNG5's width x 24) at speed 8: the
// model's points to the end, no wrap; (0, 840)'s err 408, err_diag -864, err_straight 1680, dir (8,
// 5). (0, 0)-(20000, 15000): err 10000, err_diag -10000, err_straight 30000, dir (8, 0): the 16-bit
// product (int16)(15000 x 8) = -11072, then / 20000 = 0.
UTEST(lines, LN_6_16_bits)
{
    static const int ends[2][2] = {{1272, 0}, {1272, 840}};
    for (int k = 0; k < 2; k++) {
        LINE_STEP l = line_of(0, 0, ends[k][0], ends[k][1], 8);
        LModel m;
        lm_init(&m, 0, 0, ends[k][0], ends[k][1]);
        EXPECT_TRUE(steps_match(&l, &m, 8));
        EXPECT_EQ(N(1272), N(l.x));
        EXPECT_EQ(N(ends[k][1]), N(l.y));
    }
    LINE_STEP d = line_of(0, 0, 1272, 840, 8);
    EXPECT_EQ(N(408), N(d.err));
    EXPECT_EQ(N(-864), N(d.err_diag));
    EXPECT_EQ(N(1680), N(d.err_straight));
    EXPECT_EQ(N(8), N(d.dir_x));
    EXPECT_EQ(N(5), N(d.dir_y));
    LINE_STEP w = line_of(0, 0, 20000, 15000, 1);
    EXPECT_EQ(N(10000), N(w.err));
    EXPECT_EQ(N(-10000), N(w.err_diag));
    EXPECT_EQ(N(30000), N(w.err_straight));
    EXPECT_EQ(N(8), N(w.dir_x));
    EXPECT_EQ(N(0), N(w.dir_y));
}

UTEST_MAIN();

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
