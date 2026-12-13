// [DR-1.0.1 #71] draw.msh (TA-1.0.1.3 §4.3, AD-4, AD-6, AD-12 (d), §8; coding plan CP_71 §4):
// msh_unpack over a test-side encoder (a comb tree: node i's child0 is the i-th distinct symbol,
// its child1 node i + 1), the four drawers, the id protocol (AD-4), msh_load, decomp_buffer_init
// and _free, draw_reset, the trace counts, and the suite msh_dump against the pictures' oracle
// (tools/fmt_pictures.py, msh.py's and bda.py's indices). Expected values are literals worked from
// SJ_decomp src/common/msh_unpack.c, msh_draw.c and lib_init.c, or the fixture's own pixels and a
// test-side model of the blit, never computed by engine/draw. Records are in malloc'ed exact-size
// blocks, so a read past src_size is an ASan report. Deterministic, virtual time, host headless.
// Built a second time with MSH_EXITS as test_draw_msh_exits, whose msh_exit case ends the process
// through error_exit; CTest runs it through tests/app/expect_exit.cmake.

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

#ifdef MSH_EXITS

// The case ends the process through error_exit: CTest checks its exit code and stderr
// (tests/CMakeLists.txt). 99 means the call returned; 98 a broken fixture.
UTEST(msh_exit, EXI_1_decomp_no_memory)
{
    (void)utest_result;
    if (!host_init(true)) {
        exit(98);
    }
    draw_reset();
    mem_test_fail_alloc(1);
    decomp_buffer_init();
    exit(99);
}

UTEST_STATE();

// A real box waits for OK: the fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_draw_msh_exits: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

#else

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#ifndef FMT_PICTURES_OUT
#error "FMT_PICTURES_OUT names tools.fmt_pictures_dump's folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// ORACLE BEGIN: msh_draw.c, lib_init.c (checked by tmp/oracle/cp71/check_constants.py, V3).
#define ORACLE_UNPACK_SIZE 14000 /* lib_init.c: g_unpack_buf_size = 0x36B0 */
#define ORACLE_DECOMP_ERROR 0x98 /* decomp_buffer_init: error_exit(0x98); "Error code 152." */
#define ORACLE_BUF_NAME "Uncomp Buff"
#define ORACLE_HANDLER_NAME "DECOMP"
// ORACLE END

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

enum {
    PREFILL = 0xEE, // the buffers' and the target's fill, unlike any fixture pixel
    GUARD = 16,     // guard bytes on each side of a buffer
    SYM_END = 256,  // the end symbol
    SYM_RLE = 0x90, // the RLE90 marker
    PACKED_FLAG = 8,
    TRANSPARENT_FLAG = 1,
};

// -------------------------------------------------------------------------------- the handlers

static char log_text[256];

static void log_word(const char *word)
{
    size_t len = strlen(log_text);
    snprintf(log_text + len, sizeof log_text - len, "%s%s", len > 0 ? " " : "", word);
}

#define LOGGING_HANDLER(name)                                                                      \
    static void name(void) { log_word(#name); }

LOGGING_HANDLER(H_A)
LOGGING_HANDLER(H_B)
LOGGING_HANDLER(H_C)

// ------------------------------------------------------------------------------- start of a case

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
    log_text[0] = '\0';
    return true;
}

// ------------------------------------------------------------------------------------ F-OUT

static uint8_t out_block[GUARD + 70000 + GUARD];
#define OUT (out_block + GUARD)

static void out_clear(void) { memset(out_block, PREFILL, sizeof out_block); }

// Nothing at or past n bytes of the output (and nothing before it) was written.
static bool out_untouched_from(size_t n)
{
    for (size_t i = 0; i < GUARD; i++) {
        if (out_block[i] != PREFILL) {
            return false;
        }
    }
    for (size_t i = GUARD + n; i < sizeof out_block; i++) {
        if (out_block[i] != PREFILL) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------ F-BUF

static uint8_t unpack_block[GUARD + 64000 + GUARD];
#define BUF (unpack_block + GUARD)

static void buf_set(uint16_t room)
{
    memset(unpack_block, PREFILL, sizeof unpack_block);
    g_unpack_buf = BUF;
    g_unpack_buf_size = room;
    g_unpack_last_id = 0;
    g_unpack_buf_id = 0;
}

// The guards and everything past the first n bytes of the buffer are still the prefill.
static bool buf_untouched_from(size_t n)
{
    for (size_t i = 0; i < GUARD; i++) {
        if (unpack_block[i] != PREFILL) {
            return false;
        }
    }
    for (size_t i = GUARD + n; i < sizeof unpack_block; i++) {
        if (unpack_block[i] != PREFILL) {
            return false;
        }
    }
    return true;
}

// ----------------------------------------------------------------------------------- F-PACK

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)((uint16_t)v >> 8);
}

// A whole payload in an exact-size malloc block from its tree (pairs of children) and code bytes:
// +0 the unpacked-size word (0: not read), +4 the node count, the tree, the code.
static uint8_t *payload_raw(const int16_t *tree, int nodes, const uint8_t *code, size_t code_len,
                            uint16_t *size)
{
    size_t total = 6 + (size_t)nodes * 4 + code_len;
    uint8_t *p = malloc(total);
    if (p == NULL) {
        exit(98);
    }
    memset(p, 0, 6);
    put16(p + 4, nodes);
    for (int i = 0; i < nodes * 2; i++) {
        put16(p + 6 + i * 2, tree[i]);
    }
    if (code_len > 0) {
        memcpy(p + 6 + nodes * 4, code, code_len);
    }
    *size = (uint16_t)total;
    return p;
}

// The comb encoder: distinct symbols in order of first appearance, code of the i-th = i ones then
// a zero, LSB first, the last byte zero-padded. Calls nothing in engine/draw.
static uint8_t *encode_symbols(const int *syms, size_t n, uint16_t *size)
{
    static int table[512];
    int d = 0;
    size_t bits = 0;
    for (size_t i = 0; i < n; i++) {
        int k = 0;
        while (k < d && table[k] != syms[i]) {
            k++;
        }
        if (k == d) {
            table[d++] = syms[i];
        }
        bits += (size_t)k + 1;
    }
    size_t code_len = (bits + 7) / 8;
    uint8_t *code = calloc(code_len + 1, 1);
    int16_t *tree = malloc(sizeof(int16_t) * 2 * (size_t)(d + 1));
    if (code == NULL || tree == NULL) {
        exit(98);
    }
    for (int i = 0; i < d; i++) {
        tree[i * 2] = (int16_t)~table[i];
        tree[i * 2 + 1] = (int16_t)(i + 1 < d ? i + 1 : ~table[i]);
    }
    size_t at = 0;
    for (size_t i = 0; i < n; i++) {
        int k = 0;
        while (table[k] != syms[i]) {
            k++;
        }
        for (int b = 0; b < k; b++) {
            code[at / 8] = (uint8_t)(code[at / 8] | (1u << (at % 8)));
            at++;
        }
        at++;
    }
    uint8_t *p = payload_raw(tree, d, code, code_len, size);
    free(tree);
    free(code);
    return p;
}

// One unpack from a symbol list into the cleared F-OUT.
static uint16_t unpack_syms(const int *syms, size_t n, uint16_t dst_size)
{
    uint16_t size = 0;
    uint8_t *payload = encode_symbols(syms, n, &size);
    out_clear();
    uint16_t r = msh_unpack(payload, OUT, size, dst_size);
    free(payload);
    return r;
}

#define NSYM(a) (sizeof(a) / sizeof((a)[0]))

// ----------------------------------------------------------------------------------- the images

static uint8_t px[80000]; // the current fixture's pixels

static void make_header(uint8_t *img, int packed, int w, int h, uint8_t flags)
{
    put16(img, packed);
    put16(img + 2, 0);
    put16(img + 4, w);
    put16(img + 6, h);
    img[8] = flags;
}

// The fixture's pixels: never PREFILL; with transparent (key given), the key at 0 and at every
// i % 5 == 2 (so "the first pixel among them").
static void px_fill(int w, int h, int seed, bool transparent, uint8_t key)
{
    size_t n = (size_t)w * (size_t)h;
    for (size_t i = 0; i < n; i++) {
        px[i] = (uint8_t)(1 + (i * 3 + (size_t)seed) % 200);
        if (transparent && i % 5 == 2) {
            px[i] = key;
        }
    }
    if (transparent && n > 0) {
        px[0] = key;
    }
}

static uint8_t *img_raw_from_px(int w, int h, uint8_t flags)
{
    size_t n = (size_t)w * (size_t)h;
    uint8_t *img = malloc(9 + n);
    if (img == NULL) {
        exit(98);
    }
    make_header(img, 0, w, h, flags);
    memcpy(img + 9, px, n);
    return img;
}

// Pack px as literals (a literal 90h as 90h, 0), then the end symbol.
static uint8_t *img_packed_from_px(int w, int h, uint8_t flags)
{
    size_t n = (size_t)w * (size_t)h;
    int *syms = malloc(sizeof(int) * (n * 2 + 1));
    if (syms == NULL) {
        exit(98);
    }
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        syms[k++] = px[i];
        if (px[i] == SYM_RLE) {
            syms[k++] = 0;
        }
    }
    syms[k++] = SYM_END;
    uint16_t size = 0;
    uint8_t *payload = encode_symbols(syms, k, &size);
    free(syms);
    uint8_t *img = malloc(9 + (size_t)size);
    if (img == NULL) {
        exit(98);
    }
    make_header(img, size, w, h, flags);
    memcpy(img + 9, payload, size);
    free(payload);
    return img;
}

static uint8_t *img_raw(int w, int h, int seed, uint8_t flags, uint8_t key)
{
    px_fill(w, h, seed, (flags & TRANSPARENT_FLAG) != 0, key);
    return img_raw_from_px(w, h, flags);
}

static uint8_t *img_packed(int w, int h, int seed, uint8_t flags, uint8_t key)
{
    px_fill(w, h, seed, (flags & TRANSPARENT_FLAG) != 0, key);
    return img_packed_from_px(w, h, flags);
}

// The image's id word, little-endian.
static uint16_t img_id(const uint8_t *img) { return (uint16_t)(img[2] | (img[3] << 8)); }

// ----------------------------------------------------------------------------------- the target

static DRAWBUF *tgt;

static int tgt_stride(void) { return g_gfx_target_stride; }

static int tgt_rows(void) { return g_gfx_target_rows; }

