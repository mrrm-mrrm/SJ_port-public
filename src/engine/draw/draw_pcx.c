// [DR-1.0.1 #72] [DR-1.0.1 #87] [DR-1.0.1 #144] engine/draw's PCX pictures and mpl_load (TA-1.0.1.3
// §4.3, AD-12 (a), (q); coding plans CP_72 D-1 to D-4, CP_87 D-1 to D-4), from SJ_decomp
// src/common/file.c, docs/platform/files.md and docs/formats/PCX.md. A picture stays the bytes as
// loaded (AD-3): header words are read byte by byte, little-endian. All four functions are the
// original's game layer, so each starts with SJ_TRACE_FN (TA-1.0.1.3 §4.1).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The header's fields and the data's start (docs/formats/PCX.md), the palette's size, the
// original's codes (file.c).
enum {
    PCX_XMIN = 0x04,
    PCX_YMIN = 0x06,
    PCX_XMAX = 0x08,
    PCX_YMAX = 0x0A,
    PCX_BYTES_PER_LINE = 0x42,
    PCX_DATA = 0x80,
    PCX_PALETTE_SIZE = 0x300,
    PCX_SHOW_OPEN = 0xA71,
    PCX_SHOW_MEMORY = 0xA77,
    PCX_DRAW_OPEN = 0xAE7,
    PCX_DRAW_MEMORY = 0xAED,
    // [DR-1.0.1 #144] mpl_load's mode, header (first, last) and entry size (file.c).
    MPL_VIDEO_MODE = 3,
    MPL_HEADER = 2,
    MPL_TRIPLET = 3,
};

int16_t g_pcx_width;
int16_t g_pcx_height;

// D-1: both 0 (GLOBALS.tsv: no initial value).
void draw_pcx_reset(void)
{
    g_pcx_width = 0;
    g_pcx_height = 0;
}

static uint16_t pcx_word(const uint8_t *pcx, int at)
{
    return (uint16_t)(pcx[at] | (pcx[at + 1] << 8));
}

// D-2, as the bytes (work/xmatch/disasm_sj.txt 29364-2949f; TA-1.0.1.3 §4.3's clarification).
// CP_87 D-3: the stream is walked by offset and every read stays below size (AD-12 (q)).
// Original: SJ pcx_decode (CODE_15E1:2514)
void pcx_decode(const uint8_t *pcx, uint32_t size, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    if (size < PCX_DATA) {
        proc_fatal(FATAL_PORT, 0, "pcx_decode");
    }
    uint16_t w = (uint16_t)(pcx_word(pcx, PCX_XMAX) - pcx_word(pcx, PCX_XMIN) + 1);
    uint16_t h = (uint16_t)(pcx_word(pcx, PCX_YMAX) - pcx_word(pcx, PCX_YMIN) + 1);
    uint16_t bpl = pcx_word(pcx, PCX_BYTES_PER_LINE);
    uint16_t skip = (uint16_t)(bpl - w);
    uint32_t at = PCX_DATA;
    for (uint16_t row = 0; row < h && draw_wrap16((int32_t)row + y) <= g_gfx_target_max_y; row++) {
        // AD-12 (a): 32-bit sums, not the original's 16-bit row address.
        int64_t off = (int64_t)((int32_t)row + y + g_gfx_target_origin_y) * g_gfx_target_stride +
                      g_gfx_target_origin_x + x;
        uint16_t rem = bpl;
        while (rem != 0) {
            if (at >= size) {
                proc_fatal(FATAL_PORT, 0, "pcx_decode");
            }
            uint8_t value = pcx[at++];
            int count = 1;
            if ((value & 0xC0) == 0xC0) {
                count = value & 0x3F;
                if (at >= size) {
                    proc_fatal(FATAL_PORT, 0, "pcx_decode");
                }
                value = pcx[at++];
            }
            for (int i = 0; i < count && rem != 0; i++) {
                if (rem > skip && (uint16_t)(w - rem) <= (uint16_t)g_gfx_target_max_x) {
                    draw_target_put(off++, value);
                }
                rem--;
            }
        }
    }
}

