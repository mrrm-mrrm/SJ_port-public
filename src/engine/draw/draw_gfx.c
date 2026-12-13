// [DR-1.0.1 #68] engine/draw's drawing primitives over the drawing target (TA-1.0.1.3 §4.1-§4.3,
// AD-12 (a)-(c); coding plan CP_68 D-1 to D-6, D-8): colour, pixel, line, span, rectangle, blits,
// areas, gfx_get_pixel, gfx_scroll_area, layers and the screen-update pair, from SJ_decomp's
// reference C and exported C. Every byte into or out of the target goes through
// draw_internal.h's bound (AD-12 (a)). The gfx_* and layer functions are the original's platform
// layer, so they carry no SJ_TRACE_FN (TA-1.0.1.3 §4.1); screen_update_begin and _end are game
// layer.
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The original's error codes and block names (gfx_layer.c).
enum {
    LAYER_ERROR_RECORD = 0x147,
    LAYER_ERROR_PIXELS = 0x14B,
};

uint16_t g_gfx_color;

// D-8: the image's value (GLOBALS.tsv's init: no, so 0).
void draw_gfx_reset(void) { g_gfx_color = 0; }

// Original: SJ gfx_set_color (CODE_0614:0000).
void gfx_set_color(int16_t color) { g_gfx_color = (uint16_t)color; }

// Bitmap coordinates: no margins, no clipping (AD-12 (a)'s bound). Original: SJ gfx_put_pixel
// (CODE_0614:000B).
void gfx_put_pixel(int16_t x, int16_t y)
{
    draw_target_put((int64_t)y * g_gfx_target_stride + x, (uint8_t)g_gfx_color);
}

static void swap_s16(int16_t *a, int16_t *b)
{
    int16_t t = *a;
    *a = *b;
    *b = t;
}

// D-3, after the disassembly (work/xmatch/disasm_sj.txt, 1667a-16836), which CODE_065F.md's
// reference C matches for coordinate differences within +-32,767: the swap test is the sign of the
// 16-bit x2 - x1, a vertical line starts at the signed minimum, the error term and deltas are
// 16-bit, the counts are uint16_t run as do ... while (--n) (the LOOP, so 0 is 65,536), and the
// pixels step a running offset (+1 along x, +-stride along y), as the asm's address does.
// Original: SJ gfx_line (CODE_065F:000A).
void gfx_line(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint8_t color = (uint8_t)g_gfx_color;
    int64_t stride = g_gfx_target_stride;
    int16_t dx = draw_wrap16((int32_t)x2 - x1);
    if (dx == 0) {
        int16_t y = y1 < y2 ? y1 : y2;
        uint16_t n = (uint16_t)((y1 < y2 ? (int32_t)y2 - y1 : (int32_t)y1 - y2) + 1);
        int64_t off = (int64_t)y * stride + x1;
        do {
            draw_target_put(off, color);
            off += stride;
        } while (--n);
        return;
    }
    if (dx < 0) {
        dx = draw_wrap16(-(int32_t)dx);
        swap_s16(&x1, &x2);
        swap_s16(&y1, &y2);
    }
    int16_t dy = draw_wrap16((int32_t)y2 - y1);
    int64_t off = (int64_t)y1 * stride + x1;
    if (dy == 0) {
        draw_target_fill(off, (uint16_t)(dx + 1), color);
        return;
    }
    int64_t ystep = stride;
    if (dy < 0) {
        dy = draw_wrap16(-(int32_t)dy);
        ystep = -stride;
    }
    bool xmajor = dy <= dx;
    int16_t major = xmajor ? dx : dy;
    int16_t minor = xmajor ? dy : dx;
    int16_t err_inc = draw_wrap16((int32_t)minor * 2);
    int16_t err = draw_wrap16((int32_t)err_inc - major);
    int16_t err_dec = draw_wrap16((int32_t)err - major);
    uint16_t n = (uint16_t)(major + 1);
    do {
        draw_target_put(off, color);
        off += xmajor ? 1 : ystep;
        if (err < 0) {
            err = draw_wrap16((int32_t)err + err_inc);
        } else {
            err = draw_wrap16((int32_t)err + err_dec);
            off += xmajor ? ystep : 1;
        }
    } while (--n);
}

