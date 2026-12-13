// [DR-1.0.1 #78] text.window (TA-1.0.1.3 §4.5, §4.6, AD-12 (g), §8; coding plan CP_78 §4): the text
// window's lines, scroll, clear and split, one EV_TEXT_LINE per line drawn, the reset and the trace
// counts. Expected values are literals worked from CP_78 §2 and the disassembly, never computed by
// engine/text. The texts of the split cases sit in exact-size malloc blocks, so a read before or
// past one is an ASan report. Deterministic, virtual time, host headless. Each case's name is its
// row of CP_78 §4.
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

enum { FONT_HEADER = 98, PREFILL = 0xEE, INK = 0x34, COLOR = 0x1234 };

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))

// -------------------------------------------------------------------------------- the fixtures

// The case's malloc blocks, freed by the next case's start.
static void *blocks[64];
static size_t blocks_n;

static void *block(size_t size)
{
    void *p = malloc(size);
    if (p == NULL || blocks_n >= NSYM(blocks)) {
        exit(98);
    }
    blocks[blocks_n++] = p;
    return p;
}

static DRAWBUF *g_db;

static uint8_t want[70000];

static size_t want_size(void) { return (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows; }

static void want_clear(void) { memset(want, PREFILL, want_size()); }

static void want_at(int x, int y, uint8_t v) { want[y * g_gfx_target_stride + x] = v; }

static void want_rect(int x1, int y1, int x2, int y2, uint8_t v)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            want_at(x, y, v);
        }
    }
}

static void want_bar(int x, int y, int rows) { want_rect(x, y, x, y + rows - 1, INK); }

static bool target_is_want(void) { return memcmp(g_gfx_target_bits, want, want_size()) == 0; }

static int pending(const DRAWBUF *db)
{
    int n = 0;
    for (int i = 0; i < db->n_update; i++) {
        n += db->update[i].flag != 0;
    }
    return n;
}

// The n-th pending update record is (x1, y1, x2, y2).
static bool mark_is(int n, int x1, int y1, int x2, int y2)
{
    for (int i = 0; i < g_db->n_update; i++) {
        if (g_db->update[i].flag != 0 && n-- == 0) {
            const RECT *r = &g_db->update[i].r;
            return r->x1 == x1 && r->y1 == y1 && r->x2 == x2 && r->y2 == y2;
        }
    }
    return false;
}

// The log: what the subscriber saw of each event, at its emission.
typedef struct LogRow {
    DomainEventKind kind;
    int pending;
    int16_t line;
    uint8_t byte;
    char text[512];
} LogRow;

static LogRow log_rows[16];
static size_t log_n;

static void log_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (log_n >= NSYM(log_rows)) {
        exit(98);
    }
    LogRow *row = &log_rows[log_n++];
    row->kind = ev->kind;
    snprintf(row->text, sizeof row->text, "%s", ev->text);
    row->line = g_textwin_line;
    row->pending = pending(g_db);
    row->byte = g_gfx_target_bits[150 * g_gfx_target_stride + 11];
}

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    for (size_t i = 0; i < blocks_n; i++) {
        free(blocks[i]);
    }
    blocks_n = 0;
    log_n = 0;
    events_subscribe(log_event, NULL);
    return true;
}

// F-FONT(h, rb): 98 + 96 x h x rb zeroed bytes in an exact-size block.
static FONT *ffont(uint8_t h, uint8_t rb)
{
    size_t size = FONT_HEADER + (size_t)96 * h * rb;
    uint8_t *b = block(size);
    memset(b, 0, size);
    b[0] = h;
    b[1] = rb;
    return (FONT *)b;
}

static void set_width(FONT *f, char c, uint8_t w) { ((uint8_t *)f)[2 + (uint8_t)c - 0x20] = w; }

static void set_glyph(FONT *f, char c, size_t byte, uint8_t v)
{
    size_t glyph = (size_t)((uint8_t)c - 0x20) * f->height * f->row_bytes;
    ((uint8_t *)f)[FONT_HEADER + glyph + byte] = v;
}

// An h-row font whose A is a bar of h rows, advance 4, and whose space is empty, advance 4.
static FONT *fbar(uint8_t h)
{
    FONT *f = ffont(h, 1);
    set_width(f, 'A', 3);
    set_width(f, ' ', 3);
    for (size_t r = 0; r < h; r++) {
        set_glyph(f, 'A', r, 0x80);
    }
    return f;
}

