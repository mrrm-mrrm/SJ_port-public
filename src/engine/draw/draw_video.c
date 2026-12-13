// [DR-1.0.1 #40] engine/draw's video module (TA-1.0.1.1 §4.5 Video module, rows V1, AD-6, AD-18;
// coding plan CP_40 D-2): SJ_decomp src/common/video.c and video_dac.c step for step, with the
// retrace waits as tick_wait_retrace, the DAC as host_set_dac, video_init's mode set shown as the
// VGA BIOS showed it (a black screen, the default palette), the fades' work blocks as local
// arrays (no error_exit path), the timed fade's busy wait as tick_sleep_next_tick, and the empty
// mode functions of AD-6. The fades' arithmetic is the original's, its quirks kept: the range
// form copies all 768 bytes, a step reads its target from its start, a fade-in blacks out the
// whole palette.
// [DR-1.0.1 #201] TA-1.0.1.1 §4.7 as amended 2026-11-28 (coding plan CP_201 D-3): video_init's
// clear gives presents.tsv its whole-screen rect row (SJPORT_TRACE).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The palette's size, the screen's size and the mode video_init sets (video.c: g_video_mode = 3,
// g_video_mode_index = g_video_mode << 1, 0x140, 200).
enum {
    VIDEO_PALETTE = 768,
    VIDEO_ENTRIES = 256,
    VIDEO_WIDTH = 320,
    VIDEO_HEIGHT = 200,
    VIDEO_MODE = 3,
};

uint8_t g_palette[VIDEO_PALETTE];
int16_t g_screen_width, g_screen_height, g_screen_stride;
int16_t g_video_mode, g_video_mode_index, g_video_dac_param;

// The range S0 (e) of AD-18 allows: 0 <= first, count >= 1, first + count <= 256.
static bool video_range_ok(int16_t first, int16_t count)
{
    return first >= 0 && count >= 1 && (int32_t)first + count <= VIDEO_ENTRIES;
}

// D-2: count entries from first, pal + 3·first, through host's DAC; nothing outside the range
// (AD-18 (e): the original read past g_palette). Original: SJ video_dac_write (CODE_06A2:0000).
void video_dac_write(const uint8_t *pal, int16_t first, int16_t count)
{
    if (video_range_ok(first, count)) {
        host_set_dac(first, count, pal + 3 * first);
    }
}

// D-2: the whole palette copied (memmove: the original's movmem), the retrace, the DAC. Original:
// SJ video_set_palette (CODE_0EA2:0105).
void video_set_palette(const uint8_t *pal)
{
    if (pal != g_palette) {
        memmove(g_palette, pal, VIDEO_PALETTE);
    }
    tick_wait_retrace();
    video_dac_write(g_palette, 0, VIDEO_ENTRIES);
}

// D-2: as video_set_palette, all 768 bytes copied (the original's quirk), then only the range.
// Original: SJ video_set_palette_range (CODE_0EA2:014B).
void video_set_palette_range(const uint8_t *pal, int16_t first, int16_t count)
{
    if (pal != g_palette) {
        memmove(g_palette, pal, VIDEO_PALETTE);
    }
    tick_wait_retrace();
    video_dac_write(g_palette, first, count);
}

// D-2: each component of the range moves by up to step towards the target, which is read from its
// start (target[i] against g_palette[3·first + i], the original's quirk); one write when anything
// changed. Outside the range: 1 and nothing changed (AD-18 (e)). Original: SJ video_fade_step
// (CODE_0EA2:0192).
int16_t video_fade_step(const uint8_t *target, int16_t first, int16_t count, int16_t step)
{
    if (!video_range_ok(first, count)) {
        return 1;
    }
    bool changed = false;
    uint8_t *p = &g_palette[3 * first];
    for (int i = 0; i < 3 * count; i++) {
        for (int k = 0; k < step; k++) {
            if (p[i] < target[i]) {
                p[i]++;
                changed = true;
            } else if (target[i] < p[i]) {
                p[i]--;
                changed = true;
            }
        }
    }
    if (changed) {
        video_set_palette_range(g_palette, first, count);
    }
    return changed ? 0 : 1;
}

// D-2: g_palette is the target; the whole palette black (as the original), the range written, the
// current buffer in full, then steps of 1 until nothing changes. Original: SJ video_fade_in
// (CODE_0EA2:0224).
void video_fade_in(int16_t first, int16_t count)
{
    uint8_t target[VIDEO_PALETTE];
    memcpy(target, g_palette, sizeof target);
    memset(g_palette, 0, sizeof g_palette);
    video_set_palette_range(g_palette, first, count);
    drawbuf_present_full();
    while (video_fade_step(target, first, count, 1) == 0) {
    }
}

