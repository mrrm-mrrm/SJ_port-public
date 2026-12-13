// [DR-1.0.1 #40] draw.drawbuf (TA-1.0.1.1 §4.5 Draw buffers, AD-6, AD-18, §8; coding plan CP_40
// §4): engine/draw's screen and draw buffers in virtual time. The test sees public state only:
// engine/draw's globals and buffers, host's screen (host_screen), the live blocks
// (draw_test_live_blocks) and the waits through virtual time's observer (one per wait, with a
// snapshot of g_screen and host_screen when a case asks). Expected values are literals from the
// TA, SJ_decomp src/common/drawbuf.c (ORACLE block, checked by tmp/oracle/cp40/check_draw.py) and
// the coding plan's settlements, never computed from engine/draw. [DR-1.0.1 #201] The present's
// rect rows (trace builds, read from a session in the test's scratch folder) and its n retraces
// (replay builds), coding plan CP_201 §4 rows DP-1 to DP-6 and DR-1 to DR-5.
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/input/input.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ORACLE BEGIN: drawbuf.c's constants (g_drawbuf_erase_enabled = 7; the pending flag '\a';
// drawbuf_clip_rect's return 7).
#define ORACLE_ERASE_ENABLED 7
#define ORACLE_PENDING 7
#define ORACLE_VISIBLE 7
// ORACLE END

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------- the observer

static uint32_t waits;
static uint32_t snap_at; // the wait whose screens are kept (0: none)
static uint8_t snap_screen[64000];
static uint8_t snap_host[64000];
// [DR-1.0.1 #201] The time of each wait (1-based index - 1), for the retrace rows.
enum { MAX_WAITS = 300 };
static uint64_t wait_ns[MAX_WAITS];

static void observe(uint64_t now_ns, void *ctx)
{
    (void)ctx;
    if (waits < MAX_WAITS) {
        wait_ns[waits] = now_ns; // [DR-1.0.1 #201]
    }
    waits++;
    if (snap_at == waits) {
        memcpy(snap_screen, g_screen, sizeof snap_screen);
        memcpy(snap_host, host_screen(), sizeof snap_host);
    }
}

// Host up headless in virtual time, its queue empty; engine/input's, engine/tick's and
// engine/draw's images; no allocation failing.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, observe, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
    waits = 0;
    snap_at = 0;
#ifdef SJPORT_REPLAY
    drawbuf_set_present_retraces(1); // [DR-1.0.1 #201] no reset changes it
#endif
    return true;
}

// ------------------------------------------------------------------------------------ helpers

static DRAWBUF *make(int16_t w, int16_t h, int16_t n_update, int32_t erase_size, int16_t n_erase,
                     int16_t px, int16_t py, int16_t mx, int16_t my)
{
    POINT pos = {px, py};
    POINT margin = {mx, my};
    return drawbuf_create(w, h, 0, n_update, erase_size, n_erase, &pos, &margin);
}

static DRAWBUF *screen_buffer(void) { return make(320, 200, 50, 0, 0, 0, 0, 0, 0); }

static int stride_of(const DRAWBUF *db) { return db->width + 2 * db->margin.x; }

static int rows_of(const DRAWBUF *db) { return db->height + 2 * db->margin.y; }

static void fill_bits(DRAWBUF *db, uint8_t v)
{
    memset(db->bits, v, (size_t)stride_of(db) * (size_t)rows_of(db));
}

// The bitmap's pixel at bitmap coordinates.
static uint8_t *pixel(DRAWBUF *db, int x, int y) { return &db->bits[y * stride_of(db) + x]; }

static bool all_equal(const uint8_t *p, uint8_t v, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != v) {
            return false;
        }
    }
    return true;
}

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

// The only pending record is r.
static bool only_record(const DRAWBUF *db, int x1, int y1, int x2, int y2)
{
    if (pending(db) != 1) {
        return false;
    }
    for (int i = 0; i < db->n_update; i++) {
        if (db->update[i].flag != 0) {
            return db->update[i].flag == ORACLE_PENDING && rect_is(db->update[i].r, x1, y1, x2, y2);
        }
    }
    return false;
}

// P(x, y) = (7x + 13y) & FFh over the whole bitmap.
static uint8_t pattern(int x, int y) { return (uint8_t)((7 * x + 13 * y) & 0xFF); }

static void fill_pattern(DRAWBUF *db)
{
    for (int y = 0; y < rows_of(db); y++) {
        for (int x = 0; x < stride_of(db); x++) {
            *pixel(db, x, y) = pattern(x, y);
        }
    }
}

static void fill_rect(DRAWBUF *db, int x1, int y1, int x2, int y2, uint8_t v)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            *pixel(db, x, y) = v;
        }
    }
}

// ------------------------------------------------------------------------------------- cases

UTEST(drawbuf, create)
{
    ASSERT_TRUE(start());
    EXPECT_EQ(g_drawbuf_erase_enabled, ORACLE_ERASE_ENABLED);
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    EXPECT_TRUE(g_screen_drawbuf.next == a);
    EXPECT_TRUE(a->prev == &g_screen_drawbuf);
    EXPECT_TRUE(a->next == NULL);
    EXPECT_TRUE(g_drawbuf_current == a);
    EXPECT_TRUE(g_gfx_target_bits == a->bits);
    EXPECT_EQ(g_gfx_target_stride, 320);
    EXPECT_EQ(g_gfx_target_rows, 200);
    EXPECT_EQ(g_gfx_target_max_x, 319);
    EXPECT_EQ(g_gfx_target_max_y, 199);
    EXPECT_EQ(g_gfx_target_origin_x, 0);
    EXPECT_EQ(g_gfx_target_origin_y, 0);
    EXPECT_EQ(a->n_update, 50);
    ASSERT_TRUE(a->update != NULL);
    EXPECT_EQ(a->update[0].flag, ORACLE_PENDING);
    EXPECT_TRUE(rect_is(a->update[0].r, 0, 0, 319, 199));
    EXPECT_EQ(pending(a), 1);
    EXPECT_TRUE(all_equal(a->bits, 0, 64000));
    EXPECT_TRUE(a->erase_buf == NULL && a->erase == NULL && a->erase_top == NULL);
    EXPECT_EQ(a->n_erase, 0);
    EXPECT_EQ(draw_test_live_blocks(), 3);

    DRAWBUF *b = make(100, 50, 10, 0, 0, 200, 100, 4, 2);
    ASSERT_TRUE(b != NULL);
    EXPECT_TRUE(a->next == b);
    EXPECT_TRUE(b->prev == a);
    EXPECT_TRUE(g_drawbuf_current == b);
    EXPECT_EQ(g_gfx_target_stride, 108);
    EXPECT_EQ(g_gfx_target_rows, 54);
    EXPECT_EQ(g_gfx_target_origin_x, 4);
    EXPECT_EQ(g_gfx_target_origin_y, 2);
    EXPECT_EQ(g_gfx_target_max_x, 99);
    EXPECT_EQ(g_gfx_target_max_y, 49);
    EXPECT_EQ(b->pos.x, 200);
    EXPECT_EQ(b->pos.y, 100);
    EXPECT_TRUE(only_record(b, 4, 2, 103, 51));
    EXPECT_EQ(draw_test_live_blocks(), 6);
}

