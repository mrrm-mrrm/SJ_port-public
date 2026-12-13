// [DR-1.0.1 #71] engine/draw's MSH images and the decompression buffer (TA-1.0.1.3 §4.3, AD-4,
// AD-6, AD-12 (d); coding plan CP_71 D-1 to D-8), from SJ_decomp src/common/msh_unpack.c,
// msh_draw.c, lib_init.c and file.c's msh_load, docs/formats/MSH.md. Images stay the bytes as
// loaded (AD-3): header words are read and the id written byte by byte, little-endian. All eight
// functions are the original's game layer, so each starts with SJ_TRACE_FN (TA-1.0.1.3 §4.1).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The image's fields (docs/formats/MSH.md "Layout"), the payload's (ibid. "Packed payload"), RLE90,
// the buffer's static size and the original's codes (lib_init.c).
enum {
    MSH_PACKED_SIZE = 0,
    MSH_ID = 2,
    MSH_WIDTH = 4,
    MSH_HEIGHT = 6,
    MSH_FLAGS = 8,
    MSH_DATA = 9,
    MSH_TRANSPARENT = 1,
    MSH_PACKED = 8,
    PAYLOAD_COUNT = 4,
    PAYLOAD_TREE = 6,
    UNPACK_RAN_OUT = 0x100,
    SYMBOL_END = 256,
    SYMBOL_RLE = 0x90,
    UNPACK_BUF_SIZE = 14000,
    DECOMP_ERROR = 0x98,
};

uint8_t *g_unpack_buf;
uint16_t g_unpack_buf_size = UNPACK_BUF_SIZE;
uint16_t g_unpack_last_id;
uint16_t g_unpack_buf_id;

// D-8: the image's values (GLOBALS.tsv: only the size has an initial value). Only the pointer is
// dropped: mem_reset frees the block (TA-1.0.1.3 §4.1).
void draw_msh_reset(void)
{
    g_unpack_buf = NULL;
    g_unpack_buf_size = UNPACK_BUF_SIZE;
    g_unpack_last_id = 0;
    g_unpack_buf_id = 0;
}

