// [DR-1.0.1 #27] [DR-1.0.1 #77] [DR-1.0.1 #78] Module engine/text: text output (TA-1.0.1 §3). The
// #27 anchor's check of AD-1's standard stays; #77 adds the fonts, the pen, the GUI colours,
// shadowed text, titles and the gauge (TA-1.0.1.3 §4.6; coding plan CP_77 D-1 to D-8). The
// originals: SJ_decomp src/common/text.c, font_draw.c, gui_text.c, game_util.c.
#include "engine/text/text.h"

// [DR-1.0.1 #77]
#include "engine/draw/draw.h"
// [DR-1.0.1 #78]
#include "engine/events/events.h"
#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"

#include <stddef.h>
#include <stdint.h>
// [DR-1.0.1 #78]
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #77] TA-1.0.1.3 §4.6, AD-3: FONT lies on the loaded file without padding.
_Static_assert(offsetof(FONT, glyphs) == 0x62, "TA-1.0.1.3 §4.6: the glyphs start at 62h");
_Static_assert(sizeof(FONT) == 0x62, "TA-1.0.1.3 §4.6: FONT is the 62h-byte header");

// [DR-1.0.1 #77] The program image's colours (SJ_decomp src/common/gui.c; CP_77 D-8).
enum { TEXT_LIGHT = 0x14, TEXT_FACE = 0x17, TEXT_DARK = 0x1E, TEXT_TITLE = 0x0F };

// [DR-1.0.1 #77] CP_77 D-8: GLOBALS.tsv's init is yes for the colours and no for the rest.
FONT *g_font, *g_font_tiny, *g_font_normal, *g_font_large;
int16_t g_text_x, g_text_y, g_text_left;
int16_t g_gui_color_light = TEXT_LIGHT;
int16_t g_gui_color_face = TEXT_FACE;
int16_t g_gui_color_dark = TEXT_DARK;

// [DR-1.0.1 #78] The text window's rectangle and first image (CP_78 D-1, D-2; asm 15a7b-15a93).
enum {
    TEXTWIN_X1 = 8,
    TEXTWIN_Y1 = 150,
    TEXTWIN_X2 = 311,
    TEXTWIN_Y2 = 192,
    TEXTWIN_TEXT_X = 11,
    TEXTWIN_LAST_LINE = 6,
    TEXTWIN_MAX_WIDTH = 300
};
int16_t g_textwin_line;
int16_t g_textwin_last_line = TEXTWIN_LAST_LINE;

// [DR-1.0.1 #77] CP_77 D-3: the low 16 bits as signed, as the original's 16-bit registers leave a
// sum, without C's implementation-defined conversion of an out-of-range value.
static int16_t text_s16(int32_t v)
{
    uint16_t low = (uint16_t)((uint32_t)v & 0xFFFFu);
    return low < 0x8000u ? (int16_t)low : (int16_t)((int32_t)low - 0x10000);
}

// [DR-1.0.1 #77] CP_77 D-3: the original's arithmetic shift by one (asm 152a2, 152a7, 152d3),
// rounding down, without C's implementation-defined >> of a negative value.
static int16_t text_sar1(int16_t v)
{
    return v >= 0 ? (int16_t)(v / 2) : (int16_t)(-(((int32_t)1 - v) / 2));
}

// [DR-1.0.1 #77] CP_77 D-2: AD-12 (a) restated over the public g_gfx_target_*, the same test as
// draw_internal.h's draw_target_bytes and draw_target_put: a write outside the bitmap is dropped.
static void text_put(int64_t off, uint8_t v)
{
    if (g_gfx_target_bits == NULL || g_gfx_target_stride <= 0 || g_gfx_target_rows <= 0) {
        return;
    }
    if (off >= 0 && off < (int64_t)g_gfx_target_stride * g_gfx_target_rows) {
        g_gfx_target_bits[off] = v;
    }
}