UTEST(drawbuf, create_fail)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    int live = draw_test_live_blocks();
    for (int k = 1; k <= 5; k++) {
        draw_test_fail_alloc(k);
        DRAWBUF *b = make(100, 50, 10, 1024, 10, 0, 0, 4, 2);
        EXPECT_TRUE(b == NULL);
        EXPECT_EQ(draw_test_live_blocks(), live);
        EXPECT_TRUE(g_drawbuf_current == a);
        EXPECT_TRUE(g_gfx_target_bits == a->bits);
        EXPECT_EQ(g_gfx_target_stride, 320);
        EXPECT_EQ(g_gfx_target_rows, 200);
        EXPECT_EQ(g_gfx_target_origin_x, 0);
        EXPECT_EQ(g_gfx_target_max_y, 199);
        EXPECT_TRUE(a->next == NULL);
    }
    // Five blocks: the sixth allocation from now is never asked for.
    draw_test_fail_alloc(6);
    DRAWBUF *b = make(100, 50, 10, 1024, 10, 0, 0, 4, 2);
    EXPECT_TRUE(b != NULL);
    EXPECT_EQ(draw_test_live_blocks(), live + 5);
    draw_test_fail_alloc(0);
}

UTEST(drawbuf, present_only_marked)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    drawbuf_present();
    ASSERT_TRUE(all_equal(g_screen, 0, 64000));
    fill_bits(a, 0x11);
    RECT r = {10, 20, 29, 39};
    drawbuf_mark_dirty(&r);
    waits = 0;
    snap_at = 1;
    drawbuf_present();
    EXPECT_EQ(waits, 1u);
    EXPECT_TRUE(all_equal(snap_screen, 0, 64000)); // nothing copied before the retrace
    EXPECT_TRUE(all_equal(snap_host, 0, 64000));
    int inside = 0;
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320; x++) {
            bool in = x >= 10 && x <= 29 && y >= 20 && y <= 39;
            inside += in;
            EXPECT_EQ(g_screen[y * 320 + x], in ? 0x11 : 0);
        }
    }
    EXPECT_EQ(inside, 400);
    EXPECT_EQ(memcmp(host_screen(), g_screen, 64000), 0);
    EXPECT_EQ(pending(a), 0);
}

UTEST(drawbuf, present_frees)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    fill_bits(a, 0x11);
    drawbuf_present();
    ASSERT_TRUE(all_equal(g_screen, 0x11, 64000));
    fill_bits(a, 0x22);
    drawbuf_present();
    EXPECT_TRUE(all_equal(g_screen, 0x11, 64000));
    EXPECT_TRUE(all_equal(host_screen(), 0x11, 64000));
}

UTEST(drawbuf, pos_margin)
{
    ASSERT_TRUE(start());
    DRAWBUF *b = make(100, 50, 10, 0, 0, 200, 100, 4, 2);
    ASSERT_TRUE(b != NULL);
    drawbuf_present();
    fill_pattern(b);
    RECT r = {0, 0, 9, 9};
    drawbuf_mark_dirty(&r);
    EXPECT_TRUE(only_record(b, 4, 2, 13, 11));
    drawbuf_present();
    for (int j = 0; j < 10; j++) {
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(g_screen[(100 + j) * 320 + 200 + i], pattern(4 + i, 2 + j));
        }
    }
    ASSERT_NE(pattern(14, 2), 0);
    EXPECT_EQ(g_screen[100 * 320 + 210], 0); // beyond the mark: the first present's zero
}

UTEST(drawbuf, target_source)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    fill_bits(a, 0x22);
    DRAWBUF *b = screen_buffer();
    ASSERT_TRUE(b != NULL);
    fill_bits(b, 0x33);
    drawbuf_present();
    ASSERT_TRUE(all_equal(g_screen, 0x33, 64000));
    // The present copies from the drawing target, not from the current buffer's bitmap.
    g_gfx_target_bits = a->bits;
    RECT r = {0, 0, 9, 9};
    drawbuf_mark_dirty(&r);
    drawbuf_present();
    EXPECT_EQ(g_screen[0], 0x22);
    EXPECT_EQ(g_screen[9 * 320 + 9], 0x22);
    EXPECT_EQ(g_screen[10], 0x33);

    // The target's stride and origin too. B stays current (its update list, its position (0, 0),
    // its margin 0); the target is C's, 100 x 50 with margin (4, 2): stride 108, origin (4, 2). The
    // mark (0, 0, 9, 9) becomes B's record (4, 2, 13, 11), and the present puts C's pixels
    // (4 + i, 2 + j) at the screen's (i, j).
    DRAWBUF *c = make(100, 50, 10, 0, 0, 0, 0, 4, 2);
    ASSERT_TRUE(c != NULL);
    fill_pattern(c);
    drawbuf_select(b);
    drawbuf_present();
    ASSERT_EQ(pending(b), 0);
    g_gfx_target_bits = c->bits;
    g_gfx_target_stride = 108;
    g_gfx_target_rows = 54;
    g_gfx_target_origin_x = 4;
    g_gfx_target_origin_y = 2;
    g_gfx_target_max_x = 99;
    g_gfx_target_max_y = 49;
    drawbuf_mark_dirty(&r);
    EXPECT_TRUE(only_record(b, 4, 2, 13, 11));
    drawbuf_present();
    for (int j = 0; j < 10; j++) {
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(g_screen[j * 320 + i], pattern(4 + i, 2 + j)); // 54-234: never 22h
        }
    }
    EXPECT_EQ(g_screen[10], 0x33);
    drawbuf_select(b);
}