// CODE_065F.md's reference C. Original: SJ gfx_hline (CODE_065F:01C7).
void gfx_hline(int16_t x1, int16_t x2, int16_t y)
{
    if (x1 > x2) {
        swap_s16(&x1, &x2);
    }
    if (y < 0 || y > g_gfx_target_max_y) {
        return;
    }
    if (x1 < 0) {
        x1 = 0;
    }
    if (x2 > g_gfx_target_max_x) {
        x2 = g_gfx_target_max_x;
    }
    if (x1 > g_gfx_target_max_x || x2 < 0) {
        return;
    }
    int64_t off = (int64_t)draw_wrap16((int32_t)y + g_gfx_target_origin_y) * g_gfx_target_stride +
                  x1 + g_gfx_target_origin_x;
    draw_target_fill(off, (int64_t)x2 - x1 + 1, (uint8_t)g_gfx_color);
}

// CODE_0614.md's reference C, with its 16-bit count and wrapping y (y2 < y1 runs 65,536 +
// (y2 - y1 + 1) rows) and its double margin. Original: SJ gfx_fill_rect (CODE_0614:0042).
void gfx_fill_rect(const RECT *r)
{
    int16_t x1 = draw_wrap16((int32_t)r->x1 + g_gfx_target_origin_x);
    int16_t x2 = draw_wrap16((int32_t)r->x2 + g_gfx_target_origin_x);
    int16_t y = draw_wrap16((int32_t)r->y1 + g_gfx_target_origin_y);
    uint16_t n = (uint16_t)((int32_t)r->y2 - r->y1 + 1);
    do {
        gfx_hline(x1, x2, y);
        y = draw_wrap16((int32_t)y + 1);
    } while (--n);
}

// D-4: AD-12 (b): a size of 0 or less returns at once. Row loops, forward, byte by byte (no caller
// in CODE_0689.md's list overlaps, so the original's word moves make no difference). The row
// offset is the unsigned product of gfx_blit.c; a bitmap pointer-equal to the target is bounded
// (AD-12 (a)), any other is the caller's to stay inside.
static void blit_rows(const uint8_t *src, int16_t sx, int16_t sy, int16_t src_stride, uint8_t *dst,
                      int16_t dx, int16_t dy, int16_t dst_stride, int16_t width, int16_t height,
                      bool keyed, uint8_t key)
{
    if (width <= 0 || height <= 0) {
        return;
    }
    bool src_target = src == g_gfx_target_bits;
    bool dst_target = dst == g_gfx_target_bits;
    int64_t s = (int64_t)(uint16_t)sy * (uint16_t)src_stride + sx;
    int64_t d = (int64_t)(uint16_t)dy * (uint16_t)dst_stride + dx;
    for (int32_t j = 0; j < height; j++) {
        for (int32_t i = 0; i < width; i++) {
            uint8_t b = src_target ? draw_target_get(s + i) : src[s + i];
            if (keyed && b == key) {
                continue;
            }
            if (dst_target) {
                draw_target_put(d + i, b);
            } else {
                dst[d + i] = b;
            }
        }
        s += src_stride;
        d += dst_stride;
    }
}

// Original: SJ gfx_blit (CODE_0689:0000).
void gfx_blit(const uint8_t *src, int16_t sx, int16_t sy, int16_t src_stride, uint8_t *dst,
              int16_t dx, int16_t dy, int16_t dst_stride, int16_t width, int16_t height)
{
    blit_rows(src, sx, sy, src_stride, dst, dx, dy, dst_stride, width, height, false, 0);
}

