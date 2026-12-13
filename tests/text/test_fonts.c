// [DR-1.0.1 #77] text.fonts (TA-1.0.1.3 §4.6, AD-3, AD-12 (a), (e), §4.12, §8; coding plan CP_77
// §4): the fonts, the pen, the widths, font_draw_char's rows and bounds, text_draw, the shadowed
// text, titles and gauge, text_reset, the synthetic fonts, the trace counts, and the suite
// fonts_dump against the pictures' oracle (tools/fmt_pictures.py, fnt.py). Expected values are
// literals worked from CP_77 §2 and the disassembly, never computed by engine/text. Fonts are
// malloc'ed exact-size blocks, so a read past glyph 7Fh is an ASan report. Deterministic, virtual
// time, host headless. Built a second time with TEXT_FONTS_EXITS as test_text_fonts_exits, whose
// fonts_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/text/text_test.h"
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

enum { FONT_HEADER = 98, PREFILL = 0xEE };

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))

static bool make_dir_of_save(const char *leaf, char *dir, size_t size)
{
    snprintf(dir, size, "%s/%s", SCRATCH, leaf);
    if (!host_make_dirs(dir)) {
        return false;
    }
    FilesPlaces places = {dir, dir};
    files_set_places(&places);
    return true;
}

static bool write_named(const char *dir, const char *name, const void *data, size_t n)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return host_save_file(path, data, n);
}

#ifdef TEXT_FONTS_EXITS

// A case ends the process through a fatal: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
static char exit_dir[700];

static void exit_begin(const char *leaf)
{
    if (!host_init(true)) {
        exit(98);
    }
    draw_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    if (!make_dir_of_save(leaf, exit_dir, sizeof exit_dir)) {
        exit(98);
    }
}

// LOD-5: an installation without NORMAL.FNT: the manifest name's FATAL_FILE inside file_open.
UTEST(fonts_exit, load_manifest_missing)
{
    (void)utest_result;
    exit_begin("load_manifest_missing");
    char game[800];
    snprintf(game, sizeof game, "%s/game", exit_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    font_load("normal.fnt");
    exit(99);
}

// LOD-6: a 0-byte file: mem_alloc gives NULL for a size of 0, file_load's error_exit(0x91D).
UTEST(fonts_exit, load_empty)
{
    (void)utest_result;
    exit_begin("load_empty");
    static const uint8_t none[1] = {0};
    if (!write_named(exit_dir, "X.FNT", none, 0)) {
        exit(98);
    }
    font_load("x.fnt");
    exit(99);
}

// LOD-7: the block cannot be had.
UTEST(fonts_exit, load_no_memory)
{
    (void)utest_result;
    exit_begin("load_no_memory");
    static const uint8_t byte[1] = {1};
    if (!write_named(exit_dir, "X.FNT", byte, 1)) {
        exit(98);
    }
    mem_test_fail_alloc(1);
    font_load("x.fnt");
    exit(99);
}

// IDX-2.
UTEST(fonts_exit, font_index_minus_one)
{
    (void)utest_result;
    exit_begin("font_index_minus_one");
    text_font(-1);
    exit(99);
}

// IDX-3.
UTEST(fonts_exit, font_index_three)
{
    (void)utest_result;
    exit_begin("font_index_three");
    text_font(3);
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_text_fonts_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif

// -------------------------------------------------------------------------------- the fixtures

// F-FONT's blocks, freed by the next case's start.
static FONT *fonts_made[32];
static size_t fonts_made_n;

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
    for (size_t i = 0; i < fonts_made_n; i++) {
        free(fonts_made[i]);
    }
    fonts_made_n = 0;
    return true;
}

// F-FONT(h, rb): 98 + 96 x h x rb zeroed bytes in an exact-size block.
static FONT *ffont(uint8_t h, uint8_t rb)
{
    size_t size = FONT_HEADER + (size_t)96 * h * rb;
    uint8_t *block = malloc(size);
    if (block == NULL || fonts_made_n >= NSYM(fonts_made)) {
        exit(98);
    }
    memset(block, 0, size);
    block[0] = h;
    block[1] = rb;
    fonts_made[fonts_made_n++] = (FONT *)block;
    return (FONT *)block;
}

static uint8_t *fbytes(FONT *f) { return (uint8_t *)f; }

static void set_width(FONT *f, char c, uint8_t w) { fbytes(f)[2 + (uint8_t)c - 0x20] = w; }

static void set_glyph(FONT *f, char c, size_t byte, uint8_t v)
{
    size_t glyph = (size_t)((uint8_t)c - 0x20) * f->height * f->row_bytes;
    fbytes(f)[FONT_HEADER + glyph + byte] = v;
}

// F-1PX: A 80h, B 01h, F FFh (advance 4 each), C 40h (advance 5).
static FONT *f1px(void)
{
    FONT *f = ffont(1, 1);
    set_width(f, 'A', 3);
    set_glyph(f, 'A', 0, 0x80);
    set_width(f, 'B', 3);
    set_glyph(f, 'B', 0, 0x01);
    set_width(f, 'F', 3);
    set_glyph(f, 'F', 0, 0xFF);
    set_width(f, 'C', 4);
    set_glyph(f, 'C', 0, 0x40);
    return f;
}

// ---------------------------------------------------------------------------------- the target

static DRAWBUF *tgt_make(int16_t w, int16_t h, int16_t mx, int16_t my)
{
    POINT pos = {0, 0};
    POINT margin = {mx, my};
    DRAWBUF *tgt = drawbuf_create(w, h, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    memset(tgt->bits, PREFILL, (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows);
    drawbuf_present();
    return tgt;
}

static uint8_t want[70000];

static size_t want_size(void) { return (size_t)g_gfx_target_stride * (size_t)g_gfx_target_rows; }

static void want_clear(void) { memset(want, PREFILL, want_size()); }

static void want_byte(size_t off, uint8_t v) { want[off] = v; }

// (x, y) of the bitmap.
static void want_at(int x, int y, uint8_t v) { want[y * g_gfx_target_stride + x] = v; }

// Columns x1..x2 of row y.
static void want_row(int x1, int x2, int y, uint8_t v)
{
    for (int x = x1; x <= x2; x++) {
        want_at(x, y, v);
    }
}

static bool target_is_want(void) { return memcmp(g_gfx_target_bits, want, want_size()) == 0; }

static int pending(const DRAWBUF *db)
{
    int n = 0;
    for (int i = 0; i < db->n_update; i++) {
        n += db->update[i].flag != 0;
    }
    return n;
}

// The standard case: T(w, h), margin 0, the model at the prefill, colour 1234h, F-1PX current.
static bool case_start(int16_t w, int16_t h)
{
    if (!start()) {
        return false;
    }
    tgt_make(w, h, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    font_set(f1px());
    return true;
}

// Moves the pen to (x, y) and draws one character.
static void draw_at(int16_t x, int16_t y, char c)
{
    text_move_to(x, y);
    font_draw_char(c);
}

// ------------------------------------------------------------------------------------- the font

UTEST(fonts, FNT_1_layout)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(1, 1);
    uint8_t *b = fbytes(f);
    b[0] = 7;
    b[1] = 9;
    b[2] = 0x11;
    b[0x61] = 0x22;
    b[0x62] = 0x33;
    EXPECT_EQ(7, f->height);
    EXPECT_EQ(9, f->row_bytes);
    EXPECT_EQ(0x11, f->widths[0]);
    EXPECT_EQ(0x22, f->widths[95]);
    EXPECT_EQ(0x33, f->glyphs[0]);
    EXPECT_EQ(0x62u, offsetof(FONT, glyphs));
    EXPECT_EQ(0x62u, sizeof(FONT));
}

// ------------------------------------------------------------------------------------- font_load

UTEST(fonts, LOD_1_loads_and_makes_current)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod1", dir, sizeof dir));
    uint8_t bytes[FONT_HEADER + 96];
    for (size_t i = 0; i < sizeof bytes; i++) {
        bytes[i] = (uint8_t)(i * 3 + 1);
    }
    ASSERT_TRUE(write_named(dir, "X.FNT", bytes, sizeof bytes));
    size_t live = mem_test_live();
    FONT *f = font_load("x.fnt");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(0, memcmp(f, bytes, sizeof bytes));
    EXPECT_TRUE(g_font == f);
    EXPECT_EQ(live + 1, mem_test_live());
}

UTEST(fonts, LOD_2_no_contents_check)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod2", dir, sizeof dir));
    static const uint8_t one[1] = {0x5A};
    ASSERT_TRUE(write_named(dir, "X.FNT", one, 1));
    FONT *f = font_load("x.fnt");
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(0x5A, *(const uint8_t *)f);
    EXPECT_TRUE(g_font == f);
}

UTEST(fonts, LOD_3_missing_keeps_current)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("lod3", dir, sizeof dir));
    size_t live = mem_test_live();
    EXPECT_TRUE(font_load("x.fnt") == NULL);
    EXPECT_TRUE(g_font == NULL);
    EXPECT_EQ(live, mem_test_live());

    FONT *held = ffont(1, 1);
    font_set(held);
    EXPECT_TRUE(font_load("x.fnt") == NULL);
    EXPECT_TRUE(g_font == held);
    EXPECT_EQ(live, mem_test_live());
}

