// [DR-1.0.1 #27] [DR-1.0.1 #77] [DR-1.0.1 #78] Public header of module engine/text: text output
// (TA-1.0.1 §3). #77 fills it with TA-1.0.1.3 §4.6 without the text window, which #78 adds (coding
// plans CP_77, CP_78).
#ifndef SJ_ENGINE_TEXT_TEXT_H
#define SJ_ENGINE_TEXT_TEXT_H

// [DR-1.0.1 #77]
#include <stdint.h>

// [DR-1.0.1 #77] The .FNT file as loaded (TA-1.0.1.3 AD-3): bytes only, so it lies on the file
// without padding. MSVC's C4200 calls the flexible array an extension, which it is not in C17
// (CP_77 D-4).
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
typedef struct FONT {
    uint8_t height, row_bytes, widths[96], glyphs[];
} FONT;
#ifdef _MSC_VER
#pragma warning(pop)
#endif

// [DR-1.0.1 #77] The current font and the three lib_init loads.
extern FONT *g_font, *g_font_tiny, *g_font_normal, *g_font_large;

// [DR-1.0.1 #77] The pen, in bitmap coordinates; g_text_left is where CR returns to.
extern int16_t g_text_x, g_text_y, g_text_left;

// [DR-1.0.1 #77] The GUI's three colours (TA-1.0.1.3 AD-1).
extern int16_t g_gui_color_light, g_gui_color_face, g_gui_color_dark;

// [DR-1.0.1 #77] Loads a font file whole and makes a loaded font current; NULL when the file is
// not there, g_font then unchanged. The contents are not checked.
FONT *font_load(const char *name);

// [DR-1.0.1 #77] Makes font current.
void font_set(FONT *font);

// [DR-1.0.1 #77] Port-only (TA-1.0.1.3 AD-3): 0 tiny, 1 normal, 2 large; any other index is
// proc_fatal(FATAL_PORT, 0, "text_font").
FONT *text_font(int16_t index);

// [DR-1.0.1 #77] The pen to (x, y) of the target's drawable area, and CR's column with it.
void text_move_to(int16_t x, int16_t y);

// [DR-1.0.1 #77] The sum of s's font_char_width, in 16 bits.
int16_t text_width(const char *s);

// [DR-1.0.1 #77] Draws s at the pen with font_draw_char.
void text_draw(const char *s);

// [DR-1.0.1 #77] Draws c at the pen in g_gfx_color, bounded by TA-1.0.1.3 AD-12 (a); CR and LF
// move the pen; any other character outside 20h-7Fh does nothing (AD-12 (e)). Marks nothing dirty.
void font_draw_char(char c);

// [DR-1.0.1 #77] The pen advance of c in g_font, 0-255 (TA-1.0.1.3 §4.6, AD-12 (e)).
int16_t font_char_width(char c);

// [DR-1.0.1 #77] text at (x, y) in g_gui_color_dark, then at (x - 1, y - 1) in color.
void text_draw_shadowed(int16_t x, int16_t y, int16_t color, const char *text);

// [DR-1.0.1 #77] A title centred in a width-pixel band at (x, y), with three dark lines each side
// when there is room.
void gui_draw_title(int16_t width, int16_t x, int16_t y, const char *text);

// [DR-1.0.1 #77] A bar gauge (x, y - 1)-(x + width, y + 4), filled to fill in color when fill > 0.
// Marks nothing dirty.
void gui_draw_bar(int16_t x, int16_t y, int16_t color, int16_t width, int16_t fill);

// [DR-1.0.1 #78] The text window (8, 150)-(311, 192): the next line and the last line's index.
extern int16_t g_textwin_line, g_textwin_last_line;

// [DR-1.0.1 #78] One line at (11, 150 + line x height) in color, the window scrolled up one font
// height first when the line has passed the last one; emits EV_TEXT_LINE after it. text NULL clears
// the window, sets line 0, makes color the last line's index, and emits nothing.
void textwin_print_line(const char *text, int16_t color);

// [DR-1.0.1 #78] textwin_print_line, a text wider than 300 px split once at the last space at or
// before the cut (a NUL is left there), or at the cut when there is none (TA-1.0.1.3 AD-12 (g)).
void textwin_print(char *text, int16_t color);

// [DR-1.0.1 #77] [DR-1.0.1 #78] Port-only: restores the fonts, the pen, the colours and the text
// window to the program image (the blocks belong to mem_reset: TA-1.0.1.3 §4.1, §4.11).
void text_reset(void);

#endif