// Original: SJ gfx_blit_transparent (CODE_0689:00DF).
void gfx_blit_transparent(const uint8_t *src, int16_t sx, int16_t sy, int16_t src_stride,
                          uint8_t *dst, int16_t dx, int16_t dy, int16_t dst_stride, int16_t width,
                          int16_t height, int16_t key)
{
    blit_rows(src, sx, sy, src_stride, dst, dx, dy, dst_stride, width, height, true, (uint8_t)key);
}

// D-5 for the three areas: w = (uint16_t)(x2 - x1 + 1) bytes per row (0 draws nothing in the row)
// and a do ... while over (uint16_t)(y2 - y1 + 1) rows (0 is 65,536), as gfx_area.c, each byte
// through the bound.
// Original: SJ gfx_get_area (CODE_1519:0007).
void gfx_get_area(uint8_t *buf, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint16_t w = (uint16_t)((int32_t)x2 - x1 + 1);
    uint16_t rows = (uint16_t)((int32_t)y2 - y1 + 1);
    int64_t off = (int64_t)y1 * g_gfx_target_stride + x1;
    size_t k = 0;
    do {
        for (int32_t i = 0; i < w; i++) {
            buf[k++] = draw_target_get(off + i);
        }
        off += g_gfx_target_stride;
    } while (--rows);
}

// Original: SJ gfx_put_area (CODE_1519:0063).
void gfx_put_area(const uint8_t *buf, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint16_t w = (uint16_t)((int32_t)x2 - x1 + 1);
    uint16_t rows = (uint16_t)((int32_t)y2 - y1 + 1);
    int64_t off = (int64_t)y1 * g_gfx_target_stride + x1;
    size_t k = 0;
    do {
        for (int32_t i = 0; i < w; i++) {
            draw_target_put(off + i, buf[k++]);
        }
        off += g_gfx_target_stride;
    } while (--rows);
}

// Original: SJ gfx_fill_area (CODE_1519:00BF).
void gfx_fill_area(int16_t color, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint16_t w = (uint16_t)((int32_t)x2 - x1 + 1);
    uint16_t rows = (uint16_t)((int32_t)y2 - y1 + 1);
    int64_t off = (int64_t)y1 * g_gfx_target_stride + x1;
    do {
        for (int32_t i = 0; i < w; i++) {
            draw_target_put(off + i, (uint8_t)color);
        }
        off += g_gfx_target_stride;
    } while (--rows);
}

// D-5: y x stride + x, no origin. Original: SJ gfx_get_pixel (CODE_0F02:0613).
int16_t gfx_get_pixel(int16_t x, int16_t y)
{
    return draw_target_get((int64_t)y * g_gfx_target_stride + x);
}

// D-5, as gui.c: a row loop of (uint16_t)(h +- dy), forward byte copy (Borland's memcpy) through
// the bound, then gfx_fill_area(0, ...) over |dy| + 1 rows (dy = 0 clears row y2). Original: SJ
// gfx_scroll_area (CODE_0F02:062F).
void gfx_scroll_area(int16_t dy, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint16_t n = (uint16_t)((int32_t)x2 - x1 + 1);
    int32_t h = (int32_t)y2 - y1 + 1;
    int64_t stride = g_gfx_target_stride;
    int64_t dst;
    int64_t src;
    int64_t step;
    uint16_t rows;
    if (dy < 1) {
        dst = (int64_t)y1 * stride + x1;
        src = (int64_t)draw_wrap16((int32_t)y1 - dy) * stride + x1;
        step = stride;
        rows = (uint16_t)(h + dy);
    } else {
        src = (int64_t)draw_wrap16((int32_t)y2 - dy) * stride + x1;
        dst = (int64_t)y2 * stride + x1;
        step = -stride;
        rows = (uint16_t)(h - dy);
    }
    for (uint32_t row = 0; row < rows; row++) {
        for (int32_t i = 0; i < n; i++) {
            draw_target_put(dst + i, draw_target_get(src + i));
        }
        dst += step;
        src += step;
    }
    if (dy < 1) {
        gfx_fill_area(0, x1, draw_wrap16((int32_t)y2 + dy), x2, y2);
    } else {
        gfx_fill_area(0, x1, y1, x2, draw_wrap16((int32_t)y1 + dy));
    }
}

