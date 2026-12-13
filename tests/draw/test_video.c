// [DR-1.0.1 #40] draw.video (TA-1.0.1.1 §4.5 Video module, §8; coding plan CP_40 §4): engine/draw's
// video module in virtual time. The test sees public state only: engine/draw's globals, host's
// screen and DAC (host_screen, host_dac) and the waits through virtual time's observer (one call
// per wait, keeping its time, the DAC's first components, g_palette's first components and, when a
// case asks, whole snapshots). Expected values are literals from the TA, the original (ORACLE
// blocks, checked against SJ_decomp by tmp/oracle/cp40/check_draw.py) and the coding plan's
// settlements, the fade vectors worked out from TA-1.0.1.1 §4.4's clocks, never computed from
// engine/draw. [DR-1.0.1 #201] In trace builds, video_init's presents.tsv row, read from a trace
// session in the test's scratch folder (coding plan CP_201 D-12).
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

#define MS 1000000ULL

// ORACLE BEGIN: video.c's mode set (g_video_mode = 3, g_video_mode_index = g_video_mode << 1,
// g_screen_width = 0x140, g_screen_height = 200, g_screen_stride = 0x140).
#define ORACLE_VIDEO_MODE 3
#define ORACLE_VIDEO_MODE_INDEX 6
#define ORACLE_SCREEN_WIDTH 320
#define ORACLE_SCREEN_HEIGHT 200
#define ORACLE_SCREEN_STRIDE 320
// ORACLE END

