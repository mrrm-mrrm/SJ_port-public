// [DR-1.0.1 #40] draw.cursor (TA-1.0.1.1 §4.5 Cursor, AD-5, AD-18, §8; coding plan CP_40 §4):
// engine/draw's software cursor. The test sees public state only: engine/input's mouse variables,
// the draw buffer's bitmap and update records, the cursor's private state through
// draw_test_cursor, and host's queue for the warps. The first three cases run in real time
// (host_mouse_present is true there, and host_warp_mouse acts), before any case starts virtual
// time, which is one-way for the process (coding plan CP_40 R-7). Expected values are literals
// from the TA, SJ_decomp src/common/mouse.c and the original's observed state at SJ's title
// (ORACLE and OBSERVED blocks, checked by tmp/oracle/cp40/check_draw.py against mouse.c and
// traces/p206/keys/MOUSE0.BIN), never computed from engine/draw.
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/input/input.h"
#include "engine/tick/tick.h"
#include "host/host.h"
#include "host/host_test.h" // the warps, through host's queue

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// ORACLE BEGIN: mouse.c's default arrow (g_mouse_default_cursor = {9, 0xB, ...},
// g_mouse_default_cursor_bits[99]) and the save buffer's fill (memset(g_mouse_save_buf,0xff,400)).
#define ORACLE_ARROW_W 9
#define ORACLE_ARROW_H 11
#define ORACLE_SAVE_FILL 0xFF
#define ORACLE_SAVE_BYTES 400
static const uint8_t oracle_arrow[99] = {
    0,    0,    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0,    0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,  0,    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,
    0xF,  0,    0xFF, 0xFF, 0xFF, 0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0,    0xFF, 0xFF, 0xFF,
    0,    0xF,  0xF,  0xF,  0xF,  0xF,  0,    0xFF, 0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0xF,
    0xF,  0,    0xFF, 0,    0xF,  0xF,  0xF,  0xF,  0xF,  0xF,  0xF,  0,    0,    0xF,  0xF,
    0,    0xF,  0xF,  0,    0,    0,    0,    0,    0,    0,    0,    0xF,  0xF,  0,    0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0,    0,    0,    0xFF};
// ORACLE END

// OBSERVED BEGIN: the original at SJ's title (SJ_decomp traces/p206/keys/MOUSE0.BIN; docs/platform/
// input.md "Observed at run time"): the 14 x 14 sword at main's mouse_set_position(15, 180), shown.
#define OBSERVED_CURSOR_W 14
#define OBSERVED_CURSOR_H 14
#define OBSERVED_MOUSE_X 15
#define OBSERVED_MOUSE_Y 180
#define OBSERVED_SAVE_X1 15
#define OBSERVED_SAVE_Y1 180
#define OBSERVED_SAVE_X2 29
#define OBSERVED_SAVE_Y2 194
#define OBSERVED_SAVE_VALID 1
#define OBSERVED_HIDE_COUNT 0
// OBSERVED END

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static void no_observer(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
}

static void start_common(void)
{
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    tick_reset();
    draw_reset();
    draw_test_fail_alloc(0);
}

// Host up headless in real time (only the first two cases).
static bool start_real(void)
{
    if (!host_init(true)) {
        return false;
    }
    start_common();
    return true;
}

// Host up headless in virtual time; the program images.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, no_observer, NULL);
    start_common();
    return true;
}

// ------------------------------------------------------------------------------------ helpers

// P(x, y): 20-219, never the shapes' colours 0, 0Fh or FFh.
static uint8_t pattern(int x, int y) { return (uint8_t)((7 * x + 13 * y) % 200 + 20); }

// A w x h buffer at pos over P, its creation's mark presented away; the mouse present, the cursor
// hidden once, as mouse_init leaves it, and active.
static DRAWBUF *buffer(int16_t w, int16_t h, int16_t px, int16_t py)
{
    POINT pos = {px, py};
    POINT margin = {0, 0};
    DRAWBUF *db = drawbuf_create(w, h, 0, 50, 0, 0, &pos, &margin);
    if (db == NULL) {
        return NULL;
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            db->bits[y * w + x] = pattern(x, y);
        }
    }
    drawbuf_present();
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 1;
    g_mouse_activity = 1;
    return db;
}