UTEST(drawbuf, clip_rect)
{
    ASSERT_TRUE(start());
    ASSERT_TRUE(screen_buffer() != NULL);
    static const struct {
        RECT in;
        int16_t result;
        RECT out;
    } cases[] = {
        {{10, 20, 30, 40}, ORACLE_VISIBLE, {10, 20, 30, 40}},
        {{-5, -5, 4, 4}, ORACLE_VISIBLE, {0, 0, 4, 4}},
        {{319, 0, 330, 5}, ORACLE_VISIBLE, {319, 0, 319, 5}},
        {{320, 0, 330, 5}, 0, {320, 0, 330, 5}},
        {{-10, 0, -1, 5}, 0, {-10, 0, -1, 5}},
        {{-10, 0, 0, 5}, ORACLE_VISIBLE, {0, 0, 0, 5}},
        {{10, 0, 5, 0}, ORACLE_VISIBLE, {10, 0, 5, 0}},
        {{0, 199, 5, 250}, ORACLE_VISIBLE, {0, 199, 5, 199}},
        {{0, 200, 5, 250}, 0, {0, 200, 5, 250}},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        RECT r = cases[i].in;
        EXPECT_EQ(drawbuf_clip_rect(&r), cases[i].result);
        EXPECT_TRUE(rect_is(r, cases[i].out.x1, cases[i].out.y1, cases[i].out.x2, cases[i].out.y2));
    }
}

UTEST(drawbuf, mark_clips)
{
    ASSERT_TRUE(start());
    DRAWBUF *b = make(100, 50, 10, 0, 0, 0, 0, 4, 2);
    ASSERT_TRUE(b != NULL);
    drawbuf_present();
    RECT r = {-5, -5, 4, 4};
    drawbuf_mark_dirty(&r);
    EXPECT_TRUE(only_record(b, 4, 2, 8, 6));
    drawbuf_present();
    RECT out = {100, 0, 120, 10};
    drawbuf_mark_dirty(&out);
    EXPECT_EQ(pending(b), 0);
}

UTEST(drawbuf, mark_full)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    drawbuf_present();
    for (int16_t i = 0; i < 50; i++) {
        RECT r = {i, 0, i, 0};
        drawbuf_mark_dirty(&r);
    }
    ASSERT_EQ(pending(a), 50);
    RECT invisible = {400, 0, 410, 0};
    drawbuf_mark_dirty(&invisible);
    EXPECT_EQ(pending(a), 50);
    EXPECT_TRUE(rect_is(a->update[49].r, 49, 0, 49, 0));
    fill_bits(a, 0x44);
    RECT visible = {100, 100, 100, 100};
    drawbuf_mark_dirty(&visible);
    EXPECT_TRUE(only_record(a, 0, 0, 319, 199));
    EXPECT_EQ(a->update[0].flag, ORACLE_PENDING);
    drawbuf_present();
    EXPECT_TRUE(all_equal(g_screen, 0x44, 64000));

    // On a buffer with a margin the merged record is the drawable area plus the origin (D-4):
    // 100 x 50 at (200, 100) with margin (4, 2) gives (4, 2, 103, 51).
    ASSERT_TRUE(start());
    DRAWBUF *b = make(100, 50, 10, 0, 0, 200, 100, 4, 2);
    ASSERT_TRUE(b != NULL);
    drawbuf_present();
    for (int16_t i = 0; i < 10; i++) {
        RECT r = {i, 0, i, 0};
        drawbuf_mark_dirty(&r);
    }
    ASSERT_EQ(pending(b), 10);
    fill_pattern(b);
    RECT last = {50, 25, 50, 25};
    drawbuf_mark_dirty(&last);
    EXPECT_TRUE(only_record(b, 4, 2, 103, 51));
    drawbuf_present();
    ASSERT_NE(pattern(103, 51), 0);
    EXPECT_EQ(g_screen[100 * 320 + 200], pattern(4, 2));
    EXPECT_EQ(g_screen[149 * 320 + 299], pattern(103, 51));
}

UTEST(drawbuf, inverted)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    drawbuf_present();
    fill_bits(a, 0x55);
    RECT r = {10, 10, 5, 20};
    drawbuf_mark_dirty(&r);
    ASSERT_TRUE(only_record(a, 10, 10, 5, 20));
    drawbuf_present();
    EXPECT_TRUE(all_equal(g_screen, 0, 64000));
}

UTEST(drawbuf, screen_bounds)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = make(320, 200, 50, 0, 0, 10, 10, 0, 0);
    ASSERT_TRUE(a != NULL);
    // Values 1-250, never the sentinel.
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320; x++) {
            *pixel(a, x, y) = (uint8_t)((x + 3 * y) % 250 + 1);
        }
    }
    memset(g_screen, 0xFF, sizeof g_screen);
    drawbuf_present();
    EXPECT_EQ(g_screen[11 * 320 + 9], *pixel(a, 319, 0));
    EXPECT_EQ(g_screen[199 * 320 + 10], *pixel(a, 0, 189));
    EXPECT_EQ(g_screen[63999], *pixel(a, 309, 189));
    EXPECT_EQ(g_screen[10 * 320 + 9], 0xFF);
    EXPECT_EQ(g_screen[10 * 320 + 10], *pixel(a, 0, 0));
}

UTEST(drawbuf, present_full)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    drawbuf_present();
    RECT r = {5, 5, 6, 6};
    drawbuf_mark_dirty(&r);
    fill_bits(a, 0x55);
    drawbuf_present_full();
    EXPECT_TRUE(all_equal(g_screen, 0x55, 64000));
    EXPECT_EQ(pending(a), 0);
}

UTEST(drawbuf, select)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    DRAWBUF *b = make(100, 50, 10, 0, 0, 200, 100, 4, 2);
    ASSERT_TRUE(a != NULL && b != NULL);
    drawbuf_select(a);
    EXPECT_TRUE(g_drawbuf_current == a);
    EXPECT_TRUE(g_gfx_target_bits == a->bits);
    EXPECT_EQ(g_gfx_target_stride, 320);
    EXPECT_EQ(g_gfx_target_origin_x, 0);
    drawbuf_select(b);
    EXPECT_TRUE(g_drawbuf_current == b);
    EXPECT_TRUE(g_gfx_target_bits == b->bits);
    EXPECT_EQ(g_gfx_target_stride, 108);
    EXPECT_EQ(g_gfx_target_rows, 54);
    EXPECT_EQ(g_gfx_target_origin_x, 4);
    EXPECT_EQ(g_gfx_target_origin_y, 2);
    EXPECT_EQ(g_gfx_target_max_x, 99);
    EXPECT_EQ(g_gfx_target_max_y, 49);
    drawbuf_select(NULL);
    EXPECT_TRUE(g_drawbuf_current == b);
    EXPECT_TRUE(g_gfx_target_bits == b->bits);
}