// ORACLE BEGIN: the default DAC after the original's video_init (the VGA BIOS's mode-13h palette:
// DOSBox-X's 248-entry table, entries 248-255 0), checked by tmp/oracle/cp40/check_draw.py (V3a,
// V3b) against draw_palette.c, DOSBox-X and P0's capture.
static const uint8_t oracle_dac[768] = {
    0,  0,  0,  0,  0,  42, 0,  42, 0,  0,  42, 42, // 0-3
    42, 0,  0,  42, 0,  42, 42, 21, 0,  42, 42, 42, // 4-7
    21, 21, 21, 21, 21, 63, 21, 63, 21, 21, 63, 63, // 8-11
    63, 21, 21, 63, 21, 63, 63, 63, 21, 63, 63, 63, // 12-15
    0,  0,  0,  5,  5,  5,  8,  8,  8,  11, 11, 11, // 16-19
    14, 14, 14, 17, 17, 17, 20, 20, 20, 24, 24, 24, // 20-23
    28, 28, 28, 32, 32, 32, 36, 36, 36, 40, 40, 40, // 24-27
    45, 45, 45, 50, 50, 50, 56, 56, 56, 63, 63, 63, // 28-31
    0,  0,  63, 16, 0,  63, 31, 0,  63, 47, 0,  63, // 32-35
    63, 0,  63, 63, 0,  47, 63, 0,  31, 63, 0,  16, // 36-39
    63, 0,  0,  63, 16, 0,  63, 31, 0,  63, 47, 0,  // 40-43
    63, 63, 0,  47, 63, 0,  31, 63, 0,  16, 63, 0,  // 44-47
    0,  63, 0,  0,  63, 16, 0,  63, 31, 0,  63, 47, // 48-51
    0,  63, 63, 0,  47, 63, 0,  31, 63, 0,  16, 63, // 52-55
    31, 31, 63, 39, 31, 63, 47, 31, 63, 55, 31, 63, // 56-59
    63, 31, 63, 63, 31, 55, 63, 31, 47, 63, 31, 39, // 60-63
    63, 31, 31, 63, 39, 31, 63, 47, 31, 63, 55, 31, // 64-67
    63, 63, 31, 55, 63, 31, 47, 63, 31, 39, 63, 31, // 68-71
    31, 63, 31, 31, 63, 39, 31, 63, 47, 31, 63, 55, // 72-75
    31, 63, 63, 31, 55, 63, 31, 47, 63, 31, 39, 63, // 76-79
    45, 45, 63, 49, 45, 63, 54, 45, 63, 58, 45, 63, // 80-83
    63, 45, 63, 63, 45, 58, 63, 45, 54, 63, 45, 49, // 84-87
    63, 45, 45, 63, 49, 45, 63, 54, 45, 63, 58, 45, // 88-91
    63, 63, 45, 58, 63, 45, 54, 63, 45, 49, 63, 45, // 92-95
    45, 63, 45, 45, 63, 49, 45, 63, 54, 45, 63, 58, // 96-99
    45, 63, 63, 45, 58, 63, 45, 54, 63, 45, 49, 63, // 100-103
    0,  0,  28, 7,  0,  28, 14, 0,  28, 21, 0,  28, // 104-107
    28, 0,  28, 28, 0,  21, 28, 0,  14, 28, 0,  7,  // 108-111
    28, 0,  0,  28, 7,  0,  28, 14, 0,  28, 21, 0,  // 112-115
    28, 28, 0,  21, 28, 0,  14, 28, 0,  7,  28, 0,  // 116-119
    0,  28, 0,  0,  28, 7,  0,  28, 14, 0,  28, 21, // 120-123
    0,  28, 28, 0,  21, 28, 0,  14, 28, 0,  7,  28, // 124-127
    14, 14, 28, 17, 14, 28, 21, 14, 28, 24, 14, 28, // 128-131
    28, 14, 28, 28, 14, 24, 28, 14, 21, 28, 14, 17, // 132-135
    28, 14, 14, 28, 17, 14, 28, 21, 14, 28, 24, 14, // 136-139
    28, 28, 14, 24, 28, 14, 21, 28, 14, 17, 28, 14, // 140-143
    14, 28, 14, 14, 28, 17, 14, 28, 21, 14, 28, 24, // 144-147
    14, 28, 28, 14, 24, 28, 14, 21, 28, 14, 17, 28, // 148-151
    20, 20, 28, 22, 20, 28, 24, 20, 28, 26, 20, 28, // 152-155
    28, 20, 28, 28, 20, 26, 28, 20, 24, 28, 20, 22, // 156-159
    28, 20, 20, 28, 22, 20, 28, 24, 20, 28, 26, 20, // 160-163
    28, 28, 20, 26, 28, 20, 24, 28, 20, 22, 28, 20, // 164-167
    20, 28, 20, 20, 28, 22, 20, 28, 24, 20, 28, 26, // 168-171
    20, 28, 28, 20, 26, 28, 20, 24, 28, 20, 22, 28, // 172-175
    0,  0,  16, 4,  0,  16, 8,  0,  16, 12, 0,  16, // 176-179
    16, 0,  16, 16, 0,  12, 16, 0,  8,  16, 0,  4,  // 180-183
    16, 0,  0,  16, 4,  0,  16, 8,  0,  16, 12, 0,  // 184-187
    16, 16, 0,  12, 16, 0,  8,  16, 0,  4,  16, 0,  // 188-191
    0,  16, 0,  0,  16, 4,  0,  16, 8,  0,  16, 12, // 192-195
    0,  16, 16, 0,  12, 16, 0,  8,  16, 0,  4,  16, // 196-199
    8,  8,  16, 10, 8,  16, 12, 8,  16, 14, 8,  16, // 200-203
    16, 8,  16, 16, 8,  14, 16, 8,  12, 16, 8,  10, // 204-207
    16, 8,  8,  16, 10, 8,  16, 12, 8,  16, 14, 8,  // 208-211
    16, 16, 8,  14, 16, 8,  12, 16, 8,  10, 16, 8,  // 212-215
    8,  16, 8,  8,  16, 10, 8,  16, 12, 8,  16, 14, // 216-219
    8,  16, 16, 8,  14, 16, 8,  12, 16, 8,  10, 16, // 220-223
    11, 11, 16, 12, 11, 16, 13, 11, 16, 15, 11, 16, // 224-227
    16, 11, 16, 16, 11, 15, 16, 11, 13, 16, 11, 12, // 228-231
    16, 11, 11, 16, 12, 11, 16, 13, 11, 16, 15, 11, // 232-235
    16, 16, 11, 15, 16, 11, 13, 16, 11, 12, 16, 11, // 236-239
    11, 16, 11, 11, 16, 12, 11, 16, 13, 11, 16, 15, // 240-243
    11, 16, 16, 11, 15, 16, 11, 13, 16, 11, 12, 16, // 244-247
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  // 248-251
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  // 252-255
};
// ORACLE END

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------- the observer