// F-W: no glyph bits; advance 10 for A, B and space, 1 for a, 255 for W.
static FONT *fw(void)
{
    FONT *f = ffont(1, 1);
    set_width(f, 'A', 9);
    set_width(f, 'B', 9);
    set_width(f, ' ', 9);
    set_width(f, 'a', 0);
    set_width(f, 'W', 254);
    return f;
}

static bool tgt(int16_t mx, int16_t my)
{
    POINT pos = {0, 0};
    POINT margin = {mx, my};
    g_db = drawbuf_create(320, 200, 0, 50, 0, 0, &pos, &margin);
    if (g_db == NULL) {
        return false;
    }
    memset(g_db->bits, PREFILL, want_size());
    drawbuf_present();
    want_clear();
    gfx_set_color(COLOR);
    return true;
}

// T320, colour 1234h, the given font current.
static bool case_start(FONT *(*make)(void))
{
    if (!start() || !tgt(0, 0)) {
        return false;
    }
    font_set(make());
    return true;
}

static FONT *f6(void) { return fbar(6); }

// A text in an exact-size block from a spec of character and count pairs, '_' being a space:
// "A29_1B2" is 29 As, a space, 2 Bs.
static char *spec(const char *s)
{
    size_t n = 0;
    for (const char *p = s; *p != '\0';) {
        char *end = NULL;
        n += strtoul(p + 1, &end, 10);
        p = end;
    }
    char *out = block(n + 1);
    size_t at = 0;
    for (const char *p = s; *p != '\0';) {
        char c = *p == '_' ? ' ' : *p;
        char *end = NULL;
        size_t count = strtoul(p + 1, &end, 10);
        memset(out + at, c, count);
        at += count;
        p = end;
    }
    out[n] = '\0';
    return out;
}

static bool event_is(size_t i, const char *text)
{
    return i < log_n && log_rows[i].kind == EV_TEXT_LINE && strcmp(log_rows[i].text, text) == 0;
}

// The window's rectangle as the clear and the scroll's vacated rows leave it.
static void want_window_clear(void) { want_rect(8, 150, 311, 192, 0); }

// One scroll of 6 over a prefilled window: the vacated 7 rows.
static void want_scrolled_prefill(void) { want_rect(8, 186, 311, 192, 0); }

// --------------------------------------------------------------------------------- print_line

UTEST(window, LIN_1_one_line)
{
    ASSERT_TRUE(case_start(f6));
    // The argument, not the colour already current, draws the line (review of #78, finding 1).
    gfx_set_color(0);
    textwin_print_line("A", 0x5678);
    want_rect(11, 150, 11, 155, 0x78);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(15, g_text_x);
    EXPECT_EQ(150, g_text_y);
    EXPECT_EQ(11, g_text_left);
    EXPECT_EQ(0x5678, g_gfx_color);
    EXPECT_EQ(1, g_textwin_line);
    EXPECT_EQ(1, pending(g_db));
    EXPECT_TRUE(mark_is(0, 11, 150, 311, 156));
}

UTEST(window, LIN_2_lines_are_height_apart)
{
    ASSERT_TRUE(case_start(f6));
    static const int16_t ys[3] = {150, 156, 162};
    for (int i = 0; i < 3; i++) {
        textwin_print_line("A", COLOR);
        EXPECT_EQ(ys[i], g_text_y);
        want_bar(11, ys[i], 6);
    }
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(start());
    ASSERT_TRUE(tgt(0, 0));
    font_set(fbar(5));
    textwin_print_line("A", COLOR);
    EXPECT_EQ(150, g_text_y);
    textwin_print_line("A", COLOR);
    EXPECT_EQ(155, g_text_y);
    want_bar(11, 150, 5);
    want_bar(11, 155, 5);
    EXPECT_TRUE(target_is_want());
}

UTEST(window, LIN_3_empty_text)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line("", COLOR);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, pending(g_db));
    EXPECT_TRUE(mark_is(0, 11, 150, 311, 156));
    EXPECT_EQ(1, g_textwin_line);
    EXPECT_EQ(1u, log_n);
    EXPECT_TRUE(event_is(0, ""));
}

UTEST(window, MAR_1_margin_moves_the_pen_not_the_clear)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(tgt(4, 2));
    font_set(fbar(6));
    textwin_print_line("A", COLOR);
    want_bar(15, 152, 6);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, pending(g_db));
    EXPECT_TRUE(mark_is(0, 15, 152, 315, 158));
    textwin_print_line(NULL, 6);
    want_window_clear();
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(PREFILL, g_db->bits[151 * g_gfx_target_stride + 7]);
    EXPECT_EQ(PREFILL, g_db->bits[151 * g_gfx_target_stride + 312]);
    EXPECT_EQ(2, pending(g_db));
    EXPECT_TRUE(mark_is(1, 12, 152, 315, 194));
}

