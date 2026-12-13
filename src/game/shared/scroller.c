// [DR-1.0.1 #104] game/shared's picture scroller (TA-1.0.1.4 §4.7, AD-1, AD-9 (m); coding plan
// CP_104 D-1-D-6): SJ_decomp src/common/scroller.c (SJ OVL07, OTC OVL08, SF3 OVL39), its four
// functions in the original's order, then the port-only reset and test access (no trace: TA-1.0.1.4
// §4.1). Behaviour: SJ_decomp docs/game/scroller.md, read with the disassembly (work/xmatch/
// disasm_sj.txt 0x3c5c0-0x3cbad), which fixes what §4.7's clarification of 2026-11-11 states
// (CP_104 C-1-C-5): the slot checks only in a pass that redraws, the end test in every pass, and
// that test reading the height of the slot that went last, NULL by then. A NULL picture's height
// is the 0070h the original read at 0000:0006 (AD-9 (m) 1), so a run ends as the original's did;
// a name that would not fit the original's 90-byte buffer is FATAL_PORT before the load (AD-9 (m)
// 2). Every position and step word is computed in 16 bits, as the original's. The texts are the
// binary's (SJ DGROUP 0E02-0E17).
#include "game/shared/shared.h"
#include "shared_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Every memcpy below copies the 300h-byte palette and the snprintf is bounded by its buffer; the
// analyzer asks for Annex K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP 0E02-0E17: the shutdown entry's name, the palette copies' names, the pictures' names.
static const char str_scrolling[] = "scrolling";
static const char str_opal[] = "opal";
static const char str_opal2[] = "opal2";
static const char str_scroll_name_fmt[] = "%s%d";

// scroller_start (0x3c63e-0x3c6cf): the first picture at (4, 199), the second 200 below the
// first's top plus its height, both stepping (0, -1); the delay 19h for 0.
enum { SCR_X = 4, SCR_Y = 0xC7, SCR_BELOW = 0xC8, SCR_STEP_Y = -1, SCR_DELAY_DEFAULT = 0x19 };

// scroller_tick and scroller_run (0x3c5c0-0x3c621, 0x3c6d0-0x3cbad): song -1 restarts nothing; a
// replacement goes 2 below the other picture; the screen (0, 0)-(13Fh, C7h) saved, the strips'
// limit C7h; the palette's 300h bytes, the fades over entries 0-FFh, the copies' error codes 81h
// and 85h; the name's 90-byte buffer at bp-88h; the MSH height at +6, and AD-9 (m)'s 0070h for a
// NULL picture.
enum {
    SCR_NO_SONG = -1,
    SCR_GAP = 2,
    SCR_X2 = 0x13F,
    SCR_Y2 = 0xC7,
    SCR_STRIP_LIMIT = 0xC7,
    SCR_PALETTE = 0x300,
    SCR_FADE_FIRST = 0,
    SCR_FADE_COUNT = 0x100,
    SCR_ERROR_OPAL = 0x81,
    SCR_ERROR_OPAL2 = 0x85,
    SCR_NAME = 90,
    SCR_MSH_HEIGHT = 6,
    SCR_NULL_HEIGHT = 0x70
};

// SJ DGROUP 42DE-42F5 (TA-1.0.1.4 §4.3 State): no initializer, as none has one in the original;
// shared_reset restores the image at each switch.
static int16_t g_scroll_redraw;
static POINT g_scroll_pos[2];
static POINT g_scroll_step[2];
static int16_t g_scroll_delay;
static uint16_t g_scroll_next_tick;
static int16_t g_scroll_song;

