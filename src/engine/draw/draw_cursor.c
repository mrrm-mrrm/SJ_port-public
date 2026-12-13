// [DR-1.0.1 #40] engine/draw's software cursor (TA-1.0.1.1 §4.5 Cursor, row I3, AD-1, AD-5,
// AD-18; coding plan CP_40 D-5): SJ_decomp src/common/mouse.c's drawing functions over
// engine/input's mouse state, with the INT 33h driver as host (host_mouse_present,
// host_warp_mouse), the 400-byte save buffer static, gfx_get_area and gfx_put_area (C3's) as copies
// of their own, every function doing nothing while g_mouse_present is 0, and AD-18's clip of the
// draw to the target's four edges and the save buffer. mouse_event_handler's work is engine/input's
// (input_pump); the driver's state behind g_mouse_lock has no counterpart.
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/input/input.h"
#include "host/host.h"

#include <stdint.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The save buffer's size (mouse.c: mem_alloc(str_mouse_save,400,0)), the transparent colour, the
// default arrow's size (g_mouse_default_cursor = {9, 0xB, ...}).
enum {
    MOUSE_SAVE_BYTES = 400,
    MOUSE_TRANSPARENT = 0xFF,
    MOUSE_ARROW_W = 9,
    MOUSE_ARROW_H = 11,
};

// The cursor descriptor (the original's MOUSE_CURSOR): width, height, the pixels.
typedef struct MOUSE_CURSOR {
    int16_t width, height;
    const uint8_t *bits;
} MOUSE_CURSOR;

// ORACLE BEGIN: the default arrow, 9 x 11 (outline 0, fill 0Fh, FFh transparent), checked by
// tmp/oracle/cp40/check_draw.py (V3c) against mouse.c and MOUSE0.BIN.
static const uint8_t g_mouse_default_cursor_bits[99] = {
    0,    0,    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0,    0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,  0,    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,
    0xF,  0,    0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0,    0xFF, 0xFF, 0xFF,
    0,    0xF,  0xF,  0xF,  0xF,  0xF,  0,    0xFF, 0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0xF,
    0xF,  0,    0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0xF,  0xF,  0xF,  0,    0,    0xF,  0xF,
    0,    0xF,  0xF,  0,    0,    0,    0,    0,    0,    0,    0,    0xF,  0xF,  0,    0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0,    0,    0xFF};
// ORACLE END

// The original's private state, by its names (mouse.c): the descriptor that g_mouse_cursor points
// to (mouse_set_cursor writes into it), the save-under's flag, rectangle (bitmap coordinates,
// inclusive) and buffer.
static MOUSE_CURSOR g_mouse_default_cursor = {MOUSE_ARROW_W, MOUSE_ARROW_H,
                                              g_mouse_default_cursor_bits};
static MOUSE_CURSOR *g_mouse_cursor = &g_mouse_default_cursor;
static uint8_t g_mouse_save_valid;
static RECT g_mouse_save_rect;
static uint8_t g_mouse_save_buf[MOUSE_SAVE_BYTES];

// D-5: g_mouse_present from host; with a mouse, hidden (count 1), at (0, 0) with Windows' pointer
// there, the save buffer FFh. The driver's ranges and handler are host's and engine/input's.
// Original: SJ mouse_init (CODE_0AC5:031A).
void mouse_init(void)
{
    g_mouse_present = host_mouse_present() ? 0xFFFFu : 0u;
    if (g_mouse_present != 0) {
        g_mouse_hide_count = 1;
        g_mouse_x = 0;
        g_mouse_y = 0;
        host_warp_mouse(0, 0);
        memset(g_mouse_save_buf, 0xFF, sizeof g_mouse_save_buf);
    }
}

// D-5: the MSH image as loaded: width LE16 at +4, height at +6, pixels from +9, into the
// descriptor (the arrow is lost until draw_reset). Original: SJ mouse_set_cursor (CODE_0AC5:0028).
void mouse_set_cursor(const uint8_t *shape)
{
    if (g_mouse_present == 0) {
        return;
    }
    g_mouse_cursor->width = draw_s16((uint16_t)(shape[4] | shape[5] << 8));
    g_mouse_cursor->height = draw_s16((uint16_t)(shape[6] | shape[7] << 8));
    g_mouse_cursor->bits = shape + 9;
}

// D-5: a drawn cursor's saved pixels back into the target, its rectangle marked. AD-18 (a): no
// current buffer or no target bitmap → nothing. Original: SJ mouse_cursor_erase (CODE_0AC5:006B).
void mouse_cursor_erase(void)
{
    if (g_mouse_present == 0 || g_mouse_save_valid == 0 || g_drawbuf_current == NULL ||
        g_gfx_target_bits == NULL) {
        return;
    }
    g_mouse_save_valid = 0;
    const RECT *s = &g_mouse_save_rect;
    int32_t w = (int32_t)s->x2 - s->x1 + 1;
    for (int32_t j = s->y1; j <= s->y2; j++) {
        memcpy(g_gfx_target_bits + j * g_gfx_target_stride + s->x1,
               g_mouse_save_buf + (j - s->y1) * w, (size_t)w);
    }
    drawbuf_mark_dirty(&g_mouse_save_rect);
}