// D-3: the two loaders' common part: the file whole in a block, both globals, the palette.
// CP_87 D-2: a file under 768 bytes is FATAL_PORT under the caller's name (AD-12 (q)); for any
// longer one the palette read and the header words lie inside the block.
static uint8_t *pcx_load(const char *name, int16_t open_code, int16_t mem_code, const char *caller,
                         uint32_t *size)
{
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        error_exit(open_code);
    }
    uint32_t length = files_open_length(f);
    uint8_t *block = mem_alloc(name, length);
    if (block == NULL) {
        file_close(f);
        error_exit(mem_code);
    }
    uint16_t got = file_read(f, block, length);
    file_close(f);
    if (length < PCX_PALETTE_SIZE) {
        proc_fatal(FATAL_PORT, 0, caller);
    }
    *size = length;
    g_pcx_width = draw_wrap16((int32_t)pcx_word(block, PCX_XMAX) - pcx_word(block, PCX_XMIN) + 1);
    g_pcx_height = draw_wrap16((int32_t)pcx_word(block, PCX_YMAX) - pcx_word(block, PCX_YMIN) + 1);
    const uint8_t *palette = block + (uint16_t)(got - PCX_PALETTE_SIZE);
    for (int i = 0; i < PCX_PALETTE_SIZE; i++) {
        g_palette[i] = (uint8_t)(palette[i] >> 2);
    }
    return block;
}

// D-3. Original: SJ pcx_show (CODE_15E1:2650)
void pcx_show(const char *name)
{
    SJ_TRACE_FN();
    uint32_t size = 0;
    uint8_t *block = pcx_load(name, PCX_SHOW_OPEN, PCX_SHOW_MEMORY, "pcx_show", &size);
    pcx_decode(block, size, 0, 0);
    video_set_palette(g_palette);
    drawbuf_present_full();
    mem_free(block, NULL);
}

// D-3. Original: SJ pcx_draw (CODE_15E1:27E0)
void pcx_draw(const char *name)
{
    SJ_TRACE_FN();
    uint32_t size = 0;
    uint8_t *block = pcx_load(name, PCX_DRAW_OPEN, PCX_DRAW_MEMORY, "pcx_draw", &size);
    pcx_decode(block, size, 0, 0);
    mem_free(block, NULL);
}

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #144] CP_144 D-1, D-2 (TA-1.0.1.6 §4.7, AD-8 (d)): mode 3 only; the name as msh_load
// builds it; the length through file_open, files_open_length and file_close, then file_load (NULL:
// return); bytes 0 and 1 are first and last; min((last - first + 1) * 3, length - 2) bytes go to
// g_palette + first * 3. No DAC write. No palette-end clamp is needed: both bytes are at most 255,
// so the copy ends at or before (last + 1) * 3 <= 768. Original: SJ mpl_load (CODE_15E1:241F)
void mpl_load(const char *name)
{
    SJ_TRACE_FN();
    if (g_video_mode != MPL_VIDEO_MODE) {
        return;
    }
    size_t len = strlen(name);
    char *full = malloc(len + 5);
    if (full == NULL) {
        SJ_LOG("mpl_load: no memory for the name");
        return;
    }
    memcpy(full, name, len + 1);
    if (len < 5 || name[len - 4] != '.') {
        memcpy(full + len, ".mpl", 5);
    }
    FILEOBJ *f = file_open(full, "r");
    uint32_t length = files_open_length(f);
    file_close(f);
    uint8_t *block = file_load(full);
    free(full);
    if (block == NULL) {
        return;
    }
    if (length >= MPL_HEADER && block[1] >= block[0]) {
        uint32_t want = ((uint32_t)block[1] - block[0] + 1) * MPL_TRIPLET;
        uint32_t have = length - MPL_HEADER;
        memcpy(g_palette + (size_t)block[0] * MPL_TRIPLET, block + MPL_HEADER,
               want < have ? want : have);
    }
    mem_free(block, NULL);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
