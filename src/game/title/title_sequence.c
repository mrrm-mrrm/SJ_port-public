// [DR-1.0.1 #106] game/title's title sequence (TA-1.0.1.4 §4.8, AD-1, AD-9 (n); coding plan CP_106
// D-4, D-5): SJ_decomp src/sj/OVL11.c (SJ OVL11), its seven functions in the original's order.
// Behaviour: SJ_decomp docs/game/title.md "The title sequence (OVL11)", read with the disassembly
// (work/xmatch/disasm_sj.txt 0x40ba0-0x41304), which fixes what §4.8's clarification of 2026-11-12
// states (CP_106 C-6, C-7, C-10): a hold ends at the step after its count reaches the table's
// value; the zoom reads the picture's size before its phase test, so the passes before the first
// load read through a NULL picture, whose words are AD-9 (n) 1's 000Eh and 0070h; g_timer_ticks is
// reset after a tick_update. AD-9 (n) 2: 2flash's NULL player is FATAL_PORT before anything is
// drawn. Every count, position and size word is computed in 16 bits, as the original's; the tick
// counters in 32. The tables and texts are the binary's (SJ DGROUP 1258-12C3); the state is g_sj's.
#include "game/title/title.h"

#include "audio/audio.h"
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"

#include <stddef.h>
#include <stdint.h>

// SJ DGROUP 1258-1287: the pictures' names, the zoom's offsets and holds, the slide's holds,
// starts, steps and stops, by picture index (0, 1).
static const char *const zoom_names[2] = {"pirate", "adnd2"};
static const int16_t zoom_dy[2] = {10, 45};
static const int16_t zoom_hold[2] = {1, 25};
static const char *const slide_names[2] = {"2nd", "copyr"};
static const int16_t slide_hold[2] = {25, 25};
static const int16_t slide_x[2] = {121, 33};
static const int16_t slide_y[2] = {205, 205};
static const int16_t slide_dx[2] = {0, 0};
static const int16_t slide_dy[2] = {-1, -1};
static const int16_t slide_stop_y[2] = {160, 180};

// SJ DGROUP 12A3-12B6: the shutdown entries' names (kept by the slots, never read), the flash's and
// the background's names. "spinn.bda" is title_sequence's own array (CP_106 D-5).
static const char str_title[] = "title";
static const char str_title2[] = "title2";
static const char str_2flash[] = "2flash";
static const char str_nebula1_pcx[] = "nebula1.pcx";

// The disassembly's constants (CP_106 C-1-C-5): the rectangles, the flash's place, the scale's
// start, step and limit (4.12 fixed point), the error codes, the song, sounds, volume and pan, the
// flash's ticks and last frame, the BDA's delay and the fade's ticks; the MSH words (+4, +6) and
// pixels (+9), and AD-9 (n) 1's words for a NULL picture (INT 1's vector at 0000:0004).
enum {
    TS_ZOOM_X1 = 0x1F,
    TS_ZOOM_Y1 = 0x64,
    TS_ZOOM_X2 = 0x124,
    TS_ZOOM_Y2 = 0x81,
    TS_ZOOM_SAVE_X1 = 0x31,
    TS_ZOOM_SAVE_Y1 = 0x73,
    TS_ZOOM_SAVE_X2 = 0x10F,
    TS_ZOOM_SAVE_Y2 = 0xB1,
    TS_SLIDE_X1 = 0x73,
    TS_SLIDE_Y1 = 0x97,
    TS_SLIDE_X2 = 0xD2,
    TS_SLIDE_Y2 = 0xC7,
    TS_SLIDE_SAVE_X1 = 0,
    TS_SLIDE_SAVE_Y1 = 0xAF,
    TS_SLIDE_SAVE_X2 = 0x13F,
    TS_SLIDE_SAVE_Y2 = 0xC7,
    TS_FLASH_X = 0x7B,
    TS_FLASH_Y = 0xA0,
    TS_SCALE_START = 100,
    TS_SCALE_STEP = 20,
    TS_SCALE_MAX = 0x1000,
    TS_ERROR_ZOOM = 0x61,
    TS_ERROR_SLIDE = 0xB7,
    TS_SONG = 0,
    TS_SOUND_ZOOM = 6,
    TS_SOUND_FLASH = 8,
    TS_VOLUME = 6000,
    TS_PAN = 6001,
    TS_FLASH_TICKS = 400,
    TS_FLASH_LAST = 0x14,
    TS_BDA_DELAY = 10,
    TS_FADE_TICKS = 1,
    TS_PICTURES = 2,
    TS_PHASE_DONE = 3,
    TS_BLIT_TRANSPARENT = 1,
    TS_MSH_WIDTH = 4,
    TS_MSH_HEIGHT = 6,
    TS_MSH_DATA = 9,
    TS_NULL_WIDTH = 0x0E,
    TS_NULL_HEIGHT = 0x70
};

