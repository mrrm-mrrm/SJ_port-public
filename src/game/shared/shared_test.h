// [DR-1.0.1 #104] Test support of module game/shared (TA-1.0.1.4 §4.9; coding plan CP_104 D-1; the
// pattern of engine/draw/draw_test.h): a public header for the unit tests only; game code never
// includes it. It reads and sets the scroller's six private globals (TA-1.0.1.4 §4.3 State), which
// scroller.c keeps file-static under the original's names. sjport calls none of it, so it links
// none of shared_test.c.
#ifndef SJ_GAME_SHARED_SHARED_TEST_H
#define SJ_GAME_SHARED_SHARED_TEST_H

#include "engine/draw/draw.h"

#include <stdint.h>

// g_scroll_redraw, g_scroll_pos, g_scroll_step, g_scroll_delay, g_scroll_next_tick, g_scroll_song.
typedef struct SharedTestScroller {
    int16_t redraw;
    POINT pos[2];
    POINT step[2];
    int16_t delay;
    uint16_t next_tick;
    int16_t song;
} SharedTestScroller;

// The six globals into *out.
void shared_test_scroller(SharedTestScroller *out);

// The six globals set from *in.
void shared_test_scroller_set(const SharedTestScroller *in);

#endif