// F-TGT: a new current buffer, its bitmap the prefill, nothing pending.
static DRAWBUF *tgt_make(int16_t w, int16_t h, int16_t mx, int16_t my, int32_t erase_size,
                         int16_t n_erase)
{
    POINT pos = {0, 0};
    POINT margin = {mx, my};
    tgt = drawbuf_create(w, h, 0, 50, erase_size, n_erase, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    memset(tgt->bits, PREFILL, (size_t)tgt_stride() * (size_t)tgt_rows());
    drawbuf_present();
    return tgt;
}

static DRAWBUF *tgt_std(void) { return tgt_make(320, 200, 0, 0, 0, 0); }

static int pending(const DRAWBUF *db)
{
    int n = 0;
    for (int i = 0; i < db->n_update; i++) {
        n += db->update[i].flag != 0;
    }
    return n;
}

static bool rect_is(RECT r, int x1, int y1, int x2, int y2)
{
    return r.x1 == x1 && r.y1 == y1 && r.x2 == x2 && r.y2 == y2;
}

static bool only_record(const DRAWBUF *db, int x1, int y1, int x2, int y2)
{
    if (pending(db) != 1) {
        return false;
    }
    for (int i = 0; i < db->n_update; i++) {
        if (db->update[i].flag != 0) {
            return rect_is(db->update[i].r, x1, y1, x2, y2);
        }
    }
    return false;
}

// The model: want[] is the bitmap the target must hold.
static uint8_t want[70000];

static size_t want_size(void) { return (size_t)tgt_stride() * (size_t)tgt_rows(); }

static void want_clear(void) { memset(want, PREFILL, want_size()); }

// gfx_blit's rule, worked by the test: bytes at y * stride + x, offsets outside the bitmap dropped,
// source stride w; key < 0: no key.
static void want_blit(const uint8_t *src, int w, int sx, int sy, int dx, int dy, int cw, int ch,
                      int key)
{
    int stride = tgt_stride();
    int rows = tgt_rows();
    for (int r = 0; r < ch; r++) {
        for (int c = 0; c < cw; c++) {
            uint8_t b = src[(sy + r) * w + sx + c];
            if (key >= 0 && b == key) {
                continue;
            }
            long off = (long)(dy + r) * stride + dx + c;
            if (off >= 0 && off < (long)stride * rows) {
                want[off] = b;
            }
        }
    }
}

// want differs from the prefill (the model changed something) and the target equals it.
static bool want_changed(void)
{
    size_t n = want_size();
    for (size_t i = 0; i < n; i++) {
        if (want[i] != PREFILL) {
            return true;
        }
    }
    return false;
}

static bool target_is_want(void)
{
    return g_gfx_target_bits != NULL && memcmp(g_gfx_target_bits, want, want_size()) == 0;
}

static bool target_untouched(void)
{
    want_clear();
    return target_is_want();
}

// A draw through one of the four drawers (index), the last with a clip of the whole target.
static const RECT clip_whole = {0, 0, 319, 199};

static void draw_with(int drawer, uint8_t *img, int16_t x, int16_t y)
{
    switch (drawer) {
    case 0:
        msh_draw(img, x, y);
        break;
    case 1:
        msh_draw_clipped(img, x, y);
        break;
    case 2:
        msh_draw_nodirty(img, x, y);
        break;
    default:
        (void)msh_draw_clip_rect_nodirty(img, x, y, &clip_whole);
        break;
    }
}

// ------------------------------------------------------------------------------- msh_unpack

UTEST(msh, UNP_1_empty_tree)
{
    uint8_t *p = malloc(6);
    ASSERT_TRUE(p != NULL);
    memset(p, 0, 6);
    out_clear();
    EXPECT_EQ(0, msh_unpack(p, OUT, 6, 100));
    EXPECT_TRUE(out_untouched_from(0));
    free(p);
}

UTEST(msh, UNP_2_literals_then_end)
{
    static const int syms[] = {0x41, 0x42, 0x43, SYM_END};
    ASSERT_EQ(3, unpack_syms(syms, NSYM(syms), 100));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_EQ(0x42, OUT[1]);
    EXPECT_EQ(0x43, OUT[2]);
    EXPECT_TRUE(out_untouched_from(3));
}

// A tree with leaves 41h, 42h, 43h and 256: codes 0, 10, 110, 1110, in order LSB first: the first
// byte 0, 1,0, 1,1,0, 1,1 = DAh, the second 1,0 then the padding.
UTEST(msh, UNP_3_bits_lsb_first_straddling_padding)
{
    static const int syms[] = {0x41, 0x42, 0x43, SYM_END};
    uint16_t size = 0;
    uint8_t *encoded = encode_symbols(syms, NSYM(syms), &size);
    ASSERT_TRUE(encoded != NULL);
    ASSERT_EQ(6 + 4 * 4 + 2, size);
    EXPECT_EQ(0xDA, encoded[6 + 4 * 4]);
    EXPECT_EQ(0x01, encoded[6 + 4 * 4 + 1]);
    free(encoded);

    static const int16_t tree[] = {~0x41, 1, ~0x42, 2, ~0x43, 3, ~SYM_END, ~SYM_END};
    static const uint8_t code[] = {0xDA, 0xFD}; // the padding bits set: still ignored
    uint8_t *p = payload_raw(tree, 4, code, sizeof code, &size);
    out_clear();
    EXPECT_EQ(3, msh_unpack(p, OUT, size, 100));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_EQ(0x42, OUT[1]);
    EXPECT_EQ(0x43, OUT[2]);
    EXPECT_TRUE(out_untouched_from(3));
    free(p);
}

// A leaf at the first step (symbol code 0), a deep walk of ten steps; and a tree whose child 0 is
// 1 and whose child 1 of node 1 is the root (0: a child >= 0 descends, here to node 0): bits
// 0,1,1 give the leaf 50h after a walk through the root again; the rest of the byte (zeros) gives
// 51h twice and then the input runs out.
UTEST(msh, UNP_4_leaf_first_and_deep_walk)
{
    static const int syms[] = {0x10, SYM_END};
    ASSERT_EQ(1, unpack_syms(syms, NSYM(syms), 100));
    EXPECT_EQ(0x10, OUT[0]);

    static const int deep[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, SYM_END};
    ASSERT_EQ(11, unpack_syms(deep, NSYM(deep), 100));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(i + 1, OUT[i]);
    }
    EXPECT_EQ(10, OUT[10]);

    static const int16_t tree[] = {1, ~0x50, ~0x51, 0};
    static const uint8_t code[] = {0x06};
    uint16_t size = 0;
    uint8_t *p = payload_raw(tree, 2, code, sizeof code, &size);
    out_clear();
    EXPECT_EQ(0x100, msh_unpack(p, OUT, size, 100));
    EXPECT_EQ(0x50, OUT[0]);
    EXPECT_EQ(0x51, OUT[1]);
    EXPECT_EQ(0x51, OUT[2]);
    EXPECT_TRUE(out_untouched_from(3));
    free(p);
}

UTEST(msh, UNP_5_run)
{
    static const struct {
        int n;
        int total;
    } cases[] = {{3, 3}, {255, 255}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        const int syms[] = {0x41, SYM_RLE, cases[k].n, SYM_END};
        EXPECT_EQ(cases[k].total, unpack_syms(syms, NSYM(syms), 1000));
        for (int i = 0; i < cases[k].total; i++) {
            EXPECT_EQ(0x41, OUT[i]);
        }
        EXPECT_TRUE(out_untouched_from((size_t)cases[k].total));
    }
}

UTEST(msh, UNP_6_run_of_one)
{
    static const int syms[] = {0x41, SYM_RLE, 1, SYM_END};
    EXPECT_EQ(1, unpack_syms(syms, NSYM(syms), 100));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_TRUE(out_untouched_from(1));
}

UTEST(msh, UNP_7_literal_marker_is_not_last)
{
    static const int syms[] = {0x41, SYM_RLE, 0, SYM_RLE, 3, SYM_END};
    EXPECT_EQ(4, unpack_syms(syms, NSYM(syms), 100));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_EQ(0x90, OUT[1]);
    EXPECT_EQ(0x41, OUT[2]);
    EXPECT_EQ(0x41, OUT[3]);
    EXPECT_TRUE(out_untouched_from(4));
}

UTEST(msh, UNP_8_marker_value_as_count)
{
    static const int syms[] = {0x41, SYM_RLE, SYM_RLE, SYM_END};
    EXPECT_EQ(144, unpack_syms(syms, NSYM(syms), 1000));
    for (int i = 0; i < 144; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(144));
}

UTEST(msh, UNP_9_end_right_after_marker)
{
    static const int syms[] = {0x41, SYM_RLE, SYM_END};
    EXPECT_EQ(1, unpack_syms(syms, NSYM(syms), 100));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_TRUE(out_untouched_from(1));
}

UTEST(msh, UNP_10_repeat_before_any_literal)
{
    static const int syms[] = {SYM_RLE, 5, SYM_END};
    EXPECT_EQ(4, unpack_syms(syms, NSYM(syms), 100));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(0, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(4));
}

