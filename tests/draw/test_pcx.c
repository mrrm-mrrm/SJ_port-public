// [DR-1.0.1 #72] [DR-1.0.1 #87] [DR-1.0.1 #144] draw.pcx (TA-1.0.1.3 §4.3, AD-12 (a), (q), §8;
// TA-1.0.1.6 §4.7; coding plans CP_72 §4, CP_87 §4, CP_144 §4): mpl_load, pcx_decode over a
// test-side builder, the loaders over files in a scratch save folder, draw_reset, the trace counts,
// the suite pcx_dump against the pictures' oracle (tools/fmt_pictures.py, pcx.py). Expected values
// are literals worked from CP_72 D-2, never computed by engine/draw. Pictures are malloc'ed
// exact-size blocks, so any read past the last token is an ASan report: that is how "no byte read"
// is proved. Deterministic, virtual time, host headless. Built a second time with PCX_EXITS as
// test_draw_pcx_exits, whose pcx_exit cases end the process; CTest runs each through
// tests/app/expect_exit.cmake.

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
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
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

enum { HEADER = 0x80, PALETTE = 768, PREFILL = 0xEE };

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))
#define BYTES(...) (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__})

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)((uint16_t)v >> 8);
}

// F-PCX's 80h-byte header at b: a well-formed one; the cases overwrite what they name.
static void header_fill(uint8_t *b, int xmin, int ymin, int xmax, int ymax, int bpl)
{
    memset(b, 0, HEADER);
    b[0] = 0x0A;
    b[1] = 5;
    b[2] = 1;
    b[3] = 8;
    put16(b + 4, xmin);
    put16(b + 6, ymin);
    put16(b + 8, xmax);
    put16(b + 10, ymax);
    put16(b + 0x42, bpl);
}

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

#ifdef PCX_EXITS

// A case ends the process through a fatal: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
static char exit_dir[700];

static void exit_begin(const char *leaf, bool picture, bool empty)
{
    if (!host_init(true)) {
        exit(98);
    }
    draw_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    if (!make_dir_of_save(leaf, exit_dir, sizeof exit_dir)) {
        exit(98);
    }
    if (empty) {
        static const uint8_t none[1] = {0};
        if (!write_named(exit_dir, "PIC.PCX", none, 0)) {
            exit(98);
        }
    }
    if (picture) {
        static uint8_t file[HEADER + 1 + PALETTE];
        header_fill(file, 0, 0, 0, 0, 1);
        file[HEADER] = 0x11;
        if (!write_named(exit_dir, "PIC.PCX", file, sizeof file)) {
            exit(98);
        }
    }
}

#define EXIT_CASE(id, leaf, picture, empty, stmt)                                                  \
    UTEST(pcx_exit, id)                                                                            \
    {                                                                                              \
        (void)utest_result;                                                                        \
        exit_begin(leaf, picture, empty);                                                          \
        stmt;                                                                                      \
        exit(99);                                                                                  \
    }

EXIT_CASE(show_missing, "show_missing", false, false, pcx_show("pic.pcx"))
EXIT_CASE(draw_missing, "draw_missing", false, false, pcx_draw("pic.pcx"))
EXIT_CASE(show_no_memory, "show_no_memory", true, false,
          (mem_test_fail_alloc(1), pcx_show("pic.pcx")))
EXIT_CASE(draw_no_memory, "draw_no_memory", true, false,
          (mem_test_fail_alloc(1), pcx_draw("pic.pcx")))
EXIT_CASE(show_empty, "show_empty", false, true, pcx_show("pic.pcx"))
EXIT_CASE(draw_empty, "draw_empty", false, true, pcx_draw("pic.pcx"))