// A 16-bit word read as signed without C's implementation-defined conversion (prefs.c's pref_s16).
static int16_t scr_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The original's 16-bit add, its wrap explicit (prefs.c's pref_add).
static int16_t scr_add(int16_t a, int16_t b)
{
    return scr_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// The original's 16-bit neg: 8000h stays 8000h.
static int16_t scr_neg(int16_t v) { return scr_s16((uint16_t)(0u - (uint16_t)v)); }

// A picture's height word (+6), signed as the original compares it; a NULL picture's is AD-9 (m)
// 1's 0070h, the word the original read at 0000:0006 (CP_104 C-5).
static int16_t scr_height(const uint8_t *img)
{
    if (img == NULL) {
        return SCR_NULL_HEIGHT;
    }
    return scr_s16((uint16_t)(img[SCR_MSH_HEIGHT] | (uint16_t)(img[SCR_MSH_HEIGHT + 1] << 8)));
}

// The picture has gone past the top: -height > y, signed (neg, cmp, jg).
static int scr_gone(const uint8_t *img, int16_t y) { return scr_neg(scr_height(img)) > y; }

// "%s%d" of base and index into the 90-byte name (CP_104 C-6): AD-9 (m) 2, a name that would not
// fit, is FATAL_PORT before the load.
static void scr_name(char *name, const char *base, int16_t index)
{
    int n = snprintf(name, SCR_NAME, str_scroll_name_fmt, base, index);
    if (n < 0 || n >= SCR_NAME) {
        proc_fatal(FATAL_PORT, 0, "scroller_run");
    }
}

// A live picture's strip (0x3c92f-0x3c9a8): the rows from the picture's bottom, y1 = height + y,
// to y1 - step, clamped at C7h, marked when y1 < C7h (signed). The strip's x1 and x2 are set once.
static void scr_mark(RECT *strip, const uint8_t *img, int16_t y, int16_t step_y)
{
    if (img == NULL) {
        return;
    }
    strip->y1 = scr_add(scr_height(img), y);
    if (strip->y1 < SCR_STRIP_LIMIT) {
        strip->y2 = scr_s16((uint16_t)((uint16_t)strip->y1 - (uint16_t)step_y));
        if (strip->y2 > SCR_STRIP_LIMIT) {
            strip->y2 = SCR_STRIP_LIMIT;
        }
        drawbuf_mark_dirty(strip);
    }
}

// [DR-1.0.1 #375]
// Original: SJ scroller_tick (OVL07:0000). From the tick at g_scroll_next_tick on (an unsigned
// compare: jb), each of the four position words gains its step word, the redraw is set and the
// next tick is the delay later (16 bits); then, with a song and no music playing, the song again
// (C-1).
void scroller_tick(void)
{
    SJ_TRACE_FN();
    if (g_timer_ticks >= g_scroll_next_tick) {
        for (int i = 0; i < 2; i++) {
            g_scroll_pos[i].x = scr_add(g_scroll_pos[i].x, g_scroll_step[i].x);
            g_scroll_pos[i].y = scr_add(g_scroll_pos[i].y, g_scroll_step[i].y);
        }
        g_scroll_redraw = 1;
        g_scroll_next_tick = (uint16_t)(g_timer_ticks + (uint16_t)g_scroll_delay);
        if (g_scroll_song != SCR_NO_SONG && mel_music_is_playing() == 0) {
            mel_music_play(g_scroll_song);
        }
    }
}

// Original: SJ scroller_stop (OVL07:0062). The handler off, then the "scrolling" entry removed
// (C-2).
void scroller_stop(void)
{
    SJ_TRACE_FN();
    timer_disable_tick_handler();
    shutdown_unregister(scroller_stop);
}

// Original: SJ scroller_start (OVL07:007E). As C-3: the positions and steps, the redraw cleared,
// the delay (0: 19h) and the song; the handler installed, which restarts the clock at 1
// (TA-1.0.1.1 §4.4), the first step the delay after it; scroller_stop registered as "scrolling".
void scroller_start(uint8_t *first, int16_t song, int16_t delay)
{
    SJ_TRACE_FN();
    g_scroll_pos[0].x = SCR_X;
    g_scroll_pos[0].y = SCR_Y;
    g_scroll_step[0].x = 0;
    g_scroll_step[0].y = SCR_STEP_Y;
    g_scroll_pos[1].x = g_scroll_pos[0].x;
    g_scroll_pos[1].y = scr_add(scr_height(first), SCR_BELOW);
    g_scroll_step[1].x = 0;
    g_scroll_step[1].y = SCR_STEP_Y;
    g_scroll_redraw = 0;
    g_scroll_delay = delay != 0 ? delay : SCR_DELAY_DEFAULT;
    g_scroll_song = song;
    timer_disable_tick_handler();
    timer_set_tick_handler(scroller_tick);
    g_scroll_next_tick = (uint16_t)(g_timer_ticks + (uint16_t)g_scroll_delay);
    shutdown_register(scroller_stop, str_scrolling);
}

// Original: SJ scroller_run (OVL07:0110). As C-4, in the disassembly's order: with pcx, its
// picture drawn and the fade from the old palette into its own through "opal" and "opal2"; the
// screen saved; pictures 0 and (count > 1) 1 loaded; the save-under off for good; the start and the
// flush. Each pass: game_poll until a tick; an input event ends the run at once, with no redraw;
// with the redraw set, the screen restored, the live pictures drawn and their strips marked, the
// present, then the slot checks: a picture gone past the top is replaced by the next, 2 below the
// other, or freed, remaining naming the other slot (di). Then, in every pass, the slot remaining
// names ends the run once it has gone; a NULL slot's height is AD-9 (m)'s 0070h (C-5). The live
// pictures, the saved screen and the handler go at the end.
void scroller_run(const char *pcx, const char *base, int16_t count, int16_t song, int16_t delay)
{
    SJ_TRACE_FN();
    if (pcx != NULL) {
        uint8_t *opal = mem_alloc(str_opal, SCR_PALETTE);
        if (opal == NULL) {
            error_exit(SCR_ERROR_OPAL);
        }
        uint8_t *opal2 = mem_alloc(str_opal2, SCR_PALETTE);
        if (opal2 == NULL) {
            error_exit(SCR_ERROR_OPAL2);
        }
        memcpy(opal, g_palette, SCR_PALETTE);
        pcx_draw(pcx);
        memcpy(opal2, g_palette, SCR_PALETTE);
        memcpy(g_palette, opal, SCR_PALETTE);
        video_fade_out(SCR_FADE_FIRST, SCR_FADE_COUNT);
        memcpy(g_palette, opal2, SCR_PALETTE);
        video_fade_in(SCR_FADE_FIRST, SCR_FADE_COUNT);
        mem_free(opal2, NULL);
        mem_free(opal, NULL);
    }
    GFX_LAYER *layer = gfx_layer_save(0, 0, SCR_X2, SCR_Y2, NULL);
    char name[SCR_NAME];
    int16_t next = 0;
    scr_name(name, base, next);
    uint8_t *pic0 = msh_load(name);
    next = 1;
    uint8_t *pic1 = NULL;
    if (next < count) {
        scr_name(name, base, next);
        pic1 = msh_load(name);
        next = 2;
    }
    g_drawbuf_erase_enabled = 0; // 0x3c881: never restored
    RECT strip = {0, 0, SCR_X2, 0};
    int16_t remaining = -1;
    int done = 0;
    scroller_start(pic0, song, delay);
    input_flush();

    INPUT_EVENT ev;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (input_get(&ev) != 0) {
            break; // 0x3c8d3: the end at once
        }
        if (g_scroll_redraw != 0) {
            gfx_layer_restore(layer);
            if (pic0 != NULL) {
                msh_draw_clipped(pic0, g_scroll_pos[0].x, g_scroll_pos[0].y);
            }
            if (pic1 != NULL) {
                msh_draw_clipped(pic1, g_scroll_pos[1].x, g_scroll_pos[1].y);
            }
            scr_mark(&strip, pic0, g_scroll_pos[0].y, g_scroll_step[0].y);
            scr_mark(&strip, pic1, g_scroll_pos[1].y, g_scroll_step[1].y);
            drawbuf_present();
            g_scroll_redraw = 0;
            if (pic0 != NULL && scr_gone(pic0, g_scroll_pos[0].y)) {
                mem_free_wrapper(pic0, NULL);
                if (next < count) {
                    scr_name(name, base, next);
                    pic0 = msh_load(name);
                    next++;
                    g_scroll_pos[0].y =
                        scr_add(scr_add(g_scroll_pos[1].y, scr_height(pic1)), SCR_GAP);
                } else {
                    pic0 = NULL;
                    remaining = pic1 != NULL ? 1 : 0;
                }
            }
            if (pic1 != NULL && scr_gone(pic1, g_scroll_pos[1].y)) {
                mem_free_wrapper(pic1, NULL);
                if (next < count) {
                    scr_name(name, base, next);
                    pic1 = msh_load(name);
                    next++;
                    g_scroll_pos[1].y =
                        scr_add(scr_add(g_scroll_pos[0].y, scr_height(pic0)), SCR_GAP);
                } else {
                    pic1 = NULL;
                    remaining = pic0 != NULL ? 0 : 1;
                }
            }
        }
        // 0x3cb26: in every pass. The slot checks see each step before this test does, since the
        // handler runs only inside game_poll (C-7), so its live-slot case never decides.
        if (remaining == 0) {
            done = scr_gone(pic0, g_scroll_pos[0].y);
        } else if (remaining == 1) {
            done = scr_gone(pic1, g_scroll_pos[1].y);
        }
    }

    mem_free_wrapper(pic0, NULL);
    mem_free_wrapper(pic1, NULL);
    gfx_layer_free(layer);
    scroller_stop();
}