UTEST(msh, UNP_11_symbol_above_256)
{
    static const int syms[] = {0x141, SYM_RLE, 3, SYM_END};
    EXPECT_EQ(3, unpack_syms(syms, NSYM(syms), 100));
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(3));

    static const int count[] = {0x42, SYM_RLE, 0x141, SYM_END};
    EXPECT_EQ(321, unpack_syms(count, NSYM(count), 1000));
    for (int i = 0; i < 321; i++) {
        EXPECT_EQ(0x42, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(321));

    // Only the whole symbol is the marker or the literal 90h's 0: 190h is a literal of its low byte
    // (and that byte is then the last literal), and as a run count it is 400 copies; 200h after the
    // marker is a run count of 200h, not 90h 0.
    static const int high_marker[] = {0x190, SYM_RLE, 3, SYM_END};
    EXPECT_EQ(3, unpack_syms(high_marker, NSYM(high_marker), 100));
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(0x90, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(3));

    static const int high_count[] = {0x42, SYM_RLE, 0x190, SYM_END};
    EXPECT_EQ(400, unpack_syms(high_count, NSYM(high_count), 1000));
    for (int i = 0; i < 400; i++) {
        EXPECT_EQ(0x42, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(400));

    static const int high_zero[] = {0x42, SYM_RLE, 0x200, SYM_END};
    EXPECT_EQ(512, unpack_syms(high_zero, NSYM(high_zero), 1000));
    for (int i = 0; i < 512; i++) {
        EXPECT_EQ(0x42, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(512));
}

// Eight one-bit codes fill the single code byte exactly; the ninth symbol is never read.
UTEST(msh, UNP_12_input_ends_at_byte_boundary)
{
    static const int syms[] = {0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41, 0x41};
    EXPECT_EQ(0x100, unpack_syms(syms, NSYM(syms), 100));
    for (int i = 0; i < 8; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(8));
}

UTEST(msh, UNP_13_node_count_unreadable)
{
    static const uint16_t sizes[] = {0, 5};
    for (size_t k = 0; k < NSYM(sizes); k++) {
        uint8_t *p = malloc(sizes[k] > 0 ? sizes[k] : 1);
        ASSERT_TRUE(p != NULL);
        memset(p, 0, sizes[k] > 0 ? sizes[k] : 1);
        out_clear();
        EXPECT_EQ(0x100, msh_unpack(p, OUT, sizes[k], 100));
        EXPECT_TRUE(out_untouched_from(0));
        free(p);
        // In a longer zeroed block the count word would read 0 and give 0, not 100h.
        p = calloc(6, 1);
        ASSERT_TRUE(p != NULL);
        out_clear();
        EXPECT_EQ(0x100, msh_unpack(p, OUT, sizes[k], 100));
        free(p);
    }
}

UTEST(msh, UNP_14_tree_past_src_size)
{
    uint8_t *p = malloc(13);
    ASSERT_TRUE(p != NULL);
    memset(p, 0, 13);
    put16(p + 4, 2);
    out_clear();
    EXPECT_EQ(0x100, msh_unpack(p, OUT, 13, 100));
    EXPECT_TRUE(out_untouched_from(0));
    free(p);
}

// Bit 0 goes to child 1 of the root, whose word reads the last two bytes: offset 10 of an 11-byte
// payload: its second byte is past src_size, so 100h with no read past the block (ASan).
UTEST(msh, UNP_15_child_past_src_size)
{
    static const int16_t tree[] = {1, ~0x41};
    static const uint8_t code[] = {0x00};
    uint16_t size = 0;
    uint8_t *p = payload_raw(tree, 1, code, sizeof code, &size);
    ASSERT_EQ(11, size);
    out_clear();
    EXPECT_EQ(0x100, msh_unpack(p, OUT, size, 100));
    EXPECT_TRUE(out_untouched_from(0));
    free(p);

    // The word wholly past: offset 12 of a 12-byte payload (bits 0, 1: node 1's child 1).
    static const uint8_t two[] = {0x02, 0x00};
    p = payload_raw(tree, 1, two, sizeof two, &size);
    ASSERT_EQ(12, size);
    out_clear();
    EXPECT_EQ(0x100, msh_unpack(p, OUT, size, 100));
    EXPECT_TRUE(out_untouched_from(0));
    free(p);
}

// One node, child0 ~41h, child1 1; code 9D FF FF FE: bit 1 goes to node 1, past the tree, read as
// the code bytes: bit 0 reads FF9Dh = ~62h; bits 1, 1 go to node 1 and read FEFFh = ~256, the end.
UTEST(msh, UNP_16_child_inside_src_size_past_tree)
{
    static const int16_t tree[] = {~0x41, 1};
    static const uint8_t code[] = {0x9D, 0xFF, 0xFF, 0xFE};
    uint16_t size = 0;
    uint8_t *p = payload_raw(tree, 1, code, sizeof code, &size);
    ASSERT_EQ(14, size);
    out_clear();
    EXPECT_EQ(1, msh_unpack(p, OUT, size, 100));
    EXPECT_EQ(0x62, OUT[0]);
    EXPECT_TRUE(out_untouched_from(1));
    free(p);
}

UTEST(msh, UNP_17_negative_node_count)
{
    uint8_t *p = malloc(32);
    ASSERT_TRUE(p != NULL);
    memset(p, 0, 32);
    put16(p + 4, 0xFFFF);
    out_clear();
    EXPECT_EQ(0x100, msh_unpack(p, OUT, 32, 100));
    EXPECT_TRUE(out_untouched_from(0));
    free(p);
}

UTEST(msh, UNP_18_output_exactly_dst_size)
{
    static const int syms[] = {0x41, 0x42, 0x43, SYM_END};
    EXPECT_EQ(3, unpack_syms(syms, NSYM(syms), 3));
    EXPECT_EQ(0x41, OUT[0]);
    EXPECT_EQ(0x42, OUT[1]);
    EXPECT_EQ(0x43, OUT[2]);
    EXPECT_TRUE(out_untouched_from(3));

    // A run that ends exactly at dst_size.
    static const int run[] = {0x41, SYM_RLE, 10, SYM_END};
    EXPECT_EQ(10, unpack_syms(run, NSYM(run), 10));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(10));
}

UTEST(msh, UNP_19_dst_size_smaller)
{
    static const int lits[] = {1, 2, 3, 4, 5, SYM_END};
    EXPECT_EQ(5, unpack_syms(lits, NSYM(lits), 3));
    EXPECT_EQ(1, OUT[0]);
    EXPECT_EQ(2, OUT[1]);
    EXPECT_EQ(3, OUT[2]);
    EXPECT_TRUE(out_untouched_from(3));

    // One byte short: the last literal dropped; the run's last copy dropped.
    EXPECT_EQ(5, unpack_syms(lits, NSYM(lits), 4));
    EXPECT_EQ(4, OUT[3]);
    EXPECT_TRUE(out_untouched_from(4));
    static const int run_one_short[] = {0x41, SYM_RLE, 10, SYM_END};
    EXPECT_EQ(10, unpack_syms(run_one_short, NSYM(run_one_short), 9));
    EXPECT_EQ(0x41, OUT[8]);
    EXPECT_TRUE(out_untouched_from(9));

    static const int run[] = {0x41, SYM_RLE, 10, SYM_END};
    EXPECT_EQ(10, unpack_syms(run, NSYM(run), 4));
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(4));
}

UTEST(msh, UNP_20_null_dst)
{
    static const int syms[] = {1, 2, 3, SYM_RLE, 3, SYM_END};
    uint16_t size = 0;
    uint8_t *p = encode_symbols(syms, NSYM(syms), &size);
    EXPECT_EQ(5, msh_unpack(p, NULL, size, 0));
    free(p);
}

// 1 + 3 x 29,999 = 89,998 bytes; the returned word wraps at 16 bits: 24,462.
UTEST(msh, UNP_21_total_past_65535)
{
    static const int syms[] = {0x41, SYM_RLE, 30000, SYM_RLE, 30000, SYM_RLE, 30000, SYM_END};
    EXPECT_EQ(24462, unpack_syms(syms, NSYM(syms), 100));
    for (int i = 0; i < 100; i++) {
        EXPECT_EQ(0x41, OUT[i]);
    }
    EXPECT_TRUE(out_untouched_from(100));
}

UTEST(msh, UNP_22_src_unchanged_second_call_same)
{
    static const int syms[] = {0x41, SYM_RLE, 4, 0x42, SYM_END};
    uint16_t size = 0;
    uint8_t *p = encode_symbols(syms, NSYM(syms), &size);
    ASSERT_TRUE(size > 0);
    uint8_t *copy = malloc(size);
    ASSERT_TRUE(copy != NULL);
    memcpy(copy, p, size);
    out_clear();
    uint16_t first = msh_unpack(p, OUT, size, 100);
    EXPECT_EQ(5, first);
    uint8_t out1[5];
    memcpy(out1, OUT, 5);
    out_clear();
    EXPECT_EQ(first, msh_unpack(p, OUT, size, 100));
    EXPECT_EQ(0, memcmp(out1, OUT, 5));
    EXPECT_EQ(0, memcmp(p, copy, size));
    free(copy);
    free(p);
}

// --------------------------------------------------------------------------------- msh_draw

UTEST(msh, DRW_1_raw_opaque)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *img = img_raw(5, 4, 3, 0, 0);
    msh_draw(img, 10, 20);
    want_clear();
    want_blit(px, 5, 0, 0, 10, 20, 5, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, DRW_2_raw_transparent_keys)
{
    static const uint8_t keys[] = {0x00, 0x0D, 0xFF};
    for (size_t k = 0; k < NSYM(keys); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        uint8_t *img = img_raw(6, 5, 7, TRANSPARENT_FLAG, keys[k]);
        EXPECT_EQ(keys[k], img[9]);
        msh_draw(img, 10, 20);
        want_clear();
        want_blit(px, 6, 0, 0, 10, 20, 6, 5, keys[k]);
        ASSERT_TRUE(want_changed());
        // The first pixel is the key: the background shows there.
        EXPECT_EQ(PREFILL, g_gfx_target_bits[20 * 320 + 10]);
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

UTEST(msh, DRW_3_packed_opaque)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(8, 5, 11, PACKED_FLAG, 0);
    msh_draw(img, 10, 20);
    EXPECT_EQ(0, memcmp(BUF, px, 40));
    EXPECT_TRUE(buf_untouched_from(40));
    want_clear();
    want_blit(px, 8, 0, 0, 10, 20, 8, 5, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, img_id(img));
    free(img);

    // The header's packed size is msh_unpack's bound, exactly. Codes 41h = 0, 42h = 10, end = 11:
    // eight 41h fill the first code byte; the last byte holds the ninth pixel and the end, so a
    // size one too small loses that pixel. Without the last byte the stream ends at the packed
    // size (100h: eight pixels), so a size one too large reads past the record.
    static const int16_t tree[] = {~0x41, 1, ~0x42, ~SYM_END};
    static const uint8_t codes[] = {0x00, 0x0D};
    for (size_t code_len = 2; code_len >= 1; code_len--) {
        size_t pixels = code_len == 2 ? 9 : 8;
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(1000);
        uint16_t size = 0;
        uint8_t *payload = payload_raw(tree, 2, codes, code_len, &size);
        uint8_t *exact = malloc(9 + (size_t)size); // exact-size: a read past it is an ASan report
        ASSERT_TRUE(exact != NULL);
        make_header(exact, size, 9, 1, PACKED_FLAG);
        memcpy(exact + 9, payload, size);
        free(payload);
        msh_draw(exact, 10, 20);
        for (size_t i = 0; i < 8; i++) {
            EXPECT_EQ(0x41, BUF[i]);
            EXPECT_EQ(0x41, g_gfx_target_bits[20 * 320 + 10 + i]);
        }
        if (pixels == 9) {
            EXPECT_EQ(0x42, BUF[8]);
            EXPECT_EQ(0x42, g_gfx_target_bits[20 * 320 + 10 + 8]);
        }
        EXPECT_TRUE(buf_untouched_from(pixels));
        free(exact);
    }
}

UTEST(msh, DRW_4_packed_transparent)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(8, 5, 12, PACKED_FLAG | TRANSPARENT_FLAG, 0x33);
    msh_draw(img, 10, 20);
    want_clear();
    want_blit(px, 8, 0, 0, 10, 20, 8, 5, 0x33);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(PREFILL, g_gfx_target_bits[20 * 320 + 10]);
    free(img);
}

UTEST(msh, DRW_5_other_flag_bits_ignored)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *raw = img_raw(5, 4, 13, 0x02, 0);
    msh_draw(raw, 10, 20);
    want_clear();
    want_blit(px, 5, 0, 0, 10, 20, 5, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(raw);

    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *packed = img_packed(5, 4, 14, 0x0A, 0);
    msh_draw(packed, 10, 20);
    want_clear();
    want_blit(px, 5, 0, 0, 10, 20, 5, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, img_id(packed));
    free(packed);
}

// The blit goes to bitmap (x, y), the mark moves by the margins: the original's mismatch.
UTEST(msh, DRW_6_margin_buffer)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 4, 2, 0, 0);
    uint8_t *img = img_raw(5, 4, 15, 0, 0);
    msh_draw(img, 10, 20);
    EXPECT_TRUE(only_record(db, 14, 22, 18, 25));
    want_clear();
    want_blit(px, 5, 0, 0, 10, 20, 5, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, DRW_7_no_erase_buffer)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    uint8_t *img = img_raw(5, 4, 16, 0, 0);
    msh_draw(img, 10, 20);
    EXPECT_TRUE(only_record(db, 10, 20, 14, 23));
    EXPECT_EQ(0, db->n_erase);
    free(img);
}

UTEST(msh, DRW_8_erase_buffer_saving_off)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 0, 0, 1024, 10);
    g_drawbuf_erase_enabled = 0;
    uint8_t *img = img_raw(5, 4, 17, 0, 0);
    msh_draw(img, 10, 20);
    EXPECT_TRUE(only_record(db, 10, 20, 14, 23));
    EXPECT_EQ(0, db->n_erase);
    EXPECT_TRUE(db->erase_top == db->erase_buf);
    free(img);
}