UTEST(drawbuf, free)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    DRAWBUF *b = make(100, 50, 10, 1024, 10, 0, 0, 0, 0);
    DRAWBUF *c = screen_buffer();
    ASSERT_TRUE(a != NULL && b != NULL && c != NULL);
    int live = draw_test_live_blocks();
    drawbuf_free(b);
    EXPECT_TRUE(a->next == c);
    EXPECT_TRUE(c->prev == a);
    EXPECT_EQ(draw_test_live_blocks(), live - 5);
    EXPECT_TRUE(g_drawbuf_current == c);
    // AD-18 (b)'s other half: freeing a buffer that is not the target keeps the target (c's).
    EXPECT_TRUE(g_gfx_target_bits == c->bits);
    EXPECT_EQ(g_gfx_target_stride, 320);
    EXPECT_EQ(g_gfx_target_rows, 200);
    EXPECT_EQ(g_gfx_target_max_x, 319);
    EXPECT_EQ(g_gfx_target_max_y, 199);
    drawbuf_free(c);
    EXPECT_TRUE(g_drawbuf_current == NULL);
    EXPECT_TRUE(g_gfx_target_bits == NULL);
    EXPECT_EQ(g_gfx_target_stride, 0);
    EXPECT_EQ(g_gfx_target_max_x, 0);
    EXPECT_TRUE(a->next == NULL);
    EXPECT_EQ(draw_test_live_blocks(), live - 8);
    drawbuf_free(NULL);
    drawbuf_free(&g_screen_drawbuf);
    EXPECT_EQ(draw_test_live_blocks(), live - 8);
    EXPECT_TRUE(g_screen_drawbuf.next == a);
    EXPECT_TRUE(a->prev == &g_screen_drawbuf);
}

UTEST(drawbuf, null_current)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = make(320, 200, 50, 1024, 10, 0, 0, 0, 0);
    ASSERT_TRUE(a != NULL);
    drawbuf_free(a);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    memset(g_screen, 0x66, sizeof g_screen);
    static uint8_t other[64000];
    memset(other, 0x01, sizeof other);
    host_present(other);
    RECT r = {0, 0, 9, 9};
    drawbuf_mark_dirty(&r);
    waits = 0;
    drawbuf_present();
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(memcmp(host_screen(), g_screen, 64000), 0);
    drawbuf_present_full();
    EXPECT_EQ(waits, 2u);
    drawbuf_erase_save(&r);
    drawbuf_erase_restore();
    EXPECT_TRUE(all_equal(g_screen, 0x66, 64000));
    EXPECT_EQ(draw_test_live_blocks(), 0);
}

// [DR-1.0.1 #71] A buffer of the given erase capacity over P, nothing pending.
static DRAWBUF *erase_sized(int32_t erase_size, int16_t n_erase, int16_t mx, int16_t my)
{
    DRAWBUF *db = make(320, 200, 50, erase_size, n_erase, 0, 0, mx, my);
    if (db != NULL) {
        fill_pattern(db);
        drawbuf_present();
    }
    return db;
}

// A buffer with a 1,024-byte erase buffer and 10 records over P, nothing pending.
static DRAWBUF *erase_buffer(int16_t mx, int16_t my)
{
    DRAWBUF *db = make(320, 200, 50, 1024, 10, 0, 0, mx, my);
    if (db != NULL) {
        fill_pattern(db);
        drawbuf_present();
    }
    return db;
}

static bool bitmap_is_pattern(DRAWBUF *db)
{
    for (int y = 0; y < rows_of(db); y++) {
        for (int x = 0; x < stride_of(db); x++) {
            if (*pixel(db, x, y) != pattern(x, y)) {
                return false;
            }
        }
    }
    return true;
}

UTEST(drawbuf, erase_order)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_buffer(0, 0);
    ASSERT_TRUE(a != NULL);
    uint8_t *base = a->erase_buf;
    ASSERT_TRUE(base != NULL && a->erase_top == base);
    RECT r1 = {10, 10, 19, 19};
    drawbuf_erase_save(&r1);
    fill_rect(a, 10, 10, 19, 19, 0xA1);
    RECT r2 = {15, 15, 24, 24};
    drawbuf_erase_save(&r2);
    fill_rect(a, 15, 15, 24, 24, 0xB2);
    ASSERT_EQ(a->n_erase, 2);
    EXPECT_TRUE(rect_is(a->erase[0].r, 10, 10, 19, 19));
    EXPECT_TRUE(a->erase[0].pixels == base);
    EXPECT_TRUE(rect_is(a->erase[1].r, 15, 15, 24, 24));
    EXPECT_TRUE(a->erase[1].pixels == base + 100);
    EXPECT_TRUE(a->erase_top == base + 200);
    ASSERT_FALSE(bitmap_is_pattern(a));
    drawbuf_erase_restore();
    EXPECT_TRUE(bitmap_is_pattern(a));
    EXPECT_EQ(a->n_erase, 0);
    EXPECT_TRUE(a->erase_top == base);
    drawbuf_present();
    for (int y = 10; y <= 24; y++) {
        for (int x = 10; x <= 24; x++) {
            EXPECT_EQ(g_screen[y * 320 + x], pattern(x, y));
        }
    }
}

UTEST(drawbuf, erase_twice)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_buffer(0, 0);
    ASSERT_TRUE(a != NULL);
    RECT r = {10, 10, 19, 19};
    drawbuf_erase_save(&r);
    drawbuf_erase_restore();
    fill_rect(a, 10, 10, 19, 19, 0xC3);
    drawbuf_erase_restore();
    EXPECT_EQ(*pixel(a, 10, 10), 0xC3);
    EXPECT_EQ(*pixel(a, 19, 19), 0xC3);
}

UTEST(drawbuf, erase_disabled)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_buffer(0, 0);
    ASSERT_TRUE(a != NULL);
    g_drawbuf_erase_enabled = 0;
    RECT r = {10, 10, 19, 19};
    drawbuf_erase_save(&r);
    EXPECT_TRUE(only_record(a, 10, 10, 19, 19));
    EXPECT_EQ(a->n_erase, 0);
    EXPECT_TRUE(a->erase_top == a->erase_buf);
}