enum { MAX_WAITS = 1024, MAX_SNAPS = 4, TRACK = 9 };

static uint32_t waits;                         // observer calls from the code under test
static uint64_t wait_ns[MAX_WAITS];            // the time of each (1-based index - 1)
static uint8_t wait_dac[MAX_WAITS][TRACK];     // host_dac()'s first components at each wait
static uint8_t wait_palette[MAX_WAITS][TRACK]; // g_palette's first components at each wait
static uint32_t snap_at[MAX_SNAPS];            // waits whose whole state is kept (0: none)
static uint8_t snap_dac[MAX_SNAPS][768];
static uint8_t snap_palette[MAX_SNAPS][768];
static uint8_t snap_screen[MAX_SNAPS][64000]; // host_screen()
static uint32_t advance_at;                   // at this wait, time moves on by advance_ns
static uint64_t advance_ns;
static uint32_t set_at; // at this wait, g_palette[set_index] = set_value
static int set_index;
static uint8_t set_value;
static uint32_t guard_at; // past this wait g_palette becomes guard_palette and guard_fired is set
static const uint8_t *guard_palette;
static bool guard_fired;

static void observe(uint64_t now_ns, void *ctx)
{
    (void)ctx;
    waits++;
    if (waits <= MAX_WAITS) {
        wait_ns[waits - 1] = now_ns;
        memcpy(wait_dac[waits - 1], host_dac(), TRACK);
        memcpy(wait_palette[waits - 1], g_palette, TRACK);
    }
    for (int i = 0; i < MAX_SNAPS; i++) {
        if (snap_at[i] == waits) {
            memcpy(snap_dac[i], host_dac(), 768);
            memcpy(snap_palette[i], g_palette, 768);
            memcpy(snap_screen[i], host_screen(), 64000);
        }
    }
    if (advance_at == waits) {
        host_advance_to_ns(now_ns + advance_ns); // inside the observer: not observed again
    }
    if (set_at == waits) {
        g_palette[set_index] = set_value;
    }
    if (guard_at != 0 && waits >= guard_at && !guard_fired) {
        guard_fired = true;
        memcpy(g_palette, guard_palette, 768);
    }
}

static void zero_observer(void)
{
    waits = 0;
    memset(snap_at, 0, sizeof snap_at);
    advance_at = 0;
    set_at = 0;
    guard_at = 0;
    guard_palette = NULL;
    guard_fired = false;
}

// Virtual time again from 0, engine/tick's image there, the observer's counts 0.
static void restart(void)
{
    host_use_virtual_time(&clock_1993, observe, NULL);
    tick_reset();
    zero_observer();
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
    zero_observer();
    return true;
}

static void fill(uint8_t *p, uint8_t v, size_t n) { memset(p, v, n); }

static bool all_equal(const uint8_t *p, uint8_t v, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != v) {
            return false;
        }
    }
    return true;
}

static const POINT origin = {0, 0};

// ------------------------------------------------------------------------------------- cases