// An installation folder without the file: the manifest name's FATAL_FILE inside file_open.
UTEST(pcx_exit, show_manifest_missing)
{
    (void)utest_result;
    exit_begin("show_manifest_missing", false, false);
    char game[800];
    snprintf(game, sizeof game, "%s/game", exit_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    pcx_show("mtitle.pcx");
    exit(99);
}

// [DR-1.0.1 #144] X-M: in mode 3 a manifest .MPL missing from the installation is FATAL_FILE inside
// file_open.
UTEST(pcx_exit, mpl_manifest_missing)
{
    (void)utest_result;
    exit_begin("mpl_manifest_missing", false, false);
    char game[800];
    snprintf(game, sizeof game, "%s/game", exit_dir);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    g_video_mode = 3;
    mpl_load("navwin");
    exit(99);
}

// CP_87 EXI-6 to EXI-8: a file of size bytes, a 1-row picture w = bpl wide whose bytes 80h on are
// 11h up to stream_end and 0 after.
static void short_file(size_t size, int w, size_t stream_end)
{
    static uint8_t file[PALETTE];
    memset(file, 0, sizeof file);
    header_fill(file, 0, 0, w - 1, 0, w);
    for (size_t i = HEADER; i < stream_end; i++) {
        file[i] = 0x11;
    }
    if (!write_named(exit_dir, "PIC.PCX", file, size)) {
        exit(98);
    }
}

EXIT_CASE(show_short, "show_short", false, false,
          (short_file(767, 1, HEADER + 1), pcx_show("pic.pcx")))
EXIT_CASE(draw_short, "draw_short", false, false,
          (short_file(767, 1, HEADER + 1), pcx_draw("pic.pcx")))
EXIT_CASE(draw_short_one, "draw_short_one", false, false,
          (short_file(1, 1, HEADER + 1), pcx_draw("pic.pcx")))
EXIT_CASE(draw_768_short, "draw_768_short", false, false,
          (short_file(PALETTE, 641, PALETTE), pcx_draw("pic.pcx")))

// F-SHORT: the picture in a 400-byte buffer, every byte from size on 11h, so a check one byte late
// reads it, ends the row and returns (exit 99).
static uint8_t f_short[400];

static void decode_short(int w, int h, const uint8_t *tokens, size_t n, uint32_t size)
{
    header_fill(f_short, 0, 0, w - 1, h - 1, w);
    if (n > 0) {
        memcpy(f_short + HEADER, tokens, n);
    }
    memset(f_short + size, 0x11, sizeof f_short - size);
    g_gfx_target_max_y = 199;
    pcx_decode(f_short, size, 0, 0);
}

EXIT_CASE(decode_header_short, "decode_header_short", false, false,
          decode_short(1, 0, NULL, 0, 0x7F))
EXIT_CASE(decode_stream_short, "decode_stream_short", false, false,
          decode_short(2, 3, (const uint8_t[]){1, 2, 3, 4, 5}, 5, HEADER + 5))
EXIT_CASE(decode_value_short, "decode_value_short", false, false,
          decode_short(2, 2, (const uint8_t[]){1, 2, 0xC2}, 3, HEADER + 3))

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_draw_pcx_exits: run with SDL_VIDEO_DRIVER=dummy\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif

// The size of the last block pcx_box made, which decode passes (CP_87 D-6).
static uint32_t box_size;

// F-PCX: header + tokens in an exact-size block; the caller frees it.
static uint8_t *pcx_box(int xmin, int ymin, int xmax, int ymax, int bpl, const uint8_t *tokens,
                        size_t n)
{
    uint8_t *b = malloc(HEADER + n);
    if (b == NULL) {
        exit(98);
    }
    header_fill(b, xmin, ymin, xmax, ymax, bpl);
    if (n > 0) {
        memcpy(b + HEADER, tokens, n);
    }
    box_size = (uint32_t)(HEADER + n);
    return b;
}

// A picture w x h from (0, 0) with bpl bytes a line.
static uint8_t *pcx_new(int w, int h, int bpl, const uint8_t *tokens, size_t n)
{
    return pcx_box(0, 0, w - 1, h - 1, bpl, tokens, n);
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
    return true;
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

static void want_at(size_t off, const uint8_t *b, size_t n) { memcpy(want + off, b, n); }

static void want_fill(size_t off, uint8_t v, size_t n) { memset(want + off, v, n); }

static bool target_is_want(void) { return memcmp(g_gfx_target_bits, want, want_size()) == 0; }

// The standard F-TGT with a clean model.
static bool case_start(int16_t w, int16_t h)
{
    if (!start()) {
        return false;
    }
    tgt_make(w, h, 0, 0);
    want_clear();
    return true;
}

// Decodes the block pcx_box last made with its size, and frees it.
static void decode(uint8_t *p, int16_t x, int16_t y)
{
    pcx_decode(p, box_size, x, y);
    free(p);
}

// ------------------------------------------------------------------------------------- the RLE

UTEST(pcx, RLE_1_counts)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 1, 1, BYTES(0xBF)), 0, 0);
    want_at(0, BYTES(0xBF));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 1, 1, BYTES(0xC1, 0x07)), 0, 0);
    want_at(0, BYTES(0x07));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 1, 2, BYTES(0xC2, 0x07)), 0, 0);
    want_fill(0, 0x07, 2);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_x = 100;
    decode(pcx_new(65, 1, 65, BYTES(0xFF, 0x07, 0xC2, 0x21)), 0, 0);
    want_fill(0, 0x07, 63);
    want_fill(63, 0x21, 2);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, RLE_2_count_zero)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 1, 1, BYTES(0xC0, 0x07, 0x05)), 0, 0);
    want_at(0, BYTES(0x05));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, RLE_3_value_never_a_count)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(3, 1, 3, BYTES(0xC2, 0xC5, 0xC1, 0xFF)), 0, 0);
    want_at(0, BYTES(0xC5, 0xC5, 0xFF));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, RLE_4_run_at_row_end)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(4, 2, 4, BYTES(0xC4, 0x11, 0xC4, 0x22)), 0, 0);
    want_fill(0, 0x11, 4);
    want_fill(16, 0x22, 4);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(4, 2, 4, BYTES(0xC5, 0x07, 0xC4, 0x22)), 0, 0);
    want_fill(0, 0x07, 4);
    want_fill(16, 0x22, 4);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(5, 2, 5, BYTES(0xFF, 0x07, 0xC5, 0x22)), 0, 0);
    want_fill(0, 0x07, 5);
    want_fill(16, 0x22, 5);
    EXPECT_TRUE(target_is_want());
}

// ---------------------------------------------------------------------------------- the header

UTEST(pcx, HDR_1_position_and_words)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_box(3, 5, 6, 6, 4, BYTES(1, 2, 3, 4, 5, 6, 7, 8)), 1, 2);
    want_at(2 * 16 + 1, BYTES(1, 2, 3, 4));
    want_at(3 * 16 + 1, BYTES(5, 6, 7, 8));
    EXPECT_TRUE(target_is_want());

    // w and bpl 300, from words with a high byte: 4 x 63 + 48.
    ASSERT_TRUE(case_start(320, 8));
    decode(pcx_box(256, 256, 555, 256, 300, BYTES(0xFF, 1, 0xFF, 1, 0xFF, 1, 0xFF, 1, 0xF0, 2)), 0,
           0);
    want_fill(0, 1, 252);
    want_fill(252, 2, 48);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, HDR_2_unread_fields)
{
    ASSERT_TRUE(case_start(16, 8));
    uint8_t *p = pcx_new(2, 1, 2, BYTES(0x11, 0x22));
    p[1] = 0;
    p[2] = 0;
    p[3] = 0;
    decode(p, 0, 0);
    want_at(0, BYTES(0x11, 0x22));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, HDR_3_heights)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_box(0, 3, 0, 3, 1, BYTES(0x11)), 0, 0);
    want_at(0, BYTES(0x11));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_box(0, 3, 0, 2, 1, NULL, 0), 0, 0);
    EXPECT_TRUE(target_is_want());

    // h FFFFh: only max_y stops the rows; the block holds just those two.
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 1;
    decode(pcx_box(0, 3, 0, 1, 1, BYTES(0x11, 0x22)), 0, 0);
    want_at(0, BYTES(0x11));
    want_at(16, BYTES(0x22));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, HDR_4_bpl_zero)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 3, 0, NULL, 0), 0, 0);
    EXPECT_TRUE(target_is_want());
}