UTEST(window, SCR_1_the_last_line_does_not_scroll)
{
    ASSERT_TRUE(case_start(f6));
    g_textwin_line = 6;
    g_db->bits[160 * 320 + 20] = 0x55;
    want_at(20, 160, 0x55);
    textwin_print_line("A", COLOR);
    want_bar(11, 186, 6);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, pending(g_db));
    EXPECT_TRUE(mark_is(0, 11, 186, 311, 192));
    EXPECT_EQ(7, g_textwin_line);
}

UTEST(window, SCR_2_past_the_last_line_scrolls_once)
{
    ASSERT_TRUE(case_start(f6));
    g_textwin_line = 7;
    textwin_print_line("A", COLOR);
    want_scrolled_prefill();
    want_bar(11, 186, 6);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(2, pending(g_db));
    EXPECT_TRUE(mark_is(0, 8, 150, 311, 192));
    EXPECT_TRUE(mark_is(1, 11, 186, 311, 192));
    EXPECT_EQ(7, g_textwin_line);
    EXPECT_EQ(1u, log_n);
}

UTEST(window, SCR_3_the_scroll_moves_the_window_only)
{
    ASSERT_TRUE(case_start(f6));
    static const struct {
        int x, y;
        uint8_t v;
    } in[] = {{8, 156, 0x51}, {311, 156, 0x52}, {8, 191, 0x53}, {8, 192, 0x54},
              {7, 156, 0x61}, {312, 156, 0x62}, {8, 149, 0x63}, {8, 193, 0x64}};
    for (size_t i = 0; i < NSYM(in); i++) {
        g_db->bits[in[i].y * 320 + in[i].x] = in[i].v;
    }
    g_textwin_line = 7;
    textwin_print_line("A", COLOR);
    want_scrolled_prefill();
    want_bar(11, 186, 6);
    want_at(8, 150, 0x51);
    want_at(311, 150, 0x52);
    want_at(8, 185, 0x53);
    want_at(7, 156, 0x61);
    want_at(312, 156, 0x62);
    want_at(8, 149, 0x63);
    want_at(8, 193, 0x64);
    EXPECT_TRUE(target_is_want());
}

static FONT *f3(void) { return fbar(3); }

UTEST(window, SCR_4_the_scroll_is_one_font_height)
{
    ASSERT_TRUE(case_start(f3));
    g_textwin_line = 7;
    textwin_print_line("A", COLOR);
    want_rect(8, 189, 311, 192, 0);
    want_bar(11, 168, 3);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(PREFILL, g_db->bits[188 * 320 + 20]);
    EXPECT_TRUE(mark_is(1, 11, 168, 311, 171));
}

UTEST(window, SCR_5_nine_lines_keep_the_last_seven)
{
    ASSERT_TRUE(case_start(f6));
    for (int n = 0; n < 9; n++) {
        char text[16];
        memset(text, ' ', (size_t)n);
        text[n] = 'A';
        text[n + 1] = '\0';
        textwin_print_line(text, COLOR);
    }
    want_rect(8, 180, 311, 192, 0);
    for (int n = 2; n <= 8; n++) {
        want_bar(11 + 4 * n, 150 + 6 * (n - 2), 6);
    }
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(7, g_textwin_line);
}

UTEST(window, SCR_6_the_compare_is_signed)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line(NULL, -1);
    EXPECT_EQ(-1, g_textwin_last_line);
    textwin_print_line("A", COLOR);
    want_window_clear();
    want_bar(11, 144, 6);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(144, g_text_y);
    EXPECT_EQ(0, g_textwin_line);
}

UTEST(window, SCR_7_y_wraps_to_16_bits)
{
    ASSERT_TRUE(case_start(f6));
    g_textwin_line = 5500;
    g_textwin_last_line = 32767;
    textwin_print_line("A", COLOR);
    EXPECT_EQ(-32386, g_text_y);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(g_db));
    EXPECT_EQ(5501, g_textwin_line);
}