// D-6: the rows size holds, shared by save and restore: 0 unless w > 0 and h > 0, else
// min(h, size / w); a partial row is not copied.
static int32_t layer_rows(int16_t w, int16_t h, uint32_t size)
{
    if (w <= 0 || h <= 0) {
        return 0;
    }
    uint32_t held = size / (uint32_t)w;
    return held < (uint32_t)h ? (int32_t)held : h;
}

// D-6, AD-12 (c): width and height wrapped to 16 bits; a NULL layer gets its record and a w x h
// buffer in 32 bits (error_exit 147h, 14Bh; size 0 when w or h <= 0, so the buffer's mem_alloc
// gives NULL as the original's farmalloc(0) did). The rectangle, width and height are written for
// a passed-in layer too; pixels and size stay the caller's. Original: SJ gfx_layer_save
// (CODE_0B7A:0006).
GFX_LAYER *gfx_layer_save(int16_t x1, int16_t y1, int16_t x2, int16_t y2, GFX_LAYER *layer)
{
    int16_t w = draw_wrap16((int32_t)x2 - x1 + 1);
    int16_t h = draw_wrap16((int32_t)y2 - y1 + 1);
    if (layer == NULL) {
        layer = mem_alloc("layer", (uint32_t)sizeof(GFX_LAYER));
        if (layer == NULL) {
            error_exit(LAYER_ERROR_RECORD);
        }
        layer->size = w > 0 && h > 0 ? (uint32_t)w * (uint32_t)h : 0;
        layer->pixels = mem_alloc("l buff", layer->size);
        if (layer->pixels == NULL) {
            error_exit(LAYER_ERROR_PIXELS);
        }
    }
    layer->r = (RECT){x1, y1, x2, y2};
    layer->width = w;
    layer->height = h;
    int32_t rows = layer_rows(w, h, layer->size);
    int64_t stride = g_gfx_target_stride;
    for (int32_t j = 0; j < rows; j++) {
        int64_t off = ((int64_t)y1 + j) * stride + x1;
        for (int32_t i = 0; i < w; i++) {
            layer->pixels[(size_t)j * (size_t)w + (size_t)i] = draw_target_get(off + i);
        }
    }
    return layer;
}

// D-6: the rows size holds, into the current target. Original: SJ gfx_layer_restore
// (CODE_0B7A:0128).
void gfx_layer_restore(const GFX_LAYER *layer)
{
    int32_t rows = layer_rows(layer->width, layer->height, layer->size);
    int64_t stride = g_gfx_target_stride;
    for (int32_t j = 0; j < rows; j++) {
        int64_t off = ((int64_t)layer->r.y1 + j) * stride + layer->r.x1;
        for (int32_t i = 0; i < layer->width; i++) {
            draw_target_put(off + i, layer->pixels[(size_t)j * (size_t)layer->width + (size_t)i]);
        }
    }
}

// D-6, AD-12 (c): NULL does nothing. Original: SJ gfx_layer_free (CODE_0B7A:0196).
void gfx_layer_free(GFX_LAYER *layer)
{
    if (layer == NULL) {
        return;
    }
    mem_free(layer->pixels, NULL);
    mem_free(layer, NULL);
}

// D-8: AD-18 (a) (TA-1.0.1.1): the erase restore only with a current buffer that has an erase
// buffer (the original read through the null pointer). Original: SJ screen_update_begin
// (CODE_058B:04DC).
void screen_update_begin(void)
{
    SJ_TRACE_FN();
    mouse_cursor_erase();
    if (g_drawbuf_current != NULL && g_drawbuf_current->erase_buf != NULL) {
        drawbuf_erase_restore();
    }
}

// D-8. Original: SJ screen_update_end (CODE_058B:04CD).
void screen_update_end(void)
{
    SJ_TRACE_FN();
    mouse_cursor_draw();
    drawbuf_present();
}