// ---------------------------------------------------------------------------------- the columns

UTEST(pcx, COL_1_width)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(4, 1, 4, BYTES(1, 2, 3, 4)), 0, 0);
    want_at(0, BYTES(1, 2, 3, 4));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_box(5, 0, 4, 1, 4, BYTES(1, 2, 3, 4, 5, 6, 7, 8)), 0, 0);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, COL_2_padding)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(4, 1, 5, BYTES(1, 2, 3, 4, 5)), 0, 0);
    want_at(0, BYTES(2, 3, 4));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(6, 1, 8, BYTES(1, 2, 3, 4, 5, 6, 7, 8)), 0, 0);
    want_at(0, BYTES(3, 4, 5, 6));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(3, 1, 6, BYTES(1, 2, 3, 4, 5, 6)), 0, 0);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, COL_3_bpl_below_width)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(5, 1, 4, BYTES(1, 2, 3, 4)), 0, 0);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, COL_4_max_x)
{
    static const struct {
        int16_t max_x;
        size_t pixels;
    } cases[] = {{4, 5}, {6, 7}, {7, 8}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(case_start(16, 8));
        g_gfx_target_max_x = cases[k].max_x;
        decode(pcx_new(8, 2, 8, BYTES(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16)), 0,
               0);
        want_at(0, BYTES(1, 2, 3, 4, 5, 6, 7, 8));
        want_at(16, BYTES(9, 10, 11, 12, 13, 14, 15, 16));
        want_fill(cases[k].pixels, PREFILL, 8 - cases[k].pixels);
        want_fill(16 + cases[k].pixels, PREFILL, 8 - cases[k].pixels);
        EXPECT_TRUE(target_is_want());
    }
}

UTEST(pcx, COL_5_limit_is_position)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_x = 4;
    decode(pcx_new(8, 1, 8, BYTES(1, 2, 3, 4, 5, 6, 7, 8)), 3, 0);
    want_at(3, BYTES(1, 2, 3, 4, 5));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, COL_6_max_x_unsigned)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_x = -1;
    decode(pcx_new(4, 1, 5, BYTES(1, 2, 3, 4, 5)), 0, 0);
    want_at(0, BYTES(1, 2, 3, 4));
    EXPECT_TRUE(target_is_want());
}

// ------------------------------------------------------------------------------------- the rows

UTEST(pcx, ROW_1_max_y)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 2;
    decode(pcx_new(1, 5, 1, BYTES(1, 2, 3)), 0, 0);
    want_at(0, BYTES(1));
    want_at(16, BYTES(2));
    want_at(32, BYTES(3));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, ROW_2_y_at_limit)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 2;
    decode(pcx_new(1, 2, 1, BYTES(1)), 0, 2);
    want_at(32, BYTES(1));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 2;
    decode(pcx_new(1, 2, 1, NULL, 0), 0, 3);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, ROW_3_above_the_top)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 2, 1, BYTES(0x11, 0x22)), 0, -1);
    want_at(0, BYTES(0x22));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 2, 1, BYTES(0x11, 0x22)), 0, -2);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, ROW_4_sum_wraps)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 1, 1, NULL, 0), 0, 32767);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 32767;
    decode(pcx_new(1, 3, 1, BYTES(1, 2, 3)), 0, 32767);
    EXPECT_TRUE(target_is_want());

    // The same with the rows pulled onto the bitmap by the origin: rows 1 and 2 show only when
    // row + y wraps past 32767, so the wrap is seen, not only inferred.
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 32767;
    g_gfx_target_origin_y = -32766;
    decode(pcx_new(1, 3, 1, BYTES(1, 2, 3)), 0, 32767);
    want_at(16, BYTES(1));
    want_at(32, BYTES(2));
    want_at(48, BYTES(3));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = -1;
    decode(pcx_new(1, 1, 1, NULL, 0), 0, 0);
    EXPECT_TRUE(target_is_want());
}

// ----------------------------------------------------------------------------------- the target

UTEST(pcx, TGT_1_margins)
{
    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    want_clear();
    decode(pcx_new(1, 1, 1, BYTES(0x11)), 0, 0);
    want_at((size_t)(2 * g_gfx_target_stride + 4), BYTES(0x11));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(start());
    tgt_make(16, 8, 4, 2);
    want_clear();
    decode(pcx_new(1, 1, 1, BYTES(0x22)), 1, 1);
    want_at((size_t)(3 * g_gfx_target_stride + 5), BYTES(0x22));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, TGT_2_off_the_row)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(4, 1, 4, BYTES(1, 2, 3, 4)), 14, 0);
    want_at(14, BYTES(1, 2, 3, 4));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 1, 2, BYTES(1, 2)), -1, 0);
    want_at(0, BYTES(2));
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(1, 1, 1, BYTES(1)), -1, 1);
    want_at(15, BYTES(1));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, TGT_3_last_byte)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 1, 2, BYTES(1, 2)), 15, 7);
    want_at(127, BYTES(1));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, TGT_4_rows_below_bitmap)
{
    ASSERT_TRUE(case_start(16, 8));
    g_gfx_target_max_y = 12;
    decode(pcx_new(1, 13, 1, BYTES(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13)), 0, 0);
    for (uint8_t i = 0; i < 8; i++) {
        want[(size_t)i * 16] = (uint8_t)(i + 1);
    }
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, TGT_5_no_target)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(g_gfx_target_bits == NULL);
    decode(pcx_new(1, 1, 1, BYTES(0x11)), 0, 0);
    EXPECT_TRUE(g_gfx_target_bits == NULL);

    static const bool stride_case[] = {true, false};
    for (size_t k = 0; k < NSYM(stride_case); k++) {
        ASSERT_TRUE(case_start(16, 8));
        int16_t stride = g_gfx_target_stride;
        int16_t rows = g_gfx_target_rows;
        if (stride_case[k]) {
            g_gfx_target_stride = 0;
        } else {
            g_gfx_target_rows = 0;
        }
        decode(pcx_new(1, 2, 1, BYTES(0x11, 0x22)), 0, 0);
        g_gfx_target_stride = stride;
        g_gfx_target_rows = rows;
        EXPECT_TRUE(target_is_want());
    }
}