UTEST(msh, DRW_9_erase_on)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 0, 0, 1024, 10);
    // A background that is not the prefill, so the save is seen to read it before the blit.
    for (int i = 0; i < 64000; i++) {
        db->bits[i] = (uint8_t)(7 + i % 111);
    }
    uint8_t background[64000];
    memcpy(background, db->bits, sizeof background);
    uint8_t *img = img_raw(20, 10, 18, 0, 0);
    msh_draw(img, 30, 40);
    ASSERT_EQ(1, db->n_erase);
    EXPECT_TRUE(rect_is(db->erase[0].r, 30, 40, 49, 49));
    EXPECT_TRUE(db->erase_top == db->erase_buf + 200);
    for (int r = 0; r < 10; r++) {
        for (int c = 0; c < 20; c++) {
            ASSERT_EQ(background[(40 + r) * 320 + 30 + c], db->erase[0].pixels[r * 20 + c]);
        }
    }
    ASSERT_NE(0, memcmp(db->bits, background, sizeof background));
    drawbuf_erase_restore();
    EXPECT_EQ(0, memcmp(db->bits, background, sizeof background));
    EXPECT_EQ(0, db->n_erase);
    free(img);

    // A save AD-6 refuses (1,200 bytes into a 1,024-byte stack): drawn and marked, no record.
    drawbuf_present();
    ASSERT_EQ(0, pending(db));
    uint8_t *big = img_raw(40, 30, 19, 0, 0);
    msh_draw(big, 50, 60);
    EXPECT_EQ(0, db->n_erase);
    EXPECT_TRUE(db->erase_top == db->erase_buf);
    EXPECT_TRUE(only_record(db, 50, 60, 89, 89));
    EXPECT_EQ(px[0], db->bits[60 * 320 + 50]);
    EXPECT_EQ(px[1199], db->bits[89 * 320 + 89]);
    free(big);
}

UTEST(msh, DRW_10_past_right_edge)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    uint8_t *img = img_raw(5, 2, 20, 0, 0);
    msh_draw(img, 318, 50);
    EXPECT_TRUE(only_record(db, 318, 50, 319, 51));
    want_clear();
    want_blit(px, 5, 0, 0, 318, 50, 5, 2, -1);
    ASSERT_TRUE(want_changed());
    ASSERT_EQ(px[2], want[51 * 320 + 0]); // the third pixel, on the next row
    EXPECT_TRUE(target_is_want());
    free(img);
}

// A target on a guarded static block: the rows below it are dropped (AD-12 (a)).
UTEST(msh, DRW_11_below_target)
{
    ASSERT_TRUE(start());
    tgt_std();
    static uint8_t block[GUARD + 64000 + GUARD];
    memset(block, PREFILL, sizeof block);
    g_gfx_target_bits = block + GUARD;
    uint8_t *img = img_raw(3, 5, 21, 0, 0);
    msh_draw(img, 0, 198);
    want_clear();
    want_blit(px, 3, 0, 0, 0, 198, 3, 5, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    for (int i = 0; i < GUARD; i++) {
        EXPECT_EQ(PREFILL, block[i]);
        EXPECT_EQ(PREFILL, block[sizeof block - 1 - (size_t)i]);
    }
    free(img);
}

// x2 = 32767 + 3 wraps to -32766: the rectangle is inverted and off screen, no mark.
UTEST(msh, DRW_12_x_wraps)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    uint8_t *img = img_raw(4, 1, 22, 0, 0);
    msh_draw(img, 32767, 0);
    EXPECT_EQ(0, pending(db));
    want_clear();
    for (int i = 0; i < 4; i++) {
        want[32767 + i] = px[i];
    }
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, DRW_13_no_current_buffer)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    memset(g_screen, 0x3C, sizeof g_screen);
    drawbuf_free(db);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    ASSERT_TRUE(g_gfx_target_bits == NULL);
    buf_set(1000);
    uint8_t *raw = img_raw(5, 4, 23, 0, 0);
    uint8_t *packed = img_packed(5, 4, 24, PACKED_FLAG, 0);
    msh_draw(raw, 10, 20);
    msh_draw(packed, 10, 20);
    EXPECT_TRUE(g_gfx_target_bits == NULL);
    for (size_t i = 0; i < sizeof g_screen; i++) {
        ASSERT_EQ(0x3C, g_screen[i]);
    }
    free(raw);
    free(packed);
}

// ------------------------------------------------------------------------------- msh_draw_clipped