UTEST(video, init)
{
    ASSERT_TRUE(start());
    // The oracle is a palette: the white of entry 15 and the last grey, not all zero.
    ASSERT_EQ(oracle_dac[45], 63);
    ASSERT_EQ(oracle_dac[3 * 31], 63);
    static uint8_t old[64000];
    fill(old, 0x5A, sizeof old);
    host_present(old);
    uint8_t dac[768];
    fill(dac, 0x15, sizeof dac);
    host_set_dac(0, 256, dac);
    fill(g_palette, 0x33, sizeof g_palette);
    fill(g_screen, 0x77, sizeof g_screen);
    DRAWBUF *db = drawbuf_create(320, 200, 0, 50, 0, 0, &origin, &origin);
    ASSERT_TRUE(db != NULL);
    ASSERT_TRUE(g_screen_drawbuf.next == db);
    ASSERT_EQ(host_screen()[0], 0x5A);
    ASSERT_EQ(host_dac()[0], 0x15);
    uint8_t *target = g_gfx_target_bits;
    waits = 0;

    video_init(3);
    EXPECT_EQ(g_video_mode, ORACLE_VIDEO_MODE);
    EXPECT_EQ(g_video_mode_index, ORACLE_VIDEO_MODE_INDEX);
    EXPECT_EQ(g_screen_width, ORACLE_SCREEN_WIDTH);
    EXPECT_EQ(g_screen_height, ORACLE_SCREEN_HEIGHT);
    EXPECT_EQ(g_screen_stride, ORACLE_SCREEN_STRIDE);
    EXPECT_TRUE(g_screen_drawbuf.bits == g_screen);
    EXPECT_TRUE(g_screen_drawbuf.next == NULL);
    EXPECT_TRUE(g_screen_drawbuf.prev == NULL);
    EXPECT_EQ(g_screen_drawbuf.width, 320);
    EXPECT_EQ(g_screen_drawbuf.height, 200);
    EXPECT_EQ(g_screen_drawbuf.margin.x, 0);
    EXPECT_EQ(g_screen_drawbuf.margin.y, 0);
    EXPECT_EQ(g_screen_drawbuf.pos.x, 0);
    EXPECT_EQ(g_screen_drawbuf.pos.y, 0);
    EXPECT_TRUE(g_screen_drawbuf.update == NULL);
    EXPECT_EQ(g_screen_drawbuf.n_update, 0);
    EXPECT_TRUE(g_screen_drawbuf.erase_buf == NULL);
    EXPECT_TRUE(g_screen_drawbuf.erase == NULL);
    EXPECT_TRUE(all_equal(g_screen, 0, sizeof g_screen));
    EXPECT_TRUE(all_equal(host_screen(), 0, 64000));
    EXPECT_EQ(memcmp(host_dac(), oracle_dac, 768), 0);
    EXPECT_TRUE(all_equal(g_palette, 0x33, sizeof g_palette));
    EXPECT_EQ(waits, 0u);
    EXPECT_TRUE(g_drawbuf_current == db);
    EXPECT_TRUE(g_gfx_target_bits == target);
    drawbuf_free(db);
    EXPECT_EQ(draw_test_live_blocks(), 0);
}

UTEST(video, set_palette)
{
    ASSERT_TRUE(start());
    uint8_t old[768];
    uint8_t pal[768];
    for (int i = 0; i < 768; i++) {
        old[i] = 0x11;
        pal[i] = (uint8_t)((i * 7 + 3) & 63);
    }
    ASSERT_NE(memcmp(old, pal, 768), 0);
    host_set_dac(0, 256, old);
    snap_at[0] = 1;
    video_set_palette(pal);
    EXPECT_EQ(waits, 1u);
    EXPECT_EQ(memcmp(snap_dac[0], old, 768), 0); // the DAC waits for the retrace
    EXPECT_EQ(memcmp(g_palette, pal, 768), 0);
    EXPECT_EQ(memcmp(host_dac(), pal, 768), 0);

    // g_palette itself: no copy, the DAC written.
    g_palette[0] = 40;
    video_set_palette(g_palette);
    EXPECT_EQ(host_dac()[0], 40);
    EXPECT_EQ(waits, 2u);

    // The range form copies all 768 bytes and writes entries 16-19 only.
    uint8_t pal2[768];
    for (int i = 0; i < 768; i++) {
        pal2[i] = (uint8_t)((i * 5 + 1) & 63);
    }
    uint8_t before[768];
    memcpy(before, host_dac(), 768);
    ASSERT_NE(memcmp(before + 48, pal2 + 48, 12), 0);
    ASSERT_NE(memcmp(before, pal2, 48), 0);
    video_set_palette_range(pal2, 16, 4);
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(memcmp(g_palette, pal2, 768), 0);
    EXPECT_EQ(memcmp(host_dac() + 48, pal2 + 48, 12), 0);
    EXPECT_EQ(memcmp(host_dac(), before, 48), 0);
    EXPECT_EQ(memcmp(host_dac() + 60, before + 60, 768 - 60), 0);
}