// ---------------------------------------------------------------------------------- the loaders

static uint8_t file_block[70000];

// F-FILE's name in the case's save folder: F-PCX, then extra bytes, then the palette.
static bool pcx_file_write(const char *leaf, int w, int h, const uint8_t *tokens, size_t n,
                           const uint8_t *extra, size_t extra_n, const uint8_t *palette)
{
    char dir[700];
    if (!make_dir_of_save(leaf, dir, sizeof dir)) {
        return false;
    }
    header_fill(file_block, 0, 0, w - 1, h - 1, w);
    memcpy(file_block + HEADER, tokens, n);
    if (extra_n > 0) {
        memcpy(file_block + HEADER + n, extra, extra_n);
    }
    memcpy(file_block + HEADER + n + extra_n, palette, PALETTE);
    return write_named(dir, "PIC.PCX", file_block, HEADER + n + extra_n + PALETTE);
}

static uint8_t pal_in[PALETTE];

static void pal_ramp(void)
{
    for (int i = 0; i < PALETTE; i++) {
        pal_in[i] = (uint8_t)(1 + i * 7 % 250);
    }
}

static bool palette_is_ramp(void)
{
    for (int i = 0; i < PALETTE; i++) {
        if (g_palette[i] != (uint8_t)((1 + i * 7 % 250) >> 2)) {
            return false;
        }
    }
    return true;
}

UTEST(pcx, LOD_1_pcx_draw)
{
    ASSERT_TRUE(case_start(16, 8));
    pal_ramp();
    ASSERT_TRUE(pcx_file_write("lod1", 2, 2, BYTES(1, 2, 3, 4), NULL, 0, pal_in));
    uint8_t dac[PALETTE];
    uint8_t screen[64000];
    memcpy(dac, host_dac(), sizeof dac);
    memcpy(screen, host_screen(), sizeof screen);
    size_t live = mem_test_live();
    pcx_draw("pic.pcx");
    want_at(0, BYTES(1, 2));
    want_at(16, BYTES(3, 4));
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(2, g_pcx_width);
    EXPECT_EQ(2, g_pcx_height);
    EXPECT_TRUE(palette_is_ramp());
    EXPECT_EQ(0, memcmp(dac, host_dac(), sizeof dac));
    EXPECT_EQ(0, memcmp(screen, host_screen(), sizeof screen));
    EXPECT_EQ(live, mem_test_live());
}

UTEST(pcx, LOD_2_pcx_show)
{
    ASSERT_TRUE(case_start(320, 200));
    pal_ramp();
    ASSERT_TRUE(pcx_file_write("lod2", 2, 2, BYTES(1, 2, 3, 4), NULL, 0, pal_in));
    size_t live = mem_test_live();
    pcx_show("pic.pcx");
    want_at(0, BYTES(1, 2));
    want_at(320, BYTES(3, 4));
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(2, g_pcx_width);
    EXPECT_EQ(2, g_pcx_height);
    EXPECT_TRUE(palette_is_ramp());
    EXPECT_EQ(0, memcmp(g_palette, host_dac(), PALETTE));
    EXPECT_EQ(0, memcmp(want, host_screen(), 64000));
    EXPECT_EQ(live, mem_test_live());
}

UTEST(pcx, PAL_1_shift)
{
    static const struct {
        uint8_t in, out;
    } cases[] = {{0x00, 0}, {0x03, 0}, {0x04, 1}, {0xFC, 0x3F}, {0xFF, 0x3F}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        for (int loader = 0; loader < 2; loader++) {
            ASSERT_TRUE(case_start(16, 8));
            memset(pal_in, 0x80, sizeof pal_in);
            pal_in[0] = cases[k].in;
            pal_in[767] = cases[k].in;
            ASSERT_TRUE(pcx_file_write("pal1", 1, 1, BYTES(1), NULL, 0, pal_in));
            if (loader == 0) {
                pcx_draw("pic.pcx");
            } else {
                pcx_show("pic.pcx");
            }
            EXPECT_EQ(cases[k].out, g_palette[0]);
            EXPECT_EQ(cases[k].out, g_palette[767]);
            EXPECT_EQ(0x20, g_palette[1]);
        }
    }
}

UTEST(pcx, PAL_2_last_768_bytes)
{
    static const uint8_t marker_00[] = {0x00};
    static const uint8_t filler[] = {0x0C, 0x0C, 0x55, 0x66, 0x0C};
    static const struct {
        const uint8_t *extra;
        size_t n;
    } cases[] = {{marker_00, sizeof marker_00}, {filler, sizeof filler}, {NULL, 0}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(case_start(16, 8));
        pal_ramp();
        ASSERT_TRUE(pcx_file_write("pal2", 1, 1, BYTES(1), cases[k].extra, cases[k].n, pal_in));
        pcx_draw("pic.pcx");
        EXPECT_TRUE(palette_is_ramp());
    }
}

