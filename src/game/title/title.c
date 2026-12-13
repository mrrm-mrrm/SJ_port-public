// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #106] [DR-1.0.1 #108] Module game/title (TA-1.0.1 §3).
// #37 adds the stub entry that C4 replaces (TA-1.0.1.1 §4.8). #106 defines SJ's state with its
// reset (TA-1.0.1.4 §4.8, §4.9, AD-4; coding plan CP_106 D-3); the title sequence is
// title_sequence.c's. #108 makes sj_main SJ's entry (TA-1.0.1.4 §4.8, AD-9 (p); coding plan CP_108
// C-7, D-3); the menu and the credits are title_menu.c's.
#include "game/title/title.h"

// [DR-1.0.1 #108]
#include "audio/audio.h"
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #106] TA-1.0.1.4 §4.8 (CP_106 D-3): no initializer, as none of the 24 globals has one
// in the original (GLOBALS.tsv init no); title_reset restores the image at each switch.
SjState g_sj;

// [DR-1.0.1 #106] Port-only (CP_106 D-3), so no trace (TA-1.0.1.4 §4.1): the DGROUP image, every
// field zero. The pointers are null by the image's initialization, never by a memset of their
// bytes; the blocks behind them are mem_reset's, which runs first, so nothing is freed here.
void title_reset(void)
{
    static const SjState image = {0};
    g_sj = image;
}

// [DR-1.0.1 #108] The disassembly's constants (CP_108 C-7): the decompression buffer's size, the
// video mode, the sphere's place, the draw buffer's update rectangles, the intro's delay, the
// fade, the clear's rectangle and colour, the cursor's place, the error code of mou3.msh
// (unreachable: CP_108 C-8), the song and SF3's start mode.
enum {
    SJ_UNPACK_SIZE = 64000,
    SJ_VIDEO_MODE = 3,
    SJ_SPHERE_X = 133,
    SJ_SPHERE_Y = 59,
    SJ_N_UPDATE = 0x32,
    SJ_INTRO_DELAY = 0x14,
    SJ_FADE_FIRST = 0,
    SJ_FADE_COUNT = 0x100,
    SJ_CLEAR_COLOR = 0,
    SJ_CLEAR_X2 = 0x13F,
    SJ_CLEAR_Y2 = 0xC7,
    SJ_CURSOR_X = 15,
    SJ_CURSOR_Y = 180,
    SJ_ERROR_MOU3 = 0x67,
    SJ_SONG = 0,
    SJ_SF3_START_MODE = 3
};

// [DR-1.0.1 #108] SJ DGROUP 00A4-00B5: the sphere's and the cursor's names; "intro.bda" is
// sj_main's own array (bda_play cuts the caller's string: CP_106 D-5).
static const char str_sphere[] = "sphere";
static const char str_mou3_msh[] = "mou3.msh";

// [DR-1.0.1 #37] [DR-1.0.1 #108] Original: SJ main (CODE_04FA:0007). C-7, in the original's order:
// g_sound_enabled = 1 ([DR-1.0.1 #374] TA-1.0.1.12 §6 C4; CP_374 D-13), the decompression
// buffer's size, lib_init(3), the
// sphere at (133, 59) (NULL: AD-9 (p) 1, right after the load), the mode saved, the seed from
// brand_time, the 320 x 200 draw buffer with 50 update rectangles (its NULL kept: nothing reads
// the pointer), the preferences, song 0 with music on, the intro (its result ignored), the fade
// out and the black screen presented in full, the title sequence, the cursor MOU3 at (15, 180),
// the menu (its result ignored); then erasing on and the cursor, sphere and draw buffer freed (the
// pointers kept). With quit_to_dos it returns (X1); else the music stopped, video_shutdown
// unregistered, the handlers run, and E1 is proc_exec of SF3 with start mode 3. The "%ld" texts,
// execl and "EXEC FAILED" have no counterpart (proc_exec never returns).
void sj_main(void)
{
    SJ_TRACE_FN();
    static const ModuleRequest sf3 = {.module = MODULE_SF3, .sf3_start_mode = SJ_SF3_START_MODE};
    char intro[] = "intro.bda";
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    g_sound_enabled = 1; // [DR-1.0.1 #374]
    g_unpack_buf_size = SJ_UNPACK_SIZE;
    lib_init(SJ_VIDEO_MODE);
    g_sj.title_sphere = mda_load(str_sphere, SJ_SPHERE_X, SJ_SPHERE_Y);
    if (g_sj.title_sphere == NULL) {
        proc_fatal(FATAL_PORT, 0, "sj_main");
    }
    video_save_mode();
    brand_srand(&g_rand, (uint16_t)brand_time(NULL));
    g_sj.main_drawbuf =
        drawbuf_create(g_screen_width, g_screen_height, 0, SJ_N_UPDATE, 0, 0, &pos, &margin);
    prefs_load(&g_prefs);
    if (g_prefs.music != 0) {
        mel_music_play(SJ_SONG);
    }
    bda_play(intro, SJ_INTRO_DELAY);
    video_fade_out(SJ_FADE_FIRST, SJ_FADE_COUNT);
    gfx_fill_area(SJ_CLEAR_COLOR, 0, 0, SJ_CLEAR_X2, SJ_CLEAR_Y2);
    drawbuf_present_full();
    title_sequence();
    g_sj.mouse_cursor_image = msh_load(str_mou3_msh);
    if (g_sj.mouse_cursor_image == NULL) {
        error_exit(SJ_ERROR_MOU3);
    }
    mouse_set_cursor(g_sj.mouse_cursor_image);
    mouse_set_position(SJ_CURSOR_X, SJ_CURSOR_Y);
    title_menu();
    g_drawbuf_erase_enabled = 1;
    mem_free_wrapper(g_sj.mouse_cursor_image, NULL);
    mda_free(g_sj.title_sphere);
    drawbuf_free(g_sj.main_drawbuf);
    if (g_sj.quit_to_dos != 0) {
        return;
    }
    mel_music_stop();
    shutdown_unregister(video_shutdown);
    shutdown_run_all();
    proc_exec(&sf3);
}