UTEST(msh, CLP_1_inside)
{
    // Well inside, and flush with the top-left and the bottom-right corner (nothing cut).
    static const struct {
        int16_t x, y;
    } cases[] = {{10, 20}, {0, 0}, {315, 196}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        int16_t x = cases[k].x;
        int16_t y = cases[k].y;
        ASSERT_TRUE(start());
        DRAWBUF *db = tgt_std();
        uint8_t *img = img_raw(5, 4, 30, 0, 0);
        msh_draw_clipped(img, x, y);
        EXPECT_TRUE(only_record(db, x, y, x + 4, y + 3));
        want_clear();
        want_blit(px, 5, 0, 0, x, y, 5, 4, -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

typedef struct ClipCase {
    int16_t x, y;
    int sx, sy, cw, ch, dx, dy;
} ClipCase;

UTEST(msh, CLP_2_cut_each_side)
{
    // A 30 x 20 image: cut left, right, top, bottom.
    static const ClipCase cases[] = {
        {-5, 10, 5, 0, 25, 20, 0, 10},
        {300, 10, 0, 0, 20, 20, 300, 10},
        {40, -4, 0, 4, 30, 16, 40, 0},
        {40, 190, 0, 0, 30, 10, 40, 190},
        // Cut by exactly one pixel: left, right, top.
        {-1, 10, 1, 0, 29, 20, 0, 10},
        {291, 10, 0, 0, 29, 20, 291, 10},
        {40, -1, 0, 1, 30, 19, 40, 0},
    };
    for (size_t k = 0; k < NSYM(cases); k++) {
        const ClipCase *c = &cases[k];
        ASSERT_TRUE(start());
        DRAWBUF *db = tgt_std();
        uint8_t *img = img_raw(30, 20, 31, 0, 0);
        msh_draw_clipped(img, c->x, c->y);
        EXPECT_TRUE(only_record(db, c->dx, c->dy, c->dx + c->cw - 1, c->dy + c->ch - 1));
        want_clear();
        want_blit(px, 30, c->sx, c->sy, c->dx, c->dy, c->cw, c->ch, -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);
    }

    // Cut by exactly one row at the bottom (y2 = 200): on a margin target row 200 is in the bitmap,
    // so a row too many shows (on a plain one AD-12 (a) drops it). The mark moves by the margins.
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 4, 2, 0, 0);
    uint8_t *img = img_raw(30, 20, 31, 0, 0);
    msh_draw_clipped(img, 40, 181);
    EXPECT_TRUE(only_record(db, 44, 183, 73, 201));
    want_clear();
    want_blit(px, 30, 0, 0, 40, 181, 30, 19, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

// A 50 x 40 image at (-3, -2) on a 40 x 30 target: sx 3, sy 2, 40 x 30 drawn at (0, 0).
UTEST(msh, CLP_3_cut_all_four)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(40, 30, 0, 0, 0, 0);
    uint8_t *img = img_raw(50, 40, 32, 0, 0);
    msh_draw_clipped(img, -3, -2);
    EXPECT_TRUE(only_record(db, 0, 0, 39, 29));
    want_clear();
    want_blit(px, 50, 3, 2, 0, 0, 40, 30, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, CLP_4_outside_and_one_pixel_inside)
{
    // A packed 30 x 20 image. Outside: right of, left of, below, above the target.
    static const struct {
        int16_t x, y;
    } outside[] = {{320, 10}, {-30, 10}, {10, 200}, {10, -20}};
    for (size_t k = 0; k < NSYM(outside); k++) {
        ASSERT_TRUE(start());
        DRAWBUF *db = tgt_std();
        buf_set(1000);
        uint8_t *img = img_packed(30, 20, 33, PACKED_FLAG, 0);
        msh_draw_clipped(img, outside[k].x, outside[k].y);
        EXPECT_EQ(0, pending(db));
        EXPECT_TRUE(target_untouched());
        EXPECT_EQ(0, img_id(img));
        EXPECT_EQ(0, g_unpack_last_id);
        EXPECT_EQ(0, g_unpack_buf_id);
        EXPECT_TRUE(buf_untouched_from(0));
        free(img);
    }

    // Inside by one column or row: x = max_x, x2 = 0, y = max_y, y2 = 0.
    static const ClipCase inside[] = {
        {319, 10, 0, 0, 1, 20, 319, 10},
        {-29, 10, 29, 0, 1, 20, 0, 10},
        {10, 199, 0, 0, 30, 1, 10, 199},
        {10, -19, 0, 19, 30, 1, 10, 0},
    };
    for (size_t k = 0; k < NSYM(inside); k++) {
        const ClipCase *c = &inside[k];
        ASSERT_TRUE(start());
        DRAWBUF *db = tgt_std();
        buf_set(1000);
        uint8_t *img = img_packed(30, 20, 33, PACKED_FLAG, 0);
        msh_draw_clipped(img, c->x, c->y);
        EXPECT_TRUE(only_record(db, c->dx, c->dy, c->dx + c->cw - 1, c->dy + c->ch - 1));
        EXPECT_EQ(1, img_id(img));
        want_clear();
        want_blit(px, 30, c->sx, c->sy, c->dx, c->dy, c->cw, c->ch, -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

// The key is the image's first pixel, not the first visible one: px[0] = 33h, and the pixel at
// the first visible place (8, 3 of the 12 x 10 image, index 44) is a different value.
UTEST(msh, CLP_5_packed_transparent_key)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(12, 10, 34, PACKED_FLAG | TRANSPARENT_FLAG, 0x33);
    int sx = 8;
    int sy = 3;
    ASSERT_NE(0x33, px[sy * 12 + sx]);
    msh_draw_clipped(img, -8, -3);
    want_clear();
    want_blit(px, 12, sx, sy, 0, 0, 4, 7, 0x33);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(px[sy * 12 + sx], g_gfx_target_bits[0]);
    free(img);
}

UTEST(msh, CLP_6_raw_transparent_key)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *img = img_raw(12, 10, 35, TRANSPARENT_FLAG, 0x44);
    int sx = 8;
    int sy = 3;
    EXPECT_NE(0x44, px[sy * 12 + sx]);
    msh_draw_clipped(img, -8, -3);
    want_clear();
    want_blit(px, 12, sx, sy, 0, 0, 4, 7, 0x44);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

// max_x is 319 though the bitmap's stride is 328: the cut is at 319, the pixels stay in bitmap
// coordinates (no margins).
UTEST(msh, CLP_7_margin_buffer)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 4, 2, 0, 0);
    uint8_t *img = img_raw(5, 4, 36, 0, 0);
    msh_draw_clipped(img, 318, 10);
    EXPECT_TRUE(only_record(db, 322, 12, 323, 15));
    want_clear();
    want_blit(px, 5, 0, 0, 318, 10, 2, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, CLP_8_erase_saves_clipped_rectangle)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 0, 0, 1024, 10);
    uint8_t *img = img_raw(10, 5, 37, 0, 0);
    msh_draw_clipped(img, -3, 10);
    ASSERT_EQ(1, db->n_erase);
    EXPECT_TRUE(rect_is(db->erase[0].r, 0, 10, 6, 14));
    EXPECT_TRUE(db->erase_top == db->erase_buf + 35);
    // Saved before the blit: the prefill, not the image.
    for (int i = 0; i < 35; i++) {
        EXPECT_EQ(PREFILL, db->erase[0].pixels[i]);
    }
    free(img);
}

UTEST(msh, CLP_9_no_current_buffer)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    drawbuf_free(db);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    uint8_t *img = img_raw(5, 4, 38, 0, 0);
    msh_draw_clipped(img, 0, 0);
    EXPECT_TRUE(g_gfx_target_bits == NULL);
    free(img);
}

// ------------------------------------------------------------------------------ msh_draw_nodirty

UTEST(msh, NOD_1_four_kinds)
{
    static const struct {
        bool packed, transparent;
    } kinds[] = {{false, false}, {false, true}, {true, false}, {true, true}};
    for (size_t k = 0; k < NSYM(kinds); k++) {
        ASSERT_TRUE(start());
        DRAWBUF *db = tgt_std();
        buf_set(1000);
        uint8_t flags = (uint8_t)((kinds[k].packed ? PACKED_FLAG : 0) |
                                  (kinds[k].transparent ? TRANSPARENT_FLAG : 0));
        uint8_t *img =
            kinds[k].packed ? img_packed(6, 4, 39, flags, 0x22) : img_raw(6, 4, 39, flags, 0x22);
        msh_draw_nodirty(img, 10, 20);
        EXPECT_EQ(0, pending(db));
        want_clear();
        want_blit(px, 6, 0, 0, 10, 20, 6, 4, kinds[k].transparent ? 0x22 : -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(kinds[k].packed ? 1 : 0, img_id(img));
        free(img);
    }
}

UTEST(msh, NOD_2_erase_buffer_present)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 0, 0, 1024, 10);
    uint8_t *img = img_raw(6, 4, 40, 0, 0);
    msh_draw_nodirty(img, 10, 20);
    EXPECT_EQ(0, db->n_erase);
    EXPECT_EQ(0, pending(db));
    free(img);
}

// -------------------------------------------------------------------- msh_draw_clip_rect_nodirty

UTEST(msh, RCT_1_whole_inside)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_std();
    uint8_t *img = img_raw(5, 4, 41, 0, 0);
    RECT clip = {10, 20, 14, 23};
    EXPECT_EQ(2, msh_draw_clip_rect_nodirty(img, 10, 20, &clip));
    EXPECT_EQ(0, pending(db));
    want_clear();
    want_blit(px, 5, 0, 0, 10, 20, 5, 4, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, RCT_2_cut_each_side)
{
    static const struct {
        RECT clip;
        ClipCase c;
    } cases[] = {
        {{20, 0, 319, 199}, {10, 20, 10, 0, 20, 20, 20, 20}},
        {{0, 0, 29, 199}, {10, 20, 0, 0, 20, 20, 10, 20}},
        {{0, 30, 319, 199}, {10, 20, 0, 10, 30, 10, 10, 30}},
        {{0, 0, 319, 29}, {10, 20, 0, 0, 30, 10, 10, 20}},
        // Cut by exactly one pixel: left, right, top, bottom.
        {{11, 0, 319, 199}, {10, 20, 1, 0, 29, 20, 11, 20}},
        {{0, 0, 38, 199}, {10, 20, 0, 0, 29, 20, 10, 20}},
        {{0, 21, 319, 199}, {10, 20, 0, 1, 30, 19, 10, 21}},
        {{0, 0, 319, 38}, {10, 20, 0, 0, 30, 19, 10, 20}},
    };
    for (size_t k = 0; k < NSYM(cases); k++) {
        const ClipCase *c = &cases[k].c;
        ASSERT_TRUE(start());
        tgt_std();
        uint8_t *img = img_raw(30, 20, 42, 0, 0);
        EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, c->x, c->y, &cases[k].clip));
        want_clear();
        want_blit(px, 30, c->sx, c->sy, c->dx, c->dy, c->cw, c->ch, -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

UTEST(msh, RCT_3_cut_all_four)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *img = img_raw(30, 20, 43, 0, 0);
    RECT clip = {15, 25, 29, 34};
    EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, 10, 20, &clip));
    want_clear();
    want_blit(px, 30, 5, 5, 15, 25, 15, 10, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, RCT_4_outside_and_one_pixel_inside)
{
    // A packed 30 x 20 image at (10, 20); a clip wholly right of, left of, below, above it.
    static const RECT outside[] = {
        {40, 0, 319, 199},
        {0, 0, 9, 199},
        {0, 40, 319, 199},
        {0, 0, 319, 19},
    };
    for (size_t k = 0; k < NSYM(outside); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(1000);
        uint8_t *img = img_packed(30, 20, 44, PACKED_FLAG, 0);
        EXPECT_EQ(0, msh_draw_clip_rect_nodirty(img, 10, 20, &outside[k]));
        EXPECT_TRUE(target_untouched());
        EXPECT_EQ(0, img_id(img));
        EXPECT_EQ(0, g_unpack_last_id);
        EXPECT_EQ(0, g_unpack_buf_id);
        EXPECT_TRUE(buf_untouched_from(0));
        free(img);
    }

    // Inside by one column or row at each side: returns 1.
    static const struct {
        RECT clip;
        ClipCase c;
    } inside[] = {
        {{39, 0, 319, 199}, {10, 20, 29, 0, 1, 20, 39, 20}},
        {{0, 0, 10, 199}, {10, 20, 0, 0, 1, 20, 10, 20}},
        {{0, 39, 319, 199}, {10, 20, 0, 19, 30, 1, 10, 39}},
        {{0, 0, 319, 20}, {10, 20, 0, 0, 30, 1, 10, 20}},
    };
    for (size_t k = 0; k < NSYM(inside); k++) {
        const ClipCase *c = &inside[k].c;
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(1000);
        uint8_t *img = img_packed(30, 20, 44, PACKED_FLAG, 0);
        EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, c->x, c->y, &inside[k].clip));
        want_clear();
        want_blit(px, 30, c->sx, c->sy, c->dx, c->dy, c->cw, c->ch, -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

UTEST(msh, RCT_5_four_kinds_key_rules)
{
    static const struct {
        bool packed, transparent;
    } kinds[] = {{false, false}, {false, true}, {true, false}, {true, true}};
    for (size_t k = 0; k < NSYM(kinds); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(1000);
        uint8_t flags = (uint8_t)((kinds[k].packed ? PACKED_FLAG : 0) |
                                  (kinds[k].transparent ? TRANSPARENT_FLAG : 0));
        uint8_t *img = kinds[k].packed ? img_packed(12, 10, 45, flags, 0x55)
                                       : img_raw(12, 10, 45, flags, 0x55);
        RECT clip = {14, 23, 319, 199}; // at (10, 20): sx 4, sy 3
        EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, 10, 20, &clip));
        if (kinds[k].transparent) {
            ASSERT_NE(0x55, px[3 * 12 + 4]);
        }
        want_clear();
        want_blit(px, 12, 4, 3, 14, 23, 8, 7, kinds[k].transparent ? 0x55 : -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        EXPECT_EQ(kinds[k].packed ? 1 : 0, img_id(img));
        free(img);
    }
}

// The clip is not checked against the target; the bitmap's bound drops what falls outside it.
UTEST(msh, RCT_6_clip_beyond_target)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *img = img_raw(10, 10, 46, 0, 0);
    RECT clip = {0, 0, 399, 299};
    EXPECT_EQ(2, msh_draw_clip_rect_nodirty(img, 318, 198, &clip));
    want_clear();
    want_blit(px, 10, 0, 0, 318, 198, 10, 10, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, RCT_7_erase_buffer_present)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = tgt_make(320, 200, 0, 0, 1024, 10);
    uint8_t *img = img_raw(6, 4, 47, 0, 0);
    RECT clip = {0, 0, 319, 199};
    EXPECT_EQ(2, msh_draw_clip_rect_nodirty(img, 10, 20, &clip));
    EXPECT_EQ(0, db->n_erase);
    EXPECT_EQ(0, pending(db));
    free(img);
}

UTEST(msh, RCT_8_inverted_clip)
{
    // The 20 x 5 image at (5, 30): the width below 0, exactly 0; the height below 0, exactly 0.
    static const RECT clips[] = {
        {20, 0, 10, 199},
        {14, 0, 13, 199},
        {0, 33, 319, 31},
        {0, 33, 319, 32},
    };
    for (size_t k = 0; k < NSYM(clips); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        uint8_t *img = img_raw(20, 5, 48, 0, 0);
        EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, 5, 30, &clips[k]));
        EXPECT_TRUE(target_untouched());
        free(img);
    }
}

// clip.x1 - x = -32768 - 32767 = -65535, 1 in 16 bits: the width is cut to 0 and the result is 1;
// 32-bit arithmetic would give 2.
UTEST(msh, RCT_9_sixteen_bit_difference)
{
    ASSERT_TRUE(start());
    tgt_std();
    uint8_t *img = img_raw(1, 1, 49, 0, 0);
    RECT clip = {-32768, 0, 32767, 199};
    EXPECT_EQ(1, msh_draw_clip_rect_nodirty(img, 32767, 0, &clip));
    EXPECT_TRUE(target_untouched());
    free(img);
}

// ------------------------------------------------------------------------- AD-12 (d) in the
// drawers

// A packed 14 x 20 image; the rows the buffer of room bytes holds are drawn.
UTEST(msh, BND_1_room_140)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(140);
    uint8_t *img = img_packed(14, 20, 50, PACKED_FLAG, 0);
    msh_draw(img, 10, 20);
    EXPECT_EQ(0, memcmp(BUF, px, 140));
    EXPECT_TRUE(buf_untouched_from(140));
    want_clear();
    want_blit(px, 14, 0, 0, 10, 20, 14, 10, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, BND_2_room_145_whole_rows_only)
{
    // Whole rows only, at each exact edge: a room of exactly w x h holds every row, one byte less
    // loses the last row, exactly one row's width holds one row, one byte less none; width 1.
    static const struct {
        int w, h;
        uint16_t room;
        int rows;
    } cases[] = {
        {14, 20, 145, 10}, {14, 20, 280, 20}, {14, 20, 279, 19}, {14, 3, 14, 1},
        {14, 3, 13, 0},    {1, 8, 5, 5},      {1, 8, 8, 8},
    };
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(cases[k].room);
        uint8_t *img = img_packed(cases[k].w, cases[k].h, 51, PACKED_FLAG, 0);
        msh_draw(img, 10, 20);
        want_clear();
        want_blit(px, cases[k].w, 0, 0, 10, 20, cases[k].w, cases[k].rows, -1);
        if (cases[k].rows > 0) {
            ASSERT_TRUE(want_changed());
        }
        EXPECT_TRUE(target_is_want());
        free(img);
    }
}

UTEST(msh, BND_3_clipped_sy_3)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(140);
    uint8_t *img = img_packed(14, 20, 52, PACKED_FLAG, 0);
    memset(BUF + 140, 0xAB, 64000 - 140); // past the room: a row drawn from there is visible
    msh_draw_clipped(img, 10, -3);
    want_clear();
    want_blit(px, 14, 0, 3, 10, 0, 14, 7, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, BND_4_clip_rect_whole_returns_2)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(140);
    uint8_t *img = img_packed(14, 20, 53, PACKED_FLAG, 0);
    EXPECT_EQ(2, msh_draw_clip_rect_nodirty(img, 10, 20, &clip_whole));
    want_clear();
    want_blit(px, 14, 0, 0, 10, 20, 14, 10, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    free(img);
}