// D-5 (TA-1.0.1.1 §4.5 Cursor, amended by CP_40 S0; AD-18): a drawn cursor erased first; then,
// shown, active, with a current buffer and a target bitmap: the cursor at (x, y) =
// (g_mouse_x - pos.x, g_mouse_y - pos.y), nothing when x > max_x or y > max_y; w and h cut at the
// right and bottom edges; nothing for w or h of 0 or less (AD-18 (g)); the save rectangle
// S = (x, y, x + w, y + h), one beyond the drawn pixels as the original's, clipped to the target
// and, beyond 400 bytes, to the rows that fit; S saved and marked; each opaque pixel (i, j) of the
// w x h part drawn at (x + i, y + j) inside S. Original: SJ mouse_cursor_draw (CODE_0AC5:00B6).
void mouse_cursor_draw(void)
{
    if (g_mouse_present == 0) {
        return;
    }
    if (g_mouse_save_valid != 0) {
        mouse_cursor_erase();
    }
    if (g_mouse_hide_count != 0 || g_mouse_activity == 0 || g_drawbuf_current == NULL ||
        g_gfx_target_bits == NULL) {
        return;
    }
    const MOUSE_CURSOR *c = g_mouse_cursor;
    int32_t x = (int32_t)g_mouse_x - g_drawbuf_current->pos.x;
    int32_t y = (int32_t)g_mouse_y - g_drawbuf_current->pos.y;
    if (x > g_gfx_target_max_x || y > g_gfx_target_max_y) {
        return;
    }
    int32_t w = c->width;
    int32_t h = c->height;
    if (x + w > g_gfx_target_max_x) {
        w = g_gfx_target_max_x - x + 1;
    }
    if (y + h > g_gfx_target_max_y) {
        h = g_gfx_target_max_y - y + 1;
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    int32_t sx1 = x < 0 ? 0 : x;
    int32_t sy1 = y < 0 ? 0 : y;
    int32_t sx2 = x + w > g_gfx_target_max_x ? g_gfx_target_max_x : x + w;
    int32_t sy2 = y + h > g_gfx_target_max_y ? g_gfx_target_max_y : y + h;
    if (sx2 < sx1 || sy2 < sy1) {
        return;
    }
    int32_t sw = sx2 - sx1 + 1;
    if (sw * (sy2 - sy1 + 1) > MOUSE_SAVE_BYTES) {
        sy2 = sy1 + MOUSE_SAVE_BYTES / sw - 1;
        if (sy2 < sy1) {
            return;
        }
    }
    for (int32_t j = sy1; j <= sy2; j++) {
        memcpy(g_mouse_save_buf + (j - sy1) * sw, g_gfx_target_bits + j * g_gfx_target_stride + sx1,
               (size_t)sw);
    }
    g_mouse_save_rect = (RECT){(int16_t)sx1, (int16_t)sy1, (int16_t)sx2, (int16_t)sy2};
    g_mouse_save_valid = 1;
    drawbuf_mark_dirty(&g_mouse_save_rect);
    for (int32_t j = 0; j < h; j++) {
        if (y + j < sy1 || y + j > sy2) {
            continue;
        }
        for (int32_t i = 0; i < w; i++) {
            uint8_t p = c->bits[j * c->width + i];
            if (x + i >= sx1 && x + i <= sx2 && p != MOUSE_TRANSPARENT) {
                g_gfx_target_bits[(y + j) * g_gfx_target_stride + x + i] = p;
            }
        }
    }
}

// D-5: count + 1 on 16 bits; the hide that leaves it below 2 (unsigned, as the original) erases.
// Original: SJ mouse_hide (CODE_0AC5:0445).
void mouse_hide(void)
{
    if (g_mouse_present == 0) {
        return;
    }
    uint16_t count = (uint16_t)((uint16_t)g_mouse_hide_count + 1u);
    g_mouse_hide_count = draw_s16(count);
    if (count < 2) {
        mouse_cursor_erase();
    }
}

// D-5: count 0 → nothing; count - 1; reaching 0: activity 1 and the cursor drawn. Original: SJ
// mouse_show (CODE_0AC5:0468).
void mouse_show(void)
{
    if (g_mouse_present == 0 || g_mouse_hide_count == 0) {
        return;
    }
    g_mouse_hide_count = draw_s16((uint16_t)((uint16_t)g_mouse_hide_count - 1u));
    if (g_mouse_hide_count != 0) {
        return;
    }
    g_mouse_activity = 1;
    mouse_cursor_draw();
}

// D-5: hidden, set, Windows' pointer warped there, shown. Original: SJ mouse_set_position
// (CODE_0AC5:0503).
void mouse_set_position(int16_t x, int16_t y)
{
    if (g_mouse_present == 0) {
        return;
    }
    mouse_hide();
    g_mouse_x = x;
    g_mouse_y = y;
    host_warp_mouse(x, y);
    mouse_show();
}

// D-6: the descriptor back to the arrow, no saved cursor.
void draw_cursor_reset(void)
{
    g_mouse_default_cursor =
        (MOUSE_CURSOR){MOUSE_ARROW_W, MOUSE_ARROW_H, g_mouse_default_cursor_bits};
    g_mouse_cursor = &g_mouse_default_cursor;
    g_mouse_save_valid = 0;
    g_mouse_save_rect = (RECT){0, 0, 0, 0};
}

// D-7: the private state for draw_test_cursor.
void draw_cursor_peek(DrawTestCursor *out)
{
    out->width = g_mouse_cursor->width;
    out->height = g_mouse_cursor->height;
    out->bits = g_mouse_cursor->bits;
    out->save_valid = g_mouse_save_valid;
    out->save_rect = g_mouse_save_rect;
    out->save_buf = g_mouse_save_buf;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
