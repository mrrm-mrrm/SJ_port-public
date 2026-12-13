// [DR-1.0.1 #69] engine/draw's four scalers and their clipping front end (TA-1.0.1.3 §4.2, AD-5,
// AD-12 (a) and (b); coding plan CP_69 D-1 to D-7), from SJ_decomp docs/asm/CODE_06A5.md's
// reference C and src/common/gfx_blit_scaled_clipped_sj_sf3.c. The original's g_gfx_scale_*
// scratch globals are locals here, so draw_reset does not change; all five functions are the
// original's platform layer, so they carry no SJ_TRACE_FN (TA-1.0.1.3 §4.1).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include <stdbool.h>
#include <stdint.h>

// One scaling call's bitmaps. A bitmap pointer-equal to the drawing target goes through
// draw_internal.h's bound (AD-12 (a), D-4); any other is the caller's to stay inside. src_end is
// the source bitmap's byte count for GD:PD-43's test (AD-5).
typedef struct ScaleBitmaps {
    const uint8_t *src;
    uint8_t *dst;
    int64_t src_end;
    bool src_target, dst_target;
    bool mirror, transparent;
} ScaleBitmaps;

static uint8_t scale_get(const ScaleBitmaps *b, int64_t off)
{
    return b->src_target ? draw_target_get(off) : b->src[off];
}

static void scale_put(const ScaleBitmaps *b, int64_t off, uint8_t v)
{
    if (b->dst_target) {
        draw_target_put(off, v);
    } else {
        b->dst[off] = v;
    }
}

// CODE_06A5.md's scale_row: s and d are byte offsets of the row's first pixels. D-3: the preload
// of a mirrored stretch is the byte right of the row when that lies inside the source bitmap, else
// the image's first pixel, tested before any read, so the byte past the block is never read
// (GD:PD-43).
static void scale_row(const ScaleBitmaps *b, int64_t s, int64_t d, int32_t sw, int32_t dw)
{
    uint8_t c;
    if (sw >= dw) {
        int32_t e = sw >> 1;
        for (int32_t i = 0; i < sw; i++) {
            c = scale_get(b, b->mirror ? s + sw - 1 - i : s + i);
            e -= sw - dw;
            if (e < 0) {
                e += sw;
                continue;
            }
            if (!b->transparent || c != 0) {
                scale_put(b, d, c);
            }
            d++;
        }
    } else {
        int32_t e = dw >> 1;
        int32_t n = 0;
        if (b->mirror) {
            c = scale_get(b, s + sw < b->src_end ? s + sw : 0);
        } else {
            c = scale_get(b, s);
        }
        for (int32_t i = 0; i < dw; i++) {
            e -= dw - sw;
            if (e < 0) {
                e += dw;
            } else {
                c = scale_get(b, b->mirror ? s + sw - 1 - n : s + n);
                n++;
            }
            if (!b->transparent || c != 0) {
                scale_put(b, d, c);
            }
            d++;
        }
    }
}

// CODE_06A5.md's gfx_blit_scaled_any (D-2). AD-12 (b) first: a size <= 0 draws nothing. Row counts
// are the original's: dst_h + 1 when shrinking, dst_h when equal, dst_h - 1 when stretching.
static void scale_any(const uint8_t *src, int16_t src_stride, int16_t src_rows, int16_t sx,
                      int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst, int16_t dst_stride,
                      int16_t dx, int16_t dy, int16_t dst_w, int16_t dst_h, bool mirror,
                      bool transparent)
{
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) {
        return;
    }
    ScaleBitmaps b = {src,
                      dst,
                      (int64_t)src_stride * src_rows,
                      src == g_gfx_target_bits,
                      dst == g_gfx_target_bits,
                      mirror,
                      transparent};
    int64_t s = (int64_t)sy * src_stride + sx;
    int64_t row = s;
    int64_t d = (int64_t)dy * dst_stride + dx;
    int32_t sh = src_h;
    int32_t dh = dst_h;
    if (sh >= dh) {
        int32_t e = sh;
        for (int32_t r = 0; r < sh; r++, s += src_stride) {
            e -= sh - dh;
            if (e < 0) {
                e += sh;
                continue;
            }
            scale_row(&b, s, d, src_w, dst_w);
            d += dst_stride;
        }
    } else {
        int32_t e = dh;
        for (int32_t r = 0; r < dh - 1; r++) {
            e -= dh - sh;
            if (e >= 0) {
                row = s;
                s += src_stride;
            } else {
                e += dh;
            }
            scale_row(&b, row, d, src_w, dst_w);
            d += dst_stride;
        }
    }
}