UTEST(video, fade_out_63)
{
    ASSERT_TRUE(start());
    uint8_t pal[768] = {0};
    pal[3] = pal[4] = pal[5] = 63; // entry 1 white
    pal[6] = 10;                   // entry 2 dark
    pal[7] = 20;
    pal[8] = 30;
    memcpy(g_palette, pal, 768);
    host_set_dac(0, 256, pal);
    video_fade_out(0, 256);
    ASSERT_EQ(waits, 63u);
    EXPECT_EQ(wait_ns[62], 900000000ULL);
    for (uint32_t k = 1; k <= 63; k++) {
        EXPECT_EQ(wait_dac[k - 1][3], 64 - k);
    }
    EXPECT_TRUE(all_equal(host_dac(), 0, 768));
    EXPECT_TRUE(all_equal(g_palette, 0, 768));
    uint8_t black[768] = {0};
    EXPECT_EQ(video_fade_step(black, 0, 256, 1), 1);
    EXPECT_EQ(waits, 63u);
}

UTEST(video, fade_in)
{
    ASSERT_TRUE(start());
    uint8_t p[768];
    for (int i = 0; i < 768; i++) {
        p[i] = (uint8_t)(i % 50);
    }
    p[0] = 63; // entry 0's red: the longest fade
    uint8_t q[768];
    fill(q, 0x15, sizeof q);
    ASSERT_NE(memcmp(p, q, 768), 0);
    static uint8_t old[64000];
    fill(old, 0x5A, sizeof old);
    host_present(old);
    DRAWBUF *db = drawbuf_create(320, 200, 0, 50, 0, 0, &origin, &origin);
    ASSERT_TRUE(db != NULL);
    for (int i = 0; i < 64000; i++) {
        db->bits[i] = (uint8_t)((i % 320 + i / 320) % 200 + 1);
    }
    memcpy(g_palette, p, 768);
    host_set_dac(0, 256, q);
    snap_at[0] = 1;
    snap_at[1] = 2;
    snap_at[2] = 3;
    video_fade_in(0, 256);
    ASSERT_EQ(waits, 65u);
    EXPECT_EQ(wait_ns[64], 928571428ULL);
    // Wait 1: the black-out's write waits; g_palette is black, the DAC still Q.
    EXPECT_TRUE(all_equal(snap_palette[0], 0, 768));
    EXPECT_EQ(memcmp(snap_dac[0], q, 768), 0);
    // Wait 2: the full present's retrace; the DAC black, the screen still old.
    EXPECT_TRUE(all_equal(snap_dac[1], 0, 768));
    EXPECT_TRUE(all_equal(snap_screen[1], 0x5A, 64000));
    // Wait 3: the first step's retrace; the bitmap is on the screen.
    EXPECT_EQ(memcmp(snap_screen[2], db->bits, 64000), 0);
    // Wait k >= 3: the 63-target has had k - 3 steps.
    for (uint32_t k = 3; k <= 65; k++) {
        EXPECT_EQ(wait_dac[k - 1][0], k - 3);
    }
    EXPECT_EQ(memcmp(host_dac(), p, 768), 0);
    EXPECT_EQ(memcmp(g_palette, p, 768), 0);
    drawbuf_free(db);
}