// An MSH image as loaded: 9 header bytes (width LE16 at +4, height at +6), then the pixels.
enum { MAX_SHAPE = 9 + 25 * 25 };
static uint8_t shape_x[MAX_SHAPE];    // the 14 x 14 X: both diagonals 0Fh, FFh elsewhere
static uint8_t shape_box[MAX_SHAPE];  // 25 x 25, all 07h
static uint8_t shape_flat[MAX_SHAPE]; // 0 x 5
static uint8_t shape_wide[MAX_SHAPE]; // 14 x 10: its outline 0Fh, FFh inside
static uint8_t shape_thin[MAX_SHAPE]; // 5 x 0

static void make_shape(uint8_t *s, int w, int h)
{
    memset(s, 0, 9);
    s[4] = (uint8_t)(w & 0xFF);
    s[5] = (uint8_t)(w >> 8);
    s[6] = (uint8_t)(h & 0xFF);
    s[7] = (uint8_t)(h >> 8);
    s[8] = 0x68; // MOU3.MSH's +8; not read
}

static void make_shapes(void)
{
    make_shape(shape_x, 14, 14);
    for (int j = 0; j < 14; j++) {
        for (int i = 0; i < 14; i++) {
            shape_x[9 + j * 14 + i] = (i == j || i == 13 - j) ? 0x0F : 0xFF;
        }
    }
    make_shape(shape_box, 25, 25);
    memset(shape_box + 9, 0x07, 25 * 25);
    make_shape(shape_flat, 0, 5);
    make_shape(shape_wide, 14, 10);
    for (int j = 0; j < 10; j++) {
        for (int i = 0; i < 14; i++) {
            shape_wide[9 + j * 14 + i] = (j == 0 || j == 9 || i == 0 || i == 13) ? 0x0F : 0xFF;
        }
    }
    make_shape(shape_thin, 5, 0);
}

// The bitmap equals P with the w x h shape s (pixels from +9, FFh transparent) drawn at (cx, cy)
// where it lies inside the save rectangle (sx1, sy1)-(sx2, sy2); cx = -1000 for none.
static bool image_shape(const DRAWBUF *db, const uint8_t *s, int w, int h, int cx, int cy, int sx1,
                        int sy1, int sx2, int sy2)
{
    for (int y = 0; y < db->height; y++) {
        for (int x = 0; x < db->width; x++) {
            int i = x - cx;
            int j = y - cy;
            bool inside =
                i >= 0 && i < w && j >= 0 && j < h && x >= sx1 && x <= sx2 && y >= sy1 && y <= sy2;
            uint8_t p = inside ? s[9 + j * w + i] : 0xFF;
            uint8_t want = p != 0xFF ? p : pattern(x, y);
            if (db->bits[y * db->width + x] != want) {
                return false;
            }
        }
    }
    return true;
}

// The bitmap equals P with the X drawn at (cx, cy) where it lies inside the save rectangle
// (sx1, sy1)-(sx2, sy2); cx = -1000 for no X.
static bool image_is(const DRAWBUF *db, int cx, int cy, int sx1, int sy1, int sx2, int sy2)
{
    return image_shape(db, shape_x, 14, 14, cx, cy, sx1, sy1, sx2, sy2);
}

static bool image_plain(const DRAWBUF *db) { return image_is(db, -1000, 0, 0, 0, -1, -1); }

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

static DrawTestCursor cursor(void)
{
    DrawTestCursor c;
    draw_test_cursor(&c);
    return c;
}

// The X shown at the observed point (case observed's state).
static DRAWBUF *observed_state(void)
{
    make_shapes();
    DRAWBUF *db = buffer(320, 200, 0, 0);
    if (db == NULL) {
        return NULL;
    }
    mouse_set_cursor(shape_x);
    mouse_set_position(OBSERVED_MOUSE_X, OBSERVED_MOUSE_Y);
    mouse_show();
    return db;
}