UTEST(window, CLR_1_the_clear)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line("A", COLOR);
    textwin_print_line("A", COLOR);
    size_t events = log_n;
    int16_t x = g_text_x;
    int16_t y = g_text_y;
    int16_t left = g_text_left;
    textwin_print_line(NULL, 3);
    want_window_clear();
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(PREFILL, g_db->bits[170 * 320 + 7]);
    EXPECT_EQ(PREFILL, g_db->bits[170 * 320 + 312]);
    EXPECT_EQ(PREFILL, g_db->bits[149 * 320 + 20]);
    EXPECT_EQ(PREFILL, g_db->bits[193 * 320 + 20]);
    EXPECT_EQ(0, g_textwin_line);
    EXPECT_EQ(3, g_textwin_last_line);
    EXPECT_EQ(0x1234, g_gfx_color);
    EXPECT_EQ(x, g_text_x);
    EXPECT_EQ(y, g_text_y);
    EXPECT_EQ(left, g_text_left);
    EXPECT_EQ(3, pending(g_db));
    EXPECT_TRUE(mark_is(2, 8, 150, 311, 192));
    EXPECT_EQ(events, log_n);
    textwin_print_line("A", COLOR);
    EXPECT_EQ(150, g_text_y);
    EXPECT_EQ(1, g_textwin_line);
}

UTEST(window, EV_1_one_event_per_line)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line("x", COLOR);
    textwin_print_line("yy", COLOR);
    textwin_print_line("zzz", COLOR);
    EXPECT_EQ(3u, log_n);
    EXPECT_TRUE(event_is(0, "x"));
    EXPECT_TRUE(event_is(1, "yy"));
    EXPECT_TRUE(event_is(2, "zzz"));
}

UTEST(window, EV_2_the_event_comes_last)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line("A", COLOR);
    ASSERT_EQ(1u, log_n);
    EXPECT_EQ(1, log_rows[0].line);
    EXPECT_EQ(INK, log_rows[0].byte);
    EXPECT_EQ(1, log_rows[0].pending);
}

static const uint8_t cursor_2x2[13] = {0, 0, 0, 0, 2, 0, 2, 0, 0, 0x77, 0x77, 0x77, 0x77};

static void show_cursor(void)
{
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    g_mouse_activity = 1;
    mouse_set_cursor(cursor_2x2);
    g_mouse_x = 100;
    g_mouse_y = 170;
    mouse_show();
}

static uint8_t cursor_save_valid(void)
{
    DrawTestCursor c;
    draw_test_cursor(&c);
    return c.save_valid;
}

UTEST(window, CUR_1_the_scroll_erases_the_cursor_first)
{
    ASSERT_TRUE(case_start(f6));
    show_cursor();
    ASSERT_EQ(1, cursor_save_valid());
    ASSERT_EQ(0x77, g_db->bits[170 * 320 + 100]);
    g_textwin_line = 7;
    textwin_print_line("A", COLOR);
    EXPECT_EQ(0, cursor_save_valid());
    want_scrolled_prefill();
    want_bar(11, 186, 6);
    EXPECT_TRUE(target_is_want());
}

UTEST(window, CUR_2_no_scroll_no_erase)
{
    ASSERT_TRUE(case_start(f6));
    show_cursor();
    textwin_print_line("A", COLOR);
    EXPECT_EQ(1, cursor_save_valid());
    want_rect(100, 170, 101, 171, 0x77);
    want_bar(11, 150, 6);
    EXPECT_TRUE(target_is_want());
}

// ----------------------------------------------------------------- offsets past 32,767 (OVF-*)

// F-FONT(2, 1) with G all set.
static FONT *fg(void)
{
    FONT *f = ffont(2, 1);
    set_glyph(f, 'G', 0, 0xFF);
    set_glyph(f, 'G', 1, 0xFF);
    return f;
}

static void want_span(size_t from, size_t to)
{
    for (size_t off = from; off <= to; off++) {
        want[off] = INK;
    }
}

UTEST(window, OVF_1_every_row_past_32767)
{
    ASSERT_TRUE(case_start(fg));
    textwin_print_line("G", COLOR);
    want_span(48011, 48018);
    want_span(48331, 48338);
    EXPECT_TRUE(target_is_want());
}

UTEST(window, OVF_2_first_y_past_32767)
{
    ASSERT_TRUE(case_start(fg));
    text_move_to(0, 103);
    font_draw_char('G');
    want_span(32960, 32967);
    want_span(33280, 33287);
    EXPECT_TRUE(target_is_want());
}

UTEST(window, OVF_3_row_straddles_32767)
{
    ASSERT_TRUE(case_start(fg));
    text_move_to(127, 102);
    font_draw_char('G');
    want_span(32767, 32774);
    want_span(33087, 33094);
    EXPECT_TRUE(target_is_want());
}

UTEST(window, OVF_4_the_last_line)
{
    ASSERT_TRUE(case_start(f6));
    g_textwin_line = 6;
    textwin_print_line("A", COLOR);
    for (size_t k = 0; k < 6; k++) {
        want[59531 + k * 320] = INK;
    }
    EXPECT_EQ(INK, g_db->bits[61131]);
    EXPECT_TRUE(target_is_want());
}

