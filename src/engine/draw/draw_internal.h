// [DR-1.0.1 #40] [DR-1.0.1 #68] [DR-1.0.1 #69] [DR-1.0.1 #71] Private to engine/draw (not in its
// HEADERS): what draw.c, draw_video.c, draw_drawbuf.c, draw_cursor.c, draw_palette.c, draw_gfx.c,
// draw_scalers.c, draw_clip.c, draw_msh.c and draw_test.c share (coding plan CP_40 D-1, D-6, D-7;
// CP_68 D-2, D-3, D-8; CP_71 D-8).
#ifndef SJ_ENGINE_DRAW_DRAW_INTERNAL_H
#define SJ_ENGINE_DRAW_DRAW_INTERNAL_H

#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"

#include <stddef.h>
#include <stdint.h>
// [DR-1.0.1 #68] memset, for draw_target_fill.
#include <string.h>

// The draw buffers' blocks (AD-6: calloc and free, not C2's mem_alloc): a zeroed block of size
// bytes (1 for a size of 0), or NULL when it cannot be had or the test countdown fails it. Each
// block is counted until draw_free_block.
void *draw_alloc(size_t size);
void draw_free_block(void *p);

// The test countdown (draw_test_fail_alloc) and the live count (draw_test_live_blocks).
extern int draw_fail_countdown;
extern int draw_live_blocks;

// [DR-1.0.1 #68] [DR-1.0.1 #71] The parts' program images, called by draw_reset in this order; #68
// adds draw_gfx_reset (g_gfx_color) and draw_clip_reset (the clippers' copy), #71 draw_msh_reset
// (the decompression buffer's four globals).
void draw_drawbuf_reset(void);
void draw_video_reset(void);
void draw_cursor_reset(void);
void draw_gfx_reset(void);
void draw_clip_reset(void);
void draw_msh_reset(void);
// [DR-1.0.1 #72] g_pcx_width and g_pcx_height.
void draw_pcx_reset(void);

// The cursor's private state for draw_test_cursor.
void draw_cursor_peek(DrawTestCursor *out);

// [DR-1.0.1 #68] The clippers' private copy for draw_test_clip_rect (CP_68 D-8).
void draw_clip_peek(RECT *out);

// The VGA BIOS's mode-13h palette that video_init writes (draw_palette.c).
extern const uint8_t draw_default_palette[768];

// The value of a 16-bit word as the original's signed int, without an implementation-defined
// conversion (CODE_GUIDELINE §Data).
static inline int16_t draw_s16(uint16_t v)
{
    return v >= 0x8000u ? (int16_t)((int32_t)v - 0x10000) : (int16_t)v;
}

// [DR-1.0.1 #68] D-3: a sum the original does in a 16-bit register, wrapped as that register does.
static inline int16_t draw_wrap16(int32_t v) { return draw_s16((uint16_t)v); }

// [DR-1.0.1 #68] D-2, AD-12 (a): the drawing target's bound. The bitmap's stride x rows bytes, 0
// when there is no target (NULL bits, or a stride or row count of 0 or less, as after draw_reset
// or drawbuf_free): a byte written at an offset outside them is dropped and one read reads 0. The
// offsets are int64_t, so no product overflows; each caller computes y x stride + x itself, with
// the margins it adds, so a past-row-end x lands on the next row by that arithmetic. All later
// drawing in engine/draw reuses these.
static inline int64_t draw_target_bytes(void)
{
    if (g_gfx_target_bits == NULL || g_gfx_target_stride <= 0 || g_gfx_target_rows <= 0) {
        return 0;
    }
    return (int64_t)g_gfx_target_stride * g_gfx_target_rows;
}

static inline void draw_target_put(int64_t off, uint8_t v)
{
    if (off >= 0 && off < draw_target_bytes()) {
        g_gfx_target_bits[off] = v;
    }
}

static inline uint8_t draw_target_get(int64_t off)
{
    return off >= 0 && off < draw_target_bytes() ? g_gfx_target_bits[off] : 0;
}

// The span [off, off + n) cut to the bitmap, then filled.
static inline void draw_target_fill(int64_t off, int64_t n, uint8_t v)
{
    int64_t end = off + n;
    int64_t bytes = draw_target_bytes();
    if (off < 0) {
        off = 0;
    }
    if (end > bytes) {
        end = bytes;
    }
    if (off < end) {
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        memset(g_gfx_target_bits + off, v, (size_t)(end - off));
    }
}

#endif