// A motion pushed at picture pixel (x, y)'s centre as the video driver would (host.input's
// mapping), then host's queue drained: 1 when host queued exactly a move to (x, y), 0 when it
// queued nothing, -1 otherwise.
static int pushed_move(const HostTestWindow *w, int x, int y)
{
    if (!host_test_mouse_move(w->picture.x + (x + 0.5) * w->picture.w / 320.0,
                              w->picture.y + (y + 0.5) * w->picture.h / 200.0)) {
        return -1;
    }
    HostInput in;
    if (!host_next_input(&in)) {
        return 0;
    }
    bool move = in.kind == HOST_MOUSE_MOVE && in.x == x && in.y == y;
    return move && !host_next_input(&in) ? 1 : -1;
}

// ------------------------------------------------------------------------------------- cases

UTEST(cursor, init_present)
{
    ASSERT_TRUE(start_real());
    ASSERT_TRUE(host_mouse_present());
    DrawTestCursor c = cursor();
    int fills = 0;
    for (int i = 0; i < ORACLE_SAVE_BYTES; i++) {
        fills += c.save_buf[i] == ORACLE_SAVE_FILL;
    }
    ASSERT_LT(fills, ORACLE_SAVE_BYTES);
    g_mouse_x = 77;
    g_mouse_y = 77;
    g_mouse_hide_count = 5;
    mouse_init();
    EXPECT_EQ(g_mouse_present, 0xFFFF);
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_EQ(g_mouse_x, 0);
    EXPECT_EQ(g_mouse_y, 0);
    c = cursor();
    for (int i = 0; i < ORACLE_SAVE_BYTES; i++) {
        EXPECT_EQ(c.save_buf[i], ORACLE_SAVE_FILL);
    }
}

// TA-1.0.1.1 §4.5 Cursor, AD-5: mouse_init warps Windows' pointer to (0, 0) and mouse_set_position
// to its point. host_warp_mouse's point counts as the last move (host.h), so afterwards a motion
// host maps to that point queues nothing, while one elsewhere is queued. Real time (host_warp_mouse
// does nothing in virtual time), with the window shown: the dummy driver gives it input focus, so
// the warp reaches SDL, whose own motion queues nothing either (host.input's warp case). Host stops
// at the end: the later cases start it hidden.
UTEST(cursor, init_warps)
{
    ASSERT_TRUE(start_real());
    host_show_window();
    start_common(); // the show's focus gain
    HostTestWindow w;
    ASSERT_TRUE(host_test_window(&w));
    ASSERT_TRUE(w.input_focus);
    ASSERT_GT(w.picture.w, 0);
    ASSERT_GT(w.picture.h, 0);
    // The move point away from both warps' points: a motion there is queued.
    ASSERT_EQ(pushed_move(&w, 37, 41), 1);
    mouse_init();
    ASSERT_EQ(g_mouse_present, 0xFFFF);
    HostInput in;
    EXPECT_FALSE(host_next_input(&in));
    EXPECT_EQ(pushed_move(&w, 0, 0), 0);
    EXPECT_EQ(pushed_move(&w, 1, 0), 1);
    mouse_set_position(160, 100);
    EXPECT_EQ(g_mouse_x, 160);
    EXPECT_EQ(g_mouse_y, 100);
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_FALSE(host_next_input(&in));
    EXPECT_EQ(pushed_move(&w, 160, 100), 0);
    EXPECT_EQ(pushed_move(&w, 161, 100), 1);
    host_shutdown();
}

UTEST(cursor, init_absent)
{
    ASSERT_TRUE(start());
    ASSERT_FALSE(host_mouse_present());
    g_mouse_present = 0xFFFF;
    g_mouse_x = 77;
    g_mouse_y = 77;
    g_mouse_hide_count = 5;
    mouse_init();
    EXPECT_EQ(g_mouse_present, 0);
    EXPECT_EQ(g_mouse_x, 77);
    EXPECT_EQ(g_mouse_y, 77);
    EXPECT_EQ(g_mouse_hide_count, 5);

    // Without a mouse every function does nothing, even with the cursor shown and active.
    make_shapes();
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    g_mouse_activity = 1;
    g_mouse_x = 50;
    g_mouse_y = 50;
    mouse_show();
    mouse_cursor_draw();
    mouse_hide();
    mouse_set_position(60, 60);
    mouse_set_cursor(shape_x);
    mouse_cursor_erase();
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_x, 50);
    EXPECT_EQ(g_mouse_y, 50);
    DrawTestCursor c = cursor();
    EXPECT_EQ(c.width, ORACLE_ARROW_W);
    EXPECT_EQ(c.height, ORACLE_ARROW_H);
    EXPECT_EQ(c.save_valid, 0);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(pending(db), 0);
}

