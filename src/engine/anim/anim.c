// [DR-1.0.1 #27] [DR-1.0.1 #79] [DR-1.0.1 #80] Module engine/anim: the MDA and BDA players
// (TA-1.0.1 §3; TA-1.0.1.3 §4.7, AD-9, AD-12 (a), (d), (f), (m); coding plans CP_79, CP_80), from
// SJ_decomp src/common/mda_anim.c, mda_draw.c, bda.c, docs/formats/MDA.md, BDA.md and the
// disassembly (work/xmatch/disasm_sj.txt 15f7e-1611c, 19b3b-19d56, 35690-35b09). The files stay
// the bytes as loaded: header and table fields are read byte by byte, little-endian. Every sum the
// original keeps in a 16-bit register goes through anim_s16 (CODE_GUIDELINE §Data). All nine of the
// original's functions are its game layer, so each starts with SJ_TRACE_FN (TA-1.0.1.3 §4.1).
#include "engine/anim/anim.h"

// [DR-1.0.1 #79] [DR-1.0.1 #80] CP_79 D-9, CP_80 D-9: TA-1.0.1.3 §3's edges.
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

// [DR-1.0.1 #79] [DR-1.0.1 #80] bool for anim_inside, snprintf for bda_play's name.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #79] Every buffer call below is bounded; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #79] The file's fields (docs/formats/MDA.md "Layout"), RLE's codes and delta opcodes.
enum {
    MDA_WIDTH = 4,
    MDA_HEIGHT = 6,
    MDA_COUNT = 8,
    MDA_DELAY = 0x0A,
    MDA_OFFSETS = 0x0C,
    RLE_CODE = 0xC0,
    RLE_LENGTH = 0x3F,
    MDA_END_FRAME = 0xFF,
    OP_SPAN_WORDS = 0,
    OP_LINE_WORDS = 1,
    OP_SPAN_BYTES = 2,
    OP_LINE_BYTES = 3,
};

// [DR-1.0.1 #80] The BDA file's fields (docs/formats/BDA.md "Layout", "Frames"), the span code, the
// buffer's size and the original's error codes (src/common/bda.c).
enum {
    BDA_BUFF = 64000,
    BDA_PALETTE = 768,
    BDA_KEY_HEADER = 16,
    BDA_KEY_TYPE = 0,
    BDA_KEY_X = 2,
    BDA_KEY_Y = 4,
    BDA_KEY_MSH = 6,
    BDA_KEY_PACKED = 6,
    BDA_KEY_WIDTH = 0x0A,
    BDA_KEY_HEIGHT = 0x0C,
    BDA_KEY_FLAGS = 0x0E,
    BDA_KEY_PAYLOAD = 0x0F,
    BDA_FLAG_PACKED = 8,
    BDA_RECORD = 10,
    BDA_WORD_RECORD = 2,
    BDA_WORD_END = 3,
    BDA_RUN = 0xFF,
    BDA_ERROR_OPEN = 0x7F,
    BDA_ERROR_KEY = 0x90,
    BDA_ERROR_FRAME = 0xCF,
};

// [DR-1.0.1 #79] CP_79 D-8: GLOBALS.tsv init no.
RECT g_mda_dirty_rect;

// [DR-1.0.1 #79] CP_79 D-3: the low 16 bits as signed, as the original's 16-bit registers leave a
// sum, without C's implementation-defined conversion of an out-of-range value.
static int16_t anim_s16(int32_t v)
{
    uint16_t low = (uint16_t)((uint32_t)v & 0xFFFFu);
    return low < 0x8000u ? (int16_t)low : (int16_t)((int32_t)low - 0x10000);
}

// [DR-1.0.1 #79] CP_79 D-3: a file's little-endian fields.
static uint16_t anim_u16(const uint8_t *p, uint32_t off)
{
    return (uint16_t)(p[off] | ((uint16_t)p[off + 1] << 8));
}

// [DR-1.0.1 #79] CP_79 D-3.
static uint32_t anim_u32(const uint8_t *p, uint32_t off)
{
    return (uint32_t)anim_u16(p, off) | ((uint32_t)anim_u16(p, off + 2) << 16);
}