// F-SYN: the synthetic fonts in a folder, which becomes the installation.
static bool f_syn(const char *leaf, char *dir, size_t size)
{
    snprintf(dir, size, "%s/%s", SCRATCH, leaf);
    return text_test_write_fonts(dir) && content_set_installation(dir);
}

UTEST(fonts, LOD_4_manifest_name_any_case)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(f_syn("lod4", dir, sizeof dir));
    FONT *lower = font_load("tiny.fnt");
    ASSERT_TRUE(lower != NULL);
    EXPECT_EQ(5, lower->height);
    EXPECT_TRUE(g_font == lower);
    FONT *upper = font_load("TINY.FNT");
    ASSERT_TRUE(upper != NULL);
    EXPECT_EQ(5, upper->height);
    EXPECT_TRUE(g_font == upper);
    EXPECT_TRUE(upper != lower);
}

// ------------------------------------------------------------------------- font_set, text_font

UTEST(fonts, SET_1_sets_only_the_font)
{
    ASSERT_TRUE(start());
    FONT *a = ffont(1, 1);
    FONT *b = ffont(1, 1);
    FONT *c = ffont(1, 1);
    FONT *d = ffont(1, 1);
    g_font_tiny = b;
    g_font_normal = c;
    g_font_large = d;
    g_text_x = 11;
    g_text_y = 22;
    g_text_left = 33;
    font_set(a);
    EXPECT_TRUE(g_font == a);
    font_set(NULL);
    EXPECT_TRUE(g_font == NULL);
    EXPECT_TRUE(g_font_tiny == b);
    EXPECT_TRUE(g_font_normal == c);
    EXPECT_TRUE(g_font_large == d);
    EXPECT_EQ(11, g_text_x);
    EXPECT_EQ(22, g_text_y);
    EXPECT_EQ(33, g_text_left);
}

UTEST(fonts, IDX_1_three_fonts)
{
    ASSERT_TRUE(start());
    FONT *a = ffont(1, 1);
    FONT *b = ffont(1, 1);
    FONT *c = ffont(1, 1);
    g_font_tiny = a;
    g_font_normal = b;
    g_font_large = c;
    EXPECT_TRUE(text_font(0) == a);
    EXPECT_TRUE(text_font(1) == b);
    EXPECT_TRUE(text_font(2) == c);
    text_reset();
    EXPECT_TRUE(text_font(0) == NULL);
    EXPECT_TRUE(text_font(1) == NULL);
    EXPECT_TRUE(text_font(2) == NULL);
}

// ------------------------------------------------------------------------------------- the pen

UTEST(fonts, MOV_1_origin)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    text_move_to(0, 0);
    EXPECT_EQ(4, g_text_x);
    EXPECT_EQ(2, g_text_y);
    EXPECT_EQ(4, g_text_left);
    text_move_to(-4, -2);
    EXPECT_EQ(0, g_text_x);
    EXPECT_EQ(0, g_text_y);
    EXPECT_EQ(0, g_text_left);
    text_move_to(-5, -3);
    EXPECT_EQ(-1, g_text_x);
    EXPECT_EQ(-1, g_text_y);
    EXPECT_EQ(-1, g_text_left);

    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    text_move_to(7, 9);
    EXPECT_EQ(7, g_text_x);
    EXPECT_EQ(9, g_text_y);
    EXPECT_EQ(7, g_text_left);
}

UTEST(fonts, MOV_2_wraps)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    g_gfx_target_origin_x = 1;
    g_gfx_target_origin_y = -1;
    text_move_to(32767, -32768);
    EXPECT_EQ(-32768, g_text_x);
    EXPECT_EQ(-32768, g_text_left);
    EXPECT_EQ(32767, g_text_y);
}

// ---------------------------------------------------------------------------------- the widths

static FONT *wid_font(void)
{
    FONT *f = ffont(1, 3);
    set_width(f, ' ', 1);
    set_width(f, '\x7F', 5);
    font_set(f);
    return f;
}

UTEST(fonts, WID_1_table)
{
    ASSERT_TRUE(start());
    wid_font();
    EXPECT_EQ(2, font_char_width(' '));
    EXPECT_EQ(6, font_char_width('\x7F'));
}

UTEST(fonts, WID_2_just_outside)
{
    ASSERT_TRUE(start());
    wid_font();
    EXPECT_EQ(4, font_char_width('\x1F'));
    EXPECT_EQ(4, font_char_width('\x80'));
}

UTEST(fonts, WID_3_others)
{
    static const uint8_t chars[] = {0x00, 0x09, 0x0B, 0x0C, 0x0E, 0x9F, 0xA0, 0xFF};
    ASSERT_TRUE(start());
    wid_font();
    for (size_t k = 0; k < NSYM(chars); k++) {
        EXPECT_EQ(4, font_char_width((char)chars[k]));
    }
}

