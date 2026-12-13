// [DR-1.0.1 #27] [DR-1.0.1 #40] Module engine/draw (TA-1.0.1 §3; TA-1.0.1.1 §4.5, AD-1, AD-6;
// coding plan CP_40 D-1, D-6, D-7): the allocation wrapper of the draw buffers with its test
// countdown and live count, and draw_reset, the program image of the whole module. The parts:
// draw_video.c (the video module), draw_drawbuf.c (g_screen and the draw buffers), draw_cursor.c
// (the software cursor), draw_palette.c (the default VGA palette).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include <stdlib.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #40] D-7: the countdown (0: no failure; n: the n-th allocation from now fails) and
// the blocks allocated and not freed.
int draw_fail_countdown;
int draw_live_blocks;

// [DR-1.0.1 #40] D-4, D-7: calloc of at least 1 byte (calloc(0) may give NULL), counted.
void *draw_alloc(size_t size)
{
    if (draw_fail_countdown > 0) {
        draw_fail_countdown--;
        if (draw_fail_countdown == 0) {
            return NULL;
        }
    }
    void *p = calloc(1, size > 0 ? size : 1);
    if (p != NULL) {
        draw_live_blocks++;
    }
    return p;
}

// [DR-1.0.1 #40] D-7.
void draw_free_block(void *p)
{
    if (p != NULL) {
        free(p);
        draw_live_blocks--;
    }
}

// [DR-1.0.1 #40] [DR-1.0.1 #68] [DR-1.0.1 #71] D-6 (TA-1.0.1 §4.2, TA-1.0.1.1 §4.5): every buffer
// linked after g_screen_drawbuf freed, then the image: g_screen_drawbuf zero, current
// &g_screen_drawbuf, save-under 7, the target, g_palette, the video variables and the DAC parameter
// 0, the default arrow, no saved cursor; g_screen and host's screen and DAC kept. No pump, no
// present. #68 (TA-1.0.1.3 §4.11; CP_68 D-8): g_gfx_color and the clippers' copy 0. #71 (CP_71
// D-8): the decompression buffer's pointer dropped, its size and ids at the image.
void draw_reset(void)
{
    draw_drawbuf_reset();
    draw_video_reset();
    draw_cursor_reset();
    draw_gfx_reset();
    draw_clip_reset();
    draw_msh_reset();
    // [DR-1.0.1 #72] CP_72 D-1: both picture sizes 0.
    draw_pcx_reset();
}