UTEST(cursor, observed)
{
    ASSERT_TRUE(start());
    make_shapes();
    int opaque = 0;
    for (int i = 0; i < 14 * 14; i++) {
        opaque += shape_x[9 + i] != 0xFF;
    }
    ASSERT_EQ(opaque, 28);
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    mouse_set_cursor(shape_x);
    mouse_set_position(OBSERVED_MOUSE_X, OBSERVED_MOUSE_Y);
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
    mouse_show();
    DrawTestCursor c = cursor();
    EXPECT_EQ(c.width, OBSERVED_CURSOR_W);
    EXPECT_EQ(c.height, OBSERVED_CURSOR_H);
    EXPECT_TRUE(c.bits == shape_x + 9);
    EXPECT_EQ(g_mouse_hide_count, OBSERVED_HIDE_COUNT);
    EXPECT_EQ(g_mouse_activity, 1);
    EXPECT_EQ(g_mouse_x, OBSERVED_MOUSE_X);
    EXPECT_EQ(g_mouse_y, OBSERVED_MOUSE_Y);
    EXPECT_EQ(c.save_valid, OBSERVED_SAVE_VALID);
    EXPECT_TRUE(rect_is(c.save_rect, OBSERVED_SAVE_X1, OBSERVED_SAVE_Y1, OBSERVED_SAVE_X2,
                        OBSERVED_SAVE_Y2));
    EXPECT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
    EXPECT_TRUE(only_record(db, 15, 180, 29, 194));
}

UTEST(cursor, erase_extra)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    ASSERT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
    // Nothing pending, so the erase's own mark shows.
    drawbuf_present();
    ASSERT_EQ(pending(db), 0);
    // The save-under's extra column and row, one beyond the drawn pixels.
    db->bits[185 * 320 + 29] = 0x77;
    db->bits[194 * 320 + 20] = 0x77;
    mouse_cursor_erase();
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
    EXPECT_TRUE(only_record(db, 15, 180, 29, 194)); // the save rectangle marked
    db->bits[185 * 320 + 29] = 0x77;
    mouse_cursor_erase();
    EXPECT_EQ(db->bits[185 * 320 + 29], 0x77);
}

UTEST(cursor, draw_moves)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    g_mouse_x = 100;
    g_mouse_y = 50;
    mouse_cursor_draw();
    EXPECT_TRUE(image_is(db, 100, 50, 100, 50, 114, 64));
    EXPECT_TRUE(rect_is(cursor().save_rect, 100, 50, 114, 64));
}

// D-5: the height from +6 apart from the width from +4, through a shape that is not square: a
// 14 x 10 outline at (100, 50) saves (100, 50, 114, 60).
UTEST(cursor, non_square)
{
    ASSERT_TRUE(start());
    make_shapes();
    int opaque = 0;
    for (int i = 0; i < 14 * 10; i++) {
        opaque += shape_wide[9 + i] != 0xFF;
    }
    ASSERT_EQ(opaque, 44);
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    mouse_set_cursor(shape_wide);
    DrawTestCursor c = cursor();
    EXPECT_EQ(c.width, 14);
    EXPECT_EQ(c.height, 10);
    EXPECT_TRUE(c.bits == shape_wide + 9);
    g_mouse_x = 100;
    g_mouse_y = 50;
    mouse_show();
    c = cursor();
    EXPECT_EQ(c.save_valid, 1);
    EXPECT_TRUE(rect_is(c.save_rect, 100, 50, 114, 60));
    EXPECT_TRUE(image_shape(db, shape_wide, 14, 10, 100, 50, 100, 50, 114, 60));
    EXPECT_EQ(db->bits[59 * 320 + 100], 0x0F); // the outline's bottom row
    EXPECT_EQ(db->bits[60 * 320 + 100], pattern(100, 60));
    EXPECT_TRUE(only_record(db, 100, 50, 114, 60));
    mouse_cursor_erase();
    EXPECT_TRUE(image_plain(db));
}