// Original: SJ gfx_blit_scaled (CODE_06A5:000C).
void gfx_blit_scaled(const uint8_t *src, int16_t src_stride, int16_t src_rows, int16_t sx,
                     int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst, int16_t dst_stride,
                     int16_t dx, int16_t dy, int16_t dst_w, int16_t dst_h)
{
    scale_any(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx, dy, dst_w,
              dst_h, false, false);
}

// Original: SJ gfx_blit_scaled_transparent (CODE_06A5:02FE).
void gfx_blit_scaled_transparent(const uint8_t *src, int16_t src_stride, int16_t src_rows,
                                 int16_t sx, int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                                 int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                                 int16_t dst_h)
{
    scale_any(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx, dy, dst_w,
              dst_h, false, true);
}

// Original: SJ gfx_blit_scaled_mirror (CODE_06A5:0626).
void gfx_blit_scaled_mirror(const uint8_t *src, int16_t src_stride, int16_t src_rows, int16_t sx,
                            int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                            int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                            int16_t dst_h)
{
    scale_any(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx, dy, dst_w,
              dst_h, true, false);
}

// Original: SJ gfx_blit_scaled_mirror_transparent (CODE_06A5:0932).
void gfx_blit_scaled_mirror_transparent(const uint8_t *src, int16_t src_stride, int16_t src_rows,
                                        int16_t sx, int16_t sy, int16_t src_w, int16_t src_h,
                                        uint8_t *dst, int16_t dst_stride, int16_t dx, int16_t dy,
                                        int16_t dst_w, int16_t dst_h)
{
    scale_any(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx, dy, dst_w,
              dst_h, true, true);
}

// An axis's scale in 4.12 fixed point, LDIV@ truncating (D-5): reduced, source over destination;
// otherwise destination over source (at least 1.0, so never 0). Sizes are positive and each
// product fits int32_t.
static int32_t axis_ratio(int16_t src_size, int16_t dst_size)
{
    return dst_size < src_size ? ((int32_t)src_size * 4096) / dst_size
                               : ((int32_t)dst_size * 4096) / src_size;
}

// The source cut for a destination cut (D-5): reduced, (k x cut) >> 12 with LXRSH@'s floor,
// written as a division so that a negative product (only a wrapped cut has one) stays defined;
// enlarged, (cut x 4096) / k, truncating. The original keeps AX, so the result wraps to 16 bits.
static int16_t axis_source_cut(bool reduced, int32_t k, int16_t cut)
{
    if (reduced) {
        int64_t product = (int64_t)k * cut;
        int64_t floored = product / 4096;
        if (product % 4096 < 0) {
            floored--;
        }
        return draw_wrap16((int32_t)floored);
    }
    return draw_wrap16(((int32_t)cut * 4096) / k);
}

