// [DR-1.0.1 #68] engine/draw's Cohen-Sutherland line clippers (TA-1.0.1.3 §4.2, §4.1's Traces;
// coding plan CP_68 D-7, D-8), from SJ_decomp src/common/clip_otc_sf3.c. swap_int and the four
// clippers are the original's game layer: SJ_TRACE_FN first, and the call sequence kept, since
// functions.tsv counts calls: one outcode per point at entry, one after each move, three swap_int
// per swap. The clippers' private copy of clip_line_rect's rectangle lives here under the
// original's names.
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/trace/trace.h"

#include <stdint.h>

// The outcode bits (clip_otc_sf3.c).
enum {
    CLIP_LEFT = 1,
    CLIP_TOP = 2,
    CLIP_RIGHT = 4,
    CLIP_BOTTOM = 8,
};

static int16_t g_clip_x1, g_clip_y1, g_clip_x2, g_clip_y2;

// D-8: the image's values (GLOBALS.tsv's init: no, so 0).
void draw_clip_reset(void)
{
    g_clip_x1 = 0;
    g_clip_y1 = 0;
    g_clip_x2 = 0;
    g_clip_y2 = 0;
}

// D-8.
void draw_clip_peek(RECT *out) { *out = (RECT){g_clip_x1, g_clip_y1, g_clip_x2, g_clip_y2}; }

// Original: OTC swap_int (CODE_0E6A:0001).
void swap_int(int16_t *a, int16_t *b)
{
    SJ_TRACE_FN();
    int16_t t = *a;
    *a = *b;
    *b = t;
}

// D-7: a fresh word, bits 0-3. Original: OTC clip_outcode (CODE_0E6A:0029).
void clip_outcode(uint16_t *code, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    *code = (uint16_t)((x < 0 ? CLIP_LEFT : 0) | (y < 0 ? CLIP_TOP : 0) |
                       (x > g_gfx_target_max_x ? CLIP_RIGHT : 0) |
                       (y > g_gfx_target_max_y ? CLIP_BOTTOM : 0));
}

// Original: OTC clip_outcode_rect (CODE_0E6A:02B7).
void clip_outcode_rect(uint16_t *code, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    *code = (uint16_t)((x < g_clip_x1 ? CLIP_LEFT : 0) | (y < g_clip_y1 ? CLIP_TOP : 0) |
                       (x > g_clip_x2 ? CLIP_RIGHT : 0) | (y > g_clip_y2 ? CLIP_BOTTOM : 0));
}

// D-7: LXMUL@ and LDIV@'s quotient, wrapped to 16 bits as the original's cast. dist * across fits
// 32 bits (each is 16-bit) and C's division truncates toward 0, as LDIV@ does; along is never 0:
// the moved bit is set on this end and clear on the other (coding plan CP_68 R-3 for the loop).
static int16_t clip_step(int16_t dist, int16_t across, int16_t along)
{
    return draw_wrap16(((int32_t)dist * across) / along);
}

// D-7: the loop both clippers share, over their outcode function and edges. The original's two
// functions differ only in those; differences and quotients are 16-bit, and the points are written
// back whether or not the result is visible (a swapped line comes back swapped).
typedef void (*ClipOutcodeFn)(uint16_t *code, int16_t x, int16_t y);

static int16_t clip_run(ClipOutcodeFn outcode, int16_t *px1, int16_t *py1, int16_t *px2,
                        int16_t *py2, int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    int16_t x1 = *px1;
    int16_t y1 = *py1;
    int16_t x2 = *px2;
    int16_t y2 = *py2;
    uint16_t c1 = 0;
    uint16_t c2 = 0;
    outcode(&c1, x1, y1);
    outcode(&c2, x2, y2);
    while ((c1 & c2) == 0 && (c1 | c2) != 0) {
        if (c1 == 0) {
            swap_int(&x1, &x2);
            swap_int(&y1, &y2);
            swap_int((int16_t *)&c1, (int16_t *)&c2);
        }
        int16_t dx = draw_wrap16((int32_t)x2 - x1);
        int16_t dy = draw_wrap16((int32_t)y2 - y1);
        if (c1 & CLIP_LEFT) {
            y1 = draw_wrap16((int32_t)y1 + clip_step(draw_wrap16((int32_t)left - x1), dy, dx));
            x1 = left;
        } else if (c1 & CLIP_TOP) {
            x1 = draw_wrap16((int32_t)x1 + clip_step(draw_wrap16((int32_t)top - y1), dx, dy));
            y1 = top;
        } else if (c1 & CLIP_RIGHT) {
            y1 = draw_wrap16((int32_t)y1 + clip_step(draw_wrap16((int32_t)right - x1), dy, dx));
            x1 = right;
        } else if (c1 & CLIP_BOTTOM) {
            x1 = draw_wrap16((int32_t)x1 + clip_step(draw_wrap16((int32_t)bottom - y1), dx, dy));
            y1 = bottom;
        }
        outcode(&c1, x1, y1);
    }
    *px1 = x1;
    *py1 = y1;
    *px2 = x2;
    *py2 = y2;
    return c1 == 0 && c2 == 0;
}

// Original: OTC clip_line (CODE_0E6A:00AA).
int16_t clip_line(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2)
{
    SJ_TRACE_FN();
    return clip_run(clip_outcode, x1, y1, x2, y2, 0, 0, g_gfx_target_max_x, g_gfx_target_max_y);
}

// D-7: *r copied into the four statics first. Original: OTC clip_line_rect (CODE_0E6A:033C).
int16_t clip_line_rect(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2, const RECT *r)
{
    SJ_TRACE_FN();
    g_clip_x1 = r->x1;
    g_clip_y1 = r->y1;
    g_clip_x2 = r->x2;
    g_clip_y2 = r->y2;
    return clip_run(clip_outcode_rect, x1, y1, x2, y2, g_clip_x1, g_clip_y1, g_clip_x2, g_clip_y2);
}
