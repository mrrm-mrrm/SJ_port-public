// [DR-1.0.1 #77] Test support of module engine/text (TA-1.0.1.3 §4.12, AD-13; coding plan CP_77
// D-10; the pattern of engine/draw/draw_test.h): a public header for the unit tests and the probe
// only; game code never includes it. sjport calls none of it, so it links none of text_test.c.
#ifndef SJ_ENGINE_TEXT_TEXT_TEST_H
#define SJ_ENGINE_TEXT_TEXT_TEST_H

#include <stdbool.h>

// Makes folder, parents included, and writes TINY.FNT (height 5), NORMAL.FNT and LARGE.FNT (height
// 6) directly in it, one byte per glyph row, widths and glyphs of a formula of the test's own: not
// game data (REQ-1.0.1 NFR-7). False at the first failure. A caller that loads them makes the
// folder its installation (content_set_installation).
bool text_test_write_fonts(const char *folder);

#endif