UTEST(msh, BND_5_no_buffer_each_drawer)
{
    static const uint8_t kinds[] = {PACKED_FLAG, PACKED_FLAG | TRANSPARENT_FLAG};
    for (int drawer = 0; drawer < 4; drawer++) {
        for (size_t k = 0; k < NSYM(kinds); k++) {
            for (int freed = 0; freed < 2; freed++) {
                ASSERT_TRUE(start());
                tgt_std();
                uint8_t *img = img_packed(14, 20, 54, kinds[k], 0x22);
                buf_set(14000);
                if (freed) {
                    g_unpack_buf_size = 0; // freed: a stale pointer, size 0
                } else {
                    g_unpack_buf = NULL; // NULL pointer, size 14,000
                }
                draw_with(drawer, img, 10, 20);
                EXPECT_TRUE(target_untouched());
                EXPECT_EQ(1, img_id(img));
                EXPECT_EQ(1, g_unpack_buf_id);
                EXPECT_EQ(1, g_unpack_last_id);
                EXPECT_TRUE(buf_untouched_from(0));
                free(img);
            }
        }
    }
}

UTEST(msh, BND_6_width_0)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(14, 20, 55, PACKED_FLAG, 0);
    put16(img + 4, 0); // the header's width 0, height 20
    msh_draw_nodirty(img, 10, 20);
    EXPECT_TRUE(target_untouched());
    free(img);
}

UTEST(msh, BND_7_sy_past_rows_held)
{
    // The room holds rows 0-9: sy 12 is past them, sy 10 exactly past them (nothing left), sy 9
    // leaves one row.
    static const struct {
        int16_t y;
        int rows;
    } cases[] = {{-12, 0}, {-10, 0}, {-9, 1}};
    for (size_t k = 0; k < NSYM(cases); k++) {
        ASSERT_TRUE(start());
        tgt_std();
        buf_set(140);
        uint8_t *img = img_packed(14, 20, 56, PACKED_FLAG, 0);
        memset(BUF + 140, 0xAB, 64000 - 140); // past the room: a row drawn from there is visible
        msh_draw_clipped(img, 10, cases[k].y);
        if (cases[k].rows == 0) {
            EXPECT_TRUE(target_untouched());
        } else {
            want_clear();
            want_blit(px, 14, 0, -cases[k].y, 10, 0, 14, cases[k].rows, -1);
            ASSERT_TRUE(want_changed());
            EXPECT_TRUE(target_is_want());
        }
        free(img);
    }
}

UTEST(msh, BND_8_raw_larger_than_room)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(140);
    uint8_t *img = img_raw(14, 20, 57, 0, 0);
    msh_draw(img, 10, 20);
    want_clear();
    want_blit(px, 14, 0, 0, 10, 20, 14, 20, -1);
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_TRUE(buf_untouched_from(0));
    free(img);
}

// ------------------------------------------------------------------------------ the ids (AD-4)

UTEST(msh, IDS_1_first_draw)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(6, 4, 60, PACKED_FLAG, 0);
    msh_draw(img, 10, 20);
    EXPECT_EQ(1, g_unpack_last_id);
    EXPECT_EQ(1, g_unpack_buf_id);
    EXPECT_EQ(1, img[2]);
    EXPECT_EQ(0, img[3]);
    EXPECT_EQ(0, memcmp(BUF, px, 24));
    free(img);
}

UTEST(msh, IDS_2_same_image_no_unpack)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(6, 4, 61, PACKED_FLAG, 0);
    msh_draw(img, 10, 20);
    memset(BUF, 0x7C, 24); // altered by the test: no unpack restores it
    msh_draw(img, 10, 20);
    EXPECT_EQ(1, g_unpack_last_id);
    EXPECT_EQ(1, g_unpack_buf_id);
    EXPECT_EQ(1, img_id(img));
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 6; c++) {
            EXPECT_EQ(0x7C, g_gfx_target_bits[(20 + r) * 320 + 10 + c]);
        }
    }
    free(img);
}

UTEST(msh, IDS_3_a_b_a_each_unpacks)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *a = img_packed(6, 4, 62, PACKED_FLAG, 0);
    uint8_t pa[24];
    memcpy(pa, px, 24);
    uint8_t *b = img_packed(6, 4, 63, PACKED_FLAG, 0);
    uint8_t pb[24];
    memcpy(pb, px, 24);
    ASSERT_NE(0, memcmp(pa, pb, 24));
    msh_draw(a, 0, 0);
    EXPECT_EQ(0, memcmp(BUF, pa, 24));
    msh_draw(b, 0, 0);
    EXPECT_EQ(0, memcmp(BUF, pb, 24));
    msh_draw(a, 0, 0);
    EXPECT_EQ(0, memcmp(BUF, pa, 24));
    EXPECT_EQ(1, img_id(a));
    EXPECT_EQ(2, img_id(b));
    EXPECT_EQ(2, g_unpack_last_id);
    EXPECT_EQ(1, g_unpack_buf_id);
    free(a);
    free(b);
}

UTEST(msh, IDS_4_image_already_has_id)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(6, 4, 64, PACKED_FLAG, 0);
    put16(img + 2, 7);
    msh_draw(img, 0, 0);
    EXPECT_EQ(7, img_id(img));
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(7, g_unpack_buf_id);
    EXPECT_EQ(0, memcmp(BUF, px, 24));
    free(img);
}

// B's id equals the buffer's: no unpack, the buffer (A's pixels) drawn with B's size.
UTEST(msh, IDS_5_stale_id)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *a = img_packed(6, 4, 65, PACKED_FLAG, 0);
    uint8_t pa[24];
    memcpy(pa, px, 24);
    msh_draw(a, 0, 0);
    ASSERT_EQ(1, g_unpack_buf_id);
    uint8_t *b = img_packed(3, 8, 66, PACKED_FLAG, 0);
    put16(b + 2, 1);
    want_clear();
    msh_draw_nodirty(b, 30, 30);
    EXPECT_EQ(0, memcmp(BUF, pa, 24));
    want_blit(pa, 6, 0, 0, 0, 0, 6, 4, -1);   // A's draw
    want_blit(pa, 3, 0, 0, 30, 30, 3, 8, -1); // B's size over A's bytes
    ASSERT_TRUE(want_changed());
    EXPECT_TRUE(target_is_want());
    EXPECT_EQ(1, img_id(b));
    free(a);
    free(b);
}

UTEST(msh, IDS_6_id_wraps_to_zero)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    g_unpack_last_id = 0xFFFF;
    g_unpack_buf_id = 9;
    uint8_t *img = img_packed(6, 4, 67, PACKED_FLAG, 0);
    msh_draw(img, 0, 0);
    EXPECT_EQ(0, img_id(img));
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_EQ(0, memcmp(BUF, px, 24));
    // Its id is still 0, so the next draw numbers it again, from 0.
    msh_draw(img, 0, 0);
    EXPECT_EQ(1, img_id(img));
    EXPECT_EQ(1, g_unpack_last_id);
    EXPECT_EQ(1, g_unpack_buf_id);
    free(img);
}

UTEST(msh, IDS_7_id_little_endian)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    g_unpack_last_id = 0x0101;
    uint8_t *img = img_packed(6, 4, 68, PACKED_FLAG, 0);
    msh_draw(img, 0, 0);
    EXPECT_EQ(0x02, img[2]);
    EXPECT_EQ(0x01, img[3]);
    free(img);
}

UTEST(msh, IDS_8_raw_untouched)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_raw(6, 4, 69, 0, 0);
    msh_draw(img, 0, 0);
    EXPECT_EQ(0, img[2]);
    EXPECT_EQ(0, img[3]);
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(buf_untouched_from(0));
    free(img);
}

// SF3's screens: g_unpack_buf on their own block, size 22,000, both ids 0, restored afterwards.
UTEST(msh, IDS_9_sf3_swap)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(6, 4, 70, PACKED_FLAG, 0);
    msh_draw(img, 0, 0);
    ASSERT_EQ(1, img_id(img));
    static uint8_t other[22000];
    memset(other, PREFILL, sizeof other);
    uint8_t *saved_buf = g_unpack_buf;
    uint16_t saved_last = g_unpack_last_id;
    uint16_t saved_id = g_unpack_buf_id;
    g_unpack_buf = other;
    g_unpack_buf_size = 22000;
    g_unpack_last_id = 0;
    g_unpack_buf_id = 0;

    msh_draw(img, 0, 0);
    EXPECT_EQ(1, img_id(img));
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(1, g_unpack_buf_id);
    EXPECT_EQ(0, memcmp(other, px, 24));

    g_unpack_buf = saved_buf;
    g_unpack_buf_size = 1000;
    g_unpack_last_id = saved_last;
    g_unpack_buf_id = saved_id;
    free(img);
}

// SJ frees and reallocates the buffer without resetting the ids: the new block is zeroed, the same
// id does not unpack, the picture comes out as zeros (AD-4's blank).
UTEST(msh, IDS_10_sj_realloc)
{
    ASSERT_TRUE(start());
    tgt_std();
    buf_set(1000);
    uint8_t *img = img_packed(6, 4, 71, PACKED_FLAG, 0);
    msh_draw(img, 10, 20);
    ASSERT_EQ(1, g_unpack_buf_id);
    static uint8_t zeroed[1000];
    memset(zeroed, 0, sizeof zeroed);
    g_unpack_buf = zeroed;
    msh_draw(img, 40, 40);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 6; c++) {
            EXPECT_EQ(0, g_gfx_target_bits[(40 + r) * 320 + 40 + c]);
        }
    }
    EXPECT_EQ(1, g_unpack_buf_id);
    free(img);
}

// ------------------------------------------------- msh_load, decomp_buffer_*, draw_reset, the
// trace

// F-SAVE: the scratch's save folder with the files named, an installation of nothing (a
// non-manifest name is FILES_SAVE, TA-1.0.1.2 §4.4.1 rule 5).
static const uint8_t foo_bytes[] = {0x11, 0x22, 0x33, 0x44, 0x55};

static bool save_setup(void)
{
    char dir[600];
    snprintf(dir, sizeof dir, "%s/save", SCRATCH);
    if (!host_make_dirs(dir)) {
        return false;
    }
    static const char *const names[] = {"FOO.MSH", "ABCD.MSH", "A.BCD", "AB.CD", ".ABC"};
    for (size_t i = 0; i < NSYM(names); i++) {
        char path[700];
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (!host_save_file(path, foo_bytes, sizeof foo_bytes)) {
            return false;
        }
    }
    FilesPlaces places = {dir, dir};
    files_set_places(&places);
    return true;
}

static bool bytes_are_foo(const uint8_t *block)
{
    return block != NULL && memcmp(block, foo_bytes, sizeof foo_bytes) == 0;
}

UTEST(msh, LOD_1_short_name)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    uint8_t *b = msh_load("foo");
    EXPECT_TRUE(bytes_are_foo(b));
    mem_free(b, NULL);
}