UTEST(video, fade_in_range)
{
    ASSERT_TRUE(start());
    uint8_t p[768];
    for (int i = 0; i < 768; i++) {
        p[i] = (uint8_t)(1 + i % 60);
    }
    uint8_t q[768];
    fill(q, 0x15, sizeof q);
    memcpy(g_palette, p, 768);
    host_set_dac(0, 256, q);
    video_fade_in(16, 4);
    // The whole palette was blacked out; entries 16-19 faded to the target read from its start,
    // entries 0-3's colours (the original's quirk).
    EXPECT_TRUE(all_equal(g_palette, 0, 48));
    EXPECT_EQ(memcmp(g_palette + 48, p, 12), 0);
    EXPECT_TRUE(all_equal(g_palette + 60, 0, 768 - 60));
    EXPECT_EQ(memcmp(host_dac(), q, 48), 0);
    EXPECT_EQ(memcmp(host_dac() + 48, p, 12), 0);
    EXPECT_EQ(memcmp(host_dac() + 60, q + 60, 768 - 60), 0);
}

UTEST(video, fade_step)
{
    ASSERT_TRUE(start());
    uint8_t q[768];
    fill(q, 0x15, sizeof q);
    host_set_dac(0, 256, q);
    // The target is read from its start: entry 2 against target[0..2], not target[6..8].
    uint8_t t[768] = {0};
    t[0] = t[1] = t[2] = 10;
    t[6] = t[7] = t[8] = 30;
    g_palette[6] = g_palette[7] = g_palette[8] = 20;
    EXPECT_EQ(video_fade_step(t, 2, 1, 1), 0);
    EXPECT_EQ(g_palette[6], 19);
    EXPECT_EQ(g_palette[7], 19);
    EXPECT_EQ(g_palette[8], 19);
    EXPECT_EQ(waits, 1u);

    // Step 5: {0, 10, 63} towards {3, 10, 50}.
    restart();
    host_set_dac(0, 256, q);
    t[0] = 3;
    t[1] = 10;
    t[2] = 50;
    g_palette[6] = 0;
    g_palette[7] = 10;
    g_palette[8] = 63;
    static const uint8_t blue[3] = {58, 53, 50};
    for (int s = 0; s < 3; s++) {
        EXPECT_EQ(video_fade_step(t, 2, 1, 5), 0);
        EXPECT_EQ(g_palette[6], 3);
        EXPECT_EQ(g_palette[7], 10);
        EXPECT_EQ(g_palette[8], blue[s]);
    }
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(video_fade_step(t, 2, 1, 5), 1);
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(memcmp(host_dac(), q, 6), 0);
    EXPECT_EQ(host_dac()[6], 3);
    EXPECT_EQ(host_dac()[7], 10);
    EXPECT_EQ(host_dac()[8], 50);
    EXPECT_EQ(memcmp(host_dac() + 9, q + 9, 768 - 9), 0);
}

// The seven targets: entry 0 = 1, 2, 32; entry 1 = 33, 48, 62; entry 2's red 63.
static const uint8_t timed_targets[7] = {1, 2, 32, 33, 48, 62, 63};