// [DR-1.0.1 #79] [DR-1.0.1 #80] CP_79 D-2, CP_80 D-2, AD-12 (a): draw_target_put's test restated
// over the public target: the offset names a bitmap byte that exists, in 64 bits with no origin and
// no narrowing (gfx_put_pixel's int16_t x would wrap where this offset is 32-bit). The one bound of
// both players.
static bool anim_inside(int64_t off)
{
    if (g_gfx_target_bits == NULL || g_gfx_target_stride <= 0 || g_gfx_target_rows <= 0) {
        return false;
    }
    return off >= 0 && off < (int64_t)g_gfx_target_stride * g_gfx_target_rows;
}

// [DR-1.0.1 #79] [DR-1.0.1 #80] CP_79 D-2, CP_80 D-2: the byte is written only inside the bitmap.
static void anim_put(int64_t off, uint8_t v)
{
    if (anim_inside(off)) {
        g_gfx_target_bits[off] = v;
    }
}

// [DR-1.0.1 #80] CP_80 D-2, AD-12 (a): a byte read outside the bitmap reads 0.
static uint8_t anim_get(int64_t off) { return anim_inside(off) ? g_gfx_target_bits[off] : 0; }

// [DR-1.0.1 #79] CP_79 D-4 (asm 15f7e-15fdb). The pixel counter is the asm's CX, unsigned, so a
// count from 8000h is that many pixels, each bounded by anim_put. AD-12 (f): a run longer than the
// pixels left is cut, both its bytes read; the counter so reaches exactly 0, and a count of 0 reads
// and writes nothing (the original ran on through 65,536). A run of 0 (C0h) reads its two bytes,
// writes nothing and goes on, as rep stos with CX 0 does. Original: SJ mda_draw_rle_row
// (CODE_05F1:000E).
int16_t mda_draw_rle_row(const uint8_t *src, int16_t x, int16_t y, int16_t count)
{
    SJ_TRACE_FN();
    int64_t off = (int64_t)y * g_gfx_target_stride + x;
    uint16_t left = (uint16_t)count;
    uint32_t read = 0;
    while (left != 0) {
        uint8_t b = src[read++];
        if (b < RLE_CODE) {
            anim_put(off++, b);
            left = (uint16_t)(left - 1);
            continue;
        }
        uint16_t n = (uint16_t)(b & RLE_LENGTH);
        uint8_t value = src[read++];
        uint16_t kept = n < left ? n : left;
        for (uint16_t i = 0; i < kept; i++) {
            anim_put(off++, value);
        }
        left = (uint16_t)(left - kept);
    }
    return anim_s16((int32_t)read);
}