UTEST(cursor, edges)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    // Bottom right: the 5 x 5 corner.
    g_mouse_x = 315;
    g_mouse_y = 195;
    mouse_cursor_draw();
    EXPECT_TRUE(rect_is(cursor().save_rect, 315, 195, 319, 199));
    EXPECT_TRUE(image_is(db, 315, 195, 315, 195, 319, 199));
    mouse_cursor_erase();
    ASSERT_TRUE(image_plain(db));
    // The last column and the last row are drawn (D-5: nothing only when x > max_x or y > max_y): a
    // cut of one column, of one row, and of one pixel.
    g_mouse_x = 319;
    g_mouse_y = 50;
    mouse_cursor_draw();
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_TRUE(rect_is(cursor().save_rect, 319, 50, 319, 64));
    EXPECT_TRUE(image_is(db, 319, 50, 319, 50, 319, 64));
    EXPECT_EQ(db->bits[50 * 320 + 319], 0x0F); // the X's (0, 0)
    EXPECT_EQ(db->bits[63 * 320 + 319], 0x0F); // the X's (0, 13)
    g_mouse_x = 100;
    g_mouse_y = 199;
    mouse_cursor_draw();
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_TRUE(rect_is(cursor().save_rect, 100, 199, 114, 199));
    EXPECT_TRUE(image_is(db, 100, 199, 100, 199, 114, 199));
    EXPECT_EQ(db->bits[199 * 320 + 100], 0x0F); // the X's (0, 0)
    EXPECT_EQ(db->bits[199 * 320 + 113], 0x0F); // the X's (13, 0)
    g_mouse_x = 319;
    g_mouse_y = 199;
    mouse_cursor_draw();
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_TRUE(rect_is(cursor().save_rect, 319, 199, 319, 199));
    EXPECT_TRUE(image_is(db, 319, 199, 319, 199, 319, 199));
    EXPECT_EQ(db->bits[199 * 320 + 319], 0x0F);
    mouse_cursor_erase();
    ASSERT_TRUE(image_plain(db));

    // Top left of a 300 x 170 buffer at (20, 30): the mouse at (15, 25) is (-5, -5) in it.
    ASSERT_TRUE(start());
    make_shapes();
    DRAWBUF *small = buffer(300, 170, 20, 30);
    ASSERT_TRUE(small != NULL);
    mouse_set_cursor(shape_x);
    g_mouse_hide_count = 0;
    g_mouse_x = 15;
    g_mouse_y = 25;
    mouse_cursor_draw();
    EXPECT_TRUE(rect_is(cursor().save_rect, 0, 0, 9, 9));
    EXPECT_TRUE(image_is(small, -5, -5, 0, 0, 9, 9));
    EXPECT_EQ(small->bits[0], 0x0F); // the X's (5, 5)
    // Off the right edge: nothing.
    g_mouse_x = 330;
    g_mouse_y = 40;
    mouse_cursor_draw();
    EXPECT_EQ(cursor().save_valid, 0);
    EXPECT_TRUE(image_plain(small));
}

UTEST(cursor, save_400)
{
    ASSERT_TRUE(start());
    make_shapes();
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    mouse_set_cursor(shape_box);
    g_mouse_x = 0;
    g_mouse_y = 0;
    mouse_show();
    EXPECT_TRUE(rect_is(cursor().save_rect, 0, 0, 25, 14));
    for (int x = 0; x < 25; x++) {
        EXPECT_EQ(db->bits[14 * 320 + x], 0x07);
        EXPECT_EQ(db->bits[15 * 320 + x], pattern(x, 15));
    }
    mouse_cursor_erase();
    EXPECT_TRUE(image_plain(db));
}

UTEST(cursor, width_zero)
{
    ASSERT_TRUE(start());
    make_shapes();
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    mouse_set_cursor(shape_flat);
    ASSERT_EQ(cursor().width, 0);
    g_mouse_x = 10;
    g_mouse_y = 10;
    mouse_show();
    EXPECT_EQ(cursor().save_valid, 0);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(pending(db), 0);
}

