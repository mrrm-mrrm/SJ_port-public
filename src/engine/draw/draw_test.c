// [DR-1.0.1 #40] engine/draw's test support (engine/draw/draw_test.h; coding plan CP_40 D-7): its
// own object file, which sjport never references, so it links none of it. Port-only code.
#include "engine/draw/draw_test.h"
#include "draw_internal.h"

void draw_test_fail_alloc(int n) { draw_fail_countdown = n > 0 ? n : 0; }

int draw_test_live_blocks(void) { return draw_live_blocks; }

void draw_test_cursor(DrawTestCursor *out) { draw_cursor_peek(out); }

const uint8_t *draw_test_default_dac(void) { return draw_default_palette; }

// [DR-1.0.1 #68] CP_68 D-8.
void draw_test_clip_rect(RECT *out) { draw_clip_peek(out); }