UTEST(video, fade_in_timed)
{
    ASSERT_TRUE(start());
    memset(g_palette, 0, sizeof g_palette);
    memcpy(g_palette, timed_targets, 7);
    uint8_t q[768];
    fill(q, 0x15, sizeof q);
    host_set_dac(0, 256, q);
    video_fade_in_timed(1);
    ASSERT_EQ(waits, 256u);
    EXPECT_EQ(wait_ns[255], 1850000000ULL);
    // The DAC at wait 2r + 2, after round r.
    static const struct {
        uint32_t round;
        uint8_t dac[7];
    } after[] = {
        {1, {1, 1, 0, 0, 0, 0, 0}},        {3, {1, 2, 2, 2, 0, 0, 0}},
        {32, {1, 2, 16, 16, 16, 1, 0}},    {63, {1, 2, 32, 32, 32, 32, 0}},
        {64, {1, 2, 32, 32, 32, 32, 1}},   {66, {1, 2, 32, 33, 32, 32, 3}},
        {95, {1, 2, 32, 33, 48, 32, 32}},  {100, {1, 2, 32, 33, 48, 37, 37}},
        {125, {1, 2, 32, 33, 48, 62, 62}}, {126, {1, 2, 32, 33, 48, 62, 63}},
    };
    for (size_t i = 0; i < sizeof after / sizeof after[0]; i++) {
        uint32_t w = 2 * after[i].round + 2;
        EXPECT_EQ(memcmp(wait_dac[w - 1], after[i].dac, 7), 0);
    }
    EXPECT_EQ(memcmp(g_palette, timed_targets, 7), 0);
    EXPECT_EQ(memcmp(host_dac(), timed_targets, 7), 0);
    EXPECT_TRUE(all_equal(host_dac() + 7, 0, 768 - 7));
}

UTEST(video, timed_live)
{
    ASSERT_TRUE(start());
    memset(g_palette, 0, sizeof g_palette);
    advance_at = 4;
    advance_ns = 30 * MS;
    video_fade_in_timed(3);
    EXPECT_EQ(waits, 4u);
    EXPECT_EQ(host_time_ns(), 80000000ULL);

    restart();
    memset(g_palette, 0, sizeof g_palette);
    video_fade_in_timed(3);
    EXPECT_EQ(waits, 6u);
    EXPECT_EQ(host_time_ns(), 70000000ULL);
}

UTEST(video, timed_wrap)
{
    ASSERT_TRUE(start());
    memset(g_palette, 0, sizeof g_palette);
    tick_update();
    g_timer_ticks = 65531;
    video_fade_in_timed(1);
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(host_time_ns(), 42857142ULL);

    restart();
    memset(g_palette, 0, sizeof g_palette);
    video_fade_in_timed(1);
    EXPECT_EQ(waits, 4u);
    EXPECT_EQ(host_time_ns(), 50000000ULL);

    restart();
    memset(g_palette, 0, sizeof g_palette);
    tick_update();
    g_timer_ticks = 65531;
    video_fade_in_timed(0);
    EXPECT_EQ(waits, 3u);
    EXPECT_EQ(host_time_ns(), 42857142ULL);
}

UTEST(video, timed_signed)
{
    ASSERT_TRUE(start());
    memset(g_palette, 0, sizeof g_palette);
    g_palette[0] = 65;
    static uint8_t done[768];
    memset(done, 0, sizeof done);
    done[0] = 65;
    guard_at = 600; // a fade that never ends is stopped here and fails
    guard_palette = done;
    video_fade_in_timed(1);
    EXPECT_FALSE(guard_fired);
    EXPECT_EQ(waits, 2u + 2u * 129u);
    EXPECT_EQ(wait_palette[2 * 127 + 2 - 1][0], 64);
    EXPECT_EQ(wait_palette[2 * 128 + 2 - 1][0], 65);
    EXPECT_EQ(wait_palette[2 * 63 + 2 - 1][0], 0); // mask FFC0h: nothing before round 64
    EXPECT_EQ(wait_palette[2 * 64 + 2 - 1][0], 1);
    EXPECT_EQ(g_palette[0], 65);
}

UTEST(video, timed_target_64)
{
    ASSERT_TRUE(start());
    memset(g_palette, 0, sizeof g_palette);
    g_palette[0] = 64; // mask 0: the zero test
    set_at = 300;
    set_index = 0;
    set_value = 64;
    video_fade_in_timed(1);
    ASSERT_GE(waits, 300u);
    for (uint32_t k = 1; k < 300; k++) {
        EXPECT_EQ(wait_palette[k - 1][0], 0);
    }
    EXPECT_EQ(waits, 302u);
    EXPECT_EQ(g_palette[0], 64);
}