UTEST(msh, LOD_2_with_extension)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    uint8_t *b = msh_load("foo.msh");
    EXPECT_TRUE(bytes_are_foo(b));
    mem_free(b, NULL);
}

UTEST(msh, LOD_3_len_4_appended)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    uint8_t *b = msh_load("abcd");
    EXPECT_TRUE(bytes_are_foo(b));
    mem_free(b, NULL);
}

UTEST(msh, LOD_4_len_4_dot_first_appended)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    size_t live = mem_test_live();
    EXPECT_TRUE(msh_load(".abc") == NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(msh, LOD_5_dot_at_len_minus_4_opened)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    uint8_t *b = msh_load("a.bcd");
    EXPECT_TRUE(bytes_are_foo(b));
    mem_free(b, NULL);
}

UTEST(msh, LOD_6_dot_elsewhere_appended)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    EXPECT_TRUE(msh_load("ab.cd") == NULL);
}

UTEST(msh, LOD_7_long_dos_path)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    static const char name[] = "C:\\SPELLJAM\\FOO";
    EXPECT_EQ(sizeof name - 1 + 4, 19);
    uint8_t *b = msh_load(name);
    EXPECT_TRUE(bytes_are_foo(b));
    mem_free(b, NULL);
}

UTEST(msh, LOD_8_long_names)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    static const size_t lengths[] = {11, 12, 40, 300, 5000};
    for (size_t k = 0; k < NSYM(lengths); k++) {
        char *name = malloc(lengths[k] + 1);
        ASSERT_TRUE(name != NULL);
        memset(name, 'a', lengths[k]);
        name[lengths[k]] = '\0';
        size_t live = mem_test_live();
        EXPECT_TRUE(msh_load(name) == NULL);
        EXPECT_EQ(live, mem_test_live());
        free(name);
    }
}

UTEST(msh, LOD_9_empty_and_absent)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    size_t live = mem_test_live();
    EXPECT_TRUE(msh_load("") == NULL);
    EXPECT_TRUE(msh_load("nofile") == NULL);
    EXPECT_EQ(live, mem_test_live());
}

UTEST(msh, LOD_10_returned_block)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    size_t live = mem_test_live();
    char name[] = "foo";
    uint8_t *b = msh_load(name);
    ASSERT_TRUE(b != NULL);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_STREQ("foo", name);
    mem_free(b, NULL);
    EXPECT_EQ(live, mem_test_live());
}

// After decomp_buffer_init, the handler is registered: on empty slots it holds slot 0, a marker Z
// goes to slot 1; a pass logs Z, then the handler (silent) unregisters itself; a marker Y then
// takes slot 0, and the next pass runs Z, Y. Had the handler not been registered, Z would hold slot
// 0 and Y slot 1: "H_B H_A".
static bool handler_held_slot(void)
{
    shutdown_register(H_A, "Z");
    log_text[0] = '\0';
    shutdown_run_all();
    if (strcmp(log_text, "H_A") != 0) {
        return false;
    }
    shutdown_register(H_B, "Y");
    log_text[0] = '\0';
    shutdown_run_all();
    return strcmp(log_text, "H_A H_B") == 0;
}

UTEST(msh, INI_1_14000)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    size_t live = mem_test_live();
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    EXPECT_EQ(0, g_unpack_buf[0]);
    EXPECT_EQ(0, g_unpack_buf[ORACLE_UNPACK_SIZE - 1]);
    g_unpack_buf[0] = 1;
    g_unpack_buf[ORACLE_UNPACK_SIZE - 1] = 2;
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(handler_held_slot());
}

UTEST(msh, INI_2_64000)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = 64000;
    size_t live = mem_test_live();
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    EXPECT_EQ(0, g_unpack_buf[0]);
    EXPECT_EQ(0, g_unpack_buf[63999]);
    g_unpack_buf[63999] = 2;
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(handler_held_slot());
}

UTEST(msh, INI_3_size_0)
{
    ASSERT_TRUE(start());
    g_unpack_buf = BUF; // a stale pointer: dropped without an allocation
    g_unpack_buf_size = 0;
    size_t live = mem_test_live();
    decomp_buffer_init();
    EXPECT_TRUE(g_unpack_buf == NULL);
    EXPECT_EQ(live, mem_test_live());
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(handler_held_slot());
}

UTEST(msh, INI_4_stale_pointer_replaced_not_freed)
{
    ASSERT_TRUE(start());
    void *stale = mem_alloc("stale", 16);
    ASSERT_TRUE(stale != NULL);
    size_t live = mem_test_live();
    g_unpack_buf = stale;
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    g_unpack_last_id = 3;
    g_unpack_buf_id = 4;
    decomp_buffer_init();
    EXPECT_TRUE(g_unpack_buf != NULL && (void *)g_unpack_buf != stale);
    EXPECT_EQ(live + 1, mem_test_live());
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
}

UTEST(msh, FRE_1_live_buffer)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    uint8_t *pointer = g_unpack_buf;
    g_unpack_last_id = 3;
    g_unpack_buf_id = 4;
    size_t live = mem_test_live();
    decomp_buffer_free();
    EXPECT_EQ(live - 1, mem_test_live());
    EXPECT_EQ(0, g_unpack_buf_size);
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(g_unpack_buf == pointer);
}

UTEST(msh, FRE_2_null_pointer)
{
    ASSERT_TRUE(start());
    g_unpack_buf = NULL;
    g_unpack_buf_size = 100;
    g_unpack_last_id = 3;
    g_unpack_buf_id = 4;
    size_t live = mem_test_live();
    decomp_buffer_free();
    EXPECT_EQ(live, mem_test_live());
    EXPECT_EQ(0, g_unpack_buf_size);
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_TRUE(g_unpack_buf == NULL);
}

// The handler holds slot 0, H_A slot 1: a pass runs H_A, the handler, which frees slot 0; H_B then
// takes slot 0 and H_C slot 2. Not unregistered, H_B would take slot 2 and H_C slot 3.
UTEST(msh, FRE_3_in_a_pass_unregisters_itself)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    shutdown_register(H_A, "A");
    size_t live = mem_test_live();
    shutdown_run_all();
    EXPECT_STREQ("H_A", log_text);
    EXPECT_EQ(live - 1, mem_test_live());
    EXPECT_EQ(0, g_unpack_buf_size);
    shutdown_register(H_B, "B");
    shutdown_register(H_C, "C");
    log_text[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("H_C H_A H_B", log_text);
}

UTEST(msh, FRE_4_called_twice)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    decomp_buffer_free();
    size_t live = mem_test_live();
    decomp_buffer_free(); // the stale pointer is not live: mem_free leaves it (C2§4.1)
    EXPECT_EQ(live, mem_test_live());
    EXPECT_EQ(0, g_unpack_buf_size);
}

UTEST(msh, RST_1_draw_reset)
{
    ASSERT_TRUE(start());
    g_unpack_buf_size = ORACLE_UNPACK_SIZE;
    decomp_buffer_init();
    ASSERT_TRUE(g_unpack_buf != NULL);
    g_unpack_buf_size = 0x1234;
    g_unpack_last_id = 5;
    g_unpack_buf_id = 6;
    size_t live = mem_test_live();
    draw_reset();
    EXPECT_TRUE(g_unpack_buf == NULL);
    EXPECT_EQ(ORACLE_UNPACK_SIZE, g_unpack_buf_size);
    EXPECT_EQ(0, g_unpack_last_id);
    EXPECT_EQ(0, g_unpack_buf_id);
    EXPECT_EQ(live, mem_test_live());
    mem_reset();
    EXPECT_EQ(live - 1, mem_test_live());
}

#ifdef SJPORT_TRACE

// The whole of functions.tsv: each of the eight names at its exact count, msh_unpack once though
// the packed image is drawn twice and more, no platform function (TA-1.0.1.3 §4.1's Traces).
UTEST(msh, TRC_1_trace_counts)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(save_setup());
    tgt_std();
    char dir[600];
    snprintf(dir, sizeof dir, "%s/trace", SCRATCH);
    ASSERT_TRUE(host_make_dirs(dir));
    g_unpack_buf_size = 1000;
    uint8_t *img = img_packed(6, 4, 80, PACKED_FLAG, 0);

    trace_enable(dir);
    trace_begin_run("SJ");
    decomp_buffer_init();
    msh_draw(img, 0, 0);
    msh_draw(img, 0, 0);
    msh_draw_clipped(img, 0, 0);
    msh_draw_nodirty(img, 0, 0);
    (void)msh_draw_clip_rect_nodirty(img, 0, 0, &clip_whole);
    uint8_t *b = msh_load("foo");
    ASSERT_TRUE(b != NULL);
    decomp_buffer_free();
    ASSERT_TRUE(trace_finish());
    mem_free(b, NULL);
    free(img);

    static const char expected[] = "run\tmodule\tfunction\tcalls\tfirst\n"
                                   "0\tSJ\tdecomp_buffer_init\t1\t1\n"
                                   "0\tSJ\tmsh_draw\t2\t2\n"
                                   "0\tSJ\tmsh_unpack\t1\t3\n"
                                   "0\tSJ\tmsh_draw_clipped\t1\t4\n"
                                   "0\tSJ\tmsh_draw_nodirty\t1\t5\n"
                                   "0\tSJ\tmsh_draw_clip_rect_nodirty\t1\t6\n"
                                   "0\tSJ\tmsh_load\t1\t7\n"
                                   "0\tSJ\tdecomp_buffer_free\t1\t8\n";
    char path[700];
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

// -------------------------------------------------------------------------------- the dumps

// Dumps read with host_load_file under FMT_PICTURES_OUT and SJPORT_GAME_DIR. An unset variable
// skips the suite; with it set, a missing file is a failure (the cases ASSERT on it).
typedef struct DumpEntry {
    char name[32];
    int w, h;
    uint8_t *file;
    size_t file_size;
    uint8_t *idx;
    size_t idx_size;
} DumpEntry;

static DumpEntry *dump_entries;
static int dump_count;

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define DUMP_NEEDED()                                                                              \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP(                                                                            \
                "SJPORT_GAME_DIR is not set: the msh_dump cases need the pictures' oracle");       \
        }                                                                                          \
    } while (0)

// The dump's file at rel, or false when missing or unreadable.
static bool dump_read(const char *rel, uint8_t **data, size_t *size)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", FMT_PICTURES_OUT, rel);
    *data = host_load_file(path, size);
    return *data != NULL;
}

// Reads index.json once, then loads every msh/ picture and its game file. False on any missing
// part, which the cases ASSERT.
static bool dump_load(void)
{
    if (dump_entries != NULL) {
        return true;
    }
    uint8_t *index = NULL;
    size_t index_size = 0;
    if (!dump_read("index.json", &index, &index_size)) {
        return false;
    }
    dump_entries = calloc(400, sizeof *dump_entries);
    if (dump_entries == NULL) {
        host_free(index);
        return false;
    }
    int n = 0;
    char *p = (char *)index;
    while ((p = strstr(p, "\"msh/")) != NULL && n < 400) {
        DumpEntry *e = &dump_entries[n];
        int w = 0;
        int h = 0;
        char name[32] = "";
        if (sscanf(p, "\"msh/%31[^.].idx\": {\"width\": %d, \"height\": %d}", name, &w, &h) != 3) {
            host_free(index);
            return false;
        }
        p += 5;
        memcpy(e->name, name, sizeof e->name);
        e->w = w;
        e->h = h;
        n++;
    }
    host_free(index);
    for (int i = 0; i < n; i++) {
        DumpEntry *e = &dump_entries[i];
        char rel[64];
        snprintf(rel, sizeof rel, "msh/%s.idx", e->name);
        if (!dump_read(rel, &e->idx, &e->idx_size)) {
            return false;
        }
        char path[900];
        snprintf(path, sizeof path, "%s/ART/%s.MSH", game_dir(), e->name);
        e->file = host_load_file(path, &e->file_size);
        if (e->file == NULL) {
            return false;
        }
    }
    dump_count = n;
    return true;
}