// A file of size bytes: bytes 80h on from a pattern, the first HEADER a 1 x 1 picture whose token
// is literal 11h.
static bool big_file(const char *leaf, size_t size)
{
    char dir[700];
    if (!make_dir_of_save(leaf, dir, sizeof dir)) {
        return false;
    }
    for (size_t i = 0; i < size; i++) {
        file_block[i] = (uint8_t)(1 + (i * 3 + i / 256) % 251);
    }
    header_fill(file_block, 0, 0, 0, 0, 1);
    file_block[HEADER] = 0x11;
    return write_named(dir, "PIC.PCX", file_block, size);
}

UTEST(pcx, PAL_3_low_word_of_the_length)
{
    ASSERT_TRUE(case_start(16, 8));
    ASSERT_TRUE(big_file("pal3a", 65535));
    pcx_draw("pic.pcx");
    for (int i = 0; i < PALETTE; i++) {
        ASSERT_EQ(file_block[64767 + i] >> 2, g_palette[i]);
    }
    want_at(0, BYTES(0x11));
    EXPECT_TRUE(target_is_want());

    // 0 bytes read: a zeroed block, read at FD00h; the sizes come from its zero header.
    ASSERT_TRUE(case_start(16, 8));
    ASSERT_TRUE(big_file("pal3b", 65536));
    memset(g_palette, 0x55, sizeof g_palette);
    pcx_draw("pic.pcx");
    for (int i = 0; i < PALETTE; i++) {
        ASSERT_EQ(0, g_palette[i]);
    }
    EXPECT_EQ(1, g_pcx_width);
    EXPECT_EQ(1, g_pcx_height);
    EXPECT_TRUE(target_is_want());

    // 768 bytes read (66,304 & FFFFh): the palette is the file's first 768 bytes.
    ASSERT_TRUE(case_start(16, 8));
    ASSERT_TRUE(big_file("pal3c", 66304));
    pcx_draw("pic.pcx");
    for (int i = 0; i < PALETTE; i++) {
        ASSERT_EQ(file_block[i] >> 2, g_palette[i]);
    }
    want_at(0, BYTES(0x11));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, DIM_1_sizes_wrap)
{
    ASSERT_TRUE(case_start(16, 8));
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("dim1", dir, sizeof dir));
    memset(file_block, 0, HEADER + PALETTE);
    header_fill(file_block, 0xFFFF, 7, 32767, 6, 0);
    ASSERT_TRUE(write_named(dir, "PIC.PCX", file_block, HEADER + PALETTE));
    pcx_draw("pic.pcx");
    EXPECT_EQ(-32767, g_pcx_width);
    EXPECT_EQ(0, g_pcx_height);
}

UTEST(pcx, DIM_2_decode_alone)
{
    ASSERT_TRUE(case_start(16, 8));
    g_pcx_width = 77;
    g_pcx_height = 88;
    memset(g_palette, 0x15, sizeof g_palette);
    uint8_t dac[PALETTE];
    memcpy(dac, host_dac(), sizeof dac);
    decode(pcx_new(1, 1, 1, BYTES(0x11)), 0, 0);
    EXPECT_EQ(77, g_pcx_width);
    EXPECT_EQ(88, g_pcx_height);
    for (int i = 0; i < PALETTE; i++) {
        ASSERT_EQ(0x15, g_palette[i]);
    }
    EXPECT_EQ(0, memcmp(dac, host_dac(), sizeof dac));
}

// --------------------------------------------------------------------------------- short blocks

UTEST(pcx, SHT_1_header_only)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_box(0, 3, 0, 2, 1, NULL, 0), 0, 0);
    EXPECT_EQ(0x80u, box_size);
    EXPECT_TRUE(target_is_want());

    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 3, 0, NULL, 0), 0, 0);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, SHT_2_last_token_at_the_end)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 3, 2, BYTES(1, 2, 3, 4, 5, 6)), 0, 0);
    EXPECT_EQ(0x86u, box_size);
    want_at(0, BYTES(1, 2));
    want_at(16, BYTES(3, 4));
    want_at(32, BYTES(5, 6));
    EXPECT_EQ(6, g_gfx_target_bits[33]);
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, SHT_3_run_value_at_the_end)
{
    ASSERT_TRUE(case_start(16, 8));
    decode(pcx_new(2, 2, 2, BYTES(1, 2, 0xC2, 0x33)), 0, 0);
    want_at(0, BYTES(1, 2));
    want_at(16, BYTES(0x33, 0x33));
    EXPECT_TRUE(target_is_want());
}

UTEST(pcx, SHT_4_file_of_768)
{
    for (int loader = 0; loader < 2; loader++) {
        ASSERT_TRUE(case_start(16, 8));
        char dir[700];
        ASSERT_TRUE(make_dir_of_save("sht4", dir, sizeof dir));
        header_fill(file_block, 0, 0, 0, 0, 1);
        file_block[HEADER] = 0x11;
        for (int i = HEADER + 1; i < PALETTE; i++) {
            file_block[i] = (uint8_t)(i * 5);
        }
        ASSERT_TRUE(write_named(dir, "PIC.PCX", file_block, PALETTE));
        if (loader == 0) {
            pcx_draw("pic.pcx");
        } else {
            pcx_show("pic.pcx");
        }
        want_at(0, BYTES(0x11));
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(2, g_palette[0]);
        for (int i = 0; i < PALETTE; i++) {
            ASSERT_EQ(file_block[i] >> 2, g_palette[i]);
        }
        EXPECT_EQ(1, g_pcx_width);
        EXPECT_EQ(1, g_pcx_height);
    }
}

UTEST(pcx, SHT_5_stream_into_marker_and_palette)
{
    ASSERT_TRUE(case_start(16, 8));
    memset(pal_in, 0x80, sizeof pal_in);
    pal_in[0] = 0x22;
    ASSERT_TRUE(pcx_file_write("sht5", 3, 1, BYTES(0x11), BYTES(0x0C), pal_in));
    pcx_draw("pic.pcx");
    want_at(0, BYTES(0x11, 0x0C, 0x22));
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(8, g_palette[0]);
}