UTEST(drawbuf, erase_none)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = screen_buffer();
    ASSERT_TRUE(a != NULL);
    drawbuf_present();
    RECT r = {10, 10, 19, 19};
    drawbuf_erase_save(&r);
    EXPECT_EQ(pending(a), 0);
    EXPECT_EQ(a->n_erase, 0);
    drawbuf_erase_restore();
    EXPECT_EQ(pending(a), 0);
}

UTEST(drawbuf, erase_clip)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_buffer(0, 0);
    ASSERT_TRUE(a != NULL);
    RECT r = {-5, -5, 4, 4};
    drawbuf_erase_save(&r);
    ASSERT_EQ(a->n_erase, 1);
    EXPECT_TRUE(rect_is(a->erase[0].r, 0, 0, 4, 4));
    EXPECT_TRUE(a->erase_top == a->erase_buf + 25);

    ASSERT_TRUE(start());
    DRAWBUF *b = erase_buffer(4, 2);
    ASSERT_TRUE(b != NULL);
    RECT s = {0, 0, 3, 3};
    drawbuf_erase_save(&s);
    ASSERT_EQ(b->n_erase, 1);
    EXPECT_TRUE(rect_is(b->erase[0].r, 4, 2, 7, 5));
    EXPECT_TRUE(b->erase_top == b->erase_buf + 16);
    EXPECT_EQ(b->erase[0].pixels[0], pattern(4, 2));
    drawbuf_present();
    drawbuf_erase_restore();
    EXPECT_TRUE(only_record(b, 4, 2, 7, 5));
}

// drawbuf_erase_save marks r itself (D-4, draw.h), which drawbuf_mark_dirty clips and moves by the
// origin once: on a buffer with margin (4, 2) and nothing pending, (10, 10, 19, 19) leaves the one
// record (14, 12, 23, 21), and (-5, -5, 4, 4) the record (4, 2, 8, 6).
UTEST(drawbuf, erase_mark)
{
    ASSERT_TRUE(start());
    DRAWBUF *b = erase_buffer(4, 2);
    ASSERT_TRUE(b != NULL);
    ASSERT_EQ(pending(b), 0);
    RECT r = {10, 10, 19, 19};
    drawbuf_erase_save(&r);
    ASSERT_EQ(b->n_erase, 1);
    EXPECT_TRUE(rect_is(b->erase[0].r, 14, 12, 23, 21));
    EXPECT_TRUE(only_record(b, 14, 12, 23, 21));
    drawbuf_present();
    ASSERT_EQ(pending(b), 0);
    RECT s = {-5, -5, 4, 4};
    drawbuf_erase_save(&s);
    ASSERT_EQ(b->n_erase, 2);
    EXPECT_TRUE(rect_is(b->erase[1].r, 4, 2, 8, 6));
    EXPECT_TRUE(only_record(b, 4, 2, 8, 6));
}

// AD-18 (d): an inverted rectangle (a width of 0, a height of 0, a negative width) keeps no record
// and moves no top, and is still marked (as drawbuf_mark_dirty takes it: plus the origin). ASSERTs
// stop the case before a later rectangle could overrun the erase buffer.
UTEST(drawbuf, erase_inverted)
{
    ASSERT_TRUE(start());
    DRAWBUF *b = erase_buffer(4, 2);
    ASSERT_TRUE(b != NULL);
    uint8_t *top = b->erase_top;
    ASSERT_TRUE(top != NULL && top == b->erase_buf);
    static const RECT inverted[3] = {{20, 10, 19, 19}, {10, 20, 19, 19}, {20, 10, 15, 19}};
    static const RECT marked[3] = {{24, 12, 23, 21}, {14, 22, 23, 21}, {24, 12, 19, 21}};
    for (int k = 0; k < 3; k++) {
        ASSERT_EQ(pending(b), 0);
        RECT r = inverted[k];
        drawbuf_erase_save(&r);
        ASSERT_EQ(b->n_erase, 0);
        ASSERT_TRUE(b->erase_top == top);
        EXPECT_TRUE(only_record(b, marked[k].x1, marked[k].y1, marked[k].x2, marked[k].y2));
        drawbuf_present();
    }
    EXPECT_TRUE(bitmap_is_pattern(b));
}

// [DR-1.0.1 #71] TA-1.0.1.3 AD-6 (CP_71 §4, rows ERS): the erase stack's room.
UTEST(drawbuf, ERS_1_records_full)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(1024, 3, 0, 0);
    ASSERT_TRUE(a != NULL);
    for (int16_t i = 0; i < 3; i++) {
        RECT r = {(int16_t)(10 + i * 3), 10, (int16_t)(11 + i * 3), 11};
        drawbuf_erase_save(&r);
    }
    ASSERT_EQ(a->n_erase, 3);
    ASSERT_TRUE(a->erase_top == a->erase_buf + 12);
    drawbuf_present();
    RECT r4 = {30, 10, 31, 11};
    drawbuf_erase_save(&r4);
    EXPECT_EQ(a->n_erase, 3);
    EXPECT_TRUE(a->erase_top == a->erase_buf + 12);
    EXPECT_TRUE(only_record(a, 30, 10, 31, 11));

    // The least room that holds anything: one record, the next refused.
    ASSERT_TRUE(start());
    DRAWBUF *one = erase_sized(1024, 1, 0, 0);
    ASSERT_TRUE(one != NULL);
    RECT first = {10, 10, 11, 11};
    drawbuf_erase_save(&first);
    ASSERT_EQ(one->n_erase, 1);
    RECT second = {20, 10, 21, 11};
    drawbuf_erase_save(&second);
    EXPECT_EQ(one->n_erase, 1);
    EXPECT_TRUE(one->erase_top == one->erase_buf + 4);
}