UTEST(fonts, WID_4_lf_cr_past_the_table)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(6, 1);
    fbytes(f)[0xEC] = 7;
    fbytes(f)[0xEF] = 9;
    font_set(f);
    EXPECT_EQ(8, font_char_width('\n'));
    EXPECT_EQ(10, font_char_width('\r'));
}

UTEST(fonts, WID_5_inc_al)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(6, 1);
    font_set(f);
    set_width(f, ' ', 0xFE);
    EXPECT_EQ(255, font_char_width(' '));
    set_width(f, ' ', 0xFF);
    EXPECT_EQ(0, font_char_width(' '));
    fbytes(f)[1] = 0xFF;
    EXPECT_EQ(0, font_char_width('\x80'));
    fbytes(f)[1] = 1;
    fbytes(f)[0xEC] = 0xFF;
    EXPECT_EQ(0, font_char_width('\n'));
}

// --------------------------------------------------------------------------------- text_width

UTEST(fonts, TWD_1_sum)
{
    ASSERT_TRUE(case_start(16, 8));
    EXPECT_EQ(0, text_width(""));
    EXPECT_EQ(4, text_width("A"));
    EXPECT_EQ(8, text_width("AB"));
}

UTEST(fonts, TWD_2_control_and_high)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(2, 1);
    set_width(f, 'A', 3);
    fbytes(f)[0xEC] = 6;
    fbytes(f)[0xEF] = 7;
    font_set(f);
    EXPECT_EQ(15, text_width("A\nA"));
    EXPECT_EQ(8, text_width("\r"));
    EXPECT_EQ(6, text_width("A\x80"));
    EXPECT_EQ(2, text_width("\xA0"));
}

UTEST(fonts, TWD_3_wraps)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(1, 1);
    set_width(f, 'B', 0xFE);
    set_width(f, 'C', 0x7E);
    set_width(f, 'D', 0);
    set_width(f, 'E', 0xFF);
    font_set(f);
    char s[160];
    memset(s, 'B', 128);
    s[128] = 'C';
    s[129] = '\0';
    EXPECT_EQ(32767, text_width(s));
    s[129] = 'D';
    s[130] = '\0';
    EXPECT_EQ(-32768, text_width(s));
    s[130] = 'E';
    s[131] = '\0';
    EXPECT_EQ(-32768, text_width(s));
}

// ----------------------------------------------------------------------- font_draw_char: limits

UTEST(fonts, CHR_1_first_and_last)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(1, 1);
    set_glyph(f, ' ', 0, 0xFF);
    set_width(f, ' ', 2);
    set_glyph(f, '\x7F', 0, 0x80);
    set_width(f, '\x7F', 3);
    font_set(f);
    draw_at(0, 0, ' ');
    want_row(0, 7, 0, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(3, g_text_x);
    draw_at(0, 1, '\x7F');
    want_byte(16, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(4, g_text_x);
}

// Glyph bytes everywhere: any character outside the range would draw something.
static FONT *chr_font(void)
{
    FONT *f = ffont(1, 1);
    memset(fbytes(f) + FONT_HEADER, 0xFF, 96);
    for (int i = 0; i < 96; i++) {
        fbytes(f)[2 + i] = 3;
    }
    font_set(f);
    return f;
}

UTEST(fonts, CHR_2_just_outside)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    chr_font();
    static const uint8_t chars[] = {0x1F, 0x80};
    for (size_t k = 0; k < NSYM(chars); k++) {
        draw_at(3, 2, (char)chars[k]);
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(3, g_text_x);
        EXPECT_EQ(2, g_text_y);
    }
}

UTEST(fonts, CHR_3_others)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    chr_font();
    static const uint8_t chars[] = {0x00, 0x09, 0x0B, 0x0C, 0x0E, 0x9F, 0xA0, 0xFF};
    for (size_t k = 0; k < NSYM(chars); k++) {
        draw_at(3, 2, (char)chars[k]);
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(3, g_text_x);
        EXPECT_EQ(2, g_text_y);
    }
}

UTEST(fonts, CHR_4_cr_lf)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f5 = ffont(5, 1);
    FONT *f6 = ffont(6, 1);
    font_set(f5);
    text_move_to(5, 3);
    g_text_x = 9;
    font_draw_char('\r');
    EXPECT_EQ(5, g_text_x);
    EXPECT_EQ(3, g_text_y);

    g_text_x = 9;
    font_draw_char('\n');
    EXPECT_EQ(9, g_text_y);
    font_draw_char('\n');
    EXPECT_EQ(15, g_text_y);
    EXPECT_EQ(9, g_text_x);

    font_set(f6);
    text_move_to(5, 3);
    g_text_x = 9;
    font_draw_char('\n');
    EXPECT_EQ(10, g_text_y);
    font_draw_char('\n');
    EXPECT_EQ(17, g_text_y);
    EXPECT_EQ(9, g_text_x);
    EXPECT_TRUE(target_is_want());
}

// ------------------------------------------------------------------------- font_draw_char: glyphs

UTEST(fonts, GLY_1_columns)
{
    static const struct {
        uint8_t glyph;
        int first, last;
    } cases[] = {{0x80, 18, 18}, {0x01, 25, 25}, {0xFF, 18, 25}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(start());
        tgt_make(16, 8, 0, 0);
        want_clear();
        gfx_set_color(0x1234);
        FONT *f = f1px();
        set_glyph(f, 'A', 0, cases[k].glyph);
        font_set(f);
        draw_at(2, 1, 'A');
        for (int b = cases[k].first; b <= cases[k].last; b++) {
            want_byte((size_t)b, 0x34);
        }
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(6, g_text_x);
    }
    ASSERT_TRUE(case_start(16, 8));
    set_glyph(g_font, 'A', 0, 0x00);
    draw_at(2, 1, 'A');
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(6, g_text_x);
}

UTEST(fonts, GLY_2_colour_low_byte)
{
    ASSERT_TRUE(case_start(16, 8));
    draw_at(0, 0, 'A');
    want_byte(0, 0x34);
    EXPECT_TRUE(target_is_want());

    gfx_set_color(0x0100);
    draw_at(1, 0, 'A');
    want_byte(1, 0x00);
    EXPECT_TRUE(target_is_want());

    // A clear bit: A's glyph at pen x 1 sets column 1 only, so column 2 of its cell stays.
    EXPECT_EQ(PREFILL, g_gfx_target_bits[2]);
}

