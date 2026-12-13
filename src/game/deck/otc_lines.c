// [DR-1.0.1 #316] game/deck's OVL16 (TA-1.0.1.10 §4.1, §4.8, §4.11, AD-4; GD-1.0.1 RL-1; coding
// plan CP_316 C-3, D-1, D-7): the line stepper, line_step_init, line_step and line_step_unbounded
// (SJ_decomp src/otc/OVL16.c; docs/game/otc-spells.md "The line stepper"), as the original in its
// offset order. Every sum, product and quotient is the original's 16-bit one: a product's low word
// sign-extended before the division (shl/imul, cwd, idiv). Rule functions on their parameter only:
// no global is read (TA-1.0.1.10 §4.11).
#include "game/deck/deck.h"

#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stdint.h>

// The original's constants (CP_316 C-3, D-1): the major direction's pixels, the octants.
enum { DIR_MAJOR = 8, OCTANTS = 8 };

// One octant's steps (CP_316 D-7, lines_model.py's table): the end test's axis (y when on_y) and
// sense (going up: the point below the end; else the end below the point), the minor step and the
// major step.
typedef struct OctantStep {
    uint8_t on_y;
    int8_t up;
    int8_t minor_x, minor_y, major_x, major_y;
} OctantStep;

static const OctantStep octant_steps[OCTANTS] = {{0, 1, 0, 1, 1, 0},   /* 0: x < x2, y + 1, x + 1 */
                                                 {1, 1, 1, 0, 0, 1},   /* 1: y < y2, x + 1, y + 1 */
                                                 {1, 1, -1, 0, 0, 1},  /* 2: y < y2, x - 1, y + 1 */
                                                 {0, 0, 0, 1, -1, 0},  /* 3: x2 < x, y + 1, x - 1 */
                                                 {0, 0, 0, -1, -1, 0}, /* 4: x2 < x, y - 1, x - 1 */
                                                 {1, 0, -1, 0, 0, -1}, /* 5: y2 < y, x - 1, y - 1 */
                                                 {1, 0, 1, 0, 0, -1},  /* 6: y2 < y, x + 1, y - 1 */
                                                 {0, 1, 0, -1, 1, 0}}; /* 7: x < x2, y - 1, x + 1 */