// D-2: steps of 1 towards black. Original: SJ video_fade_out (CODE_0EA2:043B).
void video_fade_out(int16_t first, int16_t count)
{
    uint8_t black[VIDEO_PALETTE];
    memset(black, 0, sizeof black);
    while (video_fade_step(black, first, count, 1) == 0) {
    }
}

// D-2: the masks are 64 / (64 - v) of each component v, 0 when 64 - v is 0 (the original's zero
// test, AD-18), with C's truncating division of a signed long as Borland's LDIV: a component of 65
// gives 64 / -1 = -64, the word FFC0h. Round r = 1, 2, ... (16 bits): a component unequal to its
// target counts as a change and goes up 1 when its mask & r; each round writes all 256 entries
// (one retrace), then waits until g_timer_ticks reaches its value then plus ticks, compared on 16
// bits as the original (past 65,535 the wait ends at once). The start is the clock as the retrace
// left it, the moment of the original's instant DAC write; the clock is read (tick_update) before
// the first test and by each sleep before the next (TA-1.0.1.1 §4.4's waiting rule), so the time
// host's present of the DAC takes, which the original's OUTs did not, never delays the round past
// the tick the original's busy wait saw. The round that changes nothing still writes and waits,
// then the fade ends. Original: SJ video_fade_in_timed (CODE_0EA2:02C5).
void video_fade_in_timed(int16_t ticks)
{
    uint8_t dest[VIDEO_PALETTE];
    uint16_t masks[VIDEO_PALETTE];
    memcpy(dest, g_palette, sizeof dest);
    for (int i = 0; i < VIDEO_PALETTE; i++) {
        int32_t d = 64 - (int32_t)g_palette[i];
        masks[i] = d == 0 ? 0 : (uint16_t)(64 / d);
    }
    memset(g_palette, 0, sizeof g_palette);
    video_set_palette_range(g_palette, 0, VIDEO_ENTRIES);
    drawbuf_present_full();
    uint16_t round = 1;
    bool any = true;
    while (any) {
        any = false;
        for (int i = 0; i < VIDEO_PALETTE; i++) {
            if (g_palette[i] != dest[i]) {
                any = true;
                if ((masks[i] & round) != 0) {
                    g_palette[i]++;
                }
            }
        }
        video_set_palette_range(g_palette, 0, VIDEO_ENTRIES);
        uint16_t start = g_timer_ticks;
        tick_update();
        while (g_timer_ticks < (uint16_t)(start + (uint16_t)ticks)) {
            tick_sleep_next_tick();
        }
        round++;
    }
}

// D-2: width × height (mode 3; TA-1.0.1.1 §4.5). Original: SJ video_bitmap_size (CODE_0EA2:04FE).
uint32_t video_bitmap_size(uint16_t width, uint16_t height)
{
    return (uint32_t)width * (uint32_t)height;
}

// D-2 (GD:RL-9, TA-1.0.1.1 §4.5): the variables, g_screen_drawbuf as the original fills it (its
// bitmap the screen, unlinked), then what the BIOS mode set showed: the screen black and presented,
// the default VGA palette in the DAC. g_palette, the current buffer and the target stay; no wait;
// T-2.6's lib_init registers "video". The mode is ignored. Original: SJ video_init
// (CODE_0EA2:000E).
void video_init(int16_t mode)
{
    (void)mode;
    g_video_mode = VIDEO_MODE;
    g_screen_stride = VIDEO_WIDTH;
    g_screen_width = VIDEO_WIDTH;
    g_screen_height = VIDEO_HEIGHT;
    memset(&g_screen_drawbuf, 0, sizeof g_screen_drawbuf);
    g_screen_drawbuf.width = VIDEO_WIDTH;
    g_screen_drawbuf.height = VIDEO_HEIGHT;
    g_screen_drawbuf.bits = g_screen;
    g_video_mode_index = (int16_t)(g_video_mode * 2);
    memset(g_screen, 0, sizeof g_screen);
    host_present(g_screen);
#ifdef SJPORT_TRACE
    trace_present(0, 0, 320, 200); // [DR-1.0.1 #201] D-3: the whole screen copied
#endif
    video_dac_write(draw_default_palette, 0, VIDEO_ENTRIES);
}

// D-2: AD-6's empty functions. Originals: SJ video_shutdown (CODE_0EA2:04B1), video_save_mode
// (CODE_0EA2:0589), video_load_mode (CODE_0EA2:05CB).
void video_shutdown(void) {}

void video_save_mode(void) {}

void video_load_mode(void) {}

// D-6: the video variables' image (the original's DGROUP gives them no initializer).
void draw_video_reset(void)
{
    memset(g_palette, 0, sizeof g_palette);
    g_screen_width = 0;
    g_screen_height = 0;
    g_screen_stride = 0;
    g_video_mode = 0;
    g_video_mode_index = 0;
    g_video_dac_param = 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