UTEST(fonts, GLY_3_height_and_stride)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(5, 1);
    static const uint8_t rows[6] = {0x80, 0x40, 0x20, 0x10, 0x08, 0x04};
    for (size_t r = 0; r < 5; r++) {
        set_glyph(f, 'A', r, rows[r]);
        set_glyph(f, 'B', r, 0xFF);
    }
    set_width(f, 'A', 3);
    font_set(f);
    draw_at(0, 0, 'A');
    static const size_t bytes[5] = {0, 17, 34, 51, 68};
    for (size_t r = 0; r < NSYM(bytes); r++) {
        want_byte(bytes[r], 0x34);
    }
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    want_clear();
    gfx_set_color(0x1234);
    f = ffont(6, 1);
    for (size_t r = 0; r < 6; r++) {
        set_glyph(f, 'A', r, rows[r]);
        set_glyph(f, 'B', r, 0xFF);
    }
    set_width(f, 'A', 3);
    font_set(f);
    draw_at(-4, -2, 'A');
    static const size_t margin_bytes[6] = {0, 25, 50, 75, 100, 125};
    for (size_t r = 0; r < NSYM(margin_bytes); r++) {
        want_byte(margin_bytes[r], 0x34);
    }
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, GLY_4_row_bytes_columns)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(1, 2);
    set_glyph(f, 'A', 0, 0x81);
    set_glyph(f, 'A', 1, 0x01);
    set_width(f, 'A', 1);
    font_set(f);
    draw_at(0, 0, 'A');
    want_byte(0, 0x34);
    want_byte(7, 0x34);
    want_byte(15, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, GLY_5_glyph_offset)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(3, 2);
    for (size_t b = 0; b < 6; b++) {
        set_glyph(f, 'A', b, 0x11);
        set_glyph(f, 'C', b, 0x22);
    }
    static const uint8_t b_bytes[6] = {0xF0, 0x0F, 0x80, 0x01, 0x00, 0xFF};
    for (size_t b = 0; b < 6; b++) {
        set_glyph(f, 'B', b, b_bytes[b]);
    }
    set_width(f, 'B', 3);
    font_set(f);
    draw_at(0, 0, 'B');
    want_row(0, 3, 0, 0x34);
    want_row(12, 15, 0, 0x34);
    want_at(0, 1, 0x34);
    want_at(15, 1, 0x34);
    want_row(8, 15, 2, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, GLY_6_advance_not_8_bits)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    FONT *f = ffont(1, 1);
    font_set(f);
    set_width(f, 'A', 0);
    draw_at(0, 0, 'A');
    EXPECT_EQ(1, g_text_x);
    set_width(f, 'A', 0xFF);
    draw_at(0, 0, 'A');
    EXPECT_EQ(256, g_text_x);
}

UTEST(fonts, GLY_7_pen_wraps)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    FONT *f = ffont(6, 1);
    set_width(f, 'A', 7);
    font_set(f);
    draw_at(32760, 0, 'A');
    EXPECT_EQ(-32768, g_text_x);
    text_move_to(0, 32767);
    font_draw_char('\n');
    EXPECT_EQ(-32762, g_text_y);
}

UTEST(fonts, GLY_8_nothing_marked_dirty)
{
    ASSERT_TRUE(start());
    DRAWBUF *tgt = tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    font_set(f1px());
    ASSERT_EQ(0, pending(tgt));
    draw_at(0, 0, 'A');
    want_byte(0, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0, pending(tgt));
}

// ----------------------------------------------------------------------- AD-12 (a): the bounds

// One character, then the whole bitmap against the model.
#define DRAWN(x, y, c, off)                                                                        \
    do {                                                                                           \
        draw_at(x, y, c);                                                                          \
        want_byte(off, 0x34);                                                                      \
        EXPECT_TRUE(target_is_want());                                                             \
    } while (0)

#define DROPPED(x, y, c)                                                                           \
    do {                                                                                           \
        draw_at(x, y, c);                                                                          \
        EXPECT_TRUE(target_is_want());                                                             \
    } while (0)

UTEST(fonts, EDG_1_left)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(0, 1, 'A', 16);
    DROPPED(-1, 0, 'A');
}

UTEST(fonts, EDG_2_left_inside)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(-1, 1, 'A', 15);
}

UTEST(fonts, EDG_3_right)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(15, 7, 'A', 127);
    DROPPED(16, 7, 'A');
}

UTEST(fonts, EDG_4_right_next_row)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(15, 0, 'A', 15);
    DRAWN(16, 0, 'A', 16);
}

UTEST(fonts, EDG_5_top)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(0, 0, 'A', 0);
    DROPPED(0, -1, 'A');
}

UTEST(fonts, EDG_6_top_signed_y)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(16, -1, 'A', 0);
    DROPPED(15, -1, 'A');
}

UTEST(fonts, EDG_7_bottom)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(0, 7, 'A', 112);
    DROPPED(0, 8, 'A');
}

UTEST(fonts, EDG_8_bottom_inside)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(-1, 8, 'A', 127);
}

UTEST(fonts, EDG_9_corners)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(0, 0, 'A', 0);
    DRAWN(15, 0, 'A', 15);
    DRAWN(0, 7, 'A', 112);
    DRAWN(15, 7, 'A', 127);
}

UTEST(fonts, EDG_10_column_reach)
{
    ASSERT_TRUE(case_start(16, 8));
    DRAWN(8, 7, 'B', 127);
    DROPPED(9, 7, 'B');
}

UTEST(fonts, EDG_11_rows)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(2, 1);
    set_glyph(f, 'A', 0, 0x80);
    set_glyph(f, 'A', 1, 0x80);
    font_set(f);
    DRAWN(0, 7, 'A', 112);
    DRAWN(0, -1, 'A', 0);
}

UTEST(fonts, EDG_12_columns)
{
    ASSERT_TRUE(case_start(16, 8));
    draw_at(-1, 0, 'F');
    want_row(0, 6, 0, 0x34);
    EXPECT_TRUE(target_is_want());
    draw_at(12, 7, 'F');
    want_row(12, 15, 7, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, MAR_1_margins)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    want_clear();
    gfx_set_color(0x1234);
    font_set(f1px());
    ASSERT_EQ(24, g_gfx_target_stride);
    ASSERT_EQ(12, g_gfx_target_rows);
    DRAWN(-4, -2, 'A', 0);
    DROPPED(-5, -2, 'A');
    DRAWN(19, 0, 'A', 71);
    DRAWN(19, 9, 'A', 287);
    DROPPED(20, 9, 'A');
    DROPPED(-4, 10, 'A');
}

UTEST(fonts, NOT_1_no_target)
{
    ASSERT_TRUE(start());
    gfx_set_color(0x1234);
    font_set(f1px());
    enum { GUARD = 8, BYTES = 128 };
    static uint8_t arr[GUARD + BYTES + GUARD];
    memset(arr, PREFILL, sizeof arr);

    g_gfx_target_bits = arr + GUARD;
    g_gfx_target_stride = 16;
    g_gfx_target_rows = 8;
    draw_at(0, 0, 'A');
    EXPECT_EQ(0x34, arr[GUARD]);
    EXPECT_EQ(4, g_text_x);
    arr[GUARD] = PREFILL;

    static const struct {
        bool null_bits;
        int16_t stride, rows;
    } cases[] = {{true, 0, 0}, {false, 0, 8}, {false, 16, 0}, {false, -1, 8}, {false, 16, -1}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        if (cases[k].null_bits) {
            draw_reset();
        } else {
            g_gfx_target_bits = arr + GUARD;
            g_gfx_target_stride = cases[k].stride;
            g_gfx_target_rows = cases[k].rows;
        }
        draw_at(0, 0, 'A');
        for (size_t i = 0; i < sizeof arr; i++) {
            ASSERT_EQ(PREFILL, arr[i]);
        }
        EXPECT_EQ(4, g_text_x);
    }
}