UTEST(drawbuf, ERS_2_bytes_exactly_full)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(100, 10, 0, 0);
    ASSERT_TRUE(a != NULL);
    RECT big = {10, 10, 19, 19};
    drawbuf_erase_save(&big);
    ASSERT_EQ(a->n_erase, 1);
    ASSERT_TRUE(a->erase_top == a->erase_buf + 100);
    drawbuf_present();
    RECT one = {30, 30, 30, 30};
    drawbuf_erase_save(&one);
    EXPECT_EQ(a->n_erase, 1);
    EXPECT_TRUE(a->erase_top == a->erase_buf + 100);
    EXPECT_TRUE(only_record(a, 30, 30, 30, 30));

    // The least room that holds anything: one byte, a 1 x 1 fits it exactly.
    ASSERT_TRUE(start());
    DRAWBUF *b = erase_sized(1, 10, 0, 0);
    ASSERT_TRUE(b != NULL);
    RECT pixel = {30, 30, 30, 30};
    drawbuf_erase_save(&pixel);
    EXPECT_EQ(b->n_erase, 1);
    EXPECT_TRUE(b->erase_top == b->erase_buf + 1);

    // One byte short: a 10 x 10 into 99 bytes is refused.
    ASSERT_TRUE(start());
    DRAWBUF *c = erase_sized(99, 10, 0, 0);
    ASSERT_TRUE(c != NULL);
    drawbuf_erase_save(&big);
    EXPECT_EQ(c->n_erase, 0);
    EXPECT_TRUE(c->erase_top == c->erase_buf);
}

UTEST(drawbuf, ERS_3_refused_then_smaller_kept)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(100, 10, 0, 0);
    ASSERT_TRUE(a != NULL);
    RECT r60 = {0, 0, 9, 5};
    RECT r50 = {0, 10, 9, 14};
    RECT r40 = {0, 20, 9, 23};
    drawbuf_erase_save(&r60);
    ASSERT_EQ(a->n_erase, 1);
    drawbuf_erase_save(&r50);
    ASSERT_EQ(a->n_erase, 1);
    ASSERT_TRUE(a->erase_top == a->erase_buf + 60);
    drawbuf_erase_save(&r40);
    EXPECT_EQ(a->n_erase, 2);
    EXPECT_TRUE(a->erase_top == a->erase_buf + 100);
}

UTEST(drawbuf, ERS_4_clipped_size_counts)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(25, 10, 0, 0);
    ASSERT_TRUE(a != NULL);
    RECT r = {-5, -5, 4, 4}; // 10 x 10 before the clip, 5 x 5 after
    drawbuf_erase_save(&r);
    EXPECT_EQ(a->n_erase, 1);
    EXPECT_TRUE(a->erase_top == a->erase_buf + 25);
}

UTEST(drawbuf, ERS_5_margin_refused_marks_only)
{
    ASSERT_TRUE(start());
    DRAWBUF *b = erase_sized(4, 1, 4, 2);
    ASSERT_TRUE(b != NULL);
    RECT big = {10, 10, 19, 19};
    drawbuf_erase_save(&big);
    EXPECT_EQ(b->n_erase, 0);
    EXPECT_TRUE(only_record(b, 14, 12, 23, 21));
}

UTEST(drawbuf, ERS_6_no_capacity)
{
    static const struct {
        int32_t bytes;
        int16_t records;
    } cases[] = {{1024, 0}, {-5, 3}};
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        ASSERT_TRUE(start());
        DRAWBUF *a = erase_sized(cases[k].bytes, cases[k].records, 0, 0);
        ASSERT_TRUE(a != NULL);
        ASSERT_TRUE(a->erase_buf != NULL);
        uint8_t *top = a->erase_top;
        RECT r = {10, 10, 11, 11};
        drawbuf_erase_save(&r);
        EXPECT_EQ(a->n_erase, 0);
        EXPECT_TRUE(a->erase_top == top);
        EXPECT_TRUE(only_record(a, 10, 10, 11, 11));
    }
}

UTEST(drawbuf, ERS_7_restore_after_refusal)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(150, 10, 0, 0);
    ASSERT_TRUE(a != NULL);
    uint8_t *base = a->erase_buf;
    RECT kept1 = {10, 10, 19, 14}; // 50 bytes
    drawbuf_erase_save(&kept1);
    fill_rect(a, 10, 10, 19, 14, 0xA1);
    RECT refused = {30, 30, 49, 39}; // 200 bytes: past the stack
    drawbuf_erase_save(&refused);
    fill_rect(a, 30, 30, 49, 39, 0xB2);
    ASSERT_EQ(a->n_erase, 1);
    ASSERT_TRUE(a->erase_top == base + 50);
    RECT kept2 = {15, 12, 24, 16}; // 50 bytes, over the first
    drawbuf_erase_save(&kept2);
    fill_rect(a, 15, 12, 24, 16, 0xC3);
    ASSERT_EQ(a->n_erase, 2);
    drawbuf_erase_restore();
    EXPECT_EQ(a->n_erase, 0);
    EXPECT_TRUE(a->erase_top == base);
    // The kept ones back, newest first; the refused rectangle keeps what was drawn.
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320; x++) {
            bool refused_area = x >= 30 && x <= 49 && y >= 30 && y <= 39;
            EXPECT_EQ(*pixel(a, x, y), refused_area ? 0xB2 : pattern(x, y));
        }
    }
    // A new save is kept again.
    RECT again = {60, 60, 69, 64};
    drawbuf_erase_save(&again);
    EXPECT_EQ(a->n_erase, 1);
    EXPECT_TRUE(a->erase_top == base + 50);
}

UTEST(drawbuf, ERS_8_two_buffers_own_capacity)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = erase_sized(100, 1, 0, 0);
    ASSERT_TRUE(a != NULL);
    DRAWBUF *b = erase_sized(10, 10, 0, 0);
    ASSERT_TRUE(b != NULL);
    RECT r = {10, 10, 19, 19};
    drawbuf_erase_save(&r); // b is current: 100 bytes do not fit its 10
    EXPECT_EQ(b->n_erase, 0);
    drawbuf_select(a);
    drawbuf_erase_save(&r); // a takes it: one record, 100 bytes
    EXPECT_EQ(a->n_erase, 1);
    drawbuf_erase_save(&r); // a's single record is used
    EXPECT_EQ(a->n_erase, 1);
}

UTEST(drawbuf, ERS_9_screen_drawbuf_no_block)
{
    ASSERT_TRUE(start());
    video_init(3);
    drawbuf_select(&g_screen_drawbuf);
    static uint8_t dummy[8];
    g_screen_drawbuf.erase_buf = dummy;
    g_screen_drawbuf.erase_top = dummy;
    RECT r = {0, 0, 1, 1};
    drawbuf_erase_save(&r);
    EXPECT_EQ(g_screen_drawbuf.n_erase, 0);
    EXPECT_TRUE(g_screen_drawbuf.erase_top == dummy);
    g_screen_drawbuf.erase_buf = NULL;
    g_screen_drawbuf.erase_top = NULL;
}