// AD-18 (g) for the height: a 5 x 0 shape draws, saves and marks nothing.
UTEST(cursor, height_zero)
{
    ASSERT_TRUE(start());
    make_shapes();
    DRAWBUF *db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    mouse_set_cursor(shape_thin);
    ASSERT_EQ(cursor().width, 5);
    ASSERT_EQ(cursor().height, 0);
    g_mouse_x = 10;
    g_mouse_y = 10;
    mouse_show();
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(cursor().save_valid, 0);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(pending(db), 0);
}

UTEST(cursor, hide_show)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    ASSERT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
    mouse_hide();
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
    mouse_hide();
    EXPECT_EQ(g_mouse_hide_count, 2);
    EXPECT_TRUE(image_plain(db));
    mouse_show();
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
    g_mouse_activity = 0;
    mouse_show();
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_activity, 1);
    EXPECT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
    EXPECT_EQ(cursor().save_valid, 1);
    // A show at count 0 returns (D-5) and changes nothing, told apart from a redraw or a set
    // activity: first with activity 0, then with the mouse moved since the draw.
    g_mouse_activity = 0;
    mouse_show();
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_activity, 0);
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_TRUE(rect_is(cursor().save_rect, 15, 180, 29, 194));
    EXPECT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
    g_mouse_activity = 1;
    g_mouse_x = 40;
    g_mouse_y = 60;
    mouse_show();
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_activity, 1);
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_TRUE(rect_is(cursor().save_rect, 15, 180, 29, 194));
    EXPECT_TRUE(image_is(db, 15, 180, 15, 180, 29, 194));
}

UTEST(cursor, idle)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    g_mouse_activity = 255;
    mouse_idle_tick();
    ASSERT_EQ(g_mouse_activity, 0);
    mouse_cursor_draw();
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
    HostInput move = {HOST_MOUSE_MOVE, 0, false, false, 0, 60, 70, 0};
    ASSERT_TRUE(host_push_input(&move));
    input_pump();
    EXPECT_EQ(g_mouse_activity, 1);
    EXPECT_EQ(g_mouse_x, 60);
    EXPECT_EQ(g_mouse_y, 70);
    mouse_cursor_draw();
    EXPECT_TRUE(image_is(db, 60, 70, 60, 70, 74, 84));
}

UTEST(cursor, set_position)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    mouse_set_position(40, 60);
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_x, 40);
    EXPECT_EQ(g_mouse_y, 60);
    EXPECT_TRUE(image_is(db, 40, 60, 40, 60, 54, 74));
    mouse_hide();
    ASSERT_TRUE(image_plain(db));
    mouse_set_position(80, 90);
    EXPECT_EQ(g_mouse_x, 80);
    EXPECT_EQ(g_mouse_y, 90);
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_TRUE(image_plain(db));
    EXPECT_EQ(cursor().save_valid, 0);
}

UTEST(cursor, reset_arrow)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    ASSERT_EQ(cursor().width, 14);
    draw_reset();
    ASSERT_EQ(draw_test_live_blocks(), 0);
    db = buffer(320, 200, 0, 0);
    ASSERT_TRUE(db != NULL);
    g_mouse_x = 0;
    g_mouse_y = 0;
    mouse_show();
    DrawTestCursor c = cursor();
    EXPECT_EQ(c.width, ORACLE_ARROW_W);
    EXPECT_EQ(c.height, ORACLE_ARROW_H);
    EXPECT_TRUE(rect_is(c.save_rect, 0, 0, 9, 11));
    int opaque = 0;
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 320; x++) {
            uint8_t want = pattern(x, y);
            if (x < 9 && y < 11 && oracle_arrow[y * 9 + x] != 0xFF) {
                want = oracle_arrow[y * 9 + x];
                opaque++;
            }
            EXPECT_EQ(db->bits[y * 320 + x], want);
        }
    }
    EXPECT_GT(opaque, 0);
}

UTEST(cursor, null_current)
{
    ASSERT_TRUE(start());
    DRAWBUF *db = observed_state();
    ASSERT_TRUE(db != NULL);
    ASSERT_EQ(cursor().save_valid, 1);
    drawbuf_free(db);
    ASSERT_TRUE(g_drawbuf_current == NULL);
    mouse_cursor_erase();
    mouse_cursor_draw();
    mouse_hide();
    mouse_show();
    EXPECT_EQ(cursor().save_valid, 1);
    EXPECT_EQ(draw_test_live_blocks(), 0);
}

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