// D-5, the exported C's arithmetic in the original's register widths: every bound, sum, cut and
// updated argument wraps to 16 bits and comparisons are signed. The port's addition is the guard
// at the top (AD-12 (b)): the original divides by src_w and src_h before any test of them.
// Original: SJ gfx_blit_scaled_clipped (CODE_0B18:000A).
void gfx_blit_scaled_clipped(int16_t mode, const uint8_t *src, int16_t src_stride, int16_t src_rows,
                             int16_t sx, int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                             int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                             int16_t dst_h, const RECT *clip)
{
    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) {
        return;
    }
    int16_t x1 = clip->x1;
    int16_t y1 = clip->y1;
    int16_t y2 = clip->y2;
    int16_t right = draw_wrap16((int32_t)clip->x2 + 1);
    int16_t bottom_enlarged = draw_wrap16((int32_t)y2 + 2);
    if (dx > right || dy > bottom_enlarged || x1 > draw_wrap16((int32_t)dx + dst_w - 1) ||
        y1 > draw_wrap16((int32_t)dy + dst_h - 1)) {
        return;
    }
    bool mirrored = ((uint16_t)mode & 2u) != 0;

    // x: a mirrored image moves sx on the right cut instead of the left one.
    bool reduced = dst_w < src_w;
    int32_t k = axis_ratio(src_w, dst_w);
    if (dx < x1) {
        int16_t cut = draw_wrap16((int32_t)x1 - dx);
        int16_t source_cut = axis_source_cut(reduced, k, cut);
        if (!mirrored) {
            sx = draw_wrap16((int32_t)sx + source_cut);
        }
        src_w = draw_wrap16((int32_t)src_w - source_cut);
        dx = draw_wrap16((int32_t)dx + cut);
        dst_w = draw_wrap16((int32_t)dst_w - cut);
    }
    int16_t x_end = draw_wrap16((int32_t)dx + dst_w);
    if (x_end > right) {
        int16_t cut = draw_wrap16((int32_t)x_end - right);
        int16_t source_cut = axis_source_cut(reduced, k, cut);
        if (mirrored) {
            sx = draw_wrap16((int32_t)sx + source_cut);
        }
        src_w = draw_wrap16((int32_t)src_w - source_cut);
        dst_w = draw_wrap16((int32_t)dst_w - cut);
    }

    // y: only the top cut moves sy. The bottom bound is y2 when reduced, y2 + 2 otherwise.
    reduced = dst_h < src_h;
    k = axis_ratio(src_h, dst_h);
    if (dy < y1) {
        int16_t cut = draw_wrap16((int32_t)y1 - dy);
        int16_t source_cut = axis_source_cut(reduced, k, cut);
        sy = draw_wrap16((int32_t)sy + source_cut);
        src_h = draw_wrap16((int32_t)src_h - source_cut);
        dy = draw_wrap16((int32_t)dy + cut);
        dst_h = draw_wrap16((int32_t)dst_h - cut);
    }
    int16_t bottom = reduced ? y2 : bottom_enlarged;
    int16_t y_end = draw_wrap16((int32_t)dy + dst_h);
    if (y_end > bottom) {
        int16_t cut = draw_wrap16((int32_t)y_end - bottom);
        int16_t source_cut = axis_source_cut(reduced, k, cut);
        src_h = draw_wrap16((int32_t)src_h - source_cut);
        dst_h = draw_wrap16((int32_t)dst_h - cut);
    }

    if (src_w <= 0 || dst_w <= 0 || src_h <= 0 || dst_h <= 0 || (uint16_t)mode >= 4u) {
        return;
    }
    switch (mode) {
    case 0:
        gfx_blit_scaled(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx, dy,
                        dst_w, dst_h);
        break;
    case 1:
        gfx_blit_scaled_transparent(src, src_stride, src_rows, sx, sy, src_w, src_h, dst,
                                    dst_stride, dx, dy, dst_w, dst_h);
        break;
    case 2:
        gfx_blit_scaled_mirror(src, src_stride, src_rows, sx, sy, src_w, src_h, dst, dst_stride, dx,
                               dy, dst_w, dst_h);
        break;
    default:
        gfx_blit_scaled_mirror_transparent(src, src_stride, src_rows, sx, sy, src_w, src_h, dst,
                                           dst_stride, dx, dy, dst_w, dst_h);
        break;
    }
}