// A sum, product or difference as the original's 16-bit register keeps it (D-7).
static int16_t ln16(int32_t v)
{
    uint16_t u = (uint16_t)((uint32_t)v & 0xFFFFu);
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// The original's 16-bit absolute value (xor with the sign, minus the sign): -32768 stays.
static int16_t ln_abs(int16_t v) { return v < 0 ? ln16(-(int32_t)v) : v; }

// One octant setting: the octant, the error terms from the major and minor distances, the major
// direction dir_major (+-8) on the major axis (x when x_major) and (minor x minor_sign) / major on
// the other, the product's low word sign-extended, then C's truncation (the original's idiv).
static void line_octant(LINE_STEP *line, int16_t octant, int16_t major, int16_t minor, bool x_major,
                        int16_t dir_major, int16_t minor_sign)
{
    line->octant = octant;
    line->err = ln16((int32_t)minor * 2 - major);
    line->err_diag = ln16(((int32_t)minor - major) * 2);
    line->err_straight = ln16((int32_t)minor * 2);
    int16_t dir_minor = ln16((int32_t)ln16((int32_t)minor * minor_sign) / major);
    if (x_major) {
        line->dir_x = dir_major;
        line->dir_y = dir_minor;
    } else {
        line->dir_y = dir_major;
        line->dir_x = dir_minor;
    }
}

// One Bresenham step of a non-straight line by its octant: err < 0 a straight step (err +=
// err_straight), else also the minor one (err += err_diag); then the major one. An octant outside
// 0-7 moves nothing, as the original's switch (CP_316 C-3).
static void line_one_step(LINE_STEP *line)
{
    if ((uint16_t)line->octant >= OCTANTS) {
        return;
    }
    const OctantStep *o = &octant_steps[line->octant];
    if (line->err < 0) {
        line->err = ln16((int32_t)line->err + line->err_straight);
    } else {
        line->x = ln16((int32_t)line->x + o->minor_x);
        line->y = ln16((int32_t)line->y + o->minor_y);
        line->err = ln16((int32_t)line->err + line->err_diag);
    }
    line->x = ln16((int32_t)line->x + o->major_x);
    line->y = ln16((int32_t)line->y + o->major_y);
}

// [DR-1.0.1 #316] The stepper's set-up (CP_316 C-3, D-7): the point at the start; x1 = x2 a
// vertical line (equal ends too), dir_x 0 and (err_diag, dir_y) (1, 8) when y2 > y1, else (-1,
// -8); else y1 = y2 a horizontal one, the same on x; else the octant (equal distances x-major),
// err = 2 minor - major, err_diag = 2 (minor - major), err_straight = 2 minor, +-8 on the major
// axis and (minor x +-8) / major on the other. speed is left alone. Original: OTC line_step_init
// (OVL16:0000)
void line_step_init(LINE_STEP *line)
{
    SJ_TRACE_FN();
    line->x = line->x1;
    line->y = line->y1;
    line->horizontal = 0;
    line->vertical = 0;
    if (line->x2 == line->x1) {
        line->vertical = 1;
        line->dir_x = 0;
        if (line->y1 < line->y2) {
            line->err_diag = 1;
            line->dir_y = DIR_MAJOR;
        } else {
            line->err_diag = -1;
            line->dir_y = -DIR_MAJOR;
        }
        return;
    }
    if (line->y1 == line->y2) {
        line->dir_y = 0;
        line->horizontal = 1;
        if (line->x1 < line->x2) {
            line->err_diag = 1;
            line->dir_x = DIR_MAJOR;
        } else {
            line->err_diag = -1;
            line->dir_x = -DIR_MAJOR;
        }
        return;
    }
    int16_t dx = ln_abs(ln16((int32_t)line->x1 - line->x2));
    int16_t dy = ln_abs(ln16((int32_t)line->y1 - line->y2));
    int16_t minor_x = ln_abs(ln16((int32_t)line->x2 - line->x1));
    int16_t minor_y = ln_abs(ln16((int32_t)line->y2 - line->y1));
    if (line->x2 <= line->x1) {
        if (line->y2 < line->y1) {
            if (dx < dy) {
                line_octant(line, 5, ln16((int32_t)line->y1 - line->y2), minor_x, false, -DIR_MAJOR,
                            -DIR_MAJOR);
            } else {
                line_octant(line, 4, ln16((int32_t)line->x1 - line->x2), minor_y, true, -DIR_MAJOR,
                            -DIR_MAJOR);
            }
        } else if (dx < dy) {
            line_octant(line, 2, ln16((int32_t)line->y2 - line->y1), minor_x, false, DIR_MAJOR,
                        -DIR_MAJOR);
        } else {
            line_octant(line, 3, ln16((int32_t)line->x1 - line->x2), minor_y, true, -DIR_MAJOR,
                        DIR_MAJOR);
        }
    } else if (line->y2 < line->y1) {
        if (dx < dy) {
            line_octant(line, 6, ln16((int32_t)line->y1 - line->y2), minor_x, false, -DIR_MAJOR,
                        DIR_MAJOR);
        } else {
            line_octant(line, 7, ln16((int32_t)line->x2 - line->x1), minor_y, true, DIR_MAJOR,
                        -DIR_MAJOR);
        }
    } else if (dx < dy) {
        line_octant(line, 1, ln16((int32_t)line->y2 - line->y1), minor_x, false, DIR_MAJOR,
                    DIR_MAJOR);
    } else {
        line_octant(line, 0, ln16((int32_t)line->x2 - line->x1), minor_y, true, DIR_MAJOR,
                    DIR_MAJOR);
    }
}

// [DR-1.0.1 #316] Up to speed steps while the result is 0 (CP_316 C-3, D-7): a straight line ends
// when its one coordinate equals the end's, else moves by err_diag; any other ends when the major
// coordinate is no longer short of the end (the octant's test, on that coordinate only), else
// takes one step. A failed test returns 1 without moving; the step landing on the end returns 0
// unless a later step of the same call finds it. Original: OTC line_step (OVL16:0501)
int16_t line_step(LINE_STEP *line)
{
    SJ_TRACE_FN();
    int16_t result = 0;
    for (int16_t i = 0; i < line->speed && result == 0; i++) {
        if (line->vertical != 0) {
            if (line->y == line->y2) {
                result = 1;
            } else {
                line->y = ln16((int32_t)line->y + line->err_diag);
            }
        } else if (line->horizontal != 0) {
            if (line->x == line->x2) {
                result = 1;
            } else {
                line->x = ln16((int32_t)line->x + line->err_diag);
            }
        } else if ((uint16_t)line->octant < OCTANTS) {
            const OctantStep *o = &octant_steps[line->octant];
            int16_t at = o->on_y != 0 ? line->y : line->x;
            int16_t end = o->on_y != 0 ? line->y2 : line->x2;
            if (o->up != 0 ? at < end : end < at) {
                line_one_step(line);
            } else {
                result = 1;
            }
        }
    }
    return result;
}

// [DR-1.0.1 #316] line_step's speed steps without the end test (CP_316 C-3, D-7): the line goes on
// past (x2, y2) with its own error term; x2 and y2 are not written. Original: OTC
// line_step_unbounded (OVL16:0836)
void line_step_unbounded(LINE_STEP *line)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; i < line->speed; i++) {
        if (line->vertical != 0) {
            line->y = ln16((int32_t)line->y + line->err_diag);
        } else if (line->horizontal != 0) {
            line->x = ln16((int32_t)line->x + line->err_diag);
        } else {
            line_one_step(line);
        }
    }
}