// [DR-1.0.1 #77] TA-1.0.1.3 §4.6.
// Original: SJ font_load (CODE_0975:0004)
FONT *font_load(const char *name)
{
    SJ_TRACE_FN();
    FONT *font = file_load(name);
    if (font != NULL) {
        g_font = font;
    }
    return font;
}

// [DR-1.0.1 #77] TA-1.0.1.3 §4.6.
// Original: SJ font_set (CODE_0975:0045)
void font_set(FONT *font)
{
    SJ_TRACE_FN();
    g_font = font;
}

// [DR-1.0.1 #77] CP_77 D-8; port-only, so no trace (TA-1.0.1.3 AD-3, AD-12 (e)).
FONT *text_font(int16_t index)
{
    switch (index) {
    case 0:
        return g_font_tiny;
    case 1:
        return g_font_normal;
    case 2:
        return g_font_large;
    default:
        proc_fatal(FATAL_PORT, 0, "text_font");
    }
}

// [DR-1.0.1 #77] CP_77 D-3.
// Original: SJ text_move_to (CODE_0975:0059)
void text_move_to(int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    g_text_x = text_s16((int32_t)x + g_gfx_target_origin_x);
    g_text_left = g_text_x;
    g_text_y = text_s16((int32_t)y + g_gfx_target_origin_y);
}

// [DR-1.0.1 #77] CP_77 D-3, D-5.
// Original: SJ text_width (CODE_0975:0077)
int16_t text_width(const char *s)
{
    SJ_TRACE_FN();
    int16_t sum = 0;
    for (; *s != '\0'; s++) {
        sum = text_s16((int32_t)sum + font_char_width(*s));
    }
    return sum;
}

// [DR-1.0.1 #77] TA-1.0.1.3 §4.6.
// Original: SJ text_draw (CODE_0975:00A3)
void text_draw(const char *s)
{
    SJ_TRACE_FN();
    for (; *s != '\0'; s++) {
        font_draw_char(*s);
    }
}

// [DR-1.0.1 #77] CP_77 D-6: the character as unsigned (AD-12 (e)), the row offset in 64 bits and
// never recomputed from a wrapped y, every pixel through text_put (AD-12 (a)). The advance wraps to
// 16 bits and not to 8 (asm 15f3a-15f3e), so a width of FFh moves 256 where font_char_width says 0.
// Original: SJ font_draw_char (CODE_05E1:0008)
void font_draw_char(char c)
{
    SJ_TRACE_FN();
    uint8_t b = (uint8_t)c;
    if (b == '\r') {
        g_text_x = g_text_left;
        return;
    }
    if (b == '\n') {
        g_text_y = text_s16((int32_t)g_text_y + g_font->height + 1);
        return;
    }
    if (b < 0x20 || b > 0x7F) {
        return;
    }
    size_t index = (size_t)b - 0x20;
    size_t height = g_font->height;
    size_t row_bytes = g_font->row_bytes;
    const uint8_t *glyph = g_font->glyphs + height * row_bytes * index;
    uint8_t color = (uint8_t)g_gfx_color;
    int64_t row_off = (int64_t)g_text_y * g_gfx_target_stride + g_text_x;
    for (size_t row = 0; row < height; row++) {
        int64_t off = row_off;
        for (size_t col = 0; col < row_bytes; col++) {
            uint8_t bits = *glyph++;
            for (uint8_t mask = 0x80; mask != 0; mask = (uint8_t)(mask >> 1), off++) {
                if ((bits & mask) != 0) {
                    text_put(off, color);
                }
            }
        }
        row_off += g_gfx_target_stride;
    }
    g_text_x = text_s16((int32_t)g_text_x + g_font->widths[index] + 1);
}