// [DR-1.0.1 #79] CP_79 D-5 (asm 15fdc-1611c), the rectangle's compares signed and in the asm's
// order: a span's x1 takes its start and x2 its end, a line's x1 and x2 each compare both. A span
// is unclipped and takes no margin; a line goes through gfx_hline, with the word the asm pushes as
// the colour: the high byte of the end x over the record's colour byte (AX at 160e1), so
// g_gfx_color keeps that high byte. Nothing is marked here. Original: SJ mda_draw_delta
// (CODE_05F1:006C).
void mda_draw_delta(const uint8_t *frame, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    g_mda_dirty_rect.x1 = g_gfx_target_max_x;
    g_mda_dirty_rect.y1 = g_gfx_target_max_y;
    g_mda_dirty_rect.x2 = 0;
    g_mda_dirty_rect.y2 = 0;
    const uint8_t *p = frame;
    for (;;) {
        uint8_t op = *p++;
        uint16_t rx;
        uint16_t ry;
        uint16_t n;
        if (op == OP_SPAN_WORDS || op == OP_LINE_WORDS) {
            rx = anim_u16(p, 0);
            ry = anim_u16(p, 2);
            n = anim_u16(p, 4);
            p += 6;
        } else if (op == OP_SPAN_BYTES || op == OP_LINE_BYTES) {
            rx = p[0];
            ry = p[1];
            n = p[2];
            p += 3;
        } else {
            return;
        }
        int16_t ax = anim_s16((int32_t)rx + x);
        int16_t ay = anim_s16((int32_t)ry + y);
        int16_t end = anim_s16((int32_t)ax + n - 1);
        if (ax < g_mda_dirty_rect.x1) {
            g_mda_dirty_rect.x1 = ax;
        }
        if (op == OP_LINE_WORDS || op == OP_LINE_BYTES) {
            if (ax > g_mda_dirty_rect.x2) {
                g_mda_dirty_rect.x2 = ax;
            }
            if (end < g_mda_dirty_rect.x1) {
                g_mda_dirty_rect.x1 = end;
            }
        }
        if (end > g_mda_dirty_rect.x2) {
            g_mda_dirty_rect.x2 = end;
        }
        if (ay < g_mda_dirty_rect.y1) {
            g_mda_dirty_rect.y1 = ay;
        }
        if (ay > g_mda_dirty_rect.y2) {
            g_mda_dirty_rect.y2 = ay;
        }
        if (op == OP_SPAN_WORDS || op == OP_SPAN_BYTES) {
            p += (uint16_t)mda_draw_rle_row(p, ax, ay, anim_s16(n));
        } else {
            uint8_t colour = *p++;
            gfx_set_color(anim_s16((int32_t)(((uint16_t)end & 0xFF00u) | colour)));
            gfx_hline(ax, end, ay);
        }
    }
}

// [DR-1.0.1 #79] CP_79 D-6, AD-12 (d): the name of any length on the heap, ".mda" always appended
// (no extension test, unlike msh_load). Original: SJ mda_load (CODE_0996:0009).
MDA_ANIM *mda_load(const char *name, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    size_t len = strlen(name);
    char *full = malloc(len + 5);
    if (full == NULL) {
        SJ_LOG("mda_load: no memory for the name");
        return NULL;
    }
    memcpy(full, name, len);
    memcpy(full + len, ".mda", 5);
    uint8_t *data = file_load(full);
    free(full);
    if (data == NULL) {
        return NULL;
    }
    MDA_ANIM *anim = mem_alloc("DA cntl struct", sizeof *anim);
    if (anim == NULL) {
        mem_free(data, NULL);
        return NULL;
    }
    anim->data = data;
    anim->x = x;
    anim->y = y;
    anim->frame = 0;
    anim->delay = anim_u16(data, MDA_DELAY);
    return anim;
}

// [DR-1.0.1 #79] CP_79 D-7. Original: SJ mda_set_delay (CODE_0996:00DB).
void mda_set_delay(MDA_ANIM *anim, uint16_t ticks)
{
    SJ_TRACE_FN();
    anim->delay = ticks;
    anim->next_tick = bios_ticks() + ticks;
}

// [DR-1.0.1 #79] CP_79 D-7 (asm 19b71-19c59): the rectangle before the rows, the BIOS count read
// after the draw and the mark. Original: SJ mda_start (CODE_0996:0111).
void mda_start(MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    const uint8_t *data = anim->data;
    uint16_t width = anim_u16(data, MDA_WIDTH);
    uint16_t height = anim_u16(data, MDA_HEIGHT);
    const uint8_t *p = data + anim_u32(data, MDA_OFFSETS);
    RECT dirty = {anim->x, anim->y, anim_s16((int32_t)anim->x + width - 1),
                  anim_s16((int32_t)anim->y + height - 1)};
    for (uint16_t row = 0; row < height; row++) {
        p += (uint16_t)mda_draw_rle_row(p, anim->x, anim_s16((int32_t)anim->y + row),
                                        anim_s16(width));
    }
    drawbuf_mark_dirty(&dirty);
    anim->frame = 1;
    anim->next_tick = bios_ticks() + anim->delay;
}