static uint16_t msh_u16(const uint8_t *p, int off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// n copies of value at the output position, those at or past dst_size dropped (D-2); returns the
// new position, which so stops at dst_size and cannot wrap.
static uint32_t unpack_put(uint8_t *dst, uint16_t dst_size, uint32_t pos, uint8_t value, uint32_t n)
{
    uint32_t room = pos < dst_size ? dst_size - pos : 0;
    uint32_t kept = n < room ? n : room;
    if (kept > 0) {
        memset(dst + pos, value, kept);
    }
    return pos + kept;
}

// D-2, AD-12 (d): the original's walk and 16-bit results, every read checked against src_size and
// every write against dst_size. Original: SJ msh_unpack (CODE_076C:0002).
uint16_t msh_unpack(const uint8_t *src, uint8_t *dst, uint16_t src_size, uint16_t dst_size)
{
    SJ_TRACE_FN();
    if ((uint32_t)PAYLOAD_COUNT + 2 > src_size) {
        return UNPACK_RAN_OUT;
    }
    int16_t nodes = draw_s16(msh_u16(src, PAYLOAD_COUNT));
    if (nodes == 0) {
        return 0;
    }
    uint32_t code_at = (uint32_t)PAYLOAD_TREE + 4 * (uint32_t)(uint16_t)nodes;
    if (nodes < 0 || code_at > src_size) {
        return UNPACK_RAN_OUT;
    }
    uint16_t count = 0;
    uint32_t pos = 0;
    uint8_t last = 0; // a repeat before any literal repeats 0 (D-2)
    bool after_marker = false;
    uint8_t bits = 0;
    int bits_left = 0;
    for (;;) {
        uint16_t symbol = 0;
        int16_t child = 0;
        do {
            if (bits_left == 0) {
                if (code_at >= src_size) {
                    return UNPACK_RAN_OUT;
                }
                bits = src[code_at++];
                bits_left = 8;
            }
            uint32_t word_at =
                (uint32_t)PAYLOAD_TREE + 4 * (uint32_t)(uint16_t)child + (uint32_t)(2 * (bits & 1));
            bits >>= 1;
            bits_left--;
            if (word_at + 2 > src_size) {
                return UNPACK_RAN_OUT;
            }
            child = draw_s16(msh_u16(src, (int)word_at));
        } while (child >= 0);
        symbol = (uint16_t)~(uint16_t)child;
        if (symbol == SYMBOL_END) {
            return count;
        }
        if (after_marker) {
            after_marker = false;
            if (symbol == 0) {
                pos = unpack_put(dst, dst_size, pos, SYMBOL_RLE, 1);
                count = (uint16_t)(count + 1);
            } else {
                count = (uint16_t)(count + symbol - 1);
                pos = unpack_put(dst, dst_size, pos, last, (uint32_t)symbol - 1);
            }
        } else if (symbol == SYMBOL_RLE) {
            after_marker = true;
        } else {
            count = (uint16_t)(count + 1);
            last = (uint8_t)symbol;
            pos = unpack_put(dst, dst_size, pos, last, 1);
        }
    }
}

// D-4: before the blit, as the original: the save-under with an erase buffer and saving on, else
// the mark. AD-18 (a) (TA-1.0.1.1): no current buffer goes to the mark, which guards itself; the
// original read through the null pointer.
static void msh_mark(const RECT *r)
{
    if (g_drawbuf_current != NULL && g_drawbuf_current->erase_buf != NULL &&
        g_drawbuf_erase_enabled != 0) {
        drawbuf_erase_save(r);
    } else {
        drawbuf_mark_dirty(r);
    }
}

// D-5, AD-4: the id protocol of a packed image and the unpack; returns the rows the buffer holds
// for this image's width, whole rows only, 0 for no room or a width of 0 or less.
static int32_t msh_buffer_rows(uint8_t *img, int16_t width)
{
    uint16_t id = msh_u16(img, MSH_ID);
    if (id == 0) {
        g_unpack_last_id = (uint16_t)(g_unpack_last_id + 1);
        id = g_unpack_last_id;
        img[MSH_ID] = (uint8_t)id;
        img[MSH_ID + 1] = (uint8_t)(id >> 8);
    }
    uint16_t room = g_unpack_buf != NULL ? g_unpack_buf_size : 0;
    if (id != g_unpack_buf_id) {
        g_unpack_buf_id = id;
        (void)msh_unpack(img + MSH_DATA, g_unpack_buf, msh_u16(img, MSH_PACKED_SIZE), room);
    }
    return width > 0 ? (int32_t)room / width : 0;
}

// D-3: one image's pixels from (sx, sy) to (dx, dy) of the drawing target, w x h, source stride the
// image's width. D-5: a packed image is cut to the rows the buffer holds; with nothing left the key
// is not read either. Flags bits other than 0 and 3 are ignored.
static void msh_blit(uint8_t *img, int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w,
                     int16_t h)
{
    int16_t width = draw_s16(msh_u16(img, MSH_WIDTH));
    uint8_t flags = img[MSH_FLAGS];
    const uint8_t *pixels = img + MSH_DATA;
    if ((flags & MSH_PACKED) != 0) {
        int32_t rows = msh_buffer_rows(img, width) - (uint16_t)sy;
        if (h > rows) {
            h = rows > 0 ? (int16_t)rows : 0;
        }
        pixels = g_unpack_buf;
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    if ((flags & MSH_TRANSPARENT) != 0) {
        gfx_blit_transparent(pixels, sx, sy, width, g_gfx_target_bits, dx, dy, g_gfx_target_stride,
                             w, h, pixels[0]);
    } else {
        gfx_blit(pixels, sx, sy, width, g_gfx_target_bits, dx, dy, g_gfx_target_stride, w, h);
    }
}

// Original: SJ msh_draw (CODE_09CA:0003).
void msh_draw(uint8_t *img, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    int16_t width = draw_s16(msh_u16(img, MSH_WIDTH));
    int16_t height = draw_s16(msh_u16(img, MSH_HEIGHT));
    RECT r = {x, y, draw_wrap16((int32_t)x + width - 1), draw_wrap16((int32_t)y + height - 1)};
    msh_mark(&r);
    msh_blit(img, 0, 0, x, y, width, height);
}

// D-6: the reference's tests and cuts, on 16-bit values. Original: SJ msh_draw_clipped
// (CODE_09CA:01D9).
void msh_draw_clipped(uint8_t *img, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    int16_t width = draw_s16(msh_u16(img, MSH_WIDTH));
    int16_t height = draw_s16(msh_u16(img, MSH_HEIGHT));
    RECT r = {x, y, draw_wrap16((int32_t)x + width - 1), draw_wrap16((int32_t)y + height - 1)};
    if (x > g_gfx_target_max_x || r.x2 < 0 || y > g_gfx_target_max_y || r.y2 < 0) {
        return;
    }
    int16_t w = width;
    int16_t h = height;
    int16_t sx = 0;
    int16_t sy = 0;
    if (r.y1 < 0) {
        h = draw_wrap16((int32_t)h + r.y1);
        sy = draw_wrap16(-(int32_t)r.y1);
        r.y1 = 0;
    }
    if (r.y2 > g_gfx_target_max_y) {
        h = draw_wrap16((int32_t)h - ((int32_t)r.y2 - g_gfx_target_max_y));
        r.y2 = g_gfx_target_max_y;
    }
    if (r.x1 < 0) {
        w = draw_wrap16((int32_t)w + r.x1);
        sx = draw_wrap16(-(int32_t)r.x1);
        r.x1 = 0;
    }
    if (r.x2 > g_gfx_target_max_x) {
        w = draw_wrap16((int32_t)w - ((int32_t)r.x2 - g_gfx_target_max_x));
        r.x2 = g_gfx_target_max_x;
    }
    msh_mark(&r);
    msh_blit(img, sx, sy, r.x1, r.y1, w, h);
}

// Original: SJ msh_draw_nodirty (CODE_09CA:06A6).
void msh_draw_nodirty(uint8_t *img, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    int16_t width = draw_s16(msh_u16(img, MSH_WIDTH));
    int16_t height = draw_s16(msh_u16(img, MSH_HEIGHT));
    msh_blit(img, 0, 0, x, y, width, height);
}

// D-6: the reference's tests and cuts in its order, each difference in 16 bits. Original: SJ
// msh_draw_clip_rect_nodirty (CODE_09CA:0825).
int16_t msh_draw_clip_rect_nodirty(uint8_t *img, int16_t x, int16_t y, const RECT *clip)
{
    SJ_TRACE_FN();
    int16_t width = draw_s16(msh_u16(img, MSH_WIDTH));
    int16_t height = draw_s16(msh_u16(img, MSH_HEIGHT));
    int16_t x2 = draw_wrap16((int32_t)x + width - 1);
    int16_t y2 = draw_wrap16((int32_t)y + height - 1);
    if (x > clip->x2 || clip->x1 > x2 || y > clip->y2 || clip->y1 > y2) {
        return 0;
    }
    int16_t result = 2;
    int16_t w = width;
    int16_t h = height;
    int16_t sx = 0;
    int16_t sy = 0;
    int16_t dx = x;
    int16_t dy = y;
    int16_t cut = draw_wrap16((int32_t)clip->y1 - y);
    if (cut > 0) {
        h = draw_wrap16((int32_t)h - cut);
        dy = draw_wrap16((int32_t)y + cut);
        result = 1;
        sy = cut;
    }
    cut = draw_wrap16((int32_t)y2 - clip->y2);
    if (cut > 0) {
        h = draw_wrap16((int32_t)h - cut);
        result = 1;
    }
    cut = draw_wrap16((int32_t)clip->x1 - x);
    if (cut > 0) {
        w = draw_wrap16((int32_t)w - cut);
        dx = draw_wrap16((int32_t)x + cut);
        result = 1;
        sx = cut;
    }
    cut = draw_wrap16((int32_t)x2 - clip->x2);
    if (cut > 0) {
        w = draw_wrap16((int32_t)w - cut);
        result = 1;
    }
    msh_blit(img, sx, sy, dx, dy, w, h);
    return result;
}

// D-7, AD-12 (d): the name built in a block of its own length, without the VMEM lookup (C2:AD-2);
// not found, FATAL_FILE and error_exit(0x91D) stay file_load's. Original: SJ msh_load
// (CODE_15E1:235A).
uint8_t *msh_load(const char *name)
{
    SJ_TRACE_FN();
    size_t len = strlen(name);
    char *full = malloc(len + 5);
    if (full == NULL) {
        SJ_LOG("msh_load: no memory for the name");
        return NULL;
    }
    memcpy(full, name, len + 1);
    if (len < 5 || name[len - 4] != '.') {
        memcpy(full + len, ".msh", 5);
    }
    uint8_t *block = file_load(full);
    free(full);
    return block;
}

// D-8. Original: SJ decomp_buffer_free (CODE_0A94:0003).
void decomp_buffer_free(void)
{
    SJ_TRACE_FN();
    if (g_unpack_buf != NULL) {
        mem_free(g_unpack_buf, NULL);
    }
    g_unpack_buf_size = 0;
    g_unpack_last_id = 0;
    g_unpack_buf_id = 0;
    shutdown_unregister(decomp_buffer_free);
}

// D-8. Original: SJ decomp_buffer_init (CODE_0A94:0045).
void decomp_buffer_init(void)
{
    SJ_TRACE_FN();
    g_unpack_buf = NULL;
    g_unpack_last_id = 0;
    g_unpack_buf_id = 0;
    if (g_unpack_buf_size != 0) {
        g_unpack_buf = mem_alloc("Uncomp Buff", g_unpack_buf_size);
        if (g_unpack_buf == NULL) {
            error_exit(DECOMP_ERROR);
        }
    }
    shutdown_register(decomp_buffer_free, "DECOMP");
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