// A writable exact-size copy of a file's bytes (msh_draw writes the id).
static uint8_t *file_copy(const DumpEntry *e)
{
    uint8_t *b = malloc(e->file_size);
    if (b == NULL) {
        exit(98);
    }
    memcpy(b, e->file, e->file_size);
    return b;
}

static int entry_flags(const DumpEntry *e) { return e->file[8]; }

static bool entry_packed(const DumpEntry *e) { return (entry_flags(e) & PACKED_FLAG) != 0; }

static bool entry_transparent(const DumpEntry *e)
{
    return (entry_flags(e) & TRANSPARENT_FLAG) != 0;
}

UTEST(msh_dump, DMP_1_index)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    ASSERT_EQ(275, dump_count);
    for (int i = 0; i < dump_count; i++) {
        const DumpEntry *e = &dump_entries[i];
        ASSERT_TRUE(e->w > 0 && e->h > 0);
        EXPECT_EQ((size_t)e->w * (size_t)e->h, e->idx_size);
        EXPECT_EQ(e->w, (int)(e->file[4] | (e->file[5] << 8)));
        EXPECT_EQ(e->h, (int)(e->file[6] | (e->file[7] << 8)));
    }
}

UTEST(msh_dump, DMP_2_packed_files)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    ASSERT_EQ(275, dump_count);
    int packed = 0;
    int flags8 = 0;
    int flags9 = 0;
    for (int i = 0; i < dump_count; i++) {
        const DumpEntry *e = &dump_entries[i];
        if (!entry_packed(e)) {
            continue;
        }
        packed++;
        flags8 += entry_flags(e) == 8;
        flags9 += entry_flags(e) == 9;
        uint16_t src_size = (uint16_t)(e->file[0] | (e->file[1] << 8));
        uint8_t *src = malloc(src_size);
        ASSERT_TRUE(src != NULL);
        memcpy(src, e->file + 9, src_size);
        uint32_t size_word = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) |
                             ((uint32_t)src[3] << 24);
        out_clear();
        uint16_t r = msh_unpack(src, OUT, src_size, (uint16_t)e->idx_size);
        EXPECT_EQ((size_t)e->idx_size, (size_t)r);
        EXPECT_EQ((size_t)e->idx_size, (size_t)size_word);
        EXPECT_EQ(0, memcmp(OUT, e->idx, e->idx_size));
        EXPECT_TRUE(out_untouched_from(e->idx_size));
        free(src);
    }
    EXPECT_EQ(112, packed);
    EXPECT_EQ(100, flags8);
    EXPECT_EQ(12, flags9);
}

UTEST(msh_dump, DMP_3_raw_files)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    ASSERT_EQ(275, dump_count);
    int raw = 0;
    for (int i = 0; i < dump_count; i++) {
        const DumpEntry *e = &dump_entries[i];
        if (entry_packed(e)) {
            continue;
        }
        raw++;
        EXPECT_EQ(e->idx_size + 9, e->file_size);
        EXPECT_EQ(0, memcmp(e->file + 9, e->idx, e->idx_size));
    }
    EXPECT_EQ(163, raw);
}

UTEST(msh_dump, DMP_4_bda_key_frames)
{
    DUMP_NEEDED();
    static const char *const names[] = {"FINALE", "INTRO", "SPINN"};
    int done = 0;
    for (size_t k = 0; k < NSYM(names); k++) {
        char path[900];
        snprintf(path, sizeof path, "%s/ART/%s.BDA", game_dir(), names[k]);
        size_t size = 0;
        uint8_t *file = host_load_file(path, &size);
        ASSERT_TRUE(file != NULL);
        char rel[64];
        snprintf(rel, sizeof rel, "bda/%s_00.idx", names[k]);
        uint8_t *idx = NULL;
        size_t idx_size = 0;
        ASSERT_TRUE(dump_read(rel, &idx, &idx_size));
        ASSERT_EQ((size_t)64000, idx_size);
        uint16_t src_size = (uint16_t)(file[0x30A] | (file[0x30B] << 8));
        uint8_t *src = malloc(src_size);
        ASSERT_TRUE(src != NULL);
        memcpy(src, file + 0x314, src_size);
        out_clear();
        EXPECT_EQ(64000, msh_unpack(src, OUT, src_size, 64000));
        EXPECT_EQ(0, memcmp(OUT, idx, 64000));
        EXPECT_TRUE(out_untouched_from(64000));
        free(src);
        host_free(idx);
        host_free(file);
        done++;
    }
    EXPECT_EQ(3, done);
}

// The target and the F-BUF for one image: a fresh id and a room of 64,000.
static void dump_begin(uint16_t room)
{
    start();
    tgt_std();
    buf_set(room);
}

UTEST(msh_dump, DMP_5_all_through_msh_draw)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    ASSERT_EQ(275, dump_count);
    long changed = 0;
    for (int i = 0; i < dump_count; i++) {
        const DumpEntry *e = &dump_entries[i];
        dump_begin(64000);
        uint8_t *img = file_copy(e);
        msh_draw(img, 0, 0);
        want_clear();
        want_blit(e->idx, e->w, 0, 0, 0, 0, e->w, e->h, entry_transparent(e) ? e->idx[0] : -1);
        changed += want_changed();
        EXPECT_TRUE(target_is_want());
        free(img);
    }
    EXPECT_TRUE(changed > 0);
}

// A clip of the rectangle (cx1, cy1, cx2, cy2) over the image at (x, y): the test's own arithmetic.
static bool clip_model(const DumpEntry *e, int x, int y, int cx1, int cy1, int cx2, int cy2)
{
    int x2 = x + e->w - 1;
    int y2 = y + e->h - 1;
    if (x > cx2 || x2 < cx1 || y > cy2 || y2 < cy1) {
        return false;
    }
    int l = x > cx1 ? x : cx1;
    int t = y > cy1 ? y : cy1;
    int r = x2 < cx2 ? x2 : cx2;
    int b = y2 < cy2 ? y2 : cy2;
    want_blit(e->idx, e->w, l - x, t - y, l, t, r - l + 1, b - t + 1,
              entry_transparent(e) ? e->idx[0] : -1);
    return true;
}

UTEST(msh_dump, DMP_6_three_drawers)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    ASSERT_EQ(275, dump_count);
    long clipped = 0;
    long whole = 0;
    long rected = 0;
    for (int i = 0; i < dump_count; i++) {
        const DumpEntry *e = &dump_entries[i];

        dump_begin(64000);
        uint8_t *img = file_copy(e);
        msh_draw_clipped(img, -3, -2);
        want_clear();
        clipped += clip_model(e, -3, -2, 0, 0, 319, 199);
        EXPECT_TRUE(target_is_want());
        free(img);

        dump_begin(64000);
        img = file_copy(e);
        msh_draw_nodirty(img, 0, 0);
        want_clear();
        want_blit(e->idx, e->w, 0, 0, 0, 0, e->w, e->h, entry_transparent(e) ? e->idx[0] : -1);
        whole += want_changed();
        EXPECT_TRUE(target_is_want());
        free(img);

        dump_begin(64000);
        img = file_copy(e);
        RECT clip = {5, 4, 200, 100};
        int expected = 0;
        int x2 = 3 + e->w - 1;
        int y2 = 2 + e->h - 1;
        if (x2 >= 5 && y2 >= 4) {
            expected = (3 >= 5 && 2 >= 4 && x2 <= 200 && y2 <= 100) ? 2 : 1;
        }
        EXPECT_EQ(expected, msh_draw_clip_rect_nodirty(img, 3, 2, &clip));
        want_clear();
        rected += clip_model(e, 3, 2, 5, 4, 200, 100);
        EXPECT_TRUE(target_is_want());
        free(img);
    }
    EXPECT_TRUE(clipped > 0);
    EXPECT_TRUE(whole > 0);
    EXPECT_TRUE(rected > 0);
}

UTEST(msh_dump, DMP_7_room_14000)
{
    DUMP_NEEDED();
    ASSERT_TRUE(dump_load());
    static const struct {
        const char *name;
        int rows;
    } cases[] = {{"SCROLL", 100}, {"CYBTEXT", 52}, {"SSITEXT", 44}};
    int done = 0;
    for (size_t k = 0; k < NSYM(cases); k++) {
        const DumpEntry *e = NULL;
        for (int i = 0; i < dump_count; i++) {
            if (strcmp(dump_entries[i].name, cases[k].name) == 0) {
                e = &dump_entries[i];
            }
        }
        ASSERT_TRUE(e != NULL);
        ASSERT_TRUE(entry_packed(e));
        dump_begin(14000);
        uint8_t *img = file_copy(e);
        msh_draw(img, 0, 0);
        EXPECT_TRUE(buf_untouched_from(14000));
        want_clear();
        want_blit(e->idx, e->w, 0, 0, 0, 0, e->w, cases[k].rows,
                  entry_transparent(e) ? e->idx[0] : -1);
        ASSERT_TRUE(want_changed());
        EXPECT_TRUE(target_is_want());
        free(img);

        uint16_t src_size = (uint16_t)(e->file[0] | (e->file[1] << 8));
        out_clear();
        EXPECT_EQ((size_t)e->idx_size, (size_t)msh_unpack(e->file + 9, OUT, src_size, 14000));
        EXPECT_EQ(0, memcmp(OUT, e->idx, 14000));
        EXPECT_TRUE(out_untouched_from(14000));
        done++;
    }
    EXPECT_EQ(3, done);
}

UTEST(msh_dump, DMP_8_msh_load_installation)
{
    DUMP_NEEDED();
    ASSERT_TRUE(start());
    ASSERT_TRUE(content_set_installation(game_dir()));
    char path[900];
    snprintf(path, sizeof path, "%s/ART/SCROLL.MSH", game_dir());
    size_t size = 0;
    uint8_t *file = host_load_file(path, &size);
    ASSERT_TRUE(file != NULL);
    static const char *const names[] = {"scroll", "SCROLL", "scroll.msh"};
    for (size_t k = 0; k < NSYM(names); k++) {
        uint8_t *b = msh_load(names[k]);
        ASSERT_TRUE(b != NULL);
        EXPECT_EQ(0, memcmp(b, file, size));
        mem_free(b, NULL);
    }
    host_free(file);
}

UTEST(msh_dump, DMP_9_missing_path_reported)
{
    DUMP_NEEDED();
    uint8_t *data = NULL;
    size_t size = 123;
    EXPECT_FALSE(dump_read("msh/NO_SUCH_FILE.idx", &data, &size));
    EXPECT_TRUE(data == NULL);
}

UTEST_MAIN();

#endif

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