UTEST(fonts, OVF_1_offset_is_32_bits)
{
    ASSERT_TRUE(case_start(320, 200));
    DROPPED(32767, 199, 'C');
}

UTEST(fonts, OVF_2_extremes)
{
    ASSERT_TRUE(case_start(16, 8));
    DROPPED(-32768, -32768, 'F');
    DROPPED(32767, 32767, 'F');
}

// ------------------------------------------------------------------------------------ text_draw

UTEST(fonts, TXT_1_empty)
{
    ASSERT_TRUE(case_start(16, 8));
    text_move_to(3, 2);
    text_draw("");
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(3, g_text_x);
    EXPECT_EQ(2, g_text_y);
}

UTEST(fonts, TXT_2_string_and_continuation)
{
    ASSERT_TRUE(case_start(16, 8));
    text_move_to(0, 0);
    text_draw("AB");
    want_byte(0, 0x34);
    want_byte(11, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(8, g_text_x);

    ASSERT_TRUE(case_start(16, 8));
    text_move_to(0, 0);
    text_draw("A\0A");
    want_byte(0, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(4, g_text_x);

    ASSERT_TRUE(case_start(16, 8));
    text_move_to(0, 0);
    text_draw("AB");
    text_draw("A");
    want_byte(0, 0x34);
    want_byte(11, 0x34);
    want_byte(8, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(12, g_text_x);
}

UTEST(fonts, TXT_3_controls)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    gfx_set_color(0x1234);
    FONT *f = ffont(2, 1);
    set_width(f, 'A', 3);
    set_glyph(f, 'A', 0, 0x80);
    font_set(f);
    text_move_to(1, 1);
    text_draw("A\rA");
    want_byte(17, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(5, g_text_x);
    EXPECT_EQ(1, g_text_y);

    want_clear();
    memset(g_gfx_target_bits, PREFILL, want_size());
    text_move_to(1, 1);
    text_draw("A\nA");
    want_byte(17, 0x34);
    want_byte(69, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(9, g_text_x);
    EXPECT_EQ(4, g_text_y);

    want_clear();
    memset(g_gfx_target_bits, PREFILL, want_size());
    text_move_to(1, 1);
    text_draw("A\x80"
              "A");
    want_byte(17, 0x34);
    want_byte(21, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(9, g_text_x);
}

// ---------------------------------------------------------------------------- text_draw_shadowed

UTEST(fonts, SHD_1_two_passes)
{
    ASSERT_TRUE(case_start(16, 8));
    gfx_set_color(0x34);
    text_draw_shadowed(5, 4, 0x34, "A");
    want_byte(69, 0x1E);
    want_byte(52, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, SHD_2_second_pass_overwrites)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 0, 0);
    want_clear();
    FONT *f = ffont(2, 1);
    set_glyph(f, 'A', 0, 0x80);
    set_glyph(f, 'A', 1, 0x40);
    font_set(f);
    text_draw_shadowed(5, 4, 0x34, "A");
    want_at(6, 5, 0x1E);
    want_at(4, 3, 0x34);
    want_at(5, 4, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, SHD_3_colours_read_at_the_call)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gui_color_dark = 0x0199;
    text_draw_shadowed(5, 4, 0x1234, "A");
    want_at(5, 4, 0x99);
    want_at(4, 3, 0x34);
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(0x1234, g_gfx_color);
}

UTEST(fonts, SHD_4_wrap)
{
    ASSERT_TRUE(case_start(16, 8));
    text_draw_shadowed(-32768, -32768, 0x34, "");
    EXPECT_EQ(32767, g_text_left);
    EXPECT_EQ(32767, g_text_x);
    EXPECT_EQ(32767, g_text_y);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, SHD_5_margins)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    want_clear();
    font_set(f1px());
    text_draw_shadowed(5, 4, 0x34, "A");
    want_at(9, 6, 0x1E);
    want_at(8, 5, 0x34);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, SHD_6_pen_ends)
{
    ASSERT_TRUE(case_start(16, 8));
    text_draw_shadowed(5, 4, 0x34, "A");
    EXPECT_EQ(8, g_text_x);
    EXPECT_EQ(3, g_text_y);
    EXPECT_EQ(4, g_text_left);
}

// ------------------------------------------------------------------------------- gui_draw_title

// The model of "AA" at text x tx, y: first pass 1Eh at (tx, y), second 0Fh at (tx - 1, y - 1).
static void want_title_aa(int tx, int y)
{
    want_at(tx, y, 0x1E);
    want_at(tx + 4, y, 0x1E);
    want_at(tx - 1, y - 1, 0x0F);
    want_at(tx + 3, y - 1, 0x0F);
}

// Left and right lines on rows 7, 9 and 11.
static void want_lines(int l1, int l2, int r1, int r2)
{
    for (int y = 7; y <= 11; y += 2) {
        want_row(l1, l2, y, 0x1E);
        want_row(r1, r2, y, 0x1E);
    }
}

static bool title_start(void) { return case_start(48, 16); }

UTEST(fonts, TTL_1_centring)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(40, 2, 8, "AA");
    want_title_aa(23, 8);
    want_lines(7, 18, 33, 42);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(41, 2, 8, "AA");
    want_title_aa(23, 8);
    want_lines(7, 19, 33, 43);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(41, 2, 8, "AC");
    want_at(23, 8, 0x1E);
    want_at(28, 8, 0x1E);
    want_at(22, 7, 0x0F);
    want_at(27, 7, 0x0F);
    want_lines(7, 18, 34, 43);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(-1, 2, 8, "AA");
    want_title_aa(2, 8);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, TTL_2_no_room)
{
    static const struct {
        int16_t width;
        int tx;
    } cases[] = {{14, 10}, {13, 9}, {12, 9}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(title_start());
        gui_draw_title(cases[k].width, 2, 8, "AA");
        want_title_aa(cases[k].tx, 8);
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(0x0F, g_gfx_color);
    }
}

UTEST(fonts, TTL_3_room_1_reversed)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(15, 2, 8, "AA");
    want_title_aa(10, 8);
    want_lines(6, 7, 17, 20);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(16, 2, 8, "AA");
    want_title_aa(11, 8);
    want_lines(6, 7, 18, 21);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, TTL_4_room_2_to_5)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(17, 2, 8, "AA");
    want_title_aa(11, 8);
    want_lines(7, 7, 19, 21);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(21, 2, 8, "AA");
    want_title_aa(13, 8);
    want_lines(7, 9, 23, 23);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(23, 2, 8, "AA");
    want_title_aa(14, 8);
    want_lines(7, 10, 24, 25);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, TTL_5_line_rows)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(15, 2, 8, "AA");
    want_title_aa(10, 8);
    want_lines(6, 7, 17, 20);
    EXPECT_TRUE(target_is_want());
    // Column 6 holds nothing but the lines: on rows 7, 9 and 11 and on no other.
    for (int y = 0; y < 16; y++) {
        uint8_t expected = y == 7 || y == 9 || y == 11 ? 0x1E : PREFILL;
        ASSERT_EQ(expected, g_gfx_target_bits[y * 48 + 6]);
    }
}