// A 16-bit word read as signed without C's implementation-defined conversion (scroller.c's
// scr_s16).
static int16_t ts_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The original's 16-bit add, its wrap explicit.
static int16_t ts_add(int16_t a, int16_t b)
{
    return ts_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// A picture's word at off (+4 width, +6 height), signed as the original reads it; a NULL picture's
// is AD-9 (n) 1's, the word the original read at 0000:0004 or 0000:0006 (CP_106 C-7).
static int16_t ts_word(const uint8_t *img, int off)
{
    if (img == NULL) {
        return off == TS_MSH_WIDTH ? TS_NULL_WIDTH : TS_NULL_HEIGHT;
    }
    return ts_s16((uint16_t)(img[off] | (uint16_t)(img[off + 1] << 8)));
}

// A zoomed size (0x4107e-0x410b8): fix_mul of the scale and the word shifted left 4 in 16 bits,
// divided by 16 as the original's cwd; idiv (toward zero), at least 1.
static int16_t ts_size(int16_t scale, int16_t word)
{
    int16_t size =
        (int16_t)(fix_mul(scale, ts_s16((uint16_t)((uint32_t)(uint16_t)word << 4))) / 16);
    return size < 1 ? 1 : size;
}

// The rectangle a hold saves as the new background: the old layer freed, the new one saved from
// the drawing target (0x40c95-0x40cd1, 0x40eb6-0x40ef2).
static void ts_save(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    g_sj.title_dirty.x1 = x1;
    g_sj.title_dirty.y1 = y1;
    g_sj.title_dirty.x2 = x2;
    g_sj.title_dirty.y2 = y2;
    gfx_layer_free(g_sj.title_layer);
    g_sj.title_layer = gfx_layer_save(g_sj.title_dirty.x1, g_sj.title_dirty.y1, g_sj.title_dirty.x2,
                                      g_sj.title_dirty.y2, NULL);
}

// [DR-1.0.1 #375]
// Original: SJ title_zoom_tick (OVL11:0000). C-1: the 32-bit count, then only at an even one: song
// 0 when no music plays; phase 0 loads the next picture (sound 6;
// error_exit 61h, unreachable: C-11) at scale 100; phase 1 adds 20 until the scale passes 1000h
// (signed); phase 2 counts the hold and, past the table's value, saves (49, 115)-(271, 177) and
// moves on, to phase 3 after the second picture; any other phase does nothing.
void title_zoom_tick(void)
{
    SJ_TRACE_FN();
    g_sj.title_zoom_ticks++;
    if (g_sj.title_zoom_ticks % 2 != 0) {
        return;
    }
    if (mel_music_is_playing() == 0) {
        mel_music_play(TS_SONG);
    }
    if (g_sj.title_zoom_phase == 0) {
        mel_sound_play(TS_SOUND_ZOOM, TS_VOLUME, TS_PAN);
        if (g_sj.title_pic != NULL) {
            mem_free_wrapper(g_sj.title_pic, NULL);
        }
        g_sj.title_pic = msh_load(zoom_names[g_sj.title_zoom_index]);
        if (g_sj.title_pic == NULL) {
            error_exit(TS_ERROR_ZOOM);
        }
        g_sj.title_zoom_scale = TS_SCALE_START;
        g_sj.title_zoom_phase = ts_add(g_sj.title_zoom_phase, 1);
        return;
    }
    if (g_sj.title_zoom_phase == 1) {
        g_sj.title_zoom_scale = ts_add(g_sj.title_zoom_scale, TS_SCALE_STEP);
        if (g_sj.title_zoom_scale > TS_SCALE_MAX) {
            g_sj.title_zoom_phase = 2;
            g_sj.title_zoom_hold_count = 0;
        }
        return;
    }
    if (g_sj.title_zoom_phase != 2) {
        return;
    }
    g_sj.title_zoom_hold_count = ts_add(g_sj.title_zoom_hold_count, 1);
    if (zoom_hold[g_sj.title_zoom_index] >= g_sj.title_zoom_hold_count) {
        return; // 0x40c8f: jge
    }
    ts_save(TS_ZOOM_SAVE_X1, TS_ZOOM_SAVE_Y1, TS_ZOOM_SAVE_X2, TS_ZOOM_SAVE_Y2);
    g_sj.title_zoom_index = ts_add(g_sj.title_zoom_index, 1);
    if (g_sj.title_zoom_index != TS_PICTURES) {
        g_sj.title_zoom_phase = 0;
    } else {
        g_sj.title_zoom_phase = ts_add(g_sj.title_zoom_phase, 1);
    }
}

// Original: SJ title_zoom_stop (OVL11:015A). C-2: the handler off, the picture freed (the pointer
// kept), the "title" entry removed by its handler.
void title_zoom_stop(void)
{
    SJ_TRACE_FN();
    timer_disable_tick_handler();
    if (g_sj.title_pic != NULL) {
        mem_free_wrapper(g_sj.title_pic, NULL);
    }
    shutdown_unregister(title_zoom_stop);
}

// Original: SJ title_zoom_start (OVL11:0193). C-2: the zoom's five fields zeroed, the view the
// whole screen, the picture NULL (not freed), the handler installed, which restarts the clock at 1
// (TA-1.0.1.1 §4.4), and title_zoom_stop registered as "title".
void title_zoom_start(void)
{
    SJ_TRACE_FN();
    g_sj.title_zoom_ticks = 0;
    g_sj.title_zoom_scale = 0;
    g_sj.title_zoom_phase = 0;
    g_sj.title_zoom_hold_count = 0;
    g_sj.title_zoom_index = 0;
    g_view_rect.x1 = 0;
    g_view_rect.y1 = 0;
    g_view_rect.x2 = ts_add(g_screen_width, -1);
    g_view_rect.y2 = ts_add(g_screen_height, -1);
    g_sj.title_pic = NULL;
    timer_set_tick_handler(title_zoom_tick);
    shutdown_register(title_zoom_stop, str_title);
}

// Original: SJ title_slide_tick (OVL11:01F0). C-3: as title_zoom_tick without the sound; phase 0
// loads the next picture (error_exit B7h, unreachable: C-11) with its start and step; phase 1 moves
// it, x then y, until the table's stop is above y (signed); phase 2 holds as the zoom's and saves
// (0, 175)-(319, 199).
void title_slide_tick(void)
{
    SJ_TRACE_FN();
    g_sj.title_slide_ticks++;
    if (g_sj.title_slide_ticks % 2 != 0) {
        return;
    }
    if (mel_music_is_playing() == 0) {
        mel_music_play(TS_SONG);
    }
    int16_t i = g_sj.title_slide_index;
    if (g_sj.title_slide_phase == 0) {
        if (g_sj.title_pic != NULL) {
            mem_free_wrapper(g_sj.title_pic, NULL);
        }
        g_sj.title_pic = msh_load(slide_names[i]);
        if (g_sj.title_pic == NULL) {
            error_exit(TS_ERROR_SLIDE);
        }
        g_sj.title_slide_pos.x = slide_x[i];
        g_sj.title_slide_pos.y = slide_y[i];
        g_sj.title_slide_step.x = slide_dx[i];
        g_sj.title_slide_step.y = slide_dy[i];
        g_sj.title_slide_phase = ts_add(g_sj.title_slide_phase, 1);
        return;
    }
    if (g_sj.title_slide_phase == 1) {
        g_sj.title_slide_pos.x = ts_add(g_sj.title_slide_pos.x, g_sj.title_slide_step.x);
        g_sj.title_slide_pos.y = ts_add(g_sj.title_slide_pos.y, g_sj.title_slide_step.y);
        if (slide_stop_y[i] > g_sj.title_slide_pos.y) {
            g_sj.title_slide_phase = 2;
            g_sj.title_slide_hold_count = 0;
        }
        return;
    }
    if (g_sj.title_slide_phase != 2) {
        return;
    }
    g_sj.title_slide_hold_count = ts_add(g_sj.title_slide_hold_count, 1);
    if (slide_hold[i] >= g_sj.title_slide_hold_count) {
        return;
    }
    ts_save(TS_SLIDE_SAVE_X1, TS_SLIDE_SAVE_Y1, TS_SLIDE_SAVE_X2, TS_SLIDE_SAVE_Y2);
    g_sj.title_slide_index = ts_add(g_sj.title_slide_index, 1);
    if (g_sj.title_slide_index != TS_PICTURES) {
        g_sj.title_slide_phase = 0;
    } else {
        g_sj.title_slide_phase = ts_add(g_sj.title_slide_phase, 1);
    }
}

// Original: SJ title_slide_stop (OVL11:037D). C-4: as title_zoom_stop. The original passes "title"
// where it registered "title2", a name shutdown_unregister never reads: the port removes the entry
// by its handler.
void title_slide_stop(void)
{
    SJ_TRACE_FN();
    timer_disable_tick_handler();
    if (g_sj.title_pic != NULL) {
        mem_free_wrapper(g_sj.title_pic, NULL);
    }
    shutdown_unregister(title_slide_stop);
}

// Original: SJ title_slide_start (OVL11:03B6). C-4: the picture NULL, the view the whole screen,
// the slide's six fields zeroed, the handler installed (the clock at 1), one direct tick (count 1,
// odd: nothing else), and title_slide_stop registered as "title2".
void title_slide_start(void)
{
    SJ_TRACE_FN();
    g_sj.title_pic = NULL;
    g_view_rect.x1 = 0;
    g_view_rect.y1 = 0;
    g_view_rect.x2 = ts_add(g_screen_width, -1);
    g_view_rect.y2 = ts_add(g_screen_height, -1);
    g_sj.title_slide_ticks = 0;
    g_sj.title_slide_hold_count = 0;
    g_sj.title_slide_phase = 0;
    g_sj.title_slide_pos.x = 0;
    g_sj.title_slide_pos.y = 0;
    g_sj.title_slide_step.x = 0;
    g_sj.title_slide_step.y = 0;
    g_sj.title_slide_index = 0;
    timer_set_tick_handler(title_slide_tick);
    title_slide_tick();
    shutdown_register(title_slide_stop, str_title2);
}

// Polls until a tick has been handled (game_poll's loop of every part).
static void ts_poll(void)
{
    do {
        game_poll();
    } while (g_timer_ticked == 0);
}

// Original: SJ title_sequence (OVL11:0417). C-5, in the disassembly's order: 2flash's player at
// (123, 160), NULL being AD-9 (n) 2's FATAL_PORT before anything is drawn; nebula1.pcx, the timed
// fade, spinn.bda (a nonzero result skips the rest). The zoom: (31, 100)-(292, 129) saved, the
// handler started; each pass polls to a tick, leaves at phase 3, skips on an input event, then
// takes both sizes (the height first, before the phase test: a NULL picture's are AD-9 (n) 1's
// words: C-7), restores the background, draws the picture scaled (mode 1, the image's height as
// src_rows: TA-1.0.1.4 §4.8) centred and moved down by the picture's offset unless the phase is 0,
// runs the sphere, marks the dirty rectangle and presents. The slide: the zoom stopped, the slide
// started, (115, 151)-(210, 199) saved anew; each pass as the zoom's, drawing the picture clipped
// at its position. 2flash: the slide stopped, the background freed (both pointers left dangling, as
// the original's), g_timer_ticks reset after a tick_update (C-10), sound 8 unless skipped; each
// pass until 400 ticks polls, skips on an input event, runs 2flash until its frame 20, runs the
// sphere and presents with no mark. Then the ring flushed and 2flash freed.
void title_sequence(void)
{
    SJ_TRACE_FN();
    INPUT_EVENT ev;
    // bda_play cuts the extension in the caller's string: the original's DGROUP string was fresh
    // at each program load, and title_sequence runs once per load (CP_106 D-5).
    char spinn[] = "spinn.bda";
    MDA_ANIM *flash = mda_load(str_2flash, TS_FLASH_X, TS_FLASH_Y);
    if (flash == NULL) {
        proc_fatal(FATAL_PORT, 0, "title_sequence");
    }
    pcx_draw(str_nebula1_pcx);
    video_fade_in_timed(TS_FADE_TICKS);
    int16_t skipped = bda_play(spinn, TS_BDA_DELAY);

    g_sj.title_dirty.x1 = TS_ZOOM_X1;
    g_sj.title_dirty.y1 = TS_ZOOM_Y1;
    g_sj.title_dirty.x2 = TS_ZOOM_X2;
    g_sj.title_dirty.y2 = TS_ZOOM_Y2;
    g_sj.title_layer = gfx_layer_save(TS_ZOOM_X1, TS_ZOOM_Y1, TS_ZOOM_X2, TS_ZOOM_Y2, NULL);
    title_zoom_start();
    while (skipped == 0) {
        ts_poll();
        if (g_sj.title_zoom_phase == TS_PHASE_DONE) {
            break;
        }
        if (input_get(&ev) != 0) {
            skipped = 1;
            break;
        }
        uint8_t *pic = g_sj.title_pic;
        int16_t h = ts_size(g_sj.title_zoom_scale, ts_word(pic, TS_MSH_HEIGHT));
        int16_t w = ts_size(g_sj.title_zoom_scale, ts_word(pic, TS_MSH_WIDTH));
        gfx_layer_restore(g_sj.title_layer);
        if (g_sj.title_zoom_phase != 0) {
            int16_t width = ts_word(pic, TS_MSH_WIDTH);
            int16_t height = ts_word(pic, TS_MSH_HEIGHT);
            int16_t dx = ts_add((int16_t)(g_gfx_target_max_x / 2), (int16_t)-(w / 2));
            int16_t dy = ts_add(ts_add((int16_t)(g_gfx_target_max_y / 2), (int16_t)-(h / 2)),
                                zoom_dy[g_sj.title_zoom_index]);
            gfx_blit_scaled_clipped(TS_BLIT_TRANSPARENT, pic + TS_MSH_DATA, width, height, 0, 0,
                                    width, height, g_gfx_target_bits, g_gfx_target_stride, dx, dy,
                                    w, h, &g_view_rect);
        }
        mda_update(g_sj.title_sphere);
        drawbuf_mark_dirty(&g_sj.title_dirty);
        drawbuf_present();
    }

    title_zoom_stop();
    title_slide_start();
    g_sj.title_dirty.x1 = TS_SLIDE_X1;
    g_sj.title_dirty.y1 = TS_SLIDE_Y1;
    g_sj.title_dirty.x2 = TS_SLIDE_X2;
    g_sj.title_dirty.y2 = TS_SLIDE_Y2;
    gfx_layer_free(g_sj.title_layer);
    g_sj.title_layer = gfx_layer_save(g_sj.title_dirty.x1, g_sj.title_dirty.y1, g_sj.title_dirty.x2,
                                      g_sj.title_dirty.y2, NULL);
    while (skipped == 0) {
        ts_poll();
        if (g_sj.title_slide_phase == TS_PHASE_DONE) {
            break;
        }
        if (input_get(&ev) != 0) {
            skipped = 1;
            break;
        }
        gfx_layer_restore(g_sj.title_layer);
        msh_draw_clipped(g_sj.title_pic, g_sj.title_slide_pos.x, g_sj.title_slide_pos.y);
        mda_update(g_sj.title_sphere);
        drawbuf_mark_dirty(&g_sj.title_dirty);
        drawbuf_present();
    }

    title_slide_stop();
    gfx_layer_free(g_sj.title_layer);
    int16_t flash_done = 0;
    tick_update();
    g_timer_ticks = 0;
    if (skipped == 0) {
        mel_sound_play(TS_SOUND_FLASH, TS_VOLUME, TS_PAN);
    }
    while (skipped == 0 && g_timer_ticks < TS_FLASH_TICKS) {
        ts_poll();
        if (input_get(&ev) != 0) {
            break; // 0x412a6: the original also sets its skip flag, which nothing reads after
        }
        if (flash_done == 0) {
            mda_update(flash);
        }
        if (flash->frame == TS_FLASH_LAST) {
            flash_done = ts_add(flash_done, 1);
        }
        mda_update(g_sj.title_sphere);
        drawbuf_present();
    }
    input_flush();
    mda_free(flash);
}
