// [DR-1.0.1 #69] draw.scalers (TA-1.0.1.3 §4.2, §8, AD-5, AD-12 (a) and (b); GD-1.0.1 PD-43,
// AC-31; coding plan CP_69 §4): the four scalers and gfx_blit_scaled_clipped against the literals
// of SJ_decomp docs/asm/CODE_06A5.md and the exported wrapper, the sweeps against the two models
// (H1), which never call engine/draw. Each test's name starts with its §4 row id. Deterministic:
// no host, no clock, no random numbers.
//
// H2: every case fills the region it compares (the used box and a one-pixel guard ring), runs the
// function, compares, fills again, runs again and compares again (GD:AC-31). H3: each source is a
// malloc'd block of exactly stride x rows bytes, so a read past the end is an ASan report, and the
// scalers must not write it.

#include "engine/draw/draw.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

// ------------------------------------------------------------------------- the canvas and regions

enum {
    CW = 320,    // the canvas's stride
    CMARGIN = 4, // rows above bitmap row 0: guards of rows -1 and -2 stay inside the array
    CH = 280,
    CBYTES = CW * (CMARGIN + CH + CMARGIN),
    CBASE = CW * CMARGIN, // the bitmap's byte 0
    // No pattern byte is either of these, so a written pixel always differs from the prefill.
    PREFILL = 0xFE,
    RING = 0xFF,
    SRC_COPY_MAX = 65536,
};

static uint8_t canvas[CBYTES];
static uint8_t want[CBYTES];
static uint8_t src_copy[SRC_COPY_MAX];

// An inclusive box of bitmap coordinates whose outermost rows and columns are the guard ring. A
// byte's place is y x stride + x, so a box must be narrower than its stride.
typedef struct Region {
    int x0, y0, x1, y1, stride;
} Region;

static int64_t reg_off(const Region *r, int x, int y) { return CBASE + (int64_t)y * r->stride + x; }

// H2: the inner box PREFILL, the ring RING.
static void region_fill(uint8_t *mem, const Region *r)
{
    size_t width = (size_t)(r->x1 - r->x0 + 1);
    for (int y = r->y0; y <= r->y1; y++) {
        uint8_t *row = mem + reg_off(r, r->x0, y);
        if (y == r->y0 || y == r->y1) {
            memset(row, RING, width);
        } else {
            memset(row, PREFILL, width);
            row[0] = RING;
            row[width - 1] = RING;
        }
    }
}

static bool region_same(const Region *r)
{
    size_t width = (size_t)(r->x1 - r->x0 + 1);
    for (int y = r->y0; y <= r->y1; y++) {
        int64_t off = reg_off(r, r->x0, y);
        if (memcmp(canvas + off, want + off, width) == 0) {
            continue;
        }
        for (int x = r->x0; x <= r->x1; x++) {
            int64_t at = reg_off(r, x, y);
            if (canvas[at] != want[at]) {
                fprintf(stderr, "difference at (%d, %d): got %02X, want %02X\n", x, y, canvas[at],
                        want[at]);
                return false;
            }
        }
    }
    return true;
}

// True when the expected image holds a byte other than the prefill inside the ring.
static bool want_draws(const Region *r)
{
    for (int y = r->y0 + 1; y < r->y1; y++) {
        for (int x = r->x0 + 1; x < r->x1; x++) {
            if (want[reg_off(r, x, y)] != PREFILL) {
                return true;
            }
        }
    }
    return false;
}

static uint8_t canvas_at(int x, int y) { return canvas[CBASE + (int64_t)y * CW + x]; }

// ------------------------------------------------------------------------------ the functions

typedef void (*ScalerFn)(const uint8_t *, int16_t, int16_t, int16_t, int16_t, int16_t, int16_t,
                         uint8_t *, int16_t, int16_t, int16_t, int16_t, int16_t);

typedef struct Fn {
    ScalerFn call;
    bool mirror, transparent;
} Fn;

static const Fn F_PLAIN = {gfx_blit_scaled, false, false};
static const Fn F_TRANSP = {gfx_blit_scaled_transparent, false, true};
static const Fn F_MIRROR = {gfx_blit_scaled_mirror, true, false};
static const Fn F_MIRROR_TRANSP = {gfx_blit_scaled_mirror_transparent, true, true};