UTEST(pcx, SHT_6_size_is_the_length)
{
    ASSERT_TRUE(case_start(16, 8));
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("sht6", dir, sizeof dir));
    memset(file_block, 0x55, 66304);
    header_fill(file_block, 0, 0, 640, 0, 641);
    memset(file_block + HEADER, 0x11, PALETTE - HEADER);
    ASSERT_TRUE(write_named(dir, "PIC.PCX", file_block, 66304));
    pcx_draw("pic.pcx");
    want_fill(0, 0x11, 16);
    EXPECT_TRUE(target_is_want());
}

// ------------------------------------------------------------------------------- [DR-1.0.1 #144]
// mpl_load (CP_144 §4): synthetic files in the case's save folder, g_palette prefilled with
// 0x40 + i % 0xC0 so that every byte a file writes (at most 63) differs from it; the DAC and the
// live block count are checked after every call.

static uint8_t mpl_want[PALETTE];
static uint8_t mpl_dac[PALETTE];
static size_t mpl_live;
static char mpl_dir[700];

static uint8_t mpl_prefill(int i) { return (uint8_t)(0x40 + i % 0xC0); }

static bool mpl_start(const char *leaf, int16_t mode)
{
    if (!case_start(16, 8) || !make_dir_of_save(leaf, mpl_dir, sizeof mpl_dir)) {
        return false;
    }
    g_video_mode = mode;
    for (int i = 0; i < PALETTE; i++) {
        g_palette[i] = mpl_prefill(i);
        mpl_want[i] = mpl_prefill(i);
    }
    memcpy(mpl_dac, host_dac(), sizeof mpl_dac);
    mpl_live = mem_test_live();
    return true;
}

// A file of n bytes: first, last, then bytes 1 + (seed + k) % 63 (never 0, never the prefill).
static uint8_t mpl_file[2 + PALETTE + 8];

static bool mpl_write(const char *name, int first, int last, size_t n, int seed)
{
    mpl_file[0] = (uint8_t)first;
    mpl_file[1] = (uint8_t)last;
    for (size_t k = 2; k < sizeof mpl_file; k++) {
        mpl_file[k] = (uint8_t)(1 + ((size_t)seed + k) % 63);
    }
    return write_named(mpl_dir, name, mpl_file, n);
}

// mpl_want gets count bytes of the last mpl_write's data at palette index at.
static void mpl_expect(size_t at, size_t count) { memcpy(mpl_want + at, mpl_file + 2, count); }

static bool mpl_ok(void)
{
    bool pal = memcmp(g_palette, mpl_want, PALETTE) == 0;
    bool dac = memcmp(host_dac(), mpl_dac, PALETTE) == 0;
    bool live = mem_test_live() == mpl_live;
    if (!pal || !dac || !live) {
        fprintf(stderr, "mpl: palette %d dac %d live %d\n", pal, dac, live);
    }
    return pal && dac && live;
}

UTEST(pcx, MPL_1_copy)
{
    ASSERT_TRUE(mpl_start("mpl1", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 5, 7, 2 + 9, 1));
    mpl_load("pal");
    mpl_expect(15, 9);
    EXPECT_NE(mpl_prefill(23), g_palette[23]);
    EXPECT_EQ(mpl_file[10], g_palette[23]);
    EXPECT_EQ(mpl_prefill(14), g_palette[14]);
    EXPECT_EQ(mpl_prefill(24), g_palette[24]);
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, MPL_2_mode)
{
    static const int16_t modes[] = {0, 2, 4};
    for (size_t k = 0; k < NSYM(modes); k++) {
        ASSERT_TRUE(mpl_start("mpl2", modes[k]));
        ASSERT_TRUE(mpl_write("PAL.MPL", 5, 7, 2 + 9, 1));
        mpl_load("pal");
        EXPECT_TRUE(mpl_ok());
    }
    // Nothing is opened before the guard: a missing manifest name is no fatal in mode 0.
    ASSERT_TRUE(mpl_start("mpl2", 0));
    char game[800];
    snprintf(game, sizeof game, "%s/empty_game", mpl_dir);
    ASSERT_TRUE(host_make_dirs(game));
    ASSERT_TRUE(content_set_installation(game));
    mpl_load("navwin");
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, MPL_3_name)
{
    static const struct {
        const char *file, *arg;
        bool read;
    } cases[] = {
        {"ABCD.MPL", "abcd", true}, {"ABCDE.MPL", "abcde", true},  {"A.MPL", "a.mpl", true},
        {".ABC", ".abc", false},    {"ABCD.MP", "abcd.mp", false},
    };
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(mpl_start("mpl3", 3));
        ASSERT_TRUE(mpl_write(cases[k].file, 0, 0, 2 + 3, (int)k * 7));
        mpl_load(cases[k].arg);
        if (cases[k].read) {
            mpl_expect(0, 3);
        }
        EXPECT_TRUE(mpl_ok());
    }
    ASSERT_TRUE(mpl_start("mpl3", 3));
    char longname[301];
    memset(longname, 'a', 300);
    longname[300] = '\0';
    mpl_load(longname);
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, MPL_4_file_end)
{
    static const struct {
        size_t n, copied;
    } cases[] = {{2 + 9, 9}, {2 + 8, 8}, {2 + 10, 9}, {3, 1}, {2, 0}, {1, 0}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(mpl_start("mpl4", 3));
        ASSERT_TRUE(mpl_write("PAL.MPL", 0x10, 0x12, cases[k].n, (int)k));
        mpl_load("pal");
        mpl_expect(48, cases[k].copied);
        EXPECT_TRUE(mpl_ok());
    }
}