// The capacity lives in the DRAWBUF's own block: drawbuf_create's counts stay.
UTEST(drawbuf, ERS_10_block_counts_unchanged)
{
    ASSERT_TRUE(start());
    DRAWBUF *a = make(100, 50, 10, 1024, 10, 0, 0, 0, 0);
    ASSERT_TRUE(a != NULL);
    EXPECT_EQ(draw_test_live_blocks(), 5);
    DRAWBUF *b = make(100, 50, 10, 0, 0, 0, 0, 0, 0);
    ASSERT_TRUE(b != NULL);
    EXPECT_EQ(draw_test_live_blocks(), 8);
    drawbuf_free(a);
    EXPECT_EQ(draw_test_live_blocks(), 3);
    drawbuf_free(b);
    EXPECT_EQ(draw_test_live_blocks(), 0);
}

UTEST(drawbuf, screen_drawbuf)
{
    ASSERT_TRUE(start());
    video_init(3);
    ASSERT_TRUE(g_drawbuf_current == &g_screen_drawbuf);
    RECT r = {0, 0, 9, 9};
    drawbuf_mark_dirty(&r); // no target after draw_reset
    // The screen's own buffer as the target: no update rectangle, nothing marked (AD-18 (f)).
    drawbuf_select(&g_screen_drawbuf);
    ASSERT_TRUE(g_gfx_target_bits == g_screen);
    drawbuf_mark_dirty(&r);
    EXPECT_TRUE(g_screen_drawbuf.update == NULL);
    g_screen[0] = 9;
    waits = 0;
    drawbuf_present();
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(host_screen()[0], 9);
}

UTEST(drawbuf, reset)
{
    ASSERT_TRUE(start());
    video_init(3);
    DRAWBUF *a = screen_buffer();
    DRAWBUF *b = make(100, 50, 10, 1024, 10, 0, 0, 4, 2);
    ASSERT_TRUE(a != NULL && b != NULL);
    ASSERT_EQ(draw_test_live_blocks(), 8);
    memset(g_palette, 0x2C, sizeof g_palette);
    memset(g_screen, 0x3D, sizeof g_screen);
    uint8_t dac[768];
    memset(dac, 0x0E, sizeof dac);
    host_set_dac(0, 256, dac);
    static uint8_t shown[64000];
    memset(shown, 0x4E, sizeof shown);
    host_present(shown);
    // A drawn cursor.
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 10;
    g_mouse_y = 10;
    mouse_cursor_draw();
    DrawTestCursor cur;
    draw_test_cursor(&cur);
    ASSERT_EQ(cur.save_valid, 1);
    g_drawbuf_erase_enabled = 1;
    g_video_dac_param = 3;
    // The screen's own buffer as the target: no buffer freed by the reset holds it.
    drawbuf_select(&g_screen_drawbuf);
    ASSERT_TRUE(g_gfx_target_bits == g_screen);

    draw_reset();
    EXPECT_EQ(draw_test_live_blocks(), 0);
    EXPECT_TRUE(g_drawbuf_current == &g_screen_drawbuf);
    EXPECT_TRUE(g_screen_drawbuf.next == NULL);
    EXPECT_TRUE(g_screen_drawbuf.bits == NULL);
    EXPECT_EQ(g_screen_drawbuf.width, 0);
    EXPECT_EQ(g_screen_drawbuf.height, 0);
    EXPECT_EQ(g_drawbuf_erase_enabled, ORACLE_ERASE_ENABLED);
    EXPECT_TRUE(g_gfx_target_bits == NULL);
    EXPECT_EQ(g_gfx_target_max_x, 0);
    EXPECT_EQ(g_gfx_target_max_y, 0);
    EXPECT_EQ(g_gfx_target_origin_x, 0);
    EXPECT_EQ(g_gfx_target_origin_y, 0);
    EXPECT_EQ(g_gfx_target_stride, 0);
    EXPECT_EQ(g_gfx_target_rows, 0);
    EXPECT_TRUE(all_equal(g_palette, 0, 768));
    EXPECT_EQ(g_screen_width, 0);
    EXPECT_EQ(g_screen_height, 0);
    EXPECT_EQ(g_screen_stride, 0);
    EXPECT_EQ(g_video_mode, 0);
    EXPECT_EQ(g_video_mode_index, 0);
    EXPECT_EQ(g_video_dac_param, 0);
    EXPECT_TRUE(all_equal(g_screen, 0x3D, 64000));
    EXPECT_TRUE(all_equal(host_screen(), 0x4E, 64000));
    EXPECT_TRUE(all_equal(host_dac(), 0x0E, 768));
    draw_test_cursor(&cur);
    EXPECT_EQ(cur.width, 9);
    EXPECT_EQ(cur.height, 11);
    EXPECT_EQ(cur.save_valid, 0);
    EXPECT_TRUE(rect_is(cur.save_rect, 0, 0, 0, 0));
    input_reset();
}

// ------------------------------------------------------- [DR-1.0.1 #201] the present's rect rows

#ifdef SJPORT_TRACE
// TA-1.0.1.1 §4.7 as amended 2026-11-28 (coding plan CP_201 D-3): one rect row per record copied,
// in list order, the copied rectangle on the screen cut to columns 0-319 and rows 0-199.
#define H_PRESENTS "run\tkind\tx\ty\tw\th\tname\n"

static bool presents_session(char *dir, size_t size, const char *name)
{
    snprintf(dir, size, "%s/%s", SCRATCH, name);
    if (!host_make_dirs(dir)) {
        return false;
    }
    trace_enable(dir);
    trace_begin_run("SJ");
    return true;
}

// <dir>/presents.tsv exists and holds exactly expected; otherwise both are printed.
static bool presents_is(const char *dir, const char *expected)
{
    char path[600];
    snprintf(path, sizeof path, "%s/presents.tsv", dir);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    if (data == NULL) {
        fprintf(stderr, "%s: missing\n", path);
        return false;
    }
    bool same = size == strlen(expected) && memcmp(data, expected, size) == 0;
    if (!same) {
        fprintf(stderr, "--- got\n%.*s--- expected\n%s---\n", (int)size, data, expected);
    }
    host_free(data);
    return same;
}

static void mark(int x1, int y1, int x2, int y2)
{
    RECT r = {(int16_t)x1, (int16_t)y1, (int16_t)x2, (int16_t)y2};
    drawbuf_mark_dirty(&r);
}