// One test per function, the body taking the function (§4's "x4").
#define FOUR(id)                                                                                   \
    static void id##_body(int *utest_result, const Fn *f);                                         \
    UTEST(scalers, id##_plain) { id##_body(utest_result, &F_PLAIN); }                              \
    UTEST(scalers, id##_transp) { id##_body(utest_result, &F_TRANSP); }                            \
    UTEST(scalers, id##_mirror) { id##_body(utest_result, &F_MIRROR); }                            \
    UTEST(scalers, id##_mirror_transp) { id##_body(utest_result, &F_MIRROR_TRANSP); }              \
    static void id##_body(int *utest_result, const Fn *f)

// §4 C: the two mirrored scalers, each on paths 2 and 3.
#define MIRRORS(id)                                                                                \
    static void id##_body(int *utest_result, const Fn *f, int path);                               \
    UTEST(scalers, id##_mirror_p2) { id##_body(utest_result, &F_MIRROR, 2); }                      \
    UTEST(scalers, id##_mirror_p3) { id##_body(utest_result, &F_MIRROR, 3); }                      \
    UTEST(scalers, id##_mirror_transp_p2) { id##_body(utest_result, &F_MIRROR_TRANSP, 2); }        \
    UTEST(scalers, id##_mirror_transp_p3) { id##_body(utest_result, &F_MIRROR_TRANSP, 3); }        \
    static void id##_body(int *utest_result, const Fn *f, int path)

// ----------------------------------------------------------------------------------- the sources

// H4.
enum { PAT_A, PAT_B, PAT_C };

static uint8_t pat_a(int x, int y) { return (uint8_t)(1 + (x + y * 29) % 253); }

static uint8_t pattern(int which, int x, int y)
{
    if (which == PAT_A) {
        return pat_a(x, y);
    }
    if (x == 0 && y == 0) {
        return which == PAT_B ? 0 : 0x55;
    }
    return (x + y) % 3 == 0 ? 0 : pat_a(x, y);
}

static uint8_t *src_block;
static size_t src_bytes;

static void src_free(void)
{
    free(src_block);
    src_block = NULL;
    src_bytes = 0;
}

// H3: exactly stride x rows bytes.
static uint8_t *src_make(int stride, int rows, int which)
{
    src_free();
    src_bytes = (size_t)stride * (size_t)rows;
    src_block = malloc(src_bytes);
    if (src_block == NULL || src_bytes > SRC_COPY_MAX) {
        fprintf(stderr, "source block of %zu bytes unavailable\n", src_bytes);
        abort();
    }
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < stride; x++) {
            src_block[(size_t)y * (size_t)stride + (size_t)x] = pattern(which, x, y);
        }
    }
    return src_block;
}

// Every test starts with no drawing target and no source.
static void fresh(void)
{
    draw_reset();
    src_free();
}

static void set_target(uint8_t *bits, int stride, int rows)
{
    g_gfx_target_bits = bits;
    g_gfx_target_stride = (int16_t)stride;
    g_gfx_target_rows = (int16_t)rows;
}

// -------------------------------------------------------------------------------- H1: the models

static bool model_wrote;

// CODE_06A5.md's scale_row, line for line, but for the preload: D-3's rule. Takes src for the
// rule and the end src + stride x rows.
static void model_scale_row(const uint8_t *src, int64_t end, const uint8_t *s, uint8_t *d, int sw,
                            int dw, int mirror, int transparent)
{
    int i, n = 0, e;
    uint8_t c;
    if (sw >= dw) {
        e = sw >> 1;
        for (i = 0; i < sw; i++) {
            c = mirror ? s[sw - 1 - i] : s[i];
            if ((e -= sw - dw) < 0) {
                e += sw;
                continue;
            }
            if (!transparent || c) {
                *d = c;
                model_wrote = true;
            }
            d++;
        }
    } else {
        e = dw >> 1;
        if (mirror) {
            int64_t off = (int64_t)(s - src) + sw;
            c = off < end ? src[off] : src[0];
        } else {
            c = s[0];
        }
        for (i = 0; i < dw; i++) {
            if ((e -= dw - sw) < 0) {
                e += dw;
            } else {
                c = mirror ? s[sw - 1 - n++] : s[n++];
            }
            if (!transparent || c) {
                *d = c;
                model_wrote = true;
            }
            d++;
        }
    }
}

// CODE_06A5.md's gfx_blit_scaled_any, line for line.
static void model_scale_any(uint8_t *dst, const uint8_t *src, int src_stride, int src_rows, int sx,
                            int sy, int src_w, int src_h, int dst_stride, int dx, int dy, int dst_w,
                            int dst_h, int mirror, int transparent)
{
    int64_t end = (int64_t)src_stride * src_rows;
    const uint8_t *s = src + (int64_t)sy * src_stride + sx, *row = s;
    uint8_t *d = dst + (int64_t)dy * dst_stride + dx;
    int r, e;
    if (src_h >= dst_h) {
        e = src_h;
        for (r = 0; r < src_h; r++, s += src_stride) {
            if ((e -= src_h - dst_h) < 0) {
                e += src_h;
                continue;
            }
            model_scale_row(src, end, s, d, src_w, dst_w, mirror, transparent);
            d += dst_stride;
        }
    } else {
        e = dst_h;
        for (r = 0; r < dst_h - 1; r++) {
            if ((e -= dst_h - src_h) >= 0) {
                row = s;
                s += src_stride;
            } else {
                e += dst_h;
            }
            model_scale_row(src, end, row, d, src_w, dst_w, mirror, transparent);
            d += dst_stride;
        }
    }
}

// The original's 16-bit register.
static int16_t w16(int32_t v)
{
    uint16_t u = (uint16_t)v;
    return u >= 0x8000u ? (int16_t)((int32_t)u - 0x10000) : (int16_t)u;
}

typedef struct Args {
    int sx, sy, sw, sh, dx, dy, dw, dh;
} Args;

// LXRSH@ of the 4.12 product: a floor, written as a division so a negative value stays defined.
static int16_t model_shift12(int64_t product)
{
    int64_t q = product / 4096;
    if (product % 4096 < 0) {
        q--;
    }
    return w16((int32_t)q);
}

// gfx_blit_scaled_clipped_sj_sf3.c, branch for branch, with explicit 16-bit wraps and D-5's guard
// at the front. False: nothing is drawn.
static bool model_clipped(int16_t mode, int16_t sx, int16_t sy, int16_t src_w, int16_t src_h,
                          int16_t dx, int16_t dy, int16_t dst_w, int16_t dst_h, const RECT *clip,
                          Args *out)
{
    int32_t k;
    int16_t x1, y1, y2, right, bottom, cut, sc;

    if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0) {
        return false;
    }
    x1 = clip->x1;
    y1 = clip->y1;
    y2 = clip->y2;
    right = w16((int32_t)clip->x2 + 1);
    bottom = w16((int32_t)y2 + 2);
    if (!(dx <= right && dy <= bottom && x1 <= w16((int32_t)dx + dst_w - 1) &&
          y1 <= w16((int32_t)dy + dst_h - 1))) {
        return false;
    }

    if (dst_w < src_w) {
        k = ((int32_t)src_w * 4096) / dst_w;
        if (dx < x1) {
            cut = w16((int32_t)x1 - dx);
            sc = model_shift12((int64_t)k * cut);
            if (((uint16_t)mode & 2u) == 0) {
                sx = w16((int32_t)sx + sc);
            }
            src_w = w16((int32_t)src_w - sc);
            dx = w16((int32_t)dx + cut);
            dst_w = w16((int32_t)dst_w - cut);
        }
        if (right < w16((int32_t)dx + dst_w)) {
            cut = w16((int32_t)w16((int32_t)dx + dst_w) - right);
            sc = model_shift12((int64_t)k * cut);
            if (((uint16_t)mode & 2u) != 0) {
                sx = w16((int32_t)sx + sc);
            }
            src_w = w16((int32_t)src_w - sc);
            dst_w = w16((int32_t)dst_w - cut);
        }
    } else {
        k = ((int32_t)dst_w * 4096) / src_w;
        if (dx < x1) {
            cut = w16((int32_t)x1 - dx);
            sc = w16(((int32_t)cut * 4096) / k);
            if (((uint16_t)mode & 2u) == 0) {
                sx = w16((int32_t)sx + sc);
            }
            src_w = w16((int32_t)src_w - sc);
            dst_w = w16((int32_t)dst_w - cut);
            dx = w16((int32_t)dx + cut);
        }
        if (right < w16((int32_t)dx + dst_w)) {
            cut = w16((int32_t)w16((int32_t)dx + dst_w) - right);
            sc = w16(((int32_t)cut * 4096) / k);
            if (((uint16_t)mode & 2u) != 0) {
                sx = w16((int32_t)sx + sc);
            }
            src_w = w16((int32_t)src_w - sc);
            dst_w = w16((int32_t)dst_w - cut);
        }
    }

    if (dst_h < src_h) {
        k = ((int32_t)src_h * 4096) / dst_h;
        if (dy < y1) {
            cut = w16((int32_t)y1 - dy);
            sc = model_shift12((int64_t)k * cut);
            src_h = w16((int32_t)src_h - sc);
            sy = w16((int32_t)sy + sc);
            dst_h = w16((int32_t)dst_h - cut);
            dy = w16((int32_t)dy + cut);
        }
        if (y2 < w16((int32_t)dy + dst_h)) {
            cut = w16((int32_t)w16((int32_t)dy + dst_h) - y2);
            sc = model_shift12((int64_t)k * cut);
            src_h = w16((int32_t)src_h - sc);
            dst_h = w16((int32_t)dst_h - cut);
        }
    } else {
        k = ((int32_t)dst_h * 4096) / src_h;
        if (dy < y1) {
            cut = w16((int32_t)y1 - dy);
            sc = w16(((int32_t)cut * 4096) / k);
            src_h = w16((int32_t)src_h - sc);
            sy = w16((int32_t)sy + sc);
            dst_h = w16((int32_t)dst_h - cut);
            dy = y1;
        }
        if (bottom < w16((int32_t)dy + dst_h)) {
            cut = w16((int32_t)w16((int32_t)dy + dst_h) - bottom);
            sc = w16(((int32_t)cut * 4096) / k);
            src_h = w16((int32_t)src_h - sc);
            dst_h = w16((int32_t)dst_h - cut);
        }
    }

    if (!(src_w > 0 && dst_w > 0 && src_h > 0 && dst_h > 0 && (uint16_t)mode < 4)) {
        return false;
    }
    *out = (Args){sx, sy, src_w, src_h, dx, dy, dst_w, dst_h};
    return true;
}

// ------------------------------------------------------------------------------- H2: running a
// case

typedef struct Call {
    const Fn *f;      // the scaler, or NULL for the wrapper
    int16_t mode;     // the wrapper's
    const RECT *clip; // the wrapper's
    const uint8_t *src;
    int stride, rows, sx, sy, sw, sh;
    uint8_t *dst;
    int dst_stride, dx, dy, dw, dh;
} Call;

static void call_run(const Call *c)
{
    if (c->f != NULL) {
        c->f->call(c->src, (int16_t)c->stride, (int16_t)c->rows, (int16_t)c->sx, (int16_t)c->sy,
                   (int16_t)c->sw, (int16_t)c->sh, c->dst, (int16_t)c->dst_stride, (int16_t)c->dx,
                   (int16_t)c->dy, (int16_t)c->dw, (int16_t)c->dh);
    } else {
        gfx_blit_scaled_clipped(c->mode, c->src, (int16_t)c->stride, (int16_t)c->rows,
                                (int16_t)c->sx, (int16_t)c->sy, (int16_t)c->sw, (int16_t)c->sh,
                                c->dst, (int16_t)c->dst_stride, (int16_t)c->dx, (int16_t)c->dy,
                                (int16_t)c->dw, (int16_t)c->dh, c->clip);
    }
}

// H2. want holds the expected region. A drawing case's expected image differs from the prefill; a
// nothing-drawn case has a non-empty prefill. Each run compares the region, and the source with a
// copy of it (the scalers do not write it).
static bool check_twice(const Call *c, const Region *r, bool drawing)
{
    if (drawing) {
        if (!want_draws(r)) {
            fprintf(stderr, "vacuous: the expected image is the prefill\n");
            return false;
        }
    } else if (r->x1 - r->x0 < 2 || r->y1 - r->y0 < 2 || want_draws(r)) {
        fprintf(stderr, "vacuous or wrong: a nothing-drawn case needs a non-empty prefill\n");
        return false;
    }
    if (src_bytes != 0) {
        memcpy(src_copy, src_block, src_bytes);
    }
    for (int run = 0; run < 2; run++) {
        region_fill(canvas, r);
        call_run(c);
        if (!region_same(r)) {
            fprintf(stderr, "region differs on run %d\n", run + 1);
            return false;
        }
        if (src_bytes != 0 && memcmp(src_copy, src_block, src_bytes) != 0) {
            fprintf(stderr, "the source changed on run %d\n", run + 1);
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------- literal images and cases

// A column entry showing the row's preloaded byte (the mirrored stretch's first pixels).
enum { PRE_COL = -1 };

// One case by §4's literal columns and rows (relative to the rectangle at (sx, sy)). pre gives, per
// drawn row, the byte offset in the source that row's preload reads. Geometry left 0 takes the
// tight default: stride = sw, block_rows = sh, src_rows = block_rows (has_rows overrides),
// dst_stride = CW. bound, when non-zero, is the drawing target's byte count: expected bytes outside
// it are dropped (AD-12 (a)).
typedef struct Lit {
    int sw, sh, dw, dh;
    const int *cols, *mcols;
    int ncols;
    const int *rows;
    int nrows;
    const int *pre;
    int stride, block_rows, src_rows, sx, sy, dst_stride, dx, dy;
    bool has_rows;
    int pattern;
    int64_t bound;
} Lit;

static bool lit_run(const Fn *f, const Lit *in)
{
    Lit l = *in;
    if (l.stride == 0) {
        l.stride = l.sw;
    }
    if (l.block_rows == 0) {
        l.block_rows = l.sh;
    }
    if (!l.has_rows) {
        l.src_rows = l.block_rows;
    }
    if (l.dst_stride == 0) {
        l.dst_stride = CW;
    }
    const uint8_t *src = src_make(l.stride, l.block_rows, l.pattern);
    const int *cols = f->mirror ? l.mcols : l.cols;
    Region r = {l.dx - 1, l.dy - 1, l.dx + l.dw, l.dy + l.nrows, l.dst_stride};
    region_fill(want, &r);
    for (int j = 0; j < l.nrows; j++) {
        for (int i = 0; i < l.ncols; i++) {
            uint8_t b;
            if (cols[i] == PRE_COL) {
                b = src[l.pre[j]];
            } else {
                b = src[(size_t)((l.sy + l.rows[j]) * l.stride + l.sx + cols[i])];
            }
            if (f->transparent && b == 0) {
                continue;
            }
            int64_t off = (int64_t)(l.dy + j) * l.dst_stride + l.dx + i;
            if (l.bound != 0 && (off < 0 || off >= l.bound)) {
                continue;
            }
            want[CBASE + off] = b;
        }
    }
    Call c = {NULL, 0,    NULL,           src,          l.stride, l.src_rows, l.sx, l.sy,
              l.sw, l.sh, canvas + CBASE, l.dst_stride, l.dx,     l.dy,       l.dw, l.dh};
    c.f = f;
    return check_twice(&c, &r, true);
}

static int pat_ab(const Fn *f) { return f->transparent ? PAT_B : PAT_A; }

// §4 A's table.
FOUR(a0)
{
    static const int c[] = {0, 2, 4}, m[] = {4, 2, 0}, r[] = {0, 1, 3, 4};
    fresh();
    Lit l = {.sw = 5,
             .sh = 5,
             .dw = 3,
             .dh = 3,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pattern = pat_ab(f)};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(a1)
{
    static const int c[] = {0, 2, 4}, m[] = {4, 2, 0}, r[] = {0, 1, 1};
    fresh();
    Lit l = {.sw = 5,
             .sh = 2,
             .dw = 3,
             .dh = 4,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pattern = pat_ab(f)};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(a2)
{
    static const int c[] = {0, 0, 0, 1, 1}, m[] = {PRE_COL, 1, 1, 0, 0}, r[] = {0, 1, 3, 4};
    static const int pre[] = {2, 4, 8, 0}; // the next row's first pixel; on the last row, src[0]
    fresh();
    Lit l = {.sw = 2,
             .sh = 5,
             .dw = 5,
             .dh = 3,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pre = pre,
             .pattern = pat_ab(f)};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(a3)
{
    static const int c[] = {0, 0, 0, 1, 1}, m[] = {PRE_COL, 1, 1, 0, 0}, r[] = {0, 1, 1};
    static const int pre[] = {2, 0, 0};
    fresh();
    Lit l = {.sw = 2,
             .sh = 2,
             .dw = 5,
             .dh = 4,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pre = pre,
             .pattern = pat_ab(f)};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

// §4 B's table.
FOUR(b1)
{
    static const int c[] = {0, 1, 2, 3}, m[] = {3, 2, 1, 0}, r[] = {0, 1, 2};
    fresh();
    Lit l = {.sw = 4,
             .sh = 3,
             .dw = 4,
             .dh = 3,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(b2)
{
    static const int c[] = {0}, r[] = {0};
    fresh();
    Lit l = {.sw = 1,
             .sh = 1,
             .dw = 1,
             .dh = 1,
             .cols = c,
             .mcols = c,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(b3)
{
    static const int c[] = {0, 0, 0, 0}, m[] = {PRE_COL, 0, 0, 0}, r[] = {0, 0};
    static const int pre[] = {0, 0}; // src[0]: the only row is the last
    fresh();
    Lit l = {.sw = 1,
             .sh = 1,
             .dw = 4,
             .dh = 3,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pre = pre,
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(b4)
{
    static const int c[] = {1}, r[] = {0, 2};
    fresh();
    Lit l = {.sw = 3,
             .sh = 3,
             .dw = 1,
             .dh = 1,
             .cols = c,
             .mcols = c,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(b5)
{
    static const int c1[] = {0, 2, 4}, m1[] = {4, 2, 0}, r1[] = {0, 1, 2};
    static const int c2[] = {0, 1, 2, 3}, m2[] = {3, 2, 1, 0}, r2[] = {0, 1, 3, 4};
    static const int r3[] = {0, 1, 1};
    static const int c4[] = {0, 0, 0, 1, 1}, m4[] = {PRE_COL, 1, 1, 0, 0}, r4[] = {0, 1, 2};
    static const int pre4[] = {2, 4, 0};
    fresh();
    Lit l1 = {.sw = 5,
              .sh = 3,
              .dw = 3,
              .dh = 3,
              .cols = c1,
              .mcols = m1,
              .ncols = N(c1),
              .rows = r1,
              .nrows = N(r1),
              .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l1));
    Lit l2 = {.sw = 4,
              .sh = 5,
              .dw = 4,
              .dh = 3,
              .cols = c2,
              .mcols = m2,
              .ncols = N(c2),
              .rows = r2,
              .nrows = N(r2),
              .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l2));
    Lit l3 = {.sw = 4,
              .sh = 2,
              .dw = 4,
              .dh = 4,
              .cols = c2,
              .mcols = m2,
              .ncols = N(c2),
              .rows = r3,
              .nrows = N(r3),
              .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l3));
    Lit l4 = {.sw = 2,
              .sh = 3,
              .dw = 5,
              .dh = 3,
              .cols = c4,
              .mcols = m4,
              .ncols = N(c4),
              .rows = r4,
              .nrows = N(r4),
              .pre = pre4,
              .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l4));
    src_free();
}

FOUR(b6)
{
    static const int c[] = {0};
    static const int r31[] = {0, 2}, r42[] = {0, 1, 3}, r53[] = {0, 1, 3, 4}, r33[] = {0, 1, 2};
    static const int r12[] = {0}, r23[] = {0, 1}, r27[] = {0, 0, 0, 1, 1, 1};
    static const int r58[] = {0, 1, 1, 2, 3, 3, 4};
    static const struct {
        int sh, dh, nrows;
        const int *rows;
    } t[] = {{3, 1, N(r31), r31}, {4, 2, N(r42), r42}, {5, 3, N(r53), r53}, {3, 3, N(r33), r33},
             {1, 2, N(r12), r12}, {2, 3, N(r23), r23}, {2, 7, N(r27), r27}, {5, 8, N(r58), r58}};
    fresh();
    for (int i = 0; i < N(t); i++) {
        Lit l = {.sw = 1,
                 .sh = t[i].sh,
                 .dw = 1,
                 .dh = t[i].dh,
                 .cols = c,
                 .mcols = c,
                 .ncols = N(c),
                 .rows = t[i].rows,
                 .nrows = t[i].nrows,
                 .pattern = PAT_A};
        ASSERT_TRUE(lit_run(f, &l));
    }
    src_free();
}

FOUR(b7)
{
    static const int r[] = {0};
    static const int pre[] = {0}; // one row, so its preload is src[0]
    typedef struct {
        int sw, dw, n;
        int cols[8];
    } ColCase;
    static const ColCase plain[] = {
        {3, 1, 1, {1}},          {4, 2, 2, {0, 2}},
        {7, 4, 4, {0, 2, 4, 6}}, {2, 5, 5, {0, 0, 0, 1, 1}},
        {1, 4, 4, {0, 0, 0, 0}}, {3, 7, 7, {0, 0, 0, 1, 1, 2, 2}},
    };
    static const ColCase mirrored[] = {
        {2, 4, 4, {1, 1, 0, 0}},          {3, 5, 5, {2, 2, 1, 1, 0}},
        {2, 5, 5, {PRE_COL, 1, 1, 0, 0}}, {3, 7, 7, {PRE_COL, 2, 2, 1, 1, 0, 0}},
        {1, 3, 3, {PRE_COL, 0, 0}},
    };
    const ColCase *t = f->mirror ? mirrored : plain;
    int n = f->mirror ? N(mirrored) : N(plain);
    fresh();
    for (int i = 0; i < n; i++) {
        Lit l = {.sw = t[i].sw,
                 .sh = 1,
                 .dw = t[i].dw,
                 .dh = 1,
                 .cols = t[i].cols,
                 .mcols = t[i].cols,
                 .ncols = t[i].n,
                 .rows = r,
                 .nrows = N(r),
                 .pre = pre,
                 .pattern = PAT_A};
        ASSERT_TRUE(lit_run(f, &l));
    }
    src_free();
}

FOUR(b8)
{
    static const int c[] = {0, 2}, m[] = {3, 1}, r[] = {0, 1, 2};
    fresh();
    Lit l = {.sw = 4,
             .sh = 3,
             .dw = 2,
             .dh = 2,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = r,
             .nrows = N(r),
             .stride = 8,
             .block_rows = 6,
             .sx = 1,
             .sy = 2,
             .dst_stride = 11,
             .dx = 3,
             .dy = 2,
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(b9)
{
    static const int c0[] = {0, 2, 4}, m0[] = {4, 2, 0}, r0[] = {0, 1, 3, 4};
    static const int c3[] = {0, 0, 0, 1, 1}, m3[] = {PRE_COL, 1, 1, 0, 0}, r3[] = {0, 1, 1};
    static const int pre3[] = {2, 0, 0}; // the last rows' preload is src[0], colour 0 in pattern B
    fresh();
    Lit l0 = {.sw = 5,
              .sh = 5,
              .dw = 3,
              .dh = 3,
              .cols = c0,
              .mcols = m0,
              .ncols = N(c0),
              .rows = r0,
              .nrows = N(r0),
              .pattern = PAT_B};
    ASSERT_TRUE(lit_run(f, &l0));
    Lit l3 = {.sw = 2,
              .sh = 2,
              .dw = 5,
              .dh = 4,
              .cols = c3,
              .mcols = m3,
              .ncols = N(c3),
              .rows = r3,
              .nrows = N(r3),
              .pre = pre3,
              .pattern = PAT_B};
    ASSERT_TRUE(lit_run(f, &l3));
    src_free();
}

// One case from the model, the whole bitmap's geometry (G's and B10's): the region is the row
// count of CODE_06A5.md plus the guard ring.
static bool model_case(const Fn *f, const uint8_t *src, int stride, int src_rows, int sx, int sy,
                       int sw, int sh, int dw, int dh, int *drawn)
{
    int rows = sh > dh ? dh + 1 : (sh == dh ? dh : dh - 1);
    Region r = {-1, -1, dw, rows, CW};
    region_fill(want, &r);
    model_wrote = false;
    model_scale_any(want + CBASE, src, stride, src_rows, sx, sy, sw, sh, CW, 0, 0, dw, dh,
                    f->mirror, f->transparent);
    Call c = {f, 0, NULL, src, stride, src_rows, sx, sy, sw, sh, canvas + CBASE, CW, 0, 0, dw, dh};
    if (model_wrote) {
        (*drawn)++;
    }
    return check_twice(&c, &r, model_wrote);
}

// §4 B10: every A and B size, each with its guard ring compared.
FOUR(b10)
{
    static const int sizes[][4] = {{5, 5, 3, 3}, {5, 2, 3, 4}, {2, 5, 5, 3}, {2, 2, 5, 4},
                                   {4, 3, 4, 3}, {1, 1, 1, 1}, {1, 1, 4, 3}, {3, 3, 1, 1},
                                   {5, 3, 3, 3}, {4, 5, 4, 3}, {4, 2, 4, 4}, {2, 3, 5, 3},
                                   {1, 2, 1, 7}, {5, 1, 8, 1}};
    int drawn = 0;
    fresh();
    for (int i = 0; i < N(sizes); i++) {
        const uint8_t *src = src_make(sizes[i][0], sizes[i][1], PAT_A);
        ASSERT_TRUE(model_case(f, src, sizes[i][0], sizes[i][1], 0, 0, sizes[i][0], sizes[i][1],
                               sizes[i][2], sizes[i][3], &drawn));
    }
    ASSERT_EQ(N(sizes), drawn);
    src_free();
}

// ------------------------------------------------------------------------- §4 C: GD:PD-43 (AD-5)

// A2's and A3's sizes, with the geometry of the row (0 keeps the tight default).
static bool c_run(const Fn *f, int path, int stride, int block_rows, bool has_rows, int src_rows,
                  int sx, int sy, int pat, const int *p2, const int *p3)
{
    static const int c[] = {0, 0, 0, 1, 1}, m[] = {PRE_COL, 1, 1, 0, 0};
    static const int r2[] = {0, 1, 3, 4}, r3[] = {0, 1, 1};
    Lit l = {.sw = 2,
             .sh = path == 2 ? 5 : 2,
             .dw = 5,
             .dh = path == 2 ? 3 : 4,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = path == 2 ? r2 : r3,
             .nrows = path == 2 ? N(r2) : N(r3),
             .pre = path == 2 ? p2 : p3,
             .stride = stride,
             .block_rows = block_rows,
             .src_rows = src_rows,
             .sx = sx,
             .sy = sy,
             .has_rows = has_rows,
             .pattern = pat};
    return lit_run(f, &l);
}

MIRRORS(c1)
{
    static const int p2[] = {2, 4, 8, 0}, p3[] = {2, 0, 0};
    fresh();
    ASSERT_TRUE(c_run(f, path, 0, 0, false, 0, 0, 0, f->transparent ? PAT_C : PAT_A, p2, p3));
    ASSERT_NE(0, (int)src_block[0]);
    src_free();
}

MIRRORS(c2)
{
    static const int p2[] = {2, 4, 8, 0}, p3[] = {2, 0, 0};
    fresh();
    ASSERT_TRUE(c_run(f, path, 0, 0, false, 0, 0, 0, PAT_B, p2, p3));
    ASSERT_EQ(0, (int)src_block[0]);
    src_free();
}

MIRRORS(c3)
{
    static const int p2[] = {2, 4, 8, 0}, p3[] = {2, 0, 0};
    fresh();
    ASSERT_TRUE(c_run(f, path, 0, 0, false, 0, 0, 0, PAT_A, p2, p3));
    // The first row's preload is the next row's first pixel, the original's byte, not src[0].
    ASSERT_EQ((int)src_block[2], (int)canvas_at(0, 0));
    ASSERT_NE((int)src_block[0], (int)canvas_at(0, 0));
    src_free();
}

MIRRORS(c4)
{
    static const int p2[] = {2, 6, 14, 18}, p3[] = {2, 6, 6};
    fresh();
    ASSERT_TRUE(c_run(f, path, 4, 0, false, 0, 0, 0, PAT_A, p2, p3));
    int last = path == 2 ? 18 : 6;
    int last_y = path == 2 ? 3 : 2;
    ASSERT_NE((int)src_block[0], (int)src_block[last]);
    ASSERT_EQ((int)src_block[last], (int)canvas_at(0, last_y));
    src_free();
}

MIRRORS(c5)
{
    static const int inside2[] = {2, 5, 11, 14}, inside3[] = {2, 5, 5};
    static const int past2[] = {3, 6, 12, 0}, past3[] = {3, 0, 0};
    fresh();
    // Offset stride x rows - 1: the original's byte, the block's last.
    ASSERT_TRUE(c_run(f, path, 3, 0, false, 0, 0, 0, PAT_A, inside2, inside3));
    size_t end = src_bytes - 1;
    int last_y = path == 2 ? 3 : 2;
    ASSERT_EQ((int)src_block[end], (int)canvas_at(0, last_y));
    ASSERT_NE((int)src_block[0], (int)src_block[end]);
    // Offset stride x rows: src[0].
    ASSERT_TRUE(c_run(f, path, 3, 0, false, 0, 1, 0, PAT_A, past2, past3));
    ASSERT_EQ((int)src_block[0], (int)canvas_at(0, last_y));
    src_free();
}

MIRRORS(c6)
{
    static const int p2[] = {2, 4, 8, 0}, p3[] = {2, 0, 0};
    int block = path == 2 ? 7 : 4;
    int rows = path == 2 ? 5 : 2;
    int after = rows * 2; // the byte after the image's last row, inside the block
    fresh();
    ASSERT_TRUE(c_run(f, path, 2, block, true, rows, 0, 0, PAT_A, p2, p3));
    ASSERT_NE((int)src_block[0], (int)src_block[after]);
    src_free();
}

MIRRORS(c7)
{
    static const int p2[] = {2, 4, 8, 0}, p3[] = {2, 0, 0};
    fresh();
    // H3's exact block: the last row's byte right of it is one past the block, and the sanitizer
    // build reports a read of it.
    ASSERT_TRUE(c_run(f, path, 0, 0, false, 0, 0, 0, PAT_A, p2, p3));
    ASSERT_EQ((size_t)(path == 2 ? 10 : 4), src_bytes);
    src_free();
}

MIRRORS(c8)
{
    static const int p2[] = {9, 12, 18, 0}, p3[] = {9, 0, 0};
    int block = path == 2 ? 7 : 4;
    int row_first = path == 2 ? 19 : 10; // the last row's own first pixel
    int last_y = path == 2 ? 3 : 2;
    fresh();
    ASSERT_TRUE(c_run(f, path, 3, block, false, 0, 1, 2, PAT_A, p2, p3));
    ASSERT_EQ((int)src_block[0], (int)canvas_at(0, last_y));
    ASSERT_NE((int)src_block[row_first], (int)canvas_at(0, last_y));
    src_free();
}

MIRRORS(c9)
{
    static const int p2[] = {0, 0, 0, 0}, p3[] = {0, 0, 0};
    fresh();
    ASSERT_TRUE(c_run(f, path, 0, 0, true, 0, 0, 0, PAT_A, p2, p3));
    ASSERT_TRUE(c_run(f, path, 0, 0, true, -1, 0, 0, PAT_A, p2, p3));
    src_free();
}

// C10: PD-43 is the mirrors' only; the others preload the row's own s[0].
static void c10_case(int *utest_result, const Fn *f, int path)
{
    static const int c[] = {0, 0, 0, 1, 1};
    static const int r2[] = {0, 1, 3, 4}, r3[] = {0, 1, 1};
    fresh();
    Lit l = {.sw = 2,
             .sh = path == 2 ? 5 : 2,
             .dw = 5,
             .dh = path == 2 ? 3 : 4,
             .cols = c,
             .mcols = c,
             .ncols = N(c),
             .rows = path == 2 ? r2 : r3,
             .nrows = path == 2 ? N(r2) : N(r3),
             .stride = 3,
             .sx = 1,
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    int last_y = path == 2 ? 3 : 2;
    int last_row = path == 2 ? 4 : 1;
    ASSERT_EQ((int)src_block[last_row * 3 + 1], (int)canvas_at(0, last_y));
    src_free();
}
UTEST(scalers, c10_plain_p2) { c10_case(utest_result, &F_PLAIN, 2); }
UTEST(scalers, c10_plain_p3) { c10_case(utest_result, &F_PLAIN, 3); }
UTEST(scalers, c10_transp_p2) { c10_case(utest_result, &F_TRANSP, 2); }
UTEST(scalers, c10_transp_p3) { c10_case(utest_result, &F_TRANSP, 3); }

MIRRORS(c11)
{
    static const int r2[] = {0, 1, 3, 4}, r3[] = {0, 1, 1};
    static const int pre2[3][4] = {{1, 2, 4, 0}, {2, 4, 8, 0}, {3, 6, 12, 0}};
    static const int pre3[3][3] = {{1, 0, 0}, {2, 0, 0}, {3, 0, 0}};
    static const struct {
        int sw, dw;
        int cols[8];
    } t[] = {
        // Not shown: every column is a source pixel of the row.
        {1, 2, {0, 0}},
        {2, 4, {1, 1, 0, 0}},
        {3, 5, {2, 2, 1, 1, 0}},
        {3, 6, {2, 2, 1, 1, 0, 0}},
        // Shown.
        {1, 3, {PRE_COL, 0, 0}},
        {1, 4, {PRE_COL, 0, 0, 0}},
        {2, 5, {PRE_COL, 1, 1, 0, 0}},
        {3, 7, {PRE_COL, 2, 2, 1, 1, 0, 0}},
    };
    fresh();
    for (int i = 0; i < N(t); i++) {
        Lit l = {.sw = t[i].sw,
                 .sh = path == 2 ? 5 : 2,
                 .dw = t[i].dw,
                 .dh = path == 2 ? 3 : 4,
                 .cols = t[i].cols,
                 .mcols = t[i].cols,
                 .ncols = t[i].dw,
                 .rows = path == 2 ? r2 : r3,
                 .nrows = path == 2 ? N(r2) : N(r3),
                 .pre = path == 2 ? pre2[t[i].sw - 1] : pre3[t[i].sw - 1],
                 .pattern = PAT_A};
        ASSERT_TRUE(lit_run(f, &l));
    }
    src_free();
}

MIRRORS(c12)
{
    static const int c[] = {0, 0, 0, 1, 1}, m[] = {PRE_COL, 1, 1, 0, 0};
    static const int r3[] = {0, 0, 1, 1, 1}, pre3[] = {2, 2, 0, 0, 0};
    static const int r2[] = {0, 1, 3, 4}, pre2[] = {2, 4, 8, 0};
    fresh();
    Lit l = {.sw = 2,
             .sh = path == 2 ? 5 : 2,
             .dw = 5,
             .dh = path == 2 ? 3 : 6,
             .cols = c,
             .mcols = m,
             .ncols = N(c),
             .rows = path == 2 ? r2 : r3,
             .nrows = path == 2 ? N(r2) : N(r3),
             .pre = path == 2 ? pre2 : pre3,
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

// --------------------------------------------------------------------------- §4 D: AD-12 (b)

enum { D_SW, D_SH, D_DW, D_DH };

static void d_case(int *utest_result, const Fn *f, int which, int value)
{
    int sizes[4] = {3, 3, 4, 2};
    Region r = {-1, -1, 5, 4, CW};
    fresh();
    const uint8_t *src = src_make(3, 3, PAT_A);
    sizes[which] = value;
    region_fill(want, &r);
    Call c = {f,           0,           NULL,           src, 3, 3, 0,           0,
              sizes[D_SW], sizes[D_SH], canvas + CBASE, CW,  0, 0, sizes[D_DW], sizes[D_DH]};
    ASSERT_TRUE(check_twice(&c, &r, false));
    src_free();
}

#define D_ROW(id, which, value)                                                                    \
    FOUR(id) { d_case(utest_result, f, which, value); }
D_ROW(d1, D_SW, 0)
D_ROW(d2, D_SW, -1)
D_ROW(d3, D_SH, 0)
D_ROW(d4, D_SH, -1)
D_ROW(d5, D_DW, 0)
D_ROW(d6, D_DW, -1)
D_ROW(d7, D_DH, 0)
D_ROW(d8, D_DH, -1)

// ----------------------------------------------------------------------- §4 E: AD-12 (a), D-4

// 5 x 5 -> 3 x 3: four rows of columns 0, 2, 4 (mirrored 4, 2, 0).
static const int e_cols[] = {0, 2, 4}, e_mcols[] = {4, 2, 0}, e_rows[] = {0, 1, 3, 4};

FOUR(e1)
{
    fresh();
    set_target(canvas + CBASE, 16, 2); // rows 0 and 1: the image's rows 2 and 3 are dropped
    Lit l = {.sw = 5,
             .sh = 5,
             .dw = 3,
             .dh = 3,
             .cols = e_cols,
             .mcols = e_mcols,
             .ncols = 3,
             .rows = e_rows,
             .nrows = 4,
             .dst_stride = 16,
             .pattern = PAT_A,
             .bound = 32};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(e2)
{
    fresh();
    set_target(canvas + CBASE, 16, 6);
    Lit l = {.sw = 5,
             .sh = 5,
             .dw = 3,
             .dh = 3,
             .cols = e_cols,
             .mcols = e_mcols,
             .ncols = 3,
             .rows = e_rows,
             .nrows = 4,
             .dst_stride = 16,
             .dx = 2,
             .dy = -1,
             .pattern = PAT_A,
             .bound = 96};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

FOUR(e3)
{
    fresh();
    set_target(canvas + CBASE, 16, 6);
    Lit l = {.sw = 5,
             .sh = 5,
             .dw = 3,
             .dh = 3,
             .cols = e_cols,
             .mcols = e_mcols,
             .ncols = 3,
             .rows = e_rows,
             .nrows = 4,
             .dst_stride = 16,
             .dx = 14,
             .pattern = PAT_A,
             .bound = 96};
    ASSERT_TRUE(lit_run(f, &l));
    // Column 16 of row y is column 0 of row y + 1.
    uint8_t expect = f->mirror ? src_block[0] : src_block[4];
    ASSERT_EQ((int)expect, (int)canvas[CBASE + 16]);
    src_free();
}

FOUR(e4)
{
    static uint8_t tmem[64];
    uint8_t *bits = tmem + 20;
    fresh();
    // Non-zero around the target, so that an unbounded read cannot pass for AD-12 (a)'s 0.
    memset(tmem, 0x77, sizeof tmem);
    for (int i = 0; i < 24; i++) {
        bits[i] = (uint8_t)(0x20 + i);
    }
    set_target(bits, 6, 4);
    Region r = {-1, -1, 3, 2, CW};
    region_fill(want, &r);
    for (int i = 0; i < 3; i++) {
        // Row 0 comes from source row -1, outside the target: it reads 0.
        if (!f->transparent) {
            want[CBASE + i] = 0;
        }
        want[CBASE + CW + i] = f->mirror ? bits[2 - i] : bits[i];
    }
    Call c = {f, 0, NULL, bits, 6, 4, 0, -1, 3, 2, canvas + CBASE, CW, 0, 0, 3, 2};
    ASSERT_TRUE(check_twice(&c, &r, true));
    for (int i = 0; i < 24; i++) {
        ASSERT_EQ(0x20 + i, (int)bits[i]); // the source target is only read
    }
    src_free();
}

FOUR(e5)
{
    Region r = {-1, -1, 4, 5, CW};
    fresh();
    const uint8_t *src = src_make(5, 5, PAT_A);
    set_target(NULL, 0, 0);
    region_fill(want, &r);
    Call c = {f, 0, NULL, src, 5, 5, 0, 0, 5, 5, NULL, CW, 0, 0, 3, 3};
    ASSERT_TRUE(check_twice(&c, &r, false));
    src_free();
}

FOUR(e6)
{
    static uint8_t tmem[64];
    fresh();
    set_target(tmem + 20, 4, 1);
    Lit l = {.sw = 5,
             .sh = 5,
             .dw = 3,
             .dh = 3,
             .cols = e_cols,
             .mcols = e_mcols,
             .ncols = 3,
             .rows = e_rows,
             .nrows = 4,
             .pattern = PAT_A};
    ASSERT_TRUE(lit_run(f, &l));
    src_free();
}

// ---------------------------------------------------------------------- §4 F: the wrapper

static const RECT CLIP = {0, 0, 19, 9};

// One wrapper case against the model image of the expected arguments, or nothing drawn when ex is
// NULL. The region is the clip with a margin past the rows and columns a clipped image can reach.
static bool f_run(int16_t mode, const uint8_t *src, int stride, int rows, int sw, int sh, int dx,
                  int dy, int dw, int dh, const RECT *clip, const Args *ex)
{
    Region r = {clip->x1 - 2, clip->y1 - 2, clip->x2 + 3, clip->y2 + 4, CW};
    region_fill(want, &r);
    model_wrote = false;
    if (ex != NULL) {
        model_scale_any(want + CBASE, src, stride, rows, ex->sx, ex->sy, ex->sw, ex->sh, CW, ex->dx,
                        ex->dy, ex->dw, ex->dh, (mode & 2) != 0, (mode & 1) != 0);
    }
    Call c = {NULL, mode, clip,           src, stride, rows, 0,  0,
              sw,   sh,   canvas + CBASE, CW,  dx,     dy,   dw, dh};
    return check_twice(&c, &r, ex != NULL);
}

// A row of F's table: an image of sw x sh in pattern A, drawn at (dx, dy) with size (dw, dh) in
// mode, must give the image of the literal arguments.
#define F_ROW(id, mode, sw, sh, dx, dy, dw, dh, ...)                                               \
    UTEST(scalers, id)                                                                             \
    {                                                                                              \
        static const Args ex = {__VA_ARGS__};                                                      \
        fresh();                                                                                   \
        const uint8_t *src = src_make(sw, sh, PAT_A);                                              \
        ASSERT_TRUE(f_run(mode, src, sw, sh, sw, sh, dx, dy, dw, dh, &CLIP, &ex));                 \
        src_free();                                                                                \
    }

F_ROW(f01, 0, 8, 2, -4, 0, 16, 2, 2, 0, 6, 2, 0, 0, 12, 2)
F_ROW(f02, 2, 8, 2, -4, 0, 16, 2, 0, 0, 6, 2, 0, 0, 12, 2)
F_ROW(f03, 0, 8, 2, 12, 0, 16, 2, 0, 0, 4, 2, 12, 0, 8, 2)
F_ROW(f04, 2, 8, 2, 12, 0, 16, 2, 4, 0, 4, 2, 12, 0, 8, 2)
F_ROW(f05, 0, 16, 2, -4, 0, 8, 2, 8, 0, 8, 2, 0, 0, 4, 2)
F_ROW(f06, 2, 16, 2, -4, 0, 8, 2, 0, 0, 8, 2, 0, 0, 4, 2)
F_ROW(f07, 0, 16, 2, 16, 0, 8, 2, 0, 0, 8, 2, 16, 0, 4, 2)
F_ROW(f08, 2, 16, 2, 16, 0, 8, 2, 8, 0, 8, 2, 16, 0, 4, 2)
F_ROW(f09, 0, 2, 8, 0, -4, 2, 16, 0, 2, 2, 6, 0, 0, 2, 11)
F_ROW(f10, 0, 2, 8, 0, 4, 2, 16, 0, 0, 2, 4, 0, 4, 2, 7)
F_ROW(f11, 0, 2, 16, 0, -4, 2, 8, 0, 8, 2, 8, 0, 0, 2, 4)
F_ROW(f12, 0, 2, 16, 0, 6, 2, 8, 0, 0, 2, 6, 0, 6, 2, 3)
F_ROW(f13, 0, 7, 2, -1, 0, 3, 2, 2, 0, 5, 2, 0, 0, 2, 2)
F_ROW(f14, 0, 3, 2, -2, 0, 7, 2, 0, 0, 3, 2, 0, 0, 5, 2)
F_ROW(f15, 0, 2, 12, 0, 0, 2, 12, 0, 0, 2, 11, 0, 0, 2, 11)

// F16: the ends, by pixels written: columns x1..x2 and rows y1..last in every case.
UTEST(scalers, f16)
{
    static const struct {
        int sw, sh, dw, dh, last_row;
    } t[] = {{6, 6, 24, 24, 12}, {40, 40, 20, 20, 12}, {20, 20, 20, 20, 13}};
    static const RECT clip = {5, 5, 14, 12};
    Region r = {3, 3, 17, 16, CW};
    fresh();
    for (int i = 0; i < N(t); i++) {
        const uint8_t *src = src_make(t[i].sw, t[i].sh, PAT_A);
        Call c = {NULL,    0,       &clip,          src, t[i].sw, t[i].sh, 0,       0,
                  t[i].sw, t[i].sh, canvas + CBASE, CW,  0,       0,       t[i].dw, t[i].dh};
        for (int run = 0; run < 2; run++) {
            region_fill(canvas, &r);
            call_run(&c);
            int minx = 1000, maxx = -1000, miny = 1000, maxy = -1000;
            for (int y = r.y0 + 1; y < r.y1; y++) {
                for (int x = r.x0 + 1; x < r.x1; x++) {
                    if (canvas[reg_off(&r, x, y)] != PREFILL) {
                        minx = x < minx ? x : minx;
                        maxx = x > maxx ? x : maxx;
                        miny = y < miny ? y : miny;
                        maxy = y > maxy ? y : maxy;
                    }
                }
            }
            ASSERT_EQ(5, minx);
            ASSERT_EQ(14, maxx); // x2, not one to its right (D-6)
            ASSERT_EQ(5, miny);
            ASSERT_EQ(t[i].last_row, maxy);
        }
    }
    src_free();
}

UTEST(scalers, f17)
{
    static const int t[][6] = {
        {4, 4, 0, 0, 0, 4},  // dst_w 0
        {4, 4, 0, 0, 4, 0},  // dst_h 0
        {4, 4, 21, 0, 4, 4}, // dx = x2 + 2
        {4, 4, 0, 12, 4, 4}, // dy = y2 + 3
        {4, 4, -5, 0, 4, 4}, // dx + dst_w - 1 < x1
        {4, 4, 0, -5, 4, 4}, // dy + dst_h - 1 < y1
    };
    fresh();
    const uint8_t *src = src_make(4, 4, PAT_A);
    for (int i = 0; i < N(t); i++) {
        ASSERT_TRUE(
            f_run(0, src, 4, 4, t[i][0], t[i][1], t[i][2], t[i][3], t[i][4], t[i][5], &CLIP, NULL));
    }
    src_free();
}

UTEST(scalers, f18)
{
    fresh();
    const uint8_t *src = src_make(4, 4, PAT_A);
    ASSERT_TRUE(f_run(0, src, 4, 4, 4, 4, 20, 0, 4, 4, &CLIP, NULL)); // dx = x2 + 1
    const uint8_t *tall = src_make(2, 4, PAT_A);
    ASSERT_TRUE(f_run(0, tall, 2, 4, 2, 2, 0, 11, 2, 4, &CLIP, NULL)); // enlarged, dy = y2 + 2
    ASSERT_TRUE(f_run(0, tall, 2, 4, 2, 4, 0, 10, 2, 2, &CLIP, NULL)); // reduced, dy = y2 + 1
    src_free();
}

UTEST(scalers, f19)
{
    fresh();
    const uint8_t *src = src_make(4, 2, PAT_A);
    static const Args column = {3, 0, 1, 2, 0, 0, 1, 2};
    ASSERT_TRUE(f_run(0, src, 4, 2, 4, 2, -3, 0, 4, 2, &CLIP, &column));
    const uint8_t *tall = src_make(2, 4, PAT_A);
    static const Args row = {0, 3, 2, 1, 0, 0, 2, 1};
    ASSERT_TRUE(f_run(0, tall, 2, 4, 2, 4, 0, -3, 2, 4, &CLIP, &row));
    src_free();
}

UTEST(scalers, f20)
{
    static const int sizes[2][4] = {{5, 5, 3, 3}, {2, 2, 5, 4}};
    fresh();
    for (int16_t mode = 0; mode < 4; mode++) {
        for (int i = 0; i < 2; i++) {
            int sw = sizes[i][0], sh = sizes[i][1], dw = sizes[i][2], dh = sizes[i][3];
            const uint8_t *src = src_make(sw, sh, (mode & 1) != 0 ? PAT_B : PAT_A);
            Args ex = {0, 0, sw, sh, 0, 0, dw, dh};
            ASSERT_TRUE(f_run(mode, src, sw, sh, sw, sh, 0, 0, dw, dh, &CLIP, &ex));
        }
    }
    const uint8_t *src = src_make(5, 5, PAT_A);
    ASSERT_TRUE(f_run(4, src, 5, 5, 5, 5, 0, 0, 3, 3, &CLIP, NULL));
    ASSERT_TRUE(f_run(-1, src, 5, 5, 5, 5, 0, 0, 3, 3, &CLIP, NULL));
    src_free();
}

UTEST(scalers, f21)
{
    static const RECT clip = {2, 2, 10, 10};
    static const int16_t modes[2] = {0, 3};
    static const int t[][4] = {{0, 4, 8, 8},  {-1, 4, 8, 8}, {4, 0, 8, 8},
                               {4, -1, 8, 8}, {4, 4, -1, 8}, {4, 4, 8, -1}};
    fresh();
    const uint8_t *src = src_make(4, 4, PAT_A);
    for (int m = 0; m < 2; m++) {
        for (int i = 0; i < N(t); i++) {
            ASSERT_TRUE(
                f_run(modes[m], src, 4, 4, t[i][0], t[i][1], 0, 0, t[i][2], t[i][3], &clip, NULL));
        }
    }
    src_free();
}

// F22: 32-bit compares would draw, at x 0 or x 32,760 (the canvas holds both), so the whole canvas
// stays compared.
static bool whole_unchanged(void)
{
    for (size_t i = 0; i < CBYTES; i++) {
        if (canvas[i] != PREFILL) {
            fprintf(stderr, "canvas byte %zu changed\n", i);
            return false;
        }
    }
    return true;
}

UTEST(scalers, f22)
{
    static const RECT x2_wraps = {0, 0, 32767, 9};
    static const RECT y2_wraps = {0, 0, 19, 32766};
    static const RECT right_sum = {0, 0, 32766, 9};
    fresh();
    const uint8_t *src = src_make(4, 2, PAT_A);
    Call a = {NULL, 0, &x2_wraps, src, 4, 2, 0, 0, 4, 2, canvas + CBASE, CW, 0, 0, 4, 2};
    Call b = {NULL, 0, &y2_wraps, src, 4, 2, 0, 0, 4, 2, canvas + CBASE, CW, 0, 0, 4, 2};
    Call c = {NULL, 0, &right_sum, src, 4, 2, 0, 0, 4, 2, canvas + CBASE, CW, 32760, 0, 10, 2};
    const Call *calls[3] = {&a, &b, &c};
    for (int i = 0; i < 3; i++) {
        for (int run = 0; run < 2; run++) {
            memset(canvas, PREFILL, sizeof canvas);
            call_run(calls[i]);
            ASSERT_TRUE(whole_unchanged());
        }
    }
    src_free();
}

// F23: src_rows reaches the mirrored scalers through the wrapper: the last row's first pixel shows
// src[0] with the row ending at the image's edge, and the byte right of it when it ends inside.
UTEST(scalers, f23)
{
    static const RECT right_clip = {0, 0, 7, 9};
    fresh();
    for (int16_t mode = 2; mode <= 3; mode++) {
        const uint8_t *narrow = src_make(2, 3, PAT_A);
        static const Args no_cut = {0, 0, 2, 3, 0, 0, 5, 3};
        ASSERT_TRUE(f_run(mode, narrow, 2, 3, 2, 3, 0, 0, 5, 3, &CLIP, &no_cut));
        ASSERT_EQ((int)src_block[0], (int)canvas_at(0, 2));

        const uint8_t *wide = src_make(4, 3, PAT_A);
        static const Args right = {1, 0, 3, 3, 0, 0, 8, 3};
        ASSERT_TRUE(f_run(mode, wide, 4, 3, 4, 3, 0, 0, 12, 3, &right_clip, &right));
        ASSERT_EQ((int)src_block[0], (int)canvas_at(0, 2));

        static const Args left = {0, 0, 3, 3, 0, 0, 8, 3};
        ASSERT_TRUE(f_run(mode, wide, 4, 3, 4, 3, -4, 0, 12, 3, &CLIP, &left));
        ASSERT_EQ((int)src_block[2 * 4 + 3], (int)canvas_at(0, 2));
        ASSERT_NE((int)src_block[0], (int)src_block[2 * 4 + 3]);
    }
    src_free();
}

// F24: the model sweep; each case equals model_clipped's arguments' image, twice.
UTEST(scalers, f24)
{
    static const int s_sizes[] = {1, 2, 5, 8, 13}, d_sizes[] = {1, 2, 3, 7, 13, 26};
    static const RECT clip = {20, 10, 60, 40};
    Region r = {18, 8, 63, 44, CW};
    int drawn = 0;
    fresh();
    for (int16_t mode = 0; mode < 4; mode++) {
        for (int a = 0; a < N(s_sizes); a++) {
            for (int b = 0; b < N(s_sizes); b++) {
                int sw = s_sizes[a], sh = s_sizes[b];
                const uint8_t *src = src_make(sw, sh, (mode & 1) != 0 ? PAT_B : PAT_A);
                for (int c = 0; c < N(d_sizes); c++) {
                    for (int d = 0; d < N(d_sizes); d++) {
                        int dw = d_sizes[c], dh = d_sizes[d];
                        int xs[] = {20 - dw + 1, 19, 20, 59, 60, 61, 62};
                        int ys[] = {10 - dh + 1, 9, 10, 39, 40, 41, 42, 43};
                        for (int xi = 0; xi < N(xs); xi++) {
                            for (int yi = 0; yi < N(ys); yi++) {
                                Args ex;
                                region_fill(want, &r);
                                model_wrote = false;
                                if (model_clipped(mode, 0, 0, (int16_t)sw, (int16_t)sh,
                                                  (int16_t)xs[xi], (int16_t)ys[yi], (int16_t)dw,
                                                  (int16_t)dh, &clip, &ex)) {
                                    model_scale_any(want + CBASE, src, sw, sh, ex.sx, ex.sy, ex.sw,
                                                    ex.sh, CW, ex.dx, ex.dy, ex.dw, ex.dh,
                                                    (mode & 2) != 0, (mode & 1) != 0);
                                }
                                Call call = {
                                    NULL, mode, &clip,          src, sw,     sh,     0,  0,
                                    sw,   sh,   canvas + CBASE, CW,  xs[xi], ys[yi], dw, dh};
                                ASSERT_TRUE(check_twice(&call, &r, model_wrote));
                                if (model_wrote) {
                                    drawn++;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    ASSERT_GT(drawn, 0);
    src_free();
}

// ------------------------------------------------------------------------- §4 G: model sweeps

FOUR(g1)
{
    int drawn = 0;
    fresh();
    for (int p = PAT_A; p <= PAT_B; p++) {
        for (int sw = 1; sw <= 12; sw++) {
            for (int sh = 1; sh <= 12; sh++) {
                const uint8_t *src = src_make(sw, sh, p);
                for (int dw = 1; dw <= 24; dw++) {
                    for (int dh = 1; dh <= 24; dh++) {
                        ASSERT_TRUE(model_case(f, src, sw, sh, 0, 0, sw, sh, dw, dh, &drawn));
                    }
                }
            }
        }
    }
    ASSERT_GT(drawn, 0);
    src_free();
}

FOUR(g2)
{
    static const int h[2][2] = {{3, 2}, {2, 3}};
    int drawn = 0;
    fresh();
    for (int p = PAT_A; p <= PAT_B; p++) {
        for (int k = 0; k < 2; k++) {
            for (int sw = 1; sw <= 119; sw++) {
                const uint8_t *src = src_make(sw, h[k][0], p);
                for (int dw = 1; dw <= 239; dw++) {
                    ASSERT_TRUE(
                        model_case(f, src, sw, h[k][0], 0, 0, sw, h[k][0], dw, h[k][1], &drawn));
                }
            }
        }
    }
    ASSERT_GT(drawn, 0);
    src_free();
}

FOUR(g3)
{
    static const int w[2][2] = {{3, 2}, {2, 3}};
    int drawn = 0;
    fresh();
    for (int p = PAT_A; p <= PAT_B; p++) {
        for (int k = 0; k < 2; k++) {
            for (int sh = 1; sh <= 119; sh++) {
                const uint8_t *src = src_make(w[k][0], sh, p);
                for (int dh = 1; dh <= 239; dh++) {
                    ASSERT_TRUE(
                        model_case(f, src, w[k][0], sh, 0, 0, w[k][0], sh, w[k][1], dh, &drawn));
                }
            }
        }
    }
    ASSERT_GT(drawn, 0);
    src_free();
}

FOUR(g4)
{
    int drawn = 0;
    fresh();
    for (int sw = 1; sw <= 12; sw++) {
        for (int sh = 1; sh <= 12; sh++) {
            const uint8_t *src = src_make(sw + 3, sh + 2, PAT_A);
            for (int dw = 1; dw <= 24; dw++) {
                for (int dh = 1; dh <= 24; dh++) {
                    ASSERT_TRUE(model_case(f, src, sw + 3, sh + 2, 1, 1, sw, sh, dw, dh, &drawn));
                }
            }
        }
    }
    ASSERT_GT(drawn, 0);
    src_free();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

UTEST_MAIN()