UTEST(pcx, MPL_5_order)
{
    ASSERT_TRUE(mpl_start("mpl5", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 0x11, 0x10, 2 + 9, 2));
    mpl_load("pal");
    EXPECT_TRUE(mpl_ok());

    ASSERT_TRUE(mpl_start("mpl5", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 0x10, 0x10, 2 + 3, 3));
    mpl_load("pal");
    mpl_expect(48, 3);
    EXPECT_TRUE(mpl_ok());

    ASSERT_TRUE(mpl_start("mpl5", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 0xFE, 0x40, 2 + 9, 4));
    mpl_load("pal");
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, MPL_6_palette_end)
{
    ASSERT_TRUE(mpl_start("mpl6", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 0xFF, 0xFF, 2 + 3, 5));
    mpl_load("pal");
    mpl_expect(765, 3);
    EXPECT_EQ(mpl_prefill(764), g_palette[764]);
    EXPECT_TRUE(mpl_ok());

    ASSERT_TRUE(mpl_start("mpl6", 3));
    ASSERT_TRUE(mpl_write("PAL.MPL", 0x00, 0xFF, 2 + PALETTE, 6));
    mpl_load("pal");
    mpl_expect(0, PALETTE);
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, MPL_7_missing)
{
    ASSERT_TRUE(mpl_start("mpl7", 3));
    mpl_load("none");
    EXPECT_TRUE(mpl_ok());
}

UTEST(pcx, RST_1_draw_reset)
{
    ASSERT_TRUE(start());
    g_pcx_width = 320;
    g_pcx_height = 200;
    draw_reset();
    EXPECT_EQ(0, g_pcx_width);
    EXPECT_EQ(0, g_pcx_height);
}

#ifdef SJPORT_TRACE

UTEST(pcx, TRC_1_trace_counts)
{
    ASSERT_TRUE(case_start(16, 8));
    pal_ramp();
    ASSERT_TRUE(pcx_file_write("trc1", 1, 1, BYTES(1), NULL, 0, pal_in));
    char dir[700];
    snprintf(dir, sizeof dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    pcx_show("pic.pcx");
    pcx_draw("pic.pcx");
    // [DR-1.0.1 #144] MPL-T.
    g_video_mode = 3;
    mpl_file[0] = 0;
    mpl_file[1] = 0;
    char save[700];
    snprintf(save, sizeof save, "%s/trc1", SCRATCH);
    ASSERT_TRUE(write_named(save, "PAL.MPL", mpl_file, 5));
    mpl_load("pal");
    ASSERT_TRUE(trace_finish());

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tpcx_show\t1\t1\n"
                                   "0\tSJ\tpcx_decode\t2\t2\n"
                                   "0\tSJ\tpcx_draw\t1\t3\n"
                                   "0\tSJ\tmpl_load\t1\t4\n";
    char path[800];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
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
                "SJPORT_GAME_DIR is not set: the pcx_dump cases need the pictures' oracle");       \
        }                                                                                          \
    } while (0)

static bool dump_read(const char *rel, uint8_t **data, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    *data = host_load_file(path, size);
    return *data != NULL;
}

typedef struct Dump {
    uint8_t *idx, *pal, *file;
    size_t idx_size, pal_size, file_size;
} Dump;

static const char *const six[] = {"MTITLE", "NEBULA1", "OH", "OPTION", "SF", "TITLE"};
enum { MANIFEST_FIVE = 5, TITLE_INDEX = 5 };

// The name's oracle pictures and game file; false on any missing part.
static bool dump_get(const char *name, Dump *d)
{
    char rel[64];
    snprintf(rel, sizeof rel, "pcx/%s.idx", name);
    if (!dump_read(rel, &d->idx, &d->idx_size)) {
        return false;
    }
    snprintf(rel, sizeof rel, "pcx/%s.pal", name);
    if (!dump_read(rel, &d->pal, &d->pal_size)) {
        return false;
    }
    char path[900];
    snprintf(path, sizeof path, "%s/ART/%s.PCX", game_dir(), name);
    d->file = host_load_file(path, &d->file_size);
    return d->file != NULL && d->idx_size == 64000 && d->pal_size == PALETTE;
}

static void dump_free(Dump *d)
{
    host_free(d->idx);
    host_free(d->pal);
    host_free(d->file);
}

UTEST(pcx_dump, DMP_1_index)
{
    DUMP_NEEDED();
    uint8_t *index = NULL;
    size_t index_size = 0;
    ASSERT_TRUE(dump_read("index.json", &index, &index_size));
    int keys = 0;
    const char *p = (const char *)index;
    while ((p = strstr(p, "\"pcx/")) != NULL) {
        {
            int w = 0;
            int h = 0;
            char name[32] = "";
            ASSERT_EQ(
                3, sscanf(p, "\"pcx/%31[^.].idx\": {\"width\": %d, \"height\": %d}", name, &w, &h));
            EXPECT_EQ(320, w);
            EXPECT_EQ(200, h);
            keys++;
        }
        p += 5;
    }
    host_free(index);
    ASSERT_EQ(6, keys);
    for (size_t k = 0; k < NSYM(six); k++) {
        Dump d;
        ASSERT_TRUE(dump_get(six[k], &d));
        EXPECT_EQ(64000u, d.idx_size);
        EXPECT_EQ(768u, d.pal_size);
        dump_free(&d);
    }
}

// Every pixel is written: decoded over two prefills.
UTEST(pcx_dump, DMP_2_all_through_decode)
{
    DUMP_NEEDED();
    for (size_t k = 0; k < NSYM(six); k++) {
        Dump d;
        ASSERT_TRUE(dump_get(six[k], &d));
        static const uint8_t fills[] = {0x00, 0xFF};
        for (size_t f = 0; f < NSYM(fills); f++) {
            ASSERT_TRUE(start());
            DRAWBUF *t = tgt_make(320, 200, 0, 0);
            memset(t->bits, fills[f], 64000);
            pcx_decode(d.file, (uint32_t)d.file_size, 0, 0);
            ASSERT_EQ(0, memcmp(g_gfx_target_bits, d.idx, 64000));
        }
        dump_free(&d);
    }
}