// Port-only (TA-1.0.1.4 §4.3 State): the six globals at their image, zero.
void shared_scroller_reset(void)
{
    g_scroll_redraw = 0;
    for (int i = 0; i < 2; i++) {
        g_scroll_pos[i].x = 0;
        g_scroll_pos[i].y = 0;
        g_scroll_step[i].x = 0;
        g_scroll_step[i].y = 0;
    }
    g_scroll_delay = 0;
    g_scroll_next_tick = 0;
    g_scroll_song = 0;
}

// Port-only (TA-1.0.1.4 §4.9): the six globals for shared_test.c.
void shared_scroller_peek(SharedTestScroller *out)
{
    out->redraw = g_scroll_redraw;
    for (int i = 0; i < 2; i++) {
        out->pos[i] = g_scroll_pos[i];
        out->step[i] = g_scroll_step[i];
    }
    out->delay = g_scroll_delay;
    out->next_tick = g_scroll_next_tick;
    out->song = g_scroll_song;
}

void shared_scroller_poke(const SharedTestScroller *in)
{
    g_scroll_redraw = in->redraw;
    for (int i = 0; i < 2; i++) {
        g_scroll_pos[i] = in->pos[i];
        g_scroll_step[i] = in->step[i];
    }
    g_scroll_delay = in->delay;
    g_scroll_next_tick = in->next_tick;
    g_scroll_song = in->song;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