UTEST(fonts, TTL_6_colours)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(15, 2, 8, "AA");
    EXPECT_EQ(0x1E, g_gfx_target_bits[7 * 48 + 6]);
    EXPECT_EQ(0x0F, g_gfx_target_bits[7 * 48 + 9]);
    EXPECT_EQ(0x1E, g_gfx_target_bits[8 * 48 + 10]);
    EXPECT_EQ(0x1E, g_gfx_color);
}

UTEST(fonts, TTL_7_margins)
{
    ASSERT_TRUE(start());
    tgt_make(48, 16, 4, 2);
    want_clear();
    font_set(f1px());
    gui_draw_title(15, 2, 8, "AA");
    want_at(14, 10, 0x1E);
    want_at(18, 10, 0x1E);
    want_at(13, 9, 0x0F);
    want_at(17, 9, 0x0F);
    // The lines ignore the margins, so row 9's right line lands over (17, 9).
    want_lines(6, 7, 17, 20);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, TTL_8_wrap)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(0, 32767, 0, "");
    EXPECT_EQ(-32765, g_text_left);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, TTL_9_long_titles)
{
    ASSERT_TRUE(title_start());
    gui_draw_title(40, 2, 8, "AC");
    want_at(23, 8, 0x1E);
    want_at(28, 8, 0x1E);
    want_at(22, 7, 0x0F);
    want_at(27, 7, 0x0F);
    want_lines(7, 18, 34, 43);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(title_start());
    gui_draw_title(41, 2, 8, "AA");
    want_title_aa(23, 8);
    want_lines(7, 19, 33, 43);
    EXPECT_TRUE(target_is_want());
}

// --------------------------------------------------------------------------------- gui_draw_bar

static bool bar_start(void) { return case_start(32, 16); }

// BAR-1's picture: x 4, y 6, width 8.
static void want_bar(void)
{
    want_at(4, 5, 0x14);
    want_row(5, 12, 5, 0x1E);
    for (int y = 6; y <= 9; y++) {
        want_at(4, y, 0x14);
        want_row(5, 11, y, 0x17);
        want_at(12, y, 0x1E);
    }
    want_row(4, 12, 10, 0x14);
}

// The fill's columns on rows 6-9.
static void want_fill(int x1, int x2)
{
    for (int y = 6; y <= 9; y++) {
        want_row(x1, x2, y, 0x44);
    }
}

UTEST(fonts, BAR_1_frame)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 8, 0);
    want_bar();
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, BAR_2_no_fill)
{
    static const int16_t fills[] = {0, -1, -32768};
    for (size_t k = 0; k < NSYM(fills); k++) {
        ASSERT_TRUE(bar_start());
        gui_draw_bar(4, 6, 0x44, 8, fills[k]);
        want_bar();
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(0x14, g_gfx_color);
    }
}

UTEST(fonts, BAR_3_fill_1_reversed)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 8, 1);
    want_bar();
    want_fill(4, 5);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, BAR_4_fill_small)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 8, 2);
    want_bar();
    want_fill(5, 5);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 8, 3);
    want_bar();
    want_fill(5, 6);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, BAR_5_fill_large)
{
    static const struct {
        int16_t fill;
        int last;
    } cases[] = {{8, 11}, {9, 12}, {10, 13}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(bar_start());
        gui_draw_bar(4, 6, 0x44, 8, cases[k].fill);
        want_bar();
        want_fill(5, cases[k].last);
        EXPECT_TRUE(target_is_want());
    }
}

UTEST(fonts, BAR_6_fill_rows)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 8, 3);
    want_bar();
    // Rows 5 and 10 are BAR-1's: the fill never reaches them.
    EXPECT_EQ(0, memcmp(g_gfx_target_bits + 5 * 32, want + 5 * 32, 32));
    EXPECT_EQ(0, memcmp(g_gfx_target_bits + 10 * 32, want + 10 * 32, 32));
}

UTEST(fonts, BAR_7_narrow)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 0, 0);
    for (int y = 5; y <= 10; y++) {
        want_at(4, y, 0x14);
    }
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x44, 1, 0);
    for (int y = 5; y <= 10; y++) {
        want_at(4, y, 0x14);
    }
    for (int y = 5; y <= 9; y++) {
        want_at(5, y, 0x1E);
    }
    want_at(5, 10, 0x14);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, BAR_8_margins)
{
    ASSERT_TRUE(start());
    tgt_make(32, 16, 4, 2);
    want_clear();
    font_set(f1px());
    ASSERT_EQ(40, g_gfx_target_stride);
    gui_draw_bar(4, 6, 0x44, 8, 2);
    want_at(4, 5, 0x14);
    want_row(5, 12, 5, 0x1E);
    for (int y = 6; y <= 8; y++) {
        want_at(4, y, 0x14);
        want_at(12, y, 0x1E);
    }
    want_at(4, 9, 0x14);
    want_at(12, 9, 0x1E);
    want_row(13, 20, 9, 0x17);
    want_row(4, 12, 10, 0x14);
    want_at(13, 10, 0x44);
    want_row(14, 20, 10, 0x17);
    for (int y = 11; y <= 13; y++) {
        want_at(12, y, 0x17);
        want_at(13, y, 0x44);
        want_row(14, 20, y, 0x17);
    }
    want_row(12, 20, 14, 0x17);
    EXPECT_TRUE(target_is_want());
}

UTEST(fonts, BAR_9_colour_after)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x1234, 8, 2);
    EXPECT_EQ(0x1234, g_gfx_color);

    ASSERT_TRUE(bar_start());
    gui_draw_bar(4, 6, 0x1234, 8, 0);
    EXPECT_EQ(0x14, g_gfx_color);
}

UTEST(fonts, BAR_10_x2_wraps)
{
    ASSERT_TRUE(bar_start());
    gui_draw_bar(32767, 6, 0x44, 1, 0);
    for (int y = 5; y <= 10; y++) {
        want_row(0, 31, y, 0x17);
    }
    EXPECT_TRUE(target_is_want());
}

// ----------------------------------------------------------------------------------- text_reset