// [DR-1.0.1 #77] CP_77 D-5: LF and CR keep the original's read past the widths, the loaded file's
// byte at offset 2 + (uint8_t)(c - 20h), ECh or EFh, through a byte pointer that the sanitizer's
// bounds check has no size for; the result is asm's inc al with AH 0, so FFh gives 0.
// Original: SJ font_char_width (CODE_05E1:00E8)
int16_t font_char_width(char c)
{
    SJ_TRACE_FN();
    uint8_t b = (uint8_t)c;
    uint8_t v;
    if (b >= 0x20 && b <= 0x7F) {
        v = g_font->widths[b - 0x20];
    } else if (b == '\n' || b == '\r') {
        v = ((const uint8_t *)g_font)[2 + (uint8_t)(b - 0x20)];
    } else {
        v = g_font->row_bytes;
    }
    return (uint8_t)(v + 1);
}

// [DR-1.0.1 #77] CP_77 D-3, D-7.
// Original: SJ text_draw_shadowed (CODE_0520:000B)
void text_draw_shadowed(int16_t x, int16_t y, int16_t color, const char *text)
{
    SJ_TRACE_FN();
    gfx_set_color(g_gui_color_dark);
    text_move_to(x, y);
    text_draw(text);
    gfx_set_color(color);
    text_move_to(text_s16((int32_t)x - 1), text_s16((int32_t)y - 1));
    text_draw(text);
}

// [DR-1.0.1 #77] CP_77 D-3, D-7: the original's order and 16-bit arithmetic (asm 15289-1534c); the
// lines go through gfx_line, so they ignore the margins and a reversed span is swapped.
// Original: SJ gui_draw_title (CODE_0520:0059)
void gui_draw_title(int16_t width, int16_t x, int16_t y, const char *text)
{
    SJ_TRACE_FN();
    int16_t tw = text_width(text);
    int16_t centre = text_s16((int32_t)text_sar1(width) - text_sar1(tw));
    text_draw_shadowed(text_s16((int32_t)x + centre + 5), y, TEXT_TITLE, text);
    int16_t room = text_sar1(text_s16((int32_t)width - tw - 5));
    if (room <= 0) {
        return;
    }
    gfx_set_color(g_gui_color_dark);
    int16_t line_y = text_s16((int32_t)y - 1);
    int16_t left = text_s16((int32_t)x + 5);
    int16_t left_end = text_s16((int32_t)left + room - 2);
    int16_t right = text_s16((int32_t)x + tw + centre + 7);
    int16_t right_end = text_s16((int32_t)right + room - 4);
    for (int i = 0; i < 3; i++) {
        gfx_line(left, line_y, left_end, line_y);
        gfx_line(right, line_y, right_end, line_y);
        line_y = text_s16((int32_t)line_y + 2);
    }
}