static void loader_begin(void)
{
    if (!start()) {
        exit(98);
    }
    tgt_make(320, 200, 0, 0);
}

static int check_picture(const Dump *d)
{
    int bad = memcmp(g_gfx_target_bits, d->idx, 64000) != 0;
    bad += memcmp(g_palette, d->pal, PALETTE) != 0;
    bad += g_pcx_width != 320;
    bad += g_pcx_height != 200;
    return bad;
}

static int run_draw(const char *name, const Dump *d)
{
    loader_begin();
    uint8_t dac[PALETTE];
    memcpy(dac, host_dac(), sizeof dac);
    pcx_draw(name);
    return check_picture(d) + (memcmp(dac, host_dac(), PALETTE) != 0);
}

static int run_show(const char *name, const Dump *d)
{
    loader_begin();
    pcx_show(name);
    return check_picture(d) + (memcmp(host_dac(), d->pal, PALETTE) != 0) +
           (memcmp(host_screen(), d->idx, 64000) != 0);
}

UTEST(pcx_dump, DMP_3_draw_installation)
{
    DUMP_NEEDED();
    ASSERT_TRUE(content_set_installation(game_dir()));
    for (size_t k = 0; k < MANIFEST_FIVE; k++) {
        Dump d;
        ASSERT_TRUE(dump_get(six[k], &d));
        char name[32];
        snprintf(name, sizeof name, "%s.PCX", six[k]);
        EXPECT_EQ(0, run_draw(name, &d));
        dump_free(&d);
    }
    Dump d;
    ASSERT_TRUE(dump_get("MTITLE", &d));
    EXPECT_EQ(0, run_draw("mtitle.pcx", &d));
    dump_free(&d);
}

UTEST(pcx_dump, DMP_4_show_installation)
{
    DUMP_NEEDED();
    ASSERT_TRUE(content_set_installation(game_dir()));
    for (size_t k = 0; k < MANIFEST_FIVE; k++) {
        Dump d;
        ASSERT_TRUE(dump_get(six[k], &d));
        char name[32];
        snprintf(name, sizeof name, "%s.PCX", six[k]);
        EXPECT_EQ(0, run_show(name, &d));
        dump_free(&d);
    }
}

UTEST(pcx_dump, DMP_5_title_from_save_folder)
{
    DUMP_NEEDED();
    Dump d;
    ASSERT_TRUE(dump_get(six[TITLE_INDEX], &d));
    char dir[700];
    ASSERT_TRUE(make_dir_of_save("dmp5", dir, sizeof dir));
    ASSERT_TRUE(write_named(dir, "TITLE.PCX", d.file, d.file_size));
    EXPECT_EQ(0, run_draw("TITLE.PCX", &d));
    EXPECT_EQ(0, run_show("TITLE.PCX", &d));
    dump_free(&d);
}

// [DR-1.0.1 #144] MPL-8: every shipped ART\*.MPL through mpl_load, the 53 manifest names from the
// installation and the 2 others (files.md) from the case's save folder; expected bytes from
// host_load_file.
typedef struct MplWalk {
    char names[64][16];
    int count;
} MplWalk;

static bool mpl_visit(const char *rel, void *ctx)
{
    MplWalk *w = ctx;
    size_t n = strlen(rel);
    if (strncmp(rel, "ART\\", 4) == 0 && n > 8 && n - 4 < sizeof w->names[0] &&
        strcmp(rel + n - 4, ".MPL") == 0 && w->count < 64) {
        memcpy(w->names[w->count], rel + 4, n - 8);
        w->names[w->count][n - 8] = '\0';
        w->count++;
    }
    return true;
}

UTEST(pcx_dump, MPL_8_shipped)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start());
    ASSERT_TRUE(content_set_installation(game_dir()));
    static MplWalk walk;
    walk.count = 0;
    ASSERT_TRUE(content_list(mpl_visit, &walk));
    ASSERT_EQ(55, walk.count);
    int full = 0;
    int high = 0;
    for (int k = 0; k < walk.count; k++) {
        const char *stem = walk.names[k];
        char path[900];
        snprintf(path, sizeof path, "%s/ART/%s.MPL", game_dir(), stem);
        size_t size = 0;
        uint8_t *data = host_load_file(path, &size);
        ASSERT_TRUE(data != NULL);
        ASSERT_TRUE(size >= 2);
        int first = data[0];
        int last = data[1];
        ASSERT_TRUE(last >= first);
        EXPECT_EQ((size_t)(2 + 3 * (last - first + 1)), size);
        full += first == 0x00 && last == 0xFF;
        high += first == 0x40 && last == 0xFE;
        bool other = strcmp(stem, "TAV1OLD") == 0 || strcmp(stem, "WHR1") == 0;
        ASSERT_TRUE(mpl_start("mpl8", 3));
        ASSERT_TRUE(content_set_installation(game_dir()));
        if (other) {
            char file[32];
            snprintf(file, sizeof file, "%s.MPL", stem);
            ASSERT_TRUE(write_named(mpl_dir, file, data, size));
        }
        char lower[16];
        size_t i = 0;
        for (; stem[i] != '\0'; i++) {
            lower[i] = (char)(stem[i] >= 'A' && stem[i] <= 'Z' ? stem[i] + 32 : stem[i]);
        }
        lower[i] = '\0';
        mpl_load(lower);
        memcpy(mpl_want + first * 3, data + 2, size - 2);
        EXPECT_TRUE(mpl_ok());
        host_free(data);
    }
    EXPECT_EQ(2, full);
    EXPECT_EQ(53, high);
}

UTEST(pcx_dump, DMP_6_missing_path_reported)
{
    DUMP_NEEDED();
    uint8_t *data = NULL;
    size_t size = 123;
    EXPECT_FALSE(dump_read("pcx/NO_SUCH_FILE.idx", &data, &size));
    EXPECT_TRUE(data == NULL);
}

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