UTEST(fonts, RST_1_image)
{
    ASSERT_TRUE(start());
    FONT *f = ffont(1, 1);
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
    g_text_x = 1;
    g_text_y = 2;
    g_text_left = 3;
    g_gui_color_light = 4;
    g_gui_color_face = 5;
    g_gui_color_dark = 6;
    text_reset();
    EXPECT_TRUE(g_font == NULL);
    EXPECT_TRUE(g_font_tiny == NULL);
    EXPECT_TRUE(g_font_normal == NULL);
    EXPECT_TRUE(g_font_large == NULL);
    EXPECT_EQ(0, g_text_x);
    EXPECT_EQ(0, g_text_y);
    EXPECT_EQ(0, g_text_left);
    EXPECT_EQ(0x14, g_gui_color_light);
    EXPECT_EQ(0x17, g_gui_color_face);
    EXPECT_EQ(0x1E, g_gui_color_dark);
}

UTEST(fonts, RST_2_frees_nothing)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(f_syn("rst2", dir, sizeof dir));
    size_t live = mem_test_live();
    g_font_tiny = font_load("tiny.fnt");
    g_font_normal = font_load("normal.fnt");
    g_font_large = font_load("large.fnt");
    ASSERT_TRUE(g_font_tiny != NULL && g_font_normal != NULL && g_font_large != NULL);
    ASSERT_EQ(live + 3, mem_test_live());
    text_reset();
    EXPECT_EQ(live + 3, mem_test_live());
}

// -------------------------------------------------------------------------- the synthetic fonts

static uint8_t *syn_read(const char *dir, const char *name, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return host_load_file(path, size);
}

UTEST(fonts, SYN_1_files)
{
    ASSERT_TRUE(start());
    char dir[700];
    snprintf(dir, sizeof dir, "%s/syn1/new/folder", SCRATCH);
    ASSERT_TRUE(text_test_write_fonts(dir));
    size_t size[3] = {0, 0, 0};
    uint8_t *tiny = syn_read(dir, "TINY.FNT", &size[0]);
    uint8_t *normal = syn_read(dir, "NORMAL.FNT", &size[1]);
    uint8_t *large = syn_read(dir, "LARGE.FNT", &size[2]);
    ASSERT_TRUE(tiny != NULL && normal != NULL && large != NULL);
    EXPECT_EQ(578u, size[0]);
    EXPECT_EQ(674u, size[1]);
    EXPECT_EQ(674u, size[2]);
    EXPECT_EQ(5, tiny[0]);
    EXPECT_EQ(6, normal[0]);
    EXPECT_EQ(6, large[0]);
    EXPECT_EQ(1, tiny[1]);
    EXPECT_EQ(1, normal[1]);
    EXPECT_EQ(1, large[1]);
    EXPECT_NE(0, memcmp(normal, large, 674));
    EXPECT_NE(0, memcmp(tiny + 2, normal + 2, 96));
    EXPECT_NE(0, memcmp(tiny + 2, large + 2, 96));
    // Each width 1-5, and each glyph byte within its width.
    const uint8_t *files[3] = {tiny, normal, large};
    for (size_t f = 0; f < NSYM(files); f++) {
        const uint8_t *b = files[f];
        const uint8_t *glyph = b + FONT_HEADER;
        for (int c = 0; c < 96; c++) {
            uint8_t width = b[2 + c];
            ASSERT_TRUE(width >= 1 && width <= 5);
            uint8_t inside = (uint8_t)(0xFFu << (8u - width));
            for (int r = 0; r < b[0]; r++) {
                uint8_t row = *glyph++;
                ASSERT_EQ(0, row & (uint8_t)~inside);
            }
        }
    }
    host_free(tiny);
    host_free(normal);
    host_free(large);
}

UTEST(fonts, SYN_2_loaded_widths)
{
    ASSERT_TRUE(start());
    char dir[700];
    ASSERT_TRUE(f_syn("syn2", dir, sizeof dir));
    static const char *const names[3] = {"tiny.fnt", "normal.fnt", "large.fnt"};
    static const char *const files[3] = {"TINY.FNT", "NORMAL.FNT", "LARGE.FNT"};
    FONT *loaded[3];
    for (size_t k = 0; k < 3; k++) {
        loaded[k] = font_load(names[k]);
        ASSERT_TRUE(loaded[k] != NULL);
    }
    EXPECT_TRUE(loaded[0] != loaded[1] && loaded[1] != loaded[2] && loaded[0] != loaded[2]);
    for (size_t k = 0; k < 3; k++) {
        size_t size = 0;
        uint8_t *file = syn_read(dir, files[k], &size);
        ASSERT_TRUE(file != NULL);
        font_set(loaded[k]);
        int expected = file[2 + 0x21] + 1 + file[2 + 0x22] + 1;
        EXPECT_TRUE(expected >= 4);
        EXPECT_EQ(expected, text_width("AB"));
        host_free(file);
    }
}

UTEST(fonts, SYN_4_write_failure)
{
    ASSERT_TRUE(start());
    char base[700];
    snprintf(base, sizeof base, "%s/syn4", SCRATCH);
    ASSERT_TRUE(host_make_dirs(base));
    ASSERT_TRUE(write_named(base, "blocker", "x", 1));
    char bad[800];
    snprintf(bad, sizeof bad, "%s/blocker/sub", base);
    EXPECT_FALSE(text_test_write_fonts(bad));
    char good[800];
    snprintf(good, sizeof good, "%s/good", base);
    EXPECT_TRUE(text_test_write_fonts(good));
    EXPECT_TRUE(text_test_write_fonts(good));
}

// ---------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

UTEST(fonts, TRC_1_trace_counts)
{
    ASSERT_TRUE(start());
    tgt_make(48, 16, 0, 0);
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("trc1", dir, sizeof dir));
    FONT *image = f1px();
    ASSERT_TRUE(write_named(dir, "X.FNT", image, (size_t)FONT_HEADER + 96));
    char trace_dir[800];
    snprintf(trace_dir, sizeof trace_dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(trace_dir));
    trace_enable(trace_dir);
    trace_begin_run("SJ");
    FONT *font = font_load("x.fnt");
    ASSERT_TRUE(font != NULL);
    font_set(font);
    text_move_to(0, 0);
    (void)text_width("AB");
    text_draw("AB");
    text_draw_shadowed(5, 4, 0x34, "A");
    gui_draw_title(40, 2, 8, "A");
    gui_draw_bar(4, 6, 0x44, 8, 2);
    (void)text_font(0);
    text_reset();
    ASSERT_TRUE(trace_finish());

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tfont_load\t1\t1\n"
                                   "0\tSJ\tfont_set\t1\t2\n"
                                   "0\tSJ\ttext_move_to\t5\t3\n"
                                   "0\tSJ\ttext_width\t2\t4\n"
                                   "0\tSJ\tfont_char_width\t3\t5\n"
                                   "0\tSJ\ttext_draw\t5\t6\n"
                                   "0\tSJ\tfont_draw_char\t6\t7\n"
                                   "0\tSJ\ttext_draw_shadowed\t2\t8\n"
                                   "0\tSJ\tgui_draw_title\t1\t9\n"
                                   "0\tSJ\tgui_draw_bar\t1\t10\n";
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