UTEST(video, ranges)
{
    ASSERT_TRUE(start());
    uint8_t pal[768];
    uint8_t q[768];
    for (int i = 0; i < 768; i++) {
        pal[i] = (uint8_t)(i & 63);
        q[i] = 0x15;
    }
    host_set_dac(0, 256, q);
    fill(g_palette, 0x22, sizeof g_palette);
    video_dac_write(pal, 250, 10);
    video_dac_write(pal, -1, 2);
    video_dac_write(pal, 0, 0);
    uint8_t t[768] = {0};
    EXPECT_EQ(video_fade_step(t, 250, 10, 1), 1);
    EXPECT_EQ(video_fade_step(t, -1, 2, 1), 1);
    EXPECT_EQ(memcmp(host_dac(), q, 768), 0);
    EXPECT_TRUE(all_equal(g_palette, 0x22, 768));
    EXPECT_EQ(waits, 0u);
    // In range it writes (the guard is not a no-op).
    video_dac_write(pal, 254, 2);
    EXPECT_EQ(memcmp(host_dac() + 762, pal + 762, 6), 0);
}

UTEST(video, bitmap_size)
{
    EXPECT_EQ(video_bitmap_size(320, 200), 64000u);
    EXPECT_EQ(video_bitmap_size(65535, 65535), 4294836225u);
}

UTEST(video, empty)
{
    ASSERT_TRUE(start());
    video_init(3);
    fill(g_palette, 0x2B, sizeof g_palette);
    fill(g_screen, 0x3C, sizeof g_screen);
    uint8_t dac[768];
    memcpy(dac, host_dac(), 768);
    video_shutdown();
    video_save_mode();
    video_load_mode();
    EXPECT_TRUE(all_equal(g_palette, 0x2B, 768));
    EXPECT_TRUE(all_equal(g_screen, 0x3C, 64000));
    EXPECT_EQ(memcmp(host_dac(), dac, 768), 0);
    EXPECT_EQ(g_video_mode, 3);
    EXPECT_EQ(g_screen_width, 320);
    EXPECT_EQ(waits, 0u);
}

// --------------------------------------------------------- [DR-1.0.1 #201] video_init's rect row

#ifdef SJPORT_TRACE
// TA-1.0.1.1 §4.7 as amended 2026-11-28 (#199 review F4; coding plan CP_201 D-3, §4 rows DV-1 to
// DV-3): video_init's clear is a whole-screen rect row of presents.tsv; the palette and the fades
// write none. Each case opens a session in SCRATCH/<case>.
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

UTEST(video, init_present_row)
{
    // DV-1: one row, the whole screen, in run 0.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dv1"));
    video_init(3);
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t0\t0\t320\t200\t\n"));
}

UTEST(video, init_present_runs)
{
    // DV-2: a video_init in each of two runs, each row its run's.
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dv2"));
    video_init(3);
    trace_begin_run("SF3");
    video_init(3);
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(presents_is(dir, H_PRESENTS "0\trect\t0\t0\t320\t200\t\n"
                                            "1\trect\t0\t0\t320\t200\t\n"));
}

UTEST(video, palette_no_row)
{
    // DV-3: the palette and a fade change the DAC, not g_screen: the header alone.
    static uint8_t pal[768];
    fill(pal, 0x21, sizeof pal);
    char dir[512];
    ASSERT_TRUE(start());
    ASSERT_TRUE(presents_session(dir, sizeof dir, "dv3"));
    video_set_palette(pal);
    video_fade_out(0, 256);
    ASSERT_TRUE(trace_finish());
    EXPECT_GT(waits, 1u);
    EXPECT_TRUE(presents_is(dir, H_PRESENTS));
}
#endif

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