// -------------------------------------------------------------------------------- textwin_print

// The text was left as the spec, every byte, its terminator included.
static bool buffer_is(const char *text, const char *expected)
{
    return memcmp(text, expected, strlen(expected) + 1) == 0;
}

UTEST(window, PRT_1_null_clears)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line("A", COLOR);
    size_t events = log_n;
    textwin_print(NULL, 5);
    want_window_clear();
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, g_textwin_line);
    EXPECT_EQ(5, g_textwin_last_line);
    EXPECT_EQ(events, log_n);
}

UTEST(window, PRT_2_width_300_is_one_line)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A30");
    textwin_print(text, COLOR);
    EXPECT_EQ(1u, log_n);
    EXPECT_TRUE(event_is(0, spec("A30")));
    EXPECT_TRUE(buffer_is(text, spec("A30")));
}

UTEST(window, PRT_3_width_301_splits_at_the_cut)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A30a1");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A30")));
    EXPECT_TRUE(event_is(1, "a"));
    EXPECT_TRUE(buffer_is(text, spec("A30a1")));
}

UTEST(window, PRT_4_space_at_the_cut)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A30_1B1");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A30")));
    EXPECT_TRUE(event_is(1, "B"));
    char *expected = spec("A30_1B1");
    expected[30] = '\0';
    EXPECT_EQ(0, memcmp(text, expected, 33));
}

UTEST(window, PRT_5_space_before_the_cut)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A29_1B2");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A29")));
    EXPECT_TRUE(event_is(1, "BB"));
    char *expected = spec("A29_1B2");
    expected[29] = '\0';
    EXPECT_EQ(0, memcmp(text, expected, 33));
    EXPECT_EQ(2, g_textwin_line);
}

UTEST(window, PRT_6_the_last_space_at_or_before_the_cut)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A5_1A23_1B2");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A5_1A23")));
    EXPECT_TRUE(event_is(1, "BB"));
}

UTEST(window, PRT_7_space_at_index_zero)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("_1A30");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, ""));
    EXPECT_TRUE(event_is(1, spec("A30")));
}

UTEST(window, PRT_8_the_second_part_is_not_wrapped)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A29_1A35");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(1, spec("A35")));
    EXPECT_EQ(2, g_textwin_line);
}

UTEST(window, PRT_9_width_32768_is_negative)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("W128A12a8");
    textwin_print(text, COLOR);
    EXPECT_EQ(1u, log_n);
    EXPECT_TRUE(event_is(0, spec("W128A12a8")));
}

UTEST(window, GAP_1_no_space_keeps_the_character)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A31");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A30")));
    EXPECT_TRUE(event_is(1, "A"));
    EXPECT_TRUE(buffer_is(text, spec("A31")));
}

UTEST(window, GAP_2_a_space_past_the_cut_is_not_used)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("A31_1B1");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, spec("A30")));
    EXPECT_TRUE(event_is(1, "A B"));
    EXPECT_TRUE(buffer_is(text, spec("A31_1B1")));
}

UTEST(window, GAP_3_the_lowest_cut)
{
    ASSERT_TRUE(case_start(fw));
    char *text = spec("W2");
    textwin_print(text, COLOR);
    EXPECT_EQ(2u, log_n);
    EXPECT_TRUE(event_is(0, "W"));
    EXPECT_TRUE(event_is(1, "W"));
}

UTEST(window, RST_1_reset)
{
    ASSERT_TRUE(case_start(f6));
    textwin_print_line(NULL, 2);
    textwin_print_line("A", COLOR);
    ASSERT_EQ(1, g_textwin_line);
    ASSERT_EQ(2, g_textwin_last_line);
    text_reset();
    EXPECT_EQ(0, g_textwin_line);
    EXPECT_EQ(6, g_textwin_last_line);
}

#ifdef SJPORT_TRACE

UTEST(window, TRC_1_trace_counts)
{
    ASSERT_TRUE(case_start(f6));
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    textwin_print(NULL, 6);
    ASSERT_TRUE(trace_finish());
    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\ttextwin_print\t1\t1\n"
                                   "0\tSJ\ttextwin_print_line\t1\t2\n";
    char path[900];
    snprintf(path, sizeof path, "%s/functions.tsv", trace_dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    bool same = size == sizeof expected - 1 && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    EXPECT_TRUE(same);
}

#endif

UTEST_MAIN();

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