UTEST(drawbuf, present_rows)
{
    // DP-1: create's whole-area record, then two marks in list order, then nothing pending.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp1"));
    ASSERT_TRUE(screen_buffer() != NULL);
    drawbuf_present();
    mark(10, 20, 29, 49);
    mark(100, 0, 100, 199);
    drawbuf_present();
    drawbuf_present();
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(waits, 3u);
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t0\t0\t320\t200\t\n"
                                            "0\trect\t10\t20\t20\t30\t\n"
                                            "0\trect\t100\t0\t1\t200\t\n"));
    draw_reset();
}

UTEST(drawbuf, present_row_position)
{
    // DP-2: the row is on the screen: the record less the margin, plus the position.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp2"));
    ASSERT_TRUE(make(20, 10, 4, 0, 0, 5, 7, 2, 3) != NULL);
    drawbuf_present();
    mark(0, 0, 3, 4);
    drawbuf_present();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t5\t7\t20\t10\t\n"
                                            "0\trect\t5\t7\t4\t5\t\n"));
    draw_reset();
}

// A 20 x 10 buffer at (px, py), its create's record presented, then freed.
static void present_at(int px, int py)
{
    DRAWBUF *db = make(20, 10, 4, 0, 0, (int16_t)px, (int16_t)py, 0, 0);
    if (db != NULL) {
        drawbuf_present();
        drawbuf_free(db);
    }
}

UTEST(drawbuf, present_cut_x)
{
    // DP-3: each edge from both sides: 300 / 301, 320 / 319, -1 / 0.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp3"));
    static const int xs[6] = {300, 301, 320, 319, -1, 0};
    for (int i = 0; i < 6; i++) {
        present_at(xs[i], 0);
    }
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(waits, 6u);
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t300\t0\t20\t10\t\n"
                                            "0\trect\t301\t0\t19\t10\t\n"
                                            "0\trect\t319\t0\t1\t10\t\n"
                                            "0\trect\t0\t0\t19\t10\t\n"
                                            "0\trect\t0\t0\t20\t10\t\n"));
    draw_reset();
}

UTEST(drawbuf, present_cut_y)
{
    // DP-4: the same pairs on y: 190 / 191, 200 / 199, -1 / 0.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp4"));
    static const int ys[6] = {190, 191, 200, 199, -1, 0};
    for (int i = 0; i < 6; i++) {
        present_at(0, ys[i]);
    }
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(waits, 6u);
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t0\t190\t20\t10\t\n"
                                            "0\trect\t0\t191\t20\t9\t\n"
                                            "0\trect\t0\t199\t20\t1\t\n"
                                            "0\trect\t0\t0\t20\t9\t\n"
                                            "0\trect\t0\t0\t20\t10\t\n"));
    draw_reset();
}

UTEST(drawbuf, present_no_row)
{
    // DP-5: an inverted record, no current buffer, the screen's own buffer: no row, each present
    // still waiting.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp5"));
    DRAWBUF *db = screen_buffer();
    ASSERT_TRUE(db != NULL);
    ASSERT_EQ(pending(db), 1);
    db->update[0].r = (RECT){10, 10, 5, 5}; // create's pending record, inverted
    ASSERT_EQ(db->update[0].flag, ORACLE_PENDING);
    drawbuf_present();
    drawbuf_free(db);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    drawbuf_present();
    draw_reset();
    ASSERT_TRUE(g_drawbuf_current == &g_screen_drawbuf);
    drawbuf_present();
    ASSERT_TRUE(trace_finish());
    EXPECT_EQ(waits, 3u);
    EXPECT_TRUE(presents_is(dir, H_PRESENTS));
}

UTEST(drawbuf, present_full_row)
{
    // DP-6: present_full frees every record and copies one whole area.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dp6"));
    ASSERT_TRUE(screen_buffer() != NULL);
    mark(1, 1, 2, 2);
    mark(3, 3, 4, 4);
    drawbuf_present_full();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t0\t0\t320\t200\t\n"));
    draw_reset();
}
#endif

// ---------------------------------------------------- [DR-1.0.1 #201] the present's n retraces

#ifdef SJPORT_REPLAY
// TA-1.0.1.1 §4.9 as amended 2026-11-28 (coding plan CP_201 D-5): drawbuf_present waits for n
// retrace boundaries, floor(k * 10^9 / 70) ns (§4.4); 0 is taken as 1; no reset changes n.

UTEST(drawbuf, retraces_one)
{
    // DR-1: 0 and 1 both give one wait.
    static const uint8_t ns[2] = {0, 1};
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(start());
        drawbuf_set_present_retraces(ns[i]);
        drawbuf_present();
        EXPECT_EQ(waits, 1u);
        EXPECT_EQ(wait_ns[0], 14285714ull);
    }
}

UTEST(drawbuf, retraces_two)
{
    // DR-2.
    ASSERT_TRUE(start());
    drawbuf_set_present_retraces(2);
    drawbuf_present();
    ASSERT_EQ(waits, 2u);
    EXPECT_EQ(wait_ns[0], 14285714ull);
    EXPECT_EQ(wait_ns[1], 28571428ull);
    drawbuf_set_present_retraces(1);
}

UTEST(drawbuf, retraces_255)
{
    // DR-3: the largest n.
    ASSERT_TRUE(start());
    drawbuf_set_present_retraces(255);
    drawbuf_present();
    ASSERT_EQ(waits, 255u);
    EXPECT_EQ(wait_ns[254], 3642857142ull);
    drawbuf_set_present_retraces(1);
}

UTEST(drawbuf, retraces_kept)
{
    // DR-4: draw_reset keeps n.
    ASSERT_TRUE(start());
    drawbuf_set_present_retraces(3);
    draw_reset();
    drawbuf_present();
    ASSERT_EQ(waits, 3u);
    EXPECT_EQ(wait_ns[2], 42857142ull);
    drawbuf_set_present_retraces(1);
}

UTEST(drawbuf, retraces_present_only)
{
    // DR-5: the palette's wait stays one; present_full presents with n.
    static uint8_t pal[768];
    ASSERT_TRUE(start());
    drawbuf_set_present_retraces(3);
    video_set_palette(pal);
    EXPECT_EQ(waits, 1u);
    drawbuf_present_full();
    EXPECT_EQ(waits, 4u);
    drawbuf_set_present_retraces(1);
}
#endif

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