// ----------------------------------------------------------------------------------- the dumps

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP(                                                                            \
                "SJPORT_GAME_DIR is not set: the fonts_dump cases need the pictures' oracle");     \
        }                                                                                          \
    } while (0)

static bool dump_read(const char *rel, uint8_t **data, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    *data = host_load_file(path, size);
    return *data != NULL;
}

static const char *const font_names[3] = {"TINY", "NORMAL", "LARGE"};
static const char *const font_files[3] = {"tiny.fnt", "normal.fnt", "large.fnt"};
static const int font_heights[3] = {5, 6, 6};

// The picture's size from index.json.
static bool fnt_size(const char *name, int *w, int *h)
{
    uint8_t *index = NULL;
    size_t size = 0;
    if (!dump_read("index.json", &index, &size)) {
        return false;
    }
    char key[64];
    snprintf(key, sizeof key, "\"fnt/%s.idx\"", name);
    const char *p = strstr((const char *)index, key);
    bool ok = p != NULL && sscanf(p + strlen(key), ": {\"width\": %d, \"height\": %d}", w, h) == 2;
    host_free(index);
    return ok;
}

// The text fnt.render drew: the 96 characters 20h-7Fh in order.
static char all_96[97];

static void all_96_fill(void)
{
    for (int i = 0; i < 96; i++) {
        all_96[i] = (char)(0x20 + i);
    }
    all_96[96] = '\0';
}

// The shipped font k's oracle against font_load and text_draw.
static int render_one(size_t k)
{
    char rel[64];
    snprintf(rel, sizeof rel, "fnt/%s.idx", font_names[k]);
    uint8_t *idx = NULL;
    size_t idx_size = 0;
    int w = 0;
    int h = 0;
    if (!fnt_size(font_names[k], &w, &h) || !dump_read(rel, &idx, &idx_size)) {
        return 100;
    }
    if (idx_size != (size_t)w * (size_t)h) {
        host_free(idx);
        return 101;
    }
    if (!start() || !content_set_installation(game_dir())) {
        host_free(idx);
        return 102;
    }
    DRAWBUF *t = tgt_make((int16_t)w, (int16_t)h, 0, 0);
    memset(t->bits, 0, idx_size);
    FONT *f = font_load(font_files[k]);
    if (f == NULL) {
        host_free(idx);
        return 103;
    }
    gfx_set_color(1);
    text_move_to(0, 0);
    text_draw(all_96);
    int bad = memcmp(g_gfx_target_bits, idx, idx_size) != 0;
    host_free(idx);
    return bad;
}

UTEST(fonts_dump, DMP_1_index)
{
    DUMP_NEEDED();
    uint8_t *index = NULL;
    size_t size = 0;
    ASSERT_TRUE(dump_read("index.json", &index, &size));
    int keys = 0;
    for (const char *p = strstr((const char *)index, "\"fnt/"); p != NULL;
         p = strstr(p + 5, "\"fnt/")) {
        keys++;
    }
    host_free(index);
    ASSERT_EQ(3, keys);
    for (size_t k = 0; k < NSYM(font_names); k++) {
        int w = 0;
        int h = 0;
        ASSERT_TRUE(fnt_size(font_names[k], &w, &h));
        EXPECT_EQ(font_heights[k], h);
        EXPECT_TRUE(w > 0);
    }
}

UTEST(fonts_dump, DMP_2_tiny)
{
    DUMP_NEEDED();
    all_96_fill();
    EXPECT_EQ(0, render_one(0));
}

UTEST(fonts_dump, DMP_3_normal)
{
    DUMP_NEEDED();
    all_96_fill();
    EXPECT_EQ(0, render_one(1));
}

UTEST(fonts_dump, DMP_4_large)
{
    DUMP_NEEDED();
    all_96_fill();
    EXPECT_EQ(0, render_one(2));
    char a[900];
    char b[900];
    snprintf(a, sizeof a, "%s/ART/LARGE.FNT", game_dir());
    snprintf(b, sizeof b, "%s/ART/NORMAL.FNT", game_dir());
    size_t a_size = 0;
    size_t b_size = 0;
    uint8_t *la = host_load_file(a, &a_size);
    uint8_t *no = host_load_file(b, &b_size);
    ASSERT_TRUE(la != NULL && no != NULL);
    EXPECT_EQ(a_size, b_size);
    EXPECT_TRUE(a_size > 0);
    EXPECT_EQ(0, memcmp(la, no, a_size));
    host_free(la);
    host_free(no);
}

UTEST(fonts_dump, DMP_5_lf_cr_widths)
{
    DUMP_NEEDED();
    static const int lf[3] = {65, 241, 241};
    static const int cr[3] = {65, 65, 65};
    for (size_t k = 0; k < 3; k++) {
        ASSERT_TRUE(start());
        ASSERT_TRUE(content_set_installation(game_dir()));
        ASSERT_TRUE(font_load(font_files[k]) != NULL);
        EXPECT_EQ(lf[k], font_char_width('\n'));
        EXPECT_EQ(cr[k], font_char_width('\r'));
    }
}

UTEST(fonts_dump, DMP_6_text_width)
{
    DUMP_NEEDED();
    all_96_fill();
    static const int expected[3] = {379, 442, 442};
    for (size_t k = 0; k < 3; k++) {
        ASSERT_TRUE(start());
        ASSERT_TRUE(content_set_installation(game_dir()));
        ASSERT_TRUE(font_load(font_files[k]) != NULL);
        EXPECT_EQ(expected[k], text_width(all_96));
    }
}

UTEST(fonts_dump, DMP_7_missing_path_reported)
{
    DUMP_NEEDED();
    uint8_t *data = NULL;
    size_t size = 123;
    EXPECT_FALSE(dump_read("fnt/NO_SUCH_FILE.idx", &data, &size));
    EXPECT_TRUE(data == NULL);
}

// SYN-3 (TA-1.0.1.3 §4.12; REQ-1.0.1 NFR-7): none of the synthetic fonts is a shipped one.
UTEST(fonts_dump, SYN_3_not_the_shipped_fonts)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start());
    char dir[700];
    snprintf(dir, sizeof dir, "%s/syn3", SCRATCH);
    ASSERT_TRUE(text_test_write_fonts(dir));
    static const char *const synthetic[3] = {"TINY.FNT", "NORMAL.FNT", "LARGE.FNT"};
    for (size_t s = 0; s < NSYM(synthetic); s++) {
        size_t syn_size = 0;
        uint8_t *syn = syn_read(dir, synthetic[s], &syn_size);
        ASSERT_TRUE(syn != NULL && syn_size > 0);
        for (size_t k = 0; k < NSYM(font_names); k++) {
            char path[900];
            snprintf(path, sizeof path, "%s/ART/%s.FNT", game_dir(), font_names[k]);
            size_t size = 0;
            uint8_t *shipped = host_load_file(path, &size);
            ASSERT_TRUE(shipped != NULL && size > 0);
            EXPECT_TRUE(size != syn_size || memcmp(shipped, syn, size) != 0);
            host_free(shipped);
        }
        host_free(syn);
    }
}

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
