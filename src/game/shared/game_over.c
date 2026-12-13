// [DR-1.0.1 #142] [DR-1.0.1 #345] game/shared's game_over: game/shared's, since SF3 and C10's OTC
// both call it (TA-1.0.1 §3; TA-1.0.1.11 AD-1). #142 gave it a stub (TA-1.0.1.6 §4.8; coding plan
// CP_142 D-8); #345 ports it (TA-1.0.1.11 §4.6, AD-11, AD-12; coding plan CP_345 F-1-F-9, D-1):
// SJ_decomp src/common/game_over_otc_sf3.c, read with the disassembly (work/xmatch/disasm_sf3.txt
// 94236-94354), its steps in the original's order, ending in the request to SJ. A reason outside
// 0-5, past or before the original's five names, is FATAL_PORT at entry (AD-12; F-2). The
// original's "music" and "video" names, execl's arguments and error_exit(7Eh) have no counterpart
// (F-3): shutdown_unregister takes the handler only, and proc_exec does not return. The texts are
// the binary's (SF3 DGROUP 1BE2-1C30).
#include "game/shared/shared.h"

#include "audio/audio.h"
#include "engine/anim/anim.h"
#include "engine/draw/draw.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stddef.h>
#include <stdint.h>

// [DR-1.0.1 #345] CP_345 D-1: the disassembly's numbers. The finale's reason, the last reason; the
// finale's decompression buffer (FA00h); the draw buffer's 10 update rectangles and no erase
// buffer; the fade over entries 0-FFh; the fill's colour 0 over (0, 0)-(13Fh, C7h); the BDA's
// delay 10; the finale's song 0 and the pictures' song 5; one picture each; the scroll's delay 0
// (the scroller's default).
enum {
    GAME_OVER_FINALE = 5,
    GAME_OVER_LAST = 5,
    GAME_OVER_UNPACK_SIZE = 64000,
    GAME_OVER_N_UPDATE = 10,
    GAME_OVER_UNUSED = 0,
    GAME_OVER_ERASE_SIZE = 0,
    GAME_OVER_N_ERASE = 0,
    GAME_OVER_FADE_FIRST = 0,
    GAME_OVER_FADE_COUNT = 0x100,
    GAME_OVER_FILL_COLOR = 0,
    GAME_OVER_FILL_X1 = 0,
    GAME_OVER_FILL_Y1 = 0,
    GAME_OVER_FILL_X2 = 0x13F,
    GAME_OVER_FILL_Y2 = 0xC7,
    GAME_OVER_BDA_DELAY = 10,
    GAME_OVER_FINALE_SONG = 0,
    GAME_OVER_SONG = 5,
    GAME_OVER_COUNT = 1,
    GAME_OVER_DELAY = 0
};

// [DR-1.0.1 #345] SF3 DGROUP 1BCE-1BFF: the pictures by reason, 0 the hull, 1 the air, 2 no caller
// the port reaches (GD-1.0.1 RL-4), 3 OTC's lost fight, 4 the sun; then the background and the
// finale's picture (1C0C, 1C23).
static const char *const game_over_pictures[GAME_OVER_FINALE] = {"defsf", "defna", "defen", "defoh",
                                                                 "defsn"};
static const char str_nebula1_pcx[] = "nebula1.pcx";
static const char str_finale[] = "finale";

// [DR-1.0.1 #345] CP_345 F-1-F-9. [DR-1.0.1 #374] The two writes of g_sound_enabled are C12's
// (TA-1.0.1.11 §6 C1; TA-1.0.1.12 §5 step 4; CP_374 D-13): the flag 0 around lib_init(-1) keeps
// the module's started Mel, and its song plays through the ending; video_load_mode and
// video_shutdown are empty (TA-1.0.1.1 AD-6). The draw buffer's position and margin are the
// original's two statics, {0, 0} each, here locals as nothing else reads them. Writes no file
// (TA-1.0.1.11 §4.2 E4, E5; F-7). [DR-1.0.1 #355] The comment reworded.
// Original: SF3 game_over (OVL09:0000); OTC game_over (OVL30:0000) is the same code
void game_over(int16_t reason)
{
    SJ_TRACE_FN();
    // F-2: the original read pictures[reason] from its stack copy with no bound check.
    if (reason < 0 || reason > GAME_OVER_LAST) {
        proc_fatal(FATAL_PORT, 0, "game_over");
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    mouse_hide();
    mel_music_stop();
    shutdown_unregister(sound_shutdown);
    shutdown_unregister(video_shutdown);
    shutdown_run_all();
    g_sound_enabled = 0; // [DR-1.0.1 #374]
    if (reason == GAME_OVER_FINALE) {
        g_unpack_buf_size = GAME_OVER_UNPACK_SIZE;
    }
    lib_init(-1);
    DRAWBUF *db =
        drawbuf_create(g_screen_width, g_screen_height, GAME_OVER_UNUSED, GAME_OVER_N_UPDATE,
                       GAME_OVER_ERASE_SIZE, GAME_OVER_N_ERASE, &pos, &margin);
    if (reason == GAME_OVER_FINALE) {
        video_fade_out(GAME_OVER_FADE_FIRST, GAME_OVER_FADE_COUNT);
        gfx_fill_area(GAME_OVER_FILL_COLOR, GAME_OVER_FILL_X1, GAME_OVER_FILL_Y1, GAME_OVER_FILL_X2,
                      GAME_OVER_FILL_Y2);
        drawbuf_present_full();
        mel_music_play(GAME_OVER_FINALE_SONG);
        // F-4: bda_play cuts the extension in this string, so it is filled on every call.
        char finale_bda[] = "finale.bda";
        (void)bda_play(finale_bda, GAME_OVER_BDA_DELAY);
        decomp_buffer_free();
        scroller_run(NULL, str_finale, GAME_OVER_COUNT, GAME_OVER_FINALE_SONG, GAME_OVER_DELAY);
    } else {
        scroller_run(str_nebula1_pcx, game_over_pictures[reason], GAME_OVER_COUNT, GAME_OVER_SONG,
                     GAME_OVER_DELAY);
    }
    drawbuf_free(db);
    g_sound_enabled = 1; // [DR-1.0.1 #374]
    sound_shutdown();
    video_load_mode();
    video_shutdown();
    proc_exec(&(ModuleRequest){.module = MODULE_SJ});
}