// [DR-1.0.1 #77] CP_77 D-3, D-7: the primitives in the original's order, so the face and the fill
// take gfx_fill_rect's double margin and a fill's reversed x2 < x1 is swapped by gfx_hline.
// Original: SJ gui_draw_bar (CODE_058B:008D)
void gui_draw_bar(int16_t x, int16_t y, int16_t color, int16_t width, int16_t fill)
{
    SJ_TRACE_FN();
    RECT r = {x, text_s16((int32_t)y - 1), text_s16((int32_t)x + width), text_s16((int32_t)y + 4)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    gfx_set_color(g_gui_color_dark);
    gfx_line(r.x1, r.y1, r.x2, r.y1);
    gfx_line(r.x2, r.y1, r.x2, r.y2);
    gfx_set_color(g_gui_color_light);
    gfx_line(r.x1, r.y2, r.x2, r.y2);
    gfx_line(r.x1, r.y2, r.x1, r.y1);
    if (fill <= 0) {
        return;
    }
    r.x1 = text_s16((int32_t)r.x1 + 1);
    r.y1 = text_s16((int32_t)r.y1 + 1);
    r.x2 = text_s16((int32_t)x + fill - 1);
    r.y2 = text_s16((int32_t)r.y2 - 1);
    gfx_set_color(color);
    gfx_fill_rect(&r);
}

// [DR-1.0.1 #78] CP_78 D-2, the asm's order; TA-1.0.1.3 §4.5's emission comes last.
// Original: SJ textwin_print_line (CODE_058B:0179)
void textwin_print_line(const char *text, int16_t color)
{
    SJ_TRACE_FN();
    RECT r = {TEXTWIN_X1, TEXTWIN_Y1, TEXTWIN_X2, TEXTWIN_Y2};
    if (text == NULL) {
        gfx_fill_area(0, TEXTWIN_X1, TEXTWIN_Y1, TEXTWIN_X2, TEXTWIN_Y2);
        g_textwin_line = 0;
        g_textwin_last_line = color;
        drawbuf_mark_dirty(&r);
        return;
    }
    int16_t height = g_font->height;
    if (g_textwin_line > g_textwin_last_line) {
        g_textwin_line = g_textwin_last_line;
        mouse_cursor_erase();
        gfx_scroll_area((int16_t)-height, TEXTWIN_X1, TEXTWIN_Y1, TEXTWIN_X2, TEXTWIN_Y2);
        drawbuf_mark_dirty(&r);
    }
    int16_t y = text_s16((int32_t)g_textwin_line * height + TEXTWIN_Y1);
    text_move_to(TEXTWIN_TEXT_X, y);
    gfx_set_color(color);
    text_draw(text);
    r.x1 = TEXTWIN_TEXT_X;
    r.y1 = y;
    r.x2 = TEXTWIN_X2;
    r.y2 = text_s16((int32_t)y + height);
    drawbuf_mark_dirty(&r);
    g_textwin_line = text_s16((int32_t)g_textwin_line + 1);
    DomainEvent ev = {EV_TEXT_LINE, text};
    events_emit(&ev);
}

// [DR-1.0.1 #78] CP_78 D-3, the asm's loop (15b77-15c5e): one text_width per test, signed. A width
// above 300 means two characters at least and a one-character prefix is at most 255 px, so the cut
// stops at 1 or above. The search is the original's walk, bounded at the string's start.
// Original: SJ textwin_print (CODE_058B:0287)
void textwin_print(char *text, int16_t color)
{
    SJ_TRACE_FN();
    if (text == NULL) {
        textwin_print_line(NULL, color);
        return;
    }
    if (text_width(text) <= TEXTWIN_MAX_WIDTH) {
        textwin_print_line(text, color);
        return;
    }
    size_t cut = strlen(text) - 1;
    char saved = text[cut];
    text[cut] = '\0';
    while (text_width(text) > TEXTWIN_MAX_WIDTH) {
        text[cut] = saved;
        cut--;
        saved = text[cut];
        text[cut] = '\0';
    }
    text[cut] = saved;
    size_t after = cut + 1;
    while (after > 0 && text[after - 1] != ' ') {
        after--;
    }
    if (after > 0) {
        text[after - 1] = '\0';
        textwin_print_line(text, color);
        textwin_print_line(text + after, color);
        return;
    }
    // AD-12 (g): no space at or before the cut. The second line starts with the cut's character,
    // and the buffer ends whole (CP_78 D-3, R-3).
    text[cut] = '\0';
    textwin_print_line(text, color);
    text[cut] = saved;
    textwin_print_line(text + cut, color);
}

// [DR-1.0.1 #77] [DR-1.0.1 #78] CP_77 D-8, CP_78 D-4: the program image; port-only, so no trace,
// and it frees nothing (TA-1.0.1.3 §4.1: mem_reset owns the blocks).
void text_reset(void)
{
    g_font = NULL;
    g_font_tiny = NULL;
    g_font_normal = NULL;
    g_font_large = NULL;
    g_text_x = 0;
    g_text_y = 0;
    g_text_left = 0;
    g_gui_color_light = TEXT_LIGHT;
    g_gui_color_face = TEXT_FACE;
    g_gui_color_dark = TEXT_DARK;
    g_textwin_line = 0;
    g_textwin_last_line = TEXTWIN_LAST_LINE;
}