// [DR-1.0.1 #79] CP_79 D-7 (asm 19c5e-19d56), TA-1.0.1.3 AD-9, TA-1.0.1 AD-22, GD:PD-14: a plain
// unsigned 32-bit compare of the BIOS count with next_tick (the asm's high word then low word),
// never a modular subtraction, no midnight handling and no wait; a due frame fires once however
// late it is, and the next one counts from now, read a second time after the draw. Original: SJ
// mda_update (CODE_0996:01FE).
void mda_update(MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    if (anim->frame == 0) {
        mda_start(anim);
        return;
    }
    if (anim->delay != 0 && bios_ticks() < anim->next_tick) {
        return;
    }
    const uint8_t *data = anim->data;
    const uint8_t *p = data + anim_u32(data, MDA_OFFSETS + (uint32_t)(uint16_t)anim->frame * 4u);
    if (*p != MDA_END_FRAME) {
        mda_draw_delta(p, anim->x, anim->y);
        drawbuf_mark_dirty(&g_mda_dirty_rect);
    }
    anim->frame = anim_s16((int32_t)anim->frame + 1);
    if ((uint16_t)anim->frame == anim_u16(data, MDA_COUNT)) {
        anim->frame = 1;
    }
    anim->next_tick = bios_ticks() + anim->delay;
}

// [DR-1.0.1 #79] Original: SJ mda_free (CODE_0996:02F9).
void mda_free(MDA_ANIM *anim)
{
    SJ_TRACE_FN();
    mem_free(anim->data, NULL);
    mem_free(anim, NULL);
}

// [DR-1.0.1 #80] CP_80 D-3 (asm 35690-357c1). Width and height are unsigned (jae at 357ab, 357b9);
// the row's offset is formed anew per row from the 16-bit sum row + y (asm 356fa), the product in
// 32 bits by AD-12 (a), with no origin (asm 3570d). A run passing the width is not cut (BDA.md
// "Spans"; AD-12 (f) is MDA's) and what it passes does not carry to the next row. Nothing bounds
// the span bytes: size is bda_play's. rect->type and rect->size are not read. Original: SJ
// bda_apply_delta (OVL01:0000).
void bda_apply_delta(const uint8_t *spans, const BDA_DELTA *rect)
{
    SJ_TRACE_FN();
    int16_t x = rect->x;
    int16_t y = rect->y;
    uint16_t width = (uint16_t)rect->width;
    uint16_t height = (uint16_t)rect->height;
    RECT dirty = {x, y, anim_s16((int32_t)x + width - 1), anim_s16((int32_t)y + height - 1)};
    drawbuf_mark_dirty(&dirty);
    const uint8_t *p = spans;
    for (uint16_t row = 0; row < height; row++) {
        int64_t off = (int64_t)anim_s16((int32_t)row + y) * g_gfx_target_stride + x;
        uint16_t done = 0;
        while (done < width) {
            uint8_t b = *p++;
            if (b == BDA_RUN) {
                uint8_t n = p[0];
                uint8_t v = p[1];
                p += 2;
                if (v != 0) {
                    for (uint16_t i = 0; i < n; i++) {
                        anim_put(off + i, (uint8_t)(anim_get(off + i) ^ v));
                    }
                }
                off += n;
                done = (uint16_t)(done + n);
            } else {
                if (b != 0) {
                    anim_put(off, (uint8_t)(anim_get(off) ^ b));
                }
                off++;
                done = (uint16_t)(done + 1);
            }
        }
    }
}

// [DR-1.0.1 #80] CP_80 D-5, AD-3: one delta record, field by field, its spans into buff.
static void bda_read_record(FILEOBJ *f, uint8_t *fields, uint8_t *buff)
{
    file_read(f, fields, BDA_RECORD);
    BDA_DELTA d;
    d.type = BDA_WORD_RECORD;
    d.x = anim_s16(anim_u16(fields, 0));
    d.y = anim_s16(anim_u16(fields, 2));
    d.width = anim_s16(anim_u16(fields, 4));
    d.height = anim_s16(anim_u16(fields, 6));
    d.size = anim_u16(fields, 8);
    file_read(f, buff, d.size);
    bda_apply_delta(buff, &d);
}

