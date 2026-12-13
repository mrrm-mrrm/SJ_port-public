// [DR-1.0.1 #40] Test support of module engine/draw (coding plan CP_40 D-7; the pattern of
// engine/input/input_test.h): a public header for the unit tests and the probe only; game code
// never includes it. It fails a chosen allocation, counts the live blocks, reads the cursor's
// private state and gives the default VGA palette. sjport calls none of it, so it links none of
// draw_test.c.
#ifndef SJ_ENGINE_DRAW_DRAW_TEST_H
#define SJ_ENGINE_DRAW_DRAW_TEST_H

#include "engine/draw/draw.h"

#include <stdint.h>

// The n-th allocation from now fails (1: the next); 0: none fails.
void draw_test_fail_alloc(int n);

// The blocks engine/draw has allocated and not freed.
int draw_test_live_blocks(void);

// The cursor's private state: the descriptor (width, height, bits), the save-under (valid, its
// rectangle in bitmap coordinates) and the 400-byte save buffer.
typedef struct DrawTestCursor {
    int16_t width, height;
    const uint8_t *bits;
    uint8_t save_valid;
    RECT save_rect;
    const uint8_t *save_buf;
} DrawTestCursor;

void draw_test_cursor(DrawTestCursor *out);

// The 768 components video_init writes to the DAC: the VGA BIOS's mode-13h palette.
const uint8_t *draw_test_default_dac(void);

// [DR-1.0.1 #68] The clippers' private copy of clip_line_rect's rectangle (TA-1.0.1.3 §4.12).
void draw_test_clip_rect(RECT *out);

#endif