// [DR-1.0.1 #80] CP_80 D-4-D-7 (asm 357c2-35b09), in the asm's order. The name is cut in the
// caller's string (jle at 357e0: 4 characters are not cut); AD-12 (m) bounds the full name and
// makes a NULL "buff" FATAL_PORT. The count is signed for the loop (jge at 35ade). The deadline is
// stored wrapped and compared unsigned in 16 bits (jb at 35ac5), so a deadline past FFFFh does not
// wait at all. AD-9's wait: tick_update first, then a sleep per tick, with no poll and no present
// inside it. The word and the record bytes stay in arrays outside the loop, so a short read leaves
// the last value, as the original's stack slots. The error_exit paths do not free, as the
// original: mem_reset and files_reset do. Original: SJ bda_play (OVL01:0132).
int16_t bda_play(char *name, int16_t delay)
{
    SJ_TRACE_FN();
    size_t len = strlen(name);
    if (len > 4 && name[len - 4] == '.') {
        name[len - 4] = '\0';
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "%s.bda", name);
    FILEOBJ *f = file_open(g_sprintf_buf, "c");
    if (f == NULL) {
        error_exit(BDA_ERROR_OPEN);
    }
    uint8_t *buff = mem_alloc("buff", BDA_BUFF);
    if (buff == NULL) {
        proc_fatal(FATAL_PORT, 0, "bda_play");
    }

    uint8_t count_bytes[2] = {0, 0};
    uint8_t delay_bytes[2] = {0, 0};
    file_read(f, count_bytes, 2);
    file_read(f, delay_bytes, 2);
    file_read(f, g_palette, BDA_PALETTE);
    video_set_palette(g_palette);
    int16_t count = anim_s16(anim_u16(count_bytes, 0));
    uint16_t ticks = delay != 0 ? (uint16_t)delay : anim_u16(delay_bytes, 0);

    file_read(f, buff, BDA_KEY_HEADER);
    if (anim_u16(buff, BDA_KEY_TYPE) != 0) {
        error_exit(BDA_ERROR_KEY);
    }
    uint16_t payload = (buff[BDA_KEY_FLAGS] & BDA_FLAG_PACKED) != 0
                           ? anim_u16(buff, BDA_KEY_PACKED)
                           : (uint16_t)(((uint32_t)anim_u16(buff, BDA_KEY_WIDTH) *
                                         anim_u16(buff, BDA_KEY_HEIGHT)) &
                                        0xFFFFu);
    file_read(f, buff + BDA_KEY_PAYLOAD, payload);
    msh_draw(buff + BDA_KEY_MSH, anim_s16(anim_u16(buff, BDA_KEY_X)),
             anim_s16(anim_u16(buff, BDA_KEY_Y)));
    drawbuf_present();
    uint16_t deadline = (uint16_t)(g_timer_ticks + ticks);
    input_flush();

    int16_t result = 0;
    uint8_t word_bytes[2] = {0, 0};
    uint8_t fields[BDA_RECORD] = {0};
    for (int16_t frame = 1; frame < count; frame++) {
        game_poll();
        INPUT_EVENT ev;
        if (input_get(&ev) != 0) {
            result = 1;
            break;
        }
        file_read(f, word_bytes, 2);
        uint16_t word = anim_u16(word_bytes, 0);
        if (word == BDA_WORD_RECORD) {
            bda_read_record(f, fields, buff);
            do {
                file_read(f, word_bytes, 2);
                word = anim_u16(word_bytes, 0);
                if (word == BDA_WORD_RECORD) {
                    bda_read_record(f, fields, buff);
                }
            } while (word != BDA_WORD_END);
        } else if (word == BDA_WORD_END) {
            error_exit(BDA_ERROR_FRAME);
        }
        tick_update();
        while (g_timer_ticks < deadline) {
            tick_sleep_next_tick();
        }
        drawbuf_present();
        deadline = (uint16_t)(g_timer_ticks + ticks);
    }
    mem_free(buff, NULL);
    file_close(f);
    return result;
}

// [DR-1.0.1 #79] CP_79 D-8: port-only, so no trace; mem_reset frees the blocks (TA-1.0.1.3 §4.1).
void anim_reset(void) { g_mda_dirty_rect = (RECT){0, 0, 0, 0}; }

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
